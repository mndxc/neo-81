# CLAUDE.md

Guidance for AI coding sessions in this repo. Humans: start at [README.md](README.md); the same rules are in [CONTRIBUTING.md](CONTRIBUTING.md).

## Layout

The firmware sits at the repo root (`App/`, `Core/`, `Drivers/`…) because CubeMX and CMake expect it there; don't move it. All custom code lives in `App/`; `Core/` holds only CubeMX output (the `main.c` touch points are `#include "app_init.h"` and `App_RTOS_Init()`). Hardware is in [hardware/](hardware/README.md). Everything local-only (TI-81 Guidebook, datasheets, KiCad libraries, teardown photos, archived process files) lives in `_reference/`, which is git-ignored as a whole: never commit from it.

## Where to look

| Task touches | Read first |
|---|---|
| Open work, what to do next | [ROADMAP.md](ROADMAP.md) |
| Calculator behaviour | `_reference/guidebook/TI81Guidebook.md` (the spec), [docs/DEVIATIONS.md](docs/DEVIATIONS.md) |
| Firmware code | [docs/GOTCHAS.md](docs/GOTCHAS.md) (numbered traps, cited in code as "GOTCHAS #N"), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/TECHNICAL.md](docs/TECHNICAL.md) |
| Menus | [docs/MENU_SPECS.md](docs/MENU_SPECS.md) |
| Rules for changes | [CONTRIBUTING.md](CONTRIBUTING.md): guidebook, tests, breaking changes, complexity, commits |
| Hardware | [hardware/README.md](hardware/README.md); main board: `hardware/h7b0-board/IC_GUIDE.md` (per-IC limits and firmware rules), `PIN_PLAN.md`, `FIRST_FLASH.md` |
| Past work | [docs/DEVLOG.md](docs/DEVLOG.md) (milestones), `git log`; the full old session log is `_reference/process-archive/PROJECT_HISTORY-full.md` |

## Standing rules

- **The guidebook is the behavioural spec.** Read its chapter before planning or implementing a feature. Any deviation goes in [docs/DEVIATIONS.md](docs/DEVIATIONS.md): an unrecorded deviation is a defect.
- **The ordered boards are FROZEN** (the files match the boards as built): don't edit `hardware/h7b0-board/`, `hardware/display-carrier/` or `hardware/display-carrier-rev-b/` design files (`.kicad_*`, `place/`, `route/`, `schgen/`, `fab-outputs/`) or re-run their scripts. Board changes go to each README's rev 2 / rev B parking lot. Docs can still be corrected.
- **Every commit ends with a `Complexity:` footer** (neutral / increase / decrease). An `increase` adds an item to ROADMAP "Code health" naming the file, the function and the fix; three open items is a signal to pay one down first (a guideline: the user makes the call).
- **Open work lives in [ROADMAP.md](ROADMAP.md)**, one short entry in the right section, details below it or in the area's own doc. Remove an entry when it's done; if it was a milestone, add a line to [docs/DEVLOG.md](docs/DEVLOG.md).
- **A behaviour change comes with a test that fails without it** (CONTRIBUTING rule 2): press the keys in a `neo81_ui_test`, check the screen, and see the test fail on the old code first.
- `scripts/check_sync.sh` catches drift between the code and TECHNICAL / ARCHITECTURE. The pre-commit hook (`git config core.hooksPath scripts/git-hooks`) runs it with the formatting check, and so does CI.
