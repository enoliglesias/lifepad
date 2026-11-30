/* The companion page's HTTP server (knowledge/architecture/companion.md), run by lp_wifi while Wi-Fi is on. */
#ifndef LP_WEB_H
#define LP_WEB_H

#include "esp_err.h"

/* Starts the server on port 80 with the page and its API. The response buffers are allocated in PSRAM at the first
 * start and kept. Returns ESP_OK or the server's error. */
esp_err_t lp_web_start(void);

/* Stops the server; harmless when it is not running. */
void lp_web_stop(void);

#endif
