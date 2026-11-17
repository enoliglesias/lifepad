/* Game state shared by the simulator and the firmware. No UI or hardware code here. */
#ifndef LIFEPAD_GAME_H
#define LIFEPAD_GAME_H

#include <stdbool.h>
#include <stdint.h>

#define LP_MAX_PLAYERS 4

/* Life is clamped so a stray tap burst can never overflow the on-screen label. */
#define LP_LIFE_MIN (-999)
#define LP_LIFE_MAX 999

typedef struct {
    int life[LP_MAX_PLAYERS];
    uint8_t players;
} lp_game_t;

/* Resets the game. Returns false (and leaves `game` untouched) if `players` is not in 1..LP_MAX_PLAYERS. */
bool lp_game_init(lp_game_t *game, uint8_t players, int starting_life);

/* Adds `delta` to a player's life, clamped to the allowed range. Returns false if `player` is out of range. */
bool lp_game_adjust(lp_game_t *game, uint8_t player, int delta);

/* Returns a player's life, or 0 if `player` is out of range. */
int lp_game_life(const lp_game_t *game, uint8_t player);

#endif
