#include "ui_internal.h"

/* LVGL 9.2 keeps the hit test result (lv_hit_test_info_t) in a private header; chip_hit_test needs its fields. */
#include "src/core/lv_obj_event_private.h"

#define TABLE_SIZES (LP_MAX_PLAYERS - 1) /* 2, 3 and 4 players */
#define PANEL_RADIUS 18
#define DELTA_SHOW_MS 1500
/* Delta pills sit toward the top outer corners, away from the hand: their tops, and how far in from the side
 * edge their centers are. In wide halves the name takes the top-left corner, so the loss pill goes under it. */
#define DELTA_TOP 28
#define DELTA_TOP_WIDE 24
#define DELTA_TOP_UNDER_NAME 52
#define DELTA_TOP_COLUMN_LOSS 308
#define DELTA_INSET 40
#define DELTA_INSET_WIDE 62
#define REPEAT_MS 400
#define HUB_SIZE 72
#define HUB_SIZE_TIMED 84
/* Room a corner crown (36 px, 16 px from the edge) takes from the name pill, with a 4 px gap. */
#define CORNER_CROWN_ROOM 56
#define PILL_MARGIN 6
/* The chips row stays this far from the panel's sides, clear of the active frame. */
#define CHIPS_MARGIN 10
#define CHIP_H 30
#define CHIP_GAP 6
/* Chips are black at 25 %; a tax tap starts its pulse in the accent at 55 %. */
#define CHIP_OPA 64
#define PULSE_OPA 140
#define TAX_PULSE_MS 250
/* The ring of a game not won yet, white at 60 % on the chip. */
#define MATCH_RING_OPA 153
/* A commander damage pair at 0, so the chip only stands out once a commander has dealt damage. */
#define DAMAGE_ZERO_OPA LV_OPA_40
/* A chip answers this far above and below its 30 px, a 56 px band in all, so a fingertip that lands a little off
 * it does not change life instead (see chip_hit_test). */
#define CHIP_TOUCH_EXT 13
#define CLOCK_TICK_MS 1000
#define REMIND_H 40
#define REMIND_MS 4000
/* How long the previous player's pill offers the turn back after End turn, and how long it ignores taps
 * first, so a double tap (or a bounce) on End turn does not take the turn straight back. */
#define TAKE_BACK_MS 3000
#define TAKE_BACK_ARM_MS 500
/* A player's reminder card: centered on the total, as wide as the panel less 12 px a side, up to a limit. */
#define CARD_H 132
#define CARD_MAX_W 260
#define CARD_MAX_W_WIDE 300
#define CARD_SIDE 12
/* A player's own reminders, plus the Monarch's draw before their end-step ones; an extra turn queues the
 * end-step and the upkeep ones of the same player. */
#define DUE_MAX (2 * LP_REMINDERS_MAX + 1)
/* Gives the 36x24 corner crown a finger-sized target. It also takes 10 px of the life zone under it, and
 * where it meets the name pill's own area the pill wins, since the pill is created after the crown. */
#define CORNER_EXT_CLICK 10
/* Longest out reason: "99 from " plus an 8-letter name in UTF-8. */
#define OUT_REASON_SIZE (8 + LP_NAME_SIZE)
_Static_assert(LP_COUNTER_MAX <= 99, "OUT_REASON_SIZE leaves room for two-digit counters only");

typedef enum {
    KIND_QUAD, /* 237x237 */
    KIND_WIDE, /* 480x237 */
    KIND_TALL, /* 237x480 */
} panel_kind_t;

typedef struct {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
    bool flipped;
} seat_rect_t;

typedef struct {
    uint8_t seat;
    int8_t sign;
} zone_ctx_t;

typedef struct {
    lv_obj_t *panel;
    lv_obj_t *zones[2]; /* minus, plus */
    lv_obj_t *seams[2];
    lv_obj_t *frame;
    lv_obj_t *life;
    lv_obj_t *delta;
    lv_obj_t *delta_label;
    lv_obj_t *name;
    lv_obj_t *name_back;    /* the take-back arrow, before the name */
    lv_obj_t *name_label;
    lv_obj_t *name_extra;   /* queued extra turns: the arrow, and the count from two */
    lv_obj_t *name_extra_count;
    lv_obj_t *name_arrow;   /* "▸" on the active player's pill */
    lv_obj_t *name_crown;   /* crown setting "Name" */
    lv_obj_t *corner_crown; /* crown setting "Corner" */
    lv_obj_t *chip_crown;   /* crown setting "Chip" */
    bool crown_in_name;     /* the Monarch's crown shows in the name pill (setting "Name", or a full chips row) */
    lv_obj_t *remind;       /* the Monarch's end-of-turn draw reminder */
    lv_obj_t *match_chip;
    lv_obj_t *match_dots[LP_MATCH_WINS];
    lv_obj_t *tax_chip;
    lv_obj_t *tax_label;
    lv_obj_t *poison_chip;
    lv_obj_t *poison_label;
    lv_obj_t *damage_chip;
    lv_obj_t *damage_pair[LP_MAX_PLAYERS - 1];
    lv_obj_t *damage_dot[LP_MAX_PLAYERS - 1];
    lv_obj_t *damage_label[LP_MAX_PLAYERS - 1];
    lv_obj_t *out;
    lv_obj_t *out_reason;
    lv_obj_t *out_hint;
    lv_obj_t *pick;
    lv_obj_t *pick_crown;
    lv_obj_t *pick_trophy;
    lv_obj_t *pick_label;
    lv_obj_t *flash;
    panel_kind_t kind;
    int32_t w;
    int32_t h;
    int32_t life_y; /* vertical center of the total, in panel coordinates */
    bool flipped;
    bool corner_left; /* the corner crown sits in the panel's top-left corner, away from the hub */
} panel_t;

typedef struct {
    lv_obj_t *screen;
    lv_obj_t *hub_caption;
    lv_obj_t *hub_value;
    lv_obj_t *hub_clock;
    lv_obj_t *hub_trophy;
    panel_t panels[LP_MAX_PLAYERS];
    uint8_t players;
} table_t;

#define H UI_HALF
#define F LP_SCREEN_W
#define B (UI_HALF + UI_GAP)

/* Seats are listed in turn order: clockwise from the bottom-left. */
static const seat_rect_t k_seats[TABLE_SIZES][LP_LAYOUT_COUNT][LP_MAX_PLAYERS] = {
    {
        {{0, B, F, H, false}, {0, 0, F, H, true}},
        {{0, 0, H, F, false}, {B, 0, H, F, false}},
    },
    {
        {{0, B, F, H, false}, {0, 0, H, H, true}, {B, 0, H, H, true}},
        {{0, B, F, H, false}, {0, 0, H, H, false}, {B, 0, H, H, false}},
    },
    {
        {{0, B, H, H, false}, {0, 0, H, H, true}, {B, 0, H, H, true}, {B, B, H, H, false}},
        {{0, B, H, H, false}, {0, 0, H, H, false}, {B, 0, H, H, false}, {B, B, H, H, false}},
    },
};

#undef H
#undef F
#undef B

/* One item of a reminder queue: a player's own reminder, or the Monarch's draw. */
typedef struct {
    lp_reminder_t reminder;
    bool monarch;
} due_t;

/* The reminder card of a seat, built once and moved into the shown table's panel. */
typedef struct {
    lv_obj_t *card;
    lv_obj_t *icon;
    lv_obj_t *title;
    lv_obj_t *text;
    lv_obj_t *skip;
    lv_obj_t *apply_label;
} card_t;

static table_t s_tables[TABLE_SIZES][LP_LAYOUT_COUNT];
_Static_assert(TABLE_SIZES * LP_LAYOUT_COUNT == LPUI_TABLE_COUNT, "other modules size per-table pools by LPUI_TABLE_COUNT");
static table_t *s_active;
static lv_timer_t *s_remind_timer;
static lv_timer_t *s_back_timer;
/* The seat whose pill offers the turn back, or LP_NO_PLAYER, and when the offer began. */
static uint8_t s_back_seat = LP_NO_PLAYER;
static uint32_t s_back_since;

/* LVGL keeps user_data pointers, so every context is static. */
static zone_ctx_t s_zone_ctx[LP_MAX_PLAYERS][2];
static uint8_t s_seat_ctx[LP_MAX_PLAYERS] = {0, 1, 2, 3};

static int s_tally[LP_MAX_PLAYERS];
/* The pill shows a burst of taps or holds, which may merge into one History entry; a pill shown for a keypad
 * change, a swap, an applied reminder or a group action must not take later taps into that entry. */
static bool s_burst[LP_MAX_PLAYERS];
static lv_timer_t *s_tally_timer[LP_MAX_PLAYERS];
/* One hold repeat per seat, so several players can hold their panels at once on a multi-touch screen. */
static lv_timer_t *s_repeat_timer[LP_MAX_PLAYERS];
/* The sign of the half repeating at each seat, 0 while none is. */
static int8_t s_repeat_sign[LP_MAX_PLAYERS];

static bool s_picking;

static card_t s_cards[LP_MAX_PLAYERS];
static due_t s_due[LP_MAX_PLAYERS][DUE_MAX];
static uint8_t s_due_count[LP_MAX_PLAYERS];
static uint8_t s_due_next[LP_MAX_PLAYERS];

static lpui_pick_t s_pick_mode;

/* Tick of the last clock update; the time in between goes to the statistics. */
static uint32_t s_clock_tick;

static lp_game_t *game(void)
{
    return lpui_state.game;
}

static bool rule(lp_rule_t r)
{
    return lp_settings_rule(lpui_state.settings, r);
}

static bool ended(void)
{
    return lpui_state.stats->ended;
}

static void stop_repeat(uint8_t seat)
{
    lv_timer_pause(s_repeat_timer[seat]);
    s_repeat_sign[seat] = 0;
}

/* Shows or hides the "OUT" scrim; a player who just went out also stops a hold in progress on their
 * panel, since the scrim now covers the half being held. */
static void refresh_out(uint8_t seat)
{
    if (s_active == NULL || seat >= s_active->players) {
        return;
    }
    panel_t *p = &s_active->panels[seat];
    const bool out = !s_picking && lp_game_is_out(game(), seat);
    lpui_set_flag(p->out, LV_OBJ_FLAG_HIDDEN, !out);
    if (!out) {
        return;
    }
    stop_repeat(seat);
    char reason[OUT_REASON_SIZE];
    uint8_t source = 0;
    const lp_out_reason_t why = lp_game_out_reason(game(), seat, &source);
    lpui_set_text(p->out_hint, why == LP_OUT_CONCEDED || why == LP_OUT_LOST ? LP_TEXT_HOLD_TO_BRING_BACK
                                                                             : LP_TEXT_TAP_TO_KEEP_PLAYING);
    switch (why) {
    case LP_OUT_CONCEDED:
        lv_snprintf(reason, sizeof reason, "%s", lpui_text(LP_TEXT_CONCEDED));
        break;
    case LP_OUT_LOST:
        lv_snprintf(reason, sizeof reason, "%s", lpui_text(LP_TEXT_LOST));
        break;
    case LP_OUT_LIFE: {
        const int life = lp_game_life(game(), seat);
        lv_snprintf(reason, sizeof reason, lpui_text(life == 1 || life == -1 ? LP_TEXT_LIFE_N_ONE : LP_TEXT_LIFE_N_MANY), life);
        break;
    }
    case LP_OUT_POISON:
        lv_snprintf(reason, sizeof reason, lpui_text(LP_TEXT_POISON_N), (unsigned)lp_game_poison(game(), seat));
        break;
    case LP_OUT_COMMANDER: {
        char name[UI_SEAT_LABEL_SIZE];
        lv_snprintf(reason, sizeof reason, lpui_text(LP_TEXT_DAMAGE_FROM), (unsigned)lp_game_commander_damage(game(), seat, source),
                    lpui_seat_label(source, name));
        break;
    }
    default:
        reason[0] = '\0';
        break;
    }
    lv_label_set_text(p->out_reason, reason);
}

/* ---------- Life changes ---------- */

/* The pill sits in the half matching the burst's net sign, as far up and out as that half allows, since the hand
 * tapping the half comes from the player's edge. It may briefly cover a long name or the corner crown. In columns
 * the gain pill takes the corner away from the hub and the loss pill stays between the total and the minus glyph,
 * the top of the minus half that the total leaves free. */
static void place_delta(panel_t *p, bool gain)
{
    const bool wide = p->kind == KIND_WIDE;
    const int32_t outward = p->w / 2 - (wide ? DELTA_INSET_WIDE : DELTA_INSET);
    if (p->kind == KIND_TALL) {
        const int32_t x = !gain ? 0 : (p->corner_left ? -outward : outward);
        lv_obj_align(p->delta, LV_ALIGN_TOP_MID, x, gain ? DELTA_TOP : DELTA_TOP_COLUMN_LOSS);
        return;
    }
    int32_t top = DELTA_TOP;
    if (wide) {
        top = gain ? DELTA_TOP_WIDE : DELTA_TOP_UNDER_NAME;
    }
    lv_obj_align(p->delta, LV_ALIGN_TOP_MID, gain ? outward : -outward, top);
}

static void show_life(uint8_t seat)
{
    if (s_active == NULL || seat >= s_active->players) {
        return;
    }
    panel_t *p = &s_active->panels[seat];
    lv_label_set_text_fmt(p->life, "%d", lp_game_life(game(), seat));
    if (s_tally[seat] == 0) {
        lv_obj_add_flag(p->delta, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const bool gain = s_tally[seat] > 0;
    lv_obj_set_style_text_color(p->delta_label, lv_color_hex(gain ? UI_GAIN : UI_LOSS), 0);
    /* U+2212 MINUS SIGN reads better than a hyphen next to a number. */
    lv_label_set_text_fmt(p->delta_label, gain ? "+%d" : "\xE2\x88\x92%d", gain ? s_tally[seat] : -s_tally[seat]);
    place_delta(p, gain);
    /* Above the name pill and the corner crown, which it may briefly cover. */
    lv_obj_move_foreground(p->delta);
    lv_obj_remove_flag(p->delta, LV_OBJ_FLAG_HIDDEN);
}

/* `held`: a step of a held half, which ticks when it changes the life (not at the limit), before
 * lpui_after_change, so a step that puts the player out gets the alert instead. */
static void change_life(uint8_t seat, int delta, bool held)
{
    const int before = lp_game_life(game(), seat);
    /* While the delta pill shows, the burst adds up in one log entry. */
    if (!lp_history_life(lpui_state.history, game(), lpui_state.stats, seat, delta,
                         s_tally[seat] != 0 && s_burst[seat])) {
        return;
    }
    /* A pill that did not come from taps gives way to a new burst. */
    if (!s_burst[seat]) {
        s_tally[seat] = 0;
        s_burst[seat] = true;
    }
    s_tally[seat] += lp_game_life(game(), seat) - before;
    lv_timer_reset(s_tally_timer[seat]);
    lv_timer_resume(s_tally_timer[seat]);
    show_life(seat);
    refresh_out(seat);
    if (held && lp_game_life(game(), seat) != before) {
        lpui_play_sound(LP_SOUND_TICK);
    }
    lpui_after_change();
}

static uint8_t hold_step(void)
{
    return lpui_state.settings->hold_step;
}

static void on_tally_timeout(lv_timer_t *timer)
{
    const uint8_t seat = *(const uint8_t *)lv_timer_get_user_data(timer);
    lv_timer_pause(timer);
    s_tally[seat] = 0;
    s_burst[seat] = false;
    show_life(seat);
}

/* With several fingers on the screen, another player can leave the table or open a sheet while this one still holds:
 * the hold then ends, since nobody sees the life it would change. */
static void on_repeat(lv_timer_t *timer)
{
    const uint8_t seat = *(const uint8_t *)lv_timer_get_user_data(timer);
    if (!lpui_table_is_screen(lv_screen_active()) || lpui_sheets_open()) {
        stop_repeat(seat);
        return;
    }
    if (s_repeat_sign[seat] != 0) {
        change_life(seat, s_repeat_sign[seat] * hold_step(), true);
    }
}

static void on_zone(lv_event_t *e)
{
    const lv_event_code_t code = lv_event_get_code(e);
    const zone_ctx_t *zone = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_current_target(e);
    lv_obj_t *seam = lv_obj_get_child(target, 0);

    switch (code) {
    case LV_EVENT_PRESSED:
        lv_obj_add_state(seam, LV_STATE_PRESSED);
        break;
    case LV_EVENT_SHORT_CLICKED:
        change_life(zone->seat, zone->sign, false);
        break;
    case LV_EVENT_LONG_PRESSED:
        s_repeat_sign[zone->seat] = zone->sign;
        lv_timer_reset(s_repeat_timer[zone->seat]);
        lv_timer_resume(s_repeat_timer[zone->seat]);
        /* After arming: if this change puts the player out, refresh_out stops the repeat. */
        change_life(zone->seat, zone->sign * hold_step(), true);
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        lv_obj_remove_state(seam, LV_STATE_PRESSED);
        /* The other half of the same panel may be the one held. */
        if (s_repeat_sign[zone->seat] == zone->sign) {
            stop_repeat(zone->seat);
        }
        break;
    default:
        break;
    }
}

/* ---------- Other panel events ---------- */

/* Holding a name pill opens the player sheet for that player, facing them. */
static void on_name_hold(lv_event_t *e)
{
    lpui_sheet_open_player(*(const uint8_t *)lv_event_get_user_data(e));
}

/* A player who left comes back only with a hold, so a stray touch never undoes a concession. */
static void on_bring_back(lv_event_t *e)
{
    const uint8_t seat = *(const uint8_t *)lv_event_get_user_data(e);
    if (!ended() && lp_history_leave(lpui_state.history, game(), lpui_state.stats, seat, LP_LEAVE_NONE)) {
        lpui_table_refresh();
        lpui_after_change();
    }
}

static bool is_monarch(uint8_t seat)
{
    return rule(LP_RULE_MONARCH) && lp_game_monarch(game()) == seat;
}

static void hide_reminders(void)
{
    lv_timer_pause(s_remind_timer);
    for (uint8_t size = 0; size < TABLE_SIZES; size++) {
        for (int layout = 0; layout < LP_LAYOUT_COUNT; layout++) {
            for (uint8_t seat = 0; seat < s_tables[size][layout].players; seat++) {
                lv_obj_add_flag(s_tables[size][layout].panels[seat].remind, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void on_remind_timeout(lv_timer_t *timer)
{
    (void)timer;
    hide_reminders();
}

static void on_remind(lv_event_t *e)
{
    (void)e;
    hide_reminders();
}

/* The Monarch draws at the beginning of their end step, which ending their turn has just reached. */
static void show_reminder(uint8_t seat)
{
    hide_reminders();
    if (s_active == NULL || seat >= s_active->players) {
        return;
    }
    lv_obj_remove_flag(s_active->panels[seat].remind, LV_OBJ_FLAG_HIDDEN);
    lv_timer_reset(s_remind_timer);
    lv_timer_resume(s_remind_timer);
}

/* ---------- Players' reminder cards ---------- */

static bool is_life_reminder(const due_t *due)
{
    return !due->monarch &&
           (due->reminder.what == LP_REMINDER_LOSE_LIFE || due->reminder.what == LP_REMINDER_GAIN_LIFE);
}

static void fill_card(card_t *c, uint8_t seat)
{
    const due_t *due = &s_due[seat][s_due_next[seat]];
    const lp_text_t when = due->monarch                               ? LP_TEXT_DUE_MONARCH
                           : due->reminder.when == LP_REMINDER_UPKEEP ? LP_TEXT_DUE_UPKEEP
                                                                      : LP_TEXT_DUE_END_STEP;
    if (s_due_count[seat] > 1) {
        lv_label_set_text_fmt(c->title, lpui_text(LP_TEXT_DUE_COUNT), lpui_text(when), (unsigned)s_due_next[seat] + 1u,
                              (unsigned)s_due_count[seat]);
    } else {
        lpui_set_text(c->title, when);
    }
    lv_image_set_src(c->icon, due->monarch ? &lp_icon_crown_14 : &lp_icon_bell_14);
    char text[32];
    if (due->monarch) {
        lpui_set_text(c->text, LP_TEXT_DRAW_A_CARD);
    } else {
        lpui_set_text_fmt(c->text, "%s", lpui_reminder_text(&due->reminder, text, sizeof text));
    }
    const bool life = is_life_reminder(due);
    lpui_set_flag(c->skip, LV_OBJ_FLAG_HIDDEN, !life);
    if (life) {
        /* U+2212 MINUS SIGN, as on the delta pills. */
        lv_label_set_text_fmt(c->apply_label,
                              lpui_text(due->reminder.what == LP_REMINDER_LOSE_LIFE ? LP_TEXT_APPLY_LOSE : LP_TEXT_APPLY_GAIN),
                              (unsigned)due->reminder.amount);
    } else {
        lpui_set_text(c->apply_label, LP_TEXT_OK);
    }
}

/* Shows the first waiting item of each seat on the shown table; a player who is out loses their queue. */
static void show_cards(void)
{
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        card_t *c = &s_cards[seat];
        if (s_active == NULL || seat >= s_active->players || ended() || lp_game_is_out(game(), seat)) {
            s_due_count[seat] = 0;
        }
        if (s_due_next[seat] >= s_due_count[seat]) {
            lv_obj_add_flag(c->card, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        panel_t *p = &s_active->panels[seat];
        if (lv_obj_get_parent(c->card) != p->panel) {
            lv_obj_set_parent(c->card, p->panel);
            /* Under the picker overlay and the flash, which come last. */
            lv_obj_move_to_index(c->card, (int32_t)lv_obj_get_index(p->pick));
        }
        const int32_t max_w = p->kind == KIND_WIDE ? CARD_MAX_W_WIDE : CARD_MAX_W;
        const int32_t room = p->w - 2 * CARD_SIDE;
        lv_obj_set_width(c->card, room < max_w ? room : max_w);
        lv_obj_align(c->card, LV_ALIGN_TOP_MID, 0, p->life_y - CARD_H / 2);
        fill_card(c, seat);
        lv_obj_remove_flag(c->card, LV_OBJ_FLAG_HIDDEN);
    }
}

static void queue(uint8_t seat, lp_reminder_when_t when)
{
    for (uint8_t i = 0; i < lp_game_reminder_count(game(), seat) && s_due_count[seat] < DUE_MAX; i++) {
        lp_reminder_t r;
        if (lp_game_reminder(game(), seat, i, &r) && r.when == when) {
            s_due[seat][s_due_count[seat]++] = (due_t){.reminder = r, .monarch = false};
        }
    }
}

static bool has_reminder(uint8_t seat, lp_reminder_when_t when)
{
    for (uint8_t i = 0; i < lp_game_reminder_count(game(), seat); i++) {
        lp_reminder_t r;
        if (lp_game_reminder(game(), seat, i, &r) && r.when == when) {
            return true;
        }
    }
    return false;
}

static void drop_queues(void)
{
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        s_due_count[seat] = 0;
        s_due_next[seat] = 0;
    }
}

/* `was` just ended their turn and `next` begins theirs: the end-step reminders of one and the upkeep reminders
 * of the other. A Monarch with end-step reminders gets the draw as their first card instead of the pill, so
 * the two never cover each other. Returns whether anything is shown: a card queued or the draw pill. */
static bool queue_turn_reminders(uint8_t was, uint8_t next)
{
    drop_queues();
    hide_reminders();
    const bool draws = is_monarch(was) && !lp_game_is_out(game(), was);
    if (!lp_game_is_out(game(), was) && has_reminder(was, LP_REMINDER_END_STEP)) {
        if (draws) {
            s_due[was][s_due_count[was]++] = (due_t){.monarch = true};
        }
        queue(was, LP_REMINDER_END_STEP);
    } else if (draws) {
        show_reminder(was);
    }
    /* After an extra turn `next` is `was`: their upkeep ones follow their end-step ones. */
    if (!lp_game_is_out(game(), next)) {
        queue(next, LP_REMINDER_UPKEEP);
    }
    return draws || s_due_count[was] > 0 || s_due_count[next] > 0;
}

static void next_card(uint8_t seat)
{
    if (s_due_next[seat] < s_due_count[seat]) {
        s_due_next[seat]++;
    }
}

static void on_card_skip(lv_event_t *e)
{
    next_card(*(const uint8_t *)lv_event_get_user_data(e));
    show_cards();
}

/* Apply (a life reminder, one History entry of its own) or OK. */
static void on_card_apply(lv_event_t *e)
{
    const uint8_t seat = *(const uint8_t *)lv_event_get_user_data(e);
    if (s_due_next[seat] >= s_due_count[seat]) {
        return;
    }
    const due_t due = s_due[seat][s_due_next[seat]];
    next_card(seat);
    if (is_life_reminder(&due)) {
        const int amount = due.reminder.amount;
        const int before = lp_game_life(game(), seat);
        const int delta = due.reminder.what == LP_REMINDER_LOSE_LIFE ? -amount : amount;
        if (lp_history_life(lpui_state.history, game(), lpui_state.stats, seat, delta, false)) {
            /* A pill of its own, not added to a burst still showing. */
            s_tally[seat] = 0;
            lpui_table_show_change(seat, lp_game_life(game(), seat) - before);
            lpui_after_change();
        }
    }
    lpui_table_refresh();
}

static void build_card(uint8_t seat, lv_obj_t *parent)
{
    card_t *c = &s_cards[seat];
    c->card = lpui_box(parent, CARD_MAX_W, CARD_H);
    lpui_fill(c->card, UI_SURFACE, LV_OPA_COVER, 16);
    lv_obj_set_style_border_width(c->card, 2, 0);
    lv_obj_set_style_border_color(c->card, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_pad_all(c->card, 10, 0);
    lv_obj_set_style_pad_row(c->card, 6, 0);
    lv_obj_set_flex_flow(c->card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c->card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    /* Clickable, so a tap on it never reaches the life zone under it. */
    lv_obj_add_flag(c->card, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *head = lpui_box(c->card, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(head, 6, 0);
    c->icon = lpui_image(head, &lp_icon_bell_14, UI_ACCENT);
    c->title = lpui_label(head, &lp_font_bold_14, UI_ACCENT, "");
    lv_obj_set_style_text_letter_space(c->title, 1, 0);

    c->text = lpui_label(c->card, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_width(c->text, LV_PCT(100));
    lpui_label_dot(c->text);

    lv_obj_t *buttons = lpui_box(c->card, LV_PCT(100), 56);
    lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(buttons, 8, 0);
    c->skip = lpui_button(buttons, UI_BTN_SECONDARY, 10, 56, on_card_skip, &s_seat_ctx[seat]);
    lv_obj_set_flex_grow(c->skip, 1);
    lpui_button_text_id(c->skip, &lp_font_bold_16, LP_TEXT_SKIP);
    lv_obj_t *apply = lpui_button(buttons, UI_BTN_PRIMARY, 10, 56, on_card_apply, &s_seat_ctx[seat]);
    lv_obj_set_flex_grow(apply, 1);
    c->apply_label = lpui_button_text(apply, &lp_font_bold_16, "");
}

static void on_crown(lv_event_t *e)
{
    (void)e;
    if (!ended()) {
        lpui_table_start_pick(UI_PICK_MONARCH);
    }
}

/* Whether `seat`'s pill offers the turn back: within TAKE_BACK_MS of the End turn that passed it to another
 * player, while that End turn is still the newest History entry. */
static bool can_take_back(uint8_t seat)
{
    const lp_change_t *newest = lp_history_entry(lpui_state.history, 0);
    return s_back_seat == seat && !ended() && newest != NULL && newest->kind == LP_CHANGE_TURN &&
           newest->player == seat && newest->source == lp_game_active(game()) && newest->source != seat;
}

static void on_back_timeout(lv_timer_t *timer)
{
    (void)timer;
    lpui_table_end_take_back();
}

/* Ends `seat`'s turn, as the active player: the gold pill's tap and the remote's press. */
static void end_turn(uint8_t seat)
{
    if (lp_history_end_turn(lpui_state.history, game(), lpui_state.stats)) {
        const uint8_t next = lp_game_active(game());
        /* A player who is out is not drawing, and a banner or card would cover their OUT scrim. */
        lpui_play_sound(queue_turn_reminders(seat, next) ? LP_SOUND_ALERT : LP_SOUND_TURN);
        /* A tap after End turn starts a new pill: the History has a new entry between the two. */
        for (uint8_t s = 0; s < LP_MAX_PLAYERS; s++) {
            s_burst[s] = false;
        }
        /* After an extra turn the same player is active, and their gold pill ends the turn again. */
        s_back_seat = next != seat ? seat : LP_NO_PLAYER;
        s_back_since = lv_tick_get();
        if (next != seat) {
            lv_timer_reset(s_back_timer);
            lv_timer_resume(s_back_timer);
        } else {
            lv_timer_pause(s_back_timer);
        }
        lpui_table_refresh();
    }
}

/* The active player's pill ends the turn. Within TAKE_BACK_MS, the previous player's pill takes it back.
 * Off their turn, the Monarch's pill with the crown in it starts the Monarch pick: the crown changes hands
 * on other players' turns, and there a tap ends nothing. */
static void on_name_tap(lv_event_t *e)
{
    const uint8_t seat = *(const uint8_t *)lv_event_get_user_data(e);
    if (ended() || s_active == NULL || seat >= s_active->players) {
        return;
    }
    if (seat != lp_game_active(game())) {
        if (can_take_back(seat)) {
            if (lv_tick_elaps(s_back_since) >= TAKE_BACK_ARM_MS &&
                lp_history_undo(lpui_state.history, game(), lpui_state.stats)) {
                lpui_table_turn_taken_back();
                lpui_after_change();
            }
        } else if (is_monarch(seat) && s_active->panels[seat].crown_in_name) {
            lpui_table_start_pick(UI_PICK_MONARCH);
        }
        return;
    }
    end_turn(seat);
}

bool lpui_table_remote_end_turn(void)
{
    if (!lpui_state.in_game || ended() || s_active == NULL || s_picking ||
        !lpui_table_is_screen(lv_screen_active()) || lpui_sheets_open() || lpui_power_card_shown()) {
        return false;
    }
    end_turn(lp_game_active(game()));
    return true;
}

static void on_keep_in(lv_event_t *e)
{
    const uint8_t seat = *(const uint8_t *)lv_event_get_user_data(e);
    if (!ended() && lp_game_keep_in(game(), seat)) {
        refresh_out(seat);
        lpui_after_change();
    }
}

static void on_chips(lv_event_t *e)
{
    lpui_sheet_open_counters(*(const uint8_t *)lv_event_get_user_data(e));
}

static void on_match_chip(lv_event_t *e)
{
    lpui_sheet_open_match(*(const uint8_t *)lv_event_get_user_data(e));
}

/* Pulse step `v` (LV_OPA_COVER at the start, 0 at the end): the chip's fill blends from the accent at
 * PULSE_OPA back to its own black at CHIP_OPA, so the end matches the resting chip exactly. */
static void set_pulse(void *obj, int32_t v)
{
    lv_obj_set_style_bg_color(obj, lv_color_mix(lv_color_hex(UI_ACCENT), lv_color_black(), (uint8_t)v), 0);
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)(CHIP_OPA + (PULSE_OPA - CHIP_OPA) * v / LV_OPA_COVER), 0);
}

/* A cast of the commander: +2 tax, with a short accent pulse so the whole table sees it. */
static void on_tax(lv_event_t *e)
{
    const uint8_t seat = *(const uint8_t *)lv_event_get_user_data(e);
    if (!lp_history_tax(lpui_state.history, game(), lpui_state.stats, seat, 1, false)) {
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, lv_event_get_current_target(e));
    lv_anim_set_exec_cb(&a, set_pulse);
    lv_anim_set_values(&a, LV_OPA_COVER, 0);
    lv_anim_set_duration(&a, TAX_PULSE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
    lpui_table_refresh();
    lpui_after_change();
}

static void on_pick(lv_event_t *e)
{
    const uint8_t seat = *(const uint8_t *)lv_event_get_user_data(e);
    s_picking = false;
    if (s_pick_mode == UI_PICK_WINNER) {
        lpui_sheets_end_game(seat);
        return;
    }
    lp_game_toggle_monarch(game(), seat);
    lpui_table_refresh();
}

static void on_hub(lv_event_t *e)
{
    (void)e;
    if (s_picking) {
        lpui_table_cancel_pick();
    } else if (ended()) {
        lpui_sheet_open_summary();
    } else {
        lpui_sheet_open_game();
    }
}

/* ---------- Building ---------- */

static lv_obj_t *add_pill(lv_obj_t *parent, int32_t h, lv_opa_t opa)
{
    lv_obj_t *pill = lpui_box(parent, LV_SIZE_CONTENT, h);
    lpui_fill(pill, 0x000000, opa, LV_RADIUS_CIRCLE);
    lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return pill;
}

/* LVGL extends a click area evenly on every side, so a chip's CHIP_TOUCH_EXT is trimmed here: sideways to half the
 * gap to its neighbour, and between the two lines of a wrapped row to half the gap between them. Neighbours never
 * share a touch then, whatever the row's layout. */
static void chip_hit_test(lv_event_t *e)
{
    lv_hit_test_info_t *info = lv_event_get_hit_test_info(e);
    const lv_obj_t *chip = lv_event_get_current_target(e);
    lv_area_t own;
    lv_area_t row;
    lv_obj_get_coords(chip, &own);
    lv_obj_get_coords(lv_obj_get_parent(chip), &row);
    const int32_t half_gap = CHIP_GAP / 2;
    const int32_t above = own.y1 > row.y1 ? half_gap : CHIP_TOUCH_EXT;
    const int32_t below = own.y2 < row.y2 ? half_gap : CHIP_TOUCH_EXT;
    const lv_point_t *point = info->point;
    info->res = point->x >= own.x1 - half_gap && point->x <= own.x2 + half_gap && point->y >= own.y1 - above
                && point->y <= own.y2 + below;
}

/* LVGL looks for a touched child only within its parent's area plus the parent's extra draw size: the row reports
 * its chips' band, so touches above and below it still reach them. */
static void on_chips_ext_draw(lv_event_t *e)
{
    lv_event_set_ext_draw_size(e, CHIP_TOUCH_EXT);
}

static void make_chip_clickable(lv_obj_t *chip)
{
    lv_obj_add_flag(chip, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_set_ext_click_area(chip, CHIP_TOUCH_EXT);
    lv_obj_add_event_cb(chip, chip_hit_test, LV_EVENT_HIT_TEST, NULL);
}

/* A half of the panel: a rounded rectangle whose seam child squares the corners at the split, so
 * the two halves meet in a straight line without the cost of clip_corner. */
static lv_obj_t *add_zone(panel_t *p, lv_obj_t *panel, int32_t w, int32_t h, bool minus, zone_ctx_t *ctx)
{
    const bool tall = p->kind == KIND_TALL;
    const int32_t zw = tall ? w : w / 2;
    const int32_t zh = tall ? h / 2 : h;

    lv_obj_t *zone = lpui_box(panel, zw, zh);
    lv_obj_add_flag(zone, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(zone, PANEL_RADIUS, 0);
    if (tall) {
        lv_obj_set_pos(zone, 0, minus ? h - zh : 0);
    } else {
        lv_obj_set_pos(zone, minus ? 0 : w - zw, 0);
    }

    lv_obj_t *seam = lpui_box(zone, tall ? zw : PANEL_RADIUS, tall ? PANEL_RADIUS : zh);
    if (tall) {
        lv_obj_set_pos(seam, 0, minus ? 0 : zh - PANEL_RADIUS);
    } else {
        lv_obj_set_pos(seam, minus ? zw - PANEL_RADIUS : 0, 0);
    }

    /* Opaque fills (colors set in refresh_panel from the seat color): translucent ones would
     * darken twice where the seam overlaps its zone. */
    lv_obj_t *targets[2] = {zone, seam};
    for (int i = 0; i < 2; i++) {
        lv_obj_set_style_bg_opa(targets[i], minus ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(targets[i], LV_OPA_COVER, LV_STATE_PRESSED);
    }

    static const lv_event_code_t k_codes[] = {LV_EVENT_PRESSED, LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED,
                                              LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST};
    for (size_t i = 0; i < sizeof k_codes / sizeof k_codes[0]; i++) {
        lv_obj_add_event_cb(zone, on_zone, k_codes[i], ctx);
    }
    return zone;
}

static void add_glyphs(panel_t *p, lv_obj_t *panel, int32_t w, int32_t h, int32_t life_y)
{
    const int32_t len = p->kind == KIND_QUAD ? 22 : 28;
    const int32_t thick = p->kind == KIND_QUAD ? 4 : 5;
    int32_t minus_x, minus_y, plus_x, plus_y;
    if (p->kind == KIND_TALL) {
        minus_x = plus_x = w / 2;
        plus_y = 116;
        minus_y = h - 114;
    } else {
        const int32_t inset = p->kind == KIND_QUAD ? 16 : 34;
        minus_x = inset + len / 2;
        plus_x = w - inset - len / 2;
        minus_y = plus_y = life_y;
    }
    lv_obj_t *minus = lpui_bar(panel, len, thick);
    lv_obj_set_pos(minus, minus_x - len / 2, minus_y - thick / 2);
    lv_obj_t *plus_h = lpui_bar(panel, len, thick);
    lv_obj_set_pos(plus_h, plus_x - len / 2, plus_y - thick / 2);
    lv_obj_t *plus_v = lpui_bar(panel, thick, len);
    lv_obj_set_pos(plus_v, plus_x - thick / 2, plus_y - len / 2);
}

static void build_panel(table_t *t, uint8_t seat, const seat_rect_t *rect)
{
    panel_t *p = &t->panels[seat];
    const int32_t w = rect->w;
    const int32_t h = rect->h;
    p->kind = w > UI_HALF ? KIND_WIDE : (h > UI_HALF ? KIND_TALL : KIND_QUAD);
    p->flipped = rect->flipped;
    p->w = w;
    p->h = h;

    lv_obj_t *panel = lpui_box(t->screen, w, h);
    lv_obj_set_pos(panel, rect->x, rect->y);
    lv_obj_set_style_radius(panel, PANEL_RADIUS, 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    if (rect->flipped) {
        lv_obj_set_style_transform_pivot_x(panel, w / 2, 0);
        lv_obj_set_style_transform_pivot_y(panel, h / 2, 0);
        lv_obj_set_style_transform_rotation(panel, 1800, 0);
    }
    p->panel = panel;

    p->zones[0] = add_zone(p, panel, w, h, true, &s_zone_ctx[seat][0]);
    p->zones[1] = add_zone(p, panel, w, h, false, &s_zone_ctx[seat][1]);
    p->seams[0] = lv_obj_get_child(p->zones[0], 0);
    p->seams[1] = lv_obj_get_child(p->zones[1], 0);

    /* Vertical center of the life total in panel coordinates. */
    const int32_t life_y = p->kind == KIND_QUAD ? 112 : (p->kind == KIND_WIDE ? 122 : h / 2);
    p->life_y = life_y;
    add_glyphs(p, panel, w, h, life_y);

    const lv_font_t *life_font = p->kind == KIND_QUAD ? &lp_font_life_84
                                 : p->kind == KIND_WIDE ? &lp_font_life_120 : &lp_font_life_104;
    p->life = lpui_label(panel, life_font, UI_TEXT, "");
    /* Sized to its content (and re-centered by its alignment) so a change redraws only the digits. */
    lv_obj_align(p->life, LV_ALIGN_TOP_MID, 0, life_y - life_font->line_height / 2);

    p->delta = add_pill(panel, 28, LV_OPA_COVER);
    lv_obj_set_style_pad_hor(p->delta, 11, 0);
    p->delta_label = lpui_label(p->delta, &lp_font_bold_18, UI_GAIN, "");
    lv_obj_add_flag(p->delta, LV_OBJ_FLAG_HIDDEN);

    /* The frame marks the active player: an accent ring with a darker inner ring for contrast. */
    p->frame = lpui_box(panel, w, h);
    lv_obj_set_style_radius(p->frame, PANEL_RADIUS, 0);
    lv_obj_set_style_border_width(p->frame, 3, 0);
    lv_obj_set_style_border_color(p->frame, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_outline_width(p->frame, 2, 0);
    lv_obj_set_style_outline_color(p->frame, lv_color_hex(0x000000), 0);
    lv_obj_set_style_outline_opa(p->frame, 77, 0);
    lv_obj_set_style_outline_pad(p->frame, -5, 0);

    /* Out scrim: over the life zones and the total, under the name pill and the chips, so an out
     * player can still end their turn and fix their counters. The Monarch picker hides it. */
    p->out = lpui_box(panel, w, h);
    lpui_fill(p->out, 0x050608, 189, PANEL_RADIUS);
    lv_obj_add_flag(p->out, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_flex_flow(p->out, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(p->out, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(p->out, 4, 0);
    /* Short click only: the release of a hold that brings a player back must not also keep them in. */
    lv_obj_add_event_cb(p->out, on_keep_in, LV_EVENT_SHORT_CLICKED, &s_seat_ctx[seat]);
    lv_obj_add_event_cb(p->out, on_bring_back, LV_EVENT_LONG_PRESSED, &s_seat_ctx[seat]);
    lv_obj_t *out_title = lpui_label_text(p->out, &lp_font_value_28, UI_TEXT_2, LP_TEXT_OUT_BANNER);
    lv_obj_set_style_text_letter_space(out_title, 4, 0);
    p->out_reason = lpui_label(p->out, &lp_font_bold_14, UI_LOSS, "");
    lv_obj_set_width(p->out_reason, w - 32);
    lv_obj_set_style_text_align(p->out_reason, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(p->out_reason, LV_LABEL_LONG_WRAP);
    p->out_hint = lpui_label(p->out, &lp_font_caption_12, UI_TEXT_2, "");
    lv_obj_set_style_margin_top(p->out_hint, 6, 0);

    /* Before the name pill, so the pill is on top where their touch areas meet. Wide halves keep their
     * name in the top-left corner, so their crown takes the top right. Other panels use the corner away
     * from the hub; a flipped panel mirrors its own left and right. */
    const bool on_screen_left = rect->x + w / 2 < LP_SCREEN_W / 2;
    p->corner_left = p->kind != KIND_WIDE && on_screen_left != rect->flipped;
    p->corner_crown = lpui_image(panel, &lp_icon_crown_24, UI_ACCENT);
    lv_obj_align(p->corner_crown, p->corner_left ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT,
                 p->corner_left ? 16 : -16, 16);
    lv_obj_add_flag(p->corner_crown, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(p->corner_crown, CORNER_EXT_CLICK);
    /* Short click only: like the other table controls, a hold never also does the tap's action. */
    lv_obj_add_event_cb(p->corner_crown, on_crown, LV_EVENT_SHORT_CLICKED, NULL);

    /* Centered names would sit under the hub in wide halves, so those go to the outer corner. */
    p->name = add_pill(panel, 36, 51);
    lv_obj_set_style_pad_hor(p->name, 14, 0);
    lv_obj_set_ext_click_area(p->name, 10);
    /* Short click only, so the release of a hold that opens the player sheet does not end the turn. */
    lv_obj_add_event_cb(p->name, on_name_tap, LV_EVENT_SHORT_CLICKED, &s_seat_ctx[seat]);
    lv_obj_add_event_cb(p->name, on_name_hold, LV_EVENT_LONG_PRESSED, &s_seat_ctx[seat]);
    lv_obj_set_style_pad_column(p->name, 6, 0);
    lv_obj_set_style_border_color(p->name, lv_color_hex(UI_ACCENT), 0);
    p->name_back = lpui_image(p->name, &lp_icon_take_back_14, UI_ACCENT);
    p->name_crown = lpui_image(p->name, &lp_icon_crown_14, UI_ACCENT);
    p->name_label = lpui_label(p->name, &lp_font_bold_14, UI_TEXT, "");
    p->name_extra = lpui_image(p->name, &lp_icon_extra_turn_14, UI_ON_ACCENT);
    p->name_extra_count = lpui_label(p->name, &lp_font_bold_14, UI_ON_ACCENT, "");
    lv_obj_set_style_margin_left(p->name_extra_count, -4, 0);
    p->name_arrow = lpui_label(p->name, &lp_font_bold_14, UI_ON_ACCENT, LV_SYMBOL_RIGHT);
    if (p->kind == KIND_WIDE) {
        lv_obj_set_pos(p->name, 16, 12);
    }

    /* As wide as the panel allows; chips that do not fit wrap onto a line above, as the row grows upward
     * from the bottom edge. */
    lv_obj_t *chips = lpui_box(panel, w - 2 * CHIPS_MARGIN, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(chips, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(chips, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(chips, CHIP_GAP, 0);
    lv_obj_set_style_pad_row(chips, CHIP_GAP, 0);
    /* Lets the chips' touch areas reach past the row's own height. */
    lv_obj_add_flag(chips, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_add_event_cb(chips, on_chips_ext_draw, LV_EVENT_REFR_EXT_DRAW_SIZE, NULL);
    lv_obj_refresh_ext_draw_size(chips);
    lv_obj_align(chips, LV_ALIGN_BOTTOM_MID, 0, p->kind == KIND_TALL ? -14 : -12);

    /* Best of three: one circle per game to win, first in the row. */
    p->match_chip = add_pill(chips, CHIP_H, CHIP_OPA);
    lv_obj_set_style_pad_hor(p->match_chip, 10, 0);
    lv_obj_set_style_pad_column(p->match_chip, 5, 0);
    make_chip_clickable(p->match_chip);
    lv_obj_add_event_cb(p->match_chip, on_match_chip, LV_EVENT_CLICKED, &s_seat_ctx[seat]);
    for (uint8_t i = 0; i < LP_MATCH_WINS; i++) {
        p->match_dots[i] = lpui_match_dot(p->match_chip);
    }

    p->tax_chip = add_pill(chips, CHIP_H, CHIP_OPA);
    lv_obj_set_style_pad_hor(p->tax_chip, 10, 0);
    lv_obj_set_style_pad_column(p->tax_chip, 5, 0);
    make_chip_clickable(p->tax_chip);
    /* SHORT_CLICKED, not CLICKED: a hold opens the counters sheet and must not also add a cast. */
    lv_obj_add_event_cb(p->tax_chip, on_tax, LV_EVENT_SHORT_CLICKED, &s_seat_ctx[seat]);
    lv_obj_add_event_cb(p->tax_chip, on_chips, LV_EVENT_LONG_PRESSED, &s_seat_ctx[seat]);
    lpui_label_text(p->tax_chip, &lp_font_caption_12, UI_TEXT, LP_TEXT_TAX_CHIP);
    p->tax_label = lpui_label(p->tax_chip, &lp_font_bold_14, UI_TEXT, "");

    p->poison_chip = add_pill(chips, CHIP_H, CHIP_OPA);
    lv_obj_set_style_pad_hor(p->poison_chip, 10, 0);
    lv_obj_set_style_pad_column(p->poison_chip, 6, 0);
    make_chip_clickable(p->poison_chip);
    lv_obj_add_event_cb(p->poison_chip, on_chips, LV_EVENT_CLICKED, &s_seat_ctx[seat]);
    lpui_image(p->poison_chip, &lp_icon_drop_14, UI_TEXT);
    p->poison_label = lpui_label(p->poison_chip, &lp_font_bold_14, UI_TEXT, "");

    /* A shortcut to the Monarch pick, where the crown is (the game menu has it too). Just before commander
     * damage, so on a wrapped row it can start the bottom line beside it. */
    p->chip_crown = add_pill(chips, CHIP_H, CHIP_OPA);
    lv_obj_set_style_pad_hor(p->chip_crown, 9, 0);
    make_chip_clickable(p->chip_crown);
    lv_obj_add_event_cb(p->chip_crown, on_crown, LV_EVENT_SHORT_CLICKED, NULL);
    lpui_image(p->chip_crown, &lp_icon_crown_16, UI_ACCENT);

    p->damage_chip = add_pill(chips, CHIP_H, CHIP_OPA);
    lv_obj_set_style_pad_hor(p->damage_chip, 10, 0);
    lv_obj_set_style_pad_column(p->damage_chip, 10, 0);
    make_chip_clickable(p->damage_chip);
    lv_obj_add_event_cb(p->damage_chip, on_chips, LV_EVENT_CLICKED, &s_seat_ctx[seat]);
    for (int i = 0; i < LP_MAX_PLAYERS - 1; i++) {
        lv_obj_t *pair = lpui_box(p->damage_chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(pair, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(pair, 5, 0);
        lv_obj_t *dot = lpui_box(pair, 10, 10);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(dot, 1, 0);
        lv_obj_set_style_border_color(dot, lv_color_hex(0xffffff), 0);
        lv_obj_set_style_border_opa(dot, 217, 0);
        p->damage_pair[i] = pair;
        p->damage_dot[i] = dot;
        p->damage_label[i] = lpui_label(pair, &lp_font_bold_14, UI_TEXT, "");
    }

    /* Over the total, where the player looks; clickable so a tap that hides it never reaches a life zone. */
    p->remind = add_pill(panel, REMIND_H, LV_OPA_COVER);
    lv_obj_set_style_bg_color(p->remind, lv_color_hex(UI_ACCENT), 0);
    lv_obj_set_style_pad_hor(p->remind, 16, 0);
    lv_obj_set_style_pad_column(p->remind, 8, 0);
    lpui_image(p->remind, &lp_icon_crown_14, UI_ON_ACCENT);
    lpui_label_text(p->remind, &lp_font_bold_16, UI_ON_ACCENT, LP_TEXT_DRAW_A_CARD);
    lv_obj_align(p->remind, LV_ALIGN_TOP_MID, 0, life_y - REMIND_H / 2);
    lv_obj_add_flag(p->remind, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(p->remind, on_remind, LV_EVENT_CLICKED, NULL);

    p->pick = lpui_box(panel, w, h);
    lpui_fill(p->pick, 0x000000, 199, PANEL_RADIUS);
    lv_obj_add_flag(p->pick, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_flex_flow(p->pick, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(p->pick, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(p->pick, 8, 0);
    lv_obj_add_event_cb(p->pick, on_pick, LV_EVENT_CLICKED, &s_seat_ctx[seat]);
    p->pick_crown = lpui_image(p->pick, &lp_icon_crown_48, UI_ACCENT);
    p->pick_trophy = lpui_image(p->pick, &lp_icon_trophy_56, UI_ACCENT);
    p->pick_label = lpui_label(p->pick, &lp_font_bold_16, UI_TEXT, "");

    p->flash = lpui_box(panel, w, h);
    lpui_fill(p->flash, 0xffffff, LV_OPA_TRANSP, PANEL_RADIUS);
}

static void build_table(table_t *t, uint8_t players, lp_layout_t layout)
{
    t->screen = lpui_screen_create();
    t->players = players;
    const seat_rect_t *rects = k_seats[players - 2][layout];
    for (uint8_t seat = 0; seat < players; seat++) {
        build_panel(t, seat, &rects[seat]);
    }

    lv_obj_t *hub = lpui_box(t->screen, HUB_SIZE, HUB_SIZE);
    lpui_fill(hub, UI_SURFACE, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_color(hub, lv_color_hex(UI_SURFACE_2), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(hub, 2, 0);
    lv_obj_set_style_border_color(hub, lv_color_hex(UI_LINE), 0);
    lv_obj_add_flag(hub, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(hub);
    lv_obj_set_flex_flow(hub, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(hub, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(hub, on_hub, LV_EVENT_CLICKED, NULL);
    t->hub_caption = lpui_label_text(hub, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_TURN_CAPTION);
    lv_obj_set_style_text_letter_space(t->hub_caption, 1, 0);
    t->hub_value = lpui_label(hub, &lp_font_value_28, UI_TEXT, "");
    t->hub_clock = lpui_label(hub, &lp_font_bold_14, UI_ACCENT, "");
    t->hub_trophy = lpui_image(hub, &lp_icon_trophy_24, UI_ACCENT);
    lpui_battery_badge(hub);
}

/* ---------- Refresh ---------- */

/* The name pill ("Name ▸" for the active player) and the crown for the crown setting. Call it after the
 * chips are up to date: on a chips row that wraps, the crown chip starts the bottom line. Eight of the
 * widest letter are 128 px, so a name always fits beside a crown; the pill only moves clear of a corner
 * crown. */
static void show_name_and_crown(panel_t *p, uint8_t seat, bool active)
{
    const bool monarch = is_monarch(seat);
    const lp_crown_t crown = lpui_state.settings->crown;
    bool chip = monarch && crown == LP_CROWN_CHIP;
    const bool corner = monarch && crown == LP_CROWN_CORNER;
    lpui_set_flag(p->chip_crown, LV_OBJ_FLAG_HIDDEN, !chip);
    if (chip) {
        lv_obj_t *row = lv_obj_get_parent(p->chip_crown);
        /* LVGL does not re-run the layout for this flag on its own, so mark the row each time. */
        lv_obj_remove_flag(p->chip_crown, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
        lv_obj_mark_layout_as_dirty(row);
        lv_obj_update_layout(row);
        if (lv_obj_get_height(row) > CHIP_H) {
            /* A wrapped row: the crown starts the bottom line, beside commander damage, which always
             * leaves room for it; a third line would cover the total, so then it goes in the name pill. */
            lv_obj_add_flag(p->chip_crown, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
            lv_obj_mark_layout_as_dirty(row);
            lv_obj_update_layout(row);
            if (lv_obj_get_height(row) > 2 * CHIP_H + CHIP_GAP) {
                lv_obj_add_flag(p->chip_crown, LV_OBJ_FLAG_HIDDEN);
                chip = false;
            }
        }
    }
    const bool in_name = monarch && (crown == LP_CROWN_NAME || (crown == LP_CROWN_CHIP && !chip));
    p->crown_in_name = in_name;
    lpui_set_flag(p->name_crown, LV_OBJ_FLAG_HIDDEN, !in_name);
    lpui_set_flag(p->corner_crown, LV_OBJ_FLAG_HIDDEN, !corner);

    /* Wide halves keep the pill in the top-left corner; elsewhere it is centered, shifted toward the hub
     * by half the room a corner crown takes. */
    if (p->kind != KIND_WIDE) {
        const int32_t shift = corner ? (CORNER_CROWN_ROOM - PILL_MARGIN) / 2 : 0;
        lv_obj_align(p->name, LV_ALIGN_TOP_MID, p->corner_left ? shift : -shift, 10);
    }

    char buf[UI_SEAT_LABEL_SIZE];
    lv_label_set_text(p->name_label, lpui_seat_label(seat, buf));
    const uint8_t extra = active ? lp_game_extra_turns(game()) : 0;
    lpui_set_flag(p->name_extra, LV_OBJ_FLAG_HIDDEN, extra == 0);
    lpui_set_flag(p->name_extra_count, LV_OBJ_FLAG_HIDDEN, extra < 2);
    if (extra >= 2) {
        lv_label_set_text_fmt(p->name_extra_count, "%u", (unsigned)extra);
    }
    lpui_set_flag(p->name_arrow, LV_OBJ_FLAG_HIDDEN, !active);
}

static void refresh_panel(table_t *t, uint8_t seat)
{
    panel_t *p = &t->panels[seat];
    const lp_game_t *g = game();
    const bool active = lp_game_active(g) == seat;

    /* Minus half: the seat color with 10 % black (3 % while pressed); plus half: 12 % white while pressed. */
    const lv_color_t base = lpui_seat_color(seat);
    lv_obj_set_style_bg_color(p->panel, base, 0);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *parts[2] = {p->zones[i], p->seams[i]};
        for (int k = 0; k < 2; k++) {
            if (i == 0) {
                lv_obj_set_style_bg_color(parts[k], lv_color_mix(lv_color_black(), base, 26), 0);
                lv_obj_set_style_bg_color(parts[k], lv_color_mix(lv_color_black(), base, 8), LV_STATE_PRESSED);
            } else {
                lv_obj_set_style_bg_color(parts[k], lv_color_mix(lv_color_white(), base, 31), LV_STATE_PRESSED);
            }
        }
    }
    show_life(seat);
    lpui_set_flag(p->frame, LV_OBJ_FLAG_HIDDEN, !active);

    /* The take-back offer: accent text and outline on the usual black, never the active player's gold fill. */
    const bool back = can_take_back(seat);
    lv_obj_set_style_bg_color(p->name, lv_color_hex(active ? UI_ACCENT : 0x000000), 0);
    lv_obj_set_style_bg_opa(p->name, active ? LV_OPA_COVER : 51, 0);
    lv_obj_set_style_border_width(p->name, back ? 2 : 0, 0);
    lpui_set_flag(p->name_back, LV_OBJ_FLAG_HIDDEN, !back);
    lv_obj_set_style_text_color(p->name_label, lv_color_hex(active ? UI_ON_ACCENT : back ? UI_ACCENT : UI_TEXT), 0);
    lv_obj_set_style_image_recolor(p->name_crown, lv_color_hex(active ? UI_ON_ACCENT : UI_ACCENT), 0);
    lpui_set_flag(p->name, LV_OBJ_FLAG_CLICKABLE, !ended());

    /* After the end the table is read-only, so the final summary cannot change behind it. */
    for (int i = 0; i < 2; i++) {
        lpui_set_flag(p->zones[i], LV_OBJ_FLAG_CLICKABLE, !ended());
    }
    lpui_set_flag(p->poison_chip, LV_OBJ_FLAG_CLICKABLE, !ended());
    lpui_set_flag(p->damage_chip, LV_OBJ_FLAG_CLICKABLE, !ended());
    lpui_set_flag(p->out, LV_OBJ_FLAG_CLICKABLE, !ended());

    const bool match = lp_match_on(lpui_state.match) && seat < LP_MATCH_PLAYERS;
    lpui_set_flag(p->match_chip, LV_OBJ_FLAG_HIDDEN, !match);
    lpui_set_flag(p->match_chip, LV_OBJ_FLAG_CLICKABLE, !ended());
    for (uint8_t i = 0; i < LP_MATCH_WINS; i++) {
        lpui_match_dot_set(p->match_dots[i], lp_match_wins(lpui_state.match, seat) > i, UI_TEXT, MATCH_RING_OPA);
    }

    const bool commander = lpui_state.format == LP_FORMAT_COMMANDER;
    lpui_set_flag(p->tax_chip, LV_OBJ_FLAG_HIDDEN, !commander || !rule(LP_RULE_COMMANDER_TAX));
    lpui_set_flag(p->tax_chip, LV_OBJ_FLAG_CLICKABLE, !ended());
    lpui_set_flag(p->chip_crown, LV_OBJ_FLAG_CLICKABLE, !ended());
    lpui_set_flag(p->corner_crown, LV_OBJ_FLAG_CLICKABLE, !ended());
    lv_label_set_text_fmt(p->tax_label, "%u", lp_game_commander_tax(g, seat));

    lpui_set_flag(p->poison_chip, LV_OBJ_FLAG_HIDDEN, !rule(LP_RULE_POISON));
    lv_label_set_text_fmt(p->poison_label, "%u", (unsigned)lp_game_poison(g, seat));

    const bool damage = commander && rule(LP_RULE_COMMANDER_DAMAGE);
    lpui_set_flag(p->damage_chip, LV_OBJ_FLAG_HIDDEN, !damage);
    uint8_t pair = 0;
    for (uint8_t source = 0; source < t->players; source++) {
        if (source == seat) {
            continue;
        }
        const uint8_t taken = lp_game_commander_damage(g, seat, source);
        lv_obj_set_style_bg_color(p->damage_dot[pair], lpui_seat_color(source), 0);
        lv_label_set_text_fmt(p->damage_label[pair], "%u", (unsigned)taken);
        lv_obj_set_style_text_color(p->damage_label[pair],
                                    lv_color_hex(taken >= LP_COMMANDER_DAMAGE_LETHAL ? UI_LOSS : UI_TEXT), 0);
        /* opa, unlike opa_layered, scales the dot and the number as they draw, with no layer. */
        lv_obj_set_style_opa(p->damage_pair[pair], taken == 0 ? DAMAGE_ZERO_OPA : LV_OPA_COVER, 0);
        lv_obj_remove_flag(p->damage_pair[pair], LV_OBJ_FLAG_HIDDEN);
        pair++;
    }
    for (; pair < LP_MAX_PLAYERS - 1; pair++) {
        lv_obj_add_flag(p->damage_pair[pair], LV_OBJ_FLAG_HIDDEN);
    }
    show_name_and_crown(p, seat, active);

    lpui_set_flag(p->pick, LV_OBJ_FLAG_HIDDEN, !s_picking);
    if (s_picking) {
        const bool winner = s_pick_mode == UI_PICK_WINNER;
        lpui_set_flag(p->pick_crown, LV_OBJ_FLAG_HIDDEN, winner);
        lpui_set_flag(p->pick_trophy, LV_OBJ_FLAG_HIDDEN, !winner);
        lpui_set_text(p->pick_label, winner ? LP_TEXT_WINNER : lp_game_monarch(g) == seat ? LP_TEXT_REMOVE : LP_TEXT_GIVE);
    }
    refresh_out(seat);
}

static void show_clock(void)
{
    if (s_active == NULL) {
        return;
    }
    const bool shown = !s_picking && !ended() && rule(LP_RULE_TURN_TIMER);
    lpui_set_flag(s_active->hub_clock, LV_OBJ_FLAG_HIDDEN, !shown);
    /* A third line does not fit the 72 px circle with room to spare, so the hub grows with the clock. */
    const int32_t size = shown ? HUB_SIZE_TIMED : HUB_SIZE;
    lv_obj_t *hub = lv_obj_get_parent(s_active->hub_clock);
    if (lv_obj_get_width(hub) != size) {
        lv_obj_set_size(hub, size, size);
    }
    if (shown) {
        char clock[UI_DURATION_SIZE];
        lv_label_set_text(s_active->hub_clock, lpui_format_duration(lpui_state.stats->current_turn_ms, clock));
    }
}

/* Game and turn time count only while a table is on screen and awake, as the user guide says: a game
 * left asleep neither counts nor keeps writing its clocks to storage. Each tick adds the real time
 * since the last one, so late timer runs do not make the clock drift. */
static void on_clock_tick(lv_timer_t *timer)
{
    (void)timer;
    const uint32_t elapsed = lv_tick_elaps(s_clock_tick);
    s_clock_tick = lv_tick_get();
    if (!lpui_table_is_screen(lv_screen_active()) || lpui_is_sleeping()) {
        return;
    }
    lp_stats_tick(lpui_state.stats, game(), elapsed);
    show_clock();
}

void lpui_table_refresh(void)
{
    if (s_active == NULL) {
        return;
    }
    for (uint8_t seat = 0; seat < s_active->players; seat++) {
        refresh_panel(s_active, seat);
    }
    const bool trophy = ended() && !s_picking;
    lpui_set_flag(s_active->hub_trophy, LV_OBJ_FLAG_HIDDEN, !trophy);
    lpui_set_flag(s_active->hub_value, LV_OBJ_FLAG_HIDDEN, trophy);
    if (trophy) {
        lv_obj_add_flag(s_active->hub_caption, LV_OBJ_FLAG_HIDDEN);
    } else if (s_picking) {
        lv_obj_add_flag(s_active->hub_caption, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_active->hub_value, LV_SYMBOL_CLOSE);
    } else if (rule(LP_RULE_TURN_COUNTER)) {
        lv_obj_remove_flag(s_active->hub_caption, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_fmt(s_active->hub_value, "%u", (unsigned)lp_game_turn(game()));
    } else {
        lv_obj_add_flag(s_active->hub_caption, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_active->hub_value, LV_SYMBOL_LIST);
    }
    show_clock();
    show_cards();
}

/* ---------- Public ---------- */

lv_obj_t *lpui_table_show(void)
{
    const uint8_t players = lp_game_players(game());
    if (players < 2 || players > LP_MAX_PLAYERS) {
        return lpui_menu_screen();
    }
    s_active = &s_tables[players - 2][lp_settings_layout(lpui_state.settings, players)];
    lpui_table_refresh();
    return s_active->screen;
}

bool lpui_table_is_screen(const lv_obj_t *screen)
{
    return s_active != NULL && screen == s_active->screen;
}

void lpui_table_reset_tallies(void)
{
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        s_tally[seat] = 0;
        s_burst[seat] = false;
        lv_timer_pause(s_tally_timer[seat]);
        stop_repeat(seat);
    }
    hide_reminders();
    lpui_table_refresh();
}

void lpui_table_clear_reminders(void)
{
    drop_queues();
    show_cards();
}

void lpui_table_end_take_back(void)
{
    lv_timer_pause(s_back_timer);
    if (s_back_seat != LP_NO_PLAYER) {
        s_back_seat = LP_NO_PLAYER;
        lpui_table_refresh();
    }
}

void lpui_table_turn_taken_back(void)
{
    /* The reminders and the Monarch's draw belonged to the pass. */
    drop_queues();
    hide_reminders();
    lpui_table_end_take_back();
    lpui_table_refresh();
}

void lpui_table_show_change(uint8_t seat, int delta)
{
    if (seat >= LP_MAX_PLAYERS || delta == 0) {
        return;
    }
    s_tally[seat] += delta;
    s_burst[seat] = false;
    lv_timer_reset(s_tally_timer[seat]);
    lv_timer_resume(s_tally_timer[seat]);
    show_life(seat);
}

void lpui_table_restart_clock(void)
{
    lp_stats_restart_turn(lpui_state.stats);
    show_clock();
}

void lpui_table_start_pick(lpui_pick_t mode)
{
    s_pick_mode = mode;
    s_picking = true;
    lpui_table_refresh();
}

void lpui_table_cancel_pick(void)
{
    s_picking = false;
    lpui_table_refresh();
}

bool lpui_table_seat_flipped(uint8_t seat)
{
    return s_active != NULL && seat < s_active->players && s_active->panels[seat].flipped;
}

static void anim_flash(void *var, int32_t opa)
{
    lv_obj_set_style_bg_opa(var, (lv_opa_t)opa, 0);
}

void lpui_table_flash(uint8_t seat)
{
    if (s_active == NULL || seat >= s_active->players) {
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_active->panels[seat].flash);
    lv_anim_set_exec_cb(&a, anim_flash);
    lv_anim_set_values(&a, 90, 0);
    lv_anim_set_duration(&a, 500);
    lv_anim_set_repeat_count(&a, 2);
    lv_anim_start(&a);
}

void lpui_tables_create(void)
{
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        s_zone_ctx[seat][0] = (zone_ctx_t){.seat = seat, .sign = -1};
        s_zone_ctx[seat][1] = (zone_ctx_t){.seat = seat, .sign = 1};
        s_tally_timer[seat] = lv_timer_create(on_tally_timeout, DELTA_SHOW_MS, &s_seat_ctx[seat]);
        lv_timer_pause(s_tally_timer[seat]);
        s_repeat_timer[seat] = lv_timer_create(on_repeat, REPEAT_MS, &s_seat_ctx[seat]);
        lv_timer_pause(s_repeat_timer[seat]);
    }
    lv_timer_create(on_clock_tick, CLOCK_TICK_MS, NULL);
    s_remind_timer = lv_timer_create(on_remind_timeout, REMIND_MS, NULL);
    lv_timer_pause(s_remind_timer);
    s_back_timer = lv_timer_create(on_back_timeout, TAKE_BACK_MS, NULL);
    lv_timer_pause(s_back_timer);

    for (uint8_t size = 0; size < TABLE_SIZES; size++) {
        for (int layout = 0; layout < LP_LAYOUT_COUNT; layout++) {
            build_table(&s_tables[size][layout], (uint8_t)(size + 2), (lp_layout_t)layout);
        }
    }
    /* Parked on the first table until a reminder is due on a panel. */
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        build_card(seat, s_tables[0][0].screen);
    }
}
