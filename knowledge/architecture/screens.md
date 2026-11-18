---
title: Screens
status: active
---

# Screens

The visual and interaction specification is `design/mockups.html` (1:1 sketches plus the user guide); this page describes how the LVGL code implements it. Design rules and tokens come from the `ui-design` skill.

## Entry point and ownership

- `lp_ui_create(game, settings, platform, seed)` (`core/include/lifepad/ui.h`) builds every screen once, applies the brightness and loads the main menu. It returns false (building nothing) if `game` or `settings` is `NULL` or if it was already called. After any saved state is loaded (see Persistence below), settings that fail `lp_settings_is_valid` are replaced by the defaults.
- It also sets the long-press time of every input device that exists at that moment to 500 ms, so it must run after the display and input devices are created.
- `game`, `settings` and `platform` must outlive the UI; `platform` may be `NULL`. `seed` seeds the UI's `lp_rng_t`.
- Persistence: if `platform->load` returns a blob that unpacks, it replaces the settings, game, statistics and history and restores the format and the game in progress; a 3 s timer calls `platform->save` after changes and retries when it returns false ([persistence](../domain/persistence.md)).
- Threading: the UI runs entirely in LVGL context (event and timer callbacks). The host calls `lp_ui_create` holding the LVGL lock and must not touch `game` or `settings` from another task without it. `platform->set_backlight` is called from LVGL context, possibly many times per second while the brightness slider moves; it must not block or take the LVGL lock.
- Nothing is created or deleted after startup: navigation only calls `lv_screen_load` and shows or hides objects. All `user_data` targets are static.
- The UI reads and changes state only through `game.h`, `format.h`, `settings.h`, `dice.h`, `stats.h`, `history.h` and `save.h`, and refreshes the visible objects afterwards. Every life and counter change goes through `history.h` (taps, holds, the counters sheet, Drain, Undo). A few plain fields (`hold_step`, `crown`, `brightness`, `sleep_minutes`, `seat_name`) and the `lp_stats_t` fields the summary shows (`ended`, `winner`, `game_ms`, `current_turn_ms`, the life, Monarch and out fields) are read directly, and the two display booleans `dim_when_idle` and `stay_awake_in_game`, which have no setter, are written directly.

## Modules (`core/src/`)

| File | Role |
|---|---|
| `ui.c` | `lp_ui_create`, shared UI state (game, settings, the `lp_stats_t` and `lp_history_t` it owns, rng, current format, whether a game is in progress), seat labels (`lpui_seat_label`: the saved name or "Player N"; after the end, the name the finished game kept), durations (`lpui_format_duration`: `m:ss`, or `h:mm:ss` from one hour), the after-change hook (`lpui_after_change`: `lp_stats_update_out` and the winner card check), navigation, idle dim and sleep, loading and saving. |
| `ui_theme.c` | Color tokens, player palette, button styles, the startup fallback of the generated fonts, and widget helpers (labels, buttons, images, switches, bars, page and sub-screen headers). |
| `ui_menu.c` | The main menu screen: vertical pager with Play, Dice, Coin, Layout and Settings pages. |
| `ui_tools.c` | Dice and coin widgets, used by the pager pages and by the stand-alone tool screens opened from a game. |
| `ui_table.c` | The six table screens, player panels, the hub (turn, clock, trophy after the end), delta pills, the picker (Monarch or winner) and the 1 s clock timer that feeds the statistics. |
| `ui_sheets.c` | Game menu, counters, summary and player detail sheets, the winner card, and Rematch, on `lv_layer_top()`; the sheet helpers the other sheets share (`lpui_sheet_add` registers each sheet so `lpui_sheets_close` hides it, `lpui_sheet_show`, `lpui_sheet_add_step`, `lpui_sheet_back_to_game`). |
| `ui_history.c` | The History sheet (log and Undo) and the Drain sheet (group life changes), opened from the game menu. |
| `ui_settings.c` | Players, saved names, name keyboard, Table, Game rules, Display and About sub-screens. |
| `ui_internal.h` | Declarations shared by those files only. |

Symbols shared between these files use the `lpui_` prefix (`lpui_state`, `lpui_button`, ...), never `ui_`, because the board vendor's demos and SquareLine Studio exports define global `ui_*` symbols that would collide at link time. Generated assets live in `core/assets/` ([ADR 0003](../adr/0003-generated-fonts-and-icons.md)).

## Main menu

- One screen with a full-screen column container: `LV_SCROLL_SNAP_START` and `LV_OBJ_FLAG_SCROLL_ONE`, so one swipe moves one 480x480 page. Order: Play, Dice, Coin, Layout, Settings. Page dots on the right follow `LV_EVENT_SCROLL_END`; each page names the previous page at the top and the next at the bottom, and tapping a hint scrolls to that page.
- **Play**: format cards (Standard 20 / Commander 40), player count 2-4, Start. It starts on Commander with 4 players; changing the format clamps the count to its range (Standard locks 2). While a game is in progress, a Resume card ("Format · N players · turn T") replaces the eyebrow and Start reads "Start new game". After a finished game the card reads "Last game" ("Name won · Format · m:ss", or "No winner · Format · m:ss") with a Summary button that opens the table behind the final summary.
- **Dice / Coin**: see Tools. **Layout**: one choice for 2 players and one for 3-4. **Settings**: rows that open the sub-screens.

## Tables

Six screens, one per player count and layout, built at startup:

| Players | Facing | Same side |
|---|---|---|
| 2 | P1 bottom half, P2 top half flipped | P1 left column, P2 right column |
| 3 | P1 bottom half, P2 top-left and P3 top-right flipped | Same positions, all upright |
| 4 | P1 bottom-left, P2 top-left, P3 top-right (both flipped), P4 bottom-right | Same positions, all upright |

Seats go clockwise from the bottom-left, matching the turn order. Halves are 480x237, quadrants 237x237, columns 237x480, with 6 px gaps.

### Player panel

- Panel: player color, radius 18. Flipped panels use a 180 degree transform around their center.
- **Life zones**: two clickable halves split across the long axis. The minus half is the left one (the lower one in columns). It is an opaque fill of the seat color mixed with 20 % black: a rounded rectangle plus a square "seam" child that squares its inner corners (no `clip_corner`). Fills are opaque so the seam does not darken twice where it overlaps its zone. The plus half is transparent over the panel. Pressed: minus lightens (6 % black), plus brightens (12 % white); the zone copies its pressed state to the seam.
- Tap: -1 / +1 (`LV_EVENT_SHORT_CLICKED`). Hold: minus or plus the hold step setting (1, 5 or 10; 5 by default) at `LV_EVENT_LONG_PRESSED` (0.5 s) and again every 400 ms from a UI timer until release, or until the player goes out.
- `-` / `+` glyphs drawn as rounded bars (white at 72 %; 22x4 px in quadrants, 28x5 px otherwise), level with the total near the outer edges, or centered above (plus) and below (minus) it in columns.
- Life label: generated ExtraBold 84 / 120 / 104 for quadrants / halves / columns, sized to its content and centered, so a change redraws only the digits.
- **Delta pill**: black, Bold 18, `gain` `+N` or `loss` `−N` (U+2212). It adds up a burst of the life changes actually applied (after clamping) and hides 1.5 s after the last change (one pre-created timer per seat, paused when it fires). It sits in the half matching the burst's net sign: centered on that half (below the total in quadrants, beside it in halves), or in columns between the total and that half's glyph. Starting or restarting a game clears every pill and stops a hold in progress. While a seat's pill shows, its taps and holds add up in one history entry ([history](../domain/history.md)); a group life change shows a pill on every panel it changed (`lpui_table_show_change`), and Undo clears every pill.
- **Name pill**: the seat's saved name, or "Player N", on black at 20 %, not clickable; the active player's pill is gold, reads the name followed by `LV_SYMBOL_RIGHT` ("Name ▸", the same at every size and with any crown), and ends the turn when tapped (extended click area to 56 px). Centered at the top in quadrants and columns (moved toward the hub, clear of a corner crown), at the outer top-left in halves so it never meets the hub.
- **Monarch**: a gold crown, only when the Monarch rule is on, placed by the crown setting: **Chip** a non-clickable 30 px pill first in the chips row holding a 24x16 crown, before poison and commander damage (when it would push the row within 10 px of the panel's sides, as with poison and three two-digit commander damages in a quadrant, the crown shows in the name pill instead); **Name** (default) a 21x14 crown before the name inside the name pill (dark `on-accent` on the active player's gold pill); **Corner** a 36x24 crown in the panel's top corner away from the hub (top right of wide halves, which keep their name pill in the top left). The life total keeps all its space in every placement.
- **Chips** at the bottom: poison (rule on) and commander damage (Commander games with the rule on): one colored dot and value per opponent in seat order, values of 21 or more in `loss`. Tapping a chip opens the counters sheet.
- **Picker overlay**: black 78 % over each panel, shown while picking. For the Monarch: large crown and "Give" or "Remove". For the winner (End game by hand): a 56 px trophy and "Winner".
- **Out overlay**: while `lp_game_is_out`, a clickable scrim (`#050608` at 74 %) covers the panel with "OUT" (ExtraBold 28, `text-2`), the reason in `loss` with its current value ("-3 life", "12 poison", "22 from ANA", naming the commander's seat by its saved name or "Player N"; with several reasons, the first one not kept in) and "Tap to keep playing". It covers the life zones and the total but sits under the name pill, the crown and the chips, so an out player can still end their turn and open the counters sheet; tapping it calls `lp_game_keep_in`, which accepts every reason the player has at that moment; a new reason brings the overlay back. Either picker (Monarch or winner) hides it while picking. Panels refresh after every life change, so the overlay appears and clears as totals move.
- Active panel: 3 px accent outline with a darker inner ring.

### Hub

72 px circle at the screen center above the panels. Shows "TURN" and the number (or `LV_SYMBOL_LIST` when the turn counter rule is off). With the turn timer rule on, a gold `m:ss` clock (`h:mm:ss` from one hour; Bold 14) sits below and the hub grows to 84 px so the three lines fit. A 1 s UI timer passes the real elapsed time (`lv_tick_elaps`) to `lp_stats_tick` while a table is shown and the screen is awake (whatever the timer rule; sheets and picks do not stop it), so a game left asleep neither counts time nor keeps saving its clocks. It shows `lp_stats_t.current_turn_ms`, so it restarts at 0:00 when the turn passes, the first player is picked, or a game starts, restarts or is rematched; Turn - / + does not restart it. It is saved with the statistics, and hides while picking and after the end. Tap opens the game menu; while picking it shows `LV_SYMBOL_CLOSE` and cancels. After the game has ended the caption and clock hide, the hub goes back to 72 px and shows a 24 px gold trophy, and a tap opens the final summary.

## Sheets (`lv_layer_top()`)

- A scrim (black 72 %) and one sheet at a time. Tapping the scrim closes the sheet unless it is locked: the winner card always, and the summary and player detail after the end, close only through their buttons.
- **Game menu** (432x432): always opens upright, facing the bottom edge. Title and a rotate button (90 degrees per tap), Turn - / +, two rows of four 92x84 tiles (labels wrap to two lines): Dice, Coin, First player and Monarch (hidden with the Monarch rule off), then Drain, History, Summary and Restart; and Main menu / Resume. Drain and History open their sheets turned like the menu, and their Back returns to the menu as it was turned. Restart arms on the first tap ("Tap again", danger) and fires on a second tap within 3 s. First player picks a random seat among the players who are not out (among all of them if everyone is), flashes its panel twice (0.5 s white fade each) and restarts the turn count. Dice and Coin open the tool screens. Main menu keeps the game.
- **Summary** (456x456): filled in when it opens (it does not update while open). A rotate button whose rotation is kept between openings and shared with the player detail (the game menu, instead, always opens upright); a line "m:ss · N rounds · in progress" ("Name wins" in gold once ended; "round" and "turn" in the singular for 1); one 58 px row per player (seat dot, name, a WINNER or "OUT Rn" tag, "−lost / +gained life" and, in Commander games whatever the commander damage rule, "cmd N dealt"; on the right the time in their turns, gold for `lp_stats_slowest_player`, and "N turns · m:ss avg"). Tapping a row opens the player detail. While playing: End game (starts the winner pick) and Back (to the game menu); after the end: Main menu and Rematch, and the scrim does not close it.
- **Player detail** (456x456): seat dot and name, then label / value rows: turns, time in turns, average turn, longest turn (gold when it is the game's longest), life lost / gained, lowest life, commander damage dealt / taken (Commander only), time as Monarch, and the result ("Winner", "Round N · no life left", "Round N · poison", "Round N · Name's commander", or "Still in"). Back returns to the summary; while the game runs, the scrim closes everything.
- **Winner card** (360x240): appears once when `lp_game_last_player` becomes a player while the game runs (again only after that stops being true): a 64 px trophy, "Name wins", "Round N · m:ss", Keep playing (closes it) and End game (`lp_stats_end` with that winner, then the final summary).
- **End game by hand**: Summary → End game closes the sheets and starts the winner pick; tapping a panel calls `lp_stats_end` with that seat and opens the final summary. The UI always ends a game with a winner; the "no winner" texts only cover a blob that says otherwise.
- **Names after the end**: every label of a finished game (table, summary, detail, winner, Play card) uses the names `lp_stats_end` kept, so renaming a seat later does not rewrite it; a rematch or a new game goes back to the current names. Settings → Players always shows the current names.
- **After the end**: the table stays read-only behind the summary (life zones, End turn, chips and the out scrim stop reacting); Rematch restarts the game, resets the statistics, empties the history and picks a random first player (flashing it); Main menu keeps the finished game for the Play page.
- **Counters sheet** (456x456): faces the player (rotated 180 for flipped seats). Title "Name · counters" next to a seat-color dot; Poison row (rule on); under a "Commander damage taken" caption, one "From Name" row per opponent with that opponent's dot (Commander with the rule on). Each row has - / + and the value; values of 21 or more show in `loss`. Done closes it. Taps on the same row while the sheet stays open add up in one history entry.
- **History** (456x456): title and rotate button; a scrolling list of the log, newest first, one 54 px row per entry (a group's changes fold into its row) with the turn ("T4"), the seat dot and name and the change on the right: life in `gain` / `loss` with "life", poison with "poison", commander damage with "From Name's commander" and "−N life" (or "damage"). A group action is one row ("ANA drains 2" with "Each opponent −2 · ANA +6", "ANA: each opponent −2", "Everyone −2" / "Everyone +2" with the number of players); changes whose group head was dropped show on their own. The newest row has a 2 px accent outline: it is what Undo takes back. "No changes yet" when empty. Back returns to the game menu; Undo (`lp_history_undo`, disabled when empty or after the end) clears the delta pills and refreshes the table, and the sheet stays open for more.
- **Drain** (456x456, "Drain and group life"): a 2x2 segmented control (Drain, Each opponent loses, Everyone loses, Everyone gains); "Who": one 48 px button per seat in its color with a white name (cut with an ellipsis if it does not fit), the selected one with a 3 px accent outline, the active player selected on open (the first player still in when the active one is out), players who are out disabled, all of them disabled for the "everyone" actions (caption "Every player still in"); the chosen action is kept between openings, the actor and the amount are not; Amount - / + (1..99, starts at 1; a tap steps once, a hold steps once at the long press and then repeats); a preview line naming who loses or gains and how much ("Player 2, Player 3 lose 2 · Player 1 gains 4", "Player 2 loses 2" for one player, using the same rule as `lp_history_group`: players who are out are left out, and the drainer's gain stops at the life limit); Back and Apply (disabled when no player takes part, or when the actor of a drain or "each opponent loses" is out). Apply calls `lp_history_group`, closes the sheets and shows the delta pills.

## Tools

- **Dice**: die type chips (d4-d20), the stage with 1-5 dice, count - / +, Roll; it starts with one d20. Tapping the stage also rolls. Each die is an A8 shape image recolored (neutral, or accent on a maximum roll) with an ExtraBold number; dice shrink from 110 to 70 px as the count grows, and before the first roll each shows its number of sides. Rolling spins and scales each die for 0.9 s while the numbers change every 70 ms, then shows the result; with several dice a Total pill appears. Type, count and Roll are ignored while rolling.
- **Coin**: a gold circle starting at "?" / "TAP TO FLIP"; tap flips it (horizontal scale animation, 0.6 s; taps are ignored meanwhile), shows HEADS or TAILS and adds H or T to a history of the last 8, newest first. The horizontal scale never reaches 0: in LVGL 9.2 a transformed object drawn at scale 0 leaks its layer buffer.
- The pager pages and the stand-alone tool screens (with a Back button to the table) use separate instances of the same widgets.

## Settings sub-screens

The Settings page rows, in order: Players, Table, Game rules, Display, About. Each sub-screen has a Back button to the Settings page, except the name screens, whose Back returns one level.

- **Players**: seat tabs (labelled with the seat's name or "P1".."P4"), a Name row that opens the saved names for the selected seat, and the 8-color palette (colors used by another seat are dimmed and swap on selection).
- **Saved names** ("Name"): a "Player N" option (the default) and a 2x4 grid of the 8 slots; the seat's current choice is highlighted and empty slots read "+ Add name". Tapping "Player N" or a saved name gives it to the seat and returns to Players; tapping an empty slot opens the keyboard. Edit (Done while editing) marks the names with a pencil (`LV_SYMBOL_EDIT`) and disables "Player N"; a tap then opens the keyboard on that slot.
- **Name keyboard** ("Add name" / "Edit name"): a one-line field (an ExtraBold 28 label with a fixed accent cursor), a "N letters left" caption, and a full-width `lv_buttonmatrix` from y=214: Q-P, A-Ñ, `-` Z-M and a double-width backspace, then Clear (2) / space (4) / Save (2, accent). Keys are about 43x58 px. Typing stops at 8 characters and backspace removes Ñ as one character; letters, space and backspace repeat while held, Clear and Save act once, on release. Save calls `lp_settings_set_name` (an empty text frees the slot) and returns to the saved names; a name added to an empty slot outside Edit mode is also given to the seat. Back discards.
- **Table**: hold step segmented control (1 / 5 / 10), turn counter on the hub, turn timer, and the Monarch crown placement (Chip / Name / Corner).
- **Game rules**: poison, commander damage, commander damage lowers life, Monarch.
- **Display**: brightness slider, sleep segmented control, dim when idle, stay awake during a game.
- **About**: version, MIT license, author Enol Iglesias, credits for LVGL and Montserrat.

## Brightness, dim and sleep

- Brightness goes to `platform->set_backlight` at startup and on every change.
- A 1 s UI timer reads `lv_display_get_inactive_time`. After 60 s it dims to a quarter of the brightness (at least 5 %) if enabled; the next touch restores it within a second and, unlike sleep, reaches the screen. After the sleep time (unless "never", or a table is shown with "stay awake during a game" on) it sets the backlight to 0 and shows a black, clickable overlay on `lv_layer_sys()`. The first touch only removes the overlay and restores the brightness; it never reaches the screen below.

## Theme

Tokens and the player palette are the ones in the `ui-design` skill. Fonts: generated Montserrat ExtraBold (life 84/104/120, titles 34, values 28) and Bold (14/16/18); the text fonts include `Ñ` for names, with the built-in Montserrat for captions and `LV_SYMBOL_*`; `sim/lv_conf.h` enables the built-ins 12, 14, 16, 18 and 28. `lpui_theme_init` sets the fallback of the generated label fonts to the built-in of the same size (28, 14, 16, 18) at startup, because under MSVC LVGL is a DLL and its fonts' addresses are not constant initializers. The circle cache (`LV_DRAW_SW_CIRCLE_CACHE_SIZE`) holds 12 radii, enough for the ones the UI uses.
