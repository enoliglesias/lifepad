---
title: "ADR 0001: Use C with ESP-IDF and LVGL"
status: accepted
---

# ADR 0001: Use C with ESP-IDF and LVGL

## Context

The target is a Waveshare ESP32-S3-Touch-LCD-4 with a 480x480 RGB panel and capacitive touch. The alternatives were C with ESP-IDF and LVGL, or Rust with Slint.

## Decision

Use C (C11) with LVGL as the UI library and ESP-IDF for the firmware.

## Consequences

- The vendor publishes demos in C/ESP-IDF and Arduino with the RGB panel, touch controller and pins already solved; the RGB panel is the riskiest hardware part and Rust support for it is less mature.
- LVGL has a mature desktop simulator (SDL2), which lets the UI be developed before the board arrives.
- Most LVGL documentation and examples are in C.
- Rust and Slint remain possible later, but only the game logic could be ported; the LVGL screens would be rewritten.
