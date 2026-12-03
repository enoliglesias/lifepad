# Firmware

ESP-IDF project for the Waveshare ESP32-S3-Touch-LCD-4 **Rev 4.0**. It runs the screens of `core/` on the board through `lp_ui_create()`, like the simulator. The design (connections, boot sequence, tasks, memory) is in [knowledge/architecture/firmware.md](../knowledge/architecture/firmware.md).

## Requirements

- **ESP-IDF v5.5.6** (Espressif's offline installer on Windows). Other versions are untested.
- The board's USB-C goes straight to the ESP32-S3 (USB Serial/JTAG), so no driver is needed.

## Build and flash

From this folder, in an ESP-IDF shell (the "ESP-IDF 5.5 PowerShell" on Windows, or after `. $IDF_PATH/export.sh` on Linux and macOS):

```sh
idf.py build
idf.py -p PORT flash monitor
```

`PORT` is the board's serial port: `COM3` or similar on Windows, `/dev/ttyACM0` on Linux, `/dev/cu.usbmodem…` on macOS.

- **First build.** It downloads the managed components (`main/idf_component.yml`, locked in `dependencies.lock`) and creates `sdkconfig` from `sdkconfig.defaults`.
- **Defaults.** Delete `sdkconfig` after changing `sdkconfig.defaults`.
- **Monitor.** `Ctrl+]` leaves it.
- **Lost port.** If the port disappears, hold BOOT, press RESET and release BOOT, then flash again.

## Prebuilt images

- **One image.** `idf.py merge-bin -o lifepad-esp32s3.bin` (after a build) joins the bootloader, the partition table and the app into `build/lifepad-esp32s3.bin`, written at address 0 with `python -m esptool --chip esp32s3 write_flash 0x0 lifepad-esp32s3.bin`. It ends before the `lp_state` partition (0xF00000), so writing it keeps the saved game and records.
- **Releases.** Pushing a tag such as `v0.2.0` runs `.github/workflows/release.yml`, which builds the firmware and publishes a GitHub release with that image. Bump `UI_VERSION` in `core/src/ui_internal.h` (shown on the About screen) to the same number first.
- **The project page.** `.github/workflows/pages.yml` builds the firmware of `main` and publishes it with `web/` to GitHub Pages, where an install button (ESP Web Tools) writes the three parts at their offsets from Chrome or Edge. It offers to erase the board first on a new install; without erasing, the saves stay.

## Board references

- **Rev 4.0 sources.** [waveshareteam/ESP32-S3-Touch-LCD-4](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-4): the V4.0 schematic, `hardware/HARDWARE_REFERENCE.md` and the ESP-IDF examples (LVGL 9, battery voltage, RTC, the CH32V003 helper).
- **The [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-4).** It also describes older revisions (a TCA9554 expander, an SW6106 charger) that do not apply to this board.

## Still to do

### Measurements on the board

Take them before relying on the numbers from the simulator:

- **Memory.** Read the LVGL pool and heap lines of the boot log. Then go over:
  - a 4-player table;
  - the History sheet full and turned;
  - the flipped sheets and the flipped 2-player half;
  - the dice and the coin.

  Watch `free_biggest_size`, not only the free bytes. The simulator measured about 440 KB after startup and 660 KB at the peak (the coin flip).
- **Speed.** Turn on `LV_USE_SYSMON` with `LV_USE_PERF_MONITOR` in `main/lv_conf.h` and time:
  - taps and holds on the flipped 2-player half, since every press redraws a zone through the 180 degree transform;
  - the rotate buttons of the game menu, summary, History and Drain sheets (History with a full, scrolled list);
  - the dice roll.

  If something is too slow:
  - rotate only the leaf objects (labels, pills, chips) and mirror their positions;
  - pre-generate the five die sizes in `tools/gen_icons.py` instead of scaling ARGB8888 images.
- **Tearing.** Holding a life zone shows a slight "blind" effect on the board. Tell the two possible causes apart first:
  - Bands only inside the redrawn area, which move when `DRAW_LINES` changes: one frame buffer is written while the panel reads it. The fix is direct mode with two frame buffers and `avoid_tearing` (+450 KB PSRAM), and a pool of about 2-2.5 MB, since layers are no longer bounded by a strip (a full-screen rotated sheet takes about 900 KB contiguous). The simulator would switch to direct mode with the same pool.
  - Glitches in static areas too: PSRAM bandwidth (the bounce buffers refill late). Try 40-line bounce buffers, and LVGL's hot paths in IRAM (`CONFIG_LV_ATTRIBUTE_FAST_MEM_USE_IRAM`).
- **Touch.** Checked on the board: single taps count once, holds repeat smoothly, and four players can tap and hold at once.
- **Stacks.** Log `uxTaskGetStackHighWaterMark()` for `taskLVGL` (12 KB) after the dice, the coin and the rotated sheets, for `lp_board` (3 KB), for `lp_storage` (6 KB, after a records save that changes page), and for `lp_sdcard` (6 KB; the log shows it after each screenshot) to size them.
- **Boot time.** Once the hardware is trusted, `CONFIG_SPIRAM_MEMTEST=n` skips the 8 MB PSRAM test at boot.
- **Flash writes.** While a game is saved every 3 s, tap and hold life zones, animate the dice and open the flipped sheets, and watch for drift or tearing at the moment of a write (the log prints the writes slower than 20 ms). Code and read-only data run from PSRAM, and the panel's interrupt is IRAM-safe.

### microSD

Format the card as FAT32 or FAT16 (a card of 32 GB or less: Windows' own format offers them; exFAT does not work) and insert it with the board off. Then check on the board:

- **Mount and check.** The boot log shows the card's size and `Probe file written and read back`. If the log says `No usable card (ESP_ERR_TIMEOUT)` with a card in, unplug the board and plug it back: a card that once switched to SPI mode stays there until it loses power, and a reset does not cut it.
- **The panel.** With a card in, the boot screen and the game look the same as without one (no shifted colors or noise). GPIO1 and GPIO2 are also the panel's init lines, and its chip select must keep it deaf to the card's traffic.
- **Without a card.** The board starts and plays as before; the log shows ESP-IDF's own errors (`sdmmc_card_init failed (0x107)`) and the warning `No usable card (ESP_ERR_TIMEOUT)`. Settings → microSD card says No card.
- **Game archive.** Each finished game adds a line to `lifepad/GAMES.CSV`, which opens in Excel with `Ñ` shown right; a Make winner adds the game again with the same `id`.
- **Settings backup.** `lifepad/SETTINGS.TXT` appears about 3 s after a change of a setting or a name, ends with `# end`, and is not rewritten at boot when it already holds a copy. After erasing the board's saves (or an update that bumps `LP_SAVE_VERSION`), the boot offers to restore it.
- **Screenshots.** A press of BOOT writes `lifepad/SHOTS/SHOTnnnn.BMP` and logs the time; the UI only pauses for the copy of the frame, not for the write.

### Buzzer

Built: see `knowledge/domain/sound.md` and the buzzer notes in `knowledge/architecture/firmware.md`. Check on the board:

- **Tone.** Picking Alerts or All in Settings → Table → Sound beeps twice, at one fixed pitch.
- **Rhythm.** The fanfare's 25 ms drum roll comes out as separate clicks, not one long tone; if not, CH32 writes are stretching the steps.
- **Shared bus.** Hold a life zone and move the brightness slider while the fanfare plays, and roll the dice at All (a tick every 70 ms): touch stays smooth and the rhythm keeps its pace.
- **Off at boot.** After a reset during a sound, the buzzer is silent once the board has started.
- **Loudness.** Whether it carries over a table of four.
- **Silent buzzer.** If nothing sounds and the log says `The CH32 left the buzzer line low` (or, at boot, `CH32 outputs not applied`), unplug the board and plug it back: the CH32 keeps its state through a reset of the ESP32 and only a power cut clears it. Note what happened just before, since the cause is not known.

### Persistence (NVS)

Built: see `knowledge/domain/persistence.md` and the storage notes in `knowledge/architecture/firmware.md`. Still open:

- **Timing.** Optionally delay saves until `lv_display_get_inactive_time()` is at least 2 s (at most about 10 s), so writes fall between taps, if the flash-writes check above shows glitches.
- **Versions.** A firmware update that bumps `LP_SAVE_VERSION` discards the saved names and settings along with the game, unless `save.c` migrates the old version (with a microSD card, the boot then offers the card's copy). Before the first release, store settings and game under separate keys and migrate the settings.

### Clock

Built: see `knowledge/architecture/firmware.md` (Clock). The companion page sets it when it opens, and `scripts/board_time.py COM3` over the cable. Still open:

- **The chip.** The PCF85063 is at 0x51 on the shared I2C bus. Its backup cell must be rechargeable (lithium manganese, such as an ML2032 in a Raspberry Pi 5 battery holder): the board charges it. It plugs into the `RTC` header (`BAT1`, + on the left), the same 2-pin JST SH connector as the Raspberry Pi 5's RTC battery, which the Waveshare wiki links. The official Raspberry Pi RTC battery (a Panasonic ML-2020) fits as it comes. Waveshare's version has the same plug, but its 25 mAh cell is lithium-ion (LIR2025, which a lithium manganese charge leaves half full) and its 180 mAh one is not rechargeable. Laptop CMOS cells use other connectors.
- **Holding the time.** With a backup cell in, set the clock, unplug the board for a few minutes (battery out too) and plug it back: the boot log should read `Clock: <the time>`, not `Clock not set`.
- **Drift.** Compare the pad's time on the status page with a phone after a few days; the chip's offset register can correct a steady drift.

### Battery

There is no SW6106 on this board, and so no light-load cut-off to work around.

Built: see `knowledge/architecture/firmware.md` (Battery) and `knowledge/domain/battery.md`. Measured on two boards, with a cell and without: on USB the voltage and its swing look the same (4.1 to 4.3 V, bursts spreading up to about 50 counts) and EXIO0 always reads low, so Settings → Battery says whether a cell is fitted. Checked with a cell: it runs the board, plugging USB in while on battery is seamless, and unplugging USB switches the board off (the key starts it again). Still open:

- **The curve on another board.** `lp_battery_percent`'s points come from two full discharges on one board (screen on at 70 %, 6 h 52 min from full). Another board's ADC and divider tolerance could shift the flat part: log a discharge on a second board and compare.
- **Power hold.** `SYS_EN` (CH32 EXIO5) has to stay high, or the board switches off when it runs on battery. The boot raises it right after finding the CH32; check on battery that a restart (`esp_restart()`, a panic) does not switch the board off.
- **The cells.** The main cell is an EEMB 103454, 2000 mAh, with a JST PH2.0 plug for header J1 (its `+` is marked on the silkscreen). The EEMB's plug came wired the other way round and its two contacts had to be swapped: check every cell's polarity against the silkscreen before plugging it in.
- **The power key** (GPIO16, `SYS_OUT`) is built: see `knowledge/architecture/firmware.md` (Power) and `knowledge/domain/power.md`. Checked on USB (tap, hold, deep sleep, wake by the key). Still to check on battery: that the power goes on the key's release, how long the boot takes to raise `SYS_EN` after a press, the battery empty card at 0 % and the switch-off after 30 minutes asleep.

### I2C

- **One bus, one driver.** Every chip shares one bus: touch, the CH32, the RTC. Use the ESP-IDF 5.x `i2c_master` driver, never the legacy `driver/i2c.h`.
- **Locking.** The driver locks per transaction. A read-modify-write needs its own lock only if two tasks talk to the same chip.
- **Timeouts.** Touch is read in the LVGL task, so other transfers should use short timeouts (20-50 ms). After repeated timeouts, reset the bus (`i2c_master_bus_reset`) and skip that poll.
