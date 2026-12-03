# 0005. One platform interface: board, tests, simulator

**Status:** accepted, 2026-12-03

## Context

Board and RTOS calls (flash storage, the key queue, the LVGL lock, delays,
graph memory) were scattered through the UI, guarded by `#ifdef HOST_TEST`.
Each guard was a place where the tests ran different code from the board,
and the H743 port would have meant editing every one.

## Decision

All of it sits behind `platform.h`, with one implementation per target:
`platform_f429.c` (the prototype board; replaced by `platform_h743.c` at the H743 port), `platform_test.c` (host tests) and
`sim/platform_sim.c` (the SDL simulator). No `HOST_TEST` remains in `App/`.

## Consequences

- The H743 port is one new `platform_h743.c` plus drivers, not a sweep.
- The simulator runs the firmware's own UI and engine, so screenshots and
  the README demo are the real screen.
- A new board-specific need means extending `platform.h` for all three.
