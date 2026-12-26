# Neo-81 hardware

Two custom boards turn a TI-81 case into Neo-81: a **main board** in place of the original circuit board, and a **display carrier** that holds the new screen where the old one sat. The first of each was ordered from JLCPCB at the start of December 2026. The firmware is at the repo root ([docs/GETTING_STARTED.md](../docs/GETTING_STARTED.md)).

| Board | What it is | Status |
|---|---|---|
| [**Main board**](h7b0-board/README.md) | STM32H743, USB-C charging for a LiPo cell, 16 MB flash, the 50 keypad contacts on its front, optional Pi Zero 2 W power. 6 layers, 84 parts | Rev 1 ordered 2026-12-01, received 2026-12-09, in bring-up; frozen (tag `main-board-rev-1`) |
| [**Display carrier**](display-carrier/README.md) | Holds the 2.8" ILI9341 panel on the case's display posts and links it to the main board by a 50-way flat cable. 2 layers, no active parts | Rev A ordered 2026-11-30; frozen (tag `display-carrier-rev-A`). [Rev B](display-carrier-rev-b/README.md) (tail notch, no U-turn) ordered 2026-12-21; frozen (tag `display-carrier-rev-B`) |

**Frozen** means the design files match the boards as built, so they don't change. Anything found at bring-up goes into each board's rev 2 / rev B parking lot. What happens next: [ROADMAP.md](../ROADMAP.md).

## Also here

| | |
|---|---|
| [REV1_SCOPE.md](REV1_SCOPE.md) | What rev 1 includes, every decision frozen for it, and the rev 2 ideas parked for later |
| [THERMAL.md](THERMAL.md) | Thermal estimate for the sealed case: inside, cell, IC and display temperatures for each use, and what to do about the hot cases |
| [PRICING.md](PRICING.md) | What the boards and parts cost, estimated and actual |
| [KICAD_CONVENTIONS.md](KICAD_CONVENTIONS.md) | How the KiCad projects are set up (symbols, fields, rules, libraries) and the pre-order checklist |
| [`libs/`](libs/) | The project's own KiCad libraries: LCSC/EasyEDA parts with 3D models, the USB-C connector, symbols drawn from datasheets, the keypad pad footprints |
| [`enclosure/`](enclosure/) | Case measurements ([CASE_MEASUREMENTS.md](enclosure/CASE_MEASUREMENTS.md)), FreeCAD models of the front shell and keypad, and [`model/`](enclosure/model/README.md): the whole assembly in its case, with scripts that check what fits |

## Opening the boards

KiCad 10. Open `h7b0-board/h7b0-board.kicad_pro` or `display-carrier/display-carrier.kicad_pro`. Each project's library tables load `libs/` by relative path, so a fresh clone opens without any library setup.

## Fabrication files

The Gerbers, drill files, BOM and CPL that were sent to JLCPCB are attached to each board's GitHub release (`main-board-rev-1`, `display-carrier-rev-A`, `display-carrier-rev-B`), not kept in the tree. Each board's `fab-outputs/<rev>/ORDER.md` stays here: the options chosen at order time and the checks behind them. `route/make_fab.sh` in each board folder regenerates the files from the design.

## Not in this repo

Datasheets, the TI-81 guidebook, teardown photos and downloaded KiCad libraries are local only, in `_reference/` (see [What's not in this repo](../README.md#whats-not-in-this-repo)). The docs cite every datasheet by name and public link. The first keypad and power board (`neo81-v1`, designed for the Discovery prototype and never built) was removed on 2026-12-01; it's in git tag `archive/pre-cleanup`, and the main board's keypad layout came from it.
