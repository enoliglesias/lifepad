#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/text.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

/* The arguments each format takes, in order: what its call sites pass, as printf conversions. The compiler cannot
 * check a format read from the table, so a text that changes its arguments must change here, and its call sites
 * with it. A text missing here takes no arguments. */
static const struct {
    lp_text_t id;
    const char *args;
} k_formats[] = {
    {LP_TEXT_PLAYER_N,              "%u"},
    {LP_TEXT_WINS,                  "%s"},
    {LP_TEXT_LIFE_N_ONE,            "%d"},
    {LP_TEXT_LIFE_N_MANY,           "%d"},
    {LP_TEXT_BOOT_TAGLINE,          "%s"},
    {LP_TEXT_MATCH_WON_SUB,         "%s %u %u %s"},
    {LP_TEXT_SEAT_WON,              "%s"},
    {LP_TEXT_RESUME_MATCH_SUB,      "%u %u"},
    {LP_TEXT_RESUME_SUB,            "%s %u %u"},
    {LP_TEXT_FORMAT_SUB_FIXED,      "%d %u"},
    {LP_TEXT_FORMAT_SUB_RANGE,      "%d %u %u"},
    {LP_TEXT_TABLE_SUB,             "%u %s %s"},
    {LP_TEXT_DISPLAY_SUB_NO_SLEEP,  "%u"},
    {LP_TEXT_DISPLAY_SUB,           "%u %u"},
    {LP_TEXT_POISON_N,              "%u"},
    {LP_TEXT_DAMAGE_FROM,           "%u %s"},
    {LP_TEXT_DUE_COUNT,             "%s %u %u"},
    {LP_TEXT_APPLY_LOSE,            "%u"},
    {LP_TEXT_APPLY_GAIN,            "%u"},
    {LP_TEXT_COUNTERS_TITLE,        "%s"},
    {LP_TEXT_FROM_SEAT,             "%s"},
    {LP_TEXT_ROUND_NO_LIFE,         "%u"},
    {LP_TEXT_ROUND_POISON,          "%u"},
    {LP_TEXT_ROUND_COMMANDER,       "%u %s"},
    {LP_TEXT_ROUND_CONCEDED,        "%u"},
    {LP_TEXT_ROUND_LOST,            "%u"},
    {LP_TEXT_ROUND_N,               "%u"},
    {LP_TEXT_SUMMARY_HEAD_ONE,      "%s %u"},
    {LP_TEXT_SUMMARY_HEAD_MANY,     "%s %u"},
    {LP_TEXT_GAME_OF,               "%u %u"},
    {LP_TEXT_WINS_MATCH_SCORE,      "%s %u %u"},
    {LP_TEXT_WINS_MATCH_DOT,        "%s %u %u"},
    {LP_TEXT_OUT_ROUND_TAG,         "%u"},
    {LP_TEXT_LIFE_AND_DAMAGE,       "%u %u %u"},
    {LP_TEXT_LIFE_LOST_GAINED_N,    "%u %u"},
    {LP_TEXT_TURNS_AVG_ONE,         "%u %s"},
    {LP_TEXT_TURNS_AVG_MANY,        "%u %s"},
    {LP_TEXT_ROUND_AT,              "%u %s"},
    {LP_TEXT_HISTORY_DRAINS,        "%s %d"},
    {LP_TEXT_HISTORY_DRAIN_DETAIL,  "%d %s %s"},
    {LP_TEXT_HISTORY_EACH_OPPONENT, "%s %d"},
    {LP_TEXT_PLAYERS_N_ONE,         "%u"},
    {LP_TEXT_PLAYERS_N_MANY,        "%u"},
    {LP_TEXT_HISTORY_EVERYONE,      "%s"},
    {LP_TEXT_HISTORY_SWAPS,         "%s %s"},
    {LP_TEXT_UNIT_LIFE_SIGNED_ONE,  "%s"},
    {LP_TEXT_UNIT_LIFE_SIGNED_MANY, "%s"},
    {LP_TEXT_SEAT_TURN,             "%s"},
    {LP_TEXT_ENDED_THEIR_TURN,      "%s"},
    {LP_TEXT_FROM_COMMANDER,        "%s"},
    {LP_TEXT_PREVIEW_DRAIN_ONE,     "%s %d %s %d"},
    {LP_TEXT_PREVIEW_DRAIN_MANY,    "%s %d %s %d"},
    {LP_TEXT_PREVIEW_GAIN_ONE,      "%s %d"},
    {LP_TEXT_PREVIEW_GAIN_MANY,     "%s %d"},
    {LP_TEXT_PREVIEW_LOSE_ONE,      "%s %d"},
    {LP_TEXT_PREVIEW_LOSE_MANY,     "%s %d"},
    {LP_TEXT_LEAVES_THE_GAME,       "%s"},
    {LP_TEXT_MATCH_TITLE,           "%s"},
    {LP_TEXT_MATCH_HINT,            "%s"},
    {LP_TEXT_WINS_THE_MATCH,        "%s"},
    {LP_TEXT_MATCH_GAME_N,          "%u"},
    {LP_TEXT_REMINDER_LOSE_ONE,     "%u"},
    {LP_TEXT_REMINDER_LOSE_MANY,    "%u"},
    {LP_TEXT_REMINDER_GAIN_ONE,     "%u"},
    {LP_TEXT_REMINDER_GAIN_MANY,    "%u"},
    {LP_TEXT_REMINDER_DRAW_MANY,    "%u"},
    {LP_TEXT_REMINDERS_SET_ONE,     "%u %s %s"},
    {LP_TEXT_REMINDERS_SET_MANY,    "%u %s %s"},
    {LP_TEXT_EXTRA_QUEUED_MAX,      "%u"},
    {LP_TEXT_EXTRA_QUEUED,          "%u"},
    {LP_TEXT_LIFE_TOTAL,            "%d"},
    {LP_TEXT_LIFE_TOTAL_NEGATIVE,   "%d"},
    {LP_TEXT_LOSE_N,                "%d"},
    {LP_TEXT_GAIN_N,                "%d"},
    {LP_TEXT_SET_TO_N,              "%d"},
    {LP_TEXT_SWAP_HINT,             "%s %d"},
    {LP_TEXT_SHOWS_AT_UPKEEP,       "%s %s %s"},
    {LP_TEXT_SHOWS_AT_END_STEP,     "%s %s %s"},
    {LP_TEXT_REMINDERS_TITLE,       "%s"},
    {LP_TEXT_REMINDERS_INTRO,       "%s"},
    {LP_TEXT_GAMES_N_ONE,           "%lu"},
    {LP_TEXT_GAMES_N_MANY,          "%lu"},
    {LP_TEXT_MATCHES_N_ONE,         "%lu"},
    {LP_TEXT_MATCHES_N_MANY,        "%lu"},
    {LP_TEXT_FIRST_WON_AVERAGE,     "%u %s"},
    {LP_TEXT_CARD_WON,              "%lu %lu"},
    {LP_TEXT_WINS_N_ONE,            "%d"},
    {LP_TEXT_WINS_N_MANY,           "%d"},
    {LP_TEXT_LOSSES_N_ONE,          "%d"},
    {LP_TEXT_LOSSES_N_MANY,         "%d"},
    {LP_TEXT_KIND_WON,              "%u %u"},
    {LP_TEXT_KIND_MATCHES_WON,      "%u %u"},
    {LP_TEXT_FIRST_WON_SHARE,       "%u %u %u"},
    {LP_TEXT_GAME_N,                "%lu %s"},
    {LP_TEXT_SEAT_TAB,              "%u"},
    {LP_TEXT_LETTERS_LEFT_ONE,      "%d"},
    {LP_TEXT_LETTERS_LEFT_MANY,     "%d"},
    {LP_TEXT_VERSION,               "%s"},
    {LP_TEXT_VERSION_BUILT,         "%s %s"},
    {LP_TEXT_WIFI_PHONE_ONE,        "%u"},
    {LP_TEXT_WIFI_PHONE_MANY,       "%u"},
    {LP_TEXT_UPDATE_TITLE,          "%s"},
    {LP_TEXT_UPDATE_RESTARTING,     "%s"},
    {LP_TEXT_UPDATE_PERCENT,        "%u"},
    {LP_TEXT_UPDATE_NOT_LIFEPAD,    "%s"},
    {LP_TEXT_UPDATE_BAD_IMAGE,      "%s"},
    {LP_TEXT_UPDATE_TOO_BIG,        "%s"},
    {LP_TEXT_UPDATE_TOO_OLD,        "%s"},
    {LP_TEXT_UPDATE_LOST,           "%s"},
    {LP_TEXT_UPDATE_FLASH,          "%s"},
    {LP_TEXT_DICE_TOTAL,            "%u"},
    {LP_TEXT_DICE_N_ONE,            "%u"},
    {LP_TEXT_DICE_N_MANY,           "%u"},
    {LP_TEXT_CARD_OFFER,            "%s"},
    {LP_TEXT_BATTERY_EMPTY_SUB,     "%u"},
    {LP_TEXT_BATTERY_PERCENT,       "%u"},
    {LP_TEXT_BATTERY_VOLTS,         "%u %u"},
    {LP_TEXT_REMOTE_FAILED,         "%s"},
};

static const char *expected_args(lp_text_t id)
{
    for (size_t i = 0; i < sizeof k_formats / sizeof k_formats[0]; i++) {
        if (k_formats[i].id == id) {
            return k_formats[i].args;
        }
    }
    return "";
}

/* Writes the conversions of a printf format into `out`, in order, separated by spaces, without their flags, width
 * and precision ("%-3.1lu" gives "%lu"). "%%" takes no argument and is left out. */
static void conversions(const char *format, char *out, size_t size)
{
    size_t len = 0;
    out[0] = '\0';
    for (const char *p = format; *p != '\0'; p++) {
        if (*p != '%') {
            continue;
        }
        p++;
        while (*p != '\0' && strchr("-+ #0123456789.*", *p) != NULL) {
            p++;
        }
        const char *start = p;
        while (*p != '\0' && strchr("hlzjtL", *p) != NULL) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (*p == '%') {
            continue;
        }
        const int written = snprintf(out + len, size - len, "%s%%%.*s", len > 0 ? " " : "", (int)(p - start + 1), start);
        CHECK(written > 0 && (size_t)written < size - len);
        len += (size_t)written;
    }
}

static void every_text_exists_in_both_languages(void)
{
    for (int id = 0; id < LP_TEXT_COUNT; id++) {
        for (int lang = 0; lang < LP_LANGUAGE_COUNT; lang++) {
            const char *text = lp_text((lp_language_t)lang, (lp_text_t)id);
            CHECK(text != NULL);
            if (text[0] == '\0') {
                fprintf(stderr, "text %d is empty in language %d\n", id, lang);
            }
            CHECK(text[0] != '\0');
        }
    }
}

static void formats_take_the_listed_arguments(void)
{
    for (int id = 0; id < LP_TEXT_COUNT; id++) {
        const char *expected = expected_args((lp_text_t)id);
        for (int lang = 0; lang < LP_LANGUAGE_COUNT; lang++) {
            char found[64];
            conversions(lp_text((lp_language_t)lang, (lp_text_t)id), found, sizeof found);
            if (strcmp(found, expected) != 0) {
                fprintf(stderr, "text %d in language %d: \"%s\", listed \"%s\"\n", id, lang, found, expected);
            }
            CHECK(strcmp(found, expected) == 0);
        }
    }
}

static void conversions_drop_flags_width_and_percent_signs(void)
{
    char found[64];
    conversions("%-3.1lu of %*d, 100 %% %s", found, sizeof found);
    CHECK(strcmp(found, "%lu %d %s") == 0);
    conversions("no arguments", found, sizeof found);
    CHECK(strcmp(found, "") == 0);
}

static void every_listed_format_is_listed_once(void)
{
    const size_t count = sizeof k_formats / sizeof k_formats[0];
    for (size_t i = 0; i < count; i++) {
        CHECK(k_formats[i].args[0] == '%');
        for (size_t j = i + 1; j < count; j++) {
            CHECK(k_formats[i].id != k_formats[j].id);
        }
    }
}

static void invalid_input_gives_an_empty_text(void)
{
    CHECK(strcmp(lp_text(LP_LANGUAGE_COUNT, LP_TEXT_BACK), "") == 0);
    CHECK(strcmp(lp_text((lp_language_t)-1, LP_TEXT_BACK), "") == 0);
    CHECK(strcmp(lp_text(LP_LANGUAGE_ENGLISH, LP_TEXT_COUNT), "") == 0);
    CHECK(strcmp(lp_text(LP_LANGUAGE_SPANISH, (lp_text_t)-1), "") == 0);
}

static void languages_differ_where_expected(void)
{
    CHECK(strcmp(lp_text(LP_LANGUAGE_ENGLISH, LP_TEXT_BACK), "Back") == 0);
    CHECK(strcmp(lp_text(LP_LANGUAGE_SPANISH, LP_TEXT_BACK), "Atrás") == 0);
    CHECK(strcmp(lp_text(LP_LANGUAGE_SPANISH, LP_TEXT_COMMANDER), "Commander") == 0);
}

static void table_pointers_are_found_in_both_languages(void)
{
    for (int id = 0; id < LP_TEXT_COUNT; id++) {
        for (int lang = 0; lang < LP_LANGUAGE_COUNT; lang++) {
            /* Every text is its own object, even where two ids read the same, so a pointer names one id. */
            lp_text_t found = LP_TEXT_COUNT;
            CHECK(lp_text_find(lp_text((lp_language_t)lang, (lp_text_t)id), &found));
            CHECK(found == (lp_text_t)id);
        }
    }
}

static void copies_and_other_strings_are_not_found(void)
{
    char copy[32];
    snprintf(copy, sizeof copy, "%s", lp_text(LP_LANGUAGE_ENGLISH, LP_TEXT_BACK));
    lp_text_t found = LP_TEXT_COUNT;
    CHECK(!lp_text_find(copy, &found));
    CHECK(found == LP_TEXT_COUNT);
    CHECK(!lp_text_find("Back", &found));
    CHECK(!lp_text_find("", &found));
    CHECK(!lp_text_find(NULL, &found));
    CHECK(!lp_text_find(lp_text(LP_LANGUAGE_ENGLISH, LP_TEXT_BACK), NULL));
}

int main(void)
{
    every_text_exists_in_both_languages();
    conversions_drop_flags_width_and_percent_signs();
    every_listed_format_is_listed_once();
    formats_take_the_listed_arguments();
    invalid_input_gives_an_empty_text();
    languages_differ_where_expected();
    table_pointers_are_found_in_both_languages();
    copies_and_other_strings_are_not_found();
    puts("text tests passed");
    return 0;
}
