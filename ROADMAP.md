# Roadmap

Where Neo-81 is, and what comes next. The first table is the whole picture; each row links to the details below.

## At a glance

| | Stage | Status |
|---|---|---|
| **Now** | [Rev 1 boards arrive](#1-rev-1-boards-arrive) | Main board rev 1 received 2026-12-09; display carrier rev A (ordered 2026-11-30) not yet. Both frozen |
| **Next** | [Bring-up and fit check](#1-rev-1-boards-arrive) | Power, first flash over USB, display, keypad, then the case |
| **Done** | [Refactor for clarity and testing](#0-refactor-for-clarity-and-testing) | All eight steps finished 2026-12-03 |
| **Now** | [Port the firmware to the STM32H743](#2-firmware-port-to-the-stm32h743) | All eight drivers written (2026-12-03/04, USB last); verified by builds and host tests only until the boards arrive |
| **After the port** | [Validate features on the rev 1 board](#3-feature-validation-on-the-rev-1-board) | A dozen features are written and tested on the host and in the simulator, but not yet tried on real hardware |
| **Ongoing** | [Code health](#4-code-health) | Fold or retire the bring-up firmware at the port; test the screens and menus |
| **Later** | [Rev 2](#5-rev-2) | Whatever rev 1 teaches us; ideas are parked, not designed |
| **Ongoing** | [Presentation and releases](#6-presentation-and-releases) | Browser simulator, docs site, screenshot tests, releases and FAQ done 2026-12-07; hardware CI waits for rev 2 |

The calculator itself covers about 95% of the TI-81 Guidebook. What it does differently on purpose is listed in [docs/DEVIATIONS.md](docs/DEVIATIONS.md).

---

## 0. Refactor for clarity and testing

From the 2026-12-03 review. Goal: a codebase that is simple to read, built so tests catch as many classes of bug as possible. Done before the H743 port, so the port lands as one new platform implementation. Decisions: **`double`** for numbers, **refactor before the port**, **a desktop simulator**, **Unity** for tests.

1. [x] **CI runs everything** (2026-12-03): every suite under GCC, Clang and ASan + UBSan; coverage; cppcheck; both firmware images; `-Werror -Wshadow -Wfloat-conversion` on `App/`. The format check came in step 8.
2. [x] **Numbers are `double`** (2026-12-03): 10 digits shown, comparisons at 13, ERROR 01 at ≥ 1E100, underflow to 0; CRC-32 for saved data.
3. [x] **Tests** (2026-12-03): Unity; guidebook examples pressed key by key (`test_guidebook.c`, 17 menu examples wait for step 5); fuzzers for expressions, programs and saved data (portable driver in ctest, libFuzzer in CI); interrupted-save tests. The guidebook tests found the function-parenthesis and order-of-evaluation bugs.
4. [x] **`CalcContext_t`** (2026-12-03): the engine keeps no state; variables, matrices, ANS, MODE and the Y=/stat sources come in a context. The firmware's instance is `calc_state.c`; engine tests reset it per test. Five overlapping evaluate/prepare functions became `Calc_Evaluate`, `Calc_EvaluateAt`, `Calc_Parse`, `Calc_Eval`.
5. [x] **Tests run the real code** (2026-12-03): every suite beyond the engine runs on the whole calculator with the real LVGL, headless (`ui_test.h`); all 30 guidebook examples pass. No `HOST_TEST` and no stub headers remain (four headers, about 600 lines). The planned `*_logic.c` / `*_view.c` split per screen turned out unnecessary: the tests run the views instead of avoiding them, so drawing bugs fail tests too.
6. [x] **Platform layer and simulator** (2026-12-03): `platform.h` with F429, host-test and simulator implementations; the SDL simulator in `sim/` runs the real UI, with scripted keys and headless screenshots (CI smoke test). The README's animated demo comes from it (`sim/demo_gif.py`). Left: the H743 implementation, reusing the `bringup/` drivers.
7. [x] **Smaller units, one naming rule** (2026-12-03): `calc_engine.c` split into `calc_parse` / `calc_eval` / `calc_matrix` / `calc_format`, the tokenizer's 25 copies of the append code became one `emit()`; the graph cursor, zoom, RANGE and program-naming handlers lost their copied cases (147 → 29 lines for TRACE), each refactor pinned by a key-press test written first; about 150 UI functions renamed to `Module_Verb`; history-style comments removed. Those tests found two bugs: alpha-lock dropped ENTER/DEL/arrows, and Y= from ZOOM FACTORS ignored Param mode. The handlers still over 100 lines are flat switches of short cases.
8. **Layout and presentation:** [x] the core is a CMake library compiled without LVGL (`neo81_core`; moving files into `core/` / `ui/` folders was dropped: it would churn every path for no extra check); [x] README demo GIF from the simulator; [x] decision records in [docs/adr/](docs/adr/README.md). [x] a checked `.clang-format` (2026-12-03: `scripts/check_format.sh`, in CI; one reformat of `App/` and `sim/`, about 4,400 lines).

---

## 1. Rev 1 boards arrive

Two boards replace the TI-81's internals inside the original case ([hardware/](hardware/README.md)):

- **Main board** ([hardware/h7b0-board/](hardware/h7b0-board/README.md)): STM32H743, charger, USB-C, flash, and the 50 keypad contacts on its front, under the original rubber keypad.
- **Display carrier** ([hardware/display-carrier/](hardware/display-carrier/README.md)): holds the new 2.8" panel on the case's original screen posts and links to the main board by a 50-way flat cable.

Neither design changes now: anything found on the real boards goes into each board's *rev 2 parking lot* in its README.

**Before the boards arrive** (decided 2026-12-02):

- **Buy:** the LiPo cell: caliper the bay's inside width after the Dremel work, then **Adafruit #328 (2500 mAh) if it's ≥ 51 mm, otherwise #2011 (2000 mAh)** ([IC_GUIDE "Battery life and choosing the cell"](hardware/h7b0-board/IC_GUIDE.md#battery-life-and-choosing-the-cell)); check its polarity: JST pin 1 = cell +; a reversed plug can be re-pinned (cell notes in [BOM_DRAFT.md](hardware/h7b0-board/BOM_DRAFT.md)); a USB-C cable that carries data; a 1 × 8 2.54 mm header for J6; optionally an inline USB-C current meter. (The stale LCSC cart is deleted.)
- **No STM32CubeProgrammer** (decided 2026-12-04): `dfu-util` flashes both banks and the firmware's `info` prints the bootloader version.
- [x] **Bring-up firmware**, written 2026-12-02: [bringup/](bringup/README.md). One 40.6 KB image (bank 1 only, flashes with `dfu-util`) with a serial menu; each program is a command and reports over the USB serial port of #1. **Runs on the first board (2026-12-09)**: #1, #2, #5 and #6 pass (rev V, bootloader V9.2, 400 MHz from HSE, USB serial up; charger and flash as expected), after fixing the missing `-fno-strict-aliasing` (GOTCHAS #23). The README gives, per program, what to type, what to expect and what to check (it starts where [FIRST_FLASH.md](hardware/h7b0-board/FIRST_FLASH.md) step 11 leaves off).
  1. [x] USB CDC serial: the board enumerates as its own device (clock tree, USB33DEN, HSI48 + CRS). Also prints the REV_ID and the bootloader version byte. (`info`)
  2. [x] BQ25895 register dump over I²C, with a command to turn charging off (for a bench supply on J3). (`bq`, `bq chg off`)
  3. [x] Backlight on PD12 (never fewer than 4 edges, IC_GUIDE §6). (`bl 4`…`bl 16`)
  4. [x] Display init over the FMC and a test pattern (IC_GUIDE §8). (`lcd`, `lcd bus`)
  5. [x] Keypad scan: print each of the 50 keys, ON on PA0. (`key`)
  6. [x] W25Q128 read/write over QUADSPI (IC_GUIDE §5). (`qspi`, `qspi test`)
  - **Still open for bring-up:** programs 3 and 4 (`bl`, `lcd`), which wait for the display carrier; record the panel's orientation; FIRST_FLASH.md should link back to bringup/README.md, but hardware/ is frozen, so that waits until it reopens.
- **Power for the first tests:** USB only, no cell. Then a bench supply on J3 (3.6–4.2 V, about 0.5 A limit, polarity checked twice, never at the same time as a DFU flash). The Pi waits for a real cell.

**When the boards arrive:**

1. **First power and flash.** Follow [FIRST_FLASH.md](hardware/h7b0-board/FIRST_FLASH.md): USB DFU, symptoms and fixes, SWD as the fallback.
2. **Before plugging in a battery.** Check that the cell's connector has + on the pin the board expects (JST pin 1 = cell +), and measure where the case's battery recess starts relative to the display connector.
3. **Checks only the real boards can answer** (main board [ROUTING_PLAN.md](hardware/h7b0-board/ROUTING_PLAN.md) log): flat-cable continuity through the real carrier, resistors R28/R29 clear of the carrier, solder on the J5/J8/J2 legs not lifting the keypad mat.
4. **Fit check in the case:** the carrier on its posts, the main board's USB-C port in the case opening, the depth behind the display connector.
5. **Pi Zero 2 W bench checks** (optional add-on module). With a load resistor on J5 first, then a bare Pi: confirm the 5 V boost holds 4.84–5.28 V at TP16 with no dip when USB is plugged or unplugged, and check its ripple, load step and heat. Read the charger's VBUS_STAT after plug-in to confirm 500 mA. Details: [IC_GUIDE.md §4](hardware/h7b0-board/IC_GUIDE.md).
6. **Battery life.** Replace the estimates with measurements: bench-supply current per state, the Pi's share, series resistance, one real discharge and the charge put back ([IC_GUIDE "Checking it on the real board"](hardware/h7b0-board/IC_GUIDE.md#checking-it-on-the-real-board)).

---

## 2. Firmware port to the STM32H743

The firmware moves from the Discovery (STM32F429, RGB display, SDRAM) to the main board (STM32H743, 8080 display bus through the FMC, everything in internal RAM). Pin map: [PIN_PLAN.md](hardware/h7b0-board/PIN_PLAN.md). Every hardware rule below comes from [IC_GUIDE.md](hardware/h7b0-board/IC_GUIDE.md), which gives the datasheet reasons; read the section before writing the driver.

**Progress** (one driver at a time, each with host tests for its pure logic; verified by builds, host tests and the simulator only until the board arrives):

0. [x] **Skeleton** (2026-12-03): `Neo81-H743.ioc` at the root generating into `Core/` (`h743/generate.sh sync`), the F429 files retired, CMSIS-RTOS v2, `platform_h743.c`, the two-bank linker script `STM32H743VG_neo81.ld` (LVGL in bank 2, built `-Os`), RAM split over DTCM / AXI / D2, D-cache on (no DMA anywhere), REV_ID → LSEDRV and CRS source, LSE started without waiting (`App/HW/Board/`). CI builds Debug and Release.
1. [x] **Display** (2026-12-03): `App/HW/Display/lcd.c` over `lcd_logic.c` (FMC values, init table, ID check, landscape rotation in native scan order; host-tested, shared with bring-up). At first light: bring-up `lcd`'s red bar and black square pick `LCD_ROTATION` (bringup README table), check BGR and INVON; then the calculator's `lcd pattern`, with and without `lcd cpu`, checks rotation, chunks, MDMA and cache together. [x] (2026-12-04) Pixels go out by MDMA from two native-order buffers, and each refresh starts on TE; CPU writes if the MDMA fails, no wait if TE never comes (TECHNICAL "Display"). At first light: `info` should say `TE seen, MDMA`; scope TE at ≈ 70 Hz. [x] **Full framebuffer** (2026-12-08): LVGL draws into a 150 KB frame in D2 SRAM (direct mode), and each refresh goes out from TE in the panel's native row order, ahead of the scan, so none tears (`Lcd_FlushFrame`, `lcd_native_chunks`, host-tested). At first light: scroll a long history and switch screens, looking for a diagonal edge.
2. [x] **Backlight** (2026-12-03): `App/HW/Display/backlight.c` over `backlight_seq.c` (shared with bring-up); on after the first real frame. `[2nd][UP]`/`[2nd][DOWN]` step a 0–9 level (`ui_brightness.c`), shown upper right, saved in the persist block, default on RESET (DEVIATIONS). Holding the key waits for step 3's auto-repeat.
3. [x] **Keypad** (2026-12-03): `App/HW/Keypad/keypad_scan.c` task over `keypad_logic.c` (shared with bring-up): presses only, 15 ms debounce, matrix → TI-81 key IDs, ghost presses ignored, ON on PA0 through `Calc_PressOn()`. Held arrows repeat what their press did (`Dispatch_RepeatKey`), so `[2nd]` + held UP keeps stepping brightness. Key positions confirmed by bring-up's `key` on the first board (2026-12-09, 50 of 50), then the calculator's own scan with the console's `keys watch` (same day): all 50 keys and ON with the right names and key IDs, UP repeating at 400 ms then every 80 ms, 10 taps giving 10 presses, and 7 + 4 + 8 held ignoring 8 and the phantom 5. That run found MATH, TEST, PRGM, VARS and Y-VARS deadlocking the calculator (a nested LVGL lock, fixed; GOTCHAS #16). Second board, in the drilled case (2026-12-09): all 50 again, one event per press, no ghosts.
4. [x] **Storage** (2026-12-03): `App/HW/Storage/`: W25Q128 driver (`w25q.c`, boot sequence for a chip in any state, ES0392 2.7.4 in `Board_Init`), rotating slots with sequence numbers and CRC (`flash_store.c`, host-tested with power cuts), RAM copies loaded at boot (TECHNICAL "Saved data"). Left for step 5: no save below the low-battery warning (IC_GUIDE §5 rule 7). Left for step 7: `Storage_Sleep` before Stop.
5. [x] **Charger** (2026-12-03): `App/HW/Power/charger.c` over `charger_logic.c` / `bq25895_regs.c` / `i2c_timing.c` (shared with bring-up, which no longer has tests of its own): §2's start-up rules, CC → input limit, watchdog-fault recovery, battery voltage; saves refused on battery below 3.6 V. Since 2026-12-04 on its own task, the only user of I²C1, polling every second and on the INT line (PB5). Ship mode is step 7; a computer port's 500 mA came with step 8.
6. [x] **Pi power and USART2** (2026-12-03): `App/HW/Power/pi.c` over `pi_logic.c` (IC_GUIDE §4 rules 1–4, 7; host-tested). Open: see "Before the Pi goes in" below.
7. [x] **Low-power off** (2026-12-03): `App/HW/Power/power.c` over `power_logic.c` (host-tested). `[2nd][OFF]` and APD (5 min, new: DEVIATIONS) save, then backlight off, panel Sleep In, flash power-down, Stop (SVOS5, flash off), woken by ON (EXTI0) or the RTC every 10 min to re-read the USB-C source; after 4 h, Standby (WKUP pin PA0), with the RTC's 10-minute charger checks as short dark boots. Open: measure both off currents and the Standby floating-pin current (IC_GUIDE §9 Still to verify 3) before trusting the 4 h choice; storage off (ship mode, §9 rule 4) has no place in the TI-81's keys and isn't offered yet.
8. [x] **USB** (2026-12-04): `App/HW/Usb/usb.c`, TinyUSB (moved to `third_party/`, shared with bring-up) on its own task. [x] The link: one CDC serial port, connected only while a source is attached; a computer port's input limit follows it (100 mA, 500 mA once configured, HIZ in suspend with a cell seen; `charger_input`, host-tested); disconnected through the off. [x] A console on the serial port (`info`, `bq`, `keys` from the computer, TECHNICAL "USB"). [x] `dfu-util -e` (or the console's `dfu`) saves and restarts into the ROM bootloader, so JP1 is only for a firmware that won't start. **First board (2026-12-09), no display, no cell:** enumeration, the console (`info`, `bq`) and `dfu-util -e` → two-bank DFU flash → `:leave` back into the calculator all work (bootloader V9.2, so the V9.0 PWR_CR3 question doesn't arise). The Mac's USB-C port advertises 1.5 A on CC and the input limit goes straight to 1500 mA, as it should. Still at first light: the 500 mA step (needs a port with the default advertisement: a USB-A-to-C cable or a hub) and suspend → HIZ on a sleeping Mac, both with a cell in. If others build the board: ask pid.codes for a PID of our own (the device uses their shared test ID 1209:0001).
- [ ] **Battery life** (estimate 2026-12-08, [IC_GUIDE "Battery life"](hardware/h7b0-board/IC_GUIDE.md#battery-life-and-choosing-the-cell)): [x] the core sleeps between events (2026-12-09): a WFI in the FreeRTOS idle hook (`Power_Idle`, TECHNICAL "Architecture"), estimated to save ≈ 0.23 W of ≈ 0.6 W. On the first board the PC sits on the WFI in 29 of 30 samples, and USB, the console, `bq`, `dfu-util -e` and the keypad (`keys watch`) work with it; measure it with the rest of IC_GUIDE "Checking it on the real board" step 1 (J6 unplugged, power-cycled). There's no on-screen low-battery warning yet (the 3.6 V threshold only stops saves and the Pi). The Pi's part of this is in "Before the Pi goes in" below.
- [ ] **Off didn't come back with ON** (first board, 2026-12-09, no display, no cell): twice the board dropped off USB after sitting idle (APD's 5 minutes, then Stop, it seems: SWD read no core), and once ON didn't bring it back; a replug did. **Second board (2026-12-09, no display, no cell, no debugger): works.** APD's off then ON, and twice `[2nd][OFF]` then ON from the real keys: USB gone and back each time (≈ 10 s off). So board 1's miss was likely OpenOCD attached (its DBG_STOP keeps clocks running in Stop) or a missed press. Still to do: repeat on board 1 with OpenOCD detached, and with the panel fitted. Aside: the console's `keys 2nd ON` doesn't start the off (the board stays on USB); find out why or document it.
- [ ] **Temperature guard** (thermal estimate 2026-12-09, [hardware/THERMAL.md](hardware/THERMAL.md)): [x] charging (2026-12-09): the charger poll reads the MCU's sensor and turns charging off at ≥ 45 °C or < 2 °C (TECHNICAL "Charger"); host-tested, not yet run on the board. Still to do: check `info`'s temperature on the board against the room right after power-on (it also settles TS_CAL2's 110 vs 130 °C); measure the closed case (THERMAL.md "Measuring it" steps 1–2) and set `THERMAL_DIE_OFFSET_C10`. The Pi's rules (ICHG ≤ 500 mA while it's on, halt above ≈ 55 °C) wait for the Pi work.
- [ ] **Before the Pi goes in** (gathered 2026-12-08; the driver in step 6 exists, but nothing around it is ready). In order:
  1. **A way to turn it on.** Nothing calls `Pi_Request(true)`: add a calculator menu entry (or a console `pi on` / `pi off` first, for the bench). Bring-up and battery-life step 2 need it.
  2. **Off with the Pi running.** APD and `[2nd][OFF]` put the MCU in Stop, but the Pi holds its own power (IC_GUIDE §4 rule 6) and nothing checks the battery in Stop, so rule 7 (Pi off at 3.6 V) can't fire and a flat cell cuts the Pi without a clean shutdown. Decide: Off also shuts the Pi down, or Stop wakes on the RTC timer to check VBAT while the Pi is on (IC_GUIDE "Battery life").
  3. **Hung-Pi heartbeat** (rule 5): not written. Needs a heartbeat line from the Pi and a timeout in `pi_logic.c` that forces PB0 low.
  4. **The Pi's side**, a small service on the Pi: send one line on the UART once booted (the handshake `pi.c` waits for), shut down on `shutdown\n`, send the heartbeat. `config.txt`: `dtoverlay=gpio-poweroff,gpiopin=4,active_low=1`, HDMI and the ACT LED off. Read-only root filesystem. No serial console or login on the UART (it can capture the ROM bootloader in DFU, IC_GUIDE §1). Nothing ever on the Pi's USB port (IC_GUIDE §4 design rule).
  5. **Hardware first:** a real cell fitted (not the bench supply), and the J5 load-resistor checks passed (§1 "When the boards arrive" step 5, IC_GUIDE §4 "Still to verify" 1–3). Only then a bare Pi.

**New drivers**

| Driver | What changes |
|---|---|
| Display | FMC 8080 driver replaces LTDC + SDRAM; LVGL flushes to `0x60000000` (command) / `0x60020000` (data), framebuffer in internal RAM |
| Keypad | New 10 × 5 matrix on the main board instead of the TI-81's 7 × 8 ribbon; ON is its own pad (PA0) |
| Flash storage | W25Q128 over QUADSPI for user data (indirect mode, ≈ 50 MHz) |
| Charger | BQ25895 over I²C (address 0x6A, 100 kHz) |
| Backlight | AW9364 pulse-count dimming on PD12, plus a new user control: `[2nd][UP]` / `[2nd][DOWN]`, level 0–9, saved across power-off |
| Pi Zero 2 W | Power switch (PI_EN on PB0) and USART2 on PA2/PA3 |
| Power off | Stop, then Standby after 4 h, plus APD (`App/HW/Power/power.c`, TECHNICAL "Power off") |
| USB | OTG_FS device on PA11/PA12 (TinyUSB): serial console, the computer port's 500 mA, DFU restart (`App/HW/Usb/`, TECHNICAL "USB") |

<details>
<summary><b>Hardware rules the port must follow</b> (from IC_GUIDE; each one prevents a real failure)</summary>

**Flash layout and flashing** (IC_GUIDE §1)
- The STM32H743VG's 1 MB flash is split: 512 KB at `0x08000000` and 512 KB at `0x08100000`, with a gap between. Done: `STM32H743VG_neo81.ld` has two regions (Debug ≈ 245 KB + 272 KB; Release ≈ 163 + 272 KB; the old "≈ 820 KB" was the F429's `-O0` build).
- Only eight 128 KB sectors. Saved data (persist, PRGM) goes to the W25Q128 instead (decided 2026-12-03, IC_GUIDE §5), so no internal sector is erased at run time.
- Flash as ELF/HEX or a multi-element `.dfu`, not one `.bin`. ROM DFU V9.1 has a bank 2 erase bug.
- Keep `_estack` at least 16 bytes below the end of RAM, so `dfu-util :leave` and the jump to the bootloader work.

**Silicon errata** (ES0392, IC_GUIDE §1)
- Read `DBGMCU_IDC` REV_ID at boot. On rev Y (0x1003): run at ≤ 400 MHz, write LSEDRV = 01 for Medium-high drive (it is 10 on other revisions), and sync the CRS to the LSE, not USB SOF.
- Never enable LSE CSS. Leave PC13 in analog mode and never toggle it (it disturbs the 32 kHz crystal).

**Display, FMC** (IC_GUIDE §8)
- FMC kernel clock ≈ 80 MHz from a PLL (PLL1Q or PLL2R), not HCLK3: the panel needs 10 ns data hold.
- Mode A. Write ADDSET 2 / DATAST 3 (75 ns); read ADDSET 8 / DATAST 29. Set FMCEN in `FMC_BCR1`.
- Map the FMC region as Device / non-cacheable in the MPU. No byte stores or `memcpy` to the bank.
- Hardware-reset the panel at every boot (R1 holds RESX high). Init: F6h byte 3 = 00h and no B0h (the Discovery's init is for RGB mode).
- Before ship mode: Sleep In, then wait 120 ms.

**Backlight** (IC_GUIDE §6)
- One edge = brightest, 16 = dimmest. **Never send fewer than 4 edges**: fewer can drive the LEDs past the panel's 80 mA limit.
- First high ≥ 50 µs; each low 2 µs inside a critical section (a low over 500 µs resets the count).
- Backlight on only after the first frame is drawn; PD12 low before Stop.

**Charger, BQ25895** (BOM_DRAFT block 2, IC_GUIDE §2)
- Clear AUTO_DPDM_EN, HVDCP_EN, MAXC_EN and ICO_EN.
- Set the charge current to ≤ 0.5 C first (start at 500 mA). Raise the input limit only from the USB-C CC reading (PC4/PC5).
- Disable or kick the watchdog: a timeout restores the 2.048 A default charge current.
- Never use the charger's OTG boost: keep PB7 low.

**USB current** (IC_GUIDE §10)
- Set PWR_CR3 USB33DEN. VBUS presence comes from the charger's VBUS_GD bit (I²C, after INT on PB5).
- On a Default CC advertisement: input limit 100 mA until the host configures the device, then 500 mA. Set EN_HIZ on USB suspend.

**QUADSPI flash** (IC_GUIDE §5)
- ≈ 50 MHz with SSHIFT off (the read path only closes to ≈ 63 MHz without it). GPIO speed medium.

**Pi Zero 2 W** (IC_GUIDE §4; a bare Pi only, never USB peripherals)
- The Pi holds its own enable through R27 (GPIO4, `gpio-poweroff`). At boot, read PB0 as an input before driving it; release it to input once the Pi has booted.
- Turn the Pi off by asking it over UART. Drive PB0 low only to force off a hung Pi.
- Shut the Pi down before ship mode or DFU. Keep PA2/PA3 in analog mode while PI_EN is low.
- Raise PI_EN only with a cell present or an input limit ≥ 1.5 A.

**Keypad**
- KeyRow7 is on PC1, not PC13 (see the errata above).

**Unused pins**
- PA4, PA5, PA6, PA8, PB15, PC2_C, PC3_C, PD3 are not connected. Leave them, like PC13, in analog mode. Header J7 carries PA7, PA15, PB1, PB4, PC11, PC12, PD2.

**Open decision: what "off" means** (IC_GUIDE §9, rule 3)
- Stop (≈ 1.5 mA typical, up to ≈ 6.5 mA, instant wake) or Standby with PA0 as wake-up pin 1 (≈ 0.2 mA, cold boot ≈ 0.2–0.3 s with state saved first). Measure both on the bench.

</details>

---

## 3. Feature validation on the rev 1 board

These features are written and pass the host tests and the simulator, but haven't run on real hardware. **The Discovery is retired as a test platform** (decided 2026-12-03): they get checked on the rev 1 board once the port runs. Test steps for each are in [docs/hardware_checklist.md](docs/hardware_checklist.md).

| ID | Feature |
|---|---|
| P10 | PRGM execution |
| P28 | Cursor rendering refactor |
| P29h | DRAW menu, plus interactive cursor-pick |
| P30h | STAT |
| P31h, P32h | VARS and Y-VARS menus |
| P33h | Connected / Dot mode |
| P35h | Parametric graphing |
| P38h | Sequential / Simultaneous |
| P40h | Polar coordinate display |
| — | Free cursor + TRACE toggle; `Input` with no argument (graph exploration) |

---

## 4. Code health

The project keeps a rule that complexity is paid down as fast as it is added (see [CONTRIBUTING.md](CONTRIBUTING.md#complexity)). Open items:

- **`bringup/` is a second firmware next to the calculator** (added 2026-12-02, ≈ 3 k lines plus vendored CMSIS and TinyUSB). Decided at the start of the port (2026-12-03): each pure `*_logic.c` / `*_regs.c` / `*_seq.c` file moves into `App/HW/<area>/`, `bringup/` builds it from there, and its test moves to Unity in `App/Tests/`, so there is one copy of each hardware rule (done: `rev_policy`). Bring-up's register-level drivers stay its own (the port uses the HAL). Once bring-up is done on the board, retire `bringup/`.
- **Screens and menus are thinly tested** (host-test line coverage, 2026-12-05). The math, storage and program executor are at 90–100%, and graphing now is too (`graph.c` 95%, `graph_raster.c` 100%, the graph screens 76–83%, ZOOM 94%: `test_graph_plot`, `_zoom`, `_explore` and `test_draw` check every pixel against `graph_probe.h`), and the parametric Y= screen is at 98%. DRAW sat at 9–11% and was broken for six months with nothing failing (fixed 2026-12-05, `test_draw.c`); STAT went from 11–17% to 73% (data editor) and 93% (menus, results) with `test_stat_screens.c` (2026-12-06), which found four bugs, one making the guidebook's own 1-Var example wrong; the MATRX editor went from 30% to 88% with `test_matrix_screens.c` (2026-12-06), which found seven, among them Row+ and *Row+ storing in the wrong row, so the p. 6-12 example came out wrong; VARS went from 11% to 86% and Y-VARS from 25% to 80% with `test_vars_screens.c` (2026-12-06), which found DIM and RNG copying a value that couldn't be stored to, and `"expression"→Yn` storing on the menu key, quotes and all, without selecting the function; the ZOOM suite (2026-12-06) found typing on a RANGE or ZOOM FACTORS value not replacing it (-10, 5 typed: 510) and moving over one rounding it to 4 digits, ZOOM during Box going to the graph, no ERROR 12, and a hang drawing tick marks closer than a dot; the PRGM suite `test_prgm_screens.c` (2026-12-06; the editor 77% → 88%, the PRGM screens 57% → 75%, the editor's EXEC and MODE menus 17% and 35% → 74% and 100%) found STO not turning alpha on in the editor, 2nd ENTRY doing nothing there, GRAPH not leaving it, INS ENTER not inserting a command, ERASE not returning to the Home screen, and MODE opening the MODE screen instead of the program's MODE menus; the MATH suite `test_math_screens.c` (2026-12-07; the MATH menu 51% → 98%) found `NDeriv(` taking the TI-82's arguments instead of the guidebook's `NDeriv(expr,ΔX)` at the current X, `Round(x)` without its optional second argument a syntax error, P▶R(1,π) giving Y = 1.2E-16 instead of 0, ALPHA not cancelling alpha (so the guidebook's way to seed Rand typed a letter), no seeding Rand at all, and the menu names not the guidebook's; the parametric Y= suite `test_param_screens.c` (2026-12-07; 61% → 98%) found its = signs not showing which pairs are selected (p. 4-3) and MATH, TEST, VARS and Y-VARS not opening from it, so the inverse of p. 9-10 (X₂t=Y₁t) couldn't be typed. Fix: chapter by chapter, turn the guidebook's examples for each screen into a `neo81_ui_test` suite that presses the keys and checks the screen, as `test_draw.c` does. The chapter 9 suite `test_applications.c` (2026-12-07) types the guidebook's five programs into the editor key by key and runs them with its inputs; it found MATRX in the matrix edit screen reopening the menu on EDIT (so the book's own keys for p. 9-2 picked `*Row(`), `Input Xmin` storing to X, and ENTER on a blank line not running a program again after it had shown a message. The chapter 8 instructions suite `test_prgm_control.c` (2026-12-07) found a blank line after `Prgm1` and after each Disp message, so a program's output didn't follow line after line as on p. 8-12, and a bare `Input` (its space deleted) a syntax error instead of the graph. The chapter 1 suite `test_operating.c` (2026-12-08) found `^` grouping right to left (2^3^2 was 512, not 64), the MODE screen's words not the guidebook's (Normal, Radian, Func, Sequential, Pol), RESET's 1:No always going Home, and MATRX and STAT doing nothing on the Y=, RANGE and ZOOM FACTORS screens; it also found both minus keys typing the same `-` (`9*-7` was -63, not ERROR 06), fixed the same day with a negation sign of its own. Every chapter now has a suite; what's left is coverage of the screens the guidebook only mentions. Measure with `-DCOVERAGE=ON` (TESTING.md).
- **`keys watch` adds bench-only state to the keypad task** (added 2026-12-09): `App/HW/Keypad/keypad_scan.c` `note()` / `Keypad_Watch()` / `Keypad_NextWatched()`, a flag and a 32-deep queue read by `console_board.c`, only for checking keys without a display. Fix: once the panel is fitted and the keys have been seen on screen, decide whether it earns its place; if not, remove it with its `console.c` part (`Console_KeyEvent`, the `watch` hook) and `kp_watch_t`.

---

## 5. Rev 2

Nothing is designed yet. Ideas wait in parking lots so rev 1 could finish:

- Feature ideas: [hardware/REV1_SCOPE.md](hardware/REV1_SCOPE.md#rev-2-parking-lot)
- Main board fixes found at bring-up: [main board README](hardware/h7b0-board/README.md#rev-2-parking-lot)
- Display carrier fixes: [carrier README](hardware/display-carrier/README.md#rev-b-parking-lot)

---

## 6. Presentation and releases

From a 2026-12-07 comparison with well-run GitHub projects (ripgrep, curl, NumWorks Epsilon, Klipper, Flipper Zero firmware). The engineering side (CI, sanitizers, fuzzing, coverage, ADRs) already matches them; these are the gaps, most valuable first.

1. [x] **Simulator in the browser** (2026-12-07): `sim/` builds with Emscripten (ASYNCIFY, IndexedDB for saved data, a clickable keypad in `sim/web/shell.html`) and `pages.yml` publishes it at `/sim/`.
2. [x] **Firmware releases and a changelog** (2026-12-07): `CHANGELOG.md` and `release.yml` (tag `vX.Y.Z` → Linux, macOS and web simulator builds, notes from the changelog). Simulator only until bring-up (decided 2026-12-07); `v0.2.0` is the first. [ ] Add firmware (`.elf`, multi-element `.dfu`, see §2) to the release once it has run on the board.
3. [x] **Screenshot comparison tests** (2026-12-07): `sim/check_shots.py` against `sim/golden/`, in CI (TESTING.md).
4. [x] **Docs site** (2026-12-07): MkDocs Material from `docs/`, strict build, links outside `docs/` rewritten to GitHub (`scripts/mkdocs_hooks.py`).
5. [ ] **Hardware CI** (KiBot): ERC, DRC, gerbers, BOM and renders on every push to `hardware/`. Rev 1 is frozen, so this starts with rev 2 (run it on rev 1 once, read-only, to get a baseline).
6. [x] **Dependabot** for the GitHub Actions and a **README FAQ** (2026-12-07).
7. [x] **Repository hygiene** (2026-12-07, from a second comparison, with 20 projects including Zephyr, QMK, LVGL, FreeRTOS and Glasgow): `.gitattributes` (LF text, binary CAD, vendored code kept byte for byte and out of the language statistics), actions pinned to commit SHAs with a read-only token, `check_sync.sh` in CI and in a pre-commit hook (`scripts/git-hooks/`), `SHA256SUMS` and a provenance attestation on each release.
8. [x] **CodeQL** (2026-12-07): `codeql.yml`, security and quality queries over the host tests and both firmwares, beside cppcheck.
