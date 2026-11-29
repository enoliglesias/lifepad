#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/archive.h"
#include "lifepad/records.h"
#include "lifepad/settings.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

#define FIELDS_GAME 10
#define FIELDS_SEAT 7
#define FIELDS (FIELDS_GAME + 4 * FIELDS_SEAT)

/* 2026-11-29 21:30, as local seconds. */
#define SUNDAY_EVENING 1795987800u

/* `fields` joined with ';' and ended with "\r\n". */
static void join(char *out, size_t size, const char *const *fields, size_t count)
{
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < count; i++) {
        const int n = snprintf(out + used, size - used, "%s%s", fields[i], i + 1 < count ? ";" : "\r\n");
        CHECK(n >= 0 && (size_t)n < size - used);
        used += (size_t)n;
    }
}

static size_t count_char(const char *text, char c)
{
    size_t n = 0;
    for (; *text != '\0'; text++) {
        n += *text == c;
    }
    return n;
}

static void end_turn(lp_stats_t *stats, lp_game_t *game)
{
    CHECK(lp_stats_end_turn(stats, game));
    CHECK(lp_game_end_turn(game));
}

/* Commander, 3 players: ANA (seat 1) concedes, seat 2 (no name) dies, ÑU (seat 3) wins in 1:03:11. */
static void commander_game(lp_game_t *game, lp_stats_t *stats)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    CHECK(lp_settings_set_name(&settings, 0, "ANA"));
    CHECK(lp_settings_set_name(&settings, 1, "\xC3\x91U"));
    CHECK(lp_settings_set_seat_name(&settings, 0, 0));
    CHECK(lp_settings_set_seat_name(&settings, 2, 1));
    CHECK(lp_format_new_game(game, LP_FORMAT_COMMANDER, 3));
    lp_stats_reset(stats, game);

    lp_stats_tick(stats, game, 65000);
    end_turn(stats, game);
    lp_stats_tick(stats, game, 125000);
    CHECK(lp_game_adjust(game, 1, -40));
    lp_stats_life_changed(stats, game, 1, -40);
    lp_stats_update_out(stats, game);
    end_turn(stats, game);
    lp_stats_tick(stats, game, 3601000);
    CHECK(lp_game_set_left(game, 0, LP_LEAVE_CONCEDED));
    lp_stats_update_out(stats, game);
    CHECK(lp_stats_end(stats, game, &settings, 2));
}

static void the_header_names_every_column(void)
{
    const char *header = lp_archive_header();
    CHECK(header != NULL);
    CHECK(strncmp(header, "\xEF\xBB\xBF" "id;date;format;players;match_game;first;winner;winner_name;length;turn;"
                          "p1_name;p1_life;p1_out;p1_out_turn;p1_turns;p1_turn_time;p1_wins;p2_name;",
                  strlen("\xEF\xBB\xBF" "id;date;format;players;match_game;first;winner;winner_name;length;turn;"
                         "p1_name;p1_life;p1_out;p1_out_turn;p1_turns;p1_turn_time;p1_wins;p2_name;")) == 0);
    CHECK(count_char(header, ';') == FIELDS - 1);
    const size_t len = strlen(header);
    CHECK(len > 2 && strcmp(header + len - 2 - strlen("p4_wins"), "p4_wins\r\n") == 0);
    CHECK(len < LP_ARCHIVE_LINE_MAX);
}

static void a_commander_game_becomes_one_line(void)
{
    lp_game_t game;
    lp_stats_t stats;
    commander_game(&game, &stats);

    char id[9];
    snprintf(id, sizeof id, "%08x", (unsigned)lp_records_game_key(&stats));
    const char *const fields[FIELDS] = {
        id, "2026-11-29 21:30", "commander", "3", "", "1", "3", "\xC3\x91U", "1:03:11", "1",
        "ANA", "40", "conceded", "1", "1", "0:01:05", "",
        "", "0", "life", "1", "1", "0:02:05", "",
        "\xC3\x91U", "40", "", "", "1", "1:00:01", "",
        "", "", "", "", "", "", "",
    };
    char expected[LP_ARCHIVE_LINE_MAX];
    join(expected, sizeof expected, fields, FIELDS);

    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, SUNDAY_EVENING));
    CHECK(strcmp(line, expected) == 0);

    /* A match that is off changes nothing. */
    lp_match_t off;
    lp_match_start(&off, false);
    char again[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(again, sizeof again, &stats, &game, LP_FORMAT_COMMANDER, &off, SUNDAY_EVENING));
    CHECK(strcmp(again, expected) == 0);
}

static void no_clock_leaves_the_date_empty(void)
{
    lp_game_t game;
    lp_stats_t stats;
    commander_game(&game, &stats);
    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    const char *date = strchr(line, ';');
    CHECK(date != NULL && strncmp(date, ";;commander;", 12) == 0);
}

static void a_winner_fix_keeps_the_id(void)
{
    lp_game_t game;
    lp_stats_t stats;
    commander_game(&game, &stats);
    char before[LP_ARCHIVE_LINE_MAX];
    char after[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(before, sizeof before, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(lp_stats_set_winner(&stats, &game, 1));
    CHECK(lp_archive_line(after, sizeof after, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(strncmp(before, after, 9) == 0);
    CHECK(strstr(after, ";2;;1:03:11;") != NULL);
}

static void a_match_game_carries_its_number_and_the_wins(void)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_game_t game;
    lp_stats_t stats;
    lp_match_t match;
    CHECK(lp_format_new_game(&game, LP_FORMAT_STANDARD, 2));
    lp_stats_reset(&stats, &game);
    lp_match_start(&match, true);
    lp_stats_tick(&stats, &game, 600000);
    CHECK(lp_game_adjust(&game, 0, -20));
    lp_stats_life_changed(&stats, &game, 0, -20);
    lp_stats_update_out(&stats, &game);
    CHECK(lp_stats_end(&stats, &game, &settings, 1));
    CHECK(lp_match_record_win(&match, 1));

    char id[9];
    snprintf(id, sizeof id, "%08x", (unsigned)lp_records_game_key(&stats));
    const char *const fields[FIELDS] = {
        id, "", "standard", "2", "1", "1", "2", "", "0:10:00", "1",
        "", "0", "life", "1", "1", "0:10:00", "0",
        "", "20", "", "", "0", "0:00:00", "1",
        "", "", "", "", "", "", "",
        "", "", "", "", "", "", "",
    };
    char expected[LP_ARCHIVE_LINE_MAX];
    join(expected, sizeof expected, fields, FIELDS);

    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_STANDARD, &match, 0));
    CHECK(strcmp(line, expected) == 0);
}

static void the_longest_line_fits(void)
{
    lp_game_t game;
    lp_stats_t stats;
    commander_game(&game, &stats);
    CHECK(lp_game_adjust(&game, 2, 1000));
    CHECK(lp_game_adjust(&game, 1, -1000));
    stats.game_ms = UINT32_MAX;
    for (uint8_t p = 0; p < 3; p++) {
        snprintf(stats.names[p], sizeof stats.names[p], "%s", "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91");
        stats.turn_ms[p] = UINT32_MAX;
        stats.turns[p] = UINT16_MAX;
        stats.out_round[p] = LP_TURN_MAX;
    }
    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, UINT32_MAX));
    CHECK(strstr(line, ";1193:02:47;") != NULL);
    CHECK(strstr(line, ";-999;") != NULL && strstr(line, ";999;") != NULL);
}

/* Four named players, every number at its widest: the longest line a game can give. */
static void the_widest_four_player_line_fits(void)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        /* Eight characters each, Ñ taking two bytes; different, since each seat needs its own slot. */
        static const char *const k_names[LP_MAX_PLAYERS] = {
            "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91",
            "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91" "A",
            "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91" "AA",
            "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91" "AAA",
        };
        CHECK(lp_settings_set_name(&settings, p, k_names[p]));
        CHECK(lp_settings_set_seat_name(&settings, p, p));
    }
    lp_game_t game;
    lp_stats_t stats;
    CHECK(lp_format_new_game(&game, LP_FORMAT_COMMANDER, 4));
    lp_stats_reset(&stats, &game);
    CHECK(lp_game_set_left(&game, 1, LP_LEAVE_CONCEDED));
    CHECK(lp_game_set_left(&game, 2, LP_LEAVE_CONCEDED));
    CHECK(lp_game_set_left(&game, 3, LP_LEAVE_CONCEDED));
    lp_stats_update_out(&stats, &game);
    CHECK(lp_stats_end(&stats, &game, &settings, 0));
    CHECK(lp_game_set_turn(&game, LP_TURN_MAX));
    for (uint8_t p = 0; p < LP_MAX_PLAYERS; p++) {
        CHECK(lp_game_adjust(&game, p, LP_LIFE_MIN - 1000));
        stats.turn_ms[p] = UINT32_MAX;
        stats.turns[p] = UINT16_MAX;
        stats.out_round[p] = LP_TURN_MAX;
    }
    stats.game_ms = UINT32_MAX;
    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, UINT32_MAX));
    CHECK(strlen(line) < LP_ARCHIVE_LINE_MAX - 1);

    /* Room for the line and its NUL is enough; one byte less is refused. */
    const size_t len = strlen(line);
    char exact[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(exact, len + 1, &stats, &game, LP_FORMAT_COMMANDER, NULL, UINT32_MAX));
    CHECK(strcmp(exact, line) == 0);
    CHECK(!lp_archive_line(exact, len, &stats, &game, LP_FORMAT_COMMANDER, NULL, UINT32_MAX));
}

static void an_unknown_way_out_is_left_empty(void)
{
    lp_game_t game;
    lp_stats_t stats;
    commander_game(&game, &stats);
    stats.out_reason[0] = LP_OUT_COUNT;
    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(strstr(line, ";ANA;40;;;1;0:01:05;;") != NULL);
}

static void bad_input_leaves_the_output_untouched(void)
{
    lp_game_t game;
    lp_stats_t stats;
    commander_game(&game, &stats);
    char line[LP_ARCHIVE_LINE_MAX];
    memset(line, 'x', sizeof line);
    CHECK(!lp_archive_line(NULL, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(!lp_archive_line(line, sizeof line, NULL, &game, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(!lp_archive_line(line, sizeof line, &stats, NULL, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(!lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COUNT, NULL, 0));
    CHECK(!lp_archive_line(line, 40, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    CHECK(!lp_archive_line(line, 0, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    game.players = LP_MAX_PLAYERS + 1;
    CHECK(!lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_COMMANDER, NULL, 0));
    for (size_t i = 0; i < sizeof line; i++) {
        CHECK(line[i] == 'x');
    }
}

static void only_a_finished_game_with_a_winner_is_archived(void)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_game_t game;
    lp_stats_t stats;
    CHECK(lp_format_new_game(&game, LP_FORMAT_STANDARD, 2));
    lp_stats_reset(&stats, &game);
    char line[LP_ARCHIVE_LINE_MAX];
    CHECK(!lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_STANDARD, NULL, 0));
    CHECK(lp_stats_end(&stats, &game, &settings, LP_NO_PLAYER));
    CHECK(!lp_archive_line(line, sizeof line, &stats, &game, LP_FORMAT_STANDARD, NULL, 0));
}

int main(void)
{
    the_header_names_every_column();
    a_commander_game_becomes_one_line();
    no_clock_leaves_the_date_empty();
    a_winner_fix_keeps_the_id();
    a_match_game_carries_its_number_and_the_wins();
    the_longest_line_fits();
    the_widest_four_player_line_fits();
    an_unknown_way_out_is_left_empty();
    bad_input_leaves_the_output_untouched();
    only_a_finished_game_with_a_winner_is_archived();
    puts("archive: all tests passed");
    return 0;
}
