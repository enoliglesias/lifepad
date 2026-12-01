/* The PCF85063 clock (knowledge/architecture/firmware.md, Clock): read once at boot, then kept by esp_timer, so the
 * UI's read_time hook never waits for the I2C bus. */
#ifndef LP_RTC_H
#define LP_RTC_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "lifepad/clock.h"

/* Adds the chip to `bus`, clears its STOP and 12-hour bits if set (the time then counts as not set), and reads the
 * time. Returns ESP_OK when the chip
 * answered, whether or not its time was set (lp_rtc_read tells); ESP_ERR_INVALID_ARG for a NULL bus,
 * ESP_ERR_INVALID_STATE on a second call, or the I2C error, with nothing left added. Blocks for a few ms. */
esp_err_t lp_rtc_init(i2c_master_bus_handle_t bus);

/* The read_time hook (lifepad/ui.h): writes the local time as seconds from 1970-01-01 00:00 of the same clock and
 * returns true, or returns false while the clock is not set or before lp_rtc_init. Never touches the bus, so it is
 * safe from any task and never blocks. */
bool lp_rtc_read(uint32_t *seconds);

/* Writes the local time as "YYYY-MM-DD HH:MM:SS" and its NUL into `out` and returns true, or returns false (`out`
 * untouched) while the clock is not set. Never touches the bus. */
bool lp_rtc_text(char out[LP_CLOCK_TEXT_SIZE]);

/* Writes `clock` (a local time) to the chip and keeps it for lp_rtc_read. Returns ESP_OK,
 * ESP_ERR_INVALID_ARG for an invalid or NULL clock, ESP_ERR_INVALID_STATE before lp_rtc_init, or the I2C error, with
 * the previous time kept. Safe from any task but not from LVGL context: it waits for the bus and the write (about
 * 100 ms at most) and for another setter. */
esp_err_t lp_rtc_set(const lp_clock_t *clock);

#endif
