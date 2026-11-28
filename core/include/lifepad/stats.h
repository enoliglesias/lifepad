/* Statistics for the game summary: turn times, life totals, eliminations and the end of the game.
 * Plain data next to lp_game_t; the caller reports elapsed time, so there is no clock here. */
#ifndef LIFEPAD_STATS_H
#define LIFEPAD_STATS_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/game.h"
#include "lifepad/settings.h"

typedef struct {
    uint32_t game_ms;         /* time the game has been played (on screen) */
    uint32_t current_turn_ms; /* the turn in progress */
    uint32_t turn_ms[LP_MAX_PLAYERS];         /* finished turns, total */
    uint32_t longest_turn_ms[LP_MAX_PLAYERS]; /* finished turns, longest */
    uint32_t monarch_ms[LP_MAX_PLAYERS];
    uint32_t life_lost[LP_MAX_PLAYERS];
    uint32_t life_gained[LP_MAX_PLAYERS];
    int32_t lowest_life[LP_MAX_PLAYERS];
    uint16_t turns[LP_MAX_PLAYERS];     /* finished turns */
    uint16_t out_round[LP_MAX_PLAYERS]; /* turn number when the player went out; 0 while in */
    uint8_t out_reason[LP_MAX_PLAYERS]; /* lp_out_reason_t */
    uint8_t out_source[LP_MAX_PLAYERS]; /* commander's seat for LP_OUT_COMMANDER, else 0 */
    uint8_t winner;                     /* a player or LP_NO_PLAYER */
    bool ended;
    /* Each seat's name when the game ended ("" for "Player N"), so later renames do not rewrite it. */
    char names[LP_MAX_PLAYERS][LP_NAME_SIZE];
} lp_stats_t;

/* Starts the statistics of `game` from zero: no time, no turns, each lowest life at the current total,
 * no winner. Does nothing for NULL arguments. */
void lp_stats_reset(lp_stats_t *stats, const lp_game_t *game);

/* Adds `ms` (saturating) to the game time, the turn in progress and the Monarch's time. Returns false
 * (nothing changed) for NULL arguments or once the game has ended. */
bool lp_stats_tick(lp_stats_t *stats, const lp_game_t *game, uint32_t ms);

/* Closes the active player's turn (count, total, longest) and starts the next at 0. Call it before
 * lp_game_end_turn. Returns false for NULL arguments, a game never started or an ended game. */
bool lp_stats_end_turn(lp_stats_t *stats, const lp_game_t *game);

/* Takes back a turn of `turn_ms` closed by lp_stats_end_turn when its End turn is undone: one turn and `turn_ms`
 * less for `player` (never below 0), their longest turn back to `longest_ms` (its value before), and `turn_ms`
 * added (saturating) to the turn in progress, so the turn handed back keeps its time plus the time since.
 * Returns false (nothing changed) for NULL arguments, an invalid player or an ended game. */
bool lp_stats_turn_undone(lp_stats_t *stats, const lp_game_t *game, uint8_t player, uint32_t turn_ms,
                          uint32_t longest_ms);

/* Drops the time of the turn in progress, for example when the first player is picked. Turns already
 * played keep counting, so picking the first player mid-game leaves them in the summary. Does nothing
 * for NULL. */
void lp_stats_restart_turn(lp_stats_t *stats);

/* Records a life change of `delta` already applied to `player` in `game` (and the new lowest life).
 * Returns false for NULL arguments, an invalid player or an ended game. */
bool lp_stats_life_changed(lp_stats_t *stats, const lp_game_t *game, uint8_t player, int delta);

/* Takes back a change of `delta` recorded with lp_stats_life_changed (subtracted from the life lost or
 * gained, never below 0) and sets `player`'s lowest life back to `lowest`, its value before the change.
 * Returns false (nothing changed) for NULL arguments, an invalid player or an ended game. */
bool lp_stats_life_undone(lp_stats_t *stats, const lp_game_t *game, uint8_t player, int delta, int lowest);

/* Records the turn number and the reason for every player who has gone out (lp_game_is_out) since the
 * last call, and clears players who are back in. A player who came back from leaving the game but is still
 * out on a total is recorded again with that reason. Does nothing for NULL arguments or an ended game. */
void lp_stats_update_out(lp_stats_t *stats, const lp_game_t *game);

/* One bit per seat (bit 0 is seat 0) for every player recorded as out (`out_round` other than 0), or 0 for NULL.
 * Compared before and after lp_stats_update_out, it tells who has just gone out. */
uint8_t lp_stats_out_mask(const lp_stats_t *stats);

/* Closes the turn in progress as a played turn, keeps the name of each seat in the game from `settings`
 * (other seats get ""), and ends the
 * game with `winner` (a player or LP_NO_PLAYER). Returns false for NULL arguments, an invalid winner or
 * a game that already ended. */
bool lp_stats_end(lp_stats_t *stats, const lp_game_t *game, const lp_settings_t *settings, uint8_t winner);

/* Fixes the winner of an ended game, for a wrong pick; the names and times it kept stay. Returns false (nothing
 * changed) for NULL arguments, a game that has not ended or ended with no winner (not a wrong pick), a player
 * not in the game, or the current winner. */
bool lp_stats_set_winner(lp_stats_t *stats, const lp_game_t *game, uint8_t winner);

/* The name a finished game kept for `seat`, or "" for the default ("Player N"), while the game runs, for
 * NULL or for an invalid seat. Never NULL. */
const char *lp_stats_name(const lp_stats_t *stats, uint8_t seat);

/* Turns played by `player`, counting the turn in progress for the active player while the game runs;
 * 0 for invalid arguments. */
uint16_t lp_stats_turns(const lp_stats_t *stats, const lp_game_t *game, uint8_t player);

/* Time `player` spent in their turns, counting the turn in progress; 0 for invalid arguments. */
uint32_t lp_stats_turn_ms(const lp_stats_t *stats, const lp_game_t *game, uint8_t player);

/* `player`'s longest turn, counting the turn in progress; 0 for invalid arguments. */
uint32_t lp_stats_longest_turn_ms(const lp_stats_t *stats, const lp_game_t *game, uint8_t player);

/* lp_stats_turn_ms divided by lp_stats_turns, or 0 with no turns. */
uint32_t lp_stats_average_turn_ms(const lp_stats_t *stats, const lp_game_t *game, uint8_t player);

/* The player with the longest single turn (the first in seat order on a tie), or LP_NO_PLAYER when no
 * turn time was counted or for invalid arguments. */
uint8_t lp_stats_slowest_player(const lp_stats_t *stats, const lp_game_t *game);

/* Zeroes every time field, so two states can be compared without the clocks. Does nothing for NULL. */
void lp_stats_clear_clocks(lp_stats_t *stats);

/* Whether `stats` loaded from storage fits `game`: winner, out reasons and sources in range, kept names
 * that pass lp_settings_is_stored_name, and an `ended` byte of 0 or 1. False for NULL arguments. */
bool lp_stats_is_valid(const lp_stats_t *stats, const lp_game_t *game);

#endif
