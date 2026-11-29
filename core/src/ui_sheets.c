#include "ui_internal.h"

#define GAME_SHEET 432
#define COUNTERS_SHEET 456
#define DONE_W 104
#define RESTART_ARM_MS 3000
#define OPPONENTS (LP_MAX_PLAYERS - 1)
#define SUMMARY_TOP 100
#define SUMMARY_ROW_H 58
#define DETAIL_TOP 70
#define DETAIL_ROW_H 30
#define DETAIL_ROWS 10
#define CARD_W 360
#define CARD_H 240
/* 12 in use: room for a few more before one would no longer close with the others. */
#define MAX_SHEETS 16
#define TILE_W 92
#define TILE_STEP (TILE_W + 8)

typedef enum {
    ACT_ROTATE,
    ACT_TURN_DOWN,
    ACT_TURN_UP,
    ACT_DICE,
    ACT_COIN,
    ACT_FIRST,
    ACT_MONARCH,
    ACT_RESTART,
    ACT_MENU,
    ACT_RESUME,
    ACT_SUMMARY,
    ACT_GROUP,
    ACT_HISTORY,
    ACT_SUM_ROTATE,
    ACT_SUM_LEFT,  /* End game while playing, Main menu after the end */
    ACT_SUM_RIGHT, /* Back while playing; Rematch, Next game or New match after the end */
    ACT_DETAIL_BACK,
    ACT_DETAIL_LEAVE,
    ACT_DETAIL_WINNER,
    ACT_CARD_KEEP,
    ACT_CARD_END,
    ACT_COUNT
} action_t;

/* Rows of the counters sheet that are not a commander damage row (0..OPPONENTS-1). */
enum {
    COUNTER_TAX = -2,
    COUNTER_POISON = -1,
};

typedef struct {
    int8_t row; /* COUNTER_TAX, COUNTER_POISON or a commander damage row */
    int8_t sign;
} counter_ctx_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *dot;
    lv_obj_t *name;
    lv_obj_t *value;
    uint8_t source;
} counter_row_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *dot;
    lv_obj_t *name;
    lv_obj_t *tag;
    lv_obj_t *life;
    lv_obj_t *time;
    lv_obj_t *turns;
} summary_row_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *key;
    lv_obj_t *value;
} detail_row_t;

static lv_obj_t *s_scrim;
/* Every sheet made with lpui_sheet_add, so closing hides them all. */
static lv_obj_t *s_sheets[MAX_SHEETS];
static uint8_t s_sheet_count;
/* Set while a sheet must be closed with its own buttons (winner card, anything after the end). */
static bool s_scrim_locked;

static lv_obj_t *s_summary_sheet;
static lv_obj_t *s_sum_head;
static lv_obj_t *s_sum_state;
static summary_row_t s_sum_rows[LP_MAX_PLAYERS];
static lv_obj_t *s_sum_left_label;
static lv_obj_t *s_sum_right_label;
static int32_t s_sum_rotation;

static lv_obj_t *s_detail_sheet;
static lv_obj_t *s_detail_dot;
static lv_obj_t *s_detail_title;
static detail_row_t s_detail_rows[DETAIL_ROWS];
static lv_obj_t *s_detail_back;
static lv_obj_t *s_detail_leave;
static lv_obj_t *s_detail_winner;
static uint8_t s_detail_count;
static uint8_t s_detail_seat;

static lv_obj_t *s_card;
static lv_obj_t *s_card_title;
static lv_obj_t *s_card_sub;
static uint8_t s_card_winner;
/* The winner card shows once per decision; it resets when the game stops being decided. */
static bool s_decided_shown;
static lv_obj_t *s_game_sheet;
static lv_obj_t *s_turn_value;
static lv_obj_t *s_monarch_tile;
static lv_obj_t *s_restart_tile;
static lv_obj_t *s_restart_label;
static lv_timer_t *s_restart_timer;
static bool s_restart_armed;
static int32_t s_rotation;

static lv_obj_t *s_counters_sheet;
static lv_obj_t *s_counters_dot;
static lv_obj_t *s_counters_title;
static lv_obj_t *s_damage_header;
static counter_row_t s_tax_row;
static counter_row_t s_poison_row;
static counter_row_t s_damage_rows[OPPONENTS];
static uint8_t s_counter_seat;
/* The row tapped last since the counters sheet opened, or COUNTER_NO_ROW. */
#define COUNTER_NO_ROW INT8_MIN
static int8_t s_counter_last_row = COUNTER_NO_ROW;

/* LVGL keeps user_data pointers, so every context is static. */
static action_t s_action_ctx[ACT_COUNT];
static counter_ctx_t s_poison_ctx[2] = {{COUNTER_POISON, -1}, {COUNTER_POISON, 1}};
static counter_ctx_t s_tax_ctx[2] = {{COUNTER_TAX, -1}, {COUNTER_TAX, 1}};
static counter_ctx_t s_damage_ctx[OPPONENTS][2];
static uint8_t s_sum_row_ctx[LP_MAX_PLAYERS];

/* ---------- Shared ---------- */

static void set_restart_armed(bool armed)
{
    s_restart_armed = armed;
    lv_obj_set_style_bg_color(s_restart_tile, lv_color_hex(armed ? UI_DANGER : UI_SURFACE_2), 0);
    lv_obj_set_style_text_color(s_restart_tile, lv_color_hex(armed ? UI_ON_DANGER : UI_TEXT), 0);
    lpui_set_text(s_restart_label, armed ? LP_TEXT_TAP_AGAIN : LP_TEXT_RESTART);
    if (armed) {
        lv_timer_reset(s_restart_timer);
        lv_timer_resume(s_restart_timer);
    } else {
        lv_timer_pause(s_restart_timer);
    }
}

bool lpui_sheets_open(void)
{
    return s_scrim != NULL && !lv_obj_has_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
}

void lpui_sheets_close(void)
{
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    for (uint8_t i = 0; i < s_sheet_count; i++) {
        lv_obj_add_flag(s_sheets[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_flag(s_card, LV_OBJ_FLAG_HIDDEN);
    s_scrim_locked = false;
    set_restart_armed(false);
    lpui_leave_sheet_disarm();
}

static void on_scrim(lv_event_t *e)
{
    (void)e;
    if (!s_scrim_locked) {
        lpui_sheets_close();
    }
}

static void on_restart_timeout(lv_timer_t *timer)
{
    (void)timer;
    set_restart_armed(false);
}

/* ---------- Game menu ---------- */

static void refresh_game_sheet(void)
{
    lv_label_set_text_fmt(s_turn_value, "%u", (unsigned)lp_game_turn(lpui_state.game));
    lpui_set_flag(s_monarch_tile, LV_OBJ_FLAG_HIDDEN, !lp_settings_rule(lpui_state.settings, LP_RULE_MONARCH));
}

static void on_action(lv_event_t *e)
{
    lp_game_t *g = lpui_state.game;
    switch (*(const action_t *)lv_event_get_user_data(e)) {
    case ACT_ROTATE:
        s_rotation = (s_rotation + 900) % 3600;
        lv_obj_set_style_transform_rotation(s_game_sheet, s_rotation, 0);
        break;
    case ACT_TURN_DOWN:
        lp_game_set_turn(g, (uint16_t)(lp_game_turn(g) - 1));
        refresh_game_sheet();
        lpui_table_refresh();
        break;
    case ACT_TURN_UP:
        lp_game_set_turn(g, (uint16_t)(lp_game_turn(g) + 1));
        refresh_game_sheet();
        lpui_table_refresh();
        break;
    case ACT_DICE:
        lpui_open_tool(UI_TOOL_DICE);
        break;
    case ACT_COIN:
        lpui_open_tool(UI_TOOL_COIN);
        break;
    case ACT_FIRST: {
        /* Pick among the players still in; if everyone is out, among all of them. */
        uint8_t candidates[LP_MAX_PLAYERS];
        uint8_t count = 0;
        for (uint8_t seat = 0; seat < lp_game_players(g); seat++) {
            if (!lp_game_is_out(g, seat)) {
                candidates[count++] = seat;
            }
        }
        if (count == 0) {
            for (uint8_t seat = 0; seat < lp_game_players(g); seat++) {
                candidates[count++] = seat;
            }
        }
        if (count == 0) {
            break;
        }
        const uint8_t seat = candidates[lp_rng_below(&lpui_state.rng, count)];
        lp_history_set_first_player(lpui_state.history, g, seat);
        lpui_table_end_take_back();
        lpui_table_restart_clock();
        lpui_sheets_close();
        lpui_table_refresh();
        lpui_table_flash(seat);
        lpui_play_sound(LP_SOUND_TURN);
        break;
    }
    case ACT_MONARCH:
        lpui_sheets_close();
        lpui_table_start_pick(UI_PICK_MONARCH);
        break;
    case ACT_SUMMARY:
        lpui_sheet_open_summary();
        break;
    case ACT_GROUP:
        lpui_sheet_open_group(s_rotation);
        break;
    case ACT_HISTORY:
        lpui_sheet_open_history(s_rotation);
        break;
    case ACT_RESTART:
        if (!s_restart_armed) {
            set_restart_armed(true);
            break;
        }
        lp_game_restart(g);
        lp_stats_reset(lpui_state.stats, g);
        lp_history_clear(lpui_state.history);
        lpui_sheets_reset_game();
        lpui_sheets_close();
        lpui_table_clear_reminders();
        lpui_table_reset_tallies();
        break;
    case ACT_MENU:
        lpui_show_menu();
        break;
    case ACT_RESUME:
    default:
        lpui_sheets_close();
        break;
    }
}

static lv_obj_t *add_tile(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, action_t action,
                          const lv_image_dsc_t *icon, lp_text_t text)
{
    lv_obj_t *tile = lpui_button(parent, UI_BTN_TILE, w, 84, on_action, &s_action_ctx[action]);
    lv_obj_set_pos(tile, x, y);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(tile, 6, 0);
    if (icon != NULL) {
        lpui_image(tile, icon, UI_TEXT);
    } else {
        lv_obj_t *symbol = lv_label_create(tile);
        lv_obj_set_style_text_font(symbol, &lv_font_montserrat_18, 0);
        lv_label_set_text(symbol, LV_SYMBOL_REFRESH);
    }
    lv_obj_t *label = lv_label_create(tile);
    lv_obj_set_style_text_font(label, &lp_font_bold_14, 0);
    /* Four tiles to a row: a long label such as "First player" wraps to a second line. */
    lv_obj_set_width(label, w - 8);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lpui_set_text(label, text);
    return tile;
}

lv_obj_t *lpui_sheet_add_step(lv_obj_t *parent, int32_t x, int32_t y, bool plus, lv_event_cb_t cb, void *ctx)
{
    lv_obj_t *btn = lpui_button(parent, UI_BTN_CIRCLE, 56, 56, cb, ctx);
    lv_obj_set_pos(btn, x, y);
    lv_obj_t *h = lpui_bar(btn, 18, 3);
    lv_obj_center(h);
    if (plus) {
        lv_obj_t *v = lpui_bar(btn, 3, 18);
        lv_obj_center(v);
    }
    return btn;
}

lv_obj_t *lpui_sheet_add(int32_t size)
{
    lv_obj_t *sheet = lpui_box(lv_layer_top(), size, size);
    lpui_fill(sheet, UI_SURFACE, LV_OPA_COVER, 22);
    lv_obj_set_style_border_width(sheet, 1, 0);
    lv_obj_set_style_border_color(sheet, lv_color_hex(UI_LINE), 0);
    lv_obj_set_style_transform_pivot_x(sheet, size / 2, 0);
    lv_obj_set_style_transform_pivot_y(sheet, size / 2, 0);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(sheet);
    if (s_sheet_count < MAX_SHEETS) {
        s_sheets[s_sheet_count++] = sheet;
    } else {
        LV_LOG_WARN("more than MAX_SHEETS sheets: this one will not close with the others");
    }
    return sheet;
}

static void build_game_sheet(void)
{
    s_game_sheet = lpui_sheet_add(GAME_SHEET);
    lv_obj_t *title = lpui_label_text(s_game_sheet, &lp_font_bold_18, UI_TEXT, LP_TEXT_GAME);
    lv_obj_set_pos(title, 20, 28);
    lv_obj_t *rotate = lpui_button(s_game_sheet, UI_BTN_TILE, 48, 48, on_action, &s_action_ctx[ACT_ROTATE]);
    lv_obj_set_pos(rotate, GAME_SHEET - 20 - 48, 16);
    lpui_button_text(rotate, &lv_font_montserrat_18, LV_SYMBOL_REFRESH);
    /* Left of the rotate button, centered on it, so it turns with the menu. */
    lv_obj_t *battery = lpui_battery_indicator(s_game_sheet);
    if (battery != NULL) {
        lv_obj_align(battery, LV_ALIGN_TOP_RIGHT, -(20 + 48 + 14), 31);
    }

    lv_obj_t *turn = lpui_label_text(s_game_sheet, &lp_font_bold_16, UI_TEXT, LP_TEXT_TURN);
    lv_obj_set_pos(turn, 20, 94);
    lpui_sheet_add_step(s_game_sheet, 252, 76, false, on_action, &s_action_ctx[ACT_TURN_DOWN]);
    s_turn_value = lpui_label(s_game_sheet, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(s_turn_value, 44);
    lv_obj_set_style_text_align(s_turn_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_turn_value, 308, 88);
    lpui_sheet_add_step(s_game_sheet, 356, 76, true, on_action, &s_action_ctx[ACT_TURN_UP]);

    add_tile(s_game_sheet, 20, 148, TILE_W, ACT_DICE, &lp_icon_dice_24, LP_TEXT_DICE);
    add_tile(s_game_sheet, 20 + TILE_STEP, 148, TILE_W, ACT_COIN, &lp_icon_coin_24, LP_TEXT_COIN);
    add_tile(s_game_sheet, 20 + 2 * TILE_STEP, 148, TILE_W, ACT_FIRST, &lp_icon_flag_24, LP_TEXT_FIRST_PLAYER);
    s_monarch_tile = add_tile(s_game_sheet, 20 + 3 * TILE_STEP, 148, TILE_W, ACT_MONARCH, &lp_icon_crown_24, LP_TEXT_MONARCH);
    add_tile(s_game_sheet, 20, 242, TILE_W, ACT_GROUP, &lp_icon_drain_24, LP_TEXT_DRAIN);
    add_tile(s_game_sheet, 20 + TILE_STEP, 242, TILE_W, ACT_HISTORY, &lp_icon_history_24, LP_TEXT_HISTORY);
    add_tile(s_game_sheet, 20 + 2 * TILE_STEP, 242, TILE_W, ACT_SUMMARY, &lp_icon_summary_24, LP_TEXT_SUMMARY);
    s_restart_tile = add_tile(s_game_sheet, 20 + 3 * TILE_STEP, 242, TILE_W, ACT_RESTART, NULL, LP_TEXT_RESTART);
    s_restart_label = lv_obj_get_child(s_restart_tile, 1);

    lv_obj_t *menu = lpui_button(s_game_sheet, UI_BTN_SECONDARY, 191, 60, on_action, &s_action_ctx[ACT_MENU]);
    lv_obj_set_pos(menu, 20, 352);
    lpui_button_text_id(menu, &lp_font_bold_16, LP_TEXT_MAIN_MENU);
    lv_obj_t *resume = lpui_button(s_game_sheet, UI_BTN_PRIMARY, 191, 60, on_action, &s_action_ctx[ACT_RESUME]);
    lv_obj_set_pos(resume, 221, 352);
    lpui_button_text_id(resume, &lp_font_bold_18, LP_TEXT_RESUME);

    s_restart_timer = lv_timer_create(on_restart_timeout, RESTART_ARM_MS, NULL);
    lv_timer_pause(s_restart_timer);
}

void lpui_sheet_open_game(void)
{
    s_rotation = 0;
    lpui_sheet_back_to_game();
}

void lpui_sheet_back_to_game(void)
{
    lv_obj_set_style_transform_rotation(s_game_sheet, s_rotation, 0);
    refresh_game_sheet();
    lpui_sheet_show(s_game_sheet, false);
}

/* ---------- Counters ---------- */

static void refresh_counters(void)
{
    const lp_game_t *g = lpui_state.game;
    const uint8_t seat = s_counter_seat;
    lv_label_set_text_fmt(s_tax_row.value, "%u", lp_game_commander_tax(g, seat));
    lv_label_set_text_fmt(s_poison_row.value, "%u", (unsigned)lp_game_poison(g, seat));
    for (int i = 0; i < OPPONENTS; i++) {
        const counter_row_t *row = &s_damage_rows[i];
        const uint8_t taken = lp_game_commander_damage(g, seat, row->source);
        lv_label_set_text_fmt(row->value, "%u", (unsigned)taken);
        lv_obj_set_style_text_color(row->value,
                                    lv_color_hex(taken >= LP_COMMANDER_DAMAGE_LETHAL ? UI_LOSS : UI_TEXT), 0);
    }
}

static void on_counter(lv_event_t *e)
{
    const counter_ctx_t *ctx = lv_event_get_user_data(e);
    lp_game_t *g = lpui_state.game;
    /* Taps on the row tapped last, while the sheet stays open, add up in one log entry. */
    const bool merge = s_counter_last_row == ctx->row;
    s_counter_last_row = ctx->row;
    if (ctx->row == COUNTER_TAX) {
        lp_history_tax(lpui_state.history, g, lpui_state.stats, s_counter_seat, ctx->sign, merge);
    } else if (ctx->row == COUNTER_POISON) {
        lp_history_poison(lpui_state.history, g, lpui_state.stats, s_counter_seat, ctx->sign, merge);
    } else {
        lp_history_commander(lpui_state.history, g, lpui_state.stats, s_counter_seat,
                             s_damage_rows[ctx->row].source, ctx->sign,
                             lp_settings_rule(lpui_state.settings, LP_RULE_DAMAGE_LOWERS_LIFE), merge);
    }
    refresh_counters();
    lpui_table_refresh();
    lpui_after_change();
}

static void on_done(lv_event_t *e)
{
    (void)e;
    lpui_sheets_close();
}

static void on_tax_reset(lv_event_t *e)
{
    (void)e;
    lp_game_t *g = lpui_state.game;
    lp_history_tax(lpui_state.history, g, lpui_state.stats, s_counter_seat,
                   -(int)lp_game_commander_casts(g, s_counter_seat), false);
    s_counter_last_row = COUNTER_NO_ROW;
    refresh_counters();
    lpui_table_refresh();
    lpui_after_change();
}

/* A round step showing its amount ("-2", "+2") instead of a glyph. */
static void add_text_step(lv_obj_t *parent, int32_t x, const char *text, counter_ctx_t *ctx)
{
    lv_obj_t *btn = lpui_button(parent, UI_BTN_CIRCLE, 56, 56, on_counter, ctx);
    lv_obj_set_pos(btn, x, 2);
    lpui_button_text(btn, &lp_font_bold_18, text);
}

static void build_tax_row(void)
{
    counter_row_t *row = &s_tax_row;
    row->row = lpui_box(s_counters_sheet, COUNTERS_SHEET - 40, 60);
    lv_obj_set_x(row->row, 20);
    row->name = lpui_label_text(row->row, &lp_font_bold_16, UI_TEXT, LP_TEXT_COMMANDER_TAX_SHORT);
    lv_obj_align(row->name, LV_ALIGN_LEFT_MID, 0, 0);
    /* Full height, between the label and the -2 step. */
    lv_obj_t *reset = lpui_button(row->row, UI_BTN_SECONDARY, 64, 56, on_tax_reset, NULL);
    lv_obj_set_pos(reset, 160, 2);
    lpui_button_text_id(reset, &lp_font_bold_14, LP_TEXT_RESET_COUNTER);
    add_text_step(row->row, 232, "\xE2\x88\x92" "2", &s_tax_ctx[0]);
    row->value = lpui_label(row->row, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(row->value, 44);
    lv_obj_set_style_text_align(row->value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(row->value, LV_ALIGN_LEFT_MID, 288, 0);
    add_text_step(row->row, 336, "+2", &s_tax_ctx[1]);
}

static void build_counter_row(counter_row_t *row, counter_ctx_t ctx[2], bool poison)
{
    row->row = lpui_box(s_counters_sheet, COUNTERS_SHEET - 40, 60);
    lv_obj_set_x(row->row, 20);
    if (poison) {
        lv_obj_t *icon = lpui_image(row->row, &lp_icon_drop_18, UI_TEXT);
        lv_obj_align(icon, LV_ALIGN_LEFT_MID, 0, 0);
    } else {
        row->dot = lpui_box(row->row, 10, 10);
        lv_obj_set_style_radius(row->dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(row->dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(row->dot, 1, 0);
        lv_obj_set_style_border_color(row->dot, lv_color_hex(0xffffff), 0);
        lv_obj_align(row->dot, LV_ALIGN_LEFT_MID, 4, 0);
    }
    /* A commander damage row's name is set when the sheet opens. */
    row->name = poison ? lpui_label_text(row->row, &lp_font_bold_16, UI_TEXT, LP_TEXT_POISON)
                       : lpui_label(row->row, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_align(row->name, LV_ALIGN_LEFT_MID, 26, 0);
    lpui_sheet_add_step(row->row, 232, 2, false, on_counter, &ctx[0]);
    row->value = lpui_label(row->row, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(row->value, 44);
    lv_obj_set_style_text_align(row->value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(row->value, LV_ALIGN_LEFT_MID, 288, 0);
    lpui_sheet_add_step(row->row, 336, 2, true, on_counter, &ctx[1]);
}

static void build_counters_sheet(void)
{
    s_counters_sheet = lpui_sheet_add(COUNTERS_SHEET);
    s_counters_dot = lpui_box(s_counters_sheet, 18, 18);
    lv_obj_set_style_radius(s_counters_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_counters_dot, LV_OPA_COVER, 0);
    lv_obj_set_pos(s_counters_dot, 20, 31);
    s_counters_title = lpui_label(s_counters_sheet, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_pos(s_counters_title, 48, 28);
    /* Room for Done on the right of the title. */
    lv_obj_set_width(s_counters_title, COUNTERS_SHEET - 48 - 20 - DONE_W - 12);
    lpui_label_dot(s_counters_title);

    /* Done sits in the header so five rows fit: tax, poison and three commander damage rows. */
    lv_obj_t *done = lpui_button(s_counters_sheet, UI_BTN_PRIMARY, DONE_W, 56, on_done, NULL);
    lv_obj_set_pos(done, COUNTERS_SHEET - 20 - DONE_W, 10);
    lpui_button_text_id(done, &lp_font_bold_16, LP_TEXT_DONE);

    build_tax_row();
    build_counter_row(&s_poison_row, s_poison_ctx, true);
    s_damage_header = lpui_label_text(s_counters_sheet, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_COMMANDER_DAMAGE_TAKEN);
    lv_obj_set_x(s_damage_header, 20);
    for (int i = 0; i < OPPONENTS; i++) {
        s_damage_ctx[i][0] = (counter_ctx_t){.row = (int8_t)i, .sign = -1};
        s_damage_ctx[i][1] = (counter_ctx_t){.row = (int8_t)i, .sign = 1};
        build_counter_row(&s_damage_rows[i], s_damage_ctx[i], false);
    }
}

void lpui_sheet_open_counters(uint8_t seat)
{
    const lp_game_t *g = lpui_state.game;
    if (seat >= lp_game_players(g)) {
        return;
    }
    s_counter_seat = seat;
    s_counter_last_row = COUNTER_NO_ROW;
    lv_obj_set_style_bg_color(s_counters_dot, lpui_seat_color(seat), 0);
    char name[UI_SEAT_LABEL_SIZE];
    lv_label_set_text_fmt(s_counters_title, lpui_text(LP_TEXT_COUNTERS_TITLE), lpui_seat_label(seat, name));

    int32_t y = 76;
    const bool tax = lpui_state.format == LP_FORMAT_COMMANDER &&
                     lp_settings_rule(lpui_state.settings, LP_RULE_COMMANDER_TAX);
    lpui_set_flag(s_tax_row.row, LV_OBJ_FLAG_HIDDEN, !tax);
    if (tax) {
        lv_obj_set_y(s_tax_row.row, y);
        y += 64;
    }
    const bool poison = lp_settings_rule(lpui_state.settings, LP_RULE_POISON);
    lpui_set_flag(s_poison_row.row, LV_OBJ_FLAG_HIDDEN, !poison);
    if (poison) {
        lv_obj_set_y(s_poison_row.row, y);
        y += 64;
    }

    const bool damage = lpui_state.format == LP_FORMAT_COMMANDER &&
                        lp_settings_rule(lpui_state.settings, LP_RULE_COMMANDER_DAMAGE);
    lpui_set_flag(s_damage_header, LV_OBJ_FLAG_HIDDEN, !damage);
    lv_obj_set_y(s_damage_header, y + 4);
    y += 28;
    uint8_t row = 0;
    for (uint8_t source = 0; source < lp_game_players(g) && damage; source++) {
        if (source == seat) {
            continue;
        }
        counter_row_t *r = &s_damage_rows[row++];
        r->source = source;
        lv_obj_set_style_bg_color(r->dot, lpui_seat_color(source), 0);
        lv_label_set_text_fmt(r->name, lpui_text(LP_TEXT_FROM_SEAT), lpui_seat_label(source, name));
        lv_obj_set_y(r->row, y);
        lv_obj_remove_flag(r->row, LV_OBJ_FLAG_HIDDEN);
        y += 64;
    }
    for (; row < OPPONENTS; row++) {
        lv_obj_add_flag(s_damage_rows[row].row, LV_OBJ_FLAG_HIDDEN);
    }

    refresh_counters();
    lv_obj_set_style_transform_rotation(s_counters_sheet, lpui_table_seat_flipped(seat) ? 1800 : 0, 0);
    lv_obj_remove_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_counters_sheet, LV_OBJ_FLAG_HIDDEN);
}

/* ---------- Summary, player detail and winner card ---------- */

void lpui_sheet_show(lv_obj_t *sheet, bool locked)
{
    lpui_sheets_close();
    s_scrim_locked = locked;
    lv_obj_remove_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(sheet, LV_OBJ_FLAG_HIDDEN);
}

static const char *out_text(const lp_stats_t *s, uint8_t seat, char *buf, size_t size)
{
    char name[UI_SEAT_LABEL_SIZE];
    switch ((lp_out_reason_t)s->out_reason[seat]) {
    case LP_OUT_LIFE:
        lv_snprintf(buf, size, lpui_text(LP_TEXT_ROUND_NO_LIFE), (unsigned)s->out_round[seat]);
        break;
    case LP_OUT_POISON:
        lv_snprintf(buf, size, lpui_text(LP_TEXT_ROUND_POISON), (unsigned)s->out_round[seat]);
        break;
    case LP_OUT_COMMANDER:
        lv_snprintf(buf, size, lpui_text(LP_TEXT_ROUND_COMMANDER), (unsigned)s->out_round[seat],
                    lpui_seat_label(s->out_source[seat], name));
        break;
    case LP_OUT_CONCEDED:
        lv_snprintf(buf, size, lpui_text(LP_TEXT_ROUND_CONCEDED), (unsigned)s->out_round[seat]);
        break;
    case LP_OUT_LOST:
        lv_snprintf(buf, size, lpui_text(LP_TEXT_ROUND_LOST), (unsigned)s->out_round[seat]);
        break;
    default:
        lv_snprintf(buf, size, lpui_text(LP_TEXT_ROUND_N), (unsigned)s->out_round[seat]);
        break;
    }
    return buf;
}

static bool commander_game(void)
{
    return lpui_state.format == LP_FORMAT_COMMANDER;
}

static void refresh_summary(void)
{
    const lp_game_t *g = lpui_state.game;
    const lp_stats_t *s = lpui_state.stats;
    char time[UI_DURATION_SIZE];
    char name[UI_SEAT_LABEL_SIZE];

    const unsigned rounds = lp_game_turn(g);
    lv_label_set_text_fmt(s_sum_head, lpui_text(rounds == 1 ? LP_TEXT_SUMMARY_HEAD_ONE : LP_TEXT_SUMMARY_HEAD_MANY),
                          lpui_format_duration(s->game_ms, time), rounds);
    const lp_match_t *match = lpui_state.match;
    const uint8_t match_winner = lp_match_winner(match);
    if (!s->ended) {
        if (lp_match_on(match)) {
            lv_label_set_text_fmt(s_sum_state, lpui_text(LP_TEXT_GAME_OF), (unsigned)lp_match_game(match),
                                  (unsigned)LP_MATCH_GAMES);
        } else {
            lpui_set_text(s_sum_state, LP_TEXT_IN_PROGRESS);
        }
    } else if (s->winner == LP_NO_PLAYER) {
        lpui_set_text(s_sum_state, LP_TEXT_NO_WINNER_LOWER);
    } else if (match_winner != LP_NO_PLAYER) {
        lv_label_set_text_fmt(s_sum_state, lpui_text(LP_TEXT_WINS_MATCH_SCORE), lpui_seat_label(match_winner, name),
                              (unsigned)lp_match_wins(match, match_winner),
                              (unsigned)lp_match_wins(match, lp_match_opponent(match_winner)));
    } else if (lp_match_on(match) && s->winner < LP_MATCH_PLAYERS) {
        lv_label_set_text_fmt(s_sum_state, lpui_text(LP_TEXT_WINS_MATCH_DOT), lpui_seat_label(s->winner, name),
                              (unsigned)lp_match_wins(match, s->winner),
                              (unsigned)lp_match_wins(match, lp_match_opponent(s->winner)));
    } else {
        lv_label_set_text_fmt(s_sum_state, lpui_text(LP_TEXT_WINS), lpui_seat_label(s->winner, name));
    }
    lv_obj_set_style_text_color(s_sum_state, lv_color_hex(s->ended && s->winner != LP_NO_PLAYER ? UI_ACCENT : UI_TEXT_2),
                                0);

    const uint8_t slowest = lp_stats_slowest_player(s, g);
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        summary_row_t *row = &s_sum_rows[seat];
        const bool shown = seat < lp_game_players(g);
        lpui_set_flag(row->row, LV_OBJ_FLAG_HIDDEN, !shown);
        if (!shown) {
            continue;
        }
        lv_obj_set_style_bg_color(row->dot, lpui_seat_color(seat), 0);
        lv_label_set_text(row->name, lpui_seat_label(seat, name));

        const bool winner = s->ended && s->winner == seat;
        lpui_set_flag(row->tag, LV_OBJ_FLAG_HIDDEN, !winner && s->out_round[seat] == 0);
        if (winner) {
            lpui_set_text(row->tag, LP_TEXT_WINNER_TAG);
        } else {
            lv_label_set_text_fmt(row->tag, lpui_text(LP_TEXT_OUT_ROUND_TAG), (unsigned)s->out_round[seat]);
        }
        lv_obj_set_style_bg_color(row->tag, lv_color_hex(winner ? UI_ACCENT : UI_LINE), 0);
        lv_obj_set_style_text_color(row->tag, lv_color_hex(winner ? UI_ON_ACCENT : UI_TEXT_2), 0);

        if (commander_game()) {
            lv_label_set_text_fmt(row->life, lpui_text(LP_TEXT_LIFE_AND_DAMAGE), (unsigned)s->life_lost[seat],
                                  (unsigned)s->life_gained[seat], lp_game_commander_damage_dealt(g, seat));
        } else {
            lv_label_set_text_fmt(row->life, lpui_text(LP_TEXT_LIFE_LOST_GAINED_N), (unsigned)s->life_lost[seat],
                                  (unsigned)s->life_gained[seat]);
        }
        lv_label_set_text(row->time, lpui_format_duration(lp_stats_turn_ms(s, g, seat), time));
        lv_obj_set_style_text_color(row->time, lv_color_hex(seat == slowest ? UI_ACCENT : UI_TEXT), 0);
        const unsigned turns = lp_stats_turns(s, g, seat);
        lv_label_set_text_fmt(row->turns, lpui_text(turns == 1 ? LP_TEXT_TURNS_AVG_ONE : LP_TEXT_TURNS_AVG_MANY), turns,
                              lpui_format_duration(lp_stats_average_turn_ms(s, g, seat), time));
    }
    lpui_set_text(s_sum_left_label, s->ended ? LP_TEXT_MAIN_MENU : LP_TEXT_END_GAME);
    const lp_text_t again = !lp_match_on(match)            ? LP_TEXT_REMATCH
                            : match_winner != LP_NO_PLAYER ? LP_TEXT_NEW_MATCH
                                                           : LP_TEXT_NEXT_GAME;
    lpui_set_text(s_sum_right_label, s->ended ? again : LP_TEXT_BACK);
}

static void add_detail_value(int32_t *y, lp_text_t key, const char *value, bool gold)
{
    if (s_detail_count >= DETAIL_ROWS) {
        return;
    }
    detail_row_t *row = &s_detail_rows[s_detail_count++];
    lv_obj_set_y(row->row, *y);
    lv_obj_remove_flag(row->row, LV_OBJ_FLAG_HIDDEN);
    lpui_set_text(row->key, key);
    lv_label_set_text(row->value, value);
    lv_obj_set_style_text_color(row->value, lv_color_hex(gold ? UI_ACCENT : UI_TEXT), 0);
    *y += DETAIL_ROW_H;
}

static void refresh_detail(void)
{
    const lp_game_t *g = lpui_state.game;
    const lp_stats_t *s = lpui_state.stats;
    const uint8_t seat = s_detail_seat;
    char name[UI_SEAT_LABEL_SIZE];
    char a[UI_DURATION_SIZE];
    char value[48];

    lv_obj_set_style_bg_color(s_detail_dot, lpui_seat_color(seat), 0);
    lv_label_set_text(s_detail_title, lpui_seat_label(seat, name));

    s_detail_count = 0;
    int32_t y = DETAIL_TOP;
    lv_snprintf(value, sizeof value, "%u", (unsigned)lp_stats_turns(s, g, seat));
    add_detail_value(&y, LP_TEXT_TURNS, value, false);
    add_detail_value(&y, LP_TEXT_TIME_IN_TURNS, lpui_format_duration(lp_stats_turn_ms(s, g, seat), a), false);
    add_detail_value(&y, LP_TEXT_AVERAGE_TURN, lpui_format_duration(lp_stats_average_turn_ms(s, g, seat), a), false);
    add_detail_value(&y, LP_TEXT_LONGEST_TURN, lpui_format_duration(lp_stats_longest_turn_ms(s, g, seat), a),
                     lp_stats_slowest_player(s, g) == seat);
    lv_snprintf(value, sizeof value, "\xE2\x88\x92%u / +%u", (unsigned)s->life_lost[seat], (unsigned)s->life_gained[seat]);
    add_detail_value(&y, LP_TEXT_LIFE_LOST_GAINED, value, false);
    lv_snprintf(value, sizeof value, "%d", (int)s->lowest_life[seat]);
    add_detail_value(&y, LP_TEXT_LOWEST_LIFE, value, false);
    if (commander_game()) {
        lv_snprintf(value, sizeof value, "%u / %u", lp_game_commander_damage_dealt(g, seat),
                    lp_game_commander_damage_taken(g, seat));
        add_detail_value(&y, LP_TEXT_DAMAGE_DEALT_TAKEN, value, false);
    }
    add_detail_value(&y, LP_TEXT_TIME_AS_MONARCH, lpui_format_duration(s->monarch_ms[seat], a), false);
    if (s->ended && s->winner == seat) {
        add_detail_value(&y, LP_TEXT_RESULT, lpui_text(LP_TEXT_WINNER), true);
    } else if (s->out_round[seat] != 0) {
        add_detail_value(&y, LP_TEXT_RESULT, out_text(s, seat, value, sizeof value), false);
    } else {
        add_detail_value(&y, LP_TEXT_RESULT, lpui_text(LP_TEXT_STILL_IN), false);
    }
    for (uint8_t i = s_detail_count; i < DETAIL_ROWS; i++) {
        lv_obj_add_flag(s_detail_rows[i].row, LV_OBJ_FLAG_HIDDEN);
    }
    /* Leave game while the game runs and the player is still in, Make winner after the end for anyone but the
     * winner; Back takes the whole row otherwise. */
    const bool can_leave = !s->ended && !lp_game_is_out(g, seat);
    const bool can_win = s->ended && s->winner != LP_NO_PLAYER && s->winner != seat;
    lpui_set_flag(s_detail_leave, LV_OBJ_FLAG_HIDDEN, !can_leave);
    lpui_set_flag(s_detail_winner, LV_OBJ_FLAG_HIDDEN, !can_win);
    lv_obj_set_x(s_detail_back, can_leave || can_win ? 234 : 20);
    lv_obj_set_width(s_detail_back, can_leave || can_win ? 202 : COUNTERS_SHEET - 40);
}

void lpui_sheet_open_summary(void)
{
    refresh_summary();
    lv_obj_set_style_transform_rotation(s_summary_sheet, s_sum_rotation, 0);
    lpui_sheet_show(s_summary_sheet, lpui_state.stats->ended);
}

void lpui_sheet_open_detail(uint8_t seat)
{
    if (seat >= lp_game_players(lpui_state.game)) {
        return;
    }
    s_detail_seat = seat;
    refresh_detail();
    lv_obj_set_style_transform_rotation(s_detail_sheet, s_sum_rotation, 0);
    lpui_sheet_show(s_detail_sheet, lpui_state.stats->ended);
}

static void open_card(uint8_t winner)
{
    char name[UI_SEAT_LABEL_SIZE];
    char time[UI_DURATION_SIZE];
    s_card_winner = winner;
    lv_label_set_text_fmt(s_card_title, lpui_text(LP_TEXT_WINS), lpui_seat_label(winner, name));
    lv_label_set_text_fmt(s_card_sub, lpui_text(LP_TEXT_ROUND_AT), (unsigned)lp_game_turn(lpui_state.game),
                          lpui_format_duration(lpui_state.stats->game_ms, time));
    lpui_sheet_show(s_card, true);
    lpui_play_sound(LP_SOUND_FANFARE);
}

void lpui_sheets_check_decided(void)
{
    if (!lpui_state.in_game || lpui_state.stats->ended) {
        return;
    }
    const uint8_t last = lp_game_last_player(lpui_state.game);
    if (last == LP_NO_PLAYER) {
        s_decided_shown = false;
        return;
    }
    if (!s_decided_shown) {
        s_decided_shown = true;
        open_card(last);
    }
}

void lpui_sheets_reset_game(void)
{
    s_decided_shown = false;
}

static uint8_t random_seat(void)
{
    const uint8_t players = lp_game_players(lpui_state.game);
    return players > 0 ? (uint8_t)lp_rng_below(&lpui_state.rng, players) : 0;
}

/* Same game, players and colors from the start, with the current names, and `first` to play. */
static void play_again(uint8_t first)
{
    lp_game_t *g = lpui_state.game;
    lp_game_restart(g);
    lp_game_set_first_player(g, first);
    lp_stats_reset(lpui_state.stats, g);
    lp_history_clear(lpui_state.history);
    lpui_sheets_reset_game();
    lpui_sheets_close();
    lpui_table_clear_reminders();
    lpui_table_reset_tallies();
    lpui_table_flash(lp_game_active(g));
}

/* Rematch, or in a match Next game (the score stays and the loser of the game starts, as the one who lost
 * chooses to play first) or, once someone won the match, New match. */
static void play_next(void)
{
    lp_match_t *match = lpui_state.match;
    const uint8_t winner = lpui_state.stats->winner;
    if (lp_match_on(match) && lp_match_winner(match) == LP_NO_PLAYER) {
        const uint8_t loser = lp_match_opponent(winner);
        play_again(loser != LP_NO_PLAYER ? loser : random_seat());
        return;
    }
    if (lp_match_on(match)) {
        lp_match_start(match, true);
    }
    play_again(random_seat());
}

void lpui_sheets_end_game(uint8_t winner)
{
    if (lp_stats_end(lpui_state.stats, lpui_state.game, lpui_state.settings, winner)) {
        lp_match_record_win(lpui_state.match, winner);
        lpui_records_game_ended();
        lpui_card_game_ended();
    }
    lpui_table_clear_reminders();
    lpui_table_reset_tallies();
    lpui_sheet_open_summary();
}

/* A wrong winner pick: the game, and in a match the game won, go to `seat`. All or nothing, so the score and
 * the winner never disagree: a move the match refuses (a blob whose winner has no win recorded) changes
 * nothing, and a refused winner takes the move back. */
static void make_winner(uint8_t seat)
{
    lp_match_t *match = lpui_state.match;
    const uint8_t was = lpui_state.stats->winner;
    const bool in_match = lp_match_on(match);
    const bool match_was_decided = lp_match_winner(match) != LP_NO_PLAYER;
    if (in_match && !lp_match_move_win(match, was, seat)) {
        return;
    }
    if (!lp_stats_set_winner(lpui_state.stats, lpui_state.game, seat)) {
        if (in_match) {
            lp_match_move_win(match, seat, was);
        }
        return;
    }
    lpui_records_winner_fixed(match_was_decided);
    lpui_card_game_ended();
    lpui_table_refresh();
    lpui_sheet_open_summary();
}

static void on_summary_action(lv_event_t *e)
{
    const bool ended = lpui_state.stats->ended;
    switch (*(const action_t *)lv_event_get_user_data(e)) {
    case ACT_SUM_ROTATE:
        s_sum_rotation = (s_sum_rotation + 900) % 3600;
        lv_obj_set_style_transform_rotation(s_summary_sheet, s_sum_rotation, 0);
        break;
    case ACT_SUM_LEFT:
        if (ended) {
            lpui_show_menu();
        } else {
            lpui_sheets_close();
            lpui_table_start_pick(UI_PICK_WINNER);
        }
        break;
    case ACT_SUM_RIGHT:
        if (ended) {
            play_next();
        } else {
            lpui_sheet_open_game();
        }
        break;
    case ACT_DETAIL_BACK:
        lpui_sheet_open_summary();
        break;
    case ACT_DETAIL_LEAVE:
        lpui_sheet_open_leave(s_detail_seat, s_sum_rotation, true);
        break;
    case ACT_DETAIL_WINNER:
        make_winner(s_detail_seat);
        break;
    case ACT_CARD_KEEP:
        lpui_sheets_close();
        break;
    case ACT_CARD_END:
        lpui_sheets_end_game(s_card_winner);
        break;
    default:
        break;
    }
}

static void on_summary_row(lv_event_t *e)
{
    lpui_sheet_open_detail(*(const uint8_t *)lv_event_get_user_data(e));
}

static lv_obj_t *add_sheet_button(lv_obj_t *parent, lpui_btn_kind_t kind, int32_t x, int32_t y, int32_t w,
                                  action_t action, lv_obj_t **label)
{
    lv_obj_t *button = lpui_button(parent, kind, w, 56, on_summary_action, &s_action_ctx[action]);
    lv_obj_set_pos(button, x, y);
    lv_obj_t *text = lpui_button_text(button, &lp_font_bold_16, "");
    if (label != NULL) {
        *label = text;
    }
    return button;
}

static void build_summary_sheet(void)
{
    s_summary_sheet = lpui_sheet_add(COUNTERS_SHEET);
    lv_obj_t *title = lpui_label_text(s_summary_sheet, &lp_font_bold_18, UI_TEXT, LP_TEXT_SUMMARY);
    lv_obj_set_pos(title, 20, 26);
    lv_obj_t *rotate = lpui_button(s_summary_sheet, UI_BTN_TILE, 48, 48, on_summary_action,
                                   &s_action_ctx[ACT_SUM_ROTATE]);
    lv_obj_set_pos(rotate, COUNTERS_SHEET - 20 - 48, 14);
    lpui_button_text(rotate, &lv_font_montserrat_18, LV_SYMBOL_REFRESH);

    lv_obj_t *head = lpui_box(s_summary_sheet, COUNTERS_SHEET - 40, LV_SIZE_CONTENT);
    lv_obj_set_pos(head, 20, 68);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(head, 5, 0);
    s_sum_head = lpui_label(head, &lp_font_bold_14, UI_TEXT_2, "");
    s_sum_state = lpui_label(head, &lp_font_bold_14, UI_TEXT_2, "");

    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        summary_row_t *row = &s_sum_rows[seat];
        s_sum_row_ctx[seat] = seat;
        row->row = lpui_button(s_summary_sheet, UI_BTN_SECONDARY, COUNTERS_SHEET - 40, SUMMARY_ROW_H, on_summary_row,
                               &s_sum_row_ctx[seat]);
        lv_obj_set_pos(row->row, 20, SUMMARY_TOP + seat * (SUMMARY_ROW_H + 6));
        lv_obj_set_style_radius(row->row, 12, 0);
        row->dot = lpui_box(row->row, 10, 10);
        lv_obj_set_style_radius(row->dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(row->dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(row->dot, 1, 0);
        lv_obj_set_style_border_color(row->dot, lv_color_hex(0xffffff), 0);
        lv_obj_align(row->dot, LV_ALIGN_LEFT_MID, 12, 0);

        lv_obj_t *line = lpui_box(row->row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_pos(line, 32, 8);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(line, 6, 0);
        row->name = lpui_label(line, &lp_font_bold_16, UI_TEXT, "");
        row->tag = lpui_label(line, &lp_font_caption_12, UI_TEXT_2, "");
        lv_obj_set_style_bg_opa(row->tag, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row->tag, 6, 0);
        lv_obj_set_style_pad_hor(row->tag, 5, 0);
        lv_obj_set_style_pad_ver(row->tag, 1, 0);
        lv_obj_set_style_text_letter_space(row->tag, 1, 0);
        row->life = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(row->life, 32, 33);

        row->time = lpui_label(row->row, &lp_font_bold_18, UI_TEXT, "");
        lv_obj_align(row->time, LV_ALIGN_TOP_RIGHT, -30, 7);
        row->turns = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_align(row->turns, LV_ALIGN_TOP_RIGHT, -30, 33);
        lv_obj_t *chevron = lpui_label(row->row, &lv_font_montserrat_14, UI_TEXT_2, LV_SYMBOL_RIGHT);
        lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -10, 0);
    }

    add_sheet_button(s_summary_sheet, UI_BTN_SECONDARY, 20, COUNTERS_SHEET - 76, 202, ACT_SUM_LEFT, &s_sum_left_label);
    add_sheet_button(s_summary_sheet, UI_BTN_PRIMARY, 234, COUNTERS_SHEET - 76, 202, ACT_SUM_RIGHT, &s_sum_right_label);
}

static void build_detail_sheet(void)
{
    s_detail_sheet = lpui_sheet_add(COUNTERS_SHEET);
    s_detail_dot = lpui_box(s_detail_sheet, 18, 18);
    lv_obj_set_style_radius(s_detail_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_detail_dot, LV_OPA_COVER, 0);
    lv_obj_set_pos(s_detail_dot, 20, 29);
    s_detail_title = lpui_label(s_detail_sheet, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_pos(s_detail_title, 48, 26);

    for (uint8_t i = 0; i < DETAIL_ROWS; i++) {
        detail_row_t *row = &s_detail_rows[i];
        row->row = lpui_box(s_detail_sheet, COUNTERS_SHEET - 40, DETAIL_ROW_H);
        lv_obj_set_x(row->row, 20);
        lv_obj_set_style_border_side(row->row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(row->row, 1, 0);
        lv_obj_set_style_border_color(row->row, lv_color_hex(UI_LINE), 0);
        row->key = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_align(row->key, LV_ALIGN_LEFT_MID, 0, 0);
        row->value = lpui_label(row->row, &lp_font_bold_14, UI_TEXT, "");
        lv_obj_align(row->value, LV_ALIGN_RIGHT_MID, 0, 0);
    }

    lv_obj_t *label = NULL;
    s_detail_leave = add_sheet_button(s_detail_sheet, UI_BTN_SECONDARY, 20, COUNTERS_SHEET - 76, 202, ACT_DETAIL_LEAVE,
                                      &label);
    lpui_set_text(label, LP_TEXT_LEAVE_GAME);
    s_detail_winner = add_sheet_button(s_detail_sheet, UI_BTN_SECONDARY, 20, COUNTERS_SHEET - 76, 202,
                                       ACT_DETAIL_WINNER, &label);
    lpui_set_text(label, LP_TEXT_MAKE_WINNER);
    s_detail_back = add_sheet_button(s_detail_sheet, UI_BTN_PRIMARY, 20, COUNTERS_SHEET - 76, COUNTERS_SHEET - 40,
                                     ACT_DETAIL_BACK, &label);
    lpui_set_text(label, LP_TEXT_BACK);
}

static void build_winner_card(void)
{
    s_card = lpui_box(lv_layer_top(), CARD_W, CARD_H);
    lpui_fill(s_card, UI_SURFACE, LV_OPA_COVER, 22);
    lv_obj_set_style_border_width(s_card, 1, 0);
    lv_obj_set_style_border_color(s_card, lv_color_hex(UI_LINE), 0);
    lv_obj_add_flag(s_card, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(s_card);

    lv_obj_t *trophy = lpui_image(s_card, &lp_icon_trophy_64, UI_ACCENT);
    lv_obj_align(trophy, LV_ALIGN_TOP_MID, 0, 14);
    s_card_title = lpui_label(s_card, &lp_font_value_28, UI_TEXT, "");
    lv_obj_align(s_card_title, LV_ALIGN_TOP_MID, 0, 80);
    s_card_sub = lpui_label(s_card, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_align(s_card_sub, LV_ALIGN_TOP_MID, 0, 118);

    lv_obj_t *label = NULL;
    add_sheet_button(s_card, UI_BTN_SECONDARY, 20, CARD_H - 76, 154, ACT_CARD_KEEP, &label);
    lpui_set_text(label, LP_TEXT_KEEP_PLAYING);
    add_sheet_button(s_card, UI_BTN_PRIMARY, 186, CARD_H - 76, 154, ACT_CARD_END, &label);
    lpui_set_text(label, LP_TEXT_END_GAME);
}

void lpui_sheets_create(void)
{
    for (int i = 0; i < ACT_COUNT; i++) {
        s_action_ctx[i] = (action_t)i;
    }
    s_scrim = lpui_box(lv_layer_top(), LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_scrim, UI_SCRIM, UI_SCRIM_OPA, 0);
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_scrim, on_scrim, LV_EVENT_CLICKED, NULL);

    build_game_sheet();
    build_counters_sheet();
    build_summary_sheet();
    build_detail_sheet();
    build_winner_card();
    lpui_history_sheets_create();
    lpui_player_sheets_create();
    lpui_leave_sheet_create();
    lpui_match_sheet_create();
}
