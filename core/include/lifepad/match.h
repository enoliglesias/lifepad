/* The score of a best-of-three match: Standard 1v1, where the first player to win LP_MATCH_WINS games wins
 * the match. Plain data next to the game, which a restart for the next game leaves alone. No UI or clock. */
#ifndef LIFEPAD_MATCH_H
#define LIFEPAD_MATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/game.h"

#define LP_MATCH_PLAYERS 2
#define LP_MATCH_WINS 2
#define LP_MATCH_GAMES (2 * LP_MATCH_WINS - 1)

/* A player's opponent is the other seat, which needs exactly two players. */
_Static_assert(LP_MATCH_PLAYERS == 2, "lp_match_opponent assumes a match between two players");

typedef struct {
    bool on;                        /* the game in progress is part of a match */
    uint8_t wins[LP_MATCH_PLAYERS]; /* games each player won, 0..LP_MATCH_WINS */
} lp_match_t;

/* Starts a match at 0-0, or clears it to no match with `on` false. Does nothing for NULL. */
void lp_match_start(lp_match_t *match, bool on);

/* Whether a match is being played; false for NULL. */
bool lp_match_on(const lp_match_t *match);

/* The games `player` won; 0 with no match, for NULL or for a player other than 0 and 1. */
uint8_t lp_match_wins(const lp_match_t *match, uint8_t player);

/* Counts one more game won by `winner`. Returns false (nothing changed) for NULL, with no match, for an
 * invalid player, or when the match already has a winner. */
bool lp_match_record_win(lp_match_t *match, uint8_t winner);

/* Sets the games `player` won, for fixes by hand, from 0 to LP_MATCH_WINS - 1: only a game played to its end
 * decides the match, so a fix can take a win back but never hand out the deciding one. Returns false (nothing
 * changed) for NULL, with no match, for an invalid player, or for `wins` of LP_MATCH_WINS or more. */
bool lp_match_set_wins(lp_match_t *match, uint8_t player, uint8_t wins);

/* Moves one game won from `from` to `to`, when the winner of the game just played is fixed. Returns false
 * (nothing changed) for NULL, with no match, for invalid or equal players, when `from` has no win, or when
 * `to` already won the match. */
bool lp_match_move_win(lp_match_t *match, uint8_t from, uint8_t to);

/* The player who won LP_MATCH_WINS games, or LP_NO_PLAYER (also with no match or for NULL). */
uint8_t lp_match_winner(const lp_match_t *match);

/* The games either player won so far; 0 with no match or for NULL. */
uint8_t lp_match_played(const lp_match_t *match);

/* The number of the game being played: lp_match_played + 1, at most LP_MATCH_GAMES; 0 with no match or for
 * NULL. */
uint8_t lp_match_game(const lp_match_t *match);

/* The other player of the match, or LP_NO_PLAYER for an invalid player. */
uint8_t lp_match_opponent(uint8_t player);

/* Whether a match loaded from storage is possible: `on` stored as 0 or 1, each count in 0..LP_MATCH_WINS,
 * at most one winner, and both counts 0 with no match. False for NULL. */
bool lp_match_is_valid(const lp_match_t *match);

#endif
