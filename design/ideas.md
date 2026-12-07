# Lifepad: ideas for what comes next

A backlog of features worth considering, written from the table: what players actually fumble with during a game of Magic, and what a shared screen in the middle of the table can do better than dice, spindowns and phone apps.

## The angle: what only Lifepad knows

A phone app or a d20 only stores numbers. Lifepad also knows **whose turn it is, every life change with its sign and its moment, and when each turn ends**. Many rules care about exactly that: "life gained this turn", "an opponent lost life during your turn", "at the beginning of your end step", "if no spells were cast last turn". The ideas that use this knowledge are the ones no other counter offers, so they rank high below.

Effort: **S** (a day or two, fits existing modules), **M** (a new sheet or a new core module), **L** (new subsystem, hardware or connectivity).

Rule numbers and starting totals quoted below should be checked against the current Comprehensive Rules and format pages before implementing; some formats change their rules often.

---

## Tier 1: fix the everyday pain

### 1. Life history and undo (M) — done
Built as one table-wide log of the last 32 entries (`lp_history_t`, see `knowledge/domain/history.md`) with a History sheet and Undo in the game menu. Possible follow-ups: a per-player filter of the log, and showing the life total after each change.

### 2. Group life actions: "each opponent loses X" (M) — done
Built as the Drain sheet in the game menu: drain, each opponent loses, everyone loses, everyone gains, one undo each.

### 3. Set or type a life total (S) — done
"Your life total becomes 20", Magus of the Mirror swaps, or a +37 combo: holding a half for that is tedious.
- Built: holding a name pill opens a **player sheet** facing that player: Change life, Swap life, Reminders (11) and Leave game (the Leave sheet).
- **Change life**: a keypad (1-9, 0, backspace, clear) and three actions that apply and close: lose N, gain N, set to N. One history entry, so Undo works.
- **Swap life**: one row per other player (disabled when out or with the same total); a tap swaps both totals, one Undo.

### 4. Commander tax (S) — done
Built as a TAX chip on each Commander panel, a tap per cast (+2), held for the counters sheet (−2 / +2, Reset); Settings → Game rules turns it off. One count per player.

### 5. Concede and other ways to leave (S) — done
Players leave a multiplayer game for reasons Lifepad cannot see: conceding, decking out, Thassa's Oracle, Approach of the Second Sun.
- Built: the player sheet's Leave game (hold a name pill) or Summary → player → Leave game opens a sheet with **Concede**, **Lost another way** and **Won the game** (ends the game for everyone). Leaving is in the History, a hold on the OUT scrim brings the player back, the summary reads "Round 7 · conceded", and a Monarch who leaves passes the crown on (CR 724.4).

### 6. Danger hints (S)
A quiet warning before a player is out, so nobody is surprised by lethal:
- Commander damage from one commander at 15+ turns its number orange, 21+ red (red already exists).
- Poison at 8+ orange.
- Optional, in Settings → Table.

### 7. Touch lock (S)
People rest cards, dice and elbows on the screen. A long press on the hub toggles a lock: life zones stop reacting, the hub shows a padlock, a long press unlocks. Also useful when the device travels in a bag (the screen wakes on touch).

---

## Tier 2: the mechanics Lifepad can automate

### 8. Extra turns and taking back End turn (S) — done
Built: the active player's sheet queues an extra turn (Time Warp and the like), shown as an arrow in the gold pill, and their next End turn keeps the turn with them. Every End turn is a History row, so Undo hands a turn back; for 3 s after a pass, a tap on the previous player's pill does it in one step.

### 11. End-step and upkeep reminders (S/M) — done
Turn-based triggers everybody forgets:
- Built for the Monarch: when the Monarch ends their turn, a gold "Draw a card" banner with the crown shows over their total for 4 s (the draw triggers at the beginning of their end step). It comes with the Monarch rule, with no setting of its own.
- Built: **reminders each player sets** for their own recurring triggers (lose 1 life each upkeep, draw an extra card, gain life at the end step), from the player sheet (3). Up to 3 per player, each a moment (upkeep or end step) and an effect (lose N life, gain N life, draw N cards, or another trigger). An upkeep reminder shows over the player's panel when their turn begins, an end-step one when they tap End turn. One card at a time; a life effect offers Apply (through the history, so Undo works) or Skip, the others OK, and the next End turn drops whatever is left. A Monarch with end-step reminders gets the draw as the first card.

### 12. Speed (Aetherdrift) (S)
Speed goes from 1 to 4 and rises once per turn when an opponent loses life during your turn. Lifepad knows both facts, so it can **suggest the increase** automatically (or apply it, as a setting). A small gauge chip per player who has "started their engines".

---

## Tier 3: competitive and playgroup play

### 16. Match play for 1v1 (M) — done
Standard and Limited are played as best-of-three.
- Built (`lp_match_t`, see `knowledge/domain/match.md`): a **Best of 3** switch next to the player count for Standard, a chip with two circles on each panel that fill on their own when a game ends (a tap opens a sheet to fix them), and **Next game** / **New match** instead of Rematch; the loser of a game starts the next one.
- Possible follow-ups: a play-or-draw prompt for the loser instead of always playing first and a summary that keeps each game of the match. A wrong winner of the game just played (the deciding one included) is fixed from the final summary (player detail → Make winner); earlier games of a match are fixed from the match chip during the next game.

### 17. Round timer with extra turns (S/M)
Tournament rounds: 50 minutes, then 5 extra turns.
- A countdown on the hub instead of the turn timer; at time, it switches to "Turn 1/5" of extra turns and counts them with End turn.
- Optionally a **chess clock** mode for 1v1 (each player's total time, paused on End turn), for players who practice for timed events.

### 19. Playgroup records (M) — done
The saved names make a small league possible:
- Built as running totals per saved name, plus the records before the last game so it can be deleted (about 3 KB, a blob of its own); every game in full goes to the microSD card's archive (29).
- Per-name records: games, wins, win rate, average turn time, longest game, most common way out.
- A "Records" page in the main menu.

### 20. Deck tags by color identity (S/M)
Typing commander names is slow with an 8-letter keyboard, but **color identity** is five toggles (W, U, B, R, G, with no pips copied from WotC artwork; draw them).
- Chosen per player at game start (optional), shown as small pips by the name.
- Feeds the records ("Golgari decks: 6 games, 3 wins").

### 21. Summary as a QR code (S)
LVGL ships a QR code widget. Encode the game summary (names, winner, turns, times) as text or a short URL so players can scan it into their notes or a group chat. No connectivity needed.

### 22. Random tools (S)
- **Random opponent / random player** picker (chaos cards, "choose an opponent at random", deciding seats), reusing the first-player flash.
- **Random number 1 to N**.

---

## Tier 4: bigger bets

### 24. Wi-Fi: companion page, updates and export (L) — partly done
The ESP32-S3 has 2.4 GHz Wi-Fi (and Bluetooth LE, see 30).
- Built: **the companion page** (Settings → Wi-Fi, see `knowledge/architecture/companion.md`): the pad's own network with a new password each time and two QR codes; on the phone, the saved names and every setting, the records, the game archive and settings copy from the card, and a status page with the system's state and log. Also built: **firmware updates** from that page's System tab, into a second app slot with rollback (ADR 0007). Still to do: the real time over SNTP and the streaming overlay.
- **Companion page, no router needed** (the most useful): the device starts its own access point and shows a QR code (LVGL's QR widget) holding the network, a random password and the page's address. Scan it and the phone opens a small web page served by the device: type the saved names on the phone keyboard instead of the 8-letter one, change settings, see the playgroup records (19) and download the game archive as CSV (29).
- **Firmware update** by uploading the `.bin` on that page: no cable, card or server (an update from a microSD card, 29, needs no Wi-Fi either).
- **Real time over SNTP** when joined to a home network, to date archived games; the board's RTC (with its own cell) keeps it otherwise.
- **Streaming overlay**: a page with the live life totals, usable as a browser source in OBS. Niche, but it shows well.
- Off by default; turned on from Settings only while the page is in use, and off again after a few idle minutes: it costs about 50-100 KB of internal RAM and a lot of battery, and adds attack surface (random password per session, nothing open unless asked).
- Board risk to test early: Wi-Fi traffic next to an RGB panel fed from PSRAM can make the image flicker or drift on the ESP32-S3; the mitigations in `firmware/README.md` for flash writes (bounce buffers, XIP from PSRAM) apply. Wi-Fi and BLE together are possible but add memory: start with one.

### 25. Several pads in sync (L)
Each player with their own small screen, synced over ESP-NOW (radio between boards, no router) or Wi-Fi, with the big one as the table view. A different product, really; listed for completeness.

### 26. Sound (M) — partly done
The board has a buzzer, switched by `BEE_EN` on the CH32V003 helper (EXIO6) through a transistor, with an oscillator of its own (a DC008 in the schematic, one fixed pitch on the board): no volume, no melodies, so sounds are on/off rhythms. Built: a Sound setting (Settings → Table: Off by default, Alerts, All), an alert (two 150 ms beeps) for reminders at End turn and players going out, a fanfare with the winner card, and at All a short beep at End turn when no reminder shows and at First player, a tick per hold step, ticks while the dice roll or the coin flips and a beep when they land (see `knowledge/domain/sound.md`). Items 2, 3, 4 and 5 below are built (with the battery empty card's alert, see `knowledge/domain/power.md`); the rest is still open. Haptics would need extra hardware.

Where it helps, most useful first:
1. **Timers**: a beep when a turn runs past a set time; for the round timer (17), warnings before the end of the round and at its end. The most useful one: it tells people what happens while nobody looks at the screen.
2. **Reminders** (built: the alert at End turn): a short beep with the Monarch's "Draw a card" banner and the players' own reminders (11), which are easy to miss.
3. **Players out and the end of the game** (built: the alert and the fanfare): one pattern when a player goes out (life 0, 10 poison, 21 commander damage), another with the winner card.
4. **Low battery** (built: the alert once when the state becomes low, and with the battery empty card): one beep when the level becomes low, not repeated while it stays low.
5. **Tools** (built at All: ticks while they spin, a 120 ms beep when they land, the turn beep with the First player flash): a tick when the dice land or the coin falls, a beep with the First player flash.
6. **A click on every life tap**: least advisable, since it tires a table of four quickly and adds an expander write per tap; at most a separate option. Holds tick once per step at All.

How:
- Silent while the screen sleeps, the low-battery beep included (it is dropped, not replayed); the battery empty card wakes the screen first, so its alert sounds.
- Built as a non-blocking `play_sound` hook in `lp_ui_platform_t`, with the rhythms in `core/` (`lp_sound_steps`); the simulator logs them.

### 27. Accessibility (S/M)
- Seat initials or patterns in addition to colors, for color-blind players (the damage dots rely on color alone today).
- A high-contrast theme and a larger name font option.

### 28. Hidden roles (Treachery-style formats) (M)
Deal secret roles (Leader, Guardian, Assassin, Traitor) and let each player peek at theirs by holding their panel while the others look away. Fun at casual tables, niche elsewhere.

### 29. microSD card (M) — partly done
The board has a microSD slot. Everything that uses it is optional: with no card the app works as today and hides those features. Built: the game archive (`lifepad/GAMES.CSV`, one line per finished game), the backup of settings and saved names (`lifepad/SETTINGS.TXT`, copied after each change, with Restore in Settings → microSD card and an offer at boot after the settings were lost) and screenshots with the BOOT key (see `knowledge/domain/archive.md`, `backup.md` and `knowledge/architecture/firmware.md`). Still open: the firmware update from the card and the development logs.
- **Game archive**: every finished game appended as one CSV or JSON line (date, format, players, winner, length, turns, how each player went out). It lifts the size limit of the playgroup records (19) and doubles as an export: open the file on a computer.
- **Backup of settings and saved names**: export and import them to a file, so a firmware update that changes `LP_SAVE_VERSION` does not lose them.
- **Firmware update from the card**: drop the `.bin` on it and the device offers to update at boot.
- **Development**: device screenshots (built: the BOOT key copies the frame buffer to a BMP, to compare the board with `design/mockups.html`) and logs of LVGL memory and frame times over long games.
- Own pictures per player (avatars) at most; never card art (see the non-goals).
- Board notes: the slot is wired for 1-bit SDMMC (CLK GPIO2, CMD GPIO1, D0 GPIO4), sharing GPIO1/2 with the panel's init lines; the card's DAT3 is EXIO4, held high, and there is no card-detect switch. The firmware mounts the card at boot (see `knowledge/architecture/firmware.md`). Card writes can take hundreds of ms, so they go to a single task that owns the card, fed by a queue like NVS saves: never from LVGL context, and with no `LV_USE_FS_*` driver.

### 30. Bluetooth LE remote for End turn (M) — partly done
Done: one shared remote paired from Settings → Remote, a press ends the turn ([remote](../knowledge/domain/remote.md), [ADR 0008](../knowledge/adr/0008-bluetooth-remote.md)), working on the board with a selfie-stick shutter ("TupSelfie"). It sleeps after 10 min idle and the waking press is lost, so a reconnection after that sleep counts as a press. One button per seat and the big button below are still open.
A cheap BLE button or presentation clicker on the table acts as **End turn** for the active player, so nobody reaches across the table to the pad; a long press could open the game menu. The ESP32-S3 has Bluetooth LE 5 only (no Classic, so no audio or old gamepads) and would act as a BLE HID host (NimBLE), paired from Settings.
- **One button per seat**: each paired button belongs to a seat. A press ends the turn only on its owner's turn, so nobody passes someone else's turn by mistake; off their turn, a long press could do something else (pause the clock).
- Hardware, cheapest first: BLE camera shutter remotes ("AB Shutter3", a CR2032, a few euros, one per player) to try the idea; BLE page turners (not the 2.4 GHz USB-dongle presenters); 1-3 key BLE macro keypads; or our own big button: a 60 mm arcade button with an ESP32-C3 board and a small LiPo, talking BLE or ESP-NOW, which could also light up in the active player's color.
- **Chosen build: one big shared button.** A generic 100 mm dome arcade button with an LED, from AliExpress or Amazon (Adafruit's Massive Arcade Button is the same kind, but costly to ship). Pick the 5 V LED version, not the 12 V one; the LED has its own resistor and is wired apart from the switch, whose microswitch usually has COM, NO and NC terminals (use COM and NO). Parts:
  - Seeed XIAO ESP32C3 (BLE 5, LiPo charging on board) and a 500-1000 mAh 3.7 V LiPo with a protection circuit on its battery pads, through a small slide switch; the firmware sleeps when idle and wakes on a press.
  - Quick-connect terminals sized to the button's tabs (usually 4.8 mm for the microswitch and 6.3 mm for the LED), or soldered wires.
  - For the LED (optional): a logic-level MOSFET (an AO3400, or a D4184 trigger module) driven by a pin. A red, yellow or green 5 V LED may light straight from the battery (to test first); otherwise, and for white or blue, an MT3608 boost converter set to 5 V.
  - An enclosure about 120 x 120 mm with weight and rubber feet, since it gets slammed; drill the hole to the button's threaded body (usually 24-28 mm across; measure it first).
  - Firmware: the XIAO acts as a BLE HID keyboard sending one key, so Lifepad treats it like any other remote; Lifepad can light or blink it through the keyboard's LED output report (as for Caps Lock), for example when the turn changes. A small separate project from the pad's firmware.
- Also possible, less useful: a BLE keyboard for typing names (the Wi-Fi page, 24, is handier), or Web Bluetooth from Chrome instead of the Wi-Fi page (not in Safari on iPhone).

---

## Deliberate non-goals

- **Tracking the board** (creatures, tokens, the mana pool): too much input for a shared screen; the cards on the table already do it.
- **Card text, card art or set symbols**: licensing (see the Wizards of the Coast Fan Content Policy note in `README.md`), and storage.
- **Card scanning**: needs a camera and a card database.
- **Partner commanders**: commander damage and tax stay one per player.
- **Teams and Two-Headed Giant**, and **five or six players**: the screen is laid out for two to four separate players.
- **The Planechase planar die** and a **mulligan helper**.

## A suggested order

1. Danger hints (6) and the touch lock (7): small, and felt in every game.
2. Speed (12): cheap, and it uses what only Lifepad knows.
3. The round timer (17) for 1v1 players; the microSD game archive and backup (29) once the board is running.
