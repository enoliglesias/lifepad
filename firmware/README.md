# Firmware

ESP-IDF project for the Waveshare ESP32-S3-Touch-LCD-4. Empty until the board arrives.

Plan: start from the vendor demo for the board (RGB panel, touch, backlight), then replace its UI with a call to `lp_ui_create()` from `core/`, so the simulator and the firmware share the same screens.

## Notes for the port

Collected from the review of the simulator build; measure on the board before relying on the numbers.

### LVGL configuration

- Move the options both builds need into a shared `lv_conf_common.h`, included by `sim/lv_conf.h` and the firmware's `lv_conf.h` (keep `LV_USE_SDL` out of it): `LV_COLOR_DEPTH 16`, Montserrat 12/14/16/18/28, `LV_FONT_DEFAULT &lv_font_montserrat_14`, `LV_TXT_ENC_UTF8`, `LV_USE_THEME_DEFAULT 1` (light), `LV_USE_FLEX 1`, the label/image/slider/switch widgets, `LV_DRAW_SW_COMPLEX 1`, `LV_DRAW_SW_SUPPORT_A8`/`ARGB8888`/`RGB565`, `LV_USE_FONT_COMPRESSED 0`, `LV_FONT_FMT_TXT_LARGE 0`, `LV_DRAW_SW_CIRCLE_CACHE_SIZE 12`, `LV_USE_ASSERT_MALLOC 1`.
- Prefer an `lv_conf.h` over the component's Kconfig: with Kconfig, every option missing from `sdkconfig` becomes 0.
- Then give the simulator exactly the firmware's `LV_MEM_SIZE`, so running out of LVGL memory shows up on the PC first.

### Memory and render mode

- Every screen is built at startup: about 1,100 objects, roughly 200 KB of the LVGL pool with 32-bit pointers (309 KB measured on x64).
- Rotated and scaled objects (flipped panels, rotated sheets, dice, coin) are drawn through ARGB8888 layers allocated whole from the pool, sized by the dirty area. Measured peaks: up to about 120 KB extra in partial mode with 48-row buffers, up to about 880 KB contiguous in direct (full-frame) mode.
- Suggested start: partial render mode with two internal-RAM strips of 480x40 px, and the builtin TLSF pool (about 1 MB) allocated once in PSRAM (`LV_MEM_POOL_ALLOC` with `heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`, `LV_MEM_POOL_EXPAND_SIZE 0`). Direct mode with two PSRAM framebuffers (to avoid tearing) needs 2 MB or more of pool. Watch `free_biggest_size` in `lv_mem_monitor`, not only free bytes.
- Enable XIP from PSRAM (`CONFIG_SPIRAM_XIP_FROM_PSRAM`) so NVS writes do not stall the RGB panel; use `LV_DRAW_BUF_ALIGN 64` if LVGL draws into PSRAM framebuffers.

### Performance to measure

- Turn on `LV_USE_SYSMON` with the performance monitor and time taps and holds on the flipped 2-player half: every press redraws a zone-sized area through the 180 degree transform. If it is too slow, rotate only the leaf objects (labels, pills, chips, overlay content) and mirror their positions; zones, seams, frame and glyph bars are symmetric and need no transform.
- The dice scale an A8 image on every redraw; pre-generating the five die sizes in `tools/gen_icons.py` would remove that.

### Board integration

- Backlight: check on the Waveshare wiki whether it is a PWM GPIO (LEDC, fine to call directly) or a line on an I2C expander (then queue the write: `set_backlight` is called from LVGL context, often while the slider moves, and must not block). If it is on/off only, the brightness slider and dimming need a capability flag.
- Sleep only sets the backlight to 0; consider also lowering the LVGL loop rate.
- Touch: debounce releases in the read callback (for example two consecutive "no touch" samples), or one bounce becomes two taps on a life zone. A noisy controller would also keep the screen awake.
- Create the touch input device before `lp_ui_create` (it sets the long-press time on existing devices only), and call `lp_ui_create` holding the LVGL port lock. Never read `lp_game_t` or `lp_settings_t` from another task without that lock.
- Seed with the hardware RNG (`esp_fill_random` inside `bootloader_random_enable()`/`disable()` at boot).
- Tick from `esp_timer_get_time() / 1000`; in the LVGL task delay at least one tick per loop so the idle task can feed the watchdog (a frame with large layers can exceed 100 ms).
- Persist settings and the game in NVS with a debounced save, triggered from LVGL context (for example a `state_changed` hook in `lp_ui_platform_t`).
