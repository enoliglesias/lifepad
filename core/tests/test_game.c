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

static void zero_life_puts_a_player_out(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_NONE);
    CHECK(!lp_game_is_out(&g, 0));
    lp_game_adjust(&g, 0, -20);
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_LIFE);
    CHECK(lp_game_is_out(&g, 0));
    lp_game_adjust(&g, 0, -5);
    CHECK(lp_game_is_out(&g, 0));
    lp_game_adjust(&g, 0, 6);
    CHECK(!lp_game_is_out(&g, 0));
    CHECK(!lp_game_is_out(&g, 1));
}

static void lethal_poison_puts_a_player_out(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_adjust_poison(&g, 1, LP_POISON_LETHAL - 1);
    CHECK(!lp_game_is_out(&g, 1));
    lp_game_adjust_poison(&g, 1, 1);
    CHECK(lp_game_out_reason(&g, 1, NULL) == LP_OUT_POISON);
    CHECK(lp_game_is_out(&g, 1));
}

static void lethal_commander_damage_names_its_source(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    lp_game_adjust_commander_damage(&g, 3, 1, LP_COMMANDER_DAMAGE_LETHAL - 1, false);
    lp_game_adjust_commander_damage(&g, 3, 2, LP_COMMANDER_DAMAGE_LETHAL - 1, false);
    CHECK(!lp_game_is_out(&g, 3));
    lp_game_adjust_commander_damage(&g, 3, 2, 1, false);
    uint8_t source = LP_NO_PLAYER;
    CHECK(lp_game_out_reason(&g, 3, &source) == LP_OUT_COMMANDER);
    CHECK(source == 2);
    CHECK(lp_game_is_out(&g, 3));
}

static void life_is_reported_before_other_reasons(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_adjust_poison(&g, 0, LP_POISON_LETHAL);
    lp_game_adjust(&g, 0, -20);
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_LIFE);
}

static void out_reason_rejects_invalid_players(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 0);
    uint8_t source = 7;
    CHECK(lp_game_out_reason(&g, 2, &source) == LP_OUT_NONE);
    CHECK(source == 7);
    CHECK(lp_game_out_reason(NULL, 0, NULL) == LP_OUT_NONE);
    CHECK(!lp_game_is_out(&g, 2));
    CHECK(!lp_game_is_out(NULL, 0));
    CHECK(!lp_game_keep_in(&g, 2));
    CHECK(!lp_game_keep_in(NULL, 0));
}

static void kept_in_lasts_until_the_reason_clears(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(!lp_game_keep_in(&g, 0));
    lp_game_adjust(&g, 0, -20);
    CHECK(lp_game_keep_in(&g, 0));
    CHECK(!lp_game_is_out(&g, 0));
    lp_game_adjust(&g, 0, -3);
    CHECK(!lp_game_is_out(&g, 0));
    lp_game_adjust(&g, 0, 4);
    lp_game_adjust(&g, 0, -1);
    CHECK(lp_game_is_out(&g, 0));
}

static void kept_in_clears_when_a_counter_drops(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    lp_game_adjust_poison(&g, 1, LP_POISON_LETHAL);
    CHECK(lp_game_keep_in(&g, 1));
    lp_game_adjust_poison(&g, 1, -1);
    lp_game_adjust_poison(&g, 1, 1);
    CHECK(lp_game_is_out(&g, 1));

    lp_game_adjust_commander_damage(&g, 2, 0, LP_COMMANDER_DAMAGE_LETHAL, false);
    CHECK(lp_game_keep_in(&g, 2));
    lp_game_adjust_commander_damage(&g, 2, 0, -1, false);
    lp_game_adjust_commander_damage(&g, 2, 0, 1, false);
    CHECK(lp_game_is_out(&g, 2));
}

static void restart_clears_kept_in(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 1);
    lp_game_adjust(&g, 0, -1);
    lp_game_keep_in(&g, 0);
    lp_game_restart(&g);
    lp_game_adjust(&g, 0, -1);
    CHECK(lp_game_is_out(&g, 0));
}

static void end_turn_skips_players_who_are_out(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    lp_game_adjust(&g, 1, -40);
    lp_game_adjust(&g, 2, -40);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 3);
    CHECK(lp_game_turn(&g) == 1);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 2);
}

static void turn_counts_when_play_passes_an_out_first_player(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    lp_game_end_turn(&g);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 2);
    lp_game_adjust(&g, 0, -40);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 1);
    CHECK(lp_game_turn(&g) == 2);
}

static void kept_in_players_get_their_turn(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    lp_game_adjust(&g, 1, -40);
    lp_game_keep_in(&g, 1);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 1);
}

static void end_turn_with_everyone_else_out_moves_by_one(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    lp_game_adjust(&g, 0, -40);
    lp_game_adjust(&g, 1, -40);
    lp_game_adjust(&g, 2, -40);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 1);
    CHECK(lp_game_turn(&g) == 1);
}

static void started_games_are_valid(void)
{
    lp_game_t g;
    for (uint8_t players = 1; players <= LP_MAX_PLAYERS; players++) {
        lp_game_init(&g, players, 40);
        CHECK(lp_game_is_valid(&g));
    }
    lp_game_adjust(&g, 0, -100);
    lp_game_adjust_poison(&g, 1, LP_COUNTER_MAX);
    lp_game_adjust_commander_damage(&g, 2, 3, LP_COUNTER_MAX, true);
    lp_game_toggle_monarch(&g, 3);
    lp_game_set_first_player(&g, 2);
    lp_game_end_turn(&g);
    CHECK(lp_game_is_valid(&g));
}

static void corrupted_games_are_invalid(void)
{
    lp_game_t g = {0};
    CHECK(!lp_game_is_valid(&g));
    CHECK(!lp_game_is_valid(NULL));

    lp_game_t base;
    lp_game_init(&base, 4, 40);

    g = base;
    g.players = LP_MAX_PLAYERS + 1;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.life[3] = LP_LIFE_MAX + 1;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.life[0] = LP_LIFE_MIN - 1;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.poison[2] = LP_COUNTER_MAX + 1;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.commander_damage[1][2] = LP_COUNTER_MAX + 1;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.commander_damage[1][1] = 1;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.monarch = 4;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.active = 4;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.first = 4;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.turn = 0;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.turn = LP_TURN_MAX + 1;
    CHECK(!lp_game_is_valid(&g));

    g = base;
    g.left[1] = LP_LEAVE_COUNT;
    CHECK(!lp_game_is_valid(&g));
    g = base;
    g.left[3] = LP_LEAVE_LOST;
    CHECK(lp_game_is_valid(&g));

    lp_game_init(&base, 2, 20);
    g = base;
    g.monarch = 2;
    CHECK(!lp_game_is_valid(&g));
}

static void leaving_puts_a_player_out_whatever_their_totals(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    CHECK(lp_game_left(&g, 1) == LP_LEAVE_NONE);
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED));
    CHECK(lp_game_left(&g, 1) == LP_LEAVE_CONCEDED);
    CHECK(lp_game_is_out(&g, 1));
    CHECK(lp_game_out_reason(&g, 1, NULL) == LP_OUT_CONCEDED);
    CHECK(lp_game_life(&g, 1) == 40);
    CHECK(!lp_game_keep_in(&g, 1));
    CHECK(!lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED));

    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_LOST));
    CHECK(lp_game_out_reason(&g, 1, NULL) == LP_OUT_LOST);
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_NONE));
    CHECK(!lp_game_is_out(&g, 1));
    CHECK(lp_game_out_reason(&g, 1, NULL) == LP_OUT_NONE);
}

static void leaving_comes_before_lethal_totals(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_adjust(&g, 0, -20);
    CHECK(lp_game_set_left(&g, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_CONCEDED);
    CHECK(lp_game_set_left(&g, 0, LP_LEAVE_NONE));
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_LIFE);
    CHECK(lp_game_is_out(&g, 0));
}

static void leaving_rejects_bad_input(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    CHECK(!lp_game_set_left(&g, 3, LP_LEAVE_CONCEDED));
    CHECK(!lp_game_set_left(&g, 0, LP_LEAVE_COUNT));
    CHECK(!lp_game_set_left(&g, 0, (lp_leave_t)-1));
    CHECK(!lp_game_set_left(NULL, 0, LP_LEAVE_CONCEDED));
    CHECK(!lp_game_set_left(&g, 0, LP_LEAVE_NONE));
    CHECK(lp_game_left(&g, 3) == LP_LEAVE_NONE);
    CHECK(lp_game_left(NULL, 0) == LP_LEAVE_NONE);
    for (uint8_t p = 0; p < 3; p++) {
        CHECK(lp_game_left(&g, p) == LP_LEAVE_NONE);
    }
}

static void a_monarch_who_leaves_passes_the_crown_to_the_active_player(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    lp_game_toggle_monarch(&g, 2);
    CHECK(lp_game_set_left(&g, 2, LP_LEAVE_CONCEDED));
    CHECK(lp_game_monarch(&g) == 0);

    /* A player who is not the Monarch leaves: the crown stays. */
    CHECK(lp_game_set_left(&g, 3, LP_LEAVE_LOST));
    CHECK(lp_game_monarch(&g) == 0);

    /* Coming back moves nothing. */
    CHECK(lp_game_set_left(&g, 2, LP_LEAVE_NONE));
    CHECK(lp_game_monarch(&g) == 0);
}

static void an_active_monarch_who_leaves_passes_the_crown_on(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    lp_game_end_turn(&g);
    lp_game_toggle_monarch(&g, 1);
    lp_game_adjust(&g, 2, -40);
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED));
    CHECK(lp_game_monarch(&g) == 3);

    /* An active player who is out cannot take it either. */
    lp_game_init(&g, 3, 40);
    lp_game_toggle_monarch(&g, 1);
    lp_game_adjust(&g, 0, -40);
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_LOST));
    CHECK(lp_game_monarch(&g) == 2);

    /* Nobody left to take it. */
    lp_game_init(&g, 2, 20);
    lp_game_toggle_monarch(&g, 0);
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED));
    CHECK(lp_game_set_left(&g, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_game_monarch(&g) == LP_NO_PLAYER);
}

static void leaving_keeps_the_turn_until_it_ends(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    CHECK(lp_game_set_left(&g, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_game_active(&g) == 0);
    lp_game_end_turn(&g);
    lp_game_end_turn(&g);
    lp_game_end_turn(&g);
    CHECK(lp_game_active(&g) == 1);
}

static void the_last_player_in_wins_after_a_concession(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(lp_game_last_player(&g) == LP_NO_PLAYER);
    lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED);
    CHECK(lp_game_last_player(&g) == 0);
}

static void restart_brings_back_players_who_left(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_set_left(&g, 1, LP_LEAVE_LOST);
    CHECK(lp_game_restart(&g));
    CHECK(lp_game_left(&g, 1) == LP_LEAVE_NONE);
    CHECK(!lp_game_is_out(&g, 1));
}

static void kept_in_for_one_reason_still_loses_to_another(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_adjust(&g, 0, -20);
    CHECK(lp_game_keep_in(&g, 0));
    lp_game_adjust_poison(&g, 0, LP_POISON_LETHAL);
    CHECK(lp_game_is_out(&g, 0));
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_POISON);
    lp_game_adjust(&g, 0, 5);
    CHECK(lp_game_is_out(&g, 0));
    CHECK(lp_game_out_reason(&g, 0, NULL) == LP_OUT_POISON);
}

static void keeping_in_covers_every_current_reason(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_adjust_poison(&g, 1, LP_POISON_LETHAL);
    lp_game_adjust(&g, 1, -20);
    CHECK(lp_game_keep_in(&g, 1));
    CHECK(!lp_game_is_out(&g, 1));
    lp_game_adjust(&g, 1, 1);
    lp_game_adjust(&g, 1, -1);
    CHECK(lp_game_is_out(&g, 1));
    CHECK(lp_game_out_reason(&g, 1, NULL) == LP_OUT_LIFE);
}

static void source_is_set_only_for_commander_damage(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_adjust(&g, 0, -20);
    uint8_t source = 9;
    CHECK(lp_game_out_reason(&g, 0, &source) == LP_OUT_LIFE);
    CHECK(source == 9);
}

static void corrupted_kept_reasons_are_invalid(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    g.kept_reasons[0] = 0x80;
    CHECK(!lp_game_is_valid(&g));
}

static void last_player_is_the_only_one_still_in(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 20);
    CHECK(lp_game_last_player(&g) == LP_NO_PLAYER);
    lp_game_adjust(&g, 0, -20);
    CHECK(lp_game_last_player(&g) == LP_NO_PLAYER);
    lp_game_adjust(&g, 2, -20);
    CHECK(lp_game_last_player(&g) == 1);
    lp_game_keep_in(&g, 2);
    CHECK(lp_game_last_player(&g) == LP_NO_PLAYER);
    lp_game_adjust(&g, 1, -20);
    CHECK(lp_game_last_player(&g) == 2);
    lp_game_adjust(&g, 2, 1);
    lp_game_adjust(&g, 2, -1);
    CHECK(lp_game_last_player(&g) == LP_NO_PLAYER);
    CHECK(lp_game_last_player(NULL) == LP_NO_PLAYER);

    lp_game_init(&g, 1, 20);
    CHECK(lp_game_last_player(&g) == LP_NO_PLAYER);
}

static void commander_damage_sums_by_source_and_victim(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    lp_game_adjust_commander_damage(&g, 1, 0, 5, false);
    lp_game_adjust_commander_damage(&g, 2, 0, 7, false);
    lp_game_adjust_commander_damage(&g, 2, 3, 4, false);
    CHECK(lp_game_commander_damage_dealt(&g, 0) == 12);
    CHECK(lp_game_commander_damage_dealt(&g, 3) == 4);
    CHECK(lp_game_commander_damage_taken(&g, 2) == 11);
    CHECK(lp_game_commander_damage_taken(&g, 0) == 0);
    CHECK(lp_game_commander_damage_dealt(&g, 4) == 0);
    CHECK(lp_game_commander_damage_taken(NULL, 0) == 0);
}

static void kept_reasons_can_be_read_and_restored(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(lp_game_kept_in(&g, 0) == 0);
    lp_game_adjust(&g, 0, -22);
    lp_game_adjust_poison(&g, 0, LP_POISON_LETHAL);
    CHECK(lp_game_keep_in(&g, 0));
    const uint8_t kept = lp_game_kept_in(&g, 0);
    CHECK(kept == (LP_OUT_MASK(LP_OUT_LIFE) | LP_OUT_MASK(LP_OUT_POISON)));

    lp_game_adjust(&g, 0, 25); /* life clears its bit */
    CHECK(lp_game_kept_in(&g, 0) == LP_OUT_MASK(LP_OUT_POISON));
    lp_game_adjust(&g, 0, -25);
    CHECK(lp_game_is_out(&g, 0));
    CHECK(lp_game_set_kept_in(&g, 0, kept));
    CHECK(!lp_game_is_out(&g, 0));
    CHECK(lp_game_kept_in(&g, 0) == kept);

    /* Only reasons the player has now are kept. */
    CHECK(lp_game_set_kept_in(&g, 1, LP_OUT_ALL));
    CHECK(lp_game_kept_in(&g, 1) == 0);
    CHECK(lp_game_set_kept_in(&g, 0, 0));
    CHECK(lp_game_is_out(&g, 0));

    CHECK(!lp_game_set_kept_in(&g, 2, 0));
    CHECK(!lp_game_set_kept_in(&g, 0, 0x80));
    CHECK(!lp_game_set_kept_in(NULL, 0, 0));
    CHECK(lp_game_kept_in(&g, 2) == 0);
    CHECK(lp_game_kept_in(NULL, 0) == 0);
}

static void commander_casts_count_the_tax(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    CHECK(lp_game_commander_casts(&g, 1) == 0);
    CHECK(lp_game_commander_tax(&g, 1) == 0);
    CHECK(lp_game_adjust_commander_casts(&g, 1, 1));
    CHECK(lp_game_adjust_commander_casts(&g, 1, 2));
    CHECK(lp_game_commander_casts(&g, 1) == 3);
    CHECK(lp_game_commander_tax(&g, 1) == 6);
    CHECK(lp_game_adjust_commander_casts(&g, 1, -5));
    CHECK(lp_game_commander_casts(&g, 1) == 0);
    CHECK(lp_game_adjust_commander_casts(&g, 2, 100));
    CHECK(lp_game_commander_casts(&g, 2) == LP_COMMANDER_CASTS_MAX);
    CHECK(lp_game_commander_tax(&g, 2) == 2 * LP_COMMANDER_CASTS_MAX);
    CHECK(!lp_game_adjust_commander_casts(&g, 3, 1));
    CHECK(!lp_game_adjust_commander_casts(NULL, 0, 1));
    CHECK(lp_game_commander_casts(&g, 3) == 0);
    CHECK(lp_game_commander_tax(NULL, 0) == 0);
    /* Any delta: it is bounded before it is added. */
    CHECK(lp_game_adjust_commander_casts(&g, 2, INT_MAX));
    CHECK(lp_game_commander_casts(&g, 2) == LP_COMMANDER_CASTS_MAX);
    CHECK(lp_game_adjust_commander_casts(&g, 2, INT_MIN));
    CHECK(lp_game_commander_casts(&g, 2) == 0);
    CHECK(lp_game_is_valid(&g));
    g.commander_casts[0] = LP_COMMANDER_CASTS_MAX + 1;
    CHECK(!lp_game_is_valid(&g));
    g.commander_casts[0] = 0;
    g.commander_casts[3] = LP_COMMANDER_CASTS_MAX + 1; /* an unused seat too */
    CHECK(!lp_game_is_valid(&g));
    g.commander_casts[3] = 0;
    CHECK(lp_game_restart(&g));
    CHECK(lp_game_commander_casts(&g, 2) == 0);
}

static void the_crown_passes_in_turn_order_from_the_active_player(void)
{
    lp_game_t g;
    lp_game_init(&g, 4, 40);
    lp_game_toggle_monarch(&g, 2);
    /* The active player left; their turn runs on, and the crown goes to the next player after them. */
    CHECK(lp_game_set_left(&g, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_game_set_left(&g, 2, LP_LEAVE_CONCEDED));
    CHECK(lp_game_monarch(&g) == 1);
}

static void keeping_in_survives_leaving_and_coming_back(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 20);
    lp_game_adjust(&g, 1, -20);
    CHECK(lp_game_keep_in(&g, 1));
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_LOST));
    CHECK(lp_game_is_out(&g, 1));
    CHECK(lp_game_set_left(&g, 1, LP_LEAVE_NONE));
    CHECK(!lp_game_is_out(&g, 1));

    /* Out on a total and not kept in: back out on that total, and it can be kept in again. */
    lp_game_adjust(&g, 2, -20);
    CHECK(lp_game_set_left(&g, 2, LP_LEAVE_CONCEDED));
    CHECK(!lp_game_keep_in(&g, 2));
    CHECK(lp_game_set_left(&g, 2, LP_LEAVE_NONE));
    CHECK(lp_game_out_reason(&g, 2, NULL) == LP_OUT_LIFE);
    CHECK(lp_game_keep_in(&g, 2));
    CHECK(!lp_game_is_out(&g, 2));
}

static lp_reminder_t reminder(lp_reminder_when_t when, lp_reminder_what_t what, uint8_t amount)
{
    return (lp_reminder_t){.when = (uint8_t)when, .what = (uint8_t)what, .amount = amount};
}

static void reminders_are_added_read_and_removed(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 40);
    CHECK(lp_game_reminder_count(&g, 1) == 0);
    CHECK(lp_game_add_reminder(&g, 1, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_LOSE_LIFE, 1)));
    CHECK(lp_game_add_reminder(&g, 1, reminder(LP_REMINDER_END_STEP, LP_REMINDER_DRAW, 2)));
    /* Another trigger has no amount: it is stored as 0. */
    CHECK(lp_game_add_reminder(&g, 1, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_OTHER, 7)));
    CHECK(lp_game_reminder_count(&g, 1) == 3);
    CHECK(lp_game_reminder_count(&g, 0) == 0);
    lp_reminder_t r;
    CHECK(lp_game_reminder(&g, 1, 2, &r));
    CHECK(r.when == LP_REMINDER_UPKEEP && r.what == LP_REMINDER_OTHER && r.amount == 0);
    CHECK(lp_game_is_valid(&g));

    CHECK(!lp_game_add_reminder(&g, 1, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_GAIN_LIFE, 1)));
    CHECK(lp_game_reminder_count(&g, 1) == LP_REMINDERS_MAX);

    CHECK(lp_game_remove_reminder(&g, 1, 0));
    CHECK(lp_game_reminder_count(&g, 1) == 2);
    CHECK(lp_game_reminder(&g, 1, 0, &r));
    CHECK(r.when == LP_REMINDER_END_STEP && r.what == LP_REMINDER_DRAW && r.amount == 2);
    CHECK(lp_game_is_valid(&g));
    CHECK(lp_game_remove_reminder(&g, 1, 1));
    CHECK(lp_game_remove_reminder(&g, 1, 0));
    CHECK(lp_game_reminder_count(&g, 1) == 0);
    CHECK(lp_game_is_valid(&g));
}

static void bad_reminders_are_rejected(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(!lp_game_add_reminder(&g, 2, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_LOSE_LIFE, 1)));
    CHECK(!lp_game_add_reminder(NULL, 0, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_LOSE_LIFE, 1)));
    CHECK(!lp_game_add_reminder(&g, 0, reminder(LP_REMINDER_WHEN_COUNT, LP_REMINDER_LOSE_LIFE, 1)));
    CHECK(!lp_game_add_reminder(&g, 0, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_WHAT_COUNT, 1)));
    CHECK(!lp_game_add_reminder(&g, 0, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_LOSE_LIFE, 0)));
    CHECK(!lp_game_add_reminder(&g, 0, reminder(LP_REMINDER_END_STEP, LP_REMINDER_DRAW, LP_REMINDER_AMOUNT_MAX + 1)));
    CHECK(lp_game_add_reminder(&g, 0, reminder(LP_REMINDER_END_STEP, LP_REMINDER_GAIN_LIFE, LP_REMINDER_AMOUNT_MAX)));
    CHECK(lp_game_reminder_count(&g, 0) == 1);

    lp_reminder_t r = reminder(LP_REMINDER_UPKEEP, LP_REMINDER_OTHER, 9);
    CHECK(!lp_game_reminder(&g, 0, 1, &r));
    CHECK(!lp_game_reminder(&g, 2, 0, &r));
    CHECK(!lp_game_reminder(NULL, 0, 0, &r));
    CHECK(!lp_game_reminder(&g, 0, 0, NULL));
    CHECK(r.amount == 9);
    CHECK(!lp_game_remove_reminder(&g, 0, 1));
    CHECK(!lp_game_remove_reminder(&g, 2, 0));
    CHECK(!lp_game_remove_reminder(NULL, 0, 0));
    CHECK(lp_game_reminder_count(&g, 0) == 1);
    CHECK(lp_game_reminder_count(&g, 2) == 0);
    CHECK(lp_game_reminder_count(NULL, 0) == 0);
}

static void a_restart_forgets_the_reminders(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_add_reminder(&g, 0, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_LOSE_LIFE, 1));
    CHECK(lp_game_restart(&g));
    CHECK(lp_game_reminder_count(&g, 0) == 0);
    CHECK(lp_game_init(&g, 2, 20));
    CHECK(lp_game_reminder_count(&g, 0) == 0);
}

static void corrupted_reminders_are_invalid(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    lp_game_add_reminder(&g, 1, reminder(LP_REMINDER_UPKEEP, LP_REMINDER_LOSE_LIFE, 1));
    CHECK(lp_game_is_valid(&g));
    lp_game_t bad = g;
    bad.reminder_count[1] = LP_REMINDERS_MAX + 1;
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[1][0].when = LP_REMINDER_WHEN_COUNT;
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[1][0].what = LP_REMINDER_WHAT_COUNT;
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[1][0].amount = 0;
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[1][0].amount = LP_REMINDER_AMOUNT_MAX + 1;
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[1][0].what = LP_REMINDER_OTHER; /* with an amount */
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[1][1].amount = 1; /* past the count */
    CHECK(!lp_game_is_valid(&bad));
    bad = g;
    bad.reminders[0][0].when = 1; /* a slot of a player with none */
    CHECK(!lp_game_is_valid(&bad));
}

static void an_extra_turn_keeps_the_turn_with_the_active_player(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 20);
    CHECK(lp_game_extra_turns(&g) == 0);
    CHECK(lp_game_add_extra_turn(&g));
    CHECK(lp_game_add_extra_turn(&g));
    CHECK(lp_game_extra_turns(&g) == 2);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 1);
    CHECK(lp_game_extra_turns(&g) == 1);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_extra_turns(&g) == 0);
    /* Once the extra turns are played, the turn passes on as usual. */
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 1);
    CHECK(lp_game_turn(&g) == 1);
}

static void extra_turns_are_limited_and_removed(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    for (int i = 0; i < LP_EXTRA_TURNS_MAX; i++) {
        CHECK(lp_game_add_extra_turn(&g));
    }
    CHECK(!lp_game_add_extra_turn(&g));
    CHECK(lp_game_extra_turns(&g) == LP_EXTRA_TURNS_MAX);
    for (int i = 0; i < LP_EXTRA_TURNS_MAX; i++) {
        CHECK(lp_game_remove_extra_turn(&g));
    }
    CHECK(!lp_game_remove_extra_turn(&g));
    CHECK(lp_game_extra_turns(&g) == 0);
}

static void a_player_who_is_out_loses_their_extra_turns(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 20);
    CHECK(lp_game_add_extra_turn(&g));
    CHECK(lp_game_set_left(&g, 0, LP_LEAVE_CONCEDED));
    CHECK(!lp_game_add_extra_turn(&g));
    CHECK(lp_game_extra_turns(&g) == 1);
    CHECK(lp_game_end_turn(&g));
    CHECK(lp_game_active(&g) == 1);
    CHECK(lp_game_extra_turns(&g) == 0);
}

static void bad_extra_turns_and_take_backs_are_rejected(void)
{
    CHECK(!lp_game_add_extra_turn(NULL));
    CHECK(!lp_game_remove_extra_turn(NULL));
    CHECK(lp_game_extra_turns(NULL) == 0);
    CHECK(!lp_game_take_back_turn(NULL, 0, 1, 0));
    lp_game_t never = {0};
    CHECK(!lp_game_add_extra_turn(&never));
    CHECK(!lp_game_take_back_turn(&never, 0, 1, 0));

    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(!lp_game_take_back_turn(&g, 2, 1, 0));
    CHECK(!lp_game_take_back_turn(&g, 0, 0, 0));
    CHECK(!lp_game_take_back_turn(&g, 0, LP_TURN_MAX + 1, 0));
    CHECK(!lp_game_take_back_turn(&g, 0, 1, LP_EXTRA_TURNS_MAX + 1));
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 1);
    CHECK(lp_game_extra_turns(&g) == 0);
}

static void a_turn_can_be_taken_back(void)
{
    lp_game_t g;
    lp_game_init(&g, 3, 20);
    for (int i = 0; i < 3; i++) {
        CHECK(lp_game_end_turn(&g));
    }
    CHECK(lp_game_active(&g) == 0);
    CHECK(lp_game_turn(&g) == 2);
    CHECK(lp_game_take_back_turn(&g, 2, 1, 3));
    CHECK(lp_game_active(&g) == 2);
    CHECK(lp_game_turn(&g) == 1);
    CHECK(lp_game_extra_turns(&g) == 3);
}

static void first_player_and_restart_drop_extra_turns(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    CHECK(lp_game_add_extra_turn(&g));
    CHECK(lp_game_set_first_player(&g, 1));
    CHECK(lp_game_extra_turns(&g) == 0);
    CHECK(lp_game_add_extra_turn(&g));
    CHECK(lp_game_restart(&g));
    CHECK(lp_game_extra_turns(&g) == 0);
}

static void corrupted_extra_turns_are_invalid(void)
{
    lp_game_t g;
    lp_game_init(&g, 2, 20);
    g.extra_turns = LP_EXTRA_TURNS_MAX;
    CHECK(lp_game_is_valid(&g));
    g.extra_turns = LP_EXTRA_TURNS_MAX + 1;
    CHECK(!lp_game_is_valid(&g));
}

int main(void)
{
    commander_casts_count_the_tax();
    kept_reasons_can_be_read_and_restored();
    last_player_is_the_only_one_still_in();
    commander_damage_sums_by_source_and_victim();
    kept_in_for_one_reason_still_loses_to_another();
    keeping_in_covers_every_current_reason();
    source_is_set_only_for_commander_damage();
    corrupted_kept_reasons_are_invalid();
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
    zero_life_puts_a_player_out();
    lethal_poison_puts_a_player_out();
    lethal_commander_damage_names_its_source();
    life_is_reported_before_other_reasons();
    out_reason_rejects_invalid_players();
    kept_in_lasts_until_the_reason_clears();
    kept_in_clears_when_a_counter_drops();
    restart_clears_kept_in();
    end_turn_skips_players_who_are_out();
    turn_counts_when_play_passes_an_out_first_player();
    kept_in_players_get_their_turn();
    end_turn_with_everyone_else_out_moves_by_one();
    started_games_are_valid();
    corrupted_games_are_invalid();
    leaving_puts_a_player_out_whatever_their_totals();
    leaving_comes_before_lethal_totals();
    leaving_rejects_bad_input();
    a_monarch_who_leaves_passes_the_crown_to_the_active_player();
    an_active_monarch_who_leaves_passes_the_crown_on();
    leaving_keeps_the_turn_until_it_ends();
    the_last_player_in_wins_after_a_concession();
    restart_brings_back_players_who_left();
    the_crown_passes_in_turn_order_from_the_active_player();
    keeping_in_survives_leaving_and_coming_back();
    reminders_are_added_read_and_removed();
    bad_reminders_are_rejected();
    a_restart_forgets_the_reminders();
    corrupted_reminders_are_invalid();
    an_extra_turn_keeps_the_turn_with_the_active_player();
    extra_turns_are_limited_and_removed();
    a_player_who_is_out_loses_their_extra_turns();
    bad_extra_turns_and_take_backs_are_rejected();
    a_turn_can_be_taken_back();
    first_player_and_restart_drop_extra_turns();
    corrupted_extra_turns_are_invalid();
    puts("game tests passed");
    return 0;
}
