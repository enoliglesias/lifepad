#include "sdcard.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "driver/sdmmc_host.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

static const char *TAG = "sdcard";

/* 1-bit SDMMC (Rev 4.0 schematic). CLK and CMD are also the panel's 3-wire SPI SCL and SDA (board.c), free once the
 * panel is initialized; its chip select stays high, so it ignores the card's traffic. */
#define SD_CLK GPIO_NUM_2
#define SD_CMD GPIO_NUM_1
#define SD_D0 GPIO_NUM_4
/* Each open file costs FatFs a 4 KB buffer: the board writes one file at a time, and two leave room to copy one. */
#define SD_MAX_FILES 2
/* FatFs keeps its buffers in PSRAM, which the SDMMC DMA cannot reach, so every transfer goes through a DMA-capable
 * buffer. Without one of its own the driver allocates and frees it on each transfer; this one, 8 sectors, is
 * allocated once. One is enough: FatFs locks the volume around each operation. */
#define SD_DMA_BUF_SIZE (8 * 512)
#define SD_DIR LP_SDCARD_MOUNT "/lifepad"
#define SD_PROBE SD_DIR "/probe.txt"

static bool s_started;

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

esp_err_t lp_sdcard_mount(void)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "already called");
    s_started = true;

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
    if (err != ESP_OK) {
        /* Nothing stays mounted, so no later code can write to a card that failed the check. */
        esp_vfs_fat_sdcard_unmount(LP_SDCARD_MOUNT, card);
        heap_caps_free(dma_buf);
    }
    return err;
}
