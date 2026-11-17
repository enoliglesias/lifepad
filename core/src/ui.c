#include "lifepad/ui.h"

#include "lvgl.h"

#define PANEL_COUNT 2
#define BUTTONS_PER_PANEL 4

typedef struct {
    lp_game_t *game;
    uint8_t player;
    int delta;
    lv_obj_t *life_label;
} adjust_ctx_t;

static const int k_deltas[BUTTONS_PER_PANEL] = {-5, -1, 1, 5};
static const int k_button_x[BUTTONS_PER_PANEL] = {-165, -55, 55, 165};

/* LVGL keeps the user_data pointer, so contexts must live for the whole program. */
static adjust_ctx_t s_ctx[PANEL_COUNT][BUTTONS_PER_PANEL];

static void on_adjust(lv_event_t *e)
{
    const adjust_ctx_t *ctx = lv_event_get_user_data(e);
    if (lp_game_adjust(ctx->game, ctx->player, ctx->delta)) {
        lv_label_set_text_fmt(ctx->life_label, "%d", lp_game_life(ctx->game, ctx->player));
    }
}

static void add_adjust_button(lv_obj_t *panel, adjust_ctx_t *ctx, int slot)
{
    lv_obj_t *btn = lv_button_create(panel);
    lv_obj_set_size(btn, 100, 70);
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, k_button_x[slot], -10);
    lv_obj_add_event_cb(btn, on_adjust, LV_EVENT_CLICKED, ctx);

    lv_obj_t *text = lv_label_create(btn);
    lv_label_set_text_fmt(text, "%+d", ctx->delta);
    lv_obj_set_style_text_font(text, &lv_font_montserrat_28, 0);
    lv_obj_center(text);
}

static void build_panel(lv_obj_t *screen, lp_game_t *game, uint8_t player, bool flipped, lv_color_t color)
{
    const int32_t h = LP_SCREEN_H / PANEL_COUNT;

    lv_obj_t *panel = lv_obj_create(screen);
    lv_obj_set_size(panel, LP_SCREEN_W, h);
    lv_obj_set_pos(panel, 0, flipped ? 0 : h);
    lv_obj_set_style_radius(panel, 0, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_pad_all(panel, 0, 0);
    lv_obj_set_style_bg_color(panel, color, 0);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    /* The opponent sits on the other side of the table, so their half is upside down. */
    if (flipped) {
        lv_obj_set_style_transform_pivot_x(panel, LP_SCREEN_W / 2, 0);
        lv_obj_set_style_transform_pivot_y(panel, h / 2, 0);
        lv_obj_set_style_transform_rotation(panel, 1800, 0);
    }

    lv_obj_t *life = lv_label_create(panel);
    lv_label_set_text_fmt(life, "%d", lp_game_life(game, player));
    lv_obj_set_style_text_font(life, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(life, lv_color_white(), 0);
    lv_obj_align(life, LV_ALIGN_CENTER, 0, -40);

    for (int i = 0; i < BUTTONS_PER_PANEL; i++) {
        adjust_ctx_t *ctx = &s_ctx[player][i];
        ctx->game = game;
        ctx->player = player;
        ctx->delta = k_deltas[i];
        ctx->life_label = life;
        add_adjust_button(panel, ctx, i);
    }
}

void lp_ui_create(lp_game_t *game)
{
    lv_obj_t *screen = lv_screen_active();
    build_panel(screen, game, 0, false, lv_palette_darken(LV_PALETTE_BLUE, 3));
    build_panel(screen, game, 1, true, lv_palette_darken(LV_PALETTE_RED, 3));
}
