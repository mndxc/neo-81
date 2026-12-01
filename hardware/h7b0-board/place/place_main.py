"""Component placement for the main board (rev 1): first pass 2026-11-28,
revised the same day by the routing plan's stage 0 review (charger, J3, 3V3 buck).

Run from hardware/h7b0-board with KiCad's bundled Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3 place/place_main.py

It moves every non-keypad footprint except J2 (fixed on the bottom tab) to the
back side (B.Cu) at the positions below, redraws the planning outlines on
Dwgs.User, checks courtyard overlaps and keep-outs, and saves. It never touches
the outline, the SW keypad footprints, J2, tracks or zones. Re-running gives
the same board. Once parts are moved by hand in KiCad, KiCad is the source of
truth: don't re-run this over those edits.

Coordinates below are in the neo81-v1 frame (board x 50-122.3, y 112.7-227.8),
seen from the FRONT (KiCad's view). The board was moved to the middle of the
A4 sheet on 2026-11-28, so KiCad position = (x + OX, y + OY); OX, OY are set
below. All numbers in this file's tables and comments use the old frame, so a
part at larger x is further right when the board is viewed from the keypad
side and further LEFT when viewed from the back.

Zones (assumptions, drawn on Dwgs.User):
  * Carrier overlap: the display carrier lies over the board's back up to
    y ~119.7. No parts above y 120.5.
  * FFC corridor: x 70.2-97.2 from the carrier J2 (y 116.5) down to J4
    (mouth y 157). The cable lies flat here, so only low parts (<= ~1.2 mm:
    0603/0805 passives, crystals, QFN/DFN) go under it.
  * Battery recess (estimated from IMG_4386 / IMG_4379, +-3 mm): x 59-113.5,
    y 141-212. The bays are open on the board side, so the cell faces the
    parts: board back -> case is 10.5 mm (caliper, 2026-11-28), minus the
    8 mm cell and ~0.8 mm sheet/swelling leaves ~1.7 mm, so only low parts
    (<= 1.2 mm) over the cell. J4 (2.0 mm) has to be there for the 50 mm
    cable; flagged (CASE_MEASUREMENTS.md, open: where the recess starts).
  * Zoning (user, 2026-11-28): lower section = cell, apart from the USB and
    power parts in the bottom band; most other parts from J4 up.
  * Tall parts (LQFP, SOIC, inductors, JST, USB-C) go anywhere outside the
    cell (10.5 mm there): top band, the strips beside the cell, bottom band.
  * U1 stays top-left (decision 2026-11-28, ROUTING_PLAN.md "Decision: U1
    stays top-left", which also records the way back to a top-middle U1).
"""
import pcbnew

B = pcbnew.LoadBoard('h7b0-board.kicad_pcb')
MM = pcbnew.FromMM
ToMM = pcbnew.ToMM
OX, OY = 62.5, -65.0   # neo81-v1 frame -> KiCad sheet (board centred on A4)

# ref: (x, y, rotation in degrees as KiCad shows it for a back-side part)
P = {
    # ---- MCU, top-left band. Rot 180 on the back: pins 1-25 face +x
    # (toward the corridor: crystals, NRST, VDDA), 26-50 face +y, 51-75
    # face -x (board edge), 76-100 face -y. It sits ~2.5 mm into the FFC
    # corridor (LQFP 1.6 mm under the cable; flagged).
    'U1': (64.0, 131.0, 180),
    # +x side, pins 1-25 run y 125.0 -> 137.0: VDD6 127.5, LSE 8/9
    # 128.5/129.0, VSS10/VDD11 129.5/130.0, HSE 12/13 130.5/131.0,
    # NRST14 131.5, VBAT_SENSE15 132.0, VSS19 134.0, VDDA20/21 134.5/135.0.
    'C1': (74.5, 127.3, 0),     # VDD6
    'C2': (74.5, 129.8, 0),     # VDD11
    # Y1/Y2/C2/C14-C17: superseded 2026-11-28 by route/route_crystals.py (absolute coords there)
    'Y2': (78.6, 129.0, 90),    # 32.768 kHz, LSE pins 8/9
    'C16': (81.8, 127.9, 0),
    'C17': (81.8, 130.1, 0),
    'Y1': (78.8, 134.4, 90),    # 8 MHz, HSE pins 12/13
    'C14': (82.7, 132.6, 0),
    'C15': (82.7, 136.2, 0),
    'C10': (74.5, 134.6, 0),    # VDDA 20/21
    'C11': (74.5, 136.3, 0),
    'C9': (74.5, 138.0, 0),
    'FB1': (78.8, 139.6, 0),
    'C13': (74.4, 132.3, 0),    # NRST, at pin 14 (moved 2026-11-28 from (86.0, 131.5, 90), 14 mm away)
    'R21': (88.0, 131.5, 90),   # VBAT divider at the ADC pin (PC0)
    'R20': (88.0, 135.0, 90),
    'C36': (89.7, 131.5, 90),
    # -y side, pins 76-100 run x 58.0 -> 70.0: BOOT0 94 67.0, I2C 95/96
    # 67.5/68.0, VSS99/VDD100 69.5/70.0. Only 1.65 mm to the carrier strip.
    'C3': (71.0, 121.4, 180),   # VDD100 (180: GND pad by pin 99; stage 4)
    'R1': (67.6, 121.4, 0),     # BOOT0 pull-down
    'R8': (74.4, 121.4, 0),     # I2C1 SCL pull-up
    'R9': (77.8, 121.4, 0),     # I2C1 SDA pull-up
    'JP1': (89.5, 122.0, 0),    # BOOT0 DFU jumper
    # -x side, pins 51-75 run y 137.0 -> 125.0: USB 70/71 127.5/127.0,
    # SWDIO72 126.5, VCAP73 126.0, VDD75 125.0. 4 mm to the board edge.
    'C4': (53.9, 124.6, 270),   # VDD75 (270: stage 4)
    'C8': (53.9, 127.7, 270),   # VCAP73; turned 2026-11-30 (stage 3): VCAP pad faces pin 73, clear of the D+/D- via pair
    # J1 (Tag-Connect) removed 2026-11-30 (schgen/drop_j1.py): its spot is fan-out room.
    # +y side, pins 26-50 run x 70.0 -> 58.0: VDD27 69.5, CC1/CC2 67.0/66.5,
    # VCAP48 59.0, VSS49/VDD50 58.5/58.0.
    'C12': (69.7, 141.3, 270),  # VDD27 (270: +3V3 pad under pin 27; stage 4)
    'C6': (63.5, 141.5, 0),     # 4.7 uF bulk
    'C7': (59.4, 141.3, 270),   # VCAP48 (270: VCAP pad under pin 48; stage 4)
    'C5': (57.7, 141.3, 270),   # VDD50 (270: +3V3 pad under pin 50; stage 4)
    'R18': (66.6, 144.4, 90),   # CC1 10k
    'R19': (68.3, 144.4, 90),   # CC2 10k
    'C38': (66.6, 147.7, 90),
    'C39': (68.3, 147.7, 90),

    # ---- QSPI flash. Moved by hand in KiCad 2026-11-28 (next to the MCU,
    # inside the FFC corridor: flagged, ROUTING_PLAN.md). Values below
    # mirror the board; the first-pass spot was U5 (103.0, 125.0, 0).
    'U5': (89.2, 126.4, 180),
    'C35': (83.6, 125.2, 270),  # +3V3 pad 2 mm from pin 8 (VCC)
    'R15': (94.8, 125.0, 90),   # NCS pad beside pin 1

    # ---- 3V3 buck, top-right band (L2 is 2 mm tall). U3 at 180 deg puts
    # LX (pin 3) bottom-right, facing L2; VIN (4) bottom-left with C32 right
    # under it; FB (5) top-left with the divider above, away from LX.
    # (Stage 0 review, 2026-11-28; RT8059 "Layout Considerations".)
    'U3': (108.6, 134.4, 180),
    'L2': (113.1, 135.35, 0),   # pad 1 (LX) 1.8 mm from pin 3
    'C32': (108.0, 137.4, 0),   # SYS in, 10 uF, at VIN
    'C26': (108.3, 139.4, 0),   # SYS in, 4.7 uF
    'C27': (114.8, 138.8, 0),   # 3V3 out
    'C28': (118.8, 138.8, 0),
    'R24': (106.8, 131.65, 0),   # FB divider, at FB (pin 5)
    'R11': (106.8, 130.0, 180),
    'R10': (103.6, 130.0, 0),
    'C29': (103.6, 131.65, 0),
    'TP5': (118.3, 130.0, 0),   # +3V3

    # ---- Display FFC + backlight (J4 placed for the 50 mm cable)
    'J4': (83.69, 161.2, 0),    # mouth toward the display, y ~157
    'U7': (100.6, 160.0, 180),  # AW9364: LEDK pins (5-8) face J4 48/49 (stage 2)
    'C37': (100.6, 163.0, 180), # SYS 1 uF at U7, SYS pad toward pin 3 (stage 2)

    # ---- USB-C path, bottom band
    'U6': (86.33, 216.6, 90),   # ESD right behind J2
    'R16': (90.3, 216.6, 270),  # CC1 Rd (right: J2's CC1 and U6 pin 1 are on the right; swapped 2026-11-29); 270 since stage 3: CC pad north
    'R17': (82.4, 216.6, 270),  # CC2 Rd (left); 270 since stage 3: CC pad north

    # ---- Charger, bottom-right band (stage 0 review, 2026-11-28; BQ25895
    # SLUSC88C §11.1 priority list). U2 at 180 deg: SW/BTST/REGN/PMID face
    # up into the via-friendly row gap; PGND/SYS/BAT face L1 (left);
    # VBUS/STAT/I2C face right; INT/OTG/ILIM/TS/QON face down. U2's thermal
    # vias reach F.Cu, so its pad stays in the keypad-pad gap x 103.95-110.18.
    'U2': (108.2, 216.6, 180),
    'C19': (110.5, 212.85, 0),  # PMID, 22 uF: PMID pad right over pin 23
    'C30': (110.5, 210.75, 0),  # PMID stack (C31 removed 2026-11-28)
    'C21': (107.7, 212.35, 90), # BTST: pad 1 over pin 21, pad 2 to SW
    'C20': (107.6, 209.0, 90),  # REGN, fed straight up past C21
    'L1': (103.15, 215.0, 270), # SW pad (top) 3 mm from pins 19/20; SYS pad level with pins 15/16
    'C22': (103.95, 218.15, 180),# SYS, between L1 and the SYS pins
    'C23': (101.62, 219.0, 270), # SYS, under L1's SYS pad
    'C24': (103.95, 219.75, 180),# VBAT, at the BAT pins' run to J3
    'C18': (112.8, 215.35, 0),  # VBUS at U2 pin 1
    'R4': (108.2, 220.8, 270),  # ILIM, under pin 10
    'R7': (115.2, 219.6, 0),    # OTG pull-down
    'R6': (115.2, 221.2, 180),  # CHG_INT pull-up
    'R3': (115.2, 222.8, 180),  # TS divider: both turned 180 deg (2026-11-28) so
    'R2': (118.8, 222.8, 180),  # their TS pads sit side by side (GND | TS TS | REGN)
    'D1': (118.8, 219.6, 0),    # STAT LED (on the back: bench use only)
    'R5': (118.8, 221.2, 0),
    'TP1': (105.1, 142.0, 0),   # SYS, at the buck input (stage 2)
    'TP2': (102.3, 222.6, 0),   # VBAT, by the VBAT vias (stage 2; clear of the notch)

    # ---- Battery connector, next to the charger (mouth up, toward the
    # cell): BAT run ~12 mm instead of ~48 mm. Moved 2026-11-28.
    'J3': (96.15, 219.0, 0),
    'R20_': None,
    'D2': (72.5, 215.0, 0),     # ON pad -> QON
    'TP3': (71.5, 219.5, 0),    # QON
    'TP4': (74.8, 219.5, 0),    # GND

    # ---- Pi Zero 2 W: 5 V boost from SYS (U8 TPS61023), pads on the right
    # edge strip. Replaced the PMID switch (Q1, Q2, R12, R13, C33) and C31 on
    # 2026-11-28 (BOM correction 11); placed and routed by route/pi_boost.py,
    # positions copied back here. Tall parts (L3, the 0805 caps) at old-frame
    # x >= 117.5, outside the cell recess even if it is 3 mm wider than estimated.
    'U8': (119.8, 169.3, 90),   # GND/SW/VOUT row faces L3
    'L3': (119.8, 165.0, 270),  # SYS pad up (feed from the trunk), SW pad down
    'C40': (118.1, 169.5, 90),  # VIN cap beside VIN/GND
    'C41': (120.1, 172.2, 180), # output caps under U8
    'C42': (120.1, 174.4, 180),
    'R25': (120.3, 176.7, 180), # FB divider + feed-forward
    'C43': (120.3, 178.3, 180),
    'R26': (118.0, 177.7, 270),
    'R14': (115.1, 172.25, 180),# PI_EN pull-down
    'J5': (119.6, 185.5, 180),  # pins 1 -> 6 run down the edge
    'R22': (116.2, 188.0, 90),  # UART series, at J5
    'R23': (116.2, 191.2, 90),

    # ---- Bring-up test pads and unfitted headers (added 2026-11-28,
    # schgen/add_testpoints.py). All flat pads on the back; each sits next to
    # the part its net already touches, so the stubs stay short. Pads in the
    # battery recess are fine (0 mm tall); a header soldered to J6/J7 is for
    # bench use with the board out of the case.
    'J6': (54.6, 155.0, 0),     # SWD + USART1 debug, left edge strip
    'J7': (57.8, 181.0, 0),     # spare GPIO 2x9, left edge strip (clear of the y 182 notch)
    'TP31': (61.5, 144.6, 0),   # VCAP, near C7
    'TP32': (82.6, 139.6, 0),   # VDDA, at FB1
    'TP33': (88.0, 138.0, 0),   # VBAT_SENSE, under R20
    'TP34': (91.0, 138.0, 0),   # GND, MCU block
    'TP23': (79.2, 146.3, 0),  # QSPI CLK test pad beside the CLK route (place/place_stage8.py, 2026-12-01)
    # TP24-TP28: QSPI test pads right of U5 (place/place_stage8.py, 2026-12-01)
    'TP24': (98.0, 128.4, 0),
    'TP25': (100.5, 128.4, 0),
    'TP26': (95.5, 130.9, 0),
    'TP27': (98.0, 130.9, 0),
    'TP28': (100.5, 130.9, 0),
    'TP19': (111.9, 139.2, 0),  # SW_3V3, under L2 pad 1 (scope only; stage 2)
    'TP20': (112.1, 141.6, 0),  # GND, buck (stage 2: on the buck's GND pour)
    'TP29': (102.3, 157.3, 0),  # LEDK, above U7 (stage 2)
    'TP30': (105.0, 162.0, 0),  # BL_EN
    'TP12': (96.0, 201.0, 0),   # I2C1 SCL / SDA, CHG_INT, CHG_OTG row above the charger
    'TP13': (98.5, 201.0, 0),
    'TP14': (101.0, 201.0, 0),
    'TP15': (103.5, 201.0, 0),
    'TP9': (98.0, 204.0, 0),     # TS (must sit inside the JEITA window)
    'TP11': (101.0, 204.0, 0),  # STAT
    'TP18': (104.0, 204.0, 0),  # GND, charger
    'TP8': (107.6, 205.5, 0),   # REGN, above C20
    'TP7': (110.5, 205.5, 0),   # PMID, above C31
    'TP10': (101.0, 210.8, 0),  # SW_CHG, above L1 (scope only)
    'TP6': (94.0, 211.5, 0),    # VBUS, above J3 on the J2 -> C18 run
    'TP17': (115.9, 174.4, 0),  # PI_EN, by R14 (2026-11-28, route/pi_boost.py)
    'TP16': (117.9, 181.4, 0),  # +5V, beside the lane to J5 (2026-11-28)
    'TP21': (90.3, 213.0, 0),   # CC1, above R16
    'TP22': (82.4, 213.0, 0),   # CC2, above R17
}
P.pop('R20_')

# Planning outlines on Dwgs.User: (x1, y1, x2, y2, label)
ZONES = [
    (50.0, 112.75, 122.4, 119.7, 'carrier overlap (no parts)'),
    (70.2, 116.5, 97.2, 157.0, 'FFC corridor (low parts only)'),
    (59.0, 141.0, 113.5, 212.0, 'battery recess, estimated (low parts only)'),
]
# Keep-out circles around holes: (x, y, radius)
HOLES = [(65.0, 117.1, 3.5), (107.35, 117.1, 3.5), (79.0, 152.25, 3.0),
         (117.73, 152.4, 2.0), (78.83, 222.1, 2.0),
         (67.13, 223.55, 1.6), (105.23, 223.55, 1.6)]  # last two: bottom-edge notches

TAG = 'place_main.py'


def place():
    for ref, (x, y, rot) in P.items():
        f = B.FindFootprintByReference(ref)
        assert f is not None, ref
        if not f.IsFlipped():
            f.Flip(f.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        f.SetOrientationDegrees(rot)
        f.SetPosition(pcbnew.VECTOR2I(MM(round(x + OX, 4)), MM(round(y + OY, 4))))


def draw_zones():
    old = [d for d in B.GetDrawings() if d.GetLayer() == pcbnew.Dwgs_User]
    for d in old:
        B.Delete(d)
    for x1, y1, x2, y2, label in ZONES:
        r = pcbnew.PCB_SHAPE(B)
        r.SetShape(pcbnew.SHAPE_T_RECT)
        r.SetStart(pcbnew.VECTOR2I(MM(round(x1 + OX, 4)), MM(round(y1 + OY, 4))))
        r.SetEnd(pcbnew.VECTOR2I(MM(round(x2 + OX, 4)), MM(round(y2 + OY, 4))))
        r.SetLayer(pcbnew.Dwgs_User)
        r.SetWidth(MM(0.15))
        B.Add(r)
        t = pcbnew.PCB_TEXT(B)
        t.SetText(label)
        t.SetLayer(pcbnew.Dwgs_User)
        t.SetTextSize(pcbnew.VECTOR2I(MM(0.8), MM(0.8)))
        t.SetTextThickness(MM(0.12))
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
        t.SetPosition(pcbnew.VECTOR2I(MM(round(x1 + 0.5 + OX, 4)), MM(round(y2 - 0.8 + OY, 4))))
        B.Add(t)
    for x, y, r in HOLES:
        c = pcbnew.PCB_SHAPE(B)
        c.SetShape(pcbnew.SHAPE_T_CIRCLE)
        c.SetCenter(pcbnew.VECTOR2I(MM(round(x + OX, 4)), MM(round(y + OY, 4))))
        c.SetEnd(pcbnew.VECTOR2I(MM(round(x + r + OX, 4)), MM(round(y + OY, 4))))
        c.SetLayer(pcbnew.Dwgs_User)
        c.SetWidth(MM(0.15))
        B.Add(c)


def check():
    """Courtyard overlaps among back-side parts, hole keep-outs, the
    carrier strip, and tall parts in the low zones."""
    TALL = {'U1', 'U5', 'L1', 'L2', 'L3', 'J3', 'J2'}
    boxes = {}
    for f in B.GetFootprints():
        if not f.IsFlipped():
            continue
        cy = f.GetCourtyard(pcbnew.B_CrtYd)
        bb = cy.BBox() if cy.OutlineCount() else f.GetBoundingBox(False)
        x1, y1, x2, y2 = (ToMM(v) for v in (bb.GetX(), bb.GetY(), bb.GetRight(), bb.GetBottom()))
        boxes[f.GetReference()] = (x1 - OX, y1 - OY, x2 - OX, y2 - OY)   # back to this file's frame
    bad = 0
    refs = sorted(boxes)
    for i, a in enumerate(refs):
        ax1, ay1, ax2, ay2 = boxes[a]
        for b in refs[i + 1:]:
            bx1, by1, bx2, by2 = boxes[b]
            if ax1 < bx2 and bx1 < ax2 and ay1 < by2 and by1 < ay2:
                print(f'overlap {a} {b}')
                bad += 1
        for hx, hy, hr in HOLES:
            nx, ny = min(max(hx, ax1), ax2), min(max(hy, ay1), ay2)
            if (nx - hx) ** 2 + (ny - hy) ** 2 < hr ** 2:
                print(f'hole keep-out {a} ({hx}, {hy})')
                bad += 1
        if ay1 < 120.5:
            print(f'carrier strip {a} top {ay1:.2f}')
            bad += 1
        if a in TALL:
            for zx1, zy1, zx2, zy2, label in ZONES[1:]:
                if ax1 < zx2 and zx1 < ax2 and ay1 < zy2 and zy1 < ay2:
                    print(f'tall part {a} in {label}')
    print(f'{len(P)} placed, {bad} problems')
    return bad


place()
draw_zones()
check()
B.Save('h7b0-board.kicad_pcb')
