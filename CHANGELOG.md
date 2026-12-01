# Changelog

What changed in each release of Lifepad. Each release on GitHub carries `lifepad-esp32s3.bin`, a single image to flash at address 0 with esptool or the install button on the project page.

## Unreleased

- **The pad's clock.**
  - The board keeps the time in its PCF85063 real-time clock, so archived games are dated.
  - A phone sets the clock when it opens the companion page, and the page also has a button for it.
  - With a rechargeable backup cell in the `RTC` header, the time survives switching off.
- **Battery.** The level now comes from the battery's voltage, and a board with no cell plugged in no longer shows a false level from the charger.
- **Power key.**
  - A tap puts the screen to sleep or wakes it.
  - A 2 s hold saves the game and switches the board off. On USB, where the board cannot cut its own power, it sleeps until the key is pressed again.
- **Low battery.**
  - The alert sounds once at 15 %.
  - At 0 % a card counts down 10 s and switches the board off before the battery is empty.
  - After 30 minutes asleep on battery, the board switches off by itself.
- The project page works better on phones and with the keyboard.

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
