#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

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
    CHECK(!lp_game_init(NULL, 2, 20));
    CHECK(g.players == 3);
}

static void init_resets_turns_counters_and_monarch(void)
{
    lp_game_t g;
    CHECK(lp_game_init(&g, 4, 40));
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 1);
    CHECK(lp_game_monarch(&g) == LP_NO_PLAYER);
    for (uint8_t p = 0; p < 4; p++) {
        CHECK(lp_game_poison(&g, p) == 0);
        for (uint8_t s = 0; s < 4; s++) {
            CHECK(lp_game_commander_damage(&g, p, s) == 0);
        }
    }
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
    CHECK(!lp_game_adjust(NULL, 0, 1));
    CHECK(lp_game_life(NULL, 0) == 0);
}

static void restart_keeps_players_and_starting_life(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    lp_game_adjust(&g, 1, -12);
    lp_game_adjust_poison(&g, 2, 3);
    lp_game_toggle_monarch(&g, 2);
    lp_game_end_turn(&g);

    CHECK(lp_game_restart(&g));
    CHECK(g.players == 3);
    CHECK(lp_game_life(&g, 1) == 40);
    CHECK(lp_game_poison(&g, 2) == 0);
    CHECK(lp_game_monarch(&g) == LP_NO_PLAYER);
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 1);
}

static void restart_rejects_a_game_never_started(void)
{
    lp_game_t g = {0};
    CHECK(!lp_game_restart(&g));
    CHECK(!lp_game_restart(NULL));
}

static void end_turn_goes_around_and_counts_rounds(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 1);
    CHECK(lp_game_turn(&g) == 1);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 2);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 2);
}

static void turn_counts_from_the_first_player(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    CHECK(lp_game_set_first_player(&g, 2));
    CHECK(lp_game_active(&g) == 2);
    CHECK(lp_game_turn(&g) == 1);
    lp_game_end_turn(&g);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 1);
    lp_game_end_turn(&g);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 2);
    CHECK(lp_game_turn(&g) == 2);
}

static void first_player_out_of_range_is_rejected(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_end_turn(&g);
    CHECK(!lp_game_set_first_player(&g, 2));
    CHECK(lp_game_active(&g) == 1);
}

static void turn_can_be_corrected_within_range(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(lp_game_set_turn(&g, 7));
    CHECK(lp_game_turn(&g) == 7);
    CHECK(!lp_game_set_turn(&g, 0));
    CHECK(!lp_game_set_turn(&g, LP_TURN_MAX + 1));
    CHECK(lp_game_turn(&g) == 7);
}

static void turn_stops_at_the_maximum(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_set_turn(&g, LP_TURN_MAX);
    lp_game_end_turn(&g);
    lp_game_end_turn(&g);
    CHECK(lp_game_turn(&g) == LP_TURN_MAX);
}

static void end_turn_rejects_a_game_never_started(void)
{
    lp_game_t g = {0};
    CHECK(!lp_game_end_turn(&g));
    CHECK(!lp_game_end_turn(NULL));
}

static void monarch_has_one_holder_and_toggles_off(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    CHECK(lp_game_toggle_monarch(&g, 1));
    CHECK(lp_game_monarch(&g) == 1);
    CHECK(lp_game_toggle_monarch(&g, 3));
    CHECK(lp_game_monarch(&g) == 3);
    CHECK(lp_game_toggle_monarch(&g, 3));
    CHECK(lp_game_monarch(&g) == LP_NO_PLAYER);
}

static void invalid_monarch_is_rejected(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_toggle_monarch(&g, 1);
    CHECK(!lp_game_toggle_monarch(&g, 2));
    CHECK(!lp_game_toggle_monarch(NULL, 0));
    CHECK(lp_game_monarch(&g) == 1);
    CHECK(lp_game_monarch(NULL) == LP_NO_PLAYER);
}

static void poison_is_clamped_to_its_range(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(lp_game_adjust_poison(&g, 1, 3));
    CHECK(lp_game_poison(&g, 1) == 3);
    lp_game_adjust_poison(&g, 1, -10);
    CHECK(lp_game_poison(&g, 1) == 0);
    lp_game_adjust_poison(&g, 1, 1000);
    CHECK(lp_game_poison(&g, 1) == LP_COUNTER_MAX);
    CHECK(!lp_game_adjust_poison(&g, 2, 1));
    CHECK(lp_game_poison(&g, 2) == 0);
}

static void commander_damage_is_tracked_per_source(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    CHECK(lp_game_adjust_commander_damage(&g, 0, 2, 5, false));
    CHECK(lp_game_commander_damage(&g, 0, 2) == 5);
    CHECK(lp_game_commander_damage(&g, 0, 1) == 0);
    CHECK(lp_game_commander_damage(&g, 2, 0) == 0);
    CHECK(lp_game_life(&g, 0) == 40);
}

static void commander_damage_can_lower_life(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 40);
    CHECK(lp_game_adjust_commander_damage(&g, 1, 0, 7, true));
    CHECK(lp_game_life(&g, 1) == 33);
    CHECK(lp_game_adjust_commander_damage(&g, 1, 0, -2, true));
    CHECK(lp_game_commander_damage(&g, 1, 0) == 5);
    CHECK(lp_game_life(&g, 1) == 35);
}

static void clamped_commander_damage_costs_no_life(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 40);
    CHECK(lp_game_adjust_commander_damage(&g, 0, 1, -3, true));
    CHECK(lp_game_commander_damage(&g, 0, 1) == 0);
    CHECK(lp_game_life(&g, 0) == 40);
    lp_game_adjust_commander_damage(&g, 0, 1, LP_COUNTER_MAX - 1, false);
    CHECK(lp_game_adjust_commander_damage(&g, 0, 1, 5, true));
    CHECK(lp_game_commander_damage(&g, 0, 1) == LP_COUNTER_MAX);
    CHECK(lp_game_life(&g, 0) == 39);
}

static void own_or_invalid_commander_damage_is_rejected(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 40);
    CHECK(!lp_game_adjust_commander_damage(&g, 0, 0, 1, true));
    CHECK(!lp_game_adjust_commander_damage(&g, 0, 2, 1, true));
    CHECK(!lp_game_adjust_commander_damage(&g, 2, 0, 1, true));
    CHECK(lp_game_commander_damage(&g, 0, 0) == 0);
    CHECK(lp_game_commander_damage(&g, 2, 0) == 0);
    CHECK(lp_game_life(&g, 0) == 40);
}

static void players_reads_the_count(void)
{
    lp_game_t g = {0};
    CHECK(lp_game_players(&g) == 0);
    CHECK(lp_game_players(NULL) == 0);
    lp_game_init(&g, 3, 40);
    CHECK(lp_game_players(&g) == 3);
}

static void starting_life_is_clamped_but_kept_for_restart(void)
{
    lp_game_t g;
    CHECK(lp_game_init(&g, 2, 5000));
    CHECK(lp_game_life(&g, 0) == LP_LIFE_MAX);
    CHECK(lp_game_init(&g, 2, -5000));
    CHECK(lp_game_life(&g, 1) == LP_LIFE_MIN);
    lp_game_adjust(&g, 1, 50);
    CHECK(lp_game_restart(&g));
    CHECK(lp_game_life(&g, 1) == LP_LIFE_MIN);
}

static void extreme_deltas_do_not_overflow(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 40);
    CHECK(lp_game_adjust(&g, 0, INT_MAX));
    CHECK(lp_game_life(&g, 0) == LP_LIFE_MAX);
    CHECK(lp_game_adjust(&g, 0, INT_MIN));
    CHECK(lp_game_life(&g, 0) == LP_LIFE_MIN);
    CHECK(lp_game_adjust_poison(&g, 1, INT_MAX));
    CHECK(lp_game_poison(&g, 1) == LP_COUNTER_MAX);
    CHECK(lp_game_adjust_poison(&g, 1, INT_MIN));
    CHECK(lp_game_poison(&g, 1) == 0);
    CHECK(lp_game_adjust_commander_damage(&g, 1, 0, INT_MAX, false));
    CHECK(lp_game_commander_damage(&g, 1, 0) == LP_COUNTER_MAX);
}

static void commander_damage_life_loss_is_clamped(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, LP_LIFE_MIN + 2);
    CHECK(lp_game_adjust_commander_damage(&g, 0, 1, 10, true));
    CHECK(lp_game_commander_damage(&g, 0, 1) == 10);
    CHECK(lp_game_life(&g, 0) == LP_LIFE_MIN);
}

static void turn_functions_reject_null_and_unstarted_games(void)
{
    lp_game_t g = {0};
    CHECK(!lp_game_set_turn(&g, 3));
    CHECK(lp_game_turn(&g) == 0);
    CHECK(!lp_game_set_turn(NULL, 3));
    CHECK(!lp_game_set_first_player(NULL, 0));
    CHECK(!lp_game_set_first_player(&g, 0));
    CHECK(lp_game_turn(NULL) == 0);
    CHECK(lp_game_active(NULL) == 0);
    CHECK(!lp_game_adjust_poison(NULL, 0, 1));
    CHECK(lp_game_poison(NULL, 0) == 0);
    CHECK(!lp_game_adjust_commander_damage(NULL, 0, 1, 1, true));
    CHECK(lp_game_commander_damage(NULL, 0, 1) == 0);
}

static void single_player_keeps_the_turn_and_counts_up(void)
{
    lp_game_t g;
    lp_game_init(&g, 1, 20);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 2);
}

int main(void)
{
    init_sets_starting_life();
    init_rejects_invalid_player_count();
    init_resets_turns_counters_and_monarch();
    adjust_changes_only_one_player();
    life_may_go_negative();
    life_is_clamped();
    out_of_range_player_is_rejected();
    restart_keeps_players_and_starting_life();
    restart_rejects_a_game_never_started();
    end_turn_goes_around_and_counts_rounds();
    turn_counts_from_the_first_player();
    first_player_out_of_range_is_rejected();
    turn_can_be_corrected_within_range();
    turn_stops_at_the_maximum();
    end_turn_rejects_a_game_never_started();
    monarch_has_one_holder_and_toggles_off();
    invalid_monarch_is_rejected();
    poison_is_clamped_to_its_range();
    commander_damage_is_tracked_per_source();
    commander_damage_can_lower_life();
    clamped_commander_damage_costs_no_life();
    own_or_invalid_commander_damage_is_rejected();
    players_reads_the_count();
    starting_life_is_clamped_but_kept_for_restart();
    extreme_deltas_do_not_overflow();
    commander_damage_life_loss_is_clamped();
    turn_functions_reject_null_and_unstarted_games();
    single_player_keeps_the_turn_and_counts_up();
    puts("game tests passed");
    return 0;
}
