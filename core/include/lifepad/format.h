/* Game formats: the starting life and player counts each one allows. No UI or hardware code here. */
#ifndef LIFEPAD_FORMAT_H
#define LIFEPAD_FORMAT_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/game.h"

typedef enum {
    LP_FORMAT_STANDARD,
    LP_FORMAT_COMMANDER,
    LP_FORMAT_COUNT
} lp_format_t;

/* Life each player starts with (20 Standard, 40 Commander), or 0 if `format` is not a valid format. */
int lp_format_starting_life(lp_format_t format);

/* Fewest players `format` allows (2 for both), or 0 if `format` is not a valid format. */
uint8_t lp_format_min_players(lp_format_t format);

/* Most players `format` allows (2 Standard, 4 Commander), or 0 if `format` is not a valid format. */
uint8_t lp_format_max_players(lp_format_t format);

/* Starts a new game of `format` with `players` at the format's starting life.
 * Returns false (and leaves `game` untouched) if `format` is invalid or `players` is outside its range. */
bool lp_format_new_game(lp_game_t *game, lp_format_t format, uint8_t players);

#endif
