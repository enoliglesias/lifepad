#include "ui_internal.h"

#define PAGE_COUNT 6
#define PAGE_W 400
#define RESUME_SHIFT 54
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

static const char *const k_page_names[PAGE_COUNT] = {"Play", "Dice", "Coin", "Layout", "Records", "Settings"};

static lv_obj_t *s_screen;
static lv_obj_t *s_pager;
static lv_obj_t *s_dots[PAGE_COUNT];

static lv_obj_t *s_eyebrow;
static lv_obj_t *s_title;
static lv_obj_t *s_resume;
static lv_obj_t *s_resume_sub;
static lv_obj_t *s_resume_title;
static lv_obj_t *s_resume_go;
static lv_obj_t *s_format_label;
static lv_obj_t *s_format_cards[2];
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
    UI_SETTINGS_PLAYERS, UI_SETTINGS_TABLE, UI_SETTINGS_RULES, UI_SETTINGS_DISPLAY, UI_SETTINGS_ABOUT,
};

static lp_format_t s_choice_format = LP_FORMAT_COMMANDER;
static uint8_t s_choice_players = 4;

static const char *format_name(lp_format_t format)
{
    return format == LP_FORMAT_STANDARD ? "Standard" : "Commander";
}

/* ---------- Pager ---------- */

static void update_dots(uint8_t page)
{
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        lv_obj_set_height(s_dots[i], i == page ? 22 : 6);
        lv_obj_set_style_bg_color(s_dots[i], lv_color_hex(i == page ? UI_ACCENT : UI_LINE), 0);
    }
}

static void on_scroll_end(lv_event_t *e)
{
    (void)e;
    const int32_t y = lv_obj_get_scroll_y(s_pager);
    update_dots((uint8_t)LV_CLAMP(0, (y + LP_SCREEN_H / 2) / LP_SCREEN_H, PAGE_COUNT - 1));
}

static void on_hint(lv_event_t *e)
{
    const uint8_t page = *(const uint8_t *)lv_event_get_user_data(e);
    lv_obj_scroll_to_y(s_pager, (int32_t)page * LP_SCREEN_H, LV_ANIM_ON);
}

static void add_hints(lv_obj_t *page, uint8_t index)
{
    static char texts[PAGE_COUNT][2][24];
    if (index > 0) {
        lv_snprintf(texts[index][0], sizeof texts[index][0], LV_SYMBOL_UP " %s", k_page_names[index - 1]);
        lv_obj_t *up = lpui_label(page, &lv_font_montserrat_12, UI_TEXT_2, texts[index][0]);
        lv_obj_align(up, LV_ALIGN_TOP_MID, 0, 10);
        lv_obj_add_flag(up, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(up, 16);
        lv_obj_add_event_cb(up, on_hint, LV_EVENT_CLICKED, &s_page_ctx[index - 1]);
    }
    if (index < PAGE_COUNT - 1) {
        lv_snprintf(texts[index][1], sizeof texts[index][1], "%s " LV_SYMBOL_DOWN, k_page_names[index + 1]);
        lv_obj_t *down = lpui_label(page, &lv_font_montserrat_12, UI_TEXT_2, texts[index][1]);
        lv_obj_align(down, LV_ALIGN_BOTTOM_MID, 0, -10);
        lv_obj_add_flag(down, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(down, 16);
        lv_obj_add_event_cb(down, on_hint, LV_EVENT_CLICKED, &s_page_ctx[index + 1]);
    }
}

static lv_obj_t *add_label_at(lv_obj_t *parent, const char *text, int32_t x, int32_t y)
{
    lv_obj_t *label = lpui_label(parent, &lp_font_bold_14, UI_TEXT_2, text);
    lv_obj_set_pos(label, x, y);
    return label;
}

/* ---------- Play ---------- */

static void refresh_play(void)
{
    const bool resume = lpui_state.in_game;
    const int32_t shift = resume ? RESUME_SHIFT : 0;

    if (resume) {
        lv_obj_add_flag(s_eyebrow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_resume, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(s_title, 40);
        const lp_stats_t *stats = lpui_state.stats;
        if (stats->ended) {
            char name[UI_SEAT_LABEL_SIZE];
            char time[UI_DURATION_SIZE];
            char result[UI_SEAT_LABEL_SIZE + 8];
            const lp_match_t *match = lpui_state.match;
            const uint8_t match_winner = lp_match_winner(match);
            lv_label_set_text(s_resume_title, "Last game");
            lv_label_set_text(s_resume_go, "Summary");
            if (match_winner != LP_NO_PLAYER) {
                lv_label_set_text_fmt(s_resume_sub, "%s won the match %u-%u \xC2\xB7 %s",
                                      lpui_seat_label(match_winner, name), (unsigned)lp_match_wins(match, match_winner),
                                      (unsigned)lp_match_wins(match, lp_match_opponent(match_winner)),
                                      lpui_format_duration(stats->game_ms, time));
            } else {
                if (stats->winner == LP_NO_PLAYER) {
                    lv_snprintf(result, sizeof result, "No winner");
                } else {
                    lv_snprintf(result, sizeof result, "%s won", lpui_seat_label(stats->winner, name));
                }
                lv_label_set_text_fmt(s_resume_sub, "%s \xC2\xB7 %s \xC2\xB7 %s", result,
                                      format_name(lpui_state.format), lpui_format_duration(stats->game_ms, time));
            }
        } else {
            lv_label_set_text(s_resume_title, "Resume game");
            lv_label_set_text(s_resume_go, "Resume");
            if (lp_match_on(lpui_state.match)) {
                lv_label_set_text_fmt(s_resume_sub, "Best of 3 \xC2\xB7 game %u \xC2\xB7 turn %u",
                                      (unsigned)lp_match_game(lpui_state.match),
                                      (unsigned)lp_game_turn(lpui_state.game));
            } else {
                lv_label_set_text_fmt(s_resume_sub, "%s \xC2\xB7 %u players \xC2\xB7 turn %u",
                                      format_name(lpui_state.format), (unsigned)lp_game_players(lpui_state.game),
                                      (unsigned)lp_game_turn(lpui_state.game));
            }
        }
    } else {
        lv_obj_remove_flag(s_eyebrow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_resume, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(s_title, 56);
    }
    lv_obj_set_y(s_format_label, 112 + shift);
    for (int i = 0; i < 2; i++) {
        lv_obj_set_y(s_format_cards[i], 134 + shift);
        lv_obj_set_state(s_format_cards[i], LV_STATE_CHECKED, s_format_ctx[i] == s_choice_format);
    }
    lv_obj_set_y(s_players_label, 226 + shift);

    const uint8_t min = lp_format_min_players(s_choice_format);
    const uint8_t max = lp_format_max_players(s_choice_format);
    for (int i = 0; i < LP_MAX_PLAYERS - 1; i++) {
        const uint8_t n = s_players_ctx[i];
        lv_obj_set_y(s_player_circles[i], 248 + shift);
        lv_obj_set_state(s_player_circles[i], LV_STATE_DISABLED, n < min || n > max);
        lv_obj_set_state(s_player_circles[i], LV_STATE_CHECKED, n == s_choice_players);
    }
    lv_obj_set_y(s_match_card, 248 + shift);
    lpui_set_flag(s_match_card, LV_OBJ_FLAG_HIDDEN, s_choice_format != LP_FORMAT_STANDARD);
    lv_obj_set_state(s_match_switch, LV_STATE_CHECKED, lpui_state.settings->match_play);
    lv_obj_set_y(s_start, 332 + shift);
    lv_label_set_text(s_start_label, resume ? "Start new game" : "Start game");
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
    s_eyebrow = lpui_brand_eyebrow(page);
    s_title = lpui_label(page, &lp_font_title_34, UI_TEXT, "Play");
    lv_obj_set_pos(s_title, 40, 56);

    s_resume = lpui_button(page, UI_BTN_SECONDARY, PAGE_W, 60, on_resume, NULL);
    lv_obj_set_pos(s_resume, 40, 94);
    s_resume_title = lpui_label(s_resume, &lp_font_bold_16, UI_TEXT, "Resume game");
    lv_obj_set_pos(s_resume_title, 16, 10);
    s_resume_sub = lpui_label(s_resume, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_resume_sub, 16, 32);
    lv_obj_t *go = lpui_box(s_resume, LV_SIZE_CONTENT, 36);
    lpui_fill(go, UI_ACCENT, LV_OPA_COVER, 12);
    lv_obj_set_style_pad_hor(go, 14, 0);
    lv_obj_align(go, LV_ALIGN_RIGHT_MID, -12, 0);
    s_resume_go = lpui_label(go, &lp_font_bold_14, UI_ON_ACCENT, "Resume");
    lv_obj_center(s_resume_go);

    s_format_label = add_label_at(page, "Format", 40, 112);
    for (int i = 0; i < 2; i++) {
        const lp_format_t format = s_format_ctx[i];
        lv_obj_t *card = lpui_button(page, UI_BTN_CARD, 194, 76, on_format, &s_format_ctx[i]);
        lv_obj_set_pos(card, 40 + i * 206, 134);
        lv_obj_t *name = lpui_label(card, &lp_font_bold_18, UI_TEXT, format_name(format));
        lv_obj_set_pos(name, 14, 12);
        lv_obj_t *sub = lpui_label(card, &lp_font_bold_14, UI_TEXT_2, "");
        const unsigned min = lp_format_min_players(format);
        const unsigned max = lp_format_max_players(format);
        if (min == max) {
            lv_label_set_text_fmt(sub, "%d life \xC2\xB7 %u players", lp_format_starting_life(format), min);
        } else {
            lv_label_set_text_fmt(sub, "%d life \xC2\xB7 %u-%u players", lp_format_starting_life(format), min, max);
        }
        lv_obj_set_pos(sub, 14, 42);
        s_format_cards[i] = card;
    }

    s_players_label = add_label_at(page, "Players", 40, 226);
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
    lv_obj_t *match_title = lpui_label(s_match_card, &lp_font_bold_16, UI_TEXT, "Best of 3");
    lv_obj_set_pos(match_title, 12, 11);
    lv_obj_t *match_sub = lpui_label(s_match_card, &lv_font_montserrat_12, UI_TEXT_2, "Match play");
    lv_obj_set_pos(match_sub, 12, 33);
    s_match_switch = lpui_switch(s_match_card, false);
    lv_obj_align(s_match_switch, LV_ALIGN_RIGHT_MID, -10, 0);

    s_start = lpui_button(page, UI_BTN_PRIMARY, PAGE_W, 60, on_start, NULL);
    lv_obj_set_pos(s_start, 40, 332);
    s_start_label = lpui_button_text(s_start, &lp_font_bold_18, "Start game");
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
    static const char *const k_names[LP_LAYOUT_COUNT][2] = {{"Face to face", "Around"}, {"Same side", "Same side"}};
    static const char *const k_subs[LP_LAYOUT_COUNT][2] = {{"Across the table", "Top row flipped"},
                                                           {"Side by side", "All upright"}};
    lpui_page_header(page, "TABLE", "Layout");
    add_label_at(page, "2 players", 40, 112);
    add_label_at(page, "3-4 players", 40, 256);
    for (int group = 0; group < 2; group++) {
        for (int l = 0; l < LP_LAYOUT_COUNT; l++) {
            layout_choice_t *ctx = &s_layout_ctx[group][l];
            lv_obj_t *card = lpui_button(page, UI_BTN_CARD, 194, 100, on_layout, ctx);
            lv_obj_set_pos(card, 40 + l * 206, group == 0 ? 134 : 278);
            add_thumb(card, &s_thumbs[group][l], ctx->players, ctx->layout);
            lv_obj_t *name = lpui_label(card, &lp_font_bold_16, UI_TEXT, k_names[l][group]);
            lv_obj_set_width(name, 96);
            lv_label_set_long_mode(name, LV_LABEL_LONG_WRAP);
            lv_obj_set_pos(name, 86, group == 0 && l == 0 ? 14 : 24);
            lv_obj_t *sub = lpui_label(card, &lp_font_bold_14, UI_TEXT_2, k_subs[l][group]);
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

static lv_obj_t *add_settings_row(lv_obj_t *page, int32_t y, lpui_settings_screen_t *ctx, const char *title,
                                  const char *sub)
{
    lv_obj_t *row = lpui_button(page, UI_BTN_ROW, PAGE_W, 60, on_settings_row, ctx);
    lv_obj_set_pos(row, 40, y);
    lv_obj_t *name = lpui_label(row, &lp_font_bold_16, UI_TEXT, title);
    lv_obj_set_pos(name, 16, 10);
    lv_obj_t *detail = lpui_label(row, &lv_font_montserrat_12, UI_TEXT_2, sub);
    lv_obj_set_pos(detail, 16, 33);
    lv_obj_t *chevron = lpui_label(row, &lv_font_montserrat_16, UI_TEXT_2, LV_SYMBOL_RIGHT);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -16, 0);
    return detail;
}

static void build_settings(lv_obj_t *page)
{
    lpui_brand_eyebrow(page);
    lv_obj_t *title = lpui_label(page, &lp_font_title_34, UI_TEXT, "Settings");
    lv_obj_set_pos(title, 40, 56);
    lv_obj_t *colors_sub = add_settings_row(page, 114, &s_settings_ctx[UI_SETTINGS_PLAYERS], "Players",
                                            "Names and colors per seat");
    lv_obj_t *colors_row = lv_obj_get_parent(colors_sub);
    for (int i = 0; i < LP_MAX_PLAYERS; i++) {
        lv_obj_t *swatch = lpui_box(colors_row, 18, 18);
        lv_obj_set_style_radius(swatch, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
        lv_obj_align(swatch, LV_ALIGN_RIGHT_MID, -40 - (LP_MAX_PLAYERS - 1 - i) * 26, 0);
        s_color_swatches[i] = swatch;
    }
    s_table_sub = add_settings_row(page, 182, &s_settings_ctx[UI_SETTINGS_TABLE], "Table", "");
    add_settings_row(page, 250, &s_settings_ctx[UI_SETTINGS_RULES], "Game rules", "Poison, commander damage, Monarch");
    s_display_sub = add_settings_row(page, 318, &s_settings_ctx[UI_SETTINGS_DISPLAY], "Display", "");
    add_settings_row(page, 386, &s_settings_ctx[UI_SETTINGS_ABOUT], "About", "Version, license, credits");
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
    lv_label_set_text_fmt(s_table_sub, "Hold step %u, turn counter %s, timer %s", (unsigned)settings->hold_step,
                          lp_settings_rule(settings, LP_RULE_TURN_COUNTER) ? "on" : "off",
                          lp_settings_rule(settings, LP_RULE_TURN_TIMER) ? "on" : "off");
    if (settings->sleep_minutes == 0) {
        lv_label_set_text_fmt(s_display_sub, "Brightness %u %%, never sleeps", (unsigned)settings->brightness);
    } else {
        lv_label_set_text_fmt(s_display_sub, "Brightness %u %%, sleep after %u min", (unsigned)settings->brightness,
                              (unsigned)settings->sleep_minutes);
    }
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
    lpui_page_header(pages[PAGE_DICE], "TOOLS", "Dice");
    lpui_dice_create(pages[PAGE_DICE], 114, 0);
    lpui_page_header(pages[PAGE_COIN], "TOOLS", "Coin");
    lpui_coin_create(pages[PAGE_COIN], 114, 0);
    build_layout(pages[PAGE_LAYOUT]);
    lpui_records_page_create(pages[PAGE_RECORDS]);
    build_settings(pages[PAGE_SETTINGS]);
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        add_hints(pages[i], i);
    }

    /* On the menu screen, not a page, so it stays still while the pages scroll; on the eyebrow line. */
    lv_obj_t *battery = lpui_battery_indicator(s_screen);
    if (battery != NULL) {
        lv_obj_align(battery, LV_ALIGN_TOP_RIGHT, -40, 38);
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
}
