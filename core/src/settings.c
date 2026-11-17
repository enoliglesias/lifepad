#include "lifepad/settings.h"

#include <stddef.h>

static const uint8_t k_sleep_options[LP_SLEEP_OPTION_COUNT] = {0, 5, 15, 30};

/* Enum underlying types are implementation-defined, so unsigned compares also catch negatives. */
static bool is_color(lp_color_t color)
{
    return (unsigned)color < (unsigned)LP_COLOR_COUNT;
}

static bool is_layout(lp_layout_t layout)
{
    return (unsigned)layout < (unsigned)LP_LAYOUT_COUNT;
}

static bool is_rule(lp_rule_t rule)
{
    return (unsigned)rule < (unsigned)LP_RULE_COUNT;
}

void lp_settings_defaults(lp_settings_t *settings)
{
    if (settings == NULL) {
        return;
    }
    *settings = (lp_settings_t){
        .seat_color = {LP_COLOR_INDIGO, LP_COLOR_CRIMSON, LP_COLOR_EMERALD, LP_COLOR_VIOLET},
        .layout_two = LP_LAYOUT_FACING,
        .layout_multi = LP_LAYOUT_FACING,
        .rules = {
            [LP_RULE_POISON] = false,
            [LP_RULE_COMMANDER_DAMAGE] = true,
            [LP_RULE_DAMAGE_LOWERS_LIFE] = true,
            [LP_RULE_TURN_COUNTER] = true,
            [LP_RULE_MONARCH] = true,
        },
        .brightness = 70,
        .sleep_minutes = 15,
        .dim_when_idle = true,
        .stay_awake_in_game = false,
    };
}

bool lp_settings_set_seat_color(lp_settings_t *settings, uint8_t seat, lp_color_t color)
{
    if (settings == NULL || seat >= LP_MAX_PLAYERS || !is_color(color)) {
        return false;
    }
    for (uint8_t other = 0; other < LP_MAX_PLAYERS; other++) {
        if (other != seat && settings->seat_color[other] == color) {
            settings->seat_color[other] = settings->seat_color[seat];
        }
    }
    settings->seat_color[seat] = color;
    return true;
}

static bool is_sleep_option(uint8_t minutes)
{
    for (uint8_t i = 0; i < LP_SLEEP_OPTION_COUNT; i++) {
        if (k_sleep_options[i] == minutes) {
            return true;
        }
    }
    return false;
}

bool lp_settings_is_valid(const lp_settings_t *settings)
{
    if (settings == NULL || !is_layout(settings->layout_two) || !is_layout(settings->layout_multi) ||
        settings->brightness < LP_BRIGHTNESS_MIN || settings->brightness > LP_BRIGHTNESS_MAX ||
        !is_sleep_option(settings->sleep_minutes)) {
        return false;
    }
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        if (!is_color(settings->seat_color[seat])) {
            return false;
        }
        for (uint8_t other = 0; other < seat; other++) {
            if (settings->seat_color[other] == settings->seat_color[seat]) {
                return false;
            }
        }
    }
    return true;
}

/* 0 for 2 players, 1 for 3-4, -1 for any other count. */
static int layout_group(uint8_t players)
{
    if (players == 2) {
        return 0;
    }
    return players >= 3 && players <= LP_MAX_PLAYERS ? 1 : -1;
}

lp_layout_t lp_settings_layout(const lp_settings_t *settings, uint8_t players)
{
    const int group = layout_group(players);
    if (settings == NULL || group < 0) {
        return LP_LAYOUT_FACING;
    }
    const lp_layout_t stored = group == 0 ? settings->layout_two : settings->layout_multi;
    return is_layout(stored) ? stored : LP_LAYOUT_FACING;
}

bool lp_settings_set_layout(lp_settings_t *settings, uint8_t players, lp_layout_t layout)
{
    const int group = layout_group(players);
    if (settings == NULL || group < 0 || !is_layout(layout)) {
        return false;
    }
    if (group == 0) {
        settings->layout_two = layout;
    } else {
        settings->layout_multi = layout;
    }
    return true;
}

bool lp_settings_rule(const lp_settings_t *settings, lp_rule_t rule)
{
    return settings != NULL && is_rule(rule) && settings->rules[rule];
}

bool lp_settings_set_rule(lp_settings_t *settings, lp_rule_t rule, bool on)
{
    if (settings == NULL || !is_rule(rule)) {
        return false;
    }
    settings->rules[rule] = on;
    return true;
}

bool lp_settings_set_brightness(lp_settings_t *settings, uint8_t percent)
{
    if (settings == NULL || percent < LP_BRIGHTNESS_MIN || percent > LP_BRIGHTNESS_MAX) {
        return false;
    }
    settings->brightness = percent;
    return true;
}

uint8_t lp_settings_sleep_option(uint8_t index)
{
    return index < LP_SLEEP_OPTION_COUNT ? k_sleep_options[index] : 0;
}

bool lp_settings_set_sleep_minutes(lp_settings_t *settings, uint8_t minutes)
{
    if (settings == NULL || !is_sleep_option(minutes)) {
        return false;
    }
    settings->sleep_minutes = minutes;
    return true;
}
