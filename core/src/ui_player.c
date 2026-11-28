/* The player sheet, opened by holding a name pill: Extra turn, and its Change life (keypad), Swap life and
 * Reminders sheets. Each faces its player. */
#include "ui_internal.h"

#include <string.h>

#define SHEET 456
#define ROW_W (SHEET - 40)
#define HEADER_BUTTON_W 104
#define TITLE_X 48
#define TITLE_W (SHEET - TITLE_X - 20 - HEADER_BUTTON_W - 12)
#define BUTTON_Y (SHEET - 76)
/* Player sheet rows. */
#define ROW_H 64
#define ROW_TOP 80
#define ROW_STEP (ROW_H + 10)
#define TEXT_X 60
/* Keypad: three columns of keys and a column of actions beside them. */
#define FIELD_Y 76
#define KEYS_Y 144
#define KEY_W 76
#define KEY_H 66
#define KEY_GAP 8
#define ACTIONS_X (20 + 3 * KEY_W + 2 * KEY_GAP + 12)
#define ACTIONS_W (SHEET - 20 - ACTIONS_X)
#define ACTION_H 90
#define AMOUNT_DIGITS 3
/* Reminders list and editor. */
#define REM_ROW_TOP 144
#define REM_ROW_H 60
#define REM_ROW_STEP (REM_ROW_H + 8)
#define SEG_H 56

typedef enum {
    SHEET_PLAYER,
    SHEET_KEYPAD,
    SHEET_SWAP,
    SHEET_REMINDERS,
    SHEET_COUNT
} player_sheet_t;

typedef enum {
    ROW_CHANGE_LIFE,
    ROW_SWAP,
    ROW_EXTRA_TURN,
    ROW_REMINDERS,
    ROW_LEAVE,
    ROW_COUNT
} player_row_t;

typedef enum {
    KEYPAD_LOSE,
    KEYPAD_GAIN,
    KEYPAD_SET,
    KEYPAD_ACTION_COUNT
} keypad_action_t;

/* Keys in reading order: 1-9, then clear, 0 and backspace. */
#define KEY_CLEAR 9
#define KEY_BACKSPACE 11
#define KEY_COUNT 12

typedef struct {
    lv_obj_t *sheet;
    lv_obj_t *dot;
    lv_obj_t *title;
} sheet_head_t;

typedef struct {
    lv_obj_t *button;
    lv_obj_t *title;
    lv_obj_t *note;
} action_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *dot;
    lv_obj_t *name;
    lv_obj_t *note;
    lv_obj_t *mine;
    lv_obj_t *theirs;
} swap_row_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *text;
    lv_obj_t *when;
} reminder_row_t;

static sheet_head_t s_heads[SHEET_COUNT];
static lv_obj_t *s_reminders_note;
static lv_obj_t *s_extra_row;
static lv_obj_t *s_extra_note;

static lv_obj_t *s_field_amount;
static lv_obj_t *s_field_hint;
static lv_obj_t *s_field_life;
static action_t s_actions[KEYPAD_ACTION_COUNT];

static lv_obj_t *s_swap_caption;
static swap_row_t s_swap_rows[LP_MAX_PLAYERS - 1];

static lv_obj_t *s_list;
static lv_obj_t *s_list_caption;
static lv_obj_t *s_done;
static reminder_row_t s_reminder_rows[LP_REMINDERS_MAX];
static lv_obj_t *s_add;
static lv_obj_t *s_full;
static lv_obj_t *s_editor;
static lv_obj_t *s_when[LP_REMINDER_WHEN_COUNT];
static lv_obj_t *s_what[LP_REMINDER_WHAT_COUNT];
static lv_obj_t *s_amount_row;
static lv_obj_t *s_amount_label;
static lv_obj_t *s_amount_value;
static lv_obj_t *s_preview;

static uint8_t s_seat;
static char s_digits[AMOUNT_DIGITS + 1];
static bool s_editing;
static lp_reminder_t s_draft;

/* LVGL keeps user_data pointers, so every context is static. */
static player_row_t s_row_ctx[ROW_COUNT];
static keypad_action_t s_keypad_ctx[KEYPAD_ACTION_COUNT];
static uint8_t s_key_ctx[KEY_COUNT];
static uint8_t s_swap_ctx[LP_MAX_PLAYERS - 1];
static uint8_t s_remove_ctx[LP_REMINDERS_MAX];
static lp_reminder_when_t s_when_ctx[LP_REMINDER_WHEN_COUNT];
static lp_reminder_what_t s_what_ctx[LP_REMINDER_WHAT_COUNT];
static int8_t s_step_ctx[2] = {-1, 1};

static lp_game_t *game(void)
{
    return lpui_state.game;
}

static bool is_life(lp_reminder_what_t what)
{
    return what == LP_REMINDER_LOSE_LIFE || what == LP_REMINDER_GAIN_LIFE;
}

const char *lpui_reminder_text(const lp_reminder_t *reminder, char *buf, size_t size)
{
    switch ((lp_reminder_what_t)reminder->what) {
    case LP_REMINDER_LOSE_LIFE:
        lv_snprintf(buf, size, lpui_text(reminder->amount == 1 ? LP_TEXT_REMINDER_LOSE_ONE : LP_TEXT_REMINDER_LOSE_MANY),
                    (unsigned)reminder->amount);
        break;
    case LP_REMINDER_GAIN_LIFE:
        lv_snprintf(buf, size, lpui_text(reminder->amount == 1 ? LP_TEXT_REMINDER_GAIN_ONE : LP_TEXT_REMINDER_GAIN_MANY),
                    (unsigned)reminder->amount);
        break;
    case LP_REMINDER_DRAW:
        if (reminder->amount == 1) {
            lv_snprintf(buf, size, "%s", lpui_text(LP_TEXT_DRAW_A_CARD));
        } else {
            lv_snprintf(buf, size, lpui_text(LP_TEXT_REMINDER_DRAW_MANY), (unsigned)reminder->amount);
        }
        break;
    case LP_REMINDER_OTHER:
    default:
        lv_snprintf(buf, size, "%s",
                    lpui_text(reminder->when == LP_REMINDER_UPKEEP ? LP_TEXT_UPKEEP_TRIGGER : LP_TEXT_END_STEP_TRIGGER));
        break;
    }
    return buf;
}

/* ---------- Shared parts ---------- */

static lv_obj_t *add_dot(lv_obj_t *parent, int32_t size)
{
    lv_obj_t *dot = lpui_box(parent, size, size);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    return dot;
}

/* A sheet with the seat dot and a title, and an optional 104x56 button at the top right. */
static void build_head(player_sheet_t which, lpui_btn_kind_t kind, lp_text_t button, lv_event_cb_t cb)
{
    sheet_head_t *head = &s_heads[which];
    head->sheet = lpui_sheet_add(SHEET);
    head->dot = add_dot(head->sheet, 18);
    lv_obj_set_pos(head->dot, 20, 29);
    head->title = lpui_label(head->sheet, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_pos(head->title, TITLE_X, 26);
    lv_obj_set_width(head->title, button != UI_NO_TEXT ? TITLE_W : SHEET - TITLE_X - 20);
    lpui_label_dot(head->title);
    if (button != UI_NO_TEXT) {
        lv_obj_t *b = lpui_button(head->sheet, kind, HEADER_BUTTON_W, 56, cb, NULL);
        lv_obj_set_pos(b, SHEET - 20 - HEADER_BUTTON_W, 10);
        lpui_button_text_id(b, &lp_font_bold_16, button);
        if (which == SHEET_REMINDERS) {
            s_done = b;
        }
    }
}

/* Shows `which` for the current seat, facing them, with "Name" or "Name · suffix" as its title; UI_NO_TEXT
 * for no suffix. */
static void show_sheet(player_sheet_t which, lp_text_t suffix)
{
    char name[UI_SEAT_LABEL_SIZE];
    sheet_head_t *head = &s_heads[which];
    lv_obj_set_style_bg_color(head->dot, lpui_seat_color(s_seat), 0);
    if (suffix != UI_NO_TEXT) {
        lpui_set_text_fmt(head->title, "%s \xC2\xB7 %s", lpui_seat_label(s_seat, name), lpui_text(suffix));
    } else {
        lpui_set_text_fmt(head->title, "%s", lpui_seat_label(s_seat, name));
    }
    lv_obj_set_style_transform_rotation(head->sheet, lpui_table_seat_flipped(s_seat) ? 1800 : 0, 0);
    lpui_sheet_show(head->sheet, false);
}

/* After a life change made here: close the sheets, show the delta pills and refresh the table. */
static void finish_life_change(const int before[LP_MAX_PLAYERS])
{
    lpui_sheets_close();
    /* Pills of their own, not added to a burst still showing (as after a group action). */
    lpui_table_reset_tallies();
    for (uint8_t p = 0; p < lp_game_players(game()); p++) {
        lpui_table_show_change(p, lp_game_life(game(), p) - before[p]);
    }
    lpui_table_refresh();
    lpui_after_change();
}

static void remember_life(int before[LP_MAX_PLAYERS])
{
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        before[p] = lp_game_life(game(), p);
    }
}

/* ---------- Player sheet ---------- */

static void open_keypad(void);
static void open_swap(void);
static void open_reminders(void);

static void refresh_reminders_note(void)
{
    const uint8_t count = lp_game_reminder_count(game(), s_seat);
    lp_reminder_t first;
    char text[32];
    if (count > 0 && lp_game_reminder(game(), s_seat, 0, &first)) {
        lpui_set_text_fmt(s_reminders_note, lpui_text(count == 1 ? LP_TEXT_REMINDERS_SET_ONE : LP_TEXT_REMINDERS_SET_MANY),
                          (unsigned)count,
                          lpui_reminder_text(&first, text, sizeof text), count > 1 ? ", ..." : "");
    } else {
        lpui_set_text(s_reminders_note, LP_TEXT_REMINDERS_NOTE);
    }
}

/* Only the active player queues extra turns: they come from spells cast in their own turn. */
static void refresh_extra_row(void)
{
    const uint8_t extra = lp_game_extra_turns(game());
    const bool mine = s_seat == lp_game_active(game());
    if (!mine) {
        lpui_set_text(s_extra_note, LP_TEXT_EXTRA_ONLY_OWN_TURN);
    } else if (extra >= LP_EXTRA_TURNS_MAX) {
        lpui_set_text_fmt(s_extra_note, lpui_text(LP_TEXT_EXTRA_QUEUED_MAX), (unsigned)extra);
    } else if (extra > 0) {
        lpui_set_text_fmt(s_extra_note, lpui_text(LP_TEXT_EXTRA_QUEUED), (unsigned)extra);
    } else {
        lpui_set_text(s_extra_note, LP_TEXT_EXTRA_NOTE);
    }
    lv_obj_set_state(s_extra_row, LV_STATE_DISABLED, !mine || extra >= LP_EXTRA_TURNS_MAX);
}

static void on_player_row(lv_event_t *e)
{
    switch (*(const player_row_t *)lv_event_get_user_data(e)) {
    case ROW_CHANGE_LIFE:
        open_keypad();
        break;
    case ROW_SWAP:
        open_swap();
        break;
    case ROW_EXTRA_TURN:
        if (lp_history_extra_turn(lpui_state.history, game(), lpui_state.stats, s_seat)) {
            lpui_sheets_close();
            lpui_table_refresh();
            lpui_after_change();
        }
        break;
    case ROW_REMINDERS:
        open_reminders();
        break;
    case ROW_LEAVE:
    default:
        lpui_sheet_open_leave(s_seat, lpui_table_seat_flipped(s_seat) ? 1800 : 0, false);
        break;
    }
}

static void on_cancel(lv_event_t *e)
{
    (void)e;
    lpui_sheets_close();
}

/* `note` is UI_NO_TEXT for a note the sheet fills when it opens. */
static void build_player_row(player_row_t row, const lv_image_dsc_t *icon, lp_text_t title, lp_text_t note)
{
    s_row_ctx[row] = row;
    lv_obj_t *b = lpui_button(s_heads[SHEET_PLAYER].sheet, UI_BTN_SECONDARY, ROW_W, ROW_H, on_player_row,
                              &s_row_ctx[row]);
    lv_obj_set_pos(b, 20, ROW_TOP + (int32_t)row * ROW_STEP);
    lv_obj_t *image = lpui_image(b, icon, UI_TEXT_2);
    lv_obj_align(image, LV_ALIGN_LEFT_MID, 18, 0);
    lv_obj_t *label = lpui_label_text(b, &lp_font_bold_18, UI_TEXT, title);
    lv_obj_set_pos(label, TEXT_X, 10);
    lv_obj_t *caption = lpui_label(b, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(caption, ROW_W - TEXT_X - 40);
    lpui_label_dot(caption);
    if (note != UI_NO_TEXT) {
        lpui_set_text(caption, note);
    }
    lv_obj_set_pos(caption, TEXT_X, 36);
    lv_obj_t *chevron = lpui_label(b, &lv_font_montserrat_16, UI_TEXT_2, LV_SYMBOL_RIGHT);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -16, 0);
    if (row == ROW_REMINDERS) {
        s_reminders_note = caption;
    } else if (row == ROW_EXTRA_TURN) {
        s_extra_row = b;
        s_extra_note = caption;
    }
}

/* Close sits in the header, as Back and Done do in the sheets it opens, so five rows fit. */
static void build_player_sheet(void)
{
    build_head(SHEET_PLAYER, UI_BTN_SECONDARY, LP_TEXT_CLOSE, on_cancel);
    build_player_row(ROW_CHANGE_LIFE, &lp_icon_keypad_24, LP_TEXT_CHANGE_LIFE, LP_TEXT_CHANGE_LIFE_NOTE);
    build_player_row(ROW_SWAP, &lp_icon_swap_24, LP_TEXT_SWAP_LIFE, LP_TEXT_SWAP_LIFE_NOTE);
    build_player_row(ROW_EXTRA_TURN, &lp_icon_extra_turn_24, LP_TEXT_EXTRA_TURN, UI_NO_TEXT);
    build_player_row(ROW_REMINDERS, &lp_icon_bell_24, LP_TEXT_REMINDERS, UI_NO_TEXT);
    build_player_row(ROW_LEAVE, &lp_icon_flag_24, LP_TEXT_LEAVE_GAME, LP_TEXT_LEAVE_GAME_NOTE);
}

static bool can_open(uint8_t seat)
{
    return seat < lp_game_players(game()) && !lpui_state.stats->ended && !lp_game_is_out(game(), seat);
}

bool lpui_sheet_open_player(uint8_t seat)
{
    if (!can_open(seat)) {
        return false;
    }
    s_seat = seat;
    refresh_reminders_note();
    refresh_extra_row();
    show_sheet(SHEET_PLAYER, UI_NO_TEXT);
    return true;
}

/* Back from a sheet opened here; the player sheet again, unless the player is out by now. */
static void on_back(lv_event_t *e)
{
    (void)e;
    if (!lpui_sheet_open_player(s_seat)) {
        lpui_sheets_close();
    }
}

/* ---------- Change life ---------- */

/* The typed digits as a number, or -1 when none are typed. */
static int typed_amount(void)
{
    if (s_digits[0] == '\0') {
        return -1;
    }
    int value = 0;
    for (const char *c = s_digits; *c != '\0'; c++) {
        value = value * 10 + (*c - '0');
    }
    return value;
}

static int clamp_life(int life)
{
    return life < LP_LIFE_MIN ? LP_LIFE_MIN : (life > LP_LIFE_MAX ? LP_LIFE_MAX : life);
}

/* "−12", "+5", using U+2212 as the delta pills do. */
static const char *signed_text(int value, char *buf, size_t size)
{
    lv_snprintf(buf, size, value < 0 ? "\xE2\x88\x92%d" : "+%d", value < 0 ? -value : value);
    return buf;
}

static const char *life_text(int life, char *buf, size_t size)
{
    lv_snprintf(buf, size, lpui_text(life < 0 ? LP_TEXT_LIFE_TOTAL_NEGATIVE : LP_TEXT_LIFE_TOTAL), life < 0 ? -life : life);
    return buf;
}

static void refresh_keypad(void)
{
    const int amount = typed_amount();
    const int life = lp_game_life(game(), s_seat);
    const bool typed = amount >= 0;
    char text[24];
    lv_label_set_text(s_field_amount, s_digits);
    lpui_set_flag(s_field_amount, LV_OBJ_FLAG_HIDDEN, !typed);
    lpui_set_flag(s_field_hint, LV_OBJ_FLAG_HIDDEN, typed);
    lv_label_set_text(s_field_life, life_text(life, text, sizeof text));
    for (int i = 0; i < KEYPAD_ACTION_COUNT; i++) {
        lv_obj_set_state(s_actions[i].button, LV_STATE_DISABLED, !typed);
    }
    if (!typed) {
        lpui_set_text(s_actions[KEYPAD_LOSE].title, LP_TEXT_LOSE);
        lpui_set_text(s_actions[KEYPAD_LOSE].note, LP_TEXT_FROM_THE_TOTAL);
        lpui_set_text(s_actions[KEYPAD_GAIN].title, LP_TEXT_GAIN);
        lpui_set_text(s_actions[KEYPAD_GAIN].note, LP_TEXT_TO_THE_TOTAL);
        lpui_set_text(s_actions[KEYPAD_SET].title, LP_TEXT_SET_TO);
        lpui_set_text(s_actions[KEYPAD_SET].note, LP_TEXT_AN_EXACT_TOTAL);
        return;
    }
    lv_label_set_text_fmt(s_actions[KEYPAD_LOSE].title, lpui_text(LP_TEXT_LOSE_N), amount);
    lv_label_set_text(s_actions[KEYPAD_LOSE].note, life_text(clamp_life(life - amount), text, sizeof text));
    lv_label_set_text_fmt(s_actions[KEYPAD_GAIN].title, lpui_text(LP_TEXT_GAIN_N), amount);
    lv_label_set_text(s_actions[KEYPAD_GAIN].note, life_text(clamp_life(life + amount), text, sizeof text));
    lv_label_set_text_fmt(s_actions[KEYPAD_SET].title, lpui_text(LP_TEXT_SET_TO_N), amount);
    lv_label_set_text(s_actions[KEYPAD_SET].note,
                      amount == life ? lpui_text(LP_TEXT_NO_CHANGE) : signed_text(amount - life, text, sizeof text));
}

static void on_key(lv_event_t *e)
{
    const uint8_t key = *(const uint8_t *)lv_event_get_user_data(e);
    const size_t len = strlen(s_digits);
    if (key == KEY_CLEAR) {
        s_digits[0] = '\0';
    } else if (key == KEY_BACKSPACE) {
        if (len > 0) {
            s_digits[len - 1] = '\0';
        }
    } else {
        const char digit = key == 10 ? '0' : (char)('1' + key);
        /* A leading 0 is replaced, so "0" then "7" reads 7. */
        if (len == 1 && s_digits[0] == '0') {
            s_digits[0] = digit;
        } else if (len < AMOUNT_DIGITS) {
            s_digits[len] = digit;
            s_digits[len + 1] = '\0';
        }
    }
    refresh_keypad();
}

static void on_keypad_action(lv_event_t *e)
{
    const int amount = typed_amount();
    if (amount < 0) {
        return;
    }
    const int life = lp_game_life(game(), s_seat);
    int delta;
    switch (*(const keypad_action_t *)lv_event_get_user_data(e)) {
    case KEYPAD_LOSE:
        delta = -amount;
        break;
    case KEYPAD_GAIN:
        delta = amount;
        break;
    case KEYPAD_SET:
    default:
        delta = amount - life;
        break;
    }
    int before[LP_MAX_PLAYERS];
    remember_life(before);
    /* Never merged: it is a History row of its own, which Undo takes back alone. */
    if (!lp_history_life(lpui_state.history, game(), lpui_state.stats, s_seat, delta, false)) {
        return;
    }
    finish_life_change(before);
}

static void build_action(keypad_action_t which, int32_t y, lpui_btn_kind_t kind, uint32_t title_color,
                         uint32_t note_color)
{
    s_keypad_ctx[which] = which;
    action_t *a = &s_actions[which];
    a->button = lpui_button(s_heads[SHEET_KEYPAD].sheet, kind, ACTIONS_W, ACTION_H, on_keypad_action,
                            &s_keypad_ctx[which]);
    lv_obj_set_pos(a->button, ACTIONS_X, y);
    a->title = lpui_label(a->button, &lp_font_bold_18, title_color, "");
    lv_obj_set_pos(a->title, 14, 22);
    a->note = lpui_label(a->button, &lp_font_bold_14, note_color, "");
    lv_obj_set_pos(a->note, 14, 50);
}

static void build_keypad_sheet(void)
{
    build_head(SHEET_KEYPAD, UI_BTN_SECONDARY, LP_TEXT_BACK, on_back);
    lv_obj_t *sheet = s_heads[SHEET_KEYPAD].sheet;

    lv_obj_t *field = lpui_box(sheet, ROW_W, 56);
    lpui_fill(field, UI_BG, LV_OPA_COVER, 14);
    lv_obj_set_style_border_width(field, 2, 0);
    lv_obj_set_style_border_color(field, lv_color_hex(UI_LINE), 0);
    lv_obj_set_pos(field, 20, FIELD_Y);
    s_field_amount = lpui_label(field, &lp_font_value_28, UI_TEXT, "");
    lv_obj_align(s_field_amount, LV_ALIGN_LEFT_MID, 14, 0);
    s_field_hint = lpui_label_text(field, &lp_font_bold_16, UI_TEXT_2, LP_TEXT_TYPE_AN_AMOUNT);
    lv_obj_align(s_field_hint, LV_ALIGN_LEFT_MID, 14, 0);
    s_field_life = lpui_label(field, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_align(s_field_life, LV_ALIGN_RIGHT_MID, -14, 0);

    static const char *const k_keys[KEY_COUNT] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "C", "0",
                                                  LV_SYMBOL_BACKSPACE};
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
        s_key_ctx[i] = i;
        lv_obj_t *key = lpui_button(sheet, UI_BTN_SECONDARY, KEY_W, KEY_H, on_key, &s_key_ctx[i]);
        lv_obj_set_pos(key, 20 + (i % 3) * (KEY_W + KEY_GAP), KEYS_Y + (i / 3) * (KEY_H + KEY_GAP));
        if (i == KEY_CLEAR) {
            lv_obj_set_style_text_color(lpui_button_text(key, &lp_font_bold_16, k_keys[i]), lv_color_hex(UI_TEXT_2), 0);
        } else if (i == KEY_BACKSPACE) {
            lv_obj_set_style_text_color(lpui_button_text(key, &lv_font_montserrat_18, k_keys[i]),
                                        lv_color_hex(UI_TEXT_2), 0);
        } else {
            lpui_button_text(key, &lp_font_value_28, k_keys[i]);
        }
    }

    build_action(KEYPAD_LOSE, KEYS_Y, UI_BTN_SECONDARY, UI_LOSS, UI_TEXT_2);
    build_action(KEYPAD_GAIN, KEYS_Y + ACTION_H + KEY_GAP, UI_BTN_SECONDARY, UI_GAIN, UI_TEXT_2);
    build_action(KEYPAD_SET, KEYS_Y + 2 * (ACTION_H + KEY_GAP), UI_BTN_PRIMARY, UI_ON_ACCENT, UI_ON_ACCENT);
}

static void open_keypad(void)
{
    s_digits[0] = '\0';
    refresh_keypad();
    show_sheet(SHEET_KEYPAD, LP_TEXT_SHEET_LIFE);
}

/* ---------- Swap life ---------- */

static void refresh_swap(void)
{
    char name[UI_SEAT_LABEL_SIZE];
    const int mine = lp_game_life(game(), s_seat);
    lv_label_set_text_fmt(s_swap_caption, lpui_text(LP_TEXT_SWAP_HINT), lpui_seat_label(s_seat, name), mine);
    uint8_t shown = 0;
    for (uint8_t p = 0; p < lp_game_players(game()); p++) {
        if (p == s_seat) {
            continue;
        }
        swap_row_t *row = &s_swap_rows[shown];
        s_swap_ctx[shown] = p;
        shown++;
        const int theirs = lp_game_life(game(), p);
        const bool out = lp_game_is_out(game(), p);
        lv_obj_set_style_bg_color(row->dot, lpui_seat_color(p), 0);
        lv_label_set_text(row->name, lpui_seat_label(p, name));
        if (out) {
            lpui_set_text(row->note, LP_TEXT_OUT);
        } else if (theirs == mine) {
            lpui_set_text(row->note, LP_TEXT_SAME_TOTAL);
        } else {
            lv_label_set_text_fmt(row->note, lpui_text(theirs == 1 || theirs == -1 ? LP_TEXT_LIFE_N_ONE : LP_TEXT_LIFE_N_MANY),
                                  theirs);
        }
        lv_label_set_text_fmt(row->mine, "%d", mine);
        lv_label_set_text_fmt(row->theirs, "%d", theirs);
        lv_obj_set_state(row->row, LV_STATE_DISABLED, out || theirs == mine);
        lv_obj_remove_flag(row->row, LV_OBJ_FLAG_HIDDEN);
    }
    for (uint8_t i = shown; i < LP_MAX_PLAYERS - 1; i++) {
        lv_obj_add_flag(s_swap_rows[i].row, LV_OBJ_FLAG_HIDDEN);
    }
}

static void on_swap(lv_event_t *e)
{
    const uint8_t other = *(const uint8_t *)lv_event_get_user_data(e);
    int before[LP_MAX_PLAYERS];
    remember_life(before);
    if (!lp_history_swap(lpui_state.history, game(), lpui_state.stats, s_seat, other)) {
        return;
    }
    finish_life_change(before);
}

static void build_swap_sheet(void)
{
    build_head(SHEET_SWAP, UI_BTN_SECONDARY, LP_TEXT_BACK, on_back);
    lv_obj_t *sheet = s_heads[SHEET_SWAP].sheet;
    s_swap_caption = lpui_label(sheet, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(s_swap_caption, ROW_W);
    lv_label_set_long_mode(s_swap_caption, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s_swap_caption, 20, 76);
    for (uint8_t i = 0; i < LP_MAX_PLAYERS - 1; i++) {
        swap_row_t *row = &s_swap_rows[i];
        row->row = lpui_button(sheet, UI_BTN_SECONDARY, ROW_W, ROW_H, on_swap, &s_swap_ctx[i]);
        lv_obj_set_pos(row->row, 20, 128 + (int32_t)i * ROW_STEP);
        row->dot = add_dot(row->row, 14);
        lv_obj_align(row->dot, LV_ALIGN_LEFT_MID, 18, 0);
        row->name = lpui_label(row->row, &lp_font_bold_18, UI_TEXT, "");
        lv_obj_set_pos(row->name, 44, 10);
        row->note = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(row->note, 44, 36);
        lv_obj_t *pair = lpui_box(row->row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(pair, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(pair, 6, 0);
        lv_obj_align(pair, LV_ALIGN_RIGHT_MID, -16, 0);
        row->mine = lpui_label(pair, &lp_font_bold_16, UI_TEXT_2, "");
        lpui_image(pair, &lp_icon_swap_14, UI_TEXT_2);
        row->theirs = lpui_label(pair, &lp_font_bold_16, UI_TEXT_2, "");
    }
}

static void open_swap(void)
{
    refresh_swap();
    show_sheet(SHEET_SWAP, LP_TEXT_SHEET_SWAP);
}

/* ---------- Reminders ---------- */

static void refresh_editor(void)
{
    for (int i = 0; i < LP_REMINDER_WHEN_COUNT; i++) {
        lv_obj_set_state(s_when[i], LV_STATE_CHECKED, i == s_draft.when);
    }
    for (int i = 0; i < LP_REMINDER_WHAT_COUNT; i++) {
        lv_obj_set_state(s_what[i], LV_STATE_CHECKED, i == s_draft.what);
    }
    const bool other = s_draft.what == LP_REMINDER_OTHER;
    lpui_set_flag(s_amount_row, LV_OBJ_FLAG_HIDDEN, other);
    lpui_set_text(s_amount_label, s_draft.what == LP_REMINDER_DRAW ? LP_TEXT_CARDS : LP_TEXT_LIFE);
    lv_label_set_text_fmt(s_amount_value, "%u", (unsigned)s_draft.amount);
    char name[UI_SEAT_LABEL_SIZE];
    char text[32];
    lp_reminder_t shown = s_draft;
    if (other) {
        shown.amount = 0;
    }
    if (s_draft.when == LP_REMINDER_UPKEEP) {
        lv_label_set_text_fmt(s_preview, lpui_text(LP_TEXT_SHOWS_AT_UPKEEP), lpui_reminder_text(&shown, text, sizeof text),
                              lpui_seat_label(s_seat, name),
                              is_life((lp_reminder_what_t)s_draft.what) ? lpui_text(LP_TEXT_WITH_APPLY) : "");
    } else {
        lv_label_set_text_fmt(s_preview, lpui_text(LP_TEXT_SHOWS_AT_END_STEP), lpui_reminder_text(&shown, text, sizeof text),
                              lpui_seat_label(s_seat, name),
                              is_life((lp_reminder_what_t)s_draft.what) ? lpui_text(LP_TEXT_WITH_APPLY) : "");
    }
}

static void refresh_reminders(void)
{
    char name[UI_SEAT_LABEL_SIZE];
    char text[32];
    lpui_set_flag(s_list, LV_OBJ_FLAG_HIDDEN, s_editing);
    lpui_set_flag(s_editor, LV_OBJ_FLAG_HIDDEN, !s_editing);
    lpui_set_flag(s_done, LV_OBJ_FLAG_HIDDEN, s_editing);
    if (s_editing) {
        lv_obj_set_width(s_heads[SHEET_REMINDERS].title, SHEET - TITLE_X - 20);
        lpui_set_text(s_heads[SHEET_REMINDERS].title, LP_TEXT_ADD_REMINDER);
        refresh_editor();
        return;
    }
    lv_obj_set_width(s_heads[SHEET_REMINDERS].title, TITLE_W);
    lpui_set_text_fmt(s_heads[SHEET_REMINDERS].title, lpui_text(LP_TEXT_REMINDERS_TITLE), lpui_seat_label(s_seat, name));
    lv_label_set_text_fmt(s_list_caption, lpui_text(LP_TEXT_REMINDERS_INTRO), name);
    const uint8_t count = lp_game_reminder_count(game(), s_seat);
    for (uint8_t i = 0; i < LP_REMINDERS_MAX; i++) {
        lp_reminder_t r;
        const bool shown = lp_game_reminder(game(), s_seat, i, &r);
        lpui_set_flag(s_reminder_rows[i].row, LV_OBJ_FLAG_HIDDEN, !shown);
        if (shown) {
            lv_label_set_text(s_reminder_rows[i].text, lpui_reminder_text(&r, text, sizeof text));
            lpui_set_text(s_reminder_rows[i].when, r.when == LP_REMINDER_UPKEEP ? LP_TEXT_UPKEEP_WHEN : LP_TEXT_END_STEP_WHEN);
        }
    }
    const bool full = count >= LP_REMINDERS_MAX;
    lpui_set_flag(s_add, LV_OBJ_FLAG_HIDDEN, full);
    lpui_set_flag(s_full, LV_OBJ_FLAG_HIDDEN, !full);
    lv_obj_set_y(s_add, REM_ROW_TOP + (int32_t)count * REM_ROW_STEP);
}

static void on_remove(lv_event_t *e)
{
    if (lp_game_remove_reminder(game(), s_seat, *(const uint8_t *)lv_event_get_user_data(e))) {
        refresh_reminders();
        lpui_after_change();
    }
}

static void on_add(lv_event_t *e)
{
    (void)e;
    s_draft = (lp_reminder_t){.when = LP_REMINDER_UPKEEP, .what = LP_REMINDER_LOSE_LIFE, .amount = 1};
    s_editing = true;
    refresh_reminders();
}

static void on_when(lv_event_t *e)
{
    s_draft.when = (uint8_t)*(const lp_reminder_when_t *)lv_event_get_user_data(e);
    refresh_editor();
}

static void on_what(lv_event_t *e)
{
    s_draft.what = (uint8_t)*(const lp_reminder_what_t *)lv_event_get_user_data(e);
    refresh_editor();
}

static void on_amount(lv_event_t *e)
{
    const int next = s_draft.amount + *(const int8_t *)lv_event_get_user_data(e);
    s_draft.amount = (uint8_t)(next < 1 ? 1 : (next > LP_REMINDER_AMOUNT_MAX ? LP_REMINDER_AMOUNT_MAX : next));
    refresh_editor();
}

static void on_editor_cancel(lv_event_t *e)
{
    (void)e;
    s_editing = false;
    refresh_reminders();
}

static void on_editor_add(lv_event_t *e)
{
    (void)e;
    if (lp_game_add_reminder(game(), s_seat, s_draft)) {
        lpui_after_change();
    }
    s_editing = false;
    refresh_reminders();
}

/* A segmented control of `count` options from `y`, with the option buttons stored in `out`. */
static void build_segments(lv_obj_t *parent, int32_t y, int count, const lp_text_t *names, lv_obj_t **out,
                           lv_event_cb_t cb, void *ctx, size_t ctx_size)
{
    lv_obj_t *group = lpui_box(parent, ROW_W, SEG_H);
    lv_obj_set_pos(group, 20, y);
    lpui_fill(group, UI_SURFACE_2, LV_OPA_COVER, 14);
    const int32_t w = (ROW_W - 4 * (count + 1)) / count;
    for (int i = 0; i < count; i++) {
        lv_obj_t *option = lpui_button(group, UI_BTN_SEGMENT, w, 48, cb, (uint8_t *)ctx + (size_t)i * ctx_size);
        lv_obj_set_pos(option, 4 + i * (w + 4), 4);
        lpui_button_text_id(option, &lp_font_bold_14, names[i]);
        out[i] = option;
    }
}

static lv_obj_t *add_caption(lv_obj_t *parent, lp_text_t text, int32_t y)
{
    lv_obj_t *label = lpui_label_text(parent, &lp_font_bold_14, UI_TEXT_2, text);
    lv_obj_set_pos(label, 20, y);
    return label;
}

static void build_reminders_sheet(void)
{
    build_head(SHEET_REMINDERS, UI_BTN_PRIMARY, LP_TEXT_DONE, on_back);
    lv_obj_t *sheet = s_heads[SHEET_REMINDERS].sheet;

    /* Both modes fill the sheet below the header; only one shows. */
    s_list = lpui_box(sheet, SHEET, SHEET);
    lv_obj_set_pos(s_list, 0, 0);
    lv_obj_remove_flag(s_list, LV_OBJ_FLAG_CLICKABLE);
    s_list_caption = lpui_label(s_list, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(s_list_caption, ROW_W);
    lv_label_set_long_mode(s_list_caption, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s_list_caption, 20, 76);
    for (uint8_t i = 0; i < LP_REMINDERS_MAX; i++) {
        reminder_row_t *row = &s_reminder_rows[i];
        row->row = lpui_box(s_list, ROW_W, REM_ROW_H);
        lpui_fill(row->row, UI_SURFACE_2, LV_OPA_COVER, 14);
        lv_obj_set_pos(row->row, 20, REM_ROW_TOP + (int32_t)i * REM_ROW_STEP);
        row->text = lpui_label(row->row, &lp_font_bold_16, UI_TEXT, "");
        lv_obj_set_pos(row->text, 16, 9);
        row->when = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(row->when, 16, 32);
        s_remove_ctx[i] = i;
        lv_obj_t *remove = lpui_button(row->row, UI_BTN_SECONDARY, 56, 52, on_remove, &s_remove_ctx[i]);
        lv_obj_align(remove, LV_ALIGN_RIGHT_MID, -4, 0);
        lv_obj_set_style_text_color(lpui_button_text(remove, &lv_font_montserrat_18, LV_SYMBOL_CLOSE),
                                    lv_color_hex(UI_TEXT_2), 0);
    }
    s_add = lpui_button(s_list, UI_BTN_CARD, ROW_W, REM_ROW_H, on_add, NULL);
    lv_obj_set_x(s_add, 20);
    lv_obj_set_style_text_color(lpui_button_text_id(s_add, &lp_font_bold_16, LP_TEXT_ADD_REMINDER_BUTTON),
                                lv_color_hex(UI_TEXT_2), 0);
    s_full = lpui_label_text(s_list, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_REMINDERS_FULL);
    lv_obj_set_pos(s_full, 20, REM_ROW_TOP + LP_REMINDERS_MAX * REM_ROW_STEP + 8);

    s_editor = lpui_box(sheet, SHEET, SHEET);
    lv_obj_set_pos(s_editor, 0, 0);
    lv_obj_remove_flag(s_editor, LV_OBJ_FLAG_CLICKABLE);
    add_caption(s_editor, LP_TEXT_WHEN, 76);
    static const lp_text_t k_when[LP_REMINDER_WHEN_COUNT] = {LP_TEXT_UPKEEP, LP_TEXT_END_STEP};
    for (int i = 0; i < LP_REMINDER_WHEN_COUNT; i++) {
        s_when_ctx[i] = (lp_reminder_when_t)i;
    }
    build_segments(s_editor, 98, LP_REMINDER_WHEN_COUNT, k_when, s_when, on_when, s_when_ctx, sizeof s_when_ctx[0]);
    add_caption(s_editor, LP_TEXT_WHAT, 164);
    static const lp_text_t k_what[LP_REMINDER_WHAT_COUNT] = {LP_TEXT_LOSE_LIFE, LP_TEXT_GAIN_LIFE, LP_TEXT_DRAW,
                                                             LP_TEXT_OTHER};
    for (int i = 0; i < LP_REMINDER_WHAT_COUNT; i++) {
        s_what_ctx[i] = (lp_reminder_what_t)i;
    }
    build_segments(s_editor, 186, LP_REMINDER_WHAT_COUNT, k_what, s_what, on_what, s_what_ctx, sizeof s_what_ctx[0]);

    s_amount_row = lpui_box(s_editor, ROW_W, 56);
    lv_obj_set_pos(s_amount_row, 20, 252);
    lv_obj_remove_flag(s_amount_row, LV_OBJ_FLAG_CLICKABLE);
    s_amount_label = lpui_label(s_amount_row, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_align(s_amount_label, LV_ALIGN_LEFT_MID, 0, 0);
    /* − value + from the right edge: 56 px steps around a 48 px value, 4 px apart. */
    lpui_sheet_add_step(s_amount_row, ROW_W - 2 * 56 - 48 - 2 * 4, 0, false, on_amount, &s_step_ctx[0]);
    lpui_sheet_add_step(s_amount_row, ROW_W - 56, 0, true, on_amount, &s_step_ctx[1]);
    s_amount_value = lpui_label(s_amount_row, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(s_amount_value, 48);
    lv_obj_set_style_text_align(s_amount_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_amount_value, LV_ALIGN_RIGHT_MID, -(56 + 4), 0);

    s_preview = lpui_label(s_editor, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(s_preview, ROW_W);
    lv_label_set_long_mode(s_preview, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s_preview, 20, 320);

    lv_obj_t *cancel = lpui_button(s_editor, UI_BTN_SECONDARY, (ROW_W - 12) / 2, 56, on_editor_cancel, NULL);
    lv_obj_set_pos(cancel, 20, BUTTON_Y);
    lpui_button_text_id(cancel, &lp_font_bold_16, LP_TEXT_CANCEL);
    lv_obj_t *add = lpui_button(s_editor, UI_BTN_PRIMARY, (ROW_W - 12) / 2, 56, on_editor_add, NULL);
    lv_obj_set_pos(add, 20 + (ROW_W - 12) / 2 + 12, BUTTON_Y);
    lpui_button_text_id(add, &lp_font_bold_16, LP_TEXT_ADD);

    /* The header button stays above both modes. */
    lv_obj_move_foreground(s_done);
}

static void open_reminders(void)
{
    s_editing = false;
    show_sheet(SHEET_REMINDERS, LP_TEXT_SHEET_REMINDERS);
    refresh_reminders();
}

void lpui_player_sheets_create(void)
{
    build_player_sheet();
    build_keypad_sheet();
    build_swap_sheet();
    build_reminders_sheet();
}
