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

## Quality gates
All must pass with zero warnings in the project's own code:
- Build (`cmake --build build`): `lifepad_core`, `lifepad_ui`, `lifepad_sim` and the `test_*` executables use `/W4 /WX` on MSVC (`-Wall -Wextra -Werror` elsewhere).
- `ctest --test-dir build --output-on-failure`.
- Firmware: `idf.py build` from `firmware/`, with no warnings from `main` or the `lifepad` component (both build with `-Wall -Wextra -Werror`).
- GitHub Actions (`.github/workflows/ci.yml`) runs the same build and tests on Windows (MSVC), Linux (GCC) and macOS (Clang), and the firmware build, on every push and pull request.

## Building and running the simulator
`.\scripts\sim.ps1` from any PowerShell loads the MSVC environment (through a temporary batch file, because nested quotes break `cmd /c` on paths with spaces), configures on first run, builds, runs the tests and launches `build\bin\lifepad_sim.exe`. First configure downloads LVGL and SDL2.

Ninja tracks header dependencies through the compiler's `/showIncludes` prefix, which CMake detects when it first configures. A localized MSVC prints it in the console's code page ("Nota: inclusión del archivo:" in Spanish), so configure and build from the same kind of console, as the script does in one batch file. When they differ the prefix never matches, a header change does not rebuild the files that include it, old struct layouts get linked and MSVC's run-time checks stop the tests (`rules.ninja` shows the detected `msvc_deps_prefix`, and `ninja -C build -t deps <object>` lists no headers). Fix it by deleting `build\CMakeFiles\<cmake version>` and configuring again from the console that builds.

By hand, from a Developer PowerShell: `cmake -S sim -B build -G Ninja`, `cmake --build build`, `ctest --test-dir build`.

On Linux and macOS, `./scripts/sim.sh` does the same with the system compiler (a Debug build). Linux needs `build-essential cmake ninja-build libx11-dev libxext-dev` (Debian, Ubuntu) for SDL2's window; macOS the Xcode command line tools, CMake and Ninja.

## Building and flashing the firmware
Install ESP-IDF v5.5.6 (Espressif's offline installer on Windows, opening its "ESP-IDF 5.5 PowerShell"; `export.sh` on Linux and macOS) and, from `firmware/`:

- `idf.py build`. The first build downloads the managed components into `firmware/managed_components/` (pinned in `main/idf_component.yml`, locked in `dependencies.lock`) and generates `sdkconfig` from `sdkconfig.defaults`.
- `idf.py -p PORT flash monitor` flashes over the board's USB-C (the ESP32-S3's own USB: `COM3` or similar on Windows, `/dev/ttyACM0` on Linux) and opens the log. `Ctrl+]` leaves the monitor.
- `idf.py merge-bin -o lifepad-esp32s3.bin` joins bootloader, partition table, `otadata` and app into one image for address 0 (`build/lifepad-esp32s3.bin`), which ends before the `lp_state` partition and so keeps the saves. The companion page's update takes the same file ([companion](../architecture/companion.md), Updating the firmware).
- Updating over Wi-Fi: Settings → Wi-Fi on the board, join from a phone or a computer, System → Choose a firmware file, then Install. `lifepad.bin` from `build/` works as well as the merged image. A change to `partitions.csv` or the bootloader's options still needs a USB flash. `idf.py app-flash` writes only `ota_0` and leaves `otadata`: on a board running `ota_1` the old app keeps booting, so use `idf.py flash`.
- A screenshot of the board over the cable: `python scripts/board_shot.py COM3 shot.png` with ESP-IDF's Python (it needs pyserial), while nothing else holds the port (close `idf.py monitor`). It is the screen as it is, at 480x480, to compare with `design/mockups.html` and the simulator.
- Setting the board's clock over the cable: `python scripts/board_time.py COM3` sends the computer's local time (the companion page also sets it when it opens).
- If the port disappears (a crash loop on the USB pins), hold BOOT, press RESET and release BOOT: the board waits in download mode.

After changing `sdkconfig.defaults`, delete `firmware/sdkconfig` (or run `idf.py fullclean`) so the new defaults apply; `idf.py menuconfig` changes only the local `sdkconfig`.

## The companion page

- `companion/index.html` is the page the board serves over Wi-Fi ([companion](../architecture/companion.md)). To work on it without the board, run `python scripts/companion_mock.py` and open `http://localhost:8080/`: it serves the page with a fake API (sample settings, records, status and log) and prints what the page sends. `?lang=es` switches the fake pad to Spanish. A firmware upload is checked like the board's first bytes and written nowhere; `--update-error bad-image` (or `too-big`, `busy`, `flash`) makes a good one fail, and `--rolled-back 0.3.1` shows the rollback notice. The fake pad's clock follows the computer's until the page sets it; `--clock-unset` starts it unset, so the page sets it when it opens.
- The firmware build gzips and embeds it, so a change to the page needs a firmware build to reach the board.

## Releases and the project page
- A release is a tag `vX.Y.Z` pushed after `UI_VERSION` (`core/src/ui_internal.h`, shown on About, and the app's version the companion page compares) is set to the same number: `release.yml` builds the firmware and publishes `lifepad-esp32s3.bin` on a GitHub release, for esptool and for the update from the companion page.
- The project page publishes from `main` through `pages.yml` once the repository's Pages source is "GitHub Actions". To preview it, run `python scripts/build_site.py` (after `idf.py build` for a working install button) and `python -m http.server -d build/site`.
- The page is served at `https://lifepad.enoliglesias.dev/`: the custom domain is set in the repository's Pages settings (deployments through Actions need no `CNAME` file), and the DNS holds a `CNAME` from `lifepad` to `enoliglesias.github.io`, not proxied, so that GitHub can issue the HTTPS certificate. The old `enoliglesias.github.io/lifepad/` address redirects to it.
- The page's screenshots (`web/img/shots/<scene>-<en|es>.webp`) are simulator captures at 480x480. Retake them when a screen they show changes.

## Regenerating fonts and icons
`python tools/gen_fonts.py <dir with Montserrat-Medium.ttf, Montserrat-Bold.ttf and Montserrat-ExtraBold.ttf>` and `python tools/gen_icons.py` rewrite `core/assets/`. They need Python 3 with Pillow; the TTFs come from Montserrat release v7.222. Commit the regenerated C files.

## Gotchas
- The simulator runs with the LVGL pool planned for the board (`LV_MEM_SIZE` in `sim/lv_conf.h`: 1 MB in a 32-bit build, 1.6 MB in a 64-bit one) and renders in partial mode like the board, so a feature that runs out of LVGL memory fails on the PC first: usually a black window or missing objects, with no error. The SDL driver allocates its draw buffers outside the pool. A 32-bit build (an x86 developer prompt, `vcvarsamd64_x86.bat`) gives the board's numbers.
- Ninja does not see changes to `sim/lv_conf.h` or `core/lv_conf_common.h` inside the LVGL build: after editing either, run `cmake --build build --clean-first`, or the old `lvgl.dll` stays (for example without newly enabled fonts, which then fail to link).
- LVGL must be built as a DLL under MSVC (see [system context](../architecture/system-context.md)).
- The simulator has a fake Wi-Fi: Settings → Wi-Fi comes on with a fixed network and no server. Set `LIFEPAD_WIFI_PHONES` (a number) to see the phones chip count them, `LIFEPAD_WIFI_SAME=1` to start with Same password every time on, and `LIFEPAD_WIFI_UPDATE` (a percent, `restart` or `failed`) to see a firmware update's states.
- The simulator shows the computer's own battery (none on a desktop). To see the other states, set `LIFEPAD_BATTERY` before launching it: a whole percent from 0 to 100, with a trailing `+` for external power (`$env:LIFEPAD_BATTERY = "12"`, `"47+"`); anything else, such as `none`, means no battery. While set it replaces the real reading.
- The simulator has a fake Bluetooth remote: Settings → Remote finds two remotes and pairs the one picked, and F8 is the paired remote's button. `LIFEPAD_REMOTE` (`connected`, `asleep` or `failed`) starts it in that state ([remote](../domain/remote.md)).
- F9 is the board's power key in the simulator: a tap sleeps or wakes the screen, a 2 s hold shows Switching off and closes the simulator 1.5 s later. `LIFEPAD_BATTERY=0` opens the battery empty card after about 10 s, and its countdown closes the simulator too.
- The simulator restores `lifepad.sav` (game and settings) and `lifepad_records.sav` (the playgroup records) from its working directory (the repository root with `scripts/sim.ps1`; git ignores both). Delete them to start from the defaults. A folder `sdcard/` there gives the simulator a microSD card (`sdcard/lifepad/GAMES.CSV` and `SETTINGS.TXT`; git ignores it). With a `SETTINGS.TXT` that differs from the defaults, deleting `lifepad.sav` brings up the restore offer at boot.
- When `lp_settings_t`, `lp_game_t`, `lp_stats_t`, `lp_history_t`, `lp_match_t` or `lp_save_t` change layout, `core/src/save.c` stops building: bump `LP_SAVE_VERSION` and update the expected size there. Older saves are then discarded, settings included, unless `save.c` migrates them (version 12 loads with Sound off; see [persistence](../domain/persistence.md)). Likewise `core/src/records.c` stops building when `lp_records_save_t` changes layout (also through `LP_NAME_SIZE`, `LP_OUT_COUNT` or `LP_MAX_PLAYERS`): bump `LP_RECORDS_VERSION` and update its size; older records are then discarded, never the game.

## Knowledge sync
Update `knowledge/` to the target state before implementing code that changes architecture, data structures or behavior.

## Constraints
- Git history and remote operations only happen on explicit request from the repository owner.
