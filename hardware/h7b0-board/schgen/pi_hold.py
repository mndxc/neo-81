"""Add the Pi's power self-hold (R27 + J8 pad) to the EXISTING Pi 5V sheet, in place.

Why (2026-11-29, REV1_SCOPE.md "Changes after the freeze"; IC_GUIDE sec. 4): with the Pi now tested
on rev 1, any MCU reset (watchdog, brown-out, SWD flash, DFU) left PB0 floating and R14 turned U8,
and the Pi, off with no shutdown: SD-card corruption. The Pi now holds its own EN high through
R27 from one of its GPIOs (Raspberry Pi OS dtoverlay=gpio-poweroff, active_low: high while running,
low at the end of shutdown), so EN = PB0 OR (Pi GPIO via 10k). PB0 driven low overrides it
(force-off, 0.33 mA); PB0 high-Z (reset) leaves the Pi on; read as an input it shows EN.

  pi_5v.kicad_sch - adds R27 10k (PI_HOLD -> PI_EN) and J8, a 1-pad copper-only header pad for
                    PI_HOLD (Pi header pin 7, GPIO4), continuing J5's row; updates the sheet note.
Run once from hardware/h7b0-board/:  python3 -I schgen/pi_hold.py   (refuses if R27 or J8 exists)
"""
import glob, os, re, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import schlib
from schlib import Sheet, GLOBALS, NS
from sexp import parse, dump
from build import res
from sexp import find, find1

BOARD = schlib.HW + '/h7b0-board'
GLOBALS.update(['PI_EN'])

NOTE_OLD = ('- EN = PI_EN (PB0); R14 keeps the Pi OFF while the MCU is in reset. Shutdown = true\\n'
            '  disconnect (0.1 uA typ / 0.2 uA max, SLVSF14B 6.5): no back-feed, no standby drain.')
NOTE_NEW = ('- EN = PI_EN (PB0) OR PI_HOLD (Pi GPIO4 via R27 10k); R14 100k pulls it low. Cold start\\n'
            '  and reset: off until PB0 goes high. Once booted the Pi holds EN itself (gpio-poweroff,\\n'
            '  active low), so an MCU reset no longer cuts it; it drops PI_HOLD at the end of its\\n'
            '  shutdown. PB0 low = force-off. Shutdown = true disconnect (0.1 uA typ, SLVSF14B 6.5).')
L3_OLD = 'peak ~3.6 A at 1.5 A out from 3.0 V (L -30 %).'
L3_NEW = 'peak ~4.0 A at 1.5 A out from 3.0 V (L -30 %).'
J5_OLD = '  6 PI_TXD_J -> Pi pin 8 (GPIO14 TXD), into PA3 USART2_RX. 3.3 V logic both sides.'
J5_NEW = (J5_OLD + '\\n- J8 (copper only, in line with J5 as its pad 7): PI_HOLD -> Pi pin 7 (GPIO4).\\n'
          '- BARE PI ONLY: the Pi must never power USB peripherals (IC_GUIDE sec. 4).')


def max_ref(prefix):
    n = 0
    for f in glob.glob(BOARD + '/*.kicad_sch'):
        for m in re.finditer(r'\(reference "%s(\d+)"\)' % re.escape(prefix), open(f).read()):
            n = max(n, int(m.group(1)))
    return n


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


class AddSheet(Sheet):
    def uid(self):
        self.n += 1
        return str(uuid.uuid5(NS, f'{self.fname}/pihold2026-11-29/{self.n}'))


def main():
    if max_ref('R') >= 27 or max_ref('J') >= 8:
        raise SystemExit('R27 or J8 already exists: the hold was added already')
    schlib._pwr_counter[0] = max_ref('#PWR')
    path = f'{BOARD}/pi_5v.kicad_sch'
    tree = parse(open(path).read())
    sh = AddSheet('Pi 5V', 'pi_5v.kicad_sch', '')
    res(sh, 'R27', '10k', 'C25804', 96, 60, 'PI_HOLD', 'PI_EN', orient='h')
    sh.part('Connector_Generic:Conn_01x01', 'J8', 'Pi hold', 110, 60, nets={'1': 'PI_HOLD'},
            fp='Connector_PinHeader_2.54mm:PinHeader_1x01_P2.54mm_Vertical', bom=False, pos=False, ds='~',
            desc='Pi GPIO4 (pin 7) power-hold pad, in line with J5 (copper only, hand-wired)')
    splice(sh, tree)
    for o, n in ((NOTE_OLD, NOTE_NEW), (L3_OLD, L3_NEW), (J5_OLD, J5_NEW)):
        replace_text(tree, o, n)
    open(path, 'w').write(dump(tree) + '\n')
    print('pi_5v.kicad_sch: added R27, J8; note updated')


main()
