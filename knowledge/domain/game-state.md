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

## Current scope

Only life totals exist. Commander damage, poison and other counters, dice, timers and format selection are not implemented yet.
