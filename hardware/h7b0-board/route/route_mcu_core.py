#!/usr/bin/env python3
"""Stage 4: MCU core hookups round U1 (decoupling, VDDA, VCAP, BOOT0, debug), re-runnable.

Run with KiCad's Python from hardware/h7b0-board, with the board closed in KiCad:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/route_mcu_core.py [board.kicad_pcb] [--own=path.json]
then refill zones and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

Ownership: every track and via this script draws is listed in
route/route_mcu_core.own.json. A re-run deletes exactly those items (matched by
net, layer and end points) and draws them again, so hand edits to anything else
survive. Delete the JSON only together with the copper it lists.

Rules it follows (ROUTING_PLAN.md stages 1-4):
  * vias only where check_fanout.py's mask allows them (outside the KP_NOVIA_*
    areas and key openings, the crystal box, other parts' courtyards);
  * power pins (VDD/VSS) go to their own cap on B.Cu; the cap pads drop into the
    planes (GND In1/In4, +3V3 In3) through their own vias;
  * the VSS pins with no cap nearby fan INWARD to vias under U1 (pin 10 by the
    crystals, pin 99);
  * VCAP 48 <-> 73 runs on In3 under the pin 51-72 pad column (no via can ever
    sit there, so it costs no escape room) and through SW21's no-via area;
    SWCLK and SWO share that column on In3, SWDIO/U1_RX/U1_TX/NRST use it on In2;
  * nothing crosses the crystal fans on B.Cu.
"""
import json
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
ARGS = [a for a in sys.argv[1:] if not a.startswith('--')]
PCB = ARGS[0] if ARGS else 'h7b0-board.kicad_pcb'
OWN = next((a.split('=', 1)[1] for a in sys.argv if a.startswith('--own=')),
           os.path.join(HERE, 'route_mcu_core.own.json'))

B = pcbnew.LoadBoard(PCB)
MM, mm = pcbnew.FromMM, pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
LAY = {n: B.GetLayerID(n) for n in ('B.Cu', 'In2.Cu', 'In3.Cu')}
NETS = B.GetNetsByName()

# ------------------------------------------------------------------ parts
# Turned so each cap's pads face the pins they serve without crossings
# (place/place_main.py carries the same angles).
ROTATE = {
    'C3': 180,    # VDD100/VSS99: GND pad next to pin 99, +3V3 pad reached round the right
    'C4': 270,    # VDD75/VSS74: GND pad level with pin 74, +3V3 pad above
    'C5': 270,    # VDD50/VSS49: +3V3 pad under pin 50, GND pad below
    'C7': 270,    # VCAP48: VCAP pad under pin 48, GND pad below
    'C12': 270,   # VDD27/VSS26: +3V3 pad under pin 27, GND pad below
}

# ------------------------------------------------------------------ copper
# (net, layer, width, [points])  and  (net, (x, y)) for vias (0.6/0.3).
T, VIAS = [], []


def t(net, w, *pts, layer='B.Cu'):
    T.append((net, layer, w, pts))


def via(net, x, y):
    VIAS.append((net, (x, y)))


G, P, VCAP, VDDA = 'GND', '+3V3', '/MCU/VCAP', '/MCU/VDDA'

# --- pins 99/100 + C3 (top right corner) -----------------------------------
t(G, 0.25, (132.0, 57.7), (132.0, 57.25), (132.6, 56.65))          # pin 99 -> C3 GND
t(G, 0.3, (132.0, 58.8), (132.0, 60.1)); via(G, 132.0, 60.1)          # pin 99 -> via under U1
t(P, 0.3, (132.5, 58.2), (133.3, 58.2), (134.28, 57.22), (134.28, 56.6))  # pin 100 -> C3 +3V3
t(P, 0.3, (132.5, 59.0), (132.9, 60.6)); via(P, 132.9, 60.6)          # pin 100 -> via under U1

# --- pin 6 + C1 ------------------------------------------------------------
t(P, 0.3, (134.5, 62.5), (136.0, 62.5))                              # pin 6 -> C1 +3V3
t(P, 0.4, (136.22, 62.0), (136.2, 61.0)); via(P, 136.2, 61.0)
t(G, 0.4, (137.78, 62.0), (137.8, 61.0)); via(G, 137.8, 61.0)

# --- pins 10/11 + C2 (between the crystal fans: inward vias) -----------------
t(G, 0.3, (133.5, 64.5), (133.2, 64.5), (132.6, 64.2)); via(G, 132.6, 64.2)    # pin 10
t(P, 0.3, (133.5, 65.0), (133.2, 65.0), (132.6, 65.4)); via(P, 132.6, 65.4)    # pin 11
t(P, 0.25, (134.5, 65.0), (136.0, 65.0))                             # pin 11 -> C2 +3V3

# --- VDDA: pins 19/20/21, C10/C11/C9, FB1, TP32 -----------------------------
t(VDDA, 0.3, (134.5, 69.5), (136.0, 69.5))                           # pin 20 -> C10
t(VDDA, 0.3, (134.5, 70.0), (136.0, 70.0))                           # pin 21 -> C10
t(VDDA, 0.4, (136.22, 69.6), (136.22, 73.0))                         # C10 - C11 - C9
t(VDDA, 0.3, (136.22, 73.0), (136.22, 75.8), (142.36, 75.8), (142.36, 74.6))  # C9 -> FB1 (under it)
t(VDDA, 0.3, (142.36, 74.6), (145.1, 74.6))                          # FB1 -> TP32
t(P, 0.3, (140.24, 74.6), (140.0, 73.6), (139.8, 73.3)); via(P, 139.8, 73.3)   # FB1 +3V3
t(G, 0.2, (134.5, 69.0), (135.3, 69.0), (135.6, 68.7), (137.78, 68.7))  # pin 19 (VSSA)
t(G, 0.4, (137.78, 68.7), (137.78, 73.0))                            # C10 - C11 - C9 GND
t(G, 0.3, (137.78, 68.7), (137.7, 68.25))                            # to C13's GND via
t(G, 0.4, (137.78, 73.0), (138.9, 73.0)); via(G, 138.9, 73.0)

# --- pins 26/27 + C12 (bottom right) ---------------------------------------
t(P, 0.3, (132.0, 74.2), (132.0, 75.3))                              # pin 27 -> C12 +3V3
t(P, 0.3, (132.2, 75.53), (131.67, 75.53), (130.9, 76.3)); via(P, 130.9, 76.3)
t(G, 0.3, (132.5, 74.3), (133.25, 75.05), (133.25, 77.08), (132.2, 77.08))  # pin 26 -> C12 GND
t(G, 0.3, (133.25, 77.08), (133.3, 77.9)); via(G, 133.3, 77.9)

# --- pins 48/49/50 + C5, C7, C6 (bottom left) --------------------------------
t(P, 0.3, (120.5, 74.2), (120.5, 75.3))                              # pin 50 -> C5 +3V3
t(P, 0.3, (120.2, 75.6), (118.8, 75.6)); via(P, 118.8, 75.6)
t(G, 0.2, (121.05, 74.3), (121.05, 77.08))                           # pin 49 down between C5/C7
t(G, 0.3, (121.05, 77.08), (120.2, 77.08))                           # -> C5 GND
t(G, 0.3, (121.05, 77.08), (121.9, 77.08))                           # -> C7 GND
t(G, 0.3, (120.2, 77.08), (119.2, 76.7)); via(G, 119.2, 76.7)
t(G, 0.3, (121.9, 77.08), (123.0, 77.08), (123.2, 77.3)); via(G, 123.2, 77.3)
t(VCAP, 0.3, (121.5, 74.2), (121.5, 75.3))                           # pin 48 -> C7 VCAP
t(VCAP, 0.3, (121.9, 75.53), (122.43, 75.53), (123.1, 76.2)); via(VCAP, 123.1, 76.2)
t(P, 0.4, (125.05, 76.5), (125.0, 75.3)); via(P, 125.0, 75.3)       # C6 bulk
t(G, 0.4, (126.95, 76.5), (128.0, 77.0)); via(G, 128.0, 77.0)

# --- VCAP 48 <-> 73 on In3, TP31 --------------------------------------------
t(VCAP, 0.3, (119.3, 61.0), (120.4, 61.0)); via(VCAP, 120.4, 61.0)   # pin 73 -> via under U1
t(VCAP, 0.3, (120.4, 61.0), (119.2, 61.0), (119.2, 72.8), (122.6, 76.2), (123.1, 76.2),
  layer='In3.Cu')
t(VCAP, 0.3, (123.1, 76.2), (122.5, 76.8), (122.5, 78.6), (122.9, 79.0), layer='In3.Cu')
via(VCAP, 122.9, 79.0)
t(VCAP, 0.3, (122.9, 79.0), (123.5, 79.6))                           # -> TP31

# --- pins 74/75 + C4 (top left) ---------------------------------------------
t(G, 0.3, (118.6, 60.5), (116.6, 60.5))                              # pin 74 -> C4 GND
t(G, 0.3, (116.4, 60.4), (115.3, 60.4)); via(G, 115.3, 60.4)
t(P, 0.3, (118.6, 60.0), (117.55, 60.0), (116.75, 59.2))             # pin 75 -> C4 +3V3
t(P, 0.3, (116.4, 58.83), (116.4, 57.9)); via(P, 116.4, 57.9)

# --- BOOT0: pin 94 -> R1 (pull-down) -> In2 -> JP1 (DFU strap to +3V3) --------
BOOT0 = '/MCU/BOOT0'
t(BOOT0, 0.2, (129.5, 57.7), (129.5, 57.0), (129.28, 56.78))         # pin 94 -> R1 pad 1
t(BOOT0, 0.2, (129.28, 56.4), (128.6, 55.72), (128.6, 55.4)); via(BOOT0, 128.6, 55.4)
t(BOOT0, 0.2, (128.6, 55.4), (151.8, 55.4), (153.4, 57.0), layer='In2.Cu')
via(BOOT0, 153.4, 57.0)
t(BOOT0, 0.2, (153.4, 57.0), (152.65, 57.0))                         # -> JP1 pad 2
t(G, 0.3, (130.93, 56.4), (132.72, 56.4))                            # R1 GND -> C3 GND (pin 99's via)
t(P, 0.3, (151.35, 57.0), (148.4, 57.0), (148.4, 59.3))              # JP1 pad 1 -> U5 pin 8 (+3V3)

# --- Debug header J6 (SWD, SWO, NRST, USART1) ---------------------------------
# J6 pads (B.Cu SMD, 2 x 4, 2.54 mm): left column x 115.44: U1_RX 83.65, SWO 88.73,
# SWCLK 93.81, +3V3 98.89; right column x 118.75: GND 81.11, U1_TX 86.19,
# NRST 91.27, SWDIO 96.35. The right column sits in SW31/SW41's no-via areas, so
# its vias go in the row gap at y 87.6; the left column's go between its pads.
#
# SWDIO, U1_RX, U1_TX (left side, pins 72/69/68) can't leave outward (the USB via
# pair and C8's GND via block them), so they drop to vias just inside the pads and
# run on In2 in four lanes UNDER the pin 51-72 pad column (x 118.05-119.55, where
# no via can ever go), together with NRST (pin 14, crossing under U1 on In2 at
# y 66.6). At U1's corner the lanes step east round C5's two vias, run south
# under SW21/SW31 (tracks are allowed there) and fan out to the row-gap vias.
# Lane order west -> east: SWDIO, RX, TX, NRST, which is also the via order.
D_SWDIO, D_RX, D_TX, D_NRST = '/MCU/SWDIO', '/MCU/U1_RX', '/MCU/U1_TX', '/MCU/NRST'
t(D_SWDIO, 0.2, (119.4, 61.5), (119.9, 61.5), (120.6, 62.2)); via(D_SWDIO, 120.6, 62.2)
t(D_RX, 0.2, (119.4, 63.0), (120.3, 63.0), (120.6, 63.3)); via(D_RX, 120.6, 63.3)
t(D_TX, 0.2, (119.4, 63.5), (119.9, 63.5), (120.3, 63.9), (121.4, 63.9)); via(D_TX, 121.4, 63.9)
t(D_NRST, 0.2, (133.5, 66.5), (132.6, 66.5), (132.5, 66.6)); via(D_NRST, 132.5, 66.6)
Y_STEP, Y_FAN = 72.6, 80.0
for net, (vx, vy), lane, tx in ((D_SWDIO, (120.6, 62.2), 118.05, 116.9),
                                (D_RX, (120.6, 63.3), 118.55, 118.2),
                                (D_TX, (121.4, 63.9), 119.05, 119.3),
                                (D_NRST, (132.5, 66.6), 119.55, 120.4)):
    east = lane + 1.8
    t(net, 0.2, (vx, vy), (lane, vy), (lane, Y_STEP), (east, Y_STEP + 1.8), (east, Y_FAN),
      (tx, Y_FAN + east - tx), (tx, 87.6), layer='In2.Cu')
    via(net, tx, 87.6)
t(D_SWDIO, 0.2, (116.9, 87.6), (117.1, 87.8), (117.1, 95.95), (117.6, 96.35))  # between the columns
t(D_RX, 0.2, (118.2, 87.6), (117.6, 87.0), (117.1, 87.0), (117.1, 84.4), (116.6, 83.9))
t(D_TX, 0.2, (119.3, 87.6), (119.3, 86.5))
t(D_NRST, 0.2, (120.4, 87.6), (119.6, 88.4), (119.6, 90.9))

# SWCLK (pin 76) and SWO (pin 89) drop to vias just inside U1's top row and run
# on In3: west along y 60.2 / 59.5, then down the same under-pad column as VCAP
# (lanes x 118.05 / 118.45, VCAP at 119.2). At U1's corner they step west to
# x 117.15 / 117.55, between the USB via pair (116.55, 74.45) and C5's vias, and
# east of USB_IN3_KEEPOUT and the board-edge clip notch (x <= 114.73 at y 77.2),
# then run south under J6 into vias between its left-column pads.
D_SWCLK, D_SWO = '/MCU/SWCLK', '/MCU/SWO'
t(D_SWCLK, 0.2, (120.5, 59.0), (120.5, 60.2)); via(D_SWCLK, 120.5, 60.2)
t(D_SWO, 0.2, (127.0, 59.0), (127.0, 60.1)); via(D_SWO, 127.0, 60.1)
t(D_SWO, 0.2, (127.0, 60.1), (126.4, 59.5), (118.05, 59.5), (118.05, 72.4), (117.15, 73.3),
  (117.15, 84.48), (115.44, 86.19), layer='In3.Cu')
via(D_SWO, 115.44, 86.19)
t(D_SWO, 0.2, (115.44, 86.19), (115.44, 88.4))
t(D_SWCLK, 0.2, (120.5, 60.2), (118.45, 60.2), (118.45, 72.8), (117.55, 73.7), (117.55, 89.5),
  (115.78, 91.27), (115.44, 91.27), layer='In3.Cu')
via(D_SWCLK, 115.44, 91.27)
t(D_SWCLK, 0.2, (115.44, 91.27), (115.44, 93.5))

# J6 power pads
t(P, 0.4, (115.44, 98.89), (115.44, 100.6)); via(P, 115.44, 100.6)
t(G, 0.4, (118.75, 81.11), (115.7, 81.11)); via(G, 115.7, 81.11)


# ------------------------------------------------------------------ apply
def key_track(net, layer, a, b):
    a, b = (round(a[0], 3), round(a[1], 3)), (round(b[0], 3), round(b[1], 3))
    return ['T', net, layer] + list(min(a, b) + max(a, b))


def key_via(net, p):
    return ['V', net, round(p[0], 3), round(p[1], 3)]


def item_key(it):
    if it.GetClass() == 'PCB_VIA':
        p = it.GetPosition()
        return key_via(it.GetNetname(), (mm(p.x), mm(p.y)))
    s, e = it.GetStart(), it.GetEnd()
    return key_track(it.GetNetname(), it.GetLayerName(), (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y)))


def main():
    old = []
    if os.path.exists(OWN):
        old = json.load(open(OWN))
    old = {tuple(k) for k in old}
    gone = 0
    for it in list(B.GetTracks()):
        if tuple(item_key(it)) in old:
            B.Delete(it)
            gone += 1

    for ref, ang in ROTATE.items():
        B.FindFootprintByReference(ref).SetOrientationDegrees(ang)

    own = []
    for net, layer, w, pts in T:
        for a, b in zip(pts, pts[1:]):
            tr = pcbnew.PCB_TRACK(B)
            tr.SetStart(V(*a))
            tr.SetEnd(V(*b))
            tr.SetWidth(MM(w))
            tr.SetLayer(LAY[layer])
            tr.SetNet(NETS[net])
            B.Add(tr)
            own.append(key_track(net, layer, a, b))
    for net, p in VIAS:
        v = pcbnew.PCB_VIA(B)
        v.SetPosition(V(*p))
        v.SetWidth(MM(0.6))
        v.SetDrill(MM(0.3))
        v.SetNet(NETS[net])
        B.Add(v)
        own.append(key_via(net, p))

    B.Save(PCB)
    json.dump(own, open(OWN, 'w'), indent=0)
    print(f'removed {gone} old items, drew {len(own)} ({sum(1 for k in own if k[0] == "T")} tracks, '
          f'{len(VIAS)} vias); rotated {", ".join(ROTATE)}')


main()
