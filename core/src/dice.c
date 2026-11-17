#include "lifepad/dice.h"

#include <stddef.h>

/* xorshift32 never leaves the all-zero state, so a zero seed gets this fixed one instead. */
#define FALLBACK_SEED 0x9E3779B9u

static uint32_t next(lp_rng_t *rng)
{
    /* A generator that was never seeded would otherwise return 0 forever. */
    uint32_t x = rng->state != 0 ? rng->state : FALLBACK_SEED;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

void lp_rng_seed(lp_rng_t *rng, uint32_t seed)
{
    if (rng == NULL) {
        return;
    }
    rng->state = seed != 0 ? seed : FALLBACK_SEED;
}

uint32_t lp_rng_below(lp_rng_t *rng, uint32_t bound)
{
    if (rng == NULL || bound == 0) {
        return 0;
    }
    /* Reject the top partial block of the 32-bit range so every value is equally likely. */
    const uint32_t limit = UINT32_MAX - (UINT32_MAX % bound);
    uint32_t x;
    do {
        x = next(rng);
    } while (x >= limit);
    return x % bound;
}

bool lp_dice_is_valid(uint8_t sides)
{
    switch (sides) {
    case 4:
    case 6:
    case 8:
    case 10:
    case 12:
    case 20:
        return true;
    default:
        return false;
    }
}

bool lp_dice_roll(lp_rng_t *rng, uint8_t sides, uint8_t count, uint8_t out[LP_DICE_MAX])
{
    if (rng == NULL || out == NULL || !lp_dice_is_valid(sides) || count < 1 || count > LP_DICE_MAX) {
        return false;
    }
    for (uint8_t i = 0; i < count; i++) {
        out[i] = (uint8_t)(1 + lp_rng_below(rng, sides));
    }
    return true;
}

bool lp_coin_flip(lp_rng_t *rng)
{
    return lp_rng_below(rng, 2) == 1;
}
