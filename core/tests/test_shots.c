#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/shots.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void reads_the_names_the_board_writes(void)
{
    CHECK(lp_shot_number("SHOT0001.BMP") == 1);
    CHECK(lp_shot_number("SHOT0042.BMP") == 42);
    CHECK(lp_shot_number("SHOT0000.BMP") == 0);
    CHECK(lp_shot_number("SHOT9999.BMP") == 9999);
}

static void refuses_any_other_name(void)
{
    CHECK(lp_shot_number(NULL) == -1);
    CHECK(lp_shot_number("") == -1);
    CHECK(lp_shot_number("shot0001.bmp") == -1);
    CHECK(lp_shot_number("SHOT0001.bmp") == -1);
    CHECK(lp_shot_number("SHOT001.BMP") == -1);
    CHECK(lp_shot_number("SHOT00001.BMP") == -1);
    CHECK(lp_shot_number("SHOT0001.BMP?t=1") == -1);
    CHECK(lp_shot_number("SHOT00a1.BMP") == -1);
    CHECK(lp_shot_number("SHOT-001.BMP") == -1);
    CHECK(lp_shot_number("SHOT 001.BMP") == -1);
    CHECK(lp_shot_number("SNAP0001.BMP") == -1);
    CHECK(lp_shot_number("SHOT0001.PNG") == -1);
    CHECK(lp_shot_number("../GAMES.CSV") == -1);
    CHECK(lp_shot_number("SHOT0001/BMP") == -1);
}

static void keeps_the_highest_in_descending_order(void)
{
    int numbers[4];
    size_t count = 0;
    const int added[] = {3, 9, 1, 7, 5, 2, 8};
    for (size_t i = 0; i < sizeof added / sizeof added[0]; i++) {
        count = lp_shots_keep(numbers, count, 4, added[i]);
    }
    CHECK(count == 4);
    CHECK(numbers[0] == 9 && numbers[1] == 8 && numbers[2] == 7 && numbers[3] == 5);
}

static void fills_up_to_the_room_it_has(void)
{
    int numbers[3] = {-7, -7, -7};
    CHECK(lp_shots_keep(numbers, 0, 3, 4) == 1);
    CHECK(numbers[0] == 4 && numbers[1] == -7);
    CHECK(lp_shots_keep(numbers, 1, 3, 6) == 2);
    CHECK(numbers[0] == 6 && numbers[1] == 4 && numbers[2] == -7);
}

static void leaves_out_a_number_below_a_full_list(void)
{
    int numbers[3] = {9, 8, 7};
    CHECK(lp_shots_keep(numbers, 3, 3, 2) == 3);
    CHECK(numbers[0] == 9 && numbers[1] == 8 && numbers[2] == 7);
    CHECK(lp_shots_keep(numbers, 3, 3, 10) == 3);
    CHECK(numbers[0] == 10 && numbers[1] == 9 && numbers[2] == 8);
}

static void replaces_the_last_of_a_full_list(void)
{
    int numbers[3] = {9, 8, 5};
    CHECK(lp_shots_keep(numbers, 3, 3, 6) == 3);
    CHECK(numbers[0] == 9 && numbers[1] == 8 && numbers[2] == 6);
}

static void adds_a_number_already_there_again(void)
{
    int numbers[3] = {5, 4, -7};
    CHECK(lp_shots_keep(numbers, 2, 3, 5) == 3);
    CHECK(numbers[0] == 5 && numbers[1] == 5 && numbers[2] == 4);
}

static void keeps_the_newest_hundred_of_many(void)
{
    static int numbers[LP_SHOTS_MAX];
    size_t count = 0;
    /* Unsorted, as a FAT folder lists them: 1..250 in a scrambled order. */
    for (int i = 0; i < 250; i++) {
        count = lp_shots_keep(numbers, count, LP_SHOTS_MAX, (i * 97) % 250 + 1);
    }
    CHECK(count == LP_SHOTS_MAX);
    for (size_t i = 0; i < LP_SHOTS_MAX; i++) {
        CHECK(numbers[i] == 250 - (int)i);
    }
}

static void ignores_what_it_cannot_keep(void)
{
    int numbers[2] = {5, 4};
    CHECK(lp_shots_keep(NULL, 0, 2, 1) == 0);
    CHECK(lp_shots_keep(numbers, 3, 2, 9) == 3);
    CHECK(lp_shots_keep(numbers, 0, 0, 9) == 0);
    CHECK(lp_shots_keep(numbers, 2, 2, -1) == 2);
    CHECK(numbers[0] == 5 && numbers[1] == 4);
}

int main(void)
{
    reads_the_names_the_board_writes();
    refuses_any_other_name();
    keeps_the_highest_in_descending_order();
    fills_up_to_the_room_it_has();
    leaves_out_a_number_below_a_full_list();
    replaces_the_last_of_a_full_list();
    adds_a_number_already_there_again();
    keeps_the_newest_hundred_of_many();
    ignores_what_it_cannot_keep();
    puts("shots: all tests passed");
    return 0;
}
