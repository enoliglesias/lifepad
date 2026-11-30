#include "lifepad/export.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "lifepad/backup.h"

/* Each export runs twice: once to measure (`out` NULL), then, if it fits, to write, so a text that does not fit
 * leaves the caller's buffer untouched. */
typedef struct {
    char *out;
    size_t len;
} json_t;

static void put(json_t *j, const char *format, ...)
{
    char buf[128];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(buf, sizeof buf, format, args);
    va_end(args);
    if (n <= 0) {
        return;
    }
    /* Every format here prints a few keys and numbers, far below the buffer. */
    const size_t len = (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1;
    if (j->out != NULL) {
        memcpy(j->out + j->len, buf, len);
    }
    j->len += len;
}

static void put_char(json_t *j, char c)
{
    if (j->out != NULL) {
        j->out[j->len] = c;
    }
    j->len++;
}

/* A JSON string: quotes, backslashes and control characters escaped; UTF-8 passes as it is. */
static void put_string(json_t *j, const char *s, size_t max)
{
    put_char(j, '"');
    for (size_t i = 0; i < max && s[i] != '\0'; i++) {
        const unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            put_char(j, '\\');
            put_char(j, (char)c);
        } else if (c < 0x20) {
            put(j, "\\u%04x", c);
        } else {
            put_char(j, (char)c);
        }
    }
    put_char(j, '"');
}

static void put_kinds(json_t *j, const char *key, const uint16_t counts[LP_RECORD_KIND_COUNT])
{
    put(j, "\"%s\":{\"commander\":%u,\"standard\":%u,\"match\":%u}", key, (unsigned)counts[LP_RECORD_COMMANDER],
        (unsigned)counts[LP_RECORD_STANDARD], (unsigned)counts[LP_RECORD_MATCH]);
}

static const char *const k_kinds[LP_RECORD_KIND_COUNT] = {
    [LP_RECORD_COMMANDER] = "commander",
    [LP_RECORD_STANDARD] = "standard",
    [LP_RECORD_MATCH] = "match",
};
static const char *const k_out[LP_OUT_COUNT] = {
    [LP_OUT_NONE] = NULL,
    [LP_OUT_LIFE] = "life",
    [LP_OUT_POISON] = "poison",
    [LP_OUT_COMMANDER] = "commander",
    [LP_OUT_CONCEDED] = "conceded",
    [LP_OUT_LOST] = "lost",
};
static const char *const k_formats[LP_FORMAT_COUNT] = {
    [LP_FORMAT_STANDARD] = "standard",
    [LP_FORMAT_COMMANDER] = "commander",
};
_Static_assert(LP_RECORD_KIND_COUNT == 3 && LP_OUT_COUNT == 6 && LP_FORMAT_COUNT == 2, "name every value above");

static void put_record(json_t *j, const lp_records_t *records, const lp_record_t *r)
{
    put(j, "{\"name\":");
    put_string(j, r->name, sizeof r->name);
    put_char(j, ',');
    put_kinds(j, "played", r->played);
    put_char(j, ',');
    put_kinds(j, "won", r->won);
    put(j, ",\"out\":{");
    for (int o = LP_OUT_LIFE; o < LP_OUT_COUNT; o++) {
        put(j, "%s\"%s\":%u", o == LP_OUT_LIFE ? "" : ",", k_out[o], (unsigned)r->out[o]);
    }
    put(j, "},\"beaten_by\":[");
    bool first = true;
    for (int b = 0; b < LP_RECORDS_NAMES; b++) {
        const lp_record_t *by = &records->entries[b];
        if (r->beaten_by[b] == 0 || by->name[0] == '\0') {
            continue;
        }
        put(j, "%s{\"name\":", first ? "" : ",");
        put_string(j, by->name, sizeof by->name);
        put(j, ",\"games\":%u}", (unsigned)r->beaten_by[b]);
        first = false;
    }
    put(j, "],\"streak\":%d,\"turn_ms\":%lu", (int)r->streak, (unsigned long)r->turn_ms);
    put(j, ",\"turns\":%lu", (unsigned long)r->turns);
    put(j, ",\"longest_game_ms\":%lu}", (unsigned long)r->longest_game_ms);
}

static void write_records(json_t *j, const lp_records_t *records)
{
    put(j, "{\"games\":%lu,", (unsigned long)records->games);
    put_kinds(j, "kinds", records->kind_games);
    put(j, ",\"first_won\":%u", (unsigned)records->first_won);
    put(j, ",\"game_ms\":%lu", (unsigned long)records->game_ms);
    put(j, ",\"longest_game_ms\":%lu", (unsigned long)records->longest_game_ms);
    if (records->games == 0 || records->last_kind >= LP_RECORD_KIND_COUNT) {
        put(j, ",\"last\":null");
    } else {
        put(j, ",\"last\":{\"time\":%lu,\"kind\":\"%s\",\"winner\":", (unsigned long)records->last_time,
            k_kinds[records->last_kind]);
        put_string(j, records->last_winner, sizeof records->last_winner);
        put_char(j, '}');
    }
    put(j, ",\"names\":[");
    bool first = true;
    for (int i = 0; i < LP_RECORDS_NAMES; i++) {
        if (records->entries[i].name[0] == '\0') {
            continue;
        }
        if (!first) {
            put_char(j, ',');
        }
        put_record(j, records, &records->entries[i]);
        first = false;
    }
    put(j, "]}");
}

size_t lp_export_records(char *out, size_t size, const lp_records_t *records)
{
    if (out == NULL || records == NULL) {
        return 0;
    }
    json_t measure = {NULL, 0};
    write_records(&measure, records);
    if (measure.len + 1 > size) {
        return 0;
    }
    json_t j = {out, 0};
    write_records(&j, records);
    out[j.len] = '\0';
    return j.len;
}

static void put_seat_or_null(json_t *j, const char *key, uint8_t seat, uint8_t players)
{
    if (seat < players) {
        put(j, ",\"%s\":%u", key, (unsigned)seat);
    } else {
        put(j, ",\"%s\":null", key);
    }
}

static void write_game(json_t *j, const lp_game_t *game, lp_format_t format, const lp_stats_t *stats,
                       const lp_settings_t *settings)
{
    const uint8_t players = lp_game_players(game);
    put(j, "{\"format\":\"%s\",\"players\":%u", k_formats[format], (unsigned)players);
    put(j, ",\"turn\":%u,\"active\":%u", (unsigned)lp_game_turn(game), (unsigned)lp_game_active(game));
    put(j, ",\"first\":%u", (unsigned)game->first);
    put_seat_or_null(j, "monarch", lp_game_monarch(game), players);
    put(j, ",\"extra_turns\":%u", (unsigned)lp_game_extra_turns(game));
    put(j, ",\"game_ms\":%lu,\"ended\":%s", (unsigned long)stats->game_ms, stats->ended ? "true" : "false");
    put_seat_or_null(j, "winner", stats->ended ? stats->winner : LP_NO_PLAYER, players);
    put(j, ",\"seats\":[");
    for (uint8_t p = 0; p < players; p++) {
        const char *name = stats->ended ? stats->names[p] : lp_settings_seat_name(settings, p);
        const char *color = lp_backup_color_key(settings->seat_color[p]);
        put(j, "%s{\"name\":", p == 0 ? "" : ",");
        put_string(j, name != NULL ? name : "", LP_NAME_SIZE);
        put(j, ",\"color\":\"%s\"", color != NULL ? color : "");
        put(j, ",\"life\":%d,\"poison\":%u", lp_game_life(game, p), (unsigned)lp_game_poison(game, p));
        put(j, ",\"tax\":%u", 2u * lp_game_commander_casts(game, p));
        const lp_out_reason_t out = lp_game_is_out(game, p) ? lp_game_out_reason(game, p, NULL) : LP_OUT_NONE;
        if (out == LP_OUT_NONE) {
            put(j, ",\"out\":null");
        } else {
            put(j, ",\"out\":\"%s\"", k_out[out]);
        }
        put(j, ",\"commander\":[");
        for (uint8_t s = 0; s < players; s++) {
            put(j, "%s%u", s == 0 ? "" : ",", (unsigned)lp_game_commander_damage(game, p, s));
        }
        put(j, "]}");
    }
    put(j, "]}");
}

size_t lp_export_game(char *out, size_t size, const lp_game_t *game, lp_format_t format, const lp_stats_t *stats,
                      const lp_settings_t *settings)
{
    if (out == NULL || game == NULL || stats == NULL || settings == NULL || (unsigned)format >= LP_FORMAT_COUNT ||
        lp_game_players(game) > LP_MAX_PLAYERS) {
        return 0;
    }
    json_t measure = {NULL, 0};
    write_game(&measure, game, format, stats, settings);
    if (measure.len + 1 > size) {
        return 0;
    }
    json_t j = {out, 0};
    write_game(&j, game, format, stats, settings);
    out[j.len] = '\0';
    return j.len;
}
