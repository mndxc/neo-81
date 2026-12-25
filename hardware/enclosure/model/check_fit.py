"""Numerical fit check for ti81_case.scad: places the KiCad meshes exactly as the .scad does and
reports the clearances that matter. Reads the parameters from ti81_case.scad, so the two agree.

    python3 check_fit.py            (after ./export_boards.sh)
"""
import math
import re
import struct
from pathlib import Path

import numpy as np

HERE = Path(__file__).parent
SCAD = (HERE / "ti81_case.scad").read_text()


def p(name):
    m = re.search(rf"^{name}\s*=\s*([-\d.]+)", SCAD, re.M)
    return float(m.group(1))


def pv(name):
    m = re.search(rf"^{name}\s*=\s*\[([^\]]*)\]", SCAD, re.M)
    return [float(v) for v in m.group(1).split(",")]


BACK_DEPTH, BACK_WALL, DEPTH_UNDER = p("BACK_DEPTH"), p("BACK_WALL"), p("DEPTH_UNDER")
BAY_W, BAY_TOP_Y, LIP_Z, TILT = p("BAY_W"), p("BAY_TOP_Y"), p("LIP_Z_POSTS"), p("TILT")
POST_BAY_Y, BOARD_Y0 = p("POST_BAY_Y"), p("BOARD_Y0")
PANEL, CELL, CELL_C = pv("PANEL"), pv("CELL"), pv("CELL_C")
J3_BOX, J3_H = pv("J3_BOX"), p("J3_H")
FRONT_AT_BOT, FRONT_AT_TOP, CASE_L = p("FRONT_AT_BOT"), p("FRONT_AT_TOP"), p("CASE_L")

FLOOR_Z = -BACK_DEPTH + BACK_WALL
BOARD_BACK_Z = FLOOR_Z + DEPTH_UNDER
POST_Y = BAY_TOP_Y - POST_BAY_Y
MAIN_CX, MAIN_Y0 = 148.678, BOARD_Y0 - 2.0
CELL_TOP = FLOOR_Z + CELL[2]
CELL_CX, CELL_CY = CELL_C


def load(name):
    d = (HERE / "boards" / name).read_bytes()
    n = struct.unpack("<I", d[80:84])[0]
    rec = np.frombuffer(d[84:84 + 50 * n], dtype=[("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
    return rec["v"].reshape(-1, 3).astype(np.float64)


def tilt(v):
    a = math.radians(TILT)
    y, z = v[:, 1] - POST_Y, v[:, 2] - LIP_Z
    out = v.copy()
    out[:, 1] = POST_Y + y * math.cos(a) - z * math.sin(a)
    out[:, 2] = LIP_Z + y * math.sin(a) + z * math.cos(a)
    return out


def main_xf(v):
    return v + [-MAIN_CX, MAIN_Y0, BOARD_BACK_Z]


def carrier_xf(v):
    v = v * [-1, 1, -1] + [BAY_W / 2 + 50, BOARD_Y0 + 50, LIP_Z - PANEL[2]]
    return tilt(v)


def case2main(x, y):
    return x + MAIN_CX, MAIN_Y0 - y


def box_tris(x0, y0, z0, x1, y1, z1):
    """The 12 triangles of a box, as (36, 3) vertices."""
    c = np.array([[x, y, z] for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], float)
    q = [(0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)]
    return np.vstack([c[[a, b, d, a, d, e]] for a, b, d, e in q])


# J3 (battery connector) has no KiCad 3D model, so the exported mesh lacks it: add its box here.
J3_TRIS = main_xf(box_tris(J3_BOX[0], -J3_BOX[3], -J3_H, J3_BOX[2], -J3_BOX[1], 0))
main_parts = np.vstack([main_xf(load("h7b0-board-parts.stl")), J3_TRIS])
car_parts = carrier_xf(load("display-carrier-rev-b-parts.stl"))
car_pcb = carrier_xf(load("display-carrier-rev-b-pcb.stl"))

print(f"Stack (Z from the seam): back outside {-BACK_DEPTH:.1f}, floor {FLOOR_Z:.1f}, "
      f"main board {BOARD_BACK_Z:.1f}..{BOARD_BACK_Z + 1.6:.1f}, lip at posts {LIP_Z:.1f}, "
      f"front face {FRONT_AT_BOT:.1f} (keypad end) .. {FRONT_AT_TOP:.1f} (top end)")
print()

# 1. Main board back parts vs the back shell floor and the cell.
back = main_parts[main_parts[:, 2] < BOARD_BACK_Z - 0.01]
i = np.argmin(back[:, 2])
mx, my = case2main(back[i, 0], back[i, 1])
print(f"1. Tallest main-board back part: {BOARD_BACK_Z - back[i, 2]:.2f} mm, at main ({mx:.1f}, {my:.1f}); "
      f"clearance to the floor {back[i, 2] - FLOOR_Z:.2f} mm")
over_cell = back[(abs(back[:, 0] - CELL_CX) < CELL[0] / 2) & (abs(back[:, 1] - CELL_CY) < CELL[1] / 2)]
if len(over_cell):
    j = np.argmin(over_cell[:, 2])
    mx, my = case2main(over_cell[j, 0], over_cell[j, 1])
    print(f"   Over the cell ({CELL[0]:.0f} x {CELL[1]:.0f} x {CELL[2]:.1f}): tallest part "
          f"{BOARD_BACK_Z - over_cell[j, 2]:.2f} mm at main ({mx:.1f}, {my:.1f}); "
          f"gap to the cell {over_cell[j, 2] - CELL_TOP:.2f} mm")

# 2. Carrier parts vs the floor.
k = np.argmin(car_parts[:, 2])
print(f"2. Carrier: lowest part at Z {car_parts[k, 2]:.2f}, Y {car_parts[k, 1]:.1f}; "
      f"clearance to the back shell floor {car_parts[k, 2] - FLOOR_Z:.2f} mm")

# 3. Carrier (board + parts) vs the main board where they overlap in plan.
car_all = np.vstack([car_pcb, car_parts])
car_y_min = car_all[:, 1].min()
main_top_y = MAIN_Y0 - 47.75
print(f"3. Carrier reaches down to Y {car_y_min:.1f}; main board top edge at Y {main_top_y:.1f}: "
      f"overlap {max(0, main_top_y - car_y_min):.1f} mm")
strip = back[back[:, 1] > car_y_min - 0.5]
car_strip = car_all[car_all[:, 1] < main_top_y + 0.5]
if len(car_strip):
    car_front = car_strip[:, 2].max()
    low = strip[:, 2].min() if len(strip) else BOARD_BACK_Z
    print(f"   In that strip: carrier front face up to Z {car_front:.2f}, main board back / parts down to "
          f"Z {low:.2f} -> gap {low - car_front:.2f} mm")

# 4. Panel front vs the front face at the top end.
a = math.radians(TILT)
z_top = LIP_Z + POST_BAY_Y * math.sin(a)
y_top = POST_Y + POST_BAY_Y * math.cos(a)
f_top = FRONT_AT_BOT + (FRONT_AT_TOP - FRONT_AT_BOT) * y_top / CASE_L
print(f"4. Panel front at the top end: Z {z_top:.2f}; front face there {f_top:.2f}: "
      f"{f_top - z_top:.2f} mm of bezel in front of the lip")

# 5. Main board front vs the front face (room for the rubber keypad).
print(f"5. Main board front Z {BOARD_BACK_Z + 1.6:.2f}; front face {FRONT_AT_BOT:.2f} .. "
      f"{FRONT_AT_BOT + (FRONT_AT_TOP - FRONT_AT_BOT) * main_top_y / CASE_L:.2f} over the keypad: "
      f"{FRONT_AT_BOT - BOARD_BACK_Z - 1.6:.2f} mm for keypad + skin at the bottom")

# 6. Display position across the bay (the picture should be centred on the case).
PANEL_SHIFT, WALL_RELIEF = p("PANEL_SHIFT"), p("WALL_RELIEF")
LIP_W = p("LIP_W")
p_x0 = (BAY_W - PANEL[0]) / 2 - PANEL_SHIFT          # module's FPC-end edge, bay x
aa_c = p_x0 + 8.50 + 57.60 / 2
print(f"6. Display shifted {PANEL_SHIFT:.2f} mm toward the FPC-end wall: picture {aa_c - BAY_W / 2:+.2f} mm off the bay and window "
      f"centre (the window is centred on the bay; both sit ~0.23 off the case centreline); module edge {p_x0:+.2f} mm from the wall (+{WALL_RELIEF:.2f} relief); far end rests "
      f"{p_x0 + PANEL[0] - (BAY_W + LIP_W) / 2:+.2f} mm on the lip (negative = needs a shim/ledge)")

# 7. Panel vs the top wall and the posts' tabs (it floats between them; carrier rev B's J1 sets it).
PANEL_OFF_WALL, TAB_GAP, TAB_SANDING = p("PANEL_OFF_WALL"), p("TAB_GAP"), p("TAB_SANDING")
print(f"7. Panel {PANEL_OFF_WALL:.2f} mm off the top-wall bumps; its bottom edge {TAB_GAP + TAB_SANDING - PANEL_OFF_WALL:.2f} mm "
      f"from the post tabs (0 = resting on them, the datum)")

# 8. Picture vs the window, top to bottom (active area 43.20, centred on the module's 50.20 width).
WIN_TOP, LIP_H = p("WIN_TOP"), p("LIP_H")
aa0 = PANEL_OFF_WALL + (PANEL[1] - 43.20) / 2
print(f"8. Window {WIN_TOP:.2f}-{WIN_TOP + LIP_H:.2f} from the bumps, picture {aa0:.2f}-{aa0 + 43.20:.2f}: centres "
      f"{(aa0 + 21.60) - (WIN_TOP + LIP_H / 2):+.2f} mm apart; hidden {WIN_TOP - aa0:.2f} at the top, "
      f"{aa0 + 43.20 - WIN_TOP - LIP_H:.2f} at the bottom (~{(WIN_TOP - aa0) / 0.18:.1f} and ~{(aa0 + 43.20 - WIN_TOP - LIP_H) / 0.18:.1f} rows)")
