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

bool lp_game_adjust(lp_game_t *game, uint8_t player, int delta)
{
    if (!is_player(game, player)) {
        return false;
    }
    /* Clamp the delta first so `life + delta` cannot overflow int. */
    const int bounded = clamp_int(delta, LP_LIFE_MIN - LP_LIFE_MAX, LP_LIFE_MAX - LP_LIFE_MIN);
    game->life[player] = clamp_int(game->life[player] + bounded, LP_LIFE_MIN, LP_LIFE_MAX);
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

bool lp_game_end_turn(lp_game_t *game)
{
    if (game == NULL || game->players == 0) {
        return false;
    }
    game->active = (uint8_t)((game->active + 1) % game->players);
    if (game->active == game->first && game->turn < LP_TURN_MAX) {
        game->turn++;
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
    return true;
}

uint8_t lp_game_commander_damage(const lp_game_t *game, uint8_t victim, uint8_t source)
{
    if (!is_player(game, victim) || !is_player(game, source)) {
        return 0;
    }
    return game->commander_damage[victim][source];
}
