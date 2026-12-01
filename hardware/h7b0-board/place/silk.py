#!/usr/bin/env python3
"""Stage 9 silkscreen tidy. Re-runnable (it starts from the reference positions in place/silk.json
if that exists, so a re-run gives the same result).

Run from hardware/h7b0-board with KiCad's Python, the board closed in KiCad:
  $KPY place/silk.py [--board=PCB]

User decision 2026-12-01: every part is assembled by JLCPCB, so a reference label that collides
is hidden rather than squeezed in; the assembly drawing keeps them on the Fab layers.
For each footprint, in priority order (ICs, connectors, test pads, crystals, inductors, diodes,
then the rest), its reference is tried at its current position, then just above, below, left and
right of its courtyard (each also turned 90 degrees). The first spot that is clear of pads (+0.15
mm), every footprint's silk graphics, the board edge and holes (+0.3 mm) and the labels already
kept, wins; if none is clear, the label is hidden.
Also adds the board name text on B.Silkscreen (in the first clear spot of a short list) and sets the
title block (rev 1, issue date), which the text shows through ${REVISION} / ${ISSUE_DATE}.
"""
import json
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
OPT = dict((a[2:].split('=', 1) + [''])[:2] for a in sys.argv[1:] if a.startswith('--'))
PCB = OPT.get('board', 'h7b0-board.kicad_pcb')
ORIG = os.path.join(HERE, 'silk.json')          # the references' positions before the first run
MM, mm = pcbnew.FromMM, pcbnew.ToMM
PAD_CLR, EDGE_CLR, GAP = 0.15, 0.3, 0.1
NAME = 'NEO-81 MAIN BOARD rev ${REVISION} ${ISSUE_DATE}'
REV, DATE = '1', '2026-12-01'
# board-name candidates (x, y) in mm, centre of the text, B.Silkscreen, mirrored
NAME_SPOTS = [(147.0, 160.5), (147.0, 141.0), (147.0, 112.0), (130.0, 160.5), (165.0, 141.0)]
PRIO = ['U', 'J', 'TP', 'Y', 'L', 'D', 'Q', 'F', 'R', 'C', 'SW']


def prio(ref):
    pre = ''.join(ch for ch in ref if ch.isalpha())
    return (PRIO.index(pre) if pre in PRIO else len(PRIO), ref)


class Box:
    def __init__(self, x0, y0, x1, y1):
        self.x0, self.y0, self.x1, self.y1 = min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1)

    @staticmethod
    def of(item, grow=0.0):
        b = item.GetBoundingBox()
        return Box(mm(b.GetLeft()) - grow, mm(b.GetTop()) - grow, mm(b.GetRight()) + grow, mm(b.GetBottom()) + grow)

    def hits(self, o):
        return self.x0 < o.x1 and o.x0 < self.x1 and self.y0 < o.y1 and o.y0 < self.y1


def seg_boxes(shape, grow):
    """Thin boxes along a graphic: one per segment of its polyline approximation."""
    out = []
    st = shape.GetShape()
    if st == pcbnew.SHAPE_T_SEGMENT:
        pts = [shape.GetStart(), shape.GetEnd()]
    elif st == pcbnew.SHAPE_T_RECTANGLE:
        s, e = shape.GetStart(), shape.GetEnd()
        pts = [s, pcbnew.VECTOR2I(e.x, s.y), e, pcbnew.VECTOR2I(s.x, e.y), s]
    else:
        b = Box.of(shape, grow)
        if st == pcbnew.SHAPE_T_CIRCLE:   # a hole or a pin-1 dot: the whole disc is out
            return [b]
        pts = None
        try:
            poly = shape.GetPolyShape() if st == pcbnew.SHAPE_T_POLY else None
            if poly is not None and poly.OutlineCount():
                ol = poly.Outline(0)
                pts = [ol.CPoint(i) for i in range(ol.PointCount())] + [ol.CPoint(0)]
        except Exception:
            pts = None
        if pts is None:
            return [b]
    w = mm(shape.GetWidth()) / 2 + grow
    for a, c in zip(pts, pts[1:]):
        out.append(Box(mm(a.x) - w, mm(a.y) - w, mm(c.x) + w, mm(c.y) + w))
    return out


def main():
    B = pcbnew.LoadBoard(PCB)
    tb = B.GetTitleBlock()
    tb.SetRevision(REV)
    tb.SetDate(DATE)
    fps = sorted(B.GetFootprints(), key=lambda f: prio(f.GetReference()))
    bb = B.GetBoardEdgesBoundingBox()    # before any Remove(): afterwards SWIG returns a bare pointer

    # restore the original reference placement (re-run gives the same result)
    if os.path.exists(ORIG):
        orig = json.load(open(ORIG))
        for f in fps:
            o = orig.get(f.GetReference())
            if o:
                r = f.Reference()
                r.SetPosition(pcbnew.VECTOR2I(MM(o[0]), MM(o[1])))
                r.SetTextAngleDegrees(o[2])
                r.SetVisible(True)
    else:
        json.dump({f.GetReference(): [mm(f.Reference().GetPosition().x), mm(f.Reference().GetPosition().y),
                                      f.Reference().GetTextAngleDegrees()] for f in fps},
                  open(ORIG, 'w'), indent=0, sort_keys=True)
    for d in list(B.GetDrawings()):          # our own board-name text from an earlier run
        if isinstance(d, pcbnew.PCB_TEXT) and d.GetText() == NAME:
            B.Remove(d)

    edge = B.GetLayerID('Edge.Cuts')
    inner = Box(mm(bb.GetLeft()) + EDGE_CLR, mm(bb.GetTop()) + EDGE_CLR,
                mm(bb.GetRight()) - EDGE_CLR, mm(bb.GetBottom()) - EDGE_CLR)
    common = []
    for d in B.GetDrawings():
        if d.GetLayer() == edge and isinstance(d, pcbnew.PCB_SHAPE):
            common += seg_boxes(d, EDGE_CLR)
    for f in fps:
        for g in f.GraphicalItems():
            if g.GetLayer() == edge and isinstance(g, pcbnew.PCB_SHAPE):
                common += seg_boxes(g, EDGE_CLR)

    side = {}
    for name, cu, silk in (('F', pcbnew.F_Cu, pcbnew.F_SilkS), ('B', pcbnew.B_Cu, pcbnew.B_SilkS)):
        obs = list(common)
        for f in fps:
            for p in f.Pads():
                if p.IsOnLayer(cu) or p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                    obs.append(Box.of(p, PAD_CLR))
            for g in f.GraphicalItems():
                if g.GetLayer() == silk and isinstance(g, pcbnew.PCB_SHAPE):
                    obs += seg_boxes(g, GAP)
        for d in B.GetDrawings():
            if d.GetLayer() == silk:
                obs.append(Box.of(d, GAP))
        side[silk] = obs

    def clear(box, silk):
        if box.x0 < inner.x0 or box.y0 < inner.y0 or box.x1 > inner.x1 or box.y1 > inner.y1:
            return False
        return not any(box.hits(o) for o in side[silk])

    kept = hidden = moved = 0
    for f in fps:
        r = f.Reference()
        silk = r.GetLayer()
        if silk not in side or not r.IsVisible():
            continue
        p0, a0 = r.GetPosition(), r.GetTextAngleDegrees()
        cy = f.GetCourtyard(pcbnew.B_CrtYd if f.GetLayer() == pcbnew.B_Cu else pcbnew.F_CrtYd).BBox()
        if cy.GetWidth() == 0:
            cy = f.GetBoundingBox(False, False)
        cx0, cy0, cx1, cy1 = mm(cy.GetLeft()), mm(cy.GetTop()), mm(cy.GetRight()), mm(cy.GetBottom())
        mx, my = (cx0 + cx1) / 2, (cy0 + cy1) / 2
        cands = [(mm(p0.x), mm(p0.y), a0)]
        for ang in (0, 90):
            r.SetTextAngleDegrees(ang)
            tb_ = Box.of(r)
            hw, hh = (tb_.x1 - tb_.x0) / 2, (tb_.y1 - tb_.y0) / 2
            cands += [(mx, cy0 - hh - GAP, ang), (mx, cy1 + hh + GAP, ang),
                      (cx0 - hw - GAP, my, ang), (cx1 + hw + GAP, my, ang)]
        for x, y, ang in cands:
            r.SetTextAngleDegrees(ang)
            r.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
            box = Box.of(r)
            if clear(box, silk):
                side[silk].append(Box(box.x0 - GAP, box.y0 - GAP, box.x1 + GAP, box.y1 + GAP))
                kept += 1
                moved += (x, y, ang) != cands[0]
                break
        else:
            r.SetPosition(p0)
            r.SetTextAngleDegrees(a0)
            r.SetVisible(False)
            hidden += 1

    # board name
    t = pcbnew.PCB_TEXT(B)
    t.SetText(NAME)
    t.SetLayer(pcbnew.B_SilkS)
    t.SetTextSize(pcbnew.VECTOR2I(MM(1.0), MM(1.0)))
    t.SetTextThickness(MM(0.15))
    t.SetMirrored(True)
    B.Add(t)
    for x, y in NAME_SPOTS:
        t.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
        if clear(Box.of(t), pcbnew.B_SilkS):
            print('board name at (%.1f, %.1f)' % (x, y))
            break
    else:
        print('board name: NO CLEAR SPOT, left at (%.1f, %.1f)' % NAME_SPOTS[0])
        t.SetPosition(pcbnew.VECTOR2I(MM(NAME_SPOTS[0][0]), MM(NAME_SPOTS[0][1])))

    pcbnew.SaveBoard(PCB, B)
    print('references: %d shown (%d moved), %d hidden' % (kept, moved, hidden))


main()
