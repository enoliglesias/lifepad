#include "wifi.h"

#include <stdatomic.h>
#include <string.h>

#include "bootloader_random.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "remote.h"
#include "update.h"
#include "web.h"

static const char *TAG = "wifi";

/* Core 0 with the other workers; starting Wi-Fi takes about 150 ms and nothing waits for it. Logging and the Wi-Fi
 * calls take about 3 KB at their peak. */
#define WIFI_TASK_STACK 4096
#define WIFI_TASK_PRIORITY 2
#define WIFI_TASK_CORE 0
#define WIFI_CHANNEL 6
#define WIFI_MAX_PHONES 4
/* While on, the task wakes this often to enforce the idle timeout itself, a little after the screen would, whatever
 * the screen does. */
#define WIFI_CHECK_MS 1000
#define WIFI_IDLE_OFF_S (LP_WIFI_IDLE_OFF_S + 5u)
/* Same password every time, in ESP-IDF's own NVS partition: "same" is 1 while the option is on, "secret" the kept
 * password's random bytes. */
#define WIFI_NVS_NAMESPACE "lp_wifi"
#define WIFI_NVS_SAME "same"
#define WIFI_NVS_SECRET "secret"

static bool s_started;
static TaskHandle_t s_task;
static esp_netif_t *s_netif;
static bool s_handler_registered;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
/* Written by the task under s_mux, copied by lp_wifi_read. */
static lp_wifi_status_t s_status;
static atomic_int_least64_t s_last_request_us;
static atomic_uint s_requests;
static atomic_uint s_phones;
/* The latest request: true to be on. */
static atomic_bool s_want_on;
/* The next session's password bytes, drawn while the radio is on (or at boot, with the bootloader's entropy source),
 * so a start never needs bootloader_random_enable, which would also stop the temperature sensor's clock. */
static uint8_t s_next_random[LP_WIFI_PASSWORD_LEN];
static bool s_nvs_ready;
/* Same password every time as last asked, which lp_wifi_read reports. */
static atomic_bool s_want_same;
/* Owned by the task (and lp_wifi_init before it): the option as applied, and the password bytes it reuses once
 * s_kept is set. */
static bool s_same;
static bool s_kept;
/* Set while the task writes NVS, which a restart for an update waits for. */
static atomic_bool s_saving;
static uint8_t s_kept_random[LP_WIFI_PASSWORD_LEN];

/* The radio's calibration and the kept password. Without NVS the radio still calibrates, only slower. */
static void open_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    s_nvs_ready = err == ESP_OK;
    if (!s_nvs_ready) {
        ESP_LOGW(TAG, "No NVS for the radio's calibration and the kept password (%s)", esp_err_to_name(err));
    }
}

/* The namespace does not exist until the option is first turned on: off. */
static void load_same(void)
{
    nvs_handle_t nvs;
    if (!s_nvs_ready || nvs_open(WIFI_NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    uint8_t same = 0;
    size_t len = sizeof s_kept_random;
    s_same = nvs_get_u8(nvs, WIFI_NVS_SAME, &same) == ESP_OK && same == 1;
    s_kept = s_same && nvs_get_blob(nvs, WIFI_NVS_SECRET, s_kept_random, &len) == ESP_OK &&
             len == sizeof s_kept_random;
    nvs_close(nvs);
    atomic_store(&s_want_same, s_same);
}

/* Writes the option and the kept bytes, or removes the bytes when `kept` is NULL. A failure is logged: the option
 * still holds until the board restarts. */
static void save_same(bool same, const uint8_t *kept)
{
    nvs_handle_t nvs;
    esp_err_t err = s_nvs_ready ? nvs_open(WIFI_NVS_NAMESPACE, NVS_READWRITE, &nvs) : ESP_ERR_NVS_NOT_INITIALIZED;
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Same password every time not saved (%s)", esp_err_to_name(err));
        return;
    }
    atomic_store(&s_saving, true);
    err = nvs_set_u8(nvs, WIFI_NVS_SAME, same ? 1 : 0);
    if (err == ESP_OK) {
        err = kept != NULL ? nvs_set_blob(nvs, WIFI_NVS_SECRET, kept, LP_WIFI_PASSWORD_LEN)
                           : nvs_erase_key(nvs, WIFI_NVS_SECRET);
        if (err == ESP_ERR_NVS_NOT_FOUND) {
            err = ESP_OK;
        }
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    atomic_store(&s_saving, false);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Same password every time not saved (%s)", esp_err_to_name(err));
    }
}

/* Only while off: turning the option on or off forgets the kept password, so the next start draws a new one. */
static void apply_same(void)
{
    const bool want = atomic_load(&s_want_same);
    if (want == s_same) {
        return;
    }
    s_same = want;
    s_kept = false;
    save_same(want, NULL);
    ESP_LOGI(TAG, "Same password every time %s; %u bytes of stack never used", want ? "on" : "off",
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
}

static void set_state(lp_wifi_state_t state)
{
    portENTER_CRITICAL(&s_mux);
    s_status.state = state;
    if (state != LP_WIFI_ON) {
        s_status.name[0] = '\0';
        s_status.password[0] = '\0';
        s_status.url[0] = '\0';
    }
    portEXIT_CRITICAL(&s_mux);
}

/* Only the event loop task changes the count while Wi-Fi runs; it never goes below 0. */
static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        atomic_fetch_add(&s_phones, 1);
        ESP_LOGI(TAG, "A phone joined");
    } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        unsigned phones = atomic_load(&s_phones);
        while (phones > 0 && !atomic_compare_exchange_weak(&s_phones, &phones, phones - 1)) {
        }
        ESP_LOGI(TAG, "A phone left");
    }
}

/* The netif, the event loop and lwIP's task stay once made; the driver, which holds the buffers, lives only while
 * Wi-Fi is on. Each step is done once, so a retry after a failure does not repeat what worked. */
static esp_err_t prepare_once(void)
{
    if (s_netif != NULL) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    esp_err_t err = esp_event_loop_create_default();
    ESP_RETURN_ON_FALSE(err == ESP_OK || err == ESP_ERR_INVALID_STATE, err, TAG, "event loop");
    if (!s_handler_registered) {
        ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL), TAG,
                            "events");
        s_handler_registered = true;
    }
    s_netif = esp_netif_create_default_wifi_ap();
    ESP_RETURN_ON_FALSE(s_netif != NULL, ESP_FAIL, TAG, "AP netif");
    return ESP_OK;
}

static void log_memory(const char *when)
{
    ESP_LOGI(TAG, "%s: internal RAM %u free (largest block %u), %u lowest since boot", when,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
}

static void turn_off(void)
{
    lp_web_stop();
    /* The radio is still on: real entropy for the next session's password. */
    esp_fill_random(s_next_random, sizeof s_next_random);
    esp_wifi_stop();
    esp_wifi_deinit();
    atomic_store(&s_phones, 0);
    lp_update_clear();
    log_memory("Wi-Fi off");
}

static esp_err_t turn_on(void)
{
    log_memory("Wi-Fi starting");
    ESP_RETURN_ON_ERROR(prepare_once(), TAG, "prepare");
    uint8_t mac[6];
    ESP_RETURN_ON_ERROR(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP), TAG, "MAC");

    lp_wifi_status_t on = {.state = LP_WIFI_ON};
    const bool reuse = s_same && s_kept;
    lp_wifi_make_password(reuse ? s_kept_random : s_next_random, on.password);
    lp_wifi_network_name(mac, on.name);
    esp_netif_ip_info_t ip;
    ESP_RETURN_ON_ERROR(esp_netif_get_ip_info(s_netif, &ip), TAG, "IP");
    snprintf(on.url, sizeof on.url, "http://" IPSTR "/", IP2STR(&ip.ip));

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = 0;
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "init");
    wifi_config_t ap = {
        .ap = {
            .channel = WIFI_CHANNEL,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .max_connection = WIFI_MAX_PHONES,
            .pmf_cfg = {.capable = true},
        },
    };
    memcpy(ap.ap.ssid, on.name, strlen(on.name));
    ap.ap.ssid_len = (uint8_t)strlen(on.name);
    memcpy(ap.ap.password, on.password, LP_WIFI_PASSWORD_LEN);
    esp_err_t err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err == ESP_OK) {
        err = esp_wifi_set_config(WIFI_IF_AP, &ap);
    }
    if (err == ESP_OK) {
        err = esp_wifi_start();
    }
    if (err == ESP_OK) {
        err = lp_web_start();
    }
    if (err != ESP_OK) {
        turn_off();
        return err;
    }
    if (s_same && !reuse) {
        /* The first start since the option came on: this password is the one to keep. s_next_random changes only
         * when Wi-Fi turns off. */
        memcpy(s_kept_random, s_next_random, sizeof s_kept_random);
        s_kept = true;
        save_same(true, s_kept_random);
    }
    atomic_store(&s_requests, 0);
    atomic_store(&s_last_request_us, esp_timer_get_time());
    portENTER_CRITICAL(&s_mux);
    s_status = on;
    portEXIT_CRITICAL(&s_mux);
    ESP_LOGI(TAG, "On as %s at %s", on.name, on.url);
    log_memory("Wi-Fi on");
    return ESP_OK;
}

static bool idle_too_long(void)
{
    const int64_t idle_us = esp_timer_get_time() - atomic_load(&s_last_request_us);
    return idle_us >= (int64_t)WIFI_IDLE_OFF_S * 1000000;
}

static void wifi_task(void *arg)
{
    (void)arg;
    bool on = false;
    for (;;) {
        xTaskNotifyWait(0, UINT32_MAX, NULL, on ? pdMS_TO_TICKS(WIFI_CHECK_MS) : portMAX_DELAY);
        if (on && idle_too_long()) {
            ESP_LOGI(TAG, "No request for %u s; turning off", (unsigned)WIFI_IDLE_OFF_S);
            atomic_store(&s_want_on, false);
        }
        const bool want = atomic_load(&s_want_on);
        if (!on) {
            apply_same();
        }
        if (want && !on) {
            set_state(LP_WIFI_STARTING);
            /* The two radios share the antenna, and the internal RAM holds only one of them: Bluetooth waits while
             * Wi-Fi runs, and Wi-Fi does not start if Bluetooth did not stop. */
            const esp_err_t err = lp_remote_pause(LP_REMOTE_PAUSE_WIFI) ? turn_on() : ESP_ERR_TIMEOUT;
            on = err == ESP_OK;
            if (!on) {
                ESP_LOGW(TAG, "Wi-Fi did not start (%s)", esp_err_to_name(err));
                atomic_store(&s_want_on, false);
                set_state(LP_WIFI_FAILED);
                lp_remote_resume(LP_REMOTE_PAUSE_WIFI);
            }
        } else if (!want && on) {
            /* Reported off before the shutdown, which can wait seconds for a slow phone: a start asked meanwhile then
             * shows starting, never this session's codes. */
            set_state(LP_WIFI_OFF);
            turn_off();
            on = false;
            lp_remote_resume(LP_REMOTE_PAUSE_WIFI);
            apply_same();
        }
    }
}

esp_err_t lp_wifi_init(void)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "already called");
    s_started = true;
    s_status.state = LP_WIFI_OFF;
    /* ESP-IDF's own NVS partition keeps the radio's calibration, so later starts skip the full one. */
    open_nvs();
    load_same();
    /* The radio is off at boot: the bootloader's entropy source feeds the first password. */
    bootloader_random_enable();
    esp_fill_random(s_next_random, sizeof s_next_random);
    bootloader_random_disable();
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(wifi_task, "lp_wifi", WIFI_TASK_STACK, NULL, WIFI_TASK_PRIORITY,
                                                &s_task, WIFI_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");
    return ESP_OK;
}

bool lp_wifi_start(void)
{
    if (s_task == NULL) {
        return false;
    }
    atomic_store(&s_want_on, true);
    /* Reported at once, so the screen does not read the last session's state before the task runs. */
    portENTER_CRITICAL(&s_mux);
    if (s_status.state != LP_WIFI_ON) {
        s_status.state = LP_WIFI_STARTING;
    }
    portEXIT_CRITICAL(&s_mux);
    xTaskNotifyGive(s_task);
    return true;
}

bool lp_wifi_same(bool on)
{
    if (s_task == NULL) {
        return false;
    }
    atomic_store(&s_want_same, on);
    xTaskNotifyGive(s_task);
    return true;
}

void lp_wifi_stop(void)
{
    if (s_task == NULL) {
        return;
    }
    atomic_store(&s_want_on, false);
    xTaskNotifyGive(s_task);
}

bool lp_wifi_read(lp_wifi_status_t *status)
{
    if (status == NULL || s_task == NULL) {
        return false;
    }
    portENTER_CRITICAL(&s_mux);
    *status = s_status;
    portEXIT_CRITICAL(&s_mux);
    status->phones = (uint8_t)atomic_load(&s_phones);
    status->same = atomic_load(&s_want_same);
    const int64_t idle_us = esp_timer_get_time() - atomic_load(&s_last_request_us);
    status->idle_s = status->state == LP_WIFI_ON && idle_us > 0 ? (uint32_t)(idle_us / 1000000) : 0;
    lp_update_read(&status->update);
    return true;
}

bool lp_wifi_idle(void)
{
    return !atomic_load(&s_saving);
}

bool lp_wifi_stopping(void)
{
    return !atomic_load(&s_want_on);
}

void lp_wifi_note_request(void)
{
    atomic_store(&s_last_request_us, esp_timer_get_time());
    atomic_fetch_add(&s_requests, 1);
}

uint32_t lp_wifi_requests(void)
{
    return atomic_load(&s_requests);
}

uint8_t lp_wifi_channel(void)
{
    return WIFI_CHANNEL;
}
