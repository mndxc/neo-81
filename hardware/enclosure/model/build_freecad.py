"""Build neo81_assembly.FCStd: the TI-81 case, the main board (rev 1) and the display carrier (rev B)
(KiCad STEP), the display,
the cell, the FFC and the keycaps, once assembled and once exploded.

Run with FreeCAD's GUI (the colours are only saved from the GUI), after ./export_boards.sh:

    /Applications/FreeCAD.app/Contents/MacOS/FreeCAD build_freecad.py

It reads every dimension from ti81_case.scad, so the OpenSCAD model, check_fit.py and this file
always agree. The script saves the file and quits; a log goes to build_freecad.log.
"""
import math
import os
import re
import sys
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
BAY_W, BAY_TOP_Y, LIP_W, LIP_H, WIN_TOP = p("BAY_W"), p("BAY_TOP_Y"), p("LIP_W"), p("LIP_H"), p("WIN_TOP")
LIP_Z, TILT, POST_PITCH, POST_BAY_Y, POST_OD = (p("LIP_Z_POSTS"), p("TILT"), p("POST_PITCH"),
                                                p("POST_BAY_Y"), p("POST_OD"))
PANEL, CELL, CELL_C = pv("PANEL"), pv("CELL"), pv("CELL_C")
FLOOR_W, FLOOR_Y0, FLOOR_Y1, SLOPE_RISE = p("FLOOR_W"), p("FLOOR_Y0"), p("FLOOR_Y1"), p("SLOPE_RISE")
OPENING, LATCH, DOOR_DROP = pv("OPENING"), pv("LATCH"), p("DOOR_DROP")
POST_BACK_R, FOAM_Y, FOAM_T = p("POST_BACK_R"), p("FOAM_Y"), p("FOAM_T")
J3_BOX, J3_H, J3_PLUG = pv("J3_BOX"), p("J3_H"), p("J3_PLUG")
PANEL_SHIFT, WALL_RELIEF = p("PANEL_SHIFT"), p("WALL_RELIEF")
BOARD_Y0, PANEL_OFF_WALL = p("BOARD_Y0"), p("PANEL_OFF_WALL")
KEY_CAP, TOPROW_CAP, CURSOR_CAP = pv("KEY_CAP"), pv("TOPROW_CAP"), pv("CURSOR_CAP")
KEY_PROUD, KEY_GAP = p("KEY_PROUD"), p("KEY_GAP")
ENTER_KEY, ENTER_CAP, ON_KEY = pv("ENTER_KEY"), pv("ENTER_CAP"), pv("ON_KEY")
ON_GUARD_L, ON_GUARD_W, ON_GUARD_GAP = p("ON_GUARD_L"), p("ON_GUARD_W"), p("ON_GUARD_GAP")
ON_GUARD_RET, ON_GUARD_H = p("ON_GUARD_RET"), p("ON_GUARD_H")
KEYS, CURSOR = pairs("KEYS"), pairs("CURSOR")
BOARD_HOLES, BOARD_NOTCHES, USB_C = pairs("BOARD_HOLES"), pairs("BOARD_NOTCHES"), pv("USB_C")

FLOOR_Z = -BACK_DEPTH + BACK_WALL
BOARD_BACK_Z = FLOOR_Z + DEPTH_UNDER
BOARD_T = 1.6
POST_Y = BAY_TOP_Y - POST_BAY_Y
MAIN_CX, MAIN_Y0 = 148.678, BOARD_Y0 - 2.0
SLOPE = (FRONT_AT_TOP - FRONT_AT_BOT) / CASE_L
PANEL_BACK_Z = LIP_Z - PANEL[2]
# FreeCAD display only: parts that touch in reality (seam, panel on the carrier, glass on the lip...)
# are pulled this far apart, because coincident faces z-fight (flicker) in the 3D view. The fit
# numbers come from ti81_case.scad / check_fit.py, which do not use it.
SHOW_GAP = 0.02
RELIEF_LEN = 51.0       # length of the FPC-end wall relief: the module's full 50.20 plus margin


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
    if k[1] < 60:
        return TOPROW_CAP
    return ENTER_CAP if k == ENTER_KEY else KEY_CAP


def cursor_size(i):
    """Up/down (CURSOR[0], [3]) as given; left/right stand along the case, rotated."""
    return CURSOR_CAP[::-1] if i in (1, 2) else CURSOR_CAP


def on_guard():
    """The "[" rib between the ON key and the case's bottom edge, ends turned in to the key."""
    x, y = main2case(*ON_KEY)
    yi = y - KEY_CAP[1] / 2 - ON_GUARD_GAP          # inner face
    z0, z1 = front_z(yi) - 0.5, front_z(yi) + ON_GUARD_H
    parts = [box(x - ON_GUARD_L / 2, x + ON_GUARD_L / 2, yi - ON_GUARD_W, yi, z0, z1)]
    for sx in (-1, 1):
        xe = x + sx * (ON_GUARD_L - ON_GUARD_W) / 2
        parts.append(box(xe - ON_GUARD_W / 2, xe + ON_GUARD_W / 2, yi - 0.01, yi + ON_GUARD_RET, z0, z1))
    return fuse_all(parts)


# ------------------------------------------------------------------ case
def front_shell():
    s = outline(0, FRONT_AT_TOP + 5).cut(above_front())
    cav = outline(-1, FRONT_AT_TOP + 5, SIDE_WALL).cut(above_front(-FRONT_SKIN))
    cav = cav.common(box(-50, 50, -1, POST_Y - 3, -1, 40))
    bay = tilted(box(-BAY_W / 2, BAY_W / 2, POST_Y - 6, BAY_TOP_Y, -20, LIP_Z))
    relief = tilted(box(BAY_W / 2 - 0.01, BAY_W / 2 + WALL_RELIEF, BAY_TOP_Y - PANEL_OFF_WALL - PANEL[1] / 2 - RELIEF_LEN / 2,
                        BAY_TOP_Y - PANEL_OFF_WALL - PANEL[1] / 2 + RELIEF_LEN / 2, PANEL_BACK_Z - 0.5, LIP_Z + 0.2))
    win = tilted(box(-LIP_W / 2, LIP_W / 2, BAY_TOP_Y - WIN_TOP - LIP_H, BAY_TOP_Y - WIN_TOP, LIP_Z - 1, LIP_Z + 20))
    holes = []
    for k in KEYS:
        x, y = main2case(*k)
        w, h = cap_size(k)
        holes.append(rbox(x, y, w + 2 * KEY_GAP, h + 2 * KEY_GAP, -1, 40, 0.8 + KEY_GAP))
    for i, k in enumerate(CURSOR):
        x, y = main2case(*k)
        w, h = cursor_size(i)
        holes.append(rbox(x, y, w + 2 * KEY_GAP, h + 2 * KEY_GAP, -1, 40, 0.8 + KEY_GAP))
    s = s.cut(Part.makeCompound([cav, bay, relief, win, usb_cut()] + holes))
    adds = [on_guard()]
    for sx in (-1, 1):
        h = front_z(POST_Y) - PANEL_BACK_Z - 0.5
        post = Part.makeCylinder(POST_OD / 2, h + 1.0, Vector(sx * POST_PITCH / 2, POST_Y, PANEL_BACK_Z - 1.0))
        # end face parallel to the (tilted) carrier it holds, SHOW_GAP clear of it
        post = post.cut(tilted(box(-50, 50, POST_Y - 10, POST_Y + 10, PANEL_BACK_Z - 5, PANEL_BACK_Z + SHOW_GAP)))
        adds.append(post.cut(Part.makeCylinder(1.0, 7, Vector(sx * POST_PITCH / 2, POST_Y, PANEL_BACK_Z - 1.1))))
    for hx, hy, r in BOARD_HOLES + [[n[0], n[1], 1.05] for n in BOARD_NOTCHES]:
        x, y = main2case(hx, hy)
        z0 = BOARD_BACK_Z + BOARD_T
        adds.append(Part.makeCylinder(r + 1.0, front_z(y) - z0 - 0.5, Vector(x, y, z0)))
    return s.fuse(Part.makeCompound(adds)).removeSplitter()


def back_shell():
    """Sloped sides, the battery-door opening (cleared 2026-12-25) and the two screw posts."""
    s = sloped(-BACK_DEPTH, 1.0, 0, 0).cut(sloped(FLOOR_Z, 0, SIDE_WALL, 1))
    for r in (OPENING, LATCH):
        s = s.cut(box(r[0], r[2], r[1], r[3], -20, FLOOR_Z + 1))
    s = s.cut(usb_cut())
    for n in BOARD_NOTCHES[6:8]:
        x, y = main2case(*n)
        post = Part.makeCylinder(POST_BACK_R, DEPTH_UNDER + 0.5 - SHOW_GAP, Vector(x, y, FLOOR_Z - 0.5))
        post = post.common(sloped(-BACK_DEPTH, 1.0, 0, BOARD_BACK_Z))    # not out through the sloped end
        s = s.fuse(post.cut(Part.makeCylinder(1.1, DEPTH_UNDER + 3, Vector(x, y, FLOOR_Z - 1))))
    return s


def sloped(z, grow, inset, top):
    """Flat floor (grown by `grow`) at z, sloping out to the outline (inset) SLOPE_RISE higher, up to `top`."""
    x, y0, y1 = FLOOR_W / 2 + grow, FLOOR_Y0 - grow, FLOOR_Y1 + grow
    X, z1 = CASE_W / 2 - inset, z + SLOPE_RISE
    lo = Part.makePolygon([Vector(-x, y0, z), Vector(x, y0, z), Vector(x, y1, z), Vector(-x, y1, z), Vector(-x, y0, z)])
    hi = Part.makePolygon([Vector(-X, inset, z1), Vector(X, inset, z1), Vector(X, CASE_L - inset, z1),
                           Vector(-X, CASE_L - inset, z1), Vector(-X, inset, z1)])
    # the square-cornered loft, trimmed to the rounded outline
    return Part.makeLoft([lo, hi], True, True).common(outline(z, z1, inset)).fuse(outline(z1, top, inset))


def door():
    return box(OPENING[0], OPENING[2], OPENING[1], OPENING[3], -BACK_DEPTH, FLOOR_Z - DOOR_DROP)


def foam():
    return box(-FLOOR_W / 2, FLOOR_W / 2, FOAM_Y, FLOOR_Y1, FLOOR_Z, FLOOR_Z + FOAM_T)


def j3():
    """Battery connector and its plug: KiCad has no 3D model, so the board STEP lacks them."""
    x0, y0 = main2case(J3_BOX[0], J3_BOX[3])
    x1, y1 = main2case(J3_BOX[2], J3_BOX[1])
    c, z = (x0 + x1) / 2, BOARD_BACK_Z - J3_H
    return (box(x0, x1, y0, y1, z, BOARD_BACK_Z), box(c - 2.9, c + 2.9, y1, y1 + J3_PLUG, z + 0.5, z + 5.0))


def keycaps(cursor):
    out = []
    for i, k in enumerate(CURSOR if cursor else KEYS):
        x, y = main2case(*k)
        w, h = cursor_size(i) if cursor else cap_size(k)
        z0 = BOARD_BACK_Z + BOARD_T + 1.0
        out.append(rbox(x, y, w, h, z0, front_z(y) + KEY_PROUD, 0.8))
    return Part.makeCompound(out)


def cell():
    return rbox(CELL_C[0], CELL_C[1], CELL[0], CELL[1], FLOOR_Z, FLOOR_Z + CELL[2], 1.0)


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
P_X0 = (BAY_W - PANEL[0]) / 2 - PANEL_SHIFT   # panel's FPC-end edge, bay x (shifted to centre the picture)
P_X1 = P_X0 + PANEL[0]
P_Y0, P_Y1 = PANEL_OFF_WALL, PANEL_OFF_WALL + PANEL[1]   # floats; carrier rev B's J1 holds it here
P_YC = (P_Y0 + P_Y1) / 2


def bay_box(x0, x1, y0, y1, z0, z1):
    ax, ay = bay2case(x0, y0)
    bx, by = bay2case(x1, y1)
    return box(min(ax, bx), max(ax, bx), min(ay, by), max(ay, by), z0, z1)


# The tail's route comes from carrier rev B's geometry.py (x is the same bay x in both frames).
sys.path.insert(0, os.path.join(HERE, "..", "..", "display-carrier-rev-b", "route"))
import geometry as G  # noqa: E402

TAIL_LEN = G.TAIL_LEN   # module outline edge -> end of contacts, from the calipers (geometry.py)
TAIL_T = 0.12           # [guess] single-layer polyimide film
TAIL_RECESS = 0.40      # [guess] depth of the recess in the module's back face that the tail lies in
TAIL_GAP = 0.05         # tail clearance from the module's end face (no shared faces: avoids z-fighting)
TAIL_EXIT = 2.0         # [guess] height of the tail's root above the module's back face
J1_SLOT_H = G.RISE - TAIL_RECESS / 2 - 1.0   # J1's slot above the carrier's back face (0.4 [guess])
CARRIER_T = 1.0


def arc_pts(cx, cz, r, a0, a1, n=24):
    return [(cx + r * math.cos(a0 + (a1 - a0) * i / n), cz + r * math.sin(a0 + (a1 - a0) * i / n))
            for i in range(n + 1)]


def path_len(pts):
    return sum(math.dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1))


def tail_path():
    """Centreline of the tail in (bay x, Z) before the tilt, from the root at the module edge to the
    contact end, for carrier rev B: root fold, flat in the panel's back recess past the wide part, a
    cosine S down through the notch to J1's slot, straight in. Returns (points, nominal length,
    slack, how far the film reaches behind the carrier's back face)."""
    zb = PANEL_BACK_Z
    zf = zb + TAIL_RECESS / 2                    # lies flat, centred in the panel's back recess
    zm = zb - CARRIER_T - J1_SLOT_H              # J1's slot
    r = 0.4                                      # bend radius at the panel corner
    xr = P_X0 - TAIL_T / 2 - TAIL_GAP + r        # bend centres, hugging the module's end face
    root = arc_pts(xr, zb + TAIL_EXIT - r, r, math.pi / 2, math.pi)    # root leaves the module, turns down
    root += arc_pts(xr, zf + r, r, math.pi, 1.5 * math.pi)              # and under, behind the panel
    x0 = G.x_wide_end                            # the S starts where the tail narrows
    x1 = G.J1_MOUTH_X - (G.STIFF_LEN - G.J1_INSERT)   # and ends where the straight stiffener starts
    s_curve = [(x0 + (x1 - x0) * i / 32, zf - (zf - zm) * (1 - math.cos(math.pi * i / 32)) / 2)
               for i in range(33)]
    pts = root + s_curve + [(G.J1_STOP_X, zm)]
    nominal = path_len(pts)
    slack = TAIL_LEN - nominal                   # bows the S a little in the notch; not drawn
    depth = zm - TAIL_T / 2 - (zb - CARRIER_T)   # < 0: the film sits in J1's slot, behind the carrier's back face
    return pts, nominal, slack, depth


def thick_band(pts, t):
    """2D polygon of a polyline thickened by t (normals per vertex)."""
    left, right = [], []
    n = len(pts)
    for i in range(n):
        x0, z0 = pts[max(i - 1, 0)]
        x1, z1 = pts[min(i + 1, n - 1)]
        dx, dz = x1 - x0, z1 - z0
        ln = math.hypot(dx, dz) or 1
        nx, nz = -dz / ln * t / 2, dx / ln * t / 2
        left.append((pts[i][0] + nx, pts[i][1] + nz))
        right.append((pts[i][0] - nx, pts[i][1] - nz))
    return left + right[::-1]


def split_by_length(pts, s0, s1):
    out, acc = [], 0.0
    for i in range(len(pts) - 1):
        a, b = pts[i], pts[i + 1]
        seg = math.dist(a, b)
        for frac in [k / 8 for k in range(9)]:
            s = acc + seg * frac
            if s0 - 1e-9 <= s <= s1 + 1e-9:
                q = (a[0] + (b[0] - a[0]) * frac, a[1] + (b[1] - a[1]) * frac)
                if not out or math.dist(out[-1], q) > 1e-6:
                    out.append(q)
        acc += seg
    return out


def tail_solid(pts, s0, s1, y0, y1, t=TAIL_T):
    sub = split_by_length(pts, s0, s1)
    poly = thick_band(sub, t)
    vs = []
    for bx, z in poly:
        cx, cy = bay2case(bx, y0)
        vs.append(Vector(cx, cy, z))
    vs.append(vs[0])
    face = Part.Face(Part.makePolygon(vs))
    return face.extrude(Vector(0, -(y1 - y0), 0))


def display_parts():
    z_back, z_front = PANEL_BACK_Z, LIP_Z
    glass_t = 1.1                                             # [guess] split of the 2.80
    parts = {}
    # module body (white backlight frame), full outline 69.30 x 50.20, behind the glass
    body = bay_box(P_X0, P_X1, P_Y0, P_Y1, z_back + SHOW_GAP, z_front - glass_t)
    # recess the tail's flat run lies in (FPC end, full tail width), so no tail face is coplanar with
    # a body face: coplanar faces z-fight (striped flicker) in the FreeCAD view
    body = body.cut(bay_box(P_X0 - 1.0, G.x_wide_end + 1.0, P_YC - 23.20, P_YC + 23.20, z_back - 1.0,
                            z_back + TAIL_RECESS))
    parts["Display_body"] = (body, (0.93, 0.93, 0.93))
    # LCD glass 64.75 x 46.20; far edge (away from the FPC) 1.70 from the module edge
    gx1 = P_X1 - 1.70
    parts["Display_glass"] = (bay_box(gx1 - 64.75, gx1, P_YC - 23.10, P_YC + 23.10, z_front - glass_t + SHOW_GAP,
                                      z_front - 0.10),
                              (0.55, 0.62, 0.62))
    # visual area 59.20 x 44.80 (2.40 from the far edge) and active area 57.60 x 43.20 (3.20 / 8.50)
    vx1 = P_X1 - 2.40
    parts["Display_VA"] = (bay_box(vx1 - 59.20, vx1, P_YC - 22.40, P_YC + 22.40, z_front - 0.09, z_front - 0.06),
                           (0.05, 0.05, 0.06))
    ax0 = P_X0 + 8.50
    parts["Display_AA_240x320"] = (bay_box(ax0, ax0 + 57.60, P_YC - 21.60, P_YC + 21.60, z_front - 0.05,
                                           z_front - 0.02), (0.10, 0.22, 0.40))
    # Tail (datasheet p.6, lengths from the calipers via geometry.py): 45.90 wide to 8.70 from the outline
    # edge, shoulder to G.WIDE_LEN, then 25.50 wide; the last G.STIFF_LEN is the 0.30 stiffener. Across: centred on the module (12.35-37.85 from its top edge).
    pts, nominal, slack, depth = tail_path()
    total = path_len(pts)
    log(f"tail: path without slack {nominal:.2f} mm, measured {TAIL_LEN:.2f} -> slack {slack:.2f} mm "
        f"(range {slack - 0.5:.2f}..{slack + 0.5:.2f}; rev B wants {G.SLACK:.2f}); enters J1 {-depth:.2f} mm behind the carrier's back face; "
        f"modelled length {total:.2f}")
    sy0, sy1 = P_YC - G.TAIL_W / 2, P_YC + G.TAIL_W / 2
    wide = tail_solid(pts, 0, 8.70, P_YC - 22.95, P_YC + 22.95)
    shoulder = tail_solid(pts, 8.70, G.WIDE_LEN, sy0 - 4.5, sy1 + 0.0)
    narrow = tail_solid(pts, G.WIDE_LEN, total - G.STIFF_LEN, sy0, sy1)
    stiff = tail_solid(pts, total - G.STIFF_LEN, total, sy0, sy1, 0.30)
    parts["Display_FPC_tail"] = (fuse_all([wide, shoulder, narrow]), (0.85, 0.55, 0.10))
    parts["Display_FPC_stiffener"] = (stiff, (0.30, 0.25, 0.10))
    return {k: (tilted(v[0]), v[1]) for k, v in parts.items()}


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
    if App.GuiUp:
        # KiCad's STEP gives soldermask 17 % and silkscreen 10 % transparency. Those ~770 small
        # transparent solids get depth-sorted against the cell and shells, and where they overlap
        # the live view shows a mottled pattern. Making the board opaque costs nothing you could see.
        for o in new:
            vo = getattr(o, "ViewObject", None)
            if vo is not None and hasattr(vo, "Transparency"):
                vo.Transparency = 0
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
    bs = back_shell()
    bs.translate(Vector(0, 0, -SHOW_GAP))       # seam (and the cell on the floor) apart: see SHOW_GAP
    add(doc, "BackShell", bs, navy, g_case, 35)
    for name, shape, col in (("BatteryDoor", door(), (0.20, 0.30, 0.65)), ("FoamStrip", foam(), (0.1, 0.1, 0.1))):
        shape.translate(Vector(0, 0, -SHOW_GAP))
        add(doc, name, shape, col, g_case)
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
    add(doc, "Cell_Adafruit_328", cell(), (0.80, 0.60, 0.20), g_misc, 20)
    add(doc, "FFC_50pin", ffc(), (0.90, 0.70, 0.15), g_misc)
    body, plug = j3()
    add(doc, "J3_battery_connector", body, (0.95, 0.95, 0.90), g_misc)
    add(doc, "J3_plug", plug, (0.85, 0.20, 0.15), g_misc)

    # Boards from KiCad STEP (same coordinates as the STL export: x as in KiCad, y negated).
    mb = import_step(doc, os.path.join(HERE, "boards", "h7b0-board.step"), "MainBoard")
    mb.Placement = Placement(Vector(-MAIN_CX, MAIN_Y0, BOARD_BACK_Z), Rotation())
    asm.addObject(mb)
    cb = import_step(doc, os.path.join(HERE, "boards", "display-carrier-rev-b.step"), "DisplayCarrier")
    flip = Placement(Vector(BAY_W / 2 + 50, BOARD_Y0 + 50, PANEL_BACK_Z), Rotation(Vector(0, 1, 0), 180))
    tilt = Placement(Vector(0, 0, 0), Rotation(Vector(1, 0, 0), TILT), Vector(0, POST_Y, LIP_Z))
    cb.Placement = tilt.multiply(flip)
    asm.addObject(cb)

    # Exploded copy: links to the same objects, pulled apart along Z, beside the assembled one.
    exp = doc.addObject("App::Part", "Exploded")
    dx = CASE_W + 40
    offsets = [(g_case.Group[0], 60), (g_keys, 75), (g_disp, 30), (cb, 15), (mb, 0),
               (g_misc, -20)] + [(o, -45) for o in g_case.Group[1:]]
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
        # Close the documents first: closing the window with one open asks "save changes?" (the view
        # changes for the renders mark it modified, even after doc.save()) and waits for an answer.
        for name in list(App.listDocuments()):
            App.closeDocument(name)
        Gui.getMainWindow().close()
