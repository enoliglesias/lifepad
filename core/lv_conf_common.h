/* LVGL options shared by the simulator (sim/lv_conf.h) and the firmware (firmware/main/lv_conf.h), so the screens
 * lay out and draw the same on both. Every option the UI depends on is stated here, even where it matches LVGL's
 * default: on ESP-IDF an option missing from lv_conf.h takes its value from the lvgl component's Kconfig instead. */
#ifndef LP_LV_CONF_COMMON_H
#define LP_LV_CONF_COMMON_H

#define LV_COLOR_DEPTH 16
/* The redraw and input period, and the DPI LVGL scales its default theme with. */
#define LV_DEF_REFR_PERIOD 33
#define LV_DPI_DEF 130

/* LVGL's own allocator, over the pool each build sizes with LV_MEM_SIZE. */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_STRING LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_BUILTIN
#define LV_USE_ASSERT_MALLOC 1
/* Off: it checks every object pointer against the whole tree, and the language switch touches every label. */
#define LV_USE_ASSERT_OBJ 0

/* One task runs LVGL; the firmware's port guards it with its own lock. */
#define LV_USE_OS LV_OS_NONE

#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_COMPLEX 1
#define LV_DRAW_SW_SUPPORT_RGB565 1
#define LV_DRAW_SW_SUPPORT_ARGB8888 1
#define LV_DRAW_SW_SUPPORT_A8 1
/* The UI draws about ten different corner radii; the default cache holds 4. */
#define LV_DRAW_SW_CIRCLE_CACHE_SIZE 12

/* Built-in sizes used for captions, LV_SYMBOL_* glyphs and as fallbacks of the generated fonts. */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14
/* The generated fonts (core/assets/) are plain, uncompressed lv_font_fmt_txt. */
#define LV_USE_FONT_COMPRESSED 0
#define LV_FONT_FMT_TXT_LARGE 0
#define LV_TXT_ENC LV_TXT_ENC_UTF8

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 0
#define LV_USE_FLEX 1

#define LV_USE_LABEL 1
#define LV_USE_IMAGE 1
#define LV_USE_BAR 1
#define LV_USE_SLIDER 1
#define LV_USE_SWITCH 1
#define LV_USE_BUTTONMATRIX 1
/* The Wi-Fi screen's QR codes, drawn on a canvas. */
#define LV_USE_CANVAS 1
#define LV_USE_QRCODE 1

#endif
