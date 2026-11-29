"""Routing stage 1 (ROUTING_PLAN.md): layer plan for the main board.

Run from hardware/h7b0-board with KiCad's bundled Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3 route/layer_plan.py

What it does (re-runnable: it deletes and re-creates only what it owns):
  1. Stackup: JLCPCB JLC06161H-3313 (jlcpcb.com/impedance, read 2026-11-28),
     ENIG, 1.6 mm class. Outer 1 oz (0.035), inner 0.5 oz (0.0152).
       F.Cu  | 3313 prepreg 0.0994 Dk 4.1 | In1 | core 0.55 Dk 4.6 | In2
       | 2116 prepreg 0.1088 Dk 4.16 | In3 | core 0.55 Dk 4.6 | In4
       | 3313 prepreg 0.0994 Dk 4.1 | B.Cu
  2. Layer use:
       F.Cu  keypad pads + keypad matrix traces (stage 7)
       In1   GND, solid (reference for F.Cu, 0.10 mm away)
       In2   signals (prefer horizontal)
       In3   signals (prefer vertical) + power pours: +3V3 over the whole
             board at priority 0; local SYS / VBAT / PMID pours come in
             stage 2 at higher priority
       In4   GND, solid (reference for B.Cu, 0.10 mm away: USB pair, parts)
       B.Cu  all parts except the keypad pads and J2's mouth side; signals
     In2 and In3 are only 0.11 mm apart, so route them crosswise.
  3. Via keep-outs over the keypad pads: every via is a through via and
     reaches F.Cu, so each SW footprint gets an F.Cu rule area (no vias;
     tracks, pads and fills allowed) = convex hull of its two pads' copper
     + KEEP_MARGIN. Named "KP_NOVIA_<ref>".
Zones it owns: names starting "KP_NOVIA_" and "PLANE_".
"""
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
B = pcbnew.LoadBoard(PCB)
MM = pcbnew.FromMM
ToMM = pcbnew.ToMM
KEEP_MARGIN = 0.15   # mm past the pad copper. Catches vias IN a pad only; the
# real limit is in h7b0-board.kicad_dru: vias stay outside each key's 6.4 mm
# F.Mask opening (0.25 mm, power nets 0.5 mm).

# ---------------------------------------------------------------- 1. stackup
# The stackup isn't exposed to the Python API (KiCad 10), so write_stackup()
# puts the (stackup ...) block into the saved file's (setup ...) as text.
COPPER = [0.035, 0.0152, 0.0152, 0.0152, 0.0152, 0.035]
CU_NAMES = ['F.Cu', 'In1.Cu', 'In2.Cu', 'In3.Cu', 'In4.Cu', 'B.Cu']
DIEL = [  # top to bottom: (kind, material, thickness mm, Dk)
    ('prepreg', '3313', 0.0994, 4.1),
    ('core', 'FR4', 0.55, 4.6),
    ('prepreg', '2116', 0.1088, 4.16),
    ('core', 'FR4', 0.55, 4.6),
    ('prepreg', '3313', 0.0994, 4.1),
]
MASK = 0.01
THICK = round(sum(COPPER) + sum(d[2] for d in DIEL) + 2 * MASK, 4)


def stackup_text():
    L = ['\t\t(stackup',
         '\t\t\t(layer "F.SilkS" (type "Top Silk Screen"))',
         '\t\t\t(layer "F.Paste" (type "Top Solder Paste"))',
         f'\t\t\t(layer "F.Mask" (type "Top Solder Mask") (thickness {MASK}) (epsilon_r 3.8) (loss_tangent 0))']
    for i, cu in enumerate(CU_NAMES):
        L.append(f'\t\t\t(layer "{cu}" (type "copper") (thickness {COPPER[i]}))')
        if i < len(DIEL):
            kind, mat, th, dk = DIEL[i]
            L.append(f'\t\t\t(layer "dielectric {i + 1}" (type "{kind}") (thickness {th}) '
                     f'(material "{mat}") (epsilon_r {dk}) (loss_tangent 0.02))')
    L += [f'\t\t\t(layer "B.Mask" (type "Bottom Solder Mask") (thickness {MASK}) (epsilon_r 3.8) (loss_tangent 0))',
          '\t\t\t(layer "B.Paste" (type "Bottom Solder Paste"))',
          '\t\t\t(layer "B.SilkS" (type "Bottom Silk Screen"))',
          '\t\t\t(copper_finish "ENIG")',
          '\t\t\t(dielectric_constraints no)',
          '\t\t)']
    return '\n'.join(L) + '\n'


def write_stackup():
    import re
    s = open(PCB).read()
    i = s.find('\t\t(stackup\n')
    if i >= 0:   # drop an old block: it ends at the first line that is exactly "\t\t)"
        j = s.index('\n\t\t)\n', i) + len('\n\t\t)\n')
        s = s[:i] + s[j:]
    k = s.index('\t(setup\n') + len('\t(setup\n')
    s = s[:k] + stackup_text() + s[k:]
    s = re.sub(r'\(general\n\t\t\(thickness [0-9.]+\)', f'(general\n\t\t(thickness {THICK})', s, count=1)
    open(PCB, 'w').write(s)


# Read the board box before removing zones (after B.Remove() the SWIG wrapper
# for BOX2I comes back untyped on a re-run).
bb = B.GetBoardEdgesBoundingBox()
X0, Y0, X1, Y1 = bb.GetX() - MM(1), bb.GetY() - MM(1), bb.GetRight() + MM(1), bb.GetBottom() + MM(1)

# ------------------------------------------------------------ remove our zones
for z in list(B.Zones()):
    if z.GetZoneName().startswith(('KP_NOVIA_', 'PLANE_')):
        B.Delete(z)

# --------------------------------------------------------------- 2. planes


def plane(name, layer, netname, prio):
    z = pcbnew.ZONE(B)
    z.SetZoneName(name)
    z.SetLayer(layer)
    z.SetNetCode(B.FindNet(netname).GetNetCode())
    z.SetAssignedPriority(prio)
    z.SetLocalClearance(MM(0.2))
    z.SetMinThickness(MM(0.2))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetThermalReliefGap(MM(0.25))
    z.SetThermalReliefSpokeWidth(MM(0.3))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    o = z.Outline()
    o.NewOutline()
    for x, y in ((X0, Y0), (X1, Y0), (X1, Y1), (X0, Y1)):
        o.Append(x, y)
    B.Add(z)


plane('PLANE_GND_In1', pcbnew.In1_Cu, 'GND', 0)
plane('PLANE_GND_In4', pcbnew.In4_Cu, 'GND', 0)
plane('PLANE_3V3_In3', pcbnew.In3_Cu, '+3V3', 0)

# ------------------------------------------------- 3. keypad via keep-outs


def hull(pts):
    pts = sorted(set(pts))
    if len(pts) < 3:
        return pts

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p) <= 0:
            hi.pop()
        hi.append(p)
    return lo[:-1] + hi[:-1]


n_keep = 0
for f in B.GetFootprints():
    if not f.GetReference().startswith('SW'):
        continue
    pts = []
    for p in f.Pads():
        poly = p.GetEffectivePolygon(pcbnew.F_Cu, pcbnew.ERROR_OUTSIDE)
        for i in range(poly.OutlineCount()):
            o = poly.Outline(i)
            for k in range(o.PointCount()):
                q = o.CPoint(k)
                pts.append((q.x, q.y))
    z = pcbnew.ZONE(B)
    # Build the outline inside the zone: SetOutline() takes ownership of a
    # Python-owned SHAPE_POLY_SET, which Python then frees (crash on Save).
    sp = z.Outline()
    sp.NewOutline()
    for x, y in hull(pts):
        sp.Append(x, y)
    sp.Inflate(MM(KEEP_MARGIN), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, MM(0.02))
    z.SetZoneName('KP_NOVIA_' + f.GetReference())
    z.SetIsRuleArea(True)
    z.SetLayer(pcbnew.F_Cu)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowTracks(False)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowZoneFills(False)
    z.SetDoNotAllowFootprints(False)
    B.Add(z)
    n_keep += 1

# Zones are filled by kicad-cli, not here: ZONE_FILLER segfaults from the
# standalone Python in KiCad 10.0.8 (no wxApp). Afterwards run:
#   kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb
B.Save(PCB)
write_stackup()
print('stackup', THICK, 'mm;', 'keep-outs', n_keep,
      '; planes GND In1/In4, +3V3 In3')
