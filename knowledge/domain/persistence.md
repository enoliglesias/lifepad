---
title: Persistence
status: active
---

# Persistence

The game in progress, the settings and the playgroup records survive a power loss. `core/` only packs and validates the data; the host stores the bytes.

## Save blob

`lp_save_t` (`core/include/lifepad/save.h`) is a plain struct: a magic number, `LP_SAVE_VERSION`, the settings, the game, its statistics ([stats](stats.md)), its change history ([history](history.md)), the best-of-three score ([match](match.md)), the format, whether a game is in progress, and a 32-bit FNV-1a checksum of every byte before it. Hosts store it as raw bytes (`sizeof(lp_save_t)`), so a blob is read back only by a build with the same layout. `LP_SAVE_VERSION` (13) is bumped by hand whenever `lp_settings_t`, `lp_game_t`, `lp_stats_t`, `lp_history_t`, `lp_match_t` or the blob change layout; a `_Static_assert` on the size in `save.c` stops the build until that happens.

- `lp_save_pack(save, settings, game, stats, history, match, format, in_game)`: zeroes `save`, copies the data in and sets the checksum. False for `NULL` arguments.
- `lp_save_unpack(save, settings, game, stats, history, match, format, in_game)`: all or nothing. False (outputs untouched) for a wrong magic, version or checksum, an `in_game` byte other than 0 or 1, settings that fail `lp_settings_is_valid`, or, with a game in progress, a game that fails `lp_game_is_valid`, statistics that fail `lp_stats_is_valid`, a history that fails `lp_history_is_valid`, a match that fails `lp_match_is_valid` or is on outside a 2-player Standard game, or a game that does not fit its format (player count within the format's range and its starting life). Without a game in progress the game, statistics and history outputs are zeroed (an empty history, no match) and the format is `LP_FORMAT_COMMANDER` (the Play page default).
- `lp_save_pack` copies the structs byte for byte, padding included; padding that the code never wrote may differ between equal states, which costs at most an extra save.
- **Migration from version 12.** A version 12 blob has the same size and layout: `lp_settings_t.sound` sits in what was padding at the end of the settings (`_Static_assert`s in `save.c` keep it there). `lp_save_unpack` accepts it, reads `sound` as `LP_SOUND_OFF` whatever that byte holds, and then checks it like a current blob. The next save writes version 13. Older versions are rejected.

## In the UI

- `lp_ui_platform_t` has optional `load` and `save` callbacks. A `load` that returns false may leave part of a blob in its buffer, which the UI ignores. `lp_ui_create` calls `load` once; if it returns true and the blob unpacks, the settings, game, statistics, history, match, format and "game in progress" are restored (the Play page then offers Resume, or Last game for a finished game). Otherwise the settings passed in are used (reset to the defaults if invalid).
- After a successful load, the restored state is packed again as the reference, so an unchanged state is not written at the next boot.
- A 3 s UI timer, created when `platform->save`, `platform->save_records` or `platform->save_backup` is set, packs the current state (the game part only when `save` is set) and compares it with the reference. A change other than the statistics' clocks (`lp_stats_clear_clocks` blanks them for the comparison) is saved at the next check; when only the clocks moved, the save waits until 30 s after the last successful one. The reference moves only when `save` returns true, so a failed save is retried 3 s later. A power loss loses up to about 3 s of play and about 33 s of timing, plus the host's write latency. While an unfinished game is on an awake table the store is written at least every 30 s; nothing of the game blob is written from the menu, while the screen sleeps, or after the game has ended (except once after a Make winner fix, or a setting changed). Switching off ([power](power.md): the key, the battery empty card, asleep on battery) calls `lpui_save_now`, which writes the game, the records and the backup at once when they differ, even if only the clocks moved, from the menu or while asleep; the 3 s check writes nothing after it. The records blob is written about 3 s after a game is counted, a winner fixed, or the last game deleted or the records reset (the last two from the menu).
- `save` runs in LVGL context and must not block: the pointer is valid only during the call, so the host copies the bytes (on the board, to the `lp_storage` task).
- Not saved: delta pills, the Monarch's draw reminder, the take-back offer on the previous player's pill, the reminder cards waiting on the panels (the players' reminders themselves are part of the game and are saved), the battery reading, a Monarch or winner pick in progress, whether the winner card was already shown, dice and coin results and the current screen. After a restore the UI opens on the main menu, whose Play page offers Resume (or Last game for a finished game).
- A version change without a migration discards the whole blob, saved names and other settings included. With a microSD card the settings and names also live in a text backup that survives it ([backup](backup.md)). Before the first firmware release, settings and game should be stored separately, with a migration step for the settings.

## Records

The playgroup records ([records](records.md)) are a second blob, `lp_records_save_t`, with their own magic and `LP_RECORDS_VERSION`, stored through `platform->load_records` and `platform->save_records` (same contract as `load` and `save`). Neither blob's version change touches the other. `lp_ui_create` loads them once; the same 3 s timer packs them and saves only when the bytes differ from the last stored ones, retrying a failed save. They change only when a game is counted, a winner is fixed, the last game is deleted or the records are reset.

## Hosts

- The settings backup and the game archive are text the host keeps apart from these blobs ([backup](backup.md), [archive](archive.md)): on the board, files on the microSD card; in the simulator, the same files in a folder `sdcard/lifepad` in the working directory: `sdcard` stands for the card (git ignores it), and without it the simulator has no card.
- Simulator: `sim/main.c` stores the records in `lifepad_records.sav` the same way, and the game blob in `lifepad.sav` in the working directory (the repository root with `scripts/sim.ps1`; git ignores both). It writes `lifepad.sav.tmp` (`lifepad_records.sav.tmp`) and replaces the old file in one step (`MoveFileExA` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH` on Windows, `rename` elsewhere); `load` ignores a file of any other size.
- Firmware: `firmware/main/storage.c` keeps both blobs in NVS, in a partition of their own (`lp_state`, 256 KB at the end of the flash), namespace `lifepad`, keys `game` and `records` ([firmware](../architecture/firmware.md)).
  - `load` and `load_records` run once at boot: each reads the stored length first and returns false unless it is exactly the blob's size, so a blob from another layout is treated as missing.
  - `save` and `save_records` copy the bytes into a one-slot queue per blob (overwriting a copy not yet written), wake the `lp_storage` task and return true; they never touch the flash from LVGL context.
  - The task writes a new copy of each blob at once with `nvs_set_blob` and `nvs_commit`. A failed write is tried again after 1 s, then 2, 4… up to 60 s (each try uses NVS entries), until it succeeds or a newer copy replaces it. The log shows the first failure of a streak, the recovery, and writes slower than 20 ms.
  - Each key is atomic on its own: NVS keeps the old blob until the new one is complete, so a power loss mid-write leaves the previous save. The two blobs are not atomic together: when a game ends both change, the game is written first, and a power loss between the two writes loses that game's count in the records.
  - If the storage cannot start (the partition, the namespace or the task), the board runs without saving (the hooks stay NULL) and logs why. A partition NVS cannot use (no free pages, or written by a newer NVS format) is erased once at boot, losing what it held.
