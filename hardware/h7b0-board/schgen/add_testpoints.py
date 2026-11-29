"""Add the rev 1 bring-up test pads and the two unfitted debug headers to the EXISTING schematic.

Unlike build.py this script does not regenerate anything: it parses each KiCad-edited sheet,
appends new symbols, wires and labels, and writes the sheet back (sexp round-trips the KiCad
files byte for byte). On the MCU sheet it also removes the no-connect flags from the spare pins
that go to J7 and the USART1 pins that go to J6.

Run once from hardware/h7b0-board/:  python3 -I schgen/add_testpoints.py
It refuses to run if TP6 already exists, so a second run can't add duplicates.
Added 2026-11-28 (REV1_SCOPE.md "Changes after the freeze").
"""
import glob, os, re, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import schlib
from schlib import Sheet, S, G, GLOBALS, NS, r4, rot, DIRV
from sexp import parse, dump, find, find1, pins as lib_pins

BOARD = schlib.HW + '/h7b0-board'
GLOBALS.update(['SYS', 'VBAT', 'I2C1_SCL', 'I2C1_SDA', 'CHG_INT', 'CHG_OTG', 'PMID', 'PI_EN', 'VBAT_SENSE', 'BL_EN',
                'LEDK', 'QSPI_CLK', 'QSPI_NCS', 'QSPI_IO0', 'QSPI_IO1', 'QSPI_IO2', 'QSPI_IO3'])

TP15 = 'TestPoint:TestPoint_Pad_D1.5mm'     # power / analog nodes (same as TP1-TP5)
TP10 = 'TestPoint:TestPoint_Pad_D1.0mm'     # logic signals and switch nodes
J6_FP = 'Connector_PinHeader_2.54mm:PinHeader_1x08_P2.54mm_Vertical_SMD_Pin1Left'
J7_FP = 'Connector_PinHeader_2.54mm:PinHeader_2x09_P2.54mm_Vertical_SMD'

# sheet file -> (sheet name, [(net, footprint)], TP row y in grid units, first x, note lines)
PLAN = {
    'charger.kicad_sch': ('Charger', [
        ('VBUS', TP15), ('PMID', TP15), ('REGN', TP15), ('TS', TP15), ('SW_CHG', TP10), ('STAT', TP15),
        ('I2C1_SCL', TP10), ('I2C1_SDA', TP10), ('CHG_INT', TP10), ('CHG_OTG', TP10), ('+5V', TP15),
        ('PI_EN', TP10), ('GND', TP15)], 96, 8,
        ['Bring-up test pads (copper only, added 2026-11-28): VBUS / PMID / +5V rails; REGN ~5 V = charger',
         'alive; TS must sit inside the JEITA window or charging stops (R2/R3 mid-scale, no NTC);',
         'SW_CHG switch node (small pad, scope only); STAT; I2C + INT + OTG + PI_EN for a logic analyzer.']),
    'buck_3v3.kicad_sch': ('Buck 3V3', [('SW_3V3', TP10), ('GND', TP15)], 16, 8,
        ['Bring-up test pads (copper only, 2026-11-28): buck switch node (scope only) and a GND clip point.']),
    'usb_c.kicad_sch': ('USB-C', [('CC1', TP10), ('CC2', TP10)], 16, 8,
        ['Test pads (copper only, 2026-11-28): CC1/CC2 at the connector, i.e. the voltages that set IINLIM.']),
    'qspi_flash.kicad_sch': ('QSPI Flash', [('QSPI_CLK', TP10), ('QSPI_NCS', TP10), ('QSPI_IO0', TP10),
        ('QSPI_IO1', TP10), ('QSPI_IO2', TP10), ('QSPI_IO3', TP10)], 16, 8,
        ['Test pads (copper only, 2026-11-28): all six QUADSPI lines, for a logic analyzer.']),
    'backlight.kicad_sch': ('Backlight', [('LEDK', TP15), ('BL_EN', TP10)], 16, 8,
        ['Test pads (copper only, 2026-11-28): LEDK = sink headroom; BL_EN = pulse-count edges.']),
    'mcu.kicad_sch': ('MCU', [('VCAP', TP15), ('VDDA', TP15), ('VBAT_SENSE', TP15), ('GND', TP15)], 88, 8,
        ['Bring-up test pads and unfitted headers (copper only, 2026-11-28).',
         'VCAP ~1.2 V = core LDO running; VDDA after FB1; VBAT_SENSE to compare with the ADC.',
         'J6 debug (SMD pads, 2.54 mm, not fitted): SWD on jumper wires + USART1 console (PA9 TX, PA10 RX).',
         'J7 spare GPIO (SMD pads, 2x9, not fitted): every unused pin. PA8 = MCO1: output HSE/LSE/SYSCLK',
         'to check the crystals without probing them. NEVER tie PB15 to GND (ROM bootloader, AN2606).']),
}
# +3V3 on the top pin and GND on the bottom one, so their power symbols can be drawn vertically
J6_PINS = {'1': '+3V3', '2': 'SWDIO', '3': 'SWCLK', '4': 'NRST', '5': 'SWO', '6': 'U1_TX', '7': 'U1_RX', '8': 'GND'}
# 2026-11-28: PC1 became KeyRow7 (PC13 freed, ES0392 2.2.30) and J7 pin 11 is NC; edited by hand in
# mcu.kicad_sch. Historical record only: don't re-run.
J7_PINS = {'1': '+3V3', '2': 'PA4', '3': 'PA5', '4': 'PA6', '5': 'PA7', '6': 'PA8_MCO1', '7': 'PA15', '8': 'PB1',
           '9': 'PB4', '10': 'PB15', '11': 'PC1', '12': 'PC2_C', '13': 'PC3_C', '14': 'PC11', '15': 'PC12',
           '16': 'PD2', '17': 'PD3', '18': 'GND'}
PWR_TMP = {'__P3V3': ('power:+3V3', 90), '__GND': ('power:GND', 270)}   # placeholder label -> (symbol, up/down)
# U1 pin number -> label for the pins that lose their no-connect flag
U1_NEW = {'28': 'PA4', '29': 'PA5', '30': 'PA6', '31': 'PA7', '67': 'PA8_MCO1', '77': 'PA15', '35': 'PB1',
          '90': 'PB4', '54': 'PB15', '16': 'PC1', '17': 'PC2_C', '18': 'PC3_C', '79': 'PC11', '80': 'PC12',
          '83': 'PD2', '84': 'PD3', '68': 'U1_TX', '69': 'U1_RX'}


def max_ref(prefix):
    n = 0
    for f in glob.glob(BOARD + '/*.kicad_sch'):
        for m in re.finditer(r'\(reference "%s(\d+)"\)' % re.escape(prefix), open(f).read()):
            n = max(n, int(m.group(1)))
    return n


class AddSheet(Sheet):
    def uid(self):   # own namespace, so new UUIDs can't collide with build.py's
        self.n += 1
        return str(uuid.uuid5(NS, f'{self.fname}/tp2026-11-28/{self.n}'))


def splice(fname, sh, tree):
    libs = find1(tree, 'lib_symbols')
    have = {s[1] for s in find(libs, 'symbol')}
    for k in sorted(sh.libs):
        if k not in have:
            libs.append(sh.libs[k])
    sh.junctions()
    i = next(i for i, e in enumerate(tree) if isinstance(e, list) and e and e[0] == 'embedded_fonts')
    tree[i:i] = sh.items


def mcu_pins(tree, sh):
    """Replace U1's no-connects on the J6/J7 pins with a stub wire + local label."""
    u1 = next(s for s in find(tree, 'symbol') if any(isinstance(p, list) and p[:3] == ['property', 'Reference', 'U1']
                                                     for p in s))
    lib_id = find1(u1, 'lib_id')[1]
    at = find1(u1, 'at')
    X, Y, R = float(at[1]), float(at[2]), int(float(at[3]))
    sym = next(s for s in find(find1(tree, 'lib_symbols'), 'symbol') if s[1] == lib_id)
    ends = {}
    for p in lib_pins(sym):
        vx, vy = rot(p['x'], p['y'], R)
        ends[p['num']] = ((r4(X + vx), r4(Y - vy)), int((p['rot'] + 180 + R) % 360), p['name'])
    for num, net in U1_NEW.items():
        (ex, ey), o, name = ends[num]
        nc = [e for e in tree if isinstance(e, list) and e and e[0] == 'no_connect'
              and abs(float(find1(e, 'at')[1]) - ex) < 1e-3 and abs(float(find1(e, 'at')[2]) - ey) < 1e-3]
        if len(nc) != 1:
            raise SystemExit(f'U1 pin {num} ({name}): expected one no-connect at {ex},{ey}, found {len(nc)}')
        tree.remove(nc[0])
        dx, dy = DIRV[o]
        e = (r4(ex + dx * G), r4(ey + dy * G))
        sh.wire((ex, ey), e)
        sh.terminal(net, e, o)
        print(f'  U1 pin {num} {name} -> {net}')


def tmp(pins):
    inv = {v: k for k, (v, _) in {'__P3V3': ('+3V3', 0), '__GND': ('GND', 0)}.items()}
    return {n: inv.get(net, net) for n, net in pins.items()}


def vertical_power(sh):
    """Swap each placeholder label on a header pin for a wire running 2 grid up (+3V3) or down (GND) to a
    vertical power symbol, so it doesn't lie across the neighbouring pin labels."""
    for item in [e for e in sh.items if e[0] == 'label' and e[1] in PWR_TMP]:
        lib_id, o = PWR_TMP[item[1]]
        at = find1(item, 'at')
        p = (float(at[1]), float(at[2]))
        sh.items.remove(item)
        dx, dy = DIRV[o]
        q = (r4(p[0] + dx * 2 * G), r4(p[1] + dy * 2 * G))
        sh.wire(p, q)
        sh.power(lib_id, q, o)


def main():
    if max_ref('TP') >= 6:
        raise SystemExit('TP6 already exists: the test pads were added already')
    schlib._pwr_counter[0] = max_ref('#PWR')
    tp = 5
    for fname, (name, tps, y, x0, note) in PLAN.items():
        path = f'{BOARD}/{fname}'
        tree = parse(open(path).read())
        sh = AddSheet(name, fname, '')
        sh.text('\n'.join(note), x0 - 2, y - 4 - len(note) * 0.75)
        for i, (net, fp) in enumerate(tps):
            tp += 1
            sh.part('Connector:TestPoint', f'TP{tp}', net, x0 + 5 * i, y, nets={'1': net}, fp=fp, bom=False, pos=False,
                    desc='test pad (copper only)')
        if fname == 'mcu.kicad_sch':
            mcu_pins(tree, sh)
            sh.part('Connector_Generic:Conn_01x08', 'J6', 'Debug SWD+UART (not fitted)', 32, 100, nets=tmp(J6_PINS),
                    fp=J6_FP, bom=False, pos=False, desc='unfitted 2.54 mm SMD header pads: SWD + USART1')
            sh.part('Connector_Generic:Conn_02x09_Odd_Even', 'J7', 'Spare GPIO (not fitted)', 58, 100, nets=tmp(J7_PINS),
                    fp=J7_FP, bom=False, pos=False, desc='unfitted 2.54 mm SMD header pads: spare MCU pins')
            vertical_power(sh)
        splice(fname, sh, tree)
        open(path, 'w').write(dump(tree) + '\n')
        print(fname, 'added', len([1 for e in sh.items if e[0] == 'symbol' and 'TestPoint' in str(e[1])]), 'test pads')
    print('last test pad: TP%d' % tp)


main()
