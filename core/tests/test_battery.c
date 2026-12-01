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

static void smooths_towards_each_sample(void)
{
    CHECK(lp_battery_smooth(0, 3900) == 3900);
    CHECK(lp_battery_smooth(3900, 3900) == 3900);
    CHECK(lp_battery_smooth(3900, 3700) == 3850);
    CHECK(lp_battery_smooth(3700, 3900) == 3750);
    /* It gets all the way there, from either side, despite the integer steps. */
    uint16_t up = 3700, down = 3900;
    for (int i = 0; i < 60; i++) {
        up = lp_battery_smooth(up, 3801);
        down = lp_battery_smooth(down, 3801);
    }
    CHECK(up == 3801);
    CHECK(down == 3801);
}

static void maps_the_voltage_to_a_level(void)
{
    CHECK(lp_battery_percent(0) == 0);
    CHECK(lp_battery_percent(3300) == 0);
    CHECK(lp_battery_percent(3600) == 5);
    CHECK(lp_battery_percent(3840) == 50);
    CHECK(lp_battery_percent(4200) == 100);
    CHECK(lp_battery_percent(4350) == 100);
    CHECK(lp_battery_percent(9900) == 100);
    /* Halfway between two points of the curve. */
    CHECK(lp_battery_percent(3820) == 45);
    CHECK(lp_battery_percent(4155) == 95);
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

static void add_calm(lp_battery_spreads_t *spreads, unsigned bursts)
{
    for (unsigned i = 0; i < bursts; i++) {
        lp_battery_spread_add(spreads, 3);
    }
}

static void a_cell_is_seen_after_a_full_calm_run(void)
{
    lp_battery_spreads_t spreads = {0};
    CHECK(!lp_battery_cell_seen(&spreads));
    add_calm(&spreads, LP_BATTERY_SPREADS - 1);
    CHECK(!lp_battery_cell_seen(&spreads));
    lp_battery_spread_add(&spreads, LP_BATTERY_SPREAD_MAX);
    CHECK(lp_battery_cell_seen(&spreads));
}

static void the_chargers_swing_never_shows_it(void)
{
    /* Spreads measured on the board with no cell plugged in, 8 samples 4 ms apart, played twice over. */
    static const uint16_t no_cell[] = {5, 18, 27, 39, 16, 16, 17, 37, 29, 17, 15, 8, 13, 30, 15, 14, 20, 7, 15};
    lp_battery_spreads_t spreads = {0};
    for (int round = 0; round < 2; round++) {
        for (size_t i = 0; i < sizeof no_cell / sizeof no_cell[0]; i++) {
            lp_battery_spread_add(&spreads, no_cell[i]);
            CHECK(!lp_battery_cell_seen(&spreads));
        }
    }
}

static void one_wide_burst_does_not_hide_a_cell(void)
{
    lp_battery_spreads_t spreads = {0};
    add_calm(&spreads, LP_BATTERY_SPREADS);
    lp_battery_spread_add(&spreads, 60);
    CHECK(lp_battery_cell_seen(&spreads));
    add_calm(&spreads, LP_BATTERY_SPREADS - 1);
    lp_battery_spread_add(&spreads, 60); /* the first wide one has just dropped out */
    CHECK(lp_battery_cell_seen(&spreads));
}

static void two_wide_bursts_hide_it_until_a_calm_run(void)
{
    lp_battery_spreads_t spreads = {0};
    add_calm(&spreads, LP_BATTERY_SPREADS);
    lp_battery_spread_add(&spreads, 60);
    add_calm(&spreads, 2);
    lp_battery_spread_add(&spreads, LP_BATTERY_SPREAD_MAX + 1);
    CHECK(!lp_battery_cell_seen(&spreads));
    add_calm(&spreads, LP_BATTERY_SPREADS - 1);
    CHECK(!lp_battery_cell_seen(&spreads));
    lp_battery_spread_add(&spreads, 3);
    CHECK(lp_battery_cell_seen(&spreads));
}

static void a_wide_first_burst_delays_it(void)
{
    lp_battery_spreads_t spreads = {0};
    lp_battery_spread_add(&spreads, 25);
    add_calm(&spreads, LP_BATTERY_SPREADS - 1);
    CHECK(!lp_battery_cell_seen(&spreads));
    lp_battery_spread_add(&spreads, 3);
    CHECK(lp_battery_cell_seen(&spreads));
}

static void spreads_ignore_null(void)
{
    lp_battery_spread_add(NULL, 3);
    CHECK(!lp_battery_cell_seen(NULL));
}

static void conversions_hold_at_the_extremes(void)
{
    CHECK(lp_battery_mv(1022) == 9890); /* 9890.32 */
    CHECK(lp_battery_mv(1) == 10);      /* 9.68 */
    CHECK(lp_battery_smooth(1, 65535) == 16384);
    CHECK(lp_battery_smooth(65535, 0) == 49152);
    CHECK(lp_battery_smooth(65535, 65535) == 65535);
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
    smooths_towards_each_sample();
    maps_the_voltage_to_a_level();
    the_level_never_goes_down_as_the_voltage_rises();
    a_cell_is_seen_after_a_full_calm_run();
    the_chargers_swing_never_shows_it();
    one_wide_burst_does_not_hide_a_cell();
    two_wide_bursts_hide_it_until_a_calm_run();
    a_wide_first_burst_delays_it();
    spreads_ignore_null();
    conversions_hold_at_the_extremes();
    empty_takes_readings_in_a_row();
    any_other_reading_starts_the_count_again();
    empty_stops_counting_at_its_limit();
    empty_ignores_null();
    printf("battery: all tests passed\n");
    return 0;
}
