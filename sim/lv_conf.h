/* Minimal LVGL config for the desktop simulator; anything unset falls back to LVGL's defaults. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

/* LVGL's own pool, as planned for the board: every screen (built at startup) plus the layers of rotated and
 * scaled objects, drawn in strips. Measured on a 32-bit build: about 440 KB after startup and 660 KB at the
 * peak (the coin flip), so running out shows up here first. The same objects take about 1.6 times as much
 * with 64-bit pointers, so a 64-bit build gets a pool 1.6 times larger. The SDL driver allocates its draw
 * buffers outside the pool. */
#if defined(_WIN64) || defined(__LP64__)
#define LV_MEM_SIZE (1638 * 1024)
#else
#define LV_MEM_SIZE (1024 * 1024)
#endif

/* The UI draws about ten different corner radii; the default cache holds 4. */
#define LV_DRAW_SW_CIRCLE_CACHE_SIZE 12

/* Built-in sizes used for captions, LV_SYMBOL_* glyphs and as fallbacks of the generated fonts. */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_28 1

#define LV_USE_SDL 1
/* Partial rendering in small strips (the driver's 32 KB buffers), like the board's 480x40 strips: it bounds the
 * layers of rotated objects to a strip, where the full-frame mode needs almost 1 MB at once. */
#define LV_SDL_RENDER_MODE LV_DISPLAY_RENDER_MODE_PARTIAL
/* SDL2 is built from source here, so its header is <SDL.h>, not <SDL2/SDL.h>. */
#define LV_SDL_INCLUDE_PATH <SDL.h>

#endif
