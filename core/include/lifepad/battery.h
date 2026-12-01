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

/* Whether a cell is plugged in, from how much the ADC swings within a quick burst of samples: with no cell the
 * charger's output alone swings by hundreds of millivolts (5 to 39 counts per burst, measured), a cell holds its
 * voltage. A burst is wide when it spreads by more than LP_BATTERY_SPREAD_MAX counts (about 100 mV). With
 * hysteresis: a cell is first seen after LP_BATTERY_SPREADS calm bursts in a row, and stops being seen once
 * LP_BATTERY_WIDE_TO_HIDE of the last LP_BATTERY_SPREADS bursts are wide, so neither a lucky calm run of the charger
 * alone nor one burst of load on a cell flips it. */
#define LP_BATTERY_SPREAD_MAX 10u
#define LP_BATTERY_SPREADS 8u
#define LP_BATTERY_WIDE_TO_HIDE 2u

typedef struct {
    uint16_t spread[LP_BATTERY_SPREADS]; /* the latest bursts' spreads, oldest overwritten first */
    uint8_t next;
    uint8_t count;
    bool seen; /* the decision so far */
} lp_battery_spreads_t;

/* Readings in a row that say the cell is empty (on battery at 0 %) before lp_battery_empty says so: the UI reads every
 * 5 s, so about 10 s, and a burst of load does not switch the board off. */
#define LP_BATTERY_EMPTY_READS 3u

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

/* The voltage of a 10-bit ADC reading (0..1023 against 3.3 V) taken through a 1/3 divider, in millivolts, rounded:
 * raw x 9900 / 1023. Readings above 1023 count as 1023. */
uint16_t lp_battery_mv(uint16_t raw);

/* The next smoothed voltage: a quarter of the way from `previous` to `sample`, both in millivolts. With `previous` 0
 * (no reading yet) it is `sample`. */
uint16_t lp_battery_smooth(uint16_t previous, uint16_t sample);

/* The level of a one-cell LiPo, 0..100, from its voltage in millivolts, interpolated along a typical discharge curve
 * under light load (knowledge/domain/battery.md): 3300 mV and below is 0, 4200 mV and above is 100. */
uint8_t lp_battery_percent(uint16_t mv);

/* Keeps `spread` (a burst's highest minus lowest ADC reading), dropping the oldest past LP_BATTERY_SPREADS, and
 * updates the decision. Does nothing for NULL. Start from a zeroed lp_battery_spreads_t. */
void lp_battery_spread_add(lp_battery_spreads_t *spreads, uint16_t spread);

/* True while a cell is seen, by the rule above; false for NULL. */
bool lp_battery_cell_seen(const lp_battery_spreads_t *spreads);

/* The state to show for `battery`, given `previous`, the state shown before (LP_BATTERY_HIDDEN at first).
 * NULL, no battery or a percent above 100 give LP_BATTERY_HIDDEN, so a bad reading shows nothing rather than
 * a wrong level. */
lp_battery_state_t lp_battery_state(const lp_battery_t *battery, lp_battery_state_t previous);

/* Counts in `*reads` the readings in a row that say the cell is empty: present, not on external power, at 0 %. Any
 * other reading, or NULL, sets it back to 0; it stops at 255. True once there were LP_BATTERY_EMPTY_READS of them.
 * False for a NULL `reads`, which is left alone. */
bool lp_battery_empty(uint8_t *reads, const lp_battery_t *battery);

#endif
