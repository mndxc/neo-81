"""Tiny KiCad 10 schematic writer: parts connect by stub wire + label/power symbol/no-connect.

Coordinates passed to the API are in grid units of 2.54 mm. Every visible pin of every
part must be assigned a net (or 'NC'); unassigned pins raise, so nothing is left floating
by accident. The intended netlist is recorded so check.py can compare it with KiCad's.
"""
import copy, json, math, os, re, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import Sym, dump, find, find1, get_symbol, pins as lib_pins, LIBDIR

G = 2.54
PROJECT = 'h7b0-board'
HW = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
PROJLIBS = {
    'Neo81': HW + '/libs/Neo81.kicad_sym',
    'JP-USB-C': HW + '/libs/JP-USB-C.kicad_sym',
    'EasyEDA': HW + '/libs/EasyEDA.kicad_sym',
}
NS = uuid.UUID('6b3f2b1e-6f0e-4a59-9d4f-0a2b81e1c0de')
ROOT_UUID = str(uuid.uuid5(NS, 'root'))

POWER = {'GND': 'power:GND', '+3V3': 'power:+3V3', 'VBUS': 'power:VBUS', '+5V': 'power:+5V'}
GLOBALS = set()          # filled by build.py
_pwr_counter = [0]
_flg_counter = [0]
INTENDED = {}            # (ref, pin) -> net key
ALLREFS = {}


def r4(v):
    return round(v + 0.0, 4)


def S(x):
    return Sym(x)


def eff(size=1.27, justify=None, hide=False):
    e = [S('effects'), [S('font'), [S('size'), size, size]]]
    if justify:
        e.append([S('justify')] + [S(j) for j in justify.split()])
    if hide:
        e.append([S('hide'), S('yes')])
    return e


def libfile(lib):
    return PROJLIBS.get(lib) or f'{LIBDIR}/{lib}.kicad_sym'


def load(lib_id):
    lib, name = lib_id.split(':', 1)
    return get_symbol(libfile(lib), name)


def rot(vx, vy, R):
    a = math.radians(R)
    c, s = round(math.cos(a)), round(math.sin(a))
    return vx * c - vy * s, vx * s + vy * c


DIRV = {0: (1, 0), 90: (0, -1), 180: (-1, 0), 270: (0, 1)}   # Y-up angle -> schematic step


class Sheet:
    def __init__(self, name, fname, title, paper='A4', page='2', comments=()):
        self.name, self.fname, self.title, self.paper, self.page = name, fname, title, paper, page
        self.comments = comments
        self.uuid_file = str(uuid.uuid5(NS, 'file/' + fname))
        self.uuid_sheet = str(uuid.uuid5(NS, 'sheet/' + fname))
        self.items = []
        self.libs = {}
        self.wires = []
        self.n = 0

    # ---------- helpers ----------
    def uid(self):
        self.n += 1
        return str(uuid.uuid5(NS, f'{self.fname}/{self.n}'))

    def path(self):
        return f'/{ROOT_UUID}/{self.uuid_sheet}'

    def uselib(self, lib_id):
        if lib_id not in self.libs:
            s = copy.deepcopy(load(lib_id))
            s[1] = lib_id
            self.libs[lib_id] = s
        return self.libs[lib_id]

    def wire(self, a, b):
        if a == b:
            return
        self.wires.append((a, b))
        self.items.append([S('wire'), [S('pts'), [S('xy'), r4(a[0]), r4(a[1])], [S('xy'), r4(b[0]), r4(b[1])]],
                           [S('stroke'), [S('width'), 0], [S('type'), S('default')]], [S('uuid'), self.uid()]])

    def netkey(self, net):
        if net in POWER or net in GLOBALS:
            return net
        return f'/{self.name}/{net}'

    # ---------- terminals ----------
    def terminal(self, net, p, o):
        """Attach net at point p; o = outward angle (Y-up degrees) the terminal extends to."""
        x, y = p
        if net == 'NC':
            self.items.append([S('no_connect'), [S('at'), r4(x), r4(y)], [S('uuid'), self.uid()]])
            return
        if net in POWER:
            self.power(POWER[net], p, o)
            return
        just = 'left' if o in (0, 90) else 'right'
        if net in GLOBALS:
            self.items.append([S('global_label'), net, [S('shape'), S('passive')], [S('at'), r4(x), r4(y), o],
                               [S('fields_autoplaced'), S('yes')], eff(justify=just), [S('uuid'), self.uid()],
                               [S('property'), 'Intersheetrefs', '${INTERSHEET_REFS}', [S('at'), r4(x), r4(y), 0],
                                eff(justify=just, hide=True)]])
        else:
            self.items.append([S('label'), net, [S('at'), r4(x), r4(y), o], [S('fields_autoplaced'), S('yes')],
                               eff(justify=just + ' bottom'), [S('uuid'), self.uid()]])

    def power(self, lib_id, p, o, flag=False):
        sym = self.uselib(lib_id)
        pp = lib_pins(sym)[0]
        R = int((o - pp['rot']) % 360)
        if flag:
            _flg_counter[0] += 1
            ref = '#FLG%02d' % _flg_counter[0]
        else:
            _pwr_counter[0] += 1
            ref = '#PWR%03d' % _pwr_counter[0]
        val = lib_id.split(':')[1]
        dx, dy = DIRV[o]
        tx, ty = p[0] + dx * 3.2, p[1] + dy * 3.2
        props = [
            self.prop('Reference', ref, p, hide=True),
            self.prop('Value', val, (tx, ty), justify=None),
            self.prop('Footprint', '', p, hide=True),
            self.prop('Datasheet', '', p, hide=True),
            self.prop('Description', '', p, hide=True),
        ]
        self.items.append([S('symbol'), [S('lib_id'), lib_id], [S('at'), r4(p[0]), r4(p[1]), R], [S('unit'), 1],
                           [S('body_style'), 1], [S('exclude_from_sim'), S('no')], [S('in_bom'), S('no')],
                           [S('on_board'), S('yes')], [S('in_pos_files'), S('no')], [S('dnp'), S('no')],
                           [S('uuid'), self.uid()]] + props +
                          [[S('pin'), pp['num'], [S('uuid'), self.uid()]],
                           [S('instances'), [S('project'), PROJECT, [S('path'), self.path(), [S('reference'), ref], [S('unit'), 1]]]]])

    def flag(self, net, x, y, o=270):
        """PWR_FLAG at grid (x, y) with the net attached one grid step in direction o."""
        p = (x * G, y * G)
        self.power('power:PWR_FLAG', p, (o + 180) % 360, flag=True)
        dx, dy = DIRV[o]
        q = (p[0] + dx * G, p[1] + dy * G)
        self.wire(p, q)
        self.terminal(net, q, o)

    def prop(self, name, val, p, hide=False, justify=None, size=1.27, angle=0):
        e = [S('property'), name, val, [S('at'), r4(p[0]), r4(p[1]), angle], [S('show_name'), S('no')],
             [S('do_not_autoplace'), S('no')]]
        if hide:
            e.append([S('hide'), S('yes')])
        e.append(eff(size=size, justify=justify))
        return e

    def text(self, s, x, y, size=1.27):
        self.items.append([S('text'), s, [S('exclude_from_sim'), S('no')], [S('at'), r4(x * G), r4(y * G), 0],
                           eff(size=size, justify='left top'), [S('uuid'), self.uid()]])

    # ---------- parts ----------
    def part(self, lib_id, ref, value, x, y, rot_=0, nets=None, fp=None, ds=None, lcsc='', mpn='', mfr='',
             dnp=False, bom=True, pos=True, stub=1, groups=(), fieldpos=None, desc=None):
        nets = dict(nets or {})
        sym = self.uselib(lib_id)
        X, Y = x * G, y * G
        lp = lib_pins(sym)
        # resolve pin endpoints
        pins = []
        for p in lp:
            if p['unit'] not in (0, 1):
                raise ValueError(f'{ref}: multi-unit symbol not supported')
            vx, vy = rot(p['x'], p['y'], rot_)
            end = (r4(X + vx), r4(Y - vy))
            o = int((p['rot'] + 180 + rot_) % 360)
            pins.append(dict(p, end=end, o=o))
        # map keys (number or name) -> pins
        assigned = {}
        for key, net in nets.items():
            hit = [p for p in pins if p['num'] == key] or [p for p in pins if p['name'] == key and not p['hidden']]
            if not hit:
                raise KeyError(f'{ref}: no pin {key}')
            for p in hit:
                assigned[p['num']] = net
        grouped = {}
        for keys, net, o in groups:
            hit = []
            for key in keys:
                h = [p for p in pins if p['num'] == key] or [p for p in pins if p['name'] == key and not p['hidden']]
                if not h:
                    raise KeyError(f'{ref}: no pin {key}')
                hit += h
            for p in hit:
                assigned[p['num']] = net
                grouped[p['num']] = (net, o, tuple(hit))
        # hidden stacked pins inherit from a visible pin at the same spot
        for p in pins:
            if p['num'] in assigned:
                continue
            if p['hidden']:
                if p['type'] == 'no_connect':
                    INTENDED[(ref, p['num'])] = 'NC'
                    continue
                twin = [q for q in pins if q['end'] == p['end'] and q['num'] in assigned]
                if twin:
                    assigned[p['num']] = assigned[twin[0]['num']]
                    continue
            raise ValueError(f'{ref}: pin {p["num"]} ({p["name"]}) not assigned')
        if ref in ALLREFS:
            raise ValueError('duplicate ref ' + ref)
        ALLREFS[ref] = self.name
        for num, net in assigned.items():
            INTENDED[(ref, num)] = 'NC' if net == 'NC' else self.netkey(net)
        # draw connections
        done_groups = set()
        drawn_points = set()
        for p in pins:
            if p['num'] not in assigned or p['hidden']:
                continue
            if p['end'] in drawn_points:
                continue
            drawn_points.add(p['end'])
            net = assigned[p['num']]
            if net == 'NC':
                self.terminal('NC', p['end'], p['o'])
                continue
            if p['num'] in grouped:
                gnet, go, hit = grouped[p['num']]
                gkey = tuple(q['num'] for q in hit)
                if gkey in done_groups:
                    continue
                done_groups.add(gkey)
                vis = []
                for q in hit:
                    if q['hidden'] or q['end'] in [v['end'] for v in vis]:
                        continue
                    vis.append(q)
                ends = []
                for q in vis:
                    dx, dy = DIRV[q['o']]
                    e = (r4(q['end'][0] + dx * G * stub), r4(q['end'][1] + dy * G * stub))
                    self.wire(q['end'], e)
                    drawn_points.add(q['end'])
                    ends.append(e)
                ends = sorted(set(ends))
                for a, b in zip(ends, ends[1:]):
                    self.wire(a, b)
                # terminal from the extreme end in direction go
                dx, dy = DIRV[go]
                start = max(ends, key=lambda e: (e[0] * dx + e[1] * dy, -e[0], -e[1]))
                t = (r4(start[0] + dx * G), r4(start[1] + dy * G))
                self.wire(start, t)
                self.terminal(gnet, t, go)
                continue
            dx, dy = DIRV[p['o']]
            e = (r4(p['end'][0] + dx * G * stub), r4(p['end'][1] + dy * G * stub))
            self.wire(p['end'], e)
            self.terminal(net, e, p['o'])
        # properties
        base = {pr[1]: pr for pr in find(sym, 'property')}
        def lpos(name):
            pr = base.get(name)
            if not pr:
                return (X, Y), None
            at = find1(pr, 'at')
            vx, vy = rot(float(at[1]), float(at[2]), 0)
            j = find1(find1(pr, 'effects') or [], 'justify')
            return (X + vx, Y - vy), (' '.join(str(t) for t in j[1:]) if j else None)
        two_pin = len([p for p in lp if not p['hidden']]) == 2
        if fieldpos:
            refp, valp, rj = fieldpos
            refp = (refp[0] * G, refp[1] * G); valp = (valp[0] * G, valp[1] * G)
        elif two_pin and rot_ in (0, 180):
            refp, valp, rj = (X + 2.54, Y - 1.27), (X + 2.54, Y + 1.27), 'left'
        elif two_pin:
            refp, valp, rj = (X, Y - 2.54), (X, Y + 2.54), None
        else:
            refp, rj = lpos('Reference')
            valp, _ = lpos('Value')
        if fp is None:
            fp = base['Footprint'][2] if 'Footprint' in base else ''
        if ds is None:
            ds = base['Datasheet'][2] if 'Datasheet' in base else '~'
        if desc is None:
            desc = base['Description'][2] if 'Description' in base else ''
        vj = rj
        if not fieldpos and not two_pin:
            _, vj = lpos('Value')
        fa = 90 if rot_ in (90, 270) else 0
        props = [
            self.prop('Reference', ref, refp, justify=rj, angle=fa),
            self.prop('Value', value, valp, justify=vj, angle=fa),
            self.prop('Footprint', fp, (X, Y), hide=True),
            self.prop('Datasheet', ds or '~', (X, Y), hide=True),
            self.prop('Description', desc, (X, Y), hide=True),
            self.prop('LCSC', lcsc, (X, Y), hide=True),
            self.prop('MPN', mpn, (X, Y), hide=True),
            self.prop('Manufacturer', mfr, (X, Y), hide=True),
        ]
        yn = lambda b: S('yes') if b else S('no')
        self.items.append([S('symbol'), [S('lib_id'), lib_id], [S('at'), r4(X), r4(Y), rot_], [S('unit'), 1],
                           [S('body_style'), 1], [S('exclude_from_sim'), S('no')], [S('in_bom'), yn(bom)],
                           [S('on_board'), S('yes')], [S('in_pos_files'), yn(pos)], [S('dnp'), yn(dnp)],
                           [S('uuid'), self.uid()]] + props +
                          [[S('pin'), p['num'], [S('uuid'), self.uid()]] for p in lp] +
                          [[S('instances'), [S('project'), PROJECT, [S('path'), self.path(), [S('reference'), ref], [S('unit'), 1]]]]])

    # 2-pin passive shorthand: v = vertical (pin 1 top), h = horizontal (pin 1 left)
    def two(self, lib_id, ref, value, x, y, n1, n2, orient='v', **kw):
        R = {'v': 0, 'h': 90, 'v180': 180, 'h270': 270}[orient]
        sym = self.uselib(lib_id)
        vis = [p for p in lib_pins(sym) if not p['hidden']]
        nums = sorted(p['num'] for p in vis)
        # Device:R/C/L/FerriteBead: pin 1 at top when R = 0; at R = 90 pin 1 is on the right side (CCW).
        # Normalise so n1 is always top/left.
        first, second = nums[0], nums[1]
        p1 = [p for p in vis if p['num'] == first][0]
        vx, vy = rot(p1['x'], p1['y'], R)
        if (orient.startswith('v') and vy < 0) or (orient.startswith('h') and vx > 0):
            n1, n2 = n2, n1
        self.part(lib_id, ref, value, x, y, R, nets={first: n1, second: n2}, **kw)

    def junctions(self):
        cnt = {}
        for a, b in self.wires:
            for q in (a, b):
                cnt[q] = cnt.get(q, 0) + 1
        for q, c in cnt.items():
            if c >= 3:
                self.items.append([S('junction'), [S('at'), q[0], q[1]], [S('diameter'), 0],
                                   [S('color'), 0, 0, 0, 0], [S('uuid'), self.uid()]])

    def render(self, root_extra=None):
        self.junctions()
        tb = [S('title_block'), [S('title'), self.title], [S('date'), '${ISSUE_DATE}'], [S('rev'), '${REVISION}'],
              [S('company'), 'Neo-81']]
        for i, c in enumerate(self.comments, 1):
            tb.append([S('comment'), i, c])
        doc = [S('kicad_sch'), [S('version'), 20260306], [S('generator'), 'eeschema'], [S('generator_version'), '10.0'],
               [S('uuid'), ROOT_UUID if root_extra is not None else self.uuid_file], [S('paper'), self.paper], tb,
               [S('lib_symbols')] + [self.libs[k] for k in sorted(self.libs)]]
        doc += self.items
        if root_extra is not None:
            doc += root_extra
        doc.append([S('embedded_fonts'), S('no')])
        return dump(doc) + '\n'


def sheet_symbol(sh, x, y, w=30, h=8):
    X, Y, W, H = x * G, y * G, w * G, h * G
    return [S('sheet'), [S('at'), X, Y], [S('size'), W, H], [S('exclude_from_sim'), S('no')], [S('in_bom'), S('yes')],
            [S('on_board'), S('yes')], [S('dnp'), S('no')], [S('fields_autoplaced'), S('yes')],
            [S('stroke'), [S('width'), 0.1524], [S('type'), S('solid')]], [S('fill'), [S('color'), 0, 0, 0, 0.0]],
            [S('uuid'), sh.uuid_sheet],
            [S('property'), 'Sheetname', sh.name, [S('at'), X, r4(Y - 0.7116), 0], eff(justify='left bottom')],
            [S('property'), 'Sheetfile', sh.fname, [S('at'), X, r4(Y + H + 0.5846), 0], eff(justify='left top')],
            [S('instances'), [S('project'), PROJECT, [S('path'), '/' + ROOT_UUID, [S('page'), sh.page]]]]]
