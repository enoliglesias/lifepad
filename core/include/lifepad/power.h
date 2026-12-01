#ifndef LIFEPAD_POWER_H
#define LIFEPAD_POWER_H

#include <stdbool.h>
#include <stdint.h>

/* The power key: a tap sleeps or wakes the screen, a hold switches the board off (knowledge/domain/power.md). */

/* A shorter press is a bounce, not a tap. */
#define LP_POWER_TAP_MIN_MS 40u
/* A press this long shows the hold card; it stops being a tap. */
#define LP_POWER_HOLD_SHOW_MS 500u
/* A press this long switches the board off. */
#define LP_POWER_HOLD_OFF_MS 2000u
/* The battery empty card counts down this many seconds before switching off. */
#define LP_POWER_EMPTY_COUNTDOWN_S 10u
/* Asleep on battery this long, the board switches off. */
#define LP_POWER_SLEEP_OFF_MIN 30u

typedef enum {
    LP_POWER_KEY_NONE,
    LP_POWER_KEY_TAP,         /* released before the show time */
    LP_POWER_KEY_HOLD_SHOW,   /* held to the show time */
    LP_POWER_KEY_HOLD_CANCEL, /* released after the show time, before the off time */
    LP_POWER_KEY_HOLD_OFF,    /* held to the off time */
} lp_power_key_event_t;

typedef struct {
    bool armed;       /* seen released since lp_power_key_init */
    bool down;
    bool shown;       /* HOLD_SHOW given for this press */
    bool fired;       /* HOLD_OFF given for this press */
    uint32_t down_at; /* ms */
} lp_power_key_t;

/* Starts not armed: a press is ignored until the key is seen released, so the press that switched the board on and
 * is still held never counts. Does nothing for NULL. */
void lp_power_key_init(lp_power_key_t *key);

/* Takes a sample of the key (`pressed`, at `now_ms`) and returns at most one event: a tap on a release after at least
 * LP_POWER_TAP_MIN_MS and before LP_POWER_HOLD_SHOW_MS; HOLD_SHOW and HOLD_OFF once the press reaches each time
 * (HOLD_OFF even when the samples skipped the show time); HOLD_CANCEL on a release between the two. Times are
 * compared by subtraction, so the ms counter may wrap. NONE for NULL. */
lp_power_key_event_t lp_power_key_update(lp_power_key_t *key, bool pressed, uint32_t now_ms);

/* How far the shown hold has gone from LP_POWER_HOLD_SHOW_MS to LP_POWER_HOLD_OFF_MS at `now_ms`, 0..100: 0 while
 * no hold shows, 100 once HOLD_OFF was given until the key is released. 0 for NULL. */
uint8_t lp_power_key_progress(const lp_power_key_t *key, uint32_t now_ms);

#endif
