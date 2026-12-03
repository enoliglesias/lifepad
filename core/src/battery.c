#include "lifepad/battery.h"

#include <stddef.h>

#define ADC_MAX 1023u
/* 3.3 V full scale times the 1/3 divider, in millivolts. */
#define ADC_FULL_MV 9900u

uint16_t lp_battery_mv(uint16_t raw)
{
    const uint32_t clamped = raw > ADC_MAX ? ADC_MAX : raw;
    return (uint16_t)((clamped * ADC_FULL_MV + ADC_MAX / 2u) / ADC_MAX);
}

uint16_t lp_battery_smooth(uint16_t previous, uint16_t sample, uint8_t count)
{
    if (count == 0) {
        return sample;
    }
    const int32_t divisor = count + 1u < LP_BATTERY_SMOOTH_SAMPLES ? (int32_t)count + 1 : (int32_t)LP_BATTERY_SMOOTH_SAMPLES;
    const int32_t diff = (int32_t)sample - (int32_t)previous;
    /* Rounded to the nearest millivolt, halves away from zero. */
    int32_t step = (diff + (diff >= 0 ? divisor / 2 : -(divisor / 2))) / divisor;
    /* The last few millivolts would otherwise never close. */
    if (step == 0 && diff != 0) {
        step = diff > 0 ? 1 : -1;
    }
    return (uint16_t)((int32_t)previous + step);
}

uint8_t lp_battery_percent(uint16_t mv)
{
    static const struct {
        uint16_t mv;
        uint8_t percent;
    } k_curve[] = {
        {3330, 0},  {3410, 5},  {3450, 10}, {3480, 15}, {3505, 20}, {3540, 30},  {3570, 40},
        {3620, 50}, {3690, 60}, {3785, 70}, {3880, 80}, {3975, 90}, {4100, 100},
    };
    const size_t count = sizeof k_curve / sizeof k_curve[0];
    if (mv <= k_curve[0].mv) {
        return 0;
    }
    for (size_t i = 1; i < count; i++) {
        if (mv <= k_curve[i].mv) {
            const uint32_t span_mv = k_curve[i].mv - k_curve[i - 1].mv;
            const uint32_t span_percent = k_curve[i].percent - k_curve[i - 1].percent;
            const uint32_t into = mv - k_curve[i - 1].mv;
            return (uint8_t)(k_curve[i - 1].percent + (into * span_percent + span_mv / 2u) / span_mv);
        }
    }
    return 100;
}

lp_battery_t lp_battery_as_fitted(const lp_battery_t *battery, bool fitted)
{
    if (battery == NULL) {
        return (lp_battery_t){0};
    }
    lp_battery_t out = *battery;
    out.present = out.present && fitted;
    return out;
}

uint8_t lp_battery_shown(lp_battery_held_t *held, const lp_battery_t *battery)
{
    if (held == NULL) {
        return 0;
    }
    if (battery == NULL || !battery->present || battery->percent > 100) {
        *held = (lp_battery_held_t){0};
        return 0;
    }
    if (battery->external_power) {
        held->external = true;
        return held->held ? held->percent : 100;
    }
    const uint8_t step = (uint8_t)((battery->percent + LP_BATTERY_STEP_PERCENT / 2u) / LP_BATTERY_STEP_PERCENT *
                                   LP_BATTERY_STEP_PERCENT);
    if (!held->held || held->external || step < held->percent) {
        held->percent = step;
    }
    held->held = true;
    held->external = false;
    return held->percent;
}

lp_battery_state_t lp_battery_state(const lp_battery_t *battery, lp_battery_state_t previous)
{
    if (battery == NULL || !battery->present || battery->percent > 100) {
        return LP_BATTERY_HIDDEN;
    }
    if (battery->external_power) {
        return LP_BATTERY_CHARGING;
    }
    const uint8_t low_until = previous == LP_BATTERY_LOW ? LP_BATTERY_LOW_CLEAR_PERCENT : LP_BATTERY_LOW_PERCENT + 1;
    return battery->percent < low_until ? LP_BATTERY_LOW : LP_BATTERY_NORMAL;
}

bool lp_battery_empty(uint8_t *reads, const lp_battery_t *battery)
{
    if (reads == NULL) {
        return false;
    }
    const bool empty = battery != NULL && battery->present && !battery->external_power && battery->percent == 0;
    if (!empty) {
        *reads = 0;
        return false;
    }
    if (*reads < UINT8_MAX) {
        (*reads)++;
    }
    return *reads >= LP_BATTERY_EMPTY_READS;
}
