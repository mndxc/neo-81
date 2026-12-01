#!/usr/bin/env python3
"""Stages 6-8: QUADSPI, the keypad matrix and everything else, routed by Freerouting.

Same export/run/import pattern as route/route_fmc_fr.py (stage 5), which this
copies. Run with KiCad's Python from hardware/h7b0-board, the board closed in KiCad:
  KPY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
  $KPY route/route_rest_fr.py export DIR [--sets=qspi,rest] [options]   # board -> DIR/rest.dsn
  $KPY route/route_rest_fr.py run DIR                                   # Freerouting -> DIR/rest.ses
  $KPY route/route_rest_fr.py import SES --set=qspi [--board=PCB]       # SES -> board, one net set
then refill zones and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

DIR is a scratch folder (one per Freerouting variant, so up to three runs can
go in parallel); only `import` writes a board, and only the one named by
--board (default: the real board). The SES on the real board is committed as
route/rest_<set>.ses.

Net sets (each set's copper is listed in route/route_rest_fr.<set>.own.json,
and a re-import deletes exactly that first, so `import` is re-runnable):
  qspi  stage 6: QSPI_* (U1 -> U5 and the test pads)
  rest  stages 7-8: keypad matrix, I2C, charger lines, CC, Pi, VBAT sense,
        J7 spares, GND/+3V3 pads still off the planes
export routes the sets named by --sets (default both) and keeps every other
net's copper as protected obstacles; it exports the board as it was before
those sets were imported (their own copper is removed in memory first).

Options (export), each from a failure seen on a run (ROUTING_PLAN stage 8 table):
  --in3=plane    In3 is the +3V3 plane (layer type power): no new In3 tracks,
                 +3V3 pads reach it through vias, as GND pads reach In1/In4
  --in3=signal   In3 routable (cost x2), +3V3 plane dropped from the DSN and
                 the +3V3 pins stripped (they need hand stubs), stage 5's In3
                 keepouts kept
  --fcu=COST     F.Cu routable at this cost (0 = off); its tracks stay out of
                 the key contact areas (mask opening + KEY_WEB)
  --reserve=...  extra keepouts, see EXTRA below

Freerouting: the native CLI build (v2.6.0) in ../../_reference/tools/freerouting/.
"""
import json
import math
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ARGS = sys.argv[1:]
CMD = ARGS[0] if ARGS else ''
POS = [a for a in ARGS[1:] if not a.startswith('--')]
OPT = dict((a[2:].split('=', 1) + [''])[:2] for a in ARGS[1:] if a.startswith('--'))
sys.argv = sys.argv[:1]
import pcbnew  # noqa: E402

MM, mm = pcbnew.FromMM, pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))
FREEROUTING = os.path.normpath(os.path.join(HERE, '../../../_reference/tools/freerouting/freerouting-cli'))
PCB = 'h7b0-board.kicad_pcb'

QSPI = ['QSPI_CLK', 'QSPI_NCS', 'QSPI_IO0', 'QSPI_IO1', 'QSPI_IO2', 'QSPI_IO3']
KEYPAD = ['KeyCol%d' % i for i in range(1, 6)] + ['KeyRow%d' % i for i in range(1, 11)]
STAGE8 = ['/Charger/REGN', '/Charger/STAT', '/Charger/STAT_LED', '/Charger/TS',
          '/MCU/PA15', '/MCU/PA4', '/MCU/PA5', '/MCU/PA6', '/MCU/PA7', '/MCU/PA8_MCO1',
          '/MCU/PB1', '/MCU/PB15', '/MCU/PB4', '/MCU/PC11', '/MCU/PC12', '/MCU/PC2_C',
          '/MCU/PC3_C', '/MCU/PD2', '/MCU/PD3', '/Pi 5V/PI_RXD_J', '/Pi 5V/PI_TXD_J',
          '/USB-C/CC1', '/USB-C/CC2', 'BL_EN', 'CC1_ADC', 'CC2_ADC', 'CHG_INT', 'CHG_OTG',
          'I2C1_SCL', 'I2C1_SDA', 'KEY_POWER', 'PI_EN', 'PI_RXD', 'PI_TXD', 'QON',
          'VBAT', 'VBAT_SENSE', 'GND', '+3V3']
FMC = ['DB%d' % i for i in range(16)] + ['RDX', 'TE', 'DCX', 'RESX', 'CSX', 'WRX']
# 'fmc' (escalation 5): the stage 5 U1-side FMC copper, re-routed together with stage 8
# 'j7': the J7 spares that still fit (escalation 3, 2026-12-01: the other 8 are no-connects)
J7 = ['/MCU/PA7', '/MCU/PA15', '/MCU/PB1', '/MCU/PB4', '/MCU/PC11', '/MCU/PC12', '/MCU/PD2']
SETS = {'qspi': QSPI, 'rest': KEYPAD + STAGE8, 'fmc': FMC, 'j7': J7}
# pins left out of the routing: stage 9 items
SKIP_PINS = {'J4-MP@1', 'J4-MP'}   # J4's mounting pads (GND): the right one is stage 9; the left is done
STRIP_BAND = (140.0, 105.8, 159.6, 108.1)
SCREW = (127.5, 52.1, 2.4)
WRX_CLR = 0.4
IN3_KEEP = (116.0, 72.5, 135.0, 80.0)      # stage 5: In3 under U1's bottom row (+3V3 islands)
IN3_CORRIDOR = (129.8, 60.0, 131.8, 80.0)
IN3_EAST = (133.6, 52.0, 137.9, 72.0)


def set_names(arg):
    return [s for s in arg.split(',') if s]


def own_path(name):
    return os.path.join(HERE, 'route_rest_fr.%s.own.json' % name)


# ------------------------------------------------------------------ export
def um(x, y):
    return '%.1f %.1f' % (x * 1000, -y * 1000)


def poly(kind, layer, pts):
    pts = list(pts) + [pts[0]]
    return '    (%s "" (polygon %s 0  %s))\n' % (kind, layer, '  '.join(um(*p) for p in pts))


def circle_pts(cx, cy, r, n=24):
    r /= math.cos(math.pi / n)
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
    ex, ey = (bx - ax) / d * hw, (by - ay) / d * hw
    return [(ax - ex + nx, ay - ey + ny), (bx + ex + nx, by + ey + ny),
            (bx + ex - nx, by + ey - ny), (ax - ex - nx, ay - ey - ny)]


# Extra keepouts by name (--reserve=a,b): each fixes one failure seen on a run
EXTRA = {
}


def keepouts(cf, B, in3):
    s = ''
    fcu = float(OPT.get('fcu', '1.5'))
    for f in B.GetFootprints():
        r = f.GetReference()
        if r.startswith('SW'):
            for g in f.GraphicalItems():
                if g.GetLayerName() == 'F.Mask' and g.GetShape() == pcbnew.SHAPE_T_CIRCLE:
                    c = g.GetCenter()
                    pts = circle_pts(mm(c.x), mm(c.y), mm(g.GetRadius()) + cf.KEY_WEB)
                    s += poly('via_keepout', 'F.Cu', pts)
                    if fcu:
                        # F.Cu tracks: the contact area is bare ENIG, so foreign
                        # copper there would be shorted by the carbon pill
                        s += poly('wire_keepout', 'F.Cu', pts)
            continue
        if r == 'U1':
            continue
        cy = f.GetCourtyard(f.GetLayer())
        if not cy.OutlineCount():
            continue
        small = pcbnew.SHAPE_POLY_SET(cy)
        small.Deflate(MM(cf.VIA_R), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, cf.ERR)
        for pts in outline_pts(small):
            if len(pts) >= 3:
                s += poly('via_keepout', 'F.Cu', pts)
    s += poly('keepout', 'signal', rect_pts(*cf.CRYSTAL_BOX))
    s += poly('via_keepout', 'F.Cu', rect_pts(*STRIP_BAND))
    s += poly('wire_keepout', 'B.Cu', circle_pts(*SCREW))
    s += poly('via_keepout', 'F.Cu', circle_pts(*SCREW))
    if in3 == 'signal':
        for box in (IN3_KEEP, IN3_CORRIDOR, IN3_EAST):
            s += poly('wire_keepout', 'In3.Cu', rect_pts(*box))
    # Power pours on B.Cu/In2/In3 (PWR_*): KiCad exports them as planes, which
    # Freerouting routes straight through (it expects planes to be refilled),
    # so foreign tracks cut VBUS/PMID apart on the first runs (s1p5). Each
    # pour's fill, 0.2 mm larger, becomes a keepout. The big PLANE_* fills
    # (In1/In4 GND, In3 +3V3) stay planes.
    for z in B.Zones():
        if z.GetIsRuleArea() or z.GetZoneName().startswith('PLANE_'):
            continue
        for L in z.GetLayerSet().CuStack():
            fill = pcbnew.SHAPE_POLY_SET(z.GetFilledPolysList(L))
            if not fill.OutlineCount():
                continue
            fill.Inflate(MM(0.2), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, cf.ERR)
            for pts in outline_pts(fill):
                s += poly('keepout', B.GetLayerName(L), pts)
    if 'fmc' in set_names(OPT.get('sets', '')):
        # stage 5's rule: the FMC reaches J4 only through the strip vias; without this
        # Freerouting wires straight into J4's pads from the north on B.Cu
        s += poly('wire_keepout', 'B.Cu', rect_pts(132.0, 92.0, 161.0, 98.2))
    for name in set_names(OPT.get('reserve', '')):
        for kind, layer, pts in EXTRA[name]:
            s += poly(kind, layer, pts)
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


def export():
    import check_fanout as cf          # loads the real board
    B = cf.B
    out = POS[0]
    os.makedirs(out, exist_ok=True)
    sets = set_names(OPT.get('sets', 'qspi,rest'))
    route = set(n for s in sets for n in SETS[s])
    in3 = OPT.get('in3', 'plane')
    fcu = float(OPT.get('fcu', '1.5'))
    if in3 == 'signal':
        route.discard('+3V3')
    if 'only' in OPT:                   # diagnostics: route just the nets matching this regex
        route = {n for n in route if re.match(OPT['only'], n)}
    for s in sets:
        delete_own(B, s)
    if 'fmc' in sets:
        # escalation 5: drop stage 5's Freerouting copper (route_fmc_fr.own.json) in memory;
        # the J4 end (route_fmc.py: stubs, strip vias, NWE) stays
        n = delete_own(B, 'fmc', os.path.join(HERE, 'route_fmc_fr.own.json'))
        print('unlocked %d stage 5 FMC items' % n)
    raw = os.path.join(out, 'full.dsn')
    if not pcbnew.ExportSpecctraDSN(B, raw):
        sys.exit('Specctra export failed')
    t = open(raw).read()

    layers = {'F.Cu': fcu > 0, 'In1.Cu': False, 'In2.Cu': True, 'In3.Cu': in3 == 'signal',
              'In4.Cu': False, 'B.Cu': True}
    power = ['In1.Cu', 'In4.Cu'] + (['In3.Cu'] if in3 == 'plane' else [])
    for lay in power:
        t = t.replace('(layer %s\n      (type signal)' % lay, '(layer %s\n      (type power)' % lay, 1)
    direc = {'F.Cu': 'horizontal', 'In2.Cu': 'horizontal', 'In3.Cu': 'vertical', 'B.Cu': 'vertical'}
    cost = {'F.Cu': (fcu, fcu * 1.5), 'In3.Cu': (2.0, 3.0)}
    rules = ''.join(LAYER_RULE % ((l, 'on' if layers[l] else 'off', direc.get(l, 'horizontal'))
                                  + cost.get(l, (1.0, 1.5)))
                    for l in ('F.Cu', 'In1.Cu', 'In2.Cu', 'In3.Cu', 'In4.Cu', 'B.Cu'))
    if in3 == 'signal':
        t, n = re.subn(r'    \(plane \+3V3 \(polygon In3\.Cu [^)]*\)\)\n', '', t)
        assert n == 1, n
    i = t.index('    (via "Via[0-5]_600:300_um"')
    t = t[:i] + keepouts(cf, B, in3) + AUTOROUTE % rules + t[i:]
    t, n = re.subn(r'\(via "Via\[0-5\]_600:300_um"[^)]*\)', '(via "Via[0-5]_600:300_um")', t, count=1)
    assert n == 1

    def strip_pins(m):
        name = m.group(1).strip('"')
        if name not in route:
            return m.group(0)[:m.start(2) - m.start(0)] + '(pins)'
        pins = [p for p in m.group(2)[len('(pins'):].split() if p not in SKIP_PINS]
        return m.group(0)[:m.start(2) - m.start(0)] + '(pins ' + ' '.join(pins) + ')'
    t, n = re.subn(r'\(net ("[^"]*"|\S+)\s*\n\s*(\(pins[^)]*)\)', strip_pins, t)
    assert n > 100, n
    t = re.sub(r'(\(class kicad_default [^(]*?)\bWRX\b', r'\1', t, count=1, flags=re.S)
    wrx = ('    (class FMC_WRX WRX\n      (circuit\n        (use_via "Via[0-5]_600:300_um")\n      )\n'
           '      (rule\n        (width 200)\n        (clearance %d)\n      )\n    )\n' % (WRX_CLR * 1000))
    i = t.index('  (wiring')
    j = t.rindex('  )\n', 0, i)
    t = t[:j] + wrx + t[j:]
    t = t.replace('(type route)', '(type protect)')
    open(os.path.join(out, 'rest.dsn'), 'w').write(t)
    open(os.path.join(out, 'opts.txt'), 'w').write(' '.join(ARGS[1:]) + '\n')
    os.remove(raw)
    print('wrote', os.path.join(out, 'rest.dsn'), 'nets', len(route))


def run():
    out = POS[0]
    dsn = os.path.join(out, 'rest.dsn')
    ses = os.path.join(out, 'rest.ses')
    with open(os.path.join(out, 'run.log'), 'w') as log:
        subprocess.run([FREEROUTING, '-de', dsn, '-do', ses, '--router.autorouter.max_passes=%s' % OPT.get('passes', '40'),
                        '--router.optimizer.enabled=false',
                        # stagnation starts 6 fallback strategies (~10 min each, rarely better) and
                        # the SES is only written after them; reaching max_passes writes it at once
                        '--router.autorouter.stagnation_pass_limit=%s' % OPT.get('stagnation', '1000')],
                       stdout=log, stderr=subprocess.STDOUT, check=True)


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


def ses_items(ses, nets):
    root = sexpr(open(ses).read())
    routes = find(root, 'routes')[0]
    res = find(routes, 'resolution')[0]
    assert res[1] == 'um', res
    k = 1000.0 * float(res[2])
    wires, vias = [], []
    for net in find(find(routes, 'network_out')[0], 'net'):
        name = net[1]
        if name not in nets:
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


def delete_own(B, name, own=None):
    own = own or own_path(name)
    gone = 0
    if os.path.exists(own):
        old = {tuple(k) for k in json.load(open(own))}
        for it in list(B.GetTracks()):
            if tuple(item_key(it)) in old:
                B.Delete(it)
                gone += 1
    return gone


def do_import():
    ses = POS[0]
    name = OPT['set']
    board = OPT.get('board', PCB)
    real = os.path.abspath(board) == os.path.abspath(PCB)
    own_file = own_path(name) if real else board + '.%s.own.json' % name
    B = pcbnew.LoadBoard(board)
    nets = B.GetNetsByName()
    gone = delete_own(B, name, own_file)
    if name == 'fmc':
        # escalation 5: this set replaces stage 5's Freerouting copper (route_fmc_fr.py);
        # on the real board that script's ownership file is emptied, so it owns nothing now
        old5 = os.path.join(HERE, 'route_fmc_fr.own.json')
        gone += delete_own(B, 'fmc', old5)
        if real and os.path.exists(old5):
            json.dump([], open(old5, 'w'))
    have = {tuple(item_key(it)) for it in B.GetTracks()}
    wires, vias = ses_items(ses, set(SETS[name]))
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
            tr.SetWidth(MM(max(w, 0.127)))     # Freerouting necks down to 0.12; board minimum 0.127
            tr.SetLayer(B.GetLayerID(layer))
            tr.SetNet(nets[net])
            B.Add(tr)
            own.append(key)
            have.add(tuple(key))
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
        have.add(tuple(key))
    json.dump(sorted(own), open(own_file, 'w'), indent=0)
    if real:
        shutil.copy(ses, os.path.join(HERE, 'rest_%s.ses' % name))
    pcbnew.SaveBoard(board, B)
    print('deleted %d old, drew %d tracks + %d vias' %
          (gone, sum(k[0] == 'T' for k in own), sum(k[0] == 'V' for k in own)))


if __name__ == '__main__':
    {'export': export, 'run': run, 'import': do_import}.get(
        CMD, lambda: sys.exit(__doc__))()
