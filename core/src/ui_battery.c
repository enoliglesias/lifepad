#include "ui_internal.h"

#include "lifepad/battery.h"

/* The hook only copies the firmware's last reading, so a short period costs little and shows a plugged
 * charger within seconds; nothing is redrawn unless the reading changed. */
#define READ_MS 5000
/* The main menu, the game menu and one badge per table. */
#define INDICATORS_MAX (2 + LPUI_TABLE_COUNT)
#define ICON_W 26
#define ICON_H 14
/* The fill sits inside the outline of lp_icon_battery_26, 1 px from it on every side when full. */
#define FILL_X 4
#define FILL_Y 4
#define FILL_H 6
#define FILL_MIN 2
#define FILL_MAX 15
#define BADGE_W 40
#define BADGE_H 22
/* How far the badge reaches inside the hub's border; the rest hangs below it. */
#define BADGE_OVERLAP 4

typedef struct {
    lv_obj_t *root;
    lv_obj_t *bolt;  /* NULL on a badge */
    lv_obj_t *label; /* NULL on a badge */
    lv_obj_t *outline;
    lv_obj_t *fill;
    char text[5];    /* up to "100%" */
} indicator_t;

static indicator_t s_indicators[INDICATORS_MAX];
static uint8_t s_count;
/* What the indicators show now. */
static lp_battery_state_t s_state = LP_BATTERY_HIDDEN;
/* Empty readings in a row (lp_battery_empty). */
static uint8_t s_empty_reads;
static uint8_t s_percent;

static indicator_t *add_indicator(void)
{
    if (s_count >= INDICATORS_MAX) {
        LV_LOG_WARN("battery indicator pool full: raise INDICATORS_MAX");
        return NULL;
    }
    return &s_indicators[s_count++];
}

/* The battery: its outline and a fill box as wide as the level. Returns the box holding both. */
static lv_obj_t *add_icon(indicator_t *ind, lv_obj_t *parent)
{
    lv_obj_t *icon = lpui_box(parent, ICON_W, ICON_H);
    ind->outline = lpui_image(icon, &lp_icon_battery_26, UI_TEXT_2);
    ind->fill = lpui_box(icon, FILL_MIN, FILL_H);
    lpui_fill(ind->fill, UI_TEXT_2, LV_OPA_COVER, 1);
    lv_obj_set_pos(ind->fill, FILL_X, FILL_Y);
    return icon;
}

lv_obj_t *lpui_battery_indicator(lv_obj_t *parent)
{
    indicator_t *ind = parent != NULL ? add_indicator() : NULL;
    if (ind == NULL) {
        return NULL;
    }
    ind->root = lpui_box(parent, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(ind->root, LV_FLEX_FLOW_ROW);
    /* Start, not end: with a content-sized width, LVGL 9.2 measures only the children right of the start
     * edge, so end alignment would clip the percentage. lv_obj_align keeps the right edge instead. */
    lv_obj_set_flex_align(ind->root, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ind->root, 6, 0);
    ind->bolt = lpui_image(ind->root, &lp_icon_bolt_14, UI_GAIN);
    ind->label = lpui_label(ind->root, &lp_font_bold_14, UI_TEXT_2, "");
    add_icon(ind, ind->root);
    lv_obj_add_flag(ind->root, LV_OBJ_FLAG_HIDDEN);
    return ind->root;
}

/* LVGL 9.2 draws, and finds taps on, the children of an overflow-visible object only up to its ext draw size
 * beyond its edges, so the hub needs room for the part of the badge that hangs below it. Only while the badge
 * shows: the size applies on every side, and would double the area a press on the hub redraws. */
static void on_hub_ext_draw(lv_event_t *e)
{
    if (s_state == LP_BATTERY_LOW) {
        lv_event_set_ext_draw_size(e, BADGE_H - BADGE_OVERLAP);
    }
}

void lpui_battery_badge(lv_obj_t *hub)
{
    indicator_t *ind = hub != NULL ? add_indicator() : NULL;
    if (ind == NULL) {
        return;
    }
    lv_obj_add_flag(hub, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_add_event_cb(hub, on_hub_ext_draw, LV_EVENT_REFR_EXT_DRAW_SIZE, NULL);
    ind->root = lpui_box(hub, BADGE_W, BADGE_H);
    lpui_fill(ind->root, UI_SURFACE, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    /* The hub's own pressed look: a press on the badge does not reach the hub's state. */
    lv_obj_set_style_bg_color(ind->root, lv_color_hex(UI_SURFACE_2), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(ind->root, 2, 0);
    lv_obj_set_style_border_color(ind->root, lv_color_hex(UI_LOSS), 0);
    /* Out of the hub's column layout, hanging from its bottom: BADGE_OVERLAP px inside the hub's border, so it
     * stays clear of the clock, the third line of the grown hub. */
    lv_obj_add_flag(ind->root, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(ind->root, LV_ALIGN_BOTTOM_MID, 0, BADGE_H - BADGE_OVERLAP);
    /* Part of it lies outside the hub, over the panels: a tap there must act on the hub, not change a life. */
    lv_obj_add_flag(ind->root, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(add_icon(ind, ind->root));
}

static void show(indicator_t *ind)
{
    const bool badge = ind->label == NULL;
    const bool visible = badge ? s_state == LP_BATTERY_LOW : s_state != LP_BATTERY_HIDDEN;
    lpui_set_flag(ind->root, LV_OBJ_FLAG_HIDDEN, !visible);
    if (badge) {
        /* After the flag, so the hub's area grows before the badge draws and shrinks after it is gone. */
        lv_obj_refresh_ext_draw_size(lv_obj_get_parent(ind->root));
    }
    if (!visible) {
        return;
    }
    const uint32_t color = s_state == LP_BATTERY_CHARGING ? UI_GAIN : s_state == LP_BATTERY_LOW ? UI_LOSS : UI_TEXT_2;
    lv_obj_set_style_image_recolor(ind->outline, lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(ind->fill, lv_color_hex(color), 0);
    lv_obj_set_width(ind->fill, LV_MAX(FILL_MIN, (s_percent * FILL_MAX + 50) / 100));
    if (!badge) {
        lpui_set_flag(ind->bolt, LV_OBJ_FLAG_HIDDEN, s_state != LP_BATTERY_CHARGING);
        lv_snprintf(ind->text, sizeof ind->text, "%u%%", (unsigned)s_percent);
        lv_label_set_text_static(ind->label, ind->text);
        lv_obj_set_style_text_color(ind->label, lv_color_hex(color), 0);
    }
}

bool lpui_battery_on_battery(void)
{
    return s_state == LP_BATTERY_NORMAL || s_state == LP_BATTERY_LOW;
}

static void read_and_show(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    lp_battery_t reading = {0};
    const bool have_reading = platform != NULL && platform->read_battery != NULL && platform->read_battery(&reading);
    const lp_battery_state_t state = lp_battery_state(have_reading ? &reading : NULL, s_state);
    const uint8_t percent = state == LP_BATTERY_HIDDEN ? 0 : reading.percent;
    if (lp_battery_empty(&s_empty_reads, have_reading ? &reading : NULL)) {
        lpui_power_battery_empty();
    } else if (state != LP_BATTERY_NORMAL && state != LP_BATTERY_LOW) {
        lpui_power_battery_ok();
    }
    if (state == LP_BATTERY_LOW && s_state != LP_BATTERY_LOW) {
        lpui_play_sound(LP_SOUND_ALERT);
    }
    if (state == s_state && percent == s_percent) {
        return;
    }
    s_state = state;
    s_percent = percent;
    for (uint8_t i = 0; i < s_count; i++) {
        show(&s_indicators[i]);
    }
}

static void on_read(lv_timer_t *timer)
{
    (void)timer;
    read_and_show();
}

void lpui_battery_start(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (platform == NULL || platform->read_battery == NULL) {
        return;
    }
    read_and_show();
    lv_timer_create(on_read, READ_MS, NULL);
}
