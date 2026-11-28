/* The Leave sheet: a player concedes, loses another way, or wins with an alternate win. */
#include "ui_internal.h"

#define SHEET 456
#define ROW_W (SHEET - 40)
#define ROW_H 72
#define ROW_TOP 80
#define ROW_STEP (ROW_H + 10)
#define TEXT_X 60
#define BUTTON_Y (SHEET - 76)
#define WON_ARM_MS 3000

typedef enum {
    LEAVE_CONCEDE,
    LEAVE_LOST,
    LEAVE_WON,
    LEAVE_BACK, /* to the player sheet or the player detail */
    LEAVE_ACT_COUNT
} leave_action_t;

typedef struct {
    lv_obj_t *row;
    lv_obj_t *icon;
    lv_obj_t *title;
    lv_obj_t *note;
} leave_row_t;

static lv_obj_t *s_sheet;
static lv_obj_t *s_dot;
static lv_obj_t *s_title;
static leave_row_t s_won;
static lv_timer_t *s_won_timer;
static uint8_t s_seat;
static bool s_from_detail;
static bool s_won_armed;

/* LVGL keeps user_data pointers, so every context is static. */
static leave_action_t s_action_ctx[LEAVE_ACT_COUNT];

/* Winning ends the game for everyone and cannot be undone, so it takes a second tap, like Restart. */
static void set_won_armed(bool armed)
{
    s_won_armed = armed;
    const uint32_t text = armed ? UI_ON_ACCENT : UI_TEXT_2;
    lv_obj_set_style_bg_color(s_won.row, lv_color_hex(armed ? UI_ACCENT : UI_SURFACE_2), 0);
    lv_obj_set_style_text_color(s_won.title, lv_color_hex(armed ? UI_ON_ACCENT : UI_ACCENT), 0);
    lv_obj_set_style_text_color(s_won.note, lv_color_hex(text), 0);
    lv_obj_set_style_image_recolor(s_won.icon, lv_color_hex(armed ? UI_ON_ACCENT : UI_ACCENT), 0);
    lpui_set_text(s_won.title, armed ? LP_TEXT_TAP_AGAIN_TO_END : LP_TEXT_WON_THE_GAME);
    lpui_set_text(s_won.note, armed ? LP_TEXT_OPENS_FINAL_SUMMARY : LP_TEXT_ALTERNATE_WIN);
    if (armed) {
        lv_timer_reset(s_won_timer);
        lv_timer_resume(s_won_timer);
    } else {
        lv_timer_pause(s_won_timer);
    }
}

static void on_won_timeout(lv_timer_t *timer)
{
    (void)timer;
    set_won_armed(false);
}

static void leave(lp_leave_t how)
{
    lpui_sheets_close();
    if (lp_history_leave(lpui_state.history, lpui_state.game, lpui_state.stats, s_seat, how)) {
        lpui_table_refresh();
        lpui_after_change();
    }
}

static void on_action(lv_event_t *e)
{
    switch (*(const leave_action_t *)lv_event_get_user_data(e)) {
    case LEAVE_CONCEDE:
        leave(LP_LEAVE_CONCEDED);
        break;
    case LEAVE_LOST:
        leave(LP_LEAVE_LOST);
        break;
    case LEAVE_WON:
        if (s_won_armed) {
            set_won_armed(false);
            lpui_sheets_end_game(s_seat);
        } else {
            set_won_armed(true);
        }
        break;
    case LEAVE_BACK:
        if (s_from_detail) {
            lpui_sheet_open_detail(s_seat);
        } else if (!lpui_sheet_open_player(s_seat)) {
            lpui_sheets_close();
        }
        break;
    default:
        break;
    }
}

static void build_row(leave_row_t *row, int32_t y, leave_action_t action, const lv_image_dsc_t *icon,
                      lp_text_t title, lp_text_t note)
{
    row->row = lpui_button(s_sheet, UI_BTN_SECONDARY, ROW_W, ROW_H, on_action, &s_action_ctx[action]);
    lv_obj_set_pos(row->row, 20, y);
    if (icon != NULL) {
        row->icon = lpui_image(row->row, icon, UI_TEXT_2);
    } else {
        row->icon = lpui_label(row->row, &lv_font_montserrat_18, UI_TEXT_2, LV_SYMBOL_CLOSE);
    }
    lv_obj_align(row->icon, LV_ALIGN_LEFT_MID, 18, 0);
    row->title = lpui_label_text(row->row, &lp_font_bold_18, UI_TEXT, title);
    lv_obj_set_pos(row->title, TEXT_X, 14);
    row->note = lpui_label(row->row, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(row->note, ROW_W - TEXT_X - 12);
    lpui_label_dot(row->note);
    lpui_set_text(row->note, note);
    lv_obj_set_pos(row->note, TEXT_X, 40);
}

void lpui_leave_sheet_create(void)
{
    for (int i = 0; i < LEAVE_ACT_COUNT; i++) {
        s_action_ctx[i] = (leave_action_t)i;
    }
    s_sheet = lpui_sheet_add(SHEET);
    s_dot = lpui_box(s_sheet, 18, 18);
    lv_obj_set_style_radius(s_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_dot, LV_OPA_COVER, 0);
    lv_obj_set_pos(s_dot, 20, 29);
    s_title = lpui_label(s_sheet, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_pos(s_title, 48, 26);

    leave_row_t row;
    build_row(&row, ROW_TOP, LEAVE_CONCEDE, &lp_icon_flag_24, LP_TEXT_CONCEDE, LP_TEXT_CONCEDE_NOTE);
    build_row(&row, ROW_TOP + ROW_STEP, LEAVE_LOST, NULL, LP_TEXT_LOST_ANOTHER_WAY, LP_TEXT_LOST_NOTE);
    /* set_won_armed gives this row its texts. */
    build_row(&s_won, ROW_TOP + 2 * ROW_STEP, LEAVE_WON, &lp_icon_trophy_24, LP_TEXT_WON_THE_GAME, LP_TEXT_ALTERNATE_WIN);

    lv_obj_t *back = lpui_button(s_sheet, UI_BTN_SECONDARY, ROW_W, 56, on_action, &s_action_ctx[LEAVE_BACK]);
    lv_obj_set_pos(back, 20, BUTTON_Y);
    lpui_button_text_id(back, &lp_font_bold_16, LP_TEXT_BACK);

    s_won_timer = lv_timer_create(on_won_timeout, WON_ARM_MS, NULL);
    lv_timer_pause(s_won_timer);
    set_won_armed(false);
}

void lpui_leave_sheet_disarm(void)
{
    if (s_sheet != NULL) {
        set_won_armed(false);
    }
}

void lpui_sheet_open_leave(uint8_t seat, int32_t rotation, bool from_detail)
{
    /* A player already out (left, or out on a total and not kept in) has nothing to concede or win. */
    if (seat >= lp_game_players(lpui_state.game) || lpui_state.stats->ended ||
        lp_game_is_out(lpui_state.game, seat)) {
        return;
    }
    char name[UI_SEAT_LABEL_SIZE];
    s_seat = seat;
    s_from_detail = from_detail;
    lv_obj_set_style_bg_color(s_dot, lpui_seat_color(seat), 0);
    lv_label_set_text_fmt(s_title, lpui_text(LP_TEXT_LEAVES_THE_GAME), lpui_seat_label(seat, name));
    set_won_armed(false);
    lv_obj_set_style_transform_rotation(s_sheet, rotation, 0);
    lpui_sheet_show(s_sheet, false);
}
