/* Commands from a computer over the USB cable (the ESP32-S3's USB Serial/JTAG, the log's COM port): for now,
 * `lifepad shot` sends the screen (knowledge/architecture/firmware.md, USB screenshots; scripts/board_shot.py). */
#ifndef LP_USBLINK_H
#define LP_USBLINK_H

#include "esp_err.h"
#include "esp_lcd_types.h"

/* Installs the USB Serial/JTAG driver, routes the console through it and starts the lp_usb task, which reads
 * `panel`'s frame buffer when asked. Call it once, after LVGL started. Returns ESP_OK, ESP_ERR_INVALID_STATE on a
 * second call, or why it could not start (no USB screenshots then; the log is unaffected). */
esp_err_t lp_usblink_init(esp_lcd_panel_handle_t panel);

#endif
