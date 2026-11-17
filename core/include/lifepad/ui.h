/* LVGL screens. Hardware-independent: the simulator and the firmware both call lp_ui_create(). */
#ifndef LIFEPAD_UI_H
#define LIFEPAD_UI_H

#include "lifepad/game.h"

/* Native resolution of the Waveshare ESP32-S3-Touch-LCD-4. */
#define LP_SCREEN_W 480
#define LP_SCREEN_H 480

/* Builds the life-counter screen on the active LVGL display. `game` must outlive the UI. */
void lp_ui_create(lp_game_t *game);

#endif
