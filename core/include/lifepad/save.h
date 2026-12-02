/* The state that survives a power loss, packed for storage. No UI or hardware code here. */
#ifndef LIFEPAD_SAVE_H
#define LIFEPAD_SAVE_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/format.h"
#include "lifepad/game.h"
#include "lifepad/history.h"
#include "lifepad/match.h"
#include "lifepad/settings.h"
#include "lifepad/stats.h"

/* "LPSV" */
#define LP_SAVE_MAGIC 0x5653504Cu
/* Bump by hand whenever lp_save_t, lp_settings_t, lp_game_t, lp_stats_t, lp_history_t or lp_match_t change layout
 * (save.c fails to build until the expected size is updated): older blobs are then rejected, settings
 * included, unless save.c migrates them (versions 12 and 13 load with the settings they lacked off). */
#define LP_SAVE_VERSION 14u

/* Stored as raw bytes (sizeof(lp_save_t)) and read back by a build with the same layout, or one that migrates
 * it (lp_save_unpack). */
typedef struct {
    uint32_t magic;
    uint32_t version;
    lp_settings_t settings;
    lp_game_t game;
    lp_stats_t stats;
    lp_history_t history;
    lp_match_t match;
    lp_format_t format;
    bool in_game;
    /* FNV-1a of every byte before this field, padding included; it must stay the last member. */
    uint32_t checksum;
} lp_save_t;

/* Fills `save` (zeroed first, then the structs copied byte for byte) and sets its checksum.
 * Returns false (nothing written) if any pointer is NULL. */
bool lp_save_pack(lp_save_t *save, const lp_settings_t *settings, const lp_game_t *game, const lp_stats_t *stats,
                  const lp_history_t *history, const lp_match_t *match, lp_format_t format, bool in_game);

/* Restores what lp_save_pack stored, or a version 12 blob with `sound` off. All or nothing: returns false
 * (outputs untouched) for a NULL pointer, a wrong magic, version or checksum, an in-game flag other than 0 or 1, settings that fail
 * lp_settings_is_valid, or, with a game in progress, a game that fails lp_game_is_valid or does not
 * fit its format (player count and starting life), statistics that fail lp_stats_is_valid, a history
 * that fails lp_history_is_valid, or a match that fails lp_match_is_valid or is on outside a 2-player
 * Standard game. Without a game in progress `game`, `stats` and `history` are zeroed (an empty history),
 * `match` is no match and `format` is LP_FORMAT_COMMANDER, the Play page's default. */
bool lp_save_unpack(const lp_save_t *save, lp_settings_t *settings, lp_game_t *game, lp_stats_t *stats,
                    lp_history_t *history, lp_match_t *match, lp_format_t *format, bool *in_game);

/* The checksum lp_save_pack stores for `save`'s current bytes, or 0 for NULL. */
uint32_t lp_save_checksum(const lp_save_t *save);

#endif
