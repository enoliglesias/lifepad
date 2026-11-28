/* The sounds the UI asks the host to play, as on/off rhythms: the board's buzzer has one fixed pitch. */
#ifndef LIFEPAD_SOUND_H
#define LIFEPAD_SOUND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lifepad/settings.h"

/* Bounds every sound keeps, so a host can size its buffers and switch the buzzer over a slow bus. */
#define LP_SOUND_STEPS_MAX 40
#define LP_SOUND_STEP_MIN_MS 20

typedef enum {
    LP_SOUND_ALERT,   /* a reminder showing, a player going out */
    LP_SOUND_FANFARE, /* the winner card */
    LP_SOUND_TURN,    /* End turn with no reminder, First player */
    LP_SOUND_TICK,    /* a hold step, a dice flicker, a coin half turn */
    LP_SOUND_LAND,    /* the dice or the coin showing the result */
    LP_SOUND_COUNT
} lp_sound_t;

/* Points `*steps` at the sound's durations in ms, alternately on and off, starting and ending on, and returns
 * how many there are: an odd count of at most LP_SOUND_STEPS_MAX, each at least LP_SOUND_STEP_MIN_MS. The table
 * is static. For an unknown sound returns 0 and sets `*steps` to NULL. `steps` may be NULL to ask for the count
 * alone. */
size_t lp_sound_steps(lp_sound_t sound, const uint16_t **steps);

/* Whether `sound` plays at the Sound setting `level`: nothing at LP_SOUND_OFF, the alert and the fanfare from
 * LP_SOUND_ALERTS, the rest only at LP_SOUND_ALL. False for an unknown sound or level. */
bool lp_sound_plays(lp_sound_t sound, lp_sound_level_t level);

#endif
