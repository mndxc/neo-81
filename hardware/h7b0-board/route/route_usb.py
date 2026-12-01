#!/usr/bin/env python3
"""Stage 3 (ROUTING_PLAN.md): USB-C J2 -> U6 (TPD4E05U06) -> U1 D+/D-, re-runnable.

Run from hardware/h7b0-board with KiCad's Python, with the board closed in KiCad:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/route_usb.py
then refill and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

What it draws (2026-11-30, IC_GUIDE.md section 7 "Stage 3 rules"):
  * J2 -> U6, B.Cu, no vias (the whole segment is inside SW103's no-via area).
    J2's D+ pads (B6 148.08, A6 149.08) and D- pads (A7 148.58, B7 149.58)
    interleave, so on one layer one join has to go round the pad row: the D+
    join runs north of the pads (toward U6), the D- join (A7 -> B7) runs
    0.43 mm south of the pad ends, under J2's body (mask only). CC1/CC2 and
    D+/D- go straight up into U6 pins 1/2/4/5 (flow-through to 10/9/7/6).
  * U6 GND: pads 3 + 8 joined, 0.3 mm north between the split D+/D- to two
    GND vias at y <= 148.45 (just outside SW103's key opening).
  * Rd: R16/R17 turned to 270 deg (CC pad north, toward the NC row); CC runs
    pin 10/6 -> Rd -> TP21/TP22 (stage 8 continues from the test pads);
    each Rd GND pad gets its own via, outside SW103's no-via area.
  * J2's two SMD GND pads (A1B12, B1A12) joined to the nearest shell tab.
  * The D+/D- pair (net class USB): 0.15/0.16 mm on B.Cu over In4 from U6 up
    the board to below U1; via pair at (116, 74.8) in the gap under SW21;
    0.127/0.193 mm on In2 up the board's left-edge strip (x 114.4, west of every
    U1 fan-out via) to a via pair at the tips of pins 70/71. The rule area
    USB_IN3_KEEPOUT keeps In3 tracks out from under the In2 stretch (In3, the
    +3V3 pour, is In2's nearest reference, 0.11 mm away).
  * C8 (VCAP, pin 73) turned 180 deg in place, so its VCAP pad faces pin 73 and
    the VCAP stub no longer crosses the D+/D- exits; its GND pad gets a via
    beside the D- via. (The VCAP 48 <-> 73 join stays a stage 4 item.)

Re-running deletes only this script's copper: every track/via on USB_D+/-,
CC1/CC2 tracks inside the J2/U6 box, the GND/VCAP tracks and vias inside the
small boxes listed in OWN_BOXES, and the USB_IN3_KEEPOUT zone. No groups.
J2 may still move back about 1 mm (case-opening check): the J2 -> U6 shapes
are drawn relative to J2's pads, so re-run this script after moving J2.
"""
import glob
import math
import os
import sys

import pcbnew

PCB = 'h7b0-board.kicad_pcb'
if os.path.exists('~' + PCB + '.lck') or glob.glob('_autosave-h7b0-board*'):
    sys.exit('KiCad has the board open (lock or autosave file): close it first')

B = pcbnew.LoadBoard(PCB)
MM = pcbnew.FromMM
mm = pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
BCU, IN2, IN3 = (B.GetLayerID(n) for n in ('B.Cu', 'In2.Cu', 'In3.Cu'))

DP, DM = 'USB_D+', 'USB_D-'
CC1, CC2 = '/USB-C/CC1', '/USB-C/CC2'
W_B, S_B = 0.15, 0.155        # B.Cu: width 0.15, gap 0.16 -> half centre spacing 0.155
W_I, S_I = 0.127, 0.16        # In2: width 0.127 (board minimum), gap 0.193 -> 93.4 ohm
                              # (route/usb_impedance.py in2 0.127,0.193); half centre spacing 0.16
W_CC, W_GND = 0.2, 0.3

# ---- placement (also in place/place_main.py) --------------------------------
for ref, rot in (('C8', 270), ('R16', 270), ('R17', 270)):
    B.FindFootprintByReference(ref).SetOrientationDegrees(rot)

# ---- delete this script's copper ---------------------------------------------
OWN_BOXES = {   # net -> boxes (x0, y0, x1, y1); a track/via is ours if it lies inside
    CC1: [(143.0, 146.5, 155.0, 158.5)],
    CC2: [(143.0, 146.5, 155.0, 158.5)],
    'GND': [(148.3, 146.8, 149.4, 152.3),     # U6 GND spine + 2 vias
            (143.3, 152.0, 145.4, 152.9),     # R17 GND via
            (152.3, 152.0, 154.4, 152.9),     # R16 GND via
            (144.4, 156.2, 153.3, 157.0),     # J2 SMD GND pads -> shell tabs
            (116.0, 63.2, 117.8, 63.95),      # C8 GND via
            (115.7, 75.8, 116.5, 76.6)],      # stitching via at the B.Cu <-> In2 change
    '/MCU/VCAP': [(116.0, 60.8, 119.0, 62.0)],  # pin 73 -> C8
}


def inside(p, box):
    x, y = mm(p.x), mm(p.y)
    return box[0] <= x <= box[2] and box[1] <= y <= box[3]


for t in list(B.GetTracks()):
    n = t.GetNetname()
    if n in (DP, DM):
        B.Delete(t)
        continue
    ends = [t.GetPosition()] if t.GetClass() == 'PCB_VIA' else [t.GetStart(), t.GetEnd()]
    if any(all(inside(e, b) for e in ends) for b in OWN_BOXES.get(n, [])):
        B.Delete(t)
for z in list(B.Zones()):
    if z.GetZoneName() == 'USB_IN3_KEEPOUT':
        B.Delete(z)


# ---- helpers -----------------------------------------------------------------
def pad(ref, num):
    for p in B.FindFootprintByReference(ref).Pads():
        if p.GetNumber() == num:
            q = p.GetPosition()
            return mm(q.x), mm(q.y)
    raise KeyError((ref, num))


def path(netname, pts, w, layer=BCU):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        if abs(x1 - x2) < 1e-6 and abs(y1 - y2) < 1e-6:
            continue
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(V(x1, y1)); t.SetEnd(V(x2, y2))
        t.SetWidth(MM(w)); t.SetLayer(layer); t.SetNet(B.FindNet(netname))
        B.Add(t)


def via(netname, x, y):
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(V(x, y)); v.SetWidth(MM(0.6)); v.SetDrill(MM(0.3))
    v.SetNet(B.FindNet(netname)); B.Add(v)


def offset(pts, d):
    """Offset a polyline by d to the right of its direction of travel (KiCad
    y points down, so 'right' of heading east is south). Mitred corners."""
    def nrm(a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        L = math.hypot(dx, dy)
        return -dy / L, dx / L
    out = []
    for i, p in enumerate(pts):
        if i == 0:
            n = nrm(pts[0], pts[1])
        elif i == len(pts) - 1:
            n = nrm(pts[-2], pts[-1])
        else:
            n1, n2 = nrm(pts[i - 1], p), nrm(p, pts[i + 1])
            k = 1 + n1[0] * n2[0] + n1[1] * n2[1]
            n = ((n1[0] + n2[0]) / k, (n1[1] + n2[1]) / k)
        out.append((p[0] + d * n[0], p[1] + d * n[1]))
    return out


def length(pts):
    return sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts, pts[1:]))


# ---- J2 -> U6 (B.Cu, no vias) ------------------------------------------------
jy = pad('J2', 'A6')[1] - 0.57        # J2 signal pad ends facing U6 (pads 1.14 long)
jb = pad('J2', 'A6')[1] + 0.57        # pad ends facing the board edge
xb6, xa7, xa6, xb7 = (pad('J2', n)[0] for n in ('B6', 'A7', 'A6', 'B7'))
xb5, xa5 = pad('J2', 'B5')[0], pad('J2', 'A5')[0]
u = {n: pad('U6', str(n)) for n in range(1, 11)}
uy = u[1][1] + 0.275                  # U6 pins 1-5 ends facing J2

# D+: both pads up, joined 0.58 mm above the pad ends, then up into pin 4.
bridge = jy - 0.58
path(DP, [(xb6, jy + 0.3), (xb6, bridge + 0.25), (u[4][0], bridge)], W_B)
path(DP, [(xa6, jy + 0.3), (xa6, bridge + 0.25), (xa6 - 0.25, bridge), (u[4][0], bridge), u[4]], W_B)
# D-: B7 up into pin 2; A7 joins B7 round the far ends of the pads (under J2's body).
path(DM, [(xb7, jy + 0.3), (xb7, uy + 0.54), (u[2][0], uy + 0.29), u[2]], W_B)
path(DM, [(xa7, jb - 0.3), (xa7, jb + 0.28), (xa7 + 0.15, jb + 0.43), (xb7 - 0.15, jb + 0.43),
          (xb7, jb + 0.28), (xb7, jb - 0.3)], W_B)
# CC1 / CC2 straight up, stepping 0.25 / 0.75 mm sideways into pins 1 / 5.
path(CC1, [(xa5, jy + 0.3), (xa5, uy + 0.54), (u[1][0], uy + 0.29), u[1]], W_CC)
path(CC2, [(xb5, jy + 0.3), (xb5, uy + 1.04), (u[5][0], uy + 0.29), u[5]], W_CC)

# Flow-through: each trace runs straight across U6, pin n to the NC pin opposite.
for net, a, b, w in ((CC1, 1, 10, W_CC), (DM, 2, 9, W_B), (DP, 4, 7, W_B), (CC2, 5, 6, W_CC)):
    path(net, [u[a], u[b]], w)

# J2 SMD GND pads -> the nearest shell tab (plated, so they reach In1/In4).
ga, gb = pad('J2', 'A1B12'), pad('J2', 'B1A12')
path('GND', [(ga[0], ga[1] + 0.1), (pad('J2', '4')[0], ga[1] + 0.1)], 0.5)
path('GND', [(gb[0], gb[1] + 0.1), (pad('J2', '1')[0], gb[1] + 0.1)], 0.5)

# ---- U6 north side: GND spine, Rd, test pads --------------------------------
gx = u[8][0]
GV = (148.3, 147.5)                   # GND via y; both outside SW103's opening + 0.25
path('GND', [u[3], u[8], (gx, GV[1])], W_GND)
for y in GV:
    via('GND', gx, y)

ycc = pad('R16', '1')[1]              # Rd CC pads (north after the turn)
path(CC1, [u[10], (u[10][0], ycc), pad('R16', '1'), pad('TP21', '1')], W_CC)
path(CC2, [u[6], (u[6][0], ycc), pad('R17', '1'), pad('TP22', '1')], W_CC)
for ref, dx in (('R16', 1.15), ('R17', -1.15)):
    px, py = pad(ref, '2')
    via('GND', px + dx, py)
    path('GND', [(px, py), (px + dx, py)], W_GND)

# ---- the D+/D- pair ------------------------------------------------------------
# U6 end: D+ (pin 7) / D- (pin 9) run 1.1 mm apart past the GND vias, then join.
SPLIT = 0.55                           # half spacing beside the GND vias
top = GV[1] - 0.5                      # where the pair re-forms
dp_u6 = [u[7], (u[7][0], u[7][1] - 0.32), (gx - SPLIT, u[7][1] - 0.37), (gx - SPLIT, top),
         (gx - S_B, top - (SPLIT - S_B))]
dm_u6 = [u[9], (u[9][0], u[9][1] - 0.32), (gx + SPLIT, u[9][1] - 0.37), (gx + SPLIT, top),
         (gx + S_B, top - (SPLIT - S_B))]
yj = top - (SPLIT - S_B)               # pair start, heading north

# B.Cu centreline from the via pair under SW21 to U6 (travel direction: towards U6,
# so D+ is on the right: south on the eastward leg, west on the southward legs).
VB = (116.25, 74.75)                   # centre of the lower via pair
B_CL = [VB, (119.66, 78.16), (125.6, 78.16), (125.6, 88.0), (130.0, 92.4), (130.0, 98.5),
        (gx, 98.5 + gx - 130.0), (gx, yj)]
# In2 centreline from the via pair at U1's pins down the left-edge strip to VB.
VU_P, VU_M = (117.45, 62.0), (117.45, 62.8)   # via pair at pins 71 (D+) / 70 (D-)
I_CL = [(116.97, 62.64), (115.0, 62.64), (114.41, 63.23), (114.41, 72.91), VB]
VL_P, VL_M = (115.95, 75.05), (116.55, 74.45)  # lower via pair (D+ south-west)

bp, bm = offset(B_CL, S_B), offset(B_CL, -S_B)
ip, im = offset(I_CL, S_I), offset(I_CL, -S_I)

u1p, u1m = pad('U1', '71'), pad('U1', '70')
dp_u1 = [u1p, VU_P]                                        # B.Cu, pin -> via
dm_u1 = [u1m, (117.95, u1m[1]), (117.65, VU_M[1]), VU_M]
path(DP, dp_u1, W_B)
path(DM, dm_u1, W_B)
via(DP, *VU_P); via(DM, *VU_M)
path(DP, [VU_P] + ip + [VL_P], W_I, IN2)
path(DM, [VU_M] + im + [VL_M], W_I, IN2)
via(DP, *VL_P); via(DM, *VL_M)
# GND stitching via beside the lower via pair: the return current changes from
# In4 (under B.Cu) to In1/In3 (round In2) here; the nearest GND via was 11 mm away.
# South-west of the 45 deg leg, in the gap between SW21's and SW31's no-via areas.
VS = (116.1, 76.2)
via('GND', *VS)
path(DP, [VL_P] + bp + dp_u6[::-1], W_B)
path(DM, [VL_M] + bm + dm_u6[::-1], W_B)

# C8 (turned): VCAP pad 1 now faces pin 73; GND pad 2 -> via beside the D- via.
c8v, c8g = pad('C8', '1'), pad('C8', '2')
p73 = pad('U1', '73')
path('/MCU/VCAP', [p73, (117.0, p73[1]), (c8v[0], c8v[1] - 0.325), c8v], W_GND)
via('GND', 117.45, 63.6)
path('GND', [c8g, (117.45, 63.6)], W_GND)

# ---- In3 keep-out under the In2 stretch (tracks only; vias and fill allowed) ----
ka, kb = offset(I_CL, 0.6), offset(I_CL, -0.6)
z = pcbnew.ZONE(B)
z.SetIsRuleArea(True)
z.SetDoNotAllowTracks(True)
z.SetDoNotAllowVias(False)
z.SetDoNotAllowPads(False)
z.SetDoNotAllowZoneFills(False)
z.SetDoNotAllowFootprints(False)
z.SetLayer(IN3)
z.SetZoneName('USB_IN3_KEEPOUT')
ol = z.Outline()
ol.NewOutline()
for x, y in ka + kb[::-1]:
    ol.Append(MM(x), MM(y))
B.Add(z)

B.Save(PCB)

# ---- report --------------------------------------------------------------------
L = {}
for name, b_cu, inner, u6 in ((DP, dp_u1, ip, dp_u6), (DM, dm_u1, im, dm_u6)):
    vu, vl, bb = (VU_P, VL_P, bp) if name == DP else (VU_M, VL_M, bm)
    L[name] = (length(b_cu), length([vu] + inner + [vl]), length([vl] + bb + u6[::-1]))
jp = length([(xa6, jy + 0.3), (xa6, bridge + 0.25), (xa6 - 0.25, bridge), (u[4][0], bridge), u[4]])
jm = length([(xb7, jy + 0.3), (xb7, uy + 0.54), (u[2][0], uy + 0.29), u[2]])
tot = {DP: sum(L[DP]) + jp + 0.8, DM: sum(L[DM]) + jm + 0.8}   # + U6 pin-to-pin (0.77)
for n in (DP, DM):
    print(f'{n}: pin->via {L[n][0]:.1f}, In2 {L[n][1]:.1f}, B.Cu {L[n][2]:.1f} mm; '
          f'J2 pad -> U1 pin {tot[n]:.1f} mm (via A6/B7)')
print(f'skew {abs(tot[DP] - tot[DM]):.2f} mm; vias per line: 2')
print('stage 3 routed; now run kicad-cli pcb drc --refill-zones --save-board ...')
