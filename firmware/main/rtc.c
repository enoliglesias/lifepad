#include "rtc.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "rtc";

#define RTC_ADDRESS 0x51
#define RTC_SPEED_HZ 400000
/* Touch is read in the LVGL task on the same bus: keep transfers short. */
#define RTC_TIMEOUT_MS 50
#define REG_CONTROL_1 0x00
#define REG_SECONDS 0x04
#define CONTROL_1_STOP (1u << 5)
#define CONTROL_1_12_HOUR (1u << 1)
/* Set by the chip when its oscillator stopped (no backup cell through a power cut): the time is not trusted. */
#define SECONDS_OS (1u << 7)
/* Seconds, minutes, hours, days, weekdays, months, years. */
#define TIME_REGS 7
#define YEAR_BASE 2000u
#define SECONDS_PER_DAY 86400u
/* 1970-01-01 was a Thursday; the chip counts weekdays from Sunday (0). */
#define EPOCH_WEEKDAY 4u

static i2c_master_dev_handle_t s_dev;
/* Two setters at once (the web server and the USB link) write the chip and keep the time in the same order. */
static SemaphoreHandle_t s_set_lock;
static StaticSemaphore_t s_set_lock_buf;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
/* The time read or set last and the esp_timer time it was true at, under s_mux. */
static bool s_set;
static uint32_t s_base_seconds;
static int64_t s_base_us;

static bool bcd_ok(uint8_t value)
{
    return (value & 0x0Fu) <= 9u && (value >> 4) <= 9u;
}

static uint8_t from_bcd(uint8_t value)
{
    return (uint8_t)((value >> 4) * 10u + (value & 0x0Fu));
}

static uint8_t to_bcd(unsigned value)
{
    return (uint8_t)(((value / 10u) << 4) | (value % 10u));
}

/* The chip's time registers as a clock; false when the oscillator stopped or they hold no valid time. */
static bool decode(const uint8_t regs[TIME_REGS], lp_clock_t *clock)
{
    if ((regs[0] & SECONDS_OS) != 0) {
        return false;
    }
    const uint8_t second = regs[0] & 0x7Fu;
    const uint8_t minute = regs[1] & 0x7Fu;
    const uint8_t hour = regs[2] & 0x3Fu;
    const uint8_t day = regs[3] & 0x3Fu;
    const uint8_t month = regs[5] & 0x1Fu;
    const uint8_t year = regs[6];
    if (!bcd_ok(second) || !bcd_ok(minute) || !bcd_ok(hour) || !bcd_ok(day) || !bcd_ok(month) || !bcd_ok(year)) {
        return false;
    }
    const lp_clock_t read = {
        .year = (uint16_t)(YEAR_BASE + from_bcd(year)),
        .month = from_bcd(month),
        .day = from_bcd(day),
        .hour = from_bcd(hour),
        .minute = from_bcd(minute),
        .second = from_bcd(second),
    };
    if (!lp_clock_valid(&read)) {
        return false;
    }
    *clock = read;
    return true;
}

static void keep(uint32_t seconds, int64_t at_us)
{
    portENTER_CRITICAL(&s_mux);
    s_set = true;
    s_base_seconds = seconds;
    s_base_us = at_us;
    portEXIT_CRITICAL(&s_mux);
}

static esp_err_t read_regs(uint8_t reg, uint8_t *out, size_t len)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, out, len, RTC_TIMEOUT_MS);
}

/* Clears STOP (the clock would not run) and 12-hour mode (the hours would not read as 0-23); the rest, such as the
 * crystal's load capacitance, stays as the board left it. `changed` tells whether either was set: the time read then
 * is stale (stopped) or in another format, so it is not trusted. */
static esp_err_t start_counting(bool *changed)
{
    uint8_t control = 0;
    *changed = false;
    ESP_RETURN_ON_ERROR(read_regs(REG_CONTROL_1, &control, 1), TAG, "read control");
    if ((control & (CONTROL_1_STOP | CONTROL_1_12_HOUR)) == 0) {
        return ESP_OK;
    }
    *changed = true;
    const uint8_t write[2] = {REG_CONTROL_1, (uint8_t)(control & ~(CONTROL_1_STOP | CONTROL_1_12_HOUR))};
    ESP_LOGW(TAG, "Control_1 was 0x%02x; clearing STOP and 12-hour mode", control);
    return i2c_master_transmit(s_dev, write, sizeof write, RTC_TIMEOUT_MS);
}

esp_err_t lp_rtc_init(i2c_master_bus_handle_t bus)
{
    ESP_RETURN_ON_FALSE(bus != NULL, ESP_ERR_INVALID_ARG, TAG, "no bus");
    ESP_RETURN_ON_FALSE(s_dev == NULL, ESP_ERR_INVALID_STATE, TAG, "already called");
    const i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = RTC_ADDRESS,
        .scl_speed_hz = RTC_SPEED_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &config, &s_dev), TAG, "device");
    s_set_lock = xSemaphoreCreateMutexStatic(&s_set_lock_buf);
    uint8_t regs[TIME_REGS] = {0};
    bool reconfigured = false;
    esp_err_t err = start_counting(&reconfigured);
    if (err == ESP_OK) {
        err = read_regs(REG_SECONDS, regs, sizeof regs);
    }
    if (err != ESP_OK) {
        i2c_master_bus_rm_device(s_dev);
        s_dev = NULL;
        return err;
    }
    const int64_t now_us = esp_timer_get_time();
    lp_clock_t clock;
    uint32_t seconds = 0;
    char text[LP_CLOCK_TEXT_SIZE];
    if (reconfigured) {
        ESP_LOGW(TAG, "Clock not set: it was stopped or in 12-hour mode");
    } else if (decode(regs, &clock) && lp_clock_to_seconds(&clock, &seconds) &&
               lp_clock_format(&clock, text, sizeof text) > 0) {
        keep(seconds, now_us);
        ESP_LOGI(TAG, "Clock: %s", text);
    } else if ((regs[0] & SECONDS_OS) != 0) {
        ESP_LOGW(TAG, "Clock not set: its oscillator stopped (no backup cell through a power cut?)");
    } else {
        ESP_LOGW(TAG, "Clock not set: it holds no valid time");
    }
    return ESP_OK;
}

bool lp_rtc_read(uint32_t *seconds)
{
    if (seconds == NULL) {
        return false;
    }
    portENTER_CRITICAL(&s_mux);
    const bool set = s_set;
    const uint32_t base = s_base_seconds;
    const int64_t base_us = s_base_us;
    portEXIT_CRITICAL(&s_mux);
    if (!set) {
        return false;
    }
    const int64_t elapsed_us = esp_timer_get_time() - base_us;
    *seconds = base + (uint32_t)(elapsed_us > 0 ? elapsed_us / 1000000 : 0);
    return true;
}

bool lp_rtc_text(char out[LP_CLOCK_TEXT_SIZE])
{
    uint32_t seconds = 0;
    lp_clock_t clock;
    return out != NULL && lp_rtc_read(&seconds) && lp_clock_from_seconds(seconds, &clock) &&
           lp_clock_format(&clock, out, LP_CLOCK_TEXT_SIZE) > 0;
}

esp_err_t lp_rtc_set(const lp_clock_t *clock)
{
    uint32_t seconds = 0;
    char text[LP_CLOCK_TEXT_SIZE];
    ESP_RETURN_ON_FALSE(lp_clock_to_seconds(clock, &seconds) && lp_clock_format(clock, text, sizeof text) > 0,
                        ESP_ERR_INVALID_ARG, TAG, "invalid time");
    ESP_RETURN_ON_FALSE(s_dev != NULL, ESP_ERR_INVALID_STATE, TAG, "not started");
    /* One transaction from the seconds register on (the chip advances the address); writing the seconds clears OS. */
    const uint8_t write[1 + TIME_REGS] = {
        REG_SECONDS,
        to_bcd(clock->second),
        to_bcd(clock->minute),
        to_bcd(clock->hour),
        to_bcd(clock->day),
        (uint8_t)((seconds / SECONDS_PER_DAY + EPOCH_WEEKDAY) % 7u),
        to_bcd(clock->month),
        to_bcd(clock->year - YEAR_BASE),
    };
    xSemaphoreTake(s_set_lock, portMAX_DELAY);
    const esp_err_t err = i2c_master_transmit(s_dev, write, sizeof write, RTC_TIMEOUT_MS);
    if (err == ESP_OK) {
        keep(seconds, esp_timer_get_time());
    }
    xSemaphoreGive(s_set_lock);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Clock not set (%s); keeping the previous time", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "Clock set to %s", text);
    return ESP_OK;
}
