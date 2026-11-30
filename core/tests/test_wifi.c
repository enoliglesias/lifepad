#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/wifi.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void password_maps_bytes_to_the_alphabet(void)
{
    const uint8_t zeros[LP_WIFI_PASSWORD_LEN] = {0};
    char out[LP_WIFI_PASSWORD_SIZE];
    lp_wifi_make_password(zeros, out);
    CHECK(strcmp(out, "aaaaaaaaaa") == 0);

    const uint8_t mixed[LP_WIFI_PASSWORD_LEN] = {0, 1, 7, 8, 22, 23, 30, 31, 255, 62};
    lp_wifi_make_password(mixed, out);
    /* 31 and 62 wrap to the start; 255 is 7 after the wrap. */
    CHECK(strcmp(out, "abhjz29aha") == 0);
}

static void password_avoids_lookalikes(void)
{
    char out[LP_WIFI_PASSWORD_SIZE];
    uint8_t bytes[LP_WIFI_PASSWORD_LEN];
    for (int start = 0; start < 256; start += LP_WIFI_PASSWORD_LEN) {
        for (int i = 0; i < LP_WIFI_PASSWORD_LEN; i++) {
            bytes[i] = (uint8_t)(start + i);
        }
        lp_wifi_make_password(bytes, out);
        CHECK(strlen(out) == LP_WIFI_PASSWORD_LEN);
        CHECK(strpbrk(out, "0O1lIio") == NULL);
    }
}

static void password_ignores_null(void)
{
    char out[LP_WIFI_PASSWORD_SIZE] = "unchanged";
    lp_wifi_make_password(NULL, out);
    CHECK(strcmp(out, "unchanged") == 0);
    const uint8_t zeros[LP_WIFI_PASSWORD_LEN] = {0};
    lp_wifi_make_password(zeros, NULL);
}

static void network_name_ends_with_the_mac(void)
{
    const uint8_t mac[6] = {0x44, 0xbd, 0x8d, 0xf8, 0x15, 0x7a};
    char out[LP_WIFI_NAME_SIZE];
    lp_wifi_network_name(mac, out);
    CHECK(strcmp(out, "Lifepad-157A") == 0);

    char kept[LP_WIFI_NAME_SIZE] = "kept";
    lp_wifi_network_name(NULL, kept);
    CHECK(strcmp(kept, "kept") == 0);
}

static void join_qr_has_the_network_and_password(void)
{
    char out[96];
    CHECK(lp_wifi_join_qr("Lifepad-157A", "k7m2p9qa3x", out, sizeof out) == strlen(out));
    CHECK(strcmp(out, "WIFI:T:WPA;S:Lifepad-157A;P:k7m2p9qa3x;;") == 0);
}

static void join_qr_escapes_special_characters(void)
{
    char out[96];
    CHECK(lp_wifi_join_qr("a;b,c", "x:y\"z\\", out, sizeof out) > 0);
    CHECK(strcmp(out, "WIFI:T:WPA;S:a\\;b\\,c;P:x\\:y\\\"z\\\\;;") == 0);
}

static void join_qr_refuses_what_does_not_fit(void)
{
    const char *expected = "WIFI:T:WPA;S:Lifepad-157A;P:k7m2p9qa3x;;";
    char out[64];
    memset(out, 'Q', sizeof out);
    CHECK(lp_wifi_join_qr("Lifepad-157A", "k7m2p9qa3x", out, strlen(expected)) == 0);
    CHECK(out[0] == 'Q');
    CHECK(lp_wifi_join_qr("Lifepad-157A", "k7m2p9qa3x", out, strlen(expected) + 1) == strlen(expected));
    CHECK(lp_wifi_join_qr(NULL, "x", out, sizeof out) == 0);
    CHECK(lp_wifi_join_qr("x", NULL, out, sizeof out) == 0);
    CHECK(lp_wifi_join_qr("x", "y", NULL, 10) == 0);
    CHECK(lp_wifi_join_qr("x", "y", out, 0) == 0);
}

static void join_qr_refuses_a_name_too_long(void)
{
    /* Escaped, these 33 semicolons and 63 colons take 192 bytes: more than any SSID and password, and than the text
     * is built in. */
    char name[34];
    char password[64];
    memset(name, ';', sizeof name - 1);
    name[sizeof name - 1] = '\0';
    memset(password, ':', sizeof password - 1);
    password[sizeof password - 1] = '\0';
    char out[512];
    memset(out, 'Q', sizeof out);
    CHECK(lp_wifi_join_qr(name, password, out, sizeof out) == 0);
    CHECK(out[0] == 'Q');
}

int main(void)
{
    password_maps_bytes_to_the_alphabet();
    password_avoids_lookalikes();
    password_ignores_null();
    network_name_ends_with_the_mac();
    join_qr_has_the_network_and_password();
    join_qr_escapes_special_characters();
    join_qr_refuses_what_does_not_fit();
    join_qr_refuses_a_name_too_long();
    puts("wifi: all tests passed");
    return 0;
}
