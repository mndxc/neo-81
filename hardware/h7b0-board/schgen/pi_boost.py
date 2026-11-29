"""Replace the Pi's PMID switch with a TPS61023 boost fed from SYS, in the EXISTING schematic.

Why (2026-11-28, REV1_SCOPE.md "Changes after the freeze"): the BQ25895's boost lives on PMID, so
the Pi's 5 V dropped out for ~30-40 ms on every USB plug/unplug while PMID switched between VBUS
and the boost, and the boost may also drive the USB-C VBUS pin. SYS has no such gap (NVDC power
path), so a separate boost from SYS gives the Pi a 5 V rail that rides through plug/unplug, and
the charger's OTG is never used.

Like add_testpoints.py, this edits the KiCad-edited sheets in place (sexp round-trips them):
  pi_5v.kicad_sch   - removes Q1, Q2, R12, R13, C33, the +5V PWR_FLAG and the old note, with the
                      stub wire and label/power symbol on each of their pins; adds U8 TPS61023,
                      L3, C40-C43, R25, R26 and a new note.
  charger.kicad_sch - removes C31 (PMID needs >= 8.2 uF without OTG, Table 6-1) and updates the
                      PMID / OTG lines of the sheet note.
Run once from hardware/h7b0-board/:  python3 -I schgen/pi_boost.py   (refuses if U8 exists)
"""
import glob, os, re, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import schlib
from schlib import Sheet, G, GLOBALS, NS, r4, rot
from sexp import parse, dump, find, find1, pins as lib_pins
from build import cap, res, notes
from parts import P, info, FP

BOARD = schlib.HW + '/h7b0-board'
GLOBALS.update(['SYS', 'PI_EN', 'PMID', 'CHG_OTG'])
LCSCDS = 'https://www.lcsc.com/datasheet/'
J = 'https://www.lcsc.com/datasheet/lcsc_datasheet_'
P.update({
    'C919459': ('TPS61023DRLR', 'Texas Instruments', 'https://www.ti.com/lit/ds/symlink/tps61023.pdf'),
    'C23192': ('0603WAF5103T5E', 'UNI-ROYAL', LCSCDS + 'C23192.pdf'),
    'C23231': ('0603WAF6802T5E', 'UNI-ROYAL', LCSCDS + 'C23231.pdf'),
    'C1603': ('CL10B221KB8NNNC', 'Samsung Electro-Mechanics', LCSCDS + 'C1603.pdf'),
})

PI_REMOVE = ['Q1', 'Q2', 'R12', 'R13', 'C33']
PI_NOTE = [
    'Pi 5 V: U8 TPS61023 boost from SYS (BOM_DRAFT block 4; changed 2026-11-28).',
    '- SYS has no gap on USB plug/unplug (NVDC power path: the BATFET carries SYS when VBUS',
    '  goes), so +5V rides through. The old PMID switch dropped out ~30-40 ms each time.',
    '- EN = PI_EN (PB0); R14 keeps the Pi OFF while the MCU is in reset. Shutdown = true',
    '  disconnect (0.1 uA typ / 0.2 uA max, SLVSF14B 6.5): no back-feed, no standby drain.',
    '- VOUT = 0.595 V x (1 + R25/R26) = 0.595 x (1 + 510k/68k) = 5.06 V typ;',
    '  4.84-5.28 V worst case (VREF 580-610 mV PWM, 1 % resistors).',
    '- L3 1 uH (same part as L1, Isat 5.7 A): peak ~3.6 A at 1.5 A out from 3.0 V (L -30 %).',
    '- C40 10 uF at VIN; C41 + C42 2 x 22 uF 25 V at VOUT (effective 4-1000 uF);',
    '  C43 220 pF feed-forward across R25 (fz ~1.4 kHz, TI 8.2.2.4: for > 40 uF incl. the Pi).',
    '- TI typical application 8.2: Li-ion -> 5 V 1.5 A, 1 uH, 10 uF in, 2 x 22 uF out.',
    '- J5 (copper only): 1-2 +5V -> Pi header pins 2/4; 3-4 GND -> pins 6/9;',
    '  5 PI_RXD_J -> Pi pin 10 (GPIO15 RXD), from PA2 USART2_TX;',
    '  6 PI_TXD_J -> Pi pin 8 (GPIO14 TXD), into PA3 USART2_RX. 3.3 V logic both sides.',
    'OPEN DECISION 12 (Pi link): wired default = UART only on a 1 x 6 pad row.',
]
CHG_OLD = ('- OTG (pin 8) <- PB7 (CHG_OTG), R7 100k pull-down. Boost runs only if OTG pin high\\n'
           '  AND OTG_CONFIG = 1 (default 1, restored by the watchdog) AND no VBUS.\\n'
           '- PMID = 5 V for the Pi: VBUS through the RBFET when USB is in, the boost on\\n'
           '  battery. C19 + C30 + C31 = 66 uF nominal (PMID min 40 uF for <= 2.4 A boost,\\n'
           '  60 uF for 3.1 A; Table 6-1). 25 V parts: PMID sees VBUS.')
CHG_NEW = ('- OTG (pin 8) <- PB7 (CHG_OTG), R7 100k pull-down. The boost is NOT USED (since\\n'
           '  2026-11-28 the Pi has its own boost from SYS, Pi 5V sheet): firmware keeps PB7 low.\\n'
           '- PMID: C19 + C30 = 44 uF nominal, 25 V (PMID sees VBUS); without OTG the\\n'
           '  minimum is 8.2 uF (Table 6-1). C31 removed 2026-11-28.')
CHG_FW_OLD = ('Boost frequency: clear OTG_CONFIG, set BOOST_FREQ = 0 (1.5 MHz, less ripple in\\n'
              'L1), then set OTG_CONFIG (writes to BOOST_FREQ are ignored while it is set).')
CHG_FW_NEW = 'Boost: not used; keep the OTG pin (PB7) low.'


class AddSheet(Sheet):
    def uid(self):   # own namespace, so new UUIDs can't collide with build.py's or add_testpoints.py's
        self.n += 1
        return str(uuid.uuid5(NS, f'{self.fname}/piboost2026-11-28/{self.n}'))


def max_ref(prefix):
    n = 0
    for f in glob.glob(BOARD + '/*.kicad_sch'):
        for m in re.finditer(r'\(reference "%s(\d+)"\)' % re.escape(prefix), open(f).read()):
            n = max(n, int(m.group(1)))
    return n


def ref_of(e):
    for p in e:
        if isinstance(p, list) and p[:2] == ['property', 'Reference']:
            return p[2]


def at_of(e):
    a = find1(e, 'at')
    return (round(float(a[1]), 3), round(float(a[2]), 3))


def remove_part(tree, ref):
    """Remove symbol `ref`, the stub wire on each pin, and whatever sits at the stub's far end."""
    sym = next(s for s in find(tree, 'symbol') if ref_of(s) == ref)
    lib_id = find1(sym, 'lib_id')[1]
    a = find1(sym, 'at')
    X, Y, R = float(a[1]), float(a[2]), int(float(a[3]))
    lsym = next(s for s in find(find1(tree, 'lib_symbols'), 'symbol') if s[1] == lib_id)
    ends = set()
    for p in lib_pins(lsym):
        vx, vy = rot(p['x'], p['y'], R)
        ends.add((round(X + vx, 3), round(Y - vy, 3)))
    tree.remove(sym)
    far = set()
    for w in [e for e in tree if isinstance(e, list) and e and e[0] == 'wire']:
        pts = [(round(float(xy[1]), 3), round(float(xy[2]), 3)) for xy in find(find1(w, 'pts'), 'xy')]
        if pts[0] in ends or pts[1] in ends:
            far.add(pts[1] if pts[0] in ends else pts[0])
            tree.remove(w)
    gone = []
    for e in [e for e in tree if isinstance(e, list) and e and e[0] in ('label', 'global_label', 'no_connect', 'symbol')]:
        if e[0] == 'symbol' and not str(find1(e, 'lib_id')[1]).startswith('power:'):
            continue
        if at_of(e) in far | ends:
            gone.append(e[1] if e[0] != 'symbol' else find1(e, 'lib_id')[1])
            tree.remove(e)
    print(f'  removed {ref} ({lib_id}): {len(far)} stubs, {gone}')


def remove_flag(tree, net):
    """Remove a PWR_FLAG whose stub wire ends at a label/power symbol of `net`."""
    for fl in [s for s in find(tree, 'symbol') if find1(s, 'lib_id')[1] == 'power:PWR_FLAG']:
        p = at_of(fl)
        for w in [e for e in tree if isinstance(e, list) and e and e[0] == 'wire']:
            pts = [(round(float(xy[1]), 3), round(float(xy[2]), 3)) for xy in find(find1(w, 'pts'), 'xy')]
            if p in pts:
                q = pts[1] if pts[0] == p else pts[0]
                tgt = [e for e in tree if isinstance(e, list) and e and e[0] == 'symbol'
                       and str(find1(e, 'lib_id')[1]) == 'power:' + net and at_of(e) == q]
                if tgt:
                    for e in [fl, w] + tgt:
                        tree.remove(e)
                    print(f'  removed PWR_FLAG on {net}')
                    return
    raise SystemExit(f'no PWR_FLAG on {net}')


def splice(sh, tree):
    libs = find1(tree, 'lib_symbols')
    have = {s[1] for s in find(libs, 'symbol')}
    for k in sorted(sh.libs):
        if k not in have:
            libs.append(sh.libs[k])
    sh.junctions()
    i = next(i for i, e in enumerate(tree) if isinstance(e, list) and e and e[0] == 'embedded_fonts')
    tree[i:i] = sh.items


def replace_text(tree, old, new):
    for t in [e for e in tree if isinstance(e, list) and e and e[0] == 'text']:
        raw = t[1].replace('\n', '\\n')
        if old in raw:
            t[1] = raw.replace(old, new).replace('\\n', '\n')
            return
    raise SystemExit('text not found: ' + old[:50])


def pi_sheet():
    path = f'{BOARD}/pi_5v.kicad_sch'
    tree = parse(open(path).read())
    for r in PI_REMOVE:
        remove_part(tree, r)
    remove_flag(tree, '+5V')
    old = [t for t in tree if isinstance(t, list) and t and t[0] == 'text' and t[1].startswith('PMID (BQ25895) is 5 V')]
    assert len(old) == 1
    tree.remove(old[0])
    sh = AddSheet('Pi 5V', 'pi_5v.kicad_sch', '')
    sh.part('Neo81:TPS61023DRLR', 'U8', 'TPS61023DRLR', 60, 32,
            nets={'VIN': 'SYS', 'EN': 'PI_EN', 'SW': 'SW_5V', 'VOUT': '+5V', 'FB': 'FB_5V', 'GND': 'GND'},
            fp='Package_TO_SOT_SMD:SOT-563', **info('C919459'))
    sh.two('Device:L', 'L3', '1uH 4.7A', 60, 20, 'SYS', 'SW_5V', orient='h',
           fp='Inductor_SMD:L_Changjiang_FNR4030S', **info('C167865'))
    cap(sh, 'C40', '10uF 10V', 'C19702', 'C0603', 44, 34, 'SYS', 'GND')
    cap(sh, 'C41', '22uF 25V', 'C45783', 'C0805', 80, 34, '+5V', 'GND')
    cap(sh, 'C42', '22uF 25V', 'C45783', 'C0805', 86, 34, '+5V', 'GND')
    res(sh, 'R25', '510k', 'C23192', 74, 46, '+5V', 'FB_5V')
    res(sh, 'R26', '68k', 'C23231', 74, 56, 'FB_5V', 'GND')
    cap(sh, 'C43', '220pF 50V', 'C1603', 'C0603', 80, 46, '+5V', 'FB_5V')
    notes(sh, 5, 70, PI_NOTE)
    splice(sh, tree)
    open(path, 'w').write(dump(tree) + '\n')
    print('pi_5v.kicad_sch: added U8, L3, C40-C43, R25, R26')


def charger_sheet():
    path = f'{BOARD}/charger.kicad_sch'
    tree = parse(open(path).read())
    remove_part(tree, 'C31')
    replace_text(tree, CHG_OLD, CHG_NEW)
    replace_text(tree, CHG_FW_OLD, CHG_FW_NEW)
    open(path, 'w').write(dump(tree) + '\n')
    print('charger.kicad_sch: removed C31, note updated')


def main():
    for r in ('C40', 'C41', 'C42', 'C43', 'R25', 'R26', 'L3'):
        if max_ref(r[0]) >= int(r[1:]):
            raise SystemExit(f'{r} is already used: pick free references')
    if max_ref('U') >= 8:
        raise SystemExit('U8 already exists: the boost was added already')
    schlib._pwr_counter[0] = max_ref('#PWR')
    pi_sheet()
    charger_sheet()


main()
