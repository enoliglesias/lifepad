#include "web.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "lifepad/backup.h"
#include "lifepad/clock.h"
#include "lifepad/export.h"
#include "lifepad/shots.h"
#include "lifepad/ui.h"
#include "logring.h"
#include "rtc.h"
#include "sdcard.h"
#include "status.h"
#include "update.h"
#include "wifi.h"

static const char *TAG = "web";

/* The handlers run one at a time on the server's task, so they share one buffer, as big as the largest answer. */
#define WEB_BUF_SIZE (LP_EXPORT_RECORDS_MAX > LP_LOGRING_SIZE + 1 ? LP_EXPORT_RECORDS_MAX : LP_LOGRING_SIZE + 1)
#define WEB_CHUNK 4096
#define WEB_LOCK_MS 1000
#define WEB_STACK 6144
/* A body that stops arriving gets this many receive timeouts (5 s each) before the request is dropped: a phone that
 * locks or walks away mid-upload must not hold the server, or the stop that waits for it. */
#define WEB_RECV_TIMEOUTS 2
#define WEB_SOCKETS 4
#define WEB_URI_HANDLERS 14
#define WEB_SHOT_PREFIX "/files/shots/"
_Static_assert(WEB_BUF_SIZE >= LP_STATUS_JSON_MAX && WEB_BUF_SIZE >= LP_BACKUP_TEXT_MAX, "the buffer holds any answer");
_Static_assert(WEB_BUF_SIZE >= WEB_CHUNK && WEB_CHUNK >= LP_UPDATE_HEADER_SIZE, "an upload's first piece holds the header");

extern const uint8_t k_page_start[] asm("_binary_index_html_gz_start");
extern const uint8_t k_page_end[] asm("_binary_index_html_gz_end");

static httpd_handle_t s_server;
static EXT_RAM_BSS_ATTR char s_buf[WEB_BUF_SIZE];

static esp_err_t begin(httpd_req_t *req, const char *type)
{
    lp_wifi_note_request();
    httpd_resp_set_type(req, type);
    return httpd_resp_set_hdr(req, "Cache-Control", "no-store");
}

static esp_err_t send_text(httpd_req_t *req, const char *type, const char *text, size_t len)
{
    begin(req, type);
    return httpd_resp_send(req, text, (ssize_t)len);
}

static esp_err_t send_error(httpd_req_t *req, const char *status)
{
    begin(req, "text/plain");
    httpd_resp_set_status(req, status);
    return httpd_resp_sendstr(req, status);
}

/* The UI's state is touched only under the LVGL lock; a busy UI answers 503 rather than stalling the server. */
static bool lock_ui(httpd_req_t *req)
{
    if (lvgl_port_lock(WEB_LOCK_MS)) {
        return true;
    }
    send_error(req, "503 Service Unavailable");
    return false;
}

static esp_err_t on_page(httpd_req_t *req)
{
    begin(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    return httpd_resp_send(req, (const char *)k_page_start, k_page_end - k_page_start);
}

static esp_err_t on_info(httpd_req_t *req)
{
    if (!lock_ui(req)) {
        return ESP_OK;
    }
    const lp_language_t language = lp_ui_language();
    lvgl_port_unlock();
    lp_wifi_status_t wifi = {0};
    lp_wifi_read(&wifi);
    char clock[LP_CLOCK_TEXT_SIZE + 2] = "null";
    char text[LP_CLOCK_TEXT_SIZE];
    if (lp_rtc_text(text)) {
        snprintf(clock, sizeof clock, "\"%s\"", text);
    }
    /* The version (UI_VERSION) and the network name hold no quotes or backslashes. */
    const int len = snprintf(s_buf, WEB_BUF_SIZE,
                             "{\"version\":\"%s\",\"lang\":\"%s\",\"network\":\"%s\",\"card\":%s,\"clock\":%s}",
                             esp_app_get_description()->version, language == LP_LANGUAGE_SPANISH ? "es" : "en",
                             wifi.name, lp_sdcard_path(LP_SDCARD_GAMES) != NULL ? "true" : "false", clock);
    if (len <= 0 || len >= WEB_BUF_SIZE) {
        return send_error(req, "500 Internal Server Error");
    }
    return send_text(req, "application/json", s_buf, (size_t)len);
}

static esp_err_t on_get_settings(httpd_req_t *req)
{
    if (!lock_ui(req)) {
        return ESP_OK;
    }
    const size_t len = lp_ui_settings_text(s_buf, WEB_BUF_SIZE);
    lvgl_port_unlock();
    return len > 0 ? send_text(req, "text/plain; charset=utf-8", s_buf, len) : send_error(req, "500 Internal Server Error");
}

/* Receives up to `want` bytes of the body into `buf`; returns how many, or -1 when the body stopped arriving. */
static int recv_some(httpd_req_t *req, char *buf, size_t want)
{
    int timeouts = 0;
    for (;;) {
        const int n = httpd_req_recv(req, buf, want);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < WEB_RECV_TIMEOUTS) {
            continue;
        }
        return n > 0 ? n : -1;
    }
}

static esp_err_t send_update_error(httpd_req_t *req, lp_update_error_t error)
{
    begin(req, "text/plain");
    httpd_resp_set_status(req, error == LP_UPDATE_BUSY    ? "409 Conflict"
                               : error == LP_UPDATE_FLASH ? "500 Internal Server Error"
                                                          : "400 Bad Request");
    return httpd_resp_sendstr(req, lp_update_error_code(error));
}

/* The firmware update: the body goes to lp_update piece by piece, through the shared buffer. */
static esp_err_t on_update(httpd_req_t *req)
{
    /* lp_update_begin checks the size against the slot, so the pad shows that refusal too. */
    const size_t size = req->content_len;
    if (size == 0) {
        return send_update_error(req, LP_UPDATE_TOO_BIG);
    }
    /* The first piece holds at least the header, so it can be checked before anything is written. */
    size_t got = 0;
    const size_t first = size < WEB_CHUNK ? size : WEB_CHUNK;
    while (got < first) {
        const int n = recv_some(req, s_buf + got, first - got);
        if (n < 0) {
            return ESP_FAIL;
        }
        got += (size_t)n;
    }
    lp_wifi_note_request();
    lp_update_error_t err = lp_update_begin(size, (const uint8_t *)s_buf, got);
    if (err != LP_UPDATE_OK) {
        return send_update_error(req, err);
    }
    size_t done = 0;
    while (err == LP_UPDATE_OK) {
        err = lp_update_write(s_buf, got);
        done += got;
        if (err != LP_UPDATE_OK || done == size) {
            break;
        }
        const size_t want = size - done < WEB_CHUNK ? size - done : WEB_CHUNK;
        const int n = recv_some(req, s_buf, want);
        /* Turned off from the pad in the second before its screen showed the update: give up, or the board would
         * restart with Wi-Fi shown as off. */
        if (n < 0 || lp_wifi_stopping()) {
            lp_update_abort(LP_UPDATE_LOST);
            return ESP_FAIL;
        }
        got = (size_t)n;
        /* A long upload is activity: the idle timeout must not end it. */
        lp_wifi_note_request();
    }
    if (err == LP_UPDATE_OK) {
        err = lp_update_finish();
    }
    if (err != LP_UPDATE_OK) {
        return send_update_error(req, err);
    }
    lp_update_status_t status;
    lp_update_read(&status);
    /* The version passed lp_update_check: printable ASCII, and the page escapes it anyway. */
    const int len = snprintf(s_buf, WEB_BUF_SIZE, "{\"version\":\"%s\"}", status.version);
    send_text(req, "application/json", s_buf, len > 0 && len < WEB_BUF_SIZE ? (size_t)len : 0);
    lp_update_restart();
    return ESP_OK;
}

static esp_err_t on_put_settings(httpd_req_t *req)
{
    if (req->content_len == 0 || req->content_len >= LP_BACKUP_TEXT_MAX) {
        return send_error(req, "400 Bad Request");
    }
    size_t got = 0;
    int timeouts = 0;
    while (got < req->content_len) {
        const int n = httpd_req_recv(req, s_buf + got, req->content_len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < WEB_RECV_TIMEOUTS) {
            continue;
        }
        if (n <= 0) {
            return ESP_FAIL;
        }
        got += (size_t)n;
    }
    s_buf[got] = '\0';
    if (!lock_ui(req)) {
        return ESP_OK;
    }
    const bool applied = lp_ui_apply_settings_text(s_buf);
    lvgl_port_unlock();
    if (!applied) {
        ESP_LOGW(TAG, "Settings from the page refused");
        return send_error(req, "400 Bad Request");
    }
    ESP_LOGI(TAG, "Settings applied from the page");
    begin(req, "text/plain");
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, NULL, 0);
}

/* The body is the phone's local time; a little room past its 19 characters lets a stray line end be refused by the
 * parser rather than cut off. */
static esp_err_t on_put_time(httpd_req_t *req)
{
    char body[LP_CLOCK_TEXT_SIZE + 4];
    if (req->content_len == 0 || req->content_len >= sizeof body) {
        return send_error(req, "400 Bad Request");
    }
    size_t got = 0;
    while (got < req->content_len) {
        const int n = recv_some(req, body + got, req->content_len - got);
        if (n < 0) {
            return ESP_FAIL;
        }
        got += (size_t)n;
    }
    body[got] = '\0';
    lp_clock_t clock;
    if (!lp_clock_parse(body, &clock)) {
        return send_error(req, "400 Bad Request");
    }
    if (lp_rtc_set(&clock) != ESP_OK) {
        return send_error(req, "500 Internal Server Error");
    }
    begin(req, "text/plain");
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, NULL, 0);
}

static esp_err_t on_records(httpd_req_t *req)
{
    if (!lock_ui(req)) {
        return ESP_OK;
    }
    const size_t len = lp_ui_records_json(s_buf, WEB_BUF_SIZE);
    lvgl_port_unlock();
    return len > 0 ? send_text(req, "application/json", s_buf, len) : send_error(req, "500 Internal Server Error");
}

static esp_err_t on_status(httpd_req_t *req)
{
    const size_t len = lp_status_json(s_buf, WEB_BUF_SIZE);
    return len > 0 ? send_text(req, "application/json", s_buf, len) : send_error(req, "500 Internal Server Error");
}

static esp_err_t on_log(httpd_req_t *req)
{
    const size_t len = lp_logring_copy(s_buf, WEB_BUF_SIZE);
    return send_text(req, "text/plain; charset=utf-8", s_buf, len);
}

/* Read with the POSIX calls, which FatFs serializes with the card task's writes one operation at a time. A `name`
 * makes it a download; NULL lets the page show it. */
static esp_err_t send_path(httpd_req_t *req, const char *path, const char *type, const char *name)
{
    const int fd = path != NULL ? open(path, O_RDONLY) : -1;
    if (fd < 0) {
        return send_error(req, "404 Not Found");
    }
    begin(req, type);
    char disposition[64];
    if (name != NULL) {
        snprintf(disposition, sizeof disposition, "attachment; filename=\"%s\"", name);
        httpd_resp_set_hdr(req, "Content-Disposition", disposition);
    }
    esp_err_t err = ESP_OK;
    for (;;) {
        const ssize_t n = read(fd, s_buf, WEB_CHUNK);
        if (n < 0) {
            err = ESP_FAIL;
            break;
        }
        /* A 450 KB screenshot to a slow phone would otherwise hold up turning Wi-Fi off. */
        if (n == 0 || lp_wifi_stopping() || httpd_resp_send_chunk(req, s_buf, n) != ESP_OK) {
            err = n == 0 ? ESP_OK : ESP_FAIL;
            break;
        }
    }
    close(fd);
    if (err == ESP_OK) {
        httpd_resp_send_chunk(req, NULL, 0);
    }
    return err;
}

static esp_err_t on_games(httpd_req_t *req)
{
    return send_path(req, lp_sdcard_path(LP_SDCARD_GAMES), "text/csv; charset=utf-8", "GAMES.CSV");
}

static esp_err_t on_settings_file(httpd_req_t *req)
{
    return send_path(req, lp_sdcard_path(LP_SDCARD_SETTINGS), "text/plain; charset=utf-8", "SETTINGS.TXT");
}

/* Every screenshot has the same size: no stat, which on FAT searches the folder again for each one. */
static esp_err_t on_shots(httpd_req_t *req)
{
    static EXT_RAM_BSS_ATTR int numbers[LP_SHOTS_MAX];
    size_t count = 0;
    const char *dir_path = lp_sdcard_path(LP_SDCARD_SHOTS);
    DIR *dir = dir_path != NULL ? opendir(dir_path) : NULL;
    if (dir != NULL) {
        const struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            count = lp_shots_keep(numbers, count, LP_SHOTS_MAX, lp_shot_number(entry->d_name));
        }
        closedir(dir);
    }
    int len = snprintf(s_buf, WEB_BUF_SIZE, "{\"shots\":[");
    for (size_t i = 0; i < count && len > 0 && len < WEB_BUF_SIZE; i++) {
        len += snprintf(s_buf + len, WEB_BUF_SIZE - (size_t)len, "%s{\"name\":\"SHOT%04d.BMP\",\"size\":%lu}",
                        i > 0 ? "," : "", numbers[i], (unsigned long)LP_SDCARD_SHOT_BYTES);
    }
    if (len > 0 && len < WEB_BUF_SIZE) {
        len += snprintf(s_buf + len, WEB_BUF_SIZE - (size_t)len, "]}");
    }
    if (len <= 0 || len >= WEB_BUF_SIZE) {
        return send_error(req, "500 Internal Server Error");
    }
    return send_text(req, "application/json", s_buf, (size_t)len);
}

static esp_err_t on_shot_file(httpd_req_t *req)
{
    /* The URI keeps any query ("?t=1"), which is not part of the name. */
    const char *start = req->uri + (sizeof WEB_SHOT_PREFIX - 1);
    char name[16];
    const size_t len = strcspn(start, "?");
    const char *dir_path = lp_sdcard_path(LP_SDCARD_SHOTS);
    if (dir_path == NULL || len >= sizeof name) {
        return send_error(req, "404 Not Found");
    }
    memcpy(name, start, len);
    name[len] = '\0';
    if (lp_shot_number(name) < 0) {
        return send_error(req, "404 Not Found");
    }
    /* The folder's path is short ("/sdcard/lifepad/SHOTS"); a longer one would only give a 404. */
    char path[48];
    snprintf(path, sizeof path, "%s/%s", dir_path, name);
    return send_path(req, path, "image/bmp", NULL);
}

esp_err_t lp_web_start(void)
{
    if (s_server != NULL) {
        return ESP_OK;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.core_id = 0;
    config.stack_size = WEB_STACK;
    config.max_open_sockets = WEB_SOCKETS;
    config.lru_purge_enable = true;
    config.max_uri_handlers = WEB_URI_HANDLERS;
    /* For /files/shots/<name>; the other URIs have no wildcard, so they still match exactly. */
    config.uri_match_fn = httpd_uri_match_wildcard;
    /* Its stack in PSRAM, which saves 6 KB of internal RAM: the handlers never write flash (saves are queued for
     * lp_storage) and only read the card through FatFs, which copies through its own DMA buffer. */
    config.task_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    ESP_RETURN_ON_ERROR(httpd_start(&s_server, &config), TAG, "start");
    static const httpd_uri_t k_uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = on_page},
        {.uri = "/api/info", .method = HTTP_GET, .handler = on_info},
        {.uri = "/api/settings", .method = HTTP_GET, .handler = on_get_settings},
        {.uri = "/api/settings", .method = HTTP_PUT, .handler = on_put_settings},
        {.uri = "/api/time", .method = HTTP_PUT, .handler = on_put_time},
        {.uri = "/api/update", .method = HTTP_POST, .handler = on_update},
        {.uri = "/api/records", .method = HTTP_GET, .handler = on_records},
        {.uri = "/api/status", .method = HTTP_GET, .handler = on_status},
        {.uri = "/api/log", .method = HTTP_GET, .handler = on_log},
        {.uri = "/files/games.csv", .method = HTTP_GET, .handler = on_games},
        {.uri = "/files/settings.txt", .method = HTTP_GET, .handler = on_settings_file},
        {.uri = "/api/shots", .method = HTTP_GET, .handler = on_shots},
        {.uri = WEB_SHOT_PREFIX "*", .method = HTTP_GET, .handler = on_shot_file},
    };
    _Static_assert(sizeof k_uris / sizeof k_uris[0] <= WEB_URI_HANDLERS, "WEB_URI_HANDLERS holds every handler");
    for (size_t i = 0; i < sizeof k_uris / sizeof k_uris[0]; i++) {
        const esp_err_t err = httpd_register_uri_handler(s_server, &k_uris[i]);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Could not register %s (%s)", k_uris[i].uri, esp_err_to_name(err));
        }
    }
    return ESP_OK;
}

void lp_web_stop(void)
{
    if (s_server != NULL) {
        httpd_stop(s_server);
        s_server = NULL;
    }
}
