#!/usr/bin/env python3
"""Stage 9 copper clean-up. Re-runnable.

Run from hardware/h7b0-board with KiCad's Python, the board closed in KiCad:
  $KPY route/route_stage9.py [--board=PCB]

  1. J4's right mounting pad (GND, boxed in by the LEDK track since stage 5) gets a
     stub to a GND plane via (gridroute.plane_stub). Its copper is listed in
     route/route_stage9.own.json (BOARD.stage9.own.json for a scratch board) and
     deleted first on a re-run.
  2. The VBAT feed to R20 (the VBAT_SENSE divider; it carries uA) was drawn by
     Freerouting at VBAT's HighCurrent class width, 1.0 mm. Every VBAT track that is
     Freerouting's (route_rest_fr.rest.own.json) is set to SENSE_W. Stage 2's VBAT
     pours and tracks are not touched.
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
OWN = os.path.join(HERE, 'route_stage9.own.json') if REAL else PCB + '.stage9.own.json'
MM, mm = pcbnew.FromMM, pcbnew.ToMM
SENSE_W = 0.25
gr.setup(['F.Cu', 'In2.Cu', 'B.Cu'], [14, 12, 10], via_cost=150)


def main():
    B = pcbnew.LoadBoard(PCB)
    if os.path.exists(OWN):
        old = {tuple(k) for k in json.load(open(OWN))}
        for t in list(B.GetTracks()):
            if tuple(gr.item_key(t)) in old:
                B.Delete(t)
    nets = B.GetNetsByName()
    own = []

    # 1. J4 right mounting pad -> GND plane via
    j4 = B.FindFootprintByReference('J4')
    mp = max((p for p in j4.Pads() if p.GetNumber() == 'MP'), key=lambda p: p.GetPosition().x)
    xy = (round(mm(mp.GetPosition().x), 1), round(mm(mp.GetPosition().y), 1))
    g = gr.build(B)
    code = nets['GND'].GetNetCode()
    res = gr.plane_stub(B, g, 'GND', code, xy, (gr.LAYERS.index('B.Cu'),))
    if not res:
        sys.exit('J4 right MP: no route to a GND via')
    tracks, vias = res
    for layer, p, q in tracks:
        if p == q:
            continue
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(pcbnew.VECTOR2I(MM(p[0]), MM(p[1])))
        t.SetEnd(pcbnew.VECTOR2I(MM(q[0]), MM(q[1])))
        t.SetWidth(MM(gr.W))
        t.SetLayer(B.GetLayerID(layer))
        t.SetNet(nets['GND'])
        B.Add(t)
        own.append(gr.key('GND', layer, p, q))
    for p in vias:
        v = pcbnew.PCB_VIA(B)
        v.SetPosition(pcbnew.VECTOR2I(MM(p[0]), MM(p[1])))
        v.SetWidth(MM(0.6))
        v.SetDrill(MM(0.3))
        v.SetNet(nets['GND'])
        B.Add(v)
        own.append(gr.vkey('GND', p))
    print('J4 right MP %s -> %d tracks, vias %s' % (xy, len(tracks), vias))

    # 2. VBAT sense feed width
    fr = {tuple(k) for k in json.load(open(os.path.join(HERE, 'route_rest_fr.rest.own.json')))}
    n = 0
    for t in B.GetTracks():
        if t.GetClass() == 'PCB_TRACK' and t.GetNetname() == 'VBAT' and tuple(gr.item_key(t)) in fr:
            t.SetWidth(MM(SENSE_W))
            n += 1
    print('VBAT sense feed: %d tracks set to %.2f mm' % (n, SENSE_W))

    pcbnew.SaveBoard(PCB, B)
    json.dump(sorted(own), open(OWN, 'w'), indent=0)


main()
