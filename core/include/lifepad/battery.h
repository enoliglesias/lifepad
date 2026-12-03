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

/* Readings in a row that say the cell is empty (on battery at 0 %) before lp_battery_empty says so: the UI reads every
 * 5 s, so about 10 s, and a burst of load does not switch the board off. */
#define LP_BATTERY_EMPTY_READS 3u

typedef struct {
    bool present;        /* a battery is connected and was read */
    bool external_power; /* a computer is connected over USB: charging, or already full */
    uint8_t percent;     /* 0..100 */
    uint16_t mv;         /* the voltage, for Settings -> Battery; 0 when the host has none */
} lp_battery_t;

/* From this many samples on, lp_battery_smooth moves 1/LP_BATTERY_SMOOTH_SAMPLES of the way: about 32 s at one
 * reading every 2 s. */
#define LP_BATTERY_SMOOTH_SAMPLES 16u
/* The shown level's step, in percent. */
#define LP_BATTERY_STEP_PERCENT 5u

/* The level the indicators show (lp_battery_shown). Start from a zeroed one. */
typedef struct {
    uint8_t percent; /* the level held, valid while `held` */
    bool held;
    bool external;   /* the last reading was on external power */
} lp_battery_held_t;

typedef enum {
    LP_BATTERY_HIDDEN,   /* no battery or no valid reading: show nothing */
    LP_BATTERY_NORMAL,
    LP_BATTERY_CHARGING, /* on external power, whatever the level */
    LP_BATTERY_LOW,      /* on battery at LP_BATTERY_LOW_PERCENT or less (see LP_BATTERY_LOW_CLEAR_PERCENT) */
} lp_battery_state_t;

/* The voltage of a 10-bit ADC reading (0..1023 against 3.3 V) taken through a 1/3 divider, in millivolts, rounded:
 * raw x 9900 / 1023. Readings above 1023 count as 1023. */
uint16_t lp_battery_mv(uint16_t raw);

/* The next smoothed voltage, in millivolts: from `previous` towards `sample` by 1/(`count` + 1) of the gap, rounded,
 * but never less than 1/LP_BATTERY_SMOOTH_SAMPLES of it, where `count` is the number of samples smoothed before this
 * one. So the first samples make a plain running mean (with `count` 0 it is `sample`), and later ones a slow filter
 * that a burst of load (the backlight, Wi-Fi) barely moves. A gap of a few millivolts always closes by at least 1. */
uint16_t lp_battery_smooth(uint16_t previous, uint16_t sample, uint8_t count);

/* The level of a one-cell LiPo, 0..100, from its voltage in millivolts: the share of the running time left,
 * interpolated along a curve measured on the board with the screen on (knowledge/domain/battery.md). 3330 mV and
 * below is 0, 4100 mV and above is 100. */
uint8_t lp_battery_percent(uint16_t mv);

/* `battery` as the UI uses it: unchanged when `fitted`, with `present` false otherwise (the user says no battery is
 * plugged in, and the board cannot tell on USB). An all-zero reading for NULL. */
lp_battery_t lp_battery_as_fitted(const lp_battery_t *battery, bool fitted);

/* The level to show for `battery`, kept steady in `held`: on battery, its percent rounded to LP_BATTERY_STEP_PERCENT
 * and never above the level held before, except at the first reading and the first after external power, which
 * start again from it. On external power the voltage is the charger's, so the held level is kept and returned (100
 * when nothing is held). NULL, no battery or a percent above 100 hold nothing and give 0. 0 for a NULL `held`. */
uint8_t lp_battery_shown(lp_battery_held_t *held, const lp_battery_t *battery);

/* The state to show for `battery`, given `previous`, the state shown before (LP_BATTERY_HIDDEN at first).
 * NULL, no battery or a percent above 100 give LP_BATTERY_HIDDEN, so a bad reading shows nothing rather than
 * a wrong level. */
lp_battery_state_t lp_battery_state(const lp_battery_t *battery, lp_battery_state_t previous);

/* Counts in `*reads` the readings in a row that say the cell is empty: present, not on external power, at 0 %. Any
 * other reading, or NULL, sets it back to 0; it stops at 255. True once there were LP_BATTERY_EMPTY_READS of them.
 * False for a NULL `reads`, which is left alone. */
bool lp_battery_empty(uint8_t *reads, const lp_battery_t *battery);

#endif
