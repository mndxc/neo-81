# Main board IC guide (STM32H743, rev 1)

**What this is:** one section per key IC on the main board (and the display controller it drives), plus the ON key (power button) circuit. Each section covers what the IC does here, the parts it needs, its voltage, current and timing limits, and the traps that could catch a hardware design. Every figure is tagged with a reference such as **[ST-DS T157]** (reference ID, then table, figure or section). The reference list at the end gives the public link and the local copy. Part numbers, stock and prices are in [`BOM_DRAFT.md`](BOM_DRAFT.md); pins are in [`PIN_PLAN.md`](PIN_PLAN.md).

**Written 2026-11-27**, from the datasheet revisions listed under [References](#references). Before trusting a number for a design decision, open the cited table, because vendors revise datasheets.

Contents: [Power tree](#power-tree-and-how-the-ics-interact) · [STM32H743](#1-stm32h743vgt6-mcu) · [BQ25895](#2-bq25895-charger-and-power-path) · [RT8059](#3-rt8059-33-v-buck) · [Pi 5 V boost](#4-tps61023-pi-zero-2-w-5-v-boost) · [W25Q128JV](#5-w25q128jv-qspi-nor-flash) · [AW9364](#6-aw9364-backlight-driver) · [USB protection](#7-tpd4e05u06-usb-protection) · [ILI9341](#8-ili9341-on-the-panel-display-controller) · [ON key](#9-on-key-the-power-button) · [USB-C connection](#10-usb-c-connection-subsystem) · [Battery life](#battery-life-and-choosing-the-cell) · [Cross-IC checklist](#cross-ic-checklist) · [References](#references)

---

## Power tree and how the ICs interact

```
USB-C VBUS ─► BQ25895 ─┬─ SYS ─┬─► RT8059 ─► +3V3 ─► STM32 (VDD, VDDA via ferrite, VBAT), W25Q128, panel VCI/VDDI
   (CC1/CC2 → ADC)     │       ├─► panel LEDA ─ backlight ─ LEDK ─► AW9364 sinks ─► GND
                       │       └─► U8 TPS61023 boost (EN = PB0 OR Pi hold) ─► +5V ─► Pi Zero 2 W
                       ├─ PMID (VBUS via the RBFET; C19, C30; the charger's own OTG boost is not used)
                       └─ BAT ◄─► LiPo (JST PH)
```

Three behaviours drive most of the design:

1. **SYS depends on the source.** With USB present, the BQ25895 holds SYS ≥ VSYS_MIN (3.5 V default, 3.65 V typ) **[TI-BQ5 §8.2.6.1, §7.5]**. On battery alone the BATFET is just switched on, so **SYS ≈ VBAT** **[TI-BQ5 §8.2.2]**, falling as the cell discharges to the 2.15–2.5 V depletion threshold **[TI-BQ5 §7.5 VBAT_DPL]**. Everything powered from SYS (RT8059, AW9364, U8) must work down to the firmware's low-battery cutoff. The Pi's 5 V is boosted from SYS by U8 (§4, since 2026-11-28), so it has no gap at USB plug/unplug: the NVDC power path hands SYS from the buck to the BATFET without a break.
2. **+3V3 has no enable.** The RT8059's EN is tied to SYS, so +3V3 is up whenever a cell is fitted. "Off" means STM32 Stop mode. The only true off is the BQ25895's ship mode (block 2).
3. **A flat battery plus USB means the MCU is unpowered while VBUS and CC are live.** The charger must come up safely on its own (ILIM resistor fitted, 500 mA default input limit, OTG held off by its pull-down), and nothing from VBUS or CC may drive an unpowered STM32 pin hard (10 kΩ series on CC).

**Low-battery ladder (on battery):**

| VBAT | What happens | Source |
|---|---|---|
| ~3.6 V | Firmware low-battery warning on screen (since 2026-12-25), and no more saving (§5 rule 7); a shutdown isn't written | The first power plan (old `docs/PCB_DESIGN.md`) |
| ~3.3 V | RT8059 runs out of headroom: +3V3 starts to sag below 3.15 V (≈ 0.1 V drop at 300 mA, so from VBAT ≈ 3.25 V) | [RT-8059 EC table], BOM block 3 |
| 3.25–3.45 V | AW9364 loses regulation and the backlight dims (Vf + 50 mV) | [AW T-EC], [ER §4.4] |
| < 3.0 V on +3V3 | W25Q128 limited to 104 MHz (needs ≥ 3.0 V for 133 MHz) | [WB §9.2] |
| 2.62 V on +3V3 | STM32 BOR3 trips, if enabled | [ST-DS T126] |
| < 2.6 V | U8 (the Pi boost, VIN ≥ 0.5 V) still runs until the BATFET opens; firmware should have shut the Pi down at the ~3.6 V warning | [TI-61023 §6.3] |
| 2.15–2.5 V | BQ25895 turns the BATFET off (battery depletion) | [TI-BQ5 §7.5] |

---

## 1. STM32H743VGT6: MCU

**Role:** runs the calculator firmware from its own 1 MB flash. It drives the display through the FMC (8080 16-bit bus), stores user data in the W25Q128 over QUADSPI, controls the charger over I²C1, scans the keypad, reads the battery and CC voltages on the ADC, and talks USB device (OTG_FS, internal PHY).

**What this section is:** the single place for the MCU and its support circuit: why this part, the circuit, each part's value, the limits and errata, where it sits on the board, the firmware rules it creates, and what is still unverified. Written up as a subsystem (like §10) on 2026-11-28, from the netlist and the board file. Pin assignments stay in [`PIN_PLAN.md`](PIN_PLAN.md); part numbers and prices in BOM_DRAFT block 1. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **F429 → H7B0 → H743.** The F429 Discovery is being retired. The H7B0 (first choice) has 128 KB of flash, so the ~820 KB firmware would have needed XIP from external flash, a boot stub and an external-flash loader. The **H743VGT6** has **1 MB internal flash**, so the firmware runs from the chip and the W25Q128 holds user data only (~200 KB headroom, measured 2026-04-28). Its 1 MB of RAM holds the 150 KB framebuffer, which is what removed the SDRAM and, with it, the LTDC/RGB display path (now FMC 8080 16-bit).
- **Upgrade path:** the **VIT6** (2 MB) has the identical LQFP100 pinout and drops in with no board change. The H750VBT6 shares the pinout but has 128 KB flash: not a fallback.
- **Stock:** U1 is the thinnest part on the BOM (268 in stock, **65 orderable**, JLCPCB 2026-11-28). Re-check when ordering (REV1_SCOPE "What's left").

### Circuit (from the netlist, 2026-11-28) ✅

```
+3V3 ─┬─ VDD 11, 27, 50, 75, 100 ── 100 nF at each (C1–C5, C12) + C6 4.7 µF bulk
      ├─ VBAT 6 ── 100 nF                       (VDD33USB, VDDLDO bonded to VDD inside the package)
      └─ FB1 100 Ω@100 MHz ── VDDA 21 + VREF+ 20 (joined) ── C9 1 µF + C10, C11 100 nF ── TP32
VCAP 48, 73 (joined) ── C7, C8 2.2 µF ── TP31 (≈ 1.0 V at reset / in the bootloader, VOS3; ≈ 1.2 V at VOS1)
NRST 14 ── C13 100 nF ─ GND;  also J6 pin 4      (internal 30–50 kΩ pull-up only)
BOOT0 94 ── R1 10 k ─ GND;  JP1 (copper solder jumper) to +3V3 = ROM DFU at reset
PH0/PH1 12/13 ── Y1 8 MHz ── C14, C15 30 pF ─ GND
PC14/PC15 8/9 ── Y2 32.768 kHz ── C16, C17 10 pF ─ GND
PA13/PA14/PB3 (SWDIO/SWCLK/SWO) ── J6;  PA9/PA10 (USART1) ── J6
PC13 7 ── no-connect (ES0392 2.2.30);  every other spare pin ── J7 (PA8 = MCO1)
```

**On the board, the 100 nF on +3V3 are not where the labels say:** C1 sits at VBAT pin 6 and C12 at VDD pin 27 (the schematic note has C1–C5 on the VDD pins and C12 on VBAT). Same net, same part, so it doesn't matter electrically: every +3V3 pin (6, 11, 27, 50, 75, 100) has a 100 nF within 3.4 mm.

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| C1–C5, C12 | 100 nF X7R 0603 | One per VDD pin + VBAT: "N × 100 nF" | ✅ [ST-DS Fig 15] |
| C6 | 4.7 µF X5R 0805 (same part as C18) | VDD bulk, "+ 1 × 4.7 µF"; also covers the internal VDDLDO | ✅ [ST-DS Fig 15] |
| C7, C8 | 2.2 µF X5R 0603 | VCAP: C_EXT 2.2 µF ±20 %, ESR < 100 mΩ. LDO only: this package has no SMPS | ✅ [ST-DS T124] |
| FB1 | 100 Ω @ 100 MHz, 800 mA | Keeps digital noise out of VDDA. Same rail as VDD, so VDDA can never come up first (the sequencing rule in Gotchas) | 🔶 common practice; ST doesn't require it |
| C9, C10, C11 | 1 µF + 2 × 100 nF | VDDA/VREF+ joined: "1 µF // 100 nF" | ✅ [ST-DS Fig 43] |
| VBAT → +3V3 | — | VBAT is 1.2–3.6 V; a 4.2 V cell would exceed it. +3V3 is up whenever a cell is fitted (RT8059 has no EN), so the RTC loses nothing | ✅ [ST-DS §3.5.1] |
| C13 | 100 nF | NRST filter. The internal pull-up is weak (30–50 kΩ), so **the cap belongs at the pin**: moved 2026-11-28 from 14.3 mm away to 2.1 mm (pad at (136.1, 67.3), stub from pin 14, GND via at (137.7, 68.25)) | ✅ [ST-DS T162, Fig 76] |
| R1, JP1 | 10 kΩ; copper jumper | Boot from flash; short JP1 at reset for ROM USB DFU | ✅ [ST-AN2606 T145] |
| Y1, C14, C15 | 8 MHz 5032, CL 20 pF; 30 pF C0G | C = 2 × (20 − 5 pF stray). gm_crit ≈ 0.51 mA/V vs 1.5 mA/V max (≈ 3× margin). The only Basic in-stock 8 MHz SMD crystal; USB doesn't use the HSE | ✅ [ST-DS T141], [ST-AN2867]; 🔶 stray |
| Y2, C16, C17 | 32.768 kHz, CL 12.5 pF; **10 pF** C0G | Part: Epson FC-135R (C6554955, ESR 50 kΩ max; was FC-135 C32346 at 70 kΩ until 2026-12-01). Deliberately light: correct 19 pF caps give gm_crit 1.54 µA/V (2.16 at 70 kΩ; needs High drive for margin). 10 pF → CL ≈ 8 pF, gm_crit ≈ 0.69 µA/V (0.96 at 70 kΩ), Medium-high drive (1.7 µA/V, ≈ 2.5× margin). Cost: ≈ 63 ppm fast (≈ 4–6 s/day), trimmed by RTC smooth calibration | ✅ [ST-DS T142]; 🔶 stray |
| ~~J1~~ | ~~Tag-Connect TC2030-NL~~ | **Removed 2026-11-30** to free U1's fan-out (ROUTING_PLAN "U1 fan-out check"); J6 carries SWD + SWO + NRST | — |
| J6, J7, TP31–TP34 | Unfitted pads | SWD on jumper wires + USART1 console; every spare pin; VCAP/VDDA/VBAT_SENSE/GND test points (BOM_DRAFT block 11) | ✅ |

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
| PC13, PC14, PC15 | Backup-domain pins: **3 mA** (V_OL ≤ 0.4 V at 3 mA), **≤ 2 MHz**. PC13 is **unused** (KeyRow7 moved to PC1 on 2026-11-28, ES0392 2.2.30); PC14/PC15 are the LSE | [ST-DS T159; 2 MHz limit in the VBAT-mode GPIO note, rev Y §6] |
| Input thresholds | V_IL ≤ 0.3 × VDD, V_IH ≥ 0.7 × VDD (CMOS); hysteresis 250 mV | [ST-DS T157] |
| Per-pin and total supply current | 100 mA per VDD/VSS pin, 620 mA total | [ST-DS T120] |
| Supply current (sizing the buck) | Run at 480 MHz from ITCM, peripherals off: **148 mA typ**, 226 mA max at TJ 25 °C (peripherals add more) | [ST-DS T129, T137] |
| Stop mode current | **≈ 1.3 mA typ** at 25 °C (SVOS5, flash off), **up to 6.3 mA max at 25 °C** (42.5 mA max at 85 °C; corrected 2026-11-29, §9). Standby with backup SRAM + RTC: ≈ 4.3 µA typ [ST-DS T135], the option in §9 Firmware rule 3. That's far more than the F429; it sets standby battery life (≈ 1 month per 1000 mAh: ~2–3 months on the frozen ~2000–2500 mAh cell, REV1_SCOPE) | [ST-DS T133] |

### Timing

| Item | Value | Source |
|---|---|---|
| Reset release after BOR0 | 377 µs typ (t_RSTTEMPO) | [ST-DS T126] |
| NRST | Pulses < 50 ns filtered; ≥ 300 ns guaranteed to reset | [ST-DS T162] |
| HSE start-up | 2 ms typ | [ST-DS T141] |
| LSE start-up | 2 s typ: don't block boot on it | [ST-DS T142] |
| HSE oscillation margin | Crystal g_m,crit must stay below **Gm_crit,max = 1.5 mA/V**. This design: ≈ 0.51 mA/V (C0 = 5 pF max) | [ST-DS T141], [ST-AN2867] |
| LSE oscillation margin | Gm_crit,max 0.5 / 0.75 / 1.7 / 2.7 µA/V for drive Low / Medium-low / Medium-high / High. This design: ≈ 0.69 µA/V (FC-135R, 50 kΩ) → Medium-high | [ST-DS T142], [ST-AN2867] |
| ADC source impedance | **R_AIN ≤ 1150 Ω at 12 bits**; the minimum sampling time rises with R_AIN (T185). Higher-impedance sources (battery divider 50 kΩ, CC 10 kΩ) need a **hold capacitor** at the pin and a slow sample rate | [ST-DS T184, T185] |
| FMC → ILI9341 | See section 8: write cycle ≥ 66 ns and data hold ≥ 10 ns, so the FMC kernel clock runs at ≈ 80 MHz (≤ 100 MHz), not HCLK3; reads ≈ 7× slower | [ILI §18.3.1], [ST-DS T165] |

### Gotchas

- **Power sequencing:** while VDD < 1 V, VDDA (and VDD33USB) must stay below VDD + 300 mV **[ST-DS §3.5.1, Fig 3]**. Feeding VDDA from the same +3V3 through a ferrite satisfies this. Never give VDDA its own regulator that can come up first.
- **USB supply:** on LQFP100, VDD33USB is bonded to VDD **[ST-DS Fig 5 revision note]**. Firmware must still enable the USB supply (PWR_CR3 USB33DEN, USB regulator bypassed) **[ST-RM0433 PWR]**. USB needs VDD33USB ≥ 3.0 V **[ST-DS T122]**: true at 3.18 V (3.07 V worst case), but not on a sagging battery.
- **VBUS sensing:** OTG_FS VBUS detect would use PA9, which here is the debug UART. Disable VBUS sensing in firmware and use the charger's VBUS_GD status bit (read over I²C after an INT on PB5) as "USB present" instead.
- **Silicon revision:** check DBGMCU_IDCODE REV_ID at boot. Run at 400 MHz until the board is known to carry rev V **[ST-DS T123]**.
- **USB DFU (confirmed):** the ROM bootloader runs USB DFU on PA11/PA12 (OTG_FS, forced device mode, "no external pull-up resistor is required"). It runs from the HSI at 64 MHz with **HSI48 + CRS for USB, so no HSE is needed** (V13.3 "switch USB clock input from HSE to HSI48 with CRS") **[ST-AN2606 Table 145, Table 146]**. Entry: BOOT0 = 1 with BOOT_ADD1 at its default 0x1FF0 (Pattern 10), i.e. JP1 shorted at reset, or a firmware jump to 0x1FF09800 (the app's stack pointer must be below RAM end − 16 bytes). Traps on this board:
  - **PB15 must never be pulled to GND** ("user cannot connect to BL interfaces", every version up to V9.2). PB15 is spare: keep it free of pull-downs.
  - While it listens, the bootloader also probes USART1 (PA9/PA10 and PB14/PB15), USART2 (PA2/PA3), USART3 (PB10/PB11), I2C1 (PB6/PB9), I2C3 (PA8/PC9) and SPI1–4 as a slave: SPI1 PA4–PA7, SPI3 PA15/PC10–PC12, **SPI4 PE11–PE14 (= display DB8–DB11)**, with each MISO driven whenever that SPI's NSS reads low **[ST-AN2606 T145; ST-RM0433 SPI]** (re-read 2026-11-30). Harmless here: R15 keeps the flash deselected (PB6 = I2C1 SCL, PC9 = I2C3 SDA, PC10 = SPI3 SCK are QSPI lines) and **R29 keeps the panel deselected** (§8), so nothing answers PE13. **Keep the Pi off** in DFU (R14 already holds PI_EN low): a Pi sending 0x7F on PA3 would capture the bootloader on USART2. The same goes for a USB-UART adapter on the debug header J6 (USART1, PA9/PA10): leave it idle while entering DFU. On V9.1 PB14 (KeyCol5) is also driven as USART1 TX; harmless here because the keypad rows float while the bootloader runs.
  - Bootloaders older than V9.1 (0x91) lock PWR_CR3, which holds USB33DEN and the supply config, until a power-off/on. After a DFU session on such a part, cut power (ship mode) if the app can't set PWR_CR3. Read the version with `STM32_Programmer_CLI` or `dfu-util -l` on the first board.
  - **V9.0 (0x90) needs one extra reset after every power-on** before any bootloader interface connects (ST's workaround is a pull-up on PA11, i.e. on D−, which a full-speed device can't have) **[ST-AN2606 T146]** (found 2026-12-01). Symptom: JP1 bridged, USB plugged in, no DFU device. Fix on this board: with power still on, touch **J6 pin 4 (NRST) to J6 pin 8 (GND)** for a moment; there is no reset button.
  - **V9.1 (0x91): erasing a bank 2 sector returns before the erase has finished**, and the next flash command can hang **[ST-AN2606 T146]** (found 2026-12-01). On the VG, bank 2 is 0x08100000–0x0817FFFF (next bullet), so any image over 512 KB hits it. Workaround: flash bank 2 in its own step with a pause (≥ 3.6 s per sector, [ST-DS T53]), or flash over SWD (J6). Fixed in V9.2.
  - **The VG's 1 MB isn't contiguous:** bank 1 is 0x08000000–0x0807FFFF and bank 2 is **0x08100000–0x0817FFFF**, with a 512 KB hole between them **[ST-RM0433 Table 16, Fig 6 note 1]** (found 2026-12-01). An ≈ 820 KB image linked in one piece from 0x08000000 runs into the hole: the linker script needs two flash regions and has to place ≈ 300 KB of code or const data in bank 2 by hand. The VIT6 (2 MB) has no hole. Flash a split image as an ELF or HEX with STM32CubeProgrammer, or as a multi-element `.dfu` file with `dfu-util`, never as one `.bin`.
  - **JP1 sits in the FFC corridor** (152.0, 57.0): bridge it (tweezers, or a solder blob for bring-up) before the display cable goes in. With JP1 soldered shut, every power-up enters DFU; `dfu-util … :leave` then starts the app only if its initial stack pointer is ≥ 16 bytes below RAM end (above).
- **Analog pins:** PC2_C and PC3_C are analog-only switches. Keep digital signals off them **[ST-DS pin table]**.
- **HSE load capacitors:** C = 2 × (CL − C_stray). With CL = 20 pF and C_stray ≈ 5 pF (assumed), that's 30 pF. Keep the crystal within ~5 mm of the pins, and put a ground guard under it with no other traces **[ST-AN2867 layout section]**. As built (2026-11-28, `route/route_crystals.py`): both crystals on B.Cu over solid In4 GND, pin-to-pad ≈ 5–6 mm, C2's GND pad + via between the LSE and HSE fans, no other B.Cu signal in the area (pins 10 and 14–16 fan inward under U1).
- **Errata (ES0392 Rev 16, read 2026-11-28)** that touch this board. Status per revision is Y/W · X · V-and-later; A = workaround, N = none, − = fixed **[ST-ES0392 Table 3]**:
  - **2.2.30 PC13 transitions disturb the LSE** (N · N · N, every revision, LQFP and VFQFPN only): "the LSE crystal oscillator clock frequency can be incorrect when PC13 is toggling in input or output … Avoid toggling PC13 when LSE is used." **Done 2026-11-28: KeyRow7 moved from PC13 to PC1 (pin 16)**; PC13 is a no-connect and firmware leaves it in analog mode.
  - **2.2.15 LSEDRV bits swapped** (A · − · −, rev Y only): on rev Y, LSEDRV = 01 gives Medium-high and 10 gives Medium-low. Firmware reads REV_ID (DBGMCU_IDC) and writes **01 on 0x1003, 10 on everything else** to get Medium-high. Writing 10 on a rev Y part gives Medium-low (0.75 µA/V), barely above this design's 0.69 µA/V: the LSE may not start reliably.
  - **2.2.3 CRS can't sync to USB SOF** (A · − · −, rev Y only). Workaround: sync the CRS to the LSE. On rev Y, USB's HSI48 accuracy then depends on the LSE (≈ 100 ppm here, far inside USB FS's ±2500 ppm), and so on 2.2.30 as well.
  - **2.2.13 OTG_FS PHY drive limited** (N · − · −, rev Y only): keep the load on PA11/PA12 under 5 mA. True here (U6 ESD clamp and the cable only).
  - **2.2.21 no 480 MHz** on rev Y/W (VOS0 missing): 400 MHz max. Matches the 400 MHz rule above.
  - **2.2.25 spurious LSE CSS flag** after ESD in VBAT mode (P on all): VBAT is tied to +3V3 here, so the part never runs in VBAT mode. Don't enable LSE CSS (also avoids 2.2.11 and 2.2.20).
  - **2.9.8 ADC3 near the LSE**: only PF3–PF10, which LQFP100 doesn't have. Not applicable.

### Placement and routing (board file, 2026-11-28)

| Item | As placed | Status |
|---|---|---|
| U1 | Back, (126.5, 66.0), 180°: pins 1–25 face +x (crystals, NRST, VDDA), 51–75 face the board edge. Kept top-left; the way back to a top-middle U1 is in ROUTING_PLAN "Decision: U1 stays top-left". Sits ≈ 2.5 mm into the FFC corridor | ✅ decided; ⚠️ cable check (with U5) |
| Decoupling | Every +3V3 pin has a 100 nF within 1.9–3.4 mm; VCAP caps 3.4/3.5 mm; VDDA caps 2.1–3.6 mm; C6 bulk 5.4 mm; FB1 8.3 mm (position uncritical) | ✅ |
| NRST | C13 at 2.1 mm (moved 2026-11-28) | ✅ |
| Crystals | Routed (`route/route_crystals.py`): both on B.Cu over solid In4 GND, ≈ 5–6 mm pin-to-pad, GND guard via between the LSE and HSE fans | ✅ |
| Core hookups | **Routed 2026-11-30** (`route/route_mcu_core.py`, ROUTING_PLAN "Stage 4"): every VDD/VSS pin to its cap and the planes; VDDA (C10/C11/C9 → FB1 → TP32) with VSSA (pin 19) on its own short return to C13's GND via; VCAP 48 ↔ 73 on In3 (DS12110 Fig 15) plus TP31; BOOT0 → R1 and → JP1 on In2; SWD, SWO, NRST, USART1 → J6. C3/C4/C5/C7/C12 turned so no hookup crosses another | ✅ |
| Still unrouted | FMC/display (stage 5), QSPI (6), keypad (7), the rest incl. J7 spares and VBAT_SENSE (8) | stages 5–8 |

**Routing rules round U1** (ROUTING_PLAN; stage 4 done 2026-11-30, its own rules are in ROUTING_PLAN "Stage 4"): pins 15–18 (VBAT_SENSE, KeyRow7, PC2_C, PC3_C) fan **inward** to vias under U1 (pins 10 and 14 already do); nothing else crosses the crystal area on B.Cu. No via at y > 68.76 in x 130.5–138.6 or 144.5–152.6 (SW22/SW23 keep-outs). **The real risk is fan-out, not position:** ≈ 20 signals leave pins 51–75 through a 4–6 mm strip that J1 also uses, and every through via must land in a gap between keypad pads. Mitigations, in order: count via sites in the gaps round U1; move KeyCol3–5 / KeyRow8–10 (plain GPIO) off pins 51–75; drop J1 (J6 carries SWD). **Checked 2026-11-30** (ROUTING_PLAN "U1 fan-out check"): 537 legal via sites at 1.1 mm pitch for 90 pins, so capacity is fine; the B.Cu escape fails one pin in the SW21 corner (pins 52–62) as the board stands and succeeds 90/90 with J1 removed. **J1 removed 2026-11-30** (user decision).

### Firmware (all the rules this chip creates)

1. **Read DBGMCU_IDC REV_ID at boot.** On rev Y (0x1003): ≤ 400 MHz (no VOS0), LSEDRV = **01** for Medium-high (10 on every other revision), CRS synced to the **LSE**, not USB SOF. Run at 400 MHz until rev V is confirmed.
2. **Never enable LSE CSS.** Leave **PC13 in analog mode**; never toggle it.
3. **USB:** set PWR_CR3 USB33DEN; clock from HSI48 + CRS; disable OTG_FS VBUS sensing (PA9 is the debug UART); "USB present" = BQ25895 VBUS_GD.
4. **FMC region Device / non-cacheable in the MPU**, or the M7 merges or reorders display writes.
5. **ADC:** CC and battery sources sit behind hold caps; sample slowly (CC no faster than every ~10 ms).
6. **Stop draws ≈ 1.3 mA typ, up to 6.3 mA:** either use Standby for Off or, after a long time in Stop, drop to ship mode (both open; §9 Firmware rule 3).
7. **DFU traps:** never pull PB15 low; keep the Pi (PI_EN low) and any UART on J6 quiet; on a bootloader older than V9.1, PWR_CR3 stays locked until a power cycle.
8. **Keypad:** drive all rows low before Stop so any key wakes it (EXTI10–14 on the columns); KeyRow7 is on PC1.

### Still to verify ⚠️

1. **Silicon revision** of the delivered parts (REV_ID on the first board): sets 400 vs 480 MHz and the rev Y workarounds. **First board (2026-12-09): REV_ID 0x2003, rev V** (DEV_ID 0x450); HSE 8 MHz and LSE both start (LSE ready 22 ms after boot). The CRS syncs to USB SOF once SYNCSRC = 11 (OTG_FS); the first firmware used 10 (OTG_HS) and never synced (docs/GOTCHAS.md #24).
2. **Crystal strays** (5 pF HSE, 3 pF LSE assumed): measure both frequencies through MCO1 (J7 PA8); set the RTC calibration from the LSE reading.
3. **ROM bootloader version** (**first board, 2026-12-09: 0x92 = V9.2**, neither V9.0 nor V9.1 trap applies; DFU enumerated first time with JP1 bridged) (step-by-step in [`FIRST_FLASH.md`](FIRST_FLASH.md); STM32CubeProgrammer, or the byte at 0x1FF1E7FE over SWD): V9.0 → extra NRST pulse after power-on and the PWR_CR3 lock; V9.1 → bank 2 erase workaround (Gotchas, DFU traps). **First-flash bring-up (simulated 2026-12-01):** no cell, JP1 bridged, USB-C data cable to the Mac; `dfu-util -l` should list 0483:df11 about 1.0–1.4 s after plug-in (most of that is the charger's 220 ms REGN delay plus 500 ms D+/D− timeout before SYS and +3V3 come up). A D± model of the routed pair (118 mm, 2 vias, 28–44 Ω driver, 4–20 ns edges, up to a 4 m cable, 20 pF host) stays monotonic, crosses at 1.65–1.68 V and peaks at +4.1 / −0.8 V worst case, inside USB 2.0 Fig 7-2's +4.6 / −1.0 V. The board changes the overshoot by < 10 mV; the cable and host capacitance set it.
4. **TP31 reads ≈ 1.0 V** at first power-up (VOS3 after reset; ≈ 1.2 V once firmware selects VOS1) (core LDO and VCAP caps OK) before trying SWD.
5. **FFC over U1:** the cable must clear the 1.6 mm LQFP in the corridor (same check as U5).
6. **Stock** at order time (65 orderable on 2026-11-28).

---

## 2. BQ25895: charger and power path

**Role:** charges the single-cell LiPo from USB (switching buck, 1.5 MHz) and generates SYS (NVDC power path). Its 5 V OTG boost on PMID is **not used** since 2026-11-28: the Pi has its own boost from SYS (§4, BOM correction 11). It also has a built-in ADC (VBUS, VBAT, SYS, TS, charge current) and a ship mode (true off). The firmware controls it over I²C at address **0x6A** **[TI-BQ5 §8.2.16]**.

**What this section is:** the single place for the charger and its support circuit, written up as a subsystem (like §1 and §10) on 2026-11-28, from the netlist, the board file and a re-read of SLUSC88**C** (TI's current PDF, October 2022; downloaded and searched on 2026-11-28). Part numbers and prices stay in BOM_DRAFT block 2; the ON key in §9; the USB-C side in §10; the Pi switch in §4. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **RT9471 → BQ25601 → BQ25895** (PARTS_VERIFICATION "Charger alternatives"). The RT9471GQW was out of stock. The BQ25601 was a pin-compatible drop-in. The **BQ25895** replaced it on 2026-11-27 (BOM correction 8) because the Pi Zero 2 W became a firm plan: its **built-in 3.1 A boost on PMID** replaced the separate RT4812 boost, and it adds a **built-in ADC** (VBAT, SYS, VBUS, TS, charge current) for free.
- **The price of that choice:** a new pin-out (no PSEL or PG), D+/D− detection that has to be switched off (the STM32 owns USB data), and a register map where several defaults are unsafe for this board (2.048 A charge, boost on in the register, 500 kHz boost). All are handled by firmware rules below.
- **The boost turned out to be the wrong source for the Pi** (2026-11-28, BOM correction 11). It is built to power a USB peripheral through the port, so PMID switches between VBUS and the boost, and 5 V drops out for ~30–40 ms at every plug/unplug (TI E2E reports ~30 ms; a Hackaday build measured 38 ms with the rail at ~3.6 V, which shut its Pi down). It may also drive the USB-C VBUS pin (§10 item 6). The charger stays (its power path, ADC and ship mode are what this board needs); the Pi gets U8 (§4), and the OTG boost stays off. Alternatives looked at: PARTS_VERIFICATION.md "Pi 5 V: separate boost from SYS".
- **Stock:** 5,909 at JLCPCB (2026-11-28), $1.73, Extended.

### Circuit (from the netlist, 2026-11-28) ✅

```
J2 VBUS ── C18 4.7 µF ── VBUS 1 ══RBFET══ PMID 23 ── C19, C30 2 × 22 µF ── TP7   (C31 and the Pi switch removed 2026-11-28)
                                  SW 19/20 ── L1 1 µH ── SYS 15/16 ── C22 22 µF (at U2), C23 22 µF (on the In3 trunk, ≈ 6 mm) ── TP1
                                     │                     └── In3 trunk (3.4 mm to U8's tap, 2.0 mm on to the buck) ── U3 buck (C26, C32), U7/C37 backlight, J4 46/47, U8 Pi boost (§4)
BTST 21 ── C21 47 nF ── SW;  TP10 on SW
BAT 13/14 ── C24 10 µF ── J3 pin 1 (cell +), R20 (VBAT_SENSE divider, block 7), TP2
REGN 22 ── C20 4.7 µF;  REGN ── R2 68 k ── TS 11 ── R3 100 k ── GND;  TP8 (REGN), TP9 (TS)
ILIM 10 ── R4 120 Ω ── GND
QON 12 ── SW101 (ON key) ── GND;  D2 1N4148W, anode PA0 (KEY_POWER, U1 22), cathode QON;  TP3
SCL 5 / SDA 6 ── R8 / R9 10 k to +3V3 ── PB8 / PB9 (U1 95 / 96);  TP12 / TP13
INT 7 ── R6 10 k to +3V3 ── PB5 (U1 91);  TP14
OTG 8 ── R7 100 k to GND ── PB7 (U1 93);  TP15
STAT 4 ── D1 red (cathode) ── R5 1 k ── +3V3;  TP11
CE 9, PGND 17/18, EP 25 ── GND;   D+ 2, D− 3, DSEL 24 ── no-connect
```

The netlist matches BOM_DRAFT block 2 part for part (values, footprints, pin ends of D1 and D2, pull-up rails).

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| C18 | 4.7 µF X5R 25 V 0805 | TI asks for 1 µF on VBUS; it's also the only capacitance at the USB-C VBUS pin, and USB requires 1.0–10 µF across 0–5.25 V. 4.7 µF stays ≈ 3 µF at 5 V | ✅ [TI-BQ5 T6-1], [USB2 Device Capacitance ECN]; §10 |
| C19, C30 | 2 × 22 µF X5R 25 V 0805 | PMID: **≥ 8.2 µF without OTG**. 44 µF nominal, ≈ 20 µF effective at 5 V. 25 V because PMID sees VBUS. C31 removed 2026-11-28 (the 40/60 µF figures are for the OTG boost, now unused), which also halves what the RBFET switches onto VBUS at attach (§10 Safety) | ✅ [TI-BQ5 T6-1] |
| C20 | 4.7 µF X5R 25 V 0805 | REGN: 4.7 µF, ≥ 10 V rating | ✅ [TI-BQ5 T6-1] |
| C21 | 47 nF X7R 0603 | BTST bootstrap | ✅ [TI-BQ5 T6-1] |
| L1 | FNR4030S 1 µH, Isat 5.7 A, 18 mΩ | TI recommends 1 µH. Peak 2.37 A charging at the 2.048 A default. (Boosting, which needed 1.5 MHz to keep the peak off saturation, no longer happens.) Same part as L3 (§4) | ✅ [TI-BQ5 §9.2.2.1, §9.2.2.3]; footprint ✅ PARTS_VERIFICATION |
| C22, C23 | 2 × 22 µF X5R 25 V 0805 (C45783) | SYS: "Connect a 20 µF closely to the SYS pin", "**minimum** of 20 µF". ≈ 25–28 µF effective at 4 V 🔶. C22 sits at pins 15/16; C23 is on the In3 SYS trunk above L1 (≈ 6 mm, one via). Were 10 µF 10 V 0603 (≈ 8–10 µF effective); changed 2026-12-01 (BOM correction 16). C32/C26 (at the buck) and C37 (at the backlight) add more on the trunk ≈ 80 mm away | ✅ [TI-BQ5 T6-1, §9.2.2.3] |
| C24 | 10 µF X5R 10 V 0603 | BAT: "Connect a 10 µF closely to the BAT pin". ≈ 5 µF effective; less critical, the cell itself is low impedance | ✅ [TI-BQ5 T6-1]; 🔶 |
| R2, R3 | 68 k / 100 k 1 % | **No NTC** (frozen decision 2): TS held at **59.5 % of REGN** (59.0–60.0 % worst case). Charge window V_HTF 47.75–48.75 % to V_LTF 72.75–73.75 %; during a charge V_TCO 44.25–45.25 % applies; boost window BHOT1 34.75 % to BCOLD0 77 %. ≥ 10 points of margin each side. Was 10 k / 10 k (TI Fig 9-14), only 0.75 points above V_HTF max; re-centred 2026-12-01 (BOM correction 15) | ✅ [TI-BQ5 §7.5 thresholds, re-read 2026-12-01] |
| R4 | 120 Ω 1 % | ILIM ceiling I = K_ILIM / R = **2.67 / 2.96 / 3.25 A**. The real limit is the lower of this and IINLIM. **Open ILIM = zero input current** | ✅ [TI-BQ5 §8.2.12, §7.5] |
| R5, D1 | 1 kΩ, red 0603 | STAT LED from +3V3: ≈ 1.3 mA while charging; blinks 1 Hz on a fault; off in ship mode (+3V3 is down) | ✅ [TI-BQ5 T6-1] |
| R6 | 10 kΩ | INT open-drain pull-up to +3V3 (256 µs pulses) | ✅ [TI-BQ5 T6-1] |
| R7 | 100 kΩ | **OTG pull-down**: the pin is the real boost switch, because OTG_CONFIG defaults to 1. The boost is unused, so PB7 stays low | ✅ [TI-BQ5 T6-1, §8.2.5] |
| R8, R9 | 10 kΩ | I²C pull-ups to +3V3, at the MCU end. The bus as routed is **168 mm (SCL) / 171 mm (SDA)** U1 → U2, mostly In2 (0.2 mm, 0.11 mm over In3): ≈ 23 pF of trace + pins, ≈ 6 vias and the test pads ≈ **35 pF** → rise time ≈ 0.85 × RC ≈ **0.30 µs**, right at fast mode's 300 ns limit, so 400 kHz isn't reliable 🔶. **Run it at 100 kHz** (1 µs allowed, ≈ 3× margin). Fast mode has no use here anyway: the traffic is a few registers per event, a watchdog kick and a gauge read every few seconds (a full 21-register dump ≈ 2 ms at 100 kHz), and the chip's own ADC takes up to 1 s per conversion. If 400 kHz is ever wanted, fit 4.7 kΩ. (Was "≈ 100 mm, ≈ 25 pF, 0.2 µs", an estimate from before routing; corrected 2026-12-01 from the board) | ✅ [TI-BQ5 T6-1]; 🔶 |
| D2 | 1N4148W | ON key → QON; blocks QON's pull-up (to BAT, or ≈ 5.8 V with VBUS) from reaching an unpowered PA0. Details in §9 | ✅ §9 |
| CE | tied to GND | Charging enabled in hardware; firmware stops it with CHG_CONFIG | ✅ [TI-BQ5 T6-1] |
| D+, D−, DSEL | no-connect | The STM32 owns USB data (§10); detection is switched off by firmware (AUTO_DPDM_EN = 0) | ✅ decision; ⚠️ power-up result (Gotchas) |

### Limits

| Item | Limit | Source |
|---|---|---|
| VBUS / PMID | −2 / −0.3 to **22 V absolute max**; operating **3.9–14 V**; input OVP 14–14.6 V (a 9 V or 12 V supply is accepted, but D+/D− are open so the charger never asks for one) | [TI-BQ5 §7.1, §7.3, §7.5] |
| SW | −2 to 16 V | [TI-BQ5 §7.1] |
| BAT, SYS | −0.3 to **6 V** | [TI-BQ5 §7.1] |
| SDA, SCL, INT, OTG, REGN, TS, CE, QON, D+/D− | −0.3 to 7 V; ILIM 5 V; **INT, STAT, DSEL sink ≤ 6 mA** | [TI-BQ5 §7.1] |
| Currents | Input ≤ 3.25 A, fast charge ≤ 5 A, discharge ≤ 6 A continuous (9 A peak for 1 s); BATFET OCP 9 A | [TI-BQ5 §7.3, §7.5] |
| Boost (OTG) | **Not used** (kept off by PB7 / R7). For reference: 4.55–5.55 V, default 5.126 V ± 3 %, ≥ 3.1 A, stops at VBAT 2.6–2.9 V | [TI-BQ5 §7.5 BOOST MODE] |
| VSYS_MIN | 3.5 V default (3.50–3.65 V), only while VBUS is present | [TI-BQ5 §7.5, §8.2.6.1] |
| VINDPM | Relative by default: VBUS at no load − **VINDPM_OS (500 mV)**, clamped ≥ 3.9 V. On a 5 V source the charger backs off its input current once VBUS sags to ≈ 4.5 V. This is the backstop if a port is weaker than the limit says | [TI-BQ5 §8.2.3.4, REG01] |
| Battery depletion | BATFET off at 2.15–2.5 V; **only VBUS brings it back** (then 100 mA below V_SHORT, precharge to BATLOWV) | [TI-BQ5 §7.5, §8.2.15.2] |
| Battery OVP | 104 % of VREG (≈ 4.38 V): charging stops | [TI-BQ5 §8.2.15.1] |
| Defaults at power-up | **I_CHG 2.048 A**, input limit 500 mA, OTG_CONFIG = 1, BOOST_FREQ = 500 kHz, watchdog 40 s, AUTO_DPDM_EN / ICO_EN / HVDCP_EN / MAXC_EN = 1, safety timer 12 h | [TI-BQ5 T8-4, REG00–REG07] |
| Battery drain from the charger | **32 µA typ / 60 µA max** (no VBUS, BATFET on, ADC off); **12 / 23 µA** in ship mode; **5 mA** while boosting with no load. The VBAT_SENSE divider (R20/R21, on the cell side of the BATFET) adds ≈ 21 µA at 4.2 V in every state, ship mode included | [TI-BQ5 §7.5 Quiescent]; BOM block 7 |
| Thermal | TREG 60–120 °C (default 120 °C); TSHUT 160 °C, 30 °C hysteresis | [TI-BQ5 §7.5, §8.2.13] |

### Timing

| Item | Value | Source |
|---|---|---|
| I²C | ≤ 400 kHz (run **100 kHz** here: the 170 mm bus is too slow for fast mode, and the traffic doesn't need it; see R8/R9) | [TI-BQ5 §7.6 f_SCL] |
| Plug-in sequence | REGN after 220 ms → poor-source check (30 ms at 30 mA; retries every 2 s) → VBUS_GD + INT → D+/D− detection (if AUTO_DPDM_EN; DCD timeout 500 ms) → VINDPM set + INT → buck starts; input held to ≤ 200 mA until SYS > 2.2 V | [TI-BQ5 §8.2.3] |
| Watchdog | 40 s default; on expiry the "by Watchdog" registers return to default, **including ICHG, OTG_CONFIG and BOOST_FREQ**. **Not** IINLIM, VINDPM, VINDPM_OS or the BATFET bits. ⚠️ **The datasheet contradicts itself on the rest** (re-read 2026-11-30): the register tables mark AUTO_DPDM_EN, ICO_EN, HVDCP_EN, MAXC_EN and SYS_MIN "by REG_RST" only, but §8.3.1 says *all* registers return to default except IINLIM, VINDPM, VINDPM_OS, BATFET_RST_EN, BATFET_DLY and BATFET_DIS. Assume the text: after an expiry everything else is default (Firmware rule 2) | [TI-BQ5 §8.3.1, REG02–REG07] |
| Safety timer | 12 h fast charge (5/8/12/20 h), 4 h below BATLOWV; **runs at half rate in DPM or thermal regulation** (TMR2X_EN) | [TI-BQ5 §8.2.7.6, REG07] |
| INT | Active-low **256 µs** pulse per event. Catch the edge (EXTI on PB5) | [TI-BQ5 T6-1] |
| Boost start | 30 ms after the boost is enabled (the source of the old Pi rail's plug/unplug gap; boost unused) | [TI-BQ5 §8.2.5] |
| Ship mode entry | **Immediately** on BATFET_DIS (default), or **10–15 s** later (t_SM_DLY) if BATFET_DLY = 1 | [TI-BQ5 §7.6, §8.2.10.1, REG09] |
| Ship mode exit | QON **high-to-low transition** held for t_SHIPMODE **1.25–2.25 s**, so only a hold of **≥ 2.25 s is certain** (tell users "hold ON about 3 s"); or plug in USB; or clear BATFET_DIS / REG_RST | [TI-BQ5 §7.6, §8.2.10.2] |
| System reset by QON | QON low **12–18 s** (no VBUS, BATFET_DIS = 0): BATFET off for 350–550 ms. Disabled by BATFET_RST_EN = 0 | [TI-BQ5 §7.6, §8.2.10.3] |
| ADC conversion | One-shot up to 1 s (CONV_RATE = 0) | [TI-BQ5 §7.6 t_CONV] |

### Gotchas

- **ILIM must have its resistor.** Left open, the input current limit is zero and the board can't charge or run from USB **[TI-BQ5 §8.2.12]**.
- **The default charge current is 2.048 A, and the watchdog restores it.** Set I_CHG first, then disable the watchdog (REG07 WATCHDOG = 00) or kick it within 40 s. Until firmware runs (flat battery, fresh board), the charger is in **default mode**: it charges on its own at up to 2.048 A, limited by the 500 mA input, with the 12 h timer **[TI-BQ5 §8.3.1]**. That's safe for a ~2000 mAh cell (≈ 0.25 C), and it's how the board comes back from a flat cell with no help from the MCU.
- **The boost is on by default in the register** (OTG_CONFIG = 1, and the watchdog restores it), so the **OTG pin is the real switch**: PB7 with a pull-down keeps it off. The board never uses it (2026-11-28): firmware keeps PB7 low.
- **D+/D− are left open, and detection runs once before firmware does.** AUTO_DPDM_EN defaults to 1, so at the first plug-in (or with a flat cell) the charger runs BC1.2 on floating pins. The likely result is "Unknown adapter" = **500 mA** 🔶: open pins don't look like a DCP short (3.25 A) or the 1.2 / 2.0 / 2.7 V divider levels (1–2.4 A), and the D− pull-down (14–25 kΩ) holds D− low **[TI-BQ5 T8-3, §7.5 D+/D− comparators]**. If it ever came out as DCP, R4 caps the input at 2.67–3.25 A, and VINDPM (≈ 4.5 V) stops it from collapsing a weak port. ⚠️ Read VBUS_STAT after plug-in on the first board. HVDCP/MaxCharge (9 V / 12 V requests) only run after a DCP result; firmware clears them anyway.
- **ICO is on by default.** After a DCP result it hunts for the source's maximum current; with D+/D− open it shouldn't run, but clear ICO_EN so the input limit is exactly what firmware sets from CC **[TI-BQ5 §8.2.4]**.
- **No PG pin.** "USB present" comes from VBUS_GD / VBUS_STAT over I²C after an INT.
- **SYS ≠ 3.5 V on battery** (see Power tree).
- **No NTC means no temperature protection** while charging. TREG (die temperature) still works.
- **The board runs with no cell fitted** ("instant-on works with no battery", feature list): useful on the bench. Expect STAT and the charge status to cycle (charge, terminate, recharge) with nothing on BAT; that's normal without a cell.
- **QON is wired to the ON key** (§9). A 12–18 s hold on battery resets SYS: don't use long-press ON for anything at 12 s or more.

### Placement and routing (board file, 2026-11-28)

All on B.Cu, in the bottom-right corner between J2 (USB-C) and J3 (cell). Distances are pad-to-pad on the same net.

| Item | As placed | Status |
|---|---|---|
| U2 | (170.7, 151.6), 180°; EP with nine 0.3 mm thermal vias (0.56 mm pads; 0.2 mm until 2026-12-01, enlarged to avoid JLCPCB's 4-wire Kelvin test) into In1/In4 | ✅ routed (stage 2) |
| PMID caps | C19 1.9 mm, C30 3.9 mm from pin 23, in a column on a B.Cu pour; returns through 3 vias to In4 directly under the pour (1.05 mΩ). C31 (6.0 mm) and the pour's arm to Q1 removed 2026-11-28 | ✅ TI rule 1 |
| SW node | B.Cu pour over pins 19/20, C21 and L1 pad 1 only (≈ 6 × 1.5 mm); L1 3.1 mm from pin 16 on its SYS side | ✅ TI rule 2 |
| SYS / BAT caps | C22 ≈ 2.1 mm, C24 ≈ 2.7 mm from their pins; C23 ≈ 6 mm via the In3 trunk (2026-12-01, BOM correction 16) | ✅ TI rule 3 (C22) |
| REGN, BTST, ILIM | C21 1.5 mm, R4 1.4 mm, **C20 4.8 mm** (pin 22 runs up past C21) | ✅; C20 is the furthest decoupling cap, accepted in the stage 2 review |
| TS divider | R2/R3 at (177.7–181.3, 157.8), 9.6–11.3 mm from pin 11, turned so the TS pads sit together; **not routed yet** (stage 8) | ⚠️ route TS short, away from SW |
| Control lines | SCL, SDA, INT, OTG, STAT, QON: **not routed** (stage 8). They can't go north on In2 (VBUS strip, VBAT block): escape on B.Cu to vias east or south of U2 (x 173–184, y 150.5–156) | stage 8 |
| Copper resistance | VBUS 13.5 mΩ (41 mV at 3 A, inner 0.5 oz), VBAT 4.3 mΩ, battery − 1.64 mΩ over 3 vias, SYS trunk 47 mΩ, ≈ 34 mΩ after the 2026-11-29 widening (≈ 18 mΩ charger → U8 tap on In3, ≈ 25 mΩ to L3 with the 1.2 mm B.Cu feed) | ✅ ROUTING_PLAN "Measured" |

**Three deviations from TI's layout list, all kept** (stage 2 review, 2026-11-28; the third from the charger control-line review, 2026-12-01): the analog grounds (C20, R4, R3) drop into the plane through vias instead of running to the PowerPAD by trace (rules 4/5; the ILIM offset is ≈ 1 mV of 0.8 V); In4/In3/In2 lie under the SW pour (rule 2; In4 GND is 0.1 mm under it and shields the other two, SW sees ≈ 8 pF); and **C20 (REGN) is ≈ 5.2 mm of 0.2 mm trace from pin 22** (rule 6 and the pin table ask for "close to the IC"; REGN feeds both gate drivers [TI-BQ5 §8.2.3.1]). The trace runs over In4 GND 0.1 mm below, so the loop is ≈ 1.5 nH against ≈ 0.5 nH for an ideal placement: a gate-drive spike dips REGN by ≈ 0.1–0.2 V on 5 V 🔶. C20 can't move closer without crowding C21 (BTST, rule 6) or C19/C30 (PMID, rule 1). Its 2.1 mm run beside the SW pour at 0.2 mm couples ≈ 0.04 pF, < 0.1 mA into 4.7 µF: negligible. **Keep In4 solid under the charger** (x 160–180, y 140–158) in later stages.

**Heat:** U2 loses ≈ 0.5 W charging at 1 A, and the 0.5 oz inner planes spread heat poorly. Measure on the bench; lower TREG or ICHG in firmware if it runs hot.

### Firmware (all the rules this chip creates)

Run in this order at start-up, before anything else on I²C1 (PB8/PB9, **100 kHz**):

1. **ICHG first:** ≤ 0.5 C of the cell. For the frozen ~2000–2500 mAh cell that allows 1.0–1.25 A; **start at 500 mA** and raise it only after the heat check on the bench. VREG 4.208 V default; keep VSYS_MIN 3.5 V.
2. **Watchdog:** disable (REG07 WATCHDOG = 00), or kick WD_RST well inside 40 s. On expiry, ICHG, OTG_CONFIG and BOOST_FREQ go back to their unsafe defaults, and per §8.3.1 possibly the detection bits too (Timing, watchdog row). **If WATCHDOG_FAULT (REG0C bit 7) is ever seen set after start-up, re-run this whole list from rule 1.**
3. **Detection off:** clear AUTO_DPDM_EN, HVDCP_EN, MAXC_EN and ICO_EN (REG02 bits 0, 3, 2, 4).
4. **Input limit from CC** (§10): Default → 500 mA (and 100 mA until USB enumerates, 2.5 mA / EN_HIZ in suspend); 1.5 A advertisement → 1.5 A; 3 A → up to 3.0 A (R4 caps it at 2.67 A worst case). Follow changes while attached. Pi, SYS and charging share this limit.
5. **Boost (OTG): never used.** Keep PB7 low. (The Pi's 5 V is U8, §4, switched by PB0.)
6. **INT on PB5 (falling edge):** read REG0B (status) and **REG0C (faults) twice**: the first read returns the latched fault, the second the present state.
7. **Ship mode for storage off:** read-modify-write REG09: BATFET_DLY = 1, then BATFET_DIS = 1; save state and blank the display within 10 s. Leave BATFET_RST_EN = 1 (the 12–18 s hard reset).
8. **ADC:** one-shot (CONV_START) when needed, or 1 s continuous only while the screen is on; it costs current.
9. **Keep OTG (PB7) low always.** PI_EN (PB0) follows the Pi rules in §4 "Firmware".

### Still to verify ⚠️

1. **VBUS_STAT after the first plug-in** (D+/D− open): expect "Unknown adapter" or SDP, 500 mA. **First board, Mac USB-C port (2026-12-09): Unknown adapter, 500 mA**, as expected. With no cell, STAT (D1) flickers fast: the charger cycles between charge and done with nothing to charge. While it does, a one-shot ADC conversion never finishes (CONV_START also stays high "during input source detection", REG02): with charging off it finishes (VSYS 3664 mV, VBAT 0). Re-check with a cell. Also on a 1.5 A and a 3 A USB-C charger.
2. **SYS capacitance:** fixed 2026-12-01 (C22, C23 → 22 µF 0805, BOM correction 16). **Bench:** scope SYS ripple at C22 and a load step (e.g. backlight on, Pi boost on) for ringing.
3. ~~Boost on PMID under load~~: moot, the OTG boost is not used (2026-11-28). The Pi rail's bench check is in §4.
4. ~~Is VBUS live while the boost runs?~~ Moot for the same reason (§10 item 6).
5. **TS:** TP9 should read ≈ 59.5 % of TP8 (REGN) with VBUS present; no NTC faults (REG0C NTC_FAULT) at charge start. **First board, no cell (2026-12-09): the charger's ADC reads TS 59.59 % of REGN, REG0C 0x00** (no fault). Re-check at charge start with a cell.
6. **Heat:** U2 case temperature charging at 1 A; set ICHG from it.
7. **Ship mode:** current draw (12 µA typ) and the exit hold time on the real ON key.
8. **Thermal vias:** confirm JLCPCB fills and caps U2's in-pad vias on the order.

---

## 3. RT8059: 3.3 V buck

**Role:** steps SYS (2.15–4.4 V) down to +3V3 for the MCU, QSPI flash, panel logic (VCI/VDDI, through the FFC) and the debug/spare headers. 1.5 MHz, 1 A, 100 % duty (pass-through when SYS gets close to 3.15 V). **It has no enable:** EN is tied to SYS, so +3V3 is up whenever the cell is fitted or USB is in, and only ship mode or pulling the cell turns it off.

**What this section is:** the single place for the 3.3 V supply, written up as a subsystem (like §1, §2, §4 and §10) on 2026-11-29, from the netlist, the board file (KiCad Python API) and a full re-read of DS8059-04 (local copy `RT8059Buck.pdf`) and the SXN inductor sheet (`SMNR4020-2.2UH_SXN.pdf`). Part numbers and prices stay in BOM_DRAFT block 3. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **Inherited, then re-checked.** The RT8059 came from the first power plan (old `docs/PCB_DESIGN.md`) and survived every revision since: 1-cell Li-ion input range (2.8–5.5 V), 1 A against a ≤ 0.45 A load, **100 % duty** (low-dropout mode, so +3V3 tracks SYS on a low cell instead of collapsing), internal compensation, no Schottky, TSOT-23-5. Six parts round it, all Basic except L2.
- **Not researched:** alternatives. Nothing about this rail has pushed for one; the part's weak points (±3 % output accuracy, no published light-load behaviour, typ-only current limit) are covered below and in "Still to verify".
- **Stock:** 39,055 at JLCPCB, $0.17, Extended (BOM_DRAFT block 3).

### Circuit (from the netlist and board file, 2026-11-29) ✅

```
SYS (In3 trunk, 2.0 mm) ── 2 vias ── B.Cu pour ─┬─ C32 10 µF ─┐
                                                 ├─ C26 4.7 µF ┤ GND (B.Cu pour)
                                                 ├─ TP1        │
                                                 └─ VIN 4 ─┐   │
SYS ── via ── In3 0.3 mm ── via ── EN 1 ─┐                 │   │
                                          U3 RT8059     GND 2 ── 0.3 mm under the body ──┘
                                          LX 3 ── SW_3V3 ── L2 2.2 µH ── +3V3 (B.Cu pour) ─┬─ C27, C28 10 µF ── GND vias
                                           │         └── TP19                              ├─ TP5
                                          FB 5 ── FB_3V3 ─┬─ R11 120 k ── GND via          └─ 3 vias ── In3 +3V3 plane ── U1, U5, J4 43/44 (panel), J6, J7 …
                                                          ├─ R24 0 Ω ── FB_MID ── R10 510 k ─┐
                                                          └─ C29 10 pF ─────────────────────┴─ +3V3 (via at 164.3, 65.8 into the In3 plane)
```

The board matches the netlist pad for pad (U3 1 SYS, 2 GND, 3 SW_3V3, 4 SYS, 5 FB_3V3; L2 1 SW_3V3, 2 +3V3). The divider's top (R10, C29) takes +3V3 **from the In3 plane** through its own via, west of U3 toward the MCU, not from the output caps; its bottom (R11) has its own GND via. So the loop regulates the plane, which is what the loads see.

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| U3 | RT8059GJ5, TSOT-23-5 | VIN 2.8–5.5 V, 1 A, 1.2–1.8 MHz, 100 % max duty; P-FET 0.28 Ω, N-FET 0.25 Ω (typ only); P-channel current limit 1.5 A typ | ✅ [RT-8059 EC] |
| L2 | SXN SMNR4020-2.2UH, 4 × 4 × 2 mm shielded, **2.2 µH ±20 %, DCR 0.040 Ω ±30 % (≤ 52 mΩ)**, rated 3.4 A max | The typical application's 2.2 µH. Ripple ΔI_L = V_OUT / (f L) × (1 − V_OUT / V_IN): **0.27 A** at SYS 4.4 V (1.5 MHz, 2.2 µH), 0.16 A at 3.8 V; worst case 4.4 V, 1.2 MHz, 1.76 µH → **0.42 A**. Peak at the 0.45 A worst-case load ≤ 0.66 A: a fifth of the rating, under the 1.5 A current limit. SXN gives one "rated DC current" without saying whether it's saturation or heating; at ≤ 0.66 A it doesn't matter | ✅ [RT-8059 Inductor Selection], [SXN p. 4]; corrected 2026-11-29 (was "40 mΩ max": the sheet says ±30 %) |
| C32 | 10 µF X5R 10 V 0603 | Input cap at VIN/GND (≈ 2 mm from both pins, under the package side). Counts toward the charger's ≥ 20 µF on SYS | ✅ [RT-8059 Layout] |
| C26 | 4.7 µF X5R 25 V 0805 | The typical application's C_IN. With C32: ≈ 9 µF effective at 3.8 V 🔶 (datasheet 4.7 µF). Input RMS current I_OUT √(D(1 − D)) ≤ I_OUT / 2 ≈ 0.23 A, trivial for two MLCCs; input ripple ≈ 0.45 A × 0.25 / (1.5 MHz × 9 µF) ≈ 8 mV | ✅ [RT-8059 C_IN Selection] |
| C27, C28 | 2 × 10 µF X5R 10 V 0603 | The typical application's 10 µF C_OUT, doubled because a 10 V 0603 keeps ≈ 60 % at 3.15 V. Ripple ΔV ≤ ΔI_L (ESR + 1 / (8 f C)): with ≈ 12 µF here alone, **≈ 3 mV p-p** typ, ≈ 5 mV worst case (ESR ≈ 3 mΩ assumed 🔶). The rest of the rail adds ≈ 11 µF (see Gotchas) | ✅ [RT-8059 C_OUT Selection] |
| R10, R24, R11 | 510 k + 0 Ω / 120 k, 1 % | V_OUT = 0.6 V × (1 + 510/120) = **3.15 V typ, 3.007–3.298 V worst case** (±3 % output accuracy and 1 % resistors). R2 = 120 k is inside the required 60–300 kΩ; I_R2 = 5 µA inside 2–10 µA. R24 is a link, kept only because the routed copper runs R10 → R24 → FB | ✅ [RT-8059 Typical Application, EC]; BOM corrections 2, 9, 10 |
| C29 | 10 pF C0G | Feed-forward across R1 (R10 + R24): R1 × C1 = 5.1 µs, inside the required 3–6 µs | ✅ [RT-8059 Typical Application] |
| EN | tied to SYS | "Do not leave the EN pin floating." EN high ≥ 1.5 V, so it is on whenever VIN is above UVLO | ✅ [RT-8059 pin table, EC] |
| TP1, TP5, TP19, TP20 | test pads | SYS, +3V3, the switch node and GND, all within 10 mm of U3, for the bring-up scope checks | BOM block 11 |

### Limits

| Item | Limit | Source |
|---|---|---|
| VIN | **6.5 V absolute max**; operating 2.8–5.5 V. SYS never exceeds ≈ 4.4 V (it comes from the charger, not VBUS), so there's 2 V of margin | [RT-8059 Abs Max, Rec Op] |
| UVLO | 2.3 V, 0.2 V hysteresis (the sheet doesn't say whether 2.3 V is the rising or falling edge). Below 2.8 V the part is outside its operating range anyway | [RT-8059 EC] |
| EN, FB | ≤ VIN + 0.6 V | [RT-8059 Abs Max] |
| LX | −0.3 to VIN + 0.3 V (−5 to 7.5 V for < 30 ns) | [RT-8059 Abs Max] |
| Output accuracy | **±3 %**, 0–1 A, **only for VIN ≥ V_OUT + I_OUT × R_DS(ON)** (note 6): ≈ 3.21 V at 0.2 A. Includes V_REF 0.588 / 0.600 / 0.612 V | [RT-8059 EC, note 6] |
| FB input current | ±50 nA max, **tested at V_FB = VIN** (a leakage test). Through R1 = 510 k that's up to ±25 mV at the output, not in the 3.007–3.298 V figure (see Gotchas) | [RT-8059 EC] |
| Output range | V_REF to VIN − 0.2 V (by design) | [RT-8059 EC, note 5] |
| Dropout | At 100 % duty, +3V3 ≈ SYS − I × (0.28 Ω P-FET + ≤ 52 mΩ L2 + ≈ 34 mΩ SYS trunk) ≈ SYS − 0.37 Ω × I. **+3V3 leaves 3.15 V at SYS ≈ 3.22 V (0.2 A) / 3.31 V (0.45 A)** and reaches the USB floor of 3.0 V at SYS ≈ 3.07 / 3.17 V. The 0.28 Ω is typ only; it rises with temperature | 🔶 from [RT-8059 EC], [SXN p. 4], ROUTING_PLAN "Measured" |
| Current limit | P-channel 1.5 A **typ** (no min or max; ≈ flat over temperature in the typical curve). The 1 A rating has no guaranteed limit behind it | [RT-8059 EC, Typical Characteristics] |
| Frequency | 1.2 / 1.5 / 1.8 MHz | [RT-8059 EC] |
| Thermal | θ_JA 255 °C/W (JEDEC 51-3 single-layer board); recommended T_J ≤ 125 °C; shutdown 150 °C typ (no hysteresis given) | [RT-8059 Abs Max, Rec Op, EC] |
| Quiescent | 78 µA typ, **measured with V_FB = V_REF + 5 %, i.e. not switching**; shutdown 0.1 / 1 µA (never used here: EN is tied high) | [RT-8059 EC] |

### Timing

| Item | Value | Source |
|---|---|---|
| Start-up | Internal soft start, time not specified. The "Power On from EN" curve (V_OUT 1.2 V, 1 A load) rises in ≈ 0.1–0.15 ms 🔶 (read off the 500 µs/div plot). Here EN follows SYS, so +3V3 starts when SYS passes UVLO: cell inserted, ship-mode exit, or USB plugged in with no cell (SYS at VSYS_MIN ≈ 3.65 V) | [RT-8059 Typical Characteristics] |
| Turn-off | Only when SYS falls (ship mode, cell removed, BATFET opening at 2.15–2.5 V). +3V3 decays on its load; the STM32's BOR/PDR handles the reset | [TI-BQ5 §7.5], [ST-DS T126] |
| Load transient | Typical curve: 0.1 → 1 A step at V_OUT 1.2 V gives ≈ 75 mV undershoot, recovering in a few tens of µs 🔶 (read off the plot). Here the steps are smaller (MCU clock and peripheral changes, ≈ 0.1–0.3 A) and the rail has ≈ 2× the datasheet's capacitance | [RT-8059 Typical Characteristics] |
| Switching | Fixed 1.5 MHz PWM; at light load the synchronous rectifier turns off (discontinuous PWM). The sheet doesn't say whether it skips pulses at very light load | [RT-8059 General Description] |

### Gotchas

- **The old 100 k / 22.1 k divider was out of spec** (R2 below 60 kΩ) and gave 3.315 V, **above the panel's 3.3 V VCI/VDDI maximum** **[ILI §18.2.1]**. Don't "restore" it.
- **+3V3 has to sit at ≈ 3.15 V; there's almost no room either side** (BOM correction 10, 2026-11-28). The loads allow **3.0 V** (STM32 USB: VDD33USB = VDD on LQFP100, 3.0–3.6 V with USB in use **[ST-DS T122]**) to **3.3 V** (panel VCI/VDDI operating max **[ILI §18.2.1]**; absolute max 4.6 V). Nothing else needs more than 2.7 V (W25Q128 at ≤ 104 MHz **[WB §9.2]**; the QSPI clock is now recommended at ≈ 50 MHz, §5). The RT8059 guarantees its output only to **±3 %**, which includes V_REF ±2 % plus load/line regulation; with 1 % resistors the worst-case spread is ×1.097 against the window's ×1.100. Results: 330 k / 75 k → 3.09–3.39 V; 430 k / 100 k (correction 9) → 3.035–**3.329 V**; **510 k / 120 k → 3.007–3.298 V** (fitted). Don't move the setpoint without redoing this (3.10 V nominal → 2.96 V worst case, under the USB floor). Wider margin needs 0.1 % resistors. Measure TP5 on each board at bring-up.
- **The FB leakage isn't in that worst case (found 2026-11-29).** The sheet's ±50 nA FB current flows through R1 = 510 k: up to ±25 mV (±0.8 %), so the strict worst case is **≈ 2.98–3.32 V**. It is a leakage limit tested with FB pulled to VIN, and Richtek's own allowed divider (I_R2 down to 2 µA, where 50 nA would be 2.5 %) only makes sense if real FB current is far below it, so the true error is probably a few mV 🔶. Neither end is a damage risk (panel absolute max 4.6 V; a USB PHY a few mV under 3.0 V still works, out of spec). **Recommendation (open, ⚠️): keep the divider and measure TP5.** If a board reads outside 3.05–3.25 V, halving R1 and R2 (255 k / 60 k, C29 → 22 pF) halves the leakage error.
- **The low end is also the transient end.** At the worst static corner (≈ 3.01 V) any load-step dip goes under the 3.0 V USB floor; at the typical 3.15 V there's ≈ 150 mV of room. Another reason to measure TP5 on every board, and to scope a load step there.
- **Dropout on a low battery:** at 100 % duty +3V3 ≈ SYS − 0.37 Ω × I (Limits), so it starts to sag from SYS ≈ 3.2–3.3 V. The firmware's ~3.6 V low-battery cutoff stays ≥ 0.3 V above that. L2 was chosen for low DCR for this reason.
- **The buck is the "off" state's other load.** With no enable, the buck runs through Stop mode. Its 78 µA quiescent figure is for a non-switching part; at the ≈ 1.3 mA a stopped MCU draws, fixed-frequency switching losses could add a few hundred µA or more, and the sheet's efficiency curve stops at 10 mA. The standby estimate in §9 (≈ 1.3 mA + 32 µA) doesn't count it. ⚠️ Measure SYS current in "Off" at bring-up.
- **The buck runs cool; the MCU it feeds doesn't.** RT8059 loss ≈ 15–20 mW at 0.2 A to ≈ 75 mW at 0.45 A (conduction I² × ≈ 0.31 Ω plus a few mW of switching; allow up to 2×): +5 to +20 °C at the datasheet's 255 °C/W single-layer figure, less on this 6-layer board. The MCU draws 0.5–1.1 W from this rail at 480 MHz (+25 to +50 °C at 45 °C/W, LQFP100 **[ST-DS T228]**), and VOS0 allows only TJ ≤ 105 °C (VOS1 / 400 MHz: 125 °C) **[ST-DS T123]**: about 15 °C of margin in the worst case with a 40 °C case interior. Firmware option: run at 400 MHz VOS1.
- **Output capacitance is ≈ 2× the datasheet's.** C27 + C28 (≈ 12 µF) + C6 + the carrier's C1 + nine 100 nF ≈ 23 µF after DC-bias derating, against the 10 µF typical application; Richtek gives no maximum for its internal compensation. Current-mode bucks usually tolerate this (a slower but well-damped loop) 🔶. Scope a load step at TP5 at bring-up.
- **+3V3 leaves the board.** It goes to the carrier through J4 pins 43/44 (panel VCI/VDDI) and to the J6/J7 header pads, so an off-board short is plausible. The RT8059 has only its 1.5 A typ current limit and thermal shutdown (no foldback or hiccup is documented): a dead short holds ≈ 1.5 A, ≈ 0.6 W in the package, so it cycles in thermal shutdown. It should survive, but the MCU is browned out the whole time and firmware can't turn the buck off. 🔶
- **No firmware control at all.** No EN, no PG, no voltage readback on a pin. The MCU can still check its own supply: VREFINT on the ADC gives VDD (see Firmware).

### Placement and routing (board file, 2026-11-29) ✅

All on B.Cu, right of the MCU, behind key SW24 (F.Cu, (170.25, 66.5)); placed in stage 0, routed in stage 2 (`route/route_power.py`, frozen). U3 was turned 180° in stage 0 so LX faces L2. DRC: no errors on these parts (silkscreen warnings only, stage 9).

| Item | As placed | Against the RT8059 "Layout Considerations" |
|---|---|---|
| U3 | (171.1, 69.4), 180°: VIN/FB on the west side (x 169.96), EN/GND/LX on the east (x 172.24) | — |
| Input loop | C32 SYS pad 2 mm south of VIN 4, inside the SYS pour; U3 GND 2 → 0.3 mm trace under the body (x 171.25) → C32 / C26 GND pads in the GND pour. Loop ≈ 2.5 × 3 mm | ✅ "input capacitor as close as possible to VIN and GND" |
| LX node | pin 3 → **1.3 mm of 0.6 mm** track → L2 pad 1 (1.1 × 3.7 mm), plus a 0.4 mm stub to TP19 (D1.5). In4 GND lies directly under it | ✅ "small area"; TP19 adds ≈ 2.6 mm² (a deliberate scope point) |
| Feedback | R11 / R24 / C29 / R10 at y 65–66.7, north-west of U3; FB_3V3 runs 7.2 mm of 0.25 mm on the **far side of the package from LX**, over In4 GND | ✅ "away from the LX node"; 🔶 not "as close as possible" (the divider sits ≈ 2–5 mm from FB) |
| Sense point | R10 / C29 top → own via (164.3, 65.8) → In3 +3V3 plane | ✅ regulates the plane |
| Output | L2 pad 2 → +3V3 B.Cu pour (x 176–182, y 64–74) with C27, C28, TP5; **3 vias** to the In3 plane. C27 / C28 GND each by 0.4 mm to their own via (177.1, 76.0), (182.6, 70.6) | ✅ |
| SYS feed | In3 2.0 mm trunk (≈ 34 mΩ from the charger) → 2 vias (168.2, 72.3 / 73.5) → B.Cu pour round C32, C26, VIN, TP1. EN: B.Cu stub → via (175.05, 67.5) → 0.3 mm In3 trace → the SYS vias (it passes under LX, shielded by In4) | ✅ "main current paths short and wide" |
| Ground | U3 GND has **no via of its own**: SW24's key opening keeps vias ≥ 3.45 mm from (170.25, 66.5), which covers the pin. It reaches In1 / In4 through the B.Cu GND pour and vias at (172.9, 73.3), (171.4, 76.6), (172.9, 76.8) | 🔶 "GND to a strong ground plane": fine for 75 mW and for the input loop (closed on B.Cu); optional: widen the 0.3 mm trace under the body |
| Inner layers | Under U3 and L2: In1 GND, In2 empty, In3 +3V3, In4 GND | ✅ |

### Firmware (all the rules this block creates)

1. **There's nothing to switch.** +3V3 is on whenever SYS is; "off" is STM32 Stop mode (§9), true off is ship mode (§2).
2. **Low-battery cutoff stays at ~3.6 V** (charger ADC, VBAT). Below ≈ 3.2–3.3 V on SYS the rail starts to sag (dropout, Limits), and below 3.0 V USB is out of spec.
3. **Check VDD at boot (and periodically, cheaply):** read VREFINT with the ADC (VDD = 3.3 V × VREFINT_CAL / VREFINT_DATA, with the factory calibration value). Log it; warn below ≈ 3.05 V. This is the only way the firmware sees this rail.
4. **Enable BOR** (option bytes) at a level below the 3.0 V floor (BOR3 2.62 V, BOR2 2.43 V **[ST-DS T126]**), so a sagging rail resets the MCU instead of running it out of spec.
5. **Optional, for heat:** run at 400 MHz VOS1 instead of 480 MHz VOS0 if the case runs hot (Gotchas).
6. **Standby:** put the W25Q128 in Power-Down (§5) and the panel in Sleep-In before Stop; the buck keeps feeding both.

### Still to verify ⚠️

1. **TP5 on each board** (3.007–3.298 V allowed; expect ≈ 3.15 V), at light load and with the MCU at 480 MHz. Outside 3.05–3.25 V: see the FB-leakage gotcha.
2. **Load step at TP5:** scope +3V3 while firmware switches the MCU from Stop/idle to 480 MHz with peripherals on; look for ringing (the ≈ 23 µF output) and for dips toward 3.0 V. Check TP19 switching is clean (1.2–1.8 MHz, no erratic pulses).
3. **Dropout:** on a bench supply in place of the cell, lower SYS from 3.6 V and record +3V3 against SYS at the real load; confirm the ~3.6 V firmware cutoff leaves margin.
4. **"Off" current:** SYS current with the MCU in Stop, flash in Power-Down and panel in Sleep-In, against the §9 estimate (≈ 1.3 mA + 32 µA). The buck's light-load draw is unspecified.
5. **Temperature:** U3, L2 and U1 in the closed case at 480 MHz with the backlight on.

---

## 4. TPS61023: Pi Zero 2 W 5 V boost

**Role:** boosts SYS (2.15–4.4 V) to +5V for the Pi header J5, switched by firmware (PB0, PI_EN). Its shutdown is a true input/output disconnect, so U8 is both the Pi's supply and its on/off switch. **Since 2026-11-29 the Pi also holds its own EN high** (R27 + J8, the "power self-hold"), so an MCU reset no longer cuts it: the MCU turns the Pi on, the Pi decides when it is safe to turn off.

> ⚠️ **DESIGN RULE (decided 2026-11-29): the Pi never powers USB peripherals.** Nothing is ever plugged into the Pi Zero 2 W's USB port, and nothing else draws from the Pi's 5 V. U8, L3, J3 (2 A), the SYS trunk and the thermal budget are sized for a **bare Pi only** (≈ 0.1–0.6 A, design ceiling 1 A out). A Pi with USB devices could pull 1.5 A+ from U8, which overheats it from a low cell (≈ 0.8 W) and puts ≈ 2.8 A through J3. Wanting peripherals means a rev 2 power redesign, not a firmware change.

**What this section is:** the single place for the Pi's 5 V supply, written up as a subsystem (like §1, §2 and §10) on 2026-11-29, from the netlist, the board file (KiCad Python API) and a full re-read of SLVSF14B (local copy `TPS61023Boost.pdf`). Part numbers and prices stay in BOM_DRAFT block 4; the UART link to the Pi is in PIN_PLAN. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **The old Pi rail had a gap.** Until 2026-11-28 the Pi ran from the BQ25895's PMID through an AO3401A + 2N7002 high-side switch: VBUS through the RBFET with USB in, the charger's OTG boost on battery. PMID switches between the two, and the boost starts 30 ms after it is allowed [TI-BQ5 §8.2.5], so 5 V dropped out for ~30–40 ms at every USB plug/unplug (TI E2E reports; a Hackaday Pi UPS build measured 38 ms to ~3.6 V, and its Pi shut down). The boost may also drive the USB-C VBUS pin (§10 item 6).
- **SYS has no gap.** The NVDC power path hands SYS from the charger's buck to the BATFET without a break, so a boost fed from SYS keeps +5V up across plug/unplug. This is the usual UPS answer: charger + separate boost from the system rail.
- **Why the TPS61023:** its own typical application (§8.2) is this job, Li-ion 2.7–4.35 V → 5 V at 1.5 A with 1 µH, 10 µF in and 2 × 22 µF out. Its shutdown disconnect (0.1 µA) replaces the Q1/Q2 switch. It reuses L1's inductor and caps already on the BOM. SOT-563, 0.6 mm tall.
- **Alternatives** (PARTS_VERIFICATION "Pi 5 V: separate boost from SYS"): TPS61088/61089 (larger, pricier), SY7088 (no documented output disconnect), TPS61022 (out of stock), a BQ25601 + boost (means re-routing the reviewed power stage).
- **Stock:** 10,405 at JLCPCB (2026-11-28), $0.23, Extended (+$3.07 per order). Net +$0.29 per board after removing Q1, Q2, R12, R13, C33 and C31.

### Circuit (from the netlist and board file, 2026-11-29) ✅

```
SYS (In3 trunk) ── 2 vias ── 1.2 mm B.Cu feed ─┬─ L3 1 µH ── SW_5V ── SW 5 ┐
                                               └─ C40 10 µF ── VIN 3        U8 TPS61023     VOUT 6 ── C41, C42 2 × 22 µF ── +5V ── TP16 ── J5 1/2 (Pi pins 2/4)
PI_EN: PB0 ── R14 100 k to GND ── TP17 ── EN 2                              FB 1 ── R25 510 k to +5V (C43 220 pF across it); R26 68 k to GND
                                                                            GND 4 ── GND planes (In1/In4) ── J5 3/4 (Pi pins 6/9)
UART:  PA2 ── R22 1 k ── J5 5 (Pi RXD, pin 10);  PA3 ── R23 1 k ── J5 6 (Pi TXD, pin 8)
HOLD:  Pi GPIO4 (pin 7) ── J8 ── PI_HOLD ── R27 10 k ── PI_EN      (EN = PB0 OR Pi GPIO4; added 2026-11-29)
```

The board matches the netlist pad for pad (U8 1 FB_5V, 2 PI_EN, 3 SYS, 4 GND, 5 SW_5V, 6 +5V; R27 1 PI_HOLD, 2 PI_EN; J8 1 PI_HOLD).

**How the self-hold works** (a resistor OR on EN; EN thresholds 1.2 V high, 0.35 V low):

| PB0 | Pi GPIO4 | EN | Pi |
|---|---|---|---|
| high-Z (cold start, reset, DFU from cold, no firmware) | off (Pi unpowered) | 0 V (R14) | **off** |
| driven high (MCU turns the Pi on) | any | 3.15 V | **on** |
| high-Z (MCU reset while the Pi runs) | high (Pi running) | 3.3 × 100 / 110 ≈ **3.0 V** | **stays on** |
| high-Z (released after boot) | drops low at the end of the Pi's shutdown | 0 V | **off, by the Pi, once it's safe** |
| driven low (force-off: the Pi is hung) | high | 0 V (PB0 sinks 0.33 mA through R27) | **off** |

Read as an input, PB0 shows EN: high means the Pi is holding its own power. On the Pi, `dtoverlay=gpio-poweroff,gpiopin=4,active_low=1` in `config.txt` drives GPIO4 high from early boot and low at the very end of shutdown (Raspberry Pi overlay README 🔶: re-check the parameter names on the OS version used). Before the kernel takes the pin, GPIO4's default pull-up (BCM283x: GPIO0–8 pull high at reset, ≈ 50–65 kΩ 🔶) already holds EN at ≈ 2 V, above the 1.2 V threshold, so the hold starts as soon as the Pi has 3.3 V.

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| U8 | TPS61023DRLR, SOT-563 | VIN 0.5–5.5 V (start needs ≥ 1.8 V), VOUT 2.2–5.5 V; valley switch limit **2.7 A min** / 3.7 A typ at 3.6 V in; 1 MHz above 1.5 V in; 94 % at 3.6 V in, 5 V, 1.5 A; 47 / 68 mΩ FETs | ✅ [TI-61023 §1, §6.5, §7.3.1] |
| L3 | FNR4030S 1 µH, Isat 5.7 A, Irms 4.7 A, 18 mΩ (same part as L1) | TI allows 0.37–2.9 µH effective. Worst-case peak (Eq. 2, 5–7: 1.5 A out, VIN 3.0 V, VOUT 5.28 V, η 90 %, L −30 % = 0.7 µH): D = 0.49, I_DC 2.93 A, ripple 2.10 A → **peak 3.98 A**, DC under Irms. In current limit the peak is valley + ripple ≈ 3.7 + 2.1 = **5.8 A typ with L at −30 %** (5.1 A at 1 µH): right at Isat, but only during an overload 🔶 | ✅ [TI-61023 §6.3, §8.2.2.2]; corrected 2026-11-29 (was 3.6 A / 5.4 A: the old figure used D = 0.4) |
| C40 | 10 µF X5R 10 V 0603 | VIN: "a 10-µF input capacitor is sufficient"; effective ≥ 1 µF (≈ 5 µF at 3.6 V 🔶). Next to VIN and GND | ✅ [TI-61023 §6.3, §8.2.2.5] |
| C41, C42 | 2 × 22 µF X5R 25 V 0805 | VOUT: effective 4–1000 µF; TI's example is 2 × 22 µF. ≈ 20–25 µF effective at 5 V. Ripple by Eq. 8: 1.5 A × 0.49 / (1 MHz × 20 µF) ≈ **37 mV p-p** worst case (≈ 17 mV at 1 A from 3.6 V), inside TI's ±50 mV design target | ✅ [TI-61023 §6.3, §8.2.1, §8.2.2.3] |
| R25, R26 | 510 k / 68 k 1 % | V_OUT = V_REF (1 + R25/R26) = 8.5 × V_REF. PWM V_REF 580/595/610 mV → **5.06 V typ, 4.84–5.28 V worst case** with 1 % parts; light load (PFM, V_REF 601 mV typ, +1 %) ≈ 5.11–5.16 V. R26 < 300 k keeps the divider current (8.8 µA) ≥ 100 × FB leakage (20 nA max). The divider only draws while U8 runs (VOUT is disconnected in shutdown) | ✅ [TI-61023 §6.5, §7.4.2, §8.2.2.1] |
| C43 | 220 pF | Feed-forward across R25: f_FFZ = 1 / (2π × 510 k × 220 pF) ≈ **1.4 kHz**. TI asks for 1 kHz once output capacitance passes 40 µF, which the Pi's own input caps will bring | ✅ [TI-61023 §8.2.2.4]; 🔶 stability with the Pi attached |
| R14 | 100 kΩ | PI_EN pull-down: U8 and the Pi are off whenever PB0 isn't driven (reset, DFU, unprogrammed MCU). EN high ≥ 1.2 V, low ≤ 0.35 V min | ✅ [TI-61023 §6.5] |
| R27 | 10 kΩ 1 % (R6's part, Basic) | Pi self-hold: Pi GPIO4 → EN. 10 k against R14's 100 k gives EN ≈ 3.0 V from a 3.3 V GPIO; low enough that PB0 overrides it (0.33 mA) and that a Pi GPIO drives it easily; high enough to limit back-feed into an unpowered Pi's GPIO4 (≈ 0.25 mA while PB0 is high and the Pi's 3.3 V isn't up yet, for a few ms at turn-on) | ✅ [TI-61023 §6.5]; added 2026-11-29 |
| J8 | 1 THT pad, 2.54 mm (copper only) | PI_HOLD to the Pi's pin 7 (GPIO4), in line with J5 as its "pad 7"; next to J5's pins 6/8/10 on the Pi header | added 2026-11-29 |
| R22, R23 | 1 kΩ | UART series resistors: limit the current when one side drives a line into the other side unpowered (see Gotchas) | ✅ BOM block 4 |

### Limits

| Item | Limit | Source |
|---|---|---|
| VIN, EN, FB, SW, VOUT | −0.3 to **7 V** absolute max; SW spikes 8 V for 10 ns, 9 V for 1 ns | [TI-61023 §6.1] |
| VIN | 0.5–5.5 V operating; UVLO 1.7/1.8 V rising (start), 0.4/0.5 V falling (once running). SYS 2.15–4.4 V is inside it. **Pass-through (VIN > VOUT) never happens here**: SYS ≤ 4.4 V < 5.06 V | [TI-61023 §6.5, §7.3.1, §7.3.5] |
| Output current | **1.82 A** before current limit at VIN 3.0 V with the 2.7 A minimum valley limit and L at 1 µH (Eq. 1: (1 − 0.47) × (2.7 + 1.40 / 2)); 1.63 A at VIN 2.7 V. So the §8.2 rating of 1.5 A holds down to ≈ 2.7 V on SYS | ✅ [TI-61023 §7.3.4, Eq. 1–3] |
| Input current from SYS | ≈ 1.6 A at 1 A out (3.5 V in); **≈ 2.8 A at 1.5 A out from 3.0 V** | 🔶 Eq. 5, η 90 % |
| Output OVP | 5.5 / 5.7 / 6.0 V (stops switching; resumes 0.1 V below) | [TI-61023 §6.5, §7.3.6] |
| Output short | Below 1.8 V the output current folds back; below 0.4 V it is held at ≈ 350 mA (200 mA min); recovers through soft start | [TI-61023 §6.5, §7.3.7] |
| Quiescent | 0.9 µA (VIN) + 20 µA (VOUT) running unloaded; **shutdown 0.1 µA typ / 0.2 µA max** (25 °C) | [TI-61023 §6.5] |
| Thermal | RθJA **142.7 °C/W** (JEDEC board), 91.4 °C/W (TI's 2 oz EVM); keep T_J ≤ 125 °C; shutdown 150 °C, recovers at 130 °C | [TI-61023 §6.4, §7.3.8, §10.3] |
| Pi Zero 2 W | Raspberry Pi's product brief gives only "Input power: 5V DC 2.5A" (local copy `RPi_Zero2W_product_brief.pdf`, read 2026-11-30): no tolerance and no typical draw, so the documents can't close this. Often quoted 5 V ± 5 % (4.75–5.25 V) and well under 1 A without USB peripherals. U8's worst-case 5.28 V is just above 5.25 V. The 2.5 A figure is for a Pi with USB peripherals, which this design rules out | ⚠️ bench |

### Timing

| Item | Value | Source |
|---|---|---|
| Start-up | EN high → pre-charge ≈ 350 mA until VOUT 0.4 V → "2 Ω load" capability until VOUT reaches VIN (pre-charge 750 / 1200 mA at 2.4 V in) → switching soft start. **700 µs typ** to regulation (2.5 V in, 10 µF effective, no load); longer with the Pi's caps and load | [TI-61023 §6.5, §7.3.2] |
| Shutdown | EN below ≈ 0.4 V: off and disconnected; the Pi's caps discharge into the Pi | [TI-61023 §7.3.2, Fig 8-6] |
| Switching | 1 MHz quasi-constant (VIN > 1.5 V); PFM at light load. Min on-time 40 / 96 / 130 ns: at SYS 4.4 V the on-time is ≈ 220 ns at 90 % efficiency but ≈ 130 ns ideal (D = 1 − 4.4 / 5.06), right at the maximum, so expect occasional pulse skipping near a full cell at light load (corrected 2026-11-30). Harmless: the part is in PFM there anyway, and SYS only reaches 4.4 V with USB in | [TI-61023 §6.5, §7.3.3, §7.4] |
| Load transient | TI's curve: 0.8 → 1.5 A step with 20 µs slew (Fig 8-7) | [TI-61023 Fig 8-7] |

### Gotchas

- **Unclean power cuts: what's left after the self-hold.** An MCU reset (watchdog, brown-out, SWD flash, DFU) **no longer cuts the Pi** (fixed 2026-11-29 with R27/J8; before that PB0 went high-Z and R14 turned U8 off). Still able to cut it: **ship mode** (firmware-planned, so shut the Pi down first), the BQ25895's **12–18 s QON hard reset** (§2, §9: removes SYS; only used when things are already hung), and the cell running flat while the MCU firmware is dead. For those, run the Pi with a **read-only root filesystem** (Raspberry Pi OS overlay file system, `raspi-config`), so a cut can't corrupt the card. 🔶
- **The Pi can now outlive the MCU.** After a reset the MCU comes back to a Pi that may already be running: read PB0 as an input before driving it (Firmware 1). A Pi that hangs keeps itself powered until the MCU forces it off (PB0 low).
- **DFU with the Pi running:** a BOOT0 + reset entry leaves the Pi on (it holds itself), and a Pi transmitting on USART2 can capture the ROM bootloader (§1). Keep the Pi's UART quiet unless the MCU speaks first (no Linux serial console or login on it), or shut the Pi down before entering DFU.
- **No cell fitted + Pi on can brown out the MCU.** With USB only, everything on SYS shares IINLIM (500 mA default, 100 mA before enumeration on a Default port). The Pi alone can need more than that at boot, and with no cell nothing supplements SYS, so SYS and then +3V3 sag. Firmware: enable PI_EN only with a cell present (VBAT from the charger ADC) or with IINLIM ≥ 1.5 A from a CC advertisement (§10). With a cell, the BATFET covers the shortfall. 🔶
- **Plugged in, the whole board shares IINLIM** (estimate, 2026-12-13). Calculator at full brightness + a busy Pi ≈ 3.6 W at SYS (§ "Battery life") + charging at 512 mA ≈ 2.0 W ≈ 5.6 W; through the charger's buck at ≈ 90 % that is ≈ 6.3 W ≈ **1.26 A from 5 V: inside a 1.5 A advertisement with ≈ 0.25 A to spare**. A 1 A charge (THERMAL scenario 7) would need ≈ 1.7 A, past a 1.5 A source; the charger then trims the charge current (DPM) and the loads are unaffected. On a 500 mA computer port the cell supplies the rest (supplement mode), though the firmware doesn't turn the Pi on there today (rule 2 note). ✅ [TI-BQ5 §8.2.6.2, §8.2.6.3]; 🔶 the load and efficiency figures
- **Turn-on pulls current from SYS.** The pre-charge phase draws up to ≈ 1.2 A for a fraction of a millisecond. On a healthy cell that's a few tens of mV at U8 (≈ 25 mΩ of trunk and feed + the cell's resistance); on a nearly flat cell it could dip +3V3. Enable the Pi only above the low-battery warning (~3.6 V).
- **Heat at high load.** At 1 A out from 3.6 V, U8 loses ≈ 0.3 W (≈ 0.38 W total with L3) → ≈ +43 °C on a JEDEC board, ≈ +27 °C on TI's EVM. At 1.5 A from 3.0 V the loss is ≈ 0.8 W → **+73 to +115 °C**, so it can reach thermal shutdown in a closed case. This board has only 0.5 oz inner copper and small B.Cu pours. Fine for a Pi Zero 2 W's normal draw; a sustained 1.5 A from a low cell is not a supported load. 🔶
- **J3 carries the boost's input current.** ≈ 2.8 A from SYS at 1.5 A out (above) is over J3's 2 A rating; ≈ 1.6 A at 1 A out is inside it.
- **UART phantom power.** With the Pi off, PA2 idling high (USART TX) feeds the Pi's GPIO15 through R22: ≈ (3.15 − 0.6) V / 1 k ≈ 2.5 mA into the Pi's 3.3 V rail through its protection diode. Not damaging at 1 k, but it wastes battery and can half-power the Pi. **Set PA2/PA3 to analog (or input) whenever PI_EN is low.** 🔶
- **Short protection is useful here.** J5 is hand-wired, so a +5V-to-GND mistake is plausible: U8 holds a hard short to ≈ 350 mA from SYS, which the rest of the board survives.
- **The disconnect is the switch.** With EN low there's no body-diode path from VIN to VOUT, and a Pi powered from its own USB can't feed SYS (VOUT leakage 1 µA typ / 3 µA max into an off U8). Still, don't power the Pi from its own USB while U8 is on: two 5 V supplies would meet on +5V.
- **With USB in, the Pi's power goes charger buck → SYS → boost.** ≈ 10 % more loss than the old PMID pass-through, a few hundred mW taken from USB, not the cell.

### Placement and routing (board file, 2026-11-29) ✅

All on B.Cu, in the empty right-edge strip north of J5 (KiCad x 179.5–184.4, y 96–117), placed and routed by `route/pi_boost.py`. L3 (3 mm tall) and the 0805 caps (1.25 mm) sit at x ≥ 180, outside the cell recess even with its ±3 mm uncertainty. Vias only where the keypad rules allow (x > 180.6, or in the key-row gaps). DRC 0 errors, parity 0.

| Item | As placed | Against TI §10.1 |
|---|---|---|
| U8 | (182.3, 104.3), 90°; GND / SW / VOUT on the row facing L3 | ✅ |
| L3 | (182.3, 100.0), pads at y 98.5 (SYS) and 101.5 (SW) | — |
| SW node | **2.1 mm** of 0.35 mm track, L3 pad 2 → pin 5 | ✅ "minimise length and area" |
| C40 | (180.6, 104.5), beside VIN and GND, GND via between L3 and U8 | ✅ close to VIN **and** GND |
| C41, C42 | (182.6, 107.2 / 109.4); C41 is 3.6–3.7 mm from both VOUT and GND. Critical loop: pin 6 → 0.35/0.6 mm down x 183.55 (4.4 mm) → C41 → 1.2 mm to the GND via (180.9, 106.3) → In4 GND → via (181.3, 102.65) → 1.0 mm to pin 4; ≈ 8.5 mm of conductor. In4 lies 0.1 mm under B.Cu and is unbroken here, so the return runs under the forward path. Estimate ≈ 2.5–3 nH (≈ 1.2 board, 0.5 C41, 1 package) vs ≈ 1.8 nH with the cap at the pins → SW overshoot ≈ 1–2 V for a few ns, peak ≈ 6.5–7 V against the 8 V / 10 ns abs max | 🔶 **acceptable deviation** (reviewed 2026-12-01; was ✅ "short"): TI wants C_OUT close to VOUT **and** GND. Moving C41 upright beside VOUT would save ≈ 0.6 nH but means re-laying out the block at the edge limit: not done for rev 1. Bench: Still to verify 1 (SW scope) |
| FB | R25 / C43 / R26 at y 111.7–113.3; **10.2 mm** of 0.2 mm track from pin 1, run between the output caps' pads | 🔶 longer than TI's example, but it runs beside quiet +5V/GND copper, not SW (1.04 mm from the SW track, ≥ 3.4 mm from L3, In4 GND 0.1 mm under all of it); the divider sits at the output caps, so it senses there. It passes under C41's body, inside the loop current: ≈ 0.1 nH mutual → tens of mV for ≈ 3 ns per edge, ≈ 0.2 mV averaged, which the control loop ignores (reviewed 2026-12-01) |
| SYS feed | the trunk's via at (166.0, 98.3) + one at (166.9, 98.3), then 1.2 mm along y 98.3 (the key-row gap) to L3; 0.5 mm branch down x 179.6 to C40. Charger → L3 ≈ 25 mΩ: ≈ 18 mΩ In3 trunk + ≈ 6.8 mΩ for the 16.3 mm B.Cu feed (corrected 2026-12-01; was 18 mΩ to U8) → ≈ 40 mV at 1.6 A in, 63 mV at 2.5 A. Tap vias 0.8/0.4 mm | ✅ ROUTING_PLAN "Measured" |
| +5V | VOUT → C41, C42 → 0.8 mm lane down x 183.55, round the edge slot at y 116–118.5, into J5 pad 1 (25.5 mm of B.Cu in all, 0.35–1.0 mm); TP16 at (180.4, 116.4) | ✅ |
| EN / PI_EN | boxed in by VIN and FB, so a via under the package, then In2 to R14 (177.6, 107.25) and TP17; PI_EN → PB0 is routed in stage 8 | stage 8 |
| Self-hold | J8 at (182.1, 135.74), J5's row continued; R27 at (182.4, 138.4), clear of J8's courtyard; PI_EN from R27 → via (180.2, 137.6) in the key-row gap → 0.2 mm In2 up x 180.2 → the PI_EN via beside R14. Placed and routed by `route/pi_hold.py`; DRC 0 errors, parity 0 (the J8/J5 courtyard overlap is expected: one continued pad row) | ✅ 2026-11-29 |
| Ground | In1 / In4 solid GND under the block | ✅ "ground plane under the regulator" |

### Firmware (all the rules this block creates)

PB0 has three states: **driven high** = turn the Pi on; **input** (high-Z, no pull) = "the Pi decides", and reading it shows EN; **driven low** = force-off. R14 holds EN low through a cold start.

1. **At boot, read PB0 as an input before driving it.** High = the Pi survived an MCU reset and is holding its own power: leave PB0 an input, re-open USART2 and resync with the Pi. Low = the Pi is off.
2. **Turning the Pi on:** only with a cell present and VBAT ≥ the low-battery warning (~3.6 V), or with IINLIM ≥ 1.5 A from a CC advertisement. Configure USART2 (PA2/PA3), then drive PB0 high. ⚠️ **The code is stricter (found 2026-12-13):** `charger_pi_power_ok()` refuses whenever USB is in with IINLIM < 1.5 A, even with a good cell (a computer port at 500 mA). Decide which is right (ROADMAP §4).
3. **After the Pi has booted** (it answers on the UART, or ≈ 1 s after power-on, once GPIO4's pull-up holds EN): set PB0 back to input. From then on the Pi holds itself.
4. **Turning the Pi off:** with PB0 an input, ask the Pi to shut down over the UART. When it halts it drops GPIO4, U8 turns off and PB0 reads low; then set PA2/PA3 to analog. If PB0 is still high after a timeout (≈ 30 s), the Pi is hung: drive PB0 low.
5. **Hung Pi while running:** a UART heartbeat; on a timeout, drive PB0 low (force-off).
6. **Before ship mode or a DFU jump:** turn the Pi off first (point 4). A planned MCU reset or Stop mode no longer needs that (the Pi holds itself), but tell the Pi over the UART so it doesn't treat a silent MCU as a fault. **Decided 2026-12-13: Off (APD, `[2nd][OFF]`) will also turn the Pi off first (point 4) before Stop**, so the Pi never runs with the battery unwatched (rule 7). Not yet in the firmware (ROADMAP §4 item 2); the DFU path already does it (`power.c` `restart_to_dfu_step()`).
7. **Low battery:** at the warning (~3.6 V) turn the Pi off; U8 itself would run on until the BATFET opens at 2.15–2.5 V.
8. **Never drive PB7 (the charger's OTG) high**: the charger's boost is not part of this design (§2).
9. **Rev 1 bring-up order:** PB0 stays low (or an input) until +5V has been checked with no Pi ("Still to verify" 1a–1b); then a bare Pi, first without its SD card (1c–1d). The order was load resistors at 1–1.5 A first; changed 2026-12-13 (see "Still to verify" 1). The Pi has been tested on rev 1 since 2026-11-29.
10. **Pi side:** `dtoverlay=gpio-poweroff,gpiopin=4,active_low=1`; read-only root filesystem; no serial console or login on the UART.

### Still to verify ⚠️

1. **Bench sequence, before and with the Pi** (decided 2026-12-13; every step re-checked against its sources the same day). Each step ends with its references; a ✅ is a datasheet or code fact, a 🔶 an estimate or an outside measurement.

   **Set-up: power from USB-C, no cell needed for a–d.** Run the calculator firmware, not `bringup/`: it sets IINLIM from the CC advertisement (3.0 A → 3000 mA, 1.5 A → 1500 mA; the ILIM resistor R4 caps it at 2.67 A worst case), while `bringup/` leaves IINLIM at the charger's 500 mA. Use a **USB-C charger with a C-to-C cable**: a USB-A charger or an A-to-C cable carries the 56 kΩ "Default" Rp, and with Default and no USB configuration the firmware allows only 100 mA. Read the advertisement and IINLIM on the console (`bq`) before starting. Charging can stay on: the charger runs SYS with no battery ("instant-on works with no battery") and SYS sits at about VSYSMIN 3.5 V. Without a cell the charger's ADC may never finish a conversion, so VBAT/VSYS readings on the console can be stale (seen on board 1). If the load passes IINLIM there is no battery to supplement: the charger cuts charge current, then SYS falls, so watch +3V3. Every USB unplug without a cell is a hard power cut to the Pi: `sudo poweroff` first, or use a throwaway SD image until the root filesystem is read-only.
   Refs: ✅ `charger_logic.c` `charger_input()` (CC → IINLIM, 100 mA for Default unconfigured); ✅ [USB-C §3.1.3, T4-27] (legacy cables and A-to-C: Rp 56 kΩ = Default); ✅ `bringup/README.md` "IINLIM stays at the charger's own value" and the `bq adc` row (stale ADC with no cell); ✅ [TI-BQ5 §1 Features] instant-on with no battery, [TI-BQ5 §8.2.6.1] VSYSMIN 3.5 V default, [TI-BQ5 §8.2.6.2] DPM: charge current to zero, then "the system voltage starts to drop"; [TI-BQ5 §8.2.12] ILIM caps IINLIM.

   **Turning U8 on without a Pi:** run a jumper wire from J8 (PI_HOLD) to TP5 (+3V3). This is the self-hold path a running Pi uses: R27 10 k against R14 100 k puts EN at 3.15 V × 100 / 110 ≈ **2.9 V** (≈ 3.0 V from a Pi's 3.3 V GPIO), above the 1.2 V enable threshold and far under the 7 V absolute maximum. PB0 stays an input while the Pi is off, so nothing drives against the jumper; if PB0 ever drives low, R27 limits that to ≈ 0.3 mA. The jumper bypasses the firmware's turn-on check (rule 2). **Never jumper J8 to +5V** (J5 pad 1/2): EN would be fed from U8's own output and stay on until SYS goes. Take the jumper off between tests: at reset the firmware reads PB0 high as "the Pi survived a reset" (rule 1). Before the first power-on, check J5 pad 1 → GND unpowered: not near 0 Ω (FIRST_FLASH step 2 does the same for the other rails).
   Refs: ✅ §4 "How the self-hold works" (R27, R14, netlist); ✅ [TI-61023 §6.5] VEN_H 1.2 V, VEN_L 0.35 V min; [TI-61023 §6.1] EN 7 V abs max; ✅ `pi.c` `Pi_Init()` / `pb0_set()` (PB0 an input, no pull, until the Pi is asked on); ✅ +3V3 = 3.15 V nominal, §3.

   - **a. No load:** TP16 within **4.84–5.28 V**, about **5.1 V** typical; TP17 ≈ 2.9 V. Outside 4.84–5.28 V, U8 or its divider is wrong: stop, no Pi. A boost at its overvoltage limit shows as 5.5–6.0 V. Raspberry Pi names a 5.1 V supply but gives no tolerance (item 5), so U8's own worst case is the pass band.
     Refs: ✅ [TI-61023 §6.5] VREF PWM 580/595/610 mV, PFM 585/601 mV (no max given); output = VREF × (1 + 510 k / 68 k) = 8.5 × VREF (R25, R26 1 %); ✅ [TI-61023 Fig 7-1] PFM regulates up to ≈ 1.01 × the PWM level; ✅ [TI-61023 §6.5, §7.3.6] VOVP 5.5 / 5.7 / 6.0 V; ✅ [RPI-DOC "Power supply"] "All models require a 5.1V supply", no range given.
   - **b. Light load (optional, if ¼ W resistors are at hand):** 10 × 220 Ω in parallel on J5 ≈ 22 Ω ≈ 0.23 A, about 0.12 W each (not 100 Ω parts: those sit at ¼ W). That is below a typical idle Pi. Scope TP16, AC-coupled, 20 MHz limit: at this load U8 may be in PFM, where ripple comes in bursts and **≈ 50–75 mV p-p** is normal (TI's own light-load curve); the ≲ 40 mV figure applies in PWM at higher load. Look for ringing that doesn't die out. Look at **SW** once at L3 pad 2, with a ground spring to the GND via at (181.3, 102.65): the peak must stay below **8 V**. In PFM (TI's curve) the inductor peaks at ≈ 1 A against ≈ 2.2 A at 1 A out, so the turn-off spike should be smaller than the 6.5–7 V estimated at 1 A. The ringing on SW after each burst (the inductor and the switch capacitance, between 0 V and ≈ VOUT) is normal and is not the overshoot.
     Refs: ✅ arithmetic (5.1 V² / 220 Ω = 0.12 W); ✅ [TI-61023 §7.4.2] PFM at light load; 🔶 [TI-61023 Fig 8-3, Fig 8-4] typical curves (VIN 3.6 V; 1 A: ripple ≈ 30 mV p-p; 50 mA: PFM bursts, inductor peak ≈ 1 A, ripple ≈ 1–1.5 × 50 mV/div, SW ringing after each burst); ✅ [TI-61023 Eq. 1–3] at 1 A out from 3.6 V: D ≈ 0.36, ripple ≈ 1.3 A, peak ≈ 2.2 A; §8 is "not part of the TI component specification", so these are typical, not limits; ✅ [TI-61023 §6.1] SW spike 8 V for 10 ns, 9 V for 1 ns; 🔶 §4 Placement "C41, C42" (6.5–7 V at 1 A, an estimate from the layout); 🔶 [RPI-PWR] idle 100–280 mA, [RPI-DOC "Power supply"] typical bare-board active 350 mA.
   - **c. Pi without its SD card:** with no card there is no filesystem to damage, whatever the power does. Its current in this state isn't documented: measure it (an inline USB-C meter reads the whole board; subtract the board's own draw). Scope TP16 as EN rises.
     Refs: ⚠️ no source for the Pi's no-card current (Raspberry Pi's documents give typical active current only); ✅ [TI-61023 §7.3.2] start-up: 350 mA pre-charge below 0.4 V, then a 2 Ω-load capability up to VIN, then soft start, 700 µs typ at no load.
   - **d. Pi with its SD card:** watch the boot with +3V3 at TP5 on the scope: it must stay **≥ 3.0 V** (the STM32's USB floor). Then load the Pi for a few minutes (`stress-ng`) and feel U8 / L3, or use a thermocouple. A busy bare Pi draws ≈ 0.4–0.6 A, so expect U8 well under the ≈ +35–45 °C estimated at 1 A; U8 shuts down at 150 °C. Measure SYS at C40 against SYS at C22 / C23: ≈ 25 mΩ of trunk and feed, ≈ 15–20 mV at this load (≈ 0.8 A from SYS for 0.5 A out). This is item 4 on the real load.
     Refs: ✅ §3 "+3V3 has to sit at ≈ 3.15 V" ([ST-DS T122] VDD33USB 3.0 V min); 🔶 [RPI-PWR] `stress-ng` 370–460 mA (Geerling), 580 mA (Tom's Hardware); ✅ [TI-61023 §6.4] RθJA 142.7 °C/W JEDEC, 91.4 °C/W EVM; [TI-61023 §7.3.8] shutdown 150 °C, recovery 130 °C; 🔶 §4 Gotchas "Heat at high load"; ✅ §4 Placement "SYS feed" (≈ 25 mΩ, from the board file).

   **Dropped 2026-12-13:** the 1 A and 1.5 A load-resistor checks (5 Ω and 3.3 Ω on J5, with a load step and the closed-case heat at 1 A). They check margin for loads this design rules out (a bare Pi measures ≈ 0.1–0.6 A [RPI-PWR]; no USB peripherals, design rule above), and they needed power resistors or an electronic load bought for this alone. Still unmeasured: headroom to 1.5 A, the SW spike at 1 A, and the heat at 1 A in a closed case. Rev 2 needs them only if it allows Pi peripherals, which means a power redesign anyway.
2. **Plug/unplug (needs a cell):** with the Pi (or the 1b load) on, plug and unplug USB and scope TP16: no dip (the point of the change). Without a cell, unplugging drops everything.
   Refs: ✅ [TI-BQ5 §8.2.6.1, §8.2.6.3] NVDC: SYS hands from the buck to the BATFET (supplement mode) without a break; §4 "Why this part" (the old PMID path's 30–40 ms gap).
3. **Turn-on on a low cell (needs a cell):** scope SYS and +3V3 (TP5) as PI_EN rises with the Pi on J5, on a cell near 3.6 V. +3V3 must stay ≥ 3.0 V.
   Refs: ✅ [TI-61023 §6.5] ILIM_CHG pre-charge 350 mA typ below 0.4 V out, 1200 mA typ at VIN 2.4 V / VOUT 2.15 V; 🔶 §4 Gotchas "Turn-on pulls current from SYS"; ✅ `charger_logic.h` CHARGER_LOW_BATTERY_MV 3600.
3a. **Self-hold:** with the Pi running, reset the MCU (NRST) and confirm +5V stays up; `sudo poweroff` on the Pi with PB0 an input and confirm U8 turns off at the end; force-off with PB0 low. Measure EN at TP17 in each state (expect ≈ 3.0 V held, 0 V off). Check GPIO4's state during the Pi's boot (pull-up before the overlay takes over).
4. **With the Pi:** stability with its input caps (C43, look for ringing when the Pi's load changes); its real current, boot peak included, against J3's 2 A and U8's heat (1d).
5. **Pi supply tolerance:** Raspberry Pi's documents give no range (checked 2026-11-30: the product brief says only 5 V DC 2.5 A), so measure TP16 per board and compare with U8's 4.84–5.28 V worst case. If its maximum is 5.25 V, R26 = 69.8 k (if a Basic part exists) or a 0.1 % R26 would close the gap; the typical 5.06 V is fine either way.
6. **UART phantom power:** with the Pi off and PA2 left as a UART output, measure the current into J5 pin 5 to confirm the firmware rule is needed.

## 5. W25Q128JV: QSPI NOR flash

**Role:** stores the user's data (programs, variables, matrices, STAT lists, settings, brightness level), so it survives power-off and ship mode. 16 MB of NOR flash on the STM32's QUADSPI bank 1, used in **indirect mode only**: the firmware runs from the MCU's internal flash, never from this chip. On the Discovery prototype the same data lives in two internal-flash sectors (F429 sectors 11 and 12: `App/Inc/persist.h`, `App/Inc/prgm_exec.h`). The H7 port moves it here.

**What this section is:** the user-data flash written up as a subsystem (like §3, §4 and §6) on 2026-11-29, from the netlist, the board file (KiCad Python API), a full re-read of the Winbond datasheet (Revision J, local copy `W25Q128JVSIQFlashMem.pdf`), the QUADSPI tables in DS12110 (rev Y Table 84, rev V Table 181) and the QUADSPI errata in ES0392 §2.7. Part numbers and prices stay in BOM_DRAFT block 5; pins in PIN_PLAN "External flash". Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **Inherited from the first power plan** (old `docs/PCB_DESIGN.md`), back when the H7B0's 128 KB flash meant the firmware itself would run from external flash (XIP). The move to the H743 (1 MB internal) left it holding user data only.
- **16 MB is ≈ 600× what the data needs** (≈ 20–25 KB today: the program store is 19,576 B, `prgm_exec.h`, plus the persist block). It is kept because it is a **Basic** part (no $3 Extended fee, 61,498 in stock, $2.16), and because it is the planned overflow if the firmware outgrows the 1 MB internal flash: LVGL fonts and images could move here (PIN_PLAN). That would need memory-mapped mode (see erratum 2.7.5 in Gotchas). Smaller W25Q parts were not researched.
- **Why the -IQ ordering code:** "Q" means **QE = 1 is fixed at the factory** and /HOLD is disabled, so /WP and /HOLD are always IO2/IO3 and need no pull-ups; "I" is industrial, −40 to +85 °C **[WB §11 Ordering Information, notes 5]**. The -IM code ships with QE = 0 and a different device ID: don't substitute it.

### Circuit (from the netlist and board file, 2026-11-29) ✅

```
                        U5 W25Q128JVSIQ (SOIC-8 208 mil, B.Cu)
+3V3 ── R15 10 k ──┐
PB6  (U1 92) ── QSPI_NCS ── /CS     1    8  VCC ── +3V3 ─┬─ C35 100 nF ── GND
PC10 (U1 78) ── QSPI_IO1 ── DO/IO1  2    7  /HOLD/IO3 ── QSPI_IO3 ── PA1 (U1 23)
PE2  (U1  1) ── QSPI_IO2 ── /WP/IO2 3    6  CLK ──────── QSPI_CLK ── PB2 (U1 36)
              GND ──────── GND     4    5  DI/IO0 ───── QSPI_IO0 ── PC9 (U1 66)

Test pads: TP23 CLK, TP24 NCS, TP25 IO0, TP26 IO1, TP27 IO2, TP28 IO3 (D1.0, B.Cu, x 172.7–177.7)
```

The board matches the netlist pad for pad (U5 1 NCS, 2 IO1, 3 IO2, 4 GND, 5 IO0, 6 CLK, 7 IO3, 8 +3V3; R15 1 +3V3, 2 NCS; C35 1 +3V3, 2 GND). Pin order follows the SOIC-8 pinout in **[WB §3.1]**. No series resistors, no pull-ups on IO0–IO3: none are needed (Parts, Gotchas).

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| U5 | W25Q128JVSIQ, SOIC-8 208 mil (5.28 × 5.28 mm body, **2.16 mm max height**) | 3.0–3.6 V at 133 MHz, 2.7–3.0 V at 104 MHz; 100k program/erase cycles per sector, > 20 years retention; QE = 1 fixed; output drive **25 %** by default on -IQ (DRV1:0 = 11) | ✅ [WB §9.2, Features, §7.1.6, §10.1] |
| C35 | 100 nF X7R 50 V 0603 (C14663, Basic) | Local decoupling at VCC. The flash draws ≤ 25 mA when programming or erasing and ≤ 20 mA reading at 104 MHz; the rest of the +3V3 rail (≈ 23 µF, §3) is the bulk | ✅ [WB §9.4] |
| R15 | 10 kΩ 1 % 0603 (C25804, Basic) | /CS pull-up to +3V3. **/CS must track VCC at power-up and power-down**, and the H7's GPIOs are high-Z (analog mode) from reset until the QUADSPI driver runs; R15 keeps the flash deselected through reset, SWD halts, DFU and Stop with the pins set to analog. 0.3 mA while the MCU drives /CS low, nothing while it's high | ✅ [WB §4.1, §6.5, §9.3 Fig 58b] |
| — | /WP, /HOLD: no pull-ups | With QE = 1 they are IO2/IO3 and have no control function ("/HOLD function is disabled") | ✅ [WB §7.1.4, §11 note 5] |
| TP23–TP28 | test pads D1.0 | Logic-analyser points for the driver bring-up (BOM_DRAFT block 11). They lengthen each net (see Placement) | BOM block 11 |

### Limits

| Item | Limit | Source |
|---|---|---|
| VCC | −0.6 to **4.6 V absolute max**. Operating **3.0–3.6 V for 133 MHz**, **2.7–3.0 V for 104 MHz**. +3V3 is 3.007–3.298 V worst case (§3), so the full rating holds except on a sagging rail | [WB §9.1, §9.2] |
| Pin voltage | −0.6 to VCC + 0.4 V (−2 to VCC + 2 V for < 20 ns) | [WB §9.1] |
| Input levels | V_IL ≤ 0.3 × VCC, V_IH ≥ 0.7 × VCC (≈ 0.95 / 2.2 V at 3.15 V); the STM32 drives rail to rail | [WB §9.4] |
| Clock | **133 MHz** (≥ 3.0 V) / 104 MHz (2.7–3.0 V) for every command **except Read Data 03h: 50 MHz**. High and low each ≥ 45 % of 1/f_max (≥ 3.4 ns at 133 MHz); clock slew ≥ 0.1 V/ns | [WB §9.6, notes 1–2] |
| Read output | **t_CLQV ≤ 6 ns** (clock low to data valid), t_CLQX ≥ 1.5 ns (output hold), at C_L 30 pF | [WB §9.6, §9.5] |
| Input timing | Data setup 1 ns, hold 2 ns; /CS setup and hold 3 ns | [WB §9.6] |
| /CS high between commands | ≥ 10 ns after a read, **≥ 50 ns** after erase, program or a status write | [WB §9.6 t_SHSL1, t_SHSL2] |
| Write / erase times (typ / max) | Page program (256 B) **0.4 / 3 ms**; 4 KB sector erase **45 / 400 ms**; 32 KB block 120 / 1600 ms; 64 KB block 150 / 2000 ms; chip erase 40 / 200 s; status-register write 10 / 15 ms | [WB §9.6] |
| Endurance, retention | **≥ 100,000** program/erase cycles per sector; > 20 years | [WB Features] |
| Currents | Read 8 / 15 mA (50 MHz), 12 / 20 mA (104 MHz); program or erase 20 / 25 mA; **standby 10 / 60 µA; power-down 1 / 20 µA** (typ / max) | [WB §9.4] |
| ESD | ±2 kV HBM (an internal part; only the test pads are exposed, at bring-up) | [WB §9.1] |
| Temperature | −40 to +85 °C (I grade) | [WB §9.2] |

**STM32 side (QUADSPI, SDR):** 133 MHz max at VDD ≥ 2.7 V and 20 pF; data input setup **t_s(IN) 1.5 ns, hold t_h(IN) 2 ns on rev Y** **[ST-DS rev Y T84]**, **1 ns / 3.5 ns on rev V** **[ST-DS T181]**. The board may carry either silicon revision (REV1_SCOPE: 400 MHz until rev V is confirmed).

### Timing

| Item | Value | Note |
|---|---|---|
| Power-up | VCC(min) → first /CS low ≥ **20 µs** (t_VSL); program/erase ignored until **5 ms** (t_PUW) after VCC passes V_WI (1.0–2.0 V) | Only on a real power-up (cell fitted, ship-mode exit): +3V3 rises in ≈ 0.1–0.15 ms (§3) and the MCU boot takes longer than 20 µs. The first save comes much later than 5 ms | [WB §9.3] |
| Power-down entry / exit | B9h → power-down within **t_DP 3 µs**; ABh → standby within **t_RES1 3 µs** | | [WB §9.6] |
| Software reset | 66h then 99h → **t_RST 30 µs**, no command accepted meanwhile | | [WB §6.4, §9.6] |
| Erase/program suspend | 75h → BUSY clears within **t_SUS 20 µs** | Not needed here (Gotchas) | [WB §8.2.19, §9.6] |
| A full save | ≈ 25 KB = 7 sectors + ≈ 100 pages: **≈ 0.35 s typ, ≈ 3.1 s worst case** (7 × 45 ms + 100 × 0.4 ms; 7 × 400 ms + 100 × 3 ms) 🔶 | Erase dominates. Pre-erasing removes it (Firmware rule 6): then ≈ 40 ms typ, 0.3 s max | from [WB §9.6] |
| A full read | ≈ 25 KB at 50 MHz quad ≈ **1 ms** | Clock speed doesn't matter for user data | 🔶 |

### Gotchas

- **Read timing doesn't close at 100 MHz without SSHIFT (found 2026-11-29; corrects the 2026-11-28 note).** The flash changes its output after the **falling** CLK edge; the STM32 samples on the next **rising** edge, half a period later, unless SSHIFT moves the sample to the falling edge **[ST-RM0433 QUADSPI_CR SSHIFT]**. Read path: t_CLQV 6 ns + ≈ 0.4 ns of trace (out on CLK, back on IO) + t_s(IN) 1.5 ns ≈ **7.9 ns**.
  - **SSHIFT off:** needs T/2 ≥ 7.9 ns → **f ≤ ≈ 63 MHz**. Hold is easy (half a period plus t_CLQX). The old note checked 133 MHz against the full 7.5 ns period and implied 100 MHz was fine without SSHIFT; at 100 MHz the window is 5 ns.
  - **SSHIFT on:** setup needs T ≥ 7.9 ns → f ≤ ≈ 126 MHz, but hold becomes t_CLQX 1.5 ns + 0.4 ns ≈ 1.9 ns against t_h(IN) **2 ns (rev Y) / 3.5 ns (rev V)**: fails on paper. In practice it works (the CLK pad's own output delay is on the data's side), which is why most W25Q designs run ≈ 100 MHz with SSHIFT, but no datasheet guarantees it.
  - **Decided 2026-11-29 (firmware only, rev 1 user data):** run QUADSPI at **≈ 50 MHz with SSHIFT off** (HCLK 200 MHz / 4, or 240 MHz / 5 = 48 MHz). It closes on paper on both silicon revisions with ≥ 2 ns margin, it is the Read Data 03h limit too (so single-line commands work at the same clock), and it costs nothing (a full read ≈ 1 ms; writes are set by the flash). **The hardware decision of 2026-11-28 stands:** GPIO speed medium, no series resistor on CLK; at 50 MHz it has even more margin.
  - **If images, fonts or video ever move to this flash** (memory-mapped reads), re-run Still-to-verify 3 at 100 MHz with SSHIFT on before raising the clock: that's where the clock starts to matter (scattered small reads ≈ 1.7 µs each at 50 MHz, ≈ 0.8 µs at 100 MHz). Full-screen images don't need it: 150 KB reads in ≈ 6 ms at 50 MHz, against the panel's own ≈ 5.1 ms minimum per frame (76,800 writes × 66 ns, §8). Uncompressed video is limited by capacity, not speed: 16 MB ≈ 3.5 s at 320 × 240 × 16-bit, 30 fps (4.6 MB/s, < 20 % of the 50 MHz bandwidth); MJPEG through the H743's hardware JPEG codec at ≈ 10–15 KB per frame 🔶 fits ≈ 35–55 s. Longer video means a W25Q256/512 (same SOIC-8 footprint, 4-byte addressing): rev 2 parking lot. Above ≈ 100 MHz or with high-speed pins, move TP23–TP28 next to U5 (Placement).
- **+3V3 never turns off, so the flash's state survives every MCU reset.** A watchdog, brown-out, SWD flash or DFU reset leaves the flash exactly as it was: possibly in **power-down** (where it ignores every command except ABh, including Read Status and Reset), possibly **still erasing or programming** (BUSY = 1: the operation carries on and finishes), possibly **suspended**, with WEL or volatile status bits set. A boot driver that sends a Read JEDEC ID first and sees 0xFF has to assume this, not a dead chip. Boot sequence: Firmware rule 2.
- **A reset command during an erase corrupts it.** 66h/99h terminates any ongoing or suspended erase/program and "data corruption may happen"; Winbond says to check BUSY and SUS first **[WB §8.2.37]**. So the boot sequence waits for BUSY = 0 before resetting.
- **What actually interrupts a save.** On battery the firmware controls every power-off: the save runs on `[2nd][ON]` before Stop, and ship mode is entered only after it. What it doesn't control: **the cell being pulled** (inside the case, so rare), the BQ25895's **12–18 s ON-key hard reset** (§2, §9; only when the firmware is already hung), and an **MCU reset mid-save** (watchdog). In the last case the flash finishes the page or sector it is on, but the rest of the save never happens. So the store must survive one half-written copy (rule 5). The low-battery cutoff (~3.6 V on VBAT) is far above the flash's 2.7 V floor; a dying cell isn't the risk.
- **Single copy, erase-then-write, loses everything on an interrupted save.** That's what the F429 code does today (`Persist_Save`: erase sector 11, write, XOR checksum). On the W25Q, with 16 MB to spare, use two or more slots with a sequence number (rule 5).
- **BOR3 (2.62 V) is below the flash's 2.7 V minimum.** In 2.62–2.7 V the MCU still runs and the flash is out of spec. Unreachable in normal use (the firmware stops writing at ~3.6 V VBAT), but it's why the "no writes below the battery warning" rule exists rather than relying on BOR.
- **Endurance only matters with one slot.** 100k cycles per sector: one fixed slot saved 50 times a day lasts ≈ 5.5 years; rotating through 16 slots, ≈ 90 years. 🔶 (50 saves a day is a heavy user.)
- **ES0392 QUADSPI errata (§2.7), what each means here:**
  - **2.7.1** (rev Y only): indirect write with dummy cycles loses the first nibble. **Not hit**: Page Program (02h) and Quad Page Program (32h) have no dummy cycles. Don't add any to a write command.
  - **2.7.2**: indirect read with only a data phase hangs QUADSPI. **Not hit**: every command here has an instruction phase.
  - **2.7.3**: writing 0 to QUADSPI_CCR hangs it; only toggling EN recovers. Watch HAL de-init paths.
  - **2.7.4** (all revisions): internal timing can make the peripheral fail; **run ST's workaround sequence after every reset** (Firmware rule 1).
  - **2.7.5**: in memory-mapped mode the last byte of the FSIZE region reads 0x00 and a re-read stalls the AXI bus. Not hit in indirect mode; matters only if fonts or images ever move here (set FSIZE one size larger).
  - **2.7.6**: HCLK as the kernel clock with PRESCALER = 0 gives a non-50 % duty cycle. Not hit: at 200–240 MHz HCLK the prescaler is ≥ 3 for 50 MHz. Odd divisions give 40/60 % duty (e.g. /5), which still meets the flash's ≥ 3.4 ns high/low time.
- **Keep the factory status registers.** QE is fixed, DRV = 25 % (the -IQ default) is the gentlest edge on the IO lines when the flash drives them, and block protection is off. Writing non-volatile status bits costs 10–15 ms and wears them; nothing here needs it.
- **Quad reads at 4-byte-aligned addresses.** The AC table's note 6 says "4-bytes address alignment for Quad Read" **[WB §9.6 note 6]**. Lay the data out on 4-byte (better, 256-byte page) boundaries.
- **U5 sits in the FFC corridor** (2.16 mm tall under the display cable; ROUTING_PLAN "Checked and left as is"). Open with the cable-path check; the fallback is the WSON-8 6 × 5 W25Q128JV**P**IQ (0.80 mm max, C190862, Extended, $3.24), which needs a new footprint. Its exposed pad is unconnected: leave it floating or on GND, and **no exposed vias under it** **[WB §10.3]**.

### Placement and routing (board file, 2026-11-29)

All on B.Cu, east of the MCU (U1 at (126.5, 66), 180°), placed by hand on 2026-11-28 to shorten the traces (ROUTING_PLAN Progress log). **Not routed yet: stage 6.** DRC 0 errors, parity 0.

| Item | As placed | Note |
|---|---|---|
| U5 | (151.7, 61.4), 180°: pins 5–8 (IO0, CLK, IO3, VCC) on the west side at x 148.11, facing the MCU; pins 1–4 (NCS, IO1, IO2, GND) on the east side at x 155.29 | NCS, IO1 and IO2 arrive at the far side of the package: they pass under U5 on an inner layer or round its ends |
| C35 | (146.1, 60.2), 270°: +3V3 pad 2.0 mm from pin 8 | U5's GND (pin 4) is on the opposite corner: give it its own via to In1/In4 |
| R15 | (157.3, 60.0), 90°: NCS pad 0.3 mm from pin 1's row | |
| MCU pins | IO2 pin 1 and IO3 pin 23 on U1's east side (x 134.18), CLK pin 36 on the south side, NCS pin 92 and IO1 pin 78 on the north, **IO0 pin 66 on the west side** (x 118.83) | The QUADSPI AFs leave the LQFP from all four sides (PIN_PLAN: PE2 is the only IO2 option; PD11–PD13 are FMC) |
| Estimated lengths, MCU → U5 | CLK ≈ 32 mm, IO2 ≈ 23, IO3 ≈ 24, NCS ≈ 28, IO1 ≈ 37, IO0 ≈ 30 (under U1 on In2) or ≈ 45 (round the top) | ROUTING_PLAN Progress log, 2026-11-28 |
| Test pads | TP23–TP28 at x 172.7–177.7, y 57.5–60.0: **≈ 17–25 mm beyond U5** | Route them as a continuation past U5 (MCU → U5 → TP), not as a branch near the MCU. That makes CLK ≈ 57 mm end to end: inside the ≈ 70 mm no-termination length for medium-speed edges, **over the 45 mm for high speed**. Fine at the recommended 50 MHz / medium; if anyone moves to high or very-high speed, move the pads next to U5 or drop them |
| Via sites | SW13's keep-out (y ≤ 59.9, x 144.5–152.6) covers U5's top row: C35's +3V3 via at x < 144.5, its GND via below y 59.9; U5's vias below y 59.9 or in the gap x 152.6–159.6 | ROUTING_PLAN Progress log |
| Layers | B.Cu references In4 GND; In2 references In3 (+3V3) first. All six nets lie west of the SYS trunk, so they don't cross its gap in In3 | ROUTING_PLAN stage 1 rules |

### Firmware (all the rules this block creates)

QUADSPI bank 1, indirect mode, SDR, 24-bit addresses (3-byte addressing covers all 16 MB). Pins at GPIO speed medium (decided 2026-11-28). **AFs are mixed:** PB2 CLK, PC9 IO0, PC10 IO1, PE2 IO2 and PA1 IO3 are **AF9**, but PB6 NCS is **AF10** (ST CubeMX database, checked 2026-11-30).

1. **After every MCU reset, run the ES0392 2.7.4 sequence** before configuring QUADSPI (it must finish within 127 kernel clocks of the first CCR write: run it with interrupts masked). Then set the clock: **≈ 50 MHz, SSHIFT off** (Gotchas; decided 2026-11-29, replaces "60–100 MHz"; revisit for memory-mapped assets), FSIZE = 23 (16 MB), CSHT ≥ 50 ns of /CS high (5 cycles at 50 MHz covers the post-erase t_SHSL2).
2. **Boot sequence (the flash may be in any state, Gotchas):** send **ABh** (release power-down) and wait ≥ 3 µs → read Status-1 until **BUSY = 0** (allow up to 2 s for a 64 KB erase someone started) → if **SUS = 1**, send Resume (7Ah) and wait for BUSY = 0 again → **66h + 99h**, wait ≥ 30 µs → read the JEDEC ID (9Fh: EFh 40h 18h for -IQ; 70h 18h would be an -IM part **[WB §8.1 ID table]**) and Status-2 (QE = 1). Any mismatch: report a storage fault and run without saving, never erase on a bad ID.
3. **Commands to use:** Fast Read Quad I/O **EBh** (6 dummy cycles incl. the mode byte, M7–M0 = Fxh so continuous-read mode never starts) or Quad Output **6Bh** (8 dummy); Quad Page Program **32h** (no dummy: avoids erratum 2.7.1); Sector Erase **20h**; Write Enable 06h before each program/erase; poll Status-1 BUSY (or use QUADSPI auto-polling mode). Never send an empty-instruction read (2.7.2) and never write 0 to CCR (2.7.3).
4. **Never write the status registers** (QE fixed, DRV default, no block protection needed).
5. **Store layout:** at least two slots (better 8–16, rotating), each a whole number of 4 KB sectors, each with magic, version, **sequence number** and a CRC-32 (in place of today's XOR). Save = erase the oldest slot, program it, read it back and check the CRC; the valid copy with the highest sequence number wins at boot. An interrupted save then only ever loses the save in progress. Keep the existing `PersistBlock_t` / `ProgramFlashBlock_t` contents and per-section versions.
6. **Pre-erase the next slot** after each save finishes (and at boot if it isn't blank), so the `[2nd][ON]` save is program-only: ≈ 40 ms typ instead of ≈ 0.35 s typ / 3 s worst case. Keep the "Saving..." text regardless.
7. **No erase or program below the low-battery warning** (~3.6 V VBAT, charger ADC; Cross-IC checklist) and none in the first 5 ms after a cold power-up (t_PUW; automatic with this boot flow).
8. **Stop mode:** send **B9h** (power-down, 1 µA typ instead of 10 µA standby, 20 / 60 µA worst case) after the save and before Stop; on wake, ABh and ≥ 3 µs before the first command. It also locks the chip against stray writes while the MCU sleeps. Pins may go to analog in Stop: R15 holds /CS high.
9. **Don't read the flash in normal running.** Everything is loaded to RAM at boot; the flash is touched only at boot and on save. That's why erase-suspend (75h) isn't needed.
10. **If MDMA or DMA is used** for the transfers, put the buffers in non-cacheable RAM or clean/invalidate the D-cache around them (H7 cache rule). Polling is enough for ≈ 25 KB.

### Still to verify ⚠️

1. ~~**ID and status at bring-up:** JEDEC ID EFh 40h 18h; Status-2 bit QE = 1; Status-3 DRV = 11 (confirms the -IQ part was fitted).~~ ✅ **First board (2026-12-09):** EF 40 18, SR1 00, SR2 02 (QE = 1), SR3 60 (DRV = 11): the -IQ part. Bring-up `qspi test` (erase, 02h and 32h page programs, reads in 03h, 6Bh and EBh) passes on the last sector at 50 MHz.
2. **Logic analyser on TP23–TP28** at the chosen clock: /CS high ≥ 50 ns after erase/program, CLK duty, 6 dummy cycles on EBh.
3. **Read margin:** write a pseudo-random 1 MB pattern and read it back at 50 MHz, then at 80 and 100 MHz with SSHIFT off and on, at room temperature and warm (MCU at 480 MHz in the closed case). Confirms the timing analysis and shows how much margin 50 MHz has.
4. **Power-cut test:** start a save, cut the cell (bench supply on BAT) at random points over ≈ 50 tries, and check boot always finds a valid copy (rule 5). Repeat with a watchdog reset in place of the power cut (the flash keeps erasing: rule 2's BUSY wait).
5. **Stop current with the flash in power-down** (part of §3's "Off" current check; expect ≈ 1 µA here).
6. **FFC over U5:** ✅ decided 2026-12-01 (user): the cable is flexible enough and has the room; U5 stays a SOIC-8.

---

## 6. AW9364: backlight driver

**Role:** four 20 mA low-side constant-current **sinks** for the panel's backlight: four LEDs in parallel with one common cathode (LEDK). The anodes (LEDA) go to SYS, the same supply as the chip's VIN, and all four LEDx outputs are joined on LEDK. Brightness is set by counting rising edges on EN (PD12), not by PWM. *Corrected 2026-11-27; the first version said "sources" (BOM_DRAFT correction 7).*

**What this section is:** the backlight written up as a subsystem (like §3 and §4) on 2026-11-29, from the netlist, the board file (KiCad Python API), a full re-read of the AW9364 datasheet (Awinic V2.3, Feb 2018, local copy `AW9364DNR_LEDDriver.pdf`) and the panel's §4.4. Part numbers and prices stay in BOM_DRAFT block 8. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **The supply is a bare cell.** On battery SYS ≈ VBAT, 3.5–4.2 V over the useful range (Power tree, item 1), and the LEDs need Vf = 3.2 V typ / 3.4 V max **[ER §4.4]**. That leaves only 0.1–1.0 V of headroom. A resistor on that headroom gives I = (SYS − Vf) / R, which is a **2–3× brightness swing** from a full cell to a low one. A boost LED driver would fix that, but it needs an inductor and makes switching noise, which you don't want next to the display FFC.
- **Why the AW9364:** a linear sink with a **50 mV typ / 170 mV max dropout at 20 mA** **[AW EC]**, so the current stays constant down to SYS ≈ Vf + dropout. It has no inductor and no switching noise, and needs one 1 µF cap. 16 brightness steps come from one GPIO. DFN-8 2 × 2 mm, 0.75 mm tall.
- **Alternatives** (BOM_DRAFT block 8): PWM'd N-FET + resistor (≈ $0.01, Basic parts, but the swing above unless firmware scales the duty from the battery ADC, with Vf spread and temperature still uncorrected); CAT3604 charge pump (0 in stock).
- **Stock:** 6,908 at JLCPCB, $0.19, Extended (+$3.07 per order) (`PRICING.md`).

### Circuit (from the netlist and board file, 2026-11-29) ✅

```
SYS ──┬─ C37 1 µF ── GND                        ┌─ LED1 8 ┐
      ├─ VIN 3                U7 AW9364DNR      ├─ LED2 7 ├─ LEDK ── TP29 ── J4 48/49 ══ FFC ══ carrier J2 2/3 ── panel LEDK (pin 1)
      └─ J4 46/47 ══ FFC ══ carrier J2 4/5 ── LEDA1–4 joined (panel pins 2–5)
PD12 (U1 pin 59) ── BL_EN ── TP30 ── EN 2        ├─ LED3 6 │      (4 LEDs in parallel: anodes on SYS, common cathode into the sinks)
                              (150 kΩ internal  └─ LED4 5 ┘
                               pull-down)       PGND 1, AGND 4, EP 9 ── GND
```

The board matches the netlist pad for pad (U7 1 GND, 2 BL_EN, 3 SYS, 4 GND, 5–8 LEDK, 9 GND). Current path: SYS → LEDA → the four LEDs → LEDK → U7's sinks → GND. Every LED milliamp goes out and back through the FFC, two conductors each way.

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| U7 | AW9364DNR, DFN-8 2 × 2 EP | VIN 2.8–5.5 V; 4 sinks, 20 mA typ each (16.5–23.5 mA) at the 100 % setting, ±5 % matching (±1 % typ); dropout 50 mV typ / 170 mV max at 20 mA. The datasheet only draws separate LEDs; here the four sinks share one node. Each sink still regulates its own current, so they just add, and the panel shares the total among its LEDs by their Vf matching. That's how the panel is specified anyway (70–80 mA, "4-chip parallel") | ✅ [AW EC, Fig 2], [ER §4.4] |
| C37 | 1 µF X5R 50 V 0603 (C15849, Basic) | The datasheet's only support part (Fig 2). 50 V because it shares C15849 with other 1 µF positions; at ≤ 4.4 V its DC-bias loss is small. It also adds to SYS's bulk (BOM_DRAFT block 3) | ✅ [AW Fig 2] |
| — | EN pull-down: none fitted | EN has an **internal 150 kΩ pull-down** (pin table), so the backlight is off whenever PD12 isn't driven: reset, DFU, unprogrammed MCU. The H7's GPIOs come out of reset in analog mode (high-Z) | ✅ [AW pin table] |
| TP29, TP30 | test pads | LEDK (sink headroom: the voltage on LEDK *is* the dropout the chip has to work with) and BL_EN (scope the edge train) | BOM_DRAFT block 11 |

### Brightness steps

I = 20 − 1.25 × (n − 1) mA per channel, n = rising edges since shutdown **[AW Table 1]**. The total is 4×. **The firmware uses n = 4…16** (see Gotchas: the 80 mA cap).

| n | mA / ch | Total typ | Total worst (×1.175) | Note |
|---|---|---|---|---|
| 1 | 20 | 80 | **94** | over the panel's 80 mA max: not used |
| 3 | 17.5 | 70 | 82 | still over: not used |
| **4** | **16.25** | **65** | **76** | brightest used |
| 6 | 13.75 | 55 | 65 | |
| 8 | 11.25 | 45 | 53 | |
| 10 | 8.75 | 35 | 41 | |
| 12 | 6.25 | 25 | 29 | |
| 14 | 3.75 | 15 | 18 | |
| 16 | 1.25 | 5 | 6 | dimmest |

The steps are **linear in current**, and the eye is closer to logarithmic: 4 → 5 is −8 %, 15 → 16 is −50 %. A user brightness control with ~8 levels feels even if it uses a spread subset, e.g. n = 4, 7, 10, 12, 13, 14, 15, 16 🔶.

### Limits

| Item | Limit | Source |
|---|---|---|
| VIN, EN | −0.3 to **6 V** absolute max; VIN operating **2.8–5.5 V**. SYS (2.15–4.4 V) is inside the maximum. Below 2.8 V the chip isn't specified, but the firmware's low-battery cutoff comes well before that | [AW Abs Max, EC] |
| EN levels | V_IH ≥ 1.5 V, V_IL ≤ 0.3 V. PD12 drives 0 / 3.15 V. EN never exceeds VIN: +3V3 ≤ SYS always (the RT8059 can only step down, §3), so the EN pin can't back-feed the chip | [AW EC] |
| Constant-current headroom | SYS ≥ Vf + V_DO: **3.25 V typ, 3.57 V worst** (3.4 V Vf max + 170 mV) at 20 mA/ch; a little lower at the 16.25 mA cap (lower Vf). With USB in, SYS ≥ VSYS_MIN (3.5–3.65 V), so it's at full current; on battery it starts to dim somewhere in 3.25–3.57 V, gradually (the datasheet's "LED Current vs Dropout" curve) | [AW EC, Efficiency], [ER §4.4], [TI-BQ5 §7.5] |
| Current | 16.5 / 20 / 23.5 mA per channel at n = 1 (−17.5 % / +17.5 %); panel 70 typ / **80 mA max** total ("normal" forward current; no absolute maximum given) | [AW EC], [ER §4.4] |
| Quiescent | 330 µA typ running (EN high); **shutdown 0.1 µA typ / 1 µA max** (VIN 5.5 V). With EN high, PD12 also feeds the 150 kΩ pull-down: 21 µA | [AW EC] |
| Dissipation | P = (SYS − Vf) × I_total. At the cap, typ: (4.2 − 3.1) V × 65 mA ≈ **72 mW** on a full cell. Worst: SYS 4.4 V (USB in, full cell), Vf ≈ 2.9 V 🔶, 76 mA → **≈ 115 mW → +9 °C** at θJA 76 °C/W. Limit 0.44 W (25 °C), T_J 125 °C max | 🔶 from [AW Abs Max] |
| Thermal protection | Outputs off at 145 °C, back on below 125 °C (20 °C hysteresis). Not reachable here | [AW Over Thermal Protection, EC] |
| ESD | ±8 kV HBM on every pin | [AW Abs Max] |
| Efficiency | η = Vf / SYS: ≈ 75 % at 4.2 V, ≈ 88 % at 3.6 V. The loss is the headroom, so it's highest on USB or a full cell | [AW Efficiency] |

**What it costs the battery** 🔶: at the cap the backlight takes ≈ 65 mA from SYS (≈ 0.24 W), against ≈ 0.5–0.75 W for +3V3 at the MCU's 148–226 mA typ (BOM_DRAFT block 3). So it's **roughly a quarter of the run-time load at full brightness**, and ≈ 0.09 W at n = 12. Brightness is the biggest knob the user has on battery life after the Pi.

### Timing

From the electrical table and Figure 7 **[AW EC, Fig 7, Enable Input]**:

| Item | Value | Note |
|---|---|---|
| Start-up (T_ON) | 20 µs typ; Figure 7 marks the **first high as > 20 µs** ("the ready time is recommended to be greater than 20 µs") | The first edge sets n = 1 (brightest). Hold it ≥ 50 µs before the next edge |
| Pulse high (T_HI) | ≥ 0.5 µs, **no maximum** | A high can be as long as you like: the level holds while EN stays high |
| Pulse low (T_LO) | **0.5–500 µs** | > 500 µs isn't a valid pulse; the gap 500–800 µs is undefined |
| Shutdown delay (T_OFF) | **800–2500 µs** with EN low; Figure 7 marks **T_SHDN > 2.5 ms** to be sure of a shutdown | A shutdown resets the count; the backlight is dark for that time |
| Deglitch | an internal filter on EN; width not given | So edges must be clean ≥ 0.5 µs pulses; short spikes are ignored |
| Count past 16 | **Figure 7 shows edge 17 back at 16/16** (n wraps to 1) | 🔶 read off the figure; the text doesn't say it. Check on the bench |

A full set from off: EN low ≥ 2.5 ms → first rising edge, hold ≥ 50 µs → (n − 1) × [low 2 µs, high 2 µs] → leave high. For n = 16: ≈ 2.5 ms + 110 µs.

### Gotchas

- **It's a current *sink*: the LEDx pins go to LED cathodes** ("connect to the LED cathode", pin table; Figure 2 puts the anodes on VIN). The panel has one common cathode (LEDK) and four anodes **[ER pin table, §4.4]**, so the four sinks are joined on LEDK and LEDA goes to SYS.
- **Full brightness can over-drive the panel; firmware caps it at 4 edges.** The per-channel spread at the 20 mA setting is 16.5–23.5 mA **[AW EC]**, and one internal resistor sets all four channels **[AW Description]**, so on a high-reading part all four read high together: 66–94 mA total. The panel's forward current is 70 typ / **80 mA max** **[ER §4.4]**. Scaling the +17.5 % to each step, the brightest setting whose worst case stays ≤ 80 mA is **4 edges** (16.25 mA/ch: 65 mA typ, ≤ 76 mA worst). 3 edges can reach 82 mA. That costs ≈ 19 % of the chip's maximum light. 🔶 The scaling assumes the error is proportional at every step. The panel's 80 mA is a "normal" maximum, not an absolute one, so the cap is a margin, not a damage line. **Bench:** run the board from a bench supply and read its current with the backlight at n = 1 and then off; the difference is the LED current (plus 0.33 mA quiescent). If it's ≤ 80 mA with margin, the cap can be relaxed for that board.
- **Brightness isn't PWM.** Don't drive EN from TIM4 PWM: every rising edge counts one step, so a PWM stream would sweep the level, and a low longer than ≈ 0.8 ms turns the chip off.
- **An interrupt inside a low phase can turn the backlight off.** A low stretched past 500 µs isn't counted as a pulse, and past 800 µs it can shut the chip down. Only the *low* phase has a maximum, so put just each ≈ 2 µs low inside a critical section (interrupts masked) and let the highs be preempted. That keeps interrupt masking to a few µs at a time, not the whole ≈ 100 µs train.
- **Every change from off flashes full brightness for ~50 µs**, because edge 1 is n = 1. That's harmless: tens of microseconds at ≤ 94 mA.
- **A shutdown and recount gives a ≈ 2.5 ms dark gap.** That's probably a faint visible flick 🔶. If the count wraps after 16 (Timing, last row), level changes can avoid the gap: k more edges = k steps dimmer, (16 − k) edges = k steps brighter (going through the wrap, so n = 1–3 for a few µs). This needs the firmware to track n, which it does anyway.
- **The count is the firmware's state, and the chip can't be read back.** If they disagree (a missed or extra edge), the only resync is a shutdown and recount. Whenever the MCU resets, EN floats, the pull-down holds it low, and the chip shuts down after 0.8–2.5 ms. So both forget together. Firmware should still start every boot with a full ≥ 2.5 ms low, in case a reset was shorter than that.
- **Keep BL_EN away from switch nodes.** A coupled spike past the deglitch filter would be counted as an edge: one step dimmer until the next recount. The deglitch filter makes this unlikely, and a wrong step is cosmetic, but route BL_EN (stage 8) clear of L1/U2 SW and L3/U8 SW_5V. It's slow, so it may cross the SYS trunk on In2 (ROUTING_PLAN stage 2 rules).
- **Backlight on only after the panel shows a frame.** At power-up the ILI9341's GRAM is random, so lighting the backlight first shows noise or white. Order: panel reset → init → first frame written → backlight on. To turn off: backlight off first, then display off / sleep in (§8).
- **Stop mode keeps the GPIO state.** If PD12 is high when the MCU enters Stop, the backlight stays on at 65 mA. Drive PD12 low (or set it to analog, letting the pull-down win) before Stop; the chip then draws ≤ 1 µA. On wake, recount from off.
- **Headroom sets the low-battery look.** Below SYS ≈ 3.3–3.6 V the backlight dims on its own as the dropout runs out. The firmware warns at ~3.6 V, so the user sees the warning before the dimming. With a dim setting (lower Vf) the dimming starts later.

### Placement and routing (board file, 2026-11-29) ✅

All on B.Cu, beside J4's right-hand end (J4's LEDK pads 48/49 at x 157.4–157.9, U7 at x 163), so LEDK is ≈ 6 mm. Placed in `place/place_main.py` and routed in stage 2 (`route/route_power.py`, frozen). DRC 0 errors, parity 0.

| Item | As placed | Note |
|---|---|---|
| U7 | (163.10, 95.00), 180°, B.Cu | 0.75 mm tall: no height limit in this zone |
| C37 | (163.10, 98.00), 3 mm from VIN, joined by a 0.4 mm SYS track | ✅ a linear sink with no switching current; the datasheet gives no layout rule and 3 mm is fine (ROUTING_PLAN stage 0) |
| SYS | from the trunk via (166.0, 98.3) by a 0.4 mm B.Cu track to C37 and pin 3; the same via feeds J4 46/47 (LEDA) by 0.4 mm along y 98.95 | ✅ 80 mA in 0.4 mm outer copper: ≈ 1 mV |
| LEDK | pins 5–8 joined by 0.25 mm stubs onto a 0.3 mm spine at x 161.65, then 0.3 mm along y 96.55 to J4 48 and 49; TP29 at (164.8, 92.3) | ✅ 14.3 mm of track in all; ≈ 0.02 Ω, ≈ 2 mV at 80 mA |
| Ground | PGND (1) and AGND (4) tied by 0.25 mm tracks to the EP, one GND via at (163.10, 96.90) to In1/In4 | ✅ the datasheet asks only that the EP go to GND. One via is enough at ≤ 115 mW (even at twice the datasheet's θJA it's < +20 °C) |
| BL_EN | U7 pin 2 → 0.25 mm B.Cu to TP30 (167.5, 97.0); **PD12 (U1 pin 59, at 118.8, 68.0) → TP30 is not routed yet** (stage 8, ≈ 50 mm) | stage 8: keep clear of switch nodes (Gotchas) |

### Firmware (all the rules this block creates)

PD12: GPIO push-pull output, low speed, no pull. It's left in analog mode until the backlight is first needed. Keep the current level n in a variable.

1. **Set a level from off:** PD12 low ≥ 2.5 ms → high, hold ≥ 50 µs → (n − 1) times: [enter critical section, low, wait 2 µs, high, exit critical section], wait ≥ 2 µs → leave high. Time the waits with the DWT cycle counter (≥ 0.5 µs is the datasheet's minimum, so 2 µs leaves margin for the deglitch filter); read the GPIO back after each BSRR write so the delay starts when the pin has actually moved.
2. **Never send fewer than 4 edges** (n = 4 brightest, 16 dimmest) until the bench measurement relaxes it for a given board.
3. **Changing level while on:** a shutdown and recount (rule 1) always works; that gives a ≈ 2.5 ms dark gap. If the bench confirms the wrap after 16, use relative counting instead (Gotchas).
4. **Boot:** always start with a full ≥ 2.5 ms low, then light the backlight only after the panel has its first frame (§8).
5. **Off / Stop / power-off screen:** PD12 low (or analog) before Stop, ship mode or DFU; then the chip draws ≤ 1 µA. On the new board, "off" can be **backlight off + ILI9341 display off / sleep in**: the panel has its own GRAM in 8080 mode, so the RGB-mode white fade (CLAUDE.md "Known issues") doesn't happen there 🔶 (§8).
6. **Save the user's level** in the persist block and restore it at boot.
7. **User brightness control (wanted feature, decided 2026-11-29):** the TI-81's `[2nd][UP]`/`[2nd][DOWN]` contrast keys step the backlight brightness on this board. It replaces the original's contrast adjustment and is the same in spirit (CLAUDE.md "Deliberate Deviations", updated). `[2nd][UP]` = brighter, `[2nd][DOWN]` = dimmer; show a 0–9 level in the upper right while adjusting, as the TI-81 does (guidebook p. 1-5). Ten levels fit inside n = 4…16 with a spread subset weighted toward the dim end, e.g. n = 16, 15, 14, 13, 12, 11, 10, 8, 6, 4 🔶 (Brightness steps: the eye is closer to logarithmic). Saved and restored by rule 6.
8. **Low battery:** optionally drop to a dimmer level at the ~3.6 V warning to stretch the run time (≈ 25 % of the load at full brightness).

### Still to verify ⚠️

1. **Current at n = 1 and n = 4:** supply current with the backlight on minus off (cap check, Gotchas). Expect 80 / 65 mA typ.
2. **Count wrap after 16:** send 17 edges and check the level returns to n = 1 (Timing). Decides firmware rule 3.
3. **Headroom:** run from a bench supply on BAT, sweep SYS 4.2 → 3.0 V at n = 4 and log the current; check that dimming starts below ≈ 3.5 V. Measure LEDK at TP29 (the sink's dropout) at a full cell.
4. **Recount flicker:** is the ≈ 2.5 ms dark gap visible? If not, rule 3 doesn't matter.
5. **EN noise:** with the charger and U8 switching at full load, run for a while at a fixed level and check it never steps on its own (BL_EN routing).

---

## 7. TPD4E05U06: USB protection

**Role:** everything that keeps a static zap, a hot plug or a bad cable at the USB-C port from reaching the MCU and the charger. U6 (a four-channel TVS diode array) clamps **D+, D−, CC1 and CC2** right behind J2; R18/R19 + C38/C39 isolate and filter the CC lines in front of the ADC pins; C18 and the BQ25895's own 22 V rating cover VBUS. The rest of the USB-C path (advertisement, current rules, footprint, trace widths) is in [§10](#10-usb-c-connection-subsystem).

**What this section is:** the USB protection written up as a subsystem (like §3, §4 and §6) on 2026-11-29, from the netlist, the board file (KiCad Python API), a full re-read of the TPD4E05U06 datasheet (TI SLVSBO7O, Aug 2024, local copy `TPD4E05U06_TI.pdf`) and the STM32H743's pin ratings (DS12110 rev 7, Tables 119, 120, 156). Part numbers and prices stay in BOM_DRAFT block 6. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **What needs protecting.** Four lines from the connector reach chips: D+ and D− (to PA12/PA11, the MCU's USB PHY) and CC1/CC2 (to Rd and, through 10 k, to the ADC on PC4/PC5). A finger or a charged cable end touching the port can put an IEC 61000-4-2 discharge on any of them (≈ 30 A peak, sub-ns rise at 8 kV contact). The MCU's own pin protection is rated for handling (HBM), not for a system-level zap.
- **Why the TPD4E05U06:** exactly four channels in one 2.5 × 1.0 mm USON-10, **±12 kV contact / ±15 kV air** (IEC level 4), **5.5 V stand-off** (above anything D± or CC carry: D± ≤ 3.6 V, CC ≤ 2.18 V at the sink), **0.5 pF** per line (irrelevant at 12 Mb/s; the part is built for 6 Gb/s), 10 nA max leakage. The NC pins let the traces run straight through the package ("flow-through"). **[TI-TPD §1, §5.2, §5.4, T4-2]**
- **What it doesn't cover, on purpose:** VBUS (the 5.5 V stand-off is below what VBUS can ring to; C18 and the charger's 22 V rating take it, see Gotchas), SBU1/SBU2 (unconnected), the shell (straight to GND).
- **Stock:** 22,012 at JLCPCB, $0.084, Extended (+$3.07 per order) (BOM_DRAFT block 6). The USBLC6-2SC6 (local datasheet) is the common alternative, but it covers only two lines and wants a VBUS pin.

### Circuit (from the netlist and board file, 2026-11-29) ✅

```
J2 D+ (A6+B6) ── U6 pins 4 + 7 ────────────────────────────────── PA12 (U1 pin 71)
J2 D− (A7+B7) ── U6 pins 2 + 9 ────────────────────────────────── PA11 (U1 pin 70)
J2 CC1 (A5)   ── U6 pins 1 + 10 ─┬─ R16 5.1 k ─ GND   ≈ 75 mm   ┌ R18 10 k ─┬─ PC4 (pin 32)
                                 └─ TP21 ─────────────────────────┘    C38 100 nF ─ GND
J2 CC2 (B5)   ── U6 pins 5 + 6 ──┬─ R17 5.1 k ─ GND   ≈ 75 mm   ┌ R19 10 k ─┬─ PC5 (pin 33)
                                 └─ TP22 ─────────────────────────┘    C39 100 nF ─ GND
U6 GND pins 3, 8 ── GND.  Each NC pin is on its channel's net (flow-through), since 2026-11-29
J2 VBUS ── VBUS pour (In2) ── C18 4.7 µF at U2 pin 1      (no TVS on VBUS)
J2 shell tabs 1–4, GND pins ── GND
```

**Pin assignment changed 2026-11-29** to follow J2's pin order (it was D+ 1, D− 2, CC1 4, CC2 5, NC pins unconnected; Gotchas). The board matches the netlist pad for pad. **Routed 2026-11-30 (stage 3, `route/route_usb.py`):** J2 → U6 → Rd → TP21/TP22 and the D± pair to U1; J2's VBUS pads were stage 2. The CC runs from TP21/TP22 to R18/R19 are stage 8.

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| U6 | TPD4E05U06DQAR, USON-10 | See "Why this part". The four channels are identical: TI says any I/O can protect any line ("the symmetry … provides flexibility") | ✅ [TI-TPD §7.2.1.2.1] |
| R16, R17 | 5.1 kΩ 1 % | Rd (§10). They sit after U6, so the clamp, not the resistor, takes the zap | ✅ §10 |
| R18, R19 | 10 kΩ 1 % | With C38/C39, a 1 ms low-pass between the long CC run and the ADC pins: whatever reaches the end of 75 mm of track (coupled noise, the residue of a clamped zap) is filtered before PC4/PC5. They also stop the hold caps loading CC at DC | 🔶 |
| C38, C39 | 100 nF X7R | ADC hold caps (§10), and the filter cap above. A clamped ESD pulse (≈ 10–14 V for ≈ 100 ns, U6's TLP figures) through 10 k into 100 nF moves the pin by **≈ 1.4 mV** (14 V × 100 ns / 1 ms) | 🔶 from [TI-TPD §5.4] |
| C18 | 4.7 µF 25 V X5R 0805 | **This is VBUS's ESD protection.** An IEC 8 kV contact discharge is 150 pF × 8 kV = 1.2 µC; into C18's ≈ 3 µF at 5 V bias that's **≈ 0.4 V** (15 kV air: ≈ 0.75 V), against the BQ25895's 22 V absolute maximum. The fast edge first meets the VBUS pour's inductance; C18 sits at U2 pin 1, so the charger sees the cap's voltage | 🔶 [IEC 61000-4-2 network 150 pF / 330 Ω], §10 |
| — | MCU pins | PC4/PC5 are **TT_a**: absolute max **4.0 V** whether or not VDD is up, and **no positive injection path** below that ("positive injection is not possible … for input voltages lower than the specified maximum"). PA11/PA12 are FT_u (5 V tolerant with VDD up) | ✅ [ST-DS T119, T120 note 3] |

### Limits

| Item | Limit | Source |
|---|---|---|
| Working voltage on each I/O | **0–5.5 V** (V_RWM 5.5 V at < 10 µA). D± ≤ 3.6 V, CC ≤ 2.18 V: fine. **VBUS (up to 5.5 V steady, ≈ 11 V ringing) is not**: never put a channel on VBUS | [TI-TPD Rec Op, §5.4] |
| Breakdown | 6.5–8.5 V at 1 mA | [TI-TPD §5.4] |
| Clamp, positive (TLP 100 ns) | 10 V at 1 A, 14 V at 5 A (I/O → GND); R_DYN 0.8 Ω | [TI-TPD §5.4] |
| Clamp, negative | −3 V at 1 A, −7 V at 5 A (GND → I/O). It's **unidirectional**: negative strikes go through the forward diode (it conducts below ≈ −0.6 V) | [TI-TPD §5.4, §6.4] |
| ESD | IEC 61000-4-2 ±12 kV contact, ±15 kV air; HBM ±4 kV, CDM ±1.5 kV | [TI-TPD §5.1, §5.2] |
| Surge, EFT | 2.5 A / 40 W (8/20 µs); EFT 80 A (5/50 ns) | [TI-TPD Abs Max] |
| Leakage | 10 nA max at 2.5 V: 50 µV across Rd, nothing at the ADC | [TI-TPD §5.4] |
| Capacitance | 0.5 pF typ per line (DQA), 0.05–0.07 pF channel matching | [TI-TPD §5.4] |
| Temperature | −40 to +125 °C; R_θJA 327 °C/W (irrelevant: it only conducts during a transient) | [TI-TPD Abs Max, §5.3] |
| PC4/PC5 (TT_a) | **−0.3 to 4.0 V absolute**; operating −0.3 to VDD + 0.3 V; injection −5 / +0 mA; Table 156 (functional): **PC4 tolerates 0 mA negative injection**, PC5 5 mA | [ST-DS T119, T120, T122, T156] |

### Timing

| Item | Value | Note |
|---|---|---|
| Clamp response | "Usually within tens of nanoseconds" back to passive after the line falls below the trigger levels | [TI-TPD §6.4] |
| CC filter | R18·C38 = 10 k × 100 nF = **1 ms** | So a brief CC-to-VBUS touch (a plug tilted on the way in, A4 VBUS next to A5 CC1) of ≈ 100 µs moves the pin by ≤ 10 % of the step 🔶 |

### Gotchas

- **✅ Fixed 2026-11-29: U6's pin assignment didn't match J2's pin order, and the keypad made the crossing unroutable.** J2, left to right on the board: CC2 (147.08) · D+ D− D+ D− (148.08–149.58) · CC1 (150.08). U6, left to right: pin 5 CC2 (147.83) · pin 4 CC1 · pin 3 GND · pin 2 D− · pin 1 D+ (149.83). So CC1 has to cross the D± pair between J2 and U6. That segment, and U6 itself, lie entirely under **SW103's key opening** (no vias in x 145.6–151.53, y 149.0–155.49, plus the 0.25 mm rule), so the crossing can't hop layers, and B.Cu alone has no way round. **Fix (done in the schematic and board, ERC 0, parity 0):** the channels follow J2's order, which TI allows: **pin 5 = CC2, pin 4 = D+, pin 2 = D−, pin 1 = CC1.** That splits the pair around the GND pin (1.0 mm apart for ≈ 1 mm), which costs nothing at 12 Mb/s. Because GND is always the middle pin, every crossing-free assignment splits the pair.
- **✅ Fixed 2026-11-29: flow-through needs the NC pads on the signal nets.** TI's layout runs each trace across pin n and its opposite NC pin (1↔10, 2↔9, 4↔7, 5↔6) **[TI-TPD Fig 7-11, T4-2]**; the 0.2 mm gaps between the 0.3 mm pads leave no room to route out any other way except round the two end pins. Pins 6, 7, 9 and 10 were on their own `unconnected-` nets, so a track over them would have been a DRC short. **Fix (done):** each NC pin is wired to its channel's net in the schematic (10 CC1, 9 D−, 7 D+, 6 CC2; the symbol's NC pins are type "free", so ERC stays clean). TI allows NC pins "floating or grounded"; joining them to the signal changes nothing electrically.
- **✅ Fixed 2026-11-29: R16/R17 and TP21/TP22 sat on the wrong sides.** R16 (CC1) and TP21 were at x 144.9 (left), R17 (CC2) and TP22 at x 152.8 (right), but J2's CC1 is on the right and CC2 on the left. They were swapped (board and `place/place_main.py`); both positions are outside the key's no-via area, so their GND vias are fine.
- **🔶 U6's ground return runs ≈ 2.8 mm on B.Cu before it can reach a via.** U6 sits in the middle of SW103's no-via area. The nearest legal via above it is at y ≤ 148.45, so the return is pad 8 → a short wide B.Cu track north between the flow-through traces → **two GND vias** just outside the key area → In4 → back to J2's GND vias and shell tabs. Over In4 at 0.1 mm that's ≈ 0.2 nH/mm, ≈ 0.6 nH in all. At the IEC 8 kV edge (≈ 30 A in ≈ 0.8 ns) that adds ≈ 20 V for under 1 ns on top of the clamp, and the 95 mm of track to the MCU (tens of nH) takes most of it 🔶. Moving U6 north out of the key area would shorten the ground but lengthen the unprotected run and break TI's "as close to the connector as possible"; keep U6 where it is.
- **No positive injection on PC4/PC5: §10's injection reasoning was wrong (corrected 2026-11-29).** TT pins have no diode to VDD below 4.0 V, so they neither clamp nor take current. Two consequences: (a) **flat battery, MCU unpowered:** the pins don't pull CC down to a dead rail, so the source sees Rd alone (Default 0.41 V, 3 A ≈ 1.7 V), inside the dead-battery window, and 1.7 V is inside the 4.0 V absolute maximum with VDD = 0 ✅; (b) **CC shorted to VBUS** (damaged cable): the 10 k doesn't help, because no current flows; the pin sits at 5 V, **1 V over the 4.0 V absolute maximum**. Above 4.0 V the pin's own ESD structure is what conducts, so the current is limited to ≈ (5 − 4) / 10 k ≈ 0.1 mA, and the 1 ms filter keeps a brief touch below 4 V. **Accepted for rev 1** (a damaged-cable fault, current-limited). Rev 2 parking lot: a clamp that doesn't feed a dead rail (e.g. a 3.6 V Zener after R18/R19).
- **Keep other traces away from the J2–U6 segment, and round its corners.** A zap on a protected trace radiates into neighbours that haven't been clamped yet **[TI-TPD §7.4.1]**. Here the neighbours are VBUS (which C18 handles) and, on F.Cu, SW103's key pads: In1 and In4 (solid GND) lie between them, so the key is shielded. Route the four traces straight, with arcs or 45° corners.
- **Never move a channel to VBUS** (5.5 V stand-off, VBUS rings to ≈ 11 V at plug-in, §10). A VBUS TVS isn't needed: C18 absorbs the ESD charge (Parts) and the charger is rated 22 V.
- **SBU1/SBU2 stay unconnected.** A strike there can only arc to a neighbouring pad, and those (CC1, D±) are clamped. Nothing to do.

### Placement and routing (board file, 2026-11-30)

All on B.Cu. Placed in `place/place_main.py`; routed by `route/route_usb.py` (stage 3, details and review points in ROUTING_PLAN "Stage 3"); the CC runs to R18/R19 are stage 8.

| Item | As placed | Note |
|---|---|---|
| J2 | (148.83, 158.78), 180° | Signal pads at y 156.5; §10 Placement |
| U6 | (148.83, 151.60), 90°; pins 1–5 at y 151.99 (facing J2), NC row at y 151.22 | **4.5 mm** from J2's pads (pad centre to pad centre): close, as TI asks ✅. Flow-through direction is right: signals enter on the 1–5 row and leave across the NC row toward the MCU |
| R16, TP21 (CC1) | (152.8, 151.6) 270°, (152.8, 148.0) | right, beside U6 pin 1 / J2 CC1 (swapped 2026-11-29); turned 270° in stage 3 so the CC pad faces the NC row; GND via (153.95, 152.43) |
| R17, TP22 (CC2) | (144.9, 151.6) 270°, (144.9, 148.0) | left, beside U6 pin 5 / J2 CC2; same turn; GND via (143.75, 152.43) |
| R18/C38, R19/C39 | (129.1, 79.4)/(129.1, 82.7), (130.8, 79.4)/(130.8, 82.7) | Next to PC4/PC5 (U1 pins 32/33), so the filter is at the pin end of the 75 mm run ✅ |
| Keypad | U6 and the J2–U6 segment sit under SW103 (F.Cu, centre 148.5, 152.25) | no vias in x 145.6–151.53, y 149.0–155.49 (`KP_NOVIA_SW103` + 0.25 mm DRC rule) |

**Stage 3 rules from this section, all applied 2026-11-30:** (1) ~~the U6 re-assignment and NC-pin nets~~ done 2026-11-29; (2) J2 → U6 straight, no vias, 45° corners, 0.15 mm (D±) / 0.2 mm (CC); (3) U6 GND: pads 3 + 8 joined, 0.3 mm north to two vias at y 148.3 and 147.5; (4) the D± pair runs 1.1 mm apart past those vias, then re-forms as the 90 Ω `USB` pair; (5) the A6/B6 and A7/B7 joins are short stubs: D+ joins above the pad row, **D− joins round the far end of the pads, under J2's body** (the pads interleave, and no vias are allowed there); (6) the J2 → U6 shapes are drawn relative to J2's pads, so a ≈ 1 mm move of J2 is a re-run of `route/route_usb.py`.

### Firmware (all the rules this block creates)

1. **PC4/PC5: analog mode only, no pull-up or pull-down, never an output.** The internal pulls are 30–50 kΩ **[ST-DS GPIO table, R_PU/R_PD]**: a pull-down, seen through R18, puts 10 k + 30 k in parallel with Rd: 5.1 k ∥ 40 k = 4.5 k, outside Rd's ±10 % (4.59 k); a pull-up or an output high lifts CC and misreads the advertisement. The H7's reset state (analog) is already right.
2. Nothing else: U6 is passive. (CC reading, IINLIM and the suspend rules are §10 Firmware.)

### Still to verify ⚠️

1. ~~Decide the U6 re-assignment + NC-pin nets, swap R16/R17 and TP21/TP22~~: done 2026-11-29 (ERC 0; DRC 0 errors apart from the known J8/J5 courtyard overlap; parity 0).
2. Bench: with a cable plugged in, CC1/CC2 at TP21/TP22 read the same with the MCU running and in reset (proves the ADC pins don't load CC).
3. Flat-battery start on a 3 A charger: CC at TP21/TP22 ≈ 1.7 V with the MCU unpowered (no clamp to a dead rail), and VBUS comes up.
4. Optional, if an ESD gun is available: ±8 kV contact on the shell and each exposed pin, then check USB enumerates and CC reads correctly.

---

## 8. ILI9341 (on the panel): display controller

**Role:** the controller inside the ER-TFT028A2-4 panel (240 × 320, 2.8", IPS), which sits on the display carrier. The main board drives it over the 50-pin FFC as an **8080-I, 16-bit** bus from the STM32 FMC (bank 1, NE1), with IM[3:0] = 0001 strapped on the carrier. The panel keeps its own frame memory (GRAM), so the MCU only writes what changes, and the picture stays up when the MCU stops.

**What this section is:** the display path written up as a subsystem (like §3–§7) on 2026-11-29, from both netlists (main board and carrier, `kicad-cli`), the board file (KiCad Python API), a full re-read of the ILI9341 datasheet (V1.11, local copy `ILI9341.pdf`: §10 TE, §11–13 sleep and power, §15.4 reset, §18 electrical), the panel datasheet (`ER-TFT028A2-4_Datasheet_Merged.md`), the FMC and I/O tables in DS12110 (rev V Tables 160, 163, 165; rev Y 63, 66, 68) and the FMC errata in ES0392 §2.6. The FMC waveforms, bus-turnaround rules, kernel-clock mux and default memory attributes were then checked against **RM0433 Rev 9** (local copy `RM0433.pdf`, added the same day): §22 FMC Figures 100–102, Tables 171–174, the FMC_BCR1/BTR1/BWTR1 bit descriptions, RCC_D1CCIPR and Table 7. The carrier itself is documented in [`../display-carrier/README.md`](../display-carrier/README.md); pins in PIN_PLAN "Display (FMC, NE1)"; the backlight in §6. Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this part ✅

- **The panels are already bought** (three ER-TFT028A2-4, 50-pin FPC). 240 × 320 at 0.18 mm pitch, active area 43.2 × 57.6 mm, 2.80 mm thick folded, IPS with 80° viewing on all sides **[ER §2]**. It is used in landscape (320 × 240), as on the prototype.
- **Same controller as the Discovery prototype.** The F429 Discovery's panel is also an ILI9341, so the BSP init (`Drivers/BSP/Components/ili9341/ili9341.c`) and the LVGL port carry over. What changes is the interface: the Discovery runs it in RGB mode from the LTDC, and this board uses the MCU bus.
- **Why 8080 16-bit and not the other interfaces:**
  - **SPI** (4-wire): the write clock is ≥ 100 ns per bit **[ILI §18.3.4]**, so a full frame (76,800 px × 16 bit) takes ≈ 123 ms, about 8 frames/s. Graphs and scrolling would visibly crawl.
  - **RGB (DPI, as on the Discovery):** the LTDC has to scan a framebuffer continuously, the panel shows only what's being clocked in, and when the clock stops the picture fades to white (PROJECT_STATUS "Known issues"). It also needs a separate SPI link for the commands and constant RAM bandwidth for the scan.
  - **8080 16-bit:** one pixel per write, ≈ 5.8 ms per full frame at this board's timing (Timing), GRAM inside the panel, and 16 data + 4 control lines that the FMC drives with no CPU work beyond the DMA.

### Circuit (from both netlists and the board file, 2026-11-29) ✅

```
 MAIN BOARD                                       FFC (type A, 50 mm)      CARRIER                         PANEL (FPC)
 U1 FMC           net    J4 pin                    J4 n ↔ J2 51−n          J2 pin     J1 pad (= 51 − panel pin)  panel pin
 PD14,PD15,PD0,PD1 DB0–3   32,31,30,29  ══════════════════════════════  19–22  ──  J1 19–22  ──────────────  DB0–3   32–29
 PE7–PE10          DB4–7   27–24        ══════════════════════════════  24–27  ──  J1 23–26  ──────────────  DB4–7   28–25
 PE11–PE14         DB8–11  22–19        ══════════════════════════════  29–32  ──  J1 27–30  ──────────────  DB8–11  24–21
 PE15,PD8–PD10     DB12–15 17–14        ══════════════════════════════  34–37  ──  J1 31–34  ──────────────  DB12–15 20–17
 PD7  (NE1) ─R29 10 k to +3V3─ CSX 39           ══════════════════════════════  12     ──  J1 13     ──────────────  CS      38
 PD11 (A16)        DCX     38           ══════════════════════════════  13     ──  J1 14     ──────────────  D/CX    37
 PD5  (NWE) ─┬─ R28 33 Ω ─┬─ WRX 36 (GND 35,37)═══════════════════════ 15     ──  J1 15     ──────────────  WRX     36
 FMC_NWE     └─ JP2 ══════┘  (JP2 bridged in copper: R28 shorted as built; cut JP2 to put it in)
 PD4  (NOE)        RDX     34           ══════════════════════════════  17     ──  J1 16     ──────────────  RD      35
 PD13 (GPIO)       RESX    41           ══════════════════════════════  10     ──┬─ J1 41    ──────────────  RESET   10
                                                                                  └─ R1 10 k ── +3V3
 PD6  (EXTI6)      TE      40           ══════════════════════════════  11     ──  J1 12     ──────────────  TE      39
 +3V3              +3V3    43,44        ══════════════════════════════  7,8    ──┬─ J1 9–11  ──────────────  VDDI 40,41, VCI 42
                                                                                  ├─ C1 10 µF, C2/C3 100 nF ── GND
                                                                                  └─ J1 45  ──────────────  IM0 6 (= 1)
                                                                          GND  ──  J1 42–44 ──────────────  IM1–3 7–9 (= 0)
                                                                          GND  ──  J1 37–40, 35, 36, 17 ───  VSYNC/HSYNC/DOTCLK/DE, DB17/16, SDI
                                                                          open ──  J1 4–7, 18  ────────────  touch X±/Y± 44–47, SDO 33
 SYS / U7 sinks    LEDA / LEDK 46,47 / 48,49  ══════════════════════════  4,5 / 2,3 ── backlight, §6
 GND               J4 1–13, 18, 23, 28, 33, 35, 37, 42, 45, 50, MP
```

Checked pin by pin on 2026-11-29: every main-board net lands on **J4 pin 51 − (carrier J2 pin)** (BOM_DRAFT open decision 4, type A cable), and every carrier J1 pad n carries **panel pin 51 − n** (carrier README), with the panel pin names from **[ER §4.1]**. On the main board the only parts on the bus are **R28 and JP2 on WRX** (added 2026-11-29: the damping option, Gotchas) and **R29, a 10 k pull-up from CSX to +3V3** (added 2026-11-30, Gotchas). As built JP2's copper link shorts R28, so WRX is a plain track. The other passives are on the carrier. The FMC address line A16 is D/CX, so the command register is at `0x6000 0000` and the data register at **`0x6002 0000`** (16-bit bank: FMC_A[n] = HADDR[n+1], PIN_PLAN).

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| Panel | ER-TFT028A2-4 (ILI9341, IPS) | Owned. 50-pin 0.5 mm FPC, top-contact per the datasheet, which becomes bottom-contact on J1 after the tail's U-turn (carrier README) | ✅ [ER §2, §4.1] |
| J4 | XUNPU FPC-05F-50PH20 (C2856813), bottom contact, 2.0 mm | The same part as carrier J1 and J2 (one feeder fee for all three); 0.5 A/pin | ✅ BOM_DRAFT block 9 |
| Cable | 50-pin 0.5 mm type A, 50 mm (C2857544) or 60 mm (C18212931) | Type A = same-side contacts, so J4 is wired mirrored. 50 mm fits J4 at (146.19, 96.2); 60 mm needs J4 ≈ 10 mm lower | ⚠️ carrier README open item 5 |
| Carrier C1 | 10 µF 0603 X5R | Bulk at the panel's VCI/VDDI, beside J1, so the supply loop doesn't run through the FFC. The ILI9341's own charge pumps (DDVDH ≈ 2 × VCI, VGH/VGL) have their caps on the panel's FPC | ✅ carrier README, [ILI §18.2.1] |
| Carrier C2, C3 | 100 nF 0603 X7R | HF decoupling at J1 | ✅ |
| Carrier R1 | 10 kΩ pull-up on RESX | Holds the panel out of reset when PD13 floats (MCU reset, DFU) or the FFC is unplugged. It also means the power-on case is "RESX high", which **requires** a hardware reset from firmware after power-up (Gotchas) | ✅ [ILI §12.1] |
| R29 | 10 kΩ 1 % 0603 (C25804, Basic), CSX to +3V3, beside R28 | Holds the panel **deselected** whenever PD7 isn't driven: MCU reset, an unprogrammed MCU, ROM DFU, Standby. Without it CSX, RDX, WRX and D/CX all float (Gotchas). The FMC drives NE1 push-pull, so 10 k only costs 0.31 mA while CSX is low (during accesses) and doesn't slow the edge it doesn't drive | ✅ added 2026-11-30 (REV1_SCOPE change row, BOM correction 14) |
| R28, JP2 | 33 Ω 1 % 0603 (C23140, Basic) in series with WRX beside U1; JP2 = `SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm`, copper only, across it | **The WRX damping option** (REV1_SCOPE "Changes after the freeze", BOM_DRAFT correction 13). As built, JP2's link shorts R28 and the strobe is undamped, with the full hold margin. If the scope shows a double edge, cut the link with a knife from the back: 33 Ω then sits in series at the driver (source termination). A solder blob across JP2 undoes it. 33 Ω is a starting value: the H7's speed-01 output impedance plus 33 Ω is roughly the line's 50–60 Ω 🔶 | 🔶 value; ✅ circuit |
| Straps | IM0 = +3V3, IM1–3 = GND; RGB inputs, DB16/17, SDI to GND; SDO, touch open | 8080-I 16-bit; unused inputs fixed "to VDDI or VSS"; outputs left open (the datasheet also says leave NC pins open) | ✅ [ER §4.1 Note 1, §6.1] |

### Limits

| Item | Limit | Source |
|---|---|---|
| VCI (analog), VDDI (I/O) | Operating **VCI 2.5–3.3 V, VDDI 1.65–3.3 V**, VDDI ≤ VCI; absolute max 4.6 V. Both are +3V3 here (equal, which is allowed). **+3V3 is set to 3.15 V for this 3.3 V limit**: worst case 3.007–3.298 V (§3), 2 mV under | [ILI §18.2.1 note 2, §18.1], [ER §4.3] |
| Logic levels | V_IH ≥ 0.7 VDDI, V_IL ≤ 0.3 VDDI; inputs −0.3 to VDDI + 0.3 V; outputs (TE, data on reads) V_OH ≥ 0.8 VDDI at 1 mA. Same rail as the MCU, so no level issue | [ILI §18.1, §18.2.1] |
| Input edges | **t_r, t_f ≤ 15 ns** (30–70 % of VDDI) on every input | [ILI §18.3.1] |
| Input leakage | ±0.1 µA (V_IN = VDDI or VSS) | [ILI §18.2.1] |
| Standby (Sleep In) current | **≤ 100 µA** at VCI 2.8 V. The operating current isn't given in either datasheet; measure it (Still to verify) | [ILI §18.2.1 I_ST] |
| Temperature | ILI9341 −40 to +85 °C; **the panel −20 to +70 °C operating**, −30 to +80 °C storage | [ILI §18.1], [ER §4.2] |
| Signals with the panel unpowered | "Do not apply input signals when logic power is off." Met by design: the panel and the MCU share +3V3, which is never switched (§3) | [ER §6.1, §6.2] |
| Image sticking | A fixed image for **> 2 h** (30 min when hot) can leave a temporary ghost; recovery is hours of black. A calculator home screen is exactly that case | [ER §7] |

### Timing

**What the ILI9341 needs, and what the FMC gives** at the proposed **fmc_ker_ck = 80 MHz** (T = 12.5 ns), write ADDSET = 2, DATAST = 3; read ADDSET = 8, DATAST = 29 (Firmware rule 2). FMC side: **Mode A write** = ADDSET cycles, then NWE low for DATAST cycles, then one more cycle (NWE high, data and address still driven) before NE rises: (ADDSET + DATAST + 1) × T. **Mode A read** = ADDSET cycles with NOE high, then NOE low for DATAST cycles; the FMC samples the data before NE rises **[ST-RM0433 Fig 101, 102, Table 173]**. Between two writes to the same bank no turnaround is inserted, and between two reads it is fixed at one cycle **whatever BUSTURN says** **[ST-RM0433 FMC_BTR1/BWTR1 BUSTURN]**. The DS12110 tables (T165/T163, measured at ADDSET = DATAST = 1) agree.

| ILI9341 parameter | Needs | FMC at 80 MHz | Note |
|---|---|---|---|
| Write cycle t_WC | ≥ 66 ns | (2 + 3 + 1) × T = **75 ns** | ✅ [ST-RM0433 Fig 102] |
| WRX low t_WRL | ≥ 15 ns | DATAST × T = 37.5 ns | ✅ |
| WRX high t_WRH | ≥ 15 ns | (1 + ADDSET) × T = 37.5 ns between back-to-back writes | ✅ the trailing cycle + the next ADDSET; no turnaround between writes |
| CSX setup t_CS | ≥ 15 ns | ADDSET × T = 25 ns | ✅ (CSX may also just stay low: "CSX can be … permanently grounded", §12) |
| Data setup t_DST | ≥ 10 ns before WRX ↑ | data valid ≤ T + 2.5 ns after NE ↓, WRX ↑ at 5T → ≈ 47 ns | ✅ [ST-DS T165] |
| **Data hold t_DHT** | **≥ 10 ns after WRX ↑** | **T + 0.5 ns = 13 ns** (it is one kernel clock, whatever ADDSET/DATAST are) | ✅ [ST-DS T165]: this is what limits the FMC clock (Gotchas). With JP2 cut, R28 delays WRX at the panel by ≈ 1 ns 🔶, so ≈ 12 ns |
| D/CX setup/hold | ≥ 0 ns | address valid ≤ 2 ns after NE ↓, held T − 0.5 ns after NWE ↑ | ✅ |
| Read cycle, GRAM (FM) | ≥ 450 ns | (8 + 29 + 1) × T = 475 ns back to back (the fixed 1-cycle read turnaround) | ✅ reads are rare (ID check, bring-up test) |
| RDX low (FM) | ≥ 355 ns, and access ≤ 340 ns + FMC setup 11 ns = 351 ns | 29 × T = 362.5 ns | ✅ 11 ns margin on the access time |
| RDX high (FM) | ≥ 90 ns | (1 + ADDSET) × T = 112.5 ns between reads | ✅ |
| CSX setup, read (FM) t_RCSFM | ≥ 355 ns | NE1 ↓ → NOE ↑ = (8 + 29) × T = 462 ns; NE1 ↓ → NOE ↓ = 8 × T = 100 ns | ⚠️ added 2026-11-30. The ILI9341 figure doesn't say which edge ends it. It equals t_RDLFM (as t_CS = t_WRL and t_RCS = t_RDL), so most likely CSX ↓ → RDX ↑: met. If it is CSX ↓ → RDX ↓ it can't be met (ADDSET ≤ 15 = 187.5 ns); only GRAM reads are affected (Still to verify 2), not the ID read (t_RCS 45 ns) |
| Register/ID read | cycle ≥ 160 ns, RDX low ≥ 45 ns, access ≤ 40 ns | the GRAM read timing covers it | ✅ [ILI §18.3.1] |
| Edges | ≤ 15 ns | GPIO speed 00: 13.3 ns (30 pF) / **16.6 ns (50 pF)**, marginal; **speed 01: 4.2 / 5.2 ns** | ✅ [ST-DS T160] |

**Throughput:** 76,800 pixel writes × 75 ns = **5.8 ms per full frame** (≈ 170 frames/s of bus bandwidth). The panel scans at **70 Hz by default** (14.3 ms per frame, FRMCTR1 RTNA = 1Bh) **[ILI §8.3.2]**, so a full frame written from the start of a TE pulse finishes well ahead of the scan. Partial updates are proportionally shorter: a 320 × 16 text row is 0.38 ms.

**Control timing** **[ILI §15.4, §8.2.11, §8.2.12, §10.2, §12]**:

| Item | Value | Note |
|---|---|---|
| Hardware reset | RESX low **≥ 10 µs** (< 5 µs is rejected as a spike; 5–10 µs may or may not reset) | then **5 ms** before any command, and **120 ms** before Sleep Out |
| After power-up with RESX high | a hardware reset is **required** before the panel is guaranteed to work | R1 makes this the case here (Case 1, no timing restriction) |
| Sleep Out (11h) | **5 ms** before the next command; **120 ms** after a Sleep In before it may be sent | the panel runs its self-diagnostic in those 5 ms |
| Sleep In (10h) | 5 ms before the next command; **takes 120 ms to complete** (blanks, drains the panel, stops the oscillator); 120 ms after a Sleep Out before it may be sent | GRAM is kept |
| Power off | in Sleep In: any time; in Sleep Out: ≥ 120 ms after RESX. No damage either way, and an uncontrolled power off blanks within 1 s | [ILI §12, §12.3] |
| TE (mode 1) | high during V-blank, **≥ 1 ms**; one pulse per frame (≈ 14.3 ms at 70 Hz); low in Sleep In; edges ≤ 15 ns | [ILI §10.2] |

### Gotchas

- **The FMC kernel clock has to come down to ≈ 80–100 MHz.** The panel wants ≥ 10 ns data hold after WRX rises; the FMC guarantees only **one kernel clock + 0.5 ns** **[ST-DS T165 th(Data_NWE)]**, and no ADDSET/DATAST value changes that. At the default kernel clock (HCLK3 = 200 MHz on rev Y, 240 MHz on rev V) that's 5.5 / 4.7 ns, half the spec. **This replaces the earlier note in this section** (66 ns writes at "16 HCLK cycles" at 240 MHz), which met t_WC but not the hold time. Feed the FMC from a PLL output instead: 80 MHz gives 13 ns (3 ns margin), 100 MHz gives 10.5 ns (0.5 ns). Many hobby designs run the ILI9341 at full HCLK and it usually works, but rev 1 should be inside the datasheet. The cost is small: 75 ns instead of ≈ 66 ns per write. The mux is RCC_D1CCIPR FMCSEL: 00 rcc_hclk3 (reset default), 01 pll1_q_ck, 10 pll2_r_ck, 11 per_ck; the kernel clock may go up to 250 MHz at VOS1, so 80 MHz is far inside **[ST-RM0433 RCC_D1CCIPR, Table 60]**. RM0433 also says why the hold is one cycle: "the fmc_ker_ck cycle at the end of the write transaction helps guarantee the address and data hold time after the NWE rising edge" **[ST-RM0433 §22, Fig 100 note]**.
- **Use GPIO speed 01 (medium), not 00.** At speed 00 the edges are 13.3 ns into 30 pF and 16.6 ns into 50 pF **[ST-DS T160]**, against the panel's 15 ns limit. The load is roughly 45–67 mm on the main board (Manhattan, not routed yet), 50 mm of FFC, 46–114 mm on the carrier, plus the panel input: probably 20–35 pF 🔶. Speed 01 gives ≈ 4–5 ns, comfortably inside, without the ringing of speeds 10/11.
- **A glitch on WRX is a real write.** The ILI9341 counts every rising edge of WRX while CSX is low, so ringing or crosstalk that makes a double edge writes an extra pixel and **shifts the rest of the image by one pixel** until the next window command. The lines are long against a ≈ 4 ns edge (≈ 230 mm end to end; at ~150 mm/ns an edge "sees" reflections from anything over ~100 mm) 🔶. The carrier already puts GND on both sides of WRX, and J4 does too (pins 35 and 37). On the main board, keep WRX at ≥ 3 × width from the data lines, with an unbroken reference plane (In1/In4 GND), and don't run it next to a switch node. If the scope shows double edges, slow WRX to speed 00 on its own pin. Data and D/CX glitches are harmless between strobes. **Rev 1 has a fix in place: R28 + JP2** (Parts). As built WRX is undamped; cutting JP2 puts 33 Ω in series at the driver, which damps the reflection, at the cost of ≈ 1 ns of the 3 ns hold margin. So with JP2 cut, keep fmc_ker_ck at 80 MHz (100 MHz would leave no hold margin).
- **Length matching doesn't matter.** Data, D/CX and WRX differ by up to ≈ 25 mm on the main board, ≈ 0.15 ns, against 13 ns hold and 47 ns setup margins. Route for clean, short and ordered; ROUTING_PLAN stage 5's "roughly matched" can be relaxed 🔶.
- **Byte writes and memcpy corrupt pixels.** FMC_NBL0/1 aren't wired, and an 8-bit write to a 16-bit bank relies on them ("use of byte lanes NBL[1:0]") **[ST-RM0433 Table 171]**, so a byte store writes a full 16-bit word to the panel with one byte undefined. A 32-bit store is "split into 2 FMC accesses" at the same A16 (two pixels), which is fine **[ST-RM0433 Table 171]**. Access the registers only through `volatile uint16_t *` (or 32-bit for pixel pairs), never `memcpy`. ES0392 2.6.4 adds that unaligned halfword reads from the FMC aren't supported (no workaround but aligned code; P on every revision) **[ST-ES0392 2.6.4]**.
- **The Cortex-M7 treats 0x6000 0000 as Normal, cacheable, executable memory** by default **[ST-RM0433 Table 7]**, so it can merge, reorder or even speculatively *read* (pulsing RDX) the display registers. Set an MPU region over the bank as **Device** (§1 firmware rule 4). The alternative with no MPU region is BMAP = 01 in FMC_BCR1, which swaps the NOR/PSRAM bank to 0xC000 0000, a region that is Device and execute-never by default; the registers then sit at 0xC000 0000 / 0xC002 0000 **[ST-RM0433 FMC_BCR1 BMAP, Table 7]**. Pick one; the MPU route keeps the addresses in PIN_PLAN. Device writes are still posted, so put a `__DSB()` after the last pixel before anything that depends on the bus having finished (a RESX pulse, a delay, Sleep In).
- **The Discovery's init sequence is for RGB mode; parts of it are wrong here.** It sets RGB Interface Signal Control (B0h = C2h) and Interface Control F6h's third byte to 06h (DM = 01 RGB mode, RM = 1). In 8080 mode F6h byte 3 must be **00h** (DM = 00 internal clock, RM = 0 system interface) **[ILI §8.3.28]**, B0h isn't needed, and the pixel format must be **COLMOD 3Ah = 55h** (16 bit/px). Its power, VCOM and gamma values were tuned for the Discovery's panel, not this IPS one: start from EastRising's sample init for the ER-TFT028A2-4 🔶. IPS ILI9341 panels often need **Display Inversion ON (21h)** and BGR = 1 in MADCTL to show correct colours; check on first light 🔶.
- **Write in the panel's scan order to get tear-free frames.** The panel refreshes its GRAM along its native 320-line portrait axis whatever MADCTL says. If the firmware rotates with MADCTL (MV = 1, the cheap way), a landscape write sweeps *across* the scan, so a moving image can show a diagonal tear. Writing in native order (rotating in software, which the prototype's `lv_port_disp.c` already does) and starting on TE's rising edge keeps the write ahead of the scan (5.8 ms vs 14.3 ms). For a mostly static calculator screen either is acceptable; it matters for graph tracing and scrolling 🔶. **Correction (2026-12-04):** that holds for one write, not for a refresh drawn in landscape strips: every 10-row landscape strip spans all 320 native rows, so a refresh longer than the ≈ 1 ms blank can show later strips a frame late on part of the screen. Fully tear-free needs the whole refresh rendered first (a 150 KB framebuffer) and written in native row order from TE; **Done 2026-12-08:** LVGL draws into a 150 KB frame in D2 SRAM and each refresh goes out from TE in native row order (docs/TECHNICAL.md "Display").
- **RESX is held high by R1, so "power-on reset" never happens by itself.** ILI §12.1: with RESX high at power-up, a hardware reset must follow, or correct operation "is not guaranteed". Firmware always pulses PD13 at boot.
- **The control lines must not float (fixed 2026-11-30 with R29).** The H7's GPIOs reset to analog (high-Z), and until then nothing on either board held CSX, RDX, WRX or D/CX: stray writes, or the panel driving DB0–DB15 if RDX floated low, during reset, before programming, in ROM DFU (where SPI4 drives PE13 = DB10, §1) and in Standby (floating CMOS inputs draw current). R29 holds CSX high in all of those states, and with CSX high the panel ignores every other line. Don't remove it to "save a part".
- **An MCU reset leaves the panel running.** PD13 goes to analog (high-Z), R1 keeps RESX high, R29 keeps CSX high (no stray writes), and the panel goes on showing its GRAM, while the AW9364's EN pull-down turns the backlight off (§6). So a crash, watchdog or DFU entry shows a dark screen, not garbage or white. Boot's hardware reset then starts from a known state.
- **"Off" now looks like off.** In 8080 mode the panel holds its own image, so the prototype's white fade (RGB mode: with no pixel clock the panel relaxed to white) goes away: backlight off → Display Off (28h) → Sleep In (10h) blanks the panel and keeps GRAM. The IPS panel is normally black, so the unlit glass is dark 🔶. Sleep In takes 120 ms to finish: don't enter ship mode (which drops +3V3) sooner.
- **TE is an output that can float.** With the FFC unplugged (bench, carrier swap) PD6 is an open input with EXTI6 armed; enable the MCU's pull-down on PD6. TE is held low in Sleep In and when TE is off, so it generates no interrupts in Stop.
- **Image sticking is the long-term risk**, not burn-in. The TI-81's automatic power-down (blank after idle) protects the panel; don't add a mode that keeps a static screen lit for hours, and prefer the Sleep In path over "backlight off only" for long idles [ER §7].

### Placement and routing (board file, 2026-11-29)

| Item | As placed | Note |
|---|---|---|
| J4 | (146.19, 96.20), 0°, **B.Cu**; body x 131.3–161.1, y 91.8–98.1; signal pads at y 97.49 | placed for the 50 mm cable (carrier README item 5); 2.0 mm tall |
| U1 | (126.5, 66.0), 180°, B.Cu | §1; FMC pins come out of three sides |
| DB4–DB12 | U1 pins 37–45 (y 73.7, the side facing J4) → J4 27–17 | shortest: ≈ 43–44 mm Manhattan |
| DB13–DB15, DB0–1, DCX, RESX | U1 pins 55–62 (x 118.8, the edge-facing side) → J4 | ≈ 50–65 mm; they leave from the crowded pin 51–75 strip (§1 "fan-out"; J1 removed 2026-11-30 to make room) |
| DB2–3, CSX, WRX, RDX, TE | U1 pins 81–88 (y 58.3, the far side) → J4 29–40 | ≈ 64–67 mm; must come round U1 |
| Status | **None of the 22 nets has copper yet** (stage 5). Manhattan total 1,181 mm (ROUTING_PLAN) | ⚠️ |

**Routing rules for stage 5** (from this section): GPIO-speed-01 edges, so ordinary 0.15–0.2 mm tracks over solid GND; no FMC trace on In2 across the SYS trunk (ROUTING_PLAN In2 rule); WRX spaced from its neighbours (Gotchas); **WRX runs U1 pin 86 → R28/JP2 pad 1 (FMC_NWE, ≈ 8 mm, round the top-left screw) and pad 2 → J4 36**, with both R28 and JP2 pads joined on each side (they are in parallel); keep RESX and TE as ordinary slow signals; **R29** (CSX pull-up, (137.0, 52.6), B.Cu) is a stub on CSX: pad 1 +3V3 by a 3.8 mm B.Cu track down to R8's +3V3 pad (136.07, 56.4), pad 2 joins the CSX run anywhere (placed 2026-11-30 by `place/place_csx.py`). No test pads on the main board: the carrier has TP1–TP22 on every bus line (carrier README "Test pads").

### Firmware (all the rules this block creates)

1. **Clock:** fmc_ker_ck ≈ **80 MHz** from a PLL output (e.g. PLL1Q = 800 MHz VCO / 10 at 400 MHz SYSCLK, or /12 from the 960 MHz VCO at 480 MHz), not HCLK3. Never above ≈ 100 MHz (data hold, Gotchas), and **never above 80 MHz once JP2 is cut** (R28 costs ≈ 1 ns of hold).
2. **FMC bank 1, NOR/SRAM, 16-bit, asynchronous, extended mode (EXTMOD = 1), access mode A:** write ADDSET 2 / DATAST 3 (75 ns), read ADDSET 8 / DATAST 29 (475 ns); BUSTURN 0 (it isn't applied between same-bank writes, and reads get a fixed 1 cycle). MTYP SRAM, MWID 16, WREN 1, MBKEN 1, Write FIFO on (WFDIS 0), no wait, no burst, and **FMCEN (FMC_BCR1 bit 31) = 1**: on the H7 it is the global enable for every bank, separate from the RCC clock enable **[ST-RM0433 Table 174, FMC_BCR1]**. Scope WRX on TP4 before trusting the numbers.
3. **MPU:** the 0x6000 0000 bank as Device (non-cacheable, shareable, execute-never). Only aligned 16- or 32-bit accesses; no `memcpy`, no byte stores. `__DSB()` before RESX changes and delays.
4. **Pins:** PD0/1/4/5/7–11/14/15 and PE7–15 as FMC AF (AF12; confirm in CubeMX), **speed 01**, no pull. PD13 (RESX) push-pull output; PD6 (TE) input with **pull-down**, EXTI6 rising edge, enabled only while a frame is pending.
5. **Boot:** RESX low 1 ms (≥ 10 µs) → high → wait 5 ms → read **RDID4 (D3h)**: a dummy byte, then 00h 93h 41h on D[7:0] **[ILI §8.3.23]**. If it doesn't match, the FFC is unplugged, mis-seated or the cable type is wrong: log it and carry on without the display. Then the init registers (power, VCOM, gamma from the panel vendor; COLMOD 55h; F6h 01 00 00; MADCTL; INVON if needed; TEON mode 1) → wait until 120 ms after the reset → Sleep Out (11h) → wait 5 ms → write the first full frame → Display On (29h) → backlight (§6 rule 4).
6. **Drawing:** CASET (2Ah) / PASET (2Bh) window → RAMWR (2Ch) → pixels by DMA (MDMA or DMA1/2 memory-to-memory, 16-bit, destination fixed at 0x6002 0000). The source buffer lives in AXI SRAM (DMA1/2 can't reach DTCM): clean the D-cache over it before each transfer, or put it in a non-cacheable MPU region.
7. **Tear-free updates:** write in the panel's native order (keep the software rotation) and start full-frame or large updates on TE's rising edge.
8. **Off and Stop:** backlight off (PD12 low, §6) → Display Off (28h) → Sleep In (10h) → **wait 120 ms** before ship mode. In Stop the panel stays in Sleep In (≤ 100 µA) with GRAM intact; on wake: Sleep Out (at least 120 ms after the Sleep In) → 5 ms → Display On → backlight. No redraw needed unless the screen content changed 🔶.
9. **Power-down timeout:** keep the TI-81's automatic power-down; it is also the panel's image-sticking protection [ER §7].

### Still to verify ⚠️

1. **First light:** the D3h ID read at the slow read timing. A pass proves the straps, the J4 mirror, the cable type and all control lines at once.
2. **Bus integrity:** write a walking-ones and walking-zeros pattern to GRAM and read it back with RAMRD (2Eh). If reads fail but writes and the ID read work, suspect t_RCSFM (Timing) before the wiring: drive CSX low by hand (PD7 as GPIO) ≥ 355 ns before the read burst. That finds any open or shorted data line among the 16, on either board or the cable.
3. **Write margins on the scope** at the carrier's cut-link pads (carrier JP4 = WRX against the DB jumpers JP7–JP22, GND pad TP1; README "Cut links"): data hold ≥ 10 ns after WRX ↑, edges ≤ 15 ns, **no double edge on WRX** at speed 01. First with JP2 intact (no resistor). If WRX double-edges, **cut JP2** and look again: one clean edge, data hold still ≥ 10 ns. If 33 Ω isn't enough, or too much (edge over 15 ns), swap R28's value by hand; speed 00 on that pin is the last resort. Record the result for rev 2 (keep the option, or fit the resistor outright).
4. **FMC waveforms on the scope:** the arithmetic is now checked against RM0433 (Timing); confirm WRX low 37.5 ns and a 75 ns cycle at TP4.
5. **TE:** ≈ 70 Hz on PD6 after TEON; a full-screen scroll started on TE shows no tear.
6. **Colours:** MADCTL BGR and INVON on this IPS panel (a red test fill should be red, not cyan or blue).
7. **Panel current:** +3V3 current with the display on (backlight off) and in Sleep In (expect ≤ 100 µA). Neither datasheet gives the operating figure; it goes into the battery budget (BOM_DRAFT block 3).
8. **Sleep In look and GRAM retention:** dark glass in Sleep In with the backlight off, and the old image back after Sleep Out without a redraw.

---

## 9. ON key: the power button

**Role:** the **bottom-left key** of the keypad, left of `0`, as on the original TI-81. It is the only key that works when the calculator is off, and it has its own circuit instead of a place in the matrix. One press does two things at once:

1. **It wakes the MCU** through PA0 (U1 pin 22), from Stop or Standby.
2. **It pulls the charger's QON pin low.** That brings the board out of ship mode (true off), and a hold of 12 s or more on battery cuts the power and restores it (hard reset).

**What this section is:** the ON key written up as a subsystem (like §3–§8) on 2026-11-29. Sources: the netlist (`kicad-cli` export), the board file (KiCad Python API), a re-read of the BQ25895 QON, ship-mode and REG09 text (datasheets.md library copy of SLUSC88), DS12110 Tables 133, 135 and 157 with the pin table, RM0433 PWR (wake-up pins), and, for D2, the fitted part's own Semtech 1N4148W datasheet (C81598, local copy `1N4148W_C81598.pdf`, downloaded 2026-11-30; it gives the same ≤ 0.715 V at 1 mA and ≤ 25 nA at 20 V as the Diodes Inc. stand-in used before). Status legend as in §10: ✅ checked against the source named · 🔶 reasoned, not measured · ⚠️ open.

### Why this design ✅

- **One key, two jobs, no extra parts.** The ON key has to wake a running-but-stopped MCU, and it also has to wake a board whose +3V3 is off (ship mode). Only the charger is alive in ship mode, and its QON pin is built for a push button: internal pull-up, deglitched, with a long-press system reset **[TI-BQ5 pin table, §8.2.10]**. So the key goes to QON, and the MCU listens in through one diode.
- **Why a diode and not a wire:** in ship mode QON sits at BAT (up to 4.2 V) while the MCU is unpowered. A wire would push ≈ 4 V into an unpowered PA0 and back-power the chip through its protection structure. D2 blocks that, and still lets PA0 see the press (Circuit).
- **Why silicon (1N4148W), not Schottky:** in ship mode D2 is reverse-biased by ≈ 4 V for months. A 1N4148W leaks ≤ 25 nA at 20 V **[1N4148W EC]**; a small Schottky leaks µA, which is comparable to the whole ship-mode budget (12 µA). The price is a higher forward drop, which costs margin on PA0 (Limits).
- **Why PA0:** it's a wake-up pin (DS12110 calls it **WKUP0**; RM0433's registers number the same pin **1**: WKUPEN1, WKUPP1, WKUPPUPD1, because "WKUP1 to WKUP6 correspond to WKUPn pin+1" **[ST-RM0433 Table 150 note 4]**). So it can wake the chip from Standby as well as Stop, which keeps the cheaper "Off" option open (Power states).
- **Cost:** one diode (C81598, Basic) and one test pad. The decision was made 2026-11-27 (BOM_DRAFT decision 3, REV1_SCOPE).

### Circuit (from the netlist and board file, 2026-11-29) ✅

```
                    U2 BQ25895 pin 12 (~QON) ── 200 kΩ internal pull-up ── BAT (battery only) / ≈ 4.3 V (VBUS 5 V)
                          │
 SW101 pad 2 ─────────────┼──────── TP3 (QON test pad)                    net QON
 SW101 pad 1 ── GND       │
 (carbon pill bridges     ▼ D2 1N4148W: pin 1 = K on QON, pin 2 = A on KEY_POWER
  pad 1 ↔ pad 2)          │
                    U1 pin 22 PA0 ── internal pull-up 30–50 kΩ ── +3V3     net KEY_POWER
```

Netlist: **QON** = D2-1 (K), SW101-2, TP3-1, U2-12. **KEY_POWER** = D2-2 (A), U1-22 (PA0). SW101-1 is on GND. The board file matches pad for pad. Nothing else is on either net: no debounce cap, no ESD part, no external pull.

How it reads:

- **Released:** QON sits at its pull-up (BAT on battery; ≈ 4.3 V with USB in **[TI-BQ5 §7.5 V(QON)]**). PA0 sits at +3V3 (3.15 V). D2 is reverse-biased (or forward by ≤ 0.15 V on a nearly flat cell, which passes nA). PA0 reads high.
- **Pressed:** the pill shorts QON to GND, below QON's 0.4 V V_IL. PA0's pull-up current (≈ 65 µA typ) flows through D2 into the pill, so PA0 sits one diode drop up: **≈ 0.5 V typ, up to ≈ 0.65 V worst** 🔶 (Limits). That's below the STM32's V_IL (0.3 × VDD = 0.95 V at 3.15 V) **[ST-DS T157]**. PA0 reads low.
- **Ship mode (+3V3 off):** QON is pulled to BAT, PA0 is unpowered at ≈ 0 V, and D2 blocks the 4 V. A press pulls QON low; PA0 doesn't take part.

### Parts and why each value

| Ref | Part | Why | Status |
|---|---|---|---|
| SW101 | `softKey:softkeyViaImage3` pad pair (F.Cu, ENIG), under the TI-81's own rubber key | Same interdigitated pad as the 49 matrix keys; pad 2 on QON, pad 1 on GND. Matrix slot Row 10 / Col 1, left unused in the matrix | ✅ netlist, board |
| D2 | 1N4148W, SOD-123 (C81598, Basic) | 75–100 V, 150–300 mA ratings are irrelevant here; what matters is the leakage (≤ 25 nA at 20 V, 25 °C) and V_F at ≈ 0.1 mA (≤ 0.715 V at 1 mA, so ≈ 0.6 V max at 0.1 mA 🔶) | ✅ [1N4148W EC] |
| TP3 | 1.5 mm pad, B.Cu | Scope or short QON on the bench: ship-mode exit and the hard reset can be tested without the key mat | ✅ board |
| — | QON pull-up, internal 200 kΩ | Pulls to BAT on battery, ≈ 4.3 V typ with VBUS = 5 V (5.8 V with a 9 V input, which can't happen here: the charger's D± are open, so it never asks for HVDCP, §2) | ✅ [TI-BQ5 §7.5] |
| — | PA0 pull-up, internal 30 / 40 / 50 kΩ | Set by firmware; no external part. It's the only thing that drives KEY_POWER | ✅ [ST-DS T157 R_PU] |

### Limits

| Item | Value | Source |
|---|---|---|
| QON levels | V_IL ≤ **0.4 V**, V_IH ≥ 1.3 V; abs max −0.3 to 7 V | [TI-BQ5 §7.1, §7.5] |
| PA0 levels | V_IL ≤ **0.3 × VDD** (0.90 V at the 3.007 V worst-case +3V3, 0.95 V at 3.15 V); V_IH ≥ 0.7 × VDD; hysteresis 250 mV typ. PA0 is FT_a (5 V tolerant only while VDD is up) | [ST-DS T157, pin table] |
| D2 forward drop | ≤ 0.715 V at 1 mA. At the 50–95 µA PA0 pull-up current that is ≈ 0.5 V typ, ≈ 0.6 V max at 25 °C, ≈ 0.65 V at 0 °C 🔶 (≈ 0.11 V per decade, +2 mV/°C cooler). *The earlier figure, 0.45 V, was optimistic.* | [1N4148W EC] 🔶 |
| D2 leakage | ≤ 25 nA at 20 V, 25 °C. In ship mode that's < 1 % of the 12 µA budget | [1N4148W EC] |
| Pill current while pressed | PA0: (3.15 − 0.5) V / 40 kΩ ≈ 65 µA typ (≤ 95 µA with a 30 kΩ pull-up); QON: 4.3 V / 200 kΩ ≈ 21 µA. **≈ 86 µA typ, ≈ 115 µA worst** through the pill | 🔶 from the above |
| **Pill resistance the ON key tolerates** | PA0 low: (V_IL − V_F) / I. **≈ 5 kΩ typ, ≈ 2 kΩ worst** (0.90 − 0.65 V at 115 µA). QON low with the MCU on (hard reset): 0.4 V / I ≈ **4.7 kΩ typ, 3.5 kΩ worst**. QON low in ship mode (only the 18–21 µA QON current): **≈ 19 kΩ**. A matrix key, for comparison, tolerates ≈ 11 kΩ worst (row driven low, 30 kΩ pull-up, V_IL 0.9 V) | 🔶 |
| ESD | QON ±2 kV HBM; the pad is under the rubber mat, like the matrix keys; no ESD part (none on the TI-81 either) | [TI-BQ5 §7.2] |

The ON key is the **least tolerant key on the board** to a worn carbon pill: about 5× less margin than a matrix key, because the diode drop eats most of PA0's low window and QON's threshold is only 0.4 V. New pills are tens to a few hundred Ω, so it works; but the mat is a reused, decades-old TI-81 part. **Measured 2026-11-29: ≈ 200 Ω** closed, **≈ 600 Ω on a very light press** (the user's multimeter, on the reused mat's ON pill), about 10× (light press: 3×) inside the 2 kΩ worst case: PA0 sits ≈ 25 mV (light press ≈ 70 mV, so ≤ 0.72 V worst against V_IL 0.90 V) above D2's drop. So no external pull-up is needed; one (≈ 220 kΩ to +3V3, internal pull-up off) was considered and **not added**, since it only helps above ≈ 1–2 kΩ and makes KEY_POWER 5× more open to noise.

### Timing

All from **[TI-BQ5 §7.6, T_J −10 to +60 °C]**:

| Item | Min | Max | What it means |
|---|---|---|---|
| t_SHIPMODE (QON low to leave ship mode) | 1.25 s | 2.25 s | Only a hold ≥ 2.25 s is certain. Tell the user "hold ON about 3 s" |
| t_QON_RST (QON low to start the hard reset; battery only, BATFET on) | 12 s | 18 s | A hold this long on battery cuts SYS |
| t_BATFET_RST (BATFET off during the hard reset) | 350 ms | 550 ms | SYS and +3V3 collapse; the MCU gets a clean power-on reset 🔶 (Gotchas) |
| t_SM_DLY (ship-mode entry delay, BATFET_DLY = 1) | 10 s | 15 s | Time firmware has between writing BATFET_DIS and losing power |
| Ship-mode exit trigger | — | — | "A logic **high to low transition** on QON with t_SHIPMODE deglitch" **[TI-BQ5 §8.2.10.2]**: an edge, then a held low. A key that is already down when the BATFET opens doesn't count; it has to be released and pressed again |
| Wake from Stop | — | — | µs (EXTI0 falling edge). Firmware debounces after waking |
| Wake from Standby | — | — | A full reset and boot, then the panel's 120 ms Sleep Out (§8); ≈ 0.2–0.3 s before the screen is back 🔶 |

### Power states

| State | What's running | How you get there | How ON gets you out | Battery drain |
|---|---|---|---|---|
| **On** | Everything | — | — | **≈ 190 mA typ from the cell (≈ 0.72 W)** at full brightness, Pi off: MCU ≈ 110 mA at 400 MHz on +3V3, through the buck, plus the backlight's 65 mA from SYS. ≈ 160 mA at the default brightness (level 6). Breakdown and running times: [Battery life](#battery-life-and-choosing-the-cell) 🔶 *(corrected 2026-12-08; this row said "tens of mA")* |
| **Off, Stop** (`2nd` + `ON`, as on the TI-81) | +3V3 stays up (the RT8059 has no enable); MCU in **Stop**, RAM and GPIO states kept; panel in Sleep In, backlight off, flash powered down | Firmware | **Any press**: falling edge on PA0 → EXTI0 → the MCU resumes; firmware wakes the panel (§8) | MCU **1.27 mA typ, 6.3 mA max at 25 °C** (SVOS5, flash off) **[ST-DS T133]** + charger 32 µA + buck ≥ 78 µA + panel ≤ 100 µA → **≈ 1.5 mA typ, up to ≈ 6.5 mA** 🔶 |
| **Off, Standby** (option, Firmware rule 3) | +3V3 up; MCU in **Standby** (RAM lost except the 4 KB backup SRAM; I/Os high-Z); panel, flash and backlight as above | Firmware saves state, then enters Standby with WKUP pin 1 (PA0) armed | **Any press** → reset → boot → state restored | MCU **≈ 4.3 µA typ** (backup SRAM + RTC on, 3 V) **[ST-DS T135]** + the same ≈ 0.2 mA of other loads → **≈ 0.2 mA** 🔶 |
| **Storage off** (ship mode) | Nothing: the BQ25895 opens its BATFET, SYS and +3V3 fall | Firmware sets BATFET_DLY = 1, then BATFET_DIS = 1 (REG09, read-modify-write); power goes 10–15 s later | **Hold ON ≥ 2.25 s** (fresh press), or plug in USB; the MCU cold-boots | **≈ 33 µA typ / 44 µA max**: the charger's 12 / 23 µA **[TI-BQ5 §7.5]** plus ≈ 21 µA in the VBAT_SENSE divider (R20/R21 sit on the cell side and are never switched off; corrected 2026-11-30) |
| **Hard reset** | — | **Hold ON 12–18 s on battery** (no USB) | Automatic: BATFET off for 350–550 ms, then on; the MCU cold-boots | — |

What that means on the frozen ≈ 2000–2500 mAh cell 🔶: **Off in Stop ≈ 2 months typ, but only ≈ 2 weeks on a worst-case MCU**; Off in Standby **≈ a year**; ship mode is limited by the cell's own self-discharge. Running time with the calculator on (and with the Pi): [Battery life](#battery-life-and-choosing-the-cell). *Correction 2026-11-29: §1 Limits gave 6.3 mA as the 85 °C figure; DS12110 Table 133 gives it as the **25 °C maximum** (85 °C max is 42.5 mA).*

### Gotchas

- **The ON pad is wired to QON, not to PA0.** In `keypad.kicad_sch` SW101 sits between GND and QON; the PA0 connection is D2 on the Charger sheet. A probe on PA0 while pressed reads ≈ 0.5 V, not 0 V. That's normal.
- **A worn pill fails the ON key first** (Limits). Symptom: ON works for ship-mode exit (19 kΩ tolerance) but not for waking from Off or for reading the key while on (2–5 kΩ). If the bench shows it, the rev 2 fix is a key-side change (a fresh pill or a dedicated contact), not firmware.
- **A short tap doesn't leave ship mode.** QON needs 1.25–2.25 s low. And because the exit wants a high-to-low edge, the user can't stay on the key from the "storage off" command through to the power-down and expect it to wake; release, then press and hold.
- **After a cold boot from ship mode or a hard reset, ON is still held.** The MCU starts while the user is still on the key. Wait for PA0 to go high before accepting ON, or the wake-up press becomes a stray `ON` keypress.
- **Ship mode with USB in isn't specified.** The datasheet lists *plugging in* an adapter as an exit event **[TI-BQ5 §8.2.10.2]**; what BATFET_DIS = 1 does with VBUS already present (SYS stays up on VBUS with the cell disconnected, then dies at unplug?) isn't stated 🔶. Firmware shouldn't offer storage off with USB in (§2 reads VBUS_GD).
- **The hard reset works only on battery.** With USB in, a 12–18 s hold does nothing **[TI-BQ5 §8.2.10.3]**. For a hung MCU on USB: unplug, then hold ON 12 s. The watchdog doesn't touch BATFET_RST_EN, BATFET_DLY or BATFET_DIS **[TI-BQ5 §8.3.1]**, so a hung MCU can't have turned the hard reset off by accident unless firmware cleared it.
- **Does 0.35 s with the BATFET off actually reset the MCU?** 🔶 In Stop (≈ 1.5 mA) on ≈ 100 µF of SYS + 3V3 capacitance, SYS falls ≈ 15 V/s, so it's gone well before 350 ms; with the MCU running it's faster still. Check it on the bench anyway (Still to verify 4).
- **KEY_POWER is a long high-impedance line.** ≈ 85 mm from D2 to PA0, held only by a 40 kΩ pull-up. A coupled spike can raise a false wake: harmless (firmware wakes, finds no key and goes back to Off), but it costs battery if it repeats. Route it over solid GND and clear of the switch nodes (L1/U2 SW, L2, L3/U8). QON (200 kΩ) is even higher impedance, but it is deglitched by seconds, so it can't be falsely triggered.
- **Entering Off while ON is still held.** `2nd` + `ON` is pressed, so at the moment firmware goes to Off the key is usually still down. In Stop, EXTI0 is edge-triggered and the release is a rising edge, so nothing happens; in Standby, arming the wake pin while it's low wakes the chip immediately (Firmware rule 3). Wait for PA0 high (debounced) first.
- **Standby lets every GPIO float** (except the wake pin). The board has pulls where it matters: AW9364 EN internal pull-down (§6), R14 on PI_EN (§4), R15 on flash /CS (§5). The panel's bus lines float; its control lines are held by R1 (RESX) and, since 2026-11-30, R29 (CSX high = panel deselected, §8), so the floating RDX/WRX/D/CX/DB inputs are ignored by its interface logic. Floating CMOS inputs on a sleeping ILI9341 could draw extra current or see stray edges 🔶; a Standby Off has to be measured (Still to verify 3) before it's adopted.
- **The ON key can't be part of the matrix scan.** It isn't on a row or column, so `2nd` + `ON` is read from PA0 while `2nd` is latched.

### Placement and routing (board file, 2026-11-29)

| Item | As placed | Note |
|---|---|---|
| SW101 | (120.50, 152.25), F.Cu; pad 2 (QON) anchor (117.95, 149.55), pad 1 (GND) anchor (123.18, 154.92) | Bottom-left key; fixed with the keypad |
| D2 | (119.65, 155.00), B.Cu, directly under the key; pad 1 (K, QON) (118.00, 155.00), pad 2 (A, KEY_POWER) (121.30, 155.00) | `place/place_main.py` |
| TP3 | (118.00, 157.50), B.Cu, below D2 | |
| U2 pin 12 (QON) | (169.45, 153.56), B.Cu, facing down (§2 placement) | ≈ 52 mm right of D2 |
| U1 pin 22 (PA0) | (134.18, 70.50), B.Cu | ≈ 85 mm above D2 |
| Copper | **None yet**: QON and KEY_POWER have no tracks (stage 8) | |

Routing rules for stage 8:

1. **Vias stay out of `KP_NOVIA_SW101`** (x 116.53–124.61, y 148.76–155.71). D2's pads and SW101's pad 2 are inside it, so the F.Cu → B.Cu hop for QON goes just outside: left of x 116.5 (the 4 mm strip to the edge) or below y 155.7 next to TP3. SW101's GND pad needs its own via below y 155.7 too.
2. **QON to U2** crosses the bottom band, where U6, R16/R17 and J2 sit (x ≈ 129–138). Take it on In2 (horizontal layer) under that block, back up to B.Cu near pin 12. It's DC; 0.2 mm Default class.
3. **KEY_POWER to PA0** goes up through the keypad on In3 (vertical layer) or a column gap, over In1/In4 GND, away from the switch nodes. 0.2 mm, Default class.

### Firmware (all the rules this block creates)

1. **PA0:** input, internal pull-up on, falling-edge EXTI0. Never drive it as an output: a high output would push current through D2 into the pill on every press. Debounce in firmware (carbon pill), as on the F429 build, where ON is EXTI on PE6 (`KEYPAD_ON_PIN`, `app_init.c`); the port moves it to PA0 / EXTI0.
2. **Boot:** if PA0 is low at start-up, wait for it to go high before treating ON as a keypress.
3. **Choose the Off mode (open decision, firmware port).** Stop is the simple choice: RAM and screen state survive, wake is instant, but drain is ≈ 1.5 mA typ and up to ≈ 6.5 mA. **Standby** cuts that to ≈ 0.2 mA, at the cost of a cold boot (≈ 0.2–0.3 s) and saving state before going off (to the flash persist block, or the 4 KB backup SRAM if it fits). For Standby, set WKUPEN1, WKUPP1 = 1 (falling) and WKUPPUPD1 = pull-up in PWR_WKUPEPR, because in Standby "all I/O pins are high impedance without pull" except enabled WKUP pins **[ST-RM0433 PWR Standby "I/O states", §6.8.9]**. **Arm it only after ON is released:** enabling a falling-edge WKUP pin that is already low raises a wake-up at once **[ST-RM0433 §6.8.9 note]**, so `2nd` + `ON` would bounce straight back on. Either way, put the panel in Sleep In, the flash in power-down and PD12 low first (§5, §6, §8).
4. **Storage off:** write REG09 read-modify-write with BATFET_DLY = 1, then BATFET_DIS = 1, so firmware has 10–15 s to save state and blank the screen. Turn the Pi off first (§4). Refuse with USB in (Gotchas). If ON is pressed during the delay, clear BATFET_DIS to cancel ⚠️ (Still to verify 5). After a long time in Stop, firmware can drop to ship mode by itself (timeout not decided).
5. **Leave BATFET_RST_EN = 1** (REG09 bit 2, default). It's the only way to recover a hung MCU on battery without opening the case. Firmware does nothing on a 12 s+ hold; the charger does it.
6. **User text:** "Hold ON to turn on" after storage off; a short press is enough from Off.

### Still to verify ⚠️

1. **ON pill resistance:** ≈ 200 Ω firm / ≈ 600 Ω very light press, measured 2026-11-29 with a multimeter ✅. Left: PA0 while pressed on the board (expect ≈ 0.5 V).
2. **Ship-mode exit time** on the real key: hold times 1.0 / 1.5 / 2.5 s; ship-mode current at BAT (expect 12 µA).
3. **Off current** in Stop and, if rule 3 goes that way, in Standby, measured on BAT with everything in its off state. Watch for extra current from the panel's floating lines in Standby.
4. **Hard reset:** hold ON (or short TP3 to GND) for 18 s on battery, with the MCU running and in Stop; check the MCU cold-boots.
5. **Cancelling storage off:** set BATFET_DIS with BATFET_DLY = 1, clear it within 10 s, and check the power stays up. Also what happens if BATFET_DIS is written with USB in.
6. **False wakes:** leave the board in Off overnight with USB charging (switch nodes running) and count wake-ups.

---

## 10. USB-C connection (subsystem)

**What this section is:** the single place for the whole USB-C path, from the receptacle to the charger and the MCU: circuit, parts, safety, placement, trace widths, firmware and what is still unverified. Per-IC limits stay in §1 (STM32 USB), §2 (BQ25895) and §7 (TPD4E05U06); part numbers and prices stay in BOM_DRAFT block 6. **Audited 2026-11-27** against the schematic netlist (`kicad-cli` export), the connector drawing, and the USB Type-C R2.5 and USB 2.0 specifications (downloaded from usb.org the same day).

**Status legend:** ✅ checked against the source named · 🔶 reasoned from datasheet figures, not measured · ⚠️ open (needs a decision, a bench test or a document check).

### Circuit (from the netlist, 2026-11-27) ✅

```
J2 VBUS (A4B9, B4A9) ── VBUS ── C18 4.7 µF 25 V ── U2 BQ25895 pin 1 ─(RBFET)─ PMID (44 µF) ─► buck ─► SYS (─► U8 ─► Pi)
J2 CC1 (A5) ── U6 pins 1+10 ── R16 5.1 k ─ GND
                        └─ R18 10 k ── CC1_ADC ── C38 100 nF ─ GND,  U1 pin 32 (PC4)
J2 CC2 (B5) ── U6 pins 5+6 ── R17 5.1 k ─ GND
                        └─ R19 10 k ── CC2_ADC ── C39 100 nF ─ GND,  U1 pin 33 (PC5)
J2 D+ (A6 + B6) ── U6 pins 4+7 ── U1 pin 71 (PA12, OTG_FS DP)
J2 D− (A7 + B7) ── U6 pins 2+9 ── U1 pin 70 (PA11, OTG_FS DM)
J2 GND (A1B12, B1A12) + shell tabs 1–4 ── GND;  U6 GND pins 3, 8
J2 SBU1/SBU2 (A8, B8): unconnected.  U6 NC 6, 7, 9, 10: on their channels' nets (flow-through; §7, 2026-11-29)
```

Both D+ pins and both D− pins are joined, so the plug works either way up. Nothing else touches VBUS: no TVS, no fuse, no bulk cap (reasons below).

### Parts and why each value

| Ref | Part | Why this value | Status |
|---|---|---|---|
| J2 | HRO TYPE-C-31-M-12 (C165948), USB 2.0, 16-pin top-mount SMD + 4 shell tabs in plated slots | **5 A, 20 V rating** (the spec rates every Type-C receptacle for 5 A [USB-C §2.3.4]); 10,000 mating cycles; −30 to +80 °C; reflow 260 °C for 10 s.** Body 8.94 × 7.35 mm, **3.26 mm above the board**; front lip sits at the PCB edge line on the drawing | ✅ [HRO drawing, notes 3–6] |
| R16, R17 | 5.1 kΩ 1 % | Sink Rd on CC1/CC2: required on **both** pins, also for dead-battery charging. Rd must be 5.1 kΩ ± 10 % to read the current advertisement; this counts the **total** resistance into the CC pin, so nothing else may load CC at DC (true here: the 10 k path ends in a cap and a high-impedance ADC pin while the MCU runs). Max pin voltage 2.04 V | ✅ [USB-C §4.8.5, T4-28 + note 2] |
| R18, R19 | 10 kΩ 1 % | Isolate and filter the ADC pins (1 ms with C38/C39) at the end of the long CC run. *They don't limit injection: the TT pins have none below 4.0 V (§7, corrected 2026-11-29)* | 🔶 |
| C38, C39 | 100 nF 50 V X7R | ADC hold caps after the 10 k: the 12-bit ADC needs R_AIN ≤ 1150 Ω, so it samples from the cap. τ = 1 ms; read CC no faster than every ~10 ms | ✅ [ST-DS T184] |
| U6 | TPD4E05U06DQAR | IEC 61000-4-2 ±12 kV contact on D+, D−, CC1, CC2; 5.5 V stand-off; 0.5 pF | ✅ [TI-TPD §5.2, §5.4] |
| C18 | **4.7 µF 25 V X5R 0805** (C1779, Samsung CL21A475KAQNNNE) | BQ25895 VBUS decoupling, and the only capacitance the cable sees at attach. **USB requires 1.0–10 µF across the whole 0–5.25 V range** (C_RPB). The original 1 µF X5R 0603 lost capacitance under 5 V DC bias and fell below the minimum; 4.7 µF is ≈ 3 µF at 5 V and under 10 µF at 0 V. Changed 2026-11-27 | ✅ [USB2 Device Capacitance ECN, T7-7], [USB-C §4.4.2 T4-3] |
| — | D+/D− straight to PA12/PA11, no series resistors | The OTG_FS PHY is internal and needs no external pull-up or series R | ✅ [ST-AN2606 T145] (DFU note "no external pull-up") |

**Why C18 was 1 µF, and what changed at 4.7 µF** (swapped 2026-11-27). The 1 µF came straight from TI: the pin table says "place a 1-uF ceramic capacitor from VBUS to PGND", and TI's own EVM fits 1 µF 25 V X7R 0805 [TI-BQ5 pin table; TI-EVM BOM C1]. Neither is written with the USB minimum in mind, and the datasheet gives no maximum. The charger's buck input capacitor is on **PMID**, not VBUS [TI-BQ5 §9.2.2.2], so C18 is only decoupling. Effects of 4.7 µF (≈ 3 µF at 5 V) 🔶:

| Effect | Result |
|---|---|
| USB 1.0–10 µF window | Fixed: inside it at 0 V and at 5 V |
| Inrush at attach | ≈ 26 µC, half of what the 10 µF limit allows |
| Hot-plug ringing | Same or lower: more C raises the cable's damping (ζ ∝ R·√(C/L)) |
| Charger control loop | Not involved (input cap is on PMID) |
| Unplug while in HIZ (USB suspend) | VBUS takes ≈ 0.1–0.3 s to fall below UVLO on the 15–35 µA HIZ current [TI-BQ5 §7.5 I_VBUS_HIZ], so firmware sees the unplug a little later. Harmless |
| Voltage rating | 25 V instead of 50 V: still above the BQ25895's own 22 V limit |
| Footprint, cost | 0603 → 0805, next to U2 pin 1; nothing is placed yet. Pick a Basic part (no fee) |

### Safety and fault analysis

| Hazard | What protects the board | Status |
|---|---|---|
| ESD on D±/CC | U6 at the connector, clamps 10 V at 1 A | ✅ |
| ESD / hot-plug ringing on VBUS | VBUS is up to **5.5 V** at the source. A small ceramic behind a cable can ring to about 2× that, ≈ 11 V, at plug-in. VBUS is rated **22 V abs max** and C18 ≥ 25 V, so there's ~2× margin. No TVS needed | ✅ 5.5 V [USB2 VBUS Max Limit ECN]; 🔶 ringing; ⚠️ scope it on the first board |
| Higher-voltage source | The board never asks for more than 5 V: no PD controller, D+/D− open on the charger. A 9 or 12 V supply that forces it anyway is still accepted (OVP at 14–14.6 V) | ✅ [TI-BQ5 §7.5] |
| Overcurrent from the port | The BQ25895 limits input current (IINLIM ≤ ILIM ceiling 2.67–3.25 A). Firmware sets IINLIM from the CC reading | ✅ [TI-BQ5 §8.2.12] |
| **Drawing more than "Default" allows** | With CC at Default, a USB 2.0 port allows **100 mA until the device is configured** and 500 mA after; in suspend, 2.5 mA. The BQ25895's power-up default is **500 mA** (D+/D− open), so before firmware enumerates (and always with a flat battery) the board draws up to 5× the unconfigured limit. 1.5 A and 3 A advertisements need no enumeration. Rev 1 accepts the flat-battery case as a **known deviation** (nearly every port tolerates it); firmware must handle the rest (see Firmware) | ✅ [USB-C §2.3.4, §4.6.2.1], [USB2 §7.2.1, §7.2.3]; ⚠️ VBUS_STAT bench read |
| Short between VBUS and GND **on this board** (before the charger) | **Nothing on the board.** It relies on the source's own current limit, which every USB port and charger must have. A fuse/PTC was left out on purpose (rev 1 scope); the real risk is a solder bridge between the VBUS and GND pads. The footprint fix (2026-11-27) widened that gap from 0.1 to the drawing's **0.20 mm**; still inspect J2 after assembly | 🔶; ✅ footprint fixed |
| CC shorted to VBUS (bad cable) | At 5 V: below U6's 5.5 V stand-off. **Corrected 2026-11-29:** PC4/PC5 are TT pins with no positive-injection path below 4.0 V, so R18/R19 don't limit anything: the pin sits at 5 V, 1 V over its 4.0 V absolute maximum, with ≈ 0.1 mA through its ESD structure; a brief touch is filtered by the 1 ms RC. Accepted risk (§7 Gotchas). At 20 V (only a faulty PD source that ignores the protocol) U6 would conduct and may fail: accepted risk | 🔶 [ST-DS T119, T120] |
| Flat battery, MCU unpowered, USB plugged in | **Corrected 2026-11-29:** PC4/PC5 are TT pins with no positive-injection path below 4.0 V [ST-DS T120 note 3], so they don't clamp to the dead VDD rail and CC sees Rd alone (the first version assumed a ≈ 0.4 V clamp through the 10 k). With the spec's pull-ups: Default (56 k to 5 V) → CC ≈ 0.41 V; 3 A current source (330 µA) → ≈ 1.68 V; 3 A resistor (10 k to 5 V) → ≈ 1.69 V, inside the pins' 4.0 V absolute maximum with VDD = 0. All are inside the dead-battery window the spec requires (vRd-connected 0.249–2.181 V) and above the source's Ra threshold, so the source still turns VBUS on. The charger starts on its own (ILIM fitted, OTG pulled down) | ✅ windows [USB-C §4.8.5, T4-35, T4-37]; ✅ no clamp [ST-DS T120]; ⚠️ bench (§7 Still to verify 3) |
| Reverse plug, reverse polarity | Not possible: USB-C is keyed for power, and both D± pairs are joined | ✅ |
| 44 µF on PMID switched in after attach (66 µF until C31 was removed, 2026-11-28) | USB 2.0 allows at most 10 µF of **change** in capacitive load; anything more needs surge limiting. PMID's 44 µF is connected by the BQ25895's RBFET after the source qualifies, and TI doesn't say whether that turn-on is current-limited | ✅ rule [USB2 §7.2.4.1]; ⚠️ scope VBUS droop at plug-in (≤ 330 mV at the host) |
| Shell | Straight to GND. Fine for a battery device with no earth connection | ✅ design choice |
| Back-feed from the Pi's own USB | U8's shutdown disconnect blocks it while the Pi is off (§4) | ✅ [TI-61023 §7.3] |

### Placement (PCB)

| Item | Rule | Status |
|---|---|---|
| **Where J2 goes on the board** | **Decided 2026-11-27: bottom edge, on the outline's centre tab**: the place where a later model in almost the same case has its small TRS (link) jack. The tab (x 143.2–154.55, 2.8 mm deep, edge at y 162.8) came over with the outline from neo81-v1, where USBC1 already sat here. J2 is placed exactly as neo81-v1's USBC1: **(148.83, 158.78), 180°, back side (B.Cu)** (neo81-v1 frame: (86.33, 223.78); the board was moved to the middle of the A4 sheet by (+62.5, −65.0) on 2026-11-28). The rear shell slots are at y 157.07, so the drawing's 5.79 mm puts the board edge at y ≈ 162.86, which matches the tab edge; the receptacle mouth sticks out ≈ 1.1 mm past it (body front at y 163.88) to reach the case wall. The STAT LED, U6 and U2 go near it | ✅ placed; ⏸ **deferred (user, 2026-11-27): case measurement for later.** **The tab is not on the original board**: the photo (`_reference/TI-81 Stuff/TI-81bPCB_Mapped.png`) shows a straight bottom edge at y 160 with chamfered corners. neo81-v1 added the tab, so the board reaches 2.8 mm and the receptacle mouth ≈ 3.9 mm past the original edge. **Measure the gap from the original board's bottom edge to the inside of the case's bottom wall, and the wall thickness, at the TRS-jack position** |
| Board side | Same side as all other SMT parts (single-sided assembly); the keypad pads are on the front, so J2 goes on the back. Its four shell tabs are through-hole: their solder shows on the front, under the rubber mat, ~4 mm below the bottom key row. Check the mat sits flat there | ✅ placed; ⚠️ mat check |
| U6 | Between J2 and everything else, as close to J2 as possible; short GND path with its own vias to the GND plane | ✅ [TI-TPD §7.4] |
| R16/R17 | After U6, close to it | 🔶 |
| R18/R19 + C38/C39 | Near the MCU (PC4/PC5), so the long run is the 10 k-isolated side | 🔶 |
| C18 | At U2 pin 1, not at the connector (TI places it at the IC) | ✅ [TI-BQ5 T6-1] |
| U2 (BQ25895) | Close to J2 so the 3 A VBUS run is short; and close to the cell connector J3 for the BAT run. **Routing stage 0 (2026-11-28) chose the BAT side:** U2 is at x 170.7, J3 at 158.65 (BAT run ≈ 12 mm), J2 at 148.83, so the **VBUS run is ≈ 22 mm**: route it as a pour or ≥ 1.5 mm on an outer layer (Trace widths below; routed on In2 in stage 2) | 🔶 |
| Shell tabs and GND pins | Solder all four shell tabs (plated slots, paste-in-hole); stitch ≥ 4 GND vias around J2 to the plane | 🔶 |

### J2 footprint (fixed 2026-11-27)

J2 now uses `EasyEDA:USB-C_TYPE-C-31-M-12_HRO-2020` (`libs/EasyEDA.pretty/`), built from the HRO drawing (2020-12-08, "recommended PCB layout, component side"). The old easyeda2kicad footprint stays in the library for neo81-v1. KiCad's stock `USB_C_Receptacle_HRO_TYPE-C-31-M-12` was not used: it follows an older 2018 HRO drawing (power pads at ±3.25/±2.45, 1.45 mm pads), which disagrees with ours.

| Feature | Drawing | Old EasyEDA footprint | New footprint |
|---|---|---|---|
| Signal pads | 8 × 0.30, 0.50 pitch | ✅ | ✅ |
| Power pads | 4 × 0.60 at ±2.40 / ±3.20 → 0.20 mm VBUS–GND gap | 0.70 wide (0.1 mm polygon stroke) → 0.10 mm gap | ✅ 0.60, 0.20 mm gap |
| Pad length | 1.14 mm (1.64 pad top → peg, minus 0.50 slot → peg), ending level with the rear slot centres | 1.30 mm, 0.11 mm further back | ✅ 1.14 |
| Shell slots, drill | 0.60 × 1.70 rear, 0.60 × 1.40 front | 0.80 × 1.60 / 0.80 × 1.40 | ✅ |
| Shell slots, copper | 0.90 × 2.00 rear, 0.90 × 1.70 front (0.15 mm ring) | 1.20 × 2.00 / 1.20 × 1.80 | **1.00 × 2.10 / 1.00 × 1.80**: a deliberate +0.05 mm per side over the drawing, for JLCPCB's recommended 0.20 mm ring (user's choice, 2026-11-27) |
| Slot spacing | 8.65 across, 4.18 rear → front | ≈ ✅ | ✅ |
| Locating pegs | Ø0.60 holes at ±2.89, 0.50 in front of the rear slots | Ø0.75 plated, no copper, ±2.90 | ✅ NPTH Ø0.60 |
| Board edge | 5.79 in front of the rear slots | — | Fab line; on the board y = 162.86 vs tab 162.8 (sheet coordinates since 2026-11-28) |
| Silkscreen | — | front line 1.1 mm off the board | ✅ kept on the board; body outline on Fab |

The other 19 dimensions match the drawing exactly (checked on the placed footprint (KiCad Python) ); the pin order matches the drawing's top row. Front slot copper ends 0.65 mm inside the tab edge. **JLCPCB capabilities (checked 2026-11-27):** NPTH to track 0.2 mm (pegs: 0.200 / 0.235 ✅, at the limit); non-plated hole ≥ 0.50 (✅ 0.60); plated slot ≥ 0.35 multilayer (✅ 0.60); PTH annular ring multilayer 1 oz: minimum 0.15, recommended 0.20 (✅ 0.20 on all sides after enlarging the slot copper; the drawing's own 0.90-on-0.60 gives only the 0.15 minimum); SMD pad to pad 0.15 (✅ 0.20); hole tolerance +0.13/−0.08, so a 0.60 peg hole is ≥ 0.52 for the 0.50 peg. `h7b0-board.kicad_dru` allows 0.2 mm hole clearance inside J2 only (the board rule stays 0.25 mm). DRC: no J2 violations; ERC 0; parity 0.

### Trace widths and current

Copper weight: the board is **6-layer** (JLCPCB's 6-layer default is 1 oz outer, 0.5 oz inner ⚠️; confirm with the stackup chosen in routing stage 1). Widths from IPC-2221 (external layer, 1 oz) 🔶:

| Width (outer, 1 oz) | ≈ current at +10 °C | ≈ current at +20 °C |
|---|---|---|
| 0.5 mm | 1.4 A | 2.0 A |
| 1.0 mm | 2.4 A | 3.2 A |
| 1.5 mm | 3.2 A | 4.3 A |

Inner layers carry about half as much at the same width: keep high-current runs on the outer layers or use pours.

| Net | Worst-case current | Rule |
|---|---|---|
| VBUS (J2 → C18 → U2 pin 1) | **3.25 A** (ILIM ceiling, max K_ILIM) | **≥ 1.0 mm, prefer 1.5 mm or a pour**; keep it on one outer layer. If it must change layers, **≥ 4 vias** (0.8/0.4 mm). **As routed (stage 2, 2026-11-28): an In2 pour (0.5 oz), 3.4–4.8 mm wide, 3 vias at each J2 pad and 4 at C18**: B.Cu was blocked by the SW node, L1 and J3. Measured 13.5 mΩ (41 mV, 0.12 W at 3 A); see ROUTING_PLAN.md Stage 2 "Measured" |
| GND return near J2 | same as VBUS | Solid plane; ≥ 4 stitching vias at J2 |
| PMID (U2 → C19/C30) | 3.25 A pass-through | ≥ 1.0 mm |
| +5V (U8 → J5 Pi) | ≈ 1.5 A (U8's rating) | ≥ 0.8 mm (routed 0.8 mm B.Cu, 2026-11-28) |
| SYS → U8 (L3) | ≈ 2.8 A at 1.5 A out from 3.0 V | 1.2 mm B.Cu feed (routed 2026-11-28) |
| SW_CHG, SYS (L1 ↔ U2), VBAT (J3 ↔ U2) | ≈ 3.25 A charging + SYS | ≥ 1.5 mm or pour; SW_CHG as short and small as possible (switch node) |
| CC1/CC2, CC_ADC | µA | 0.2 mm (Default class) |
| USB_D+ / USB_D− | signal | Route as a pair, **0.15 mm wide, 0.16 mm gap** (the `USB` net class) on B.Cu over In4: **≈ 91–94 Ω** with solder mask (96.5 Ω bare), inside 90 Ω ± 15 % (field solver `route/usb_impedance.py`, 2026-11-29). Where the pair has to run on **In2**, use **0.12 mm / 0.20 mm gap (≈ 95 Ω)**: 0.15/0.16 there is only 83 Ω. Stage 3 used **0.127 / 0.193 mm (93.4 Ω)** on its ≈ 16 mm In2 stretch, because 0.127 mm is the board's minimum track width. **As routed (2026-11-30): ≈ 117 mm J2 → U1, skew 1.0 mm, two vias per line.** Same length within ~1 mm. **Length limit: ≤ 1 ns from the connector to the MCU** [USB2 §7.1.16] ≈ 175 mm on B.Cu (≈ 145 mm on In2); U6 → U1 pins 70/71 is 94 mm in a straight line, expect 100–120 mm routed. **No impedance control needed at full speed (12 Mb/s)**: an edge is ≥ 4 ns [USB2 T7-9], the line ≈ 0.7 ns. Keep the A6/B6 and A7/B7 joins under J2 as short stubs; keep the pair away from SW_CHG and L1. *Corrected 2026-11-29: this row said 0.2 mm and ≤ ~50 mm, written before the stackup and placement; at 0.2/0.2 the pair is 84 Ω, still in tolerance but off-centre* |

A track may neck down to the pad width for the last ~1 mm into a QFN or SOT-23 pin. **The KiCad netclasses carry these widths** (`HighCurrent`, 1.0 mm, for VBUS, PMID, +5V, SW_CHG and VBAT; `USB` pair class for D±), so the router defaults to them. SYS stays in `Power` (0.5 mm) because it also runs to the display FFC: widen its L1 ↔ U2 segment by hand.

### Firmware

- Disable OTG_FS VBUS sensing (PA9 is the debug UART); "USB present" = BQ25895 VBUS_GD after an INT on PB5. Set PWR_CR3 USB33DEN. Clock USB from HSI48 + CRS. ✅ (§1)
- Read CC1/CC2 on PC4/PC5, whichever isn't ~0 V: **< 0.66 V Default, 0.66–1.23 V → 1.5 A, > 1.23 V → 3.0 A**; only then raise IINLIM. Both thresholds sit inside the spec's decision bands for Rd ± 10 % (0.613–0.745 V and 1.165–1.368 V); below 0.276 V = nothing attached. Allow for ADC and divider error: the margins are ±47 mV and ±65 mV. ✅ [USB-C §4.11.3.2.2, T4-36] (revised by the 2025 ECN "Sink CC Pin Voltages")
- **Default advertisement (a computer port):** set IINLIM = 100 mA until the STM32 has enumerated and the host has set a configuration (descriptor bMaxPower = 500 mA), then 500 mA. On USB suspend, set the charger to HIZ (EN_HIZ) so VBUS draw drops to ≤ 2.5 mA, and run from the battery. Outside these rules only the pre-firmware flat-battery case remains (see Safety). ✅ [USB2 §7.2.1, §7.2.3], [USB-C §4.6.1.1]
- **1.5 A or 3 A advertisement:** draw up to it, also in suspend; no enumeration needed. ✅ [USB-C §2.3.4, §4.6.1.1]
- Watch for the advertisement changing while attached (a source may lower it) and follow it. ✅ [USB-C §4.6.1.1, §4.5.2.3]
- Clear AUTO_DPDM_EN; set ICHG and the watchdog first (§2).

### Still to verify ⚠️

1. ~~Decide the J2 position~~: bottom-edge tab, placed 2026-11-27 (see Placement). Case opening: **the user decided on 2026-12-01 that J2 is fine for rev 1 as placed** (no measurement before ordering; any change is rev 2).
2. ~~Fix the J2 footprint~~: done 2026-11-27, see "J2 footprint" below.
3. ~~Change C18 to 4.7 µF~~: done 2026-11-27 (C1779; ERC 0, DRC parity 0).
4. Bench: VBUS_STAT after plug-in (500 mA with D+/D− open); scope VBUS at plug-in (ringing, and PMID inrush through the RBFET); read CC on a 500 mA port, a 1.5 A charger and a 3 A charger.
5. Confirm the copper weight with the JLCPCB stackup when ordering.
6. ~~**Is VBUS live while the boost runs?**~~ **Moot since 2026-11-28: the BQ25895's OTG boost is never used** (the Pi has U8, §4; PB7 stays low), so nothing drives VBUS. Kept for the record: TI's application figure puts the boost load on PMID, but the boost section says "the VBUS output is 5 V" and specifies boost current at "I(VBUS) = 0 A", which suggests the RBFET conducts in boost mode. If it does, the USB-C VBUS pins carry 5 V whenever the Pi is powered from the battery. A sink must never drive VBUS [USB2 §7.2.1], and a host plugged in then would see our 5 V. Check on the bench (measure J2 VBUS with OTG on and no cable) or with TI; if it's live, firmware must turn the boost off before a cable is plugged, which it can't predict, so rev 2 would need a switch. ⚠️
   **Datasheet re-read 2026-11-27: almost certainly live** 🔶. The functional block diagram (§8.1) compares **VBUS**, not PMID, against V_OTG_OVP (comparator `VBUS_OVP_BOOST`), and §8.2.14.2 says that in boost mode the device "monitors the VBUS voltage". It is an OTG part: the boost is meant to feed the USB port. TI never says in words that Q1 is on in boost, so the bench check still stands. (Re-read 2026-11-28, SLUSC88C: §8.2.14.2.1 says the boost OVP trips when **PMID** exceeds V_OTG_OVP, so the text itself is mixed; see §2 "Still to verify" 4.) **What this means:** (a) **No effect on rev 1**, which never uses the OTG boost (the Pi has U8) and keeps OTG low. (b) No rev 1 hardware change: the scope is frozen, and firmware can catch most cases. A source's Rp pulls CC up **before** it applies VBUS, and a Type-C source applies VBUS only once VBUS is at vSafe0V, after a tCCDebounce of 100–200 ms [USB-C §4.5.2.2.8.2, T4-34]. So **while the boost is on, firmware polls CC1/CC2 (≤ 10 ms) and drives OTG low as soon as either rises above 0.2 V.** On the bench, check that VBUS then falls below vSafe0V (0.8 V per USB PD, not in our local specs ⚠️) well inside 100 ms. (c) A legacy USB-A-to-C cable always carries host VBUS, so for the few ms before firmware reacts, two 5 V supplies meet: accepted for rev 1. Rev 2 parking lot: a VBUS load switch.
7. ~~**⚠️ Stage 3: the D± pins can't escape on B.Cu (found 2026-11-29).**~~ **Done 2026-11-30:** C8 turned 180° in place (VCAP pad to pin 73), via pair at the pin tips, ≈ 16 mm on In2 at 0.127/0.193 mm down the left-edge strip, then B.Cu (ROUTING_PLAN "Stage 3"). The original note: U1 pins 70 (D−, y 62.5) and 71 (D+, y 62.0) face the board's left edge, and C8 (VCAP, 2.2 µF) sits right in front of them at x 116.4 with its GND pad (y 61.92) level with D+; the VCAP track from pin 73 to C8 pad 1 (y 63.48) also has to cross their exit. Either put a via pair at the pin tips (legal: between SW11's and SW21's no-via areas, y 60.2–68.5), run ≈ 15 mm on In2 at 0.12/0.20 mm and return to B.Cu clear of the parts round U1 (recommended), or move/turn C8. Decide at the start of stage 3 (ROUTING_PLAN stage 3 row).

---

## Battery life and choosing the cell

**What this section is:** how long a charge lasts with the calculator on, with and without the Pi, worked out from the datasheets and published Pi measurements, plus the cell choice that follows from it and the bench steps that replace the estimates. Written 2026-12-08. **Nothing here is measured on the board yet** 🔶. The off states (Stop, Standby, ship mode) are in §9 "Power states".

### Loads, from the cell's side

Every load is converted to watts drawn from the cell, through the part that feeds it (Power tree, top of this file). VBAT is taken as **3.8 V**, about the average of a LiPo between full (4.2 V) and the 3.6 V low-battery warning.

| Load | At the load | Path to the cell | From the cell | Source |
|---|---|---|---|---|
| STM32H743, running (firmware: **400 MHz, VOS1**, code from flash with cache; h743/README "Clocks") | **80 mA typ** with all peripherals off, **175 mA typ** with all on; the firmware uses a few (FMC, QUADSPI, USB, I²C, UARTs, timers), so **≈ 110 mA** | +3V3 | — | [ST-DS T130] |
| STM32H743, in Sleep between events (WFI in the FreeRTOS idle hook since 2026-12-09, `Power_Idle`; not measured yet) | 35 mA typ (all off) to 98 mA (all on) at 400 MHz VOS1 → **≈ 45 mA** | +3V3 | — | [ST-DS T134] |
| Panel logic, W25Q128 (mostly powered down), I/O | ≈ 10 + 2 + 8 = **≈ 20 mA** | +3V3 | — | BOM block 3 |
| **+3V3 total**, as built / with WFI idle | ≈ 130 mA × 3.15 V = **0.41 W** / ≈ 65 mA → **0.20 W** | RT8059 buck, ≈ 87 % at 0.1 A 🔶 (the efficiency curve has no 3.15 V-out line) | **0.47 W** / **0.24 W** | [RT-8059 efficiency curve] |
| Backlight, n = 4 (user level 9, the cap: 4 × 16.25 mA) | 65 mA | The AW9364 is a linear sink: the cell supplies I × VBAT, the headroom above the LEDs' Vf is burnt in the chip | 65 mA × 3.8 V = **0.25 W** | §6; [AW] |
| Backlight, n = 10 (user level 6, the default) / n = 8 (level 7) | 35 / 45 mA | same | **0.13 / 0.17 W** | §6; `backlight_seq.c` maps levels 0–9 to n = 16 … 4 |
| Pi Zero 2 W, headless, idle, WiFi connected, HDMI off | **100–130 mA at 5 V (0.5–0.65 W)**; 280 mA in one review with a different setup | U8 boost, **≈ 90 %** (94 % at 1.5 A per TI; lower in PFM at light load) 🔶 | 0.65 / 0.9 = **0.72 W** | [RPI-PWR]; [TI-61023 §6.6] |
| Pi, light use (SSH, small scripts, some WiFi traffic) | **≈ 1.0 W** 🔶 (between the idle and stress figures; nobody publishes this case) | U8 | **1.11 W** | — |
| Pi, all four cores busy (`stress-ng`) | **370–580 mA at 5 V (1.9–2.9 W)**; take 2.5 W | U8 | **2.78 W** | [RPI-PWR] |
| Charger quiescent, battery divider R20/R21, U8 off | 32 µA + 21 µA + 0.2 µA | — | ≈ 0.2 mW: ignored | §2, BOM block 7 |

**Series resistance** between the cell and SYS: cell ≈ 50–80 mΩ 🔶 + protection board ≈ 30–50 mΩ 🔶 + plug and wires ≈ 20 mΩ 🔶 + BATFET **11 mΩ typ** [TI-BQ5 §7.5 RON(BATFET)] ≈ **0.15 Ω**. The loss is I² × R with I = P / 3.8 V: **≈ 1 % at 0.19 A, ≈ 2 % at 0.4 A, ≈ 4 % at 0.9 A** (Pi busy).

**Usable energy:** rated capacity × 3.7 V × **0.85**. The 0.85 is the share of a LiPo's charge above 3.6 V at the light loads here (≤ 0.5 C) 🔶; the firmware stops saving and shuts the Pi down at 3.6 V (`CHARGER_LOW_BATTERY_MV`), so that's where a charge counts as used up, not at the cell's 2.8–3.0 V cut-out. That's **6.3 Wh** for a 2000 mAh cell, **7.9 Wh** for 2500 mAh.

### Running time

`hours = usable Wh / (P_loads + I² × 0.15 Ω)`, with I = P_loads / 3.8 V. Example, calculator at full brightness plus an idle Pi on the 2500 mAh cell: P = 0.47 + 0.25 + 0.72 = 1.44 W; I = 0.379 A; loss 0.022 W; 7.86 Wh / 1.46 W = **5.4 h**.

| Scenario | From the cell | Current | 2000 mAh | 2500 mAh |
|---|---|---|---|---|
| Calculator on, as built, brightest (level 9, n = 4) | 0.72 W | 190 mA | **8.7 h** | **10.9 h** |
| Calculator on, as built, default brightness (level 6, n = 10) | 0.61 W | 160 mA | 10.4 h | 13.0 h |
| Calculator on, WFI idle (firmware since 2026-12-09), level 7 (n = 8) | 0.41 W | 110 mA | 15.2 h | 19.0 h |
| **+ Pi idle, WiFi connected** (as built, brightest) | 1.46 W | 380 mA | **4.3 h** | **5.4 h** |
| + Pi idle, WiFi (as built, default brightness) | 1.34 W | 350 mA | 4.7 h | 5.9 h |
| + Pi idle, WiFi (WFI idle, level 7) | 1.15 W | 300 mA | 5.5 h | 6.9 h |
| + Pi idle, WiFi, **calculator Off** (APD after 5 min; the Pi keeps running, §4 rule 6; goes away once Off shuts the Pi down, decided 2026-12-13) | 0.73 W | 190 mA | 8.6 h | 10.7 h |
| + Pi light use (as built, brightest) | 1.86 W | 480 mA | 3.4 h | 4.2 h |
| + Pi busy, four cores (as built, brightest) | 3.62 W | 920 mA | 1.7 h | 2.2 h |

These are hours **of use**. Left alone, the calculator turns itself off after 5 minutes (APD, TECHNICAL "Power off") and then draws only the Off current (§9), so a charge lasts many days of normal use. **A running Pi is not turned off by APD** (§4 rule 6: it holds its own power through Stop), and with the MCU in Stop nothing polls the battery, so **rule 7's low-battery shutdown of the Pi can't happen while the calculator is off**: the Pi runs on until the cell's protection cuts out, an unclean power cut (ROADMAP §2 "Battery life"). **Decided 2026-12-13:** Off will shut the Pi down before Stop (§4 rule 6, ROADMAP §4 item 2); until that is in the firmware, shut the Pi down by hand before turning the calculator off. What moves these most, in order: **the Pi** (it doubles the load even idle; turn it off when it's not in use: U8's shutdown is a true disconnect, §4), **the MCU's Sleep between events** (the WFI in the idle hook, 2026-12-09, saves ≈ 0.23 W, a quarter of the calculator's draw), and **brightness** (level 9 → the default level 6 saves 0.12 W; level 0 saves 0.23 W). Cold and an aged cell take 10–30 % off any row.

### Choosing the cell

Space (enclosure model, `../enclosure/model/README.md`, re-run 2026-12-08): the cell must keep 0.8 mm under the board's parts. **J4 (the display FFC connector) sits over the top end of the old battery bay**, so the thicker the cell, the shorter it must be: **7.0 mm → 71.8 mm** of length, **7.3 mm → 68.5 mm**, **8.0 mm → 51.8 mm**. Width is set by the bay, ≈ 52 mm inside **from photos only (±2 mm)**; anything wider means cutting the bay's side walls and trusting a floor that hasn't been measured outside it.

| Cell | Size (mm) | Capacity | Fits | Runtime, brightest: calculator / + idle Pi | Price, 2026-12-08 |
|---|---|---|---|---|---|
| **Adafruit #2011** | 60 × 36 × 7 | 2000 mAh, protected, JST PH | **Yes, with room**: 60 of 71.8 along, 36 of ≈ 52 across | 8.7 h / 4.3 h | $12.50, in stock [ADA-2011] |
| **Adafruit #328** | 60 × 50 × 7.3 | 2500 mAh, protected, JST PH | **Yes if the bay is ≥ 51 mm wide inside**: 60 of 68.5 along, 50 across leaves ≈ 1 mm a side at the photo's 52 | 10.9 h / 5.4 h | $14.95, in stock [ADA-328] |
| 805050 (generic) | 8 × 50 × 50 + ≈ 4 protection board | 2200–2400 mAh (vendor listings) | Only turned sideways (54 across), so the bay walls must be cut; 8 mm leaves no room under J4 | ≈ 10 h / ≈ 5 h | various; unknown quality and plug wiring |
| 706062 (generic) | 7 × 60 × 62 | "3500 mAh" (one eBay listing; the volume suggests ≈ 2600–2900) | Needs the bay widened to ≈ 62 and an unmeasured floor | — | not recommended for rev 1 |

**Choice:** measure the bay's inside width with the caliper (after the Dremel work, at the middle and both ends). **≥ 51 mm: buy #328** (25 % more running time for $2.45). **< 51 mm: buy #2011**, which fits any plausible bay. Either way:

- **Polarity:** Adafruit only says its plug "matches all Adafruit LiPoly/LiIon chargers and boards". J3 expects **pin 1 = cell +**: check with a meter before plugging in, and re-pin the housing if it's reversed (BOM block 7).
- **Charge current:** ICHG ≤ 0.5 C (Firmware rule, §2) gives 1.0 A for #2011 and 1.25 A for #328, and Adafruit's own limit for #328 is 1.2 A. The firmware starts at 500 mA: a full charge then takes **≈ 4.5 h (#2011) / ≈ 5.5 h (#328)**, ≈ 2.5 / 3 h at 1 A.
- **Thickness check on arrival:** the case model needs the cell's real thickness, swollen-pouch tolerance included. Measure it; above 7.5 mm the #328's available length drops to 66 mm (still enough for 60).

### Checking it on the real board

Do these in order once the board runs the calculator firmware (ROADMAP §1 "Battery life"). Each step replaces one 🔶 above; write the results into the tables here and drop the 🔶.

1. **Load on a bench supply** (no cell, **USB unplugged**, so everything comes from J3; **J6 unplugged and the board power-cycled** after any OpenOCD session, whose DBGMCU settings keep the clocks running in Sleep and Stop): set the supply to **3.80 V, 1.5 A limit**, on J3 (polarity checked twice). Read the supply's current for:
   - calculator on, home screen, at brightness levels 9, 6 and 0 (`[2nd]` + `[↑]`/`[↓]`; the level shows top right). Expect ≈ 190 / 160 / 130 mA;
   - calculator busy (a long graph or `prgm` loop). Expect ≈ 65 mA more than idle on the home screen: the WFI idle sleeps only while no task runs, so the gap is what it saves;
   - Off (`[2nd]` + `[ON]`), on the supply's lowest range or a meter in series. Expect ≈ 1.5 mA (§9);
   - repeat the first case at **3.6 V and 4.2 V**. P = V × I should stay about the same (the buck and boost hold their output power); the backlight's share rises with VBAT, since it's linear.
2. **The Pi's share**, same set-up. Needs a way to turn the Pi on from the calculator or the console: only `Pi_Request(false)` is called today (`power.c`), so this waits for that firmware step. With the Pi headless (HDMI off, ACT LED off, `config.txt`), read the supply for: boot peak, idle with WiFi connected (≈ +190 mA expected), `scp` of a large file (light use), `stress-ng --cpu 4` (≈ +740 mA expected). Also check U8's temperature in the busy case (§4 Gotchas).
3. **Series resistance**, with the real cell fitted: read VBAT at J3 (meter on the pads) with the Pi idle and then busy. R = ΔV / ΔI, using the currents from step 2. Expect ≈ 0.15 Ω; much more means a poor cell, plug or crimp.
4. **A real discharge**, the number that counts. APD would turn the calculator off after 5 minutes without a key, so keep it on with a program that never ends (`:Lbl A` / `:Goto A`; APD never fires while a program runs), which is also the "as built" load. Charge to full (USB in until the charger reports charge done: `bq`, REG0B CHRG_STAT = 11), unplug, start a stopwatch, and run one scenario from the table. **With the Pi on**, let it log its own clock once a minute (`while true; do date >> ~/run.log; sync; sleep 60; done`): the firmware shuts it down cleanly at 3.6 V, so the last line is the table's running time even if nobody is watching. **Without the Pi** there's no low-battery warning on screen yet, so run until the calculator stops (+3V3 sags from VBAT ≈ 3.3 V, top of this file) and expect ≈ 1.1 × the table, since that uses almost all of the charge.
5. **What went back in:** recharge through an inline USB-C meter and note the mAh (or Wh) it reads. Charge in ≈ energy used / ≈ 0.9 (the charger's efficiency): a cross-check on the cell's real capacity.

If step 4 lands within ±15 % of the table, the estimate method is good enough for rev 2. If not, step 1's numbers show which row is wrong.

---

## Cross-IC checklist

| Check | Why | Source |
|---|---|---|
| +3V3 inside 3.0–3.3 V (set to 3.15 V; 3.007–3.298 V worst case) | Panel VCI/VDDI max 3.3 V; STM32 USB min 3.0 V | [ILI §18.2.1], [ST-DS T122], [RT-8059 EC] |
| VBAT ≤ 3.6 V (from +3V3) | STM32 VBAT operating range | [ST-DS §3.5.1] |
| ILIM resistor fitted (120 Ω) | Open ILIM = zero input current | [TI-BQ5 §8.2.12] |
| OTG pin pulled down; SYS ≥ 20 µF; PMID ≥ 8.2 µF | Boost off (never used); charger loop; PMID without OTG | [TI-BQ5 T6-1, §9.2.2.3] |
| No TT pin sees > VDD + 0.3 V | PC4/PC5 (CC sense) are TT | [ST-DS T122, pin table] |
| ADC sources > 1.15 kΩ have a hold cap | R_AIN limit | [ST-DS T184] |
| Every EN pin tied or pulled | RT8059, AW9364 EN must not float; BQ25895 CE tied, OTG pulled down; U8 EN (PI_EN) pulled down by R14 (and held up by the Pi through R27 once it runs) | [RT-8059], [AW], [TI-BQ5] pin tables |
| Firmware: I_CHG and watchdog before IINLIM | Default 2.048 A charge | [TI-BQ5 REG04, REG07] |
| Firmware: no flash erase below the battery warning | 400 ms sector erase | [WB §9.6 AC Electrical Characteristics] |
| USB-C: 5.1 kΩ Rd on both CC pins | Without Rd a USB-C source never turns VBUS on | [USB-C §4.8.5, T4-28] |
| USB: VBUS capacitance 1.0–10 µF across 0–5.25 V | Below 1 µF breaks attach detection; above 10 µF breaks the inrush limit. Here C18 (4.7 µF); PMID's 44 µF sits behind the RBFET | [USB2 Device Capacitance ECN], [USB-C §4.4.2 T4-3], [USB2 §7.2.4.1] |
| USB: ≤ 100 mA from a Default port until configured | 500 mA only after enumeration; 2.5 mA in suspend | [USB2 §7.2.1, §7.2.3] |

---

## References

Local copies are in `_reference/datasheets/` (local-only, not in git; see CLAUDE.md). "Checked" means the link opened on 2026-11-27.

| ID | Document | Public link (checked 2026-11-27) | Local file |
|---|---|---|---|
| ST-DS | ST **DS12110 rev 7**, STM32H742xI/G STM32H743xI/G datasheet. Table numbers above use the **rev V** chapter (§7: T119–T185); the rev Y chapter (§6) has the same tables under lower numbers | <https://www.st.com/resource/en/datasheet/stm32h743vg.pdf> | `STM32H743VG.pdf` |
| ST-RM0433 | ST RM0433, STM32H742/743/753/750 reference manual (PWR, RCC, FMC, QUADSPI, ADC registers) | <https://www.st.com/resource/en/reference_manual/rm0433-stm32h742-stm32h743753-and-stm32h750-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf> | `RM0433.pdf` (**Rev 9**, added 2026-11-29) |
| ST-AN4938 | ST AN4938, Getting started with STM32H74x/H75x hardware development (decoupling, VDDA filter, reset, boot) | <https://www.st.com/resource/en/application_note/an4938-getting-started-with-stm32h74xig-and-stm32h75xig-mcu-hardware-development-stmicroelectronics.pdf> | `AN4938.pdf` (added 2026-11-30) |
| ST-AN2867 | ST AN2867, Oscillator design guide (g_m,crit method, load capacitors, layout) | <https://www.st.com/resource/en/application_note/an2867-guidelines-for-oscillator-design-on-stm8afals-and-stm32-mcusmpus-stmicroelectronics.pdf> | `AN2867.pdf` (added 2026-11-30) |
| ST-ES0392 | ST **ES0392 Rev 16** (Oct 2026), STM32H742/743/750/753 errata. Silicon revisions: Y/W = REV_ID 0x1003, X = 0x2001, V = 0x2003, T/4/5/6 = 0x2007 (Table 2). Items used here: 2.7.1–2.7.6 (§5 Gotchas), 2.2.3, 2.2.13, 2.2.15, 2.2.21, 2.2.25, 2.2.30, 2.9.8 (§1 Gotchas, "Errata") | <https://www.st.com/resource/en/errata_sheet/es0392-stm32h742xig-and-stm32h743xig-device-limitations-stmicroelectronics.pdf> | `ES0392.pdf` |
| EPS-FC135 | Epson FC-135 / FC-135R crystal brief (Y2): CL 7/9/12.5 pF, ESR 50 kΩ max (FC-135R) / 70 kΩ max (FC-135), C1 3.4 fF typ, C0 1.0 pF typ, drive 0.5 µW (1.0 µW max), ±20 ppm, B −0.04 ppm/°C², turnover 25 °C ± 5 °C, 3.2 × 1.5 × 0.9 mm | <https://download.epsondevice.com/td/pdf/brief/FC-135_en.pdf> (read 2026-11-28); LCSC's C6554955 copy (2020 edition, read 2026-12-01: same figures, body 0.80 mm typ / 0.9 max, recommended land 1.0 × 1.8 mm pads at 2.5 mm pitch = the board's footprint) | `FC-135_Epson.pdf`, `Epson_FC-135R_C6554955.pdf` |
| YXC-5032 | YXC YSX530GA (X50328MSB2GI, Y1) spec sheet: 8–16 MHz ESR 80 Ω max, C0 5 pF max, drive 10–300 µW max (100 µW typ), ±10/±20 ppm, 5.0 × 3.2 × 1.2 mm; no C1 given | via datasheets.md library (read 2026-11-28) | `X50328MSB2GI_YXC.pdf` (image-only; the library has a text copy) |
| ST-AN2606 | ST AN2606 Rev 71, STM32 system memory boot mode: §63 STM32H74xxx/75xxx, Tables 145–146 | <https://www.st.com/resource/en/application_note/an2606-stm32-microcontroller-system-memory-boot-mode-stmicroelectronics.pdf> | `_reference/datasheets/AN2606.pdf` |
| TI-BQ5 | TI **SLUSC88** (BQ25895; read from the datasheets.md library copy on 2026-11-27; §2 re-read from **SLUSC88C**, October 2022, on 2026-11-28; whole sheet re-checked 2026-11-30) | <https://www.ti.com/lit/ds/symlink/bq25895.pdf> | `BQ25895Charger_SLUSC88C.pdf` (added 2026-11-30) |
| TI-61023 | TI **SLVSF14B** (Aug 2020), TPS61023 (U8, the Pi boost): §6.3 recommended conditions, §6.5 electrical characteristics, §7.3 (disconnect, soft start), §8.2 Li-ion → 5 V 1.5 A typical application, §10 layout, DRL land pattern | <https://www.ti.com/lit/ds/symlink/tps61023.pdf> (read 2026-11-28) | `TPS61023Boost.pdf` |
| TI-BQ | TI **SLUSCK5A** (rev March 2023), BQ25601: **superseded** by the BQ25895 on 2026-11-27 | <https://www.ti.com/lit/ds/symlink/bq25601.pdf> | `BQ25601Charger.pdf` |
| TI-EVM | TI **SLUUBA2B**, BQ25895EVM-664 user's guide (schematic, BOM: C1 = 1 µF 25 V X7R 0805 on VBUS; boost test measures PMID only) | <https://www.ti.com/lit/ug/sluuba2b/sluuba2b.pdf> | `BQ25895EVM_SLUUBA2B.pdf` (added 2026-11-30) |
| TI-TPD | TI **SLVSBO7O** (rev Aug 2024), TPDxE05U06 | <https://www.ti.com/lit/ds/symlink/tpd4e05u06.pdf> | `TPD4E05U06_TI.pdf` (the older `TPD4E05U06DQARDiode.pdf` is an image-only copy) |
| RT-8059 | Richtek **DS8059-04** (Dec 2011), RT8059 | <https://www.richtek.com/en/product-specifications/rt80/rt8059> · datasheet via LCSC: <https://www.lcsc.com/datasheet/C20542.pdf> | `RT8059Buck.pdf` |
| RT-4812 | Richtek **DS4812-09** (Mar 2022), RT4812: **no longer used** (removed 2026-11-27) | <https://www.richtek.com/en/product-specifications/rt48/rt4812> · via LCSC: <https://www.lcsc.com/datasheet/C250395.pdf> | `RT4812Boost.pdf` |
| WB | Winbond W25Q128JV datasheet **Revision J** (Apr 2024) | via LCSC: <https://www.lcsc.com/datasheet/C97521.pdf> | `W25Q128JVSIQFlashMem.pdf` |
| AW | Awinic AW9364 datasheet **V2.3** (Feb 2018) | <https://datasheet.lcsc.com/datasheet/pdf/8c5ae30172767f1f924421fef9e41c88.pdf?productCode=C401007> | `AW9364DNR_LEDDriver.pdf` |
| ILI | ILITEK **ILI9341 V1.11** datasheet | <https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf> | `ILI9341.pdf` |
| ER | EastRising **ER-TFT028A2-4 Datasheet V1.0** (pin table, §4.4 backlight) | buydisplay.com (the site blocks automated checks; search the part number) | `ER-TFT028A2-4_Datasheet.pdf` |
| USB-C | USB Type-C Cable and Connector Specification **Release 2.5 (March 2026)**, read 2026-11-27: §2.3.4 (current levels, 5 A receptacle), §4.4.2 T4-2/T4-3 (VBUS), §4.6 (power, suspend), §4.8.5 (dead battery), §4.11.1 T4-27/T4-28 (Rp, Rd), §4.11.3.2 T4-35–T4-37 (CC voltages). Includes the R2.4 ECN "Sink CC Pin Voltages" (Nov 2025) | <https://www.usb.org/document-library/usb-type-cr-cable-and-connector-specification-release-24> (the page now serves the R2.5 zip) | `usb-specs/USB Type-C Spec R2.5 - March 2026.pdf`, `usb-specs/USB Type-C R2.4 ECN Sink CC Pin Voltages Revised_11-25.pdf` |
| USB2 | Universal Serial Bus Specification **Revision 2.0** (bundle dated 2025-06-03): §7.2.1 (unit load, 100 mA until configured), §7.2.3 (suspend), §7.2.4.1 (inrush, 10 µF), T7-7; plus the ECNs **Device Capacitance** (C_RPB 1.0–10 µF) and **VBUS Max Limit** (5.5 V) | <https://www.usb.org/document-library/usb-20-specification> | `usb-specs/usb_20.pdf`, `usb-specs/Device Capacitance ECN.pdf`, `usb-specs/USB 2.0 ECN VBUS Max Limit.pdf` |
| HRO | HRO (Korean Hroparts) TYPE-C-31-M-12 drawing (sheet 1 of 1, 2020-12-08): pinout, land pattern, notes 3–6 (current, voltage, cycles, temperature, reflow) | via LCSC C165948 | `HRO_TYPE-C-31-M-12_C165948.pdf` (added 2026-11-30; re-checked pad for pad against the placed J2) |
| TAG | Tag-Connect TC2030-IDC-NL (footprint and pinout) | <https://www.tag-connect.com/product/tc2030-idc-nl> | — |
| RPI-DOC | Raspberry Pi documentation, "Raspberry Pi hardware": "Power supply" (intro: "All models require a 5.1V supply"; "Typical power requirements": Zero 2 W recommended PSU 2 A, typical bare-board active current 350 mA; "Power supply warnings": the 4.63 V under-voltage detection is on all models "except the Zero range"). No input tolerance is given. Note the product brief says "5V DC 2.5A" for the same board. Read 2026-12-13 | <https://www.raspberrypi.com/documentation/computers/raspberry-pi.html> | — |
| RPI-PWR | Pi Zero 2 W power, published bench measurements (read 2026-12-08): CNX Software, idle ≈ 120 mA at 5 V on Pi OS Lite; Jeff Geerling, idle 100 mA, `stress-ng` on four cores 370–460 mA; Tom's Hardware, 280 mA idle / 580 mA under stress (different set-up). Raspberry Pi's product brief gives only "5 V DC 2.5 A" | <https://www.cnx-software.com/2021/12/09/raspberry-pi-zero-2-w-power-consumption/> · <https://www.jeffgeerling.com/blog/2021/disabling-cores-reduce-pi-zero-2-ws-power-consumption-half/> · <https://www.tomshardware.com/uk/reviews/raspberry-pi-zero-2-w-review> | `RPi_Zero2W_product_brief.pdf` |
| ADA-2011 | Adafruit product 2011, LiPo 3.7 V 2000 mAh: 60 × 36 × 7 mm, 34 g, protected, JST PH; charge ≤ 2 A (500 mA best). Page read 2026-12-08: $12.50, in stock | <https://www.adafruit.com/product/2011> | — |
| ADA-328 | Adafruit product 328, LiPo 3.7 V 2500 mAh: **50 × 60 × 7.3 mm**, 50 g, protected (cuts out at ≈ 2.8 V), JST PH; charge ≤ 1200 mA. Page read 2026-12-08: $14.95, in stock | <https://www.adafruit.com/product/328> | — |

The USB section and table numbers above were checked against the downloaded specifications on 2026-11-27 (Type-C R2.5, USB 2.0 + ECNs). Local copies are in `_reference/datasheets/usb-specs/`.
