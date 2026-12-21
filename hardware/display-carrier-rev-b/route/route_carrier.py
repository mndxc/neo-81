"""Place and route the rev B display carrier with KiCad's Python API (2026-12-20).

Run with KiCad's bundled Python, from hardware/display-carrier-rev-b, after outline_carrier.py:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/route_carrier.py

It removes every track and via, places J1, C1-C3, R1 and TP1, draws the route, adds stitching
vias where they fit, fills the zones and saves. Re-running gives the same board. Bay coordinates
(README "Coordinates"); board origin (50, 50). J1's position comes from route/geometry.py.

Route (README "Routing"):
  * Bus (DB0-15, RDX, WRX, DCX, CSX, TE; 21 lines), all on F.Cu, no vias: each line leaves its J1
    pad to the right, turns down in its own column above J2 and fans in. J1's order (DB15 at the
    top ... TE at the bottom) is J2's order right to left, so the L's nest without crossing. B.Cu
    under the bus is unbroken GND.
  * LEDK, LEDA, +3V3, RESX leave the top of J1 and must cross the bus to reach J2 pins 2-10 on its
    left: via to B.Cu, left under J1's body, down, right below the bus, via back up beside J2.
  * +3V3 to VDDI/VCI (J1 9-11), C1-C3 and R1 on F.Cu from J2's +3V3 via, left of the bus.
  * GND: bars and vias at every J1/J2 GND group, pours on both layers, stitching vias.
"""
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import geometry as G   # noqa: E402

OX, OY = 50.0, 50.0
PCB = 'display-carrier-rev-b.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
F_CU, B_CU = pcbnew.F_Cu, pcbnew.B_Cu
MM = pcbnew.FromMM

SIG_W = 0.15     # bus and RESX: 0.15 mm net-class clearance
PWR_W = 0.3      # LEDK, LEDA, +3V3 (backlight ~80 mA total)
GND_W = 0.25
VIA_D, VIA_DRILL = 0.6, 0.3

SEGS, VIAS = [], []          # what this script drew, for the stitching-via check


def pt(x, y):
    return pcbnew.VECTOR2I(MM(x + OX), MM(y + OY))


def bay(v):
    return (pcbnew.ToMM(v.x) - OX, pcbnew.ToMM(v.y) - OY)


def net(name):
    n = B.FindNet(name)
    assert n is not None, name
    return n


def path(layer, netname, w, pts):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        if abs(x1 - x2) < 1e-9 and abs(y1 - y2) < 1e-9:
            continue
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(pt(x1, y1))
        t.SetEnd(pt(x2, y2))
        t.SetWidth(MM(w))
        t.SetLayer(layer)
        t.SetNet(net(netname))
        B.Add(t)
        SEGS.append((layer, x1, y1, x2, y2, w))


def via(netname, x, y):
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(pt(x, y))
    v.SetWidth(MM(VIA_D))
    v.SetDrill(MM(VIA_DRILL))
    v.SetViaType(pcbnew.VIATYPE_THROUGH)
    v.SetLayerPair(F_CU, B_CU)
    v.SetNet(net(netname))
    B.Add(v)
    VIAS.append((x, y))


def fp(ref):
    return [f for f in B.GetFootprints() if f.GetReference() == ref][0]


def place(ref, x, y, deg):
    f = fp(ref)
    f.SetPosition(pt(x, y))
    f.SetOrientationDegrees(deg)
    return f


# ---- clean slate ---------------------------------------------------------
for t in list(B.GetTracks()):
    B.Delete(t)

# ---- J1 -------------------------------------------------------------------
# Rotated 270: mouth (footprint +y) faces -x, toward the panel edge; pads (footprint -y) on +x.
j1 = place('J1', G.J1_X, G.J1_Y, 270)
PADX = G.J1_PAD_X
pad_at = {p.GetNumber(): bay(p.GetPosition()) for p in j1.Pads() if p.GetNumber() != 'MP'}


def j1y(n): return G.J1_Y + 12.75 - 0.5 * n


for n in range(1, 51):
    x, y = pad_at[str(n)]
    assert abs(x - PADX) < 1e-3 and abs(y - j1y(n)) < 1e-3, (n, x, y)
# panel pin 1 (J1 pad 50) is the tail's top conductor: datasheet p. 6, tail centred
assert abs(j1y(50) - (G.TAIL_CY - G.TAIL_W / 2 + 0.5)) < 1e-6

BAR_X = PADX + 0.9       # bars joining a pad group, right of the pad ends (PADX + 0.6)


def bar(netname, pads, w=GND_W):
    for p in pads:
        path(F_CU, netname, w, [(PADX, j1y(p)), (BAR_X, j1y(p))])
    ys = [j1y(p) for p in pads]
    path(F_CU, netname, w, [(BAR_X, min(ys)), (BAR_X, max(ys))])


# J2 is the FPC-05FB since 2026-12-20, placed by revb_pcb.py with every contact where rev A's
# FPC-05F had it (the main board's J4 contract). The route names J2's contacts c = 1..50 left to
# right by rev A's pad numbers; on the FB that is pad 51 - c.
J2X0 = 26.985
def j2x(c): return J2X0 + 0.5 * c   # contact c's centre x (rev A pad c = FB pad 51 - c)


j2 = fp('J2')
j2pad = {p.GetNumber(): p for p in j2.Pads()}
J2Y = round(bay(j2pad['1'].GetPosition())[1], 3)
J2_HALF = pcbnew.ToMM(j2pad['1'].GetSize().y) / 2
for c in range(1, 51):
    x, y = bay(j2pad[str(51 - c)].GetPosition())
    assert abs(x - j2x(c)) < 1e-3 and abs(y - J2Y) < 1e-3, (c, x, y)
J2_TAB_R = max((p for p in j2.Pads() if p.GetNumber() == 'MP'), key=lambda p: p.GetPosition().x)
assert j2.GetOrientationDegrees() == 0
J2_TAB_TOP = bay(J2_TAB_R.GetPosition())[1] - pcbnew.ToMM(J2_TAB_R.GetSize().y) / 2   # rot 0
assert J2_TAB_R.GetNetname() == 'GND' and 49.0 < J2_TAB_TOP < 51.0, J2_TAB_TOP


# ---- bus ------------------------------------------------------------------
bus = [('/DB%d' % (15 - i), 34 - i) for i in range(16)]
bus += [(n, 16 - k) for k, n in enumerate(['/RDX', '/WRX', '/DCX', '/CSX', '/TE'])]
slots = ['/TE', '/CSX', '/DCX', 'GND', '/WRX', 'GND', '/RDX', 'GND',
         '/DB0', '/DB1', '/DB2', '/DB3', 'GND', '/DB4', '/DB5', '/DB6', '/DB7', 'GND',
         '/DB8', '/DB9', '/DB10', '/DB11', 'GND', '/DB12', '/DB13', '/DB14', '/DB15']   # J2 11..37
COL_X0, COL_P = 32.8, 0.8      # bus columns above J2
FAN_Y = 38.6                   # fan-in diagonals start here
C_BUS = 0.3                    # corner chamfer
def col_X(k): return COL_X0 + COL_P * k
def slot_x(k): return j2x(11 + k)


assert max(col_X(k) - slot_x(k) for k in range(27)) + FAN_Y < J2Y - J2_HALF - 0.2   # fan ends above J2's pads
last_k = None
for n, p in bus:
    y = j1y(p)
    k = slots.index(n)
    assert last_k is None or k < last_k, n          # nested L's: higher line, column further right
    last_k = k
    X, x = col_X(k), slot_x(k)
    path(F_CU, n, SIG_W, [(PADX, y), (X - C_BUS, y), (X, y + C_BUS), (X, FAN_Y),
                          (x, FAN_Y + (X - x)), (x, J2Y)])
for k, n in enumerate(slots):
    if n == 'GND':          # J2's interior GND pins: up the fan into the column, via to the B.Cu plane
        X, x = col_X(k), slot_x(k)
        path(F_CU, 'GND', 0.2, [(x, J2Y), (x, FAN_Y + (X - x)), (X, FAN_Y), (X, FAN_Y - 1.2)])
        via('GND', X, FAN_Y - 1.2)

# J1 GND 17 sits between DB0 (19) and RDX (16): stub to a via between those two lines
path(F_CU, 'GND', 0.2, [(PADX, j1y(17)), (PADX + 1.4, j1y(17)), (PADX + 1.7, j1y(17) - 0.25)])
via('GND', PADX + 1.7, j1y(17) - 0.25)

# ---- J1 top: LEDK, LEDA, +3V3, RESX to B.Cu; GND groups to vias ------------
VA, VB = PADX + 1.5, PADX + 2.1
path(F_CU, '/LEDK', PWR_W, [(PADX, j1y(50)), (VA + 0.1, j1y(50))])
via('/LEDK', VA + 0.1, j1y(50))
bar('/LEDA', (46, 47, 48, 49))
path(F_CU, '/LEDA', PWR_W, [(BAR_X, 14.1 - 25.10 + G.J1_Y), (VB - 0.1, 14.1 - 25.10 + G.J1_Y)])
via('/LEDA', VB - 0.1, 14.1 - 25.10 + G.J1_Y)
path(F_CU, '+3V3', PWR_W, [(PADX, j1y(45)), (VA, j1y(45))])
via('+3V3', VA, j1y(45))
bar('GND', (42, 43, 44))
path(F_CU, 'GND', GND_W, [(BAR_X, j1y(43)), (VB, j1y(43))])
via('GND', VB, j1y(43))
path(F_CU, '/RESX', SIG_W, [(PADX, j1y(41)), (VA, j1y(41))])
via('/RESX', VA, j1y(41))
bar('GND', range(35, 41))
path(F_CU, 'GND', GND_W, [(BAR_X, (j1y(37) + j1y(38)) / 2), (VB, (j1y(37) + j1y(38)) / 2)])
via('GND', VB, (j1y(37) + j1y(38)) / 2)

# ---- B.Cu crossing: left under J1, down, right below the bus ---------------
# Nested: the top line (LEDK) runs outermost (left, then lowest); RESX innermost.
VX0 = G.J1_MOUTH_X + 0.9           # B.Cu verticals under J1's body, 0.8 apart
CH = 0.6
RESX_VY = FAN_Y - 0.8              # RESX comes up above the bus fan-in, clear of TE
cross = [('/LEDK', VA + 0.1, j1y(50), PWR_W, 44.3, 28.235, 44.3),
         ('/LEDA', VB - 0.1, 14.1 - 25.10 + G.J1_Y, PWR_W, 43.5, 29.235, 44.3),
         ('+3V3', VA, j1y(45), PWR_W, 42.7, 30.735, 44.3),
         ('/RESX', VA, j1y(41), SIG_W, RESX_VY, 31.985, RESX_VY)]
for i, (n, xv, yv, w, yb, xe, ye) in enumerate(cross):
    vx = VX0 + 0.8 * i
    pts = [(xv, yv), (vx + CH, yv), (vx, yv + CH), (vx, yb - CH), (vx + CH, yb), (xe - (ye > yb) * 0.4, yb)]
    if ye > yb:
        pts += [(xe, yb + 0.4), (xe, ye)]
    path(B_CU, n, w, pts)
    if n != '/RESX':
        via(n, xe, ye)
via('/RESX', 31.985, RESX_VY)

# ---- J2 left end (as rev A): contacts 2-10 -------------------------------------
for netn, xm, pads in (('/LEDK', 28.235, (2, 3)), ('/LEDA', 29.235, (4, 5)), ('+3V3', 30.735, (7, 8))):
    path(F_CU, netn, PWR_W, [(xm, 44.3), (xm, 46.3)])
    for p in pads:
        path(F_CU, netn, 0.2, [(xm, 46.3), (j2x(p), 46.55), (j2x(p), J2Y)])
path(F_CU, '/RESX', SIG_W, [(31.985, RESX_VY), (31.985, J2Y)])
path(F_CU, 'GND', 0.2, [(j2x(1), J2Y), (j2x(1), 46.2), (26.6, 46.2)])
path(F_CU, 'GND', 0.2, [(j2x(6), J2Y), (j2x(6), 45.3)])
via('GND', j2x(6), 45.3)
path(F_CU, 'GND', 0.2, [(j2x(9), J2Y), (j2x(9), 46.0), (31.3975, 45.3)])
via('GND', 31.3975, 45.3)
# J2 contacts 38-50 GND: bar under the body to the right mounting tab (as rev A)
for p in range(38, 51):
    path(F_CU, 'GND', 0.2, [(j2x(p), J2Y), (j2x(p), 48.9)])
path(F_CU, 'GND', 0.2, [(j2x(38), 48.9), (52.8, 48.9), (52.8, J2_TAB_TOP + 0.4)])

# ---- R1 (RESX pull-up) at J1's top, between the +3V3 and RESX vias ---------------------
R1_X, R1_Y = PADX + 3.36, (j1y(45) + j1y(41)) / 2      # rot 270: pad 1 (+3V3) up, pad 2 (RESX) down
r1 = place('R1', R1_X, R1_Y, 270)
r1p = {p.GetNumber(): bay(p.GetPosition()) for p in r1.Pads()}
assert r1p['1'][1] < r1p['2'][1] and abs(r1p['1'][0] - R1_X) < 1e-3, r1p
path(F_CU, '+3V3', PWR_W, [(VA, j1y(45)), (R1_X - 0.3, j1y(45)), r1p['1']])
path(F_CU, '/RESX', SIG_W, [(VA, j1y(41)), (R1_X - 0.3, j1y(41)), r1p['2']])

# ---- J1 bottom: VDDI/VCI with C1-C3, GND ---------------------------------------
RAIL_Y, RAIL_X = (j1y(10)), 31.3
# C2, C3 (100n) in a row right of the GND bar, C1 (10u) below C3 beside the rail (2026-12-20: J1
# moved 1.22 mm right with the measured tail, and the rail can't follow into the bus fan).
C_X, C_Y = (round(PADX + 1.69, 2), round(PADX + 3.24, 2)), 34.6   # rot 270: pad 1 (+3V3) up, pad 2 (GND) down
for ref, cx in zip(('C2', 'C3'), C_X):
    place(ref, cx, C_Y, 270)
    path(F_CU, '+3V3', PWR_W, [(cx, RAIL_Y), (cx, C_Y - 0.775)])
    path(F_CU, 'GND', GND_W, [(cx, C_Y + 0.775), (cx, 36.5)])
    via('GND', cx, 36.5)
C1_X, C1_Y = C_X[1], 39.5
place('C1', C1_X, C1_Y, 270)
path(F_CU, '+3V3', PWR_W, [(RAIL_X, C1_Y - 0.775), (C1_X, C1_Y - 0.775)])
path(F_CU, 'GND', GND_W, [(C1_X, C1_Y + 0.775), (C1_X, C1_Y + 1.8)])
via('GND', C1_X, C1_Y + 1.8)
bar('+3V3', (9, 10, 11), PWR_W)
path(F_CU, '+3V3', PWR_W, [(BAR_X, RAIL_Y), (RAIL_X, RAIL_Y), (RAIL_X, 43.2), (30.735, 43.765), (30.735, 44.3)])
bar('GND', (1, 2, 3, 8))
path(F_CU, 'GND', GND_W, [(BAR_X, min(j1y(1), 36.5)), (BAR_X, 36.5), (C_X[0], 36.5)])   # bar 1-3 down to C2's via

# ---- TP1, silk -----------------------------------------------------------------
f = place('TP1', 62.0, 25.0, 0)
v = f.Value()
v.SetLayer(pcbnew.F_SilkS)
v.SetVisible(True)
v.SetTextSize(pcbnew.VECTOR2I(MM(1.0), MM(1.0)))
v.SetTextThickness(MM(0.15))
v.SetTextAngleDegrees(90)
v.SetPosition(f.GetPosition() + pcbnew.VECTOR2I(0, MM(-3.0)))
for d in B.GetDrawings():
    if d.GetLayer() == pcbnew.F_SilkS and isinstance(d, pcbnew.PCB_TEXT):
        if d.GetText() == 'PANEL PIN 1':
            d.SetPosition(pt(PADX + 1.0, j1y(50) - 1.6))     # just right of J1's pin-1 (top) end
            d.SetTextAngleDegrees(0)
        elif d.GetText() == 'FPC TAIL':
            d.SetPosition(pt(11.5, G.NOTCH_Y0 - 2.2))
            d.SetTextAngleDegrees(0)

# ---- H3/H4: holes for the module's far-end locating pins (geometry.py PIN_*) ----------------
# Board-only NPTH footprints (not in the schematic, BOM or CPL). Re-running replaces them.
for f in list(B.GetFootprints()):
    if f.GetReference() in ('H3', 'H4'):
        B.Delete(f)
for ref, y, d in (('H3', G.PIN_Y[0], G.PIN_HOLE[0]), ('H4', G.PIN_Y[1], G.PIN_HOLE[1])):
    f = pcbnew.FOOTPRINT(B)
    f.SetReference(ref)
    f.SetValue('pin hole %.2f' % d)
    f.Reference().SetVisible(False)
    f.Value().SetVisible(False)
    f.SetAttributes(pcbnew.FP_BOARD_ONLY | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
    hole = pcbnew.PAD(f)
    hole.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
    hole.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
    hole.SetSize(pcbnew.VECTOR2I(MM(d), MM(d)))
    hole.SetDrillSize(pcbnew.VECTOR2I(MM(d), MM(d)))
    hole.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
    f.Add(hole)
    B.Add(f)
    f.SetPosition(pt(G.PIN_X, y))
    hole.SetPosition(pt(G.PIN_X, y))

# ---- stitching vias where they fit ------------------------------------------------
EDGE = []
for d in B.GetDrawings():
    if d.GetLayer() == pcbnew.Edge_Cuts:
        EDGE.append(d)


def seg_dist(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - x1) * dx + (py - y1) * dy) / L))
    return math.hypot(px - (x1 + t * dx), py - (y1 + t * dy))


def edge_dist(x, y):
    p = pt(x, y)
    best = 1e9
    for d in EDGE:
        if d.GetShape() == pcbnew.SHAPE_T_SEGMENT:
            a, b = bay(d.GetStart()), bay(d.GetEnd())
            best = min(best, seg_dist(x, y, *a, *b))
        else:
            c = bay(d.GetCenter())
            best = min(best, abs(math.hypot(x - c[0], y - c[1]) - pcbnew.ToMM(d.GetRadius())))
    return best


pads = []
for f in B.GetFootprints():
    for p in f.Pads():
        bb = p.GetBoundingBox()
        x0, y0 = bay(bb.GetOrigin())
        pads.append((x0, y0, x0 + pcbnew.ToMM(bb.GetWidth()), y0 + pcbnew.ToMM(bb.GetHeight()),
                     p.GetNetname() == 'GND'))
keep_out = []
for d in B.GetDrawings():               # no stitching via through the silk labels
    if d.GetLayer() == pcbnew.F_SilkS:
        bb = d.GetBoundingBox()
        x0, y0 = bay(bb.GetOrigin())
        keep_out.append((x0, y0, x0 + pcbnew.ToMM(bb.GetWidth()), y0 + pcbnew.ToMM(bb.GetHeight())))
for ref in ('J1', 'J2'):
    bb = fp(ref).GetCourtyard(pcbnew.F_CrtYd).BBox()
    x0, y0 = bay(bb.GetOrigin())
    keep_out.append((x0, y0, x0 + pcbnew.ToMM(bb.GetWidth()), y0 + pcbnew.ToMM(bb.GetHeight())))


def fits(x, y):
    r = VIA_D / 2
    if edge_dist(x, y) < 1.5:
        return False
    if not (3.0 < x < 73.47 and G.Y_T < y < 56.72):
        return False
    if G.NOTCH_Y0 - 1.0 < y < G.NOTCH_Y1 + 1.0 and x < G.NOTCH_X1 + 1.0:
        return False
    for hx in (5.725, 68.745):
        if math.hypot(x - hx, y - 51.72) < 3.0:
            return False
    for (x0, y0, x1, y1) in keep_out:
        if x0 - 0.5 < x < x1 + 0.5 and y0 - 0.5 < y < y1 + 0.5:
            return False
    for (_, x1, y1, x2, y2, w) in SEGS:
        if seg_dist(x, y, x1, y1, x2, y2) < r + w / 2 + 0.35:
            return False
    for (vx, vy) in VIAS:
        if math.hypot(x - vx, y - vy) < 2.0:
            return False
    for (x0, y0, x1, y1, _) in pads:
        if x0 - r - 0.4 < x < x1 + r + 0.4 and y0 - r - 0.4 < y < y1 + r + 0.4:
            return False
    return True


n_stitch = 0
for gy in [3.0 + 5.0 * j for j in range(-1, 11)]:
    for gx in [5.0 + 5.0 * i for i in range(14)]:
        if fits(gx, gy):
            via('GND', gx, gy)
            n_stitch += 1

# ---- fill and save ---------------------------------------------------------
pcbnew.ZONE_FILLER(B).Fill(B.Zones())
B.Save(PCB)
print('J1 at (%.2f, %.2f) rot 270, mouth x %.2f; tracks+vias %d, stitching vias %d'
      % (G.J1_X, G.J1_Y, G.J1_MOUTH_X, len(B.GetTracks()), n_stitch))
