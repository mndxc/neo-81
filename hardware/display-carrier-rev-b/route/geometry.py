"""Rev B geometry: where the panel's tail ends, and so where J1 and the notch go (2026-12-20).

Shared by outline_carrier.py and route_carrier.py. Bay coordinates (README "Coordinates"), mm.
Every number marked [guess] or [model] is replaced by a bench measurement before ordering
(README "Measure before ordering"); change it here and re-run both scripts.

    python3 -I route/geometry.py       prints the budget
"""
import math

# ---- panel ---------------------------------------------------------------------------------------
BAY_W, PANEL_L = 74.47, 69.30          # bay interior [cal]; module length [datasheet]
PANEL_SHIFT = 2.65                     # toward the FPC-end wall, to centre the picture on the case
                                       # (decision 2026-12-02); assumes the bay is centred in the
                                       # case [guess: measurement 1]
P_X0 = (BAY_W - PANEL_L) / 2 - PANEL_SHIFT     # module's FPC-end edge, bay x (= -0.065)
TAIL_CY = 25.10                        # tail centred on the module's 50.20 width [datasheet p. 6]
TAIL_W = 25.50                         # narrow part of the tail and the stiffener [datasheet]

# ---- tail along its length (case model build_freecad.py tail_path, same assumptions) ---------------
TAIL_LEN = 26.70                       # module outline edge -> end of contacts, +-0.50 [datasheet]
ROOT_LEN = 2.26                        # length the factory fold uses before the tail lies flat
                                       # (model: exit 2.0 above the back [guess], r 0.4 bends)
ROOT_X = P_X0 + 0.29                   # where the folded tail starts to lie flat [model]
WIDE_LEN = 13.20                       # 45.9 mm wide part with parts on it, from the root [datasheet]
STIFF_LEN = 3.50                       # stiffener at the free end [datasheet]
RISE = 0.20 + 1.00 + 0.40              # recess centre -> J1 slot: half the 0.4 recess [guess],
                                       # board 1.0, slot 0.4 above the board's back [guess]

# ---- J1: XUNPU FPC-05FB-50PH20 (C2856838), rotated 270 so the mouth faces -x ---------------------
J1_MOUTH_LOCAL = 3.53                  # mouth face, footprint +y [3D model]
J1_PAD_LOCAL = 1.62                    # pad centres, footprint -y [footprint]
J1_INSERT = 3.00                       # mouth -> tail end when latched [guess: measurement 3]
SLACK = 1.00                           # tail length left over at nominal, bowed in the notch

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
    print('tip if flat           x %6.2f (+-0.50 tail tolerance)' % x_tip_flat)
    print('rise %.2f over %.2f mm (S adds %.2f); slack %.2f' % (RISE, RISE_RUN, s_curve_extra(RISE, RISE_RUN), SLACK))
    print('J1: stop x %.2f, mouth x %.2f, origin (%.2f, %.2f), pads x %.2f' % (J1_STOP_X, J1_MOUTH_X, J1_X, J1_Y, J1_PAD_X))
    print('stiffener outside J1  %.2f mm' % (STIFF_LEN - J1_INSERT))
    print('notch x 3.00-%.2f, y %.2f-%.2f' % (NOTCH_X1, NOTCH_Y0, NOTCH_Y1))
