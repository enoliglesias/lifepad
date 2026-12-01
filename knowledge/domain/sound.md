---
title: Sound
status: active
---

# Sound

`lp_sound_t` (`core/include/lifepad/sound.h`) names the sounds the UI can ask the host to play. `lp_sound_steps` gives each one as a rhythm: durations in ms that alternate on and off, starting and ending with on. The board's buzzer has one fixed pitch (it has its own oscillator, switched through a transistor), so rhythm is the only thing a sound can change. The simulator and the board use the same steps.

| Sound | Steps (ms) | Length | Plays from | When |
|---|---|---|---|---|
| `LP_SOUND_ALERT` | 150 on, 150 off, 150 on | 0.45 s | Alerts | A reminder shows at End turn; a player goes out; Alerts or All is picked in Settings → Table → Sound; the battery becomes low; the battery empty card shows |
| `LP_SOUND_FANFARE` | A drum roll (25 on, 25 off, twelve times, the last gap 175), then 90 on, 70 off three times, 450 on, 150 off, 120 on, 70 off, 700 on | 2.72 s | Alerts | The winner card opens |
| `LP_SOUND_TURN` | 60 on | 60 ms | All | End turn with no reminder to show; First player |
| `LP_SOUND_TICK` | 20 on | 20 ms | All | Each step of a held life half; each dice flicker; each half turn of the coin |
| `LP_SOUND_LAND` | 120 on | 120 ms | All | The dice land; the coin lands |

- `lp_sound_steps(sound, &steps)` returns the number of steps and points `steps` at a static table. For an unknown sound it returns 0 and sets `steps` to `NULL`; a `NULL` `steps` is allowed and only the count is returned.
- Every sound has an odd number of steps (it ends on), at most `LP_SOUND_STEPS_MAX` (40), each at least `LP_SOUND_STEP_MIN_MS` (20), so a host that switches the buzzer over I2C keeps up.
- `lp_sound_plays(sound, level)`: whether `sound` plays at the Sound setting `level` (`lp_sound_level_t`, [settings](settings.md)). Nothing plays at `LP_SOUND_OFF`; the alert and the fanfare play at `LP_SOUND_ALERTS` and `LP_SOUND_ALL`; the others only at `LP_SOUND_ALL`. False for an unknown sound or level.

## In the UI

- `settings->sound` is Settings → Table → Sound: **Off** (the default), **Alerts** or **All**. Picking Alerts or All plays the alert, so the table knows what it will hear.
- `lp_ui_platform_t.play_sound(sound)` plays a sound. It is called from LVGL context and must not block. A new sound replaces one still playing. When it is `NULL` nothing sounds.
- `lpui_play_sound` asks the host only when `lp_sound_plays` allows it at the current level, the hook is set and the screen is not asleep.
- **End turn.** The alert when ending the turn queues a reminder card (an end-step reminder of the player who ended it, or an upkeep reminder of the next player) or shows the Monarch's draw pill, however many reminders show; otherwise the turn beep.
- **A player goes out.** The alert after any change to life or counters, a leave included (`lpui_after_change`), when the statistics record a player as out who was not before: life, poison, commander damage, Concede or Lost another way. Taking the change back and making it again alerts again.
- **The winner.** The fanfare when the winner card opens (the last player standing). The change that decided the game asks for its alert first, so the fanfare replaces it.
- **First player.** The turn beep with the flash of the chosen player.
- **Holding a life half.** A tick at each step of the hold that changes the life (the first one at the long press, then every 0.4 s; none at the life limit), so the steps can be counted without looking. A step that puts the player out asks for the alert after its tick, which replaces it.
- **Dice and coin.** A tick at each flicker of the rolling dice (every 70 ms for 0.9 s) and at each half turn of the flipping coin, and the land beep when the result shows.
- **Battery.** The alert once when the battery state becomes low ([battery](battery.md); silent if the screen is asleep then, and not replayed), and when the battery empty card shows ([power](power.md)), which wakes the screen first, so it sounds.
- Nothing else sounds: no life taps, menu buttons, keyboard, turn timer or power key.

## Hosts

- Simulator: `sim/main.c` logs the sound's name.
- Firmware: `lp_board_play_sound` hands it to the `lp_board` task, which switches the buzzer (CH32 EXIO6) on and off over I2C ([firmware](../architecture/firmware.md)).
