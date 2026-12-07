# Lifepad

A life counter for Magic: The Gathering (Commander, Standard, ...) that lies in the middle of the table: a 4-inch, 480x480 touch screen that every player reads and taps from their own side. It runs on the Waveshare ESP32-S3-Touch-LCD-4, a ready-made board with no soldering needed.

![A four-player Commander game on Lifepad](web/img/shots/c4-en.webp)

**Project page:** <https://lifepad.enoliglesias.dev/>. It has a live demo, the full guide, every screen and a button that installs the firmware from the browser.

## Features

- Standard (20 life, 2 players) and Commander (40 life, 2 to 4 players).
- Tap the darker or brighter half of a panel to lose or gain life; hold for steps of 5 (or 1 or 10, in Settings). A pill shows the running change.
- Turns that pass clockwise, a random first player, the Monarch, commander damage, commander tax (a tap per cast) and optional poison.
- Players at 0 life, 10 poison or 21 commander damage fade out and are skipped, with a tap to keep them in.
- Best of three for Standard 1v1: a switch on the Play page, two circles per player that fill as games are won, and Next game with the loser starting.
- Hold a player's name to concede, lose another way, or win with an alternate win; the Monarch passes on when its holder leaves.
- A turn timer on the center hub (on by default).
- A history of the last life and counter changes (32 entries; a group change takes one per player) with Undo, and group life changes in one step: drain, each opponent loses, everyone loses or gains.
- A game summary (time per player and turn, life lost and gained, commander damage, eliminations), a winner card when one player is left, End game, and Rematch with a new random first player (Next game or New match in a best of three).
- Player names from a saved list of up to 8, typed once on an on-screen keyboard.
- Playgroup records per saved name: games, wins and win rate, wins per format, average turn, how each player goes out, who beats them most and their streak, plus the group's totals; a best of three counts once.
- Layouts facing each other around the table or all on the same side.
- Dice (d4 to d20, up to five at once) and a coin.
- Player colors, hold step, brightness, dim and sleep settings; English and Spanish, switched instantly.
- With a microSD card: a CSV archive of every finished game, and a text copy of the settings and saved names that survives firmware updates (Settings → microSD card → Restore).
- A companion page for your phone over the pad's own Wi-Fi (Settings → Wi-Fi, two QR codes): edit the saved names and every setting on the phone's keyboard, read the records, download the game archive, see the system's status and log, and install a new firmware. The network is up only while that screen is open, with a new password each time (or, if you turn on Same password every time, one that your own phone or computer remembers), and nothing goes to the internet.
- End the turn with a Bluetooth LE remote, such as a camera shutter or a page turner, paired in Settings → Remote; the press that wakes a sleeping remote counts too.
- Optional sound on the board's buzzer: Off (the default), Alerts (reminders, players out, a fanfare for the winner) or All (also End turn, First player, holds, dice and coin).
- The game and the settings are saved a few seconds after each change, so a game survives a power loss, and the records apart from them.

[`design/mockups.html`](design/mockups.html) has interactive sketches of every screen and the full guide to the gestures.

## Get one running

You need a **Waveshare ESP32-S3-Touch-LCD-4, revision 4.0** ([product page](https://www.waveshare.com/esp32-s3-touch-lcd-4.htm?sku=28154)) and a USB-C cable. A microSD card (FAT16 or FAT32) is optional. Older revisions of the board use different chips and are not supported.

Install the firmware in one of three ways:

1. **From the browser.** Open the [project page](https://lifepad.enoliglesias.dev/#install) in Chrome or Edge on a desktop computer, connect the board and press Install.
2. **With esptool.** Download `lifepad-esp32s3.bin` from the [latest release](https://github.com/enoliglesias/lifepad/releases/latest) and write it at address 0. The saved games are kept near the end of the flash, which the image does not reach, so an update keeps them.

   ```sh
   pip install esptool
   python -m esptool --chip esp32s3 write_flash 0x0 lifepad-esp32s3.bin
   ```

3. **From source**, with ESP-IDF v5.5.6: see [firmware/README.md](firmware/README.md).

If the board is not found, hold BOOT, press RESET, release BOOT and try again.

**Updating without a cable.** Download `lifepad-esp32s3.bin` to your phone or computer, then turn on Settings → Wi-Fi on the pad, join its network, open its page and go to System → Choose a firmware file → Install. The pad checks the file, installs it, restarts by itself and keeps your games; if the new version does not start, it goes back to the previous one. A board running the v0.2.0 release or an older one needs one more install over USB first (any of the ways above), which brings the flash layout this needs.

## Build and run the simulator

The simulator opens the same screens in a window on your computer (the mouse acts as touch). CMake downloads LVGL and SDL2 on the first configure. Each script configures (first run only), builds, runs the tests and launches the simulator.

**Windows.** Requires Visual Studio Build Tools 2022 (MSVC and CMake). From any PowerShell:

```powershell
.\scripts\sim.ps1
```

**Linux.** Requires a C compiler, CMake 3.20 or later, Ninja and the X11 headers (on Debian or Ubuntu: `sudo apt install build-essential cmake ninja-build libx11-dev libxext-dev`).

**macOS.** Requires the Xcode command line tools, CMake and Ninja (`brew install cmake ninja`).

On Linux and macOS:

```sh
./scripts/sim.sh
```

Or step by step (on Windows, from a "Developer PowerShell for VS 2022"):

```sh
cmake -S sim -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
build/bin/lifepad_sim
```

The simulator keeps its game in `lifepad.sav` and `lifepad_records.sav`, and a folder `sdcard/` stands in for the microSD card, all in the folder it runs from. On Windows, LVGL is built as a DLL (`lvgl.dll`, placed next to the executable) because its CMake requires it for MSVC.

## Repository layout

- `core/`: hardware-independent game logic and LVGL screens, plus unit tests. `core/assets/` holds generated fonts, icons and the dice and coin images.
- `sim/`: desktop simulator (SDL2 window, mouse acts as touch).
- `firmware/`: ESP-IDF project for the board (Rev 4.0): display, touch, backlight, buzzer, saving in NVS, the microSD card, the clock, the battery, the power key, the Bluetooth remote and the LVGL port. See [firmware/README.md](firmware/README.md).
- `web/`: the project page. `python scripts/build_site.py` assembles it with the design guide (and the firmware, once built) into `build/site`.
- `tools/`: Python scripts that regenerate `core/assets/`.
- `design/`: screen sketches and user guide (`mockups.html`), the design rules (`design-rules.md`), brand files and the ideas for what comes next (`ideas.md`).
- `knowledge/`: how the code is built: architecture, the data each module owns, and decisions.

## Contributing

Issues and pull requests are welcome. Every change keeps the build free of warnings and the tests passing: GitHub Actions builds and tests the simulator on Windows, Linux and macOS and builds the firmware. A change to a screen starts as a sketch in `design/mockups.html` that follows [design/design-rules.md](design/design-rules.md). Logic changes come with unit tests in `core/tests/`. Where a change alters how the code works, it also updates the matching page in `knowledge/`.

## Authors

Enol Iglesias.

## License

MIT, see [LICENSE](LICENSE). The generated fonts in `core/assets/` are derived from Montserrat, under the SIL Open Font License 1.1 ([core/assets/OFL.txt](core/assets/OFL.txt)). The coin's black and white mana symbols come from the [Mana font](https://github.com/andrewgioia/mana) by Andrew Gioia, under the same license (copyright line in the same file).

Lifepad is unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. Portions of the materials used are property of Wizards of the Coast. © Wizards of the Coast LLC.
