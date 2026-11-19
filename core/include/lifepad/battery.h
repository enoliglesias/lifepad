/* What the screens show for the battery, from a reading the host provides. */
#ifndef LIFEPAD_BATTERY_H
#define LIFEPAD_BATTERY_H

#include <stdbool.h>
#include <stdint.h>

/* At this level or below, on battery, the level counts as low; once low, it stays low until it reaches
 * LP_BATTERY_LOW_CLEAR_PERCENT. The gap keeps an estimated level that wavers around the threshold from making
 * the low warning blink. */
#define LP_BATTERY_LOW_PERCENT 15
#define LP_BATTERY_LOW_CLEAR_PERCENT 18

typedef struct {
    bool present;        /* a battery is connected and was read */
    bool external_power; /* USB or DC is plugged in: charging, or already full */
    uint8_t percent;     /* 0..100 */
} lp_battery_t;

typedef enum {
    LP_BATTERY_HIDDEN,   /* no battery or no valid reading: show nothing */
    LP_BATTERY_NORMAL,
    LP_BATTERY_CHARGING, /* on external power, whatever the level */
    LP_BATTERY_LOW,      /* on battery at LP_BATTERY_LOW_PERCENT or less (see LP_BATTERY_LOW_CLEAR_PERCENT) */
} lp_battery_state_t;

/* The state to show for `battery`, given `previous`, the state shown before (LP_BATTERY_HIDDEN at first).
 * NULL, no battery or a percent above 100 give LP_BATTERY_HIDDEN, so a bad reading shows nothing rather than
 * a wrong level. */
lp_battery_state_t lp_battery_state(const lp_battery_t *battery, lp_battery_state_t previous);

#endif
