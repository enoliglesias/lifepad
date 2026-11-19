#include "lifepad/battery.h"

#include <stddef.h>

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
