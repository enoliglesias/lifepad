#include <stdio.h>
#include <stdlib.h>

#include "lifepad/format.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void standard_is_two_players_at_20(void)
{
    CHECK(lp_format_starting_life(LP_FORMAT_STANDARD) == 20);
    CHECK(lp_format_min_players(LP_FORMAT_STANDARD) == 2);
    CHECK(lp_format_max_players(LP_FORMAT_STANDARD) == 2);

    lp_game_t g;
    CHECK(lp_format_new_game(&g, LP_FORMAT_STANDARD, 2));
    CHECK(g.players == 2);
    CHECK(lp_game_life(&g, 0) == 20);
    CHECK(lp_game_life(&g, 1) == 20);
}

static void commander_is_two_to_four_players_at_40(void)
{
    CHECK(lp_format_starting_life(LP_FORMAT_COMMANDER) == 40);
    CHECK(lp_format_min_players(LP_FORMAT_COMMANDER) == 2);
    CHECK(lp_format_max_players(LP_FORMAT_COMMANDER) == 4);

    for (uint8_t players = 2; players <= 4; players++) {
        lp_game_t g;
        CHECK(lp_format_new_game(&g, LP_FORMAT_COMMANDER, players));
        CHECK(g.players == players);
        for (uint8_t p = 0; p < players; p++) {
            CHECK(lp_game_life(&g, p) == 40);
        }
    }
}

static void new_game_resets_a_game_in_progress(void)
{
    lp_game_t g;
    CHECK(lp_format_new_game(&g, LP_FORMAT_COMMANDER, 4));
    lp_game_adjust(&g, 3, -7);
    CHECK(lp_format_new_game(&g, LP_FORMAT_STANDARD, 2));
    CHECK(g.players == 2);
    CHECK(lp_game_life(&g, 0) == 20);
    CHECK(lp_game_life(&g, 1) == 20);
}

static void player_count_outside_the_format_is_rejected(void)
{
    lp_game_t g;
    CHECK(lp_format_new_game(&g, LP_FORMAT_COMMANDER, 3));
    lp_game_adjust(&g, 0, -1);

    CHECK(!lp_format_new_game(&g, LP_FORMAT_STANDARD, 1));
    CHECK(!lp_format_new_game(&g, LP_FORMAT_STANDARD, 3));
    CHECK(!lp_format_new_game(&g, LP_FORMAT_COMMANDER, 1));
    CHECK(!lp_format_new_game(&g, LP_FORMAT_COMMANDER, LP_MAX_PLAYERS + 1));

    CHECK(g.players == 3);
    CHECK(lp_game_life(&g, 0) == 39);
}

static void invalid_format_is_rejected(void)
{
    const lp_format_t invalid[] = {LP_FORMAT_COUNT, (lp_format_t)99, (lp_format_t)-1};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
        CHECK(lp_format_starting_life(invalid[i]) == 0);
        CHECK(lp_format_min_players(invalid[i]) == 0);
        CHECK(lp_format_max_players(invalid[i]) == 0);

        lp_game_t g;
        CHECK(lp_format_new_game(&g, LP_FORMAT_STANDARD, 2));
        CHECK(!lp_format_new_game(&g, invalid[i], 2));
        CHECK(lp_game_life(&g, 0) == 20);
    }
}

static void null_game_is_rejected(void)
{
    CHECK(!lp_format_new_game(NULL, LP_FORMAT_COMMANDER, 4));
}

int main(void)
{
    standard_is_two_players_at_20();
    commander_is_two_to_four_players_at_40();
    new_game_resets_a_game_in_progress();
    player_count_outside_the_format_is_rejected();
    invalid_format_is_rejected();
    null_game_is_rejected();
    puts("format tests passed");
    return 0;
}
