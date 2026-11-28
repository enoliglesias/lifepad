/* The match sheet: a player's games won in a best-of-three match, fixed by hand. */
#include "ui_internal.h"

#define SHEET 456
#define DONE_W 104
#define GAME_SIZE 104
#define GAME_GAP 32
#define GAMES_Y 134
#define LINE_H 44
#define LINES_Y 262
#define DOT_SIZE 14

typedef struct {
    lv_obj_t *dot;
    lv_obj_t *name;
    lv_obj_t *wins[LP_MATCH_WINS];
} match_line_t;

static lv_obj_t *s_sheet;
static lv_obj_t *s_dot;
static lv_obj_t *s_title;
static lv_obj_t *s_caption;
static lv_obj_t *s_hint;
static lv_obj_t *s_games[LP_MATCH_WINS];
static lv_obj_t *s_game_labels[LP_MATCH_WINS];
static match_line_t s_lines[LP_MATCH_PLAYERS];
static uint8_t s_seat;

/* LVGL keeps user_data pointers, so every context is static. */
static uint8_t s_game_ctx[LP_MATCH_WINS];

lv_obj_t *lpui_match_dot(lv_obj_t *parent)
{
    lv_obj_t *dot = lpui_box(parent, DOT_SIZE, DOT_SIZE);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 2, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(UI_ACCENT), 0);
    return dot;
}

void lpui_match_dot_set(lv_obj_t *dot, bool won, uint32_t ring, lv_opa_t ring_opa)
{
    lv_obj_set_style_bg_opa(dot, won ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(dot, lv_color_hex(won ? UI_ACCENT : ring), 0);
    lv_obj_set_style_border_opa(dot, won ? LV_OPA_COVER : ring_opa, 0);
}

static void refresh(void)
{
    const lp_match_t *match = lpui_state.match;
    char name[UI_SEAT_LABEL_SIZE];
    lv_obj_set_style_bg_color(s_dot, lpui_seat_color(s_seat), 0);
    lv_label_set_text_fmt(s_title, lpui_text(LP_TEXT_MATCH_TITLE), lpui_seat_label(s_seat, name));
    lv_label_set_text_fmt(s_hint, lpui_text(LP_TEXT_MATCH_HINT), name);

    const uint8_t winner = lp_match_winner(match);
    if (winner != LP_NO_PLAYER) {
        lv_label_set_text_fmt(s_caption, lpui_text(LP_TEXT_WINS_THE_MATCH), lpui_seat_label(winner, name));
    } else {
        lv_label_set_text_fmt(s_caption, lpui_text(LP_TEXT_MATCH_GAME_N), (unsigned)lp_match_game(match));
    }
    lv_obj_set_style_text_color(s_caption, lv_color_hex(winner != LP_NO_PLAYER ? UI_ACCENT : UI_TEXT_2), 0);

    const uint8_t wins = lp_match_wins(match, s_seat);
    for (uint8_t i = 0; i < LP_MATCH_WINS; i++) {
        lv_obj_set_state(s_games[i], LV_STATE_CHECKED, wins > i);
        /* Only a game played to its end fills the deciding circle. */
        lv_obj_set_state(s_games[i], LV_STATE_DISABLED, wins <= i && i + 1 >= LP_MATCH_WINS);
        lpui_set_flag(s_game_labels[i], LV_OBJ_FLAG_HIDDEN, wins <= i);
    }
    for (uint8_t seat = 0; seat < LP_MATCH_PLAYERS; seat++) {
        match_line_t *line = &s_lines[seat];
        lv_obj_set_style_bg_color(line->dot, lpui_seat_color(seat), 0);
        lv_label_set_text(line->name, lpui_seat_label(seat, name));
        for (uint8_t i = 0; i < LP_MATCH_WINS; i++) {
            lpui_match_dot_set(line->wins[i], lp_match_wins(match, seat) > i, UI_TEXT_2, LV_OPA_COVER);
        }
    }
}

/* An empty circle fills up to it; a gold one clears it and the ones after it. */
static void on_game(lv_event_t *e)
{
    const uint8_t game = *(const uint8_t *)lv_event_get_user_data(e);
    const uint8_t wins = lp_match_wins(lpui_state.match, s_seat);
    if (lp_match_set_wins(lpui_state.match, s_seat, wins > game ? game : (uint8_t)(game + 1))) {
        refresh();
        lpui_table_refresh();
    }
}

static void on_done(lv_event_t *e)
{
    (void)e;
    lpui_sheets_close();
}

static void build_line(match_line_t *line, int32_t y)
{
    lv_obj_t *row = lpui_box(s_sheet, SHEET - 40, LINE_H);
    lpui_fill(row, UI_SURFACE_2, LV_OPA_COVER, 12);
    lv_obj_set_pos(row, 20, y);
    line->dot = lpui_box(row, 12, 12);
    lv_obj_set_style_radius(line->dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(line->dot, LV_OPA_COVER, 0);
    lv_obj_align(line->dot, LV_ALIGN_LEFT_MID, 14, 0);
    line->name = lpui_label(row, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_align(line->name, LV_ALIGN_LEFT_MID, 36, 0);
    for (uint8_t i = 0; i < LP_MATCH_WINS; i++) {
        line->wins[i] = lpui_match_dot(row);
        lv_obj_align(line->wins[i], LV_ALIGN_RIGHT_MID, -14 - (int32_t)(LP_MATCH_WINS - 1 - i) * (DOT_SIZE + 6), 0);
    }
}

void lpui_match_sheet_create(void)
{
    s_sheet = lpui_sheet_add(SHEET);
    s_dot = lpui_box(s_sheet, 18, 18);
    lv_obj_set_style_radius(s_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_dot, LV_OPA_COVER, 0);
    lv_obj_set_pos(s_dot, 20, 31);
    s_title = lpui_label(s_sheet, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_pos(s_title, 48, 28);
    lv_obj_set_width(s_title, SHEET - 48 - 20 - DONE_W - 12);
    lpui_label_dot(s_title);

    lv_obj_t *done = lpui_button(s_sheet, UI_BTN_PRIMARY, DONE_W, 56, on_done, NULL);
    lv_obj_set_pos(done, SHEET - 20 - DONE_W, 10);
    lpui_button_text_id(done, &lp_font_bold_16, LP_TEXT_DONE);

    s_caption = lpui_label(s_sheet, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_caption, 20, 78);
    s_hint = lpui_label(s_sheet, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_hint, 20, 104);

    const int32_t left = (SHEET - LP_MATCH_WINS * GAME_SIZE - (LP_MATCH_WINS - 1) * GAME_GAP) / 2;
    for (uint8_t i = 0; i < LP_MATCH_WINS; i++) {
        s_game_ctx[i] = i;
        s_games[i] = lpui_button(s_sheet, UI_BTN_CIRCLE, GAME_SIZE, GAME_SIZE, on_game, &s_game_ctx[i]);
        lv_obj_set_style_border_width(s_games[i], 4, 0);
        lv_obj_set_pos(s_games[i], left + i * (GAME_SIZE + GAME_GAP), GAMES_Y);
        s_game_labels[i] = lpui_button_text_id(s_games[i], &lp_font_bold_14, LP_TEXT_MATCH_GAME_WON);
    }
    for (uint8_t seat = 0; seat < LP_MATCH_PLAYERS; seat++) {
        build_line(&s_lines[seat], LINES_Y + seat * (LINE_H + 10));
    }
}

void lpui_sheet_open_match(uint8_t seat)
{
    if (!lp_match_on(lpui_state.match) || seat >= LP_MATCH_PLAYERS || lpui_state.stats->ended) {
        return;
    }
    s_seat = seat;
    refresh();
    lv_obj_set_style_transform_rotation(s_sheet, lpui_table_seat_flipped(seat) ? 1800 : 0, 0);
    lpui_sheet_show(s_sheet, false);
}
