#!/usr/bin/env python3
"""Stage 4 (part): HSE/LSE crystal placement and routing, re-runnable.

Run with KiCad's Python, with the board closed in KiCad:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/route_crystals.py

What it does (2026-11-28, ROUTING_PLAN.md stage 4 "Crystals"):
  * places Y1, Y2, C14-C17 and nudges C2 (VDD pin 11 decoupling) so both
    crystal fans leave U1 pins 8/9 and 12/13 in straight lines with nothing
    crossing. Y1 is turned to 270 deg so pad 1 (HSE_IN) faces pin 12.
  * routes LSE_IN/LSE_OUT/HSE_IN/HSE_OUT on B.Cu (0.2 mm), with In4 (solid GND)
    directly under them.
  * C2's GND pad + one via sit between the LSE and HSE fans as a GND guard;
    each load cap's GND pad gets its own via to In4.
Re-running deletes only this script's copper: tracks on the four crystal nets
and GND vias inside the crystal box, then re-creates them.

Not done here (rest of stage 4): pin 10 (VSS) and the NRST / VBAT_SENSE /
KeyRow7 escapes (pins 14-16) go INWARD to vias under the U1 body, so no other
signal crosses the crystal area on B.Cu.
"""
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
MM = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
BCU = B.GetLayerID('B.Cu')

# Absolute board coordinates (the board already carries the A4 origin offset).
PLACE = {
    'C2':  (137.0, 64.75, 0),     # was 64.8: 0.175 mm to both crystal fans
    'Y2':  (140.3, 62.75, 90),    # pad 2 (LSE_OUT) at y 64.0 = pin 9
    'C16': (143.0, 61.5, 0),      # LSE_IN load cap, at Y2 pad 1
    'C17': (143.0, 64.0, 0),      # LSE_OUT load cap, at Y2 pad 2
    'Y1':  (140.7, 67.95, 270),   # pad 1 (HSE_IN) on top, spans y 65.05-67.05
    'C14': (144.4, 66.1, 0),      # HSE_IN load cap, at Y1 pad 1
    'C15': (144.4, 69.8, 0),      # HSE_OUT load cap, at Y1 pad 2
}
for ref, (x, y, rot) in PLACE.items():
    f = B.FindFootprintByReference(ref)
    f.SetPosition(V(x, y))
    f.SetOrientationDegrees(rot)

NETS = ['/MCU/LSE_IN', '/MCU/LSE_OUT', '/MCU/HSE_IN', '/MCU/HSE_OUT']
BOX = (138.0, 60.0, 146.5, 71.5)   # crystal area, for finding our GND vias
for t in list(B.GetTracks()):
    p = t.GetPosition()
    inbox = BOX[0] < pcbnew.ToMM(p.x) < BOX[2] and BOX[1] < pcbnew.ToMM(p.y) < BOX[3]
    if t.GetNetname() in NETS or (t.GetNetname() == 'GND' and inbox):
        B.Delete(t)


def pad(ref, num):
    for p in B.FindFootprintByReference(ref).Pads():
        if p.GetNumber() == num:
            q = p.GetPosition()
            return pcbnew.ToMM(q.x), pcbnew.ToMM(q.y)
    raise KeyError((ref, num))


def net(name):
    return B.FindNet(name)


def path(netname, pts, w=0.2):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(V(x1, y1)); t.SetEnd(V(x2, y2))
        t.SetWidth(MM(w)); t.SetLayer(BCU); t.SetNet(net(netname))
        B.Add(t)


def via(netname, x, y):
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(V(x, y)); v.SetWidth(MM(0.6)); v.SetDrill(MM(0.3))
    v.SetNet(net(netname)); B.Add(v)


u8, u9, u12, u13 = (pad('U1', n) for n in ('8', '9', '12', '13'))
y2p1, y2p2 = pad('Y2', '1'), pad('Y2', '2')
y1p1, y1p2 = pad('Y1', '1'), pad('Y1', '2')
c16, c17, c14, c15 = pad('C16', '1'), pad('C17', '1'), pad('C14', '1'), pad('C15', '1')

# LSE: OUT straight across into Y2 pad 2 and on to C17; IN turns up at x 138.7.
path('/MCU/LSE_OUT', [u9, (y2p2[0], u9[1]), c17])
path('/MCU/LSE_IN', [u8, (138.5, u8[1]), (138.7, u8[1] - 0.2), (138.7, y2p1[1] + 0.2),
                     (138.9, y2p1[1]), y2p1, c16])
# HSE: IN straight across into Y1 pad 1 (y 65.5 is inside it) and on to C14;
# OUT drops at x 138.75, outside C10's pad, into Y1 pad 2 and on to C15.
path('/MCU/HSE_IN', [u12, (y1p1[0], u12[1]), (y1p1[0], y1p1[1]), c14])
path('/MCU/HSE_OUT', [u13, (138.55, u13[1]), (138.75, u13[1] + 0.2), (138.75, y1p2[1] - 0.2),
                      (138.95, y1p2[1]), y1p2, c15])

# GND: guard via beside C2's GND pad (between the fans), one via per load cap.
c2g = pad('C2', '2')
via('GND', 138.95, 64.75)
path('GND', [c2g, (138.95, 64.75)], w=0.3)
for ref in ('C16', 'C17', 'C14'):
    gx, gy = pad(ref, '2')
    via('GND', gx + 0.85, gy)
    path('GND', [(gx, gy), (gx + 0.85, gy)], w=0.3)
# C15's GND via goes up: below y 68.76 SW23's no-via keepout starts at x 144.53.
gx, gy = pad('C15', '2')
via('GND', gx + 0.1, 68.2)
path('GND', [(gx, gy), (gx, 68.5), (gx + 0.1, 68.2)], w=0.3)

pcbnew.ZONE_FILLER(B).Fill(B.Zones())

B.Save(PCB)
print('crystals placed and routed')
