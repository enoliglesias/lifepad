---
title: System Context
status: active
---

# System Context

Lifepad is a life counter for Magic: The Gathering (Commander, Standard, ...) that runs on a Waveshare ESP32-S3-Touch-LCD-4 (480x480 capacitive touch display). Until the board is available, the same UI runs in a desktop simulator.

## C4 level 1: context

- **Players** tap the touch screen to change life totals. No network, accounts or storage are involved.
- **Lifepad** is the only system. It has no external services.

## C4 level 2: containers

| Container | Folder | Role |
|---|---|---|
| Core library | `core/` | Game logic and formats (`lifepad_core`) and LVGL screens (`lifepad_ui`). Hardware-independent C11. |
| Desktop simulator | `sim/` | SDL2 window plus mouse-as-touch, hosting the core. The development target today. |
| Firmware | `firmware/` | ESP-IDF project for the board. Not started: only a README with the plan. |

The simulator and the firmware both call `lp_ui_create()` with a `lp_game_t`. Board-specific code (display, touch, backlight) belongs to `firmware/` only ([ADR 0002](../adr/0002-hardware-independent-core.md)).

## Repository layout

- `core/include/lifepad/`: public headers `game.h`, `format.h`, `ui.h` (also `LP_SCREEN_W` / `LP_SCREEN_H`, 480x480).
- `core/src/`: `game.c`, `format.c`, `ui.c`.
- `core/tests/`: `test_game.c` and `test_format.c`, CTest tests named `game` and `format`.
- `sim/`: `main.c`, `lv_conf.h`, `CMakeLists.txt` (the top-level CMake project of the simulator build).
- `scripts/sim.ps1`: configure, build, test and launch the simulator from any PowerShell.

## Dependencies

- LVGL 9.2.2 and SDL2 2.30.9, downloaded by CMake `FetchContent` at configure time and pinned by URL.
- LVGL is built as a DLL (`lvgl.dll`, next to the simulator executable) because its CMake marks global data `dllimport` for MSVC consumers. SDL2 is linked statically.
- Toolchain on Windows: Visual Studio Build Tools 2022 (MSVC, CMake, Ninja).

## Build targets and tests

- `lifepad_core` and `lifepad_ui` (static libraries), `lifepad_sim` (executable), `test_game` and `test_format` (executables).
- The project's own targets build with warnings as errors (`/W4 /WX` on MSVC, `-Wall -Wextra -Werror` elsewhere). LVGL and SDL2 are not held to that.
- Tests cover the game logic and formats only; the UI is checked by running the simulator.
