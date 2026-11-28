# Main board BOM draft (STM32H743, rev 1)

**Status: draft, 2026-11-27.** This is the schematic-ready parts list for every part on the main board, grouped by circuit block. The KiCad schematic (`h7b0-board.kicad_sch`, 10 sheets) was drawn from this list on 2026-11-27: ERC 0, BOM export 66 fitted / 10 Extended, which matches the tables below. From now on, change the schematic first and keep this file in step. Stock and prices are **live JLCPCB figures from 2026-11-27** (qty-1 price, USD). Re-check before ordering (see `../PRICING.md`, "Refreshing this page").

Sources: datasheets in `_reference/datasheets/` (local only, never committed): `STM32H743VG.pdf` (ST DS12110 rev 7), `BQ25601Charger.pdf` (TI SLUSCK5A, downloaded 2026-11-27), `RT8059Buck.pdf` (DS8059-04), `RT4812Boost.pdf` (DS4812-09), `W25Q128JVSIQFlashMem.pdf`, `ER-TFT028A2-4_Datasheet.pdf`, `AW9364DNR_LEDDriver.pdf` (Awinic V2.3, downloaded 2026-11-27). Pins: [`PIN_PLAN.md`](PIN_PLAN.md). Conventions: [`../KICAD_CONVENTIONS.md`](../KICAD_CONVENTIONS.md).

Reference designators are provisional: KiCad annotation will renumber them. Legend: **B** = JLCPCB Basic (no feeder fee), **E** = Extended ($3.07 feeder fee per unique part per order). **DNP** = footprint only on rev 1. ⚠️ = assumption or open decision; all of them are collected in [Open decisions](#open-decisions) at the end.

## Summary

| | |
|---|---|
| Fitted parts per board | **66** (13 ICs/connectors/magnetics/crystals + 53 passives and LED) |
| DNP parts (RT4812 5 V boost) | 9 |
| Copper-only footprints (no BOM) | 50 key pads (49 matrix + ON), Tag-Connect TC2030-NL, mounting holes, test pads |
| Unique Extended parts (fitted) | **10** → $30.70 feeder fees per order |
| Parts cost per board (qty-1 prices) | **≈ $16.60** (STM32 alone is $11.31) |
| SMT joints per board | ≈ 337 |

## Corrections to earlier design notes

These came out of checking the old notes against the datasheets (per the "don't trust old design notes" rule). Each one changes the design, so the BOM below already includes the fix.

1. **VBAT must not come from the LiPo through a BAT54.** `docs/PCB_DESIGN.md` routed LiPo → BAT54 → VBAT. A charged cell (4.2 V) minus a Schottky drop at µA current (~0.1–0.2 V) gives ~4.0–4.1 V. That's above VBAT's **operating limit of 3.6 V** (DS12110 §3.5.1, "VBAT = 1.2 to 3.6 V") and at or above its **absolute maximum of 4.0 V** (Table 21). **Fix:** tie VBAT to +3V3 with a 100 nF cap. +3V3 is up whenever a battery is fitted (the RT8059 has no enable control), so the RTC still runs through soft power-off. It resets only when the battery is removed or the BQ25601 is put in ship mode, the same as before. The BAT54 (an Extended part) is no longer needed.
2. **The RT8059 divider 100 k / 22.1 k is out of spec.** The datasheet's typical-application note asks for R2 = 60–300 kΩ (2–10 µA through R2) and a feed-forward cap with R1 × C1 = 3–6 µs. 22.1 kΩ draws 27 µA. Also, 0.6 × (1 + 100/22.1) = **3.315 V, above the panel's 3.3 V VCI/VDDI limit** (carrier README). **Fix:** R1 = 330 kΩ, R2 = 75 kΩ, C1 = 10 pF (all Basic): VOUT = 0.6 × (1 + 330/75) = **3.24 V**, I_R2 = 8 µA, R1·C1 = 3.3 µs.
3. **SYS is not held at 3.5 V on battery.** `PCB_DESIGN.md` says SYS has a guaranteed 3.5 V minimum "while any power source is available". The BQ25601 regulates SYS ≥ VSYS_MIN **only while VBUS is present** (§9.4.1, Figure 9-7). On battery alone the BATFET is simply on (§9.3.2) and **SYS ≈ VBAT**, down to the depletion threshold (2.2–2.6 V). Consequences: the 3.3 V rail drops out once VBAT falls below about 3.35 V (RT8059 at 100 % duty, 0.28 Ω P-FET + 46 mΩ inductor at 300 mA ≈ 0.1 V), and the backlight driver needs headroom (block 8). The firmware's ~3.6 V low-battery threshold still sits above both.
4. **The BQ25601's default charge current is 2.048 A** (Table 9-2), and a watchdog expiry puts it back to that default ("all registers are reset to default values except IINDPM, VINDPM…", §9.3.5.1). PSEL high limits the *input* to 500 mA, which caps the charge current at ~0.6 A until firmware raises IINDPM. **Firmware rule:** after raising IINDPM, either keep kicking the watchdog or disable it (REG05 WATCHDOG = 00); otherwise a watchdog timeout charges a small cell at up to 2 A. Set ICHG to ≤ 0.5 C of the chosen cell first.
5. **PSEL must be pulled up to REGN, not +3V3.** If the battery is flat, +3V3 is off when USB is plugged in, so a pull-up to +3V3 would leave PSEL low, which means a **2.4 A** input limit on a 500 mA port. REGN comes up from VBUS itself (§9.3.3.1).
6. **AO3401A dropped.** `PRICING.md` listed an AO3401A P-FET, but no design note says what it was for. Nothing in this BOM needs it. ⚠️ If it was meant as battery reverse-polarity protection, say so and it goes back in.
7. **The AW9364 is a current *sink*, not a source** (found 2026-11-27 while drawing the schematic). Its datasheet's Figure 2 puts the LED anodes on VIN and each cathode into an LEDx pin, and the pin table says "LEDx: connect to the LED cathode". The first draft of block 8 tied LED1–4 to LEDA and LEDK to GND, which would never light the panel. **Fix:** LEDA (FFC 4, 5) → SYS, and LEDK (FFC 2, 3) → LED1–LED4 joined. The parts and the headroom are unchanged, and the carrier doesn't change.

---

## 1. MCU: STM32H743VGT6 (LQFP100)

LQFP100 supply pins (DS12110 Table 9, LQFP100 column; checked against Figure 5): **VDD ×5** (11, 27, 50, 75, 100), VSS ×5 (10, 26, 49, 74, 99), VDDA 21, VSSA 19, VREF+ 20, VBAT 6, VCAP ×2 (48, 73), NRST 14, BOOT0 94. VDDLDO and VDD33USB aren't bonded out on this package (VDDLDO is tied internally to VDD, Table 9 note 8; Figure 5 rev note shows VDD33USB → VDD).

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U1 | STM32H743VGT6 | LQFP-100 14×14 | — | MCU (PIN_PLAN) | C730183 | E | 268 | 11.3145 |
| C1–C5 | 100 nF X7R | 0402 | 16 V | One per VDD pin, under or next to the pin: "N × 100 nF" (Figure 15) | C1525 | B | 28.2 M | 0.0029 |
| C6 | 4.7 µF X5R | 0603 | 16 V | VDD bulk, "+ 1 × 4.7 µF" (Figure 15); also covers the internal VDDLDO | C19666 | B | 2.83 M | 0.0169 |
| C7, C8 | 2.2 µF X5R | 0603 | 16 V, ESR < 100 mΩ | VCAP pins 48, 73: CEXT = 2.2 µF ±20 %, ESR < 100 mΩ (Table 25). LDO only; no SMPS on this part | C23630 | B | 3.14 M | 0.0080 |
| FB1 | 100 Ω @ 100 MHz, 800 mA | 0805 | — | +3V3 → VDDA filter (common practice; DS12110 doesn't require it) | C1015 | B | 2.45 M | 0.0248 |
| C9 | 1 µF X5R | 0603 | 50 V | VDDA + VREF+ (pins 21, 20 joined): "1 µF // 100 nF" (Figure 43, VREF+ connected to VDDA) | C15849 | B | 16.9 M | 0.0136 |
| C10, C11 | 100 nF X7R | 0402 | 16 V | One at VDDA pin 21, one at VREF+ pin 20 (Figure 43) | C1525 | B | — | 0.0029 |
| C12 | 100 nF X7R | 0402 | 16 V | VBAT pin 6, **tied to +3V3** (correction 1) | C1525 | B | — | 0.0029 |
| C13 | 100 nF X7R | 0603 | 50 V | NRST to GND. Internal pull-up only; no external resistor | C14663 | B | 44.4 M | 0.0048 |
| R1 | 10 kΩ 1 % | 0603 | — | BOOT0 pull-down: boot from flash. ROM DFU is reached by software jump or by shorting a pad to +3V3 | C25804 | B | 39.2 M | 0.0017 |
| Y1 | 8 MHz, CL 20 pF, ESR 80 Ω, ±10 ppm | SMD5032-2P (5.0 × 3.2) | −40…85 °C | HSE. YXC X50328MSB2GI | C115962 | B | 508 k | 0.2426 |
| C14, C15 | 30 pF C0G | 0603 | 50 V | Y1 load caps (calculation below) | C1658 | B | 510 k | 0.0049 |
| Y2 | 32.768 kHz, CL 12.5 pF, ESR 70 kΩ | SMD3215-2P | −40…85 °C | LSE (RTC). Seiko Epson Q13FC13500004 | C32346 | B | 224 k | 0.1493 |
| C16, C17 | 10 pF C0G | 0603 | 50 V | Y2 load caps (calculation below) ⚠️ | C1634 | B | 1.60 M | 0.0099 |
| J1 | Tag-Connect TC2030-NL | footprint only | — | SWD + SWO (your choice, 2026-11-27). KiCad `Connector:Tag-Connect_TC2030-IDC-NL_2x03_P1.27mm_Vertical`. Pin 1 +3V3, 2 SWDIO (PA13), 3 NRST, 4 SWCLK (PA14), 5 GND, 6 SWO (PB3). Exclude from BOM | — | — | — | — |

**HSE (Y1) load caps.** C1 = C2 = 2 × (CL − C_stray) = 2 × (20 − 5) = **30 pF**, with C_stray ≈ 5 pF (pins plus traces, ⚠️ assumed). Oscillator margin (ST AN2867 method): gm_crit = 4 × ESR × (2πf)² × (C0 + CL)² = 4 × 80 × (2π × 8 MHz)² × (3 pF + 20 pF)² ≈ **0.43 mA/V**, below the H7's Gmcritmax of **1.5 mA/V** (DS12110 HSE table). ✅
*Why 8 MHz in a 5032 package:* it's the only in-stock **Basic** 8 MHz SMD crystal I found (the 3225 8 MHz parts are Extended or thin on stock; HC-49S-SMD C12674 is Basic but ~4 mm tall). If board space is tight, the Basic **12 MHz** 3225 crystal **C9002** (CL 20 pF, $0.09, 495 k in stock) works just as well with the same 30 pF caps: H7 HSE accepts 4–48 MHz, and USB uses HSI48 + CRS, not the HSE. Either way, the firmware clock tree is new for the H7.

**LSE (Y2) load caps.** With 2 × (12.5 − 3) = 19 pF caps the crystal would see its rated 12.5 pF, but **then gm_crit = 2.16 µA/V**, which needs LSEDRV = High (Gmcritmax 2.7 µA/V, DS12110 LSE table) and leaves almost no margin. No 15/18/20 pF C0G cap is Basic either. So: **10 pF caps (Basic, already used for the RT8059 feed-forward)** → effective CL ≈ 5 + 3 = 8 pF → gm_crit ≈ 0.96 µA/V, which is fine at **Medium-high drive (1.7 µA/V)**. The cost is that the crystal runs ~40–50 ppm fast (~4 s/day), which the RTC's smooth calibration (±487 ppm) can trim out. The project has no timekeeping feature (`PCB_DESIGN.md`), so this is the cheap choice. ⚠️ If you want an accurate clock without calibration: use a **7 pF crystal, SC-32S C97604** (Extended, $0.18, 111 k in stock) with the same 10 pF caps. That's an exact load match, for +$3.07 per order.

## 2. BQ25601 charger and power path

Reference: TI SLUSCK5A Figure 10-1 (Power Path Management Application) and Table 7-1 (pin functions). I²C address 0x6B.

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U2 | BQ25601RTWR | WQFN-24 4×4, EP | — | Charger + NVDC power path. EP to solid GND with vias (Table 7-1 "Thermal Pad") | C468236 | E | 5,398 | 1.2226 |
| C18 | 1 µF X5R | 0603 | **50 V** | VBUS (pin 24) to GND close to the IC (Table 7-1). VAC (pin 1) tied to VBUS. This is also the only capacitance at the USB-C VBUS pin (see block 6) | C15849 | B | — | 0.0136 |
| C19 | 10 µF X5R | 0805 | **25 V** | PMID (pin 23) to GND (Table 7-1). 25 V because PMID sees VBUS; §10.2.2.2 prefers ≥ 25 V parts on the input side | C15850 | B | 9.30 M | 0.0305 |
| C20 | 4.7 µF X5R | 0603 | 16 V (≥ 10 V required) | REGN (pin 22) to GND, close to the IC (Table 7-1: "4.7-µF (10-V rating)") | C19666 | B | — | 0.0169 |
| C21 | 47 nF X7R | 0603 | 50 V | BTST (21) to SW (19/20) bootstrap (Table 7-1: 0.047 µF) | C1622 | B | 1.45 M | 0.0056 |
| L1 | 1 µH, 18 mΩ, Irms 4.7 A / Isat 5.7 A | 4×4×3 mm, shielded | — | Buck inductor: 1 µH per Figure 10-1. **Sizing check** (§10.2.2.1): I_SAT ≥ ICHG + ½ I_RIPPLE. Ripple at VBUS 5 V, VBAT 3.7 V (D = 0.74): 5 × 0.74 × 0.26 / (1.5 MHz × 1 µH) = 0.64 A. Worst case is the **2.048 A default ICHG** (correction 4): 2.05 + 0.32 = 2.37 A, well under 4.7 A. ✅ cjiang FNR4030S1R0MT | C167865 | E | 6,990 | 0.0571 |
| C22, C23 | 10 µF X5R | 0603 | 10 V | SYS (pins 15/16): "Connect a 20 µF capacitor close to the SYS pin" (Table 7-1). The loop is "optimized for ≤ 20 µF" (§10.2.2.3), so the RT8059 input cap (C26, 4.7 µF) and the AW9364 cap (1 µF) are counted against this; with DC-bias derating at ~4 V the effective total is ~17 µF ⚠️ | C19702 | B | 10.3 M | 0.0111 |
| C24 | 10 µF X5R | 0603 | 10 V | BAT (pins 13/14): "Connect a 10 µF close to the BAT pin" (Table 7-1) | C19702 | B | — | 0.0111 |
| R2, R3 | 10 kΩ 1 % | 0603 | — | TS: **no thermistor**, so 10 k REGN→TS and 10 k TS→GND as Table 7-1 says for "TS pin is not used". This disables JEITA temperature protection ⚠️ (see open decision on the battery). With a 3-wire 103AT cell, change to RT1 = 5.23 k / RT2 = 30.9 k (§9.3.7.5; Figure 10-1 shows 30.1 k) and put the NTC across RT2 | C25804 | B | — | 0.0017 |
| R4 | 10 kΩ 1 % | 0603 | — | **PSEL (pin 2) pull-up to REGN** → 500 mA default input limit (Table 7-1; correction 5). Firmware raises IINDPM after reading CC | C25804 | B | — | 0.0017 |
| R5 | 1 kΩ 1 % | 0603 | — | STAT LED current limit from +3V3: (3.3 − 2.0) / 1 k ≈ 1.3 mA. Table 7-1 says to drive an LED from STAT through a resistor. STAT is low while charging, blinks at 1 Hz on a fault | C21190 | B | 36.4 M | 0.0015 |
| D1 | Red LED 615–630 nm | 0603 | 20 mA | Charge indicator. ⚠️ It must be visible through the case (or a light pipe); if not, it's still useful for bring-up | C2286 | B | 8.44 M | 0.0077 |
| R6 | 10 kΩ 1 % | 0603 | — | INT (pin 7) open-drain pull-up to +3V3 (Table 7-1) → PB5 (EXTI5) | C25804 | B | — | 0.0017 |
| R7 | 10 kΩ 1 % | 0603 | — | PG (pin 3) open-drain pull-up to +3V3 (Table 7-1) → **PB7 (new pin, LQFP100 pin 93)**. Gives firmware "USB power present" for the OTG_FS session logic, since PA9 (VBUS sense) is the debug UART | C25804 | B | — | 0.0017 |
| R8, R9 | 10 kΩ 1 % | 0603 | — | SCL (pin 5) → PB8, SDA (pin 6) → PB9, pull-ups to +3V3 (Table 7-1) | C25804 | B | — | 0.0017 |
| — | — | — | — | **CE (pin 9) tied straight to GND**: charging always enabled (Table 7-1 "driven low… enabled"); firmware can still stop charging with CHG_CONFIG over I²C | — | — | — | — |
| — | — | — | — | **QON (pin 12)**: internal 200 kΩ pull-up; bring out to a test pad, otherwise unconnected ⚠️ (open decision) | — | — | — | — |
| — | — | — | — | **NC (pins 8, 10)**: leave floating (Table 7-1) | — | — | — | — |

**Settings for the firmware charger driver** (no driver exists yet):
- VSYS_MIN: keep the **3.5 V default** (REG01[3:1]).
- VREG (charge voltage): 4.208 V default; fine for a standard LiPo.
- ICHG: set to ≤ 0.5 C of the cell **before** raising IINDPM (default 2.048 A; correction 4). For a 1000 mAh cell: 500 mA.
- IINDPM: read CC1/CC2 (block 6), then Default USB → leave 500 mA; 1.5 A advertisement → 1.5 A; 3 A advertisement → 2.4 A max.
- Watchdog: disable (REG05 WATCHDOG = 00) or kick it within the 40 s default (REG05 WATCHDOG = 01); otherwise every register except IINDPM/VINDPM returns to default.
- Ship mode (BATFET_DIS) gives a true "off" with only the cell's self-discharge, but **getting out of it needs QON low or USB plugged in**. See the QON open decision.

## 3. RT8059 3.3 V buck (SYS → +3V3)

Reference: Richtek DS8059-04, Typical Application Circuit (page 2) and Applications Information.

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U3 | RT8059GJ5 | TSOT-23-5 | VIN 2.8–5.5 V, 1 A | 3.3 V buck, 1.5 MHz, 100 % max duty | C20542 | E | 39,162 | 0.1702 |
| C26 | 4.7 µF X5R | 0603 | 16 V | CIN = 4.7 µF (typical application). Counts toward the BQ25601's ≤ 20 µF SYS budget | C19666 | B | — | 0.0169 |
| L2 | 2.2 µH, 46 mΩ, 3.4 A | 4×4×2 mm, shielded | — | L = 2.2 µH (typical application). **Check:** ripple ΔI_L = (VOUT / (f × L)) × (1 − VOUT/VIN). Worst case VIN = 4.4 V (SYS while charging): (3.24 / (1.5 MHz × 2.2 µH)) × (1 − 3.24/4.4) = 0.26 A, i.e. 0.4 × I_MAX at 0.65 A, the datasheet's starting point. Peak current at a 0.5 A load is 0.63 A, far under 3.4 A. Low DCR matters here because it eats dropout headroom on a low battery (correction 3). SXN SMNR4020-2.2UH | C135262 | E | 117,674 | 0.0533 |
| C27, C28 | 10 µF X5R | 0603 | 10 V | COUT = 10 µF (typical application). Two in parallel, because a 10 V 0603 part keeps only ~60 % of its capacitance at 3.3 V | C19702 | B | — | 0.0111 |
| R10 | 330 kΩ 1 % | 0603 | — | FB upper (R1). VOUT = 0.6 × (1 + R1/R2) = **3.24 V** (correction 2) | C23137 | B | 691 k | 0.0017 |
| R11 | 75 kΩ 1 % | 0603 | — | FB lower (R2): within the 60–300 kΩ range; I_R2 = 0.6 / 75 k = 8 µA (2–10 µA range) | C23242 | B | 577 k | 0.0021 |
| C29 | 10 pF C0G | 0603 | 50 V | Feed-forward across R1 (C1 in the datasheet): R1 × C1 = 330 k × 10 pF = 3.3 µs, inside 3–6 µs | C1634 | B | — | 0.0099 |
| — | — | — | — | **EN tied to VIN (SYS)**: always on. EN must not float (pin table) | — | — | — | — |

Load estimate on +3V3 (⚠️ not measured): STM32H743 at 480 MHz ~150–250 mA, panel logic ~10 mA, W25Q up to 25 mA → ≤ 0.3 A, well inside the 1 A rating. The backlight runs from SYS, not +3V3.

## 4. RT4812 5 V boost (all DNP on rev 1)

For the Pi Zero 2 W revision. Reference: Richtek DS4812-09, Typical Application Circuit (page 7), Inductor Selection, Table 2. **Feeder fees don't apply to DNP parts**, so these cost nothing on rev 1.

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U4 | RT4812GJ8F | TSOT-23-8 (FC) | 2.1 A out (ILIM high) | 5 V boost from SYS. DNP | C250395 | E | 2,217 | 1.1472 |
| C30 | 22 µF X5R | 0805 | 25 V | CIN ≥ 22 µF, 16 V rated (Input Capacitor Selection). DNP | C45783 | B | 4.36 M | 0.0915 |
| C31 | 1 µF X5R | 0603 | 50 V | ≥ 1 µF right at VIN/GND (same section). DNP | C15849 | B | — | 0.0136 |
| L3 | 1.5 µH, Isat 5 A | 5.8 × 5.2 mm, **unshielded** | — | "Recommended nominal inductance 1.5 µH… saturation current ≥ 5000 mA" (Inductor Selection). SXN SM5845-1R5MT. ⚠️ Unshielded, and stock is only 672; pick a shielded ≥ 5 A part when rev 2 is designed. DNP | C54071 | E | 672 | 0.0512 |
| C32, C33 | 22 µF X5R | 0805 | 25 V | COUT ≥ 22 µF × 2 (Output Capacitor Selection). DNP | C45783 | B | — | 0.0915 |
| R12 | 470 kΩ 1 % | 0603 | — | FB upper. VOUT = 0.5 × (1 + 470/51) = **5.11 V** (VFB = 0.5 V). The datasheet example uses 909 k / 100 k, but 909 k has only 3 in stock and is Extended. DNP | C23178 | B | 819 k | 0.0023 |
| R13 | 51 kΩ 1 % | 0603 | — | FB lower. DNP | C23196 | B | 2.28 M | 0.0016 |
| R14 | 100 kΩ 1 % | 0603 | — | EN pull-down (EN "must not be floating"); a GPIO drives it high on rev 2. ILIM tied to VIN = 2.1 A, or to GND = 1 A; decide on rev 2. DNP | C25803 | B | 11.8 M | 0.0026 |
| C34 | — | 0603 | — | Optional feed-forward C3 across R12 (shown in the datasheet's simplified circuit, value not given there). Footprint only, DNP | — | — | — | — |

## 5. W25Q128JVSIQ QUADSPI flash (user data)

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| U5 | W25Q128JVSIQ | SOIC-8 208 mil | 2.7–3.6 V | User data only (PCB_DESIGN.md) | C97521 | **B** | 63,061 | 2.1584 |
| C35 | 100 nF X7R | 0603 | 50 V | VCC decoupling | C14663 | B | — | 0.0048 |
| R15 | 10 kΩ 1 % | 0603 | — | /CS pull-up to +3V3: keeps the flash deselected while the STM32 is in reset and PB6 floats ("If needed a pull-up resister on the /CS pin can be used", W25Q datasheet §4.1) | C25804 | B | — | 0.0017 |

**No pull-ups on IO2 (/WP) and IO3 (/HOLD).** On the **-IQ** ordering code, the QE bit is **factory-set to 1** ("factory fixed default for part numbers with ordering options IQ/IN & JQ", Status Register-2 section). With QE = 1, /WP and /HOLD stop working as control pins and become IO2/IO3, so a floating line at reset can't trigger a hold or write-protect.

## 6. USB-C (TYPE-C-31-M-12)

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| J2 | TYPE-C-31-M-12 (Korean Hroparts) | 16-pin SMD + 4 shell tabs | 5 A, 20 V | USB 2.0 receptacle. Symbol `libs/JP-USB-C.kicad_sym`, EasyEDA footprint (PARTS_VERIFICATION.md). Shell to GND | C165948 | E | 393,818 | 0.1872 |
| R16, R17 | 5.1 kΩ 1 % | 0603 | — | Rd pull-downs on CC1, CC2 (USB Type-C spec, sink role). **Without them a USB-C charger never turns VBUS on** (PARTS_VERIFICATION.md) | C23186 | B | 17.3 M | 0.0015 |
| R18, R19 | 10 kΩ 1 % | 0603 | — | Series resistors CC1 → **PC4** (pin 32, ADC12_INP4), CC2 → **PC5** (pin 33, ADC12_INP8; pin numbers corrected 2026-11-27 against DS12110 Table 9). Both pins are **TT_a** (3.6 V-tolerant, not 5 V-tolerant). CC sits at ≤ 2.04 V across Rd, but with a flat battery the MCU is unpowered while VBUS is live: 10 k keeps the CC level correct and the injection current tiny | C25804 | B | — | 0.0017 |
| C38, C39 | 100 nF X7R | 0603 | 50 V | Hold caps at PC4 and PC5 (after the 10 k). **Needed:** the ADC's maximum source impedance is 1150 Ω at 12 bits (DS12110 Table 184, R_AIN), so a 10 k source only reads correctly from a charged cap. τ = 1 ms; sample CC no faster than every ~10 ms. *Added 2026-11-27 (missed in the first draft).* | C14663 | B | — | 0.0048 |
| U6 | TPD4E05U06DQAR | USON-10 2.5 × 1.0 | 5.5 V VRWM, 0.5 pF | ESD on **D+, D−, CC1, CC2**, at the connector (PARTS_VERIFICATION.md §"Charger USB detection", item 4). Flow-through routing; NC pins 6, 7, 9, 10 | C138714 | E | 33,943 | 0.0843 |
| — | — | — | — | **D+ / D− → PA12 / PA11** directly (OTG_FS internal PHY, no series resistors). VDD33USB is VDD on LQFP100, so firmware sets PWR_CR3 USB33DEN | — | — | — | — |

**CC reading** (firmware): voltage on Rd, from the Type-C spec: < 0.66 V = Default USB (500 mA / 900 mA), 0.66–1.23 V = 1.5 A, > 1.23 V = 3.0 A. Read whichever CC line isn't ~0 V.

**VBUS bulk cap.** No separate bulk cap at the connector. The USB spec limits a device to **10 µF** across VBUS at attach. C18 (1 µF) sits directly on VBUS; C19 (10 µF) is on PMID, **behind the BQ25601's reverse-blocking FET**, which only turns on after the source qualifies (§9.3.3.2). So the cable sees 1 µF at attach. ⚠️ No TVS on VBUS: the BQ25601's VBUS is rated to 22 V absolute max, so a 5 V-only sink doesn't need one.

## 7. Battery

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| J3 | JST S2B-PH-SM4-TB(LF)(SN) | 2-pin 2.0 mm, side entry SMD | 2 A | LiPo connector. Footprint `Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal` (PARTS_VERIFICATION.md). ⚠️ **Check the polarity of the cell you buy**: hobby LiPos with JST PH plugs come wired both ways | C295747 | E | 12,076 | 0.2038 |
| R20 | 100 kΩ 1 % | 0603 | — | Battery divider top (PCB_DESIGN.md "Battery Monitoring") | C25803 | B | — | 0.0026 |
| R21 | 82 kΩ 1 % | 0603 | — | Divider bottom → **PC0** (ADC123_INP10). 4.2 V × 82 / 182 = **1.89 V**, below VDDA ✅ | C23254 | B | 814 k | 0.0027 |
| C36 | 100 nF X7R | 0603 | 50 V | ADC filter at PC0. Also the charge reservoir for the ADC: the divider's 45 kΩ source is far above the 1150 Ω R_AIN limit (DS12110 Table 184), so the reading is only right from this cap. τ = 4.5 ms; sample no faster than every ~50 ms | C14663 | B | — | 0.0048 |

⚠️ **The divider draws 23 µA all the time** (4.2 V / 182 kΩ): ~0.55 mAh/day, so ~5 years to drain a 1000 mAh cell by itself. It's acceptable, but it's the biggest Stop-mode load after the MCU. If it matters later, put the bottom resistor through a GPIO-switched N-FET.

**LiPo size: still open (you'll measure the old 4×AAA compartment).** The BOM assumes a **2-wire cell with a built-in protection circuit (PCM)** and no NTC. Candidate cell sizes to check against your measurement (⚠️ capacities are typical listings, not checked):

| Cell code | Size (T × W × L, mm) | Typical capacity | ICHG at 0.5 C |
|---|---|---|---|
| 802540 | 8 × 25 × 40 | ~800 mAh | 400 mA |
| 103040 | 10 × 30 × 40 | ~1000–1200 mAh | 500 mA |
| 603450 | 6 × 34 × 50 | ~1000–1100 mAh | 500 mA |
| 104050 | 10 × 40 × 50 | ~2000 mAh | 1000 mA |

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
| U7 | AW9364DNR | DFN-8 2×2 EP | VIN 2.8–5.5 V, 4 × 20 mA | Backlight driver. VIN from SYS. LED1–LED4 joined ← **LEDK** (FFC 2, 3), the panel's common cathode (correction 7). EN (internal 150 kΩ pull-down) ← **PD12** as GPIO. PGND/AGND/EP → GND | C401007 | E | 6,913 | 0.1918 |
| C37 | 1 µF X5R | 0603 | 50 V | VIN cap, 1 µF (AW9364 Figure 2) | C15849 | B | — | 0.0136 |
| — | — | — | — | **LEDA (FFC 4, 5) → SYS** on the main board, the same supply as VIN, so headroom = SYS − Vf (correction 7) | — | — | — | — |

⚠️ **Firmware:** the backlight is no longer driven by TIM4_CH1 PWM. To set brightness level n (1–16), hold EN low for longer than the shutdown delay, then send n rising edges (high and low times 0.5–500 µs) and leave EN high. Update PIN_PLAN (done in this change).

## 9. Display FFC connector

| Ref | Value | Package | Rating | Why (source) | LCSC | Type | Stock | $ qty 1 |
|---|---|---|---|---|---|---|---|---|
| J4 | XUNPU FPC-05F-40PH20, 40-pin 0.5 mm, flip-top, **bottom contact** | SMD right angle, 2.0 mm high | 0.5 A/pin, 50 V | Same part as carrier J2. Footprint `../libs/EasyEDA.pretty/FPC-SMD_40P-P0.50_FPC-05F-40PH20` (already imported) | C2856812 | E | 14,364 | 0.2147 |
| (cable) | Kinghelm KH-FFC-A0.5-40P-100MM, **type A** (same-side contacts), 100 mm | — | — | Bought from LCSC, not assembled. C2859463 (`../PRICING.md`) ⚠️ length not final | — | — | — | — |

**Cable type and pin numbering.** Both connectors are bottom-contact and both sit on their board's back-facing side (carrier F.Cu faces the back shell; the main board's parts are on its back). So a cable that runs from one to the other **without flipping over** presents its contacts toward the board at both ends, and that needs a **type A** (same-side) cable.

With a type A cable and the two connectors' mouths facing each other (carrier J2's mouth points toward the keypad; J4's mouth would point toward the display), the connectors are rotated 180° relative to each other, so **carrier pin n lands on J4 pin 41 − n**. A straight cable keeps each conductor at the same position across its width, and the rotated connector numbers its pins from the opposite end.

Two ways to make that consistent; ⚠️ **pick one when J4 is placed:**
1. **Type A cable, and wire J4 mirrored**: J4 pin n carries the carrier signal of pin 41 − n (J4 pin 40 = GND, 39 = LEDK, 38 = LEDK, 37 = LEDA, 36 = LEDA, …). The cable is already priced. *Recommended* if the route is a simple S-bend between the boards.
2. **Type B cable (opposite-side contacts), J4 numbered the same as the carrier**: only if the cable route **folds over once** (for example a 180° crease to run back under the carrier). The fold flips both the contact face and the left-right order, which cancels out.

Either way: **label J4's nets by signal name, not by pin number**, and check them against the carrier's FFC table before ordering.

## 10. Keypad

**Your choice (2026-11-27): reuse the original TI-81 silicone rubber mat** (carbon pills) over interleaved copper pads on the main board's front, like `neo81-v1`'s `softKey.pretty` footprints ("silicone button mesh").

| Ref | Value | Notes |
|---|---|---|
| SW11–SW105 (49, `SW<row><col>`) | `softKey` pad footprint (`hardware/libs/softKey.pretty/neo81softkey*.kicad_mod`) | 10 × 5 matrix (KeyRow1–10 × KeyCol1–5, net names from `neo81-v1/keypad.kicad_sch`). Copper only: **Exclude from BOM + Exclude from position files**, *Allow soldermask bridges* (KICAD_CONVENTIONS rules 7 and 10). The footprints already carry `exclude_from_bom exclude_from_pos_files allow_soldermask_bridges` |
| SW101 | `softKey` pad | KEY_POWER (ON key) → GND; PA0 (WKUP0), active low. It sits at Row 10 / Col 1, so that matrix position is unused, as in `neo81-v1`: the TI-81's 50 keys need 50 pads (the first draft said 51) |

- **No series resistors and no ESD parts.** The carbon pills and the rubber mat sit between the finger and the copper. Every row/column pin is an MCU GPIO with on-chip ESD protection, and the matrix is scanned slowly (internal pull-ups on the sense lines). ⚠️ This assumes the mat fully covers the pads; if any pad is exposed at the case gap, add a 100 Ω series resistor per line (15 × Basic 0603, no fee).
- **Finish: ENIG is required.** Carbon pills on OSP-coated copper oxidise and become unreliable. On the 6-layer main board, ENIG costs **+$17.60** per order of 5 ($56.00 vs $38.40 OSP, `../PRICING.md`). Included in the cost below.
- ⚠️ **The pad positions and sizes must match the real TI-81 mat.** Measure the pill diameters and the key pitch from the mat (or the original TI-81 board) before placing the footprints; the 115 × 72.3 mm outline is the TI-81's.
- KEY_POWER has no direct path to the charger: see the QON open decision.

## 11. Board-level items (no BOM)

Mounting holes at the TI-81 screw positions (NPTH or plated to GND; exclude from BOM), test pads for +3V3, SYS, VBAT, GND, QON, and the BOOT0 short pad (block 1). Silkscreen: board name, `${REVISION}`, `${ISSUE_DATE}` (KICAD_CONVENTIONS rule 12).

---

## Cost (per board, qty-1 prices, 2026-11-27)

| Group | Parts | $ |
|---|---|---|
| STM32H743VGT6 | 1 | 11.3145 |
| W25Q128JVSIQ | 1 | 2.1584 |
| BQ25601RTWR | 1 | 1.2226 |
| Crystals (Y1, Y2) | 2 | 0.3919 |
| Connectors (USB-C, JST PH, FFC) | 3 | 0.6057 |
| RT8059, AW9364, TPD4E05U06 | 3 | 0.4463 |
| Inductors (L1, L2) | 2 | 0.1104 |
| Passives + LED | 53 | 0.3506 |
| **Total** | **66** | **≈ 16.60** |

JLCPCB charges minimum quantities and attrition on cheap passives, so the real parts line for 2 boards will be a little over 2 × $16.60.

**Unique Extended parts (10):** STM32H743VGT6, BQ25601RTWR, RT8059GJ5, AW9364DNR, TPD4E05U06DQAR, TYPE-C-31-M-12, S2B-PH-SM4-TB, FPC-05F-40PH20, FNR4030S1R0MT (L1), SMNR4020-2.2UH (L2) → **$30.70** per order. Everything else is Basic. The only further savings would come from Basic power inductors, and I found none in stock.

## Open decisions

Physical choices are yours; nothing below has been picked silently.

| # | Decision | Default in this draft |
|---|---|---|
| 1 | **LiPo cell size** (measure the old battery compartment) | 2-wire cell with PCM, no NTC; ICHG set in firmware to 0.5 C |
| 2 | **Thermistor**: with no NTC, the BQ25601 can't stop charging a hot cell (TS fixed by 10 k / 10 k) | No NTC. A 3-wire 103AT cell needs a 3-pin connector and RT1/RT2 = 5.23 k / 30.9 k |
| 3 | **QON / true power-off**: should the ON key also reach the BQ25601's QON (through a diode, so PA0 and QON don't back-feed each other)? That allows ship mode (charger draws 17 µA typ / 33 µA max with the BATFET off, BQ25601 §8.5, vs 58 µA typ / 85 µA max normally) with ON to wake. Without it, leaving ship mode needs USB plugged in | QON to a test pad only; no ship mode in firmware |
| 4 | **FFC cable type and J4 pin mapping** (block 9) | Type A cable, J4 wired mirrored (pin n = carrier pin 41 − n) |
| 5 | **LSE accuracy**: Basic 12.5 pF crystal running ~45 ppm fast (trim in firmware), or the 7 pF SC-32S (C97604) for +$3.07 | Basic C32346 with 10 pF caps |
| 6 | **HSE frequency**: 8 MHz 5032 (C115962) or 12 MHz 3225 (C9002), both Basic | 8 MHz |
| 7 | **STAT LED visibility** through the case | Fitted, position unspecified |
| 8 | **AO3401A**: dropped, purpose unknown (correction 6) | Not fitted |
| 9 | **Key pad geometry** vs the real TI-81 mat | Not yet measured |
| 10 | **H743 USB DFU on PA11/PA12** (ST AN2606) | Still to confirm before layout; not downloaded |
| 11 | **C_stray ≈ 5 pF (HSE) and 3 pF (LSE)** assumed for the load-cap maths | Check on the first board by measuring frequency |
