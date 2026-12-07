---
title: System Context
status: active
---

# System Context

Lifepad is a life counter for Magic: The Gathering (Commander, Standard, ...) that runs on a Waveshare ESP32-S3-Touch-LCD-4 Rev 4.0 (480x480 capacitive touch display; [wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-4)). The same UI runs in a desktop simulator, where most of the development happens.

## C4 level 1: context

- **Players** tap the touch screen to track life, turns, counters and the Monarch, to roll dice or flip a coin, and to review a game summary and declare the winner. No accounts or outside network are involved (the only network is the board's own, below); the game, its statistics, its change history, the best-of-three score, the settings and the playgroup records are kept in local storage (a file in the simulator, NVS on the board; see [persistence](../domain/persistence.md)); with a microSD card (or the simulator's `sdcard/` folder) also a CSV archive of finished games and a text copy of the settings ([archive](../domain/archive.md), [backup](../domain/backup.md)).
- **A phone** can join the network the board opens while Settings → Wi-Fi is shown, and use the companion page it serves: names, settings, records, the game archive, the system status and firmware updates ([companion](companion.md)).
- **Lifepad** is the only system. It has no external services and never joins another network.

## C4 level 2: containers

| Container | Folder | Role |
|---|---|---|
| Core library | `core/` | Game logic and formats (`lifepad_core`) and LVGL screens (`lifepad_ui`). Hardware-independent C11. |
| Desktop simulator | `sim/` | SDL2 window plus mouse-as-touch, hosting the core. The main development target. |
| Firmware | `firmware/` | ESP-IDF project for the board: display, touch, backlight, the buzzer, the microSD card, the LVGL port, the Wi-Fi access point with the companion page's web server, and the Bluetooth LE remote, hosting the core (see [firmware](firmware.md), [companion](companion.md)). |

The simulator and the firmware both call `lp_ui_create()` with a `lp_game_t`, a `lp_settings_t`, optional platform hooks (`lp_ui_platform_t`: backlight, load, save, read_battery, load_records, save_records, read_time, play_sound, read_power_key, power_off, archive_game, load_backup, save_backup, wifi_start, wifi_stop, read_wifi, wifi_same, read_remote, remote_search, remote_search_stop, remote_pair, remote_forget, and `build_date`, a string) and a random seed. The firmware passes `set_backlight`, `play_sound`, the four storage hooks (NVS), the four Wi-Fi hooks, `read_time` (the PCF85063 clock), `read_battery` (the voltage through the CH32), `read_power_key` (GPIO16), `power_off` (when the `lp_power` task started), the five remote hooks (when the `lp_remote` task started), the app description's build date and, with a microSD card, the archive and backup hooks; the simulator passes fake Wi-Fi hooks (no network), a fake remote (F8 is its button), the computer's local time, `__DATE__`, F9 as the power key and a `power_off` that closes the window after 1.5 s; the measurements still to take are in `firmware/README.md`. Board-specific code (display, touch, backlight, buzzer, battery, power key and hold, microSD, Bluetooth) belongs to `firmware/` only ([ADR 0002](../adr/0002-hardware-independent-core.md), [ADR 0004](../adr/0004-own-board-layer.md)).

## Repository layout

- `core/include/lifepad/`: public headers `game.h`, `format.h`, `settings.h`, `dice.h`, `stats.h`, `history.h`, `match.h`, `save.h`, `battery.h`, `records.h`, `sound.h`, `archive.h`, `backup.h`, `wifi.h`, `update.h`, `shots.h`, `clock.h`, `export.h`, `power.h`, `remote.h`, `text.h`, `ui.h` (also `LP_SCREEN_W` / `LP_SCREEN_H`, 480x480).
- `core/src/`: logic in `game.c`, `format.c`, `settings.c`, `dice.c`, `stats.c`, `history.c`, `match.c`, `save.c`, `battery.c`, `records.c`, `text.c`, `sound.c`, `archive.c`, `backup.c`, `wifi.c`, `update.c`, `shots.c`, `clock.c`, `export.c`, `power.c`, `remote.c`; screens in `ui*.c` (see [screens](screens.md)).
- `core/lv_conf_common.h`: the LVGL options shared by the simulator and the firmware.
- `core/assets/`: generated fonts and icons (`lp_assets.h`; the coin's mana symbols come from the Mana font, see [ADR 0003](../adr/0003-generated-fonts-and-icons.md)) and the license `OFL.txt` with the copyright lines of Montserrat and the Mana font.
- `tools/`: `gen_fonts.py` and `gen_icons.py`, which regenerate `core/assets/` ([ADR 0003](../adr/0003-generated-fonts-and-icons.md)).
- `companion/index.html`: the companion page the board serves over Wi-Fi (one file, both languages; [companion](companion.md)). `scripts/companion_mock.py` serves it with a fake API for development.
- `design/mockups.html`: screen sketches and the user guide. With `?demo=2`, `3` or `4` (and `&lang=es`) it shows only one live table scaled to the window, which the project page embeds.
- `design/design-rules.md`: the design rules, tokens and player palette every screen follows.
- `design/brand/`: the logo and wordmark as one-color and color SVGs (paths only), for use outside the app.
- `core/tests/`: `test_game.c`, `test_format.c`, `test_settings.c`, `test_dice.c`, `test_stats.c`, `test_history.c`, `test_match.c`, `test_save.c`, `test_battery.c`, `test_records.c`, `test_text.c`, `test_sound.c`, `test_archive.c`, `test_backup.c`, `test_wifi.c`, `test_update.c`, `test_shots.c`, `test_clock.c`, `test_export.c`, `test_power.c`, `test_remote.c`, CTest tests named `game`, `format`, `settings`, `dice`, `stats`, `history`, `match`, `save`, `battery`, `records`, `text`, `sound`, `archive`, `backup`, `wifi`, `update`, `shots`, `clock`, `export`, `power`, `remote`.
- `sim/`: `main.c`, `lv_conf.h`, `CMakeLists.txt` (the top-level CMake project of the simulator build).
- `firmware/`: the ESP-IDF project (`CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv`, `dependencies.lock`, `main/`, `components/lifepad/`); see [firmware](firmware.md).
- `scripts/sim.ps1` (Windows) and `scripts/sim.sh` (Linux, macOS): configure, build, test and launch the simulator.
- `scripts/board_shot.py`: a screenshot of the board over the USB cable, as a PNG ([firmware](firmware.md), USB link).
- `scripts/board_time.py`: sets the board's clock to the computer's local time over the USB cable ([firmware](firmware.md), Clock).
- `web/`: the project page (`index.html`, `site.css`, `site.js`, the logo and simulator screenshots in English and Spanish under `img/`, and `firmware/manifest.json` for the ESP Web Tools install button). `scripts/build_site.py` assembles it into `build/site` with `design/mockups.html` as `guide.html` and, when `firmware/build` holds a build, the bootloader, partition table, initial `otadata` and app for the install button.
- `.github/workflows/`: `ci.yml` (on every push and pull request: the simulator and tests on Windows, Linux and macOS, and the firmware with ESP-IDF v5.5.6 and its single image as an artifact), `pages.yml` (on `main`: builds the firmware and the site and deploys them to GitHub Pages) and `release.yml` (on a `v*` tag: a GitHub release with `lifepad-esp32s3.bin`).

## Dependencies

- LVGL 9.2.2 and SDL2 2.30.9, downloaded by CMake `FetchContent` at configure time and pinned by URL (simulator).
- ESP-IDF v5.5.6 and the managed components listed in [firmware](firmware.md), pinned in `firmware/main/idf_component.yml` (firmware).
- Montserrat v7.222 (SIL OFL 1.1), only as the source of the generated fonts in `core/assets/`.
- Mana font v1.18.0 (github.com/andrewgioia/mana, SIL OFL 1.1), only as the source of the coin's two symbols, whose SVG path data is embedded in `tools/gen_icons.py`; the symbols are (c) Wizards of the Coast.
- Under MSVC, LVGL is built as a DLL (`lvgl.dll`, next to the simulator executable) because its CMake marks global data `dllimport` for MSVC consumers; elsewhere it is a static library. SDL2 is linked statically and needs the X11 or Wayland headers on Linux.
- Toolchains: Visual Studio Build Tools 2022 (MSVC, CMake, Ninja) on Windows, GCC or Clang with CMake and Ninja on Linux and macOS, for the simulator; ESP-IDF v5.5.6 for the firmware.
- The project page loads Montserrat from Google Fonts and ESP Web Tools 10.4.0 from unpkg; neither is part of the device.

## Build targets and tests

- `lifepad_core` and `lifepad_ui` (static libraries; `lifepad_ui` also compiles `core/assets/`), `lifepad_sim` (executable), `test_game`, `test_format`, `test_settings`, `test_dice`, `test_stats`, `test_history`, `test_match`, `test_save`, `test_battery`, `test_records`, `test_text`, `test_sound`, `test_archive`, `test_backup`, `test_wifi`, `test_update`, `test_shots`, `test_clock`, `test_export`, `test_power`, `test_remote` (executables).
- The firmware app (`idf.py build`), with the `lifepad` component built from `core/`.
- The project's own targets build with warnings as errors (`/W4 /WX` on MSVC, `-Wall -Wextra -Werror` elsewhere, the firmware's `main` and `lifepad` components included). LVGL, SDL2 and the ESP-IDF components are not held to that.
- Tests cover the logic modules (game, formats, settings, dice, stats, history, match, save, battery, records, sound, archive, backup, wifi, update, shots, clock, export, power) and the text table only; the UI is checked by running the simulator.
