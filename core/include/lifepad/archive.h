/* The game archive: every finished game as one CSV line for the host to append to a file (the microSD card on the
 * board). Plain text with no clock or file code; see knowledge/domain/archive.md for the columns. */
#ifndef LIFEPAD_ARCHIVE_H
#define LIFEPAD_ARCHIVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lifepad/format.h"
#include "lifepad/game.h"
#include "lifepad/match.h"
#include "lifepad/stats.h"

/* Bytes that always hold a line, its "\r\n" and the NUL. */
#define LP_ARCHIVE_LINE_MAX 512

/* The first line of a new archive: the UTF-8 byte order mark (so spreadsheets show Ñ), the column names separated
 * by ';', and "\r\n". Never NULL. */
const char *lp_archive_header(void);

/* Writes the line for the finished game in `stats` and `game`, played in `format`, ending at `time` (local
 * seconds as lp_records_date takes them; 0 leaves the date empty), with its "\r\n", NUL-terminated, and returns
 * true. `match` may be NULL or off (no match); on, the line carries the game's number in the match and each
 * player's wins. Returns false (`out` untouched) for NULL arguments, a game that has not ended or has no winner,
 * more than LP_MAX_PLAYERS players, an invalid format, or a line longer than `size` allows. */
bool lp_archive_line(char *out, size_t size, const lp_stats_t *stats, const lp_game_t *game, lp_format_t format,
                     const lp_match_t *match, uint32_t time);

#endif
