#include "ui_internal.h"

#define CONTENT_W 400

typedef enum {
    TOGGLE_POISON,
    TOGGLE_COMMANDER_DAMAGE,
    TOGGLE_DAMAGE_LOWERS_LIFE,
    TOGGLE_TURN_COUNTER,
    TOGGLE_MONARCH,
    TOGGLE_DIM,
    TOGGLE_AWAKE,
    TOGGLE_COUNT
} toggle_t;

static lv_obj_t *s_screens[UI_SETTINGS_COUNT];

static lv_obj_t *s_tabs[LP_MAX_PLAYERS];
static lv_obj_t *s_swatches[LP_COLOR_COUNT];
static lv_obj_t *s_swatch_checks[LP_COLOR_COUNT];
static lv_obj_t *s_color_label;
static uint8_t s_color_seat;

static lv_obj_t *s_brightness;
static lv_obj_t *s_sleep_options[LP_SLEEP_OPTION_COUNT];
static lv_obj_t *s_switches[TOGGLE_COUNT];

/* LVGL keeps user_data pointers, so every context is static. */
static uint8_t s_tab_ctx[LP_MAX_PLAYERS] = {0, 1, 2, 3};
static lp_color_t s_swatch_ctx[LP_COLOR_COUNT];
static uint8_t s_sleep_ctx[LP_SLEEP_OPTION_COUNT];
static toggle_t s_toggle_ctx[TOGGLE_COUNT];

static bool toggle_value(toggle_t toggle)
{
    const lp_settings_t *s = lpui_state.settings;
    switch (toggle) {
    case TOGGLE_POISON:
        return lp_settings_rule(s, LP_RULE_POISON);
    case TOGGLE_COMMANDER_DAMAGE:
        return lp_settings_rule(s, LP_RULE_COMMANDER_DAMAGE);
    case TOGGLE_DAMAGE_LOWERS_LIFE:
        return lp_settings_rule(s, LP_RULE_DAMAGE_LOWERS_LIFE);
    case TOGGLE_TURN_COUNTER:
        return lp_settings_rule(s, LP_RULE_TURN_COUNTER);
    case TOGGLE_MONARCH:
        return lp_settings_rule(s, LP_RULE_MONARCH);
    case TOGGLE_DIM:
        return s->dim_when_idle;
    case TOGGLE_AWAKE:
        return s->stay_awake_in_game;
    default:
        return false;
    }
}

static void set_toggle(toggle_t toggle, bool on)
{
    lp_settings_t *s = lpui_state.settings;
    switch (toggle) {
    case TOGGLE_POISON:
        lp_settings_set_rule(s, LP_RULE_POISON, on);
        break;
    case TOGGLE_COMMANDER_DAMAGE:
        lp_settings_set_rule(s, LP_RULE_COMMANDER_DAMAGE, on);
        break;
    case TOGGLE_DAMAGE_LOWERS_LIFE:
        lp_settings_set_rule(s, LP_RULE_DAMAGE_LOWERS_LIFE, on);
        break;
    case TOGGLE_TURN_COUNTER:
        lp_settings_set_rule(s, LP_RULE_TURN_COUNTER, on);
        break;
    case TOGGLE_MONARCH:
        lp_settings_set_rule(s, LP_RULE_MONARCH, on);
        break;
    case TOGGLE_DIM:
        s->dim_when_idle = on;
        break;
    case TOGGLE_AWAKE:
        s->stay_awake_in_game = on;
        break;
    default:
        break;
    }
}

static void on_back(lv_event_t *e)
{
    (void)e;
    lpui_show_menu();
}

static void on_toggle(lv_event_t *e)
{
    const toggle_t toggle = *(const toggle_t *)lv_event_get_user_data(e);
    set_toggle(toggle, !toggle_value(toggle));
    lv_obj_set_state(s_switches[toggle], LV_STATE_CHECKED, toggle_value(toggle));
}

/* The whole row is the touch target; the switch only shows the state. */
static void add_switch_row(lv_obj_t *screen, int32_t y, toggle_t toggle, const char *title, const char *sub)
{
    lv_obj_t *row = lpui_button(screen, UI_BTN_ROW, CONTENT_W, 58, on_toggle, &s_toggle_ctx[toggle]);
    lv_obj_set_pos(row, 40, y);
    lv_obj_t *name = lpui_label(row, &lp_font_bold_16, UI_TEXT, title);
    if (sub != NULL) {
        lv_obj_set_pos(name, 16, 9);
        lv_obj_t *detail = lpui_label(row, &lv_font_montserrat_12, UI_TEXT_2, sub);
        lv_obj_set_pos(detail, 16, 32);
    } else {
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);
    }
    s_switches[toggle] = lpui_switch(row, false);
    lv_obj_align(s_switches[toggle], LV_ALIGN_RIGHT_MID, -16, 0);
}

static lv_obj_t *add_caption(lv_obj_t *screen, const char *text, int32_t y)
{
    lv_obj_t *label = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, text);
    lv_obj_set_pos(label, 40, y);
    return label;
}

/* ---------- Player colors ---------- */

static void refresh_colors(void)
{
    const lp_settings_t *s = lpui_state.settings;
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        lv_obj_set_style_bg_color(s_tabs[seat], lpui_seat_color(seat), 0);
        lv_obj_set_style_outline_width(s_tabs[seat], seat == s_color_seat ? 2 : 0, 0);
    }
    lv_label_set_text_fmt(s_color_label, "Color for Player %u", (unsigned)s_color_seat + 1);
    for (int c = 0; c < LP_COLOR_COUNT; c++) {
        bool taken = false;
        for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
            taken |= seat != s_color_seat && s->seat_color[seat] == (lp_color_t)c;
        }
        const bool selected = s->seat_color[s_color_seat] == (lp_color_t)c;
        lv_obj_set_style_outline_width(s_swatches[c], selected ? 2 : 0, 0);
        lv_obj_set_style_bg_opa(s_swatches[c], taken ? 115 : LV_OPA_COVER, 0);
        lpui_set_flag(s_swatch_checks[c], LV_OBJ_FLAG_HIDDEN, !selected);
    }
}

static void on_tab(lv_event_t *e)
{
    s_color_seat = *(const uint8_t *)lv_event_get_user_data(e);
    refresh_colors();
}

static void on_swatch(lv_event_t *e)
{
    lp_settings_set_seat_color(lpui_state.settings, s_color_seat, *(const lp_color_t *)lv_event_get_user_data(e));
    refresh_colors();
}

static void style_selectable(lv_obj_t *obj)
{
    lv_obj_set_style_outline_color(obj, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_outline_pad(obj, 3, 0);
    lv_obj_set_style_outline_width(obj, 0, 0);
}

static void build_colors(lv_obj_t *screen)
{
    lpui_sub_header(screen, "Player colors", on_back);
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        lv_obj_t *tab = lpui_button(screen, UI_BTN_SECONDARY, 94, 56, on_tab, &s_tab_ctx[seat]);
        lv_obj_set_pos(tab, 40 + seat * 102, 100);
        style_selectable(tab);
        lv_label_set_text_fmt(lpui_button_text(tab, &lp_font_bold_14, ""), "P%u", (unsigned)seat + 1);
        s_tabs[seat] = tab;
    }
    s_color_label = add_caption(screen, "", 172);
    for (int c = 0; c < LP_COLOR_COUNT; c++) {
        s_swatch_ctx[c] = (lp_color_t)c;
        lv_obj_t *swatch = lpui_button(screen, UI_BTN_SECONDARY, 92, 70, on_swatch, &s_swatch_ctx[c]);
        lv_obj_set_pos(swatch, 40 + (c % 4) * 102, 196 + (c / 4) * 80);
        lv_obj_set_style_bg_color(swatch, lpui_palette_color((lp_color_t)c), 0);
        style_selectable(swatch);
        lpui_button_text(swatch, &lv_font_montserrat_12, lpui_palette_name((lp_color_t)c));
        s_swatch_checks[c] = lpui_label(swatch, &lv_font_montserrat_16, UI_TEXT, LV_SYMBOL_OK);
        lv_obj_align(s_swatch_checks[c], LV_ALIGN_TOP_RIGHT, -8, 6);
        s_swatches[c] = swatch;
    }
    lv_obj_t *note = lpui_label(screen, &lv_font_montserrat_12, UI_TEXT_2,
                              "Dimmed colors belong to another seat; picking one swaps the two.");
    lv_obj_set_width(note, CONTENT_W);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(note, 40, 364);
}

/* ---------- Display ---------- */

static void on_brightness(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    if (lp_settings_set_brightness(lpui_state.settings, (uint8_t)lv_slider_get_value(slider))) {
        lpui_apply_brightness();
    }
}

static void on_sleep(lv_event_t *e)
{
    const uint8_t index = *(const uint8_t *)lv_event_get_user_data(e);
    lp_settings_set_sleep_minutes(lpui_state.settings, lp_settings_sleep_option(index));
    for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
        lv_obj_set_state(s_sleep_options[i], LV_STATE_CHECKED, i == index);
    }
}

static void build_display(lv_obj_t *screen)
{
    lpui_sub_header(screen, "Display", on_back);
    add_caption(screen, "Brightness", 100);
    s_brightness = lv_slider_create(screen);
    lv_obj_set_size(s_brightness, CONTENT_W - 32, 8);
    lv_obj_set_pos(s_brightness, 56, 150);
    lv_slider_set_range(s_brightness, LP_BRIGHTNESS_MIN, LP_BRIGHTNESS_MAX);
    lv_obj_set_ext_click_area(s_brightness, 24);
    lv_obj_set_style_bg_color(s_brightness, lv_color_hex(UI_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_brightness, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_brightness, lv_color_hex(UI_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_brightness, lv_color_hex(UI_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_brightness, 12, LV_PART_KNOB);
    lv_obj_add_event_cb(s_brightness, on_brightness, LV_EVENT_VALUE_CHANGED, NULL);

    add_caption(screen, "Sleep after", 194);
    lv_obj_t *segments = lpui_box(screen, CONTENT_W, 56);
    lv_obj_set_pos(segments, 40, 218);
    lpui_fill(segments, UI_SURFACE_2, LV_OPA_COVER, 14);
    lv_obj_set_style_pad_all(segments, 4, 0);
    lv_obj_set_style_pad_column(segments, 4, 0);
    lv_obj_set_flex_flow(segments, LV_FLEX_FLOW_ROW);
    for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
        s_sleep_ctx[i] = i;
        lv_obj_t *option = lpui_button(segments, UI_BTN_SEGMENT, 0, 48, on_sleep, &s_sleep_ctx[i]);
        lv_obj_set_flex_grow(option, 1);
        const uint8_t minutes = lp_settings_sleep_option(i);
        lv_obj_t *text = lpui_button_text(option, &lp_font_bold_14, "Never");
        if (minutes > 0) {
            lv_label_set_text_fmt(text, "%u min", (unsigned)minutes);
        }
        s_sleep_options[i] = option;
    }

    add_switch_row(screen, 290, TOGGLE_DIM, "Dim when idle", "After 1 min without touches");
    add_switch_row(screen, 356, TOGGLE_AWAKE, "Stay awake during a game", NULL);
}

/* ---------- Game rules ---------- */

static void build_rules(lv_obj_t *screen)
{
    lpui_sub_header(screen, "Game rules", on_back);
    add_switch_row(screen, 100, TOGGLE_POISON, "Poison counters", "Off by default");
    add_switch_row(screen, 166, TOGGLE_COMMANDER_DAMAGE, "Commander damage", "Commander games only");
    add_switch_row(screen, 232, TOGGLE_DAMAGE_LOWERS_LIFE, "Commander damage lowers life", NULL);
    add_switch_row(screen, 298, TOGGLE_TURN_COUNTER, "Turn counter on the hub", "Off: the hub shows a menu icon");
    add_switch_row(screen, 364, TOGGLE_MONARCH, "Monarch", NULL);
}

/* ---------- About ---------- */

static void build_about(lv_obj_t *screen)
{
    lpui_sub_header(screen, "About", on_back);
    lv_obj_t *name = lpui_label(screen, &lp_font_value_28, UI_TEXT, "Lifepad");
    lv_obj_set_pos(name, 40, 104);
    lv_obj_t *version = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "Version " UI_VERSION);
    lv_obj_set_pos(version, 40, 142);

    static const char *const k_lines[] = {
        "A life counter for tabletop card games on the Waveshare ESP32-S3-Touch-LCD-4.",
        "Made by Enol Iglesias. MIT License.",
        "Built with LVGL (MIT) and the Montserrat font (SIL Open Font License 1.1).",
    };
    lv_obj_t *above = version;
    for (size_t i = 0; i < sizeof k_lines / sizeof k_lines[0]; i++) {
        lv_obj_t *line = lpui_label(screen, &lp_font_bold_14, UI_TEXT, k_lines[i]);
        lv_obj_set_width(line, CONTENT_W);
        lv_label_set_long_mode(line, LV_LABEL_LONG_WRAP);
        lv_obj_align_to(line, above, LV_ALIGN_OUT_BOTTOM_LEFT, 0, i == 0 ? 28 : 16);
        above = line;
    }
}

/* ---------- Public ---------- */

void lpui_settings_refresh(lpui_settings_screen_t screen)
{
    const lp_settings_t *s = lpui_state.settings;
    switch (screen) {
    case UI_SETTINGS_COLORS:
        refresh_colors();
        break;
    case UI_SETTINGS_DISPLAY:
        lv_slider_set_value(s_brightness, s->brightness, LV_ANIM_OFF);
        for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
            lv_obj_set_state(s_sleep_options[i], LV_STATE_CHECKED, lp_settings_sleep_option(i) == s->sleep_minutes);
        }
        break;
    default:
        break;
    }
    for (int t = 0; t < TOGGLE_COUNT; t++) {
        lv_obj_set_state(s_switches[t], LV_STATE_CHECKED, toggle_value((toggle_t)t));
    }
}

lv_obj_t *lpui_settings_screen(lpui_settings_screen_t screen)
{
    return s_screens[(unsigned)screen < UI_SETTINGS_COUNT ? screen : UI_SETTINGS_ABOUT];
}

void lpui_settings_create(void)
{
    for (int t = 0; t < TOGGLE_COUNT; t++) {
        s_toggle_ctx[t] = (toggle_t)t;
    }
    for (int i = 0; i < UI_SETTINGS_COUNT; i++) {
        s_screens[i] = lpui_screen_create();
    }
    build_colors(s_screens[UI_SETTINGS_COLORS]);
    build_display(s_screens[UI_SETTINGS_DISPLAY]);
    build_rules(s_screens[UI_SETTINGS_RULES]);
    build_about(s_screens[UI_SETTINGS_ABOUT]);
}
