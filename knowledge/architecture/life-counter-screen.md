---
title: Life Counter Screen
status: active
---

# Life Counter Screen

Built by `lp_ui_create(lp_game_t *game)` in `core/src/ui.c` on the active LVGL screen. It shows two players, one per half of the 480x480 display. The `lp_game_t` must outlive the UI.

## Layout

- Two panels of 480x240, no radius, border or padding, not scrollable. Player 0 (blue) is the bottom half; player 1 (red) is the top half.
- The top panel is rotated 180 degrees around its own center (pivot at half its width and height) so the opponent, sitting on the other side of the table, reads it upright. Touch hit testing follows the rotation.
- Each panel has a life label (Montserrat 48, white) centered 40 px above the middle, and a row of four buttons along the bottom.

## Buttons

- Four per panel, 100x70 each, with deltas -5, -1, +1, +5 (Montserrat 28 text such as `+5`), 10 px above the bottom edge.
- Pressing a button (`LV_EVENT_CLICKED`) calls `lp_game_adjust` and, only if it succeeded, rewrites that panel's label from `lp_game_life`.
- Each button has a static `adjust_ctx_t` (game, player, delta, label). LVGL keeps the `user_data` pointer, so the contexts are a static array that lives for the whole program.

## Constraints

- Fonts Montserrat 28 and 48 must be enabled in `lv_conf.h` (the simulator's is `sim/lv_conf.h`); the firmware needs the same.
- The UI changes state only through the game API in `game.h`.
