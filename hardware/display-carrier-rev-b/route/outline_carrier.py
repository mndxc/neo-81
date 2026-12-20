"""Draw the rev B display carrier's outline (Edge.Cuts) with KiCad's Python API.

Run with KiCad's bundled Python, from hardware/display-carrier-rev-b, BEFORE route/route_carrier.py
(which fills the zones):
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/outline_carrier.py

It deletes every Edge.Cuts item, redraws the outline and resizes both GND zones to it. Re-running
gives the same board. Coordinates are bay coordinates (README "Coordinates"); board origin (50, 50).

Rev B (2026-12-20): rev A's tail slot is gone. A notch runs in from the left edge to J1's mouth,
so the panel's tail lies flat behind the panel, crosses the notch and rises into J1 with no U-turn
(README "Tail notch"). Its size comes from route/geometry.py, shared with route_carrier.py.
Everything else is rev A's outline: the keypad end copies the original TIETL display board
(rev A README "Outline from the TIETL"): edge 5.0 mm past the hole line, two 4.8 mm U-notches for
the main board's top screws, r 3.0 corner cuts.
"""
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from geometry import NOTCH_X1, NOTCH_Y0, NOTCH_Y1, NOTCH_R   # noqa: E402

OX, OY = 50.0, 50.0
PCB = 'display-carrier-rev-b.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
MM = pcbnew.FromMM
EDGE_W = 0.05

X_L, X_R = 3.0, 73.47          # carrier side edges
Y_T = 1.0                      # top edge
HOLE_Y = 51.72                 # H1/H2 centres
Y_B = HOLE_Y + 5.0             # keypad edge, as on the TIETL
SCREW_R = 2.4                  # 4.8 mm wide U-notch
SCREW_CY = HOLE_Y + SCREW_R    # notch bottom (top of the U) on the hole line
SCREW_X = (16.065, 58.415)     # main-board top screws
CUT_R = 3.0                    # corner cuts
CUT_CX = (0.5, 73.97)          # TIETL body corners (bay x) at y = Y_B
TOP_R = 1.0                    # top-corner radius


def pt(x, y):
    return pcbnew.VECTOR2I(MM(x + OX), MM(y + OY))


def seg(a, b):
    s = pcbnew.PCB_SHAPE(B)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(pt(*a))
    s.SetEnd(pt(*b))
    s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(MM(EDGE_W))
    B.Add(s)


def arc(a, m, b):
    s = pcbnew.PCB_SHAPE(B)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetArcGeometry(pt(*a), pt(*m), pt(*b))
    s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(MM(EDGE_W))
    B.Add(s)


def on_circle(cx, cy, r, deg):
    return (cx + r * math.cos(math.radians(deg)), cy + r * math.sin(math.radians(deg)))


# ---- clean slate -------------------------------------------------------------
for d in list(B.GetDrawings()):
    if d.GetLayer() == pcbnew.Edge_Cuts:
        B.Delete(d)

# ---- top and right side ------------------------------------------------------
arc((X_L, Y_T + TOP_R), on_circle(X_L + TOP_R, Y_T + TOP_R, TOP_R, 225), (X_L + TOP_R, Y_T))
seg((X_L + TOP_R, Y_T), (X_R - TOP_R, Y_T))
arc((X_R - TOP_R, Y_T), on_circle(X_R - TOP_R, Y_T + TOP_R, TOP_R, 315), (X_R, Y_T + TOP_R))

yl = Y_B - math.sqrt(CUT_R ** 2 - (X_L - CUT_CX[0]) ** 2)
yr = Y_B - math.sqrt(CUT_R ** 2 - (CUT_CX[1] - X_R) ** 2)
seg((X_R, Y_T + TOP_R), (X_R, yr))

# ---- left side with the tail notch -------------------------------------------
# Square outer corners at the left edge; r NOTCH_R inside corners (router bit) at the deep end.
r = NOTCH_R
seg((X_L, Y_T + TOP_R), (X_L, NOTCH_Y0))
seg((X_L, NOTCH_Y0), (NOTCH_X1 - r, NOTCH_Y0))
arc((NOTCH_X1 - r, NOTCH_Y0), on_circle(NOTCH_X1 - r, NOTCH_Y0 + r, r, 315), (NOTCH_X1, NOTCH_Y0 + r))
seg((NOTCH_X1, NOTCH_Y0 + r), (NOTCH_X1, NOTCH_Y1 - r))
arc((NOTCH_X1, NOTCH_Y1 - r), on_circle(NOTCH_X1 - r, NOTCH_Y1 - r, r, 45), (NOTCH_X1 - r, NOTCH_Y1))
seg((NOTCH_X1 - r, NOTCH_Y1), (X_L, NOTCH_Y1))
seg((X_L, NOTCH_Y1), (X_L, yl))

# ---- corner cuts and the keypad edge with the two screw notches ---------------
a0 = math.degrees(math.atan2(yl - Y_B, X_L - CUT_CX[0]))
arc((X_L, yl), on_circle(CUT_CX[0], Y_B, CUT_R, a0 / 2), (CUT_CX[0] + CUT_R, Y_B))
a1 = math.degrees(math.atan2(yr - Y_B, X_R - CUT_CX[1])) % 360   # ~260 deg
arc((CUT_CX[1] - CUT_R, Y_B), on_circle(CUT_CX[1], Y_B, CUT_R, (180 + a1) / 2), (X_R, yr))

x = CUT_CX[0] + CUT_R
for nx in sorted(SCREW_X):
    seg((x, Y_B), (nx - SCREW_R, Y_B))
    seg((nx - SCREW_R, Y_B), (nx - SCREW_R, SCREW_CY))
    arc((nx - SCREW_R, SCREW_CY), (nx, SCREW_CY - SCREW_R), (nx + SCREW_R, SCREW_CY))
    seg((nx + SCREW_R, SCREW_CY), (nx + SCREW_R, Y_B))
    x = nx + SCREW_R
seg((x, Y_B), (CUT_CX[1] - CUT_R, Y_B))

# ---- GND zones: the bounding rectangle (fills clip to the edge) -------------
for z in B.Zones():
    o = z.Outline()
    o.RemoveAllContours()
    o.NewOutline()
    for p in ((X_L, Y_T), (X_R, Y_T), (X_R, Y_B), (X_L, Y_B)):
        o.Append(pt(*p))

B.Save(PCB)
print('outline: notch x %.2f-%.2f, y %.2f-%.2f (r %.1f inside corners); keypad edge y %.2f'
      % (X_L, NOTCH_X1, NOTCH_Y0, NOTCH_Y1, NOTCH_R, Y_B))
