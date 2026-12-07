#include "ui_internal.h"

#define PAGE_COUNT 6
#define PAGE_W 400
#define SETTINGS_PAIR_GAP 8
/* The Settings tiles' left and right margin inside. */
#define SETTINGS_TILE_PAD 12
/* The Go to sheet: one tile per page, three per row, under a header with Close; its size follows the page count. */
#define GOTO_COLS 3
#define GOTO_ROWS ((PAGE_COUNT + GOTO_COLS - 1) / GOTO_COLS)
#define GOTO_PAD 20
#define GOTO_TILE_W 128
#define GOTO_TILE_H 112
#define GOTO_GAP 8
#define GOTO_TILES_Y 76
#define GOTO_CLOSE_W 104
#define GOTO_SHEET_W (2 * GOTO_PAD + GOTO_COLS * GOTO_TILE_W + (GOTO_COLS - 1) * GOTO_GAP)
#define GOTO_SHEET_H (GOTO_TILES_Y + GOTO_ROWS * GOTO_TILE_H + (GOTO_ROWS - 1) * GOTO_GAP + GOTO_PAD)
_Static_assert(GOTO_SHEET_H <= LP_SCREEN_H - 2 * GOTO_PAD, "the Go to sheet must fit the screen");
#define CIRCLE_STEP 76
/* Right of the player-count circles. */
#define MATCH_CARD_X (40 + (LP_MAX_PLAYERS - 1) * CIRCLE_STEP)

typedef enum {
    PAGE_PLAY,
    PAGE_DICE,
    PAGE_COIN,
    PAGE_LAYOUT,
    PAGE_RECORDS,
    PAGE_SETTINGS,
} page_t;

typedef struct {
    uint8_t players;
    lp_layout_t layout;
} layout_choice_t;

typedef struct {
    lv_obj_t *cells[LP_MAX_PLAYERS];
    uint8_t seats[LP_MAX_PLAYERS];
    uint8_t count;
} thumb_t;

static const lp_text_t k_page_names[PAGE_COUNT] = {LP_TEXT_PAGE_PLAY, LP_TEXT_DICE, LP_TEXT_COIN,
                                                   LP_TEXT_PAGE_LAYOUT, LP_TEXT_PAGE_RECORDS, LP_TEXT_PAGE_SETTINGS};
static const lv_image_dsc_t *const k_page_icons[PAGE_COUNT] = {&lp_icon_play_24,   &lp_icon_dice_24,   &lp_icon_coin_24,
                                                              &lp_icon_layout_24, &lp_icon_trophy_24, &lp_icon_gear_24};

static lv_obj_t *s_screen;
static lv_obj_t *s_pager;
static lv_obj_t *s_dots[PAGE_COUNT];
/* The previous and next page hints of each page, NULL where there is none. */
static lv_obj_t *s_hints[PAGE_COUNT][2];
/* The Go to overlay (its scrim holds the sheet), and each page's tile and icon on it. */
static lv_obj_t *s_goto;
static lv_obj_t *s_goto_tiles[PAGE_COUNT];
static lv_obj_t *s_goto_icons[PAGE_COUNT];

static lv_obj_t *s_resume;
static lv_obj_t *s_resume_sub;
static lv_obj_t *s_resume_title;
static lv_obj_t *s_resume_go;
static lv_obj_t *s_format_label;
static lv_obj_t *s_format_cards[2];
static lv_obj_t *s_format_subs[2];
static lv_obj_t *s_players_label;
static lv_obj_t *s_player_circles[LP_MAX_PLAYERS - 1];
static lv_obj_t *s_match_card;
static lv_obj_t *s_match_switch;
static lv_obj_t *s_start;
static lv_obj_t *s_start_label;

static lv_obj_t *s_layout_cards[2][LP_LAYOUT_COUNT];
static thumb_t s_thumbs[2][LP_LAYOUT_COUNT];
static lv_obj_t *s_color_swatches[LP_MAX_PLAYERS];
static lv_obj_t *s_display_sub;
static lv_obj_t *s_table_sub;

/* LVGL keeps user_data pointers, so the values they point to are static. */
static lp_format_t s_format_ctx[2] = {LP_FORMAT_STANDARD, LP_FORMAT_COMMANDER};
static uint8_t s_players_ctx[LP_MAX_PLAYERS - 1] = {2, 3, 4};
static uint8_t s_page_ctx[PAGE_COUNT] = {PAGE_PLAY, PAGE_DICE, PAGE_COIN, PAGE_LAYOUT, PAGE_RECORDS, PAGE_SETTINGS};
static layout_choice_t s_layout_ctx[2][LP_LAYOUT_COUNT] = {
    {{2, LP_LAYOUT_FACING}, {2, LP_LAYOUT_SAME_SIDE}},
    {{4, LP_LAYOUT_FACING}, {4, LP_LAYOUT_SAME_SIDE}},
};
static lpui_settings_screen_t s_settings_ctx[UI_SETTINGS_COUNT] = {
    [UI_SETTINGS_PLAYERS] = UI_SETTINGS_PLAYERS, [UI_SETTINGS_TABLE] = UI_SETTINGS_TABLE,
    [UI_SETTINGS_RULES] = UI_SETTINGS_RULES,     [UI_SETTINGS_DISPLAY] = UI_SETTINGS_DISPLAY,
    [UI_SETTINGS_ABOUT] = UI_SETTINGS_ABOUT,     [UI_SETTINGS_CARD] = UI_SETTINGS_CARD,
    [UI_SETTINGS_WIFI] = UI_SETTINGS_WIFI,       [UI_SETTINGS_BATTERY] = UI_SETTINGS_BATTERY,
    [UI_SETTINGS_REMOTE] = UI_SETTINGS_REMOTE,
};

static lp_format_t s_choice_format = LP_FORMAT_COMMANDER;
static uint8_t s_choice_players = 4;

static lp_text_t format_name(lp_format_t format)
{
    return format == LP_FORMAT_STANDARD ? LP_TEXT_STANDARD : LP_TEXT_COMMANDER;
}

/* ---------- Pager ---------- */

static void update_dots(uint8_t page)
{
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        lv_obj_set_height(s_dots[i], i == page ? 22 : 6);
        lv_obj_set_style_bg_color(s_dots[i], lv_color_hex(i == page ? UI_ACCENT : UI_LINE), 0);
    }
}

static uint8_t current_page(void)
{
    const int32_t y = lv_obj_get_scroll_y(s_pager);
    return (uint8_t)LV_CLAMP(0, (y + LP_SCREEN_H / 2) / LP_SCREEN_H, PAGE_COUNT - 1);
}

static void on_scroll_end(lv_event_t *e)
{
    (void)e;
    update_dots(current_page());
}

static void on_hint(lv_event_t *e)
{
    const uint8_t page = *(const uint8_t *)lv_event_get_user_data(e);
    lv_obj_scroll_to_y(s_pager, (int32_t)page * LP_SCREEN_H, LV_ANIM_ON);
}

/* ---------- Go to ---------- */

static void on_goto_open(lv_event_t *e)
{
    (void)e;
    const uint8_t page = current_page();
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        lv_obj_set_state(s_goto_tiles[i], LV_STATE_CHECKED, i == page);
        lv_obj_set_style_image_recolor(s_goto_icons[i], lv_color_hex(i == page ? UI_ACCENT : UI_TEXT_2), 0);
    }
    lv_obj_remove_flag(s_goto, LV_OBJ_FLAG_HIDDEN);
}

static void on_goto_close(lv_event_t *e)
{
    (void)e;
    lpui_menu_close_goto();
}

/* Straight to the page, without scrolling through the ones between. The dots are set here too: picking the page
 * already shown scrolls nothing, so no scroll event would set them. */
static void on_goto_page(lv_event_t *e)
{
    const uint8_t page = *(const uint8_t *)lv_event_get_user_data(e);
    lv_obj_add_flag(s_goto, LV_OBJ_FLAG_HIDDEN);
    lv_obj_scroll_to_y(s_pager, (int32_t)page * LP_SCREEN_H, LV_ANIM_OFF);
    update_dots(page);
}

static void build_goto(void)
{
    lv_obj_t *button = lpui_button(s_screen, UI_BTN_SECONDARY, 40, 36, on_goto_open, NULL);
    lv_obj_set_style_radius(button, 12, 0);
    lv_obj_align(button, LV_ALIGN_TOP_RIGHT, -32, 20);
    /* 80x76 to the touch, up to the screen's top edge: a small target in a corner is easy to miss. Only the
     * battery, which takes no touches, is near. */
    lv_obj_set_ext_click_area(button, 20);
    lv_obj_center(lpui_image(button, &lp_icon_pages_22, UI_TEXT_2));

    /* An overlay of the menu screen: the scrim closes it, the sheet only stops taps from reaching the scrim. */
    s_goto = lpui_box(s_screen, LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_goto, UI_SCRIM, UI_SCRIM_OPA, 0);
    lv_obj_add_flag(s_goto, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_goto, on_goto_close, LV_EVENT_CLICKED, NULL);
    lv_obj_t *sheet = lpui_box(s_goto, GOTO_SHEET_W, GOTO_SHEET_H);
    lpui_fill(sheet, UI_SURFACE, LV_OPA_COVER, 22);
    lv_obj_set_style_border_width(sheet, 1, 0);
    lv_obj_set_style_border_color(sheet, lv_color_hex(UI_LINE), 0);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(sheet);

    lv_obj_t *title = lpui_label_text(sheet, &lp_font_bold_18, UI_TEXT, LP_TEXT_GO_TO);
    lv_obj_set_pos(title, GOTO_PAD, 28);
    lv_obj_t *close = lpui_button(sheet, UI_BTN_SECONDARY, GOTO_CLOSE_W, 56, on_goto_close, NULL);
    lv_obj_set_pos(close, GOTO_SHEET_W - GOTO_PAD - GOTO_CLOSE_W, 10);
    lpui_button_text_id(close, &lp_font_bold_16, LP_TEXT_CLOSE);

    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        lv_obj_t *tile = lpui_button(sheet, UI_BTN_TILE, GOTO_TILE_W, GOTO_TILE_H, on_goto_page, &s_page_ctx[i]);
        lv_obj_set_pos(tile, GOTO_PAD + (i % GOTO_COLS) * (GOTO_TILE_W + GOTO_GAP),
                       GOTO_TILES_Y + (i / GOTO_COLS) * (GOTO_TILE_H + GOTO_GAP));
        /* An outline drawn inside the tile: a border would move its content down. */
        lv_obj_set_style_outline_color(tile, lv_color_hex(UI_ACCENT), LV_STATE_CHECKED);
        lv_obj_set_style_outline_width(tile, 2, LV_STATE_CHECKED);
        lv_obj_set_style_outline_pad(tile, -2, LV_STATE_CHECKED);
        s_goto_icons[i] = lpui_image(tile, k_page_icons[i], UI_TEXT_2);
        lv_obj_align(s_goto_icons[i], LV_ALIGN_TOP_MID, 0, 29);
        lv_obj_t *name = lpui_label_text(tile, &lp_font_bold_16, UI_TEXT, k_page_names[i]);
        lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 63);
        s_goto_tiles[i] = tile;
    }
}

/* "^ Play" and "Dice v": the page name with an arrow, rebuilt in the current language. */
static void retext_hints(void)
{
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        if (s_hints[i][0] != NULL) {
            lv_label_set_text_fmt(s_hints[i][0], LV_SYMBOL_UP " %s", lpui_text(k_page_names[i - 1]));
        }
        if (s_hints[i][1] != NULL) {
            lv_label_set_text_fmt(s_hints[i][1], "%s " LV_SYMBOL_DOWN, lpui_text(k_page_names[i + 1]));
        }
    }
}

static void add_hints(lv_obj_t *page, uint8_t index)
{
    if (index > 0) {
        lv_obj_t *up = lpui_label(page, &lp_font_caption_12, UI_TEXT_2, "");
        s_hints[index][0] = up;
        lv_obj_align(up, LV_ALIGN_TOP_MID, 0, 10);
        lv_obj_add_flag(up, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(up, 16);
        lv_obj_add_event_cb(up, on_hint, LV_EVENT_CLICKED, &s_page_ctx[index - 1]);
    }
    if (index < PAGE_COUNT - 1) {
        lv_obj_t *down = lpui_label(page, &lp_font_caption_12, UI_TEXT_2, "");
        s_hints[index][1] = down;
        lv_obj_align(down, LV_ALIGN_BOTTOM_MID, 0, -10);
        lv_obj_add_flag(down, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(down, 16);
        lv_obj_add_event_cb(down, on_hint, LV_EVENT_CLICKED, &s_page_ctx[index + 1]);
    }
}

static lv_obj_t *add_label_at(lv_obj_t *parent, lp_text_t text, int32_t x, int32_t y)
{
    lv_obj_t *label = lpui_label_text(parent, &lp_font_bold_14, UI_TEXT_2, text);
    lv_obj_set_pos(label, x, y);
    return label;
}

/* ---------- Play ---------- */

static void refresh_play(void)
{
    const bool resume = lpui_state.in_game;
    /* The Resume card takes the space under the title, so the rest moves down with tighter gaps and Start stays
     * clear of the next-page hint. */
    const int32_t format_y = resume ? 174 : 112;
    const int32_t players_y = resume ? 284 : 226;

    lpui_set_flag(s_resume, LV_OBJ_FLAG_HIDDEN, !resume);
    if (resume) {
        const lp_stats_t *stats = lpui_state.stats;
        if (stats->ended) {
            char name[UI_SEAT_LABEL_SIZE];
            char time[UI_DURATION_SIZE];
            char result[UI_SEAT_LABEL_SIZE + 8];
            const lp_match_t *match = lpui_state.match;
            const uint8_t match_winner = lp_match_winner(match);
            lpui_set_text(s_resume_title, LP_TEXT_LAST_GAME);
            lpui_set_text(s_resume_go, LP_TEXT_SUMMARY);
            if (match_winner != LP_NO_PLAYER) {
                lv_label_set_text_fmt(s_resume_sub, lpui_text(LP_TEXT_MATCH_WON_SUB),
                                      lpui_seat_label(match_winner, name), (unsigned)lp_match_wins(match, match_winner),
                                      (unsigned)lp_match_wins(match, lp_match_opponent(match_winner)),
                                      lpui_format_duration(stats->game_ms, time));
            } else {
                if (stats->winner == LP_NO_PLAYER) {
                    lv_snprintf(result, sizeof result, "%s", lpui_text(LP_TEXT_NO_WINNER));
                } else {
                    lv_snprintf(result, sizeof result, lpui_text(LP_TEXT_SEAT_WON), lpui_seat_label(stats->winner, name));
                }
                lv_label_set_text_fmt(s_resume_sub, "%s \xC2\xB7 %s \xC2\xB7 %s", result,
                                      lpui_text(format_name(lpui_state.format)), lpui_format_duration(stats->game_ms, time));
            }
        } else {
            lpui_set_text(s_resume_title, LP_TEXT_RESUME_GAME);
            lpui_set_text(s_resume_go, LP_TEXT_RESUME);
            if (lp_match_on(lpui_state.match)) {
                lv_label_set_text_fmt(s_resume_sub, lpui_text(LP_TEXT_RESUME_MATCH_SUB),
                                      (unsigned)lp_match_game(lpui_state.match),
                                      (unsigned)lp_game_turn(lpui_state.game));
            } else {
                lv_label_set_text_fmt(s_resume_sub, lpui_text(LP_TEXT_RESUME_SUB),
                                      lpui_text(format_name(lpui_state.format)), (unsigned)lp_game_players(lpui_state.game),
                                      (unsigned)lp_game_turn(lpui_state.game));
            }
        }
    }
    lv_obj_set_y(s_format_label, format_y);
    for (int i = 0; i < 2; i++) {
        lv_obj_set_y(s_format_cards[i], format_y + 22);
        lv_obj_set_state(s_format_cards[i], LV_STATE_CHECKED, s_format_ctx[i] == s_choice_format);
    }
    lv_obj_set_y(s_players_label, players_y);

    const uint8_t min = lp_format_min_players(s_choice_format);
    const uint8_t max = lp_format_max_players(s_choice_format);
    for (int i = 0; i < LP_MAX_PLAYERS - 1; i++) {
        const uint8_t n = s_players_ctx[i];
        lv_obj_set_y(s_player_circles[i], players_y + 22);
        lv_obj_set_state(s_player_circles[i], LV_STATE_DISABLED, n < min || n > max);
        lv_obj_set_state(s_player_circles[i], LV_STATE_CHECKED, n == s_choice_players);
    }
    lv_obj_set_y(s_match_card, players_y + 22);
    lpui_set_flag(s_match_card, LV_OBJ_FLAG_HIDDEN, s_choice_format != LP_FORMAT_STANDARD);
    lv_obj_set_state(s_match_switch, LV_STATE_CHECKED, lpui_state.settings->match_play);
    lv_obj_set_y(s_start, resume ? 378 : 332);
    lpui_set_text(s_start_label, resume ? LP_TEXT_START_NEW_GAME : LP_TEXT_START_GAME);
    for (int i = 0; i < 2; i++) {
        const lp_format_t format = s_format_ctx[i];
        const unsigned min_players = lp_format_min_players(format);
        const unsigned max_players = lp_format_max_players(format);
        if (min_players == max_players) {
            lv_label_set_text_fmt(s_format_subs[i], lpui_text(LP_TEXT_FORMAT_SUB_FIXED), lp_format_starting_life(format),
                                  min_players);
        } else {
            lv_label_set_text_fmt(s_format_subs[i], lpui_text(LP_TEXT_FORMAT_SUB_RANGE), lp_format_starting_life(format),
                                  min_players, max_players);
        }
    }
}

static void on_format(lv_event_t *e)
{
    s_choice_format = *(const lp_format_t *)lv_event_get_user_data(e);
    const uint8_t min = lp_format_min_players(s_choice_format);
    const uint8_t max = lp_format_max_players(s_choice_format);
    s_choice_players = (uint8_t)LV_CLAMP(min, s_choice_players, max);
    refresh_play();
}

static void on_players(lv_event_t *e)
{
    s_choice_players = *(const uint8_t *)lv_event_get_user_data(e);
    refresh_play();
}

/* Kept in the settings, so the switch remembers the last choice. */
static void on_match_play(lv_event_t *e)
{
    (void)e;
    lpui_state.settings->match_play = !lpui_state.settings->match_play;
    refresh_play();
}

static void on_start(lv_event_t *e)
{
    (void)e;
    lpui_start_game(s_choice_format, s_choice_players);
}

/* A finished game opens behind its final summary. */
static void on_resume(lv_event_t *e)
{
    (void)e;
    lpui_resume_game();
    if (lpui_state.stats->ended) {
        lpui_sheet_open_summary();
    }
}

static void build_play(lv_obj_t *page)
{
    lpui_page_title(page, LP_TEXT_PAGE_PLAY);

    s_resume = lpui_button(page, UI_BTN_SECONDARY, PAGE_W, 60, on_resume, NULL);
    lv_obj_set_pos(s_resume, 40, 106);
    s_resume_title = lpui_label_text(s_resume, &lp_font_bold_16, UI_TEXT, LP_TEXT_RESUME_GAME);
    lv_obj_set_pos(s_resume_title, 16, 10);
    s_resume_sub = lpui_label(s_resume, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_resume_sub, 16, 32);
    lv_obj_t *go = lpui_box(s_resume, LV_SIZE_CONTENT, 36);
    lpui_fill(go, UI_ACCENT, LV_OPA_COVER, 12);
    lv_obj_set_style_pad_hor(go, 14, 0);
    lv_obj_align(go, LV_ALIGN_RIGHT_MID, -12, 0);
    s_resume_go = lpui_label_text(go, &lp_font_bold_14, UI_ON_ACCENT, LP_TEXT_RESUME);
    lv_obj_center(s_resume_go);

    s_format_label = add_label_at(page, LP_TEXT_FORMAT, 40, 112);
    for (int i = 0; i < 2; i++) {
        const lp_format_t format = s_format_ctx[i];
        lv_obj_t *card = lpui_button(page, UI_BTN_CARD, 194, 76, on_format, &s_format_ctx[i]);
        lv_obj_set_pos(card, 40 + i * 206, 134);
        lv_obj_t *name = lpui_label_text(card, &lp_font_bold_18, UI_TEXT, format_name(format));
        lv_obj_set_pos(name, 14, 12);
        /* "40 life · 2-4 players": filled by refresh_play. */
        s_format_subs[i] = lpui_label(card, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(s_format_subs[i], 14, 42);
        s_format_cards[i] = card;
    }

    s_players_label = add_label_at(page, LP_TEXT_PLAYERS, 40, 226);
    for (int i = 0; i < LP_MAX_PLAYERS - 1; i++) {
        lv_obj_t *circle = lpui_button(page, UI_BTN_CIRCLE, 64, 64, on_players, &s_players_ctx[i]);
        lv_obj_set_pos(circle, 40 + i * CIRCLE_STEP, 248);
        lv_obj_t *text = lpui_button_text(circle, &lp_font_value_28, "");
        lv_label_set_text_fmt(text, "%u", (unsigned)s_players_ctx[i]);
        s_player_circles[i] = circle;
    }

    /* Standard only: a best-of-three match, right of the player count (Standard locks it to 2). */
    s_match_card = lpui_button(page, UI_BTN_CARD, 40 + PAGE_W - MATCH_CARD_X, 64, on_match_play, NULL);
    lv_obj_set_pos(s_match_card, MATCH_CARD_X, 248);
    lv_obj_t *match_title = lpui_label_text(s_match_card, &lp_font_bold_16, UI_TEXT, LP_TEXT_MATCH_SWITCH);
    lv_obj_set_pos(match_title, 12, 11);
    lv_obj_t *match_sub = lpui_label_text(s_match_card, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_MATCH_SWITCH_SUB);
    lv_obj_set_pos(match_sub, 12, 33);
    s_match_switch = lpui_switch(s_match_card, false);
    lv_obj_align(s_match_switch, LV_ALIGN_RIGHT_MID, -10, 0);

    s_start = lpui_button(page, UI_BTN_PRIMARY, PAGE_W, 60, on_start, NULL);
    lv_obj_set_pos(s_start, 40, 332);
    s_start_label = lpui_button_text_id(s_start, &lp_font_bold_18, LP_TEXT_START_GAME);
}

/* ---------- Layout ---------- */

static void add_thumb(lv_obj_t *card, thumb_t *thumb, uint8_t players, lp_layout_t layout)
{
    lv_obj_t *box = lpui_box(card, 64, 64);
    lv_obj_align(box, LV_ALIGN_LEFT_MID, 12, 0);
    /* x, y, w, h, seat, flipped for the facing layouts */
    static const int8_t k_two_facing[2][6] = {{0, 33, 64, 31, 0, 0}, {0, 0, 64, 31, 1, 1}};
    static const int8_t k_two_same[2][6] = {{0, 0, 31, 64, 0, 0}, {33, 0, 31, 64, 1, 0}};
    static const int8_t k_four[4][6] = {{0, 33, 31, 31, 0, 0}, {0, 0, 31, 31, 1, 1}, {33, 0, 31, 31, 2, 1}, {33, 33, 31, 31, 3, 0}};
    const int8_t(*cells)[6] = players == 2 ? (layout == LP_LAYOUT_FACING ? k_two_facing : k_two_same) : k_four;
    thumb->count = players == 2 ? 2 : 4;
    for (uint8_t i = 0; i < thumb->count; i++) {
        lv_obj_t *cell = lpui_box(box, cells[i][2], cells[i][3]);
        lv_obj_set_pos(cell, cells[i][0], cells[i][1]);
        lv_obj_set_style_radius(cell, 5, 0);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
        lv_obj_t *letter = lpui_label(cell, &lp_font_bold_14, UI_TEXT, "A");
        lv_obj_center(letter);
        if (cells[i][5] && layout == LP_LAYOUT_FACING) {
            lv_obj_set_style_transform_rotation(letter, 1800, 0);
            lv_obj_set_style_transform_pivot_x(letter, LV_PCT(50), 0);
            lv_obj_set_style_transform_pivot_y(letter, LV_PCT(50), 0);
        }
        thumb->cells[i] = cell;
        thumb->seats[i] = (uint8_t)cells[i][4];
    }
}

static void on_layout(lv_event_t *e)
{
    const layout_choice_t *choice = lv_event_get_user_data(e);
    lp_settings_set_layout(lpui_state.settings, choice->players, choice->layout);
    lpui_menu_refresh();
}

static void build_layout(lv_obj_t *page)
{
    static const lp_text_t k_names[LP_LAYOUT_COUNT][2] = {{LP_TEXT_FACE_TO_FACE, LP_TEXT_AROUND},
                                                          {LP_TEXT_SAME_SIDE, LP_TEXT_SAME_SIDE}};
    static const lp_text_t k_subs[LP_LAYOUT_COUNT][2] = {{LP_TEXT_ACROSS_THE_TABLE, LP_TEXT_TOP_ROW_FLIPPED},
                                                         {LP_TEXT_SIDE_BY_SIDE, LP_TEXT_ALL_UPRIGHT}};
    lpui_page_title(page, LP_TEXT_PAGE_LAYOUT);
    add_label_at(page, LP_TEXT_TWO_PLAYERS, 40, 112);
    add_label_at(page, LP_TEXT_THREE_FOUR_PLAYERS, 40, 256);
    for (int group = 0; group < 2; group++) {
        for (int l = 0; l < LP_LAYOUT_COUNT; l++) {
            layout_choice_t *ctx = &s_layout_ctx[group][l];
            lv_obj_t *card = lpui_button(page, UI_BTN_CARD, 194, 100, on_layout, ctx);
            lv_obj_set_pos(card, 40 + l * 206, group == 0 ? 134 : 278);
            add_thumb(card, &s_thumbs[group][l], ctx->players, ctx->layout);
            lv_obj_t *name = lpui_label_text(card, &lp_font_bold_16, UI_TEXT, k_names[l][group]);
            lv_obj_set_width(name, 96);
            lv_label_set_long_mode(name, LV_LABEL_LONG_WRAP);
            lv_obj_set_pos(name, 86, group == 0 && l == 0 ? 14 : 24);
            lv_obj_t *sub = lpui_label_text(card, &lp_font_bold_14, UI_TEXT_2, k_subs[l][group]);
            lv_obj_set_width(sub, 96);
            lv_label_set_long_mode(sub, LV_LABEL_LONG_WRAP);
            lv_obj_align_to(sub, name, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 2);
            s_layout_cards[group][l] = card;
        }
    }
}

/* ---------- Settings ---------- */

static void on_settings_row(lv_event_t *e)
{
    lpui_show_settings(*(const lpui_settings_screen_t *)lv_event_get_user_data(e));
}

/* A row of the Settings page, `w` wide at x: `sub` is a fixed text, or UI_NO_TEXT for one filled later. */
static lv_obj_t *add_settings_row_at(lv_obj_t *page, int32_t x, int32_t y, int32_t w, lpui_settings_screen_t *ctx,
                                     lp_text_t title, lp_text_t sub)
{
    lv_obj_t *row = lpui_button(page, UI_BTN_ROW, w, 60, on_settings_row, ctx);
    lv_obj_set_pos(row, x, y);
    lv_obj_t *name = lpui_label_text(row, &lp_font_bold_16, UI_TEXT, title);
    lv_obj_set_pos(name, 16, 10);
    lv_obj_t *detail = sub != UI_NO_TEXT ? lpui_label_text(row, &lp_font_caption_12, UI_TEXT_2, sub)
                                           : lpui_label(row, &lp_font_caption_12, UI_TEXT_2, "");
    lv_obj_set_pos(detail, 16, 33);
    lv_obj_t *chevron = lpui_label(row, &lv_font_montserrat_16, UI_TEXT_2, LV_SYMBOL_RIGHT);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -16, 0);
    return detail;
}

/* A quarter of the last line: the title over a short caption cut to one line, with no chevron. Returns the
 * caption. */
static lv_obj_t *add_settings_tile(lv_obj_t *page, int32_t x, int32_t w, lpui_settings_screen_t *ctx, lp_text_t title)
{
    lv_obj_t *tile = lpui_button(page, UI_BTN_ROW, w, 60, on_settings_row, ctx);
    lv_obj_set_pos(tile, x, 386);
    lv_obj_t *name = lpui_label_text(tile, &lp_font_bold_16, UI_TEXT, title);
    lv_obj_set_pos(name, SETTINGS_TILE_PAD, 10);
    lv_obj_t *caption = lpui_label(tile, &lp_font_caption_12, UI_TEXT_2, "");
    lv_obj_set_width(caption, w - 2 * SETTINGS_TILE_PAD);
    lpui_label_dot(caption);
    lv_obj_set_pos(caption, SETTINGS_TILE_PAD, 33);
    return caption;
}

static lv_obj_t *add_settings_row(lv_obj_t *page, int32_t y, lpui_settings_screen_t *ctx, lp_text_t title,
                                  lp_text_t sub)
{
    return add_settings_row_at(page, 40, y, PAGE_W, ctx, title, sub);
}

/* Keeps About 12 px right of the Settings title, centered on it, as the language changes the title's width. */
static void on_settings_title_size(lv_event_t *e)
{
    lv_obj_t *title = lv_event_get_target_obj(e);
    lv_obj_align_to((lv_obj_t *)lv_event_get_user_data(e), title, LV_ALIGN_OUT_RIGHT_MID, 12, 0);
}

static void build_settings(lv_obj_t *page)
{
    lv_obj_t *title = lpui_page_title(page, LP_TEXT_PAGE_SETTINGS);
    /* About, beside the title, looks like Go to: 40x36 drawn, 60x56 to the touch, clear of Go to and Players. */
    lv_obj_t *about = lpui_button(page, UI_BTN_SECONDARY, 40, 36, on_settings_row, &s_settings_ctx[UI_SETTINGS_ABOUT]);
    lv_obj_set_style_radius(about, 12, 0);
    lv_obj_set_ext_click_area(about, 10);
    lv_obj_center(lpui_image(about, &lp_icon_info_22, UI_TEXT_2));
    lv_obj_add_event_cb(title, on_settings_title_size, LV_EVENT_SIZE_CHANGED, about);
    lv_obj_update_layout(title);
    lv_obj_align_to(about, title, LV_ALIGN_OUT_RIGHT_MID, 12, 0);
    lv_obj_t *colors_sub = add_settings_row(page, 114, &s_settings_ctx[UI_SETTINGS_PLAYERS], LP_TEXT_PLAYERS,
                                            LP_TEXT_NAMES_AND_COLORS);
    lv_obj_t *colors_row = lv_obj_get_parent(colors_sub);
    for (int i = 0; i < LP_MAX_PLAYERS; i++) {
        lv_obj_t *swatch = lpui_box(colors_row, 18, 18);
        lv_obj_set_style_radius(swatch, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
        lv_obj_align(swatch, LV_ALIGN_RIGHT_MID, -40 - (LP_MAX_PLAYERS - 1 - i) * 26, 0);
        s_color_swatches[i] = swatch;
    }
    s_table_sub = add_settings_row(page, 182, &s_settings_ctx[UI_SETTINGS_TABLE], LP_TEXT_TABLE, UI_NO_TEXT);
    add_settings_row(page, 250, &s_settings_ctx[UI_SETTINGS_RULES], LP_TEXT_GAME_RULES, LP_TEXT_GAME_RULES_SUB);
    s_display_sub = add_settings_row(page, 318, &s_settings_ctx[UI_SETTINGS_DISPLAY], LP_TEXT_DISPLAY, UI_NO_TEXT);
    /* Four tiles on the last line: a sixth full row would not fit above the page hint. */
    const int32_t quarter = (PAGE_W - 3 * SETTINGS_PAIR_GAP) / 4;
    const int32_t step = quarter + SETTINGS_PAIR_GAP;
    lpui_card_set_status_label(
        add_settings_tile(page, 40, quarter, &s_settings_ctx[UI_SETTINGS_CARD], LP_TEXT_MICROSD_TILE));
    lpui_wifi_set_status_label(
        add_settings_tile(page, 40 + step, quarter, &s_settings_ctx[UI_SETTINGS_WIFI], LP_TEXT_WIFI));
    lpui_remote_set_status_label(
        add_settings_tile(page, 40 + 2 * step, quarter, &s_settings_ctx[UI_SETTINGS_REMOTE], LP_TEXT_REMOTE));
    lpui_battery_set_status_label(
        add_settings_tile(page, 40 + 3 * step, quarter, &s_settings_ctx[UI_SETTINGS_BATTERY], LP_TEXT_BATTERY));
}

/* ---------- Public ---------- */

void lpui_menu_refresh(void)
{
    refresh_play();
    lpui_records_refresh();

    for (int group = 0; group < 2; group++) {
        const uint8_t players = s_layout_ctx[group][0].players;
        for (int l = 0; l < LP_LAYOUT_COUNT; l++) {
            lv_obj_set_state(s_layout_cards[group][l], LV_STATE_CHECKED,
                             lp_settings_layout(lpui_state.settings, players) == (lp_layout_t)l);
            const thumb_t *thumb = &s_thumbs[group][l];
            for (uint8_t i = 0; i < thumb->count; i++) {
                lv_obj_set_style_bg_color(thumb->cells[i], lpui_seat_color(thumb->seats[i]), 0);
            }
        }
    }

    for (uint8_t i = 0; i < LP_MAX_PLAYERS; i++) {
        lv_obj_set_style_bg_color(s_color_swatches[i], lpui_seat_color(i), 0);
    }
    const lp_settings_t *settings = lpui_state.settings;
    const char *on = lpui_text(LP_TEXT_ON);
    const char *off = lpui_text(LP_TEXT_OFF);
    lv_label_set_text_fmt(s_table_sub, lpui_text(LP_TEXT_TABLE_SUB), (unsigned)settings->hold_step,
                          lp_settings_rule(settings, LP_RULE_TURN_COUNTER) ? on : off,
                          lp_settings_rule(settings, LP_RULE_TURN_TIMER) ? on : off);
    if (settings->sleep_minutes == 0) {
        lv_label_set_text_fmt(s_display_sub, lpui_text(LP_TEXT_DISPLAY_SUB_NO_SLEEP), (unsigned)settings->brightness);
    } else {
        lv_label_set_text_fmt(s_display_sub, lpui_text(LP_TEXT_DISPLAY_SUB), (unsigned)settings->brightness,
                              (unsigned)settings->sleep_minutes);
    }
}

void lpui_menu_close_goto(void)
{
    if (s_goto != NULL) {
        lv_obj_add_flag(s_goto, LV_OBJ_FLAG_HIDDEN);
    }
}

void lpui_menu_retext(void)
{
    retext_hints();
    lpui_menu_refresh();
}

lv_obj_t *lpui_menu_screen(void)
{
    return s_screen;
}

void lpui_menu_create(void)
{
    s_screen = lpui_screen_create();

    s_pager = lpui_box(s_screen, LP_SCREEN_W, LP_SCREEN_H);
    lv_obj_add_flag(s_pager, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ONE);
    lv_obj_set_scroll_dir(s_pager, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(s_pager, LV_SCROLL_SNAP_START);
    lv_obj_set_scrollbar_mode(s_pager, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(s_pager, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_event_cb(s_pager, on_scroll_end, LV_EVENT_SCROLL_END, NULL);

    lv_obj_t *pages[PAGE_COUNT];
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        pages[i] = lpui_box(s_pager, LP_SCREEN_W, LP_SCREEN_H);
        lv_obj_add_flag(pages[i], LV_OBJ_FLAG_SNAPPABLE);
    }
    build_play(pages[PAGE_PLAY]);
    lpui_page_title(pages[PAGE_DICE], LP_TEXT_DICE);
    lpui_dice_create(pages[PAGE_DICE], 114, 0);
    lpui_page_title(pages[PAGE_COIN], LP_TEXT_COIN);
    lpui_coin_create(pages[PAGE_COIN], 114, 0);
    build_layout(pages[PAGE_LAYOUT]);
    lpui_records_page_create(pages[PAGE_RECORDS]);
    build_settings(pages[PAGE_SETTINGS]);
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        add_hints(pages[i], i);
    }
    retext_hints();

    /* The status line sits on the menu screen, not a page, so it stays still while the pages scroll. */
    lpui_brand_line(s_screen);
    lv_obj_t *battery = lpui_battery_indicator(s_screen);
    if (battery != NULL) {
        lv_obj_align(battery, LV_ALIGN_TOP_RIGHT, -92, 38);
    }

    lv_obj_t *dots = lpui_box(s_screen, 6, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(dots, 8, 0);
    lv_obj_align(dots, LV_ALIGN_RIGHT_MID, -14, 0);
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        s_dots[i] = lpui_box(dots, 6, 6);
        lpui_fill(s_dots[i], UI_LINE, LV_OPA_COVER, 3);
    }
    update_dots(PAGE_PLAY);
    /* Last, so its overlay covers the pager, the status line and the dots. */
    build_goto();
}
