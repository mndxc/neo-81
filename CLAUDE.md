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
| Main board bring-up / first flash | `hardware/h7b0-board/FIRST_FLASH.md` (USB DFU steps, symptoms → fixes, SWD fallback) |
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

#### Publish cleanup (agreed 2026-12-01; do before any push)

- **[docs] Make the repo a clean public showcase:** 6 phases (process files → firmware docs → hardware → README → final pass → history rewrite + rename to `neo-81`), paused for review after each. Not started. Phases 1, 2, 4 any time; **phase 3 (hardware) only after the main board is ordered**; 5–6 last. Plan, decisions and status: `~/.claude/plans/neo81-publish-cleanup.md`.

#### Complexity debt

- **[complexity] calc_engine.c is 1988 lines.** Split the matrix-operator eval helpers (`mat_invert`, `mat_negate`, `eval_mat_pow`, `eval_mat_negate`) into `calc_engine_matrix.c`.

#### STM32H743 main board + display carrier (MCU STM32H743VGT6, firmware in internal flash, keep it under ~1 MB; display on 8080 16-bit FMC)

- **[hardware] Display carrier rev A: ordered 2026-11-30, FROZEN.** Don't edit `hardware/display-carrier/` design files or re-run its scripts; any change is a rev B (new order), parked in its README. Main board J4 must match the carrier's fixed FFC pinout. On arrival: fit check in the case. → BACKLOG "Display carrier"
- **[hardware] Main board routed, stage 9 done 2026-12-01:** DRC 0 at every severity, unconnected 0, parity 0; silkscreen tidied (`place/silk.py`), board name on B.Silkscreen. **Order files generated 2026-12-01**, regenerated the same day after a stale zone fill (GND/+3V3 short in the old gerbers) was fixed, TS was set to 68 k / 100 k and C22/C23 became 22 µF 0805 (C23 moved above L1) (`hardware/h7b0-board/route/make_fab.sh` → `fab-outputs/rev-1/`, options in its `ORDER.md`; stock refreshed). Whole-board review 2026-12-01: open pre-order checks (FFC continuity on the real carrier, J3 polarity, recess, R28/R29 under the carrier, J5/J8/J2 front-side solder vs the mat) → ROUTING_PLAN log. Charger control lines and Pi boost block reviewed 2026-12-01: no copper change (ROUTING_PLAN Stage 9). **Ready to order: final check 2026-12-01** (make_fab re-run clean, zone fill current, all 37 BOM lines live-checked in stock; Y2 swapped to C6554955 at upload because JLCPCB flagged C32346 "difficult to process", BOM_DRAFT correction 15; FFC over U5 and the J2 position accepted by the user). Next (user): upload and check JLCPCB's DFM, Gerber viewer and placement preview (ORDER.md); after ordering, freeze the board like the carrier. **Don't re-run Freerouting (`route_rest_fr.py run`) unless re-routing**; re-run order of the scripts is in ROUTING_PLAN. → BACKLOG "Main board"
- **[hardware] Before buying / plugging in the cell:** measure where the cell recess starts relative to J4; check JST pin 1 = cell + against the cell. → BACKLOG "Main board"
- **[hardware] Pi Zero 2 W bench checks on rev 1.** → BACKLOG "Pi Zero 2 W"
- **Firmware: STM32H743 port**, including the keypad driver for the new 10 × 5 matrix and backlight brightness on `[2nd][UP/DOWN]`. Many hardware-imposed rules (errata, charger, backlight, Pi power, USB current); read them all in BACKLOG "Firmware port" before starting.

#### neo81-v1 board (follow-ups from the 2026-11-27 KiCad review)

- **[hardware] KiCad 10.0.8 setup:** install the JLCPCB library (PCM → Install from File → `_reference/kicad-libs/third-party/…zip`), open `neo81-v1`, save once, commit.
- **[hardware] IP5310 pin 31 (LIGHT, output) is tied to GND**, the only ERC error left; check the datasheet.
- **[hardware] Copper fixes for the next spin.** → BACKLOG "neo81-v1"

#### Hardware validation on the Discovery prototype (no new code)

- P28, P10, P7, P29h–P40h and four untagged features need testing on the device: table in [docs/hardware_checklist.md](docs/hardware_checklist.md) "Open items".
