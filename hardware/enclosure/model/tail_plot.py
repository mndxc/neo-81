"""Side view of the display's FPC tail path (bay x vs Z, before the 6 deg tilt), from the same code
build_freecad.py uses. Writes renders/tail_path.png and prints the length budget.

    /Applications/FreeCAD.app/Contents/Resources/bin/python tail_plot.py   (needs matplotlib)
"""
import math
import os
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
fc = types.ModuleType("FreeCAD")
fc.Vector = fc.Placement = fc.Rotation = object
fc.GuiUp = False
sys.modules["FreeCAD"] = fc
sys.modules["Part"] = types.ModuleType("Part")
src = open(os.path.join(HERE, "build_freecad.py")).read()
src = src[:src.index("try:\n    main()")]
g = {"__file__": os.path.join(HERE, "build_freecad.py"), "__name__": "tailplot"}
exec(compile(src, "build_freecad.py", "exec"), g)

pts, nominal, slack, depth = g["tail_path"]()
L = g["path_len"](pts)
zb = g["PANEL_BACK_Z"]
P_X0 = g["P_X0"]

import matplotlib  # noqa: E402
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.patches import Rectangle  # noqa: E402

fig, ax = plt.subplots(figsize=(13, 5.5))
ax.add_patch(Rectangle((P_X0, zb), 30, g["PANEL"][2], color="#dddddd", label="panel, 2.80 (back recess holds the tail)"))
G = g["G"]
ax.add_patch(Rectangle((G.NOTCH_X1, zb - 1.0), 30 - G.NOTCH_X1, 1.0, color="#33aa66",
                       label=f"carrier rev B, 1.0 (notch to x {G.NOTCH_X1:.2f})"))
ax.add_patch(Rectangle((G.NOTCH_X1, zb - 3.0), G.J1_PAD_X + 0.6 - G.NOTCH_X1, 2.0, color="#999999",
                       label=f"J1 body, 2.0 (mouth at {G.NOTCH_X1:.2f})"))
ax.axvline(0, color="k", lw=2)
ax.text(0.2, zb + 3.3, "bay wall", fontsize=8)
ax.axvline(-g["WALL_RELIEF"], color="k", lw=1, ls="--")
ax.text(-0.9, zb - 4.4, f"relief {g['WALL_RELIEF']:.2f}", fontsize=7)
xs, zs = zip(*pts)
ax.plot(xs, zs, color="#dd8800", lw=2.5, label=f"FPC tail centreline, {L:.2f} mm")
acc = 0.0
marks = {8.7: "45.9 wide part ends", 13.2: "narrowed to 25.5", L - 3.5: "stiffener starts"}
for i in range(len(pts) - 1):
    seg = math.dist(pts[i], pts[i + 1])
    for m, t in marks.items():
        if acc <= m < acc + seg:
            f = (m - acc) / seg
            x = pts[i][0] + (pts[i + 1][0] - pts[i][0]) * f
            z = pts[i][1] + (pts[i + 1][1] - pts[i][1]) * f
            ax.plot(x, z, "ko", ms=4)
            ax.annotate(f"{t} ({m:.1f} mm along)", (x, z), (x - 4 + 3 * (m > 10), z + 1.5 + 0.9 * (m > 10) if z >= zb else z - 2.2),
                        fontsize=8, arrowprops=dict(arrowstyle="-", lw=0.5))
    acc += seg
ax.annotate("notch (no board)", (12, zb - 0.5), (12, zb - 2.8), fontsize=8, arrowprops=dict(arrowstyle="->"))
ax.annotate("root: bends down the module's end", (P_X0, zb + 1.5), (3.5, zb + 3.3), fontsize=8,
            arrowprops=dict(arrowstyle="->"))
ax.set_aspect("equal")
ax.set_xlim(-1, 30)
ax.set_ylim(zb - 4.8, zb + 4)
ax.set_xlabel("bay x (mm), seen from the back of the calculator")
ax.set_ylabel("Z (mm), + toward the front")
ax.set_title(f"Display FPC tail: the route needs {nominal:.1f} mm; measured length {G.TAIL_LEN:.2f} -> "
             f"{slack:.1f} mm spare, taken up as a slight bow in the S (carrier rev B)", fontsize=10)
ax.legend(loc="upper right", fontsize=8)
os.makedirs(os.path.join(HERE, "renders"), exist_ok=True)
fig.savefig(os.path.join(HERE, "renders", "tail_path.png"), dpi=110, bbox_inches="tight")
print(f"route without slack {nominal:.2f} mm, slack {slack:.2f} mm, modelled {L:.2f} mm")
