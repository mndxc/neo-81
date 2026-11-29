"""Pi power self-hold (R27 + J8) on the board: place and route. Schematic side: schgen/pi_hold.py (2026-11-29).

Run once, after
  kicad-cli sch export netlist -o schgen/build/net.net h7b0-board.kicad_sch
  <KiCad python> schgen/addpcb.py          (adds R27, J8, parked)
then, from hardware/h7b0-board/:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/pi_hold.py
It refuses to run once J8 has been placed.

  J8   1-pad 2.54 mm THT pad (copper only) at (182.1, 135.74): J5's row continued, as its "pad 7".
  R27  10k 0603 on B.Cu at (182.4, 138.4), clear of J8's courtyard (a hand-soldered wire lands on J8).
  PI_HOLD  J8 -> R27, B.Cu, 0.25 mm.
  PI_EN    R27 -> via in the key-row gap -> In2 0.2 mm down x 180.2 -> the existing PI_EN via at
           (179.20, 107.25) beside R14 (where the EN run from U8 already lands on In2).
No group (small block; hand-edit freely).
"""
import sys
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
MM, T = pcbnew.FromMM, pcbnew.ToMM
BK, IN2 = pcbnew.B_Cu, pcbnew.In2_Cu


def P(x, y):
    return pcbnew.VECTOR2I(MM(x), MM(y))


j8, r27 = B.FindFootprintByReference('J8'), B.FindFootprintByReference('R27')
if j8 is None or r27 is None:
    sys.exit('R27/J8 not on the board: run schgen/addpcb.py first')
if abs(T(j8.GetPosition().x) - 182.1) < 0.01 and abs(T(j8.GetPosition().y) - 135.74) < 0.01:
    sys.exit('J8 is already placed (edit by hand now)')
j5 = B.FindFootprintByReference('J5')


def place(f, x, y, deg):
    if not f.IsFlipped():
        f.Flip(f.GetPosition(), False)
    f.SetPosition(P(x, y))
    f.SetOrientationDegrees(deg)


place(j8, 182.1, 135.74, j5.GetOrientationDegrees())
place(r27, 182.4, 138.4, 180)   # 180 deg on B.Cu puts pad 1 (PI_HOLD) east, pad 2 (PI_EN) west
pad = {(f.GetReference(), p.GetNumber()): p for f in (j8, r27) for p in f.Pads()}
nets = B.GetNetsByName()


def seg(a, b, net, w=0.2, layer=BK):
    t = pcbnew.PCB_TRACK(B)
    t.SetStart(P(*a)); t.SetEnd(P(*b)); t.SetWidth(MM(w)); t.SetLayer(layer); t.SetNet(nets[net])
    B.Add(t)


def via(x, y, net):
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(P(x, y)); v.SetWidth(MM(0.5)); v.SetDrill(MM(0.2))   # as the other PI_EN vias; v.SetNet(nets[net])
    v.SetLayerPair(pcbnew.F_Cu, BK)
    B.Add(v)


def xy(k):
    p = pad[k].GetPosition()
    return (round(T(p.x), 3), round(T(p.y), 3))


hold, en = xy(('R27', '1')), xy(('R27', '2'))
print('R27 pad1 (PI_HOLD)', hold, ' pad2 (PI_EN)', en)
jh = xy(('J8', '1'))
# PI_HOLD: J8 -> R27 pad 1
seg(jh, (hold[0], jh[1] + 1.0), '/Pi 5V/PI_HOLD', 0.25)
seg((hold[0], jh[1] + 1.0), hold, '/Pi 5V/PI_HOLD', 0.25)
# PI_EN: R27 pad 2 -> via (180.2, en_y) -> In2 up x 180.2 -> (179.2, 109.0) -> existing via (179.2, 107.25)
vx = 180.2
vy = 137.6   # inside the key-row gap y 135.7-138.8 (no-via areas above and below)
seg(en, (en[0] - 0.8, vy), 'PI_EN')
seg((en[0] - 0.8, vy), (vx, vy), 'PI_EN')
via(vx, vy, 'PI_EN')
seg((vx, vy), (vx, 110.0), 'PI_EN', layer=IN2)
seg((vx, 110.0), (179.2, 109.0), 'PI_EN', layer=IN2)
seg((179.2, 109.0), (179.2, 107.25), 'PI_EN', layer=IN2)
pcbnew.ZONE_FILLER(B).Fill(B.Zones())
B.Save(PCB)
print('placed J8, R27; routed PI_HOLD and PI_EN')
