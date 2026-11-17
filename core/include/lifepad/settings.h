/* User preferences: seat colors, layouts, rules and display. Plain data, no UI or hardware code. */
#ifndef LIFEPAD_SETTINGS_H
#define LIFEPAD_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/game.h"

/* Palette names; the UI theme owns their RGB values. */
typedef enum {
    LP_COLOR_INDIGO,
    LP_COLOR_CRIMSON,
    LP_COLOR_EMERALD,
    LP_COLOR_VIOLET,
    LP_COLOR_COPPER,
    LP_COLOR_OCEAN,
    LP_COLOR_ROSE,
    LP_COLOR_GRAPHITE,
    LP_COLOR_COUNT
} lp_color_t;

typedef enum {
    LP_LAYOUT_FACING,    /* the far side is flipped for the players sitting across */
    LP_LAYOUT_SAME_SIDE, /* every panel upright */
    LP_LAYOUT_COUNT
} lp_layout_t;

typedef enum {
    LP_RULE_POISON,
    LP_RULE_COMMANDER_DAMAGE,
    LP_RULE_DAMAGE_LOWERS_LIFE,
    LP_RULE_TURN_COUNTER,
    LP_RULE_MONARCH,
    LP_RULE_COUNT
} lp_rule_t;

#define LP_BRIGHTNESS_MIN 10
#define LP_BRIGHTNESS_MAX 100
#define LP_SLEEP_OPTION_COUNT 4

typedef struct {
    lp_color_t seat_color[LP_MAX_PLAYERS];
    lp_layout_t layout_two;   /* 2 players */
    lp_layout_t layout_multi; /* 3 or 4 players */
    bool rules[LP_RULE_COUNT];
    uint8_t brightness;       /* percent */
    uint8_t sleep_minutes;    /* 0 = never */
    bool dim_when_idle;
    bool stay_awake_in_game;
} lp_settings_t;

/* Fills `settings` with the defaults. Does nothing if `settings` is NULL. */
void lp_settings_defaults(lp_settings_t *settings);

/* Whether every field holds an allowed value: colors in range and different per seat, layouts,
 * brightness in range and a listed sleep option. Use it on settings loaded from storage. False for NULL. */
bool lp_settings_is_valid(const lp_settings_t *settings);

/* Gives `seat` the color `color`; a seat that already had it gets `seat`'s old color, so seats
 * never share one. Returns false (nothing changed) for an invalid seat or color. */
bool lp_settings_set_seat_color(lp_settings_t *settings, uint8_t seat, lp_color_t color);

/* Layout used for `players` (2, or 3-4). Returns LP_LAYOUT_FACING for an invalid count or an
 * out-of-range stored value. */
lp_layout_t lp_settings_layout(const lp_settings_t *settings, uint8_t players);

/* Sets the layout used for `players` (2, or 3-4). Returns false for an invalid count or layout. */
bool lp_settings_set_layout(lp_settings_t *settings, uint8_t players, lp_layout_t layout);

/* Whether `rule` is on; false for an invalid rule. */
bool lp_settings_rule(const lp_settings_t *settings, lp_rule_t rule);

/* Turns `rule` on or off. Returns false for an invalid rule. */
bool lp_settings_set_rule(lp_settings_t *settings, lp_rule_t rule, bool on);

/* Sets the brightness in percent. Returns false unless it is in LP_BRIGHTNESS_MIN..LP_BRIGHTNESS_MAX. */
bool lp_settings_set_brightness(lp_settings_t *settings, uint8_t percent);

/* The `index`-th sleep option in minutes (0 = never), or 0 for an index out of range. */
uint8_t lp_settings_sleep_option(uint8_t index);

/* Sets the sleep time. Returns false unless `minutes` is one of the sleep options. */
bool lp_settings_set_sleep_minutes(lp_settings_t *settings, uint8_t minutes);

#endif
