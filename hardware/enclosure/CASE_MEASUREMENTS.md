# TI-81 case measurements

Caliper readings from the front shell (blue case, version B). Photos are in `_reference/TI-81 Stuff/disassembly/`. The 3D fit-check model built from these numbers is in [`model/`](model/README.md).

## Display bay

| Dimension | mm | Photo | Notes |
|---|---|---|---|
| Bay interior width | 74.47 | IMG_4979 | Confirmed by the user |
| Opening in the lip the display rests on (width) | 64.93 | IMG_4982 | Confirmed by the user. The panel sits **on top of** this lip |
| Lip opening height | 41.96 | IMG_4981 | Confirmed. With the width, the lip opening is 64.93 × 41.96 |
| Top inner wall to the **near** side of the display screw posts | 53.75 | caliper, 2026-12-20 | Re-measured with the calipers. The old entry (53.72 to the *outer* side, IMG_4980) put the post centres 3.9 mm too close: with rev A screwed in, its top edge is 4.67 from the wall (caliper), which also gives the post centres at ~55.4. Rev B uses 55.61 ± 0.22 (`../display-carrier-rev-b/README.md`, "Top wall and posts") |
| Original window sticker width | 58.49 | IMG_4983 | Confirmed. This is the protective sticker on the outside of the lip, not structure. It will be replaced |
| Display post spacing, **centre to centre** | 63.02 | — | Caliper reading by the user. Photo check: scaled to the 74.47 bay width, the centre-to-centre spacing comes out at 63.6 (IMG_4389) and 63.8 (IMG_4980). Edge to edge would give about 67.7 outside or 59.9 inside, so 63.02 is centre to centre |
| Post boss outside diameter | 4.15 | caliper, 2026-12-20 | Was ~4 from photos |
| Window (lip opening), inside to inside | 42.0 top to bottom; 8.1 (left) / 7.65 (right) from the case's outside edge, seen from the front; 4.7 from each bay side wall | caliper, 2026-12-20 | Ignores the relief cut-out in the middle of the top edge (slightly right of centre). The window is centred on the bay; both sit ~0.23 off the case centreline |
| Post tabs (old standoffs, pointing toward the window) | window's bottom edge 4.4 from the tabs; the module, pushed against the top-wall snap bumps, stops 2.73 short of them | caliper, 2026-12-20 | The tabs can be sanded ~1 mm. The top wall has snap bumps; the module stops on them, so they are the top reference |
| Post hole diameter | ~2 (photo estimate) | IMG_4980, IMG_4389 | Same method, ±0.5. It takes small self-tapping screws (shown in IMG_4389). Confirm with the caliper or a drill-bit gauge |
| Post position | — | IMG_4389, IMG_4980 | Both posts sit at the **keypad end** of the bay, one in each corner, about 5.7 from the side walls ((74.47 − 63.02) / 2). A black foam gasket runs along the lip between them |

## ER-TFT028A2-4 dimensions (from the datasheet drawing)

Source: `_reference/datasheets/ER-TFT028A2-4_Datasheet.pdf` (local), page 6, "3.1 ER-TFT028A2-4 with No Touch Panel Outline Drawing" (rev 1.0, Dec-10-2019). Portrait orientation, with the FPC at the bottom.

| Item | mm |
|---|---|
| Module outline | 50.20 × 69.30 |
| Thickness, FPC folded | 2.80 |
| LCD glass | 46.20 × 64.75 |
| Visual area (VA) | 44.80 × 59.20 |
| Active area (AA) | 43.20 × 57.60 (240 × 320 at 0.18 pitch) |
| Top edge (away from the FPC) to glass / VA / AA | 1.70 / 2.40 / 3.20 |
| FPC-end edge to AA | 8.50 (= 69.30 − 3.20 − 57.60) |
| Side margins to AA | 3.50 each side (the drawing shows AA centred across the 50.20 width) |
| Locating pins on the back | 4 × Φ0.95, centres 47.04 × 67.75 (± 0.10), near the corners (an earlier note read these as the back frame's size); 1.00 MAX component height in the FPC area |
| FPC tail, from module edge to the end of the contacts | 26.70 ± 0.50 |
| FPC wide section next to the module | 45.90 wide, extends 13.20 |
| FPC contact end | 25.50 wide stiffener, 3.50 long, 0.30 ± 0.03 thick, 50 pins at 0.5 pitch |
| "Remove tape" tab | Sticks out from one long side; peel it off before fitting |

The datasheet gives the outline **with the FPC folded** as 50.20 × 69.30 × 2.80. So the FPC is designed to fold flat behind the panel inside the 69.30 length; it does not need extra room at the side.

## Fit check: panel in landscape

Panel orientation: 69.30 across the case, 50.20 top to bottom, FPC on the left or right.

| Check | Result |
|---|---|
| Width: 69.30 panel in 74.47 bay | Fits, 2.59 mm spare each side |
| Resting on the lip across: 69.30 over 64.93 opening | 2.19 mm overlap each side |
| Resting on the lip vertically: 50.20 over 41.96 opening | 4.12 mm overlap top and bottom |
| AA across, panel centred in the bay | AA spans 11.09 to 68.69 mm from the FPC-side wall. Lip opening spans 4.77 to 69.70 (assuming it's centred). **All 320 columns visible.** AA sits 3.15 mm off-centre toward the far side (2.65 mm off the case centreline; **decision 2026-12-02: shift the module to centre the picture**, see `model/README.md`), because of the 8.50 / 3.20 asymmetry |
| AA vertically: 43.20 through 41.96 | **1.24 mm short: about 7 pixel rows hidden.** Trim the lip by at least 0.62 mm top and bottom to show the whole AA (1.42 mm each to show the full VA) |
| Height: 50.20 panel vs the posts | **Corrected 2026-12-20:** 53.75 from the top wall to the posts' near side, so the panel has 3.55 mm of play and no overlap. The ~0.4 mm overlap once predicted here came from the wrong post distance |
| FPC | Folds flat behind the panel within the outline (2.80 total). The side gap is no longer the problem. The open question is routing the 26.70 mm tail from behind the panel to a ZIF on the carrier |

## Incline (photo estimate)

Source: IMG_4984–4986, the front shell lying face down, photographed from a low angle. The best view is the far bay wall in IMG_4984.

The lip the panel rests on is **not parallel to the seam** (the rim where the two shell halves meet). Measured on the far wall, the wall height from the rim down to the lip is:

| Point | Pixels (4× crop) | mm (estimate) |
|---|---|---|
| Keypad end, at the posts | 55 | ~3.3 |
| Top end of the bay | 125 | ~7.4 |

The two points are about 41 mm apart. That gives **≈ 6° (±2°)**: atan((7.4 − 3.3) / 41).

How the numbers were scaled: the horizontal scale comes from the bay length (~21 px/mm in the crop). Vertical distances on the wall are corrected for a camera elevation of ~38°, estimated from how foreshortened the 64.93 × 41.96 lip opening looks. Perspective is the main error source. Using the ratio of wall heights cancels camera roll, but not depth differences along the wall.

What this means:
- The case is thicker at the top end. The lip, and so the panel, is parallel to the front face and tilted ~6° relative to the seam and the main board.
- At the post end, only ~3.3 mm of front-shell depth sits behind the lip. The 2.80 mm panel uses almost all of it, so the carrier and ZIF sit at about the seam or into the back shell there. At the top end there is ~4 mm more room: a good place for the ZIF.
- To pin the angle down: use the caliper's depth rod from the rim to the lip at both ends of the bay.

## Depth under the main board (caliper, 2026-11-28)

Source: IMG_4991–4995. Caliper depth rod from the flat inside floor of the back shell to the top edge of the battery-bay walls: **10.5 mm** (= one AAA diameter). **Design value (user, 2026-11-28): 10.5 mm from the main board's back (parts side) to the inside of the case.**

**The bays are open on the board side** (IMG_4995: from inside you look straight through the bays). The original had no plastic between the cells and the board, only a grey insulating sheet with the +/− marks and the foil shield (IMG_4992). So the cell itself faces the board's parts.

Height available for parts on the main board's back:

| Where | Budget |
|---|---|
| Outside the cell footprint (top band, the strips beside the cell, the bottom band) | **10.5 mm**: any part on the board fits |
| Over the cell | **10.5 − cell thickness − ~0.8 mm** (insulating sheet + swelling over the cell's life). With the 8 mm rev 1 cell: **~1.7 mm**, so keep the **≤ 1.2 mm low-parts rule** there |

Consequences:

- **Cell thickness: 8 mm maximum.** A 9 mm cell leaves ~0.3 mm over the 1.2 mm parts; 10 mm cells (103040, 104050) don't fit.
- An LQFP-100 (1.6 mm) can't go over an 8 mm cell. It could over a ≤ 6 mm cell (~3.7 mm left), at about half the capacity.
- Put a Kapton or thin FR4 sheet between the cell and the board, as the original did.

## Battery compartment (photo estimate)

> **Cleared 2026-12-25.** This section describes the original compartment. The space now, measured from the photo of the cut-out shell (flat floor 65 mm wide, door opening ~49 × 75 mm), and the cell that fits are in [model/README.md "Battery space"](model/README.md#battery-space-2026-12-25-battery-compartment-cleared-battery_spacepy).

Source: IMG_4379 (back shell, door off, empty bays, ruler beside it), checked against IMG_4383 (angled view of the empty bays). There's no caliper reading yet.

Three independent scales, all at roughly the bay-floor plane:

| Scale | Reading | px/mm |
|---|---|---|
| DL1616 backup coin cell (16.0 mm diameter) in its holder | ~242 px across | **15.1** |
| AAA bay pitch: 4 bays at 179 px pitch; an AAA is 10.5 mm, so the pitch must be ~11–12 mm | 179 px | 15–16 |
| Mat ruler (cm marks; mat plane, ~10 mm below the bay floor, so it reads slightly small) | 139 px/cm | 13.9 (→ ~14.5 at the floor) |

At 15.1 px/mm:

| Dimension | Pixels | mm | Logic check |
|---|---|---|---|
| AAA section, wall to wall, along the cells | ~790 | **~52** | AAA is 44.5 long; the springs are uncompressed in the photo and fill ~51 mm, as expected |
| AAA section, across the 4 bays | ~755 | **~50** | 4 × 11.9 mm pitch + end walls |
| Coin-cell section beside it (separated by a wall) | ~300 × 755 | ~20 × 50 | Not needed any more: VBAT comes from +3V3 (BOM_DRAFT correction 1) |
| Whole recess including the coin-cell section | ~1145 × 780 | ~76 × 52 | |
| Depth | — | **10.5** (caliper, 2026-11-28; see "Depth under the main board") | Board back → inside of the case. The cell must leave room for the parts over it: **8 mm cell maximum** |

Error: about ±2 mm on the plan dimensions (scale and edge picking). Depth measured 2026-11-28.

**Usable space for a pouch LiPo: about 48 × 50 × 8 mm** in the AAA section once the ribs between the cradles are cut flat, with the cell's protection board (PCM, ~3–4 mm) included in the length. The wires go through to the main board (J3, JST PH).

**Plan (user, 2026-11-27): Dremel out everything that held the old batteries** (ribs, cradles, contacts, the coin-cell holder and the wall between the sections). That gives roughly **70 × 48 × 8 mm** (recess ~76 × 52 minus wall margins; 8 mm from the depth budget above). There is no floor between the bays and the main board (corrected 2026-11-28; the earlier note assumed one): line the board side with Kapton or a thin FR4 sheet and keep tall parts out from over the cell.

**Board zoning (user, 2026-11-28):** the lower section of the board is the cell's, apart from the USB and power parts in the bottom band along the bottom edge; most other parts go from the display FFC connector (J4) up. **Open:** where the recess starts relative to the board. The estimate (`place_main.py`, recess from neo81 y 141) puts J4 (2.0 mm tall) ~20 mm inside it, which is over the 1.7 mm budget if the cell fills the recess's whole length. Measure the board's top edge → the recess's top wall (coin-cell end) before buying the cell; if J4 lands over the cell, the cell has to start below J4 (shorter cell) or J4 moves up.

## Case modification is allowed

The user plans to cut the shell with a Dremel wherever it helps: for example, opening up the lip to show the whole active area. They will make a new window cover from other plastic if needed. So the lip opening and the original window are **not** hard limits. The bay walls, the posts and the outside of the case are.

## Status

Measurement phase closed on 2026-11-27: these numbers are good enough to design the carrier. The few open sub-mm items get settled on the first prototype. That includes the possible ~0.4 mm overlap between the panel and the post bosses, which a Dremel can fix.
