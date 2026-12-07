---
title: Firmware
status: active
---

# Firmware

`firmware/` is the ESP-IDF project for the Waveshare ESP32-S3-Touch-LCD-4 **Rev 4.0**. It brings the board up, starts LVGL and calls `lp_ui_create()`, so the board runs the same screens as the simulator ([ADR 0002](../adr/0002-hardware-independent-core.md)). It uses its own thin board layer instead of the vendor's board support package ([ADR 0004](../adr/0004-own-board-layer.md)).

## Toolchain and dependencies

- ESP-IDF v5.5.6.
- Managed components, pinned to exact versions in `firmware/main/idf_component.yml` and locked in `firmware/dependencies.lock` (committed). The component manager downloads them into `firmware/managed_components/`, which git ignores. LVGL is under the MIT license, the others under the Apache License 2.0.

| Component | Version | Use |
|---|---|---|
| `lvgl/lvgl` | 9.2.2 | The same LVGL as the simulator |
| `espressif/esp_lvgl_port` | 2.9.2 | LVGL task, tick, lock, RGB flush |
| `espressif/esp_lcd_st7701` | 2.0.3 | Panel driver (RGB timing plus init commands) |
| `espressif/esp_lcd_panel_io_additions` | 1.0.1~1 | Bit-banged 3-wire SPI for the panel's init commands |
| `espressif/esp_lcd_touch_gt911` | 1.2.1 | Touch controller |
| `waveshare/custom_io_expander_ch32v003` | 2.0.0 | The board's helper controller |

## Board (Rev 4.0)

From the V4.0 schematic and the board support package in [waveshareteam/ESP32-S3-Touch-LCD-4](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-4). The [wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-4) also covers older revisions with a TCA9554 expander and an SW6106 charger, which this board does not have.

| Function | Connection |
|---|---|
| Module | ESP32-S3-WROOM-1-N16R8: 16 MB flash, 8 MB octal PSRAM |
| I2C bus | I2C0, SDA GPIO15, SCL GPIO7, 400 kHz, shared by every chip below |
| Helper controller | CH32V003 at 0x24. Backlight PWM, inverted (0 brightest, 255 off; checked on the board). Outputs: EXIO1 touch reset, EXIO3 LCD reset, EXIO4 the microSD card's CD/DAT3 (held high, see below), EXIO5 `SYS_EN` (keeps the power on when running on battery), EXIO6 buzzer (`BEE_EN`: one fixed pitch, from an oscillator of its own behind a transistor). Inputs: EXIO0 charge status (not read, see Battery), EXIO2 touch interrupt, EXIO7 RTC interrupt. An ADC on the battery divider |
| Display | ST7701, 480x480. An RGB565 frame buffer over 16 wired lines (B1-B5 GPIO5, 45, 48, 47, 21; G0-G5 GPIO14, 13, 12, 11, 10, 9; R1-R5 GPIO46, 3, 8, 18, 17); the panel runs in 18-bit mode with R0 and B0 not wired. HSYNC GPIO38, VSYNC GPIO39, DE GPIO40, PCLK GPIO41 at 16 MHz (about 60 Hz). Init commands over 3-wire SPI: CS GPIO42, SCL GPIO2, SDA GPIO1 |
| Touch | GT911 at 0x5D or 0x14, whichever answers. Its interrupt line goes to the CH32, so it is polled |
| microSD | 1-bit SDMMC: CLK GPIO2 and CMD GPIO1 (shared with the panel's 3-wire SPI, see below), D0 GPIO4; DAT3 on the CH32's EXIO4. No card-detect switch, so a card is found only at boot |
| Clock | PCF85063 at 0x51, with a 2-pin JST SH header (`RTC`, + on the left) for a rechargeable backup cell (see [Clock](#clock)) |
| Battery | ETA6098 charger with no I2C: the voltage from the CH32's ADC (a 1/3 divider). Its status line reaches EXIO0 with no pull-up and reads low whatever the charger does, so it is not read. While USB is plugged in, a transistor (Q3) holds the boost converter that feeds the board from the battery off; see [Battery](#battery) |
| Power key | `Key1`. On battery it switches the boost converter's 5 V onto the board through a P-MOSFET (Q4), which `SYS_EN` (CH32 EXIO5, through T1) then holds on. It also pulls `SYS_OUT` (GPIO16, a 10 kΩ pull-up to 3.3 V) low through a diode, on battery and on USB alike, so pressed reads low. With USB plugged in, the board runs from USB whatever `SYS_EN` says (Q2 and Q3 cut the battery path and the boost converter). See [Power](#power) |
| BOOT key | GPIO0, pulled up on the board (pressed reads low). A strapping pin: held at reset it enters the bootloader; after boot, with a card in use, it takes screenshots (see [microSD](#microsd)) |
| USB-C | The ESP32-S3's own USB (USB Serial/JTAG, VID 303A PID 1001): flashing and the log, with no driver. The log goes out there as the secondary console; the primary one is UART0 |

## Modules

| File | Role |
|---|---|
| `firmware/CMakeLists.txt` | The ESP-IDF project. Points every component at `main/lv_conf.h` (`LV_CONF_PATH`) and sets the app's version (`PROJECT_VER`) to `UI_VERSION`, read from `core/src/ui_internal.h`; ESP-IDF picks up `components/` by itself. |
| `firmware/components/lifepad/` | Wraps `core/` as an ESP-IDF component: `core/src/*.c` and `core/assets/*.c`, public headers in `core/include`, built with `-Wall -Wextra -Werror`. The sources are globbed when CMake configures, so a new file in `core/` needs `idf.py reconfigure`. |
| `firmware/main/main.c` | `app_main`: the boot sequence, the platform hooks and the seed. |
| `firmware/main/board.c`, `board.h` | `lp_board_*`: the I2C bus, the CH32, the panel, the touch controller, the backlight (and `lp_board_backlight`, the level last asked for), the buzzer, the battery (`lp_board_read_battery`, the `read_battery` hook, and `lp_board_battery`, the raw reading for the status page) and the power key and hold (`lp_board_power_key`, the `read_power_key` hook, `lp_board_release_power` and `lp_board_sleep_until_key`). The only file that knows pins and addresses, apart from the card's three SDMMC pins and the BOOT key (GPIO0) in `sdcard.c`. |
| `firmware/main/display.c`, `display.h` | `lp_display_*`: starts `esp_lvgl_port`, adds the RGB display and one pointer input device per finger, and counts the frames LVGL renders (`LV_EVENT_RENDER_READY`, `lp_display_frames`). |
| `firmware/main/sdcard.c`, `sdcard.h` | `lp_sdcard_*`: mounts a FAT card on the microSD slot at `/sdcard` at boot, checks it can write and read back a file, and starts the `lp_sdcard` task that owns it: the game archive, the settings backup and screenshots. For the companion page, `lp_sdcard_path` gives the files to read and `lp_sdcard_info` the card's name, size, free space, file sizes and last write's result; `lp_sdcard_idle` says whether the task holds nothing to write, which a restart after an update waits for. |
| `firmware/main/storage.c`, `storage.h` | `lp_storage_*`: the game and records blobs in NVS, and the `lp_storage` task that writes them ([persistence](../domain/persistence.md)); `lp_storage_stats` gives the partition's entries and the saves done and failed since boot, and `lp_storage_idle` whether nothing is waiting to be written. |
| `firmware/main/wifi.c`, `wifi.h` | `lp_wifi_*`: the access point ([companion](companion.md)). The `wifi_start` / `wifi_stop` hooks store the request in an atomic and wake the `lp_wifi` task (a task notification), and `read_wifi` copies its last status, since starting and stopping Wi-Fi takes about 150 ms. The task starts and stops the access point and the web server, turns Wi-Fi off by itself after the idle timeout, keeps the next password's random bytes and counts phones and requests. With Same password every time it starts with the kept bytes instead; the `wifi_same` hook stores the request in an atomic and wakes the task, which applies it while Wi-Fi is off (writing the option to the `lp_wifi` NVS namespace and forgetting the kept bytes), and saves the bytes there once the first start after the option came on has succeeded. `read_wifi` also carries the firmware update's status (`lp_update_read`), which turning Wi-Fi off clears (`lp_update_clear`). |
| `firmware/main/remote.c`, `remote.h` | `lp_remote_*`: the Bluetooth LE remote ([Remote](#remote), [remote](../domain/remote.md)). The `remote_search`, `remote_search_stop`, `remote_pair` and `remote_forget` hooks store the request and wake the `lp_remote` task, and `read_remote` copies its last status. The task starts and stops NimBLE, searches, pairs, keeps the paired remote connected, counts its presses and keeps the pairing in NVS; NimBLE's callbacks run the GATT steps and report to the task. `lp_remote_pause` and `lp_remote_resume` let `lp_wifi` (and `lp_power`, which never resumes) stop Bluetooth. |
| `firmware/main/web.c`, `web.h` | `lp_web_*`: the HTTP server and its handlers, the gzipped page embedded from `companion/index.html` (the build gzips it with Python, then `target_add_binary_data`), the card's files read through `lp_sdcard_path`, and the firmware upload, handed to `lp_update` piece by piece. Its one response buffer is static in PSRAM. |
| `firmware/main/update.c`, `update.h` | `lp_update_*`: the firmware update ([companion](companion.md), Updating the firmware). The upload's handler starts it, hands it the body piece by piece and finishes or aborts it; the `lp_update` task writes the slot, switches the boot slot and restarts the board. `lp_update_read` gives its status for `read_wifi` (cleared when Wi-Fi turns off), `lp_update_info` the running slot, whether it is pending and a rolled-back version for the status page (read at boot and after the confirmation, so status requests never map otadata), and `lp_update_confirm_later` arms the 10 s timer that marks a new app valid. |
| `firmware/main/status.c`, `status.h` | `lp_status_json`: gathers the status page's JSON (firmware, chip and temperature, uptime and clock, memory, tasks, display, storage, card, battery, Wi-Fi, game), with `lp_sdcard_info`, `lp_storage_stats`, `lp_update_info` (slot, pending, rolled back), `lp_display_frames`, `lp_board_backlight`, `lp_board_battery` and `lp_rtc_text` from the other modules. Its task list and game buffers are static in PSRAM. |
| `firmware/main/power.c`, `power.h` | `lp_power_*`: the `power_off` hook and the `lp_power` task that switches the board off ([Power](#power)). |
| `firmware/main/rtc.c`, `rtc.h` | `lp_rtc_*`: the PCF85063 clock ([Clock](#clock)). `lp_rtc_init` reads it at boot; `lp_rtc_read` is the `read_time` hook (the time read plus the `esp_timer` time since, with no I2C), and `lp_rtc_text` the same time as text for `/api/info` and the status page; `lp_rtc_set` writes a new time, from the web server or the USB link. |
| `firmware/main/usblink.c`, `usblink.h` | `lp_usblink_init`: installs the USB Serial/JTAG driver (the console's output goes through it from then on) and starts the `lp_usb` task, which reads commands from the computer: `lifepad shot` sends the screen and `lifepad time` sets the clock (see USB link). |
| `firmware/main/logring.c`, `logring.h` | `lp_logring_*`: an `esp_log_set_vprintf` hook that keeps the log in a 16 KB ring in PSRAM and still prints it on the serial port. esp_log does not serialize its output, so a mutex guards the line buffer and the ring (a line waits up to 20 ms for it, then is left out of the ring). Lines are cut at 255 bytes in the ring, keeping their line end. Installed first thing in `app_main`. `lp_logring_hold_serial` keeps lines off the serial port (still in the ring) while a USB screenshot is sent: each line counts itself (an atomic) before it checks the hold, so holding waits, up to 100 ms, until no line is being written; it fails when one still is. Lines printed with `printf` or `esp_rom_printf` are not held. |
| `firmware/main/lv_conf.h` | The board's LVGL options: `core/lv_conf_common.h`, the pool in PSRAM and the assert handler. |

`main` builds with `-Wall -Wextra -Werror` as well.

## Configuration

`firmware/sdkconfig.defaults` sets:

- **Flash.** 16 MB, QIO at 80 MHz, and the custom partition table.
- **Rollback.** `BOOTLOADER_APP_ROLLBACK_ENABLE`: an app written by an update boots pending until the firmware marks it valid, and the bootloader boots the previous slot if it resets before ([ADR 0007](../adr/0007-firmware-update-over-wifi.md)).
- **CPU and scheduler.** 240 MHz, `COMPILER_OPTIMIZATION_PERF`, `FREERTOS_HZ` 1000.
- **Main task stack.** 16 KB, because `lp_ui_create` builds every screen and draws the first frame on it.
- **PSRAM.** Octal at 80 MHz, with code and read-only data running from it (see Memory).
- **Panel.** `LCD_RGB_ISR_IRAM_SAFE`.
- **Caches.** 32 KB instruction cache; 64 KB data cache with 64-byte lines.
- **Touch.** `ESP_LCD_TOUCH_MAX_POINTS` 5, the fingers the GT911 tracks.
- **Wi-Fi.** Buffers in PSRAM (`SPIRAM_TRY_ALLOCATE_WIFI_LWIP`), 8 static receive and 8 static transmit buffers, a receive window of 6, `ESP_WIFI_IRAM_OPT` and `ESP_WIFI_RX_IRAM_OPT` off, WPA2 only (WPA3 SAE, OWE and Enterprise off), and lwIP's task pinned to core 0 (`LWIP_TCPIP_TASK_AFFINITY_CPU0`), where its priority cannot preempt LVGL ([companion](companion.md), Memory).
- **Bluetooth.** NimBLE (central and observer roles only), one connection, bonds kept in NVS (`BT_NIMBLE_NVS_PERSIST`), the host's memory in PSRAM (`BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL`), its task on core 0, its log at warnings, and the controller's code in flash (`BT_CTRL_RUN_IN_FLASH_ONLY`), which runs from PSRAM here ([ADR 0008](../adr/0008-bluetooth-remote.md)).
- **Static buffers in PSRAM.** `SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY`, for the buffers marked `EXT_RAM_BSS_ATTR` (the web server's and the status page's).
- **Task statistics.** `FREERTOS_USE_TRACE_FACILITY` and `FREERTOS_GENERATE_RUN_TIME_STATS`, for the stack left and CPU share of every task on the status page.
- **Watchdog.** `ESP_TASK_WDT_PANIC`: a task that starves the idle tasks for 5 s restarts the board instead of only logging.

## Boot sequence

0. **Log ring.** `lp_logring_init` routes the log through the ring first, so the status page's log holds the whole boot.
1. **Board.** `app_main` frees an I2C bus a quick reset left stuck (clocking out a half-sent byte) and creates the bus. It then finds the CH32 (three tries), which its driver leaves with every line an output at 0.
   - It raises `SYS_EN` and the card's DAT3 at once, so the power hold drops only for the moment between those two writes. After a brownout (`esp_reset_reason`) it leaves `SYS_EN` low and logs it: the cell is likely empty, and holding the power would only restart the board again and again under load. On battery the board then switches off; on USB it runs on.
   - It turns the input lines back into inputs.
   - It turns the backlight and the buzzer off, and holds the LCD and touch in reset for 200 ms.
   - It releases both resets and waits 200 ms more.
   - It sets GPIO16 (the power key) as a plain input, after `rtc_gpio_deinit`, since a wake from the power-off sleep leaves it an RTC pin. It also logs that wake (`Woke by the power key`). A failure is only logged: the key then reads as never pressed.
2. **Panel.** The ST7701 init commands go over 3-wire SPI (the CH32 already reset the panel), then the RGB driver starts. It uses one frame buffer in PSRAM and two bounce buffers of 480x20 px in internal RAM.
3. **Touch.** The GT911 is probed at both addresses.
4. **Board task.** `lp_board` starts; it writes the backlight, plays sounds and reads the battery (one reading is taken just before, see [Battery](#battery)). From then on the CH32 drivers' own logs are off, since `lp_board` reports CH32 failures once per streak.
5. **Clock.** `lp_rtc_init` reads the PCF85063 once (see [Clock](#clock)) and keeps the time for `read_time`. A clock that does not answer is logged, and `read_time` stays NULL, so games are numbered.
6. **LVGL.** The `esp_lvgl_port` task starts, with a 5 ms tick from `esp_timer`. Then the display is added in partial render mode, with one 480x40 px draw buffer in internal RAM, and the touch pointers.
7. **Storage.** The `lp_state` NVS partition is opened (erased first if NVS cannot use it) and the `lp_storage` task starts.
8. **microSD.** `lp_sdcard_mount` mounts the card, if there is one: after the panel, because the card's clock and command lines are the panel's init lines (see [microSD](#microsd)). It then starts the `lp_sdcard` task and arms the BOOT key. It runs whatever the storage outcome, and blocks for up to about a second.
9. **Wi-Fi.** `lp_wifi_init` opens ESP-IDF's `nvs` partition (erased first if NVS cannot use it; without it, only logged, the radio calibrates in full at every start and the option lasts until a restart), reads Same password every time and its kept bytes, draws the first session's password bytes (with `bootloader_random_enable()`, the radio being off) and starts the `lp_wifi` task; Wi-Fi itself stays off.
10. **USB link.** `lp_usblink_init` installs the USB Serial/JTAG driver, routes the console through it and starts the `lp_usb` task, which waits for commands over the USB cable. A failure is logged and only the USB commands are missing.
11. **Power.** `lp_power_init` starts the `lp_power` task. A failure is logged as an error and `power_off` stays NULL: the key still sleeps and wakes the screen, but nothing switches the board off.
12. **Remote.** `lp_remote_init` opens the `lp_remote` NVS namespace, reads the paired remote and starts the `lp_remote` task; Bluetooth stays off. A failure is logged and the remote hooks stay NULL (Settings → Remote then says the build has none).
13. **Seed.** It comes from the hardware random number generator, with `bootloader_random_enable()` around `esp_random()` because the radio is off.
14. **UI.** `lp_ui_create()` runs under the port's lock with `read_remote`, `remote_search`, `remote_search_stop`, `remote_pair`, `remote_forget` (when the remote task started), `build_date` (the app description's date, for About), `set_backlight`, `play_sound`, `read_battery`, `read_power_key`, `power_off` (when the power task started), `load`, `save`, `load_records`, `save_records`, `wifi_start`, `wifi_stop`, `read_wifi`, `wifi_same` and, when the clock answered, `read_time`, and with a card also `archive_game`, `load_backup` and `save_backup`. It loads the game blob and reads the settings backup from the card, draws the boot screen, turns the backlight on at the saved brightness (the defaults, 70 %, when nothing was saved), then loads the records.

15. **Confirm.** When the UI was built, `lp_update_confirm_later` runs under the same lock: it reads the running slot, its state and a rollback the bootloader made (logging it), and when an update left the running app pending, creates a one-shot LVGL timer of 10 s that marks it valid.
16. **Bluetooth.** Last, `lp_remote_start` lets the `lp_remote` task start Bluetooth when a remote is paired: after the seed and the Wi-Fi password bytes, which need the radio off.

A failure in steps 1, 2, 4 or 6 logs the error and ends `app_main`, so the log says why. A failure in step 7 is logged and the UI starts without the storage hooks, so nothing is loaded or saved. A missing or unreadable card in step 8 is logged and the board runs without it (the three card hooks stay NULL); the card is never formatted by the firmware. A failed step 9 is logged and the Wi-Fi hooks stay NULL, and a failed step 12 likewise leaves the remote hooks NULL (Settings → Wi-Fi and Settings → Remote then say the build has none); a failed step 0 leaves the log on the serial port only. Once the CH32 has answered, the backlight stays off. A failed `lp_ui_create` is logged, and an app an update left pending then stays unconfirmed, so the next reset goes back to the previous one. A missing touch controller is logged, and the UI starts without input. `lp_board_init` cannot be retried after a failure.

Until the clock has been set, games are numbered, not dated, and the archive's `date` column stays empty.

## Tasks

| Task | Core | Priority | Stack | Work |
|---|---|---|---|---|
| `taskLVGL` (`esp_lvgl_port`) | 1 | 4 | 12 KB | `lv_timer_handler`: rendering, flushing (a copy into the frame buffer), reading touch over I2C |
| `lp_board` | 0 | 2 | 3 KB | Backlight writes, the buzzer's on/off writes and the battery reading every 2 s, over I2C; the release of the power, after which it parks for good |
| `lp_storage` | 0 | 1 | 6 KB (not measured yet) | NVS writes of the game and records blobs |
| `lp_sdcard` | 0 | 1 | 6 KB (not measured yet) | Card writes: archive lines, the settings backup, screenshots. Only with a card |
| `lp_power` | 0 | 3 | 4 KB (not measured yet) | Waits for `power_off`, then the saves; stops Wi-Fi, drops `SYS_EN` and sleeps when the power stays (see [Power](#power)) |
| `lp_usb` | 0 | 1 | 3 KB, in PSRAM (it never writes flash) | Reads commands over USB: sends a screenshot or sets the clock |
| `lp_wifi` | 0 | 2 | 4 KB | Starts and stops the access point and the web server on request, and turns them off after the idle timeout (it wakes every second while on) |
| `lp_remote` | 0 | 2 | 4 KB (at least 1.5 KB left over 20 Wi-Fi sessions with the remote asleep, measured; not measured while pairing) | Starts and stops Bluetooth, searches, pairs, opens the paired remote's link again whenever it drops, counts presses, writes the pairing to NVS |
| `nimble_host` (ESP-IDF) | 0 | 21 | 4 KB (at least 1.6 KB left over 20 starts with the remote asleep, measured; not measured while pairing) | NimBLE's host, which also runs the remote's callbacks (link, security, GATT steps, reports, battery). Only while Bluetooth is on |
| `httpd` (`esp_http_server`) | 0 | 5 | 6 KB, in PSRAM | The companion page's requests. Only while Wi-Fi is on |
| `lp_update` | 0 | 2 | 6 KB | Writes an uploaded app to the other slot, switches to it and restarts. Only during an update |
| `wifi` (ESP-IDF) | 0 | 23 | 6.5 KB | The Wi-Fi driver. Only while Wi-Fi is on |
| `tiT`, `sys_evt` (ESP-IDF) | 0, any | 18, 20 | 3 KB, 2.3 KB | lwIP and the default event loop, made at the first Wi-Fi start and kept |
| `main` | 0 | 1 | 16 KB | The boot sequence, the card's mount and check included, and the read of the settings backup from `lp_ui_create`; it returns after `lp_ui_create`, freeing its stack |

- `set_backlight` is called from LVGL context, often while the brightness slider moves. It only stores the percent in an atomic and sets the task's backlight notification bit, so a slow I2C write never stalls rendering. `lp_board` writes the latest value it finds, and tries a failed write again after 100 ms. `play_sound` sets a second bit the same way, so neither request overwrites the other.
- `play_sound` is called from LVGL context too. `lp_board_play_sound` stores the sound and wakes `lp_board`, which plays its steps (`lp_sound_steps`): one CH32 write per step and one more to switch it off at the end, timed with the task's notification timeout from each step's planned start (1 ms ticks, `CONFIG_FREERTOS_HZ` 1000, which a `_Static_assert` requires), so a backlight request is still served between steps. A step more than 10 ms late (the task was stalled) restarts the rhythm from then, instead of firing the missed steps at once. A new sound replaces the one playing from its first step. The buzzer is switched off when a sound ends. A failed write ends the sound, and the buzzer is then switched off by a write of all the cached outputs with the buzzer cleared, made even when the cache already says off (`esp_io_expander_set_level` would skip it). A failed backlight write and that switch-off are tried again after 100 ms, then twice as long each time up to 2 s, until they succeed. A flash write that stalls the task while the buzzer is on stretches that tone.
- The CH32 has been seen accepting writes yet leaving EXIO6 low, so nothing sounded, until it lost power (resetting the ESP32 does not reset it). It is not known what puts it in that state. Two checks log it: at boot, after the resets are released, the lines just raised (EXIO1, 3, 4, 5) are read back and the whole input byte is logged if any is low; during play, before the first switch-off of each sound, until it has warned once, the task reads EXIO6 back (an input-register read over I2C).
- The CH32 has no per-line write: every buzzer step rewrites all its outputs from the driver's cache, `SYS_EN` and the resets included. Only `lp_board` writes them after boot, so the cache stays right; sounds stay short so these writes stay few: at most 40 a second, during the fanfare's 25 ms drum roll (a dice roll at All makes about 29, two per 70 ms flicker). A reset while the buzzer sounds leaves it on until the next boot reaches the CH32 (about a second), since the CH32 is not reset with the ESP32.
- `save` and `save_records` are called from LVGL context at most every 3 s. Each copies its blob into a one-slot queue (`xQueueOverwrite`) and notifies `lp_storage`, which writes and commits it to NVS. An NVS write can take tens to hundreds of ms when a page is erased; it runs on core 0, and since code and read-only data run from PSRAM the panel and LVGL keep running meanwhile. NVS makes a few small, short-lived allocations on the internal heap while it writes (the card's files use the POSIX calls, which allocate nothing; see microSD). The other exceptions to allocating nothing after startup are Wi-Fi and updates: each session allocates the driver (`esp_wifi_init`) and the web server, and frees them when it ends; the first session also makes the netif, the event loop and lwIP's task for good, and the first status request installs the temperature sensor; each upload creates `lp_update` (its 6 KB stack in internal RAM), which a failure deletes and a success ends with a restart; each screenshot list (`/api/shots`) opens the folder, which allocates vfs_fat's directory object until it is closed.
- `archive_game` and `save_backup` are called from LVGL context and copy the text for `lp_sdcard`: an archive line into a queue of 4 (`xQueueSend` without waiting; false when it is full), the backup into a one-slot queue (`xQueueOverwrite`, the latest copy wins). Card writes can take hundreds of ms; nothing waits for them (a screenshot holds the LVGL lock only to copy the frame; see microSD).
- `wifi_start`, `wifi_stop`, `wifi_same` and `read_wifi` are called from LVGL context: the first three store the request in an atomic (the latest wins) and wake `lp_wifi`, which also does the NVS writes, and `read_wifi` copies the status `lp_wifi` keeps under a spinlock. The task reports off before it starts a shutdown, which can wait seconds for a slow phone, so a start asked meanwhile is never shown the old session's codes.
- `read_remote` and the four remote requests are called from LVGL context: the requests store the latest in an atomic and wake `lp_remote`, and `read_remote` copies the status the task keeps under a spinlock, every 100 ms. Presses come from the `nimble_host` task as a counter in that status, so nothing waits for Bluetooth.
- The web server's handlers run in `httpd`. The info, settings and records handlers take the LVGL lock for at most 1 s and answer `503` without it; the status takes it only to copy the game and the LVGL pool figures, and leaves them out without it. The lock order is the LVGL lock, then the log mutex; `httpd_stop` runs in `lp_wifi`, which never holds the LVGL lock. The upload handler takes no lock: it waits for `lp_update` to write each piece (a static binary semaphore), so the server serves nothing else during an update. The time handler takes no lock either: it writes the clock over I2C (`lp_rtc_set`, 50 ms at most).
- Any LVGL call outside `taskLVGL` holds the port's lock (`lvgl_port_lock`).
- The I2C driver locks the bus per transfer. Touch reads give up after 20 ms, so a stuck bus skips a sample instead of freezing the UI. The CH32 driver's own transfers wait up to 1 s, but only `lp_board` makes them after boot. The clock chip's transfers wait up to 50 ms, and after boot only `lp_rtc_set` makes them (from `httpd` or `lp_usb`).

## Memory

| Buffer | Size | Where |
|---|---|---|
| LVGL pool (`LV_MEM_SIZE`, allocated once with `LV_MEM_POOL_ALLOC`) | 1 MB, as in the 32-bit simulator | PSRAM |
| Draw buffer | 1 x 480x40 RGB565, 37.5 KB | Internal RAM (DMA-capable) |
| Frame buffer | 480x480 RGB565, 450 KB | PSRAM |
| Bounce buffers | 2 x 480x20 RGB565, 18.75 KB each | Internal RAM |
| FatFs (the card's volume) | Work area plus one 4 KB buffer per open file (2), about 13 KB, not measured yet. Allocated once at mount, and only with a card | PSRAM (`FATFS_ALLOC_PREFER_EXTRAM`) |
| Card DMA buffer | 4 KB, allocated once at mount and freed if the card is not used. The SDMMC DMA cannot reach PSRAM, so every transfer is copied through it; without it the driver would allocate and free one per transfer | Internal RAM (DMA-capable) |
| Card queues and write buffers | 4 archive lines of 512 bytes as the queue's storage, a scratch copy the hook fills (the queue copies whole items) and one the task writes from; the backup text (1 KB) the same way: its one-slot queue's storage, a scratch copy and the copy the task writes. 6 KB, static, and allocated even without a card | Internal RAM |
| Screenshot copy | 480x480 RGB565, 450 KB, allocated once at mount and only with a card (no screenshots if it fails) | PSRAM |
| Wi-Fi and lwIP | About 43 KB of internal RAM while Wi-Fi is on (the driver task's stack, 8 static receive and 8 static transmit buffers, driver state); their other buffers in PSRAM. About 24 KB less internal RAM free while off, for the Wi-Fi code and data linked in, and 11 KB more once the first session has made the netif, the event loop and lwIP's task | Internal RAM, PSRAM |
| Bluetooth | About 11 KB of internal RAM always (measured: 6 KB of code and data linked in, though the controller's code runs from flash, and the `lp_remote` task's stack), and about 360 KB of PSRAM for the code that runs from there. While on, the controller and NimBLE's task take about 34 KB of internal RAM more (106 to 72 KB free, measured, with the lowest at 40 KB), and NimBLE's own memory is in PSRAM; turning it off gives all of it back. The first start splits the largest free block, from 47 to 31.7 KB, which then stays the same through later starts and Wi-Fi sessions (measured). The remote's handles are a fixed table, so a connection allocates nothing of ours | Internal RAM, PSRAM |
| Web server | One response buffer of 16 KB (the status JSON, a records or settings text, the screenshot list, a 4 KB file chunk or upload piece), static; the status page's task list (32 entries) and game text (1.5 KB), static; the server's 6 KB stack while Wi-Fi is on | PSRAM |
| Update task | The `lp_update` task's 6 KB stack, only during an update (about 2.7 KB used, measured) | Internal RAM |
| Log ring | 16 KB, from boot | PSRAM |
| USB link | The USB Serial/JTAG driver's ring buffers (256 B and 1 KB) and state, in internal RAM; the screen's copy for a USB screenshot, 450 KB, allocated at boot | Internal RAM, PSRAM |
| NVS caches | Both NVS partitions keep their page cache and key list in PSRAM (`CONFIG_NVS_ALLOCATE_CACHE_IN_SPIRAM`), which leaves about 7.5 KB more internal RAM free: 106 KB at boot with the USB link and the `nvs` partition open (measured) | PSRAM |
| Storage queues and write buffers | One static copy of each blob as its queue's storage and one the task writes from: 2 x (1480 + 3056) bytes, about 9 KB. Internal, because the queue copies them with interrupts masked | Internal RAM |

- **One draw buffer.** The RGB driver copies a strip into the frame buffer with the CPU before LVGL draws the next one, so a second buffer would never be in use.
- **PSRAM.** It runs in octal mode at 80 MHz.
- **Code and read-only data run from PSRAM** (`SPIRAM_XIP_FROM_PSRAM`, which enables `SPIRAM_FETCH_INSTRUCTIONS` and `SPIRAM_RODATA`). Writing flash then does not stop the cache that feeds the panel. `LCD_RGB_ISR_IRAM_SAFE` keeps the panel's interrupt running during those writes.
- **Never keep a flash region mapped** (`spi_flash_mmap`, `esp_partition_mmap`). While one is mapped for good, ESP-IDF stops the caches and the other core for every flash write again, so each save would freeze LVGL and touch for tens to hundreds of ms and starve the panel. ESP-IDF's own short maps, made with `SPI_FLASH_MMAP_FLAG_BLOCKS_WRITE`, only make writes wait until they end: reading `otadata` (at boot and when a new app is confirmed, never per status request) and `esp_ota_end` and `esp_ota_set_boot_partition`, which map the new image while they verify it, so a save in that moment waits. Confirming a new app also writes `otadata` (one sector) from the LVGL task, whose stack is in internal RAM.
- **Caches.** The data cache is 64 KB with 64-byte lines, for the bandwidth the RGB panel takes from PSRAM. The instruction cache is 32 KB, since every miss reads PSRAM, which the panel is also reading.
- **Internal RAM with Wi-Fi on.** About 52 KB stay free while it runs (measured with Bluetooth built in and off, after a Bluetooth session), and starting it briefly takes the lowest point to 19 KB; 50 sessions in a row left the free RAM, the largest block and the lowest point unchanged ([companion](companion.md), Memory). With a remote paired, each session turns Bluetooth off and on again: over 20 sessions in a row the free RAM came back the same every time (about 47.5 KB with Wi-Fi on, 56.6 KB with Bluetooth back on, 90.7 KB in between), the largest block stayed at 31.7 KB, and the lowest point since boot reached 13.5 KB, with the test's own 4 KB task stack taken, so about 17.5 KB without it (measured). `lp_wifi` logs the free and lowest internal RAM when Wi-Fi starts, comes on and goes off, and the boot log shows the lowest since boot.
- **Running out.** An LVGL assert (an allocation failure included) calls `abort()`: the board logs the panic and restarts instead of freezing with the LVGL lock held.
- **Boot log.** After `lp_ui_create` the log shows:
  - the LVGL pool (used, free, largest free block);
  - free internal RAM (and the lowest since boot) and PSRAM;
  - the stack left on the `main` task.

## microSD

- **Sharing the panel's lines.** The card's CLK (GPIO2) and CMD (GPIO1) are the SCL and SDA of the panel's 3-wire SPI, which only carries the ST7701's init commands at boot. The card is mounted after them: the SDMMC host then routes GPIO1 and GPIO2 to itself, while the panel's chip select (GPIO42) stays high, as the SPI driver leaves it after each transfer, so the panel ignores the card's traffic. From then on the firmware sends the panel no commands: none of the panel calls after boot (on/off, mirror, or `lv_display_set_rotation`, which makes the port mirror the panel by command) may be used, or they would reach the card. `board.h` says so on the panel handle.
- **DAT3 high.** A card that sees its CD/DAT3 low at its first command switches to SPI mode and does not answer the SDMMC host until it loses power. The slot has a 10 kΩ pull-up on that line, but with EXIO4 as an input the card still did not answer (two cards, on the board), so the boot drives EXIO4 high before anything talks to the card, as others found on the Rev 4.0 (Waveshare's examples leave it low). The slot is powered straight from 3V3: a reset does not power-cycle the card, unplugging the board does.
- **Mounting.** `lp_sdcard_mount` mounts a FAT16 or FAT32 card at `/sdcard` through `esp_vfs_fat_sdmmc_mount` (exFAT, the factory format of cards over 32 GB, is not built in): 1-bit, the default 20 MHz clock, the internal pull-ups on as well as the board's, at most 2 open files, a DMA buffer of its own (see Memory), and `format_if_mount_failed` off, so a card it cannot read is left as it is. It logs the card's name, type, speed and size.
- **Check.** Right after mounting it writes `/sdcard/lifepad/probe.txt`, reads it back and compares, and logs whether that worked and how long it took. The directory `lifepad/` holds everything the board writes on the card.
- **Without a card.** No card, an unreadable card or a failed check is logged (a warning from `lp_sdcard_mount`, after the driver's own errors when no card answers), nothing stays mounted, and the board runs as without the slot. There is no card-detect line, so a card inserted later is found at the next boot.
- **Names.** FatFs is built without long file names (ESP-IDF's default; `sdkconfig.defaults` does not change it), so the board's own files keep 8.3 names.
- **The card's task.** After a good check, `lp_sdcard` writes everything the board puts on the card. The other accesses are the read of the backup at boot (`lp_sdcard_load_backup`, from `lp_ui_create`, before anything can be queued; a BOOT press at that moment can run a screenshot alongside, which FatFs's volume lock keeps apart) and, while Wi-Fi is on, the web server's reads of `GAMES.CSV`, `SETTINGS.TXT` and the screenshots, its listing of `SHOTS` and its free-space call for the status page ([companion](companion.md)), which the volume lock serializes with the task's writes one operation at a time. Files go through `open`, `write`, `fsync` and `close`: vfs_fat allocated their file objects at mount, while each `fopen` would allocate a lock and a buffer. It waits on its two queues and the BOOT key:
  - **Game archive** (`lifepad/GAMES.CSV`, [archive](../domain/archive.md)): each line is appended (opened in append mode, `lp_archive_header` written first when the file is empty) and synced (`fsync`) before the file closes. A failed write (a full card) cuts the file back to its size before the line, so a partial line never joins the next one; it is logged and the line dropped.
  - **Settings backup** (`lifepad/SETTINGS.TXT`, [backup](../domain/backup.md)): written to `SETTINGS.NEW`, synced, then `SETTINGS.TXT` is removed and `SETTINGS.NEW` renamed to it (FAT cannot rename over a file). A power loss between those two steps leaves only `SETTINGS.NEW`: a read at boot takes it when `SETTINGS.TXT` is missing, and the next write first renames it into place, since writing `SETTINGS.NEW` would truncate the only copy. A copy cut short by a power loss lacks its `# end` line, and `lp_backup_read` refuses it. A file longer than the 1 KB buffer is read cut, which the same rule covers. A failed write is logged with the step that failed and tried again after 1 s, then 2, 4… up to 60 s, until it succeeds or a newer copy replaces it. FAT has no journal: a power loss during any write can still damage the directory, which only a check on a computer repairs.
  - **Screenshots.** A press of the BOOT key (GPIO0, an interrupt on its falling edge; it counts only if the key still reads low 20 ms later, so a release's bounces do not, and presses within 1 s of the last shot are ignored) saves the frame to `lifepad/SHOTS/SHOTnnnn.BMP` (the folder made at the first shot; the next free number from 0001): 480x480, 16-bit RGB565 with bit masks, top-down, about 450 KB. The frame buffer is copied into the screenshot copy under the LVGL lock (tens of ms), so the image is a whole frame, and the file is written after the lock is released, so a slow card never freezes the UI. The log shows the time and the task's unused stack. A development tool, to compare the board with `design/mockups.html`; nothing on the screen mentions it. The companion page lists them (`lp_sdcard_path(LP_SDCARD_SHOTS)`).

## Battery

- **Reading.** Every 2 s, never in the middle of a sound, `lp_board` reads a burst of 8 ADC samples 4 ms apart (about 32 ms; it waits between samples on the task's notification without clearing it, so a sound or backlight change asked meanwhile drops the burst and is served first), and keeps a reading under a spinlock: the burst's mean (raw, and as a voltage with `lp_battery_mv`, smoothed with `lp_battery_smooth` and a count of the readings so far, which stops at 16), the level (`lp_battery_percent`), whether a computer is connected (`usb_serial_jtag_is_connected`) and the time. `lp_board_init` takes one burst, so the indicators show from the start.
- **Failures.** A failed read keeps the last reading, and reads back off from 2 s, doubling up to 30 s, while the CH32 keeps failing: on a stuck bus each try holds it for the driver's 1 s timeout, which touch reads need.
- **No cell.** Without a cell the charger's output reads 4.1 to 4.3 V, as a nearly full cell does while charging, and samples within a burst spread as much with a cell as without (up to about 50 counts, on battery too). Nothing tells them apart, so the user says whether one is fitted ([battery](../domain/battery.md)).
- **`read_battery`** (`lp_board_read_battery`) copies the reading and fills `lp_battery_t`: `present` while the voltage is between 3.0 and 4.35 V (no upper bound while a computer is connected: the charger's output can read above it), `external_power` while a computer is connected, `percent` and `mv`. It returns false once the last good reading is 3 minutes old (the CH32 stopped answering).
- **Not seen.** A phone charger (no data) reads as on battery: no pin tells the ESP32-S3 that USB power is there, and `usb_serial_jtag_is_connected` means a host is sending frames. So does a computer that has suspended its USB port.
- **Unplugging USB** switches the board off, battery or not: with Q3 holding the boost converter off, the 3.3 V drops before the converter is up when USB goes, and that resets the CH32 too, so `SYS_EN` falls (checked on the board with the power held even after a brownout). The key starts it again on the battery. Plugging USB in while on battery is seamless.
- **The log** writes the voltage, the raw reading, the level and whether a computer is connected at the first reading and whenever the level moves by 5 points or the computer comes or goes, to calibrate the curve against a real discharge.
- **The status page** shows it (see [companion](companion.md), Status).

## Power

- **On.** On battery the key switches the board on, and step 1 of the boot raises `SYS_EN` (a fraction of a second after the press, not measured yet), so a press that lets go earlier only blinks the board. On USB the board is always on, and unplugging USB switches it off, asleep or not (see [Battery](#battery)).
- **The key.** `read_power_key` (`lp_board_power_key`) reads GPIO16: a register read, safe from LVGL context. The UI samples it every 30 ms ([power](../domain/power.md)).
- **Off.** `power_off` (`lp_power_off`) is called from LVGL context after the UI asked for its last saves. It only wakes the `lp_power` task, which:
  1. turns Bluetooth off (`lp_remote_pause`, up to 3 s, for good: Wi-Fi's resume does not start it again), then stops Wi-Fi (`lp_wifi_stop`) and waits up to 2 s for `read_wifi` to report it off, so nothing Wi-Fi does (a phone's request, its own NVS write) starts after the next step;
  2. waits up to 3 s for `lp_storage_idle`, `lp_sdcard_idle` and `lp_wifi_idle`, as an update's restart does, and logs what was still busy if they did not all go idle;
  3. calls `lp_board_release_power`. That function asks `lp_board` to write the backlight off (PWM) and then, even if that failed, the outputs with `BEE_EN`, `SYS_EN` and both resets cleared (one write, from the driver's copy: the panel and the touch controller held in reset draw little and keep no image while the board sleeps), the pair tried up to 3 times 20 ms apart. It waits up to 8 s for the outcome, longer than the worst case of the driver's 1 s timeouts, and returns whether it worked. From then on `lp_board` parks for good, even if every try failed: it writes nothing more to the CH32 and reads the battery no more.
- **Battery or USB.**
  - On battery the power goes at once, or on the key's release if it is still held (it holds Q4 on while pressed), which is always the case after a hold.
  - When the board is still running 0.5 s after the key reads released (it waits for that with no time limit: sleeping with the key down would only wake at once), it is on USB. It then enters deep sleep, woken by GPIO16 low (`ext0`). The backlight stays off and the panel and touch stay in reset, since the CH32 keeps its state on the USB's 3.3 V. If the wake cannot be armed (or the key was never set up), it restarts instead of sleeping with no way to wake.
  - The press that wakes it starts the app from the beginning: the boot screen, then Resume game. Unplugging the cable switches it off for good, as it does when awake.
- **The log** writes `Switching off` with the time Wi-Fi and the saves took, and `Still powered: sleeping until the key` before the deep sleep (on USB that line seldom reaches the computer, since the port goes away with the sleep).

## Remote

The Bluetooth LE remote ([remote](../domain/remote.md), [ADR 0008](../adr/0008-bluetooth-remote.md)), run by the `lp_remote` task.

- **The pairing.** The `lp_remote` namespace of ESP-IDF's `nvs` partition keeps the paired remote's identity address, its name and the GATT handles found when it paired (its input reports and their notification switches, its battery level); NimBLE keeps the keys of its bond in the same partition. Bluetooth runs only while a remote is paired, or while the Remote screen searches or pairs.
- **Starting and stopping.** On: `nimble_port_init`, the security settings (bonding, both keys exchanged, Secure Connections, no input or output on the pad's side: "Just Works"), the bond store, then NimBLE's host task, waited for up to 3 s. Off: `nimble_port_stop`, which closes a link and stops a scan or a connection attempt itself (waiting up to 2 s for the remote to answer the close), then `nimble_port_deinit`, which frees the controller and the host; if the stop fails, Bluetooth stays on rather than freeing a host still running. The task logs the free and lowest internal RAM when Bluetooth comes on and goes off. A start with no remote paired clears NimBLE's bonds, so a remote forgotten while Bluetooth was off loses its keys then. The `lp_remote` task and NimBLE's host task are both on core 0 (a build-time check), so each host event runs to its end before the task reads its result.
- **Searching.** An active scan, with no time limit, that keeps the advertisers of the HID service (0x1812) or with a HID appearance, by address, with their name (from the advertisement or the scan response) and latest signal, up to `LP_REMOTE_FOUND_MAX` in the order first seen (an entry never moves, so the index a tap sends still names it; a fourth remote is not listed); the list restarts with each search. A link to the paired remote is closed while it searches (by the pad, so it is not a press) and comes back when the search stops. It runs until the Remote screen stops it or a pairing starts.
- **Pairing.** It connects to the picked address and starts security at once; once the link is encrypted it finds the HID service's input reports (Report characteristics that notify) and their notification switches, and the Battery Service's level, turns the notifications on and reads the level. Then it writes the pairing to NVS (replacing any earlier one and deleting that one's bond) and reports `LP_REMOTE_CONNECTED`. A remote whose battery cannot be read or notified still pairs, without a level. If encryption fails because the pad kept keys the remote no longer has (it was reset or paired to something else), the pad drops them and pairs afresh, once. A remote that asks to pair again while the pad still holds keys for it (on any link) is let: the pad drops its keys first. A failure at any other step, or 30 s without getting there, closes the link, deletes the new bond and reports `LP_REMOTE_FAILED`; the remote paired before stays in NVS. The handles and the name are written before the address, so a save cut short never gives a new remote the handles kept for the one before.
- **Staying connected.** While paired and not connected, the task keeps one connection attempt to the remote's address open, with no time limit and listening 30 ms in every 60 ms, so the remote's next advertisement, which a press starts, connects at once; an attempt that ends with an error is opened again 1 s later. A reconnection only starts encryption with the bond's keys and turns the stored notifications on again (a few writes), with no discovery: the spike's 3 s, 2.7 s of it ESP-IDF's HID host reading the whole HID description, is why the pad does not use that host. If a stored handle fails, the handles are found again and stored. A remote that lost the bond (paired to something else since) fails encryption; the pad logs it and tries again 5 s after each failed setup, and the remote needs pairing again. An attempt that connects just as the pad cancels it is closed, never left open behind the task's back.
- **Presses.** Each notification of an input report is checked per handle: one with any byte set, after one with none set (or the first since the link opened), is a press, which adds one to `presses` under the spinlock. The shutter tested sends report id 2, `02 00` on press and `00 00` on release, 40 ms apart.
- **Reconnection as a press.** When a link closes, the task keeps whether the remote closed it (reason 0x13, remote user terminated). The next link to the same remote then adds one press once its notifications are on. A supervision timeout (out of range) or a close by the pad does not.
- **Battery.** The Battery Service level, read when the link is ready and notified after, goes into `battery`; -1 while not connected or when the remote has none.
- **Wi-Fi.** Before `lp_wifi` starts the access point it calls `lp_remote_pause`, which turns Bluetooth off and waits up to 3 s, a start under way included; the status reads `LP_REMOTE_PAUSED`. If Bluetooth is still on then, Wi-Fi does not start and reports `LP_WIFI_FAILED`, since internal RAM holds only one of the two. When Wi-Fi is off again, or failed to start, it calls `lp_remote_resume`, and Bluetooth starts again if a remote is paired. A search asked while Wi-Fi runs is dropped (the two screens never show at once).
- **Forget.** Closes the link, deletes the bond and the `lp_remote` keys, turns Bluetooth off and reports `LP_REMOTE_NONE`. It has its own flag beside the latest search, stop or pair request, so a request right after it never drops it.
- **Switching off.** `lp_power` turns Bluetooth off (`lp_remote_pause`) before it stops Wi-Fi and waits for the saves.

## Clock

- **The chip.** A PCF85063 at 0x51 on the shared I2C bus, with its own device handle and 50 ms timeouts. The time is in registers 0x04 to 0x0A (seconds to years) in BCD, in 24-hour mode, with years 00 to 99 read as 2000 to 2099. Bit 7 of the seconds register (OS) is set when its oscillator stopped: the time is then not trusted.
- **Local time.** The chip keeps the wall clock of the table, with no time zone or daylight saving time of its own. A phone sets it again when it drifts or the clocks change (see [companion](companion.md)).
- **At boot.** `lp_rtc_init` clears STOP and 12-hour mode in Control_1 if they are set (leaving the rest alone; the time read then is stale or in another format, so the clock counts as not set), then reads the time once. A valid time with OS clear is kept with the `esp_timer` time of that read. From then on, `read_time` adds the `esp_timer` time elapsed, under a spinlock and with no I2C, so the LVGL task never waits for the bus. Otherwise the clock counts as not set: `read_time` returns false and games are numbered (`lp_clock_valid` in the core).
- **Setting it.** `lp_rtc_set` (from `PUT /api/time` and the USB link's `lifepad time`) writes the seven registers in one transaction, with OS clear and the weekday from the date, then keeps the new time as above, both under a mutex, so two setters at once (the web server and the USB link) leave the chip and the kept time in agreement. When the write fails, the old time stays.
- **The backup cell.** It keeps the chip running while the board is off. It must be rechargeable, since the board charges it: lithium manganese, such as an ML2032 in a Raspberry Pi 5 battery holder (JST SH, 2 pins, + on the left) or the official Raspberry Pi RTC battery (ML-2020). Without a cell, each power cut stops the oscillator, so the next boot finds OS set and waits for a phone to set it.

## USB link

Commands are lines over the USB cable (the ESP32-S3's USB Serial/JTAG, the same COM port as the log), at most 47 characters; the `lp_usb` task ignores any other line.

- **`lifepad time YYYY-MM-DD HH:MM:SS`** sets the clock (`lp_clock_parse`, then `lp_rtc_set`) and answers `LPTIME OK`, or `LPTIME FAILED` for a time it cannot parse or write. `scripts/board_time.py COM3` sends the computer's local time.
- **`lifepad shot`** sends the screen (below).

### Screenshots

Without a card or a key press: the computer sends `lifepad shot` and a line end over the USB cable (the ESP32-S3's USB Serial/JTAG, the same COM port as the log), and the board answers with the screen as it is.

- **The link.** `lp_usblink_init` installs the USB Serial/JTAG driver (256-byte receive and 1 KB transmit buffers, in internal RAM) and switches the console to it (`usb_serial_jtag_vfs_use_driver`), so the log and the answers share one writer. With no computer reading, a write waits at most 50 ms once and then drops (ESP-IDF's rule), so the board never stalls on battery. UART0 keeps the console as before.
- **The answer.** The frame is copied under the LVGL lock into a 450 KB buffer in PSRAM (allocated by `lp_usblink_init`, which fails without it), then sent as a line `LPSHOT 480 480 RGB565 460800`, the 460,800 bytes of pixels (little-endian RGB565, top-down), and a line `LPSHOT END <crc32>` (CRC-32 of the pixels, in hex). While it goes, log lines reach the ring but not the serial port (`lp_logring_hold_serial`), so none lands in the middle. A busy LVGL (no lock within 2 s) or a log line that does not finish within 100 ms answers `LPSHOT BUSY`, and a missing frame `LPSHOT FAILED`. The data goes in pieces of half the transmit buffer, so the driver sends one half while the next is copied in. The task logs its unused stack after each screenshot (about 1.5 KB of 3 KB, measured).
- **The computer.** `scripts/board_shot.py COM3 out.png` sends the command without resetting the board (DTR and RTS low), checks the CRC and writes a PNG (Python's standard library and pyserial, which ESP-IDF's Python has). It takes about a second.

## Touch

- **Multi-touch.** LVGL 9.2 reads one point per input device, so the firmware creates five pointer input devices, one per finger the GT911 tracks (`CONFIG_ESP_LCD_TOUCH_MAX_POINTS`). Several players can then tap and hold their own panels at once.
- **Polling.** One LVGL timer reads the GT911 every `LV_DEF_REFR_PERIOD` (33 ms), then has LVGL read each pointer (they are in event mode, so they have no timers of their own).
- **Fingers.** A finger keeps its pointer while it stays down, matched by the controller's track id. A new finger takes a free pointer.
- **Reused ids.** The GT911 gives a lifted finger's id to the next finger down. A point with a pointer's id but more than 120 px per sample from it is taken as a new finger: that pointer releases in this sample, and the point takes another one. Otherwise a tap could land on the panel of the player who just lifted.
- **Releases.** A pointer releases only after two samples in a row without its finger, so a bounce does not split one press into two taps.
- **Coordinates.** They are clamped to the screen.
- **Bad reads.** A failed read counts as a sample with no fingers, so a bus error cannot leave a press stuck.

## LVGL configuration

- **Shared options.** `core/lv_conf_common.h` holds the options both builds need, and `sim/lv_conf.h` and `firmware/main/lv_conf.h` include it:
  - color depth, refresh period, DPI and fonts;
  - the circle cache;
  - the builtin allocator;
  - the object assert off (`LV_USE_ASSERT_OBJ`), since it scans the whole tree on every check and the language switch touches every label;
  - the widgets and features the UI uses.
- **Why state them all.** On ESP-IDF, an option missing from `lv_conf.h` takes its value from the `lvgl` component's Kconfig, so the shared header states every option the UI depends on.
- **Board-only options.** `firmware/main/lv_conf.h` adds the pool in PSRAM and the assert handler.
- **One configuration for every component.** The project passes `LV_CONF_PATH` to every component, so LVGL, `esp_lvgl_port`, `core/` and `main` all see the same configuration. The path is stringized by LVGL, so the checkout path must have no spaces.

## Flash layout

`firmware/partitions.csv` has six partitions:

| Partition | Offset | Size |
|---|---|---|
| `nvs` | 0x9000 | 16 KB, ESP-IDF's own: the radio's calibration data, written when Wi-Fi first starts (ESP-IDF's Wi-Fi keeps no configuration there), and the `lp_wifi` namespace: `same` (1 with Same password every time) and `secret` (the kept password's 10 random bytes) |
| `otadata` | 0xD000 | 8 KB: which app slot boots, and the state of an app an update wrote (pending, valid, invalid) |
| `phy_init` | 0xF000 | 4 KB |
| `ota_0`, `ota_1` (the app slots) | 0x10000, 0x410000 | 4 MB each; an update writes the one that is not running ([companion](companion.md), Updating the firmware) |
| `lp_state` | 0xF00000 | 256 KB (64 NVS pages) at the end of the flash: the game and the records, apart from ESP-IDF's data so that erasing either leaves the other. At the end so that a bigger app or more slots never move it |

The space between `ota_1` and `lp_state` (7 MB) is unpartitioned. `idf.py erase-flash` wipes `lp_state` too; `idf.py flash` leaves it.

- **Changing the layout.** An update over Wi-Fi replaces only an app: the partition table and the bootloader change over USB alone. The layout before the two slots (one 4 MB `factory` app and a 24 KB `nvs`) kept `lp_state` at the same place, so one USB flash moves a board to this one with its saves; what the old `nvs` held beyond 16 KB (only radio calibration) lies in what is now `otadata`, which that flash overwrites with its initial state.
- **`otadata` over USB.** `idf.py flash`, the merged image and the install button write `otadata` back to its initial state, so the app they write to `ota_0` boots even when the board was running `ota_1`.

- **Wear.** A game save is about 49 NVS entries (47 of data, a chunk header and an index) of a page's 126, so a page fills every two or three; a records save takes most of a page. Spread over 64 pages with 100,000 erase cycles each, that is about 15 million game saves: about 13,000 hours of play at one save every 3 s (the most the UI writes), and ten times that at one every 30 s (the rate while only the clocks move, see [persistence](../domain/persistence.md)). NVS also skips a blob identical to the stored one.

## Building and flashing

From `firmware/`, in the ESP-IDF 5.5 shell:

- `idf.py build` builds the app;
- `idf.py -p COM3 flash monitor` flashes it (bootloader, partition table, `otadata` and the app in `ota_0`) and opens the log (the port number may differ).

The first build downloads the managed components. `sdkconfig` is generated from `sdkconfig.defaults` and ignored by git.
