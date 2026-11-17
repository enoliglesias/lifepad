/* Desktop simulator: runs the same UI as the firmware in an SDL window, mouse acting as touch. */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include "lifepad/ui.h"
#include "lvgl.h"

#define COMMANDER_STARTING_LIFE 40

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

    static lp_game_t game;
    lp_game_init(&game, 2, COMMANDER_STARTING_LIFE);
    lp_ui_create(&game);

    for (;;) {
        const uint32_t wait_ms = lv_timer_handler();
        SDL_Delay(wait_ms);
    }
}
