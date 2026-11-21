---
title: Change History and Group Life Changes
status: active
---

# Change History and Group Life Changes

`lp_history_t` (`core/include/lifepad/history.h`) is the log of the last life and counter changes of a game, of players leaving it or coming back, and of End turn and queued extra turns, and the way the UI applies them: each `lp_history_*` change function changes the game (`lp_game_t`), records the statistics (`lp_stats_t`) and logs the change in one call, so undoing it can restore all three. Like the statistics it is plain data with no clock; the UI owns it (`ui.c`) and saves it with the game ([persistence](persistence.md)).

## What it keeps

A ring of the last `LP_HISTORY_SIZE` (48) entries (End turn takes one per turn, so it holds a few rounds of a 4-player game); the oldest is dropped when a new one does not fit. A group action takes one entry for its head plus one per player it changed (a 4-player drain takes 5); a swap takes 3. When a group or swap head is dropped, the changes it made stop being part of a group and become ordinary entries, undone one at a time. Each `lp_change_t` (20 bytes):

| Field | Meaning |
|---|---|
| `kind` | `LP_CHANGE_LIFE`, `LP_CHANGE_POISON`, `LP_CHANGE_COMMANDER`, `LP_CHANGE_TAX` (commander casts; `counter` is the change in casts), `LP_CHANGE_LEAVE` (a player left the game or came back), `LP_CHANGE_TURN` (End turn), `LP_CHANGE_EXTRA_TURN` (an extra turn queued), `LP_CHANGE_GROUP` (the head of a group action) or `LP_CHANGE_SWAP` (the head of a life swap); a head changes nothing itself. |
| `player` | The player changed; for a group head, the player who did the action; for a swap head, the player who asked for it; for End turn, the player who ended their turn; for an extra turn, the player who queued it. |
| `source` | For commander damage, the commander's seat; for a group head, the `lp_group_t` action; for a swap head, the other player; for a leave, the player's `lp_leave_t` before it; for End turn, the player whose turn began (the same one after an extra turn); else 0. |
| `life` | The life change actually applied (after clamping); for a group head, the action's amount; 0 for a swap head; for a leave, the Monarch before it (`LP_NO_PLAYER` for none); for End turn, how much the turn number went up (0 or 1). |
| `counter` | The poison, commander damage or commander casts change actually applied; for a leave, the new `lp_leave_t`; for End turn, the extra turns queued before it. |
| `turn_ms`, `longest_ms` | For End turn, the time of the turn it closed and the player's longest turn before it, restored on undo; else 0. |
| `lowest` | The player's lowest life in the statistics before the change, restored on undo; 0 for End turn and extra turns. |
| `turn` | `lp_game_turn` when the change happened. |
| `flags` | `LP_CHANGE_IN_GROUP` on every change made by a group action or a swap (undone together with its head). |
| `kept` | The player's accepted reasons to be out (`lp_game_kept_in`) before the change, restored on undo, so undoing a change never puts out a player who had been kept in; 0 for End turn and extra turns. |

A change that applies nothing (a tap at the life limit, or poison already at 0) is not logged.

## Changing

- `lp_history_life(h, game, stats, player, delta, merge)`: adds `delta` to the player's life.
- `lp_history_poison(h, game, stats, player, delta, merge)`: adds `delta` to the player's poison.
- `lp_history_tax(h, game, stats, player, delta, merge)`: adds `delta` casts of `player`'s commander (each one +2 tax).
- `lp_history_commander(h, game, stats, victim, source, delta, lowers_life, merge)`: adds `delta` to the damage `victim` took from `source`'s commander and, with `lowers_life`, changes the victim's life by the opposite amount (one log entry for both).
- With `merge`, the change is added to the newest entry when that entry is for the same player, kind and source, in the same turn, not part of a group, and goes in the same direction (the sign of the counter change when there is one, else of the life change; commander damage that lowers life merges with more of the same); otherwise it starts a new entry. The merged entry keeps the lowest life and the kept reasons from before its first change. The UI merges a burst of taps or a hold (while the delta pill shows) and repeated taps on one row of the counters sheet, so the log reads "−7 life", not seven lines of "−1". A change in the other direction starts a new entry, so undo never mixes a loss with a gain.
- `lp_history_group(h, game, stats, actor, action, amount)` with `amount` in 1..`LP_GROUP_AMOUNT_MAX` (99):
  - `LP_GROUP_DRAIN`: each opponent of `actor` loses `amount`; `actor` gains the total life actually lost.
  - `LP_GROUP_OPPONENTS_LOSE`: each opponent of `actor` loses `amount`.
  - `LP_GROUP_ALL_LOSE` / `LP_GROUP_ALL_GAIN`: every player loses / gains `amount`.
  - Opponents and "every player" leave out the players who are out (`lp_game_is_out`); a player kept in counts. A player who is out cannot drain or make each opponent lose (false); the "everyone" actions do not depend on the actor. It logs a head entry, then one entry per player whose life changed, all undone together.
- `lp_history_swap(h, game, stats, player, other)`: exchanges the two players' life totals ("exchange life totals": each gains or loses the difference, so the statistics count it as life lost and gained). Both must be players of the game, different, and not out. It logs a swap head, then one life entry per player, all undone together like a group; with equal totals nothing changes and nothing is logged (true). Never merges, and nothing merges into it later.
- `lp_history_leave(h, game, stats, player, how)`: `lp_game_set_left` (the player concedes, loses another way, or comes back with `LP_LEAVE_NONE`), logged with the Monarch before it, so undoing the leave of a Monarch gives them the crown back. Never merges. False when `lp_game_set_left` is.
- `lp_history_end_turn(h, game, stats)`: closes the turn in the statistics (`lp_stats_end_turn`), ends it (`lp_game_end_turn`, which uses a queued extra turn when there is one) and logs it with what undo needs: the player who ended, the one whose turn began, whether the turn number went up, the extra turns queued before, and the closed turn's time and the player's longest turn before it. Never merges, and nothing merges into it later.
- `lp_history_extra_turn(h, game, stats, player)`: `lp_game_add_extra_turn` for `player`, who must be the active player; logged so Undo takes it back. False also when `lp_game_add_extra_turn` is.
- `lp_history_set_first_player(h, game, player)`: `lp_game_set_first_player` (first and active, turn 1, no extra turns queued), then removes the End turn and extra turn entries and keeps the others in order, groups whole: a new turn order makes the old passes meaningless, and undoing them would hand the turn to someone the new order does not name. The game menu's First player calls it. False when `lp_game_set_first_player` is.
- Every change function returns false (nothing changed or logged) for NULL arguments, an invalid player or source, a game never started, or a game that has ended (`stats->ended`). The caller then calls `lp_stats_update_out` (the UI's `lpui_after_change`).

## Undoing and reading

- `lp_history_undo(h, game, stats)`: removes the newest entry, or the newest group action or swap with all its changes, and applies the opposite changes: life, poison, commander damage and commander casts go back, the statistics subtract the life lost or gained and get the lowest life back; a leave puts the player back as they were and, when the player who left was the Monarch, gives them the crown back (a crown given away later with the picker stays put otherwise); a leave changes neither the lowest life nor the kept reasons, so its undo leaves them alone. Undoing an End turn makes the player who ended it active again (`lp_game_take_back_turn`) with the turn number it had (less what the pass added, never below 1, so a Turn − / + correction made since stays) and the extra turns queued before, and takes the closed turn back from the statistics (`lp_stats_turn_undone`): the turn keeps its time plus the time since the pass. Undoing an extra turn removes it from the queue (`lp_game_remove_extra_turn`). Entries are undone newest first, so changes made after a pass are undone before it. False with an empty log or an ended game.
- `lp_history_count(h)` and `lp_history_entry(h, index)` (0 is the newest; NULL out of range) list the log; the UI shows a group or a swap as one row from its head and skips its members.
- `lp_history_clear(h)` empties it: new game, restart, rematch, Next game and New match.
- `lp_history_is_valid(h, game)` checks a log loaded from storage: count and ring position; for every entry a known kind, a player of the game, a valid source (another player's commander, a group action, or for a swap head another player, with no life or counter change and no flags), known flags and kept reasons, a turn in 1..`LP_TURN_MAX`, no life change on poison and tax entries, a leave whose old and new states are different `lp_leave_t` values, whose Monarch is a player of the game or `LP_NO_PLAYER` and which is not part of a group, a tax change within ±`LP_COMMANDER_CASTS_MAX`, a lowest life within the life range, a life change within what the life range allows (a group head's amount in 1..`LP_GROUP_AMOUNT_MAX`) and a counter change within ±`LP_COUNTER_MAX`; an End turn with players of the game as the one who ended and the one who began, a turn number change of 0 or 1, 0..`LP_EXTRA_TURNS_MAX` extra turns before, and no lowest life, flags or kept reasons; an extra turn with nothing but its player and turn; no turn times on other entries; and the oldest entry not part of a group.

End turn and queued extra turns are logged. Turn − / + (which already corrects the turn number), the Monarch (except when it passes on because its holder left), the first player and keeping a player in are not.
