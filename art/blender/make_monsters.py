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
    p.add(torus, ember, at(0, H * 0.42, 0) @ rot("X", math.pi / 2), major=R * 0.72, minor=0.05)  # glowing collar
    p.save("flame_body")
    p = Part()
    p.add(sphere, orange, scaled(at(0, 0, 0), 1.18, 0.92, 1.12), radius=HR + 0.02, segments=24, rings=14)
    for k in range(8):  # ridges
        a = 2 * math.pi * k / 8
        p.add(sphere, (0.9, 0.42, 0.06, 1), scaled(at(math.sin(a) * 0.17, 0, math.cos(a) * 0.17), 0.45, 0.78, 0.45), radius=HR, segments=12,
              rings=10)
    p.add(cone, stem, at(0.02, HR + 0.02, -0.02) @ rot("Y", 0.3), r1=0.05, r2=0.035, depth=0.14, segments=8)
    for side in (-1, 1):  # triangle eyes, glowing
        p.add(cone, GLOW_Y, at(side * 0.1, 0.06, HR + 0.07) @ rot("X", math.pi / 2), r1=0.06, r2=0.06, depth=0.04, segments=3)
    p.add(cone, GLOW_Y, scaled(at(0, -0.09, HR + 0.06) @ rot("X", math.pi / 2), 2.6, 1.0, 0.7), r1=0.05, r2=0.05, depth=0.04, segments=3)
    p.save("flame_head")
    glove("flame_hand", cloak, fingers=(0.95, 0.5, 0.1, 1))
    boot("flame_foot", cloak, pointy=True)


# ---------------------------------------------------------------- frost: a yeti
def frost():
    fur, face, horn, pad = (0.95, 0.97, 1.0, 1), (0.55, 0.72, 0.9, 1), (0.85, 0.82, 0.72, 1), (0.45, 0.6, 0.8, 1)
    p = Part()
    p.add(capsule, fur, scaled(at(0, 0, 0), 1.12, 1.0, 1.05), radius=R, height=H)
    for i, y in enumerate((-0.32, -0.12, 0.08, 0.28)):
        ring_of(p, fur, 12, R * 1.08, y, 0.07, tilt=0.6 + 0.1 * i)  # shaggy tufts pointing down
    p.add(sphere, face, scaled(at(0, 0.0, R * 0.9), 0.8, 1.1, 0.35), radius=0.2, segments=14, rings=10)  # bare chest
    p.save("frost_body")
    p = Part()
    p.add(sphere, fur, at(0, 0, 0), radius=HR + 0.03, segments=24, rings=14)
    ring_of(p, fur, 10, HR * 0.95, 0.1, 0.06, tilt=0.9)
    p.add(sphere, face, scaled(at(0, -0.02, HR - 0.06), 1.15, 1.0, 0.5), radius=0.17, segments=16, rings=10)
    for side in (-1, 1):
        p.add(sphere, GLOW_B, at(side * 0.07, 0.03, HR + 0.02), radius=0.03, segments=10, rings=6)
        p.add(cone, horn, at(side * 0.2, HR * 0.6, -0.02) @ rot("Y", side * 0.5) @ rot("X", -0.3), r1=0.05, r2=0.0, depth=0.2, segments=10)
        p.add(cone, WHITE, at(side * 0.04, -0.12, HR - 0.02) @ rot("X", math.pi), r1=0.018, r2=0.0, depth=0.05, segments=6)  # tusks
    p.add(sphere, DARK, scaled(at(0, -0.08, HR - 0.02), 1.8, 0.5, 0.5), radius=0.035, segments=10, rings=6)
    p.save("frost_head")
    paw("frost_hand", fur, pad=pad, size=1.3)
    paw("frost_foot", fur, pad=pad, size=1.25)


# ---------------------------------------------------------------- shadow: a werewolf
def shadow():
    fur, belly, shirt, nose = (0.42, 0.33, 0.27, 1), (0.66, 0.56, 0.45, 1), (0.36, 0.25, 0.5, 1), (0.08, 0.06, 0.06, 1)
    p = Part()
    p.add(capsule, fur, scaled(at(0, 0, 0), 1.1, 1.0, 1.0), radius=R, height=H)
    p.add(cone, shirt, at(0, -0.14, 0), r1=R * 1.13, r2=R * 1.13, depth=0.42, segments=9)  # a torn shirt
    for k in range(9):
        a = 2 * math.pi * (k + 0.5) / 9
        p.add(cone, shirt, at(math.sin(a) * R * 1.1, -0.38, math.cos(a) * R * 1.1) @ rot("X", math.pi), r1=0.06, r2=0.0, depth=0.1,
              segments=4)
    p.add(sphere, belly, scaled(at(0, 0.22, R * 0.82), 0.8, 0.7, 0.35), radius=0.2, segments=14, rings=10)  # chest fur
    ring_of(p, fur, 10, R * 1.02, 0.36, 0.06, tilt=0.4)
    p.save("shadow_body")
    p = Part()
    p.add(sphere, fur, scaled(at(0, 0, -0.02), 1.0, 0.95, 1.0), radius=HR + 0.02, segments=24, rings=14)
    p.add(sphere, belly, scaled(at(0, -0.06, HR + 0.03), 0.7, 0.55, 1.0), radius=0.13, segments=14, rings=10)  # snout
    p.add(sphere, nose, at(0, -0.02, HR + 0.15), radius=0.04, segments=10, rings=6)
    for side in (-1, 1):
        p.add(cone, fur, at(side * 0.15, HR + 0.04, -0.04) @ rot("Y", side * 0.3), r1=0.08, r2=0.0, depth=0.2, segments=4)  # ears
        p.add(sphere, GLOW_Y, scaled(at(side * 0.09, 0.07, HR - 0.02), 1.3, 0.8, 0.6), radius=0.035, segments=10, rings=6)
        p.add(cone, WHITE, at(side * 0.05, -0.13, HR + 0.08) @ rot("X", math.pi), r1=0.016, r2=0.0, depth=0.05, segments=6)  # fangs
    p.save("shadow_head")
    paw("shadow_hand", fur, pad=nose, size=1.15)
    paw("shadow_foot", fur, pad=nose, size=1.2)


# ---------------------------------------------------------------- vine: a mummy
def vine():
    wrap, dark_wrap = (0.9, 0.86, 0.74, 1), (0.74, 0.68, 0.55, 1)
    p = Part()
    p.add(capsule, dark_wrap, at(0, 0, 0), radius=R - 0.01, height=H)
    for i in range(9):  # bandage strips round and round, a little tilted each
        y = -H * 0.42 + i * H * 0.105
        rr = R * (0.8 if abs(y) > H * 0.35 else 1.0)
        p.add(torus, wrap if i % 2 == 0 else dark_wrap, at(0, y, 0) @ rot("X", math.pi / 2) @ rot("Y", 0.12 * (1 if i % 2 else -1)),
              major=rr, minor=0.035)
    p.add(cone, wrap, at(0.16, -H * 0.5 - 0.1, -0.1) @ rot("X", 0.3), r1=0.035, r2=0.02, depth=0.25, segments=6)  # a loose end trailing
    p.save("vine_body")
    p = Part()
    p.add(sphere, dark_wrap, at(0, 0, 0), radius=HR, segments=24, rings=14)
    for i in range(6):
        y = -HR * 0.75 + i * HR * 0.3
        rr = math.sqrt(max(HR * HR - y * y, 0.01)) + 0.01
        p.add(torus, wrap, at(0, y, 0) @ rot("X", math.pi / 2) @ rot("Y", 0.2 * (1 if i % 2 else -1)), major=rr, minor=0.028)
    p.add(sphere, BLACK, scaled(at(-0.09, 0.04, HR - 0.02), 1.4, 0.6, 0.5), radius=0.05, segments=10, rings=6)  # an eye slit
    p.add(sphere, GLOW_Y, at(0.09, 0.04, HR + 0.0), radius=0.035, segments=10, rings=6)  # one glowing eye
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
    sheet, shade = (0.96, 0.97, 1.0, 1), (0.78, 0.82, 0.9, 1)
    p = Part()
    p.add(cone, sheet, at(0, 0, 0), r1=R + 0.12, r2=R * 0.85, depth=H, segments=24)
    for k in range(8):  # a wavy hem
        a = 2 * math.pi * k / 8
        p.add(sphere, shade, scaled(at(math.sin(a) * (R + 0.08), -H * 0.5, math.cos(a) * (R + 0.08)), 1.0, 0.8, 1.0), radius=0.1,
              segments=10, rings=6)
    p.save("wind_body")
    p = Part()
    p.add(sphere, sheet, scaled(at(0, 0.02, 0), 1.12, 1.15, 1.12), radius=HR, segments=24, rings=14)
    for side in (-1, 1):
        p.add(sphere, BLACK, scaled(at(side * 0.1, 0.03, HR + 0.0), 0.8, 1.4, 0.4), radius=0.06, segments=12, rings=8)
    p.add(sphere, BLACK, scaled(at(0, -0.1, HR + 0.0), 1.0, 1.3, 0.4), radius=0.045, segments=12, rings=8)  # "ooo"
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
    p.add(sphere, vest, scaled(at(0, 0.1, R * 0.86), 0.55, 1.2, 0.3), radius=0.2, segments=14, rings=10)  # shirt front
    p.add(sphere, lining, at(0, 0.32, R * 0.92), radius=0.04, segments=10, rings=6)  # a red brooch
    # the high collar: two red-lined wings rising behind the head
    for side in (-1, 1):
        m = at(side * 0.2, H * 0.5 + 0.02, -0.08) @ rot("Z", side * -0.45) @ rot("X", -0.25)
        p.add(bmesh_cube, cape, scaled(m, 0.26, 0.38, 0.03))
        p.add(bmesh_cube, lining, scaled(m @ Matrix.Translation((0, 0.018, 0)), 0.22, 0.34, 0.012))
    p.add(cone, cape, at(0, -0.05, -0.04), r1=R + 0.1, r2=R + 0.02, depth=H * 0.85, segments=24)  # the cape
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
        p.add(torus, bone, at(0, y, 0) @ rot("X", math.pi / 2), major=R * (0.8 - i * 0.06), minor=0.028, seg=20, ring=6)
    p.add(sphere, bone, scaled(at(0, -H * 0.36, 0), 1.0, 0.45, 0.8), radius=R * 0.85, segments=16, rings=8)  # hips
    p.add(cone, bone, at(0, 0.38, 0), r1=R * 0.85, r2=R * 0.85, depth=0.05, segments=16)  # collarbones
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
    p.add(torus, band, at(0, -0.1, 0) @ rot("X", math.pi / 2), major=R * 0.85, minor=0.025)
    p.add(cone, hat, at(0, H * 0.42, 0), r1=R * 0.78, r2=R * 0.5, depth=0.14, segments=20)  # shawl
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
