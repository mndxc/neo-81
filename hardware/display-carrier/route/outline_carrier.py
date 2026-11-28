"""Draw the display carrier's outline (Edge.Cuts) with KiCad's Python API.

Run with KiCad's bundled Python, from hardware/display-carrier, BEFORE
route/route_carrier.py (which fills the zones):
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3 route/outline_carrier.py

It deletes every Edge.Cuts item, redraws the outer outline and the FPC tail
slot, and resizes both GND zones to the outline. Re-running gives the same board.
Coordinates are bay coordinates (README "Coordinates"); board origin (50, 50).

The keypad end copies the original TIETL display board (version B), measured
from IMG_4987 / IMG_4988 on 2026-11-28 (README "Outline from the TIETL"):
  * edge 5.0 mm past the mounting-hole line (was 2.0), so the screw holes sit
    in solid "horns" like the TIETL's;
  * two U-notches, 4.8 mm wide, reaching to the hole line, centred on the main
    board's two top screws (main-board x 127.5 / 169.85 -> bay x 58.415 / 16.065);
  * concave corner cuts, r 3.0, centred on the TIETL's body corners
    (bay x 0.5 / 73.97 at the keypad edge).

FPC tail slot (README "Slot clearance", 2026-11-28): x 17.05-19.55, y 18.7-47.2
(28.5 mm long for the 25.5 mm tail, ~1.3 mm a side), square ends with r 0.5
corners. The tail is pulled against the slot's left wall where it wraps back
to J1, so the old full-round ends (r 1.25) left only ~25.1 mm there.
"""
import math
import pcbnew

OX, OY = 50.0, 50.0
B = pcbnew.LoadBoard('display-carrier.kicad_pcb')
MM = pcbnew.FromMM
EDGE_W = 0.05

X_L, X_R = 3.0, 73.47          # carrier side edges (unchanged)
Y_T = 1.0                      # top edge (unchanged)
HOLE_Y = 51.72                 # H1/H2 centres
Y_B = HOLE_Y + 5.0             # keypad edge, as on the TIETL
NOTCH_R = 2.4                  # 4.8 mm wide U-notch
NOTCH_CY = HOLE_Y + NOTCH_R    # notch bottom (top of the U) on the hole line
NOTCH_X = (16.065, 58.415)     # main-board top screws
CUT_R = 3.0                    # corner cuts
CUT_CX = (0.5, 73.97)          # TIETL body corners (bay x) at y = Y_B
TOP_R = 1.0                    # existing top-corner radius
SLOT_X = (17.05, 19.55)        # FPC tail slot
SLOT_Y = (18.7, 47.2)
SLOT_R = 0.5                   # inside corner radius (router bit)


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

# ---- FPC tail slot: rectangle with r SLOT_R corners --------------------------
(x0, x1), (y0, y1), r = SLOT_X, SLOT_Y, SLOT_R
seg((x0 + r, y0), (x1 - r, y0))
seg((x1, y0 + r), (x1, y1 - r))
seg((x1 - r, y1), (x0 + r, y1))
seg((x0, y1 - r), (x0, y0 + r))
for cx, cy, deg in ((x0 + r, y0 + r, 225), (x1 - r, y0 + r, 315),
                    (x1 - r, y1 - r, 45), (x0 + r, y1 - r, 135)):
    a = on_circle(cx, cy, r, deg - 45)
    b = on_circle(cx, cy, r, deg + 45)
    arc(a, on_circle(cx, cy, r, deg), b)

# ---- top and sides -----------------------------------------------------------
arc((X_L, Y_T + TOP_R), on_circle(X_L + TOP_R, Y_T + TOP_R, TOP_R, 225), (X_L + TOP_R, Y_T))
seg((X_L + TOP_R, Y_T), (X_R - TOP_R, Y_T))
arc((X_R - TOP_R, Y_T), on_circle(X_R - TOP_R, Y_T + TOP_R, TOP_R, 315), (X_R, Y_T + TOP_R))

# corner cuts: where each r 3.0 circle meets the side edge and the keypad edge
yl = Y_B - math.sqrt(CUT_R ** 2 - (X_L - CUT_CX[0]) ** 2)
yr = Y_B - math.sqrt(CUT_R ** 2 - (CUT_CX[1] - X_R) ** 2)
seg((X_L, Y_T + TOP_R), (X_L, yl))
seg((X_R, Y_T + TOP_R), (X_R, yr))

a0 = math.degrees(math.atan2(yl - Y_B, X_L - CUT_CX[0]))
arc((X_L, yl), on_circle(CUT_CX[0], Y_B, CUT_R, a0 / 2), (CUT_CX[0] + CUT_R, Y_B))
a1 = math.degrees(math.atan2(yr - Y_B, X_R - CUT_CX[1])) % 360   # ~260 deg
arc((CUT_CX[1] - CUT_R, Y_B), on_circle(CUT_CX[1], Y_B, CUT_R, (180 + a1) / 2), (X_R, yr))

# ---- keypad edge with the two screw notches -------------------------------
x = CUT_CX[0] + CUT_R
for nx in NOTCH_X if NOTCH_X[0] < NOTCH_X[1] else reversed(NOTCH_X):
    seg((x, Y_B), (nx - NOTCH_R, Y_B))
    seg((nx - NOTCH_R, Y_B), (nx - NOTCH_R, NOTCH_CY))
    arc((nx - NOTCH_R, NOTCH_CY), (nx, NOTCH_CY - NOTCH_R), (nx + NOTCH_R, NOTCH_CY))
    seg((nx + NOTCH_R, NOTCH_CY), (nx + NOTCH_R, Y_B))
    x = nx + NOTCH_R
seg((x, Y_B), (CUT_CX[1] - CUT_R, Y_B))

# ---- GND zones: the bounding rectangle (fills clip to the edge) -------------
for z in B.Zones():
    o = z.Outline()
    o.RemoveAllContours()
    o.NewOutline()
    for p in ((X_L, Y_T), (X_R, Y_T), (X_R, Y_B), (X_L, Y_B)):
        o.Append(pt(*p))

B.Save('display-carrier.kicad_pcb')
print('outline: keypad edge y %.2f, notches at x %s, corner cuts meet the sides at y %.3f / %.3f'
      % (Y_B, NOTCH_X, yl, yr))
