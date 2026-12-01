/* The Waveshare ESP32-S3-Touch-LCD-4 Rev 4.0: the I2C bus, the CH32V003 helper, the ST7701 RGB panel, the GT911
 * touch controller, the backlight, the buzzer, the battery and the power key and hold. The only module that knows pins and addresses, apart from the microSD card's
 * three SDMMC pins (sdcard.c) and the clock chip's address (rtc.c), which uses the bus made here. */
#ifndef LP_BOARD_H
#define LP_BOARD_H

#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_types.h"
#include "lifepad/battery.h"
#include "lifepad/sound.h"

typedef struct {
    /* The RGB panel, already scanning out its frame buffer. Once the microSD card is mounted, send it no commands:
     * on/off, mirror, or an LVGL rotation (the port mirrors the panel by command) would go out on the card's lines. */
    esp_lcd_panel_handle_t panel;
    esp_lcd_touch_handle_t touch; /* NULL when no touch controller answered */
    i2c_master_bus_handle_t i2c;  /* the shared I2C bus, for the clock chip */
} lp_board_t;

/* Brings the board up, in order:
 * - frees and creates the I2C bus;
 * - raises SYS_EN (the power hold on battery) and the microSD card's DAT3, and holds the panel and touch in reset
 *   through the CH32, with the backlight and buzzer off, then releases them;
 * - sets up the power key's line;
 * - starts the panel;
 * - probes the touch controller;
 * - reads the battery (enough bursts for the UI to tell a cell from the charger alone, about 0.3 s);
 * - starts the task that writes the backlight, plays sounds and reads the battery every 2 s.
 * Returns ESP_OK and fills `board`, or returns ESP_ERR_INVALID_ARG for a NULL `board`, ESP_ERR_INVALID_STATE on a
 * second call, or the first driver error, leaving `board` untouched. A missing touch controller is not an error:
 * `touch` is then NULL. Blocks for about half a second. Cannot be retried after a failure: what it created stays. */
esp_err_t lp_board_init(lp_board_t *board);

/* Asks for the backlight at `percent` (0 is off; above 100 counts as 100). Never blocks, so it can be called from
 * LVGL context: the board task writes the latest request over I2C. Ignored until lp_board_init has succeeded. */
void lp_board_set_backlight(uint8_t percent);

/* The backlight last asked for, in percent. Safe from any task. */
uint8_t lp_board_backlight(void);

/* The last battery reading, for the status page. */
typedef struct {
    uint16_t raw;     /* the CH32's ADC, 0..1023: the mean of the last burst */
    uint16_t spread;  /* the last burst's highest minus lowest sample */
    uint16_t mv;      /* smoothed */
    uint8_t percent;  /* lp_battery_percent of `mv` */
    bool cell;        /* lp_battery_cell_seen: a cell is plugged in */
    bool charging;    /* the charger's status line (EXIO0) is low */
    bool usb;         /* a computer is connected over USB */
} lp_board_battery_t;

/* The read_battery hook (lifepad/ui.h): fills `battery` from the board task's last reading and returns true, or
 * returns false without one or once it is 3 minutes old. Copies under a spinlock: never blocks. */
bool lp_board_read_battery(lp_battery_t *battery);

/* Copies the last reading into `out` and returns true, or returns false (`out` untouched) without a fresh one. Safe
 * from any task. */
bool lp_board_battery(lp_board_battery_t *out);

/* Plays `sound` on the buzzer (lp_sound_steps gives its rhythm), replacing one still playing. Never blocks, so it
 * can be called from LVGL context: the board task switches the buzzer over I2C. Ignored for an unknown sound and
 * until lp_board_init has succeeded. */
void lp_board_play_sound(lp_sound_t sound);

/* The read_power_key hook (lifepad/ui.h): whether the power key is pressed now. A GPIO read: never blocks. */
bool lp_board_power_key(void);

/* Asks the board task to turn the backlight and the buzzer off, hold the panel and touch in reset and drop SYS_EN,
 * and waits for the outcome (8 s at most, longer than the task's worst case); from then on the task writes nothing more
 * to the CH32, even when it failed. Returns whether it was done. On battery the power goes at once, or once the key
 * is released; on USB it stays. Blocks: call it from a task of its own, never from LVGL context. */
bool lp_board_release_power(void);

/* Deep sleep until the power key is pressed, which starts the app from the beginning; call it with the key released,
 * or it wakes at once. Without a wake by the key it restarts instead. Does not return. */
void lp_board_sleep_until_key(void);

#endif
