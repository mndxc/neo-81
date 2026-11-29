# PCB Design Notes

**Status: active (2026-11-27)** — being designed together with the display carrier board. Display bus is 8080 16-bit via FMC; pin plan in [hardware/h7b0-board/PIN_PLAN.md](../hardware/h7b0-board/PIN_PLAN.md).

Custom PCB targets the **STM32H743V (LQFP100)** as the main MCU (upgrade from the STM32F429 discovery board used for development). Changed from the STM32H7B0VBT6 on 2026-11-27: the H7B0's 128 KB flash would have forced the ~820 KB firmware to run from external flash. **Prototypes use the H743VGT6** (1 MB, JLCPCB C730183, in stock). The H743VIT6 (2 MB, C114409, pre-order only) is a drop-in upgrade with the same pinout; see [PIN_PLAN.md](../hardware/h7b0-board/PIN_PLAN.md).

---

## Bill of Materials

All ICs verified available on JLCPCB:

| IC | Purpose |
|----|---------|
| STM32H743VGT6 | Main MCU LQFP100: 1 MB internal flash, 1 MB RAM (VIT6 = 2 MB drop-in) |
| W25Q128JVSIQ | 16MB QUADSPI NOR flash: user data only (variables, programs, settings). JLCPCB Basic part C97521 |
| BQ25895RTWR | LiPo charger with power path management (TI): I²C programmable, 5 A charge, **3.1 A 5 V boost on PMID for the Pi Zero 2 W**, built-in ADC, WQFN-24 4×4. JLCPCB C80200, in stock. **Replaced the BQ25601 on 2026-11-27** (which had replaced the out-of-stock RT9471GQW the same day); new pin-out, see BOM_DRAFT correction 8 |
| RT8059 | 3.3V main buck (R_upper = 510 k + 0 Ω link, R_lower = 120 k 1 %, 10 pF feed-forward → 3.15 V; changed 2026-11-28, BOM correction 10) |
| AW9364DNR | Backlight driver: 4 × 20 mA low-side current sinks on the panel's common cathode LEDK; LEDA from SYS (added 2026-11-27; sink, not source: BOM_DRAFT correction 7) |
| AO3401A + 2N7002 | Pi Zero 2 W 5 V high-side switch from PMID, enabled by PB0 (replaced the planned RT4812 boost on 2026-11-27) |
| TPD4E05U06DQAR | USB ESD protection (TI, 4-channel, USON-10 2.5×1.0 mm; TI makes no SOT-563 version) |

> **Prices and stock (2026-11-27):** live JLCPCB/LCSC prices for every chosen part, both boards and the assembly fees are in [hardware/PRICING.md](../hardware/PRICING.md). The RT9471GQW was out of stock, so the charger became the pin-identical BQ25601, and then the BQ25895 for its built-in Pi boost.

> **Parts check (2026-11-27):** the pinouts, footprints and open design items are in [hardware/h7b0-board/PARTS_VERIFICATION.md](../hardware/h7b0-board/PARTS_VERIFICATION.md). The KiCad files live under [hardware/](../hardware/README.md).

---

## Power Architecture

> See also: [docs/POWER_MANAGEMENT.md](POWER_MANAGEMENT.md) — firmware Stop mode sleep/wake sequence (SDRAM self-refresh, PLLSAI restore, RTOS integration) targeting this hardware.

```
USB ──► BQ25895 (SYS rail) ──► RT8059 (buck) ──► 3.3V system rail
         ▲   │   └─ PMID 5 V (USB, or boost on battery) ──► switch ──► Pi Zero 2 W
        BAT ─┘  (BQ25895 power path selects best source automatically)
```

*Charger changed from the BQ25601 to the BQ25895 on 2026-11-27 (BOM_DRAFT correction 8). The authoritative per-IC detail is [IC_GUIDE.md](../hardware/h7b0-board/IC_GUIDE.md); the lines below keep their original wording where it still holds.*

- **Charger SYS rail** is a managed output — not a raw battery passthrough. **With USB connected**, SYS is regulated ≥ VSYS_MIN (3.5 V) from VBUS and the system runs normally even with a fully depleted battery. **On battery alone, SYS ≈ VBAT** (BATFET fully on; BQ25601 §9.3.2, BQ25895 §8.2.2), down to the ~2.2–2.5 V depletion threshold. *Corrected 2026-11-27: this line used to say 3.5 V was guaranteed from any source.*
- **RT8059** bucks the SYS rail down to +3V3 (set to 3.15 V). On battery, SYS ≈ VBAT, so +3V3 stays in regulation down to VBAT ≈ 3.25 V (~0.1 V dropout at 300 mA); the ~3.6 V low-battery threshold stays above that.
- **Low-battery threshold:** set the ADC monitor to flag at ~3.6V (battery terminal, not SYS) to ensure graceful shutdown before SYS hits its 3.5V floor.
- **RT8059 feedback resistors:** R1 = 510 kΩ (+ R24 0 Ω link), R2 = 120 kΩ 1 %, 10 pF across R1 → **3.15 V, 3.007–3.298 V worst case**: the loads allow 3.0 V (STM32 USB) to 3.3 V (panel VCI/VDDI). *History:* 100 k / 22.1 k (out of spec, 3.315 V) → 330 k / 75 k (3.24 V) → 430 k / 100 k (3.18 V) → 510 k / 120 k (2026-11-28, once the RT8059's ±3 % output accuracy was counted). See [BOM_DRAFT.md](../hardware/h7b0-board/BOM_DRAFT.md) corrections 2, 9 and 10.
- **BQ25895 I²C (address 0x6A):** SCL/SDA to STM32 with 10kΩ pull-ups to 3.3V. D+/D− unconnected (500 mA default input limit), ILIM 120 Ω to GND (hardware ceiling; open would mean zero input current), OTG pin on PB7 with a pull-down; firmware raises IINLIM only after reading the USB-C CC advertisement. The default charge current is 2.048 A, and a watchdog timeout restores it, so firmware must set ICHG ≤ 0.5 C and disable or kick the watchdog (see BOM_DRAFT.md block 2). CE tied to GND; INT pin to STM32 GPIO for fault notification.
- **BQ25895 package:** WQFN-24 (RTW) 4×4 with exposed thermal pad — must be soldered to solid GND copper pour. Requires reflow; not hand-solderable.
- **TPD4E05U06DQAR:** placed on the USB lines as close to the connector as possible. USON-10 package. ⚠️ **Under review:** an earlier version of this line said "before the RT9471 D+/D− pins", but the plain RT9471 has no D+/D− pins (only the RT9471D does). The proposal is D+/D− → STM32 PA11/PA12, 5.1 kΩ Rd on CC1/CC2 (currently missing), and the input limit set from CC sensing (now done: BQ25895 with D+/D− unconnected). See [PARTS_VERIFICATION.md](../hardware/h7b0-board/PARTS_VERIFICATION.md#charger-usb-detection-rt9471-vs-rt9471d-evaluated-2026-11-27).
- **Pi Zero 2 W 5 V (rev 1, since 2026-11-27):** the BQ25895's built-in boost (up to 3.1 A on PMID) replaced the planned RT4812. An AO3401A high-side switch on PB0 feeds a copper-only pad row with 5 V, GND and USART2. See BOM_DRAFT.md block 4.

---

## External Flash (W25Q128JV)

Single 16MB device on QUADSPI bank 1, used in **indirect mode only** for user data: variables, programs, settings. The firmware runs from the H743's internal flash, so there's no XIP partition. The old write-freeze problem (stalling a memory-mapped bus mid-erase) no longer applies, because nothing executes from the W25Q.

**Simpler alternative:** only write flash on `2nd+ON` power-off gesture (same pattern as STM32F429 persistent storage). Limits erase/write to once per session; makes the RAM-execution window short and predictable.

Flash wear negligible at this scale — effectively unlimited for calculator use.

---

## VBAT Supply

No coin cell. **VBAT is tied to +3V3** with a 100 nF cap (changed 2026-11-27). The old plan (LiPo → BAT54 → VBAT) would put ~4.0 V on VBAT, which is above its 3.6 V operating limit and at its 4.0 V absolute maximum (DS12110 §3.5.1, Table 21). +3V3 is up whenever a battery is fitted, so the RTC survives soft power-off. It resets if the LiPo is removed or the charger enters ship mode, which is acceptable since no timekeeping feature is planned.

---

## Battery Monitoring

Voltage divider R1=100K / R2=82K 1% into STM32 ADC (PC0) with a 100 nF filter cap; max ADC voltage at 4.2V LiPo = 1.89V (safe for 3.3V VDDA reference). It draws a constant 23 µA.

---

## Full parts list

The complete component-level BOM, with values, datasheet references, JLCPCB part numbers and open decisions, is [hardware/h7b0-board/BOM_DRAFT.md](../hardware/h7b0-board/BOM_DRAFT.md).
