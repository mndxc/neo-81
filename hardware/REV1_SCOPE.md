# Rev 1 scope (frozen 2026-11-27)

**This is the feature freeze for the first Neo-81 hardware build:** the STM32H743 main board (`h7b0-board/`) and the display carrier (`display-carrier/`). It exists so rev 1 has a fixed finish line.

**The rule:** anything not listed under "In rev 1" goes to the [Rev 2 parking lot](#rev-2-parking-lot) at the bottom, however small it is. Changing the frozen list needs a written reason in this file (a row in [Changes after the freeze](#changes-after-the-freeze)): a bug, a part that can't be bought, or something that stops the board from working. "It would be nice" is a rev 2 item.

Details of every part live in `h7b0-board/BOM_DRAFT.md`; per-IC limits in `h7b0-board/IC_GUIDE.md`; pins in `h7b0-board/PIN_PLAN.md`.

## In rev 1

| Area | Feature | Where it's defined |
|---|---|---|
| **Processor** | STM32H743VGT6 (LQFP100, 1 MB flash), firmware runs from internal flash. 400 MHz until the board is known to carry silicon rev V | BOM_DRAFT block 1 |
| **Display** | ER-TFT028A2-4, 2.8" 240 × 320, on the display carrier fixed to the case's original 2 posts; 8080 16-bit bus over FMC; 50-pin 0.5 mm FFC (one connector part for all three FFC connectors), type A cable, J4 mirrored; TE line | BOM_DRAFT block 9, `display-carrier/README.md` |
| **Backlight** | AW9364 constant-current driver, pulse-count dimming from PD12; **user-adjustable brightness in firmware** (`[2nd][UP/DOWN]`, in place of the TI-81's contrast; no hardware change) | BOM_DRAFT block 8, IC_GUIDE §6 |
| **Keypad** | 50 pads (49 matrix + ON) under the reused original TI-81 rubber mat; positions traced from the original board (neo81-v1); ENIG finish | BOM_DRAFT block 10 |
| **Battery** | 1-cell LiPo in the Dremeled-out AAA compartment, 2000–2500 mAh, ≤ 7.3 mm thick (J4 limits a thicker cell's length), 2-wire with protection board, **no NTC**; JST PH connector. Choice (2026-12-08): Adafruit #328 (60 × 50 × 7.3) if the bay is ≥ 51 mm wide, else #2011 (60 × 36 × 7) | BOM_DRAFT block 7, IC_GUIDE "Battery life and choosing the cell", `enclosure/model/README.md` |
| **Charging and power path** | BQ25895 (its OTG boost unused): USB-C charging, runs from USB while charging, input current set from the USB-C CC reading, hardware input ceiling ~2.7–3.2 A (ILIM 120 Ω); charge current ≤ 0.5 C | BOM_DRAFT block 2 |
| **On / off** | ON key wakes the MCU (PA0) **and** drives the charger's QON (D2): true off (ship mode, ~33 µA: the charger's 12 µA plus the battery divider) for storage, hold ON ~3 s to wake (exit needs 1.25–2.25 s); hold ON 12–18 s on battery = hardware hard reset | BOM_DRAFT block 2, decision 3 |
| **3.3 V rail** | RT8059 buck from SYS | BOM_DRAFT block 3 |
| **Battery monitoring** | VBAT_SENSE divider to an ADC pin, plus the charger's own ADC over I²C | BOM_DRAFT block 7 |
| **Charge LED** | STAT LED, placed near the USB port | BOM_DRAFT decision 7 |
| **USB data** | USB FS on PA11/PA12 with ESD protection; **firmware updates over USB** (ROM DFU: BOOT0 pad or a firmware jump) | IC_GUIDE §1, AN2606 |
| **User storage** | W25Q128 16 MB QSPI flash for user data | BOM_DRAFT block 5 |
| **Clock** | RTC with the Basic 32.768 kHz crystal (trimmed in firmware); 8 MHz HSE crystal | BOM_DRAFT block 1, decisions 5–6 |
| **Debug** | ~~Tag-Connect TC2030-NL footprint~~ (removed 2026-11-30, see Changes after the freeze; SWD + SWO + NRST stay on J6); bring-up test pads TP1–TP34; unfitted header pads J6 (SWD + USART1 console) and J7 (7 spare GPIOs since 2026-12-01); cut links on every carrier bus line and RESX (JP1–JP22, copper-bridged; their pads are the bus probe points) and a GND probe pad (TP1) | BOM_DRAFT blocks 1 and 11, `display-carrier/README.md` |
| **Pi Zero 2 W** | **Tested on rev 1, after version 1.0** (since 2026-12-22, see Changes after the freeze; on 2026-11-29 it went from "no Pi on the first build" to "tested on rev 1"): TPS61023 5 V boost from SYS, enabled by PB0 (since 2026-11-28; was a switch on the charger's boost), USART2 link (PA2/PA3), pads J5, and the Pi's power self-hold (R27 + pad J8, since 2026-11-29). The Pi goes on only after +5V has been checked with no Pi on J5 (IC_GUIDE §4 "Still to verify" 1; the 1–1.5 A load-resistor checks were dropped 2026-12-13), with the power-sequencing firmware rules in IC_GUIDE §4. PB7 (charger OTG) stays low always. **The Pi never powers USB peripherals** (design rule, 2026-11-29: the 5 V supply is sized for a bare Pi; IC_GUIDE §4) | BOM_DRAFT block 4 |
| **Mechanics** | Main board on the original TI-81 outline (72.3 × 115.05 mm, original holes and notches) in the original case; Dremel modifications allowed | `h7b0-board.kicad_pcb`, CASE_MEASUREMENTS |
| **Manufacturing** | JLCPCB, 6-layer ENIG main board, single-sided assembly, 2 assembled of 5; carrier 4 assembled of 5 (2026-11-29; **everything assembled by JLCPCB, nothing hand-soldered**, 2026-11-28); 84 fitted parts, 11 Extended | `PRICING.md` |

**Firmware for rev 1** is a port of what already runs on the Discovery prototype, not new calculator features: H743 bring-up, FMC display driver, new keypad matrix, BQ25895 driver (rules in BOM_DRAFT block 2), QSPI user data, USB DFU entry, Pi power sequencing and UART link (IC_GUIDE §4). New calculator features go through [ROADMAP.md](../ROADMAP.md) as before.

## Frozen decisions

All of BOM_DRAFT's open decisions are now settled for rev 1:

| # | Decision | Frozen as |
|---|---|---|
| 1 | LiPo size | ~805060 class after the Dremel work (~70 × 48 mm); **8 mm thick maximum** (depth measured 2026-11-28: 10.5 mm board → case, and the parts over the cell need ~1.7 mm; CASE_MEASUREMENTS). Before buying: check where the recess starts relative to J4. **Updated 2026-12-08** from the case model: at 8 mm the cell can only be 51.8 mm long (J4), so the choice is a 7–7.3 mm cell, Adafruit #328 or #2011 (IC_GUIDE "Battery life and choosing the cell") |
| 2 | NTC | None (2-wire cell) |
| 3 | True power-off | ON key → QON through D2 |
| 4 | FFC cable / J4 mapping | Type A, J4 mirrored |
| 5 | 32 kHz crystal | Basic part, trimmed in firmware |
| 6 | HSE | 8 MHz 5032 |
| 7 | STAT LED | Fitted, near the USB port |
| 8 | AO3401A | ~~Fitted (Pi switch)~~ Removed 2026-11-28 with the switch (see Changes after the freeze) |
| 9 | Key pad geometry | From neo81-v1; ✅ confirmed by the user's 1:1 paper test of neo81-v1 (identical outline and pads, checked 2026-11-28) |
| 10 | USB DFU | Confirmed (AN2606) |
| 11 | Crystal stray capacitance | Assumed; measured on the first board (no design change) |
| 12 | Pi link | UART only |

## What's left before ordering

None of these add features; they finish the frozen design.

1. **Footprint fixes:** ~~USB-C footprint~~ (fixed 2026-11-27); ~~L2 against the SXN drawing~~ (✅ 2026-11-27, keep the KiCad footprint); JST pin 1 against the cell you buy, before plugging it in; not an ordering item (`h7b0-board/PARTS_VERIFICATION.md`).
2. **Display carrier:** ~~check the depth behind J2~~ (2026-11-27: probably fits, clay test or Dremel at first fit; `display-carrier/README.md`); ~~route~~ (routed 2026-11-27, DRC 0); FFC length once the main board's top edge is placed (`display-carrier/README.md`). **Ordered 2026-11-30, frozen:** carrier changes now go to rev B.
3. **Main board layout:** ~~first-pass placement~~ (2026-11-28, `h7b0-board/place/place_main.py`; user to review); route (keypad pads and outline are already placed); keep tall parts clear of the battery recess floor.
4. **Paper checks:** ~~main board~~ (✅ 2026-11-28: the user's 1:1 cut-out of neo81-v1, with post holes and edge slots cut, fit the case perfectly, and the main board's Edge.Cuts (61 items) and all 50 keypad footprints and pads are identical to neo81-v1, checked with KiCad's Python API; **don't move the outline or the SW footprints**); the panel on the carrier print is still to do.
5. **Order prep:** ~~refresh JLCPCB stock and prices~~ (✅ 2026-12-01, all 37 lines: all in stock, STM32 874, $18.22 per board; `PRICING.md`); ~~generate Gerbers, BOM and placement files~~ (✅ 2026-12-01, `h7b0-board/route/make_fab.sh` → `h7b0-board/fab-outputs/rev-1/`, with `ORDER.md` for the JLCPCB options; re-run after any board change); final check before upload ✅ 2026-12-01 (`ORDER.md` "Ready to upload"); check rotations in JLCPCB's preview (user; 9 parts corrected through `make_fab.sh` offsets). **Ordered 2026-12-01, frozen** (tag `main-board-rev-1`): main board changes now go to rev 2. **Keypad pads must stay bare ENIG gold** (no solder: the carbon pills press on the gold): in JLCPCB's Gerber viewer, check the **front paste layer is empty** and all 100 keypad pads show as exposed gold (mask open, no paste). Checked in the board file 2026-11-28: no front pad has paste, and every assembled part is on the back. Default ENIG thickness is fine for carbon-pill contacts (hard gold is only for sliding contacts).

## Rev 2 parking lot

Ideas and known improvements that are **not** in rev 1:

- SPI or a shutdown-request line to the Pi, if UART isn't enough.
- NTC / 3-wire cell support: a thermometer at the battery, either a cell with a built-in NTC or a separate one taped to it (main board parking lot, 2026-12-09).
- Exact-match 7 pF 32 kHz crystal (+$3.07 per order).
- Series resistors on the key lines, if any pad turns out exposed at the case gap.
- Switch the VBAT_SENSE divider (23 µA standing drain) through a GPIO FET.
- Basic-part power inductors, if any come into stock (saves Extended fees).
- Bigger user flash (W25Q256/512, same SOIC-8 footprint, 4-byte addressing) if video or large image sets are wanted: 16 MB holds ≈ 3.5 s of raw 320 × 240 video (IC_GUIDE §5).

## Changes after the freeze

| Date | Change | Reason |
|---|---|---|
| 2026-11-28 | Bring-up test pads TP6–TP34 and unfitted 2.54 mm SMD header pads J6 (SWD + USART1) and J7 (all spare GPIO) on the main board; display-bus test pads TP1–TP23 on the carrier | User's decision: the first board has to be debuggable, and a pad can't be added after it's built. Copper only: no parts, no BOM or assembly cost, nothing fitted. Not "nice to have" in rev 2 terms, because rev 2 is designed from what rev 1's bring-up shows |
| 2026-11-28 | **Pi 5 V from a TPS61023 boost fed from SYS** (U8, L3, C40–C43, R25, R26) instead of a P-FET switch on the BQ25895's PMID (Q1, Q2, R12, R13, C33 removed); C31 removed (PMID needs ≥ 8.2 µF without OTG). 81 fitted, 11 Extended, +$0.29 per board, +$3.07 per order. Two items leave the rev 2 parking lot (Pi hold-up/supervisor, VBUS load switch) | **A bug that stops the frozen Pi feature from working.** The charger's boost sits on PMID, which switches between VBUS and the boost: the Pi's 5 V dropped out for ~30–40 ms at every USB plug/unplug (TI E2E reports; a Hackaday build measured 38 ms down to 3.6 V and its Pi shut down), and the boost may drive the USB-C VBUS pin, which a sink must never do. A boost from SYS has neither problem (BOM_DRAFT correction 11; IC_GUIDE §2, §4; PARTS_VERIFICATION "Pi 5 V: separate boost from SYS") |
| 2026-11-29 | **The Pi Zero 2 W is tested on rev 1** (was: parts fitted, no Pi on the first build). No hardware change: every Pi part is already fitted and routed. Adds a firmware item (Pi power sequencing, IC_GUIDE §4 "Firmware") and a bench order: J5 load-resistor checks first, then the Pi | **User's decision.** The supply review (IC_GUIDE §4, 2026-11-29) found the design ready for a bare Pi: about half of every limit or better at a busy Pi's draw, no plug/unplug gap. Testing it on rev 1 is the only way to find out whether rev 2 needs changes for it (the reset power-cut, the 5.25 V tolerance question) |
| 2026-11-29 | **Pi power self-hold**: R27 10 k (Basic, existing part number) from a new copper-only pad J8 (the Pi's GPIO4) to PI_EN, so EN = PB0 OR the Pi's GPIO4. 82 fitted, +$0.002 per board. Leaves the rev 2 parking lot ("keep the Pi powered through an MCU reset") | **A bug that stops the Pi feature, now tested on rev 1, from working safely.** Any MCU reset (watchdog, brown-out, SWD flash, DFU) let PB0 float and R14 cut the Pi's 5 V with no shutdown, which corrupts its SD card. With the hold the MCU turns the Pi on and the Pi turns itself off when it is safe; PB0 low still forces it off (IC_GUIDE §4, BOM_DRAFT correction 12) |
| 2026-11-29 | **WRX damping option**: R28 33 Ω (Basic, C23140) in series with the display write strobe beside U1, shorted by JP2, a copper-bridged solder jumper (copper only). As built it is a plain track; cutting JP2 with a knife puts the resistor in. 83 fitted, ≈ +$0.002 per board, no new Extended part (BOM_DRAFT correction 13, IC_GUIDE §8) | **Something that could stop the board from working, with no later fix:** WRX runs ≈ 230 mm, and a double edge from ringing writes an extra pixel and shifts the image. Whether it rings can only be seen on the scope, and on a JLCPCB-assembled board a resistor can't be added afterwards. User's decision (2026-11-29), chosen over a plain 0 Ω (needs a solder swap) and a fitted 33 Ω (costs ≈ 1 ns of hold margin even when not needed) |
| 2026-11-29 | **Carrier cut links**: JP1–JP22, copper-bridged solder jumpers (same footprint as the main board's JP2), one in every carrier bus line and RESX, replacing probe pads TP1–TP22 (the jumper pads are the probe points; GND pad TP23 → TP1). Copper only, no BOM cost. Carrier order 2 → **4 assembled of 5** (≈ +$1.50) | **User's decision**, so the carrier can be ordered before the main board's routing is final: if J4's pin order changes, the carrier is re-wired by hand (cut a bridge, solder a wire) instead of re-spun. Signal integrity checked: the longest line stays under ≈ 140 mm, well under a nanosecond against 8080 timing (`display-carrier/README.md` "Cut links") |
| 2026-11-30 | **Display CSX pull-up**: R29 10 k (Basic, C25804, R1/R15's part) from CSX to +3V3 on the main board, beside R28 (the carrier is frozen). 84 fitted, ≈ +$0.002 per board, no new part number (BOM_DRAFT correction 14, IC_GUIDE §8) | **A bug found in the 2026-11-30 datasheet re-check:** every panel control line except RESX floated whenever the MCU wasn't driving the FMC pins (reset, unprogrammed MCU, ROM DFU, Standby). A floating CSX lets the panel take stray writes, or drive DB0–DB15 if RDX also floats low; in ROM DFU the bootloader runs SPI4 as a slave on PE11–PE14 (= DB8–DB11, AN2606 Table 145) and drives PE13 whenever PE11 reads low, so the two could fight. CSX held high deselects the panel in all of those states. A resistor can't be added to an assembled board later |
| 2026-11-30 | **Tag-Connect J1 removed** (copper only, no BOM change). SWD, SWO and NRST stay on the unfitted header pads J6, so debugging needs a soldered or pressed-on lead instead of the TC2030 cable | **Stops the board from routing cleanly:** the U1 fan-out check (ROUTING_PLAN) found one pin in the SW21 corner (pins 52–62) with no B.Cu path to a legal via at 1.1 mm via pitch while J1's courtyard filled the left edge strip; without J1 all 90 pins escape. User's decision |
| 2026-12-01 | **J7 keeps 7 of the 15 spare GPIOs** (PA7, PA15, PB1, PB4, PC11, PC12, PD2); PA4, PA5, PA6, PA8/MCO1, PB15, PC2_C, PC3_C, PD3 become no-connects (copper only, no BOM change) | Routing (stage 8, escalation 3 of the routing brief): after QSPI, the keypad, the FMC and every functional net were routed, only these 7 spares still fit between U1 and J7; the others would need a placement change round U1. Nothing on the board uses them (PIN_PLAN) |
| 2026-12-22 | **The Pi test moves to after version 1.0.** No hardware change: its parts stay fitted and unused | The calculator alone is the first finish line ([ROADMAP "Version 1.0"](../ROADMAP.md#version-10-a-calculator-to-carry)). The Pi still needs firmware, its own software and heat checks, and none of that should hold the calculator up |
