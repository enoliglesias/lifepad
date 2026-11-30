#include "display.h"

#include <stdatomic.h>

#include <stdbool.h>

#include "esp_check.h"
#include "esp_lvgl_port.h"
#include "lifepad/ui.h"
#include "lvgl.h"

static const char *TAG = "display";

#define LVGL_TASK_PRIORITY 4
#define LVGL_TASK_STACK (12 * 1024)
#define LVGL_TASK_CORE 1
/* One strip of this many lines: partial mode bounds the layers of rotated objects to a strip. The RGB driver copies a
 * strip into the frame buffer before LVGL draws the next, so a second strip would never be in use. */
#define DRAW_LINES 40
/* LVGL 9.2 reads one point per input device, so each finger the controller tracks gets its own pointer. */
#define FINGERS CONFIG_ESP_LCD_TOUCH_MAX_POINTS
/* A pointer releases only after this many samples in a row without its finger, so a one-sample bounce does not
 * turn one press into two taps. */
#define RELEASE_SAMPLES 2
/* The GT911 gives a lifted finger's id to the next finger down: a point farther than this per sample from the
 * pointer with its id is a new finger, not the same one moving. */
#define JUMP_PX 120

typedef struct {
    lv_indev_t *indev;
    int32_t x;
    int32_t y;
    uint8_t track;  /* the controller's id for the finger, while pressed */
    bool pressed;
    bool seen;      /* the finger was in the last sample */
    bool cut;       /* released in this sample for a new finger with its id: not free until LVGL reads the release */
    uint8_t misses; /* samples in a row without the finger while pressed */
} finger_t;

static esp_lcd_touch_handle_t s_touch;
static finger_t s_fingers[FINGERS];
static bool s_started;
static atomic_uint s_frames;

static void on_render_ready(lv_event_t *e)
{
    (void)e;
    atomic_fetch_add(&s_frames, 1);
}

uint32_t lp_display_frames(void)
{
    return atomic_load(&s_frames);
}

static int32_t clamp_coord(int32_t value, int32_t size)
{
    return value < 0 ? 0 : value >= size ? size - 1 : value;
}

static bool near(const finger_t *finger, const esp_lcd_touch_point_data_t *point)
{
    const int32_t reach = JUMP_PX * (finger->misses + 1);
    const int32_t dx = clamp_coord(point->x, LP_SCREEN_W) - finger->x;
    const int32_t dy = clamp_coord(point->y, LP_SCREEN_H) - finger->y;
    return dx >= -reach && dx <= reach && dy >= -reach && dy <= reach;
}

static void place(finger_t *finger, const esp_lcd_touch_point_data_t *point)
{
    finger->x = clamp_coord(point->x, LP_SCREEN_W);
    finger->y = clamp_coord(point->y, LP_SCREEN_H);
    finger->track = point->track_id;
    finger->pressed = true;
    finger->seen = true;
    finger->misses = 0;
}

/* Reads the controller once, gives each finger its pointer (the one it had, by track id and distance, or a free one)
 * and has LVGL read every pointer. A failed read counts as a sample with no fingers, so a bus error cannot leave a press
 * stuck. */
static void touch_poll(lv_timer_t *timer)
{
    (void)timer;
    esp_lcd_touch_point_data_t points[FINGERS] = {0};
    uint8_t count = 0;
    if (esp_lcd_touch_read_data(s_touch) != ESP_OK || esp_lcd_touch_get_data(s_touch, points, &count, FINGERS) != ESP_OK) {
        count = 0;
    }
    bool placed[FINGERS] = {false};
    for (int f = 0; f < FINGERS; ++f) {
        s_fingers[f].seen = false;
        s_fingers[f].cut = false;
    }
    for (uint8_t i = 0; i < count; ++i) {
        for (int f = 0; f < FINGERS && !placed[i]; ++f) {
            finger_t *finger = &s_fingers[f];
            if (!finger->pressed || finger->seen || finger->track != points[i].track_id) {
                continue;
            }
            if (near(finger, &points[i])) {
                place(finger, &points[i]);
                placed[i] = true;
            } else {
                finger->pressed = false;
                finger->cut = true;
            }
        }
    }
    for (uint8_t i = 0; i < count; ++i) {
        for (int f = 0; f < FINGERS && !placed[i]; ++f) {
            if (!s_fingers[f].pressed && !s_fingers[f].cut) {
                place(&s_fingers[f], &points[i]);
                placed[i] = true;
            }
        }
    }
    for (int f = 0; f < FINGERS; ++f) {
        finger_t *finger = &s_fingers[f];
        if (finger->pressed && !finger->seen && ++finger->misses >= RELEASE_SAMPLES) {
            finger->pressed = false;
        }
        lv_indev_read(finger->indev);
    }
}

static void pointer_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    const finger_t *finger = lv_indev_get_user_data(indev);
    data->point.x = finger->x;
    data->point.y = finger->y;
    data->state = finger->pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* Called holding the LVGL lock. The pointers are in event mode: touch_poll reads them, after one controller read. */
static esp_err_t add_pointers(lv_display_t *display)
{
    for (int f = 0; f < FINGERS; ++f) {
        lv_indev_t *pointer = lv_indev_create();
        ESP_RETURN_ON_FALSE(pointer != NULL, ESP_ERR_NO_MEM, TAG, "touch pointer");
        lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(pointer, pointer_read);
        lv_indev_set_user_data(pointer, &s_fingers[f]);
        lv_indev_set_display(pointer, display);
        lv_indev_set_mode(pointer, LV_INDEV_MODE_EVENT);
        s_fingers[f].indev = pointer;
    }
    ESP_RETURN_ON_FALSE(lv_timer_create(touch_poll, LV_DEF_REFR_PERIOD, NULL) != NULL, ESP_ERR_NO_MEM, TAG, "touch timer");
    return ESP_OK;
}

esp_err_t lp_display_start(const lp_board_t *board)
{
    ESP_RETURN_ON_FALSE(board != NULL && board->panel != NULL, ESP_ERR_INVALID_ARG, TAG, "no panel");
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "display already started");

    lvgl_port_cfg_t port_config = ESP_LVGL_PORT_INIT_CONFIG();
    port_config.task_priority = LVGL_TASK_PRIORITY;
    port_config.task_stack = LVGL_TASK_STACK;
    port_config.task_affinity = LVGL_TASK_CORE;
    ESP_RETURN_ON_ERROR(lvgl_port_init(&port_config), TAG, "LVGL port");
    s_started = true;

    /* The draw strip is DMA-capable only to keep it in internal RAM: the RGB driver copies it into the frame buffer
     * with the CPU. */
    const lvgl_port_display_cfg_t display_config = {
        .panel_handle = board->panel,
        .buffer_size = LP_SCREEN_W * DRAW_LINES,
        .hres = LP_SCREEN_W,
        .vres = LP_SCREEN_H,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags.buff_dma = 1,
    };
    const lvgl_port_display_rgb_cfg_t rgb_config = {.flags.bb_mode = 1};
    lv_display_t *display = lvgl_port_add_disp_rgb(&display_config, &rgb_config);
    ESP_RETURN_ON_FALSE(display != NULL, ESP_FAIL, TAG, "LVGL display");
    ESP_RETURN_ON_FALSE(lvgl_port_lock(0), ESP_FAIL, TAG, "LVGL lock");
    lv_display_add_event_cb(display, on_render_ready, LV_EVENT_RENDER_READY, NULL);
    lvgl_port_unlock();

    if (board->touch == NULL) {
        return ESP_OK;
    }
    s_touch = board->touch;
    ESP_RETURN_ON_FALSE(lvgl_port_lock(0), ESP_FAIL, TAG, "LVGL lock");
    const esp_err_t err = add_pointers(display);
    lvgl_port_unlock();
    return err;
}
