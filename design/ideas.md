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

### 3. Set or type a life total (S)
"Your life total becomes 20", Magus of the Mirror swaps, or a +37 combo: holding a half for that is tedious.
- A numeric keypad sheet (reusing the button matrix from the name keyboard): set, add or subtract an exact amount.
- A **Swap life totals** action between two players.

### 4. Commander tax and partner commanders (M) — tax done
- **Tax** (built): a TAX chip on each Commander panel, a tap per cast (+2), held for the counters sheet (−2 / +2, Reset); Settings → Game rules turns it off. One count per player.
- **Partners** (to do; Partner, Friends forever, Doctor's companion; Background has only one commander that deals damage): commander damage is tracked **per commander**, not per player (21 from one commander), and each commander has its own tax. Today Lifepad tracks one source per player. A per-player "two commanders" toggle at game start would split that opponent's dot into two in every damage chip.
- Core: `lp_game_t` grows a commander index in the damage matrix; save format bump.

### 5. Concede and other ways to leave (S) — done
Players leave a multiplayer game for reasons Lifepad cannot see: conceding, decking out, Thassa's Oracle, Approach of the Second Sun.
- Built: holding a name pill (or Summary → player → Leave game) opens a sheet with **Concede**, **Lost another way** and **Won the game** (ends the game for everyone). Leaving is in the History, a hold on the OUT scrim brings the player back, the summary reads "Round 7 · conceded", and a Monarch who leaves passes the crown on (CR 724.4).

### 6. Danger hints (S)
A quiet warning before a player is out, so nobody is surprised by lethal:
- Commander damage from one commander at 15+ turns its number orange, 21+ red (red already exists).
- Poison at 8+ orange.
- Optional, in Settings → Table.

### 7. Touch lock (S)
People rest cards, dice and elbows on the screen. A long press on the hub toggles a lock: life zones stop reacting, the hub shows a padlock, a long press unlocks. Also useful when the device travels in a bag (the screen wakes on touch).

### 8. Format presets and custom starting life (S/M)
Already listed as "starting life for house rules". Expanding it into presets covers most real tables:
- Standard / Limited / Modern: 20.
- Commander: 40, 21 commander damage.
- Brawl: 25 for two players, 30 for multiplayer (check the current rules).
- Oathbreaker: 20, no commander damage.
- Pauper Commander (PDH): 30 (check its current commander damage rule).
- Custom: starting life stepper, commander damage on/off and its threshold.
- Two-Headed Giant is a separate item (teams), see 14.

---

## Tier 2: the mechanics Lifepad can automate

### 9. "This turn" figures on the panel (S)
Lifepad already sees every life change and every End turn, so it can show what cards ask about:
- **Life gained this turn** (Resplendent Angel, Ajani's Pridemate-style payoffs, "if you gained 3 or more life this turn").
- **Life lost this turn** (spectacle, bloodthirst, revolt-style checks, Speed below).
- A small line under the total that appears only when non-zero and resets at End turn. A setting turns it on.

### 10. The Initiative and the Undercity (M)
The Commander Legends: Battle for Baldur's Gate mechanic is a sibling of the Monarch: one player holds it, it is stolen by combat damage, and the holder ventures at upkeep.
- A second token next to the Monarch (same three placement options), given from the game menu.
- Dungeon progress per player (room by room, with the branches), advanced from the counters sheet.
- **Reminder at turn start**: when the holder's turn begins, flash "Venture into the Undercity".

### 11. End-step and upkeep reminders (S) — Monarch done
Turn-based triggers everybody forgets:
- Built for the Monarch: when the Monarch ends their turn, a gold "Draw a card" banner with the crown shows over their total for 4 s (the draw triggers at the beginning of their end step). It comes with the Monarch rule, with no setting of its own.
- To do: Initiative at upkeep (10), and the Ring or other optional trackers below, each with the tracker that needs it.

### 12. Speed (Aetherdrift) (S)
Speed goes from 1 to 4 and rises once per turn when an opponent loses life during your turn. Lifepad knows both facts, so it can **suggest the increase** automatically (or apply it, as a setting). A small gauge chip per player who has "started their engines".

### 13. Optional per-player trackers (S each, M for the framework)
A shared framework for small counters that only some decks use, chosen per game so the panel stays clean:
- Energy, experience, rad counters, tickets.
- **The Ring tempts you**: ring-bearer level 1-4.
- **City's blessing**: a permanent flag.
- **Storm count / spells cast this turn** for the active player, reset at End turn. It also enables automatic **Day/Night** (night when the active player cast no spells during their turn, day when a player cast two or more).
- **Day/Night** as a global token on the hub, flipped by hand when spells are not counted.
- UI: a "Trackers" sheet at game start or in the game menu; each enabled tracker becomes a chip in the counters row (which now handles overflow, as the crown does).

### 14. Teams and Two-Headed Giant (M/L)
Two-Headed Giant: teams share a life total (30) and team poison (15); teammates sit together and take turns together.
- A team layout: two wide halves, each with two names, one shared total.
- Also useful for casual team Commander (shared victory, separate life).

### 15. Planechase planar die (S)
The dice tool already has six dice. Add the planar die (planeswalk face, chaos face, four blanks) and the rule that each roll after the first in a turn costs one more mana, shown as "Next roll costs 2" and reset at End turn.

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

### 18. Mulligan helper (S)
A pre-game step after "First player": each player taps their panel to count mulligans; the panel shows "Bottom 2". The first mulligan is free in multiplayer games (check the current rule), so Commander shows "Free mulligan" first.

### 19. Playgroup records (M) — done
The saved names make a small league possible:
- Built as running totals per saved name, plus the records before the last game so it can be deleted (about 3 KB, a blob of its own); every game in full would wait for a microSD card (29).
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

### 23. Five or six players (L)
Commander pods of five happen. On a 480x480 screen the panels get small; a hexagon-like layout with smaller life fonts could work for 5. Sketch first; it may not be worth it.

### 24. Wi-Fi: companion page, updates and export (L)
The ESP32-S3 has 2.4 GHz Wi-Fi (and Bluetooth LE, see 30).
- **Companion page, no router needed** (the most useful): the device starts its own access point and shows a QR code (LVGL's QR widget) holding the network, a random password and the page's address. Scan it and the phone opens a small web page served by the device: type the saved names on the phone keyboard instead of the 8-letter one, change settings, see the playgroup records (19) and download the game archive as CSV (29).
- **Firmware update** by uploading the `.bin` on that page: no cable, card or server (an update from a microSD card, 29, needs no Wi-Fi either).
- **Real time over SNTP** when joined to a home network, to date archived games; the board's RTC (with its own cell) keeps it otherwise.
- **Streaming overlay**: a page with the live life totals, usable as a browser source in OBS. Niche, but it shows well.
- Off by default; turned on from Settings only while the page is in use, and off again after a few idle minutes: it costs about 50-100 KB of internal RAM and a lot of battery, and adds attack surface (random password per session, nothing open unless asked).
- Board risk to test early: Wi-Fi traffic next to an RGB panel fed from PSRAM can make the image flicker or drift on the ESP32-S3; the mitigations in `firmware/README.md` for flash writes (bounce buffers, XIP from PSRAM) apply. Wi-Fi and BLE together are possible but add memory: start with one.

### 25. Several pads in sync (L)
Each player with their own small screen, synced over ESP-NOW (radio between boards, no router) or Wi-Fi, with the big one as the table view. A different product, really; listed for completeness.

### 26. Sound (M)
The board has a buzzer, switched by `BEE_EN` on the TCA9554 I/O expander (Waveshare wiki). Most likely an active buzzer: one fixed tone, no volume and no melodies, so sounds are on/off patterns (short, long, double, triple beeps). Check the Rev4.0 schematic. Each beep is two expander writes timed by an `lv_timer`, on the I2C bus shared with touch, so beeps stay short and rare. Haptics would need extra hardware.

Where it helps, most useful first:
1. **Timers**: a beep when a turn runs past a set time; for the round timer (17), warnings before the end of the round and at its end. The most useful one: it tells people what happens while nobody looks at the screen.
2. **Reminders**: a short beep with the Monarch's "Draw a card" banner and the later reminders (11, Initiative), which are easy to miss.
3. **Players out and the end of the game**: one pattern when a player goes out (life 0, 10 poison, 21 commander damage), another with the winner card.
4. **Low battery**: one beep when the level becomes low, not repeated while it stays low.
5. **Tools**: a tick when the dice land or the coin falls, a beep with the First player flash.
6. **A click on every life tap**: least advisable, since it tires a table of four quickly and adds an expander write per tap; at most a separate option.

How:
- A **Sounds** setting: **Off** (default, for quiet tables), **Alerts** (timers, reminders, players out, end of the game, low battery) and **All** (also dice, coin and First player).
- Silent while the screen sleeps, except perhaps the low-battery beep.
- A non-blocking `beep(pattern)` hook in `lp_ui_platform_t`, like `read_battery`; the simulator plays an SDL sound or logs it. Which event gives which pattern lives in `core/`, with tests.

### 27. Accessibility (S/M)
- Seat initials or patterns in addition to colors, for color-blind players (the damage dots rely on color alone today).
- A high-contrast theme and a larger name font option.

### 28. Hidden roles (Treachery-style formats) (M)
Deal secret roles (Leader, Guardian, Assassin, Traitor) and let each player peek at theirs by holding their panel while the others look away. Fun at casual tables, niche elsewhere.

### 29. microSD card (M)
The board has a microSD slot. Everything that uses it is optional: with no card the app works as today and hides those features.
- **Game archive**: every finished game appended as one CSV or JSON line (date, format, players, winner, length, turns, how each player went out). It lifts the size limit of the playgroup records (19) and doubles as an export: open the file on a computer.
- **Backup of settings and saved names**: export and import them to a file, so a firmware update that changes `LP_SAVE_VERSION` does not lose them.
- **Firmware update from the card**: drop the `.bin` on it and the device offers to update at boot.
- **Development**: device screenshots with `lv_snapshot` (to compare the board with `design/mockups.html`) and logs of LVGL memory and frame times over long games.
- Own pictures per player (avatars) at most; never card art (see the non-goals).
- Board notes: the card's chip select is `SD_CS` on the TCA9554 expander (EXIO3), not a GPIO, so SPI mode needs that line driven by hand; try the vendor demo first. Card writes can take hundreds of ms, so they go to a separate task, like NVS saves.

### 30. Bluetooth LE remote for End turn (M)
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
- **Card text, card art or set symbols**: licensing (see the Wizards of the Coast fan content policy note in `CLAUDE.md`), and storage.
- **Card scanning**: needs a camera and a card database.

## A suggested order

1. The keypad (3): with history, undo and group changes already built, it removes the last slow input.
2. Format presets (8): small, and it covers most real tables.
3. "This turn" figures (9) and reminders (11): cheap, and unique to Lifepad.
4. Partner commanders (4), Initiative (10).
5. The round timer (17) for 1v1 players; playgroup records (19) for Commander groups, with the microSD game archive and backup (29) once the board is running.
