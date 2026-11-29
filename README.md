# Lifepad

A life counter for Magic: The Gathering (Commander, Standard, ...) running on a Waveshare ESP32-S3-Touch-LCD-4 (480x480 capacitive touch).

- Product page: https://www.waveshare.com/esp32-s3-touch-lcd-4.htm?sku=28154
- Wiki (pinout, schematics per board version, demos, FAQ): https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-4
- Rev 4.0 schematic, examples and board support package: https://github.com/waveshareteam/ESP32-S3-Touch-LCD-4

Built with C and [LVGL](https://lvgl.io/). The UI is developed on a PC with a desktop simulator and runs unchanged on the board.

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
- Player colors, hold step, brightness, dim and sleep settings.
- With a microSD card: a CSV archive of every finished game, and a text copy of the settings and saved names that survives firmware updates (Settings → microSD card → Restore).
- Optional sound on the board's buzzer: Off (the default), Alerts (reminders, players out, a fanfare for the winner) or All (also End turn, First player, holds, dice and coin).
- The game and the settings are saved a few seconds after each change, so a game survives a power loss, and the records apart from them (the simulator keeps them in `lifepad.sav` and `lifepad_records.sav` in its working directory).

[`design/mockups.html`](design/mockups.html) has interactive sketches of every screen and the full guide to the gestures.

## Layout

- `core/`: hardware-independent game logic and LVGL screens, plus unit tests. `core/assets/` holds generated fonts, icons and the dice and coin images.
- `sim/`: desktop simulator (SDL2 window, mouse acts as touch).
- `firmware/`: ESP-IDF project for the board (Rev 4.0): display, touch, backlight, buzzer, saving in NVS, the microSD card and the LVGL port; the clock and the battery are still to come. See [firmware/README.md](firmware/README.md).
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

MIT, see [LICENSE](LICENSE). The generated fonts in `core/assets/` are derived from Montserrat, under the SIL Open Font License 1.1 ([core/assets/OFL.txt](core/assets/OFL.txt)). The coin's black and white mana symbols come from the [Mana font](https://github.com/andrewgioia/mana) by Andrew Gioia, under the same license (copyright line in the same file).

Lifepad is unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. Portions of the materials used are property of Wizards of the Coast. © Wizards of the Coast LLC.
