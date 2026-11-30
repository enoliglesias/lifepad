#include "sdcard.h"

#include <errno.h>
#include <stdatomic.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lifepad/archive.h"
#include "lifepad/backup.h"
#include "lifepad/ui.h"
#include "sdmmc_cmd.h"

static const char *TAG = "sdcard";

/* 1-bit SDMMC (Rev 4.0 schematic). CLK and CMD are also the panel's 3-wire SPI SCL and SDA (board.c), free once the
 * panel is initialized; its chip select stays high, so it ignores the card's traffic. */
#define SD_CLK GPIO_NUM_2
#define SD_CMD GPIO_NUM_1
#define SD_D0 GPIO_NUM_4
/* The board's BOOT key: pulled up, low while pressed. After boot it takes screenshots. */
#define BOOT_KEY GPIO_NUM_0
/* Each open file costs FatFs a 4 KB buffer: the board writes one file at a time, and two leave room to copy one. */
#define SD_MAX_FILES 2
/* FatFs keeps its buffers in PSRAM, which the SDMMC DMA cannot reach, so every transfer goes through a DMA-capable
 * buffer. Without one of its own the driver allocates and frees it on each transfer; this one, 8 sectors, is
 * allocated once. One is enough: FatFs locks the volume around each operation. */
#define SD_DMA_BUF_SIZE (8 * 512)
#define SD_DIR LP_SDCARD_MOUNT "/lifepad"
#define SD_PROBE SD_DIR "/probe.txt"
#define SD_ARCHIVE SD_DIR "/GAMES.CSV"
#define SD_BACKUP SD_DIR "/SETTINGS.TXT"
#define SD_BACKUP_NEW SD_DIR "/SETTINGS.NEW"
/* 8.3 names: FatFs is built without long file names. */
#define SD_SHOT_DIR SD_DIR "/SHOTS"
#define SD_SHOT_FORMAT SD_SHOT_DIR "/SHOT%04u.BMP"
#define SD_SHOT_MAX 9999u

/* Core 0 with lp_storage, below lp_board: card writes can take hundreds of ms, and nothing waits for them. The stack
 * is not measured yet (the log shows it after each screenshot): logging and FatFs take a few KB. */
#define SD_TASK_STACK 6144
#define SD_TASK_PRIORITY 1
#define SD_TASK_CORE 0
#define SD_ARCHIVE_QUEUE 4
/* A failed backup write is tried again after 1 s, then 2, 4... up to 60 s, until it works or a newer copy comes. */
#define SD_RETRY_MIN_MS 1000
#define SD_RETRY_MAX_MS 60000
/* Presses closer than this to the last screenshot are ignored: the key bounces, and a shot takes about a second. */
#define SD_SHOT_GAP_MS 1000
/* A press counts only if the key still reads low this long after its edge, so the bounces of a release do not. */
#define SD_SHOT_SETTLE_MS 20
/* How long a screenshot waits for the LVGL lock before giving up. */
#define SD_SHOT_LOCK_MS 2000

#define NOTIFY_WORK (1u << 0) /* a line or a backup was queued */
#define NOTIFY_SHOT (1u << 1) /* the BOOT key was pressed */

/* A 480x480 16-bit BMP: the file header (14 bytes), BITMAPINFOHEADER (40) and three bit masks (12). */
#define BMP_HEADER_SIZE 66u
#define BMP_PIXELS_SIZE ((uint32_t)LP_SCREEN_W * LP_SCREEN_H * 2u)
_Static_assert(LP_SDCARD_SHOT_BYTES == BMP_HEADER_SIZE + BMP_PIXELS_SIZE, "a screenshot's size");

/* Queue storage and the copies the task writes from. The callers' texts are shorter than a queue item, so they go
 * through a full-size scratch copy first: the queue copies whole items. */
static uint8_t s_archive_slots[SD_ARCHIVE_QUEUE * LP_ARCHIVE_LINE_MAX];
static char s_archive_scratch[LP_ARCHIVE_LINE_MAX];
static char s_archive_line[LP_ARCHIVE_LINE_MAX];
static uint8_t s_backup_slot[LP_BACKUP_TEXT_MAX];
static char s_backup_scratch[LP_BACKUP_TEXT_MAX];
static char s_backup_copy[LP_BACKUP_TEXT_MAX];
static StaticQueue_t s_archive_queue_buf;
static StaticQueue_t s_backup_queue_buf;
static QueueHandle_t s_archive_queue;
static QueueHandle_t s_backup_queue;

static bool s_started;
static bool s_ready; /* mounted, checked and its task running */
static TaskHandle_t s_task;
static esp_lcd_panel_handle_t s_panel;
static sdmmc_card_t *s_card;
/* The card task's last archive or backup write: 1 worked, 0 failed, -1 none yet. */
static atomic_int s_last_write = -1;
/* The task is writing, or holds a backup it has not written yet. */
static atomic_bool s_working;
/* A copy of the frame, in PSRAM, allocated at mount: the frame is copied under the LVGL lock, then written without
 * it, so a slow card never freezes the UI. NULL when it could not be allocated (no screenshots then). */
static uint8_t *s_shot;

/* ---------- Mounting ---------- */

/* Writes a short file, reads it back and compares: a mount alone does not prove the card takes writes. */
static esp_err_t probe(void)
{
    static const char k_text[] = "Lifepad probe\n";
    const int64_t start = esp_timer_get_time();
    if (mkdir(SD_DIR, 0775) != 0 && errno != EEXIST) {
        ESP_LOGW(TAG, "Could not create %s (errno %d)", SD_DIR, errno);
        return ESP_FAIL;
    }
    FILE *file = fopen(SD_PROBE, "w");
    if (file == NULL) {
        ESP_LOGW(TAG, "Could not create %s (errno %d)", SD_PROBE, errno);
        return ESP_FAIL;
    }
    bool ok = fputs(k_text, file) >= 0;
    ok = fclose(file) == 0 && ok;
    char back[sizeof k_text] = {0};
    file = ok ? fopen(SD_PROBE, "r") : NULL;
    if (file != NULL) {
        ok = fgets(back, sizeof back, file) != NULL && strcmp(back, k_text) == 0;
        fclose(file);
    } else {
        ok = false;
    }
    const unsigned ms = (unsigned)((esp_timer_get_time() - start) / 1000);
    if (!ok) {
        ESP_LOGW(TAG, "Probe file not written and read back (%u ms); running without the card", ms);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Probe file written and read back in %u ms", ms);
    return ESP_OK;
}

/* ---------- Writing ---------- */

/* Files go through the POSIX calls, whose file objects vfs_fat allocated at mount: stdio would allocate a lock and
 * a buffer at every fopen. */

static bool write_all(int fd, const void *data, size_t size)
{
    const uint8_t *at = data;
    while (size > 0) {
        const ssize_t n = write(fd, at, size);
        if (n <= 0) {
            return false;
        }
        at += n;
        size -= (size_t)n;
    }
    return true;
}

static void append_line(const char *line)
{
    const int fd = open(SD_ARCHIVE, O_WRONLY | O_CREAT | O_APPEND, 0664);
    if (fd < 0) {
        ESP_LOGW(TAG, "Could not open %s (errno %d); game not archived", SD_ARCHIVE, errno);
        atomic_store(&s_last_write, 0);
        return;
    }
    const off_t size = lseek(fd, 0, SEEK_END);
    bool ok = size >= 0;
    if (ok && size == 0) {
        const char *header = lp_archive_header();
        ok = write_all(fd, header, strlen(header));
    }
    ok = ok && write_all(fd, line, strlen(line)) && fsync(fd) == 0;
    const int err = errno;
    if (!ok && size >= 0) {
        /* A line cut short (a full card) would join the next one: drop what was written of it. */
        ftruncate(fd, size);
    }
    ok = close(fd) == 0 && ok;
    atomic_store(&s_last_write, ok ? 1 : 0);
    if (!ok) {
        ESP_LOGW(TAG, "Could not write %s (errno %d); game not archived", SD_ARCHIVE, err);
    }
}

/* Returns the step that failed, or NULL. Written beside the old copy, which is replaced only once the new one is on
 * the card: FAT cannot rename over a file. A power loss between the two steps leaves only SETTINGS.NEW, which is
 * moved into place before the next write (writing would truncate the only copy) and which lp_sdcard_load_backup
 * also reads; a copy cut short lacks its end line, and lp_backup_read refuses it. */
static const char *write_backup(const char *text)
{
    struct stat st;
    if (stat(SD_BACKUP, &st) != 0 && stat(SD_BACKUP_NEW, &st) == 0 && rename(SD_BACKUP_NEW, SD_BACKUP) != 0) {
        return "recover " SD_BACKUP_NEW;
    }
    const int fd = open(SD_BACKUP_NEW, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (fd < 0) {
        return "open";
    }
    const bool written = write_all(fd, text, strlen(text)) && fsync(fd) == 0;
    const int err = errno;
    if (close(fd) != 0 || !written) {
        errno = written ? errno : err;
        return "write";
    }
    if (remove(SD_BACKUP) != 0 && errno != ENOENT) {
        return "remove the old copy";
    }
    return rename(SD_BACKUP_NEW, SD_BACKUP) == 0 ? NULL : "rename";
}

static void put_u16(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *at, uint32_t value)
{
    put_u16(at, (uint16_t)value);
    put_u16(at + 2, (uint16_t)(value >> 16));
}

/* RGB565 as the frame buffer holds it, rows top-down (a negative height). */
static void bmp_header(uint8_t header[BMP_HEADER_SIZE])
{
    memset(header, 0, BMP_HEADER_SIZE);
    header[0] = 'B';
    header[1] = 'M';
    put_u32(header + 2, BMP_HEADER_SIZE + BMP_PIXELS_SIZE);
    put_u32(header + 10, BMP_HEADER_SIZE);
    put_u32(header + 14, 40);
    put_u32(header + 18, LP_SCREEN_W);
    put_u32(header + 22, (uint32_t)-(int32_t)LP_SCREEN_H);
    put_u16(header + 26, 1);
    put_u16(header + 28, 16);
    put_u32(header + 30, 3); /* BI_BITFIELDS */
    put_u32(header + 34, BMP_PIXELS_SIZE);
    put_u32(header + 54, 0xF800);
    put_u32(header + 58, 0x07E0);
    put_u32(header + 62, 0x001F);
}

/* Copies the frame under the LVGL lock, so the file holds one whole frame (tens of ms), then writes it. */
static void screenshot(void)
{
    static unsigned s_next = 1;
    void *frame = NULL;
    if (esp_lcd_rgb_panel_get_frame_buffer(s_panel, 1, &frame) != ESP_OK || frame == NULL) {
        ESP_LOGW(TAG, "No frame buffer to save");
        return;
    }
    if (mkdir(SD_SHOT_DIR, 0775) != 0 && errno != EEXIST) {
        ESP_LOGW(TAG, "Could not create %s (errno %d)", SD_SHOT_DIR, errno);
        return;
    }
    char path[sizeof SD_SHOT_FORMAT + 4];
    struct stat st;
    for (; s_next <= SD_SHOT_MAX; s_next++) {
        snprintf(path, sizeof path, SD_SHOT_FORMAT, s_next);
        if (stat(path, &st) != 0) {
            break;
        }
    }
    if (s_next > SD_SHOT_MAX) {
        ESP_LOGW(TAG, "No free screenshot name left");
        return;
    }
    if (!lvgl_port_lock(SD_SHOT_LOCK_MS)) {
        ESP_LOGW(TAG, "LVGL busy; no screenshot");
        return;
    }
    memcpy(s_shot, frame, BMP_PIXELS_SIZE);
    lvgl_port_unlock();

    const int64_t start = esp_timer_get_time();
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (fd < 0) {
        ESP_LOGW(TAG, "Could not create %s (errno %d)", path, errno);
        return;
    }
    uint8_t header[BMP_HEADER_SIZE];
    bmp_header(header);
    bool ok = write_all(fd, header, sizeof header) && write_all(fd, s_shot, BMP_PIXELS_SIZE) && fsync(fd) == 0;
    ok = close(fd) == 0 && ok;
    if (ok) {
        ESP_LOGI(TAG, "Saved %s in %u ms; lp_sdcard stack: %u bytes never used", path,
                 (unsigned)((esp_timer_get_time() - start) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
        s_next++;
    } else {
        ESP_LOGW(TAG, "Could not write %s (errno %d)", path, errno);
        remove(path);
    }
}

/* ---------- Task ---------- */

static void on_boot_key(void *arg)
{
    (void)arg;
    BaseType_t woken = pdFALSE;
    xTaskNotifyFromISR(s_task, NOTIFY_SHOT, eSetBits, &woken);
    portYIELD_FROM_ISR(woken);
}

static void sdcard_task(void *arg)
{
    (void)arg;
    bool backup_pending = false;
    uint32_t retry_ms = 0;
    TickType_t retry_at = 0;
    int64_t last_shot_us = -SD_SHOT_GAP_MS * 1000LL;
    for (;;) {
        TickType_t wait = portMAX_DELAY;
        if (backup_pending) {
            const int32_t left = (int32_t)(retry_at - xTaskGetTickCount());
            wait = left > 0 ? (TickType_t)left : 0;
        }
        uint32_t bits = 0;
        xTaskNotifyWait(0, UINT32_MAX, &bits, wait);
        atomic_store(&s_working, true);

        while (xQueueReceive(s_archive_queue, s_archive_line, 0) == pdTRUE) {
            append_line(s_archive_line);
        }
        if (xQueueReceive(s_backup_queue, s_backup_copy, 0) == pdTRUE) {
            backup_pending = true;
            retry_at = xTaskGetTickCount();
        }
        if (backup_pending && (int32_t)(xTaskGetTickCount() - retry_at) >= 0) {
            const char *failed = write_backup(s_backup_copy);
            atomic_store(&s_last_write, failed == NULL ? 1 : 0);
            if (failed == NULL) {
                if (retry_ms != 0) {
                    ESP_LOGI(TAG, "Settings backup written again");
                }
                backup_pending = false;
                retry_ms = 0;
            } else {
                if (retry_ms == 0) {
                    ESP_LOGW(TAG, "Settings backup: %s failed (errno %d), retrying", failed, errno);
                }
                retry_ms = retry_ms == 0 ? SD_RETRY_MIN_MS
                           : retry_ms * 2 > SD_RETRY_MAX_MS ? SD_RETRY_MAX_MS
                                                            : retry_ms * 2;
                retry_at = xTaskGetTickCount() + pdMS_TO_TICKS(retry_ms);
            }
        }
        if ((bits & NOTIFY_SHOT) != 0 && esp_timer_get_time() - last_shot_us >= SD_SHOT_GAP_MS * 1000LL) {
            vTaskDelay(pdMS_TO_TICKS(SD_SHOT_SETTLE_MS));
            if (gpio_get_level(BOOT_KEY) == 0) {
                screenshot();
                last_shot_us = esp_timer_get_time();
            }
        }
        atomic_store(&s_working, backup_pending);
    }
}

/* The BOOT key wakes the task on a press; the bootloader has read it long before, so it is free now. */
static esp_err_t arm_boot_key(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&config), TAG, "BOOT key");
    const esp_err_t err = gpio_install_isr_service(0);
    ESP_RETURN_ON_FALSE(err == ESP_OK || err == ESP_ERR_INVALID_STATE, err, TAG, "GPIO interrupts");
    return gpio_isr_handler_add(BOOT_KEY, on_boot_key, NULL);
}

static esp_err_t start_task(void)
{
    s_archive_queue = xQueueCreateStatic(SD_ARCHIVE_QUEUE, LP_ARCHIVE_LINE_MAX, s_archive_slots, &s_archive_queue_buf);
    s_backup_queue = xQueueCreateStatic(1, LP_BACKUP_TEXT_MAX, s_backup_slot, &s_backup_queue_buf);
    TaskHandle_t task = NULL;
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(sdcard_task, "lp_sdcard", SD_TASK_STACK, NULL, SD_TASK_PRIORITY,
                                                &task, SD_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "card task");
    s_task = task;
    s_ready = true;
    /* Screenshots are a development tool: without them the card still works. */
    s_shot = heap_caps_malloc(BMP_PIXELS_SIZE, MALLOC_CAP_SPIRAM);
    const esp_err_t err = s_shot != NULL ? arm_boot_key() : ESP_ERR_NO_MEM;
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "BOOT key not armed (%s); no screenshots", esp_err_to_name(err));
    }
    return ESP_OK;
}

esp_err_t lp_sdcard_mount(esp_lcd_panel_handle_t panel)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "already called");
    s_started = true;
    s_panel = panel;

    void *dma_buf = heap_caps_malloc(SD_DMA_BUF_SIZE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    ESP_RETURN_ON_FALSE(dma_buf != NULL, ESP_ERR_NO_MEM, TAG, "no memory for the card's DMA buffer");
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.flags = SDMMC_HOST_FLAG_1BIT | SDMMC_HOST_FLAG_DEINIT_ARG;
    host.dma_aligned_buffer = dma_buf;
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;
    slot.clk = SD_CLK;
    slot.cmd = SD_CMD;
    slot.d0 = SD_D0;
    slot.d1 = GPIO_NUM_NC;
    slot.d2 = GPIO_NUM_NC;
    slot.d3 = GPIO_NUM_NC;
    slot.cd = SDMMC_SLOT_NO_CD;
    slot.wp = SDMMC_SLOT_NO_WP;
    /* Weak, but on top of the board's own resistors they keep CMD and D0 high between transfers. */
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = false,
        .max_files = SD_MAX_FILES,
    };
    sdmmc_card_t *card = NULL;
    esp_err_t err = esp_vfs_fat_sdmmc_mount(LP_SDCARD_MOUNT, &host, &slot, &mount, &card);
    if (err != ESP_OK) {
        /* No card answers with a timeout; a card that is not FAT fails the mount and is left as it is. */
        ESP_LOGW(TAG, "No usable card (%s); running without it", esp_err_to_name(err));
        heap_caps_free(dma_buf);
        return err;
    }
    sdmmc_card_print_info(stdout, card);
    err = probe();
    if (err == ESP_OK) {
        s_card = card;
        err = start_task();
    }
    if (err != ESP_OK) {
        /* Nothing stays mounted, so no later code can write to a card that failed the check. */
        esp_vfs_fat_sdcard_unmount(LP_SDCARD_MOUNT, card);
        heap_caps_free(dma_buf);
        s_card = NULL;
    }
    return err;
}

/* ---------- Hooks ---------- */

bool lp_sdcard_archive(const char *line)
{
    if (!s_ready || line == NULL) {
        return false;
    }
    strlcpy(s_archive_scratch, line, sizeof s_archive_scratch);
    if (xQueueSend(s_archive_queue, s_archive_scratch, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Archive queue full; game not archived");
        return false;
    }
    xTaskNotify(s_task, NOTIFY_WORK, eSetBits);
    return true;
}

bool lp_sdcard_save_backup(const char *text)
{
    if (!s_ready || text == NULL) {
        return false;
    }
    strlcpy(s_backup_scratch, text, sizeof s_backup_scratch);
    xQueueOverwrite(s_backup_queue, s_backup_scratch);
    xTaskNotify(s_task, NOTIFY_WORK, eSetBits);
    return true;
}

bool lp_sdcard_load_backup(char *text, size_t size)
{
    if (!s_ready || text == NULL || size == 0) {
        return false;
    }
    int fd = open(SD_BACKUP, O_RDONLY);
    if (fd < 0) {
        fd = open(SD_BACKUP_NEW, O_RDONLY);
    }
    if (fd < 0) {
        ESP_LOGI(TAG, "No settings backup on the card");
        return false;
    }
    /* A longer file is cut here: its end line is then missing, or it came earlier and the rest is ignored anyway. */
    size_t used = 0;
    for (ssize_t n = 1; n > 0 && used < size - 1; used += (size_t)n) {
        n = read(fd, text + used, size - 1 - used);
        if (n < 0) {
            n = 0;
        }
    }
    close(fd);
    text[used] = '\0';
    ESP_LOGI(TAG, "Read the settings backup (%u bytes)", (unsigned)used);
    return used > 0;
}

bool lp_sdcard_idle(void)
{
    if (!s_ready) {
        return true;
    }
    return !atomic_load(&s_working) && uxQueueMessagesWaiting(s_archive_queue) == 0 &&
           uxQueueMessagesWaiting(s_backup_queue) == 0;
}

const char *lp_sdcard_path(lp_sdcard_file_t file)
{
    if (!s_ready) {
        return NULL;
    }
    switch (file) {
    case LP_SDCARD_GAMES:
        return SD_ARCHIVE;
    case LP_SDCARD_SETTINGS:
        return SD_BACKUP;
    case LP_SDCARD_SHOTS:
        return SD_SHOT_DIR;
    default:
        return NULL;
    }
}

static long file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

void lp_sdcard_info(lp_sdcard_info_t *info)
{
    if (info == NULL) {
        return;
    }
    memset(info, 0, sizeof *info);
    info->games_size = -1;
    info->settings_size = -1;
    info->last_write = -1;
    if (!s_ready || s_card == NULL) {
        return;
    }
    info->ready = true;
    memcpy(info->name, s_card->cid.name, sizeof info->name - 1);
    info->size = (uint64_t)s_card->csd.capacity * s_card->csd.sector_size;
    uint64_t total = 0;
    if (esp_vfs_fat_info(LP_SDCARD_MOUNT, &total, &info->free) != ESP_OK) {
        info->free = 0;
    }
    info->games_size = file_size(SD_ARCHIVE);
    info->settings_size = file_size(SD_BACKUP);
    info->last_write = atomic_load(&s_last_write);
}
