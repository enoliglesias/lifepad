#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/records.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

/* A 4-seat game of `kind` won by `winner`; seats past `players` stay unnamed. */
static lp_record_game_t make_game(lp_record_kind_t kind, uint8_t players, uint8_t winner, const char *n0,
                                  const char *n1, const char *n2, const char *n3)
{
    lp_record_game_t g;
    memset(&g, 0, sizeof g);
    g.kind = kind;
    g.players = players;
    g.winner = winner;
    g.first = kind == LP_RECORD_MATCH ? LP_NO_PLAYER : 0;
    const char *names[LP_MAX_PLAYERS] = {n0, n1, n2, n3};
    for (uint8_t i = 0; i < LP_MAX_PLAYERS; i++) {
        snprintf(g.names[i], sizeof g.names[i], "%s", names[i] != NULL ? names[i] : "");
        if (kind != LP_RECORD_MATCH) {
            g.turn_ms[i] = 60000u * (i + 1u);
            g.turns[i] = 3;
            g.out[i] = i == winner ? LP_OUT_NONE : LP_OUT_LIFE;
        }
    }
    if (kind != LP_RECORD_MATCH) {
        g.game_ms = 1800000u;
    }
    g.time = 1700000000u;
    g.key = 42;
    return g;
}

static const lp_record_t *entry(const lp_records_t *r, const char *name)
{
    const uint8_t i = lp_records_find(r, name);
    CHECK(i != LP_RECORDS_NONE);
    return &r->entries[i];
}

static void cleared_records_are_empty(void)
{
    lp_records_t r;
    memset(&r, 0xAB, sizeof r);
    lp_records_clear(&r);
    CHECK(r.games == 0);
    CHECK(r.last_winner[0] == '\0');
    CHECK(lp_records_find(&r, "ANA") == LP_RECORDS_NONE);
    CHECK(lp_records_find(&r, "") == LP_RECORDS_NONE);
    CHECK(lp_records_find(NULL, "ANA") == LP_RECORDS_NONE);
    CHECK(lp_records_find(&r, NULL) == LP_RECORDS_NONE);
    CHECK(lp_records_is_valid(&r));
    lp_records_clear(NULL);
}

static void a_commander_game_counts_for_each_named_player(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 3, 0, "ANA", "LUIS", "", NULL);
    CHECK(lp_records_add(&r, &g, NULL));

    const lp_record_t *ana = entry(&r, "ANA");
    const lp_record_t *luis = entry(&r, "LUIS");
    CHECK(ana->played[LP_RECORD_COMMANDER] == 1 && ana->won[LP_RECORD_COMMANDER] == 1);
    CHECK(luis->played[LP_RECORD_COMMANDER] == 1 && luis->won[LP_RECORD_COMMANDER] == 0);
    CHECK(lp_record_played(ana) == 1 && lp_record_won(ana) == 1);
    CHECK(ana->streak == 1 && luis->streak == -1);
    CHECK(luis->beaten_by[lp_records_find(&r, "ANA")] == 1);
    CHECK(ana->out[LP_OUT_LIFE] == 0 && luis->out[LP_OUT_LIFE] == 1);
    CHECK(ana->turn_ms == 60000u && ana->turns == 3 && luis->turn_ms == 120000u);
    CHECK(ana->longest_game_ms == 1800000u && luis->longest_game_ms == 1800000u);
    CHECK(ana->last_game == 1 && luis->last_game == 1);

    CHECK(r.games == 1 && r.kind_games[LP_RECORD_COMMANDER] == 1);
    CHECK(r.first_won == 1);
    CHECK(r.game_ms == 1800000u && r.longest_game_ms == 1800000u);
    CHECK(r.last_time == 1700000000u && r.last_key == 42 && r.last_kind == LP_RECORD_COMMANDER);
    CHECK(strcmp(r.last_winner, "ANA") == 0);
    CHECK(lp_records_find(&r, "") == LP_RECORDS_NONE);
    CHECK(lp_records_is_valid(&r));
}

static void an_unnamed_winner_beats_nobody_in_the_records(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    lp_record_game_t g = make_game(LP_RECORD_STANDARD, 2, 1, "ANA", "", NULL, NULL);
    g.first = 1;
    CHECK(lp_records_add(&r, &g, NULL));
    const lp_record_t *ana = entry(&r, "ANA");
    CHECK(ana->played[LP_RECORD_STANDARD] == 1 && ana->won[LP_RECORD_STANDARD] == 0);
    CHECK(lp_records_nemesis(&r, lp_records_find(&r, "ANA"), NULL) == LP_RECORDS_NONE);
    CHECK(r.last_winner[0] == '\0');
    CHECK(r.first_won == 1);
}

static void a_game_without_named_players_does_not_count(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 4, 0, "", "", "", "");
    lp_records_t before = r;
    CHECK(!lp_records_add(&r, &g, NULL));
    CHECK(memcmp(&r, &before, sizeof r) == 0);
}

static void invalid_games_change_nothing(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_records_t before = r;
    lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 2, 0, "ANA", "LUIS", NULL, NULL);
    CHECK(!lp_records_add(NULL, &g, NULL));
    CHECK(!lp_records_add(&r, NULL, NULL));

    lp_record_game_t bad = g;
    bad.kind = LP_RECORD_KIND_COUNT;
    CHECK(!lp_records_add(&r, &bad, NULL));
    bad = g;
    bad.players = 0;
    CHECK(!lp_records_add(&r, &bad, NULL));
    bad.players = LP_MAX_PLAYERS + 1;
    CHECK(!lp_records_add(&r, &bad, NULL));
    bad = g;
    bad.winner = 2;
    CHECK(!lp_records_add(&r, &bad, NULL));
    bad = g;
    bad.out[1] = LP_OUT_COUNT;
    CHECK(!lp_records_add(&r, &bad, NULL));
    bad = g;
    snprintf(bad.names[1], sizeof bad.names[1], "luis");
    CHECK(!lp_records_add(&r, &bad, NULL));
    bad = g;
    memset(bad.names[0], 'A', sizeof bad.names[0]);
    CHECK(!lp_records_add(&r, &bad, NULL));
    CHECK(memcmp(&r, &before, sizeof r) == 0);
}

static void a_name_twice_in_one_game_counts_once(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 3, 2, "ANA", "ANA", "LUIS", NULL);
    CHECK(lp_records_add(&r, &g, NULL));
    const lp_record_t *ana = entry(&r, "ANA");
    CHECK(lp_record_played(ana) == 1 && ana->out[LP_OUT_LIFE] == 1 && ana->turn_ms == 60000u);
}

static void a_match_counts_once_without_times(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_MATCH, 2, 1, "ANA", "LUIS", NULL, NULL);
    CHECK(lp_records_add(&r, &g, NULL));
    const lp_record_t *ana = entry(&r, "ANA");
    const lp_record_t *luis = entry(&r, "LUIS");
    CHECK(luis->played[LP_RECORD_MATCH] == 1 && luis->won[LP_RECORD_MATCH] == 1);
    CHECK(ana->played[LP_RECORD_MATCH] == 1 && ana->won[LP_RECORD_MATCH] == 0);
    CHECK(ana->beaten_by[lp_records_find(&r, "LUIS")] == 1 && ana->streak == -1 && luis->streak == 1);
    CHECK(ana->out[LP_OUT_NONE] == 0 && ana->turns == 0 && ana->longest_game_ms == 0);
    CHECK(r.games == 1 && r.kind_games[LP_RECORD_MATCH] == 1);
    CHECK(r.first_won == 0 && r.game_ms == 0 && r.longest_game_ms == 0);
}

static void streaks_follow_wins_and_losses(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t win = make_game(LP_RECORD_STANDARD, 2, 0, "ANA", "LUIS", NULL, NULL);
    const lp_record_game_t loss = make_game(LP_RECORD_STANDARD, 2, 1, "ANA", "LUIS", NULL, NULL);
    CHECK(lp_records_add(&r, &win, NULL));
    CHECK(lp_records_add(&r, &win, NULL));
    CHECK(entry(&r, "ANA")->streak == 2 && entry(&r, "LUIS")->streak == -2);
    CHECK(lp_records_add(&r, &loss, NULL));
    CHECK(entry(&r, "ANA")->streak == -1 && entry(&r, "LUIS")->streak == 1);
    CHECK(lp_records_add(&r, &loss, NULL));
    CHECK(entry(&r, "ANA")->streak == -2);
    CHECK(r.games == 4 && entry(&r, "ANA")->last_game == 4);
}

static void a_full_table_reuses_the_oldest_name_not_in_the_game(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    /* NA beats NB first, so NB's record points at NA's entry. */
    const lp_record_game_t first = make_game(LP_RECORD_STANDARD, 2, 0, "NA", "NB", NULL, NULL);
    CHECK(lp_records_add(&r, &first, NULL));
    char name[LP_NAME_SIZE];
    for (char c = 'C'; c < 'A' + LP_RECORDS_NAMES; c++) {
        snprintf(name, sizeof name, "N%c", c);
        const lp_record_game_t solo = make_game(LP_RECORD_STANDARD, 2, 1, name, "", NULL, NULL);
        CHECK(lp_records_add(&r, &solo, NULL));
    }
    const lp_record_game_t again = make_game(LP_RECORD_STANDARD, 2, 1, "NB", "", NULL, NULL);
    CHECK(lp_records_add(&r, &again, NULL));
    const uint8_t old = lp_records_find(&r, "NA");
    CHECK(old != LP_RECORDS_NONE);

    const lp_record_game_t newcomer = make_game(LP_RECORD_STANDARD, 2, 1, "NEW", "", NULL, NULL);
    CHECK(lp_records_add(&r, &newcomer, NULL));
    CHECK(lp_records_find(&r, "NA") == LP_RECORDS_NONE);
    CHECK(lp_records_find(&r, "NEW") == old);
    CHECK(lp_record_played(&r.entries[old]) == 1 && r.entries[old].beaten_by[old] == 0);
    CHECK(entry(&r, "NB")->beaten_by[old] == 0);
    CHECK(lp_records_is_valid(&r));
}

static void counters_saturate(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 2, 0, "ANA", "LUIS", NULL, NULL);
    CHECK(lp_records_add(&r, &g, NULL));
    lp_record_t *ana = &r.entries[lp_records_find(&r, "ANA")];
    ana->played[LP_RECORD_COMMANDER] = UINT16_MAX;
    ana->won[LP_RECORD_COMMANDER] = UINT16_MAX;
    ana->streak = INT16_MAX;
    ana->turn_ms = UINT32_MAX - 1;
    r.kind_games[LP_RECORD_COMMANDER] = UINT16_MAX;
    r.games = UINT32_MAX;
    CHECK(lp_records_add(&r, &g, NULL));
    CHECK(ana->played[LP_RECORD_COMMANDER] == UINT16_MAX && ana->won[LP_RECORD_COMMANDER] == UINT16_MAX);
    CHECK(ana->streak == INT16_MAX && ana->turn_ms == UINT32_MAX);
    CHECK(r.kind_games[LP_RECORD_COMMANDER] == UINT16_MAX && r.games == UINT32_MAX);
}

static void queries_handle_bad_arguments(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    CHECK(lp_record_played(NULL) == 0 && lp_record_won(NULL) == 0);
    CHECK(lp_record_average_turn_ms(NULL) == 0);
    CHECK(lp_record_average_turn_ms(&r.entries[0]) == 0);
    uint16_t count = 7;
    CHECK(lp_records_nemesis(NULL, 0, &count) == LP_RECORDS_NONE && count == 0);
    CHECK(lp_records_nemesis(&r, LP_RECORDS_NAMES, NULL) == LP_RECORDS_NONE);
    uint8_t order[LP_NAME_SLOTS];
    CHECK(lp_records_rank(NULL, NULL, order) == 0);
}

static void the_nemesis_won_most_of_the_losses(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t luis_wins = make_game(LP_RECORD_COMMANDER, 3, 1, "ANA", "LUIS", "MARTA", NULL);
    const lp_record_game_t marta_wins = make_game(LP_RECORD_COMMANDER, 3, 2, "ANA", "LUIS", "MARTA", NULL);
    CHECK(lp_records_add(&r, &marta_wins, NULL));
    CHECK(lp_records_add(&r, &luis_wins, NULL));
    uint16_t count = 0;
    const uint8_t ana = lp_records_find(&r, "ANA");
    /* A tie goes to the first entry: LUIS's, made before MARTA's in seat order. */
    CHECK(lp_records_find(&r, "LUIS") < lp_records_find(&r, "MARTA"));
    CHECK(lp_records_nemesis(&r, ana, &count) == lp_records_find(&r, "LUIS") && count == 1);
    CHECK(lp_records_add(&r, &marta_wins, NULL));
    CHECK(lp_records_nemesis(&r, ana, &count) == lp_records_find(&r, "MARTA") && count == 2);
    CHECK(lp_record_average_turn_ms(&r.entries[ana]) == 20000u);
}

static void the_rank_shows_saved_names_best_first(void)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    CHECK(lp_settings_set_name(&settings, 0, "ANA"));
    CHECK(lp_settings_set_name(&settings, 1, "LUIS"));
    CHECK(lp_settings_set_name(&settings, 2, "MARTA"));
    CHECK(lp_settings_set_name(&settings, 3, "PABLO"));
    CHECK(lp_settings_set_name(&settings, 4, "IRENE"));

    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t games[] = {
        make_game(LP_RECORD_COMMANDER, 4, 1, "ANA", "LUIS", "MARTA", "GONE"),
        make_game(LP_RECORD_COMMANDER, 4, 1, "ANA", "LUIS", "MARTA", "PABLO"),
        make_game(LP_RECORD_COMMANDER, 3, 0, "ANA", "MARTA", "PABLO", NULL),
        make_game(LP_RECORD_STANDARD, 2, 0, "MARTA", "GONE", NULL, NULL),
        make_game(LP_RECORD_STANDARD, 2, 0, "MARTA", "PABLO", NULL, NULL),
        make_game(LP_RECORD_STANDARD, 2, 0, "GONE", "PABLO", NULL, NULL),
        make_game(LP_RECORD_STANDARD, 2, 0, "GONE", "PABLO", NULL, NULL),
        make_game(LP_RECORD_STANDARD, 2, 0, "GONE", "PABLO", NULL, NULL),
    };
    for (size_t i = 0; i < sizeof games / sizeof games[0]; i++) {
        CHECK(lp_records_add(&r, &games[i], NULL));
    }
    /* LUIS 2 of 2, MARTA 2 of 5, ANA 1 of 3, PABLO 0 of 6; IRENE never played and GONE is not saved. */
    uint8_t order[LP_NAME_SLOTS];
    const char *expect[] = {"LUIS", "MARTA", "ANA", "PABLO"};
    CHECK(lp_records_rank(&r, &settings, order) == 4);
    for (uint8_t i = 0; i < 4; i++) {
        CHECK(strcmp(r.entries[order[i]].name, expect[i]) == 0);
    }

    /* Same wins and win rate: the saved name's slot decides. */
    lp_records_clear(&r);
    const lp_record_game_t pablo = make_game(LP_RECORD_STANDARD, 2, 0, "PABLO", "", NULL, NULL);
    const lp_record_game_t ana = make_game(LP_RECORD_STANDARD, 2, 0, "ANA", "", NULL, NULL);
    CHECK(lp_records_add(&r, &pablo, NULL));
    CHECK(lp_records_add(&r, &ana, NULL));
    CHECK(lp_records_rank(&r, &settings, order) == 2);
    CHECK(strcmp(r.entries[order[0]].name, "ANA") == 0 && strcmp(r.entries[order[1]].name, "PABLO") == 0);
}

static void dates_follow_the_calendar(void)
{
    lp_date_t d = {0};
    CHECK(!lp_records_date(0, &d));
    CHECK(!lp_records_date(1700000000u, NULL));
    CHECK(lp_records_date(1700000000u, &d)); /* 2023-11-14 22:13:20 UTC, a Tuesday */
    CHECK(d.year == 2023 && d.month == 11 && d.day == 14 && d.weekday == 1);
    CHECK(lp_records_date(951782400u, &d)); /* 2000-02-29, a Tuesday */
    CHECK(d.year == 2000 && d.month == 2 && d.day == 29 && d.weekday == 1);
    CHECK(lp_records_date(86399u, &d)); /* 1970-01-01, a Thursday */
    CHECK(d.year == 1970 && d.month == 1 && d.day == 1 && d.weekday == 3);
    CHECK(lp_records_date(4102444800u, &d)); /* 2100-01-01, a Friday */
    CHECK(d.year == 2100 && d.month == 1 && d.day == 1 && d.weekday == 4);
    CHECK(lp_records_date(UINT32_MAX, &d)); /* 2106-02-07 */
    CHECK(d.year == 2106 && d.month == 2 && d.day == 7);
}

/* A finished game of `players` in `format`, won by `winner` (LP_NO_PLAYER: ended with no winner). */
typedef struct {
    lp_settings_t settings;
    lp_game_t game;
    lp_stats_t stats;
    lp_match_t match;
} played_t;

static void play(played_t *p, lp_format_t format, uint8_t players, uint8_t winner, bool end)
{
    memset(p, 0, sizeof *p);
    lp_settings_defaults(&p->settings);
    CHECK(lp_settings_set_name(&p->settings, 0, "ANA"));
    CHECK(lp_settings_set_seat_name(&p->settings, 0, 0));
    CHECK(lp_format_new_game(&p->game, format, players));
    lp_stats_reset(&p->stats, &p->game);
    lp_match_start(&p->match, false);
    CHECK(lp_stats_tick(&p->stats, &p->game, 5000));
    CHECK(lp_stats_end_turn(&p->stats, &p->game));
    CHECK(lp_game_end_turn(&p->game));
    CHECK(lp_game_set_left(&p->game, 1, LP_LEAVE_CONCEDED));
    lp_stats_update_out(&p->stats, &p->game);
    if (end) {
        CHECK(lp_stats_end(&p->stats, &p->game, &p->settings, winner));
    }
}

static void a_finished_game_becomes_a_record_game(void)
{
    played_t p;
    lp_record_game_t g;
    play(&p, LP_FORMAT_COMMANDER, 3, 0, false);
    CHECK(!lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));
    play(&p, LP_FORMAT_COMMANDER, 3, LP_NO_PLAYER, true);
    CHECK(!lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));
    CHECK(!lp_records_game(NULL, &p.stats, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));

    play(&p, LP_FORMAT_COMMANDER, 3, 0, true);
    CHECK(lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));
    CHECK(g.kind == LP_RECORD_COMMANDER && g.players == 3 && g.winner == 0 && g.first == 0);
    CHECK(strcmp(g.names[0], "ANA") == 0 && g.names[1][0] == '\0');
    CHECK(g.out[1] == LP_OUT_CONCEDED && g.out[0] == LP_OUT_NONE);
    CHECK(g.game_ms == 5000u && g.turn_ms[0] == 5000u && g.turns[0] == 1);
    CHECK(g.time == 9 && g.key == lp_records_game_key(&p.stats));

    play(&p, LP_FORMAT_STANDARD, 2, 0, true);
    CHECK(lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_STANDARD, &p.match, 9));
    CHECK(g.kind == LP_RECORD_STANDARD);
}

static void only_a_decided_match_becomes_a_record_game(void)
{
    played_t p;
    lp_record_game_t g;
    play(&p, LP_FORMAT_STANDARD, 2, 0, true);
    lp_match_start(&p.match, true);
    CHECK(lp_match_record_win(&p.match, 0));
    CHECK(!lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_STANDARD, &p.match, 9));
    CHECK(lp_match_record_win(&p.match, 0));
    CHECK(lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_STANDARD, &p.match, 9));
    CHECK(g.kind == LP_RECORD_MATCH && g.winner == 0 && g.first == LP_NO_PLAYER);
    CHECK(g.game_ms == 0 && g.turn_ms[0] == 0 && g.turns[0] == 0 && g.out[1] == LP_OUT_NONE);
}

static void the_key_ignores_the_winner(void)
{
    played_t p;
    play(&p, LP_FORMAT_COMMANDER, 3, 0, true);
    const uint32_t key = lp_records_game_key(&p.stats);
    CHECK(lp_stats_set_winner(&p.stats, &p.game, 2));
    CHECK(lp_records_game_key(&p.stats) == key);
    p.stats.game_ms++;
    CHECK(lp_records_game_key(&p.stats) != key);
    CHECK(lp_records_game_key(NULL) == 0);
}

static void sample_book(lp_records_book_t *book)
{
    lp_records_book_clear(book);
    const lp_record_game_t a = make_game(LP_RECORD_COMMANDER, 3, 0, "ANA", "LUIS", "MARTA", NULL);
    const lp_record_game_t b = make_game(LP_RECORD_MATCH, 2, 1, "ANA", "LUIS", NULL, NULL);
    CHECK(lp_records_book_count(book, &a, NULL));
    CHECK(lp_records_book_count(book, &b, NULL));
}

static void a_packed_book_unpacks_unchanged(void)
{
    static lp_records_book_t book;
    static lp_records_book_t out;
    static lp_records_save_t save;
    sample_book(&book);
    CHECK(lp_records_pack(&save, &book));
    CHECK(lp_records_unpack(&save, &out));
    CHECK(memcmp(&out, &book, sizeof book) == 0);

    /* Without undo the copy comes back cleared, whatever was stored. */
    book.can_undo = false;
    CHECK(lp_records_pack(&save, &book));
    CHECK(lp_records_unpack(&save, &out));
    CHECK(!out.can_undo && out.before_last.games == 0);
    CHECK(memcmp(&out.records, &book.records, sizeof book.records) == 0);
    CHECK(!lp_records_pack(NULL, &book));
    CHECK(!lp_records_pack(&save, NULL));
    CHECK(!lp_records_unpack(NULL, &out));
    CHECK(!lp_records_unpack(&save, NULL));
    CHECK(lp_records_checksum(NULL) == 0);
}

/* `bad` must be rejected and leave a sentinel-filled book untouched. */
static void expect_rejected(const lp_records_save_t *bad)
{
    static lp_records_book_t out;
    static lp_records_book_t sentinel;
    memset(&sentinel, 0x5A, sizeof sentinel);
    out = sentinel;
    CHECK(!lp_records_unpack(bad, &out));
    CHECK(memcmp(&out, &sentinel, sizeof out) == 0);
}

static void reseal(lp_records_save_t *save)
{
    save->checksum = lp_records_checksum(save);
}

static void damaged_or_invalid_blobs_are_rejected(void)
{
    static lp_records_book_t book;
    static lp_records_book_t out;
    static lp_records_save_t good;
    static lp_records_save_t bad;
    sample_book(&book);
    CHECK(lp_records_pack(&good, &book));
    for (size_t i = 0; i < sizeof good; i += 97) {
        bad = good;
        ((unsigned char *)&bad)[i] ^= 0x40;
        expect_rejected(&bad);
    }
    bad = good;
    bad.version++;
    reseal(&bad);
    expect_rejected(&bad);
    bad = good;
    bad.magic = 0;
    reseal(&bad);
    expect_rejected(&bad);
    bad = good;
    memset(&bad.book.can_undo, 2, sizeof bad.book.can_undo);
    reseal(&bad);
    expect_rejected(&bad);
    bad = good;
    bad.book.records.entries[0].won[LP_RECORD_COMMANDER] = 5;
    reseal(&bad);
    expect_rejected(&bad);

    /* An invalid copy matters only when it can be restored. */
    bad = good;
    bad.book.before_last.last_kind = LP_RECORD_KIND_COUNT;
    reseal(&bad);
    expect_rejected(&bad);
    bad.book.can_undo = false;
    reseal(&bad);
    CHECK(lp_records_unpack(&bad, &out) && out.before_last.last_kind == 0);
}

static void invalid_records_are_detected(void)
{
    static lp_records_book_t book;
    sample_book(&book);
    const lp_records_t *r = &book.records;
    CHECK(lp_records_is_valid(r));
    lp_records_t broken = *r;
    memcpy(broken.entries[1].name, broken.entries[0].name, sizeof broken.entries[0].name);
    CHECK(!lp_records_is_valid(&broken));
    broken = *r;
    broken.entries[0].name[0] = 'a';
    CHECK(!lp_records_is_valid(&broken));
    broken = *r;
    broken.entries[LP_RECORDS_NAMES - 1].played[0] = 1;
    CHECK(!lp_records_is_valid(&broken));
    broken = *r;
    broken.last_kind = LP_RECORD_KIND_COUNT;
    CHECK(!lp_records_is_valid(&broken));
    broken = *r;
    broken.last_winner[0] = '?';
    CHECK(!lp_records_is_valid(&broken));
    CHECK(!lp_records_is_valid(NULL));
    CHECK(!lp_records_book_is_valid(NULL));
}

static void the_book_deletes_the_last_game_once(void)
{
    static lp_records_book_t book;
    lp_records_book_clear(&book);
    const lp_record_game_t a = make_game(LP_RECORD_COMMANDER, 2, 0, "ANA", "LUIS", NULL, NULL);
    const lp_record_game_t b = make_game(LP_RECORD_COMMANDER, 2, 1, "ANA", "LUIS", NULL, NULL);
    CHECK(!lp_records_book_delete_last(&book));
    CHECK(lp_records_book_count(&book, &a, NULL));
    CHECK(lp_records_book_count(&book, &b, NULL));
    CHECK(book.can_undo && book.records.games == 2);
    CHECK(lp_records_book_delete_last(&book));
    CHECK(!book.can_undo && book.records.games == 1 && entry(&book.records, "ANA")->streak == 1);
    CHECK(!lp_records_book_delete_last(&book));
    CHECK(book.records.games == 1);

    const lp_record_game_t nobody = make_game(LP_RECORD_COMMANDER, 2, 0, "", "", NULL, NULL);
    CHECK(!lp_records_book_count(&book, &nobody, NULL));
    CHECK(!book.can_undo && book.records.games == 1);
    CHECK(!lp_records_book_count(NULL, &a, NULL));
    CHECK(!lp_records_book_delete_last(NULL));
    lp_records_book_clear(NULL);
}

static void a_winner_fix_replaces_the_last_count(void)
{
    static lp_records_book_t book;
    lp_records_book_clear(&book);
    lp_record_game_t won_by_ana = make_game(LP_RECORD_COMMANDER, 2, 0, "ANA", "LUIS", NULL, NULL);
    won_by_ana.time = 1000;
    CHECK(lp_records_book_count(&book, &won_by_ana, NULL));
    lp_record_game_t won_by_luis = won_by_ana;
    won_by_luis.winner = 1;
    won_by_luis.out[0] = LP_OUT_LIFE;
    won_by_luis.out[1] = LP_OUT_NONE;
    won_by_luis.time = 2000;

    CHECK(lp_records_book_fix_winner(&book, won_by_ana.key, &won_by_luis, false, NULL));
    CHECK(book.records.games == 1 && book.can_undo);
    CHECK(lp_record_won(entry(&book.records, "ANA")) == 0 && lp_record_won(entry(&book.records, "LUIS")) == 1);
    CHECK(strcmp(book.records.last_winner, "LUIS") == 0);
    /* The game ended when it ended, not when its winner was fixed. */
    CHECK(book.records.last_time == 1000);
    CHECK(lp_records_book_delete_last(&book) && book.records.games == 0);

    /* Another game's key leaves the records alone. */
    CHECK(lp_records_book_count(&book, &won_by_ana, NULL));
    CHECK(!lp_records_book_fix_winner(&book, won_by_ana.key + 1, &won_by_luis, false, NULL));
    CHECK(lp_record_won(entry(&book.records, "ANA")) == 1);
    CHECK(!lp_records_book_fix_winner(NULL, 0, NULL, true, NULL));
}

static void a_deleted_game_never_comes_back(void)
{
    static lp_records_book_t book;
    lp_records_book_clear(&book);
    const lp_record_game_t match = make_game(LP_RECORD_MATCH, 2, 0, "ANA", "LUIS", NULL, NULL);
    lp_record_game_t fixed = match;
    fixed.winner = 1;
    CHECK(lp_records_book_count(&book, &match, NULL));
    CHECK(lp_records_book_delete_last(&book));
    /* Still decided after the fix, so it does not newly count: the delete stands. */
    CHECK(!lp_records_book_fix_winner(&book, match.key, &fixed, false, NULL));
    CHECK(book.records.games == 0);

    /* The same after a reset. */
    CHECK(lp_records_book_count(&book, &match, NULL));
    lp_records_book_clear(&book);
    CHECK(!lp_records_book_fix_winner(&book, match.key, &fixed, false, NULL));
    CHECK(book.records.games == 0);
}

static void a_fix_can_decide_or_undecide_a_match(void)
{
    static lp_records_book_t book;
    lp_records_book_clear(&book);
    const lp_record_game_t match = make_game(LP_RECORD_MATCH, 2, 0, "ANA", "LUIS", NULL, NULL);
    /* Not counted, then decided by the fix. */
    CHECK(lp_records_book_fix_winner(&book, match.key, &match, true, NULL));
    CHECK(book.records.games == 1 && book.can_undo);
    /* Left undecided by another fix: no longer counted, and nothing to restore. */
    CHECK(lp_records_book_fix_winner(&book, match.key, NULL, false, NULL));
    CHECK(book.records.games == 0 && !book.can_undo);
}

static void the_game_needs_valid_inputs(void)
{
    played_t p;
    lp_record_game_t g;
    play(&p, LP_FORMAT_COMMANDER, 3, 0, true);
    CHECK(!lp_records_game(&g, NULL, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));
    CHECK(!lp_records_game(&g, &p.stats, NULL, LP_FORMAT_COMMANDER, &p.match, 9));
    CHECK(!lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_COMMANDER, NULL, 9));
    lp_record_game_t sentinel;
    memset(&sentinel, 0x5A, sizeof sentinel);
    g = sentinel;
    /* A kept name with no NUL, from statistics that were never validated. */
    memset(p.stats.names[1], 'A', sizeof p.stats.names[1]);
    CHECK(!lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));
    CHECK(memcmp(&g, &sentinel, sizeof g) == 0);
    play(&p, LP_FORMAT_COMMANDER, 3, 0, true);
    p.game.players = LP_MAX_PLAYERS + 1;
    CHECK(!lp_records_game(&g, &p.stats, &p.game, LP_FORMAT_COMMANDER, &p.match, 9));
    CHECK(!lp_records_counts(NULL));
}

/* Fills every entry with a name counted once, in order: NA (the oldest) to NP. */
static void fill_records(lp_records_t *r)
{
    lp_records_clear(r);
    char name[LP_NAME_SIZE];
    for (int i = 0; i < LP_RECORDS_NAMES; i++) {
        snprintf(name, sizeof name, "N%c", 'A' + i);
        const lp_record_game_t solo = make_game(LP_RECORD_STANDARD, 2, 1, name, "", NULL, NULL);
        CHECK(lp_records_add(r, &solo, NULL));
    }
}

static void new_names_in_a_full_table_take_distinct_entries(void)
{
    lp_records_t r;
    fill_records(&r);
    const lp_record_game_t two = make_game(LP_RECORD_COMMANDER, 3, 0, "XA", "XB", "XA", NULL);
    CHECK(lp_records_add(&r, &two, NULL));
    const uint8_t xa = lp_records_find(&r, "XA");
    const uint8_t xb = lp_records_find(&r, "XB");
    CHECK(xa != LP_RECORDS_NONE && xb != LP_RECORDS_NONE && xa != xb);
    CHECK(lp_records_find(&r, "NA") == LP_RECORDS_NONE && lp_records_find(&r, "NB") == LP_RECORDS_NONE);
    CHECK(lp_record_played(&r.entries[xa]) == 1 && r.entries[xb].beaten_by[xa] == 1);
    CHECK(lp_records_is_valid(&r));
}

static void a_full_table_keeps_saved_names_longest(void)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    CHECK(lp_settings_set_name(&settings, 0, "NA"));
    lp_records_t r;
    fill_records(&r);
    /* NA is the oldest, but saved: NB goes first. */
    const lp_record_game_t newcomer = make_game(LP_RECORD_STANDARD, 2, 1, "NEW", "", NULL, NULL);
    CHECK(lp_records_add(&r, &newcomer, &settings));
    CHECK(lp_records_find(&r, "NA") != LP_RECORDS_NONE && lp_records_find(&r, "NB") == LP_RECORDS_NONE);
}

static void a_name_twice_wins_once(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 3, 1, "ANA", "ANA", "LUIS", NULL);
    CHECK(lp_records_add(&r, &g, NULL));
    const lp_record_t *ana = entry(&r, "ANA");
    CHECK(lp_record_won(ana) == 1 && lp_record_played(ana) == 1 && ana->streak == 1);
    CHECK(entry(&r, "LUIS")->beaten_by[lp_records_find(&r, "ANA")] == 1);
}

static void losses_saturate_too(void)
{
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_COMMANDER, 2, 0, "ANA", "LUIS", NULL, NULL);
    CHECK(lp_records_add(&r, &g, NULL));
    lp_record_t *luis = &r.entries[lp_records_find(&r, "LUIS")];
    const uint8_t ana = lp_records_find(&r, "ANA");
    luis->streak = INT16_MIN;
    luis->out[LP_OUT_LIFE] = UINT16_MAX;
    luis->beaten_by[ana] = UINT16_MAX;
    CHECK(lp_records_add(&r, &g, NULL));
    CHECK(luis->streak == INT16_MIN && luis->out[LP_OUT_LIFE] == UINT16_MAX && luis->beaten_by[ana] == UINT16_MAX);
}

static void the_rank_lists_a_name_once_and_checks_arguments(void)
{
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    CHECK(lp_settings_set_name(&settings, 0, "ANA"));
    CHECK(lp_settings_set_name(&settings, 3, "ANA"));
    lp_records_t r;
    lp_records_clear(&r);
    const lp_record_game_t g = make_game(LP_RECORD_STANDARD, 2, 0, "ANA", "", NULL, NULL);
    CHECK(lp_records_add(&r, &g, NULL));
    uint8_t order[LP_NAME_SLOTS];
    CHECK(lp_records_rank(&r, &settings, order) == 1);
    CHECK(lp_records_rank(&r, NULL, order) == 0);
    CHECK(lp_records_rank(&r, &settings, NULL) == 0);
}

int main(void)
{
    cleared_records_are_empty();
    a_commander_game_counts_for_each_named_player();
    an_unnamed_winner_beats_nobody_in_the_records();
    a_game_without_named_players_does_not_count();
    invalid_games_change_nothing();
    a_name_twice_in_one_game_counts_once();
    a_match_counts_once_without_times();
    streaks_follow_wins_and_losses();
    a_full_table_reuses_the_oldest_name_not_in_the_game();
    counters_saturate();
    queries_handle_bad_arguments();
    the_nemesis_won_most_of_the_losses();
    the_rank_shows_saved_names_best_first();
    dates_follow_the_calendar();
    a_finished_game_becomes_a_record_game();
    only_a_decided_match_becomes_a_record_game();
    the_key_ignores_the_winner();
    a_packed_book_unpacks_unchanged();
    damaged_or_invalid_blobs_are_rejected();
    invalid_records_are_detected();
    the_book_deletes_the_last_game_once();
    a_winner_fix_replaces_the_last_count();
    a_deleted_game_never_comes_back();
    a_fix_can_decide_or_undecide_a_match();
    the_game_needs_valid_inputs();
    new_names_in_a_full_table_take_distinct_entries();
    a_full_table_keeps_saved_names_longest();
    a_name_twice_wins_once();
    losses_saturate_too();
    the_rank_lists_a_name_once_and_checks_arguments();
    printf("records: all tests passed\n");
    return 0;
}
