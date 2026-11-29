"""Write hardware/libs/Neo81.kicad_sym: symbols KiCad 10 doesn't ship, drawn from the local datasheets.

RT8059GJ5  - Richtek DS8059-04, "Functional Pin Description" (TSOT-23-5)
RT4812GJ8F - Richtek DS4812-09, "Functional Pin Description" (TSOT-23-8 FC)
AW9364DNR  - Awinic AW9364 V2.3, "PIN DEFINITION" + Figure 1 (DFN2x2-8L, EP = pin 9)
TPS61023DRLR - TI SLVSF14B, "Pin Functions" (SOT563 DRL; added 2026-11-28, the Pi 5 V boost)
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import Sym, dump

OUT = sys.argv[1]


def font():
    return [Sym('effects'), [Sym('font'), [Sym('size'), 1.27, 1.27]]]


def prop(name, val, x, y, hide=False, justify=None):
    eff = font()
    if justify:
        eff.append([Sym('justify'), Sym(justify)])
    p = [Sym('property'), name, val, [Sym('at'), x, y, 0],
         [Sym('show_name'), Sym('no')], [Sym('do_not_autoplace'), Sym('no')]]
    if hide:
        p.append([Sym('hide'), Sym('yes')])
    p.append(eff)
    return p


def pin(typ, x, y, rot, name, num, hidden=False):
    p = [Sym('pin'), Sym(typ), Sym('line'), [Sym('at'), x, y, rot], [Sym('length'), 2.54]]
    if hidden:
        p.append([Sym('hide'), Sym('yes')])
    p += [[Sym('name'), name, font()], [Sym('number'), num, font()]]
    return p


def symbol(name, ref, w, h, pins, fp, ds, desc, kw, fpf, lcsc, mpn, mfr):
    """w, h: half-width/half-height of the body. pins: (type, side, offset, name, number)."""
    s = [Sym('symbol'), name,
         [Sym('exclude_from_sim'), Sym('no')], [Sym('in_bom'), Sym('yes')], [Sym('on_board'), Sym('yes')],
         [Sym('in_pos_files'), Sym('yes')], [Sym('duplicate_pin_numbers_are_jumpers'), Sym('no')],
         prop('Reference', ref, -w, h + 1.27, justify='left'),
         prop('Value', name, w, h + 1.27, justify='right'),
         prop('Footprint', fp, 0, -h - 3.81, hide=True),
         prop('Datasheet', ds, 0, -h - 6.35, hide=True),
         prop('Description', desc, 0, 0, hide=True),
         prop('LCSC', lcsc, 0, 0, hide=True),
         prop('MPN', mpn, 0, 0, hide=True),
         prop('Manufacturer', mfr, 0, 0, hide=True),
         prop('ki_keywords', kw, 0, 0, hide=True),
         prop('ki_fp_filters', fpf, 0, 0, hide=True),
         [Sym('symbol'), name + '_0_1',
          [Sym('rectangle'), [Sym('start'), -w, h], [Sym('end'), w, -h],
           [Sym('stroke'), [Sym('width'), 0.254], [Sym('type'), Sym('default')]],
           [Sym('fill'), [Sym('type'), Sym('background')]]]]]
    body = [Sym('symbol'), name + '_1_1']
    L = 2.54
    for typ, side, off, pname, num in pins:
        if side == 'L':
            body.append(pin(typ, -w - L, off, 0, pname, num))
        elif side == 'R':
            body.append(pin(typ, w + L, off, 180, pname, num))
        elif side == 'B':
            body.append(pin(typ, off, -h - L, 90, pname, num))
        elif side == 'T':
            body.append(pin(typ, off, h + L, 270, pname, num))
    s.append(body)
    s.append([Sym('embedded_fonts'), Sym('no')])
    return s


syms = [
    symbol('RT8059GJ5', 'U', 7.62, 5.08, [
        ('power_in', 'L', 2.54, 'VIN', '4'),
        ('input', 'L', -2.54, 'EN', '1'),
        ('power_out', 'R', 2.54, 'LX', '3'),
        ('input', 'R', -2.54, 'FB', '5'),
        ('power_in', 'B', 0, 'GND', '2'),
    ], 'Package_TO_SOT_SMD:TSOT-23-5', 'https://www.lcsc.com/datasheet/C20542.pdf',
        'Richtek 1.5 MHz 1 A synchronous step-down converter, VIN 2.8-5.5 V, adjustable (VFB 0.6 V), 100 % duty, TSOT-23-5',
        'buck step-down regulator', 'TSOT?23*', 'C20542', 'RT8059GJ5', 'Richtek'),
    symbol('RT4812GJ8F', 'U', 7.62, 7.62, [
        ('power_in', 'L', 5.08, 'VIN', '1'),
        ('input', 'L', 0, 'EN', '7'),
        ('input', 'L', -2.54, 'ILIM', '8'),
        ('passive', 'R', 5.08, 'SW', '6'),
        ('power_out', 'R', 2.54, 'VOUT', '3'),
        ('input', 'R', -2.54, 'FB', '2'),
        ('power_in', 'B', -2.54, 'GND', '5'),
        ('power_in', 'B', 2.54, 'PGND', '4'),
    ], 'Package_TO_SOT_SMD:TSOT-23-8', 'https://www.lcsc.com/datasheet/C250395.pdf',
        'Richtek 0.5 MHz synchronous boost converter, VIN 1.8-5.5 V, VFB 0.5 V, ILIM pin 1 A / 2.1 A, TSOT-23-8 (FC)',
        'boost step-up regulator', 'TSOT?23*', 'C250395', 'RT4812GJ8F', 'Richtek'),
    symbol('AW9364DNR', 'U', 7.62, 7.62, [
        ('power_in', 'L', 5.08, 'VIN', '3'),
        ('input', 'L', 0, 'EN', '2'),
        ('passive', 'R', 5.08, 'LED1', '8'),
        ('passive', 'R', 2.54, 'LED2', '7'),
        ('passive', 'R', 0, 'LED3', '6'),
        ('passive', 'R', -2.54, 'LED4', '5'),
        ('power_in', 'B', -2.54, 'PGND', '1'),
        ('power_in', 'B', 0, 'AGND', '4'),
        ('passive', 'B', 2.54, 'EP', '9'),
    ], 'Package_DFN_QFN:DFN-8-1EP_2x2mm_P0.5mm_EP0.6x1.2mm',
        'https://datasheet.lcsc.com/datasheet/pdf/8c5ae30172767f1f924421fef9e41c88.pdf?productCode=C401007',
        'Awinic 4-channel 20 mA low-dropout LED current SINK (LEDx pins go to LED cathodes), 16-step pulse-count dimming on EN, DFN-8 2x2',
        'LED driver backlight current sink', 'DFN*2x2*P0.5mm*', 'C401007', 'AW9364DNR', 'Awinic'),
    symbol('TPS61023DRLR', 'U', 7.62, 5.08, [
        ('power_in', 'L', 2.54, 'VIN', '3'),
        ('input', 'L', -2.54, 'EN', '2'),
        ('passive', 'R', 2.54, 'SW', '5'),
        ('power_out', 'R', 0, 'VOUT', '6'),
        ('input', 'R', -2.54, 'FB', '1'),
        ('power_in', 'B', 0, 'GND', '4'),
    ], 'Package_TO_SOT_SMD:SOT-563', 'https://www.ti.com/lit/ds/symlink/tps61023.pdf',
        'TI 1 MHz synchronous boost, VIN 0.5-5.5 V, VOUT 2.2-5.5 V, 3.7 A valley switch limit, VREF 0.595 V, '
        'true input/output disconnect in shutdown, SOT563 (DRL)',
        'boost step-up regulator', 'SOT?563*', 'C919459', 'TPS61023DRLR', 'Texas Instruments'),
]

lib = [Sym('kicad_symbol_lib'), [Sym('version'), 20251024], [Sym('generator'), 'kicad_symbol_editor'],
       [Sym('generator_version'), '10.0']] + syms
open(OUT, 'w').write(dump(lib) + '\n')
print('wrote', OUT)
