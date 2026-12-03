"""Build neo81_assembly.FCStd: the TI-81 case, both rev 1 boards (KiCad STEP), the display,
the cell, the FFC and the keycaps, once assembled and once exploded.

Run with FreeCAD's GUI (the colours are only saved from the GUI), after ./export_boards.sh:

    /Applications/FreeCAD.app/Contents/MacOS/FreeCAD build_freecad.py

It reads every dimension from ti81_case.scad, so the OpenSCAD model, check_fit.py and this file
always agree. The script saves the file and quits; a log goes to build_freecad.log.
"""
import math
import os
import re
import traceback

import FreeCAD as App
import Part
from FreeCAD import Placement, Rotation, Vector

try:
    HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:                      # FreeCAD's GUI runs scripts without __file__
    HERE = os.environ.get("NEO81_MODEL_DIR", os.getcwd())
LOG = open(os.path.join(HERE, "build_freecad.log"), "w")


def log(*a):
    LOG.write(" ".join(str(x) for x in a) + "\n")
    LOG.flush()


SCAD = open(os.path.join(HERE, "ti81_case.scad")).read()


def p(name):
    return float(re.search(rf"^{name}\s*=\s*([-\d.]+)", SCAD, re.M).group(1))


def pv(name):
    m = re.search(rf"^{name}\s*=\s*\[([^\]]*)\]", SCAD, re.M)
    return [float(v) for v in m.group(1).split(",")]


def pairs(name):
    body = re.search(rf"^{name}\s*=\s*\[(.*?)\];", SCAD, re.M | re.S).group(1)
    return [[float(v) for v in m.split(",")] for m in re.findall(r"\[([-\d.,\s]+)\]", body)]


CASE_W, CASE_L, R_BOTTOM, R_TOP = p("CASE_W"), p("CASE_L"), p("R_BOTTOM"), p("R_TOP")
BACK_DEPTH, BACK_WALL, DEPTH_UNDER = p("BACK_DEPTH"), p("BACK_WALL"), p("DEPTH_UNDER")
FRONT_AT_BOT, FRONT_AT_TOP = p("FRONT_AT_BOT"), p("FRONT_AT_TOP")
SIDE_WALL, FRONT_SKIN = p("SIDE_WALL"), p("FRONT_SKIN")
BAY_W, BAY_TOP_Y, LIP_W, LIP_H = p("BAY_W"), p("BAY_TOP_Y"), p("LIP_W"), p("LIP_H")
LIP_Z, TILT, POST_PITCH, POST_BAY_Y, POST_OD = (p("LIP_Z_POSTS"), p("TILT"), p("POST_PITCH"),
                                                p("POST_BAY_Y"), p("POST_OD"))
PANEL, CELL, RECESS = pv("PANEL"), pv("CELL"), pv("RECESS")
KEY_CAP, TOPROW_CAP, CURSOR_CAP = pv("KEY_CAP"), pv("TOPROW_CAP"), pv("CURSOR_CAP")
KEY_PROUD, KEY_GAP = p("KEY_PROUD"), p("KEY_GAP")
KEYS, CURSOR = pairs("KEYS"), pairs("CURSOR")
BOARD_HOLES, BOARD_NOTCHES, USB_C = pairs("BOARD_HOLES"), pairs("BOARD_NOTCHES"), pv("USB_C")

FLOOR_Z = -BACK_DEPTH + BACK_WALL
BOARD_BACK_Z = FLOOR_Z + DEPTH_UNDER
BOARD_T = 1.6
POST_Y = BAY_TOP_Y - POST_BAY_Y
MAIN_CX, MAIN_Y0 = 148.678, BAY_TOP_Y - 2.0
SLOPE = (FRONT_AT_TOP - FRONT_AT_BOT) / CASE_L
PANEL_BACK_Z = LIP_Z - PANEL[2]


def front_z(y):
    return FRONT_AT_BOT + SLOPE * y


def main2case(x, y):
    return x - MAIN_CX, MAIN_Y0 - y


def bay2case(x, y):
    return BAY_W / 2 - x, BAY_TOP_Y - y


# ------------------------------------------------------------------ geometry helpers
def box(x0, x1, y0, y1, z0, z1):
    return Part.makeBox(x1 - x0, y1 - y0, z1 - z0, Vector(x0, y0, z0))


def vertical_edges(s):
    return [e for e in s.Edges if len(e.Vertexes) == 2
            and abs(e.Vertexes[0].Point.z - e.Vertexes[1].Point.z) > 1e-6
            and abs(e.Vertexes[0].Point.x - e.Vertexes[1].Point.x) < 1e-6
            and abs(e.Vertexes[0].Point.y - e.Vertexes[1].Point.y) < 1e-6]


def rbox(cx, cy, w, h, z0, z1, r):
    s = box(cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2, z0, z1)
    return s.makeFillet(min(r, w / 2 - 0.01, h / 2 - 0.01), vertical_edges(s)) if r > 0 else s


def outline(z0, z1, inset=0.0):
    w = CASE_W / 2 - inset
    s = box(-w, w, inset, CASE_L - inset, z0, z1)
    low = [e for e in vertical_edges(s) if e.Vertexes[0].Point.y < CASE_L / 2]
    s = s.makeFillet(max(R_BOTTOM - inset, 0.5), low)
    high = [e for e in vertical_edges(s) if e.Vertexes[0].Point.y > CASE_L / 2]
    return s.makeFillet(max(R_TOP - inset, 0.5), high)


def above_front(offset=0.0):
    """Half-space above the (wedge) front face, moved by offset along Z."""
    s = box(-200, 200, -100, 400, 0, 100)
    s.rotate(Vector(0, 0, 0), Vector(1, 0, 0), math.degrees(math.atan(SLOPE)))
    s.translate(Vector(0, 0, FRONT_AT_BOT + offset))
    return s


def tilted(s):
    s = s.copy()
    s.rotate(Vector(0, POST_Y, LIP_Z), Vector(1, 0, 0), TILT)
    return s


def fuse_all(shapes):
    out = shapes[0]
    for s in shapes[1:]:
        out = out.fuse(s)
    return out


def usb_cut():
    ux, _ = main2case(*USB_C)
    return box(ux - 5, ux + 5, -1, SIDE_WALL + 5, BOARD_BACK_Z - 3.4, BOARD_BACK_Z + 0.4)


def cap_size(k):
    return TOPROW_CAP if k[1] < 60 else KEY_CAP


# ------------------------------------------------------------------ case
def front_shell():
    s = outline(0, FRONT_AT_TOP + 5).cut(above_front())
    cav = outline(-1, FRONT_AT_TOP + 5, SIDE_WALL).cut(above_front(-FRONT_SKIN))
    cav = cav.common(box(-50, 50, -1, POST_Y - 3, -1, 40))
    bay = tilted(box(-BAY_W / 2, BAY_W / 2, POST_Y - 6, BAY_TOP_Y, -20, LIP_Z))
    win = tilted(box(-LIP_W / 2, LIP_W / 2, BAY_TOP_Y - 4.12 - LIP_H, BAY_TOP_Y - 4.12, LIP_Z - 1, LIP_Z + 20))
    holes = []
    for k in KEYS:
        x, y = main2case(*k)
        w, h = cap_size(k)
        holes.append(rbox(x, y, w + 2 * KEY_GAP, h + 2 * KEY_GAP, -1, 40, 0.8 + KEY_GAP))
    for k in CURSOR:
        x, y = main2case(*k)
        holes.append(rbox(x, y, CURSOR_CAP[0] + 2 * KEY_GAP, CURSOR_CAP[1] + 2 * KEY_GAP, -1, 40, 0.8 + KEY_GAP))
    s = s.cut(Part.makeCompound([cav, bay, win, usb_cut()] + holes))
    adds = []
    for sx in (-1, 1):
        h = front_z(POST_Y) - PANEL_BACK_Z - 0.5
        post = Part.makeCylinder(POST_OD / 2, h, Vector(sx * POST_PITCH / 2, POST_Y, PANEL_BACK_Z))
        adds.append(post.cut(Part.makeCylinder(1.0, 6, Vector(sx * POST_PITCH / 2, POST_Y, PANEL_BACK_Z - 0.1))))
    for hx, hy, r in BOARD_HOLES + [[n[0], n[1], 1.05] for n in BOARD_NOTCHES]:
        x, y = main2case(hx, hy)
        z0 = BOARD_BACK_Z + BOARD_T
        adds.append(Part.makeCylinder(r + 1.0, front_z(y) - z0 - 0.5, Vector(x, y, z0)))
    return s.fuse(Part.makeCompound(adds)).removeSplitter()


def back_shell():
    s = outline(-BACK_DEPTH, 0)
    s = s.cut(outline(FLOOR_Z, 1, SIDE_WALL))
    return s.cut(usb_cut()).removeSplitter()


def keycaps(cursor):
    out = []
    for k in (CURSOR if cursor else KEYS):
        x, y = main2case(*k)
        w, h = CURSOR_CAP if cursor else cap_size(k)
        z0 = BOARD_BACK_Z + BOARD_T + 1.0
        out.append(rbox(x, y, w, h, z0, front_z(y) + KEY_PROUD, 0.8))
    return Part.makeCompound(out)


def cell():
    ax, ay = main2case(RECESS[0], RECESS[3])
    bx, by = main2case(RECESS[2], RECESS[1])
    cx, cy = (ax + bx) / 2, (ay + by) / 2
    return rbox(cx, cy, CELL[0], CELL[1], FLOOR_Z, FLOOR_Z + CELL[2], 1.0)


def ffc():
    ax, ay = main2case(146.1, 51.5)
    bx, by = main2case(146.19, 94.3)
    za = PANEL_BACK_Z - 1.0 - 1.0
    zb = BOARD_BACK_Z - 1.0
    poly = Part.makePolygon([Vector(ax - 13, ay, za), Vector(ax - 13, by, zb),
                             Vector(ax - 13, by, zb + 0.3), Vector(ax - 13, ay, za + 0.3),
                             Vector(ax - 13, ay, za)])
    return Part.Face(poly).extrude(Vector(26, 0, 0))


# ------------------------------------------------------------------ display (ER-TFT028A2-4 datasheet p.6)
# Landscape in the bay. Bay coords, seen from the back: the FPC end is at the left (small bay x).
P_X0 = (BAY_W - PANEL[0]) / 2          # panel's FPC-end edge, bay x
P_X1 = P_X0 + PANEL[0]
P_Y0, P_Y1 = 0.0, PANEL[1]             # butts the top wall
P_YC = (P_Y0 + P_Y1) / 2


def bay_box(x0, x1, y0, y1, z0, z1):
    ax, ay = bay2case(x0, y0)
    bx, by = bay2case(x1, y1)
    return box(min(ax, bx), max(ax, bx), min(ay, by), max(ay, by), z0, z1)


def display_parts():
    z_back, z_front = PANEL_BACK_Z, LIP_Z
    glass_t, frame_t = 1.1, 1.0                               # [guess] split of the 2.80
    parts = {}
    # back frame 67.75 x 47.04, centred
    fx0 = P_X0 + (PANEL[0] - 67.75) / 2
    fy0 = P_YC - 47.04 / 2
    parts["Display_backframe"] = (bay_box(fx0, fx0 + 67.75, fy0, fy0 + 47.04, z_back, z_back + frame_t),
                                  (0.78, 0.78, 0.80))
    # module body (white backlight frame) up to the glass
    parts["Display_body"] = (bay_box(P_X0, P_X1, P_Y0, P_Y1, z_back + frame_t, z_front - glass_t),
                             (0.93, 0.93, 0.93))
    # LCD glass 64.75 x 46.20; far edge (away from the FPC) 1.70 from the module edge
    gx1 = P_X1 - 1.70
    parts["Display_glass"] = (bay_box(gx1 - 64.75, gx1, P_YC - 23.10, P_YC + 23.10, z_front - glass_t, z_front),
                              (0.55, 0.62, 0.62))
    # visual area 59.20 x 44.80 (2.40 from the far edge) and active area 57.60 x 43.20 (3.20 / 8.50)
    vx1 = P_X1 - 2.40
    parts["Display_VA"] = (bay_box(vx1 - 59.20, vx1, P_YC - 22.40, P_YC + 22.40, z_front, z_front + 0.02),
                           (0.05, 0.05, 0.06))
    ax0 = P_X0 + 8.50
    parts["Display_AA_240x320"] = (bay_box(ax0, ax0 + 57.60, P_YC - 21.60, P_YC + 21.60, z_front + 0.02, z_front + 0.04),
                                   (0.10, 0.22, 0.40))
    # FPC tail (26.70 long, 0.12 film, 25.50 wide stiffener at the contact end), folded flat behind
    # the panel, through the carrier slot (bay x 17.05-19.55), U-turn back into J1 (contacts ~x 9.5).
    t = 0.12
    jy = 32.95                                                 # [kicad] J1 centre, bay y
    zf = z_back - 0.02                                         # just behind the panel
    tail = [
        bay_box(P_X0 - 0.4, P_X0, P_YC - 22.95, P_YC + 22.95, zf - t, z_back + 1.4),   # fold at the edge
        bay_box(P_X0, P_X0 + 13.2, P_YC - 22.95, P_YC + 22.95, zf - t, zf),             # wide section 45.90
        bay_box(P_X0 + 13.2, 18.4, jy - 12.75, jy + 12.75, zf - t, zf),                 # narrow to the slot
        bay_box(18.3, 18.4 + t, jy - 12.75, jy + 12.75, z_back - 1.0 - 0.3, zf),        # down through the slot
        bay_box(9.0, 18.4 + t, jy - 12.75, jy + 12.75, z_back - 1.0 - 0.3 - t, z_back - 1.0 - 0.3),  # U-turn into J1
    ]
    parts["Display_FPC_tail"] = (tilted(fuse_all(tail)), (0.85, 0.55, 0.10))
    return {k: (tilted(v[0]) if k != "Display_FPC_tail" else v[0], v[1]) for k, v in parts.items()}


# ------------------------------------------------------------------ build
def add(doc, name, shape, color, group, transparency=0):
    o = doc.addObject("Part::Feature", name)
    o.Shape = shape
    group.addObject(o)
    if App.GuiUp:
        o.ViewObject.ShapeColor = color
        o.ViewObject.Transparency = transparency
    return o


def import_step(doc, path, name):
    before = set(o.Name for o in doc.Objects)
    if App.GuiUp:
        import ImportGui
        ImportGui.insert(path, doc.Name)
    else:
        import Import
        Import.insert(path, doc.Name)
    new = [o for o in doc.Objects if o.Name not in before]
    parts = [o for o in new if o.TypeId == "App::Part"]
    tops = [o for o in parts if not any(q.TypeId == "App::Part" for q in o.InList)]
    log("import", os.path.basename(path), "->", len(new), "objects; top parts:", [o.Name for o in tops])
    part = tops[0]
    part.Label = name
    log("  bbox", part.Shape.BoundBox if hasattr(part, "Shape") else "?")
    return part


def main():
    path = os.path.join(HERE, "neo81_assembly.FCStd")
    doc = App.newDocument("neo81_assembly")

    asm = doc.addObject("App::Part", "Assembled")
    asm.Label = "Assembled"

    g_case = doc.addObject("App::DocumentObjectGroup", "Case")
    asm.addObject(g_case)
    navy = (0.12, 0.20, 0.50)
    add(doc, "FrontShell", front_shell(), navy, g_case, 35)
    add(doc, "BackShell", back_shell(), navy, g_case, 35)
    g_keys = doc.addObject("App::DocumentObjectGroup", "Keycaps")
    asm.addObject(g_keys)
    add(doc, "Keys", keycaps(False), (0.18, 0.18, 0.20), g_keys)
    add(doc, "CursorKeys", keycaps(True), (0.15, 0.35, 0.80), g_keys)

    g_disp = doc.addObject("App::DocumentObjectGroup", "Display_ER_TFT028A2_4")
    asm.addObject(g_disp)
    for name, (shape, col) in display_parts().items():
        add(doc, name, shape, col, g_disp)

    g_misc = doc.addObject("App::DocumentObjectGroup", "Cell_and_FFC")
    asm.addObject(g_misc)
    add(doc, "Cell_48x68x8_placeholder", cell(), (0.80, 0.60, 0.20), g_misc, 20)
    add(doc, "FFC_50pin", ffc(), (0.90, 0.70, 0.15), g_misc)

    # Boards from KiCad STEP (same coordinates as the STL export: x as in KiCad, y negated).
    mb = import_step(doc, os.path.join(HERE, "boards", "h7b0-board.step"), "MainBoard")
    mb.Placement = Placement(Vector(-MAIN_CX, MAIN_Y0, BOARD_BACK_Z), Rotation())
    asm.addObject(mb)
    cb = import_step(doc, os.path.join(HERE, "boards", "display-carrier.step"), "DisplayCarrier")
    flip = Placement(Vector(BAY_W / 2 + 50, BAY_TOP_Y + 50, PANEL_BACK_Z), Rotation(Vector(0, 1, 0), 180))
    tilt = Placement(Vector(0, 0, 0), Rotation(Vector(1, 0, 0), TILT), Vector(0, POST_Y, LIP_Z))
    cb.Placement = tilt.multiply(flip)
    asm.addObject(cb)

    # Exploded copy: links to the same objects, pulled apart along Z, beside the assembled one.
    exp = doc.addObject("App::Part", "Exploded")
    dx = CASE_W + 40
    offsets = [(g_case.Group[0], 60), (g_keys, 75), (g_disp, 30), (cb, 15), (mb, 0),
               (g_misc, -20), (g_case.Group[1], -45)]
    for obj, dz in offsets:
        ln = doc.addObject("App::Link", "x_" + obj.Name)
        ln.LinkedObject = obj
        base = obj.Placement if hasattr(obj, "Placement") and obj.TypeId == "App::Part" else Placement()
        ln.Placement = Placement(Vector(dx, 0, dz), Rotation()).multiply(base)
        exp.addObject(ln)
    exp.Label = "Exploded"

    doc.recompute()
    doc.saveAs(path)
    if App.GuiUp:
        import FreeCADGui as Gui
        v = Gui.activeDocument().activeView()
        out = os.path.join(HERE, "renders")
        os.makedirs(out, exist_ok=True)
        v.setAxisCross(False) if hasattr(v, "setAxisCross") else None
        for name, fn in [("fc_iso", v.viewIsometric), ("fc_front", v.viewFront), ("fc_right", v.viewRight),
                         ("fc_top", v.viewTop), ("fc_rear", v.viewRear)]:
            fn()
            v.fitAll()
            v.saveImage(os.path.join(out, name + ".png"), 1600, 1100, "White")
        v.viewIsometric()
        v.fitAll()
        doc.save()
    log("saved", path)


try:
    main()
except Exception:
    log(traceback.format_exc())
finally:
    LOG.close()
    if App.GuiUp and os.environ.get("NEO81_QUIT", "1") == "1":
        import FreeCADGui as Gui
        Gui.getMainWindow().close()
