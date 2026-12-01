# CLAUDE.md

**Purpose:** AI session continuity: the rules every session needs, where everything else lives, and the open-work list (`Next session priorities`). Read in full at the start of every session; open the linked files when a task touches their area.

## Repository Layout (firmware + hardware)

This one repo holds the whole Neo-81 project. The firmware sits at the root (`App/`, `Core/`, `Drivers/`…), because CubeMX and CMake expect it there; don't move it. All custom code lives under `App/`; `Core/` holds only CubeMX-generated files (the `main.c` touch points are `#include "app_init.h"` and `App_RTOS_Init()`). The hardware lives in **[hardware/](hardware/README.md)**: `h7b0-board/` (the STM32H743 main board, being routed), `display-carrier/`, `neo81-v1/` (first KiCad board, never ordered), `libs/` (project KiCad libraries, loaded through `${KIPRJMOD}/../libs`), and `enclosure/` (FreeCAD). **All local-only material lives in `_reference/`** (one line in `.gitignore`): `guidebook/`, `datasheets/`, `kicad-libs/`, `TI-81 Stuff/`, `manual-extraction/`. Never commit anything from it.

## Where to look

| Task touches | Read first |
|---|---|
| Any significant work | [docs/MAINTENANCE_STANDARDS.md](docs/MAINTENANCE_STANDARDS.md): grading criteria, standing rules, numbers to keep in sync |
| Calculator behaviour | `_reference/guidebook/TI81Guidebook.md` (the spec) and [docs/DEVIATIONS.md](docs/DEVIATIONS.md) |
| Firmware code | [docs/GOTCHAS.md](docs/GOTCHAS.md) (numbered traps), [docs/TECHNICAL.md](docs/TECHNICAL.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) |
| Menus | [docs/MENU_SPECS.md](docs/MENU_SPECS.md) |
| Hardware | `hardware/h7b0-board/PARTS_VERIFICATION.md` (open design items), `IC_GUIDE.md` (per-IC limits and firmware rules), `ROUTING_PLAN.md`, [hardware/REV1_SCOPE.md](hardware/REV1_SCOPE.md), [hardware/BACKLOG.md](hardware/BACKLOG.md) (details behind the hardware items below) |
| Status, ratings, known issues | [docs/PROJECT_STATUS.md](docs/PROJECT_STATUS.md) (quality scorecard, feature completion, known issues) |
| Past work | [docs/PROJECT_HISTORY.md](docs/PROJECT_HISTORY.md) |

## Standing rules

- **The guidebook is the behavioural spec.** Before planning or implementing a feature, read its chapter; when behaviour is ambiguous, the guidebook wins. Any deviation must be recorded in [docs/DEVIATIONS.md](docs/DEVIATIONS.md): an undocumented deviation is a defect, not a design choice.
- **Complexity delta:** rate neutral / increase / decrease before every commit; if `increase`, add a `[complexity]` item to "Next session priorities".
- **Removing a priority item:** first add a session log bullet and a Resolved Items row to `docs/PROJECT_HISTORY.md`. This applies to small items too; if the decision is to skip an item, say so explicitly.
- **Scorecard changes:** update the table in `docs/PROJECT_STATUS.md`, then add a Milestone Reviews entry to `docs/PROJECT_HISTORY.md`.
- `/update-project` runs a full sync.

## To-Do Routing

All actionable items go in "Next session priorities" below, one short entry each; long background goes in the area's own doc (hardware: [hardware/BACKLOG.md](hardware/BACKLOG.md)) with a link.

| Item type | Tag |
|---|---|
| **Feature work**: new calculator behaviour, TI-81 accuracy, UI improvements | (none) |
| **Bug fix**: incorrect behaviour, crashes, display glitches | `[bug]` |
| **Complexity debt**: complexity introduced by a commit | `[complexity]` |
| **Refactoring**: function extraction, dispatch tables, code organisation | `[refactor]` |
| **Testing**: new test coverage, property tests, test infrastructure | `[testing]` |
| **Contributor/open-source docs**: architecture diagrams, guides, onboarding | `[docs]` |
| **Hardware**: physical wiring, validation requiring a board | `[hardware]` |

## Next session priorities

Ordered so prerequisites come first; within a tier, easiest first.

#### Complexity debt

- **[complexity] `hardware/h7b0-board/route/route_fmc.py` carries an experimental `--route-u1` path** (joint fan-out + 3-layer router, ~350 lines) that never produced a usable route. Stage 5's U1 side is now routed by `route/route_fmc_fr.py` (Freerouting, +~330 lines), so delete `--route-u1` and the code only it uses; check that a re-run of `route_fmc.py` still gives identical copper.
- **[complexity] calc_engine.c is 1988 lines.** Split the matrix-operator eval helpers (`mat_invert`, `mat_negate`, `eval_mat_pow`, `eval_mat_negate`) into `calc_engine_matrix.c`.

#### STM32H743 main board + display carrier (MCU STM32H743VGT6, firmware in internal flash, keep it under ~1 MB; display on 8080 16-bit FMC)

- **[hardware] Display carrier rev A: ordered 2026-11-30, FROZEN.** Don't edit `hardware/display-carrier/` design files or re-run its scripts; any change is a rev B (new order), parked in its README. Main board J4 must match the carrier's fixed FFC pinout. On arrival: fit check in the case. → BACKLOG "Display carrier"
- **[hardware] Main board routing: stage 6 (QUADSPI) next.** Stages 0–5 done (stage 5 2026-11-30: U1 side by Freerouting, `route/route_fmc_fr.py`, the template for stage 8). Read the "Rules for later stages" under Stages 3–5 first. **Stage 8 risk:** 9 U1 pins fail the fan-out check after stage 5 (list in `ROUTING_PLAN.md` Stage 5); route them with Freerouting, and if it jams re-route FMC and stage 8 nets together. **Don't re-run `schgen/mkpcb.py` or `route/route_power.py`**, nor `route_fmc_fr.py run` unless re-routing (Freerouting isn't repeatable; `import` is). → BACKLOG "Main board"
- **[hardware] Main board layout prep, open checks:** U5 (SOIC-8) under the FFC corridor; measure where the cell recess starts relative to J4 before buying the cell; JST pin 1 = cell + before routing. → BACKLOG "Main board"
- **[hardware] Deferred: USB-C J2 case-opening check** (do before ordering). → BACKLOG "USB-C J2"
- **[hardware] Pi Zero 2 W bench checks on rev 1.** → BACKLOG "Pi Zero 2 W"
- **Firmware: STM32H743 port**, including the keypad driver for the new 10 × 5 matrix and backlight brightness on `[2nd][UP/DOWN]`. Many hardware-imposed rules (errata, charger, backlight, Pi power, USB current); read them all in BACKLOG "Firmware port" before starting.

#### neo81-v1 board (follow-ups from the 2026-11-27 KiCad review)

- **[hardware] KiCad 10.0.8 setup:** install the JLCPCB library (PCM → Install from File → `_reference/kicad-libs/third-party/…zip`), open `neo81-v1`, save once, commit.
- **[hardware] IP5310 pin 31 (LIGHT, output) is tied to GND**, the only ERC error left; check the datasheet.
- **[hardware] Copper fixes for the next spin.** → BACKLOG "neo81-v1"

#### Hardware validation on the Discovery prototype (no new code)

- P28, P10, P7, P29h–P40h and four untagged features need testing on the device: table in [docs/hardware_checklist.md](docs/hardware_checklist.md) "Open items".
