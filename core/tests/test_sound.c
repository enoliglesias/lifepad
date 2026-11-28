#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "lifepad/sound.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static uint32_t total_ms(const uint16_t *steps, size_t count)
{
    uint32_t total = 0;
    for (size_t i = 0; i < count; i++) {
        total += steps[i];
    }
    return total;
}

static void the_alert_is_two_150_ms_beeps(void)
{
    const uint16_t *steps = NULL;
    const size_t count = lp_sound_steps(LP_SOUND_ALERT, &steps);
    CHECK(count == 3);
    CHECK(steps != NULL);
    CHECK(steps[0] == 150 && steps[1] == 150 && steps[2] == 150);
}

static void the_fanfare_starts_with_a_drum_roll_and_ends_long(void)
{
    const uint16_t *steps = NULL;
    const size_t count = lp_sound_steps(LP_SOUND_FANFARE, &steps);
    CHECK(count == 35);
    CHECK(steps != NULL);
    for (size_t i = 0; i < 23; i++) {
        CHECK(steps[i] == 25);
    }
    CHECK(steps[23] == 175);
    CHECK(steps[count - 1] == 700);
    CHECK(total_ms(steps, count) == 2720);
}

static void the_short_sounds_are_single_beeps(void)
{
    const uint16_t *steps = NULL;
    CHECK(lp_sound_steps(LP_SOUND_TURN, &steps) == 1 && steps[0] == 60);
    CHECK(lp_sound_steps(LP_SOUND_TICK, &steps) == 1 && steps[0] == LP_SOUND_STEP_MIN_MS);
    CHECK(lp_sound_steps(LP_SOUND_LAND, &steps) == 1 && steps[0] == 120);
}

static void levels_decide_what_plays(void)
{
    for (int s = 0; s < LP_SOUND_COUNT; s++) {
        CHECK(!lp_sound_plays((lp_sound_t)s, LP_SOUND_OFF));
        CHECK(lp_sound_plays((lp_sound_t)s, LP_SOUND_ALL));
    }
    CHECK(lp_sound_plays(LP_SOUND_ALERT, LP_SOUND_ALERTS));
    CHECK(lp_sound_plays(LP_SOUND_FANFARE, LP_SOUND_ALERTS));
    CHECK(!lp_sound_plays(LP_SOUND_TURN, LP_SOUND_ALERTS));
    CHECK(!lp_sound_plays(LP_SOUND_TICK, LP_SOUND_ALERTS));
    CHECK(!lp_sound_plays(LP_SOUND_LAND, LP_SOUND_ALERTS));
}

static void unknown_sounds_or_levels_never_play(void)
{
    CHECK(!lp_sound_plays(LP_SOUND_COUNT, LP_SOUND_ALL));
    CHECK(!lp_sound_plays((lp_sound_t)-1, LP_SOUND_ALL));
    CHECK(!lp_sound_plays(LP_SOUND_ALERT, LP_SOUND_LEVEL_COUNT));
    CHECK(!lp_sound_plays(LP_SOUND_ALERT, (lp_sound_level_t)-1));
}

static void every_sound_ends_on_and_keeps_steps_playable(void)
{
    for (int s = 0; s < LP_SOUND_COUNT; s++) {
        const uint16_t *steps = NULL;
        const size_t count = lp_sound_steps((lp_sound_t)s, &steps);
        CHECK(count > 0 && count <= LP_SOUND_STEPS_MAX);
        CHECK(count % 2 == 1);
        for (size_t i = 0; i < count; i++) {
            CHECK(steps[i] >= LP_SOUND_STEP_MIN_MS);
        }
    }
}

static void an_unknown_sound_has_no_steps(void)
{
    const uint16_t *steps = (const uint16_t *)&steps;
    CHECK(lp_sound_steps(LP_SOUND_COUNT, &steps) == 0);
    CHECK(steps == NULL);
    steps = (const uint16_t *)&steps;
    CHECK(lp_sound_steps((lp_sound_t)-1, &steps) == 0);
    CHECK(steps == NULL);
}

static void the_count_alone_can_be_asked(void)
{
    CHECK(lp_sound_steps(LP_SOUND_ALERT, NULL) == 3);
    CHECK(lp_sound_steps(LP_SOUND_COUNT, NULL) == 0);
}

int main(void)
{
    the_alert_is_two_150_ms_beeps();
    the_fanfare_starts_with_a_drum_roll_and_ends_long();
    the_short_sounds_are_single_beeps();
    levels_decide_what_plays();
    unknown_sounds_or_levels_never_play();
    every_sound_ends_on_and_keeps_steps_playable();
    an_unknown_sound_has_no_steps();
    the_count_alone_can_be_asked();
    puts("sound tests passed");
    return 0;
}
