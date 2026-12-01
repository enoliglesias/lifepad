---
title: Playgroup records
status: active
---

# Playgroup records

Running totals per saved name, kept across games: the Records page of the main menu ([screens](../architecture/screens.md)). `lp_records_t` (`core/include/lifepad/records.h`) is plain data; the UI decides when a game counts, and the host stores the bytes apart from the game save.

## What counts

- A game counts once, when it ends with a winner (`lp_stats_t.ended` with a `winner`). Restart, a game left unfinished and a game ended with no winner never count.
- A best-of-three match counts once, as one match won by the match winner, when its deciding game ends; its single games do not count. Its turn times and how players went out are not counted (only the deciding game's statistics remain by then).
- Only seats with a saved name take part (the names `lp_stats_end` kept); seats still called "Player N" are left out, but the game counts for the named players in it. A game with no named player does not count. A name that appears twice in one game counts once (and wins if either seat won).
- Records follow the name's text, not its slot: renaming a slot starts a new record, and the old one stays (hidden) until its entry is reused.

## Data

- `lp_record_kind_t`: Commander game, single Standard game, best-of-three match.
- `lp_record_t`, one per name (`LP_RECORDS_NAMES` = 16 entries; `name` "" marks a free one):
  - `played` and `won` per kind;
  - `out[LP_OUT_COUNT]`: single games lost, by how the player went out (`LP_OUT_NONE`: still in when another player won);
  - `beaten_by[LP_RECORDS_NAMES]`: games and matches lost to the name in each entry;
  - `streak`: wins in a row (> 0) or losses in a row (< 0);
  - `turn_ms`, `turns`, `longest_game_ms`: single games only;
  - `last_game`: the number of the last counted game with this name, to pick an entry to reuse.
- `lp_records_t`: the entries, `games` (counted games and matches, which also numbers the last one), games per kind, single games won by the player who went first, the single games' total and longest length, and the last game: when it ended (local time, 0 when the clock was not set), its kind, its winner's name ("" for "Player N") and its key.
- `lp_records_book_t`: the records, the records as they were before the last counted game (`before_last`) and whether that copy can be restored (`can_undo`).
- Counters saturate (`UINT16_MAX`, `UINT32_MAX`, and `INT16_MAX` / `INT16_MIN` for streaks) instead of wrapping.
- A new name takes a free entry; with none free, the entry counted longest ago among those not in the game, taking names no longer saved in the settings before saved ones (their cards are hidden anyway). Its column in every `beaten_by` is cleared with it.

## API

- `lp_records_clear(records)`: no names, no games.
- `lp_records_game(out, stats, game, format, match, time)`: builds the `lp_record_game_t` for a finished game, or false (`out` untouched) when it does not count yet (not ended, no winner, or a match not decided) or its inputs are bad (NULL, more than `LP_MAX_PLAYERS`, a kept name that is not a stored name). A match becomes kind `LP_RECORD_MATCH` with the match winner and no times. `key` is `lp_records_game_key(stats)`.
- `lp_records_counts(game)`: whether a game would count (valid kind, players, winner, out reasons and names, and at least one named player). `lp_records_add(records, game, settings)` counts it, or changes nothing when it would not.
- `lp_records_game_key(stats)`: an FNV-1a hash of the statistics up to the kept names, with the winner blanked (and without the struct's trailing padding), so the same finished game has the same key after a winner fix or a reload.
- Queries: `lp_records_find(records, name)`, `lp_record_played` / `lp_record_won` (all kinds), `lp_record_average_turn_ms`, `lp_records_nemesis(records, entry, &count)` (the entry that won most of the games this one lost, first on a tie), and `lp_records_rank(records, settings, order)`: the entries of the current saved names with a counted game, best first (most wins, then the higher win rate, which with equal wins means fewer games, then slot order), a name saved in two slots once.
- `lp_records_date(seconds, &date)`: year, month, day and weekday (Monday 0) of seconds counted from 1970-01-01 00:00 in the same time zone; the host passes local time, so no zone is applied. False for 0 (clock not set).
- The book:
  - `lp_records_book_count(book, game, settings)`: keeps the records in `before_last`, counts the game and allows one undo. False (nothing changed) when the game would not count.
  - `lp_records_book_delete_last(book)`: restores `before_last`, once.
  - `lp_records_book_fix_winner(book, key, game, newly_counts, settings)`: after a winner fix on a finished game with statistics `key`. When that game is the last counted (`can_undo` and `last_key == key`), its count is replaced by `game` with the original end time kept, or removed when `game` is NULL (a match the fix left undecided). A game not counted is counted only when `newly_counts` (a match the fix just decided), so a game removed with Delete last game or Reset records never comes back.

## Persistence

- `lp_records_save_t`: magic "LPRC", `LP_RECORDS_VERSION`, the book and an FNV-1a checksum, as raw bytes like the game save ([persistence](persistence.md)), 3056 bytes. A `_Static_assert` on its size forces a version bump on any layout change (including `LP_NAME_SIZE`, `LP_OUT_COUNT` or `LP_MAX_PLAYERS`). A version change discards the records, never the game or settings, and a game save version change never touches them.
- `lp_records_pack` / `lp_records_unpack` / `lp_records_checksum`: unpack is all or nothing (the book is untouched on failure) and checks the magic, version, checksum and `lp_records_book_is_valid`: a `can_undo` byte of 0 or 1, valid records, and valid `before_last` records when they can be restored. `lp_records_is_valid` checks names (stored names, no duplicates, free entries all zero), won no more than played, and the last game's kind and winner name. Without undo, `before_last` comes back cleared.

## In the UI

- `ui_records.c` owns the book, loads it at startup (`lpui_records_load`, before the menu is built; a rejected blob leaves it empty) and saves it (`lpui_records_save_check`, from the save timer in `ui.c`). When a game ends, `lpui_sheets_end_game` calls `lpui_records_game_ended`, which counts it in the book when it counts.
- Make winner calls `lpui_records_winner_fixed(match_was_decided)`, which passes the game as it now counts (or NULL) to `lp_records_book_fix_winner`, with `newly_counts` set for a match that had no winner before the fix and has one now.
- Delete last game and Reset records (the Group screen) call `lp_records_book_delete_last` and `lp_records_book_clear`.
- The time comes from `platform->read_time` (local wall-clock seconds, false when the clock is not set): the simulator uses the computer's local time; the board reads its PCF85063 real-time clock, kept in local time and set by the companion page or over USB ([firmware](../architecture/firmware.md), Clock). Without a time, games show as "Game N".
- Saved through `platform->save_records`, checked by the same 3 s timer as the game save, only when the packed book changed; a failed save is retried.
