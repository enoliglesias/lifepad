/* Generated fonts and icons (see tools/gen_fonts.py and tools/gen_icons.py). */
#ifndef LIFEPAD_ASSETS_H
#define LIFEPAD_ASSETS_H

#include "lvgl.h"

/* Montserrat ExtraBold: life totals (digits and '-' only, tight line box), titles and values. */
extern const lv_font_t lp_font_life_84;
extern const lv_font_t lp_font_life_104;
extern const lv_font_t lp_font_life_120;
extern const lv_font_t lp_font_title_34;
/* Writable: lpui_theme_init sets their built-in fallback for LV_SYMBOL_* at startup. */
extern lv_font_t lp_font_value_28;

/* Montserrat Bold for labels; writable for the same reason as lp_font_value_28. */
extern lv_font_t lp_font_bold_14;
extern lv_font_t lp_font_bold_16;
extern lv_font_t lp_font_bold_18;

/* A8 masks, colored with the image_recolor style. */
extern const lv_image_dsc_t lp_icon_crown_14;
extern const lv_image_dsc_t lp_icon_crown_16;
extern const lv_image_dsc_t lp_icon_crown_24;
extern const lv_image_dsc_t lp_icon_crown_48;
extern const lv_image_dsc_t lp_icon_drop_14;
extern const lv_image_dsc_t lp_icon_drop_18;
extern const lv_image_dsc_t lp_icon_dice_24;
extern const lv_image_dsc_t lp_icon_coin_24;
extern const lv_image_dsc_t lp_icon_flag_24;
extern const lv_image_dsc_t lp_icon_trophy_24;
extern const lv_image_dsc_t lp_icon_trophy_56;
extern const lv_image_dsc_t lp_icon_trophy_64;
extern const lv_image_dsc_t lp_icon_summary_24;
extern const lv_image_dsc_t lp_icon_drain_24;
extern const lv_image_dsc_t lp_icon_history_24;

/* Dice shapes, 110x110. */
extern const lv_image_dsc_t lp_die_d4;
extern const lv_image_dsc_t lp_die_d6;
extern const lv_image_dsc_t lp_die_d8;
extern const lv_image_dsc_t lp_die_d10;
extern const lv_image_dsc_t lp_die_d12;
extern const lv_image_dsc_t lp_die_d20;

#endif
