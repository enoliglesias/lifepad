/* Switching the board off (knowledge/architecture/firmware.md, Power): the power_off hook and the task that waits
 * for the saves, lets go of the power and, when it stays (on USB), sleeps until the power key. */
#ifndef LP_POWER_H
#define LP_POWER_H

#include "esp_err.h"

/* Starts the lp_power task. Call after lp_board_init, lp_storage_init, lp_sdcard_mount and lp_wifi_init. Returns
 * ESP_ERR_NO_MEM when the task cannot be made, or ESP_ERR_INVALID_STATE on a second call. */
esp_err_t lp_power_init(void);

/* The power_off hook (lifepad/ui.h): wakes the task and returns at once. Safe from LVGL context; a second call does
 * nothing more. Ignored before lp_power_init. */
void lp_power_off(void);

#endif
