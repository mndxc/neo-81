# Devlog

How Neo-81 got here, in milestones. Commit messages carry the fine detail (`git log`); what comes next is in [ROADMAP.md](../ROADMAP.md).

## March 2026: a calculator on a dev board

- **First light (Mar 11).** An expression evaluator, an LVGL home screen and a graph renderer running on an STM32F429I-DISC1, with a salvaged TI-81 keypad wired to its GPIO header ([GETTING_STARTED](GETTING_STARTED.md)).
- **The TI-81 Guidebook becomes the spec.** Every feature is checked against the original manual's chapter; anything that differs on purpose is written down in [DEVIATIONS.md](DEVIATIONS.md).
- **Host tests from the start.** The math engine, persistence and program executor build and run on a PC, so most behaviour is tested without the board ([TESTING.md](TESTING.md)).
- **Persistence that survives mistakes.** Settings, matrices and programs live in flash with a magic number, version and checksum, and are written from RAM-resident erase code. An early bug that could erase a firmware sector is the reason for the sector guard in `persist.c`.
- **PRGM feature-complete.** The TI-81's programming language, editor and executor (`If`, `Goto`/`Lbl`, `Disp`, `Input`, subroutines), checked line by line against the guidebook's command list ([PRGM_COMMANDS.md](PRGM_COMMANDS.md)).
- **Memory budget.** LVGL's heap and the graph buffers moved to the board's SDRAM, taking internal RAM use from 82% to 48%.

## April 2026: filling in the TI-81

- **Graphing complete:** function and parametric graphs, rectangular or polar coordinate readout; TRACE and a free cursor; zoom, including a rubber-band box; Connected/Dot and Sequential/Simultaneous drawing.
- **The rest of the menus:** MATRIX (up to 6 × 6, determinant, inverse, row operations), STAT (one- and two-variable, regressions, list editing), DRAW (including `Shade(`), VARS and Y-VARS, MODE, RESET.
- **Math details the original has:** hyperbolic functions, the numerical derivative `nDeriv(`, list-element access, automatic closing of trailing brackets.
- **Coupling refactor.** Shared state that many files reached into (graph state, the program store, the answer register, screen pointers, the current mode) went behind small accessor APIs. Moving a feature now usually touches one file.

## May 2026: making it maintainable

- **Architecture review, all items done:** a single route table for key dispatch, a reusable menu-screen driver behind most menus, the expression editor and program editor as their own modules, and the program executor's output behind a callback, so the host tests drive the real executor ([ARCHITECTURE.md](ARCHITECTURE.md)).
- **CI** builds the firmware with `-Werror`, runs the host tests, and checks that every source file is in the build ([build workflow](../.github/workflows/build.yml)).
- **Test suite:** 16 suites, 1112 assertions, including property-based checks on the math (for example sin² + cos² = 1 over a thousand random angles).
- **One hardware checklist** for everything that has to be tried on the device ([hardware_checklist.md](hardware_checklist.md)).

## November 2026: real hardware

- **The plan (Nov 27).** Retire the Discovery board. Two boards go inside the original TI-81 case: a **main board** whose front is the keypad (the original rubber keypad presses on gold contacts), and a **display carrier** that holds a new 2.8" panel on the case's old screen posts ([hardware/](../hardware/README.md)).
- **MCU: STM32H743.** In stock for assembly, with enough internal flash that the firmware needs no external memory. The display moves to the 8080 parallel bus, so the panel keeps its own image and "off" really looks off.
- **Rev 1 scope frozen** before layout, so the boards had a finish line ([REV1_SCOPE.md](../hardware/REV1_SCOPE.md)): USB-C charging from a single Li-ion cell, a QSPI flash for user data, backlight control, and an optional Raspberry Pi Zero 2 W with its own 5 V supply.
- **Every part re-checked against its datasheet** before routing. That review found real bugs, for example display control lines left floating during reset, now held by a pull-up ([IC_GUIDE.md](../hardware/h7b0-board/IC_GUIDE.md)).
- **Display carrier rev A ordered (Nov 30).** A 2-layer board with cut links on every display line, so a pin-order mistake can be fixed by hand rather than by re-ordering.
- **Main board routed.** Six layers, ten stages, partly scripted and partly autorouted ([ROUTING_PLAN.md](../hardware/h7b0-board/ROUTING_PLAN.md)). The keypad pads were checked against photos of the original keypad board and rubber mat.

## December 2026

- **Main board rev 1 ordered (Dec 1).** JLCPCB's upload caught three things the design checks hadn't: a crystal their line finds hard to place (swapped for its sibling part), part rotations their 3D models disagree on (fixed in the placement export), and hole sizes that would have added a costly electrical test. All three are recorded in [ORDER.md](../hardware/h7b0-board/fab-outputs/rev-1/ORDER.md).
- **Refactor for clarity and testing (Dec 3).** A review of the whole firmware, then eight steps ([ROADMAP §0](../ROADMAP.md#0-refactor-for-clarity-and-testing)): CI under GCC, Clang and sanitizers; numbers as `double`; Unity tests including the guidebook's examples pressed key by key and three fuzzers; a stateless maths engine split by stage; one platform interface for the board, the tests and a new SDL simulator; tests that run the real UI headless instead of stubs; one naming rule; the core as a library that cannot see the UI. Tests written before each refactor found a dozen behaviour bugs, among them the store arrow, programs ignoring errors, ON not breaking a program, alpha-lock dropping ENTER, and a dimmed trace readout. Why each choice was made: [docs/adr/](adr/README.md).
- **Graphing checked pixel by pixel (Dec 5).** `graph_probe.h` works out from the guidebook which dots each graph, drawing and cursor should light, and the tests compare it with the screen: `test_graph_plot` (functions, parametric, Xres, axes, grid, Sequential/Simul), `test_graph_zoom` (every ZOOM item), `test_graph_explore` (TRACE, free cursor, readouts and variables) and `test_draw` (DRAW and STAT DRAW). Shared, clipped drawing primitives (`graph_raster.c`) replaced the per-feature pixel code. Fixed on the way: points rounded to the nearest dot, curves and lines clipped at the screen edge, `tan(T)` in Param, the free cursor hidden on GRAPH, ZOOM's RANGE values, TRACE on plotted points, X and Y updated by the cursors, Y= selecting what you type, Hist by frequency with ERROR 16, Xscl/Yscl 0. `graph.c` went from 46% to 95% line coverage.
- **One line editor (Dec 6).** Every editor but STAT (Home, Y=, parametric Y=, RANGE, ZOOM FACTORS, matrix cells, the program editor and its name) types through `line_edit.c`, so typing, INS, DEL and the cursor are written once; `test_editors` gives them all the same keys. [DEL] now deletes the character at the cursor (p. 1-12, 1-13) instead of the one before it, a function name such as `sin` or `Disp` is one symbol, and an arrow key ends an insert (p. 1-13). Fixed on the way: the parametric Y= editor, the program editor and the program name ignored overwrite mode, the matrix editor ignored INS, INS left program naming, the program editor could split `√`, and Y= refused matrix elements. Then every symbol a key types is one symbol, `Ans`, `x²`, `x⁻¹`, EE's `E`, `10^`, `→` and `R▶P(` included: each is written so typed characters can't make it, which also fixed `x²` binding looser than `^`, `2` then `10^x` reading as 210, a letter E read as an exponent and `0XA` read as hexadecimal.
- **Try it in a browser (Dec 7).** After a comparison with well-run GitHub projects (ROADMAP §6): the simulator compiled to WebAssembly with a clickable keypad, a docs site built from `docs/`, both on GitHub Pages; screenshot tests that compare the simulator's screens pixel for pixel; a changelog and tagged releases with simulator downloads, starting at `v0.2.0`.
- **Every chapter key by key (Dec 7).** The last two guidebook chapters became suites: parametric graphing (chapter 4) and the applications (chapter 9), whose five programs are typed into the editor and run with the book's inputs, giving the book's roots, area and table. They found five bugs, among them `Input Xmin` storing to X and MATRX in the matrix editor opening the wrong menu; with them went the last two known defects, Goto Error landing at the start of the line and keys typed under a graph shown from the Home screen.
