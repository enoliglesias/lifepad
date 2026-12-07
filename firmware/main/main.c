/* Lifepad on the Waveshare ESP32-S3-Touch-LCD-4 Rev 4.0: brings the board up and runs the same screens as the
 * simulator. */
#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "bootloader_random.h"
#include "display.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lifepad/ui.h"
#include "logring.h"
#include "power.h"
#include "remote.h"
#include "rtc.h"
#include "lvgl.h"
#include "sdcard.h"
#include "storage.h"
#include "update.h"
#include "usblink.h"
#include "wifi.h"

static const char *TAG = "lifepad";

/* The radio is off, so esp_random() draws real entropy only while the bootloader's source is enabled around it. */
static uint32_t hardware_seed(void)
{
    bootloader_random_enable();
    const uint32_t seed = esp_random();
    bootloader_random_disable();
    return seed;
}

/* Called holding the LVGL lock, right after the screens are built. */
static void log_memory(void)
{
    lv_mem_monitor_t pool;
    lv_mem_monitor(&pool);
    ESP_LOGI(TAG, "LVGL pool: %u of %u bytes used, %u free, largest free block %u", (unsigned)(pool.total_size - pool.free_size),
             (unsigned)pool.total_size, (unsigned)pool.free_size, (unsigned)pool.free_biggest_size);
    ESP_LOGI(TAG, "Heap: %u bytes free in internal RAM (%u lowest since boot), %u in PSRAM; main task stack: %u bytes never used",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
}

void app_main(void)
{
    /* First, so the status page's log holds the whole boot. */
    if (lp_logring_init() != ESP_OK) {
        ESP_LOGW(TAG, "No log ring; the status page shows no log");
    }
    lp_board_t board;
    esp_err_t err = lp_board_init(&board);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "The board did not start (%s); stopping", esp_err_to_name(err));
        return;
    }
    /* Optional: without a clock, games are numbered instead of dated. */
    const esp_err_t clock_err = lp_rtc_init(board.i2c);
    if (clock_err != ESP_OK) {
        ESP_LOGW(TAG, "No clock (%s); games are numbered", esp_err_to_name(clock_err));
    }
    err = lp_display_start(&board);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LVGL did not start (%s); stopping", esp_err_to_name(err));
        return;
    }

    static lp_game_t game;
    static lp_settings_t settings;
    static lp_ui_platform_t platform = {
        .set_backlight = lp_board_set_backlight,
        .play_sound = lp_board_play_sound,
        .read_battery = lp_board_read_battery,
        .read_power_key = lp_board_power_key,
    };
    platform.build_date = esp_app_get_description()->date;
    if (clock_err == ESP_OK) {
        platform.read_time = lp_rtc_read;
    }
    /* Without storage the board still plays; it only forgets everything when switched off. */
    err = lp_storage_init();
    if (err == ESP_OK) {
        platform.load = lp_storage_load;
        platform.save = lp_storage_save;
        platform.load_records = lp_storage_load_records;
        platform.save_records = lp_storage_save_records;
    } else {
        ESP_LOGE(TAG, "Storage did not start (%s); nothing will be saved", esp_err_to_name(err));
    }
    /* Optional too, and after the panel: the card shares its init lines. lp_sdcard_mount logs why a card is not used. */
    if (lp_sdcard_mount(board.panel) == ESP_OK) {
        platform.archive_game = lp_sdcard_archive;
        platform.load_backup = lp_sdcard_load_backup;
        platform.save_backup = lp_sdcard_save_backup;
    }
    /* Optional: without it, Settings → Wi-Fi says the board has none. */
    err = lp_wifi_init();
    if (err == ESP_OK) {
        platform.wifi_start = lp_wifi_start;
        platform.wifi_stop = lp_wifi_stop;
        platform.read_wifi = lp_wifi_read;
        platform.wifi_same = lp_wifi_same;
    } else {
        ESP_LOGE(TAG, "Wi-Fi did not start (%s); no companion page", esp_err_to_name(err));
    }
    /* Optional too: without it there are no screenshots over USB. */
    err = lp_usblink_init(board.panel);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No USB link (%s); no screenshots or clock setting over USB", esp_err_to_name(err));
    }
    /* Without it the key still sleeps and wakes the screen, but nothing switches the board off. */
    err = lp_power_init();
    if (err == ESP_OK) {
        platform.power_off = lp_power_off;
    } else {
        ESP_LOGE(TAG, "Power task did not start (%s); the board cannot switch itself off", esp_err_to_name(err));
    }
    /* Optional: without it, Settings → Remote says the board has no Bluetooth. After Wi-Fi, which opens the NVS
     * partition the pairing is kept in. */
    err = lp_remote_init();
    if (err == ESP_OK) {
        platform.read_remote = lp_remote_read;
        platform.remote_search = lp_remote_search;
        platform.remote_search_stop = lp_remote_search_stop;
        platform.remote_pair = lp_remote_pair;
        platform.remote_forget = lp_remote_forget;
    } else {
        ESP_LOGE(TAG, "Remote task did not start (%s); no Bluetooth remote", esp_err_to_name(err));
    }
    lp_settings_defaults(&settings);
    const uint32_t seed = hardware_seed();

    if (!lvgl_port_lock(0)) {
        ESP_LOGE(TAG, "Could not take the LVGL lock; stopping");
        return;
    }
    const bool created = lp_ui_create(&game, &settings, &platform, seed);
    if (created) {
        log_memory();
        lp_update_confirm_later();
    }
    lvgl_port_unlock();
    if (!created) {
        ESP_LOGE(TAG, "Could not build the UI");
    }
    /* After the seed, which needs the radio off. */
    lp_remote_start();
}
