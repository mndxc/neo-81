"""Pi 5 V boost (U8 TPS61023 from SYS) on the board: remove the old PMID switch, place and route the new block.

Schematic side: schgen/pi_boost.py (2026-11-28). Run once, after
  kicad-cli sch export netlist -o schgen/build/net.net h7b0-board.kicad_sch
  <KiCad python> schgen/addpcb.py          (adds U8, L3, C40-C43, R25, R26, parked)
then, from hardware/h7b0-board/:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/pi_boost.py
It refuses to run once U8 has been placed on the board.

What it does
  1. Deletes Q1, Q2, R12, R13, C33 (Pi switch) and C31 (third PMID cap) with the copper only they used:
     PI_GATE / PI_GATE_DRV tracks, the PMID arm to Q1 (tracks + the arm of zone PWR_PMID), zone
     PWR_5V_Q1, the +5V run from Q1 to J5 (J5's pad 1-2 link stays), Q2's GND stub and via.
  2. Places the boost block in the empty right-edge strip beside the cell (KiCad x 179.5-184.4,
     y 96-116), north of J5. Tall parts (L3 3 mm, the 0805 caps 1.25 mm) sit at x >= 180, i.e. outside
     the cell recess even if its estimate (place_main.py, +-3 mm) is off by 3 mm.
  3. Routes it on B.Cu (EN on In2 through one via, because the pin is boxed in by VIN and FB):
       SYS   In3 trunk -> its via at (166.0, 98.3) + one more -> 1.2 mm B.Cu feed along y 98.3 -> L3 pad 1; 0.5 mm branch
             down x 179.6 to C40 (VIN cap) and U8 VIN.
       SW    L3 pad 2 -> U8 SW, 1.2 mm long.
       +5V   U8 VOUT -> C41, C42 -> 0.8 mm lane down x 183.55, round the edge slot -> TP16 -> J5 pads 1-2.
       FB    U8 FB -> 0.2 mm down x 182.7 (between the output caps' pads) -> R25 / C43 / R26.
       GND   vias at U8/C40 GND, between C41/C42, at R26 and R14; In1/In4 are solid GND.
     Every via is outside the keypad no-via areas (x > 180.6, or in the gaps between key rows).
  Items go in one small group, "PI_BOOST", so the block can be moved as a unit (no stage-sized
  groups: they make hand edits awkward). Dissolve it freely.
"""
import sys
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
MM, T = pcbnew.FromMM, pcbnew.ToMM
BK, IN2 = pcbnew.B_Cu, pcbnew.In2_Cu
OLD = ['Q1', 'Q2', 'R12', 'R13', 'C33', 'C31']


def P(x, y):
    return pcbnew.VECTOR2I(MM(x), MM(y))


u8 = B.FindFootprintByReference('U8')
if u8 is None:
    sys.exit('U8 is not on the board: run schgen/addpcb.py first')
bb = B.GetBoardEdgesBoundingBox()
if bb.Contains(u8.GetPosition()):
    sys.exit('U8 is already placed: the boost block was done (edit it by hand now)')

# ------------------------------------------------------------ 1. remove the old switch
for r in OLD:
    f = B.FindFootprintByReference(r)
    if f:
        B.Delete(f)


def near(p, x, y, tol=0.03):
    return abs(T(p.x) - x) < tol and abs(T(p.y) - y) < tol


dead = []
for t in list(B.GetTracks()):
    n = t.GetNetname()
    if n in ('/Pi 5V/PI_GATE', '/Pi 5V/PI_GATE_DRV', 'PI_GATE', 'PI_GATE_DRV'):
        dead.append(t)
    elif n == '+5V' and t.GetClass() != 'PCB_VIA' and max(T(t.GetStart().y), T(t.GetEnd().y)) > 123.1:
        dead.append(t)   # Q1 drain -> edge -> J5; keeps J5's pad 1 - pad 2 link (y <= 123.04)
    elif n == 'PMID' and t.GetClass() != 'PCB_VIA' and min(T(t.GetStart().x), T(t.GetEnd().x)) > 176.5:
        dead.append(t)   # PMID to R12 / C33
    elif n == 'GND' and t.GetClass() != 'PCB_VIA' and (near(t.GetStart(), 183.25, 142.3) or near(t.GetEnd(), 183.9, 143.4)):
        dead.append(t)   # Q2 source stub
    elif n == 'GND' and t.GetClass() == 'PCB_VIA' and near(t.GetPosition(), 183.9, 143.4):
        dead.append(t)
for t in dead:
    B.Delete(t)
for z in [z for z in B.Zones() if z.GetZoneName() == 'PWR_5V_Q1']:
    B.Delete(z)
for z in list(B.Zones()):
    if z.GetZoneName() == 'PWR_PMID':   # cut the arm that ran east to Q1's source (x 173.9 -> 177.6)
        c = z.Outline().COutline(0)
        for i in range(c.PointCount()):
            if abs(T(c.CPoint(i).x) - 177.6) < 0.01:
                c.SetPoint(i, P(173.9, T(c.CPoint(i).y)))
print('removed', OLD, 'and', len(dead), 'tracks/vias; zone PWR_5V_Q1; PMID arm trimmed')

# ------------------------------------------------------------ 2. place
grp = pcbnew.PCB_GROUP(B)
grp.SetName('PI_BOOST')
B.Add(grp)


def pads_at(f):
    return {p.GetNumber(): (T(p.GetPosition().x), T(p.GetPosition().y)) for p in f.Pads()}


def place(ref, want, back=True):
    """Put footprint `ref` on the back with pad number -> (x, y) as close to `want` as a rotation allows."""
    f = B.FindFootprintByReference(ref)
    if back and not f.IsFlipped():
        f.Flip(f.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    cx = sum(x for x, _ in want.values()) / len(want)
    cy = sum(y for _, y in want.values()) / len(want)
    best = None
    for rot in (0, 90, 180, 270):
        f.SetOrientationDegrees(rot)
        f.SetPosition(P(0, 0))
        pa = pads_at(f)
        ox = cx - sum(pa[k][0] for k in want) / len(want)
        oy = cy - sum(pa[k][1] for k in want) / len(want)
        err = sum((pa[k][0] + ox - x) ** 2 + (pa[k][1] + oy - y) ** 2 for k, (x, y) in want.items())
        if best is None or err < best[0]:
            best = (err, rot, ox, oy)
    err, rot, ox, oy = best
    f.SetOrientationDegrees(rot)
    f.SetPosition(P(round(ox, 4), round(oy, 4)))
    if err > 0.01:
        raise SystemExit(f'{ref}: no rotation puts the pads where asked (error {err:.3f})')
    grp.AddItem(f)
    return f


def padnum(ref, netname):
    f = B.FindFootprintByReference(ref)
    return next(p.GetNumber() for p in f.Pads() if p.GetNetname() == netname)


def two(ref, net1, xy1, net2, xy2):
    place(ref, {padnum(ref, net1): xy1, padnum(ref, net2): xy2})


FB, SW = '/Pi 5V/FB_5V', '/Pi 5V/SW_5V'
# U8: GND / SW / VOUT on the north row (SW faces L3), VIN / EN / FB on the south row
place('U8', {'4': (181.8, 103.5875), '5': (182.3, 103.5875), '6': (182.8, 103.5875),
             '3': (181.8, 105.0125), '2': (182.3, 105.0125), '1': (182.8, 105.0125)})
two('L3', 'SYS', (182.3, 98.5), SW, (182.3, 101.5))
two('C40', 'GND', (180.6, 103.725), 'SYS', (180.6, 105.275))       # VIN cap, west of U8
two('C41', 'GND', (181.65, 107.2), '+5V', (183.55, 107.2))         # output caps, south of U8
two('C42', 'GND', (181.65, 109.4), '+5V', (183.55, 109.4))
two('R25', FB, (181.975, 111.7), '+5V', (183.625, 111.7))          # VOUT = 0.595 x (1 + R25/R26)
two('C43', FB, (181.975, 113.3), '+5V', (183.625, 113.3))          # feed-forward across R25
two('R26', FB, (180.5, 111.875), 'GND', (180.5, 113.525))
two('R14', 'GND', (176.775, 107.25), 'PI_EN', (178.425, 107.25))   # PI_EN pull-down (Pi off in reset)
place('TP17', {'1': (178.4, 109.4)})                                # PI_EN
place('TP16', {'1': (180.4, 116.4)})                                # +5V, beside the lane (clear of the edge slot)

# ------------------------------------------------------------ 3. route


def net(name):
    n = B.FindNet(name)
    assert n is not None and n.GetNetCode() > 0, name
    return n


def path(netname, w, pts, layer=BK):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(P(x1, y1))
        t.SetEnd(P(x2, y2))
        t.SetWidth(MM(w))
        t.SetLayer(layer)
        t.SetNet(net(netname))
        B.Add(t)
        grp.AddItem(t)


KEEP = [z for z in B.Zones() if z.GetZoneName().startswith('KP_NOVIA_')]
BAD = []


def via(netname, x, y, d=0.6, drill=0.3):
    for z in KEEP:
        if z.Outline().Collide(P(x, y), MM(d / 2)):
            BAD.append(f'via {netname} ({x}, {y}) in {z.GetZoneName()}')
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(P(x, y))
    v.SetWidth(MM(d))
    v.SetDrill(MM(drill))
    v.SetViaType(pcbnew.VIATYPE_THROUGH)
    v.SetLayerPair(pcbnew.F_Cu, BK)
    v.SetNet(net(netname))
    B.Add(v)
    grp.AddItem(v)


# SYS: from the trunk's existing via at (166.0, 98.3) plus one more on the trunk's jog, then a feed
# east below TP30 (BL_EN) to L3 pad 1
via('SYS', 166.9, 98.3, 0.8, 0.4)
path('SYS', 1.2, [(166.0, 98.3), (182.3, 98.3), (182.3, 98.5)])
path('SYS', 0.5, [(179.6, 98.3), (179.6, 105.275), (180.6, 105.275)])   # to C40 / VIN
path('SYS', 0.35, [(180.6, 105.275), (181.8, 105.0125)])
# SW: L3 pad 2 -> U8 pin 5
path(SW, 0.35, [(182.3, 101.5), (182.3, 103.5875)])
# GND: U8 pin 4 + C40 -> via in the gap between L3 and U8
via('GND', 181.3, 102.65)
path('GND', 0.3, [(181.75, 103.5), (181.3, 102.65)])
path('GND', 0.3, [(180.6, 103.725), (181.75, 103.5875)])
# +5V: VOUT -> output caps -> lane down the edge to J5 pad 1 (J5's pad 1-2 link is already there)
path('+5V', 0.35, [(182.8, 103.5875), (183.2, 103.5875)])
path('+5V', 0.6, [(183.2, 103.5875), (183.55, 103.5875), (183.55, 107.2), (183.55, 109.4)])
# the edge has a 1.2 mm slot at y 116.35-118.45 (arc to x 182.58): jog west round it into J5 pad 1
path('+5V', 0.8, [(183.55, 109.4), (183.55, 113.9), (181.6, 115.85), (181.6, 120.5)])
path('+5V', 0.6, [(181.6, 116.4), (180.4, 116.4)])   # TP16
# output-cap GND: vias west of C41 / C42 (row gap y 105.7-108.8)
via('GND', 180.9, 106.3)
via('GND', 180.9, 108.1)
path('GND', 0.6, [(181.65, 107.2), (180.9, 106.3)])
path('GND', 0.6, [(181.65, 107.2), (181.65, 109.4)])
path('GND', 0.6, [(181.65, 109.4), (180.9, 108.1)])
# FB: pin 1 -> down between the output caps' pads -> R25 / C43 / R26
path(FB, 0.2, [(182.8, 105.0125), (182.7, 105.45), (182.7, 110.9), (181.975, 111.3), (181.975, 111.7),
               (181.975, 113.3)])
path(FB, 0.2, [(181.975, 111.7), (180.5, 111.875)])
via('GND', 181.2, 114.4)
path('GND', 0.4, [(180.5, 113.525), (181.2, 114.4)])
# EN: boxed in by VIN and FB, so one via under the package's south edge and In2 to R14 / TP17
via('PI_EN', 182.15, 105.75, 0.5, 0.2)
path('PI_EN', 0.2, [(182.3, 105.0125), (182.15, 105.75)])
path('PI_EN', 0.2, [(182.15, 105.75), (181.6, 105.2), (179.8, 105.2), (179.2, 105.8), (179.2, 107.25)], layer=IN2)
via('PI_EN', 179.2, 107.25, 0.5, 0.2)
path('PI_EN', 0.2, [(179.2, 107.25), (178.425, 107.25), (178.4, 109.4)])
via('GND', 175.9, 107.25)
path('GND', 0.4, [(176.775, 107.25), (175.9, 107.25)])

if BAD:
    sys.exit('not saved, vias in keypad no-via areas:\n  ' + '\n  '.join(BAD))
pcbnew.ZONE_FILLER(B).Fill(B.Zones())
B.Save(PCB)
print('placed and routed U8, L3, C40-C43, R25, R26; moved R14, TP16, TP17; zones refilled')
