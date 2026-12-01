#!/usr/bin/env python3
"""Stage 5, U1 side: the FMC runs U1 -> J4 strip vias, routed by Freerouting.

Run with KiCad's Python from hardware/h7b0-board, with the board closed in KiCad:
  KPY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
  $KPY route/route_fmc_fr.py export     # board -> route/fr/fmc_u1.dsn (git-ignored)
  $KPY route/route_fmc_fr.py run        # Freerouting -> route/fmc_u1.ses (committed)
  $KPY route/route_fmc_fr.py import     # route/fmc_u1.ses -> board (the FMC nets only)
then refill zones and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

Freerouting: the native CLI build (v2.6.0, own runtime) in
../../_reference/tools/freerouting/freerouting-cli (git-ignored; release page
github.com/freerouting/freerouting/releases).

export: KiCad's Specctra export, then edited so Freerouting only does stage 5:
  * every net except FMC (below) loses its pins, so nothing else is routed;
  * all existing copper becomes (type protect): Freerouting can't move it;
  * F.Cu (keypad), In1/In4 (GND planes) can't be routed; the In3 +3V3 pour is
    dropped (KiCad refills it round the new tracks);
  * keepouts for the via rules that only live in route/check_fanout.py's mask:
    key mask openings + KEY_WEB, other parts' courtyards (vias; B.Cu tracks
    too, except the stage 5 parts), the crystal box (all layers), the strip
    band below J4 (ROUTING_PLAN stage 5 rule) and the top-left screw head (B.Cu);
  * WRX gets its own class with a wider clearance (IC_GUIDE sec. 8: a double
    edge on WRX writes an extra pixel).
import: re-runnable like route_fmc.py: every track and via drawn is listed in
route/route_fmc_fr.own.json and a re-run deletes exactly those first. Only
the SES's new (non-protected) wires and vias of the FMC nets are drawn, so the
import gives the same copper every time for the same SES.
"""
import json
import math
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
CMD = sys.argv[1] if len(sys.argv) > 1 else ''
sys.argv = sys.argv[:1]
import check_fanout as cf  # noqa: E402  (loads h7b0-board.kicad_pcb)
import pcbnew  # noqa: E402

B = cf.B
MM, mm = pcbnew.FromMM, pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
FRDIR = os.path.join(HERE, 'fr')
DSN = os.path.join(FRDIR, 'fmc_u1.dsn')
SES = os.path.join(HERE, 'fmc_u1.ses')
OWN = os.path.join(HERE, 'route_fmc_fr.own.json')
FREEROUTING = os.path.normpath(os.path.join(HERE, '../../../_reference/tools/freerouting/freerouting-cli'))

FMC = ['DB%d' % i for i in range(16)] + ['RDX', 'TE', 'DCX', 'RESX', 'CSX', 'WRX']
STAGE5_FPS = {'U1', 'J4', 'R28', 'JP2', 'R29'}
STRIP_BAND = (140.0, 105.8, 159.6, 108.1)
SCREW = (127.5, 52.1, 2.4)
WRX_CLR = 0.4          # mm, WRX to everything (default class 0.15)
IN3_KEEP = (116.0, 72.5, 135.0, 80.0)   # In3: no new tracks (C5/C6/C12 +3V3 vias)
IN3_CORRIDOR = (129.8, 60.0, 131.8, 80.0)  # In3: pour link from that band north under U1
IN3_EAST = (133.6, 52.0, 137.9, 72.0)     # In3: pour link from under U1 east to the main pour
# U1 pins whose escapes are reserved (None = every non-FMC pin). Reserving all
# 45 left 2-5 FMC nets unrouted (seventh run); without reservations 7 pins
# lost their escape (sixth run); reserving those 7, 9 others did (eighth run,
# the one on the board: route/fmc_u1.ses); reserving all 16 left DB4-DB6
# unrouted (ninth run). The 9 are a stage 8 risk (ROUTING_PLAN stage 5).
RESERVE = {'16', '22', '23', '25', '47', '53', '54'}
BCU_SOUTH = 80.0       # no new B.Cu south of this y (U1's bottom pad tips are at 74.5)


# ------------------------------------------------------------------ export
def um(x, y):
    return '%.1f %.1f' % (x * 1000, -y * 1000)


def poly(kind, layer, pts):
    pts = list(pts) + [pts[0]]
    return '    (%s "" (polygon %s 0  %s))\n' % (kind, layer, '  '.join(um(*p) for p in pts))


def circle_pts(cx, cy, r, n=24):
    r /= math.cos(math.pi / n)          # polygon outside the circle
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def rect_pts(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def outline_pts(sps):
    out = []
    for o in range(sps.OutlineCount()):
        ch = sps.Outline(o)
        out.append([(mm(ch.CPoint(i).x), mm(ch.CPoint(i).y)) for i in range(ch.PointCount())])
    return out


def seg_quad(a, b, hw):
    (ax, ay), (bx, by) = a, b
    d = math.hypot(bx - ax, by - ay)
    if d < 1e-6:
        return circle_pts(ax, ay, hw, 8)
    nx, ny = -(by - ay) / d * hw, (bx - ax) / d * hw
    ex, ey = (bx - ax) / d * hw, (by - ay) / d * hw      # square ends overlap the joints
    return [(ax - ex + nx, ay - ey + ny), (bx + ex + nx, by + ey + ny),
            (bx + ex - nx, by + ey - ny), (ax - ex - nx, ay - ey - ny)]


def reservations():
    """The other U1 pins' escapes, so the FMC runs leave them room (ROUTING_PLAN
    stage 4/5 rule: check_fanout_route.py must still fan out every U1 pin).
    Its joint fan-out of all unrouted pins, on the board without this script's
    copper; the non-FMC pins' stubs and vias become keepouts."""
    dump = os.path.join(FRDIR, 'fanout.json')
    sys.argv = sys.argv[:1] + ['--dump=' + dump]
    import check_fanout_route as cfr
    _, failed = cfr.main()
    if failed:
        sys.exit('fan-out check fails on the base board: ' + ', '.join(p.GetNumber() for p in failed))
    s = ''
    for pin, r in sorted(json.load(open(dump)).items()):
        if r['net'] in FMC or (RESERVE is not None and pin not in RESERVE):
            continue
        for a, b in zip(r['pts'], r['pts'][1:]):
            s += poly('wire_keepout', 'B.Cu', seg_quad(a, b, 0.1))
        s += poly('keepout', 'signal', circle_pts(r['via'][0], r['via'][1], cf.VIA_R))
    return s


def keepouts():
    s = reservations()
    for f in B.GetFootprints():
        r = f.GetReference()
        if r.startswith('SW'):
            for g in f.GraphicalItems():
                if g.GetLayerName() == 'F.Mask' and g.GetShape() == pcbnew.SHAPE_T_CIRCLE:
                    c = g.GetCenter()
                    s += poly('via_keepout', 'F.Cu',
                              circle_pts(mm(c.x), mm(c.y), mm(g.GetRadius()) + cf.KEY_WEB))
            continue
        if r == 'U1':
            continue
        cy = f.GetCourtyard(f.GetLayer())
        if not cy.OutlineCount():
            continue
        # vias: centre outside the courtyard (as check_fanout), so shrink by the via radius
        small = pcbnew.SHAPE_POLY_SET(cy)
        small.Deflate(MM(cf.VIA_R), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, cf.ERR)
        for pts in outline_pts(small):
            if len(pts) >= 3:
                s += poly('via_keepout', 'F.Cu', pts)
        if r not in STAGE5_FPS and f.GetLayerName() == 'B.Cu':
            for pts in outline_pts(cy):
                s += poly('wire_keepout', 'B.Cu', pts)
    s += poly('keepout', 'signal', rect_pts(*cf.CRYSTAL_BOX))
    s += poly('via_keepout', 'F.Cu', rect_pts(*STRIP_BAND))
    s += poly('wire_keepout', 'B.Cu', circle_pts(*SCREW))
    s += poly('via_keepout', 'F.Cu', circle_pts(*SCREW))
    # B.Cu only for U1's fan-out: south of it the runs stay on In2/In3 and reach
    # the strip vias (ROUTING_PLAN stage 5), and stage 8 keeps the B.Cu room
    s += poly('wire_keepout', 'B.Cu', rect_pts(110.0, BCU_SOUTH, 187.0, 165.0))
    # under U1's bottom pad row, In3 is the +3V3 plane C5/C6/C12's vias feed
    # from: new In3 tracks there cut the pour into islands (seen on the first
    # run). Keeping In3 out of all of U1's area left 16 nets unrouted.
    s += poly('wire_keepout', 'In3.Cu', rect_pts(*IN3_KEEP))
    # ... and a north-south In3 corridor that joins that band to the pour under
    # U1's body: without it, In3 runs east under U1 and south at x 135 close a
    # pocket with the stage 4 SWO/SWCLK lanes (C12's via islanded, third run)
    s += poly('wire_keepout', 'In3.Cu', rect_pts(*IN3_CORRIDOR))
    # ... and one east of U1's right pad row, so the pour under U1 joins the
    # main pour: CSX/DB2 running south there walled it in (fifth run)
    s += poly('wire_keepout', 'In3.Cu', rect_pts(*IN3_EAST))
    # Copper edge clearance (0.5 mm): Freerouting only keeps its own 0.15 mm
    # from the outline and holes (DB7/DB13 were too close), so a keepout band
    # along every edge of the outline and of each hole
    edge_clr = mm(B.GetDesignSettings().m_CopperEdgeClearance)
    board = pcbnew.SHAPE_POLY_SET()
    B.GetBoardPolygonOutlines(board, True)
    for o in range(board.OutlineCount()):
        for ch in [board.Outline(o)] + [board.Hole(o, h) for h in range(board.HoleCount(o))]:
            pts = [(mm(ch.CPoint(i).x), mm(ch.CPoint(i).y)) for i in range(ch.PointCount())]
            for a, b in zip(pts, pts[1:] + pts[:1]):
                s += poly('keepout', 'signal', seg_quad(a, b, edge_clr))
    return s


AUTOROUTE = '''    (autoroute_settings
      (fanout off)
      (autoroute on)
      (postroute on)
      (vias on)
      (via_costs 50)
      (plane_via_costs 5)
      (start_ripup_costs 100)
      (start_pass_no 1)
%s    )
'''
LAYER_RULE = ('      (layer_rule %s (active %s) (preferred_direction %s)'
              ' (preferred_direction_trace_costs %.1f) (against_preferred_direction_trace_costs %.1f))\n')
ROUTED = {'In2.Cu': 'vertical', 'In3.Cu': 'horizontal', 'B.Cu': 'vertical'}
# In3 is the +3V3 plane: signals there cost more, so they go there only when needed
COST = {'In3.Cu': (2.0, 3.0)}


def export():
    os.makedirs(FRDIR, exist_ok=True)
    raw = os.path.join(FRDIR, 'full.dsn')
    delete_own()                        # export the board as it was before any import (not saved)
    if not pcbnew.ExportSpecctraDSN(B, raw):
        sys.exit('Specctra export failed')
    t = open(raw).read()

    # layers: F.Cu off; In1/In4 are planes
    for lay in ('In1.Cu', 'In4.Cu'):
        t = t.replace('(layer %s\n      (type signal)' % lay, '(layer %s\n      (type power)' % lay, 1)
    rules = ''.join(LAYER_RULE % ((l, 'on' if l in ROUTED else 'off', ROUTED.get(l, 'horizontal'))
                                  + COST.get(l, (1.0, 1.5)))
                    for l in ('F.Cu', 'In1.Cu', 'In2.Cu', 'In3.Cu', 'In4.Cu', 'B.Cu'))
    # the In3 +3V3 pour: KiCad refills it round the new tracks
    t, n = re.subn(r'    \(plane \+3V3 \(polygon In3\.Cu [^)]*\)\)\n', '', t)
    assert n == 1, n
    i = t.index('    (via "Via[0-5]_600:300_um"')
    t = t[:i] + keepouts() + AUTOROUTE % rules + t[i:]
    # only the board's 0.6/0.3 mm via (the import draws every via at that size)
    t, n = re.subn(r'\(via "Via\[0-5\]_600:300_um"[^)]*\)', '(via "Via[0-5]_600:300_um")', t, count=1)
    assert n == 1

    # network: pins only on the FMC nets; WRX in a class of its own
    def strip_pins(m):
        name = m.group(1).strip('"')
        return m.group(0) if name in FMC else m.group(0)[:m.start(2) - m.start(0)] + '(pins)'
    t, n = re.subn(r'\(net ("[^"]*"|\S+)\s*\n\s*(\(pins[^)]*)\)', strip_pins, t)
    assert n > 100, n
    t = re.sub(r'(\(class kicad_default [^(]*?)\bWRX\b', r'\1', t, count=1, flags=re.S)
    wrx = ('    (class FMC_WRX WRX\n      (circuit\n        (use_via "Via[0-5]_600:300_um")\n      )\n'
           '      (rule\n        (width 200)\n        (clearance %d)\n      )\n    )\n' % (WRX_CLR * 1000))
    i = t.index('  (wiring')
    j = t.rindex('  )\n', 0, i)
    t = t[:j] + wrx + t[j:]

    # all existing copper stays as it is
    t = t.replace('(type route)', '(type protect)')
    open(DSN, 'w').write(t)
    os.remove(raw)
    print('wrote', DSN)


def run():
    if not os.path.exists(DSN):
        sys.exit('run export first')
    subprocess.run([FREEROUTING, '-de', DSN, '-do', SES, '--router.autorouter.max_passes=40', '--router.optimizer.enabled=false',
                    '--router.autorouter.stagnation_pass_limit=6'], check=True)


# ------------------------------------------------------------------ import
def sexpr(text):
    tok = re.findall(r'\(|\)|"[^"]*"|[^\s()]+', text)
    stack, cur = [], []
    for t in tok:
        if t == '(':
            stack.append(cur)
            cur = []
        elif t == ')':
            done, cur = cur, stack.pop()
            cur.append(done)
        else:
            cur.append(t.strip('"'))
    return cur[0]


def find(node, key):
    return [c for c in node if isinstance(c, list) and c and c[0] == key]


def ses_items():
    root = sexpr(open(SES).read())
    routes = find(root, 'routes')[0]
    res = find(routes, 'resolution')[0]
    assert res[1] == 'um', res
    k = 1000.0 * float(res[2])           # file units per mm
    wires, vias = [], []
    for net in find(find(routes, 'network_out')[0], 'net'):
        name = net[1]
        if name not in FMC:
            continue
        for w in find(net, 'wire'):
            if any(c[0] == 'type' and c[1] in ('protect', 'fix') for c in w if isinstance(c, list)):
                continue
            p = find(w, 'path')[0]
            width = float(p[2]) / k
            xy = [float(v) for v in p[3:] if not isinstance(v, list)]
            pts = [(round(xy[i] / k, 4), round(-xy[i + 1] / k, 4)) for i in range(0, len(xy), 2)]
            wires.append((name, p[1], width, pts))
        for v in find(net, 'via'):
            if any(isinstance(c, list) and c[0] == 'type' and c[1] in ('protect', 'fix') for c in v):
                continue
            vias.append((name, (round(float(v[2]) / k, 4), round(-float(v[3]) / k, 4))))
    return wires, vias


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
    gone = 0
    if os.path.exists(OWN):
        old = {tuple(k) for k in json.load(open(OWN))}
        for it in list(B.GetTracks()):
            if tuple(item_key(it)) in old:
                B.Delete(it)
                gone += 1
    return gone


def do_import():
    nets = B.GetNetsByName()
    gone = delete_own()
    have = {tuple(item_key(it)) for it in B.GetTracks()}
    wires, vias = ses_items()
    own = []
    for net, layer, w, pts in wires:
        for a, b in zip(pts, pts[1:]):
            if a == b:
                continue
            key = key_track(net, layer, a, b)
            if tuple(key) in have:
                continue
            tr = pcbnew.PCB_TRACK(B)
            tr.SetStart(V(*a))
            tr.SetEnd(V(*b))
            tr.SetWidth(MM(w))
            tr.SetLayer(B.GetLayerID(layer))
            tr.SetNet(nets[net])
            B.Add(tr)
            own.append(key)
    for net, p in vias:
        key = key_via(net, p)
        if tuple(key) in have:
            continue
        v = pcbnew.PCB_VIA(B)
        v.SetPosition(V(*p))
        v.SetWidth(MM(0.6))
        v.SetDrill(MM(0.3))
        v.SetNet(nets[net])
        B.Add(v)
        own.append(key)
    json.dump(sorted(own), open(OWN, 'w'), indent=0)
    pcbnew.SaveBoard(cf.PCB, B)
    print('deleted %d old, drew %d tracks + %d vias' %
          (gone, sum(k[0] == 'T' for k in own), sum(k[0] == 'V' for k in own)))


if __name__ == '__main__':
    {'export': export, 'run': run, 'import': do_import}.get(
        CMD, lambda: sys.exit(__doc__))()
