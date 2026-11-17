#include "lifepad/game.h"

static int clamp_life(int life)
{
    if (life < LP_LIFE_MIN) {
        return LP_LIFE_MIN;
    }
    if (life > LP_LIFE_MAX) {
        return LP_LIFE_MAX;
    }
    return life;
}

bool lp_game_init(lp_game_t *game, uint8_t players, int starting_life)
{
    if (players < 1 || players > LP_MAX_PLAYERS) {
        return false;
    }
    game->players = players;
    for (uint8_t i = 0; i < LP_MAX_PLAYERS; i++) {
        game->life[i] = clamp_life(starting_life);
    }
    return true;
}

bool lp_game_adjust(lp_game_t *game, uint8_t player, int delta)
{
    if (player >= game->players) {
        return false;
    }
    game->life[player] = clamp_life(game->life[player] + delta);
    return true;
}

int lp_game_life(const lp_game_t *game, uint8_t player)
{
    if (player >= game->players) {
        return 0;
    }
    return game->life[player];
}
