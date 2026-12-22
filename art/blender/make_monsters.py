# The taggers' monster forms (one per character set): assets/models/characters/monster/<set>_{body,head,hand,foot}.glb.
#
#   blender -b -P art/blender/make_monsters.py
#
# Same kit as the floating capsule character (make_capsule_character.py: separate parts at real size around their own centers, vertex
# colors, the same sizes so the view places them on the same spots), but each set's tagger is a monster of its own instead of the
# survivor with a hat: a jack-o'-lantern, a yeti, a werewolf, a mummy, a ghost, a vampire, a skeleton and a witch. The view draws these
# parts untinted (tables/sets.table `monster`, source/view/Draw.cpp).
import math
import os
import sys

import bmesh
from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_capsule_character as kit  # noqa: E402
from make_capsule_character import (BODY_HEIGHT, BODY_RADIUS, DARK, HEAD_RADIUS, WHITE, Part, at, bmesh_cube, capsule, cone,  # noqa: E402
                                    scaled, sphere, torus)

kit.OUT = os.path.join(kit.PROJECT, "assets", "models", "characters", "monster")
R, H, HR = BODY_RADIUS, BODY_HEIGHT, HEAD_RADIUS
GLOW_Y = (1.0, 0.85, 0.2, 1.0)
GLOW_R = (1.0, 0.15, 0.1, 1.0)
GLOW_B = (0.45, 0.85, 1.0, 1.0)
BLACK = (0.04, 0.03, 0.05, 1.0)


def jewel(p, color, y, z, size):
    for trim, depth, width in ((kit.GOLD, 0, size), (color, 0.022, size * 0.65)):
        kit.panel(p, trim, (0, y, z + math.copysign(depth, z)), (width, width, 0.034), math.pi / 4)


def rot(axis, a):
    return Matrix.Rotation(a, 4, axis)


def ring_of(p, color, n, radius, y, size, z_scale=1.0, tilt=0.0):
    """n small spikes (fur tufts, ribs) round the body at height y."""
    for k in range(n):
        a = 2 * math.pi * k / n
        m = at(math.sin(a) * radius, y, math.cos(a) * radius) @ rot("Z", -a) @ rot("X", -math.pi / 2 - tilt)  # outward, then down
        p.add(cone, color, m, r1=size, r2=0.0, depth=size * 2.2 * z_scale, segments=6)


def claws(p, color, n=3, length=0.06):
    for k in range(n):
        x = (k - (n - 1) / 2) * 0.05
        p.add(cone, color, at(x, -0.02, 0.1) @ rot("X", -math.pi / 2), r1=0.018, r2=0.0, depth=length, segments=6)


def paw(name, fur, pad=None, size=1.0, claw=(0.92, 0.9, 0.85, 1.0)):
    p = Part()
    p.add(sphere, fur, scaled(at(0, 0, 0), 1.15 * size, 1.0 * size, 1.1 * size), radius=0.1, segments=14, rings=9)
    if pad:
        p.add(sphere, pad, scaled(at(0, -0.06 * size, 0.02), 0.8 * size, 0.3, 0.8 * size), radius=0.08, segments=10, rings=6)
    claws(p, claw)
    p.save(name)


def boot(name, color, pointy=False, sole=DARK):
    p = Part()
    p.add(sphere, color, scaled(at(0, 0, 0.02), 1.0, 0.75, 1.6), radius=0.1, segments=16, rings=10)
    p.add(cone, sole, scaled(at(0, -0.06, 0.02), 1.0, 1.0, 1.55), r1=0.1, r2=0.1, depth=0.02, segments=16)
    if pointy:
        p.add(cone, color, at(0, 0.0, 0.2) @ rot("X", -math.pi / 2 - 0.5), r1=0.05, r2=0.0, depth=0.18, segments=10)
    p.save(name)


def glove(name, color, fingers=None):
    p = Part()
    p.add(sphere, color, scaled(at(0, 0, 0), 1.0, 1.05, 0.95), radius=0.1, segments=16, rings=10)
    p.add(sphere, color, at(0.0, 0.03, 0.07), radius=0.045, segments=10, rings=6)
    if fingers:
        claws(p, fingers, n=4, length=0.07)
    p.save(name)


# ---------------------------------------------------------------- flame: a jack-o'-lantern in a ragged dark cloak
def flame():
    orange, stem, cloak, ember = (0.98, 0.52, 0.1, 1), (0.3, 0.45, 0.15, 1), (0.16, 0.1, 0.12, 1), (0.95, 0.35, 0.05, 1)
    p = Part()
    p.add(cone, cloak, at(0, -0.05, 0), r1=R + 0.06, r2=R * 0.7, depth=H * 0.9, segments=10)  # a ragged cone of a cloak
    for k in range(10):  # torn strips at the hem
        a = 2 * math.pi * (k + 0.5) / 10
        p.add(cone, cloak, at(math.sin(a) * (R + 0.02), -H * 0.5 + 0.02, math.cos(a) * (R + 0.02)) @ rot("X", math.pi), r1=0.07, r2=0.0,
              depth=0.16, segments=4)
    p.add(torus, ember, at(0, H * 0.42, 0), major=R * 0.72, minor=0.05)  # glowing collar
    for edge, tint in ((False, kit.RUBY), (True, ember)):
        p.add(kit.mantle, tint, lobes=6, drop=0.165, flare=0.372, edge=edge)
    for side in (-1, 1):
        jewel(p, GLOW_Y, 0.175, side * 0.378, 0.121)
    p.save("flame_body")
    p = Part()
    p.add(sphere, orange, scaled(at(0, 0, 0), 1.04, 0.92, 1.01), radius=HR + 0.02, segments=24, rings=14)
    for k in range(8):  # ridges
        a = 2 * math.pi * k / 8
        p.add(sphere, (0.9, 0.42, 0.06, 1), scaled(at(math.sin(a) * 0.205, 0, math.cos(a) * 0.205), 0.461, 0.939, 0.461), radius=HR, segments=12,
              rings=10)
    p.add(cone, stem, at(0.02, HR + 0.02, -0.02) @ rot("Y", 0.3), r1=0.05, r2=0.035, depth=0.14, segments=8)
    for side in (-1, 1):  # triangle eyes, glowing
        p.add(cone, GLOW_Y, at(side * 0.1, 0.06, HR + 0.07) @ rot("X", math.pi / 2), r1=0.06, r2=0.06, depth=0.04, segments=3)
    p.add(cone, GLOW_Y, scaled(at(0, -0.09, HR + 0.06) @ rot("X", math.pi / 2), 2.6, 1.0, 0.7), r1=0.05, r2=0.05, depth=0.04, segments=3)
    for side in (-1, 1):
        kit.puff(p, stem, (side * 0.101, 0.269, 0), (0.136, 0.042, 0.084), side * 0.38)
        kit.puff(p, cloak, (side * 0.113, 0.128, 0.296), (0.088, 0.024, 0.029), -side * 0.33)
    for x in (-0.066, 0.066):
        kit.panel(p, orange, (x, -0.104, 0.35), (0.027, 0.036, 0.023))
    p.save("flame_head")
    glove("flame_hand", cloak, fingers=(0.95, 0.5, 0.1, 1))
    boot("flame_foot", cloak, pointy=True)


# ---------------------------------------------------------------- frost: a yeti
def frost():
    fur, face, horn, pad = (0.79, 0.9, 0.98, 1), (0.29, 0.45, 0.69, 1), (0.85, 0.82, 0.72, 1), (0.45, 0.6, 0.8, 1)
    p = Part()
    p.add(capsule, fur, scaled(at(0, 0, 0), 1.12, 1.0, 1.05), radius=R, height=H)
    for i, y in enumerate((-0.32, -0.12, 0.08, 0.28)):
        ring_of(p, fur, 12, R * 1.08, y, 0.07, tilt=0.6 + 0.1 * i)  # shaggy tufts pointing down
    p.add(sphere, face, scaled(at(0, 0.0, R * 0.9), 0.8, 1.1, 0.35), radius=0.2, segments=14, rings=10)  # bare chest
    for side in (-1, 1):
        for i in range(3):
            p.add(cone, GLOW_B if i == 1 else kit.ICE,
                  at(side * (0.23 + 0.083 * i), 0.339 - i * 0.046, -0.19) @ rot("Y", side * (0.25 + i * 0.36)),
                  r1=0.098, r2=0, depth=0.33, segments=5)
    kit.piping(p, kit.ICE, 0.347, 0.327, 0.055)
    p.save("frost_body")
    p = Part()
    p.add(sphere, fur, at(0, 0, 0), radius=HR + 0.03, segments=24, rings=14)
    ring_of(p, fur, 10, HR * 0.95, 0.1, 0.06, tilt=0.9)
    p.add(sphere, face, scaled(at(0, -0.02, HR - 0.06), 1.15, 1.0, 0.5), radius=0.17, segments=16, rings=10)
    for side in (-1, 1):
        p.add(cone, horn, at(side * 0.266, 0.216, -0.02) @ rot("Y", side * 0.5) @ rot("X", -0.3), r1=0.083, r2=0.004, depth=0.317, segments=10)
        p.add(cone, WHITE, at(side * 0.04, -0.12, HR - 0.02) @ rot("X", math.pi), r1=0.018, r2=0.0, depth=0.05, segments=6)  # tusks
    p.add(sphere, DARK, scaled(at(0, -0.08, HR - 0.02), 1.8, 0.5, 0.5), radius=0.035, segments=10, rings=6)
    for side in (-1, 1):
        kit.puff(p, BLACK, (side * 0.069, 0.03, 0.296), (0.044, 0.037, 0.014))
        kit.puff(p, GLOW_B, (side * 0.069, 0.03, 0.31), (0.022, 0.022, 0.009))
        kit.puff(p, WHITE, (side * 0.093, 0.094, 0.272), (0.107, 0.035, 0.037), -side * 0.27)
    p.save("frost_head")
    paw("frost_hand", fur, pad=pad, size=1.3)
    paw("frost_foot", fur, pad=pad, size=1.25)


# ---------------------------------------------------------------- shadow: a werewolf
def shadow():
    fur, belly, shirt, nose = (0.29, 0.22, 0.37, 1), (0.68, 0.54, 0.65, 1), (0.36, 0.25, 0.5, 1), (0.08, 0.06, 0.06, 1)
    p = Part()
    p.add(capsule, fur, scaled(at(0, 0, 0), 1.1, 1.0, 1.0), radius=R, height=H)
    p.add(cone, shirt, at(0, -0.14, 0), r1=R * 1.13, r2=R * 1.13, depth=0.42, segments=9)  # a torn shirt
    for k in range(9):
        a = 2 * math.pi * (k + 0.5) / 9
        p.add(cone, shirt, at(math.sin(a) * R * 1.1, -0.38, math.cos(a) * R * 1.1) @ rot("X", math.pi), r1=0.06, r2=0.0, depth=0.1,
              segments=4)
    p.add(sphere, belly, scaled(at(0, 0.22, R * 0.82), 0.8, 0.7, 0.35), radius=0.2, segments=14, rings=10)  # chest fur
    ring_of(p, fur, 10, R * 1.02, 0.36, 0.06, tilt=0.4)
    kit.piping(p, kit.INK, 0.285, 0.343, 0.064)
    jewel(p, (0.72, 0.37, 1, 1), 0.25, 0.393, 0.133)
    kit.puff(p, fur, (0.19, -0.082, -0.45), (0.13, 0.298, 0.133), 0.86)
    kit.puff(p, belly, (0.394, 0.104, -0.45), (0.089, 0.159, 0.095), 0.77)
    p.save("shadow_body")
    p = Part()
    p.add(sphere, fur, scaled(at(0, 0, -0.02), 1.0, 0.95, 1.0), radius=HR + 0.02, segments=24, rings=14)
    p.add(sphere, belly, scaled(at(0, -0.06, HR + 0.03), 0.7, 0.55, 1.0), radius=0.13, segments=14, rings=10)  # snout
    p.add(sphere, nose, at(0, -0.02, HR + 0.15), radius=0.04, segments=10, rings=6)
    for side in (-1, 1):
        p.add(cone, fur, at(side * 0.15, HR + 0.04, -0.04) @ rot("Y", side * 0.3), r1=0.08, r2=0.0, depth=0.2, segments=4)  # ears
        p.add(sphere, GLOW_Y, scaled(at(side * 0.09, 0.07, HR - 0.02), 1.3, 0.8, 0.6), radius=0.035, segments=10, rings=6)
        p.add(cone, WHITE, at(side * 0.05, -0.13, HR + 0.08) @ rot("X", math.pi), r1=0.016, r2=0.0, depth=0.05, segments=6)  # fangs
    for side in (-1, 1):
        for i in range(3):
            kit.puff(p, fur if i < 2 else belly, (side * 0.242, 0.036 - 0.078 * i, 0.028),
                     (0.145 - 0.015 * i, 0.058, 0.094), side * (0.3 + 0.2 * i))
        kit.puff(p, BLACK, (side * 0.104, 0.118, 0.22), (0.086, 0.026, 0.033), -side * 0.39)
    p.save("shadow_head")
    paw("shadow_hand", fur, pad=nose, size=1.15)
    paw("shadow_foot", fur, pad=nose, size=1.2)


# ---------------------------------------------------------------- vine: a mummy
def vine():
    wrap, dark_wrap = (0.9, 0.86, 0.74, 1), (0.74, 0.68, 0.55, 1)
    p = Part()
    p.add(capsule, dark_wrap, at(0, 0, 0), radius=R - 0.01, height=H)

    # Follow the rounded ends of the capsule instead of leaving floating hoops.
    def wrap_radius(h):
        dy = max(0, abs(h) - (H / 2 - R + 0.01))
        return math.sqrt(max((R - 0.01) ** 2 - dy ** 2, 0.01)) + 0.019

    for i in range(9):  # bandage strips round and round, a little tilted each
        y = -H * 0.42 + i * H * 0.105
        tilt = 0.093 if i % 2 else -0.093
        p.add(cone, wrap if i % 2 == 0 else dark_wrap, at(0, y, 0) @ rot("Y", tilt),
              r1=wrap_radius(y - 0.059), r2=wrap_radius(y + 0.059), depth=0.118, segments=24)
    p.add(cone, wrap, at(0.16, -H * 0.5 - 0.1, -0.1) @ rot("X", 0.3), r1=0.035, r2=0.02, depth=0.25, segments=6)  # a loose end trailing
    kit.piping(p, kit.MINT, 0.32, 0.296, 0.054)
    for side in (-1, 1):
        jewel(p, kit.LEAF, 0.206, side * 0.383, 0.145)
    p.save("vine_body")
    p = Part()
    p.add(sphere, dark_wrap, at(0, 0, 0), radius=HR, segments=24, rings=14)
    for i in (0, 1, 4, 5):
        y = -HR * 0.75 + i * HR * 0.3
        rr = math.sqrt(max(HR * HR - y * y, 0.01)) + 0.01
        p.add(torus, wrap, at(0, y, 0) @ rot("Y", 0.12 * (1 if i % 2 else -1)), major=rr - 0.016, minor=0.038)
    for side in (-1, 1):
        kit.puff(p, kit.LEAF, (side * 0.106, 0.297, -0.056), (0.062, 0.166, 0.047), side * 1.03)
    kit.puff(p, kit.MINT, (0, 0.358, -0.064), (0.055, 0.149, 0.045), -0.13)
    kit.puff(p, BLACK, (0, 0.025, 0.246), (0.183, 0.067, 0.039))
    for side in (-1, 1):
        kit.puff(p, GLOW_Y, (0.09 * side, 0.024, 0.285), (0.026, 0.035, 0.015))
    p.save("vine_head")
    p = Part()
    p.add(sphere, wrap, scaled(at(0, 0, 0), 1.0, 1.05, 0.95), radius=0.1, segments=16, rings=10)
    p.add(torus, dark_wrap, at(0, 0, 0) @ rot("Y", 0.4), major=0.095, minor=0.018)
    p.save("vine_hand")
    p = Part()
    p.add(sphere, wrap, scaled(at(0, 0, 0.02), 1.0, 0.7, 1.5), radius=0.1, segments=16, rings=10)
    p.add(torus, dark_wrap, at(0, 0, 0.02) @ rot("Y", math.pi / 2), major=0.09, minor=0.016)
    p.save("vine_foot")


# ---------------------------------------------------------------- wind: a ghost under a sheet
def wind():
    sheet, shade = (0.71, 0.9, 0.91, 1), (0.26, 0.57, 0.65, 1)
    p = Part()
    p.add(cone, sheet, at(0, 0, 0), r1=R + 0.12, r2=R * 0.85, depth=H, segments=24)
    for k in range(8):  # a wavy hem
        a = 2 * math.pi * k / 8
        p.add(sphere, shade, scaled(at(math.sin(a) * (R + 0.08), -H * 0.5, math.cos(a) * (R + 0.08)), 1.0, 0.8, 1.0), radius=0.1,
              segments=10, rings=6)
    kit.piping(p, shade, 0.355, 0.334, 0.055)
    for side in (-1, 1):
        for i in range(3):
            kit.puff(p, kit.MINT if i == 1 else GLOW_B, (side * (0.388 - i * 0.028), 0.31 - i * 0.104, -0.175),
                     (0.071, 0.262 - i * 0.035, 0.065), side * 0.91)
    jewel(p, kit.MINT, 0.319, 0.38, 0.126)
    p.save("wind_body")
    p = Part()
    p.add(sphere, sheet, scaled(at(0, 0.02, 0), 1.12, 1.15, 1.12), radius=HR, segments=24, rings=14)
    for side in (-1, 1):
        p.add(sphere, BLACK, scaled(at(side * 0.1, 0.03, HR + 0.0), 0.8, 1.4, 0.4), radius=0.06, segments=12, rings=8)
    p.add(sphere, BLACK, scaled(at(0, -0.1, HR + 0.0), 1.0, 1.3, 0.4), radius=0.045, segments=12, rings=8)  # "ooo"
    for side in (-1, 1):
        kit.puff(p, GLOW_B, (side * 0.1, 0.036, 0.293), (0.019, 0.037, 0.011))
    p.add(torus, kit.GOLD, at(0, 0.407, 0) @ rot("Y", -0.17), major=0.184, minor=0.022)
    p.save("wind_head")
    p = Part()  # a sheet nub with a trailing wisp
    p.add(sphere, sheet, scaled(at(0, 0, 0), 1.0, 0.9, 1.0), radius=0.1, segments=14, rings=9)
    p.add(cone, sheet, at(0, -0.02, -0.12) @ rot("X", math.pi / 2), r1=0.07, r2=0.0, depth=0.16, segments=10)
    p.save("wind_hand")
    p = Part()  # no feet: a faint wisp under the hem
    p.add(sphere, shade, scaled(at(0, 0, 0), 0.8, 0.4, 0.8), radius=0.08, segments=10, rings=6)
    p.save("wind_foot")


# ---------------------------------------------------------------- mirror: a vampire
def mirror():
    pale, hair, cape, lining, vest = (0.86, 0.88, 0.92, 1), (0.08, 0.06, 0.1, 1), (0.1, 0.08, 0.12, 1), (0.7, 0.05, 0.1, 1), (0.95, 0.95, 0.95, 1)
    p = Part()
    p.add(capsule, cape, at(0, 0, 0), radius=R, height=H)
    # the high collar: two red-lined wings rising behind the head
    for side in (-1, 1):
        m = at(side * 0.2, H * 0.5 + 0.02, -0.08) @ rot("Z", side * -0.45) @ rot("X", -0.25)
        p.add(bmesh_cube, cape, scaled(m, 0.26, 0.38, 0.03))
        p.add(bmesh_cube, lining, scaled(m @ Matrix.Translation((0, 0.018, 0)), 0.22, 0.34, 0.012))
    p.add(cone, cape, at(0, -0.05, -0.04), r1=R + 0.1, r2=R + 0.02, depth=H * 0.85, segments=24)  # the cape
    kit.puff(p, vest, (0, 0.115, 0.349), (0.146, 0.232, 0.06))
    for side in (-1, 1):
        kit.puff(p, lining, (0.117 * side, 0.244, 0.392), (0.137, 0.061, 0.047), -side * 0.27)
        kit.puff(p, lining, (0.135 * side, 0.004, -0.453), (0.057, 0.242, 0.036), side * 0.57)
    jewel(p, GLOW_R, 0.228, 0.434, 0.104)
    jewel(p, GLOW_R, -0.174, -0.479, 0.117)
    p.save("mirror_body")
    p = Part()
    p.add(sphere, pale, at(0, 0, 0), radius=HR, segments=24, rings=16)
    p.add(sphere, hair, scaled(at(0, 0.08, -0.03), 1.06, 0.78, 1.04), radius=HR + 0.015, segments=24, rings=12)  # slicked back
    p.add(cone, hair, at(0, 0.13, HR - 0.04) @ rot("X", -math.pi / 2 - 0.9), r1=0.05, r2=0.0, depth=0.1, segments=6)  # widow's peak
    for side in (-1, 1):
        p.add(sphere, GLOW_R, scaled(at(side * 0.09, 0.02, HR - 0.02), 1.3, 0.8, 0.6), radius=0.035, segments=10, rings=6)
        p.add(cone, WHITE, at(side * 0.04, -0.1, HR - 0.03) @ rot("X", math.pi), r1=0.016, r2=0.0, depth=0.055, segments=6)  # fangs
        p.add(cone, pale, at(side * (HR + 0.0), 0.02, 0.0) @ rot("Y", side * math.pi / 2) @ rot("X", -0.6), r1=0.05, r2=0.0, depth=0.12,
              segments=4)  # pointed ears
    p.add(sphere, (0.35, 0.05, 0.08, 1), scaled(at(0, -0.075, HR - 0.02), 1.6, 0.4, 0.5), radius=0.03, segments=10, rings=6)
    kit.piping(p, kit.GOLD, 0.253, 0.168, 0.026)
    for i in range(6):
        a = math.tau * i / 6
        p.add(cone, kit.GOLD, at(0.165 * math.sin(a), 0.321, 0.165 * math.cos(a)), r1=0.051, r2=0, depth=0.143, segments=5)
    jewel(p, GLOW_R, 0.294, 0.193, 0.075)
    p.save("mirror_head")
    glove("mirror_hand", pale, fingers=(0.35, 0.05, 0.1, 1))
    boot("mirror_foot", hair, pointy=True)


# ---------------------------------------------------------------- bell: a skeleton
def bell():
    bone, dark_bone, coat = (0.94, 0.92, 0.84, 1), (0.7, 0.67, 0.58, 1), (0.14, 0.13, 0.16, 1)
    p = Part()
    p.add(capsule, coat, scaled(at(0, 0, 0), 0.9, 1.0, 0.85), radius=R, height=H)  # the dark inside
    p.add(cone, bone, at(0, 0.05, 0), r1=0.05, r2=0.05, depth=H * 0.8, segments=8)  # spine
    for i in range(4):  # ribs
        y = 0.28 - i * 0.12
        p.add(torus, bone, scaled(at(0, y, 0), 1, 1, 0.96), major=(0.292, 0.329, 0.323, 0.318)[i], minor=0.028, seg=20, ring=6)
    p.add(sphere, bone, scaled(at(0, -H * 0.36, 0), 1.0, 0.45, 0.8), radius=R * 0.85, segments=16, rings=8)  # hips
    p.add(cone, bone, at(0, 0.38, 0), r1=R * 0.85, r2=R * 0.85, depth=0.05, segments=16)  # collarbones
    kit.piping(p, kit.RUBY, 0.336, 0.307, 0.05)
    for side in (-1, 1):
        kit.puff(p, kit.GOLD, (side * 0.317, 0.299, 0.064), (0.087, 0.085, 0.09))
    kit.panel(p, bone, (0, 0.059, 0.315), (0.056, 0.481, 0.046))
    p.save("bell_body")
    p = Part()
    p.add(sphere, bone, scaled(at(0, 0.03, 0), 1.0, 1.0, 1.05), radius=HR, segments=24, rings=16)
    p.add(bmesh_cube, bone, scaled(at(0, -0.15, 0.08), 0.3, 0.12, 0.24))  # jaw
    for side in (-1, 1):
        p.add(sphere, BLACK, scaled(at(side * 0.1, 0.03, HR - 0.03), 1.1, 1.1, 0.6), radius=0.065, segments=12, rings=8)
        p.add(sphere, GLOW_B, at(side * 0.1, 0.03, HR - 0.0), radius=0.018, segments=8, rings=6)  # pinprick lights
    p.add(cone, BLACK, at(0, -0.06, HR - 0.01) @ rot("X", math.pi / 2), r1=0.035, r2=0.035, depth=0.04, segments=3)  # nose hole
    for k in range(6):  # teeth
        p.add(bmesh_cube, dark_bone, scaled(at(-0.075 + k * 0.03, -0.13, 0.2), 0.008, 0.04, 0.01))
    kit.puff(p, kit.RUBY, (0, 0.237, -0.024), (0.241, 0.117, 0.236))
    for side in (-1, 1):
        kit.puff(p, kit.RUBY, (side * 0.217, 0.296, 0), (0.069, 0.165, 0.07), -side * 1.027)
        kit.puff(p, kit.GOLD, (side * 0.353, 0.182, 0), (0.073, 0.081, 0.073))
    kit.piping(p, kit.GOLD, 0.201, 0.228, 0.023)
    p.save("bell_head")
    p = Part()  # a bony hand: a small palm, long finger bones
    p.add(sphere, bone, scaled(at(0, 0, 0), 0.9, 0.5, 0.8), radius=0.08, segments=12, rings=8)
    for k in range(4):
        p.add(cone, bone, at(-0.045 + k * 0.03, 0, 0.09) @ rot("X", -math.pi / 2), r1=0.012, r2=0.008, depth=0.09, segments=6)
    p.save("bell_hand")
    p = Part()
    p.add(sphere, bone, scaled(at(0, 0, 0.02), 0.8, 0.5, 1.5), radius=0.09, segments=12, rings=8)
    p.save("bell_foot")


# ---------------------------------------------------------------- book: a witch
def book():
    skin, robe, hat, band, hair = (0.55, 0.75, 0.4, 1), (0.36, 0.18, 0.48, 1), (0.1, 0.07, 0.13, 1), (0.85, 0.6, 0.15, 1), (0.85, 0.85, 0.88, 1)
    p = Part()
    p.add(cone, robe, at(0, 0, 0), r1=R + 0.1, r2=R * 0.65, depth=H, segments=24)
    p.add(torus, band, at(0, -0.1, 0), major=0.376, minor=0.025)
    p.add(cone, hat, at(0, H * 0.42, 0), r1=R * 0.78, r2=R * 0.5, depth=0.14, segments=20)  # shawl
    kit.piping(p, kit.RUBY, 0.337, 0.279, 0.059)
    jewel(p, kit.MINT, -0.1, 0.403, 0.121)
    kit.panel(p, band, (0, 0.029, -0.357), (0.343, 0.421, 0.092), -0.19)
    kit.panel(p, kit.INK, (0, 0.029, -0.406), (0.301, 0.381, 0.028), -0.19)
    jewel(p, kit.MINT, 0.028, -0.433, 0.113)
    p.save("book_body")
    p = Part()
    p.add(sphere, skin, at(0, 0, 0), radius=HR, segments=24, rings=16)
    p.add(cone, skin, at(0, -0.01, HR + 0.07) @ rot("X", -math.pi / 2 - 0.35), r1=0.05, r2=0.0, depth=0.2, segments=10)  # long nose
    p.add(sphere, (0.4, 0.55, 0.3, 1), at(0.03, 0.02, HR + 0.1), radius=0.02, segments=8, rings=6)  # a wart
    for side in (-1, 1):
        p.add(sphere, GLOW_Y, scaled(at(side * 0.09, 0.05, HR - 0.03), 1.2, 0.9, 0.6), radius=0.035, segments=10, rings=6)
        p.add(sphere, hair, scaled(at(side * 0.22, -0.08, -0.04), 0.5, 1.4, 0.8), radius=0.12, segments=12, rings=8)  # wild white hair
    p.add(sphere, DARK, scaled(at(0, -0.1, HR - 0.03), 1.6, 0.45, 0.5), radius=0.03, segments=10, rings=6)
    p.add(cone, hat, at(0, HR - 0.02, 0), r1=0.48, r2=0.46, depth=0.03, segments=28)  # brim
    p.add(cone, hat, at(0, HR + 0.24, -0.04) @ rot("X", -0.25), r1=0.25, r2=0.0, depth=0.52, segments=20)  # tall crooked crown
    p.add(cone, band, at(0, HR + 0.05, -0.01), r1=0.245, r2=0.23, depth=0.06, segments=20)
    kit.piping(p, kit.RUBY, 0.253, 0.466, 0.018)
    jewel(p, kit.MINT, 0.327, 0.245, 0.117)
    for side in (-1, 1):
        p.add(torus, band, at(side * 0.093, 0.044, 0.279) @ rot("X", math.pi / 2), major=0.08, minor=0.011, seg=18, ring=6)
    p.save("book_head")
    glove("book_hand", skin, fingers=(0.15, 0.1, 0.2, 1))
    boot("book_foot", hat, pointy=True)


def main():
    import bpy
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    os.makedirs(kit.OUT, exist_ok=True)
    for fn in (flame, frost, shadow, vine, wind, mirror, bell, book):
        fn()


if __name__ == "__main__":
    main()
