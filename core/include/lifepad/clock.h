/* The pad's clock as a local date and time: its range, its text form and the seconds the UI reads (see
 * knowledge/architecture/firmware.md, Clock). No chip code; the host reads and writes the clock. */
#ifndef LIFEPAD_CLOCK_H
#define LIFEPAD_CLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* "YYYY-MM-DD HH:MM:SS" and its NUL. */
#define LP_CLOCK_TEXT_SIZE 20u

typedef struct {
    uint16_t year;  /* 2000..2099 */
    uint8_t month;  /* 1..12 */
    uint8_t day;    /* 1..31, as the month allows */
    uint8_t hour;   /* 0..23 */
    uint8_t minute; /* 0..59 */
    uint8_t second; /* 0..59 */
} lp_clock_t;

/* True for a real date and time from 2000-01-01 00:00:00 to 2099-12-31 23:59:59, the range the board's clock chip
 * keeps; false for NULL. */
bool lp_clock_valid(const lp_clock_t *clock);

/* Writes the seconds from 1970-01-01 00:00:00 of the same clock to `seconds`, as the UI's read_time hook gives them,
 * and returns true; returns false (`seconds` untouched) for an invalid clock or NULL. */
bool lp_clock_to_seconds(const lp_clock_t *clock, uint32_t *seconds);

/* The reverse: returns false (`clock` untouched) for seconds outside the valid range or NULL. */
bool lp_clock_from_seconds(uint32_t seconds, lp_clock_t *clock);

/* Reads exactly "YYYY-MM-DD HH:MM:SS" (or with a 'T' between date and time) into `clock` and returns true when it is
 * a valid time; otherwise returns false with `clock` untouched. */
bool lp_clock_parse(const char *text, lp_clock_t *clock);

/* Writes "YYYY-MM-DD HH:MM:SS" and its NUL and returns its length (19); returns 0 (`out` untouched) for an invalid
 * clock, NULL or a `size` below LP_CLOCK_TEXT_SIZE. */
size_t lp_clock_format(const lp_clock_t *clock, char *out, size_t size);

#endif
