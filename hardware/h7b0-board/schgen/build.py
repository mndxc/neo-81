"""Generate the h7b0-board hierarchical schematic from BOM_DRAFT.md / PIN_PLAN.md.

One-time bootstrap: once the user edits the schematic in KiCad, don't regenerate over it.
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import schlib
from schlib import Sheet, sheet_symbol, GLOBALS, INTENDED, ALLREFS, S, ROOT_UUID, eff
from parts import info, FP
from sexp import Sym, dump

OUT = schlib.HW + '/h7b0-board'

GLOBALS.update(
    ['SYS', 'VBAT', 'I2C1_SCL', 'I2C1_SDA', 'CHG_INT', 'CHG_OTG', 'PMID', 'PI_EN', 'PI_RXD', 'PI_TXD', 'VBAT_SENSE', 'CC1_ADC', 'CC2_ADC',
     'USB_D+', 'USB_D-', 'BL_EN', 'KEY_POWER', 'QON', 'QSPI_CLK', 'QSPI_NCS', 'QSPI_IO0', 'QSPI_IO1', 'QSPI_IO2', 'QSPI_IO3',
     'CSX', 'DCX', 'WRX', 'RDX', 'RESX', 'TE', 'LEDK'] +
    ['DB%d' % i for i in range(16)] + ['KeyRow%d' % i for i in range(1, 11)] + ['KeyCol%d' % i for i in range(1, 6)])


def cap(sh, ref, val, lcsc, pkg, x, y, n1, n2, **kw):
    sh.two('Device:C', ref, val, x, y, n1, n2, fp=FP[pkg], **info(lcsc), **kw)


def res(sh, ref, val, lcsc, x, y, n1, n2, orient='v', **kw):
    sh.two('Device:R', ref, val, x, y, n1, n2, orient=orient, fp=FP['R0603'], **info(lcsc), **kw)


def notes(sh, x, y, lines, size=1.27):
    sh.text('\n'.join(lines), x, y, size)


# =====================================================================================
def mcu():
    sh = Sheet('MCU', 'mcu.kicad_sch', 'Neo-81 main board: STM32H743VGT6', 'A3', '2',
               comments=('BOM_DRAFT.md block 1; pins from PIN_PLAN.md (checked against DS12110 Table 9 / Fig 5)',))
    nets = {
        'NRST': 'NRST', 'BOOT0': 'BOOT0', 'VREF+': 'VDDA', 'VDDA': 'VDDA', 'PH0': 'HSE_IN', 'PH1': 'HSE_OUT',
        'PE0': 'KeyRow1', 'PE1': 'KeyRow2', 'PE2': 'QSPI_IO2', 'PE3': 'KeyRow3', 'PE4': 'KeyRow4', 'PE5': 'KeyRow5',
        'PE6': 'KeyRow6',
        'PD0': 'DB2', 'PD1': 'DB3', 'PD2': 'NC', 'PD3': 'NC', 'PD4': 'RDX', 'PD5': 'WRX', 'PD6': 'TE', 'PD7': 'CSX',
        'PD8': 'DB13', 'PD9': 'DB14', 'PD10': 'DB15', 'PD11': 'DCX', 'PD12': 'BL_EN', 'PD13': 'RESX', 'PD14': 'DB0',
        'PD15': 'DB1', 'VCAP': 'VCAP',
        'PA0': 'KEY_POWER', 'PA1': 'QSPI_IO3', 'PA11': 'USB_D-', 'PA12': 'USB_D+', 'PA13': 'SWDIO', 'PA14': 'SWCLK',
        'PA15': 'NC',
        'PB0': 'NC', 'PB1': 'NC', 'PB2': 'QSPI_CLK', 'PB3': 'SWO', 'PB4': 'NC', 'PB5': 'CHG_INT', 'PB6': 'QSPI_NCS',
        'PB7': 'CHG_OTG', 'PB8': 'I2C1_SCL', 'PB9': 'I2C1_SDA', 'PB15': 'NC',
        'PC0': 'VBAT_SENSE', 'PC1': 'KeyRow7', 'PC2_C': 'NC', 'PC3_C': 'NC', 'PC4': 'CC1_ADC', 'PC5': 'CC2_ADC',
        'PC6': 'KeyRow8', 'PC7': 'KeyRow9', 'PC8': 'KeyRow10', 'PC9': 'QSPI_IO0', 'PC10': 'QSPI_IO1', 'PC11': 'NC',
        'PC12': 'NC', 'PC13': 'NC',  # ES0392 2.2.30: never toggle PC13 (LSE) 'PC14': 'LSE_IN', 'PC15': 'LSE_OUT',
    }
    for i in range(7, 16):
        nets['PE%d' % i] = 'DB%d' % (i - 3)          # PE7..PE15 = D4..D12
    for i in range(2, 11):
        nets['PA%d' % i] = 'NC'                      # spare (PA9/PA10 reserved for USART1)
    nets.update({'PA2': 'PI_RXD', 'PA3': 'PI_TXD', 'PB0': 'PI_EN'})   # USART2 + Pi power switch
    for i in range(10, 15):
        nets['PB%d' % i] = 'KeyCol%d' % (i - 9)
    sh.part('MCU_ST_STM32H7:STM32H743VGTx', 'U1', 'STM32H743VGT6', 80, 60, nets=nets,
            groups=[(['VBAT', 'VDD'], '+3V3', 90), (['VSS', 'VSSA'], 'GND', 270)], **info('C730183'))

    # Decoupling (DS12110 Fig 15): one 100 nF per VDD pin + 4.7 uF bulk; VBAT 100 nF
    for i in range(5):
        cap(sh, 'C%d' % (i + 1), '100nF 16V', 'C1525', 'C0402', 108 + 7 * i, 18, '+3V3', 'GND')
    cap(sh, 'C6', '4.7uF 16V', 'C19666', 'C0603', 143, 18, '+3V3', 'GND')
    cap(sh, 'C12', '100nF 16V', 'C1525', 'C0402', 150, 18, '+3V3', 'GND')
    # VCAP (Table 25: 2.2 uF, ESR < 100 mOhm, one per pin)
    cap(sh, 'C7', '2.2uF 16V', 'C23630', 'C0603', 108, 32, 'VCAP', 'GND')
    cap(sh, 'C8', '2.2uF 16V', 'C23630', 'C0603', 115, 32, 'VCAP', 'GND')
    # VDDA / VREF+ filter (Fig 43)
    sh.two('Device:FerriteBead', 'FB1', '100R@100MHz', 125, 32, '+3V3', 'VDDA', fp=FP['L0805'], **info('C1015'))
    cap(sh, 'C9', '1uF 50V', 'C15849', 'C0603', 133, 32, 'VDDA', 'GND')
    cap(sh, 'C10', '100nF 16V', 'C1525', 'C0402', 140, 32, 'VDDA', 'GND')
    cap(sh, 'C11', '100nF 16V', 'C1525', 'C0402', 147, 32, 'VDDA', 'GND')
    sh.flag('VDDA', 154, 29)
    # Reset, boot
    cap(sh, 'C13', '100nF 50V', 'C14663', 'C0603', 108, 46, 'NRST', 'GND')
    res(sh, 'R1', '10k', 'C25804', 115, 46, 'BOOT0', 'GND')
    sh.part('Jumper:SolderJumper_2_Open', 'JP1', 'BOOT0 DFU', 122, 46, 270, nets={'1': '+3V3', '2': 'BOOT0'},
            bom=False, pos=False, fp='Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm',
            fieldpos=((123.5, 45.5), (123.5, 46.5), 'left'),
            desc='Short to +3V3 to boot the ROM bootloader (copper only)')
    # HSE: 8 MHz, 2 x 30 pF  (OPEN DECISION 6)
    sh.part('Device:Crystal', 'Y1', '8MHz CL20pF', 116, 58, nets={'1': 'HSE_IN', '2': 'HSE_OUT'},
            fp='Crystal:Crystal_SMD_5032-2Pin_5.0x3.2mm', fieldpos=((116, 55.5), (116, 60.5), None), **info('C115962'))
    cap(sh, 'C14', '30pF 50V C0G', 'C1658', 'C0603', 108, 66, 'HSE_IN', 'GND')
    cap(sh, 'C15', '30pF 50V C0G', 'C1658', 'C0603', 124, 66, 'HSE_OUT', 'GND')
    # LSE: 32.768 kHz, 2 x 10 pF  (OPEN DECISION 5)
    sh.part('Device:Crystal', 'Y2', '32.768kHz CL12.5pF', 146, 58, nets={'1': 'LSE_IN', '2': 'LSE_OUT'},
            fp='Crystal:Crystal_SMD_3215-2Pin_3.2x1.5mm', fieldpos=((146, 55.5), (146, 60.5), None), **info('C6554955'))
    cap(sh, 'C16', '10pF 50V C0G', 'C1634', 'C0603', 138, 66, 'LSE_IN', 'GND')
    cap(sh, 'C17', '10pF 50V C0G', 'C1634', 'C0603', 154, 66, 'LSE_OUT', 'GND')
    # SWD + SWO (Tag-Connect, copper only)
    sh.part('Connector:Conn_ARM_SWD_TagConnect_TC2030-NL', 'J1', 'TC2030-NL', 112, 86,
            nets={'1': '+3V3', '2': 'SWDIO', '3': 'NRST', '4': 'SWCLK', '5': 'GND', '6': 'SWO'},
            bom=False, pos=False, ds='https://www.tag-connect.com/product/tc2030-idc-nl')

    notes(sh, 3, 6, [
        'STM32H743VGT6 (LQFP100). Pin map: PIN_PLAN.md. Parts: BOM_DRAFT.md block 1.',
        '',
        'Supplies (DS12110 Table 9, Fig 15):',
        '- VDD x5 (11, 27, 50, 75, 100): one 100 nF (C1-C5) at each pin, + C6 4.7 uF bulk.',
        '- VCAP (48, 73): 2.2 uF each (C7, C8), ESR < 100 mOhm. LDO only, no SMPS on this package.',
        '- VDDA (21) + VREF+ (20) joined, fed through FB1; C9 1 uF + C10/C11 100 nF, one at each pin.',
        '- VBAT (6) tied to +3V3 with C12 (BOM correction 1: never from the LiPo; VBAT max 3.6 V).',
        '- VDD33USB is bonded to VDD on LQFP100: firmware sets PWR_CR3 USB33DEN.',
        '- NRST: C13 only (internal pull-up). BOOT0: R1 10k to GND; JP1 copper',
        '  solder jumper to +3V3 for ROM DFU.',
        '',
        'Unused pins (no-connect): PA4-PA10, PA15, PB1, PB4, PB15, PC11, PC13,',
        'PC12, PD2, PD3 (spare); PC2_C/PC3_C analog-only.',
        'Pi Zero 2 W link: PA2/PA3 = USART2 TX/RX (AF7), PB0 = PI_EN (Pi 5V sheet).',
        'PA9/PA10 are reserved for the USART1 debug UART; rev 1 has no pads for them.',
        'PC4/PC5 (CC sense) are TT_a: 3.6 V max. Series 10k + hold caps are on the USB-C sheet.',
        '',
        'OPEN DECISION 6 (HSE frequency): wired default = 8 MHz 5032, YXC X50328MSB2GI',
        '  (C115962, Basic) + 2 x 30 pF. Alternative: 12 MHz 3225 C9002 (Basic), same caps.',
        'OPEN DECISION 5 (LSE accuracy): wired default = Epson FC-135R 32.7680KA-A3 (C6554955,',
        '  CL 12.5 pF, Extended; Basic C32346 is flagged hard to assemble) + 2 x 10 pF: runs ~45 ppm fast, trim with RTC smooth',
        '  calibration; LSEDRV = Medium-high. Alternative: 7 pF SC-32S C97604 (Extended, +$3.07).',
        'OPEN DECISION 11 (assumption): C_stray = 5 pF (HSE) / 3 pF (LSE) in the load-cap',
        '  maths. Measure the frequency on the first board.',
        'OPEN DECISION 10: H743 USB DFU on PA11/PA12 not yet confirmed in ST AN2606.',
        '',
        'J1 Tag-Connect TC2030-NL: copper only (excluded from BOM and position files).',
    ])
    return sh


# =====================================================================================
def charger():
    sh = Sheet('Charger', 'charger.kicad_sch', 'Neo-81 main board: BQ25895 charger, power path + 5 V boost', 'A3', '3',
               comments=('BOM_DRAFT.md block 2; TI SLUSC88 Table 6-1, Figure 9-1 and sec. 9.2.2',))
    sh.part('Battery_Management:BQ25895RTW', 'U2', 'BQ25895RTWR', 85, 40, nets={
        'VBUS': 'VBUS', 'D+': 'NC', 'D-': 'NC', 'DSEL': 'NC',
        'SDA': 'I2C1_SDA', 'SCL': 'I2C1_SCL', '~{INT}': 'CHG_INT', '~{CE}': 'GND', 'OTG': 'CHG_OTG',
        'ILIM': 'ILIM', '~{QON}': 'QON', 'PMID': 'PMID', 'SW': 'SW_CHG', 'BTST': 'BTST', 'SYS': 'SYS',
        'STAT': 'STAT', 'BAT': 'VBAT', 'REGN': 'REGN', 'TS': 'TS', 'PGND': 'GND'}, **info('C80200'))
    # Input / PMID (also the 5 V boost output) / power-path caps
    cap(sh, 'C18', '1uF 50V', 'C15849', 'C0603', 66, 62, 'VBUS', 'GND')
    cap(sh, 'C19', '22uF 25V', 'C45783', 'C0805', 73, 62, 'PMID', 'GND')
    cap(sh, 'C30', '22uF 25V', 'C45783', 'C0805', 59, 62, 'PMID', 'GND')
    cap(sh, 'C31', '22uF 25V', 'C45783', 'C0805', 52, 62, 'PMID', 'GND')
    cap(sh, 'C20', '4.7uF 16V', 'C19666', 'C0603', 80, 62, 'REGN', 'GND')
    cap(sh, 'C21', '47nF 50V', 'C1622', 'C0603', 87, 62, 'BTST', 'SW_CHG')
    cap(sh, 'C22', '10uF 10V', 'C19702', 'C0603', 94, 62, 'SYS', 'GND')
    cap(sh, 'C23', '10uF 10V', 'C19702', 'C0603', 101, 62, 'SYS', 'GND')
    cap(sh, 'C32', '10uF 10V', 'C19702', 'C0603', 115, 62, 'SYS', 'GND')
    cap(sh, 'C24', '10uF 10V', 'C19702', 'C0603', 108, 62, 'VBAT', 'GND')
    sh.two('Device:L', 'L1', '1uH 4.7A', 118, 31, 'SW_CHG', 'SYS', orient='h',
           fp='Inductor_SMD:L_Changjiang_FNR4030S', **info('C167865'))
    # TS: no thermistor -> 10k/10k from REGN (OPEN DECISION 1/2)
    res(sh, 'R2', '10k', 'C25804', 116, 44, 'REGN', 'TS')
    res(sh, 'R3', '10k', 'C25804', 116, 54, 'TS', 'GND')
    # ILIM: hardware input-current ceiling. OPEN = ZERO input current (sec. 8.2.12), so it must be fitted.
    res(sh, 'R4', '120R', 'C22787', 123, 54, 'ILIM', 'GND')
    # OTG pin: GPIO with pull-down, so the boost is off while the MCU is in reset
    res(sh, 'R7', '100k', 'C25803', 144, 54, 'CHG_OTG', 'GND')
    # STAT LED from +3V3
    res(sh, 'R5', '1k', 'C21190', 130, 44, '+3V3', 'STAT_LED')
    sh.part('Device:LED', 'D1', 'Red', 130, 57, 90, nets={'1': 'STAT', '2': 'STAT_LED'},
            fp=FP['LED0603'], fieldpos=((132, 56.5), (132, 58.5), 'left'), **info('C2286'))
    # Open-drain / I2C pull-ups
    for ref, x, n in (('R6', 137, 'CHG_INT'), ('R8', 151, 'I2C1_SCL'), ('R9', 158, 'I2C1_SDA')):
        res(sh, ref, '10k', 'C25804', x, 44, '+3V3', n)
    # Test pads (copper only)
    for ref, x, n in (('TP1', 118, 'SYS'), ('TP2', 124, 'VBAT'), ('TP3', 130, 'QON'), ('TP4', 136, 'GND')):
        sh.part('Connector:TestPoint', ref, n, x, 72, nets={'1': n}, fp=FP['TP'], bom=False, pos=False,
                fieldpos=((x + 1, 70), (x + 1, 71), 'left'))
    # ON key -> QON (ship-mode exit) and, through D2, -> PA0 (KEY_POWER). The key pulls QON low directly;
    # D2 (anode PA0, cathode QON) lets the MCU see the press but blocks QON's pull-up (to BAT) from
    # back-feeding PA0 when +3V3 is off in ship mode.
    sh.part('Device:D', 'D2', '1N4148W', 130, 82, 180, nets={'1': 'QON', '2': 'KEY_POWER'},
            fp=FP['SOD123'], fieldpos=((130, 79), (130, 85), None), **info('C81598'))
    # PWR_FLAGs: these nets are driven only by passive pins or connectors
    sh.flag('GND', 145, 70)
    sh.flag('VBUS', 150, 70)
    sh.flag('SYS', 155, 70)
    sh.flag('VBAT', 160, 70)

    notes(sh, 3, 6, [
        'BQ25895RTWR, I2C address 0x6A (sec. 8.2.16). Parts: BOM_DRAFT.md block 2.',
        '',
        '- CE tied to GND (charging enabled; firmware can stop it with CHG_CONFIG).',
        '- D+/D- left open: the USB data lines belong to the STM32 (PA11/PA12). With them',
        '  open, automatic detection ends as SDP/unknown = 500 mA (Table 8-3). Firmware',
        '  clears AUTO_DPDM_EN, then sets IINLIM from the CC1/CC2 reading. DSEL unused.',
        '- R4 ILIM = 120R: hardware ceiling KILIM/R = 2.67 / 2.96 / 3.25 A (min/typ/max,',
        '  KILIM 320-390). ILIM OPEN WOULD MEAN ZERO INPUT CURRENT (sec. 8.2.12).',
        '- OTG (pin 8) <- PB7 (CHG_OTG), R7 100k pull-down. Boost runs only if OTG pin high',
        '  AND OTG_CONFIG = 1 (default 1, restored by the watchdog) AND no VBUS.',
        '- PMID = 5 V for the Pi: VBUS through the RBFET when USB is in, the boost on',
        '  battery. C19 + C30 + C31 = 66 uF nominal (PMID min 40 uF for <= 2.4 A boost,',
        '  60 uF for 3.1 A; Table 6-1). 25 V parts: PMID sees VBUS.',
        '- SYS: "1 uH and MINIMUM 20 uF" (sec. 9.2.2.3): C22 + C23 + C32 = 30 uF nominal,',
        '  plus C26 (buck input) and C37 (backlight). No upper limit given.',
        '- Footprint: KiCad Texas_RTW_WQFN-24 (EP 2.7 x 2.7, thermal vias), the symbol',
        '  default, the same land pattern used for the BQ25601 before.',
        '',
        'Firmware rules: set ICHG <= 0.5 C first (default 2.048 A); disable the watchdog',
        '(REG07 WATCHDOG = 00) or kick it, since a timeout restores ICHG and OTG_CONFIG.',
        'Boost frequency: clear OTG_CONFIG, set BOOST_FREQ = 0 (1.5 MHz, less ripple in',
        'L1), then set OTG_CONFIG (writes to BOOST_FREQ are ignored while it is set).',
        '',
        'DECIDED 2026-11-27 (rev 1 freeze):',
        '- No NTC: 2-wire cell with PCM; TS fixed at mid-scale by R2/R3 10k/10k, so',
        '  temperature protection is OFF (charge AND boost). ICHG <= 0.5 C.',
        '- ON key -> QON: the ON pad (SW101) pulls QON low directly. D2 1N4148W (anode',
        '  KEY_POWER/PA0, cathode QON) lets PA0 see the press (~0.45 V, below VIL) and',
        '  blocks QON\'s pull-up (200k to BAT) from back-feeding PA0 when +3V3 is off.',
        '  Hold ON 1.25-2.25 s: leave ship mode. Hold ON 12-18 s on battery: SYS reset',
        '  (BATFET off 350-550 ms), a hardware "hard reset". QON VIL 0.4 V.',
        '- STAT LED D1: fitted, placed near the USB port.',
        '',
        'PWR_FLAGs: GND, VBUS (from the USB-C connector), SYS (BQ25895 SYS pins are',
        'passive in the KiCad symbol) and VBAT (from the battery connector).',
        'TP1-TP4: copper only (excluded from BOM and position files).',
    ])
    return sh


# =====================================================================================
def buck():
    sh = Sheet('Buck 3V3', 'buck_3v3.kicad_sch', 'Neo-81 main board: RT8059 3.3 V buck (SYS -> +3V3)', 'A4', '4',
               comments=('BOM_DRAFT.md block 3; Richtek DS8059-04 typical application',))
    sh.part('Neo81:RT8059GJ5', 'U3', 'RT8059GJ5', 50, 30, nets={'LX': 'SW_3V3', 'FB': 'FB_3V3', 'GND': 'GND'},
            groups=[(['VIN', 'EN'], 'SYS', 90)], **info('C20542'))
    sh.two('Device:L', 'L2', '2.2uH 3.4A', 75, 24, 'SW_3V3', '+3V3', orient='h',
           fp='Inductor_SMD:L_Changjiang_FNR4020S', **info('C135262'))
    cap(sh, 'C26', '4.7uF 16V', 'C19666', 'C0603', 30, 45, 'SYS', 'GND')
    cap(sh, 'C27', '10uF 10V', 'C19702', 'C0603', 68, 45, '+3V3', 'GND')
    cap(sh, 'C28', '10uF 10V', 'C19702', 'C0603', 73, 45, '+3V3', 'GND')
    res(sh, 'R10', '330k', 'C23137', 84, 40, '+3V3', 'FB_3V3')
    cap(sh, 'C29', '10pF 50V C0G', 'C1634', 'C0603', 90, 40, '+3V3', 'FB_3V3')
    res(sh, 'R11', '75k', 'C23242', 84, 54, 'FB_3V3', 'GND')
    sh.part('Connector:TestPoint', 'TP5', '+3V3', 100, 42, 180, nets={'1': '+3V3'}, fp=FP['TP'], bom=False, pos=False,
            fieldpos=((101.5, 42.5), (101.5, 43.5), 'left'))
    sh.flag('+3V3', 106, 36, o=90)
    notes(sh, 5, 58, [
        'RT8059GJ5 (symbol drawn from DS8059-04 pin table: hardware/libs/Neo81.kicad_sym).',
        '- EN tied to VIN (SYS): +3V3 is up whenever a cell is fitted. EN must not float.',
        '- VOUT = 0.6 V x (1 + R10/R11) = 0.6 x (1 + 330k/75k) = 3.24 V (BOM correction 2):',
        '  below the panel VCI/VDDI 3.3 V maximum. Do not restore the old 100k/22.1k divider.',
        '- R11 in the 60-300k range (8 uA); C29 feed-forward: R10 x C29 = 3.3 us (3-6 us).',
        '- C27 + C28: 2 x 10 uF (one 10 V 0603 part keeps ~60 % at 3.3 V).',
        '- On battery, SYS = VBAT: +3V3 starts to sag below VBAT ~ 3.35 V (100 % duty).',
        '- L2 footprint: KiCad L_Changjiang_FNR4020S (4 x 4 x 2 NR type) for the SXN',
        '  SMNR4020; pads not checked against the SXN drawing.',
        '- PWR_FLAG on +3V3: the rail is driven through L2 (passive).',
    ])
    return sh


# =====================================================================================
def pi5v():
    sh = Sheet('Pi 5V', 'pi_5v.kicad_sch', 'Neo-81 main board: Pi Zero 2 W power switch + link', 'A4', '5',
               comments=('BOM_DRAFT.md block 4. 5 V comes from the BQ25895 PMID (Charger sheet).',))
    # High-side P-FET switch PMID -> +5V, driven by an N-FET from PI_EN (3.3 V GPIO)
    sh.part('Transistor_FET:AO3401A', 'Q1', 'AO3401A', 60, 25, 90, nets={'S': 'PMID', 'D': '+5V', 'G': 'PI_GATE'},
            fp='Package_TO_SOT_SMD:SOT-23', **info('C15127'))
    res(sh, 'R12', '100k', 'C25803', 45, 35, 'PMID', 'PI_GATE')
    cap(sh, 'C33', '100nF 50V', 'C14663', 'C0603', 38, 35, 'PMID', 'PI_GATE')
    res(sh, 'R13', '10k', 'C25804', 60, 42, 'PI_GATE', 'PI_GATE_DRV')
    sh.part('Transistor_FET:2N7002', 'Q2', '2N7002', 60, 55, nets={'D': 'PI_GATE_DRV', 'G': 'PI_EN', 'S': 'GND'},
            fp='Package_TO_SOT_SMD:SOT-23', **info('C8545'))
    res(sh, 'R14', '100k', 'C25803', 48, 62, 'PI_EN', 'GND')
    # UART link, 1k series on both lines (limits back-powering an unpowered Pi through its pins)
    res(sh, 'R22', '1k', 'C21190', 90, 40, 'PI_RXD', 'PI_RXD_J', orient='h')
    res(sh, 'R23', '1k', 'C21190', 90, 48, 'PI_TXD', 'PI_TXD_J', orient='h')
    sh.part('Connector_Generic:Conn_01x06', 'J5', 'Pi Zero 2 W', 110, 40,
            nets={'1': '+5V', '2': '+5V', '3': 'GND', '4': 'GND', '5': 'PI_RXD_J', '6': 'PI_TXD_J'},
            fp='Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical', bom=False, pos=False, ds='~',
            desc='Pi Zero 2 W power + UART pads (copper only, hand-wired)')
    sh.flag('+5V', 80, 20, o=90)
    notes(sh, 5, 70, [
        'PMID (BQ25895) is 5 V whether USB is in (VBUS via the RBFET) or not (boost, CHG_OTG high).',
        '- Q1 AO3401A high-side switch, on when PB0 (PI_EN) is high: Q2 pulls the gate to',
        '  PMID x 10k/110k (Vgs ~ -4.6 V). R14 keeps the Pi OFF while the MCU is in reset.',
        '- Soft start: C33 with R13 gives ~1 ms gate ramp, limiting inrush into the Pi\'s own caps.',
        '- J5 (copper only): 1-2 +5V -> Pi header pins 2/4; 3-4 GND -> pins 6/9;',
        '  5 PI_RXD_J -> Pi pin 10 (GPIO15 RXD), from PA2 USART2_TX;',
        '  6 PI_TXD_J -> Pi pin 8 (GPIO14 TXD), into PA3 USART2_RX. 3.3 V logic both sides.',
        '- Never power the Pi from its own USB while wired to J5: 5 V would back-feed PMID',
        '  through Q1\'s body diode.',
        'OPEN DECISION 12 (Pi link): wired default = UART only on a 1 x 6 pad row.',
        '  Plug/unplug of USB drops 5 V for ~30 ms while the boost starts (sec. 8.2.5):',
        '  the Pi may reset. Bench-test; add hold-up or a supervisor on rev 2 if needed.',
    ])
    return sh


# =====================================================================================
def battery():
    sh = Sheet('Battery', 'battery.kicad_sch', 'Neo-81 main board: LiPo connector + voltage sense', 'A4', '6',
               comments=('BOM_DRAFT.md block 7',))
    sh.part('Connector_Generic_MountingPin:Conn_01x02_MountingPin', 'J3', 'LiPo JST PH 2-pin', 40, 30,
            nets={'1': 'VBAT', '2': 'GND', 'MP': 'NC'},
            fp='Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal', **info('C295747'))
    res(sh, 'R20', '100k', 'C25803', 70, 26, 'VBAT', 'VBAT_SENSE')
    res(sh, 'R21', '82k', 'C23254', 70, 38, 'VBAT_SENSE', 'GND')
    cap(sh, 'C36', '100nF 50V', 'C14663', 'C0603', 78, 38, 'VBAT_SENSE', 'GND')
    notes(sh, 5, 52, [
        'J3: JST S2B-PH-SM4-TB. ASSUMPTION: pin 1 = cell +, pin 2 = cell -. Hobby LiPos with JST PH',
        '  plugs come wired both ways: check the cell you buy against the silkscreen before plugging in.',
        '  Mounting tabs (MP) left unconnected.',
        '- Divider R20/R21 -> PC0 (ADC123_INP10): 4.2 V x 82/182 = 1.89 V. C36 is the ADC hold cap',
        '  (45 kOhm source >> 1150 Ohm R_AIN): sample no faster than every ~50 ms.',
        '- The divider draws 23 uA permanently (~0.55 mAh/day).',
        'OPEN DECISION 1 (LiPo size): measure the old 4 x AAA compartment. Default: 2-wire cell with',
        '  built-in protection (PCM), no NTC; firmware sets ICHG = 0.5 C.',
        'VBAT has its PWR_FLAG and test pad (TP2) on the Charger sheet.',
    ])
    return sh


def usbc():
    sh = Sheet('USB-C', 'usb_c.kicad_sch', 'Neo-81 main board: USB-C receptacle, CC sense, ESD', 'A4', '7',
               comments=('BOM_DRAFT.md block 6; PARTS_VERIFICATION.md (USB detection)',))
    sh.part('JP-USB-C:TYPE-C-31-M-12', 'J2', 'TYPE-C-31-M-12', 40, 35, nets={
        'GND': 'GND', 'VBUS': 'VBUS', 'CC1': 'CC1', 'CC2': 'CC2', 'DP1': 'USB_D+', 'DP2': 'USB_D+',
        'DN1': 'USB_D-', 'DN2': 'USB_D-', 'SBU1': 'NC', 'SBU2': 'NC'},
        groups=[(['EH'], 'GND', 270)], stub=3, **info('C165948'))
    res(sh, 'R16', '5.1k', 'C23186', 62, 48, 'CC1', 'GND')
    res(sh, 'R17', '5.1k', 'C23186', 68, 48, 'CC2', 'GND')
    res(sh, 'R18', '10k', 'C25804', 80, 20, 'CC1', 'CC1_ADC', orient='h')
    res(sh, 'R19', '10k', 'C25804', 80, 28, 'CC2', 'CC2_ADC', orient='h')
    cap(sh, 'C38', '100nF 50V', 'C14663', 'C0603', 95, 24, 'CC1_ADC', 'GND')
    cap(sh, 'C39', '100nF 50V', 'C14663', 'C0603', 102, 24, 'CC2_ADC', 'GND')
    sh.part('Power_Protection:TPD4E05U06DQA', 'U6', 'TPD4E05U06DQAR', 85, 50, nets={
        '1': 'USB_D+', '2': 'USB_D-', '4': 'CC1', '5': 'CC2', 'GND': 'GND',
        '6': 'NC', '7': 'NC', '9': 'NC', '10': 'NC'}, **info('C138714'))
    notes(sh, 5, 62, [
        '- D+/D- go straight to PA12/PA11 (OTG_FS internal PHY, no series resistors).',
        '- R16/R17 5.1k Rd on CC1/CC2: without them a USB-C source never turns VBUS on.',
        '- R18/R19 10k series + C38/C39 hold caps -> PC4/PC5 (TT_a). The MCU can be unpowered while',
        '  CC is live (flat battery). CC on Rd: < 0.66 V default USB, 0.66-1.23 V 1.5 A, > 1.23 V 3 A.',
        '- U6 ESD on D+, D-, CC1, CC2: place at the connector, shortest GND path. Never on VBUS.',
        '- No VBUS cap here: C18 (1 uF, Charger sheet) is the only cap at attach (USB limit 10 uF).',
        '  VBUS PWR_FLAG is on the Charger sheet. SBU1/SBU2 unused. Shell (EH) to GND.',
    ])
    return sh


def backlight():
    sh = Sheet('Backlight', 'backlight.kicad_sch', 'Neo-81 main board: AW9364 backlight driver', 'A4', '8',
               comments=('BOM_DRAFT.md block 8, corrected 2026-11-27: AW9364 is a current SINK (datasheet Fig 2)',))
    sh.part('Neo81:AW9364DNR', 'U7', 'AW9364DNR', 50, 32, nets={'VIN': 'SYS', 'EN': 'BL_EN'},
            groups=[(['LED1', 'LED2', 'LED3', 'LED4'], 'LEDK', 0), (['PGND', 'AGND', 'EP'], 'GND', 270)],
            **info('C401007'))
    cap(sh, 'C37', '1uF 50V', 'C15849', 'C0603', 30, 40, 'SYS', 'GND')
    notes(sh, 5, 52, [
        'AW9364 is a 4-channel low-side current SINK: Figure 2 of the datasheet (V2.3) puts the LED',
        'anodes on VIN and each cathode into LEDx ("LEDx: connect to the LED cathode", pin table).',
        'The panel has 4 separate anodes and ONE common cathode, so:',
        '  - panel LEDA (carrier FFC 4, 5) -> SYS, the same supply as VIN (Display FFC sheet);',
        '  - panel LEDK (carrier FFC 2, 3) -> LED1-LED4 joined (net LEDK).',
        '  Four 20 mA sinks in parallel = 80 mA total. The datasheet does not show joined outputs;',
        '  each sink regulates its own current, and how the 4 LEDs share it depends on their Vf match.',
        '- Headroom: VIN = Vf + Vdropout (50 mV typ at 20 mA): constant current down to SYS ~ 3.25-3.45 V.',
        '- EN <- PD12 (BL_EN), 150k internal pull-down. Brightness: EN low > 2.5 ms (off), then n rising',
        '  edges (high/low 0.5-500 us), stay high. No TIM4 PWM.',
        '- EP and PGND/AGND to GND copper (0.44 W max dissipation).',
    ])
    return sh


def ffc():
    sh = Sheet('Display FFC', 'display_ffc.kicad_sch', 'Neo-81 main board: 40-pin FFC to the display carrier', 'A4', '9',
               comments=('BOM_DRAFT.md block 9; carrier J2 pinout from display-carrier.kicad_sch (netlist)',))
    carrier = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'carrier_j2.json')))
    nets = {'MP': 'GND'}
    for n in range(1, 41):
        sig = carrier[str(41 - n)]            # OPEN DECISION 4: type A cable, mirrored
        nets[str(n)] = {'LEDA': 'SYS'}.get(sig, sig)
    # join runs of adjacent identical power pins
    groups, run = [], []
    for n in range(1, 42):
        net = nets.get(str(n))
        if run and net == nets[run[-1]] and net in ('GND', '+3V3'):
            run.append(str(n)); continue
        if len(run) > 1:
            groups.append((run, nets[run[0]], 180))
        run = [str(n)] if n <= 40 else []
    for g, _, _ in groups:
        for k in g:
            nets.pop(k)
    sh.part('Connector_Generic_MountingPin:Conn_01x40_MountingPin', 'J4', 'FPC-05F-40PH20', 60, 42, nets=nets,
            groups=groups, stub=3, fp='EasyEDA:FPC-SMD_40P-P0.50_FPC-05F-40PH20', **info('C2856812'))
    tbl = ['J4 pin -> carrier J2 pin (signal):']
    for n in range(1, 41):
        tbl.append('%2d -> %2d  %s' % (n, 41 - n, carrier[str(41 - n)]))
    sh.text('\n'.join(tbl[:21]), 76, 12, 1.0)
    sh.text('\n'.join(tbl[21:]), 90, 13.5, 1.0)
    notes(sh, 5, 12, [
        'OPEN DECISION 4 (FFC cable/J4 mapping):',
        'wired default = type A cable,',
        'J4 MIRRORED: J4 pin n carries',
        'carrier J2 pin 41 - n.',
        'Alternative: type B cable (route',
        'folds over once), J4 numbered',
        'the same as the carrier.',
        'Nets are named by signal; check',
        'against the carrier table before',
        'ordering. Cable: Kinghelm',
        'KH-FFC-A0.5-40P-100MM (C2859463),',
        'length not final.',
        '',
        'Panel LEDA -> SYS (AW9364 sinks',
        'on LEDK; Backlight sheet).',
        'Mounting tabs -> GND, as on the',
        'carrier.',
    ])
    return sh


def flash():
    sh = Sheet('QSPI Flash', 'qspi_flash.kicad_sch', 'Neo-81 main board: W25Q128JV QUADSPI flash (user data)', 'A4', '10',
               comments=('BOM_DRAFT.md block 5',))
    sh.part('Memory_Flash:W25Q128JVS', 'U5', 'W25Q128JVSIQ', 50, 35, nets={
        '1': 'QSPI_NCS', '6': 'QSPI_CLK', '5': 'QSPI_IO0', '2': 'QSPI_IO1', '3': 'QSPI_IO2', '7': 'QSPI_IO3',
        'VCC': '+3V3', 'GND': 'GND'}, **info('C97521'))
    res(sh, 'R15', '10k', 'C25804', 24, 28, '+3V3', 'QSPI_NCS')
    cap(sh, 'C35', '100nF 50V', 'C14663', 'C0603', 68, 35, '+3V3', 'GND')
    notes(sh, 5, 55, [
        'User data only (no XIP). QUADSPI bank 1, indirect mode.',
        '- R15: /CS pull-up keeps the flash deselected while the STM32 is in reset (W25Q sec. 4.1).',
        '- No pull-ups on IO2 (/WP) and IO3 (/HOLD): on the -IQ part QE = 1 is factory-fixed.',
        '- C35 at VCC. Footprint: KiCad SOIC-8 5.3 x 5.3 mm (208 mil).',
        '- Sector erase up to 400 ms: no erases below the low-battery warning.',
    ])
    return sh


KEYFP_SMALL = {'SW14', 'SW25', 'SW34', 'SW103'}     # as in neo81-v1


def keypad():
    sh = Sheet('Keypad', 'keypad.kicad_sch', 'Neo-81 main board: keypad pads (copper only)', 'A3', '11',
               comments=('BOM_DRAFT.md block 10; wiring and refs as neo81-v1/keypad.kicad_sch',))
    for r in range(1, 11):
        for c in range(1, 6):
            ref = 'SW%d%d' % (r, c)
            if (r, c) == (10, 1):
                n1, n2, val = 'GND', 'QON', 'ON'
            else:
                n1, n2, val = 'KeyCol%d' % c, 'KeyRow%d' % r, 'R%dC%d' % (r, c)
            fpn = 'softKey:softkeyViaImageSmallPads' if ref in KEYFP_SMALL else 'softKey:softkeyViaImage3'
            x, y = 14 + (c - 1) * 30, 12 + (r - 1) * 9
            sh.part('Switch:SW_Push', ref, val, x, y, nets={'1': n1, '2': n2}, fp=fpn, bom=False, pos=False,
                    ds='~', fieldpos=((x, y - 2), (x, y + 2), None))
    notes(sh, 5, 104, [
        'Copper pads under the reused TI-81 rubber mat (carbon pills): no BOM parts, no position-file entries. ENIG required.',
        '49 matrix keys (KeyRow1-10 x KeyCol1-5) + ON (SW101: QON -> GND; PA0/WKUP0 sees it through D2 on the Charger sheet, active low, internal pull-up).',
        'Row 10 / Col 1 is the ON key, as in neo81-v1, so the TI-81\'s 50 keys need 50 pads (BOM_DRAFT counted 51).',
        'Pad positions and outline copied from neo81-v1, which traced the original TI-81 board (2026-11-27). Confirm with a 1:1 print.',
        'No series resistors or ESD parts (BOM_DRAFT block 10): assumes the mat fully covers the pads.',
    ])
    return sh


# =====================================================================================
def root(sheets):
    sh = Sheet('', 'h7b0-board.kicad_sch', 'Neo-81 main board (STM32H743)', 'A4', '1',
               comments=('Rev 1. Parts: hardware/h7b0-board/BOM_DRAFT.md; pins: PIN_PLAN.md',
                         'Generated 2026-11-27 from BOM_DRAFT/PIN_PLAN, then maintained in KiCad'))
    extra = []
    for i, s in enumerate(sheets):
        col, row = divmod(i, 5)
        extra.append(sheet_symbol(s, 8 + col * 36, 8 + row * 10, w=30, h=7))
    notes(sh, 8, 60, [
        'Power tree:',
        '  USB-C VBUS -> BQ25895 -+- SYS -+-> RT8059 -> +3V3 -> MCU, W25Q128, panel logic',
        '                         |       +-> AW9364 -> panel backlight',
        '                         +- PMID (VBUS, or boost on battery) -> Q1 switch -> +5V (Pi Zero 2 W)',
        '                         +- BAT <-> LiPo (JST PH)',
        'Inter-sheet signals use global labels; supplies use power symbols (GND, +3V3, VBUS,',
        '+5V) or global labels (SYS, VBAT). Open decisions are marked on each sheet.',
    ])
    extra.append([S('sheet_instances'), [S('path'), '/', [S('page'), '1']]])
    return sh, extra


def main():
    sheets = [mcu(), charger(), buck(), pi5v(), battery(), usbc(), backlight(), ffc(), flash(), keypad()]
    rsh, extra = root(sheets)
    for s in sheets:
        open(os.path.join(OUT, s.fname), 'w').write(s.render())
    open(os.path.join(OUT, rsh.fname), 'w').write(rsh.render(root_extra=extra))
    bdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build')
    os.makedirs(bdir, exist_ok=True)
    json.dump({'%s|%s' % k: v for k, v in INTENDED.items()}, open(os.path.join(bdir, 'intended.json'), 'w'),
              indent=0, sort_keys=True)
    print('refs:', len(ALLREFS), 'pins:', len(INTENDED))


if __name__ == '__main__':
    main()
