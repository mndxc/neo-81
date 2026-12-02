# TI-81 case model with the rev 1 boards (fit check)

A parametric OpenSCAD model of the TI-81 case, with the KiCad 3D models of both rev 1 boards placed in it: the main board (`h7b0-board`) and the display carrier. It's for checking fit: stack heights, clearances, the FFC route and the cell. It is **not** a model accurate enough to make a replacement shell from (yet).

| File | What it does |
|---|---|
| `ti81_case.scad` | The case, panel, cell, FFC and keycaps, plus the imported boards. Every dimension is tagged `[cal]`, `[kicad]`, `[photo]` or `[guess]` |
| `export_boards.sh` | Exports both boards from KiCad as meshes (bare board + parts) into `boards/`. Read-only on the frozen board files. Re-run it after any board change |
| `check_fit.py` | Places the same meshes as the `.scad` (reads its parameters) and prints the clearances that matter |
| `render.sh` | Renders the check views to `renders/` |
| `stl_to_binary.py` | Used by `export_boards.sh` |

`boards/` and `renders/` are generated and gitignored.

```sh
./export_boards.sh        # once, and after a board change
python3 check_fit.py
./render.sh               # or open ti81_case.scad in OpenSCAD and press F5
```

In OpenSCAD's Customizer (Window → Customizer) you can hide parts, pull the shells apart (`explode`) or cut the model in half (`section`).

## Frame

X across (+ to the right, seen from the front), Y along the case (0 at the outside of the keypad end), Z through it (0 at the seam, + toward the keys). The boards are placed with the mapping already used for the FFC (`display-carrier/README.md`, open item 5): main board x = 185.92 − bay x, y = bay y − 2.0. The front-shell photo `IMG_5015` confirms it: the main board's screw bosses scale to 42.3 mm apart (board: 42.35) and the case length to 173.6 mm (caliper: 173.8).

## Sources

- **Outline** 80.8 × 173.8 mm, corner radii 8.3 (keypad end) and 3.65 (display end): the 2025 `CalcFrontShell.FCStd` sketch.
- **Display bay, lip, posts, depth under the board**: `../CASE_MEASUREMENTS.md`.
- **Board positions, keys, holes, notches, USB-C, battery recess outline**: the KiCad files (`Dwgs.User` has the "battery recess, estimated" rectangle).
- **Bay top wall position, back shell depth, cap sizes**: the 2026-12-02 photos `IMG_5011`–`IMG_5024`.

## Results (2026-12-02, with the guessed thicknesses below)

| Check | Result |
|---|---|
| Tallest part on the main board's back | 9.39 mm (J6 header area, main ≈ 117, 81): **1.1 mm** to the back shell floor |
| Main board vs a 48 × 68 × 8 cell in the recess | **J4 (2.0 mm) is over the cell: 0.4 mm gap**, before the ~0.8 mm insulating sheet, so it doesn't fit. A cell ≤ ~50 mm long (keypad end of the recess) clears J4; or move the cell, or use a 7 mm cell. The FFC also crosses the cell's top end |
| Carrier parts vs the back shell floor | 4.3 mm spare |
| Carrier vs the main board where they overlap (6.6 mm strip) | 2.3 mm gap |
| Bezel in front of the panel at the top end | 2.2 mm |
| Main board front to the front face | 3.5 mm for the rubber keypad and the front skin |

The first and last two rows depend on the `[guess]` numbers. Treat them as "probably fine, confirm", not as checked.

## What to measure next (caliper)

These are the `[guess]`/`[photo]` numbers that move the results most:

1. **Overall thickness** at the keypad end and at the display end (calculator closed, not over the keys).
2. **Back shell depth**: seam to the outside of the back, at the middle of the battery door.
3. **Front shell depth over the keypad**: seam to the front face, beside the keys.
4. **Rim to lip** with the depth rod, at both ends of the display bay (pins down the 6° incline).
5. **Top outer edge to the top inner wall of the display bay** (sets `BAY_TOP_Y`; photo says 7.7 mm).
6. A keycap's width, height and how far it stands proud of the front face.

Update the parameters at the top of `ti81_case.scad`, change the tag to `[cal]`, then re-run `check_fit.py`.

## Not modelled

The slide-on cover, the battery door, ribs, the rubber keypad sheet, screw bosses in the back shell, the foam strip, and the shells' edge rounding. The USB-C opening is a plain rectangle where J2 meets the bottom wall: the original case has no such opening, so it has to be cut.
