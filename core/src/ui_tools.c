#include "ui_internal.h"

#define DIE_TYPES 6
#define DIE_IMAGE_W 110
#define DIE_IMAGE_H 116
/* The dice images span 112 view units across their 110 px (see tools/gen_icons.py). */
#define DIE_VIEW_W 112
/* From this size a die's number uses the ExtraBold 28; smaller dice use Bold 18 to stay on the front face. */
#define DIE_BIG_NUMBER 100
#define DIE_NUMBER 0xffffff
#define DIE_NUMBER_SHADOW_OPA 115
#define ROLL_MS 900
#define FLICKER_MS 70
#define HISTORY_MAX 8
#define TOOL_INSTANCES 2

#define COIN_W 200
#define COIN_H 208
#define COIN_FACE 192
/* The face is a circle at the top of the coin, so its center is half the coin's width down, not half its height. */
#define COIN_FACE_CENTER (COIN_W / 2)
#define COIN_INNER 156
#define COIN_EDGE_DROP 8
#define COIN_SHADOW_W 140
#define COIN_SHADOW_H 18
#define COIN_SHADOW_Y 187
#define COIN_SHADOW_OPA 89
/* One half-turn: to the edge and back to a face. */
#define FLIP_HALF_MS 240
/* An odd count lands on the other face, an even one on the same, so the coin always lands on the result. */
#define FLIP_TURNS_OTHER 5
#define FLIP_TURNS_SAME 4
#define COIN_EDGE 0x8a5d18
#define COIN_GOLD 0xd9a441
#define COIN_BEADS 0xa87424
#define COIN_INNER_GOLD 0xe8b956
#define COIN_RIM 0xb9852e
#define COIN_ENGRAVING 0x9a6a1c
#define COIN_TEXT 0x7c5414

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
    lv_obj_t *die_outline[LP_DICE_MAX];
    lv_obj_t *die_image[LP_DICE_MAX];
    lv_obj_t *number_shadow[LP_DICE_MAX];
    lv_obj_t *number[LP_DICE_MAX];
    /* Shared by each die's number and its shadow: no allocation while the numbers flicker. */
    char number_text[LP_DICE_MAX][4];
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
    lv_obj_t *symbol;
    lv_obj_t *text;
    lv_obj_t *history[HISTORY_MAX];
    lv_obj_t *history_symbol[HISTORY_MAX];
    lv_obj_t *history_label[HISTORY_MAX];
    bool history_heads[HISTORY_MAX]; /* newest first */
    uint8_t flips;
    bool flipping;
    bool shown_heads;  /* the face on top */
    bool start_heads;  /* the face on top when the flip in progress started */
    bool heads;        /* the result of the flip in progress */
} coin_t;

static const uint8_t k_sides[DIE_TYPES] = {4, 6, 8, 10, 12, 20};
static const lv_image_dsc_t *const k_die_images[DIE_TYPES] = {
    &lp_die_d4, &lp_die_d6, &lp_die_d8, &lp_die_d10, &lp_die_d12, &lp_die_d20,
};
static const lv_image_dsc_t *const k_die_outlines[DIE_TYPES] = {
    &lp_die_d4_outline, &lp_die_d6_outline, &lp_die_d8_outline,
    &lp_die_d10_outline, &lp_die_d12_outline, &lp_die_d20_outline,
};
static const lv_image_dsc_t *const k_die_minis[DIE_TYPES] = {
    &lp_die_mini_d4, &lp_die_mini_d6, &lp_die_mini_d8, &lp_die_mini_d10, &lp_die_mini_d12, &lp_die_mini_d20,
};
/* Where each die's number goes, from the image center in tenths of a view unit: the average of its front
 * face's corners in tools/gen_icons.py, nudged 1 to 4 units down where that looks centered on the face (a
 * triangle's corner average sits high in it). Not the plain centroid on purpose. */
static const int16_t k_number_offset[DIE_TYPES][2] = {
    {0, 197}, {-100, 100}, {0, 77}, {0, 38}, {0, -20}, {0, 80},
};
/* Dice shrink as more share the stage so five still fit in one row. */
static const int32_t k_die_size[LP_DICE_MAX + 1] = {0, 110, 104, 96, 84, 70};

static dice_t s_dice[TOOL_INSTANCES];
static coin_t s_coin[TOOL_INSTANCES];
static lv_obj_t *s_tool_screens[2];

/* ---------- Dice ---------- */

static void show_number(dice_t *d, uint8_t i)
{
    lv_snprintf(d->number_text[i], sizeof d->number_text[i], "%u", (unsigned)d->values[i]);
    lv_label_set_text_static(d->number[i], d->number_text[i]);
    lv_label_set_text_static(d->number_shadow[i], d->number_text[i]);
}

/* A number offset in pixels for a die of `size` px, rounded to the nearest. */
static int32_t number_offset_px(int32_t tenths, int32_t size)
{
    const int32_t den = DIE_VIEW_W * 10;
    return (tenths * size + (tenths < 0 ? -den / 2 : den / 2)) / den;
}

static void draw_dice(dice_t *d)
{
    const uint8_t sides = k_sides[d->type];
    const int32_t size = k_die_size[d->count];
    const int32_t height = size * DIE_IMAGE_H / DIE_IMAGE_W;
    const uint32_t scale = (uint32_t)(size * 256 / DIE_IMAGE_W);
    const lv_font_t *font = size >= DIE_BIG_NUMBER ? &lp_font_value_28 : &lp_font_bold_18;
    const int32_t x = number_offset_px(k_number_offset[d->type][0], size);
    const int32_t y = number_offset_px(k_number_offset[d->type][1], size);
    for (uint8_t i = 0; i < LP_DICE_MAX; i++) {
        if (i >= d->count) {
            lv_obj_add_flag(d->die[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(d->die[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(d->die[i], size, height);
        lv_obj_set_style_transform_pivot_x(d->die[i], size / 2, 0);
        lv_obj_set_style_transform_pivot_y(d->die[i], height / 2, 0);
        const bool max = !d->idle && !d->rolling && d->values[i] == sides;
        lv_image_set_src(d->die_outline[i], k_die_outlines[d->type]);
        lv_image_set_scale(d->die_outline[i], scale);
        lv_obj_center(d->die_outline[i]);
        lpui_set_flag(d->die_outline[i], LV_OBJ_FLAG_HIDDEN, !max);
        lv_image_set_src(d->die_image[i], k_die_images[d->type]);
        lv_image_set_scale(d->die_image[i], scale);
        lv_obj_center(d->die_image[i]);
        lv_obj_set_style_text_font(d->number_shadow[i], font, 0);
        lv_obj_set_style_text_font(d->number[i], font, 0);
        lv_obj_set_style_text_color(d->number[i], lv_color_hex(max ? UI_ACCENT : DIE_NUMBER), 0);
        show_number(d, i);
        lv_obj_align(d->number_shadow[i], LV_ALIGN_CENTER, x, y + 2);
        lv_obj_align(d->number[i], LV_ALIGN_CENTER, x, y);
    }
    if (!d->idle && !d->rolling && d->count > 1) {
        unsigned total = 0;
        for (uint8_t i = 0; i < d->count; i++) {
            total += d->values[i];
        }
        lv_label_set_text_fmt(d->total_label, lpui_text(LP_TEXT_DICE_TOTAL), total);
        lv_obj_remove_flag(d->total, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(d->total, LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text_fmt(d->count_label, lpui_text(d->count == 1 ? LP_TEXT_DICE_N_ONE : LP_TEXT_DICE_N_MANY),
                          (unsigned)d->count);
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
        lpui_play_sound(LP_SOUND_LAND);
        return;
    }
    for (uint8_t i = 0; i < d->count; i++) {
        d->values[i] = (uint8_t)(1 + lp_rng_below(&lpui_state.rng, k_sides[d->type]));
        show_number(d, i);
    }
    lpui_play_sound(LP_SOUND_TICK);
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
        lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(chip, 1, 0);
        lv_obj_t *mini = lv_image_create(chip);
        lv_image_set_src(mini, k_die_minis[i]);
        lv_obj_t *text = lpui_button_text(chip, &lp_font_bold_14, "");
        lv_label_set_text_fmt(text, "d%u", (unsigned)k_sides[i]);
        d->chips[i] = chip;
    }

    lv_obj_t *stage = lpui_button(parent, UI_BTN_ROW, 400, 150, on_roll, d);
    lv_obj_set_pos(stage, 40, top + 70);
    lv_obj_set_flex_flow(stage, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(stage, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(stage, 10, 0);
    for (uint8_t i = 0; i < LP_DICE_MAX; i++) {
        lv_obj_t *die = lpui_box(stage, DIE_IMAGE_W, DIE_IMAGE_H);
        lv_obj_add_flag(die, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
        d->die_outline[i] = lpui_image(die, k_die_outlines[d->type], UI_ACCENT);
        /* Its own colors: no recolor. */
        d->die_image[i] = lv_image_create(die);
        /* A dark copy just below the number stands in for an outline, so it reads on every color. */
        d->number_shadow[i] = lpui_label(die, &lp_font_value_28, 0x000000, "");
        lv_obj_set_style_text_opa(d->number_shadow[i], DIE_NUMBER_SHADOW_OPA, 0);
        d->number[i] = lpui_label(die, &lp_font_value_28, DIE_NUMBER, "");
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
    lpui_button_text_id(roll, &lp_font_bold_18, LP_TEXT_ROLL);

    d->flicker = lv_timer_create(on_flicker, FLICKER_MS, d);
    lv_timer_pause(d->flicker);
    reset_dice(d);
}

/* ---------- Coin ---------- */

static void show_face(coin_t *c, bool heads)
{
    c->shown_heads = heads;
    lv_image_set_src(c->symbol, heads ? &lp_mana_b_88 : &lp_mana_w_88);
    lpui_set_text(c->text, heads ? LP_TEXT_HEADS : LP_TEXT_TAILS);
}

/* The animation's var is the coin object, so LVGL cancels it if that object is ever deleted. */
static void anim_flip(lv_anim_t *a, int32_t value)
{
    coin_t *c = lv_anim_get_user_data(a);
    /* `value` counts half-turns in thousandths: the coin is edge-on halfway through each one, drawn as its
     * width shrinking and growing, and shows its other face from there. The scale stays at 1 or more: LVGL
     * 9.2 leaks the layer of a transformed object drawn at scale 0. */
    const int32_t cosine = lv_trigo_cos((int16_t)((value % 1000) * 180 / 1000));
    lv_obj_set_style_transform_scale_x(c->coin, LV_MAX(LV_ABS(cosine) * 256 / LV_TRIGO_SIN_MAX, 1), 0);
    const bool turned = ((value + 500) / 1000) % 2 != 0;
    const bool heads = turned ? !c->start_heads : c->start_heads;
    /* The face changes once per half turn, edge-on. */
    if (heads != c->shown_heads) {
        show_face(c, heads);
        lpui_play_sound(LP_SOUND_TICK);
    }
}

static void draw_history(coin_t *c)
{
    for (uint8_t i = 0; i < HISTORY_MAX; i++) {
        if (i < c->flips) {
            const bool heads = c->history_heads[i];
            lv_image_set_src(c->history_symbol[i], heads ? &lp_mana_b_16 : &lp_mana_w_16);
            lpui_set_text(c->history_label[i], heads ? LP_TEXT_HEADS_SHORT : LP_TEXT_TAILS_SHORT);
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
    show_face(c, c->heads);
    for (uint8_t i = HISTORY_MAX - 1; i > 0; i--) {
        c->history_heads[i] = c->history_heads[i - 1];
    }
    c->history_heads[0] = c->heads;
    if (c->flips < HISTORY_MAX) {
        c->flips++;
    }
    draw_history(c);
    lpui_play_sound(LP_SOUND_LAND);
}

static void on_flip(lv_event_t *e)
{
    coin_t *c = lv_event_get_user_data(e);
    if (c->flipping) {
        return;
    }
    c->flipping = true;
    c->heads = lp_coin_flip(&lpui_state.rng);
    c->start_heads = c->shown_heads;
    const int32_t turns = c->heads != c->shown_heads ? FLIP_TURNS_OTHER : FLIP_TURNS_SAME;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, c->coin);
    lv_anim_set_user_data(&a, c);
    lv_anim_set_custom_exec_cb(&a, anim_flip);
    lv_anim_set_values(&a, 0, turns * 1000);
    lv_anim_set_duration(&a, (uint32_t)(turns * FLIP_HALF_MS));
    lv_anim_set_completed_cb(&a, on_flip_done);
    /* Without the animation on_flip_done never runs: keep the coin tappable. */
    if (lv_anim_start(&a) == NULL) {
        c->flipping = false;
    }
}

static lv_obj_t *add_disc(lv_obj_t *parent, int32_t size, uint32_t color, int32_t x, int32_t y)
{
    lv_obj_t *disc = lpui_box(parent, size, size);
    lpui_fill(disc, color, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(disc, x, y);
    return disc;
}

void lpui_coin_create(lv_obj_t *parent, int32_t top, uint8_t instance)
{
    if (instance >= TOOL_INSTANCES) {
        return;
    }
    coin_t *c = &s_coin[instance];

    /* Outside the coin, so it stays on the table while the coin turns. */
    lv_obj_t *shadow = lpui_box(parent, COIN_SHADOW_W, COIN_SHADOW_H);
    lpui_fill(shadow, 0x000000, COIN_SHADOW_OPA, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(shadow, (LP_SCREEN_W - COIN_SHADOW_W) / 2, top + COIN_SHADOW_Y);

    /* A struck coin: its edge shows below the face for thickness. Only its width animates, so only the
     * horizontal pivot matters. */
    c->coin = lpui_box(parent, COIN_W, COIN_H);
    lv_obj_add_flag(c->coin, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_transform_pivot_x(c->coin, COIN_W / 2, 0);
    lv_obj_set_pos(c->coin, (LP_SCREEN_W - COIN_W) / 2, top);
    lv_obj_add_event_cb(c->coin, on_flip, LV_EVENT_CLICKED, c);
    const int32_t face = COIN_FACE_CENTER - COIN_FACE / 2;
    add_disc(c->coin, COIN_FACE, COIN_EDGE, face, face + COIN_EDGE_DROP);
    add_disc(c->coin, COIN_FACE, COIN_GOLD, face, face);
    lv_obj_t *beads = lpui_image(c->coin, &lp_coin_beads, COIN_BEADS);
    lv_obj_set_pos(beads, COIN_FACE_CENTER - (int32_t)lp_coin_beads.header.w / 2,
                   COIN_FACE_CENTER - (int32_t)lp_coin_beads.header.h / 2);
    const int32_t inner = COIN_FACE_CENTER - COIN_INNER / 2;
    lv_obj_t *disc = add_disc(c->coin, COIN_INNER, COIN_INNER_GOLD, inner, inner);
    lv_obj_set_style_border_width(disc, 3, 0);
    lv_obj_set_style_border_color(disc, lv_color_hex(COIN_RIM), 0);
    c->symbol = lpui_image(c->coin, &lp_mana_b_88, COIN_ENGRAVING);
    lv_obj_set_pos(c->symbol, COIN_FACE_CENTER - (int32_t)lp_mana_b_88.header.w / 2, 44);
    c->text = lpui_label(c->coin, &lp_font_bold_18, COIN_TEXT, "");
    lv_obj_set_style_text_letter_space(c->text, 4, 0);
    lv_obj_align(c->text, LV_ALIGN_TOP_MID, 0, 142);
    show_face(c, true);

    lv_obj_t *hint = lpui_label_text(parent, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_TAP_TO_FLIP);
    lv_obj_set_style_text_letter_space(hint, 2, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, top + COIN_H + 10);

    lv_obj_t *history = lpui_box(parent, 400, 30);
    lv_obj_set_pos(history, 40, top + 244);
    lv_obj_set_flex_flow(history, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(history, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(history, 6, 0);
    for (uint8_t i = 0; i < HISTORY_MAX; i++) {
        lv_obj_t *chip = lpui_box(history, 44, 30);
        lpui_fill(chip, UI_SURFACE_2, LV_OPA_COVER, 15);
        lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(chip, 4, 0);
        c->history_symbol[i] = lpui_image(chip, &lp_mana_b_16, UI_ACCENT);
        c->history_label[i] = lpui_label(chip, &lp_font_bold_14, UI_TEXT, "");
        c->history[i] = chip;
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
    lpui_sub_header(s_tool_screens[UI_TOOL_DICE], LP_TEXT_DICE, on_back_to_game);
    lpui_dice_create(s_tool_screens[UI_TOOL_DICE], 100, 1);

    s_tool_screens[UI_TOOL_COIN] = lpui_screen_create();
    lpui_sub_header(s_tool_screens[UI_TOOL_COIN], LP_TEXT_COIN, on_back_to_game);
    lpui_coin_create(s_tool_screens[UI_TOOL_COIN], 110, 1);
}

void lpui_tools_retext(void)
{
    for (uint8_t i = 0; i < TOOL_INSTANCES; i++) {
        draw_dice(&s_dice[i]);
    }
}

lv_obj_t *lpui_tool_screen(lpui_tool_t tool)
{
    return s_tool_screens[tool == UI_TOOL_COIN ? UI_TOOL_COIN : UI_TOOL_DICE];
}
