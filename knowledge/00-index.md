---
title: Knowledge Base Index
status: active
---

# Knowledge Base Index

Living snapshot of the current state of `lifepad`, structured with C4 and Diataxis. No changelogs.

## Structure

- **`architecture/`**
  - [`system-context.md`](architecture/system-context.md): C4 context and containers, repository layout (including the project page and the GitHub workflows), dependencies, build targets, tests.
  - [`firmware.md`](architecture/firmware.md): the ESP-IDF project for the Rev 4.0 board: components, board connections, modules, boot sequence, tasks, storage in NVS, the microSD card (its task, archive, backup and screenshots), the clock (PCF85063), the USB link (screenshots, setting the clock), Wi-Fi (and the kept password), the web server, the status page and the log ring, firmware updates (the `lp_update` task, rollback), the Bluetooth remote (the `lp_remote` task, NimBLE and its own small HID client, pairing, presses, Wi-Fi exclusion), memory, touch filtering, LVGL configuration, flash layout and wear, building and flashing.
  - [`companion.md`](architecture/companion.md): Wi-Fi as the board's own access point, the companion page for phones (names, settings, records, the archive, the system status, setting the pad's clock, firmware updates with rollback), its HTTP API, security and memory.
  - [`screens.md`](architecture/screens.md): how the LVGL code implements `design/mockups.html`: modules, main menu pager and its Go to sheet, the six tables, player panels (out overlay, names, the Monarch's crown and draw reminder, the players' reminder cards), hub and turn timer, sheets (game menu, counters, summary, player detail, player sheet with its keypad, swap and reminders, leave, match, history, drain, winner card), tools, settings (saved names and keyboard), records, battery indicators and the Battery sub-screen, the Settings page's About info button, dim and sleep, sounds (`lpui_play_sound`), the microSD card (its sub-screen, Restore and the offer at boot), the Wi-Fi sub-screen and the companion page's access to the UI, the language switch, loading and saving.
- **`domain/`**
  - [`game-state.md`](domain/game-state.md): `lp_game_t`: life, turns and extra turns, the Monarch, poison and commander damage, players out of the game, the players' reminders, validation, and formats (Standard, Commander).
  - [`settings.md`](domain/settings.md): `lp_settings_t`: seat colors and names, layouts, rules, Monarch crown placement, language, hold step, brightness, sleep and sound.
  - [`stats.md`](domain/stats.md): `lp_stats_t`: turn times, life totals, eliminations, the end of the game and the winner.
  - [`history.md`](domain/history.md): `lp_history_t`: the log of life and counter changes, players leaving, End turn and extra turns, undo, group life changes (drain, each opponent, everyone) and life swaps.
  - [`match.md`](domain/match.md): `lp_match_t`: the score of a best-of-three match (Standard 1v1).
  - [`records.md`](domain/records.md): `lp_records_t`: the playgroup's records per saved name, what counts, Delete last game and their own save blob.
  - [`persistence.md`](domain/persistence.md): the save blobs (game and records), their validation, when the UI loads and saves them, and how each host stores them (a file in the simulator, NVS on the board).
  - [`randomness.md`](domain/randomness.md): the seeded generator, dice and coin.
  - [`text.md`](domain/text.md): the text table in English and Spanish, `lp_text`, `lp_text_find`, formats and plurals.
  - [`archive.md`](domain/archive.md): `lp_archive_line`: every finished game as a CSV line for the host's archive (the microSD card on the board), and when the UI appends it.
  - [`backup.md`](domain/backup.md): `lp_backup_write` / `lp_backup_read`: the settings and saved names as text that later builds still read, the automatic copy, Restore and the offer at boot.
  - [`sound.md`](domain/sound.md): `lp_sound_t`: the buzzer's sounds as on/off rhythms, the Sound levels (Off, Alerts, All) and when the UI plays each one.
  - [`export.md`](domain/export.md): `lp_export_records` / `lp_export_game`: the records and the current game as JSON for the companion page.
  - [`battery.md`](domain/battery.md): `lp_battery_t`: the battery reading from the host, the level from the voltage (`lp_battery_mv`, `lp_battery_smooth`, `lp_battery_percent`) and the level shown (`lp_battery_shown`), the Battery fitted setting (`lp_battery_as_fitted`; the board cannot tell on USB), an empty cell (`lp_battery_empty`), and what the screens show (hidden, normal, charging, low).
  - [`remote.md`](domain/remote.md): `lp_remote_status_t` and `lp_remote_tracker_t`: the Bluetooth LE remote's states, the press rule (one End turn per press, a 1 s guard), what a press does, the remote's own sleep and pairing.
  - [`power.md`](domain/power.md): `lp_power_key_t`: the power key's tap and hold, switching off (by the key, at an empty battery, after a long sleep on battery) and what each host does.
- **`adr/`**
  - [`0001-use-c-and-lvgl.md`](adr/0001-use-c-and-lvgl.md)
  - [`0002-hardware-independent-core.md`](adr/0002-hardware-independent-core.md)
  - [`0003-generated-fonts-and-icons.md`](adr/0003-generated-fonts-and-icons.md)
  - [`0004-own-board-layer.md`](adr/0004-own-board-layer.md)
  - [`0005-text-table-and-instant-language.md`](adr/0005-text-table-and-instant-language.md)
  - [`0006-wifi-access-point-companion-page.md`](adr/0006-wifi-access-point-companion-page.md)
  - [`0007-firmware-update-over-wifi.md`](adr/0007-firmware-update-over-wifi.md)
  - [`0008-bluetooth-remote.md`](adr/0008-bluetooth-remote.md)
- **`operational/`**
  - [`development-workflow.md`](operational/development-workflow.md): TDD, quality gates and CI, building and running the simulator (Windows, Linux, macOS), building and flashing the firmware, releases and the project page.
