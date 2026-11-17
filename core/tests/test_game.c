#include <stdio.h>
#include <stdlib.h>

#include "lifepad/game.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void init_sets_starting_life(void)
{
    lp_game_t g;
    CHECK(lp_game_init(&g, 2, 40));
    CHECK(lp_game_life(&g, 0) == 40);
    CHECK(lp_game_life(&g, 1) == 40);
}

static void init_rejects_invalid_player_count(void)
{
    lp_game_t g = {.players = 3};
    CHECK(!lp_game_init(&g, 0, 20));
    CHECK(!lp_game_init(&g, LP_MAX_PLAYERS + 1, 20));
    CHECK(g.players == 3);
}

static void adjust_changes_only_one_player(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 40);
    CHECK(lp_game_adjust(&g, 0, -5));
    CHECK(lp_game_life(&g, 0) == 35);
    CHECK(lp_game_life(&g, 1) == 40);
}

static void life_may_go_negative(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 3);
    lp_game_adjust(&g, 1, -5);
    CHECK(lp_game_life(&g, 1) == -2);
}

static void life_is_clamped(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 0);
    lp_game_adjust(&g, 0, 100000);
    CHECK(lp_game_life(&g, 0) == LP_LIFE_MAX);
    lp_game_adjust(&g, 0, -100000);
    CHECK(lp_game_life(&g, 0) == LP_LIFE_MIN);
}

static void out_of_range_player_is_rejected(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 40);
    CHECK(!lp_game_adjust(&g, 2, 1));
    CHECK(lp_game_life(&g, 2) == 0);
}

int main(void)
{
    init_sets_starting_life();
    init_rejects_invalid_player_count();
    adjust_changes_only_one_player();
    life_may_go_negative();
    life_is_clamped();
    out_of_range_player_is_rejected();
    puts("game tests passed");
    return 0;
}
