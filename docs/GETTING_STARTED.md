# Getting started

From a fresh clone to Neo-81 built for the main board (STM32H743, [hardware/h7b0-board/](../hardware/h7b0-board/README.md)), or running on your computer with no hardware at all.

The firmware was developed on an STM32F429I-DISC1 with a TI-81 keypad wired to it (the photo in the README). That prototype is retired: its setup and wiring are in the git history, before the H743 port.

**No hardware?** Build and run the test suite or the desktop simulator on any computer: skip to [step 4](#4-run-the-host-tests-and-the-simulator-no-board-needed).

---

## 1. What you need

| Item | Notes |
|---|---|
| The main board (rev 1) and the display carrier (rev A) | [hardware/](../hardware/README.md) |
| A USB-C cable that carries data | Power and flashing over the chip's own USB DFU bootloader |
| Optional: a 3.3 V USB-UART adapter and a 1 × 8 header on J6 | The SWD and serial fallback ([FIRST_FLASH.md](../hardware/h7b0-board/FIRST_FLASH.md)) |

**Software** (macOS shown; Linux uses `apt` with the same package names):

```bash
brew install --cask gcc-arm-embedded   # ARM GCC toolchain, 14.x or later
brew install cmake ninja dfu-util      # build system and flasher
```

Everything else (ST's HAL drivers, CMSIS, FreeRTOS and LVGL) is already in the repo. You don't need STM32CubeMX to build; you need it only to change the `.ioc` ([h743/README.md](../h743/README.md)).

---

## 2. Before the first power-up

Follow [FIRST_FLASH.md](../hardware/h7b0-board/FIRST_FLASH.md): the checks before plugging in, putting the board into DFU (JP1), and what to do when no DFU device appears. The bring-up firmware ([bringup/](../bringup/README.md)) tests each part of the board on its own and is the right first image.

---

## 3. Build and flash

```bash
git clone https://github.com/mndxc/neo-81.git
cd neo-81
cmake --preset Debug
cmake --build build/Debug
```

The `Debug` preset selects the ARM toolchain. If `arm-none-eabi-gcc` isn't found, put the toolchain on your `PATH` first.

The build writes `neo81.elf`, `neo81.hex` and one `.bin` per flash bank. The image spans both banks of the STM32H743VG, which sit 512 KB apart, so it is never flashed as a single `.bin` ([IC_GUIDE §1](../hardware/h7b0-board/IC_GUIDE.md), "The VG's 1 MB isn't contiguous"). With the board in DFU:

```bash
dfu-util -a 0 -s 0x08000000 -D build/Debug/neo81-bank1.bin
dfu-util -a 0 -s 0x08100000:leave -D build/Debug/neo81-bank2.bin
```

Two steps on purpose: ROM bootloader V9.1 returns from a bank 2 erase before it has finished, so bank 2 gets its own command. Each takes about a minute (first board, 2026-12-09). The `Error during download get_status` after `Submitting leave request...` is normal: the bootloader starts the firmware before it answers.

**On macOS, each new USB device needs your OK:** the first time the calculator's serial port, and then the ROM bootloader (`0483:df11`), appear, macOS asks whether to allow the accessory to connect, and until you allow it the device is enumerated but nothing can open it (`dfu-util -l` lists nothing, no `/dev/cu.usbmodem*`). The popup is easy to miss.

**Once the calculator firmware runs, JP1 isn't needed:** with the board on USB, `dfu-util -e` makes it save and restart into the ROM bootloader (or type `dfu` in its serial console). `dfu-util -l` lists `0483:df11` about a second later; then flash as above. JP1 stays the way in when the firmware won't start. Over SWD (J6), or with STM32CubeProgrammer, flash `neo81.elf` or `neo81.hex` in one go. With OpenOCD, set `DUAL_BANK` before the target file, or it knows only bank 1 and the verify fails (`no flash bank found for address 0x08100000`). With an HLA ST-LINK (such as the F429 Discovery's), don't use `transport select swd`:

```bash
openocd -f interface/stlink.cfg -c "adapter speed 400" -c "set DUAL_BANK 1" -f target/stm32h7x.cfg \
        -c "reset_config none" -c init -c "program build/Debug/neo81.elf verify reset exit"
```

---

## 4. Run the host tests and the simulator (no board needed)

```bash
cmake -S App/Tests -B build-tests && cmake --build build-tests
ctest --test-dir build-tests
```

Every suite must pass; CI runs the same on every push. What each suite covers, and how to add one: [TESTING.md](TESTING.md).

The calculator itself, in a window ([sim/](../sim/README.md)):

```bash
cmake -S sim -B build-sim && cmake --build build-sim && ./build-sim/neo81-sim
```

---

## 5. Troubleshooting

| Symptom | Cause and fix |
|---|---|
| **No DFU device** | [FIRST_FLASH.md](../hardware/h7b0-board/FIRST_FLASH.md) "Symptoms and fixes" (bootloader V9.0 needs an extra reset) |
| **The board stops at boot, nothing on the screen** | If printf of doubles is missing, `App_DefaultTask_Run()` stops in `Error_Handler()`. The linker needs `-u _printf_float` (it's in `cmake/gcc-arm-none-eabi.cmake`; GOTCHAS #2) |
| **Link error: a region overflowed** | `STM32H743VG_neo81.ld` says what goes where; bank 2 holds LVGL, bank 1 the rest |
| **`arm-none-eabi-gcc` not found** | Put the ARM toolchain on your `PATH` (step 3) |
| **Red squiggles on every `#include` in VS Code** | Disable the Microsoft C/C++ extension for this workspace, build once to create `compile_commands.json`, and restart clangd |

**Changing the CubeMX project** (`Neo81-H743.ioc`): never generate code into the repo. `h743/generate.sh sync` regenerates in a scratch folder and copies back only what CubeMX owns ([h743/README.md](../h743/README.md)); read gotcha #1 in [GOTCHAS.md](GOTCHAS.md) first.

Still stuck? Open an issue with your board, the exact error or a photo of the screen, and your OS and toolchain version.
