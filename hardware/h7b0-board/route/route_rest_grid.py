#!/usr/bin/env python3
"""Stage 8 finisher: route whatever is still unconnected with the grid router. Re-runnable.

Run from hardware/h7b0-board with KiCad's Python, the board closed in KiCad:
  $KPY route/route_rest_grid.py [--board=PCB] [--skip=regex]
It deletes its own copper from a previous run (route/route_rest_grid.own.json,
or BOARD.grid.own.json for a scratch board), saves, runs kicad-cli DRC to get
the unconnected list, then routes each item pair with route/gridroute.py on
F.Cu, In2 and B.Cu (In3 stays the +3V3 plane), shortest pairs first:
  * GND / +3V3 pairs: the pad (or track end) gets a stub to a new via on the
    nearest legal site whose In3 point is inside the +3V3 fill (+3V3) - GND
    vias reach the solid In1/In4 planes anywhere;
  * every other pair: a path from one item to the other.
Pairs it can't route are listed. --skip leaves matching nets alone (e.g. the
stage 9 J4 mounting pad is skipped always).
"""
import json
import os
import re
import subprocess
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gridroute as gr  # noqa: E402

OPT = dict((a[2:].split('=', 1) + [''])[:2] for a in sys.argv[1:] if a.startswith('--'))
PCB = OPT.get('board', 'h7b0-board.kicad_pcb')
REAL = os.path.abspath(PCB) == os.path.abspath('h7b0-board.kicad_pcb')
OWN = os.path.join(HERE, 'route_rest_grid.own.json') if REAL else PCB + '.grid.own.json'
SKIP = re.compile(OPT['skip']) if OPT.get('skip') else None
MM, mm = pcbnew.FromMM, pcbnew.ToMM
W = gr.W
gr.setup(['F.Cu', 'In2.Cu', 'B.Cu'], [14, 12, 10], via_cost=150)
PLANE_NETS = ('GND', '+3V3')


def unconnected(board):
    out = os.path.join(HERE, 'fr', 'grid_drc.json') if os.path.abspath(board) == os.path.abspath('h7b0-board.kicad_pcb') \
        else os.path.join(os.path.dirname(os.path.abspath(board)), 'grid_drc.json')   # route/fr is git-ignored
    subprocess.run(['kicad-cli', 'pcb', 'drc', '--refill-zones', '--save-board', '--format', 'json',
                    '-o', out, board], check=True, capture_output=True)
    pairs = []
    for u in json.load(open(out))['unconnected_items']:
        items = []
        for it in u['items']:
            d = it['description']
            m = re.search(r'\[([^\]]+)\]', d)
            lay = re.search(r' on (\S+\.Cu)', d)
            kind = d.split()[0]
            items.append({'net': m.group(1) if m else '', 'kind': kind, 'desc': d,
                          'layer': lay.group(1) if lay else None,
                          'xy': (round(it['pos']['x'], 3), round(it['pos']['y'], 3))})
        pairs.append(items)
    return pairs


def trim(board, rounds=3):
    """Clean what DRC reports as dangling, without cutting live copper:
      * via_dangling: delete the via (strip vias whose net reached the J4 stub on B.Cu
        through a via of its own, run x1: DB11, DB13);
      * track_dangling: shorten the track back to the nearest point where other copper of
        its net (a track end, a via, a pad) touches it; delete it only if nothing does
        (port stubs Freerouting joined part-way, SW101 QON).
    Returns a list of what changed."""
    out = os.path.join(HERE, 'fr', 'grid_drc.json') if os.path.abspath(board) == os.path.abspath('h7b0-board.kicad_pcb') \
        else os.path.join(os.path.dirname(os.path.abspath(board)), 'grid_drc.json')   # route/fr is git-ignored
    log = []
    for _ in range(rounds):
        subprocess.run(['kicad-cli', 'pcb', 'drc', '--refill-zones', '--save-board', '--severity-all',
                        '--format', 'json', '-o', out, board], check=True, capture_output=True)
        spots = []
        for v in json.load(open(out))['violations']:
            if v['type'] in ('track_dangling', 'via_dangling'):
                it = v['items'][0]
                net = re.search(r'\[([^\]]+)\]', it['description'])
                spots.append((v['type'], net.group(1) if net else '', it['pos']['x'], it['pos']['y']))
        if not spots:
            break
        B = pcbnew.LoadBoard(board)
        n = 0
        for kind, net, x, y in spots:
            hit = None
            for t in B.GetTracks():
                if t.GetNetname() == net and (t.GetClass() == 'PCB_VIA') == (kind == 'via_dangling') \
                        and t.HitTest(pcbnew.VECTOR2I(MM(x), MM(y))):
                    hit = t
                    break
            if hit is None:
                continue
            if kind == 'via_dangling':
                log.append(('deleted via',) + tuple(gr.item_key(hit)))
                B.Delete(hit)
                n += 1
                continue
            s, e = hit.GetStart(), hit.GetEnd()
            S, E = (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y))
            L2 = (E[0] - S[0]) ** 2 + (E[1] - S[1]) ** 2
            if L2 < 1e-9:
                continue
            best = 0.0
            pts = []
            hk = tuple(gr.item_key(hit))
            for o in B.GetTracks():
                # (not `o is hit`: SWIG hands out a new proxy object per access)
                if o.GetNetname() != net or tuple(gr.item_key(o)) == hk:
                    continue
                if o.GetClass() == 'PCB_VIA':
                    p = o.GetPosition()
                    pts.append((mm(p.x), mm(p.y)))
                else:
                    pts += [(mm(o.GetStart().x), mm(o.GetStart().y)), (mm(o.GetEnd().x), mm(o.GetEnd().y))]
            for f in B.GetFootprints():
                for pd in f.Pads():
                    if pd.GetNetname() == net:
                        pts.append((mm(pd.GetPosition().x), mm(pd.GetPosition().y)))
                        if not pd.IsOnLayer(hit.GetLayer()):
                            continue
                        # the pad's real copper (HitTest on the custom key pads matches more)
                        shape = pd.GetEffectivePolygon(hit.GetLayer(), pcbnew.ERROR_INSIDE)
                        for k in range(0, 21):
                            q = (S[0] + (E[0] - S[0]) * k / 20, S[1] + (E[1] - S[1]) * k / 20)
                            if shape.Contains(pcbnew.VECTOR2I(MM(q[0]), MM(q[1]))):
                                pts.append(q)
            # the dangling end is the one nothing else of the net touches (DRC's spot is
            # not necessarily that end); S = connected end, E = dangling end
            touch = lambda P: any((P[0] - q[0]) ** 2 + (P[1] - q[1]) ** 2 < 1e-4 for q in pts)
            if touch(E) and not touch(S):
                S, E = E, S
            elif touch(E) and touch(S):
                continue                          # both ends live: leave it
            elif not touch(E) and not touch(S):
                # neither end registers: the dangling one is farther from the joins along it
                on = [q for q in pts if 0 < ((q[0] - S[0]) * (E[0] - S[0]) + (q[1] - S[1]) * (E[1] - S[1])) / L2 < 1]
                if not on:
                    log.append(('deleted track',) + tuple(gr.item_key(hit)))
                    B.Delete(hit)
                    n += 1
                    continue
                dS = min((q[0] - S[0]) ** 2 + (q[1] - S[1]) ** 2 for q in on)
                dE = min((q[0] - E[0]) ** 2 + (q[1] - E[1]) ** 2 for q in on)
                if dS > dE:
                    S, E = E, S
            for q in pts:
                u = ((q[0] - S[0]) * (E[0] - S[0]) + (q[1] - S[1]) * (E[1] - S[1])) / L2
                if 0 < u <= 1:
                    px, py = S[0] + u * (E[0] - S[0]), S[1] + u * (E[1] - S[1])
                    if (px - q[0]) ** 2 + (py - q[1]) ** 2 < 1e-4:
                        best = max(best, u)
            key = tuple(gr.item_key(hit))
            if best <= 1e-6:
                log.append(('deleted track',) + key)
                B.Delete(hit)
            else:
                nx, ny = S[0] + best * (E[0] - S[0]), S[1] + best * (E[1] - S[1])
                hit.SetStart(pcbnew.VECTOR2I(MM(S[0]), MM(S[1])))
                hit.SetEnd(pcbnew.VECTOR2I(MM(round(nx, 4)), MM(round(ny, 4))))
                log.append(('shortened track',) + key + ('to', round(nx, 3), round(ny, 3)))
            n += 1
        pcbnew.SaveBoard(board, B)
        if not n:
            break
    return log


def layers_of(item):
    if item['kind'] == 'Via' or item['desc'].startswith('PTH pad'):
        return tuple(range(len(gr.LAYERS)))
    if item['layer'] in gr.LAYERS:
        return (gr.LAYERS.index(item['layer']),)
    return ()


def main():
    B = pcbnew.LoadBoard(PCB)
    if os.path.exists(OWN):
        old = {tuple(k) for k in json.load(open(OWN))}
        for t in list(B.GetTracks()):
            if tuple(gr.item_key(t)) in old:
                B.Delete(t)
        pcbnew.SaveBoard(PCB, B)
    pairs = unconnected(PCB)
    B = pcbnew.LoadBoard(PCB)
    nets = B.GetNetsByName()
    g = gr.build(B)
    # +3V3 fill on In3, for plane vias
    In3 = B.GetLayerID('In3.Cu')
    fill3 = [z.GetFilledPolysList(In3) for z in B.Zones()
             if z.GetNetname() == '+3V3' and z.IsOnLayer(In3) and not z.GetIsRuleArea()]
    in3_cache = {}

    def in_3v3(i, j):
        if (i, j) not in in3_cache:
            p = pcbnew.VECTOR2I(MM(gr.X0 + i * gr.G), MM(gr.Y0 + j * gr.G))
            in3_cache[i, j] = any(f.Contains(p) for f in fill3)
        return in3_cache[i, j]

    own = []
    failed = []

    def draw(net, code, tracks, vias):
        for layer, p, q in tracks:
            if p == q:
                continue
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
                continue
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

    def dist(pr):
        (a, b) = pr[0]['xy'], pr[1]['xy']
        return ((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2) ** 0.5

    todo = [p for p in pairs if len(p) == 2 and p[0]['net'] == p[1]['net']]
    todo.sort(key=lambda p: (p[0]['net'] not in PLANE_NETS, dist(p)))
    done_plane = set()
    for a, b in todo:
        net = a['net']
        if 'of J4' in a['desc'] + b['desc'] and 'Pad MP' in a['desc'] + b['desc']:
            continue                      # stage 9: J4's right mounting pad
        if net.startswith('unconnected-') or (SKIP and SKIP.search(net)):
            continue
        code = nets[net].GetNetCode()
        if net in PLANE_NETS:
            # the item that isn't already on the plane: a pad or a track (not a via/zone)
            src = a if a['kind'] in ('Pad', 'Track') else b
            if src['xy'] in done_plane:
                continue
            L0 = layers_of(src)
            if not L0:
                failed.append((net, src['desc'], 'no routed layer'))
                continue

            netcells = set()
            for t in B.GetTracks():
                if t.GetNetname() != net or t.GetClass() == 'PCB_VIA' or t.GetLayerName() not in gr.LAYERS:
                    continue
                s, e = t.GetStart(), t.GetEnd()
                p0, p1 = (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y))
                if min((p0[0] - src['xy'][0]) ** 2 + (p0[1] - src['xy'][1]) ** 2,
                       (p1[0] - src['xy'][0]) ** 2 + (p1[1] - src['xy'][1]) ** 2) < 0.25:
                    continue
                n = int(round(max(abs(p1[0] - p0[0]), abs(p1[1] - p0[1])) / gr.G))
                for k in range(n + 1):
                    x = p0[0] + (p1[0] - p0[0]) * k / max(n, 1)
                    y = p0[1] + (p1[1] - p0[1]) * k / max(n, 1)
                    if abs(x - round(x, 1)) < 1e-6 and abs(y - round(y, 1)) < 1e-6:
                        netcells.add((gr.LAYERS.index(t.GetLayerName()),) + gr.cell(x, y))
            hits = {}

            def goal(L, i, j, code=code, net=net):
                if (L, i, j) in netcells:          # joins the net's own copper: no via needed
                    hits['copper'] = True
                    return True
                hits['copper'] = False
                k = j * gr.NX + i
                if g.via[k] not in (0, code):
                    return False
                if any(g.trk[m][k] not in (0, code) for m in range(len(gr.LAYERS))):
                    return False
                return net == 'GND' or in_3v3(i, j)
            path = gr.astar(g, code, src['xy'], None, src_layers=L0, goal_fn=goal, limit=400000)
            if not path:
                failed.append((net, src['desc'], src['xy']))
                print('FAILED', net, src['desc'][:50], src['xy'])
                continue
            tracks, vias = gr.to_items(path, src['xy'], None)
            end = (round(gr.X0 + path[-1][1] * gr.G, 3), round(gr.Y0 + path[-1][2] * gr.G, 3))
            draw(net, code, tracks, vias + ([] if hits.get('copper') else [end]))
            done_plane.add(src['xy'])
            print('%-14s %s -> plane via %s' % (net, src['xy'], end))
            continue
        # a lone pad against the rest of its net (key nets' U1 pins, mostly): aim at
        # every grid point of the net's existing copper on its own layer, not at
        # the one item DRC names (the matrix runs across the whole board)
        lone = [x for x in (a, b) if x['kind'] == 'Pad']
        if len(lone) == 1 and net not in PLANE_NETS:
            src = lone[0]
            sx, sy = src['xy']
            goalset, goalxy = set(), []
            for t in B.GetTracks():
                if t.GetNetname() != net or t.GetClass() == 'PCB_VIA':
                    continue
                if t.GetLayerName() not in gr.LAYERS:
                    continue
                Lk = gr.LAYERS.index(t.GetLayerName())
                s, e = t.GetStart(), t.GetEnd()
                p0, p1 = (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y))
                if min(((p0[0] - sx) ** 2 + (p0[1] - sy) ** 2), ((p1[0] - sx) ** 2 + (p1[1] - sy) ** 2)) < 0.25:
                    continue                    # the pad's own stub
                n = int(round(max(abs(p1[0] - p0[0]), abs(p1[1] - p0[1])) / gr.G))
                for k in range(n + 1):
                    x = p0[0] + (p1[0] - p0[0]) * k / max(n, 1)
                    y = p0[1] + (p1[1] - p0[1]) * k / max(n, 1)
                    if abs(x - round(x, 1)) < 1e-6 and abs(y - round(y, 1)) < 1e-6:
                        goalset.add((Lk,) + gr.cell(x, y))
                        goalxy.append((round(x, 1), round(y, 1)))
            if goalxy:
                # nearest 400 goal points steer the heuristic; any of them ends the search
                goalxy.sort(key=lambda q: (q[0] - sx) ** 2 + (q[1] - sy) ** 2)
                path = gr.astar(g, code, src['xy'], goalxy[:400], src_layers=layers_of(src),
                                limit=4000000, goal_fn=lambda L, i, j, gs=goalset: (L, i, j) in gs)
                if path:
                    tracks, vias = gr.to_items(path, src['xy'], None)   # ends on the net's copper
                    draw(net, code, tracks, vias)
                    print('%-14s %s -> net copper  %d tracks %d vias' % (net, src['xy'], len(tracks), len(vias)))
                    continue
                failed.append((net, src['desc'], 'to net copper'))
                print('FAILED %-14s %s -> net copper' % (net, src['xy']))
                continue
        La, Lb = layers_of(a), layers_of(b)
        if not La or not Lb:
            failed.append((net, a['desc'], b['desc']))
            continue
        path = gr.astar(g, code, a['xy'], b['xy'], src_layers=La, dst_layers=Lb, limit=3000000)
        if not path:
            failed.append((net, a['xy'], b['xy']))
            print('FAILED %-14s %s -> %s' % (net, a['xy'], b['xy']))
            continue
        tracks, vias = gr.to_items(path, a['xy'], b['xy'])
        draw(net, code, tracks, vias)
        print('%-14s %s -> %s  %d tracks %d vias' % (net, a['xy'], b['xy'], len(tracks), len(vias)))
    pcbnew.SaveBoard(PCB, B)
    trimmed = trim(PCB)
    B = pcbnew.LoadBoard(PCB)
    have = {tuple(gr.item_key(t)) for t in B.GetTracks()}
    own = [k for k in own if tuple(k) in have]
    json.dump(sorted(own), open(OWN, 'w'), indent=0)
    for k in trimmed:
        print('  trim:', k)
    print('drew %d tracks + %d vias; %d failed' % (
        sum(k[0] == 'T' for k in own), sum(k[0] == 'V' for k in own), len(failed)))
    for f in failed:
        print('  failed:', f)


main()
