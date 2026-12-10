# Thermal evaluation: the closed case

**What this is:** an estimate of how hot the inside of the case, the cell, the hot ICs and the display get with **no airflow at all**. It covers each way of using the calculator: alone, with the Pi, and while charging. Written 2026-12-09 from the case model (`enclosure/model/`), the power budget (`h7b0-board/IC_GUIDE.md` "Battery life") and each IC's datasheet figures. **Nothing here is measured** 🔶. It's a lumped hand calculation, good to about ±50 %. The last section says how to measure it.

## Summary

- **The calculator alone is fine sealed.** It gives off 0.4–0.7 W, which warms the inside about 3–6 °C above the room. Vents would change nothing you'd notice.
- **Two cases get hot: a busy Pi, and fast charging while in use.** A Pi with all four cores busy (≈ 3.7 W in the case) or a 1 A charge with the calculator on and the Pi busy (≈ 4.5 W) put the inside **≈ 30–37 °C above the room** once it settles (about an hour). In a 25 °C room that's **55–62 °C**, and **the cell is sitting in it.** A LiPo should not be charged above ≈ 45 °C, and rev 1 has no battery thermometer to stop the charge (REV1_SCOPE decision 2).
- **Vents are not the fix.** A case 18 mm thick with slots moves little air by natural convection. The useful levers are limiting the power (firmware), spreading the heat into the shell (thermal pads) and measuring the cell (the rev 2 NTC, already in the parking lot).
- **Sun and hot cars beat all of this.** A case in direct sun or on a dashboard reaches 50–70 °C with everything off: past the cell's charging limit and near the panel's 70 °C operating limit. Only firmware that checks temperature before charging can protect against that.

## The model

All the heat is made inside the case and leaves through the shell. There are two resistances in series:

| Step | How it's worked out | Value |
|---|---|---|
| **Shell → room** | Case 80.8 × 173.8 mm [cal], ≈ 18.3 mm thick (8.5 back + 8.6–11.0 front, `ti81_case.scad` [photo/guess]). Top face 0.0140 m² and sides 0.0093 m² at h ≈ 5–6 W/m²K natural convection + 5.7 W/m²K radiation (ε 0.9 plastic, 30 °C). The face lying on the desk ≈ 3 W/m²K | **≈ 3.3 °C/W lying on a desk**; ≈ 2.7 °C/W held up in the air; **≈ 10–15 °C/W in a pocket or bag** 🔶 |
| **Board → shell** | Main board ≈ 0.0085 m². To the front: 3.5 mm of air and the rubber keypad (air 7.4 + radiation ≈ 4.6 W/m²K). To the back: 10.5 mm of air, partly cell (2.5 + 4.6). Plus the screw posts and the edges. The 1.5 mm plastic walls add only ≈ 0.2 °C/W | **≈ 3–6 °C/W**; 5 used below 🔶 |
| **Total, inside → room** | The two in series | **≈ 8 °C per watt** (6–10) on a desk |
| **Time to settle** | Heat capacity: cell ≈ 40 J/K, shells ≈ 80, boards ≈ 20, so ≈ 140 J/K × 8 °C/W | **τ ≈ 20 min**: ≈ 63 % of the rise after 20 min, almost all of it after an hour. A Pi busy for a few minutes doesn't reach the table's numbers |

Every watt drawn from the cell (or from USB) ends up as heat inside the case. Only the light leaving the screen escapes, a few mW. The cell lies 0.8 mm under the main board (IC_GUIDE "Choosing the cell"), so **it sits at about the inside temperature.**

## Heat in each scenario, and the inside temperature

Loads come from IC_GUIDE "Battery life" (VBAT 3.8 V). Charging adds the charger's loss (≈ 0.5 W at 1 A, IC_GUIDE §2 "Heat"; ≈ 0.2 W at 0.5 A 🔶) and the cell's own I²R (≈ 0.1 Ω). Rises are steady state, on a desk.

| # | Scenario | Heat in the case | Shell rise | Inside / cell rise | Inside at 25 °C room |
|---|---|---|---|---|---|
| 1 | Calculator on, WFI idle, level 7 | 0.41 W | +1.4 | **+3** | 28 °C |
| 2 | Calculator on, as built, brightest | 0.72 W | +2.4 | **+6** | 31 °C |
| 3 | Charging at 500 mA (the firmware's start value), calculator off | ≈ 0.25 W | +0.8 | +2 | 27 °C |
| 4 | Charging at 1 A, calculator on (brightest) | ≈ 1.3 W | +4.3 | **+11** | 36 °C |
| 5 | Calculator + Pi idle, WiFi on | 1.46 W | +4.8 | **+12** | 37 °C |
| 6 | Calculator + **Pi busy** (four cores), + cell loss 0.13 W | 3.75 W | +12 | **+31** | **56 °C** |
| 7 | **Pi busy + charging at 1 A** (3 A USB-C charger) | ≈ 4.5 W | +15 | **+37** | **62 °C** |

In a pocket or bag the shell-to-room step grows to ≈ 10–15 °C/W, so the inside rise roughly doubles to triples: scenario 5 then reaches ≈ +25 °C, and scenario 6 is well past the cell's limits.

## Each part against its limit

The hottest point of each IC is the inside temperature plus its own rise (power × its θ). Using θ_JA here partly double-counts the board's rise, so these lean high.

| Part | Its own heat | Own rise | Scenario 2 | Scenario 6 | Scenario 7 | Limit | Verdict |
|---|---|---|---|---|---|---|---|
| **Cell** (LiPo) | ≈ 0.1 W at 1 A | ≈ 0 | 31 °C | **56 °C** | **62 °C** | Typically **charge 0–45 °C**, discharge −20–60 °C 🔶 (check the chosen cell's sheet) | ⚠️ **Over the charge limit in 7; at the discharge limit in 6** |
| STM32H743 (LQFP100) | ≈ 0.35 W | +16 (45 °C/W, [ST-DS T228]) | 47 °C | 72 °C | 78 °C | T_J 125 °C at VOS1 / 400 MHz [ST-DS T123] | ✅ |
| BQ25895 charger (U2) | 0.5 W at 1 A | +16 (31.8 °C/W JEDEC) to +24 (0.5 oz inner planes) | — | — | ≈ 86 °C | TREG 120 °C (it cuts the charge current itself) | ✅, self-limiting |
| TPS61023 Pi boost (U8) | ≈ 0.28 W at a busy Pi's 0.5 A | +26 (91 °C/W, TI EVM) to +40 (143 °C/W JEDEC) | — | 82–96 °C | 88–102 °C | T_J 125 °C; shutdown at 150 °C | 🔶 The hottest IC. Fine at a busy Pi, but little margin left for a low cell or a heavier load (IC_GUIDE §4 Gotchas) |
| AW9364 backlight driver | ≤ 0.115 W | +9 | 40 °C | — | — | T_J 125 °C | ✅ |
| RT8059 3.3 V buck | 15–20 mW | +5 | 36 °C | — | — | T_J 125 °C | ✅ |
| **Pi Zero 2 W** (SoC) | ≈ 2.5 W busy | Not published by the maker; a bare board in open air runs tens of degrees above the room when busy 🔶 | — | Likely ≥ 80 °C | — | Throttles its clock at 80 °C (Pi OS default) 🔶 | ⚠️ **Expect throttling when busy for long**; not unsafe, but slower. Its place in the case isn't modelled yet |
| **Display** (ER-TFT028A2-4) | Backlight ≈ Vf × I = 0.2 W at the brightest, spread over the panel | +2–3 | 34 °C | ≈ 59 °C | ≈ 65 °C | **−20 to +70 °C** operating; image sticking sets in after 30 min "when hot" [ER §4.2, §7] | ✅ in a room; 🔶 close in scenario 7, and over the limit in direct sun |

## What to do about it

In order of value:

1. **Firmware temperature guard (rev 1, no hardware change).** The MCU's own sensor (ADC3 input 18, factory calibration TS_CAL1 at 30 °C, 0x1FF1E820, and TS_CAL2, 0x1FF1E840 [ST-DS §3.18, T93]) reads the die, which runs a few to ≈ 15 °C above the board while working. Subtract that offset, measured once on the bench, and you have a rough cell temperature. Rules:
   - ✅ **Charging off at ≥ 45 °C or below 2 °C**, back on at ≤ 40 °C and ≥ 5 °C (cold charging hurts a LiPo too), checked every second by the charger poll through the CHG_CONFIG bit. In the firmware since 2026-12-09 (`App/HW/Power/thermal.c`, TECHNICAL "Charger"), with no offset yet, so it trips early. TS_CAL2's temperature is 110 °C in the datasheet but 130 °C on revision V in ST's HAL; the firmware uses 130, which reads high if the datasheet is right (≈ 4 °C at 45 °C), so it errs early too;
   - later, with the Pi work: **ICHG ≤ 500 mA while the Pi is on** (takes scenario 7 off the table; today ICHG is fixed at 512 mA anyway), and **above ≈ 55 °C, ask the Pi to shut down**.
2. **The rev 2 battery thermometer** (main board parking lot, 2026-12-09): an NTC on the cell, read by the charger's TS pin. The charger then stops the charge on its own, even if the firmware is hung.
3. **Spread the heat into the shell** when the Pi goes in: a soft thermal pad from the Pi's SoC to the back shell, and if U8 runs hot on the bench, one from the board's back under U8. Keep the Pi away from the cell. Where the Pi sits isn't decided yet; it's the biggest unknown in this estimate.
4. **Vents: low priority.** Slots at both ends would make some air flow through by convection. In an 18 mm case that's worth maybe 10–20 % less rise 🔶, and it lets in dust and spills. Consider them only if the bench test shows the guard trips during normal use.

## Measuring it on the real board

Do this with the case closed, a cell fitted, the board on a desk, and a 25 °C room. Log the MCU's temperature once a minute over the console, and tape a thermocouple (or a cheap probe thermometer) to the cell's top face before closing the case.

1. Scenario 2 for 1 hour: expect the cell ≈ 6 °C over the room. This calibrates the whole table: if the cell's rise is 9 °C, multiply every rise by 1.5.
2. Scenario 4 (1 A charge with the calculator on) for 1 hour, after the 1 A charging heat check in IC_GUIDE §2 "Still to verify" 6.
3. With the Pi, once it's in (ROADMAP "Before the Pi goes in"): scenario 6, `stress-ng --cpu 4` for an hour. Log `vcgencmd measure_temp` and `vcgencmd get_throttled` on the Pi, U8's case temperature, and the cell.
4. Note each MCU reading (console `info`, the `temp` line) next to the cell reading: the difference is `THERMAL_DIE_OFFSET_C10` in `thermal_logic.h`. Also read `info` right after power-on in a known room temperature: the die then matches the room within a few degrees, which tells 110 from 130 °C for TS_CAL2.

Write the results into the tables here and drop the 🔶.
