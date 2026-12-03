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

static void reads_millivolts_from_the_adc(void)
{
    CHECK(lp_battery_mv(0) == 0);
    CHECK(lp_battery_mv(1023) == 9900);
    CHECK(lp_battery_mv(2000) == 9900);
    CHECK(lp_battery_mv(434) == 4200); /* 434 x 9900 / 1023 = 4199.99 */
    CHECK(lp_battery_mv(397) == 3842); /* 3841.94 rounds up */
    CHECK(lp_battery_mv(341) == 3300);
}

static void the_first_samples_make_a_running_mean(void)
{
    CHECK(lp_battery_smooth(0, 3900, 0) == 3900);
    CHECK(lp_battery_smooth(4100, 3900, 0) == 3900);
    CHECK(lp_battery_smooth(3900, 3700, 1) == 3800);
    CHECK(lp_battery_smooth(3800, 3500, 2) == 3700);
    CHECK(lp_battery_smooth(3700, 3780, 3) == 3720);
}

static void from_the_sixteenth_sample_it_moves_a_sixteenth(void)
{
    CHECK(lp_battery_smooth(3900, 3740, LP_BATTERY_SMOOTH_SAMPLES - 1) == 3890);
    CHECK(lp_battery_smooth(3900, 3740, 200) == 3890);
    CHECK(lp_battery_smooth(3740, 3900, 255) == 3750);
    CHECK(lp_battery_smooth(3900, 3900, 255) == 3900);
    /* It gets all the way there, from either side, despite the integer steps. */
    uint16_t up = 3700, down = 3900;
    for (int i = 0; i < 400; i++) {
        up = lp_battery_smooth(up, 3801, 255);
        down = lp_battery_smooth(down, 3801, 255);
    }
    CHECK(up == 3801);
    CHECK(down == 3801);
}

/* A load step of 40 mV moves the smoothed voltage by under 3 mV per reading once it has settled. */
static void a_load_step_moves_it_slowly(void)
{
    uint16_t mv = 0;
    for (uint8_t n = 0; n < 20; n++) {
        mv = lp_battery_smooth(mv, 4000, n);
    }
    CHECK(mv == 4000);
    mv = lp_battery_smooth(mv, 3960, 20);
    CHECK(mv >= 3997 && mv <= 3998);
}

static bool held_level(lp_battery_held_t *held, bool present, bool external_power, uint8_t percent, uint8_t expected)
{
    const lp_battery_t battery = {.present = present, .external_power = external_power, .percent = percent};
    return lp_battery_shown(held, &battery) == expected;
}

static void on_battery_the_level_shows_in_steps_and_only_goes_down(void)
{
    lp_battery_held_t held = {0};
    CHECK(held_level(&held, true, false, 82, 80));
    CHECK(held_level(&held, true, false, 87, 80));
    CHECK(held_level(&held, true, false, 74, 75));
    CHECK(held_level(&held, true, false, 80, 75));
    CHECK(held_level(&held, true, false, 72, 70));
    CHECK(held_level(&held, true, false, 2, 0));
    CHECK(held_level(&held, true, false, 100, 0));

    lp_battery_held_t fresh = {0};
    CHECK(held_level(&fresh, true, false, 83, 85));
    lp_battery_held_t full = {0};
    CHECK(held_level(&full, true, false, 100, 100));
}

static void on_external_power_the_held_level_stays(void)
{
    lp_battery_held_t held = {0};
    CHECK(held_level(&held, true, true, 94, 100));
    CHECK(held_level(&held, true, false, 77, 75));
    CHECK(held_level(&held, true, true, 94, 75));
    CHECK(held_level(&held, true, true, 40, 75));
    /* Back on battery the level starts again from the reading. */
    CHECK(held_level(&held, true, false, 91, 90));
    CHECK(held_level(&held, true, false, 95, 90));
}

static void no_battery_holds_nothing(void)
{
    lp_battery_held_t held = {0};
    CHECK(held_level(&held, true, false, 60, 60));
    CHECK(held_level(&held, false, false, 60, 0));
    CHECK(held_level(&held, true, false, 90, 90));
    CHECK(held_level(&held, true, false, 150, 0));
    CHECK(held_level(&held, true, false, 90, 90));
    CHECK(lp_battery_shown(&held, NULL) == 0);
    CHECK(held_level(&held, true, false, 95, 95));
    const lp_battery_t battery = {.present = true, .percent = 50};
    CHECK(lp_battery_shown(NULL, &battery) == 0);
}

static void not_fitted_reads_as_no_battery(void)
{
    const lp_battery_t reading = {.present = true, .external_power = false, .percent = 0, .mv = 3300};
    const lp_battery_t fitted = lp_battery_as_fitted(&reading, true);
    CHECK(fitted.present && !fitted.external_power && fitted.percent == 0 && fitted.mv == 3300);
    const lp_battery_t loose = lp_battery_as_fitted(&reading, false);
    CHECK(!loose.present && loose.percent == 0 && loose.mv == 3300);
    CHECK(lp_battery_state(&loose, LP_BATTERY_LOW) == LP_BATTERY_HIDDEN);
    uint8_t reads = LP_BATTERY_EMPTY_READS - 1;
    CHECK(!lp_battery_empty(&reads, &loose));
    CHECK(reads == 0);
    const lp_battery_t none = lp_battery_as_fitted(NULL, true);
    CHECK(!none.present && !none.external_power && none.percent == 0 && none.mv == 0);
}

static void maps_the_voltage_to_a_level(void)
{
    CHECK(lp_battery_percent(0) == 0);
    CHECK(lp_battery_percent(3330) == 0);
    CHECK(lp_battery_percent(3410) == 5);
    CHECK(lp_battery_percent(3480) == 15);
    CHECK(lp_battery_percent(3620) == 50);
    CHECK(lp_battery_percent(4100) == 100);
    CHECK(lp_battery_percent(4200) == 100);
    CHECK(lp_battery_percent(4350) == 100);
    CHECK(lp_battery_percent(9900) == 100);
    CHECK(lp_battery_percent(65535) == 100);
    /* Between two points of the curve: exact midpoints, a tie that rounds up, and roundings either side. */
    CHECK(lp_battery_percent(3555) == 35);
    CHECK(lp_battery_percent(3370) == 3);
    CHECK(lp_battery_percent(3833) == 75);
    CHECK(lp_battery_percent(4038) == 95);
    /* The empty level reaches a little above the first point, through rounding. */
    CHECK(lp_battery_percent(3337) == 0);
    CHECK(lp_battery_percent(3338) == 1);
}

static void the_level_never_goes_down_as_the_voltage_rises(void)
{
    uint8_t last = 0;
    for (uint16_t mv = 3000; mv <= 4400; mv++) {
        const uint8_t percent = lp_battery_percent(mv);
        CHECK(percent >= last && percent <= 100);
        last = percent;
    }
}

static void conversions_hold_at_the_extremes(void)
{
    CHECK(lp_battery_mv(1022) == 9890); /* 9890.32 */
    CHECK(lp_battery_mv(1) == 10);      /* 9.68 */
    CHECK(lp_battery_smooth(1, 65535, 255) == 4097);
    CHECK(lp_battery_smooth(65535, 0, 255) == 61439);
    CHECK(lp_battery_smooth(65535, 65535, 255) == 65535);
    CHECK(lp_battery_smooth(0, 65535, 1) == 32768);
}

static bool empty_after(uint8_t *reads, bool present, bool external_power, uint8_t percent)
{
    const lp_battery_t battery = {.present = present, .external_power = external_power, .percent = percent};
    return lp_battery_empty(reads, &battery);
}

static void empty_takes_readings_in_a_row(void)
{
    uint8_t reads = 0;
    for (unsigned i = 1; i < LP_BATTERY_EMPTY_READS; i++) {
        CHECK(!empty_after(&reads, true, false, 0));
        CHECK(reads == i);
    }
    CHECK(empty_after(&reads, true, false, 0));
    CHECK(empty_after(&reads, true, false, 0));
}

static void any_other_reading_starts_the_count_again(void)
{
    uint8_t reads = 0;
    CHECK(!empty_after(&reads, true, false, 0));
    CHECK(!empty_after(&reads, true, false, 1));
    CHECK(reads == 0);
    CHECK(!empty_after(&reads, true, false, 0));
    CHECK(!empty_after(&reads, true, true, 0)); /* a charger arrived */
    CHECK(reads == 0);
    CHECK(!empty_after(&reads, true, false, 0));
    CHECK(!empty_after(&reads, false, false, 0)); /* no cell */
    CHECK(reads == 0);
    CHECK(!empty_after(&reads, true, false, 0));
    CHECK(!lp_battery_empty(&reads, NULL)); /* no reading */
    CHECK(reads == 0);
}

static void empty_stops_counting_at_its_limit(void)
{
    uint8_t reads = 254;
    CHECK(empty_after(&reads, true, false, 0));
    CHECK(reads == 255);
    CHECK(empty_after(&reads, true, false, 0));
    CHECK(reads == 255);
}

static void empty_ignores_null(void)
{
    const lp_battery_t battery = {.present = true, .external_power = false, .percent = 0};
    CHECK(!lp_battery_empty(NULL, &battery));
}

int main(void)
{
    no_reading_hides_it();
    a_percent_above_100_hides_it();
    on_battery_it_is_low_from_the_threshold_down();
    once_low_it_stays_low_until_the_clear_level();
    external_power_is_charging_at_any_level();
    reads_millivolts_from_the_adc();
    the_first_samples_make_a_running_mean();
    from_the_sixteenth_sample_it_moves_a_sixteenth();
    a_load_step_moves_it_slowly();
    on_battery_the_level_shows_in_steps_and_only_goes_down();
    on_external_power_the_held_level_stays();
    no_battery_holds_nothing();
    not_fitted_reads_as_no_battery();
    maps_the_voltage_to_a_level();
    the_level_never_goes_down_as_the_voltage_rises();
    conversions_hold_at_the_extremes();
    empty_takes_readings_in_a_row();
    any_other_reading_starts_the_count_again();
    empty_stops_counting_at_its_limit();
    empty_ignores_null();
    printf("battery: all tests passed\n");
    return 0;
}
