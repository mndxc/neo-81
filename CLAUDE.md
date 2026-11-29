# CLAUDE.md

**Purpose:** AI session continuity and feature backlog. Contains project context, architectural decisions, gotchas, known issues, the active feature/bug backlog (`Next session priorities`), and standing rules for AI-assisted development. Read in full at the start of every session.

## Repository Layout (firmware + hardware)

This one repo holds the whole Neo-81 project. The firmware sits at the root (`App/`, `Core/`, `Drivers/`…), because CubeMX and CMake expect it there; don't move it. The hardware lives in **[hardware/](hardware/README.md)**: `h7b0-board/` (next board, design stage), `neo81-v1/` (first KiCad board and its fab outputs), `libs/` (project KiCad libraries, loaded through `${KIPRJMOD}/../libs`), and `enclosure/` (FreeCAD). **All local-only material lives in `_reference/`** (one line in `.gitignore`): `guidebook/` (TI-81 guidebook PDF + Markdown, plus an annotated copy), `datasheets/` (vendor PDFs), `kicad-libs/` (downloaded/old KiCad libraries), `TI-81 Stuff/` (originals, teardown photos) and `manual-extraction/`. Never commit anything from it. Before any hardware work, read `hardware/h7b0-board/PARTS_VERIFICATION.md`; it has open design items.

## Standards & Maintenance

Read **[docs/MAINTENANCE_STANDARDS.md](docs/MAINTENANCE_STANDARDS.md)** before starting any significant work. It defines the grading criteria for every scorecard dimension (Rises when / Falls when), standing rules that must never regress, and the Numbers to Keep in Sync across files.

**`_reference/guidebook/TI81Guidebook.md` is the behavioral specification for all calculator features.** Before planning or implementing any feature, read the relevant guidebook chapter. When behavior is ambiguous, the guidebook is authoritative. Any deviation from guidebook behavior must be documented in "Deliberate Deviations from Original TI-81" below — an undocumented deviation is a defect, not a design choice.

**Complexity delta rating** — rate neutral / increase / decrease before every commit; if `increase`, add a `[complexity]` item to "Next session priorities".

Use `/update-project` to trigger a full sync. All open work items live in "Next session priorities" below; resolved items and milestone history are in [docs/PROJECT_HISTORY.md](docs/PROJECT_HISTORY.md).

**Before removing any item from "Next session priorities":** add a session log bullet and a Resolved Items row to `docs/PROJECT_HISTORY.md`. This applies even to small items — if the decision is to skip an entry, note that explicitly here rather than silently omitting it.

## Quality Scorecard

Snapshot as of **2026-05-07** (all INTERFACE_REFACTOR_PLAN items complete; all COUPLING_REFACTOR tasks T1–T11 complete; all architecture review Opportunities 1–5 complete: T1-A cmd_table prefix-ordering guard, T1-B CalcMode_t topology comments, T2-A/T2-B/T2-C arch reviews, T3-A PrgmOutput_t callback seam, T3-B Calc_Parse/Calc_Eval split, F1 calc_internal.h narrowed, F2 CalcMode_t topology enforcement, F3 graph render integration test, F4 GraphState_t ownership annotations, Opp-1 expr editor state encapsulated, Opp-2 graph circular include broken, Opp-3 MenuScreen_t generic driver extracted, Opp-4 prgm_exec UI seam completed, Opp-5 ModeRegistration_t named; ARCHITECTURE_OPPORTUNITIES.md items 1–4 complete: Item 1 graph_coord.h deduplication, Item 2 CalcMode_t transition enforcement seam, Item 3 PrgmEditor module extraction, Item 4 ExprEditor module extraction — expr/sto_pending/cursor_visible/cursor_box moved to expr_editor.c, STO synthesis rule consolidated in ExprEditor_CursorUpdate, ExprEditor_* API used throughout). Grading criteria (what causes each dimension to rise or fall) are defined in [docs/MAINTENANCE_STANDARDS.md](docs/MAINTENANCE_STANDARDS.md). When a rating changes: update this table, then add a Milestone Reviews entry to `docs/PROJECT_HISTORY.md`.

| Dimension | Rating |
|---|---|
| Documentation | A- |
| API / header design | A+ |
| Memory safety & FLASH handling | A |
| RTOS integration | A |
| Error handling | A- |
| Naming conventions | B+ |
| Code organisation | B |
| Function complexity | B |
| Magic numbers / constants | A- |
| Testing | A |

Overall: **91–93% production-ready**. Key remaining gaps: PRGM hardware validation pending; code organisation (ui_prgm.c 973 lines, prgm_editor.c 538 lines, graph_ui.c 1403 lines, graph.c 1361 lines, graph_ui_range.c 743 lines, ui_matrix.c 579 lines, calc_engine.c 1988 lines, ui_sto.c 489 lines — graph_ui.c/graph.c/calc_engine.c over 500-line threshold). Key strengths: RTOS integration (A), FLASH/memory-safety (A), API/header design (A+), CI quality gates (-Werror), host test suite (see [docs/TESTING.md](docs/TESTING.md)) — 16 suites, 1112 assertions — with property-based invariant tests, handle_normal_mode coverage, parametric eval tests, stat math tests, MenuState_t navigation tests, cmd_table[] prefix-ordering guard, PrgmOutput_t callback seam (T3-A), Calc_Parse/Eval split (T3-B), CalcMode_t topology enforcement (F2), graph render integration test (F3), STO→matrix/element/Y= host tests, error code string + error_offset tests, CalcMode_IsValidTransition guard tests, and MenuScreen_t navigation tests.

Full scorecard change history: [docs/PROJECT_HISTORY.md — Scorecard Change Log](docs/PROJECT_HISTORY.md).

---

## To-Do Routing

All actionable items go in `Next session priorities` in this file. Use tags to distinguish type.

| Item type | Tag |
|---|---|
| **Feature work** — new calculator behaviour, TI-81 accuracy, UI improvements | (none) |
| **Bug fix** — incorrect behaviour, crashes, display glitches | `[bug]` |
| **Complexity debt** — complexity introduced by a commit | `[complexity]` |
| **Refactoring** — function extraction, dispatch tables, code organisation | `[refactor]` |
| **Testing** — new test coverage, property tests, test infrastructure | `[testing]` |
| **Contributor/open-source docs** — architecture diagrams, guides, onboarding | `[docs]` |
| **Hardware** — physical wiring, validation requiring a board | `[hardware]` |

**Rule of thumb:** if there is work to do, it goes here. `MAINTENANCE_STANDARDS.md` describes standards; this file tracks work.

---

## Feature Completion Status (~95% of original TI-81 guidebook, as of 2026-04-23)

Session log and completed features: [docs/PROJECT_HISTORY.md](docs/PROJECT_HISTORY.md). Full area-by-area breakdown: [README.md](../README.md) Status section.

### Partially implemented (decision-relevant for AI sessions)

| Area | Est. Done | Notes |
|---|---|---|
| MATRIX | ~92% | Variable dimensions 1–6×6 per matrix; scrolling cell editor with dim mode; `det(` and `T` ops in MATRX menu; row operations (RowSwap/Row+/*Row/*Row+) fully implemented in MATRX MATH menu and engine; arithmetic (+, −, ×, scalar×matrix) fully evaluated; `det(ANS)` / `[A]+ANS` chains work; persist across power-off; `[A]`/`[B]`/`[C]` cursor/DEL atomicity fixed; matrix tokens blocked in Y= editor; matrix inversion (`[C]^-1`, Gauss-Jordan), squaring (`[B]^2`), and negation (`-(−)[C]`) implemented; element read `[A](r,c)` as expression operand implemented (guidebook p. 6-10). Pending: hardware validation. |
| PRGM | ~95% | UI (menus, editor, CTL/I/O sub-menus) and executor (`prgm_exec.c`) fully implemented. Supported: `If` (single-line), `Goto/Lbl`, `Disp/Input/ClrHome/Pause/Stop/prgm(subroutine)/STO/IS>(DS</DispHome/DispGraph`. Removed per TI-81 spec: `Then/Else/While/For/Return/Prompt/Output(/Menu(`. Execution model: EXEC inserts `prgmNAME` into expression; ENTER runs and shows `Done`. Remaining: hardware validation (P10). |

---

## Deliberate Deviations from Original TI-81

Behaviours that differ from the original hardware by design:

| Feature | Original TI-81 | This implementation |
|---------|---------------|---------------------|
| Menu vs. expression glyph inconsistency | Menu labels and expression buffer used the same internal token glyphs throughout | **Known inconsistency:** menu labels, Y= row labels, and display-only token→string mappings use proper Unicode glyphs (³, ³√(, sin⁻¹(, Y₁–Y₄ etc.) but the expression buffer retains ASCII insert strings (`^3`, `^(1/3)`, `^-1`). Both paths evaluate correctly; only the display differs. Root cause: the expression buffer has no glyph-substitution layer — full fix requires a token-based renderer. Intentional deviation (Option B), not a regression. |
| `EE` key (`TOKEN_EE`) inserts `*10^` instead of `E` glyph | The TI-81 `EE` key inserts a dedicated scientific-notation `E` glyph (e.g. `1E3`) | `TOKEN_EE` inserts the string `*10^` into the expression buffer (e.g. `1*10^3`). Both evaluate correctly. The deviation exists because the expression buffer has no glyph-substitution layer and the engine already parses `*10^` as the correct RPN sequence. A dedicated `E` token would require a new keyword-table entry and a display-layer substitution; deferred. |
| APD (Automatic Power Down after ~5 min idle) | TI-81 powers off automatically after ~5 minutes of inactivity | Not implemented — no idle timer exists. Omitted intentionally: the prototype uses `Power_DisplayBlankAndMessage()` (a pseudo-off overlay) rather than true Stop mode, making APD less useful. Will revisit when custom PCB migration to `Power_EnterStop()` is complete. |
| Display contrast adjustment (`[2nd][UP/DOWN]`) → **backlight brightness** | 32-level LCD contrast controlled by `[2nd][UP]` (darker) / `[2nd][DOWN]` (lighter), a 0–9 indicator in the upper right while adjusting, kept across power-off (guidebook p. 1-5) | **Decided 2026-11-29 (user wants it): on the H743 board, `[2nd][UP]`/`[2nd][DOWN]` adjust the backlight brightness instead.** A TFT has no contrast control the way the TI-81's LCD did, so brightness is the same feature in spirit: the user's screen-visibility knob. Same keys, same 0–9 indicator, level persisted. `[2nd][UP]` = brighter (the natural direction for a backlight; on the TI-81 UP made the display darker). Hardware: AW9364 pulse-count dimming on PD12, n = 4…16 only (`hardware/h7b0-board/IC_GUIDE.md` §6, firmware rule 7). **Discovery prototype:** still not implemented (the ILI9341 in RGB mode has no backlight dimming wired). |
| Last Entry not persisted across power-off | TI-81 retains the Last Entry buffer across power cycles | `PersistBlock_t` has no history-expression field; after a power cycle `[2nd][ENTRY]` buffer is empty. Low-priority omission — the RAM/FLASH cost is small but the benefit is modest for embedded use. |
| Busy indicator (upper-right highlight during calculation/graphing) | Highlighted block in upper-right corner of display while the TI-81 is calculating or graphing | Not implemented — no LVGL object, no flag, no show/hide around `Calc_Evaluate()` or `Graph_Render()`. Cosmetic omission; `Graph_Render()` runs synchronously so the display is simply unresponsive until complete. |

---

## Current Project State

All custom application code lives under `App/`. `Core/` contains only CubeMX-generated files. The `main.c` touch points are `#include "app_init.h"` and `App_RTOS_Init()`. Full session history: [docs/PROJECT_HISTORY.md](docs/PROJECT_HISTORY.md).

### Known issues
- **Display fade on power-off (hardware limitation — prototype substitute implemented)** — The ILI9341 in RGB interface mode has no internal frame buffer. When LTDC stops clocking pixels, the panel's liquid crystal capacitors discharge to their resting state, which the panel renders as white. There is no hardware path to hold the display black after LTDC is halted. **Current prototype behaviour:** `2nd+ON` calls `Power_DisplayBlankAndMessage()` (`app_init.c`) instead of `Power_EnterStop()`. It shows a full-screen black LVGL overlay with a centred "Powered off" label in dim grey (`0x444444`) and blocks the CalcCoreTask on `xQueueReceive` until the ON button is pressed again — no actual Stop mode is entered, no display fade occurs. **Custom PCB migration (one-line change):** in `Execute_Token()` in `calculator_core.c`, in the `TOKEN_ON` / `power_down` branch, replace the `Power_DisplayBlankAndMessage()` call with `Power_EnterStop()`. Both functions are defined in `app_init.c` and declared in `app_init.h`; no other files need to change.

### Next session priorities

Items are ordered so prerequisites come before the items that depend on them; within a dependency tier, easiest first.

#### Complexity debt — surfaced by 2026-05-07 periodic code review

**[complexity] calc_engine.c grew to 1988 lines** — Matrix inversion/squaring/negation + element-read tokenizer path added 128 lines in 2026-06-01 session. Long-term: consider splitting matrix-operator eval helpers (`mat_invert`, `mat_negate`, `eval_mat_pow`, `eval_mat_negate`) into a `calc_engine_matrix.c` translation unit. File: `App/Src/calc_engine.c`.

#### Display carrier + STM32H743 main board — bring-up (decided 2026-11-27)

Retire the Discovery: design both boards together. MCU changed from the H7B0 to the **STM32H743VGT6** (LQFP100, 1 MB flash, in stock at JLCPCB; the 2 MB VIT6 is a drop-in upgrade), so the firmware runs from internal flash. Keep the firmware under ~1 MB; the W25Q128 holds user data only. The display bus is **8080 16-bit via FMC**, not RGB. Case fit: `hardware/enclosure/CASE_MEASUREMENTS.md`. Pins: `hardware/h7b0-board/PIN_PLAN.md`.

**[hardware] Display carrier: finish rev A** (`hardware/display-carrier/`). Schematic, outline, tail slot, holes and placement are done (2026-11-27; ERC 0, DRC parity 0). The tail goes through a slot and U-turns into a bottom-contact ZIF on the carrier's back. Both ZIFs (XUNPU FPC-05F-50PH20, bottom contact, cable enters opposite the pads) were checked against the drawing and JLCPCB stock on 2026-11-27, so J1 pad n = panel pin 51 − n. J2 depth checked (probably fits; clay test or Dremel the back shell at first fit) and **routed** (2026-11-27, `route/route_carrier.py`; DRC 0 at every severity, parity 0; FFC pins 12–17 reordered on both boards). **2026-11-28:** the FFC link is now 50-pin (carrier J2 and main J4 = the same FPC-05F-50PH20 as J1; pins 41–50 GND; J4 pin n = carrier 51 − n; cable C2857545); re-routed, DRC 0, parity 0 on both boards. **Keypad end re-drawn from the original TIETL board (2026-11-28, `route/outline_carrier.py`):** edge 5 mm past the holes, U-notches for the main board's two top screws (bay x 16.07 / 58.42), corner cuts; DB10–DB15 hop to F.Cu round the left notch; DRC 0, parity 0. **Tail slot lengthened (2026-11-28):** 28.5 mm, square ends (≈1.3 mm clearance a side for the 25.5 mm tail at the wall it wraps round); DB15–DB7 now hop round the notch; DRC 0, parity 0. Remaining (details in its README "Open items"): 1:1 paper test fit; FFC length once the main board's top edge is placed.

**Keypad:** 49 matrix pads (KeyRow1–10 × KeyCol1–5) + the ON pad (KEY_POWER, at Row 10 / Col 1, as in neo81-v1) on the main board's front, under the **reused original TI-81 rubber mat** (carbon pills; decided 2026-11-27), so the main board needs ENIG. Pads and outline are placed on the main board, copied from neo81-v1 (which traced the original board). Firmware keypad driver must move from the TI-81 7 × 8 matrix. **KeyRow7 is on PC1, not PC13** (moved 2026-11-28, ES0392 2.2.30: PC13 toggling disturbs the LSE); the driver must never touch PC13 (leave it in analog mode). Pin map: `hardware/h7b0-board/PIN_PLAN.md`.

**Firmware: STM32H743 port** — F4→H7 HAL; FMC region Device/non-cacheable in the MPU; W25Q128 QUADSPI user-data driver (indirect mode; clock 60–100 MHz, QUADSPI pins at GPIO speed medium, decided 2026-11-28, no series resistor on the board: IC_GUIDE §5). FMC 8080 display driver replaces the LTDC/SDRAM path. LVGL flush writes through FMC to `0x60000000` (command) / `0x60020000` (data); framebuffer in internal RAM. USB current rules (IC_GUIDE §10 Firmware): on a Default CC advertisement, IINLIM 100 mA until the host configures the device, then 500 mA; EN_HIZ on USB suspend. **Errata (ES0392, IC_GUIDE §1):** read DBGMCU_IDC REV_ID at boot; on rev Y (0x1003) LSEDRV = 01 means Medium-high (it's 10 on other revisions), run at ≤ 400 MHz, and sync the CRS to the LSE, not USB SOF; never enable LSE CSS. Backlight: AW9364 pulse-count dimming on PD12 (GPIO, not TIM4 PWM); **1 edge = brightest, 16 = dimmest, and never send fewer than 4 edges** (n < 4 can exceed the panel's 80 mA max); first high ≥ 50 µs, each low 2 µs inside a critical section (a low > 500 µs breaks the count); backlight on only after the panel's first frame, PD12 low before Stop (IC_GUIDE §6). **User brightness control (wanted feature, 2026-11-29):** `[2nd][UP]`/`[2nd][DOWN]` step the backlight (replaces the TI-81's contrast keys; "Deliberate Deviations"), 0–9 indicator, level saved in the persist block. USB: set PWR_CR3 USB33DEN; VBUS presence from the charger's VBUS_GD bit (I²C, after INT on PB5). **BQ25895 driver rules** (I²C 0x6A; `hardware/h7b0-board/BOM_DRAFT.md` block 2): I²C at 100 kHz; clear AUTO_DPDM_EN, HVDCP_EN, MAXC_EN and ICO_EN, set ICHG ≤ 0.5 C first (start at 500 mA), raise IINLIM only from the CC1/CC2 reading (PC4/PC5), and disable or kick the watchdog, because a timeout restores the 2.048 A default charge current. **Never use the charger's OTG boost: keep PB7 low** (since 2026-11-28). **Pi Zero 2 W (bare Pi only: it must never power USB peripherals; the 5 V supply is sized for a bare Pi, IC_GUIDE §4):** PI_EN on PB0 enables U8, its TPS61023 5 V boost from SYS (`hardware/h7b0-board/IC_GUIDE.md` §4); USART2 on PA2/PA3; the Pi holds its own EN through R27/J8 (GPIO4, `gpio-poweroff`; since 2026-11-29), so at boot read PB0 as an input before driving it, release it to input once the Pi has booted, turn the Pi off by asking it over UART, and drive PB0 low only to force off a hung Pi; shut the Pi down before ship mode or DFU; PA2/PA3 analog while PI_EN is low; raise PI_EN only with a cell present or IINLIM ≥ 1.5 A (IC_GUIDE §4).

#### Main board — schematic drawn; open items before layout

**Schematic drawn (2026-11-27):** `hardware/h7b0-board/h7b0-board.kicad_pro`, 10 sheets from `BOM_DRAFT.md`; revised the same day for the **BQ25895 charger** (the RT4812 is gone); **the Pi's 5 V changed on 2026-11-28 to a TPS61023 boost from SYS** (BOM_DRAFT correction 11: the charger's OTG boost dropped 5 V for ~30–40 ms at every USB plug/unplug): **82 fitted parts, 11 unique Extended, ≈ $18.33 per board** (R27, the Pi self-hold, added 2026-11-29), nothing DNP (rev 1 scope frozen 2026-11-27: `hardware/REV1_SCOPE.md`). ERC 0; the BOM export matches BOM_DRAFT; DRC parity 0. The `.kicad_pcb` has the TI-81 outline and the 50 keypad pads placed (from neo81-v1); **placement of all other parts done 2026-11-28 (revised by routing stage 0: charger, J3, buck)** (`place/place_main.py`, zones on Dwgs.User; DRC clean except silkscreen), nothing routed; **don't re-run `schgen/mkpcb.py`** (it would unplace them). Open decisions are wired at their defaults and marked OPEN on each sheet. Generator and checks: `hardware/h7b0-board/schgen/` (kept for reference; don't re-run it over KiCad edits). Per-IC limits: `IC_GUIDE.md`. Drawing the schematic caught a BOM error: **the AW9364 is a current sink**, so LEDK → LED1–4 and LEDA → SYS (BOM_DRAFT correction 7).

**Rev 1 scope is frozen (2026-11-27): [`hardware/REV1_SCOPE.md`](hardware/REV1_SCOPE.md).** Anything not in its "In rev 1" table goes to its Rev 2 parking lot; changing the frozen list needs a written reason there. Its "What's left before ordering" list is the path to the order.

**[hardware] Main board layout prep:** the outline (72.3 × 115.05 mm, with the original's holes and notches) and keypad pads are placed. **Paper test done (2026-11-28):** the user's 1:1 cut-out of neo81-v1 fit the case perfectly, and this board's outline and 50 keypad footprints/pads are identical to neo81-v1 (checked with KiCad's Python API), so don't move the outline or the SW footprints. **U5 (QSPI flash) moved next to the MCU (2026-11-28)**, which puts the 2.16 mm SOIC-8 inside the FFC corridor: check that the cable can ride over it when the cable routing/orientation is re-checked; if not, swap to the W25Q128JVPIQ WSON-8 (C190862, Extended, $3.24), which fits the same spot (ROUTING_PLAN.md). **U1 kept top-left (decision 2026-11-28; ROUTING_PLAN.md "Decision: U1 stays top-left" has the way back to a top-middle U1 if routing stalls).** Depth measured: board back → case 10.5 mm and the cell faces the parts, so the cell is ≤ 8 mm and only ≤ 1.2 mm parts go over it; lower section = cell except the USB/power bottom band, most parts from J4 up. Before buying the cell: measure where the recess starts relative to J4 (`hardware/enclosure/CASE_MEASUREMENTS.md`). Before routing: check JST pin 1 = cell + against the cell you buy (the L1 and L2 footprints were checked against their datasheets on 2026-11-27). Details: `hardware/h7b0-board/PARTS_VERIFICATION.md` "Footprints used in the schematic".

**[hardware] Main board routing: stages 0–2 done 2026-11-28; stage 2 ★ (power stage) reviewed by the user 2026-11-28 (no issues; follow-ups done: SW pour over U2 pins 19/20, R2/R3 turned, TS 10 k/10 k kept per TI Fig 9-14); the Pi 5 V block was then replaced the same day by a TPS61023 boost (`route/pi_boost.py`: placed and routed in the right-edge strip north of J5, DRC 0, parity 0; new power copper, give it a look ★ in KiCad); next stage 3 ★ (USB-C), which first needs the U6 pin re-assignment decision (IC_GUIDE §7 Gotchas, 2026-11-29):** stage 2 = `route/route_power.py` (**frozen 2026-11-28, don't re-run**: its group was dissolved for hand edits; power copper as B.Cu pours; VBUS on an In2 pour, VBAT on In2 + In3, SYS as a 2.0 mm In3 trunk; Pi switch block, U7/C37 and six test pads re-placed; DRC 0 errors, parity 0). Re-checked 2026-11-28 with a copper resistance solve (ROUTING_PLAN.md "Stage 2" → "Measured"): J3 GND now 3 vias, SYS trunk widened, +5V pour on Q1's drain; VBUS/VBAT on 0.5 oz inner copper and the plane cap returns are fine. Vias must stay outside each key's 6.4 mm mask opening (≥ 0.25 mm, power ≥ 0.5 mm; DRC rule in `h7b0-board.kicad_dru`, added 2026-11-28 after a VBUS via was found touching SW103's). Review points and the rules for later stages (In4 solid under the charger, In2 traces don't cross the SYS trunk unless slow, U2 control-pin escape) are in that section. Stage 1 = `route/layer_plan.py` (JLC06161H-3313 stackup, GND In1/In4, +3V3 In3, via keep-outs over the keypad pads, USB 0.15/0.16 mm); bring-up test pads TP6–TP34 + unfitted header pads J6 (SWD + USART1) / J7 (spare GPIO) were placed 2026-11-28 (BOM_DRAFT block 11). [`hardware/h7b0-board/ROUTING_PLAN.md`](hardware/h7b0-board/ROUTING_PLAN.md). Ten stages (placement review → layer plan → power stage ★ → USB ★ → MCU core → FMC → QUADSPI → keypad → Freerouting the rest → DRC 0), hybrid hand-scripted + Freerouting, est. 3–6 sessions. Built to pause and resume: read its Progress log, start the next stage.

**[hardware] Deferred — USB-C J2 case-opening check** (user chose to defer, 2026-11-27; do before ordering). J2 is placed on the bottom-edge tab where a later model in a similar case has its TRS link jack, copied from neo81-v1's USBC1: (148.83, 158.78) since the board was centred on the A4 sheet (neo81-v1: (86.33, 223.78)), 180°, back side; footprint fixed. **The tab isn't on the original TI-81 board** (photo: straight bottom edge); neo81-v1 added it, so the board reaches 2.8 mm and the USB mouth ≈ 3.9 mm past the original edge. When convenient: measure the original board edge → inside of the bottom wall, and the wall thickness, at the TRS-jack position. (The neo81-v1 paper cut-out, tab included, fit the case on 2026-11-28, so the board edge is fine; what's left is the USB mouth's ≈ 1.1 mm overhang past the tab.) If the gap is < ~3 mm, make the tab shallower and set J2 back. Details: `hardware/h7b0-board/IC_GUIDE.md` §10.

**[hardware] Pi Zero 2 W on rev 1 — bench checks** (BOM_DRAFT blocks 2 and 4). **The Pi is tested on rev 1** (decided 2026-11-29; REV1_SCOPE change row): bench checks on J5 with a load resistor first, then a bare Pi, with the IC_GUIDE §4 power-sequencing firmware in place; the charger's OTG (PB7) stays low always. Read VBUS_STAT after plug-in to confirm D+/D− left open gives 500 mA; scope VBUS at plug-in (44 µF on PMID behind the RBFET); then, with a load resistor on J5 before the Pi goes on (5 Ω ≈ 1 A, 3.3 Ω ≈ 1.5 A): U8's output at TP16 (4.84–5.28 V), ripple, load step and heat, and confirm +5V has **no dip** at USB plug/unplug (IC_GUIDE §4 "Still to verify").

#### neo81-v1 board — follow-ups from the 2026-11-27 KiCad review

**[hardware] One-time KiCad 10.0.8 setup:** install the JLCPCB library (*PCM → Install from File* → `_reference/kicad-libs/third-party/…zip`). Then open `neo81-v1`, save once (this upgrades the files from KiCad 9 format), and commit.

**[hardware] IP5310 pin 31 (LIGHT, output) is tied to GND.** This is the only ERC error left. Check it against the IP5310 datasheet: it's a bug unless the datasheet says to tie LIGHT low.

**[hardware] Copper fixes for the next spin** (not done in the review, which kept the existing copper unchanged; the board was never ordered): widen the 0.2 mm segments on 5VOUT (15) and V_BUS (4); give the IP5310 center-pad vias full thermal connections on In2.Cu; pull USB-C away from the edge-clearance violation; add board name and revision to the silkscreen. See `hardware/KICAD_CONVENTIONS.md`.

#### Hardware validation — no new code, test on device

Hardware validation checklist: [docs/hardware_checklist.md](docs/hardware_checklist.md).

| Item | Feature | Relevant files |
|---|---|---|
| P28 | cursor_render() refactor | App/Src/calculator_core.c, App/Src/ui_input.c |
| P10 | PRGM execution | [docs/hardware_checklist.md](docs/hardware_checklist.md), App/Src/ui_prgm.c, App/Src/prgm_exec.c |
| — | Free-cursor + TRACE toggle | App/Src/graph_ui_cursor.c, App/Src/graph.c |
| — | `Input` no-arg graph exploration | App/Src/prgm_exec.c, App/Src/graph_ui_cursor.c, App/Src/ui_prgm.c |
| P33h | Connected/Dot mode | App/Src/graph.c, App/Src/ui_mode.c |
| P35h | Parametric graphing | App/Src/graph_ui.c, App/Src/graph.c, App/Src/calculator_core.c |
| P38h | Sequential/Simultaneous | App/Src/graph.c, App/Src/ui_mode.c |
| P40h | Polar coordinate display | App/Src/graph.c, App/Src/ui_mode.c, App/Src/calc_engine.c, App/Src/ui_input.c |
| — | Interactive DRAW cursor-pick | App/Src/graph_ui.c, App/Src/ui_draw.c, App/Src/graph.c |
| P29h | DRAW menu | App/Src/ui_draw.c, App/Src/graph.c, App/Src/calculator_core.c |
| P30h | STAT | App/Src/ui_stat.c, App/Src/calc_stat.c, App/Src/graph.c |
| P31h | VARS menu | App/Src/ui_vars.c, App/Inc/ui_vars.h |
| P32h | Y-VARS menu | App/Src/ui_yvars.c, App/Inc/ui_yvars.h |
| P7 | Ribbon pad wiring | docs/GETTING_STARTED.md (physical access required, indefinite timeline) |

---

## Menu Specs

See **[docs/MENU_SPECS.md](docs/MENU_SPECS.md)** — single source of truth for all menu layouts, navigation rules, and implementation status. Read it before working on any menu UI.

---

## Architecture

See [docs/TECHNICAL.md](docs/TECHNICAL.md) for the full technical reference — directory map, build configuration, keypad driver, input mode system, calculator engine, graphing system, and memory layout. See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for visual task and module diagrams. PCB design notes (paused): [docs/PCB_DESIGN.md](docs/PCB_DESIGN.md). The gotchas below cover traps not obvious from those docs.

---

## Common Gotchas

1. **CubeMX regeneration safety** — FreeRTOS config values (heap size, stack overflow level, mutex/semaphore APIs) are protected by `#undef`/`#define` overrides in the `/* USER CODE BEGIN Defines */` section of `FreeRTOSConfig.h` and survive regeneration automatically. The defaultTask stack size (4096 words) is safe as long as the `.ioc` is not modified in CubeMX GUI — it is driven by `FREERTOS.Tasks01` in the `.ioc`. The two hook flags (`configUSE_IDLE_HOOK`, `configUSE_MALLOC_FAILED_HOOK`) must stay set in the `.ioc` since they control generated code in `freertos.c`, not just config values — do not reset them. Required stack sizes: defaultTask = `4096 * 2` words, keypadTask = `1024 * 2` words, calcCore = `1024 * 2` words, `configTOTAL_HEAP_SIZE = 65536`. Always verify after any `.ioc` change.
2. **nano.specs drops float printf** — always include `-u _printf_float`
3. **LVGL calls outside mutex** — hard faults or display corruption
4. **Never call lvgl_lock() inside cursor_timer_cb** — deadlock (already holds mutex)
5. **CCMRAM is partially used** — `graph_buf` was moved to SDRAM. Some statics now occupy CCMRAM; the full breakdown requires a build map inspection (see item 12 in Next session priorities). Do not assume CCMRAM is fully free.
6. **SDRAM must be initialised before use** — happens in `main.c` before tasks start
7. **White screen after flash** — usually stale binary; power cycle the board
8. **`%.6g` unreliable on ARM newlib-nano** — use `%.6f` with manual trimming
9. **graph.h include guard is `GRAPH_MODULE_H`** — not `GRAPH_H` (conflicts with the height constant `GRAPH_H`)
10. **`2^-3` tokenizer** — `-` after `^` before digit/dot is a negative literal, not subtraction
11. **strncpy does not null-terminate** — always add `buf[n-1] = '\0'` after strncpy
12. **MODE_GRAPH_TRACE falls through** — after exiting trace mode, execution continues into the main switch to process the triggering key normally. This is intentional.
13. **UTF-8 cursor integrity** — `cursor_pos` in the main expression is a byte offset. Any code that moves or edits at `cursor_pos` must account for multi-byte characters (π=2B, √/≠/≥/≤=3B). Stepping by 1 byte can land inside a sequence; LVGL silently skips invalid UTF-8 so the display looks fine but `Tokenize()` returns `CALC_ERR_SYNTAX`. Rules: LEFT steps back past all `10xxxxxx` continuation bytes; RIGHT steps forward past the full sequence; DEL walks back to the start byte and removes all N bytes; overwrite uses `utf8_char_size()` to remove the full char before writing the replacement. The Y= cursor (`yeq_cursor_pos`) was correct already — use it as the reference implementation.
14. **Font regeneration** — always use `JetBrainsMono-Regular-Custom.ttf` (not the stock TTF) — it contains U+E000 (x̄) and U+E001 (⁻¹) PUA glyphs absent from the stock font. Full commands and codepoint ranges: `docs/TECHNICAL.md` → Font Regeneration section.
15. **FLASH sector map — current layout** — On STM32F429ZIT6 (2MB, 12 sectors per bank), the sector layout is: sectors 0–3 = 16 KB, sector 4 = 64 KB, sectors 5–11 = 128 KB. `FLASH_SECTOR_7` is at **0x08060000**. As of 2026-04-28 the firmware is ~820 KB, which extends ~33 KB into `FLASH_SECTOR_10` (0x080C0000). The persist block is at **`FLASH_SECTOR_11` (0x080E0000)**; program storage (`prgm_exec`) is at **`FLASH_SECTOR_12` (0x08100000, Bank 2)**. The linker FLASH region is capped at 896 KB so any future overflow is a link error. If firmware ever exceeds 896 KB, move persist to another Bank 2 sector and update `PERSIST_SECTOR`/`PERSIST_FLASH_ADDR` in `persist.h` and the linker cap in `STM32F429XX_FLASH.ld`.
16. **Never call lv_timer_handler() from CalcCoreTask while holding xLVGL_Mutex** — `xLVGL_Mutex` is a standard (non-recursive) FreeRTOS mutex. Calling `lv_timer_handler()` inside `lvgl_lock()` from CalcCoreTask will deadlock: LVGL's internal flush handshake waits for `lv_disp_flush_ready()` which only fires when DefaultTask runs — but DefaultTask is blocked on the same mutex. Pattern to show UI feedback before a long operation: `lvgl_lock(); /* create label */; lvgl_unlock(); osDelay(20); /* DefaultTask renders */; /* long operation */`.
17. **ON button EXTI is on EXTI9_5_IRQn** — `EXTI9_5_IRQHandler` is defined in `app_init.c`, not in the CubeMX-generated `stm32f4xx_it.c`. If CubeMX ever regenerates `stm32f4xx_it.c` and adds a duplicate `EXTI9_5_IRQHandler`, there will be a linker error. Keep the handler in `app_init.c` and ensure `stm32f4xx_it.c` does not define it. PE6 is not configured in the `.ioc` — `on_button_init()` sets it up entirely in App code using `KEYPAD_ON_PIN` / `KEYPAD_ON_PORT` from `keypad.h`.
18. **Keypad pin constants live in `keypad.h`, not `main.h`** — `Matrix*_Pin` / `Matrix*_GPIO_Port` macros in the CubeMX-generated `main.h` are now redundant (the `.ioc` still has them until a CubeMX cleanup pass is done, but App code no longer depends on them). All keypad wiring is authoritative in `keypad.h`: `KEYPAD_A1_PORT/PIN` … `KEYPAD_B8_PORT/PIN`, `KEYPAD_ON_PORT/PIN`. Do not add new keypad-pin references to `main.h`.
19. **Power_EnterStop LTDC/SDRAM order** — LTDC must be disabled BEFORE SDRAM enters self-refresh. In RGB interface mode LTDC continuously reads from the SDRAM framebuffer; if SDRAM enters self-refresh while LTDC is still active, LTDC receives bus errors and drives random pixels to the display. Correct order: zero framebuffer → delay 20 ms → disable LTDC → BSP_LCD_DisplayOff → SDRAM self-refresh → HAL_SuspendTick → WFI.
20. **VSCode build button — `cube-cmake` PATH** — `.vscode/settings.json` overrides PATH; must include core extension binaries, build-cmake extension `cube-cmake` binary, and ARM toolchain. If the build-cmake extension is updated, update its version path too. See `docs/GETTING_STARTED.md` Build section.
22. **LVGL heap is 128 KB in SDRAM — exhaustion causes a silent `while(1)` deadlock** — `LV_MEM_SIZE` in `App/Display/lv_conf.h` defines the LVGL heap pool (placed in SDRAM at `0xD0070800` via `LV_ATTRIBUTE_LARGE_RAM_ARRAY`). If it runs out during `StartCalcCoreTask`'s UI init, `LV_ASSERT_HANDLER` fires (`while(1)`) while `xLVGL_Mutex` is held. DefaultTask then blocks on the mutex forever → red LED never blinks; 2nd/ALPHA freeze keypadTask too; display shows light grey (LTDC running, LVGL never renders). Each new `lv_label_create`/`lv_obj_create` call costs ~240 bytes of LVGL heap. After adding significant UI (new screens, expanded menus), verify the build still boots. Increased from 64 KB → 128 KB in April 2026 when parametric Y-VARS + RESET menu pushed ~250 objects over the 64 KB limit. SDRAM has ample headroom; increasing further is safe.

21. **`cursor_render()` — pass `MODE_STO` synthesis for the main expression cursor** — When calling `cursor_render()` from the main expression editor, pass `sto_pending ? MODE_STO : current_mode`, not just `current_mode`. `MODE_STO` is a synthetic value (never set as `current_mode`) that makes the cursor show the green-'A' STO-pending state. Overlay editors (Y=, RANGE, ZOOM FACTORS, matrix, PRGM) pass `current_mode` directly — they can never be in STO state. Copying an overlay-editor call site into the main expression editor without adding the STO synthesis will silently drop STO-pending cursor feedback.
