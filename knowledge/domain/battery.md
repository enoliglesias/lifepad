---
title: Battery
status: active
---

# Battery

`core/include/lifepad/battery.h` turns a battery reading into what the screens show, so the rule is testable on the host. The reading itself comes from the host through `lp_ui_platform_t`.

## Reading and state

- `lp_battery_t`: `present` (a battery is connected and was read), `external_power` (a computer is connected over USB, so it is charging or already full), `percent` (0..100) and `mv` (the voltage, for Settings → Battery; 0 when the host has none).
- **Fitted or not.** The board cannot tell whether a battery is plugged in while USB is (see Source), so the user says it: `lp_settings_t.battery_fitted` ([settings](settings.md)), off by default, Settings → Battery. `lp_battery_as_fitted(battery, fitted)` returns the reading as the UI uses it: unchanged when fitted, with `present` false otherwise (and an all-zero reading for `NULL`). So while it is off every indicator is hidden, and the low-battery alert, the battery empty card and the switch-off after 30 minutes asleep never happen.
- `LP_BATTERY_LOW_PERCENT` is 15 and `LP_BATTERY_LOW_CLEAR_PERCENT` 18: the gap is hysteresis, since the charger's level is an estimate that moves with the load (the backlight) and would otherwise make the low badge blink at 15/16 %.
- `lp_battery_state(battery, previous)` takes the state shown before and returns:
  - `LP_BATTERY_HIDDEN` for NULL, no battery, or a percent above 100 (a bad reading shows nothing rather than a wrong level);
  - `LP_BATTERY_CHARGING` on external power, whatever the level;
  - `LP_BATTERY_LOW` on battery at `LP_BATTERY_LOW_PERCENT` or less, or below `LP_BATTERY_LOW_CLEAR_PERCENT` when `previous` was low;
  - `LP_BATTERY_NORMAL` otherwise.

## From the voltage

The board's charger reports no level, so the core estimates one from the battery's voltage (pure functions, tested on the host):

- `lp_battery_mv(raw)`: a 10-bit reading of the CH32V003's ADC (0..1023, against 3.3 V, through a 1/3 divider) in millivolts, `raw` x 9900 / 1023, rounded; readings above 1023 count as 1023.
- `lp_battery_smooth(previous, sample, count)`: the next smoothed voltage, where `count` is the number of samples smoothed before this one. It moves from `previous` towards `sample` by 1/(`count` + 1) of the gap, rounded, but never less than 1/`LP_BATTERY_SMOOTH_SAMPLES` (16): the first samples make a plain running mean (the first, with `count` 0, is taken as is), so the start needs no long warm-up, and from the 16th on it is a filter with a time constant of about 16 readings (32 s at one every 2 s). Single samples swing by tens of millivolts and the screen or Wi-Fi moves the voltage by 30 to 50 mV: 3 to 7 % in the upper half of the curve, but 9 to 15 % in its flat part (20 to 40 %, about 3.3 mV per percent). Since the shown level only goes down on battery, a heavy load that lasts longer than the filter there (a long companion session over Wi-Fi) can lower it by a step or two for good, and bring the low state forward.
- `lp_battery_shown(held, battery)`: the level the indicators show, so they do not jump with the load. `lp_battery_held_t` keeps the level held and whether the last reading was on external power; start from a zeroed one. On battery the level is rounded to a step of `LP_BATTERY_STEP_PERCENT` (5) and the shown level only goes down: it is the lower of the one held and the new one, except at the first reading and the first after external power, which start it again. On external power the voltage is the charger's, not the cell's, so the held level is kept and returned as it is (100 when nothing was held yet): the indicators show the bolt with that fill and no number. Without a reading, or with `present` false, nothing is held (it returns 0). Returns 0 for a `NULL` `held`.
- `lp_battery_empty(reads, battery)`: counts in `*reads` the readings in a row that say the cell is empty (`present`, not on external power, 0 %; any other reading, or `NULL`, sets it back to 0; it stops counting at 255) and returns true once there were `LP_BATTERY_EMPTY_READS` (3) of them. The UI reads every 5 s, so that is about 10 s at 0 %, enough for a burst of load (Wi-Fi starting) not to switch the board off. False for a `NULL` `reads`. What follows is in [power](power.md).
- `lp_battery_percent(mv)`: the level of a one-cell LiPo from its smoothed voltage, as the share of the running time left, interpolated between points measured on the board: 3330 mV and below is 0 %, then 3410 (5 %), 3450 (10 %), 3480 (15 %), 3505 (20 %), 3540 (30 %), 3570 (40 %), 3620 (50 %), 3690 (60 %), 3785 (70 %), 3880 (80 %), 3975 (90 %) and 4100 mV and above (100 %). The points come from two discharges of a 2000 mAh cell with the screen on at 70 % brightness, Wi-Fi off, about 250 mA: 6 h 52 min from full to the switch-off, with the voltage under that load (a fresh cell reads about 4.10 V, not its 4.2 V at rest). A lighter load reads a little high, a heavier one (full brightness, Wi-Fi) a little low. The points come from one board: the ADC step is about 9.7 mV, and another board's divider or ADC reference 20 to 30 mV off would shift the flat part by 6 to 10 %. Rounding keeps 0 % up to 3337 mV, so the board switches off about a minute before the end measured. At 15 % (the low state, which starts at a raw 17 % since the shown level moves in steps of 5) about an hour is left, at 5 % about 20 minutes. While charging the voltage reads higher than at rest, which is why no number shows then.
- The UI uses the shown level for the state (low, and the badge), so the number and the badge agree, and the smoothed reading's own `percent` for `lp_battery_empty`, so a shown level held low by a dip cannot run the countdown.

## Source

- `lp_ui_platform_t.read_battery(out)` fills `out` and returns true, or returns false when there is no reading or the last one is stale (then every indicator is hidden); `present` false means there is a reading but no battery in it (on the board: a voltage outside 3.0 to 4.35 V). The UI then applies `battery_fitted`. The UI calls it from LVGL context at startup and every 5 s, so it must not block or take the LVGL lock, and should copy the reading atomically: on the board a task polls the charger and keeps the last reading. May be NULL: no indicators.
- The simulator reports the computer's own battery (shown only with Battery fitted on, like the board's) through `SDL_GetPowerInfo` (none on a desktop). The environment variable `LIFEPAD_BATTERY` replaces it while set, to show each state: a whole percent from 0 to 100, with a trailing `+` for external power (`12`, `47+`); anything else (such as `none`) means no battery. `LIFEPAD_BATTERY_MV` sets the voltage the Battery screen shows (0, no voltage, by default).
- On the Rev 4.0 board the charger (an ETA6098) has no I2C: the board task reads the voltage through the CH32V003 every 2 s, and `read_battery` copies the last reading (see [firmware](../architecture/firmware.md), Battery). Nothing there tells a battery from none while USB is plugged in, measured on two boards: with no cell the charger's output reads 4.1 to 4.3 V, as a nearly full cell does while charging, and both swing by up to 50 counts within a burst; the charger's status line (EXIO0) reads low (charging) all the time, even on battery alone. Hence the setting.
- No reading is saved; only the Battery fitted setting is, with the other settings ([persistence](persistence.md)) and in the card's copy ([backup](backup.md)).
- When the state becomes low (from any other state, the first reading included), the UI asks for the alert once ([sound](sound.md); silent if the screen is asleep then, and not replayed); the hysteresis keeps it from repeating while the level wavers around 15 %.

The screens that show it are described in [screens](../architecture/screens.md#battery).
