#include "status.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "display.h"
#include "driver/temperature_sensor.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_lvgl_port.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lifepad/export.h"
#include "lifepad/ui.h"
#include "lvgl.h"
#include "rtc.h"
#include "sdcard.h"
#include "storage.h"
#include "update.h"
#include "wifi.h"

#define STATUS_TASKS_MAX 32
#define STATUS_LOCK_MS 1000

static EXT_RAM_BSS_ATTR TaskStatus_t s_tasks[STATUS_TASKS_MAX];
static EXT_RAM_BSS_ATTR char s_game[LP_EXPORT_GAME_MAX];

typedef struct {
    char *out;
    size_t size;
    size_t len;
    bool full;
} json_t;

static void put(json_t *j, const char *format, ...)
{
    if (j->full) {
        return;
    }
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(j->out + j->len, j->size - j->len, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= j->size - j->len) {
        j->full = true;
        return;
    }
    j->len += (size_t)n;
}

/* A JSON string from text the board does not control (the card's name), with quotes, backslashes and control
 * characters escaped. */
static void put_string(json_t *j, const char *s, size_t max)
{
    put(j, "\"");
    for (size_t i = 0; i < max && s[i] != '\0'; i++) {
        const unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            put(j, "\\%c", c);
        } else if (c < 0x20) {
            put(j, "\\u%04x", c);
        } else {
            put(j, "%c", c);
        }
    }
    put(j, "\"");
}

static const char *reset_reason(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
        return "power on";
    case ESP_RST_EXT:
        return "reset pin";
    case ESP_RST_SW:
        return "restart";
    case ESP_RST_PANIC:
        return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return "watchdog";
    case ESP_RST_DEEPSLEEP:
        return "deep sleep";
    case ESP_RST_BROWNOUT:
        return "brownout";
    case ESP_RST_USB:
        return "USB";
    case ESP_RST_JTAG:
        return "JTAG";
    default:
        return "unknown";
    }
}

/* Installed at the first call: the sensor draws nothing until asked. -1000 when it cannot be read. */
static float temperature(void)
{
    static temperature_sensor_handle_t s_sensor;
    static bool s_tried;
    if (!s_tried) {
        s_tried = true;
        const temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(10, 80);
        if (temperature_sensor_install(&config, &s_sensor) != ESP_OK || temperature_sensor_enable(s_sensor) != ESP_OK) {
            s_sensor = NULL;
        }
    }
    float celsius;
    return s_sensor != NULL && temperature_sensor_get_celsius(s_sensor, &celsius) == ESP_OK ? celsius : -1000.0f;
}

static void put_firmware(json_t *j)
{
    const esp_app_desc_t *app = esp_app_get_description();
    char sha[17];
    esp_app_get_elf_sha256(sha, sizeof sha);
    const esp_partition_t *partition = esp_ota_get_running_partition();
    put(j, "\"firmware\":{\"version\":\"%s\",\"built\":\"%s %s\",\"idf\":\"%s\",\"lvgl\":\"%d.%d.%d\",", app->version,
        app->date, app->time, esp_get_idf_version(), LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
    put(j, "\"app_partition\":%lu,\"sha\":\"%s\",", (unsigned long)(partition != NULL ? partition->size : 0), sha);
    lp_update_info_t update;
    lp_update_info(&update);
    /* The slot is a partition label and the version printable ASCII (lp_update_info keeps nothing else). */
    put(j, "\"slot\":\"%s\",\"pending\":%s,\"rolled_back\":", update.slot, update.pending ? "true" : "false");
    if (update.rolled_back[0] != '\0') {
        put_string(j, update.rolled_back, sizeof update.rolled_back);
    } else {
        put(j, "null");
    }
    put(j, "}");
}

static void put_chip(json_t *j)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash = 0;
    esp_flash_get_size(NULL, &flash);
    uint8_t mac[6] = {0};
    esp_efuse_mac_get_default(mac);
    put(j, ",\"chip\":{\"model\":\"ESP32-S3\",\"revision\":\"%d.%d\",\"cores\":%d,\"mhz\":%d,\"flash\":%lu,\"psram\":%u,",
        chip.revision / 100, chip.revision % 100, chip.cores, CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ, (unsigned long)flash,
        (unsigned)esp_psram_get_size());
    put(j, "\"mac\":\"" MACSTR "\",\"temp_c\":%.1f}", MAC2STR(mac), (double)temperature());
}

static void put_heap(json_t *j, const char *name, uint32_t caps)
{
    put(j, "\"%s\":{\"free\":%u,\"min\":%u,\"largest\":%u}", name, (unsigned)heap_caps_get_free_size(caps),
        (unsigned)heap_caps_get_minimum_free_size(caps), (unsigned)heap_caps_get_largest_free_block(caps));
}

/* Each task's share of the CPU since the previous call, found by its task number. */
static void put_tasks(json_t *j)
{
    static struct {
        UBaseType_t number;
        configRUN_TIME_COUNTER_TYPE counter;
    } s_prev[STATUS_TASKS_MAX];
    static configRUN_TIME_COUNTER_TYPE s_prev_total;
    put(j, ",\"tasks\":[");
    configRUN_TIME_COUNTER_TYPE total = 0;
    const UBaseType_t count = uxTaskGetSystemState(s_tasks, STATUS_TASKS_MAX, &total);
    const configRUN_TIME_COUNTER_TYPE span = total - s_prev_total;
    for (UBaseType_t i = 0; i < count; i++) {
        const TaskStatus_t *t = &s_tasks[i];
        configRUN_TIME_COUNTER_TYPE before = 0;
        for (size_t k = 0; k < STATUS_TASKS_MAX; k++) {
            if (s_prev[k].number == t->xTaskNumber) {
                before = s_prev[k].counter;
                break;
            }
        }
        /* The total is the time elapsed, so this is the share of one core; 64-bit, since a 32-bit microsecond
         * delta times 100 overflows after 43 s without a refresh. */
        const unsigned cpu = span > 0 ? (unsigned)((uint64_t)(t->ulRunTimeCounter - before) * 100u / span) : 0;
        put(j, "%s{\"name\":\"%s\",\"priority\":%u,\"stack_left\":%lu,\"cpu\":%u}", i == 0 ? "" : ",", t->pcTaskName,
            (unsigned)t->uxCurrentPriority, (unsigned long)t->usStackHighWaterMark, cpu > 100 ? 100 : cpu);
    }
    put(j, "]");
    memset(s_prev, 0, sizeof s_prev);
    for (UBaseType_t i = 0; i < count && i < STATUS_TASKS_MAX; i++) {
        s_prev[i].number = s_tasks[i].xTaskNumber;
        s_prev[i].counter = s_tasks[i].ulRunTimeCounter;
    }
    s_prev_total = total;
}

static void put_display(json_t *j)
{
    static uint32_t s_frames;
    static int64_t s_at;
    const uint32_t frames = lp_display_frames();
    const int64_t now = esp_timer_get_time();
    const unsigned fps = s_at != 0 && now > s_at ? (unsigned)((uint64_t)(frames - s_frames) * 1000000u / (uint64_t)(now - s_at)) : 0;
    s_frames = frames;
    s_at = now;
    const uint8_t backlight = lp_board_backlight();
    put(j, ",\"display\":{\"fps\":%u,\"backlight\":%u,\"state\":\"%s\",\"touch_points\":%d}", fps, (unsigned)backlight,
        backlight == 0 ? "asleep" : "awake", CONFIG_ESP_LCD_TOUCH_MAX_POINTS);
}

static void put_storage(json_t *j)
{
    lp_storage_stats_t s;
    lp_storage_stats(&s);
    put(j, ",\"storage\":{\"used\":%u,\"free\":%u,\"total\":%u,\"saves\":%u,\"failed\":%u}", (unsigned)s.used,
        (unsigned)s.free, (unsigned)s.total, (unsigned)s.saves, (unsigned)s.failed);
}

static void put_card(json_t *j)
{
    lp_sdcard_info_t card;
    lp_sdcard_info(&card);
    if (!card.ready) {
        put(j, ",\"card\":{\"mounted\":false}");
        return;
    }
    put(j, ",\"card\":{\"mounted\":true,\"name\":");
    put_string(j, card.name, sizeof card.name);
    put(j, ",\"size\":%llu,\"free\":%llu,\"files\":[", (unsigned long long)card.size, (unsigned long long)card.free);
    bool first = true;
    if (card.games_size >= 0) {
        put(j, "{\"name\":\"GAMES.CSV\",\"size\":%ld}", card.games_size);
        first = false;
    }
    if (card.settings_size >= 0) {
        put(j, "%s{\"name\":\"SETTINGS.TXT\",\"size\":%ld}", first ? "" : ",", card.settings_size);
    }
    put(j, "],\"last_write_ok\":%s}", card.last_write < 0 ? "null" : card.last_write > 0 ? "true" : "false");
}

static void put_wifi(json_t *j)
{
    lp_wifi_status_t wifi = {0};
    lp_wifi_read(&wifi);
    put(j, ",\"wifi\":{\"network\":\"%s\",\"channel\":%u,\"requests\":%lu,\"phones\":[", wifi.name,
        (unsigned)lp_wifi_channel(), (unsigned long)lp_wifi_requests());
    wifi_sta_list_t phones;
    if (wifi.state == LP_WIFI_ON && esp_wifi_ap_get_sta_list(&phones) == ESP_OK) {
        for (int i = 0; i < phones.num; i++) {
            /* Only the ends of the address: enough to tell two phones apart. */
            const uint8_t *m = phones.sta[i].mac;
            put(j, "%s{\"mac\":\"%02x:..:%02x\",\"rssi\":%d}", i == 0 ? "" : ",", m[0], m[5], phones.sta[i].rssi);
        }
    }
    put(j, "]}");
}

/* The game and the LVGL pool live in LVGL's context: read together under one lock, written in their places. */
typedef struct {
    bool read;
    lv_mem_monitor_t pool;
    char *game; /* NUL-terminated JSON, or "" without a game */
} ui_state_t;

static void read_ui(ui_state_t *ui)
{
    ui->read = false;
    ui->game = s_game;
    if (!lvgl_port_lock(STATUS_LOCK_MS)) {
        return;
    }
    lv_mem_monitor(&ui->pool);
    if (lp_ui_game_json(s_game, LP_EXPORT_GAME_MAX) == 0) {
        s_game[0] = '\0';
    }
    lvgl_port_unlock();
    ui->read = true;
}

size_t lp_status_json(char *out, size_t size)
{
    if (out == NULL || size == 0) {
        return 0;
    }
    json_t j = {out, size, 0, false};
    put(&j, "{");
    put_firmware(&j);
    put_chip(&j);
    char clock[LP_CLOCK_TEXT_SIZE];
    const bool clock_set = lp_rtc_text(clock);
    put(&j, ",\"running\":{\"uptime_s\":%llu,\"reset\":\"%s\",\"clock\":%s%s%s}",
        (unsigned long long)(esp_timer_get_time() / 1000000), reset_reason(), clock_set ? "\"" : "",
        clock_set ? clock : "null", clock_set ? "\"" : "");
    ui_state_t ui;
    read_ui(&ui);
    put(&j, ",\"memory\":{");
    put_heap(&j, "internal", MALLOC_CAP_INTERNAL);
    put(&j, ",");
    put_heap(&j, "psram", MALLOC_CAP_SPIRAM);
    if (ui.read) {
        put(&j, ",\"lvgl\":{\"used\":%u,\"free\":%u,\"largest\":%u,\"frag\":%u}",
            (unsigned)(ui.pool.total_size - ui.pool.free_size), (unsigned)ui.pool.free_size,
            (unsigned)ui.pool.free_biggest_size, (unsigned)ui.pool.frag_pct);
    }
    put(&j, "}");
    put_tasks(&j);
    put_display(&j);
    put_storage(&j);
    put_card(&j);
    lp_board_battery_t battery;
    if (lp_board_battery(&battery)) {
        put(&j, ",\"battery\":{\"cell\":%s,\"level\":%u,\"mv\":%u,\"raw\":%u,\"spread\":%u,\"charging\":%s,\"usb\":%s}",
            battery.cell ? "true" : "false", (unsigned)battery.percent, (unsigned)battery.mv, (unsigned)battery.raw,
            (unsigned)battery.spread, battery.charging ? "true" : "false", battery.usb ? "true" : "false");
    } else {
        put(&j, ",\"battery\":null");
    }
    put_wifi(&j);
    put(&j, ",\"game\":%s}", ui.read && ui.game[0] != '\0' ? ui.game : "null");
    if (j.full) {
        /* Never half a text: the caller gets an empty one. */
        out[0] = '\0';
        return 0;
    }
    return j.len;
}
