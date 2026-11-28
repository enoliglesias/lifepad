/* The microSD slot: a FAT card mounted at LP_SDCARD_MOUNT at boot. Optional: the board runs the same without one. */
#ifndef LP_SDCARD_H
#define LP_SDCARD_H

#include "esp_err.h"

#define LP_SDCARD_MOUNT "/sdcard"

/* Mounts the card, logs what it is, then writes a probe file under LP_SDCARD_MOUNT "/lifepad", reads it back and
 * logs whether that worked. Call it once, after lp_board_init: the card's CLK and CMD are the panel's init lines,
 * and the panel takes no commands afterwards. Returns ESP_OK when the card is mounted and passed the check,
 * ESP_ERR_INVALID_STATE on a second call, or the error that left the card unusable (no card, not FAT, a failed
 * check), with nothing left mounted; the card is never formatted. A card removed later is not noticed: there is no
 * card-detect switch. Blocks for up to about a second. */
esp_err_t lp_sdcard_mount(void);

#endif
