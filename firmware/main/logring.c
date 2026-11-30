#include "logring.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/* A longer line is cut in the ring (not on the serial port). */
#define LOG_LINE_MAX 256
/* A task that logs while another holds the ring waits this long, then leaves its line out of the ring. */
#define LOCK_WAIT_MS 20

static char *s_ring;
static size_t s_head; /* where the next byte goes */
static bool s_wrapped;
static char s_line[LOG_LINE_MAX];
static SemaphoreHandle_t s_lock;
static StaticSemaphore_t s_lock_buf;
static vprintf_like_t s_serial;

static void put(const char *text, size_t len)
{
    while (len > 0) {
        size_t n = LP_LOGRING_SIZE - s_head;
        if (n > len) {
            n = len;
        }
        memcpy(s_ring + s_head, text, n);
        s_head += n;
        text += n;
        len -= n;
        if (s_head == LP_LOGRING_SIZE) {
            s_head = 0;
            s_wrapped = true;
        }
    }
}

/* esp_log does not serialize its output, so the shared line buffer and the ring are guarded by a mutex. */
static int log_vprintf(const char *format, va_list args)
{
    va_list copy;
    va_copy(copy, args);
    const int printed = s_serial(format, args);
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(LOCK_WAIT_MS)) == pdTRUE) {
        const int n = vsnprintf(s_line, sizeof s_line, format, copy);
        if (n > 0 && (size_t)n < sizeof s_line) {
            put(s_line, (size_t)n);
        } else if (n > 0) {
            /* Cut short: it keeps its line end, so it does not run into the next line. */
            s_line[sizeof s_line - 2] = '\n';
            put(s_line, sizeof s_line - 1);
        }
        xSemaphoreGive(s_lock);
    }
    va_end(copy);
    return printed;
}

esp_err_t lp_logring_init(void)
{
    if (s_ring != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    s_lock = xSemaphoreCreateMutexStatic(&s_lock_buf);
    s_ring = heap_caps_malloc(LP_LOGRING_SIZE, MALLOC_CAP_SPIRAM);
    if (s_ring == NULL) {
        return ESP_ERR_NO_MEM;
    }
    s_serial = esp_log_set_vprintf(log_vprintf);
    return ESP_OK;
}

size_t lp_logring_copy(char *out, size_t size)
{
    if (out == NULL || size == 0 || s_ring == NULL) {
        return 0;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const size_t kept = s_wrapped ? LP_LOGRING_SIZE : s_head;
    const size_t len = kept < size - 1 ? kept : size - 1;
    /* The newest `len` bytes end at the head. */
    const size_t start = (s_head + LP_LOGRING_SIZE - len) % LP_LOGRING_SIZE;
    const size_t first = len < LP_LOGRING_SIZE - start ? len : LP_LOGRING_SIZE - start;
    memcpy(out, s_ring + start, first);
    memcpy(out + first, s_ring, len - first);
    xSemaphoreGive(s_lock);
    out[len] = '\0';
    return len;
}
