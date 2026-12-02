---
title: Power
status: active
---

# Power

Switching the board on and off, and the rules that switch it off on its own. `core/include/lifepad/power.h` holds the power key's rule, testable on the host. The battery's rule for an empty cell is in [battery](battery.md). The UI does the rest (see [screens](../architecture/screens.md#power)), and the host reads the key and cuts the power (see [firmware](../architecture/firmware.md#power)).

## The power key

On the Rev 4.0 board the key switches the battery's power on by itself. The firmware then holds it on with `SYS_EN`, and reads the key on GPIO16, on battery and on USB alike.

`lp_power_key_t` turns samples of the key (pressed or not, with the time in ms) into events:

- `lp_power_key_init(key)`: starts **not armed**. A press is ignored until the key has been seen released once. The press that switched the board on is often still held while it starts, and must never count as a hold that switches it off.
- `lp_power_key_update(key, pressed, now_ms)` returns at most one event per sample:
  - `LP_POWER_KEY_TAP` on release, after a press of at least `LP_POWER_TAP_MIN_MS` (40) that never reached `LP_POWER_HOLD_SHOW_MS`. A shorter press is taken as a bounce and gives nothing.
  - `LP_POWER_KEY_HOLD_SHOW` once the press reaches `LP_POWER_HOLD_SHOW_MS` (500).
  - `LP_POWER_KEY_HOLD_OFF` once it reaches `LP_POWER_HOLD_OFF_MS` (2000). This event comes even when the samples jumped past the show time, for example when the UI stalled.
  - `LP_POWER_KEY_HOLD_CANCEL` on a release after `HOLD_SHOW` and before `HOLD_OFF`.
  - `LP_POWER_KEY_NONE` otherwise, including the release after `HOLD_OFF`.
  - Times are compared by subtraction, so the wrap of a 32-bit ms counter does not matter. A `NULL` key gives `NONE`.
- `lp_power_key_progress(key, now_ms)`: how far the hold has gone from the show time to the off time, 0..100. It reads 0 while the hold is not showing and 100 from the off time on, and drives the ring on the hold card.

## What the UI does with it

- **Tap.** It puts the screen to sleep at once, like the sleep timer, or wakes it when it is asleep. While the battery empty card shows, a tap on an awake screen does nothing.
- **Hold.** From 0.5 s the hold card shows with its ring; letting go hides it. At 2 s the board switches off, as in **Switching off** below. A hold that starts while the screen is asleep wakes it when the card shows. While the battery empty card shows, a hold leaves it in place and can only switch off sooner.
- **Switching off.** The UI does three things, once (the 3 s save check writes nothing more after it):
  - shows the Switching off card and draws it at once;
  - saves the game, the records and the settings backup at once, even when only the turn clocks moved;
  - calls `platform->power_off`.

  From there the host takes over: it finishes the saves and cuts the power. The game is resumed from its save at the next start. When the asleep-on-battery rule switches off, the screen is not woken: the card is drawn but stays dark.
- **Only with a battery fitted.** The two automatic rules below, and the low-battery alert, need Settings → Battery on ([battery](battery.md)): with it off the battery state is always hidden, so none of them runs.
- **Battery empty.** On battery at 0 % for three readings in a row (`lp_battery_empty`, about 10 s), the empty card shows with the alert and counts down `LP_POWER_EMPTY_COUNTDOWN_S` (10) seconds. Then it switches off as above. A reading that is no longer on battery closes the card: a computer plugged in over USB (a phone charger is not seen), Battery fitted turned off, or the reading lost; one still on battery above 0 % does not. The card wakes a sleeping screen and replaces an open hold card.
- **Asleep on battery.** After `LP_POWER_SLEEP_OFF_MIN` (30) minutes asleep on battery (the state normal or low, never charging or hidden; the count starts again while on external power), the board switches off as above. A touch or the key before that wakes it as usual.
- Without `platform->power_off` the hold card still shows, but at 2 s it closes and nothing switches off, and neither automatic rule runs. Without `platform->read_power_key` there is no key.

## Hosts

- **Firmware.** `read_power_key` reads GPIO16. `power_off` hands the work to a task that:
  - stops Wi-Fi (2 s at most), then waits for the saves (3 s at most);
  - drops `SYS_EN` with the backlight and the buzzer off and the panel and touch held in reset.

  After a brownout the boot does not hold the power at all, so an empty cell does not restart the board again and again.

  On battery the power goes at once, or when the key is released if it is still held (always after a hold). On USB it stays, so the board sleeps (ESP32-S3 deep sleep) until the key is pressed, which starts it as from off. See [firmware](../architecture/firmware.md#power).

  Unplugging USB switches the board off, battery or not: while USB is plugged in the board keeps its boost converter off, and when USB goes the 3.3 V drops before the converter is up, which also resets the CH32 that holds `SYS_EN` (checked on the board, with the power held even after a brownout). The key then starts it on the battery. Plugging USB in while on battery is seamless.
- **Simulator.** F9 is the power key. `power_off` logs `Switching off`; the saves are already written (they are synchronous), and the window keeps running 1.5 s to show the card, then closes.
