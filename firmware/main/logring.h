/* The board's log kept in RAM as well as on the serial port, for the companion page's status. */
#ifndef LP_LOGRING_H
#define LP_LOGRING_H

#include <stddef.h>

#include "esp_err.h"

/* Bytes of log kept; the oldest lines drop first. */
#define LP_LOGRING_SIZE 16384

/* Allocates the ring in PSRAM and routes the log through it (esp_log_set_vprintf), still printing every line on the
 * serial port. Call it first thing in app_main, once. Returns ESP_ERR_NO_MEM (the log then goes only to the serial
 * port) or ESP_ERR_INVALID_STATE on a second call. */
esp_err_t lp_logring_init(void);

/* Copies the log kept so far, oldest first, NUL-terminated, into `out` (at most `size` - 1 bytes: the newest ones),
 * and returns its length. 0 before lp_logring_init or when `out` is NULL. May block for a few ms while a line is
 * being logged; not for ISRs. */
size_t lp_logring_copy(char *out, size_t size);

#endif
