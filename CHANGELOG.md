# Changelog

What changed in each release of Lifepad. Each release on GitHub carries `lifepad-esp32s3.bin`, a single image to flash at address 0 with esptool or the install button on the project page.

## 0.5.0 (2026-12-07)

A Bluetooth remote to end the turn, and a tidier Settings page.

- **Bluetooth remote.** Settings → **Remote** pairs a Bluetooth LE remote, such as a selfie-stick camera shutter. A press ends the active player's turn, and wakes the screen if it sleeps. It only acts on a clear table: no sheet, pick or power card open.
  - A remote that sleeps to save its battery wakes with a press, and that press ends the turn too.
  - The Remote screen shows whether it is connected, its battery and each press, and can forget it or pair another.
  - Bluetooth is off while the Wi-Fi page is on and while no remote is paired.
- **Settings page.** Its eight entries are tiles in two groups: **Game** (Players, Table, Game rules, Display) and **Device** (Wi-Fi, Remote, microSD, Battery). Each one has an arrow and a short line with its setting or state.

From 0.3.0 it installs over Wi-Fi from the companion page's System tab. Saved games and settings are kept.

## 0.4.1 (2026-12-03)

A battery level measured on the board.

- **Battery level.** The level now follows the time left. It comes from two full discharges on the board with the screen on: 6 h 52 min from full at 70 % brightness. The old curve read far too low in the second half: it showed 5 % with half the time still left, and the low-battery alert came about four hours before the battery ran out. The alert at 15 % now leaves about an hour.

## 0.4.0 (2026-12-02)

The pad's clock, the battery and the power key.

- **The pad's clock.**
  - The board keeps the time in its PCF85063 real-time clock, so archived games are dated.
  - A phone sets the clock when it opens the companion page, and the page also has a button for it.
  - With a rechargeable backup cell in the `RTC` header, the time survives switching off.
- **Battery.**
  - The level comes from the battery's voltage, averaged over about 30 s and shown in steps of 5 %. On battery it only goes down, so the screen's or Wi-Fi's load does not make it jump.
  - While a computer is connected, a bolt replaces the number: the board then reads the charger, not the battery.
  - Settings → **Battery** says whether a battery is fitted, since the board cannot tell while USB is plugged in. It is off by default, so a board on USB alone shows nothing about a battery. The screen also shows the level and the voltage, and the companion page can change the setting.
  - Unplugging USB switches the board off, battery or not: press the key to start it on the battery.
- **About** moved to the **i** button beside the Settings title.
- **Power key.**
  - A tap puts the screen to sleep or wakes it.
  - A 2 s hold saves the game and switches the board off. On USB, where the board cannot cut its own power, it sleeps until the key is pressed again.
- **Low battery**, with Settings → Battery on.
  - The alert sounds once at 15 %.
  - At 0 % a card counts down 10 s and switches the board off before the battery is empty.
  - After 30 minutes asleep on battery, the board switches off by itself.
- The project page works better on phones and with the keyboard.

From 0.3.0 it installs over Wi-Fi from the companion page's System tab. Saved games and settings are kept, with Settings → Battery off: turn it on if the board has a battery.

## 0.3.0 (2026-11-30)

Firmware updates without a cable, and screenshots of the board.

- **Firmware updates without a cable.** The companion page's System tab installs a new firmware over Wi-Fi.
  - If the new firmware does not start properly, the board goes back to the previous one on its own.
  - The Wi-Fi screen shows the update's progress, and About shows the build date.
- **Same password every time.** An option on the Wi-Fi screen keeps one network password for every session, so a phone that joined once reconnects without scanning the code again.
- **Screenshots.** A computer can take screenshots of the board over the USB cable, and the companion page shows the ones saved on the microSD card.
- More internal memory is left free.

**Flash this one over USB, once.** It brings a new layout of the flash memory with two firmware slots, which an update over Wi-Fi cannot change: use esptool or the install button. From then on, updates can come from a phone. Saved games and settings are kept.

## 0.2.0 (2026-11-30)

Lifepad on your phone, over the board's own Wi-Fi.

- **The pad's own network.** Settings → Wi-Fi turns on a private network with a new password each time and shows QR codes to join it and open the page. It turns off when you leave the screen, or after 10 minutes without use.
- **The phone page.** It does the following:
  - edits player names and settings;
  - shows the playgroup records;
  - lists and downloads the game archive;
  - has a system status page: memory, tasks, display, storage, card and log.
- **Life pills.** The +N/−N pills now sit toward the outer corners, away from the tapping hand.
- **Project page.** It is at https://lifepad.enoliglesias.dev/, with a better Spanish text.

Saved games and settings are kept.

## 0.1.0 (2026-11-29)

The first release: a life counter for Magic: The Gathering on the Waveshare ESP32-S3-Touch-LCD-4.

- **Games.**
  - Commander and Standard, for 2 to 4 players, with tables laid out for each seat.
  - Turns, with a turn timer.
  - The Monarch, poison, commander damage and commander tax.
  - Players out, and the winner.
- **During a game.**
  - History with undo, and group life changes (drain, everyone loses or gains).
  - Exact life, swapping life totals, and reminders for upkeep and end-step triggers.
  - Extra turns, conceding, and best-of-three matches.
- **Tools.** Dice, a coin and first-player pick.
- **Records and saving.**
  - Playgroup records per saved name.
  - The game and settings are saved, so a game resumes after switching off.
  - With a microSD card, every game is archived as a CSV line, and the settings are backed up.
- **Settings and sound.**
  - English and Spanish, brightness, dimming and sleep.
  - Sounds for alerts, or for everything.
