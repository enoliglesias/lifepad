#include "lifepad/game.h"

#include <stddef.h>

static int clamp_int(int value, int min, int max)
{
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

static bool is_player(const lp_game_t *game, uint8_t player)
{
    return game != NULL && player < game->players;
}

bool lp_game_init(lp_game_t *game, uint8_t players, int starting_life)
{
    if (game == NULL || players < 1 || players > LP_MAX_PLAYERS) {
        return false;
    }
    *game = (lp_game_t){
        .starting_life = starting_life,
        .turn = 1,
        .players = players,
        .monarch = LP_NO_PLAYER,
    };
    for (uint8_t i = 0; i < LP_MAX_PLAYERS; i++) {
        game->life[i] = clamp_int(starting_life, LP_LIFE_MIN, LP_LIFE_MAX);
    }
    return true;
}

uint8_t lp_game_players(const lp_game_t *game)
{
    return game != NULL ? game->players : 0;
}

bool lp_game_restart(lp_game_t *game)
{
    if (game == NULL) {
        return false;
    }
    return lp_game_init(game, game->players, game->starting_life);
}

/* Every reason `player` has to be out, as LP_OUT_MASK bits; `source` gets a lethal commander's seat. */
static uint8_t out_reasons(const lp_game_t *game, uint8_t player, uint8_t *source)
{
    uint8_t reasons = 0;
    if (game->life[player] <= 0) {
        reasons |= LP_OUT_MASK(LP_OUT_LIFE);
    }
    if (game->poison[player] >= LP_POISON_LETHAL) {
        reasons |= LP_OUT_MASK(LP_OUT_POISON);
    }
    for (uint8_t from = 0; from < game->players; from++) {
        if (game->commander_damage[player][from] >= LP_COMMANDER_DAMAGE_LETHAL) {
            reasons |= LP_OUT_MASK(LP_OUT_COMMANDER);
            if (source != NULL) {
                *source = from;
            }
            break;
        }
    }
    return reasons;
}

/* An accepted reason lasts only while it holds, so the next lethal change of that kind counts again. */
static void release_kept_in(lp_game_t *game, uint8_t player)
{
    game->kept_reasons[player] &= out_reasons(game, player, NULL);
}

bool lp_game_adjust(lp_game_t *game, uint8_t player, int delta)
{
    if (!is_player(game, player)) {
        return false;
    }
    /* Clamp the delta first so `life + delta` cannot overflow int. */
    const int bounded = clamp_int(delta, LP_LIFE_MIN - LP_LIFE_MAX, LP_LIFE_MAX - LP_LIFE_MIN);
    game->life[player] = clamp_int(game->life[player] + bounded, LP_LIFE_MIN, LP_LIFE_MAX);
    release_kept_in(game, player);
    return true;
}

int lp_game_life(const lp_game_t *game, uint8_t player)
{
    return is_player(game, player) ? game->life[player] : 0;
}

uint8_t lp_game_active(const lp_game_t *game)
{
    return game != NULL && game->players > 0 ? game->active : 0;
}

uint16_t lp_game_turn(const lp_game_t *game)
{
    return game != NULL ? game->turn : 0;
}

static uint8_t next_seat(const lp_game_t *game, uint8_t seat)
{
    return (uint8_t)((seat + 1) % game->players);
}

bool lp_game_end_turn(lp_game_t *game)
{
    if (game == NULL || game->players == 0) {
        return false;
    }
    if (game->extra_turns > 0 && !lp_game_is_out(game, game->active)) {
        game->extra_turns--;
        return true;
    }
    game->extra_turns = 0;
    /* Seats to move: up to the next player still in, or just one if nobody else is. */
    uint8_t steps = 1;
    for (uint8_t seat = next_seat(game, game->active); seat != game->active && lp_game_is_out(game, seat);
         seat = next_seat(game, seat)) {
        steps++;
    }
    if (steps >= game->players) {
        steps = 1;
    }
    for (uint8_t i = 0; i < steps; i++) {
        game->active = next_seat(game, game->active);
        if (game->active == game->first && game->turn < LP_TURN_MAX) {
            game->turn++;
        }
    }
    return true;
}

bool lp_game_set_turn(lp_game_t *game, uint16_t turn)
{
    if (game == NULL || game->players == 0 || turn < 1 || turn > LP_TURN_MAX) {
        return false;
    }
    game->turn = turn;
    return true;
}

bool lp_game_set_first_player(lp_game_t *game, uint8_t player)
{
    if (!is_player(game, player)) {
        return false;
    }
    game->first = player;
    game->active = player;
    game->turn = 1;
    game->extra_turns = 0;
    return true;
}

bool lp_game_add_extra_turn(lp_game_t *game)
{
    if (game == NULL || game->players == 0 || game->extra_turns >= LP_EXTRA_TURNS_MAX ||
        lp_game_is_out(game, game->active)) {
        return false;
    }
    game->extra_turns++;
    return true;
}

bool lp_game_remove_extra_turn(lp_game_t *game)
{
    if (game == NULL || game->extra_turns == 0) {
        return false;
    }
    game->extra_turns--;
    return true;
}

uint8_t lp_game_extra_turns(const lp_game_t *game)
{
    return game != NULL ? game->extra_turns : 0;
}

bool lp_game_take_back_turn(lp_game_t *game, uint8_t player, uint16_t turn, uint8_t extra_turns)
{
    if (!is_player(game, player) || turn < 1 || turn > LP_TURN_MAX || extra_turns > LP_EXTRA_TURNS_MAX) {
        return false;
    }
    game->active = player;
    game->turn = turn;
    game->extra_turns = extra_turns;
    return true;
}

bool lp_game_toggle_monarch(lp_game_t *game, uint8_t player)
{
    if (!is_player(game, player)) {
        return false;
    }
    game->monarch = game->monarch == player ? LP_NO_PLAYER : player;
    return true;
}

uint8_t lp_game_monarch(const lp_game_t *game)
{
    return game != NULL ? game->monarch : LP_NO_PLAYER;
}

static uint8_t adjust_counter(uint8_t value, int delta)
{
    const int bounded = clamp_int(delta, -LP_COUNTER_MAX, LP_COUNTER_MAX);
    return (uint8_t)clamp_int(value + bounded, 0, LP_COUNTER_MAX);
}

bool lp_game_adjust_poison(lp_game_t *game, uint8_t player, int delta)
{
    if (!is_player(game, player)) {
        return false;
    }
    game->poison[player] = adjust_counter(game->poison[player], delta);
    release_kept_in(game, player);
    return true;
}

uint8_t lp_game_poison(const lp_game_t *game, uint8_t player)
{
    return is_player(game, player) ? game->poison[player] : 0;
}

bool lp_game_adjust_commander_damage(lp_game_t *game, uint8_t victim, uint8_t source, int delta,
                                     bool lowers_life)
{
    if (!is_player(game, victim) || !is_player(game, source) || victim == source) {
        return false;
    }
    const uint8_t before = game->commander_damage[victim][source];
    const uint8_t after = adjust_counter(before, delta);
    game->commander_damage[victim][source] = after;
    if (lowers_life) {
        /* Cannot fail: `victim` was validated above. */
        (void)lp_game_adjust(game, victim, (int)before - (int)after);
    }
    release_kept_in(game, victim);
    return true;
}

bool lp_game_adjust_commander_casts(lp_game_t *game, uint8_t player, int delta)
{
    if (!is_player(game, player)) {
        return false;
    }
    /* Bounded first, so the sum cannot overflow. */
    delta = clamp_int(delta, -LP_COMMANDER_CASTS_MAX, LP_COMMANDER_CASTS_MAX);
    game->commander_casts[player] =
        (uint8_t)clamp_int(game->commander_casts[player] + delta, 0, LP_COMMANDER_CASTS_MAX);
    return true;
}

uint8_t lp_game_commander_casts(const lp_game_t *game, uint8_t player)
{
    return is_player(game, player) ? game->commander_casts[player] : 0;
}

unsigned lp_game_commander_tax(const lp_game_t *game, uint8_t player)
{
    return 2u * lp_game_commander_casts(game, player);
}

uint8_t lp_game_commander_damage(const lp_game_t *game, uint8_t victim, uint8_t source)
{
    if (!is_player(game, victim) || !is_player(game, source)) {
        return 0;
    }
    return game->commander_damage[victim][source];
}

/* The player who becomes the Monarch when `leaving`, the Monarch, leaves the game: the active player, or the
 * next one after them in turn order who is still in (CR 724.4). */
static uint8_t monarch_after(const lp_game_t *game, uint8_t leaving)
{
    const uint8_t active = game->active;
    if (active != leaving && !lp_game_is_out(game, active)) {
        return active;
    }
    for (uint8_t seat = next_seat(game, active); seat != active; seat = next_seat(game, seat)) {
        if (!lp_game_is_out(game, seat)) {
            return seat;
        }
    }
    return LP_NO_PLAYER;
}

bool lp_game_set_left(lp_game_t *game, uint8_t player, lp_leave_t how)
{
    if (!is_player(game, player) || (unsigned)how >= LP_LEAVE_COUNT || game->left[player] == how) {
        return false;
    }
    game->left[player] = (uint8_t)how;
    if (how != LP_LEAVE_NONE && game->monarch == player) {
        game->monarch = monarch_after(game, player);
    }
    return true;
}

lp_leave_t lp_game_left(const lp_game_t *game, uint8_t player)
{
    return is_player(game, player) ? (lp_leave_t)game->left[player] : LP_LEAVE_NONE;
}

lp_out_reason_t lp_game_out_reason(const lp_game_t *game, uint8_t player, uint8_t *source)
{
    if (!is_player(game, player)) {
        return LP_OUT_NONE;
    }
    if (game->left[player] != LP_LEAVE_NONE) {
        return game->left[player] == LP_LEAVE_CONCEDED ? LP_OUT_CONCEDED : LP_OUT_LOST;
    }
    uint8_t commander = 0;
    const uint8_t reasons = out_reasons(game, player, &commander);
    const uint8_t unkept = (uint8_t)(reasons & ~game->kept_reasons[player]);
    const uint8_t shown = unkept != 0 ? unkept : reasons;
    static const lp_out_reason_t k_order[] = {LP_OUT_LIFE, LP_OUT_POISON, LP_OUT_COMMANDER};
    for (size_t i = 0; i < sizeof k_order / sizeof k_order[0]; i++) {
        if (shown & LP_OUT_MASK(k_order[i])) {
            if (k_order[i] == LP_OUT_COMMANDER && source != NULL) {
                *source = commander;
            }
            return k_order[i];
        }
    }
    return LP_OUT_NONE;
}

bool lp_game_is_out(const lp_game_t *game, uint8_t player)
{
    if (!is_player(game, player)) {
        return false;
    }
    return game->left[player] != LP_LEAVE_NONE ||
           (out_reasons(game, player, NULL) & ~game->kept_reasons[player]) != 0;
}

bool lp_game_keep_in(lp_game_t *game, uint8_t player)
{
    if (!is_player(game, player) || game->left[player] != LP_LEAVE_NONE) {
        return false;
    }
    const uint8_t reasons = out_reasons(game, player, NULL);
    if (reasons == 0) {
        return false;
    }
    game->kept_reasons[player] = reasons;
    return true;
}

uint8_t lp_game_kept_in(const lp_game_t *game, uint8_t player)
{
    return is_player(game, player) ? game->kept_reasons[player] : 0;
}

bool lp_game_set_kept_in(lp_game_t *game, uint8_t player, uint8_t reasons)
{
    if (!is_player(game, player) || (reasons & ~LP_OUT_ALL) != 0) {
        return false;
    }
    game->kept_reasons[player] = reasons & out_reasons(game, player, NULL);
    return true;
}

static bool is_valid_reminder(const lp_reminder_t *reminder)
{
    if (reminder->when >= LP_REMINDER_WHEN_COUNT || reminder->what >= LP_REMINDER_WHAT_COUNT) {
        return false;
    }
    if (reminder->what == LP_REMINDER_OTHER) {
        return reminder->amount == 0;
    }
    return reminder->amount >= 1 && reminder->amount <= LP_REMINDER_AMOUNT_MAX;
}

bool lp_game_add_reminder(lp_game_t *game, uint8_t player, lp_reminder_t reminder)
{
    if (!is_player(game, player) || game->reminder_count[player] >= LP_REMINDERS_MAX) {
        return false;
    }
    if (reminder.what == LP_REMINDER_OTHER) {
        reminder.amount = 0;
    }
    if (!is_valid_reminder(&reminder)) {
        return false;
    }
    game->reminders[player][game->reminder_count[player]++] = reminder;
    return true;
}

bool lp_game_remove_reminder(lp_game_t *game, uint8_t player, uint8_t index)
{
    if (!is_player(game, player) || index >= game->reminder_count[player]) {
        return false;
    }
    lp_reminder_t *list = game->reminders[player];
    const uint8_t last = (uint8_t)(game->reminder_count[player] - 1u);
    for (uint8_t i = index; i < last; i++) {
        list[i] = list[i + 1];
    }
    list[last] = (lp_reminder_t){0};
    game->reminder_count[player] = last;
    return true;
}

uint8_t lp_game_reminder_count(const lp_game_t *game, uint8_t player)
{
    return is_player(game, player) ? game->reminder_count[player] : 0;
}

bool lp_game_reminder(const lp_game_t *game, uint8_t player, uint8_t index, lp_reminder_t *reminder)
{
    if (reminder == NULL || !is_player(game, player) || index >= game->reminder_count[player]) {
        return false;
    }
    *reminder = game->reminders[player][index];
    return true;
}

/* A player's reminders: a count in range, valid ones before it and zeroed slots after it. */
static bool are_valid_reminders(const lp_game_t *game, uint8_t player)
{
    const uint8_t count = game->reminder_count[player];
    if (count > LP_REMINDERS_MAX) {
        return false;
    }
    for (uint8_t i = 0; i < LP_REMINDERS_MAX; i++) {
        const lp_reminder_t *r = &game->reminders[player][i];
        const bool valid = i < count ? is_valid_reminder(r) : r->when == 0 && r->what == 0 && r->amount == 0;
        if (!valid) {
            return false;
        }
    }
    return true;
}

static bool is_seat_or_nobody(const lp_game_t *game, uint8_t seat)
{
    return seat < game->players || seat == LP_NO_PLAYER;
}

bool lp_game_is_valid(const lp_game_t *game)
{
    if (game == NULL || game->players < 1 || game->players > LP_MAX_PLAYERS || game->active >= game->players ||
        game->first >= game->players || !is_seat_or_nobody(game, game->monarch) || game->turn < 1 ||
        game->turn > LP_TURN_MAX || game->extra_turns > LP_EXTRA_TURNS_MAX) {
        return false;
    }
    for (uint8_t player = 0; player < LP_MAX_PLAYERS; player++) {
        if (game->life[player] < LP_LIFE_MIN || game->life[player] > LP_LIFE_MAX ||
            game->poison[player] > LP_COUNTER_MAX || game->commander_damage[player][player] != 0 ||
            (game->kept_reasons[player] & ~LP_OUT_ALL) != 0 ||
            game->commander_casts[player] > LP_COMMANDER_CASTS_MAX || game->left[player] >= LP_LEAVE_COUNT ||
            !are_valid_reminders(game, player)) {
            return false;
        }
        for (uint8_t source = 0; source < LP_MAX_PLAYERS; source++) {
            if (game->commander_damage[player][source] > LP_COUNTER_MAX) {
                return false;
            }
        }
    }
    return true;
}

uint8_t lp_game_last_player(const lp_game_t *game)
{
    if (game == NULL || game->players < 2) {
        return LP_NO_PLAYER;
    }
    uint8_t last = LP_NO_PLAYER;
    for (uint8_t player = 0; player < game->players; player++) {
        if (!lp_game_is_out(game, player)) {
            if (last != LP_NO_PLAYER) {
                return LP_NO_PLAYER;
            }
            last = player;
        }
    }
    return last;
}

unsigned lp_game_commander_damage_dealt(const lp_game_t *game, uint8_t source)
{
    if (!is_player(game, source)) {
        return 0;
    }
    unsigned total = 0;
    for (uint8_t victim = 0; victim < game->players; victim++) {
        total += game->commander_damage[victim][source];
    }
    return total;
}

unsigned lp_game_commander_damage_taken(const lp_game_t *game, uint8_t victim)
{
    if (!is_player(game, victim)) {
        return 0;
    }
    unsigned total = 0;
    for (uint8_t source = 0; source < game->players; source++) {
        total += game->commander_damage[victim][source];
    }
    return total;
}
