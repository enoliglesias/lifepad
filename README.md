# Lifepad

A life counter for Magic: The Gathering (Commander, Standard, ...) running on a Waveshare ESP32-S3-Touch-LCD-4 (480x480 capacitive touch).

https://www.waveshare.com/esp32-s3-touch-lcd-4.htm?sku=28154

Built with C and [LVGL](https://lvgl.io/). The UI can be developed on a PC with a desktop simulator before the hardware is available.

## Layout

- `core/`: hardware-independent game logic and LVGL screens, plus unit tests.
- `sim/`: desktop simulator (SDL2 window, mouse acts as touch).
- `firmware/`: ESP-IDF project for the board (not started yet).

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

MIT, see [LICENSE](LICENSE).
