---
title: Export as JSON
status: active
---

# Export as JSON

`core/include/lifepad/export.h` writes the playgroup records and the current game as JSON for the companion page ([companion](../architecture/companion.md)). Plain C in `lifepad_core`, tested on the host; the firmware sends the text as it is.

## API

- `lp_export_records(out, size, records)`: the records as one JSON object. Returns the length written without the NUL; 0 (`out` untouched) for `NULL` arguments or a text that does not fit in `size`.
- `lp_export_game(out, size, game, format, stats, settings)`: the current game as one JSON object, with the same return rule; 0 also for an invalid `format`.
- `LP_EXPORT_RECORDS_MAX` and `LP_EXPORT_GAME_MAX` are sizes that hold any records and any game.
- Strings are escaped for JSON (`"`, `\`, control characters); names are UTF-8 as stored.

## Records

```json
{"games":3,"kinds":{"commander":2,"standard":0,"match":1},"first_won":1,"game_ms":5000,"longest_game_ms":3000,
 "last":{"time":1764460800,"kind":"match","winner":"LUIS"},
 "names":[{"name":"ANA","played":{"commander":2,"standard":0,"match":0},"won":{"commander":1,"standard":0,"match":0},
           "out":{"life":0,"poison":1,"commander":0,"conceded":0,"lost":0},
           "beaten_by":[{"name":"LUIS","games":2}],"streak":-1,"turn_ms":1200,"turns":6,"longest_game_ms":3000}]}
```

- `kinds`, `played` and `won` count Commander games, single Standard games and best-of-three matches apart. `last` is `null` before the first counted game.
- `names` lists only the entries in use, in the records' order; `beaten_by` only the names with at least one game; `out` counts the single games lost by each reason.
- Times are milliseconds; `time` is the local time in seconds since 1970 ([records](records.md)), 0 when unknown.

## Game

```json
{"format":"commander","players":3,"turn":1,"active":0,"first":0,"monarch":2,"extra_turns":0,"game_ms":61000,
 "ended":false,"winner":null,
 "seats":[{"name":"","color":"red","life":27,"poison":0,"tax":0,"out":null,"commander":[0,0,8]}]}
```

- `seats` has one entry per player: the name (the one `stats` kept once the game ended, otherwise the seat's saved name; `""` for "Player N", which the page writes in its own language), the color (the backup's word for it), life, poison, commander tax (in mana), commander damage taken from each seat, and `out` (`null`, or the reason: `life`, `poison`, `commander`, `conceded`, `lost`).
- `turn` is the hub's turn number; `monarch` and `winner` are a seat (from 0) or `null`; `winner` is set once the game ended.
