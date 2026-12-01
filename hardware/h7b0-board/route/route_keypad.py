#!/usr/bin/env python3
"""Stage 7: the keypad matrix (10 rows x 5 columns), scripted. Re-runnable.

Run from hardware/h7b0-board with KiCad's Python, the board closed in KiCad:
  $KPY route/route_keypad.py [--board=PCB] [--svg=out.svg]
then refill zones and run DRC. Every track and via it draws is listed in
route/route_keypad.own.json (or BOARD.keypad.own.json for a scratch board);
a re-run deletes exactly those first, then redraws (same copper every time).

1. Ports. Freerouting can't reach the keypad pads: KiCad exports each one as a
   custom shape, which Freerouting splits into a small core pin plus netless
   copper tiles that box the core in (a keypad-only run left 60 of 83
   connections unrouted, 2026-12-01). So each pad gets a short F.Cu stub from
   its anchor (in the pad's tab) straight out to PORT_R from the key centre,
   outside the contact area (mask opening r 3.2 + KEY_WEB 0.25). On the
   small-pad keys (SW14, SW25, SW34, SW103) ~0.3 mm of the stub lies inside
   the opening: the key's own net, so the carbon pill shorts nothing new.
2. Matrix. Freerouting with the ports still left 9-12 links open and wandering
   rows (keypad-only runs k1-k3), so the matrix is routed here by a small
   grid router (0.1 mm, 8 directions, A*) on F.Cu, In2 and B.Cu: each
   column's keys are joined top to bottom, then each row's keys left to right.
   F.Cu is cheapest, so columns come out as straight F.Cu lines beside the
   keys and rows cross them with a short via hop (In2 or B.Cu) in the row
   gap. Clearances: 0.15 mm to all copper of other nets (tracks 0.2 mm, vias
   0.6/0.3). Vias only where check_fanout.py allows one: outside the KP_NOVIA
   areas and key openings + 0.25 mm, other parts' courtyards, the crystal box,
   the J4 strip band, the top-left screw head, 0.5 mm from the board edge.
   F.Cu tracks of every net stay out of the key openings + 0.25 mm.
   The U1 ends of the 15 key nets are left to route/route_rest_fr.py.
"""
import json
import math
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
OPT = dict((a[2:].split('=', 1) + [''])[:2] for a in sys.argv[1:] if a.startswith('--'))
PCB = OPT.get('board', 'h7b0-board.kicad_pcb')
REAL = os.path.abspath(PCB) == os.path.abspath('h7b0-board.kicad_pcb')
OWN = os.path.join(HERE, 'route_keypad.own.json') if REAL else PCB + '.keypad.own.json'
MM, mm = pcbnew.FromMM, pcbnew.ToMM
W = 0.2
PORT_R = 4.4          # x or y offset of the port end from the key centre
DIR = {'1': (1, 0), '2': (-1, 0)}   # pad 1 (lower-right tab) east, pad 2 (upper-left) west
# SW25 sits 4 mm from the right edge: its column port points south. The others
# would short an existing via/pad going east/west (first DRC, 2026-12-01):
# SW24 row (GND via 165.6, 63.6), SW105 row (U2's thermal pad), SW103 column
# (VBUS via 152.9, 154.2)
OVERRIDE = {('SW25', '1'): (0, 1), ('SW24', '2'): (0, -1), ('SW105', '2'): (0, -1),
            ('SW103', '1'): (0, 1)}
# SW21's column tab sits between the +3V3 via (125.0, 75.3) east and the VCAP
# via (123.1, 76.2) south: a 45 deg stub between them (end offset from the anchor)
DIAG = {('SW21', '1'): (0.85, 0.85)}

from gridroute import (G, X0, Y0, LAYERS, KEY_WEB, CLR, VIA_R, TW2, cell, build, astar, to_items, key, vkey, item_key)  # noqa: E402


def port_end(f, p):
    r = f.GetReference()
    c = f.GetPosition()
    cx, cy = mm(c.x), mm(c.y)
    ax, ay = mm(p.GetPosition().x), mm(p.GetPosition().y)
    dx, dy = OVERRIDE.get((r, p.GetNumber()), DIR[p.GetNumber()])
    if (r, p.GetNumber()) in DIAG:
        bx, by = ax + DIAG[r, p.GetNumber()][0], ay + DIAG[r, p.GetNumber()][1]
    elif dx:
        bx, by = cx + dx * PORT_R, ay
    else:
        bx, by = ax, cy + dy * PORT_R
    assert math.hypot(bx - cx, by - cy) > 3.2 + KEY_WEB + W / 2 + 0.2, r
    return (ax, ay), (round(bx, 3), round(by, 3))


def links(B):
    """(net, src port, dst port): columns top to bottom, then rows left to right."""
    pads = {}
    for f in B.GetFootprints():
        if f.GetReference().startswith('SW'):
            for p in f.Pads():
                n = p.GetNetname()
                if n.startswith('Key'):
                    pads.setdefault(n, []).append(port_end(f, p)[1])
    out = []
    for n in sorted(pads, key=lambda n: (not n.startswith('KeyCol'), n)):
        ps = sorted(pads[n], key=(lambda p: (p[1], p[0])) if n.startswith('KeyCol') else (lambda p: (p[0], p[1])))
        out += [(n, a, b) for a, b in zip(ps, ps[1:])]
    return out


def main():
    B = pcbnew.LoadBoard(PCB)
    if os.path.exists(OWN):
        old = {tuple(k) for k in json.load(open(OWN))}
        for t in list(B.GetTracks()):
            if tuple(item_key(t)) in old:
                B.Delete(t)
    own = []
    nets = B.GetNetsByName()

    def add_track(net, layer, a, b):
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(pcbnew.VECTOR2I(MM(a[0]), MM(a[1])))
        t.SetEnd(pcbnew.VECTOR2I(MM(b[0]), MM(b[1])))
        t.SetWidth(MM(W))
        t.SetLayer(B.GetLayerID(layer))
        t.SetNet(nets[net])
        B.Add(t)
        own.append(key(net, layer, a, b))

    for f in B.GetFootprints():
        if f.GetReference().startswith('SW'):
            for p in f.Pads():
                a, b = port_end(f, p)
                add_track(p.GetNetname(), 'F.Cu', a, b)
    print('ports: %d stubs' % len(own))

    g = build(B)
    print('grid built')
    failed = []
    svg = []
    for net, a, b in links(B):
        code = nets[net].GetNetCode()
        path = astar(g, code, a, b)
        if not path:
            failed.append((net, a, b))
            print('FAILED', net, a, b)
            continue
        tracks, vias = to_items(path, a, b)
        for layer, p, q in tracks:
            add_track(net, layer, p, q)
            k = LAYERS.index(layer)
            g.seg(g.trk[k], p[0], p[1], q[0], q[1], W + CLR, code)
            g.seg(g.via, p[0], p[1], q[0], q[1], TW2 + CLR + VIA_R, code)
            svg.append((layer, p, q))
        for p in vias:
            v = pcbnew.PCB_VIA(B)
            v.SetPosition(pcbnew.VECTOR2I(MM(p[0]), MM(p[1])))
            v.SetWidth(MM(0.6))
            v.SetDrill(MM(0.3))
            v.SetNet(nets[net])
            B.Add(v)
            own.append(vkey(net, p))
            for k in range(len(LAYERS)):
                g.circle(g.trk[k], p[0], p[1], VIA_R + CLR + TW2, code)
            g.circle(g.via, p[0], p[1], 2 * VIA_R + CLR, code)
        print('%-9s %6.1f,%6.1f -> %6.1f,%6.1f  %d tracks %d vias' % (net, a[0], a[1], b[0], b[1], len(tracks), len(vias)))
    json.dump(sorted(own), open(OWN, 'w'), indent=0)
    pcbnew.SaveBoard(PCB, B)
    print('drew %d tracks + %d vias; %d links failed' % (
        sum(k[0] == 'T' for k in own), sum(k[0] == 'V' for k in own), len(failed)))


main()
