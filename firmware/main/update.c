#include "update.h"

#include <stdatomic.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "sdcard.h"
#include "storage.h"
#include "wifi.h"

static const char *TAG = "update";

/* Its stack in internal RAM: a flash write that has to stop the caches (with a flash region mapped for good) must
 * not run on a stack in PSRAM. ESP-IDF's own short maps (verifying the image, reading otadata) only make writes wait,
 * but the task does nothing that depends on that. It uses about 2.7 KB, measured. */
#define UPDATE_TASK_STACK 6144
#define UPDATE_TASK_PRIORITY 2
#define UPDATE_TASK_CORE 0
/* Before restarting: the saves in flight get this long, and the answer to the phone about a second. */
#define UPDATE_FLUSH_MS 3000
#define UPDATE_FLUSH_STEP_MS 50
#define UPDATE_ANSWER_MS 1000
#define UPDATE_CONFIRM_MS 10000

typedef enum {
    JOB_BEGIN,
    JOB_WRITE,
    JOB_FINISH,
    JOB_ABORT,
    JOB_RESTART,
} job_kind_t;

/* One job at a time: the handler fills it, wakes the task and waits on s_done (except for a restart). */
static struct {
    job_kind_t kind;
    const void *data;
    size_t len;
    lp_update_error_t result;
} s_job;

static TaskHandle_t s_task;
static StaticSemaphore_t s_done_buf;
static SemaphoreHandle_t s_done;
static atomic_bool s_busy;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static lp_update_status_t s_status;
/* Used by the task only, between a begin and the end of the update. */
static const esp_partition_t *s_slot;
static esp_ota_handle_t s_handle;
static size_t s_size;
static size_t s_written;

static void set_status(lp_update_state_t state, lp_update_error_t error)
{
    portENTER_CRITICAL(&s_mux);
    s_status.state = state;
    s_status.error = error;
    if (state != LP_UPDATE_RUNNING) {
        s_status.percent = state == LP_UPDATE_RESTARTING ? 100 : s_status.percent;
    }
    portEXIT_CRITICAL(&s_mux);
}

static void set_percent(uint8_t percent)
{
    portENTER_CRITICAL(&s_mux);
    s_status.percent = percent;
    portEXIT_CRITICAL(&s_mux);
}

static void wait_for_saves(void)
{
    for (int waited = 0; waited < UPDATE_FLUSH_MS && !(lp_storage_idle() && lp_sdcard_idle() && lp_wifi_idle());
         waited += UPDATE_FLUSH_STEP_MS) {
        vTaskDelay(pdMS_TO_TICKS(UPDATE_FLUSH_STEP_MS));
    }
}

static lp_update_error_t run_job(void)
{
    switch (s_job.kind) {
    case JOB_BEGIN: {
        const esp_err_t err = esp_ota_begin(s_slot, OTA_WITH_SEQUENTIAL_WRITES, &s_handle);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Could not start writing %s (%s)", s_slot->label, esp_err_to_name(err));
            /* The running app is still waiting for its confirmation: an update is in a sense still running. */
            return err == ESP_ERR_OTA_ROLLBACK_INVALID_STATE ? LP_UPDATE_BUSY : LP_UPDATE_FLASH;
        }
        return LP_UPDATE_OK;
    }
    case JOB_WRITE:
        if (esp_ota_write(s_handle, s_job.data, s_job.len) != ESP_OK) {
            return LP_UPDATE_FLASH;
        }
        s_written += s_job.len;
        set_percent((uint8_t)(s_written * 100u / s_size));
        return LP_UPDATE_OK;
    case JOB_FINISH: {
        const esp_err_t err = esp_ota_end(s_handle);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "The image failed its check (%s)", esp_err_to_name(err));
            return err == ESP_ERR_OTA_VALIDATE_FAILED ? LP_UPDATE_BAD_IMAGE : LP_UPDATE_FLASH;
        }
        if (esp_ota_set_boot_partition(s_slot) != ESP_OK) {
            return LP_UPDATE_FLASH;
        }
        return LP_UPDATE_OK;
    }
    case JOB_ABORT:
        esp_ota_abort(s_handle);
        return LP_UPDATE_OK;
    default:
        return LP_UPDATE_OK;
    }
}

static void update_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (s_job.kind == JOB_RESTART) {
            ESP_LOGI(TAG, "Restarting into the new app; %u bytes of stack never used",
                     (unsigned)uxTaskGetStackHighWaterMark(NULL));
            vTaskDelay(pdMS_TO_TICKS(UPDATE_ANSWER_MS));
            wait_for_saves();
            esp_restart();
        }
        const job_kind_t kind = s_job.kind;
        s_job.result = run_job();
        /* A failed write leaves the handle open; a failed begin never opened it and esp_ota_end closes it either
         * way. */
        if (kind == JOB_WRITE && s_job.result != LP_UPDATE_OK) {
            esp_ota_abort(s_handle);
        }
        /* An abort or any failure ends the update, and the task with it. */
        if (kind == JOB_ABORT || s_job.result != LP_UPDATE_OK) {
            s_task = NULL;
            xSemaphoreGive(s_done);
            vTaskDelete(NULL);
        }
        xSemaphoreGive(s_done);
    }
}

/* Runs one job on the task and waits for it. */
static lp_update_error_t run(job_kind_t kind, const void *data, size_t len)
{
    if (s_task == NULL) {
        return LP_UPDATE_FLASH;
    }
    s_job.kind = kind;
    s_job.data = data;
    s_job.len = len;
    xTaskNotifyGive(s_task);
    xSemaphoreTake(s_done, portMAX_DELAY);
    return s_job.result;
}

static void fail(lp_update_error_t error)
{
    set_status(LP_UPDATE_FAILED, error);
    atomic_store(&s_busy, false);
}

lp_update_error_t lp_update_begin(size_t size, const uint8_t *head, size_t head_len)
{
    lp_update_info_t info;
    lp_update_info(&info);
    if (info.pending) {
        /* ESP-IDF refuses to write a slot until the running app is confirmed. */
        return LP_UPDATE_BUSY;
    }
    bool idle = false;
    if (!atomic_compare_exchange_strong(&s_busy, &idle, true)) {
        return LP_UPDATE_BUSY;
    }
    char version[LP_UPDATE_VERSION_SIZE] = "";
    lp_update_error_t err = lp_update_check(head, head_len, version);
    portENTER_CRITICAL(&s_mux);
    memset(&s_status, 0, sizeof s_status);
    s_status.state = LP_UPDATE_RUNNING;
    memcpy(s_status.version, version, sizeof version);
    portEXIT_CRITICAL(&s_mux);
    if (err != LP_UPDATE_OK) {
        ESP_LOGW(TAG, "Refused an upload: not a Lifepad app for this chip");
        fail(err);
        return err;
    }
    s_slot = esp_ota_get_next_update_partition(NULL);
    if (s_slot == NULL || size == 0 || size > s_slot->size) {
        ESP_LOGW(TAG, "Refused %u bytes for a slot of %u", (unsigned)size, s_slot != NULL ? (unsigned)s_slot->size : 0);
        fail(s_slot == NULL ? LP_UPDATE_FLASH : LP_UPDATE_TOO_BIG);
        return s_slot == NULL ? LP_UPDATE_FLASH : LP_UPDATE_TOO_BIG;
    }
    if (s_done == NULL) {
        s_done = xSemaphoreCreateBinaryStatic(&s_done_buf);
    }
    s_size = size;
    s_written = 0;
    TaskHandle_t task = NULL;
    if (xTaskCreatePinnedToCore(update_task, "lp_update", UPDATE_TASK_STACK, NULL, UPDATE_TASK_PRIORITY, &task,
                                UPDATE_TASK_CORE) != pdPASS) {
        ESP_LOGE(TAG, "No memory for the update's task");
        fail(LP_UPDATE_FLASH);
        return LP_UPDATE_FLASH;
    }
    s_task = task;
    ESP_LOGI(TAG, "Updating to %s: %u bytes into %s", version, (unsigned)size, s_slot->label);
    err = run(JOB_BEGIN, NULL, 0);
    if (err != LP_UPDATE_OK) {
        fail(err);
    }
    return err;
}

lp_update_error_t lp_update_write(const void *data, size_t len)
{
    if (!atomic_load(&s_busy)) {
        return LP_UPDATE_LOST;
    }
    if (s_written + len > s_size) {
        lp_update_abort(LP_UPDATE_TOO_BIG);
        return LP_UPDATE_TOO_BIG;
    }
    const lp_update_error_t err = run(JOB_WRITE, data, len);
    if (err != LP_UPDATE_OK) {
        ESP_LOGW(TAG, "Writing the slot failed at %u bytes", (unsigned)s_written);
        fail(err);
    }
    return err;
}

lp_update_error_t lp_update_finish(void)
{
    if (!atomic_load(&s_busy)) {
        return LP_UPDATE_LOST;
    }
    if (s_written != s_size) {
        lp_update_abort(LP_UPDATE_LOST);
        return LP_UPDATE_LOST;
    }
    const lp_update_error_t err = run(JOB_FINISH, NULL, 0);
    if (err != LP_UPDATE_OK) {
        fail(err);
        return err;
    }
    ESP_LOGI(TAG, "%s is written and checked; it boots next", s_slot->label);
    set_status(LP_UPDATE_RESTARTING, LP_UPDATE_OK);
    return LP_UPDATE_OK;
}

void lp_update_abort(lp_update_error_t why)
{
    if (!atomic_load(&s_busy)) {
        return;
    }
    ESP_LOGW(TAG, "Update stopped at %u of %u bytes (%s)", (unsigned)s_written, (unsigned)s_size,
             lp_update_error_code(why));
    run(JOB_ABORT, NULL, 0);
    fail(why);
}

void lp_update_restart(void)
{
    if (s_task == NULL) {
        return;
    }
    s_job.kind = JOB_RESTART;
    xTaskNotifyGive(s_task);
}

void lp_update_read(lp_update_status_t *status)
{
    if (status == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_mux);
    *status = s_status;
    portEXIT_CRITICAL(&s_mux);
}

void lp_update_clear(void)
{
    if (atomic_load(&s_busy)) {
        return;
    }
    portENTER_CRITICAL(&s_mux);
    memset(&s_status, 0, sizeof s_status);
    portEXIT_CRITICAL(&s_mux);
}

/* Read at boot and after the confirmation, not at every status request: reading otadata maps it for a moment, and
 * every flash write waits meanwhile. */
static lp_update_info_t s_info;

static void load_info(lp_update_info_t *info)
{
    memset(info, 0, sizeof *info);
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running != NULL) {
        _Static_assert(sizeof info->slot == sizeof running->label, "the slot holds any partition label");
        memcpy(info->slot, running->label, sizeof info->slot);
        info->slot[sizeof info->slot - 1] = '\0';
        esp_ota_img_states_t state;
        info->pending = esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
    }
    /* The other slot's state, not esp_ota_get_last_invalid_partition, which verifies the whole image. It stays
     * aborted (or invalid) until the next update writes that slot. */
    const esp_partition_t *other = esp_ota_get_next_update_partition(NULL);
    esp_ota_img_states_t other_state;
    esp_app_desc_t desc;
    if (other != NULL && esp_ota_get_state_partition(other, &other_state) == ESP_OK &&
        (other_state == ESP_OTA_IMG_ABORTED || other_state == ESP_OTA_IMG_INVALID) &&
        esp_ota_get_partition_description(other, &desc) == ESP_OK) {
        /* Shown on the page: keep printable ASCII only. */
        size_t n = 0;
        while (n < sizeof info->rolled_back - 1 && desc.version[n] >= 0x20 && desc.version[n] <= 0x7E) {
            info->rolled_back[n] = desc.version[n];
            n++;
        }
        info->rolled_back[n] = '\0';
    }
}

static void refresh_info(void)
{
    lp_update_info_t info;
    load_info(&info);
    portENTER_CRITICAL(&s_mux);
    s_info = info;
    portEXIT_CRITICAL(&s_mux);
}

void lp_update_info(lp_update_info_t *info)
{
    if (info == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_mux);
    *info = s_info;
    portEXIT_CRITICAL(&s_mux);
}

/* In the LVGL task, so the UI has run for 10 s: the new app is good. Writes otadata (one sector, tens of ms). */
static void confirm(lv_timer_t *timer)
{
    (void)timer;
    const esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "This app ran for %u s: it is kept", UPDATE_CONFIRM_MS / 1000u);
        refresh_info();
    } else {
        ESP_LOGE(TAG, "Could not mark this app valid (%s); a reset goes back to the previous one",
                 esp_err_to_name(err));
    }
}

void lp_update_confirm_later(void)
{
    refresh_info();
    lp_update_info_t info;
    lp_update_info(&info);
    if (info.rolled_back[0] != '\0') {
        ESP_LOGW(TAG, "The update to %s did not start: back on %s", info.rolled_back, esp_app_get_description()->version);
    }
    if (!info.pending) {
        return;
    }
    lv_timer_t *timer = lv_timer_create(confirm, UPDATE_CONFIRM_MS, NULL);
    if (timer == NULL) {
        ESP_LOGE(TAG, "No timer to confirm this app; it stays pending");
        return;
    }
    lv_timer_set_repeat_count(timer, 1);
    ESP_LOGI(TAG, "New app on %s: confirming it in %u s", info.slot, UPDATE_CONFIRM_MS / 1000u);
}
