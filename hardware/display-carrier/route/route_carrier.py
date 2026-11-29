"""Route the display carrier (rev A) with KiCad's Python API.

Run with KiCad's bundled Python, from hardware/display-carrier:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3 route/route_carrier.py

It removes every track and via, moves C1-C3 and R1, draws the route, fills
the zones and saves. Re-running gives the same board. Coordinates are bay
coordinates (README "Coordinates"); the board origin is at (50, 50).

Route (README "Routing"):
  * Bus (DB0-15, RDX, WRX, DCX, CSX, TE; 21 lines): F.Cu fan-out from J1
    under its body to a via column at x 16.2, B.Cu down and under the slot,
    up to y 38.2 above J2. There each line splits at its cut link JP1-JP22
    (2026-11-29): B.Cu carries the panel side on up to a via at the jumper's
    pad 1; F.Cu brings the FFC side (net X_FFC) from pad 2 back down and
    fans in to J2.
  * J2 (50-pin) GND 38-50: bar under the body to the right mounting tab.
  * LEDK, LEDA, +3V3, RESX: F.Cu round the top of the slot to J2 pins 2-10
    (RESX through its own cut link JP6 below R1).
  * +3V3 to VDDI/VCI (J1 9-11) and C1-C3: B.Cu jumper down the left edge.
"""
import pcbnew

OX, OY = 50.0, 50.0
B = pcbnew.LoadBoard('display-carrier.kicad_pcb')
F_CU, B_CU = pcbnew.F_Cu, pcbnew.B_Cu
MM = pcbnew.FromMM

SIG_W = 0.15     # bus lines: 0.3 mm pitch with the 0.15 mm net-class clearance
PWR_W = 0.3      # LEDK, LEDA, +3V3 (backlight ~80 mA total)
GND_W = 0.25
VIA_D, VIA_DRILL = 0.6, 0.3


def pt(x, y):
    return pcbnew.VECTOR2I(MM(x + OX), MM(y + OY))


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


def via(netname, x, y):
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(pt(x, y))
    v.SetWidth(MM(VIA_D))
    v.SetDrill(MM(VIA_DRILL))
    v.SetViaType(pcbnew.VIATYPE_THROUGH)
    v.SetLayerPair(F_CU, B_CU)
    v.SetNet(net(netname))
    B.Add(v)


def place(ref, x, y, deg):
    f = [f for f in B.GetFootprints() if f.GetReference() == ref][0]
    f.SetPosition(pt(x, y))
    f.SetOrientationDegrees(deg)


# ---- clean slate ---------------------------------------------------------
for t in list(B.GetTracks()):
    B.Delete(t)

# ---- parts that move -----------------------------------------------------
# C1-C3 rotated 180 so pad 1 (+3V3) faces J1; R1 sits on the +3V3 / RESX
# verticals near J2 (pad 1 = +3V3 at x 30.335, pad 2 = RESX at x 31.985).
place('C2', 6.0, 39.0, 180)
place('C1', 6.0, 40.7, 180)
place('C3', 6.0, 42.4, 180)
place('R1', 31.16, 30.0, 0)

J1X = 9.51                       # J1 pad centres (pad n at y 45.7 - 0.5 n)
def j1y(n): return 45.7 - 0.5 * n
def j2x(n): return 26.985 + 0.5 * n   # J2 pad centres, y 47.81
J2Y = 47.81

# ---- bus ------------------------------------------------------------------
# i = 0..20 from the top of J1: DB15..DB0 (J1 34..19), RDX, WRX, DCX, CSX, TE (J1 16..12)
bus = [('/DB%d' % (15 - i), j1y(34 - i)) for i in range(16)]
bus += [(n, j1y(16 - k)) for k, n in enumerate(['/RDX', '/WRX', '/DCX', '/CSX', '/TE'])]

# J2 fan-in slots k = 0..26 = J2 pins 11..37, left to right
slots = ['/TE', '/CSX', '/DCX', 'GND', '/WRX', 'GND', '/RDX', 'GND',
         '/DB0', '/DB1', '/DB2', '/DB3', 'GND', '/DB4', '/DB5', '/DB6', '/DB7', 'GND',
         '/DB8', '/DB9', '/DB10', '/DB11', 'GND', '/DB12', '/DB13', '/DB14', '/DB15']
ROW_Y, ROW_X0, ROW_P = 38.2, 32.6, 0.8     # bus columns above J2 (was a via row)
FAN_Y = 38.8                               # fan-in diagonals start here
def slot_X(k): return ROW_X0 + ROW_P * k
def slot_x(k): return j2x(11 + k)

VCOL_X = 16.2                              # via column between J1 and the slot
LEAD = 10.535                              # fan-out diagonals start here
C1, C2 = 1.0, 0.3                          # B.Cu corner chamfers

# Under the slot the bus has y 47.775-51.075 on B.Cu: 0.5 mm from the slot's
# bottom end (y 47.2, lengthened 2026-11-28 for tail clearance) and from the
# left screw notch (centre x 16.065, top at y 51.72; README "Outline from the
# TIETL"). That holds 12 lines. The 9 outermost, DB15-DB7 (i = 0-8), hop to
# F.Cu around the notch: B.Cu down and fan to a 0.6 mm pitch (lines 0-5 fan
# left, 6-8 right), vias below the band (left of the notch), F.Cu corridor at
# y 48.6-51.0 over the notch, vias right of the notch, B.Cu up to their usual
# y (51.375-53.775, below the band) and on to the via row.
BAND_Y = 47.775                                     # top line (TE) under the slot
N_HOP = 9
def hop_xs(i): return 8.0 + 0.6 * i                 # left fan, line 0 leftmost
def hop_xr(i): return 19.3 + 0.6 * (N_HOP - 1 - i)  # right fan, line 0 rightmost
def hop_yv(i): return 54.4 + 0.8 * (i % 2)          # staggered via rows
def hop_yf(i): return 48.6 + 0.3 * i                # F.Cu corridor, line 0 on top
def hop_yj(i):                                      # where the 45-degree fan starts:
    return 51.4 + 0.2 * (i if i <= 5 else 11 - i)   # 0.5 mm between diagonals

for i, (n, yp) in enumerate(bus):
    yv = 24.2 + i
    dy = yv - yp
    # F.Cu fan-out under J1
    path(F_CU, n, SIG_W, [(J1X, yp), (LEAD, yp), (LEAD + abs(dy), yv), (VCOL_X, yv)])
    via(n, VCOL_X, yv)
    # B.Cu: left, down, right under the slot, up to the row
    xd = 9.675 + 0.3 * i
    yh = BAND_Y + 0.3 * (20 - i)
    k = slots.index(n)
    X = slot_X(k)
    if i >= N_HOP:
        path(B_CU, n, SIG_W, [(VCOL_X, yv), (xd, yv), (xd, yh - C1), (xd + C1, yh),
                              (X - C2, yh), (X, yh - C2), (X, ROW_Y)])
    else:
        xs, xr, yvh, yf = hop_xs(i), hop_xr(i), hop_yv(i), hop_yf(i)
        yj = hop_yj(i)
        path(B_CU, n, SIG_W, [(VCOL_X, yv), (xd, yv), (xd, yj), (xs, yj + abs(xd - xs)),
                              (xs, yvh)])
        via(n, xs, yvh)
        path(F_CU, n, SIG_W, [(xs, yvh), (xs, yf), (xr, yf), (xr, yvh)])
        via(n, xr, yvh)
        path(B_CU, n, SIG_W, [(xr, yvh), (xr, yh), (X - C2, yh), (X, yh - C2), (X, ROW_Y)])
    # B.Cu goes on from (X, ROW_Y) to the cut link (see "cut links" below)

for k, n in enumerate(slots):
    X, x = slot_X(k), slot_x(k)
    off = X - x
    fan = [(X, ROW_Y), (X, FAN_Y), (x, FAN_Y + off), (x, J2Y)]
    if n == 'GND':
        # up past the row into the F.Cu pour, with a stitching via
        path(F_CU, n, 0.2, list(reversed(fan))[:-1] + [(X, FAN_Y), (X, 37.3)])
        via(n, X, 37.3)
    else:
        path(F_CU, n + '_FFC', SIG_W, fan)         # J2 side of the cut link

# J2 38-50 GND: bar under the body to J2's right mounting tab (GND).
# J2 is the 50-pin FPC-05F-50PH20 since 2026-11-28: pins 1-40 are where they
# were (pad 1 unchanged), pins 41-50 are extra GND, and the right tab moved
# 5 mm right (x 52.675-54.675).
for p in range(38, 51):
    path(F_CU, 'GND', 0.2, [(j2x(p), J2Y), (j2x(p), 48.9)])
path(F_CU, 'GND', 0.2, [(j2x(38), 48.9), (52.8, 48.9), (52.8, 49.6)])

# ---- LEDK, LEDA, +3V3, RESX round the top of the slot --------------------
c = 0.8   # top corners (clears the board's 1 mm corner radius)
d = 0.5   # bottom-left corners
# LEDK: J1 50 -> J2 2, 3
path(F_CU, '/LEDK', PWR_W, [(J1X, j1y(50)), (5.75 + d, j1y(50)), (5.75, j1y(50) - d),
     (5.75, 3.75 + c), (5.75 + c, 3.75), (28.235 - c, 3.75), (28.235, 3.75 + c), (28.235, 46.3)])
# LEDA: J1 46-49 bar -> J2 4, 5
for p in (46, 47, 48, 49):
    path(F_CU, '/LEDA', 0.25, [(J1X, j1y(p)), (8.45, j1y(p))])
path(F_CU, '/LEDA', PWR_W, [(8.45, j1y(49)), (8.45, j1y(46))])
path(F_CU, '/LEDA', PWR_W, [(8.45, 21.95), (5.05 + d, 21.95), (5.05, 21.95 - d),
     (5.05, 3.05 + c), (5.05 + c, 3.05), (29.235 - c, 3.05), (29.235, 3.05 + c), (29.235, 46.3)])
# +3V3: J1 45 (IM0) -> J2 7, 8, with R1 on the way down
path(F_CU, '+3V3', PWR_W, [(J1X, j1y(45)), (4.35 + d, j1y(45)), (4.35, j1y(45) - d),
     (4.35, 2.35 + c), (4.35 + c, 2.35), (30.335 - c, 2.35), (30.335, 2.35 + c),
     (30.335, 43.6), (30.735, 44.0), (30.735, 46.3)])
# RESX: J1 41 -> R1 pad 2 -> cut link JP6 (centre y RESX_JP) -> J2 10, straight down
RESX_JP = 33.5
path(F_CU, '/RESX', SIG_W, [(J1X, j1y(41)), (3.65 + d, j1y(41)), (3.65, j1y(41) - d),
     (3.65, 1.65 + c), (3.65 + c, 1.65), (31.985 - c, 1.65), (31.985, 1.65 + c),
     (31.985, RESX_JP - 0.65)])
path(F_CU, '/RESX_FFC', SIG_W, [(31.985, RESX_JP + 0.65), (31.985, J2Y)])
# split the 0.3 mm lines onto their pad pairs
for netn, xm, pads in (('/LEDK', 28.235, (2, 3)), ('/LEDA', 29.235, (4, 5)), ('+3V3', 30.735, (7, 8))):
    for p in pads:
        path(F_CU, netn, 0.2, [(xm, 46.3), (j2x(p), 46.55), (j2x(p), J2Y)])
# J2 GND pins among them: 1 -> pour on the left; 6 and 9 -> vias
path(F_CU, 'GND', 0.2, [(j2x(1), J2Y), (j2x(1), 46.2), (26.6, 46.2)])
path(F_CU, 'GND', 0.2, [(j2x(6), J2Y), (j2x(6), 45.3)])
via('GND', j2x(6), 45.3)
path(F_CU, 'GND', 0.2, [(j2x(9), J2Y), (j2x(9), 46.0), (31.3975, 45.3)])
via('GND', 31.3975, 45.3)

# ---- J1 power and ground on the left edge ---------------------------------
# +3V3 to VDDI/VCI (J1 9-11) and C1-C3, jumpered on B.Cu from the J1 45 line
for p in (9, 10, 11):
    path(F_CU, '+3V3', 0.25, [(J1X, j1y(p)), (8.45, j1y(p))])
path(F_CU, '+3V3', PWR_W, [(8.45, j1y(11)), (8.45, j1y(9))])
path(F_CU, '+3V3', PWR_W, [(8.45, 40.7), (6.775, 40.7)])
path(F_CU, '+3V3', PWR_W, [(6.775, 39.0), (6.775, 42.4)])
via('+3V3', 7.65, j1y(45))
via('+3V3', 7.65, 40.7)
path(B_CU, '+3V3', PWR_W, [(7.65, j1y(45)), (7.65, 40.7)])
# GND 42-44 (between the +3V3 and RESX lines): bar + via
for p in (42, 43, 44):
    path(F_CU, 'GND', GND_W, [(J1X, j1y(p)), (8.4, j1y(p))])
path(F_CU, 'GND', GND_W, [(8.4, j1y(42)), (8.4, j1y(44))])
path(F_CU, 'GND', PWR_W, [(8.4, 24.2), (6.3, 24.2)])
via('GND', 6.3, 24.2)
# GND 35-40: bar + via
for p in range(35, 41):
    path(F_CU, 'GND', GND_W, [(J1X, j1y(p)), (8.3, j1y(p))])
path(F_CU, 'GND', GND_W, [(8.3, j1y(35)), (8.3, j1y(40))])
path(F_CU, 'GND', PWR_W, [(8.3, 27.0), (6.0, 27.0)])
via('GND', 6.0, 27.0)
# GND 17 (between the data and control lines)
path(F_CU, 'GND', GND_W, [(J1X, j1y(17)), (6.3, j1y(17))])
via('GND', 6.3, j1y(17))
# GND 1-3 and 8: bar + via
for p in (1, 2, 3, 8):
    path(F_CU, 'GND', GND_W, [(J1X, j1y(p)), (8.4, j1y(p))])
path(F_CU, 'GND', GND_W, [(8.4, j1y(8)), (8.4, j1y(1))])
path(F_CU, 'GND', PWR_W, [(8.4, 45.0), (7.2, 45.0)])
via('GND', 7.2, 45.0)

# ---- cut links JP1-JP22 + GND probe pad TP1 (2026-11-29) ------------------
# Each line is split at a copper-bridged solder jumper (README "Cut links"),
# rotated so pad 1 (panel side) is north of pad 2 (FFC side). From the bus
# column at (X, 38.2) both halves take the same path, one per layer: straight
# up to BR_Y0, a 45-degree run to the right, then up. F.Cu (net X_FFC, from
# J2) ends on pad 2; B.Cu (net X, from J1) runs on under the jumper to a via
# JV above it, and a short F.Cu stub drops onto pad 1. Jumpers sit 1.27 mm
# apart line to line in J2 order (TE ... DB15) in two staggered rows, so no
# branch crosses another and each line passes between the other row's pads.
# Labels (the net names) are the footprints' Value on F.SilkS.
JP_X0, JP_P = 34.0, 1.27                 # jumper j at x JP_X0 + JP_P * j
JP_YE, JP_YO = 29.75, 25.4               # centres: even j lower row, odd j upper row
JV = 1.75                                # pad-1 via, this far north of the centre
PH = 0.65                                # pad centres are +-PH from the jumper centre
BR_Y0 = 36.6                             # branches turn here (clears the GND vias at 37.3)
sig = [(k, n) for k, n in enumerate(slots) if n != 'GND']
jp_ref = {[p for p in f.Pads() if p.GetNumber() == '1'][0].GetNetname(): f
          for f in B.GetFootprints() if f.GetReference().startswith('JP')}
assert len(jp_ref) == 22, jp_ref.keys()


def fp_label(f, dy):
    f.Reference().SetLayer(pcbnew.F_Fab)
    v = f.Value()
    v.SetLayer(pcbnew.F_SilkS)
    v.SetVisible(True)
    v.SetTextSize(pcbnew.VECTOR2I(MM(1.0), MM(1.0)))   # board minimum: 1.0 mm high, 0.15 mm thick
    v.SetTextThickness(MM(0.15))
    v.SetTextAngleDegrees(90)
    v.SetPosition(f.GetPosition() + pcbnew.VECTOR2I(0, MM(dy)))


for j, (k, n) in enumerate(sig):
    X = slot_X(k)
    x = JP_X0 + JP_P * j
    yc = JP_YE if j % 2 == 0 else JP_YO
    d = x - X
    assert d >= 0, (n, d)               # every branch runs right: no crossings
    branch = [(X, ROW_Y), (X, BR_Y0), (x, BR_Y0 - d)]
    path(F_CU, n + '_FFC', SIG_W, branch + [(x, yc + PH)])
    path(B_CU, n, SIG_W, branch + [(x, yc - JV)])
    via(n, x, yc - JV)
    path(F_CU, n, SIG_W, [(x, yc - JV), (x, yc - PH)])
    f = jp_ref[n]
    place(f.GetReference(), x, yc, 270)
    fp_label(f, -4.15 if j % 2 else 3.35)   # upper row: above its via; lower row: below, over the branches
f = jp_ref['/RESX']
place(f.GetReference(), 31.985, RESX_JP, 270)
fp_label(f, 4.0)
f = [f for f in B.GetFootprints() if f.GetReference() == 'TP1'][0]   # scope ground, in the F.Cu pour
place('TP1', 62.0, 25.0, 0)
fp_label(f, -3.0)

# ---- stitching vias (open areas, both pours) ------------------------------
# (36, 34), (52, 34), (38, 30), (46, 30), (54, 30) gave way to the test-pad
# branches on 2026-11-28, and (38, 20), (46, 20), (54, 20), (42, 22), (50, 22),
# (58, 22) to the cut links' upper row on 2026-11-29; the y 16 row and
# (62, 34) replace them.
for x, y in [(4.2, 30.0), (4.2, 34.0), (4.2, 46.0), (5.0, 48.5),
             (30.0, 55.2), (40.0, 55.2), (50.0, 55.2), (64.0, 55.0),
             (21.0, 22.0), (21.0, 30.0), (21.0, 38.0), (24.5, 10.0), (24.5, 44.0),
             (14.0, 8.0), (14.0, 14.0), (22.0, 8.0), (38.0, 8.0), (46.0, 8.0),
             (54.0, 8.0), (62.0, 8.0), (70.0, 8.0), (62.0, 20.0), (70.0, 20.0),
             (36.0, 16.0), (42.0, 16.0), (48.0, 16.0), (54.0, 16.0), (60.0, 16.0),
             (62.0, 30.0), (70.0, 30.0), (58.0, 40.0), (64.0, 44.0),
             (70.0, 40.0), (60.0, 50.0), (70.0, 47.0),
             (62.0, 34.0)]:
    via('GND', x, y)

# ---- fill and save ---------------------------------------------------------
pcbnew.ZONE_FILLER(B).Fill(B.Zones())
B.Save('display-carrier.kicad_pcb')
print('tracks+vias:', len(B.GetTracks()))
