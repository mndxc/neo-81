#!/usr/bin/env python3
"""Stage 5, part 1: the J4 end of the FMC display bus and NWE, re-runnable.

Run with KiCad's Python from hardware/h7b0-board, with the board closed in KiCad:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/route_fmc.py [--out=board.kicad_pcb]
then refill zones and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

Ownership: like route_mcu_core.py, every track and via this script draws is
listed in route/route_fmc.own.json and a re-run deletes exactly those first.
Deterministic: a re-run on an unchanged board redraws the same copper.

The U1 side of the bus is drawn by route/route_fmc_fr.py (Freerouting).

J4 end, fixed geometry. J4's pads (B.Cu, 0.5 mm pitch) only
open south, into a key row where vias are banned, so every pad from 14
(DB15) to 45 (GND) runs a 0.2 mm B.Cu stub straight down, spreads 0.1 mm
per pad on a 30 degree slant, and ends on a via of its own in the key-row
gap below (two staggered rows, y 106.5 / 107.4, 0.6 mm apart in x). The GND
pads between the signals get their vias too, so each signal has a ground pin
and via beside it; WRX (pad 36) has GND on both sides. The inner-layer runs
are to leave the strip northward between the row-1 vias. GND pads 1-13
share a bar with two vias (the left mounting pad joins the left one); pad 50
joins C37's GND copper. The right mounting pad is boxed in by LEDK: stage 9.
Also fixed: R28 1 - JP2 1 (NWE), R28 2 - JP2 2 (WRX), R29 1 - R8 1 (+3V3).
NWE (U1 pin 86 -> R28 pad 1) is routed on B.Cu by the router below: the
only lane is between the top-left screw head (r 2.4 mm) and BOOT0's via.

Every non-FMC U1 pin (and BL_EN, pin 59) is left to stage 8; afterwards
route/check_fanout_route.py must still fan out all of them.
"""
import heapq
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
_argv = sys.argv[1:]
sys.argv = sys.argv[:1]
import check_fanout as cf  # noqa: E402  (loads h7b0-board.kicad_pcb)
import pcbnew  # noqa: E402

OUT = next((a.split('=', 1)[1] for a in _argv if a.startswith('--out=')), cf.PCB)
OWN = os.path.join(HERE, 'route_fmc.own.json')
B = cf.B
MM, mm = pcbnew.FromMM, pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
LAYERS = ('B.Cu', 'In2.Cu', 'In3.Cu')
LID = [B.GetLayerID(n) for n in LAYERS]
NETS = B.GetNetsByName()

# ------------------------------------------------------------------ grid
G = 0.1
X0, Y0, X1, Y1 = 113.0, 47.0, 163.0, 109.0
NX, NY = int(round((X1 - X0) / G)) + 1, int(round((Y1 - Y0) / G)) + 1
NC = NX * NY
HARD = -1
TW = 0.2
CLR = 0.15
MARGIN = 0.02                       # grid safety
TRK = TW / 2 + CLR + MARGIN         # copper edge -> track centre

FIXED_T, FIXED_V = [], []           # (net, layer, width, pts) / (net, (x, y))


def ft(net, w, *pts, layer='B.Cu'):
    FIXED_T.append((net, layer, w, pts))


def fv(net, x, y):
    FIXED_V.append((net, (x, y)))


# ------------------------------------------------------------------ J4 end
J4 = B.FindFootprintByReference('J4')
J4PAD = {p.GetNumber(): p for p in J4.Pads()}
ROW1, ROW2 = 106.5, 107.4
YB = 99.6                            # bend start: below the SYS track at y 98.95 (pads 46/47)
VX0 = 140.5                          # strip via x for pad 14; 0.6 mm per pad after that
for k in range(32):
    pad = J4PAD[str(14 + k)]
    net = pad.GetNetname()
    px, py = cf.pos(pad)
    vx = round(VX0 + 0.6 * k, 3)
    vy = ROW1 if k % 2 == 0 else ROW2
    s = vx - px
    ft(net, 0.2, (px, py), (px, YB), (vx, YB + s * math.sqrt(3)), (vx, vy))
    fv(net, vx, vy)

# GND pads 1-13: stubs to a bar, a via each end; the left mounting pad joins the left via.
bar_y = 98.6
for n in range(1, 14):
    px, py = cf.pos(J4PAD[str(n)])
    ft('GND', 0.25, (px, py), (px, bar_y))
x1 = cf.pos(J4PAD['1'])[0]
x13 = cf.pos(J4PAD['13'])[0]
ft('GND', 0.3, (x13, bar_y), (x1, bar_y), (x1 - 0.6, bar_y), (132.25, 98.0))
fv('GND', 132.25, 98.0)
ft('GND', 0.4, (132.25, 96.0), (132.25, 98.0))                  # MP (left) -> via
ft('GND', 0.3, (x13 - 0.5, bar_y), (138.7, 99.4), (138.7, 99.8))
fv('GND', 138.7, 99.8)
# Pad 50 (GND) is boxed in by LEDK above and SYS below: east to C37's GND end.
p50 = cf.pos(J4PAD['50'])
ft('GND', 0.3, (p50[0], p50[1]), (p50[0], 97.6), (162.32, 97.6))
# The right mounting pad (GND) is boxed in by the LEDK track at y 96.55: left for stage 9.

# ------------------------------------------------------------------ top parts
NWE, WRX = '/MCU/FMC_NWE', 'WRX'
ft(NWE, 0.25, (132.675, 52.6), (132.85, 50.6))                  # R28 1 - JP2 1
ft(WRX, 0.25, (134.325, 52.6), (134.15, 50.6))                  # R28 2 - JP2 2
ft('+3V3', 0.3, (136.175, 52.6), (136.075, 56.4))               # R29 1 - R8 1

# ------------------------------------------------------------------ NWE route
U1 = cf.U1
U1PAD = {p.GetNumber(): p for p in U1.Pads()}
SCREW = (127.5, 52.1, 2.4)
CRYSTAL = cf.CRYSTAL_BOX
U1_TIPS = (118.025, 57.525, 134.975, 74.475)        # outer ends of the pad rows
OWN_FPS = {'U1', 'J4', 'R28', 'JP2', 'R29'}


def fp_pad(ref, num):
    return [p for p in B.FindFootprintByReference(ref).Pads() if p.GetNumber() == num][0]


# ------------------------------------------------------------------ helpers
def cell(x, y):
    return int(round((x - X0) / G)), int(round((y - Y0) / G))


def cxy(k):
    return X0 + (k % NX) * G, Y0 + (k // NX) * G


def mark(grid, k, owner):
    v = grid[k]
    if v == 0:
        grid[k] = owner
    elif v != owner:
        grid[k] = HARD


def stamp_rect(grid, l, t, r, b, grow, owner):
    i0, j0 = cell(l - grow, t - grow)
    i1, j1 = cell(r + grow, b + grow)
    for j in range(max(j0, 0), min(j1, NY - 1) + 1):
        y = Y0 + j * G
        dy = max(t - y, 0, y - b)
        for i in range(max(i0, 0), min(i1, NX - 1) + 1):
            x = X0 + i * G
            dx = max(l - x, 0, x - r)
            if dx * dx + dy * dy < grow * grow:
                mark(grid, j * NX + i, owner)


def stamp_seg(grid, ax, ay, bx, by, grow, owner):
    i0, j0 = cell(min(ax, bx) - grow, min(ay, by) - grow)
    i1, j1 = cell(max(ax, bx) + grow, max(ay, by) + grow)
    vx, vy = bx - ax, by - ay
    L2 = vx * vx + vy * vy
    for j in range(max(j0, 0), min(j1, NY - 1) + 1):
        y = Y0 + j * G
        for i in range(max(i0, 0), min(i1, NX - 1) + 1):
            x = X0 + i * G
            u = 0.0 if L2 == 0 else max(0.0, min(1.0, ((x - ax) * vx + (y - ay) * vy) / L2))
            dx, dy = x - (ax + u * vx), y - (ay + u * vy)
            if dx * dx + dy * dy < grow * grow:
                mark(grid, j * NX + i, owner)


CODES = {}


def netcode(n):
    if not n:
        return HARD
    return CODES.setdefault(n, len(CODES) + 1)


# ------------------------------------------------------------------ ownership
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


def delete_own():
    if not os.path.exists(OWN):
        return 0
    old = {tuple(k) for k in json.load(open(OWN))}
    gone = 0
    for it in list(B.GetTracks()):
        if tuple(item_key(it)) in old:
            B.Delete(it)
            gone += 1
    return gone


def add_track(net, layer, w, a, b):
    tr = pcbnew.PCB_TRACK(B)
    tr.SetStart(V(*a))
    tr.SetEnd(V(*b))
    tr.SetWidth(MM(w))
    tr.SetLayer(B.GetLayerID(layer))
    tr.SetNet(NETS[net])
    B.Add(tr)
    return key_track(net, layer, a, b)


def add_via(net, p):
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(V(*p))
    v.SetWidth(MM(0.6))
    v.SetDrill(MM(0.3))
    v.SetNet(NETS[net])
    B.Add(v)
    return key_via(net, p)


# ------------------------------------------------------------------ obstacles
def outline_segments():
    poly = pcbnew.SHAPE_POLY_SET()
    B.GetBoardPolygonOutlines(poly, True)
    segs = []
    for o in range(poly.OutlineCount()):
        chains = [poly.Outline(o)] + [poly.Hole(o, h) for h in range(poly.HoleCount(o))]
        for ch in chains:
            n = ch.PointCount()
            pts = [(mm(ch.CPoint(i).x), mm(ch.CPoint(i).y)) for i in range(n)]
            segs += [(pts[i], pts[(i + 1) % n]) for i in range(n)]
    return segs


def base_grids():
    g = [[0] * NC for _ in LAYERS]
    segs = outline_segments()
    # inside/outside by even-odd scanlines
    for j in range(NY):
        y = Y0 + j * G
        xs = []
        for (ax, ay), (bx, by) in segs:
            if (ay <= y) != (by <= y):
                xs.append(ax + (y - ay) * (bx - ax) / (by - ay))
        xs.sort()
        inside = [False] * NX
        for a, b in zip(xs[::2], xs[1::2]):
            for i in range(max(0, int(math.ceil((a - X0) / G))), min(NX - 1, int((b - X0) / G)) + 1):
                inside[i] = True
        for i in range(NX):
            if not inside[i]:
                for L in g:
                    L[j * NX + i] = HARD
    edge = mm(B.GetDesignSettings().m_CopperEdgeClearance) + TW / 2 + MARGIN
    for (ax, ay), (bx, by) in segs:
        if max(ax, bx) < X0 - 1 or min(ax, bx) > X1 + 1 or max(ay, by) < Y0 - 1 or min(ay, by) > Y1 + 1:
            continue
        for L in g:
            stamp_seg(L, ax, ay, bx, by, edge, HARD)
    # pads
    for f in B.GetFootprints():
        for p in f.Pads():
            attr = p.GetAttribute()
            if attr == pcbnew.PAD_ATTRIB_NPTH:
                lays, grow, own = (0, 1, 2), cf.HOLE_CLR + TW / 2 + MARGIN, HARD
            elif attr == pcbnew.PAD_ATTRIB_PTH:
                lays, grow, own = (0, 1, 2), TRK, netcode(p.GetNetname())
            elif p.IsOnLayer(LID[0]):
                lays, grow, own = (0,), TRK, netcode(p.GetNetname())
            else:
                continue
            bb = p.GetBoundingBox()
            l, t, r, b = mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()), mm(bb.GetBottom())
            if r < X0 or l > X1 or b < Y0 or t > Y1:
                continue
            for li in lays:
                stamp_rect(g[li], l, t, r, b, grow, own)
    # tracks and vias
    for t in B.GetTracks():
        own = netcode(t.GetNetname())
        if t.GetClass() == 'PCB_VIA':
            x, y = cf.pos(t)
            if X0 - 1 < x < X1 + 1 and Y0 - 1 < y < Y1 + 1:
                for L in g:
                    stamp_rect(L, x, y, x, y, mm(t.GetWidth(LID[0])) / 2 + TRK, own)
            continue
        if t.GetLayer() not in LID:
            continue
        a, b = t.GetStart(), t.GetEnd()
        stamp_seg(g[LID.index(t.GetLayer())], mm(a.x), mm(a.y), mm(b.x), mm(b.y),
                  mm(t.GetWidth()) / 2 + TRK, own)
    # zones other than the planes must not be inside the area (checked, not drawn)
    for z in B.Zones():
        if z.GetIsRuleArea() or z.GetZoneName().startswith('PLANE_'):
            continue
        bb = z.GetBoundingBox()
        if mm(bb.GetRight()) > X0 and mm(bb.GetLeft()) < X1 and mm(bb.GetBottom()) > Y0 and mm(bb.GetTop()) < Y1:
            if any(B.GetLayerID(n) in z.GetLayerSet().Seq() for n in LAYERS):
                raise SystemExit(f'zone {z.GetZoneName()} reaches the routing area: add it to the grid')
    # rule areas with no tracks (USB_IN3_KEEPOUT)
    for z in B.Zones():
        if z.GetIsRuleArea() and z.GetDoNotAllowTracks() and not z.GetZoneName().startswith('KP_'):
            bb = z.GetBoundingBox()
            for li, lid in enumerate(LID):
                if lid in z.GetLayerSet().Seq():
                    stamp_rect(g[li], mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()),
                               mm(bb.GetBottom()), TW / 2 + MARGIN, HARD)
    # crystal box: no foreign signal on any layer
    for L in g:
        stamp_rect(L, CRYSTAL[0], CRYSTAL[1], CRYSTAL[2], CRYSTAL[3], TW / 2, HARD)
    # B.Cu: other parts' courtyards, screw head
    for f in B.GetFootprints():
        r = f.GetReference()
        if r in OWN_FPS or r.startswith('SW') or f.GetLayer() != LID[0]:
            continue
        cy = f.GetCourtyard(LID[0] if False else pcbnew.B_CrtYd)
        if not cy.OutlineCount():
            continue
        bb = cy.BBox()
        stamp_rect(g[0], mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()), mm(bb.GetBottom()),
                   TW / 2, HARD)
    sx, sy, sr = SCREW
    stamp_rect(g[0], sx, sy, sx, sy, sr + TW / 2, HARD)
    return g


# ------------------------------------------------------------------ NWE router (B.Cu)
def cost_map():
    """B.Cu cost factor per cell (x10): dearer in a ring right outside U1's pad
    tips, where the other pins escape."""
    f = bytearray([16]) * NC
    l, t, r, b = U1_TIPS
    ring = 1.2
    for j in range(cell(0, t - ring)[1], cell(0, b + ring)[1] + 1):
        for i in range(cell(l - ring, 0)[0], cell(r + ring, 0)[0] + 1):
            x, y = X0 + i * G, Y0 + j * G
            if not (l <= x <= r and t <= y <= b):
                f[j * NX + i] = 40
    return f


def corridor(g):
    """B.Cu only inside U1's pad tips and above the top row (R28/JP2/R29)."""
    keep = [U1_TIPS, (124.0, 48.0, 141.5, 57.6)]
    for j in range(NY):
        y = Y0 + j * G
        for i in range(NX):
            x = X0 + i * G
            if not any(l <= x <= r and t <= y <= b for l, t, r, b in keep):
                g[j * NX + i] = HARD


DIRS = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]
TURN = (0.0, 0.4, 2.0)          # 0, 45, 90 degrees (in cells); sharper is not allowed


def route(g, fac, own, starts, goals, gxy):
    """A* over (cell, dir) on one layer. starts: cells; goals: set of cells.
    Returns the path as a list of cells, or None."""
    gi, gj = cell(*gxy)
    INF = 1e18
    dist, prev, pq = {}, {}, []

    def ok(k):
        return g[k] == 0 or g[k] == own

    def h(k):
        di, dj = abs(k % NX - gi), abs(k // NX - gj)
        return max(di, dj) + 0.4142 * min(di, dj)

    for k in starts:
        s = k * 9 + 8
        dist[s] = 0.0
        heapq.heappush(pq, (h(k), 0.0, s))
    while pq:
        _, d, s = heapq.heappop(pq)
        if d > dist.get(s, INF):
            continue
        k, dr = divmod(s, 9)
        if k in goals:
            path = [s]
            while path[-1] in prev:
                path.append(prev[path[-1]])
            return [p // 9 for p in path[::-1]]
        i, j = k % NX, k // NX
        for nd, (di, dj) in enumerate(DIRS):
            if dr != 8:
                t = abs(nd - dr)
                t = min(t, 8 - t)
                if t > 2:
                    continue
                tc = TURN[t]
            else:
                tc = 0.0
            ni, nj = i + di, j + dj
            if not (0 <= ni < NX and 0 <= nj < NY):
                continue
            nk = nj * NX + ni
            if not ok(nk):
                continue
            if di and dj and not (ok(j * NX + ni) and ok(nj * NX + i)):
                continue
            nd_ = d + (1.4142 if di and dj else 1.0) * fac[nk] / 10.0 + tc
            ns = nk * 9 + nd
            if nd_ < dist.get(ns, INF):
                dist[ns] = nd_
                prev[ns] = s
                heapq.heappush(pq, (nd_ + h(nk), nd_, ns))
    return None


def path_to_points(path, start_xy):
    """Cells -> polyline with collinear runs merged, starting at start_xy."""
    pts = []
    for p in (cxy(k) for k in path):
        if len(pts) >= 2:
            a, b = pts[-2], pts[-1]
            if abs((b[0] - a[0]) * (p[1] - b[1]) - (b[1] - a[1]) * (p[0] - b[0])) < 1e-9:
                pts[-1] = p
                continue
        pts.append(p)
    return [start_xy] + pts


def pad_cells(pad):
    bb = pad.GetBoundingBox()
    l, t, r, b = mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()), mm(bb.GetBottom())
    cells = []
    for j in range(cell(0, t + 0.05)[1], cell(0, b - 0.05)[1] + 1):
        for i in range(cell(l + 0.05, 0)[0], cell(r - 0.05, 0)[0] + 1):
            x, y = X0 + i * G, Y0 + j * G
            if l + 0.04 <= x <= r - 0.04 and t + 0.04 <= y <= b - 0.04:
                cells.append(j * NX + i)
    return cells


def main():
    gone = delete_own()
    own_keys = []
    for net, layer, w, pts in FIXED_T:
        for a, b in zip(pts, pts[1:]):
            own_keys.append(add_track(net, layer, w, a, b))
    for net, p in FIXED_V:
        own_keys.append(add_via(net, p))
    print(f'removed {gone} old items; fixed J4/R28/R29 copper: {len(FIXED_T)} runs, {len(FIXED_V)} vias',
          flush=True)

    # NWE on B.Cu, under the screw head's edge.
    cf.STEP, cf.AREA = G, (X0, Y0, X1, Y1)
    g = base_grids()[0]
    corridor(g)
    nwe_pin = U1PAD['86']
    path = route(g, cost_map(), netcode(NWE), pad_cells(nwe_pin),
                 set(pad_cells(fp_pad('R28', '1'))), (132.675, 52.6))
    if path is None:
        raise SystemExit('NWE: no B.Cu path to R28')
    pts = path_to_points(path, cf.pos(nwe_pin))
    for a, b in zip(pts, pts[1:]):
        own_keys.append(add_track(NWE, 'B.Cu', 0.25, a, b))
    print(f'  NWE: {sum(math.dist(a, b) for a, b in zip(pts, pts[1:])):.1f} mm B.Cu', flush=True)

    B.Save(OUT)
    json.dump(own_keys, open(OWN, 'w'), indent=0)
    print(f'saved {OUT}: {len(own_keys)} items (J4 end, R28/JP2/R29 links, NWE)')


if __name__ == '__main__':
    main()
