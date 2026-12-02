# Getting started

From a fresh clone to Neo-81 running on a development board. This is the **prototype** setup: an STM32F429I-DISC1 wired to a TI-81's keypad. The custom boards that will replace it are in [hardware/](../hardware/README.md).

**No hardware?** You can build and run the full test suite on any computer: skip to [step 4](#4-run-the-host-tests-no-board-needed).

---

## 1. What you need

| Item | Notes |
|---|---|
| [STM32F429I-DISC1](https://www.st.com/en/evaluation-tools/32f429idiscovery.html) | The development board: STM32F429 MCU, 2.4" display, 8 MB SDRAM, built-in ST-Link programmer |
| A TI-81 | For its keypad. PCB revision b is the one mapped below |
| Thin hookup wire, Dupont jumpers | 28–30 AWG, from the keypad board to the Discovery's headers |
| Mini-USB cable | Power, flashing and debugging |

**Software** (macOS shown; Linux uses `apt` with the same package names):

```bash
brew install --cask gcc-arm-embedded   # ARM GCC toolchain, 14.x or later
brew install cmake ninja open-ocd      # build system and flasher
```

Optional: VS Code with the **stm32-cube-clangd** extension, for code navigation and a build button.

Everything else (ST's HAL drivers, CMSIS, FreeRTOS and LVGL) is already in the repo. You don't need STM32CubeMX to build.

---

## 2. Wire the keypad

The TI-81 keypad is a **matrix**: 7 columns × 8 rows of contacts, plus a separate ON key. The firmware drives the columns and reads the rows ([how matrices work](https://pcbiot.com/how-keypad-matrix-works/)).

On a **rev b** board, remove the original keypad controller chip and solder wires to its empty pads, then run them to the Discovery's GPIO headers.

**Which pad is which.** The keypad traces on the back of the board, colour-coded by row and column:

![TI-81 rev b PCB: keypad trace map](images/TI-81bPCB_Mapped2.jpg)

The controller chip's pads after removal. Columns land on pins 59–65, rows on 70–77, ON on pin 5:

![Keypad controller pad assignments](images/IC_Matrix_pins.jpg)

**Where each wire goes:**

| Signal | Discovery pin | Chip pad (rev b) | | Signal | Discovery pin | Chip pad (rev b) |
|---|---|---|---|---|---|---|
| Column A1 | PE5 | 60 | | Row B1 | PG9 | 77 |
| Column A2 | PE4 | 61 | | Row B2 | PD7 | 76 |
| Column A3 | PE3 | 62 | | Row B3 | PC11 | 75 |
| Column A4 | PE2 | 63 | | Row B4 | PC8 | 74 |
| Column A5 | PB7 | 64 | | Row B5 | PC3 | 73 |
| Column A6 | PB4 | 65 | | Row B6 | PA5 | 72 |
| Column A7 | PB3 | 59 | | Row B7 | PG2 | 71 |
| ON key | PE6 | 5 | | Row B8 | PG3 | 70 |

The firmware's copy of this table is in `App/HW/Keypad/keypad.h`.

> **Other board revisions.** TI made the TI-81 with several PCB layouts. On a different revision, trace each keypad contact to the chip with a multimeter and match it to the signal names above. A mapping for another revision is one of the most useful contributions you can make: please open an issue or PR.

---

## 3. Build and flash

```bash
git clone https://github.com/mndxc/STM32F429-TI81-Calculator.git
cd STM32F429-TI81-Calculator
cmake --preset Debug
cmake --build build/Debug
```

The `Debug` preset selects the ARM toolchain. If `arm-none-eabi-gcc` isn't found, put the toolchain on your `PATH` first (for ST's bundled copy, `~/Library/Application Support/stm32cube/bundles/gnu-tools-for-stm32/<version>/bin`). In VS Code, the build button in the status bar does the same.

Plug in the Discovery and flash with OpenOCD:

```bash
openocd -f board/stm32f429disc1.cfg \
  -c "program build/Debug/STM32F429-TI81-Calculator.elf verify reset exit"
```

The calculator starts on the home screen. To debug, use VS Code's Run and Debug panel with the *STM32Cube: STM32 Launch ST-Link GDB Server* configuration.

---

## 4. Run the host tests (no board needed)

```bash
cmake -S App/Tests -B build-tests && cmake --build build-tests
ctest --test-dir build-tests
```

Every suite must pass; CI runs the same on every push. What each suite covers, and how to add one: [TESTING.md](TESTING.md).

---

## 5. Troubleshooting

| Symptom | Cause and fix |
|---|---|
| **White screen after flashing** | The display doesn't always reset with the MCU over SWD. Unplug and replug the USB cable |
| **Numbers show as blank** | Float `printf` support is missing. The linker needs `-u _printf_float` (it's in `cmake/gcc-arm-none-eabi.cmake`); without it, the firmware blinks its LED at 10 Hz at startup |
| **No keys work, or the wrong ones** | Check the wiring against the table in step 2, with a multimeter in continuity mode |
| **`arm-none-eabi-gcc` not found** | Put the ARM toolchain on your `PATH` (step 3) |
| **`cube-cmake: not found` in VS Code** | Your local `.vscode/settings.json` overrides `PATH`; it must include the ARM toolchain and the STM32Cube extensions' binaries. After an extension update, fix the version folder in that path |
| **Red squiggles on every `#include` in VS Code** | Disable the Microsoft C/C++ extension for this workspace, build once to create `compile_commands.json`, and restart clangd |
| **GDB can't connect after `2nd` + `ON`** | The prototype is sitting on its "Powered off" screen. Press `ON`, then reconnect ([why](POWER_AND_DISPLAY.md)) |
| **Display noise or flicker on your own wiring** | The pixel clock is tuned for the prototype's wiring ([POWER_AND_DISPLAY.md](POWER_AND_DISPLAY.md#display-clock)) |

**Changing the CubeMX project** (`.ioc`): regenerating resets several settings the firmware depends on. Read [TECHNICAL.md, "Build Configuration"](TECHNICAL.md#build-configuration--read-before-building) and gotcha #1 in [GOTCHAS.md](GOTCHAS.md) first.

Still stuck? Open an issue with your board, the exact error or a photo of the screen, and your OS and toolchain version.
