# The interactive objects (docs/IMPROVEMENTS_2026-12-09c/09_UI_ART.md 6): assets/models/props/{cabinet,window,barrier,barrier_scroll}.glb
#
#   blender -b -P art/blender/make_object_props.py      (uses make_capsule_character.py's parts writer)
#
# Unit sized (-0.5..0.5 on every axis; the view stretches each to its object's box: view/Draw.cpp drawMapObjects), vertex colors on one
# plain material, and each with its own silhouette so they read apart at night:
#   cabinet         a wardrobe: crown and plinth, two doors with iron hinges and ring handles, a warm glow in the gap between them
#                   (the door faces -z)
#   window          the sill to vault over: a stone block with a protruding cap, its top worn bright in the middle (where people go
#                   over), two broken iron bar stubs at the ends (the thin side is z)
#   barrier         a raised magic barrier: two posts, a violet membrane with lit runes, a cloth roll along the top (thin side z)
#   barrier_scroll  the same barrier before it is raised: a rolled cloth with rune knots lying on the floor (the view pulses its glow)
# Coordinates as make_capsule_character.py: the engine point (x, y, z) is the Blender point (x, z, y).
import math
import os
import sys

import bmesh
from mathutils import Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_capsule_character as C  # noqa: E402

C.OUT = os.path.join(C.PROJECT, "assets", "models", "props")

WOOD = (0.52, 0.33, 0.19, 1)
WOOD_DARK = (0.3, 0.18, 0.1, 1)
WOOD_WORN = (0.66, 0.46, 0.3, 1)
IRON = (0.2, 0.2, 0.23, 1)
GLOW = (1.0, 0.78, 0.45, 1)
INSIDE = (0.04, 0.03, 0.03, 1)
STONE = (0.46, 0.47, 0.5, 1)
STONE_DARK = (0.33, 0.34, 0.38, 1)
STONE_WORN = (0.72, 0.72, 0.7, 1)
VIOLET = (0.45, 0.25, 0.85, 1)
RUNE = (0.92, 0.85, 1.0, 1)
CLOTH = (0.86, 0.8, 0.66, 1)


def box(bm, matrix):
    bmesh.ops.create_cube(bm, size=1.0, matrix=matrix)


def block(p, color, x0, x1, y0, y1, z0, z1):
    """An axis box between engine coordinates."""
    m = C.scaled(C.at((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), x1 - x0, y1 - y0, z1 - z0)
    p.add(box, color, m)


def cylinder_x(p, color, y, z, r, x0, x1, seg=16):
    """A cylinder along engine x."""
    m = C.at((x0 + x1) / 2, y, z) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    p.add(C.cone, color, m, r1=r, r2=r, depth=x1 - x0, segments=seg)


def cabinet():
    p = C.Part()
    block(p, WOOD_DARK, -0.5, 0.5, 0.42, 0.5, -0.5, 0.48)    # crown
    block(p, WOOD_DARK, -0.49, 0.49, -0.5, -0.44, -0.47, 0.46)  # plinth
    block(p, WOOD, -0.46, 0.46, -0.44, 0.42, -0.4, 0.44)   # body
    block(p, INSIDE, -0.012, 0.012, -0.4, 0.38, -0.425, -0.39)  # the dark gap between the doors
    block(p, GLOW, -0.004, 0.004, -0.36, 0.34, -0.43, -0.42)   # a faint warm light through it
    for side in (-1, 1):
        x0, x1 = (0.014, 0.45) if side > 0 else (-0.45, -0.014)
        block(p, WOOD, x0, x1, -0.42, 0.4, -0.44, -0.4)          # the door
        block(p, WOOD_DARK, x0 + 0.06 * (1 if side > 0 else 0) + 0.05, x1 - 0.06 * (0 if side > 0 else 1) - 0.05, -0.3, 0.3,
              -0.452, -0.44)                                     # an inset panel
        block(p, WOOD_WORN, x0, x1, 0.37, 0.4, -0.446, -0.4)     # worn top edge
        hx = 0.44 if side > 0 else -0.44
        for hy in (-0.3, 0.28):
            block(p, IRON, hx - 0.03, hx + 0.03, hy - 0.035, hy + 0.035, -0.455, -0.43)  # hinges
        p.add(C.torus, IRON, C.at(side * 0.06, 0.0, -0.455) @ Matrix.Rotation(math.pi / 2, 4, "X"), major=0.035, minor=0.009, seg=14,
              ring=6)                                            # ring handles
    p.save("cabinet")


def window():
    p = C.Part()
    block(p, STONE, -0.5, 0.5, -0.5, 0.36, -0.45, 0.45)       # the block
    block(p, STONE_DARK, -0.5, 0.5, -0.5, -0.4, -0.47, 0.47)  # a darker footing
    block(p, STONE_DARK, -0.5, 0.5, 0.36, 0.5, -0.5, 0.5)     # the cap, out over both faces
    block(p, STONE_WORN, -0.32, 0.32, 0.36, 0.505, -0.42, 0.42)  # worn bright where people vault (a little above the cap: no z-fight)
    for k, x in enumerate((-0.42, -0.36, 0.36, 0.42)):
        h = 0.18 if k % 2 == 0 else 0.1                        # broken bars, different lengths
        block(p, IRON, x - 0.014, x + 0.014, 0.36, 0.36 + h, -0.014, 0.014)  # stubs standing out of the cap
    for i in range(5):                                         # mortar lines on both faces
        y = -0.4 + i * 0.16
        block(p, STONE_DARK, -0.5, 0.5, y - 0.006, y + 0.006, -0.455, 0.455)
    p.save("window")


def barrier():
    p = C.Part()
    for side in (-1, 1):
        block(p, WOOD_DARK, side * 0.5 - 0.06 * side - 0.03, side * 0.5 - 0.06 * side + 0.03, -0.5, 0.5, -0.5, 0.5)  # posts
        block(p, IRON, side * 0.47 - 0.04, side * 0.47 + 0.04, 0.38, 0.42, -0.52, 0.52)  # iron bands
    block(p, VIOLET, -0.44, 0.44, -0.46, 0.4, -0.12, 0.12)   # the membrane
    runes = [((-0.3, -0.1), (-0.3, 0.25)), ((-0.3, 0.15), (-0.18, 0.25)), ((-0.05, -0.2), (0.05, 0.2)), ((0.05, -0.2), (-0.05, 0.2)),
             ((0.2, -0.15), (0.32, 0.0)), ((0.32, 0.0), (0.2, 0.15)), ((-0.36, -0.32), (0.36, -0.32))]
    for (x0, y0), (x1, y1) in runes:                         # lit strokes on both faces
        length = math.hypot(x1 - x0, y1 - y0)
        angle = math.atan2(y1 - y0, x1 - x0)
        for face in (-1, 1):
            m = C.at((x0 + x1) / 2, (y0 + y1) / 2, face * 0.125) @ Matrix.Rotation(angle, 4, "Y")  # engine z is Blender y
            p.add(box, RUNE, m @ Matrix.Diagonal((length, 0.01, 0.025, 1)))
    cylinder_x(p, CLOTH, 0.44, 0.0, 0.06, -0.46, 0.46)       # the roll on top
    p.save("barrier")


def barrier_scroll():
    p = C.Part()
    cylinder_x(p, CLOTH, -0.38, 0.0, 0.12, -0.42, 0.42, seg=20)  # rolled cloth lying on the floor (the box bottom is the floor)
    cylinder_x(p, WOOD_DARK, -0.38, 0.0, 0.05, -0.5, 0.5)       # the rod through it
    for x in (-0.25, 0.0, 0.25):                                 # rune knots
        p.add(C.torus, VIOLET, C.at(x, -0.38, 0.0) @ Matrix.Rotation(math.pi / 2, 4, "Y"), major=0.13, minor=0.022, seg=18, ring=6)
        p.add(C.sphere, RUNE, C.at(x, -0.25, -0.03), radius=0.035, segments=10, rings=6)
    p.save("barrier_scroll")


def main():
    for o in list(C.bpy.data.objects):
        C.bpy.data.objects.remove(o, do_unlink=True)
    cabinet()
    window()
    barrier()
    barrier_scroll()


if __name__ == "__main__":
    main()
