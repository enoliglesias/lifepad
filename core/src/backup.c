#include "lifepad/backup.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define HEADER "# Lifepad settings"
/* The last line: a text cut short (a power loss while the host wrote it) lacks it and is refused. */
#define END "# end"
/* Editors on a PC may save UTF-8 with a byte order mark before the header. */
#define BOM "\xEF\xBB\xBF"
/* Bumped only if a later build changes what a key means: older builds then refuse its text instead of misreading
 * it. New keys need no bump, since readers skip keys they do not know. */
#define VERSION 1u
/* Longer lines are skipped: none written here comes close ("nameN=" and 16 bytes of name). */
#define BACKUP_LINE_MAX 64

/* Names, not numbers, so that reordering an enum never changes what a text means. */
static const char *const k_colors[LP_COLOR_COUNT] = {
    [LP_COLOR_BLUE] = "blue",     [LP_COLOR_RED] = "red",     [LP_COLOR_GREEN] = "green",
    [LP_COLOR_VIOLET] = "violet", [LP_COLOR_AMBER] = "amber", [LP_COLOR_TEAL] = "teal",
    [LP_COLOR_PINK] = "pink",     [LP_COLOR_SLATE] = "slate",
};
static const char *const k_layouts[LP_LAYOUT_COUNT] = {
    [LP_LAYOUT_FACING] = "facing",
    [LP_LAYOUT_SAME_SIDE] = "same-side",
};
static const char *const k_crowns[LP_CROWN_COUNT] = {
    [LP_CROWN_CHIP] = "chip",
    [LP_CROWN_NAME] = "name",
    [LP_CROWN_CORNER] = "corner",
};
static const char *const k_languages[LP_LANGUAGE_COUNT] = {
    [LP_LANGUAGE_ENGLISH] = "en",
    [LP_LANGUAGE_SPANISH] = "es",
};
static const char *const k_rules[LP_RULE_COUNT] = {
    [LP_RULE_POISON] = "rule.poison",
    [LP_RULE_COMMANDER_DAMAGE] = "rule.commander-damage",
    [LP_RULE_DAMAGE_LOWERS_LIFE] = "rule.damage-lowers-life",
    [LP_RULE_TURN_COUNTER] = "rule.turn-counter",
    [LP_RULE_MONARCH] = "rule.monarch",
    [LP_RULE_TURN_TIMER] = "rule.turn-timer",
    [LP_RULE_COMMANDER_TAX] = "rule.commander-tax",
};
static const char *const k_sounds[LP_SOUND_LEVEL_COUNT] = {
    [LP_SOUND_OFF] = "off",
    [LP_SOUND_ALERTS] = "alerts",
    [LP_SOUND_ALL] = "all",
};
_Static_assert(LP_COLOR_COUNT == 8 && LP_LAYOUT_COUNT == 2 && LP_CROWN_COUNT == 3 && LP_LANGUAGE_COUNT == 2 &&
                   LP_RULE_COUNT == 7 && LP_SOUND_LEVEL_COUNT == 3,
               "name every value in the tables above");
_Static_assert(LP_MAX_PLAYERS <= 9 && LP_NAME_SLOTS <= 9, "seat and slot numbers are one digit");

/* ---------- Writing ---------- */

typedef struct {
    char text[LP_BACKUP_TEXT_MAX];
    size_t used;
    bool failed;
} text_t;

static void line(text_t *t, const char *format, ...)
{
    if (t->failed) {
        return;
    }
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(t->text + t->used, sizeof t->text - t->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof t->text - t->used) {
        t->failed = true;
        return;
    }
    t->used += (size_t)n;
}

static const char *on_off(bool on)
{
    return on ? "on" : "off";
}

size_t lp_backup_write(char *out, size_t size, const lp_settings_t *settings)
{
    if (out == NULL || settings == NULL || !lp_settings_is_valid(settings)) {
        return 0;
    }
    text_t t = {.used = 0};
    line(&t, HEADER "\nversion=%u\n", VERSION);
    line(&t, "language=%s\n", k_languages[settings->language]);
    for (int seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        line(&t, "seat%d.color=%s\n", seat + 1, k_colors[settings->seat_color[seat]]);
    }
    for (int seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        if (settings->seat_name[seat] == LP_NO_NAME) {
            line(&t, "seat%d.name=\n", seat + 1);
        } else {
            line(&t, "seat%d.name=%d\n", seat + 1, settings->seat_name[seat] + 1);
        }
    }
    line(&t, "layout.two=%s\n", k_layouts[settings->layout_two]);
    line(&t, "layout.multi=%s\n", k_layouts[settings->layout_multi]);
    line(&t, "crown=%s\n", k_crowns[settings->crown]);
    for (int rule = 0; rule < LP_RULE_COUNT; rule++) {
        line(&t, "%s=%s\n", k_rules[rule], on_off(settings->rules[rule]));
    }
    line(&t, "hold-step=%u\n", (unsigned)settings->hold_step);
    line(&t, "brightness=%u\n", (unsigned)settings->brightness);
    line(&t, "sleep-minutes=%u\n", (unsigned)settings->sleep_minutes);
    line(&t, "dim-when-idle=%s\n", on_off(settings->dim_when_idle));
    line(&t, "stay-awake-in-game=%s\n", on_off(settings->stay_awake_in_game));
    line(&t, "match-play=%s\n", on_off(settings->match_play));
    line(&t, "sound=%s\n", k_sounds[settings->sound]);
    line(&t, "battery=%s\n", on_off(settings->battery_fitted));
    for (int slot = 0; slot < LP_NAME_SLOTS; slot++) {
        line(&t, "name%d=%s\n", slot + 1, settings->names[slot]);
    }
    line(&t, END "\n");
    if (t.failed || t.used + 1 > size) {
        return 0;
    }
    memcpy(out, t.text, t.used + 1);
    return t.used;
}

/* ---------- Reading ---------- */

/* The index of `value` in `names`, or -1. */
static int find(const char *const *names, int count, const char *value)
{
    for (int i = 0; i < count; i++) {
        if (strcmp(names[i], value) == 0) {
            return i;
        }
    }
    return -1;
}

/* A decimal 0..255 with no sign or spaces, or -1. */
static int number(const char *value)
{
    int n = 0;
    if (*value == '\0') {
        return -1;
    }
    for (; *value != '\0'; value++) {
        if (*value < '0' || *value > '9' || n > 25) {
            return -1;
        }
        n = n * 10 + (*value - '0');
    }
    return n <= UINT8_MAX ? n : -1;
}

/* 1 for "on", 0 for "off", -1 otherwise. */
static int switch_value(const char *value)
{
    return strcmp(value, "on") == 0 ? 1 : strcmp(value, "off") == 0 ? 0 : -1;
}

/* The digit N (1..max) of a key `prefix` N `suffix`, as an index from 0, or -1. */
static int numbered(const char *key, const char *prefix, const char *suffix, int max)
{
    const size_t len = strlen(prefix);
    if (strncmp(key, prefix, len) != 0 || key[len] < '1' || key[len] > '0' + max ||
        strcmp(key + len + 1, suffix) != 0) {
        return -1;
    }
    return key[len] - '1';
}

static void set_switch(bool *field, const char *value)
{
    const int on = switch_value(value);
    if (on >= 0) {
        *field = on == 1;
    }
}

/* Applies one line other than a seat's name; bad values change nothing. False only for a version this build
 * cannot read: newer, or not a number. */
static bool apply(lp_settings_t *s, const char *key, const char *value)
{
    int i;
    if (strcmp(key, "version") == 0) {
        const int version = number(value);
        return version >= 0 && (unsigned)version <= VERSION;
    }
    if (strcmp(key, "language") == 0) {
        if ((i = find(k_languages, LP_LANGUAGE_COUNT, value)) >= 0) {
            lp_settings_set_language(s, (lp_language_t)i);
        }
    } else if ((i = numbered(key, "seat", ".color", LP_MAX_PLAYERS)) >= 0) {
        const int color = find(k_colors, LP_COLOR_COUNT, value);
        if (color >= 0) {
            lp_settings_set_seat_color(s, (uint8_t)i, (lp_color_t)color);
        }
    } else if (strcmp(key, "layout.two") == 0 || strcmp(key, "layout.multi") == 0) {
        const int layout = find(k_layouts, LP_LAYOUT_COUNT, value);
        if (layout >= 0) {
            lp_settings_set_layout(s, strcmp(key, "layout.two") == 0 ? 2 : LP_MAX_PLAYERS, (lp_layout_t)layout);
        }
    } else if (strcmp(key, "crown") == 0) {
        if ((i = find(k_crowns, LP_CROWN_COUNT, value)) >= 0) {
            lp_settings_set_crown(s, (lp_crown_t)i);
        }
    } else if ((i = find(k_rules, LP_RULE_COUNT, key)) >= 0) {
        const int on = switch_value(value);
        if (on >= 0) {
            lp_settings_set_rule(s, (lp_rule_t)i, on == 1);
        }
    } else if (strcmp(key, "hold-step") == 0) {
        if ((i = number(value)) >= 0) {
            lp_settings_set_hold_step(s, (uint8_t)i);
        }
    } else if (strcmp(key, "brightness") == 0) {
        if ((i = number(value)) >= 0) {
            lp_settings_set_brightness(s, (uint8_t)i);
        }
    } else if (strcmp(key, "sleep-minutes") == 0) {
        if ((i = number(value)) >= 0) {
            lp_settings_set_sleep_minutes(s, (uint8_t)i);
        }
    } else if (strcmp(key, "dim-when-idle") == 0) {
        set_switch(&s->dim_when_idle, value);
    } else if (strcmp(key, "stay-awake-in-game") == 0) {
        set_switch(&s->stay_awake_in_game, value);
    } else if (strcmp(key, "match-play") == 0) {
        set_switch(&s->match_play, value);
    } else if (strcmp(key, "sound") == 0) {
        if ((i = find(k_sounds, LP_SOUND_LEVEL_COUNT, value)) >= 0) {
            lp_settings_set_sound(s, (lp_sound_level_t)i);
        }
    } else if (strcmp(key, "battery") == 0) {
        set_switch(&s->battery_fitted, value);
    } else if ((i = numbered(key, "name", "", LP_NAME_SLOTS)) >= 0) {
        lp_settings_set_name(s, (uint8_t)i, value);
    }
    return true;
}

static void apply_seat_name(lp_settings_t *s, const char *key, const char *value)
{
    const int seat = numbered(key, "seat", ".name", LP_MAX_PLAYERS);
    const int slot = number(value);
    if (seat >= 0 && slot >= 1) {
        lp_settings_set_seat_name(s, (uint8_t)seat, (uint8_t)(slot - 1));
    }
}

/* Copies the line at `text` into `buf` without its "\r\n" and returns where the next line starts, or NULL at the
 * end. A line too long for `buf` comes back empty. */
static const char *next_line(const char *text, char *buf)
{
    const char *end = strchr(text, '\n');
    size_t len = end != NULL ? (size_t)(end - text) : strlen(text);
    if (len > 0 && text[len - 1] == '\r') {
        len--;
    }
    if (len >= BACKUP_LINE_MAX) {
        len = 0;
    }
    memcpy(buf, text, len);
    buf[len] = '\0';
    return end != NULL ? end + 1 : NULL;
}

/* One pass over the lines between the header and the end line: everything but the seats' names, or only those.
 * Returns false for a version this build cannot read; `ended` tells whether the end line was there. */
static bool read_pass(const char *text, lp_settings_t *s, bool seat_names, bool *ended)
{
    char buf[BACKUP_LINE_MAX];
    *ended = false;
    for (const char *at = next_line(text, buf); at != NULL;) {
        at = next_line(at, buf);
        if (strcmp(buf, END) == 0) {
            *ended = true;
            return true;
        }
        char *equals = strchr(buf, '=');
        if (equals == NULL) {
            continue;
        }
        *equals = '\0';
        const char *key = buf;
        const char *value = equals + 1;
        if (numbered(key, "seat", ".name", LP_MAX_PLAYERS) >= 0) {
            if (seat_names) {
                apply_seat_name(s, key, value);
            }
        } else if (!seat_names && !apply(s, key, value)) {
            return false;
        }
    }
    return true;
}

bool lp_backup_read(const char *text, lp_settings_t *settings)
{
    if (text == NULL || settings == NULL) {
        return false;
    }
    if (strncmp(text, BOM, strlen(BOM)) == 0) {
        text += strlen(BOM);
    }
    const size_t header = strlen(HEADER);
    if (strncmp(text, HEADER, header) != 0 || (text[header] != '\0' && text[header] != '\n' && text[header] != '\r')) {
        return false;
    }
    lp_settings_t s;
    lp_settings_defaults(&s);
    bool ended = false;
    if (!read_pass(text, &s, false, &ended) || !ended || !read_pass(text, &s, true, &ended) ||
        !lp_settings_is_valid(&s)) {
        return false;
    }
    *settings = s;
    return true;
}

const char *lp_backup_color_key(lp_color_t color)
{
    return (unsigned)color < (unsigned)LP_COLOR_COUNT ? k_colors[color] : NULL;
}
