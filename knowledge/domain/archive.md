---
title: Game archive
status: active
---

# Game archive

Every finished game as one line of a CSV file the host keeps (on the board, `lifepad/GAMES.CSV` on the microSD card). Unlike the playgroup records ([records](records.md)) it has no size limit and keeps every game, named players or not, so it doubles as an export: open the file on a computer. `core/include/lifepad/archive.h` only builds the text; the host appends it.

## Format

- Fields are separated by `;` (what Excel opens directly with a Spanish locale) and lines end in `\r\n`. No field can hold a `;`, a quote or a line break (names use only `A`-`Z`, `Ñ`, `-` and space), so nothing is quoted.
- The text is UTF-8. `lp_archive_header()` starts with the UTF-8 byte order mark, so Excel shows `Ñ`, then the column names; the host writes it once, when it creates the file.
- Values are in English whatever the screen's language, so games played in either language read the same.
- Times are `H:MM:SS` (hours not limited to 24); dates are `YYYY-MM-DD HH:MM` local time; both open as dates and times in a spreadsheet.

| Column | Value |
|---|---|
| `id` | `lp_records_game_key` of the statistics as 8 hex digits: the same game keeps it after a winner fix |
| `date` | when the game ended (for a winner fix, when it was fixed), from `platform->read_time`; empty when the clock is not set (on the board, until the companion page or the USB link sets it) |
| `format` | `commander` or `standard` |
| `players` | 2 to 4 |
| `match_game` | in a best-of-three match, which game this was (1 to 3); otherwise empty |
| `first` | the seat that went first, 1 to 4 |
| `winner` | the winning seat, 1 to 4 |
| `winner_name` | its saved name; empty for "Player N" |
| `length` | the game's time on screen |
| `turn` | the turn number when it ended (the hub's turn counter) |

Then the same seven columns for each seat 1 to 4, `p1_name` … `p4_wins`, empty for seats not in the game:

| Column | Value |
|---|---|
| `pN_name` | the saved name the game kept; empty for "Player N" |
| `pN_life` | life at the end |
| `pN_out` | how the player went out: `life`, `poison`, `commander`, `conceded`, `lost`; empty for a player still in |
| `pN_out_turn` | the turn number when the player went out; empty for a player still in |
| `pN_turns` | turns the player finished |
| `pN_turn_time` | time in the player's own turns |
| `pN_wins` | in a match, games the player has won counting this one; otherwise empty |

## API

- `lp_archive_header()`: the byte order mark, the column names and `\r\n`. Never `NULL`.
- `lp_archive_line(out, size, stats, game, format, match, time)`: writes the line for a finished game (with its `\r\n`) and returns true. False, with `out` untouched, for `NULL` arguments, a game that has not ended or has no winner, a game of more than `LP_MAX_PLAYERS`, an invalid format, or a line that does not fit in `size`. `LP_ARCHIVE_LINE_MAX` bytes always fit. `match` may be NULL or off (no match); `time` 0 leaves `date` empty.

## In the UI

- `lpui_sheets_end_game` asks the host to append the line (`platform->archive_game`) right after the game ends and the records count it, for every game that ends with a winner, games in a match included.
- A winner fix (Make winner) appends the game again with the new winner: the line has the same `id`, and the last line of each `id` is the right one. The file is only ever appended to.
- Delete last game and Reset records change only the records, never the archive.
- `archive_game` must not block (on the board, it copies the line for the card's task). When it returns false the line is lost; nothing retries it.
