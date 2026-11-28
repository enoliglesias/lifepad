#include "ui_internal.h"

#define SHEET 456
#define LIST_TOP 70
#define LIST_H 300
#define ROW_W (SHEET - 40)
#define ROW_H 54
#define BUTTON_Y (SHEET - 76)
#define TEXT_X 60
/* Room for the change on the right of a row. */
#define CHANGE_W 96
#define WHO_GAP 8

typedef enum {
    HIST_ROTATE,
    HIST_BACK,
    HIST_UNDO,
    GROUP_ROTATE,
    GROUP_BACK,
    GROUP_APPLY,
    GROUP_LESS,
    GROUP_MORE,
    HIST_ACT_COUNT
} hist_action_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *turn;
    lv_obj_t *dot;
    lv_obj_t *title;
    lv_obj_t *detail;
    lv_obj_t *change;
    lv_obj_t *unit;
} history_row_t;

static lv_obj_t *s_history_sheet;
static lv_obj_t *s_history_list;
static lv_obj_t *s_history_empty;
static lv_obj_t *s_undo;
static history_row_t s_rows[LP_HISTORY_SIZE];
static int32_t s_history_rotation;

static lv_obj_t *s_group_sheet;
static lv_obj_t *s_actions[LP_GROUP_COUNT];
static lv_obj_t *s_who_caption;
static lv_obj_t *s_whos[LP_MAX_PLAYERS];
static lv_obj_t *s_who_labels[LP_MAX_PLAYERS];
static lv_obj_t *s_amount_value;
static lv_obj_t *s_preview;
static lv_obj_t *s_apply;
static int32_t s_group_rotation;
static lp_group_t s_action = LP_GROUP_DRAIN;
static uint8_t s_actor;
static int s_amount = 1;

/* LVGL keeps user_data pointers, so every context is static. */
static hist_action_t s_action_ctx[HIST_ACT_COUNT];
static lp_group_t s_group_ctx[LP_GROUP_COUNT];
static uint8_t s_who_ctx[LP_MAX_PLAYERS];

static lv_obj_t *add_dot(lv_obj_t *parent, int32_t size)
{
    lv_obj_t *dot = lpui_box(parent, size, size);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dot, 1, 0);
    lv_obj_set_style_border_color(dot, lv_color_hex(0xffffff), 0);
    return dot;
}

static void add_header(lv_obj_t *sheet, lp_text_t title, hist_action_t rotate, lv_event_cb_t cb)
{
    lv_obj_t *label = lpui_label_text(sheet, &lp_font_bold_18, UI_TEXT, title);
    lv_obj_set_pos(label, 20, 26);
    lv_obj_t *button = lpui_button(sheet, UI_BTN_TILE, 48, 48, cb, &s_action_ctx[rotate]);
    lv_obj_set_pos(button, SHEET - 20 - 48, 14);
    lpui_button_text(button, &lv_font_montserrat_18, LV_SYMBOL_REFRESH);
}

static lv_obj_t *add_button(lv_obj_t *sheet, lpui_btn_kind_t kind, int32_t x, lp_text_t text, hist_action_t action,
                            lv_event_cb_t cb)
{
    lv_obj_t *button = lpui_button(sheet, kind, 202, 56, cb, &s_action_ctx[action]);
    lv_obj_set_pos(button, x, BUTTON_Y);
    lpui_button_text_id(button, &lp_font_bold_16, text);
    return button;
}

/* ---------- History ---------- */

static const char *signed_text(int value, char *buf, size_t size)
{
    /* U+2212 MINUS SIGN, as on the delta pills. */
    lv_snprintf(buf, size, value < 0 ? "\xE2\x88\x92%d" : "+%d", value < 0 ? -value : value);
    return buf;
}

static void show_text(history_row_t *row, const char *title, const char *detail)
{
    lv_label_set_text(row->title, title);
    lv_label_set_text(row->detail, detail);
    lpui_set_flag(row->detail, LV_OBJ_FLAG_HIDDEN, detail[0] == '\0');
    /* Rows are reused: align both ways, since lv_obj_set_pos would keep an earlier alignment. */
    if (detail[0] == '\0') {
        lv_obj_align(row->title, LV_ALIGN_LEFT_MID, TEXT_X, 0);
    } else {
        lv_obj_align(row->title, LV_ALIGN_TOP_LEFT, TEXT_X, 8);
    }
}

static void show_change(history_row_t *row, int value, uint32_t color, const char *unit)
{
    char buf[12];
    lv_label_set_text(row->change, value == 0 ? "" : signed_text(value, buf, sizeof buf));
    lv_obj_set_style_text_color(row->change, lv_color_hex(color), 0);
    lv_label_set_text(row->unit, unit);
}

static void show_group(history_row_t *row, const lp_history_t *h, size_t head_index)
{
    const lp_change_t *head = lp_history_entry(h, head_index);
    char name[UI_SEAT_LABEL_SIZE];
    char title[48];
    char detail[64];
    char gain[12];
    int actor_gain = 0;
    unsigned players = 0;
    for (size_t i = head_index; i-- > 0;) {
        const lp_change_t *c = lp_history_entry(h, i);
        if ((c->flags & LP_CHANGE_IN_GROUP) == 0) {
            break;
        }
        if (head->source == LP_GROUP_DRAIN && c->player == head->player && c->life > 0) {
            actor_gain += c->life;
        } else {
            players++;
        }
    }
    const char *who = lpui_seat_label(head->player, name);
    const int amount = head->life;
    switch ((lp_group_t)head->source) {
    case LP_GROUP_DRAIN:
        lv_snprintf(title, sizeof title, lpui_text(LP_TEXT_HISTORY_DRAINS), who, amount);
        lv_snprintf(detail, sizeof detail, lpui_text(LP_TEXT_HISTORY_DRAIN_DETAIL), amount, who,
                    signed_text(actor_gain, gain, sizeof gain));
        break;
    case LP_GROUP_OPPONENTS_LOSE:
        lv_snprintf(title, sizeof title, lpui_text(LP_TEXT_HISTORY_EACH_OPPONENT), who, amount);
        lv_snprintf(detail, sizeof detail, lpui_text(players == 1 ? LP_TEXT_PLAYERS_N_ONE : LP_TEXT_PLAYERS_N_MANY), players);
        break;
    case LP_GROUP_ALL_LOSE:
    case LP_GROUP_ALL_GAIN:
    default:
        lv_snprintf(title, sizeof title, lpui_text(LP_TEXT_HISTORY_EVERYONE),
                    signed_text(head->source == LP_GROUP_ALL_GAIN ? amount : -amount, gain, sizeof gain));
        lv_snprintf(detail, sizeof detail, lpui_text(players == 1 ? LP_TEXT_PLAYERS_N_ONE : LP_TEXT_PLAYERS_N_MANY), players);
        break;
    }
    const bool everyone = head->source == LP_GROUP_ALL_LOSE || head->source == LP_GROUP_ALL_GAIN;
    lpui_set_flag(row->dot, LV_OBJ_FLAG_HIDDEN, everyone);
    lv_obj_set_width(row->title, ROW_W - TEXT_X - 12);
    show_text(row, title, detail);
    show_change(row, 0, UI_TEXT, "");
}

/* "ANA swaps life with LUIS", with "ANA +15 · LUIS −15" from the changes it made. */
static void show_swap(history_row_t *row, const lp_history_t *h, size_t head_index)
{
    const lp_change_t *head = lp_history_entry(h, head_index);
    char name[UI_SEAT_LABEL_SIZE];
    char other[UI_SEAT_LABEL_SIZE];
    char title[2 * UI_SEAT_LABEL_SIZE + 32];
    char detail[64] = "";
    size_t len = 0;
    for (size_t i = head_index; i-- > 0;) {
        const lp_change_t *c = lp_history_entry(h, i);
        if ((c->flags & LP_CHANGE_IN_GROUP) == 0) {
            break;
        }
        char change[12];
        len += (size_t)lv_snprintf(detail + len, sizeof detail - len, "%s%s %s", len > 0 ? " \xC2\xB7 " : "",
                                   lpui_seat_label(c->player, name), signed_text(c->life, change, sizeof change));
        len = len < sizeof detail ? len : sizeof detail - 1;
    }
    lv_snprintf(title, sizeof title, lpui_text(LP_TEXT_HISTORY_SWAPS), lpui_seat_label(head->player, name),
                lpui_seat_label(head->source, other));
    lpui_set_flag(row->dot, LV_OBJ_FLAG_HIDDEN, false);
    lv_obj_set_width(row->title, ROW_W - TEXT_X - 12);
    show_text(row, title, detail);
    show_change(row, 0, UI_TEXT, "");
}

static void show_change_row(history_row_t *row, const lp_change_t *c)
{
    char name[UI_SEAT_LABEL_SIZE];
    char source[UI_SEAT_LABEL_SIZE];
    char detail[48];
    lpui_set_flag(row->dot, LV_OBJ_FLAG_HIDDEN, false);
    lv_obj_set_width(row->title, ROW_W - TEXT_X - CHANGE_W);
    const char *who = lpui_seat_label(c->player, name);
    switch ((lp_change_kind_t)c->kind) {
    case LP_CHANGE_POISON:
        show_text(row, who, "");
        show_change(row, c->counter, UI_TEXT, lpui_text(LP_TEXT_UNIT_POISON));
        break;
    case LP_CHANGE_TAX:
        show_text(row, who, "");
        show_change(row, 2 * c->counter, UI_TEXT, lpui_text(LP_TEXT_UNIT_TAX));
        break;
    case LP_CHANGE_LEAVE:
        show_text(row, who, lpui_text(c->counter == LP_LEAVE_CONCEDED ? LP_TEXT_CONCEDED
                                      : c->counter == LP_LEAVE_LOST   ? LP_TEXT_LOST_ANOTHER_WAY
                                                                      : LP_TEXT_BACK_IN_THE_GAME));
        show_change(row, 0, UI_TEXT, "");
        break;
    case LP_CHANGE_TURN: {
        char time[UI_DURATION_SIZE];
        if (c->source == c->player) {
            lv_snprintf(detail, sizeof detail, "%s", lpui_text(LP_TEXT_EXTRA_TURN));
        } else {
            lv_snprintf(detail, sizeof detail, lpui_text(LP_TEXT_SEAT_TURN), lpui_seat_label(c->source, source));
        }
        char title[UI_SEAT_LABEL_SIZE + 24];
        lv_snprintf(title, sizeof title, lpui_text(LP_TEXT_ENDED_THEIR_TURN), who);
        show_text(row, title, detail);
        show_change(row, 0, UI_TEXT, lpui_text(LP_TEXT_UNIT_TURN));
        lv_label_set_text(row->change, lpui_format_duration(c->turn_ms, time));
        break;
    }
    case LP_CHANGE_EXTRA_TURN:
        show_text(row, who, lpui_text(LP_TEXT_EXTRA_TURN_AFTER));
        show_change(row, 1, UI_TEXT, lpui_text(LP_TEXT_UNIT_TURN));
        break;
    case LP_CHANGE_COMMANDER: {
        char life[12];
        lv_snprintf(detail, sizeof detail, lpui_text(LP_TEXT_FROM_COMMANDER), lpui_seat_label(c->source, source));
        show_text(row, who, detail);
        /* The detail already says it is damage; the unit says what it took from life, if anything. */
        if (c->life != 0) {
            const lp_text_t unit = c->life == 1 || c->life == -1 ? LP_TEXT_UNIT_LIFE_SIGNED_ONE : LP_TEXT_UNIT_LIFE_SIGNED_MANY;
            lv_snprintf(detail, sizeof detail, lpui_text(unit), signed_text(c->life, life, sizeof life));
        } else {
            lv_snprintf(detail, sizeof detail, "%s", lpui_text(LP_TEXT_UNIT_DAMAGE));
        }
        show_change(row, c->counter, UI_TEXT, detail);
        break;
    }
    case LP_CHANGE_LIFE:
    default:
        show_text(row, who, "");
        show_change(row, c->life, c->life > 0 ? UI_GAIN : UI_LOSS, lpui_text(LP_TEXT_UNIT_LIFE));
        break;
    }
}

static void refresh_history(void)
{
    const lp_history_t *h = lpui_state.history;
    size_t shown = 0;
    for (size_t i = 0; i < lp_history_count(h); i++) {
        const lp_change_t *c = lp_history_entry(h, i);
        /* A group or a swap shows as one row from its head (a change whose head was dropped is no longer in a
         * group). */
        if ((c->flags & LP_CHANGE_IN_GROUP) != 0) {
            continue;
        }
        history_row_t *row = &s_rows[shown++];
        char turn[8];
        lv_snprintf(turn, sizeof turn, "T%u", (unsigned)c->turn);
        lv_label_set_text(row->turn, turn);
        lv_obj_set_style_bg_color(row->dot, lpui_seat_color(c->player), 0);
        if (c->kind == LP_CHANGE_GROUP) {
            show_group(row, h, i);
        } else if (c->kind == LP_CHANGE_SWAP) {
            show_swap(row, h, i);
        } else {
            show_change_row(row, c);
        }
        lv_obj_set_style_outline_width(row->row, shown == 1 ? 2 : 0, 0);
        lv_obj_remove_flag(row->row, LV_OBJ_FLAG_HIDDEN);
    }
    for (size_t i = shown; i < LP_HISTORY_SIZE; i++) {
        lv_obj_add_flag(s_rows[i].row, LV_OBJ_FLAG_HIDDEN);
    }
    lpui_set_flag(s_history_empty, LV_OBJ_FLAG_HIDDEN, shown > 0);
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, shown == 0 || lpui_state.stats->ended);
    lv_obj_scroll_to_y(s_history_list, 0, LV_ANIM_OFF);
}

static void on_history_action(lv_event_t *e)
{
    switch (*(const hist_action_t *)lv_event_get_user_data(e)) {
    case HIST_ROTATE:
        s_history_rotation = (s_history_rotation + 900) % 3600;
        lv_obj_set_style_transform_rotation(s_history_sheet, s_history_rotation, 0);
        break;
    case HIST_UNDO: {
        const lp_change_t *newest = lp_history_entry(lpui_state.history, 0);
        const bool turn = newest != NULL && newest->kind == LP_CHANGE_TURN;
        if (lp_history_undo(lpui_state.history, lpui_state.game, lpui_state.stats)) {
            /* A burst still showing would add up with the next tap; it no longer matches the log. */
            lpui_table_reset_tallies();
            if (turn) {
                lpui_table_turn_taken_back();
            }
            refresh_history();
            lpui_after_change();
        }
        break;
    }
    case HIST_BACK:
    default:
        lpui_sheet_back_to_game();
        break;
    }
}

static void build_history_row(history_row_t *row)
{
    row->row = lpui_box(s_history_list, ROW_W, ROW_H);
    lpui_fill(row->row, UI_SURFACE_2, LV_OPA_COVER, 12);
    lv_obj_set_style_outline_color(row->row, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_outline_pad(row->row, -2, 0);
    row->turn = lpui_label(row->row, &lp_font_caption_12, UI_TEXT_2, "");
    lv_obj_align(row->turn, LV_ALIGN_LEFT_MID, 12, 0);
    row->dot = add_dot(row->row, 10);
    lv_obj_align(row->dot, LV_ALIGN_LEFT_MID, 42, 0);
    row->title = lpui_label(row->row, &lp_font_bold_14, UI_TEXT, "");
    lpui_label_dot(row->title);
    row->detail = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(row->detail, ROW_W - TEXT_X - CHANGE_W);
    lpui_label_dot(row->detail);
    lv_obj_set_pos(row->detail, TEXT_X, 29);
    row->change = lpui_label(row->row, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_align(row->change, LV_ALIGN_TOP_RIGHT, -12, 6);
    /* The generated font: the built-in 12 px one has no middle dot or minus sign. */
    row->unit = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_align(row->unit, LV_ALIGN_TOP_RIGHT, -12, 29);
}

static void build_history_sheet(void)
{
    s_history_sheet = lpui_sheet_add(SHEET);
    add_header(s_history_sheet, LP_TEXT_HISTORY, HIST_ROTATE, on_history_action);

    s_history_list = lpui_box(s_history_sheet, ROW_W, LIST_H);
    lv_obj_set_pos(s_history_list, 20, LIST_TOP);
    lv_obj_add_flag(s_history_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_history_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_history_list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(s_history_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_history_list, 6, 0);
    for (size_t i = 0; i < LP_HISTORY_SIZE; i++) {
        build_history_row(&s_rows[i]);
    }
    s_history_empty = lpui_label_text(s_history_sheet, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_NO_CHANGES_YET);
    lv_obj_align(s_history_empty, LV_ALIGN_TOP_MID, 0, LIST_TOP + LIST_H / 2 - 10);

    add_button(s_history_sheet, UI_BTN_SECONDARY, 20, LP_TEXT_BACK, HIST_BACK, on_history_action);
    s_undo = add_button(s_history_sheet, UI_BTN_PRIMARY, 234, LP_TEXT_UNDO, HIST_UNDO, on_history_action);
}

void lpui_sheet_open_history(int32_t rotation)
{
    s_history_rotation = rotation;
    lv_obj_set_style_transform_rotation(s_history_sheet, rotation, 0);
    refresh_history();
    lpui_sheet_show(s_history_sheet, false);
}

/* ---------- Drain and group life ---------- */

static bool is_everyone(lp_group_t action)
{
    return action == LP_GROUP_ALL_LOSE || action == LP_GROUP_ALL_GAIN;
}

static bool takes_part(uint8_t player)
{
    return !lp_game_is_out(lpui_state.game, player) && (is_everyone(s_action) || player != s_actor);
}

/* lp_history_group refuses a drain or "each opponent loses" by a player who is out. */
static bool actor_can_act(void)
{
    return is_everyone(s_action) || !lp_game_is_out(lpui_state.game, s_actor);
}

/* "ANA, LUIS lose 2 · MARTA gains 4", the same rule lp_history_group applies. */
static void refresh_preview(void)
{
    const lp_game_t *g = lpui_state.game;
    char text[160] = "";
    char name[UI_SEAT_LABEL_SIZE];
    size_t len = 0;
    int gain = 0;
    unsigned targets = 0;
    for (uint8_t p = 0; p < lp_game_players(g); p++) {
        if (!takes_part(p)) {
            continue;
        }
        len += (size_t)lv_snprintf(text + len, sizeof text - len, "%s%s", targets > 0 ? ", " : "",
                                   lpui_seat_label(p, name));
        len = len < sizeof text ? len : sizeof text - 1;
        const int room = lp_game_life(g, p) - LP_LIFE_MIN;
        gain += s_amount < room ? s_amount : room;
        targets++;
    }
    const bool one = targets == 1;
    if (targets == 0) {
        lpui_set_text(s_preview, LP_TEXT_NOBODY_TO_CHANGE);
    } else if (s_action == LP_GROUP_DRAIN) {
        const int room = LP_LIFE_MAX - lp_game_life(g, s_actor);
        lv_label_set_text_fmt(s_preview, lpui_text(one ? LP_TEXT_PREVIEW_DRAIN_ONE : LP_TEXT_PREVIEW_DRAIN_MANY), text,
                              s_amount, lpui_seat_label(s_actor, name), gain < room ? gain : room);
    } else if (s_action == LP_GROUP_ALL_GAIN) {
        lv_label_set_text_fmt(s_preview, lpui_text(one ? LP_TEXT_PREVIEW_GAIN_ONE : LP_TEXT_PREVIEW_GAIN_MANY), text,
                              s_amount);
    } else {
        lv_label_set_text_fmt(s_preview, lpui_text(one ? LP_TEXT_PREVIEW_LOSE_ONE : LP_TEXT_PREVIEW_LOSE_MANY), text,
                              s_amount);
    }
    lv_obj_set_state(s_apply, LV_STATE_DISABLED, targets == 0 || !actor_can_act());
}

static void refresh_group(void)
{
    const uint8_t players = lp_game_players(lpui_state.game);
    for (int i = 0; i < LP_GROUP_COUNT; i++) {
        lv_obj_set_state(s_actions[i], LV_STATE_CHECKED, i == (int)s_action);
    }
    const bool everyone = is_everyone(s_action);
    lpui_set_text(s_who_caption, everyone ? LP_TEXT_EVERY_PLAYER_STILL_IN : LP_TEXT_WHO);
    const int32_t w = players > 0 ? (ROW_W - (players - 1) * WHO_GAP) / players : ROW_W;
    char name[UI_SEAT_LABEL_SIZE];
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        lpui_set_flag(s_whos[p], LV_OBJ_FLAG_HIDDEN, p >= players);
        if (p >= players) {
            continue;
        }
        lv_obj_set_size(s_whos[p], w, 48);
        lv_obj_set_x(s_whos[p], 20 + p * (w + WHO_GAP));
        lv_obj_set_style_bg_color(s_whos[p], lpui_seat_color(p), 0);
        lv_obj_set_style_outline_width(s_whos[p], !everyone && p == s_actor ? 3 : 0, 0);
        lv_obj_set_state(s_whos[p], LV_STATE_DISABLED, everyone || lp_game_is_out(lpui_state.game, p));
        lv_obj_set_width(s_who_labels[p], w - 12);
        lv_label_set_text(s_who_labels[p], lpui_seat_label(p, name));
    }
    lv_label_set_text_fmt(s_amount_value, "%d", s_amount);
    refresh_preview();
}

static void apply_group(void)
{
    lp_game_t *g = lpui_state.game;
    int before[LP_MAX_PLAYERS];
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        before[p] = lp_game_life(g, p);
    }
    if (!lp_history_group(lpui_state.history, g, lpui_state.stats, s_actor, s_action, s_amount)) {
        return;
    }
    lpui_sheets_close();
    lpui_table_reset_tallies();
    for (uint8_t p = 0; p < lp_game_players(g); p++) {
        lpui_table_show_change(p, lp_game_life(g, p) - before[p]);
    }
    lpui_after_change();
}

static void on_group_action(lv_event_t *e)
{
    switch (*(const hist_action_t *)lv_event_get_user_data(e)) {
    case GROUP_ROTATE:
        s_group_rotation = (s_group_rotation + 900) % 3600;
        lv_obj_set_style_transform_rotation(s_group_sheet, s_group_rotation, 0);
        break;
    case GROUP_LESS:
        s_amount = s_amount > 1 ? s_amount - 1 : 1;
        refresh_group();
        break;
    case GROUP_MORE:
        s_amount = s_amount < LP_GROUP_AMOUNT_MAX ? s_amount + 1 : LP_GROUP_AMOUNT_MAX;
        refresh_group();
        break;
    case GROUP_APPLY:
        apply_group();
        break;
    case GROUP_BACK:
    default:
        lpui_sheet_back_to_game();
        break;
    }
}

static void on_group_kind(lv_event_t *e)
{
    s_action = *(const lp_group_t *)lv_event_get_user_data(e);
    refresh_group();
}

static void on_who(lv_event_t *e)
{
    s_actor = *(const uint8_t *)lv_event_get_user_data(e);
    refresh_group();
}

static void build_group_sheet(void)
{
    s_group_sheet = lpui_sheet_add(SHEET);
    add_header(s_group_sheet, LP_TEXT_GROUP_TITLE, GROUP_ROTATE, on_group_action);

    static const lp_text_t k_names[LP_GROUP_COUNT] = {LP_TEXT_DRAIN, LP_TEXT_GROUP_EACH_OPPONENT,
                                                      LP_TEXT_GROUP_EVERYONE_LOSES, LP_TEXT_GROUP_EVERYONE_GAINS};
    lv_obj_t *grid = lpui_box(s_group_sheet, ROW_W, 108);
    lv_obj_set_pos(grid, 20, 70);
    lpui_fill(grid, UI_SURFACE_2, LV_OPA_COVER, 14);
    for (int i = 0; i < LP_GROUP_COUNT; i++) {
        s_group_ctx[i] = (lp_group_t)i;
        lv_obj_t *option = lpui_button(grid, UI_BTN_SEGMENT, (ROW_W - 12) / 2, 48, on_group_kind, &s_group_ctx[i]);
        lv_obj_set_pos(option, 4 + (i % 2) * ((ROW_W - 12) / 2 + 4), 4 + (i / 2) * 52);
        lpui_button_text_id(option, &lp_font_bold_14, k_names[i]);
        s_actions[i] = option;
    }

    s_who_caption = lpui_label(s_group_sheet, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_who_caption, 20, 186);
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        s_who_ctx[p] = p;
        lv_obj_t *who = lpui_button(s_group_sheet, UI_BTN_SECONDARY, 96, 48, on_who, &s_who_ctx[p]);
        lv_obj_set_y(who, 208);
        lv_obj_set_style_outline_color(who, lv_color_hex(UI_ACCENT), 0);
        lv_obj_set_style_outline_pad(who, 2, 0);
        s_who_labels[p] = lpui_button_text(who, &lp_font_bold_14, "");
        lv_obj_set_style_text_color(s_who_labels[p], lv_color_hex(0xffffff), 0);
        lv_obj_set_style_text_align(s_who_labels[p], LV_TEXT_ALIGN_CENTER, 0);
        lpui_label_dot(s_who_labels[p]);
        s_whos[p] = who;
    }

    lv_obj_t *amount = lpui_label_text(s_group_sheet, &lp_font_bold_16, UI_TEXT, LP_TEXT_AMOUNT);
    lv_obj_set_pos(amount, 20, 284);
    for (int i = 0; i < 2; i++) {
        hist_action_t action = i == 0 ? GROUP_LESS : GROUP_MORE;
        lv_obj_t *step = lpui_sheet_add_step(s_group_sheet, i == 0 ? 276 : 380, 266, i == 1, NULL, NULL);
        /* A tap steps once; a hold steps at the long press and then repeats, so large drains are quick.
         * CLICKED would add one more step on the release after a hold. */
        lv_obj_add_event_cb(step, on_group_action, LV_EVENT_SHORT_CLICKED, &s_action_ctx[action]);
        lv_obj_add_event_cb(step, on_group_action, LV_EVENT_LONG_PRESSED, &s_action_ctx[action]);
        lv_obj_add_event_cb(step, on_group_action, LV_EVENT_LONG_PRESSED_REPEAT, &s_action_ctx[action]);
    }
    s_amount_value = lpui_label(s_group_sheet, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(s_amount_value, 44);
    lv_obj_set_style_text_align(s_amount_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_amount_value, 332, 278);

    s_preview = lpui_label(s_group_sheet, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(s_preview, ROW_W);
    lv_label_set_long_mode(s_preview, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s_preview, 20, 332);

    add_button(s_group_sheet, UI_BTN_SECONDARY, 20, LP_TEXT_BACK, GROUP_BACK, on_group_action);
    s_apply = add_button(s_group_sheet, UI_BTN_PRIMARY, 234, LP_TEXT_APPLY, GROUP_APPLY, on_group_action);
}

void lpui_sheet_open_group(int32_t rotation)
{
    s_group_rotation = rotation;
    lv_obj_set_style_transform_rotation(s_group_sheet, rotation, 0);
    /* The active player, or the first player still in when the active one is out. */
    const lp_game_t *g = lpui_state.game;
    s_actor = lp_game_active(g);
    for (uint8_t p = 0; p < lp_game_players(g) && lp_game_is_out(g, s_actor); p++) {
        s_actor = p;
    }
    s_amount = 1;
    refresh_group();
    lpui_sheet_show(s_group_sheet, false);
}

void lpui_history_sheets_create(void)
{
    for (int i = 0; i < HIST_ACT_COUNT; i++) {
        s_action_ctx[i] = (hist_action_t)i;
    }
    build_history_sheet();
    build_group_sheet();
}
