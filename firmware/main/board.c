#include "board.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>

#include "custom_io_expander_ch32v003.h"
#include "driver/usb_serial_jtag.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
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
#include "esp_system.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lifepad/sound.h"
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
/* The ETA6098's status: low while it charges. */
#define CH32_CHARGING IO_EXPANDER_PIN_NUM_0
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
#define BATTERY_READ_MS 2000
/* While the CH32 fails, reads back off from BATTERY_READ_MS up to this: a stuck bus makes each try wait out the
 * driver's 1 s timeout holding the bus, which touch reads need. */
#define BATTERY_BACKOFF_MAX_MS 30000
/* A burst of about 32 ms: long enough to catch the swing of the charger's output with no cell. */
#define BATTERY_SAMPLES 8
#define BATTERY_SAMPLE_MS 4
/* lp_board_init's bursts (about 0.3 s): enough for lp_battery_cell_seen to decide before the UI starts. */
#define BATTERY_BOOT_BURSTS LP_BATTERY_SPREADS
/* A reading this old is not shown: the CH32 stopped answering. */
#define BATTERY_STALE_US (180LL * 1000000LL)
/* Outside this range the ADC is not reading a LiPo (a bad reading, or a cell far from charged or empty). */
#define BATTERY_PRESENT_MIN_MV 3000
#define BATTERY_PRESENT_MAX_MV 4350
/* The log notes the level again once it has moved this far. */
#define BATTERY_LOG_STEP 5
#define BOARD_TASK_PRIORITY 2
#define BOARD_TASK_CORE 0
/* A failed backlight write, or a buzzer left on by a failed write, is tried again after RETRY_FIRST_MS, then
 * twice as long each time up to RETRY_MAX_MS, so a CH32 that stopped answering does not keep the bus busy (each
 * try can wait out the driver's 1 s timeout). A newer backlight request is written at once. */
#define RETRY_FIRST_MS 100
#define RETRY_MAX_MS 2000
/* A sound step this late (the task was stalled) restarts the rhythm from now. */
#define SOUND_LATE_MS 10
_Static_assert(configTICK_RATE_HZ >= 1000, "sound steps are timed in ticks and need 1 ms ones");
/* What the board task's notification bits ask for; the values themselves wait in the atomics below. */
#define NOTIFY_BACKLIGHT (1u << 0)
#define NOTIFY_SOUND (1u << 1)
#define NOTIFY_RELEASE (1u << 2)
/* The power key's sense line (SYS_OUT): pulled up on the board, low while the key is pressed. */
#define POWER_KEY GPIO_NUM_16
/* The board task tries the release this many times, this far apart. Each CH32 transfer can wait out the driver's 1 s
 * timeout, so lp_board_release_power waits longer than the worst case (3 tries of two transfers). */
#define RELEASE_ATTEMPTS 3
#define RELEASE_RETRY_MS 20
#define RELEASE_WAIT_MS 8000
#define RELEASE_STEP_MS 10

typedef enum {
    RELEASE_PENDING,
    RELEASE_DONE,
    RELEASE_FAILED,
} release_t;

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
/* Written from LVGL context, read by the board task after the notification that follows each write. */
static atomic_uint s_backlight_percent;
static atomic_uint s_sound;
/* Set by the board task once it tried to let go of the power (a release_t), read by lp_board_release_power. */
static atomic_uint s_release;
/* Whether GPIO16 was set up: without it the key reads as never pressed. */
static bool s_key_ready;
/* Written by the board task (and lp_board_init before it), copied by the readers, under s_battery_mux. */
static portMUX_TYPE s_battery_mux = portMUX_INITIALIZER_UNLOCKED;
static lp_board_battery_t s_battery;
static int64_t s_battery_at_us;
static bool s_battery_read;

/* A write the board task still owes: `pending` until it succeeds, tried at `due`, `backoff_ms` after the last
 * failure (0 until one). */
typedef struct {
    TickType_t due;
    uint32_t backoff_ms;
    bool pending;
} retry_t;

/* The sound the board task is playing: `next` is the step that starts at `due`. */
typedef struct {
    const uint16_t *steps;
    size_t count;
    size_t next;
    TickType_t due;
    bool active;
    bool checked; /* the buzzer line was read back once during this sound */
} sound_play_t;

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

/* The lines just raised should read high. The CH32 has been seen accepting writes yet leaving a line low until
 * it lost power (a reset of the ESP32 does not reset it): logging the whole input byte then tells whether every
 * output is stuck or only some. Only logs, since the board may still work. */
static void check_outputs(void)
{
    const uint32_t raised = CH32_TOUCH_RESET | CH32_LCD_RESET | CH32_SD_D3 | CH32_SYS_EN;
    uint32_t levels = 0;
    if (esp_io_expander_get_level(s_ch32, 0xFF, &levels) == ESP_OK && (levels & raised) != raised) {
        ESP_LOGW(TAG, "CH32 outputs not applied (inputs 0x%02X, expected 0x%02X high); unplug the board to reset it",
                 (unsigned)levels, (unsigned)raised);
    }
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
    /* After a brownout the cell is likely empty: holding the power would only restart the board again and again
     * under load. Without the hold it switches off on battery, and runs on as usual on USB. */
    const bool hold = esp_reset_reason() != ESP_RST_BROWNOUT;
    if (!hold) {
        ESP_LOGW(TAG, "Started after a brownout: not holding the power");
    }
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_ch32, (hold ? CH32_SYS_EN : 0) | CH32_SD_D3, 1), TAG, "power hold");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(s_ch32, CH32_INPUTS, IO_EXPANDER_INPUT), TAG, "CH32 inputs");
    ESP_RETURN_ON_ERROR(custom_io_expander_set_pwm(s_ch32, CH32_PWM_MAX), TAG, "backlight off");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(s_ch32, CH32_OUTPUTS, IO_EXPANDER_OUTPUT), TAG, "CH32 outputs");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_ch32, CH32_LCD_RESET | CH32_TOUCH_RESET | CH32_BUZZER, 0), TAG,
                        "hold resets");
    vTaskDelay(pdMS_TO_TICKS(RESET_HOLD_MS));
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_ch32, CH32_LCD_RESET | CH32_TOUCH_RESET, 1), TAG,
                        "release resets");
    vTaskDelay(pdMS_TO_TICKS(RESET_SETTLE_MS));
    check_outputs();
    return ESP_OK;
}

/* The power key as a plain input. A wake from the power-off sleep leaves it an RTC pin, which gpio_config does not
 * undo. */
static esp_err_t power_key_start(void)
{
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
        ESP_LOGI(TAG, "Woke by the power key");
    }
    rtc_gpio_deinit(POWER_KEY);
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << POWER_KEY,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&config);
}

/* Turns the backlight off, then drops SYS_EN, the buzzer and both resets in one write of the outputs, from the
 * driver's copy like buzzer_off_forced. The panel and the touch controller held in reset draw little and keep no
 * image while the board sleeps on USB; the boot pulses both resets anyway. The outputs are written even when the
 * backlight write failed: SYS_EN is what matters. */
static esp_err_t release_power(void)
{
    const esp_err_t backlight = custom_io_expander_set_pwm(s_ch32, CH32_PWM_MAX);
    uint32_t outputs = 0;
    ESP_RETURN_ON_ERROR(s_ch32->read_output_reg(s_ch32, &outputs), TAG, "outputs");
    const uint32_t off = CH32_BUZZER | CH32_SYS_EN | CH32_LCD_RESET | CH32_TOUCH_RESET;
    const esp_err_t err = s_ch32->write_output_reg(s_ch32, outputs & ~off);
    return err != ESP_OK ? err : backlight;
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

/* After a try of `retry`: done on success, otherwise due again after a doubled backoff. */
static void retry_done(retry_t *retry, bool ok)
{
    if (ok) {
        retry->pending = false;
        retry->backoff_ms = 0;
        return;
    }
    retry->backoff_ms = retry->backoff_ms == 0 ? RETRY_FIRST_MS : retry->backoff_ms * 2;
    if (retry->backoff_ms > RETRY_MAX_MS) {
        retry->backoff_ms = RETRY_MAX_MS;
    }
    retry->due = xTaskGetTickCount() + pdMS_TO_TICKS(retry->backoff_ms);
}

static bool reached(TickType_t due, TickType_t now)
{
    /* The signed difference keeps working when the tick count wraps. */
    return (int32_t)(now - due) >= 0;
}

/* Ticks from `now` until `due`, 0 once it has come. */
static TickType_t until(TickType_t due, TickType_t now)
{
    return reached(due, now) ? 0 : due - now;
}

/* Writes the CH32's outputs with the buzzer off even when the driver's copy already says off: after a failed
 * write that copy may not match the chip, and esp_io_expander_set_level skips writes the copy calls unneeded.
 * The other lines are written from the copy too, which is right only because this task is the one writer after
 * lp_board_init: any other writer would need a lock around the driver. */
static esp_err_t buzzer_off_forced(void)
{
    uint32_t outputs = 0;
    ESP_RETURN_ON_ERROR(s_ch32->read_output_reg(s_ch32, &outputs), TAG, "buzzer outputs");
    return s_ch32->write_output_reg(s_ch32, outputs & ~(uint32_t)CH32_BUZZER);
}

/* Called before the first switch-off of a sound, at least LP_SOUND_STEP_MIN_MS after it was switched on. The CH32 has
 * been seen accepting writes yet leaving EXIO6 low until it lost power (a reset of the ESP32 does not reset it),
 * which only a reading of the pin shows. Warns once per boot; a failed read proves nothing and is ignored. */
static void check_buzzer_on(void)
{
    static bool warned;
    uint32_t level = 0;
    if (!warned && esp_io_expander_get_level(s_ch32, CH32_BUZZER, &level) == ESP_OK && level == 0) {
        ESP_LOGW(TAG, "The CH32 left the buzzer line low; unplug the board to reset it");
        warned = true;
    }
}

/* Switches the buzzer for every step whose time has come. A failed write ends the sound and leaves the buzzer
 * to `silence`, which retries until a write switches it off. */
static void advance_sound(sound_play_t *play, retry_t *silence)
{
    while (play->active && reached(play->due, xTaskGetTickCount())) {
        const TickType_t now = xTaskGetTickCount();
        /* Steps are timed from their planned start, so a slow write does not stretch the rhythm; after a longer
         * stall (a flash write, a stuck bus) the sound resumes late instead of firing the missed steps at once. */
        if (now - play->due > pdMS_TO_TICKS(SOUND_LATE_MS)) {
            play->due = now;
        }
        const bool on = play->next < play->count && play->next % 2 == 0;
        /* Once per sound: a read can wait out the driver's timeout, which would stretch the tone. */
        if (!on && !play->checked) {
            check_buzzer_on();
            play->checked = true;
        }
        if (esp_io_expander_set_level(s_ch32, CH32_BUZZER, on ? 1 : 0) != ESP_OK) {
            ESP_LOGW(TAG, "Buzzer write failed; sound stopped");
            play->active = false;
            silence->pending = true;
            silence->due = now;
            return;
        }
        if (play->next >= play->count) {
            play->active = false;
            return;
        }
        play->due += pdMS_TO_TICKS(play->steps[play->next]);
        play->next++;
    }
}

typedef enum {
    BATTERY_READ_OK,
    BATTERY_READ_FAILED,
    BATTERY_READ_DEFERRED, /* a request arrived mid-burst: the burst was dropped so it is served first */
} battery_read_t;

/* Reads a burst of ADC samples and the charger's status line, and keeps the reading. A failed read keeps the last
 * one, which goes stale after BATTERY_STALE_US. Logs the first reading, then each move of the level by
 * BATTERY_LOG_STEP and each change of charging or of the cell, to calibrate the curve. From the board task
 * (`in_task`), it waits between samples on the task's notification without clearing it, so a sound or a backlight
 * change asked meanwhile drops the burst instead of waiting for it. */
static battery_read_t read_battery(bool in_task)
{
    static bool failing;
    static uint8_t logged_percent;
    static bool logged_charging;
    static bool logged_cell;
    static lp_battery_spreads_t spreads;
    uint32_t sum = 0;
    uint16_t lowest = UINT16_MAX;
    uint16_t highest = 0;
    uint32_t charge_line = 1;
    esp_err_t err = ESP_OK;
    for (int i = 0; i < BATTERY_SAMPLES && err == ESP_OK; i++) {
        if (i > 0 && !in_task) {
            vTaskDelay(pdMS_TO_TICKS(BATTERY_SAMPLE_MS));
        } else if (i > 0 && xTaskNotifyWait(0, 0, NULL, pdMS_TO_TICKS(BATTERY_SAMPLE_MS)) == pdTRUE) {
            return BATTERY_READ_DEFERRED;
        }
        uint16_t sample = 0;
        err = custom_io_expander_get_adc(s_ch32, &sample);
        sum += sample;
        lowest = sample < lowest ? sample : lowest;
        highest = sample > highest ? sample : highest;
    }
    if (err == ESP_OK) {
        err = esp_io_expander_get_level(s_ch32, CH32_CHARGING, &charge_line);
    }
    if (err != ESP_OK) {
        if (!failing) {
            ESP_LOGW(TAG, "Battery read failed (%s)", esp_err_to_name(err));
        }
        failing = true;
        return BATTERY_READ_FAILED;
    }
    failing = false;
    const uint16_t raw = (uint16_t)((sum + BATTERY_SAMPLES / 2) / BATTERY_SAMPLES);
    const uint16_t spread = (uint16_t)(highest - lowest);
    lp_battery_spread_add(&spreads, spread);
    /* Only this task writes the reading, so the previous one can be read without the lock. */
    const bool first = !s_battery_read;
    const uint16_t mv = lp_battery_smooth(first ? 0 : s_battery.mv, lp_battery_mv(raw));
    const lp_board_battery_t now = {
        .raw = raw,
        .spread = spread,
        .mv = mv,
        .percent = lp_battery_percent(mv),
        .cell = lp_battery_cell_seen(&spreads),
        .charging = charge_line == 0,
        .usb = usb_serial_jtag_is_connected(),
    };
    const int64_t at_us = esp_timer_get_time();
    portENTER_CRITICAL(&s_battery_mux);
    s_battery = now;
    s_battery_at_us = at_us;
    s_battery_read = true;
    portEXIT_CRITICAL(&s_battery_mux);
    const int moved = (int)now.percent - (int)logged_percent;
    if (first || moved >= BATTERY_LOG_STEP || moved <= -BATTERY_LOG_STEP || now.charging != logged_charging ||
        now.cell != logged_cell) {
        ESP_LOGI(TAG, "Battery: %s, %u mV (raw %u, spread %u), %u %%%s%s", now.cell ? "cell" : "no cell",
                 (unsigned)now.mv, (unsigned)now.raw, (unsigned)now.spread, (unsigned)now.percent,
                 now.charging ? ", charging" : "", now.usb ? ", USB" : "");
        logged_percent = now.percent;
        logged_charging = now.charging;
        logged_cell = now.cell;
    }
    return BATTERY_READ_OK;
}

/* Writes the backlight and plays sounds: every CH32 write after boot happens here, so slow I2C never blocks the
 * caller. A sound's steps and both retries are timed by the notification wait, so each request is served
 * between the others' writes. */
static void board_task(void *arg)
{
    (void)arg;
    uint32_t percent = 0;
    retry_t backlight = {0};
    retry_t silence = {0};
    bool failing = false;
    sound_play_t play = {0};
    TickType_t battery_due = xTaskGetTickCount() + pdMS_TO_TICKS(BATTERY_READ_MS);
    uint32_t battery_wait_ms = BATTERY_READ_MS;
    for (;;) {
        TickType_t now = xTaskGetTickCount();
        /* Never in the middle of a sound: a read could stretch a step. */
        TickType_t wait = play.active ? portMAX_DELAY : until(battery_due, now);
        if (backlight.pending && until(backlight.due, now) < wait) {
            wait = until(backlight.due, now);
        }
        if (silence.pending && until(silence.due, now) < wait) {
            wait = until(silence.due, now);
        }
        if (play.active && until(play.due, now) < wait) {
            wait = until(play.due, now);
        }
        uint32_t bits = 0;
        xTaskNotifyWait(0, UINT32_MAX, &bits, wait);
        now = xTaskGetTickCount();
        if (bits & NOTIFY_RELEASE) {
            esp_err_t err = ESP_FAIL;
            for (int attempt = 0; attempt < RELEASE_ATTEMPTS && err != ESP_OK; attempt++) {
                if (attempt > 0) {
                    vTaskDelay(pdMS_TO_TICKS(RELEASE_RETRY_MS));
                }
                err = release_power();
            }
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "Could not let go of the power (%s)", esp_err_to_name(err));
            }
            atomic_store(&s_release, err == ESP_OK ? RELEASE_DONE : RELEASE_FAILED);
            /* Nothing more goes to the CH32: a sound or the backlight would undo the release. */
            for (;;) {
                vTaskDelay(portMAX_DELAY);
            }
        }
        if (bits & NOTIFY_BACKLIGHT) {
            percent = atomic_load(&s_backlight_percent);
            backlight.pending = true;
            backlight.due = now;
        }
        if (bits & NOTIFY_SOUND) {
            /* A new sound replaces the one playing; its first step switches the buzzer on at once and its last
             * one off. One with no steps only leaves the buzzer off. */
            play.count = lp_sound_steps((lp_sound_t)atomic_load(&s_sound), &play.steps);
            play.next = 0;
            play.due = now;
            play.active = play.count > 0;
            play.checked = false;
            silence.pending = !play.active;
            silence.due = now;
        }
        advance_sound(&play, &silence);
        if (silence.pending && reached(silence.due, xTaskGetTickCount())) {
            retry_done(&silence, buzzer_off_forced() == ESP_OK);
        }
        if (!play.active && reached(battery_due, xTaskGetTickCount())) {
            const battery_read_t read = read_battery(true);
            if (read == BATTERY_READ_DEFERRED) {
                /* The notification is still set: the next wait returns at once and serves it first. */
                battery_due = xTaskGetTickCount() + pdMS_TO_TICKS(BATTERY_SAMPLE_MS);
            } else {
                battery_wait_ms = read == BATTERY_READ_OK ? BATTERY_READ_MS
                                  : battery_wait_ms * 2 > BATTERY_BACKOFF_MAX_MS ? BATTERY_BACKOFF_MAX_MS
                                                                                 : battery_wait_ms * 2;
                battery_due = xTaskGetTickCount() + pdMS_TO_TICKS(battery_wait_ms);
            }
        }
        if (!backlight.pending || !reached(backlight.due, xTaskGetTickCount())) {
            continue;
        }
        const uint32_t duty = ((100 - percent) * CH32_PWM_MAX + 50) / 100;
        const esp_err_t err = custom_io_expander_set_pwm(s_ch32, (uint8_t)duty);
        retry_done(&backlight, err == ESP_OK);
        if (backlight.pending && !failing) {
            ESP_LOGW(TAG, "Backlight write failed (%s), retrying", esp_err_to_name(err));
        }
        failing = backlight.pending;
    }
}

esp_err_t lp_board_init(lp_board_t *board)
{
    ESP_RETURN_ON_FALSE(board != NULL, ESP_ERR_INVALID_ARG, TAG, "board is NULL");
    ESP_RETURN_ON_FALSE(s_i2c == NULL, ESP_ERR_INVALID_STATE, TAG, "board already started");
    ESP_RETURN_ON_ERROR(i2c_start(), TAG, "I2C bus");
    ESP_RETURN_ON_ERROR(ch32_start(), TAG, "CH32V003");
    /* Optional: without it the key reads as never pressed. */
    const esp_err_t key_err = power_key_start();
    s_key_ready = key_err == ESP_OK;
    if (!s_key_ready) {
        ESP_LOGW(TAG, "No power key (%s)", esp_err_to_name(key_err));
    }
    esp_lcd_panel_handle_t panel = NULL;
    ESP_RETURN_ON_ERROR(panel_start(&panel), TAG, "display");
    esp_lcd_touch_handle_t touch = touch_start();
    for (unsigned i = 0; i < BATTERY_BOOT_BURSTS; i++) {
        read_battery(false);
    }
    /* From here the board task reports CH32 failures itself, once per streak; the drivers would log every retry. */
    esp_log_level_set("custom_io", ESP_LOG_NONE);
    esp_log_level_set("io_expander", ESP_LOG_NONE);
    TaskHandle_t task = NULL;
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(board_task, "lp_board", BOARD_TASK_STACK, NULL, BOARD_TASK_PRIORITY,
                                                &task, BOARD_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "board task");
    s_task = task;
    *board = (lp_board_t){.panel = panel, .touch = touch, .i2c = s_i2c};
    return ESP_OK;
}

void lp_board_set_backlight(uint8_t percent)
{
    if (s_task == NULL) {
        return;
    }
    atomic_store(&s_backlight_percent, percent > 100 ? 100 : percent);
    xTaskNotify(s_task, NOTIFY_BACKLIGHT, eSetBits);
}

uint8_t lp_board_backlight(void)
{
    return (uint8_t)atomic_load(&s_backlight_percent);
}

bool lp_board_battery(lp_board_battery_t *out)
{
    if (out == NULL) {
        return false;
    }
    portENTER_CRITICAL(&s_battery_mux);
    const bool read = s_battery_read;
    const lp_board_battery_t battery = s_battery;
    const int64_t at_us = s_battery_at_us;
    portEXIT_CRITICAL(&s_battery_mux);
    if (!read || esp_timer_get_time() - at_us > BATTERY_STALE_US) {
        return false;
    }
    *out = battery;
    return true;
}

bool lp_board_read_battery(lp_battery_t *battery)
{
    lp_board_battery_t read;
    if (battery == NULL || !lp_board_battery(&read)) {
        return false;
    }
    *battery = (lp_battery_t){
        .present = read.cell && read.mv >= BATTERY_PRESENT_MIN_MV && read.mv <= BATTERY_PRESENT_MAX_MV,
        .external_power = read.charging || read.usb,
        .percent = read.percent,
    };
    return true;
}

bool lp_board_power_key(void)
{
    return s_key_ready && gpio_get_level(POWER_KEY) == 0;
}

bool lp_board_release_power(void)
{
    if (s_task == NULL) {
        return false;
    }
    xTaskNotify(s_task, NOTIFY_RELEASE, eSetBits);
    for (int waited = 0; waited < RELEASE_WAIT_MS && atomic_load(&s_release) == RELEASE_PENDING;
         waited += RELEASE_STEP_MS) {
        vTaskDelay(pdMS_TO_TICKS(RELEASE_STEP_MS));
    }
    return atomic_load(&s_release) == RELEASE_DONE;
}

void lp_board_sleep_until_key(void)
{
    const esp_err_t err = s_key_ready ? esp_sleep_enable_ext0_wakeup(POWER_KEY, 0) : ESP_ERR_INVALID_STATE;
    if (err != ESP_OK) {
        /* Asleep with no way to wake but unplugging: start again instead. */
        ESP_LOGW(TAG, "No wake by the power key (%s): restarting", esp_err_to_name(err));
        esp_restart();
    }
    esp_deep_sleep_start();
}

void lp_board_play_sound(lp_sound_t sound)
{
    if (s_task == NULL || (unsigned)sound >= LP_SOUND_COUNT) {
        return;
    }
    atomic_store(&s_sound, (unsigned)sound);
    xTaskNotify(s_task, NOTIFY_SOUND, eSetBits);
}
