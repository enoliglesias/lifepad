/* The Waveshare ESP32-S3-Touch-LCD-4 Rev 4.0: the I2C bus, the CH32V003 helper, the ST7701 RGB panel, the GT911
 * touch controller, the backlight and the buzzer. The only module that knows pins and addresses, apart from the microSD card's
 * three SDMMC pins (sdcard.c) and the clock chip's address (rtc.c), which uses the bus made here. */
#ifndef LP_BOARD_H
#define LP_BOARD_H

#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_types.h"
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
 * - starts the panel;
 * - probes the touch controller;
 * - starts the task that writes the backlight.
 * Returns ESP_OK and fills `board`, or returns ESP_ERR_INVALID_ARG for a NULL `board`, ESP_ERR_INVALID_STATE on a
 * second call, or the first driver error, leaving `board` untouched. A missing touch controller is not an error:
 * `touch` is then NULL. Blocks for about half a second. Cannot be retried after a failure: what it created stays. */
esp_err_t lp_board_init(lp_board_t *board);

/* Asks for the backlight at `percent` (0 is off; above 100 counts as 100). Never blocks, so it can be called from
 * LVGL context: the board task writes the latest request over I2C. Ignored until lp_board_init has succeeded. */
void lp_board_set_backlight(uint8_t percent);

/* The backlight last asked for, in percent. Safe from any task. */
uint8_t lp_board_backlight(void);

/* Plays `sound` on the buzzer (lp_sound_steps gives its rhythm), replacing one still playing. Never blocks, so it
 * can be called from LVGL context: the board task switches the buzzer over I2C. Ignored for an unknown sound and
 * until lp_board_init has succeeded. */
void lp_board_play_sound(lp_sound_t sound);

#endif
