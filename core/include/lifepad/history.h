/* The log of a game's life and counter changes, End turn and extra turns, with undo, and group life changes
 * (drain, each opponent, everyone). Every change goes through here so game, statistics and log stay in step.
 * No clock, no UI. */
#ifndef LIFEPAD_HISTORY_H
#define LIFEPAD_HISTORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lifepad/game.h"
#include "lifepad/stats.h"

/* End turn takes an entry per turn, so this holds a few rounds of a 4-player game. */
#define LP_HISTORY_SIZE 48
#define LP_GROUP_AMOUNT_MAX 99

typedef enum {
    LP_CHANGE_LIFE,
    LP_CHANGE_POISON,
    LP_CHANGE_COMMANDER, /* commander damage, with the life it took when it lowers life */
    LP_CHANGE_TAX,       /* commander casts (each one +2 tax) */
    LP_CHANGE_GROUP,     /* the head of a group action; changes nothing itself */
    LP_CHANGE_LEAVE,     /* a player left the game or came back */
    LP_CHANGE_SWAP,      /* the head of a life swap; changes nothing itself */
    LP_CHANGE_TURN,       /* End turn */
    LP_CHANGE_EXTRA_TURN, /* an extra turn queued by the active player */
    LP_CHANGE_KIND_COUNT
} lp_change_kind_t;

typedef enum {
    LP_GROUP_DRAIN,           /* each opponent loses the amount, the actor gains what they lost */
    LP_GROUP_OPPONENTS_LOSE,  /* each opponent loses the amount */
    LP_GROUP_ALL_LOSE,        /* every player loses the amount */
    LP_GROUP_ALL_GAIN,        /* every player gains the amount */
    LP_GROUP_COUNT
} lp_group_t;

/* A change made by a group action or a swap: undone together with the head before it. */
#define LP_CHANGE_IN_GROUP 0x01u

typedef struct {
    /* life change applied; for LP_CHANGE_GROUP, the action's amount; for LP_CHANGE_LEAVE, the Monarch
     * before the change (LP_NO_PLAYER for none); for LP_CHANGE_TURN, how much the turn number went up (0 or 1) */
    int16_t life;
    int16_t lowest;  /* the player's lowest life (statistics) before the change */
    uint16_t turn;   /* lp_game_turn when it happened */
    /* poison, commander damage or commander casts change applied; for LP_CHANGE_LEAVE, the new lp_leave_t; for
     * LP_CHANGE_TURN, the extra turns queued before it */
    int8_t counter;
    uint8_t player;  /* the player changed; for LP_CHANGE_GROUP, the one who did the action; for LP_CHANGE_SWAP,
                      * the one who asked for it; for LP_CHANGE_TURN, the one who ended their turn; for
                      * LP_CHANGE_EXTRA_TURN, the one who queued it */
    /* the commander's seat for LP_CHANGE_COMMANDER, the lp_group_t for LP_CHANGE_GROUP, the other player for
     * LP_CHANGE_SWAP, the lp_leave_t before the change for LP_CHANGE_LEAVE, the player whose turn began for
     * LP_CHANGE_TURN (the same one after an extra turn) */
    uint8_t source;
    uint8_t kind;    /* lp_change_kind_t */
    uint8_t flags;   /* LP_CHANGE_IN_GROUP or 0 */
    uint8_t kept;    /* the player's accepted reasons to be out (lp_game_kept_in) before the change */
    /* For LP_CHANGE_TURN, the time of the turn it closed and the player's longest turn before it; else 0. */
    uint32_t turn_ms;
    uint32_t longest_ms;
} lp_change_t;

/* When the head of a group or a swap is dropped from a full log, the changes it made lose LP_CHANGE_IN_GROUP
 * and are undone one at a time from then on. */
typedef struct {
    lp_change_t changes[LP_HISTORY_SIZE]; /* a ring; the newest is just before `next` */
    uint8_t count;
    uint8_t next;
} lp_history_t;

/* Empties the log. Does nothing for NULL. */
void lp_history_clear(lp_history_t *history);

/* Each change function below applies the change to `game`, records it in `stats` and logs what was
 * actually applied (after clamping; nothing applied is not logged). With `merge`, the change joins the
 * newest entry when it is for the same player, kind and source, in the same turn, not part of a group,
 * and goes in the same direction; otherwise it starts a new entry, dropping the oldest when the log is
 * full. They return false (nothing changed) for NULL arguments, an invalid player or source, a game
 * never started, or an ended game (`stats->ended`). Call lp_stats_update_out afterwards. */

/* Adds `delta` to `player`'s life. */
bool lp_history_life(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta,
                     bool merge);

/* Adds `delta` to `player`'s poison. */
bool lp_history_poison(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta,
                       bool merge);

/* Adds `delta` to the times `player` cast their commander (each one +2 tax). */
bool lp_history_tax(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, int delta,
                    bool merge);

/* Adds `delta` to the damage `victim` took from `source`'s commander and, with `lowers_life`, changes the
 * victim's life by the opposite of the damage applied (one entry for both). */
bool lp_history_commander(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t victim,
                          uint8_t source, int delta, bool lowers_life, bool merge);

/* Applies `action` for `actor` with `amount` in 1..LP_GROUP_AMOUNT_MAX. Opponents and "every player"
 * leave out players who are out (lp_game_is_out). Logs a group head, then one entry per player whose
 * life changed; nothing is logged when no life changed. Never merges. Also false for an invalid action
 * or amount, and for LP_GROUP_DRAIN or LP_GROUP_OPPONENTS_LOSE when `actor` is out. */
bool lp_history_group(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t actor,
                      lp_group_t action, int amount);

/* Exchanges the life totals of `player` and `other`: each gains or loses the difference. Logs a swap head
 * (LP_CHANGE_SWAP), then one life change per player, undone together; with equal totals nothing changes and
 * nothing is logged. Never merges. Also false when the two are the same player or either is out
 * (lp_game_is_out). */
bool lp_history_swap(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, uint8_t other);

/* Makes `player` leave the game or come back (lp_game_set_left) and logs it with the Monarch before the
 * change, so undoing the leave of a Monarch gives them the crown back. Never merges. Also false when lp_game_set_left is. */
bool lp_history_leave(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player, lp_leave_t how);

/* Ends the active player's turn: lp_stats_end_turn, then lp_game_end_turn (which uses a queued extra turn), and
 * logs it. Never merges. Returns false (nothing changed) for NULL arguments, a game never started or an ended
 * game (`stats->ended`). */
bool lp_history_end_turn(lp_history_t *history, lp_game_t *game, lp_stats_t *stats);

/* Queues an extra turn for `player`, who must be the active player (lp_game_add_extra_turn), and logs it.
 * Returns false (nothing changed) for NULL arguments, a game never started or ended, another player, or when
 * lp_game_add_extra_turn is false. */
bool lp_history_extra_turn(lp_history_t *history, lp_game_t *game, lp_stats_t *stats, uint8_t player);

/* Makes `player` first and active with the turn count back at 1 (lp_game_set_first_player), and removes the
 * End turn and extra turn entries, keeping the others in order: in a new turn order, undoing an old pass would
 * hand the turn to someone the new order does not name. Returns false (nothing changed) for NULL arguments or
 * when lp_game_set_first_player is false. */
bool lp_history_set_first_player(lp_history_t *history, lp_game_t *game, uint8_t player);

/* Removes the newest entry, or the newest group or swap with all its changes, and applies the opposite changes
 * to `game` and `stats` (life lost or gained taken back, the lowest life and the kept-in reasons restored;
 * undoing a Monarch's leave also gives them the crown back; undoing an End turn makes its player active again
 * with the turn number less what the pass added (never below 1), the extra turns queued before it and the closed turn's time
 * back in the turn in progress; undoing an extra turn removes it from the queue).
 * Returns false with an empty log, NULL arguments or an ended game. Call lp_stats_update_out afterwards. */
bool lp_history_undo(lp_history_t *history, lp_game_t *game, lp_stats_t *stats);

/* The number of entries (group heads and their changes count separately); 0 for NULL. */
uint8_t lp_history_count(const lp_history_t *history);

/* The entry `index` places back from the newest (0 is the newest), or NULL out of range or for NULL. */
const lp_change_t *lp_history_entry(const lp_history_t *history, size_t index);

/* Whether a log loaded from storage fits `game`: count and ring position in range; every entry with a
 * known kind, a player of the game, a valid source (another player's commander, or a group action),
 * known flags and kept reasons (a swap head: another player as its source, no life or counter change and no
 * flags), a turn in 1..LP_TURN_MAX, a lowest life in the life range, a counter
 * change within LP_COUNTER_MAX (LP_COMMANDER_CASTS_MAX for tax), no life change on poison and tax
 * entries, a leave between two different lp_leave_t values with a Monarch that is a player or LP_NO_PLAYER
 * and no flags, a life change the life range allows (a group's amount in 1..LP_GROUP_AMOUNT_MAX); an End turn
 * with players as its player and source, a turn number change of 0 or 1, 0..LP_EXTRA_TURNS_MAX extra turns
 * before and no lowest life, flags or kept reasons; an extra turn with nothing but its player and turn; no turn
 * times on any other entry; and an oldest entry that is not part of a group. Slots past the count are not checked. False for NULL
 * arguments. */
bool lp_history_is_valid(const lp_history_t *history, const lp_game_t *game);

#endif
