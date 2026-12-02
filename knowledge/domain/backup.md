---
title: Settings backup
status: active
---

# Settings backup

A copy of the settings and saved names ([settings](settings.md)) as plain text, kept by the host (on the board, `lifepad/SETTINGS.TXT` on the microSD card). The game save stores the settings as raw bytes that only the same layout reads back, and a change of `LP_SAVE_VERSION` discards them ([persistence](persistence.md)); the text uses names instead of numbers and positions, so a later build still reads it. `core/include/lifepad/backup.h` writes and reads the text; the host stores it.

## Format

One `key=value` per line, between a first line `# Lifepad settings` and a last line `# end`. An excerpt (the text lists all four seat colors, then all four seat names, every rule and all eight names):

```
# Lifepad settings
version=1
language=es
seat1.color=red
seat1.name=1
layout.two=facing
layout.multi=same-side
crown=name
rule.poison=off
hold-step=5
brightness=70
sleep-minutes=15
dim-when-idle=on
stay-awake-in-game=off
match-play=off
sound=alerts
battery=off
name1=ANA
name2=
```

- Keys: `version`; `language` (`en`, `es`); `seatN.color` (N 1 to 4: `blue`, `red`, `green`, `violet`, `amber`, `teal`, `pink`, `slate`) and `seatN.name` (the saved-name slot 1 to 8, or empty for "Player N"); `layout.two` and `layout.multi` (`facing`, `same-side`); `crown` (`chip`, `name`, `corner`); `rule.poison`, `rule.commander-damage`, `rule.damage-lowers-life`, `rule.turn-counter`, `rule.monarch`, `rule.turn-timer`, `rule.commander-tax`, `dim-when-idle`, `stay-awake-in-game`, `match-play`, `battery` (`on`, `off`); `hold-step`, `brightness`, `sleep-minutes` (numbers); `sound` (`off`, `alerts`, `all`); `nameN` (N 1 to 8: the saved name, may be empty).
- Lines end in `\n`; a reader also accepts `\r\n` and a UTF-8 byte order mark before the header (editors on a PC may add one), skips lines of 64 bytes or more and ignores lines after `# end`. `LP_BACKUP_TEXT_MAX` bytes hold any settings.
- `# end` is there for power losses: a copy cut short while the host wrote it lacks it and is refused.

## API

- `lp_backup_write(out, size, settings)`: writes the text, NUL-terminated, and returns its length without the NUL. 0 (`out` untouched) for `NULL` arguments, settings that fail `lp_settings_is_valid`, or a text that does not fit in `size`.
- `lp_backup_read(text, settings)`: starts from the defaults and applies each line it understands, through the same setters as the screens, so every value is checked as when set by hand: an unknown key, a bad value or a line without `=` is skipped and that setting keeps its default. Seat names are applied after every other line, so the names they point at are known whatever the order. True when the result passes `lp_settings_is_valid`; false (`settings` untouched) for `NULL` arguments, a text whose first line is not `# Lifepad settings`, one without the `# end` line, or a `version` this build cannot read (newer than 1, or not a number; a text without `version` is read as version 1).
- Written from valid settings, a text reads back to the same settings.
- `lp_backup_color_key(color)`: the word the text uses for a color (`blue`, `red`, ...), or `NULL` for a value that is not one; the companion page's JSON uses the same words ([export](export.md)).

## In the UI

- `lp_ui_create` reads the host's copy once (`platform->load_backup`) and keeps what it holds, if it reads, as the card's settings.
- **Automatic copy.** The save timer (every 3 s) writes the current settings as text and hands it to `platform->save_backup` when it differs from the reference: the text of the settings the board started with, then of each copy handed over. So a card that holds a copy is not written at boot, and the copy of another pad is not overwritten before it can be restored; the first change made on this pad writes it. A card with a copy this build cannot read (a newer firmware's, or a damaged one) keeps it the same way: the screens say it cannot be read, and the first change made here replaces it. A card without a copy has no reference, so it gets one at the first check. A copy the host does not take (false) is tried again 3 s later.
- **Restore** (Settings → microSD card): available when the card's settings differ from the current ones. It replaces every setting and saved name with the card's, as if each was set by hand: the language, brightness, sound, Battery fitted, layouts and the table follow at once, and a game in progress keeps going with the new colors and names.
- **At boot.** When the game save did not load (none, or from another version) and the card's settings differ from the defaults the pad started with, the main menu opens with a sheet that offers to restore them (Keep or Restore). Either answer closes it; Keep leaves the defaults, and the first change then overwrites the card's copy.
- The playgroup records are not part of the copy.
