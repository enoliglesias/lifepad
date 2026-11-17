/* Desktop simulator: runs the same UI as the firmware in an SDL window, mouse acting as touch. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <time.h>

#include "lifepad/ui.h"
#include "lvgl.h"

static lv_obj_t *s_backlight;

/* The SDL window has no backlight, so a black overlay that ignores touches stands in for it. */
static void set_backlight(uint8_t percent)
{
    const uint32_t clamped = percent > 100 ? 100 : percent;
    lv_obj_set_style_bg_opa(s_backlight, (lv_opa_t)((100 - clamped) * 230 / 100), 0);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(SDL_GetTicks);

    lv_display_t *display = lv_sdl_window_create(LP_SCREEN_W, LP_SCREEN_H);
    if (display == NULL) {
        SDL_Log("Could not create the SDL window: %s", SDL_GetError());
        return 1;
    }
    lv_sdl_mouse_create();

    s_backlight = lv_obj_create(lv_layer_sys());
    lv_obj_remove_style_all(s_backlight);
    lv_obj_set_size(s_backlight, LP_SCREEN_W, LP_SCREEN_H);
    lv_obj_set_style_bg_color(s_backlight, lv_color_black(), 0);
    lv_obj_remove_flag(s_backlight, LV_OBJ_FLAG_CLICKABLE);

    static lp_game_t game;
    static lp_settings_t settings;
    static const lp_ui_platform_t platform = {.set_backlight = set_backlight};
    lp_settings_defaults(&settings);
    if (!lp_ui_create(&game, &settings, &platform, (uint32_t)time(NULL) ^ SDL_GetTicks())) {
        SDL_Log("Could not build the UI");
        return 1;
    }

    for (;;) {
        const uint32_t wait_ms = lv_timer_handler();
        SDL_Delay(wait_ms);
    }
}
