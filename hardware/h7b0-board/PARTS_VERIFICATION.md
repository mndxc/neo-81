# Main board: parts verification

> Started when the board used the STM32H7B0 (it changed to the STM32H743 on 2026-11-27). Parts marked **Superseded** were checked and then replaced; the rest are on the rev 1 board.

**Checked 2026-11-27.** Each part's symbol, pinout, and footprint in the datasheets.md library (workspace "Personal") were compared with the manufacturer's original PDF. The service's own extracted text was not used. The STM32 was checked by script: all 100 LQFP100 pins against ST's Table 7. The tool notes and raw coverage results are in `~/Projects/Reference/KiCad-Tools/datasheets-md/`.

## Library parts

| Part | Pinout vs datasheet | Footprint | Verdict |
|---|---|---|---|
| STM32H7B0VBT6 | ✅ 100/100 (KiCad's own `STM32H7B0VBTx` symbol) | ✅ LQFP-100 14×14 P0.5 | **Superseded** by the STM32H743VGT6 (2026-11-27) |
| W25Q128JVSIQ | ✅ 8/8, active-low /CS /WP /HOLD marked | ✅ SOIC-8 5.3×5.3 (208-mil) | Use |
| RT8059GJ5 | ✅ EN, GND, LX, VIN, FB | ✅ TSOT-23-5 | Use (generated box symbol) |
| RT4812GJ8F | ✅ 8/8 | ✅ TSOT-23-8 (Richtek land pattern: P 0.65, pad 1.0×0.45) | **Superseded**: removed with the BQ25895's boost (2026-11-27) |
| RT9471GQW | ✅ 25/25 (plain RT9471) | ⚠️ generated from the outline drawing; the land pattern was not read | **Superseded** by the BQ25895 (2026-11-27). Was: use the symbol, swap the footprint for KiCad `QFN-24-1EP_4x4mm_P0.5mm_EP2.6x2.6mm` (Richtek Option 2) |
| TPD4E05U06DQAR | ✅ 10/10 | ✅ USON-10 2.5×1.0 | Use. TI makes this part only in USON-10 (DQA). NC pins 6, 7, 9 and 10 are for optional straight-through routing |
| AO3401A | ✅ G/S/D = 1/2/3 | ✅ SOT-23 | **Superseded** 2026-11-28 (the Pi switch gave way to the TPS61023 boost, BOM correction 11) |
| BAT54WS-7-F | ✅ 1 = K, 2 = A | ✅ SOD-323 | **Superseded**: VBAT now comes from +3V3 (BOM correction 1) |
| JST S2B-PH-SM4-TB | pins OK | ❌ none | Use KiCad `Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal` |
| TYPE-C-31-M-12 | numbered 1–16, not A1–B12, no shield | ❌ none | Don't use. Use `libs/JP-USB-C.kicad_sym` with the EasyEDA footprint |

**This table is the first check (2026-11-27), kept for history.** Rows marked superseded are no longer on the board; the parts actually used, and their footprints, are in the next two sections.

Not in the library: the ER-TFT028A2-4 display and IP5310 (neither is on DigiKey), and AMS1117-3.3, for which only UTD's SOT-89 version is listed. Passives use KiCad's built-in symbols.

Nothing is marked "reviewed" in datasheets.md yet.

**Library synced to the rev 1 BOM (2026-11-27):** removed the STM32H7B0VBT6, RT9471GQW and RT4812GJ8F (superseded); added the STM32H743VGT6, BQ25895RTWR and 2N7002 (JCET, = LCSC C8545) from the public catalogue; uploaded the AW9364DNR, SMNR4020-2.2UH and FNR4030S1R0MT PDFs (private). Copies of the two inductor PDFs are in `_reference/datasheets/`. Still not in the library: the ER-TFT028A2-4 panel, the XUNPU FPC connectors and the passives.

## Footprints used in the schematic (2026-11-27)

| Part | Footprint | Check |
|---|---|---|
| BQ25895RTWR (U2 since 2026-11-27) | Same KiCad RTW footprint | ✅ The BQ25895 datasheet's RTW drawing (SLUSC88, "Bottom View Exposed Thermal Pad Dimensions", p. 64) gives the same 2.70 ± 0.10 mm pad. Symbol: KiCad's own `Battery_Management:BQ25895RTW`, pins 1–25 checked against Table 6-1 |
| BQ25601RTWR (superseded) | KiCad `Package_DFN_QFN:Texas_RTW_WQFN-24-1EP_4x4mm_P0.5mm_EP2.7x2.7mm_ThermalVias` | ✅ Matches TI's RTW land pattern in the BQ25601 datasheet (drawings 4206249-5/P and 4211120-3/D, pp. 62–63 of the 64-page PDF): EP 2.7 × 2.7 mm, 4.8 / 3.1 mm pad spans. KiCad's signal pads are 0.25 × 0.825 mm, TI's 0.28 × 0.85 mm. TI marks its 9 × Ø0.3 mm via pattern "may vary"; KiCad has 9 × Ø0.2 mm at 1.1 mm. Used instead of the generic QFN-24 EP2.6 named earlier. TI's separate RTW0024B drawing (qfnd062) has a 2.45 mm pad and is a different variant |
| JST S2B-PH-SM4-TB | KiCad `Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal` | Pin 1 = cell + is an **assumption**; check the cell's polarity |
| TYPE-C-31-M-12 | `libs/JP-USB-C.kicad_sym` + `EasyEDA:USB-C_TYPE-C-31-M-12_HRO-2020` | Pad names match the symbol. **Fixed 2026-11-27:** new footprint built from the HRO drawing (2020-12-08), all 21 dimensions checked; the old `USB-C_SMD-TYPE-C-31-M-12_1` (0.1 mm VBUS–GND gaps, oversized slots, plated pegs) stays only for neo81-v1. Details: IC_GUIDE §10 "J2 footprint" |
| AW9364DNR | KiCad `DFN-8-1EP_2x2mm_P0.5mm_EP0.6x1.2mm` | EP 0.6 × 1.2 mm per the Awinic package drawing (p. 13); pin 9 = EP |
| L1 FNR4030S | KiCad `L_Changjiang_FNR4030S` | ✅ Exact part. **Checked 2026-11-27** against the cjiang FNR series datasheet (LCSC C167865, "Shape and Dimensions" p. 2): terminals D 3.3 × E 0.95, gap F 2.1; recommended land 1.1 × 3.7 mm pads, 1.9 mm gap. The KiCad pads (1.1 × 3.7 at ±1.5) are exactly that |
| L2 SXN SMNR4020 | KiCad `L_Changjiang_FNR4020S` | ✅ **Checked 2026-11-27** against the SXN datasheet (LCSC C135262, p. 4 "Shape and Dimensions"). SXN terminals: E 3.3 wide, D 2.1 gap, so 0.95 long; the same as cjiang's FNR4020S (3.3 / 2.1 / 0.95). SXN's "recommended land" (F 0.95 × H 3.3, G 2.1 gap) is just the terminal size with no margin; KiCad's pads (1.1 × 3.7 at ±1.5, gap 1.9, span 4.1) are cjiang's recommended land and contain SXN's pads with 0.05–0.2 mm to spare on every side. **Keep the KiCad footprint.** Side note: SXN lists DCR 0.040 Ω ± 30 % (≤ 52 mΩ), not the 46 mΩ in BOM_DRAFT; at 0.5 A that's 26 mV instead of 23 mV, negligible |
| U8 TPS61023DRLR | KiCad `Package_TO_SOT_SMD:SOT-563`; symbol `Neo81:TPS61023DRLR` (drawn by `schgen/mklib.py` from SLVSF14B "Pin Functions": FB 1, EN 2, VIN 3, GND 4, SW 5, VOUT 6) | ✅ **Checked 2026-11-28** against TI's DRL0006A land pattern (SLVSF14B p. 26 of the PDF): 0.5 mm pitch, 6 × 0.67 × 0.30 mm pads; KiCad's are 0.675 × 0.35 at the same pitch, pin 1 top-left. Package 0.6 mm tall |
| L3 FNR4030S | Same footprint as L1 | ✅ Same part as L1 |
| Q1 AO3401A, Q2 2N7002 (**removed 2026-11-28**) | KiCad `Package_TO_SOT_SMD:SOT-23`, KiCad `Transistor_FET` symbols (G/S/D = 1/2/3) | ✅ **Checked 2026-11-27** against the AOS AO3401A and JCET 2N7002 pinout drawings (datasheets.md library): G 1, S 2, D 3 for both. Ratings in IC_GUIDE §4 |
| J5 Pi pads | KiCad `PinHeader_1x06_P2.54mm_Vertical` | Copper only, hand-wired |

## Charger USB detection: RT9471 vs RT9471D (evaluated 2026-11-27)

**Where the question came from.** The first power plan (old `docs/PCB_DESIGN.md`) lists the **RT9471** in the BOM. It also says the ESD part goes "before the RT9471 D+/D− pins". The plain RT9471 has no D+/D− pins: its pins 2 and 3 are PSEL and PG. Only the **RT9471D** has D+/D−, which it uses for BC1.2 charger-type detection. It drops PSEL and PG, and swaps VBUS and VAC between pins 1 and 24. The two lines contradict each other, and no other doc records a requirement for BC1.2 detection. So the D+/D− line looks like a doc mistake, not a design decision.

**What each variant gets you:**

| | RT9471 (BOM today) | RT9471D |
|---|---|---|
| How it picks the input current limit | The PSEL pin (high = 0.5 A, low = 2.4 A), then firmware sets AICR over I²C | Automatic BC1.2 detection on D+/D− (SDP, CDP or DCP) |
| What that detection helps | — | Only **legacy USB-A chargers on an A-to-C cable**. USB-C chargers advertise current on **CC**, which neither chip reads |
| USB data to the MCU | D+/D− go straight to the STM32 (PA11/PA12, internal FS PHY) | D+/D− would be shared between the charger and the STM32, so the STM32's D+ pull-up and the BC1.2 detection phase have to be kept from clashing |
| Extra pins | PG power-good output | — |

The STM32H7B0's own OTG_HS supports **BC1.2** (datasheet §3.47), so the MCU can detect legacy chargers itself if that's ever wanted.

**Recommendation: keep the plain RT9471** and correct the doc:
1. Route USB D+/D− to the **STM32 (PA11/PA12)**, not the charger. That keeps USB data available: the ROM bootloader's USB DFU gives firmware updates without an ST-Link (confirmed for the H743 in ST AN2606 Rev 71, Table 145, on 2026-11-27), and it leaves room for program or variable transfer later.
2. **Add 5.1 kΩ pull-downs (Rd) on CC1 and CC2. They're missing from the design today.** Without them, USB-C to USB-C chargers won't turn on VBUS at all.
3. Tie **PSEL high** for a safe 0.5 A default. At boot, firmware reads the CC voltage with the ADC (Default, 1.5 A or 3 A advertisement) and only then raises AICR to 1.5 A. Setting 1.5 A unconditionally, as the first power plan (old `docs/PCB_DESIGN.md`) said, overdraws a 500 mA computer port. The RT9471's VBUS voltage regulation (VINDPM) would limit the damage, but it's still out of spec.
4. The 4-channel TPD4E05U06 can cover D+, D−, CC1 and CC2.

The RT9471D would only make sense if the calculator never used USB data and you wanted fast charging from old USB-A bricks with no firmware involved. Neither seems to be a goal.

**Still to confirm before layout:** JLCPCB/LCSC stock for **RT9471GQW** specifically (the first power plan, old `docs/PCB_DESIGN.md`, says "all verified on JLCPCB" but doesn't name the variant); the CC-sensing ADC pins and divider. (AN2606 USB DFU on PA11/PA12: confirmed for the H743 on 2026-11-27.)

## Charger alternatives: RT9471GQW out of stock (checked 2026-11-27)

The RT9471GQW (C2983592) had **0 stock** at JLCPCB: pre-order only, minimum 16. Below are in-stock parts that can do the same job: a single-cell LiPo charger with power path (a regulated SYS rail), fed from USB. Stock and prices are live JLCPCB figures from 2026-11-27.

| Part | LCSC | Stock | Price (1+) | Same pins as RT9471? | Notes |
|---|---|---|---|---|---|
| **TI BQ25601RTWR** | C468236 | 5,398 | $1.22 | **Yes.** All 24 pins match (TI datasheet SLUSCK5, Table 7-1, against RT9471 DS) | **Recommended.** I²C, NVDC power path, 3 A, OTG boost, PSEL and PG like the plain RT9471. Same schematic and footprint. Only the firmware register map and I²C address differ, and no charger driver exists yet. Check the WQFN-24 RTW land pattern and thermal pad against the RT9471 footprint before layout |
| TI BQ25601DRTWR | C2859691 | 6,393 | $1.14 | No: the D variant | Has BC1.2 detection on D+/D− in place of PSEL and PG, the same trade-off as the RT9471D (see the section above). Not recommended for the same reasons |
| Richtek RT9471DGQW(2) | C17442001 | 1,455 | $1.06 | No: the D variant | Same as above. D+/D− replace PSEL and PG, and VBUS/VAC swap places |
| TI BQ25895RTWR | C80200 | 5,921 | $1.72 | No: new pinout | More capable: 5 A, I²C, power path, a **built-in ADC** (battery, SYS and VBUS voltages; could replace the battery divider), D+/D− detection, OTG. Worth it only if the ADC matters |
| SGMICRO SGM41513YTQF24G/TR | C5153778 | 1,699 | $1.27 | Not checked | I²C, 3 A, power path, low-cost second source. Check its pinout before choosing it |
| TI BQ25606RGER | C374063 | 6,062 | $1.63 | Not checked | **Standalone** (no I²C) version of the BQ25601 family: resistor-set limits, no OTG, no firmware control |
| TI BQ24074RGTR | C54313 | 1,768 | $2.17 | No (QFN-16) | Standalone linear charger, 1.5 A, with power path. Simple but gives up I²C, OTG and efficiency |

**Decision 2 (2026-11-27, later the same day): switched to the BQ25895RTWR** so rev 1 can power a Pi Zero 2 W (built-in 3.1 A boost on PMID; replaces the RT4812). New pin-out. Its D+/D− are **left unconnected**, which keeps the reasoning above: USB data stays with the STM32, and the input limit comes from CC sensing (firmware clears AUTO_DPDM_EN). ILIM gets a 120 Ω resistor and OTG a GPIO. Details: `BOM_DRAFT.md` correction 8.

**Decision (2026-11-27): switched to the BQ25601RTWR.** The RT9471 sections above stay for the history; all their design decisions apply unchanged to the BQ25601, which has PSEL and PG on the same pins.

**Recommendation: swap to the BQ25601RTWR.** It has the same pins and the same design decisions (PSEL high, D+/D− to the STM32, AICR set from CC sensing). The only extra cost is a different charger driver when the firmware gets one.

## Pi 5 V: separate boost from SYS (researched 2026-11-28)

**The question** (user, after the IC_GUIDE §2 charger write-up): is the BQ25895 the right part, and is there a better fit for this board's needs? Stock and prices below are live JLCPCB figures from 2026-11-28.

**What the review found.** Most of the BQ25895's awkward points (2.048 A default charge, a watchdog that restores defaults, no PG pin) are normal for every I²C charger in this class; the BQ25601 has the same kind. What is specific to this board is **using the charger's OTG boost as the Pi's always-on 5 V rail**. That boost is built to power a USB peripheral through the port, so PMID switches between VBUS (USB in) and the boost (on battery). Two faults follow:
- **A 5 V gap at every USB plug/unplug.** The boost starts 30 ms after it is allowed (SLUSC88 §8.2.5). TI E2E posters report ~30 ms with PMID falling to a diode drop below the battery; a Hackaday Pi UPS build measured ~38 ms with the rail at ~3.6 V, and its Pi shut down. Both moved to a separate boost fed from the battery.
- **VBUS may be driven by the boost** (IC_GUIDE §10 item 6), which a USB-C sink must never do.

**Is this project unusual?** Partly. A 1-cell charger with USB-C and a power path is very common. An internal 5 V load that must stay up across plug/unplug is a UPS requirement, and the usual answer is **charger + separate boost from the system rail or battery**, not the charger's OTG.

| Option | Stock / price (JLCPCB, 2026-11-28) | Verdict |
|---|---|---|
| **Keep the BQ25895, add a TPS61023 boost from SYS** | TPS61023DRLR C919459: 10,405, $0.2336, Extended | **Chosen.** Fixes both faults; the charger, its frozen stage-2 copper and its ADC stay |
| BQ25601RTWR + TPS61023 | C468236: 5,385, $1.2238 | Also fine (has PSEL and PG), but means re-routing the reviewed power stage to save $0.50 and lose the ADC |
| BQ25892RTWR (BQ25895 sibling: PSEL/PG instead of D+/D−) | C165480: 510, $3.1266 | Fixes only the floating D+/D− point |
| MPS MP2722 (USB-C CC detection built in, 1.5 A OTG) | C20099551: **2** in stock | Not buyable |
| TI BQ25630 (USB-C detection) | C53283867: 50, $5.52, WCSP | Too new, low stock, chip-scale package |
| TI BQ25620 / BQ25622 | 113 at $3.37 / 5,394 at $8.04 | No advantage here |
| Power-bank SoCs (IP5306 C181692 33,416 at $0.35; IP5310 C191176 4,742 at $0.67, used on neo81-v1) | plenty | Rejected: Chinese-only datasheets, no regulated SYS rail for the MCU, light-load auto-off on IP5306-class parts, the same switchover gap |
| Other boosts: TPS61088 (C87357, 5,216, $1.43), TPS61089 (C165129, 14,980, $0.97), SY7088 (C178240, 26,161, $0.39), TPS61022 (1–28 in stock), TPS61236P (1,017, $2.54) | | Larger or pricier than needed, or out of stock; the SY7088 has no documented output disconnect |

**Why the TPS61023** (SLVSF14B, downloaded 2026-11-28, `_reference/datasheets/TPS61023Boost.pdf`): its §8.2 typical application is "Li-ion battery to 5 V, 1.5 A" (1 µH, 10 µF in, 2 × 22 µF out), which is this job; its shutdown is a **true input/output disconnect** (0.1 µA typ / 0.2 µA max), so it also replaces the Q1/Q2 switch; it reuses L1's inductor and the 22 µF / 10 µF caps already on the BOM; SOT-563, 0.6 mm tall. Standby cost: none worth counting (0.1 µA against ≈ 130 µA for the charger, buck and battery divider). Cost: +$0.29 per board, one more Extended part (+$3.07 per order).

Sources: TI E2E "bq25895 PMID problems" (893733), "PMID drop off on unplugging causes CM5 to shutdown" (1553134), "can this IC work as UPS" (1017182); hackaday.io project 177256 log 195091; TI SLUSC86D (BQ25890/BQ25892 pin functions); MPS MP2722 datasheet; TI SLUSEG2D (BQ25620/22); TI SLUSFN0A (BQ25630); TI SLVSF14B (TPS61023).

## Re-check against the datasheets (2026-11-30)

**Why:** before routing and ordering, every claim marked verified was re-checked against the source documents (not earlier notes): the netlist (`kicad-cli`), the board file (KiCad Python API), and each datasheet's own text or drawing. Missing documents were downloaded to `_reference/datasheets/`: BQ25895 SLUSC88C (was only in the datasheets.md library), BQ25895 EVM SLUUBA2B, ST AN2867 and AN4938, the Pi Zero 2 W product brief, and from LCSC the HRO TYPE-C-31-M-12 drawing, JST PH SM4, Semtech 1N4148W (D2's real part), Epson Q13FC135 (Y2), the red STAT LED, XUNPU FPC-05F-50PH20 and the JS05A FFC cable.

**Confirmed:**

| Area | What was checked | Result |
|---|---|---|
| U1 STM32H743 | All 100 LQFP100 pins against DS12110 Table 9; every assigned AF against Tables 10–14 (FMC on PD/PE, QUADSPI on PA1/PB2/PB6/PC9/PC10/PE2, I2C1 PB8/PB9, USART2 PA2/PA3); PC4/PC5 TT_a (4.0 V abs max, no positive injection, Tables 119/120); Stop 1.27 / 6.3 mA (25 °C); FMC th(Data_NWE) = T + 0.5 ns; errata 2.2.15/2.2.25/2.2.30 | ✅ |
| U2 BQ25895 | Pin table vs netlist (25/25); ILIM K 320/355/390; TS thresholds; QON 200 kΩ / 4.3 V, t_SHIPMODE, t_QON_RST, t_BATFET_RST, t_SM_DLY; VSYS_MIN; VBAT_DPL; I²C 0x6A; caps; abs max; IINLIM 100 mA–3.25 A | ✅, but see the watchdog item below |
| U3, U7, U8, U6, U5 | RT8059, AW9364, TPS61023, TPD4E05U06, W25Q128JV: pinouts vs netlist and their EC/timing tables | ✅ |
| Footprints | J2 vs the HRO drawing pad for pad; U7 vs Awinic land (EP 0.6 × 1.2); U6 vs TI DQA land; Y1 vs YXC land; J4 vs XUNPU land | ✅ (KiCad pads equal or slightly larger) |
| Display | Panel limits (ER §4.3–4.4); ILI9341 write timing; J4 vs carrier J2 (all 50 pins, mirrored); carrier J1 vs the panel pin table (DB17…DB0 on 15–32, IM = 0001) | ✅ |
| FFC cable | JS05A type A, 0.3 mm, 4 mm contacts ≥ 3.00 mm, 8 mm stiffener (6 mm recommended) | ✅ (BOM block 9) |
| FFC cable, Digi-Key alternative (2026-12-02) | GCT 05-50-A-0050-A-4-06-4-T (50 mm) and -0101- (101 mm, bench), checked against the XUNPU FPC-05F-NPH20 "recommended FPC/FFC dimension": type A (same side) ✓; thickness 0.3 ± 0.03 = 0.30 ± 0.03 ✓; conductor 0.30 ± 0.03 wide ✓; pitch 0.5 ✓; exposed 4 ± 1 vs ≥ 3.00 ✓ (at the limit only at worst case); stiffener 6 (± 1–1.5) vs 6.00 ✓; width 25.5 ± 0.08 vs (N+1) × 0.5 ± 0.03 🔶 (looser tolerance, worst case 0.05 mm over; normal for stock FFC); tin plating = the connector's tinned contacts ("金属表面镀锡") ✓, so don't mix in gold; length 50 ± 1.5 (48.5–51.5) vs ≥ 47.2–47.8 to seat fully (ROUTING_PLAN 2026-12-01) ✓. Sources: `_reference/datasheets/gct-ffc/` (GCT drawing rev B9, spec FFC_PS rev A) | ✅ |
| D2 | Semtech 1N4148W: 0.715 V at 1 mA, 25 nA at 20 V | ✅ (same as the stand-in) |
| USB-C CC | 0.66 / 1.23 V thresholds inside the 2025 ECN's decision bands | ✅ |
| Status | ERC 0, schematic parity 0, DRC only the known J8/J5 courtyard overlap | ✅ |

**Found and fixed the same day:**

1. **Display control lines floated** whenever the MCU wasn't driving them; in ROM DFU the bootloader's SPI4 slave on PE11–PE14 (= DB8–DB11) could fight the panel. **R29 10 k CSX pull-up added** (BOM correction 14, REV1_SCOPE change row, IC_GUIDE §8).
2. **BQ25895 watchdog reset scope:** the datasheet contradicts itself (register tables vs §8.3.1). IC_GUIDE §2 now says so, and firmware re-runs its whole init after any WATCHDOG_FAULT.
3. **Ship-mode drain is ≈ 33 µA, not 12 µA:** the VBAT_SENSE divider is on the cell side. IC_GUIDE §2/§9 and REV1_SCOPE corrected.
4. **ILI9341 t_RCSFM (355 ns)** was missing from IC_GUIDE §8's read timing; added, with what to do if GRAM read-back fails at bring-up.
5. **TPS61023 on-time at 4.4 V** is ≈ 130 ns (ideal), not 220 ns; harmless (IC_GUIDE §4).

**Still open (cannot be closed from documents):** the Pi Zero 2 W's 5 V tolerance (Raspberry Pi states only "5V DC 2.5A"; bench, IC_GUIDE §4).


## Pin plan vs ST's CubeMX database (2026-11-30)

**Why:** every earlier pin check read DS12110's tables. This one uses a different source: ST's own CubeMX pin data (github.com/STMicroelectronics/STM32_open_pin_data, commit 45c0459 of 2026-11-16, files `STM32H743VGTx.xml` / `STM32H743VITx.xml` and `GPIO-STM32H747_gpio_v1_0_Modes.xml`). It was compared with the **schematic netlist** (`kicad-cli`), not with PIN_PLAN. CubeMX itself isn't installed; the script `schgen/check_pins_st.py` re-runs the check (usage in its header).

| Check | Result |
|---|---|
| Pin numbers and names: all 100 KiCad pins vs ST's LQFP100 positions (power, VCAP, VREF+, BOOT0, NRST included) | ✅ 100/100 |
| Each net's required signal exists on its pin: FMC D0–D15, NE1, A16, NWE, NOE; QUADSPI bank 1; I2C1; USART1/2; OTG_FS DM/DP; SWD + SWO; HSE/LSE; ADC (PC0 INP10, PC4 INP4, PC5 INP8); MCO1; PA0 WKUP1 | ✅ 0 problems, VGT6 and VIT6 |
| AF numbers in the docs | ✅ FMC AF12, USART2 AF7 (IC_GUIDE §8, PIN_PLAN). Also: QUADSPI AF9 **except PB6 NCS = AF10** (added to IC_GUIDE §5), I2C1 AF4, USART1 AF7, OTG_FS AF10 (HAL name `GPIO_AF10_OTG2_FS`), MCO1 AF0 |
| UART direction | ✅ PA2 USART2_TX → R22 → J5 5 → Pi pin 10 (RXD); PA3 RX ← R23 ← J5 6 ← Pi pin 8 (TXD) |
| EXTI lines | ✅ no two wake/interrupt inputs share a line: PA0 → 0, PB5 → 5, PD6 → 6, PB10–14 → 10–14 |

**Not covered (needs the CubeMX GUI or the firmware port):** the clock tree. The plan is plain arithmetic: 8 MHz HSE → PLL1 400 MHz; PLL2 with 8 MHz in × 40 = 320 MHz VCO, R = 4 → 80 MHz FMC kernel; QUADSPI kernel from HCLK3 200 MHz ÷ 4 = 50 MHz; USB 48 MHz from HSI48 + CRS. None of it changes copper.
