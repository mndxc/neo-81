"""How big a pouch cell fits in the back shell, with the boards as exported (fitted parts only).

Builds a height map of the free space above the back shell's floor: every triangle of the main
board, the carrier (both with parts) and the FFC is rasterised, and each 0.25 mm cell keeps the
lowest Z of anything above it. Then, for each cell thickness, it finds the largest rectangle
(axis-aligned) where  free height >= thickness + MARGIN.

    python3 battery_space.py         (after ./export_boards.sh)

Uses the same placement and parameters as check_fit.py / ti81_case.scad.
"""
import math

import numpy as np

import check_fit as cf   # prints check_fit's report first; reuses its transforms and parameters

MARGIN = 0.8          # insulating sheet + swelling over the cell's life (CASE_MEASUREMENTS.md)
STEP = 0.25
SIDE_WALL = cf.p("SIDE_WALL")
CASE_W, CASE_L = cf.p("CASE_W"), cf.p("CASE_L")
R_BOTTOM, R_TOP = cf.p("R_BOTTOM"), cf.p("R_TOP")
# Back shell screw bosses at the two bottom screws (IMG_5015: X +-19.5, Y ~5; they line up with
# the main board's bottom notches at main (129.63 / 167.73, 158.55)).
BOSSES = [(129.63 - cf.MAIN_CX, cf.MAIN_Y0 - 158.55), (167.73 - cf.MAIN_CX, cf.MAIN_Y0 - 158.55)]
BOSS_R = cf.p("POST_BACK_R")
FLOOR_W, FLOOR_Y0, FLOOR_Y1 = cf.p("FLOOR_W"), cf.p("FLOOR_Y0"), cf.p("FLOOR_Y1")
# Candidate cells, W x L x T (mm) from the sellers' pages, protection board included
CELLS = [("Adafruit #328, 2500 mAh", 50, 60, 7.3), ("same, if it measures 7.8", 50, 60, 7.8),
         ("Adafruit #2011, 2000 mAh", 36, 60, 7.0),
         ("SparkFun PRT-13855, 2000 mAh (web page size)", 49.2, 68.8, 5.6),
         ("SparkFun PRT-13855 (datasheet size)", 54, 60, 5.8)]

xs = np.arange(-CASE_W / 2, CASE_W / 2, STEP) + STEP / 2
ys = np.arange(0, CASE_L, STEP) + STEP / 2
X, Y = np.meshgrid(xs, ys)
ceiling = np.full(X.shape, 50.0)


def inside_outline(x, y, inset):
    w = CASE_W / 2 - inset
    ok = (abs(x) <= w) & (y >= inset) & (y <= CASE_L - inset)
    for r, cy in ((R_BOTTOM - inset, inset + R_BOTTOM - inset), (R_TOP - inset, CASE_L - R_TOP)):
        cx = w - r
        corner = (abs(x) > cx) & (abs(y - cy) > 0) & ((y < cy) if cy < CASE_L / 2 else (y > cy))
        ok &= ~corner | ((abs(x) - cx) ** 2 + (y - cy) ** 2 <= r * r)
    return ok


# A cell lies on the flat floor: the sloped sides and the foam strip don't count.
interior = (inside_outline(X, Y, SIDE_WALL) & (abs(X) <= FLOOR_W / 2)
            & (Y >= FLOOR_Y0) & (Y <= min(FLOOR_Y1, cf.p("FOAM_Y"))))


def rasterise(v):
    """v: (n*3, 3) triangle vertices in case coords. Lowers `ceiling` under every triangle."""
    tri = v.reshape(-1, 3, 3)
    for t in tri:
        x0, x1 = t[:, 0].min(), t[:, 0].max()
        y0, y1 = t[:, 1].min(), t[:, 1].max()
        i0 = max(int((x0 + CASE_W / 2) / STEP), 0)
        i1 = min(int((x1 + CASE_W / 2) / STEP) + 1, len(xs))
        j0 = max(int(y0 / STEP), 0)
        j1 = min(int(y1 / STEP) + 1, len(ys))
        if i0 >= i1 or j0 >= j1:
            continue
        zmin = t[:, 2].min()
        if i1 - i0 <= 2 and j1 - j0 <= 2:       # small triangle: its bbox is close enough
            sub = ceiling[j0:j1, i0:i1]
            np.minimum(sub, zmin, out=sub)
            continue
        px, py = X[j0:j1, i0:i1], Y[j0:j1, i0:i1]
        (ax, ay), (bx, by), (cx, cy) = t[0, :2], t[1, :2], t[2, :2]
        d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(d) < 1e-12:
            continue
        l1 = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / d
        l2 = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / d
        tol = STEP / max(abs(d), 1e-6) * 4
        m = (l1 >= -tol) & (l2 >= -tol) & (1 - l1 - l2 >= -tol)
        sub = ceiling[j0:j1, i0:i1]
        sub[m] = np.minimum(sub[m], zmin)


rasterise(cf.main_xf(cf.load("h7b0-board-pcb.stl")))
rasterise(cf.main_parts)
# J3's plug and the turn of its wires, on the cell side of the connector (J3 itself is in main_parts)
jx = (cf.J3_BOX[0] + cf.J3_BOX[2]) / 2 - cf.MAIN_CX
jy = cf.MAIN_Y0 - cf.J3_BOX[1]
rasterise(cf.box_tris(jx - 2.9, jy, cf.BOARD_BACK_Z - cf.J3_H, jx + 2.9, jy + cf.p("J3_PLUG") + cf.p("J3_WIRE"),
                      cf.BOARD_BACK_Z))
rasterise(cf.car_pcb)
rasterise(cf.car_parts)

# FFC: flat 26 mm strip from the carrier's J2 (Z panel_back-2) up to J4 on the main board (Z board_back-1)
ax_, ay_ = 146.1 - cf.MAIN_CX, cf.MAIN_Y0 - 51.5
bx_, by_ = 146.19 - cf.MAIN_CX, cf.MAIN_Y0 - 94.3
za, zb = cf.LIP_Z - cf.PANEL[2] - 2.0, cf.BOARD_BACK_Z - 1.0
m = (abs(X - (ax_ - 0)) <= 13.2) & (Y <= ay_) & (Y >= by_)
zf = za + (zb - za) * (ay_ - Y) / (ay_ - by_)
ceiling[m] = np.minimum(ceiling[m], zf[m])

for bxx, byy in BOSSES:
    ceiling[(X - bxx) ** 2 + (Y - byy) ** 2 <= BOSS_R ** 2] = cf.FLOOR_Z

free = np.where(interior, ceiling - cf.FLOOR_Z, 0.0)


def largest_rect(ok):
    """Largest area all-True axis-aligned rectangle in a boolean grid (histogram method)."""
    rows, cols = ok.shape
    h = np.zeros(cols, dtype=int)
    best = (0, None)
    for r in range(rows):
        h = np.where(ok[r], h + 1, 0)
        stack = []
        for c in range(cols + 1):
            cur = h[c] if c < cols else 0
            start = c
            while stack and stack[-1][1] >= cur:
                s, hh = stack.pop()
                area = hh * (c - s)
                if area > best[0]:
                    best = (area, (r - hh + 1, r, s, c - 1))
                start = s
            stack.append((start, cur))
    return best[1]


print()
print(f"Free space above the back shell floor (Z {cf.FLOOR_Z:.1f}); {MARGIN} mm kept over the cell "
      f"for the insulating sheet and swelling; flat floor {FLOOR_W} mm wide [photo].")
print("Board back is {:.1f} mm above the floor (caliper).".format(cf.BOARD_BACK_Z - cf.FLOOR_Z))
print()
print(" cell T | largest W x L (mm)   | area cm2 | volume cm3 | ~mAh (100/cm3) | X range        | Y range")
for T in (5.0, 6.0, 7.0, 8.0, 9.0, 9.5):
    ok = free >= T + MARGIN
    r = largest_rect(ok)
    if not r:
        print(f"  {T:4.1f}  | none")
        continue
    r0, r1, c0, c1 = r
    w = (c1 - c0 + 1) * STEP
    l = (r1 - r0 + 1) * STEP
    vol = w * l * T / 1000
    print(f"  {T:4.1f}  | {w:5.1f} x {l:5.1f}        | {w * l / 100:7.1f}  | {vol:8.1f}   | {vol * 100:8.0f}       "
          f"| {xs[c0] - STEP / 2:6.1f}..{xs[c1] + STEP / 2:5.1f} | {ys[r0] - STEP / 2:6.1f}..{ys[r1] + STEP / 2:6.1f}")



def best_place(w, l, t):
    """Centre (x, y) with the most room round a w x l x t cell, and that room (mm a side, both axes); None if it doesn't fit."""
    bad = np.pad(np.cumsum(np.cumsum(free < t + MARGIN, 0), 1), ((1, 0), (1, 0)))
    for m in np.arange(6, -0.01, -STEP):
        nx, ny = math.ceil((w + 2 * m) / STEP), math.ceil((l + 2 * m) / STEP)
        n = bad[ny:, nx:] - bad[:-ny, nx:] - bad[ny:, :-nx] + bad[:-ny, :-nx]
        j, i = np.where(n == 0)
        if len(i):
            k = np.argmin(abs(xs[i] - STEP / 2 + nx * STEP / 2))      # nearest the centreline
            return xs[i[k]] - STEP / 2 + nx * STEP / 2, ys[j[k]] - STEP / 2 + ny * STEP / 2, m
    return None


print()
print("Cells you can buy (room = clear mm on every side, above the 0.8 over the top):")
for name, w, l, t in CELLS:
    for how, a, b in (("along the case ", w, l), ("across the case", l, w)):
        r = best_place(a, b, t)
        print(f"  {name:46s} {how}: " + (f"fits, room {r[2]:.2f}, centre X {r[0]:+.1f} Y {r[1]:.1f}" if r else "does NOT fit"))

# What limits the space: the tallest things the cell runs into
print()
print("Free height (mm above the floor) on a 10 mm grid, interior only; '.' = outside, rows from the top end:")
for yy in np.arange(165, 0, -10):
    row = []
    for xx in np.arange(-35, 36, 10):
        j, i = int(yy / STEP), int((xx + CASE_W / 2) / STEP)
        row.append("   ." if not interior[j, i] else f"{free[j-20:j+20, i-20:i+20].min():4.1f}")
    print(f"  Y {yy:5.0f}: " + " ".join(row))
np.save(cf.HERE / "boards" / "free_height.npy", free)
