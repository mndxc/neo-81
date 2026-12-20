# Main board bring-up firmware (rev 1, STM32H743VGT6)

A small test firmware for the first days with the rev 1 main board. It is **separate from the calculator firmware**: its own folder, its own CMake build, no HAL, no LVGL. It has six bring-up programs, one per part of the board (below); what is left to run is in [ROADMAP.md](../ROADMAP.md) §2.

**Status: running on the first rev 1 board (2026-12-09).** Programs 1 (`info`), 2 (`bq`), 5 (`key`, 50 of 50) and 6 (`qspi`, `qspi test`) pass; 3 and 4 wait for the display carrier. The first image never enumerated: it was built without `-fno-strict-aliasing`, which TinyUSB needs (GOTCHAS #23). Everything it does follows [PIN_PLAN.md](../hardware/h7b0-board/PIN_PLAN.md) and [IC_GUIDE.md](../hardware/h7b0-board/IC_GUIDE.md); each rule has the IC_GUIDE section next to it in the code.

Read [FIRST_FLASH.md](../hardware/h7b0-board/FIRST_FLASH.md) first. It covers the checks before the first plug-in, putting the board into DFU (JP1), and what to do when no DFU device appears. This README starts where FIRST_FLASH.md step 11 says "flash a first test program".

## One image with a menu, not six programs

The six programs are commands in one image, typed over the USB serial port:

| Program | Command | What it tests |
|---|---|---|
| 1 USB CDC serial | `info` | clock tree, USB33DEN, HSI48 + CRS, REV_ID, bootloader byte |
| 2 BQ25895 | `bq`, `bq boot`, `bq chg off` | I²C1, charger registers, charging on/off |
| 3 Backlight | `bl 4`…`bl 16`, `bl off` | AW9364 pulse count on PD12 |
| 4 Display | `lcd`, `lcd id`, `lcd bus` | FMC, ILI9341 init, test pattern, 16 data lines |
| 5 Keypad | `key` | 10 × 5 matrix + ON |
| 6 Flash | `qspi`, `qspi test` | W25Q128 ID, erase/program/verify over QUADSPI |

Why one image:
- **Every program needs program 1 anyway.** Programs 2–6 report over the USB serial port, so each one would carry the same clock and USB code.
- **One image means one flash.** With JP1 needing a bridge or a reset for each DFU entry, that saves five rounds. After the first flash, the `dfu` command reboots into the ROM bootloader with no JP1 at all.
- **It stays small.** The image is **40.6 KB** (8 % of bank 1; RAM 7.6 KB of 128 KB DTCM).
- **Nothing runs until you ask.** At boot only program 1 and the charger's start-up rules run (IC_GUIDE §2: they must run first on every boot). The backlight, display, keypad and flash wait for their commands. So a fault in one part can't stop you from testing the others.

## Build

You need the Arm GNU Toolchain (no sudo: the macOS tarball unpacked in `~/opt/`), CMake and Ninja.

```sh
cmake -S bringup -B bringup/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=bringup/cmake/arm-gcc.cmake
cmake --build bringup/build
```

- **Output:** `bringup/build/neo81_bringup.bin`, `.hex` and `.elf`.
- **Toolchain path:** the toolchain file looks in `~/opt/arm-gnu-toolchain-14.3.rel1-darwin-arm64-arm-none-eabi/bin`. Use `-DARM_TOOLCHAIN_DIR=…` for another location.
- **Size checks at build time:**
  - The build prints `arm-none-eabi-size` and the linker's memory use.
  - The linker script is bank 1 only (`0x08000000`, 512 KB), so an image that grew past it would fail to link.
  - It also fails if `_estack` isn't at least 16 bytes below the end of DTCM.

Size at the last build:

```
   text    data     bss     dec     hex  filename
  40456     140    7432   48028    bb9c  neo81_bringup.elf
FLASH: 40604 B of 512 KB (7.74 %)   DTCM: 7564 B of 128 KB (5.77 %)
```

**Host tests:** the pure logic (pulse-count timeline, keypad decode and debounce, charger register decode, I²C and FMC timing, CRS values, flash ID decode) is shared with the calculator firmware and lives in `App/HW/<area>/`; its tests are in the calculator's suite (`App/Tests`, [TESTING.md](../docs/TESTING.md) "Board drivers"). They need no ARM toolchain:

```sh
cmake -S App/Tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
```

## Flash and connect

**Power:** USB only, no cell, no display FFC, nothing on J6, no Pi (FIRST_FLASH.md "Before the first plug-in"). Connect the display only for program 4.

1. Put the board in DFU (FIRST_FLASH.md steps 4–6: JP1 bridged at power-on, `dfu-util -l` shows `0483:df11`).
2. Flash:
   ```sh
   dfu-util -a 0 -s 0x08000000:leave -D bringup/build/neo81_bringup.bin
   ```
3. Un-bridge JP1, unplug, wait 2 s, plug in again. (`:leave` may start it without a replug, but a replug is the sure way.)
4. Within about 3 s (up to 7 s on a rev Y chip, see below), a new serial port appears: `/dev/cu.usbmodem*` on macOS. Its USB ID is **1209:0001**, its product name is "Neo-81 main board bring-up", and its serial number is the chip's UID.
   ```sh
   ls /dev/cu.usbmodem*
   screen /dev/cu.usbmodemXXXX 115200      # quit: Ctrl-A then K; the baud rate is ignored on USB
   ```
5. Press Enter. Everything printed since boot is replayed when the terminal opens, then you get a `>` prompt. Type `help`.

**Re-flashing later:** type `dfu`. The board reboots into the ROM bootloader without JP1. Then run the same `dfu-util` command. If the `dfu` command doesn't bring up `0483:df11`, use JP1 as before.

**If USB never comes up**, the same text goes out on USART1 at **115200 8N1** on J6 (pin 6 = PA9 TX, pin 7 = PA10 RX, pin 8 = GND, 3.3 V levels). That needs a header on J6 (FIRST_FLASH.md "SWD fallback"). Unplug the adapter before any DFU flash: the bootloader listens on PA10.

---

## Program 1: USB serial, clocks, chip revision (`info`)

Runs at every boot. `info` prints it again.

**You should see** (values vary):
```
Neo-81 main board bring-up, built ...
  MCU        : DEV_ID 0x450, REV_ID 0x2003 (rev V), UID ...
  bootloader : 0x91 at 0x1FF1E7FE (...)
  supply     : LDO, ACTVOSRDY 1, VOS1 ready 1, PWR_CR3 0x... -> 0x...
  clocks     : SYSCLK 400 MHz from PLL1 <- HSE 8 MHz; HCLK 200, APB 100, FMC 80 (PLL1Q), QSPI 50 MHz
  LSE        : LSEDRV 2 written (read back 2), running
  USB        : USB33DEN set, USB33RDY 1; HSI48 1; CRS synced to USB SOF, TRIM ..., ISR ...
               mounted 1, terminal open 1
  pins       : PA0 (ON) high (released), PB0 (PI_EN) reads 0 (input, never driven), PB7 (OTG) low
  backlight  : off
  charger    : BQ25895, ..., VBUS_GD 1, rules 1-3 OK
```

**Record these:**
- The **REV_ID** and the **bootloader byte**, in IC_GUIDE §1 "Still to verify". The byte decides which DFU traps apply (FIRST_FLASH.md table).
- Whether the **LSE** started, and how long it took.

| If you see | Check |
|---|---|
| No serial port at all | Is it in DFU instead (`dfu-util -l`)? JP1 still bridged. If neither appears: the clock or USB setup failed before anything printed. Use the J6 UART: the same report goes there from the first line. |
| `HSE DID NOT START` | Y1 (8 MHz) or its load capacitors. The firmware falls back to HSI 64 MHz, still 400 MHz SYSCLK, and USB still works (HSI48). |
| `PLL FAILED` | It runs at 64 MHz from HSI. Note the line and report it: every rate below is then wrong. |
| `USB33RDY 0` | USB can't work. If you just came from `dfu-util …:leave` on bootloader < V9.1, the supply settings are locked until a full power cycle: unplug and replug (IC_GUIDE §1 Gotchas). |
| `LSE … NOT READY` | Y2 (32.768 kHz), its capacitors, or PC14/PC15. **On rev Y the firmware waits up to 5 s for the LSE before starting USB** (the CRS has to sync to the LSE on rev Y, ES0392 2.2.3), so expect a slow enumeration there. Without the LSE, USB on rev Y runs on untrimmed HSI48 (±1 %) and may be unreliable. |
| `CRS not running` | HSI48 didn't start. Same cause as no USB. |
| `REV_ID 0x0000 (rev ?)` | The debug ID register wasn't readable. The firmware then picks settings that work on every revision: LSE drive High (LSEDRV 11) and CRS on the LSE. Report it. |
| `PA0 (ON) LOW` with no key held | D2 or the ON key's net (PIN_PLAN "KEY_POWER"). |

---

## Program 2: charger (`bq`)

At every boot, the firmware does these steps before anything else touches I²C1 (IC_GUIDE §2 Firmware):
1. Reads all 21 registers as the charger left them (`bq boot` prints this snapshot).
2. Applies rules 1–3:
   - charge current 512 mA (bring-up starts at ~500 mA, not the 2 A default)
   - charger watchdog off
   - D+/D− detection, HVDCP, MaxCharge and ICO off
3. Reads the registers back to confirm the writes.

Commands:
- `bq`: decodes every register now, one line each.
- `bq boot`: shows what the charger said before the firmware changed anything.
- `bq init`: re-applies the rules.
- `bq chg off` / `bq chg on`: clears/sets CHG_CONFIG. Use **`bq chg off` before a bench supply goes on J3** (ROADMAP §1, "Bench supply on J3").
- `bq adc`: starts one ADC conversion and prints VBAT, VSYS, VBUS, ICHG and TS.

**You should see**, with USB only and no cell:
- REG14 decodes as BQ25895.
- REG0B shows VBUS_STAT "Unknown adapter (500 mA)" or "USB host SDP", with PG = 1.
- REG0C shows no fault (it is printed twice: the first read is the latched fault, the second the present state).
- REG04 = 512 mA and REG07 watchdog off.

| If you see | Check |
|---|---|
| `no answer at I2C 0x6A` | U2 soldering, pull-ups R8/R9, PB8/PB9. Without the charger the rest still runs. |
| `rules 1-3 FAILED` | A write didn't stick: note which register. Re-run `bq init`. |
| `WATCHDOG_FAULT seen` | The charger's own watchdog expired before boot and reset its registers. The firmware re-applies the rules. Harmless at the first boot (watchdog on is the power-up default); it shouldn't repeat while the firmware runs. |
| A CHRG_FAULT or NTC fault with no cell | TS is wired for the cell's thermistor, and with no cell TS can read "cold" or "hot". Record it and check against IC_GUIDE §2 before fitting a cell. |
| VBUS_STAT says DCP/HVDCP | Detection wasn't off in time at power-up. Re-check `bq boot`. |
| `bq adc` says `conversion still running!` with no cell | Expected (first board, 2026-12-09): with nothing to charge the charger keeps re-detecting, and CONV_START stays high meanwhile. `bq chg off` first and it finishes (VSYS ≈ 3.66 V, VBAT 0). |
| `bq boot` already shows 512 mA and the watchdog off | The charger runs from VBUS, so it keeps its registers through an MCU reset or reflash. Unplug USB for a true power-up snapshot. |

The input current limit (IINLIM) stays at the charger's own value (500 mA after detection). The firmware doesn't change it in bring-up.

---

## Program 3: backlight (`bl`)

Needs the display FFC fitted, because the AW9364 drives the panel's LEDs. Power off before you plug in the FFC.

- `bl 4` … `bl 16` sets brightness by pulse count. 4 is brightest, about 65 mA (at most 76 mA worst case). 16 is dimmest, about 5 mA. The console prints the expected current.
- `bl off` holds PD12 low.
- **`bl 1`, `bl 2` and `bl 3` are refused.** In the worst case they exceed the panel's 80 mA LED limit (IC_GUIDE §6 Firmware rule 2).

**You should see:** the panel's backlight comes on, and each step from 4 to 16 is visibly dimmer. If a current meter is in line, the USB current should change in line with the printed values.

| If you see | Check |
|---|---|
| Nothing at any level | FFC seated? The AW9364 (U8) and its inductor, the LED+/LED− pins through the carrier, and PD12 to U8 EN. |
| Wrong level / flicker on changes | A pulse was lost or split (EN low > 500 µs means shutdown). Report the level and what you saw; the timing is in `backlight_seq.c`. |
| Brightest at 16 and dim at 4 | The pulse count wrapped: report it. |

---

## Program 4: display (`lcd`)

Needs the display FFC fitted (power off to plug it in).

- `lcd`: does the full start-up:
  1. Hardware reset (PD13).
  2. Reads the ID (D3h).
  3. Sends the init sequence.
  4. Draws the test pattern, then turns the display on.
  5. Turns the backlight on at `bl 8` after the first frame (IC_GUIDE §6 rule 4, §8 timing).
- `lcd id`: reset plus ID read only. Use it first if `lcd` shows nothing.
- `lcd bus`: writes 17 patterns, one per data line plus one, to single pixels and reads them back. It checks that all 17 read back different. That proves no data line is open, stuck or shorted, whatever format the panel reads back in.
- `lcd te`: counts TE pulses on PD6 for 1 s. Expect about 70 after `lcd`.
- `lcd fill r|g|b|w|k`: fills the whole screen in one colour.
- `lcd timing`: prints the FMC timings at 80 MHz against the ILI9341 limits.
- `lcd off`: backlight off, Display Off, Sleep In.

**You should see:**
- `panel ID (D3h): xxxx xx00 xx93 xx41 -> ILI9341 OK` (the first word is a dummy read; only the low byte of the others counts).
- Then 8 bars on the panel (red, green, blue, white, black, yellow, cyan, magenta, 40 lines each) inside a 1-pixel white frame, with a black square at one end of the red bar (the panel's pixel 0, 0), then the backlight.
- **Record which edge the red bar is at, and which end of it the square is at.** Together they give the calculator's `LCD_ROTATION` (`App/HW/Display/lcd_logic.h`; `LCD_ROT_CW` since first light, 2026-12-19), and show whether the panel's columns run mirrored. Hold the board as the calculator is held, screen above the keypad:

  | Red bar along | Black square at | Then |
  |---|---|---|
  | the right edge | the top | `LCD_ROT_CCW` |
  | the left edge | the bottom | `LCD_ROT_CW`, as set now: nothing to change |
  | the right edge | the bottom | Columns mirrored: `LCD_ROT_CCW`, and MADCTL 48h (MX + BGR) instead of 08h in `lcd_init_seq` (`lcd_logic.c`) |
  | the left edge | the top | Columns mirrored: `LCD_ROT_CW`, and MADCTL 48h |
  | the top or bottom edge | either | The panel sits 90° from where the case design assumes it: report it |

  The bars run across the screen's short side because the panel scans in portrait; the calculator draws landscape and rotates in software (TECHNICAL "Display").

| If you see | Check |
|---|---|
| ID reads FFFF / 0000 / anything else | The display FFC: seated, contacts the right way, the right cable type (A–B vs same-side). Then the carrier (frozen rev A: compare J4 with the FFC pinout). Then the RD/WR/CS/DC lines (PD4/PD5/PD7/PD11) and RESX (PD13). |
| ID OK, `lcd bus` reports clashes | It names the pattern pairs that read back alike: look for the data line both patterns use (D0–D15 = PD14, PD15, PD0, PD1, PE7–PE15, PD8–PD10). |
| ID OK, white or black screen | The init didn't take. Try `lcd fill r`. If that shows nothing, check the IM pins on the carrier (8080 16-bit). |
| Red and blue swapped | BGR bit: the firmware sends MADCTL 08h. Note it for the port. |
| Colours inverted (white shows black) | INVON: the firmware sends it, matching the vendor's demo. Note it. |
| Picture fine, `lcd te` counts 0 | PD6 or the TE pin on the carrier. Not needed for bring-up. |
| Picture but tearing/snow | FMC timing. `lcd timing` prints the cycle; report what you saw. |

### Then in the calculator firmware

Bring-up writes every pixel by CPU, in the panel's own order. The calculator also draws into a whole frame, starts each refresh on TE, and sends it in chunks of 13 native rows, each rotated into one of two buffers and sent by MDMA after cleaning the D-cache over it (TECHNICAL "Display"). Once `LCD_ROTATION` is set and the calculator firmware is flashed, check that path from its USB console (same `screen` command):

- `info` should say `panel answering, TE seen, MDMA`.
- `lcd pattern` draws this through the whole path:

  ![The calculator's display test pattern](../docs/images/lcd-pattern.png)

  A red, green, blue and yellow square in the corners as shown; a 1-pixel white frame on all four edges; grey bands with an unbroken white staircase. `lcd redraw` puts the calculator's screen back.
- `lcd cpu`, then `lcd pattern` again: the same picture without the MDMA. `lcd dma` turns it back on.

| If you see | Then |
|---|---|
| Right with `lcd cpu`, wrong with MDMA (broken staircase, a 13-pixel-wide vertical slice repeated or out of place, speckles) | The MDMA or the cache clean in `send()` (`App/HW/Display/lcd.c`). A slice that shows the picture from 26 pixels away is a buffer sent before the CPU's copy reached RAM. The calculator runs fine on `lcd cpu` meanwhile, a little slower (it lasts until a restart). |
| Wrong both ways, the same way | The drawing side: the rotation or the window commands, not the DMA |
| Squares in the wrong corners | `LCD_ROTATION`, or the mirror rows in the table above |
| Red and blue swapped, cyan instead of yellow | BGR in MADCTL |
| The frame missing on one edge, or a line of old pixels beside it | A window off by one: `lcd_native_rect` |
| `info` says `CPU writes` without `lcd cpu` | The MDMA failed or timed out once and the driver went back to CPU writes; report it |
| `info` says `no TE` | As bring-up's `lcd te` counting 0: PD6 or the carrier. Refreshes still go out, without waiting for the blank. |

---

## Program 5: keypad (`key`)

Needs the keypad mat in place over the board's pads.

- `key` starts the scan. Each press and release prints a line with its row, column and label, plus a running count out of 50.
- Press every key once, then type any character in the terminal to stop.
- At the end it prints how many keys were seen and lists the ones that weren't.

**You should see:** one `down` and one `up` line per key, e.g. `down R7C3  8 (KeyRow7 x KeyCol3) [12/50 keys seen]`. Then `50 of 50 keys seen`.

The **labels** come from the switch positions on the board file and the calculator's key layout. **Checked on the first board (2026-12-09):** with the bare keypad mat laid on the board and each key pressed by hand, column by column, all 50 came through in TI-81 order, each as one clean down and up, with no ghosts or bounces. The row and column numbers come from PIN_PLAN and are what matters for the port.

| If you see | Check |
|---|---|
| A whole row or column missing | That row (PE0, PE1, PE3–PE6, PC1, PC6–PC8) or column (PB10–PB14) line: solder, the via, the mat contact. |
| One key missing | That key's pads and the mat's dome. |
| A key shows up twice or a 4th key appears | Three keys held across two rows can make a "ghost" fourth key: the matrix has no diodes. The scan warns when that's possible. A ghost with a single key held is a short between lines. |
| ON (PA0) never seen | D2, the ON pad, PA0. |

---

## Program 6: flash memory (`qspi`)

- `qspi`: wakes the flash and runs the boot sequence (IC_GUIDE §5 rule 2):
  1. Release power-down.
  2. Wait for BUSY to clear.
  3. Resume if it was suspended.
  4. Reset.
  5. Read the JEDEC ID and status registers 1–3.

  It never writes a status register (rule 4).
- `qspi test`: erases the **last 4 KB sector (0xFFF000)**, programs it and reads it back in single, quad-output and quad-I/O modes. It names the IO line behind any wrong bits.
  - It is **refused unless USB power is present** (charger VBUS_GD = 1). No erase on low battery (rule 7).
  - It is also refused if the ID or the QE bit is wrong.

**You should see:**
```
QUADSPI at 50 MHz, SSHIFT off
JEDEC ID EF 40 18: W25Q128JV-IQ (QE fixed)
SR1 00  SR2 02 (QE=1, SUS=0)  SR3 60 (drive 25 %)
```
and for `qspi test`, five lines ending in `OK`.

| If you see | Check |
|---|---|
| `EF 70 18` | The -IM part was fitted, not the -IQ: QE = 0 from the factory. Report it. Don't set QE in bring-up. |
| `FF FF FF` / `00 00 00` | No answer: U5 soldering, CLK (PB2), NCS (PB6), IO0/IO1 (PC9/PC10), R15. |
| Single-line reads OK, quad reads wrong | The quad lines: errors named on IO2 (PE2) or IO3 (PA1), or IO0/IO1 only in quad. |
| `drive is not … 25 %` | It still works. Note it: the port expects the -IQ default. |
| `BUSY never cleared` | An erase that never finished. Power-cycle and retry. |

---

## What isn't done (and why)

- **No IINLIM, no charging current above 512 mA, no cell tests.** Bring-up runs from USB without a cell (ROADMAP).
- **No Pi.** PB0 (PI_EN) stays an input and the Pi stays off (ROADMAP: the Pi waits for a real cell).
- **No low-power or ship-mode tests.** Those come with the port.
- **No memory-mapped QSPI and no display DMA.** Indirect mode and CPU writes are enough to prove the wiring.

## Files

| Path | What |
|---|---|
| `src/main.c` | boot order, command menu |
| `src/clock.c`, `App/HW/Board/rev_policy.c`, `system.c` | supply, clocks, LSE/CRS per revision, MPU, the `dfu` jump |
| `src/console.c`, `usb_descriptors.c`, `tusb_config.h` | USB CDC (TinyUSB) + USART1 mirror |
| `src/bq25895.c`; `App/HW/Power/bq25895_regs.c`, `i2c_timing.c` | program 2 |
| `src/backlight.c`; `App/HW/Display/backlight_seq.c` | program 3 |
| `src/lcd.c`; `App/HW/Display/lcd_logic.c` | program 4 |
| `src/keypad.c`; `App/HW/Keypad/keypad_logic.c` | program 5 |
| `src/qspi.c`; `App/HW/Storage/qspi_logic.c` | program 6 |
| `src/board.h`, `gpio.c` | every pin from PIN_PLAN; unused pins analog |
| `linker/stm32h743vg_bank1.ld` | bank 1 only, `_estack` = DTCM end − 16 |
| `third_party/` | trimmed CMSIS; versions and licences in [VERSIONS.md](third_party/VERSIONS.md). TinyUSB is the repository's shared copy in [`../third_party/tinyusb`](../third_party/README.md) |

Files named `*_logic.c`, `*_regs.c` or `*_seq.c` hold no register access: they are the parts the host tests cover.
