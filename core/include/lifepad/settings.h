/* User preferences: seat colors, layouts, rules and display. Plain data, no UI or hardware code. */
#ifndef LIFEPAD_SETTINGS_H
#define LIFEPAD_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#include "lifepad/game.h"

/* Palette names; the UI theme owns their RGB values. */
typedef enum {
    LP_COLOR_BLUE,
    LP_COLOR_RED,
    LP_COLOR_GREEN,
    LP_COLOR_VIOLET,
    LP_COLOR_AMBER,
    LP_COLOR_TEAL,
    LP_COLOR_PINK,
    LP_COLOR_SLATE,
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
    LP_RULE_TURN_TIMER, /* per-turn clock on the hub */
    LP_RULE_COMMANDER_TAX, /* the tax chip on Commander panels */
    LP_RULE_COUNT
} lp_rule_t;

/* Where the Monarch's crown shows on a player panel. */
typedef enum {
    LP_CROWN_CHIP,   /* a chip first in the counters row */
    LP_CROWN_NAME,   /* inside the name pill, before the name */
    LP_CROWN_CORNER, /* the panel's top corner away from the hub */
    LP_CROWN_COUNT
} lp_crown_t;

/* What the buzzer plays (lifepad/sound.h). */
typedef enum {
    LP_SOUND_OFF,
    LP_SOUND_ALERTS, /* reminders, players out, the winner */
    LP_SOUND_ALL,    /* also End turn, First player, holds, dice and coin */
    LP_SOUND_LEVEL_COUNT
} lp_sound_level_t;

/* The language of every screen. */
typedef enum {
    LP_LANGUAGE_ENGLISH,
    LP_LANGUAGE_SPANISH,
    LP_LANGUAGE_COUNT
} lp_language_t;

#define LP_BRIGHTNESS_MIN 10
#define LP_BRIGHTNESS_MAX 100
#define LP_SLEEP_OPTION_COUNT 4
#define LP_HOLD_STEP_OPTION_COUNT 3

/* Saved player names: up to LP_NAME_MAX_CHARS characters from A-Z, Ñ, '-' and space, in UTF-8
 * (Ñ takes two bytes), NUL-terminated. An empty slot holds "". */
#define LP_NAME_SLOTS 8
#define LP_NAME_MAX_CHARS 8
#define LP_NAME_SIZE (2 * LP_NAME_MAX_CHARS + 1)

/* A seat with no saved name; the UI shows "Player N". */
#define LP_NO_NAME UINT8_MAX

typedef struct {
    lp_color_t seat_color[LP_MAX_PLAYERS];
    lp_layout_t layout_two;   /* 2 players */
    lp_layout_t layout_multi; /* 3 or 4 players */
    lp_crown_t crown;
    lp_language_t language;
    bool rules[LP_RULE_COUNT];
    uint8_t hold_step;        /* life change per repeat while a life zone is held */
    uint8_t brightness;       /* percent */
    uint8_t sleep_minutes;    /* 0 = never */
    bool dim_when_idle;
    bool stay_awake_in_game;
    bool match_play;          /* Standard games start a best-of-three match (the Play page's switch) */
    char names[LP_NAME_SLOTS][LP_NAME_SIZE];
    uint8_t seat_name[LP_MAX_PLAYERS]; /* slot in `names`, or LP_NO_NAME */
    /* lp_sound_level_t. In what was padding: a version 12 save has the same layout and loads with it off (save.c). */
    uint8_t sound;
    /* A battery is plugged into the board, which cannot tell while USB is (knowledge/domain/battery.md). Off by
     * default. After `sound`, in what was padding: version 12 and 13 saves have the same layout and load with it
     * off (save.c). */
    bool battery_fitted;
} lp_settings_t;

/* Fills `settings` with the defaults (English, the crown in the name pill). Does nothing if `settings` is NULL. */
void lp_settings_defaults(lp_settings_t *settings);

/* Whether every field holds an allowed value: colors in range and different per seat, layouts,
 * crown placement, language, brightness in range, listed sleep and hold-step options, bools stored as 0 or 1, well-formed names,
 * and seat names that point at different, non-empty slots. Use it on settings loaded from storage. False for NULL. */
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

/* Sets where the Monarch's crown shows. Returns false (nothing changed) for an invalid placement. */
bool lp_settings_set_crown(lp_settings_t *settings, lp_crown_t crown);

/* Sets what the buzzer plays. Returns false (nothing changed) for NULL or an invalid level. */
bool lp_settings_set_sound(lp_settings_t *settings, lp_sound_level_t level);

/* Sets the language of every screen. Returns false (nothing changed) for an invalid language or NULL settings. */
bool lp_settings_set_language(lp_settings_t *settings, lp_language_t language);

/* Sets the brightness in percent. Returns false unless it is in LP_BRIGHTNESS_MIN..LP_BRIGHTNESS_MAX. */
bool lp_settings_set_brightness(lp_settings_t *settings, uint8_t percent);

/* The `index`-th sleep option in minutes (0 = never), or 0 for an index out of range. */
uint8_t lp_settings_sleep_option(uint8_t index);

/* Sets the sleep time. Returns false unless `minutes` is one of the sleep options. */
bool lp_settings_set_sleep_minutes(lp_settings_t *settings, uint8_t minutes);

/* The `index`-th hold step option (1, 5, 10), or 0 for an index out of range. */
uint8_t lp_settings_hold_step_option(uint8_t index);

/* Sets the hold step. Returns false unless `step` is one of the hold step options. */
bool lp_settings_set_hold_step(lp_settings_t *settings, uint8_t step);

/* Stores `text` in a saved-name slot after trimming leading and trailing spaces. An empty result
 * frees the slot and gives every seat that used it LP_NO_NAME. Returns false (nothing changed) for an
 * invalid slot, NULL text, a character outside the name set, or more than LP_NAME_MAX_CHARS. */
bool lp_settings_set_name(lp_settings_t *settings, uint8_t slot, const char *text);

/* Whether `name` is a stored name: NUL-terminated within LP_NAME_SIZE bytes, without leading or trailing
 * spaces, from the name set and at most LP_NAME_MAX_CHARS characters. "" is valid; NULL is not. */
bool lp_settings_is_stored_name(const char *name);

/* A saved name, or "" for an empty or invalid slot. Never NULL. */
const char *lp_settings_name(const lp_settings_t *settings, uint8_t slot);

/* Shows saved name `slot` for `seat`, or the default with LP_NO_NAME. A seat that had `slot` goes back
 * to LP_NO_NAME, so seats never share a name. Returns false for an invalid seat, or a slot that is
 * out of range or empty. */
bool lp_settings_set_seat_name(lp_settings_t *settings, uint8_t seat, uint8_t slot);

/* The name shown for `seat`, or "" for the default ("Player N") and invalid seats. Never NULL. */
const char *lp_settings_seat_name(const lp_settings_t *settings, uint8_t seat);

#endif
