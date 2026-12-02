---
title: Settings
status: active
---

# Settings

`lp_settings_t` (`core/include/lifepad/settings.h`) holds the user's preferences. It is plain data; the UI saves it together with the game ([persistence](persistence.md)). `lp_settings_defaults` fills it; setters validate and change nothing when they return false. `lp_settings_is_valid` checks a whole struct (colors in range and unique per seat, layouts, crown placement, language, brightness range, sleep and hold-step options, saved names and seat names, and `sound` within `lp_sound_level_t`) so data loaded from storage can be rejected (it also requires every bool to be stored as 0 or 1, since reading any other byte as `bool` is undefined); `lp_settings_layout` also falls back to `LP_LAYOUT_FACING` if the stored layout is out of range. The text backup on the microSD card ([backup](backup.md)) is read through the setters instead.

| Field | Default | Rules |
|---|---|---|
| `seat_color[4]` | red, blue, green, violet | `lp_settings_set_seat_color(s, seat, color)`: if another seat has `color`, the two seats swap, so seats never share a color. |
| `layout_two` | `LP_LAYOUT_FACING` | Layout for 2 players: facing (far half flipped) or same side (two upright columns). |
| `layout_multi` | `LP_LAYOUT_FACING` | Layout for 3-4 players: facing (top row flipped) or same side (all upright). `lp_settings_layout(s, players)` / `lp_settings_set_layout(s, players, layout)` pick the right one from the player count. |
| `rules[LP_RULE_COUNT]` | poison off; commander damage, damage lowers life, turn counter, Monarch, commander tax, turn timer on | `lp_settings_set_rule` / `lp_settings_rule`. `LP_RULE_TURN_TIMER` shows a per-turn clock on the hub; `LP_RULE_MONARCH` the Monarch, with its end-of-turn draw reminder; `LP_RULE_COMMANDER_TAX` the tax chip on Commander panels. |
| `crown` | `LP_CROWN_NAME` | Where the Monarch's crown shows on a panel (`lp_crown_t`): a chip in the counters row, next to commander damage (`LP_CROWN_CHIP`), inside the name pill (`LP_CROWN_NAME`) or in the outer top corner (`LP_CROWN_CORNER`). `lp_settings_set_crown` accepts only those. |
| `language` | `LP_LANGUAGE_ENGLISH` | The language of every screen (`lp_language_t`): English or Spanish. `lp_settings_set_language` accepts only those. English by default; Spanish is one tap away in Settings → Display. |
| `hold_step` | 5 | Life change per repeat while a life zone is held: one of 1, 5, 10 (`lp_settings_hold_step_option(index)` lists them, `lp_settings_set_hold_step` accepts only those). |
| `brightness` | 70 | Percent, `LP_BRIGHTNESS_MIN` (10) .. `LP_BRIGHTNESS_MAX` (100). |
| `sleep_minutes` | 15 | One of 0 (never), 5, 15, 30 (`lp_settings_sleep_option(index)` lists them). A tap of the power key sleeps the screen whatever it says; after 30 minutes asleep on battery the board switches off ([power](power.md)). |
| `dim_when_idle` | true | Lower the backlight after 1 min without touches. |
| `stay_awake_in_game` | false | Never sleep by the timer while a table is shown (a tap of the power key still sleeps the screen). |
| `match_play` | false | The Play page's **Best of 3** switch for Standard: Start begins a best-of-three match ([match](match.md)). Kept between games, so the last choice stays. |
| `names[8]` | all empty | The playgroup's saved names, `LP_NAME_SLOTS` (8) slots. |
| `seat_name[4]` | `LP_NO_NAME` | Saved-name slot shown for each seat, or `LP_NO_NAME` for the default "Player N". |
| `sound` | `LP_SOUND_OFF` | `lp_sound_level_t` stored in a byte: Off, Alerts (reminders, players out, the winner) or All (also End turn, First player, holds, dice and coin) ([sound](sound.md)): Settings → Table → Sound. `lp_settings_set_sound` accepts only those. In what was padding after `seat_name`, so a version 12 save still loads, with `sound` set to Off ([persistence](persistence.md)). |
| `battery_fitted` | false | Whether a battery is plugged into the board: Settings → Battery. The board cannot tell while USB is plugged in ([battery](battery.md)); off, nothing about a battery shows and no battery rule switches the board off ([power](power.md)). In what was padding after `sound`, so version 12 and 13 saves still load, with it off ([persistence](persistence.md)). |

The eight colors (`lp_color_t`: blue, red, green, violet, amber, teal, pink, slate) are names only; their RGB values belong to the UI theme ([screens](../architecture/screens.md)). Each value keeps the enum index of the nearest color of the previous palette (indigo, crimson, emerald, violet, copper, ocean, rose, graphite), so a save that stores those indexes loads with similar colors under the same `LP_SAVE_VERSION`.

A game of N players uses seats 1 to N, so it takes the first N default colors: red and blue for two players, plus green for three, plus violet for four. The four-player table then looks like the logo (red bottom left, blue top left, green top right, violet bottom right). Red and green, and blue and violet, are close under red-green color blindness; with four players each pair sits diagonally, meeting only at the hub, but in a three-player game every seat touches the other two, so red and green are neighbors. Minimum color difference (CIEDE2000) between the defaults in play, normal / deuteranopia / protanopia vision (Machado 2009, full severity): 2 players 44 / 53 / 45, 3 players 44 / 9 / 9, 4 players 26 / 5 / 9 (between seats that share an edge: 40 / 46 / 45); over the whole palette 15.1 / 5.1 / 5.1. Red and pink have chroma 60 (lightness and hue kept), so they do not glare on the dark screen. Blue is a plain mid blue, turned away from violet so the two do not look alike in normal vision. Amber is a muted dark yellow, kept apart from red.

## Names

- A name is UTF-8 of up to `LP_NAME_MAX_CHARS` (8) characters from `A`-`Z`, `Ñ`, `-` and space, stored NUL-terminated in `LP_NAME_SIZE` bytes (Ñ takes 2). Every generated text font (titles 34, ExtraBold 28, Bold 14/16/18, Medium 12 captions) includes `Ñ`, so every name renders.
- `lp_settings_set_name(s, slot, text)` trims leading and trailing spaces and stores the rest. An empty result frees the slot and resets every seat that used it to `LP_NO_NAME`. It returns false (nothing changed) for a bad slot, `NULL` text, a character outside the set or more than 8 characters.
- `lp_settings_is_stored_name(name)` checks a stored name (NUL within `LP_NAME_SIZE`, trimmed, the name set, at most 8 characters; `""` is valid). Statistics use it for the names they keep.
- Eight characters keep every name on one line in the narrowest place it shows (a quadrant's name pill beside a corner or name-pill crown, and the saved-name buttons): eight of the widest letter are 128 px in Bold 14.
- `lp_settings_name(s, slot)` returns the slot's text, `""` when empty or invalid.
- `lp_settings_set_seat_name(s, seat, slot)` gives a seat a saved name or `LP_NO_NAME`. A seat that already had that slot goes back to `LP_NO_NAME`, so two seats never show the same name. False for a bad seat, a bad slot or an empty slot.
- `lp_settings_seat_name(s, seat)` returns the seat's name, or `""` for the default; the UI then shows "Player N".
