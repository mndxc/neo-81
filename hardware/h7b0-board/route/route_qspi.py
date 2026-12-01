#!/usr/bin/env python3
"""Stage 6: QUADSPI, U1 -> U5 (W25Q128) plus R15 and the test pads, scripted. Re-runnable.

Run from hardware/h7b0-board with KiCad's Python, the board closed in KiCad:
  $KPY route/route_qspi.py [--board=PCB]
then refill zones and run DRC. Ownership in route/route_qspi.own.json (or
BOARD.qspi.own.json for a scratch board): a re-run deletes exactly that copper
first, then redraws it (same copper every time).

Why not Freerouting: QSPI-only Freerouting runs (q1-q3, 2026-12-01) connected
all six nets but with its optimiser off (it hangs, stage 5) the lengths were
50-69 mm for CLK and up to 84 mm for IO3. The grid router in gridroute.py
finds the shortest legal path, so CLK goes first and gets the direct way:
pin 36 on U1's south side, east under the decoupling caps and up the east
side of the crystal box to U5 pin 6 (the box is closed to inner/back tracks
and vias). B.Cu is cheapest, In2 next; In3 is the +3V3 plane and stays out;
F.Cu (mostly keypad matrix) only at a high cost.
"""
import json
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gridroute as gr  # noqa: E402

OPT = dict((a[2:].split('=', 1) + [''])[:2] for a in sys.argv[1:] if a.startswith('--'))
PCB = OPT.get('board', 'h7b0-board.kicad_pcb')
REAL = os.path.abspath(PCB) == os.path.abspath('h7b0-board.kicad_pcb')
OWN = os.path.join(HERE, 'route_qspi.own.json') if REAL else PCB + '.qspi.own.json'
MM, mm = pcbnew.FromMM, pcbnew.ToMM
W = gr.W
gr.setup(['F.Cu', 'In2.Cu', 'B.Cu'], [30, 14, 10], via_cost=300)
B_ = gr.LAYERS.index('B.Cu')

# U5 block power pads, routed first to their planes (GND In1/In4, +3V3 In3)
POWER_PADS = ['R15.1', 'U5.8', 'C35.1', 'C35.2', 'U5.4']
# (net, from pad, to pad), in routing order: CLK first
LINKS = [
    ('QSPI_CLK', 'U1.36', 'U5.6'),
    ('QSPI_IO2', 'U1.1', 'U5.3'),
    ('QSPI_IO3', 'U1.23', 'U5.7'),
    ('QSPI_NCS', 'U1.92', 'U5.1'),
    ('QSPI_IO1', 'U1.78', 'U5.2'),
    ('QSPI_IO0', 'U1.66', 'U5.5'),
    ('QSPI_NCS', 'R15.2', 'U5.1'),
    ('QSPI_CLK', 'TP23.1', 'U5.6'),
    ('QSPI_NCS', 'TP24.1', 'U5.1'),
    ('QSPI_IO0', 'TP25.1', 'U5.5'),
    ('QSPI_IO1', 'TP26.1', 'U5.2'),
    ('QSPI_IO2', 'TP27.1', 'U5.3'),
    ('QSPI_IO3', 'TP28.1', 'U5.7'),
]


def pad_xy(B, ref):
    r, n = ref.split('.')
    p = [q for q in B.FindFootprintByReference(r).Pads() if q.GetNumber() == n][0]
    return round(mm(p.GetPosition().x), 3), round(mm(p.GetPosition().y), 3), p.GetNetname()


def main():
    B = pcbnew.LoadBoard(PCB)
    if os.path.exists(OWN):
        old = {tuple(k) for k in json.load(open(OWN))}
        for t in list(B.GetTracks()):
            if tuple(gr.item_key(t)) in old:
                B.Delete(t)
    nets = B.GetNetsByName()
    g = gr.build(B)
    own = []
    total = {}
    drawn = {}
    # first the U5 block's power pads, each to its plane through a via of its own, so the
    # signal runs leave them an exit (R15's +3V3 pad was boxed in by IO0/IO1 otherwise)
    for ref in POWER_PADS:
        x, y, net = pad_xy(B, ref)
        code = nets[net].GetNetCode()
        res = gr.plane_stub(B, g, net, code, (x, y), (B_,))
        if not res:
            sys.exit('FAILED plane stub %s' % ref)
        tracks, vias = res
        draw(B, g, nets, own, net, code, tracks, vias)
        print('%-9s %-6s -> plane via %s' % (net, ref, vias[-1] if vias else 'own copper'))
    for net, a, b in LINKS:
        ax, ay, na = pad_xy(B, a)
        bx, by, nb = pad_xy(B, b)
        assert na == nb == net, (a, b, na, nb)
        code = nets[net].GetNetCode()
        goals = [(bx, by)]
        if a.startswith(('TP', 'R15')):
            # a stub: it may join its net's B.Cu copper anywhere (every 0.5 mm along it)
            for layer, p, q in drawn.get(net, []):
                if layer == 'B.Cu':
                    # exact grid points on the track (0/45/90 deg runs between grid points)
                    n = int(round(max(abs(q[0] - p[0]), abs(q[1] - p[1])) / gr.G))
                    for k in range(n + 1):
                        x, y = p[0] + (q[0] - p[0]) * k / max(n, 1), p[1] + (q[1] - p[1]) * k / max(n, 1)
                        if abs(x - round(x, 1)) < 1e-6 and abs(y - round(y, 1)) < 1e-6:
                            goals.append((round(x, 1), round(y, 1)))
        path = gr.astar(g, code, (ax, ay), goals, src_layers=(B_,), dst_layers=(B_,))
        if not path:
            sys.exit('FAILED %s %s -> %s' % (net, a, b))
        tracks, vias = gr.to_items(path, (ax, ay), goals)
        drawn.setdefault(net, []).extend(tracks)
        draw(B, g, nets, own, net, code, tracks, vias)
        length = sum(((q[0] - p[0]) ** 2 + (q[1] - p[1]) ** 2) ** 0.5 for _, p, q in tracks)
        total[net] = total.get(net, 0) + length
        print('%-9s %-6s -> %-5s %5.1f mm  %d tracks %d vias' % (net, a, b, length, len(tracks), len(vias)))
    json.dump(sorted(own), open(OWN, 'w'), indent=0)
    pcbnew.SaveBoard(PCB, B)
    print('total per net (mm):', {k: round(v, 1) for k, v in total.items()})


def draw(B, g, nets, own, net, code, tracks, vias):
    for layer, p, q in tracks:
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(pcbnew.VECTOR2I(MM(p[0]), MM(p[1])))
        t.SetEnd(pcbnew.VECTOR2I(MM(q[0]), MM(q[1])))
        t.SetWidth(MM(W))
        t.SetLayer(B.GetLayerID(layer))
        t.SetNet(nets[net])
        B.Add(t)
        own.append(gr.key(net, layer, p, q))
        k = gr.LAYERS.index(layer)
        g.seg(g.trk[k], p[0], p[1], q[0], q[1], W + gr.CLR, code)
        g.seg(g.via, p[0], p[1], q[0], q[1], gr.TW2 + gr.CLR + gr.VIA_R, code)
    for p in vias:
        if tuple(gr.vkey(net, p)) in {tuple(k) for k in own}:
            continue                    # an earlier link of this net already has a via here
        v = pcbnew.PCB_VIA(B)
        v.SetPosition(pcbnew.VECTOR2I(MM(p[0]), MM(p[1])))
        v.SetWidth(MM(0.6))
        v.SetDrill(MM(0.3))
        v.SetNet(nets[net])
        B.Add(v)
        own.append(gr.vkey(net, p))
        for k in range(len(gr.LAYERS)):
            g.circle(g.trk[k], p[0], p[1], gr.VIA_R + gr.CLR + gr.TW2, code)
        g.circle(g.via, p[0], p[1], 2 * gr.VIA_R + gr.CLR, code)

main()
