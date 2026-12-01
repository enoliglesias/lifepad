#include "usblink.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "lifepad/clock.h"
#include "lifepad/ui.h"
#include "logring.h"
#include "rtc.h"

static const char *TAG = "usb";

/* Core 0 with the other workers, at the lowest priority: nothing waits for it. Its stack is in PSRAM, which saves
 * internal RAM: it never writes flash. Logging takes the most of it. */
#define USB_TASK_STACK 3072
#define USB_TASK_PRIORITY 1
#define USB_TASK_CORE 0
#define USB_RX_BUFFER 256
#define USB_TX_BUFFER 1024
/* A computer that stops reading for this long ends the answer. */
#define USB_WRITE_WAIT_MS 1000
#define USB_LOCK_MS 2000
/* The longest command, "lifepad time YYYY-MM-DD HH:MM:SS", is 32 characters. */
#define USB_LINE_MAX 48
#define SHOT_BYTES (LP_SCREEN_W * LP_SCREEN_H * 2)

static const char k_shot_command[] = "lifepad shot";
static const char k_time_command[] = "lifepad time ";

static bool s_started;
static esp_lcd_panel_handle_t s_panel;
/* The copy of the frame being sent, allocated at init. */
static uint8_t *s_pixels;

static bool send(const void *data, size_t len)
{
    const uint8_t *p = data;
    while (len > 0) {
        /* Half the buffer, so the driver sends one half while the next is copied in. */
        const size_t n = len < USB_TX_BUFFER / 2 ? len : USB_TX_BUFFER / 2;
        const int sent = usb_serial_jtag_write_bytes(p, n, pdMS_TO_TICKS(USB_WRITE_WAIT_MS));
        if (sent <= 0) {
            return false;
        }
        p += sent;
        len -= (size_t)sent;
    }
    return true;
}

static void send_text(const char *text)
{
    send(text, strlen(text));
}

static void send_shot(void)
{
    void *frame = NULL;
    if (esp_lcd_rgb_panel_get_frame_buffer(s_panel, 1, &frame) != ESP_OK || frame == NULL) {
        send_text("\nLPSHOT FAILED\n");
        return;
    }
    /* Under the lock, so the copy is one whole frame. */
    if (!lvgl_port_lock(USB_LOCK_MS)) {
        send_text("\nLPSHOT BUSY\n");
        return;
    }
    memcpy(s_pixels, frame, SHOT_BYTES);
    lvgl_port_unlock();
    const uint32_t crc = esp_rom_crc32_le(0, s_pixels, SHOT_BYTES);

    /* No log line may land inside the pixels: they stay in the ring meanwhile. */
    if (!lp_logring_hold_serial(true)) {
        send_text("\nLPSHOT BUSY\n");
        return;
    }
    usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(USB_WRITE_WAIT_MS));
    char line[64];
    snprintf(line, sizeof line, "\nLPSHOT %d %d RGB565 %d\n", LP_SCREEN_W, LP_SCREEN_H, SHOT_BYTES);
    bool sent = send(line, strlen(line)) && send(s_pixels, SHOT_BYTES);
    snprintf(line, sizeof line, "\nLPSHOT END %08lx\n", (unsigned long)crc);
    sent = sent && send(line, strlen(line));
    usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(USB_WRITE_WAIT_MS));
    lp_logring_hold_serial(false);
    if (sent) {
        ESP_LOGI(TAG, "Screen sent over USB; %u bytes of stack never used", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    } else {
        ESP_LOGW(TAG, "Screen not sent: the computer stopped reading");
    }
}

/* `text` is what follows the command: a local time as lp_clock_parse reads it. */
static void set_time(const char *text)
{
    lp_clock_t clock;
    const bool set = lp_clock_parse(text, &clock) && lp_rtc_set(&clock) == ESP_OK;
    send_text(set ? "\nLPTIME OK\n" : "\nLPTIME FAILED\n");
}

static void usb_task(void *arg)
{
    (void)arg;
    char line[USB_LINE_MAX];
    size_t len = 0;
    bool too_long = false;
    for (;;) {
        uint8_t c;
        if (usb_serial_jtag_read_bytes(&c, 1, portMAX_DELAY) != 1) {
            continue;
        }
        if (c != '\n' && c != '\r') {
            /* A line too long for any command is read to its end and ignored. */
            if (len + 1 < sizeof line) {
                line[len++] = (char)c;
            } else {
                too_long = true;
            }
            continue;
        }
        line[len] = '\0';
        if (!too_long && strcmp(line, k_shot_command) == 0) {
            send_shot();
        } else if (!too_long && strncmp(line, k_time_command, sizeof k_time_command - 1) == 0) {
            set_time(line + sizeof k_time_command - 1);
        }
        len = 0;
        too_long = false;
    }
}

esp_err_t lp_usblink_init(esp_lcd_panel_handle_t panel)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "already called");
    ESP_RETURN_ON_FALSE(panel != NULL, ESP_ERR_INVALID_ARG, TAG, "no panel");
    s_pixels = heap_caps_malloc(SHOT_BYTES, MALLOC_CAP_SPIRAM);
    ESP_RETURN_ON_FALSE(s_pixels != NULL, ESP_ERR_NO_MEM, TAG, "screen copy");
    s_started = true;
    s_panel = panel;
    usb_serial_jtag_driver_config_t config = {
        .rx_buffer_size = USB_RX_BUFFER,
        .tx_buffer_size = USB_TX_BUFFER,
    };
    ESP_RETURN_ON_ERROR(usb_serial_jtag_driver_install(&config), TAG, "driver");
    /* The console's USB output goes through the driver too, so a log line and an answer never write at once. */
    usb_serial_jtag_vfs_use_driver();
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCoreWithCaps(usb_task, "lp_usb", USB_TASK_STACK, NULL, USB_TASK_PRIORITY,
                                                        NULL, USB_TASK_CORE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");
    return ESP_OK;
}
