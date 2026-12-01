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
import array
import heapq
import json
import math
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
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

# ---- router settings
G = 0.1
X0, Y0, X1, Y1 = 111.5, 46.5, 186.0, 164.0
NX, NY = int(round((X1 - X0) / G)) + 1, int(round((Y1 - Y0) / G)) + 1
LAYERS = ['F.Cu', 'In2.Cu', 'B.Cu']
LCOST = [10, 16, 16]          # per 0.1 mm step (x10)
VIA_COST = 120
CLR, VIA_R, TW2 = 0.15, 0.3, W / 2
MARGIN = 0.03                 # grid rounding
KEY_WEB = 0.25
CRYSTAL_BOX = (138.0, 60.0, 146.5, 71.5)
STRIP_BAND = (140.0, 105.8, 159.6, 108.1)
SCREW = (127.5, 52.1, 2.4)
HARD = -1
PLANES = ('PLANE_',)          # In1/In4 GND, In3 +3V3: vias get antipads, tracks never go there


def key(net, layer, a, b):
    a, b = (round(a[0], 3), round(a[1], 3)), (round(b[0], 3), round(b[1], 3))
    return ['T', net, layer] + list(min(a, b) + max(a, b))


def vkey(net, p):
    return ['V', net, round(p[0], 3), round(p[1], 3)]


def item_key(t):
    if t.GetClass() == 'PCB_VIA':
        p = t.GetPosition()
        return vkey(t.GetNetname(), (mm(p.x), mm(p.y)))
    s, e = t.GetStart(), t.GetEnd()
    return key(t.GetNetname(), t.GetLayerName(), (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y)))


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


# ------------------------------------------------------------------ grid
def cell(x, y):
    return int(round((x - X0) / G)), int(round((y - Y0) / G))


class Grid:
    """Per layer: owner of each cell for a track centre (inflated by the track
    half width + clearance) and, over all layers, for a via centre. 0 free,
    a net code = only that net may use it, HARD = nobody."""

    def __init__(self):
        n = NX * NY
        self.trk = [array.array('i', [0]) * n for _ in LAYERS]
        self.via = array.array('i', [0]) * n

    @staticmethod
    def _mark(a, k, owner):
        v = a[k]
        if v == 0:
            a[k] = owner
        elif v != owner:
            a[k] = HARD

    def seg(self, a, ax, ay, bx, by, r, owner=HARD):
        r += MARGIN
        i0, j0 = cell(min(ax, bx) - r, min(ay, by) - r)
        i1, j1 = cell(max(ax, bx) + r, max(ay, by) + r)
        vx, vy = bx - ax, by - ay
        L = vx * vx + vy * vy
        r2 = r * r
        for j in range(max(j0, 0), min(j1, NY - 1) + 1):
            y = Y0 + j * G
            for i in range(max(i0, 0), min(i1, NX - 1) + 1):
                x = X0 + i * G
                u = 0.0 if L == 0 else max(0.0, min(1.0, ((x - ax) * vx + (y - ay) * vy) / L))
                dx, dy = x - ax - u * vx, y - ay - u * vy
                if dx * dx + dy * dy < r2:
                    self._mark(a, j * NX + i, owner)

    def poly(self, a, sps, r, owner):
        s = pcbnew.SHAPE_POLY_SET(sps)
        if r > 0:
            s.Inflate(MM(r + MARGIN), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, MM(0.01))
        bb = s.BBox()
        i0, j0 = cell(mm(bb.GetX()), mm(bb.GetY()))
        i1, j1 = cell(mm(bb.GetRight()), mm(bb.GetBottom()))
        for j in range(max(j0, 0), min(j1, NY - 1) + 1):
            y = MM(Y0 + j * G)
            for i in range(max(i0, 0), min(i1, NX - 1) + 1):
                if s.Contains(pcbnew.VECTOR2I(MM(X0 + i * G), y)):
                    self._mark(a, j * NX + i, owner)

    def rect(self, a, x0, y0, x1, y1, owner=HARD):
        i0, j0 = cell(x0, y0)
        i1, j1 = cell(x1, y1)
        for j in range(max(j0, 0), min(j1, NY - 1) + 1):
            for i in range(max(i0, 0), min(i1, NX - 1) + 1):
                a[j * NX + i] = owner

    def circle(self, a, cx, cy, r, owner=HARD):
        self.seg(a, cx, cy, cx, cy, r, owner)


def build(B):
    g = Grid()
    lid = {B.GetLayerID(l): k for k, l in enumerate(LAYERS)}
    tr_in = TW2 + CLR           # foreign copper edge -> track centre
    via_in = VIA_R + CLR        # foreign copper edge -> via centre
    for f in B.GetFootprints():
        for p in f.Pads():
            code = p.GetNetCode() or HARD
            for L, k in lid.items():
                if p.IsOnLayer(L):
                    g.poly(g.trk[k], p.GetEffectivePolygon(L, pcbnew.ERROR_OUTSIDE), tr_in, code)
            for L in p.GetLayerSet().CuStack():
                g.poly(g.via, p.GetEffectivePolygon(L, pcbnew.ERROR_OUTSIDE), via_in, code)
                break
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                ps = p.GetEffectiveHoleShape()
                hx, hy = mm(p.GetPosition().x), mm(p.GetPosition().y)
                hr = mm(max(p.GetDrillSize().x, p.GetDrillSize().y)) / 2
                for a in g.trk:
                    g.circle(a, hx, hy, hr + 0.25 + TW2)
                g.circle(g.via, hx, hy, hr + 0.25 + VIA_R)
    for t in B.GetTracks():
        code = t.GetNetCode()
        if t.GetClass() == 'PCB_VIA':
            p = t.GetPosition()
            x, y, r = mm(p.x), mm(p.y), mm(t.GetWidth(pcbnew.F_Cu)) / 2
            for a in g.trk:
                g.circle(a, x, y, r + tr_in, code)
            g.circle(g.via, x, y, r + via_in, code)
            continue
        s, e = t.GetStart(), t.GetEnd()
        hw = mm(t.GetWidth()) / 2
        if t.GetLayer() in lid:
            g.seg(g.trk[lid[t.GetLayer()]], mm(s.x), mm(s.y), mm(e.x), mm(e.y), hw + tr_in, code)
        g.seg(g.via, mm(s.x), mm(s.y), mm(e.x), mm(e.y), hw + via_in, code)
    for z in B.Zones():
        name = z.GetZoneName()
        if z.GetIsRuleArea():
            if name.startswith('KP_NOVIA'):
                g.poly(g.via, z.Outline(), VIA_R, HARD)
            elif name == 'USB_IN3_KEEPOUT':
                pass                                     # In3 isn't routed here
            continue
        if name.startswith(PLANES):
            continue
        code = z.GetNetCode()
        for L in z.GetLayerSet().CuStack():
            fill = z.GetFilledPolysList(L)
            if not fill.OutlineCount():
                continue
            if L in lid:
                g.poly(g.trk[lid[L]], fill, tr_in, code)
            g.poly(g.via, fill, via_in, code)
    # keys: F.Cu tracks and vias out of the contact areas (+ web)
    for f in B.GetFootprints():
        r = f.GetReference()
        if r.startswith('SW'):
            # .kicad_dru: any via (own net too) >= 0.25 mm from a key pad (physical clearance)
            for p in f.Pads():
                g.poly(g.via, p.GetEffectivePolygon(pcbnew.F_Cu, pcbnew.ERROR_OUTSIDE), KEY_WEB + VIA_R, HARD)
            for s in f.GraphicalItems():
                if s.GetLayerName() == 'F.Mask' and s.GetShape() == pcbnew.SHAPE_T_CIRCLE:
                    c = s.GetCenter()
                    g.circle(g.trk[0], mm(c.x), mm(c.y), mm(s.GetRadius()) + KEY_WEB + TW2)
                    g.circle(g.via, mm(c.x), mm(c.y), mm(s.GetRadius()) + KEY_WEB + VIA_R)
        elif f.IsFlipped():
            cy = f.GetCourtyard(pcbnew.B_CrtYd)
            if cy.OutlineCount():
                g.poly(g.via, cy, 0, HARD)                # via centre outside other parts' courtyards
    # crystals: no vias and no In2/B.Cu tracks in the box; F.Cu may cross it
    # (two solid GND planes, In1 and In4, lie between F.Cu and the crystals)
    g.rect(g.via, *CRYSTAL_BOX)
    for a in g.trk[1:]:
        g.rect(a, *CRYSTAL_BOX)
    g.rect(g.via, *STRIP_BAND)
    g.circle(g.via, *SCREW)
    g.circle(g.trk[2], *SCREW)
    # board edge: outside cells and a band along every edge
    edge = mm(B.GetDesignSettings().m_CopperEdgeClearance)
    outl = pcbnew.SHAPE_POLY_SET()
    B.GetBoardPolygonOutlines(outl, True)
    for o in range(outl.OutlineCount()):
        for ch in [outl.Outline(o)] + [outl.Hole(o, h) for h in range(outl.HoleCount(o))]:
            pts = [(mm(ch.CPoint(i).x), mm(ch.CPoint(i).y)) for i in range(ch.PointCount())]
            for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
                for a in g.trk:
                    g.seg(a, ax, ay, bx, by, edge + TW2)
                g.seg(g.via, ax, ay, bx, by, edge + VIA_R)
    for j in range(NY):
        y = MM(Y0 + j * G)
        for i in range(NX):
            if not outl.Contains(pcbnew.VECTOR2I(MM(X0 + i * G), y)):
                k = j * NX + i
                g.via[k] = HARD
                for a in g.trk:
                    a[k] = HARD
    return g


# ------------------------------------------------------------------ A*
# 8 directions in angular order (so a 45 deg turn is an index step of 1)
STEPS8 = [(1, 0, 10), (1, 1, 14), (0, 1, 10), (-1, 1, 14), (-1, 0, 10), (-1, -1, 14), (0, -1, 10), (1, -1, 14)]


TURN = {0: 0, 1: 6, 2: 20, 3: 60, 4: 200}   # cost of a turn by 45 deg steps (straight runs, few bends)


def astar(g, code, src, dst):
    """src/dst: (x, y) on F.Cu (port ends). Returns [(layer, i, j), ...].
    The state carries the last step's direction, so turns cost extra and the
    paths come out as long straight runs with 45 deg bends."""
    si, sj = cell(*src)
    di, dj = cell(*dst)
    best = {}
    prev = {}
    start = (0, si, sj, -1)
    h = lambda i, j: int(10 * math.hypot(i - di, j - dj))
    heap = [(h(si, sj), 0, start)]
    best[start] = 0
    trk, via = g.trk, g.via
    while heap:
        f, c, s = heapq.heappop(heap)
        if best.get(s, 1 << 60) < c:
            continue
        L, i, j, d = s
        if L == 0 and i == di and j == dj:
            path = [s]
            while s in prev:
                s = prev[s]
                path.append(s)
            return [(q[0], q[1], q[2]) for q in path[::-1]]
        for nd, (di_, dj_, w) in enumerate(STEPS8):
            ni, nj = i + di_, j + dj_
            if not (0 <= ni < NX and 0 <= nj < NY):
                continue
            o = trk[L][nj * NX + ni]
            if o != 0 and o != code:
                continue
            if w == 14:                           # no corner cutting
                o1, o2 = trk[L][j * NX + ni], trk[L][nj * NX + i]
                if (o1 != 0 and o1 != code) or (o2 != 0 and o2 != code):
                    continue
            turn = 0 if d < 0 else TURN[min((nd - d) % 8, (d - nd) % 8)]
            nc = c + w * LCOST[L] // 10 + turn
            t = (L, ni, nj, nd)
            if nc < best.get(t, 1 << 60):
                best[t] = nc
                prev[t] = s
                heapq.heappush(heap, (nc + h(ni, nj), nc, t))
        o = via[j * NX + i]
        if o == 0 or o == code:
            for M in range(len(LAYERS)):
                if M == L:
                    continue
                o2 = trk[M][j * NX + i]
                if o2 != 0 and o2 != code:
                    continue
                nc = c + VIA_COST
                t = (M, i, j, -1)
                if nc < best.get(t, 1 << 60):
                    best[t] = nc
                    prev[t] = s
                    heapq.heappush(heap, (nc + h(i, j), nc, t))
    return None


def to_items(path, src, dst):
    """Grid path -> tracks [(layer, a, b)] and vias [p]; exact port ends at both ends."""
    xy = lambda i, j: (round(X0 + i * G, 3), round(Y0 + j * G, 3))
    tracks, vias = [], []
    runs, cur = [], [path[0]]
    for s in path[1:]:
        if s[0] != cur[-1][0]:
            runs.append(cur)
            vias.append(xy(s[1], s[2]))
            cur = [s]
        else:
            cur.append(s)
    runs.append(cur)
    for r in runs:
        pts = [xy(i, j) for _, i, j in r]
        # merge collinear steps
        out = [pts[0]]
        for k in range(1, len(pts) - 1):
            ax, ay = out[-1]
            bx, by = pts[k]
            cx, cy = pts[k + 1]
            if abs((bx - ax) * (cy - by) - (by - ay) * (cx - bx)) > 1e-9:
                out.append(pts[k])
        if len(pts) > 1:
            out.append(pts[-1])
        for a, b in zip(out, out[1:]):
            tracks.append((LAYERS[r[0][0]], a, b))
    # join the grid ends to the exact port ends
    if path[0][0] == 0 and xy(path[0][1], path[0][2]) != src:
        tracks.insert(0, ('F.Cu', src, xy(path[0][1], path[0][2])))
    if xy(path[-1][1], path[-1][2]) != dst:
        tracks.append(('F.Cu', xy(path[-1][1], path[-1][2]), dst))
    return tracks, vias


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
