# Firmware technical reference

Full architecture, build configuration, and implementation details.

---

## Project Structure

Application code and CubeMX-generated code are in separate top-level directories.
`App/` contains all custom application code. `Core/` contains only files generated
or managed by STM32CubeMX (safe to regenerate without touching application code).

```
App/                            ← Custom application code (never touched by CubeMX)
  Src/
    app_init.c                  RTOS object creation, hardware bring-up, LVGL init, render loop
    calculator_core.c           Calculator UI, token processing, expression building
    calc_engine.c               The maths engine's entry points (Calc_Parse/Eval/Evaluate); no state of its own
    calc_parse.c                Engine stage 1: string -> postfix (tokenizer, implied multiplication, shunting-yard)
    calc_eval.c                 Engine stage 2: postfix -> result (RPN stack, range and domain rules)
    calc_matrix.c               Matrix arithmetic (det, inverse, row operations)
    calc_format.c               Results and error names as the TI-81 shows them
    calc_state.c                The calculator's one CalcContext_t (variables, matrices, ANS, MODE)
    calc_store.c                Store instructions "value->dest" (STO), for the home screen and programs
    crc32.c                     CRC-32 for saved data
    platform_f429.c             platform.h for the F429 Discovery: FreeRTOS queue and mutex, FLASH sectors 11/12, SDRAM graph frames
    calc_history.c              History ring buffer — s_history[], CalcHistory_Commit/ClearScreen/RecallUp/Down/Get* (no LVGL; CalcHistory_UpdateDisplay defined in calculator_core.c)
    expr_util.c                 Pure expression-buffer helpers (UTF-8, insert, delete, cursor)
    expr_buffer.c               ExprBuffer_t stateful wrapper (Insert/Delete/Left/Right/Clear)
    graph.c                     Graph canvas, axes, tick marks, curve renderer, STAT plot renderers, Graph_HandleKey() graph-mode key dispatcher
    graph_draw.c                Draw layer — persistent user-drawn overlay (DRAW menu; SDRAM 0xD0080800)
    graph_ui.c                  Graph screen UI and handlers (Y=, TRACE, ZBox)
    graph_ui_cursor.c           Trace and free-cursor mode state machines for the graph canvas (extracted from graph_ui.c)
    graph_ui_range.c            RANGE field editor and ZOOM FACTORS editor screens (extracted from graph_ui.c)
    ui_graph_zoom.c             ZOOM menu screen — state, display, preset executor, and token handler (extracted from graph_ui.c)
    mode_dispatcher.c           Dispatch_Token() routing table (k_route_table[]) and the FreeRTOS calculator core task
    ui_main_display.c           Main screen LVGL layout, cursor rendering, and history display (extracted from calculator_core.c)
    ui_cursor.c                 UICursor_t — shared blink-timer cursor lifecycle for UI modules
    persist.c                   FLASH sector 10 erase/write/load for calculator state
    prgm_exec.c                 Program storage (FLASH sector 11 erase/write/load) and execution engine
    expr_editor.c               Expression editor module — owns ExprBuffer_t expr, cursor_visible, LVGL cursor objects (extracted from calculator_core.c)
    ui_input.c                  Normal-mode expression input handlers (extracted from calculator_core.c); STO inserts "->" and ALPHA
    key_text.c                  Text each key inserts into an editor (one table for home, Y=, program editor)
    ui_math_menu.c              MATH/NUM/HYP/PRB and TEST menu UI — state, LVGL init, display, and token handlers (extracted module)
    ui_matrix.c                 Matrix cell editor UI (extracted module)
    ui_mode.c                   MODE settings screen — state, LVGL init, display, and token handler (extracted module)
    ui_stat.c                   STAT menu and results screen UI (extracted module)
    ui_stat_edit.c              STAT DATA list editor — screen init, display update, and token handler (extracted from ui_stat.c)
    calc_stat.c                 Pure statistical math layer — 1-Var, LinReg, LnReg, ExpReg, PwrReg, sort, clear
    prgm_editor.c               Program line editor — owns editor state (edit_idx/line/scroll/col, s_edit_lines[], LVGL objects); PrgmEditor_Open/HandleToken/InsertStr/FlattenToStore/RefreshDisplay/CursorUpdate/MenuInsert (extracted from ui_prgm.c)
    ui_prgm.c                   Program menu and editor UI (extracted module)
    ui_menu_screen.c            Generic scrolling menu screen — MenuScreen_t owns LVGL objects, MenuState_t nav, and descriptor callbacks; used by all PRGM sub-menus
    ui_prgm_ctl.c               PRGM CTL sub-menu — Lbl/Goto/If/IS>/DS</,Pause/End/Stop; descriptor + thin wrappers over MenuScreen_t
    ui_prgm_io.c                PRGM I/O sub-menu — Disp/Input/DispHome/DispGraph/ClrHome; descriptor + thin wrappers over MenuScreen_t
    ui_prgm_exec.c              PRGM EXEC sub-menu — subroutine slot picker; dynamic get_label + on_extra letter shortcuts over MenuScreen_t
    ui_prgm_mode.c              PRGM MODE sub-menu — NUMBER and GRAPH tabs; two MenuScreen_t instances with static label arrays
    menu_state.c                Shared MenuState_t navigation helpers (MoveUp/Down, PrevTab/NextTab, DigitToIndex; no LVGL/HAL)
    ui_draw.c                   DRAW menu UI and command dispatch (extracted module)
    ui_vars.c                   VARS menu UI — 5-tab (XY/Σ/LR/DIM/RNG) value-insert menu (extracted module; MenuState_t proof-of-concept)
    ui_yvars.c                  Y-VARS menu UI — 3-tab (Y/ON/OFF) equation-reference insert and enable/disable menu (extracted module)
    ui_param_yeq.c              Parametric Y= editor screen (X₁t/Y₁t … X₃t/Y₃t; extracted module)
    ui_reset.c                  RESET confirmation screen (2nd++) — memory usage display, 1:No / 2:Reset handler
    ui_error.c                  TI-81 error overlay screen — shows "ERROR nn type" title, 1:Goto Error / 2:Quit; Goto Error restores expression with cursor at fault offset
  Inc/
    app_init.h                  App_RTOS_Init() and App_DefaultTask_Run() declarations
    app_common.h                Shared types, handles and function declarations
    calc_engine.h               Math engine interface and CalcContext_t
    calc_engine_internal.h      Shared by the engine's own files only: token list, number rules, operator table
    calc_state.h                CalcState_Get(), CalcState_SetAnsValue/Matrix()
    calc_store.h                CalcStore_Find(), CalcStore_Execute()
    crc32.h                     Crc32_Compute()
    platform.h                  Everything board- or OS-specific the calculator uses: storage, token queue, LVGL lock, delay, power-off, graph memory
    calc_history.h              History ring buffer API (HistoryEntry_t, HISTORY_LINE_COUNT, CalcHistory_* declarations; CalcHistory_UpdateDisplay declared here, defined in calculator_core.c)
    calc_internal.h             Shared internal state for calculator UI modules
    calc_mode_topology.h        CalcMode_t transition guard — CalcMode_IsValidTransition(from, to); header-only static inline; shared by Calc_SetMode() assert and test_mode_topology.c
    calculator_core.h           Public API for calculator_core.c (mode, expression buffer)
    calc_stat.h                 Statistical math API (no LVGL/HAL dependencies)
    expr_util.h                 Expression buffer utility API
    graph.h                     Graphing subsystem interface (Y= renderer, trace, ZBox, stat plots)
    graph_coord.h               Graph coordinate transforms — header-only static inline (graph_coord_math_x_to_px, math_y_to_px, px_to_math_x, px_to_math_y); shared by graph.c and graph_draw.c
    graph_draw.h                Draw layer API (Graph_DrawLayer*, Graph_DrawF, Graph_Shade, Graph_ApplyDrawLayer)
    graph_ui.h                  Graph screen UI interface (Y=, TRACE, ZBox; includes graph_ui_range.h and ui_param_yeq.h)
    graph_ui_cursor.h           Trace and free-cursor mode API (extracted from graph_ui.h)
    graph_ui_range.h            RANGE and ZOOM FACTORS screen API (screen pointers, nav entry points, handlers)
    ui_graph_zoom.h             ZOOM menu screen API (screen pointer, init, display-update, handler)
    mode_dispatcher.h           Dispatch_Token() and calculator core task declarations
    ui_main_display.h           Main screen layout, cursor rendering and history display API
    ui_cursor.h                 UICursor_t blink-timer cursor API
    persist.h                   Persistent storage API
    prgm_exec.h                 Program storage/FLASH persistence and execution engine API
    expr_editor.h               Expression editor module API (ExprBuffer_t ownership, cursor_visible, ExprEditor_Insert/Delete/Clear/Left/Right/PrependAns/LoadStr/SetCursor, ExprEditor_CursorUpdate with STO synthesis)
    key_text.h                  KeyText_Insert(): token → inserted text
    ui_input.h                  Home-screen key handler (Input_HandleKey)
    ui_math_menu.h              MATH/TEST menu UI interface (screen pointers, open/close/handler protos)
    ui_matrix.h                 Matrix editor UI interface
    ui_mode.h                   MODE screen state and API (ModeScreenState_t, UiMode_Init, UiMode_HandleKey)
    ui_stat.h                   STAT menu UI interface (StatMenuState_t, handler protos)
    prgm_editor.h               Program line editor module API (PrgmEditor_Open, PrgmEditor_HandleToken, PrgmEditor_InsertStr, PrgmEditor_FlattenToStore, PrgmEditor_RefreshDisplay, PrgmEditor_CursorUpdate, PrgmEditor_MenuInsert, callback setters)
    prgm_store_access.h         Narrow seam header — Prgm_GetLine, Prgm_GetNumLines, Prgm_ParseFromStore; lets prgm_exec.c access editor storage without pulling in ui_prgm.h/LVGL
    ui_prgm.h                   Program menu UI interface (includes shared helpers used by CTL/IO/EXEC sub-modules)
    ui_prgm_ctl.h               PRGM CTL sub-menu interface (screen pointer, init, reset, display-update, handler)
    ui_prgm_io.h                PRGM I/O sub-menu interface (screen pointer, init, reset, display-update, handler)
    ui_prgm_exec.h              PRGM EXEC sub-menu interface (screen pointer, init, reset, display-update, handler)
    ui_menu_screen.h            MenuScreenDesc_t + MenuScreen_t types and API (Init, ResetAndShow, UpdateDisplay, HandleToken)
    ui_prgm_mode.h              PRGM MODE sub-menu interface (screen pointer, init, reset, display-update, handler)
    menu_state.h                Shared MenuState_t struct and navigation helper declarations
    ui_draw.h                   DRAW menu UI interface (DrawMenuState_t, handler protos)
    ui_vars.h                   VARS menu UI interface (MenuState_t, handler protos)
    ui_yvars.h                  Y-VARS menu UI interface (YVarsMenuState_t, handler protos)
    ui_param_yeq.h              Parametric Y= editor interface (ParamYeq_Init, handler)
    ui_reset.h                  RESET screen interface (Reset_MenuOpen, Reset_HideScreen, Reset_HandleKey)
    ui_error.h                  Error overlay interface (Error_Open, Error_HideScreen, Error_HandleKey)
    ui_shared.h                 Lightweight shared UI constants used by modules outside the calc super-module
    ui_palette.h                Named colour constants (COLOR_BLACK, COLOR_YELLOW, etc.)
  Fonts/
    JetBrainsMono-Regular.ttf        Source font (Apache 2.0)
    JetBrainsMono-Regular-Custom.ttf Source font with PUA glyphs U+E000 (x̄) and U+E001 (⁻¹); required for font regeneration
    jetbrains_mono_24.c              LVGL bitmap font 24px (generated from Custom TTF)
    jetbrains_mono_20.c              LVGL bitmap font 20px (generated from Custom TTF)
  HW/
    Keypad/
      keypad.c                  Matrix scan driver, FreeRTOS scan task, arrow auto-repeat
      keypad.h                  Key ID enum and scan function prototype
      keypad_map.c              Hardware key to token lookup table
      key_names.c               Keys by their printed name ("2nd", "x^2", "ENTER"), for the tests and the simulator
      keypad_map.h              Token_t enum and lookup table declaration
  Display/
    lv_conf.h                   LVGL configuration
    lv_port_disp.c/h            LVGL display port — LTDC framebuffer flush with rotation
    lv_port_indev.c/h           LVGL input device port — keypad registration
  Tests/
    CMakeLists.txt              Host test build (see docs/TESTING.md for suite list and counts)
    test_calc_engine.c          Tokenizer, shunting-yard, RPN, matrix
    test_expr_util.c            UTF-8 cursor, insert/delete, matrix atomicity
    test_expr_buffer.c          ExprBuffer_t wrapper (Clear, Insert, Delete, Left/Right, overflow)
    test_persist_roundtrip.c    PersistBlock_t checksum and round-trip
    test_prgm_exec.c            Active command handlers, control flow, subroutines
    test_normal_mode.c          Input_HandleKey dispatch, all 8 sub-handlers
    test_param.c                Parametric equation preparation and evaluation
    test_stat.c                 1-Var, LinReg/LnReg/ExpReg/PwrReg, SortX/Y, Clear
    test_menu_state.c           MenuState_t helpers: MoveUp/Down bounds, DigitToIndex, AbsoluteIndex
    test_guidebook.c            The guidebook's worked examples, key by key, on the whole calculator
    test_calc_history.c         History ring: screen-only CLEAR, long runs
    ui_test.c/h                 The whole calculator on the real LVGL, headless, for tests (UiTest_Start/Press)
    platform_test.c/h           platform.h for tests: RAM storage, token FIFO
    lvgl/lv_conf.h              The device's LVGL config for a 64-bit host (heap, assert handler)

Core/                           ← CubeMX-generated code (regenerated from .ioc)
  Src/
    main.c                      HAL init, peripheral setup, minimal USER CODE call-throughs
    freertos.c                  Generated FreeRTOS task stubs
    stm32f4xx_it.c              Interrupt handlers
    stm32f4xx_hal_msp.c         Peripheral init callbacks
    system_stm32f4xx.c          Clock and memory initialisation
    sysmem.c / syscalls.c       libc stubs
  Inc/
    main.h                      Generated declarations
    FreeRTOSConfig.h            FreeRTOS configuration (check after every CubeMX regen)
    stm32f4xx_hal_conf.h        HAL middleware configuration
    stm32f4xx_it.h              Interrupt handler declarations

Drivers/
  BSP/
    STM32F429I-Discovery/       ST board support package (LCD, SDRAM)
    Components/                 ILI9341 driver and fonts

Middlewares/
  Third_Party/
    lvgl/                       LVGL v9.x source (unmodified, gitignored)
```

---

## Architecture

Three FreeRTOS tasks coordinate the system:

**DefaultTask** (8192 word stack)
Initialises SDRAM, LCD, and LVGL in sequence. Drives the LVGL timer handler
every 5ms. Signals `xLVGL_Ready` when initialisation is complete.

**KeypadTask** (2048 word stack)
Scans the 7×8 key matrix every 20ms. On a new keypress, calls
`Dispatch_HardwareKey()` which translates the hardware ID into a token and
posts it to `keypadQueueHandle`. Arrow keys auto-repeat when held (400ms
initial delay, 80ms repeat rate).

**CalcCoreTask** (2048 word stack)
Waits on `xLVGL_Ready` before creating any UI elements. Blocks on
`keypadQueueHandle` and processes tokens via `Dispatch_Token()`.

### Synchronisation

| Primitive           | Purpose                                                  |
|---------------------|----------------------------------------------------------|
| `xLVGL_Mutex`       | Mutual exclusion for all LVGL API calls across tasks     |
| `xLVGL_Ready`       | Binary semaphore — signals when LVGL init is complete    |
| `keypadQueueHandle` | Token queue from KeypadTask to CalcCoreTask              |

### UI Extensibility Pattern

Each screen is a `ui_<feature>.c/.h` pair with one prefix (`Matrix_`, `Vars_`, `Stat_`…):

1. **The module:** `Feature_Init()` creates its LVGL objects, `Feature_UpdateDisplay()` redraws them, `Feature_HandleKey(Token_t)` handles its keys, and `Feature_MenuOpen()`/`_MenuClose()` (or `_Show`/`_Hide`) switch to and from it. Everything else in the file is `static`.
2. **What it may use:** calculator state through `CalcState_Get()` and other modules' accessors (never `extern` globals), shared helpers from `ui_shared.h` (`Ui_NavTo`, `Ui_HideAllScreens`, `Ui_MenuInsertText`, `Ui_CreateScreen`), and LVGL only between `Platform_LvglLock()` and `Platform_LvglUnlock()`.
3. **Wiring it in:** add its mode to `CalcMode_t` and the topology check (`calc_mode_topology.h`), call `Feature_Init()` from `App_UiInit()`, and add one row to `k_route_table[]` in `mode_dispatcher.c` naming `Feature_HandleKey`.
4. **Testing it:** a `neo81_ui_test` suite presses its keys on the whole calculator (`UiTest_Press("...")`), as `test_graph_keys.c` does.

> [!NOTE]
> **PRGM Module:** `ui_prgm.c` handles the PRGM menu and naming, `prgm_editor.c` the editor, and `ui_prgm_ctl/io/exec/mode.c` the editor's sub-menus. The executor is `prgm_exec.c`. Hardware validation status: `docs/hardware_checklist.md`.

---

## Keypad Driver

`App/HW/Keypad/keypad.c` implements the 7×8 matrix scan and auto-repeat:

- A-lines (columns) are driven HIGH one at a time; B-lines (rows) are read back
- Key ID = `(row * 7) + col`; range 1–55; `0xFF` = no key pressed
- `StartKeypadTask` scans every 20 ms; calls `Dispatch_HardwareKey()` on a new keypress
- Arrow keys auto-repeat: 400 ms initial delay, 80 ms repeat rate (`KEY_REPEAT_DELAY_TICKS=20`, `KEY_REPEAT_RATE_TICKS=4`)
- All other keys fire once on initial press only

`Dispatch_HardwareKey()` in `calculator_core.c`:
- Translates raw key ID → `Token_t` using `TI81_LookupTable` in `keypad_map.c`
- Handles 2ND/ALPHA mode layers and STO pending flag before queuing the token to `keypadQueueHandle`
- Sticky 2ND/ALPHA: pressing the modifier a second time cancels it; `return_mode` saves the pre-modifier mode to restore after one keypress

---

## Display

The ILI9341 is driven via the STM32 LTDC RGB interface. In this mode the
display controller's internal MADCTL rotation register has no effect — the
LTDC scans the framebuffer directly to the panel in a fixed portrait order.

Landscape orientation is achieved by rotating pixel coordinates in software
inside the LVGL flush callback:

```
logical (x, y) on 320x240 → physical (y, 319-x) on 240x320
```

LVGL is configured with a 320x240 logical canvas. All application code works
in landscape coordinates. The rotation is invisible above the port layer.

---

## UI Layout

The full 320×240 display is used as a scrolling console — there is no status
bar. Eight rows of 30px each fill the screen exactly.

```
┌────────────────────────────────────────┐  y=0
│ 3+sin(45)*2                            │  expression (grey)
│                                 24.000 │  result (white)
│ 12/4                                   │
│                                  3.000 │
│ ANS+1                                  │
│                                  4.000 │
│ ANS*2                                  │
│ 8.0+sin(ANS)*cos(ANS)+tan(ANS)+log(ANS│  long expression: wraps to next row
│ )+ln(ANS)█                             │  continuation + cursor
└────────────────────────────────────────┘  y=240
```

History entries scroll upward as new results are added. The current expression
wraps across multiple rows when it exceeds the line width. The cursor reflects
the active input mode:

| Cursor appearance        | Mode                     |
|--------------------------|--------------------------|
| Blinking grey block      | Normal                   |
| Steady amber `^` block   | 2nd (next key is 2nd fn) |
| Steady green `A` block   | ALPHA / A-LOCK / STO→    |

Font: JetBrains Mono 24 (monospaced) for all content. The number of characters
per row is measured at runtime from the glyph width.

Display constants:

```c
DISP_ROW_COUNT = 8     // rows
DISP_ROW_H     = 30   // px per row  (8 × 30 = 240 px — fills screen exactly)
MAX_EXPR_LEN   = 96   // max expression bytes (~4 wrapped rows)
```

History entries occupy two rows: expression (left-aligned, grey `0x888888`) on the even row; result (right-aligned, white `0xFFFFFF`) on the odd row. The current expression wraps across multiple rows when it exceeds the line width. `expr_chars_per_row` is measured at init from the glyph width; `UiDisplay_Refresh` slices the expression into segments and renders each onto its own row.

Key display functions:

```c
void Ui_UpdateCalculatorDisplay(void);  // call after any keypress that changes the expression
// UiDisplay_Refresh() and ui_update_history() are static — call via Ui_UpdateCalculatorDisplay()
```

### Font Regeneration

The LVGL bitmap font files are generated from `App/Fonts/JetBrainsMono-Regular-Custom.ttf` using `lv_font_conv`. Always use the **Custom TTF** — it adds two Private Use Area glyphs not in the stock JetBrains Mono: **U+E000** (x̄, xbar) and **U+E001** (⁻¹, superscript negative one).

Install: `npm i -g lv_font_conv`

```bash
lv_font_conv --font App/Fonts/JetBrainsMono-Regular-Custom.ttf \
  -r 0x20-0x7E \
  -r 0x00B0,0x00B2,0x00B3,0x00B9 \
  -r 0x0233 \
  -r 0x03A3,0x03B8,0x03C0,0x03C3 \
  -r 0x2081-0x2084 \
  -r 0x221A -r 0x25B6 -r 0x2191,0x2193 -r 0x2260,0x2264,0x2265 \
  -r 0xE000,0xE001 \
  --size 24 --format lvgl --bpp 4 -o App/Fonts/jetbrains_mono_24.c --no-compress

lv_font_conv --font App/Fonts/JetBrainsMono-Regular-Custom.ttf \
  -r 0x20-0x7E \
  -r 0x00B0,0x00B2,0x00B3,0x00B9 \
  -r 0x0233 \
  -r 0x03A3,0x03B8,0x03C0,0x03C3 \
  -r 0x2081-0x2084 \
  -r 0x221A -r 0x25B6 -r 0x2191,0x2193 -r 0x2260,0x2264,0x2265 \
  -r 0xE000,0xE001 \
  --size 20 --format lvgl --bpp 4 -o App/Fonts/jetbrains_mono_20.c --no-compress
```

Current Unicode ranges: ASCII (0x20–0x7E), °²³¹, ȳ (U+0233), Σθπσ (Greek), ₁₂₃₄ (U+2081–2084), √ ▶ ↑↓, ≠≤≥, U+E000 x̄ / U+E001 ⁻¹ (PUA glyphs).

**Not in custom TTF** (requires further font editing before use): ᵀ U+1D40 (superscript T), ⁻ U+207B (superscript minus alone), ₜ U+209C (subscript t).

---

## Input Modes

`CalcMode_t` tracks the current input state:

| Mode                       | Description                                             |
|----------------------------|---------------------------------------------------------|
| `MODE_NORMAL`              | Standard expression entry                               |
| `MODE_2ND`                 | 2nd function layer — one-shot, reverts after next key   |
| `MODE_ALPHA`               | Alpha character layer — one-shot, reverts after next key|
| `MODE_ALPHA_LOCK`          | Alpha stays active (entered via 2nd+ALPHA)              |
| `MODE_GRAPH_YEQ`           | Y= equation editor (includes enable/disable toggles)    |
| `MODE_GRAPH_RANGE`         | RANGE field editor                                      |
| `MODE_GRAPH_ZOOM`          | ZOOM preset menu                                        |
| `MODE_GRAPH_TRACE`         | Trace cursor active on graph                            |
| `MODE_GRAPH_ZBOX`          | ZBox rubber-band zoom selection                         |
| `MODE_GRAPH_PARAM_YEQ`     | Parametric equation editor (X₁t/Y₁t … X₃t/Y₃t rows)   |
| `MODE_MODE_SCREEN`         | MODE settings screen                                    |
| `MODE_MATH_MENU`           | MATH/NUM/HYP/PRB function menu                          |
| `MODE_GRAPH_ZOOM_FACTORS`  | ZOOM FACTORS sub-screen (XFact/YFact editing)           |
| `MODE_TEST_MENU`           | TEST comparison-operator menu                           |
| `MODE_MATRIX_MENU`         | MATRIX/EDIT tab menu                                    |
| `MODE_MATRIX_EDIT`         | Matrix cell editor ([A]/[B]/[C])                        |
| `MODE_PRGM_MENU`           | PRGM EXEC/EDIT/ERASE tab selection                      |
| `MODE_PRGM_EDITOR`         | Program line editor                                     |
| `MODE_PRGM_CTL_MENU`       | PRGM CTL sub-menu (If, For, While…)                     |
| `MODE_PRGM_IO_MENU`        | PRGM I/O sub-menu (Disp, Input…)                        |
| `MODE_PRGM_EXEC_MENU`      | PRGM EXEC sub-menu (subroutine slot picker from editor) |
| `MODE_PRGM_RUNNING`        | Program execution in progress                           |
| `MODE_PRGM_NEW_NAME`       | Name-entry dialog for new program                       |
| `MODE_STAT_MENU`           | STAT CALC/DRAW/DATA tab menu                            |
| `MODE_STAT_EDIT`           | STAT DATA list editor (x,y pair entry)                  |
| `MODE_STAT_RESULTS`        | STAT calculation results readout                        |
| `MODE_DRAW_MENU`           | DRAW 7-item menu (`2nd+PRGM`): ClrDraw, Line(, PT-On/Off/Chg(, DrawF, Shade( |
| `MODE_GRAPH_DRAW_CURSOR`   | Interactive cursor-pick for on-graph DRAW (Line(, PT-On/Off/Chg() — two ENTERs for Line(, one per point for PT ops |
| `MODE_VARS_MENU`           | VARS 5-tab menu (XY/Σ/LR/DIM/RNG) — inserts current variable value           |

Pressing 2nd or ALPHA a second time cancels the modifier (toggle). `STO→`
inserts `->` and enters ALPHA mode for one key, so the destination variable can
be typed without pressing ALPHA (guidebook p. 1-20). ENTER then runs the store:
`calc_store.c` evaluates the value and stores it (A–Z, θ, `[A]`, `[A](r,c)`,
`{x}(n)`); programs run their store lines through the same function.

### Dispatch_Token handler order

`Dispatch_Token()` in `calculator_core.c` processes tokens in this fixed order — earlier handlers return before the main switch fires:

1. `TOKEN_ON` — always fires first; saves state, handles power-down
2. `TOKEN_MODE` — always fires second; hides everything, opens MODE screen
3. `MODE_GRAPH_YEQ`
4. `MODE_GRAPH_RANGE`
5. `MODE_GRAPH_ZOOM`
6. `MODE_GRAPH_ZOOM_FACTORS`
7. `MODE_GRAPH_ZBOX`
8. `MODE_GRAPH_TRACE` — exits trace then **falls through** to main switch
9. `MODE_MODE_SCREEN`
10. `MODE_MATH_MENU`
11. `MODE_TEST_MENU`
12. `MODE_MATRIX_MENU`
13. `MODE_MATRIX_EDIT`
14. `MODE_PRGM_MENU` / `MODE_PRGM_EDITOR` / `MODE_PRGM_CTL_MENU` / `MODE_PRGM_IO_MENU` / `MODE_PRGM_EXEC_MENU` / `MODE_PRGM_RUNNING` / `MODE_PRGM_NEW_NAME`
15. `MODE_STAT_MENU` / `MODE_STAT_EDIT` / `MODE_STAT_RESULTS`
16. `MODE_DRAW_MENU`
17. `MODE_VARS_MENU`
18. Main switch (`MODE_NORMAL`)

Navigation helpers (all static in `calculator_core.c`):

- `Ui_HideAllScreens()` — hides all overlays and graph canvas; must be called inside `Platform_LvglLock()`
- `Ui_NavTo(target)` — single entry point for all graph screen transitions; acquires lock internally
- `Ui_MenuOpen(token, return_to)` — opens MATH/TEST/MATRIX with correct return mode
- `Ui_MenuClose(token)` — closes a menu, restores the calling screen, returns the restored mode

### Modifier key behaviour

- Pressing 2ND or ALPHA a second time cancels the mode (toggle)
- `TOKEN_A_LOCK` (2nd+ALPHA) enters `MODE_ALPHA_LOCK` — stays active until ALPHA is pressed again
- `TOKEN_STO` inserts `->` and enters `MODE_ALPHA`, so the next keypress uses the `key.alpha` layer
- Mode state is shown entirely through the block cursor — no status bar:
  - Normal: blinking light-grey block, no inner character
  - 2nd: steady amber block, `^` inside
  - ALPHA / A-LOCK / STO pending: steady green block, `A` inside
- `ui_lbl_modifier` is an invisible LVGL label that holds the current modifier text/colour; `Ui_UpdateStatusBar()` mirrors it to `ui_lbl_yeq_modifier` and `ui_lbl_range_modifier` on graph screens

### Cursor implementation

`cursor_update(row_label, char_pos)` in `calculator_core.c`:

- Uses `lv_label_get_letter_pos()` to find the pixel X of the insertion point
- Positions `cursor_box` over that point; sets background colour and `cursor_inner` label based on mode
- LVGL timer `cursor_timer_cb` fires every `CURSOR_BLINK_MS` (530 ms)
- Default: overwrite mode (`insert_mode = false`); INS key toggles; insert mode shifts characters right

### Auto-ANS insertion

When the expression buffer is empty and a binary operator is pressed, `expr_prepend_ans_if_empty()` prepends `"ANS"` before the operator. Triggers on: `TOKEN_ADD`, `TOKEN_SUB`, `TOKEN_MULT`, `TOKEN_DIV`, `TOKEN_POWER`, `TOKEN_SQUARE`, `TOKEN_X_INV`.

---

## Math Engine

The calculator uses a three-stage expression evaluator:

```
Expression string → Tokenizer → Shunting-yard → RPN Evaluator → Result
```

### Expression Pipeline Walkthrough

Functions are typed the TI-81 way, without a parenthesis: the SIN key inserts
`sin `, so the guidebook's `sin 45` and `√5` are what the user sees and what
the engine reads. Consider `"2+sin 3^2"` (Radian mode).

#### Stage 1: Tokenizer
`tokenize()` scans the UTF-8 string into `MathToken_t`s; `implicit_mul_pass()`
then inserts implied multiplication between adjacent factors (`2π`, `3log 4`,
`2(1+2)`).

`2+sin 3^2` → `NUMBER 2`, `ADD`, `FUNC_SIN`, `NUMBER 3`, `POW`, `NUMBER 2`.

#### Stage 2: Shunting-yard
`shunting_yard()` converts infix to RPN using the TI-81 order of evaluation
(guidebook p. 1-8), highest first:

| Priority | Operators |
|---|---|
| — | postfix `x²` `x⁻¹` `!` `°` `r` `T`: applied at once to the value before them |
| 7 | `^` (right to left) |
| 6 | implied multiplication before a number, variable or matrix: `2π`, `4B` |
| 5 | prefix functions and negation: `sin`, `√`, `log`, `abs`, `det`, `-` (right to left) |
| 4 | other implied multiplication: `3log 4`, `2(1+2)` |
| 3 | `nPr` `nCr` |
| 2 | `*` `/` |
| 1 | `+` `-` |
| 0 | `=` `≠` `>` `≥` `<` `≤` |

A prefix function is pushed like negation, so `sin 3^2` is `sin(9)`: `^` binds
tighter. Parentheses after a prefix function only group (`sin (3)^2` is also
`sin 9`). Functions whose `(` is part of their name and take an argument list
(`round(`, `R>P(`, `nDeriv(`, `rowSwap(`…) are popped when their `)` closes.
Unclosed parentheses close at the end (guidebook p. 1-9).

| Input | Operator stack | Output |
| :--- | :--- | :--- |
| `2` | `[]` | `2` |
| `+` | `[+]` | `2` |
| `sin` | `[+, sin]` | `2` |
| `3` | `[+, sin]` | `2 3` |
| `^` | `[+, sin, ^]` | `2 3` (sin binds looser than ^: stays) |
| `2` | `[+, sin, ^]` | `2 3 2` |
| *end* | `[]` | **`2 3 2 ^ sin +`** |

#### Stage 3: RPN evaluator
`CalcEval_Rpn()` (calc_eval.c) runs the postfix list on a value stack: `3 2 ^` → 9,
`sin` → .4121184852, `+` → 2.412118485. After every step the result is range
checked: ≥ 1E100 is ERROR 01, below 1E-99 becomes 0, NaN is ERROR 04. `sin`,
`cos` and `tan` are exact at multiples of 90° (`sin π` is 0, `tan 90°` is
ERROR 04), and a root of a negative number is ERROR 03.

### Supported Functions

| Category      | Functions                                                              |
|---------------|------------------------------------------------------------------------|
| Arithmetic    | `+` `-` `*` `/` `^` `x²` `x⁻¹` unary `-`                             |
| Trig          | `sin` `cos` `tan` `sin⁻¹` `cos⁻¹` `tan⁻¹`                            |
| Hyperbolic    | `sinh` `cosh` `tanh` `asinh` `acosh` `atanh`                          |
| Logarithmic   | `ln` `log`                                                             |
| NUM tab       | `round(` `iPart` `fPart` `int(`                                        |
| Other         | `√(` `abs(`                                                            |
| Constants     | `ANS`, `π`, `e`                                                        |
| Variables     | `A`–`Z` (stored via STO→), `X` (graph variable)                       |
| Comparison    | `=` `≠` `>` `≥` `<` `≤` (return 1 or 0)                              |

Auto-ANS: pressing a binary operator with an empty expression prepends `ANS`
automatically, matching TI-81 behaviour.

### Error Handling

| Error               | Display message        |
|---------------------|------------------------|
| Division by zero    | `Division by zero`     |
| Domain error        | `Domain error: <func>` |
| Syntax error        | `Syntax error`         |
| Mismatched parens   | `Syntax error`         |
| Stack overflow      | `Stack overflow`       |

### Adding New Functions

Each new function requires four small additions:

1. `keypad_map.h` — add `TOKEN_XXX` to the `Token_t` enum
2. `keypad_map.c` — map the token to a physical key in `TI81_LookupTable`
3. `key_text.c` — the text the key inserts (TI-81 style, no `(`: `"sin "`, `"√"`)
4. `calc_parse.c` — the name in `k_functions[]`; `calc_eval.c` — the computation in `eval_unary_func()`; a test in `test_calc_engine.c` and, if the guidebook has an example, a line in `test_guidebook.c`

The shunting-yard algorithm never needs to change.

### Public API

The engine keeps no state. Every call takes a `CalcContext_t`: the
variables, matrices, ANS and MODE settings, and where to find the Y= and
stat data. The firmware has one, `CalcState_Get()` (`calc_state.c`); a test
can make its own with `CalcContext_Init()`.

```c
CalcResult_t Calc_Evaluate  (CalcContext_t *ctx, const char *expr);
CalcResult_t Calc_EvaluateAt(CalcContext_t *ctx, const char *expr, double x);
CalcError_t  Calc_Parse     (const CalcContext_t *ctx, const char *expr, bool param_mode, ParsedExpr_t *out);
CalcResult_t Calc_Eval      (CalcContext_t *ctx, const ParsedExpr_t *p, double x, double t);
void         Calc_FormatResult(const CalcContext_t *ctx, double value, char *buf, uint8_t len);
```

`Calc_Parse` + `Calc_Eval` is for an expression evaluated many times (a
graph: parse once, evaluate 240 columns). Variables are read at parse time;
X and, in parametric mode, T stay placeholders.

### Variables

- **A–Z, θ** — `ctx->vars[]`, A–Z by `letter - 'A'`, θ at `CALC_VAR_THETA`. Evaluation writes R, θ (R>P) and X, Y (P>R).
- **X** — `Calc_Evaluate` uses the stored X; `Calc_EvaluateAt` and `Calc_Eval` take it as an argument.
- **ANS** — `ctx->ans`, or a matrix index when `ctx->ans_is_matrix` (then `ANS` tokenizes as a matrix, so `det ANS` chains after a matrix result). The engine never sets ANS: the caller decides (`CalcState_SetAnsValue` / `CalcState_SetAnsMatrix`).
- **Matrices** — `ctx->matrices[]`: [A] [B] [C], and [3] for the last matrix result.

### Number formatting

Numbers are `double` (about 15–16 significant digits). `Calc_FormatResult` follows guidebook p. 1-15: up to 10 significant digits, no leading zero before a fraction (`.5`), and Normal mode switches to scientific for that one result when more than 10 digits are needed before the point or |x| < .001. It avoids `%g` (unreliable on newlib-nano) and works from `%.9e` / `%.*f` with manual trailing-zero trimming.

**Range:** any intermediate result with |x| ≥ 1E100 is ERROR 01 (never `inf`); |x| < 1E-99 becomes 0 (guidebook B-3).

### Tokenizer special case

`-` immediately after `^` followed by a digit is folded into a negative number literal to prevent shunting-yard from treating it as binary subtraction. `-3^2` still evaluates as `-(3^2) = -9`.

---

## Graphing

Pressing GRAPH plots all active Y= equations over the current RANGE window.

### State

```c
GraphState_t graph_state;   // defined in calculator_core.c, extern in app_common.h

typedef struct {
    char  equations[GRAPH_NUM_EQ][64];
    bool  enabled[GRAPH_NUM_EQ];          // true if equation is plotted
    double x_min, x_max, y_min, y_max;
    double x_scl, y_scl;
    double x_res;     // render step (1 = every pixel column, integer 1–8)
    bool  active;
    bool  grid_on;   // true when grid dots enabled (MODE row 7)
    /* Parametric mode (MODE row 4 = Param) */
    char  param_x[GRAPH_NUM_PARAM][64];   // X(t) expressions for 3 pairs
    char  param_y[GRAPH_NUM_PARAM][64];   // Y(t) expressions for 3 pairs
    bool  param_enabled[GRAPH_NUM_PARAM]; // true if pair is plotted
    double t_min, t_max, t_step;           // T range (default 0, 2π, π/24)
    bool  param_mode;                     // true when MODE row 4 = Param
} GraphState_t;
```

### LVGL screen objects (all children of `lv_scr_act()`, hidden at startup)

- `ui_graph_yeq_screen` — Y= equation editor
- `ui_graph_range_screen` — RANGE value editor
- `ui_graph_zoom_screen` — ZOOM preset menu
- `graph_screen` (in `graph.c`) — full-height canvas (320×240) + split X=/Y= readout labels

### Free navigation

Any of these keys works from any graph screen:

```
Y=    → MODE_GRAPH_YEQ,   show ui_graph_yeq_screen
RANGE → MODE_GRAPH_RANGE, show ui_graph_range_screen
ZOOM  → MODE_GRAPH_ZOOM,  show ui_graph_zoom_screen
GRAPH → Graph_SetVisible(true), Graph_Render()
TRACE → MODE_GRAPH_TRACE, Graph_DrawTrace() at midpoint
CLEAR → clears active content (eq/field), or exits to calculator if nothing to clear
```

### Y= editor cursor

`yeq_cursor_pos` (uint8_t in `calculator_core.c`) is a **byte offset** (not glyph index) into the selected equation. UTF-8 multi-byte sequences (e.g. √ U+221A) are handled by `utf8_char_size()` / `utf8_byte_to_glyph()`. Reset to end-of-equation when switching rows (UP/DOWN) or opening Y= from the main screen.

### Graph screens

| Key    | Screen / action                                                    |
|--------|--------------------------------------------------------------------|
| Y=     | Equation editor — up to four equations Y1–Y4; toggle with ENTER on = |
| RANGE  | Window settings: Xmin, Xmax, Xscl, Ymin, Ymax, Yscl, Xres        |
| ZOOM   | Preset menu (see below)                                            |
| GRAPH  | Renders all active equations onto the graph canvas                 |
| TRACE  | Moves a crosshair along the curve; LEFT/RIGHT step one pixel       |

### ZOOM presets

| Key | Preset       | Window                          |
|-----|--------------|-------------------------------- |
| 1   | Box          | Rubber-band selection on graph  |
| 2   | Zoom In      | Zoom in by Set Factors amount   |
| 3   | Zoom Out     | Zoom out by Set Factors amount  |
| 4   | Set Factors  | Configure Zoom In/Out scale     |
| 5   | Square       | Corrects pixel aspect ratio     |
| 6   | Standard     | ±10 on both axes                |
| 7   | Trig         | ±2π / ±4                        |
| 8   | Integer      | 1 pixel = 1 unit                |

**Box (ZBox):** a yellow crosshair appears on the graph. Press ENTER to set the
first corner, move with arrow keys, press ENTER again to zoom to the selected
rectangle. CLEAR exits ZBox.

**Set Factors:** opens a sub-screen with two editable fields (XFact/YFact,
default 4.0). UP/DOWN move between fields; number keys and DEL edit the value;
ENTER commits and exits.

### CLEAR behaviour in graph screens

| Screen        | CLEAR with content        | CLEAR with no content   |
|---------------|---------------------------|-------------------------|
| Y= editor     | Clears current equation   | —                       |
| RANGE editor  | Clears current field edit | Exits to calculator     |
| Graph canvas  | —                         | Exits to calculator     |
| TRACE         | (exits trace first, then) | Exits to calculator     |
| ZBox          | —                         | Exits to calculator     |

### RANGE editor

`range_field_selected` (0=Xmin … 6=Xres), `range_field_buf[16]`, `range_field_len`. Fields commit on UP/DOWN/ENTER. CLEAR clears an in-progress edit; if already empty, exits to the calculator. ZOOM from RANGE navigates to the ZOOM menu — does not reset to ZStandard.

### ZOOM FACTORS sub-screen

Two fields: `XFact=` and `YFact=` (defaults 4.0). State: `zoom_x_fact`, `zoom_y_fact`, `zoom_factors_field` (0/1), `zoom_factors_buf[16]`. UP/DOWN move between fields; digit keys and DEL edit the value; ENTER commits and returns to the ZOOM menu.

### Renderer

`Graph_Render(bool angle_degrees)` in `graph.c`:

1. Clears canvas to black
2. Draws grid dots if `graph_state.grid_on` at every (x_scl, y_scl) intersection
3. Draws axes (grey lines at x=0, y=0 if in window)
4. Draws tick marks at x_scl, y_scl intervals
5. Per `x_res` pixel columns: maps to x_math → `Calc_Eval` (parsed once per render) → y_px; linearly interpolates between sampled points to fill gaps when `x_res > 1`

### Trace mode

`Graph_DrawTrace()` in `graph.c`: memcpy `graph_buf_clean` → `graph_buf` if `graph_clean_valid` (fast path); otherwise calls `Graph_Render` to populate the cache. Draws a green crosshair ±5 px at the cursor; updates `graph_lbl_x` (X=) and `graph_lbl_y` (Y=). `graph_clean_valid` is invalidated by `Graph_SetVisible(false)`.

### ZBox mode

`Graph_DrawZBox()` in `graph.c`: restores the clean frame, draws a yellow crosshair, and a white rectangle once the first corner is set. ENTER sets the first corner or commits the zoom; ZOOM cancels and stays on the graph canvas; CLEAR exits to the calculator.

---

## Build Configuration — Read Before Building

Several settings are not obvious and some are reset by STM32CubeMX when
regenerating code. Check these every time you regenerate:

### 1. FreeRTOS heap size — `FreeRTOSConfig.h`
CubeMX resets this to 32KB which is insufficient for three tasks.
```c
#define configTOTAL_HEAP_SIZE    ((size_t)(65536))
```

### 2. FreeRTOS stack sizes
CubeMX resets task stack sizes. Required values:

`main.c` (defaultTask — generated, outside USER CODE):
```c
osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 4096 * 2);
```
`App/Src/app_init.c` — `App_RTOS_Init()` (keypad and calc tasks — application code, not reset by CubeMX):
```c
osThreadDef(keypadTask, StartKeypadTask, osPriorityNormal, 0, 1024 * 2);
osThreadDef(calcCore,   StartCalcCoreTask, osPriorityNormal, 0, 1024 * 2);
```

### 3. LVGL OS integration — `App/Display/lv_conf.h`
Must be `LV_OS_NONE`. Setting this to `LV_OS_FREERTOS` causes LVGL to
attempt creating its own internal task which fails silently and breaks
the render pipeline.
```c
#define LV_USE_OS   LV_OS_NONE
```

### 4. BSP pixel format fix — `stm32f429i_discovery_lcd.c`
The BSP hardcodes ARGB8888 in `BSP_LCD_LayerDefaultInit()`. Change it
to RGB565 to match the LTDC and LVGL configuration:
```c
/* In BSP_LCD_LayerDefaultInit(): */
LTDC_PIXEL_FORMAT_RGB565   /* was LTDC_PIXEL_FORMAT_ARGB8888 */
```

### 5. Pixel clock — CubeMX Clock Configuration
Set via PLLSAI. The recommended setting for comfortable rendering:
```
PLLSAIN = 176
PLLSAIR = 4
PLLSAIDivR = 8
→ 5.5 MHz pixel clock
```
Below ~6 MHz produces visible diagonal motion artifacts on mid-range
background colours. Above ~20 MHz exceeds the ILI9341 specification.

### 6. Float printf — `CMakeLists.txt`
`--specs=nano.specs` disables `%f`/`%g`/`%e` in `snprintf` by default.
The linker flags include `-u _printf_float` to re-enable it:
```cmake
set(CMAKE_EXE_LINKER_FLAGS "... --specs=nano.specs -u _printf_float")
```

### 7. App-managed peripherals (no CubeMX configuration needed)

The peripherals below are initialised entirely in App code. Do not add them to the `.ioc` — CubeMX will generate conflicting GPIO init code.

| Concern | Where |
|---|---|
| Keypad A-line GPIO (PE2–PE5, PB3, PB4, PB7) | `Keypad_GPIO_Init()` in `keypad.c` |
| Keypad B-line GPIO (PA5, PC3, PC8, PC11, PD7, PG2, PG3, PG9) | `Keypad_GPIO_Init()` in `keypad.c` |
| ON button EXTI (PE6) | `on_button_init()` in `app_init.c` |
| LTDC framebuffer address (0xD0000000) | `BSP_LCD_LayerDefaultInit()` in `App_DefaultTask_Run()` |
| FreeRTOS heap size, stack overflow check, mutex/semaphore APIs | USER CODE overrides in `FreeRTOSConfig.h` |

---

## Building

**Requirements:**
- STM32CubeMX (to generate vendor library sources)
- arm-none-eabi-gcc
- CMake 3.22+
- OpenOCD for flashing

First-time CubeMX setup (generating vendor sources, FreeRTOS hooks, and App integration steps) is documented in [docs/GETTING_STARTED.md](GETTING_STARTED.md) section 5. After generating, re-apply the manual changes in [Build Configuration](#build-configuration--read-before-building) — CubeMX resets them.

### Step 1 — Build

The project includes a `CMakePresets.json` that configures the ARM toolchain automatically.

**VSCode (recommended):** Use the CMake build button — the stm32-cube-clangd extension handles the toolchain.

**Command line** (ARM toolchain must be on PATH):
```bash
export PATH="$HOME/Library/Application Support/stm32cube/bundles/gnu-tools-for-stm32/14.3.1+st.2/bin:$PATH"
cmake --preset Debug
cmake --build build/Debug
```

### Step 2 — Flash

```bash
openocd \
  -f /opt/homebrew/Cellar/open-ocd/0.12.0_1/share/openocd/scripts/board/stm32f429disc1.cfg \
  -c "program build/Debug/STM32F429-TI81-Calculator.elf verify reset exit"
```

---

## Memory Layout

```
RAM:     192 KB @ 0x20000000   (~47% used — LVGL heap moved to SDRAM, Session 18)
CCMRAM:   64 KB @ 0x10000000   (~59% used: prgm_store 19 KB + prgm_flash_buf 19 KB + RamFunc code)
FLASH:     2 MB @ 0x08000000   (~38% used)
SDRAM:    64 MB @ 0xD0000000   (external, IS42S16400J; linker SDRAM region defined from 0xD0070800)
```

SDRAM layout:
```
0xD0000000  LCD framebuffer     320×240×2 = 153,600 bytes  (fixed pointer, app_init.c)
0xD0025800  PLATFORM_FRAME_PLOT  320×240×2 = 153,600 bytes  (platform_f429.c; graph.c's graph_buf)
0xD004B000  PLATFORM_FRAME_CLEAN 320×240×2 = 153,600 bytes  (platform_f429.c; graph.c's trace cache)
0xD0070800  .sdram section      128 KB — LVGL heap pool (work_mem_int, NOLOAD, linker-placed)
0xD0090800  PLATFORM_FRAME_DRAW  320×240×2 = 153,600 bytes  (platform_f429.c; graph_draw.c's DRAW layer)
0xD00B6000  free SDRAM          ~63 MB remaining
```

FLASH sector map (STM32F429ZIT6, 2 MB dual-bank):

| Sector | Address      | Size        | Contents                                   |
|--------|--------------|-------------|--------------------------------------------|
| 0–3    | 0x08000000   | 16 KB each  | Firmware                                   |
| 4      | 0x08010000   | 64 KB       | Firmware                                   |
| 5–9    | 0x08020000   | 128 KB each | Firmware                                   |
| **10** | **0x080C0000** | **128 KB** | **Calculator state (`PersistBlock_t`, 2060 B, v6)** |
| **11** | **0x080E0000** | **128 KB** | **Program storage (37 slots)**             |

> [!CAUTION]
> **FLASH_SECTOR_7 is at 0x08060000 — inside the firmware image for a ~684 KB build.**
> Using the wrong sector number for user data will erase firmware and put the board into
> a HardFault boot loop. Always use sector 10 (0x080C0000) for calculator state and
> sector 11 (0x080E0000) for programs. The authoritative definitions are in
> `App/Inc/persist.h` and `App/Inc/prgm_exec.h`.

---

## State Ownership

This section records which module owns each major shared global, what conditions
must be met before mutating it, and which modules have read access.

### graph_state (`GraphState_t`)

**Defined in:** `calculator_core.c`  
**Exported via:** `app_common.h` (full struct declaration) and `calc_internal.h` (same extern, for the UI super-module)  
**Mutation rule:** All mutations must happen under `Platform_LvglLock()` because they are immediately followed by LVGL display updates in the same critical section.

| Field group | Writers | Readers |
|---|---|---|
| `equations[]` / `enabled[]` | `graph_ui.c` (Y= editor), `ui_param_yeq.c` (parametric editor), `ui_yvars.c` (ON/OFF actions) | `graph.c` (render), `persist.c` (save/load) |
| `x_min/x_max/y_min/y_max` | `graph_ui_range.c` (RANGE editor), `graph_ui.c` (ZOOM preset actions), `graph.c` (ZBox commit) | `graph.c` (render), `persist.c` (save/load) |
| `t_min/t_max/t_step` | `graph_ui_range.c` (parametric RANGE editor) | `graph.c` (parametric render) |
| `param_mode` | `ui_mode.c` (MODE screen row 4) | All graph modules — branches function vs. parametric behaviour |
| `grid_on` | `ui_mode.c` (MODE screen row 7) | `graph.c` |
| `active` | `graph_ui.c` (GRAPH key handler) | `calculator_core.c`, `graph.c` |

Adding a new graph field: update this table and the ownership comment block in `app_common.h` immediately above the `GraphState_t` definition.

### CalcContext_t (variables, matrices, ANS, MODE)

**Defined in:** `calc_state.c`, the firmware's one instance, `CalcState_Get()`
**Mutation rule:** all reads and writes are on `CalcCoreTask` (key handlers, the program interpreter, graph rendering, persist), so there is no concurrent access and no lock. The engine itself writes only R, θ, X, Y (R>P, P>R) and `matrices[3]`.

| Field | Writers | Readers |
|---|---|---|
| `vars[]` | `calc_store.c` (STO, home screen and programs), `calc_stat.c` (regression results), `prgm_exec.c` (IS>, DS<, STO in programs), `graph.c` (trace cursor), `persist.c` (load) | engine, `ui_vars.c`, `persist.c` |
| `matrices[]` | `ui_matrix.c` (editor), engine (`[3]`), `persist.c` | engine, `ui_matrix.c`, `persist.c` |
| `ans`, `ans_is_matrix` | `ui_main_display.c`, `prgm_exec.c`, `persist.c` | engine |
| `degrees`, `decimal_mode`, `notation` | `ui_mode.c` (MODE), `prgm_exec.c` (mode commands), `persist.c` | engine, display |
| `y_equations`, `stat_*` | `mode_dispatcher.c` at start-up | engine (Y₁–Y₄, {x}(n), {y}(n)) |

### stat_data (`StatData_t`)

**Defined in:** `ui_stat.c`  
**Exported via:** `app_common.h` (extern declaration)  
**Mutation rule:** Written only from `ui_stat.c` (DATA list editor and Clear operation). Read by `calc_stat.c` (computation), `graph.c` (STAT plot renderers), and `persist.c` (save/load). All writes are on `CalcCoreTask` — no concurrent mutation.

---

## Persist Layout

> **Status: Sub-struct layout implemented in PERSIST_VERSION 9 (2026-05-05).  See
> `App/Inc/persist.h` for the authoritative struct definitions.**

### Version history

| Version | Size   | Key change |
|---|---|---|
| 1–4 | ≤864 B | Initial flat layout — variables, RANGE, equations |
| 5   | 1264 B | Parametric fields added |
| 6   | 2060 B | STAT data list (99 points) |
| 7   | —      | Reserved (no layout change) |
| 8   | 2472 B | STAT_MAX_POINTS raised 99→150 |
| 9   | 2488 B | Sub-struct layout adopted (GraphPersist_t / StatPersist_t / MatrixPersist_t / PrgmPersist_t / ModePersist_t) plus per-section version fields |

### Current layout (PERSIST_VERSION 9, 2488 B)

`PersistBlock_t` uses five typed sub-structs plus per-section version fields:

```
Header (16 B): magic, version, graph_ver, stat_ver, matrix_ver, prgm_ver, mode_ver
GraphPersist_t  graph   (696 B)  — zoom facts, Y= equations, RANGE, parametric, T range
StatPersist_t   stat   (1204 B)  — x/y data lists and list length
MatrixPersist_t matrix  (440 B)  — dims and cell data for [A][B][C]
PrgmPersist_t   prgm      (4 B)  — reserved (programs live in prgm_exec.c FLASH sector)
ModePersist_t   mode     (12 B)  — mode_committed[8], grid_on
Top-level      (116 B)           — calc_variables[27], ans, checksum
```

### Migration behaviour

`Persist_Load()` validates `magic`, `version`, and XOR checksum.  A version mismatch discards the
block and uses defaults.  Per-section versions (`graph_ver`, `stat_ver`, etc.) are available for
**future** independent migration paths:

```c
// Future pattern — add per-section migration functions when a sub-struct gains new fields
if (block.graph_ver < GRAPH_PERSIST_VERSION) { migrate_graph(&block); }
if (block.stat_ver  < STAT_PERSIST_VERSION)  { migrate_stat(&block);  }
```

A firmware bump that only adds a STAT field increments `stat_ver` (and the global `version`) but
leaves the graph migration path untouched.  This pattern avoids the old monolithic switch where a
STAT change forced re-migration of graph fields.

### v8 → v9 migration note

The v8 flat layout is structurally incompatible with the v9 sub-struct layout.  On first boot after
flashing v9 firmware, a v8 FLASH block fails the `version` check and is discarded — the calculator
starts with factory defaults.  No data-preserving migration was implemented for this one-time
structural transition; the sub-section migration infrastructure is for future incremental bumps.

---

## Known Limitations

- Background colours with mixed RGB565 bit patterns show a faint diagonal
  motion artifact at certain pixel clock frequencies due to the LTDC RGB
  interface. Fully saturated colours are not affected. This is a characteristic
  of the RGB interface on this display and will not be present on the target
  8080 parallel interface hardware.

- The software rotation in `disp_flush` is pixel-by-pixel and CPU intensive.
  A DMA2D accelerated solution would improve performance on a more demanding UI.

- The math engine uses binary `double`; the TI-81 used BCD with 13 digits. Display
  rounding to 10 digits hides the difference in almost every case (`.1+.2` shows `.3`),
  and comparisons round both sides to 13 digits, so `.1+.2=.3` is true.
