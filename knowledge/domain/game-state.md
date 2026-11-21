---
title: Game State
status: active
---

# Game State

`lp_game_t` (`core/include/lifepad/game.h`) holds everything about one game: life, counters, the Monarch, turns and each player's reminders for up to `LP_MAX_PLAYERS` (4) players. It has no knowledge of the UI or the hardware. Every function validates its arguments (including a `NULL` game) and changes nothing when it returns false.

## Players and life

- `lp_game_init(game, players, starting_life)`: valid only for 1..4 players. Resets life (every slot, clamped), poison, commander damage, commander casts, the Monarch, turns and queued extra turns, "keep playing" flags, players who left and the players' reminders, and remembers `starting_life` for restarts.
- `lp_game_players(game)`: the player count, 0 for a game never initialized or `NULL`. The UI reads it through this function, not the struct.
- `lp_game_restart(game)`: `lp_game_init` with the same player count and starting life. False for a game that was never initialized.
- `lp_game_adjust(game, player, delta)`: adds `delta` to one player's life, clamped to `LP_LIFE_MIN` (-999) .. `LP_LIFE_MAX` (999). `lp_game_life` returns 0 for an inactive player.
- Life may go below zero: Magic ends the game at 0 or less but players still track it; the clamp only protects the on-screen label.

## Turns

- Players are numbered in seat order, which is also the turn order (clockwise around the table, see [screens](../architecture/screens.md)).
- After init, player 0 is both the **first player** and the **active player**, and the turn is 1.
- `lp_game_end_turn`: when the active player has an extra turn queued and is not out, they use one and stay active, and the turn number does not change (no round passes). Otherwise any extra turns they had queued are dropped (a player who is out loses them) and the next player in seat order (wrapping) who is not out becomes active; if everyone else is out, play simply moves on by one seat. Every time play passes the first player's seat, the turn goes up by one (up to `LP_TURN_MAX`, 999), even when the first player is out. The turn is therefore each player's own turn number, as players count it, extra turns aside.
- **Extra turns** ("take an extra turn after this one"): only the active player queues them, since they come from spells cast in their own turn; the rare instant that gives another player one is not tracked. `lp_game_add_extra_turn(game)` queues one, up to `LP_EXTRA_TURNS_MAX` (9); false for a game never initialized, a full queue, or an active player who is out. `lp_game_remove_extra_turn(game)` takes the newest back (for undo; false with none queued). `lp_game_extra_turns(game)` reads the count (0 for a game never initialized).
- `lp_game_take_back_turn(game, player, turn, extra_turns)`: for undoing an End turn: `player` is active again, with `turn` (1..999) and `extra_turns` (0..`LP_EXTRA_TURNS_MAX`) queued. False (nothing changed) for a game never initialized or a value out of range.
- `lp_game_set_turn(game, turn)`: corrects the turn, 1..999; false for a game never initialized.
- `lp_game_set_first_player(game, player)`: that player becomes first and active, the turn restarts at 1 and queued extra turns are dropped. The game menu's First player picks the player at random among those who are not out (among all of them if everyone is); Rematch and New match pick at random among all players, and Next game in a best-of-three match gives it to the loser of the game.

## Monarch

- At most one player is the Monarch; `lp_game_monarch` returns `LP_NO_PLAYER` when nobody is.
- `lp_game_toggle_monarch(game, player)`: makes `player` the Monarch, or removes it if `player` already is.
- When the Monarch leaves the game by conceding or losing another way (`lp_game_set_left`), the crown passes on as CR 724.4 says: to the active player, or, when the Monarch is the active player (or the active player is out), to the next player after the active player in turn order who is not out; to nobody when no one is left.

## Counters

- Poison and commander damage are 0..`LP_COUNTER_MAX` (99), clamped.
- `lp_game_adjust_poison(game, player, delta)`.
- `lp_game_adjust_commander_damage(game, victim, source, delta, lowers_life)`: damage taken by `victim` from `source`'s commander (`victim != source`). With `lowers_life`, the victim's life changes by the opposite of the change actually applied after clamping, so clamped taps never cost life.
- Commander tax: `commander_casts[p]` counts the times each player cast their commander from the command zone, 0..`LP_COMMANDER_CASTS_MAX` (49), clamped. `lp_game_adjust_commander_casts(game, player, delta)` changes it (any `delta`, bounded before it is added), `lp_game_commander_casts(game, player)` reads it and `lp_game_commander_tax(game, player)` is the extra mana to pay, 2 per cast (0..98). One count per player: partner commanders are not tracked separately.
- Rules that hide counters live in [settings](settings.md); the game keeps the values either way.

## Out of the game

- A player can have several reasons to have lost at once: `LP_OUT_LIFE` (life 0 or less), `LP_OUT_POISON` (`LP_POISON_LETHAL`, 10, or more) and `LP_OUT_COMMANDER` (`LP_COMMANDER_DAMAGE_LETHAL`, 21, or more from one commander).
- `lp_game_keep_in(game, player)`: keeps a player in the game (cards such as "you can't lose the game") by accepting every reason they have now, stored as `LP_OUT_MASK` bits in `kept_reasons`. False when the player has no reason. Each accepted bit clears by itself as soon as its reason does, after any life or counter change, so the next lethal change of that kind puts the player out again, and a different reason puts them out at once.
- `lp_game_kept_in(game, player)` reads those bits (0 for an invalid player); `lp_game_set_kept_in(game, player, reasons)` sets them back, keeping only the reasons the player has now, so undoing a change ([history](history.md)) restores a player kept in. False for an invalid player or bits outside `LP_OUT_ALL`.
- **Leaving** for a reason Lifepad cannot see: `lp_game_set_left(game, player, how)` with `LP_LEAVE_CONCEDED` (conceded) or `LP_LEAVE_LOST` (lost another way: an empty library, a card that says so), or `LP_LEAVE_NONE` to bring the player back. It passes the Monarch on (see above) when a Monarch leaves; coming back moves nothing. False for an invalid player or `how`, or when `how` is already the player's state. `lp_game_left(game, player)` reads it (`LP_LEAVE_NONE` for an invalid player). A player who left is out whatever their totals, cannot be kept in (`lp_game_keep_in` returns false), and keeps their life and counters. Leaving does not pass the turn: CR 800.4j lets a turn whose active player left run to its end, and End turn then skips them.
- `lp_game_is_out(game, player)`: the player left, or has a reason that was not accepted.
- `lp_game_out_reason(game, player, &source)`: for a player who left, `LP_OUT_CONCEDED` or `LP_OUT_LOST`; otherwise the first reason, in the order above, that was not accepted; if all were, the first current one; `LP_OUT_NONE` otherwise or for an invalid player. For `LP_OUT_COMMANDER`, `source` (may be `NULL`) gets the commander's seat; otherwise it is left as is.
- Counters are checked whether or not their rule is on. Turning a rule off hides its counter but keeps the value, so a lethal count set earlier still puts the player out.

## Reminders

Each player's own reminders for triggers that repeat every turn (lose 1 life each upkeep, draw an extra card at the end step), up to `LP_REMINDERS_MAX` (3) per player. They belong to the game: a restart, a rematch or a new game starts without them.

- `lp_reminder_t`: `when` (`LP_REMINDER_UPKEEP`: when the player's turn begins; `LP_REMINDER_END_STEP`: when they end it), `what` (`LP_REMINDER_LOSE_LIFE`, `LP_REMINDER_GAIN_LIFE`, `LP_REMINDER_DRAW`, or `LP_REMINDER_OTHER`, a trigger with no text) and `amount` (1..`LP_REMINDER_AMOUNT_MAX`, 20, life or cards; 0 for `LP_REMINDER_OTHER`).
- `lp_game_add_reminder(game, player, reminder)`: appends it. False for an invalid player, a full list, an unknown `when` or `what`, or an amount outside 1..20 for life and draw; the amount of `LP_REMINDER_OTHER` is ignored and stored as 0.
- `lp_game_remove_reminder(game, player, index)`: removes one; the later ones move down. False for an invalid player or index.
- `lp_game_reminder_count(game, player)` (0 for an invalid player) and `lp_game_reminder(game, player, index, &reminder)` (false for an invalid player or index, `reminder` untouched) read them.
- Not logged in the [history](history.md): adding or removing one is not a change of the totals. The game itself never acts on them; the UI shows them and applies a life reminder through the history when the player taps Apply ([screens](../architecture/screens.md)).

## Helpers for the summary

- `lp_game_last_player(game)`: with 2 or more players, the only one who is not out; `LP_NO_PLAYER` otherwise.
- `lp_game_commander_damage_dealt(game, source)` and `lp_game_commander_damage_taken(game, victim)`: sums over the commander damage matrix; 0 for an invalid player.

## Validation

`lp_game_is_valid(game)` checks a whole struct loaded from storage: 1..4 players, life within the clamp, counters within 0..99, no commander damage from oneself, active and first player in range, turn 1..999, at most `LP_EXTRA_TURNS_MAX` extra turns queued, a Monarch that is a player or `LP_NO_PLAYER`, `kept_reasons` with only `LP_OUT_ALL` bits, commander casts within 0..49, each `left` an `lp_leave_t`, and for each player at most 3 reminders, each with a known `when` and `what` and an amount that fits it, and every slot past the count zeroed. `starting_life` is not checked (a restart clamps it).

## Formats

`lp_format_t` (`core/include/lifepad/format.h`) names the formats a game can be started in:

| Format | Starting life | Players |
|---|---|---|
| `LP_FORMAT_STANDARD` | 20 | 2 |
| `LP_FORMAT_COMMANDER` | 40 | 2..4 |

- `lp_format_starting_life`, `lp_format_min_players`, `lp_format_max_players` return those values, or 0 for a value that is not a format.
- `lp_format_new_game(game, format, players)` starts a game through `lp_game_init`; false (game untouched) for an invalid format or player count.
- The game does not store its format; the UI remembers it to show commander damage (chips, summary, player detail) and the commander tax (chip, counters sheet) only in Commander and to describe the game on the Resume / Last game card.
