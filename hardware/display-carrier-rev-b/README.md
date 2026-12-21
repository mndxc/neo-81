# Display carrier (rev B)

**Status (2026-12-20): designed, not ordered.** ERC 0, DRC 0 at every severity with 0 unconnected and 0 parity issues, and `route/verify_revb.py` passes. The tail and the locating pins are measured (2026-12-20/21, measurements 2, 4 and 9); the active area is taken from the datasheet and the earlier paper fits stand (decisions 2026-12-21). [Pre-order error check](#pre-order-error-check) steps 5–7 done 2026-12-21 (case fit unchanged, slack 1.01; pin table matches the datasheet on all 50 pins; Gerber outline closed, drills where designed). Before ordering: steps 8 (at JLCPCB) and 9 (freeze).

Rev B is rev A ([../display-carrier/README.md](../display-carrier/README.md), frozen, tag `display-carrier-rev-A`) with the [rev B parking lot](../display-carrier/README.md#rev-b-parking-lot) applied. Anything this file doesn't mention is unchanged from rev A, and the rev A README is still the reference for it: the coordinates, the outline's keypad end, the panel straps, the J2 signal order (by contact position; [J2](#j2-the-same-part-as-j1) has new pad numbers) and the depth behind J2.

| Change | Why (parking lot entry) |
|---|---|
| **No slot.** A notch runs from the left edge to J1's mouth, and the tail goes straight in with no U-turn ([Tail notch](#tail-notch)) | "Room to bend the tail" and "Replace the slot with an open notch" (2026-12-19/20) |
| **J1 is the dual-contact back-flip XUNPU FPC-05FB-50PH20** (C2856838), turned to face the panel edge | Without the U-turn, the tail's contacts face away from the board. A dual-contact part works whichever way they face. The drawing's title confirms it: "后翻双面接", back-flip, double-sided contact |
| **J1 sits where the tail really is:** centred on the module (y 11.19–36.69), with the panel shifted 2.65 mm across (against the FPC-end wall) and **resting on the posts' tabs**, 2.73 mm off the top wall ([Top wall and posts](#top-wall-and-posts)) | "Move J1 and the slot 7.85 mm toward the top wall" and "Centre the active area on the case" |
| **J2 is the same FPC-05FB** (2026-12-20), every signal on the same contact position as rev A's FPC-05F, mouth face in the same place ([J2](#j2-the-same-part-as-j1)) | One Extended part for the carrier instead of two (−$3.07 a run), one part to stock and bench-check (user, 2026-12-20) |
| **H3/H4: holes for the module's locating pins** (2026-12-20): the two far-end pins of the back's "4-Φ0.95" (datasheet p. 6) drop into a 1.10 hole (H3, near the top wall: locates x and y) and a 1.25 hole (H4: sets the rotation only) | The tail and J1 need the module in exactly one place on the carrier; the pins put it there (user, 2026-12-20). See [Locating pins](#locating-pins) |
| **No cut links** (JP1–JP22 gone); TP1 kept | "Drop the cut links" |
| **Bus on F.Cu only, no vias**, over an unbroken B.Cu GND plane: 24–59 mm per line (rev A 46–114 mm, 2–4 vias each) | Follows from the above: with no slot in the way, J1's order already matches J2's |

## Files

| File | What it does |
|---|---|
| `route/build.sh` | **Builds rev B from rev A's frozen files**, from scratch, every time: copies them, renames the project, then runs the four scripts below. Edit the scripts and rebuild; don't hand-edit the KiCad files until the design is frozen |
| `route/revb_sch.py` | Schematic: removes the cut links, puts J2 back on the plain nets, swaps J1 and J2 to the FPC-05FB and mirrors J2's pin labels |
| `route/revb_pcb.py` | Board: the same changes, keeping J1's symbol link and nets by pad number |
| `route/geometry.py` | **Every number that sets the notch and J1**, with its source (`[guess]`, `[model]`, datasheet). `python3 -I route/geometry.py` prints the budget |
| `route/outline_carrier.py` | Edge.Cuts: rev A's outline with the notch instead of the slot |
| `route/route_carrier.py` | Places J1, C1–C3, R1, TP1 and the pin holes H3/H4 (board-only NPTH footprints), routes, adds stitching vias where they fit, fills the zones |
| `route/verify_revb.py` | The checks DRC can't make ([Automated checks](#automated-checks)) |
| `route/make_fab.sh` | JLCPCB files into `fab-outputs/rev-B/`. It stops on any ERC, DRC or `verify_revb.py` failure |

```sh
cd hardware/display-carrier-rev-b
sh route/build.sh                 # rebuild from rev A + scripts
sh route/make_fab.sh              # ERC, DRC, verify, then gerbers/BOM/CPL
```

New in `../libs/`: `EasyEDA.pretty/FPC-SMD_50P-P0.50_FPC-05FB-50PH20.kicad_mod`, with its 3D model, imported from EasyEDA on 2026-12-20. The mounting tabs were renamed `MP` to match the symbol, as for rev A's J1. The mouth-side silk was dropped because it would hang over the notch. The 50 fine-pitch pads are set to *no zone connection*, since they're wired by bars and vias. Datasheet: `_reference/datasheets/XUNPU_FPC-05FB-NPH20_C2856838.pdf`.

## Top wall and posts

Calipers, 2026-12-20: the bay's top inner wall is 53.75 mm from the near side of the display posts, whose bosses are 4.15 mm across, and 4.67 mm from rev A's top edge with rev A screwed in. That puts the post centres 55.83 (first reading) or 55.39 (second) from the wall. `geometry.py` uses the mean, 55.61 ± 0.22. Rev A assumed 51.72, so the wall is 3.89 mm further out than rev A's frame says.

- **The files keep rev A's frame:** the posts at y 51.72, J2 tied to them, and the top wall at y −3.89 (`WALL_Y`).
- **The panel would float** between the top wall's snap bumps and the posts' tabs (old standoffs pointing toward the window): 2.73 mm of play. Across, the bay leaves ~5.2 mm at the far end. **The tail can't hold it:** it is a floppy film, and a module sliding toward the middle only bows it more at J1 (user's fit, 2026-12-20).
- **So the module is located by stops (decision 2026-12-20):** it rests **on the post tabs** (unsanded, no shim) and **against the FPC-end wall**, with a spacer in the far-end gap and a light foam strip between the top-wall bumps and the module to keep it on the tabs. J1 is placed for exactly that position (`PANEL_OFF_WALL` = `PANEL_TO_TAB_AT_WALL` = 2.73).
- **Then bond it to the carrier (user, 2026-12-20):** the module's back has factory double-sided adhesive (datasheet p. 6: T 0.115, along both long edges of the back frame). Those edges sit under solid board, clear of the notch. With the module on its stops in the front shell, screw the carrier down onto it: the stops align it once, and the bond holds it in J1's position after that. Use thin tape (≤ 0.2 mm adds nothing that matters to the 1.6 mm rise) and keep it off the tail. The wide part of the tail lies flat on the module's back at the FPC end, partly under the board's arms beside the notch.
- **Window, calipers 2026-12-20:** 42.0 tall (inside to inside, ignoring the relief cut-out in the top edge), its bottom edge 4.4 from the post tabs, so 6.53–48.53 from the bumps (a direct reading from a bump, 6.0 / 49.3, agrees on the centre). Across, it is 4.7 from both bay walls (centred on the bay); window and bay sit ~0.23 mm off the case's centreline (8.1 / 7.65 from the outside).
- **The picture sits 0.30 mm below the window's centre** (`PICTURE_LOW`). That's fine: the original cover's border was uneven anyway, and the new screen protector's trim will be centred on the picture (`../enclosure/model/README.md`, "Screen protector and trim").
- **J1 and the notch:** tail centre y 25.10 (rev A) → 23.94, 1.16 mm toward the top wall. This agrees with the paper fits.
- **The board grew 3.89 mm at the top:** its top edge is now 1.0 mm from the wall (y −2.89).

## Locating pins

The module's back has four Φ0.95 features near its corners (datasheet p. 6, back view: "4-Φ0.95", centres **67.75 ± 0.10 along, 47.04 ± 0.10 across**, drawn centred on the module). The user sees them as bumps. (The case model's notes had read those two numbers as the back frame's size; they are the pin centres.)

- **Only the far-end pair is over the carrier:** x 68.46, y 0.42 and 47.46. The FPC-end pair sit at x ≈ 0.71, past the board's left edge (x 3.00) and 0.6 mm from the tail's wide part, so there is no room to reach them.
- **Only the far-end pair (decision 2026-12-21):** the board is not extended past the notch for the FPC-end pins.
- **Two pins locate the module completely.** H3 (top, y 0.42) is **1.10**: at JLCPCB's hole tolerance (+0.13 / −0.08) it is 1.02–1.23, so it takes a pin up to 1.00 (measured 0.95, "maybe a tiny more") and still fixes x and y to about ±0.07. H4 (bottom, y 47.46) is **1.25** (1.17–1.38): it only sets the rotation, and leaves room for the ±0.10 pin spacing. Drilled, not routed: JLCPCB's routed slots are ≥ 1.0 wide at ±0.2, too loose for this.
- **The positions come from `geometry.py`** (`PIN_*`), from the same module position (`P_X0`, `P_Y0`) J1 is placed for. So the pins and the case stops (post tabs, FPC-end wall) agree on paper. The carrier, screwed to the posts, now sets the module's position; the stops are a coarse guide and must not fight the pins.
- **Height 0.65 (calipers, 2026-12-20):** raised pins, not dimples, and shorter than the 1.0 mm board. They only engage if the carrier can sit down on the module's back: if the posts hold it more than 0.65 off, the pins miss the holes. Rev A, with no holes, rests on the far-end pins (or above them, if the posts set its height): check which at the fit.
- **Still to check on the real panel (measurement 9):** diameter and position.

## Tail notch

The tail's root fold is made at the factory, and the tail lies flush against the module's back (user, 2026-12-20). The fold sits in a recess in the module's FPC-end edge (the front view on datasheet p. 6 shows the step; user, 2026-12-21): the edge's outer corners stand proud of the fold, so they, not the film, meet the FPC-end wall, and the tail has room to bend behind them. From there it runs flat toward +x, crosses the notch, rises in a gentle S of about 1.6 mm (from the module's back recess to J1's slot, 1 mm above the board's back), and goes straight into J1. Nothing on the tail is bent hard, and the stiffener stays straight.

| | x (bay) | Source |
|---|---|---|
| Module FPC-end edge | −0.06 | (74.47 − 69.30) / 2 − 2.65 shift |
| Tail lies flat from | 0.23 | case model's root fold (exit height 2.0 [guess]) |
| Wide part (45.9 mm, with parts) ends | 12.94 | 13.0 from the module edge [cal] |
| Tip, if it lay flat | 25.94 | 26.0 from the module edge [cal] (the datasheet's 26.70 along the tail would put it 1.3 short) |
| J1 stop (tail end, latched) | 24.71 | tip − S-curve 0.22 − **slack 1.00** |
| **J1 mouth = notch end** | **21.71** | stop − **insertion 3.00 [datasheet bound]** |
| J1 footprint origin | 25.24 (y 23.94), rot 270 | mouth + 3.53 (3D model) |

- **Rise:** 1.6 mm over 7.1 mm of plain film, between the wide part and the stiffener (`verify_revb.py` wants ≥ 6).
- **Stiffener:** 4.7 mm long (calipers: 21.3 → 26.0; the datasheet says 3.5), so 1.7 mm stays outside J1, straight. Bare contacts ~3.6 mm, against the drawing's ≥ 3.00.
- **Notch:** x 3.00–21.71, y 8.69–39.19. That is 2.5 mm each side of the 25.5 mm tail, against rev A's ~1.3. The inside corners are r 0.5 (JLCPCB's router bit, `../KICAD_CONVENTIONS.md` rule 15).
- **J1's mounting tabs** sit 1.0 mm in from the notch end.

**J1 pin map, unchanged: J1 pad n = panel pin 51 − n.** The folds run parallel to y, so each conductor keeps its y, and panel pin 1 is the top one (y 11.69). On the FPC-05FB footprint, pad 1 is at +x. Rotated 270°, that puts pad 1 at the bottom (y 36.19) and pad 50 at the top. So the schematic's J1 connections stay as they were. `verify_revb.py` checks every pad by position against the panel's pin table.

**Why the mouth is on the tab side:** the 3D model's dark actuator (lid) sits over the pin row, and the gold contacts run toward the tab side. The part is a back-flip type ("后翻"). The FPC therefore enters on the tab side, opposite the pads, just as on rev A's FPC-05F. The drawing names it a back-flip part too ("后翻": the lid hinges at the pad side), though no view labels the entry. Checked on the real part when the boards arrive (test 1).

## J2: the same part as J1

Since 2026-12-20, J2 is also the XUNPU FPC-05FB-50PH20 (C2856838), so the carrier has one Extended part. **The main board doesn't change:** its J4 (FPC-05F, bottom contact, frozen) and the type A FFC see contact positions, not pad numbers, and every signal sits on the same position as on rev A.

- **Contacts:** the FB has contacts on both faces. The FFC's contacts face the board at J2, as before, and the FB takes them.
- **Pad numbers:** the FB counts its pads from the other end. FB pad n sits where the FPC-05F's pad 51 − n was (same x, both ±12.25 at 0.5 mm), so it carries that net: **J2 pad n = rev A J2 pad 51 − n**, and **main board J4 pin n = J2 pad n** (rev A: 51 − n). In the schematic, J2's labels and power symbols are mirrored onto the matching pins.
- **Position:** same rotation, origin 0.47 mm toward the mouth (`J2_SHIFT`: FPC-05F mouth face at +4.00, FB at +3.53, both from the 3D models), so the mouth face stays at (39.73, 53.10), where the FFC length was set. The pad row moves 0.14 mm toward the edge (y 47.81 → 47.95). The mounting tabs (2.0 × 1.8 at ±13.80, was 2.0 × 2.5 at ±13.94) still take the right-hand GND bar.
- **Height:** both 2.0 mm (FB 2.00 ± 0.10), so the depth behind J2 doesn't change. Both take 0.30 mm FFC with contacts ≥ 3.0 mm; the GCT cables (4 mm contacts, 6 mm stiffener) fit both.
- **Still to confirm when the boards arrive (test 3):** the GCT cable seats and latches in the real FPC-05FB. On paper it fits: 0.30 mm thick, 4 mm contacts against the drawing's 0.30 ± 0.02 and ≥ 3.00.

## Routing

| Group | Path |
|---|---|
| **Bus**: DB0–15, RDX, WRX, DCX, CSX, TE (21 lines) | 0.15 mm, all F.Cu. Each line leaves its J1 pad to the right, turns down in its own column above J2 (0.8 mm pitch, x 32.8–53.6), and fans in to J2 contacts 11–37 (FB pads 40–14) from y 38.6. J1's order top to bottom (DB15 … DB0, RDX … TE) is J2's order right to left, so the L's nest without a crossing. J2's interior GND contacts run up the fan into the gaps between columns, each to a via |
| **LEDK, LEDA, +3V3, RESX** | They leave the top of J1 and must cross the bus to reach J2 contacts 2–10 (FB pads 49–41), on its left. Each goes through a via to B.Cu, left under J1's body (x 21.4–23.8), down, right below the bus (y 37.8–44.3), and back up through a via beside J2. From there they follow rev A's split onto J2's pad pairs. 0.3 mm (RESX 0.15). B.Cu is GND everywhere else |
| **R1** (RESX pull-up) | At J1's top, between the +3V3 and RESX vias |
| **+3V3 to VDDI/VCI** (J1 9–11) **and C1–C3** | F.Cu rail from J1's pads past C2 and C3 (in a row right of the GND bar) and C1 (10 µF, below C3, since J1 moved 1.22 mm right on 2026-12-20), down to J2's +3V3 via |
| **GND** | A bar and a via at every J1 GND group (1–3, 8, 17, 35–40, 42–44), J2 contacts 38–50 (FB pads 13–1) to the right tab as rev A, pours on both layers, and 77 stitching vias placed by clearance check, clear of the notch, the holes and the silk |

## Automated checks

`route/make_fab.sh` runs all of these and stops if any fails:

- **ERC:** 0 violations at every severity.
- **DRC with schematic parity:** 0 violations at every severity, 0 unconnected, 0 parity issues.
- **`route/verify_revb.py`:**
  - J1, by position: every pad carries the right signal from the panel's pin table, and pad n = panel pin 51 − n.
  - J2, by position: every contact position carries rev A's net, FB pad n = rev A pad 51 − n, the mouth face is where rev A's was (±0.01 mm) with the same rotation, and the part is J1's. This is the frozen main board's contract.
  - H1/H2: unchanged.
  - Top wall and posts: the board's top edge ≥ 0.8 mm from the wall; the panel ≥ 0.2 mm off the wall and ≥ 1.5 mm clear of the posts after the spread between the two wall → post readings.
  - Outline: one closed outline.
  - Notch: clearance each side of the tail, and no board anywhere the tail (±1 mm) can be.
  - J1: its mouth faces the panel edge and sits on the notch end.
  - Tail: the stiffener stays straight; rise run ≥ 6 mm; slack ≥ 1 mm.
  - No copper within 0.5 mm of the notch.
  - Bus: no B.Cu, no vias, and no B.Cu track under it.

## Measure before ordering

Each measurement replaces a number in `route/geometry.py`. Change it there, then run `sh route/build.sh` and `sh route/make_fab.sh`.

| # | Measure | How | Replaces | If it differs |
|---|---|---|---|---|
| 1 | ~~Bay centring in the case~~ **replaced by 8** | — | — | The picture is centred on the window, and the window on the bay (8b), so the bay's position in the case no longer matters. Filing ~0.3 mm off the FPC-end wall (`../enclosure/model/README.md`) still applies: without it `PANEL_SHIFT` is 2.45 and the picture sits 0.2 off the window's centre |
| 2 | ~~Where the tail sits, as shipped~~ **done 2026-12-20** | Calipers from the module's FPC-end edge, tail in its tight factory fold, lying flat on the back: narrows at 13.0, stiffener from 21.3, end 26.0; bare contacts ~3.6 | `WIDE_END_FROM_EDGE`, `TIP_FROM_EDGE`, `STIFF_LEN` (4.7, datasheet 3.5) | J1 and the notch end moved 1.22 mm right; C1 moved below C3 to make room |
| 3 | ~~Insertion depth~~ **not measured (decision 2026-12-20)** | — | `J1_INSERT` (3.00 [datasheet bound]) | The drawing asks for ≥ 3.00 mm of bare contact, which is sized to reach from the stop to the mouth, so the depth is about 3.00 or less. A ZIF latch clamps wherever the fingers meet the film, so a few tenths short of the stop still contacts. Rev A's FPC-05F is a different body, so measuring it would add little. No samples are bought: the run's own 10 FB parts arrive with the boards |
| 4 | ~~Tail's y position~~ **done 2026-12-20: about 12.35, as expected** | Module pushed against the top-wall bumps: calipers from a bump to the tail's top edge. Expect 12.35 (datasheet); with the module resting on the post tabs it is then 15.08 from the bumps | `TAIL_CY` (via `PANEL_OFF_WALL`) | Moves J1 and the notch in y. Above ±1 mm, check against the panel datasheet first |
| 5 | **Tail thickness at the stiffener** | Calipers | — | J1 takes 0.30 ± 0.02 mm (drawing, "recommended FPC"). Rev A's J1 has the same spec and held the tail at first light, so this is a confirmation |
| 6 | ~~Top wall to the posts~~ **done 2026-12-20** | 53.75 to the near side, 4.15 boss, 4.67 to rev A's top edge | `WALL_TO_POST_NEAR`, `POST_OD`, `WALL_TO_REV_A_TOP` | See [Top wall and posts](#top-wall-and-posts) |
| 7 | ~~Active area on the real panel~~ **not measured (decision 2026-12-21): datasheet trusted**, as a glass-level dimension it is far tighter than the case's tolerances | Panel out, lit on rev A with the console's `lcd pattern`: its outermost pixels are a white 1-px frame. Calipers from each module edge to the frame's outer edge | — (checks the datasheet) | Datasheet p. 6: 8.50 from the FPC end, 3.20 from the far end, 3.50 from each long side (the drawing gives no side offsets; it is drawn centred). If it differs by more than 0.2, use the real numbers for 8 |
| 8 | ~~The window~~ **done 2026-12-20** | 8.1 / 7.65 case outside → window; 4.7 / 4.7 bay walls → window; window 42.0 tall, 4.4 from the post tabs; module against the bumps 2.73 from the tabs | `WINDOW_H`, `TAB_TO_WINDOW`, `PANEL_TO_TAB_AT_WALL` → `PANEL_OFF_WALL`, `PICTURE_LOW` | See [Top wall and posts](#top-wall-and-posts). Replaces 1 (across, the window is centred on the bay, so `PANEL_SHIFT` already centres the picture on it) |
| 9 | **Locating pins** (done 2026-12-20/21: height 0.65; Φ0.95, maybe a little more; edges 0.30 and 1.10, as centred) | Panel face down. Calipers: each pin's diameter; from the far-end edge to a pin's near side (expect 0.30: centre 0.78); from each long edge to the nearest pin's near side (expect 1.10: centre 1.58); and across, outside to outside, between the two far-end pins (expect 47.99) | `PIN_D`, `PIN_DX`, `PIN_DY` and the centring | Moves H3/H4. A pin over ~1.0 mm across needs bigger holes. No post-height check: the carrier is bonded to the module first, so the pins sit in their holes whatever the posts do (decision 2026-12-21) |

## Pre-order error check

Do this after the measurements and the rebuild. Each step looks at something the others can't.

1. **Re-run everything:** `sh route/build.sh`, then `sh route/make_fab.sh`. It must finish with "BOM/CPL parts: C1 C2 C3 J1 J2 R1". Read `python3 -I route/geometry.py` and check that every number agrees with the measurements.
2. **Check the parking lot:** go through every row of the [rev B parking lot](../display-carrier/README.md#rev-b-parking-lot) and confirm each is in the board, or deliberately left out.
3. **Connector, on paper only** (no samples, decision 2026-12-20: they would cost ≈ $14 with shipping and 2–3 weeks, against ≈ $36 for the run itself). The drawing (`_reference/datasheets/XUNPU_FPC-05FB-NPH20_C2856838.pdf`) settles dual contact ("双面接"), the height (2.00 ± 0.10, so ≤ 2.1) and the cable spec (0.30 ± 0.02 thick, contacts ≥ 3.00), which the panel tail and the GCT FFC meet. The entry side and the latch are checked when the boards arrive (tests 1 and 3).
4. **1:1 paper fit: not repeated (decision 2026-12-21).** The earlier fits settled the tail's position across the notch, which hasn't changed; J1's position along the tail now comes from the calipers (measurement 2), which are finer than paper; the hole spacing is rev A's, which fits; and H3/H4 sit where the pins measured. To repeat it anyway: print `renders/fit-print-1to1.pdf` at 100 % (*Actual size*, never *Fit to page*). Make it with `kicad-cli pcb export pdf --mode-single --layers Edge.Cuts,F.Fab,F.Silkscreen,F.Courtyard --sp --black-and-white --include-border-title -o renders/fit-print-1to1.pdf display-carrier-rev-b.kicad_pcb` (no F.Cu: the ground pour wastes ink). Check the scale against the 63.02 mm hole spacing, cut out the notch, and lay the panel on the print face down with the tail in its fold. Check:
   - the tail lies inside the notch with room on both sides;
   - the tail's end reaches J1's outline with a little slack and no twist (stiffener end ≈ 3 mm past the mouth line);
   - the holes line up with the case posts when the print sits in the front shell.
5. **Case model:** updated for rev B on 2026-12-20 (`../enclosure/model/`: real top wall and posts, the measured window, panel resting on the post tabs, rev B's tail route read from `route/geometry.py`, `export_boards.sh` exports rev B). After every rebuild here: `./export_boards.sh`, then `check_fit.py` (with FreeCAD's Python: it needs numpy) and `tail_plot.py`, and rebuild the `.FCStd`. Look at J1 and the tail against the back shell, the carrier against the main board, and the panel against the posts (check 7).
6. **Second look at the map:** compare J1 with the panel datasheet's pin table by hand for a few pins: 1 LEDK at the top (silk "PANEL PIN 1"), 10 RESET, 17 DB15, 32 DB0, 39 TE, 40–42 VDDI/VCI. `verify_revb.py` does all 50, but it reads the pin table from this repo, so check it once against the datasheet itself.
7. **Gerbers:** open the zip in JLCPCB's viewer, or `gerbview`. Check the outline (notch, screw notches, corner cuts), the drill (2 NPTH 2.2 mm for the posts, H3 1.10 and H4 1.25 for the pins, vias 0.3 mm), and the silk.
8. **At JLCPCB:**
   - **C2856838 in JLCPCB's assembly stock** (LCSC had 22,000 on 2026-12-20; JLCPCB's stock is counted separately).
   - **Placement preview:** J1's lid and latch ears (the FFC entry) face the notch (left), and its solder tails face right. J2 faces as rev A's did ([rev A ORDER.md](../display-carrier/fab-outputs/rev-A/ORDER.md)): FFC entry toward the board's bottom (keypad) edge. Both are now C2856838, and the BOM has one line for them.
   - **DFM check clean.** Board options are as rev A: **1.0 mm** thick, HASL, electroless copper.
9. **Freeze:** write `fab-outputs/rev-B/ORDER.md`, commit, tag `display-carrier-rev-B`, and freeze this folder like rev A.

## Tests when the boards arrive

**Before the fit test: locate the module.** Lay the carrier face down on the module's back with its far-end pins in H3 and H4, and bond it with the back adhesive, keeping the tape off the tail. Then screw the carrier to the posts: the pins set the module's place on the carrier, and the post tabs, the FPC-end wall and a far-end spacer only need to agree with it. If the module presses on a stop, file the stop rather than force the pins. The same goes for the post height: a gap under a screw gets a washer, a high spot gets filed. The case is fitted to the carrier and module, not the other way round (user, 2026-12-21).

1. **Look:** J1's FFC entry faces the notch, on the tab side, opposite the pads (the drawing implies it but doesn't label it). Check J1 and J2 under a loupe for solder bridges.
2. **Meter, no panel:**
   - Ohms from J2 pads 49–48 (LEDK), 47–46 (LEDA), 44–43 (+3V3) and 41 (RESX) to each other and to GND (pad 50): no shorts. These are FB pad numbers (rev A's 2–3, 4–5, 7–8, 10 and 1). RESX to +3V3 reads 10 kΩ (R1).
   - Continuity, J2 → J1, for the 21 bus lines (J2 pin p → J1 pad from the schematic). At least TE (J2 40 → J1 12), WRX (36 → 15), DB0 (32 → 19) and DB15 (14 → 34).
   - No short between neighbouring J1 pads.
3. **Fit:**
   - Panel in the front shell, tail into J1 and latched: no twist, a slight bow, no strain at the stiffener. Note how much stiffener stays outside (3.5 − that = the real `J1_INSERT`, for any rev C).
   - The GCT FFC seats and latches in J2, as on rev A.
   - Carrier on the posts with the screws in.
   - Back shell on: nothing presses on the tail or J1. Check with clay, as for J2 ([rev A: depth behind J2](../display-carrier/README.md#depth-behind-j2-checked-2026-11-27)).
4. **First light,** as with rev A ([ROADMAP §2](../../ROADMAP.md), `docs/hardware_checklist.md` MB08): `info` says `TE seen`, and `lcd pattern` shows rotation and colours. Also scroll a long history and look for tearing or bad pixels.

## Open questions

- **The picture centring rests on filing the FPC-end wall** (~0.3 mm, `../enclosure/model/README.md`): the module edge sits 0.06 past the unfiled wall, and the pins now fix the module on the carrier.
- **J1's x also rests on the module's length** (69.30, datasheet, untoleranced): H3/H4 are placed from the far end, J1 from the FPC end. A few tenths either way is inside the 1.0 slack.
- **The panel's FPC end is no longer covered by the carrier** over the notch. Check at the fit (test 3) that nothing relied on the carrier to hold the panel against the lip there.
- **J1's x rests on hand calipers** (measurement 2, readings to ~0.2 mm; the fold sits in a recess in the module's edge, so it adds nothing) **and on `J1_INSERT`**, a datasheet bound, not a measurement. The 1.0 mm slack covers both.
