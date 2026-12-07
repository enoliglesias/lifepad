#include "ui_internal.h"

#include <string.h>

#include "lifepad/update.h"

#define CONTENT_W 400
/* The segmented controls on the right of the Language, Crown and Sound rows, as in the mockups. */
#define LANGUAGE_SEGMENTS_W 220
#define OPTION_SEGMENTS_W 252
#define SLOT_W 195
#define SLOT_H 56
#define KEYBOARD_Y 214

typedef enum {
    TOGGLE_POISON,
    TOGGLE_COMMANDER_DAMAGE,
    TOGGLE_DAMAGE_LOWERS_LIFE,
    TOGGLE_TURN_COUNTER,
    TOGGLE_TURN_TIMER,
    TOGGLE_MONARCH,
    TOGGLE_COMMANDER_TAX,
    TOGGLE_DIM,
    TOGGLE_AWAKE,
    TOGGLE_COUNT
} toggle_t;

static lv_obj_t *s_screens[UI_SETTINGS_COUNT];

/* Players */
static lv_obj_t *s_tabs[LP_MAX_PLAYERS];
static lv_obj_t *s_tab_labels[LP_MAX_PLAYERS];
static lv_obj_t *s_name_value;
static lv_obj_t *s_swatches[LP_COLOR_COUNT];
static lv_obj_t *s_swatch_checks[LP_COLOR_COUNT];
static uint8_t s_seat;

/* Saved names */
static lv_obj_t *s_default_name;
static lv_obj_t *s_default_label;
static lv_obj_t *s_slots[LP_NAME_SLOTS];
static lv_obj_t *s_slot_labels[LP_NAME_SLOTS];
static lv_obj_t *s_edit_label;
static bool s_editing;

/* About */
static lv_obj_t *s_version;

/* Name keyboard */
static lv_obj_t *s_keyboard_title;
static lv_obj_t *s_field_text;
static lv_obj_t *s_letters_left;
static char s_text[LP_NAME_SIZE];
static uint8_t s_edit_slot;

/* Table and Display */
static lv_obj_t *s_hold_options[LP_HOLD_STEP_OPTION_COUNT];
static lv_obj_t *s_crown_options[LP_CROWN_COUNT];
static lv_obj_t *s_sound_options[LP_SOUND_LEVEL_COUNT];
static lv_obj_t *s_brightness;
static lv_obj_t *s_sleep_options[LP_SLEEP_OPTION_COUNT];
static lv_obj_t *s_language_options[LP_LANGUAGE_COUNT];
static lv_obj_t *s_switches[TOGGLE_COUNT];

/* LVGL keeps user_data pointers, so every context is static. */
static uint8_t s_tab_ctx[LP_MAX_PLAYERS] = {0, 1, 2, 3};
static lp_color_t s_swatch_ctx[LP_COLOR_COUNT];
static uint8_t s_slot_ctx[LP_NAME_SLOTS];
static uint8_t s_hold_ctx[LP_HOLD_STEP_OPTION_COUNT];
static lp_crown_t s_crown_ctx[LP_CROWN_COUNT];
static lp_sound_level_t s_sound_ctx[LP_SOUND_LEVEL_COUNT];
static uint8_t s_sleep_ctx[LP_SLEEP_OPTION_COUNT];
static lp_language_t s_language_ctx[LP_LANGUAGE_COUNT];
static toggle_t s_toggle_ctx[TOGGLE_COUNT];

static bool toggle_value(toggle_t toggle)
{
    const lp_settings_t *s = lpui_state.settings;
    switch (toggle) {
    case TOGGLE_POISON:
        return lp_settings_rule(s, LP_RULE_POISON);
    case TOGGLE_COMMANDER_DAMAGE:
        return lp_settings_rule(s, LP_RULE_COMMANDER_DAMAGE);
    case TOGGLE_DAMAGE_LOWERS_LIFE:
        return lp_settings_rule(s, LP_RULE_DAMAGE_LOWERS_LIFE);
    case TOGGLE_TURN_COUNTER:
        return lp_settings_rule(s, LP_RULE_TURN_COUNTER);
    case TOGGLE_TURN_TIMER:
        return lp_settings_rule(s, LP_RULE_TURN_TIMER);
    case TOGGLE_MONARCH:
        return lp_settings_rule(s, LP_RULE_MONARCH);
    case TOGGLE_COMMANDER_TAX:
        return lp_settings_rule(s, LP_RULE_COMMANDER_TAX);
    case TOGGLE_DIM:
        return s->dim_when_idle;
    case TOGGLE_AWAKE:
        return s->stay_awake_in_game;
    default:
        return false;
    }
}

static void set_toggle(toggle_t toggle, bool on)
{
    lp_settings_t *s = lpui_state.settings;
    switch (toggle) {
    case TOGGLE_POISON:
        lp_settings_set_rule(s, LP_RULE_POISON, on);
        break;
    case TOGGLE_COMMANDER_DAMAGE:
        lp_settings_set_rule(s, LP_RULE_COMMANDER_DAMAGE, on);
        break;
    case TOGGLE_DAMAGE_LOWERS_LIFE:
        lp_settings_set_rule(s, LP_RULE_DAMAGE_LOWERS_LIFE, on);
        break;
    case TOGGLE_TURN_COUNTER:
        lp_settings_set_rule(s, LP_RULE_TURN_COUNTER, on);
        break;
    case TOGGLE_TURN_TIMER:
        lp_settings_set_rule(s, LP_RULE_TURN_TIMER, on);
        break;
    case TOGGLE_MONARCH:
        lp_settings_set_rule(s, LP_RULE_MONARCH, on);
        break;
    case TOGGLE_COMMANDER_TAX:
        lp_settings_set_rule(s, LP_RULE_COMMANDER_TAX, on);
        break;
    case TOGGLE_DIM:
        s->dim_when_idle = on;
        break;
    case TOGGLE_AWAKE:
        s->stay_awake_in_game = on;
        break;
    default:
        break;
    }
}

static void on_back(lv_event_t *e)
{
    (void)e;
    lpui_show_menu();
}

static void on_toggle(lv_event_t *e)
{
    const toggle_t toggle = *(const toggle_t *)lv_event_get_user_data(e);
    set_toggle(toggle, !toggle_value(toggle));
    lv_obj_set_state(s_switches[toggle], LV_STATE_CHECKED, toggle_value(toggle));
}

/* The whole row is the touch target; the switch only shows the state. */
/* `sub` is UI_NO_TEXT for a row with no second line. */
static void add_switch_row(lv_obj_t *screen, int32_t y, toggle_t toggle, lp_text_t title, lp_text_t sub)
{
    lv_obj_t *row = lpui_button(screen, UI_BTN_ROW, CONTENT_W, 58, on_toggle, &s_toggle_ctx[toggle]);
    lv_obj_set_pos(row, 40, y);
    lv_obj_t *name = lpui_label_text(row, &lp_font_bold_16, UI_TEXT, title);
    if (sub != UI_NO_TEXT) {
        lv_obj_set_pos(name, 16, 9);
        lv_obj_t *detail = lpui_label_text(row, &lp_font_caption_12, UI_TEXT_2, sub);
        lv_obj_set_pos(detail, 16, 32);
    } else {
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);
    }
    s_switches[toggle] = lpui_switch(row, false);
    lv_obj_align(s_switches[toggle], LV_ALIGN_RIGHT_MID, -16, 0);
}

static lv_obj_t *add_caption(lv_obj_t *screen, lp_text_t text, int32_t y)
{
    lv_obj_t *label = lpui_label_text(screen, &lp_font_bold_14, UI_TEXT_2, text);
    lv_obj_set_pos(label, 40, y);
    return label;
}

/* A row of equal options on a surface-2 track, like the mockups' segmented controls. */
static lv_obj_t *add_segments(lv_obj_t *screen, int32_t y)
{
    lv_obj_t *segments = lpui_box(screen, CONTENT_W, 56);
    lv_obj_set_pos(segments, 40, y);
    lpui_fill(segments, UI_SURFACE_2, LV_OPA_COVER, 14);
    lv_obj_set_style_pad_all(segments, 4, 0);
    lv_obj_set_style_pad_column(segments, 4, 0);
    lv_obj_set_flex_flow(segments, LV_FLEX_FLOW_ROW);
    return segments;
}

/* A 58 px row named `title`, with a `width` wide segmented track on its right for the caller's options. */
static lv_obj_t *add_segments_row(lv_obj_t *screen, int32_t y, lp_text_t title, int32_t width)
{
    lv_obj_t *row = lpui_box(screen, CONTENT_W, 58);
    lv_obj_set_pos(row, 40, y);
    lpui_fill(row, UI_SURFACE, LV_OPA_COVER, 14);
    lv_obj_t *name = lpui_label_text(row, &lp_font_bold_16, UI_TEXT, title);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_t *segments = lpui_box(row, width, 56);
    lv_obj_align(segments, LV_ALIGN_RIGHT_MID, -1, 0);
    lpui_fill(segments, UI_SURFACE_2, LV_OPA_COVER, 14);
    lv_obj_set_style_pad_all(segments, 4, 0);
    lv_obj_set_style_pad_column(segments, 4, 0);
    lv_obj_set_flex_flow(segments, LV_FLEX_FLOW_ROW);
    return segments;
}

static void style_selectable(lv_obj_t *obj)
{
    lv_obj_set_style_outline_color(obj, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_outline_pad(obj, 3, 0);
    lv_obj_set_style_outline_width(obj, 0, 0);
}

/* ---------- Players ---------- */

static void refresh_players(void)
{
    const lp_settings_t *s = lpui_state.settings;
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        lv_obj_set_style_bg_color(s_tabs[seat], lpui_seat_color(seat), 0);
        lv_obj_set_style_outline_width(s_tabs[seat], seat == s_seat ? 2 : 0, 0);
        const char *name = lp_settings_seat_name(s, seat);
        if (name[0] != '\0') {
            lv_label_set_text(s_tab_labels[seat], name);
        } else {
            lv_label_set_text_fmt(s_tab_labels[seat], lpui_text(LP_TEXT_SEAT_TAB), (unsigned)seat + 1);
        }
    }
    /* The current setting, never a finished game's kept name, so it always matches the tab above. */
    const char *current = lp_settings_seat_name(s, s_seat);
    if (current[0] != '\0') {
        lv_label_set_text(s_name_value, current);
    } else {
        lv_label_set_text_fmt(s_name_value, lpui_text(LP_TEXT_PLAYER_N), (unsigned)s_seat + 1);
    }
    for (int c = 0; c < LP_COLOR_COUNT; c++) {
        bool taken = false;
        for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
            taken |= seat != s_seat && s->seat_color[seat] == (lp_color_t)c;
        }
        const bool selected = s->seat_color[s_seat] == (lp_color_t)c;
        lv_obj_set_style_outline_width(s_swatches[c], selected ? 2 : 0, 0);
        lv_obj_set_style_bg_opa(s_swatches[c], taken ? 115 : LV_OPA_COVER, 0);
        lpui_set_flag(s_swatch_checks[c], LV_OBJ_FLAG_HIDDEN, !selected);
    }
}

static void on_tab(lv_event_t *e)
{
    s_seat = *(const uint8_t *)lv_event_get_user_data(e);
    refresh_players();
}

static void on_swatch(lv_event_t *e)
{
    lp_settings_set_seat_color(lpui_state.settings, s_seat, *(const lp_color_t *)lv_event_get_user_data(e));
    refresh_players();
}

static void on_name_row(lv_event_t *e)
{
    (void)e;
    s_editing = false;
    lpui_show_settings(UI_SETTINGS_NAMES);
}

static void build_players(lv_obj_t *screen)
{
    lpui_sub_header(screen, LP_TEXT_PLAYERS, on_back);
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        lv_obj_t *tab = lpui_button(screen, UI_BTN_SECONDARY, 94, 56, on_tab, &s_tab_ctx[seat]);
        lv_obj_set_pos(tab, 40 + seat * 102, 100);
        style_selectable(tab);
        s_tab_labels[seat] = lpui_button_text(tab, &lp_font_bold_14, "");
        lv_obj_set_width(s_tab_labels[seat], 86);
        lpui_label_dot(s_tab_labels[seat]);
        s_tabs[seat] = tab;
    }

    add_caption(screen, LP_TEXT_NAME, 170);
    lv_obj_t *name_row = lpui_button(screen, UI_BTN_ROW, CONTENT_W, 58, on_name_row, NULL);
    lv_obj_set_pos(name_row, 40, 192);
    s_name_value = lpui_label(name_row, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_align(s_name_value, LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_t *chevron = lpui_label(name_row, &lv_font_montserrat_16, UI_TEXT_2, LV_SYMBOL_RIGHT);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -16, 0);

    add_caption(screen, LP_TEXT_COLOR, 262);
    for (int c = 0; c < LP_COLOR_COUNT; c++) {
        s_swatch_ctx[c] = (lp_color_t)c;
        lv_obj_t *swatch = lpui_button(screen, UI_BTN_SECONDARY, 92, 58, on_swatch, &s_swatch_ctx[c]);
        lv_obj_set_pos(swatch, 40 + (c % 4) * 102, 286 + (c / 4) * 68);
        lv_obj_set_style_bg_color(swatch, lpui_palette_color((lp_color_t)c), 0);
        style_selectable(swatch);
        lpui_button_text_id(swatch, &lp_font_caption_12, lpui_palette_name((lp_color_t)c));
        s_swatch_checks[c] = lpui_label(swatch, &lv_font_montserrat_16, UI_TEXT, LV_SYMBOL_OK);
        lv_obj_align(s_swatch_checks[c], LV_ALIGN_TOP_RIGHT, -8, 4);
        s_swatches[c] = swatch;
    }
}

/* ---------- Saved names ---------- */

static void refresh_names(void)
{
    const lp_settings_t *s = lpui_state.settings;
    lv_label_set_text_fmt(s_default_label, lpui_text(LP_TEXT_PLAYER_N), (unsigned)s_seat + 1);
    lv_obj_set_state(s_default_name, LV_STATE_CHECKED, s->seat_name[s_seat] == LP_NO_NAME);
    lpui_set_flag(s_default_name, LV_OBJ_FLAG_CLICKABLE, !s_editing);
    lv_obj_set_state(s_default_name, LV_STATE_DISABLED, s_editing);
    for (uint8_t slot = 0; slot < LP_NAME_SLOTS; slot++) {
        const char *name = lp_settings_name(s, slot);
        const bool empty = name[0] == '\0';
        if (empty) {
            lpui_set_text(s_slot_labels[slot], LP_TEXT_ADD_NAME_SLOT);
        } else if (s_editing) {
            lv_label_set_text_fmt(s_slot_labels[slot], "%s " LV_SYMBOL_EDIT, name);
        } else {
            lv_label_set_text(s_slot_labels[slot], name);
        }
        lv_obj_set_style_text_color(s_slot_labels[slot], lv_color_hex(empty ? UI_TEXT_2 : UI_TEXT), 0);
        lv_obj_set_state(s_slots[slot], LV_STATE_CHECKED, !s_editing && s->seat_name[s_seat] == slot);
    }
    lpui_set_text(s_edit_label, s_editing ? LP_TEXT_DONE : LP_TEXT_EDIT);
}

static void on_names_back(lv_event_t *e)
{
    (void)e;
    lpui_show_settings(UI_SETTINGS_PLAYERS);
}

static void on_edit(lv_event_t *e)
{
    (void)e;
    s_editing = !s_editing;
    refresh_names();
}

static void on_default_name(lv_event_t *e)
{
    (void)e;
    lp_settings_set_seat_name(lpui_state.settings, s_seat, LP_NO_NAME);
    lpui_show_settings(UI_SETTINGS_PLAYERS);
}

static void on_slot(lv_event_t *e)
{
    const uint8_t slot = *(const uint8_t *)lv_event_get_user_data(e);
    const bool empty = lp_settings_name(lpui_state.settings, slot)[0] == '\0';
    if (s_editing || empty) {
        s_edit_slot = slot;
        lpui_show_settings(UI_SETTINGS_KEYBOARD);
        return;
    }
    lp_settings_set_seat_name(lpui_state.settings, s_seat, slot);
    lpui_show_settings(UI_SETTINGS_PLAYERS);
}

static void build_names(lv_obj_t *screen)
{
    lpui_sub_header(screen, LP_TEXT_NAME, on_names_back);
    lv_obj_t *edit = lpui_button(screen, UI_BTN_ROW, 88, 56, on_edit, NULL);
    lv_obj_set_pos(edit, 352, 24);
    s_edit_label = lpui_button_text_id(edit, &lp_font_bold_14, LP_TEXT_EDIT);

    s_default_name = lpui_button(screen, UI_BTN_CARD, CONTENT_W, SLOT_H, on_default_name, NULL);
    lv_obj_set_pos(s_default_name, 40, 100);
    s_default_label = lpui_label(s_default_name, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_align(s_default_label, LV_ALIGN_LEFT_MID, 14, 0);

    add_caption(screen, LP_TEXT_SAVED_NAMES, 170);
    for (uint8_t slot = 0; slot < LP_NAME_SLOTS; slot++) {
        s_slot_ctx[slot] = slot;
        lv_obj_t *button = lpui_button(screen, UI_BTN_CARD, SLOT_W, SLOT_H, on_slot, &s_slot_ctx[slot]);
        lv_obj_set_pos(button, 40 + (slot % 2) * (SLOT_W + 10), 194 + (slot / 2) * (SLOT_H + 10));
        s_slot_labels[slot] = lpui_label(button, &lp_font_bold_16, UI_TEXT, "");
        lv_obj_align(s_slot_labels[slot], LV_ALIGN_LEFT_MID, 14, 0);
        s_slots[slot] = button;
    }
}

/* ---------- Name keyboard ---------- */

/* Button ids (rows of 10, 10, 9 and 3 keys): the keys that do something other than type their text. */
#define KEY_BACKSPACE 28
#define KEY_CLEAR 29
#define KEY_SPACE 30
#define KEY_SAVE 31

/* The bottom row's texts change with the language (retext_keyboard), so the map is writable; LVGL keeps a
 * pointer to it. */
static const char *s_keys[] = {
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "\xC3\x91", "\n",
    "-", "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    "", "", "", "",
};
/* The map's index of each bottom-row key (the "\n" entries count in the map, not in button ids). */
#define MAP_CLEAR 32
#define MAP_SPACE 33
#define MAP_SAVE 34
_Static_assert(sizeof s_keys / sizeof s_keys[0] == MAP_SAVE + 2, "the bottom row ends the map, then its terminator");

static lv_obj_t *s_keys_matrix;

/* Clear and Save act on release and never repeat; letters, space and backspace repeat while held. */
#define KEY_ONCE (LV_BUTTONMATRIX_CTRL_CLICK_TRIG | LV_BUTTONMATRIX_CTRL_NO_REPEAT)

/* Relative widths: the backspace is two keys wide, the bottom row is Clear 2, space 4, Save 2. */
static const lv_buttonmatrix_ctrl_t k_key_ctrl[] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 2,
    2 | KEY_ONCE, 4, 2 | KEY_ONCE | LV_BUTTONMATRIX_CTRL_CHECKED,
};

/* The text is limited to the name set, where only Ñ takes two bytes (0xC3 0x91). */
static int text_chars(void)
{
    int chars = 0;
    for (const char *c = s_text; *c != '\0'; c++) {
        chars += (unsigned char)*c != 0x91;
    }
    return chars;
}

static void refresh_keyboard(void)
{
    lv_label_set_text(s_field_text, s_text);
    const int left = LP_NAME_MAX_CHARS - text_chars();
    lv_label_set_text_fmt(s_letters_left, lpui_text(left == 1 ? LP_TEXT_LETTERS_LEFT_ONE : LP_TEXT_LETTERS_LEFT_MANY),
                          left);
}

static void on_keyboard_back(lv_event_t *e)
{
    (void)e;
    lpui_show_settings(UI_SETTINGS_NAMES);
}

static void save_name(void)
{
    lp_settings_t *s = lpui_state.settings;
    const bool was_empty = lp_settings_name(s, s_edit_slot)[0] == '\0';
    if (!lp_settings_set_name(s, s_edit_slot, s_text)) {
        return;
    }
    /* A brand-new name is meant for the seat being edited. */
    if (was_empty && !s_editing && lp_settings_name(s, s_edit_slot)[0] != '\0') {
        lp_settings_set_seat_name(s, s_seat, s_edit_slot);
    }
    lpui_show_settings(UI_SETTINGS_NAMES);
}

static void on_key(lv_event_t *e)
{
    lv_obj_t *matrix = lv_event_get_target(e);
    const uint32_t id = lv_buttonmatrix_get_selected_button(matrix);
    const char *key = lv_buttonmatrix_get_button_text(matrix, id);
    if (key == NULL) {
        return;
    }
    size_t len = strlen(s_text);
    if (id == KEY_SAVE) {
        save_name();
        return;
    }
    if (id == KEY_CLEAR) {
        s_text[0] = '\0';
    } else if (id == KEY_BACKSPACE) {
        if (len > 0) {
            len -= (len >= 2 && (unsigned char)s_text[len - 1] == 0x91) ? 2 : 1;
            s_text[len] = '\0';
        }
    } else {
        const char *add = id == KEY_SPACE ? " " : key;
        const size_t add_len = strlen(add);
        if (text_chars() < LP_NAME_MAX_CHARS && len + add_len < sizeof s_text) {
            memcpy(s_text + len, add, add_len + 1);
        }
    }
    refresh_keyboard();
}

static void retext_keyboard(void)
{
    s_keys[MAP_CLEAR] = lpui_text(LP_TEXT_KEY_CLEAR);
    s_keys[MAP_SPACE] = lpui_text(LP_TEXT_KEY_SPACE);
    s_keys[MAP_SAVE] = lpui_text(LP_TEXT_KEY_SAVE);
    lv_buttonmatrix_set_map(s_keys_matrix, s_keys);
    /* Setting a map may reset the keys' controls (when its button count changes), so they follow it. */
    lv_buttonmatrix_set_ctrl_map(s_keys_matrix, k_key_ctrl);
}

static void build_keyboard(lv_obj_t *screen)
{
    s_keyboard_title = lpui_sub_header(screen, LP_TEXT_ADD_NAME, on_keyboard_back);

    lv_obj_t *field = lpui_box(screen, CONTENT_W, 56);
    lv_obj_set_pos(field, 40, 100);
    lpui_fill(field, UI_SURFACE, LV_OPA_COVER, 14);
    lv_obj_set_style_border_width(field, 2, 0);
    lv_obj_set_style_border_color(field, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_pad_hor(field, 16, 0);
    lv_obj_set_flex_flow(field, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(field, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(field, 2, 0);
    s_field_text = lpui_label(field, &lp_font_value_28, UI_TEXT, "");
    lv_obj_t *cursor = lpui_box(field, 2, 26);
    lpui_fill(cursor, UI_ACCENT, LV_OPA_COVER, 1);

    s_letters_left = lpui_label(screen, &lp_font_caption_12, UI_TEXT_2, "");
    lv_obj_set_pos(s_letters_left, 40, 166);

    lv_obj_t *keys = lv_buttonmatrix_create(screen);
    lv_obj_remove_style_all(keys);
    lv_obj_set_size(keys, LP_SCREEN_W, LP_SCREEN_H - KEYBOARD_Y);
    lv_obj_set_pos(keys, 0, KEYBOARD_Y);
    s_keys_matrix = keys;
    retext_keyboard();
    lpui_fill(keys, UI_SURFACE, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(keys, 8, 0);
    lv_obj_set_style_pad_hor(keys, 4, 0);
    lv_obj_set_style_pad_row(keys, 6, 0);
    lv_obj_set_style_pad_column(keys, 4, 0);
    lv_obj_set_style_bg_color(keys, lv_color_hex(UI_SURFACE_2), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(keys, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(keys, 10, LV_PART_ITEMS);
    lv_obj_set_style_text_font(keys, &lp_font_bold_18, LV_PART_ITEMS);
    lv_obj_set_style_text_color(keys, lv_color_hex(UI_TEXT), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keys, lv_color_hex(UI_LINE),
                              (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(keys, lv_color_hex(UI_ACCENT),
                              (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);
    lv_obj_set_style_text_color(keys, lv_color_hex(UI_ON_ACCENT),
                                (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);
    lv_obj_add_event_cb(keys, on_key, LV_EVENT_VALUE_CHANGED, NULL);
}

static void open_keyboard(void)
{
    const char *name = lp_settings_name(lpui_state.settings, s_edit_slot);
    lpui_set_text(s_keyboard_title, name[0] == '\0' ? LP_TEXT_ADD_NAME : LP_TEXT_EDIT_NAME);
    lv_snprintf(s_text, sizeof s_text, "%s", name);
    refresh_keyboard();
}

/* ---------- Table ---------- */

static void on_hold_step(lv_event_t *e)
{
    const uint8_t index = *(const uint8_t *)lv_event_get_user_data(e);
    lp_settings_set_hold_step(lpui_state.settings, lp_settings_hold_step_option(index));
    for (uint8_t i = 0; i < LP_HOLD_STEP_OPTION_COUNT; i++) {
        lv_obj_set_state(s_hold_options[i], LV_STATE_CHECKED, i == index);
    }
}

static void on_crown(lv_event_t *e)
{
    const lp_crown_t crown = *(const lp_crown_t *)lv_event_get_user_data(e);
    lp_settings_set_crown(lpui_state.settings, crown);
    for (int i = 0; i < LP_CROWN_COUNT; i++) {
        lv_obj_set_state(s_crown_options[i], LV_STATE_CHECKED, i == (int)crown);
    }
}

static void on_sound(lv_event_t *e)
{
    const lp_sound_level_t level = *(const lp_sound_level_t *)lv_event_get_user_data(e);
    lp_settings_set_sound(lpui_state.settings, level);
    for (int i = 0; i < LP_SOUND_LEVEL_COUNT; i++) {
        lv_obj_set_state(s_sound_options[i], LV_STATE_CHECKED, i == (int)level);
    }
    /* So the table knows what it will hear. */
    lpui_play_sound(LP_SOUND_ALERT);
}

static void build_table(lv_obj_t *screen)
{
    lpui_sub_header(screen, LP_TEXT_TABLE, on_back);
    add_caption(screen, LP_TEXT_HOLD_STEP_CAPTION, 100);
    lv_obj_t *segments = add_segments(screen, 124);
    for (uint8_t i = 0; i < LP_HOLD_STEP_OPTION_COUNT; i++) {
        s_hold_ctx[i] = i;
        lv_obj_t *option = lpui_button(segments, UI_BTN_SEGMENT, 0, 48, on_hold_step, &s_hold_ctx[i]);
        lv_obj_set_flex_grow(option, 1);
        lv_label_set_text_fmt(lpui_button_text(option, &lp_font_bold_14, ""), "%u",
                              (unsigned)lp_settings_hold_step_option(i));
        s_hold_options[i] = option;
    }
    add_switch_row(screen, 196, TOGGLE_TURN_COUNTER, LP_TEXT_TURN_COUNTER, LP_TEXT_TURN_COUNTER_SUB);
    add_switch_row(screen, 262, TOGGLE_TURN_TIMER, LP_TEXT_TURN_TIMER, LP_TEXT_TURN_TIMER_SUB);
    static const lp_text_t k_crown_names[LP_CROWN_COUNT] = {LP_TEXT_CROWN_CHIP, LP_TEXT_CROWN_NAME, LP_TEXT_CROWN_CORNER};
    segments = add_segments_row(screen, 328, LP_TEXT_CROWN, OPTION_SEGMENTS_W);
    for (int i = 0; i < LP_CROWN_COUNT; i++) {
        s_crown_ctx[i] = (lp_crown_t)i;
        lv_obj_t *option = lpui_button(segments, UI_BTN_SEGMENT, 0, 48, on_crown, &s_crown_ctx[i]);
        lv_obj_set_flex_grow(option, 1);
        lpui_button_text_id(option, &lp_font_bold_14, k_crown_names[i]);
        s_crown_options[i] = option;
    }
    static const lp_text_t k_sound_names[LP_SOUND_LEVEL_COUNT] = {LP_TEXT_SOUND_OFF, LP_TEXT_SOUND_ALERTS,
                                                                    LP_TEXT_SOUND_ALL};
    segments = add_segments_row(screen, 394, LP_TEXT_SOUND, OPTION_SEGMENTS_W);
    for (int i = 0; i < LP_SOUND_LEVEL_COUNT; i++) {
        s_sound_ctx[i] = (lp_sound_level_t)i;
        lv_obj_t *option = lpui_button(segments, UI_BTN_SEGMENT, 0, 48, on_sound, &s_sound_ctx[i]);
        lv_obj_set_flex_grow(option, 1);
        lpui_button_text_id(option, &lp_font_bold_14, k_sound_names[i]);
        s_sound_options[i] = option;
    }
}

/* ---------- Display ---------- */

static void on_brightness(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    if (lp_settings_set_brightness(lpui_state.settings, (uint8_t)lv_slider_get_value(slider))) {
        lpui_apply_brightness();
    }
}

static void on_sleep(lv_event_t *e)
{
    const uint8_t index = *(const uint8_t *)lv_event_get_user_data(e);
    lp_settings_set_sleep_minutes(lpui_state.settings, lp_settings_sleep_option(index));
    for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
        lv_obj_set_state(s_sleep_options[i], LV_STATE_CHECKED, i == index);
    }
}

static void on_language(lv_event_t *e)
{
    lpui_set_language(*(const lp_language_t *)lv_event_get_user_data(e));
    for (int i = 0; i < LP_LANGUAGE_COUNT; i++) {
        lv_obj_set_state(s_language_options[i], LV_STATE_CHECKED, lpui_state.settings->language == (lp_language_t)i);
    }
}

/* "Language" with English | Español on its right, each language named in itself. */
static void add_language_row(lv_obj_t *screen, int32_t y)
{
    static const lp_text_t k_names[LP_LANGUAGE_COUNT] = {LP_TEXT_LANGUAGE_ENGLISH, LP_TEXT_LANGUAGE_SPANISH};
    lv_obj_t *segments = add_segments_row(screen, y, LP_TEXT_LANGUAGE, LANGUAGE_SEGMENTS_W);
    for (int i = 0; i < LP_LANGUAGE_COUNT; i++) {
        s_language_ctx[i] = (lp_language_t)i;
        lv_obj_t *option = lpui_button(segments, UI_BTN_SEGMENT, 0, 48, on_language, &s_language_ctx[i]);
        lv_obj_set_flex_grow(option, 1);
        lpui_button_text_id(option, &lp_font_bold_14, k_names[i]);
        s_language_options[i] = option;
    }
}

static void build_display(lv_obj_t *screen)
{
    lpui_sub_header(screen, LP_TEXT_DISPLAY, on_back);
    add_caption(screen, LP_TEXT_BRIGHTNESS, 92);
    s_brightness = lv_slider_create(screen);
    lv_obj_set_size(s_brightness, CONTENT_W - 32, 8);
    lv_obj_set_pos(s_brightness, 56, 136);
    lv_slider_set_range(s_brightness, LP_BRIGHTNESS_MIN, LP_BRIGHTNESS_MAX);
    lv_obj_set_ext_click_area(s_brightness, 24);
    lv_obj_set_style_bg_color(s_brightness, lv_color_hex(UI_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_brightness, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_brightness, lv_color_hex(UI_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_brightness, lv_color_hex(UI_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_brightness, 12, LV_PART_KNOB);
    lv_obj_add_event_cb(s_brightness, on_brightness, LV_EVENT_VALUE_CHANGED, NULL);

    add_caption(screen, LP_TEXT_SLEEP_AFTER, 170);
    lv_obj_t *segments = add_segments(screen, 194);
    for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
        s_sleep_ctx[i] = i;
        lv_obj_t *option = lpui_button(segments, UI_BTN_SEGMENT, 0, 48, on_sleep, &s_sleep_ctx[i]);
        lv_obj_set_flex_grow(option, 1);
        const uint8_t minutes = lp_settings_sleep_option(i);
        if (minutes > 0) {
            lv_label_set_text_fmt(lpui_button_text(option, &lp_font_bold_14, ""), "%u min", (unsigned)minutes);
        } else {
            lpui_button_text_id(option, &lp_font_bold_14, LP_TEXT_NEVER);
        }
        s_sleep_options[i] = option;
    }

    add_switch_row(screen, 266, TOGGLE_DIM, LP_TEXT_DIM_WHEN_IDLE, LP_TEXT_DIM_WHEN_IDLE_SUB);
    add_switch_row(screen, 332, TOGGLE_AWAKE, LP_TEXT_STAY_AWAKE, UI_NO_TEXT);
    add_language_row(screen, 398);
}

/* ---------- Game rules ---------- */

static void build_rules(lv_obj_t *screen)
{
    lpui_sub_header(screen, LP_TEXT_GAME_RULES, on_back);
    add_switch_row(screen, 100, TOGGLE_POISON, LP_TEXT_POISON_COUNTERS, LP_TEXT_OFF_BY_DEFAULT);
    add_switch_row(screen, 166, TOGGLE_COMMANDER_DAMAGE, LP_TEXT_COMMANDER_DAMAGE, LP_TEXT_COMMANDER_GAMES_ONLY);
    add_switch_row(screen, 232, TOGGLE_DAMAGE_LOWERS_LIFE, LP_TEXT_DAMAGE_LOWERS_LIFE, UI_NO_TEXT);
    add_switch_row(screen, 298, TOGGLE_MONARCH, LP_TEXT_MONARCH, LP_TEXT_MONARCH_SUB);
    add_switch_row(screen, 364, TOGGLE_COMMANDER_TAX, LP_TEXT_COMMANDER_TAX, LP_TEXT_COMMANDER_GAMES_ONLY);
}

/* ---------- About ---------- */

/* "Version X.Y.Z", with the build date in the language's month names when the host gives it. */
static void set_version_text(void)
{
    const lp_ui_platform_t *p = lpui_state.platform;
    char date[LP_UPDATE_DATE_SIZE];
    if (p != NULL && lp_update_build_date(p->build_date, lpui_text(LP_TEXT_MONTHS), date, sizeof date)) {
        lv_label_set_text_fmt(s_version, lpui_text(LP_TEXT_VERSION_BUILT), UI_VERSION, date);
    } else {
        lv_label_set_text_fmt(s_version, lpui_text(LP_TEXT_VERSION), UI_VERSION);
    }
}

static void build_about(lv_obj_t *screen)
{
    lpui_sub_header(screen, LP_TEXT_ABOUT, on_back);
    /* Centered on the name, version and address beside it. */
    lv_obj_t *logo = lv_image_create(screen);
    lv_image_set_src(logo, &lp_logo_64);
    lv_obj_set_pos(logo, 40, 108);
    lv_obj_t *name = lpui_label(screen, &lp_font_value_28, UI_TEXT, "Lifepad");
    lv_obj_set_pos(name, 120, 100);
    s_version = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_version, 120, 138);
    lv_obj_t *site = lpui_label(screen, &lp_font_bold_14, UI_ACCENT, UI_WEBSITE);
    lv_obj_set_pos(site, 120, 158);

    static const lp_text_t k_lines[] = {LP_TEXT_ABOUT_TEXT, LP_TEXT_MADE_BY, LP_TEXT_BUILT_WITH, LP_TEXT_FAN_CONTENT};
    lv_obj_t *above = logo;
    for (size_t i = 0; i < sizeof k_lines / sizeof k_lines[0]; i++) {
        lv_obj_t *line = lpui_label_text(screen, &lp_font_bold_14, UI_TEXT, k_lines[i]);
        lv_obj_set_width(line, CONTENT_W);
        lv_label_set_long_mode(line, LV_LABEL_LONG_WRAP);
        /* The first line keeps its place under the version, now beside the logo. */
        lv_obj_align_to(line, above, LV_ALIGN_OUT_BOTTOM_LEFT, 0, i == 0 ? 24 : 16);
        above = line;
    }
}

/* ---------- Public ---------- */

void lpui_settings_refresh(lpui_settings_screen_t screen)
{
    const lp_settings_t *s = lpui_state.settings;
    switch (screen) {
    case UI_SETTINGS_PLAYERS:
        refresh_players();
        break;
    case UI_SETTINGS_NAMES:
        refresh_names();
        break;
    case UI_SETTINGS_KEYBOARD:
        open_keyboard();
        break;
    case UI_SETTINGS_CARD:
        lpui_card_refresh();
        break;
    case UI_SETTINGS_WIFI:
        lpui_wifi_refresh();
        break;
    case UI_SETTINGS_BATTERY:
        lpui_battery_refresh();
        break;
    case UI_SETTINGS_REMOTE:
        lpui_remote_refresh();
        break;
    case UI_SETTINGS_TABLE:
        for (uint8_t i = 0; i < LP_HOLD_STEP_OPTION_COUNT; i++) {
            lv_obj_set_state(s_hold_options[i], LV_STATE_CHECKED, lp_settings_hold_step_option(i) == s->hold_step);
        }
        for (int i = 0; i < LP_CROWN_COUNT; i++) {
            lv_obj_set_state(s_crown_options[i], LV_STATE_CHECKED, s->crown == (lp_crown_t)i);
        }
        for (int i = 0; i < LP_SOUND_LEVEL_COUNT; i++) {
            lv_obj_set_state(s_sound_options[i], LV_STATE_CHECKED, s->sound == i);
        }
        break;
    case UI_SETTINGS_DISPLAY:
        lv_slider_set_value(s_brightness, s->brightness, LV_ANIM_OFF);
        for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
            lv_obj_set_state(s_sleep_options[i], LV_STATE_CHECKED, lp_settings_sleep_option(i) == s->sleep_minutes);
        }
        for (int i = 0; i < LP_LANGUAGE_COUNT; i++) {
            lv_obj_set_state(s_language_options[i], LV_STATE_CHECKED, s->language == (lp_language_t)i);
        }
        break;
    default:
        break;
    }
    for (int t = 0; t < TOGGLE_COUNT; t++) {
        lv_obj_set_state(s_switches[t], LV_STATE_CHECKED, toggle_value((toggle_t)t));
    }
}

void lpui_settings_retext(void)
{
    set_version_text();
    retext_keyboard();
    refresh_players();
    refresh_names();
    refresh_keyboard();
    lpui_card_refresh();
    lpui_battery_refresh();
    lpui_remote_refresh();
}

lv_obj_t *lpui_settings_screen(lpui_settings_screen_t screen)
{
    return s_screens[(unsigned)screen < UI_SETTINGS_COUNT ? screen : UI_SETTINGS_ABOUT];
}

void lpui_settings_create(void)
{
    for (int t = 0; t < TOGGLE_COUNT; t++) {
        s_toggle_ctx[t] = (toggle_t)t;
    }
    for (int i = 0; i < UI_SETTINGS_COUNT; i++) {
        s_screens[i] = lpui_screen_create();
    }
    build_players(s_screens[UI_SETTINGS_PLAYERS]);
    build_table(s_screens[UI_SETTINGS_TABLE]);
    build_rules(s_screens[UI_SETTINGS_RULES]);
    build_display(s_screens[UI_SETTINGS_DISPLAY]);
    build_about(s_screens[UI_SETTINGS_ABOUT]);
    lpui_card_build(s_screens[UI_SETTINGS_CARD], on_back);
    lpui_wifi_build(s_screens[UI_SETTINGS_WIFI], on_back);
    lpui_battery_build(s_screens[UI_SETTINGS_BATTERY], on_back);
    lpui_remote_build(s_screens[UI_SETTINGS_REMOTE], on_back);
    build_names(s_screens[UI_SETTINGS_NAMES]);
    build_keyboard(s_screens[UI_SETTINGS_KEYBOARD]);
    set_version_text();
}
