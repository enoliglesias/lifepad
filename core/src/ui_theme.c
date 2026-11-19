#include "ui_internal.h"

static const uint32_t k_palette[LP_COLOR_COUNT] = {
    [LP_COLOR_INDIGO] = 0x3d4fb0,
    [LP_COLOR_CRIMSON] = 0xb23a48,
    [LP_COLOR_EMERALD] = 0x1d7a5f,
    [LP_COLOR_VIOLET] = 0x7b45a6,
    [LP_COLOR_COPPER] = 0xa4531f,
    [LP_COLOR_OCEAN] = 0x0f6e8c,
    [LP_COLOR_ROSE] = 0xa83d78,
    [LP_COLOR_GRAPHITE] = 0x4a5260,
};

static const char *const k_palette_names[LP_COLOR_COUNT] = {
    [LP_COLOR_INDIGO] = "indigo",
    [LP_COLOR_CRIMSON] = "crimson",
    [LP_COLOR_EMERALD] = "emerald",
    [LP_COLOR_VIOLET] = "violet",
    [LP_COLOR_COPPER] = "copper",
    [LP_COLOR_OCEAN] = "ocean",
    [LP_COLOR_ROSE] = "rose",
    [LP_COLOR_GRAPHITE] = "graphite",
};

/* Shared by every button of a kind; LVGL keeps pointers to them, so they live for the whole program. */
static lv_style_t s_btn[UI_BTN_KIND_COUNT];
static lv_style_t s_btn_pressed[UI_BTN_KIND_COUNT];
static lv_style_t s_btn_checked[UI_BTN_KIND_COUNT];
static lv_style_t s_btn_disabled;

static bool is_color(lp_color_t color)
{
    return (unsigned)color < (unsigned)LP_COLOR_COUNT;
}

lv_color_t lpui_palette_color(lp_color_t color)
{
    return lv_color_hex(is_color(color) ? k_palette[color] : UI_LINE);
}

const char *lpui_palette_name(lp_color_t color)
{
    return is_color(color) ? k_palette_names[color] : "";
}

lv_color_t lpui_seat_color(uint8_t seat)
{
    if (seat >= LP_MAX_PLAYERS) {
        return lv_color_hex(UI_LINE);
    }
    return lpui_palette_color(lpui_state.settings->seat_color[seat]);
}

static void init_button_style(lpui_btn_kind_t kind, uint32_t bg, uint32_t pressed_bg, uint32_t text, int32_t radius)
{
    lv_style_t *s = &s_btn[kind];
    lv_style_init(s);
    lv_style_set_bg_color(s, lv_color_hex(bg));
    lv_style_set_bg_opa(s, LV_OPA_COVER);
    lv_style_set_radius(s, radius);
    lv_style_set_text_color(s, lv_color_hex(text));

    lv_style_t *p = &s_btn_pressed[kind];
    lv_style_init(p);
    lv_style_set_bg_color(p, lv_color_hex(pressed_bg));

    lv_style_init(&s_btn_checked[kind]);
}

void lpui_theme_init(void)
{
    /* Assigned here rather than in the generated files: under MSVC LVGL is a DLL, and the address of
     * a DLL's data is not a constant initializer. The built-ins supply the LV_SYMBOL_* glyphs. */
    lp_font_value_28.fallback = &lv_font_montserrat_28;
    lp_font_bold_14.fallback = &lv_font_montserrat_14;
    lp_font_bold_16.fallback = &lv_font_montserrat_16;
    lp_font_bold_18.fallback = &lv_font_montserrat_18;

    init_button_style(UI_BTN_PRIMARY, UI_ACCENT, UI_ACCENT_PRESSED, UI_ON_ACCENT, 14);
    init_button_style(UI_BTN_SECONDARY, UI_SURFACE_2, UI_LINE, UI_TEXT, 14);
    init_button_style(UI_BTN_CARD, UI_SURFACE, UI_SURFACE_2, UI_TEXT, 14);
    init_button_style(UI_BTN_CIRCLE, UI_SURFACE, UI_SURFACE_2, UI_TEXT, LV_RADIUS_CIRCLE);
    init_button_style(UI_BTN_TILE, UI_SURFACE_2, UI_LINE, UI_TEXT, 14);
    init_button_style(UI_BTN_ROW, UI_SURFACE, UI_SURFACE_2, UI_TEXT, 14);
    init_button_style(UI_BTN_SEGMENT, UI_SURFACE_2, UI_LINE, UI_TEXT_2, 10);

    lv_style_set_border_width(&s_btn[UI_BTN_CARD], 2);
    lv_style_set_border_color(&s_btn[UI_BTN_CARD], lv_color_hex(UI_LINE));
    lv_style_set_border_color(&s_btn_checked[UI_BTN_CARD], lv_color_hex(UI_ACCENT));
    lv_style_set_bg_color(&s_btn_checked[UI_BTN_CARD], lv_color_hex(UI_SURFACE_2));

    lv_style_set_border_width(&s_btn[UI_BTN_CIRCLE], 2);
    lv_style_set_border_color(&s_btn[UI_BTN_CIRCLE], lv_color_hex(UI_LINE));
    lv_style_set_bg_color(&s_btn_checked[UI_BTN_CIRCLE], lv_color_hex(UI_ACCENT));
    lv_style_set_border_color(&s_btn_checked[UI_BTN_CIRCLE], lv_color_hex(UI_ACCENT));
    lv_style_set_text_color(&s_btn_checked[UI_BTN_CIRCLE], lv_color_hex(UI_ON_ACCENT));

    lv_style_set_bg_color(&s_btn_checked[UI_BTN_SEGMENT], lv_color_hex(UI_ACCENT));
    lv_style_set_text_color(&s_btn_checked[UI_BTN_SEGMENT], lv_color_hex(UI_ON_ACCENT));

    /* Opacities instead of the `opa` property: `opa` would render each disabled button through a layer. */
    lv_style_init(&s_btn_disabled);
    lv_style_set_bg_opa(&s_btn_disabled, LV_OPA_40);
    lv_style_set_border_opa(&s_btn_disabled, LV_OPA_40);
    lv_style_set_text_opa(&s_btn_disabled, LV_OPA_40);
}

lv_obj_t *lpui_box(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

void lpui_fill(lv_obj_t *obj, uint32_t color, lv_opa_t opa, int32_t radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, opa, 0);
    lv_obj_set_style_radius(obj, radius, 0);
}

lv_obj_t *lpui_screen_create(void)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(screen, UI_BG, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    return screen;
}

lv_obj_t *lpui_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    return label;
}

lv_obj_t *lpui_button(lv_obj_t *parent, lpui_btn_kind_t kind, int32_t w, int32_t h, lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *btn = lpui_box(parent, w, h);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_style(btn, &s_btn[kind], 0);
    lv_obj_add_style(btn, &s_btn_pressed[kind], LV_STATE_PRESSED);
    lv_obj_add_style(btn, &s_btn_checked[kind], LV_STATE_CHECKED);
    lv_obj_add_style(btn, &s_btn_disabled, LV_STATE_DISABLED);
    if (cb != NULL) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);
    }
    return btn;
}

lv_obj_t *lpui_button_text(lv_obj_t *button, const lv_font_t *font, const char *text)
{
    /* No text color here: the label inherits the button's, which changes with its state. */
    lv_obj_t *label = lv_label_create(button);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return label;
}

lv_obj_t *lpui_image(lv_obj_t *parent, const lv_image_dsc_t *src, uint32_t color)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, src);
    lv_obj_set_style_image_recolor(img, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
    return img;
}

lv_obj_t *lpui_switch(lv_obj_t *parent, bool on)
{
    lv_obj_t *sw = lv_switch_create(parent);
    lv_obj_set_size(sw, 52, 30);
    lv_obj_remove_flag(sw, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(sw, lv_color_hex(UI_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_hex(UI_ACCENT),
                              (lv_style_selector_t)LV_PART_INDICATOR | (lv_style_selector_t)LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, lv_color_hex(UI_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(sw, -3, LV_PART_KNOB);
    if (on) {
        lv_obj_add_state(sw, LV_STATE_CHECKED);
    }
    return sw;
}

lv_obj_t *lpui_bar(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *bar = lpui_box(parent, w, h);
    lpui_fill(bar, 0xffffff, 184, h / 2);
    return bar;
}

void lpui_set_flag(lv_obj_t *obj, lv_obj_flag_t flag, bool on)
{
    if (on) {
        lv_obj_add_flag(obj, flag);
    } else {
        lv_obj_remove_flag(obj, flag);
    }
}

static lv_obj_t *eyebrow_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lpui_label(parent, &lv_font_montserrat_12, UI_TEXT_2, text);
    lv_obj_set_style_text_letter_space(label, 3, 0);
    return label;
}

void lpui_page_header(lv_obj_t *page, const char *eyebrow, const char *title)
{
    lv_obj_set_pos(eyebrow_label(page, eyebrow), 40, 40);
    lv_obj_t *head = lpui_label(page, &lp_font_title_34, UI_TEXT, title);
    lv_obj_set_pos(head, 40, 56);
}

lv_obj_t *lpui_brand_eyebrow(lv_obj_t *page)
{
    lv_obj_t *row = lpui_box(page, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_image_set_src(lv_image_create(row), &lp_logo_16);
    eyebrow_label(row, "LIFEPAD");
    /* On the other pages' eyebrow line: LVGL puts the 15 px text at the top of the 16 px row, so the logo
     * reaches a pixel below the text. */
    lv_obj_set_pos(row, 40, 40);
    return row;
}

lv_obj_t *lpui_sub_header(lv_obj_t *screen, const char *title, lv_event_cb_t back_cb)
{
    lv_obj_t *back = lpui_button(screen, UI_BTN_ROW, 56, 56, back_cb, NULL);
    lv_obj_set_pos(back, 40, 24);
    lpui_button_text(back, &lv_font_montserrat_28, LV_SYMBOL_LEFT);
    lv_obj_t *head = lpui_label(screen, &lp_font_title_34, UI_TEXT, title);
    lv_obj_set_pos(head, 110, 31);
    return head;
}
