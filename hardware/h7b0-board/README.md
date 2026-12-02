# Main board (next revision): STM32H743

The folder is still named `h7b0-board/` from before the MCU change on 2026-11-27.

**FROZEN (2026-12-01): rev 1 has been sent to JLCPCB for manufacture.** Don't change anything in this folder's design files (`.kicad_sch`, `.kicad_pcb`, `.kicad_pro`, `.kicad_dru`, `place/`, `route/`, `schgen/`, `fab-outputs/rev-1/`) and don't re-run any of its scripts (`place/*.py`, `route/*.py`, `route/make_fab.sh`, `schgen/*`): they would make the files disagree with the boards being built. Any change goes into a **new revision (rev 2)**, which means a new order. Collect candidate changes in [Rev 2 parking lot](#rev-2-parking-lot); feature ideas stay in [`../REV1_SCOPE.md`](../REV1_SCOPE.md)'s Rev 2 parking lot. The rev 1 design is git tag `main-board-rev-1`. What was sent: `fab-outputs/rev-1/` as of that tag (Gerbers with no hole under 0.3 mm, BOM with Y2 = C6554955, CPL with the JLCPCB rotation offsets). Docs (`*.md`) can still be corrected; bring-up findings go in the parking lot, not into the design files.

The custom board that replaces the STM32F429 Discovery: STM32H743V (LQFP100; was the H7B0VBT6), BQ25895 charger and power path (was BQ25601, before that RT9471), TPS61023 5 V boost from SYS for a Pi Zero 2 W (since 2026-11-28), RT8059 3.3 V buck, W25Q128JV QUADSPI flash for user data, and a LiPo. The charger's built-in boost powers a Pi Zero 2 W through a switched 5 V pad row (J5); the separate RT4812 boost was dropped.

**Status (2026-11-27):** the schematic is drawn: `h7b0-board.kicad_pro`, with 10 sub-sheets (MCU, charger, 3V3 buck, Pi 5V, battery, USB-C, backlight, display FFC, QSPI flash, keypad). ERC 0. The BOM export gives 84 fitted parts and 11 unique Extended parts (since 2026-11-30, R29; 83 with R28 on 2026-11-29, 81 / 11 on 2026-11-28, 79 / 10 before), with an LCSC number on every line. `h7b0-board.kicad_pcb` has all footprints loaded and linked (DRC parity 0). **The TI-81 outline and the 50 keypad pads are placed** (copied from neo81-v1, which traced the original board). **First-pass placement of every other part (2026-11-28)** by [`place/place_main.py`](place/place_main.py): all on the back, logic in the top band, power at the bottom by USB-C; the assumed zones (carrier overlap, FFC corridor, estimated battery recess) are drawn on Dwgs.User. DRC: 0 copper/clearance/courtyard errors, parity 0; silkscreen not tidied. Nothing is routed. Once parts are moved in KiCad, don't re-run the script. Open decisions are wired at their defaults and marked OPEN on each sheet. How the schematic was generated and checked: [`schgen/README.md`](schgen/README.md). Don't re-run the generator over KiCad edits.

- **Display bus: 8080 16-bit through FMC** (not RGB/LTDC). Pin assignments: [`PIN_PLAN.md`](PIN_PLAN.md)

- Design notes: [`docs/PCB_DESIGN.md`](../../docs/PCB_DESIGN.md)
- Full component BOM (every part, values, JLCPCB numbers, open decisions): [`BOM_DRAFT.md`](BOM_DRAFT.md)
- Per-IC guide (support parts, voltage/current limits, timing, gotchas, with datasheet references): [`IC_GUIDE.md`](IC_GUIDE.md)
- **First flash over USB-C (bring-up steps, symptoms → fixes, SWD fallback): [`FIRST_FLASH.md`](FIRST_FLASH.md)**
- Parts check, footprint swaps and the open charger/USB items: [`PARTS_VERIFICATION.md`](PARTS_VERIFICATION.md)
- Datasheets: `_reference/datasheets/` (local only)

## KiCad project

- Libraries: `sym-lib-table` / `fp-lib-table` point at `../libs` (EasyEDA, JP-USB-C, softKey, and `Neo81.kicad_sym` for RT8059, AW9364 and the now-unused RT4812, drawn from their datasheets).
- One ERC exclusion, with a comment in the project file: the STM32H743 symbol types both VCAP pins (48, 73) as Power output, and DS12110 Fig 15 joins them.
- Follow [`../KICAD_CONVENTIONS.md`](../KICAD_CONVENTIONS.md). Before ordering, run the checklist there.

## Rev 2 parking lot

Rev 1 is frozen (ordered 2026-12-01). Anything found at fit check or bring-up that needs a board change goes here, with the reason; none of it is applied to the rev 1 files.

| Date | Change | Reason |
|---|---|---|
| | *(none yet)* | |
