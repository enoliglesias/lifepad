#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/backup.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

#define EIGHT_N_TILDES "\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91\xC3\x91"

/* Field by field: the structs' padding may differ. */
static bool same(const lp_settings_t *a, const lp_settings_t *b)
{
    for (int i = 0; i < LP_MAX_PLAYERS; i++) {
        if (a->seat_color[i] != b->seat_color[i] || a->seat_name[i] != b->seat_name[i]) {
            return false;
        }
    }
    for (int r = 0; r < LP_RULE_COUNT; r++) {
        if (a->rules[r] != b->rules[r]) {
            return false;
        }
    }
    for (int n = 0; n < LP_NAME_SLOTS; n++) {
        if (strcmp(a->names[n], b->names[n]) != 0) {
            return false;
        }
    }
    return a->layout_two == b->layout_two && a->layout_multi == b->layout_multi && a->crown == b->crown &&
           a->language == b->language && a->hold_step == b->hold_step && a->brightness == b->brightness &&
           a->sleep_minutes == b->sleep_minutes && a->dim_when_idle == b->dim_when_idle &&
           a->stay_awake_in_game == b->stay_awake_in_game && a->match_play == b->match_play && a->sound == b->sound &&
           a->battery_fitted == b->battery_fitted;
}

/* Every setting away from its default. */
static void changed(lp_settings_t *s)
{
    lp_settings_defaults(s);
    CHECK(lp_settings_set_seat_color(s, 0, LP_COLOR_SLATE));
    CHECK(lp_settings_set_seat_color(s, 1, LP_COLOR_PINK));
    CHECK(lp_settings_set_seat_color(s, 2, LP_COLOR_TEAL));
    CHECK(lp_settings_set_seat_color(s, 3, LP_COLOR_AMBER));
    CHECK(lp_settings_set_layout(s, 2, LP_LAYOUT_SAME_SIDE));
    CHECK(lp_settings_set_layout(s, 4, LP_LAYOUT_SAME_SIDE));
    CHECK(lp_settings_set_crown(s, LP_CROWN_CORNER));
    CHECK(lp_settings_set_language(s, LP_LANGUAGE_ENGLISH));
    for (int r = 0; r < LP_RULE_COUNT; r++) {
        CHECK(lp_settings_set_rule(s, (lp_rule_t)r, !lp_settings_rule(s, (lp_rule_t)r)));
    }
    CHECK(lp_settings_set_hold_step(s, 10));
    CHECK(lp_settings_set_brightness(s, 35));
    CHECK(lp_settings_set_sleep_minutes(s, 0));
    s->dim_when_idle = false;
    s->stay_awake_in_game = true;
    s->match_play = true;
    CHECK(lp_settings_set_sound(s, LP_SOUND_ALL));
    s->battery_fitted = true;
    CHECK(lp_settings_set_name(s, 0, "ANA"));
    CHECK(lp_settings_set_name(s, 2, "LA \xC3\x91U"));
    CHECK(lp_settings_set_name(s, 7, "JO-LUIS"));
    CHECK(lp_settings_set_seat_name(s, 1, 2));
    CHECK(lp_settings_set_seat_name(s, 3, 7));
    CHECK(lp_settings_is_valid(s));
}

static void the_defaults_read_back(void)
{
    lp_settings_t defaults;
    lp_settings_defaults(&defaults);
    char text[LP_BACKUP_TEXT_MAX];
    const size_t len = lp_backup_write(text, sizeof text, &defaults);
    CHECK(len > 0 && len == strlen(text));
    CHECK(strncmp(text, "# Lifepad settings\nversion=1\n", 29) == 0);
    CHECK(strstr(text, "\nlanguage=en\n") != NULL);
    CHECK(strstr(text, "\nseat1.color=red\n") != NULL);
    CHECK(strstr(text, "\nseat1.name=\n") != NULL);
    CHECK(strstr(text, "\nrule.poison=off\n") != NULL);
    CHECK(strstr(text, "\nsound=off\n") != NULL);
    CHECK(strstr(text, "\nbattery=off\n") != NULL);
    CHECK(len > 7 && strcmp(text + len - 7, "\n# end\n") == 0);
    CHECK(strstr(text, "\nname8=\n# end\n") != NULL);

    lp_settings_t read;
    memset(&read, 0xAB, sizeof read);
    CHECK(lp_backup_read(text, &read));
    CHECK(same(&read, &defaults));
}

static void every_setting_reads_back(void)
{
    lp_settings_t s;
    changed(&s);
    char text[LP_BACKUP_TEXT_MAX];
    CHECK(lp_backup_write(text, sizeof text, &s) > 0);
    CHECK(strstr(text, "\nseat1.color=slate\n") != NULL);
    CHECK(strstr(text, "\nseat2.name=3\n") != NULL);
    CHECK(strstr(text, "\nlayout.multi=same-side\n") != NULL);
    CHECK(strstr(text, "\ncrown=corner\n") != NULL);
    CHECK(strstr(text, "\nname3=LA \xC3\x91U\n") != NULL);
    CHECK(strstr(text, "\nsound=all\n") != NULL);
    CHECK(strstr(text, "\nbattery=on\n") != NULL);

    lp_settings_t read;
    CHECK(lp_backup_read(text, &read));
    CHECK(same(&read, &s));
}

static void the_largest_settings_fit(void)
{
    lp_settings_t s;
    changed(&s);
    CHECK(lp_settings_set_crown(&s, LP_CROWN_CORNER));
    CHECK(lp_settings_set_brightness(&s, 100));
    CHECK(lp_settings_set_sleep_minutes(&s, 30));
    for (uint8_t n = 0; n < LP_NAME_SLOTS; n++) {
        CHECK(lp_settings_set_name(&s, n, EIGHT_N_TILDES));
    }
    for (uint8_t seat = 0; seat < LP_MAX_PLAYERS; seat++) {
        CHECK(lp_settings_set_seat_name(&s, seat, seat));
    }
    char text[LP_BACKUP_TEXT_MAX];
    CHECK(lp_backup_write(text, sizeof text, &s) > 0);
    lp_settings_t read;
    CHECK(lp_backup_read(text, &read));
    CHECK(same(&read, &s));
}

static void writing_fails_cleanly(void)
{
    lp_settings_t s;
    lp_settings_defaults(&s);
    char text[LP_BACKUP_TEXT_MAX];
    memset(text, 'x', sizeof text);
    CHECK(lp_backup_write(NULL, sizeof text, &s) == 0);
    CHECK(lp_backup_write(text, sizeof text, NULL) == 0);
    CHECK(lp_backup_write(text, 0, &s) == 0);
    CHECK(lp_backup_write(text, 64, &s) == 0);
    s.brightness = 5;
    CHECK(lp_backup_write(text, sizeof text, &s) == 0);
    for (size_t i = 0; i < sizeof text; i++) {
        CHECK(text[i] == 'x');
    }
}

static void a_hand_edited_text_is_read_as_far_as_it_makes_sense(void)
{
    const char *text = "# Lifepad settings\r\n"
                       "seat2.name=1\r\n"          /* before the name it points at */
                       "name1=  ANA  \r\n"         /* trimmed */
                       "name2=ana\r\n"             /* lowercase: skipped */
                       "seat3.name=2\r\n"          /* an empty slot: skipped */
                       "brightness=5\r\n"          /* out of range: default */
                       "hold-step=7\r\n"           /* not an option: default */
                       "sleep-minutes=abc\r\n"
                       "seat1.color=blue\r\n"      /* seat 2 had it: they swap */
                       "language=fr\r\n"
                       "sound=all\r\n"
                       "battery=maybe\r\n"         /* not on or off: default */
                       "favourite=blue\r\n"        /* unknown key */
                       "no equals sign\r\n"
                       "\r\n"
                       "rule.poison=on\r\n"
                       "# end";                    /* no line end */
    lp_settings_t read;
    CHECK(lp_backup_read(text, &read));
    lp_settings_t expected;
    lp_settings_defaults(&expected);
    CHECK(lp_settings_set_name(&expected, 0, "ANA"));
    CHECK(lp_settings_set_seat_name(&expected, 1, 0));
    CHECK(lp_settings_set_seat_color(&expected, 0, LP_COLOR_BLUE));
    CHECK(lp_settings_set_sound(&expected, LP_SOUND_ALL));
    CHECK(lp_settings_set_rule(&expected, LP_RULE_POISON, true));
    CHECK(same(&read, &expected));
    CHECK(read.seat_color[1] == LP_COLOR_RED);
}

static void only_the_header_and_the_end_are_required(void)
{
    lp_settings_t read;
    lp_settings_t defaults;
    lp_settings_defaults(&defaults);
    CHECK(lp_backup_read("# Lifepad settings\n# end", &read));
    CHECK(same(&read, &defaults));
    CHECK(lp_backup_read("# Lifepad settings\nversion=1\n# end\n", &read));
    CHECK(same(&read, &defaults));
}

static void a_cut_text_is_refused(void)
{
    lp_settings_t s;
    changed(&s);
    char text[LP_BACKUP_TEXT_MAX];
    const size_t len = lp_backup_write(text, sizeof text, &s);
    CHECK(len > 0);
    lp_settings_t read;
    memset(&read, 0xAB, sizeof read);
    const lp_settings_t before = read;
    /* A power loss can leave any prefix of the file: only the whole text, with its last line, reads. */
    for (size_t cut = 0; cut < len - 1; cut++) {
        char prefix[LP_BACKUP_TEXT_MAX];
        memcpy(prefix, text, cut);
        prefix[cut] = '\0';
        CHECK(!lp_backup_read(prefix, &read));
    }
    CHECK(memcmp(&read, &before, sizeof read) == 0);
    text[len - 1] = '\0'; /* "# end" without its line end still counts */
    CHECK(lp_backup_read(text, &read));
    CHECK(same(&read, &s));
}

static void a_byte_order_mark_is_skipped(void)
{
    lp_settings_t s;
    changed(&s);
    char text[LP_BACKUP_TEXT_MAX + 3] = "\xEF\xBB\xBF";
    CHECK(lp_backup_write(text + 3, LP_BACKUP_TEXT_MAX, &s) > 0);
    lp_settings_t read;
    CHECK(lp_backup_read(text, &read));
    CHECK(same(&read, &s));
}

static void lines_after_the_end_are_ignored(void)
{
    lp_settings_t read;
    CHECK(lp_backup_read("# Lifepad settings\nsound=all\n# end\nlanguage=es\n", &read));
    CHECK(read.sound == LP_SOUND_ALL);
    CHECK(read.language == LP_LANGUAGE_ENGLISH);
}

static void odd_lines_keep_their_defaults(void)
{
    lp_settings_t read;
    /* A line of 64 bytes or more is skipped whole, not cut. */
    CHECK(lp_backup_read("# Lifepad settings\n"
                         "name1=ANA                                                          \n"
                         "name2=LUIS\n"
                         "seat1.name=0\n"
                         "seat2.name=9\n"
                         "seat3.name=2\n"
                         "seat1.color=green\n"
                         "seat2.color=green\n"
                         "# end\n",
                         &read));
    CHECK(strcmp(read.names[0], "") == 0);
    CHECK(strcmp(read.names[1], "LUIS") == 0);
    CHECK(read.seat_name[0] == LP_NO_NAME && read.seat_name[1] == LP_NO_NAME && read.seat_name[2] == 1);
    CHECK(lp_settings_is_valid(&read));
    CHECK(read.seat_color[1] == LP_COLOR_GREEN);
    CHECK(read.seat_color[0] != LP_COLOR_GREEN);
}

static void writing_needs_room_for_the_nul(void)
{
    lp_settings_t s;
    changed(&s);
    char text[LP_BACKUP_TEXT_MAX];
    const size_t len = lp_backup_write(text, sizeof text, &s);
    CHECK(len > 0);
    char exact[LP_BACKUP_TEXT_MAX];
    CHECK(lp_backup_write(exact, len + 1, &s) == len);
    CHECK(strcmp(exact, text) == 0);
    CHECK(lp_backup_write(exact, len, &s) == 0);
}

static void foreign_or_newer_texts_are_refused(void)
{
    lp_settings_t read;
    memset(&read, 0xAB, sizeof read);
    const lp_settings_t before = read;
    CHECK(!lp_backup_read(NULL, &read));
    CHECK(!lp_backup_read("# Lifepad settings\n", NULL));
    CHECK(!lp_backup_read("", &read));
    CHECK(!lp_backup_read("language=es\n", &read));
    CHECK(!lp_backup_read("# Lifepad settings extra\n", &read));
    CHECK(!lp_backup_read("# Lifepad settings\nversion=2\nlanguage=en\n# end\n", &read));
    CHECK(!lp_backup_read("# Lifepad settings\nversion=256\n# end\n", &read));
    CHECK(!lp_backup_read("# Lifepad settings\nversion=x\n# end\n", &read));
    CHECK(!lp_backup_read("# Lifepad settings\nversion=\n# end\n", &read));
    CHECK(!lp_backup_read("# Lifepad settings\nlanguage=en\n", &read));
    CHECK(memcmp(&read, &before, sizeof read) == 0);
}

int main(void)
{
    the_defaults_read_back();
    every_setting_reads_back();
    the_largest_settings_fit();
    writing_fails_cleanly();
    a_hand_edited_text_is_read_as_far_as_it_makes_sense();
    only_the_header_and_the_end_are_required();
    a_cut_text_is_refused();
    a_byte_order_mark_is_skipped();
    lines_after_the_end_are_ignored();
    odd_lines_keep_their_defaults();
    writing_needs_room_for_the_nul();
    foreign_or_newer_texts_are_refused();
    puts("backup: all tests passed");
    return 0;
}
