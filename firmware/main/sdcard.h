/* The microSD slot: a FAT card mounted at LP_SDCARD_MOUNT at boot, and the lp_sdcard task that owns it afterwards:
 * the game archive, the settings backup and screenshots. Optional: the board runs the same without a card. */
#ifndef LP_SDCARD_H
#define LP_SDCARD_H

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"
#include "esp_lcd_types.h"

#define LP_SDCARD_MOUNT "/sdcard"

/* Mounts the card, logs what it is, then writes a probe file under LP_SDCARD_MOUNT "/lifepad", reads it back and
 * logs whether that worked. With a card that passed, starts the lp_sdcard task and arms the BOOT key, which saves
 * `panel`'s frame buffer as a screenshot. Call it once, after lp_display_start: the card's CLK and CMD are the
 * panel's init lines, and the panel takes no commands afterwards. Returns ESP_OK when the card is in use,
 * ESP_ERR_INVALID_STATE on a second call, or the error that left the card unusable (no card, not FAT, a failed
 * check, the task not starting), with nothing left mounted; the card is never formatted. A card removed later is
 * not noticed: there is no card-detect switch. Blocks for up to about a second. */
esp_err_t lp_sdcard_mount(esp_lcd_panel_handle_t panel);

/* The platform hooks of the card (lifepad/ui.h); all false while no card is in use.
 * lp_sdcard_archive and lp_sdcard_save_backup copy the text for the task and never block; call them from one task
 * only (the LVGL task). lp_sdcard_archive returns false when the task already holds 4 lines not yet written;
 * lp_sdcard_save_backup replaces a copy not yet written. lp_sdcard_load_backup reads the card: call it at boot
 * only (lp_ui_create does). */
bool lp_sdcard_archive(const char *line);
bool lp_sdcard_load_backup(char *text, size_t size);
bool lp_sdcard_save_backup(const char *text);

#endif
