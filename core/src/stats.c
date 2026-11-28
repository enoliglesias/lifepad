#include "lifepad/stats.h"

#include <stddef.h>
#include <string.h>

static uint32_t add_saturating(uint32_t a, uint32_t b)
{
    return b > UINT32_MAX - a ? UINT32_MAX : a + b;
}

static bool is_player(const lp_game_t *game, uint8_t player)
{
    return player < lp_game_players(game);
}

/* Read as a byte: anything but 0 or 1 in a bool loaded from storage is undefined behavior to use. */
static bool is_ended(const lp_stats_t *stats)
{
    unsigned char value;
    memcpy(&value, &stats->ended, 1);
    return value != 0;
}

void lp_stats_reset(lp_stats_t *stats, const lp_game_t *game)
{
    if (stats == NULL || game == NULL) {
        return;
    }
    memset(stats, 0, sizeof *stats);
    stats->winner = LP_NO_PLAYER;
    for (uint8_t player = 0; player < LP_MAX_PLAYERS; player++) {
        stats->lowest_life[player] = is_player(game, player) ? lp_game_life(game, player) : 0;
    }
}

bool lp_stats_tick(lp_stats_t *stats, const lp_game_t *game, uint32_t ms)
{
    if (stats == NULL || game == NULL || is_ended(stats)) {
        return false;
    }
    stats->game_ms = add_saturating(stats->game_ms, ms);
    stats->current_turn_ms = add_saturating(stats->current_turn_ms, ms);
    const uint8_t monarch = lp_game_monarch(game);
    if (is_player(game, monarch)) {
        stats->monarch_ms[monarch] = add_saturating(stats->monarch_ms[monarch], ms);
    }
    return true;
}

static void close_turn(lp_stats_t *stats, uint8_t player)
{
    if (stats->turns[player] < UINT16_MAX) {
        stats->turns[player]++;
    }
    stats->turn_ms[player] = add_saturating(stats->turn_ms[player], stats->current_turn_ms);
    if (stats->current_turn_ms > stats->longest_turn_ms[player]) {
        stats->longest_turn_ms[player] = stats->current_turn_ms;
    }
    stats->current_turn_ms = 0;
}

bool lp_stats_end_turn(lp_stats_t *stats, const lp_game_t *game)
{
    if (stats == NULL || lp_game_players(game) == 0 || is_ended(stats)) {
        return false;
    }
    close_turn(stats, lp_game_active(game));
    return true;
}

bool lp_stats_turn_undone(lp_stats_t *stats, const lp_game_t *game, uint8_t player, uint32_t turn_ms,
                          uint32_t longest_ms)
{
    if (stats == NULL || !is_player(game, player) || is_ended(stats)) {
        return false;
    }
    if (stats->turns[player] > 0) {
        stats->turns[player]--;
    }
    stats->turn_ms[player] = stats->turn_ms[player] > turn_ms ? stats->turn_ms[player] - turn_ms : 0;
    stats->longest_turn_ms[player] = longest_ms;
    stats->current_turn_ms = add_saturating(stats->current_turn_ms, turn_ms);
    return true;
}

void lp_stats_restart_turn(lp_stats_t *stats)
{
    if (stats != NULL) {
        stats->current_turn_ms = 0;
    }
}

bool lp_stats_life_changed(lp_stats_t *stats, const lp_game_t *game, uint8_t player, int delta)
{
    if (stats == NULL || !is_player(game, player) || is_ended(stats)) {
        return false;
    }
    if (delta < 0) {
        stats->life_lost[player] = add_saturating(stats->life_lost[player], (uint32_t)(-(int64_t)delta));
    } else {
        stats->life_gained[player] = add_saturating(stats->life_gained[player], (uint32_t)delta);
    }
    const int life = lp_game_life(game, player);
    if (life < stats->lowest_life[player]) {
        stats->lowest_life[player] = life;
    }
    return true;
}

static uint32_t sub_saturating(uint32_t a, uint32_t b)
{
    return b > a ? 0 : a - b;
}

bool lp_stats_life_undone(lp_stats_t *stats, const lp_game_t *game, uint8_t player, int delta, int lowest)
{
    if (stats == NULL || !is_player(game, player) || is_ended(stats)) {
        return false;
    }
    if (delta < 0) {
        stats->life_lost[player] = sub_saturating(stats->life_lost[player], (uint32_t)(-(int64_t)delta));
    } else {
        stats->life_gained[player] = sub_saturating(stats->life_gained[player], (uint32_t)delta);
    }
    stats->lowest_life[player] = lowest;
    return true;
}

/* A player recorded as having left who came back, or left another way, while still out: the reason recorded
 * no longer says why they are out. A total that put them out first stays recorded. */
static bool reason_is_stale(const lp_stats_t *stats, const lp_game_t *game, uint8_t player)
{
    const uint8_t recorded = stats->out_reason[player];
    return (recorded == LP_OUT_CONCEDED || recorded == LP_OUT_LOST) &&
           lp_game_out_reason(game, player, NULL) != (lp_out_reason_t)recorded;
}

_Static_assert(LP_MAX_PLAYERS <= 8, "lp_stats_out_mask has one bit per seat in a uint8_t");

uint8_t lp_stats_out_mask(const lp_stats_t *stats)
{
    uint8_t mask = 0;
    for (uint8_t seat = 0; stats != NULL && seat < LP_MAX_PLAYERS; seat++) {
        if (stats->out_round[seat] != 0) {
            mask |= (uint8_t)(1u << seat);
        }
    }
    return mask;
}

void lp_stats_update_out(lp_stats_t *stats, const lp_game_t *game)
{
    if (stats == NULL || game == NULL || is_ended(stats)) {
        return;
    }
    for (uint8_t player = 0; player < lp_game_players(game); player++) {
        if (!lp_game_is_out(game, player)) {
            stats->out_round[player] = 0;
            stats->out_reason[player] = LP_OUT_NONE;
            stats->out_source[player] = 0;
        } else if (stats->out_round[player] == 0 || reason_is_stale(stats, game, player)) {
            uint8_t source = 0;
            stats->out_reason[player] = (uint8_t)lp_game_out_reason(game, player, &source);
            stats->out_source[player] = stats->out_reason[player] == LP_OUT_COMMANDER ? source : 0;
            stats->out_round[player] = lp_game_turn(game);
        }
    }
}

bool lp_stats_end(lp_stats_t *stats, const lp_game_t *game, const lp_settings_t *settings, uint8_t winner)
{
    if (stats == NULL || settings == NULL || lp_game_players(game) == 0 || is_ended(stats) ||
        (winner != LP_NO_PLAYER && !is_player(game, winner))) {
        return false;
    }
    close_turn(stats, lp_game_active(game));
    /* Only the seats in the game keep a name; the others stay empty. */
    memset(stats->names, 0, sizeof stats->names);
    for (uint8_t seat = 0; seat < lp_game_players(game); seat++) {
        /* lp_settings_seat_name returns at most LP_NAME_SIZE - 1 bytes from a valid slot. */
        const char *name = lp_settings_seat_name(settings, seat);
        if (lp_settings_is_stored_name(name)) {
            memcpy(stats->names[seat], name, strlen(name));
        }
    }
    stats->winner = winner;
    stats->ended = true;
    return true;
}

bool lp_stats_set_winner(lp_stats_t *stats, const lp_game_t *game, uint8_t winner)
{
    if (stats == NULL || !is_ended(stats) || stats->winner == LP_NO_PLAYER || !is_player(game, winner) ||
        stats->winner == winner) {
        return false;
    }
    stats->winner = winner;
    return true;
}

/* Whether the turn in progress belongs to `player` and still counts. */
static bool running_for(const lp_stats_t *stats, const lp_game_t *game, uint8_t player)
{
    return !is_ended(stats) && lp_game_active(game) == player;
}

uint16_t lp_stats_turns(const lp_stats_t *stats, const lp_game_t *game, uint8_t player)
{
    if (stats == NULL || !is_player(game, player)) {
        return 0;
    }
    const uint16_t turns = stats->turns[player];
    return running_for(stats, game, player) && turns < UINT16_MAX ? (uint16_t)(turns + 1) : turns;
}

uint32_t lp_stats_turn_ms(const lp_stats_t *stats, const lp_game_t *game, uint8_t player)
{
    if (stats == NULL || !is_player(game, player)) {
        return 0;
    }
    const uint32_t running = running_for(stats, game, player) ? stats->current_turn_ms : 0;
    return add_saturating(stats->turn_ms[player], running);
}

uint32_t lp_stats_longest_turn_ms(const lp_stats_t *stats, const lp_game_t *game, uint8_t player)
{
    if (stats == NULL || !is_player(game, player)) {
        return 0;
    }
    const uint32_t longest = stats->longest_turn_ms[player];
    if (running_for(stats, game, player) && stats->current_turn_ms > longest) {
        return stats->current_turn_ms;
    }
    return longest;
}

uint32_t lp_stats_average_turn_ms(const lp_stats_t *stats, const lp_game_t *game, uint8_t player)
{
    const uint16_t turns = lp_stats_turns(stats, game, player);
    return turns == 0 ? 0 : lp_stats_turn_ms(stats, game, player) / turns;
}

uint8_t lp_stats_slowest_player(const lp_stats_t *stats, const lp_game_t *game)
{
    if (stats == NULL || game == NULL) {
        return LP_NO_PLAYER;
    }
    uint8_t slowest = LP_NO_PLAYER;
    uint32_t longest = 0;
    for (uint8_t player = 0; player < lp_game_players(game); player++) {
        const uint32_t turn = lp_stats_longest_turn_ms(stats, game, player);
        if (turn > longest) {
            longest = turn;
            slowest = player;
        }
    }
    return slowest;
}

const char *lp_stats_name(const lp_stats_t *stats, uint8_t seat)
{
    if (stats == NULL || seat >= LP_MAX_PLAYERS || !is_ended(stats)) {
        return "";
    }
    return stats->names[seat];
}

void lp_stats_clear_clocks(lp_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    stats->game_ms = 0;
    stats->current_turn_ms = 0;
    memset(stats->turn_ms, 0, sizeof stats->turn_ms);
    memset(stats->longest_turn_ms, 0, sizeof stats->longest_turn_ms);
    memset(stats->monarch_ms, 0, sizeof stats->monarch_ms);
}

bool lp_stats_is_valid(const lp_stats_t *stats, const lp_game_t *game)
{
    if (stats == NULL || game == NULL) {
        return false;
    }
    unsigned char ended;
    memcpy(&ended, &stats->ended, 1);
    if (ended > 1 || (stats->winner != LP_NO_PLAYER && !is_player(game, stats->winner))) {
        return false;
    }
    for (uint8_t player = 0; player < LP_MAX_PLAYERS; player++) {
        if (!lp_settings_is_stored_name(stats->names[player])) {
            return false;
        }
        if (stats->out_reason[player] >= LP_OUT_COUNT ||
            (stats->out_source[player] != 0 && !is_player(game, stats->out_source[player]))) {
            return false;
        }
    }
    return true;
}
