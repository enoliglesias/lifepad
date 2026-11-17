#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "lifepad/dice.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void same_seed_gives_same_sequence(void)
{
    lp_rng_t a, b;
    lp_rng_seed(&a, 1234);
    lp_rng_seed(&b, 1234);
    for (int i = 0; i < 100; i++) {
        CHECK(lp_rng_below(&a, 1000) == lp_rng_below(&b, 1000));
    }
}

static void zero_seed_still_produces_values(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 0);
    bool varied = false;
    const uint32_t first = lp_rng_below(&r, 1000000);
    for (int i = 0; i < 10; i++) {
        varied |= lp_rng_below(&r, 1000000) != first;
    }
    CHECK(varied);
}

static void below_stays_in_range_and_covers_it(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 42);
    int seen[7] = {0};
    for (int i = 0; i < 7000; i++) {
        const uint32_t v = lp_rng_below(&r, 7);
        CHECK(v < 7);
        seen[v]++;
    }
    for (int v = 0; v < 7; v++) {
        CHECK(seen[v] > 800 && seen[v] < 1200);
    }
    CHECK(lp_rng_below(&r, 0) == 0);
    CHECK(lp_rng_below(&r, 1) == 0);
}

static void only_standard_dice_are_valid(void)
{
    const uint8_t valid[] = {4, 6, 8, 10, 12, 20};
    for (size_t i = 0; i < sizeof valid; i++) {
        CHECK(lp_dice_is_valid(valid[i]));
    }
    CHECK(!lp_dice_is_valid(0));
    CHECK(!lp_dice_is_valid(5));
    CHECK(!lp_dice_is_valid(100));
}

static void roll_fills_values_within_the_die(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 7);
    uint8_t out[LP_DICE_MAX];
    bool seen[21] = {false};
    for (int i = 0; i < 2000; i++) {
        CHECK(lp_dice_roll(&r, 20, LP_DICE_MAX, out));
        for (int d = 0; d < LP_DICE_MAX; d++) {
            CHECK(out[d] >= 1 && out[d] <= 20);
            seen[out[d]] = true;
        }
    }
    for (int v = 1; v <= 20; v++) {
        CHECK(seen[v]);
    }
}

static void invalid_roll_leaves_output_untouched(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 7);
    uint8_t out[LP_DICE_MAX] = {9, 9, 9, 9, 9};
    CHECK(!lp_dice_roll(&r, 7, 1, out));
    CHECK(!lp_dice_roll(&r, 6, 0, out));
    CHECK(!lp_dice_roll(&r, 6, LP_DICE_MAX + 1, out));
    CHECK(!lp_dice_roll(NULL, 6, 1, out));
    CHECK(!lp_dice_roll(&r, 6, 1, NULL));
    for (int d = 0; d < LP_DICE_MAX; d++) {
        CHECK(out[d] == 9);
    }
}

static void coin_lands_on_both_sides(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 99);
    int heads = 0;
    for (int i = 0; i < 1000; i++) {
        heads += lp_coin_flip(&r) ? 1 : 0;
    }
    CHECK(heads > 400 && heads < 600);
}

static void unseeded_generator_still_varies(void)
{
    lp_rng_t r = {0};
    bool varied = false;
    const uint32_t first = lp_rng_below(&r, 1000000);
    for (int i = 0; i < 10; i++) {
        varied |= lp_rng_below(&r, 1000000) != first;
    }
    CHECK(varied);
}

static void large_bounds_stay_in_range(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 5);
    for (int i = 0; i < 1000; i++) {
        CHECK(lp_rng_below(&r, 0x80000001u) < 0x80000001u);
        CHECK(lp_rng_below(&r, UINT32_MAX) < UINT32_MAX);
    }
}

static void roll_leaves_unused_slots_untouched(void)
{
    lp_rng_t r;
    lp_rng_seed(&r, 11);
    uint8_t out[LP_DICE_MAX] = {0, 0, 77, 77, 77};
    CHECK(lp_dice_roll(&r, 6, 2, out));
    CHECK(out[0] >= 1 && out[0] <= 6);
    CHECK(out[1] >= 1 && out[1] <= 6);
    CHECK(out[2] == 77 && out[3] == 77 && out[4] == 77);
}

static void null_generator_is_harmless(void)
{
    lp_rng_seed(NULL, 1);
    CHECK(lp_rng_below(NULL, 6) == 0);
    CHECK(!lp_coin_flip(NULL));
}

int main(void)
{
    same_seed_gives_same_sequence();
    zero_seed_still_produces_values();
    below_stays_in_range_and_covers_it();
    only_standard_dice_are_valid();
    roll_fills_values_within_the_die();
    invalid_roll_leaves_output_untouched();
    coin_lands_on_both_sides();
    unseeded_generator_still_varies();
    large_bounds_stay_in_range();
    roll_leaves_unused_slots_untouched();
    null_generator_is_harmless();
    puts("dice tests passed");
    return 0;
}
