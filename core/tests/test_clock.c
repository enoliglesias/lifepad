#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/clock.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static lp_clock_t at(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second)
{
    return (lp_clock_t){year, month, day, hour, minute, second};
}

static bool same(const lp_clock_t *a, const lp_clock_t *b)
{
    return a->year == b->year && a->month == b->month && a->day == b->day && a->hour == b->hour &&
           a->minute == b->minute && a->second == b->second;
}

static void accepts_the_chips_range(void)
{
    const lp_clock_t first = at(2000, 1, 1, 0, 0, 0);
    const lp_clock_t last = at(2099, 12, 31, 23, 59, 59);
    const lp_clock_t now = at(2026, 12, 1, 18, 30, 5);
    CHECK(lp_clock_valid(&first));
    CHECK(lp_clock_valid(&last));
    CHECK(lp_clock_valid(&now));
}

static void refuses_what_is_not_a_time(void)
{
    const lp_clock_t bad[] = {
        at(1999, 12, 31, 23, 59, 59), at(2100, 1, 1, 0, 0, 0), at(2026, 0, 1, 0, 0, 0), at(2026, 13, 1, 0, 0, 0),
        at(2026, 1, 0, 0, 0, 0),      at(2026, 1, 32, 0, 0, 0), at(2026, 4, 31, 0, 0, 0), at(2026, 2, 29, 0, 0, 0),
        at(2026, 1, 1, 24, 0, 0),     at(2026, 1, 1, 0, 60, 0), at(2026, 1, 1, 0, 0, 60),
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(!lp_clock_valid(&bad[i]));
    }
    CHECK(!lp_clock_valid(NULL));
}

static void knows_leap_years(void)
{
    const lp_clock_t leap = at(2028, 2, 29, 12, 0, 0);
    const lp_clock_t century = at(2000, 2, 29, 12, 0, 0); /* 2000 is a leap year: divisible by 400 */
    CHECK(lp_clock_valid(&leap));
    CHECK(lp_clock_valid(&century));
}

static void counts_seconds_like_the_ui(void)
{
    uint32_t seconds = 0;
    const lp_clock_t first = at(2000, 1, 1, 0, 0, 0);
    CHECK(lp_clock_to_seconds(&first, &seconds));
    CHECK(seconds == 946684800u);
    const lp_clock_t now = at(2026, 12, 1, 18, 30, 5);
    CHECK(lp_clock_to_seconds(&now, &seconds));
    CHECK(seconds == 1796149805u);
    const lp_clock_t last = at(2099, 12, 31, 23, 59, 59);
    CHECK(lp_clock_to_seconds(&last, &seconds));
    CHECK(seconds == 4102444799u);
}

static void turns_seconds_back_into_the_same_time(void)
{
    const lp_clock_t times[] = {at(2000, 1, 1, 0, 0, 0), at(2000, 2, 29, 23, 59, 59), at(2024, 3, 1, 0, 0, 0),
                                at(2026, 12, 1, 18, 30, 5), at(2099, 12, 31, 23, 59, 59)};
    for (size_t i = 0; i < sizeof times / sizeof times[0]; i++) {
        uint32_t seconds = 0;
        lp_clock_t back = {0};
        CHECK(lp_clock_to_seconds(&times[i], &seconds));
        CHECK(lp_clock_from_seconds(seconds, &back));
        CHECK(same(&back, &times[i]));
    }
}

static void leaves_outputs_alone_on_failure(void)
{
    uint32_t seconds = 7;
    const lp_clock_t bad = at(2026, 2, 30, 0, 0, 0);
    CHECK(!lp_clock_to_seconds(&bad, &seconds));
    CHECK(seconds == 7);
    CHECK(!lp_clock_to_seconds(NULL, &seconds));
    CHECK(!lp_clock_to_seconds(&bad, NULL));

    lp_clock_t kept = at(2026, 1, 2, 3, 4, 5);
    const lp_clock_t copy = kept;
    CHECK(!lp_clock_from_seconds(946684799u, &kept)); /* 1999-12-31 23:59:59 */
    CHECK(!lp_clock_from_seconds(4102444800u, &kept)); /* 2100-01-01 00:00:00 */
    CHECK(!lp_clock_from_seconds(0, &kept));
    CHECK(same(&kept, &copy));
    CHECK(!lp_clock_from_seconds(1796149805u, NULL));
}

static void reads_the_pages_text(void)
{
    lp_clock_t clock = {0};
    const lp_clock_t want = at(2026, 12, 1, 18, 30, 5);
    CHECK(lp_clock_parse("2026-12-01 18:30:05", &clock));
    CHECK(same(&clock, &want));
    clock = (lp_clock_t){0};
    CHECK(lp_clock_parse("2026-12-01T18:30:05", &clock));
    CHECK(same(&clock, &want));
}

static void refuses_other_texts(void)
{
    static const char *const bad[] = {
        NULL,
        "",
        "2026-12-01",
        "2026-12-01 18:30",
        "2026-12-01 18:30:05Z",
        "2026-12-01 18:30:05 ",
        " 2026-12-01 18:30:05",
        "2026-12-1 18:30:05",
        "2026/12/01 18:30:05",
        "2026-12-01_18:30:05",
        "2026-12-01 18.30.05",
        "2O26-12-01 18:30:05",
        "2026-12-01 18:30:+5",
        "2026-02-30 12:00:00",
        "2026-12-01 24:00:00",
        "1999-12-31 23:59:59",
        "2100-01-01 00:00:00",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        lp_clock_t clock = at(2026, 1, 2, 3, 4, 5);
        const lp_clock_t copy = clock;
        CHECK(!lp_clock_parse(bad[i], &clock));
        CHECK(same(&clock, &copy));
    }
    CHECK(!lp_clock_parse("2026-12-01 18:30:05", NULL));
}

static void writes_the_same_text_back(void)
{
    char out[LP_CLOCK_TEXT_SIZE];
    const lp_clock_t now = at(2026, 12, 1, 8, 3, 5);
    CHECK(lp_clock_format(&now, out, sizeof out) == 19);
    CHECK(strcmp(out, "2026-12-01 08:03:05") == 0);
    lp_clock_t back = {0};
    CHECK(lp_clock_parse(out, &back));
    CHECK(same(&back, &now));
}

static void format_refuses_what_it_cannot_write(void)
{
    char out[LP_CLOCK_TEXT_SIZE] = "kept";
    const lp_clock_t now = at(2026, 12, 1, 8, 3, 5);
    const lp_clock_t bad = at(2026, 2, 30, 0, 0, 0);
    CHECK(lp_clock_format(&bad, out, sizeof out) == 0);
    CHECK(lp_clock_format(&now, out, LP_CLOCK_TEXT_SIZE - 1) == 0);
    CHECK(strcmp(out, "kept") == 0);
    CHECK(lp_clock_format(NULL, out, sizeof out) == 0);
    CHECK(lp_clock_format(&now, NULL, sizeof out) == 0);
}

static void every_day_of_the_range_round_trips(void)
{
    lp_clock_t day = {2000, 1, 1, 12, 0, 0};
    uint32_t previous = 0;
    CHECK(lp_clock_to_seconds(&day, &previous));
    unsigned days = 1;
    for (;;) {
        /* The next day, by the calendar rule lp_clock_valid applies. */
        lp_clock_t next = day;
        next.day++;
        if (!lp_clock_valid(&next)) {
            next.day = 1;
            next.month++;
            if (next.month > 12) {
                next.month = 1;
                next.year++;
            }
        }
        if (!lp_clock_valid(&next)) {
            break;
        }
        uint32_t seconds = 0;
        lp_clock_t back = {0};
        CHECK(lp_clock_to_seconds(&next, &seconds));
        CHECK(seconds - previous == 86400u);
        CHECK(lp_clock_from_seconds(seconds, &back));
        CHECK(same(&back, &next));
        previous = seconds;
        day = next;
        days++;
    }
    CHECK(day.year == 2099 && day.month == 12 && day.day == 31);
    CHECK(days == 36525u); /* 100 years, 25 of them leap years (2000 included) */
}

static void more_edges(void)
{
    lp_clock_t clock = at(2026, 1, 2, 3, 4, 5);
    const lp_clock_t copy = clock;
    CHECK(!lp_clock_from_seconds(UINT32_MAX, &clock));
    CHECK(!lp_clock_parse("0000-01-01 00:00:00", &clock));
    CHECK(!lp_clock_parse("2026-12-01T25:00:00", &clock));
    CHECK(same(&clock, &copy));
    char out[64];
    CHECK(lp_clock_format(&copy, out, sizeof out) == 19);
    CHECK(strcmp(out, "2026-01-02 03:04:05") == 0);
}

int main(void)
{
    accepts_the_chips_range();
    refuses_what_is_not_a_time();
    knows_leap_years();
    counts_seconds_like_the_ui();
    turns_seconds_back_into_the_same_time();
    leaves_outputs_alone_on_failure();
    reads_the_pages_text();
    refuses_other_texts();
    writes_the_same_text_back();
    format_refuses_what_it_cannot_write();
    every_day_of_the_range_round_trips();
    more_edges();
    puts("clock: all tests passed");
    return 0;
}
