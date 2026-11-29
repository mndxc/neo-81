"""Routing stage 2 (ROUTING_PLAN.md): the power stage.

Run from hardware/h7b0-board with KiCad's bundled Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3 route/route_power.py
then fill the zones and check:
  kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb

FROZEN 2026-11-28 -- kept as a record; DO NOT RE-RUN. Its copper used to sit
in one KiCad group, "ROUTE_STAGE2", so a re-run could find and replace it.
After the user's stage 2 review the group was dissolved: 149 items in one group
made small hand edits awkward. A re-run would now find no group and draw a
second copy of everything over the board's (possibly hand-edited) copper. The
guard below stops it. Make later stage 2 changes by hand in KiCad or with a
small one-off script. Coordinates are sheet coordinates (mm), as KiCad shows
them.

What it routes (layer plan in ROUTING_PLAN.md "Stage 2"):
  * Charger U2 (BQ25895), TI SLUSC88C §11.1 order: PMID caps, SW node, BTST,
    REGN, SYS caps, BAT cap, VBUS cap, PGND. Power nets are B.Cu zones
    (solid pad connections) shaped by hand; the zone filler keeps the
    clearances. SW is kept small: L1 pad, pins 19/20, C21 and TP10 only.
  * VBUS J2 -> C18/U2: B.Cu at both ends, an In2 pour in between (5 vias at
    J2, 3 at C18; up to 3 A; vias kept off the keypad mask openings). VBAT J3 -> C24/U2: In2 + In3 pours (3 + 3 vias).
  * SYS: B.Cu round the charger, then a 2.0 mm In3 trunk up the column gap
    to U7/J4 (backlight LEDA) and the RT8059 input. EN is tied to SYS
    through its own via (no room round U3 on B.Cu).
  * RT8059 U3: VIN cap C32 at pin 4, GND pin 2 to C32 under the body, LX to
    L2, FB divider kept above FB away from LX, +3V3 pour round L2/C27/C28
    with vias to the In3 +3V3 plane.
  * AW9364 U7: SYS to pin 3 and C37, LEDK to J4 48/49 and TP29, EP to GND.
  * Pi switch: PMID strip to Q1 S, gate network, +5V on B.Cu up the right
    edge to J5 pins 1/2.
  Signals near the charger (STAT, I2C, INT, OTG, TS, QON, REGN -> R2) and
  PI_EN are left for stage 8; the copper here leaves them room.

Every via is checked against the keypad keep-outs (KP_NOVIA_*): all vias are
through vias and reach the keypad pads on F.Cu.
"""
import sys

sys.exit('route_power.py is frozen (2026-11-28): its group was dissolved, so a '
         're-run would duplicate the stage 2 copper. See the docstring.')

import pcbnew  # noqa: E402  (kept so the record still reads as a script)

PCB = 'h7b0-board.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
MM = pcbnew.FromMM
F, BK = pcbnew.F_Cu, pcbnew.B_Cu
IN2, IN3 = pcbnew.In2_Cu, pcbnew.In3_Cu
GROUP = 'ROUTE_STAGE2'

# ------------------------------------------------------------ clean slate
for g in list(B.Groups()):
    if g.GetName() == GROUP:
        for it in list(g.GetItems()):
            B.Delete(it)
        B.Delete(g)
for z in list(B.Zones()):
    if z.GetZoneName().startswith('PWR_'):
        B.Delete(z)

grp = pcbnew.PCB_GROUP(B)
grp.SetName(GROUP)
B.Add(grp)
BAD = []
KEEP = [z for z in B.Zones() if z.GetZoneName().startswith('KP_NOVIA_')]
# Via copper reaches F.Cu. Each key's F.Mask opening (a 6.4 mm circle round
# its pads) is bare copper where the carbon pill presses, so a via must stay
# outside it with a mask web: power nets 0.5 mm, everything else 0.25 mm
# (also enforced by h7b0-board.kicad_dru).
KP_AREAS = [g.GetEffectiveShape() for f in B.GetFootprints()
            if f.GetReference().startswith('SW')
            for g in f.GraphicalItems() if g.GetLayer() == pcbnew.F_Mask]
KP_AREAS += [p.GetEffectiveShape(pcbnew.F_Cu) for f in B.GetFootprints()
             if f.GetReference().startswith('SW') for p in f.Pads()]
KP_POWER = {'VBUS', 'VBAT', 'SYS', 'PMID', '+5V'}


def P(x, y):
    return pcbnew.VECTOR2I(MM(x), MM(y))


def net(name):
    n = B.FindNet(name)
    assert n is not None and n.GetNetCode() > 0, name
    return n


def path(layer, netname, w, pts):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        if abs(x1 - x2) < 1e-9 and abs(y1 - y2) < 1e-9:
            continue
        t = pcbnew.PCB_TRACK(B)
        t.SetStart(P(x1, y1))
        t.SetEnd(P(x2, y2))
        t.SetWidth(MM(w))
        t.SetLayer(layer)
        t.SetNet(net(netname))
        B.Add(t)
        grp.AddItem(t)


def via(netname, x, y, d=0.8, drill=0.4):
    for z in KEEP:
        if z.Outline().Collide(P(x, y), MM(d / 2)):
            BAD.append(f'via {netname} ({x}, {y}) in {z.GetZoneName()}')
    need = 0.5 if netname in KP_POWER else 0.25
    c = pcbnew.SHAPE_CIRCLE(P(x, y), MM(d / 2))
    if any(a.Collide(c, MM(need) - 1) for a in KP_AREAS):
        BAD.append(f'via {netname} ({x}, {y}) < {need} mm from a key mask opening')
    v = pcbnew.PCB_VIA(B)
    v.SetPosition(P(x, y))
    v.SetWidth(MM(d))
    v.SetDrill(MM(drill))
    v.SetViaType(pcbnew.VIATYPE_THROUGH)
    v.SetLayerPair(F, BK)
    v.SetNet(net(netname))
    v.SetIsFree(True)   # keep the net: most of these vias touch only zones
    B.Add(v)
    grp.AddItem(v)


def zone(name, layer, netname, prio, pts):
    z = pcbnew.ZONE(B)
    z.SetZoneName('PWR_' + name)
    z.SetLayer(layer)
    z.SetNetCode(net(netname).GetNetCode())
    z.SetAssignedPriority(prio)
    z.SetLocalClearance(MM(0.2))
    z.SetMinThickness(MM(0.2))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    o = z.Outline()
    o.NewOutline()
    for x, y in pts:
        o.Append(MM(x), MM(y))
    B.Add(z)


def rect(x1, y1, x2, y2):
    return [(x1, y1), (x2, y1), (x2, y2), (x1, y2)]


SW, BTST, REGN = '/Charger/SW_CHG', '/Charger/BTST', '/Charger/REGN'
GATE, DRV = '/Pi 5V/PI_GATE', '/Pi 5V/PI_GATE_DRV'
LX3, FB, FBM = '/Buck 3V3/SW_3V3', '/Buck 3V3/FB_3V3', '/Buck 3V3/FB_MID'

# Zone priorities: the In3 +3V3 plane is 0 (layer_plan.py); B.Cu local GND
# pours 1; power pours 2-6 (distinct so neighbours never tie).

# ===================================================== charger U2 (BQ25895)
# U2 at (170.7, 151.6), 180 deg. Left pins x 168.738: 13/14 VBAT (152.85/
# 152.35), 15/16 SYS, 17/18 PGND. Top pins y 149.637: 19/20 SW (169.45/
# 169.95), 21 BTST, 22 REGN, 23 PMID (171.45). Right x 172.662: 1 VBUS.
# Bottom y 153.562: 9 GND (170.95), 10 ILIM (170.45).

# --- SW node: L1 pad 1, pins 19/20, C21 pad 2, TP10. As small as it can be.
# The pour runs over pins 19/20 themselves (TI rule 2: wide enough for the
# ~3.8 A inductor current), not through 0.25 mm stubs as first drawn. The fill
# keeps 0.2 mm from pin 18, pin 21 + the BTST track, C21's BTST pad and the EP.
zone('SW', BK, SW, 5, [(163.6, 147.75), (168.95, 147.75), (168.95, 146.0),
                       (170.75, 146.0), (170.75, 147.15), (169.55, 147.15),
                       (169.55, 148.8), (170.1, 148.8), (170.1, 150.05),
                       (169.2, 150.05), (169.2, 149.2), (163.6, 149.2)])
path(BK, SW, 0.5, [(163.5, 145.8), (164.0, 147.9)])                 # TP10

# --- BTST (pin 21 straight up into C21 pad 1) and REGN (pin 22 up past C21
# to C20 and TP8; R2 at the TS divider is left for stage 8).
path(BK, BTST, 0.25, [(170.45, 149.637), (170.45, 148.2)])
# C20 pad 2 (GND) reaches x 170.825, so REGN steps right to x 171.1 to pass it.
path(BK, REGN, 0.2, [(170.95, 149.637), (170.95, 144.95), (171.1, 144.3),
                     (171.1, 141.3), (170.6, 140.8)])
path(BK, REGN, 0.3, [(170.95, 144.95), (170.4, 144.95)])             # into C20 pad 1

# --- PMID: pin 23 -> C19/C30/C31 column -> strip past C31 to TP7 and Q1 S.
zone('PMID', BK, 'PMID', 4, [(171.3, 149.0), (172.75, 149.0), (172.75, 142.75),
                             (177.6, 142.75), (177.6, 141.3), (173.9, 141.3),
                             (173.9, 139.6), (172.1, 139.6), (172.1, 141.3),
                             (171.3, 141.3)])
path(BK, 'PMID', 0.25, [(171.45, 149.637), (171.45, 148.8)])
path(BK, 'PMID', 0.4, [(177.15, 143.5), (177.275, 145.0), (177.325, 146.7)])  # R12, C33

# PMID cap grounds: local pour + 3 vias.
zone('GND_PMID', BK, 'GND', 1, rect(173.35, 142.95, 175.7, 148.55))
for y in (146.0, 147.0, 148.0):
    via('GND', 175.1, y)

# --- VBUS at the charger: pin 1 -> C18 pad 1 -> 4 vias down to In2.
zone('VBUS_C18', BK, 'VBUS', 3, [(172.9, 150.15), (173.75, 150.15), (173.75, 148.7),
                                 (178.8, 148.7), (178.8, 149.5), (175.0, 149.5),
                                 (175.0, 151.2), (173.75, 151.2), (173.75, 150.55),
                                 (172.9, 150.55)])
path(BK, 'VBUS', 0.25, [(172.662, 150.35), (174.35, 150.35)])
for x in (176.3, 177.3, 178.3):   # 3 vias: a 4th at 175.3 was 0.45 mm from SW105's pad
    via('VBUS', x, 149.05)
# C18 ground
path(BK, 'GND', 0.5, [(176.25, 150.35), (179.2, 150.1), (179.9, 150.4)])
via('GND', 179.2, 150.1)
via('GND', 179.9, 150.4)

# --- SYS round the charger: L1 pad 2, pins 15/16, C22, C23, 2 vias to the
# In3 trunk.
zone('SYS_CHG', BK, 'SYS', 6, [(163.55, 150.85), (166.3, 150.85), (166.3, 149.7),
                               (168.1, 149.7), (168.1, 151.2), (169.15, 151.2),
                               (169.15, 152.0), (167.75, 152.0), (167.75, 153.75),
                               (166.7, 153.75), (166.7, 152.5), (164.65, 152.5),
                               (164.65, 153.8), (163.55, 153.8)])
via('SYS', 167.7, 150.0)
via('SYS', 166.8, 150.2)

# --- VBAT: pins 13/14 down past C22 to C24, 3 vias; TP2.
zone('VBAT_U2', BK, 'VBAT', 2, [(167.9, 152.2), (169.15, 152.2), (169.15, 154.2),
                                (168.7, 154.2), (168.7, 157.0), (166.5, 157.0),
                                (166.5, 154.1), (167.9, 154.1)])
via('VBAT', 167.3, 156.6)
via('VBAT', 167.9, 156.3)
via('VBAT', 168.25, 155.3)   # 3 vias: up to ~3.8 A while boosting
path(BK, 'VBAT', 0.4, [(164.8, 157.6), (166.0, 156.6), (167.3, 156.6)])

# --- PGND: pins 17/18 and 9 to the exposed pad (its thermal vias reach the
# GND planes); ILIM to R4, R4 to GND.
path(BK, 'GND', 0.25, [(168.738, 150.35), (168.738, 150.85)])
path(BK, 'GND', 0.4, [(168.738, 150.6), (169.6, 150.6)])
path(BK, 'GND', 0.25, [(170.95, 153.4), (170.95, 152.8)])
path(BK, '/Charger/ILIM', 0.25, [(170.45, 153.97), (170.7, 154.6)])
path(BK, 'GND', 0.4, [(170.7, 156.6), (170.7, 158.0)])
via('GND', 170.7, 158.0, 0.6, 0.3)

# --- SYS/BAT cap grounds (C22, C23, C24): joined on B.Cu, 2 vias below.
path(BK, 'GND', 0.5, [(165.675, 153.15), (165.675, 154.75), (164.12, 154.775)])
zone('GND_CHG', BK, 'GND', 1, [(162.8, 154.25), (166.2, 154.25), (166.2, 155.4),
                               (164.9, 156.9), (162.8, 156.9)])
via('GND', 163.0, 156.2)
via('GND', 163.8, 156.5)
# C20 (REGN cap) ground and TP18.
path(BK, 'GND', 0.4, [(169.6, 143.05), (169.0, 143.05)])
via('GND', 169.0, 143.05, 0.6, 0.3)
path(BK, 'GND', 0.3, [(166.5, 139.0), (168.9, 141.0), (169.0, 143.05)])

# ===================================================== VBUS J2 -> charger
# J2 VBUS pads B4A9 (146.43, 156.5) and A4B9 (151.23, 156.5): each up to a
# row of vias; In2 pour from there to C18's vias.
path(BK, 'VBUS', 0.6, [(146.43, 156.2), (146.43, 155.2), (145.8, 154.4), (144.0, 154.4)])
for x in (144.0, 144.9):   # 2 vias: a 3rd at 145.8 touched SW103's mask opening
    via('VBUS', x, 154.4)
path(BK, 'VBUS', 0.6, [(151.23, 156.2), (151.23, 155.0), (152.0, 154.2), (154.7, 154.2)])
for x in (152.9, 153.8, 154.7):
    via('VBUS', x, 154.2)
path(BK, 'VBUS', 0.6, [(156.5, 146.5), (157.9, 146.5)])            # TP6
via('VBUS', 157.9, 146.5)
zone('VBUS_IN2', IN2, 'VBUS', 2, [(143.2, 153.4), (152.2, 153.4), (152.2, 145.0),
                                  (179.3, 145.0), (179.3, 149.8), (155.6, 149.8),
                                  (155.6, 155.3), (143.2, 155.3)])

# ===================================================== VBAT J3 -> charger
zone('VBAT_J3', BK, 'VBAT', 2, rect(155.9, 153.3, 158.6, 156.0))
for x in (156.4, 157.3, 158.2):
    via('VBAT', x, 154.1)
zone('VBAT_IN2', IN2, 'VBAT', 3, rect(155.8, 152.6, 169.0, 157.1))
zone('VBAT_IN3', IN3, 'VBAT', 3, rect(155.8, 152.6, 169.0, 157.1))
# J3 ground pin: all the battery current (up to 3.3 A in boost) goes this
# way, so three vias, not one (a single via was a single point of failure).
path(BK, 'GND', 0.5, [(159.65, 157.4), (160.8, 157.4)])
path(BK, 'GND', 0.5, [(159.65, 157.4), (159.25, 158.0)])
path(BK, 'GND', 0.5, [(159.65, 157.4), (160.25, 158.5)])
for x, y in ((160.8, 157.4), (159.25, 158.0), (160.25, 158.5)):
    via('GND', x, y)

# ===================================================== Pi 5 V switch
path(BK, GATE, 0.25, [(179.05, 143.5), (178.925, 145.0), (178.9, 145.65), (178.875, 146.7)])
path(BK, GATE, 0.25, [(178.9, 145.65), (180.375, 145.6)])          # R13
path(BK, DRV, 0.25, [(182.025, 145.2), (182.3, 144.2)])            # R13 -> Q2 D
path(BK, 'GND', 0.4, [(183.25, 142.3), (183.9, 143.4)])            # Q2 S
via('GND', 183.9, 143.4, 0.6, 0.3)
# +5V: Q1 D up, along y 139.6, up the right edge to J5 pins 2 and 1 (TP16 on it)
path(BK, '+5V', 1.0, [(178.1, 141.06), (178.1, 139.6), (183.75, 139.6),
                      (183.75, 123.04), (182.1, 123.04)])
path(BK, '+5V', 1.0, [(183.75, 123.04), (183.75, 120.5), (182.1, 120.5)])
# Q1 drain copper (IC_GUIDE §4): ≤ 0.24 W at 2 A, and the datasheet's
# 125 °C/W assumes a real pad, not a 1 mm track. Leaves room for PI_EN
# (R14/TP17 above, Q2 pin 1 to the right).
# The tab (x 177.6-178.6, down to y 141.9) covers all of pin 3, 0.33 mm clear of pins 1/2.
zone('5V_Q1', BK, '+5V', 2, [(175.8, 137.6), (180.4, 137.6), (180.4, 141.4),
                             (178.6, 141.4), (178.6, 141.9), (177.6, 141.9),
                             (177.6, 141.4), (175.8, 141.4)])

# ===================================================== SYS trunk (In3)
# From the charger vias up the column gap to U7/J4 (via at 166.0, 98.3) and
# on to the buck input (vias at 168.2, 72.3 / 73.5).
# 2.0 mm: ≈ 80 mm of 0.5 oz copper; 1.2 mm measured 77 mOhm (≈ 25 mV at the
# buck's 0.3 A low-battery input), 2.0 mm ≈ 46 mOhm.
path(IN3, 'SYS', 2.0, [(166.8, 150.2), (167.7, 150.0), (167.4, 149.4), (167.4, 99.7), (166.0, 98.3),
                       (166.0, 77.5), (168.2, 73.5), (168.2, 72.3)])
via('SYS', 166.0, 98.3)

# ===================================================== U7 AW9364 + J4 power
# U7 at (163.1, 95.0), 180 deg: right pins x 164.062 = 1 GND 94.25, 2 BL_EN
# 94.75, 3 SYS 95.25, 4 GND 95.75; left pins x 162.137 = LEDK.
path(BK, 'SYS', 0.4, [(164.062, 95.25), (164.9, 95.25), (164.9, 98.0), (163.875, 98.0)])
path(BK, 'SYS', 0.4, [(164.9, 98.3), (166.0, 98.3), (166.0, 98.95), (156.44, 98.95)])
path(BK, 'SYS', 0.25, [(156.44, 98.95), (156.44, 97.8)])          # J4 46
path(BK, 'SYS', 0.25, [(156.94, 98.95), (156.94, 97.8)])          # J4 47
# LEDK: pins 5-8 joined, to J4 48/49 and up to TP29
path(BK, 'LEDK', 0.3, [(161.65, 93.3), (161.65, 96.55), (157.44, 96.55)])
for y in (94.25, 94.75, 95.25, 95.75):
    path(BK, 'LEDK', 0.25, [(161.65, y), (162.137, y)])
path(BK, 'LEDK', 0.25, [(157.44, 96.55), (157.44, 97.2)])
path(BK, 'LEDK', 0.25, [(157.94, 96.55), (157.94, 97.2)])
path(BK, 'LEDK', 0.3, [(161.65, 93.3), (164.0, 93.3), (164.8, 92.3)])
# GND: pins 1/4 to the exposed pad, pad down to a via, C37 ground
path(BK, 'GND', 0.25, [(164.062, 94.25), (163.25, 94.25), (163.25, 94.6)])
path(BK, 'GND', 0.25, [(164.062, 95.75), (163.25, 95.75), (163.25, 95.4)])
path(BK, 'GND', 0.4, [(163.1, 95.5), (163.1, 96.9), (162.325, 97.6)])
via('GND', 163.1, 96.9, 0.6, 0.3)
# BL_EN to its test pad (the MCU run is stage 8)
path(BK, 'BL_EN', 0.25, [(164.062, 94.75), (165.5, 94.75), (167.5, 96.75), (167.5, 97.0)])

# ===================================================== 3V3 buck U3 (RT8059)
# U3 at (171.1, 69.4), 180 deg: 1 EN (172.238, 68.45), 2 GND (172.238,
# 69.4), 3 LX (172.238, 70.35), 4 VIN (169.963, 70.35), 5 FB (169.963, 68.45).
zone('SYS_BUCK', BK, 'SYS', 6, [(167.6, 69.85), (170.45, 69.85), (170.45, 75.3),
                                (169.0, 75.3), (169.0, 77.9), (166.7, 77.9),
                                (166.7, 71.5), (167.6, 71.5)])
via('SYS', 168.2, 72.3)
via('SYS', 168.2, 73.5)
# EN -> its own via -> In3 -> the SYS vias
path(BK, 'SYS', 0.25, [(172.6, 68.45), (173.2, 67.85), (175.05, 67.5)])
via('SYS', 175.05, 67.5, 0.6, 0.3)
path(IN3, 'SYS', 0.3, [(175.05, 67.5), (171.0, 71.55), (168.2, 72.3)])
# LX -> L2, TP19
path(BK, LX3, 0.6, [(172.5, 70.35), (173.8, 70.35)])
path(BK, LX3, 0.4, [(174.1, 72.0), (174.4, 74.2)])
# GND pin 2 -> C32 pad 2 under the body; local pour with vias and TP20
path(BK, 'GND', 0.3, [(172.238, 69.4), (171.25, 69.4), (171.25, 72.0)])
zone('GND_BUCK', BK, 'GND', 1, [(170.75, 71.6), (173.6, 71.6), (173.6, 75.4),
                                (175.5, 75.4), (175.5, 77.6), (170.75, 77.6)])
via('GND', 172.9, 73.3)
via('GND', 172.9, 76.8)
via('GND', 171.4, 76.6)
# +3V3 out: L2 pad 2, C27, C28, TP5; vias to the In3 plane
zone('3V3_BUCK', BK, '+3V3', 2, [(176.2, 68.3), (179.9, 68.3), (179.9, 64.0),
                                 (181.8, 64.0), (181.8, 72.9), (181.2, 72.9),
                                 (181.2, 74.4), (176.0, 74.4), (176.0, 72.5),
                                 (176.2, 72.5)])
for x, y in ((178.8, 69.4), (178.8, 70.2), (180.0, 69.4)):
    via('+3V3', x, y)
path(BK, 'GND', 0.4, [(178.075, 74.2), (177.1, 76.0)])            # C27 GND
via('GND', 177.1, 76.0)
path(BK, 'GND', 0.4, [(182.075, 73.35), (182.6, 71.3), (182.6, 70.6)])   # C28 GND
via('GND', 182.6, 70.6)
# FB: pin 5 -> R24/R11 (FB) and C29 under the divider; FB_MID R10 -> R24
path(BK, FB, 0.25, [(169.963, 68.2), (170.125, 67.1)])
path(BK, FB, 0.25, [(170.125, 66.65), (170.125, 65.0)])
path(BK, FB, 0.25, [(166.875, 66.65), (166.875, 67.6), (169.7, 67.6), (169.963, 68.2)])
path(BK, FBM, 0.2, [(166.925, 65.3), (167.3, 65.825), (168.2, 65.825), (168.475, 66.3)])
path(BK, 'GND', 0.3, [(168.475, 64.6), (166.6, 63.6), (165.6, 63.6)])   # R11 GND
via('GND', 165.6, 63.6, 0.6, 0.3)
path(BK, '+3V3', 0.3, [(165.3, 65.0), (165.3, 66.65)])            # R10, C29 top
path(BK, '+3V3', 0.3, [(165.3, 65.8), (164.3, 65.8)])
via('+3V3', 164.3, 65.8, 0.6, 0.3)

assert not BAD, '\n'.join(BAD)
B.Save(PCB)
print('stage 2:', len(list(grp.GetItems())), 'tracks/vias;',
      sum(1 for z in B.Zones() if z.GetZoneName().startswith('PWR_')), 'zones')
