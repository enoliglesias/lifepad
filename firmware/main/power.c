#include "power.h"

#include <stdbool.h>

#include "board.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "remote.h"
#include "sdcard.h"
#include "storage.h"
#include "wifi.h"

static const char *TAG = "power";

#define POWER_TASK_STACK 4096
#define POWER_TASK_PRIORITY 3
#define POWER_TASK_CORE 0
/* The UI asked for its last saves just before: NVS and card writes take tens to hundreds of ms. */
#define FLUSH_MS 3000
#define STEP_MS 20
/* Stopping Wi-Fi (the server waits for a slow phone) takes this long at most before the saves are waited for. */
#define WIFI_STOP_MS 2000
/* Still running this long after the key was released: the power stays (USB). */
#define STILL_POWERED_MS 500

static TaskHandle_t s_task;

static bool wifi_off(void)
{
    lp_wifi_status_t status;
    return !lp_wifi_read(&status) || status.state == LP_WIFI_OFF || status.state == LP_WIFI_FAILED;
}

/* Wi-Fi first, so nothing it does (a phone's request, its own NVS write) starts after the saves were waited for. */
static void stop_wifi(void)
{
    lp_wifi_stop();
    for (int waited = 0; waited < WIFI_STOP_MS && !wifi_off(); waited += STEP_MS) {
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
    }
}

/* Returns whether everything went idle in time; otherwise logs what was still busy. */
static bool wait_for_saves(void)
{
    for (int waited = 0; waited < FLUSH_MS; waited += STEP_MS) {
        if (lp_storage_idle() && lp_sdcard_idle() && lp_wifi_idle()) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
    }
    ESP_LOGW(TAG, "Still busy after %d ms:%s%s%s", FLUSH_MS, lp_storage_idle() ? "" : " storage",
             lp_sdcard_idle() ? "" : " card", lp_wifi_idle() ? "" : " Wi-Fi");
    return false;
}

static void power_task(void *arg)
{
    (void)arg;
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    const int64_t start_us = esp_timer_get_time();
    /* Before Wi-Fi: its stop lets Bluetooth on again otherwise. */
    lp_remote_pause(LP_REMOTE_PAUSE_POWER);
    stop_wifi();
    wait_for_saves();
    ESP_LOGI(TAG, "Switching off (Wi-Fi and saves took %lld ms)", (long long)((esp_timer_get_time() - start_us) / 1000));
    if (!lp_board_release_power()) {
        ESP_LOGW(TAG, "The power hold may still be on");
    }
    /* On battery the key holds the power on while pressed, so the power goes once it is released: no time limit. On
     * USB the screen is already dark, and sleeping with the key down would only wake at once. */
    while (lp_board_power_key()) {
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
    }
    vTaskDelay(pdMS_TO_TICKS(STILL_POWERED_MS));
    ESP_LOGI(TAG, "Still powered: sleeping until the key");
    lp_board_sleep_until_key();
}

esp_err_t lp_power_init(void)
{
    ESP_RETURN_ON_FALSE(s_task == NULL, ESP_ERR_INVALID_STATE, TAG, "power task already started");
    TaskHandle_t task = NULL;
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(power_task, "lp_power", POWER_TASK_STACK, NULL, POWER_TASK_PRIORITY,
                                                &task, POWER_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "power task");
    s_task = task;
    return ESP_OK;
}

void lp_power_off(void)
{
    if (s_task != NULL) {
        xTaskNotifyGive(s_task);
    }
}
