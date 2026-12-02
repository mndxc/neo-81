# Display carrier rev A: JLCPCB order

> The Gerber zip, BOM and CPL this note describes are attached to the GitHub release `display-carrier-rev-A` (they are git-ignored here). This file is the record of how they were ordered.

Generated 2026-11-29 by `route/make_fab.sh` (run from `hardware/display-carrier/`; it checks ERC and DRC first). Re-run it after any board change, and never edit these files by hand.

| File | Upload to |
|---|---|
| `GERBER-display-carrier.zip` | PCB order: "Add gerber file" (gerbers + PTH/NPTH Excellon drill) |
| `BOM-display-carrier.csv` | PCBA step: BOM |
| `CPL-display-carrier.csv` | PCBA step: CPL (pick and place) |
| `gerber/` | The same files unzipped, plus drill maps (PDF), for looking at |

**Before you upload:** the 1:1 paper test fit (carrier README, open item 4) is still to do. These files don't depend on the main board: a J4 pin-order change is handled by the cut links.

## PCB options

| Option | Value |
|---|---|
| Base material | FR-4 |
| Layers | 2 |
| Dimensions | 70.47 × 55.72 mm (JLCPCB reads it from the outline) |
| Quantity | 5 |
| **PCB thickness** | **1.0 mm** (not the 1.6 mm default; the post end of the bay has little depth) |
| Colour | Green (cheapest, fastest) |
| Surface finish | HASL, as priced in `PRICING.md`. The 0.5 mm ZIF pads assemble fine on HASL; ENIG is only worth it if it costs little extra |
| Outer copper | 1 oz |
| **Hole metallization** (if offered) | **Horizontal electroless copper**, not conductive adhesive. 110 vias at 0.3 mm drill; every bus line goes through 2 (DB7–DB15 through 4), and one bad via is an intermittent display fault that's hard to find. Copper-plated holes are the standard process; conductive coatings have higher hole resistance and are less proven through thermal cycling. Worth a few dollars (2026-11-29) |
| Everything else | Defaults. The 28.5 × 2.5 mm tail slot is on Edge.Cuts, and JLCPCB routes it as part of the outline |
| Mark on PCB | Default (JLCPCB may print an order number somewhere on the board) or "Remove mark" (small fee). Neither matters here |

## PCBA options

| Option | Value |
|---|---|
| PCBA type | Economic |
| Assembly side | Top. That is the KiCad F.Cu side, which faces the back of the calculator |
| PCBA quantity | **4** (one reference, three for the panels). If 4 isn't offered, choose 5 |
| Tooling holes | Added by JLCPCB |
| Confirm parts placement | **Yes**. It's a small fee, and it's the last chance to catch a reversed connector |

**Parts (6 per board):** C1 10 µF (C19702), C2/C3 100 nF (C14663), R1 10 kΩ (C25804), all Basic; J1/J2 FPC-05F-50PH20 (C2856813), one Extended line. JP1–JP22 (cut links), TP1 (GND probe pad) and H1/H2 are copper or holes only, and are left out of the BOM and CPL on purpose. If the BOM step lists JP or TP parts, something went wrong.

## Check in JLCPCB's placement preview

The passives are non-polarised, so their rotation doesn't matter. **Check J1 and J2.** The connector footprints came from EasyEDA (JLCPCB's own library), so their 0° should match JLCPCB's, but this is the one step where a mistake can't be fixed by hand.

- **J1** (left, vertical, beside the slot): the hinged lid and latch ears (the FFC entry side) face the **slot**, to the right. The 50 solder tails are on the side towards the left board edge.
- **J2** (bottom, horizontal): the lid and FFC entry face the **bottom edge** (keypad end). The solder tails are on the side towards the board's centre.

If a connector's 3D model or outline is 180° off, rotate it in the preview tool, and tell Claude, so the footprint or the CPL can be fixed and these files regenerated.
