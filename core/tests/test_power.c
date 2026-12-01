#include <stdio.h>
#include <stdlib.h>

#include "lifepad/power.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

/* An armed key: released once at `now`. */
static lp_power_key_t armed_at(uint32_t now)
{
    lp_power_key_t key;
    lp_power_key_init(&key);
    CHECK(lp_power_key_update(&key, false, now) == LP_POWER_KEY_NONE);
    return key;
}

static void a_press_from_power_on_is_ignored_until_released(void)
{
    lp_power_key_t key;
    lp_power_key_init(&key);
    for (uint32_t t = 0; t <= 5000; t += 30) {
        CHECK(lp_power_key_update(&key, true, t) == LP_POWER_KEY_NONE);
        CHECK(lp_power_key_progress(&key, t) == 0);
    }
    CHECK(lp_power_key_update(&key, false, 5030) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 5060) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 5160) == LP_POWER_KEY_TAP);
}

static void a_short_press_is_a_tap(void)
{
    lp_power_key_t key = armed_at(0);
    CHECK(lp_power_key_update(&key, true, 100) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 130) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 100 + LP_POWER_TAP_MIN_MS) == LP_POWER_KEY_TAP);
    CHECK(lp_power_key_update(&key, false, 400) == LP_POWER_KEY_NONE);
    /* The longest tap: just under the show time. */
    CHECK(lp_power_key_update(&key, true, 1000) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 1000 + LP_POWER_HOLD_SHOW_MS - 1) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 1000 + LP_POWER_HOLD_SHOW_MS - 1) == LP_POWER_KEY_TAP);
}

static void a_bounce_is_nothing(void)
{
    lp_power_key_t key = armed_at(0);
    CHECK(lp_power_key_update(&key, true, 100) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 100 + LP_POWER_TAP_MIN_MS - 1) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 200) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 200) == LP_POWER_KEY_NONE);
}

static void a_hold_shows_then_switches_off(void)
{
    lp_power_key_t key = armed_at(0);
    CHECK(lp_power_key_update(&key, true, 1000) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_progress(&key, 1400) == 0);
    CHECK(lp_power_key_update(&key, true, 1000 + LP_POWER_HOLD_SHOW_MS - 1) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 1000 + LP_POWER_HOLD_SHOW_MS) == LP_POWER_KEY_HOLD_SHOW);
    CHECK(lp_power_key_progress(&key, 1000 + LP_POWER_HOLD_SHOW_MS) == 0);
    CHECK(lp_power_key_update(&key, true, 1530) == LP_POWER_KEY_NONE);
    /* Halfway from the show time to the off time. */
    const uint32_t half = 1000 + (LP_POWER_HOLD_SHOW_MS + LP_POWER_HOLD_OFF_MS) / 2;
    CHECK(lp_power_key_progress(&key, half) == 50);
    CHECK(lp_power_key_update(&key, true, 1000 + LP_POWER_HOLD_OFF_MS - 1) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_progress(&key, 1000 + LP_POWER_HOLD_OFF_MS - 1) == 99);
    CHECK(lp_power_key_update(&key, true, 1000 + LP_POWER_HOLD_OFF_MS) == LP_POWER_KEY_HOLD_OFF);
    CHECK(lp_power_key_progress(&key, 1000 + LP_POWER_HOLD_OFF_MS) == 100);
    CHECK(lp_power_key_progress(&key, 9000) == 100);
    CHECK(lp_power_key_update(&key, true, 4000) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 4030) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_progress(&key, 4030) == 0);
}

static void letting_go_after_the_show_cancels(void)
{
    lp_power_key_t key = armed_at(0);
    CHECK(lp_power_key_update(&key, true, 100) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 100 + LP_POWER_HOLD_SHOW_MS) == LP_POWER_KEY_HOLD_SHOW);
    CHECK(lp_power_key_update(&key, false, 1200) == LP_POWER_KEY_HOLD_CANCEL);
    CHECK(lp_power_key_progress(&key, 1200) == 0);
    /* The next press starts from nothing. */
    CHECK(lp_power_key_update(&key, true, 1300) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 1400) == LP_POWER_KEY_TAP);
}

static void a_late_sample_still_switches_off(void)
{
    lp_power_key_t key = armed_at(0);
    CHECK(lp_power_key_update(&key, true, 100) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 100 + LP_POWER_HOLD_OFF_MS + 500) == LP_POWER_KEY_HOLD_OFF);
    CHECK(lp_power_key_progress(&key, 2700) == 100);
    CHECK(lp_power_key_update(&key, false, 3000) == LP_POWER_KEY_NONE);
}

static void a_release_past_the_show_time_unseen_is_nothing(void)
{
    /* The UI stalled through the show time: no card was shown, and it was too long for a tap. */
    lp_power_key_t key = armed_at(0);
    CHECK(lp_power_key_update(&key, true, 100) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 100 + LP_POWER_HOLD_SHOW_MS) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, 2000) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, false, 2000 + LP_POWER_HOLD_OFF_MS - 1) == LP_POWER_KEY_NONE);
}

static void the_clock_may_wrap(void)
{
    const uint32_t start = UINT32_MAX - 100;
    lp_power_key_t key = armed_at(start - 30);
    CHECK(lp_power_key_update(&key, true, start) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_update(&key, true, start + LP_POWER_HOLD_SHOW_MS) == LP_POWER_KEY_HOLD_SHOW);
    CHECK(lp_power_key_progress(&key, start + (LP_POWER_HOLD_SHOW_MS + LP_POWER_HOLD_OFF_MS) / 2) == 50);
    CHECK(lp_power_key_update(&key, true, start + LP_POWER_HOLD_OFF_MS) == LP_POWER_KEY_HOLD_OFF);
}

static void null_is_harmless(void)
{
    lp_power_key_init(NULL);
    CHECK(lp_power_key_update(NULL, true, 0) == LP_POWER_KEY_NONE);
    CHECK(lp_power_key_progress(NULL, 0) == 0);
}

int main(void)
{
    a_press_from_power_on_is_ignored_until_released();
    a_short_press_is_a_tap();
    a_bounce_is_nothing();
    a_hold_shows_then_switches_off();
    letting_go_after_the_show_cancels();
    a_late_sample_still_switches_off();
    a_release_past_the_show_time_unseen_is_nothing();
    the_clock_may_wrap();
    null_is_harmless();
    printf("power: all tests passed\n");
    return 0;
}
