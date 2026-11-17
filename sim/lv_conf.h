/* Minimal LVGL config for the desktop simulator; anything unset falls back to LVGL's defaults. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

/* Must hold the full-screen SDL draw buffer (480x480x2 B) plus widgets. */
#define LV_MEM_SIZE (2 * 1024 * 1024)

#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_48 1

#define LV_USE_SDL 1
/* SDL2 is built from source here, so its header is <SDL.h>, not <SDL2/SDL.h>. */
#define LV_SDL_INCLUDE_PATH <SDL.h>

#endif
