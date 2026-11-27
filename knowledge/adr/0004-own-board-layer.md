---
title: "ADR 0004: Own board layer instead of the vendor's board support package"
status: accepted
---

# ADR 0004: Own board layer instead of the vendor's board support package

## Context

The board is a Waveshare ESP32-S3-Touch-LCD-4 Rev 4.0. Waveshare publishes a board support package for it, `waveshare/esp32_s3_touch_lcd_4` 3.0.0 (Apache License 2.0). It accepts our LVGL 9.2.2.

The package brings up the display, touch and helper controller, but it fixes choices the firmware plan needs to make itself:

- **Fixed buffers.** It gives LVGL one fixed 480x100 px draw buffer and ignores the configuration passed to it.
- **LVGL configuration.** It configures LVGL through Kconfig.
- **Aborts.** It aborts on any driver error (`ESP_ERROR_CHECK`).
- **Reset pin.** It passes a helper-controller pin number as the panel's reset GPIO.

## Decision

The firmware has its own board layer: `firmware/main/board.c` and `display.c`, a few hundred lines.

- **Components.** It is built on the same components the package uses: `esp_lcd_st7701`, `esp_lcd_panel_io_additions`, `esp_lcd_touch_gt911`, `custom_io_expander_ch32v003` and `esp_lvgl_port`.
- **Taken from the package.** The pins and the ST7701 init command table come from the package, credited in the source. The timing is `esp_lcd_st7701`'s 480x480 60 Hz preset.
- **Ours.** The render mode, buffer sizes and places, the LVGL pool, the touch filtering and the error handling are the firmware's own choices.

## Consequences

- **Memory.** Partial mode with a small internal strip and the pool in PSRAM, as in [firmware](../architecture/firmware.md#memory).
- **Errors.** Driver errors at boot are logged, and the board stops cleanly instead of aborting.
- **Shared configuration.** One set of LVGL options, `core/lv_conf_common.h`, is included by both `firmware/main/lv_conf.h` and `sim/lv_conf.h`.
- **Vendor fixes.** Fixes to the package (pins, init commands) are not picked up automatically. Check its changelog when a board issue appears.
