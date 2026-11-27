# Firmware

ESP-IDF project for the Waveshare ESP32-S3-Touch-LCD-4 **Rev 4.0**. It runs the screens of `core/` on the board through `lp_ui_create()`, like the simulator. The design (connections, boot sequence, tasks, memory) is in [knowledge/architecture/firmware.md](../knowledge/architecture/firmware.md).

## Requirements

- **ESP-IDF v5.5.6** (Espressif's offline installer on Windows). Other versions are untested.
- The board's USB-C goes straight to the ESP32-S3 (USB Serial/JTAG), so no driver is needed.

## Build and flash

From this folder, in the "ESP-IDF 5.5 PowerShell" (or CMD):

```powershell
idf.py build
idf.py -p COM3 flash monitor
```

- **First build.** It downloads the managed components (`main/idf_component.yml`, locked in `dependencies.lock`) and creates `sdkconfig` from `sdkconfig.defaults`.
- **Defaults.** Delete `sdkconfig` after changing `sdkconfig.defaults`.
- **Monitor.** `Ctrl+]` leaves it.
- **Lost port.** If the port disappears, hold BOOT, press RESET and release BOOT, then flash again.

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
- **Stacks.** Log `uxTaskGetStackHighWaterMark()` for `taskLVGL` (12 KB) after the dice, the coin and the rotated sheets, and for `lp_board` (3 KB).
- **Boot time.** Once the hardware is trusted, `CONFIG_SPIRAM_MEMTEST=n` skips the 8 MB PSRAM test at boot.
- **Flash writes.** Once saving exists, save every 100 ms while the flipped panels and the dice animate, and watch for drift or tearing. Code and read-only data already run from PSRAM, and the panel's interrupt is IRAM-safe.

### Persistence (NVS)

See `knowledge/domain/persistence.md`.

- **Partition.** Add a dedicated NVS partition (for example `lp_state`, 0x10000 = 16 pages) and call `nvs_flash_init_partition` before `lp_ui_create`. On `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND`, erase it and accept that the save is lost.
- **`load`.** Read the stored length first (`nvs_get_blob(handle, key, NULL, &len)`) and return false unless it equals `sizeof(lp_save_t)`, then read the blob.
- **`save`.** Never write from the LVGL task, since an NVS page erase can block for tens to hundreds of ms.
  - Copy the blob into a static buffer.
  - Hand it to a low-priority task on core 0 with `xQueueOverwrite` on a length-1 queue, and return true.
  - That task owns one NVS handle, runs `nvs_set_blob` plus `nvs_commit`, and retries the latest blob on failure.
- **Records.** The playgroup records are a second blob (`load_records` / `save_records`, about 3 KB) under their own key, written by the same task.
- **Timing.** Optionally delay saves until `lv_display_get_inactive_time()` is at least 2 s (at most about 10 s), so writes fall between taps.
- **Wear.** The game blob is 1476 bytes, about 47 NVS entries per write, so a page fills every 2 to 3 writes.
  - On 16 pages (100k erase cycles) that is about 4 M writes.
  - That lasts about 3,500 hours at one save every 3 s, and about 35,000 hours at one every 30 s.
- **Versions.** A firmware update that bumps `LP_SAVE_VERSION` discards the saved names and settings along with the game. Before the first release, store settings and game under separate keys and migrate the settings.

### Clock

- **The chip.** The PCF85063 is at 0x51 on the shared I2C bus. Its backup cell is rechargeable (an ML1220) and plugs into the 1.25 mm `BAT1` header.
- **Local time.** Keep the clock in local time, since the UI shows dates with no time zone. At boot, read it from a task (not from LVGL) and set the system clock.
- **`read_time`.** It returns that wall clock, or false while the clock has never been set (the chip's oscillator-stop flag), so games show as "Game N" until then.
- **Setting it.** Setting the time needs a screen or the serial console; to be designed.

### Battery

There is no SW6106 on this board, and so no light-load cut-off to work around.

- **Level.** The CH32's 10-bit ADC reads the battery through a 1/3 divider: volts = raw x 3.3 / 1023 x 3. The percent has to come from a discharge curve for a 1-cell LiPo, smoothed over several readings, since the backlight's load lowers the voltage.
- **Charging.** The ETA6098's status line (CH32 EXIO0) is low while charging. On USB with a full battery it reads the same as running on battery, so `external_power` needs another hint: the voltage, or the USB Serial/JTAG connection.
- **Power hold.** `SYS_EN` (CH32 EXIO5) has to stay high, or the board switches off when it runs on battery. The boot raises it right after finding the CH32; check on battery that a restart (`esp_restart()`, a panic) does not switch the board off. The power key is sensed on GPIO16 (`SYS_OUT`); what a press should do is not designed yet.
- **Reading task.** A low-priority task on core 0 (it can be `lp_board`) reads every 1-5 s and keeps the last reading.
  - `read_battery` only copies it under a `portMUX` critical section, and never takes the LVGL lock.
  - It keeps the last good reading through 2-3 minutes of failed reads, then returns false.
  - Take one reading before `lp_ui_create`, so the indicators show from the start.
- **The cells.** The main cell is an EEMB 103454, 2000 mAh, with a JST PH2.0 plug for header J1. Check both connectors' polarity against the silkscreen before plugging them in, and watch the first charge.

### I2C

- **One bus, one driver.** Every chip shares one bus: touch, the CH32, the RTC. Use the ESP-IDF 5.x `i2c_master` driver, never the legacy `driver/i2c.h`.
- **Locking.** The driver locks per transaction. A read-modify-write needs its own lock only if two tasks talk to the same chip.
- **Timeouts.** Touch is read in the LVGL task, so other transfers should use short timeouts (20-50 ms). After repeated timeouts, reset the bus (`i2c_master_bus_reset`) and skip that poll.
