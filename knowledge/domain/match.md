---
title: Best-of-three Match
status: active
---

# Best-of-three Match

`lp_match_t` (`core/include/lifepad/match.h`) is the score of a best-of-three match: Standard 1v1 played as a series of up to `LP_MATCH_GAMES` (3) games, where the first player to win `LP_MATCH_WINS` (2) games wins the match. `LP_MATCH_PLAYERS` is 2 (a `_Static_assert` keeps it so, since a player's opponent is the other seat). It is plain data next to the game, with no clock and no UI; the UI owns it (`ui.c`) and saves it with the game ([persistence](persistence.md)). Restarting the game for the next one (`lp_game_restart`) does not touch it.

| Field | Meaning |
|---|---|
| `on` | The game in progress is part of a match. |
| `wins[LP_MATCH_PLAYERS]` | Games each of the two players (seats 0 and 1) won, 0..`LP_MATCH_WINS`. |

## Functions

- `lp_match_start(match, on)`: a new match at 0-0, or no match with `on` false. Does nothing for `NULL`.
- `lp_match_on(match)`: whether a match is being played; false for `NULL`.
- `lp_match_wins(match, player)`: games won; 0 with no match or for a player other than 0 and 1.
- `lp_match_record_win(match, winner)`: one more game won by `winner`, called when a game ends. False (nothing changed) with no match, for an invalid player, or when the match already has a winner.
- `lp_match_set_wins(match, player, wins)`: sets a player's games won by hand (the match sheet), from 0 to `LP_MATCH_WINS` − 1: only a game played to its end decides a match, so a fix can take a win back but never hand out the deciding one. False (nothing changed) with no match, for an invalid player, or for `wins` of `LP_MATCH_WINS` or more.
- `lp_match_move_win(match, from, to)`: moves one game won from `from` to `to`, when the winner of the game just played is fixed. False (nothing changed) with no match, for invalid or equal players, when `from` has no win, or when `to` already won the match.
- `lp_match_winner(match)`: the player who won `LP_MATCH_WINS` games, or `LP_NO_PLAYER` (also with no match).
- `lp_match_played(match)`: the games won so far by either player (games that ended with a winner); 0 with no match.
- `lp_match_game(match)`: the number of the game being played, `lp_match_played` + 1 up to `LP_MATCH_GAMES`; 0 with no match.
- `lp_match_opponent(player)`: the other player of the match, or `LP_NO_PLAYER` for an invalid player.
- `lp_match_is_valid(match)`: for a match loaded from storage: `on` stored as 0 or 1, each count in 0..`LP_MATCH_WINS`, at most one winner, and both counts 0 with no match. False for `NULL`.

## In the UI

- The Play page's **Best of 3** switch (Standard only) is the setting `match_play` ([settings](settings.md)). Start begins a match (`lp_match_start(match, true)`) when the format is Standard, the game has `LP_MATCH_PLAYERS` players and the switch is on, and no match otherwise. Restart in the game menu replays the same game and keeps the score.
- Ending a game with a winner (`lpui_sheets_end_game`: the winner card, End game or Won the game) records the win. A game ended with no winner (only a blob that says so; the UI always picks one) counts for nobody, and the next game has the same number.
- After the end, the summary's right button is **Next game** while nobody has won the match (the game restarts, the score stays and the loser of the game starts) and **New match** once someone has (a new match at 0-0 with a random first player, even if the Play page's switch was turned off since, as Rematch keeps the game as it was); without a match it is Rematch.
- The panel chip and the match sheet show and fix the score while a game runs ([screens](../architecture/screens.md)). Fixes are not in the change history: the score is not a life or counter change. Once a game has ended the table is read-only; a wrong winner for the game just played, the deciding one included, is fixed from the final summary: the real winner's player detail has **Make winner**, which moves the game won (`lp_match_move_win`) and then the game's winner (`lp_stats_set_winner`), taking the move back if the second step fails, so the score and the winner never disagree; when the move is refused (only a blob where the winner has no win recorded) nothing changes.
