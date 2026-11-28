# Main board routing plan

**Status: stages 0–1 done (2026-11-28); next: stage 2 ★ (power stage).** Placement revised in `place/place_main.py`; layer plan, planes and keypad via keep-outs set by `route/layer_plan.py`; nothing is routed.

This plan can be paused and resumed. Work goes stage by stage; each stage ends with a commit, a DRC run and a status line in the [Progress log](#progress-log). To resume: read this file, the last log entry, and the open items it names, then start the next unchecked stage.

## Board at the start

- 6 copper layers (F.Cu, In1–In4, B.Cu), ENIG, JLCPCB 6-layer rules.
- 137 footprints: 50 keypad pads on F.Cu, about 80 parts on the back (B.Cu); 513 pads, about 120 nets.
- For comparison, the display carrier (2 connectors, 4 passives, ~50 nets) was routed by one ~240-line script (`../display-carrier/route/route_carrier.py`). This board is roughly 5–10× that work.
- **Estimate: 3–6 working sessions**, with the user reviewing the critical stages (marked ★).

## Method

A hybrid:

1. **Hand-scripted** (Python + KiCad API, like `route_carrier.py`; scripts go in `route/`): planes, power stage, USB, crystals, the FMC bus order. Scripts must be re-runnable: each one deletes and re-creates only its own tracks/vias (tag them by net set), so a stage can be redone without touching the others.
2. **Freerouting** for the remaining general signals: export Specctra DSN from KiCad, run Freerouting, import the SES. Lock all hand-routed copper first, so Freerouting can't move it.
3. After each stage: `kicad-cli pcb drc` (all severities, schematic parity) and `kicad-cli pcb render` / SVG layer plots to check visually.

**Before any scripted edit:** make sure KiCad doesn't have the board open with unsaved changes (look for `_autosave-*` or lock files). Never re-run `schgen/mkpcb.py`: it would unplace the parts.

## Stages

| # | Stage | Difficulty | Notes |
|---|---|---|---|
| 0 | **Placement review** | Moderate | Check placement against routing needs, especially around the charger (U2 BQ25895, L1/L2, caps) and the MCU fan-out. Expect some rework of the first-pass placement. Update `place/place_main.py` rather than hand-moving, so it stays reproducible. |
| 1 | **Layer plan** | Easy | Set up the stackup (JLCPCB 6-layer impedance stackup), net classes (power widths, 90 Ω USB pair), and planes: solid GND on the inner layers, power pour(s) for +3V3 / SYS. Decide which inner layers carry signals. |
| 2 ★ | **Power stage**: U2 BQ25895 charger/boost + L1, battery JST, input/PMID/BTST/SYS caps; U3 3V3 buck + L2 | **Hardest** | Follow the datasheet layout guides (`IC_GUIDE.md`): tight input and boost capacitor loops, small switching nodes, thermal vias under U2's pad (they reach F.Cu in the keypad-pad gap x 166.45–172.68), wide BAT / SYS / VBUS / PMID / 5 V paths. Also U7 (AW9364 backlight driver) and the Pi 5 V switch (Q1). User review before moving on. |
| 3 ★ | **USB-C J2** | Moderate–hard | D+/D− as a 90 Ω differential pair with matched lengths, CC lines, ESD parts close to the connector. J2's position is still subject to the deferred case-opening check (CLAUDE.md); route so J2 could move back about 1 mm without a full re-route. |
| 4 | **MCU core**: decoupling, HSE/LSE crystals, SWD (Tag-Connect J1 + debug header pads J6), spare-GPIO header pads J7, reset, BOOT0, LED, test pads | Moderate | Many small local hookups round the LQFP-100. Keep crystal loops short with a GND guard, and no signals under them. |
| 5 | **FMC 16-bit display bus + control lines to J4** | Moderate | About 22 signals from the MCU to the 50-pin FPC. Keep them in order, short and roughly matched. The FFC pin order (pins 12–17 reordered 2026-11-27) was chosen for a crossing-free route; J4 pin n = carrier pin 51 − n. |
| 6 | **QUADSPI to the W25Q128** | Moderate | Six short traces; keep CLK short. |
| 7 | **Keypad matrix** (10 rows × 5 columns on F.Cu, MCU on the back) | Easy–moderate | Regular and repetitive: script it. Traces between the pads under the rubber mat; keep the carbon-pill contact areas clear. |
| 8 | **Everything else** (I²C, charger INT, CC sense, PI_EN, USART2, OTG, etc.) | Moderate | Freerouting, with the hand-routed copper locked. |
| 9 | **Clean-up to DRC 0** | Moderate | DRC 0 at every severity, parity 0, then silkscreen tidy, board name/revision on silk, and JLCPCB DFM. Then the "What's left before ordering" list in `../REV1_SCOPE.md`. |

## Stage 0 findings (2026-11-28)

What changed (all in `place/place_main.py`, re-run on the board; 0 placement problems, parity 0, no courtyard errors):

- **Charger (U2) re-arranged to TI's layout priority list** (BQ25895 SLUSC88C §11.1). The first pass broke rule 1: the three PMID caps sat on the opposite side of U2 from the PMID pin, behind the signal pins, and L1's SYS pad could only reach the SYS pins by crossing the SW run. Now U2 is at 180° (centre x 170.7, still in the keypad-pad gap for its thermal vias): PMID cap C19 sits right over pin 23 with C30/C31 stacked up the gap toward Q1; BTST cap C21 over pin 21; REGN cap C20 above it; L1 (270°) to the left with its SW pad 3 mm from pins 19/20 and its SYS pad level with pins 15/16; SYS caps C22/C23 and BAT cap C24 between L1 and the SYS/BAT pins; ILIM R4 right under pin 10; VBUS cap C18 at pin 1; the INT/OTG/TS/STAT parts in a block to the right.
- **Battery connector J3 moved next to the charger** (x 121.9 → 158.65): the BAT run drops from ~48 mm to ~12 mm. J3's GND pin lies between its VBAT pin and the charger, so BAT reaches pin 1 on an inner layer or under pin 2. The cell lead must reach x ≈ 94; check when choosing the cell (with the pin 1 = cell + check).
- **3V3 buck (U3) turned 180°.** Before, its LX pin faced away from L2, so the SW node would have crossed the IC. Now LX faces L2 (1.8 mm), C32 sits right under VIN, and the FB divider is above the FB pin, away from LX (RT8059 "Layout Considerations").

Checked and left as is:

- **Long low-speed runs from the top-left MCU to the bottom-edge parts** (I²C, CHG_INT, OTG ≈ 100 mm; USB D± ≈ 95 mm MCU → U6; PI_EN, USART2 ≈ 70–80 mm). The battery recess in the middle forces the MCU to the top band and the USB/charger to the bottom band. All are slow; USB full speed (12 Mbit/s) is fine over 95 mm as a 90 Ω pair over a solid GND plane.
- U7 (AW9364) is a linear current sink, not a switcher, so C37 3 mm away is fine.
- U1 still sits ~2.5 mm into the FFC corridor (flagged in the first pass).

**Routing rule from this review: every via is a through via, and through vias reach F.Cu, where the keypad pads are.** Vias may only go in the gaps between keypad pads: ~3.3–4 mm between pad rows, the column gaps (e.g. x 166.45–172.68 in the bottom rows), the strip below the bottom row (y > 156.5) and the edge strips. Stage 1 should draw these as via keep-outs (rule areas on F.Cu pads' footprints) so DRC and Freerouting enforce it.

## Stage 1 layer plan (2026-11-28)

Set by `route/layer_plan.py` (re-runnable; it owns the zones named `PLANE_*` and `KP_NOVIA_*`). The script can't fill zones (KiCad 10.0.8's `ZONE_FILLER` segfaults from standalone Python), so after any run: `kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb`.

**Stackup: JLCPCB JLC06161H-3313** (jlcpcb.com/impedance, read 2026-11-28; order it by that name). Outer copper 1 oz (0.035 mm), inner 0.5 oz (0.0152 mm, JLCPCB's default), ENIG. KiCad sums it to 1.558 mm including mask; JLCPCB sells it as 1.6 mm (±10 %).

| Layer | Use | Gap to next layer |
|---|---|---|
| F.Cu | keypad pads; keypad matrix traces (stage 7) | 3313 prepreg 0.0994 mm, Dk 4.1 |
| In1.Cu | **GND, solid** (reference for F.Cu) | core 0.55 mm, Dk 4.6 |
| In2.Cu | signals, run mostly horizontal | 2116 prepreg 0.1088 mm, Dk 4.16 |
| In3.Cu | signals, run mostly vertical; **+3V3 pour** over the whole board (priority 0) | core 0.55 mm, Dk 4.6 |
| In4.Cu | **GND, solid** (reference for B.Cu: USB pair, parts) | 3313 prepreg 0.0994 mm, Dk 4.1 |
| B.Cu | all parts except the keypad pads; short signals | — |

- In2 and In3 are only 0.11 mm apart, so their traces should cross rather than run on top of each other.
- Local SYS / VBAT / PMID / VBUS pours (stage 2) go on In3 or B.Cu at priority > 0, cut out of the +3V3 pour.
- Each outer layer has a solid GND 0.1 mm below it. Keep In1 and In4 unbroken: no signal tracks on them.
- **Net classes** (in `h7b0-board.kicad_pro`; set by schgen, checked here): Default 0.2 mm / 0.15 clearance, via 0.6/0.3. Power (GND, +3V3, SYS, SW_3V3) 0.5 mm, via 0.8/0.4. HighCurrent (VBUS, PMID, +5V, VBAT, SW_CHG) 1.0 mm, via 0.8/0.4. Stage 2 sets the final widths against the currents in `IC_GUIDE.md`. **USB** (USB_D+/USB_D−, which KiCad treats as a diff pair): 0.15 mm width, 0.16 mm gap. That is ≈ 89 Ω on B.Cu over In4 by the IPC-2141 formulas (Z0 ≈ 50 Ω), before solder mask, which lowers it by a few ohms. **Check it with JLCPCB's impedance calculator for JLC06161H-3313 at the start of stage 3.** USB full speed tolerates 90 Ω ± 15 %, so the board doesn't need ordered impedance control.
- **Via keep-outs over the keypad pads:** 50 F.Cu rule areas `KP_NOVIA_<SW ref>`, each the convex hull of the key's two pads plus 0.15 mm. They forbid vias only (tracks, pads and fills allowed). Checked on a scratch copy: a via at SW41's centre is flagged; vias in a row gap (127.5, 97.2) and in the bottom strip (169.6, 157.5) pass. The space left between the keep-outs is ≈ 3.05 mm between rows, ≈ 5.9 mm between columns (U2's thermal-via gap x 166.6–172.5 included).

## Risks

- **Placement may need changes.** Routing often shows that the first-pass placement needs reworking.
- **No signal-integrity or thermal simulation.** Impedance and loop quality follow datasheet rules and JLCPCB's stackup calculator, not modelling.
- **Visual checks are indirect:** done through DRC output and rendered images, so the ★ stages need a human look in KiCad.

## Suggested first session

Stages 0–2: placement review, layer plan, and the power stage, then a user review before committing to the rest.

## Progress log

Add one line per session: date, stages done, DRC result, open questions, and where to pick up.

- 2026-11-28: plan written. Nothing routed. Next: stage 0.
- 2026-11-28: **stage 0 done.** Charger, J3 and 3V3 buck re-placed (see Stage 0 findings). DRC: 0 placement/courtyard errors, parity 0; 369 unconnected (nothing routed), 114 silkscreen warnings (stage 9). Next: stage 1 (layer plan), including via keep-outs over the keypad pads.
- 2026-11-28: **bring-up test pads added** (BOM_DRAFT block 11): TP6–TP34 and the unfitted header pads J6 (SWD + USART1) and J7 (spare GPIO), placed in `place/place_main.py` next to the parts their nets touch. Each needs a short stub: route them with their nets' stages (charger pads in 2, CC in 3, MCU/J6/J7 in 4, QSPI in 6, the rest in 8). DRC: 0 placement problems, parity 0; 424 unconnected; 128 silkscreen warnings. Next: stage 1.
- 2026-11-28: **board centred on the A4 sheet**: every item moved by (+62.5, −65.0) mm, so the board now spans x 112.4–184.9, y 47.7–162.8 (it used to run off the bottom of the page). `place/place_main.py` keeps its neo81-v1-frame numbers and adds `OX, OY`; a re-run gives the same footprint positions. Coordinates in this file are now sheet coordinates. DRC unchanged (0 placement problems, parity 0, 424 unconnected, 128 silkscreen). Next: stage 1.
- 2026-11-28: **stage 1 done** (`route/layer_plan.py`, see Stage 1 layer plan): JLC06161H-3313 stackup in the board file, GND planes on In1/In4, +3V3 pour on In3, 50 keypad via keep-outs (checked with test vias), USB class 0.15/0.16 mm. DRC: 0 errors, parity 0; 418 unconnected (the planes reach the through-hole pads); 128 silkscreen warnings (stage 9); 2 isolated-copper warnings on the +3V3 pour, which has no vias yet (they go away in stages 2/4). Next: stage 2 ★ (power stage). Check the USB width with JLCPCB's calculator at the start of stage 3.
