#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>

#include "lifepad/stats.h"

/* Default settings: every seat shows "Player N". */
static lp_settings_t k_settings;

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void start(lp_game_t *g, lp_stats_t *s, uint8_t players, int life)
{
    lp_game_init(g, players, life);
    lp_stats_reset(s, g);
}

static void reset_clears_everything(void)
{
    lp_game_t g;
    lp_stats_t s;
    memset(&s, 0xA5, sizeof s);
    start(&g, &s, 3, 40);
    CHECK(s.game_ms == 0);
    CHECK(s.current_turn_ms == 0);
    CHECK(!s.ended);
    CHECK(s.winner == LP_NO_PLAYER);
    for (uint8_t p = 0; p < 3; p++) {
        CHECK(s.turns[p] == 0);
        CHECK(s.turn_ms[p] == 0);
        CHECK(s.life_lost[p] == 0);
        CHECK(s.lowest_life[p] == 40);
        CHECK(s.out_round[p] == 0);
    }
    CHECK(lp_stats_is_valid(&s, &g));
}

static void ticks_count_for_the_game_the_turn_and_the_monarch(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_game_toggle_monarch(&g, 1);
    CHECK(lp_stats_tick(&s, &g, 1500));
    CHECK(lp_stats_tick(&s, &g, 500));
    CHECK(s.game_ms == 2000);
    CHECK(s.current_turn_ms == 2000);
    CHECK(s.monarch_ms[1] == 2000);
    CHECK(s.monarch_ms[0] == 0);
}

static void ticks_saturate(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, UINT32_MAX - 10);
    lp_stats_tick(&s, &g, 100);
    CHECK(s.game_ms == UINT32_MAX);
    CHECK(s.current_turn_ms == UINT32_MAX);
}

static void ending_a_turn_closes_it_for_the_active_player(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, 3000);
    CHECK(lp_stats_end_turn(&s, &g));
    lp_game_end_turn(&g);
    lp_stats_tick(&s, &g, 1000);
    CHECK(lp_stats_end_turn(&s, &g));
    lp_game_end_turn(&g);
    lp_stats_tick(&s, &g, 5000);
    CHECK(lp_stats_end_turn(&s, &g));
    lp_game_end_turn(&g);
    lp_stats_tick(&s, &g, 2000);

    CHECK(s.turns[0] == 2);
    CHECK(s.turn_ms[0] == 8000);
    CHECK(s.longest_turn_ms[0] == 5000);
    CHECK(s.turns[1] == 1);
    CHECK(s.turn_ms[1] == 1000);
    /* Player 1 is active again: their running turn counts when read. */
    CHECK(lp_stats_turns(&s, &g, 1) == 2);
    CHECK(lp_stats_turn_ms(&s, &g, 1) == 3000);
    CHECK(lp_stats_longest_turn_ms(&s, &g, 1) == 2000);
    CHECK(lp_stats_turns(&s, &g, 0) == 2);
    CHECK(lp_stats_average_turn_ms(&s, &g, 0) == 4000);
    CHECK(lp_stats_average_turn_ms(&s, &g, 1) == 1500);
    CHECK(lp_stats_slowest_player(&s, &g) == 0);
}

static void restart_turn_drops_its_time(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, 9000);
    lp_stats_restart_turn(&s);
    CHECK(s.current_turn_ms == 0);
    CHECK(s.game_ms == 9000);
}

static void life_changes_split_by_sign_and_track_the_lowest(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_game_adjust(&g, 0, -7);
    CHECK(lp_stats_life_changed(&s, &g, 0, -7));
    lp_game_adjust(&g, 0, 3);
    CHECK(lp_stats_life_changed(&s, &g, 0, 3));
    CHECK(s.life_lost[0] == 7);
    CHECK(s.life_gained[0] == 3);
    CHECK(s.lowest_life[0] == 13);
    CHECK(!lp_stats_life_changed(&s, &g, 2, -1));
    CHECK(s.life_lost[1] == 0);
}

static void an_undone_change_is_taken_back(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_life_changed(&s, &g, 0, 4);
    lp_game_adjust(&g, 0, -9);
    lp_stats_life_changed(&s, &g, 0, -9);
    CHECK(s.lowest_life[0] == 11);
    CHECK(lp_stats_life_undone(&s, &g, 0, -9, 20));
    CHECK(s.life_lost[0] == 0);
    CHECK(s.life_gained[0] == 4);
    CHECK(s.lowest_life[0] == 20);
    CHECK(lp_stats_life_undone(&s, &g, 0, 10, 20)); /* more than recorded: stops at 0 */
    CHECK(s.life_gained[0] == 0);
    CHECK(!lp_stats_life_undone(&s, &g, 2, 1, 20));
    CHECK(!lp_stats_life_undone(NULL, &g, 0, 1, 20));
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_stats_end(&s, &g, &settings, 0);
    CHECK(!lp_stats_life_undone(&s, &g, 0, -1, 5));
    CHECK(s.lowest_life[0] == 20);
}

static void going_out_records_round_reason_and_source(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 3, 40);
    lp_game_set_turn(&g, 6);
    lp_game_adjust_commander_damage(&g, 2, 1, LP_COMMANDER_DAMAGE_LETHAL, false);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[2] == 6);
    CHECK(s.out_reason[2] == LP_OUT_COMMANDER);
    CHECK(s.out_source[2] == 1);
    CHECK(s.out_round[0] == 0);

    /* Still out later: the first round stays. */
    lp_game_set_turn(&g, 8);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[2] == 6);

    /* Kept in: no longer out, so the record clears. */
    lp_game_keep_in(&g, 2);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[2] == 0);
    CHECK(s.out_reason[2] == LP_OUT_NONE);
}

static void the_out_mask_has_one_bit_per_recorded_player(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 4, 40);
    CHECK(lp_stats_out_mask(&s) == 0);
    lp_game_adjust(&g, 1, -40);
    lp_game_adjust_commander_damage(&g, 3, 0, LP_COMMANDER_DAMAGE_LETHAL, false);
    lp_stats_update_out(&s, &g);
    CHECK(lp_stats_out_mask(&s) == ((1u << 1) | (1u << 3)));
    lp_game_keep_in(&g, 3);
    lp_stats_update_out(&s, &g);
    CHECK(lp_stats_out_mask(&s) == (1u << 1));
    CHECK(lp_stats_out_mask(NULL) == 0);

    /* Leaving counts like any other way out. */
    lp_game_set_left(&g, 2, LP_LEAVE_CONCEDED);
    lp_stats_update_out(&s, &g);
    CHECK(lp_stats_out_mask(&s) == ((1u << 1) | (1u << 2)));

    /* After the end nothing more is recorded, so the mask stays. */
    CHECK(lp_stats_end(&s, &g, &k_settings, 0));
    lp_game_adjust(&g, 3, -40);
    lp_stats_update_out(&s, &g);
    CHECK(lp_stats_out_mask(&s) == ((1u << 1) | (1u << 2)));
}

static void leaving_records_its_reason(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 3, 40);
    lp_game_set_turn(&g, 4);
    lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED);
    lp_game_set_left(&g, 2, LP_LEAVE_LOST);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[1] == 4);
    CHECK(s.out_reason[1] == LP_OUT_CONCEDED);
    CHECK(s.out_reason[2] == LP_OUT_LOST);
    CHECK(s.out_source[1] == 0);
    CHECK(lp_stats_is_valid(&s, &g));
}

static void ending_the_game_closes_the_turn_and_freezes(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, 4000);
    CHECK(lp_stats_end(&s, &g, &k_settings, 1));
    CHECK(s.ended);
    CHECK(s.winner == 1);
    CHECK(s.turns[0] == 1);
    CHECK(s.turn_ms[0] == 4000);
    CHECK(s.current_turn_ms == 0);
    CHECK(lp_stats_turns(&s, &g, 0) == 1);

    CHECK(!lp_stats_tick(&s, &g, 1000));
    CHECK(s.game_ms == 4000);
    CHECK(!lp_stats_end_turn(&s, &g));
    lp_game_adjust(&g, 0, -1);
    CHECK(!lp_stats_life_changed(&s, &g, 0, -1));
    CHECK(!lp_stats_end(&s, &g, &k_settings, 0));
    CHECK(s.winner == 1);
}

static void a_game_can_end_without_a_winner(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(lp_stats_end(&s, &g, &k_settings, LP_NO_PLAYER));
    CHECK(s.winner == LP_NO_PLAYER);
    CHECK(!lp_stats_end(&s, &g, &k_settings, 5));
}

static void bad_winner_is_rejected(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(!lp_stats_end(&s, &g, &k_settings, 2));
    CHECK(!s.ended);
}

static void slowest_player_needs_some_time(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(lp_stats_slowest_player(&s, &g) == LP_NO_PLAYER);
    lp_stats_tick(&s, &g, 10);
    CHECK(lp_stats_slowest_player(&s, &g) == 0);
}

static void clear_clocks_keeps_everything_else(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_game_toggle_monarch(&g, 0);
    lp_stats_tick(&s, &g, 5000);
    lp_stats_end_turn(&s, &g);
    lp_game_adjust(&g, 1, -4);
    lp_stats_life_changed(&s, &g, 1, -4);
    lp_stats_clear_clocks(&s);
    CHECK(s.game_ms == 0);
    CHECK(s.current_turn_ms == 0);
    CHECK(s.turn_ms[0] == 0);
    CHECK(s.longest_turn_ms[0] == 0);
    CHECK(s.monarch_ms[0] == 0);
    CHECK(s.turns[0] == 1);
    CHECK(s.life_lost[1] == 4);
}

static void corrupted_stats_are_invalid(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);

    lp_stats_t bad = s;
    bad.winner = 2;
    CHECK(!lp_stats_is_valid(&bad, &g));
    bad = s;
    bad.out_reason[0] = LP_OUT_LOST + 1;
    CHECK(!lp_stats_is_valid(&bad, &g));
    bad = s;
    bad.out_reason[0] = LP_OUT_LOST;
    bad.out_round[0] = 3;
    CHECK(lp_stats_is_valid(&bad, &g));
    bad = s;
    bad.out_source[1] = 2;
    CHECK(!lp_stats_is_valid(&bad, &g));
    bad = s;
    const unsigned char two = 2;
    memcpy(&bad.ended, &two, 1);
    CHECK(!lp_stats_is_valid(&bad, &g));
    CHECK(!lp_stats_is_valid(NULL, &g));
    CHECK(!lp_stats_is_valid(&s, NULL));
}

static void null_arguments_are_rejected(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_reset(NULL, &g);
    lp_stats_restart_turn(NULL);
    lp_stats_clear_clocks(NULL);
    lp_stats_update_out(NULL, &g);
    lp_stats_update_out(&s, NULL);
    CHECK(!lp_stats_tick(NULL, &g, 1));
    CHECK(!lp_stats_tick(&s, NULL, 1));
    CHECK(!lp_stats_end_turn(NULL, &g));
    CHECK(!lp_stats_end(&s, NULL, &k_settings, 0));
    CHECK(lp_stats_turns(NULL, &g, 0) == 0);
    CHECK(lp_stats_turn_ms(&s, NULL, 0) == 0);
    CHECK(lp_stats_turns(&s, &g, 4) == 0);
    CHECK(lp_stats_slowest_player(NULL, &g) == LP_NO_PLAYER);
}

static void life_and_poison_reasons_have_no_source(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 3, 20);
    lp_game_set_turn(&g, 3);
    lp_game_adjust(&g, 0, -20);
    lp_game_adjust_poison(&g, 1, LP_POISON_LETHAL);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[0] == 3);
    CHECK(s.out_reason[0] == LP_OUT_LIFE);
    CHECK(s.out_source[0] == 0);
    CHECK(s.out_reason[1] == LP_OUT_POISON);
    CHECK(s.out_source[1] == 0);
    CHECK(lp_stats_is_valid(&s, &g));
}

static void nothing_is_recorded_after_the_end(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_end(&s, &g, &k_settings, 1);
    lp_game_adjust(&g, 0, -20);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[0] == 0);
}

static void life_totals_saturate_and_take_any_delta(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(lp_stats_life_changed(&s, &g, 0, 0));
    CHECK(s.life_lost[0] == 0);
    CHECK(s.life_gained[0] == 0);
    CHECK(lp_stats_life_changed(&s, &g, 0, INT_MIN));
    CHECK(s.life_lost[0] == 2147483648u);
    s.life_lost[0] = UINT32_MAX - 1;
    CHECK(lp_stats_life_changed(&s, &g, 0, -5));
    CHECK(s.life_lost[0] == UINT32_MAX);
    s.life_gained[1] = UINT32_MAX;
    CHECK(lp_stats_life_changed(&s, &g, 1, 3));
    CHECK(s.life_gained[1] == UINT32_MAX);
    CHECK(!lp_stats_life_changed(NULL, &g, 0, -1));
    CHECK(!lp_stats_life_changed(&s, NULL, 0, -1));
}

static void turn_counts_saturate(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    s.turns[0] = UINT16_MAX;
    CHECK(lp_stats_turns(&s, &g, 0) == UINT16_MAX);
    CHECK(lp_stats_end_turn(&s, &g));
    CHECK(s.turns[0] == UINT16_MAX);
}

static void a_tie_for_the_longest_turn_goes_to_the_first_seat(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 3, 20);
    s.longest_turn_ms[1] = 5000;
    s.longest_turn_ms[2] = 5000;
    CHECK(lp_stats_slowest_player(&s, &g) == 1);
}

static void end_turn_needs_a_started_game(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(!lp_stats_end_turn(&s, NULL));
    lp_game_t never = {0};
    CHECK(!lp_stats_end_turn(&s, &never));
    CHECK(!lp_stats_end(&s, &never, &k_settings, LP_NO_PLAYER));
}

static void ending_keeps_the_seat_names(void)
{
    lp_game_t g;
    lp_stats_t s;
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_settings_set_name(&settings, 0, "ANA");
    lp_settings_set_name(&settings, 1, "LUIS");
    lp_settings_set_seat_name(&settings, 2, 0);
    lp_settings_set_seat_name(&settings, 0, 1);
    start(&g, &s, 3, 20);
    CHECK(strcmp(lp_stats_name(&s, 0), "") == 0);
    CHECK(lp_stats_end(&s, &g, &settings, 2));
    CHECK(strcmp(lp_stats_name(&s, 0), "LUIS") == 0);
    CHECK(strcmp(lp_stats_name(&s, 1), "") == 0);
    CHECK(strcmp(lp_stats_name(&s, 2), "ANA") == 0);

    /* Renaming afterwards does not rewrite the finished game. */
    lp_settings_set_name(&settings, 0, "ANABEL");
    lp_settings_set_seat_name(&settings, 1, 0);
    CHECK(strcmp(lp_stats_name(&s, 2), "ANA") == 0);
    CHECK(strcmp(lp_stats_name(&s, 1), "") == 0);
    CHECK(lp_stats_is_valid(&s, &g));

    CHECK(strcmp(lp_stats_name(&s, 3), "") == 0);
    CHECK(strcmp(lp_stats_name(NULL, 0), "") == 0);

    lp_stats_reset(&s, &g);
    CHECK(strcmp(lp_stats_name(&s, 0), "") == 0);
}

static void ending_needs_settings(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(!lp_stats_end(&s, &g, NULL, 0));
    CHECK(!s.ended);

    /* A rejected end keeps no names either. */
    lp_settings_t named;
    lp_settings_defaults(&named);
    lp_settings_set_name(&named, 0, "ANA");
    lp_settings_set_seat_name(&named, 0, 0);
    CHECK(!lp_stats_end(&s, &g, &named, 2));
    CHECK(s.names[0][0] == '\0');
}

static void only_seats_in_the_game_keep_names(void)
{
    lp_game_t g;
    lp_stats_t s;
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_settings_set_name(&settings, 0, "ANA");
    lp_settings_set_seat_name(&settings, 3, 0);
    start(&g, &s, 2, 20);
    CHECK(lp_stats_end(&s, &g, &settings, 0));
    CHECK(s.names[3][0] == '\0');
}

static void corrupted_kept_names_are_invalid(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    memcpy(s.names[1], "bad", 4);
    CHECK(!lp_stats_is_valid(&s, &g));
    start(&g, &s, 2, 20);
    memset(s.names[0], 'A', LP_NAME_SIZE);
    CHECK(!lp_stats_is_valid(&s, &g));
}

static void coming_back_clears_or_records_the_reason_again(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 3, 40);
    lp_game_set_turn(&g, 2);
    lp_game_set_left(&g, 1, LP_LEAVE_CONCEDED);
    lp_game_set_left(&g, 2, LP_LEAVE_CONCEDED);
    lp_stats_update_out(&s, &g);
    lp_game_set_turn(&g, 5);
    lp_game_adjust(&g, 2, -40);
    lp_game_set_left(&g, 1, LP_LEAVE_NONE);
    lp_game_set_left(&g, 2, LP_LEAVE_NONE);
    lp_stats_update_out(&s, &g);
    CHECK(s.out_round[1] == 0);
    CHECK(s.out_reason[1] == LP_OUT_NONE);
    /* Still out on life after coming back: the reason is that, from now. */
    CHECK(s.out_reason[2] == LP_OUT_LIFE);
    CHECK(s.out_round[2] == 5);
}

static void the_winner_of_an_ended_game_can_be_fixed(void)
{
    lp_game_t g;
    lp_stats_t s;
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_settings_set_name(&settings, 0, "ANA");
    lp_settings_set_seat_name(&settings, 1, 0);
    start(&g, &s, 3, 20);
    lp_stats_tick(&s, &g, 5000);
    CHECK(!lp_stats_set_winner(&s, &g, 1)); /* still running */
    CHECK(lp_stats_end(&s, &g, &settings, 0));
    const uint32_t time = lp_stats_turn_ms(&s, &g, 0);
    const uint16_t turns = lp_stats_turns(&s, &g, 0);

    CHECK(lp_stats_set_winner(&s, &g, 2));
    CHECK(s.winner == 2);
    CHECK(s.ended);
    CHECK(strcmp(lp_stats_name(&s, 1), "ANA") == 0);
    CHECK(lp_stats_turn_ms(&s, &g, 0) == time);
    CHECK(lp_stats_turns(&s, &g, 0) == turns);
    CHECK(lp_stats_set_winner(&s, &g, 0)); /* and back */
    CHECK(s.winner == 0);

    CHECK(!lp_stats_set_winner(&s, &g, 0)); /* already the winner */
    CHECK(!lp_stats_set_winner(&s, &g, 3)); /* not in the game */
    CHECK(!lp_stats_set_winner(&s, &g, LP_NO_PLAYER));
    CHECK(!lp_stats_set_winner(NULL, &g, 1));
    CHECK(!lp_stats_set_winner(&s, NULL, 1));
    CHECK(s.winner == 0);
}

static void a_game_ended_without_a_winner_gets_none_later(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    CHECK(lp_stats_end(&s, &g, &k_settings, LP_NO_PLAYER));
    CHECK(!lp_stats_set_winner(&s, &g, 1));
    CHECK(s.winner == LP_NO_PLAYER);
}

static void an_undone_turn_goes_back_to_its_player(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, 5000);
    CHECK(lp_stats_end_turn(&s, &g));
    lp_game_end_turn(&g);
    lp_stats_tick(&s, &g, 2000);
    CHECK(lp_stats_turn_undone(&s, &g, 0, 5000, 0));
    CHECK(s.turns[0] == 0);
    CHECK(s.turn_ms[0] == 0);
    CHECK(s.longest_turn_ms[0] == 0);
    /* The turn handed back keeps its time plus the time since the pass. */
    CHECK(s.current_turn_ms == 7000);
    CHECK(s.game_ms == 7000);
}

static void an_undone_turn_never_goes_below_zero(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, 1000);
    CHECK(lp_stats_turn_undone(&s, &g, 1, 4000, 0));
    CHECK(s.turns[1] == 0);
    CHECK(s.turn_ms[1] == 0);
    CHECK(s.current_turn_ms == 5000);
    s.current_turn_ms = UINT32_MAX - 1;
    CHECK(lp_stats_turn_undone(&s, &g, 1, 10, 0));
    CHECK(s.current_turn_ms == UINT32_MAX);
}

static void bad_turn_undos_are_rejected(void)
{
    lp_game_t g;
    lp_stats_t s;
    start(&g, &s, 2, 20);
    lp_stats_tick(&s, &g, 3000);
    lp_stats_end_turn(&s, &g);
    lp_stats_t before = s;
    CHECK(!lp_stats_turn_undone(NULL, &g, 0, 3000, 0));
    CHECK(!lp_stats_turn_undone(&s, NULL, 0, 3000, 0));
    CHECK(!lp_stats_turn_undone(&s, &g, 2, 3000, 0));
    s.ended = true;
    CHECK(!lp_stats_turn_undone(&s, &g, 0, 3000, 0));
    s.ended = false;
    CHECK(memcmp(&s, &before, sizeof s) == 0);
}

int main(void)
{
    lp_settings_defaults(&k_settings);
    ending_keeps_the_seat_names();
    ending_needs_settings();
    only_seats_in_the_game_keep_names();
    corrupted_kept_names_are_invalid();
    life_and_poison_reasons_have_no_source();
    nothing_is_recorded_after_the_end();
    life_totals_saturate_and_take_any_delta();
    turn_counts_saturate();
    a_tie_for_the_longest_turn_goes_to_the_first_seat();
    end_turn_needs_a_started_game();
    reset_clears_everything();
    ticks_count_for_the_game_the_turn_and_the_monarch();
    ticks_saturate();
    ending_a_turn_closes_it_for_the_active_player();
    restart_turn_drops_its_time();
    life_changes_split_by_sign_and_track_the_lowest();
    an_undone_change_is_taken_back();
    going_out_records_round_reason_and_source();
    ending_the_game_closes_the_turn_and_freezes();
    a_game_can_end_without_a_winner();
    bad_winner_is_rejected();
    slowest_player_needs_some_time();
    clear_clocks_keeps_everything_else();
    corrupted_stats_are_invalid();
    leaving_records_its_reason();
    the_out_mask_has_one_bit_per_recorded_player();
    null_arguments_are_rejected();
    coming_back_clears_or_records_the_reason_again();
    the_winner_of_an_ended_game_can_be_fixed();
    a_game_ended_without_a_winner_gets_none_later();
    an_undone_turn_goes_back_to_its_player();
    an_undone_turn_never_goes_below_zero();
    bad_turn_undos_are_rejected();
    puts("stats tests passed");
    return 0;
}
