/* The companion page's status: everything the board knows about itself, as JSON (knowledge/architecture/companion.md). */
#ifndef LP_STATUS_H
#define LP_STATUS_H

#include <stddef.h>

/* Bytes that hold any status, with its NUL. */
#define LP_STATUS_JSON_MAX 8192

/* Writes the status, NUL-terminated, and returns its length; 0 (with `out` an empty text) when it does not fit in
 * `size`, or 0 when `out` is NULL.
 * Takes the LVGL lock for the game and the LVGL pool (up to 1 s; without it they are left out). Call it from one
 * task only (the web server's): the frame and CPU counters compare against its previous call. */
size_t lp_status_json(char *out, size_t size);

#endif
