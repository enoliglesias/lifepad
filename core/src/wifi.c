#include "lifepad/wifi.h"

#include <stdbool.h>
#include <string.h>

static const char k_alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
_Static_assert(sizeof k_alphabet - 1 == 31, "the password alphabet has 31 characters");

void lp_wifi_make_password(const uint8_t random[LP_WIFI_PASSWORD_LEN], char out[LP_WIFI_PASSWORD_SIZE])
{
    if (random == NULL || out == NULL) {
        return;
    }
    for (int i = 0; i < LP_WIFI_PASSWORD_LEN; i++) {
        out[i] = k_alphabet[random[i] % (sizeof k_alphabet - 1)];
    }
    out[LP_WIFI_PASSWORD_LEN] = '\0';
}

void lp_wifi_network_name(const uint8_t mac[6], char out[LP_WIFI_NAME_SIZE])
{
    static const char hex[] = "0123456789ABCDEF";
    if (mac == NULL || out == NULL) {
        return;
    }
    static const char prefix[] = "Lifepad-";
    memcpy(out, prefix, sizeof prefix - 1);
    char *p = out + sizeof prefix - 1;
    for (int i = 4; i < 6; i++) {
        *p++ = hex[mac[i] >> 4];
        *p++ = hex[mac[i] & 0x0f];
    }
    *p = '\0';
}

typedef struct {
    char *out;
    size_t size;
    size_t len;
    bool full;
} text_t;

static void put(text_t *t, char c)
{
    if (t->len + 1 >= t->size) {
        t->full = true;
        return;
    }
    t->out[t->len++] = c;
}

static void put_text(text_t *t, const char *s, bool escape)
{
    for (; *s != '\0'; s++) {
        if (escape && strchr("\\;,:\"", *s) != NULL) {
            put(t, '\\');
        }
        put(t, *s);
    }
}

size_t lp_wifi_join_qr(const char *name, const char *password, char *out, size_t size)
{
    char buf[160];
    if (name == NULL || password == NULL || out == NULL || size == 0) {
        return 0;
    }
    /* Built apart, so `out` stays untouched when the text does not fit. */
    text_t t = {buf, sizeof buf, 0, false};
    put_text(&t, "WIFI:T:WPA;S:", false);
    put_text(&t, name, true);
    put_text(&t, ";P:", false);
    put_text(&t, password, true);
    put_text(&t, ";;", false);
    if (t.full || t.len + 1 > size) {
        return 0;
    }
    memcpy(out, buf, t.len);
    out[t.len] = '\0';
    return t.len;
}
