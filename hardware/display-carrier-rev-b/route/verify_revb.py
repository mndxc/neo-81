"""Independent checks on the rev B board that DRC can't make (2026-12-20). Exits non-zero on a failure.

DRC checks the board against its own netlist and rules; this checks the netlist and the geometry
against the outside world:
  1. J1, by position: the panel pin that lands on each J1 pad (tail centred, pin 1 at the top,
     folds parallel to y) carries the right signal, from the panel's pin table.
  2. J2 is the main board's contract (J4 frozen): every J2 contact position carries rev A's net
     (minus _FFC), and its mouth face is where rev A's was. J2 is the FPC-05FB too since 2026-12-20.
  3. The notch clears the tail; J1's mouth faces the panel edge and sits on the notch's end; no
     copper in or near the notch.
  4. The bus runs on F.Cu only, over B.Cu with no other track under it.
Run from hardware/display-carrier-rev-b/ with KiCad's Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/verify_revb.py
"""
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import geometry as G   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
B = pcbnew.LoadBoard(os.path.join(HERE, '..', 'display-carrier-rev-b.kicad_pcb'))
A = pcbnew.LoadBoard(os.path.join(HERE, '..', '..', 'display-carrier', 'display-carrier.kicad_pcb'))
OX = OY = 50.0
fails = []


def check(ok, msg):
    print(('ok    ' if ok else 'FAIL  ') + msg)
    if not ok:
        fails.append(msg)


def bay(v):
    return (pcbnew.ToMM(v.x) - OX, pcbnew.ToMM(v.y) - OY)


def fp(board, ref):
    return [f for f in board.GetFootprints() if f.GetReference() == ref][0]


# ---- 1. J1 against the panel pin table --------------------------------------------------------
# ER-TFT028A2-4 tail, pins 1-50 (the schematic's pin labels, from the datasheet pin table)
PANEL = {1: 'LEDK', 2: 'LEDA1', 3: 'LEDA2', 4: 'LEDA3', 5: 'LEDA4', 6: 'IM0', 7: 'IM1', 8: 'IM2',
         9: 'IM3', 10: 'RESET', 11: 'VSYNC', 12: 'HSYNC', 13: 'DOTCLK', 14: 'DE', 15: 'DB17',
         16: 'DB16', 33: 'SDO', 34: 'SDI', 35: 'RDX', 36: 'WRX', 37: 'D/CX', 38: 'CSX', 39: 'TE',
         40: 'VDDI', 41: 'VDDI', 42: 'VCI', 43: 'GND', 44: 'X+', 45: 'Y+', 46: 'X-', 47: 'Y-',
         48: 'GND', 49: 'GND', 50: 'GND'}
for i in range(16):
    PANEL[17 + i] = 'DB%d' % (15 - i)            # 17 DB15 ... 32 DB0
WANT = {'LEDK': '/LEDK', 'RESET': '/RESX', 'IM0': '+3V3', 'VDDI': '+3V3', 'VCI': '+3V3',
        'RDX': '/RDX', 'WRX': '/WRX', 'D/CX': '/DCX', 'CSX': '/CSX', 'TE': '/TE', 'SDO': None}
for k in ('LEDA1', 'LEDA2', 'LEDA3', 'LEDA4'):
    WANT[k] = '/LEDA'
for k in ('IM1', 'IM2', 'IM3', 'VSYNC', 'HSYNC', 'DOTCLK', 'DE', 'DB17', 'DB16', 'SDI', 'GND'):
    WANT[k] = 'GND'
for k in ('X+', 'Y+', 'X-', 'Y-'):
    WANT[k] = None
for i in range(16):
    WANT['DB%d' % i] = '/DB%d' % i

j1 = fp(B, 'J1')
pin1_y = G.TAIL_CY - G.TAIL_W / 2 + 0.5            # tail centred; pin 1 at the top edge's first contact
bad = []
for p in j1.Pads():
    if p.GetNumber() == 'MP':
        continue
    x, y = bay(p.GetPosition())
    pin = round((y - pin1_y) / 0.5) + 1             # panel conductor at this y
    want = WANT[PANEL[pin]]
    got = p.GetNetname()
    if want is None:
        ok = got == '' or got.startswith('unconnected-')
    else:
        ok = got == want
    if not ok:
        bad.append((p.GetNumber(), pin, PANEL[pin], got, want))
    if int(p.GetNumber()) != 51 - pin:
        bad.append(('map', p.GetNumber(), pin))
check(not bad, 'J1: all 50 pads carry their panel pin\'s signal by position (pad n = panel pin 51 - n) %s' % (bad or ''))
mp = [p.GetNetname() for p in j1.Pads() if p.GetNumber() == 'MP']
check(mp == ['GND', 'GND'], 'J1 mounting tabs on GND')
check(str(j1.GetFPID().GetLibItemName()) == 'FPC-SMD_50P-P0.50_FPC-05FB-50PH20' and j1.GetFieldText('LCSC') == 'C2856838',
      'J1 is the dual-contact FPC-05FB-50PH20, LCSC C2856838')

# ---- 2. J2 against rev A ------------------------------------------------------------------------
ja, jb = fp(A, 'J2'), fp(B, 'J2')
# Rev B's J2 is the FPC-05FB (2026-12-20). The FFC from J4 sees contact positions, not pad
# numbers: each rev A pad's position must carry the same net on rev B, and the mouth face (where
# the FFC length was set) must not move.
pos_b = {round(bay(p.GetPosition())[0], 3): p for p in jb.Pads() if p.GetNumber() != 'MP'}
bad = []
for p in ja.Pads():
    if p.GetNumber() == 'MP':
        continue
    x = round(bay(p.GetPosition())[0], 3)
    q = pos_b.get(x)
    want = p.GetNetname().replace('_FFC', '')
    if q is None or q.GetNetname() != want or int(q.GetNumber()) != 51 - int(p.GetNumber()):
        bad.append((p.GetNumber(), x, want, q and (q.GetNumber(), q.GetNetname())))
check(not bad and len(pos_b) == 50,
      'J2: every contact position carries rev A\'s net (main board J4 contract); FB pad n = rev A pad 51 - n %s' % (bad[:4] or ''))
check(all(p.GetNetname() == 'GND' for p in jb.Pads() if p.GetNumber() == 'MP'), 'J2 mounting tabs on GND')


def mouth(f, local):
    a = math.radians(f.GetOrientationDegrees())
    x, y = bay(f.GetPosition())
    return x + local * math.sin(a), y + local * math.cos(a)


ma, mb = mouth(ja, G.J2_F_MOUTH_LOCAL), mouth(jb, G.J1_MOUTH_LOCAL)
check(math.dist(ma, mb) < 0.01 and ja.GetOrientationDegrees() == jb.GetOrientationDegrees(),
      'J2: mouth face at (%.2f, %.2f), where rev A\'s was (%.2f, %.2f), same rotation (the FFC length was set by it)'
      % (mb + ma))
check(str(jb.GetFPID().GetLibItemName()) == 'FPC-SMD_50P-P0.50_FPC-05FB-50PH20' and jb.GetFieldText('LCSC') == 'C2856838',
      'J2 is the same part as J1 (FPC-05FB-50PH20, C2856838): one Extended feeder')
for ref in ('H1', 'H2'):
    check(fp(A, ref).GetPosition() == fp(B, ref).GetPosition(), '%s at the same place as rev A (case posts)' % ref)
for ref, y, d in (('H3', G.PIN_Y[0], G.PIN_HOLE[0]), ('H4', G.PIN_Y[1], G.PIN_HOLE[1])):
    h = fp(B, ref)
    pads = list(h.Pads())
    x_, y_ = bay(pads[0].GetPosition())
    ok = (len(pads) == 1 and pads[0].GetAttribute() == pcbnew.PAD_ATTRIB_NPTH
          and abs(pcbnew.ToMM(pads[0].GetDrillSize().x) - d) < 1e-3 and math.hypot(x_ - G.PIN_X, y_ - y) < 1e-3
          and d - 0.08 >= G.PIN_D + 0.02)
    check(ok, '%s: %.2f NPTH under the module\'s locating pin at (%.2f, %.2f) (>= %.2f after JLCPCB\'s -0.08 for the %.2f pin)'
          % (ref, d, G.PIN_X, y, d - 0.08, G.PIN_D))

check(G.PIN_H < 1.0, 'locating pins %.2f high: shorter than the 1.0 mm board, so they don\'t come through' % G.PIN_H)

# ---- 3. notch, tail and J1 ------------------------------------------------------------------------
edge = pcbnew.SHAPE_POLY_SET()
B.GetBoardPolygonOutlines(edge, False)
check(edge.OutlineCount() == 1 and edge.HoleCount(0) == 0, 'outline: one closed outline, no slot or holes in it')

bb = B.GetBoardEdgesBoundingBox()
top = pcbnew.ToMM(bb.GetTop()) - OY
err = abs(G._post_direct - G._post_via_a) / 2                     # the two wall -> post readings
check(top - G.WALL_Y >= 0.8, 'board top edge %.2f mm from the top wall (measured 2026-12-20; want >= 0.8)' % (top - G.WALL_Y))
check(G.PANEL_OFF_WALL - err >= 0.2 and G.PANEL_OFF_WALL == G.PANEL_TO_TAB_AT_WALL,
      'panel rests on the post tabs: %.2f mm below the top-wall bumps (%.2f after the +-%.2f wall -> post spread)'
      % (G.PANEL_OFF_WALL, G.PANEL_OFF_WALL - err, err))
check(abs(G.PICTURE_LOW) < 1.0,
      'picture %+.2f mm from the window centre top to bottom (< 1: the new screen protector trim centres on the picture)' % G.PICTURE_LOW)


def on_board(x, y):
    return edge.Contains(pcbnew.VECTOR2I(pcbnew.FromMM(x + OX), pcbnew.FromMM(y + OY)))


tail_y0, tail_y1 = G.TAIL_CY - G.TAIL_W / 2, G.TAIL_CY + G.TAIL_W / 2
clear = min(tail_y0 - G.NOTCH_Y0, G.NOTCH_Y1 - tail_y1)
check(clear >= 1.5, 'notch: %.2f mm each side of the 25.5 mm tail (want >= 1.5; JLCPCB +-0.2)' % clear)
free = all(not on_board(x, y) for x in [3.5 + 0.5 * i for i in range(int((G.NOTCH_X1 - 3.6) / 0.5))]
           for y in [tail_y0 - 1.0 + 0.5 * j for j in range(int((G.TAIL_W + 2.0) / 0.5) + 1)])
check(free, 'notch: no board anywhere the tail can be, from the left edge to J1\'s mouth (tail +-1 mm)')
# mouth direction: the footprint's mouth point (0, +3.53 local) must land at J1_MOUTH_X, left of the pads
c, s = math.cos(math.radians(j1.GetOrientationDegrees())), math.sin(math.radians(j1.GetOrientationDegrees()))
jx, jy = bay(j1.GetPosition())
mx, my = jx + G.J1_MOUTH_LOCAL * s, jy + G.J1_MOUTH_LOCAL * c   # KiCad: rotate (0, y) by -angle on screen
padx = [bay(p.GetPosition())[0] for p in j1.Pads() if p.GetNumber() != 'MP']
check(abs(mx - G.NOTCH_X1) < 0.01 and mx < min(padx), 'J1 mouth at x %.2f faces the panel edge, on the notch end (%.2f); pads at x %.2f'
      % (mx, G.NOTCH_X1, min(padx)))
crt = j1.GetCourtyard(pcbnew.F_CrtYd).BBox()
check(bay(crt.GetOrigin())[0] < G.NOTCH_X1 + 0.3, 'J1 body (courtyard) reaches the notch end: x %.2f' % bay(crt.GetOrigin())[0])
check(G.STIFF_LEN - G.J1_INSERT >= 0, 'stiffener longer than the insertion (%.2f mm stays outside, straight)' % (G.STIFF_LEN - G.J1_INSERT))
check(G.RISE_RUN >= 6.0, 'tail rises %.2f mm over %.2f mm of plain film (want >= 6: a gentle S, no sharp bend)' % (G.RISE, G.RISE_RUN))
check(G.SLACK >= 0.5 + 0.5, 'slack %.2f mm covers the -0.5 tail tolerance with 0.5 to spare' % G.SLACK)

near = []
for t in B.GetTracks():
    for pnt in ([t.GetStart(), t.GetEnd()] if t.GetClass() != 'PCB_VIA' else [t.GetPosition()]):
        x, y = bay(pnt)
        if G.NOTCH_Y0 - 0.5 < y < G.NOTCH_Y1 + 0.5 and x < G.NOTCH_X1 + 0.5:
            near.append((t.GetNetname(), round(x, 2), round(y, 2)))
check(not near, 'no track or via within 0.5 mm of the notch %s' % (near[:4] or ''))

# ---- 4. bus over unbroken GND ----------------------------------------------------------------------
BUS = {'/DB%d' % i for i in range(16)} | {'/RDX', '/WRX', '/DCX', '/CSX', '/TE'}
segs = {'F': [], 'B': []}
for t in B.GetTracks():
    if t.GetClass() == 'PCB_TRACK':
        segs['F' if t.GetLayer() == pcbnew.F_Cu else 'B'].append((t.GetNetname(), bay(t.GetStart()), bay(t.GetEnd())))
check(not [s for s in segs['B'] if s[0] in BUS], 'bus: no bus track on B.Cu')
check(not [v for v in B.GetTracks() if v.GetClass() == 'PCB_VIA' and v.GetNetname() in BUS], 'bus: no vias in the bus')


def sdist(p, a, b):
    (px, py), (ax, ay), (bx, by) = p, a, b
    dx, dy = bx - ax, by - ay
    L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / L))
    return math.hypot(px - ax - t * dx, py - ay - t * dy)


under = set()
lengths = {}
for n, a, b in segs['F']:
    if n not in BUS:
        continue
    L = math.dist(a, b)
    lengths[n] = lengths.get(n, 0) + L
    for k in range(int(L / 0.25) + 1):
        f = k * 0.25 / L if L else 0
        p = (a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f)
        for m, c, d in segs['B']:
            if sdist(p, c, d) < 0.6:
                under.add((n, m))
check(not under, 'bus: no B.Cu track within 0.6 mm under any bus line (the plane is whole) %s' % (sorted(under)[:4] or ''))
print('      bus lengths on the carrier: %.1f-%.1f mm (WRX %.1f)' % (min(lengths.values()), max(lengths.values()), lengths['/WRX']))

print('\n%d check(s) failed' % len(fails) if fails else '\nall checks passed')
sys.exit(1 if fails else 0)
