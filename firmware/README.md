# Firmware

ESP-IDF project for the Waveshare ESP32-S3-Touch-LCD-4. Empty until the board arrives.

Board reference: the [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-4) (pinout, I2C devices and the TCA9554 expander, the SW6106 charger, schematics for each board version, ESP-IDF and Arduino demos, FAQ). Check which version the board is (printed on it, except V1) and use its schematic.

Plan: start from the vendor demo for the board (RGB panel, touch, backlight), then replace its UI with a call to `lp_ui_create()` from `core/`, so the simulator and the firmware share the same screens.

## Notes for the port

Collected from the review of the simulator build; measure on the board before relying on the numbers.

### LVGL configuration

- Move the options both builds need into a shared `lv_conf_common.h`, included by `sim/lv_conf.h` and the firmware's `lv_conf.h` (keep `LV_USE_SDL` out of it): `LV_COLOR_DEPTH 16`, Montserrat 12/14/16/18/28, `LV_FONT_DEFAULT &lv_font_montserrat_14`, `LV_TXT_ENC_UTF8`, `LV_USE_THEME_DEFAULT 1` (light), `LV_USE_FLEX 1`, the label/image/slider/switch/buttonmatrix widgets, `LV_DRAW_SW_COMPLEX 1`, `LV_DRAW_SW_SUPPORT_A8`/`ARGB8888`/`RGB565`, `LV_USE_FONT_COMPRESSED 0`, `LV_FONT_FMT_TXT_LARGE 0`, `LV_DRAW_SW_CIRCLE_CACHE_SIZE 12`, `LV_USE_ASSERT_MALLOC 1`.
- Prefer an `lv_conf.h` over the component's Kconfig: with Kconfig, every option missing from `sdkconfig` becomes 0.
- The simulator already renders in partial mode with the planned pool (`sim/lv_conf.h`: 1 MB in a 32-bit build, 1.6 MB in a 64-bit one, since the same objects take about 1.6 times as much there), so running out of LVGL memory shows up on the PC first. Keep the firmware's `LV_MEM_SIZE` and the simulator's in step.

### Memory and render mode

- Every screen is built at startup: about 3,200 objects. Measured with `lv_mem_monitor` on a 32-bit simulator build in partial mode (the board's pointer size and render mode): about 440 KB of the LVGL pool right after `lp_ui_create` (700 KB on x64), and the largest free block stays close to the total free, so the pool does not fragment. Measure again on the board.
- Rotated and scaled objects (flipped panels, rotated sheets, dice, coin) are drawn through ARGB8888 layers allocated from the pool, sized by the area drawn. In partial mode with small strips the peaks measured over a 4-player table, the History sheet full and turned, flipped sheets, the flipped 2-player half, the dice and the coin were about 660 KB in all (the coin flip, about 220 KB above the screens; a 4-player table about 90 KB), so a 1 MB pool keeps about 360 KB spare. Direct (full-frame) mode needs up to about 880 KB contiguous for layers instead.
- Suggested start: partial render mode with two internal-RAM strips of 480x40 px, and the builtin TLSF pool (about 1 MB) allocated once in PSRAM (`LV_MEM_POOL_ALLOC` with `heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`, `LV_MEM_POOL_EXPAND_SIZE 0`). Direct mode with two PSRAM framebuffers (to avoid tearing) needs 2 MB or more of pool. Watch `free_biggest_size` in `lv_mem_monitor`, not only free bytes.
- Keep the RGB panel stable during flash writes: `CONFIG_SPIRAM_XIP_FROM_PSRAM` (the cache stays usable while flash is written), `CONFIG_LCD_RGB_ISR_IRAM_SAFE`, and bounce buffers (for example 2 x 10-20 lines of 480 px in internal RAM); optionally re-sync on VSYNC with `esp_lcd_rgb_panel_restart`. This does not make a write non-blocking for the task that does it. Check it with a stress test that saves every 100 ms while the flipped panels and the dice animate, watching for drift and tearing. Use `LV_DRAW_BUF_ALIGN 64` if LVGL draws into PSRAM framebuffers.

### Performance to measure

- Turn on `LV_USE_SYSMON` with the performance monitor and time taps and holds on the flipped 2-player half: every press redraws a zone-sized area through the 180 degree transform. If it is too slow, rotate only the leaf objects (labels, pills, chips, overlay content) and mirror their positions; zones, seams, frame and glyph bars are symmetric and need no transform.
- Each tap on a rotate button (game menu, summary, History, Drain) redraws the whole 432 or 456 px sheet through a transform layer: include them in the measurements, the History sheet with a full, scrolled list.
- The dice scale an ARGB8888 image (and an A8 outline) on every redraw; pre-generating the five die sizes in `tools/gen_icons.py` would remove that.

### Board integration

- Backlight: check on the Waveshare wiki whether it is a PWM GPIO (LEDC, fine to call directly) or a line on an I2C expander (then queue the write: `set_backlight` is called from LVGL context, often while the slider moves, and must not block). If it is on/off only, the brightness slider and dimming need a capability flag.
- Sleep only sets the backlight to 0; consider also lowering the LVGL loop rate.
- Touch: debounce releases in the read callback (for example two consecutive "no touch" samples), or one bounce becomes two taps on a life zone. A noisy controller would also keep the screen awake.
- Create the touch input device before `lp_ui_create` (it sets the long-press time on existing devices only), and call `lp_ui_create` holding the LVGL port lock. It draws the boot screen itself (`lv_refr_now`) before building the other screens, so the display and its flush callback must be ready, and the tick already running: the menu waits until 1 s after that first frame. It applies the brightness only after that frame, so the backlight can stay off until then. Never read `lp_game_t` or `lp_settings_t` from another task without that lock.
- Seed with the hardware RNG (`esp_fill_random` inside `bootloader_random_enable()`/`disable()` at boot).
- Tick from `esp_timer_get_time() / 1000`; in the LVGL task delay at least one tick per loop so the idle task can feed the watchdog (a frame with large layers can exceed 100 ms).
- Persistence (see `knowledge/domain/persistence.md`):
  - Call `nvs_flash_init_partition` before `lp_ui_create`, ideally on a dedicated partition (for example `lp_state`, 0x10000 = 16 pages), which spreads wear and keeps the save away from Wi-Fi and PHY data. On `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND`, erase it and accept that the save is lost.
  - `load`: read the stored length first (`nvs_get_blob(handle, key, NULL, &len)`) and return false unless it equals `sizeof(lp_save_t)`, then read the blob.
  - `save`: never write from the LVGL task. Copy the blob into a static buffer, hand it to a low-priority persistence task on the core that does not run LVGL (`xQueueOverwrite` on a length-1 queue, or a task notification) and return true. That task owns one NVS handle, does `nvs_set_blob` + `nvs_commit`, and retries the latest blob on failure. A write can block for tens to hundreds of ms when NVS erases a page; done in the LVGL task, it would swallow short taps and stutter holds.
  - The playgroup records are a second blob (`load_records` / `save_records`, `sizeof(lp_records_save_t)`, about 3 KB) under their own NVS key, written by the same persistence task; they change only when a game is counted, so they add little wear.
  - `read_time`: the board has a PCF85063 real-time clock on the touch I2C bus (GPIO15 SDA, GPIO7 SCL) with a header for a rechargeable backup cell. Keep it in local time (the UI shows dates with no time zone of its own): read it at boot from the I2C task, set the system clock, and have `read_time` return that local wall clock; return false while the clock has never been set (check the chip's oscillator-stop flag), so games show as "Game N".
  - Optionally delay saves until `lv_display_get_inactive_time()` is at least 2 s (with a maximum delay of about 10 s), so writes fall between interactions.
  - Wear: the blob is 1476 bytes (the change history is about 960 of them), about 47 NVS entries of 32 bytes per write, so a page fills every 2 to 3 writes. On the suggested 16-page partition (100k erase cycles) that is about 4 M writes: about 3,500 hours at the worst case of one save every 3 s (constant changes), and about 35,000 hours at the steady minimum of one save every 30 s while an unfinished game is on an awake table. Nothing of the game blob is written from the menu, while the screen sleeps or after the game ends; the 3 KB records blob is written only when a game is counted, a winner fixed, or the last game deleted or the records reset. NVS keeps the old or the new blob across a power loss, and the checksum is a second guard.
  - A firmware update that bumps `LP_SAVE_VERSION` discards saved names and settings along with the game: before the first release, store settings and game under separate keys and migrate the settings.

### Battery and I2C

From the Waveshare wiki and a review; confirm the registers, the address and the bus speed in the SW6106 datasheet and with an I2C scan before relying on them.

- The SW6106 charger (I2C, 7-bit address 0x3C; some datasheets give the 8-bit 0x78/0x79) cuts the power when it sees a light load, which would switch the device off mid-game, most likely while the screen sleeps with the backlight off. Disable it in a power module started first in `app_main`, before the display, LVGL and NVS, and independent of the UI and of `read_battery`: write 0x0A to register 0x38 at power-on and read it back; rewrite it on every poll, in case the chip resets its registers on a plug or battery event. If that does not hold, write 0x01 to register 0x03 about every second from the same task. Check whether the chip needs a write-enable sequence first.
- Battery task: low priority, about 3 KB of stack, `vTaskDelayUntil` every 1-5 s, on the core that does not run LVGL, never in an `esp_timer` callback (I2C calls block). It reads the level and the input-power status (set `external_power` from the input voltage being present, not from the charging bit, which clears when full) and keeps the last reading; base `present` on a plausible battery voltage (about 2.8-4.35 V) when the chip cannot tell. Showing "charging 100 %" on a board powered by USB with no battery is acceptable.
- `read_battery` only copies that reading: under a `portMUX` critical section (or packed into an atomic `uint32_t`), never taking the LVGL lock. Keep the last good reading for 2-3 minutes of failed polls, then return false. Do one blocking read in `app_main` before `lp_ui_create`, so the indicators show from the start.
- One I2C driver for the whole bus (touch, RTC, I/O expander, charger): the ESP-IDF 5.x `i2c_master` driver, one bus handle and one device handle per chip (`esp_lcd_new_panel_io_i2c` for touch); never link the legacy `driver/i2c.h` with it. It locks per transaction; a read-modify-write needs its own lock only if two tasks talk to the same chip. Set the speed per device (the SW6106 probably 100 kHz, the touch controller up to 400 kHz) and give SW6106 transfers short timeouts (20-50 ms): touch is read in the LVGL task, and a hung charger transfer would stall taps. After repeated timeouts, `i2c_master_bus_reset` and skip that poll.
