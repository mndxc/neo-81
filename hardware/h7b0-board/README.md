# Main board (rev 1): STM32H743

The board that replaces the TI-81's insides. It sits in the original case on the original outline, with the keypad contacts on its front under the original rubber keypad, and every part on its back.

> **Frozen.** Rev 1 was ordered from JLCPCB on 2026-12-01 (git tag `main-board-rev-1`). The design files here (`.kicad_*`, `place/`, `route/`, `schgen/`) match the boards being built, so they don't change and their scripts aren't re-run. Anything found at bring-up goes in the [rev 2 parking lot](#rev-2-parking-lot) below. The docs can still be corrected.
>
> The folder is still called `h7b0-board/` after the first MCU choice (STM32H7B0), changed to the STM32H743 on 2026-11-27.

## At a glance

| | |
|---|---|
| **Board** | 72.3 × 115.05 mm (the TI-81's outline, holes and notches), 6 layers, 1.6 mm, ENIG |
| **Assembly** | 84 parts, one side, all placed by JLCPCB (12 Extended parts). 3 assembled boards ordered |
| **Processor** | STM32H743VGT6: Cortex-M7, 1 MB flash, 1 MB RAM, run at 400 MHz |
| **Display** | 2.8" 240 × 320 ILI9341 panel on the [display carrier](../display-carrier/README.md), 16-bit 8080 bus over a 50-way flat cable |
| **Power** | 1-cell LiPo, USB-C charging (BQ25895), 3.3 V buck (RT8059), ship mode for true off |
| **Storage** | 16 MB QSPI flash (W25Q128) for programs and user data |
| **Extras** | Switched 5 V for an optional Pi Zero 2 W; SWD, UART and 7 spare GPIOs on unfitted header pads; 34 test pads |

## How it fits together

```
           USB-C ──► BQ25895 charger ──► SYS ──┬─► RT8059 buck ─► 3.3 V ─► MCU, flash, panel logic
     (DFU, charging)      ▲                    ├─► AW9364 ─► display backlight
                          │                    └─► TPS61023 boost ─► 5 V ─► Pi Zero 2 W (optional)
                       LiPo cell

   Keypad (50 pads, front) ─► STM32H743 ─► FMC 8080 bus ─► 50-way FFC ─► display carrier ─► panel
                                 │
                                 └─► QUADSPI ─► W25Q128 flash
```

| Block | Part | What it does here | Details |
|---|---|---|---|
| MCU | STM32H743VGT6 | Runs the calculator; 8 MHz and 32.768 kHz crystals; USB device for DFU firmware updates | [IC_GUIDE §1](IC_GUIDE.md#1-stm32h743vgt6-mcu) |
| Charger | BQ25895 | Charges from USB-C and runs the board from USB while charging; ship mode is the true "off" | [§2](IC_GUIDE.md#2-bq25895-charger-and-power-path) |
| 3.3 V | RT8059 | Buck from SYS; always on while a cell is fitted ("off" otherwise means MCU Stop mode) | [§3](IC_GUIDE.md#3-rt8059-33-v-buck) |
| Pi 5 V | TPS61023 | Boost for a bare Pi Zero 2 W, switched by the MCU; the Pi can hold its own power on to shut down cleanly | [§4](IC_GUIDE.md#4-tps61023-pi-zero-2-w-5-v-boost) |
| Flash | W25Q128JV | User data over QUADSPI | [§5](IC_GUIDE.md#5-w25q128jv-qspi-nor-flash) |
| Backlight | AW9364 | Constant-current LED driver, dimmed by pulse count from one GPIO | [§6](IC_GUIDE.md#6-aw9364-backlight-driver) |
| USB | TYPE-C-31-M-12, TPD4E05U06 | USB-C with CC resistors and ESD protection; the MCU reads the CC lines to pick the charge current | [§7](IC_GUIDE.md#7-tpd4e05u06-usb-protection), [§10](IC_GUIDE.md#10-usb-c-connection-subsystem) |
| Display | ILI9341 (on the panel) | Driven over the FMC as an 8080 bus; holds its own image | [§8](IC_GUIDE.md#8-ili9341-on-the-panel-display-controller) |
| ON key | | Wakes the MCU and also drives the charger's ship-mode exit | [§9](IC_GUIDE.md#9-on-key-the-power-button) |
| Keypad | Copper pads | 49 matrix keys (10 rows × 5 columns) plus ON, under the original carbon-pill rubber mat | [PIN_PLAN](PIN_PLAN.md) |

## Documents, by depth

| Read | For |
|---|---|
| **This page** | What the board is and how it's built |
| [FIRST_FLASH.md](FIRST_FLASH.md) | Bringing up a new board: first power, flashing over USB DFU, symptoms and fixes, SWD fallback |
| [PIN_PLAN.md](PIN_PLAN.md) | Every MCU pin and why it was chosen |
| [IC_GUIDE.md](IC_GUIDE.md) | The deep reference: each IC's circuit, part values, limits, timing, traps and **firmware rules**, all cited to the datasheets |
| [BOM_DRAFT.md](BOM_DRAFT.md) | Every part with its JLCPCB number, and the decisions and corrections behind the choices |
| [PARTS_VERIFICATION.md](PARTS_VERIFICATION.md) | Symbols and footprints checked against the manufacturers' datasheets |
| [ROUTING_PLAN.md](ROUTING_PLAN.md) | How the board was laid out and routed, stage by stage, and its checks |
| [fab-outputs/rev-1/ORDER.md](fab-outputs/rev-1/ORDER.md) | Exactly what was ordered: options, part orientation checks, last-minute fixes. The Gerber, BOM and CPL files are attached to the [`main-board-rev-1` release](../../../../releases/tag/main-board-rev-1) |
| [schgen/](schgen/README.md), [place/](place/README.md), [route/](route/README.md) | The scripts that drew the schematic, placed the parts and routed the board |

Project-wide: [scope of rev 1](../REV1_SCOPE.md), [prices](../PRICING.md), [KiCad conventions](../KICAD_CONVENTIONS.md). Datasheets are local only (`_reference/datasheets/`), but every figure in IC_GUIDE names its source with a public link.

## Opening it in KiCad

KiCad 10. Open `h7b0-board.kicad_pro`; its library tables load `../libs/`, so it works from any clone without library setup. One ERC exclusion and one DRC exclusion are recorded with their reasons in the project file.

## Rev 2 parking lot

Rev 1 is frozen (ordered 2026-12-01). Anything found at fit check or bring-up that needs a board change goes here, with the reason; none of it is applied to the rev 1 files.

| Date | Change | Reason |
|---|---|---|
| 2026-12-09 | **Battery thermometer.** Replace the fixed TS divider (R2/R3, IC_GUIDE §charger) with a 10 k NTC network on the BQ25895's TS pin. The thermistor is either built into the cell (a 3-wire cell, 3-pin battery connector) or a separate NTC taped to the cell on a lead. Pick the divider values from TI's TS network for the chosen NTC. | Rev 1 has no NTC, so there's no temperature protection while charging (only the charger's die-temperature limit). It also gives the firmware a real battery temperature for free through the charger's ADC (TS reading over I²C). |
| 2026-12-09 | **Clear area round the two bottom notches.** The two U-notches on the bottom edge either side of the USB tab (centres ≈ (129.6, 157.5) and (167.7, 157.5)) take no screw: posts on the other case half rest on the board there and hold it by pressure, while the screws run from one case half through the board into the other elsewhere. Keep a part-free keep-out round each notch on the side the posts press on, at least the post's footprint plus margin (measure the post before sizing it). On rev 1 the nearest parts are on B.Cu by the right notch: TP2 (164.8, 157.6), C24 (166.45, 155.1) and R4 (170.7, 155.8); move them out of the keep-out. | Rev 1 has parts where the posts land, so the case wouldn't close; the user adjusted the posts to fit the first board (fit check 2026-12-09). Rev 2 should let an unmodified case close. |
