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
    app_init.c                  RTOS objects and tasks (CMSIS-RTOS v2), LVGL init, render loop, the off stand-in
    calculator_core.c           Calculator UI, token processing, expression building
    calc_engine.c               The maths engine's entry points (Calc_Parse/Eval/Evaluate); no state of its own
    calc_parse.c                Engine stage 1: string -> postfix (tokenizer, implied multiplication, shunting-yard)
    calc_eval.c                 Engine stage 2: postfix -> result (RPN stack, range and domain rules)
    calc_matrix.c               Matrix arithmetic (det, inverse, row operations)
    calc_format.c               Results and error names as the TI-81 shows them
    calc_state.c                The calculator's one CalcContext_t (variables, matrices, ANS, MODE)
    calc_store.c                Store instructions "value→dest" (STO), for the home screen and programs
    crc32.c                     CRC-32 for saved data
    platform_h743.c             platform.h for the main board (STM32H743): FreeRTOS queue and mutex, graph frames in AXI and D2 SRAM; saved data on the W25Q128 (App/HW/Storage)
    calc_history.c              History ring buffer — s_history[], CalcHistory_Commit/ClearScreen/RecallUp/Down/Get* (no LVGL; CalcHistory_UpdateDisplay defined in calculator_core.c)
    expr_util.c                 UTF-8 helpers for expression text (character size, byte → glyph)
    line_edit.c                 The shared line editor every screen types into: LineEdit_t (a view over the caller's text) and LineEdit_HandleKey (typing, INS, DEL at the cursor, CLEAR, LEFT/RIGHT; a function name is one symbol)
    graph.c                     Graph canvas, axes, tick marks, curve renderer, STAT plot renderers, Graph_HandleKey() graph-mode key dispatcher
    graph_draw.c                DRAW: Line, points, DrawF, Shade drawn into the graph image (PLATFORM_FRAME_IMAGE); Graph_PlotFunction, the one function plotter (Y=, DrawF, Shade)
    graph_raster.c              Every dot of the graph: clipped pixel, line, + mark, box, fill, and the pen that joins a curve's samples (Connected/Dot)
    graph_ui.c                  Graph screen UI and handlers (Y=, TRACE, ZBox)
    graph_ui_cursor.c           Trace and free-cursor mode state machines for the graph canvas (extracted from graph_ui.c)
    graph_ui_range.c            RANGE field editor and ZOOM FACTORS editor screens (extracted from graph_ui.c)
    ui_graph_zoom.c             ZOOM menu screen — state, display, preset executor, and token handler (extracted from graph_ui.c)
    mode_dispatcher.c           Dispatch_Token() routing table (k_route_table[]) and the FreeRTOS calculator core task
    ui_main_display.c           Main screen LVGL layout, cursor rendering, and history display (extracted from calculator_core.c)
    ui_cursor.c                 UICursor_t — shared blink-timer cursor lifecycle for UI modules
    persist.c                   Calculator state save/load through platform.h (PLATFORM_STORE_STATE)
    prgm_exec.c                 Program storage (PLATFORM_STORE_PROGRAMS) and execution engine
    expr_editor.c               Home-screen line — owns the expression text and its LineEdit_t, cursor_visible, LVGL cursor objects (extracted from calculator_core.c)
    ui_input.c                  Normal-mode expression input handlers (extracted from calculator_core.c); STO inserts "→" and ALPHA
    key_text.c                  Text each key inserts into an editor (one table for every editor), and the list of symbols typed as a group (KeyText_TokenAt/Before)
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
    ui_vars.c                   VARS menu UI — 5-tab (XY/Σ/LR/DIM/RNG): copies a variable's name, or RegEQ's equation
    ui_yvars.c                  Y-VARS menu UI — 3-tab (Y/ON/OFF): copies a name or instruction; runs ON/OFF and "expr"→Yn
    ui_param_yeq.c              Parametric Y= editor screen (X₁t/Y₁t … X₃t/Y₃t; extracted module)
    ui_brightness.c             [2nd][UP]/[2nd][DOWN] screen brightness: level 0–9, the upper-right digit, saved in persist
    ui_battery.c                The low-battery warning: a small battery in the upper right while Platform_BatteryLow() says so
    ui_busy.c                   The busy indicator (p. 1-6): an upper-right box while it calculates, graphs or runs a program
    ui_reset.c                  RESET confirmation screen (2nd++) — memory usage display, 1:No / 2:Reset handler
    ui_error.c                  TI-81 error overlay screen — shows "ERROR nn type" title, 1:Goto Error / 2:Quit; Goto Error restores expression with cursor at fault offset
  Inc/
    app_init.h                  App_RTOS_Init(), App_DefaultTask_Run(), the RTOS handles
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
    expr_util.h                 UTF-8 helper API
    graph.h                     Graphing subsystem interface (Y= renderer, trace, ZBox, stat plots)
    graph_coord.h               Graph coordinate transforms — header-only static inline (graph_coord_math_x_to_px, math_y_to_px, px_to_math_x, px_to_math_y): a point goes to its nearest dot; shared by graph.c and graph_draw.c
    graph_draw.h                DRAW API (Graph_DrawPixel / GetPixel / DrawLine, Graph_DrawLineAt / DrawPointAt / TogglePointAt, Graph_DrawF, Graph_Shade) and Graph_PlotColumn / PlotFunction
    graph_raster.h              Drawing on a graph frame, clipped (GraphRaster_*, GraphPen_To); plain C, no LVGL
    graph_ui.h                  Graph screen UI interface (Y=, TRACE, ZBox; includes graph_ui_range.h and ui_param_yeq.h)
    graph_ui_cursor.h           Trace and free-cursor mode API (extracted from graph_ui.h)
    graph_ui_range.h            RANGE and ZOOM FACTORS screen API (screen pointers, nav entry points, handlers)
    ui_graph_zoom.h             ZOOM menu screen API (screen pointer, init, display-update, handler)
    mode_dispatcher.h           Dispatch_Token() and calculator core task declarations
    ui_main_display.h           Main screen layout, cursor rendering and history display API
    ui_cursor.h                 UICursor_t blink-timer cursor API
    persist.h                   Persistent storage API
    prgm_exec.h                 Program storage, persistence and execution API; PrgmOutput_t (the executor's only way to the UI), Prgm_SplitLines
    expr_editor.h               Expression editor module API (ExprEditor_HandleKey on the shared line editor, cursor_visible, ExprEditor_Insert/Delete/Clear/Left/Right/PrependAns/LoadStr/SetCursor, ExprEditor_CursorUpdate with STO synthesis)
    key_text.h                  KeyText_Insert(): token → inserted text; KeyText_TokenAt/Before(): symbols typed as a group
    line_edit.h                 Shared line editor API (LineEdit_t, LineEditOptions_t, LineEdit_HandleKey)
    ui_input.h                  Home-screen key handler (Input_HandleKey)
    ui_math_menu.h              MATH/TEST menu UI interface (screen pointers, open/close/handler protos)
    ui_matrix.h                 Matrix editor UI interface
    ui_mode.h                   MODE screen state and API (ModeScreenState_t, UiMode_Init, UiMode_HandleKey)
    ui_stat.h                   STAT menu UI interface (StatMenuState_t, handler protos)
    prgm_editor.h               Program line editor module API (PrgmEditor_Open, PrgmEditor_HandleToken, PrgmEditor_InsertStr, PrgmEditor_FlattenToStore, PrgmEditor_RefreshDisplay, PrgmEditor_CursorUpdate, PrgmEditor_MenuInsert, callback setters)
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
    ui_brightness.h             Brightness_Get/Set/HandleKey, BRIGHTNESS_DEFAULT
    ui_battery.h                Battery_Init
    ui_busy.h                   Busy_Show/Hide (nesting), drawn at once
    ui_reset.h                  RESET screen interface (Reset_MenuOpen, Reset_HideScreen, Reset_HandleKey)
    ui_error.h                  Error overlay interface (Error_Open, Error_HideScreen, Error_HandleKey)
    ui_shared.h                 Lightweight shared UI constants used by modules outside the calc super-module
    ui_palette.h                Named colour constants (COLOR_BLACK, COLOR_YELLOW, etc.)
  Fonts/
    JetBrainsMono-Regular.ttf        Source font (Apache 2.0)
    JetBrainsMono-Regular-Custom.ttf Source font with PUA glyphs U+E000 (x̄), U+E001 (⁻¹), U+E002–E00A (E, 1, 0, ³ for EE, 10^, ³√; n, a, b, r, ² for the statistics variables) and U+E00B (negation sign); required for font regeneration
    jetbrains_mono_24.c              LVGL bitmap font 24px (generated from Custom TTF)
    jetbrains_mono_20.c              LVGL bitmap font 20px (generated from Custom TTF)
  HW/                           Board drivers: a HAL wrapper plus the pure logic it uses (host-tested)
    Board/
      board_boot.c/h            Chip setup CubeMX leaves to firmware: RAM sections, D-cache, REV_ID, LSE, CRS; the restart into the ROM bootloader
      board_irq.c/h             EXTI9_5, shared by the charger's INT (PB5) and the panel's TE (PD6); the drivers' interrupt priority
      rev_policy.c/h            What the silicon revision changes (LSEDRV, CRS sync source); pure
    Display/
      backlight.c/h             AW9364 backlight on PD12: on after the first frame, level 0–9, off
      backlight_seq.c/h         The pulse-count sequence (≥ 4 edges, timed lows) and the level → edges table; pure
      lcd.c/h                   The panel over the FMC: reset, ID check, init, flush by MDMA from TE, Sleep In/Out
      lcd_logic.c/h             FMC register values, the init sequence, ID and bus checks, landscape rotation; pure
    Power/
      charger.c/h               BQ25895 start-up rules, then its own task (the only user of I²C1): poll every 1 s and on INT (watchdog fault, battery, CC input limit), the USB link's limit, save gate
      charger_logic.c/h         CC thresholds and USB link → input limit or HIZ, cell seen, IINLIM value, ADC scaling, the low-battery save rule; pure
      bq25895_regs.c/h          BQ25895 register map, decode and the start-up register values; pure
      i2c_timing.c/h            I2C1_TIMINGR (100 kHz with setup margin) and its decode; pure
      pi.c/h                    Pi Zero 2 W: PI_EN (PB0) and USART2, opened only while the Pi is on
      pi_logic.c/h              The Pi's power state machine (start, hold, ask to halt, force off); pure
      power.c/h                 The low-power off: Stop, RTC check-ins, Standby, the boot that tells them apart
      power_logic.c/h           APD, wake reasons, Stop → Standby, boot kind; pure
      thermal.c/h               The MCU's temperature sensor on ADC3 (set up here, not in the .ioc), read by the charger poll
      thermal_logic.c/h         Sensor reading → °C (VREFINT-corrected), the charging window with hysteresis; pure
    Storage/
      storage.c/h               The two saved-data regions on the W25Q128: RAM copies loaded at boot, saves
      flash_store.c/h           Rotating slots with sequence numbers and CRC-32, pre-erased; pure (any NOR flash)
      w25q.c/h                  W25Q128 over QUADSPI: boot sequence, EBh read, 32h program, 20h erase, power-down
      qspi_logic.c/h            JEDEC ID and status decode, QUADSPI clock values; pure
    Usb/
      usb.c/h                   The USB task: TinyUSB on OTG_FS, connect only with a source attached, link state to the charger
      console.c/h               The serial console: line editing, commands, key-name check; pure
      console_board.c/h         The console's commands on the board (info, bq, keys) and the CDC glue
      usb_descriptors.c         Device, configuration (CDC serial port, DFU runtime, 500 mA) and string descriptors
      tusb_config.h             TinyUSB settings: STM32H7, FreeRTOS, device, CDC
    Keypad/
      keypad.h                  Key ID enum (the TI-81's matrix numbering) and KeyDefinition_t
      keypad_scan.c/h           The keypad task: 10 × 5 scan + ON (PA0) every 5 ms, presses and repeats to the dispatcher
      keypad_logic.c/h          Debounce, key names, matrix position → TI-81 key ID, ghost check, repeat timing; pure
      keypad_map.c              Hardware key to token lookup table
      key_names.c               Keys by their printed name ("2nd", "x^2", "ENTER"), for the tests, the simulator and the USB console
      keypad_map.h              Token_t enum and lookup table declaration
  Display/
    lv_conf.h                   LVGL configuration
    lv_port_disp.c/h            LVGL display port — draws into the 320×240 frame (direct mode); each refresh through Lcd_FlushFrame()
    lv_port_indev.c/h           LVGL input device port — keypad registration
  Tests/
    CMakeLists.txt              Host test build (see docs/TESTING.md for suite list and counts)
    test_calc_engine.c          Tokenizer, shunting-yard, RPN, matrix
    test_expr_util.c            UTF-8 character size and glyph index
    test_line_edit.c            The shared line editor: insert/overwrite, cursor, overflow, every key's result
    test_persist_roundtrip.c    PersistBlock_t checksum and round-trip
    test_prgm_exec.c            Active command handlers, control flow, subroutines
    test_normal_mode.c          Input_HandleKey dispatch, all 8 sub-handlers
    test_param.c                Parametric equation preparation and evaluation
    test_stat.c                 1-Var, LinReg/LnReg/ExpReg/PwrReg, SortX/Y, Clear
    test_instructions.c         STAT, Y-VARS ON/OFF and ClrDraw: the menus copy them, ENTER runs them, in programs too
    test_stat_screens.c         Guidebook chapter 7 key by key: DATA editor, both examples, {x}( store, plots
    test_matrix_screens.c       Guidebook chapter 6 key by key: MATRX edit screen, math, row operations, Ans, example
    test_operating.c            Guidebook chapter 1 key by key: 2nd/ALPHA, EOS, MODE, menus, STO, Ans, ENTRY, errors, RESET
    test_math_screens.c         Guidebook chapter 2 key by key: MATH, NUM, HYP, PRB and TEST menus, every example, Rand's seed
    test_applications.c         Guidebook chapter 9 key by key: the five programs typed and run, the linear system, the graphs
    test_param_screens.c        Guidebook chapter 4 key by key: parametric Y= screen, selecting, menus, RANGE, the examples
    test_vars_screens.c         VARS and Y-VARS key by key: RNG and DIM names and stores, statistics results, RegEQ, "expr"→Yn
    test_menu_state.c           MenuState_t helpers: MoveUp/Down bounds, DigitToIndex, AbsoluteIndex
    test_guidebook.c            The guidebook's worked examples, key by key, on the whole calculator
    test_calc_history.c         History ring: screen-only CLEAR, long runs
    ui_test.c/h                 The whole calculator on the real LVGL, headless, for tests (UiTest_Start/Press)
    platform_test.c/h           platform.h for tests: RAM storage, token FIFO
    lvgl/lv_conf.h              The device's LVGL config for a 64-bit host (heap, assert handler)

Core/                           ← CubeMX output from Neo81-H743.ioc (h743/generate.sh sync)
  Src/
    main.c                      HAL init, peripheral setup, USER CODE call-throughs (Board_*, App_*)
    freertos.c                  Generated FreeRTOS hooks
    stm32h7xx_it.c              Interrupt handlers
    stm32h7xx_hal_msp.c         Peripheral init callbacks (pins, kernel clocks)
    system_stm32h7xx.c          Clock and memory initialisation
    sysmem.c / syscalls.c       libc stubs
  Inc/
    main.h                      Generated declarations, pin names (KEY_ROW1_Pin...)
    FreeRTOSConfig.h            FreeRTOS configuration (from the .ioc; one USER CODE define)
    stm32h7xx_hal_conf.h        HAL module selection
    stm32h7xx_it.h              Interrupt handler declarations

Neo81-H743.ioc                  The CubeMX project (source of truth; h743/README.md)
STM32H743VG_neo81.ld            Linker script: two flash banks, DTCM / AXI / D2 SRAM (hand-written)
startup_stm32h743xx.s           CubeMX startup code
Drivers/                        ST's H7 HAL and CMSIS (CubeMX copies only the files used)

Middlewares/
  Third_Party/
    FreeRTOS/                   FreeRTOS 10.6 with the CMSIS-RTOS v2 wrapper (CubeMX)
    lvgl/                       LVGL v9.x source (unmodified)
```

---

## Architecture

Five FreeRTOS tasks coordinate the system:

Tasks are created through CMSIS-RTOS v2 (`osThreadNew`, `osMessageQueueNew`);
the rest of the code uses plain FreeRTOS calls. Every task stack comes from
the FreeRTOS heap (64 KB, in DTCM).

**DefaultTask** (4096 word stack, created by CubeMX's `main.c`)
Initialises LVGL and the display. Drives the LVGL timer handler
every 5ms. Signals `xLVGL_Ready` when initialisation is complete.

**Keypad** (1024 word stack, above normal priority)
Scans the 10 × 5 matrix and ON every 5 ms (`keypad_scan.c`) and calls
`Dispatch_HardwareKey()` for each press, which turns it into a token on
`keypadQueueHandle`. Above normal so ON still breaks a program that keeps
CalcCoreTask busy.

**CalcCoreTask** (2048 word stack)
Waits on `xLVGL_Ready` before creating any UI elements. Blocks on
`keypadQueueHandle` and processes tokens via `Dispatch_Token()`.

**Usb** (1024 word stack, above normal priority, started by `Usb_Init`)
Runs TinyUSB (`App/HW/Usb/usb.c`). Above normal so the host is answered
while a program keeps CalcCoreTask busy. See "USB" below.

**Charger** (512 word stack, high priority, started by `Charger_Init`)
The only code that touches I²C1 (`App/HW/Power/charger.c`). Polls once a
second and when the charger's INT pulses; other tasks set a thread flag
(a USB link change) or ask and wait (a refresh while off, the console's
register dump). High so a USB suspend reaches HIZ within 10 ms. See
"Charger" below.

**Idle** (FreeRTOS's own task, priority 0)
Its hook (`vApplicationIdleHook`, in a USER CODE block of CubeMX's
`freertos.c`) calls `Power_Idle()` (`power.c`): DSB, WFI, ISB. The core
sleeps (Sleep mode, every clock and peripheral running) whenever no task is
ready, and any interrupt wakes it. Every wait in the firmware ends on one:
the 1 ms ticks (SysTick for FreeRTOS, TIM6 for the HAL) end every
`osDelay` and timeout, so the keypad's 5 ms scan, the render loop and the
charger's 1 s poll run as before; OTG_FS, the charger's INT (PB5, EXTI)
and the panel's TE (EXTI) wake it at once. No task is at idle priority,
and every busy-wait (`Board_DelayUs`, HAL polling) runs inside a task, so
none is cut short. No tickless idle: the tick costs little next to Sleep's
≈ 45 mA, and the off already uses Stop. The H7's USB stops in Sleep if
the OTG_FS ULPI clock stays on in sleep (`RCC_AHB1LPENR` bit 28);
TinyUSB's `dwc2_phy_init` clears it for the FS PHY. **Current
measurements** need J6 (SWD) unplugged and the board power-cycled after
any OpenOCD session: OpenOCD sets DBGMCU's DBG_SLEEP/STOP/STANDBY, which
keep the clocks running until power is cut.

### Synchronisation

| Primitive           | Purpose                                                  |
|---------------------|----------------------------------------------------------|
| `xLVGL_Mutex`       | Mutual exclusion for all LVGL API calls across tasks     |
| `xLVGL_Ready`       | Binary semaphore — signals when LVGL init is complete    |
| `keypadQueueHandle` | Token queue from KeypadTask to CalcCoreTask              |
| charger thread flags | Requests to the charger task: INT, a link change, a refresh, a register read (the last two answered by a semaphore) |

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

`App/HW/Keypad/keypad_scan.c` scans the main board's 10 × 5 matrix every
5 ms: one open-drain row low at a time, the five pulled-up columns read
after 20 µs. ON is read on PA0 into the matrix's empty ON slot. Key IDs keep
the TI-81's own 7 × 8 numbering (`keypad.h`); `kp_key_id()` maps each
matrix position to one, so the lookup table, the simulator and the tests
are unchanged by the new matrix.

- **Presses only:** a key is reported once, after 3 steady scans (15 ms);
  releases aren't reported. 2nd and ALPHA are press-and-release prefixes
  (below), so no key is ever held together with another.
- **Auto-repeat:** the newest key held repeats after 400 ms, then every
  80 ms, through `Dispatch_RepeatKey()`. That repeats the token the press
  produced, and only for the arrows and the brightness steps: holding UP
  moves the cursor, `[2nd]` then holding UP keeps stepping the brightness
  (guidebook p. 1-5). The prefix applies to the whole press.
- **ON:** each press calls `Calc_PressOn()` (breaks a running program, or
  TOKEN_ON). ON held through boot counts only once released (IC_GUIDE §9
  rule 2).
- **Ghosts:** the matrix has no diodes; a press that leaves three keys on
  the corners of a rectangle is ignored, since it may be the phantom fourth.
- **Labels:** `kp_label()`'s names, and so the map, come from switch
  positions on the board file, not a schematic field. Confirmed on the
  first board (2026-12-09): bring-up's `key`, then the calculator's own
  scan with the console's `keys watch` (all 50 keys and ON, repeat,
  debounce, the ghost check).

`Dispatch_HardwareKey()` in `calculator_core.c`:
- Translates raw key ID → `Token_t` using `TI81_LookupTable` in `keypad_map.c`
- Handles 2ND/ALPHA mode layers and STO pending flag before queuing the token to `keypadQueueHandle`
- Sticky 2ND/ALPHA: pressing the modifier a second time cancels it; `return_mode` saves the pre-modifier mode to restore after one keypress

---

## Display

The panel's ILI9341 sits on the FMC as a 16-bit 8080 bus: command at
`0x60000000`, data at `0x60020000` (A16 is D/CX). `App/HW/Display/lcd.c`
drives it; every rule is in IC_GUIDE §8.

- **Bus:** CubeMX sets the pins and the 80 MHz kernel clock (PLL1Q);
  `Lcd_Init()` writes FMC_BCR1/BTR1/BWTR1 from `lcd_logic.c` (write 75 ns,
  read 475 ns, FMCEN set), values the host tests check against the panel's
  limits. The MPU maps the bank as Device. Only aligned 16-bit writes.
- **Boot:** RESX pulse (carrier R1 keeps the panel from resetting itself),
  ID check (RDID4 = 00 93 41; without it the calculator runs blind), the init
  sequence (`lcd_init_seq`: the vendor's power and gamma, 8080 interface,
  COLMOD 55h, TEON), Sleep Out 120 ms after the reset, a black frame,
  Display On. ≈ 130 ms.
- **Drawing:** LVGL draws the 320 × 240 landscape screen straight into the
  driver's frame (`Lcd_Frame()`, 150 KB in D2 SRAM; LVGL's direct mode, so
  only what changed is redrawn). When a refresh's last area is drawn,
  `lv_port_disp.c` sends the rectangle around all of them with
  `Lcd_FlushFrame()`: it waits for TE, then cuts the rectangle's native
  window into chunks of whole native rows (`lcd_native_chunks`, at most
  13 rows of 240), rotates each out of the frame (`lcd_rotate_copy`) into
  one of two 6.4 KB buffers in AXI SRAM, cleans the D-cache over it, writes
  the window commands and starts MDMA channel 0 (halfwords to the fixed
  data register; rule 6). While that runs (0.24 ms per chunk) the CPU
  rotates the next. One transfer at a time: the next chunk's commands wait
  for the last one. A transfer that fails or takes over 10 ms is written
  again by CPU, and the CPU writes from then on. `LCD_ROTATION` in `lcd_logic.h`
  picks which way round: `LCD_ROT_CW`, from first light (2026-12-19). The flush returns once
  the frame has been read, before LVGL goes on, so `lv_refr_now()` is safe
  from any task holding the lock (the busy indicator uses it, GOTCHAS #16).
- **TE** (rule 7): `Lcd_FlushFrame()` waits up to 20 ms for the start of
  the vertical blank (70 Hz, 14.3 ms): it unmasks EXTI6 (PD6, rising) and
  the handler masks it again. After three misses in a row it stops waiting
  (no TE: a loose cable, or a panel that doesn't drive it). The console's
  `info` shows both (`TE seen` / `no TE`, `MDMA` / `CPU writes`); `lcd cpu`
  turns the MDMA off to compare, and `lcd pattern` draws a test picture
  through the whole path (USB "Console" below).
- **Why no refresh tears:** the panel scans its 320 native rows (the
  landscape screen's columns) once per 14.3 ms frame, and the whole refresh
  goes out from TE in that order: 240 pixels per native row at 75 ns is
  18 µs against the scan's 45 µs, so every row is written before the scan
  reaches it (5.8 ms for the whole screen). Until 2026-12-08 LVGL drew
  10-row landscape strips, each covering every native row, so a big
  refresh could lag a frame on part of the screen. At first light: scroll
  a long history or switch screens and look for a diagonal edge.
- **Off:** `Lcd_Sleep()` / `Lcd_Wake()` (Display Off + Sleep In, GRAM kept;
  the 120 ms spacing enforced) for the low-power off.

All application code works in landscape coordinates.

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

The LVGL bitmap font files are generated from `App/Fonts/JetBrainsMono-Regular-Custom.ttf` using `lv_font_conv`. Always use the **Custom TTF** — it adds Private Use Area code points not in the stock JetBrains Mono: **U+E000** (x̄, xbar) and **U+E001** (⁻¹, superscript negative one) and **U+E00B** (the negation sign of [(-)], a raised short minus), drawn for them, and **U+E002–E00A**, mapped to the existing glyphs of E, 1, 0, ³, n, a, b, r and ². Those draw like the plain characters but are different text, so EE's E, the 10 of 10^, the ³ of ³√ and the statistics variables n, a, b, r and the ² of Σx²/Σy² (VARS) are never mistaken for typed characters (`CALC_SYM_*` in `calc_engine.h`). They were added with fontTools by adding cmap entries to the existing glyphs; U+E00B is its own outline (one rectangle, x 170–430, y 470–545 in font units, above the hyphen at y 290–370).

Install: `npm i -g lv_font_conv`

```bash
lv_font_conv --font App/Fonts/JetBrainsMono-Regular-Custom.ttf \
  -r 0x20-0x7E \
  -r 0x00B0,0x00B2,0x00B3,0x00B9 \
  -r 0x0233 \
  -r 0x03A3,0x03B8,0x03C0,0x03C3 \
  -r 0x2081-0x2084 \
  -r 0x2192 -r 0x221A -r 0x25B6 -r 0x2191,0x2193 -r 0x2260,0x2264,0x2265 \
  -r 0xE000-0xE00B \
  --size 24 --format lvgl --bpp 4 -o App/Fonts/jetbrains_mono_24.c --no-compress

lv_font_conv --font App/Fonts/JetBrainsMono-Regular-Custom.ttf \
  -r 0x20-0x7E \
  -r 0x00B0,0x00B2,0x00B3,0x00B9 \
  -r 0x0233 \
  -r 0x03A3,0x03B8,0x03C0,0x03C3 \
  -r 0x2081-0x2084 \
  -r 0x2192 -r 0x221A -r 0x25B6 -r 0x2191,0x2193 -r 0x2260,0x2264,0x2265 \
  -r 0xE000-0xE00B \
  --size 20 --format lvgl --bpp 4 -o App/Fonts/jetbrains_mono_20.c --no-compress
```

Current Unicode ranges: ASCII (0x20–0x7E), °²³¹, ȳ (U+0233), Σθπσ (Greek), ₁₂₃₄ (U+2081–2084), → √ ▶ ↑↓, ≠≤≥, U+E000 x̄ / U+E001 ⁻¹ / U+E002–E00A E 1 0 ³ n a b r ² / U+E00B negation sign (PUA).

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
| `MODE_VARS_MENU`           | VARS 5-tab menu (XY/Σ/LR/DIM/RNG) — inserts a variable's name |

Pressing 2nd or ALPHA a second time cancels the modifier (toggle). `STO→`
inserts `→` and enters ALPHA mode for one key, so the destination variable can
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
- `TOKEN_STO` inserts `→` and enters `MODE_ALPHA`, so the next keypress uses the `key.alpha` layer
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

When the expression buffer is empty and a binary operator is pressed, `expr_prepend_ans_if_empty()` prepends `Ans` before the operator. Triggers on: `TOKEN_ADD`, `TOKEN_SUB`, `TOKEN_MULT`, `TOKEN_DIV`, `TOKEN_POWER`, `TOKEN_SQUARE`, `TOKEN_X_INV`.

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
`2(1+2)`). `[(-)]` types the negation sign `CALC_SYM_NEG` (U+E00B, drawn as a
raised short minus) and `[-]` types `-`: the sign only negates and `-` only
subtracts, so `9*-7` and `9⁻7` are ERROR 06 (guidebook p. 1-9). Results and the
number editors show the sign too (`⁻63`, `1E⁻5`); `Calc_NumberTextValue()`
reads such text back.

`2+sin 3^2` → `NUMBER 2`, `ADD`, `FUNC_SIN`, `NUMBER 3`, `POW`, `NUMBER 2`.

#### Stage 2: Shunting-yard
`shunting_yard()` converts infix to RPN using the TI-81 order of evaluation
(guidebook p. 1-8), highest first:

| Priority | Operators |
|---|---|
| — | postfix `x²` `x⁻¹` `!` `°` `r` `T`: applied at once to the value before them |
| 7 | `^` (right to left) |
| 6 | implied multiplication before a number, variable or matrix: `2π`, `4B` |
| 5 | prefix functions and negation: `sin`, `√`, `log`, `abs`, `det`, `⁻` (right to left) |
| 4 | other implied multiplication: `3log 4`, `2(1+2)` |
| 3 | `nPr` `nCr` |
| 2 | `*` `/` |
| 1 | `+` `-` |
| 0 | `=` `≠` `>` `≥` `<` `≤` |

A prefix function is pushed like negation, so `sin 3^2` is `sin(9)`: `^` binds
tighter. Parentheses after a prefix function only group (`sin (3)^2` is also
`sin 9`). Functions whose `(` is part of their name and take an argument list
(`Round(`, `R▶P(`, `NDeriv(`, `RowSwap(`…) are popped when their `)` closes.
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
| MATH tab      | `R▶P(` `P▶R(` `³` `³√(` `!` `°` `r` `NDeriv(expr,ΔX)` (at the current X) |
| NUM tab       | `Round(` (second argument optional: ten digits) `IPart` `FPart` `Int`  |
| PRB tab       | `Rand` (`n→Rand` seeds it) `nPr` `nCr`                                 |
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
3. `key_text.c` — the text the key inserts (TI-81 style, no `(`: `"sin "`, `"√"`), and, if it is more than one character, the same text in `k_tokens[]` so the editors treat it as one symbol (`test_editors` checks every key and menu item). The text must be something no sequence of single keys types: a lowercase letter, or a symbol from `CALC_SYM_*` in `calc_engine.h`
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

- **A–Z, θ** — `ctx->vars[]`, A–Z by `letter - 'A'`, θ at `CALC_VAR_THETA`. Evaluation writes R, θ (R▶P) and X, Y (P▶R).
- **X** — `Calc_Evaluate` uses the stored X; `Calc_EvaluateAt` and `Calc_Eval` take it as an argument.
- **Ans** — `ctx->ans`, or a matrix index when `ctx->ans_is_matrix` (then `Ans` tokenizes as a matrix, so `det Ans` chains after a matrix result). The engine never sets ANS: the caller decides (`CalcState_SetAnsValue` / `CalcState_SetAnsMatrix`).
- **Matrices** — `ctx->matrices[]`: [A] [B] [C], and [3] for the last matrix result.
- **VARS variables** — each is one symbol, matched before the letters it starts with, and read when the line runs: the statistics results (`Calc_StatVarName`, through `ctx->stat_var`; ERROR 08 if not calculated) and the DIM and RNG variables (`Calc_SysVarName`): Arow–Ccol from `ctx->matrices`, Dim{x} and Xmin–Tstep through `ctx->sys_get`. `calc_store.c` stores to the DIM and RNG ones: a dimension 1 to 6 itself, the rest through `ctx->sys_set` (`mode_dispatcher.c`: Xres 1 to 8, Dim{x} 0 to 150).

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
- `graph_screen` (in `graph.c`) — full-height canvas (320×240) + split X=/Y= readout labels, with T= on a line above them in parametric TRACE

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
rectangle. CLEAR exits ZBox; ZOOM cancels the box and opens the ZOOM menu.

**Set Factors:** opens a sub-screen with two editable fields (XFact/YFact,
default 4.0). UP/DOWN/ENTER move between fields; typing on a value replaces
it, LEFT/RIGHT and DEL edit it digit by digit.

**ERROR 12 ZOOM:** Zoom In, Zoom Out or Integer that would make a dot
narrower than 1E-99 or wider than 1E99, put an end beyond ±1E100, or leave
the ends equal in a `double` (`zoom_in_range`, `graph_ui.c`); the RANGE is
unchanged.

### CLEAR behaviour in graph screens

| Screen        | CLEAR with content        | CLEAR with no content   |
|---------------|---------------------------|-------------------------|
| Y= editor     | Clears current equation   | —                       |
| RANGE editor  | Clears current field edit | Exits to calculator     |
| Graph canvas  | —                         | Exits to calculator     |
| TRACE         | (exits trace first, then) | Exits to calculator     |
| ZBox          | —                         | Exits to calculator     |

### RANGE editor

`s_range` in `graph_ui_range.c` (field 0=Xmin … 6=Xres, `buf[16]`). Values show 10 digits, as on the Home screen (`Calc_FormatResult`). Typing a number, `.`, (-) or EE on a value as loaded replaces it (p. 3-6); a field is stored on UP/DOWN/ENTER only if it was changed, so moving over a value doesn't round it. CLEAR clears an in-progress edit; if already empty, exits to the calculator. ZOOM from RANGE navigates to the ZOOM menu — does not reset to ZStandard.

### ZOOM FACTORS sub-screen

Two fields: `XFact=` and `YFact=` (defaults 4.0). State: `s_zf` in `graph_ui_range.c`. Edited as the RANGE fields are (the same `field_editor_handle`): typing replaces, a value is stored only if changed, and a value below 1 is refused. UP/DOWN/ENTER move between fields; ZOOM or CLEAR on an empty field returns to the ZOOM menu.

### Renderer

Two frames: the **graph image** (`PLATFORM_FRAME_IMAGE`), which is the
graph itself, plot and drawings, and the **canvas** (`PLATFORM_FRAME_PLOT`),
what the screen shows: the image with a cursor drawn on it.

`Graph_Render()` is "Smart Graph" (guidebook p. 3-8): it replots only when
something a plot depends on has changed since the image was plotted (the Y=
functions or their selection, RANGE, the graph MODE rows, Rad/Deg, the value
of a variable a function's text uses) or after ClrDraw
(`Graph_ClearDrawings`); then it copies the image to the canvas. The inputs
are captured in a `PlotInputs_t` at each plot and compared on each call.

Errors that stop graphing (p. 1-26, B-4): before a replot, each selected
function is parsed and evaluated once at Xmin (Tmin). Errors 01–04 only
leave points undefined; any other, or Xmin ≥ Xmax / Ymin ≥ Ymax (ERROR 11),
leaves the graph undrawn and is recorded with the Y= row and byte where it
is (`GraphPlotError_t`). About twenty places draw the graph and most set
their own screen afterwards, so none of them reports it: `Dispatch_Token()`
calls `Graph_ShowPlotError()` after every key, which opens the error screen
(`Error_OpenGoto`, whose Goto opens Y= or parametric Y= there). DispGraph
and `Input` in a program, and the DRAW instructions (`ui_draw.c`'s
`begin_drawing`, from the Home screen too), take the error themselves
(`Graph_TakePlotError`), so it stops the program at its line instead; its
Goto then opens the entry or the program line, not Y=. DrawF and Shade(
check their own functions as a selected one is (`Graph_ParseFunction`).

Drawings go into the image, so they stay until ClrDraw or a replot (p. 5-3):
the DRAW instructions (`ui_draw.c`, and at a cursor on the graph,
`graph_ui.c`) and the STAT DRAW plots (`Graph_DrawScatter` / `XYLine` /
`Histogram`, drawn on the graph of the selected functions, p. 7-14) call
`Graph_BeginDrawing()` (bring the image up to date), draw, then show the
graph. Cursors (trace, free, ZBox, DRAW's) are drawn on the canvas after
`Graph_Render()` has put the image back.

A replot (`plot_functions` / `plot_parametric`), into the canvas, then copied to the image:

1. Clears canvas to black
2. Draws grid dots if `graph_state.grid_on` at every (x_scl, y_scl) intersection
3. Draws axes (grey lines at x=0, y=0 if in window)
4. Draws tick marks at x_scl, y_scl intervals
5. Per `x_res` pixel columns: maps to x_math → `Calc_Eval` (parsed once per render) → y_px; linearly interpolates between sampled points to fill gaps when `x_res > 1`

### Trace mode

`Graph_DrawTrace()` in `graph.c`: `Graph_Render()` (the image back on the canvas; a replot only if Smart Graph says so), then a green crosshair ±5 px at the cursor; updates `graph_lbl_x` (X=) and `graph_lbl_y` (Y=).

### ZBox mode

`Graph_DrawZBox()` in `graph.c`: `Graph_Render()`, then draws a yellow crosshair, and a white rectangle once the first corner is set. ENTER sets the first corner or commits the zoom; ZOOM cancels and stays on the graph canvas; CLEAR exits to the calculator.

---

## Build Configuration — Read Before Building

Several settings are not obvious and some are reset by STM32CubeMX when
regenerating code. Check these every time you regenerate:

### 1. FreeRTOS options — the `.ioc`
The heap (64 KB), stack-overflow check, hooks and the default task's stack
(4096 words) come from the `.ioc` (`h743/neo81-h743-rtos.cubemx`); the heap's
placement in DTCM is the one USER CODE define in `FreeRTOSConfig.h`
(GOTCHAS #1). The calcCore task's stack (2048 words) is set in `app_init.c`.

### 2. LVGL OS integration — `App/Display/lv_conf.h`
Must be `LV_OS_NONE`. Setting this to `LV_OS_FREERTOS` causes LVGL to
attempt creating its own internal task which fails silently and breaks
the render pipeline.
```c
#define LV_USE_OS   LV_OS_NONE
```

### 3. Float printf — `cmake/gcc-arm-none-eabi.cmake`
`--specs=nano.specs` disables `%f`/`%g`/`%e` in `snprintf` by default.
The linker flags include `-u _printf_float` to re-enable it; the firmware
checks at boot and stops in `Error_Handler()` without it.

### 4. Left to firmware on purpose
CubeMX sets the pins, clocks and peripherals; the firmware does what it
can't: the REV_ID rules, the LSE start and the CRS (`board_boot.c`), the
D-cache, the linker script, and USART2 to the Pi once it is powered
([h743/README.md](../h743/README.md)).

---

## Building

**Requirements:** arm-none-eabi-gcc 14, CMake 3.22+, Ninja; dfu-util to
flash (STM32CubeProgrammer also works, but nothing needs it). STM32CubeMX 6.19 only to change the `.ioc`.

```bash
cmake --preset Debug
cmake --build build/Debug
```

Outputs: `neo81.elf`, `neo81.hex`, and `neo81-bank1.bin` / `neo81-bank2.bin`
for `dfu-util` ([GETTING_STARTED.md](GETTING_STARTED.md#3-build-and-flash)).
LVGL is compiled with `-Os` in every build type.

---

## Memory Layout

From `STM32H743VG_neo81.ld` (Debug build, 2026-12-09):

```
FLASH   bank 1  512 KB @ 0x08000000   vectors, App, HAL, FreeRTOS, fonts   (≈ 326 KB)
FLASH2  bank 2  512 KB @ 0x08100000   .bank2: LVGL code and constants      (≈ 273 KB)
DTCM            128 KB @ 0x20000000   .dtcm: FreeRTOS heap 64 KB, PLATFORM_FAST_RAM (program store ≈ 38 KB);
                                      newlib heap; main stack at the top − 16 B
AXI SRAM        512 KB @ 0x24000000   .data, .bss: PLATFORM_FRAME_PLOT and _IMAGE (150 KB each), the rest
D2 SRAM         288 KB @ 0x30000000   .ram_d2 (NOLOAD): LVGL heap 128 KB, the display frame 150 KB; 10 KB free
```

The display's MDMA reads its chunk buffers in AXI SRAM, cleaned from the
D-cache before each transfer (`lcd.c`), so no region needs to be
non-cacheable except the FMC window (MPU region 1, Device).

### Saved data (W25Q128, IC_GUIDE §5)

Not in internal flash. `App/HW/Storage/` keeps the two `PlatformStore_t`
regions on the W25Q128: STATE at `0x000000`, PROGRAMS at `0x080000`, each
16 slots of 32 KB. A slot is a 256-byte header page (magic, sequence
number, length, CRC-32) and the data from the next page.

- **Boot** (`Storage_Init`, first thing in CalcCoreTask): the chip's reset
  sequence (it may be powered down, mid-erase or suspended after an MCU
  reset), the JEDEC ID (no saving on a wrong ID, never an erase), then each
  region's newest valid copy into its RAM copy, which is all
  `Platform_StoreRead` ever returns. The flash isn't read again.
- **Save** (`Platform_StoreWrite`, on 2nd+ON and when programs change): the
  data, then the header, into the slot after the current one, which was
  erased in advance; then a read-back. An interrupted save loses only
  itself: the previous copy still has the highest valid sequence number.
  The slot after it is erased next, so the following save is program-only
  (≈ 40 ms rather than ≈ 0.35 s).
- **Low battery:** `Platform_StoreWrite` refuses on battery below 3.6 V
  (IC_GUIDE §5 rule 7, through `Charger_SaveAllowed`).
- **Not yet:** the chip's power-down before Stop (`Storage_Sleep`) comes
  with the low-power off.

### Charger (BQ25895, IC_GUIDE §2 and §10)

`App/HW/Power/charger.c`, from the render task:

- **Start-up** (`Charger_Init`, before the panel): I²C1 at the host-tested
  timing, then IC_GUIDE §2's rules in order: charge current 512 mA (until
  the bench heat check), watchdog off, D+/D− detection, HVDCP, MaxCharge
  and ICO off, then the input limit.
- **Input limit from USB-C CC** (PC4/PC5 on ADC1) and the USB link
  (`charger_input`): 1.5 A or 3 A advertisements get that; a Default
  port (a computer) gets 100 mA until the host configures the board, then
  500 mA, and nothing (EN_HIZ) while the host has the link suspended.
  The CC reading is followed every second; a link change (`Charger_SetUsbBus`,
  from the USB task) is a thread flag to the charger task, applied next,
  ahead of anything else it was asked. See "USB".
- **The charger task** owns I²C1 after `Charger_Init`, so no lock: other
  tasks read what the poll stored, and `Charger_Refresh` (the off's
  check-ins) and `Charger_ReadRegs` (the console) wait for its answer.
- **Every second, and on INT** (PB5 falling, EXTI9_5 in `board_irq.c`):
  REG0C twice (latched, then present); a watchdog fault re-runs the start-up
  rules; VBUS_GD; a one-shot ADC for the battery voltage, read on the next
  poll. INT doesn't wake the chip from Stop; a pulse during the off is
  handled on the next wake.
- **Temperature guard** (`thermal.c`, `thermal_logic.c`;
  hardware/THERMAL.md): each poll also reads the MCU's own sensor
  (ADC3 INP18, corrected for VDDA by VREFINT) as a stand-in for the cell,
  which rev 1 can't measure. Charging is turned off (REG03 CHG_CONFIG = 0;
  the board stays on VBUS) at ≥ 45 °C or < 2 °C and back on at ≤ 40 °C
  and ≥ 5 °C. It's re-written after a watchdog fault. No reading (a blank
  calibration, an ADC error) leaves charging as it was. The console's
  `info` shows the reading and whether charging is blocked. The die runs
  warmer than the cell, so it trips early until `THERMAL_DIE_OFFSET_C10`
  is set from the bench test. TS_CAL2's temperature: the HAL's (130 °C on
  revision V) over the datasheet's 110 °C, the choice that errs early.
  The Pi isn't guarded: no Pi work until the rev 1 basics are proven.
- **Low-battery warning** (`charger_battery_low`, each poll): on below
  3.6 V on battery, where saving stops too, and off at 3.7 V or with USB
  in, so a reading that moves with the load doesn't make it flicker.
  `ui_battery.c` asks once a second (`Platform_BatteryLow`) and shows a
  small amber battery over every screen (DEVIATIONS "Low-battery warning").
  The simulator shows it with `--low-battery`.
- **Not yet:** ship mode (the low-power off).

### Power off

(Sleep while on, between events, is the idle hook's: "Architecture" above.)

`App/HW/Power/power.c` over `power_logic.c` (host-tested); IC_GUIDE §9.
User decision 2026-12-03: Stop first, Standby after a long off.

- **Who asks:** `[2nd][OFF]` (`route_token_on`: save, Home screen) and
  APD (`Dispatch_AutoPowerDown`: save, nothing else changes; the
  calculator task calls it after 5 minutes without a key, never while a
  program runs). Both call `Platform_PowerOff` → `Power_Off`, which hands
  the off to the render task (`Power_Poll`) and waits: that task owns the
  panel, backlight, charger and Pi, so nothing is mid-transfer.
- **Going off:** ON released for 50 ms (it is usually still held), the
  keypad told to ignore the wake-up press, USB disconnected (`Usb_Detach`:
  the host sees an unplug, and a Default port's limit drops to 100 mA;
  `Usb_Attach` on resume), backlight off, panel Display
  Off + Sleep In (120 ms), flash power-down (B9h), the RTC wake-up timer
  at 10 minutes, then Stop: kernel locked, interrupts and ticks off,
  SVOS5, flash powered down, WFE on EXTI0 (PA0) and EXTI19 (RTC).
- **Each wake:** `SystemClock_Config` + `PeriphCommonClock_Config` (Stop
  wakes on HSI), then the reason: ON still low after 20 ms → resume
  (flash, panel Sleep Out + Display On, backlight; no redraw); the timer →
  `Charger_Refresh` (the input limit follows a charger plugged in while
  off), then Stop again; anything else (noise on KEY_POWER) → Stop again.
- **After 4 hours** of timer wakes: Standby, with WKUP pin 1 (PA0,
  falling, pull-up) armed only while ON is up. The RTC keeps waking it
  every 10 minutes; `Power_Boot`, first on the render task, sees a
  Standby wake by the timer alone, runs `Charger_Init` and goes back to
  Standby before the panel or the flash is touched (the calculator task
  waits for the panel before `Storage_Init`). ON from Standby is a cold
  boot with the saved data (DEVIATIONS "APD and long offs").
- **RTC:** registers, not HAL_RTC (off in the CubeMX config); the clock is
  chosen once per backup-domain reset at the first off: LSE if it runs,
  else LSI; the reset prescalers give ≈ 1 Hz from either.
- **Not yet:** storage off (ship mode); the off currents are unmeasured
  (IC_GUIDE §9 Still to verify 3).

### USB (OTG_FS, IC_GUIDE §10)

`App/HW/Usb/usb.c` runs TinyUSB (`third_party/tinyusb`, shared with
bring-up) on its own task. The device is a CDC serial port and a DFU
runtime interface, VID:PID 1209:0001 (pid.codes' shared test ID), asking
for 500 mA.

- **Set-up:** CubeMX's `MX_USB_OTG_FS_PCD_Init` does the clock (HSI48,
  trimmed by the CRS, `board_boot.c`), USB33DEN, the pins and the
  peripheral clock, and leaves the core disconnected; TinyUSB then resets
  and owns the core. Interrupt priority 6, under FreeRTOS's syscall limit.
- **Connect:** only while `Charger_UsbAttached()` (VBUS good or a CC
  pull-up, as of the charger's last poll): there is no VBUS sensing (PA9
  is the debug UART), and a device must not pull D+ up without VBUS.
  TinyUSB starts on the first attach, since its init connects. Detach and
  attach are acted on within 20 ms of the poll seeing them.
- **Link state → charger:** TinyUSB's mount, unmount, suspend and resume
  callbacks call `Charger_SetUsbBus` (ignored while disconnected, when an
  idle bus would look like a suspend). Suspend → HIZ within the charger's
  I²C time, inside USB's 10 ms.
- **No cell:** HIZ in suspend needs a cell, or it cuts the board's only
  power. `charger_cell_seen`: once the board has run with VBUS absent
  since power-on, a cell is fitted (with VBUS in, the battery reading
  can't tell). Until then a suspended Default port keeps 100 mA: a breach
  of USB's 2.5 mA suspend limit that only a bench board without a cell
  (or a fitted cell never yet run on alone) can show.
- **Off:** `Usb_Detach` before Stop, `Usb_Attach` after; a Standby
  check-in boot never starts USB (`Usb_Init` comes after `Power_Boot`).
- **No charger:** without the BQ25895 there is no attach signal, so no USB.

**Console** (`console.c`, pure and host-tested; `console_board.c` on the
USB task). Open the port in any terminal (`screen /dev/tty.usbmodem* 115200`;
the baud rate is ignored), or run commands from a script with
`scripts/console.py info bq @120:"keys watch"` (`@SECONDS:` waits longer).
Commands:

| Command | Does |
|---|---|
| `help` | lists them |
| `info` | REV_ID, ROM bootloader byte, CPU clock; panel and flash answering; VBUS, CC, input limit or HIZ, cell seen, battery; the USB link; the Pi; the MCU die temperature, VDDA and whether charging is allowed |
| `bq` | BQ25895 registers 00h–14h, except 0Ch: reading it clears the faults the 1 s poll watches for |
| `lcd` | the panel: answering, `TE seen` / `no TE`, `MDMA` / `CPU writes` |
| `lcd pattern` | a test pattern (`lcd_pattern_px`) drawn into the frame and sent as a full refresh is (`Lcd_FlushFrame`: from TE, in native-row chunks), under the LVGL lock. It stays up: `UiDisplay_PauseDrawing` stops the calculator's drawing (the cursor blinks) until `lcd redraw`, `lcd cpu` or `lcd dma` draws the whole screen again; the keys still work meanwhile, unseen. What each part shows: bring-up README, Program 4 |
| `lcd cpu` / `lcd dma` | refreshes by CPU writes, or by MDMA again (`Lcd_UseDma`), then a full redraw: tells a DMA or cache fault from a drawing one |
| `keys NAME...` | presses keys by their printed names (`keys 2nd x^2 2 ENTER`, the simulator's `--keys` names plus `ON`); a bad name presses nothing. `keys 2nd ON` turns the board off: the script stops waiting for the calculator once an off is pending (`Power_OffPending`), so the USB task is free to disconnect; only the ON key turns it back on |
| `keys watch` | prints each key the keypad scan hands the calculator, until any input: time, matrix position (`R2C4`, row 1 at the top), name, TI-81 key ID; `repeat` for each auto-repeat (offered for the newest key held; the calculator acts on it only for the arrows and brightness), `ignored: may be a ghost`, and `ignored: held since start or off` for ON. The keys still work meanwhile |
| `dfu` | the same restart into the bootloader as `dfu-util -e` (below) |

`keys watch` observes; it isn't a second path: the keypad task notes each
key (`kp_watch_t`) at the point where it calls `Dispatch_HardwareKey`,
`Calc_PressOn` or `Dispatch_RepeatKey` (or decides not to), onto a
32-deep queue only while watching (`Keypad_Watch`), and each USB poll
prints what has come (`Keypad_NextWatched` → `Console_KeyEvent`). Closing
the terminal stops it. Injected `keys NAME...` presses don't show: only the
scan's.

Keys run on the keypad task (`Keypad_RunKeys`), through the same
`Dispatch_HardwareKey` as a real press; before each, it waits until the
calculator has run every token so far (`App_CalcIdle`: tokens posted vs
tokens run), at most 1 s, so a program waiting at `Input` doesn't stall
the rest. Hardware keys wait while a script runs. Output goes only to an
open terminal (DTR); there is no log kept for later.

**Restart into the ROM bootloader** (`dfu-util -e`, or the console's
`dfu`): the DFU runtime interface (will-detach, 1 s detach timeout) gets
DFU_DETACH and calls `App_RequestDfu`. A running program is broken as by
ON; the calculator task saves everything (`Dispatch_SaveAll`), then
`Power_RestartToDfu` hands over to the render task, which asks the Pi off
and waits for it (a running Pi could capture the bootloader on USART2,
IC_GUIDE §1 "USB DFU"), disconnects USB, turns the backlight off and calls
`Board_RestartToDfu`: a word in `.noinit` (DTCM, kept through a reset),
then a system reset. On the next boot `__wrap_ExitRun0Mode` sees the word
and jumps to the bootloader (0x1FF09800) before CubeMX's `ExitRun0Mode`
makes its one write to PWR_CR3, which the bootloader needs unused. The link
wraps `ExitRun0Mode` (`-Wl,--wrap`), so CubeMX's files stay untouched.

### Pi Zero 2 W (IC_GUIDE §4)

`App/HW/Power/pi.c` runs `pi_logic.c`'s state machine every 10 ms from the
render task. At boot PB0 is read as an input first: a Pi that survived an
MCU reset is left running. Starting needs `Charger_PiPowerOk()` (≥ 1.5 A
input, or a cell at or above 3.6 V); PB0 is driven high for 1 s (or until
the Pi sends anything), then released, since the Pi holds its own enable.
Stopping sends `shutdown\n` on USART2 and waits for PB0 to fall; after
30 s it forces PB0 low. A battery reading below 3.6 V stops it too.
USART2 (115200 8N1) is open only while the Pi is on; PA2/PA3 are analog
otherwise. **Nothing calls `Pi_Request()` yet:** there is no Pi feature,
and the Pi's side (the `shutdown` line, a heartbeat for rule 5) isn't
written.

The host test (`test_flash_store.c`) runs the slot store on a fake NOR
flash and cuts the power at every step of a save.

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
| `equations[]` / `enabled[]` | `graph_ui.c` (Y= editor), `ui_param_yeq.c` (parametric editor), `ui_yvars.c` (ON/OFF, "expr"→Yn) | `graph.c` (render), `persist.c` (save/load) |
| `x_min/x_max/y_min/y_max` | `graph_ui_range.c` (RANGE editor), `graph_ui.c` (ZOOM preset actions), `graph.c` (ZBox commit), `mode_dispatcher.c` (→Xmin… stores) | `graph.c` (render), `persist.c` (save/load) |
| `t_min/t_max/t_step` | `graph_ui_range.c` (parametric RANGE editor), `mode_dispatcher.c` (→Tmin… stores) | `graph.c` (parametric render) |
| `param_mode` | `ui_mode.c` (MODE screen row 4) | All graph modules — branches function vs. parametric behaviour |
| `grid_on` | `ui_mode.c` (MODE screen row 7) | `graph.c` |
| `active` | `graph_ui.c` (GRAPH key handler) | `calculator_core.c`, `graph.c` |

Adding a new graph field: update this table and the ownership comment block in `app_common.h` immediately above the `GraphState_t` definition.

### CalcContext_t (variables, matrices, ANS, MODE)

**Defined in:** `calc_state.c`, the firmware's one instance, `CalcState_Get()`
**Mutation rule:** all reads and writes are on `CalcCoreTask` (key handlers, the program interpreter, graph rendering, persist), so there is no concurrent access and no lock. The engine itself writes only R, θ, X, Y (R▶P, P▶R) and the temporary matrix `matrices[CALC_MATRIX_TEMP]`; `CalcState_SetAnsMatrix` copies a matrix result to `matrices[CALC_MATRIX_ANS]`.

| Field | Writers | Readers |
|---|---|---|
| `vars[]` | `calc_store.c` (STO, home screen and programs), `calc_stat.c` (regression results), `prgm_exec.c` (IS>, DS<, STO in programs), `graph.c` (trace cursor), `persist.c` (load) | engine, `ui_vars.c`, `persist.c` |
| `matrices[]` | `ui_matrix.c` (editor), engine (`[3]`), `calc_store.c` (→[A], →Arow…), `persist.c` | engine, `ui_matrix.c`, `persist.c` |
| `ans`, `ans_is_matrix` | `ui_main_display.c`, `prgm_exec.c`, `persist.c` | engine |
| `degrees`, `decimal_mode`, `notation` | `ui_mode.c` (MODE), `prgm_exec.c` (mode commands), `persist.c` | engine, display |
| `y_equations`, `param_x`, `param_y`, `stat_*`, `sys_get`, `sys_set` | `mode_dispatcher.c` at start-up | engine (Y₁–Y₄, X₁t–Y₃t, {x}(n), {y}(n), the VARS variables) |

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

- The math engine uses binary `double`; the TI-81 used BCD with 13 digits. Display
  rounding to 10 digits hides the difference in almost every case (`.1+.2` shows `.3`),
  and comparisons round both sides to 13 digits, so `.1+.2=.3` is true.
