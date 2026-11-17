---
title: Screens
status: active
---

# Screens

`lp_ui_create(lp_game_t *game)` in `core/src/ui.c` builds every screen once at startup and loads the format screen. Switching screens only calls `lv_screen_load`, so nothing is allocated after startup. The `lp_game_t` must outlive the UI; it is (re)started only through `lp_format_new_game`.

## Flow

1. **Format screen**: title and two large buttons, `Standard` and `Commander`, each showing the starting life.
2. A format whose minimum and maximum player counts are equal (Standard) starts its game right away. Otherwise (Commander) the **players screen** opens.
3. **Players screen**: one button per allowed count (2, 3, 4) and a `Back` button to the format screen. The count buttons are built from `lp_format_min_players` / `lp_format_max_players` of Commander.
4. Starting a game loads the **table** for that player count, with every life label rewritten from the game.
5. On a table, a small round home button at the screen center returns to the format screen on a **long press** (`LV_EVENT_LONG_PRESSED`), so a stray tap during play cannot end the game.

Menus are upright for the player sitting at the bottom edge; they use Montserrat 28 (48 for the player counts).

## Tables

One table screen per player count (2, 3, 4), each split into panels with no radius, border or padding, not scrollable:

| Players | Panels |
|---|---|
| 2 | Player 0 bottom half, player 1 top half (480x240 each). |
| 3 | Player 0 bottom half (480x240); players 1 and 2 top-right and top-left quadrants (240x240). |
| 4 | Players 0 and 1 bottom-left and bottom-right quadrants; players 2 and 3 top-right and top-left quadrants. |

- Top-row panels are rotated 180 degrees around their own center (pivot at half their width and height) so players across the table read them upright. Touch hit testing follows the rotation. Players are numbered counter-clockwise from the bottom-left as seen from the bottom edge, so the order goes around the table.
- Player colors: 0 blue, 1 red, 2 green, 3 purple (LVGL palette, darkened 3 steps).
- Each panel has a life label (Montserrat 48, white) and four buttons with deltas -5, -1, +1, +5 (Montserrat 28 text such as `+5`).
  - Half panels (480 wide): label centered 40 px above the middle; buttons 100x70 in one row, 10 px above the bottom edge.
  - Quadrants (240 wide): label 20 px below the top; buttons 105x60 in two rows, -5 / +5 above -1 / +1, the lower row 10 px above the bottom edge.
- The home button (60x60, round) is created last on each table so it sits above the panels; it does not overlap any label or adjust button.

## Events and contexts

- Pressing an adjust button (`LV_EVENT_CLICKED`) calls `lp_game_adjust` and, only if it succeeded, rewrites that player's label on the active table from `lp_game_life`.
- LVGL keeps the `user_data` pointer, so every context lives in static storage for the whole program: one adjust context (player, delta) per player and button, shared by all tables; one per format and per player count for the menu buttons.

## Constraints

- Fonts Montserrat 28 and 48 must be enabled in `lv_conf.h` (the simulator's is `sim/lv_conf.h`); the firmware needs the same. The home button uses `LV_SYMBOL_HOME`, included in the Montserrat fonts.
- The UI changes state only through the APIs in `game.h` and `format.h`.
