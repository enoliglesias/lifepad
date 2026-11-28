---
title: Game Statistics
status: active
---

# Game Statistics

`lp_stats_t` (`core/include/lifepad/stats.h`) collects what the game summary shows. It is plain data next to `lp_game_t`: the game does not know about it, and `core/` never reads a clock. The UI owns it (`ui.c`), reports elapsed milliseconds and events, then reads the totals back. Time counts while a table is shown and the screen is awake, whether or not the turn timer rule is on. Every function validates its arguments and changes nothing when it returns false.

## What it keeps

| Field | Meaning |
|---|---|
| `game_ms` | Time the game has been on screen with the screen awake. |
| `current_turn_ms` | Time of the turn in progress (the hub clock shows it). |
| `turn_ms[p]`, `turns[p]`, `longest_turn_ms[p]` | Finished turns of each player: total time, count and the longest one. |
| `monarch_ms[p]` | Time each player has held the Monarch. |
| `life_lost[p]`, `life_gained[p]` | Sum of every life change actually applied, by sign (taps, holds, commander damage that lowers life and group actions such as drains); an undone change is taken back out. |
| `lowest_life[p]` | The lowest total each player reached; undoing a change restores the value from before it, so an undone dip does not count. |
| `out_round[p]`, `out_reason[p]`, `out_source[p]` | When each player went out (the turn number, 0 while in), why (`lp_out_reason_t`, including `LP_OUT_CONCEDED` and `LP_OUT_LOST` for a player who left) and, for commander damage, whose commander. |
| `ended`, `winner` | Whether the game is finished, and its winner (`LP_NO_PLAYER` for none). |
| `names[p]` | Each seat's saved name when the game ended (`""` for the default "Player N"), so a finished game keeps the names it was played with even if the settings change later. |

## Events

- `lp_stats_reset(stats, game)`: zeroes everything and sets each lowest life to the current total. Called for a new game, a restart, a rematch, Next game and New match.
- `lp_stats_tick(stats, game, ms)`: adds `ms` to the game time, the turn in progress and the Monarch's time (saturating). Ignored once the game has ended.
- `lp_stats_end_turn(stats, game)`: closes the active player's turn (count, total, longest; counts saturate) and starts a new one at 0. `lp_history_end_turn` calls it before `lp_game_end_turn`. Ignored for a game never started or once the game has ended.
- `lp_stats_turn_undone(stats, game, player, turn_ms, longest_ms)`: takes back a turn closed by `lp_stats_end_turn` when its End turn is undone: one turn and `turn_ms` less for `player` (never below 0), their longest turn back to `longest_ms` (its value before), and `turn_ms` added to the turn in progress, so the turn handed back keeps its time plus the time since the pass. False (nothing changed) for `NULL` arguments, an invalid player or an ended game.
- `lp_stats_restart_turn(stats)`: drops the time of the turn in progress, for example when the first player is picked. Turns already played stay, so picking the first player mid-game can show fewer rounds than turns played.
- `lp_stats_life_changed(stats, game, player, delta)`: records a life change already applied to the game (saturating) and lowers `lowest_life` when the new total is lower. Ignored once the game has ended.
- `lp_stats_life_undone(stats, game, player, delta, lowest)`: takes back a change of `delta` that `lp_stats_life_changed` recorded (subtracting it from the life lost or gained, never below 0) and sets the lowest life back to `lowest`. Used by `lp_history_undo` ([history](history.md)). Ignored once the game has ended.
- `lp_stats_update_out(stats, game)`: records, for every player who has just gone out (`lp_game_is_out`), the current turn number and the reason; a player who comes back is cleared, and one who comes back from leaving the game while a total still puts them out is recorded again with that reason and the current turn. Ignored once the game has ended.
- `lp_stats_out_mask(stats)`: one bit per seat (bit 0 is seat 0) for every player with an `out_round`, 0 for `NULL`. The UI compares it before and after `lp_stats_update_out` to hear who just went out ([sound](sound.md)).
- `lp_stats_end(stats, game, settings, winner)`: closes the turn in progress as a played turn, copies the name of each seat in the game from `settings` (other seats stay empty), then marks the game ended with `winner` (a player or `LP_NO_PLAYER`; the UI always passes a player). False for `NULL` arguments (`settings` included), a game that was never started, an invalid winner, or a game that had already ended.
- `lp_stats_set_winner(stats, game, winner)`: fixes the winner of an ended game (a wrong pick on the winner card, in End game or with Won the game); the names and times it kept stay. False for `NULL` arguments, a game that has not ended or that ended with no winner (that is not a wrong pick), a player not in the game (`LP_NO_PLAYER` included), or the player who already is the winner.

## Reading

- `lp_stats_turns`, `lp_stats_turn_ms`, `lp_stats_longest_turn_ms`: include the turn in progress for the active player while the game runs.
- `lp_stats_average_turn_ms`: total time divided by turns, 0 with no turns.
- `lp_stats_slowest_player(stats, game)`: the player with the longest single turn (the summary shows their time in gold), `LP_NO_PLAYER` when no time was counted. On a tie the first in seat order wins.
- `lp_stats_name(stats, seat)`: the name a finished game kept for `seat`, `""` for the default, while running or for an invalid seat.
- `lp_stats_clear_clocks(stats)`: zeroes every time field, so the UI can tell a real change from time passing before deciding to save.
- `lp_stats_is_valid(stats, game)`: checks data loaded from storage (winner, reasons, sources, the kept names with `lp_settings_is_stored_name`, and the `ended` byte).

The game adds two helpers the summary uses: `lp_game_last_player(game)` (the only player not out, or `LP_NO_PLAYER`) and `lp_game_commander_damage_dealt(game, source)` / `lp_game_commander_damage_taken(game, victim)` (sums over the matrix).
