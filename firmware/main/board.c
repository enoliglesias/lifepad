#include "board.h"

#include <stdbool.h>
#include <stddef.h>

#include "custom_io_expander_ch32v003.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_io_expander.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_io_additions.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_st7701.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lifepad/ui.h"

static const char *TAG = "board";

/* One I2C bus for every chip: the CH32V003, the GT911 and the PCF85063. */
#define I2C_PORT I2C_NUM_0
#define I2C_SDA GPIO_NUM_15
#define I2C_SCL GPIO_NUM_7
#define I2C_SPEED_HZ 400000
#define I2C_PROBE_TIMEOUT_MS 50
/* Touch is read with the LVGL lock held: a stuck bus has to cost one sample, not the UI. */
#define TOUCH_I2C_TIMEOUT_MS 20

/* The CH32V003's lines, as esp_io_expander pin masks. */
#define CH32_TOUCH_RESET IO_EXPANDER_PIN_NUM_1
#define CH32_LCD_RESET IO_EXPANDER_PIN_NUM_3
#define CH32_SYS_EN IO_EXPANDER_PIN_NUM_5
#define CH32_BUZZER IO_EXPANDER_PIN_NUM_6
/* The microSD card's CD/DAT3. A card that sees it low at its first command switches to SPI mode and never answers
 * the SDMMC host; as an input, even with the board's pull-up reading high, the card still does not answer (checked
 * on the board with two cards), so it is driven high. */
#define CH32_SD_D3 IO_EXPANDER_PIN_NUM_4
#define CH32_OUTPUTS (CH32_TOUCH_RESET | CH32_LCD_RESET | CH32_SYS_EN | CH32_BUZZER | CH32_SD_D3)
/* Charge status, touch interrupt and RTC interrupt: driven by other chips, so never outputs. */
#define CH32_INPUTS (IO_EXPANDER_PIN_NUM_0 | IO_EXPANDER_PIN_NUM_2 | IO_EXPANDER_PIN_NUM_7)
#define CH32_ATTEMPTS 3
/* The backlight duty is inverted: 0 is the brightest and CH32_PWM_MAX is off (checked on the board; Waveshare's
 * board support package agrees, its CH32 example does not). */
#define CH32_PWM_MAX 255
/* The panel and touch controller stay in reset this long, then get this long to start (Waveshare's timings). */
#define RESET_HOLD_MS 200
#define RESET_SETTLE_MS 200

/* The panel's 3-wire SPI (init commands only) and RGB lines. */
#define LCD_SPI_CS GPIO_NUM_42
#define LCD_SPI_SCL GPIO_NUM_2
#define LCD_SPI_SDA GPIO_NUM_1
#define LCD_HSYNC GPIO_NUM_38
#define LCD_VSYNC GPIO_NUM_39
#define LCD_DE GPIO_NUM_40
#define LCD_PCLK GPIO_NUM_41
/* Two bounce buffers of this many lines, in internal RAM, feed the panel from the frame buffer in PSRAM. */
#define LCD_BOUNCE_LINES 20

#define BOARD_TASK_STACK 3072
#define BOARD_TASK_PRIORITY 2
#define BOARD_TASK_CORE 0
/* A failed backlight write is tried again after this long, unless a newer request arrives first. */
#define BACKLIGHT_RETRY_MS 100

/* ST7701 init commands for this panel, from Waveshare's board support package for this board
 * (waveshare/esp32_s3_touch_lcd_4 3.0.0, Apache License 2.0). */
static const st7701_lcd_init_cmd_t s_lcd_init_cmds[] = {
    {0x11, (const uint8_t[]){0x00}, 0, 120},
    {0xFF, (const uint8_t[]){0x77, 0x01, 0x00, 0x00, 0x10}, 5, 0},
    {0xC0, (const uint8_t[]){0x3B, 0x00}, 2, 0},
    {0xC1, (const uint8_t[]){0x0D, 0x02}, 2, 0},
    {0xC2, (const uint8_t[]){0x21, 0x08}, 2, 0},
    {0xCD, (const uint8_t[]){0x08}, 1, 0},
    {0xB0, (const uint8_t[]){0x00, 0x11, 0x18, 0x0E, 0x11, 0x06, 0x07, 0x08, 0x07, 0x22, 0x04, 0x12, 0x0F, 0xAA, 0x31, 0x18}, 16, 0},
    {0xB1, (const uint8_t[]){0x00, 0x11, 0x19, 0x0E, 0x12, 0x07, 0x08, 0x08, 0x08, 0x22, 0x04, 0x11, 0x11, 0xA9, 0x32, 0x18}, 16, 0},
    {0xFF, (const uint8_t[]){0x77, 0x01, 0x00, 0x00, 0x11}, 5, 0},
    {0xB0, (const uint8_t[]){0x60}, 1, 0},
    {0xB1, (const uint8_t[]){0x30}, 1, 0},
    {0xB2, (const uint8_t[]){0x87}, 1, 0},
    {0xB3, (const uint8_t[]){0x80}, 1, 0},
    {0xB5, (const uint8_t[]){0x49}, 1, 0},
    {0xB7, (const uint8_t[]){0x85}, 1, 0},
    {0xB8, (const uint8_t[]){0x21}, 1, 0},
    {0xC1, (const uint8_t[]){0x78}, 1, 0},
    {0xC2, (const uint8_t[]){0x78}, 1, 20},
    {0xE0, (const uint8_t[]){0x00, 0x1B, 0x02}, 3, 0},
    {0xE1, (const uint8_t[]){0x08, 0xA0, 0x00, 0x00, 0x07, 0xA0, 0x00, 0x00, 0x00, 0x44, 0x44}, 11, 0},
    {0xE2, (const uint8_t[]){0x11, 0x11, 0x44, 0x44, 0xED, 0xA0, 0x00, 0x00, 0xEC, 0xA0, 0x00, 0x00}, 12, 0},
    {0xE3, (const uint8_t[]){0x00, 0x00, 0x11, 0x11}, 4, 0},
    {0xE4, (const uint8_t[]){0x44, 0x44}, 2, 0},
    {0xE5, (const uint8_t[]){0x0A, 0xE9, 0xD8, 0xA0, 0x0C, 0xEB, 0xD8, 0xA0, 0x0E, 0xED, 0xD8, 0xA0, 0x10, 0xEF, 0xD8, 0xA0}, 16, 0},
    {0xE6, (const uint8_t[]){0x00, 0x00, 0x11, 0x11}, 4, 0},
    {0xE7, (const uint8_t[]){0x44, 0x44}, 2, 0},
    {0xE8, (const uint8_t[]){0x09, 0xE8, 0xD8, 0xA0, 0x0B, 0xEA, 0xD8, 0xA0, 0x0D, 0xEC, 0xD8, 0xA0, 0x0F, 0xEE, 0xD8, 0xA0}, 16, 0},
    {0xEB, (const uint8_t[]){0x02, 0x00, 0xE4, 0xE4, 0x88, 0x00, 0x40}, 7, 0},
    {0xEC, (const uint8_t[]){0x3C, 0x00}, 2, 0},
    {0xED, (const uint8_t[]){0xAB, 0x89, 0x76, 0x54, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x20, 0x45, 0x67, 0x98, 0xBA}, 16, 0},
    {0xFF, (const uint8_t[]){0x77, 0x01, 0x00, 0x00, 0x00}, 5, 0},
    {0x36, (const uint8_t[]){0x00}, 1, 0},
    {0x3A, (const uint8_t[]){0x66}, 1, 0},
    {0x21, (const uint8_t[]){0x00}, 0, 120},
    {0x29, (const uint8_t[]){0x00}, 0, 0},
};

static i2c_master_bus_handle_t s_i2c;
static esp_io_expander_handle_t s_ch32;
static TaskHandle_t s_task;

/* A quick reset can leave a chip halfway through a byte, holding SDA low: up to nine clocks let it finish, and a
 * stop condition (SDA rising while SCL is high) frees the bus. */
static void i2c_unstick(void)
{
    const gpio_config_t lines = {
        .pin_bit_mask = (1ULL << I2C_SDA) | (1ULL << I2C_SCL),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&lines);
    gpio_set_level(I2C_SDA, 1);
    gpio_set_level(I2C_SCL, 1);
    esp_rom_delay_us(10);
    for (int i = 0; i < 9 && gpio_get_level(I2C_SDA) == 0; ++i) {
        gpio_set_level(I2C_SCL, 0);
        esp_rom_delay_us(10);
        gpio_set_level(I2C_SCL, 1);
        esp_rom_delay_us(10);
    }
    gpio_set_level(I2C_SCL, 0);
    esp_rom_delay_us(10);
    gpio_set_level(I2C_SDA, 0);
    esp_rom_delay_us(10);
    gpio_set_level(I2C_SCL, 1);
    esp_rom_delay_us(10);
    gpio_set_level(I2C_SDA, 1);
    esp_rom_delay_us(10);
    gpio_reset_pin(I2C_SDA);
    gpio_reset_pin(I2C_SCL);
}

static esp_err_t i2c_start(void)
{
    i2c_unstick();
    const i2c_master_bus_config_t config = {
        .i2c_port = I2C_PORT,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&config, &s_i2c);
}

/* Finds the CH32 (it can still be starting after a quick reset) and resets the panel and the touch controller with
 * the backlight and buzzer off. Its driver leaves every line an output at 0, SYS_EN included, which drops the power
 * hold on battery: SYS_EN goes back up first, with the card's DAT3. */
static esp_err_t ch32_start(void)
{
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < CH32_ATTEMPTS; ++attempt) {
        err = custom_io_expander_new_i2c_ch32v003(s_i2c, CUSTOM_IO_EXPANDER_I2C_CH32V003_ADDRESS, &s_ch32);
        if (err == ESP_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(20 * (attempt + 1)));
    }
    ESP_RETURN_ON_ERROR(err, TAG, "CH32V003 not found at 0x%02X", CUSTOM_IO_EXPANDER_I2C_CH32V003_ADDRESS);
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_ch32, CH32_SYS_EN | CH32_SD_D3, 1), TAG, "power hold");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(s_ch32, CH32_INPUTS, IO_EXPANDER_INPUT), TAG, "CH32 inputs");
    ESP_RETURN_ON_ERROR(custom_io_expander_set_pwm(s_ch32, CH32_PWM_MAX), TAG, "backlight off");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(s_ch32, CH32_OUTPUTS, IO_EXPANDER_OUTPUT), TAG, "CH32 outputs");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_ch32, CH32_LCD_RESET | CH32_TOUCH_RESET | CH32_BUZZER, 0), TAG,
                        "hold resets");
    vTaskDelay(pdMS_TO_TICKS(RESET_HOLD_MS));
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_ch32, CH32_LCD_RESET | CH32_TOUCH_RESET, 1), TAG,
                        "release resets");
    vTaskDelay(pdMS_TO_TICKS(RESET_SETTLE_MS));
    return ESP_OK;
}

static esp_err_t panel_start(esp_lcd_panel_handle_t *panel)
{
    const spi_line_config_t lines = {
        .cs_io_type = IO_TYPE_GPIO,
        .cs_gpio_num = LCD_SPI_CS,
        .scl_io_type = IO_TYPE_GPIO,
        .scl_gpio_num = LCD_SPI_SCL,
        .sda_io_type = IO_TYPE_GPIO,
        .sda_gpio_num = LCD_SPI_SDA,
    };
    const esp_lcd_panel_io_3wire_spi_config_t io_config = ST7701_PANEL_IO_3WIRE_SPI_CONFIG(lines, 0);
    esp_lcd_panel_io_handle_t io = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_3wire_spi(&io_config, &io), TAG, "panel SPI");

    const esp_lcd_rgb_panel_config_t rgb_config = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .timings = ST7701_480_480_PANEL_60HZ_RGB_TIMING(),
        .data_width = 16,
        .bits_per_pixel = 16,
        .num_fbs = 1,
        .bounce_buffer_size_px = LP_SCREEN_W * LCD_BOUNCE_LINES,
        .dma_burst_size = 64,
        .hsync_gpio_num = LCD_HSYNC,
        .vsync_gpio_num = LCD_VSYNC,
        .de_gpio_num = LCD_DE,
        .pclk_gpio_num = LCD_PCLK,
        .disp_gpio_num = GPIO_NUM_NC,
        /* B1-B5, G0-G5, R1-R5: the panel's lowest red and blue bits are not wired. */
        .data_gpio_nums = {
            GPIO_NUM_5, GPIO_NUM_45, GPIO_NUM_48, GPIO_NUM_47, GPIO_NUM_21,
            GPIO_NUM_14, GPIO_NUM_13, GPIO_NUM_12, GPIO_NUM_11, GPIO_NUM_10, GPIO_NUM_9,
            GPIO_NUM_46, GPIO_NUM_3, GPIO_NUM_8, GPIO_NUM_18, GPIO_NUM_17,
        },
        .flags.fb_in_psram = 1,
    };
    st7701_vendor_config_t vendor_config = {
        .rgb_config = &rgb_config,
        .init_cmds = s_lcd_init_cmds,
        .init_cmds_size = sizeof s_lcd_init_cmds / sizeof s_lcd_init_cmds[0],
        .flags.mirror_by_cmd = 1,
    };
    /* The reset line is on the CH32, already pulsed by ch32_start, so the driver's reset (a software one, plus
     * 120 ms) is skipped. The panel takes 18-bit color (the init commands
     * set it) over 16 wired lines. The driver reads `vendor_config` only while it creates the panel. */
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = GPIO_NUM_NC,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 18,
        .vendor_config = &vendor_config,
    };
    esp_lcd_panel_handle_t created = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7701(io, &panel_config, &created), TAG, "panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(created), TAG, "panel init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(created, true), TAG, "panel on");
    *panel = created;
    return ESP_OK;
}

/* The GT911 picks 0x5D or 0x14 from its interrupt line at reset, which the CH32 leaves floating: try both. */
static esp_lcd_touch_handle_t touch_start(void)
{
    static const uint8_t addresses[] = {ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP};
    for (size_t i = 0; i < sizeof addresses / sizeof addresses[0]; ++i) {
        if (i2c_master_probe(s_i2c, addresses[i], I2C_PROBE_TIMEOUT_MS) != ESP_OK) {
            continue;
        }
        esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
        io_config.dev_addr = addresses[i];
        io_config.scl_speed_hz = I2C_SPEED_HZ;
        io_config.transaction_timeout_ms = TOUCH_I2C_TIMEOUT_MS;
        esp_lcd_panel_io_handle_t io = NULL;
        if (esp_lcd_new_panel_io_i2c(s_i2c, &io_config, &io) != ESP_OK) {
            break;
        }
        const esp_lcd_touch_config_t config = {
            .x_max = LP_SCREEN_W,
            .y_max = LP_SCREEN_H,
            .rst_gpio_num = GPIO_NUM_NC,
            .int_gpio_num = GPIO_NUM_NC,
        };
        esp_lcd_touch_handle_t touch = NULL;
        if (esp_lcd_touch_new_i2c_gt911(io, &config, &touch) == ESP_OK) {
            ESP_LOGI(TAG, "Touch controller at 0x%02X", addresses[i]);
            return touch;
        }
        esp_lcd_panel_io_del(io);
        break;
    }
    ESP_LOGE(TAG, "No touch controller answered");
    return NULL;
}

/* Writes the backlight requests lp_board_set_backlight leaves in its notification value, latest first. */
static void board_task(void *arg)
{
    (void)arg;
    uint32_t percent = 0;
    bool pending = false;
    bool failing = false;
    for (;;) {
        uint32_t requested = 0;
        const TickType_t wait = pending ? pdMS_TO_TICKS(BACKLIGHT_RETRY_MS) : portMAX_DELAY;
        if (xTaskNotifyWait(0, 0, &requested, wait) == pdTRUE) {
            percent = requested > 100 ? 100 : requested;
            pending = true;
        }
        if (!pending) {
            continue;
        }
        const uint32_t duty = ((100 - percent) * CH32_PWM_MAX + 50) / 100;
        const esp_err_t err = custom_io_expander_set_pwm(s_ch32, (uint8_t)duty);
        pending = err != ESP_OK;
        if (pending && !failing) {
            ESP_LOGW(TAG, "Backlight write failed (%s), retrying", esp_err_to_name(err));
        }
        failing = pending;
    }
}

esp_err_t lp_board_init(lp_board_t *board)
{
    ESP_RETURN_ON_FALSE(board != NULL, ESP_ERR_INVALID_ARG, TAG, "board is NULL");
    ESP_RETURN_ON_FALSE(s_i2c == NULL, ESP_ERR_INVALID_STATE, TAG, "board already started");
    ESP_RETURN_ON_ERROR(i2c_start(), TAG, "I2C bus");
    ESP_RETURN_ON_ERROR(ch32_start(), TAG, "CH32V003");
    esp_lcd_panel_handle_t panel = NULL;
    ESP_RETURN_ON_ERROR(panel_start(&panel), TAG, "display");
    esp_lcd_touch_handle_t touch = touch_start();
    TaskHandle_t task = NULL;
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(board_task, "lp_board", BOARD_TASK_STACK, NULL, BOARD_TASK_PRIORITY,
                                                &task, BOARD_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "board task");
    s_task = task;
    *board = (lp_board_t){.panel = panel, .touch = touch};
    return ESP_OK;
}

void lp_board_set_backlight(uint8_t percent)
{
    if (s_task == NULL) {
        return;
    }
    xTaskNotify(s_task, percent > 100 ? 100 : percent, eSetValueWithOverwrite);
}
