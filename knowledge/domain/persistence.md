---
title: Persistence
status: active
---

# Persistence

The game in progress and the settings survive a power loss. `core/` only packs and validates the data; the host stores the bytes.

## Save blob

`lp_save_t` (`core/include/lifepad/save.h`) is a plain struct: a magic number, `LP_SAVE_VERSION`, the settings, the game, the format, whether a game is in progress, and a 32-bit FNV-1a checksum of every byte before it. Hosts store it as raw bytes (`sizeof(lp_save_t)`, 284 today), so a blob is read back only by a build with the same layout. `LP_SAVE_VERSION` is bumped by hand whenever `lp_settings_t`, `lp_game_t` or the blob change layout; a `_Static_assert` on the size in `save.c` stops the build until that happens.

- `lp_save_pack(save, settings, game, format, in_game)`: zeroes `save`, copies the data in and sets the checksum. False for `NULL` arguments.
- `lp_save_unpack(save, settings, game, format, in_game)`: all or nothing. False (outputs untouched) for a wrong magic, version or checksum, an `in_game` byte other than 0 or 1, settings that fail `lp_settings_is_valid`, or, with a game in progress, a game that fails `lp_game_is_valid` or does not fit its format (player count within the format's range and its starting life). Without a game in progress the game output is zeroed and the format is `LP_FORMAT_COMMANDER` (the Play page default).
- `lp_save_pack` copies the structs byte for byte, padding included; padding that the code never wrote may differ between equal states, which costs at most an extra save.

## In the UI

- `lp_ui_platform_t` has optional `load` and `save` callbacks. `lp_ui_create` calls `load` once; if it returns true and the blob unpacks, the settings, game, format and "game in progress" are restored (the Play page then offers Resume). Otherwise the settings passed in are used (reset to the defaults if invalid).
- After a successful load, the restored state is packed again as the reference, so an unchanged state is not written at the next boot.
- A 3 s UI timer, created only when `platform->save` is set, packs the current state and calls `save` only when the bytes differ from the reference. The reference moves only when `save` returns true, so a failed save is retried 3 s later. The store is written at most every 3 s, and a power loss loses at most the last few seconds.
- `save` runs in LVGL context and must not block: the pointer is valid only during the call, so the host copies the bytes (on the board, to a persistence task).
- Not saved: the turn clock, delta pills, a Monarch pick in progress, dice and coin results and the current screen. After a restore the UI opens on the main menu, whose Play page offers Resume.
- A version change discards the whole blob, saved names and other settings included. Before the first firmware release, settings and game should be stored separately, with a migration step for the settings.

## Hosts

- Simulator: `sim/main.c` stores the blob in `lifepad.sav` in the working directory (the repository root with `scripts/sim.ps1`; git ignores it). It writes `lifepad.sav.tmp` and replaces the old file in one step (`MoveFileExA` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH` on Windows, `rename` elsewhere); `load` ignores a file of any other size.
- Firmware (not written yet): `save` queues a copy for a persistence task that writes one NVS blob; `load` checks the stored length first (see `firmware/README.md`).
