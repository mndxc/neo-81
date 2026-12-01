#!/usr/bin/env python3
"""U1 escape-routing check on B.Cu: can every pin reach its own legal via? Read-only.

Run with KiCad's Python (the board is loaded, never saved):
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/check_fanout_route.py [--svg out.svg] [--pitch=1.1]
Takes check_fanout.py's what-if options too (--drop-pins=, --drop-fp=, --real-keys).
--dump=out.json writes the best round's fan-out: {pin: {net, pts, via}}
(route_fmc_fr.py uses it to reserve the other pins' escapes).

check_fanout.py only counts via sites. This goes one step further: a small
sequential grid router (0.05 mm grid, 8 directions) draws a 0.2 mm B.Cu track
from every U1 pin that needs a via (signal or power, as classed there) to a
via of its own, keeping the Default class clearance (0.15 mm) to all copper
already on the board and to every track and via it has drawn before. Via
centres come from check_fanout's mask (keypad no-via areas, key openings,
edge, holes, courtyards, crystal box) and must also clear the new copper
(0.75 mm via to via, 0.55 mm via centre to a foreign track centre).
Pins are routed hardest first (longest way to a via on the empty board);
pins that fail are moved to the front and the whole set is routed again,
up to ROUNDS times (every other round with a small seeded shuffle); the best
round is reported.

What it proves: a B.Cu fan-out exists for every pin with these rules. It does
not choose good via positions for the inner-layer routing that follows (a via
may land on the "wrong" side of U1 for its destination), and it ignores the
local B.Cu hookups (decoupling caps to their pins, VDDA, CC sense), which
already have their parts in place. The router's copper is never saved.
"""
import heapq
import json
import math
import random
import sys

sys.argv = sys.argv[:1] + [a for a in sys.argv[1:]]
import check_fanout as cf  # noqa: E402  (loads the board)
import pcbnew  # noqa: E402

G = 0.05                     # router grid, mm
TW = 0.2                     # track width
CLR = cf.CLR                 # 0.15
EDGE = cf.mm(cf.B.GetDesignSettings().m_CopperEdgeClearance)
ROUNDS = 12
VIA_PITCH = float(next((a.split("=")[1] for a in sys.argv if a.startswith("--pitch=")), 1.1))  # one track between vias
RING = 1.3                   # mm from a U1 pad: via site gets extra cost
RING_PEN = 60                # extra cost at the pad edge, in grid cells (3 mm)
X0, Y0, X1, Y1 = cf.AREA
NX, NY = int(round((X1 - X0) / G)) + 1, int(round((Y1 - Y0) / G)) + 1
HARD = -1


def cell(x, y):
    return int(round((x - X0) / G)), int(round((y - Y0) / G))


def stamp_rect(grid, l, t, r, b, grow, owner):
    """Mark cells whose centre is within `grow` of the rectangle."""
    i0, j0 = cell(l - grow, t - grow)
    i1, j1 = cell(r + grow, b + grow)
    for j in range(max(j0, 0), min(j1, NY - 1) + 1):
        y = Y0 + j * G
        dy = max(t - y, 0, y - b)
        for i in range(max(i0, 0), min(i1, NX - 1) + 1):
            x = X0 + i * G
            dx = max(l - x, 0, x - r)
            if dx * dx + dy * dy < grow * grow:
                k = j * NX + i
                v = grid[k]
                if v == 0:
                    grid[k] = owner
                elif v != owner:
                    grid[k] = HARD


def stamp_seg(grid, ax, ay, bx, by, grow, owner):
    l, r = min(ax, bx), max(ax, bx)
    t, b = min(ay, by), max(ay, by)
    i0, j0 = cell(l - grow, t - grow)
    i1, j1 = cell(r + grow, b + grow)
    vx, vy = bx - ax, by - ay
    L2 = vx * vx + vy * vy
    for j in range(max(j0, 0), min(j1, NY - 1) + 1):
        y = Y0 + j * G
        for i in range(max(i0, 0), min(i1, NX - 1) + 1):
            x = X0 + i * G
            u = 0.0 if L2 == 0 else max(0.0, min(1.0, ((x - ax) * vx + (y - ay) * vy) / L2))
            dx, dy = x - (ax + u * vx), y - (ay + u * vy)
            if dx * dx + dy * dy < grow * grow:
                k = j * NX + i
                v = grid[k]
                if v == 0:
                    grid[k] = owner
                elif v != owner:
                    grid[k] = HARD


def base_grid(netcode):
    """Track-centre obstacle grid for B.Cu. 0 free, HARD blocked for all,
    n > 0 blocked for every net except the one with code n - 1."""
    grid = [0] * (NX * NY)
    half = TW / 2
    bcu = cf.B.GetLayerID('B.Cu')
    edge = pcbnew.SHAPE_POLY_SET()
    cf.B.GetBoardPolygonOutlines(edge, True)
    edge.Deflate(cf.MM(EDGE + half), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, cf.ERR)
    for j in range(NY):
        for i in range(NX):
            if not edge.Contains(cf.V(X0 + i * G, Y0 + j * G)):
                grid[j * NX + i] = HARD
    for f in cf.B.GetFootprints():
        if f.GetReference() in cf.DROP_FPS:
            continue
        for p in f.Pads():
            npth = p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH
            if not (npth or p.IsOnLayer(bcu)):
                continue
            bb = p.GetBoundingBox()
            grow = (cf.HOLE_CLR if npth else CLR) + half
            own = HARD if npth else netcode(p.GetNetname())
            stamp_rect(grid, cf.mm(bb.GetLeft()), cf.mm(bb.GetTop()),
                       cf.mm(bb.GetRight()), cf.mm(bb.GetBottom()), grow, own)
    for t in cf.B.GetTracks():
        own = netcode(t.GetNetname())
        if t.GetClass() == 'PCB_VIA':
            x, y = cf.pos(t)
            r = cf.mm(t.GetWidth(bcu)) / 2 if hasattr(t, 'GetWidth') else 0.3
            stamp_rect(grid, x, y, x, y, r + CLR + half, own)
        elif t.GetLayer() == bcu:
            a, b = t.GetStart(), t.GetEnd()
            stamp_seg(grid, cf.mm(a.x), cf.mm(a.y), cf.mm(b.x), cf.mm(b.y),
                      cf.mm(t.GetWidth()) / 2 + CLR + half, own)
    # Crystal area: no other B.Cu signal crosses it (IC_GUIDE §1). Its own
    # copper is already in the grid; close the rest of the box to everyone.
    bx0, by0, bx1, by1 = cf.CRYSTAL_BOX
    for j in range(cell(0, by0)[1], cell(0, by1)[1] + 1):
        for i in range(cell(bx0, 0)[0], cell(bx1, 0)[0] + 1):
            grid[j * NX + i] = HARD
    return grid


DIRS = [(1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0),
        (1, 1, math.sqrt(2)), (1, -1, math.sqrt(2)), (-1, 1, math.sqrt(2)), (-1, -1, math.sqrt(2))]


def route_one(grid, own, starts, goals, limit):
    """Dijkstra from the pad's cells; goals maps cell -> extra cost (cells).
    Returns the path to the goal with the least length + extra cost."""
    ok = lambda k: grid[k] == 0 or grid[k] == own
    dist = {}
    prev = {}
    pq = []
    for k in starts:
        dist[k] = 0.0
        pq.append((0.0, k))
    heapq.heapify(pq)
    best, best_k = 1e18, None
    while pq:
        d, k = heapq.heappop(pq)
        if d > dist.get(k, 1e18):
            continue
        if d >= best or d * G > limit:
            break
        g = goals.get(k)
        if g is not None and d + g < best:
            best, best_k = d + g, k
        i, j = k % NX, k // NX
        for di, dj, c in DIRS:
            ni, nj = i + di, j + dj
            if not (0 <= ni < NX and 0 <= nj < NY):
                continue
            nk = nj * NX + ni
            if not ok(nk):
                continue
            if di and dj and not (ok(j * NX + ni) and ok(nj * NX + i)):
                continue
            nd = d + c
            if nd < dist.get(nk, 1e18):
                dist[nk] = nd
                prev[nk] = k
                heapq.heappush(pq, (nd, nk))
    if best_k is None:
        return None, None
    path = [best_k]
    while path[-1] in prev:
        path.append(prev[path[-1]])
    return path[::-1], dist[best_k] * G


def run(order, grid0, sites, netcode, limit):
    """sites: list of (cell index, x, y, extra cost)."""
    grid = list(grid0)
    viablock = [0] * (NX * NY)      # via centres: owner / HARD, as in grid
    routed, failed = {}, []
    for pad in order:
        own = netcode(pad.GetNetname())
        bb = pad.GetBoundingBox()
        l, t, r, b = (cf.mm(bb.GetLeft()), cf.mm(bb.GetTop()),
                      cf.mm(bb.GetRight()), cf.mm(bb.GetBottom()))
        starts = []
        cx, cy = cf.pos(pad)
        horiz = (r - l) > (b - t)
        for j in range(cell(0, t)[1], cell(0, b)[1] + 1):
            for i in range(cell(l, 0)[0], cell(r, 0)[0] + 1):
                x, y = X0 + i * G, Y0 + j * G
                on_axis = abs(y - cy) < G / 2 if horiz else abs(x - cx) < G / 2
                if on_axis:
                    starts.append(j * NX + i)
        goals = {kk: pen for kk, x, y, pen in sites
                 if grid[kk] in (0, own) and viablock[kk] in (0, own)}
        path, length = route_one(grid, own, starts, goals, limit)
        if path is None:
            failed.append(pad)
            continue
        end = path[-1]
        vx, vy = X0 + (end % NX) * G, Y0 + (end // NX) * G
        pts = [(X0 + (k % NX) * G, Y0 + (k // NX) * G) for k in path]
        for (x, y) in pts:
            stamp_rect(grid, x, y, x, y, TW + CLR, own)             # track-track 0.35
        for (x, y) in pts[::2]:
            stamp_rect(viablock, x, y, x, y, 0.3 + CLR + TW / 2, own)  # via-track 0.55
        stamp_rect(grid, vx, vy, vx, vy, 0.3 + CLR + TW / 2, own)
        stamp_rect(viablock, vx, vy, vx, vy, VIA_PITCH, HARD)        # via-via
        routed[pad.GetNumber()] = (pad, pts, (vx, vy), length)
    run.state = (grid, viablock)
    return routed, failed


def main():
    cls = cf.classify()
    need = [p for p, k, _ in cls if k in ('via', 'power')]
    codes = {}

    def netcode(n):
        return codes.setdefault(n, len(codes) + 1)

    print('building obstacle grid ...', flush=True)
    grid0 = base_grid(netcode)
    free = cf.build_free()
    sites = [(round(X0 + i * cf.STEP, 2), round(Y0 + j * cf.STEP, 2)) for (i, j) in free]
    # Thin the candidate via centres to a 0.2 mm lattice: plenty of choice,
    # 4x fewer goal checks.
    sites = [(x, y) for (x, y) in sites
             if abs(round((x - X0) / 0.2) * 0.2 - (x - X0)) < 1e-6
             and abs(round((y - Y0) / 0.2) * 0.2 - (y - Y0)) < 1e-6]
    # Extra cost for vias hugging U1's pads: a ring of vias right at the pad
    # ends walls off the free space under the body (seen on the first try).
    u1pads = [p.GetBoundingBox() for p in cf.U1.Pads()]
    boxes = [(cf.mm(b.GetLeft()), cf.mm(b.GetTop()), cf.mm(b.GetRight()), cf.mm(b.GetBottom()))
             for b in u1pads]

    def ring_pen(x, y):
        d = min(math.hypot(max(l - x, 0, x - r), max(t - y, 0, y - b))
                for l, t, r, b in boxes)
        return RING_PEN * (RING - d) / RING if d < RING else 0.0

    sites = [(cell(x, y)[1] * NX + cell(x, y)[0], x, y, ring_pen(x, y)) for x, y in sites]
    limit = 12.0
    # Hardest pins first: each pin's cost to its nearest via on the empty
    # board (the pins under SW21/SW22's no-via boxes come out on top).
    alone = {}
    for pad in need:
        r, _ = run([pad], grid0, sites, netcode, limit)
        alone[pad.GetNumber()] = r[pad.GetNumber()][3] if r else 99.0
    order = sorted(need, key=lambda p: -alone[p.GetNumber()])
    print('hardest pins alone (mm to nearest via): ' + ', '.join(
        f'{p.GetNumber()} {alone[p.GetNumber()]:.1f}' for p in order[:12]))
    rng = random.Random(1)
    best = None
    for rnd in range(ROUNDS):
        routed, failed = run(order, grid0, sites, netcode, limit)
        print(f'round {rnd + 1}: routed {len(routed)}/{len(need)}, failed: '
              + (', '.join(f'{p.GetNumber()} {p.GetNetname().split("/")[-1]}' for p in failed) or 'none'),
              flush=True)
        if best is None or len(failed) < len(best[1]):
            best = (routed, failed, run.state)
        if not failed:
            break
        fn = {p.GetNumber() for p in failed}
        rest = [p for p in order if p.GetNumber() not in fn]
        if rnd % 2:   # every other round, shake the order a little
            for i in range(0, len(rest) - 1, 2):
                if rng.random() < 0.5:
                    rest[i], rest[i + 1] = rest[i + 1], rest[i]
        order = failed + rest
    routed, failed, (grid, viablock) = best
    print(f'\n== Result: {len(routed)}/{len(need)} pins fanned out to their own via ==')
    # Slack: legal via sites still free afterwards, packed at VIA_PITCH.
    spare = []
    for kk, x, y, _ in sites:
        if grid[kk] == 0 and viablock[kk] == 0 and \
                all((x - a) ** 2 + (y - b) ** 2 >= VIA_PITCH ** 2 for a, b in spare):
            spare.append((x, y))
    sp_under = sum(1 for x, y in spare if cf.region(x, y)[1])
    print(f'spare via sites left at {VIA_PITCH} mm pitch: {len(spare)} '
          f'({sp_under} under U1, {len(spare) - sp_under} round it, area {cf.AREA})')
    sides = ['1-25', '26-50', '51-75', '76-100']
    for s in sides:
        lo, hi = map(int, s.split('-'))
        rs = [(v[0], v[1:]) for n, v in routed.items() if lo <= int(n) <= hi]
        if not rs:
            continue
        lens = sorted(v[2] for _, v in rs)
        under = sum(1 for p, v in rs if cf.region(*v[1])[1])
        print(f'pins {s:7}: {len(rs):3} routed, {under:2} vias under U1, '
              f'track length median {lens[len(lens) // 2]:.1f} mm, max {lens[-1]:.1f} mm '
              f'(pin {max(rs, key=lambda pv: pv[1][2])[0].GetNumber()})')
    for p in failed:
        print(f'FAILED pin {p.GetNumber()} {p.GetNetname()}')
    if '--svg' in sys.argv:
        write_svg(sys.argv[sys.argv.index('--svg') + 1], routed, failed)
    dump = next((a.split('=', 1)[1] for a in sys.argv if a.startswith('--dump=')), '')
    if dump:
        json.dump({n: {'net': v[0].GetNetname(), 'pts': simplify(v[1]), 'via': v[2]}
                   for n, v in routed.items()}, open(dump, 'w'), indent=0)
    return routed, failed


def simplify(pts):
    """Drop the collinear grid points of a path."""
    out = [pts[0]]
    for a, b in zip(pts[1:], pts[2:]):
        o = out[-1]
        if abs((a[0] - o[0]) * (b[1] - a[1]) - (a[1] - o[1]) * (b[0] - a[0])) > 1e-9:
            out.append(a)
    if len(pts) > 1:
        out.append(pts[-1])
    return [(round(x, 3), round(y, 3)) for x, y in out]


def write_svg(path, routed, failed):
    k = 20
    X = lambda x: (x - X0) * k
    Y = lambda y: (y - Y0) * k
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{(X1 - X0) * k:.0f}" height="{(Y1 - Y0) * k:.0f}">',
         '<rect width="100%" height="100%" fill="white"/>']
    for z in cf.B.Zones():
        if z.GetIsRuleArea() and z.GetZoneName().startswith('KP_NOVIA'):
            ol = z.Outline()
            pts = ' '.join(f'{X(cf.mm(ol.CVertex(n).x)):.1f},{Y(cf.mm(ol.CVertex(n).y)):.1f}'
                           for n in range(ol.TotalVertices()))
            o.append(f'<polygon points="{pts}" fill="#f0c0c0" fill-opacity="0.5" stroke="red"/>')
    bad = {p.GetNumber() for p in failed}
    for f in cf.B.GetFootprints():
        if f.GetLayerName() != 'B.Cu':
            continue
        for p in f.Pads():
            bb = p.GetBoundingBox()
            col = '#e05050' if f.GetReference() == 'U1' and p.GetNumber() in bad else '#d4a000'
            o.append(f'<rect x="{X(cf.mm(bb.GetLeft())):.1f}" y="{Y(cf.mm(bb.GetTop())):.1f}" '
                     f'width="{cf.mm(bb.GetWidth()) * k:.1f}" height="{cf.mm(bb.GetHeight()) * k:.1f}" '
                     f'fill="{col}" fill-opacity="0.7"/>')
    for t in cf.B.GetTracks():
        if t.GetClass() == 'PCB_TRACK' and t.GetLayerName() == 'B.Cu':
            a, b = t.GetStart(), t.GetEnd()
            o.append(f'<line x1="{X(cf.mm(a.x)):.1f}" y1="{Y(cf.mm(a.y)):.1f}" x2="{X(cf.mm(b.x)):.1f}" '
                     f'y2="{Y(cf.mm(b.y)):.1f}" stroke="#3060c0" stroke-width="{0.2 * k:.1f}"/>')
    for pad, pts, (vx, vy), _ in routed.values():
        d = ' '.join(f'{X(x):.1f},{Y(y):.1f}' for x, y in pts)
        o.append(f'<polyline points="{d}" fill="none" stroke="#208020" stroke-width="{TW * k:.1f}" '
                 f'stroke-linejoin="round" stroke-opacity="0.8"/>')
        o.append(f'<circle cx="{X(vx):.1f}" cy="{Y(vy):.1f}" r="{0.3 * k:.1f}" fill="#106010"/>')
        o.append(f'<circle cx="{X(vx):.1f}" cy="{Y(vy):.1f}" r="{0.15 * k:.1f}" fill="white"/>')
    o.append('</svg>')
    open(path, 'w').write('\n'.join(o))


if __name__ == '__main__':
    main()
