---
title: Knowledge Base Index
status: active
---

# Knowledge Base Index

Living snapshot of the current state of `lifepad`, structured with C4 and Diataxis. No changelogs.

## Structure

- **`architecture/`**
  - [`system-context.md`](architecture/system-context.md): C4 context and containers, repository layout, dependencies, build targets, tests.
  - [`screens.md`](architecture/screens.md): how the LVGL code implements `design/mockups.html`: modules, main menu pager, the six tables, player panels, hub, sheets, tools, settings, dim and sleep.
- **`domain/`**
  - [`game-state.md`](domain/game-state.md): `lp_game_t`: life, turns, the Monarch, poison and commander damage, and formats (Standard, Commander).
  - [`settings.md`](domain/settings.md): `lp_settings_t`: seat colors, layouts, rules, brightness and sleep.
  - [`randomness.md`](domain/randomness.md): the seeded generator, dice and coin.
- **`adr/`**
  - [`0001-use-c-and-lvgl.md`](adr/0001-use-c-and-lvgl.md)
  - [`0002-hardware-independent-core.md`](adr/0002-hardware-independent-core.md)
  - [`0003-generated-fonts-and-icons.md`](adr/0003-generated-fonts-and-icons.md)
- **`operational/`**
  - [`development-workflow.md`](operational/development-workflow.md): TDD, quality gates, building and running the simulator.
