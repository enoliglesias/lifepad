#include "storage.h"

#include <stddef.h>
#include <stdint.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "storage";

#define STORAGE_PARTITION "lp_state"
#define STORAGE_NAMESPACE "lifepad"

/* Core 0, below lp_board: an NVS write may wait for a page erase, and nothing waits for it. */
#define STORAGE_TASK_STACK 4096
#define STORAGE_TASK_PRIORITY 1
#define STORAGE_TASK_CORE 0
#define STORAGE_RETRY_MS 1000

typedef enum {
    BLOB_GAME,
    BLOB_RECORDS,
    BLOB_COUNT
} blob_id_t;

typedef struct {
    const char *key;
    size_t size;
    uint8_t *slot;       /* the one-item queue's storage: the latest copy not yet taken by the task */
    uint8_t *copy;       /* the copy the task writes, kept while a write fails */
    QueueHandle_t queue;
    bool pending;        /* `copy` is not stored yet */
    bool failing;        /* the last write of `copy` failed (logged once per streak) */
} blob_t;

static uint8_t s_game_slot[sizeof(lp_save_t)];
static uint8_t s_game_copy[sizeof(lp_save_t)];
static uint8_t s_records_slot[sizeof(lp_records_save_t)];
static uint8_t s_records_copy[sizeof(lp_records_save_t)];
static StaticQueue_t s_queues[BLOB_COUNT];

static blob_t s_blobs[BLOB_COUNT] = {
    [BLOB_GAME] = {.key = "game", .size = sizeof(lp_save_t), .slot = s_game_slot, .copy = s_game_copy},
    [BLOB_RECORDS] = {.key = "records", .size = sizeof(lp_records_save_t), .slot = s_records_slot, .copy = s_records_copy},
};

static nvs_handle_t s_nvs;
static bool s_open;
static TaskHandle_t s_task;

static void write_blob(blob_t *blob)
{
    const int64_t start = esp_timer_get_time();
    esp_err_t err = nvs_set_blob(s_nvs, blob->key, blob->copy, blob->size);
    if (err == ESP_OK) {
        err = nvs_commit(s_nvs);
    }
    blob->pending = err != ESP_OK;
    if (blob->pending) {
        if (!blob->failing) {
            ESP_LOGW(TAG, "Saving %s failed (%s), retrying", blob->key, esp_err_to_name(err));
        }
    } else {
        /* One line per write, with its time: the flash's effect on the panel is still to be measured. */
        ESP_LOGI(TAG, "Saved %s (%u bytes) in %u ms", blob->key, (unsigned)blob->size,
                 (unsigned)((esp_timer_get_time() - start) / 1000));
    }
    blob->failing = blob->pending;
}

static void storage_task(void *arg)
{
    (void)arg;
    for (;;) {
        bool pending = false;
        for (int i = 0; i < BLOB_COUNT; i++) {
            pending = pending || s_blobs[i].pending;
        }
        ulTaskNotifyTake(pdTRUE, pending ? pdMS_TO_TICKS(STORAGE_RETRY_MS) : portMAX_DELAY);
        for (int i = 0; i < BLOB_COUNT; i++) {
            blob_t *blob = &s_blobs[i];
            if (xQueueReceive(blob->queue, blob->copy, 0) == pdTRUE) {
                blob->pending = true;
            }
            if (blob->pending) {
                write_blob(blob);
            }
        }
    }
}

esp_err_t lp_storage_init(void)
{
    ESP_RETURN_ON_FALSE(!s_open, ESP_ERR_INVALID_STATE, TAG, "storage already started");
    esp_err_t err = nvs_flash_init_partition(STORAGE_PARTITION);
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Erasing the %s partition (%s): its saves are lost", STORAGE_PARTITION, esp_err_to_name(err));
        ESP_RETURN_ON_ERROR(nvs_flash_erase_partition(STORAGE_PARTITION), TAG, "erase");
        err = nvs_flash_init_partition(STORAGE_PARTITION);
    }
    ESP_RETURN_ON_ERROR(err, TAG, "partition %s", STORAGE_PARTITION);
    ESP_RETURN_ON_ERROR(nvs_open_from_partition(STORAGE_PARTITION, STORAGE_NAMESPACE, NVS_READWRITE, &s_nvs), TAG,
                        "namespace %s", STORAGE_NAMESPACE);
    for (int i = 0; i < BLOB_COUNT; i++) {
        blob_t *blob = &s_blobs[i];
        blob->queue = xQueueCreateStatic(1, blob->size, blob->slot, &s_queues[i]);
    }
    TaskHandle_t task = NULL;
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(storage_task, "lp_storage", STORAGE_TASK_STACK, NULL,
                                                STORAGE_TASK_PRIORITY, &task, STORAGE_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "storage task");
    s_task = task;
    s_open = true;
    return ESP_OK;
}

static bool load_blob(const blob_t *blob, void *out)
{
    if (!s_open || out == NULL) {
        return false;
    }
    size_t len = 0;
    esp_err_t err = nvs_get_blob(s_nvs, blob->key, NULL, &len);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "No saved %s", blob->key);
        return false;
    }
    if (err == ESP_OK && len != blob->size) {
        ESP_LOGW(TAG, "Saved %s has %u bytes, not %u: ignored", blob->key, (unsigned)len, (unsigned)blob->size);
        return false;
    }
    if (err == ESP_OK) {
        err = nvs_get_blob(s_nvs, blob->key, out, &len);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Could not read the saved %s (%s)", blob->key, esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "Loaded %s", blob->key);
    return true;
}

static bool queue_blob(blob_t *blob, const void *data)
{
    if (!s_open || data == NULL) {
        return false;
    }
    xQueueOverwrite(blob->queue, data);
    xTaskNotifyGive(s_task);
    return true;
}

bool lp_storage_load(lp_save_t *save)
{
    return load_blob(&s_blobs[BLOB_GAME], save);
}

bool lp_storage_load_records(lp_records_save_t *save)
{
    return load_blob(&s_blobs[BLOB_RECORDS], save);
}

bool lp_storage_save(const lp_save_t *save)
{
    return queue_blob(&s_blobs[BLOB_GAME], save);
}

bool lp_storage_save_records(const lp_records_save_t *save)
{
    return queue_blob(&s_blobs[BLOB_RECORDS], save);
}
