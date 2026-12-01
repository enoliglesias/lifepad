---
title: Battery
status: active
---

# Battery

`core/include/lifepad/battery.h` turns a battery reading into what the screens show, so the rule is testable on the host. The reading itself comes from the host through `lp_ui_platform_t`.

## Reading and state

- `lp_battery_t`: `present` (a battery is connected and was read), `external_power` (USB or DC is plugged in, so it is charging or already full) and `percent` (0..100).
- `LP_BATTERY_LOW_PERCENT` is 15 and `LP_BATTERY_LOW_CLEAR_PERCENT` 18: the gap is hysteresis, since the charger's level is an estimate that moves with the load (the backlight) and would otherwise make the low badge blink at 15/16 %.
- `lp_battery_state(battery, previous)` takes the state shown before and returns:
  - `LP_BATTERY_HIDDEN` for NULL, no battery, or a percent above 100 (a bad reading shows nothing rather than a wrong level);
  - `LP_BATTERY_CHARGING` on external power, whatever the level;
  - `LP_BATTERY_LOW` on battery at `LP_BATTERY_LOW_PERCENT` or less, or below `LP_BATTERY_LOW_CLEAR_PERCENT` when `previous` was low;
  - `LP_BATTERY_NORMAL` otherwise.

## From the voltage

The board's charger reports no level, so the core estimates one from the battery's voltage (pure functions, tested on the host):

- `lp_battery_mv(raw)`: a 10-bit reading of the CH32V003's ADC (0..1023, against 3.3 V, through a 1/3 divider) in millivolts, `raw` x 9900 / 1023, rounded; readings above 1023 count as 1023.
- `lp_battery_smooth(previous, sample)`: the next smoothed voltage, a quarter of the way from `previous` to `sample` (the first sample, with `previous` 0, is taken as is), so a burst of load (the backlight, Wi-Fi) does not move the level.
- `lp_battery_spread_add(spreads, spread)` and `lp_battery_cell_seen(spreads)`: whether a cell is plugged in. With no cell the charger's output alone reaches the ADC: it reads 3.8 to 4.3 V and swings within milliseconds (measured on the board: 5 to 39 counts between the lowest and highest of 8 samples taken 4 ms apart), while a cell holds its voltage. `lp_battery_spreads_t` keeps the spreads of the last `LP_BATTERY_SPREADS` (8) bursts and the decision so far, with hysteresis: a burst is wide above `LP_BATTERY_SPREAD_MAX` (10 counts, about 100 mV); a cell is first seen after 8 calm bursts in a row, and stops being seen once `LP_BATTERY_WIDE_TO_HIDE` (2) of the last 8 are wide. So a lucky calm run of the charger alone (3 of the 19 bursts measured with no cell were calm) does not show a battery, and one burst of load on a cell does not hide it.
- `lp_battery_empty(reads, battery)`: counts in `*reads` the readings in a row that say the cell is empty (`present`, not on external power, 0 %; any other reading, or `NULL`, sets it back to 0; it stops counting at 255) and returns true once there were `LP_BATTERY_EMPTY_READS` (3) of them. The UI reads every 5 s, so that is about 10 s at 0 %, enough for a burst of load (Wi-Fi starting) not to switch the board off. False for a `NULL` `reads`. What follows is in [power](power.md).
- `lp_battery_percent(mv)`: the level of a one-cell LiPo from its voltage, interpolated between points of a typical discharge curve under light load: 3300 mV and below is 0 %, then 3600 (5 %), 3690 (10 %), 3730 (20 %), 3770 (30 %), 3800 (40 %), 3840 (50 %), 3870 (60 %), 3950 (70 %), 4020 (80 %), 4110 (90 %) and 4200 mV and above (100 %). While charging the voltage reads higher than at rest, so the level runs ahead until the charge ends.

## Source

- `lp_ui_platform_t.read_battery(out)` fills `out` and returns true, or returns false when there is no reading or the last one is stale (then every indicator is hidden); `present` false means there is a reading but no battery in it (on the board: no cell seen, or a voltage outside 3.0 to 4.35 V). The UI calls it from LVGL context at startup and every 5 s, so it must not block or take the LVGL lock, and should copy the reading atomically: on the board a task polls the charger and keeps the last reading. May be NULL: no indicators.
- The simulator reports the computer's own battery through `SDL_GetPowerInfo` (none on a desktop). The environment variable `LIFEPAD_BATTERY` replaces it while set, to show each state: a whole percent from 0 to 100, with a trailing `+` for external power (`12`, `47+`); anything else (such as `none`) means no battery.
- On the Rev 4.0 board the charger (an ETA6098) has no I2C: the board task reads the voltage through the CH32V003 and its charge status line every 2 s, and `read_battery` copies the last reading (see [firmware](../architecture/firmware.md), Battery).
- Nothing about the battery is saved.
- When the state becomes low (from any other state, the first reading included), the UI asks for the alert once ([sound](sound.md); silent if the screen is asleep then, and not replayed); the hysteresis keeps it from repeating while the level wavers around 15 %.

The screens that show it are described in [screens](../architecture/screens.md#battery).
