---
title: Development Workflow & TDD Protocol
status: active
---

# Development Workflow & TDD Protocol

## TDD cycle
Every feature or fix follows Red -> Green -> Refactor:
1. **RED**: failing test in `core/tests/` (own `CHECK` macro, since `assert` is compiled out in Release).
2. **GREEN**: minimal code in `core/src/`.
3. **REFACTOR**: clean up with tests green.

Logic that touches the display, touch or the OS stays out of `core/` so it remains testable on the host.

## Quality gates (`c-check`)
All must pass with zero warnings in the project's own code:
- Build (`cmake --build build`): `lifepad_core`, `lifepad_ui`, `lifepad_sim` and the `test_*` executables use `/W4 /WX` on MSVC (`-Wall -Wextra -Werror` elsewhere).
- `ctest --test-dir build --output-on-failure`.
- Firmware: `idf.py build` from `firmware/`, with no warnings from `main` or the `lifepad` component (both build with `-Wall -Wextra -Werror`).

## Building and running the simulator (Windows)
`.\scripts\sim.ps1` from any PowerShell loads the MSVC environment (through a temporary batch file, because nested quotes break `cmd /c` on paths with spaces), configures on first run, builds, runs the tests and launches `build\bin\lifepad_sim.exe`. First configure downloads LVGL and SDL2.

Ninja tracks header dependencies through the compiler's `/showIncludes` prefix, which CMake detects when it first configures. A localized MSVC prints it in the console's code page ("Nota: inclusión del archivo:" in Spanish), so configure and build from the same kind of console, as the script does in one batch file. When they differ the prefix never matches, a header change does not rebuild the files that include it, old struct layouts get linked and MSVC's run-time checks stop the tests (`rules.ninja` shows the detected `msvc_deps_prefix`, and `ninja -C build -t deps <object>` lists no headers). Fix it by deleting `build\CMakeFiles\<cmake version>` and configuring again from the console that builds.

By hand, from a Developer PowerShell: `cmake -S sim -B build -G Ninja`, `cmake --build build`, `ctest --test-dir build`.

## Building and flashing the firmware (Windows)
Install ESP-IDF v5.5.6 with Espressif's offline installer, open its "ESP-IDF 5.5 PowerShell" (or CMD) and, from `firmware/`:

- `idf.py build`. The first build downloads the managed components into `firmware/managed_components/` (pinned in `main/idf_component.yml`, locked in `dependencies.lock`) and generates `sdkconfig` from `sdkconfig.defaults`.
- `idf.py -p COM3 flash monitor` flashes over the board's USB-C (the ESP32-S3's own USB; the COM number may differ) and opens the log. `Ctrl+]` leaves the monitor.
- If the port disappears (a crash loop on the USB pins), hold BOOT, press RESET and release BOOT: the board waits in download mode.

After changing `sdkconfig.defaults`, delete `firmware/sdkconfig` (or run `idf.py fullclean`) so the new defaults apply; `idf.py menuconfig` changes only the local `sdkconfig`.

## Regenerating fonts and icons
`python tools/gen_fonts.py <dir with Montserrat-Medium.ttf, Montserrat-Bold.ttf and Montserrat-ExtraBold.ttf>` and `python tools/gen_icons.py` rewrite `core/assets/`. They need Python 3 with Pillow; the TTFs come from Montserrat release v7.222. Commit the regenerated C files.

## Gotchas
- The simulator runs with the LVGL pool planned for the board (`LV_MEM_SIZE` in `sim/lv_conf.h`: 1 MB in a 32-bit build, 1.6 MB in a 64-bit one) and renders in partial mode like the board, so a feature that runs out of LVGL memory fails on the PC first: usually a black window or missing objects, with no error. The SDL driver allocates its draw buffers outside the pool. A 32-bit build (an x86 developer prompt, `vcvarsamd64_x86.bat`) gives the board's numbers.
- Ninja does not see changes to `sim/lv_conf.h` or `core/lv_conf_common.h` inside the LVGL build: after editing either, run `cmake --build build --clean-first`, or the old `lvgl.dll` stays (for example without newly enabled fonts, which then fail to link).
- LVGL must be built as a DLL under MSVC (see [system context](../architecture/system-context.md)).
- The simulator shows the computer's own battery (none on a desktop). To see the other states, set `LIFEPAD_BATTERY` before launching it: a whole percent from 0 to 100, with a trailing `+` for external power (`$env:LIFEPAD_BATTERY = "12"`, `"47+"`); anything else, such as `none`, means no battery. While set it replaces the real reading.
- The simulator restores `lifepad.sav` (game and settings) and `lifepad_records.sav` (the playgroup records) from its working directory (the repository root with `scripts/sim.ps1`; git ignores both). Delete them to start from the defaults. A folder `sdcard/` there gives the simulator a microSD card (`sdcard/lifepad/GAMES.CSV` and `SETTINGS.TXT`; git ignores it). With a `SETTINGS.TXT` that differs from the defaults, deleting `lifepad.sav` brings up the restore offer at boot.
- When `lp_settings_t`, `lp_game_t`, `lp_stats_t`, `lp_history_t`, `lp_match_t` or `lp_save_t` change layout, `core/src/save.c` stops building: bump `LP_SAVE_VERSION` and update the expected size there. Older saves are then discarded, settings included, unless `save.c` migrates them (version 12 loads with Sound off; see [persistence](../domain/persistence.md)). Likewise `core/src/records.c` stops building when `lp_records_save_t` changes layout (also through `LP_NAME_SIZE`, `LP_OUT_COUNT` or `LP_MAX_PLAYERS`): bump `LP_RECORDS_VERSION` and update its size; older records are then discarded, never the game.

## Knowledge sync (`sync-knowledge`)
Update `knowledge/` to the target state before implementing code that changes architecture, data structures or behavior.

## Constraints
- Git history and remote operations only happen on explicit request from the repository owner.
