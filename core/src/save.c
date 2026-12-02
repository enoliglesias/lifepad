#include "lifepad/save.h"

#include <stddef.h>
#include <string.h>

#define FNV_OFFSET 2166136261u
#define FNV_PRIME 16777619u

/* The blob is raw struct bytes: any layout change must bump LP_SAVE_VERSION, and these asserts make
 * such a change fail to build until the expected size is updated along with the version. */
_Static_assert(sizeof(lp_save_t) == 1480, "lp_save_t layout changed: bump LP_SAVE_VERSION and update this size");
_Static_assert(offsetof(lp_save_t, checksum) + sizeof(uint32_t) == sizeof(lp_save_t),
               "the checksum must be the last bytes of lp_save_t");

/* Version 12 had no `sound` and versions 12 and 13 no `battery_fitted`: they sit in what was padding after
 * `seat_name`, so those blobs have the same size and layout and only those bytes need a value. */
#define SAVE_VERSION_NO_SOUND 12u
#define SAVE_VERSION_NO_BATTERY 13u
_Static_assert(offsetof(lp_settings_t, sound) ==
                   offsetof(lp_settings_t, seat_name) + sizeof(((lp_settings_t *)0)->seat_name),
               "`sound` must stay where version 12 had padding");
_Static_assert(offsetof(lp_settings_t, battery_fitted) == offsetof(lp_settings_t, sound) + 1,
               "`battery_fitted` must stay where version 13 had padding");
_Static_assert(sizeof(lp_settings_t) == 188, "lp_settings_t changed size: version 12 and 13 blobs no longer fit");

/* A match is played only in a Standard game, which always has LP_MATCH_PLAYERS players. */
static bool match_fits(const lp_match_t *match, const lp_game_t *game, lp_format_t format)
{
    return lp_match_is_valid(match) &&
           (!lp_match_on(match) || (format == LP_FORMAT_STANDARD && lp_game_players(game) == LP_MATCH_PLAYERS));
}

/* A saved game must be one its format can start: player count in range and its starting life. */
static bool fits_format(const lp_game_t *game, lp_format_t format)
{
    const uint8_t players = lp_game_players(game);
    return lp_format_starting_life(format) != 0 && game->starting_life == lp_format_starting_life(format) &&
           players >= lp_format_min_players(format) && players <= lp_format_max_players(format);
}

uint32_t lp_save_checksum(const lp_save_t *save)
{
    if (save == NULL) {
        return 0;
    }
    const unsigned char *bytes = (const unsigned char *)save;
    uint32_t hash = FNV_OFFSET;
    for (size_t i = 0; i < offsetof(lp_save_t, checksum); i++) {
        hash = (hash ^ bytes[i]) * FNV_PRIME;
    }
    return hash;
}

bool lp_save_pack(lp_save_t *save, const lp_settings_t *settings, const lp_game_t *game, const lp_stats_t *stats,
                  const lp_history_t *history, const lp_match_t *match, lp_format_t format, bool in_game)
{
    if (save == NULL || settings == NULL || game == NULL || stats == NULL || history == NULL || match == NULL) {
        return false;
    }
    /* memcpy rather than struct assignment: it copies the sources' padding too, which is then
     * covered by the checksum like every other byte. Padding the sources never wrote may differ
     * between equal states, which costs at most an extra save. */
    memset(save, 0, sizeof *save);
    save->magic = LP_SAVE_MAGIC;
    save->version = LP_SAVE_VERSION;
    memcpy(&save->settings, settings, sizeof *settings);
    memcpy(&save->game, game, sizeof *game);
    memcpy(&save->stats, stats, sizeof *stats);
    memcpy(&save->history, history, sizeof *history);
    memcpy(&save->match, match, sizeof *match);
    save->format = format;
    save->in_game = in_game;
    save->checksum = lp_save_checksum(save);
    return true;
}

bool lp_save_unpack(const lp_save_t *save, lp_settings_t *settings, lp_game_t *game, lp_stats_t *stats,
                    lp_history_t *history, lp_match_t *match, lp_format_t *format, bool *in_game)
{
    if (save == NULL || settings == NULL || game == NULL || stats == NULL || history == NULL || match == NULL ||
        format == NULL || in_game == NULL) {
        return false;
    }
    /* Read the flag as a byte: a corrupted bool would be undefined behavior to use directly. */
    unsigned char in_game_byte;
    memcpy(&in_game_byte, &save->in_game, 1);
    const bool no_sound = save->version == SAVE_VERSION_NO_SOUND;
    const bool no_battery = no_sound || save->version == SAVE_VERSION_NO_BATTERY;
    if (save->magic != LP_SAVE_MAGIC || (save->version != LP_SAVE_VERSION && !no_battery) ||
        save->checksum != lp_save_checksum(save) || in_game_byte > 1) {
        return false;
    }
    /* The older versions' padding bytes are set, never read: they may hold anything. */
    lp_settings_t loaded;
    memcpy(&loaded, &save->settings, sizeof loaded);
    if (no_sound) {
        loaded.sound = LP_SOUND_OFF;
    }
    if (no_battery) {
        loaded.battery_fitted = false;
    }
    if (!lp_settings_is_valid(&loaded)) {
        return false;
    }
    const bool playing = in_game_byte == 1;
    if (playing && (!lp_game_is_valid(&save->game) || !fits_format(&save->game, save->format) ||
                    !lp_stats_is_valid(&save->stats, &save->game) ||
                    !lp_history_is_valid(&save->history, &save->game) ||
                    !match_fits(&save->match, &save->game, save->format))) {
        return false;
    }
    memcpy(settings, &loaded, sizeof *settings);
    if (playing) {
        memcpy(game, &save->game, sizeof *game);
        memcpy(stats, &save->stats, sizeof *stats);
        memcpy(history, &save->history, sizeof *history);
        memcpy(match, &save->match, sizeof *match);
    } else {
        memset(game, 0, sizeof *game);
        memset(stats, 0, sizeof *stats);
        lp_history_clear(history);
        lp_match_start(match, false);
    }
    *format = playing ? save->format : LP_FORMAT_COMMANDER;
    *in_game = playing;
    return true;
}
