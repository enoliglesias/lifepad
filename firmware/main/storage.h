/* The game and the playgroup records in NVS, in a partition of their own. Loads run at boot; saves are handed to a
 * task, so the LVGL task never waits for the flash. */
#ifndef LP_STORAGE_H
#define LP_STORAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "lifepad/records.h"
#include "lifepad/save.h"

/* Opens the `lp_state` partition (erasing it first when NVS cannot use it: no free pages, or a newer NVS format)
 * and starts the task that writes the blobs. Returns ESP_OK, ESP_ERR_INVALID_STATE on a second call, or the first
 * error; the load and save functions then return false. Cannot be retried after a failure: what it opened stays. */
esp_err_t lp_storage_init(void);

/* Read the stored game or records blob into `save` and return true; false when there is none, it has another size
 * (a build with another layout wrote it), it cannot be read, `save` is NULL or the storage did not start. A read that
 * fails partway may leave part of a blob in `save`, which the caller ignores on false. Block on the flash: call them
 * at boot only (lp_ui_create does). */
bool lp_storage_load(lp_save_t *save);
bool lp_storage_load_records(lp_records_save_t *save);

/* Copy `save` for the storage task, replacing a copy it has not written yet, and return true; false for NULL or when
 * the storage did not start. Never block, so they can be called from LVGL context. The task writes the latest copy
 * of each blob at once, and retries a failed write after 1 s, then 2, 4... up to 60 s. */
bool lp_storage_save(const lp_save_t *save);
bool lp_storage_save_records(const lp_records_save_t *save);

/* True when the storage task holds nothing to write: no copy queued, none pending (a failing write keeps its blob
 * pending), or the storage did not start. Safe from any task; a restart waits for it. */
bool lp_storage_idle(void);

typedef struct {
    uint32_t used;   /* NVS entries of the partition */
    uint32_t free;
    uint32_t total;
    uint32_t saves;  /* blobs written since boot */
    uint32_t failed; /* writes that failed since boot (each retry counts) */
} lp_storage_stats_t;

/* Fills `stats` for the status page; the entries are 0 when the storage did not start. Safe from any task. */
void lp_storage_stats(lp_storage_stats_t *stats);

#endif
