---
title: Settings
status: active
---

# Settings

`lp_settings_t` (`core/include/lifepad/settings.h`) holds the user's preferences. It is plain data, kept in RAM for now (the firmware will store it in NVS). `lp_settings_defaults` fills it; setters validate and change nothing when they return false. `lp_settings_is_valid` checks a whole struct (colors in range and unique per seat, layouts, brightness range, sleep option) so data loaded from storage can be rejected; `lp_settings_layout` also falls back to `LP_LAYOUT_FACING` if the stored layout is out of range.

| Field | Default | Rules |
|---|---|---|
| `seat_color[4]` | indigo, crimson, emerald, violet | `lp_settings_set_seat_color(s, seat, color)`: if another seat has `color`, the two seats swap, so seats never share a color. |
| `layout_two` | `LP_LAYOUT_FACING` | Layout for 2 players: facing (far half flipped) or same side (two upright columns). |
| `layout_multi` | `LP_LAYOUT_FACING` | Layout for 3-4 players: facing (top row flipped) or same side (all upright). `lp_settings_layout(s, players)` / `lp_settings_set_layout(s, players, layout)` pick the right one from the player count. |
| `rules[LP_RULE_COUNT]` | poison off; commander damage, damage lowers life, turn counter, Monarch on | `lp_settings_set_rule` / `lp_settings_rule`. |
| `brightness` | 70 | Percent, `LP_BRIGHTNESS_MIN` (10) .. `LP_BRIGHTNESS_MAX` (100). |
| `sleep_minutes` | 15 | One of 0 (never), 5, 15, 30 (`lp_settings_sleep_option(index)` lists them). |
| `dim_when_idle` | true | Lower the backlight after 1 min without touches. |
| `stay_awake_in_game` | false | Never sleep while a table is shown. |

The eight colors (`lp_color_t`) are names only; their RGB values belong to the UI theme ([screens](../architecture/screens.md)).
