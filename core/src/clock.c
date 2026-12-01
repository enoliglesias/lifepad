#include "lifepad/clock.h"

#include <stdio.h>

#define YEAR_FIRST 2000u
#define YEAR_LAST 2099u
#define SECONDS_PER_DAY 86400u
#define TEXT_LEN (LP_CLOCK_TEXT_SIZE - 1u)

static bool is_leap(uint32_t year)
{
    return (year % 4u == 0u && year % 100u != 0u) || year % 400u == 0u;
}

static uint8_t days_in_month(uint32_t year, uint32_t month)
{
    static const uint8_t k_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2u && is_leap(year) ? 29u : k_days[month - 1u];
}

bool lp_clock_valid(const lp_clock_t *clock)
{
    return clock != NULL && clock->year >= YEAR_FIRST && clock->year <= YEAR_LAST && clock->month >= 1u &&
           clock->month <= 12u && clock->day >= 1u && clock->day <= days_in_month(clock->year, clock->month) &&
           clock->hour < 24u && clock->minute < 60u && clock->second < 60u;
}

/* Howard Hinnant's days_from_civil, for dates from 1970 on (the valid range is well inside). */
static uint32_t days_from_civil(uint32_t year, uint32_t month, uint32_t day)
{
    year -= month <= 2u;
    const uint32_t era = year / 400u;
    const uint32_t yoe = year - era * 400u;
    const uint32_t doy = (153u * (month > 2u ? month - 3u : month + 9u) + 2u) / 5u + day - 1u;
    const uint32_t doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097u + doe - 719468u;
}

bool lp_clock_to_seconds(const lp_clock_t *clock, uint32_t *seconds)
{
    if (!lp_clock_valid(clock) || seconds == NULL) {
        return false;
    }
    const uint32_t days = days_from_civil(clock->year, clock->month, clock->day);
    *seconds = days * SECONDS_PER_DAY + clock->hour * 3600u + clock->minute * 60u + clock->second;
    return true;
}

bool lp_clock_from_seconds(uint32_t seconds, lp_clock_t *clock)
{
    if (clock == NULL) {
        return false;
    }
    /* Howard Hinnant's civil_from_days. */
    const uint32_t days = seconds / SECONDS_PER_DAY;
    const uint32_t rest = seconds % SECONDS_PER_DAY;
    const uint32_t z = days + 719468u;
    const uint32_t era = z / 146097u;
    const uint32_t doe = z - era * 146097u;
    const uint32_t yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    const uint32_t doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    const uint32_t mp = (5u * doy + 2u) / 153u;
    const uint32_t day = doy - (153u * mp + 2u) / 5u + 1u;
    const uint32_t month = mp < 10u ? mp + 3u : mp - 9u;
    const uint32_t year = yoe + era * 400u + (month <= 2u);
    if (year < YEAR_FIRST || year > YEAR_LAST) {
        return false;
    }
    *clock = (lp_clock_t){
        .year = (uint16_t)year,
        .month = (uint8_t)month,
        .day = (uint8_t)day,
        .hour = (uint8_t)(rest / 3600u),
        .minute = (uint8_t)(rest % 3600u / 60u),
        .second = (uint8_t)(rest % 60u),
    };
    return true;
}

/* Reads `count` digits at `text` into `value`; false when one is not a digit. */
static bool digits(const char *text, unsigned count, uint32_t *value)
{
    uint32_t n = 0;
    for (unsigned i = 0; i < count; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        n = n * 10u + (uint32_t)(text[i] - '0');
    }
    *value = n;
    return true;
}

bool lp_clock_parse(const char *text, lp_clock_t *clock)
{
    if (text == NULL || clock == NULL) {
        return false;
    }
    /* "YYYY-MM-DD HH:MM:SS": the separators at fixed places, and nothing after the seconds. */
    for (unsigned i = 0; i < TEXT_LEN; i++) {
        if (text[i] == '\0') {
            return false;
        }
    }
    if (text[TEXT_LEN] != '\0' || text[4] != '-' || text[7] != '-' || (text[10] != ' ' && text[10] != 'T') ||
        text[13] != ':' || text[16] != ':') {
        return false;
    }
    uint32_t year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (!digits(text, 4, &year) || !digits(text + 5, 2, &month) || !digits(text + 8, 2, &day) ||
        !digits(text + 11, 2, &hour) || !digits(text + 14, 2, &minute) || !digits(text + 17, 2, &second)) {
        return false;
    }
    if (year > YEAR_LAST) {
        return false;
    }
    const lp_clock_t read = {
        .year = (uint16_t)year,
        .month = (uint8_t)month,
        .day = (uint8_t)day,
        .hour = (uint8_t)hour,
        .minute = (uint8_t)minute,
        .second = (uint8_t)second,
    };
    if (!lp_clock_valid(&read)) {
        return false;
    }
    *clock = read;
    return true;
}

size_t lp_clock_format(const lp_clock_t *clock, char *out, size_t size)
{
    if (!lp_clock_valid(clock) || out == NULL || size < LP_CLOCK_TEXT_SIZE) {
        return 0;
    }
    const int len = snprintf(out, size, "%04u-%02u-%02u %02u:%02u:%02u", (unsigned)clock->year, (unsigned)clock->month,
                             (unsigned)clock->day, (unsigned)clock->hour, (unsigned)clock->minute,
                             (unsigned)clock->second);
    return len == (int)TEXT_LEN ? TEXT_LEN : 0;
}
