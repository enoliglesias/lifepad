#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/text.h"
#include "lifepad/update.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

/* The first bytes of an ESP-IDF app image: the image header (magic 0xE9, the chip id at byte 12, little-endian), one
 * segment header, then the app description at byte 32 (magic word, the version at +16, the project name at +48). */
static void make_image(uint8_t image[LP_UPDATE_HEADER_SIZE], const char *project, const char *version)
{
    memset(image, 0, LP_UPDATE_HEADER_SIZE);
    image[0] = 0xE9;
    image[12] = 9; /* ESP32-S3 */
    image[32] = 0x32;
    image[33] = 0x54;
    image[34] = 0xCD;
    image[35] = 0xAB;
    memcpy(image + 32 + 16, version, strlen(version) < 32 ? strlen(version) : 32);
    memcpy(image + 32 + 48, project, strlen(project) < 32 ? strlen(project) : 32);
}

static void check_accepts_a_lifepad_image(void)
{
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    make_image(image, "lifepad", "0.3.0");
    char version[LP_UPDATE_VERSION_SIZE] = "";
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_OK);
    CHECK(strcmp(version, "0.3.0") == 0);
}

static void check_refuses_other_images(void)
{
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    char version[LP_UPDATE_VERSION_SIZE] = "kept";

    make_image(image, "lifepad", "0.3.0");
    image[0] = 0xE8;
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);

    make_image(image, "lifepad", "0.3.0");
    image[12] = 0; /* ESP32 */
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    make_image(image, "lifepad", "0.3.0");
    image[13] = 1; /* chip id 0x0109 */
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);

    make_image(image, "lifepad", "0.3.0");
    image[35] = 0xAC;
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);

    make_image(image, "hello_world", "0.3.0");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    make_image(image, "lifepadx", "0.3.0");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    make_image(image, "lifepa", "0.3.0");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    CHECK(strcmp(version, "kept") == 0);
}

static void check_refuses_a_version_it_cannot_show(void)
{
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    char version[LP_UPDATE_VERSION_SIZE] = "kept";

    make_image(image, "lifepad", "");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    make_image(image, "lifepad", "0.3\n");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    make_image(image, "lifepad", "0.3.0");
    image[32 + 16 + 3] = 0xC3; /* a byte outside printable ASCII */
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    CHECK(strcmp(version, "kept") == 0);
}

static void check_refuses_quotes_and_backslashes(void)
{
    /* The version goes into the API's JSON unescaped. */
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    char version[LP_UPDATE_VERSION_SIZE] = "kept";
    make_image(image, "lifepad", "0.3\"0");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    make_image(image, "lifepad", "0.3\\0");
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_NOT_LIFEPAD);
    CHECK(strcmp(version, "kept") == 0);
}

static void check_keeps_a_version_of_31_characters(void)
{
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    make_image(image, "lifepad", "0.3.0-6789abcdef0123456789ABCDE");
    char version[LP_UPDATE_VERSION_SIZE];
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_OK);
    CHECK(strcmp(version, "0.3.0-6789abcdef0123456789ABCDE") == 0);
}

static void check_cuts_a_version_of_32_characters(void)
{
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    make_image(image, "lifepad", "0.3.0-6789abcdef0123456789ABCDEF");
    char version[LP_UPDATE_VERSION_SIZE];
    CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_OK);
    CHECK(strcmp(version, "0.3.0-6789abcdef0123456789ABCDE") == 0);
}

static void check_refuses_versions_without_updates(void)
{
    /* Before 0.3.0 an app has one slot and never confirms itself: installed over Wi-Fi, it would roll back. */
    static const char *const k_old[] = {"0.2.0", "0.2.9", "v0.2.0", "0.1.0-3-g3f9a1c0", "3f9a1c0", "0.3", "0..3"};
    static const char *const k_new[] = {"0.3.0", "v0.3.0", "0.3.1", "0.10.0", "1.0.0", "0.3.0-dirty"};
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    char version[LP_UPDATE_VERSION_SIZE] = "kept";
    for (size_t i = 0; i < sizeof k_old / sizeof k_old[0]; i++) {
        make_image(image, "lifepad", k_old[i]);
        CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_TOO_OLD);
    }
    CHECK(strcmp(version, "kept") == 0);
    for (size_t i = 0; i < sizeof k_new / sizeof k_new[0]; i++) {
        make_image(image, "lifepad", k_new[i]);
        CHECK(lp_update_check(image, sizeof image, version) == LP_UPDATE_OK);
        CHECK(strcmp(version, k_new[i]) == 0);
    }
}

static void check_needs_the_whole_header(void)
{
    uint8_t image[LP_UPDATE_HEADER_SIZE];
    make_image(image, "lifepad", "0.3.0");
    char version[LP_UPDATE_VERSION_SIZE] = "kept";
    CHECK(lp_update_check(image, LP_UPDATE_HEADER_SIZE - 1, version) == LP_UPDATE_NOT_LIFEPAD);
    CHECK(lp_update_check(NULL, LP_UPDATE_HEADER_SIZE, version) == LP_UPDATE_NOT_LIFEPAD);
    CHECK(lp_update_check(image, sizeof image, NULL) == LP_UPDATE_NOT_LIFEPAD);
    CHECK(strcmp(version, "kept") == 0);
}

static void error_codes_match_the_api(void)
{
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_OK), "ok") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_NOT_LIFEPAD), "not-lifepad") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_BAD_IMAGE), "bad-image") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_TOO_BIG), "too-big") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_BUSY), "busy") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_TOO_OLD), "too-old") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_LOST), "lost") == 0);
    CHECK(strcmp(lp_update_error_code(LP_UPDATE_FLASH), "flash") == 0);
    CHECK(strcmp(lp_update_error_code((lp_update_error_t)99), "flash") == 0);
}

static const char k_months_en[] = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec";
static const char k_months_es[] = "ene feb mar abr may jun jul ago sep oct nov dic";

static void build_date_uses_the_language_months(void)
{
    char out[LP_UPDATE_DATE_SIZE];
    CHECK(lp_update_build_date("Dec  4 2026", k_months_en, out, sizeof out));
    CHECK(strcmp(out, "4 Dec 2026") == 0);
    CHECK(lp_update_build_date("Dec  4 2026", k_months_es, out, sizeof out));
    CHECK(strcmp(out, "4 dic 2026") == 0);
    CHECK(lp_update_build_date("Jan 31 2027", k_months_es, out, sizeof out));
    CHECK(strcmp(out, "31 ene 2027") == 0);
}

static void build_date_reads_every_month_of_both_languages(void)
{
    static const char k_english[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const lp_language_t languages[] = {LP_LANGUAGE_ENGLISH, LP_LANGUAGE_SPANISH};
    for (size_t l = 0; l < sizeof languages / sizeof languages[0]; l++) {
        const char *months = lp_text(languages[l], LP_TEXT_MONTHS);
        for (int m = 0; m < 12; m++) {
            char date[12];
            snprintf(date, sizeof date, "%.3s 28 2026", k_english + 3 * m);
            char out[LP_UPDATE_DATE_SIZE];
            CHECK(lp_update_build_date(date, months, out, sizeof out));
            CHECK(strncmp(out, "28 ", 3) == 0);
            CHECK(strcmp(out + strlen(out) - 5, " 2026") == 0);
        }
    }
}

static void build_date_fits_exactly(void)
{
    char out[LP_UPDATE_DATE_SIZE];
    /* "4 Dec 2026" is 10 characters: it needs 11 bytes. */
    CHECK(lp_update_build_date("Dec  4 2026", k_months_en, out, 11));
    CHECK(strcmp(out, "4 Dec 2026") == 0);
    CHECK(!lp_update_build_date("Dec  4 2026", "January February March April May June July August September October "
                                               "November December",
                                out, sizeof out));
}

static void build_date_refuses_what_it_cannot_read(void)
{
    char out[LP_UPDATE_DATE_SIZE] = "kept";
    CHECK(!lp_update_build_date("Foo  4 2026", k_months_en, out, sizeof out));
    CHECK(!lp_update_build_date("Dec 32 2026", k_months_en, out, sizeof out));
    CHECK(!lp_update_build_date("Dec  0 2026", k_months_en, out, sizeof out));
    CHECK(!lp_update_build_date("Dec  4 26", k_months_en, out, sizeof out));
    CHECK(!lp_update_build_date("2026-12-04", k_months_en, out, sizeof out));
    CHECK(!lp_update_build_date("Dec  4 2026", "Jan Feb", out, sizeof out));
    CHECK(!lp_update_build_date(NULL, k_months_en, out, sizeof out));
    CHECK(!lp_update_build_date("Dec  4 2026", NULL, out, sizeof out));
    CHECK(!lp_update_build_date("Dec  4 2026", k_months_en, out, 10));
    CHECK(strcmp(out, "kept") == 0);
    CHECK(!lp_update_build_date("Dec  4 2026", k_months_en, NULL, 16));
}

int main(void)
{
    check_accepts_a_lifepad_image();
    check_refuses_other_images();
    check_refuses_a_version_it_cannot_show();
    check_refuses_quotes_and_backslashes();
    check_keeps_a_version_of_31_characters();
    check_cuts_a_version_of_32_characters();
    check_refuses_versions_without_updates();
    check_needs_the_whole_header();
    error_codes_match_the_api();
    build_date_uses_the_language_months();
    build_date_reads_every_month_of_both_languages();
    build_date_fits_exactly();
    build_date_refuses_what_it_cannot_read();
    puts("update: all tests passed");
    return 0;
}
