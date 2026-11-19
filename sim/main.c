/* Desktop simulator: runs the same UI as the firmware in an SDL window, mouse acting as touch. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "lifepad/ui.h"
#include "lvgl.h"

/* The saved game and settings, in the working directory: the repository root when launched with
 * scripts/sim.ps1 (ignored by git). Delete the file to start from the defaults. */
#define SAVE_FILE "lifepad.sav"
#define SAVE_TEMP "lifepad.sav.tmp"

static lv_obj_t *s_backlight;

/* The SDL window has no backlight, so a black overlay that ignores touches stands in for it. */
static void set_backlight(uint8_t percent)
{
    const uint32_t clamped = percent > 100 ? 100 : percent;
    lv_obj_set_style_bg_opa(s_backlight, (lv_opa_t)((100 - clamped) * 230 / 100), 0);
}

static bool load_state(lp_save_t *save)
{
    SDL_RWops *file = SDL_RWFromFile(SAVE_FILE, "rb");
    if (file == NULL) {
        return false;
    }
    /* A file of another size comes from a build with a different layout. */
    const Sint64 size = SDL_RWsize(file);
    const size_t read = size == (Sint64)sizeof *save ? SDL_RWread(file, save, sizeof *save, 1) : 0;
    SDL_RWclose(file);
    return read == 1;
}

/* Replaces `to` with `from` in one step, so the old save stays until the new one is complete. */
static bool replace_file(const char *from, const char *to)
{
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(from, to) == 0;
#endif
}

/* Written to a temporary file first, so a crash mid-write never leaves a half-written save. */
static bool save_state(const lp_save_t *save)
{
    SDL_RWops *file = SDL_RWFromFile(SAVE_TEMP, "wb");
    if (file == NULL) {
        SDL_Log("Could not write %s: %s", SAVE_TEMP, SDL_GetError());
        return false;
    }
    const size_t written = SDL_RWwrite(file, save, sizeof *save, 1);
    if (SDL_RWclose(file) != 0 || written != 1) {
        SDL_Log("Could not write %s", SAVE_TEMP);
        remove(SAVE_TEMP);
        return false;
    }
    if (!replace_file(SAVE_TEMP, SAVE_FILE)) {
        SDL_Log("Could not replace %s", SAVE_FILE);
        return false;
    }
    return true;
}

/* The computer's own battery, if it has one. LIFEPAD_BATTERY replaces it to show any state: a whole percent
 * from 0 to 100 with a trailing "+" for external power ("12", "47+"; a leading sign, as in "+47", is just
 * the number's sign), or anything else (such as "none") for no battery. */
static bool read_battery(lp_battery_t *battery)
{
    const char *forced = SDL_getenv("LIFEPAD_BATTERY");
    if (forced != NULL) {
        char *end = NULL;
        const long percent = strtol(forced, &end, 10);
        if (end == forced || percent < 0 || percent > 100 || (*end != '\0' && strcmp(end, "+") != 0)) {
            return false;
        }
        *battery = (lp_battery_t){.present = true, .external_power = *end == '+', .percent = (uint8_t)percent};
        return true;
    }
    int percent = -1;
    const SDL_PowerState state = SDL_GetPowerInfo(NULL, &percent);
    const bool known = state == SDL_POWERSTATE_ON_BATTERY || state == SDL_POWERSTATE_CHARGING || state == SDL_POWERSTATE_CHARGED;
    if (!known || percent < 0 || percent > 100) {
        return false;
    }
    *battery = (lp_battery_t){.present = true, .external_power = state != SDL_POWERSTATE_ON_BATTERY, .percent = (uint8_t)percent};
    return true;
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
    static const lp_ui_platform_t platform = {
        .set_backlight = set_backlight,
        .load = load_state,
        .save = save_state,
        .read_battery = read_battery,
    };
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
