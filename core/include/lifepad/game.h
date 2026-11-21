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
/* The most extra turns the active player can have queued at once. */
#define LP_EXTRA_TURNS_MAX 9

/* Casts of a commander from the command zone; each adds 2 to its tax, so the tax stays two digits. */
#define LP_COMMANDER_CASTS_MAX 49

/* A player with this much poison, or this much damage from one commander, has lost. */
#define LP_POISON_LETHAL 10
#define LP_COMMANDER_DAMAGE_LETHAL 21

/* "Nobody", for example when there is no Monarch. */
#define LP_NO_PLAYER UINT8_MAX

/* Reminders each player keeps for triggers that repeat every turn, and the most life or cards one names. */
#define LP_REMINDERS_MAX 3
#define LP_REMINDER_AMOUNT_MAX 20

typedef enum {
    LP_REMINDER_UPKEEP,   /* when the player's turn begins */
    LP_REMINDER_END_STEP, /* when the player ends their turn */
    LP_REMINDER_WHEN_COUNT
} lp_reminder_when_t;

typedef enum {
    LP_REMINDER_LOSE_LIFE,
    LP_REMINDER_GAIN_LIFE,
    LP_REMINDER_DRAW,
    LP_REMINDER_OTHER, /* a trigger with no text and no amount */
    LP_REMINDER_WHAT_COUNT
} lp_reminder_what_t;

typedef struct {
    uint8_t when;   /* lp_reminder_when_t */
    uint8_t what;   /* lp_reminder_what_t */
    uint8_t amount; /* life or cards, 1..LP_REMINDER_AMOUNT_MAX; 0 for LP_REMINDER_OTHER */
} lp_reminder_t;

typedef struct {
    int life[LP_MAX_PLAYERS];
    uint8_t poison[LP_MAX_PLAYERS];
    /* Indexed [victim][source]: damage `victim` has taken from `source`'s commander. */
    uint8_t commander_damage[LP_MAX_PLAYERS][LP_MAX_PLAYERS];
    uint8_t commander_casts[LP_MAX_PLAYERS]; /* commander tax: 2 per cast */
    uint8_t monarch;
    int starting_life;
    uint16_t turn;
    uint8_t players;
    uint8_t active;
    uint8_t first;
    uint8_t extra_turns; /* extra turns the active player has queued, 0..LP_EXTRA_TURNS_MAX */
    /* Per player, the reasons to be out (LP_OUT_MASK bits) that lp_game_keep_in accepted; each bit
     * clears as soon as its reason does. */
    uint8_t kept_reasons[LP_MAX_PLAYERS];
    uint8_t left[LP_MAX_PLAYERS]; /* lp_leave_t */
    /* Each player's reminders, the first `reminder_count` slots in the order added; the rest stay zeroed. */
    lp_reminder_t reminders[LP_MAX_PLAYERS][LP_REMINDERS_MAX];
    uint8_t reminder_count[LP_MAX_PLAYERS];
} lp_game_t;

/* Why a player has lost: leaving first, then the totals in this order. */
typedef enum {
    LP_OUT_NONE,
    LP_OUT_LIFE,      /* life 0 or less */
    LP_OUT_POISON,    /* LP_POISON_LETHAL or more */
    LP_OUT_COMMANDER, /* LP_COMMANDER_DAMAGE_LETHAL or more from one commander */
    LP_OUT_CONCEDED,  /* left the game: LP_LEAVE_CONCEDED */
    LP_OUT_LOST,      /* left the game: LP_LEAVE_LOST */
    LP_OUT_COUNT
} lp_out_reason_t;

/* Whether a player left the game for a reason Lifepad cannot see. */
typedef enum {
    LP_LEAVE_NONE,     /* still in */
    LP_LEAVE_CONCEDED,
    LP_LEAVE_LOST,     /* lost another way: an empty library, a card that says so */
    LP_LEAVE_COUNT
} lp_leave_t;

/* Bit of a reason in `kept_reasons`. */
#define LP_OUT_MASK(reason) ((uint8_t)(1u << (reason)))
#define LP_OUT_ALL (LP_OUT_MASK(LP_OUT_LIFE) | LP_OUT_MASK(LP_OUT_POISON) | LP_OUT_MASK(LP_OUT_COMMANDER))

/* Starts a game: every life slot at `starting_life` (clamped), counters, the Monarch and the reminders cleared,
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

/* Ends the active player's turn. With an extra turn queued (lp_game_add_extra_turn) and the active player not
 * out, they use it and stay active, and the turn number stays. Otherwise their queued extra turns are dropped
 * and the turn passes to the next player in seat order who is not out (lp_game_is_out); if every other player
 * is out, to the next seat. The turn goes up each time play passes the first player's seat.
 * Returns false for a game never initialized. */
bool lp_game_end_turn(lp_game_t *game);

/* Queues an extra turn for the active player, taken at their next lp_game_end_turn. Returns false for a game
 * never initialized, LP_EXTRA_TURNS_MAX already queued, or an active player who is out. */
bool lp_game_add_extra_turn(lp_game_t *game);

/* Takes back the newest queued extra turn (for undo). Returns false for NULL or with none queued. */
bool lp_game_remove_extra_turn(lp_game_t *game);

/* The extra turns the active player has queued; 0 for a game never initialized. */
uint8_t lp_game_extra_turns(const lp_game_t *game);

/* Undoes an End turn: `player` is active again, with the turn number `turn` and `extra_turns` queued.
 * Returns false (nothing changed) for a game never initialized, an invalid player, `turn` outside
 * 1..LP_TURN_MAX or `extra_turns` above LP_EXTRA_TURNS_MAX. */
bool lp_game_take_back_turn(lp_game_t *game, uint8_t player, uint16_t turn, uint8_t extra_turns);

/* Sets the turn number to correct a mistake. Returns false for a game never initialized or unless
 * `turn` is in 1..LP_TURN_MAX. */
bool lp_game_set_turn(lp_game_t *game, uint16_t turn);

/* Makes `player` the first and active player, restarts the turn count at 1 and drops queued extra turns.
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

/* Adds `delta` to the times `player` cast their commander, clamped to 0..LP_COMMANDER_CASTS_MAX. Returns
 * false for an invalid player. */
bool lp_game_adjust_commander_casts(lp_game_t *game, uint8_t player, int delta);

/* The times `player` cast their commander, or 0 for an invalid player. */
uint8_t lp_game_commander_casts(const lp_game_t *game, uint8_t player);

/* The extra mana `player` pays for their commander: 2 per cast; 0 for an invalid player. */
unsigned lp_game_commander_tax(const lp_game_t *game, uint8_t player);

/* Makes `player` leave the game (LP_LEAVE_CONCEDED or LP_LEAVE_LOST) or come back (LP_LEAVE_NONE). A player
 * who left is out whatever their totals, which stay as they are, and cannot be kept in. The turn does not
 * pass (a turn runs to its end without its active player). When the Monarch leaves, the crown goes to the
 * active player, or, when the Monarch is the active player or the active player is out, to the next player
 * after the active player in turn order who is not out (nobody if no one is); coming back moves nothing. Returns false for an
 * invalid player or `how`, or when `how` is already the player's state. */
bool lp_game_set_left(lp_game_t *game, uint8_t player, lp_leave_t how);

/* Whether `player` left the game; LP_LEAVE_NONE for an invalid player. */
lp_leave_t lp_game_left(const lp_game_t *game, uint8_t player);

/* Why `player` has lost: LP_OUT_CONCEDED or LP_OUT_LOST for a player who left; otherwise the first
 * reason (in enum order) that lp_game_keep_in did not accept, or,
 * when every current reason was accepted, the first current one. LP_OUT_NONE when there is none or
 * for an invalid player. For LP_OUT_COMMANDER, `source` (if not NULL) gets the commander's seat;
 * otherwise it is left as is. */
lp_out_reason_t lp_game_out_reason(const lp_game_t *game, uint8_t player, uint8_t *source);

/* Whether `player` left the game or has a reason to be out that lp_game_keep_in did not accept. False for
 * an invalid player. */
bool lp_game_is_out(const lp_game_t *game, uint8_t player);

/* Keeps a player who has lost in the game for every reason they have now. Each reason stays accepted
 * until it clears (any later life or counter change that removes it); a new reason puts the player
 * out again. Returns false for an invalid player, one who left, or one with no reason to be out. */
bool lp_game_keep_in(lp_game_t *game, uint8_t player);

/* The reasons to be out that lp_game_keep_in accepted for `player` and that still hold (LP_OUT_MASK bits);
 * 0 for an invalid player. */
uint8_t lp_game_kept_in(const lp_game_t *game, uint8_t player);

/* Sets the accepted reasons back, for example when a change is undone; only the reasons `player` has now
 * are kept. Returns false for an invalid player or bits outside LP_OUT_ALL. */
bool lp_game_set_kept_in(lp_game_t *game, uint8_t player, uint8_t reasons);

/* Appends a reminder to `player`'s list. Returns false (nothing changed) for an invalid player, a full list
 * (LP_REMINDERS_MAX), an unknown `when` or `what`, or an amount outside 1..LP_REMINDER_AMOUNT_MAX for life and
 * draw; the amount of LP_REMINDER_OTHER is ignored and stored as 0. */
bool lp_game_add_reminder(lp_game_t *game, uint8_t player, lp_reminder_t reminder);

/* Removes `player`'s reminder `index`; the later ones move down. Returns false for an invalid player or index. */
bool lp_game_remove_reminder(lp_game_t *game, uint8_t player, uint8_t index);

/* How many reminders `player` has; 0 for an invalid player. */
uint8_t lp_game_reminder_count(const lp_game_t *game, uint8_t player);

/* Copies `player`'s reminder `index` to `reminder`. Returns false (`reminder` untouched) for an invalid player
 * or index, or a NULL `reminder`. */
bool lp_game_reminder(const lp_game_t *game, uint8_t player, uint8_t index, lp_reminder_t *reminder);

/* With 2 or more players, the only player who is not out; LP_NO_PLAYER otherwise or for NULL. */
uint8_t lp_game_last_player(const lp_game_t *game);

/* Total damage `source`'s commander has dealt to the other players; 0 for an invalid player. */
unsigned lp_game_commander_damage_dealt(const lp_game_t *game, uint8_t source);

/* Total commander damage `victim` has taken from every commander; 0 for an invalid player. */
unsigned lp_game_commander_damage_taken(const lp_game_t *game, uint8_t victim);

/* Whether every field holds an allowed value for a started game (1..LP_MAX_PLAYERS players), reminders
 * included (every slot past a player's count zeroed). Use it on a game loaded from storage. `starting_life`
 * is not checked (lp_game_init clamps it). False for NULL. */
bool lp_game_is_valid(const lp_game_t *game);

#endif
