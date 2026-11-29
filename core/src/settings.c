#include "lifepad/settings.h"

#include <stddef.h>
#include <string.h>

static const uint8_t k_sleep_options[LP_SLEEP_OPTION_COUNT] = {0, 5, 15, 30};
static const uint8_t k_hold_step_options[LP_HOLD_STEP_OPTION_COUNT] = {1, 5, 10};

/* UTF-8 for U+00D1 LATIN CAPITAL LETTER N WITH TILDE. */
#define N_TILDE_LEAD 0xC3
#define N_TILDE_TRAIL 0x91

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

static bool is_crown(lp_crown_t crown)
{
    return (unsigned)crown < (unsigned)LP_CROWN_COUNT;
}

static bool is_language(lp_language_t language)
{
    return (unsigned)language < (unsigned)LP_LANGUAGE_COUNT;
}

void lp_settings_defaults(lp_settings_t *settings)
{
    if (settings == NULL) {
        return;
    }
    *settings = (lp_settings_t){
        /* A game of N players uses the first N seats. With four, the table matches the logo, and the two pairs
         * that red-green color blindness confuses (red/green, blue/violet) sit diagonally. */
        .seat_color = {LP_COLOR_RED, LP_COLOR_BLUE, LP_COLOR_GREEN, LP_COLOR_VIOLET},
        .layout_two = LP_LAYOUT_FACING,
        .layout_multi = LP_LAYOUT_FACING,
        .rules = {
            [LP_RULE_POISON] = false,
            [LP_RULE_COMMANDER_DAMAGE] = true,
            [LP_RULE_DAMAGE_LOWERS_LIFE] = true,
            [LP_RULE_TURN_COUNTER] = true,
            [LP_RULE_MONARCH] = true,
            [LP_RULE_TURN_TIMER] = true,
            [LP_RULE_COMMANDER_TAX] = true,
        },
        .crown = LP_CROWN_NAME,
        /* The playgroup the board was made for speaks Spanish; English is one tap away in Display. */
        .language = LP_LANGUAGE_SPANISH,
        .hold_step = 5,
        .brightness = 70,
        .sleep_minutes = 15,
        .dim_when_idle = true,
        .stay_awake_in_game = false,
        .match_play = false,
        .seat_name = {LP_NO_NAME, LP_NO_NAME, LP_NO_NAME, LP_NO_NAME},
        .sound = LP_SOUND_OFF,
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

static bool is_hold_step_option(uint8_t step)
{
    for (uint8_t i = 0; i < LP_HOLD_STEP_OPTION_COUNT; i++) {
        if (k_hold_step_options[i] == step) {
            return true;
        }
    }
    return false;
}

/* Number of name characters in bytes [0, len), or -1 if any byte is outside the name set. */
static int count_name_chars(const unsigned char *text, size_t len)
{
    int chars = 0;
    for (size_t i = 0; i < len; i++) {
        const unsigned char c = text[i];
        if (c == N_TILDE_LEAD && i + 1 < len && text[i + 1] == N_TILDE_TRAIL) {
            i++;
        } else if (!((c >= 'A' && c <= 'Z') || c == '-' || c == ' ')) {
            return -1;
        }
        chars++;
    }
    return chars;
}

/* Length of a NUL-terminated string, scanning at most `max` bytes (returns `max` if no NUL). */
static size_t bounded_len(const char *text, size_t max)
{
    size_t len = 0;
    while (len < max && text[len] != '\0') {
        len++;
    }
    return len;
}

bool lp_settings_is_stored_name(const char *name)
{
    if (name == NULL) {
        return false;
    }
    const size_t len = bounded_len(name, LP_NAME_SIZE);
    if (len == LP_NAME_SIZE) {
        return false;
    }
    if (len == 0) {
        return true;
    }
    const int chars = count_name_chars((const unsigned char *)name, len);
    return chars > 0 && chars <= LP_NAME_MAX_CHARS && name[0] != ' ' && name[len - 1] != ' ';
}

/* A bool from storage may hold any byte, and reading anything but 0 or 1 as bool is undefined, so it
 * is inspected as a byte. */
static bool is_bool_byte(const bool *flag)
{
    unsigned char value;
    memcpy(&value, flag, 1);
    return value <= 1;
}

static bool bools_are_valid(const lp_settings_t *settings)
{
    for (int rule = 0; rule < LP_RULE_COUNT; rule++) {
        if (!is_bool_byte(&settings->rules[rule])) {
            return false;
        }
    }
    return is_bool_byte(&settings->dim_when_idle) && is_bool_byte(&settings->stay_awake_in_game) &&
           is_bool_byte(&settings->match_play) && settings->sound < LP_SOUND_LEVEL_COUNT;
}

static bool seat_names_are_valid(const lp_settings_t *settings)
{
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        const uint8_t slot = settings->seat_name[seat];
        if (slot == LP_NO_NAME) {
            continue;
        }
        if (slot >= LP_NAME_SLOTS || settings->names[slot][0] == '\0') {
            return false;
        }
        for (uint8_t other = 0; other < seat; other++) {
            if (settings->seat_name[other] == slot) {
                return false;
            }
        }
    }
    return true;
}

bool lp_settings_is_valid(const lp_settings_t *settings)
{
    if (settings == NULL || !is_layout(settings->layout_two) || !is_layout(settings->layout_multi) ||
        !is_crown(settings->crown) || !is_language(settings->language) || settings->brightness < LP_BRIGHTNESS_MIN ||
        settings->brightness > LP_BRIGHTNESS_MAX || !is_sleep_option(settings->sleep_minutes) || !is_hold_step_option(settings->hold_step) ||
        !bools_are_valid(settings)) {
        return false;
    }
    for (uint8_t slot = 0; slot < LP_NAME_SLOTS; slot++) {
        if (!lp_settings_is_stored_name(settings->names[slot])) {
            return false;
        }
    }
    if (!seat_names_are_valid(settings)) {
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

bool lp_settings_set_sound(lp_settings_t *settings, lp_sound_level_t level)
{
    if (settings == NULL || (unsigned)level >= LP_SOUND_LEVEL_COUNT) {
        return false;
    }
    settings->sound = (uint8_t)level;
    return true;
}

bool lp_settings_set_crown(lp_settings_t *settings, lp_crown_t crown)
{
    if (settings == NULL || !is_crown(crown)) {
        return false;
    }
    settings->crown = crown;
    return true;
}

bool lp_settings_set_language(lp_settings_t *settings, lp_language_t language)
{
    if (settings == NULL || !is_language(language)) {
        return false;
    }
    settings->language = language;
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

uint8_t lp_settings_hold_step_option(uint8_t index)
{
    return index < LP_HOLD_STEP_OPTION_COUNT ? k_hold_step_options[index] : 0;
}

bool lp_settings_set_hold_step(lp_settings_t *settings, uint8_t step)
{
    if (settings == NULL || !is_hold_step_option(step)) {
        return false;
    }
    settings->hold_step = step;
    return true;
}

/* Longest input worth scanning: a full name surrounded by spaces never comes close. */
#define NAME_INPUT_MAX (4 * LP_NAME_SIZE)

bool lp_settings_set_name(lp_settings_t *settings, uint8_t slot, const char *text)
{
    if (settings == NULL || slot >= LP_NAME_SLOTS || text == NULL) {
        return false;
    }
    size_t end = bounded_len(text, NAME_INPUT_MAX);
    if (end == NAME_INPUT_MAX) {
        return false;
    }
    size_t start = 0;
    while (start < end && text[start] == ' ') {
        start++;
    }
    while (end > start && text[end - 1] == ' ') {
        end--;
    }
    const size_t len = end - start;
    if (len >= LP_NAME_SIZE) {
        return false;
    }
    const int chars = count_name_chars((const unsigned char *)text + start, len);
    if (chars < 0 || chars > LP_NAME_MAX_CHARS) {
        return false;
    }
    memset(settings->names[slot], 0, LP_NAME_SIZE);
    memcpy(settings->names[slot], text + start, len);
    if (len == 0) {
        for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
            if (settings->seat_name[seat] == slot) {
                settings->seat_name[seat] = LP_NO_NAME;
            }
        }
    }
    return true;
}

const char *lp_settings_name(const lp_settings_t *settings, uint8_t slot)
{
    if (settings == NULL || slot >= LP_NAME_SLOTS) {
        return "";
    }
    return settings->names[slot];
}

bool lp_settings_set_seat_name(lp_settings_t *settings, uint8_t seat, uint8_t slot)
{
    if (settings == NULL || seat >= LP_MAX_PLAYERS) {
        return false;
    }
    if (slot != LP_NO_NAME) {
        if (slot >= LP_NAME_SLOTS || settings->names[slot][0] == '\0') {
            return false;
        }
        for (uint8_t other = 0; other < LP_MAX_PLAYERS; other++) {
            if (settings->seat_name[other] == slot) {
                settings->seat_name[other] = LP_NO_NAME;
            }
        }
    }
    settings->seat_name[seat] = slot;
    return true;
}

const char *lp_settings_seat_name(const lp_settings_t *settings, uint8_t seat)
{
    if (settings == NULL || seat >= LP_MAX_PLAYERS) {
        return "";
    }
    return lp_settings_name(settings, settings->seat_name[seat]);
}
