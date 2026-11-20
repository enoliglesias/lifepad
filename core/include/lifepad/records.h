/* The playgroup's records: running totals per saved name across finished games. Plain data with no UI or
 * clock; the caller passes the time and decides when a game counts (see knowledge/domain/records.md). */
#ifndef LIFEPAD_RECORDS_H
#define LIFEPAD_RECORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/format.h"
#include "lifepad/game.h"
#include "lifepad/match.h"
#include "lifepad/settings.h"
#include "lifepad/stats.h"

/* Names with records; more than the saved names, so a renamed slot does not lose the old name at once. */
#define LP_RECORDS_NAMES 16
/* No entry: lp_records_find and lp_records_nemesis. */
#define LP_RECORDS_NONE UINT8_MAX

/* "LPRC" */
#define LP_RECORDS_MAGIC 0x4352504Cu
/* Bump by hand whenever lp_records_save_t or what it holds changes layout, including LP_NAME_SIZE, LP_OUT_COUNT
 * or LP_MAX_PLAYERS (records.c fails to build until the expected size is updated): older blobs are then
 * rejected. */
#define LP_RECORDS_VERSION 1u

typedef enum {
    LP_RECORD_COMMANDER, /* a Commander game */
    LP_RECORD_STANDARD,  /* a single Standard game */
    LP_RECORD_MATCH,     /* a best-of-three match, counted once */
    LP_RECORD_KIND_COUNT
} lp_record_kind_t;

typedef struct {
    char name[LP_NAME_SIZE];               /* "" for a free entry */
    uint16_t played[LP_RECORD_KIND_COUNT];
    uint16_t won[LP_RECORD_KIND_COUNT];
    uint16_t out[LP_OUT_COUNT];            /* single games lost, by lp_out_reason_t (NONE: still in at the end) */
    uint16_t beaten_by[LP_RECORDS_NAMES];  /* games and matches lost to the name in each entry */
    int16_t streak;                        /* > 0: wins in a row; < 0: losses in a row */
    uint32_t turn_ms;                      /* single games: time in own turns */
    uint32_t turns;                        /* single games: own turns */
    uint32_t longest_game_ms;              /* single games */
    uint32_t last_game;                    /* `games` when this name last counted, to pick an entry to reuse */
} lp_record_t;

typedef struct {
    lp_record_t entries[LP_RECORDS_NAMES];
    uint32_t games;                          /* counted games and matches; also the last one's number */
    uint16_t kind_games[LP_RECORD_KIND_COUNT];
    uint16_t first_won;                      /* single games won by the player who went first */
    uint32_t game_ms;                        /* single games, total length */
    uint32_t longest_game_ms;                /* single games */
    uint32_t last_time;                      /* when the last counted game ended (local time, see lp_records_date); 0 unknown */
    uint32_t last_key;                       /* lp_records_game_key of the last counted game */
    uint8_t last_kind;                       /* lp_record_kind_t */
    char last_winner[LP_NAME_SIZE];          /* "" when the winner had no saved name */
} lp_records_t;

/* The records with what Delete last game needs: the records before the last counted game. */
typedef struct {
    lp_records_t records;
    lp_records_t before_last;
    bool can_undo; /* whether before_last can be restored */
} lp_records_book_t;

/* One finished game or match, as lp_records_add counts it. */
typedef struct {
    lp_record_kind_t kind;
    uint8_t players;
    uint8_t winner;
    uint8_t first;                            /* who went first; LP_NO_PLAYER for a match */
    uint32_t game_ms;                         /* 0 for a match */
    uint32_t time;                            /* local time in seconds (see lp_records_date); 0 when unknown */
    uint32_t key;                             /* lp_records_game_key of its statistics */
    char names[LP_MAX_PLAYERS][LP_NAME_SIZE]; /* "" for "Player N" */
    uint8_t out[LP_MAX_PLAYERS];              /* lp_out_reason_t; LP_OUT_NONE for a match */
    uint32_t turn_ms[LP_MAX_PLAYERS];         /* 0 for a match */
    uint16_t turns[LP_MAX_PLAYERS];           /* 0 for a match */
} lp_record_game_t;

typedef struct {
    uint16_t year;
    uint8_t month;   /* 1..12 */
    uint8_t day;     /* 1..31 */
    uint8_t weekday; /* 0 Monday .. 6 Sunday */
} lp_date_t;

/* Stored as raw bytes (sizeof(lp_records_save_t)) and read back only by the same build. */
typedef struct {
    uint32_t magic;
    uint32_t version;
    lp_records_book_t book;
    /* FNV-1a of every byte before this field, padding included; it must stay the last member. */
    uint32_t checksum;
} lp_records_save_t;

/* No names and no games. Does nothing for NULL. */
void lp_records_clear(lp_records_t *records);

/* Fills `out` with the finished game in `stats` and `game`, played in `format`, ending at `time` (0 unknown).
 * A match (`match` on) becomes one LP_RECORD_MATCH won by the match winner, with no times or ways out.
 * Returns false (`out` untouched) for NULL arguments, a game of more than LP_MAX_PLAYERS, a kept name that
 * fails lp_settings_is_stored_name, or when the game does not count yet: not ended, ended with no winner, or
 * a match not decided. */
bool lp_records_game(lp_record_game_t *out, const lp_stats_t *stats, const lp_game_t *game, lp_format_t format,
                     const lp_match_t *match, uint32_t time);

/* Whether lp_records_add would count `game`: kind, player count, winner and out reasons in range, names that
 * pass lp_settings_is_stored_name, and at least one named player. False for NULL. */
bool lp_records_counts(const lp_record_game_t *game);

/* Counts `game` for every seat with a name (a name twice in one game counts once). A new name takes a free
 * entry or, with none free, the entry counted longest ago among those not in the game, preferring names not
 * saved in `settings` (which may be NULL). Returns false (nothing changed) for NULL records or a game that
 * lp_records_counts rejects. Counters saturate. */
bool lp_records_add(lp_records_t *records, const lp_record_game_t *game, const lp_settings_t *settings);

/* A hash of `stats` with the winner blanked: the same finished game keeps its key after a winner fix or a
 * reload. 0 for NULL. */
uint32_t lp_records_game_key(const lp_stats_t *stats);

/* The entry holding `name`, or LP_RECORDS_NONE for "", NULL arguments or an unknown name. */
uint8_t lp_records_find(const lp_records_t *records, const char *name);

/* Games and matches played and won, all kinds together; 0 for NULL. */
uint32_t lp_record_played(const lp_record_t *record);
uint32_t lp_record_won(const lp_record_t *record);

/* Time per own turn in single games, or 0 with no turns or for NULL. */
uint32_t lp_record_average_turn_ms(const lp_record_t *record);

/* The entry that won most of the games and matches `entry` lost (the first entry on a tie) and how many, or
 * LP_RECORDS_NONE (`count` 0) when it lost none to a named player or for invalid arguments. `count` may be
 * NULL. */
uint8_t lp_records_nemesis(const lp_records_t *records, uint8_t entry, uint16_t *count);

/* Writes to `order` the entries of `settings`' saved names that have a counted game, best first: most wins,
 * then the higher win rate (so fewer games), then the saved name's slot; a name saved in two slots once.
 * Returns how many (0 for NULL arguments). */
uint8_t lp_records_rank(const lp_records_t *records, const lp_settings_t *settings, uint8_t order[LP_NAME_SLOTS]);

/* The calendar date of `seconds` counted from 1970-01-01 00:00 in the same time zone (the host passes local
 * time, so no zone is applied here). Returns false (`date` untouched) for 0 (clock not set) or NULL. */
bool lp_records_date(uint32_t seconds, lp_date_t *date);

/* Whether `records` loaded from storage is possible: stored names, none twice, free entries all zero, wins no
 * more than games per kind, and the last game's kind and winner name in range. False for NULL. */
bool lp_records_is_valid(const lp_records_t *records);

/* No records and nothing to restore. Does nothing for NULL. */
void lp_records_book_clear(lp_records_book_t *book);

/* Counts `game` and keeps the records as they were before it, for lp_records_book_delete_last. Returns false
 * (nothing changed) for NULL `book` or a game lp_records_counts rejects. */
bool lp_records_book_count(lp_records_book_t *book, const lp_record_game_t *game, const lp_settings_t *settings);

/* Takes back the last counted game, once. Returns false (nothing changed) for NULL or with nothing to restore. */
bool lp_records_book_delete_last(lp_records_book_t *book);

/* After a winner fix on a finished game whose statistics have `key`: when it is the last game counted (and not
 * deleted since), its count is replaced by `game` (its new count, keeping the original end time) or removed
 * when `game` is NULL (it no longer counts, as a match the fix left undecided). A game not counted is counted
 * only when `newly_counts` (a match the fix just decided), so a deleted game never comes back. Returns whether
 * the records changed; false for NULL `book`. */
bool lp_records_book_fix_winner(lp_records_book_t *book, uint32_t key, const lp_record_game_t *game,
                                bool newly_counts, const lp_settings_t *settings);

/* Whether a book loaded from storage is possible: valid records, a can_undo byte of 0 or 1, and valid
 * before_last records when it can be restored. False for NULL. */
bool lp_records_book_is_valid(const lp_records_book_t *book);

/* Fills `save` (zeroed first) and sets its checksum. Returns false (nothing written) for NULL arguments. */
bool lp_records_pack(lp_records_save_t *save, const lp_records_book_t *book);

/* Restores what lp_records_pack stored. All or nothing: returns false (`book` untouched) for NULL arguments, a
 * wrong magic, version or checksum, or a book that fails lp_records_book_is_valid. Without undo, before_last
 * comes back cleared. */
bool lp_records_unpack(const lp_records_save_t *save, lp_records_book_t *book);

/* The checksum lp_records_pack stores for `save`'s current bytes, or 0 for NULL. */
uint32_t lp_records_checksum(const lp_records_save_t *save);

#endif
