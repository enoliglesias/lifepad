/* The playgroup records and the current game as JSON, for the companion page (see knowledge/domain/export.md).
 * Plain text with no network code; the host sends it. */
#ifndef LIFEPAD_EXPORT_H
#define LIFEPAD_EXPORT_H

#include <stddef.h>

#include "lifepad/format.h"
#include "lifepad/game.h"
#include "lifepad/records.h"
#include "lifepad/settings.h"
#include "lifepad/stats.h"

/* Bytes that always hold the JSON of any records, or of any game, with its NUL. */
#define LP_EXPORT_RECORDS_MAX 16384
#define LP_EXPORT_GAME_MAX 1536

/* Writes `records` as one JSON object, NUL-terminated, and returns its length without the NUL. Only the entries in
 * use are listed, in the records' order. Returns 0 (`out` untouched) for NULL arguments or a text that does not fit in
 * `size`. */
size_t lp_export_records(char *out, size_t size, const lp_records_t *records);

/* Writes the game as one JSON object, NUL-terminated, and returns its length without the NUL. Each seat's name is the
 * one `stats` kept when the game ended, otherwise the seat's saved name in `settings`; "" for "Player N". Returns 0
 * (`out` untouched) for NULL arguments, an invalid `format`, more players than seats or a text that does not fit in
 * `size`. */
size_t lp_export_game(char *out, size_t size, const lp_game_t *game, lp_format_t format, const lp_stats_t *stats,
                      const lp_settings_t *settings);

#endif
