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
/* Settings -> Battery, laid out like the microSD card screen. */
#define CONTENT_X 40
#define CONTENT_W 400
#define SWITCH_Y 100
#define KV_Y 172
#define KV_STEP 31
#define KV_ROWS 3
#define NOTE_GAP 14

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
/* The level shown (lp_battery_shown), and what it holds. */
static uint8_t s_percent;
static lp_battery_held_t s_held;
/* The host's last reading, before Battery fitted applies: the Battery screen shows it as read. */
static lp_battery_t s_reading;
static bool s_have_reading;

/* Settings -> Battery and its tile on the Settings page. */
typedef struct {
    lv_obj_t *key;
    lv_obj_t *value;
    lv_obj_t *line;
} kv_row_t;

static lv_obj_t *s_tile_label;
static lv_obj_t *s_switch;
static kv_row_t s_rows[KV_ROWS];
static lv_obj_t *s_note;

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
        /* On external power the board reads the charger, not the cell: the bolt replaces the number. */
        const bool charging = s_state == LP_BATTERY_CHARGING;
        lpui_set_flag(ind->bolt, LV_OBJ_FLAG_HIDDEN, !charging);
        lpui_set_flag(ind->label, LV_OBJ_FLAG_HIDDEN, charging);
        lv_snprintf(ind->text, sizeof ind->text, "%u%%", (unsigned)s_percent);
        lv_label_set_text_static(ind->label, ind->text);
        lv_obj_set_style_text_color(ind->label, lv_color_hex(color), 0);
    }
}

bool lpui_battery_on_battery(void)
{
    return s_state == LP_BATTERY_NORMAL || s_state == LP_BATTERY_LOW;
}

static bool fitted(void)
{
    return lpui_state.settings->battery_fitted;
}

/* "3.95 V", or a dash without a voltage. */
static void set_volts(lv_obj_t *label, uint16_t mv)
{
    if (mv == 0) {
        lv_label_set_text(label, "-");
        return;
    }
    const unsigned centivolts = (mv + 5u) / 10u;
    lpui_set_text_fmt(label, lpui_text(LP_TEXT_BATTERY_VOLTS), centivolts / 100u, centivolts % 100u);
}

static void set_row(uint8_t at, lp_text_t key, lp_text_t value)
{
    lpui_set_text(s_rows[at].key, key);
    if (value != UI_NO_TEXT) {
        lpui_set_text(s_rows[at].value, value);
    }
}

/* The tile's caption and the Battery screen, from the last reading and the level shown. */
static void refresh_views(void)
{
    const bool readable = s_have_reading && s_reading.present && s_reading.percent <= 100;
    if (s_tile_label != NULL) {
        if (!fitted()) {
            lpui_set_text(s_tile_label, LP_TEXT_BATTERY_SUB_OFF);
        } else if (!readable) {
            lpui_set_text(s_tile_label, LP_TEXT_BATTERY_NO_READING);
        } else if (s_reading.external_power) {
            lpui_set_text(s_tile_label, LP_TEXT_BATTERY_CHARGING);
        } else {
            lpui_set_text_fmt(s_tile_label, lpui_text(LP_TEXT_BATTERY_PERCENT), (unsigned)s_percent);
        }
    }
    if (s_switch == NULL) {
        return;
    }
    lv_obj_set_state(s_switch, LV_STATE_CHECKED, fitted());
    if (!s_have_reading) {
        set_row(0, LP_TEXT_BATTERY_LEVEL, LP_TEXT_BATTERY_NO_READING);
        lv_label_set_text(s_rows[1].value, "-");
        lv_label_set_text(s_rows[2].value, "-");
    } else {
        set_row(0, LP_TEXT_BATTERY_LEVEL, UI_NO_TEXT);
        if (s_reading.external_power) {
            lpui_set_text(s_rows[0].value, LP_TEXT_BATTERY_NOT_MEASURED);
        } else if (readable) {
            lpui_set_text_fmt(s_rows[0].value, lpui_text(LP_TEXT_BATTERY_PERCENT), (unsigned)s_percent);
        } else {
            lv_label_set_text(s_rows[0].value, "-");
        }
        set_volts(s_rows[1].value, s_reading.mv);
        lpui_set_text(s_rows[2].value,
                      s_reading.external_power ? LP_TEXT_BATTERY_FROM_COMPUTER : LP_TEXT_BATTERY_NOT_CHARGING);
    }
    set_row(1, LP_TEXT_BATTERY_VOLTAGE, UI_NO_TEXT);
    set_row(2, LP_TEXT_BATTERY_CHARGING, UI_NO_TEXT);
    for (uint8_t i = 0; i < KV_ROWS; i++) {
        lpui_set_flag(s_rows[i].key, LV_OBJ_FLAG_HIDDEN, !fitted());
        lpui_set_flag(s_rows[i].value, LV_OBJ_FLAG_HIDDEN, !fitted());
        lpui_set_flag(s_rows[i].line, LV_OBJ_FLAG_HIDDEN, !fitted() || i + 1 >= KV_ROWS);
    }
    lpui_set_text(s_note, fitted() ? LP_TEXT_BATTERY_NOTE_ON : LP_TEXT_BATTERY_NOTE_OFF);
    lv_obj_set_y(s_note, fitted() ? KV_Y + KV_ROWS * KV_STEP + NOTE_GAP : KV_Y);
}

/* Shows the last reading as Battery fitted says. Only a new reading (`fresh`) counts towards an empty battery, so
 * redrawing after the setting changed does not bring the battery empty card closer. */
static void update(bool fresh)
{
    const lp_battery_t reading = lp_battery_as_fitted(&s_reading, fitted());
    const lp_battery_t *seen = s_have_reading ? &reading : NULL;
    /* The number and the badge follow the steady level; the countdown follows the smoothed reading itself, so a
     * level held low by a dip cannot start it. A percent above 100 stays as read, so the state hides it. */
    lp_battery_t steady = reading;
    const uint8_t shown = lp_battery_shown(&s_held, seen);
    steady.percent = reading.percent > 100 ? reading.percent : shown;
    const lp_battery_state_t state = lp_battery_state(seen != NULL ? &steady : NULL, s_state);
    const uint8_t percent = state == LP_BATTERY_HIDDEN ? 0 : steady.percent;
    if (fresh && lp_battery_empty(&s_empty_reads, seen)) {
        lpui_power_battery_empty();
    } else if (state != LP_BATTERY_NORMAL && state != LP_BATTERY_LOW) {
        /* A redraw skips lp_battery_empty, so the count restarts here once the battery stops counting (Battery
         * fitted turned off). */
        s_empty_reads = 0;
        lpui_power_battery_ok();
    }
    if (state == LP_BATTERY_LOW && s_state != LP_BATTERY_LOW) {
        lpui_play_sound(LP_SOUND_ALERT);
    }
    const bool changed = state != s_state || percent != s_percent;
    s_state = state;
    s_percent = percent;
    refresh_views();
    if (!changed) {
        return;
    }
    for (uint8_t i = 0; i < s_count; i++) {
        show(&s_indicators[i]);
    }
}

static void read_and_show(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    lp_battery_t reading = {0};
    s_have_reading = platform != NULL && platform->read_battery != NULL && platform->read_battery(&reading);
    s_reading = s_have_reading ? reading : (lp_battery_t){0};
    update(true);
}

static void on_read(lv_timer_t *timer)
{
    (void)timer;
    read_and_show();
}

void lpui_battery_refresh(void)
{
    update(false);
}

static void on_fitted(lv_event_t *e)
{
    (void)e;
    lpui_state.settings->battery_fitted = !lpui_state.settings->battery_fitted;
    update(false);
}

void lpui_battery_build(lv_obj_t *screen, lv_event_cb_t on_back)
{
    lpui_sub_header(screen, LP_TEXT_BATTERY, on_back);
    /* The whole row is the touch target; the switch only shows the state. */
    lv_obj_t *row = lpui_button(screen, UI_BTN_ROW, CONTENT_W, 58, on_fitted, NULL);
    lv_obj_set_pos(row, CONTENT_X, SWITCH_Y);
    lv_obj_t *name = lpui_label_text(row, &lp_font_bold_16, UI_TEXT, LP_TEXT_BATTERY_FITTED);
    lv_obj_set_pos(name, 16, 9);
    lv_obj_t *detail = lpui_label_text(row, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_BATTERY_FITTED_SUB);
    lv_obj_set_pos(detail, 16, 32);
    s_switch = lpui_switch(row, false);
    lv_obj_align(s_switch, LV_ALIGN_RIGHT_MID, -16, 0);
    for (uint8_t i = 0; i < KV_ROWS; i++) {
        const int32_t y = KV_Y + i * KV_STEP;
        s_rows[i].key = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(s_rows[i].key, CONTENT_X + 2, y + 6);
        s_rows[i].value = lpui_label(screen, &lp_font_bold_14, UI_TEXT, "");
        lv_obj_align(s_rows[i].value, LV_ALIGN_TOP_RIGHT, -(CONTENT_X + 2), y + 6);
        s_rows[i].line = lpui_box(screen, CONTENT_W, 1);
        lpui_fill(s_rows[i].line, UI_LINE, LV_OPA_COVER, 0);
        lv_obj_set_pos(s_rows[i].line, CONTENT_X, y + KV_STEP - 1);
    }
    s_note = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(s_note, CONTENT_W);
    lv_label_set_long_mode(s_note, LV_LABEL_LONG_WRAP);
    lv_obj_set_x(s_note, CONTENT_X);
    refresh_views();
}

void lpui_battery_set_status_label(lv_obj_t *label)
{
    s_tile_label = label;
    refresh_views();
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
