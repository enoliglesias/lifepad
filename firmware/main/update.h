/* Firmware updates from the companion page (knowledge/architecture/companion.md, ADR 0007): the image goes to the app
 * slot that is not running, is checked, and boots after a restart; the new app is marked good after 10 s of UI. */
#ifndef LP_UPDATE_FW_H
#define LP_UPDATE_FW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lifepad/update.h"

/* The upload, from the web server's handler (one task at a time). lp_update_begin checks `size` against the free slot
 * and `head` (the image's first bytes, at least LP_UPDATE_HEADER_SIZE of them) with lp_update_check, then starts the
 * lp_update task, which prepares the slot. It returns LP_UPDATE_OK, LP_UPDATE_BUSY while another update runs (its
 * status untouched), or why it refused (the status then reports it as failed). lp_update_write hands `len` bytes to
 * the task and waits until they are written; lp_update_finish verifies the whole image and sets it to boot. Each
 * returns LP_UPDATE_OK or the error, which also ends the update (failed, the boot slot unchanged). lp_update_abort
 * ends an update that cannot go on (the phone stopped sending) with `why`. */
lp_update_error_t lp_update_begin(size_t size, const uint8_t *head, size_t head_len);
/* A write past the size given to lp_update_begin, or a finish before all of it, ends the update too (too big, lost).
 * The running app must be confirmed first: until then lp_update_begin answers LP_UPDATE_BUSY. */
lp_update_error_t lp_update_write(const void *data, size_t len);
lp_update_error_t lp_update_finish(void);
void lp_update_abort(lp_update_error_t why);

/* After a good lp_update_finish and its answer: the task waits about a second for the answer to leave, then for
 * lp_storage and lp_sdcard to finish what they hold (3 s at most), then restarts the board. Returns at once. */
void lp_update_restart(void);

/* Copies the update's status (for read_wifi). Safe from any task. */
void lp_update_read(lp_update_status_t *status);

/* Clears a finished or failed update's status back to idle, when Wi-Fi turns off. A running update is kept. */
void lp_update_clear(void);

typedef struct {
    char slot[17];                             /* the running app's partition label, "ota_0" or "ota_1" */
    bool pending;                              /* this app still waits for its first 10 s */
    char rolled_back[LP_UPDATE_VERSION_SIZE];  /* the version of an update that did not start, "" when none */
} lp_update_info_t;

/* For the status page: a copy of what lp_update_confirm_later read (all empty before it), kept up to date when the
 * app is confirmed. Safe from any task. */
void lp_update_info(lp_update_info_t *info);

/* Reads the running slot, its state and a rollback the bootloader made (and logs it). When an update left the
 * running app pending, creates a one-shot LVGL timer that marks it valid 10 s later. Call it once, holding the LVGL
 * lock, after lp_ui_create. */
void lp_update_confirm_later(void);

#endif
