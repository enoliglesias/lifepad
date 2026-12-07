/* Declarations shared by the ui*.c files only. */
#ifndef LIFEPAD_UI_INTERNAL_H
#define LIFEPAD_UI_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/dice.h"
#include "lifepad/format.h"
#include "lifepad/game.h"
#include "lifepad/history.h"
#include "lifepad/match.h"
#include "lifepad/settings.h"
#include "lifepad/stats.h"
#include "lifepad/text.h"
#include "lifepad/ui.h"
#include "lp_assets.h"
#include "lvgl.h"

#define UI_VERSION "0.5.0"
/* The project page, shown on About. */
#define UI_WEBSITE "lifepad.enoliglesias.dev"
/* The table screens built at startup: one per player count (2-4) and layout. */
#define LPUI_TABLE_COUNT ((LP_MAX_PLAYERS - 1) * LP_LAYOUT_COUNT)

/* Color tokens from design/design-rules.md. */
#define UI_BG 0x0c0d10
#define UI_SURFACE 0x17191e
#define UI_SURFACE_2 0x22252c
#define UI_LINE 0x30343d
/* The dimming behind sheets: #050608 at 72 %. */
#define UI_SCRIM 0x050608
#define UI_SCRIM_OPA 184
#define UI_TEXT 0xf4f6f8
#define UI_TEXT_2 0xa5adb9
#define UI_ACCENT 0xf0b94d
#define UI_ACCENT_PRESSED 0xd9a43c
#define UI_ON_ACCENT 0x1a1408
#define UI_DANGER 0xec7a70
#define UI_ON_DANGER 0x210806
#define UI_GAIN 0x4ade80
#define UI_LOSS 0xf87171

/* Player panel geometry: halves, quadrants and columns separated by 6 px gaps. */
#define UI_GAP 6
#define UI_HALF ((LP_SCREEN_W - UI_GAP) / 2)

/* "Player N" or a saved name: room for either, plus the NUL. */
#define UI_SEAT_LABEL_SIZE LP_NAME_SIZE

/* What tapping a panel picks while the picker overlay is shown. */
typedef enum {
    UI_PICK_MONARCH,
    UI_PICK_WINNER,
} lpui_pick_t;

/* Longest text of lpui_format_duration: "1193:02:47" (UINT32_MAX ms). */
#define UI_DURATION_SIZE 12

/* Longest text of lpui_set_text_fmt, with room for a name and a reminder in one line. */
#define UI_TEXT_FMT_SIZE 96

typedef enum {
    UI_TOOL_DICE,
    UI_TOOL_COIN,
} lpui_tool_t;

typedef enum {
    UI_SETTINGS_PLAYERS,
    UI_SETTINGS_TABLE,
    UI_SETTINGS_RULES,
    UI_SETTINGS_DISPLAY,
    UI_SETTINGS_ABOUT,
    UI_SETTINGS_CARD,
    UI_SETTINGS_WIFI,
    UI_SETTINGS_BATTERY,
    UI_SETTINGS_REMOTE,
    UI_SETTINGS_NAMES,    /* saved names, opened from Players */
    UI_SETTINGS_KEYBOARD, /* name keyboard, opened from the saved names */
    UI_SETTINGS_COUNT
} lpui_settings_screen_t;

typedef enum {
    UI_BTN_PRIMARY,   /* accent fill */
    UI_BTN_SECONDARY, /* surface-2 fill */
    UI_BTN_CARD,      /* surface with an outline; checked: accent outline */
    UI_BTN_CIRCLE,    /* round; checked: accent fill */
    UI_BTN_TILE,      /* surface-2 square */
    UI_BTN_ROW,       /* full-width settings row */
    UI_BTN_SEGMENT,   /* option inside a segmented control; checked: accent fill */
    UI_BTN_KIND_COUNT
} lpui_btn_kind_t;

/* State shared by every screen. Owned by ui.c. */
typedef struct {
    lp_game_t *game;
    lp_settings_t *settings;
    lp_stats_t *stats;     /* owned by ui.c, saved with the game */
    lp_history_t *history; /* owned by ui.c, saved with the game; every life and counter change goes through it */
    lp_match_t *match;     /* owned by ui.c, saved with the game; kept across Next game */
    const lp_ui_platform_t *platform;
    lp_rng_t rng;
    lp_format_t format;
    bool in_game;
} lpui_state_t;

extern lpui_state_t lpui_state;

/* An lp_text_t argument that means "no text": a row with no second line, a title set later. */
#define UI_NO_TEXT LP_TEXT_COUNT

/* lpui_theme.c */
void lpui_theme_init(void);
lv_color_t lpui_palette_color(lp_color_t color);
/* The color's name; UI_NO_TEXT for an invalid color. */
lp_text_t lpui_palette_name(lp_color_t color);
lv_color_t lpui_seat_color(uint8_t seat);
lv_obj_t *lpui_screen_create(void);
lv_obj_t *lpui_box(lv_obj_t *parent, int32_t w, int32_t h);
void lpui_fill(lv_obj_t *obj, uint32_t color, lv_opa_t opa, int32_t radius);
lv_obj_t *lpui_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text);
/* The text `id` in the current language. The pointer stays valid for the whole run. */
const char *lpui_text(lp_text_t id);
/* Points `label` at the table's text `id`, not a copy, so a language switch changes it in place (ADR 0005); a label
 * in dot mode gets a copy tagged with the id instead. Fixed texts always go through it or the helpers below; text
 * built from numbers or names is set by refresh functions. */
void lpui_set_text(lv_obj_t *label, lp_text_t id);
/* Sets a text built from numbers or names (a copy) and drops the label's id, so a language switch leaves it to the
 * screen's refresh. Dot-mode labels that also show fixed texts take their other texts through it. */
void lpui_set_text_fmt(lv_obj_t *label, const char *format, ...) LV_FORMAT_ATTRIBUTE(2, 3);
/* Cuts `label` to one line with an ellipsis. Dot mode writes the ellipsis into the text, so a label pointing into
 * the table takes a tagged copy first; never set LV_LABEL_LONG_DOT directly. */
void lpui_label_dot(lv_obj_t *label);
/* lpui_label with a table text that follows the language. */
lv_obj_t *lpui_label_text(lv_obj_t *parent, const lv_font_t *font, uint32_t color, lp_text_t id);
/* Points every label that shows a table text at the same text in the current language. */
void lpui_retext_labels(void);
lv_obj_t *lpui_button(lv_obj_t *parent, lpui_btn_kind_t kind, int32_t w, int32_t h, lv_event_cb_t cb, void *user_data);
lv_obj_t *lpui_button_text(lv_obj_t *button, const lv_font_t *font, const char *text);
/* lpui_button_text with a table text that follows the language. */
lv_obj_t *lpui_button_text_id(lv_obj_t *button, const lv_font_t *font, lp_text_t id);
lv_obj_t *lpui_image(lv_obj_t *parent, const lv_image_dsc_t *src, uint32_t color);
lv_obj_t *lpui_switch(lv_obj_t *parent, bool on);
/* A main menu page's title, under the menu's status line. */
lv_obj_t *lpui_page_title(lv_obj_t *page, lp_text_t title);
/* The 16 px logo and LIFEPAD at the left of the main menu's status line, as one object. */
lv_obj_t *lpui_brand_line(lv_obj_t *screen);
lv_obj_t *lpui_sub_header(lv_obj_t *screen, lp_text_t title, lv_event_cb_t back_cb);
lv_obj_t *lpui_bar(lv_obj_t *parent, int32_t w, int32_t h);
void lpui_set_flag(lv_obj_t *obj, lv_obj_flag_t flag, bool on);

/* ui.c: navigation */
const char *lpui_seat_label(uint8_t seat, char buf[UI_SEAT_LABEL_SIZE]);
const char *lpui_format_duration(uint32_t ms, char buf[UI_DURATION_SIZE]);
void lpui_after_change(void);
/* Switches every screen to `language` at once and stores it in the settings; ignores an invalid language. */
void lpui_set_language(lp_language_t language);
void lpui_show_menu(void);
void lpui_start_game(lp_format_t format, uint8_t players);
void lpui_resume_game(void);
void lpui_open_tool(lpui_tool_t tool);
void lpui_show_settings(lpui_settings_screen_t screen);
void lpui_apply_brightness(void);
/* After the settings were replaced as a whole: every text in their language, the brightness. The menu and the
 * table read the rest when they show. */
void lpui_apply_settings(void);
/* The local wall-clock time from the host (platform->read_time), or 0 when it has none. */
uint32_t lpui_local_time(void);
bool lpui_is_sleeping(void);
/* Puts the screen to sleep now, as the sleep timer does (the power key's tap); nothing when already asleep. */
void lpui_sleep_now(void);
/* Wakes the screen and restores the brightness; nothing when awake. */
void lpui_wake(void);
/* Asks the host to store everything at once: the game (even when only the turn clocks moved), the records and the
 * card's backup, when they differ from what was stored. Before switching off. */
void lpui_save_now(void);
/* Asks the host for `sound` when lp_sound_plays allows it at the Sound setting, the hook is set and the screen
 * is awake. */
void lpui_play_sound(lp_sound_t sound);

/* lpui_menu.c */
void lpui_menu_create(void);
lv_obj_t *lpui_menu_screen(void);
void lpui_menu_refresh(void);
/* Rebuilds the menu's texts made from numbers and page names after a language switch. */
void lpui_menu_retext(void);
/* Hides the menu's Go to sheet. */
void lpui_menu_close_goto(void);

/* lpui_tools.c */
void lpui_dice_create(lv_obj_t *parent, int32_t top, uint8_t instance);
void lpui_coin_create(lv_obj_t *parent, int32_t top, uint8_t instance);
void lpui_tools_create(void);
/* Rebuilds the dice and coin texts made from numbers after a language switch. */
void lpui_tools_retext(void);
lv_obj_t *lpui_tool_screen(lpui_tool_t tool);

/* lpui_table.c */
void lpui_tables_create(void);
lv_obj_t *lpui_table_show(void);
bool lpui_table_is_screen(const lv_obj_t *screen);
void lpui_table_refresh(void);
/* Clears the delta pills, stops a hold and hides the Monarch's reminder: for a new game, a restart, Undo, a
 * group action and the end of a game. */
void lpui_table_reset_tallies(void);
/* Drops every reminder card waiting on the panels: for a new game, a restart, a rematch and the end of a game. */
void lpui_table_clear_reminders(void);
/* Ends the previous player's offer to take their turn back (another change, or its time is up). */
void lpui_table_end_take_back(void);
/* After an End turn was undone: drops the reminders it showed and the take-back offer, and refreshes. */
void lpui_table_turn_taken_back(void);
void lpui_table_restart_clock(void);
void lpui_table_start_pick(lpui_pick_t mode);
void lpui_table_cancel_pick(void);
void lpui_table_flash(uint8_t seat);
/* Adds `delta` to `seat`'s delta pill, as after a tap, and shows it. */
void lpui_table_show_change(uint8_t seat, int delta);
bool lpui_table_seat_flipped(uint8_t seat);
/* A press of the remote: ends the active player's turn as a tap on the gold name pill does, and returns true, only
 * when a table is the active screen with a game in progress that has not ended, and no sheet, pick or power card
 * lies over it. Otherwise does nothing and returns false. */
bool lpui_table_remote_end_turn(void);

/* lpui_sheets.c */
void lpui_sheets_create(void);
void lpui_sheet_open_game(void);
void lpui_sheet_open_counters(uint8_t seat);
void lpui_sheet_open_summary(void);
/* The detail of one player, as from a summary row. */
void lpui_sheet_open_detail(uint8_t seat);
/* Ends the game with `winner` and opens the final summary. */
void lpui_sheets_end_game(uint8_t winner);
void lpui_sheets_check_decided(void);
void lpui_sheets_reset_game(void);
void lpui_sheets_close(void);
/* Whether a sheet (or the winner card) is shown over the table. */
bool lpui_sheets_open(void);
/* A hidden square sheet on the top layer, centered and rotatable; lpui_sheets_close hides it too. */
lv_obj_t *lpui_sheet_add(int32_t size);
/* Closes every sheet, then shows the scrim and `sheet`; `locked` keeps the scrim from closing it. */
void lpui_sheet_show(lv_obj_t *sheet, bool locked);
/* A 56 px round - or + button at (x, y). */
lv_obj_t *lpui_sheet_add_step(lv_obj_t *parent, int32_t x, int32_t y, bool plus, lv_event_cb_t cb, void *ctx);
/* Shows the game menu again as it was turned. */
void lpui_sheet_back_to_game(void);

/* lpui_history.c: the History and Drain sheets, opened from the game menu turned by `rotation`. */
void lpui_history_sheets_create(void);
void lpui_sheet_open_history(int32_t rotation);
void lpui_sheet_open_group(int32_t rotation);

/* lpui_player.c: the player sheet (Change life, Swap life, Reminders, Leave game), for a player still in while
 * the game runs; it faces that player. */
void lpui_player_sheets_create(void);
/* False (nothing shown) for a player who is out, an invalid seat, or a game that has ended. */
bool lpui_sheet_open_player(uint8_t seat);
/* "Lose 1 life", "Draw 2 cards", "Upkeep trigger": what a reminder shows. */
const char *lpui_reminder_text(const lp_reminder_t *reminder, char *buf, size_t size);

/* lpui_leave.c: the Leave sheet, for a player still in while the game runs, turned by `rotation` (0.1 degree
 * units); its Back returns to the player detail with `from_detail`, else to the player sheet. */
void lpui_leave_sheet_create(void);
void lpui_sheet_open_leave(uint8_t seat, int32_t rotation, bool from_detail);
/* Takes back a first tap on Won the game; lpui_sheets_close calls it. */
void lpui_leave_sheet_disarm(void);

/* lpui_match.c: the match sheet, for a player of a best-of-three match while the game runs; it faces that
 * player. */
void lpui_match_sheet_create(void);
void lpui_sheet_open_match(uint8_t seat);
/* A 14 px circle for one game to win, and its look: a ring in `ring` at `ring_opa` until won, the accent after. */
lv_obj_t *lpui_match_dot(lv_obj_t *parent);
void lpui_match_dot_set(lv_obj_t *dot, bool won, uint32_t ring, lv_opa_t ring_opa);

/* lpui_settings.c */
void lpui_settings_create(void);
lv_obj_t *lpui_settings_screen(lpui_settings_screen_t screen);
void lpui_settings_refresh(lpui_settings_screen_t screen);
/* Rebuilds the settings texts made from numbers and names, and the keyboard's keys, after a language switch. */
void lpui_settings_retext(void);

/* lpui_records.c: the playgroup records, which it owns and saves, and the Records page with its Player and
 * Group screens. Load the records before building the menu, whose Records page lpui_records_page_create fills. */
void lpui_records_load(void);
void lpui_records_page_create(lv_obj_t *page);
void lpui_records_create(void);
void lpui_records_refresh(void);
/* The records as they stand, for the companion page. */
const lp_records_t *lpui_records_current(void);
/* Counts the game that just ended (lp_stats_end done), when it counts. */
void lpui_records_game_ended(void);
/* After a winner fix on the ended game: counts it again in place of the count it had; `match_was_decided`
 * tells whether its match had a winner before the fix, so a match the fix decides counts once. */
void lpui_records_winner_fixed(bool match_was_decided);
/* From the save timer: stores the records when they changed since the last successful save. */
void lpui_records_save_check(void);

/* lpui_card.c: the microSD card. */
/* Reads the settings backup once; `settings_loaded` tells whether the game save loaded, for the offer at boot. */
void lpui_card_load(bool settings_loaded);
/* From the save timer: hands the settings' text to the host when it changed. */
void lpui_card_save_check(void);
/* Appends the game that just ended, or whose winner was fixed, to the archive. */
void lpui_card_game_ended(void);
/* Builds the microSD card sub-screen on `screen`; refresh it before showing it. */
void lpui_card_build(lv_obj_t *screen, lv_event_cb_t on_back);

/* ui_wifi.c */
void lpui_wifi_build(lv_obj_t *screen, lv_event_cb_t on_back);
/* Shows the screen's state as it is on opening: off, or the timeout or failure that ended the last session. */
void lpui_wifi_refresh(void);
/* The Settings page's Wi-Fi tile caption ("Turned off", or "Not available" without Wi-Fi). */
void lpui_wifi_set_status_label(lv_obj_t *label);
/* Whether Wi-Fi is starting or on: the screen then neither dims nor sleeps. */
bool lpui_wifi_is_on(void);
void lpui_card_refresh(void);
/* The Settings page's subtitle for the card row, kept up to date by the card. */
void lpui_card_set_status_label(lv_obj_t *label);
/* The restore offer at boot: build it, then show it once the menu shows (only when it applies). */
void lpui_card_offer_create(void);
void lpui_card_offer_show(void);

/* ui_remote.c: the Bluetooth remote (knowledge/domain/remote.md). */
/* Builds Settings -> Remote on `screen`; lpui_remote_refresh shows its state. */
void lpui_remote_build(lv_obj_t *screen, lv_event_cb_t on_back);
/* Shows the last status on the Remote screen and the tile: on opening the screen and after a language switch. */
void lpui_remote_refresh(void);
/* The Settings page's Remote tile caption: Not paired, Connected, Asleep, Paused, or Not available without the
 * hooks. */
void lpui_remote_set_status_label(lv_obj_t *label);
/* Reads the remote now and every 100 ms when the host has one; an accepted press wakes the screen, then flashes the
 * Remote screen's test row or ends the turn (lpui_table_remote_end_turn). Call once, after the screens exist. */
void lpui_remote_start(void);

/* lpui_battery.c: indicators only, refreshed together from one reading. Build them first, then call
 * lpui_battery_start. */
/* The percentage and battery (with a bolt on external power), hidden without a reading; position it with
 * lv_obj_align, which keeps its right edge as the text changes width. NULL when the pool is full. */
lv_obj_t *lpui_battery_indicator(lv_obj_t *parent);
/* The low-battery badge, floating over the bottom edge of `hub`; a tap on it reaches the hub. */
void lpui_battery_badge(lv_obj_t *hub);
/* Reads the battery now and every 5 s, and redraws the indicators when the reading changed. Entering the low state
 * asks for the alert; three empty readings in a row open the battery empty card, and a reading not on battery closes
 * it. */
void lpui_battery_start(void);
/* Whether the last reading was on battery: the state normal or low (never with Battery fitted off). */
bool lpui_battery_on_battery(void);
/* Redraws the indicators, the tile and the Battery screen from the last reading, as Battery fitted now says: after
 * the setting or the language changed. It does not read again. */
void lpui_battery_refresh(void);
/* Builds Settings -> Battery on `screen`: the Battery fitted switch, the reading and a note. */
void lpui_battery_build(lv_obj_t *screen, lv_event_cb_t on_back);
/* The Settings page's Battery tile caption: the level, No reading, or Not fitted. */
void lpui_battery_set_status_label(lv_obj_t *label);

/* ui_power.c: the power key and the cards that switch the board off (knowledge/domain/power.md). Build after the
 * sheets, so its cards sit above them. */
void lpui_power_create(void);
/* Shows the Switching off card, saves at once and calls platform->power_off. Once only; nothing without the hook. */
void lpui_power_off(void);
/* Whether platform->power_off was called. */
bool lpui_power_is_off(void);
/* Whether a power card (hold to switch off, Switching off, battery empty) is shown. */
bool lpui_power_card_shown(void);
/* Opens the battery empty card (waking the screen, with the alert), which switches off after its countdown. */
void lpui_power_battery_empty(void);
/* Closes the battery empty card while it counts down: power arrived, or the reading was lost. */
void lpui_power_battery_ok(void);

#endif
