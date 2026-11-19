#include <stdio.h>
#include <stdlib.h>

#include "lifepad/battery.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static lp_battery_state_t state_after(lp_battery_state_t previous, bool present, bool external_power, uint8_t percent)
{
    const lp_battery_t battery = {.present = present, .external_power = external_power, .percent = percent};
    return lp_battery_state(&battery, previous);
}

static lp_battery_state_t state_of(bool present, bool external_power, uint8_t percent)
{
    return state_after(LP_BATTERY_HIDDEN, present, external_power, percent);
}

static void no_reading_hides_it(void)
{
    CHECK(lp_battery_state(NULL, LP_BATTERY_HIDDEN) == LP_BATTERY_HIDDEN);
    CHECK(lp_battery_state(NULL, LP_BATTERY_LOW) == LP_BATTERY_HIDDEN);
    CHECK(state_of(false, false, 80) == LP_BATTERY_HIDDEN);
    CHECK(state_of(false, true, 80) == LP_BATTERY_HIDDEN);
    CHECK(state_after(LP_BATTERY_LOW, false, false, 10) == LP_BATTERY_HIDDEN);
}

static void a_percent_above_100_hides_it(void)
{
    CHECK(state_of(true, false, 101) == LP_BATTERY_HIDDEN);
    CHECK(state_of(true, true, 255) == LP_BATTERY_HIDDEN);
    CHECK(state_after(LP_BATTERY_LOW, true, false, 101) == LP_BATTERY_HIDDEN);
    CHECK(state_of(true, false, 100) == LP_BATTERY_NORMAL);
}

static void on_battery_it_is_low_from_the_threshold_down(void)
{
    CHECK(state_of(true, false, LP_BATTERY_LOW_PERCENT + 1) == LP_BATTERY_NORMAL);
    CHECK(state_of(true, false, LP_BATTERY_LOW_PERCENT) == LP_BATTERY_LOW);
    CHECK(state_of(true, false, 1) == LP_BATTERY_LOW);
    CHECK(state_of(true, false, 0) == LP_BATTERY_LOW);
}

static void once_low_it_stays_low_until_the_clear_level(void)
{
    CHECK(state_after(LP_BATTERY_LOW, true, false, LP_BATTERY_LOW_PERCENT + 1) == LP_BATTERY_LOW);
    CHECK(state_after(LP_BATTERY_LOW, true, false, LP_BATTERY_LOW_CLEAR_PERCENT - 1) == LP_BATTERY_LOW);
    CHECK(state_after(LP_BATTERY_LOW, true, false, LP_BATTERY_LOW_CLEAR_PERCENT) == LP_BATTERY_NORMAL);
    /* Only a low state holds: coming from any other, the plain threshold applies. */
    CHECK(state_after(LP_BATTERY_NORMAL, true, false, LP_BATTERY_LOW_PERCENT + 1) == LP_BATTERY_NORMAL);
    CHECK(state_after(LP_BATTERY_CHARGING, true, false, LP_BATTERY_LOW_PERCENT + 1) == LP_BATTERY_NORMAL);
    CHECK(state_after(LP_BATTERY_HIDDEN, true, false, LP_BATTERY_LOW_PERCENT + 1) == LP_BATTERY_NORMAL);
}

static void external_power_is_charging_at_any_level(void)
{
    CHECK(state_of(true, true, 0) == LP_BATTERY_CHARGING);
    CHECK(state_of(true, true, LP_BATTERY_LOW_PERCENT) == LP_BATTERY_CHARGING);
    CHECK(state_of(true, true, 47) == LP_BATTERY_CHARGING);
    CHECK(state_of(true, true, 100) == LP_BATTERY_CHARGING);
    CHECK(state_after(LP_BATTERY_LOW, true, true, 10) == LP_BATTERY_CHARGING);
}

int main(void)
{
    no_reading_hides_it();
    a_percent_above_100_hides_it();
    on_battery_it_is_low_from_the_threshold_down();
    once_low_it_stays_low_until_the_clear_level();
    external_power_is_charging_at_any_level();
    printf("battery: all tests passed\n");
    return 0;
}
