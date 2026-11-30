#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/export.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

#define HAS(text, part) (strstr((text), (part)) != NULL)

static char s_out[LP_EXPORT_RECORDS_MAX];

static void empty_records(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    const size_t len = lp_export_records(s_out, sizeof s_out, &records);
    CHECK(len == strlen(s_out));
    CHECK(strcmp(s_out, "{\"games\":0,\"kinds\":{\"commander\":0,\"standard\":0,\"match\":0},\"first_won\":0,"
                        "\"game_ms\":0,\"longest_game_ms\":0,\"last\":null,\"names\":[]}") == 0);
}

static void records_with_names(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    records.games = 3;
    records.kind_games[LP_RECORD_COMMANDER] = 2;
    records.kind_games[LP_RECORD_MATCH] = 1;
    records.first_won = 1;
    records.game_ms = 5000;
    records.longest_game_ms = 3000;
    records.last_time = 1764460800u;
    records.last_kind = LP_RECORD_MATCH;
    snprintf(records.last_winner, sizeof records.last_winner, "%s", "LUIS");

    lp_record_t *ana = &records.entries[3];
    snprintf(ana->name, sizeof ana->name, "%s", "ANA");
    ana->played[LP_RECORD_COMMANDER] = 2;
    ana->won[LP_RECORD_COMMANDER] = 1;
    ana->out[LP_OUT_POISON] = 1;
    ana->beaten_by[7] = 2;
    ana->streak = -1;
    ana->turn_ms = 1200;
    ana->turns = 6;
    ana->longest_game_ms = 3000;
    snprintf(records.entries[7].name, sizeof records.entries[7].name, "%s", "LUIS");
    records.entries[7].played[LP_RECORD_MATCH] = 1;
    records.entries[7].won[LP_RECORD_MATCH] = 1;

    CHECK(lp_export_records(s_out, sizeof s_out, &records) > 0);
    CHECK(HAS(s_out, "\"games\":3,\"kinds\":{\"commander\":2,\"standard\":0,\"match\":1},\"first_won\":1,"));
    CHECK(HAS(s_out, "\"last\":{\"time\":1764460800,\"kind\":\"match\",\"winner\":\"LUIS\"}"));
    /* Entries in the records' order, free ones skipped. */
    CHECK(HAS(s_out, "\"names\":[{\"name\":\"ANA\",\"played\":{\"commander\":2,\"standard\":0,\"match\":0},"
                     "\"won\":{\"commander\":1,\"standard\":0,\"match\":0},"
                     "\"out\":{\"life\":0,\"poison\":1,\"commander\":0,\"conceded\":0,\"lost\":0},"
                     "\"beaten_by\":[{\"name\":\"LUIS\",\"games\":2}],\"streak\":-1,\"turn_ms\":1200,\"turns\":6,"
                     "\"longest_game_ms\":3000},{\"name\":\"LUIS\","));
    CHECK(HAS(s_out, "\"beaten_by\":[],\"streak\":0"));
    CHECK(s_out[strlen(s_out) - 1] == '}');
}

static void names_are_escaped(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    snprintf(records.entries[0].name, sizeof records.entries[0].name, "%s", "A\"B\\C\x01");
    CHECK(lp_export_records(s_out, sizeof s_out, &records) > 0);
    CHECK(HAS(s_out, "\"name\":\"A\\\"B\\\\C\\u0001\""));
}

/* Every field at its widest: the size LP_EXPORT_RECORDS_MAX must hold. */
static void full_records_fit(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    records.games = UINT32_MAX;
    records.last_time = UINT32_MAX;
    records.first_won = UINT16_MAX;
    records.game_ms = UINT32_MAX;
    records.longest_game_ms = UINT32_MAX;
    records.last_kind = LP_RECORD_COMMANDER;
    for (int k = 0; k < LP_RECORD_KIND_COUNT; k++) {
        records.kind_games[k] = UINT16_MAX;
    }
    snprintf(records.last_winner, sizeof records.last_winner, "%s",
             "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91");
    for (int i = 0; i < LP_RECORDS_NAMES; i++) {
        lp_record_t *r = &records.entries[i];
        /* The longest name in bytes: eight N with tilde, escaped as they are (UTF-8 is not escaped). */
        snprintf(r->name, sizeof r->name, "%s", "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91");
        r->name[0] = (char)('A' + i);
        r->name[1] = (char)('A' + i);
        for (int k = 0; k < LP_RECORD_KIND_COUNT; k++) {
            r->played[k] = UINT16_MAX;
            r->won[k] = UINT16_MAX;
        }
        for (int o = 0; o < LP_OUT_COUNT; o++) {
            r->out[o] = UINT16_MAX;
        }
        for (int b = 0; b < LP_RECORDS_NAMES; b++) {
            r->beaten_by[b] = UINT16_MAX;
        }
        r->streak = INT16_MIN;
        r->turn_ms = r->turns = r->longest_game_ms = UINT32_MAX;
    }
    CHECK(lp_export_records(s_out, sizeof s_out, &records) > 0);
}

static void records_fit_exactly(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    const size_t len = lp_export_records(s_out, sizeof s_out, &records);
    CHECK(len > 0);
    char exact[256];
    CHECK(len < sizeof exact);
    memset(exact, 'Q', sizeof exact);
    CHECK(lp_export_records(exact, len, &records) == 0);
    CHECK(exact[0] == 'Q');
    CHECK(lp_export_records(exact, len + 1, &records) == len);
    CHECK(exact[len] == '\0');
}

static void an_unknown_last_kind_is_null(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    records.games = 1;
    records.last_kind = LP_RECORD_KIND_COUNT;
    CHECK(lp_export_records(s_out, sizeof s_out, &records) > 0);
    CHECK(HAS(s_out, "\"last\":null"));
}

static void records_refuse_what_does_not_fit(void)
{
    lp_records_t records;
    lp_records_clear(&records);
    char small[32];
    memset(small, 'Q', sizeof small);
    CHECK(lp_export_records(small, sizeof small, &records) == 0);
    CHECK(small[0] == 'Q' && small[sizeof small - 1] == 'Q');
    CHECK(lp_export_records(NULL, 10, &records) == 0);
    CHECK(lp_export_records(s_out, sizeof s_out, NULL) == 0);
}

static void game_in_progress(void)
{
    lp_game_t game;
    lp_settings_t settings;
    lp_stats_t stats;
    lp_settings_defaults(&settings);
    CHECK(lp_settings_set_name(&settings, 0, "ANA"));
    CHECK(lp_settings_set_seat_name(&settings, 1, 0));
    CHECK(lp_game_init(&game, 3, 40));
    lp_stats_reset(&stats, &game);
    CHECK(lp_game_adjust(&game, 0, -13));
    CHECK(lp_game_adjust_poison(&game, 2, 3));
    CHECK(lp_game_adjust_commander_damage(&game, 0, 2, 8, false));
    CHECK(lp_game_adjust_commander_casts(&game, 1, 2));
    CHECK(lp_game_toggle_monarch(&game, 2));
    stats.game_ms = 61000;

    char out[LP_EXPORT_GAME_MAX];
    const size_t len = lp_export_game(out, sizeof out, &game, LP_FORMAT_COMMANDER, &stats, &settings);
    CHECK(len == strlen(out));
    CHECK(HAS(out, "{\"format\":\"commander\",\"players\":3,\"turn\":1,\"active\":0,\"first\":0,\"monarch\":2,"
                   "\"extra_turns\":0,\"game_ms\":61000,\"ended\":false,\"winner\":null,\"seats\":["));
    CHECK(HAS(out, "{\"name\":\"\",\"color\":\"red\",\"life\":27,\"poison\":0,\"tax\":0,\"out\":null,\"commander\":[0,0,8]}"));
    CHECK(HAS(out, "{\"name\":\"ANA\",\"color\":\"blue\",\"life\":40,\"poison\":0,\"tax\":4,\"out\":null,\"commander\":[0,0,0]}"));
    CHECK(HAS(out, "\"poison\":3,"));
    CHECK(out[len - 1] == '}');
}

static void game_ended_uses_the_kept_names(void)
{
    lp_game_t game;
    lp_settings_t settings;
    lp_stats_t stats;
    lp_settings_defaults(&settings);
    CHECK(lp_game_init(&game, 2, 20));
    lp_stats_reset(&stats, &game);
    CHECK(lp_game_adjust(&game, 1, -20));
    CHECK(lp_stats_end(&stats, &game, &settings, 0));
    snprintf(stats.names[0], sizeof stats.names[0], "%s", "MARTA");

    char out[LP_EXPORT_GAME_MAX];
    CHECK(lp_export_game(out, sizeof out, &game, LP_FORMAT_STANDARD, &stats, &settings) > 0);
    CHECK(HAS(out, "\"format\":\"standard\",\"players\":2,"));
    CHECK(HAS(out, "\"monarch\":null,"));
    CHECK(HAS(out, "\"ended\":true,\"winner\":0,"));
    CHECK(HAS(out, "{\"name\":\"MARTA\","));
    CHECK(HAS(out, "\"life\":0,\"poison\":0,\"tax\":0,\"out\":\"life\""));
}

static void game_refuses_bad_arguments(void)
{
    lp_game_t game;
    lp_settings_t settings;
    lp_stats_t stats;
    lp_settings_defaults(&settings);
    CHECK(lp_game_init(&game, 4, 40));
    lp_stats_reset(&stats, &game);
    char out[LP_EXPORT_GAME_MAX];
    memset(out, 'Q', sizeof out);
    CHECK(lp_export_game(out, 40, &game, LP_FORMAT_COMMANDER, &stats, &settings) == 0);
    CHECK(out[0] == 'Q');
    CHECK(lp_export_game(out, sizeof out, &game, LP_FORMAT_COUNT, &stats, &settings) == 0);
    CHECK(lp_export_game(out, sizeof out, NULL, LP_FORMAT_COMMANDER, &stats, &settings) == 0);
    CHECK(lp_export_game(out, sizeof out, &game, LP_FORMAT_COMMANDER, NULL, &settings) == 0);
    CHECK(lp_export_game(out, sizeof out, &game, LP_FORMAT_COMMANDER, &stats, NULL) == 0);
    /* More players than seats: refused, not read past the seats. */
    game.players = LP_MAX_PLAYERS + 1;
    CHECK(lp_export_game(out, sizeof out, &game, LP_FORMAT_COMMANDER, &stats, &settings) == 0);
    CHECK(out[0] == 'Q');
    game.players = LP_MAX_PLAYERS;
    /* Every value at its widest still fits. */
    for (int p = 0; p < 4; p++) {
        game.life[p] = -999;
        game.poison[p] = UINT8_MAX;
        for (int s = 0; s < 4; s++) {
            game.commander_damage[p][s] = UINT8_MAX;
        }
    }
    game.turn = UINT16_MAX;
    stats.game_ms = UINT32_MAX;
    CHECK(lp_export_game(out, sizeof out, &game, LP_FORMAT_COMMANDER, &stats, &settings) > 0);
}

int main(void)
{
    empty_records();
    records_with_names();
    names_are_escaped();
    full_records_fit();
    records_fit_exactly();
    an_unknown_last_kind_is_null();
    records_refuse_what_does_not_fit();
    game_in_progress();
    game_ended_uses_the_kept_names();
    game_refuses_bad_arguments();
    puts("export: all tests passed");
    return 0;
}
