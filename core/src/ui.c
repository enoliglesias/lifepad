#include "lifepad/ui.h"

#include "lifepad/format.h"
#include "lvgl.h"

#define BUTTONS_PER_PANEL 4
#define MIN_TABLE_PLAYERS 2
#define TABLE_COUNT (LP_MAX_PLAYERS - MIN_TABLE_PLAYERS + 1)
#define HALF_W (LP_SCREEN_W / 2)
#define HALF_H (LP_SCREEN_H / 2)
#define HOME_SIZE 60

/* The only format with a choice of player count; the players screen is built for it. */
#define PLAYERS_SCREEN_FORMAT LP_FORMAT_COMMANDER

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    bool flipped;
} panel_rect_t;

typedef struct {
    int32_t w;
    int32_t h;
    int32_t x[BUTTONS_PER_PANEL];
    int32_t y[BUTTONS_PER_PANEL];
    lv_align_t label_align;
    int32_t label_y;
} panel_layout_t;

typedef struct {
    uint8_t player;
    int delta;
} adjust_ctx_t;

typedef struct {
    lv_obj_t *screen;
    lv_obj_t *life_labels[LP_MAX_PLAYERS];
} table_t;

static const int k_deltas[BUTTONS_PER_PANEL] = {-5, -1, 1, 5};

/* Players are numbered counter-clockwise from the bottom edge so the order goes around the table. */
static const panel_rect_t k_tables[TABLE_COUNT][LP_MAX_PLAYERS] = {
    {
        {0, HALF_H, LP_SCREEN_W, HALF_H, false},
        {0, 0, LP_SCREEN_W, HALF_H, true},
    },
    {
        {0, HALF_H, LP_SCREEN_W, HALF_H, false},
        {HALF_W, 0, HALF_W, HALF_H, true},
        {0, 0, HALF_W, HALF_H, true},
    },
    {
        {0, HALF_H, HALF_W, HALF_H, false},
        {HALF_W, HALF_H, HALF_W, HALF_H, false},
        {HALF_W, 0, HALF_W, HALF_H, true},
        {0, 0, HALF_W, HALF_H, true},
    },
};

/* Button offsets are from the panel's bottom center, in the order of k_deltas. */
static const panel_layout_t k_wide_layout = {
    .w = 100, .h = 70,
    .x = {-165, -55, 55, 165},
    .y = {-10, -10, -10, -10},
    .label_align = LV_ALIGN_CENTER, .label_y = -40,
};
static const panel_layout_t k_quadrant_layout = {
    .w = 105, .h = 60,
    .x = {-57, -57, 57, 57},
    .y = {-80, -10, -10, -80},
    .label_align = LV_ALIGN_TOP_MID, .label_y = 20,
};

static const lv_palette_t k_player_colors[LP_MAX_PLAYERS] = {
    LV_PALETTE_BLUE, LV_PALETTE_RED, LV_PALETTE_GREEN, LV_PALETTE_PURPLE,
};

static const char *const k_format_names[LP_FORMAT_COUNT] = {
    [LP_FORMAT_STANDARD] = "Standard",
    [LP_FORMAT_COMMANDER] = "Commander",
};

/* LVGL keeps the user_data pointers, so everything they point to lives for the whole program. */
static lp_game_t *s_game;
static lv_obj_t *s_format_screen;
static lv_obj_t *s_players_screen;
static table_t s_tables[TABLE_COUNT];
static table_t *s_active_table;
static adjust_ctx_t s_adjust_ctx[LP_MAX_PLAYERS][BUTTONS_PER_PANEL];
static lp_format_t s_format_choices[LP_FORMAT_COUNT] = {LP_FORMAT_STANDARD, LP_FORMAT_COMMANDER};
static uint8_t s_player_choices[LP_MAX_PLAYERS];

static void start_game(lp_format_t format, uint8_t players)
{
    if (players < MIN_TABLE_PLAYERS || !lp_format_new_game(s_game, format, players)) {
        return;
    }
    table_t *table = &s_tables[players - MIN_TABLE_PLAYERS];
    for (uint8_t p = 0; p < players; p++) {
        lv_label_set_text_fmt(table->life_labels[p], "%d", lp_game_life(s_game, p));
    }
    s_active_table = table;
    lv_screen_load(table->screen);
}

static void on_adjust(lv_event_t *e)
{
    const adjust_ctx_t *ctx = lv_event_get_user_data(e);
    if (s_active_table != NULL && lp_game_adjust(s_game, ctx->player, ctx->delta)) {
        lv_label_set_text_fmt(s_active_table->life_labels[ctx->player], "%d",
                              lp_game_life(s_game, ctx->player));
    }
}

static void on_format(lv_event_t *e)
{
    const lp_format_t format = *(const lp_format_t *)lv_event_get_user_data(e);
    const uint8_t min_players = lp_format_min_players(format);
    if (min_players == lp_format_max_players(format)) {
        start_game(format, min_players);
    } else if (format == PLAYERS_SCREEN_FORMAT) {
        lv_screen_load(s_players_screen);
    }
}

static void on_players(lv_event_t *e)
{
    const uint8_t players = *(const uint8_t *)lv_event_get_user_data(e);
    start_game(PLAYERS_SCREEN_FORMAT, players);
}

static void on_show_formats(lv_event_t *e)
{
    (void)e;
    lv_screen_load(s_format_screen);
}

static void style_screen(lv_obj_t *screen)
{
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101010), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
}

static void add_title(lv_obj_t *screen, const char *text)
{
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, text);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);
}

static lv_obj_t *add_text_button(lv_obj_t *parent, int32_t w, int32_t h, const lv_font_t *font)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, w, h);

    lv_obj_t *text = lv_label_create(btn);
    lv_obj_set_style_text_font(text, font, 0);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(text);
    return text;
}

static void build_format_screen(lv_obj_t *screen)
{
    style_screen(screen);
    add_title(screen, "Format");

    for (int i = 0; i < LP_FORMAT_COUNT; i++) {
        const lp_format_t format = s_format_choices[i];
        lv_obj_t *text = add_text_button(screen, 360, 120, &lv_font_montserrat_28);
        lv_label_set_text_fmt(text, "%s\n%d life", k_format_names[format], lp_format_starting_life(format));

        lv_obj_t *btn = lv_obj_get_parent(text);
        lv_obj_align(btn, LV_ALIGN_CENTER, 0, -70 + i * 160);
        lv_obj_add_event_cb(btn, on_format, LV_EVENT_CLICKED, &s_format_choices[i]);
    }
}

static void build_players_screen(lv_obj_t *screen)
{
    style_screen(screen);
    add_title(screen, "Players");

    const uint8_t min_players = lp_format_min_players(PLAYERS_SCREEN_FORMAT);
    const uint8_t max_players = lp_format_max_players(PLAYERS_SCREEN_FORMAT);
    const int32_t count = max_players - min_players + 1;

    for (int32_t i = 0; i < count && i < LP_MAX_PLAYERS; i++) {
        s_player_choices[i] = (uint8_t)(min_players + i);
        lv_obj_t *text = add_text_button(screen, 120, 120, &lv_font_montserrat_48);
        lv_label_set_text_fmt(text, "%d", s_player_choices[i]);

        lv_obj_t *btn = lv_obj_get_parent(text);
        lv_obj_align(btn, LV_ALIGN_CENTER, (2 * i - (count - 1)) * 70, -20);
        lv_obj_add_event_cb(btn, on_players, LV_EVENT_CLICKED, &s_player_choices[i]);
    }

    lv_obj_t *back = add_text_button(screen, 200, 70, &lv_font_montserrat_28);
    lv_label_set_text(back, LV_SYMBOL_LEFT " Back");
    lv_obj_align(lv_obj_get_parent(back), LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_add_event_cb(lv_obj_get_parent(back), on_show_formats, LV_EVENT_CLICKED, NULL);
}

static void build_panel(lv_obj_t *screen, table_t *table, uint8_t player, const panel_rect_t *rect)
{
    const panel_layout_t *layout = rect->w >= LP_SCREEN_W ? &k_wide_layout : &k_quadrant_layout;

    lv_obj_t *panel = lv_obj_create(screen);
    lv_obj_set_size(panel, rect->w, rect->h);
    lv_obj_set_pos(panel, rect->x, rect->y);
    lv_obj_set_style_radius(panel, 0, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_pad_all(panel, 0, 0);
    lv_obj_set_style_bg_color(panel, lv_palette_darken(k_player_colors[player], 3), 0);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    /* Players across the table read the top row, so those panels are upside down. */
    if (rect->flipped) {
        lv_obj_set_style_transform_pivot_x(panel, rect->w / 2, 0);
        lv_obj_set_style_transform_pivot_y(panel, rect->h / 2, 0);
        lv_obj_set_style_transform_rotation(panel, 1800, 0);
    }

    lv_obj_t *life = lv_label_create(panel);
    lv_obj_set_style_text_font(life, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(life, lv_color_white(), 0);
    lv_obj_align(life, layout->label_align, 0, layout->label_y);
    table->life_labels[player] = life;

    for (int i = 0; i < BUTTONS_PER_PANEL; i++) {
        adjust_ctx_t *ctx = &s_adjust_ctx[player][i];
        lv_obj_t *text = add_text_button(panel, layout->w, layout->h, &lv_font_montserrat_28);
        lv_label_set_text_fmt(text, "%+d", ctx->delta);

        lv_obj_t *btn = lv_obj_get_parent(text);
        lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, layout->x[i], layout->y[i]);
        lv_obj_add_event_cb(btn, on_adjust, LV_EVENT_CLICKED, ctx);
    }
}

/* Long press, so a stray tap during play cannot throw the game away. */
static void add_home_button(lv_obj_t *screen)
{
    lv_obj_t *text = add_text_button(screen, HOME_SIZE, HOME_SIZE, &lv_font_montserrat_28);
    lv_label_set_text(text, LV_SYMBOL_HOME);

    lv_obj_t *btn = lv_obj_get_parent(text);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x303030), 0);
    lv_obj_set_style_border_color(btn, lv_color_white(), 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_center(btn);
    lv_obj_add_event_cb(btn, on_show_formats, LV_EVENT_LONG_PRESSED, NULL);
}

static void build_table(table_t *table, uint8_t players)
{
    table->screen = lv_obj_create(NULL);
    style_screen(table->screen);

    const panel_rect_t *rects = k_tables[players - MIN_TABLE_PLAYERS];
    for (uint8_t p = 0; p < players; p++) {
        build_panel(table->screen, table, p, &rects[p]);
    }
    add_home_button(table->screen);
}

void lp_ui_create(lp_game_t *game)
{
    s_game = game;

    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        for (int i = 0; i < BUTTONS_PER_PANEL; i++) {
            s_adjust_ctx[p][i] = (adjust_ctx_t){.player = p, .delta = k_deltas[i]};
        }
    }

    s_format_screen = lv_screen_active();
    build_format_screen(s_format_screen);

    s_players_screen = lv_obj_create(NULL);
    build_players_screen(s_players_screen);

    for (uint8_t players = MIN_TABLE_PLAYERS; players <= LP_MAX_PLAYERS; players++) {
        build_table(&s_tables[players - MIN_TABLE_PLAYERS], players);
    }
}
