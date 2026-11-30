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
#include "nvs_flash.h"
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
    /* ESP-IDF's own NVS partition keeps the radio's calibration, so later starts skip the full one. Without it the
     * radio still calibrates, only slower. */
    esp_err_t nvs = nvs_flash_init();
    if (nvs == ESP_ERR_NVS_NO_FREE_PAGES || nvs == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs = nvs_flash_init();
    }
    if (nvs != ESP_OK) {
        ESP_LOGW(TAG, "No NVS for the radio's calibration (%s)", esp_err_to_name(nvs));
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
    lp_wifi_make_password(s_next_random, on.password);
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
        if (want && !on) {
            set_state(LP_WIFI_STARTING);
            const esp_err_t err = turn_on();
            on = err == ESP_OK;
            if (!on) {
                ESP_LOGW(TAG, "Wi-Fi did not start (%s)", esp_err_to_name(err));
                atomic_store(&s_want_on, false);
                set_state(LP_WIFI_FAILED);
            }
        } else if (!want && on) {
            /* Reported off before the shutdown, which can wait seconds for a slow phone: a start asked meanwhile then
             * shows starting, never this session's codes. */
            set_state(LP_WIFI_OFF);
            turn_off();
            on = false;
        }
    }
}

esp_err_t lp_wifi_init(void)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "already called");
    s_started = true;
    s_status.state = LP_WIFI_OFF;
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
    const int64_t idle_us = esp_timer_get_time() - atomic_load(&s_last_request_us);
    status->idle_s = status->state == LP_WIFI_ON && idle_us > 0 ? (uint32_t)(idle_us / 1000000) : 0;
    lp_update_read(&status->update);
    return true;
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
