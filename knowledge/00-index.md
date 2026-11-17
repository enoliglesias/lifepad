---
title: Knowledge Base Index
status: active
---

# Knowledge Base Index

Living snapshot of the current state of `lifepad`, structured with C4 and Diataxis. No changelogs.

## Structure

- **`architecture/`**
  - [`system-context.md`](architecture/system-context.md): C4 context and containers, repository layout, dependencies, build targets, tests.
  - [`life-counter-screen.md`](architecture/life-counter-screen.md): the LVGL screens: format and player-count menus, the 2/3/4-player tables, orientation, buttons, event contexts, fonts and colors.
- **`domain/`**
  - [`game-state.md`](domain/game-state.md): `lp_game_t`, players, life range, formats (Standard, Commander) and the rules of each operation.
- **`adr/`**
  - [`0001-use-c-and-lvgl.md`](adr/0001-use-c-and-lvgl.md)
  - [`0002-hardware-independent-core.md`](adr/0002-hardware-independent-core.md)
- **`operational/`**
  - [`development-workflow.md`](operational/development-workflow.md): TDD, quality gates, building and running the simulator.
