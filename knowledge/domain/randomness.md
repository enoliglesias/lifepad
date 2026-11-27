---
title: Dice, Coin and Randomness
status: active
---

# Dice, Coin and Randomness

`core/include/lifepad/dice.h` provides a small deterministic generator so dice, the coin and the first-player pick are testable on the host.

- `lp_rng_t` is a xorshift32 state. `lp_rng_seed(rng, seed)` maps a zero seed to a fixed non-zero one (xorshift never leaves 0); a zero state found when drawing (a generator never seeded) is replaced the same way, so it never returns 0 forever.
- `lp_rng_below(rng, bound)` returns a uniform value in `0..bound-1` using rejection sampling (no modulo bias), or 0 for `bound == 0`.
- `lp_dice_is_valid(sides)`: true for 4, 6, 8, 10, 12 and 20.
- `lp_dice_roll(rng, sides, count, out)`: fills `out[0..count-1]` with values in `1..sides`; `count` is 1..`LP_DICE_MAX` (5). False (and `out` untouched) for invalid sides or count.
- `lp_coin_flip(rng)`: true for heads.

The UI seeds one generator at startup from the seed the host passes to `lp_ui_create` (the simulator uses the time; the firmware uses the hardware random number generator).
