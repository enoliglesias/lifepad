---
title: Development Workflow & TDD Protocol
status: active
---

# Development Workflow & TDD Protocol

## TDD cycle
Every feature or fix follows Red -> Green -> Refactor:
1. **RED**: failing test in `core/tests/` (own `CHECK` macro, since `assert` is compiled out in Release).
2. **GREEN**: minimal code in `core/src/`.
3. **REFACTOR**: clean up with tests green.

Logic that touches the display, touch or the OS stays out of `core/` so it remains testable on the host.

## Quality gates (`c-check`)
All must pass with zero warnings in the project's own code:
- Build (`cmake --build build`): `lifepad_core`, `lifepad_ui`, `lifepad_sim`, `test_game` and `test_format` use `/W4 /WX` on MSVC.
- `ctest --test-dir build --output-on-failure`.

## Building and running the simulator (Windows)
`.\scripts\sim.ps1` from any PowerShell loads the MSVC environment (through a temporary batch file, because nested quotes break `cmd /c` on paths with spaces), configures on first run, builds, runs the tests and launches `build\bin\lifepad_sim.exe`. First configure downloads LVGL and SDL2.

By hand, from a Developer PowerShell: `cmake -S sim -B build -G Ninja`, `cmake --build build`, `ctest --test-dir build`.

## Gotchas
- LVGL allocates the full-screen SDL draw buffer (480x480x2 bytes) from its own memory pool, so `LV_MEM_SIZE` in `sim/lv_conf.h` must be larger than that; too small a pool gives a black window with no error.
- LVGL must be built as a DLL under MSVC (see [system context](../architecture/system-context.md)).

## Knowledge sync (`sync-knowledge`)
Update `knowledge/` to the target state before implementing code that changes architecture, data structures or behavior.

## Constraints
- Git history and remote operations only happen on explicit request from the repository owner.
