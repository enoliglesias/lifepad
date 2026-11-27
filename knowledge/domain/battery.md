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

## Source

- `lp_ui_platform_t.read_battery(out)` fills `out` and returns true, or returns false when there is no reading or the last one is stale (then every indicator is hidden); `present` false means the charger answered but sees no battery. The UI calls it from LVGL context at startup and every 5 s, so it must not block or take the LVGL lock, and should copy the reading atomically: on the board a task polls the charger and keeps the last reading. May be NULL: no indicators.
- The simulator reports the computer's own battery through `SDL_GetPowerInfo` (none on a desktop). The environment variable `LIFEPAD_BATTERY` replaces it while set, to show each state: a whole percent from 0 to 100, with a trailing `+` for external power (`12`, `47+`); anything else (such as `none`) means no battery.
- On the Rev 4.0 board the charger (an ETA6098) has no I2C: the level has to be estimated from the battery voltage, which the CH32V003 helper reads through a divider, and its charge status line only tells charging from not charging (see [firmware](../architecture/firmware.md)). The firmware does not pass `read_battery` yet; the plan is in the battery notes of `firmware/README.md`.
- Nothing about the battery is saved.

The screens that show it are described in [screens](../architecture/screens.md#battery).
