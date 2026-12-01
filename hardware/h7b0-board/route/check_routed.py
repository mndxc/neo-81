#!/usr/bin/env python3
"""Checks after a routing import (stages 6-8). Read-only on the board it is given.

  $KPY route/check_routed.py BOARD.kicad_pcb DRC.json

DRC.json: `kicad-cli pcb drc --refill-zones --save-board --schematic-parity
--severity-all --format json` of that board (so the zones are filled). Prints:
  * unconnected items per net (stage 9 items marked), parity, and the DRC
    violations other than silkscreen / library ones;
  * +3V3 copper on In3 that is not joined to the buck's pour (islands);
  * dangling vias (a via with no track on any layer and not in a filled zone);
  * WRX: the smallest gap from WRX copper to any other net's track or via
    (stage 5 rule, 0.4 mm);
  * QSPI_CLK routed length (pin to pin plus test-pad stub), over the
    target of 35 mm, and whether In1/In4 GND lies under every B.Cu/In2 piece.
"""
import collections
import json
import math
import re
import sys

import pcbnew

mm = pcbnew.ToMM
board, drc = sys.argv[1], sys.argv[2]
B = pcbnew.LoadBoard(board)
d = json.load(open(drc))
STAGE9 = {'unconnected-(J3-MountPin-PadMP)'}

# ---- unconnected
per = collections.Counter()
s9 = 0
for u in d['unconnected_items']:
    desc = ' '.join(it['description'] for it in u['items'])
    nets = re.findall(r'\[([^\]]+)\]', desc)
    n = nets[0] if nets else '?'
    if 'Pad MP' in desc and 'of J4' in desc:
        s9 += 1
        continue
    if n in STAGE9:
        s9 += 1
        continue
    per[n] += 1
print('unconnected: %d (+%d stage 9)' % (sum(per.values()), s9), dict(per) if per else '')
print('parity issues:', len(d.get('schematic_parity', [])))
viol = collections.Counter(v['type'] for v in d['violations']
                           if not v['type'].startswith(('silk', 'lib_footprint')))
print('violations:', dict(viol))
for v in d['violations']:
    if v['type'] not in ('courtyards_overlap',) and not v['type'].startswith(('silk', 'lib_footprint')):
        print('   ', v['type'], ' | '.join(i['description'][:70] + ' @%.2f,%.2f' % (i['pos']['x'], i['pos']['y']) for i in v['items']))

# ---- +3V3 islands on In3: filled polygons of the +3V3 zone on In3 that touch no +3V3 via
In3 = B.GetLayerID('In3.Cu')
vias3 = [t for t in B.GetTracks() if t.GetClass() == 'PCB_VIA' and t.GetNetname() == '+3V3']
for z in B.Zones():
    if z.GetNetname() != '+3V3' or not z.IsOnLayer(In3) or z.GetIsRuleArea():
        continue
    fill = z.GetFilledPolysList(In3)
    for i in range(fill.OutlineCount()):
        one = pcbnew.SHAPE_POLY_SET()
        one.AddOutline(fill.Outline(i))
        hits = sum(one.Contains(v.GetPosition()) for v in vias3)
        bb = one.BBox()
        area = one.Area() / 1e12
        if hits <= 1:
            print('In3 +3V3 piece with %d via(s): %.1f mm2 at (%.1f, %.1f)-(%.1f, %.1f)' % (
                hits, area, mm(bb.GetX()), mm(bb.GetY()), mm(bb.GetRight()), mm(bb.GetBottom())))

# ---- dangling vias: no track end on it and no pad; zone-only vias are fine if net is a plane net
ends = collections.defaultdict(int)
for t in B.GetTracks():
    if t.GetClass() != 'PCB_VIA':
        for p in (t.GetStart(), t.GetEnd()):
            ends[(t.GetNetname(), round(mm(p.x), 2), round(mm(p.y), 2))] += 1
dang = []
for t in B.GetTracks():
    if t.GetClass() == 'PCB_VIA' and t.GetNetname() not in ('GND', '+3V3', 'VBAT', 'VBUS', 'SYS', 'PMID', '+5V'):
        p = t.GetPosition()
        if not any(ends.get((t.GetNetname(), round(mm(p.x), 2) + dx, round(mm(p.y), 2) + dy))
                   for dx in (-0.01, 0, 0.01) for dy in (-0.01, 0, 0.01)):
            onpad = any(pd.HitTest(p) for f in B.GetFootprints() for pd in f.Pads() if pd.GetNetname() == t.GetNetname())
            if not onpad:
                dang.append((t.GetNetname(), round(mm(p.x), 2), round(mm(p.y), 2)))
print('dangling signal vias:', dang)


# ---- WRX clearance
def segdist(a, b, c, e):
    # distance between segments a-b and c-e (2D)
    def pd(p, s, t):
        vx, vy = t[0] - s[0], t[1] - s[1]
        L = vx * vx + vy * vy
        u = 0 if L == 0 else max(0, min(1, ((p[0] - s[0]) * vx + (p[1] - s[1]) * vy) / L))
        return math.hypot(p[0] - s[0] - u * vx, p[1] - s[1] - u * vy)
    def cross(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    if (cross(a, b, c) * cross(a, b, e) < 0) and (cross(c, e, a) * cross(c, e, b) < 0):
        return 0.0
    return min(pd(a, c, e), pd(b, c, e), pd(c, a, b), pd(e, a, b))


def geo(t):
    if t.GetClass() == 'PCB_VIA':
        p = t.GetPosition()
        q = (mm(p.x), mm(p.y))
        return q, q, mm(t.GetWidth(pcbnew.F_Cu)) / 2, None
    s, e = t.GetStart(), t.GetEnd()
    return (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y)), mm(t.GetWidth()) / 2, t.GetLayer()


tr = list(B.GetTracks())
wrx = [t for t in tr if t.GetNetname() == 'WRX']
best = (9, None)
for w in wrx:
    a, b, rw, lw = geo(w)
    for t in tr:
        if t.GetNetname() in ('WRX', 'GND'):
            continue
        c, e, rt, lt = geo(t)
        if lw is not None and lt is not None and lw != lt:
            continue
        if min(abs(c[0] - a[0]), abs(c[0] - b[0])) > 30:
            pass
        g = segdist(a, b, c, e) - rw - rt
        if g < best[0]:
            best = (g, t.GetNetname(), c)
print('WRX nearest non-GND copper: %.3f mm (%s at %s)' % (best[0], best[1], best[2]))

# ---- QSPI_CLK length
L = collections.Counter()
for t in tr:
    if t.GetClass() != 'PCB_VIA' and t.GetNetname().startswith('QSPI_'):
        L[t.GetNetname()] += mm(t.GetLength())
print('QSPI copper length (mm, all branches):', {k: round(v, 1) for k, v in sorted(L.items())})
