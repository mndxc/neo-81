# Main board BOM draft (STM32H743, rev 1)

> **Rev 1 as ordered (2026-12-01): 84 parts, 12 of them JLCPCB Extended.** The exact BOM sent is in the `main-board-rev-1` release. This file is the design record behind it: why each part and value was chosen, and the dated corrections made on the way. Status lines further down are as of the date they give.

**Status: draft, 2026-11-27.** This is the schematic-ready parts list for every part on the main board, grouped by circuit block. The KiCad schematic (`h7b0-board.kicad_sch`, 10 sheets) was drawn from this list on 2026-11-27: ERC 0, BOM export 66 fitted / 10 Extended, which matches the tables below. **Revised the same day** for the BQ25895 charger and the Pi Zero 2 W switch (correction 8): ERC 0, BOM export **77 fitted / 10 Extended**, nothing DNP. **Rev 1 freeze (2026-11-27, `../REV1_SCOPE.md`):** ON → QON through D2, so **78 fitted**. **Correction 9 (2026-11-27):** passives consolidated and R24 added, so **79 fitted**, 15 passive part numbers instead of 19. **Correction 10 (2026-11-28):** +3V3 divider re-set to 510 k / 120 k (R24 = 0 Ω), so 17 passive part numbers, still 79 fitted. **Correction 11 (2026-11-28):** the Pi's 5 V now comes from its own TPS61023 boost fed from SYS (the PMID switch and C31 removed), so **81 fitted, 11 Extended**. **Correction 12 (2026-11-29):** Pi power self-hold R27 (+ copper-only J8), so **82 fitted**. **Correction 13 (2026-11-29):** WRX damping R28 (+ copper-only JP2), **83 fitted**. **Correction 14 (2026-11-30):** display CSX pull-up R29, **84 fitted**. **Correction 15 (2026-12-01):** Y2 → C6554955, **12 Extended**. From now on, change the schematic first and keep this file in step. Stock and prices are **live JLCPCB figures, refreshed 2026-11-28** for every part (1–9 tier price, USD; that's the tier a 2-board order uses for every part here). Re-check before ordering (see `../PRICING.md`, "Refreshing this page").

Sources: datasheets in `_reference/datasheets/` (local only, never committed): `STM32H743VG.pdf` (ST DS12110 rev 7), `BQ25601Charger.pdf` (TI SLUSCK5A, downloaded 2026-11-27; superseded), BQ25895 (TI SLUSC88, via the datasheets.md library), `RT8059Buck.pdf` (DS8059-04), `W25Q128JVSIQFlashMem.pdf`, `ER-TFT028A2-4_Datasheet.pdf`, `AW9364DNR_LEDDriver.pdf` (Awinic V2.3, downloaded 2026-11-27). Pins: [`PIN_PLAN.md`](PIN_PLAN.md). Conventions: [`../KICAD_CONVENTIONS.md`](../KICAD_CONVENTIONS.md).

Reference designators are provisional: KiCad annotation will renumber them. Legend: **B** = JLCPCB Basic (no feeder fee), **E** = Extended ($3.07 feeder fee per unique part per order). **DNP** = footprint only on rev 1. ⚠️ = assumption or open decision; all of them are collected in [Open decisions](#open-decisions) at the end.

## Summary

| | |
|---|---|
| Fitted parts per board | **84** (15 ICs/connectors/magnetics/crystals + 69 passives, LED and diode; correction 14) |
| DNP parts | 0 (the RT4812 boost was removed; correction 8) |
| Copper-only footprints (no BOM) | 50 key pads (49 matrix + ON), Pi pads J5 (Tag-Connect J1 removed 2026-11-30), mounting holes, test pads TP1–TP34, unfitted debug headers J6/J7 (block 11), solder jumpers JP1 (BOOT0) and JP2 (WRX damping, bridged; block 9) |
| Unique Extended parts (fitted) | **11** → $33.77 feeder fees per order |
| Parts cost per board (qty-1 prices) | **≈ $18.33** (STM32 alone is $11.76), all prices read live 2026-11-28 |
| SMT joints per board | ≈ 378 |

## Corrections to earlier design notes

These came out of checking the old notes against the datasheets (per the "don't trust old design notes" rule). Each one changes the design, so the BOM below already includes the fix.

1. **VBAT must not come from the LiPo through a BAT54.** The first power plan (old `docs/PCB_DESIGN.md`) routed LiPo → BAT54 → VBAT. A charged cell (4.2 V) minus a Schottky drop at µA current (~0.1–0.2 V) gives ~4.0–4.1 V. That's above VBAT's **operating limit of 3.6 V** (DS12110 §3.5.1, "VBAT = 1.2 to 3.6 V") and at or above its **absolute maximum of 4.0 V** (Table 21). **Fix:** tie VBAT to +3V3 with a 100 nF cap. +3V3 is up whenever a battery is fitted (the RT8059 has no enable control), so the RTC still runs through soft power-off. It resets only when the battery is removed or the BQ25601 is put in ship mode, the same as before. The BAT54 (an Extended part) is no longer needed.
2. **The RT8059 divider 100 k / 22.1 k is out of spec.** The datasheet's typical-application note asks for R2 = 60–300 kΩ (2–10 µA through R2) and a feed-forward cap with R1 × C1 = 3–6 µs. 22.1 kΩ draws 27 µA. Also, 0.6 × (1 + 100/22.1) = **3.315 V, above the panel's 3.3 V VCI/VDDI limit** (carrier README). **Fix:** R1 = 330 kΩ, R2 = 75 kΩ, C1 = 10 pF (all Basic): VOUT = 0.6 × (1 + 330/75) = **3.24 V**, I_R2 = 8 µA, R1·C1 = 3.3 µs.
3. **SYS is not held at 3.5 V on battery.** The first power plan (old `docs/PCB_DESIGN.md`) says SYS has a guaranteed 3.5 V minimum "while any power source is available". The BQ25601 regulates SYS ≥ VSYS_MIN **only while VBUS is present** (§9.4.1, Figure 9-7). On battery alone the BATFET is simply on (§9.3.2) and **SYS ≈ VBAT**, down to the depletion threshold (2.2–2.6 V). The BQ25895 behaves the same way (SLUSC88 §8.2.2: "the BATFET turns on and connects battery to system"; depletion 2.15–2.5 V). Consequences: the 3.3 V rail drops out once VBAT falls below about 3.25 V (3.15 V + ≈ 0.1 V since correction 10) (RT8059 at 100 % duty, 0.28 Ω P-FET + 40 mΩ inductor at 300 mA ≈ 0.1 V), and the backlight driver needs headroom (block 8). The firmware's ~3.6 V low-battery threshold still sits above both.
4. **The charger's default charge current is 2.048 A**, and a watchdog expiry puts it back to that default. Found on the BQ25601 (Table 9-2, §9.3.5.1); **the BQ25895 is the same** (ICHG default 2048 mA, REG04; watchdog-reset registers, REG07). The 500 mA default input limit caps charging at ~0.6 A until firmware raises IINLIM. **Firmware rule:** set ICHG to ≤ 0.5 C of the chosen cell first; after raising IINLIM, either keep kicking the watchdog or disable it (WATCHDOG = 00), otherwise a timeout charges a small cell at up to 2 A.
5. *(BQ25601 only, superseded by correction 8: the BQ25895 has no PSEL; its 500 mA default comes from D+/D− detection, and ILIM sets a hardware ceiling.)* **PSEL must be pulled up to REGN, not +3V3.** If the battery is flat, +3V3 is off when USB is plugged in, so a pull-up to +3V3 would leave PSEL low, which means a **2.4 A** input limit on a 500 mA port. REGN comes up from VBUS itself (§9.3.3.1).
6. **AO3401A dropped**, then **brought back as Q1, the Pi's 5 V switch** (correction 8, block 4), then **dropped again** with the Pi switch (correction 11). `PRICING.md` had listed it with no stated purpose.
7. **The AW9364 is a current *sink*, not a source** (found 2026-11-27 while drawing the schematic). Its datasheet's Figure 2 puts the LED anodes on VIN and each cathode into an LEDx pin, and the pin table says "LEDx: connect to the LED cathode". The first draft of block 8 tied LED1–4 to LEDA and LEDK to GND, which would never light the panel. **Fix:** LEDA (FFC 4, 5) → SYS, and LEDK (FFC 2, 3) → LED1–LED4 joined. The parts and the headroom are unchanged, and the carrier doesn't change.
8. **Charger changed from the BQ25601 to the BQ25895** (2026-11-27), because the Pi Zero 2 W is a firm plan and rev 1 should be able to power it. The BQ25895's built-in boost gives 5 V at up to 3.1 A on PMID, which replaces the separate RT4812 boost and its 9 DNP parts. Its SYS guidance is a **minimum** of 20 µF (§9.2.2.3), so the BQ25601's "≤ 20 µF" SYS budget no longer applies. The pin-out differs: PSEL and PG are gone (D+/D− in their place, left open), ILIM needs a resistor, and OTG needs a GPIO. **PB7 changes from charger PG to CHG_OTG**; "USB present" now comes from the charger's status register (VBUS_GD) after an INT. Cost: +$0.50 for the IC; the Extended count stays at 10.
9. **Passives consolidated, and +3V3 lowered to 3.18 V** (2026-11-27). With V_REF 0.588–0.612 V and 1 % parts, 330 k / 75 k gave 3.12–**3.36 V**, over the panel's 3.3 V VCI/VDDI maximum at the top end. The divider is now **R10 330 k + R24 100 k in series / R11 100 k**: 3.18 V typ, **3.07–3.297 V** worst case. That's inside 3.3 V (just: 3 mV of margin) and above the 3.0 V the W25Q128 needs at 133 MHz and the STM32's USB supply (VDD33USB = VDD on LQFP100) needs. 316 k / 75 k would also work, but 316 k is Extended only (C25814, +$3.07); 510 k / 120 k (both Basic, 3.04–3.27 V) was the option with more margin. The same pass removed duplicate part numbers: **R21 82 k → 100 k** (battery divider now VBAT / 2), **all 100 nF → C14663** (0603 50 V; C1–C5, C10–C12 were 0402 16 V C1525), and **C6, C20, C26 → C1779** (4.7 µF 0805 25 V, C18's part; were 0603 16 V C19666). Passive part numbers 19 → 15; fitted parts 78 → 79; +$0.03 per board. *(Divider superseded by correction 10: this worst case counted only the reference's ±2 %.)*
10. **+3V3 re-set to 3.15 V: 510 k / 120 k** (2026-11-28, from a verification pass over the whole 3V3 system). Correction 9's 3.07–3.297 V counted only V_REF ±2 %. The RT8059's guaranteed **output accuracy is ±3 %** ("Adjustable Output Voltage Accuracy", VIN = VOUT + ΔV to 5.5 V, 0–1 A; DS8059-04 EC table), which adds load and line regulation. With 1 % resistors on top, 430 k / 100 k gives **3.035–3.329 V**: 29 mV over the panel's 3.3 V VCI/VDDI maximum (ILI9341 §18.2.1; absolute max 4.6 V, so not a damage risk). The loads allow **3.0 V (STM32 USB, VDD33USB = VDD on LQFP100, DS12110 Table 122) to 3.3 V (panel)**: a ×1.100 window, against the regulator's ×1.097 worst-case spread, so the nominal must sit at ≈ 3.15 V. Nothing else on the rail needs more than 2.7 V (W25Q128 at ≤ 104 MHz; the planned QSPI clock is 60–100 MHz). **Fix:** R10 = 510 k (C23192, Basic), **R24 = 0 Ω** (C21189, Basic; keeps the routed stage-2 copper, which runs R10 → R24 → FB; a later spin can drop it), R11 = 120 k (C25808, Basic): **3.15 V typ, 3.007–3.298 V worst case**, I_R2 = 5 µA, R1·C1 = 510 k × 10 pF = 5.1 µs (3–6 µs). 330 k and the extra 100 k leave the BOM; passive part numbers 15 → 17; cost −$0.001. Also corrected: L2's DCR is **40 mΩ ±30 %** (≤ 52 mΩ, SXN datasheet p. 4; re-read 2026-11-29, this note first said "40 mΩ max"), not 46 mΩ. **Bench:** measure TP5 on each board; scope a load step at TP5, since the rail carries ≈ 23 µF effective (C27, C28, C6, the carrier's C1, nine 100 nF) against the datasheet's 10 µF and Richtek gives no maximum.
11. **The Pi's 5 V comes from its own boost, fed from SYS** (2026-11-28). With correction 8 the Pi took its 5 V from the BQ25895's PMID: VBUS through the RBFET with USB in, the charger's OTG boost on battery. That boost is built to power a USB peripheral through the port, and as an always-on internal rail it had two faults: **5 V dropped out for ~30–40 ms at every USB plug/unplug** while PMID switched between VBUS and the boost (TI E2E threads and a Hackaday build measured 30 and 38 ms; the 38 ms dip fell to ~3.6 V and shut the Pi down), and the boost may also drive the USB-C VBUS pin (IC_GUIDE §10 item 6). SYS has no such gap: the NVDC power path hands SYS from the buck to the BATFET without a break. **Fix:** U8 **TPS61023DRLR** (C919459, Extended, $0.23; TI SLVSF14B) boosts SYS to +5V, enabled by PI_EN (PB0); its shutdown is a true input/output disconnect (0.1 µA typ / 0.2 µA max), so it also replaces the Q1/Q2 high-side switch (Q1, Q2, R12, R13, C33 removed). L3 is the same FNR4030S 1 µH as L1 (no new feeder fee). The charger's OTG boost is no longer used (PB7 stays low), so PMID needs only ≥ 8.2 µF (SLUSC88 Table 6-1) and **C31 is removed**. Fitted parts 79 → 81, Extended 10 → 11, +$0.29 per board. Research and alternatives: PARTS_VERIFICATION.md "Pi 5 V: separate boost from SYS".
12. **Pi power self-hold** (2026-11-29). With the Pi tested on rev 1, any MCU reset (watchdog, brown-out, SWD flash, DFU) let PB0 float and R14 turned U8, and the Pi, off with no shutdown: SD-card corruption. **Fix:** R27 10 k (C25804, Basic, R6's part) from a new copper-only pad J8 (the Pi's GPIO4, pin 7, `gpio-poweroff`) to PI_EN, so the Pi holds its own EN high once it runs and drops it at the end of its shutdown; PB0 low still forces it off (IC_GUIDE §4). Fitted parts 81 → 82, +$0.002 per board, no new part number.
13. **WRX damping option** (2026-11-29). WRX (FMC_NWE, PD5) is the display's write strobe and runs ≈ 230 mm to the panel; ringing that makes a double edge writes an extra pixel (IC_GUIDE §8 Gotchas), and on an assembled board a damping resistor can't be added later. **Fix:** R28 33 Ω (C23140, Basic) in series beside U1, shorted by JP2, a solder jumper bridged in copper (copper only, no BOM line). As built WRX is a plain track, with the full data-hold margin; if the scope shows ringing, cutting JP2's link with a knife puts R28 in circuit (≈ 1 ns of the 3 ns hold margin at fmc_ker_ck 80 MHz). Fitted parts 82 → 83, one new Basic part number, ≈ +$0.002 per board (price not read live: the sandbox has no network; refresh with the next PRICING pass).
14. **Display CSX pull-up** (2026-11-30, from the datasheet re-check). Every panel control line except RESX (carrier R1) floated whenever the MCU wasn't driving the FMC pins: reset, an unprogrammed MCU, ROM DFU and Standby (the H7's GPIOs reset to analog, high-Z). With CSX floating the panel can take stray writes, or drive DB0–DB15 if RDX also floats low; in ROM DFU the bootloader runs SPI4 as a slave on PE11–PE14 (= DB8–DB11, AN2606 Rev 71 Table 145) and drives PE13 (MISO) whenever PE11 (its NSS) reads low (RM0433 SPI: the NSS active level enables MISO), so the two could fight. **Fix:** R29 10 kΩ (C25804, Basic, R1/R15's part) from CSX to +3V3, on the main board because the carrier is frozen; placed beside R28 (`place/place_csx.py`). With CSX high the panel ignores WRX, RDX and the bus. Costs 0.31 mA only while firmware holds CSX low (the FMC drives NE1 low just during an access, so ≈ 0 on average). Fitted parts 83 → 84, no new part number, ≈ +$0.002 per board (IC_GUIDE §8).
15. **Y2 part swap: C32346 → C6554955** (2026-12-01, at the JLCPCB BOM upload). JLCPCB marks the Basic Epson Q13FC13500004 (C32346) "Assembly Difficulty: High", and the upload warned that it may move the order to Standard ("Advanced") PCBA with extra charges. The replacement, **Epson FC-135R 32.7680KA-A3 (C6554955, Extended)**, carries no difficulty flag and is "Economic and Standard"; 10,124 in stock, $0.2122 (JLCPCB part page, 2026-12-01). Same Epson brief (`FC-135_Epson.pdf`): same 3.2 × 1.5 × 0.9 mm body and footprint, CL 12.5 pF, ±20 ppm, C1 3.4 fF, C0 1.0 pF, drive 0.5 µW; ESR **50 kΩ max** instead of 70 kΩ, so gm_crit drops 0.96 → ≈ 0.69 µA/V (more margin at Medium-high). Checked against the part's own datasheet (LCSC C6554955 copy, `Epson_FC-135R_C6554955.pdf`): recommended land 1.0 × 1.8 mm pads at 2.5 mm pitch = the board's footprint; pulling with C1 3.4 fF / C0 1.0 pF stays ≈ +63 ppm at CL ≈ 8 pF; drive level ≈ 0.02 µW at 1 V p-p (0.23 µW even at a full 3.3 V swing) against 0.5 µW typ / 1.0 µW max. The 19 pF "exact load" option would still need gm_crit 1.55 µA/V against Medium-high's 1.7, so 10 pF stays. C16/C17, the frequency offset and the calibration plan are unchanged. No copper change; cost +$3.07 feeder fee +$0.06 per board, against a Standard PCBA upgrade.
15. **TS divider re-centred: R2 68 k, R3 100 k** (2026-12-01, from the whole-board review). 10 k / 10 k put TS at 49.5–50.5 % of REGN, only 0.75 points above V_HTF max (48.75 %, SLUSC88 §7.5), checked at every charge start: a resistor pair at the edge of tolerance could refuse to charge. 68 k / 100 k gives **59.5 %** (59.0–60.0 % worst case): ≥ 10 points from V_HTF max and ≥ 12.7 from V_LTF min (72.75 %), inside the boost window (34.75–77 %) and the TS ADC range (21–80 %). Same ratio as the old 6.8 k fallback, but both values were already on the BOM (C23231 = R26, C25803 = R14), so no new part numbers (BOM lines unchanged at 37, cost ≈ +$0.001). Higher impedance: 30 µA from REGN instead of 300 µA (REGN is only on with VBUS present); Thevenin 40 kΩ at TS. The datasheet gives no TS input current; even 1 µA would move TS by 0.8 points. Same 0603 footprints and pads, so no copper change.
16. **SYS caps C22, C23 → 22 µF 25 V 0805** (2026-12-01, from the whole-board review). TI asks for "a **minimum** of 20 µF" on SYS for loop stability (§9.2.2.3; no maximum). The two 10 µF 10 V 0603 parts kept only ≈ 40–50 % at 4 V, ≈ 8–10 µF effective; TI's own EVM uses 10 µF 10 V X7R 0805 parts (SLUUBA2B BOM). Now C45783 (CL21A226MAQNNNE, already on the BOM for C19/C30/C41/C42): ≈ 25–28 µF effective for the pair 🔶 (no DC-bias curve read). **Layout (by hand, `pcbnew` API):** C22 stays at the SYS pins, (166.30, 153.34), rot 180; C24 moves down 0.37 mm to (166.45, 155.12); C23 moves to (166.50, 146.20), rot 0, above L1 on the In3 SYS trunk, with one SYS via (0.8/0.4) at (165.45, 147.35) and a 0.5 mm GND track to C20's GND via at (169.0, 143.05) (a GND via there would pass through the SYS trunk). SYS and GND pours reshaped (old C23 leg removed, GND pour now takes C22 and C24); the two GND tracks between the cap pads removed; L1's label moved inside L1. No other copper touched; DRC 0 at every severity on the stored fill. Nothing else on SYS is hurt by more capacitance (RT8059, TPS61023 and AW9364 inputs gain; the battery hot-plug inrush rises slightly). Cost ≈ +$0.156 per board; BOM lines unchanged at 37.

---

## 1. MCU: STM32H743VGT6 (LQFP100)

LQFP100 supply pins (DS12110 Table 9, LQFP100 column; checked against Figure 5): **VDD ×5** (11, 27, 50, 75, 100), VSS ×5 (10, 26, 49, 74, 99), VDDA 21, VSSA 19, VREF+ 20, VBAT 6, VCAP ×2 (48, 73), NRST 14, BOOT0 94. VDDLDO and VDD33USB aren't bonded out on this package (VDDLDO is tied internally to VDD, Table 9 note 8; Figure 5 rev note shows VDD33USB → VDD).

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U1 | STM32H743VGT6 | LQFP-100 14×14 | — | MCU (PIN_PLAN). ⚠️ Thinnest stock on the board: 268 in stock, **only 65 orderable** (2026-11-28) | C730183 | E | 268 | 11.7598 |
| C1–C5 | 100 nF X7R | 0603 | 50 V | One per VDD pin, next to the pin: "N × 100 nF" (Figure 15). Same part as every other 100 nF (correction 9) | C14663 | B | 44.4 M | 0.0048 |
| C6 | 4.7 µF X5R | 0805 | 25 V | VDD bulk, "+ 1 × 4.7 µF" (Figure 15); also covers the internal VDDLDO. Same part as C18 (correction 9) | C1779 | B | 2.50 M | 0.0222 |
| C7, C8 | 2.2 µF X5R | 0603 | 16 V, ESR < 100 mΩ | VCAP pins 48, 73: CEXT = 2.2 µF ±20 %, ESR < 100 mΩ (Table 25). LDO only; no SMPS on this part | C23630 | B | 3.14 M | 0.0080 |
| FB1 | 100 Ω @ 100 MHz, 800 mA | 0805 | — | +3V3 → VDDA filter (common practice; DS12110 doesn't require it) | C1015 | B | 2.45 M | 0.0248 |
| C9 | 1 µF X5R | 0603 | 50 V | VDDA + VREF+ (pins 21, 20 joined): "1 µF // 100 nF" (Figure 43, VREF+ connected to VDDA) | C15849 | B | 16.9 M | 0.0136 |
| C10, C11 | 100 nF X7R | 0603 | 50 V | One at VDDA pin 21, one at VREF+ pin 20 (Figure 43) | C14663 | B | — | 0.0048 |
| C12 | 100 nF X7R | 0603 | 50 V | VBAT pin 6, **tied to +3V3** (correction 1) | C14663 | B | — | 0.0048 |
| C13 | 100 nF X7R | 0603 | 50 V | NRST to GND. Internal pull-up only; no external resistor | C14663 | B | 44.4 M | 0.0048 |
| R1 | 10 kΩ 1 % | 0603 | — | BOOT0 pull-down: boot from flash. ROM DFU is reached by software jump or by shorting a pad to +3V3 | C25804 | B | 39.2 M | 0.0017 |
| Y1 | 8 MHz, CL 20 pF, ESR 80 Ω, ±10 ppm | SMD5032-2P (5.0 × 3.2) | −40…85 °C | HSE. YXC X50328MSB2GI | C115962 | B | 502 k | 0.2428 |
| C14, C15 | 30 pF C0G | 0603 | 50 V | Y1 load caps (calculation below) | C1658 | B | 510 k | 0.0049 |
| Y2 | 32.768 kHz, CL 12.5 pF, ESR 50 kΩ max | SMD3215-2P | −40…85 °C | LSE (RTC). Epson FC-135R 32.7680KA-A3 (correction 15: was C32346) | C6554955 | E | 10.1 k | 0.2122 |
| C16, C17 | 10 pF C0G | 0603 | 50 V | Y2 load caps (calculation below) ⚠️ | C1634 | B | 1.60 M | 0.0099 |
| ~~J1~~ | ~~Tag-Connect TC2030-NL~~ | **removed 2026-11-30** | — | Freed its left-edge strip for U1's fan-out (ROUTING_PLAN "U1 fan-out check"); SWD, SWO and NRST stay on J6 | — | — | — | — |

**HSE (Y1) load caps.** C1 = C2 = 2 × (CL − C_stray) = 2 × (20 − 5) = **30 pF**, with C_stray ≈ 5 pF (pins plus traces, ⚠️ assumed). Oscillator margin (ST AN2867 method): gm_crit = 4 × ESR × (2πf)² × (C0 + CL)² = 4 × 80 × (2π × 8 MHz)² × (5 pF + 20 pF)² ≈ **0.51 mA/V** (C0 = 5 pF max, YXC sheet; 0.43 was computed with 3 pF; 0.73 mA/V if the strays are DS12110's 10 pF estimate), below the H7's Gmcritmax of **1.5 mA/V** (DS12110 HSE table). ✅
*Why 8 MHz in a 5032 package:* it's the only in-stock **Basic** 8 MHz SMD crystal I found (the 3225 8 MHz parts are Extended or thin on stock; HC-49S-SMD C12674 is Basic but ~4 mm tall). If board space is tight, the Basic **12 MHz** 3225 crystal **C9002** (CL 20 pF, $0.09, 495 k in stock) works just as well with the same 30 pF caps: H7 HSE accepts 4–48 MHz, and USB uses HSI48 + CRS, not the HSE. Either way, the firmware clock tree is new for the H7.

**LSE (Y2) load caps.** With 2 × (12.5 − 3) = 19 pF caps the crystal would see its rated 12.5 pF, but **then gm_crit = 2.16 µA/V**, which needs LSEDRV = High (Gmcritmax 2.7 µA/V, DS12110 LSE table) and leaves almost no margin. No 15/18/20 pF C0G cap is Basic either. So: **10 pF caps (Basic, already used for the RT8059 feed-forward)** → effective CL ≈ 5 + 3 = 8 pF → gm_crit ≈ 0.96 µA/V at the FC-135's 70 kΩ (≈ 0.69 µA/V at the FC-135R's 50 kΩ, correction 15), which is fine at **Medium-high drive (1.7 µA/V)**. The cost is that the crystal runs **≈ 63 ppm fast** at the assumed 3 pF stray (44–74 ppm for 4–2.5 pF; Epson C1 = 3.4 fF, C0 = 1.0 pF), plus its ±20 ppm tolerance: **≈ 4–6 s/day** (re-checked 2026-11-28; the earlier "~40–50 ppm, ~4 s/day" was low), which the RTC's smooth calibration (±487 ppm) can trim out. The project has no timekeeping feature, so this is the cheap choice. ⚠️ If you want an accurate clock without calibration: use a **7 pF crystal, SC-32S C97604** (Extended, $0.18, 111 k in stock) with the same 10 pF caps. That's an exact load match, for +$3.07 per order.

## 2. BQ25895 charger and power path

**Changed 2026-11-27 from the BQ25601** (correction 8) so that rev 1 can power a Pi Zero 2 W directly. Reference: TI SLUSC88 (BQ25895), Table 6-1 (pin functions), Figure 9-1 and §9.2.2 (typical application). I²C address **0x6A** (§8.2.16). Same RTW WQFN-24 4×4 package as the BQ25601, but a different pin-out.

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U2 | BQ25895RTWR | WQFN-24 4×4, EP | 5 A charge, 3.1 A boost | Charger + NVDC power path. Its 5 V OTG boost on PMID is **not used** (correction 11: the Pi has its own boost, block 4). EP to solid GND with vias (Table 6-1 "PowerPAD") | C80200 | E | 5,909 | 1.7257 |
| C18 | **4.7 µF** X5R | **0805** | 25 V | VBUS (pin 1) to PGND, close to the IC. TI's pin table and EVM use 1 µF, but this is also the only capacitance at the USB-C VBUS pin, and **USB requires 1.0–10 µF across 0–5.25 V** (USB 2.0 Device Capacitance ECN): a 1 µF X5R falls below 1 µF at 5 V bias. 4.7 µF stays ≈ 3 µF at 5 V and ≤ 10 µF at 0 V. *Changed from 1 µF 0603 (C15849) on 2026-11-27*; side effects checked in IC_GUIDE §10. Samsung CL21A475KAQNNNE | C1779 | B | 2.50 M | 0.0222 |
| C19, C30 | 22 µF X5R | 0805 | **25 V** | PMID (pin 23). Table 6-1: "minimum 8.2 µF if OTG is not used". 2 × 22 µF = 44 µF nominal, ≈ 20 µF effective at 5 V. 25 V because PMID sees VBUS. *C31 removed 2026-11-28 (correction 11): with the OTG boost unused, the 40–60 µF boost figures no longer apply* | C45783 | B | 4.30 M | 0.0890 |
| C20 | 4.7 µF X5R | 0805 | 25 V (≥ 10 V required) | REGN (pin 22) to GND, close to the IC (Table 6-1: "4.7-µF (10 V rating)"). Same part as C18 (correction 9) | C1779 | B | — | 0.0222 |
| C21 | 47 nF X7R | 0603 | 50 V | BTST (21) to SW (19/20) bootstrap (Table 6-1: 0.047 µF) | C1622 | B | 1.45 M | 0.0056 |
| L1 | 1 µH, 18 mΩ, Irms 4.7 A / Isat 5.7 A | 4×4×3 mm, shielded | — | "1-µH and minimum of 20-µF output capacitor is recommended" (§9.2.2.3). **Charging** (§9.2.2.1, I_SAT ≥ ICHG + ½ I_RIPPLE): ripple at VBUS 5 V, VBAT 3.7 V = 5 × 0.74 × 0.26 / (1.5 MHz × 1 µH) = 0.64 A; at the 2.048 A default ICHG the peak is 2.37 A ✅. (The BQ25895 boost, which drove a 4.2–4.9 A peak through L1, is no longer used: correction 11.) Same part as L3 (block 4). cjiang FNR4030S1R0MT | C167865 | E | 6,990 | 0.0571 |
| C22, C23 | 22 µF X5R | 0805 | 25 V | SYS (pins 15/16): "Connect a 20 µF closely to the SYS pin" (Table 6-1) and "**minimum** of 20 µF" (§9.2.2.3). Were 10 µF 10 V 0603 (≈ 8–10 µF effective at 4 V for the pair); now ≈ 25–28 µF effective 🔶 (correction 16). C22 at pins 15/16; C23 on the In3 SYS trunk ≈ 6 mm away. No upper limit on this chip, unlike the BQ25601's "≤ 20 µF". Same part as C19/C30/C41/C42 | C45783 | B | 4.30 M | 0.0890 |
| C32 | 10 µF X5R | 0603 | 10 V | SYS at the buck (pour round C32, C26, U3 VIN) | C19702 | B | 10.3 M | 0.0111 |
| C24 | 10 µF X5R | 0603 | 10 V | BAT (pins 13/14): "Connect a 10 µF closely to the BAT pin" (Table 6-1) | C19702 | B | — | 0.0111 |
| R2 | 68 kΩ 1 % | 0603 | — | TS divider top (REGN → TS): **no thermistor**, TS held at **59.5 % of REGN** (59.0–60.0 % with 1 % parts), mid-window between V_HTF max 48.75 % and V_LTF min 72.75 % (correction 15). This disables temperature protection for both charging and boost ⚠️ (open decision 2). Same part as R26. For a 3-wire 103AT cell, recompute the divider from the BQ25895 TS thresholds (§8.2.7.5) | C23231 | B | 574 k | 0.0016 |
| R3 | 100 kΩ 1 % | 0603 | — | TS divider bottom (TS → GND), correction 15. Same part as R14 | C25803 | B | — | 0.0026 |
| R4 | 120 Ω 1 % | 0603 | — | **ILIM (pin 10) to GND: hardware input-current ceiling**, I = K_ILIM / R with K_ILIM = 320 / 355 / 390 → **2.67 / 2.96 / 3.25 A**. The real limit is the lower of this and the IINLIM register. **ILIM open means zero input current** (§8.2.12), so this part must be fitted | C22787 | B | 2.39 M | 0.0019 |
| R5 | 1 kΩ 1 % | 0603 | — | STAT LED current limit from +3V3: (3.3 − 2.0) / 1 k ≈ 1.3 mA. STAT is low while charging and blinks at 1 Hz on a fault (Table 6-1) | C21190 | B | 36.4 M | 0.0015 |
| D1 | Red LED 615–630 nm | 0603 | 20 mA | Charge indicator. ⚠️ It must be visible through the case (or a light pipe); if not, it's still useful for bring-up | C2286 | B | 8.44 M | 0.0077 |
| R6 | 10 kΩ 1 % | 0603 | — | INT (pin 7) open-drain pull-up to +3V3 (Table 6-1) → PB5 (EXTI5). INT is a 256 µs pulse: catch the edge | C25804 | B | — | 0.0017 |
| R7 | 100 kΩ 1 % | 0603 | — | **OTG (pin 8) pull-down**, driven by **PB7** (CHG_OTG). The boost runs only when the OTG pin is high, OTG_CONFIG = 1 and there's no VBUS (§8.2.5). OTG_CONFIG defaults to 1 and the watchdog restores it, so the pin, not the register, keeps the boost off. **The boost is not used** (correction 11): firmware keeps PB7 low; the line stays wired in case a later revision wants USB OTG host power | C25803 | B | 11.8 M | 0.0026 |
| R8, R9 | 10 kΩ 1 % | 0603 | — | SCL (pin 5) → PB8, SDA (pin 6) → PB9, pull-ups to +3V3 (Table 6-1) | C25804 | B | — | 0.0017 |
| — | — | — | — | **CE (pin 9) tied to GND**: charging enabled ("CE pin must be pulled High or Low", Table 6-1); firmware can stop charging with CHG_CONFIG | — | — | — | — |
| D2 | 1N4148W | SOD-123 | 75 V, 150 mA | **ON key → QON** (decision 3, decided 2026-11-27). The ON pad pulls QON (pin 12, internal 200 kΩ pull-up to BAT, VIL 0.4 V, §7.5) low directly. D2, anode PA0 (KEY_POWER) / cathode QON, lets the MCU see the press (≈ 0.5 V typ, ≤ 0.65 V at the PA0 pull-up current, below VIL 0.9–0.95 V; IC_GUIDE §9) and blocks QON's pull-up from back-feeding PA0 when +3V3 is off in ship mode. Silicon, not Schottky: nA leakage at 4 V. Hold ON 1.25–2.25 s to leave ship mode; 12–18 s on battery resets SYS. QON also on test pad TP3 | C81598 | B | 4.11 M | 0.0123 |
| — | — | — | — | **D+ / D− (pins 2, 3) and DSEL (pin 24) unconnected.** The USB data lines belong to the STM32 (block 6), so the charger doesn't run BC1.2 detection on them. With D+/D− open, the automatic detection ends as SDP or "unknown adapter", both **500 mA** (Table 8-3). ⚠️ Confirm on the first board by reading VBUS_STAT after plug-in | — | — | — | — |

**Settings for the firmware charger driver** (no driver exists yet):
- At start-up: clear **AUTO_DPDM_EN** (REG02[0]) so D+/D− detection never runs, and clear HVDCP_EN / MAXC_EN (no 9 V / 12 V requests) and ICO_EN. Run I²C1 at 100 kHz. The full ordered list is IC_GUIDE §2 "Firmware".
- ICHG: set to ≤ 0.5 C of the cell **before** raising IINLIM (default 2.048 A; correction 4). For the frozen ~2000–2500 mAh cell that allows 1.0–1.25 A; start at 500 mA until U2's heat is measured (IC_GUIDE §2).
- IINLIM: read CC1/CC2 (block 6), then Default USB → leave 500 mA; 1.5 A advertisement → 1.5 A; 3 A advertisement → up to 3.0 A (R4 caps it at 2.67 A worst case). The Pi (through SYS and U8), the rest of SYS and charging all share this limit when USB is in; past it, the battery supplements SYS.
- Watchdog: disable (REG07 WATCHDOG = 00) or kick it. On expiry the registers marked "by Watchdog" return to default, including **ICHG**.
- Boost (OTG): **not used** (correction 11). Keep PB7 (OTG pin) low; the R7 pull-down holds it low in reset.
- VSYS_MIN: keep the 3.5 V default. VREG: 4.208 V default (fine for a standard LiPo).
- The built-in ADC reads VBAT, SYS, VBUS, TS and charge current. It can cross-check, and later replace, the PC0 battery divider (block 7).
- Ship mode (BATFET_DIS): immediate by default, 10–15 s entry delay with BATFET_DLY = 1 (REG09); exit by QON low for **1.25–2.25 s** or plugging in USB (§7.6). See open decision 3.

## 3. RT8059 3.3 V buck (SYS → +3V3)

Reference: Richtek DS8059-04, Typical Application Circuit (page 2) and Applications Information.

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U3 | RT8059GJ5 | TSOT-23-5 | VIN 2.8–5.5 V, 1 A | 3.3 V buck, 1.5 MHz, 100 % max duty | C20542 | E | 39,055 | 0.1704 |
| C26 | 4.7 µF X5R | 0805 | 25 V | CIN = 4.7 µF (typical application). Same part as C18 (correction 9). Part of the BQ25895's ≥ 20 µF SYS capacitance (no upper limit) | C1779 | B | — | 0.0222 |
| L2 | 2.2 µH, 40 mΩ, 3.4 A | 4×4×2 mm, shielded | — | L = 2.2 µH (typical application). **Check:** ripple ΔI_L = (VOUT / (f × L)) × (1 − VOUT/VIN). Worst case VIN = 4.4 V (SYS while charging): (3.15 / (1.5 MHz × 2.2 µH)) × (1 − 3.15/4.4) = 0.27 A, i.e. 0.4 × I_MAX at 0.65 A, the datasheet's starting point. Peak current at a 0.5 A load is 0.63 A, far under 3.4 A. Low DCR matters here because it eats dropout headroom on a low battery (correction 3). SXN SMNR4020-2.2UH | C135262 | E | 116,878 | 0.0534 |
| C27, C28 | 10 µF X5R | 0603 | 10 V | COUT = 10 µF (typical application). Two in parallel, because a 10 V 0603 part keeps only ~60 % of its capacitance at 3.3 V | C19702 | B | — | 0.0111 |
| R10 | 510 kΩ 1 % | 0603 | — | FB upper (R1): R1 = R10 + R24 = 510 kΩ. VOUT = 0.6 × (1 + 510/120) = **3.15 V**, 3.007–3.298 V worst case (corrections 2, 9, 10) | C23192 | B | 592 k | 0.0020 |
| R24 | 0 Ω | 0603 | — | In series with R10 (node FB_MID). A link since correction 10: kept only because stage 2 is routed through it | C21189 | B | 14.1 M | 0.0020 |
| R11 | 120 kΩ 1 % | 0603 | — | FB lower (R2): within the 60–300 kΩ range; I_R2 = 0.6 / 120 k = 5 µA (2–10 µA range) (correction 10) | C25808 | B | 838 k | 0.0016 |
| C29 | 10 pF C0G | 0603 | 50 V | Feed-forward across R1 (C1 in the datasheet): R1 × C1 = 510 k × 10 pF = 5.1 µs, inside 3–6 µs; it spans R10 + R24 | C1634 | B | — | 0.0099 |
| — | — | — | — | **EN tied to VIN (SYS)**: always on. EN must not float (pin table) | — | — | — | — |

Load estimate on +3V3 (⚠️ not measured): STM32H743 at 480 MHz 148 mA typ with all peripherals off, 226 mA typ / 348 mA max (25 °C) / 439 mA max (TJ 85 °C) with all of them on (DS12110 rev V Table 129, Run from ITCM); panel logic ~10 mA; W25Q up to 25 mA; I/O switching ~10 mA → **~0.2 A typical, ≤ 0.45 A worst case**, inside the 1 A rating (≥ 2×). The backlight runs from SYS, not +3V3. **Thermal:** the RT8059 loses ≈ 20–75 mW over that range (+5 to +20 °C on the datasheet's single-layer 255 °C/W board; less on this 6-layer board). The rail's real heat is the MCU: 0.5–1.1 W × 45 °C/W (LQFP100, Table 228) = +25 to +50 °C, against a **TJ ≤ 105 °C limit at VOS0 / 480 MHz** (125 °C at VOS1 / 400 MHz, Table 123).

## 4. Pi Zero 2 W: 5 V boost and link

**Changed 2026-11-28 (correction 11).** The Pi's 5 V comes from **U8, a TPS61023 boost fed from SYS**, enabled by PI_EN (PB0). SYS stays up without a gap when USB is plugged or unplugged (the NVDC power path), so the Pi does too; the old PMID switch dropped out for ~30–40 ms each time. Reference: TI SLVSF14B, §8.2 "Li-ion battery to 5-V boost converter" (2.7–4.35 V in, 5 V 1.5 A out, 1 µH, 10 µF in, 2 × 22 µF out), which is this circuit.

> ⚠️ **DESIGN RULE (decided 2026-11-29): the Pi never powers USB peripherals.** Nothing is ever plugged into the Pi Zero 2 W's USB port, and nothing else draws from the Pi's 5 V. U8, L3, J3 (2 A), the SYS trunk and the thermal budget are sized for a **bare Pi only** (≈ 0.1–0.6 A, design ceiling 1 A out). A Pi with USB devices could pull 1.5 A+ from U8, which overheats it from a low cell (≈ 0.8 W) and puts ≈ 2.8 A through J3. Wanting peripherals means a rev 2 power redesign, not a firmware change.

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U8 | TPS61023DRLR | SOT-563 (DRL), 0.6 mm tall | VIN 0.5–5.5 V, VOUT ≤ 5.5 V; 3.7 A typ / **2.7 A min** valley switch limit; 1.5 A at 5 V from a Li-ion cell (§8.2) | Boost SYS → +5V (Pi). EN high ≥ 1.2 V, low ≤ 0.35 V: driven straight from PB0. **Shutdown = true disconnect** (VOUT cut off from VIN), 0.1 µA typ / 0.2 µA max from VIN at 25 °C (§6.5): no standby drain and no back-feed. Pinout FB 1, EN 2, VIN 3, GND 4, SW 5, VOUT 6; KiCad `SOT-563` matches TI's DRL land pattern (0.5 mm pitch) | C919459 | E | 10,405 | 0.2336 |
| L3 | 1 µH, 18 mΩ, Isat 5.7 A | 4×4×3 mm, shielded | — | TI: 0.37–2.9 µH effective, 1 µH typical. Peak at 1.5 A out from 3.0 V, VOUT 5.28 V max, η 90 %, L −30 %: D = 1 − 3.0 × 0.9 / 5.28 = 0.49, I_DC = 5.28 × 1.5 / (3.0 × 0.9) = 2.93 A, ripple = 3.0 × 0.49 / (0.7 µH × 1 MHz) = 2.10 A → **3.98 A** ✅ (corrected 2026-11-29; was 3.6 A with D = 0.4). In current limit (valley 3.7 A typ + ripple) the peak is ≈ 5.8 A with L at −30 %, 5.1 A at 1 µH: about Isat, only during an overload (IC_GUIDE §4). **Same part as L1**: no new feeder fee | C167865 | E | 6,957 | 0.0571 |
| C40 | 10 µF X5R | 0603 | 10 V | VIN to GND, at the pins (§8.2.2.5: "10 µF is sufficient"; effective ≥ 1 µF) | C19702 | B | 12.4 M | 0.0112 |
| C41, C42 | 22 µF X5R | 0805 | 25 V | VOUT to GND, close to VOUT and GND (§8.2.2.3, §10.1). Effective range 4–1000 µF; 2 × 22 µF ≈ 20–25 µF effective at 5 V. Same part as C19/C30 | C45783 | B | 4.30 M | 0.0890 |
| R25 | 510 kΩ 1 % | 0603 | — | FB divider, top. V_OUT = V_REF × (1 + R25/R26) = 0.595 × (1 + 510/68) = **5.06 V typ**; worst case (V_REF 580–610 mV in PWM, 1 % parts) **4.84–5.28 V**. Divider current ≈ 8.7 µA only while running. Same part as R10 | C23192 | B | 592 k | 0.0020 |
| R26 | 68 kΩ 1 % | 0603 | — | FB divider, bottom (< 300 kΩ: "at least 100 times" the FB leakage, §8.2.2.1) | C23231 | B | 574 k | 0.0016 |
| C43 | 220 pF X7R | 0603 | 50 V | Feed-forward across R25: f_FFZ = 1 / (2π × 510 k × 220 pF) ≈ 1.4 kHz. TI recommends ≈ 1 kHz when the output capacitance passes 40 µF (§8.2.2.4), which the Pi's own input caps can push it to | C1603 | B | 1.37 M | 0.0067 |
| R14 | 100 kΩ 1 % | 0603 | — | PI_EN (PB0) pull-down: the boost (and the Pi) stays off while the MCU is in reset | C25803 | B | — | 0.0026 |
| R27 | 10 kΩ 1 % | 0603 | — | **Pi self-hold** (correction 12): J8 (Pi GPIO4) → PI_EN. EN = PB0 OR Pi GPIO4; with R14 the Pi's 3.3 V gives EN ≈ 3.0 V, and PB0 low overrides it at 0.33 mA (IC_GUIDE §4) | C25804 | B | — | 0.0017 |
| R22, R23 | 1 kΩ 1 % | 0603 | — | Series on the UART lines (PA2 → Pi RXD, Pi TXD → PA3). Limits current if either side drives a line while the other is unpowered | C21190 | B | — | 0.0015 |
| J5 | 1 × 6 pads, 2.54 mm | THT pads | — | **Copper only, hand-wired**: 1–2 +5V → Pi pins 2/4; 3–4 GND → Pi pins 6/9; 5 → Pi pin 10 (GPIO15 RXD); 6 → Pi pin 8 (GPIO14 TXD). Excluded from BOM and position files | — | — | — | — |
| J8 | 1 pad, 2.54 mm | THT pad | — | **Copper only, hand-wired**: PI_HOLD → Pi pin 7 (GPIO4), in line with J5 (its "pad 7"). Excluded from BOM and position files (correction 12) | — | — | — | — |

- **USART2 on PA2 (TX) / PA3 (RX), AF7**; PI_EN on PB0. 3.3 V logic on both sides. PA9/PA10 stay the debug UART.
- **Input current:** at 1 A out the boost draws ≈ 1.6 A from SYS at 3.5 V (≈ 94 % efficient at 3.6 V in, §6.6). On battery that comes through the BATFET and J3 (2 A rating, block 7); with USB in it shares IINLIM with the rest of SYS and charging, and the battery tops up the difference. The Pi Zero 2 W normally draws well under 1 A.
- **Low battery:** U8 runs down to a 0.5 V input, so the Pi keeps 5 V until the BQ25895 turns the BATFET off (2.15–2.5 V). Firmware should shut the Pi down well before that (at the ~3.6 V low-battery warning).
- **Back-feed:** with U8 off, the disconnect blocks a Pi powered from its own USB from feeding SYS (VOUT leakage 1 µA typ / 3 µA max into an off device). Still, don't power the Pi from both at once while U8 is on.
- Firmware: shut the Pi down over the UART before clearing PI_EN, or its SD card can be corrupted.

## 5. W25Q128JVSIQ QUADSPI flash (user data)

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U5 | W25Q128JVSIQ | SOIC-8 208 mil | 2.7–3.6 V | User data only (the first power plan, old `docs/PCB_DESIGN.md`) | C97521 | **B** | 61,498 | 2.1604 |
| C35 | 100 nF X7R | 0603 | 50 V | VCC decoupling | C14663 | B | — | 0.0048 |
| R15 | 10 kΩ 1 % | 0603 | — | /CS pull-up to +3V3: keeps the flash deselected while the STM32 is in reset and PB6 floats ("If needed a pull-up resister on the /CS pin can be used", W25Q datasheet §4.1) | C25804 | B | — | 0.0017 |

**No pull-ups on IO2 (/WP) and IO3 (/HOLD).** On the **-IQ** ordering code, the QE bit is **factory-set to 1** ("factory fixed default for part numbers with ordering options IQ/IN & JQ", Status Register-2 section). With QE = 1, /WP and /HOLD stop working as control pins and become IO2/IO3, so a floating line at reset can't trigger a hold or write-protect.

## 6. USB-C (TYPE-C-31-M-12)

Safety analysis, placement, trace widths and open checks for this block: [IC_GUIDE §10](IC_GUIDE.md#10-usb-c-connection-subsystem). Connector rating checked against the HRO drawing on 2026-11-27 (5 A, 20 V).

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| J2 | TYPE-C-31-M-12 (Korean Hroparts) | 16-pin SMD + 4 shell tabs | 5 A, 20 V | USB 2.0 receptacle. Symbol `libs/JP-USB-C.kicad_sym`, footprint `EasyEDA:USB-C_TYPE-C-31-M-12_HRO-2020` (from the HRO drawing; IC_GUIDE §10). Shell to GND | C165948 | E | 391,723 | 0.1874 |
| R16, R17 | 5.1 kΩ 1 % | 0603 | — | Rd pull-downs on CC1, CC2 (USB Type-C spec, sink role). **Without them a USB-C charger never turns VBUS on** (PARTS_VERIFICATION.md) | C23186 | B | 17.3 M | 0.0015 |
| R18, R19 | 10 kΩ 1 % | 0603 | — | Series resistors CC1 → **PC4** (pin 32, ADC12_INP4), CC2 → **PC5** (pin 33, ADC12_INP8; pin numbers corrected 2026-11-27 against DS12110 Table 9). Both pins are **TT_a** (3.6 V-tolerant, not 5 V-tolerant). CC sits at ≤ 2.04 V across Rd, but with a flat battery the MCU is unpowered while VBUS is live: 10 k keeps the CC level correct and the injection current tiny | C25804 | B | — | 0.0017 |
| C38, C39 | 100 nF X7R | 0603 | 50 V | Hold caps at PC4 and PC5 (after the 10 k). **Needed:** the ADC's maximum source impedance is 1150 Ω at 12 bits (DS12110 Table 184, R_AIN), so a 10 k source only reads correctly from a charged cap. τ = 1 ms; sample CC no faster than every ~10 ms. *Added 2026-11-27 (missed in the first draft).* | C14663 | B | — | 0.0048 |
| U6 | TPD4E05U06DQAR | USON-10 2.5 × 1.0 | 5.5 V VRWM, 0.5 pF | ESD on **D+, D−, CC1, CC2**, at the connector (PARTS_VERIFICATION.md §"Charger USB detection", item 4). Pins (2026-11-29, in J2's order): 1 + 10 CC1, 2 + 9 D−, 4 + 7 D+, 5 + 6 CC2 (NC pins on their channel's net for flow-through routing; IC_GUIDE §7) | C138714 | E | 22,012 | 0.0844 |
| — | — | — | — | **D+ / D− → PA12 / PA11** directly (OTG_FS internal PHY, no series resistors). VDD33USB is VDD on LQFP100, so firmware sets PWR_CR3 USB33DEN | — | — | — | — |

**CC reading** (firmware): voltage on Rd: < 0.66 V = Default USB, 0.66–1.23 V = 1.5 A, > 1.23 V = 3.0 A. Read whichever CC line isn't ~0 V. Checked against USB Type-C R2.5 Table 4-36 on 2026-11-27: both thresholds sit inside the spec's decision bands. **Default on a USB 2.0 port means 100 mA until configured, 500 mA after** (USB 2.0 §7.2.1): see IC_GUIDE §10 Firmware.

**VBUS bulk cap.** No separate bulk cap at the connector. USB requires **1.0–10 µF** across VBUS over 0–5.25 V (USB 2.0 Device Capacitance ECN; Type-C R2.5 Table 4-3). C18 (4.7 µF 25 V X5R 0805, changed from 1 µF on 2026-11-27 because a 1 µF X5R drops below 1.0 µF at 5 V bias) sits directly on VBUS; the 66 µF on PMID (C19, C30, C31) is **behind the BQ25895's reverse-blocking FET** (RBFET, Table 6-1), which turns on only after the source qualifies (§8.2.3.2). So the cable sees C18 alone at attach (≈ 3–5 µF). ⚠️ The datasheet doesn't say how fast the RBFET charges PMID once it turns on: scope VBUS at plug-in on the first board for a dip or inrush spike. No TVS on VBUS: VBUS is rated to 22 V absolute max (§7.1), so a 5 V-only sink doesn't need one.

## 7. Battery

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| J3 | JST S2B-PH-SM4-TB(LF)(SN) | 2-pin 2.0 mm, side entry SMD | 2 A | LiPo connector. Footprint `Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal` (PARTS_VERIFICATION.md). ⚠️ **Check the polarity of the cell you buy**: hobby LiPos with JST PH plugs come wired both ways. ⚠️ 2 A is below the ~3.3 A the cell supplies if the boost ever gives the Pi 2 A; fine for the Pi's normal < 1 A (IC_GUIDE §4) | C295747 | E | 11,870 | 0.2039 |
| R20 | 100 kΩ 1 % | 0603 | — | Battery divider top (the first power plan, old `docs/PCB_DESIGN.md`) | C25803 | B | — | 0.0026 |
| R21 | 100 kΩ 1 % | 0603 | — | Divider bottom → **PC0** (ADC123_INP10). VBAT / 2: 4.2 V → **2.10 V**, and the charger's highest VREG (4.608 V) → 2.30 V, below VDDA (≥ 3.0 V) ✅. Same part as R20 (correction 9); firmware scale ×2 | C25803 | B | — | 0.0026 |
| C36 | 100 nF X7R | 0603 | 50 V | ADC filter at PC0. Also the charge reservoir for the ADC: the divider's 50 kΩ source is far above the 1150 Ω R_AIN limit (DS12110 Table 184), so the reading is only right from this cap. τ = 5 ms; sample no faster than every ~50 ms | C14663 | B | — | 0.0048 |

⚠️ **The divider draws 21 µA all the time** (4.2 V / 200 kΩ): ~0.5 mAh/day, so ~5 years to drain a 1000 mAh cell by itself. It's acceptable, but it's the biggest Stop-mode load after the MCU. If it matters later, put the bottom resistor through a GPIO-switched N-FET.

**LiPo size: about 48 × 50 × 8 mm of usable space** in the old 4×AAA section, estimated from photos (`../enclosure/CASE_MEASUREMENTS.md`, "Battery compartment"; the coin cell and AAA pitch agree on the scale). The ribs between the AAA cradles have to be cut flat. The BOM assumes a **2-wire cell with a built-in protection circuit (PCM)** and no NTC. **Recommended: an 804040-class cell (8 × 40 × 40 mm, ~1000–1200 mAh)**: with its PCM it's ~44 mm long, leaving ~4–6 mm margin each way. **The user plans to Dremel out all the old battery structure** (including the coin-cell wall), which gives ~70 × 48 × 8–9 mm: then a **50 × 60 mm footprint cell at 8 mm (e.g. 805060-class, ~2000–2500 mAh, ICHG ~1 A)** fits with its PCM (~64 mm long). Charging at 1 A needs IINLIM raised from the CC reading; on a 500 mA USB port it charges more slowly, which is harmless. **Depth measured 2026-11-28: 10.5 mm from the board's back to the case, and the cell faces the board's parts (the bays are open on the board side), so the cell is 8 mm thick at most** (`../enclosure/CASE_MEASUREMENTS.md`, "Depth under the main board"): 103040 and 104050 (10 mm) are out. Capacities are typical listings, not checked:

| Cell code | Size (T × W × L, mm) | Typical capacity | ICHG at 0.5 C |
|---|---|---|---|
| 802540 | 8 × 25 × 40 | ~800 mAh | 400 mA |
| 103040 | 10 × 30 × 40 | ~1000–1200 mAh | 500 mA |
| 603450 | 6 × 34 × 50 | ~1000–1100 mAh | 500 mA |
| 104050 | 10 × 40 × 50 | ~2000 mAh | 1000 mA |
| **804040** (recommended) | 8 × 40 × 40 | ~1000–1200 mAh | 500 mA |

802540 and 804040 fit the ~48 × 50 × 8 mm space; 103040 and 104050 are too thick (10 mm); 603450 and 104050 are too long (50 mm + PCM) for the ~52 mm bay unless the coin-cell wall is removed.

## 8. Display backlight driver

The panel has **4 LEDs in parallel, common cathode**: LEDK on pin 1, LEDA1–4 on pins 2–5 (ER-TFT028A2-4 datasheet, pin table and §4.4). Vf = 3.2 V typ, 3.4 V max at 80 mA total; 70–80 mA total. The carrier joins LEDA1–4 into LEDA (FFC 4, 5) and passes LEDK (FFC 2, 3).

The supply problem: on battery, SYS ≈ VBAT = 3.5–4.2 V over the useful range (correction 3), so the headroom above Vf is only **0.1–1.0 V**.

| | **A. AW9364DNR constant-current driver** (recommended) | **B. PWM'd N-FET low-side switch + resistor** |
|---|---|---|
| How | 4 × 20 mA low-side current **sinks** (correction 7). LEDA → SYS; all 4 LEDx outputs joined on the common cathode LEDK | AO3400-type N-FET on LEDK, series resistor, PWM on PD12/TIM4_CH1 |
| Regulation | Constant 80 mA total (±5 % matching), **50 mV dropout** at 20 mA (AW9364 electrical table): stays in regulation down to SYS ≈ Vf + 0.05 V ≈ 3.25–3.45 V | None: I = (SYS − Vf) / R. Over SYS 3.6–4.2 V that's a **2–3× brightness swing**; firmware would have to scale the PWM from the battery ADC reading, with Vf spread and temperature still uncorrected |
| Dimming | 16 steps by counting EN pulses (20 → 1.25 mA per channel; AW9364 Table 1). PD12 drives EN as a GPIO | Any PWM duty |
| Parts | 2 (IC + 1 µF) | 3 (FET, resistor, gate pull-down), all Basic |
| Cost | $0.19 + **$3.07 feeder fee** | ≈ $0.01, no feeder fee |
| Power loss | (SYS − Vf) × 80 mA ≤ 80 mW at a full battery | Same in the resistor |

**Recommendation: A, the AW9364DNR.** It's the only option that keeps the brightness constant across the battery range, and it costs $3.26 more per order. It's in stock (6,913) at JLCPCB. (I also checked the CAT3604 charge-pump driver: 0 in stock.)

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U7 | AW9364DNR | DFN-8 2×2 EP | VIN 2.8–5.5 V, 4 × 20 mA | Backlight driver. VIN from SYS. LED1–LED4 joined ← **LEDK** (FFC 2, 3), the panel's common cathode (correction 7). EN (internal 150 kΩ pull-down) ← **PD12** as GPIO. PGND/AGND/EP → GND | C401007 | E | 6,908 | 0.1920 |
| C37 | 1 µF X5R | 0603 | 50 V | VIN cap, 1 µF (AW9364 Figure 2) | C15849 | B | — | 0.0136 |
| — | — | — | — | **LEDA (FFC 4, 5) → SYS** on the main board, the same supply as VIN, so headroom = SYS − Vf (correction 7) | — | — | — | — |

⚠️ **Firmware:** the backlight is no longer driven by TIM4_CH1 PWM. To set the current, hold EN low for longer than the shutdown delay (> 2.5 ms), then send n rising edges (high ≥ 0.5 µs, low 0.5–500 µs) and leave EN high. **n = 1 is the brightest (20 mA/ch) and n = 16 the dimmest (1.25 mA/ch)** (AW9364 Table 1). **Cap: never send fewer than 4 edges.** At n = 1 the four channels can total 94 mA worst case (23.5 mA max each), over the panel's 80 mA max (ER §4.4); n = 4 (16.25 mA/ch) stays ≤ 76 mA worst case. Details: IC_GUIDE §6. Update PIN_PLAN (done in this change).

## 9. Display FFC connector

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| J4 | XUNPU FPC-05F-50PH20, 50-pin 0.5 mm, flip-top, **bottom contact** | SMD right angle, 2.0 mm high | 0.5 A/pin, 50 V | **Same part as carrier J1 and J2** (all three FFC connectors are one part since 2026-11-28). Footprint `../libs/EasyEDA.pretty/FPC-SMD_50P-P0.50_FPC-05F-50PH20`, which matches XUNPU's recommended land exactly | C2856813 | E | 9,655 | 0.2737 |
| R28 | 33 Ω 1 % | 0603 | — | **WRX series damping** (correction 13): U1 pin 86 (FMC_NWE) → WRX, beside U1 at (133.5, 52.6). Shorted by **JP2** (`Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm`, copper only, at (133.5, 50.6)): R28 is in circuit only if JP2's link is cut (IC_GUIDE §8) | C23140 | B | 2,319,032 (library snapshot 2025-07) | ≈ 0.002 |
| R29 | 10 kΩ 1 % | 0603 | — | **CSX pull-up to +3V3** (correction 14): keeps the panel deselected while the FMC pins are high-Z (reset, ROM DFU, Standby, unprogrammed MCU). Beside R28 at (137.0, 52.6), B.Cu; +3V3 pad above R8's | C25804 | B | — | 0.0017 |
| (cable) | **JS05A-50P-050-4-8** (50 mm, C2857544) **and JS05A-50P-060-3-4** (60 mm, C18212931): 50-pin 0.5 mm, 0.3 mm thick, **same-side contacts** (type A) | — | — | Bought from LCSC, not assembled; **ships with the JLCPCB order through LCSC's combined shipping** (PRICING.md). J4 at (146.19, 96.2) is placed for 50 mm (carrier README item 5); 60 mm is the spare in case the real path is longer. Changed 2026-11-29 from the 100 mm part (C2857545), which no longer matches J4's placement. ✅ **Checked 2026-11-30** against both drawings (local copies `FFC_JS05A-50P-050_C2857544.pdf`, `FPC-05F-50PH20_C2856813.pdf`): JS05A is type A ("in the same direction"), 0.3 mm thick; -4-8 = 4 mm exposed contacts, 8 mm stiffener. J4 wants FFC 0.30 ± 0.03 mm, contacts ≥ 3.00 mm, stiffener 6.00 mm: fits (the 2 mm longer stiffener just keeps the cable stiff 2 mm further from J4; allow for it in the S-bend). The 60 mm -3-4 spare has 3 mm contacts (the minimum) and a 4 mm stiffener, also inside the drawing | C2857544 / C18212931 | — | 290 / 895 (2026-11-29) | 0.1117 / 0.1316 (min 5) |

**Cable type and pin numbering.** Both connectors are bottom-contact and both sit on their board's back-facing side (carrier F.Cu faces the back shell; the main board's parts are on its back). So a cable that runs from one to the other **without flipping over** presents its contacts toward the board at both ends, and that needs a **type A** (same-side) cable.

With a type A cable and the two connectors' mouths facing each other (carrier J2's mouth points toward the keypad; J4's mouth would point toward the display), the connectors are rotated 180° relative to each other, so **carrier pin n lands on J4 pin 51 − n**. A straight cable keeps each conductor at the same position across its width, and the rotated connector numbers its pins from the opposite end.

Two ways to make that consistent; ⚠️ **pick one when J4 is placed:**
1. **Type A cable, and wire J4 mirrored**: J4 pin n carries the carrier signal of pin 51 − n (J4 pins 1–10 = GND, 50 = GND, 49 = LEDK, 48 = LEDK, 47 = LEDA, 46 = LEDA, …). The cable is already priced. *Recommended* if the route is a simple S-bend between the boards.
2. **Type B cable (opposite-side contacts), J4 numbered the same as the carrier**: only if the cable route **folds over once** (for example a 180° crease to run back under the carrier). The fold flips both the contact face and the left-right order, which cancels out.

Either way: **label J4's nets by signal name, not by pin number**, and check them against the carrier's FFC table before ordering.

## 10. Keypad

**Your choice (2026-11-27): reuse the original TI-81 silicone rubber mat** (carbon pills) over interleaved copper pads on the main board's front, like `neo81-v1`'s `softKey.pretty` footprints ("silicone button mesh").

| Ref | Value | Notes |
|---|---|---|
| SW11–SW105 (49, `SW<row><col>`) | `softKey` pad footprint (`hardware/libs/softKey.pretty/softkeyViaImage3`, `softkeyViaImageSmallPads` for the 4 small keys) | 10 × 5 matrix (KeyRow1–10 × KeyCol1–5, net names from `neo81-v1/keypad.kicad_sch`). Copper only: **Exclude from BOM + Exclude from position files**, *Allow soldermask bridges* (KICAD_CONVENTIONS rules 7 and 10). The footprints already carry `exclude_from_bom exclude_from_pos_files allow_soldermask_bridges` |
| SW101 | `softKey` pad | ON key (bottom-left key, as on the TI-81): **QON → GND**; PA0 (KEY_POWER, WKUP0) sees it through D2, active low. It sits at Row 10 / Col 1, so that matrix position is unused, as in `neo81-v1`: the TI-81's 50 keys need 50 pads (the first draft said 51) |

- **No series resistors and no ESD parts.** The carbon pills and the rubber mat sit between the finger and the copper. Every row/column pin is an MCU GPIO with on-chip ESD protection, and the matrix is scanned slowly (internal pull-ups on the sense lines). ⚠️ This assumes the mat fully covers the pads; if any pad is exposed at the case gap, add a 100 Ω series resistor per line (15 × Basic 0603, no fee).
- **Finish: ENIG is required.** Carbon pills on OSP-coated copper oxidise and become unreliable. On the 6-layer main board, ENIG costs **+$17.60** per order of 5 ($56.00 vs $38.40 OSP, `../PRICING.md`). Included in the cost below.
- **Pad positions and outline come from neo81-v1** (placed 2026-11-27), which traced the original TI-81 board: 5 columns 14 mm apart, rows 10 mm apart, arrow keys as a diamond at top right, outline 72.3 × 115.05 mm with the original notches and holes. A photo of the original board (`_reference/TI-81 Stuff/TI-81bPCB_Mapped.png`) agrees on the grid and the pad size (~6 mm). ✅ The phone photo hinted at a ~1 mm error in the top row and bottom margin; the user's 1:1 paper cut-out of neo81-v1 fit the case perfectly (2026-11-28), and this board's outline and pads are identical to neo81-v1, so that's settled.
- The ON pad (SW101) connects GND to **QON**, not straight to PA0; PA0 (KEY_POWER) sees it through D2 (block 2).

## 11. Board-level items (no BOM)

Mounting holes at the TI-81 screw positions (NPTH or plated to GND; exclude from BOM), test pads for +3V3, SYS, VBAT, GND, QON, and the BOOT0 short pad (block 1). Silkscreen: board name, `${REVISION}`, `${ISSUE_DATE}` (KICAD_CONVENTIONS rule 12).

**Bring-up test pads and unfitted headers (added 2026-11-28, `../REV1_SCOPE.md` "Changes after the freeze").** All copper only on the back (excluded from BOM and position files), drawn by `schgen/add_testpoints.py`, placed by `place/place_main.py`. Flat pads: nothing is fitted; solder pins or wires later if needed. The display-bus probe points are on the carrier instead: the pads of its cut links JP1–JP22 (`../display-carrier/README.md`, "Cut links").

| Ref | Net(s) | Pad | Why |
|---|---|---|---|
| TP6, TP7, TP16 | VBUS, PMID, +5V | D1.5 | USB input, charger input node (PMID), Pi boost output |
| TP8 | REGN | D1.5 | ~5 V = the BQ25895 is alive |
| TP9 | TS | D1.5 | Must sit inside the JEITA window (R2/R3 at 59.5 %, no NTC) or charging stops: the first thing to check if it won't charge |
| TP10, TP19 | SW_CHG, SW_3V3 | D1.0 | Switch nodes, scope only (frequency, ripple) |
| TP11 | STAT | D1.5 | Charge status |
| TP12–TP15, TP17 | I2C1_SCL, I2C1_SDA, CHG_INT, CHG_OTG, PI_EN | D1.0 | Logic analyzer for the charger driver |
| TP21, TP22 | CC1, CC2 (connector side) | D1.0 | The voltages that set IINLIM |
| TP23–TP28 | QSPI CLK, NCS, IO0–IO3 | D1.0 | Logic analyzer for the flash driver |
| TP29, TP30 | LEDK, BL_EN | D1.5 / D1.0 | Backlight sink headroom; pulse-count edges |
| TP31, TP32, TP33 | VCAP, VDDA, VBAT_SENSE | D1.5 | Core LDO (~1.2 V) running; analog supply after FB1; compare the ADC with a meter |
| TP18, TP20, TP34 | GND | D1.5 | Scope ground at the charger, buck and MCU |
| J6 | 1 +3V3, 2 SWDIO, 3 SWCLK, 4 NRST, 5 SWO, 6 U1_TX (PA9), 7 U1_RX (PA10), 8 GND | 1×8 2.54 mm SMD pads (`PinHeader_1x08_P2.54mm_Vertical_SMD_Pin1Left`) | SWD on ordinary jumper wires (no Tag-Connect cable needed) + a USART1 serial console. **Unfitted on the rev 1 order (user decision 2026-12-01): hand-solder a header when the firmware port needs SWD** ([`FIRST_FLASH.md`](FIRST_FLASH.md)). **Keep a UART adapter on J6 quiet while entering DFU**: the ROM bootloader also listens on USART1 and a 0x7F would capture it (IC_GUIDE §1) |
| J7 | 1 +3V3; 2–17 NC, NC, NC, PA7, NC, PA15, PB1, PB4, NC, NC (was PC1, now KeyRow7), NC, NC, PC11, PC12, PD2, NC; 18 GND (**2026-12-01:** PA4, PA5, PA6, PA8, PB15, PC2_C, PC3_C, PD3 disconnected, routing escalation 3, PIN_PLAN) | 2×9 2.54 mm SMD pads (`PinHeader_2x09_P2.54mm_Vertical_SMD`) | 7 of the spare MCU pins (the other 8 couldn't be routed to J7). PA8/MCO1 is no longer broken out, so the crystals are checked at their load caps instead. |

Not broken out on purpose: crystal pins (a probe shifts the frequency; use MCO1), USB D+/D− (a stub on the 90 Ω pair), keypad lines (the keypad pads are test points already).

---

## Cost (per board, 1–9 tier prices, read live 2026-11-28)

| Group | Parts | $ |
|---|---|---|
| STM32H743VGT6 | 1 | 11.7598 |
| W25Q128JVSIQ | 1 | 2.1604 |
| BQ25895RTWR | 1 | 1.7257 |
| TPS61023DRLR (Pi 5 V boost) | 1 | 0.2336 |
| Crystals (Y1, Y2) | 2 | 0.3923 |
| Connectors (USB-C, JST PH, FFC) | 3 | 0.6650 |
| RT8059, AW9364, TPD4E05U06 | 3 | 0.4468 |
| Inductors (L1, L2, L3) | 3 | 0.1676 |
| Passives, LED + D2 | 69 | ≈ 0.7804 |
| **Total** | **84** | **≈ 18.33** |

JLCPCB charges minimum quantities and attrition on cheap passives, so the real parts line for 2 boards will be a little over 2 × $18.33. All 32 part numbers then on the list were read live on 2026-11-28 (C23140, added 2026-11-29 for R28, wasn't); the STM32 went up $0.45 since 2026-11-27, everything else moved by under a cent.

**Unique Extended parts (11):** STM32H743VGT6, BQ25895RTWR, RT8059GJ5, AW9364DNR, TPD4E05U06DQAR, TYPE-C-31-M-12, S2B-PH-SM4-TB, FPC-05F-50PH20, TPS61023DRLR (U8, correction 11), FNR4030S1R0MT (L1 and L3), SMNR4020-2.2UH (L2) → **$33.77** per order. Everything else is Basic. The only further savings would come from Basic power inductors, and I found none in stock.

## Open decisions

Physical choices are yours; nothing below has been picked silently.

| # | Decision | Default in this draft |
|---|---|---|
| 1 | **LiPo cell size**: ~48 × 50 × 8 mm usable (photo estimate, 2026-11-27); ~70 × 48 × 8–9 mm once the old battery structure is Dremeled out | 804040-class, or 805060-class after the Dremel work, 2-wire with PCM, no NTC; ICHG 500 mA. Confirm the depth with a ruler before buying |
| 2 | **Thermistor** | **Decided 2026-11-27: no NTC**, 2-wire cell with PCM, ICHG ≤ 0.5 C. TS fixed by 68 k / 100 k (59.5 %, correction 15), so no temperature cut-off |
| 3 | **QON / true power-off** | **Decided 2026-11-27: ON key → QON** through D2 (block 2). Firmware can enter ship mode for "storage off"; hold ON ~3 s to wake (t_SHIPMODE 1.25–2.25 s) |
| 4 | **FFC cable type and J4 pin mapping** (block 9) | **Frozen at the default 2026-11-27:** Type A cable, J4 wired mirrored (pin n = carrier pin 51 − n since the 50-pin change, 2026-11-28) |
| 5 | **LSE accuracy** | **Decided 2026-11-27:** Basic C32346 with 10 pF caps, trimmed with RTC smooth calibration. **2026-12-01:** part swapped to C6554955 (FC-135R, Extended), same caps and plan (correction 15) |
| 6 | **HSE frequency**: 8 MHz 5032 (C115962) or 12 MHz 3225 (C9002), both Basic | **Frozen at the default 2026-11-27:** 8 MHz |
| 7 | **STAT LED** | **Decided 2026-11-27:** fitted, placed near the USB port |
| 8 | **AO3401A**: was Q1, the Pi 5 V switch (correction 6) | **Removed 2026-11-28** with the switch (correction 11: U8's shutdown disconnects) |
| 9 | **Key pad geometry** | **Done 2026-11-27:** copied from neo81-v1 (traced from the original board); confirm with the 1:1 print |
| 10 | **H743 USB DFU on PA11/PA12** (ST AN2606) | **Confirmed 2026-11-27** (AN2606 Rev 71, Table 145): DFU on PA11/PA12, HSI48 + CRS, no HSE or pull-up needed. Keep PB15 free of pull-downs (IC_GUIDE §1) |
| 11 | **C_stray ≈ 5 pF (HSE) and 3 pF (LSE)** assumed for the load-cap maths | Check on the first board by measuring frequency |
| 12 | **Pi Zero 2 W link** (block 4): UART only on a 1 × 6 pad row; whether rev 1 needs SPI or a shutdown-request line | UART only. The plug/unplug dip is gone since correction 11 (U8 boosts SYS) |
