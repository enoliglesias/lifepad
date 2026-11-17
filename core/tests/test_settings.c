#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "lifepad/settings.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void defaults_match_the_design(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(s.seat_color[0] == LP_COLOR_INDIGO);
    CHECK(s.seat_color[1] == LP_COLOR_CRIMSON);
    CHECK(s.seat_color[2] == LP_COLOR_EMERALD);
    CHECK(s.seat_color[3] == LP_COLOR_VIOLET);
    CHECK(lp_settings_layout(&s, 2) == LP_LAYOUT_FACING);
    CHECK(lp_settings_layout(&s, 4) == LP_LAYOUT_FACING);
    CHECK(!lp_settings_rule(&s, LP_RULE_POISON));
    CHECK(lp_settings_rule(&s, LP_RULE_COMMANDER_DAMAGE));
    CHECK(lp_settings_rule(&s, LP_RULE_DAMAGE_LOWERS_LIFE));
    CHECK(lp_settings_rule(&s, LP_RULE_TURN_COUNTER));
    CHECK(lp_settings_rule(&s, LP_RULE_MONARCH));
    CHECK(s.brightness == 70);
    CHECK(s.sleep_minutes == 15);
    CHECK(s.dim_when_idle);
    CHECK(!s.stay_awake_in_game);
}

static void picking_a_used_color_swaps_seats(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_seat_color(&s, 0, LP_COLOR_EMERALD));
    CHECK(s.seat_color[0] == LP_COLOR_EMERALD);
    CHECK(s.seat_color[2] == LP_COLOR_INDIGO);
}

static void picking_a_free_color_changes_one_seat(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_seat_color(&s, 1, LP_COLOR_OCEAN));
    CHECK(s.seat_color[1] == LP_COLOR_OCEAN);
    CHECK(s.seat_color[0] == LP_COLOR_INDIGO);
    CHECK(s.seat_color[2] == LP_COLOR_EMERALD);
    CHECK(s.seat_color[3] == LP_COLOR_VIOLET);
}

static void invalid_seat_or_color_is_rejected(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(!lp_settings_set_seat_color(&s, LP_MAX_PLAYERS, LP_COLOR_OCEAN));
    CHECK(!lp_settings_set_seat_color(&s, 0, LP_COLOR_COUNT));
    CHECK(!lp_settings_set_seat_color(NULL, 0, LP_COLOR_OCEAN));
    CHECK(s.seat_color[0] == LP_COLOR_INDIGO);
}

static void layout_depends_on_player_count(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_layout(&s, 2, LP_LAYOUT_SAME_SIDE));
    CHECK(lp_settings_layout(&s, 2) == LP_LAYOUT_SAME_SIDE);
    CHECK(lp_settings_layout(&s, 3) == LP_LAYOUT_FACING);
    CHECK(lp_settings_set_layout(&s, 3, LP_LAYOUT_SAME_SIDE));
    CHECK(lp_settings_layout(&s, 4) == LP_LAYOUT_SAME_SIDE);
}

static void invalid_layout_is_rejected(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(!lp_settings_set_layout(&s, 1, LP_LAYOUT_SAME_SIDE));
    CHECK(!lp_settings_set_layout(&s, LP_MAX_PLAYERS + 1, LP_LAYOUT_SAME_SIDE));
    CHECK(!lp_settings_set_layout(&s, 2, LP_LAYOUT_COUNT));
    CHECK(lp_settings_layout(&s, 2) == LP_LAYOUT_FACING);
    CHECK(lp_settings_layout(&s, 4) == LP_LAYOUT_FACING);
}

static void rules_toggle(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_rule(&s, LP_RULE_POISON, true));
    CHECK(lp_settings_rule(&s, LP_RULE_POISON));
    CHECK(!lp_settings_set_rule(&s, LP_RULE_COUNT, true));
    CHECK(!lp_settings_rule(&s, LP_RULE_COUNT));
    CHECK(!lp_settings_rule(NULL, LP_RULE_POISON));
}

static void brightness_must_be_in_range(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_brightness(&s, LP_BRIGHTNESS_MIN));
    CHECK(s.brightness == LP_BRIGHTNESS_MIN);
    CHECK(lp_settings_set_brightness(&s, LP_BRIGHTNESS_MAX));
    CHECK(!lp_settings_set_brightness(&s, LP_BRIGHTNESS_MIN - 1));
    CHECK(!lp_settings_set_brightness(&s, LP_BRIGHTNESS_MAX + 1));
    CHECK(s.brightness == LP_BRIGHTNESS_MAX);
}

static void sleep_accepts_only_the_listed_options(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
        CHECK(lp_settings_set_sleep_minutes(&s, lp_settings_sleep_option(i)));
        CHECK(s.sleep_minutes == lp_settings_sleep_option(i));
    }
    CHECK(lp_settings_sleep_option(0) == 0);
    CHECK(!lp_settings_set_sleep_minutes(&s, 7));
    CHECK(s.sleep_minutes == lp_settings_sleep_option(LP_SLEEP_OPTION_COUNT - 1));
    CHECK(lp_settings_sleep_option(LP_SLEEP_OPTION_COUNT) == 0);
}

static void defaults_are_valid(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_is_valid(&s));
    CHECK(!lp_settings_is_valid(NULL));
}

static void corrupted_settings_are_invalid(void)
{
    lp_settings_t s;

    lp_settings_defaults(&s);
    s.layout_two = (lp_layout_t)7;
    CHECK(!lp_settings_is_valid(&s));
    CHECK(lp_settings_layout(&s, 2) == LP_LAYOUT_FACING);

    lp_settings_defaults(&s);
    s.layout_multi = (lp_layout_t)-1;
    CHECK(!lp_settings_is_valid(&s));
    CHECK(lp_settings_layout(&s, 4) == LP_LAYOUT_FACING);

    lp_settings_defaults(&s);
    s.seat_color[2] = LP_COLOR_COUNT;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    s.seat_color[3] = s.seat_color[0];
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    s.brightness = 0;
    CHECK(!lp_settings_is_valid(&s));
    s.brightness = LP_BRIGHTNESS_MAX + 1;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    s.sleep_minutes = 7;
    CHECK(!lp_settings_is_valid(&s));
}

static void negative_enums_are_rejected(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(!lp_settings_set_seat_color(&s, 0, (lp_color_t)-1));
    CHECK(!lp_settings_set_rule(&s, (lp_rule_t)-1, true));
    CHECK(!lp_settings_rule(&s, (lp_rule_t)-1));
    CHECK(!lp_settings_set_layout(&s, 2, (lp_layout_t)-1));
    CHECK(lp_settings_is_valid(&s));
}

static void null_settings_are_rejected(void)
{
    lp_settings_defaults(NULL);
    CHECK(!lp_settings_set_layout(NULL, 2, LP_LAYOUT_FACING));
    CHECK(lp_settings_layout(NULL, 2) == LP_LAYOUT_FACING);
    CHECK(!lp_settings_set_rule(NULL, LP_RULE_POISON, true));
    CHECK(!lp_settings_set_brightness(NULL, 50));
    CHECK(!lp_settings_set_sleep_minutes(NULL, 5));
}

static void own_color_changes_nothing(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_seat_color(&s, 1, LP_COLOR_CRIMSON));
    CHECK(s.seat_color[0] == LP_COLOR_INDIGO);
    CHECK(s.seat_color[1] == LP_COLOR_CRIMSON);
    CHECK(s.seat_color[2] == LP_COLOR_EMERALD);
    CHECK(s.seat_color[3] == LP_COLOR_VIOLET);
}

static void seats_stay_unique_after_many_swaps(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    for (int i = 0; i < 100; i++) {
        lp_settings_set_seat_color(&s, (uint8_t)(i % LP_MAX_PLAYERS), (lp_color_t)((i * 3) % LP_COLOR_COUNT));
        CHECK(lp_settings_is_valid(&s));
    }
}

int main(void)
{
    defaults_match_the_design();
    picking_a_used_color_swaps_seats();
    picking_a_free_color_changes_one_seat();
    invalid_seat_or_color_is_rejected();
    layout_depends_on_player_count();
    invalid_layout_is_rejected();
    rules_toggle();
    brightness_must_be_in_range();
    sleep_accepts_only_the_listed_options();
    defaults_are_valid();
    corrupted_settings_are_invalid();
    negative_enums_are_rejected();
    null_settings_are_rejected();
    own_color_changes_nothing();
    seats_stay_unique_after_many_swaps();
    puts("settings tests passed");
    return 0;
}
