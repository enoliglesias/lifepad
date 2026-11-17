/* Game state shared by the simulator and the firmware. No UI or hardware code here. */
#ifndef LIFEPAD_GAME_H
#define LIFEPAD_GAME_H

#include <stdbool.h>
#include <stdint.h>

#define LP_MAX_PLAYERS 4

/* Life is clamped so a stray tap burst can never overflow the on-screen label. */
#define LP_LIFE_MIN (-999)
#define LP_LIFE_MAX 999

/* Upper bound for poison and commander damage; both start at 0. */
#define LP_COUNTER_MAX 99

#define LP_TURN_MAX 999

/* "Nobody", for example when there is no Monarch. */
#define LP_NO_PLAYER UINT8_MAX

typedef struct {
    int life[LP_MAX_PLAYERS];
    uint8_t poison[LP_MAX_PLAYERS];
    /* Indexed [victim][source]: damage `victim` has taken from `source`'s commander. */
    uint8_t commander_damage[LP_MAX_PLAYERS][LP_MAX_PLAYERS];
    uint8_t monarch;
    int starting_life;
    uint16_t turn;
    uint8_t players;
    uint8_t active;
    uint8_t first;
} lp_game_t;

/* Starts a game: every life slot at `starting_life` (clamped), counters and the Monarch cleared,
 * player 0 first and active, turn 1. Returns false (and leaves `game` untouched) if `game` is
 * NULL or `players` is not in 1..LP_MAX_PLAYERS. */
bool lp_game_init(lp_game_t *game, uint8_t players, int starting_life);

/* The number of players, or 0 for a game never initialized (or NULL). */
uint8_t lp_game_players(const lp_game_t *game);

/* Starts the game again with the same players and starting life. Returns false if the game was
 * never initialized. */
bool lp_game_restart(lp_game_t *game);

/* Adds `delta` to a player's life, clamped to the allowed range. Returns false if `player` is out of range. */
bool lp_game_adjust(lp_game_t *game, uint8_t player, int delta);

/* Returns a player's life, or 0 if `player` is out of range. */
int lp_game_life(const lp_game_t *game, uint8_t player);

/* The player whose turn it is (0 for a game never initialized). */
uint8_t lp_game_active(const lp_game_t *game);

/* Each player's own turn number: it goes up when play returns to the first player. */
uint16_t lp_game_turn(const lp_game_t *game);

/* Passes the turn to the next player in seat order. Returns false for a game never initialized. */
bool lp_game_end_turn(lp_game_t *game);

/* Sets the turn number to correct a mistake. Returns false for a game never initialized or unless
 * `turn` is in 1..LP_TURN_MAX. */
bool lp_game_set_turn(lp_game_t *game, uint16_t turn);

/* Makes `player` the first and active player and restarts the turn count at 1.
 * Returns false if `player` is out of range. */
bool lp_game_set_first_player(lp_game_t *game, uint8_t player);

/* Makes `player` the Monarch, or removes it if `player` already is. Returns false for an invalid player. */
bool lp_game_toggle_monarch(lp_game_t *game, uint8_t player);

/* The Monarch, or LP_NO_PLAYER if nobody is (or `game` is NULL). */
uint8_t lp_game_monarch(const lp_game_t *game);

/* Adds `delta` to a player's poison, clamped to 0..LP_COUNTER_MAX. Returns false if `player` is out of range. */
bool lp_game_adjust_poison(lp_game_t *game, uint8_t player, int delta);

/* A player's poison, or 0 if `player` is out of range. */
uint8_t lp_game_poison(const lp_game_t *game, uint8_t player);

/* Adds `delta` to the damage `victim` has taken from `source`'s commander, clamped to
 * 0..LP_COUNTER_MAX. With `lowers_life`, the victim's life changes by the opposite of the change
 * actually applied. Returns false if either player is out of range or they are the same player. */
bool lp_game_adjust_commander_damage(lp_game_t *game, uint8_t victim, uint8_t source, int delta,
                                     bool lowers_life);

/* Damage `victim` has taken from `source`'s commander, or 0 for invalid players. */
uint8_t lp_game_commander_damage(const lp_game_t *game, uint8_t victim, uint8_t source);

#endif
