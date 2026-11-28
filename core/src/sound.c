#include "lifepad/sound.h"

#include <stdbool.h>

static const uint16_t k_alert[] = {150, 150, 150};
static const uint16_t k_turn[] = {60};
static const uint16_t k_tick[] = {LP_SOUND_STEP_MIN_MS};
static const uint16_t k_land[] = {120};

/* A drum roll (the buzzer switched fast), then ta-ta-ta TAAA, ta TAAAA. */
static const uint16_t k_fanfare[] = {
    25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 175,
    90, 70, 90, 70, 90, 70, 450, 150, 120, 70, 700,
};

typedef struct {
    const uint16_t *steps;
    size_t count;
} rhythm_t;

static const rhythm_t k_sounds[LP_SOUND_COUNT] = {
    [LP_SOUND_ALERT] = {k_alert, sizeof k_alert / sizeof k_alert[0]},
    [LP_SOUND_FANFARE] = {k_fanfare, sizeof k_fanfare / sizeof k_fanfare[0]},
    [LP_SOUND_TURN] = {k_turn, sizeof k_turn / sizeof k_turn[0]},
    [LP_SOUND_TICK] = {k_tick, sizeof k_tick / sizeof k_tick[0]},
    [LP_SOUND_LAND] = {k_land, sizeof k_land / sizeof k_land[0]},
};

_Static_assert(sizeof k_fanfare / sizeof k_fanfare[0] <= LP_SOUND_STEPS_MAX, "the fanfare has too many steps");
/* lp_sound_plays compares levels: each one plays everything the one before it does. */
_Static_assert(LP_SOUND_OFF < LP_SOUND_ALERTS && LP_SOUND_ALERTS < LP_SOUND_ALL, "sound levels must be in order");

bool lp_sound_plays(lp_sound_t sound, lp_sound_level_t level)
{
    if ((unsigned)sound >= LP_SOUND_COUNT || (unsigned)level >= LP_SOUND_LEVEL_COUNT) {
        return false;
    }
    /* Alerts are what nobody should miss; the rest only accompanies what is already on the screen. */
    const lp_sound_level_t needs = sound == LP_SOUND_ALERT || sound == LP_SOUND_FANFARE ? LP_SOUND_ALERTS : LP_SOUND_ALL;
    return level >= needs;
}

size_t lp_sound_steps(lp_sound_t sound, const uint16_t **steps)
{
    const bool known = (unsigned)sound < LP_SOUND_COUNT;
    if (steps != NULL) {
        *steps = known ? k_sounds[sound].steps : NULL;
    }
    return known ? k_sounds[sound].count : 0;
}
