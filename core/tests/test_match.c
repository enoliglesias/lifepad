#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/match.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void a_new_match_starts_at_zero(void)
{
    lp_match_t m;
    memset(&m, 0xA5, sizeof m);
    lp_match_start(&m, true);
    CHECK(lp_match_on(&m));
    CHECK(lp_match_wins(&m, 0) == 0);
    CHECK(lp_match_wins(&m, 1) == 0);
    CHECK(lp_match_played(&m) == 0);
    CHECK(lp_match_game(&m) == 1);
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
    CHECK(lp_match_is_valid(&m));
}

static void without_a_match_nothing_counts(void)
{
    lp_match_t m;
    memset(&m, 0xA5, sizeof m);
    lp_match_start(&m, false);
    CHECK(!lp_match_on(&m));
    CHECK(!lp_match_record_win(&m, 0));
    CHECK(!lp_match_set_wins(&m, 1, 1));
    CHECK(lp_match_wins(&m, 0) == 0);
    CHECK(lp_match_played(&m) == 0);
    CHECK(lp_match_game(&m) == 0);
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
    CHECK(lp_match_is_valid(&m));
}

static void the_first_to_two_wins_takes_the_match(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    CHECK(lp_match_record_win(&m, 0));
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
    CHECK(lp_match_game(&m) == 2);
    CHECK(lp_match_record_win(&m, 1));
    CHECK(lp_match_played(&m) == 2);
    CHECK(lp_match_game(&m) == LP_MATCH_GAMES);
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
    CHECK(lp_match_record_win(&m, 1));
    CHECK(lp_match_wins(&m, 1) == 2);
    CHECK(lp_match_winner(&m) == 1);
    CHECK(lp_match_played(&m) == 3);
    CHECK(lp_match_game(&m) == LP_MATCH_GAMES);

    /* A decided match takes no more wins. */
    CHECK(!lp_match_record_win(&m, 0));
    CHECK(!lp_match_record_win(&m, 1));
    CHECK(lp_match_wins(&m, 0) == 1 && lp_match_wins(&m, 1) == 2);
}

static void starting_again_clears_the_score(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    lp_match_record_win(&m, 0);
    lp_match_record_win(&m, 0);
    lp_match_start(&m, true);
    CHECK(lp_match_wins(&m, 0) == 0);
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
    lp_match_record_win(&m, 1);
    lp_match_start(&m, false);
    CHECK(lp_match_wins(&m, 1) == 0);
}

static void wins_can_be_fixed_by_hand(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    CHECK(lp_match_set_wins(&m, 1, 1));
    CHECK(lp_match_wins(&m, 1) == 1);
    CHECK(lp_match_set_wins(&m, 1, 1));
    CHECK(lp_match_set_wins(&m, 1, 0));
    CHECK(lp_match_wins(&m, 1) == 0);

    /* Only a game played to its end decides the match. */
    CHECK(!lp_match_set_wins(&m, 0, LP_MATCH_WINS));
    CHECK(lp_match_wins(&m, 0) == 0);
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
}

static void taking_back_a_deciding_win_reopens_the_match(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    lp_match_record_win(&m, 0);
    lp_match_record_win(&m, 0);
    CHECK(lp_match_winner(&m) == 0);
    CHECK(lp_match_set_wins(&m, 0, 1));
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
    CHECK(lp_match_record_win(&m, 1));
    CHECK(lp_match_wins(&m, 1) == 1);
}

static void the_opponent_is_the_other_seat(void)
{
    CHECK(lp_match_opponent(0) == 1);
    CHECK(lp_match_opponent(1) == 0);
    CHECK(lp_match_opponent(2) == LP_NO_PLAYER);
    CHECK(lp_match_opponent(LP_NO_PLAYER) == LP_NO_PLAYER);
}

static void bad_input_is_rejected(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    CHECK(!lp_match_record_win(&m, 2));
    CHECK(!lp_match_record_win(&m, LP_NO_PLAYER));
    CHECK(!lp_match_set_wins(&m, 2, 1));
    CHECK(!lp_match_set_wins(&m, 0, LP_MATCH_WINS + 1));
    CHECK(lp_match_wins(&m, 2) == 0);
    CHECK(lp_match_played(&m) == 0);

    CHECK(!lp_match_on(NULL));
    CHECK(lp_match_wins(NULL, 0) == 0);
    CHECK(!lp_match_record_win(NULL, 0));
    CHECK(!lp_match_set_wins(NULL, 0, 1));
    CHECK(lp_match_winner(NULL) == LP_NO_PLAYER);
    CHECK(lp_match_played(NULL) == 0);
    CHECK(lp_match_game(NULL) == 0);
    CHECK(!lp_match_is_valid(NULL));
    lp_match_start(NULL, true);
}

static void corrupted_matches_are_invalid(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    lp_match_record_win(&m, 0);
    CHECK(lp_match_is_valid(&m));

    lp_match_t bad = m;
    const unsigned char two = 2;
    memcpy(&bad.on, &two, 1);
    CHECK(!lp_match_is_valid(&bad));

    bad = m;
    bad.wins[1] = LP_MATCH_WINS + 1;
    CHECK(!lp_match_is_valid(&bad));

    bad = m;
    bad.wins[0] = LP_MATCH_WINS;
    bad.wins[1] = LP_MATCH_WINS;
    CHECK(!lp_match_is_valid(&bad));

    lp_match_start(&bad, false);
    bad.wins[0] = 1;
    CHECK(!lp_match_is_valid(&bad));
}

static void a_win_moves_to_the_real_winner(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    lp_match_record_win(&m, 1);
    lp_match_record_win(&m, 0);
    lp_match_record_win(&m, 0);
    CHECK(lp_match_winner(&m) == 0);

    /* The deciding game was player 1's: 2-1 for player 1. */
    CHECK(lp_match_move_win(&m, 0, 1));
    CHECK(lp_match_wins(&m, 0) == 1 && lp_match_wins(&m, 1) == 2);
    CHECK(lp_match_winner(&m) == 1);
    CHECK(lp_match_move_win(&m, 1, 0));
    CHECK(lp_match_winner(&m) == 0);

    /* Taking the deciding win from the only winner reopens the match. */
    lp_match_start(&m, true);
    lp_match_record_win(&m, 0);
    lp_match_record_win(&m, 0);
    CHECK(lp_match_move_win(&m, 0, 1));
    CHECK(lp_match_wins(&m, 0) == 1 && lp_match_wins(&m, 1) == 1);
    CHECK(lp_match_winner(&m) == LP_NO_PLAYER);
}

static void bad_moves_are_rejected(void)
{
    lp_match_t m;
    lp_match_start(&m, true);
    CHECK(!lp_match_move_win(&m, 0, 1)); /* no win to move */
    CHECK(lp_match_wins(&m, 0) == 0 && lp_match_wins(&m, 1) == 0);
    lp_match_record_win(&m, 0);
    CHECK(!lp_match_move_win(&m, 0, 0));
    CHECK(!lp_match_move_win(&m, 0, 2));
    CHECK(!lp_match_move_win(&m, LP_NO_PLAYER, 1));
    CHECK(!lp_match_move_win(NULL, 0, 1));
    CHECK(lp_match_wins(&m, 0) == 1 && lp_match_wins(&m, 1) == 0);
    lp_match_record_win(&m, 1);
    lp_match_record_win(&m, 1);
    CHECK(!lp_match_move_win(&m, 0, 1)); /* player 1 already won the match */
    CHECK(lp_match_wins(&m, 0) == 1 && lp_match_wins(&m, 1) == 2);
    lp_match_start(&m, false);
    CHECK(!lp_match_move_win(&m, 0, 1));
}

int main(void)
{
    a_new_match_starts_at_zero();
    without_a_match_nothing_counts();
    the_first_to_two_wins_takes_the_match();
    starting_again_clears_the_score();
    wins_can_be_fixed_by_hand();
    taking_back_a_deciding_win_reopens_the_match();
    the_opponent_is_the_other_seat();
    bad_input_is_rejected();
    corrupted_matches_are_invalid();
    a_win_moves_to_the_real_winner();
    bad_moves_are_rejected();
    puts("match tests passed");
    return 0;
}
