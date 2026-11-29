# Project Status

**Purpose:** current quality scorecard, feature completion and known issues. Moved out of `CLAUDE.md` on 2026-11-29. When a scorecard rating changes: update the table here, then add a Milestone Reviews entry to [PROJECT_HISTORY.md](PROJECT_HISTORY.md). Grading criteria: [MAINTENANCE_STANDARDS.md](MAINTENANCE_STANDARDS.md).

## Quality Scorecard

Snapshot as of **2026-05-07** (all INTERFACE_REFACTOR_PLAN items complete; all COUPLING_REFACTOR tasks T1–T11 complete; all architecture review Opportunities 1–5 complete: T1-A cmd_table prefix-ordering guard, T1-B CalcMode_t topology comments, T2-A/T2-B/T2-C arch reviews, T3-A PrgmOutput_t callback seam, T3-B Calc_Parse/Calc_Eval split, F1 calc_internal.h narrowed, F2 CalcMode_t topology enforcement, F3 graph render integration test, F4 GraphState_t ownership annotations, Opp-1 expr editor state encapsulated, Opp-2 graph circular include broken, Opp-3 MenuScreen_t generic driver extracted, Opp-4 prgm_exec UI seam completed, Opp-5 ModeRegistration_t named; ARCHITECTURE_OPPORTUNITIES.md items 1–4 complete: Item 1 graph_coord.h deduplication, Item 2 CalcMode_t transition enforcement seam, Item 3 PrgmEditor module extraction, Item 4 ExprEditor module extraction — expr/sto_pending/cursor_visible/cursor_box moved to expr_editor.c, STO synthesis rule consolidated in ExprEditor_CursorUpdate, ExprEditor_* API used throughout). Grading criteria (what causes each dimension to rise or fall) are defined in [docs/MAINTENANCE_STANDARDS.md](MAINTENANCE_STANDARDS.md). When a rating changes: update this table, then add a Milestone Reviews entry to `docs/PROJECT_HISTORY.md`.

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

Overall: **91–93% production-ready**. Key remaining gaps: PRGM hardware validation pending; code organisation (ui_prgm.c 973 lines, prgm_editor.c 538 lines, graph_ui.c 1403 lines, graph.c 1361 lines, graph_ui_range.c 743 lines, ui_matrix.c 579 lines, calc_engine.c 1988 lines, ui_sto.c 489 lines — graph_ui.c/graph.c/calc_engine.c over 500-line threshold). Key strengths: RTOS integration (A), FLASH/memory-safety (A), API/header design (A+), CI quality gates (-Werror), host test suite (see [docs/TESTING.md](TESTING.md)) — 16 suites, 1112 assertions — with property-based invariant tests, handle_normal_mode coverage, parametric eval tests, stat math tests, MenuState_t navigation tests, cmd_table[] prefix-ordering guard, PrgmOutput_t callback seam (T3-A), Calc_Parse/Eval split (T3-B), CalcMode_t topology enforcement (F2), graph render integration test (F3), STO→matrix/element/Y= host tests, error code string + error_offset tests, CalcMode_IsValidTransition guard tests, and MenuScreen_t navigation tests.

Full scorecard change history: [docs/PROJECT_HISTORY.md — Scorecard Change Log](PROJECT_HISTORY.md).

---

## Feature Completion Status (~95% of original TI-81 guidebook, as of 2026-04-23)

Session log and completed features: [docs/PROJECT_HISTORY.md](PROJECT_HISTORY.md). Full area-by-area breakdown: [README.md](../README.md) Status section.

### Partially implemented (decision-relevant for AI sessions)

| Area | Est. Done | Notes |
|---|---|---|
| MATRIX | ~92% | Variable dimensions 1–6×6 per matrix; scrolling cell editor with dim mode; `det(` and `T` ops in MATRX menu; row operations (RowSwap/Row+/*Row/*Row+) fully implemented in MATRX MATH menu and engine; arithmetic (+, −, ×, scalar×matrix) fully evaluated; `det(ANS)` / `[A]+ANS` chains work; persist across power-off; `[A]`/`[B]`/`[C]` cursor/DEL atomicity fixed; matrix tokens blocked in Y= editor; matrix inversion (`[C]^-1`, Gauss-Jordan), squaring (`[B]^2`), and negation (`-(−)[C]`) implemented; element read `[A](r,c)` as expression operand implemented (guidebook p. 6-10). Pending: hardware validation. |
| PRGM | ~95% | UI (menus, editor, CTL/I/O sub-menus) and executor (`prgm_exec.c`) fully implemented. Supported: `If` (single-line), `Goto/Lbl`, `Disp/Input/ClrHome/Pause/Stop/prgm(subroutine)/STO/IS>(DS</DispHome/DispGraph`. Removed per TI-81 spec: `Then/Else/While/For/Return/Prompt/Output(/Menu(`. Execution model: EXEC inserts `prgmNAME` into expression; ENTER runs and shows `Done`. Remaining: hardware validation (P10). |

---

## Known issues

- **Display fade on power-off (hardware limitation — prototype substitute implemented)** — The ILI9341 in RGB interface mode has no internal frame buffer. When LTDC stops clocking pixels, the panel's liquid crystal capacitors discharge to their resting state, which the panel renders as white. There is no hardware path to hold the display black after LTDC is halted. **Current prototype behaviour:** `2nd+ON` calls `Power_DisplayBlankAndMessage()` (`app_init.c`) instead of `Power_EnterStop()`. It shows a full-screen black LVGL overlay with a centred "Powered off" label in dim grey (`0x444444`) and blocks the CalcCoreTask on `xQueueReceive` until the ON button is pressed again — no actual Stop mode is entered, no display fade occurs. **Custom PCB migration (one-line change):** in `Execute_Token()` in `calculator_core.c`, in the `TOKEN_ON` / `power_down` branch, replace the `Power_DisplayBlankAndMessage()` call with `Power_EnterStop()`. Both functions are defined in `app_init.c` and declared in `app_init.h`; no other files need to change.
