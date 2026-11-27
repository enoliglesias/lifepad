---
title: "ADR 0002: Hardware-independent core shared by simulator and firmware"
status: accepted
---

# ADR 0002: Hardware-independent core shared by simulator and firmware

## Context

The board was not available when development started, and flashing a device is a slow feedback loop even when it is.

## Decision

All game logic and LVGL screens live in `core/` with no hardware, OS or SDL code. The simulator (`sim/`) and, later, the firmware (`firmware/`) are thin hosts that initialize LVGL, create a display and input device, and call `lp_ui_create()`.

## Consequences

- About all of the application can be developed and tested on the PC; the game logic has host unit tests.
- Anything layout-related that depends on LVGL options (fonts, color depth, memory) must be configured equally in both builds: those options live in `core/lv_conf_common.h`, included by `sim/lv_conf.h` and `firmware/main/lv_conf.h`.
- Board-specific work is limited to display, touch and backlight drivers and the LVGL port in `firmware/`.
