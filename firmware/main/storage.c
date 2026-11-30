#include "storage.h"

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

/* Core 0, below lp_board: an NVS write may wait for a page erase, and nothing waits for it. The stack is not
 * measured yet: NVS takes about 3 KB at its peak, and logging runs after it returns. */
#define STORAGE_TASK_STACK 6144
#define STORAGE_TASK_PRIORITY 1
#define STORAGE_TASK_CORE 0
/* A failed write is tried again after 1 s, then 2, 4... up to 60 s: every try uses NVS entries, so a flash that
 * keeps failing is not worn down faster. A new copy is written at once. */
#define STORAGE_RETRY_MIN_MS 1000
#define STORAGE_RETRY_MAX_MS 60000
/* Writes up to this long are not logged; a page erase takes longer. */
#define STORAGE_SLOW_MS 20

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
    uint32_t retry_ms;   /* 0, or the wait after the last failed write */
    TickType_t retry_at; /* when a pending `copy` is due */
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
static bool s_started; /* lp_storage_init ran, even if it failed */
static bool s_open;    /* ... and succeeded */
static TaskHandle_t s_task;
static atomic_uint s_saves;
static atomic_uint s_failed;
/* One bit per blob the task holds but has not stored yet, for lp_storage_idle. */
static atomic_uint s_pending;
_Static_assert(BLOB_COUNT <= 32, "one bit per blob");

static void set_pending(blob_t *blob, bool pending)
{
    blob->pending = pending;
    const unsigned bit = 1u << (unsigned)(blob - s_blobs);
    if (pending) {
        atomic_fetch_or(&s_pending, bit);
    } else {
        atomic_fetch_and(&s_pending, ~bit);
    }
}

static void write_blob(blob_t *blob)
{
    const int64_t start = esp_timer_get_time();
    esp_err_t err = nvs_set_blob(s_nvs, blob->key, blob->copy, blob->size);
    if (err == ESP_OK) {
        err = nvs_commit(s_nvs);
    }
    if (err == ESP_OK) {
        const unsigned ms = (unsigned)((esp_timer_get_time() - start) / 1000);
        if (blob->retry_ms != 0) {
            ESP_LOGI(TAG, "Saved %s again", blob->key);
        } else if (ms > STORAGE_SLOW_MS) {
            ESP_LOGI(TAG, "Saving %s took %u ms", blob->key, ms);
        }
        set_pending(blob, false);
        blob->retry_ms = 0;
        atomic_fetch_add(&s_saves, 1);
        return;
    }
    atomic_fetch_add(&s_failed, 1);
    if (blob->retry_ms == 0) {
        ESP_LOGW(TAG, "Saving %s failed (%s), retrying", blob->key, esp_err_to_name(err));
        blob->retry_ms = STORAGE_RETRY_MIN_MS;
    } else if (blob->retry_ms < STORAGE_RETRY_MAX_MS) {
        blob->retry_ms = blob->retry_ms * 2 > STORAGE_RETRY_MAX_MS ? STORAGE_RETRY_MAX_MS : blob->retry_ms * 2;
    }
    blob->retry_at = xTaskGetTickCount() + pdMS_TO_TICKS(blob->retry_ms);
}

/* Ticks until the first pending blob is due: 0 when one already is, portMAX_DELAY when none is pending. */
static TickType_t next_wait(TickType_t now)
{
    TickType_t wait = portMAX_DELAY;
    for (int i = 0; i < BLOB_COUNT; i++) {
        const blob_t *blob = &s_blobs[i];
        if (blob->pending) {
            const int32_t left = (int32_t)(blob->retry_at - now);
            const TickType_t ticks = left > 0 ? (TickType_t)left : 0;
            wait = ticks < wait ? ticks : wait;
        }
    }
    return wait;
}

static void storage_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, next_wait(xTaskGetTickCount()));
        const TickType_t now = xTaskGetTickCount();
        for (int i = 0; i < BLOB_COUNT; i++) {
            blob_t *blob = &s_blobs[i];
            /* Marked before a copy leaves the queue, so lp_storage_idle never sees it in neither place. */
            const bool was_pending = blob->pending;
            set_pending(blob, true);
            if (xQueueReceive(blob->queue, blob->copy, 0) == pdTRUE) {
                blob->retry_at = now;
            } else if (!was_pending) {
                set_pending(blob, false);
            }
            if (blob->pending && (int32_t)(now - blob->retry_at) >= 0) {
                write_blob(blob);
            }
        }
    }
}

esp_err_t lp_storage_init(void)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "storage already started");
    s_started = true;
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

static bool queue_blob(const blob_t *blob, const void *data)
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

bool lp_storage_idle(void)
{
    if (!s_open) {
        return true;
    }
    for (int i = 0; i < BLOB_COUNT; i++) {
        if (uxQueueMessagesWaiting(s_blobs[i].queue) != 0) {
            return false;
        }
    }
    return atomic_load(&s_pending) == 0;
}

void lp_storage_stats(lp_storage_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    nvs_stats_t nvs = {0};
    if (!s_open || nvs_get_stats(STORAGE_PARTITION, &nvs) != ESP_OK) {
        memset(&nvs, 0, sizeof nvs);
    }
    stats->used = (uint32_t)nvs.used_entries;
    stats->free = (uint32_t)nvs.free_entries;
    stats->total = (uint32_t)nvs.total_entries;
    stats->saves = atomic_load(&s_saves);
    stats->failed = atomic_load(&s_failed);
}
