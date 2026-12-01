"""Part moves made while routing stages 6-8 (2026-12-01), kept here so they stay reproducible.

Each entry is a footprint's KiCad (sheet) position and angle on B.Cu; place/place_main.py's table
holds the same positions in its own frame. Only touches the parts listed, so it is safe to re-run
(a part already in place is left alone). Prints courtyard overlaps between the moved parts and
every other back-side part.

  * TP23-TP28 (QSPI test pads): were at x 172.7-177.7, y 57.5-60, about 20 mm right of U5, which
    would have hung a ~20 mm stub on QSPI_CLK. Now a 3 x 2 block just right of U5 (pins 1-4 face
    it), in the via-legal gap between SW13/SW14/SW23/SW24.

Run from hardware/h7b0-board/ with KiCad's bundled Python, the board closed in KiCad:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 place/place_stage8.py
"""
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
MOVES = {
    'TP23': (141.7, 81.3, 0),   # QSPI_CLK: beside the CLK route's bend (stub ~1.5 mm, not ~20)
    'TP24': (160.5, 63.4, 0),   # QSPI_NCS
    'TP25': (163.0, 63.4, 0),   # QSPI_IO0
    'TP26': (158.0, 65.9, 0),   # QSPI_IO1
    'TP27': (160.5, 65.9, 0),   # QSPI_IO2
    'TP28': (163.0, 65.9, 0),   # QSPI_IO3
}

MM, mm = pcbnew.FromMM, pcbnew.ToMM
b = pcbnew.LoadBoard(PCB)
for ref, (x, y, ang) in MOVES.items():
    fp = b.FindFootprintByReference(ref)
    if fp.GetLayer() != pcbnew.B_Cu:
        fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    fp.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
    fp.SetOrientationDegrees(ang)


def box(f):
    cy = f.GetCourtyard(pcbnew.B_CrtYd)
    bb = cy.BBox() if cy.OutlineCount() else f.GetBoundingBox(False)
    return mm(bb.GetX()), mm(bb.GetY()), mm(bb.GetRight()), mm(bb.GetBottom())


bad = 0
back = [f for f in b.GetFootprints() if f.IsFlipped()]
for f in back:
    if f.GetReference() not in MOVES:
        continue
    ax1, ay1, ax2, ay2 = box(f)
    for g in back:
        if g is f or (g.GetReference() in MOVES and g.GetReference() < f.GetReference()):
            continue
        bx1, by1, bx2, by2 = box(g)
        if ax1 < bx2 and bx1 < ax2 and ay1 < by2 and by1 < ay2:
            print('overlap', f.GetReference(), g.GetReference())
            bad += 1
print('%d moved, %d overlaps' % (len(MOVES), bad))
b.Save(PCB)
