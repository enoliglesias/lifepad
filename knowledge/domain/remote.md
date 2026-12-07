---
title: Remote
status: active
---

# Remote

A Bluetooth LE remote on the table that ends the active player's turn, so nobody reaches across the table to tap the gold name pill. Any BLE HID device that sends a key works: a camera shutter remote, a page turner, or our own big button that presents itself as a one-key keyboard. One remote at a time, shared by the table. `core/include/lifepad/remote.h` holds its status as the UI reads it and the press rule, testable on the host. The host runs Bluetooth ([firmware](../architecture/firmware.md#remote)); the UI decides what a press does ([screens](../architecture/screens.md#remote)). Why Bluetooth LE and a host on the pad: [ADR 0008](../adr/0008-bluetooth-remote.md).

## Status

`lp_remote_status_t`, which the host copies for the UI (`read_remote`):

- `state`:
  - `LP_REMOTE_NONE`: no remote paired. Bluetooth is off.
  - `LP_REMOTE_SEARCHING`: pairing, listing the remotes nearby (only while the Remote screen asks for it).
  - `LP_REMOTE_PAIRING`: connecting to the remote picked and pairing with it.
  - `LP_REMOTE_WAITING`: a remote is paired but not connected: asleep, switched off or out of range. Its next press connects it.
  - `LP_REMOTE_CONNECTED`: connected; its presses arrive.
  - `LP_REMOTE_PAUSED`: a remote is paired, but Bluetooth is off while Wi-Fi is on (they never run together).
  - `LP_REMOTE_FAILED`: the last pairing did not work and nothing new is paired. A remote paired before stays paired, and its state comes back when the screen stops the search.
- `name`: the paired remote's name as it advertises it ("TupSelfie"), cut to `LP_REMOTE_NAME_SIZE` - 1 bytes; while pairing and after a failure, the name of the remote picked; empty when none.
- `battery`: the remote's battery in percent (0..100), or -1 when it does not say or is not connected.
- `presses`: every press counted since the host started, a 32-bit counter that wraps. The host also counts a reconnection as a press when the remote had dropped the link to sleep (see below).
- `found_count` and `found[LP_REMOTE_FOUND_MAX]` (3, what the Remote screen lists above its Cancel button): while searching and pairing, the remotes seen, in the order they were first seen, each with its `name` and `rssi` (dBm). An entry keeps its place for the whole search, so `remote_pair(index)` pairs the remote the screen showed at that place even if a status arrived in between. A remote with no name shows as "Remote" and its address's last two bytes.

## The press rule

`lp_remote_tracker_t` turns the counter into End turns:

- `lp_remote_tracker_init(tracker)`: the first counter it sees is taken as already seen, so presses from before the UI started never act.
- `lp_remote_take(tracker, presses, now_ms)` returns true when `presses` moved since the last call and the last accepted press is at least `LP_REMOTE_GUARD_MS` (1000) old: one End turn. Several presses between two calls, and presses within the guard, give at most one, so a double press or a bounce never passes two turns. Every call takes the counter as seen. Times compare by subtraction, so the 32-bit ms counter's wrap does not matter. A `NULL` tracker gives false.

## What a press does

The UI reads the status every 100 ms while the host gives `read_remote` and the four requests:

- **Asleep or dimmed**: the screen wakes first (the backlight comes back and the inactivity time restarts), then the press acts as below. A touch on a sleeping screen only wakes it; a press of the remote is meant, so it does both.
- **Ends the turn** exactly as a tap on the gold name pill (`lp_history_end_turn`): History row, extra turns, reminder cards, the Monarch's draw pill, the turn beep or alert, and the 3 s take-back offer on the previous player's pill. Only when a table is shown with a game in progress that has not ended, and nothing lies over it: no sheet, no Monarch or winner pick, no power card. Reminder cards and the delta pills do not block it, as they do not block the pill.
- **Anywhere else** (the main menu, Settings, the tools, a sheet open on the table, after the end): nothing, apart from waking the screen. On the Remote screen a press flashes its test row instead, so pairing can be checked.
- **Switched off** (after the UI called `power_off`): nothing.
- Holding the remote does nothing more: a press counts when it starts.

## The remote's own sleep

Remotes on a coin cell sleep: the one tested (a selfie-stick shutter, "TupSelfie") drops the link itself after exactly 10 minutes without a press, and the press that wakes it reconnects but is not sent. So the host counts a reconnection of the paired remote as a press when its last link ended because the remote closed it (Bluetooth's "remote user terminated", 0x13). A link lost out of range (supervision timeout), or closed by the pad (Wi-Fi, Forget, switching off), does not count, nor does the first connection after the pad starts. A turn longer than 10 minutes thus still ends with one press, once the remote has reconnected (the spike measured 3 s with ESP-IDF's HID host, 2.7 s of it reading the remote's HID description again; the pad keeps what it needs from the first pairing, so a reconnection only encrypts the link and turns the notifications on).

## Pairing

From Settings → Remote ([screens](../architecture/screens.md#remote)): the screen asks the host to search (`remote_search`), lists what `found` holds, and a tap pairs that one (`remote_pair(index)`). Pairing a new remote replaces the old one. **Forget** (`remote_forget`) unpairs it and turns Bluetooth off. Leaving the screen stops a search, a pairing or a failure (`remote_search_stop`) and keeps the remote paired before, if any. The pairing (the remote's address and its keys) lives on the host, not in the settings or the backup: it belongs to that pad and that remote.

## In the simulator

The simulator fakes a host with no radio, so the Remote screen and the press can be tried on the PC. It starts with nothing paired; a search "finds" "TupSelfie" after 1 s and "Remote 9EFE" after 1.5 s, and picking one pairs it a second and a half later. While a remote is connected or asleep, the **F8** key is its button (each key-down is one press, and a press wakes an asleep one). `LIFEPAD_REMOTE=connected` or `asleep` starts with "TupSelfie" paired (at 80 % when connected); `failed` starts after a failed pairing of "TupSelfie", with nothing paired. Opening the Wi-Fi screen pauses it, as on the board.
