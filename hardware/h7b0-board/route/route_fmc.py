#!/usr/bin/env python3
"""Stage 5: FMC display bus U1 -> J4 (16 data + CSX, D/CX, WRX, RDX, RESX, TE), re-runnable.

Run with KiCad's Python from hardware/h7b0-board, with the board closed in KiCad:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/route_fmc.py [--out=board.kicad_pcb]
then refill zones and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

Ownership: like route_mcu_core.py, every track and via this script draws is
listed in route/route_fmc.own.json and a re-run deletes exactly those first.
Deterministic: a re-run on an unchanged board redraws the same copper.

STATUS (2026-11-30): by default the script draws part 1 and NWE only; that is
what is on the board. Part 2 (--route-u1) is EXPERIMENTAL and does not work
yet: see ROUTING_PLAN.md "Stage 5" for what it gets wrong. Run it only with
--out=<scratch copy>; --debug-reserve also draws the other pins' reserved
fan-outs, --first-order tries one routing order per layer group.

1. J4 end, fixed geometry (committed). J4's pads (B.Cu, 0.5 mm pitch) only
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

2. U1 end (--route-u1, experimental). Phase 1: a joint B.Cu fan-out of every
   U1 pin that still needs a via (check_fanout_route's router), FMC pins
   limited to vias an inner-layer run can leave from (fmc_site_ok); the other
   pins' fan-outs are kept only as reservations. Phase 2: a 3-layer grid router
   (B.Cu, In2, In3; 0.1 mm grid, eight directions, turn and via costs) connects
   each fan-out via to its strip via, DB4-DB15 on In2, the rest on In3, one net
   at a time, each group tried in both strip orders. Vias only on sites route/check_fanout.py's mask allows
   (keypad no-via areas, key openings, courtyards, holes, crystal box), never
   closer than 0.75 mm to another via. Rules it keeps (ROUTING_PLAN stages 1-4):
     * default class 0.2 / 0.15 mm; WRX keeps 0.6 mm to every other new track
       on its layer and stays off tracks on the facing inner layer
       (IC_GUIDE sec. 8: a double edge on WRX writes an extra pixel);
     * nothing crosses the crystal box (any layer), In3 stays out of
       USB_IN3_KEEPOUT, B.Cu stays out of other parts' courtyards and the
       top-left screw head (r 2.4 mm at 127.5, 52.1);
     * In2 and In3 tracks cross rather than run on top of each other (soft
       cost), B.Cu costs more than the inner layers (the parts need it), and
       B.Cu right outside U1's pad tips costs more again (other pins escape
       there).
   WRX: R28 pad 2 (+ JP2 pad 2) -> strip. CSX: pin 88 -> strip, then R29
   pad 2 joins the nearest CSX copper.

BL_EN (pin 59) is left to stage 8, as is every non-FMC pin; afterwards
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
VIA_R = 0.3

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
STRIP = {}                           # net -> via (x, y)
for k in range(32):
    pad = J4PAD[str(14 + k)]
    net = pad.GetNetname()
    px, py = cf.pos(pad)
    vx = round(VX0 + 0.6 * k, 3)
    vy = ROW1 if k % 2 == 0 else ROW2
    s = vx - px
    ft(net, 0.2, (px, py), (px, YB), (vx, YB + s * math.sqrt(3)), (vx, vy))
    fv(net, vx, vy)
    if net not in ('GND', '+3V3'):
        STRIP[net] = (vx, vy)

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
NWE, WRX, CSX = '/MCU/FMC_NWE', 'WRX', 'CSX'
ft(NWE, 0.25, (132.675, 52.6), (132.85, 50.6))                  # R28 1 - JP2 1
ft(WRX, 0.25, (134.325, 52.6), (134.15, 50.6))                  # R28 2 - JP2 2
ft('+3V3', 0.3, (136.175, 52.6), (136.075, 56.4))               # R29 1 - R8 1

# ------------------------------------------------------------------ nets to route
U1 = cf.U1
U1PAD = {p.GetNumber(): p for p in U1.Pads()}
SCREW = (127.5, 52.1, 2.4)
CRYSTAL = cf.CRYSTAL_BOX
U1_TIPS = (118.025, 57.525, 134.975, 74.475)        # outer ends of the pad rows
U1_IN = (119.625, 59.125, 133.375, 72.875)          # inner ends
OWN_FPS = {'U1', 'J4', 'R28', 'JP2', 'R29'}

DATA = ['DB%d' % i for i in range(16)] + ['RDX', 'TE', 'DCX', 'RESX']


def fp_pad(ref, num):
    return [p for p in B.FindFootprintByReference(ref).Pads() if p.GetNumber() == num][0]


def u1_pin_of(net):
    return [p for p in U1.Pads() if p.GetNetname() == net][0]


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


def stamp_flag(arr, ax, ay, bx, by, grow):
    """Boolean stamp (soft-cost arrays)."""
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
                arr[j * NX + i] = 1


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


# ------------------------------------------------------------------ costs
def cost_maps():
    """Per-layer cost factor per cell (x10, ints)."""
    f = [bytearray([10]) * NC, bytearray([10]) * NC, bytearray([10]) * NC]
    for k in range(NC):
        f[0][k] = 16
    l, t, r, b = U1_TIPS
    ring = 1.2
    for j in range(cell(0, t - ring)[1], cell(0, b + ring)[1] + 1):
        for i in range(cell(l - ring, 0)[0], cell(r + ring, 0)[0] + 1):
            x, y = X0 + i * G, Y0 + j * G
            if not (l <= x <= r and t <= y <= b):
                f[0][j * NX + i] = 40
    l, t, r, b = U1_IN
    for j in range(cell(0, t)[1], cell(0, b)[1] + 1):
        for i in range(cell(l, 0)[0], cell(r, 0)[0] + 1):
            f[1][j * NX + i] = 15
            f[2][j * NX + i] = 15
    # Inner layers above U1's top row: only the R28/R29 links come from there.
    for j in range(0, cell(0, 59.0)[1]):
        for i in range(NX):
            f[1][j * NX + i] = 40
            f[2][j * NX + i] = 40
    return f


def corridor(g):
    """Inner-layer areas the bus must not use: the left pad column and
    everything west of it (stage 4's debug lanes, the USB In2 stretch) and
    the debug-lane corridor south-west of U1 (ROUTING_PLAN stage 4 rules)."""
    for li in (1, 2):
        stamp_rect(g[li], X0, Y0, 119.7, Y1, 1e-3, HARD)
        stamp_rect(g[li], X0, 72.9, 121.6, Y1, 1e-3, HARD)
    # B.Cu only for the inward fan-out (inside U1's pad tips) and the
    # R28/JP2/R29 links above the top row; every other run is inner-layer.
    keep = [(U1_TIPS[0], U1_TIPS[1], U1_TIPS[2], U1_TIPS[3]), (124.0, 48.0, 141.5, 57.6)]
    for j in range(NY):
        y = Y0 + j * G
        for i in range(NX):
            x = X0 + i * G
            if not any(l <= x <= r and t <= y <= b for l, t, r, b in keep):
                g[0][j * NX + i] = HARD


DIRS = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]
TURN = (0.0, 0.4, 2.0)          # 0, 45, 90 degrees (in cells); sharper is not allowed
VIA_COST = 30.0                 # cells (3 mm)
SOFT = 4.0                      # extra factor on a cell facing a track on the other inner layer


class Router:
    def __init__(self, grids, sites, fac):
        self.g = grids
        self.sites = sites                  # bytearray: legal via centre
        self.vb = [0] * NC                  # new-copper via block (owner / HARD)
        self.soft = [bytearray(NC), bytearray(NC), bytearray(NC)]
        self.fac = fac

    def ok(self, li, k, own):
        v = self.g[li][k]
        return v == 0 or v == own

    def via_ok(self, k, own):
        if not self.sites[k]:
            return False
        v = self.vb[k]
        if not (v == 0 or v == own):
            return False
        return all(self.ok(li, k, own) for li in range(3))

    def route(self, own, starts, goals, gxy, layers=(0, 1, 2), limit=1500000):
        """A* over (layer, cell, dir). starts: list of (li, k); goals: set of (li, k)."""
        gx, gy = gxy
        gi, gj = cell(gx, gy)
        INF = 1e18
        dist = {}
        prev = {}
        pq = []

        def h(k):
            di, dj = abs(k % NX - gi), abs(k // NX - gj)
            return max(di, dj) + 0.4142 * min(di, dj)

        goals = {(li, k) for li, k in goals if li in layers}
        for li, k in starts:
            s = (li * NC + k) * 9 + 8
            dist[s] = 0.0
            heapq.heappush(pq, (h(k), 0.0, s))
        n = 0
        while pq:
            f_, d, s = heapq.heappop(pq)
            if d > dist.get(s, INF):
                continue
            n += 1
            if n > limit:
                return None
            lk, dr = divmod(s, 9)
            li, k = divmod(lk, NC)
            if (li, k) in goals:
                path = [s]
                while path[-1] in prev:
                    path.append(prev[path[-1]])
                return [(divmod(p // 9, NC)) for p in path[::-1]]
            i, j = k % NX, k // NX
            fac = self.fac[li]
            soft = self.soft[li]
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
                if not self.ok(li, nk, own):
                    continue
                if di and dj and not (self.ok(li, j * NX + ni, own) and self.ok(li, nj * NX + i, own)):
                    continue
                step = (1.4142 if di and dj else 1.0) * fac[nk] / 10.0
                if soft[nk]:
                    step *= SOFT
                ns = ((li * NC + nk) * 9) + nd
                nd_ = d + step + tc
                if nd_ < dist.get(ns, INF):
                    dist[ns] = nd_
                    prev[ns] = s
                    heapq.heappush(pq, (nd_ + h(nk), nd_, ns))
            if len(layers) > 1 and self.via_ok(k, own):
                for l2 in layers:
                    if l2 == li:
                        continue
                    ns = ((l2 * NC + k) * 9) + 8
                    nd_ = d + VIA_COST
                    if nd_ < dist.get(ns, INF):
                        dist[ns] = nd_
                        prev[ns] = s
                        heapq.heappush(pq, (nd_ + h(k), nd_, ns))
        return None

    def commit(self, own, segs, vias, wide=False):
        """segs: [(li, (x, y), (x, y))]; vias: [(x, y)]"""
        grow = TW + CLR + MARGIN + (0.45 if wide else 0.0)
        for li, a, b in segs:
            stamp_seg(self.g[li], a[0], a[1], b[0], b[1], grow, own)
            stamp_seg(self.vb, a[0], a[1], b[0], b[1], VIA_R + CLR + TW / 2 + MARGIN, own)
            if li in (1, 2):
                stamp_flag(self.soft[3 - li], a[0], a[1], b[0], b[1], 0.7 if wide else 0.3)
        for x, y in vias:
            for L in self.g:
                stamp_rect(L, x, y, x, y, VIA_R + CLR + TW / 2 + MARGIN, own)
            stamp_rect(self.vb, x, y, x, y, 0.75 + MARGIN, HARD)


def path_to_copper(path, start_xy):
    """Cells -> segments per layer (collinear runs merged) and via points."""
    segs, vias = [], []
    run_l, run = None, []
    for li, k in path:
        xy = cxy(k)
        if run_l is None:
            run_l, run = li, [xy]
        elif li != run_l:
            vias.append(xy)
            segs.append((run_l, run))
            run_l, run = li, [xy]
        else:
            run.append(xy)
    segs.append((run_l, run))
    out = []
    for li, pts in segs:
        if len(pts) < 2:
            continue
        simple = [pts[0]]
        for p in pts[1:]:
            if len(simple) >= 2:
                a, b = simple[-2], simple[-1]
                if abs((b[0] - a[0]) * (p[1] - b[1]) - (b[1] - a[1]) * (p[0] - b[0])) < 1e-9:
                    simple[-1] = p
                    continue
            simple.append(p)
        out.append((li, simple))
    if start_xy is not None and out and out[0][0] == path[0][0]:
        out[0] = (out[0][0], [start_xy] + out[0][1])
    return out, vias


def pad_cells(pad, li=0):
    bb = pad.GetBoundingBox()
    l, t, r, b = mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()), mm(bb.GetBottom())
    cells = []
    for j in range(cell(0, t + 0.05)[1], cell(0, b - 0.05)[1] + 1):
        for i in range(cell(l + 0.05, 0)[0], cell(r - 0.05, 0)[0] + 1):
            x, y = X0 + i * G, Y0 + j * G
            if l + 0.04 <= x <= r - 0.04 and t + 0.04 <= y <= b - 0.04:
                cells.append((li, j * NX + i))
    return cells


# ------------------------------------------------------------------ fan-out (phase 1)
FMC_NETS = set(DATA) | {CSX}
FAN_PITCH = 0.8          # via-to-via in the fan-out (0.75 is the rule)
FAN_ROUNDS = 40


def fmc_site_ok(x, y):
    """Fan-out vias an FMC run can leave on In2/In3: not west of the left pad
    column (debug lanes, USB In2), not above the top row, not in the debug
    corridor south-west of U1."""
    return not (x < 119.7 or y < 57.6 or (x < 121.6 and y > 72.9))


EXIT_SOUTH = (123.4, 74.5, 131.0, 79.5)   # In2 group's way out under the bottom row: no other pin's via


def other_site_ok(x, y):
    l, t, r, b = EXIT_SOUTH
    return not (l <= x <= r and t <= y <= b)


def fan_out():
    """Joint B.Cu fan-out of every U1 pin that still needs a via (check_fanout_route's
    router; FMC pins limited by fmc_site_ok). Returns {pin: (net, pts, via)}."""
    import random
    import check_fanout_route as fr
    fr.VIA_PITCH = FAN_PITCH
    codes = {}

    def nc(n):
        return codes.setdefault(n, len(codes) + 1)

    need = [p for p, k, _ in cf.classify() if k in ('via', 'power') and p.GetNumber() != '86']
    grid0 = fr.base_grid(nc)
    free = cf.build_free()
    sites = [(round(fr.X0 + i * cf.STEP, 2), round(fr.Y0 + j * cf.STEP, 2)) for (i, j) in free]
    sites = [(x, y) for (x, y) in sites
             if abs(round((x - fr.X0) / 0.2) * 0.2 - (x - fr.X0)) < 1e-6
             and abs(round((y - fr.Y0) / 0.2) * 0.2 - (y - fr.Y0)) < 1e-6]
    boxes = [(mm(b.GetLeft()), mm(b.GetTop()), mm(b.GetRight()), mm(b.GetBottom()))
             for b in (p.GetBoundingBox() for p in cf.U1.Pads())]

    def ring_pen(x, y):
        d = min(math.hypot(max(l - x, 0, x - r), max(t - y, 0, y - b)) for l, t, r, b in boxes)
        return fr.RING_PEN * (fr.RING - d) / fr.RING if d < fr.RING else 0.0

    sites = [(fr.cell(x, y)[1] * fr.NX + fr.cell(x, y)[0], x, y, ring_pen(x, y)) for x, y in sites]

    def run(order):
        grid = list(grid0)
        vb = [0] * (fr.NX * fr.NY)
        routed, failed = {}, []
        for pad in order:
            own = nc(pad.GetNetname())
            fmc = pad.GetNetname() in FMC_NETS
            bb = pad.GetBoundingBox()
            l, t, r, b = mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()), mm(bb.GetBottom())
            cx, cy = cf.pos(pad)
            horiz = (r - l) > (b - t)
            starts = []
            for j in range(fr.cell(0, t)[1], fr.cell(0, b)[1] + 1):
                for i in range(fr.cell(l, 0)[0], fr.cell(r, 0)[0] + 1):
                    x, y = fr.X0 + i * fr.G, fr.Y0 + j * fr.G
                    if (abs(y - cy) if horiz else abs(x - cx)) < fr.G / 2:
                        starts.append(j * fr.NX + i)
            goals = {kk: pen for kk, x, y, pen in sites
                     if grid[kk] in (0, own) and vb[kk] in (0, own)
                     and (fmc_site_ok(x, y) if fmc else other_site_ok(x, y))}
            path, length = fr.route_one(grid, own, starts, goals, 12.0)
            if path is None:
                failed.append(pad)
                continue
            end = path[-1]
            vx, vy = fr.X0 + (end % fr.NX) * fr.G, fr.Y0 + (end // fr.NX) * fr.G
            pts = [(fr.X0 + (k % fr.NX) * fr.G, fr.Y0 + (k // fr.NX) * fr.G) for k in path]
            for (x, y) in pts:
                fr.stamp_rect(grid, x, y, x, y, fr.TW + fr.CLR, own)
            for (x, y) in pts[::2]:
                fr.stamp_rect(vb, x, y, x, y, 0.3 + fr.CLR + fr.TW / 2, own)
            fr.stamp_rect(grid, vx, vy, vx, vy, 0.3 + fr.CLR + fr.TW / 2, own)
            fr.stamp_rect(vb, vx, vy, vx, vy, FAN_PITCH, HARD)
            routed[pad.GetNumber()] = (pad.GetNetname(), pts, (round(vx, 3), round(vy, 3)))
        return routed, failed

    alone = {}
    for pad in need:
        r, _ = run([pad])
        alone[pad.GetNumber()] = len(r[pad.GetNumber()][1]) if r else 999
    order = sorted(need, key=lambda p: -alone[p.GetNumber()])
    rng = random.Random(1)
    best = None
    for rnd in range(FAN_ROUNDS):
        routed, failed = run(order)
        fmc_fail = [p for p in failed if p.GetNetname() in FMC_NETS]
        score = (len(fmc_fail), len(failed))
        if best is None or score < best[0]:
            best = (score, routed, failed)
        print(f'  fan-out round {rnd + 1}: {len(routed)}/{len(need)}'
              + (', failed ' + ', '.join(f'{p.GetNumber()} {p.GetNetname().split("/")[-1]}' for p in failed)
                 if failed else ''), flush=True)
        if not failed:
            break
        fn = {p.GetNumber() for p in failed}
        rest = [p for p in order if p.GetNumber() not in fn]
        if rnd % 2:
            for i in range(0, len(rest) - 1, 2):
                if rng.random() < 0.5:
                    rest[i], rest[i + 1] = rest[i + 1], rest[i]
        order = failed + rest
    return best[1], best[2]


def simplify(pts):
    out = [pts[0]]
    for p in pts[1:]:
        if len(out) >= 2:
            a, b = out[-2], out[-1]
            if abs((b[0] - a[0]) * (p[1] - b[1]) - (b[1] - a[1]) * (p[0] - b[0])) < 1e-9:
                out[-1] = p
                continue
        out.append(p)
    return out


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

    # Phase 0: NWE on B.Cu (under the screw head's edge), before the fan-out sees the top row.
    AREA0, STEP0 = cf.AREA, cf.STEP
    print('grids for NWE ...', flush=True)
    cf.STEP, cf.AREA = G, (X0, Y0, X1, Y1)
    grids = base_grids()
    corridor(grids)
    R = Router(grids, bytearray(NC), cost_maps())
    nwe_pin = U1PAD['86']
    path = R.route(netcode(NWE), pad_cells(nwe_pin), set(pad_cells(fp_pad('R28', '1'))),
                   (132.675, 52.6), (0,))
    if path is None:
        raise SystemExit('NWE: no B.Cu path to R28')
    segs, _ = path_to_copper(path, cf.pos(nwe_pin))
    for li, pts in segs:
        for a, b in zip(pts, pts[1:]):
            own_keys.append(add_track(NWE, LAYERS[li], 0.25, a, b))
    print(f'  NWE: {sum(math.dist(a, b) for _, pts in segs for a, b in zip(pts, pts[1:])):.1f} mm B.Cu',
          flush=True)

    if '--route-u1' not in _argv:
        B.Save(OUT)
        json.dump(own_keys, open(OWN, 'w'), indent=0)
        print(f'saved {OUT}: {len(own_keys)} items (J4 end, R28/JP2/R29 links, NWE; U1 side not routed)')
        return

    # Phase 1: joint fan-out; keep the FMC (and BL_EN) stubs, reserve the rest.
    print('fan-out ...', flush=True)
    cf.STEP, cf.AREA = STEP0, AREA0
    routed, fan_failed = fan_out()
    start_via, reserve = {}, []
    for num, (net, pts, v) in routed.items():
        if net in FMC_NETS:
            pts = simplify([cf.pos(U1PAD[num])] + pts[1:])
            for a, b in zip(pts, pts[1:]):
                own_keys.append(add_track(net, 'B.Cu', TW, a, b))
            own_keys.append(add_via(net, v))
            start_via[net] = v
        else:
            reserve.append((net, simplify(pts), v))
    print(f'  kept {len(start_via)} FMC fan-outs; {len(reserve)} other pins reserved; '
          f'failed: {[p.GetNumber() + " " + p.GetNetname() for p in fan_failed] or "none"}', flush=True)

    # Phase 2: inner-layer runs from the fan-out vias to the J4 strip.
    print('via sites + grids ...', flush=True)
    cf.STEP, cf.AREA = G, (X0, Y0, X1, Y1)
    free = cf.build_free()
    sites = bytearray(NC)
    for (i, j) in free:
        if 0 <= i < NX and 0 <= j < NY:
            sites[j * NX + i] = 1
    grids = base_grids()
    corridor(grids)
    for net, pts, (vx, vy) in reserve:       # the other pins' future stubs and vias
        own = netcode(net)
        for a, b in zip(pts, pts[1:]):
            stamp_seg(grids[0], a[0], a[1], b[0], b[1], TRK + TW / 2, own)
        for L in grids:
            stamp_rect(L, vx, vy, vx, vy, VIA_R + TRK, own)
    R = Router(grids, sites, cost_maps())
    for net, pts, (vx, vy) in reserve:
        stamp_rect(R.vb, vx, vy, vx, vy, 0.75 + MARGIN, HARD)

    def strip_goal(net):
        gk = cell(*STRIP[net])[1] * NX + cell(*STRIP[net])[0]
        return {(li, gk) for li in range(3)}

    def job(net, li):
        if net == WRX:
            return ('WRX', WRX, pad_cells(fp_pad('R28', '2')), strip_goal(WRX), STRIP[WRX],
                    cf.pos(fp_pad('R28', '2')), True, (0, li))
        k = cell(*start_via[net])[1] * NX + cell(*start_via[net])[0]
        return (net, net, [(li, k)], strip_goal(net), STRIP[net], None, False, (li,))

    def snapshot():
        return ([list(L) for L in R.g], list(R.vb), [bytearray(a) for a in R.soft])

    def restore(st):
        R.g, R.vb, R.soft = [list(L) for L in st[0]], list(st[1]), [bytearray(a) for a in st[2]]

    def run_group(nets, li):
        out, bad = [], []
        for net in nets:
            if net != WRX and net not in start_via:
                continue
            name, net, starts, goals, gxy, sxy, wide, layers = job(net, li)
            own = netcode(net)
            path = R.route(own, starts, goals, gxy, layers)
            if path is None:
                bad.append(name)
                continue
            segs, vias = path_to_copper(path, sxy)
            R.commit(own, [(l2, a, b) for l2, pts in segs for a, b in zip(pts, pts[1:])], vias, wide)
            out.append((net, segs, vias))
        return out, bad

    # In2: the bottom/left data group; In3: DB3-DB0, WRX and the control lines.
    # Each group is tried in strip order from both ends; the order with fewer
    # failures wins (ties: shorter total length).
    groups = [(['DB%d' % i for i in range(4, 16)], 1),
              (['RESX', 'TE', CSX, 'DCX', WRX, 'RDX', 'DB0', 'DB1', 'DB2', 'DB3'], 2)]
    copper = []
    failed = [p.GetNetname() for p in fan_failed if p.GetNetname() in FMC_NETS]
    for nets, li in groups:
        st = snapshot()
        best = None
        for order in ((nets,) if '--first-order' in _argv else (nets, nets[::-1])):
            restore(st)
            out, bad = run_group(order, li)
            L = sum(math.dist(a, b) for _, segs, _ in out for _, pts in segs for a, b in zip(pts, pts[1:]))
            print(f'  {LAYERS[li]} order {order[0]}..{order[-1]}: {len(out)} routed, failed {bad or "none"}, '
                  f'{L:.0f} mm', flush=True)
            if best is None or (len(bad), L) < (len(best[1]), best[2]):
                best = (out, bad, L, snapshot())
        restore(best[3])
        copper += best[0]
        failed += best[1]
        for net, segs, vias in best[0]:
            L = sum(math.dist(a, b) for _, pts in segs for a, b in zip(pts, pts[1:]))
            print(f'    {net}: {L:.1f} mm' + (f', {len(vias)} extra vias' if vias else ''), flush=True)
    # R29 pad 2 joins the nearest CSX copper (B.Cu fan-out stub, its via, or the run).
    if CSX in start_via:
        own = netcode(CSX)
        cs = set()
        for net, segs, vias in copper:
            if net != CSX:
                continue
            for li, pts in segs:
                for a, b in zip(pts, pts[1:]):
                    n = max(1, int(math.dist(a, b) / G))
                    for t in range(n + 1):
                        i, j = cell(a[0] + (b[0] - a[0]) * t / n, a[1] + (b[1] - a[1]) * t / n)
                        cs.add((li, j * NX + i))
        k = cell(*start_via[CSX])[1] * NX + cell(*start_via[CSX])[0]
        cs |= {(li, k) for li in range(3)} | set(pad_cells(U1PAD['88']))
        p29 = fp_pad('R29', '2')
        path = R.route(own, pad_cells(p29), cs, start_via[CSX])
        if path is None:
            failed.append('CSX-R29')
            print('  CSX-R29: FAILED', flush=True)
        else:
            segs2, vias2 = path_to_copper(path, cf.pos(p29))
            R.commit(own, [(li, a, b) for li, pts in segs2 for a, b in zip(pts, pts[1:])], vias2)
            print(f'  CSX-R29: {sum(math.dist(a, b) for _, pts in segs2 for a, b in zip(pts, pts[1:])):.1f} mm, '
                  f'{len(vias2)} vias', flush=True)
            copper.append((CSX, segs2, vias2))

    for net, segs, vias in copper:
        for li, pts in segs:
            for a, b in zip(pts, pts[1:]):
                own_keys.append(add_track(net, LAYERS[li], TW, a, b))
        for p in vias:
            own_keys.append(add_via(net, p))
    if '--debug-reserve' in _argv:     # draw the other pins' reserved fan-outs (never on the real board)
        for net, pts, v in reserve:
            for a, b in zip(pts, pts[1:]):
                add_track(net, 'B.Cu', TW, a, b)
            add_via(net, v)
    B.Save(OUT)
    json.dump(own_keys, open(OWN, 'w'), indent=0)
    print(f'saved {OUT}: {len(own_keys)} items; failed: {failed or "none"}')


if __name__ == '__main__':
    main()
