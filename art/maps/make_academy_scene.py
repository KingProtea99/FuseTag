"""Writes assets/scenes/academy.scene and art/maps/academy_visual.json: Map 1 v4, Magic Academy (compact).

    python3 -I art/maps/make_academy_scene.py        # the scene (collision, game objects, props) and the list of visible boxes
    python3 -I art/maps/check_academy_nav.py         # reachability, crevices, dead ends, empty ground, floor links
    blender -b -P art/blender/make_map_meshes.py     # the textured map meshes from that list (assets/models/environment/academy_*.glb)
    python3 -I art/ui/make_minimap.py                # one minimap picture per level

Plan: docs/IMPROVEMENTS_2026-12-09c/01_MAP.md. 96 x 80 m, +z = north, four levels: the catacombs (-4) under the garden, the ground (0:
the cloister hub, the dormitory, the watch house, the garden and gate plaza, the ruins and greenhouse, the stable yard), the north plateau
(+4: library, great hall, chapel, garden shed, the alchemy tower's foot; also the cloister gallery, the dorm balcony and the watch house
roof) and the top (+8: the library mezzanine and the alchemy tower). Stairs, short ramps and drops link them; loops (jungle gyms, L/T
walls, barrier corridors and high loops with a drop) are spread 8 to 15 m apart. No water.

Collision and looks are separate: every plain solid box is written with alpha 0 (the game draws nothing for it, view/Draw.cpp
drawScene) and goes into academy_visual.json with a top and a side material; make_map_meshes.py turns those into a few meshes with
world-space UVs (one material each), so textures tile at the same scale everywhere and boxes that share a face never fight. Stairs are a
smooth ramp for collision under stepped looks. Trees, rocks and other props are decorations with their own models
(art/blender/make_map_props.py) and an invisible trunk or block for collision.
Spawn points are spread over the map (one per zone); sim/Players.cpp moves everyone on by a few points each round.
Edit the layout here and rerun; the editor can still tweak the result, but those edits are lost on the next run.
"""
import json
import math
import os
import random

H = 3.0       # wall height
T = 0.6       # wall thickness: at least the nav cell size (0.5 m), or a wall can fall between cell centres and bots path through it
DOOR = 2.4    # plain opening
WIN = 2.0     # window / barrier opening

STONE = "FF6C7691"
STONE_DARK = "FF4C5570"
GROUND = "FF34443E"
FOREST = "FF3A3428"
SLAB = "FF3B4148"
WOOD = "FF4A3A30"
HEDGE = "FF2C4F36"
TOWER = "FF5A6377"
RAMP = "FF6A7488"
GRAVE = "FF5C6068"
TRIM = "FF5E6D80"
GLASS = "FF7FA8B8"
ROCK = "FF55585E"
HAY = "FF7A6A3A"

# color -> (top material, side material) of the textured meshes (art/textures/make_map_textures.py)
MATERIALS = {STONE: ("trim", "stone_wall"), STONE_DARK: ("stone_dark", "stone_dark"), GROUND: ("grass", "rock"), FOREST: ("dirt", "rock"),
             SLAB: ("flagstone", "stone_dark"), WOOD: ("wood", "wood"), HEDGE: ("hedge", "hedge"), TOWER: ("flagstone", "stone_wall"),
             RAMP: ("flagstone", "stone_wall"), GRAVE: ("stone_dark", "stone_dark"), TRIM: ("trim", "trim"), GLASS: ("glass", "glass"),
             ROCK: ("rock", "rock"), HAY: ("hay", "hay")}

_n = math.sqrt(0.5 ** 2 + 0.6 ** 2 + 0.45 ** 2)
MOON = (0.5 / _n, 0.6 / _n, -0.45 / _n)  # toward the moon: the same direction as `sun` in ENV
ents = []
WALLS = []   # (axis, fixed, lo, hi, y0, height) of every full wall segment: plinth and cornice looks follow them
MODELS = {}  # entity name -> model path under assets/ (a solid's model is split off as a decoration; the box stays the collision)
VIS = []     # extra looks: ("box", top, side, centre, size, rotation) or ("quad", material, x0, x1, z0, z1, y)
GAPS = []    # (x, z, y) of every door, window and barrier opening: props keep clear of them


def add(name, kind, pos, scale, color, flags=0, rot=(0, 0, 0, 1), fields=()):
    ents.append((name, kind, pos, scale, color, flags, rot, fields))


def box(name, x0, x1, y0, y1, z0, z1, color=STONE, flags=0):
    add(name, "solid", ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), color, flags)


def look(top, side, x0, x1, y0, y1, z0, z1):
    """A visible box with no collision."""
    VIS.append(("box", top, side, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), (0, 0, 0, 1)))


def ramp(name, axis, a0, a1, y0, y1, c0, c1, floor, color=RAMP):
    """Solid ramp rising from y0 at axis=a0 to y1 at axis=a1 (axis 'x' or 'z'), spanning c0..c1 on the other axis.
    Thick enough that its underside reaches the floor below even at the high end, so nothing is hollow under it. The tilted box pokes
    past a1 under the upper floor; a landing block fills that wedge so no sloped underside hangs into the room below a gallery."""
    run, rise = abs(a1 - a0), y1 - y0
    length = math.hypot(run, rise)
    ang = math.atan2(rise, run)
    thick = (max(y0, y1) - floor) * math.cos(ang) + 0.5
    am, ym, cm = (a0 + a1) / 2, (y0 + y1) / 2, (c0 + c1) / 2
    sgn = 1 if a1 > a0 else -1
    nx_a, ny = -math.sin(ang) * sgn, math.cos(ang)  # surface normal in the (axis, y) plane
    am -= nx_a * thick / 2
    ym -= ny * thick / 2
    half = ang / 2
    if axis == "x":  # rotate about z: +x end up when sgn > 0
        q = (0.0, 0.0, math.sin(half) * sgn, math.cos(half))
        add(name, "solid", (am, ym, cm), (length, thick, c1 - c0), color, 0, q)
    else:            # rotate about x: +z end up needs a negative angle
        q = (-math.sin(half) * sgn, 0.0, 0.0, math.cos(half))
        add(name, "solid", (cm, ym, am), (c1 - c0, thick, length), color, 0, q)
    # the wedge past the high end: an upright block from the floor to the top, as deep as the tilted box reaches
    hi_a, top = (a1, y1) if y1 >= y0 else (a0, y0)
    away = sgn if y1 >= y0 else -sgn
    reach = abs(thick * math.sin(ang)) + 0.05
    lo_b, hi_b = sorted((hi_a, hi_a + away * reach))
    if reach > 0.1:
        if axis == "x":
            box(name + " landing", lo_b, hi_b, floor, top, c0, c1, color)
        else:
            box(name + " landing", c0, c1, floor, top, lo_b, hi_b, color)


def wall(name, axis, fixed, a0, a1, gaps=(), y0=0.0, height=H, color=STONE):
    """Wall along axis ('x' or 'z') at fixed coordinate, from a0 to a1, with openings.
    gaps: (centre, kind[, width]) with kind 'door', 'window' or 'barrier'."""
    cuts = []
    for g in gaps:
        c, kind = g[0], g[1]
        w = g[2] if len(g) > 2 else (DOOR if kind == "door" else WIN)
        cuts.append((c - w / 2, c + w / 2, kind, c, w))
        GAPS.append((c, fixed, y0) if axis == "x" else (fixed, c, y0))
    cuts.sort()
    pos, n = a0, 0
    top_mat, side_mat = MATERIALS[color]
    for lo, hi, kind, c, w in cuts + [(a1, a1, None, 0, 0)]:
        if lo - pos > 0.01:
            n += 1
            if height >= 2.5:
                WALLS.append((axis, fixed, pos, lo, y0, height))
            if axis == "x":
                box("%s %d" % (name, n), pos, lo, y0, y0 + height, fixed - T / 2, fixed + T / 2, color)
            else:
                box("%s %d" % (name, n), fixed - T / 2, fixed + T / 2, y0, y0 + height, pos, lo, color)
        if kind and height >= 2.5:  # a lintel closes the opening above the passage (looks, no collision)
            top = {"door": 2.55, "window": 2.15, "barrier": 2.45}[kind]
            lh = y0 + height - top
            if axis == "x":
                look("trim", "trim", c - w / 2 - 0.01, c + w / 2 + 0.01, y0 + top, y0 + height, fixed - T / 2, fixed + T / 2)
            else:
                look("trim", "trim", fixed - T / 2, fixed + T / 2, y0 + top, y0 + height, c - w / 2 - 0.01, c + w / 2 + 0.01)
        if kind == "window":
            sc = (w, 1.0, T) if axis == "x" else (T, 1.0, w)
            p = (c, y0 + 0.5, fixed) if axis == "x" else (fixed, y0 + 0.5, c)
            add("%s window" % name, "VaultWindow", p, sc, "FF8C6A48")
        elif kind == "barrier":
            sc = (w, 2.2, T) if axis == "x" else (T, 2.2, w)
            p = (c, y0 + 1.1, fixed) if axis == "x" else (fixed, y0 + 1.1, c)
            add("%s barrier" % name, "Barrier", p, sc, "FFA06CF0")
        pos = max(pos, hi)


def room(name, x0, x1, z0, z1, n=(), s=(), e=(), w=(), y0=0.0, height=H, color=STONE):
    wall(name + " N", "x", z1, x0 - T / 2, x1 + T / 2, n, y0, height, color)
    wall(name + " S", "x", z0, x0 - T / 2, x1 + T / 2, s, y0, height, color)
    wall(name + " E", "z", x1, z0 + T / 2, z1 - T / 2, e, y0, height, color)
    wall(name + " W", "z", x0, z0 + T / 2, z1 - T / 2, w, y0, height, color)


def cauldron(name, x, z, y=0.0):
    box(name, x - 0.6, x + 0.6, y, y + 1.0, z - 0.6, z + 0.6, "FFFFFFFF")
    MODELS[name] = "models/props/cauldron.glb"  # unit-sized (Forma), stretched to the 1.2 x 1 x 1.2 box
    add(name + " spot", "Cauldron", (x, y + 0.5, z), (1, 1, 1), "FFB070FF")


def cabinet(name, x, z, door, y=0.0):
    sc = (0.8, 2.0, 1.0) if door in ("East", "West") else (1.0, 2.0, 0.8)
    add(name, "Cabinet", (x, y + 1.0, z), sc, "FF6B4A35", 0, fields=("door " + door,))


def statue(name, kind, x, z, y=0.0):
    """A StatueSpot object at its feet: the game makes it a movable capsule body (docs/IMPROVEMENTS_2026-12-09.md 5.5) and draws the
    look's model, size and color from tables/statues.table: the same rows an escaped survivor picks from."""
    add(name, "StatueSpot", (x, y, z), (1, 1, 1), "FFA8A8AC", 0, fields=("look " + kind,))


def light(name, x, y, z, color="#FFB45A", intensity=6, rng=8):
    add(name, "point_light", (x, y, z), (1, 1, 1), "FFFFB45A", 0, fields=("color " + color, "intensity %g" % intensity, "range %g" % rng))



# ================================================================ v4 layout (docs/IMPROVEMENTS_2026-12-09c/01_MAP.md)
# 96 x 80 m, x -48..48, z -40..40 (+z = north). Four levels only: CRYPT -4 (catacombs), 0 (the ground), UP +4 (the north plateau, the
# cloister gallery, the dorm balcony, the watch house roof), TOP +8 (the library mezzanine, the alchemy tower). Every zone has at least two
# ways to the next level and one of them is a stair; every drop has a stair back up within 15 m.
BOTTOM = -5.0
CRYPT = -4.0
UP = 4.0
TOP = 8.0
FLOORS = (BOTTOM, CRYPT, -0.4, 0.0, UP - 0.4, UP, TOP - 0.4, TOP)
MAP_X, MAP_Z = 48.0, 40.0


def solid(name, x0, x1, z0, z1, top, color=GROUND, bottom=BOTTOM, flags=0):
    box(name, x0, x1, bottom, top, z0, z1, color, flags)


def stair(name, axis, a0, a1, y0, y1, c0, c1, floor, color=RAMP):
    """A stair: a ramp for collision (smooth for the mover and the nav bake) under stepped looks of STEP_RISE each."""
    ramp(name, axis, a0, a1, y0, y1, c0, c1, floor, "00" + color[2:])
    for e_i in range(len(ents) - 1, -1, -1):  # the wedge past the top stays a visible block (it can stand in the open)
        if ents[e_i][0] == name + " landing":
            ents[e_i] = ents[e_i][:4] + (color,) + ents[e_i][5:]
    top_mat, side_mat = MATERIALS[color]
    n = max(1, int(round(abs(y1 - y0) / 0.25)))
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        lo_a, hi_a = a0 + (a1 - a0) * t0, a0 + (a1 - a0) * t1
        y = y0 + (y1 - y0) * (t0 + t1) / 2  # the tread at the ramp's height in the middle of the step
        s0, s1 = sorted((lo_a, hi_a))
        if axis == "x":
            look(top_mat, side_mat, s0, s1, floor, y, c0, c1)
        else:
            look(top_mat, side_mat, c0, c1, floor, y, s0, s1)


HERBS = []  # (name, herb, x, y, z) for the glow lights


def source(name, herb_id, x, y, z, stock=2, respawn=60):
    add(name, "HerbSource", (x, y, z), (1, 1, 1), "FF7FB35E", 0, fields=("herb " + herb_id, "stock %d" % stock, "respawn %d" % respawn))
    HERBS.append((name, herb_id, x, y, z))


HERB_GLOW = {"moonpetal": "#C8D8FF", "embermoss": "#FF7A3C", "frostroot": "#7FE0FF", "starcap": "#F5E07A", "mandrake": "#9BD46A",
             "wispbloom": "#C89BFF"}

# ---------------------------------------------------------------- terrain blocks (top heights; all reach BOTTOM)
CX0, CX1, CZ0, CZ1 = -14.0, 14.0, -34.0, -16.0  # the catacombs, under the garden
solid("Ground S", -MAP_X, MAP_X, -MAP_Z, CZ0, 0.0)
solid("Ground W", -MAP_X, CX0, CZ0, CZ1, 0.0)
solid("Ground E", CX1, MAP_X, CZ0, CZ1, 0.0)
solid("Ground C", -MAP_X, MAP_X, CZ1, 16, 0.0)
solid("Plateau", -MAP_X, MAP_X, 16, MAP_Z, UP, GROUND)
# Plateau links (its south edge is a 4 m drop anywhere): two stairs beside the cloister, the cloister gallery bridge, the dorm balcony
# (an inside stair) and two short ramps at the outer edges. No point of the edge is more than about 12 m from one of them.
stair("Plateau stair W", "z", 8.5, 16, 0.0, UP, -17.7, CX0 - T / 2, 0.0)  # flush with the cloister's west wall
stair("Plateau stair E", "z", 8.5, 16, 0.0, UP, CX1 + T / 2, 17.7, 0.0)
ramp("Plateau ramp W", "z", 4, 16, 0.0, UP, -MAP_X + 0.1, -44.3, 0.0)
ramp("Plateau ramp E", "z", 5, 16, 0.0, UP, 44.3, MAP_X - 0.1, 0.0)

# The outer boundary: tall invisible collision (nobody climbs out), with a castle wall of a sensible height as its look
BOUNDARY = "00" + STONE_DARK[2:]
for nm, a in (("Boundary N", ("x", MAP_Z + 0.2)), ("Boundary S", ("x", -MAP_Z - 0.2)), ("Boundary E", ("z", MAP_X + 0.2)),
              ("Boundary W", ("z", -MAP_X - 0.2))):
    wall(nm, a[0], a[1], -MAP_X - 0.6 if a[0] == "x" else -MAP_Z - 0.6, MAP_X + 0.6 if a[0] == "x" else MAP_Z + 0.6, (), BOTTOM, 15.0, STONE_DARK)
    for e_i in range(len(ents) - 1, -1, -1):
        if ents[e_i][0].startswith(nm):
            ents[e_i] = ents[e_i][:4] + (BOUNDARY,) + ents[e_i][5:]
WALLS[:] = [w_ for w_ in WALLS if w_[4] != BOTTOM]  # no plinth or cornice on the outer walls
for x0, x1, z0, z1, top in ((-MAP_X - 0.5, MAP_X + 0.5, MAP_Z - 0.1, MAP_Z + 0.5, UP + 5), (-MAP_X - 0.5, MAP_X + 0.5, -MAP_Z - 0.5, -MAP_Z + 0.1, 5),
                            (MAP_X - 0.1, MAP_X + 0.5, 16, MAP_Z + 0.5, UP + 5), (MAP_X - 0.1, MAP_X + 0.5, -MAP_Z - 0.5, 16, 5),
                            (-MAP_X - 0.5, -MAP_X + 0.1, 16, MAP_Z + 0.5, UP + 5), (-MAP_X - 0.5, -MAP_X + 0.1, -MAP_Z - 0.5, 16, 5)):
    look("stone_dark", "stone_dark", x0, x1, BOTTOM, top, z0, z1)
    along_x = x1 - x0 > z1 - z0
    a0, a1 = (x0, x1) if along_x else (z0, z1)
    a = a0 + 0.8
    while a + 1.4 < a1:  # merlons on the wall top
        if along_x:
            look("trim", "stone_dark", a, a + 1.4, top, top + 0.9, z0, z1)
        else:
            look("trim", "stone_dark", x0, x1, top, top + 0.9, a, a + 1.4)
        a += 3.0

# ---------------------------------------------------------------- catacombs (-4) under the garden: two stairs and a collapsed floor
solid("Catacomb floor", CX0, CX1, CZ0, CZ1, CRYPT, SLAB)
# Ceiling slab at ground level (the garden lawn on top) with three holes: the west stair (x -14..-6.5, z -34..-31), the east stair
# (x 6.5..14, z -19..-16) and the collapsed floor in the middle of the garden (x -1.5..1.5, z -27..-24, a 4 m drop)
for i, (x0, x1, z0, z1) in enumerate(((-6.5, CX1, CZ0, -31), (CX0, CX1, -31, -27), (CX0, -1.5, -27, -24), (1.5, CX1, -27, -24),
                                      (CX0, CX1, -24, -19), (CX0, 6.5, -19, CZ1))):
    box("Catacomb slab %d" % (i + 1), x0, x1, -0.4, 0.0, z0, z1, GROUND)
room("Catacombs", CX0, CX1, CZ0, CZ1, y0=CRYPT, height=-CRYPT - 0.4, color=STONE_DARK)
stair("Catacomb stair W", "x", CX0, -6.5, 0.0, CRYPT, CZ0 + T / 2, -31, CRYPT, STONE_DARK)  # flush with the south wall
stair("Catacomb stair E", "x", CX1, 6.5, 0.0, CRYPT, -19, CZ1 - T / 2, CRYPT, STONE_DARK)   # flush with the north wall
# rails round the stair holes at ground level (open only toward the stair's top)
wall("Stair rail W N", "x", -31, CX0, -6.5 + T / 2, (), 0.0, 1.0, STONE_DARK)
wall("Stair rail W E", "z", -6.5, CZ0, -31 - T / 2, (), 0.0, 1.0, STONE_DARK)
wall("Stair rail E S", "x", -19, 6.5 - T / 2, CX1, (), 0.0, 1.0, STONE_DARK)
wall("Stair rail E W", "z", 6.5, -19 + T / 2, CZ1, (), 0.0, 1.0, STONE_DARK)
wall("Stair rail W S", "x", CZ0, CX0, -6.5 + T / 2, (), 0.0, 1.0, STONE_DARK)
wall("Stair rail E N", "x", CZ1, 6.5 - T / 2, CX1, (), 0.0, 1.0, STONE_DARK)
for x0, x1, z0, z1 in ((-1.9, 1.9, -27.4, -27), (-1.9, 1.9, -24, -23.6), (-1.9, -1.5, -27, -24), (1.5, 1.9, -27, -24)):
    look("stone_dark", "stone_dark", x0, x1, -0.4, 0.12, z0, z1)  # broken rim of the collapse (looks only: walk in and fall)
# Inside: a nave between two walls with windows and a barrier, crypt cells at the ends
wall("Catacomb nave N", "x", -21.5, -10, 10, ((-6, "window"), (0, "door"), (6, "barrier")), CRYPT, 3.2, STONE_DARK)
wall("Catacomb nave S", "x", -28.5, -10, 10, ((-6, "barrier"), (0, "door"), (6, "window")), CRYPT, 3.2, STONE_DARK)
for i, (x0, x1, z) in enumerate(((-9, -8, -25), (8, 9, -25))):  # nave pillars to circle
    box("Catacomb pillar %d" % (i + 1), x0, x1, CRYPT, -0.4, z - 0.5, z + 0.5, STONE_DARK)
cauldron("Cauldron catacombs", 5, -25, CRYPT)
source("Frostroot ice store", "frostroot", -11, CRYPT, -18.5)
source("Wispbloom catacomb", "wispbloom", 10, CRYPT, -32)
for i, (x, z, door) in enumerate(((CX0 + 0.7, -24, "East"), (CX1 - 0.7, -26, "West"), (-3, CZ0 + 0.7, "North"))):
    cabinet("Cabinet catacomb %d" % (i + 1), x, z, door, CRYPT)
for i, (x, z) in enumerate(((2, -32), (-4, -18.5))):
    box("Sarcophagus %d" % (i + 1), x - 1.1, x + 1.1, CRYPT, CRYPT + 0.9, z - 0.5, z + 0.5, GRAVE)
light("Catacomb cauldron candle", 5, CRYPT + 1.6, -25, intensity=4, rng=6)
light("Catacomb nave lamp", -4, CRYPT + 2.2, -25, color="#9FB8FF", intensity=3, rng=9)
light("Collapse moonlight", 0, CRYPT + 3.0, -25.5, color="#9FB8FF", intensity=2, rng=6)

# ---------------------------------------------------------------- cloister courtyard (0) and its +4 gallery (the hub)
GH = UP - 0.4  # the gallery's underside: the outer walls stand up to it
wall("Cloister outer S", "x", -12, CX0 - T / 2, CX1 + T / 2, ((0, "door", 4), (-8, "door"), (8, "barrier")), 0.0, GH)
wall("Cloister outer N", "x", 12, CX0 - T / 2, CX1 + T / 2, ((-8, "door"), (8, "door")), 0.0, GH)
wall("Cloister outer E", "z", CX1, -12 + T / 2, 12 - T / 2, ((0, "door", 4), (-7, "window")), 0.0, GH)
wall("Cloister outer W", "z", CX0, -12 + T / 2, 12 - T / 2, ((0, "door", 4), (-7, "barrier")), 0.0, GH)
for i, (x0, x1, z0, z1) in enumerate(((CX0, CX1, 9, 12), (CX0, CX1, -12, -9), (CX0, -11, -9, 9), (11, CX1, -9, 9))):
    box("Gallery %d" % (i + 1), x0, x1, GH, UP, z0, z1, STONE)  # its inner edge is open: a 4 m drop into the courtyard
box("Gallery bridge", -2, 2, GH, UP, 12, 16, STONE)              # to the plateau over the lane north of the cloister
stair("Gallery stair W", "z", -6, 2, 0.0, UP, -11, -8, 0.0)     # along the west gallery: step off sideways at the top
stair("Gallery stair E", "z", 6, -2, 0.0, UP, 8, 11, 0.0)
for i, (x, z) in enumerate(((-12.5, 10.5), (12.5, 10.5), (-12.5, -10.5), (12.5, -10.5))):  # corner pillars under the gallery
    box("Gallery pillar %d" % (i + 1), x - 0.4, x + 0.4, 0.0, GH, z - 0.4, z + 0.4, STONE)
for side, f in (("N", 4.5), ("S", -4.5)):  # two inner walls with windows: a jungle gym in the middle of the hub
    wall("Cloister inner " + side, "x", f, -6, 6, ((0, "window"),), 0.0, 2.6)
for i, (x, z, kind) in enumerate(((-12.5, -7, "armor"), (12.5, 7, "armor"), (0, 0, "angel"))):
    statue("Cloister statue %d" % (i + 1), kind, x, z)
cabinet("Cabinet cloister", CX1 - 0.7, 6, "West")
for i, (x0, x1, z0, z1) in enumerate(((-5, -2, -7.5, -6.8), (2, 5, 6.8, 7.5))):  # stone benches: low cover
    box("Courtyard bench %d" % (i + 1), x0, x1, 0.0, 0.5, z0, z1, TRIM)
light("Cloister lamp", 0, 2.4, 0, color="#9FB8FF", intensity=3, rng=10)

# ---------------------------------------------------------------- dormitory (west, 0): rooms on a corridor; inside stair to the +4 balcony
DX0, DX1, DZ0, DZ1 = -44.0, -20.0, -12.0, 8.0
DH = 3.4
box("Dorm balcony", DX0 - T / 2, DX1, BOTTOM, UP, DZ1, 16, STONE)  # joins the plateau: its south face is the dorm's north wall
wall("Dorm S", "x", DZ0, DX0 - T / 2, DX1 + T / 2, ((-36, "door"), (-27, "window")), 0.0, DH)
wall("Dorm N", "x", DZ1, DX0 - T / 2, DX1 + T / 2, (), 0.0, DH)
wall("Dorm W", "z", DX0, DZ0 + T / 2, DZ1 - T / 2, ((-4, "window"),), 0.0, DH)
wall("Dorm E", "z", DX1, DZ0 + T / 2, DZ1 - T / 2, ((-2, "door", 3.0), (4, "barrier")), 0.0, DH)
wall("Dorm corridor N", "x", 0, DX0 + T / 2, DX1 - T / 2, ((-40.5, "door"), (-33.5, "door"), (-27, "door"), (-21.85, "door", 2.2)), 0.0, DH)
wall("Dorm corridor S", "x", -4, DX0 + T / 2, DX1 - T / 2, ((-40.5, "door"), (-33.5, "door"), (-25, "barrier")), 0.0, DH)
for i, x in enumerate((-37, -30, -23.7)):
    wall("Dorm room N %d" % (i + 1), "z", x, 0 + T / 2, DZ1 - T / 2, (), 0.0, DH)
for i, x in enumerate((-37, -30)):
    wall("Dorm room S %d" % (i + 1), "z", x, DZ0 + T / 2, -4 - T / 2, (), 0.0, DH)
for i, (x, z) in enumerate(((-37, 12), (-27, 13))):  # planters to vault and a statue: the balcony is not open ground
    add("Balcony planter %d" % (i + 1), "VaultWindow", (x, UP + 0.45, z), (4.0, 0.9, 1.4), "FF2E5A3C")
statue("Balcony statue", "bust", -32, 10, UP)
stair("Dorm stair", "z", 0 + T / 2, DZ1, 0.0, UP, -23.4, DX1 - T / 2, 0.0)  # in its own room, up over the north wall to the balcony
for i, (x, z, door) in enumerate(((DX0 + 0.7, 5, "East"), (-36.3, 5, "East"), (DX0 + 0.7, -10, "East"), (DX1 - 0.7, -10, "West"))):
    cabinet("Cabinet dorm %d" % (i + 1), x, z, door)
for i, (x, z) in enumerate(((-40.5, 5.5), (-33.5, 5.5), (-27, 5.5), (-40.5, -9), (-33.5, -9))):
    box("Bed %d" % (i + 1), x - 1.4, x + 1.4, 0, 0.6, z - 0.9, z + 0.9, WOOD)
box("Fireplace", -24, -21, 0, 1.2, DZ0 + T / 2, DZ0 + 1.0, STONE_DARK)
source("Embermoss dorm fireplace", "embermoss", -22.5, 0, -10.2)
cauldron("Cauldron dorm", -26, -7.5)
light("Dorm fireplace", -22.5, 1.4, -10.2, intensity=6, rng=8)
light("Dorm corridor lamp", -32, 2.6, -2, intensity=3, rng=10)
light("Dorm cauldron candle", -26, 1.6, -7.5)

# ---------------------------------------------------------------- watch house (south west, 0 -> +4): the high loop
WX0, WX1, WZ0, WZ1 = -40.0, -28.0, -32.0, -22.0
room("Watch house", WX0, WX1, WZ0, WZ1, s=((-34, "door"),), e=((-28.5, "door"),), w=((-27, "window"),), y0=0.0, height=UP - 0.4, color=STONE)
stair("Watch house stair", "x", -37, -29, 0.0, UP, -25, WZ1 - T / 2, 0.0, WOOD)  # along the north wall, up through the roof hole
for i, (x0, x1, z0, z1) in enumerate(((WX0, WX1, WZ0, -25), (WX0, -37, -25, WZ1), (-29, WX1, -25, WZ1))):
    box("Watch house roof %d" % (i + 1), x0, x1, UP - 0.4, UP, z0, z1, WOOD)
wall("Watch roof S", "x", WZ0, WX0 - T / 2, WX1 + T / 2, ((-34, "door", 3.0),), UP, 1.0, STONE)  # a gap to jump down
wall("Watch roof W", "z", WX0, WZ0 + T / 2, WZ1 - T / 2, ((-27, "door", 3.0),), UP, 1.0, STONE)  # north and east edges are open
box("Watch house table", -36, -33, 0.0, 0.8, -30, -28.5, WOOD)
cabinet("Cabinet watch house", WX0 + 0.7, -30, "East")
source("Moonpetal watch roof", "moonpetal", -37, UP, -29.5, stock=3, respawn=45)
light("Watch house lamp", -33, 2.4, -28, intensity=4, rng=8)
light("Watch roof lantern", -37, UP + 1.6, -29.5, color="#BFD0FF", intensity=3, rng=8)

# ---------------------------------------------------------------- garden (0, over the catacombs) and the gate plaza
wall("Hedge gate W", "x", -20.5, -12, -4, ((-8, "window"),), 0.0, 1.2, HEDGE)
wall("Hedge gate E", "x", -30, 3, 12, ((7.5, "window"),), 0.0, 1.2, HEDGE)
wall("Hedge stem", "z", -6, -30 + T / 2, -23, ((-26.5, "window"),), 0.0, 1.2, HEDGE)
source("Mandrake garden", "mandrake", -10, 0, -26)
for i, (x, z, kind) in enumerate(((-12, -28.5, "stone"), (11, -23, "bust"))):
    statue("Garden statue %d" % (i + 1), kind, x, z)
for i, x in enumerate((-12, 12)):
    box("Gate pillar %d" % (i + 1), x - 1, x + 1, 0, 4.5, -MAP_Z + 0.1, -MAP_Z + 1.6, STONE_DARK)
for i, (x, z, kind) in enumerate(((-9, -36.5, "angel"), (9, -36.5, "angel"))):
    statue("Plaza statue %d" % (i + 1), kind, x, z)
for i, (x, z) in enumerate(((-4, -37.5), (4, -37.5))):  # stalls: a counter (collision) under a cloth roof (looks)
    box("Stall counter %d" % (i + 1), x - 1.6, x + 1.6, 0.0, 1.1, z - 0.6, z + 0.6, WOOD)
    for px in (x - 1.5, x + 1.5):
        box("Stall post %d%s" % (i + 1, "ab"[px > x]), px - 0.1, px + 0.1, 0.0, 2.6, z + 0.9, z + 1.1, WOOD)
    look("roof", "wood", x - 1.9, x + 1.9, 2.6, 2.75, z - 1.0, z + 1.4)
light("Plaza lamp W", -9, 3, -38, intensity=5, rng=12)
light("Plaza lamp E", 9, 3, -38, intensity=5, rng=12)
light("Garden lamp", -9, 1.6, -26, color="#9FB8FF", intensity=3, rng=8)

# ---------------------------------------------------------------- old ruins and the greenhouse (south east, 0): jungle gyms
wall("Ruin L N", "x", -22, 18, 26, ((22, "window"),), 0.0, 2.6, STONE_DARK)
wall("Ruin L W", "z", 18, -32, -22 - T / 2, ((-27, "barrier"),), 0.0, 2.6, STONE_DARK)
wall("Ruin T", "x", -36, 24, 44, ((29, "window"), (40, "barrier")), 0.0, 2.6, STONE_DARK)
wall("Ruin T stem", "z", 34, -36 + T / 2, -33.5, (), 0.0, 2.6, STONE_DARK)
box("Ruin rubble", 22, 24.5, 0.0, 0.9, -31, -29, STONE_DARK)
source("Embermoss ruin hearth", "embermoss", 21, 0, -25)
room("Greenhouse", 30, 44, -31, -21, n=((34, "door"), (41, "window")), s=((37, "door", 3.0),), w=((-26, "window"),), e=((-26, "barrier"),),
     y0=0.0, height=3.0, color=GLASS)
for i, (x, z) in enumerate(((34, -24.5), (40, -27.5))):
    add("Planter %d" % (i + 1), "VaultWindow", (x, 0.45, z), (4.0, 0.9, 1.4), "FF2E5A3C")
source("Starcap greenhouse", "starcap", 32, 0, -29.5)
cabinet("Cabinet greenhouse", 43.3, -29, "West")
light("Ruin hearth", 21, 1.2, -25, intensity=5, rng=8)
light("Greenhouse lamp", 37, 2.4, -26, color="#9FB8FF", intensity=4, rng=10)

# ---------------------------------------------------------------- stable yard (east, 0): stable with stalls, a fenced paddock
room("Stable", 24, 38, 2, 10, s=((27, "door"), (35, "door")), w=((6, "window"),), e=((6, "door"),), n=((31, "window"),),
     y0=0.0, height=3.4, color=WOOD)
for i, x in enumerate((29, 33)):
    wall("Stall %d" % (i + 1), "z", x, 6.5, 10 - T / 2, (), 0.0, 2.0, WOOD)
box("Hay pile", 34, 37, 0.0, 1.1, 8, 9.6, HAY)
cabinet("Cabinet stable", 37.3, 4, "West")
for nm, axis, f, a0, a1, gaps in (("Paddock N", "x", -2, 22, 44, ((26, "door"), (38, "window"))),
                                  ("Paddock S", "x", -14, 22, 44, ((27, "window"), (40, "door"))),
                                  ("Paddock W", "z", 22, -14, -2, ((-8, "window"),)),
                                  ("Paddock E", "z", 44, -14, -2, ((-6, "window"), (-11, "door")))):
    wall(nm, axis, f, a0 - (T / 2 if axis == "x" else -T / 2), a1 + (T / 2 if axis == "x" else -T / 2), gaps, 0.0, 1.2, WOOD)
box("Tack shed", 31, 35, 0.0, 3.0, -10, -6, WOOD)
for i, (x, z, along) in enumerate(((26, -5, "x"), (40, -9, "z"))):
    w_, d_ = (2.4, 1.2) if along == "x" else (1.2, 2.4)
    box("Hay bale %d" % (i + 1), x - w_ / 2, x + w_ / 2, 0.0, 1.2, z - d_ / 2, z + d_ / 2, HAY)
cauldron("Cauldron stable yard", 41, 3)
light("Stable lantern", 31, 2.6, 5, intensity=5, rng=9)
light("Stable cauldron candle", 41, 1.6, 3)

# ---------------------------------------------------------------- library (+4, mezzanine +8 with an open edge to drop from)
LX0, LX1, LZ0, LZ1 = -45.0, -22.0, 20.0, 37.0
room("Library", LX0, LX1, LZ0, LZ1, s=((-40, "door"), (-31, "door", 3.6), (-25, "window")), e=((25, "door"), (33, "barrier")),
     w=((29, "window"),), n=((-34, "window"),), y0=UP, height=6.0)
box("Library mezzanine", LX0 + T / 2, -36, TOP - 0.4, TOP, 22, 35, WOOD)
stair("Mezzanine stair", "z", 22, 30, UP, TOP, -36, -33, UP, WOOD)  # beside its east edge; the rest of that edge is a drop
for i, (x, z) in enumerate(((-44.4, 22), (-36.5, 22), (-44.4, 34.5), (-36.5, 34.5))):
    box("Mezzanine post %d" % (i + 1), x, x + 0.5, UP, TOP - 0.4, z, z + 0.5, WOOD)
for i, (x0, x1, z, y) in enumerate(((-31, -24, 24.5, UP), (-30, -25, 29, UP), (-31, -26, 34, UP), (-43, -38, 26.5, TOP), (-43, -39, 31.5, TOP))):
    box("Shelf %d" % (i + 1), x0, x1, y, y + 2.0, z - 0.4, z + 0.4, WOOD)
source("Starcap mezzanine", "starcap", -40, TOP, 33.5)
cabinet("Cabinet library", LX0 + 0.7, 25, "East", UP)
light("Library candles", -28, UP + 2.4, 30, intensity=5, rng=11)
light("Mezzanine candles", -41, TOP + 1.8, 29, intensity=4, rng=9)

# ---------------------------------------------------------------- great hall (+4): the gallery bridge leads to its south door
room("Great hall", -12, 12, 20, 32, s=((-7, "door"), (0, "door", 4), (7, "barrier")), n=((-6, "window"), (6, "door")),
     e=((26, "window"),), w=((26, "door"),), y0=UP, height=4.0)
for i, (x0, x1, z) in enumerate(((-10, -3, 22.5), (3, 10, 22.5), (-10, -3, 29.5), (3, 10, 29.5))):
    box("Hall table %d" % (i + 1), x0, x1, UP, UP + 0.8, z - 0.6, z + 0.6, WOOD)
for i, x in enumerate((-6, 6)):
    box("Hall pillar %d" % (i + 1), x - 0.5, x + 0.5, UP, UP + 4.0, 25.5, 26.5, STONE)
cauldron("Cauldron great hall", 0, 26, UP)
cabinet("Cabinet hall", -11.3, 30, "East", UP)
light("Great hall candle", 0, UP + 1.6, 26)
light("Great hall chandelier", 0, UP + 3.2, 23, intensity=4, rng=10)

# ---------------------------------------------------------------- north yard (+4): standing stones, the garden shed, the chapel
for i, (x, z) in enumerate(((-8, 35.5), (-3, 37.5), (3, 35))):
    box("Standing stone %d" % (i + 1), x - 0.6, x + 0.6, UP, UP + 2.6, z - 0.6, z + 0.6, ROCK)
source("Frostroot standing stones", "frostroot", 0, UP, 37.5)
room("Garden shed", 15, 21, 21, 26, s=((18, "door"),), w=((23.5, "window"),), e=((23.5, "window"),), y0=UP, height=2.8, color=WOOD)
source("Mandrake shed", "mandrake", 18, UP, 28)
room("Chapel", 14, 24, 30, 37.5, s=((19, "door", 3),), w=((33.5, "window"),), e=((33.5, "barrier"),), y0=UP, height=5.0)
for i, z in enumerate((32.5,)):
    box("Pew W %d" % (i + 1), 15.2, 18, UP, UP + 0.7, z - 0.4, z + 0.4, WOOD)
    box("Pew E %d" % (i + 1), 20, 22.8, UP, UP + 0.7, z - 0.4, z + 0.4, WOOD)
wall("Altar rail", "x", 35, 14.3, 23.7, ((19, "window"),), UP, 1.0, WOOD)
source("Wispbloom chapel", "wispbloom", 16, UP, 36.4)
cabinet("Cabinet chapel", 23.3, 31.5, "West", UP)
light("Chapel altar", 19, UP + 2.0, 36.4, color="#FFD08A", intensity=5, rng=10)
light("North yard lamp", 0, UP + 2.4, 36, color="#9FB8FF", intensity=3, rng=9)

# ---------------------------------------------------------------- alchemy tower (+4 -> +8 by two ramps round it; its top edges are drops)
TX0, TX1, TZ0, TZ1 = 28.0, 36.0, 26.0, 37.0
box("Alchemy tower", TX0, TX1, BOTTOM, TOP, TZ0, TZ1, TOWER)
ramp("Tower ramp S", "x", TX0, TX1, UP, UP + 2.0, TZ0 - 3, TZ0, UP)
box("Tower landing SE", TX1, TX1 + 3, BOTTOM, UP + 2.0, TZ0 - 3, TZ0, RAMP)
ramp("Tower ramp E", "z", TZ0, 34, UP + 2.0, TOP, TX1, TX1 + 3, UP)
box("Tower landing NE", TX1, TX1 + 3, BOTTOM, TOP, 34, TZ1, RAMP)
source("Moonpetal tower top", "moonpetal", 31, TOP, 32)
light("Tower brazier", 31, TOP + 1.4, 33.5, color="#BFD0FF", intensity=5, rng=10)

for name, herb_id, x, y, z in HERBS:
    light("Herb glow " + name, x, y + 1.0, z, color=HERB_GLOW[herb_id], intensity=3, rng=5)

# ---------------------------------------------------------------- spawns: spread over the map (sim/Players.cpp turns them each round)
SPAWNS = ((0, 0.0, -36), (-46, 0.0, -14), (-22, 0.0, -30), (46, 0.0, -32), (46, 0.0, -6), (-31, UP, 18), (8, UP, 37), (44, UP, 28))
for i, (x, y, z) in enumerate(SPAWNS):
    add("Spawn %d" % (i + 1), "spawn", (x, y + 0.9, z), (1, 1, 1), "FFFFFFFF")
add("Match area", "MatchArea", (0, 3, 0), (2 * MAP_X + 4, 20, 2 * MAP_Z + 4), "FF4080FF")


# ---------------------------------------------------------------- props: trees, bushes and rocks (a model each, a box for collision)
def ground_y(x, z):
    """The walkable height of the open ground at (x, z) (props only stand outside buildings)."""
    if z > 16 or (DX0 <= x <= DX1 and DZ1 <= z <= 16):
        return UP
    return 0.0


PROPS = []  # (kind, x, z, size, yaw)
rnd = random.Random(11)
TREE_SPOTS = (
    # plateau
    (-47, 24), (-47, 34), (-19, 22), (-19, 36), (-15, 30), (8, 37.5), (-12, 38), (26, 38.5), (40, 38), (46, 38), (46, 31), (41, 21),
    (24, 19), (46, 19), (-46.5, 18),
    # ground
    (-46, -38), (-46, -25), (-26, -38), (-18, -14), (18, -14), (18, 0), (20, 13), (46, -38), (46, -18), (46, 10), (20, -38), (-26, 13),
    (-46, 1), (-18, -36), (28, -18),
)
for i, (x, z) in enumerate(TREE_SPOTS):
    kind = "tree_pine" if z > 16 or rnd.random() < 0.3 else "tree_oak"
    s = rnd.uniform(0.85, 1.2)
    PROPS.append((kind, x, z, s, rnd.uniform(0, 360)))
ROCK_SPOTS = ((-47, -31), (46, -23), (31, 39), (-26, 39), (47, 25), (-17, -38), (24, -14.5), (-46, 10))
for x, z in ROCK_SPOTS:
    PROPS.append(("rock_a" if rnd.random() < 0.5 else "rock_b", x, z, rnd.uniform(0.8, 1.4), rnd.uniform(0, 360)))
BUSH_SPOTS = ((-16, -14), (16, -14.5), (20, -17), (-20, -17), (-6, 18), (6, 18), (-24, 18), (-17, 4), (17, -4), (-45, -20), (45, 14))
for x, z in BUSH_SPOTS:
    PROPS.append(("bush", x, z, rnd.uniform(0.8, 1.3), rnd.uniform(0, 360)))

# prop sizes (unit models stretched to this box) and the collision block (None: no collision)
PROP_LOOK = {"tree_oak": ((5.0, 7.0, 5.0), (0.8, 3.0, 0.8)), "tree_pine": ((4.0, 8.5, 4.0), (0.8, 3.0, 0.8)),
             "rock_a": ((2.4, 1.6, 2.0), (2.0, 1.5, 1.6)), "rock_b": ((1.8, 2.4, 1.8), (1.4, 2.3, 1.4)),
             "bush": ((2.0, 1.3, 2.0), None)}


def inside_box(pos, scale, rot, p, grow):
    """Whether point p is inside the (possibly turned) box, grown by `grow` across x and z of the box's own frame."""
    qx, qy, qz, qw = rot
    d = (p[0] - pos[0], p[1] - pos[1], p[2] - pos[2])
    # rotate d by the inverse quaternion
    ix, iy, iz = -qx, -qy, -qz
    tx = 2 * (iy * d[2] - iz * d[1])
    ty = 2 * (iz * d[0] - ix * d[2])
    tz = 2 * (ix * d[1] - iy * d[0])
    lx = d[0] + qw * tx + (iy * tz - iz * ty)
    ly = d[1] + qw * ty + (iz * tx - ix * tz)
    lz = d[2] + qw * tz + (ix * ty - iy * tx)
    return abs(lx) <= scale[0] / 2 + grow and abs(ly) <= scale[1] / 2 and abs(lz) <= scale[2] / 2 + grow


def blocked(x, z, y, reach):
    """Whether a prop at (x, z) standing at y would block an opening, a game object, a spawn or a solid at that level."""
    for gx, gz, gy in GAPS:
        if abs(gy - y) < 2.5 and math.hypot(gx - x, gz - z) < reach + 2.2:
            return True
    for name, kind, pos, scale, color, flags, rot, fields in ents:
        if kind in ("HerbSource", "Cauldron", "Cabinet", "StatueSpot", "spawn", "VaultWindow", "Barrier"):
            if abs(pos[1] - y) < 3 and math.hypot(pos[0] - x, pos[2] - z) < reach + 2.0:
                return True
        elif kind == "solid":  # anything in the space from knee to head height around the prop (the floor it stands on is below that)
            if any(inside_box(pos, scale, rot, (x, y + h, z), reach + 0.8) for h in (0.6, 1.4, 2.4)):
                return True
    return False


placed = 0
for kind, x, z, s, yaw in PROPS:
    y = ground_y(x, z)
    size, hit = PROP_LOOK[kind]
    reach = (hit[0] if hit else size[0] * 0.4) * s / 2
    if blocked(x, z, y, reach):
        print("prop skipped (in the way):", kind, x, z)
        continue
    placed += 1
    name = "%s %d" % (kind.replace("_", " ").title(), placed)
    sink = 0.15 if kind.startswith("tree") else 0.25  # roots and the bottom of a rock sit a little in the ground (and on slopes)
    sx, sy, sz = size[0] * s, size[1] * s, size[2] * s
    q = (0.0, math.sin(math.radians(yaw) / 2), 0.0, math.cos(math.radians(yaw) / 2))
    add(name, "decoration", (x, y - sink + sy / 2, z), (sx, sy, sz), "FFFFFFFF", 0, q)
    MODELS[name] = "models/props/%s.glb" % kind
    if hit:
        hx, hy, hz = hit[0] * s, hit[1] * s, hit[2] * s
        box(name + " block", x - hx / 2, x + hx / 2, y - 0.5, y - sink + hy, z - hz / 2, z + hz / 2, "FFFFFFFF")
        ents[-1] = ents[-1][:4] + ("00FFFFFF",) + ents[-1][5:]  # collision only: the model is the look

# ---------------------------------------------------------------- floor looks: zone patches and paths (thin quads over the ground)
def patch(material, x0, x1, z0, z1, y, lift=0.02):
    VIS.append(("quad", material, x0, x1, z0, z1, y + lift))


patch("flagstone", -14, 14, -MAP_Z, CZ0, 0.0)        # gate plaza
patch("flagstone", -11, 11, -9, 9, 0.0, 0.025)      # courtyard
patch("flagstone", CX0, CX1, -12, 12, 0.0)          # cloister walk
patch("wood", DX0, DX1, DZ0, DZ1, 0.0)              # dorm
patch("wood", WX0, WX1, WZ0, WZ1, 0.0)              # watch house
patch("flagstone", -12, 12, 20, 32, UP)             # great hall
patch("wood", LX0, LX1, LZ0, LZ1, UP)               # library
patch("flagstone", 14, 24, 30, 37.5, UP)            # chapel
patch("flagstone", 30, 44, -31, -21, 0.0, 0.03)     # greenhouse
patch("wood", 24, 38, 2, 10, 0.0)                   # stable
patch("dirt", 22, 44, -14, -2, 0.0)                 # paddock
patch("dirt", 16, MAP_X, -MAP_Z, -33, 0.0)          # ruins
patch("wood", 15, 21, 21, 26, UP)                   # shed
patch("flagstone", -10, 10, 33, MAP_Z, UP)          # north yard
# paths: cobbles between the zones (never over the collapsed floor)
for x0, x1, z0, z1, y in ((-20, CX0, -1.5, 1.5, 0.0), (CX1, 24, -1.5, 1.5, 0.0), (-2, 2, 12, 16, 0.0), (-2, 2, 16, 20, UP),
                          (-22, -12, 25, 27, UP), (12, 15, 23, 25, UP), (-1.5, 1.5, CZ0, -30, 0.0), (-1.5, 1.5, -21, -16, 0.0),
                          (-1.5, 1.5, -16, -12, 0.0), (-28, -20, -15, -13, 0.0), (24, 40, -16, -14.5, 0.0)):
    patch("cobble", x0, x1, z0, z1, y, 0.03)

# wall trims: a plinth at the foot and a cornice on top of every full wall segment
for i, (axis, fixed, a0, a1, y0, height) in enumerate(WALLS):
    mid, length = (a0 + a1) / 2, a1 - a0 + 0.06
    for top, hh, grow in ((y0 + 0.34, 0.36, 0.08), (y0 + height + 0.08, 0.2, 0.14)):
        lo, hi = top - hh, top
        w2 = (T + grow) / 2
        if axis == "x":
            look("trim", "trim", a0 - 0.03, a1 + 0.03, lo, hi, fixed - w2, fixed + w2)
        else:
            look("trim", "trim", fixed - w2, fixed + w2, lo, hi, a0 - 0.03, a1 + 0.03)

add("Moon", "decoration", (MOON[0] * 300, MOON[1] * 300, MOON[2] * 300), (22, 22, 22), "FF8C8C8C", 0)  # smaller, half as bright (04_CAMERA_FX.md 3)
MODELS["Moon"] = "models/props/moon.glb"
add("Stars", "decoration", (0, -30, 0), (620, 620, 620), "FFFFFFFF", 0)
MODELS["Stars"] = "models/props/stars.glb"

ENV = """# MealKit scene (generated by art/maps/make_academy_scene.py; edit that file and rerun)
@format scene 4

sun 0.5 0.6 -0.45
sunColor 0.195 0.338 0.553
sky 0.012 0.025 0.09
groundColor 0.04 0.04 0.05
fog 0.02 0.04 0.095 0.0035
hdri textures/night_sky.hdr
hdriIntensity 0.7
hdriRotation 0
post toneMapping false
post punchy false
post exposure 0
post lut lut/moonlight.cube
post bloomIntensity 0.3
post bloomThreshold 1
post bloomTint 1 1 1
post vignette 0.25
post grain 0.05
"""

PREFIX_MODELS = (("Shelf ", "shelf"), ("Hall table", "table"), ("Bed ", "table"), ("Grave ", "grave"), ("Sarcophagus", "grave"),
                 ("Telescope", "telescope"), ("Gatehouse table", "table"), ("Crypt tomb", "grave"))
MESH_GROUPS = ("academy_a", "academy_b", "academy_c", "academy_d")  # quadrants: x < 0 / >= 0, z < 0 / >= 0 (make_map_meshes.py)


def fmt(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def main():
    for ent in ents:
        for prefix, model in PREFIX_MODELS:
            if ent[0].startswith(prefix) and not ent[0].startswith("Grave fence"):  # fences are plain walls, not stretched graves
                MODELS.setdefault(ent[0], "models/props/%s.glb" % model)
    # every plain solid becomes collision only (alpha 0) and a visible box in the mesh list
    out_ents = []
    for name, kind, pos, scale, color, flags, rot, fields in ents:
        if kind in ("solid", "decoration") and name not in MODELS:
            if color[:2] != "00":
                top, side = MATERIALS.get(color, ("trim", "stone_wall"))
                VIS.append(("box", top, side, pos, scale, rot))
            if kind == "decoration":
                continue
            color = "00" + color[2:]
        elif kind == "solid" and name in MODELS:
            # A model on a solid would be its collision mesh, which the nav bake's rays and the character capsule disagree on
            # (bots walked into graves and fences): the model becomes a look and the box stays the collision, as for props
            out_ents.append((name, "decoration", pos, scale, color, flags, rot, ()))
            name, color = name + " block", "00" + color[2:]
        out_ents.append((name, kind, pos, scale, color, flags, rot, fields))
    used = {}
    for v in VIS:
        cx, cz = (v[3][0], v[3][2]) if v[0] == "box" else ((v[2] + v[3]) / 2, (v[4] + v[5]) / 2)
        group = MESH_GROUPS[(1 if cx >= 0 else 0) + (2 if cz >= 0 else 0)]
        for mat in (v[1:3] if v[0] == "box" else (v[1],)):
            used.setdefault((group, mat), True)
    for group, mat in sorted(used):
        name = "Map mesh %s %s" % (group[-1], mat)
        out_ents.append((name, "decoration", (0, 0, 0), (1, 1, 1), "FFFFFFFF", 0, (0, 0, 0, 1), ()))
        MODELS[name] = "models/environment/%s_%s.glb" % (group, mat)
    materials = sorted({m for _, m in used})
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "academy_visual.json"), "w", encoding="utf-8") as f:
        json.dump({"floors": FLOORS, "groups": MESH_GROUPS, "items": VIS}, f)
    out = [ENV]
    for i, (name, kind, pos, scale, color, flags, rot, fields) in enumerate(out_ents):
        lines = ["entity", "id %d" % (i + 1), "name " + name, "kind " + kind, "position " + " ".join(fmt(v) for v in pos),
                 "rotation " + " ".join(fmt(v) for v in rot), "scale " + " ".join(fmt(v) for v in scale),
                 "color " + ("FFFFFFFF" if name in MODELS else color), "flags %d" % flags] + \
                (["model " + MODELS[name]] if name in MODELS else []) + ["field " + f for f in fields] + ["end", ""]
        out.append("\n".join(lines))
    path = os.path.join(here, "..", "..", "assets", "scenes", "academy.scene")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    kinds = {}
    for e in out_ents:
        kinds[e[1]] = kinds.get(e[1], 0) + 1
    print("%s: %d entities, %d visible items, %d props, %d materials" % (os.path.normpath(path), len(out_ents), len(VIS), placed, len(materials)))
    print("  " + ", ".join("%s %d" % kv for kv in sorted(kinds.items())))


if __name__ == "__main__":
    main()
