# Lifepad

A life counter for Magic: The Gathering (Commander, Standard, ...) running on a Waveshare ESP32-S3-Touch-LCD-4 (480x480 capacitive touch).

https://www.waveshare.com/esp32-s3-touch-lcd-4.htm?sku=28154

Built with C and [LVGL](https://lvgl.io/). The UI can be developed on a PC with a desktop simulator before the hardware is available.

## Features

- Standard (20 life, 2 players) and Commander (40 life, 2 to 4 players).
- Tap the darker or brighter half of a panel to lose or gain life; hold for steps of 10. A pill shows the running change.
- Turns that pass clockwise, a random first player, the Monarch, commander damage and optional poison.
- Layouts facing each other around the table or all on the same side.
- Dice (d4 to d20, up to five at once) and a coin.
- Player colors, brightness, dim and sleep settings.

[`design/mockups.html`](design/mockups.html) has interactive sketches of every screen and the full guide to the gestures.

## Layout

- `core/`: hardware-independent game logic and LVGL screens, plus unit tests. `core/assets/` holds generated fonts and icons.
- `sim/`: desktop simulator (SDL2 window, mouse acts as touch).
- `firmware/`: ESP-IDF project for the board (not started yet).
- `tools/`: Python scripts that regenerate `core/assets/`.
- `design/`: screen sketches and user guide.

## Build and run the simulator (Windows)

Requires Visual Studio Build Tools 2022 (MSVC and CMake). LVGL and SDL2 are downloaded by CMake on the first configure.

From any PowerShell, this configures, builds, tests and launches the simulator:

```powershell
.\scripts\sim.ps1
```

Or manually, from a "Developer PowerShell for VS 2022":

```powershell
cmake -S sim -B build -G Ninja
cmake --build build
ctest --test-dir build
build\bin\lifepad_sim.exe
```

LVGL is built as a DLL (`lvgl.dll`, placed next to the executable) because its CMake requires it for MSVC.

## Authors

Enol Iglesias.

## License

MIT, see [LICENSE](LICENSE). The generated fonts in `core/assets/` are derived from Montserrat, under the SIL Open Font License 1.1 ([core/assets/OFL.txt](core/assets/OFL.txt)).
