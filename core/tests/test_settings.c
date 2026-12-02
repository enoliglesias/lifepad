#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    CHECK(s.seat_color[0] == LP_COLOR_RED);
    CHECK(s.seat_color[1] == LP_COLOR_BLUE);
    CHECK(s.seat_color[2] == LP_COLOR_GREEN);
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
    CHECK(!s.match_play);
}

static void picking_a_used_color_swaps_seats(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_seat_color(&s, 0, LP_COLOR_GREEN));
    CHECK(s.seat_color[0] == LP_COLOR_GREEN);
    CHECK(s.seat_color[2] == LP_COLOR_RED);
}

static void picking_a_free_color_changes_one_seat(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_seat_color(&s, 1, LP_COLOR_TEAL));
    CHECK(s.seat_color[1] == LP_COLOR_TEAL);
    CHECK(s.seat_color[0] == LP_COLOR_RED);
    CHECK(s.seat_color[2] == LP_COLOR_GREEN);
    CHECK(s.seat_color[3] == LP_COLOR_VIOLET);
}

static void invalid_seat_or_color_is_rejected(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(!lp_settings_set_seat_color(&s, LP_MAX_PLAYERS, LP_COLOR_TEAL));
    CHECK(!lp_settings_set_seat_color(&s, 0, LP_COLOR_COUNT));
    CHECK(!lp_settings_set_seat_color(NULL, 0, LP_COLOR_TEAL));
    CHECK(s.seat_color[0] == LP_COLOR_RED);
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
    CHECK(lp_settings_set_seat_color(&s, 1, LP_COLOR_BLUE));
    CHECK(s.seat_color[0] == LP_COLOR_RED);
    CHECK(s.seat_color[1] == LP_COLOR_BLUE);
    CHECK(s.seat_color[2] == LP_COLOR_GREEN);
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

static void new_defaults_match_the_design(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(s.hold_step == 5);
    CHECK(lp_settings_rule(&s, LP_RULE_TURN_TIMER));
    CHECK(lp_settings_rule(&s, LP_RULE_COMMANDER_TAX));
    for (uint8_t slot = 0; slot < LP_NAME_SLOTS; slot++) {
        CHECK(strcmp(lp_settings_name(&s, slot), "") == 0);
    }
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        CHECK(s.seat_name[seat] == LP_NO_NAME);
        CHECK(strcmp(lp_settings_seat_name(&s, seat), "") == 0);
    }
}

static void hold_step_accepts_only_the_listed_options(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_hold_step_option(0) == 1);
    CHECK(lp_settings_hold_step_option(1) == 5);
    CHECK(lp_settings_hold_step_option(2) == 10);
    CHECK(lp_settings_hold_step_option(LP_HOLD_STEP_OPTION_COUNT) == 0);
    CHECK(lp_settings_set_hold_step(&s, 10));
    CHECK(s.hold_step == 10);
    CHECK(lp_settings_set_hold_step(&s, 1));
    CHECK(!lp_settings_set_hold_step(&s, 0));
    CHECK(!lp_settings_set_hold_step(&s, 7));
    CHECK(!lp_settings_set_hold_step(NULL, 5));
    CHECK(s.hold_step == 1);
}

static void crown_defaults_to_the_name_pill_and_accepts_only_placements(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(s.crown == LP_CROWN_NAME);
    CHECK(lp_settings_set_crown(&s, LP_CROWN_CORNER));
    CHECK(s.crown == LP_CROWN_CORNER);
    CHECK(lp_settings_set_crown(&s, LP_CROWN_NAME));
    CHECK(s.crown == LP_CROWN_NAME);
    CHECK(!lp_settings_set_crown(&s, LP_CROWN_COUNT));
    CHECK(!lp_settings_set_crown(&s, (lp_crown_t)-1));
    CHECK(!lp_settings_set_crown(NULL, LP_CROWN_CHIP));
    CHECK(s.crown == LP_CROWN_NAME);
    CHECK(lp_settings_is_valid(&s));
}

static void names_are_trimmed_and_stored(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_name(&s, 0, "  ANA "));
    CHECK(strcmp(lp_settings_name(&s, 0), "ANA") == 0);
    CHECK(lp_settings_set_name(&s, 7, "ANA MARI"));
    CHECK(strcmp(lp_settings_name(&s, 7), "ANA MARI") == 0);
    CHECK(lp_settings_set_name(&s, 1, "PE\xC3\x91" "A-LUZ"));
    CHECK(strcmp(lp_settings_name(&s, 1), "PE\xC3\x91" "A-LUZ") == 0);
    CHECK(lp_settings_is_valid(&s));
}

static void names_reject_bad_text(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(lp_settings_set_name(&s, 0, "ANA"));
    CHECK(!lp_settings_set_name(&s, 0, "ana"));
    CHECK(!lp_settings_set_name(&s, 0, "AN4"));
    CHECK(!lp_settings_set_name(&s, 0, "ABCDEFGHI"));
    CHECK(!lp_settings_set_name(&s, 0, "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91"));
    CHECK(!lp_settings_set_name(&s, 0, "\xC3\xB1"));
    CHECK(!lp_settings_set_name(&s, 0, "\xC3"));
    CHECK(!lp_settings_set_name(&s, 0, NULL));
    CHECK(!lp_settings_set_name(&s, LP_NAME_SLOTS, "ANA"));
    CHECK(!lp_settings_set_name(NULL, 0, "ANA"));
    CHECK(strcmp(lp_settings_name(&s, 0), "ANA") == 0);
    CHECK(strcmp(lp_settings_name(&s, LP_NAME_SLOTS), "") == 0);
    CHECK(strcmp(lp_settings_name(NULL, 0), "") == 0);
}

static void eight_characters_fit_even_with_long_letters(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    const char *eight = "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91";
    CHECK(lp_settings_set_name(&s, 2, eight));
    CHECK(strcmp(lp_settings_name(&s, 2), eight) == 0);
    CHECK(lp_settings_set_name(&s, 3, "  ABCDEFGH  "));
    CHECK(strcmp(lp_settings_name(&s, 3), "ABCDEFGH") == 0);
}

static void seats_take_saved_names(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    lp_settings_set_name(&s, 0, "ANA");
    lp_settings_set_name(&s, 1, "LUIS");
    CHECK(lp_settings_set_seat_name(&s, 2, 1));
    CHECK(strcmp(lp_settings_seat_name(&s, 2), "LUIS") == 0);
    CHECK(lp_settings_set_seat_name(&s, 0, 1));
    CHECK(strcmp(lp_settings_seat_name(&s, 0), "LUIS") == 0);
    CHECK(strcmp(lp_settings_seat_name(&s, 2), "") == 0);
    CHECK(lp_settings_set_seat_name(&s, 0, LP_NO_NAME));
    CHECK(strcmp(lp_settings_seat_name(&s, 0), "") == 0);
    CHECK(lp_settings_is_valid(&s));
}

static void seat_names_reject_bad_input(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    lp_settings_set_name(&s, 0, "ANA");
    CHECK(!lp_settings_set_seat_name(&s, 0, 1));
    CHECK(!lp_settings_set_seat_name(&s, 0, LP_NAME_SLOTS));
    CHECK(!lp_settings_set_seat_name(&s, LP_MAX_PLAYERS, 0));
    CHECK(!lp_settings_set_seat_name(NULL, 0, 0));
    CHECK(s.seat_name[0] == LP_NO_NAME);
    CHECK(strcmp(lp_settings_seat_name(&s, LP_MAX_PLAYERS), "") == 0);
    CHECK(strcmp(lp_settings_seat_name(NULL, 0), "") == 0);
}

static void clearing_a_name_frees_its_seats(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    lp_settings_set_name(&s, 4, "IRENE");
    lp_settings_set_seat_name(&s, 3, 4);
    CHECK(lp_settings_set_name(&s, 4, "   "));
    CHECK(strcmp(lp_settings_name(&s, 4), "") == 0);
    CHECK(s.seat_name[3] == LP_NO_NAME);
    CHECK(lp_settings_is_valid(&s));
}

static void renaming_keeps_the_seat(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    lp_settings_set_name(&s, 0, "ANA");
    lp_settings_set_seat_name(&s, 1, 0);
    lp_settings_set_name(&s, 0, "ANABEL");
    CHECK(strcmp(lp_settings_seat_name(&s, 1), "ANABEL") == 0);
}

static void corrupted_new_fields_are_invalid(void)
{
    lp_settings_t s;

    lp_settings_defaults(&s);
    s.hold_step = 3;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    s.crown = LP_CROWN_COUNT;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    memset(&s.crown, 0xFF, sizeof s.crown);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    memset(s.names[0], 'A', LP_NAME_SIZE);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    memcpy(s.names[1], "bad", 4);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    memcpy(s.names[1], " ANA", 5);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    s.seat_name[0] = LP_NAME_SLOTS;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    s.seat_name[0] = 2;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    lp_settings_set_name(&s, 2, "ANA");
    s.seat_name[0] = 2;
    s.seat_name[1] = 2;
    CHECK(!lp_settings_is_valid(&s));
}

/* Writes a byte that is neither 0 nor 1 into a bool, as a corrupted blob from storage would. */
static void poke(bool *flag, unsigned char value)
{
    memcpy(flag, &value, 1);
}

static void bool_bytes_other_than_0_or_1_are_invalid(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    poke(&s.rules[LP_RULE_MONARCH], 2);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    poke(&s.dim_when_idle, 0xFF);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    poke(&s.stay_awake_in_game, 2);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    poke(&s.match_play, 2);
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    poke(&s.battery_fitted, 2);
    CHECK(!lp_settings_is_valid(&s));
}

/* The board cannot tell a battery from none on USB, so nothing claims one until the user says so. */
static void the_battery_defaults_to_not_fitted(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(!s.battery_fitted);
    s.battery_fitted = true;
    CHECK(lp_settings_is_valid(&s));
}

static void sound_defaults_to_off_and_accepts_only_levels(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(s.sound == LP_SOUND_OFF);
    CHECK(lp_settings_set_sound(&s, LP_SOUND_ALL));
    CHECK(s.sound == LP_SOUND_ALL);
    CHECK(lp_settings_is_valid(&s));
    CHECK(lp_settings_set_sound(&s, LP_SOUND_OFF));
    CHECK(s.sound == LP_SOUND_OFF);
    CHECK(lp_settings_set_sound(&s, LP_SOUND_ALERTS));
    CHECK(s.sound == LP_SOUND_ALERTS);
    CHECK(!lp_settings_set_sound(&s, LP_SOUND_LEVEL_COUNT));
    CHECK(!lp_settings_set_sound(&s, (lp_sound_level_t)-1));
    CHECK(!lp_settings_set_sound(NULL, LP_SOUND_ALL));
    CHECK(s.sound == LP_SOUND_ALERTS);
}

static void corrupted_sound_is_invalid(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    s.sound = LP_SOUND_LEVEL_COUNT;
    CHECK(!lp_settings_is_valid(&s));
    s.sound = 0xFF;
    CHECK(!lp_settings_is_valid(&s));
}

static void overlong_name_input_is_rejected(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    char input[8 * LP_NAME_SIZE];
    memset(input, ' ', sizeof input - 1);
    input[sizeof input - 1] = '\0';
    input[3] = 'A';
    CHECK(!lp_settings_set_name(&s, 0, input));
    CHECK(strcmp(lp_settings_name(&s, 0), "") == 0);
}

static void bytes_after_a_name_are_ignored(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    lp_settings_set_name(&s, 0, "ANA");
    s.names[0][LP_NAME_SIZE - 1] = 'Z';
    CHECK(lp_settings_is_valid(&s));
}

static void language_defaults_to_english_and_accepts_only_languages(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    CHECK(s.language == LP_LANGUAGE_ENGLISH);
    CHECK(lp_settings_set_language(&s, LP_LANGUAGE_SPANISH));
    CHECK(s.language == LP_LANGUAGE_SPANISH);
    CHECK(lp_settings_is_valid(&s));
    CHECK(!lp_settings_set_language(&s, LP_LANGUAGE_COUNT));
    CHECK(!lp_settings_set_language(&s, (lp_language_t)-1));
    CHECK(!lp_settings_set_language(NULL, LP_LANGUAGE_ENGLISH));
    CHECK(s.language == LP_LANGUAGE_SPANISH);
}

static void corrupted_language_is_invalid(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    s.language = LP_LANGUAGE_COUNT;
    CHECK(!lp_settings_is_valid(&s));

    lp_settings_defaults(&s);
    memset(&s.language, 0xFF, sizeof s.language);
    CHECK(!lp_settings_is_valid(&s));
}

static void stored_names_are_checked(void)
{
    CHECK(lp_settings_is_stored_name(""));
    CHECK(lp_settings_is_stored_name("ANA"));
    CHECK(lp_settings_is_stored_name("ANA MARI"));
    CHECK(lp_settings_is_stored_name("I\xC3\x91IGO"));
    CHECK(!lp_settings_is_stored_name(" ANA"));
    CHECK(!lp_settings_is_stored_name("ANA "));
    CHECK(!lp_settings_is_stored_name("ana"));
    CHECK(!lp_settings_is_stored_name("ABCDEFGHI"));
    CHECK(!lp_settings_is_stored_name(NULL));
    char full[LP_NAME_SIZE];
    memset(full, 'A', sizeof full);
    CHECK(!lp_settings_is_stored_name(full));
}

int main(void)
{
    stored_names_are_checked();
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
    new_defaults_match_the_design();
    hold_step_accepts_only_the_listed_options();
    crown_defaults_to_the_name_pill_and_accepts_only_placements();
    names_are_trimmed_and_stored();
    names_reject_bad_text();
    eight_characters_fit_even_with_long_letters();
    seats_take_saved_names();
    seat_names_reject_bad_input();
    clearing_a_name_frees_its_seats();
    renaming_keeps_the_seat();
    corrupted_new_fields_are_invalid();
    bool_bytes_other_than_0_or_1_are_invalid();
    the_battery_defaults_to_not_fitted();
    sound_defaults_to_off_and_accepts_only_levels();
    corrupted_sound_is_invalid();
    overlong_name_input_is_rejected();
    bytes_after_a_name_are_ignored();
    language_defaults_to_english_and_accepts_only_languages();
    corrupted_language_is_invalid();
    puts("settings tests passed");
    return 0;
}
