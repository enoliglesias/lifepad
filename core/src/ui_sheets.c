#include "ui_internal.h"

#define GAME_SHEET 432
#define COUNTERS_SHEET 456
#define RESTART_ARM_MS 3000
#define OPPONENTS (LP_MAX_PLAYERS - 1)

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
    ACT_COUNT
} action_t;

typedef struct {
    int8_t row; /* -1: poison, 0..OPPONENTS-1: commander damage row */
    int8_t sign;
} counter_ctx_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *dot;
    lv_obj_t *name;
    lv_obj_t *value;
    uint8_t source;
} counter_row_t;

static lv_obj_t *s_scrim;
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
static counter_row_t s_poison_row;
static counter_row_t s_damage_rows[OPPONENTS];
static uint8_t s_counter_seat;

/* LVGL keeps user_data pointers, so every context is static. */
static action_t s_action_ctx[ACT_COUNT];
static counter_ctx_t s_poison_ctx[2] = {{-1, -1}, {-1, 1}};
static counter_ctx_t s_damage_ctx[OPPONENTS][2];

/* ---------- Shared ---------- */

static void set_restart_armed(bool armed)
{
    s_restart_armed = armed;
    lv_obj_set_style_bg_color(s_restart_tile, lv_color_hex(armed ? UI_DANGER : UI_SURFACE_2), 0);
    lv_obj_set_style_text_color(s_restart_tile, lv_color_hex(armed ? UI_ON_DANGER : UI_TEXT), 0);
    lv_label_set_text(s_restart_label, armed ? "Tap again" : "Restart");
    if (armed) {
        lv_timer_reset(s_restart_timer);
        lv_timer_resume(s_restart_timer);
    } else {
        lv_timer_pause(s_restart_timer);
    }
}

void lpui_sheets_close(void)
{
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_game_sheet, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_counters_sheet, LV_OBJ_FLAG_HIDDEN);
    set_restart_armed(false);
}

static void on_scrim(lv_event_t *e)
{
    (void)e;
    lpui_sheets_close();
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
        lp_game_set_first_player(g, seat);
        lpui_table_restart_clock();
        lpui_sheets_close();
        lpui_table_refresh();
        lpui_table_flash(seat);
        break;
    }
    case ACT_MONARCH:
        lpui_sheets_close();
        lpui_table_start_pick();
        break;
    case ACT_RESTART:
        if (!s_restart_armed) {
            set_restart_armed(true);
            break;
        }
        lp_game_restart(g);
        lpui_sheets_close();
        lpui_table_reset_tallies();
        lpui_table_restart_clock();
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
                          const lv_image_dsc_t *icon, const char *text)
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
    lv_label_set_text(label, text);
    return tile;
}

static lv_obj_t *add_step(lv_obj_t *parent, int32_t x, int32_t y, bool plus, lv_event_cb_t cb, void *ctx)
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

static lv_obj_t *add_sheet(int32_t size)
{
    lv_obj_t *sheet = lpui_box(lv_layer_top(), size, size);
    lpui_fill(sheet, UI_SURFACE, LV_OPA_COVER, 22);
    lv_obj_set_style_border_width(sheet, 1, 0);
    lv_obj_set_style_border_color(sheet, lv_color_hex(UI_LINE), 0);
    lv_obj_set_style_transform_pivot_x(sheet, size / 2, 0);
    lv_obj_set_style_transform_pivot_y(sheet, size / 2, 0);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(sheet);
    return sheet;
}

static void build_game_sheet(void)
{
    s_game_sheet = add_sheet(GAME_SHEET);
    lv_obj_t *title = lpui_label(s_game_sheet, &lp_font_bold_18, UI_TEXT, "Game");
    lv_obj_set_pos(title, 20, 28);
    lv_obj_t *rotate = lpui_button(s_game_sheet, UI_BTN_TILE, 48, 48, on_action, &s_action_ctx[ACT_ROTATE]);
    lv_obj_set_pos(rotate, GAME_SHEET - 20 - 48, 16);
    lpui_button_text(rotate, &lv_font_montserrat_18, LV_SYMBOL_REFRESH);

    lv_obj_t *turn = lpui_label(s_game_sheet, &lp_font_bold_16, UI_TEXT, "Turn");
    lv_obj_set_pos(turn, 20, 94);
    add_step(s_game_sheet, 252, 76, false, on_action, &s_action_ctx[ACT_TURN_DOWN]);
    s_turn_value = lpui_label(s_game_sheet, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(s_turn_value, 44);
    lv_obj_set_style_text_align(s_turn_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_turn_value, 308, 88);
    add_step(s_game_sheet, 356, 76, true, on_action, &s_action_ctx[ACT_TURN_UP]);

    add_tile(s_game_sheet, 20, 148, 124, ACT_DICE, &lp_icon_dice_24, "Dice");
    add_tile(s_game_sheet, 154, 148, 124, ACT_COIN, &lp_icon_coin_24, "Coin");
    add_tile(s_game_sheet, 288, 148, 124, ACT_FIRST, &lp_icon_flag_24, "First player");
    /* Same column split as Main menu / Resume below. */
    s_monarch_tile = add_tile(s_game_sheet, 20, 242, 191, ACT_MONARCH, &lp_icon_crown_24, "Monarch");
    s_restart_tile = add_tile(s_game_sheet, 221, 242, 191, ACT_RESTART, NULL, "Restart");
    s_restart_label = lv_obj_get_child(s_restart_tile, 1);

    lv_obj_t *menu = lpui_button(s_game_sheet, UI_BTN_SECONDARY, 191, 60, on_action, &s_action_ctx[ACT_MENU]);
    lv_obj_set_pos(menu, 20, 352);
    lpui_button_text(menu, &lp_font_bold_16, "Main menu");
    lv_obj_t *resume = lpui_button(s_game_sheet, UI_BTN_PRIMARY, 191, 60, on_action, &s_action_ctx[ACT_RESUME]);
    lv_obj_set_pos(resume, 221, 352);
    lpui_button_text(resume, &lp_font_bold_18, "Resume");

    s_restart_timer = lv_timer_create(on_restart_timeout, RESTART_ARM_MS, NULL);
    lv_timer_pause(s_restart_timer);
}

void lpui_sheet_open_game(void)
{
    s_rotation = 0;
    lv_obj_set_style_transform_rotation(s_game_sheet, 0, 0);
    set_restart_armed(false);
    refresh_game_sheet();
    lv_obj_remove_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_game_sheet, LV_OBJ_FLAG_HIDDEN);
}

/* ---------- Counters ---------- */

static void refresh_counters(void)
{
    const lp_game_t *g = lpui_state.game;
    const uint8_t seat = s_counter_seat;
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
    if (ctx->row < 0) {
        lp_game_adjust_poison(g, s_counter_seat, ctx->sign);
    } else {
        lp_game_adjust_commander_damage(g, s_counter_seat, s_damage_rows[ctx->row].source, ctx->sign,
                                        lp_settings_rule(lpui_state.settings, LP_RULE_DAMAGE_LOWERS_LIFE));
    }
    refresh_counters();
    lpui_table_refresh();
}

static void on_done(lv_event_t *e)
{
    (void)e;
    lpui_sheets_close();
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
    row->name = lpui_label(row->row, &lp_font_bold_16, UI_TEXT, poison ? "Poison" : "");
    lv_obj_align(row->name, LV_ALIGN_LEFT_MID, 26, 0);
    add_step(row->row, 232, 2, false, on_counter, &ctx[0]);
    row->value = lpui_label(row->row, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_width(row->value, 44);
    lv_obj_set_style_text_align(row->value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(row->value, LV_ALIGN_LEFT_MID, 288, 0);
    add_step(row->row, 336, 2, true, on_counter, &ctx[1]);
}

static void build_counters_sheet(void)
{
    s_counters_sheet = add_sheet(COUNTERS_SHEET);
    s_counters_dot = lpui_box(s_counters_sheet, 18, 18);
    lv_obj_set_style_radius(s_counters_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_counters_dot, LV_OPA_COVER, 0);
    lv_obj_set_pos(s_counters_dot, 20, 31);
    s_counters_title = lpui_label(s_counters_sheet, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_pos(s_counters_title, 48, 28);

    build_counter_row(&s_poison_row, s_poison_ctx, true);
    s_damage_header = lpui_label(s_counters_sheet, &lp_font_bold_14, UI_TEXT_2, "Commander damage taken");
    lv_obj_set_x(s_damage_header, 20);
    for (int i = 0; i < OPPONENTS; i++) {
        s_damage_ctx[i][0] = (counter_ctx_t){.row = (int8_t)i, .sign = -1};
        s_damage_ctx[i][1] = (counter_ctx_t){.row = (int8_t)i, .sign = 1};
        build_counter_row(&s_damage_rows[i], s_damage_ctx[i], false);
    }

    lv_obj_t *done = lpui_button(s_counters_sheet, UI_BTN_PRIMARY, COUNTERS_SHEET - 40, 60, on_done, NULL);
    lv_obj_set_pos(done, 20, COUNTERS_SHEET - 80);
    lpui_button_text(done, &lp_font_bold_18, "Done");
}

void lpui_sheet_open_counters(uint8_t seat)
{
    const lp_game_t *g = lpui_state.game;
    if (seat >= lp_game_players(g)) {
        return;
    }
    s_counter_seat = seat;
    lv_obj_set_style_bg_color(s_counters_dot, lpui_seat_color(seat), 0);
    char name[UI_SEAT_LABEL_SIZE];
    lv_label_set_text_fmt(s_counters_title, "%s \xC2\xB7 counters", lpui_seat_label(seat, name));

    int32_t y = 76;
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
        lv_label_set_text_fmt(r->name, "From %s", lpui_seat_label(source, name));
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

void lpui_sheets_create(void)
{
    for (int i = 0; i < ACT_COUNT; i++) {
        s_action_ctx[i] = (action_t)i;
    }
    s_scrim = lpui_box(lv_layer_top(), LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_scrim, 0x050608, 184, 0);
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_scrim, on_scrim, LV_EVENT_CLICKED, NULL);

    build_game_sheet();
    build_counters_sheet();
}
