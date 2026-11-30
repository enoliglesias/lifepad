/* LVGL on the board: esp_lvgl_port's task and tick, the RGB panel as the display and one pointer per finger on
 * the touch controller. */
#ifndef LP_DISPLAY_H
#define LP_DISPLAY_H

#include "board.h"
#include "esp_err.h"

/* Starts LVGL's task (core 1) and tick, adds the panel in partial render mode with one draw strip in internal RAM,
 * and, when `board->touch` is not NULL, one pointer input device per finger the controller tracks. Returns
 * ESP_ERR_INVALID_ARG when `board` or its panel is NULL, ESP_ERR_INVALID_STATE on a second call, or the port's
 * error. Call once, after lp_board_init; from then on take lvgl_port_lock before any other LVGL call. */
esp_err_t lp_display_start(const lp_board_t *board);

/* Frames LVGL has rendered since lp_display_start (a frame is drawn only when something changed). Safe from any
 * task. */
uint32_t lp_display_frames(void);

#endif
