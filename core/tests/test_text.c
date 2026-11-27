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

/* Writes the conversions of a printf format ("%u", "%lu", "%%"...) into `out`, in order, separated by spaces. */
static void conversions(const char *format, char *out, size_t size)
{
    size_t len = 0;
    out[0] = '\0';
    for (const char *p = format; *p != '\0'; p++) {
        if (*p != '%') {
            continue;
        }
        const char *start = p++;
        while (*p == 'l' || *p == 'z' || (*p >= '0' && *p <= '9')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const int written = snprintf(out + len, size - len, "%.*s ", (int)(p - start + 1), start);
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

static void both_languages_take_the_same_arguments(void)
{
    for (int id = 0; id < LP_TEXT_COUNT; id++) {
        char english[64];
        char spanish[64];
        conversions(lp_text(LP_LANGUAGE_ENGLISH, (lp_text_t)id), english, sizeof english);
        conversions(lp_text(LP_LANGUAGE_SPANISH, (lp_text_t)id), spanish, sizeof spanish);
        if (strcmp(english, spanish) != 0) {
            fprintf(stderr, "text %d: \"%s\" in English, \"%s\" in Spanish\n", id, english, spanish);
        }
        CHECK(strcmp(english, spanish) == 0);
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
    both_languages_take_the_same_arguments();
    invalid_input_gives_an_empty_text();
    languages_differ_where_expected();
    table_pointers_are_found_in_both_languages();
    copies_and_other_strings_are_not_found();
    puts("text tests passed");
    return 0;
}
