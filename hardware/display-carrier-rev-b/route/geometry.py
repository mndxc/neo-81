"""Rev B geometry: where the panel's tail ends, and so where J1 and the notch go (2026-12-20).

Shared by outline_carrier.py and route_carrier.py. Rev A's board frame (README "Coordinates"), mm:
x from the bay's FPC-end wall, y with the posts at 51.72; the real top wall is at WALL_Y.
Numbers marked [guess] or [model] that set J1's x were replaced by bench measurements; two remain,
by decision (2026-12-21): ROOT_LEN / ROOT_X cancel out of the tip position, and RISE (the slot height
guess) moves J1 by ~0.16 per 0.5 mm, inside the 1.0 slack. Change a number here and run build.sh.

    python3 -I route/geometry.py       prints the budget
"""
import math

# ---- panel ---------------------------------------------------------------------------------------
BAY_W, PANEL_L = 74.47, 69.30          # bay interior [cal]; module length [datasheet]
PANEL_SHIFT = 2.65                     # toward the FPC-end wall, to centre the picture on the case
                                       # (decision 2026-12-02); assumes the bay is centred in the
                                       # case [guess: measurement 1]
P_X0 = (BAY_W - PANEL_L) / 2 - PANEL_SHIFT     # module's FPC-end edge, bay x (= -0.065)
PANEL_W = 50.20                        # module width, top wall -> posts [datasheet]

# ---- top wall and posts (calipers 2026-12-20) ------------------------------------------------------
# This file keeps rev A's frame: the posts (H1/H2) at y 51.72, J2 fixed to them. Rev A put the bay's
# top wall at y 0, but the calipers put it 3.9 mm further out, so the wall sits at WALL_Y < 0.
HOLE_Y = 51.72                         # H1/H2 centres, rev A's frame
POST_OD = 4.15                         # display posts' boss [cal]
WALL_TO_POST_NEAR = 53.75              # top inner wall -> near side of a post [cal]
WALL_TO_REV_A_TOP = 4.67               # top inner wall -> rev A's top edge, screwed in [cal]
_post_direct = WALL_TO_POST_NEAR + POST_OD / 2          # 55.83
_post_via_a = WALL_TO_REV_A_TOP + (HOLE_Y - 1.00)        # 55.39 (rev A's top edge is y 1.00)
WALL_TO_POST = (_post_direct + _post_via_a) / 2          # 55.61; the two agree to +-0.22
WALL_Y = HOLE_Y - WALL_TO_POST                           # top wall, this frame (-3.89)
# The top "wall" here is the snap bumps on it: what the module stops on when pushed up (2026-12-20).
# Window (lip opening) and the posts' tabs (old standoffs, toward the window), calipers 2026-12-20:
WINDOW_H = 42.00                       # A: window, inside edge to inside edge (the earlier 41.96 agrees)
TAB_TO_WINDOW = 4.40                   # B: post tab -> window's bottom edge
PANEL_TO_TAB_AT_WALL = 2.73            # C: module pushed against the bumps -> gap to the post tabs
WIN_CY = PANEL_W + PANEL_TO_TAB_AT_WALL - TAB_TO_WINDOW - WINDOW_H / 2   # 27.53 from the bumps
                                       # (8c: 6.0 / 49.3 from a bump -> 27.65: agrees)
AA_CY_ON_MODULE = PANEL_W / 2          # active area centred on the module's width [datasheet p. 6]
# Datum (user, 2026-12-20): the module rests ON the post tabs (unsanded, no shim) and against the
# FPC-end wall (a spacer fills the far end). The new screen protector's trim is centred on the
# picture, so the window's own centre no longer sets the position.
PANEL_OFF_WALL = PANEL_TO_TAB_AT_WALL  # 2.73: module on the tabs, 2.73 below the top-wall bumps
PICTURE_LOW = round(PANEL_OFF_WALL + AA_CY_ON_MODULE - WIN_CY, 2)   # +0.30: picture below the window's centre
P_Y0 = WALL_Y + PANEL_OFF_WALL         # module's top edge, this frame
TAIL_CY = P_Y0 + PANEL_W / 2           # tail centred on the module's width [datasheet p. 6]
# Locating pins on the module's back (datasheet p. 6, back view "4-Φ0.95"): centres 67.75 +-0.10 along x
# 47.04 +-0.10 across, centred on the module [datasheet; drawing looks centred]. Only the far-end pair is
# over the carrier (the FPC-end pair sit at x ~0.7, past the board's left edge, beside the tail).
PIN_D, PIN_DX, PIN_DY = 0.95, 67.75, 47.04   # [datasheet p.6; cal 2026-12-21: 0.95+, edges 0.30 / 1.10 as centred]
PIN_H = 0.65                           # pin height above the module's back [cal 2026-12-20]
PIN_X = round(P_X0 + (PANEL_L + PIN_DX) / 2, 3)          # far-end pair
PIN_Y = (round(P_Y0 + (PANEL_W - PIN_DY) / 2, 3), round(P_Y0 + (PANEL_W + PIN_DY) / 2, 3))
PIN_HOLE = (1.10, 1.25)                # top: snug (pin cal ~0.95-1.0), locates x and y; bottom: clearance, sets rotation only
BOARD_TOP_GAP = 1.00                   # board's top edge -> top wall
Y_T = round(WALL_Y + BOARD_TOP_GAP, 2)  # board's top edge
TAIL_W = 25.50                         # narrow part of the tail and the stiffener [datasheet]

# ---- tail along its length (case model build_freecad.py tail_path, same assumptions) ---------------
# Calipers 2026-12-20 (measurement 2), panel face down, tail in its tight factory fold, from the
# module's FPC-end edge: narrows at 13.0, stiffener from 21.3, end 26.0;
# bare contacts ~3.6. The datasheet's along-the-tail lengths (13.20, 26.70 +-0.50, stiffener 3.50)
# put the tip 1.3 mm short of the real one, so the lengths below are derived from the calipers.
# The fold sits in a recess in that edge (datasheet p. 6 front view; user, 2026-12-21): the edge's
# outer corners stand proud of it, so they meet the FPC-end wall and the calipers read from them,
# with no film added.
WIDE_END_FROM_EDGE = 13.00             # where the 45.9 mm wide part ends [cal]
TIP_FROM_EDGE = 26.00                  # end of the tail, lying flat [cal]
STIFF_LEN = 4.70                       # stiffener at the free end, 26.0 - 21.3 [cal] (datasheet 3.50)
ROOT_LEN = 2.26                        # length the factory fold uses before the tail lies flat
                                       # (model: exit 2.0 above the back [guess], r 0.4 bends)
ROOT_X = P_X0 + 0.29                   # where the folded tail starts to lie flat [model]
TAIL_LEN = round(ROOT_LEN + TIP_FROM_EDGE - (ROOT_X - P_X0), 2)       # module edge -> end, along the tail
WIDE_LEN = round(ROOT_LEN + WIDE_END_FROM_EDGE - (ROOT_X - P_X0), 2)  # wide part, from the root
RISE = 0.20 + 1.00 + 0.40              # recess centre -> J1 slot: half the 0.4 recess [guess],
                                       # board 1.0, slot 0.4 above the board's back [guess]

# ---- J1: XUNPU FPC-05FB-50PH20 (C2856838), rotated 270 so the mouth faces -x ---------------------
J1_MOUTH_LOCAL = 3.53                  # mouth face, footprint +y [3D model]
J1_PAD_LOCAL = 1.62                    # pad centres, footprint -y [footprint]
J1_INSERT = 3.00                       # mouth -> tail end when latched [datasheet bound: contacts >= 3.00]
SLACK = 1.00                           # tail length left over at nominal, bowed in the notch

# ---- J2: the same FPC-05FB since 2026-12-20 (was rev A's FPC-05F-50PH20, C2856813) ---------------
# Placed so its mouth face is where the FPC-05F's was (the main-board FFC length was set by it),
# same rotation. Its pads count the other way, so FB pad n is FPC-05F pad 51 - n: same x.
J2_F_MOUTH_LOCAL = 4.00                # FPC-05F mouth face, footprint +y [3D model: 1.5748 x 2.54]
J2_SHIFT = round(J2_F_MOUTH_LOCAL - J1_MOUTH_LOCAL, 2)   # FB origin this far toward the mouth (0.47)

# ---- notch ------------------------------------------------------------------------------------------
NOTCH_SIDE = 2.50                      # clearance each side of the 25.5 mm tail (it rests skewed)
NOTCH_R = 0.50                         # inside corners: JLCPCB router bit


def s_curve_extra(rise, run):
    """Extra length of a smooth (cosine) S rising `rise` over `run`: ~ (pi^2 / 16) rise^2 / run."""
    return math.pi ** 2 / 16 * rise ** 2 / run


x_wide_end = ROOT_X + (WIDE_LEN - ROOT_LEN)          # the tail can't bend before here
x_tip_flat = ROOT_X + (TAIL_LEN - ROOT_LEN)          # tip, if it lay flat all the way
x_stop0 = x_tip_flat - SLACK                         # first guess, then correct for the S
for _ in range(5):
    run = (x_stop0 - J1_INSERT - (STIFF_LEN - J1_INSERT)) - x_wide_end   # rise between wide part and stiffener
    x_stop0 = x_tip_flat - s_curve_extra(RISE, run) - SLACK
J1_STOP_X = round(x_stop0, 2)                        # tail end, latched
J1_MOUTH_X = round(J1_STOP_X - J1_INSERT, 2)
J1_X = round(J1_MOUTH_X + J1_MOUTH_LOCAL, 2)         # footprint origin
J1_Y = TAIL_CY
J1_PAD_X = J1_X + J1_PAD_LOCAL
RISE_RUN = round(run, 2)

NOTCH_X1 = J1_MOUTH_X                                 # notch ends at J1's mouth
NOTCH_Y0 = round(TAIL_CY - TAIL_W / 2 - NOTCH_SIDE, 2)
NOTCH_Y1 = round(TAIL_CY + TAIL_W / 2 + NOTCH_SIDE, 2)

if __name__ == '__main__':
    print('module FPC edge       x %6.2f' % P_X0)
    print('tail lies flat from   x %6.2f; wide part ends x %.2f' % (ROOT_X, x_wide_end))
    print('tip if flat           x %6.2f (calipers; tail %.2f along its length)' % (x_tip_flat, TAIL_LEN))
    print('rise %.2f over %.2f mm (S adds %.2f); slack %.2f' % (RISE, RISE_RUN, s_curve_extra(RISE, RISE_RUN), SLACK))
    print('J1: stop x %.2f, mouth x %.2f, origin (%.2f, %.2f), pads x %.2f' % (J1_STOP_X, J1_MOUTH_X, J1_X, J1_Y, J1_PAD_X))
    print('stiffener outside J1  %.2f mm' % (STIFF_LEN - J1_INSERT))
    print('top wall y %.2f (post %.2f from it: direct %.2f, via rev A %.2f); board top y %.2f' % (WALL_Y, WALL_TO_POST, _post_direct, _post_via_a, Y_T))
    print('panel y %.2f-%.2f: on the post tabs, %.2f off the bumps; picture %+.2f below the window centre (%.2f from the bumps)' % (P_Y0, P_Y0 + PANEL_W, PANEL_OFF_WALL, PICTURE_LOW, WIN_CY))
    print('notch x 3.00-%.2f, y %.2f-%.2f' % (NOTCH_X1, NOTCH_Y0, NOTCH_Y1))
    print('locating holes x %.2f, y %.2f (%.2f) and %.2f (%.2f) for the module\'s 0.95 pins' % (PIN_X, PIN_Y[0], PIN_HOLE[0], PIN_Y[1], PIN_HOLE[1]))
