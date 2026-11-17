/* Seeded randomness for dice, the coin and the first-player pick. Deterministic for a given seed. */
#ifndef LIFEPAD_DICE_H
#define LIFEPAD_DICE_H

#include <stdbool.h>
#include <stdint.h>

#define LP_DICE_MAX 5

typedef struct {
    uint32_t state;
} lp_rng_t;

/* Seeds the generator. A zero seed is replaced by a fixed non-zero one. Does nothing if `rng` is NULL. */
void lp_rng_seed(lp_rng_t *rng, uint32_t seed);

/* A uniform value in 0..bound-1 without modulo bias, or 0 if `bound` is 0 or `rng` is NULL. */
uint32_t lp_rng_below(lp_rng_t *rng, uint32_t bound);

/* True for the dice the UI offers: d4, d6, d8, d10, d12 and d20. */
bool lp_dice_is_valid(uint8_t sides);

/* Rolls `count` dice of `sides` sides into out[0..count-1] (values 1..sides).
 * Returns false (and leaves `out` untouched) for invalid dice, a count outside 1..LP_DICE_MAX or NULL pointers. */
bool lp_dice_roll(lp_rng_t *rng, uint8_t sides, uint8_t count, uint8_t out[LP_DICE_MAX]);

/* True for heads. */
bool lp_coin_flip(lp_rng_t *rng);

#endif
