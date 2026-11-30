/* The board's own Wi-Fi network for the companion page: its status as the UI reads it, and the pure helpers that
 * name it, draw its password and build the join QR code (see knowledge/architecture/companion.md). No network code;
 * the host runs the access point. */
#ifndef LIFEPAD_WIFI_H
#define LIFEPAD_WIFI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lifepad/update.h"

#define LP_WIFI_PASSWORD_LEN 10
#define LP_WIFI_PASSWORD_SIZE (LP_WIFI_PASSWORD_LEN + 1)
/* An SSID is at most 32 bytes. */
#define LP_WIFI_NAME_SIZE 33
#define LP_WIFI_URL_SIZE 32
/* Wi-Fi turns off after this long without a request from a phone. */
#define LP_WIFI_IDLE_OFF_S 600u

typedef enum {
    LP_WIFI_OFF,
    LP_WIFI_STARTING,
    LP_WIFI_ON,
    LP_WIFI_FAILED, /* the last start did not work; off */
} lp_wifi_state_t;

typedef struct {
    lp_wifi_state_t state;
    char name[LP_WIFI_NAME_SIZE];         /* the network, while on */
    char password[LP_WIFI_PASSWORD_SIZE]; /* while on */
    char url[LP_WIFI_URL_SIZE];           /* the page, while on */
    uint8_t phones;                       /* connected now */
    bool same;                            /* Same password every time, in any state */
    uint32_t idle_s;                      /* seconds since the last request, or since it came on */
    lp_update_status_t update;            /* a firmware update from the page, while on */
} lp_wifi_status_t;

/* Writes a password of LP_WIFI_PASSWORD_LEN characters, NUL-terminated, from as many random bytes: each byte picks
 * a character of "abcdefghjkmnpqrstuvwxyz23456789" (modulo its 31 characters), which leaves out 0, O, 1, l and i.
 * Does nothing when an argument is NULL. */
void lp_wifi_make_password(const uint8_t random[LP_WIFI_PASSWORD_LEN], char out[LP_WIFI_PASSWORD_SIZE]);

/* Writes the network's name, "Lifepad-" and the last two bytes of `mac` in upper-case hex. Does nothing when an
 * argument is NULL. */
void lp_wifi_network_name(const uint8_t mac[6], char out[LP_WIFI_NAME_SIZE]);

/* Writes the text of the QR code that joins a WPA network ("WIFI:T:WPA;S:<name>;P:<password>;;", with \ ; , : and "
 * escaped by a backslash), NUL-terminated, and returns its length without the NUL. Returns 0 (`out` untouched) for
 * NULL arguments or a text that does not fit in `size`. */
size_t lp_wifi_join_qr(const char *name, const char *password, char *out, size_t size);

#endif
