/* Minimal LVGL config for the desktop simulator; anything unset falls back to LVGL's defaults. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

/* LVGL's own pool: every screen (built at startup) plus the layers of rotated and scaled objects,
 * which in the SDL driver's full-frame (direct) mode can need almost 1 MB at once. The SDL frame
 * buffer itself is allocated outside the pool. */
#define LV_MEM_SIZE (2 * 1024 * 1024)

/* The UI draws about ten different corner radii; the default cache holds 4. */
#define LV_DRAW_SW_CIRCLE_CACHE_SIZE 12

/* Built-in sizes used for captions, LV_SYMBOL_* glyphs and as fallbacks of the generated fonts. */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_28 1

#define LV_USE_SDL 1
/* SDL2 is built from source here, so its header is <SDL.h>, not <SDL2/SDL.h>. */
#define LV_SDL_INCLUDE_PATH <SDL.h>

#endif
