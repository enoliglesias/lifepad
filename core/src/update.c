#include "lifepad/update.h"

#include <stdio.h>
#include <string.h>

/* Offsets in an ESP-IDF app image (esp_image_header_t, esp_image_segment_header_t, esp_app_desc_t). */
#define IMAGE_MAGIC 0xE9u
#define CHIP_ID_AT 12u
#define CHIP_ID_ESP32S3 9u
#define APP_DESC_AT 32u
#define APP_DESC_MAGIC 0xABCD5432u
#define VERSION_AT (APP_DESC_AT + 16u)
#define PROJECT_AT (APP_DESC_AT + 48u)
#define FIELD_SIZE 32u
#define MONTH_MAX 8u

static const char k_project[] = "lifepad";

static uint32_t read_le(const uint8_t *p, size_t bytes)
{
    uint32_t value = 0;
    for (size_t i = bytes; i > 0; i--) {
        value = value << 8 | p[i - 1];
    }
    return value;
}

/* Reads "X.Y.Z" (an optional "v" first; anything may follow) into `parts`; false when the text does not start so. */
static bool parse_version(const char *text, unsigned long parts[3])
{
    const char *p = text[0] == 'v' ? text + 1 : text;
    for (int i = 0; i < 3; i++) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        unsigned long value = 0;
        while (*p >= '0' && *p <= '9') {
            value = value < 100000ul ? value * 10ul + (unsigned long)(*p - '0') : value;
            p++;
        }
        parts[i] = value;
        if (i < 2 && *p++ != '.') {
            return false;
        }
    }
    return true;
}

static bool version_has_updates(const char *version)
{
    unsigned long have[3];
    unsigned long need[3];
    if (!parse_version(version, have) || !parse_version(LP_UPDATE_MIN_VERSION, need)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        if (have[i] != need[i]) {
            return have[i] > need[i];
        }
    }
    return true;
}

lp_update_error_t lp_update_check(const uint8_t *data, size_t len, char version[LP_UPDATE_VERSION_SIZE])
{
    if (data == NULL || version == NULL || len < LP_UPDATE_HEADER_SIZE) {
        return LP_UPDATE_NOT_LIFEPAD;
    }
    if (data[0] != IMAGE_MAGIC || read_le(data + CHIP_ID_AT, 2) != CHIP_ID_ESP32S3 ||
        read_le(data + APP_DESC_AT, 4) != APP_DESC_MAGIC) {
        return LP_UPDATE_NOT_LIFEPAD;
    }
    /* The name with its NUL, so "lifepadx" is another project. */
    if (memcmp(data + PROJECT_AT, k_project, sizeof k_project) != 0) {
        return LP_UPDATE_NOT_LIFEPAD;
    }
    const uint8_t *field = data + VERSION_AT;
    size_t n = 0;
    while (n < LP_UPDATE_VERSION_SIZE - 1 && field[n] != '\0') {
        /* Printable, and nothing JSON would need escaped: the API answers it as is. */
        if (field[n] < 0x20 || field[n] > 0x7E || field[n] == '"' || field[n] == '\\') {
            return LP_UPDATE_NOT_LIFEPAD;
        }
        n++;
    }
    if (n == 0) {
        return LP_UPDATE_NOT_LIFEPAD;
    }
    char text[LP_UPDATE_VERSION_SIZE];
    memcpy(text, field, n);
    text[n] = '\0';
    if (!version_has_updates(text)) {
        return LP_UPDATE_TOO_OLD;
    }
    memcpy(version, text, n + 1);
    return LP_UPDATE_OK;
}

const char *lp_update_error_code(lp_update_error_t error)
{
    switch (error) {
    case LP_UPDATE_OK:
        return "ok";
    case LP_UPDATE_NOT_LIFEPAD:
        return "not-lifepad";
    case LP_UPDATE_BAD_IMAGE:
        return "bad-image";
    case LP_UPDATE_TOO_BIG:
        return "too-big";
    case LP_UPDATE_BUSY:
        return "busy";
    case LP_UPDATE_TOO_OLD:
        return "too-old";
    case LP_UPDATE_LOST:
        return "lost";
    default:
        return "flash";
    }
}

/* Copies the `index`th space-separated name of `months` into `out`; false when there is no such name or it is too
 * long. */
static bool month_name(const char *months, int index, char out[MONTH_MAX])
{
    const char *p = months;
    for (int i = 0; i < index; i++) {
        p = strchr(p, ' ');
        if (p == NULL) {
            return false;
        }
        p++;
    }
    const size_t len = strcspn(p, " ");
    if (len == 0 || len >= MONTH_MAX) {
        return false;
    }
    memcpy(out, p, len);
    out[len] = '\0';
    return true;
}

bool lp_update_build_date(const char *date, const char *months, char *out, size_t size)
{
    static const char k_english[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    if (date == NULL || months == NULL || out == NULL || strlen(date) != 11 || date[3] != ' ' || date[6] != ' ') {
        return false;
    }
    int month = -1;
    for (int m = 0; m < 12; m++) {
        if (memcmp(date, k_english + 3 * m, 3) == 0) {
            month = m;
        }
    }
    const char d1 = date[4] == ' ' ? '0' : date[4];
    const char d2 = date[5];
    int year = 0;
    for (int i = 7; i < 11; i++) {
        if (date[i] < '0' || date[i] > '9') {
            return false;
        }
        year = year * 10 + (date[i] - '0');
    }
    if (month < 0 || d1 < '0' || d1 > '3' || d2 < '0' || d2 > '9') {
        return false;
    }
    const int day = (d1 - '0') * 10 + (d2 - '0');
    char name[MONTH_MAX];
    if (day < 1 || day > 31 || !month_name(months, month, name)) {
        return false;
    }
    char text[LP_UPDATE_DATE_SIZE + MONTH_MAX];
    const int len = snprintf(text, sizeof text, "%d %s %d", day, name, year);
    if (len < 0 || (size_t)len >= size) {
        return false;
    }
    memcpy(out, text, (size_t)len + 1);
    return true;
}
