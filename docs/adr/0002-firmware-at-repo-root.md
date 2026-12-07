# 0002. The firmware sits at the repository root

**Status:** accepted, 2026-11

## Context

STM32CubeMX generates `Core/`, `Drivers/`, `Middlewares/` and the `.ioc`
project at fixed paths, and regenerates them in place. Moving them breaks
regeneration and the vendor build.

## Decision

The firmware lives at the repository root. All project code is in `App/`;
`Core/` holds only CubeMX output, touched in two places (`#include
"app_init.h"` and `App_RTOS_Init()` in `main.c`). Hardware is in `hardware/`,
the simulator in `sim/`, local-only material in `_reference/` (git-ignored; where to get it:
[What's not in this repo](../../README.md#whats-not-in-this-repo)).

## Consequences

- CubeMX can regenerate without losing work.
- The root is busier than a typical project; README and `docs/README.md`
  point readers at `App/` and the docs.
