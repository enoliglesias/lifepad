/* The firmware update from the companion page: its status as the Wi-Fi screen reads it, the check of an image's first
 * bytes and the build date as About shows it (see knowledge/architecture/companion.md). No flash code; the host
 * writes the image. */
#ifndef LIFEPAD_UPDATE_H
#define LIFEPAD_UPDATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The image header (24 bytes), its first segment header (8) and the app description (256). */
#define LP_UPDATE_HEADER_SIZE 288u
/* The app description's version field holds 32 bytes; one is kept for the NUL. */
#define LP_UPDATE_VERSION_SIZE 32u
/* The first version with two app slots and the confirmation after 10 s: an older app installed over Wi-Fi would
 * never confirm itself and could not take the next update. */
#define LP_UPDATE_MIN_VERSION "0.3.0"
/* "31 Dec 2026" and room for longer month names. */
#define LP_UPDATE_DATE_SIZE 16u

typedef enum {
    LP_UPDATE_IDLE,
    LP_UPDATE_RUNNING,    /* the image is arriving and being written, then checked */
    LP_UPDATE_RESTARTING, /* written, checked and set to boot: the board restarts */
    LP_UPDATE_FAILED,     /* the last update did not install; the board runs what it ran */
} lp_update_state_t;

typedef enum {
    LP_UPDATE_OK,
    LP_UPDATE_NOT_LIFEPAD, /* not a Lifepad app for the ESP32-S3 */
    LP_UPDATE_BAD_IMAGE,   /* the whole image failed its check (checksum, SHA-256) */
    LP_UPDATE_TOO_BIG,     /* larger than the app slot, or empty */
    LP_UPDATE_BUSY,        /* another update is running, or the running app is not confirmed yet */
    LP_UPDATE_TOO_OLD,     /* a version from before updates over Wi-Fi (LP_UPDATE_MIN_VERSION) */
    LP_UPDATE_LOST,        /* the phone stopped sending */
    LP_UPDATE_FLASH,       /* the flash could not be written */
} lp_update_error_t;

typedef struct {
    lp_update_state_t state;
    uint8_t percent;                       /* of the image written, 0..100 */
    char version[LP_UPDATE_VERSION_SIZE]; /* the image's, once its first bytes arrived */
    lp_update_error_t error;               /* why the last update failed; LP_UPDATE_OK otherwise */
} lp_update_status_t;

/* Checks the first LP_UPDATE_HEADER_SIZE bytes of an app image: the image header's magic byte (0xE9) and chip id
 * (the ESP32-S3's), the app description's magic word, its project name ("lifepad") and its version (1 to 31
 * printable ASCII characters other than " and \, cut at 31), which it copies to `version`. Returns LP_UPDATE_OK;
 * LP_UPDATE_TOO_OLD for a version that does not start with "X.Y.Z" (an optional "v" first) at least
 * LP_UPDATE_MIN_VERSION, as the builds before it may (git describe); or LP_UPDATE_NOT_LIFEPAD for anything else, a
 * `len` under LP_UPDATE_HEADER_SIZE or a NULL argument. `version` is untouched unless it returns LP_UPDATE_OK. */
lp_update_error_t lp_update_check(const uint8_t *data, size_t len, char version[LP_UPDATE_VERSION_SIZE]);

/* The word the companion page's API answers for `error`: "ok", "not-lifepad", "bad-image", "too-big", "busy",
 * "too-old", "lost" or "flash" (also for a value out of range). */
const char *lp_update_error_code(lp_update_error_t error);

/* Writes a build date as the compiler gives it ("Dec  4 2026", __DATE__'s form) as "4 Dec 2026", with the month
 * taken from `months`: twelve names separated by single spaces, January first. Returns false (`out` untouched) for
 * a NULL argument, a date or month list it cannot read, or a text that does not fit in `size`. */
bool lp_update_build_date(const char *date, const char *months, char *out, size_t size);

#endif
