#!/usr/bin/env python3
"""U1 fan-out check: are there enough legal via sites round the MCU? Read-only.

Run with KiCad's Python (the board is loaded, never saved):
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/check_fanout.py

Why (ROUTING_PLAN "Decision: U1 stays top-left", IC_GUIDE §1): every via is a
through via, so it reaches F.Cu, where the keypad pads are, and may only sit in
the gaps between keys. This script answers the first mitigation on the list:
count the via sites round U1 against the pins that need one.

1. Demand. Each U1 pin is classed from the netlist:
     via    - the net leaves the U1 area (other end > LOCAL mm away or on F.Cu)
     power  - GND / +3V3 pin; one via each (to In1/In4 or the In3 pour)
     local  - every other pad of the net is on B.Cu within LOCAL mm (VDDA,
              CC sense ...): a B.Cu stub, no via. Test pads (TP*) are
              ignored here: they go wherever there is room
     done   - already routed: a B.Cu track starts or ends on the pad (crystals,
              USB, the stage 4 power/debug hookups; added 2026-11-30)
     nc     - no connection
2. Supply. A 0.1 mm grid over the U1 area marks where the centre of a
   default via (0.6/0.3 mm) may go: inside the board outline (edge clearance),
   outside the KP_NOVIA_* rule areas and the key mask openings (+0.25 mm web,
   the .kicad_dru rule), clear of every pad, track and via (0.15 mm, 0.25 mm
   hole clearance for NPTH), outside other parts' courtyards (U1's own body is
   allowed: that is the inward fan-out) and outside the crystal box.
   Free points are then packed greedily at two pitches:
     dense    0.75 mm (via-to-via minimum, no track between)
     routable 1.10 mm (one 0.2 mm track between neighbours)
   --real-keys drops the KP_NOVIA rule areas and keeps only the limits
   they stand in for (see REAL_KEYS). What-ifs: --drop-pins=54,63 (treat
   those U1 pins as no-connects), --drop-fp=J1 (remove a footprint).
3. Match. Each pin that needs a via is matched to a distinct packed site
   within REACH mm of its pad (bipartite matching). Unmatched pins are listed.

Limits: distance-only, so it ignores whether a track can actually reach a
site (crossings, other tracks in the way). It is a capacity check: a "no"
is a real problem, a "yes" still needs the routing.
"""
import math
import sys

import pcbnew

PCB = 'h7b0-board.kicad_pcb'
LOCAL = 10.0          # mm: other pads all on B.Cu within this -> local stub
REACH = 6.0           # mm: pad centre -> via site, for matching
VIA_R = 0.3           # default via 0.6 mm
CLR = 0.15            # Default net class clearance
HOLE_CLR = 0.25       # NPTH hole to copper (board setting)
KEY_WEB = 0.25        # via to key mask opening (.kicad_dru)
STEP = 0.1            # grid
AREA = (112.0, 47.5, 146.5, 86.0)       # x0, y0, x1, y1: round U1
CRYSTAL_BOX = (138.0, 60.0, 146.5, 71.5)  # route_crystals.py: no foreign vias
PITCHES = (0.75, 1.10)
# --real-keys: ignore the KP_NOVIA_* rule areas (each key's pad hull, a
# rectangle) and keep only the DRC limits they stand in for: key copper +
# clearance and the mask opening + KEY_WEB. Shows what reshaping the rule
# areas would free; vias found this way fail DRC until the areas change.
REAL_KEYS = '--real-keys' in sys.argv
# What-ifs: --drop-pins=54,63 treats those U1 pins as no-connects;
# --drop-fp=J1 removes a footprint (pads, holes, courtyard) from the board.
_arg = lambda name: next((a.split('=', 1)[1] for a in sys.argv if a.startswith(name + '=')), '')
DROP_PINS = {s for s in _arg('--drop-pins').split(',') if s}
DROP_FPS = {s for s in _arg('--drop-fp').split(',') if s}

B = pcbnew.LoadBoard(PCB)
MM = pcbnew.FromMM
mm = pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
U1 = B.FindFootprintByReference('U1')
ERR = MM(0.005)


def pos(item):
    p = item.GetPosition()
    return mm(p.x), mm(p.y)


# ---------------------------------------------------------------- demand
def classify():
    out = []
    for pad in sorted(U1.Pads(), key=lambda p: int(p.GetNumber())):
        n = pad.GetNetname()
        px, py = pos(pad)
        if not n or n.startswith('unconnected-') or pad.GetNumber() in DROP_PINS:
            out.append((pad, 'nc', ''))
            continue
        # A pin whose pad already has a track (routed by a stage script:
        # crystals, USB, stage 4 power/debug) needs no new via.
        if any(t.GetClass() != 'PCB_VIA' and t.GetNetname() == n and t.GetLayerName() == 'B.Cu'
               and (pad.HitTest(t.GetStart()) or pad.HitTest(t.GetEnd())) for t in B.GetTracks()):
            out.append((pad, 'done', 'routed'))
            continue
        if n in ('GND', '+3V3'):
            out.append((pad, 'power', ''))
            continue
        routed = any(t.GetNetname() == n for t in B.GetTracks())
        far, front = 0.0, False
        for f in B.GetFootprints():
            if f.GetReference() == 'U1':
                continue
            if f.GetReference().startswith('TP'):
                continue      # test pads go wherever there is room
            for q in f.Pads():
                if q.GetNetname() == n:
                    qx, qy = pos(q)
                    far = max(far, math.hypot(qx - px, qy - py))
                    front |= f.GetLayerName() == 'F.Cu'
        if n.endswith(('LSE_IN', 'LSE_OUT', 'HSE_IN', 'HSE_OUT')) and routed:
            out.append((pad, 'done', ''))
        elif front or far > LOCAL:
            why = 'keypad' if front else f'{far:.0f} mm'
            out.append((pad, 'via', why))
        else:
            out.append((pad, 'local', f'{far:.0f} mm'))
    # Pins that share a net need one via between them (VCAP 48/73 is local
    # anyway; VDDA 20/21 likewise). Keep the first pin of a shared via net.
    seen = set()
    for i, (pad, cls, why) in enumerate(out):
        if cls == 'via':
            if pad.GetNetname() in seen:
                out[i] = (pad, 'shared', why)
            seen.add(pad.GetNetname())
    return out


def side(pad):
    k = int(pad.GetNumber())
    return ('1-25 (+x, crystals)', '26-50 (+y, toward J4)',
            '51-75 (-x, board edge)', '76-100 (-y, top)')[(k - 1) // 25]


# ---------------------------------------------------------------- supply
def obstacles():
    """SHAPE_POLY_SET of everything a via centre must stay out of."""
    obs = pcbnew.SHAPE_POLY_SET()
    for f in B.GetFootprints():
        if f.GetReference() in DROP_FPS:
            continue
        for p in f.Pads():
            npth = p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH
            grow = (HOLE_CLR if npth else CLR) + VIA_R
            for lay in (B.GetLayerID('F.Cu'), B.GetLayerID('B.Cu')):
                if npth or p.IsOnLayer(lay):
                    p.TransformShapeToPolygon(obs, lay, MM(grow), ERR,
                                              pcbnew.ERROR_OUTSIDE)
                    break
    for t in B.GetTracks():
        w = t.GetWidth() / 2 if t.GetClass() != 'PCB_VIA' else 0
        t.TransformShapeToPolygon(obs, t.GetLayer(), MM(CLR + VIA_R), ERR,
                                  pcbnew.ERROR_OUTSIDE)
    obs.Simplify()
    return obs


def build_free():
    edge = pcbnew.SHAPE_POLY_SET()
    B.GetBoardPolygonOutlines(edge, True)
    edge_clr = mm(B.GetDesignSettings().m_CopperEdgeClearance)
    edge.Deflate(MM(edge_clr + VIA_R), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, ERR)
    obs = obstacles()
    novia = pcbnew.SHAPE_POLY_SET()
    for z in B.Zones():
        if REAL_KEYS:
            break     # only the real limits: key copper + mask opening (below)
        if z.GetIsRuleArea() and z.GetZoneName().startswith('KP_NOVIA'):
            novia.Append(z.Outline())
    novia.Inflate(MM(VIA_R), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, ERR)
    keys, yards = [], []
    for f in B.GetFootprints():
        r = f.GetReference()
        if r.startswith('SW'):
            for g in f.GraphicalItems():
                if g.GetLayerName() == 'F.Mask' and g.GetShape() == pcbnew.SHAPE_T_CIRCLE:
                    c = g.GetCenter()
                    keys.append((mm(c.x), mm(c.y), mm(g.GetRadius()) + KEY_WEB + VIA_R))
        elif r != 'U1' and r not in DROP_FPS:
            cy = f.GetCourtyard(f.GetLayer())
            if cy.OutlineCount():
                yards.append(cy)
    x0, y0, x1, y1 = AREA
    free = set()
    nx, ny = int((x1 - x0) / STEP), int((y1 - y0) / STEP)
    for i in range(nx + 1):
        x = round(x0 + i * STEP, 2)
        for j in range(ny + 1):
            y = round(y0 + j * STEP, 2)
            if CRYSTAL_BOX[0] < x < CRYSTAL_BOX[2] and CRYSTAL_BOX[1] < y < CRYSTAL_BOX[3]:
                continue
            if any((x - kx) ** 2 + (y - ky) ** 2 < kr * kr for kx, ky, kr in keys):
                continue
            v = V(x, y)
            if not edge.Contains(v) or novia.Contains(v) or obs.Contains(v):
                continue
            if any(cy.Contains(v) for cy in yards):
                continue
            free.add((i, j))
    return free


def pack(free, pitch):
    """Greedy scan-line packing of via sites at >= pitch apart."""
    x0, y0 = AREA[0], AREA[1]
    cell = int(round(pitch / STEP))
    taken = {}
    sites = []
    for (i, j) in sorted(free, key=lambda ij: (ij[1], ij[0])):
        gx, gy = i // cell, j // cell
        ok = True
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for (a, b) in taken.get((gx + dx, gy + dy), ()):
                    if (a - i) ** 2 + (b - j) ** 2 < cell * cell:
                        ok = False
                        break
                if not ok:
                    break
            if not ok:
                break
        if ok:
            taken.setdefault((gx, gy), []).append((i, j))
            sites.append((round(x0 + i * STEP, 2), round(y0 + j * STEP, 2)))
    return sites


def region(x, y):
    """Which side of U1 a site serves (under-body sites by nearest edge)."""
    cx, cy = pos(U1)
    inside = abs(x - cx) < 7.0 and abs(y - cy) < 7.0
    dx, dy = x - cx, y - cy
    if abs(dx) >= abs(dy):
        s = '1-25 (+x, crystals)' if dx > 0 else '51-75 (-x, board edge)'
    else:
        s = '26-50 (+y, toward J4)' if dy > 0 else '76-100 (-y, top)'
    return s, inside


def match(pins, sites):
    """Max bipartite matching pin -> site within REACH (Kuhn's algorithm)."""
    adj = []
    for pad in pins:
        px, py = pos(pad)
        cand = [k for k, (x, y) in enumerate(sites)
                if (x - px) ** 2 + (y - py) ** 2 <= REACH * REACH]
        cand.sort(key=lambda k: (sites[k][0] - px) ** 2 + (sites[k][1] - py) ** 2)
        adj.append(cand)
    owner = {}

    def tryk(u, seen):
        for k in adj[u]:
            if k in seen:
                continue
            seen.add(k)
            if k not in owner or tryk(owner[k], seen):
                owner[k] = u
                return True
        return False

    sys.setrecursionlimit(10000)
    got = [tryk(u, set()) for u in range(len(pins))]
    return got, owner


def main():
    cls = classify()
    sides = ['1-25 (+x, crystals)', '26-50 (+y, toward J4)',
             '51-75 (-x, board edge)', '76-100 (-y, top)']
    print('== Demand (U1 pins) ==')
    print(f'{"side":24} {"via":>4} {"power":>6} {"local":>6} {"done":>5} {"nc":>3} {"shared":>7}')
    for s in sides:
        c = [k for p, k, _ in cls if side(p) == s]
        print(f'{s:24} {c.count("via"):4} {c.count("power"):6} {c.count("local"):6} '
              f'{c.count("done"):5} {c.count("nc"):3} {c.count("shared"):7}')
    need = [p for p, k, _ in cls if k in ('via', 'power')]
    print(f'total needing a via: {len(need)} '
          f'({sum(k == "via" for _, k, _ in cls)} signal + {sum(k == "power" for _, k, _ in cls)} power)')
    print('local (no via):', ', '.join(f'{p.GetNumber()} {p.GetNetname().split("/")[-1]}'
                                       for p, k, _ in cls if k == 'local'))

    free = build_free()
    print(f'\n== Supply (legal via centres, area {AREA}) ==')
    print(f'free grid points: {len(free)} ({len(free) * STEP * STEP:.1f} mm²)')
    for pitch in PITCHES:
        sites = pack(free, pitch)
        tally = {s: [0, 0] for s in sides}
        for x, y in sites:
            s, inside = region(x, y)
            tally[s][1 if inside else 0] += 1
        print(f'\n-- pitch {pitch} mm: {len(sites)} sites --')
        print(f'{"side":24} {"outside":>8} {"under U1":>9}')
        for s in sides:
            print(f'{s:24} {tally[s][0]:8} {tally[s][1]:9}')
        got, owner = match(need, sites)
        miss = [p for p, g in zip(need, got) if not g]
        print(f'matched within {REACH} mm: {sum(got)}/{len(need)}')
        for s in sides:
            m = [p for p in miss if side(p) == s]
            if m:
                print(f'  unmatched on {s}: ' + ', '.join(
                    f'{p.GetNumber()} {p.GetNetname().split("/")[-1]}' for p in m))
        # Under-body sites actually used, per side (inward fan-out load)
        used = {s: 0 for s in sides}
        for k, u in owner.items():
            s, inside = region(*sites[k])
            if inside:
                used[side(need[u])] += 1
        print('  pins using an under-body site, per side: ' +
              ', '.join(f'{s.split()[0]}: {used[s]}' for s in sides))
    if '--sites' in sys.argv:
        for x, y in pack(free, PITCHES[1]):
            print(f'site {x:.2f} {y:.2f}')
    if '--svg' in sys.argv:
        write_svg(sys.argv[sys.argv.index('--svg') + 1], free,
                  pack(free, PITCHES[1]), cls)


def write_svg(path, free, sites, cls):
    """Picture for checking the mask: free via centres (green), 1.1 mm
    sites (dots), pads, key no-via areas, courtyards, tracks."""
    x0, y0, x1, y1 = AREA
    k = 20  # px per mm
    W, H = (x1 - x0) * k, (y1 - y0) * k
    X = lambda x: (x - x0) * k
    Y = lambda y: (y - y0) * k
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.0f}" height="{H:.0f}">',
         '<rect width="100%" height="100%" fill="white"/>']
    for (i, j) in free:
        o.append(f'<rect x="{i*STEP*k:.1f}" y="{j*STEP*k:.1f}" width="{STEP*k:.1f}" '
                 f'height="{STEP*k:.1f}" fill="#c8f0c8"/>')
    for z in B.Zones():
        if z.GetIsRuleArea() and z.GetZoneName().startswith('KP_NOVIA'):
            pts = ' '.join(f'{X(mm(c.x)):.1f},{Y(mm(c.y)):.1f}'
                           for c in (z.Outline().CVertex(n) for n in range(z.Outline().TotalVertices())))
            o.append(f'<polygon points="{pts}" fill="#f0c0c0" fill-opacity="0.5" stroke="red"/>')
    for f in B.GetFootprints():
        cy = f.GetCourtyard(f.GetLayer())
        if cy.OutlineCount() and not f.GetReference().startswith('SW'):
            bb = cy.BBox()
            o.append(f'<rect x="{X(mm(bb.GetLeft())):.1f}" y="{Y(mm(bb.GetTop())):.1f}" '
                     f'width="{mm(bb.GetWidth())*k:.1f}" height="{mm(bb.GetHeight())*k:.1f}" '
                     f'fill="none" stroke="#888" stroke-dasharray="4,3"/>')
            c = f.GetPosition()
            o.append(f'<text x="{X(mm(c.x)):.1f}" y="{Y(mm(c.y)):.1f}" font-size="14" fill="#555">{f.GetReference()}</text>')
        for p in f.Pads():
            bb = p.GetBoundingBox()
            col = '#d4a000' if f.GetLayerName() == 'B.Cu' else '#c05050'
            o.append(f'<rect x="{X(mm(bb.GetLeft())):.1f}" y="{Y(mm(bb.GetTop())):.1f}" '
                     f'width="{mm(bb.GetWidth())*k:.1f}" height="{mm(bb.GetHeight())*k:.1f}" '
                     f'fill="{col}" fill-opacity="0.6"/>')
    for t in B.GetTracks():
        a, b = t.GetStart(), t.GetEnd()
        o.append(f'<line x1="{X(mm(a.x)):.1f}" y1="{Y(mm(a.y)):.1f}" x2="{X(mm(b.x)):.1f}" '
                 f'y2="{Y(mm(b.y)):.1f}" stroke="#3060c0" stroke-width="{max(mm(t.GetWidth()),0.3)*k:.1f}" stroke-linecap="round"/>')
    for x, y in sites:
        o.append(f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{VIA_R*k:.1f}" fill="none" stroke="#006000" stroke-width="1.5"/>')
    o.append('</svg>')
    open(path, 'w').write('\n'.join(o))


if __name__ == '__main__':
    main()
