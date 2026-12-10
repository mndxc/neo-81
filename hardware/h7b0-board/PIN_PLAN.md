# Main board pin plan (STM32H743V, LQFP100)

Updated 2026-11-27, when the MCU changed from the STM32H7B0VBT6 to the **STM32H743** to get the firmware into internal flash. Pins and alternate functions come from `_reference/datasheets/STM32H743VG.pdf` (local): ST DS12110, which covers both the H743xI and H743xG (Table 9 pin definitions, LQFP100 column, and Tables 10–20 AF tables). **Checked 2026-11-30 against ST's CubeMX pin database** (`schgen/check_pins_st.py`, PARTS_VERIFICATION "Pin plan vs ST's CubeMX database"): all 100 pins of the schematic's U1 match, for the VGT6 and the VIT6.

## Part choice (live JLCPCB data, 2026-11-27)

| Part | JLCPCB # | Flash / RAM | JLCPCB stock | Price |
|---|---|---|---|---|
| **STM32H743VGT6** (**chosen for prototypes**, 2026-11-27) | C730183 | 1 MB / 1 MB | **268** | $11.31 (1+), $9.08 (90+) |
| STM32H743VIT6 (drop-in upgrade if firmware outgrows 1 MB) | C114409 | 2 MB / 1 MB | **0**, pre-order (est. 12 days) | est. $10.16–10.55 |
| W25Q128JVSIQ | C97521 | 16 MB NOR | **63,068**, **Basic** part | $2.16 |

Both H743 parts have the **identical LQFP100 pinout**, so this plan works for either. **Prototypes use the VGT6:** it's in stock, minimum 1, no pre-order. Its 1 MB (two 512 KB banks) holds the firmware: ≈ 326 KB in bank 1 and ≈ 273 KB in bank 2 (Debug build, 2026-12-09; the ≈ 820 KB of 2026-04-28 was the F429's `-O0` build). If the firmware outgrows that, move LVGL fonts and images to the W25Q, or fit the VIT6 with no board change. LCSC also showed the VIT6 out of stock (1+ $10.64 … 100+ $7.69). The STM32H750VBT6 (C404010, 7,389 in stock, $6.81) shares the pinout but has only 128 KB flash, so it isn't a fallback. **Re-checked 2026-12-01 before the main board order:** VIT6 still 0 at JLCPCB (C114409 $10.56, C529058 $8.05, both 0; the reel part C5271084 has 1) and 0 at LCSC; VGT6 874 at $11.66. No LQFP100 part with more RAM is a drop-in: every H743/H753 has the same 1 MB RAM, and the 1.4 MB-RAM H7A3/H7B3 are a different line (and 0 in stock). So rev 1 stays on the VGT6; the VIT6 remains the no-board-change upgrade when it's back in stock.

## Decisions

- **MCU: STM32H743V (LQFP100)**. The firmware runs from internal flash. The W25Q128 holds **user data only**: no XIP, no boot stub, no external-flash loader.
- **Display bus: 8080 16-bit through FMC bank 1.** The panel is set to IM[3:0] = `0001` (8080 16-bit Interface I, D[15:0]). The framebuffer goes in internal RAM: 320 × 240 × 2 = 150 KB of the 1 MB. No SDRAM.
- **Board split:** the panel sits on a **display carrier** board on the case posts. An FFC runs from there to this main board (see `../enclosure/CASE_MEASUREMENTS.md`).
- **Keypad:** your own 50-key board as in `neo81-v1`. Keys go on this board's front side, parts on the back.

## Display (FMC, NE1)

| Signal | Pin | LQFP100 | Panel FPC pin |
|---|---|---|---|
| D0–D3 | PD14, PD15, PD0, PD1 | 61, 62, 81, 82 | 32, 31, 30, 29 |
| D4–D12 | PE7–PE15 | 37–45 | 28–20 |
| D13–D15 | PD8, PD9, PD10 | 55, 56, 57 | 19, 18, 17 |
| CSX ← FMC_NE1 (R29 10 kΩ pull-up to +3V3, since 2026-11-30: panel deselected while the pins are high-Z) | PD7 | 88 | 38 |
| D/CX ← FMC_A16 | PD11 | 58 | 37 |
| WRX ← FMC_NWE (through R28 33 Ω, shorted by JP2 as built) | PD5 | 86 | 36 |
| RDX ← FMC_NOE | PD4 | 85 | 35 |
| RESX (GPIO) | PD13 | 60 | 10 |
| TE (EXTI6) | PD6 | 87 | 39 |
| Backlight EN (GPIO, pulse-count dimming) | PD12 | 59 | AW9364 EN. The AW9364 sinks LEDK (FFC 2, 3); LEDA (FFC 4, 5) → SYS. See `BOM_DRAFT.md` block 8 (correction 7) |

All display signals are on ports D and E. Panel DB17/DB16 (FPC pins 15, 16) aren't used in 16-bit mode: tie them to GND on the carrier. A16 as D/CX puts the data register at `0x60020000` for 16-bit accesses (A16 → HADDR bit 17). Set the FMC region to **Device / non-cacheable in the MPU**. Without it, the Cortex-M7 can merge or reorder display writes.

## External flash (W25Q128JV, QUADSPI bank 1, indirect mode only)

| Signal | Pin | LQFP100 | Datasheet function |
|---|---|---|---|
| CLK | PB2 | 36 | QUADSPI_CLK |
| NCS | PB6 | 92 | QUADSPI_BK1_NCS |
| IO0 | PC9 | 66 | QUADSPI_BK1_IO0 |
| IO1 | PC10 | 78 | QUADSPI_BK1_IO1 |
| IO2 (/WP) | PE2 | 1 | QUADSPI_BK1_IO2. **The only IO2 option on LQFP100** |
| IO3 (/HOLD) | PA1 | 23 | QUADSPI_BK1_IO3 |

The other IO0/IO1/IO3 options (PD11–PD13) are taken by FMC. PC11 is QUADSPI **bank 2** NCS, so it can't be used.

## Keypad (KeyRow1–10 × KeyCol1–5 + KEY_POWER, net names as in `neo81-v1/keypad.kicad_sch`)

| Lines | Pins | LQFP100 | Notes |
|---|---|---|---|
| KeyRow1–6 | PE0, PE1, PE3, PE4, PE5, PE6 | 97, 98, 2–5 | Drive lines (PE2 went to QUADSPI) |
| KeyRow7–10 | **PC1**, PC6, PC7, PC8 | **16**, 63, 64, 65 | Drive lines. **KeyRow7 moved PC13 → PC1 on 2026-11-28** (ES0392 erratum 2.2.30: PC13 toggling, in or out, disturbs the LSE on LQFP; no workaround). **Firmware change:** the H7 keypad driver drives KeyRow7 on PC1 |
| KeyCol1–5 | PB10–PB14 | 46, 47, 51–53 | Sense lines, EXTI10–14 |
| KEY_POWER | PA0 | 22 | Wake-up pin: wakes from Standby as well as Stop. The ON pad drives QON; PA0 sees it through D2 (≈ 0.5 V typ, ≤ 0.65 V when pressed; IC_GUIDE §9). Keep the internal pull-up on |

Each sense line has its own EXTI line, so any key wakes the MCU from Stop: drive all rows low before sleeping. EXTI5/6 are left for the charger INT and the panel TE. The firmware keypad driver (`App/HW/Keypad/`) moves from the TI-81's 7 × 8 matrix to this 10 × 5 one.

## Power, USB, debug, clocks

| Function | Pin | LQFP100 |
|---|---|---|
| USB D− / D+ (OTG_FS, internal PHY; 48 MHz from HSI48 + CRS) | PA11, PA12 | 70, 71 |
| BQ25895 I²C1 SCL / SDA (address 0x6A) | PB8, PB9 | 95, 96 |
| BQ25895 INT (EXTI5) | PB5 | 91 |
| BQ25895 OTG (boost enable, 100 kΩ pull-down; was BQ25601 PG until 2026-11-27). **Keep low: the charger's boost is unused** since 2026-11-28 | PB7 | 93 |
| Pi Zero 2 W UART: USART2_TX → Pi RXD / USART2_RX ← Pi TXD (AF7, 1 kΩ series) | PA2, PA3 | 24, 25 |
| Pi 5 V boost enable PI_EN → U8 TPS61023 EN (100 kΩ pull-down; the Pi holds it high through R27 once it runs, so PB0 is drive-high / input / drive-low, and reads EN as an input: IC_GUIDE §4) | PB0 | 34 |
| USB-C CC1 / CC2 sense (ADC12_INP4 / INP8, TT_a, 10 kΩ series) | PC4, PC5 | 32, 33 |
| Battery voltage (ADC123_INP10, divider) | PC0 | 15 |
| SWDIO / SWCLK / SWO | PA13, PA14, PB3 | 72, 76, 89 |
| HSE crystal | PH0, PH1 | 12, 13 |
| LSE 32.768 kHz (RTC) | PC14, PC15 | 8, 9 |
| BOOT0 | — | 94, pull-down |
| VCAP ×2 | — | 48, 73: 2.2 µF each (no SMPS on this package; LDO only) |

## Spare GPIO (after this plan)

**Since 2026-11-28 every spare pin is broken out:** PA9/PA10 (USART1 console) on the unfitted debug header J6, all the others on the unfitted 2×9 header J7, with PA8 labelled MCO1 (`BOM_DRAFT.md` block 11).

**Since 2026-12-01 J7 carries only 7 of the spares: PA7, PA15, PB1, PB4, PC11, PC12, PD2** (plus +3V3 and GND). The other 8, PA4, PA5, PA6, PA8 (MCO1), PB15, PC2_C, PC3_C and PD3, are no-connects on U1 and J7 (`schgen/drop_j7_spares.py`): the board's routing couldn't fit their runs to J7 through the crowded corner round U1 (`ROUTING_PLAN.md` stage 8, escalation 3). They stay unused GPIOs; firmware leaves them in analog mode. PA4–PA6 (SPI1 SCK/MISO pins among them) are no longer reachable for a later Pi SPI link without a board change; PA7 still is.

**PC13 (pin 7) is deliberately unused** (no-connect, not on J7): firmware leaves it in analog mode and never toggles it, because of ES0392 2.2.30. PA4–PA10 (PA9/PA10 = USART1 debug UART), PA15, PB1, PB4, PB15, PC11, PC12, PD2, PD3: 15 pins (PC1 became KeyRow7 on 2026-11-28) (PC4, PC5 and PB7 went to CC sensing and the charger on 2026-11-27; PA2, PA3 and PB0 to the Pi Zero 2 W link the same day). PA4–PA7 (SPI1) stay free if the Pi link later needs SPI. PC2_C/PC3_C are analog-only. **Never pull PB15 to GND:** the ROM bootloader then won't connect (AN2606 Table 146).

## Carrier ↔ main board FFC (50-pin 0.5 mm)

16 data + 6 control (CSX, D/CX, WRX, RDX, RESX, TE) + 3V3 ×2 + LEDA ×2 + LEDK ×2 = 28, plus 22 GND (pins 41–50 of the carrier's numbering were added as GND when the link went to 50 pins, 2026-11-28). The pin order is fixed by the carrier schematic: see the FFC table in [`../display-carrier/README.md`](../display-carrier/README.md#ffc-pinout-j2-50-pin-05-mm). The main board's J4 is wired **mirrored** (J4 pin n = carrier pin 51 − n) for the default type A cable: see `BOM_DRAFT.md` open decision 4 and the Display FFC sheet.

## Open items for the schematic

- **Backlight driver:** decided 2026-11-27: AW9364DNR constant-current driver from SYS (see `BOM_DRAFT.md` block 8). PD12 drives its EN pin as a GPIO, not TIM4 PWM.
- **Panel supply:** VCI and VDDI from the 3.3 V rail (allowed range up to 3.3 V).
- The existing open items in `PARTS_VERIFICATION.md` (USB CC, footprint swaps) still apply. The STM32H7B0 rows there are superseded by this part change.
