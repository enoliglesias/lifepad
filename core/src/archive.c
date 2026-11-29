#include "lifepad/archive.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "lifepad/records.h"

#define SEAT_COLUMNS(n)                                                                                    \
    "p" #n "_name;p" #n "_life;p" #n "_out;p" #n "_out_turn;p" #n "_turns;p" #n "_turn_time;p" #n "_wins"

static const char k_header[] = "\xEF\xBB\xBF"
                               "id;date;format;players;match_game;first;winner;winner_name;length;turn;"
                               SEAT_COLUMNS(1) ";" SEAT_COLUMNS(2) ";" SEAT_COLUMNS(3) ";" SEAT_COLUMNS(4) "\r\n";

/* Values in English whatever the screen's language, so every line of an archive reads the same. */
static const char *const k_formats[LP_FORMAT_COUNT] = {
    [LP_FORMAT_STANDARD] = "standard",
    [LP_FORMAT_COMMANDER] = "commander",
};
static const char *const k_out[LP_OUT_COUNT] = {
    [LP_OUT_NONE] = "",
    [LP_OUT_LIFE] = "life",
    [LP_OUT_POISON] = "poison",
    [LP_OUT_COMMANDER] = "commander",
    [LP_OUT_CONCEDED] = "conceded",
    [LP_OUT_LOST] = "lost",
};
_Static_assert(LP_OUT_COUNT == 6, "name every way out in k_out");
_Static_assert(LP_FORMAT_COUNT == 2, "name every format in k_formats");
/* The columns SEAT_COLUMNS names for each seat. */
#define SEAT_FIELDS 7

#define SECONDS_PER_DAY 86400u

/* A line being built in `text`; `failed` once a field did not fit. */
typedef struct {
    char text[LP_ARCHIVE_LINE_MAX];
    size_t used;
    bool failed;
} line_t;

/* Appends one field, after a ';' unless it is the first. */
static void field(line_t *line, const char *format, ...)
{
    if (line->failed) {
        return;
    }
    if (line->used > 0) {
        if (line->used + 1 >= sizeof line->text) {
            line->failed = true;
            return;
        }
        line->text[line->used++] = ';';
        line->text[line->used] = '\0';
    }
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(line->text + line->used, sizeof line->text - line->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof line->text - line->used) {
        line->failed = true;
        return;
    }
    line->used += (size_t)n;
}

static void empty(line_t *line)
{
    field(line, "%s", "");
}

/* H:MM:SS, with hours past 24, as spreadsheets read durations. */
static void duration(line_t *line, uint32_t ms)
{
    const uint32_t s = ms / 1000u;
    field(line, "%lu:%02lu:%02lu", (unsigned long)(s / 3600u), (unsigned long)(s / 60u % 60u),
          (unsigned long)(s % 60u));
}

static void seat(line_t *line, const lp_stats_t *stats, const lp_game_t *game, const lp_match_t *match, uint8_t p)
{
    if (p >= lp_game_players(game)) {
        for (int i = 0; i < SEAT_FIELDS; i++) {
            empty(line);
        }
        return;
    }
    const uint8_t reason = stats->out_reason[p] < LP_OUT_COUNT ? stats->out_reason[p] : LP_OUT_NONE;
    field(line, "%s", lp_stats_name(stats, p));
    field(line, "%d", lp_game_life(game, p));
    field(line, "%s", k_out[reason]);
    if (reason == LP_OUT_NONE) {
        empty(line);
    } else {
        field(line, "%u", (unsigned)stats->out_round[p]);
    }
    field(line, "%u", (unsigned)lp_stats_turns(stats, game, p));
    duration(line, lp_stats_turn_ms(stats, game, p));
    if (lp_match_on(match)) {
        field(line, "%u", (unsigned)lp_match_wins(match, p));
    } else {
        empty(line);
    }
}

const char *lp_archive_header(void)
{
    return k_header;
}

bool lp_archive_line(char *out, size_t size, const lp_stats_t *stats, const lp_game_t *game, lp_format_t format,
                     const lp_match_t *match, uint32_t time)
{
    if (out == NULL || stats == NULL || game == NULL || (unsigned)format >= (unsigned)LP_FORMAT_COUNT ||
        !stats->ended || lp_game_players(game) > LP_MAX_PLAYERS || stats->winner >= lp_game_players(game)) {
        return false;
    }
    line_t line = {.used = 0};

    field(&line, "%08lx", (unsigned long)lp_records_game_key(stats));
    lp_date_t date;
    if (lp_records_date(time, &date)) {
        const uint32_t minutes = time % SECONDS_PER_DAY / 60u;
        field(&line, "%04u-%02u-%02u %02lu:%02lu", (unsigned)date.year, (unsigned)date.month, (unsigned)date.day,
              (unsigned long)(minutes / 60u), (unsigned long)(minutes % 60u));
    } else {
        empty(&line);
    }
    field(&line, "%s", k_formats[format]);
    field(&line, "%u", (unsigned)lp_game_players(game));
    if (lp_match_on(match)) {
        field(&line, "%u", (unsigned)lp_match_played(match));
    } else {
        empty(&line);
    }
    field(&line, "%u", (unsigned)game->first + 1u);
    field(&line, "%u", (unsigned)stats->winner + 1u);
    field(&line, "%s", lp_stats_name(stats, stats->winner));
    duration(&line, stats->game_ms);
    field(&line, "%u", (unsigned)lp_game_turn(game));
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        seat(&line, stats, game, match, p);
    }
    if (line.failed || line.used + 3 > size || line.used + 3 > sizeof line.text) {
        return false;
    }
    memcpy(out, line.text, line.used);
    memcpy(out + line.used, "\r\n", 3);
    return true;
}
