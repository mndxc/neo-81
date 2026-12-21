# Display carrier rev B: JLCPCB order

**Ordered 2026-12-21.** The Gerber zip, BOM and CPL this note describes are git-ignored here; attach them to a GitHub release `display-carrier-rev-B` when the repo is next pushed. This file is the record of how they were ordered.

Generated 2026-12-21 by `route/make_fab.sh` (run from `hardware/display-carrier-rev-b/`; it checks ERC, DRC and `route/verify_revb.py` first) from commit `a71e5c3` (the later commits up to the tag change only docs). Don't re-run it: it deletes this folder, ORDER.md included, before writing.

| File | Uploaded to | SHA-256 |
|---|---|---|
| `GERBER-display-carrier-rev-b.zip` | PCB order: "Add gerber file" (gerbers + PTH/NPTH Excellon drill) | `a0e1def9de7728eecd35b8a03bfd6498cee67885f79c7a345a94b1989937358f` |
| `BOM-display-carrier-rev-b.csv` | PCBA step: BOM | `5d069f610bc1e65aa6f0ceb239410d34559371b00324ea425db5190b7b1b9e9b` |
| `CPL-display-carrier-rev-b.csv` | PCBA step: CPL | `4504355f57d4d5335a25726fd3b6aa4e42c21f4d84be11485b18d36932aabdb1` |
| `gerber/` | (not uploaded) the same files unzipped, plus drill maps (PDF) | |

## PCB options

| Option | Value |
|---|---|
| Layers | 2, FR-4 |
| Dimensions | 70.47 × 59.61 mm (read from the outline) |
| Quantity | 5 |
| **PCB thickness** | **1.0 mm** |
| **Surface finish** | **OSP** (rev A was HASL): flat pads for the 0.5 mm FPC-05FB. Assembled straight after fabrication, single reflow, so OSP's shelf life doesn't matter; the unsoldered TP1 will dull |
| Via covering | Tented (the files tent all 97 vias) |
| **Hole metallization** | **Electroless copper**, as rev A |
| **Solder mask** | **White** (black silkscreen); rev A was green. Cosmetic only |
| Everything else | Defaults (1 oz) |

## PCBA options

| Option | Value |
|---|---|
| PCBA type | Economic, top side (F.Cu, facing the back of the calculator) |
| **PCBA quantity** | **5** (all five boards) |
| Tooling holes | Added by JLCPCB: check in the production file that none lands under the module, near H3/H4 or in the notch |
| Confirm parts placement | Yes |

**Parts (6 per board):** C1 10 µF (C19702), C2/C3 100 nF (C14663), R1 10 kΩ (C25804), all Basic; J1/J2 XUNPU FPC-05FB-50PH20 (C2856838), one Extended line. TP1 (GND probe pad) and H1–H4 (post and locating-pin holes) are copper or holes only, and are left out of the BOM and CPL on purpose.

## Placement preview

- **J1** (left, vertical, beside the notch, rotation 270): the cable opening faces the **notch** (left); the solder tails face right.
- **J2** (bottom, horizontal, rotation 0): the cable opening faces the **bottom edge** (keypad end), as on rev A.

The 50 pads look the same either way round, so only the 3D model or the outline shows a part turned 180°.

## What was checked before ordering

The [pre-order error check](../../README.md#pre-order-error-check) (2026-12-21), with an adversarial review from the real files: J1 against the panel datasheet's pin table (all 50; IM = 0001, 8080 16-bit), J1's mouth against the XUNPU drawing (5.15 vs 5.17 mm from the pads), J2 pad by pad against rev A by position, the Gerber outline (closed, 22 segments) and drills (H3 1.10, H4 1.25, posts 2.2 at 63.02, 97 vias 0.3), the case fit (tail slack 1.01).

## JLCPCB's review (2026-12-21)

JLCPCB returned `GERBER-display-carrier-rev-b_Y15.zip` (job 3621554A, kept local only) after its design check:

- **Our files went through unchanged**: the ten files in its `yg/` folder are byte-identical to the zip above. AutoCAM passed, and its order parameters match the table above (1.0 mm, qty 5, tented vias, SMT).
- **Tooling holes: on rails, not on the board.** In its production layers (`ok/`), JLCPCB added a **6 mm break-off rail along the top and the bottom edge, joined by V-score**. The four tooling holes (2.05 mm) and the two fiducial-sized holes all sit on the rails, so none is under the module, near H3/H4 or in the notch. The left-hand notch and the sides are routed as drawn.
- **V-score clearance**: copper stays 0.5 mm from both scored edges; J2's courtyard ends 3.6 mm short of the bottom edge, so nothing overhangs into the rail.
- **When the boards arrive**: snap the rails off by bending away from J2, and support the board next to it. The top and bottom edges will be V-score edges, a little rougher than routed ones. Sand them if they bind in the case.
