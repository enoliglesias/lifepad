---
title: Game State
status: active
---

# Game State

`lp_game_t` (`core/include/lifepad/game.h`) holds everything about one game: life, counters, the Monarch and turns for up to `LP_MAX_PLAYERS` (4) players. It has no knowledge of the UI or the hardware. Every function validates its arguments (including a `NULL` game) and changes nothing when it returns false.

## Players and life

- `lp_game_init(game, players, starting_life)`: valid only for 1..4 players. Resets life (every slot, clamped), poison, commander damage, the Monarch and turns, and remembers `starting_life` for restarts.
- `lp_game_players(game)`: the player count, 0 for a game never initialized or `NULL`. The UI reads it through this function, not the struct.
- `lp_game_restart(game)`: `lp_game_init` with the same player count and starting life. False for a game that was never initialized.
- `lp_game_adjust(game, player, delta)`: adds `delta` to one player's life, clamped to `LP_LIFE_MIN` (-999) .. `LP_LIFE_MAX` (999). `lp_game_life` returns 0 for an inactive player.
- Life may go below zero: Magic ends the game at 0 or less but players still track it; the clamp only protects the on-screen label.

## Turns

- Players are numbered in seat order, which is also the turn order (clockwise around the table, see [screens](../architecture/screens.md)).
- After init, player 0 is both the **first player** and the **active player**, and the turn is 1.
- `lp_game_end_turn`: the next player (wrapping) becomes active. When play comes back to the first player, the turn goes up by one (up to `LP_TURN_MAX`, 999). The turn is therefore each player's own turn number, as players count it.
- `lp_game_set_turn(game, turn)`: corrects the turn, 1..999; false for a game never initialized.
- `lp_game_set_first_player(game, player)`: that player becomes first and active and the turn restarts at 1 (the UI picks the player at random).

## Monarch

- At most one player is the Monarch; `lp_game_monarch` returns `LP_NO_PLAYER` when nobody is.
- `lp_game_toggle_monarch(game, player)`: makes `player` the Monarch, or removes it if `player` already is.

## Counters

- Poison and commander damage are 0..`LP_COUNTER_MAX` (99), clamped.
- `lp_game_adjust_poison(game, player, delta)`.
- `lp_game_adjust_commander_damage(game, victim, source, delta, lowers_life)`: damage taken by `victim` from `source`'s commander (`victim != source`). With `lowers_life`, the victim's life changes by the opposite of the change actually applied after clamping, so clamped taps never cost life.
- Rules that hide counters live in [settings](settings.md); the game keeps the values either way.

## Formats

`lp_format_t` (`core/include/lifepad/format.h`) names the formats a game can be started in:

| Format | Starting life | Players |
|---|---|---|
| `LP_FORMAT_STANDARD` | 20 | 2 |
| `LP_FORMAT_COMMANDER` | 40 | 2..4 |

- `lp_format_starting_life`, `lp_format_min_players`, `lp_format_max_players` return those values, or 0 for a value that is not a format.
- `lp_format_new_game(game, format, players)` starts a game through `lp_game_init`; false (game untouched) for an invalid format or player count.
- The game does not store its format; the UI remembers it to show commander damage only in Commander and to describe the game on the Resume card.
