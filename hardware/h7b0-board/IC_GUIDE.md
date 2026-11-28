# Main board IC guide (STM32H743, rev 1)

**What this is:** one section per key IC on the main board (and the display controller it drives). Each section covers what the IC does here, the parts it needs, its voltage, current and timing limits, and the traps that could catch a hardware design. Every figure is tagged with a reference such as **[ST-DS T157]** (reference ID, then table, figure or section). The reference list at the end gives the public link and the local copy. Part numbers, stock and prices are in [`BOM_DRAFT.md`](BOM_DRAFT.md); pins are in [`PIN_PLAN.md`](PIN_PLAN.md).

**Written 2026-11-27**, from the datasheet revisions listed under [References](#references). Before trusting a number for a design decision, open the cited table, because vendors revise datasheets.

Contents: [Power tree](#power-tree-and-how-the-ics-interact) · [STM32H743](#1-stm32h743vgt6--mcu) · [BQ25601](#2-bq25601--charger-and-power-path) · [RT8059](#3-rt8059--33-v-buck) · [RT4812](#4-rt4812--5-v-boost-dnp-on-rev-1) · [W25Q128JV](#5-w25q128jv--qspi-nor-flash) · [AW9364](#6-aw9364--backlight-driver) · [TPD4E05U06](#7-tpd4e05u06--usb-esd) · [ILI9341](#8-ili9341-on-the-panel--display-controller) · [Cross-IC checklist](#cross-ic-checklist) · [References](#references)

---

## Power tree and how the ICs interact

```
USB-C VBUS ─► BQ25601 ─┬─ SYS ─┬─► RT8059 ─► +3V3 ─► STM32 (VDD, VDDA via ferrite, VBAT), W25Q128, panel VCI/VDDI
   (CC1/CC2 → ADC)     │       ├─► panel LEDA ─ backlight ─ LEDK ─► AW9364 sinks ─► GND
                       │       └─► RT4812 (DNP) ─► +5V (rev 2: Pi Zero 2 W)
                       └─ BAT ◄─► LiPo (JST PH)
```

Three behaviours drive most of the design:

1. **SYS depends on the source.** With USB present, the BQ25601 holds SYS ≥ VSYS_MIN (3.5 V default, 3.68 V max) **[TI-BQ §9.4.1, §8.5]**. On battery alone the BATFET is just switched on, so **SYS ≈ VBAT** **[TI-BQ §9.3.2, Fig 9-7]**, falling as the cell discharges to the 2.2–2.6 V depletion threshold **[TI-BQ §8.5 VBAT_DPL_FALL]**. Everything powered from SYS (RT8059, AW9364, RT4812) must work down to the firmware's low-battery cutoff.
2. **+3V3 has no enable.** The RT8059's EN is tied to SYS, so +3V3 is up whenever a cell is fitted. "Off" means STM32 Stop mode. The only true off is the BQ25601's ship mode (block 2).
3. **A flat battery plus USB means the MCU is unpowered while VBUS and CC are live.** The charger must come up safely on its own (PSEL pulled to REGN, not +3V3), and nothing from VBUS or CC may drive an unpowered STM32 pin hard (10 kΩ series on CC).

**Low-battery ladder (on battery):**

| VBAT | What happens | Source |
|---|---|---|
| ~3.6 V | Firmware low-battery warning, then shutdown (planned) | `docs/PCB_DESIGN.md` |
| ~3.35 V | RT8059 runs out of headroom: +3V3 starts to sag below 3.24 V (≈ 0.1 V drop at 300 mA) | [RT-8059 EC table], BOM block 3 |
| 3.25–3.45 V | AW9364 loses regulation and the backlight dims (Vf + 50 mV) | [AW T-EC], [ER §4.4] |
| < 3.0 V on +3V3 | W25Q128 limited to 104 MHz (needs ≥ 3.0 V for 133 MHz) | [WB §9.2] |
| 2.62 V on +3V3 | STM32 BOR3 trips, if enabled | [ST-DS T126] |
| 2.2–2.6 V | BQ25601 turns the BATFET off (battery depletion) | [TI-BQ §8.5] |

---

## 1. STM32H743VGT6: MCU

**Role:** runs the calculator firmware from its own 1 MB flash. It drives the display through the FMC (8080 16-bit bus), stores user data in the W25Q128 over QUADSPI, controls the charger over I²C1, scans the keypad, reads the battery and CC voltages on the ADC, and talks USB device (OTG_FS, internal PHY).

### Support parts

| Need | Parts (BOM refs) | Source |
|---|---|---|
| VDD decoupling | 100 nF on **each** of the 5 VDD pins (11, 27, 50, 75, 100) + one 4.7 µF bulk | [ST-DS Fig 15], pin count from [ST-DS Table 9 / Fig 5] |
| Core regulator | **2 × 2.2 µF** on VCAP pins 48 and 73, ESR < 100 mΩ, ±20 % | [ST-DS T124] |
| Analog supply | VDDA (21) and VREF+ (20) joined, fed from +3V3 through a ferrite; 1 µF + 100 nF per pin | [ST-DS Fig 43], [ST-AN4938] |
| VBAT | Tied to +3V3 + 100 nF (**not** from the LiPo; see limits) | [ST-DS §3.5.1, T119] |
| Reset | 100 nF NRST to GND; internal 30–50 kΩ pull-up only | [ST-DS T162, Fig 76] |
| Boot | BOOT0 10 kΩ to GND | [ST-AN2606] |
| HSE | 8 MHz crystal + 2 × 30 pF | [ST-DS T141], [ST-AN2867] |
| LSE | 32.768 kHz crystal + 2 × 10 pF, Medium-high drive | [ST-DS T142], [ST-AN2867] |
| Debug | Tag-Connect TC2030-NL: +3V3, SWDIO, NRST, SWCLK, GND, SWO | [TAG] |

### Limits

| Item | Limit | Source |
|---|---|---|
| VDD, VDDA, VBAT, VDD33USB | **4.0 V absolute max**; VDD operating 1.62–3.6 V (1.71 V min without an external supervisor) | [ST-DS T119, T122, §3.5.1 note 5] |
| VBAT operating | **1.2–3.6 V**. This is why VBAT can't come from a 4.2 V cell through a diode | [ST-DS §3.5.1] |
| 480 MHz (VOS0) | Needs **silicon revision V**, the LDO, **VDD ≥ 1.7 V** and **TJ ≤ 105 °C**. Revision Y tops out at 400 MHz | [ST-DS T123, T122 notes 4–5, Table 2 note 2] |
| FT_xx pins (5 V-tolerant) | V_IN ≤ min(VDD, VDDA, VDD33USB, VBAT) + 4.0 V; **internal pull-ups/downs must be off above VDD + 0.3 V** | [ST-DS T119 note 4, T157 note 7] |
| TT_xx pins (3.6 V only) | −0.3 V to VDD + 0.3 V. **PC4, PC5 (CC sense) and PA4–PA7 are TT** | [ST-DS T122, pin table "TT_a"] |
| Injected current | −5 / +0 mA per pin (positive injection not allowed); **PA4, PA5: 0 mA either way**; ±25 mA total | [ST-DS T120] |
| Output current | 20 mA per pin max; 140 mA total sourced, 140 mA sunk; V_OL ≤ 0.4 V at 8 mA | [ST-DS T120, T158] |
| PC13, PC14, PC15 | Backup-domain pins: **3 mA** (V_OL ≤ 0.4 V at 3 mA), **≤ 2 MHz**. PC13 is KeyRow7 (fine for a keypad); PC14/PC15 are the LSE | [ST-DS T159; 2 MHz limit in the VBAT-mode GPIO note, rev Y §6] |
| Input thresholds | V_IL ≤ 0.3 × VDD, V_IH ≥ 0.7 × VDD (CMOS); hysteresis 250 mV | [ST-DS T157] |
| Per-pin and total supply current | 100 mA per VDD/VSS pin, 620 mA total | [ST-DS T120] |
| Supply current (sizing the buck) | Run at 480 MHz from ITCM, peripherals off: **148 mA typ**, 226 mA max at TJ 25 °C (peripherals add more) | [ST-DS T129, T137] |
| Stop mode current | **≈ 1.3 mA typ** at 25 °C (SVOS5, flash off), up to 6.3 mA at 85 °C. That's far more than the F429; it sets standby battery life (~1000 mAh / 1.3 mA ≈ a month) | [ST-DS T133] |

### Timing

| Item | Value | Source |
|---|---|---|
| Reset release after BOR0 | 377 µs typ (t_RSTTEMPO) | [ST-DS T126] |
| NRST | Pulses < 50 ns filtered; ≥ 300 ns guaranteed to reset | [ST-DS T162] |
| HSE start-up | 2 ms typ | [ST-DS T141] |
| LSE start-up | 2 s typ: don't block boot on it | [ST-DS T142] |
| HSE oscillation margin | Crystal g_m,crit must stay below **Gm_crit,max = 1.5 mA/V**. This design: ≈ 0.43 mA/V | [ST-DS T141], [ST-AN2867] |
| LSE oscillation margin | Gm_crit,max 0.5 / 0.75 / 1.7 / 2.7 µA/V for drive Low / Medium-low / Medium-high / High. This design: ≈ 0.96 µA/V → Medium-high | [ST-DS T142], [ST-AN2867] |
| ADC source impedance | **R_AIN ≤ 1150 Ω at 12 bits**; the minimum sampling time rises with R_AIN (T185). Higher-impedance sources (battery divider 45 kΩ, CC 10 kΩ) need a **hold capacitor** at the pin and a slow sample rate | [ST-DS T184, T185] |
| FMC → ILI9341 | See section 8: the write cycle must be ≥ 66 ns, reads much slower | [ILI §18.3.1], [ST-RM0433 FMC] |

### Gotchas

- **Power sequencing:** while VDD < 1 V, VDDA (and VDD33USB) must stay below VDD + 300 mV **[ST-DS §3.5.1, Fig 3]**. Feeding VDDA from the same +3V3 through a ferrite satisfies this. Never give VDDA its own regulator that can come up first.
- **USB supply:** on LQFP100, VDD33USB is bonded to VDD **[ST-DS Fig 5 revision note]**. Firmware must still enable the USB supply (PWR_CR3 USB33DEN, USB regulator bypassed) **[ST-RM0433 PWR]**. USB needs VDD33USB ≥ 3.0 V **[ST-DS T122]**: true at 3.24 V, but not on a sagging battery.
- **VBUS sensing:** OTG_FS VBUS detect would use PA9, which here is the debug UART. Disable VBUS sensing in firmware and use the charger's PG line (PB7) as "USB present" instead.
- **Silicon revision:** check DBGMCU_IDCODE REV_ID at boot. Run at 400 MHz until the board is known to carry rev V **[ST-DS T123]**.
- **USB DFU:** check that the system bootloader supports USB DFU on PA11/PA12 for this part and what it needs (HSE or not) in **[ST-AN2606]** before relying on it for recovery. Still open.
- **Analog pins:** PC2_C and PC3_C are analog-only switches. Keep digital signals off them **[ST-DS pin table]**.
- **HSE load capacitors:** C = 2 × (CL − C_stray). With CL = 20 pF and C_stray ≈ 5 pF (assumed), that's 30 pF. Keep the crystal within ~5 mm of the pins, and put a ground guard under it with no other traces **[ST-AN2867 layout section]**.

---

## 2. BQ25601: charger and power path

**Role:** charges the single-cell LiPo from USB (switching buck, 1.5 MHz), generates SYS (NVDC power path), protects against input over-voltage, and offers a ship mode. The firmware controls it over I²C at address 0x6B **[TI-BQ §9.5.1]**.

### Support parts (TI Figure 10-1)

| Pin | Part | Source |
|---|---|---|
| VBUS (24) | 1 µF to GND, close to the IC; VAC (1) tied to VBUS | [TI-BQ T7-1] |
| PMID (23) | 10 µF (rated ≥ 25 V) | [TI-BQ T7-1, §10.2.2.2] |
| REGN (22) | 4.7 µF, ≥ 10 V rated | [TI-BQ T7-1] |
| BTST (21)–SW | 47 nF | [TI-BQ T7-1] |
| SW (19, 20) | 1 µH; I_SAT ≥ I_CHG + ½ I_RIPPLE | [TI-BQ §10.2.2.1] |
| SYS (15, 16) | 20 µF; the loop is compensated for **≤ 20 µF** ceramic | [TI-BQ T7-1, §10.2.2.3] |
| BAT (13, 14) | 10 µF | [TI-BQ T7-1] |
| TS (11) | No NTC: 10 kΩ REGN→TS + 10 kΩ TS→GND. With a 103AT NTC: RT1 = 5.23 kΩ, RT2 = 30.9 kΩ | [TI-BQ T7-1, §9.3.7.5] |
| SCL/SDA/INT/PG | 10 kΩ pull-ups each | [TI-BQ T7-1] |
| STAT | LED + resistor from a rail | [TI-BQ T7-1] |
| PSEL | Pull-up to **REGN** (high = 500 mA input limit) | [TI-BQ T7-1] |
| CE | GND (charging enabled) | [TI-BQ T7-1] |
| Thermal pad | GND plane, vias under the pad | [TI-BQ T7-1] |

### Limits

| Item | Limit | Source |
|---|---|---|
| VBUS / VAC | −2 to **22 V absolute max**, but 22 V only for **≤ 1 hour** at room temperature; operating **3.9–13.5 V** | [TI-BQ §8.1 note 2, §8.3] |
| Input over-voltage (default) | 6.4 V typ (6.1–6.7 V). A 9 V or 12 V charger is blocked unless firmware raises OVP | [TI-BQ §6 Device Comparison Table, §8.5] |
| SW | −2 to 16 V | [TI-BQ §8.1] |
| PSEL, REGN, TS, CE, PG, BAT, SYS | −0.3 to **7 V** | [TI-BQ §8.1] |
| SDA, SCL, INT, QON, STAT | −0.3 to 7 V; **INT and STAT sink ≤ 6 mA** | [TI-BQ §8.1] |
| Logic thresholds (CE, PSEL) | V_IL ≤ 0.4 V, V_IH ≥ 1.3 V | [TI-BQ §8.5] |
| REGN output | 4.6–4.7 V at 5 V in; up to 6 V at 9 V in (stays below PSEL's 7 V max) | [TI-BQ §8.5] |
| Currents | Input ≤ 3.25 A, fast charge ≤ 3.0 A, discharge ≤ 6 A continuous; BATFET over-current trip 6.0 A | [TI-BQ §8.3, §8.5 I_BATFET_OCP] |
| Battery regulation | 3.856–4.624 V in 32 mV steps; default 4.208 V, ±0.5 % | [TI-BQ §8.5, T9-2] |
| Defaults at power-up | **I_CHG 2.048 A**, pre-charge 180 mA, termination 180 mA, JEITA, 10 h timer | [TI-BQ T9-2] |
| Input current limit | PSEL high: 500 mA (450–500); 900 mA and 1.5 A settings by I²C | [TI-BQ T7-1, §8.5 IINDPM] |
| Thermal regulation | TREG 110 °C (REG05[1] = 1) or 90 °C (= 0); TJ abs max 150 °C | [TI-BQ §8.5, §8.1] |
| Battery drain from the charger | **58 µA typ / 85 µA max** (no VBUS, BATFET on); **17 / 33 µA** with BATFET off (ship mode) | [TI-BQ §8.5 I_BAT] |
| ESD | ±2 kV HBM, ±250 V CDM. **VBUS needs no extra TVS for a 5 V-only sink** (22 V rating) | [TI-BQ §8.2] |

### Timing

| Item | Value | Source |
|---|---|---|
| I²C | ≤ 400 kHz | [TI-BQ §8.6 f_SCL] |
| Watchdog | 40 s default; on expiry, **every register except IINDPM, VINDPM and a few BATFET bits returns to default** (so I_CHG goes back to 2.048 A) | [TI-BQ §8.6 t_WDT, §9.3.5.1, REG05] |
| INT | Active-low **256 µs** pulse per event. Firmware must catch an edge (EXTI on PB5), not poll a level | [TI-BQ T7-1] |
| Ship mode entry | 10–15 s after BATFET_DIS is set | [TI-BQ §8.6 t_SM_DLY] |
| Ship mode exit | QON low for **0.9–1.3 s**, or plug in USB | [TI-BQ §8.6 t_SHIPMODE] |
| System reset by QON | QON low **8–12 s** (no VBUS): BATFET off for 250–400 ms | [TI-BQ §8.6 t_QON_RST, t_BATFET_RST] |
| Bad-adapter check | 30 ms after plug-in | [TI-BQ §8.6 t_BADSRC] |
| Safety timer | 10 h default (8–12) | [TI-BQ §8.6 t_SAFETY] |

### Gotchas

- **The default charge current is 2.048 A, and the watchdog restores it.** PSEL high caps the *input* at 500 mA, which limits charging to ~0.6 A. After firmware raises IINDPM, a watchdog timeout would charge a small cell at 2 A. Firmware: set I_CHG ≤ 0.5 C first, then disable the watchdog (REG05 WATCHDOG = 00) or kick it within 40 s.
- **PSEL pull-up must come from REGN.** With a flat battery, +3V3 is off when USB is plugged in, so a pull-up to +3V3 would read low, giving a 2.4 A input limit on a 500 mA port.
- **SYS ≠ 3.5 V on battery** (see Power tree).
- **SYS capacitance budget ≤ 20 µF.** That includes the RT8059 input cap (4.7 µF) and the AW9364 cap (1 µF). Too much output capacitance can make the charger's loop unstable **[TI-BQ §10.2.2.3]**.
- **No NTC means no temperature protection while charging.** The 10 k/10 k TS divider tells the chip it's always 25 °C.
- **QON** has an internal 200 kΩ pull-up **[TI-BQ T7-1]**. If the ON key is ever wired to it, don't let a held key reach 8 s on battery (that resets SYS), or accept it as a "hard reset" feature.
- **Layout:** keep the input loop (PMID cap → IC → GND) and the SW node small; the thermal pad needs vias to the GND plane **[TI-BQ §12]**.

---

## 3. RT8059: 3.3 V buck

**Role:** steps SYS (2.6–4.4 V) down to +3V3 for the MCU, flash and panel logic. 1.5 MHz, 1 A, 100 % duty cycle (pass-through when SYS gets close to 3.3 V).

### Support parts

| Part | Value | Source |
|---|---|---|
| CIN | 4.7 µF | [RT-8059 Typical Application] |
| L | 2.2 µH. Ripple ΔI_L = (V_OUT / (f·L)) × (1 − V_OUT/V_IN); aim for ≈ 0.4 × I_MAX. Ferrite, shielded, I_SAT above the peak current | [RT-8059 Inductor Selection] |
| COUT | 10 µF (fitted as 2 × 10 µF for DC-bias derating) | [RT-8059 Typical Application] |
| Feedback | V_OUT = 0.6 V × (1 + R1/R2); **R2 = 60–300 kΩ**, I_R2 = 2–10 µA; feed-forward C1 across R1 with **R1 × C1 = 3–6 µs**. Here: 330 k / 75 k / 10 pF → 3.24 V | [RT-8059 Typical Application] |
| EN | To VIN; **must not float** | [RT-8059 pin table] |

### Limits and timing

| Item | Limit | Source |
|---|---|---|
| VIN | **6.5 V absolute max**; operating 2.8–5.5 V; UVLO 2.3 V (0.2 V hysteresis) | [RT-8059 Abs Max, Rec Op, EC] |
| EN, FB | ≤ VIN + 0.6 V; EN high ≥ 1.5 V, low ≤ 0.4 V | [RT-8059 Abs Max, EC] |
| LX | −0.3 to VIN + 0.3 V (−5 to 7.5 V for < 30 ns) | [RT-8059 Abs Max] |
| Reference | 0.588 / 0.600 / 0.612 V (min/typ/max): ±2 % on top of resistor tolerance | [RT-8059 EC] |
| Output range | V_REF to V_IN − 0.2 V | [RT-8059 EC] |
| Switch resistance | P-FET 0.28 Ω, N-FET 0.25 Ω | [RT-8059 EC] |
| Current limit | 1.5 A typ (P-channel) | [RT-8059 EC] |
| Frequency | 1.2–1.8 MHz | [RT-8059 EC] |
| Thermal | 255 °C/W θ_JA, 0.392 W at 25 °C; shutdown 150 °C | [RT-8059 Abs Max, EC] |
| Quiescent | 78 µA typ (part of the standby budget) | [RT-8059 EC] |

### Gotchas

- **The old 100 k / 22.1 k divider was out of spec** (R2 below 60 kΩ) and gave 3.315 V, **above the panel's 3.3 V VCI/VDDI maximum** **[ILI §18.2.1]**. Don't "restore" it.
- **Dropout on a low battery:** at 100 % duty, V_OUT ≈ SYS − I × (0.28 Ω + DCR). This is why the inductor chosen has low DCR (46 mΩ).
- **Thermal headroom is small** (255 °C/W): at 0.3 A out and ~90 % efficiency the loss is ~0.1 W → ~25 °C rise. Fine, but give the GND pin copper.

---

## 4. RT4812: 5 V boost (DNP on rev 1)

**Role (rev 2):** boosts SYS to 5 V for a Raspberry Pi Zero 2 W. Footprints only on rev 1.

| Item | Value | Source |
|---|---|---|
| Inductor | **1.5 µH, I_SAT ≥ 5 A** (TDK SPM6530 / Taiyo Yuden NRS5040 listed) | [RT-4812 Inductor Selection, Table 1] |
| CIN | ≥ 22 µF rated 16 V + ≥ 1 µF right at VIN | [RT-4812 Input Capacitor Selection] |
| COUT | ≥ 2 × 22 µF | [RT-4812 Output Capacitor Selection, Table 2] |
| Feedback | V_FB = 0.5 V; example 909 k / 100 k for 5 V | [RT-4812 EC, Typical Application] |
| VIN, FB, ILIM, EN, SW | −0.2 to **6 V absolute max**; VOUT ≤ 6.2 V | [RT-4812 Abs Max] |
| Operating | VIN 1.8–5.5 V, **VIN ≤ VOUT − 0.2 V** (it's a boost: with SYS near 5 V there's no regulation) | [RT-4812 Rec Op, EC] |
| EN | V_IH ≥ 1.2 V, V_IL ≤ 0.4 V; **must not float** | [RT-4812 EC, pin table] |
| Output current limit | ILIM low: ≥ 1 A; ILIM high: ≥ 2.1 A | [RT-4812 EC] |
| OVP | 5.8–6.2 V | [RT-4812 EC] |
| Soft start | Fault declared if V_OUT isn't reached within 2 ms (watch the Pi's inrush) | [RT-4812 Soft-Start State] |
| Switching frequency | 0.5 MHz | [RT-4812 EC] |

**Gotcha:** at 2 A out from a 3.5 V battery, input current is ~3 A: check the battery's protection-circuit (PCM) limit and the BQ25601's 6 A BATFET trip. Also note that 1.5 µH at 0.5 MHz has high ripple, so the I_SAT ≥ 5 A requirement is real. Pick a shielded inductor on rev 2.

---

## 5. W25Q128JV: QSPI NOR flash

**Role:** 16 MB user-data store (variables, programs, settings), accessed by the STM32 QUADSPI in indirect mode only (no code runs from it).

| Item | Value | Source |
|---|---|---|
| Support parts | 100 nF at VCC; 10 kΩ /CS pull-up ("a pull-up resistor on /CS can be used" so /CS tracks VCC at power-up) | [WB §4.1] |
| /WP, /HOLD | **No pull-ups needed**: on the -IQ part, QE = 1 is factory-fixed, so these pins are IO2/IO3 | [WB §7.1.4 Quad Enable] |
| VCC | −0.6 to **4.6 V absolute max**; operating **3.0–3.6 V for 133 MHz**, 2.7–3.0 V for 104 MHz | [WB §9.1, §9.2] |
| Pin voltage | −0.6 to VCC + 0.4 V (transients < 20 ns: −2 to VCC + 2 V) | [WB §9.1] |
| Input levels | V_IL ≤ 0.3 × VCC, V_IH ≥ 0.7 × VCC | [WB §9.4 DC Electrical Characteristics] |
| Power-up | VCC(min) → /CS low: **≥ 20 µs** (t_VSL); first write ≥ **5 ms** after VCC passes V_WI (t_PUW); write-inhibit threshold 1.0–2.0 V | [WB §9.3] |
| Clock | 133 MHz max (fast/quad reads); **50 MHz for the plain Read Data (03h)** command | [WB §9.6 AC Electrical Characteristics] |
| /CS high between commands | ≥ 10 ns after reads, ≥ 50 ns after erase/program/write | [WB AC table t_SHSL] |
| Write/erase times (typ / max) | Page program 0.4 / 3 ms; 4 KB sector erase **45 / 400 ms**; 32 KB block 120 / 1600 ms; chip erase 40 / 200 s; status write 10 / 15 ms | [WB §9.6 AC Electrical Characteristics] |
| Currents | Standby 10 / 60 µA; power-down 1 / 20 µA | [WB §9.4 DC Electrical Characteristics] |

**Gotchas:**
- **Erases are slow (up to 400 ms per sector).** A "save on power-off" path must allow for that, and must not start an erase below the low-battery threshold. A brown-out mid-erase leaves the sector undefined. Plan the data format so one interrupted erase can't corrupt everything (two copies, or a journal).
- **Use Power-Down (B9h) in Stop mode:** 1 µA instead of 10 µA standby.
- On a sagging +3V3 (< 3.0 V) the 133 MHz rating no longer holds. Run QUADSPI ≤ 104 MHz, or refuse flash writes once the battery warning fires.
- Keep IO0–IO3 and CLK short and on one layer; the STM32's QUADSPI pins are spread out (PB2, PB6, PC9, PC10, PE2, PA1).

---

## 6. AW9364: backlight driver

**Role:** four 20 mA low-side constant-current **sinks** for the panel's parallel, common-cathode backlight. The panel anodes (LEDA) go to SYS, the same supply as VIN. All four LEDx outputs join on the common cathode LEDK **[AW Fig 2, pin table]**. *Corrected 2026-11-27; the first version said "sources" (BOM_DRAFT correction 7).*

| Item | Value | Source |
|---|---|---|
| Support parts | 1 µF on VIN | [AW Fig 2] |
| VDD (VIN) and EN | −0.3 to **6 V absolute max**; operating 2.8–5.5 V | [AW Abs Max, EC] |
| Output current | 20 mA typ per channel (16.5–23.5 mA), matching ±5 % | [AW EC] |
| Dropout | **50 mV typ at 20 mA** (170 mV max) | [AW EC] |
| EN thresholds | V_IH ≥ 1.5 V, V_IL ≤ 0.3 V; internal 150 kΩ pull-down | [AW EC, pin table] |
| Dimming | 16 steps by **counting EN rising edges** (20 → 1.25 mA per channel); pulse high ≥ 0.5 µs, low 0.5–500 µs | [AW Table 1, EC] |
| Start-up / shutdown | Start-up 20 µs; EN low for the shutdown delay (800–2500 µs) turns it off | [AW EC] |
| Thermal | 0.44 W max dissipation; OTP at 145 °C | [AW Abs Max, Over Thermal Protection] |

**Gotchas:**
- **It's a current *sink*: the LEDx pins go to LED cathodes** ("connect to the LED cathode", pin table; Figure 2 puts the anodes on VIN). The panel has one common cathode (LEDK) and four anodes **[ER pin table, §4.4]**, so the four sinks are joined on LEDK and LEDA goes to SYS. The datasheet doesn't show joined outputs. Each sink regulates its own 20 mA, so the total is 80 mA, but how the four LEDs share it depends on their Vf matching.
- **Brightness control isn't PWM.** To change level: hold EN low long enough to shut down (> 2.5 ms to be safe), then send n rising edges, keeping each low time under 500 µs or the chip shuts down mid-sequence. Don't drive EN from a free-running TIM4 PWM.
- **Headroom:** VIN = Vf + V_dropout (datasheet, Efficiency section): constant current only while SYS ≥ Vf + dropout ≈ 3.25–3.45 V **[ER §4.4]**. Below that the backlight dims; that's acceptable because firmware warns at ~3.6 V.
- **Loss** = (SYS − Vf) × 80 mA ≈ 80 mW at a full cell; the exposed pad needs GND copper.

---

## 7. TPD4E05U06: USB ESD

**Role:** four-channel ESD clamp on D+, D−, CC1 and CC2, at the USB-C connector.

| Item | Value | Source |
|---|---|---|
| Pinout (USON-10, DQA) | IO on 1, 2, 4, 5; GND on 3 and 8; NC on 6, 7, 9, 10 (for straight-through routing) | [TI-TPD T4-2] |
| Stand-off V_RWM | **5.5 V**: fine for D± and CC (≤ 5.5 V); **never put it on VBUS** | [TI-TPD §5.4] |
| Breakdown | 6.5–8.5 V at 1 mA | [TI-TPD §5.4] |
| Clamp (TLP) | 10 V at 1 A, 14 V at 5 A (IO to GND) | [TI-TPD §5.4] |
| Surge | 2.5 A / 40 W (8/20 µs); EFT 80 A | [TI-TPD §5.1] |
| ESD | IEC 61000-4-2 ±12 kV contact, ±15 kV air; ±4 kV HBM | [TI-TPD §5.2] |
| Capacitance | 0.5 pF typ per line (DQA package): negligible for USB FS | [TI-TPD §5.4] |

**Gotchas:** place it **between the connector and everything else**, as close to the connector as possible, with the shortest possible GND path. The protection depends on the trace inductance between connector, clamp and GND **[TI-TPD §7.4 Layout]**.

---

## 8. ILI9341 (on the panel): display controller

**Role:** the controller inside the ER-TFT028A2-4 panel (on the display carrier). The main board drives it over the 40-pin FFC as an **8080-I, 16-bit** bus from the STM32 FMC (IM[3:0] = 0001, strapped on the carrier).

| Item | Value | Source |
|---|---|---|
| VCI (analog), VDDI (logic) | Operating **2.5–3.3 V** (VCI) and **1.65–3.3 V** (VDDI); absolute max 4.6 V. **The 3.3 V maximum is why +3V3 is set to 3.24 V** | [ILI §18.2.1, §18.1] |
| Logic inputs | −0.3 to VDDI + 0.3 V; thresholds at 30 % / 70 % of VDDI | [ILI §18.1, §18.3.1 note] |
| Write cycle t_WC | **≥ 66 ns**; WRX low ≥ 15 ns, high ≥ 15 ns; data setup 10 ns / hold 10 ns; CSX setup 15 ns | [ILI §18.3.1] |
| Read cycle | **ID read ≥ 160 ns** (RDX low ≥ 45 ns); **frame-memory read ≥ 450 ns** (RDX low ≥ 355 ns); access time up to 340 ns | [ILI §18.3.1] |
| Edges | t_r, t_f ≤ 15 ns | [ILI §18.3.1] |
| Hardware reset | RESX low **≥ 10 µs** (< 5 µs is ignored); then wait **5 ms** before commands, **120 ms** if it was in Sleep Out | [ILI §15.4] |
| Sleep Out (11h) | Wait **5 ms** before the next command, 120 ms before Sleep In | [ILI §8.2.12] |
| Backlight (panel) | 4 LEDs in parallel, Vf 3.2 typ / 3.4 V max at 80 mA total, 70–80 mA | [ER §4.4] |

**Gotchas:**
- **Write and read timings differ by ~7×.** Configure the FMC with *extended mode* (separate write timing register) so writes run near 66 ns and reads use ≥ 450 ns **[ST-RM0433 FMC NOR/PSRAM, EXTMOD/BWTR]**. At HCLK = 240 MHz (4.17 ns per cycle), 66 ns is 16 HCLK cycles per write. Check the exact ADDSET/DATAST formula in RM0433, not here.
- **Use the MPU** to make the FMC region Device / non-cacheable, or the Cortex-M7 can merge or reorder display writes (`PIN_PLAN.md`).
- **The FFC adds length and capacitance.** Keep WRX between GND conductors (the carrier's pinout already does). If edges ring, use the lowest GPIO speed setting that still meets t_WC.
- RESX has a 10 kΩ pull-up on the carrier, so an unplugged FFC leaves the panel out of reset (carrier README).

---

## Cross-IC checklist

| Check | Why | Source |
|---|---|---|
| +3V3 ≤ 3.3 V (set to 3.24 V) | Panel VCI/VDDI max 3.3 V | [ILI §18.2.1] |
| VBAT ≤ 3.6 V (from +3V3) | STM32 VBAT operating range | [ST-DS §3.5.1] |
| PSEL pulled to REGN | Charger safe with the MCU unpowered | [TI-BQ T7-1] |
| SYS caps ≤ 20 µF total | Charger loop compensation | [TI-BQ §10.2.2.3] |
| No TT pin sees > VDD + 0.3 V | PC4/PC5 (CC sense) are TT | [ST-DS T122, pin table] |
| ADC sources > 1.15 kΩ have a hold cap | R_AIN limit | [ST-DS T184] |
| Every EN pin tied or pulled | RT8059, RT4812, AW9364 EN must not float | [RT-8059], [RT-4812], [AW] pin tables |
| Firmware: I_CHG and watchdog before IINDPM | Default 2.048 A charge | [TI-BQ T9-2, §9.3.5.1] |
| Firmware: no flash erase below the battery warning | 400 ms sector erase | [WB §9.6 AC Electrical Characteristics] |
| USB-C: 5.1 kΩ Rd on both CC pins | Without Rd a USB-C source never turns VBUS on | [USB-C §4.5.1.2.1 (Sink Rd)] |
| USB-C: ≤ 10 µF on VBUS at attach | Inrush limit; here 1 µF (PMID's 10 µF sits behind the RBFET) | [USB-C §4.4], [TI-BQ T7-1] |

---

## References

Local copies are in `_reference/datasheets/` (local-only, not in git; see CLAUDE.md). "Checked" means the link opened on 2026-11-27.

| ID | Document | Public link (checked 2026-11-27) | Local file |
|---|---|---|---|
| ST-DS | ST **DS12110 rev 7**, STM32H742xI/G STM32H743xI/G datasheet. Table numbers above use the **rev V** chapter (§7: T119–T185); the rev Y chapter (§6) has the same tables under lower numbers | <https://www.st.com/resource/en/datasheet/stm32h743vg.pdf> | `STM32H743VG.pdf` |
| ST-RM0433 | ST RM0433, STM32H742/743/753/750 reference manual (PWR, RCC, FMC, QUADSPI, ADC registers) | <https://www.st.com/resource/en/reference_manual/rm0433-stm32h742-stm32h743753-and-stm32h750-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf> | not downloaded |
| ST-AN4938 | ST AN4938, Getting started with STM32H74x/H75x hardware development (decoupling, VDDA filter, reset, boot) | <https://www.st.com/resource/en/application_note/an4938-getting-started-with-stm32h74xig-and-stm32h75xig-mcu-hardware-development-stmicroelectronics.pdf> | not downloaded |
| ST-AN2867 | ST AN2867, Oscillator design guide (g_m,crit method, load capacitors, layout) | <https://www.st.com/resource/en/application_note/an2867-guidelines-for-oscillator-design-on-stm8afals-and-stm32-mcusmpus-stmicroelectronics.pdf> | not downloaded |
| ST-AN2606 | ST AN2606, STM32 system memory boot mode (USB DFU pins and clock needs) | <https://www.st.com/resource/en/application_note/an2606-stm32-microcontroller-system-memory-boot-mode-stmicroelectronics.pdf> | not downloaded |
| TI-BQ | TI **SLUSCK5A** (rev March 2023), BQ25601 | <https://www.ti.com/lit/ds/symlink/bq25601.pdf> | `BQ25601Charger.pdf` |
| TI-TPD | TI **SLVSBO7O** (rev Aug 2024), TPDxE05U06 | <https://www.ti.com/lit/ds/symlink/tpd4e05u06.pdf> | `TPD4E05U06_TI.pdf` (the older `TPD4E05U06DQARDiode.pdf` is an image-only copy) |
| RT-8059 | Richtek **DS8059-04** (Dec 2011), RT8059 | <https://www.richtek.com/en/product-specifications/rt80/rt8059> · datasheet via LCSC: <https://www.lcsc.com/datasheet/C20542.pdf> | `RT8059Buck.pdf` |
| RT-4812 | Richtek **DS4812-09** (Mar 2022), RT4812 | <https://www.richtek.com/en/product-specifications/rt48/rt4812> · via LCSC: <https://www.lcsc.com/datasheet/C250395.pdf> | `RT4812Boost.pdf` |
| WB | Winbond W25Q128JV datasheet **Revision J** (Apr 2024) | via LCSC: <https://www.lcsc.com/datasheet/C97521.pdf> | `W25Q128JVSIQFlashMem.pdf` |
| AW | Awinic AW9364 datasheet **V2.3** (Feb 2018) | <https://datasheet.lcsc.com/datasheet/pdf/8c5ae30172767f1f924421fef9e41c88.pdf?productCode=C401007> | `AW9364DNR_LEDDriver.pdf` |
| ILI | ILITEK **ILI9341 V1.11** datasheet | <https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf> | `ILI9341.pdf` |
| ER | EastRising **ER-TFT028A2-4 Datasheet V1.0** (pin table, §4.4 backlight) | buydisplay.com (the site blocks automated checks; search the part number) | `ER-TFT028A2-4_Datasheet.pdf` |
| USB-C | USB Type-C Cable and Connector Specification, Release 2.4 (Rd = 5.1 kΩ, CC voltage ranges, sink inrush) | <https://www.usb.org/document-library/usb-type-cr-cable-and-connector-specification-release-24> | — |
| TAG | Tag-Connect TC2030-IDC-NL (footprint and pinout) | <https://www.tag-connect.com/product/tc2030-idc-nl> | — |

The USB Type-C section numbers above are from memory of Release 2.x and **were not re-checked against the document**; verify them before quoting.
