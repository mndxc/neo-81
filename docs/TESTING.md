# Testing

Neo-81 is tested in two places: host test suites, which run on any PC and in
CI on every push, and a manual checklist on the hardware for what a PC can't
see (LCD, keypad matrix, FLASH, power).

## Host tests

The suites need only CMake and a C compiler. They use
[Unity](https://github.com/ThrowTheSwitch/Unity) (vendored in
`third_party/unity`). From the repo root:

```bash
cmake -S App/Tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Each suite is one executable, `build-tests/test_<name>`, which can run alone
and prints one line per test. `ctest` gives every suite a 30 s timeout: an
infinite loop is a failure, not a hung CI job.

| Suite | What it covers |
|---|---|
| `guidebook` | The TI-81 Guidebook's worked examples, pressed key by key on the whole calculator (below). The result line must match the book character for character. |
| `calc_history` | The history ring: the screen-only CLEAR, and a thousand commits without emptying |
| `calc_engine` | Tokenizer, order of evaluation, RPN evaluator, number formatting (10 digits, Sci, Eng, Fix), range and error rules, matrices, the statistics variables read by name (ERROR 08 when not calculated, Σx² not Σx then x²), property checks (sin² + cos² = 1 over random angles) |
| `parse_eval` | The parse-once / evaluate-many API used by graphing, against `Calc_Evaluate` |
| `calc_store` | STO (`value→dest`): variables, θ, matrices, elements with expression subscripts, data points; the guidebook's error for each bad store |
| `error_codes` | `ERROR nn` strings and the cursor offset of syntax errors |
| `param`, `yvars` | Parametric equations (T) and Y₁–Y₄ references |
| `stat` | 1-Var statistics and the four regressions, and their errors: ERROR 18 (fewer than two points, a bad frequency), 02 (a vertical or horizontal line), 04 (ln of a value ≤ 0); A and B left alone; the statistics variables' values, a regression's Y statistics kept as calculated, and only six valid after 1-Var |
| `expr_util`, `line_edit` | The shared line editor: UTF-8 and symbol-wise cursor movement, insert and overwrite, DEL at the cursor, overflow, numbers and names, what each key does |
| `keypad` | The board's key scan logic (debounce, matrix → key ID map, ghosts, repeat timing) and what a held key repeats, on the whole calculator |
| `brightness` | `[2nd][UP]`/`[2nd][DOWN]`: the level, its limits, the upper-right digit, every screen, saved and RESET |
| `power_off` | `[2nd][OFF]` and APD: saved first, APD leaves the mode as it was, `[2nd][OFF]` goes Home, ON alone doesn't turn off |
| `normal_mode`, `mode_topology` | Home-screen key handling, stores key by key; every mode has exactly one route |
| `first_boot` | The calculator as it starts with no saved data, without the RESET every other suite begins with (`UiTest_Boot`): the MODE screen shows the defaults in use |
| `menu_state`, `ui_menu_screen` | Menu navigation, and what the menu draws (rows, scroll arrows) |
| `prgm_exec`, `prgm_cmd_table` | The program interpreter, on the whole calculator |
| `persist_roundtrip` | Saved data: CRC-32, every single-bit corruption detected, every save cut off by power loss rejected; the whole calculator's state through a save and a power cycle; RESET's defaults |
| `graph_plot` | What GRAPH draws, every pixel checked with `graph_probe.h` (below): a table of functions (trig in both angle modes, asymptotes, undefined regions, curves leaving the screen, tiny and huge windows) in Connected and Dot; Xres 1–8; axes, tick marks and grid over a table of windows; four functions and three parametric pairs in Sequential and Simul; parametric curves from the guidebook; the screen after GRAPH |
| `graph_errors` | Errors while graphing: a selected function in error stops the graph with the error screen from GRAPH, TRACE, ZOOM and DispGraph (which stops the program); Goto Error opens Y= or parametric Y= on that function at the error; Quit; errors 01-04 only leave points undefined; an unselected function's error is ignored; ERROR 11 RANGE, without Goto, from any key that graphs |
| `graph_zoom` | ZOOM, each item against the guidebook: Standard's and Trig's exact RANGE (2π to every digit, Xres, T in Param), Square's equal dots around the same middle, Integer's whole-number dots, Zoom In/Out by the factors around the cursor and again at the same point, Box's two corners; the zoom cursors and box on the screen; the graph replotted after each; the menu's keys, Set Factors key by key (typing replaces, the digit cursor, values not rounded, kept on leaving), leaving Box and Zoom In before ENTER, ERROR 12 ZOOM, and the p. 9-5 example |
| `graph_explore` | TRACE and the free cursor: TRACE starts at the middle plotted point and moves between plotted points (Xres), pans by whole dots only with Xres 1, hides its cursor above, below or where Y is undefined (Y blank) while the readouts go on; parametric TRACE by Tstep, stopping at Tmin and Tmax; the free cursor from dot to dot; X=/Y= or R=/θ= (Polar) and the variables X, Y, T, R, θ each updates; the cursor on the screen |
| `graph_keys` | The graph screens' keys: Y= selecting a function when it is entered or edited and unselecting it when cleared (Y= and parametric), the free cursor (hidden after GRAPH and ENTER until an arrow key), TRACE (stepping, changing function, panning at the edge), the zoom cursors, RANGE and ZOOM FACTORS editing |
| `graph_exits` | Leaving the graph's cursor screens, as the guidebook says (p. 3-12, 5-5): Y=, RANGE, ZOOM, TRACE, GRAPH, 2nd QUIT and CLEAR from ZOOM Box after its first corner, the Zoom In cursor and Line( after its first point, each going to its screen with the RANGE unchanged; no line drawn, and the next Box or Line( starting afresh; any other key going to the Home screen and acting there; DRAW in the DRAW cursor; TRACE from Y= |
| `draw` | DRAW and STAT DRAW read off the screen: drawings stay through GRAPH, cursors and TRACE; ClrDraw, a Y= change or a used variable's new value replot (Smart Graph), an unused one doesn't; PT-Off/PT-Chg on graph pixels; PT-On( at the cursor from the graph; every DRAW instruction in a program, which runs on to its next line. Pixel-exact (graph_probe.h): Line( in eight directions with ends off the screen clipped, from the Home screen and from the graph; a point off the screen; DrawF; Shade( with res, Xbeg and Xend; Scatter, xyLine; Hist by frequency, edges to the right, ERROR 16 past 36 bars; CLEAR in DRAW and ClrDraw picked over a graph going back to that graph (TRACE too), and ClrDraw in a program erasing its graph on the screen |
| `instructions` | The STAT, Y-VARS ON/OFF and ClrDraw items copy their instruction (in the program editor too, without running it); ENTER runs each from the Home screen and as a program line: ClrStat, the sorts, 1-Var and LinReg with their results, Scatter, All-Off / Yₙ-On / Xₙt-On, ClrDraw; Hist's ERROR 16 stops a program; each STAT error on the error screen, one stopping a program with the old results kept; A and B untouched by a regression; the 1-Var and regression results screens; VARS copies x̄'s name, ERROR 08 before a calculation, a program reading the latest results |
| `stat_screens` | Guidebook chapter 7 pressed key by key: entering data with ENTER keeping frequency 1, typing replacing a value, UP from the first point to the end, INS and DEL on the = sign, the arrows and ENTER moving from = sign to = sign, DEL on the last point, Y typed first on the empty point, CLEAR back to the menu, a long list scrolling down and back, leaving the editor; the 1-Var quiz example (p. 7-17) and the buildings example (p. 7-18: each model's r, PwrReg's RegEQ at 300,000); `{x}(` / `{y}(` storing to a point and one past the last; Hist's edge going right, xyLine joining where Scatter doesn't |
| `matrix_screens` | Guidebook chapter 6 pressed key by key: the edit screen opening on the row dimension, ENTER from rows to columns to (1,1), typing replacing an element, the digit cursor, leaving it; 0→[A], [A]→[B], Ans as a copy and `Ans(r,c)`; every math function in the p. 6-6 table and ERROR 05 for unsuited shapes; one temporary matrix (ERROR 07, and the `Ans*[B]⁻¹` workaround); the row operations (Row+ and *Row+ store in the second row); the p. 6-12 example |
| `prgm_screens` | Guidebook chapter 8 key by key: the EXEC/EDIT/ERASE menus with titles (p. 8-2); EXEC copying the name and ENTER running it, by number and letter (p. 8-7); entering a title in alpha-lock with a digit after ALPHA, and commands (p. 8-4), STO turning alpha on (p. 1-20), 2nd ENTRY, leaving by GRAPH and QUIT (p. 8-5); editing a command, INS ENTER inserting a blank one below or above, CLEAR and DEL deleting one (p. 8-6); ERASE's screen, 1 and 2 returning to the Home screen (p. 8-8); the editor's CTL, I/O, EXEC and MODE menus (p. 8-9, 8-16, 8-18); the RANGESAV sample program typed and run (p. 8-14) |
| `prgm_keys` | The program screens' less-travelled keys: the ERASE screen as a menu (arrows and ENTER, CLEAR back to the list, QUIT, a menu key; p. 8-8, 1-18); θ and letters selecting programs in EXEC, EDIT and the editor's EXEC menu (p. 8-4, 8-16); UP from a new program's first command back to its title, CLEAR and GRAPH on the title; MATRX in the editor (p. 8-3); Lbl's one-character label; a long program scrolling with ↓ and ↑; CLEAR on an empty program's only command back to EDIT; LEFT between the editor's menus; another menu's key from PRGM; ERASE on an untitled program and on one past the first screen; at Input's ?, LEFT, RIGHT, INS, DEL and CLEAR editing the entry and other keys doing nothing (p. 1-12); CLEAR on Input's graph; Param, Sequence and Grid On from a program and back |
| `prgm_control` | Guidebook chapter 8's instructions, typed in the editor and run: Lbl and Goto with a letter, a digit and θ, labels apart from the variables, ERROR 14 for a missing label (p. 8-10); the book's If example; loops on IS>( and DS<( (p. 8-11); Pause holding the screen until ENTER; End returning from a called program and Stop ending it all; the book's Disp example (p. 8-12), the text on the left and the value on the right, each output on the line after the last, a long message wrapping; Input with a variable and with none, the free cursor setting X and Y or R and θ (p. 8-13); DispGraph with no cursor, DispHome, ClrHome; variables global and labels local to each program (p. 8-17) |
| `math_screens` | Guidebook chapter 2 key by key: the MATH, NUM, HYP and PRB menus named as the guidebook names them, LEFT from MATH to PRB (p. 2-3); each item copying its name, at the cursor, from Y= and the program editor too; leaving by CLEAR to the screen you were on, QUIT, Y=, GRAPH; every example on p. 2-4 to 2-8 (R▶P( and P▶R( storing R, θ, X, Y; ° and r in either angle MODE; NDeriv( at the current X; Round( with and without its second argument; Rand between 0 and 1, a stored seed repeating its sequence, RESET restoring the factory seed; nPr and nCr errors); the TEST menu and the p. 2-10 relational examples |
| `vars_screens` | The VARS and Y-VARS menus pressed key by key: each RNG and DIM item copies its name (p. 3-17, 6-11), stores to it from the Home screen and a program, read when the line runs; Xres 1 to 8 and dimensions 1 to 6 (ERROR 16); Dim{x} against n after 1-Var, and storing to it; the statistics results after 1-Var and a regression (ERROR 08), not storable; RegEQ on the Home line and to Y=, for LinReg, LnReg and ExpReg; leaving VARS and Y-VARS by CLEAR, QUIT and the menu's own key; the Y names, a function as a variable, and `"expression"→Yn` with ENTER selecting it, in a program too (p. 3-18), and ERROR 07 past 63 characters |
| `editors` | Every line editor (Home, Y=, parametric Y=, RANGE, ZOOM FACTORS, a matrix cell, the program editor, the program name) given the same keys from one table: typing, typing over, INS, DEL at the cursor (p. 1-12, 1-13), RIGHT at the end, CLEAR, a full line, X\|T, (-); a function name as one symbol (cursor, DEL, typing over); the = sign in Y=, matrix elements there; every menu item that types a group of characters comes out as one symbol |

### Checking the graph: `graph_probe.h`

Every graph test checks pixels the same way. The test says what the picture
should be in maths terms; the probe draws that with its own geometry, taken
from the guidebook (the window spans the dots edge to edge, a point goes to
its nearest dot, a function is sampled at every Xres-th column), and compares
every pixel:

```c
GraphProbe_Reset();                       /* standard window, nothing on the graph */
GraphProbe_SetY(0, "X^3-8X");
UiTest_Press("GRAPH");
GraphProbe_Begin();                       /* black, grid, axes, tick marks */
GraphProbe_ExpectFunction(0, cubic);      /* cubic() is the oracle, in C */
GraphProbe_Verify("Y1=X^3-8X");
```

The expected picture is layers in drawing order. Each says which pixels it
must colour (a plotted point, an axis) and which it may (a joining line's
dots, within 1.5 dots of the true line); lines must also be unbroken. A
failure names the pixel and the layers there, and prints the actual and the
expected picture around it as characters:

```
Y=X^2, Connected (graph image): 3 pixels wrong. First: column 156, row 11 (X=-0.2194, Y=9.0795) is 't'
  layers here: background (must, .)
  actual                     expected
  ....a.......               ...++.......
  .@tttttt....               .@.++++++++.   <
```

`GRAPH_PROBE_DUMP=<dir>` also writes both pictures as PPM images. Adding a
case to a graph suite is usually one table row: an expression and the C
function that computes it.

### Guidebook examples

`App/Tests/test_guidebook.c` holds a table of the guidebook's examples:

```c
{ "2-8", "4 MATH LEFT 2 3 ENTER", "24" },
```

page, keys as the book prints them, the result it shows. Adding an example is
one line.

### The whole calculator on the host

`ui_test.h` runs the firmware's UI exactly as the board does: every
`App/Src` module except the two that touch the board, on the real LVGL,
drawing into a headless 320 × 240 display. Only the platform differs
(`platform_test.c`: storage in RAM, a token queue the harness drains).

```c
UiTest_Start();                              /* a fresh calculator: QUIT, RESET, CLEAR */
UiTest_Press("MATH RIGHT 2 (-) 2 3 . 4 5 ENTER");
TEST_ASSERT_EQUAL_STRING("-23", UiTest_LastResult());
```

Keys are named as printed on the calculator (`App/HW/Keypad/key_names.h`,
shared with the [simulator](../sim/README.md)) and go in through
`Dispatch_HardwareKey()`, so 2nd and ALPHA resolve as on the device. Every
key is followed by an LVGL refresh, so the drawing code runs too: under the
sanitizers in CI, an out-of-bounds write in a screen is a failing test. A
suite built this way is `neo81_ui_test(<name>)` in `App/Tests/CMakeLists.txt`;
every suite that needs more than the maths engine or the expression buffer
is one.

There is no test-only build of any module: no `HOST_TEST`, no stand-in
headers. A test runs the code the board runs, so it cannot pass against a
stub that has drifted from the real function.

LVGL's heap is larger here than on the device (512 KB, not 128 KB): its
objects hold pointers, which are twice as wide on a 64-bit PC. The host
cannot check the device's heap budget; the hardware checklist does.

### Screenshot tests: `sim/check_shots.py`

The [simulator](../sim/README.md) presses a few key scripts headless (the guidebook's first example, a graph, TRACE, the MATH, RANGE and MODE screens) and the script compares each screen, pixel for pixel, with its reference in `sim/golden/`. It catches a change anywhere in what gets drawn, fonts and layout included, which the UI suites' text checks don't see. Headless runs use a virtual clock, so the cursor blink can't make a run flaky, and the simulator is built without fused multiply-add, so a Mac and CI's Linux draw the same pixels.

```bash
sim/check_shots.py build-sim/neo81-sim            # check
sim/check_shots.py build-sim/neo81-sim --update   # after an intended change: rewrite the references, then commit them
```

A failure writes the new screen and a diff (changed pixels in red) to `sim/shots-out/` (CI uploads them as the `simulator-screens` artifact). Add a case by adding a line to `SHOTS` in the script and running `--update`.

### Board drivers

Each H743 driver in `App/HW/<area>/` is a thin HAL wrapper over a pure file
(register values, decode tables, timing) that builds on the host. The pure
file has its own suite, under "Board drivers" in `App/Tests/CMakeLists.txt`
(`test_rev_policy.c`: the silicon-revision rules and CRS values;
`test_lcd_logic.c`: FMC timing, the panel's init sequence, the rotation;
`test_backlight_seq.c`: the AW9364 waveform against a fake pin, and the
brightness levels; `test_qspi_logic.c`: the W25Q128's ID and status decode;
`test_flash_store.c`: the saved-data slots on a fake NOR flash, with a power
cut at every step of a save; `test_charger.c`: the BQ25895 registers and
start-up rules, the I²C timing, the USB-C CC thresholds and input limit;
`test_pi_logic.c`: the Pi's power state machine; `test_power_logic.c`:
APD, wakes from Stop, the drop to Standby, the boot kind;
`test_thermal_logic.c`: the temperature sensor's calibration and the
charging limits; `test_console.c`: the USB console's line editing and
commands). The bring-up firmware builds the register, timing and decode
files among them from here, so they are tested once for both. The HAL wrappers are checked by the firmware build, and
on the board by the hardware checklist's "Main Board" section.

### Adding a test

1. Add `static void test_something(void)` to the suite it belongs to, using
   Unity's assertions: `TEST_ASSERT_EQUAL_INT`, `TEST_ASSERT_EQUAL_STRING`,
   `TEST_ASSERT_DOUBLE_WITHIN`, and their `_MESSAGE` forms.
2. Add `RUN_TEST(test_something);` to that file's `main()`.
3. A new suite is `App/Tests/test_<name>.c` plus one line in
   `App/Tests/CMakeLists.txt`: `neo81_test(<name> CORE)` for a core module (linked against `neo81_core`, which has no LVGL), `neo81_test(<name> SOURCES ...)` for anything standalone.

Prefer a table of cases over repeated code, and say in the message which
case failed.

### Fuzzing

`App/Tests/fuzz/` has three fuzz targets, each a `LLVMFuzzerTestOneInput`:

| Target | Input | Must hold |
|---|---|---|
| `fuzz_calc` | any expression or store (`CalcStore_Execute`) | it returns; a result is finite, below 1E100, and formats in 16 characters |
| `fuzz_prgm` | any program body, on the whole calculator | the interpreter finishes, stops or waits for input (inputs with `Goto` are skipped: a backward `Goto` is a legal endless loop) |
| `fuzz_persist` | any bytes, short inputs padded as erased FLASH | `Persist_Validate` accepts exactly the blocks `Persist_Save` would write |

Each builds two ways. `fuzz_<name>` links a small portable driver that feeds
the target its seeds and 20,000 inputs spliced from a dictionary of
calculator tokens; it runs in `ctest` with every compiler
(`./build-tests/fuzz_calc 1000000 7` runs a million with seed 7). With clang,
`-DFUZZ=ON` also builds `libfuzz_<name>` against libFuzzer for
coverage-guided runs; CI runs each for 60 seconds:

```bash
CC=clang cmake -S App/Tests -B build-fuzz -DFUZZ=ON
cmake --build build-fuzz
build-fuzz/libfuzz_calc -max_total_time=300
```

(Apple's clang has no libFuzzer: use Homebrew LLVM or Linux.)

### Sanitizers and coverage

```bash
cmake -S App/Tests -B build-asan -DSANITIZE=ON     # AddressSanitizer + UBSan, stops at the first report
cmake -S App/Tests -B build-cov  -DCOVERAGE=ON     # then: gcovr --root . --filter App/Src/ --branch build-cov
                                                   # (macOS without gcovr: xcrun llvm-cov gcov -n <the neo81_app and neo81_core .gcda files>)
scripts/static_analysis.sh                         # cppcheck, fails on any finding
```

### Mutation testing

`scripts/mutate.py` checks the tests themselves. It plants one small bug at a time in a copy
of the committed tree: a flipped comparison, `+` for `-`, a constant off by one, a deleted
call. Then it rebuilds and runs every host suite. A bug that no test catches ("survived") is
a check that's missing. It's slow (about 6 s per bug), so it runs by hand, not in CI:

```bash
scripts/mutate.py /tmp/mut 8 42          # 8 bugs per file, seed 42: about 500 bugs, an hour
scripts/mutate.py /tmp/mut 20 1 persist  # only files whose path contains "persist"
```

Each line of `/tmp/mut/results.jsonl` is one bug: file, line, the change, and
`killed` / `survived` / `compile_error`.

**Run of 2026-12-10** (8 per file, seed 42, every `App/Src` file and the pure `App/HW`
files): 501 bugs, **263 caught, 185 survived**, 53 didn't compile: 59% caught. About 50 of
the survivors are layout and styling only (positions, colours, fonts, tab offsets), which
the text-based screen tests don't see by design. Some more change nothing (`sizeof t[0]` to
`t[1]`, a buffer one byte bigger). Tolerances are tight (1e-9 to 1e-13) and no test was
found that passes whatever the code does: the weakness is missing checks, not fake ones.
The survivors that matter, each checked in the code:

1. **Parametric equations aren't covered by a save test.** Deleting the copy of the X/Y
   parametric equations into the save block (`persist.c` `build_graph_state`), or the restore
   of grid on/off and of MODE's parametric row (`apply_graph_state`), fails nothing.
   `test_persist_roundtrip.c` checked the block's layout, not a save and restore of graph state.
   *Closed:* `test_param_and_grid_survive_power_cycle` fails on all four.
2. **A one-sided check.** `Error_IsVisible()` can return false always: its only test use
   (`test_operating.c`) asserted the error screen is *not* showing.
   *Closed:* `test_errors` now also checks it shows.
3. **Keypad ghosting.** The 4-corner rule `popcount(shared) >= 2` can become `>= 3`
   (`keypad_logic.c`), so no test presses a rectangle of four keys. The event bound
   `n < max_ev` can become `<=`.
   *Closed:* `test_ghost_risk` checks four corners; `test_events_capped_at_max_ev` the bound.
4. **Register decoders and timing are sampled, not checked field by field:**
   `bq25895_regs.c` (TS %, VREG, a status bit), `i2c_timing.c` (SCLDEL),
   `lcd_logic.c` (an FMC timing shift, an init-table byte count),
   `rev_policy.c` (CRS_CFGR's SYNCDIV shift; its deleted `break` is the switch's last, so
   harmless).
   *Closed:* `test_describe_matches_the_datasheet` (expected values from SLUSC88C),
   exact I2C_TIMINGR fields, BTR's CLKDIV/DATLAT, and the LSE CRS_CFGR word. The
   init-table byte count is left: a test would only copy the table.
5. **Pi power** (`pi_logic.c`): the force-off condition's `&&` → `||` and `>=` → `>` both pass.
   *Closed:* `test_force_off_pulse_is_held_until_en_drops`.
6. **Smaller ones:**
   - `CalcMatrix_Invert` accepts a non-square matrix if its check is flipped.
     *Closed:* `test_matrix_invert_sq_neg`. (Its caller checks first, so a user never sees it.)
   - The history-recall resets in `calculator_core.c` and `ui_error.c` can be deleted.
     *Closed:* `test_recall_ends_after_enter` (`ui_error.c`'s is a second reset after
     `calculator_core.c`'s, so deleting it alone changes nothing).
   - The error cursor for a bad entry at a program's Input (`ui_prgm.c`, `r.error_offset - 1`)
     is untested. *Closed:* `test_input_error_cursor`.
   - The exact-match flags in `prgm_exec.c`'s command table (`ClrHome`, `Polar`) can be
     flipped. *Closed:* `test_no_argument_commands_take_nothing_after`, for every such command.
   - Off-by-one bounds in `calc_parse.c` (the token limit), `expr_editor.c` and `calc_stat.c`
     pass. *Closed:* `test_load_keeps_what_fits`, `test_delete_row` (one past the end, and
     LinReg after a delete leaves stale values), and `test_nderiv_long_argument` (a 64-character
     argument is refused later anyway, so only the sanitizer build sees its one-byte overrun:
     CI runs it). The `nDeriv(` token-limit check could not be caught: ΔX always needs one
     more token, so past the limit the next `emit` failed anyway. It is gone, `emit`'s own
     check now stops `nDeriv(` too, and `test_nderiv_at_the_token_limit` pins the limit
     (64 tokens evaluate, 65 are ERROR 07).
7. **Auto power-down's five minutes** (`APD_MS`, `power_logic.h`) was only tested against
   `APD_MS` itself, so any value passed. *Closed:* `test_apd_after_five_minutes_unless_a_program_runs`
   now checks 300 000 ms. That `app_init.c` feeds it milliseconds is board-only.

**Rerun after the fixes** (same seed, the same 501 bugs): **292 caught, 156 survived**, 53
didn't compile: 65% caught. 29 more caught, none lost. Most survivors left are the
layout and styling ones above.

Eight bugs per file is a sample: expect more gaps of the same kinds.

---

## Hardware Validation

Since the UI and hardware peripheral interactions (FLASH, LCD, Keypad) cannot be easily mocked on the host, they are validated manually.

### Hardware Test Checklist
All hardware validation (the main board from its USB console, normal mode, MODE menu, VARS/Y-VARS, MATRIX, graphing, DRAW, STAT, PRGM) is in [docs/hardware_checklist.md](hardware_checklist.md).

### CI quality gate

Every push and pull request runs ([build.yml](../.github/workflows/build.yml); to run it by hand, use **Run workflow** on the Actions tab or `gh workflow run build.yml`):

- all host suites (the bring-up firmware's pure logic included) under GCC, Clang, and Clang with ASan + UBSan;
- branch coverage of every `App/Src` file the tests compile;
- libFuzzer on each fuzz target for 60 seconds;
- cppcheck over `App/Src`, the pure files in `App/HW` and `bringup/src`;
- clang-format over `App/` and `sim/` (`scripts/check_format.sh`);
- the docs against the code (`scripts/check_sync.sh`: every module listed in TECHNICAL and ARCHITECTURE, every PRGM command handled);
- the desktop simulator, with the screenshot tests above;
- the firmware images (the STM32H743 calculator, Debug and Release, and the bring-up firmware), with `-Werror` on all `App/` sources.

[codeql.yml](../.github/workflows/codeql.yml) runs GitHub's CodeQL (the security and code-quality queries) over everything the host tests, the calculator firmware and the bring-up firmware compile, on every push and pull request and each Monday; findings appear on the repository's Security tab.

[pages.yml](../.github/workflows/pages.yml) also builds the docs site (MkDocs, strict, so a broken link fails) and the simulator for the browser (Emscripten) on every push and pull request, and publishes both from `main`.
