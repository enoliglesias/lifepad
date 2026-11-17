---
title: Game State
status: active
---

# Game State

`lp_game_t` (`core/include/lifepad/game.h`) holds the life totals of up to `LP_MAX_PLAYERS` (4) players and how many are in play. It has no knowledge of the UI or the hardware.

## Rules

- `lp_game_init(game, players, starting_life)`: valid only for 1..4 players; otherwise it returns false and leaves the game untouched. On success every life slot (also unused ones) is set to the starting life, clamped.
- `lp_game_adjust(game, player, delta)`: adds `delta` to one player's life and clamps the result to `LP_LIFE_MIN` (-999) .. `LP_LIFE_MAX` (999). Returns false, changing nothing, if `player` is not an active player.
- `lp_game_life(game, player)`: returns the life, or 0 for a player that is not active.
- Life may go below zero: Magic ends the game at 0 or less but players still track it; the clamp only protects the on-screen label from overflowing.

## Formats

`lp_format_t` (`core/include/lifepad/format.h`) names the formats a game can be started in:

| Format | Starting life | Players |
|---|---|---|
| `LP_FORMAT_STANDARD` | 20 | 2 |
| `LP_FORMAT_COMMANDER` | 40 | 2..4 |

- `lp_format_starting_life`, `lp_format_min_players`, `lp_format_max_players` return those values, or 0 for a value that is not a format (`LP_FORMAT_COUNT` or anything outside the enum).
- `lp_format_new_game(game, format, players)` starts a game through `lp_game_init` with the format's starting life. It returns false and leaves the game untouched if the format is invalid or `players` is outside its range.
- The game does not remember its format; only the life totals and the player count are kept.

## Current scope

Life totals and format selection exist. Commander damage, poison and other counters, dice and timers are not implemented yet.
