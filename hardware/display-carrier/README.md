# Display carrier (rev A)

A small board that holds the ER-TFT028A2-4 panel (ILI9341, 240 × 320) on the TI-81 case's two display posts, and carries its signals to the STM32H743 main board over a 50-pin FFC (the same connector part as the panel's J1). It has no active parts: two connectors, the interface-mode straps, decoupling and a reset pull-up. Case dimensions are in [`../enclosure/CASE_MEASUREMENTS.md`](../enclosure/CASE_MEASUREMENTS.md). MCU pins are in [`../h7b0-board/PIN_PLAN.md`](../h7b0-board/PIN_PLAN.md).

**FROZEN (2026-11-30): rev A has been sent to JLCPCB for manufacture.** Don't change anything in this folder's design files (`.kicad_sch`, `.kicad_pcb`, `route/*.py`, `fab-outputs/rev-A/`) and don't re-run `route/outline_carrier.py`, `route/route_carrier.py` or `route/make_fab.sh`: they would make the files disagree with the boards being built. Any change goes into a **new revision (rev B)**, which means a new order. Collect candidate changes in [Rev B parking lot](#rev-b-parking-lot). The FFC pinout (J2) is now fixed in copper: the main board's J4 must match it (J4 pin n = carrier pin 51 − n), or be fixed through the cut links JP1–JP22. The rev A design is git tag `display-carrier-rev-A`.

**Status (2026-11-27):** schematic done (ERC 0); outline, slot, holes and placement done; **routed** ([Routing](#routing)): DRC at every severity gives 0 violations, 0 unconnected and 0 parity issues. Both connectors checked against the XUNPU drawing and JLCPCB on 2026-11-27. **2026-11-28:** J2 changed to the 50-pin FPC-05F-50PH20 (same part as J1, one BOM line, one Extended feeder fee); pins 1–40 unchanged, 41–50 GND; re-routed, DRC still 0 at every severity. Next: the 1:1 paper test fit (open item 4). **2026-11-28 (later):** keypad end re-drawn from the original TIETL board ([Outline from the TIETL](#outline-from-the-tietl-2026-11-28)): horns around the holes, two notches for the main board's top screws, corner cuts; DB10–DB15 re-routed round the left notch; DRC 0 at every severity, parity 0. **2026-11-28 (slot):** the tail slot was lengthened to 28.5 mm with square ends ([Slot clearance](#slot-clearance-2026-11-28)); DB15–DB7 now hop round the notch; DRC 0 at every severity, parity 0. **2026-11-29 (cut links):** every bus line and RESX now passes a copper-bridged solder jumper (JP1–JP22), so the FFC pinout can be re-wired by hand if the main board's J4 order changes ([Cut links](#cut-links-2026-11-29)); they replace probe pads TP1–TP22. DRC 0 at every severity, parity 0.

## Board

| Item | Value |
|---|---|
| Size | 70.47 × 55.72 mm (keypad edge at bay y 56.72); 1 mm radius on the top corners; keypad end from the TIETL (see below) |
| Stackup | 2 layers, **1.0 mm** thick (the post end of the bay has little depth), GND pour on both layers |
| Parts | All on F.Cu (one side for SMT assembly). F.Cu is the side **facing the back of the calculator**; the panel lies against B.Cu |
| Mounting | H1/H2, 2.2 mm NPTH, 63.02 mm apart centre to centre, at the case posts |
| FPC tail slot | 2.5 × 28.5 mm routed slot (x 17.05–19.55, y 18.7–47.2), square ends with r 0.5 corners |

**Coordinates.** The board is drawn in bay coordinates, **seen from the back of the calculator** (that is, looking at the component side with the back shell off). The grid and aux origin are at the top-left corner of the bay interior: x runs across the bay (0 to 74.47), y runs from the top inner wall toward the keypad. The bay walls and the panel outline are drawn on User.Drawings for reference. Seen from the back, the panel's FPC end is on the **left**.

## How the panel tail reaches J1

The tail (26.7 ± 0.5 mm, contacts on its front face) folds flat behind the panel as the datasheet intends. It runs about 15.7 mm in from the panel edge, passes through the slot, then turns **back toward the panel edge** (a U-turn) along the carrier's back and into J1. After that U-turn the contacts face the board, so J1 is a **bottom-contact** ZIF.

| | x (mm, bay coords) |
|---|---|
| Panel FPC edge | 2.59 |
| Carrier left edge | 3.00 (clears the fold) |
| J1 | signal pads at 9.51 (8.9–10.1), body to 15.11, **mouth at 15.11 facing the slot** |
| Slot | 17.05 – 19.55 |

**J1's mouth is on the side opposite its solder pads**, next to the mounting tabs (XUNPU drawing FPC-05F-NPH20, kept locally at `_reference/datasheets/XUNPU_FPC-05F-NPH20.pdf`: tails along one edge, hinged lid and latch ears along the other). With the mouth facing the slot, pad 50 is at the top.

**Wrong (found 2026-12-19, see [Rev B parking lot](#rev-b-parking-lot)):** the stiffener sits at y 20.2–45.7 (4.50 mm from the panel's bottom edge per the datasheet drawing), with panel pin 1 at the top (y = 20.7). The drawing's 4.50 is (45.90 − 36.90) / 2; the tail is **centred** on the module, so the stiffener is at y 12.35–37.85 and pin 1 at y 12.85. The folds run parallel to y, so each conductor keeps its y position. Panel pin 1 therefore lands on **J1 pad 50**, and the schematic maps **J1 pad n = panel pin 51 − n**. The schematic labels show the panel pin number next to each J1 pin. The tail's ±0.5 mm length tolerance goes into the loop over J1's mouth: the route uses about 25 mm of the 26.7 mm, so the loop is 1–2 mm of slack.

### Why a slot, and not a wrap round the carrier edge (checked 2026-11-28)

The other option is one bigger fold round the panel and the carrier together, into a ZIF near the carrier's left edge. It was checked against the panel drawing (datasheet p. 6) and rejected:

- **The tail has a built-in bend zone, and the slot uses it.** On the tail's back face, from the root out: a wide (45.9 mm) multilayer section that carries components (1.00 mm max), then a narrow "single layer area", then the 3.5 mm stiffener. The datasheet fold sits at the root and lays the component section flat in the back frame's recess, which is why the 2.80 mm folded thickness includes it. With the slot, the U-turn lands ~18 mm from the root, inside the single-layer area.
- **A wrap moves the root bend onto the components.** The fold has to clear ~3.5 mm (from where the tail leaves the panel, near the front glass, to the carrier's back) instead of ~2.5 mm. That makes the arc ~5.5 mm long instead of ~3.9, so it runs into the component section: a bend over parts and multilayer copper.
- **The parts end up on the outside.** After a wrap the tail's components face the carrier's back face. That needs a keep-out at about x 4–12 and y 2–48, so C1–C3 have to move, and it adds ~1.1 mm of height on the back at the post end, where depth is already short ([Depth behind J2](#depth-behind-j2-checked-2026-11-27)).
- **The contacts face away from the board**, so it needs a top-contact ZIF. XUNPU's single-sided part isn't on JLCPCB; the dual-contact FPC-05FB-50PH20 (C2856838) would do, but stock wasn't checked.
- **What a wrap would gain:** no slot and no routing detour round it. J1 would move to about x 21–28 (tip at x ≈ 25, ± 0.5 tolerance, ± ~1 bend), and a loose bend would take up spare length (≈ 2.2 mm from the bay wall). Not enough to outweigh the points above.

## Slot clearance (2026-11-28)

The tail is 25.50 ± 0.10 mm wide where it passes through, and it is pulled against the slot's **left wall** (x 17.05), because it wraps round the 1.94 mm strip between the slot and J1's mouth. The first slot (26.5 mm, full-round ends r 1.25) was only 24.1 mm long right at that wall and about 25.1 mm at the tail's position, so it would have pinched the tail's edges. It also had nothing left for the panel's y position relative to the carrier: the panel butts the top wall, while the posts locate the carrier, so allow about ±0.5 mm.

The slot is now **x 17.05–19.55, y 18.7–47.2** (28.5 mm), with square ends and r 0.5 corners, drawn by `route/outline_carrier.py`. At the left wall it is about 28.1 mm long, so there is **about 1.3 mm a side** around the tail (stiffener at y 20.2–45.7). r 0.5 matches JLCPCB's usual 0.5 mm tool radius, and JLCPCB's ±0.2 mm slot tolerance still leaves about 1.1 mm a side (`../KICAD_CONVENTIONS.md` rule 15). Across the slot, 2.5 mm is plenty: the single-layer part of the tail bends round the 1.0 mm board with a radius of about 0.5 mm.

Lengthening the bottom end by 1 mm took the room of three bus lines between the slot and the left notch, so the hop round the notch now carries 9 lines instead of 6 (see [Routing](#routing)).

## Panel straps (J1)

| Panel pins | Connection | Why |
|---|---|---|
| IM0 = 6 | +3V3 | IM[3:0] = 0001: 8080 16-bit Interface I, D[15:0] |
| IM1–IM3 = 7–9 | GND | |
| VSYNC, HSYNC, DOTCLK, DE = 11–14 | GND | RGB inputs unused ("fix to VDDI or VSS", ILI9341 pin table) |
| DB17, DB16 = 15, 16 | GND | Unused in 16-bit mode ("fix to VSS") |
| SDI = 34 | GND | Serial input unused |
| SDO = 33, touch X+/Y+/X−/Y− = 44–47 | open | Outputs; no touch panel |
| LEDA1–4 = 2–5 | joined to LEDA | The backlight driver is on the main board |
| VDDI, VCI = 40–42 | +3V3, with C1 10 µF + C2/C3 100 nF beside J1 | |
| RESX = 10 | R1 10 kΩ pull-up | Panel stays out of reset if the FFC is unplugged |

## FFC pinout (J2, 50-pin 0.5 mm)

| Pin | Signal | Pin | Signal | Pin | Signal | Pin | Signal |
|---|---|---|---|---|---|---|---|
| 1 | GND | 11 | TE | 21 | DB2 | 31 | DB10 |
| 2 | LEDK | 12 | CSX | 22 | DB3 | 32 | DB11 |
| 3 | LEDK | 13 | DCX | 23 | GND | 33 | GND |
| 4 | LEDA | 14 | GND | 24 | DB4 | 34 | DB12 |
| 5 | LEDA | 15 | WRX | 25 | DB5 | 35 | DB13 |
| 6 | GND | 16 | GND | 26 | DB6 | 36 | DB14 |
| 7 | +3V3 | 17 | RDX | 27 | DB7 | 37 | DB15 |
| 8 | +3V3 | 18 | GND | 28 | GND | 38 | GND |
| 9 | GND | 19 | DB0 | 29 | DB8 | 39 | GND |
| 10 | RESX | 20 | DB1 | 30 | DB9 | 40 | GND |

Pins **41–50 are all GND** (added 2026-11-28 when J2 became the 50-pin part, so pins 1–40 kept their positions and routing).

WRX, the fastest strobe, has GND on both sides. Each group of four data lines is bounded by GND. **The main board's connector must use the same numbering.** Pins 12–17 were reordered on 2026-11-27 (were GND, WRX, GND, RDX, CSX, DCX) so the carrier routes without crossings: this is the order the control lines leave the panel. The main board's J4 sheet was changed to match. Which end is pin 1 at the far end depends on the FFC cable type: same-side contacts (type A) or opposite-side (type B). Pick the cable type once both connectors are placed.

## Parts

| Ref | Part | LCSC | Notes |
|---|---|---|---|
| J1 | XUNPU FPC-05F-50PH20, 50-pin 0.5 mm, flip-top, **bottom contact**, 2.0 mm high, FPC enters on the tab side | C2856813 | Extended. JLCPCB 2026-11-27: 9,729 in stock, $0.27. Footprint and 3D model imported from EasyEDA into `../libs/EasyEDA.*`. Mounting tabs renamed `MP` |
| J2 | XUNPU FPC-05F-50PH20, **the same part as J1** (was the 40-pin FPC-05F-40PH20 until 2026-11-28) | C2856813 | Extended, but shares J1's feeder. Pad 1 kept at the old position, so the connector grew 5 mm to the right (right tab at bay x 52.7–54.7; H2 is at 116 mm abs, well clear). Mouth at the board's bottom edge |
| C1 | 10 µF 0603 X5R | C19702 | Basic |
| C2, C3 | 100 nF 0603 X7R | C14663 | Basic |
| R1 | 10 kΩ 0603 1 % | C25804 | Basic. Placed on the top route near J2 (see Routing) |
| JP1–JP22 | Copper-bridged solder jumpers (cut links), one per bus line and RESX; copper only | — | Excluded from BOM and position files. See [Cut links](#cut-links-2026-11-29) |
| TP1 | GND probe pad, copper only (D1.5) | — | Excluded from BOM and position files (was TP23 until 2026-11-29) |

## Open items before ordering

Rev A was ordered on 2026-11-30, so this list is closed. Item 4 (paper test) now becomes the fit check on the delivered boards; item 5 (FFC length) is settled on the main-board side by placing J4 to fit the stock cable.


1. ~~Check J1's cable-entry side and contact type~~. Done 2026-11-27: the drawing shows the FPC enters opposite the pads, and JLCPCB lists bottom contact. J1 and J2 were rotated 180° to match, and J1's mapping reversed.
2. ~~Check JLCPCB stock~~. Done 2026-11-27: both are in stock (see Parts).
3. ~~**Route the board.**~~ Done 2026-11-27 ([Routing](#routing)).
4. **Do a 1:1 paper print test.** Print F.Cu + Edge.Cuts at 100 %, set the panel on it, and check the slot position against the real tail before ordering.
5. **Check the FFC route and length** from J2 (bottom edge, mouth toward the keypad) to the main board's back, once the main board's top edge is placed. **Estimate (2026-11-28):**
   - **Original cable** (`IMG_4091`, 9081NMB-30C / TI81LCDB-32A, scaled from the main board at ≈ 12.2 px/mm): the flex is ≈ 33 mm long overall and ≈ 34 mm wide. It is bonded ≈ 3.5 mm onto each board, which leaves ≈ 25.6 mm free between the board edges. In the case, the display board lies over the main board's top edge, so that 25.6 mm was a Z-fold or service slack, not the straight distance between the boards.
   - **Our geometry:** the display posts sit in the main board's top-corner notches. The post centres are at about main-board (117.2 / 180.2, ≈ 49.7), so the main board coordinates are x = 185.92 − bay x and y = bay y − 2.0 (main board centred on its A4 sheet, 2026-11-28; before that x = 123.42 − bay x, y = bay y + 63.0), with the main board seen from the front and the carrier from the back. Under that mapping the carrier's keypad edge (since the TIETL outline, 2026-11-28) lands at main y ≈ 54.7, about 7 mm over the main board, as the TIETL does. Keep main-board parts under that strip low. J2's mouth is at main (≈ 146.1, ≈ 51.5) facing +y, and the cable end inside J2 is at y ≈ 46.8. A straight run lies flat over the main board's back.
   - **Shortest stock type-A 50-pin cables:** LCSC lists 50 mm (C2857544, JS05A-50P-050-4-8; length not yet checked on its page) and 60 mm (C18212931, JS05A-50P-060-3-4). Nothing shorter is stocked. So **place J4 to fit the cable**, not the other way round. J4 on the back, mouth toward the top edge, centred at x ≈ 146.1 (sheet coordinates; was written as 83.6 / y 157 / 167 in the neo81-v1 frame before the board was centred on 2026-11-28). For the 50 mm cable, J4's mouth goes at y ≈ 92 (cable end ≈ 96.8 minus 1–2 mm of slack). For 60 mm, it goes at y ≈ 102. J4 is placed now at (146.19, 96.2), which fits the 50 mm cable: check the mouth edge against this when routing stage 5 runs. Stock (LCSC, 2026-11-28): 50 mm 290, 60 mm 895, both type A. Check this against the battery-recess floor; J4 is only 2.0 mm tall.
7. **Order files** (2026-11-29; the Gerber zip, BOM and CPL are now attached to the `display-carrier-rev-A` release): `fab-outputs/rev-A/` (gerber zip, BOM, CPL, and `ORDER.md` with the JLCPCB options and the J1/J2 orientation check), made by `route/make_fab.sh`, which checks ERC and DRC first. Re-run it after any board change.
6. ~~**Check the depth behind J2.**~~ Done 2026-11-27 from the drawing and the teardown photos: **J2 stays at the post end. It probably fits, but that isn't proven.** Details in [Depth behind J2](#depth-behind-j2-checked-2026-11-27) below. Settle it with a clay test on the first fit, or thin the back shell locally.

## Outline from the TIETL (2026-11-28)

The keypad end copies the original version-B display board (`TIETL`), measured from `IMG_4987` and `IMG_4988` (`_reference/TI-81 Stuff/disassembly/`) against the ruler in the photo (16.08 px/mm); the TIETL's own holes come out 63.25 mm apart, within 0.4 % of the caliper's 63.02. Drawn by `route/outline_carrier.py` (run it before `route_carrier.py`).

| Feature | TIETL (photo) | Carrier |
|---|---|---|
| Keypad edge past the hole line | 5.0–5.1 mm, straight across the whole width | **5.0** (bay y 56.72; was 2.0, which left only 0.9 mm of board outside each 2.2 mm hole) |
| Screw notches | Two U-notches, ≈ 4.2–5.1 mm wide, reaching to the hole line, ≈ 42 mm apart | **4.8 mm wide, r 2.4, to the hole line**, centred on the main board's two top screws (main x 127.5 / 169.85 → **bay x 58.415 / 16.065**, 42.35 apart). The TIETL lies over the main board's top edge, and these notches clear the screw heads; our carrier overlaps the same screws, so it needs them too |
| Outer corners | Concave cut, ≈ r 3, centred on the body corner | r 3.0, centred at bay (0.5, 56.72) and (73.97, 56.72) where the TIETL's corners would be. Our sides are narrower (3.0 / 73.47 vs 0.5 / 73.97), so the left cut is only a sliver |
| Mounting holes | 2.2 mm, brass ring on one side | unchanged: 2.2 mm NPTH, 63.02 apart (caliper), bay y 51.72 |

The earlier version-A display board (`TI81LCDB-32A`, the larger board in the photos) has a different shape: a 65.6 mm-wide tongue reaching 17.9 mm past its holes, and holes about 64 mm apart. It isn't used here.

**Re-route for the left notch:** under the slot, the notch leaves room for 12 bus lines (y 47.775–51.075, 0.5 mm from both the slot's bottom end at y 47.2 and the notch). The nine outermost lines (DB15–DB7) hop to F.Cu: on B.Cu they go down and fan to a 0.6 mm pitch (DB15–DB10 fan left, DB9–DB7 right), then vias at y 54.4 / 55.2 left of the notch (x 8.0–12.8) take them to an F.Cu corridor at y 48.6–51.0 over the notch. Vias right of the notch (x 19.3–24.1) bring them back to B.Cu, where they run below the band (y 51.375–53.775) to their columns above J2. That adds 18 vias and about 10 mm per line, which doesn't matter against 8080 timing. (It was 6 lines and 15 under the slot until the slot was lengthened, 2026-11-28.)

## Routing

Routed on 2026-11-27 by `route/route_carrier.py` (KiCad's Python API). The script deletes all tracks and vias, moves C1–C3 and R1, draws the route, fills both zones and saves, so a re-run gives the same board. **Edit the script and re-run it rather than hand-editing the copper**, or stop using the script once you start editing in KiCad. Run it from this folder with KiCad's Python: `/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3 route/route_carrier.py`.

**Why it is shaped like this.** The slot (x 17.05–19.55, y 18.7–47.2) sits between J1 and J2, so every line goes round it, above or below. J2's pads can only be reached from above (their other end is under the body). Two things follow, and both are planarity facts that no layer assignment changes:
- the bus has to come in **from below the slot and up under J2**: coming round the top would reverse its order;
- J1 sends the control lines out in the order RDX, WRX, DCX, CSX, TE, so J2 pins 12–17 were reordered to match (FFC table above). This was the only pin change.

| Group | Layer and path |
|---|---|
| **Bus**: DB0–15, RDX, WRX, DCX, CSX, TE (21 lines) | 0.15 mm on a 0.3 mm pitch. F.Cu fan-out **under J1's body** to a column of 21 vias at x 16.2 (between J1's mouth and the slot, under the tail); **B.Cu** left, down, and under the slot (y 47.8–53.8; DB15–DB7 hop to F.Cu round the left notch); up to y 38.2 above J2 (0.8 mm pitch) and on to the cut links ([Cut links](#cut-links-2026-11-29)); from each link's pad 2, F.Cu back down and fan-in to J2 pins 11–37. J2 pins 38–50 (GND) join a bar under the body to the right mounting tab. J2's interior GND pins (14, 16, 18, 23, 28, 33) run up between the bus columns into the F.Cu pour, with a stitching via each |
| **LEDK, LEDA, +3V3, RESX** | F.Cu round the **top** of the slot: out of J1's left side, up the left edge, across the top edge, down to J2 pins 2–10. LEDK, LEDA and +3V3 are 0.3 mm (backlight ≈ 80 mA). R1 (RESX pull-up) sits on the +3V3 and RESX lines at x 31.2, y 30; RESX then passes its cut link JP6 |
| **+3V3 to VDDI/VCI** (J1 9–11) and C1–C3 | B.Cu jumper at x 7.65 from the J1 45 (IM0) line down to C1. C1–C3 moved to x 6, y 39.0–42.4, rotated so pad 1 (+3V3) faces J1 |
| **GND** | Pour on both layers, stitching vias, and short bars that join each run of J1/J2 GND pads to a via or a mounting tab |

**Trade-offs to know about:**
- **F.Cu tracks run under J1's body** (the fan-out). They are under solder mask; the XUNPU drawing shows no keep-out. This is the only way past the slot with J1 2.6 mm from the board edge.
- **B.Cu carries the 21-line bus**, against the panel back. It is under solder mask, like the GND pour that was already there. If the panel's back frame is bare metal, put a strip of Kapton on it at the paper test.
- The bus reference plane is broken in places (under J1 and under J2 the F.Cu above the B.Cu ribbon is mostly tracks). On the carrier the bus traces are 46–114 mm long (WRX 56 mm; DB15 is the longest), well under a nanosecond of delay against 8080 strobes (t_WC ≥ 66 ns), so this is acceptable on a 2-layer board. If edges ring, slow the FMC timing (IC_GUIDE §8).

## Cut links (2026-11-29)

**What they are for.** The FFC pinout is a contract with the main board, which is still being routed. If J4's order ever has to change after the carriers are built, the carrier can be re-wired by hand rather than re-spun. Every 8080 line (TE, CSX, DCX, WRX, RDX, DB0–DB15) and RESX passes through a **copper-bridged solder jumper** JP1–JP22 (`Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm`, the same footprint as the main board's JP2). Pin 1 is the panel side (net `X`), pin 2 the FFC side (net `X_FFC`, which is what J2 connects to). As built, the bridge joins them. They replace the old probe pads TP1–TP22: the jumper pads are the probe points now. The GND probe pad is TP1 (was TP23), at (62.0, 25.0), D1.5. All of it is copper only: no BOM or CPL lines.

**How to re-wire a line.** Cut the bridge between the two pads with a sharp knife and check with a meter that the pads are open. Then solder a 30 AWG (wire-wrap) wire from the line's pad 1 (the north pad, nearer the top edge) to the pad 2 (south pad) of the J2 pin it should now drive. Example: if J4 swaps DB3 and DB4, cut JP10 and JP11, wire DB3 pad 1 → DB4 pad 2 and DB4 pad 1 → DB3 pad 2. Keep the wires short and flat, and don't run a re-routed WRX alongside data lines.

**What they can't fix.** Mechanical problems (slot, tail, outline, holes, J2 height) and a misplaced or wrongly rotated part. A fully mirrored FFC pinout doesn't need them: use the other cable type (A ↔ B). LEDK, LEDA and +3V3 have no links (0.3 mm lines; a swap there is unlikely).

**Layout.** Drawn by `route/add_cutlinks_sch.py` (schematic, run once), `route/add_cutlinks_pcb.py` plus `../h7b0-board/schgen/addpcb.py` (footprints and nets, run once), and placed and routed by `route/route_carrier.py`.

- **Bus lines (JP1–JP5, JP7–JP22):** jumpers rotated 270° (pad 1 north), 1.27 mm apart line to line in J2 order (TE at x 34.0 … DB15 at x 59.4), in two staggered rows: even lines centred at y 29.75, odd lines at y 25.4, so each line runs up between the pads of the other row. From its bus column at (X, 38.2) above J2, each line takes the old test-pad branch path (up, 45° to the right, up) **on both layers**: F.Cu carries the FFC side from J2 to pad 2; B.Cu carries the panel side on under the jumper to a via 1.75 mm north of the centre, and a short F.Cu stub drops onto pad 1. The via row above J2 is gone for the signal lines (the GND slot vias at y 37.3 stay).
- **RESX (JP6):** on its vertical at x 31.985, centred at y 33.5, between R1 (which stays on the panel side, so the panel is still held out of reset with the FFC unplugged) and J2.
- **Labels:** each jumper's Value (the net name) on the silkscreen; lower row below its jumper, upper row above its via.

**Signal integrity.** With the bridges intact, each line gains the branch out to its jumper and back (up to ≈ 25 mm), and the panel and FFC halves of a line run stacked on the two layers over that stretch. The longest line is still under ≈ 140 mm, well under a nanosecond against 8080 strobes (t_WC ≥ 66 ns); the old probe branch was a ≤ 12 mm stub, which a bridged jumper no longer leaves. A re-wired line adds a 20–30 mm wire. Acceptable at these edge rates; if edges ring, slow the FMC timing (IC_GUIDE §8).

DRC after the change: 0 at every severity, 0 unconnected, parity 0; ERC 0.

## Depth behind J2 (checked 2026-11-27)

**Stack at the post end**, measured from the lip the panel rests on: panel 2.80 (datasheet) + carrier 1.00 + J2 **2.00** (XUNPU drawing FPC-05F-NPH20, side view: "2.00") = **5.8 mm**. The front shell has only ~3.3 mm from the seam down to the lip there (photo estimate, CASE_MEASUREMENTS "Incline"), so **J2's top reaches ~2.5 mm past the seam into the back shell**.

**What the photos show about the back shell there:**
- `IMG_4146` (back shell, inside): over the display end the floor is **flat and plain**, with no ribs or bosses. The only feature is a foam strip near the top end of the bay, away from the posts.
- `IMG_4386` (front shell, boards fitted): the original `TIETL` display board **lies over the main board's top edge** (the main board's screws show through notches in the TIETL's edge), on the same 2 posts the carrier uses. Both boards carry parts under that flat floor within ~10 mm of the posts: on the TIETL, C11/C13 (SMD tantalum, about 1.6 mm, case size estimated from the photo); on the main board, the U4 QFP and a 47 µF tantalum.

**Verdict:** the back shell already clears ~1.6 mm parts on a display board screwed to these posts. J2 is ~0.4 mm taller than those. And the carrier may sit higher than the TIETL did if the 2.80 mm panel is thicker than the original LCD. Both unknowns are a few tenths of a millimetre, which the photos can't settle. **Keep J2 here.** Moving it to the deep top end would add an FFC run down the side of the carrier and lengthen the cable. If it turns out short:
- **Clay test** (no new caliper session needed): put a pea of Blu-Tack on the original TIETL board over J2's spot (bay x ≈ 37, at the post end), close the case, reopen it and measure the squashed thickness. It needs to be ≥ 2.0 mm plus any lift from the thicker panel.
- **Fix:** thin the back shell's flat floor over J2 (a ~26 × 7 mm patch) with the Dremel. CASE_MEASUREMENTS allows case modifications, and the floor there is plain plastic.

J2's flip lid opens upward, so latch the FFC with the back shell off (normal assembly order).

## Rev B parking lot

Rev A is frozen (ordered 2026-11-30). Anything found at fit check or bring-up that needs a board change goes here, with the reason; none of it is applied to the rev A files.

**Rev B (2026-12-20):** every row below is applied in [`../display-carrier-rev-b/`](../display-carrier-rev-b/README.md) (designed, not ordered). New findings still go here until rev B is frozen.

| Date | Change | Reason |
|---|---|---|
| 2026-12-19 | **Move J1 and the slot 7.85 mm toward the top wall** (centre bay y 25.1, was 32.95): stiffener y 12.35–37.85, J1 pin 50 → panel pin 1 at y 12.85. Re-check the bus route round the slot and the left notch | **Rev A can't take the panel in the case.** Datasheet p. 6 (front and back views, checked by pixel): the tail is centred on the module's 50.20 width. The design read the 4.50 dimension ((45.90 − 36.90) / 2) as the stiffener's distance from the panel edge. On rev A the tail's top 6.35 mm meets solid board above the slot, and its contacts are 7.85 mm off J1's pads. The case model copied the same numbers (`build_freecad.py` `sy0, sy1 = 20.2, 45.7`), so it couldn't catch it. Rev A works on the bench with the tail plugged straight into J1 (first light 2026-12-19). **Checked on a real panel (user, 2026-12-19):** about 12 mm from the module edge to the stiffener, as the datasheet says. The tail's soldered component section makes it rest slightly off-centre and skewed when folded back; it can be pushed straight, but give the slot at least rev A's ~1.5 mm a side (more if the layout allows) and don't count on a perfectly square fold |
| 2026-12-19 | **Room to bend the tail clear of its stiffener** (user, from fitting it on the bench). The slot's left wall is 1.94 mm from J1's mouth, so the U-turn has to be made right at the stiffener's root: hard to do, and it stresses the tail where it is weakest. Aim for ≥ 5 mm of plain film between the last bend and the stiffener, with the stiffener straight and fully in J1 | The U-turn costs twice the slot-to-mouth gap in tail length, and the route had only ~3.8 mm spare (centred panel), so widening the gap there leaves almost nothing. Options to weigh for rev B: (a) **no U-turn**: J1 on the far side of the slot, mouth facing it, so the tail goes straight through: ~6 mm of film between the slot and the stiffener, but the contacts then face away from the board, so J1 must be top- or dual-contact (XUNPU FPC-05FB-50PH20, C2856838, stock not checked); (b) slot closer to the panel edge (no closer than the tail's 45.9 → 25.5 narrowing at 13.2 mm from the root, plus margin) to buy length for a longer U-turn run; (c) a wrap round the carrier edge (rejected 2026-11-28, see above). Measure on a real part first: how much stiffener stays outside J1 when latched |
| 2026-12-19 | **Drop the cut links JP1–JP22** (user); keep TP1 (GND probe pad). Route each bus line and RESX straight into J2 | They were insurance against J4's order changing after the carriers were built ([Cut links](#cut-links-2026-11-29)). J4 is fixed, and first light (2026-12-19) showed the pinout right: the panel answers and draws. Without them, each line loses a detour of up to ~25 mm, with its panel and FFC halves stacked on both layers, and the area above J2 (x 31–60, y 23–32) frees up. With J1 and the slot moved up (the entry above), the gap between the slot's end and the left notch grows to ~14.7 mm, against ~6.3 mm for 21 lines at 0.3 mm pitch, so the DB15–DB7 hop over the notch (18 vias) goes too. If J1 goes on the far side of the slot (option a, above), the bus doesn't go round the slot at all |
| 2026-12-02, revised 2026-12-19 | **Centre the active area on the calculator case**, not on the bay (user, 2026-12-19). Move J1 and the slot with the panel: −2.65 mm in bay x if the bay is centred in the case; re-check the outline's left edge against the tail's root bend | The active area is 8.50 / 3.20 from the module's ends, so a module centred in the bay shows the picture 2.65 mm off the bay's centreline (`../enclosure/model/README.md`). The case model assumes the bay is centred in the 80.8 mm case (3.165 mm of wall each side), which **nobody has measured**: caliper the case's outside edge to the bay wall on both sides first. Any offset adds to or takes from the 2.65 mm shift, and the bay has only 2.585 mm of play each side (the shift already needs ~0.3 mm filed off the FPC-end wall). On rev A the shift cut the tail's spare length from ~3.8 to ~1.1 mm |
| 2026-12-20 | **Replace the slot with an open notch, and turn J1 round** (user's preferred answer to the entry "Room to bend" above; option (a) with the slot opened out to the board's left edge). Cut the board away from the left edge to J1's mouth, about the tail's width plus margin, so the tail folds behind the panel, crosses the notch near the panel's back and rises about 1.3 mm in a gentle S into J1. There is no U-turn. J1 sits at the inner end of the notch with its mouth facing the panel edge (−x). Plan: [Rev B build notes](#rev-b-build-notes) | Gives the ≥ 5 mm of free film, takes up the ±0.5 mm tail length and the skewed fold as slack instead of pinching the tail on slot walls, and nothing has to be threaded. With no slot between J1 and J2 the bus no longer has to go round it (the route under the slot and the 18-via hop over the left notch go away). Costs: J1 becomes a top- or dual-contact part (the tail's contacts now face away from the board), the J1 pin mapping changes, the area left of J1 is lost to the notch, and the panel's FPC end is no longer covered by the carrier |

## Rev B build notes

Gathered 2026-12-20 so that a later session can design rev B from here. **Superseded the same day:** rev B is built in [`../display-carrier-rev-b/`](../display-carrier-rev-b/README.md), whose README carries the measurements, the pre-order check and the tests; this section is kept as the reasoning behind it. Rev B applies **every row of the parking lot above**; this section is the order of work and the constraints. Coordinates are bay coordinates ([Board](#board)). Rev A's files stay as built: rev A is git tag `display-carrier-rev-A` and `fab-outputs/rev-A/`.

### Fixed by the main board (frozen, tag `main-board-rev-1`)

- **J2 stays exactly where it is, with the same part, rotation and pinout** ([FFC pinout](#ffc-pinout-j2-50-pin-05-mm)). The main board's J4 and the stock 50 mm type-A cable were placed to fit it (open item 5 above), so moving J2 means a new cable length or a new main board.
- **The keypad end of the outline stays**: H1/H2 (2.2 mm NPTH, 63.02 apart, bay y 51.72), the two screw notches, the corner cuts ([Outline from the TIETL](#outline-from-the-tietl-2026-11-28)). So does the 1.0 mm, 2-layer stackup with all parts on F.Cu.
- The panel straps ([Panel straps (J1)](#panel-straps-j1)) don't change: they are set by the panel, not by the connector.

### Measure first (all on the bench, before any layout)

1. **Bay centring in the case:** caliper case outside edge to bay wall, both sides (parking-lot entry "Centre the active area"). This sets the panel's x, and every x below moves with it (−2.65 mm if the bay is centred).
2. **Where the tail ends, as shipped:** the root fold is made at the factory and is the tail's resting position (user, 2026-12-20): it lies flush against the module's back, with no gap, and the fold sits in the small space where the glass stands back from the plastic edge protection, so it doesn't stand proud of the module's end. Nothing is folded at assembly, so just measure it with a ruler: the module's FPC-end edge to the stiffener's start and to its free end, panel face down. The estimate is bay x ≈ 25 ± 0.5 for the tip at the rev A panel position ([Why a slot](#why-a-slot-and-not-a-wrap-round-the-carrier-edge-checked-2026-11-28), "What a wrap would gain"); the measurement replaces it, and also replaces the `TAIL_EXIT` / `TAIL_RECESS` guesses in `../enclosure/model/build_freecad.py`.
3. **How far the stiffener goes into a latched connector:** latch a tail in rev A's J1 (same connector family) and measure how much stiffener stays outside. Items 2 and 3 set J1's mouth position: put the mouth so the nominal tail has about 1.5 mm of slack (a long tail makes a softer S; a short one can't reach).
4. **Back-shell clearance over the notch:** the tail's soldered component section (near the root, 45.9 mm wide, 13.2 mm long) is no longer under the carrier. Check in the case (clay or the case model) that nothing in the back shell presses on it or on the rising tail.

### Parts

- **J1: XUNPU FPC-05FB-50PH20, dual contact (LCSC C2856838)**, the candidate. Not checked yet: JLCPCB stock and price, height (must be ≤ 2.0 mm, as the post-end depth is unproven, [Depth behind J2](#depth-behind-j2-checked-2026-11-27)), and the drawing's mouth height and insertion depth. Get the datasheet into `_reference/datasheets/` and import the footprint and 3D model from EasyEDA into `../libs/EasyEDA.*` the way rev A's J1 was (see [Parts](#parts)). A top-contact-only part is fine too if JLCPCB stocks one. J1 and J2 no longer share a part number, so that is a second Extended feeder fee.
- **Drop JP1–JP22**, keep TP1 (parking-lot entry). C1–C3 and R1 are unchanged; keep C1–C3 next to J1's VDDI/VCI pins (panel pins 40–42).

### Schematic

- **The J1 pin mapping changes.** Rev A is J1 pad n = panel pin 51 − n because the U-turn turns the tail over. With no U-turn the tail isn't turned over; expect **pad n = panel pin n**, but work it out from the new part's drawing (which side pad 1 is, which way the contacts face) and the panel datasheet p. 6, and write the reasoning here as rev A did ([How the panel tail reaches J1](#how-the-panel-tail-reaches-j1)). Getting this wrong mirrors every panel line.
- Panel pin 1 is at bay y 12.85 and the stiffener spans y 12.35–37.85 (tail centred on the module; first parking-lot entry), plus the x shift from measurement 1.

### Board

- **Notch:** from the left edge to J1's mouth, in y the stiffener's 12.35–37.85 plus at least 1.5 mm a side, more where the layout allows (the tail rests skewed). Put r 0.5 on the inner corners (JLCPCB tool radius, `../KICAD_CONVENTIONS.md` rule 15). If the two arms either side of the notch turn out too thin, or the left-edge power route needs the board, a closed window from about x 12 (where the tail narrows) to J1's mouth gives the same bend room; the user prefers the open notch.
- **Routing:** with nothing between J1 and J2, the bus can run directly from J1's pads (on the +x side, opposite the mouth) to J2 pins 11–37 from above. **Check planarity first**: rev A had to come in under the slot to keep J1's order matching J2's ([Routing](#routing), "Why it is shaped like this"), and the new pin mapping reverses J1's order. If the orders run opposite, the bus has to wrap round one end, as rev A did. LEDK/LEDA/+3V3/RESX to J2 pins 2–10 as before, at 0.3 mm for the backlight lines.
- **Scripts:** `route/outline_carrier.py` and `route/route_carrier.py` encode rev A's slot geometry; rev B needs a rewrite of both, or hand layout in KiCad (then stop using the scripts). `route/add_cutlinks_*.py` and `route/add_testpoints_sch.py` are rev A history and don't apply.

### Afterwards

- Update the case model: `../enclosure/model/build_freecad.py` has the wrong stiffener position (`sy0, sy1 = 20.2, 45.7`, should be 12.35–37.85) and models the slot and U-turn.
- Rewrite the sections above that describe the slot (Board table, How the panel tail reaches J1, Slot clearance, Routing, Cut links) for rev B, check DRC at every severity, then follow the ordering process rev A used (`route/make_fab.sh`, output to `fab-outputs/rev-B/`, a `display-carrier-rev-B` tag at order, and freeze it).
