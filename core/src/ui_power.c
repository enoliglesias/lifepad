#include "ui_internal.h"

#include "lifepad/power.h"

#define KEY_POLL_MS 30
#define CARD_W 360
#define CARD_H 260
#define RING 96
#define RING_WIDTH 8
#define TEXT_W 312
#define COUNTDOWN_STEP_MS 1000

typedef enum {
    CARD_NONE,
    CARD_HOLD,
    CARD_OFF,
    CARD_EMPTY,
} card_t;

static lp_power_key_t s_key;
static card_t s_card_shown;
/* Set once platform->power_off was called: nothing changes on screen after it. */
static bool s_switched_off;
static uint8_t s_countdown;

static lv_obj_t *s_scrim;
static lv_obj_t *s_card;
static lv_obj_t *s_arc;
static lv_obj_t *s_power;
static lv_obj_t *s_battery;
static lv_obj_t *s_title;
static lv_obj_t *s_sub;
static lv_timer_t *s_key_timer;
static lv_timer_t *s_countdown_timer;

static bool can_switch_off(void)
{
    return lpui_state.platform != NULL && lpui_state.platform->power_off != NULL;
}

static void hide_card(void)
{
    s_card_shown = CARD_NONE;
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_card, LV_OBJ_FLAG_HIDDEN);
    lv_timer_pause(s_countdown_timer);
}

/* The hold and Switching off cards show the ring and the power icon; the battery empty card its battery. */
static void show_card(card_t card, lp_text_t title)
{
    s_card_shown = card;
    const bool ring = card != CARD_EMPTY;
    lpui_set_flag(s_arc, LV_OBJ_FLAG_HIDDEN, !ring);
    lpui_set_flag(s_power, LV_OBJ_FLAG_HIDDEN, !ring);
    lpui_set_flag(s_battery, LV_OBJ_FLAG_HIDDEN, ring);
    lpui_set_text(s_title, title);
    lv_obj_remove_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_card, LV_OBJ_FLAG_HIDDEN);
}

static void show_countdown(void)
{
    lpui_set_text_fmt(s_sub, lpui_text(LP_TEXT_BATTERY_EMPTY_SUB), (unsigned)s_countdown);
}

bool lpui_power_is_off(void)
{
    return s_switched_off;
}

bool lpui_power_card_shown(void)
{
    return s_card_shown != CARD_NONE;
}

void lpui_power_off(void)
{
    if (s_switched_off || !can_switch_off()) {
        return;
    }
    s_switched_off = true;
    if (s_key_timer != NULL) {
        lv_timer_pause(s_key_timer);
    }
    show_card(CARD_OFF, LP_TEXT_POWER_OFF);
    lv_arc_set_value(s_arc, 100);
    lpui_set_text(s_sub, LP_TEXT_POWER_OFF_SUB);
    lv_timer_pause(s_countdown_timer);
    lpui_save_now();
    /* The card is on screen before the host takes over: on battery the power may go at any moment after. */
    lv_refr_now(NULL);
    lpui_state.platform->power_off();
}

static void on_key(lv_timer_t *timer)
{
    (void)timer;
    const uint32_t now = lv_tick_get();
    const lp_power_key_event_t event = lp_power_key_update(&s_key, lpui_state.platform->read_power_key(), now);
    switch (event) {
    case LP_POWER_KEY_TAP:
        if (lpui_is_sleeping()) {
            lpui_wake();
        } else if (s_card_shown != CARD_EMPTY) {
            lpui_sleep_now();
        }
        break;
    case LP_POWER_KEY_HOLD_SHOW:
        /* The battery empty card stays: it switches off on its own, and a hold may only make that sooner. */
        if (s_card_shown == CARD_NONE) {
            lpui_wake();
            show_card(CARD_HOLD, LP_TEXT_POWER_HOLD);
            lpui_set_text(s_sub, LP_TEXT_POWER_HOLD_SUB);
            lv_arc_set_value(s_arc, 0);
        }
        break;
    case LP_POWER_KEY_HOLD_CANCEL:
        if (s_card_shown == CARD_HOLD) {
            hide_card();
        }
        break;
    case LP_POWER_KEY_HOLD_OFF:
        if (!can_switch_off()) {
            /* Nothing to switch off with: the release gives no cancel after the off time, so close it now. */
            if (s_card_shown == CARD_HOLD) {
                hide_card();
            }
            break;
        }
        lpui_wake();
        lpui_power_off();
        break;
    case LP_POWER_KEY_NONE:
    default:
        break;
    }
    if (s_card_shown == CARD_HOLD) {
        lv_arc_set_value(s_arc, lp_power_key_progress(&s_key, now));
    }
}

static void on_countdown(lv_timer_t *timer)
{
    (void)timer;
    if (s_countdown > 1) {
        s_countdown--;
        show_countdown();
        return;
    }
    lpui_power_off();
}

void lpui_power_battery_empty(void)
{
    if (s_switched_off || !can_switch_off() || s_card_shown == CARD_EMPTY) {
        return;
    }
    lpui_wake();
    show_card(CARD_EMPTY, LP_TEXT_BATTERY_EMPTY);
    s_countdown = LP_POWER_EMPTY_COUNTDOWN_S;
    show_countdown();
    lv_timer_reset(s_countdown_timer);
    lv_timer_resume(s_countdown_timer);
    lpui_play_sound(LP_SOUND_ALERT);
}

void lpui_power_battery_ok(void)
{
    if (!s_switched_off && s_card_shown == CARD_EMPTY) {
        hide_card();
    }
}

void lpui_power_create(void)
{
    /* The scrim takes every touch while a card shows, so nothing below changes. */
    s_scrim = lpui_box(lv_layer_top(), LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_scrim, UI_SCRIM, UI_SCRIM_OPA, 0);
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);

    s_card = lpui_box(lv_layer_top(), CARD_W, CARD_H);
    lpui_fill(s_card, UI_SURFACE, LV_OPA_COVER, 22);
    lv_obj_set_style_border_width(s_card, 1, 0);
    lv_obj_set_style_border_color(s_card, lv_color_hex(UI_LINE), 0);
    lv_obj_add_flag(s_card, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(s_card);

    s_arc = lv_arc_create(s_card);
    lv_obj_set_size(s_arc, RING, RING);
    lv_obj_align(s_arc, LV_ALIGN_TOP_MID, 0, 24);
    lv_arc_set_bg_angles(s_arc, 0, 360);
    lv_arc_set_rotation(s_arc, 270);
    lv_arc_set_range(s_arc, 0, 100);
    lv_arc_set_value(s_arc, 0);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(s_arc, 0, 0);
    lv_obj_set_style_arc_width(s_arc, RING_WIDTH, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(UI_LINE), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(s_arc, false, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, RING_WIDTH, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(UI_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_arc, true, LV_PART_INDICATOR);

    s_power = lpui_image(s_card, &lp_icon_power_40, UI_TEXT);
    lv_obj_align(s_power, LV_ALIGN_TOP_MID, 0, 24 + (RING - 40) / 2);
    s_battery = lpui_image(s_card, &lp_icon_battery_empty_78, UI_LOSS);
    lv_obj_align(s_battery, LV_ALIGN_TOP_MID, 0, 24 + (RING - 42) / 2);

    s_title = lpui_label(s_card, &lp_font_value_28, UI_TEXT, "");
    lv_obj_align(s_title, LV_ALIGN_TOP_MID, 0, 136);
    s_sub = lpui_label(s_card, &lp_font_bold_14, UI_TEXT_2, "");
    lv_label_set_long_mode(s_sub, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_sub, TEXT_W);
    lv_obj_set_style_text_align(s_sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_sub, LV_ALIGN_TOP_MID, 0, 180);

    s_countdown_timer = lv_timer_create(on_countdown, COUNTDOWN_STEP_MS, NULL);
    lv_timer_pause(s_countdown_timer);

    lp_power_key_init(&s_key);
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (platform != NULL && platform->read_power_key != NULL) {
        s_key_timer = lv_timer_create(on_key, KEY_POLL_MS, NULL);
    }
}
