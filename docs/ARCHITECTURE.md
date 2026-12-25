# Firmware architecture

A 5-minute orientation for new contributors. For the full technical reference see [TECHNICAL.md](TECHNICAL.md).

---

## Task Architecture

The calculator runs on three main FreeRTOS tasks, for a responsive UI and accurate keypad scanning; two driver tasks (USB, charger) sit beside them.

```mermaid
graph TD
    subgraph "FreeRTOS Tasks"
        KT["KeypadTask (5ms)"]
        CT["CalcCoreTask"]
        DT["DefaultTask (Render Loop)"]
    end

    subgraph "Queues & Semaphores"
        KQ["keypadQueueHandle"]
        LM["xLVGL_Mutex"]
    end

    KT -- "Posts Token_t" --> KQ
    KQ -- "Blocks on" --> CT
    CT -- "Processes Token" --> CT
    
    CT -- "LVGL Calls (Locked)" --> DT
    DT -- "lv_timer_handler()" --> DT
    
    LM -- "Protects" --> DT
    LM -- "Protects" --> CT
```

- **KeypadTask**: Scans the 10 × 5 matrix and ON every 5 ms and posts a token per key press, plus auto-repeat for held arrows (`App/HW/Keypad/keypad_scan.c`).
- **CalcCoreTask**: The main logic processor. It waits for tokens from the queue and updates the calculator state and UI.
- **DefaultTask**: Handles LVGL and display initialisation and the display refresh loop.
- **UsbTask**: Runs TinyUSB: the serial port and the USB link's state, which sets the charger's input limit (`App/HW/Usb/usb.c`).
- **ChargerTask**: The only user of I²C1: the BQ25895's 1 s poll, its INT line, and the input limit the USB link and CC allow (`App/HW/Power/charger.c`).

**LVGL mutex rule:** all `lv_*` API calls must be wrapped with `Platform_LvglLock()` / `Platform_LvglUnlock()`. Never call `Platform_LvglLock()` inside `cursor_timer_cb()` — it runs inside `lv_task_handler()` which DefaultTask already holds the lock for.

---

## Platform Layer

Everything board- or OS-specific that the calculator needs is one header, `App/Inc/platform.h`: two storage regions, posting a key token, the LVGL lock, a delay, power-off and the graph's pixel frames. Each target supplies one file:

| Target | Implementation | Notes |
|---|---|---|
| Main board (STM32H743) | `App/Src/platform_h743.c` | FreeRTOS queue and mutex, graph frames in AXI and D2 SRAM, saved data on the W25Q128 (`App/HW/Storage`: rotating slots, RAM copies loaded at boot) |
| Host tests | `App/Tests/platform_test.c` | Storage in RAM, a token FIFO the tests drain, no-op lock |
| Desktop and browser simulator | `sim/platform_sim.c` | Files on disk (in the browser, IndexedDB); one thread, so the lock does nothing |

Outside `platform_h743.c` and `app_init.c` (task creation and bring-up), nothing in `App/Src` includes a FreeRTOS, CMSIS or HAL header. The board drivers live in `App/HW/` (for example `board_boot.c`), each a thin HAL wrapper over pure logic that the host tests cover (`rev_policy.c`).

---

## Module Hierarchy

The project follows a layered architecture to maximize host-testability.

```mermaid
graph TD
    subgraph "Hardware Layer"
        HW_B["board_boot.c + rev_policy.c (chip setup)"]
        HW_D["lv_port_disp.c + lcd.c + lcd_logic.c (panel over the FMC) + backlight.c"]
        PF["platform_h743.c (implements platform.h)"]
    end

    subgraph "Application Core (Host-Testable)"
        CE["calc_engine.c + calc_parse / calc_eval / calc_matrix / calc_format (Math Engine, stateless)"]
        CST["calc_state.c (the CalcContext_t: variables, matrices, ANS, MODE)"]
        STO["calc_store.c (STO: value→dest, home screen and programs)"]
        CS["calc_stat.c (Statistical Math)"]
        CH["calc_history.c (History Ring Buffer)"]
        EU["line_edit.c + key_text.c (the one line editor: typing, INS, DEL, cursor)"]
        MS["menu_state.c (Menu Navigation Helpers)"]
        PE["persist.c (Serialization)"]
        PRE["prgm_exec.c (Execution + Storage)"]
    end

    subgraph "UI Logic (LVGL: device and simulator)"
        CC["calculator_core.c (Dispatcher)"]
        GUI["graph_ui.c / graph_ui_range.c / ui_graph_zoom.c / ui_param_yeq.c / ui_matrix.c / ui_math_menu.c / ui_prgm.c (+ ui_prgm_ctl.c / ui_prgm_io.c / ui_prgm_exec.c / ui_prgm_mode.c) / ui_stat.c / ui_stat_edit.c / ui_draw.c / ui_vars.c / ui_yvars.c / ui_mode.c / ui_reset.c / ui_brightness.c / ui_battery.c / ui_busy.c / ui_menu_screen.c / ui_input.c / ui_error.c"]
        G["graph.c + graph_draw.c (Renderer + Smart Graph + DRAW + Graph_HandleKey dispatcher)"]
    end

    CC --> GUI
    CC --> CE
    CC --> STO
    PRE --> STO
    STO --> CE
    CC --> CST
    CE -. "context passed in" .- CST
    CC --> CS
    CC --> EU
    GUI --> EU
    CC --> PE
    CC --> PRE
    GUI --> G
    GUI --> CS
    PE -- "platform.h" --> PF
    PRE -- "platform.h" --> PF
    PRE -- "PrgmOutput_t (ui_prgm.c adapter)" --> CC
```

`Core/` (CubeMX-generated) is a dependency of everything but is never modified by hand.

**The core is a build boundary.** The host build compiles the core (`calc_*.c`, `expr_*.c`, `menu_state.c`, `crc32.c`, `key_text.c`, `prgm_exec.c`) as the `neo81_core` library with no LVGL on its include path, so a core file that reaches for the UI fails to compile; it may call the platform interface (`platform.h`), and each executable links one platform. The program executor reaches the UI only through its `PrgmOutput_t` callbacks (the screen, the UI mode through `running`, the MODE graph rows through `graph_mode`, DRAW, STAT and Y-VARS ON/OFF instructions through `instruction`), keeps its own running flag for the ON interrupt (`Prgm_IsRunning`) and its own copy of the running program's lines; its tests link the core alone. The UI layer is tested on the host too: `App/Tests/ui_test.h` links every portable module with the real LVGL on a headless display ([TESTING.md](TESTING.md#the-whole-calculator-on-the-host)).

**One line editor.** Every screen that edits text (Home, Y=, parametric Y=, RANGE, ZOOM FACTORS, matrix cells, STAT data values, the program editor and the program name) types through `line_edit.c`, part of the core. A `LineEdit_t` is a view over the screen's own storage (an equation, a cell, a program line), so the text stays where it was; `LineEdit_HandleKey` does typing, INS, DEL, CLEAR and LEFT/RIGHT, and its options say what X|T types and whether only a number or a name is accepted. The screens call it through `Calc_EditKey` (the calculator's one insert mode) and keep only their own keys: rows, ENTER, the = sign, and an after-edit hook, run when the result is `LE_EDITED`. Which groups of characters are one symbol (`sin`, `Disp`, `Y₁`, `Ans`) is `k_tokens[]` in `key_text.c`; each is written so no sequence of single keys types it (`CALC_SYM_*` in `calc_engine.h`: `²`, `⁻¹`, `→`, `R▶P`, and private-use characters for EE, 10^ and ³√). `test_editors` gives every editor the same keys.

---

## Directory Map

Full annotated directory tree: [TECHNICAL.md — Project Structure](TECHNICAL.md#project-structure).

The key distinction: **`App/` is yours, `Core/` is CubeMX's.** Never place custom code in `Core/` — it will be overwritten on the next CubeMX regeneration.

---

## Memory Layout

Flash banks, DTCM, AXI and D2 SRAM, and what lives where: [TECHNICAL.md — Memory Layout](TECHNICAL.md#memory-layout).

---

## Expression Evaluation Pipeline

```
User keypress
    │
    ▼
Token_t posted with Platform_PostToken() (keypadQueueHandle on the board)
    │
    ▼
Dispatch_Token()  [calculator_core.c]
    │  builds expression[] string character by character
    │
    ▼  (on ENTER)
Calc_Evaluate(CalcState_Get(), expr)  [calc_engine.c]
    │
    ├─ CalcParse_ToPostfix()  [calc_parse.c]
    │    ├─ tokenize()          infix string → tokens (variables read from the context)
    │    ├─ implicit_mul_pass() implied multiplication
    │    └─ shunting_yard()     infix → postfix, TI-81 order of evaluation
    └─ CalcEval_Rpn()         [calc_eval.c, calc_matrix.c]
         postfix → CalcResult_t (number or matrix)
```

---

## UI Extension Pattern

How to add a new feature screen and which modules own which modes: [TECHNICAL.md — UI Extensibility Pattern](TECHNICAL.md#ui-extensibility-pattern).

---

## Adding a New Math Function

Four-step procedure (keypad_map.h → keypad_map.c → key_text.c → calc_engine.c): [TECHNICAL.md — Adding New Functions](TECHNICAL.md#adding-new-functions).
