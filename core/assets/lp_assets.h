/* Generated fonts and icons (see tools/gen_fonts.py and tools/gen_icons.py). */
#ifndef LIFEPAD_ASSETS_H
#define LIFEPAD_ASSETS_H

#include "lvgl.h"

/* Montserrat ExtraBold: life totals (digits and '-' only, tight line box), titles and values. */
extern const lv_font_t lp_font_life_84;
extern const lv_font_t lp_font_life_104;
extern const lv_font_t lp_font_life_120;
extern const lv_font_t lp_font_title_34;
/* The boot screen's wordmark: only the letters of "Lifepad". */
extern const lv_font_t lp_font_wordmark_46;
/* Writable: lpui_theme_init sets their built-in fallback for LV_SYMBOL_* at startup. */
extern lv_font_t lp_font_value_28;

/* Montserrat Bold for labels; writable for the same reason as lp_font_value_28. */
extern lv_font_t lp_font_bold_14;
extern lv_font_t lp_font_bold_16;
extern lv_font_t lp_font_bold_18;
/* Montserrat Medium 12 for captions, the built-in's weight with the Spanish letters; writable like the above. */
extern lv_font_t lp_font_caption_12;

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
extern const lv_image_dsc_t lp_icon_keypad_24;
extern const lv_image_dsc_t lp_icon_swap_24;
extern const lv_image_dsc_t lp_icon_swap_14;
extern const lv_image_dsc_t lp_icon_bell_24;
extern const lv_image_dsc_t lp_icon_bell_14;
extern const lv_image_dsc_t lp_icon_extra_turn_24;
extern const lv_image_dsc_t lp_icon_extra_turn_14;
extern const lv_image_dsc_t lp_icon_take_back_14;
/* The main menu's Go to button and the pages it lists. */
extern const lv_image_dsc_t lp_icon_play_24;
extern const lv_image_dsc_t lp_icon_layout_24;
extern const lv_image_dsc_t lp_icon_gear_24;
extern const lv_image_dsc_t lp_icon_pages_22;
extern const lv_image_dsc_t lp_icon_info_22;
/* Battery outline and nub (26x14; the UI draws the fill), a charging bolt (10x14), the battery empty card's battery
 * with its sliver of fill (78x42) and the power symbol (40x40). */
extern const lv_image_dsc_t lp_icon_battery_26;
extern const lv_image_dsc_t lp_icon_bolt_14;
extern const lv_image_dsc_t lp_icon_battery_empty_78;
extern const lv_image_dsc_t lp_icon_power_40;

/* Coin parts: the ring of beads (180x180) and the black and white mana symbols (Mana font, SIL OFL
 * 1.1; the symbols are (c) Wizards of the Coast). */
extern const lv_image_dsc_t lp_coin_beads;
extern const lv_image_dsc_t lp_mana_b_88;
extern const lv_image_dsc_t lp_mana_w_88;
extern const lv_image_dsc_t lp_mana_b_16;
extern const lv_image_dsc_t lp_mana_w_16;

/* Gold outline masks of the dice, 110x116, drawn behind a die on a maximum roll. */
extern const lv_image_dsc_t lp_die_d4_outline;
extern const lv_image_dsc_t lp_die_d6_outline;
extern const lv_image_dsc_t lp_die_d8_outline;
extern const lv_image_dsc_t lp_die_d10_outline;
extern const lv_image_dsc_t lp_die_d12_outline;
extern const lv_image_dsc_t lp_die_d20_outline;

/* ARGB8888, in their own colors (no recolor): dice with their shadow, 110x116, and 26x27 for the
 * die type chips. */
extern const lv_image_dsc_t lp_die_d4;
extern const lv_image_dsc_t lp_die_d6;
extern const lv_image_dsc_t lp_die_d8;
extern const lv_image_dsc_t lp_die_d10;
extern const lv_image_dsc_t lp_die_d12;
extern const lv_image_dsc_t lp_die_d20;
extern const lv_image_dsc_t lp_die_mini_d4;
extern const lv_image_dsc_t lp_die_mini_d6;
extern const lv_image_dsc_t lp_die_mini_d8;
extern const lv_image_dsc_t lp_die_mini_d10;
extern const lv_image_dsc_t lp_die_mini_d12;
extern const lv_image_dsc_t lp_die_mini_d20;
/* The logo, 16, 64 and 150 px square. */
extern const lv_image_dsc_t lp_logo_16;
extern const lv_image_dsc_t lp_logo_64;
extern const lv_image_dsc_t lp_logo_150;

#endif
