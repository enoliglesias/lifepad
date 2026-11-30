/* The board's own Wi-Fi network for the companion page (knowledge/architecture/companion.md): the lp_wifi task
 * starts and stops the access point and the web server on request, so the UI's hooks never wait for them. */
#ifndef LP_WIFI_H
#define LP_WIFI_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "lifepad/wifi.h"

/* Starts the lp_wifi task. Wi-Fi itself stays off until lp_wifi_start. Returns ESP_OK, ESP_ERR_INVALID_STATE on a
 * second call, or why the task could not start (the hooks then return false). */
esp_err_t lp_wifi_init(void);

/* The platform hooks (lifepad/ui.h). lp_wifi_start and lp_wifi_stop post a request to the task and return at once;
 * the latest request wins. lp_wifi_read copies the last status. Safe from any task. */
bool lp_wifi_start(void);
void lp_wifi_stop(void);
bool lp_wifi_read(lp_wifi_status_t *status);

/* True once Wi-Fi was asked to turn off (or the idle timeout did): a long request should give up, since the stop
 * waits for it. */
bool lp_wifi_stopping(void);

/* Called by the web server for every request: restarts the idle timeout and counts it. */
void lp_wifi_note_request(void);

/* For the status page: the requests served and the channel, while on. */
uint32_t lp_wifi_requests(void);
uint8_t lp_wifi_channel(void);

#endif
