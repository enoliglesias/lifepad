#include "ui_internal.h"

#define DIE_TYPES 6
#define DIE_IMAGE_SIZE 110
#define ROLL_MS 900
#define FLICKER_MS 70
#define FLIP_MS 600
#define HISTORY_MAX 8
#define TOOL_INSTANCES 2
#define DIE_COLOR 0xeef1f5
#define DIE_TEXT 0x14171c
#define COIN_TEXT 0x3a2706

typedef struct dice dice_t;

typedef struct {
    dice_t *dice;
    uint8_t type;
} die_choice_t;

typedef struct {
    dice_t *dice;
    int8_t delta;
} dice_step_t;

struct dice {
    lv_obj_t *chips[DIE_TYPES];
    lv_obj_t *die[LP_DICE_MAX];
    lv_obj_t *die_image[LP_DICE_MAX];
    lv_obj_t *die_label[LP_DICE_MAX];
    lv_obj_t *total;
    lv_obj_t *total_label;
    lv_obj_t *count_label;
    lv_timer_t *flicker;
    uint32_t rolled_ms;
    uint8_t type;
    uint8_t count;
    uint8_t values[LP_DICE_MAX];
    uint8_t result[LP_DICE_MAX];
    bool idle;
    bool rolling;
    die_choice_t choice_ctx[DIE_TYPES];
    dice_step_t step_ctx[2];
};

typedef struct {
    lv_obj_t *coin;
    lv_obj_t *text;
    lv_obj_t *caption;
    lv_obj_t *history[HISTORY_MAX];
    lv_obj_t *history_label[HISTORY_MAX];
    char sides[HISTORY_MAX];
    uint8_t flips;
    bool flipping;
    bool heads;
} coin_t;

static const uint8_t k_sides[DIE_TYPES] = {4, 6, 8, 10, 12, 20};
static const lv_image_dsc_t *const k_die_images[DIE_TYPES] = {
    &lp_die_d4, &lp_die_d6, &lp_die_d8, &lp_die_d10, &lp_die_d12, &lp_die_d20,
};
/* Dice shrink as more share the stage so five still fit in one row. */
static const int32_t k_die_size[LP_DICE_MAX + 1] = {0, 110, 104, 96, 84, 70};

static dice_t s_dice[TOOL_INSTANCES];
static coin_t s_coin[TOOL_INSTANCES];
static lv_obj_t *s_tool_screens[2];

/* ---------- Dice ---------- */

static void draw_dice(dice_t *d)
{
    const uint8_t sides = k_sides[d->type];
    const int32_t size = k_die_size[d->count];
    for (uint8_t i = 0; i < LP_DICE_MAX; i++) {
        if (i >= d->count) {
            lv_obj_add_flag(d->die[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(d->die[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(d->die[i], size, size);
        lv_obj_set_style_transform_pivot_x(d->die[i], size / 2, 0);
        lv_obj_set_style_transform_pivot_y(d->die[i], size / 2, 0);
        lv_image_set_src(d->die_image[i], k_die_images[d->type]);
        lv_image_set_scale(d->die_image[i], (uint32_t)(size * 256 / DIE_IMAGE_SIZE));
        lv_obj_center(d->die_image[i]);
        const bool max = !d->idle && !d->rolling && d->values[i] == sides;
        lv_obj_set_style_image_recolor(d->die_image[i], lv_color_hex(max ? UI_ACCENT : DIE_COLOR), 0);
        lv_label_set_text_fmt(d->die_label[i], "%u", (unsigned)d->values[i]);
        /* The d4's centroid sits low in its triangle. */
        lv_obj_align(d->die_label[i], LV_ALIGN_CENTER, 0, sides == 4 ? size / 8 : 0);
    }
    if (!d->idle && !d->rolling && d->count > 1) {
        unsigned total = 0;
        for (uint8_t i = 0; i < d->count; i++) {
            total += d->values[i];
        }
        lv_label_set_text_fmt(d->total_label, "Total %u", total);
        lv_obj_remove_flag(d->total, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(d->total, LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text_fmt(d->count_label, "%u %s", (unsigned)d->count, d->count == 1 ? "die" : "dice");
}

/* Before the first roll every die shows its number of sides. */
static void reset_dice(dice_t *d)
{
    d->idle = true;
    for (uint8_t i = 0; i < LP_DICE_MAX; i++) {
        d->values[i] = k_sides[d->type];
    }
    for (uint8_t i = 0; i < DIE_TYPES; i++) {
        lv_obj_set_state(d->chips[i], LV_STATE_CHECKED, i == d->type);
    }
    draw_dice(d);
}

static void anim_roll(void *var, int32_t permille)
{
    lv_obj_t *die = var;
    /* Ease-out spin of two turns, and a squeeze then overshoot of the size. */
    const int64_t rest = 1000 - permille;
    const int32_t rotation = (int32_t)(7200 - 7200 * rest * rest * rest / 1000000000);
    int32_t scale;
    if (permille < 300) {
        scale = 256 - 51 * permille / 300;
    } else if (permille < 700) {
        scale = 205 + 71 * (permille - 300) / 400;
    } else {
        scale = 276 - 20 * (permille - 700) / 300;
    }
    lv_obj_set_style_transform_rotation(die, rotation, 0);
    lv_obj_set_style_transform_scale_x(die, scale, 0);
    lv_obj_set_style_transform_scale_y(die, scale, 0);
}

static void on_flicker(lv_timer_t *timer)
{
    dice_t *d = lv_timer_get_user_data(timer);
    d->rolled_ms += FLICKER_MS;
    if (d->rolled_ms >= ROLL_MS) {
        lv_timer_pause(timer);
        for (uint8_t i = 0; i < d->count; i++) {
            d->values[i] = d->result[i];
            lv_obj_set_style_transform_rotation(d->die[i], 0, 0);
            lv_obj_set_style_transform_scale_x(d->die[i], 256, 0);
            lv_obj_set_style_transform_scale_y(d->die[i], 256, 0);
        }
        d->rolling = false;
        draw_dice(d);
        return;
    }
    for (uint8_t i = 0; i < d->count; i++) {
        d->values[i] = (uint8_t)(1 + lp_rng_below(&lpui_state.rng, k_sides[d->type]));
        lv_label_set_text_fmt(d->die_label[i], "%u", (unsigned)d->values[i]);
    }
}

static void roll_dice(dice_t *d)
{
    if (d->rolling || !lp_dice_roll(&lpui_state.rng, k_sides[d->type], d->count, d->result)) {
        return;
    }
    d->rolling = true;
    d->idle = false;
    d->rolled_ms = 0;
    draw_dice(d);
    for (uint8_t i = 0; i < d->count; i++) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, d->die[i]);
        lv_anim_set_exec_cb(&a, anim_roll);
        lv_anim_set_values(&a, 0, 1000);
        lv_anim_set_duration(&a, ROLL_MS);
        lv_anim_start(&a);
    }
    lv_timer_reset(d->flicker);
    lv_timer_resume(d->flicker);
}

static void on_roll(lv_event_t *e)
{
    roll_dice(lv_event_get_user_data(e));
}

static void on_die_choice(lv_event_t *e)
{
    const die_choice_t *choice = lv_event_get_user_data(e);
    if (!choice->dice->rolling) {
        choice->dice->type = choice->type;
        reset_dice(choice->dice);
    }
}

static void on_dice_step(lv_event_t *e)
{
    const dice_step_t *step = lv_event_get_user_data(e);
    dice_t *d = step->dice;
    if (!d->rolling) {
        d->count = (uint8_t)LV_CLAMP(1, d->count + step->delta, LP_DICE_MAX);
        reset_dice(d);
    }
}

void lpui_dice_create(lv_obj_t *parent, int32_t top, uint8_t instance)
{
    if (instance >= TOOL_INSTANCES) {
        return;
    }
    dice_t *d = &s_dice[instance];
    d->type = DIE_TYPES - 1;
    d->count = 1;

    for (uint8_t i = 0; i < DIE_TYPES; i++) {
        d->choice_ctx[i] = (die_choice_t){.dice = d, .type = i};
        lv_obj_t *chip = lpui_button(parent, UI_BTN_CARD, 60, 56, on_die_choice, &d->choice_ctx[i]);
        lv_obj_set_pos(chip, 40 + i * 68, top);
        lv_obj_set_style_text_color(chip, lv_color_hex(UI_ACCENT), LV_STATE_CHECKED);
        lv_obj_t *text = lpui_button_text(chip, &lp_font_bold_16, "");
        lv_label_set_text_fmt(text, "d%u", (unsigned)k_sides[i]);
        d->chips[i] = chip;
    }

    lv_obj_t *stage = lpui_button(parent, UI_BTN_ROW, 400, 150, on_roll, d);
    lv_obj_set_pos(stage, 40, top + 70);
    lv_obj_set_flex_flow(stage, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(stage, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(stage, 10, 0);
    for (uint8_t i = 0; i < LP_DICE_MAX; i++) {
        lv_obj_t *die = lpui_box(stage, DIE_IMAGE_SIZE, DIE_IMAGE_SIZE);
        lv_obj_add_flag(die, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
        d->die_image[i] = lpui_image(die, k_die_images[d->type], DIE_COLOR);
        d->die_label[i] = lpui_label(die, &lp_font_value_28, DIE_TEXT, "");
        d->die[i] = die;
    }
    d->total = lpui_box(stage, LV_SIZE_CONTENT, 26);
    lpui_fill(d->total, UI_SURFACE_2, LV_OPA_COVER, 12);
    lv_obj_set_style_pad_hor(d->total, 10, 0);
    lv_obj_add_flag(d->total, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(d->total, LV_ALIGN_TOP_RIGHT, -10, 8);
    d->total_label = lpui_label(d->total, &lp_font_bold_14, UI_TEXT, "");
    lv_obj_center(d->total_label);

    for (int i = 0; i < 2; i++) {
        d->step_ctx[i] = (dice_step_t){.dice = d, .delta = (int8_t)(i == 0 ? -1 : 1)};
    }
    const int32_t row = top + 236;
    lv_obj_t *minus = lpui_button(parent, UI_BTN_CIRCLE, 56, 56, on_dice_step, &d->step_ctx[0]);
    lv_obj_set_pos(minus, 40, row);
    lpui_bar(minus, 18, 3);
    lv_obj_center(lv_obj_get_child(minus, 0));
    d->count_label = lpui_label(parent, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_set_width(d->count_label, 64);
    lv_obj_set_style_text_align(d->count_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(d->count_label, 108, row + 18);
    lv_obj_t *plus = lpui_button(parent, UI_BTN_CIRCLE, 56, 56, on_dice_step, &d->step_ctx[1]);
    lv_obj_set_pos(plus, 184, row);
    lpui_bar(plus, 18, 3);
    lv_obj_center(lv_obj_get_child(plus, 0));
    lv_obj_t *vertical = lpui_bar(plus, 3, 18);
    lv_obj_center(vertical);
    lv_obj_t *roll = lpui_button(parent, UI_BTN_PRIMARY, 188, 56, on_roll, d);
    lv_obj_set_pos(roll, 252, row);
    lpui_button_text(roll, &lp_font_bold_18, "Roll");

    d->flicker = lv_timer_create(on_flicker, FLICKER_MS, d);
    lv_timer_pause(d->flicker);
    reset_dice(d);
}

/* ---------- Coin ---------- */

static void anim_flip(void *var, int32_t permille)
{
    /* Two full turns around the vertical axis, drawn as the coin's width shrinking and growing.
     * The scale stays at 1 or more: LVGL 9.2 leaks the layer of a transformed object drawn at scale 0. */
    const int32_t angle = permille * 720 / 1000;
    const int32_t cosine = lv_trigo_cos((int16_t)angle);
    lv_obj_set_style_transform_scale_x(var, LV_MAX(LV_ABS(cosine) * 256 / LV_TRIGO_SIN_MAX, 1), 0);
}

static void draw_history(coin_t *c)
{
    for (uint8_t i = 0; i < HISTORY_MAX; i++) {
        if (i < c->flips) {
            const char text[2] = {c->sides[i], '\0'};
            lv_label_set_text(c->history_label[i], text);
            lv_obj_remove_flag(c->history[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(c->history[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void on_flip_done(lv_anim_t *a)
{
    coin_t *c = lv_anim_get_user_data(a);
    c->flipping = false;
    lv_obj_set_style_transform_scale_x(c->coin, 256, 0);
    lv_label_set_text(c->text, c->heads ? "HEADS" : "TAILS");
    for (uint8_t i = HISTORY_MAX - 1; i > 0; i--) {
        c->sides[i] = c->sides[i - 1];
    }
    c->sides[0] = c->heads ? 'H' : 'T';
    if (c->flips < HISTORY_MAX) {
        c->flips++;
    }
    draw_history(c);
}

static void on_flip(lv_event_t *e)
{
    coin_t *c = lv_event_get_user_data(e);
    if (c->flipping) {
        return;
    }
    c->flipping = true;
    c->heads = lp_coin_flip(&lpui_state.rng);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, c->coin);
    lv_anim_set_user_data(&a, c);
    lv_anim_set_exec_cb(&a, anim_flip);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_duration(&a, FLIP_MS);
    lv_anim_set_completed_cb(&a, on_flip_done);
    lv_anim_start(&a);
}

void lpui_coin_create(lv_obj_t *parent, int32_t top, uint8_t instance)
{
    if (instance >= TOOL_INSTANCES) {
        return;
    }
    coin_t *c = &s_coin[instance];

    c->coin = lpui_box(parent, 200, 200);
    lv_obj_add_flag(c->coin, LV_OBJ_FLAG_CLICKABLE);
    lpui_fill(c->coin, 0xf6d48b, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_grad_color(c->coin, lv_color_hex(0xc08a2c), 0);
    lv_obj_set_style_bg_grad_dir(c->coin, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(c->coin, 10, 0);
    lv_obj_set_style_border_color(c->coin, lv_color_hex(0x000000), 0);
    lv_obj_set_style_border_opa(c->coin, 31, 0);
    lv_obj_set_style_transform_pivot_x(c->coin, 100, 0);
    lv_obj_set_style_transform_pivot_y(c->coin, 100, 0);
    lv_obj_set_pos(c->coin, 140, top + 10);
    lv_obj_set_flex_flow(c->coin, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c->coin, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(c->coin, on_flip, LV_EVENT_CLICKED, c);
    c->text = lpui_label(c->coin, &lp_font_value_28, COIN_TEXT, "?");
    c->caption = lpui_label(c->coin, &lv_font_montserrat_12, COIN_TEXT, "TAP TO FLIP");
    lv_obj_set_style_text_letter_space(c->caption, 2, 0);

    lv_obj_t *history = lpui_box(parent, 400, 30);
    lv_obj_set_pos(history, 40, top + 230);
    lv_obj_set_flex_flow(history, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(history, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(history, 6, 0);
    for (uint8_t i = 0; i < HISTORY_MAX; i++) {
        c->history[i] = lpui_box(history, 30, 30);
        lpui_fill(c->history[i], UI_SURFACE_2, LV_OPA_COVER, 15);
        c->history_label[i] = lpui_label(c->history[i], &lp_font_bold_14, UI_TEXT, "");
        lv_obj_center(c->history_label[i]);
    }
    draw_history(c);
}

/* ---------- Tool screens opened from a game ---------- */

static void on_back_to_game(lv_event_t *e)
{
    (void)e;
    lpui_resume_game();
}

void lpui_tools_create(void)
{
    s_tool_screens[UI_TOOL_DICE] = lpui_screen_create();
    lpui_sub_header(s_tool_screens[UI_TOOL_DICE], "Dice", on_back_to_game);
    lpui_dice_create(s_tool_screens[UI_TOOL_DICE], 100, 1);

    s_tool_screens[UI_TOOL_COIN] = lpui_screen_create();
    lpui_sub_header(s_tool_screens[UI_TOOL_COIN], "Coin", on_back_to_game);
    lpui_coin_create(s_tool_screens[UI_TOOL_COIN], 110, 1);
}

lv_obj_t *lpui_tool_screen(lpui_tool_t tool)
{
    return s_tool_screens[tool == UI_TOOL_COIN ? UI_TOOL_COIN : UI_TOOL_DICE];
}
