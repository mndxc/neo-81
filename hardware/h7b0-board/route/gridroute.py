#!/usr/bin/env python3
"""Small grid router shared by route_keypad.py (stage 7) and route_qspi.py (stage 6).

A 0.1 mm grid over the whole board; per routed layer an owner grid for track
centres (other copper inflated by track half-width + clearance), and one for
via centres over all layers (other copper inflated by via radius + clearance,
plus every via rule from check_fanout.py: KP_NOVIA areas, key openings +
KEY_WEB, >= KEY_WEB from any key pad including its own (.kicad_dru physical
clearance), other parts' courtyards, crystal box, J4 strip band, screw head,
board edge). F.Cu tracks of every net stay out of the key openings + KEY_WEB.
The crystal box is closed to In2/B.Cu tracks and to vias; F.Cu may cross it
(In1 and In4 GND lie between F.Cu and the crystals). A* with turn penalties,
so paths are straight runs with 45 deg bends. Owner: 0 free, a net code =
only that net, HARD = nobody.
"""
import array
import heapq
import math

import pcbnew

MM, mm = pcbnew.FromMM, pcbnew.ToMM
W = 0.2

# ---- router settings
G = 0.1
X0, Y0, X1, Y1 = 111.5, 46.5, 186.0, 164.0
NX, NY = int(round((X1 - X0) / G)) + 1, int(round((Y1 - Y0) / G)) + 1
# routed layers and their cost per 0.1 mm step (x10); set by the caller with setup()
LAYERS = ['F.Cu', 'In2.Cu', 'B.Cu']
LCOST = [10, 16, 16]


def setup(layers, costs, via_cost=120):
    global LAYERS, LCOST, VIA_COST
    LAYERS[:] = layers
    LCOST[:] = costs
    VIA_COST = via_cost


VIA_COST = 120
CLR, VIA_R, TW2 = 0.15, 0.3, W / 2
MARGIN = 0.03                 # grid rounding
KEY_WEB = 0.25
CRYSTAL_BOX = (138.0, 60.0, 146.5, 71.5)
STRIP_BAND = (140.0, 105.8, 159.6, 108.1)
SCREW = (127.5, 52.1, 2.4)
HARD = -1
NET_CLR = {'WRX': 0.4}         # nets that need more than CLR to everything else (stage 5)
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
    tr0 = TW2 + CLR             # foreign copper edge -> track centre
    via0 = VIA_R + CLR          # foreign copper edge -> via centre
    extra = lambda item: NET_CLR.get(item.GetNetname(), CLR) - CLR
    for f in B.GetFootprints():
        for p in f.Pads():
            code = p.GetNetCode() or HARD
            tr_in, via_in = tr0 + extra(p), via0 + extra(p)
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
        tr_in, via_in = tr0 + extra(t), via0 + extra(t)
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
        tr_in, via_in = tr0, via0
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
                    if 'F.Cu' in LAYERS:
                        g.circle(g.trk[LAYERS.index('F.Cu')], mm(c.x), mm(c.y), mm(s.GetRadius()) + KEY_WEB + TW2)
                    g.circle(g.via, mm(c.x), mm(c.y), mm(s.GetRadius()) + KEY_WEB + VIA_R)
        elif f.IsFlipped():
            cy = f.GetCourtyard(pcbnew.B_CrtYd)
            if cy.OutlineCount():
                g.poly(g.via, cy, 0, HARD)                # via centre outside other parts' courtyards
    # crystals: no vias and no In2/B.Cu tracks in the box; F.Cu may cross it
    # (two solid GND planes, In1 and In4, lie between F.Cu and the crystals)
    # ... except GND: the box's guard vias and load-cap returns are GND (C35's GND pad sits
    # just inside it), so the box is GND-only rather than closed
    gnd = B.GetNetsByName()['GND'].GetNetCode()
    g.rect(g.via, *CRYSTAL_BOX, owner=gnd)
    for k, a in enumerate(g.trk):
        if LAYERS[k] != 'F.Cu':
            g.rect(a, *CRYSTAL_BOX, owner=gnd)
    g.rect(g.via, *STRIP_BAND)
    g.circle(g.via, *SCREW)
    if 'B.Cu' in LAYERS:
        g.circle(g.trk[LAYERS.index('B.Cu')], *SCREW)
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


def astar(g, code, src, dst, src_layers=(0,), dst_layers=(0,), limit=None, goal_fn=None):
    """dst may also be a list of (x, y) points: the path ends at whichever is
    cheapest; or None with goal_fn(layer, i, j) -> bool (plain Dijkstra).
    src/dst: (x, y); the path starts on one of src_layers and ends on one
    of dst_layers (indexes into LAYERS). Returns [(layer, i, j), ...] or None.
    limit: give up after this many expanded states.
    The state carries the last step's direction, so turns cost extra and the
    paths come out as long straight runs with 45 deg bends."""
    si, sj = cell(*src)
    goals = [] if dst is None else [cell(*p) for p in (dst if isinstance(dst[0], (tuple, list)) else [dst])]
    gset = set(goals)
    best = {}
    prev = {}
    h = (lambda i, j: int(min(math.hypot(i - a, j - b) for a, b in goals) * min(LCOST))) if goals else (lambda i, j: 0)
    heap = []
    for L in src_layers:
        start = (L, si, sj, -1)
        heap.append((h(si, sj), 0, start))
        best[start] = 0
    n = 0
    trk, via = g.trk, g.via
    while heap:
        f, c, s = heapq.heappop(heap)
        if best.get(s, 1 << 60) < c:
            continue
        L, i, j, d = s
        n += 1
        if limit and n > limit:
            return None
        if (goal_fn(L, i, j) if goal_fn else (L in dst_layers and (i, j) in gset)):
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
    if dst is None:                                # goal_fn search: the path ends where it ends
        i, j = path[-1][1], path[-1][2]
        dst = (round(X0 + i * G, 3), round(Y0 + j * G, 3))
    elif isinstance(dst[0], (tuple, list)):          # several goals: the one the path reached
        i, j = path[-1][1], path[-1][2]
        dst = min(dst, key=lambda p: (p[0] - (X0 + i * G)) ** 2 + (p[1] - (Y0 + j * G)) ** 2)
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
    if xy(path[0][1], path[0][2]) != tuple(src):
        tracks.insert(0, (LAYERS[path[0][0]], tuple(src), xy(path[0][1], path[0][2])))
    if xy(path[-1][1], path[-1][2]) != tuple(dst):
        tracks.append((LAYERS[path[-1][0]], xy(path[-1][1], path[-1][2]), tuple(dst)))
    return tracks, vias




def plane_stub(B, g, net, code, xy, layers, limit=400000):
    """Route a GND/+3V3 pad at xy (on one of `layers`) to a new via on the nearest legal
    site that reaches its plane (GND: In1/In4 everywhere; +3V3: inside the In3 fill), or
    to the net's existing copper if that is nearer. Returns (tracks, vias) or None."""
    In3 = B.GetLayerID('In3.Cu')
    fill3 = [z.GetFilledPolysList(In3) for z in B.Zones()
             if z.GetNetname() == '+3V3' and z.IsOnLayer(In3) and not z.GetIsRuleArea()]
    cache = {}

    def in_3v3(i, j):
        if (i, j) not in cache:
            p = pcbnew.VECTOR2I(MM(X0 + i * G), MM(Y0 + j * G))
            cache[i, j] = any(f.Contains(p) for f in fill3)
        return cache[i, j]

    netcells = set()
    for t in B.GetTracks():
        if t.GetNetname() != net or t.GetClass() == 'PCB_VIA' or t.GetLayerName() not in LAYERS:
            continue
        s, e = t.GetStart(), t.GetEnd()
        p0, p1 = (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y))
        if min((p0[0] - xy[0]) ** 2 + (p0[1] - xy[1]) ** 2, (p1[0] - xy[0]) ** 2 + (p1[1] - xy[1]) ** 2) < 0.25:
            continue
        n = int(round(max(abs(p1[0] - p0[0]), abs(p1[1] - p0[1])) / G))
        for k in range(n + 1):
            x = p0[0] + (p1[0] - p0[0]) * k / max(n, 1)
            y = p0[1] + (p1[1] - p0[1]) * k / max(n, 1)
            if abs(x - round(x, 1)) < 1e-6 and abs(y - round(y, 1)) < 1e-6:
                netcells.add((LAYERS.index(t.GetLayerName()),) + cell(x, y))
    hit = {}

    def goal(L, i, j):
        if (L, i, j) in netcells:
            hit['copper'] = True
            return True
        hit['copper'] = False
        k = j * NX + i
        if g.via[k] not in (0, code):
            return False
        if any(g.trk[m][k] not in (0, code) for m in range(len(LAYERS))):
            return False
        return net == 'GND' or in_3v3(i, j)
    path = astar(g, code, xy, None, src_layers=layers, goal_fn=goal, limit=limit)
    if not path:
        return None
    tracks, vias = to_items(path, xy, None)
    if not hit.get('copper'):
        vias = vias + [(round(X0 + path[-1][1] * G, 3), round(Y0 + path[-1][2] * G, 3))]
    return tracks, vias
