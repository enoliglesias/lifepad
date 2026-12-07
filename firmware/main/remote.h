/* The Bluetooth LE remote (knowledge/domain/remote.md, knowledge/architecture/firmware.md#remote): the lp_remote task
 * starts and stops NimBLE, searches, pairs and keeps the paired remote connected, so the UI's hooks never wait. */
#ifndef LP_REMOTE_FW_H
#define LP_REMOTE_FW_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "lifepad/remote.h"

/* Why Bluetooth is held off; each one holds it until its own lp_remote_resume. */
typedef enum {
    LP_REMOTE_PAUSE_WIFI = 1u << 0,
    LP_REMOTE_PAUSE_POWER = 1u << 1, /* never resumed: the board is switching off */
} lp_remote_pause_t;

/* Reads the paired remote from ESP-IDF's NVS partition (opened by lp_wifi_init before) and starts the lp_remote task.
 * Bluetooth stays off until lp_remote_start. Returns ESP_OK, ESP_ERR_INVALID_STATE on a second call, or why the task
 * could not start (the hooks then do nothing). Without NVS a pairing lasts until the board restarts. */
esp_err_t lp_remote_init(void);

/* Lets the task turn Bluetooth on when a remote is paired or a search is asked: after the boot's random seeds, which
 * need the radio off. Safe to call before lp_remote_init succeeded (it does nothing). */
void lp_remote_start(void);

/* Turns Bluetooth off for `why` and waits up to 3 s for it to be off (or for a start under way to end and stop);
 * lp_remote_resume(`why`) lets it on again. Returns whether it is off (true too when lp_remote_init failed); on false
 * the pause still holds. From any task but lp_remote and NimBLE's own. */
bool lp_remote_pause(lp_remote_pause_t why);
void lp_remote_resume(lp_remote_pause_t why);

/* The platform hooks (lifepad/ui.h). The requests post to the task and return at once, after setting the state they
 * lead to, so the screen follows the tap; the latest request wins. lp_remote_read copies the last status. Safe from
 * any task. */
bool lp_remote_read(lp_remote_status_t *status);
void lp_remote_search(void);
void lp_remote_search_stop(void);
void lp_remote_pair(uint8_t index);
void lp_remote_forget(void);

#endif
