#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/history.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

typedef struct {
    lp_game_t game;
    lp_stats_t stats;
    lp_history_t history;
} table_t;

static void start(table_t *t, uint8_t players, int life)
{
    memset(t, 0xA5, sizeof *t);
    lp_game_init(&t->game, players, life);
    lp_stats_reset(&t->stats, &t->game);
    lp_history_clear(&t->history);
}

static void a_cleared_history_is_empty(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_history_entry(&t.history, 0) == NULL);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(!lp_history_undo(&t.history, &t.game, &t.stats));
}

static void a_life_change_is_applied_logged_and_counted(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, -3, false));
    CHECK(lp_game_life(&t.game, 1) == 17);
    CHECK(t.stats.life_lost[1] == 3);
    CHECK(t.stats.lowest_life[1] == 17);
    CHECK(lp_history_count(&t.history) == 1);
    const lp_change_t *c = lp_history_entry(&t.history, 0);
    CHECK(c != NULL);
    CHECK(c->kind == LP_CHANGE_LIFE);
    CHECK(c->player == 1);
    CHECK(c->life == -3);
    CHECK(c->counter == 0);
    CHECK(c->lowest == 20);
    CHECK(c->turn == 1);
    CHECK(c->flags == 0);
}

static void undo_restores_life_and_statistics(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, 2, false);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -5, false);
    CHECK(t.stats.lowest_life[0] == 17);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 0) == 22);
    CHECK(t.stats.life_lost[0] == 0);
    CHECK(t.stats.life_gained[0] == 2);
    CHECK(t.stats.lowest_life[0] == 20);
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 0) == 20);
    CHECK(t.stats.life_gained[0] == 0);
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(!lp_history_undo(&t.history, &t.game, &t.stats));
}

static void a_burst_merges_into_one_entry(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, true);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -5, true);
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_history_entry(&t.history, 0)->life == -7);
    CHECK(lp_history_entry(&t.history, 0)->lowest == 20);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 0) == 20);
    CHECK(t.stats.lowest_life[0] == 20);
    CHECK(t.stats.life_lost[0] == 0);
}

static void merging_needs_the_same_player_kind_direction_and_turn(void)
{
    table_t t;
    start(&t, 3, 40);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false);
    lp_history_life(&t.history, &t.game, &t.stats, 0, 1, true); /* other direction */
    CHECK(lp_history_count(&t.history) == 2);
    lp_history_life(&t.history, &t.game, &t.stats, 1, 1, true); /* other player */
    CHECK(lp_history_count(&t.history) == 3);
    lp_history_poison(&t.history, &t.game, &t.stats, 1, 1, true); /* other kind */
    CHECK(lp_history_count(&t.history) == 4);
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 0, 1, false, true);
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 2, 1, false, true); /* other source */
    CHECK(lp_history_count(&t.history) == 6);
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 2, 4, false, true);
    CHECK(lp_history_count(&t.history) == 6);
    CHECK(lp_history_entry(&t.history, 0)->counter == 5);
    for (int i = 0; i < 3; i++) {
        lp_game_end_turn(&t.game);
    }
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 2, 1, false, true); /* next turn */
    CHECK(lp_history_count(&t.history) == 7);
    CHECK(lp_history_entry(&t.history, 0)->turn == 2);
}

static void nothing_applied_is_not_logged(void)
{
    table_t t;
    start(&t, 2, LP_LIFE_MAX);
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 0, 1, false));
    CHECK(lp_history_poison(&t.history, &t.game, &t.stats, 0, -1, false));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(t.stats.life_gained[0] == 0);
}

static void clamped_changes_log_what_was_applied(void)
{
    table_t t;
    start(&t, 2, LP_LIFE_MAX - 2);
    lp_history_life(&t.history, &t.game, &t.stats, 0, 10, false);
    CHECK(lp_history_entry(&t.history, 0)->life == 2);
    lp_history_poison(&t.history, &t.game, &t.stats, 1, LP_COUNTER_MAX + 50, false);
    CHECK(lp_history_entry(&t.history, 0)->counter == LP_COUNTER_MAX);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_poison(&t.game, 1) == 0);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 0) == LP_LIFE_MAX - 2);
}

static void poison_is_logged_and_undone(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_poison(&t.history, &t.game, &t.stats, 1, 1, false);
    lp_history_poison(&t.history, &t.game, &t.stats, 1, 2, true);
    CHECK(lp_game_poison(&t.game, 1) == 3);
    CHECK(lp_history_count(&t.history) == 1);
    const lp_change_t *c = lp_history_entry(&t.history, 0);
    CHECK(c->kind == LP_CHANGE_POISON && c->counter == 3 && c->life == 0);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_poison(&t.game, 1) == 0);
}

static void commander_damage_that_lowers_life_is_one_entry(void)
{
    table_t t;
    start(&t, 4, 40);
    CHECK(lp_history_commander(&t.history, &t.game, &t.stats, 2, 0, 6, true, false));
    CHECK(lp_game_commander_damage(&t.game, 2, 0) == 6);
    CHECK(lp_game_life(&t.game, 2) == 34);
    CHECK(t.stats.life_lost[2] == 6);
    CHECK(lp_history_count(&t.history) == 1);
    const lp_change_t *c = lp_history_entry(&t.history, 0);
    CHECK(c->kind == LP_CHANGE_COMMANDER && c->player == 2 && c->source == 0);
    CHECK(c->counter == 6 && c->life == -6 && c->lowest == 40);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_commander_damage(&t.game, 2, 0) == 0);
    CHECK(lp_game_life(&t.game, 2) == 40);
    CHECK(t.stats.life_lost[2] == 0);
    CHECK(t.stats.lowest_life[2] == 40);
}

static void commander_damage_without_life_keeps_life(void)
{
    table_t t;
    start(&t, 2, 40);
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 0, 4, false, false);
    CHECK(lp_game_life(&t.game, 1) == 40);
    CHECK(lp_history_entry(&t.history, 0)->life == 0);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_commander_damage(&t.game, 1, 0) == 0);
}

static void the_oldest_change_is_dropped_when_full(void)
{
    table_t t;
    start(&t, 2, 40);
    for (int i = 0; i < LP_HISTORY_SIZE + 5; i++) {
        lp_history_life(&t.history, &t.game, &t.stats, (uint8_t)(i % 2), -1, false);
    }
    CHECK(lp_history_count(&t.history) == LP_HISTORY_SIZE);
    CHECK(lp_history_entry(&t.history, 0)->player == (LP_HISTORY_SIZE + 4) % 2);
    CHECK(lp_history_entry(&t.history, LP_HISTORY_SIZE - 1) != NULL);
    CHECK(lp_history_entry(&t.history, LP_HISTORY_SIZE) == NULL);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    int undone = 0;
    while (lp_history_undo(&t.history, &t.game, &t.stats)) {
        undone++;
    }
    CHECK(undone == LP_HISTORY_SIZE);
    /* The five dropped changes stay: 37 changes, 32 undone. */
    CHECK(lp_game_life(&t.game, 0) + lp_game_life(&t.game, 1) == 80 - 5);
}

static void drain_takes_from_each_opponent_and_gives_the_total(void)
{
    table_t t;
    start(&t, 4, 40);
    lp_history_life(&t.history, &t.game, &t.stats, 3, -39, false); /* 1 life left */
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 2));
    CHECK(lp_game_life(&t.game, 1) == 38);
    CHECK(lp_game_life(&t.game, 2) == 38);
    CHECK(lp_game_life(&t.game, 3) == -1);
    CHECK(lp_game_life(&t.game, 0) == 46);
    CHECK(t.stats.life_gained[0] == 6);
    /* Head, three opponents, the drainer. */
    CHECK(lp_history_count(&t.history) == 6);
    const lp_change_t *head = lp_history_entry(&t.history, 4);
    CHECK(head->kind == LP_CHANGE_GROUP && head->player == 0 && head->source == LP_GROUP_DRAIN && head->life == 2);
    CHECK(head->flags == 0);
    for (size_t i = 0; i < 4; i++) {
        CHECK(lp_history_entry(&t.history, i)->flags == LP_CHANGE_IN_GROUP);
    }
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_game_life(&t.game, 0) == 40);
    CHECK(lp_game_life(&t.game, 1) == 40);
    CHECK(lp_game_life(&t.game, 3) == 1);
    CHECK(t.stats.life_gained[0] == 0);
    CHECK(t.stats.lowest_life[3] == 1);
}

static void group_actions_skip_players_who_are_out(void)
{
    table_t t;
    start(&t, 4, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 2, -20, false); /* out */
    lp_history_poison(&t.history, &t.game, &t.stats, 3, LP_POISON_LETHAL, false);
    lp_game_keep_in(&t.game, 3); /* still in */
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_OPPONENTS_LOSE, 3));
    CHECK(lp_game_life(&t.game, 0) == 20);
    CHECK(lp_game_life(&t.game, 1) == 17);
    CHECK(lp_game_life(&t.game, 2) == 0);
    CHECK(lp_game_life(&t.game, 3) == 17);
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 1, LP_GROUP_ALL_GAIN, 4));
    CHECK(lp_game_life(&t.game, 0) == 24);
    CHECK(lp_game_life(&t.game, 1) == 21);
    CHECK(lp_game_life(&t.game, 2) == 0);
    CHECK(lp_game_life(&t.game, 3) == 21);
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 1, LP_GROUP_ALL_LOSE, 1));
    CHECK(lp_game_life(&t.game, 0) == 23 && lp_game_life(&t.game, 2) == 0);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 1) == 20 && lp_game_life(&t.game, 3) == 20);
}

static void a_group_that_changes_nothing_is_not_logged(void)
{
    table_t t;
    start(&t, 2, LP_LIFE_MAX);
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_ALL_GAIN, 5));
    CHECK(lp_history_count(&t.history) == 0);
}

static void a_group_never_merges(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_OPPONENTS_LOSE, 1);
    lp_history_life(&t.history, &t.game, &t.stats, 1, -1, true);
    CHECK(lp_history_count(&t.history) == 3);
    CHECK(lp_history_entry(&t.history, 0)->flags == 0);
}

static void a_group_whose_head_was_dropped_becomes_ordinary_changes(void)
{
    table_t t;
    start(&t, 4, 40);
    lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_ALL_LOSE, 1); /* head and 4 changes */
    for (int i = 0; i < LP_HISTORY_SIZE - 4; i++) {
        lp_history_life(&t.history, &t.game, &t.stats, 1, -1, false);
    }
    CHECK(lp_history_count(&t.history) == LP_HISTORY_SIZE);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    for (size_t i = LP_HISTORY_SIZE - 4; i < LP_HISTORY_SIZE; i++) {
        CHECK(lp_history_entry(&t.history, i)->flags == 0);
    }
    for (int i = 0; i < LP_HISTORY_SIZE - 4; i++) {
        CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    }
    /* Each change the group made is now undone on its own. */
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 3);
    while (lp_history_undo(&t.history, &t.game, &t.stats)) {
    }
    CHECK(lp_history_count(&t.history) == 0);
    for (uint8_t p = 0; p < 4; p++) {
        CHECK(lp_game_life(&t.game, p) == 40);
    }
}

static void bad_input_is_rejected(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(!lp_history_life(&t.history, &t.game, &t.stats, 2, -1, false));
    CHECK(!lp_history_life(NULL, &t.game, &t.stats, 0, -1, false));
    CHECK(!lp_history_life(&t.history, NULL, &t.stats, 0, -1, false));
    CHECK(!lp_history_life(&t.history, &t.game, NULL, 0, -1, false));
    CHECK(!lp_history_poison(&t.history, &t.game, &t.stats, 5, 1, false));
    CHECK(!lp_history_commander(&t.history, &t.game, &t.stats, 0, 0, 1, true, false));
    CHECK(!lp_history_commander(&t.history, &t.game, &t.stats, 0, 2, 1, true, false));
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 2, LP_GROUP_DRAIN, 1));
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_COUNT, 1));
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 0));
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, LP_GROUP_AMOUNT_MAX + 1));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_game_life(&t.game, 0) == 20 && lp_game_life(&t.game, 1) == 20);
    CHECK(lp_history_count(NULL) == 0);
    CHECK(lp_history_entry(NULL, 0) == NULL);
    CHECK(!lp_history_undo(NULL, &t.game, &t.stats));
    CHECK(!lp_history_is_valid(NULL, &t.game));
    lp_history_clear(NULL);

    lp_game_t blank;
    memset(&blank, 0, sizeof blank);
    CHECK(!lp_history_life(&t.history, &blank, &t.stats, 0, -1, false));
}

static void an_ended_game_refuses_changes_and_undo(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_history_life(&t.history, &t.game, &t.stats, 1, -20, false);
    CHECK(lp_stats_end(&t.stats, &t.game, &settings, 0));
    CHECK(!lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false));
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 1));
    CHECK(!lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_game_life(&t.game, 1) == 0);
}

static void clear_empties_the_log(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false);
    lp_history_clear(&t.history);
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_game_life(&t.game, 0) == 19);
}

static void undo_restores_a_player_kept_in(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 1, -22, false);
    CHECK(lp_game_keep_in(&t.game, 1));
    lp_history_life(&t.history, &t.game, &t.stats, 1, 5, false); /* back above 0: the kept bit clears */
    CHECK(lp_game_kept_in(&t.game, 1) == 0);
    CHECK(lp_history_entry(&t.history, 0)->kept == LP_OUT_MASK(LP_OUT_LIFE));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 1) == -2);
    CHECK(!lp_game_is_out(&t.game, 1));
    CHECK(lp_game_last_player(&t.game) == LP_NO_PLAYER);

    /* Poison and commander damage keep it too. */
    start(&t, 2, 40);
    lp_history_poison(&t.history, &t.game, &t.stats, 0, LP_POISON_LETHAL, false);
    lp_game_keep_in(&t.game, 0);
    lp_history_poison(&t.history, &t.game, &t.stats, 0, -1, false);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(!lp_game_is_out(&t.game, 0));
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 0, LP_COMMANDER_DAMAGE_LETHAL, false, false);
    lp_game_keep_in(&t.game, 1);
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 0, -2, false, false);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(!lp_game_is_out(&t.game, 1));
}

static void a_player_who_is_out_cannot_drain(void)
{
    table_t t;
    start(&t, 3, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -20, false);
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 2));
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_OPPONENTS_LOSE, 2));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_game_life(&t.game, 1) == 20);
    /* "Everyone" does not depend on who asked. */
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_ALL_LOSE, 2));
    CHECK(lp_game_life(&t.game, 1) == 18 && lp_game_life(&t.game, 0) == 0);
}

static void a_drainer_at_the_limit_gains_nothing(void)
{
    table_t t;
    start(&t, 3, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, LP_LIFE_MAX, false);
    CHECK(lp_game_life(&t.game, 0) == LP_LIFE_MAX);
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 3));
    CHECK(lp_history_count(&t.history) == 4); /* the life change, the head, two opponents */
    CHECK(lp_history_entry(&t.history, 0)->player == 2);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 1) == 20 && lp_game_life(&t.game, 2) == 20);
    CHECK(lp_history_count(&t.history) == 1);
}

static void merging_after_undo_and_after_a_group(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false);
    lp_history_life(&t.history, &t.game, &t.stats, 1, -1, false);
    lp_history_undo(&t.history, &t.game, &t.stats);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -2, true); /* joins player 0's entry again */
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_history_entry(&t.history, 0)->life == -3);

    lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_ALL_GAIN, 1);
    lp_history_undo(&t.history, &t.game, &t.stats);
    lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_OPPONENTS_LOSE, 1);
    /* The newest entry is a group change: nothing merges into it, nor into a head. */
    lp_history_life(&t.history, &t.game, &t.stats, 1, -1, true);
    CHECK(lp_history_count(&t.history) == 4);
}

static void more_bad_input_is_rejected(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false);
    CHECK(!lp_history_undo(&t.history, NULL, &t.stats));
    CHECK(!lp_history_undo(&t.history, &t.game, NULL));
    CHECK(!lp_history_group(&t.history, NULL, &t.stats, 0, LP_GROUP_DRAIN, 1));
    CHECK(!lp_history_group(&t.history, &t.game, NULL, 0, LP_GROUP_DRAIN, 1));
    CHECK(!lp_history_group(NULL, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 1));
    CHECK(!lp_history_is_valid(&t.history, NULL));
    CHECK(lp_history_count(&t.history) == 1);
    lp_stats_end(&t.stats, &t.game, &settings, 0);
    CHECK(!lp_history_poison(&t.history, &t.game, &t.stats, 0, 1, false));
    CHECK(!lp_history_commander(&t.history, &t.game, &t.stats, 0, 1, 1, true, false));
    CHECK(lp_game_poison(&t.game, 0) == 0 && lp_game_commander_damage(&t.game, 0, 1) == 0);
}

static void commander_casts_are_logged_and_undone(void)
{
    table_t t;
    start(&t, 2, 40);
    CHECK(lp_history_tax(&t.history, &t.game, &t.stats, 0, 1, false));
    CHECK(lp_history_tax(&t.history, &t.game, &t.stats, 0, 1, false));
    CHECK(lp_game_commander_tax(&t.game, 0) == 4);
    CHECK(lp_history_count(&t.history) == 2);
    const lp_change_t *c = lp_history_entry(&t.history, 0);
    CHECK(c->kind == LP_CHANGE_TAX && c->player == 0 && c->counter == 1 && c->life == 0 && c->source == 0);
    lp_history_tax(&t.history, &t.game, &t.stats, 0, 1, true); /* merges, as a counters sheet row does */
    CHECK(lp_history_count(&t.history) == 2);
    CHECK(lp_history_entry(&t.history, 0)->counter == 2);
    CHECK(lp_history_tax(&t.history, &t.game, &t.stats, 0, -3, false)); /* Reset */
    CHECK(lp_game_commander_casts(&t.game, 0) == 0);
    CHECK(lp_history_entry(&t.history, 0)->counter == -3);
    CHECK(lp_history_tax(&t.history, &t.game, &t.stats, 0, -1, false)); /* already 0: not logged */
    CHECK(lp_history_count(&t.history) == 3);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_commander_casts(&t.game, 0) == 3);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_commander_casts(&t.game, 0) == 1);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(!lp_history_tax(&t.history, &t.game, &t.stats, 2, 1, false));
    CHECK(!lp_history_tax(NULL, &t.game, &t.stats, 0, 1, false));
    CHECK(lp_history_tax(&t.history, &t.game, &t.stats, 0, INT_MAX, false));
    CHECK(lp_game_commander_casts(&t.game, 0) == LP_COMMANDER_CASTS_MAX);
    CHECK(lp_history_entry(&t.history, 0)->counter == LP_COMMANDER_CASTS_MAX - 1);
    lp_history_undo(&t.history, &t.game, &t.stats);

    /* A cast never merges into poison for the same player. */
    lp_history_poison(&t.history, &t.game, &t.stats, 0, 1, false);
    lp_history_tax(&t.history, &t.game, &t.stats, 0, 1, true);
    CHECK(lp_history_entry(&t.history, 0)->kind == LP_CHANGE_TAX);
    CHECK(lp_history_entry(&t.history, 1)->kind == LP_CHANGE_POISON);

    lp_history_t h = t.history;
    h.changes[0].source = 1; /* a cast has no source */
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[0].life = 2; /* a cast changes no life */
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[0].counter = LP_COMMANDER_CASTS_MAX + 1;
    CHECK(!lp_history_is_valid(&h, &t.game));

    lp_settings_t settings;
    lp_settings_defaults(&settings);
    lp_stats_end(&t.stats, &t.game, &settings, 0);
    CHECK(!lp_history_tax(&t.history, &t.game, &t.stats, 0, 1, false));
}

static void a_leave_is_logged_and_undone_with_the_monarch(void)
{
    table_t t;
    start(&t, 3, 40);
    lp_game_toggle_monarch(&t.game, 1);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 1, LP_LEAVE_CONCEDED));
    CHECK(lp_game_left(&t.game, 1) == LP_LEAVE_CONCEDED);
    CHECK(lp_game_monarch(&t.game) == 0);
    CHECK(lp_history_count(&t.history) == 1);
    const lp_change_t *c = lp_history_entry(&t.history, 0);
    CHECK(c->kind == LP_CHANGE_LEAVE);
    CHECK(c->player == 1);
    CHECK(c->counter == LP_LEAVE_CONCEDED);
    CHECK(c->source == LP_LEAVE_NONE);
    CHECK(c->life == 1);
    CHECK(c->turn == 1);
    CHECK(lp_history_is_valid(&t.history, &t.game));

    /* Coming back is a change of its own, logged with the Monarch at that moment. */
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 1, LP_LEAVE_NONE));
    CHECK(lp_history_count(&t.history) == 2);
    c = lp_history_entry(&t.history, 0);
    CHECK(c->counter == LP_LEAVE_NONE);
    CHECK(c->source == LP_LEAVE_CONCEDED);
    CHECK(c->life == 0);
    CHECK(lp_game_monarch(&t.game) == 0);

    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_left(&t.game, 1) == LP_LEAVE_CONCEDED);
    CHECK(lp_game_monarch(&t.game) == 0);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_left(&t.game, 1) == LP_LEAVE_NONE);
    CHECK(lp_game_monarch(&t.game) == 1);
}

static void a_leave_without_a_monarch_is_undone(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 0, LP_LEAVE_LOST));
    CHECK(lp_history_entry(&t.history, 0)->life == LP_NO_PLAYER);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_left(&t.game, 0) == LP_LEAVE_NONE);
    CHECK(lp_game_monarch(&t.game) == LP_NO_PLAYER);
}

static void bad_leaves_are_rejected(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(!lp_history_leave(&t.history, &t.game, &t.stats, 0, LP_LEAVE_NONE));
    CHECK(!lp_history_leave(&t.history, &t.game, &t.stats, 2, LP_LEAVE_CONCEDED));
    CHECK(!lp_history_leave(&t.history, &t.game, &t.stats, 0, LP_LEAVE_COUNT));
    CHECK(!lp_history_leave(NULL, &t.game, &t.stats, 0, LP_LEAVE_CONCEDED));
    CHECK(!lp_history_leave(&t.history, &t.game, NULL, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_history_count(&t.history) == 0);
    t.stats.ended = true;
    CHECK(!lp_history_leave(&t.history, &t.game, &t.stats, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_game_left(&t.game, 0) == LP_LEAVE_NONE);
}

static void corrupted_logs_are_invalid(void)
{
    table_t t;
    start(&t, 3, 40);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false);
    lp_history_commander(&t.history, &t.game, &t.stats, 1, 2, 3, true, false);
    lp_history_group(&t.history, &t.game, &t.stats, 2, LP_GROUP_DRAIN, 1);
    CHECK(lp_history_is_valid(&t.history, &t.game));

    lp_history_t h = t.history;
    h.count = LP_HISTORY_SIZE + 1;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.next = LP_HISTORY_SIZE;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].kind = LP_CHANGE_KIND_COUNT;
    CHECK(!lp_history_is_valid(&h, &t.game));

    table_t l;
    start(&l, 3, 40);
    lp_history_leave(&l.history, &l.game, &l.stats, 1, LP_LEAVE_CONCEDED);
    CHECK(lp_history_is_valid(&l.history, &l.game));
    h = l.history;
    h.changes[0].source = LP_LEAVE_CONCEDED;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].counter = LP_LEAVE_COUNT;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].source = LP_LEAVE_COUNT;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].life = 3;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].life = -1;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].life = -2;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].counter = -1;
    CHECK(!lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].life = 2;
    CHECK(lp_history_is_valid(&h, &l.game));
    h = l.history;
    h.changes[0].life = LP_NO_PLAYER;
    CHECK(lp_history_is_valid(&h, &l.game));
    /* A leave is never part of a group, even after an older entry. */
    lp_history_leave(&l.history, &l.game, &l.stats, 2, LP_LEAVE_LOST);
    h = l.history;
    CHECK(lp_history_is_valid(&h, &l.game));
    h.changes[1].flags = LP_CHANGE_IN_GROUP;
    CHECK(!lp_history_is_valid(&h, &l.game));

    h = t.history;
    h.changes[0].player = 3;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[1].source = 1; /* own commander */
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[2].source = LP_GROUP_COUNT;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].flags = 0x80;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[2].flags = LP_CHANGE_IN_GROUP; /* a head inside a group */
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[3].life = 1; /* entry 3 is a life change of the drain; a poison change with life: */
    h.changes[3].kind = LP_CHANGE_POISON;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].source = 1; /* a life change with a source */
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].lowest = LP_LIFE_MIN - 1;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].life = LP_LIFE_MAX - LP_LIFE_MIN + 1;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[1].counter = LP_COUNTER_MAX + 1;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].turn = 0;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[2].life = LP_GROUP_AMOUNT_MAX + 1; /* a group's amount */
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].kept = 0x80;
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[0].flags = LP_CHANGE_IN_GROUP; /* the oldest entry cannot be part of a group */
    CHECK(!lp_history_is_valid(&h, &t.game));

    /* Slots past the count are not checked. */
    h = t.history;
    h.changes[LP_HISTORY_SIZE - 1].kind = 0xFF;
    CHECK(lp_history_is_valid(&h, &t.game));
}

static void undoing_a_leave_moves_only_the_crown_it_passed_on(void)
{
    table_t t;
    start(&t, 4, 40);
    lp_game_toggle_monarch(&t.game, 0);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 2, LP_LEAVE_CONCEDED));
    lp_game_toggle_monarch(&t.game, 3); /* the picker, which is not logged */
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_left(&t.game, 2) == LP_LEAVE_NONE);
    CHECK(lp_game_monarch(&t.game) == 3);

    /* Coming back moved nothing, so undoing it moves nothing either. */
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 2, LP_LEAVE_LOST));
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 2, LP_LEAVE_NONE));
    lp_game_toggle_monarch(&t.game, 1);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_left(&t.game, 2) == LP_LEAVE_LOST);
    CHECK(lp_game_monarch(&t.game) == 1);

    /* A Monarch's leave gives the crown back to them, wherever it went since. */
    start(&t, 4, 40);
    lp_game_toggle_monarch(&t.game, 2);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 2, LP_LEAVE_CONCEDED));
    CHECK(lp_game_monarch(&t.game) == 0);
    lp_game_toggle_monarch(&t.game, 3);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_monarch(&t.game) == 2);
}

static void undoing_a_leave_keeps_the_turn(void)
{
    table_t t;
    start(&t, 3, 40);
    lp_game_end_turn(&t.game);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 1, LP_LEAVE_CONCEDED));
    const uint16_t turn = lp_game_turn(&t.game);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 1);
    CHECK(lp_game_turn(&t.game) == turn);
}

static void group_actions_skip_players_who_left(void)
{
    table_t t;
    start(&t, 3, 20);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 1, LP_LEAVE_CONCEDED));
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 0, LP_GROUP_DRAIN, 2));
    CHECK(lp_game_life(&t.game, 0) == 22);
    CHECK(lp_game_life(&t.game, 1) == 20);
    CHECK(lp_game_life(&t.game, 2) == 18);
    CHECK(!lp_history_group(&t.history, &t.game, &t.stats, 1, LP_GROUP_DRAIN, 2));
}

static void a_swap_exchanges_life_totals_in_one_undo(void)
{
    table_t t;
    start(&t, 4, 40);
    lp_history_life(&t.history, &t.game, &t.stats, 3, -28, false); /* 12 */
    CHECK(lp_history_swap(&t.history, &t.game, &t.stats, 3, 0));
    CHECK(lp_game_life(&t.game, 3) == 40 && lp_game_life(&t.game, 0) == 12);
    CHECK(lp_history_count(&t.history) == 4);
    const lp_change_t *head = lp_history_entry(&t.history, 2);
    CHECK(head->kind == LP_CHANGE_SWAP && head->player == 3 && head->source == 0);
    CHECK(head->life == 0 && head->counter == 0 && head->flags == 0);
    CHECK(lp_history_entry(&t.history, 1)->flags == LP_CHANGE_IN_GROUP);
    CHECK(lp_history_entry(&t.history, 0)->flags == LP_CHANGE_IN_GROUP);
    /* Exchanging life totals is a gain and a loss of the difference. */
    CHECK(t.stats.life_gained[3] == 28 && t.stats.life_lost[0] == 28);
    CHECK(t.stats.lowest_life[0] == 12);
    CHECK(lp_history_is_valid(&t.history, &t.game));

    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_game_life(&t.game, 3) == 12 && lp_game_life(&t.game, 0) == 40);
    CHECK(t.stats.life_gained[3] == 0 && t.stats.life_lost[0] == 0);
    CHECK(t.stats.lowest_life[0] == 40);
}

static void a_swap_of_equal_totals_changes_nothing(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_swap(&t.history, &t.game, &t.stats, 0, 1));
    CHECK(lp_history_count(&t.history) == 0);
}

static void a_swap_puts_a_player_out_and_undo_brings_them_back(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 1, -20, false); /* 0: out */
    CHECK(lp_game_keep_in(&t.game, 1));
    CHECK(lp_history_swap(&t.history, &t.game, &t.stats, 1, 0));
    CHECK(lp_game_is_out(&t.game, 0) && !lp_game_is_out(&t.game, 1));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 1) == 0 && !lp_game_is_out(&t.game, 1));
    CHECK(lp_game_kept_in(&t.game, 1) == LP_OUT_MASK(LP_OUT_LIFE));
}

static void bad_swaps_are_rejected(void)
{
    table_t t;
    start(&t, 3, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 2, -5, false);
    CHECK(!lp_history_swap(&t.history, &t.game, &t.stats, 0, 0));
    CHECK(!lp_history_swap(&t.history, &t.game, &t.stats, 0, 3));
    CHECK(!lp_history_swap(&t.history, &t.game, &t.stats, 3, 0));
    CHECK(!lp_history_swap(NULL, &t.game, &t.stats, 0, 2));
    CHECK(!lp_history_swap(&t.history, NULL, &t.stats, 0, 2));
    CHECK(!lp_history_swap(&t.history, &t.game, NULL, 0, 2));
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 1, LP_LEAVE_CONCEDED));
    CHECK(!lp_history_swap(&t.history, &t.game, &t.stats, 0, 1));
    CHECK(!lp_history_swap(&t.history, &t.game, &t.stats, 1, 2));
    CHECK(lp_history_count(&t.history) == 2);
    t.stats.ended = true;
    CHECK(!lp_history_swap(&t.history, &t.game, &t.stats, 0, 2));
    CHECK(lp_game_life(&t.game, 0) == 20 && lp_game_life(&t.game, 2) == 15);
}

static void a_swap_whose_head_was_dropped_becomes_ordinary_changes(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -3, false);
    lp_history_swap(&t.history, &t.game, &t.stats, 0, 1); /* head and 2 changes */
    for (int i = 0; i < LP_HISTORY_SIZE - 2; i++) {
        lp_history_life(&t.history, &t.game, &t.stats, 1, -1, false);
    }
    CHECK(lp_history_count(&t.history) == LP_HISTORY_SIZE);
    CHECK(lp_history_entry(&t.history, LP_HISTORY_SIZE - 1)->kind == LP_CHANGE_LIFE);
    CHECK(lp_history_entry(&t.history, LP_HISTORY_SIZE - 1)->flags == 0);
    CHECK(lp_history_entry(&t.history, LP_HISTORY_SIZE - 2)->flags == 0);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    for (int i = 0; i < LP_HISTORY_SIZE - 2; i++) {
        CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    }
    /* Each change the swap made is now undone on its own: the other player's first. */
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_game_life(&t.game, 0) == 20 && lp_game_life(&t.game, 1) == 20);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_game_life(&t.game, 0) == 17 && lp_game_life(&t.game, 1) == 20);
}

static void a_change_after_a_swap_never_merges_into_it(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -5, false);
    CHECK(lp_history_swap(&t.history, &t.game, &t.stats, 0, 1)); /* player 1 loses 5 */
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, -1, true));
    CHECK(lp_history_count(&t.history) == 5);
    CHECK(lp_history_entry(&t.history, 0)->life == -1 && lp_history_entry(&t.history, 0)->flags == 0);
    CHECK(lp_history_entry(&t.history, 1)->life == -5);
}

static void a_swap_at_the_life_limits_is_exact(void)
{
    table_t t;
    start(&t, 2, 0);
    lp_history_life(&t.history, &t.game, &t.stats, 0, LP_LIFE_MAX, false);
    lp_history_life(&t.history, &t.game, &t.stats, 1, LP_LIFE_MIN, false);
    CHECK(lp_game_keep_in(&t.game, 1));
    CHECK(lp_history_swap(&t.history, &t.game, &t.stats, 0, 1));
    CHECK(lp_game_life(&t.game, 0) == LP_LIFE_MIN && lp_game_life(&t.game, 1) == LP_LIFE_MAX);
    CHECK(lp_history_entry(&t.history, 1)->life == LP_LIFE_MIN - LP_LIFE_MAX);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 0) == LP_LIFE_MAX && lp_game_life(&t.game, 1) == LP_LIFE_MIN);
}

static void corrupted_swaps_are_invalid(void)
{
    table_t t;
    start(&t, 3, 20);
    lp_history_life(&t.history, &t.game, &t.stats, 0, -3, false);
    lp_history_swap(&t.history, &t.game, &t.stats, 0, 2);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    const size_t head = (size_t)(t.history.next + LP_HISTORY_SIZE - 3) % LP_HISTORY_SIZE;
    CHECK(t.history.changes[head].kind == LP_CHANGE_SWAP);
    lp_history_t h = t.history;
    h.changes[head].source = 0; /* with oneself */
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[head].source = 3; /* not a player */
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[head].life = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[head].counter = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[head].flags = LP_CHANGE_IN_GROUP;
    CHECK(!lp_history_is_valid(&h, &t.game));
}

/* The slot in the ring of the entry `index` places back from the newest. */
static size_t slot(const table_t *t, size_t index)
{
    return (size_t)(lp_history_entry(&t->history, index) - t->history.changes);
}

static void end_turn_is_logged_and_undone(void)
{
    table_t t;
    start(&t, 3, 20);
    lp_stats_tick(&t.stats, &t.game, 4000);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 1);
    CHECK(t.stats.turns[0] == 1);
    CHECK(t.stats.turn_ms[0] == 4000);
    CHECK(t.stats.current_turn_ms == 0);
    const lp_change_t *e = lp_history_entry(&t.history, 0);
    CHECK(e != NULL && e->kind == LP_CHANGE_TURN);
    CHECK(e->player == 0 && e->source == 1 && e->turn == 1);
    CHECK(e->life == 0 && e->counter == 0 && e->flags == 0);
    CHECK(e->turn_ms == 4000 && e->longest_ms == 0);
    CHECK(lp_history_is_valid(&t.history, &t.game));

    lp_stats_tick(&t.stats, &t.game, 1000);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_game_active(&t.game) == 0);
    CHECK(lp_game_turn(&t.game) == 1);
    CHECK(t.stats.turns[0] == 0);
    CHECK(t.stats.turn_ms[0] == 0);
    CHECK(t.stats.longest_turn_ms[0] == 0);
    CHECK(t.stats.current_turn_ms == 5000);
}

static void undoing_a_pass_that_began_a_round_takes_the_round_back(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_turn(&t.game) == 2);
    CHECK(lp_history_entry(&t.history, 0)->life == 1);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 1);
    CHECK(lp_game_turn(&t.game) == 1);

    /* A Turn - / + correction made after the pass stays: only what the pass added goes back. */
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_set_turn(&t.game, 5));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 1);
    CHECK(lp_game_turn(&t.game) == 4);
}

static void undoing_a_pass_restores_the_longest_turn(void)
{
    table_t t;
    start(&t, 2, 20);
    lp_stats_tick(&t.stats, &t.game, 3000);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    lp_stats_tick(&t.stats, &t.game, 1);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    lp_stats_tick(&t.stats, &t.game, 8000);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(t.stats.longest_turn_ms[0] == 8000);
    CHECK(lp_history_entry(&t.history, 0)->longest_ms == 3000);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(t.stats.longest_turn_ms[0] == 3000);
    CHECK(t.stats.turn_ms[0] == 3000);
    CHECK(t.stats.turns[0] == 1);
    CHECK(t.stats.current_turn_ms == 8000);
    CHECK(lp_stats_longest_turn_ms(&t.stats, &t.game, 0) == 8000);
}

static void an_extra_turn_is_logged_used_and_given_back(void)
{
    table_t t;
    start(&t, 3, 20);
    CHECK(!lp_history_extra_turn(&t.history, &t.game, &t.stats, 1));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    const lp_change_t *e = lp_history_entry(&t.history, 0);
    CHECK(e->kind == LP_CHANGE_EXTRA_TURN && e->player == 0 && e->source == 0 && e->life == 0 && e->counter == 0);
    CHECK(lp_game_extra_turns(&t.game) == 1);
    CHECK(lp_history_is_valid(&t.history, &t.game));

    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 0);
    CHECK(lp_game_extra_turns(&t.game) == 0);
    e = lp_history_entry(&t.history, 0);
    CHECK(e->player == 0 && e->source == 0 && e->counter == 1 && e->life == 0);
    CHECK(lp_history_is_valid(&t.history, &t.game));

    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 0);
    CHECK(lp_game_extra_turns(&t.game) == 1);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_extra_turns(&t.game) == 0);
    CHECK(lp_history_count(&t.history) == 0);
}

static void undoing_a_pass_gives_back_dropped_extra_turns(void)
{
    table_t t;
    start(&t, 3, 20);
    CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 0, LP_LEAVE_CONCEDED));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 1);
    CHECK(lp_game_extra_turns(&t.game) == 0);
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_active(&t.game) == 0);
    CHECK(lp_game_extra_turns(&t.game) == 2);
}

static void a_change_after_end_turn_never_merges_into_it(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, -1, false));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, -1, true));
    CHECK(lp_history_count(&t.history) == 3);
    CHECK(lp_history_entry(&t.history, 0)->life == -1);
    CHECK(lp_history_entry(&t.history, 2)->life == -1);
}

static void a_new_first_player_forgets_the_turns_and_keeps_the_rest(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 0, -2, false));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, -3, false));
    CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, 1));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_set_first_player(&t.history, &t.game, 1));
    CHECK(lp_game_turn(&t.game) == 1);
    CHECK(lp_history_count(&t.history) == 2);
    CHECK(lp_history_entry(&t.history, 0)->player == 1 && lp_history_entry(&t.history, 0)->life == -3);
    CHECK(lp_history_entry(&t.history, 1)->player == 0 && lp_history_entry(&t.history, 1)->life == -2);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_life(&t.game, 0) == 20 && lp_game_life(&t.game, 1) == 20);
    CHECK(lp_game_active(&t.game) == 1);
    CHECK(!lp_history_set_first_player(NULL, &t.game, 0));
    CHECK(!lp_history_set_first_player(&t.history, NULL, 0));
    CHECK(!lp_history_set_first_player(&t.history, &t.game, 2));
    CHECK(lp_game_active(&t.game) == 1);
}

static void a_new_first_player_forgets_turns_across_the_ring(void)
{
    table_t t;
    start(&t, 2, 20);
    /* More entries than the ring holds, so it wraps: life changes of -1..-30 with an End turn after each. */
    for (int i = 1; i <= 30; i++) {
        CHECK(lp_history_life(&t.history, &t.game, &t.stats, 0, -i, false));
        CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    }
    CHECK(lp_history_count(&t.history) == LP_HISTORY_SIZE);
    CHECK(lp_history_set_first_player(&t.history, &t.game, 0));
    CHECK(lp_history_count(&t.history) == LP_HISTORY_SIZE / 2);
    for (size_t i = 0; i < LP_HISTORY_SIZE / 2; i++) {
        const lp_change_t *e = lp_history_entry(&t.history, i);
        CHECK(e->kind == LP_CHANGE_LIFE && e->life == -(int)(30 - i));
    }
    CHECK(lp_history_is_valid(&t.history, &t.game));
    /* New entries go after the kept ones. */
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, 5, false));
    CHECK(lp_history_entry(&t.history, 0)->life == 5);
    CHECK(lp_history_entry(&t.history, 1)->life == -30);
}

static void bad_turn_changes_are_rejected(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(!lp_history_end_turn(NULL, &t.game, &t.stats));
    CHECK(!lp_history_end_turn(&t.history, NULL, &t.stats));
    CHECK(!lp_history_end_turn(&t.history, &t.game, NULL));
    CHECK(!lp_history_extra_turn(NULL, &t.game, &t.stats, 0));
    CHECK(!lp_history_extra_turn(&t.history, NULL, &t.stats, 0));
    CHECK(!lp_history_extra_turn(&t.history, &t.game, NULL, 0));
    CHECK(!lp_history_extra_turn(&t.history, &t.game, &t.stats, 2));
    for (int i = 0; i < LP_EXTRA_TURNS_MAX; i++) {
        CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    }
    CHECK(!lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    CHECK(lp_history_count(&t.history) == LP_EXTRA_TURNS_MAX);

    lp_game_t never;
    memset(&never, 0, sizeof never);
    CHECK(!lp_history_end_turn(&t.history, &never, &t.stats));

    t.stats.ended = true;
    CHECK(!lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(!lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    CHECK(lp_game_active(&t.game) == 0);
    CHECK(lp_history_count(&t.history) == LP_EXTRA_TURNS_MAX);
}

static void corrupted_turn_entries_are_invalid(void)
{
    table_t t;
    start(&t, 3, 20);
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 0, -1, false));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, 1));
    CHECK(lp_history_is_valid(&t.history, &t.game));
    const size_t extra = slot(&t, 0), turn = slot(&t, 1), life = slot(&t, 2);

    lp_history_t h = t.history;
    h.changes[turn].source = 3;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].player = 3;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].life = 2;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].life = -1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].counter = LP_EXTRA_TURNS_MAX + 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].counter = -1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].lowest = 5;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].flags = LP_CHANGE_IN_GROUP;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[turn].kept = LP_OUT_MASK(LP_OUT_LIFE);
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[extra].source = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[extra].life = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[extra].counter = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[extra].turn_ms = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[extra].kept = LP_OUT_MASK(LP_OUT_LIFE);
    CHECK(!lp_history_is_valid(&h, &t.game));

    h = t.history;
    h.changes[life].turn_ms = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
    h = t.history;
    h.changes[life].longest_ms = 1;
    CHECK(!lp_history_is_valid(&h, &t.game));
}

static void undoing_a_pass_never_takes_the_turn_below_one(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_turn(&t.game) == 2);
    CHECK(lp_game_set_turn(&t.game, 1));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_turn(&t.game) == 1);
    CHECK(lp_game_active(&t.game) == 1);
}

static void a_pass_at_the_last_turn_number_is_undone_there(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_game_set_turn(&t.game, LP_TURN_MAX));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_game_turn(&t.game) == LP_TURN_MAX);
    CHECK(lp_history_entry(&t.history, 0)->life == 0);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_game_turn(&t.game) == LP_TURN_MAX);
    CHECK(lp_game_active(&t.game) == 1);
}

static void a_new_first_player_keeps_groups_whole(void)
{
    table_t t;
    start(&t, 3, 20);
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_group(&t.history, &t.game, &t.stats, 1, LP_GROUP_DRAIN, 2));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    CHECK(lp_history_swap(&t.history, &t.game, &t.stats, 0, 1));
    CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    const uint8_t before = lp_history_count(&t.history);
    CHECK(lp_history_set_first_player(&t.history, &t.game, 2));
    /* The oldest entry was an End turn: the drain's head is the oldest now. */
    CHECK(lp_history_count(&t.history) == before - 3);
    CHECK(lp_history_entry(&t.history, lp_history_count(&t.history) - 1u)->kind == LP_CHANGE_GROUP);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_undo(&t.history, &t.game, &t.stats));
    CHECK(lp_history_count(&t.history) == 0);
    for (uint8_t p = 0; p < 3; p++) {
        CHECK(lp_game_life(&t.game, p) == 20);
    }
}

static void a_new_first_player_on_turns_only_empties_the_log(void)
{
    table_t t;
    start(&t, 2, 20);
    CHECK(lp_history_set_first_player(&t.history, &t.game, 1));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    for (int i = 0; i < 3; i++) {
        CHECK(lp_history_end_turn(&t.history, &t.game, &t.stats));
    }
    CHECK(lp_history_extra_turn(&t.history, &t.game, &t.stats, lp_game_active(&t.game)));
    CHECK(lp_history_set_first_player(&t.history, &t.game, 0));
    CHECK(lp_history_count(&t.history) == 0);
    CHECK(lp_game_extra_turns(&t.game) == 0);
    CHECK(lp_history_is_valid(&t.history, &t.game));
    CHECK(lp_history_life(&t.history, &t.game, &t.stats, 1, -2, false));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_history_entry(&t.history, 0)->life == -2);
    CHECK(lp_history_is_valid(&t.history, &t.game));
}

static void an_active_player_who_is_out_queues_no_extra_turn(void)
{
    table_t t;
    start(&t, 3, 20);
    CHECK(lp_history_leave(&t.history, &t.game, &t.stats, 0, LP_LEAVE_CONCEDED));
    CHECK(!lp_history_extra_turn(&t.history, &t.game, &t.stats, 0));
    CHECK(lp_history_count(&t.history) == 1);
    CHECK(lp_game_extra_turns(&t.game) == 0);
}

int main(void)
{
    a_cleared_history_is_empty();
    a_life_change_is_applied_logged_and_counted();
    undo_restores_life_and_statistics();
    a_burst_merges_into_one_entry();
    merging_needs_the_same_player_kind_direction_and_turn();
    nothing_applied_is_not_logged();
    clamped_changes_log_what_was_applied();
    poison_is_logged_and_undone();
    commander_damage_that_lowers_life_is_one_entry();
    commander_damage_without_life_keeps_life();
    the_oldest_change_is_dropped_when_full();
    drain_takes_from_each_opponent_and_gives_the_total();
    group_actions_skip_players_who_are_out();
    a_group_that_changes_nothing_is_not_logged();
    a_group_never_merges();
    a_group_whose_head_was_dropped_becomes_ordinary_changes();
    bad_input_is_rejected();
    an_ended_game_refuses_changes_and_undo();
    clear_empties_the_log();
    undo_restores_a_player_kept_in();
    a_player_who_is_out_cannot_drain();
    a_drainer_at_the_limit_gains_nothing();
    merging_after_undo_and_after_a_group();
    more_bad_input_is_rejected();
    commander_casts_are_logged_and_undone();
    a_leave_is_logged_and_undone_with_the_monarch();
    a_leave_without_a_monarch_is_undone();
    bad_leaves_are_rejected();
    corrupted_logs_are_invalid();
    undoing_a_leave_moves_only_the_crown_it_passed_on();
    undoing_a_leave_keeps_the_turn();
    group_actions_skip_players_who_left();
    a_swap_exchanges_life_totals_in_one_undo();
    a_swap_of_equal_totals_changes_nothing();
    a_swap_puts_a_player_out_and_undo_brings_them_back();
    bad_swaps_are_rejected();
    a_swap_whose_head_was_dropped_becomes_ordinary_changes();
    corrupted_swaps_are_invalid();
    a_change_after_a_swap_never_merges_into_it();
    a_swap_at_the_life_limits_is_exact();
    end_turn_is_logged_and_undone();
    undoing_a_pass_that_began_a_round_takes_the_round_back();
    undoing_a_pass_restores_the_longest_turn();
    an_extra_turn_is_logged_used_and_given_back();
    undoing_a_pass_gives_back_dropped_extra_turns();
    a_change_after_end_turn_never_merges_into_it();
    a_new_first_player_forgets_the_turns_and_keeps_the_rest();
    a_new_first_player_forgets_turns_across_the_ring();
    bad_turn_changes_are_rejected();
    corrupted_turn_entries_are_invalid();
    undoing_a_pass_never_takes_the_turn_below_one();
    a_pass_at_the_last_turn_number_is_undone_there();
    a_new_first_player_keeps_groups_whole();
    a_new_first_player_on_turns_only_empties_the_log();
    an_active_player_who_is_out_queues_no_extra_turn();
    puts("history tests passed");
    return 0;
}
