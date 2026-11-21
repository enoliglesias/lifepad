#include "lifepad/history.h"

#include <string.h>

static bool is_player(const lp_game_t *game, uint8_t player)
{
    return player < lp_game_players(game);
}

/* A change may be made: everything present, a started game that has not ended. */
static bool can_change(const lp_history_t *history, const lp_game_t *game, const lp_stats_t *stats)
{
    return history != NULL && stats != NULL && lp_game_players(game) > 0 && !stats->ended;
}

void lp_history_clear(lp_history_t *history)
{
    if (history != NULL) {
        memset(history, 0, sizeof *history);
    }
}

/* Index `steps` places after `index` in the ring. */
static size_t ring(size_t index, size_t steps)
{
    return (index + steps) % LP_HISTORY_SIZE;
}

static lp_change_t *newest(lp_history_t *history)
{
    if (history->count == 0) {
        return NULL;
    }
    return &history->changes[ring(history->next, LP_HISTORY_SIZE - 1)];
}

static void push(lp_history_t *history, const lp_change_t *change)
{
    /* Dropping a group or swap head: its changes stand alone from now on, so undo matches what the log shows. */
    const uint8_t oldest_kind = history->changes[history->next].kind;
    if (history->count == LP_HISTORY_SIZE && (oldest_kind == LP_CHANGE_GROUP || oldest_kind == LP_CHANGE_SWAP)) {
        for (size_t i = 1; i < LP_HISTORY_SIZE; i++) {
            lp_change_t *member = &history->changes[ring(history->next, i)];
            if ((member->flags & LP_CHANGE_IN_GROUP) == 0) {
                break;
            }
            member->flags = 0;
        }
    }
    history->changes[history->next] = *change;
    history->next = (uint8_t)ring(history->next, 1);
    if (history->count < LP_HISTORY_SIZE) {
        history->count++;
    }
}

static int sign(int value)
{
    return (value > 0) - (value < 0);
}

/* A change's direction: its counter's for poison and commander damage, else its life's. */
static int direction(const lp_change_t *change)
{
    return change->counter != 0 ? sign(change->counter) : sign(change->life);
}

/* Logs `change`, adding it to the newest entry when `merge` allows it. Both totals stay in range: a
 * merged entry only grows in one direction, between the game's own limits. */
static void record(lp_history_t *history, const lp_change_t *change, bool merge)
{
    lp_change_t *last = newest(history);
    if (merge && last != NULL && last->kind == change->kind && last->player == change->player &&
        last->source == change->source && last->turn == change->turn && last->flags == 0 &&
        direction(last) == direction(change)) {
        last->life = (int16_t)(last->life + change->life);
        last->counter = (int8_t)(last->counter + change->counter);
        return;
    }
    push(history, change);
}

static lp_change_t make_change(const lp_game_t *game, lp_change_kind_t kind, uint8_t player, uint8_t source)
{
    lp_change_t change;
    memset(&change, 0, sizeof change);
    change.kind = (uint8_t)kind;
    change.player = player;
    change.source = source;
    change.turn = lp_game_turn(game);
    change.kept = lp_game_kept_in(game, player);
    return change;
}

/* Changes `player`'s life by `delta`, records it in the statistics and fills the change's life and
 * lowest life. */
static void apply_life(lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta, lp_change_t *change)
{
    const int before = lp_game_life(game, player);
    change->lowest = (int16_t)stats->lowest_life[player];
    lp_game_adjust(game, player, delta);
    const int applied = lp_game_life(game, player) - before;
    change->life = (int16_t)applied;
    if (applied != 0) {
        lp_stats_life_changed(stats, game, player, applied);
    }
}

bool lp_history_life(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta,
                     bool merge)
{
    if (!can_change(history, game, stats) || !is_player(game, player)) {
        return false;
    }
    lp_change_t change = make_change(game, LP_CHANGE_LIFE, player, 0);
    apply_life(game, stats, player, delta, &change);
    if (change.life != 0) {
        record(history, &change, merge);
    }
    return true;
}

bool lp_history_poison(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta,
                       bool merge)
{
    if (!can_change(history, game, stats) || !is_player(game, player)) {
        return false;
    }
    lp_change_t change = make_change(game, LP_CHANGE_POISON, player, 0);
    change.lowest = (int16_t)stats->lowest_life[player];
    const int before = lp_game_poison(game, player);
    lp_game_adjust_poison(game, player, delta);
    change.counter = (int8_t)(lp_game_poison(game, player) - before);
    if (change.counter != 0) {
        record(history, &change, merge);
    }
    return true;
}

bool lp_history_tax(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta,
                    bool merge)
{
    if (!can_change(history, game, stats) || !is_player(game, player)) {
        return false;
    }
    lp_change_t change = make_change(game, LP_CHANGE_TAX, player, 0);
    change.lowest = (int16_t)stats->lowest_life[player];
    const int before = lp_game_commander_casts(game, player);
    lp_game_adjust_commander_casts(game, player, delta);
    change.counter = (int8_t)(lp_game_commander_casts(game, player) - before);
    if (change.counter != 0) {
        record(history, &change, merge);
    }
    return true;
}

bool lp_history_commander(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t victim,
                          uint8_t source, int delta, bool lowers_life, bool merge)
{
    if (!can_change(history, game, stats) || !is_player(game, victim) || !is_player(game, source) ||
        victim == source) {
        return false;
    }
    lp_change_t change = make_change(game, LP_CHANGE_COMMANDER, victim, source);
    change.lowest = (int16_t)stats->lowest_life[victim];
    const int damage_before = lp_game_commander_damage(game, victim, source);
    const int life_before = lp_game_life(game, victim);
    lp_game_adjust_commander_damage(game, victim, source, delta, lowers_life);
    change.counter = (int8_t)(lp_game_commander_damage(game, victim, source) - damage_before);
    change.life = (int16_t)(lp_game_life(game, victim) - life_before);
    if (change.life != 0) {
        lp_stats_life_changed(stats, game, victim, change.life);
    }
    if (change.counter != 0 || change.life != 0) {
        record(history, &change, merge);
    }
    return true;
}

/* Whether `player` takes part in `action` done by `actor`, judged before any of its changes. */
static bool is_target(const lp_game_t *game, uint8_t actor, lp_group_t action, uint8_t player)
{
    if (lp_game_is_out(game, player)) {
        return false;
    }
    return action == LP_GROUP_ALL_LOSE || action == LP_GROUP_ALL_GAIN || player != actor;
}

bool lp_history_group(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t actor,
                      lp_group_t action, int amount)
{
    if (!can_change(history, game, stats) || !is_player(game, actor) || (unsigned)action >= LP_GROUP_COUNT ||
        amount < 1 || amount > LP_GROUP_AMOUNT_MAX) {
        return false;
    }
    const bool everyone = action == LP_GROUP_ALL_LOSE || action == LP_GROUP_ALL_GAIN;
    if (!everyone && lp_game_is_out(game, actor)) {
        return false;
    }
    bool targets[LP_MAX_PLAYERS] = {false};
    for (uint8_t player = 0; player < lp_game_players(game); player++) {
        targets[player] = is_target(game, actor, action, player);
    }
    /* At most every player, plus the drainer's gain. */
    lp_change_t members[LP_MAX_PLAYERS + 1];
    size_t count = 0;
    int drained = 0;
    const int delta = action == LP_GROUP_ALL_GAIN ? amount : -amount;
    for (uint8_t player = 0; player < lp_game_players(game); player++) {
        if (!targets[player]) {
            continue;
        }
        lp_change_t change = make_change(game, LP_CHANGE_LIFE, player, 0);
        change.flags = LP_CHANGE_IN_GROUP;
        apply_life(game, stats, player, delta, &change);
        if (change.life != 0) {
            drained -= change.life;
            members[count++] = change;
        }
    }
    if (action == LP_GROUP_DRAIN && drained > 0) {
        lp_change_t change = make_change(game, LP_CHANGE_LIFE, actor, 0);
        change.flags = LP_CHANGE_IN_GROUP;
        apply_life(game, stats, actor, drained, &change);
        if (change.life != 0) {
            members[count++] = change;
        }
    }
    if (count == 0) {
        return true;
    }
    lp_change_t head = make_change(game, LP_CHANGE_GROUP, actor, (uint8_t)action);
    head.life = (int16_t)amount;
    push(history, &head);
    for (size_t i = 0; i < count; i++) {
        push(history, &members[i]);
    }
    return true;
}

bool lp_history_swap(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, uint8_t other)
{
    if (!can_change(history, game, stats) || !is_player(game, player) || !is_player(game, other) ||
        player == other || lp_game_is_out(game, player) || lp_game_is_out(game, other)) {
        return false;
    }
    const int difference = lp_game_life(game, other) - lp_game_life(game, player);
    if (difference == 0) {
        return true;
    }
    lp_change_t head = make_change(game, LP_CHANGE_SWAP, player, other);
    lp_change_t mine = make_change(game, LP_CHANGE_LIFE, player, 0);
    lp_change_t theirs = make_change(game, LP_CHANGE_LIFE, other, 0);
    mine.flags = LP_CHANGE_IN_GROUP;
    theirs.flags = LP_CHANGE_IN_GROUP;
    /* Both totals are in range, so neither change is clamped. */
    apply_life(game, stats, player, difference, &mine);
    apply_life(game, stats, other, -difference, &theirs);
    push(history, &head);
    push(history, &mine);
    push(history, &theirs);
    return true;
}

bool lp_history_leave(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, lp_leave_t how)
{
    if (!can_change(history, game, stats) || !is_player(game, player)) {
        return false;
    }
    lp_change_t change = make_change(game, LP_CHANGE_LEAVE, player, (uint8_t)lp_game_left(game, player));
    change.lowest = (int16_t)stats->lowest_life[player];
    change.life = (int16_t)lp_game_monarch(game);
    if (!lp_game_set_left(game, player, how)) {
        return false;
    }
    change.counter = (int8_t)how;
    push(history, &change);
    return true;
}

bool lp_history_end_turn(lp_history_t *history, lp_game_t *game, lp_stats_t *stats)
{
    if (!can_change(history, game, stats)) {
        return false;
    }
    const uint8_t player = lp_game_active(game);
    lp_change_t change = make_change(game, LP_CHANGE_TURN, player, 0);
    change.kept = 0;
    change.counter = (int8_t)lp_game_extra_turns(game);
    change.turn_ms = stats->current_turn_ms;
    change.longest_ms = stats->longest_turn_ms[player];
    /* Neither can fail: can_change checked a started game that has not ended. */
    lp_stats_end_turn(stats, game);
    lp_game_end_turn(game);
    change.source = lp_game_active(game);
    change.life = (int16_t)(lp_game_turn(game) - change.turn);
    push(history, &change);
    return true;
}

bool lp_history_extra_turn(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player)
{
    if (!can_change(history, game, stats) || player != lp_game_active(game)) {
        return false;
    }
    lp_change_t change = make_change(game, LP_CHANGE_EXTRA_TURN, player, 0);
    change.kept = 0;
    if (!lp_game_add_extra_turn(game)) {
        return false;
    }
    push(history, &change);
    return true;
}

static bool is_turn_kind(uint8_t kind)
{
    return kind == LP_CHANGE_TURN || kind == LP_CHANGE_EXTRA_TURN;
}

static void forget_turns(lp_history_t *history)
{
    /* In place, oldest first: an entry is only ever written at or before the slot it is read from. Turn entries
     * never sit inside a group, so groups stay whole. */
    const size_t oldest = ring(history->next, LP_HISTORY_SIZE - history->count);
    size_t kept = 0;
    for (size_t i = 0; i < history->count; i++) {
        const lp_change_t change = history->changes[ring(oldest, i)];
        if (!is_turn_kind(change.kind)) {
            history->changes[ring(oldest, kept++)] = change;
        }
    }
    for (size_t i = kept; i < history->count; i++) {
        memset(&history->changes[ring(oldest, i)], 0, sizeof history->changes[0]);
    }
    history->count = (uint8_t)kept;
    history->next = (uint8_t)ring(oldest, kept);
}

bool lp_history_set_first_player(lp_history_t *history, lp_game_t *game, uint8_t player)
{
    if (history == NULL || !lp_game_set_first_player(game, player)) {
        return false;
    }
    forget_turns(history);
    return true;
}

static void undo_life(lp_game_t *game, lp_stats_t *stats, const lp_change_t *change)
{
    if (change->life != 0) {
        lp_game_adjust(game, change->player, -change->life);
        lp_stats_life_undone(stats, game, change->player, change->life, change->lowest);
    }
}

bool lp_history_undo(lp_history_t *history, lp_game_t *game, lp_stats_t *stats)
{
    if (!can_change(history, game, stats) || history->count == 0) {
        return false;
    }
    bool in_group;
    do {
        const lp_change_t change = *newest(history);
        history->next = (uint8_t)ring(history->next, LP_HISTORY_SIZE - 1);
        history->count--;
        switch ((lp_change_kind_t)change.kind) {
        case LP_CHANGE_POISON:
            lp_game_adjust_poison(game, change.player, -change.counter);
            lp_game_set_kept_in(game, change.player, change.kept);
            break;
        case LP_CHANGE_TAX:
            lp_game_adjust_commander_casts(game, change.player, -change.counter);
            break;
        case LP_CHANGE_COMMANDER:
            lp_game_adjust_commander_damage(game, change.player, change.source, -change.counter, false);
            undo_life(game, stats, &change);
            lp_game_set_kept_in(game, change.player, change.kept);
            break;
        case LP_CHANGE_LIFE:
            undo_life(game, stats, &change);
            lp_game_set_kept_in(game, change.player, change.kept);
            break;
        case LP_CHANGE_TURN: {
            /* Only what the pass added goes back, so a Turn - / + correction made since stays. */
            const uint16_t turn = lp_game_turn(game);
            const uint16_t back = turn > change.life ? (uint16_t)(turn - change.life) : 1u;
            lp_game_take_back_turn(game, change.player, back, (uint8_t)change.counter);
            lp_stats_turn_undone(stats, game, change.player, change.turn_ms, change.longest_ms);
            break;
        }
        case LP_CHANGE_EXTRA_TURN:
            lp_game_remove_extra_turn(game);
            break;
        case LP_CHANGE_LEAVE:
            lp_game_set_left(game, change.player, (lp_leave_t)change.source);
            /* Only a Monarch's leave moved the crown. The picker is not logged, so a crown it moved since
             * stays where it is unless this undo gives it back to the Monarch who left. */
            if (change.counter != LP_LEAVE_NONE && change.life == change.player &&
                lp_game_monarch(game) != change.player) {
                lp_game_toggle_monarch(game, change.player);
            }
            break;
        default:
            break;
        }
        in_group = (change.flags & LP_CHANGE_IN_GROUP) != 0;
    } while (in_group && history->count > 0);
    return true;
}

uint8_t lp_history_count(const lp_history_t *history)
{
    return history == NULL ? 0 : history->count;
}

const lp_change_t *lp_history_entry(const lp_history_t *history, size_t index)
{
    if (history == NULL || index >= history->count) {
        return NULL;
    }
    return &history->changes[ring(history->next, LP_HISTORY_SIZE - 1 - index)];
}

static bool in_range(int value, int min, int max)
{
    return value >= min && value <= max;
}

static bool is_valid_change(const lp_change_t *change, const lp_game_t *game)
{
    const int life_span = LP_LIFE_MAX - LP_LIFE_MIN;
    if (!is_player(game, change->player) || (change->flags & ~LP_CHANGE_IN_GROUP) != 0 ||
        (change->kept & ~LP_OUT_ALL) != 0 || !in_range(change->turn, 1, LP_TURN_MAX) ||
        !in_range(change->lowest, LP_LIFE_MIN, LP_LIFE_MAX) ||
        !in_range(change->counter, -LP_COUNTER_MAX, LP_COUNTER_MAX) ||
        (change->kind != LP_CHANGE_TURN && (change->turn_ms != 0 || change->longest_ms != 0))) {
        return false;
    }
    switch ((lp_change_kind_t)change->kind) {
    case LP_CHANGE_LIFE:
        return change->source == 0 && in_range(change->life, -life_span, life_span);
    case LP_CHANGE_POISON:
        return change->source == 0 && change->life == 0;
    case LP_CHANGE_TAX:
        return change->source == 0 && change->life == 0 &&
               in_range(change->counter, -LP_COMMANDER_CASTS_MAX, LP_COMMANDER_CASTS_MAX);
    case LP_CHANGE_COMMANDER:
        return is_player(game, change->source) && change->source != change->player &&
               in_range(change->life, -life_span, life_span);
    case LP_CHANGE_GROUP:
        return change->source < LP_GROUP_COUNT && change->flags == 0 &&
               in_range(change->life, 1, LP_GROUP_AMOUNT_MAX);
    case LP_CHANGE_SWAP:
        return is_player(game, change->source) && change->source != change->player && change->life == 0 &&
               change->counter == 0 && change->flags == 0;
    case LP_CHANGE_TURN:
        return is_player(game, change->source) && in_range(change->life, 0, 1) &&
               in_range(change->counter, 0, LP_EXTRA_TURNS_MAX) && change->lowest == 0 && change->flags == 0 &&
               change->kept == 0;
    case LP_CHANGE_EXTRA_TURN:
        return change->source == 0 && change->life == 0 && change->counter == 0 && change->lowest == 0 &&
               change->flags == 0 && change->kept == 0;
    case LP_CHANGE_LEAVE:
        return change->source < LP_LEAVE_COUNT && in_range(change->counter, 0, LP_LEAVE_COUNT - 1) &&
               change->counter != change->source && change->flags == 0 &&
               ((change->life >= 0 && change->life < lp_game_players(game)) || change->life == LP_NO_PLAYER);
    default:
        return false;
    }
}

bool lp_history_is_valid(const lp_history_t *history, const lp_game_t *game)
{
    if (history == NULL || game == NULL || history->count > LP_HISTORY_SIZE || history->next >= LP_HISTORY_SIZE) {
        return false;
    }
    for (size_t i = 0; i < history->count; i++) {
        if (!is_valid_change(lp_history_entry(history, i), game)) {
            return false;
        }
    }
    /* A group's changes always follow its head; push frees them when it drops the head. */
    const lp_change_t *oldest = lp_history_entry(history, history->count - 1u);
    return oldest == NULL || (oldest->flags & LP_CHANGE_IN_GROUP) == 0;
}
