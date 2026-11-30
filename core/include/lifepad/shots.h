/* The screenshots the BOOT key saves on the microSD card, as the companion page lists them: their file names and the
 * newest of them (see knowledge/architecture/companion.md). No file code; the host reads the folder. */
#ifndef LIFEPAD_SHOTS_H
#define LIFEPAD_SHOTS_H

#include <stddef.h>

/* The page lists at most this many, the newest. */
#define LP_SHOTS_MAX 100u

/* Returns the number of a screenshot's file name, "SHOTnnnn.BMP" exactly as the board writes it (upper case, four
 * digits), from 0 to 9999, or -1 for any other name and for NULL. */
int lp_shot_number(const char *name);

/* Adds `number` to `numbers`, which holds `count` numbers in descending order and has room for `max`, keeping the
 * `max` highest in descending order, and returns the new count. A number lower than every number of a full list is
 * left out, and a number already in the list is added again (a folder's names are unique). Returns `count` with
 * `numbers` untouched for a NULL `numbers`, a `count` above `max` or a negative
 * `number`. */
size_t lp_shots_keep(int *numbers, size_t count, size_t max, int number);

#endif
