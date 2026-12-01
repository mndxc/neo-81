# Main board routing plan

**Status: stages 0–9 done 2026-12-01: DRC 0 at every severity, unconnected 0, parity 0; silkscreen tidied, board name on B.Silkscreen. Left before ordering: the user's look at the charger control lines in KiCad, then REV1_SCOPE "What's left before ordering" (Gerbers, JLCPCB online DFM, BOM/placement). Stage 2 ★ reviewed by the user 2026-11-28; stage 3 ★ (USB-C) reviewed 2026-11-30; stage 4 (MCU core) 2026-11-30; stage 5 (FMC) 2026-11-30, its U1 side **re-routed together with stage 8 on 2026-12-01** (escalation 5); stage 6 (QUADSPI, `route/route_qspi.py`), stage 7 (keypad matrix, `route/route_keypad.py`) and stage 8 (Freerouting via `route/route_rest_fr.py`, then `route/route_rest_grid.py`) 2026-12-01; 8 J7 spare GPIOs left unconnected (escalation 3).** Placement in `place/place_main.py` (moves since stage 5 in `place/place_stage8.py`); layer plan in `route/layer_plan.py`; power stage in `route/route_power.py`; USB in `route/route_usb.py`; crystals in `route/route_crystals.py`; MCU core in `route/route_mcu_core.py`; FMC J4 end in `route/route_fmc.py`; keypad and QSPI by the grid router `route/gridroute.py`; FMC U1 side + stage 8 in `route/route_rest_fr.py` (SES files `route/rest_*.ses`) and `route/route_rest_grid.py`; post-import checks in `route/check_routed.py`. (`route/route_fmc_fr.py` is superseded: its ownership file is empty since the FMC re-route.)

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
| 3 ★ | **USB-C J2** | Moderate–hard | D+/D− as a 90 Ω differential pair with matched lengths, CC lines, ESD parts close to the connector. J2's position is still subject to the deferred case-opening check (CLAUDE.md); route so J2 could move back about 1 mm without a full re-route. **Prerequisites done 2026-11-29** (`IC_GUIDE.md` §7 Gotchas): U6 re-assigned to J2's pin order (pin 5 CC2, 4 D+, 2 D−, 1 CC1), its NC pins on the channel nets for flow-through, R16/R17 and TP21/TP22 swapped. §7 lists the stage 3 rules. **Open (found 2026-11-29): the D± pins (U1 70/71) can't escape on B.Cu** because C8 (VCAP) and its track sit in front of them; plan a via pair at the pins and ≈ 15 mm on In2 at 0.12/0.20 mm, or move C8 (IC_GUIDE §10 Still to verify 7). Length limit ≤ 1 ns connector → MCU ≈ 175 mm [USB2 §7.1.16]. **Done 2026-11-30** (`route/route_usb.py`, see Stage 3 below): C8 turned 180°, via pair at the pins, In2 down the left-edge strip, B.Cu the rest; ≈ 117 mm. |
| 4 | **MCU core**: decoupling, HSE/LSE crystals, SWD (debug header pads J6; Tag-Connect J1 removed 2026-11-30), spare-GPIO header pads J7, reset, BOOT0, LED, test pads | Moderate | Many small local hookups round the LQFP-100. Keep crystal loops short with a GND guard, and no signals under them. **Done 2026-11-30** (crystals 2026-11-28 by `route/route_crystals.py`, the rest by `route/route_mcu_core.py`; see Stage 4 below). There is no MCU LED on this board (D1 is the charger's STAT LED, stage 2). **J7 moved to stage 8**: its 14 spare-GPIO lines are plain point-to-point runs from all four sides of U1, a Freerouting job, not core hookups. |
| 5 | **FMC 16-bit display bus + control lines to J4** | Moderate | About 22 signals from the MCU to the 50-pin FPC. Keep them in order and short; length matching isn't needed (≈ 0.15 ns skew vs ≥ 13 ns margins), but keep WRX spaced from its neighbours over solid GND, because a double edge on WRX writes an extra pixel (IC_GUIDE §8 Gotchas). **WRX goes through R28/JP2** (placed 2026-11-29 by `place/place_wrx.py` at (133.5, 52.6)/(133.5, 50.6), B.Cu, right of the top-left screw): U1 pin 86 → pad 1 of both (net FMC_NWE), pad 2 of both → J4 36 (net WRX). The FFC pin order (pins 12–17 reordered 2026-11-27) was chosen for a crossing-free route; J4 pin n = carrier pin 51 − n. **Done 2026-11-30**: J4 end by `route/route_fmc.py`, U1 side by Freerouting through `route/route_fmc_fr.py` (see Stage 5 below). The order is crossing-free only for DB15–DB0: the control lines (RDX, WRX, DCX, CSX, TE, RESX) come out of U1 in a different order from J4's and must change layer. |
| 6 | **QUADSPI to the W25Q128** | Moderate | Six short traces; keep CLK short. |
| 7 | **Keypad matrix** (10 rows × 5 columns on F.Cu, MCU on the back) | Easy–moderate | Regular and repetitive: script it. Traces between the pads under the rubber mat; keep the carbon-pill contact areas clear. |
| 8 | **Everything else** (I²C, charger INT, CC sense, PI_EN, USART2, OTG, VBAT_SENSE, the J7 spare-GPIO lines (moved from stage 4), etc.) | Moderate | Freerouting, with the hand-routed copper locked. |
| 9 | **Clean-up to DRC 0** | Moderate | DRC 0 at every severity, parity 0, then silkscreen tidy, board name/revision on silk, and JLCPCB DFM. Then the "What's left before ordering" list in `../REV1_SCOPE.md`. |

## Stage 0 findings (2026-11-28)

What changed (all in `place/place_main.py`, re-run on the board; 0 placement problems, parity 0, no courtyard errors):

- **Charger (U2) re-arranged to TI's layout priority list** (BQ25895 SLUSC88C §11.1). The first pass broke rule 1: the three PMID caps sat on the opposite side of U2 from the PMID pin, behind the signal pins, and L1's SYS pad could only reach the SYS pins by crossing the SW run. Now U2 is at 180° (centre x 170.7, still in the keypad-pad gap for its thermal vias): PMID cap C19 sits right over pin 23 with C30/C31 stacked up the gap toward Q1; BTST cap C21 over pin 21; REGN cap C20 above it; L1 (270°) to the left with its SW pad 3 mm from pins 19/20 and its SYS pad level with pins 15/16; SYS caps C22/C23 and BAT cap C24 between L1 and the SYS/BAT pins; ILIM R4 right under pin 10; VBUS cap C18 at pin 1; the INT/OTG/TS/STAT parts in a block to the right.
- **Battery connector J3 moved next to the charger** (x 121.9 → 158.65): the BAT run drops from ~48 mm to ~12 mm. J3's GND pin lies between its VBAT pin and the charger, so BAT reaches pin 1 on an inner layer or under pin 2. The cell lead must reach x ≈ 94; check when choosing the cell (with the pin 1 = cell + check).
- **3V3 buck (U3) turned 180°.** Before, its LX pin faced away from L2, so the SW node would have crossed the IC. Now LX faces L2 (1.8 mm), C32 sits right under VIN, and the FB divider is above the FB pin, away from LX (RT8059 "Layout Considerations").

Checked and left as is:

- **Long low-speed runs from the top-left MCU to the bottom-edge parts** (I²C, CHG_INT, OTG ≈ 100 mm; USB D± ≈ 95 mm MCU → U6 in a straight line, 100–120 mm routed; PI_EN, USART2 ≈ 70–80 mm). The battery recess in the middle forces the MCU to the top band and the USB/charger to the bottom band. All are slow; USB full speed (12 Mbit/s) is fine over 95 mm as a 90 Ω pair over a solid GND plane.
- U7 (AW9364) is a linear current sink, not a switcher, so C37 3 mm away is fine.
- U1 still sits ~2.5 mm into the FFC corridor (flagged in the first pass).
- **U5 (SOIC-8, 2.16 mm max) now sits fully inside the FFC corridor** (moved 2026-11-28 to get the QSPI traces short; see Progress log). Open: confirm the FFC can ride over it (cable routing/orientation to be re-checked by the user). Fallback with no re-placement: W25Q128JVPIQ WSON-8 6×5 (0.8 mm, JLCPCB C190862, **Extended**, $3.24 at qty 1, 8,979 in stock on 2026-11-28) fits the same spot.

### Decision: U1 stays top-left (2026-11-28)

Reviewed because the MCU's fan-out looked hard. **Kept at its current position and rotation**; the reasons and the way back are recorded here in case routing (stages 4–5) proves it wrong.

- **Height:** the board back → case is 10.5 mm (`../enclosure/CASE_MEASUREMENTS.md`, "Depth under the main board"). Over the 8 mm cell only ~1.7 mm is left, so the LQFP (1.6 mm) can't sit over the cell. **Board zoning (user):** the lower section is the cell's, except the USB and power parts in the bottom band; most other parts go from J4 up.
- **Other pocket:** mirroring U1 into the top-right pocket shortens the FMC runs by only ~7 % (Manhattan estimate 1181 → 1102 mm) while doubling the crystal/J1/J6/J7 runs, and needs the buck moved and the frozen SYS trunk redone. Not worth it.
- **Rotation:** the current one is the only one of the four that keeps the crystal side off the carrier strip and points DB4–DB12 at J4.
- **What makes routing hard is not the position:** (1) ~20 signals leave the edge-facing side (pins 51–75) through a 4–6 mm strip that J1 also uses; (2) the FMC bus comes out of three sides (fixed by the STM32's AF map); (3) through vias must stay in the keypad gaps everywhere on the board.
- **Mitigations to try first (stage 4/5):** count the via sites in the keypad gaps round U1 against the ~60 signals that need one; move KeyCol3–5 / KeyRow8–10 (plain GPIO) off pins 51–75 in PIN_PLAN; consider dropping J1 (J6 already carries SWD). **Checked 2026-11-30, see "U1 fan-out check" below: capacity is ample; the tight spot is the SW21 corner, and dropping J1 clears it. J1 removed the same day.**

### U1 fan-out check (2026-11-30)

Two read-only scripts (they load the board and never save it; run with KiCad's Python from `h7b0-board/`):

- `route/check_fanout.py`: **capacity.** Classes every U1 pin from the netlist, then marks where a default via (0.6/0.3) may legally go round U1: inside the edge clearance, outside the `KP_NOVIA_*` areas and key mask openings (+0.25 mm), clear of all pads, tracks, vias and NPTH holes, outside other parts' courtyards (U1's own body allowed), outside the crystal box. Packs sites at 0.75 mm (via-to-via minimum) and 1.1 mm (one 0.2 mm track between vias) and matches pins to sites within 6 mm.
- `route/check_fanout_route.py`: **escape routing.** A grid router (0.05 mm, 8 directions) draws a 0.2 mm B.Cu track from each pin to a via of its own, with 0.15 mm clearance to the board's copper and to everything it drew before; via-to-via pitch 1.1 mm by default (`--pitch=`); nothing crosses the crystal box. Hardest pins first; failed pins go to the front and the set is re-routed, 12 rounds. `--svg out.svg` draws the result. Both scripts take what-ifs: `--drop-pins=54`, `--drop-fp=J1`, `--real-keys` (ignore the KP_NOVIA hulls and keep only the DRC limits they stand in for).

**Demand: 90 vias** (78 signal + 12 power pins). No via: VDDA (20/21) and CC1/CC2_ADC (32/33) are local B.Cu stubs; the four crystal pins are routed; PC13 is NC. VCAP 48/73 count once. Per side: pins 1–25: 18, 26–50: 23, 51–75: 24, 76–100: 25.

**Capacity is not the problem:** 537 legal sites at 1.1 mm pitch in the area round U1 (x 112–146.5, y 47.5–86), 156 of them under U1's body. The pins 51–75 side has the fewest (84) and still matches all its pins.

**Escape routing (the real test):**

| Scenario | Result |
|---|---|
| Board as is, 1.1 mm via pitch | **89/90** (best of 12 rounds). The failing pin is always one of 52–62 (KeyCol4/5, PB15, DB13–15, DCX, BL_EN, RESX, DB0/1); 257 spare sites remain, 31 under U1 |
| Board as is, 0.75 mm via pitch | 90/90 |
| `--real-keys` (KP_NOVIA reshaped to the true limits) | 89/90: the freed key corners mostly overlap U1's pads and caps. Not worth reshaping |
| PB15 (pin 54, a J7-only spare) left unconnected | 89/89 |
| **J1 (Tag-Connect) removed** | **90/90 at 1.1 mm**; pins 52–62 never fail, even in the first round |
| Both | 89/89 |

**Why that corner:** SW21's no-via box (x 116.5–124.6, y 68.8–75.7) covers U1's lower-left corner on **both** sides of the pads, so about 17 pins (51–58 on the left, 37–47 along the bottom) can't put a via next to themselves and all squeeze past the box's edges. J1's courtyard (x 113.6–117.6, y 66–73) closes the way out along the left edge. SW22 does the same at the lower right (pins 18–34), but there the router always found room.

**Reading it:** a greedy router failing one pin doesn't prove the corner is impossible (it closes at 0.75 mm pitch, and a hand route might do better), but closing it needs vias packed shoulder to shoulder, and the In2/In3 tracks leaving those vias need channels too. **Recommendation: drop J1** (the plan's third mitigation; J6 already carries SWD, SWO, NRST and USART1). Moving KeyCol3–5 / KeyRow8–10 off pins 51–75 wasn't modelled as a pin swap: whatever pin takes their place still needs a via, unless it's a J7 spare that becomes NC (the PB15 row shows that helps less than dropping J1). **Decided 2026-11-30 (user): J1 removed** (`schgen/drop_j1.py` + KiCad Python, see Progress log). The `--drop-fp=J1` rows are now the board as is.

**Way back (if routing stalls):** move U1 to the **top middle**, just above J4, in the FFC corridor. The 10.5 mm depth means the FFC can arch over a 1.6 mm LQFP if the cable has the slack (the same open check as U5). That makes the FMC runs ~10 mm and roughly halves the USB/charger runs. Cost: re-place U1's support parts, U5 and the crystals, check the cable path, and redo any routing done after this point. Undo to the commit that records this decision and start from `place/place_main.py`.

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
- Local power pours (stage 2) sit at priority > 0: on B.Cu round the parts, VBUS on In2, VBAT on In2 + In3 (cut out of the +3V3 pour), and the SYS trunk is an In3 track (3.4 mm from the charger to U8's tap at y 98.3, 2.0 mm above it).
- Each outer layer has a solid GND 0.1 mm below it. Keep In1 and In4 unbroken: no signal tracks on them.
- **Net classes** (in `h7b0-board.kicad_pro`; set by schgen, checked here): Default 0.2 mm / 0.15 clearance, via 0.6/0.3. Power (GND, +3V3, SYS, SW_3V3) 0.5 mm, via 0.8/0.4. HighCurrent (VBUS, PMID, +5V, VBAT, SW_CHG) 1.0 mm, via 0.8/0.4. Stage 2 sets the final widths against the currents in `IC_GUIDE.md`. **USB** (USB_D+/USB_D−, which KiCad treats as a diff pair): 0.15 mm width, 0.16 mm gap. **Checked 2026-11-29 with a field solver** (`route/usb_impedance.py`): **96.5 Ω bare, ≈ 91–94 Ω with solder mask** on B.Cu over In4 (the IPC-2141 estimate of ≈ 89 Ω written here before was ≈ 7 Ω low). On **In2** this width gives only 83 Ω, so any In2 stretch uses **0.12 mm / 0.20 mm gap (≈ 95 Ω)**; stage 3 used **0.127 / 0.193 mm (93.4 Ω, same solver)**, because 0.127 mm is the board's minimum track width. USB full speed tolerates 90 Ω ± 15 %, so the board doesn't need ordered impedance control; JLCPCB's calculator is an optional cross-check at ordering.
- **Via keep-outs over the keypad pads:** 50 F.Cu rule areas `KP_NOVIA_<SW ref>`, each the convex hull of the key's two pads plus 0.15 mm. They forbid vias only (tracks, pads and fills allowed). Checked on a scratch copy: a via at SW41's centre is flagged; vias in a row gap (127.5, 97.2) and in the bottom strip (169.6, 157.5) pass. The space left between the keep-outs is ≈ 3.05 mm between rows, ≈ 5.9 mm between columns (U2's thermal-via gap x 166.6–172.5 included).

## Stage 2: power stage (2026-11-28)

Drawn by `route/route_power.py`, **frozen 2026-11-28: don't re-run it.** Its copper used to be one 149-item KiCad group (`ROUTE_STAGE2`) so a re-run could replace it; the group was dissolved after the review because it got in the way of hand edits, so a re-run would now draw a second copy. Stage 2 changes from here on are made by hand or with one-off scripts. Its zones are still named `PWR_*`. Every via was checked against the keypad mask openings (below) before saving. After a run: `kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb`. All vias it places are marked "free", or KiCad re-assigns zone-only vias to GND when it refills the planes.

**Placement changes** (in `place/place_main.py`): the Pi switch block was re-arranged so PMID, the gate and +5V don't cross (Q1 S on the PMID strip, R12/C33 under Q1 between S and G, R13 and Q2 to the right, Q1 D up to +5V); U7 and C37 turned 180° so U7's LEDK pins face J4 48/49; TP1, TP2, TP16, TP19, TP20, TP29 moved next to their copper (TP2 clear of the bottom notch at x 167.7). 0 placement problems.

| Net | Route |
|---|---|
| SW_CHG | B.Cu pour of L1 pad 1 + pins 19/20 + C21 + TP10 only (≈ 6 × 1.5 mm) |
| BTST, REGN | Pin 21 straight into C21. Pin 22 up past C21 to C20 and TP8, stepping right to x 171.1 to clear C20's GND pad. REGN → R2 (TS divider) is left for stage 8 |
| PMID | B.Cu pour: pin 23, the C19/C30/C31 column, a 1.45 mm strip under C31 to TP7 and Q1 S; 0.4 mm on to R12/C33 . **Changed 2026-11-28:** C31, the arm to Q1 and the 0.4 mm run to R12/C33 removed (`route/pi_boost.py`) |
| VBUS | J2 pads → 2 + 3 vias (0.8/0.4) → **In2 pour**, 3.4–4.8 mm wide → 3 vias → B.Cu pour at C18 pad 1 → pin 1. TP6 has its own via |
| VBAT | J3 pin 1 → B.Cu pour → 3 vias → **In2 and In3 pours in parallel** (4.5 × 13 mm) → 3 vias → B.Cu pour at C24 → a neck past C22 to pins 13/14. TP2 by the vias |
| SYS | B.Cu pour: L1 pad 2, pins 15/16, C22 (C23 sits on the In3 trunk above L1 through its own via, 2026-12-01); 2 vias → **In3 trunk** up the column gap (3.4 mm at x 166.7 up to y 98.3, widened 2026-11-29 for the Pi; then 2.0 mm at x 166.0) → via at U7/J4 (B.Cu to U7 pin 3, C37, J4 46/47) → vias at the buck (pour round C32, C26, U3 VIN, TP1). U3 EN reaches SYS through its own via (no room round U3 on B.Cu) |
| +3V3 (buck) | U3 LX → L2 (0.6 mm); GND pin 2 → C32 under the body; B.Cu pour round L2 pad 2, C27, C28, TP5 with 3 vias to the In3 plane. FB divider above FB, away from LX |
| +5V | Q1 D → a 4.6 × 3.8 mm B.Cu pour (drain heat-sinking, IC_GUIDE §4) → 1.0 mm B.Cu along y 139.6 and up the right edge (x 183.75) to J5 pins 2 and 1; TP16 on it . **Replaced 2026-11-28:** Q1 and its pour are gone; +5V now runs from U8 (the TPS61023 boost) down the edge to J5 (`route/pi_boost.py`) |
| LEDK, U7 | U7 LEDK pins joined → J4 48/49, TP29; SYS → pin 3 and C37; EP → GND via; BL_EN → TP30 (MCU run in stage 8) |
| GND | Local B.Cu pours at the PMID caps, the SYS/BAT caps and the buck, with vias to In1/In4; J3 pin 2 (battery −) has 3 vias; U2's PGND pins and pin 9 join the exposed pad (its thermal vias reach the planes) |

**Result:** DRC 0 errors, parity 0; every stage-2 power net is connected. 331 unconnected items are other stages' nets (the planes don't reach a pad until it has a via) plus REGN → R2 and VBAT → R20 (stage 8). 139 silkscreen warnings (stage 9; 128 before).

**For review (★):**

1. **VBUS and VBAT run on inner layers**, which are 0.5 oz (0.0152 mm) on JLC06161H-3313. IC_GUIDE §10 asked for VBUS "on one outer layer"; that wasn't possible: the SW node, L1 and J3 sit between J2 and U2 on B.Cu, and the keypad keep-outs leave few via spots.
2. **Charger loop areas** follow TI's order (PMID caps first, SW small, SYS caps beside L1's SYS pad), but the SYS/BAT/PMID cap grounds reach PGND through vias and the In4 plane rather than on B.Cu.
3. **SYS** reaches the In3 trunk through 2 vias; the trunk splits the In3 +3V3 pour on the right, which stays joined above y 72.
4. The Pi block was re-placed (above); check it in KiCad.

**Measured (2026-11-28 re-check).** Copper resistance from the filled zones, tracks and vias (all six layers, 0.05–0.1 mm grid solve; ρ 1.75 × 10⁻⁸ Ω·m, via plating assumed 20 µm). It replaced the first estimates and led to three changes, all now in `route_power.py`:

| Path | Measured | At worst-case current | Verdict |
|---|---|---|---|
| VBUS J2 → U2 pin 1 | 13.5 mΩ (first estimate 8) | 41 mV, 0.12 W at 3 A | Fine on 0.5 oz. The via nearest U2 carries ≈ 58 % (1.7 A at 3 A); its barrel loss is a few mW, and more vias or 1 oz inner copper (8.3 mΩ) don't change the share. No change |
| VBAT J3 → U2 pins 13/14 | 4.3 mΩ | 14 mV, 47 mW at 3.3 A (boost) | Fine |
| PMID caps GND → PGND | 1.05 mΩ, 3 vias share evenly | — | Fine: In4 is 0.099 mm under B.Cu, so the return runs directly under the forward copper (smaller loop than a B.Cu path round the chip) |
| SYS/BAT caps GND → PGND | 1.8 mΩ | — | Fine |
| **J3 pin 2 (battery −) → PGND** | was **one via** for all battery current | 3.3 A | **Changed:** 3 vias (1.28 / 1.16 / 0.86 A share at 3.3 A), 1.64 mΩ. Heat was never the issue; a single via was a single point of failure |
| **SYS U2 → U3 VIN** | was 77 mΩ at 1.2 mm (≈ 80 mm of 0.5 oz) | ≈ 25 mV at 0.3 A (low battery, buck near dropout) | **Changed:** trunk 2.0 mm (moved to x 167.4 to clear C20's GND via), now **47 mΩ**; ≈ 34 mΩ since the 2026-11-29 widening (below). The 2 SYS vias carry 0.29 / 0.25 A of 0.5 A: fine |
| +3V3 L2 → either side of the trunk | 3.8–3.9 mΩ | 1 mV at 0.25 A | Fine (one island) |
| PMID U2 → Q1 S / +5V Q1 D → J5 / J5 GND → PGND | 5.5 / 11.6 / 1.6 mΩ | 11 / 23 / 3 mV at 2 A | Fine; Q1's own 47–60 mΩ dominates  (superseded 2026-11-28: no Q1) |
| **Q1 drain copper** | was only the 1 mm track | 0.24 W at 2 A | **Changed:** 4.6 × 3.8 mm +5V pour (16.9 mm² filled). At the Pi's normal ≤ 1 A, ≈ 0.06 W  (superseded 2026-11-28: no Q1) |

**Rules for later stages (from the re-check):**

- **Vias stay outside the key contact areas** (h7b0-board.kicad_dru, DRC-enforced): each SW footprint's F.Mask opening is a 6.4 mm bare-ENIG circle where the carbon pill presses. Every via is a through via with copper on F.Cu, covered only by tenting, so a via keeps ≥ 0.25 mm of mask web outside the opening, and a power-net via (VBUS, VBAT, SYS, PMID, +5V) ≥ 0.5 mm. The rule uses `physical_clearance` because the keypad pads carry a local 0.1 mm clearance, which overrides custom `clearance` rules. The stage 1 keep-outs (pad hull + 0.15 mm) are only a first filter.

- **Keep In4 solid under the charger** (x 160–180, y 140–158): no tracks, and no rows of other-net vias between the PMID cap vias (x 175.1) and U2's thermal vias. The cap returns depend on it.
- **In2 traces reference In3 first** (0.109 mm away; In1 is 0.55 mm). An In2 trace crossing the SYS trunk between y 72 and y 150 crosses a gap in its reference. Slow nets (I²C, UART, PI_EN, BL_EN, CHG_INT, OTG) may; FMC, QUADSPI, SWD and USB must not (they all sit left of the trunk anyway).
- **U2's control pins can't head north on In2**: the VBUS strip (y 145–149.8, x 152–179) and the VBAT block cover it. Escape them on B.Cu to vias east or south of U2 (free spots at x 173–184, y 150.5–156), then In3, or In2 east of x 179.3.

**Not routing, for the bench:** U2 loses ≈ 0.5 W charging at 1 A or boosting 1 A, and the 0.5 oz planes spread heat poorly. TS is a fixed 68 k / 100 k divider, so nothing senses the cell's temperature: measure near the cell while charging and lower TREG in firmware if needed. U2's nine 0.2 mm thermal vias are in the pad: confirm JLCPCB fills and caps them on the order (believed free on 6-layer boards).

## Stage 3: USB-C (2026-11-30)

Drawn by `route/route_usb.py` (re-runnable: it deletes every track and via on USB_D±, the CC1/CC2 tracks in the J2/U6 box, the GND/VCAP copper in its small `OWN_BOXES`, and the `USB_IN3_KEEPOUT` rule area, then redraws them; no groups). The J2 → U6 shapes are drawn relative to J2's pads, so if the case-opening check moves J2, re-run the script (stage 2's VBUS stubs at J2 are hand-edited).

**The D± escape (the open problem from 2026-11-29): C8 turned 180° in place, not moved.** C8's VCAP pad now faces pin 73 (a 0.3 mm stub along y 61.0), so nothing crosses the D± exits. D+ (pin 71) and D− (pin 70) each go 1–1.4 mm on B.Cu to a via pair at the pin tips, (117.45, 62.0) and (117.45, 62.8), between C8 and the pins (inside the via band between SW11's and SW21's no-via areas). C8's GND pad has its own via at (117.45, 63.6). This fits the fan-out result: the fan-out router had already given pins 70/71 vias at x 117.2, and **`route/check_fanout_route.py` on the routed board still fans out 90/90 pins at 1.1 mm** (round 4; 252 spare sites, 268 before).

| Section | Route |
|---|---|
| J2 → U6 | B.Cu, no vias (all inside SW103's no-via area). The D+ pads (B6, A6) join 0.58 mm above the pad ends and run into pin 4; D− B7 runs into pin 2; **the D− join A7 → B7 runs round the far ends of the pads, 0.43 mm beyond them, under J2's body** (the pads interleave D+ D− D+ D−, so on one layer one join has to go round). CC1/CC2 0.2 mm straight up with a 0.25 / 0.75 mm side step into pins 1 / 5. Each trace runs straight across U6 to its NC pin (flow-through) |
| U6 GND | Pads 3 + 8 joined, then a 0.3 mm spine north between the split D+/D− to two GND vias at (148.83, 148.3) and (148.83, 147.5), outside SW103's key opening |
| Rd, test pads | R16/R17 turned to 270° (CC pad north). Pin 10/6 → Rd → TP21/TP22, 0.2 mm; each Rd GND pad has a via, (153.95, 152.43) and (143.75, 152.43). The CC runs to R18/R19 start at TP21/TP22 (stage 8) |
| J2 GND | A1B12/B1A12 joined to the nearest shell tab (plated, so on the In1/In4 planes) with 0.5 mm stubs |
| D± pair, B.Cu | 0.15/0.16 mm over In4: from U6 north up x 148.83 to y 117.3, 45° to (130.0, 98.5) past J4's left end, up x 130 / x 125.6 between J7/J4 and TP31/R18, along y 78.2 under C5/C7, 45° up to a via pair at (115.95, 75.05) / (116.55, 74.45), in the gap under SW21 and left of its key |
| D± pair, In2 | 0.127/0.193 mm (93.4 Ω) up the left-edge strip at x 114.25 / 114.57, west of every U1 fan-out via, then east along y 62.5–62.8 under C8 to the via pair at the pins. ≈ 16 mm. In3 (+3V3, 0.11 mm away) is its reference: the rule area **`USB_IN3_KEEPOUT`** (In3, tracks only, ±0.6 mm round the pair) keeps In3 tracks out from under it |
| GND stitching | One GND via at (116.1, 76.2), 1.5 mm from the lower via pair, south-west of the 45° leg in the gap between SW21's and SW31's no-via areas: the return current changes from In4 (under B.Cu) to In1/In3 (round In2) there; the nearest GND via was C8's, 11 mm away. Added 2026-11-30 after an independent review |

**Lengths** (J2 pad → U1 pin, from the script): D+ 117.2 mm, D− 116.2 mm (skew 1.0 mm ≈ 6 ps; limit 175 mm). Two vias per line. The D+ bridge (B6 branch, ≈ 0.6 mm) and the D− join under J2 (A7 branch, ≈ 2 mm) are stubs to the unused pin row; at 12 Mb/s they are invisible.

**Result:** DRC 0 errors apart from the known J8/J5 courtyard overlap, no clearance or keypad-via violations, parity 0; all stage 3 nets connected; 291 unconnected (315 before: the rest is later stages, including CC → R18/R19 in stage 8 and VCAP 48 ↔ 73 in stage 4); 164 silkscreen warnings (stage 9).

**For review (★), reviewed by the user 2026-11-30, accepted as routed:**

1. **The D− join under J2's body** (A7 → B7, B.Cu, 0.15 mm, y 157.5). It sits under the connector's plastic/shell with only solder mask over it. There is no other way on one layer, and SW103's area allows no vias; the only alternative is moving U6 north out of the key area, which IC_GUIDE §7 Gotchas argues against.
2. **C8 turned 180°** (VCAP pad now on the pin 73 side). Check the VCAP 73 stub and C8's GND via in KiCad.
3. **The In2 stretch** at the board's left edge (≈ 16 mm, 0.127/0.193 mm), and the `USB_IN3_KEEPOUT` area under it.
4. **The B.Cu route** through the middle of the board (over the cell area: traces only, no parts) and the 45° legs past J4's left end, TP31, C5/C7.
5. U6's GND spine and the two GND vias above U6; R16/R17 turned.

**Rules for later stages (from stage 3):**

- **No In3 tracks under the In2 USB stretch** (`USB_IN3_KEEPOUT` enforces it). **No vias between x 113.5 and 115.3 for y 61.7–75** (the In2 pair; DRC enforces clearance).
- **Signals cross the B.Cu USB pair only on In2/In3**, never on In4 (its reference) or B.Cu.
- **Stage 4: VCAP 48 ↔ 73.** Pin 73 / C8 pad 1 have no via yet: put it inward under U1 (pin 73 → a via under the body); a via left of C8 is too close to the In2 pair.
- **Stage 8: CC1 from TP21 must cross the USB pair** on its way to R18 (west); do it on In2/In3.

## Stage 4: MCU core (2026-11-30)

Drawn by `route/route_mcu_core.py` (re-runnable: it lists every track and via it draws in `route/route_mcu_core.own.json` and a re-run deletes exactly those, matched by net, layer and end points, then redraws them; checked: a re-run gives identical copper; no groups). The crystals were done earlier by `route/route_crystals.py`. Every via sits on a site `route/check_fanout.py` marks legal (outside the keypad no-via areas and key openings, the crystal box and other parts' courtyards). The script also sets five cap angles, mirrored in `place/place_main.py`: **C3 180°, C4/C5/C7/C12 270°**, so each cap's pads face the pins they serve and no hookup crosses another.

| Block | Route (B.Cu unless stated) |
|---|---|
| VDD/VSS 99/100 + C3 | Pin 99 → C3's GND pad (and R1's GND pad joins it); pin 100 round the right into C3's +3V3 pad. Both pins also drop inward to their own vias under U1 (132.0, 60.1) GND, (132.9, 60.6) +3V3 |
| VDD 6 + C1 | Pin 6 straight into C1; C1's pads to vias just above it (136.2 / 137.8, 61.0), outside the crystal box |
| VSS/VDD 10/11 + C2 | Between the crystal fans, so both pins drop **inward** to vias (132.6, 64.2) GND and (132.6, 65.4) +3V3; pin 11 also runs out to C2 (C2's GND via is the crystal guard via) |
| VDDA 20/21, VSSA 19 | Pins 20/21 into C10; C10–C11–C9 chained at x 136.22 (VDDA) and 137.78 (GND); VDDA on under FB1 along y 75.8 to FB1's VDDA pad and on to TP32; FB1's +3V3 pad to a via (139.8, 73.3). Pin 19 (VSSA) runs to C10's GND pad and C13's GND via (137.7, 68.25), so the analog return is local; a second GND via at (138.9, 73.0) by C9 |
| VDD/VSS 26/27 + C12 | Pin 27 straight into C12's +3V3 pad (via (130.9, 76.3)); pin 26 round the right into its GND pad (via (133.3, 77.9)) |
| 48/49/50 + C5, C7, C6 | Pin 50 into C5's +3V3 pad (via (118.8, 75.6)); pin 48 into C7's VCAP pad (via (123.1, 76.2)); pin 49 down between C5 and C7 to both GND pads (vias (119.2, 76.7), (123.2, 77.3)). C6 (bulk) has its own pair, (125.0, 75.3) +3V3 and (128.0, 77.0) GND |
| VDD/VSS 75/74 + C4 | Pin 74 straight into C4's GND pad (via (115.3, 60.4)); pin 75 round the top into its +3V3 pad (via (116.4, 57.9)) |
| VCAP 48 ↔ 73, TP31 | Pin 73 inward to a via (120.4, 61.0); **In3** west to x 119.2, down **under the pin 51–72 pad column** (no via can ever go there, so it costs no escape room), 45° through SW21's no-via area to C7's via (123.1, 76.2), then under the USB pair to a via (122.9, 79.0) beside TP31. 0.3 mm |
| BOOT0 | Pin 94 straight into R1; R1 to a via (128.6, 55.4); **In2** along y 55.4 to a via (153.4, 57.0) east of SW13's no-via area, into JP1 pad 2. JP1 pad 1 (+3V3) takes its supply from U5 pin 8 |
| SWDIO, U1_RX, U1_TX, NRST → J6 | SWDIO/RX/TX (pins 72/69/68) can't leave outward (the USB via pair and C8's GND via are in the way), so they drop to vias just inside the pads; NRST (pin 14) drops inward to (132.5, 66.6) and crosses under U1 on In2 at y 66.6. All four run on **In2** in lanes under the same pad column (x 118.05 / 118.55 / 119.05 / 119.55, 0.5 mm pitch), step east at U1's corner round C5's two vias, run south under SW21/SW31 and fan out to vias in the SW31/SW41 row gap at y 87.6 (x 116.9 / 118.2 / 119.3 / 120.4). B.Cu stubs into J6: SWDIO down between J6's two pad columns, RX up between them, TX straight up, NRST down into its pad |
| SWCLK, SWO → J6 | Pins 76/89 drop to vias just inside the top row, (120.5, 60.2) / (127.0, 60.1); **In3** west along y 60.2 / 59.5, down the pad column beside VCAP (x 118.45 / 118.05), 45° west at U1's corner to x 117.55 / 117.15 (between the USB via pair and C5's vias, clear of `USB_IN3_KEEPOUT` and the clip notch in the board edge at y 76–78), south under J6 to vias between its left-column pads (115.44, 86.19) / (115.44, 91.27) |
| J6 power | +3V3 pad → via (115.44, 100.6); GND pad → via (115.7, 81.11) |

**Why not the board's left edge for SWCLK/SWO:** the outline steps in 1 mm at the top (x 113.53 for y 51.8–63.35, where the In2 USB pair turns east) and has a clip notch reaching x 114.73 at y 77.2; with the 0.5 mm edge clearance there is no room for a lane past either.

**Widths:** power stubs 0.3 mm at the pins (the pads are 0.3 mm), 0.4 mm between caps and vias where there is room; VCAP and VDDA 0.3 mm; signals 0.2 mm. Vias 0.6/0.3 mm.

**Result:** DRC 0 errors apart from the known J8/J5 courtyard overlap, parity 0; **every U1 VDD/VSS pin and every stage 4 net connected** (VCAP, VDDA, BOOT0, NRST, SWDIO, SWCLK, SWO, U1_TX, U1_RX); 240 unconnected (291 before); silkscreen warnings only (stage 9). **Fan-out re-check** (`route/check_fanout_route.py`, which now skips pins whose pad already has a track): the **68 U1 pins still unrouted all fan out** to their own via at 1.1 mm pitch, 251 spare sites (38 under U1).

**Rules for later stages (from stage 4):**

- **The pad column under pins 51–72 is full** on In2 (four debug lanes, x 118.05–119.55) and In3 (SWO, SWCLK, VCAP, x 118.05–119.2) from y 59.5 to 72.6. Left-side pins' inner-layer runs leave their vias **westward or southward from the outward vias** (x ≤ 117.5) or **eastward from the inward ones**; nothing crosses the column on In2/In3.
- **Under U1:** NRST crosses on In2 at y 66.6 (x 119.55–132.5); SWO runs on In3 along y 59.5 (x 118.05–126.4) and SWCLK along y 60.2 (x 118.45–120.5), so the top row's inward vias sit at y ≥ 60.05 (the fan-out check already respects this).
- **Pins 22–25** (KEY_POWER, QSPI_IO3, PI_RXD, PI_TXD) can't go outward on B.Cu any more (the VDDA chain at x 136.22 is in the way): they fan inward, like pins 15–18.
- **Debug lanes south of U1:** In2 at x 116.9–121.35 and In3 at x 117.15/117.55, y 72.6–91.3 (under SW21/SW31/SW41 and J6). Stage 5's FMC runs from the left-side vias toward J4 cross them on the other inner layer or pass south of y 92.
- **BOOT0** occupies In2 along y 55.4 from x 128.6 to 151.8.
- Still standing: pins 15–18 fan inward; no via below y 68.76 in x 130.5–138.6 or 144.5–152.6.

## Stage 5: FMC display bus (2026-11-30)

Drawn by `route/route_fmc.py` (re-runnable, same ownership scheme as `route_mcu_core.py`: `route/route_fmc.own.json`; a re-run gives identical copper, checked). It draws the parts below. An experimental `--route-u1` mode for the U1 side never worked (see "U1 side" for why) and was deleted 2026-12-01 (in git history before that date).

**J4 end (done).** J4's pads face south into the SW-row keys, where no via may go, so the bus can't reach them from U1's side on B.Cu. Every pad from 14 (DB15) to 45 (GND) runs a 0.2 mm B.Cu stub straight down to y 99.6 (below the SYS track at y 98.95), spreads 0.1 mm per pad on a 30° slant (gap ≥ 0.23 mm between slants), and ends on its own via in the key-row gap: **pad 14 + k → via at x = 140.5 + 0.6·k, y 106.5 (k even) or 107.4 (k odd)**, k = 0…31. The odd-row stubs pass between the even-row vias (0.2 mm clearance). The 8 interleaved GND pads (18, 23, 28, 33, 35, 37, 42, 45) and the two +3V3 pads (43, 44) get strip vias too, so each signal has a ground pin and a ground via beside it; **WRX (pad 36) has GND pads and vias on both sides.**

| Item | Route |
|---|---|
| Strip | 32 vias, x 140.5–159.1, all on legal sites (checked against `check_fanout.py`'s mask at 0.05 mm); 22 signal, 8 GND, 2 +3V3 |
| GND pads 1–13 | 0.25 mm stubs to a 0.3 mm bar at y 98.6; vias at (132.25, 98.0) (the left mounting pad joins it, 0.4 mm) and (138.7, 99.8) |
| Pad 50 (GND) | Boxed in by LEDK (y 96.55) and SYS (y 98.95): 0.3 mm east along y 97.6 to C37's GND copper at (162.32, 97.6) |
| Right mounting pad (GND) | Boxed in by the LEDK track: left unconnected for stage 9 |
| R28/JP2 | R28 1 – JP2 1 (FMC_NWE) and R28 2 – JP2 2 (WRX), 0.25 mm |
| R29 | Pad 1 (+3V3) straight down to R8 pad 1 (+3V3), 0.3 mm |
| NWE | U1 pin 86 → R28 pad 1, 10.3 mm B.Cu, routed by the script's grid router: north to y 56.4, then east along **y 54.8, the only lane between the top-left screw head (r 2.4 mm round (127.5, 52.1)) and BOOT0's via (128.6, 55.4)** |

**Result:** DRC 0 errors apart from the known J8/J5 courtyard overlap, parity 0; 211 unconnected (240); 22 `via_dangling` warnings, one per signal strip via (they get their inner-layer runs with the U1 side); silkscreen unchanged. `route/check_fanout_route.py`: the 67 U1 pins still unrouted all fan out at 1.1 mm (254 spare sites).

**U1 side (done, Freerouting).** The user chose Freerouting (option 2 of three: hand-route in KiCad, Freerouting, or keep developing `--route-u1`). Why the scripted router failed: the bottom-left corner of U1 (SW21's no-via area, NRST's In2 run at y 66.6, KeyCol1/2 on pins 46/47 between DB12 and DB13, the decoupling vias under the bottom row) needs a fan-out planned with the inner-layer exits in mind, and a greedy net-by-net router walls later lines in (≈ 11 of 22 routed).

`route/route_fmc_fr.py` (re-runnable): `export` writes KiCad's Specctra DSN and edits it so Freerouting does only this job, `run` calls the Freerouting CLI (v2.6.0, native build in `../../_reference/tools/freerouting/`, git-ignored), `import` draws the SES's new FMC copper (ownership in `route/route_fmc_fr.own.json`; a re-import gives the same copper). The SES on the board is committed as `route/fmc_u1.ses`; Freerouting runs are not repeatable, so redo `run` only to re-route. The DSN edits, each from a failure seen on a run:

| Edit | Why |
|---|---|
| Every non-FMC net loses its pins; all existing copper becomes `protect` | only the 22 nets are routed, nothing else moves |
| F.Cu, In1, In4 off; the In3 +3V3 pour dropped from the DSN; only the 0.6/0.3 mm via | keypad side and GND planes stay clear; with the 0.5 mm via in the list, two vias came out 0.12 mm apart once drawn at 0.6 |
| Via keepouts: key mask openings + 0.25 mm, other parts' courtyards (centre rule), crystal box (all layers), the strip band | the rules that live only in `check_fanout.py`'s mask |
| B.Cu keepout south of y 80 and over other parts' courtyards | without it Freerouting wired 13 nets straight into J4's pads from the north on B.Cu, leaving the strip vias and stubs as 10 mm dead ends, and used B.Cu that stage 8 needs |
| 0.5 mm edge-clearance band along the whole outline and holes | Freerouting keeps only 0.15 mm (DB7, DB13 were too close) |
| In3: no new tracks under U1's bottom row (x 116–135, y 72.5–80), nor in a corridor x 129.8–131.8 (y 60–80) and a strip x 133.6–137.9 (y 52–72); In3 costs 2× | In3 runs cut the +3V3 pour into islands three times (C5/C6/C12's vias, then the whole area under U1 walled in by CSX/DB2 east of U1) |
| WRX in its own class, 0.4 mm clearance | IC_GUIDE §8 (a double WRX edge writes an extra pixel) |
| The escapes of 7 other U1 pins (16, 22, 23, 25, 47, 53, 54) reserved as keepouts, from `check_fanout_route.py --dump` on the board without the FMC copper | without reservations those 7 lost their fan-out (sixth run) |

**Result (eighth run):** all 22 nets connected; 215 tracks (In2 122, B.Cu 82, In3 11) and 29 vias; lengths 52.7 mm (DB8) to 95.4 mm (CSX), skew ≈ 0.3 ns against ≥ 13 ns margins. WRX: ≥ 0.45 mm to every other signal (In3, RDX), 0.61 mm on In2; GND at 0.23 mm only at the J4 stubs, by design. DRC 0 errors apart from the known J8/J5 courtyard overlap, parity 0, no dangling vias, no +3V3 islands; 188 unconnected (211). Facing-layer separation for WRX (In2 vs In3) was not enforced.

**Stage 8 risk: the fan-out check fails for 9 pins.** `route/check_fanout_route.py` now fans out 37 of the 46 remaining U1 pins: 3 KeyRow4, 30 PA6, 31 PA7, 51 KeyCol3, 54 PB15, 63 KeyRow8, 64 KeyRow9, 91 CHG_INT, 98 KeyRow2. Reserving escapes moves the problem rather than solving it: reserving those 9 as well left DB4–DB6 unrouted (ninth run), and reserving all 45 left 2–5 FMC nets unrouted (seventh run). The check is greedy and conservative (a failure is not a proof that a pin can't escape), so stage 8 routes these pins with Freerouting; if it jams, re-route the FMC nets and the stage 8 nets in one Freerouting run with the FMC copper unlocked.

**Rules for later stages (from stage 5):**

- **The strip vias are the J4 interface:** their positions (above) are fixed. The U1-side runs reach them on In2/In3 from the north, between the row-1 vias (0.6 mm apart in x). Keep other vias out of y 105.8–108.1 for x 140–159.6.
- **B.Cu under J4's signal pads (x 140.3–159.4, y 98.1–107.7) is full** of the fan-out stubs; other B.Cu routing passes elsewhere.
- **NWE owns the lane at y 54.8** under the top-left screw; nothing else fits there on B.Cu.
- The right J4 mounting pad (GND) is unconnected (stage 9).
- **In3 under and round U1 is the +3V3 plane** for the decoupling vias: after any In3 routing there, check the unconnected list for +3V3 islands (the In3 keepouts above are why stage 5 has none).
- **Freerouting setup** (`route/route_fmc_fr.py` is the template for stage 8): KiCad's DSN needs the edits in the table above; `--router.optimizer.enabled=false` (the optimiser ran > 30 min without output), and the fallback strategies can take 15–20 min when the default stalls.

## Stages 6–8: QUADSPI, keypad, everything else (2026-12-01)

**Approach.** One Freerouting driver for stages 6 and 8, `route/route_rest_fr.py` (copied from `route_fmc_fr.py`; same export/run/import pattern). Differences: `export DIR` writes into a scratch folder per variant, so up to three runs go in parallel; `import SES --set=qspi|rest [--board=…]` draws one net set (stage 6 = `qspi`, stage 8 = `rest`), each with its own ownership file (`route/route_rest_fr.<set>.own.json`), so the two stages commit separately; `route/check_routed.py` reports unconnected items per net, DRC violations (not silk), +3V3 pieces on In3 with ≤ 1 via, dangling signal vias, WRX's nearest neighbour and the QSPI lengths. Scratch evaluation = import into a copy of the board, `kicad-cli pcb drc --refill-zones`, `check_routed.py`.

**Part move:** TP23–TP28 (QSPI test pads) moved from x 172.7–177.7 (≈ 20 mm right of U5: a ≈ 20 mm stub on QSPI_CLK) to a 3 × 2 block right of U5, x 158–163, y 63.4/65.9 (`place/place_stage8.py`, mirrored in `place/place_main.py`).

**Stage 7: keypad matrix, scripted (`route/route_keypad.py`).** Freerouting can't do the keypad, for a reason found on the first runs:

| Run (2026-12-01) | Result | What it showed |
|---|---|---|
| r1a/b/c: all stage 6–8 nets, In3 plane or signal, F.Cu cost 1.5/3.0 | ≈ 85–100 unrouted after 3–4 passes, flat | something blocks, not congestion |
| d1: keypad nets only | 60 of 83 unrouted, 540 violations | KiCad exports each key pad as a custom shape; Freerouting splits it into a small core pin plus **netless** copper tiles, which box the core in |
| r2a/b/c, d2: + a short F.Cu port stub per pad (pad anchor → just outside the contact area) | keypad-only 28 → 9–12 left after 30 passes (k1–k3); all nets 41–51 left | Freerouting reaches the stubs, but rows wander (KeyRow8 looped round the left edge) and rows 4, 8, 10 stay open |
| own grid router | **all 81 matrix links**, DRC clean | below |

Freerouting notes from these runs: its fallback search (6 strategies, ≈ 10 min each) starts at stagnation and never beat the default strategy, and the SES is only written after it; `route_rest_fr.py run` now sets a huge stagnation limit so a run stops at `--passes` and writes at once. `--router.autorouter.explore_fallback_strategies=false` is accepted but ignored. Runs on the same DSN are deterministic (k1 repeated d3 pass for pass).

`route_keypad.py` (re-runnable, ownership in `route/route_keypad.own.json`, ≈ 2 min):

1. **Ports:** each key pad gets a 0.2 mm F.Cu stub from its anchor (in the pad's tab) straight out to 4.4 mm from the key centre: pad 1 (column, lower-right tab) east, pad 2 (row, upper-left tab) west. Overrides where that would short an existing via or pad: SW25 column south (4 mm from the right edge), SW24 and SW105 rows north (GND via at (165.6, 63.6); U2's thermal pad), SW103 column south (VBUS via (152.9, 154.2)), SW21 column 45° SE between the +3V3 via (125.0, 75.3) and the VCAP via (123.1, 76.2). On the small-pad keys (SW14, SW25, SW34, SW103) ≈ 0.3 mm of the stub lies inside the mask opening: same net as the pad, harmless.
2. **Matrix:** a 0.1 mm grid A* router on F.Cu, In2 and B.Cu (F.Cu cost 1, inner/back 1.6, via 12 mm-equivalent, turn penalties so runs come out straight with 45° bends). Columns top to bottom, then rows left to right, port to port. Clearances 0.15 mm to other nets; F.Cu tracks of every net stay ≥ 0.25 mm outside the key openings; vias only on check_fanout-legal sites (KP_NOVIA areas, key openings + 0.25 mm, ≥ 0.25 mm from any key pad including its own (the .kicad_dru physical-clearance rule), other parts' courtyards, crystal box, J4 strip band, the screw head, 0.5 mm edge). **F.Cu may cross the crystal box** (In1 and In4 GND lie between F.Cu and the B.Cu crystals); vias and In2/B.Cu tracks may not.
3. **Result:** 559 tracks + 68 vias; columns are straight F.Cu lines 4.4 mm right of the keys (detours at the arrow-key cluster and round the J4 strip), rows run in the row gaps on F.Cu with a two-via In2 hop over each column line. DRC 0 errors apart from the known J8/J5 courtyard overlap, parity 0; each key net has exactly one unconnected item left, its U1 pin (stage 8). SW101's GND and QON ports dangle until stage 8.

**Stage 6: QUADSPI, scripted (`route/route_qspi.py`).** QSPI-only Freerouting runs (q1–q3) connected all six nets, but with its optimiser off the lengths were poor: CLK 50–69 mm, IO3 up to 84 mm. The stage 7 grid router was moved into `route/gridroute.py` (start/end on any layer, several goal points, per-net clearance: **WRX keeps 0.4 mm** to everything, stage 5) and `route_qspi.py` routes, in order: CLK, IO2, IO3, NCS, IO1, IO0 (U1 → U5), then R15 and the test pads, each stub to the nearest grid point of its net's B.Cu copper. B.Cu cost 1, In2 1.4, F.Cu 3, via 30 mm-equivalent; **In3 not used** (the +3V3 plane stays whole). TP23 (CLK) moved again, beside the CLK route's bend at (141.7, 81.3) (the block right of U5 made a 21 mm stub, because CLK reaches U5 on its west side).

| Net | U1 → U5 | With test-pad / R15 stubs | Vias |
|---|---|---|---|
| **QSPI_CLK** | **37.7 mm**, B.Cu only, over solid In4 GND: pin 36 south, east under C12 along y 79.6, up x 147 (east edge of the crystal box) into pin 6 | 39.4 | 0 |
| IO2 | 23.7 | 35.7 | 2 (stub) |
| IO3 | 34.2 | 48.3 | 2 |
| NCS | 30.9 | 39.8 | 4 |
| IO1 | 47.8 (round the top of U1) | 53.9 | 2 (stub) |
| IO0 | 76.2 (pin 66 is on U1's west side: round the top edge) | 82.7 | 4 |

CLK can't get much under 35 mm: the crystal box (no inner/back tracks or vias) lies on the straight line from pin 36 to pin 6. At the 50 MHz decided in IC_GUIDE §5 the lengths are uncritical (IO0 − CLK ≈ 39 mm ≈ 0.25 ns). Result: DRC 0 errors apart from J8/J5, parity 0, WRX ≥ 0.409 mm to every other net, no In3 tracks; unconnected 90 (103). **Fan-out check after stage 6** (`check_fanout_route.py`): 30 of the 40 U1 pins still unrouted fan out (38/46 before), so QSPI costs about two escapes; IO0/IO1 run round the top of U1 near the board edge, outside the top row's via band.

**Stage 8 (2026-12-01).** Freerouting (`route_rest_fr.py --sets=rest`) with QSPI and the keypad matrix locked, then `route/route_rest_grid.py` (grid finisher: reads the DRC unconnected list and routes each pair with `gridroute.py`; a GND/+3V3 pad gets a stub to a plane via or joins its net's copper; a lone pad (a key net's U1 pin) may join any point of its net's copper). Runs, all 25–30 passes, unrouted counts from Freerouting's last pass:

| Run | Setup | Unrouted | Notes |
|---|---|---|---|
| s1–s3 | all nets, first DSN | ≈ 40 at pass 5 | **Freerouting routed through the B.Cu power pours** (VBUS at C18, PMID): KiCad exports pours as planes and Freerouting expects planes to be refilled. Fix: every non-`PLANE_*` pour's fill + 0.2 mm is a DSN keepout |
| t1 | In3 = +3V3 plane, F.Cu 1.5 | 26 after import | failures round U1's south side (pins 28–35) and lower-left (51–53, 63–65), plus the J7 spares |
| t2 | In3 routable (+3V3 pins stripped) | ≈ 30 | no better than t1; In3 tracks also risk +3V3 islands. **In3 stays the plane from here** |
| u1 | t2 without the 15 J7 spare nets | 14–18 | the J7 spares cost about half the failures |
| v1 | **Escalation 2:** R18/R19/C38/C39 (CC sense) moved from below U1 to beside TP21/TP22 | 38–48 | **worse**: their CC*_ADC runs then need two more escapes in the same channel. Rejected |
| v2 | v1's move + no J7 spares | 12–18 | no better than v3 |
| v3 | t1 without the J7 spares (**escalation 3 preview**, schematic untouched) | 11 → **6 after the grid finisher** | left: KeyRow4 (pin 3), KeyCol5 (53), KeyRow8 (63), KeyRow10 (65), R15 +3V3, CHG_OTG U2→R7 |
| v4 | v3 with F.Cu cost 1.0 | 14 | — |
| w1–w3 | v3 + **escalation 4 preview:** key rows moved to J7-spare pins on U1's south side (pad nets swapped on scratch boards) | 7–8 after the finisher | w1: KeyRow4→PA6 (30), KeyRow8→PA5 (29), KeyRow10→PA4 (28); w2: only rows 8/10; w3: KeyRow4→PB1 (35), KeyRow8→PA7 (31), KeyRow10→PA6 (30) |

| x1–x3 | **Escalation 5:** the stage 5 U1-side FMC copper unlocked (`--sets=rest,fmc`: `route_fmc_fr.own.json` deleted in memory; the J4 end stays) and re-routed in the same run as stage 8; J7 spares still left out; B.Cu keepout in front of J4's pads (stage 5's rule: the FMC reaches J4 only through the strip vias) | **x1: 3** (x2 11, x3 11) | FMC + stage 8 together route where either alone jammed: Freerouting can interleave them round U1. After the finisher only R15's +3V3 pad was left (boxed in by the scripted QSPI IO0/IO1) |
| — | `route_qspi.py` now routes the U5 block's power pads (R15, U5 8, C35 → +3V3; C35, U5 4 → GND) to plane vias **before** the signals (`gridroute.plane_stub`); the crystal box is GND-only in the grid (C35's GND pad sits just inside it). QSPI lengths unchanged | — | stage 6 re-run on the board |
| y1–y3 | x1's setup (F.Cu 1.5 / 1.4 / 1.6) on the board with the new QSPI copper | **y3: 0** apart from the J7 spares (after the finisher) | DRC 0 errors, parity 0, WRX ≥ 0.402 mm, no +3V3 islands |
| j1–j3 | J7 spares only, on y3's finished board (everything else protected; In3 plane / In3 routable / F.Cu 1.0) | j2 (In3 routable): **7 of 15 routed** (PA7, PA15, PB1, PB4, PC11, PC12, PD2); j1/j3: 0–2 | no +3V3 islands from j2's In3 use |

**Escalation 3 applied (2026-12-01):** the 8 spares that didn't fit (PA4, PA5, PA6, PA8/MCO1, PB15, PC2_C, PC3_C, PD3) are no-connects: `schgen/drop_j7_spares.py` (labels and stubs removed, no-connect flags on U1's and J7's pins; ERC unchanged, 0 errors), board synced with `schgen/addpcb.py` (16 pads re-netted), parity 0. PIN_PLAN, BOM_DRAFT (J7 row) and REV1_SCOPE ("Changes after the freeze") updated. Escalation 4 (pin swaps) was not needed in the end, and escalation 6 (placement study) wasn't reached.

**Why those pins:** the U1 south-side pins point straight down the one via channel (x ≈ 124.6–130.5, between SW21's and SW22's no-via areas) and every row line crosses that channel, so a row on a south pin is a short straight drop; pins 3/63/65 have to cross the crowded east side (crystal box, C1/C2) or the left strip (USB In2, debug lanes) instead. Keypad rows are plain drive outputs (PIN_PLAN), so any free GPIO works; columns need distinct EXTI lines and stay put for now.

**Stage 8 result (on the board, 2026-12-01).** Re-run order (each step re-runnable, deletes its own copper first): `route_qspi.py` → `route_rest_fr.py import route/rest_fmc.ses --set=fmc` (deletes stage 5's U1-side copper too) → `import route/rest_rest.ses --set=rest` (run y3) → `import route/rest_j7.ses --set=j7` (run j2) → `route_rest_grid.py` (routes any leftover, then trims dangling copper: it deleted a 0.58 mm GND stub at R7 and the RESX strip via at (156.7, 107.4), and cut SW101's QON port back to where Freerouting joined it). Freerouting isn't repeatable: re-run `run` only to re-route; the SES files are committed.

- **DRC** (zones refilled): 0 errors apart from the known J8/J5 courtyard overlap; **parity 0**; **unconnected 0** apart from the stage 9 items; no dangling tracks or vias; no +3V3 pieces on In3 with ≤ 1 via; no tracks on In1/In4.
- **WRX:** ≥ 0.402 mm to every other net (class clearance 0.4 mm kept).
- **QSPI_CLK:** 37.7 mm U1 → U5 (39.4 with the TP23 stub), B.Cu over solid In4 GND, no vias.
- **FMC U1 → J4 copper** (re-routed): 51–109 mm (CSX 109, DB0 87, RESX/DCX 87, TE 88, WRX 85; DB4–DB11 51–55). Longer than stage 5's 53–95 mm; still uncritical (≈ 0.35 ns skew against ≥ 13 ns margins, stage 5). DB11, DB13 and RESX reach their J4 stubs on B.Cu through a via of their own, so their strip vias were removed (the trim); the strip positions of the other 19 are unchanged.
- **Totals:** 2230 tracks (F.Cu 611, B.Cu 1034, In2 520, In3 65), 403 vias.
- **For stage 9 / review:** (1) VBAT → R20 (the VBAT_SENSE divider) was drawn at VBAT's HighCurrent class width, 1.0 mm, all the way from the charger to U1's area; it carries µA: narrow it to 0.2–0.3 mm. (2) The charger block's control lines (STAT, TS, REGN, CHG_OTG, I²C at U2) are Freerouting copper in a tight area: look at it in KiCad. (3) The keypad matrix and QSPI are scripted and regular; the rest is Freerouting's style (many 45° jogs).

**Rules for stage 8 (from stage 7):** F.Cu is now mostly the matrix; other nets may use what's left. The matrix vias near U1 (row 2/3 hops at columns 1/2) are fixed: if the U1 fan-out jams there, re-run `route_keypad.py` with those rows steered (it is re-runnable) rather than editing by hand.

## Stage 9: clean-up (2026-12-01)

Copper fixes by `route/route_stage9.py` (re-runnable; ownership in `route/route_stage9.own.json`):

- **Mounting pads → GND plane vias** (0.2 mm B.Cu stubs): J4's right pad → new via at (157.0, 91.9); J3's two pads → new via at (154.2, 155.8) and stage 2's existing GND via at (163.0, 156.2). **J3's mounting pads are on GND since 2026-12-01** (user decision; before, their net was `unconnected-(J3-MountPin-PadMP)`, which DRC reports as an unconnected pair): `schgen/j3_mp_gnd.py` swapped the no-connect on J3's MP pin for a GND symbol (#PWR128) in `battery.kicad_sch` (ERC unchanged), board synced with `schgen/addpcb.py` (2 pads re-netted).
- **J8/J5 courtyard overlap allowed** by a rule scoped to that pair in `h7b0-board.kicad_dru` (user decision): J8 continues J5's 2.54 mm row, so the overlap is by design.
- **VBAT → R20 sense feed narrowed** from 1.0 mm to 0.25 mm: the 16 VBAT tracks drawn by Freerouting (`route_rest_fr.rest.own.json`), from the stage 2 via at (167.3, 156.6) to R20. Stage 2's VBAT pours and tracks are unchanged.

Result: **DRC 0 errors, unconnected 0, parity 0**; WRX ≥ 0.402 mm and QSPI lengths unchanged. Left: 160 silkscreen warnings.

**Silkscreen** (`place/silk.py`, re-runnable: it restores the reference positions saved in `place/silk.json` first). User decision: every part is assembled, so a reference label that collides is hidden rather than squeezed in (the Fab layers keep them all). Each reference, ICs/connectors/test pads first, is tried at its old spot, then above, below, left and right of its courtyard (also turned 90°); the first spot clear of pads (+0.15 mm), all silk graphics, the board edge and holes (+0.3 mm) and the labels already kept wins. **141 shown (136 moved beside their part), 33 hidden** (among them U2, U8 and J5, which have no clear spot nearby). The J5/J8 outlines touch (J8 continues J5's row): a second pair-scoped `.kicad_dru` rule. Board name `NEO-81 MAIN BOARD rev ${REVISION} ${ISSUE_DATE}` (1.0 mm, mirrored) on B.Silkscreen at (147.0, 112.0), the open area below J4; title block set to rev 1, 2026-12-01 (update the date at order time).

**Result:** **DRC 0 violations at every severity** (silkscreen included), **unconnected 0, parity 0**; re-runs of both scripts give identical copper and silk.

**Local DFM check** against JLCPCB's 6-layer limits: tracks ≥ 0.127 mm, vias 0.6/0.3 (363), 0.8/0.4 (39), 0.5/0.2 (3), annular ring ≥ 0.15 mm, smallest plated hole 0.2 mm (U2 thermal vias); the board's design-rule minima are JLCPCB's (clearance 0.1, track 0.127, via 0.45/0.2, hole-to-hole 0.25, copper-to-edge 0.5) and DRC passes them. JLCPCB's online DFM needs the Gerbers: part of order prep (REV1_SCOPE "What's left before ordering" 5).

**Still open:** the user's look in KiCad at the charger control lines (STAT, TS, REGN, CHG_OTG, I²C at U2: Freerouting copper in a tight area).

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
- 2026-11-28: **stage 2 done, waiting for user review ★** (`route/route_power.py`; see Stage 2). Pi switch block, U7/C37 and six test pads re-placed. DRC: 0 errors, parity 0, all power nets connected; 331 unconnected (later stages); 139 silkscreen warnings. Next: user review of stage 2 (four points under "For review"), then stage 3 ★ (USB-C; check the USB width with JLCPCB's calculator first). J2's VBUS pads already have their vias; CC, D± and J2's GND are stage 3.
- 2026-11-28: **stage 2 re-check** (copper resistance solve; see Stage 2 "Measured"): J3 battery GND 1 → 3 vias, SYS trunk 1.2 → 2.0 mm (77 → 47 mΩ), +5V pour on Q1's drain; VBUS (13.5 mΩ, not 8), VBAT and the plane cap returns are fine as drawn. Three routing rules added for later stages. DRC 0 errors, parity 0, 331 unconnected (unchanged); silkscreen warnings 139. Still waiting for the user's review.
- 2026-11-28: **stage 2 ★ reviewed by the user** in KiCad: no issues seen. Datasheet check of the power stage (BQ25895 §11.1, RT8059 Layout Considerations, AW9364): two deviations, both kept, both on U2: (1) the analog grounds (C20, R4, R3) drop into the plane through vias instead of going to the PowerPAD by trace (rules 4/5): the ILIM offset is ≈ 1 mV of 0.8 V, and a trace would lengthen C20's REGN decoupling loop (rule 6); (2) In4 GND (0.1 mm), In3 +3V3 and In2 VBUS lie under the SW pour (rule 2): In4 shields the other two, and SW sees ≈ 8 pF. Thermal relief: B.Cu power pours, the exposed pads and all vias are solid by design; inner planes use reliefs only at through-hole pads (J2 shell, J5). **Open for stage 8: R2/R3 (TS divider)**: rotate both so their TS pads sit side by side (now R3 GND and R2 REGN sit between them), and see the user's decision on the divider ratio (50 % is only 0.75 % of REGN above V_HTF max). Next: stage 3 ★.
- 2026-11-28: **stage 2 review follow-ups.** (1) SW pour now runs over U2 pins 19/20 (the 0.25 mm stubs are gone; ≈ +1 mm² of SW copper; fill keeps 0.2 mm from pin 18, pin 21/BTST track, C21's BTST pad and the EP). (2) Q1's +5V drain pour has a tab over all of pin 3 (it covered only the top 1.1 mm of the pad). (3) R2/R3 turned 180° in `place/place_main.py`: pad order GND | TS TS | REGN. (4) **TS divider kept at 10 k / 10 k**: it is TI's own no-thermistor circuit (SLUSC88 Figure 9-14); the 0.75 % margin over V_HTF max is noted in BOM_DRAFT and IC_GUIDE. Divider audit of both boards (2026-11-28): all in range; the +3V3 FB divider's 3 mV top margin stays as decided in correction 9 (user kept 3.18 V). DRC 0 errors, parity 0, 331 unconnected (unchanged), 147 silkscreen warnings (stage 9). Next: stage 3 ★.
- 2026-11-28: **keypad via clearance + stage 2 group dissolved** (user review in KiCad). A VBUS via at J2 (145.8, 154.4) was 0.29 mm from SW103's KeyRow10 pad and touching its 6.4 mm mask opening; if the tenting there wore through, the carbon pill would put 5 V on a key GPIO. A scan found 11 vias at or near key openings. New DRC rule (`h7b0-board.kicad_dru`): vias ≥ 0.25 mm outside the openings, power nets ≥ 0.5 mm. Changes: VBUS at J2 left 3 → 2 vias, at C18 4 → 3 (175.3 dropped; nearest via to U2 now 176.3, about 2 A at 3 A ≈ 4 mW in its barrel); VBAT (167.0, 156.3) → (167.3, 156.6); GND (163.3/164.2, 156.3) → (163.0, 156.2)/(163.8, 156.5), (179.0, 150.6) → (179.2, 150.1), (177.6, 75.6) → (177.1, 76.0), (182.6, 70.9) → (182.6, 70.6), (165.9, 63.6) → (165.6, 63.6); +3V3 (178.8, 70.4) → (178.8, 70.2); SYS EN via (174.95, 67.6) → (175.05, 67.5). The 149-item `ROUTE_STAGE2` group was dissolved so single tracks can be edited by hand, and `route_power.py` is frozen (exits if run). Later stages: one small group per block, or none. DRC 0 errors, parity 0, 331 unconnected (unchanged), 147 silkscreen warnings. Next: stage 3 ★.
- 2026-11-28: **U5 QSPI flash moved next to the MCU** (user request; hand-placed with KiCad's Python API). U5 (165.5, 60, 0°) → (151.7, 61.4, 180°): IO3/CLK/IO0 and VCC face the MCU, NCS/IO1/IO2/GND face +x. C35 → (146.1, 60.2, 270°), +3V3 pad 2.0 mm from pin 8 (was ≈ 7.8 mm); R15 → (157.3, 60.0, 90°), NCS pad 0.3 mm below pin 1's level. SW13's via keep-out (y ≤ 59.9, x 144.5–152.6) covers U5's top row: put C35's +3V3 via at x < 144.5 and its GND via below y 59.9; U5's vias go below y 59.9 or in the gap x 152.6–159.6. Estimated trace lengths, MCU → U5: CLK ≈ 32 mm (was ≈ 55), IO2 ≈ 23, IO3 ≈ 24, NCS ≈ 28, IO1 ≈ 37, IO0 ≈ 30 if it crosses under U1 on In2 (≈ 45 round the top). U5 now lies in the FFC corridor (2.16 mm under the cable): flagged above. DRC 0 errors, parity 0, 331 unconnected (unchanged), 145 silkscreen warnings (was 147).
- 2026-11-28: **U1 placement reviewed: kept top-left** (see Stage 0 "Decision: U1 stays top-left", which records the way back to a top-middle U1 if stages 4–5 stall). Depth measured: board back → case 10.5 mm, the cell faces the parts, so ≤ 1.2 mm parts over the 8 mm cell and anything elsewhere. Zoning (user): lower section = cell except the USB/power bottom band; most parts from J4 up. Open: where the recess starts relative to J4. No board changes. Next: stage 3 ★ (USB-C).
- 2026-11-28: **+3V3 divider values changed** (BOM correction 10): R10 330 k → 510 k, R24 100 k → 0 Ω, R11 100 k → 120 k. Footprint fields only; no copper or placement change (R24 stays as a link so the stage 2 FB routing is untouched). DRC 0 errors, parity 0, 331 unconnected, 145 silkscreen warnings (unchanged).
- 2026-11-28: **stage 4 (part): crystals placed and routed** (`route/route_crystals.py`, re-runnable: deletes only its crystal-net tracks and the GND vias in the crystal box, refills zones). Y1 turned 90° → 270° (pad 1 = HSE_IN now faces pin 12; as placed the HSE traces had to cross), Y2/C14–C17 re-placed, C2 nudged 0.05 mm. LSE_OUT and HSE_IN run straight in; LSE_IN and HSE_OUT turn off without crossing; C2's GND pad + a via guard between the fans; each load cap has its own GND via to In4; C15's via sits above SW23's no-via box. **KeyRow7 moved PC13 → PC1** (ES0392 2.2.30; schematic + PCB nets, J7 pin 11 now NC). **Rest of stage 4:** pin 10 (VSS) and pins 14–16 (NRST, VBAT_SENSE, KeyRow7) fan **inward** to vias under U1, so nothing else crosses the crystal area on B.Cu; no via below y 68.76 between x 130.5–138.6 or 144.5–152.6 (SW22/SW23 boxes). DRC: 0 copper errors (silk only, 148), parity 0.
- 2026-11-28: **C13 (NRST cap) moved to pin 14** (stage 4 part; KiCad Python, one-off): (148.5, 66.5, 90°) → (136.9, 67.3, 0°), in the pocket between the HSE_OUT trace (y 66.0) and C10, so the NRST pad is 2.1 mm from the pin (was 14.3 mm; the internal pull-up is weak, so the cap belongs at the pin). Stub pin 14 → C13 on B.Cu (0.2 mm), GND pad → via at (137.7, 68.25), above SW22's no-via line. NRST's onward run to J1/J6 still fans inward under U1. `place/place_main.py` updated. IC_GUIDE §1 rewritten as a subsystem section (circuit, parts, placement, firmware, still to verify). DRC 0 errors, parity 0, 315 unconnected; silkscreen warnings only (stage 9).
- 2026-11-28: **Pi 5 V changed to a TPS61023 boost from SYS** (BOM_DRAFT correction 11; REV1_SCOPE "Changes after the freeze"). Schematic: `schgen/pi_boost.py` (ERC 0). Board: `schgen/addpcb.py` (now also copies the Datasheet field), then `route/pi_boost.py` (run once; refuses once U8 is placed): removed Q1, Q2, R12, R13, C33, C31 with their copper (PI_GATE tracks, the PMID arm, zone PWR_5V_Q1, the old +5V run, Q2's GND via); placed U8, L3, C40–C43, R25, R26 in the empty right-edge strip north of J5 (KiCad x 179.5–184.4, y 96–117) and moved R14, TP16, TP17 there; routed the block on B.Cu (SYS feed 1.2 mm from the trunk's via at (166.0, 98.3) along the key-row gap; +5V 0.8 mm round the edge slot into J5 pad 1; EN through one via on In2 to R14/TP17). All vias outside the keypad no-via areas. Small group `PI_BOOST` (one block; dissolve freely). DRC: 0 errors, parity 0, 0 footprint errors; block nets all connected; 312 unconnected (later stages, incl. PI_EN → PB0); silkscreen 161 warnings (stage 9; 152 before). **Worth a look ★** in KiCad before stage 3: the block is new power-stage copper. `place/place_main.py` table updated to the new positions.
- 2026-11-29: **SYS trunk widened for the Pi** (one-off KiCad Python): the In3 section from the charger vias (y 150) to U8's tap (166.0 / 166.9, 98.3) is now 3.4 mm at x 166.7 (x 165.0–168.4; was 2.0 mm at x 167.4). It grows leftward under the SW*4 key column, where vias are banned anyway, so the via room in the column gap is unchanged; its right edge stays 0.3 mm from the GND via at (169.0, 143.05). Estimate (scaled from the 47 mΩ solve): that section ≈ 31 → 18 mΩ, so the drop to U8 at 1.6 A in (1 A to the Pi) ≈ 50 → 29 mV, at 2.5 A ≈ 78 → 46 mV; charger → buck ≈ 47 → 34 mΩ. Above y 98.3 (buck only) stays 2.0 mm; the 1.2 mm B.Cu feed to L3 is unchanged. The gap in In2's reference plane between y 98 and 150 is now 3.4 mm wide (slow nets only, as before). DRC unchanged: 0 errors, parity 0, 312 unconnected, silkscreen only.
- 2026-11-29: **Pi power self-hold** (BOM_DRAFT correction 12; REV1_SCOPE "Changes after the freeze"). Schematic: `schgen/pi_hold.py` (R27 10 k PI_HOLD → PI_EN, J8 copper-only pad; ERC 0). Board: `schgen/addpcb.py`, then `route/pi_hold.py` (run once): J8 at (182.1, 135.74) continuing J5's row, R27 at (182.4, 138.4) on B.Cu; PI_HOLD J8 → R27 0.25 mm B.Cu; PI_EN R27 → via (180.2, 137.6) in the key-row gap → 0.2 mm In2 up x 180.2 → the PI_EN via beside R14. Zones refilled. DRC: 0 errors, parity 0, 312 unconnected (unchanged: both new nets complete); new warnings only the expected J8/J5 courtyard overlap and silkscreen. No group.
- 2026-11-29: **USB protection reviewed for stage 3** (`IC_GUIDE.md` §7 rewritten as a subsystem). Found before routing: U6's channel order doesn't match J2 (CC1 crosses D±, and the J2–U6 segment is inside SW103's no-via area, so it can't hop layers); U6's NC pins are on `unconnected-` nets, so flow-through tracks would be DRC shorts; R16/R17 and TP21/TP22 are on the wrong sides. Proposed fix in the stage 3 row; waiting for the user's decision. No board changes.
- 2026-11-29: **U6 fix applied** (user approved). Schematic `usb_c.kicad_sch` edited in place: CC1 ↔ D+ labels swapped between pins 1 and 4, NC pins 10/9/7/6 wired to pins 1/2/4/5, no-connect flags removed (ERC 0). Board: U6 pad nets set to match (KiCad Python), R16 ↔ R17 and TP21 ↔ TP22 swapped (also in `place/place_main.py`). DRC (zones refilled): 0 errors except the known J8/J5 courtyard overlap, parity 0, 316 unconnected (312 + the four NC pads now on signal nets), silkscreen warnings only. Next: stage 3 ★.
- 2026-11-29: **USB pair checked before stage 3** (no board changes). Field solver `route/usb_impedance.py`: 0.15/0.16 on B.Cu = 96.5 Ω bare, 91–94 Ω with mask (the IPC-2141 figure above was ≈ 7 Ω low); In2 needs 0.12/0.20 (≈ 95 Ω). In4 is one solid fill, no gaps. Length limit ≤ 1 ns connector → MCU [USB2 §7.1.16] ≈ 175 mm vs 100–120 mm expected. Found: C8 (VCAP) blocks the D± escape at U1 pins 70/71 (stage 3 row). IC_GUIDE §10's USB row corrected (it said 0.2 mm and ≤ 50 mm, from before the stackup and placement). Next: stage 3 ★.
- 2026-11-29: **WRX damping option added** (user decision; REV1_SCOPE "Changes after the freeze"). Schematic `mcu.kicad_sch` edited in place by `schgen/wrx_damp.py` (U1 pin 86's label becomes the local net FMC_NWE; R28 33 Ω and copper-bridged solder jumper JP2 in parallel from FMC_NWE to WRX); board synced by `schgen/addpcb.py` (+2 footprints, U1.86 re-netted) and placed by `place/place_wrx.py`. First spot (126, 54.2) was under the top-left screw head (hole at 127.5, 52.1), so both moved right of it. ERC unchanged (1 excluded VCAP warning); DRC: same violation count as before, +3 unconnected (the new, unrouted links), parity 0.
- 2026-11-30: **CSX pull-up R29 added** (user decision after the datasheet re-check; REV1_SCOPE "Changes after the freeze", BOM correction 14). Schematic `mcu.kicad_sch` edited in place by `schgen/csx_pullup.py` (R29 10 k, +3V3 → CSX global label); board synced by `schgen/addpcb.py`; placed by `place/place_csx.py` at (137.0, 52.6) on B.Cu, right of R28, +3V3 pad 3.8 mm above R8's +3V3 pad; R28's reference moved to (133.5, 54.15) to clear it. ERC 0; DRC identical to before apart from R29's 2 unrouted links (the only courtyard error is still J8/J5), parity 0. Stage 5: route R29 pad 1 to R8 pad 1 on B.Cu and pick up pad 2 from the CSX run.
- 2026-11-30: **U1 fan-out check** (no board changes; `route/check_fanout.py`, `route/check_fanout_route.py`; see Stage 0 "U1 fan-out check"). 90 pins need a via; 537 legal sites at 1.1 mm pitch round U1. B.Cu escape: 89/90 as is (failures always in pins 52–62, the SW21 corner), 90/90 with J1 removed, 90/90 as is at 0.75 mm pitch. Recommendation: drop J1. Next: stage 3 ★ (USB-C).
- 2026-11-30: **J1 (Tag-Connect) removed** (user decision after the fan-out check; REV1_SCOPE "Changes after the freeze"). Schematic `mcu.kicad_sch` edited in place by `schgen/drop_j1.py` (symbol, its SWDIO/SWCLK/NRST/SWO label stubs, +3V3/GND symbols, lib symbol, sheet note line); ERC unchanged (1 excluded VCAP warning). Board: footprint deleted with KiCad Python (no copper was on its pads), `place/place_main.py` updated. SWD, SWO and NRST now go U1 → J6 only. DRC (zones refilled): 0 copper errors, the only courtyard error still J8/J5, parity 0, 315 unconnected; silkscreen warnings only. `route/check_fanout_route.py` on the edited board: **90/90 pins fanned out** at 1.1 mm via pitch (round 4), 268 spare sites. Next: stage 3 ★ (USB-C).
- 2026-11-30: **stage 3 done, waiting for user review ★** (`route/route_usb.py`; see Stage 3). D± escape decided: C8 turned 180° in place (VCAP pad to pin 73), via pair at pins 70/71, 0.127/0.193 mm on In2 (93.4 Ω by `route/usb_impedance.py`; 0.12 mm is under the board's 0.127 mm minimum) down the left-edge strip, B.Cu 0.15/0.16 mm the rest; ≈ 117 mm, skew 1.0 mm. J2 → U6 → Rd → TP21/TP22 routed with no vias; D− join under J2's body; R16/R17 turned 270°. `USB_IN3_KEEPOUT` rule area on In3. Fan-out re-check: 90/90 at 1.1 mm (252 spare sites). DRC: 0 errors apart from the J8/J5 courtyard overlap, parity 0, 291 unconnected (315), 164 silkscreen warnings. Next: user review of stage 3 (five points under "For review"), then stage 4.
- 2026-11-30: **stage 3 independent review** (re-checked DRC, reference planes every 0.1 mm along both lines, clearances, lengths, corner angles): good enough as routed; one change, a **GND stitching via at (116.1, 76.2)** beside the B.Cu ↔ In2 via pair (nearest GND via was 11 mm away), added in `route/route_usb.py` and re-run. Copper diff against the previous commit: that via only. DRC: 0 errors apart from J8/J5, parity 0, 291 unconnected (unchanged); reference planes unbroken apart from the via clearances; via ≥ 0.56 mm from the pair; fan-out 90/90 at 1.1 mm (251 spare sites). Noted, kept: U6's GND reaches its vias through ≈ 4.5 mm of 0.3 mm trace (SW103 bans vias); 90° corners at (125.6, 78.2) and the lower via pair (no effect at 12 Mb/s). Still waiting for the user's review in KiCad.
- 2026-11-30: **stage 3 ★ reviewed by the user**: accepted as routed (all five "For review" points). `route/route_usb.py` stays re-runnable for the J2 case-opening check. Next: stage 4.
- 2026-11-30: **stage 4 done** (`route/route_mcu_core.py`; see Stage 4). All VDD/VSS pins to their caps and the planes (C3 180°, C4/C5/C7/C12 270°), VDDA chain with a local VSSA return, VCAP 48 ↔ 73 on In3 under the pad column, BOOT0 → R1 and → JP1 on In2, SWD/SWO/NRST/USART1 → J6 (In2 and In3 lanes under the pin 51–72 pad column, row-gap vias at J6). J7 moved to stage 8; no MCU LED exists. `route/check_fanout.py` now treats a pin whose pad already has a track as done. DRC: 0 errors apart from J8/J5, parity 0, 240 unconnected (291); fan-out of the 68 remaining pins 68/68, 251 spare sites. Next: stage 5 (FMC display bus).
- 2026-11-30: **stage 5 part 1** (`route/route_fmc.py`; see Stage 5): J4 end done. Each of pads 14–45 has a B.Cu stub to its own via in a two-row strip in the key-row gap below J4 (signals, interleaved GND and +3V3; WRX between GND on both sides). GND pads 1–13 have a bar with two vias, pad 50 joins C37's GND copper, and the R28/JP2 and R29–R8 links are drawn. NWE runs U1 → R28 on B.Cu in the single lane under the top-left screw head. DRC: 0 errors apart from J8/J5, parity 0, 211 unconnected (240), 22 expected dangling-via warnings; fan-out of the 67 remaining U1 pins 67/67. **The U1 side is not routed:** the experimental `--route-u1` router jams on the inner-layer exits from U1's bottom-left corner (about 11 of 22 nets). Next: the user picks one of the three options under Stage 5 "Open".
- 2026-11-30: **stage 5 done** (U1 side by Freerouting, user's choice; `route/route_fmc_fr.py`, SES `route/fmc_u1.ses`; see Stage 5 "U1 side"). Nine Freerouting runs; the DSN edits each fix one failure (B.Cu wired into J4, edge clearance, via size, +3V3 islands on In3, other pins' escapes). All 22 FMC nets connected, 215 tracks + 29 vias. DRC 0 errors apart from the known J8/J5 courtyard overlap, parity 0, 188 unconnected (211). **Open for stage 8:** 9 U1 pins fail the fan-out check (listed in Stage 5). Next: stage 6 (QUADSPI).
- 2026-12-01: **stage 7 keypad matrix routed** (`route/route_keypad.py`; see "Stages 6–8"). Freerouting can't reach the custom key pads (it splits them into a core pin + netless tiles), so each pad got an F.Cu port stub and the matrix is routed by a small grid router: 81 links, 559 tracks + 68 vias. QSPI test pads TP23–TP28 moved next to U5 (`place/place_stage8.py`). New: `route/route_rest_fr.py` (stages 6/8 Freerouting driver, parallel variants), `route/check_routed.py`. DRC 0 errors apart from J8/J5, parity 0; unconnected 103 (188): the 15 key nets' U1 ends and the stage 6/8 nets. Next: stages 6 + 8 (`route_rest_fr.py`, round s1–s3 running).
- 2026-12-01: **stage 6 QUADSPI routed** (`route/route_qspi.py`, grid router moved to `route/gridroute.py`; see "Stages 6–8"). Freerouting (q1–q3) connected QSPI but at 50–69 mm for CLK; the scripted CLK is 37.7 mm U1 → U5, B.Cu, no vias. TP23 moved beside the CLK route. Freerouting DSN now keeps out of the B.Cu/In2/In3 power pours (it had routed through VBUS/PMID: it treats pours as planes). DRC 0 errors apart from J8/J5, parity 0, 90 unconnected (103). Next: stage 8 (`route_rest_fr.py --sets=rest`).
- 2026-12-01: **stage 8 in progress** (see "Stage 8 (in progress)"). Freerouting alone stalls at ≈ 26–30 unrouted (U1 south and lower-left pins, J7 spares). Fixed: DSN power-pour keepouts. Tried: escalation 2 (CC-sense parts moved: worse, rejected); escalation 3 preview (no J7 spares: 6 left after the new grid finisher `route/route_rest_grid.py`); escalation 4 preview (key rows onto south-side spare pins, w1–w3) running. Nothing imported on the real board yet.
- 2026-12-01: **escalation 3 applied** (8 J7 spares disconnected in the schematic, board synced, parity 0) and `route_qspi.py` gives the U5 block's power pads plane vias first. **Escalation 5 works:** FMC + stage 8 re-routed together (y3) leaves nothing but the J7 spares; the J7-only pass (j2) fits 7 of them. Next: import y3 + j2 on the board (stage 8 commit).
- 2026-12-01: **stage 8 routed; every net connected** apart from stage 9 items. FMC U1 side re-routed with stage 8 (escalation 5, run y3), 7 J7 spares by run j2, leftovers and dangling trims by `route_rest_grid.py`. DRC 0 errors apart from J8/J5, parity 0, unconnected 0 (+ stage 9), no islands, no dangling vias, WRX ≥ 0.402 mm, QSPI_CLK 37.7 mm. Next: stage 9 (clean-up, silkscreen; narrow the VBAT sense feed).
- 2026-12-01: **stage 9 started** (`route/route_stage9.py`): J4's right mounting pad tied to GND through a plane via; VBAT → R20 sense feed narrowed to 0.25 mm. DRC 0 errors apart from J8/J5, parity 0, unconnected 0 apart from J3's mounting pads.
- 2026-12-01: stage 9: J3's mounting pads moved to GND (schematic `schgen/j3_mp_gnd.py`) with plane-via stubs; J8/J5 courtyard overlap allowed by a `.kicad_dru` rule. **DRC 0 errors, unconnected 0, parity 0**; 160 silkscreen warnings left.
- 2026-12-01: **stage 9 done.** Silkscreen by `place/silk.py` (141 labels shown, 33 hidden; board name and title block rev 1); J5/J8 outline overlap allowed by a pair rule. **DRC 0 at every severity, unconnected 0, parity 0**; local DFM check within JLCPCB 6-layer limits. Left: the user's look at the charger control lines, then order prep (REV1_SCOPE).
- 2026-12-01: **order files generated** (`route/make_fab.sh` → `fab-outputs/rev-1/`, `ORDER.md`): ERC/DRC clean, F.Paste empty, BOM 37 lines / 84 parts = CPL, all on the back. J5 (hand-wired Pi pads) was missing `exclude_from_pos_files` (J8 had it; BOM_DRAFT said both): flag added, no copper change. Stock refreshed (PRICING.md). Still open: the user's look at the charger control lines (and the Pi boost block if not yet looked at); re-run the script after any change.
- 2026-12-01: **stale zone fill fixed, order files regenerated.** The whole-board review found the fill stored in the board predating two stage-9 GND vias, (154.2, 155.8) and (157.0, 91.9): the In3 +3V3 fill covered them, a GND/+3V3 short in the committed gerbers. `make_fab.sh` hid it by running DRC with `--refill-zones` and then plotting the stored fill. Zones refilled and saved (fill-only diff, plus small B.Cu/In2 fill changes); `make_fab.sh` now runs DRC on the stored fill and keeps `ORDER.md`. Also TS divider → 68 k / 100 k (BOM correction 15), values only. DRC 0 at every severity on the stored fill, unconnected 0, parity 0.
- 2026-12-01: **SYS caps C22/C23 → 22 µF 0805** (BOM correction 16), hand edit through the `pcbnew` API: C22 kept at U2, C24 down 0.37 mm, C23 above L1 on the In3 SYS trunk (SYS via at (165.45, 147.35), GND track to (169.0, 143.05)); SYS/GND pours reshaped; L1 label moved. Patch x 162.8–169.2, y 143–157. DRC 0 at every severity on the stored fill, unconnected 0, parity 0; order files regenerated.
