"""Writes assets/scenes/academy.scene: the graybox of Map 1, Magic Academy at Night (python3 -I art/maps/make_academy_scene.py).

Plan and rules: art/maps/academy_draft.html. 64 x 64 m, +z = north. Boxes only (no models yet): rooms around a cloister
ring, a central tower whose roof (+6 m) is reached by three solid ramps, and a basement storeroom (-3 m) under a slab
with two stairwells. Ramps are thick rotated boxes whose bottoms reach the floor below, so nothing is hollow under them.
Edit the layout here and rerun; the editor can still tweak the result, but those edits are lost on the next run.
"""
import math
import os

H = 3.0       # wall height
T = 0.6       # wall thickness: at least the nav cell size (0.5 m), or a wall can fall between cell centres and bots path through it
DOOR = 2.4    # plain opening
WIN = 2.0     # window / barrier opening
ROOF = 6.0    # tower roof height
BASE = -3.0   # basement floor height

STONE = "FF4A5266"
STONE_DARK = "FF3A4152"
GROUND = "FF34443E"
SLAB = "FF3B4148"
WOOD = "FF4A3A30"
HEDGE = "FF2C4F36"
TOWER = "FF5A6377"
RAMP = "FF6A7488"
GRAVE = "FF5C6068"
STATUE_COLORS = {"stone": ("FFA8A8AC", (0.9, 2.0, 0.9)), "armor": ("FF8C929C", (0.8, 1.9, 0.6)),
                 "bust": ("FFC8C0B0", (0.7, 1.4, 0.7)), "angel": ("FFE0DCD2", (0.8, 2.1, 0.8))}

ents = []


def add(name, kind, pos, scale, color, flags=0, rot=(0, 0, 0, 1), fields=()):
    ents.append((name, kind, pos, scale, color, flags, rot, fields))


def box(name, x0, x1, y0, y1, z0, z1, color=STONE, flags=0):
    add(name, "solid", ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), color, flags)


def ramp(name, axis, a0, a1, y0, y1, c0, c1, floor, color=RAMP):
    """Solid ramp rising from y0 at axis=a0 to y1 at axis=a1 (axis 'x' or 'z'), spanning c0..c1 on the other axis.
    Thick enough that its underside reaches the floor below even at the high end, so nothing is hollow under it."""
    run, rise = abs(a1 - a0), y1 - y0
    length = math.hypot(run, rise)
    ang = math.atan2(rise, run)
    thick = (y1 - floor) * math.cos(ang) + 0.5
    # top surface centre, then move down along the normal by half the thickness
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


def wall(name, axis, fixed, a0, a1, gaps=(), y0=0.0, height=H, color=STONE):
    """Wall along axis ('x' or 'z') at fixed coordinate, from a0 to a1, with openings.
    gaps: (centre, kind[, width]) with kind 'door', 'window' or 'barrier'."""
    cuts = []
    for g in gaps:
        c, kind = g[0], g[1]
        w = g[2] if len(g) > 2 else (DOOR if kind == "door" else WIN)
        cuts.append((c - w / 2, c + w / 2, kind, c, w))
    cuts.sort()
    pos, n = a0, 0
    for lo, hi, kind, c, w in cuts + [(a1, a1, None, 0, 0)]:
        if lo - pos > 0.01:
            n += 1
            if axis == "x":
                box("%s %d" % (name, n), pos, lo, y0, y0 + height, fixed - T / 2, fixed + T / 2, color)
            else:
                box("%s %d" % (name, n), fixed - T / 2, fixed + T / 2, y0, y0 + height, pos, lo, color)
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


def herb(name, herb_id, x, y, z):
    add(name, "HerbSource", (x, y, z), (1, 1, 1), "FF7FB35E", 0, fields=("herb " + herb_id, "stock 3", "respawn 45"))


def cauldron(name, x, z, y=0.0):
    box(name, x - 0.6, x + 0.6, y, y + 1.0, z - 0.6, z + 0.6, "FF2A2F38")
    add(name + " spot", "Cauldron", (x, y + 0.5, z), (1, 1, 1), "FFB070FF")


def cabinet(name, x, z, door, y=0.0):
    sc = (0.8, 2.0, 1.0) if door in ("East", "West") else (1.0, 2.0, 0.8)
    add(name, "Cabinet", (x, y + 1.0, z), sc, "FF6B4A35", 0, fields=("door " + door,))


def statue(name, look, x, z, y=0.0):
    color, (sx, sy, sz) = STATUE_COLORS[look]
    box(name, x - sx / 2, x + sx / 2, y, y + sy, z - sz / 2, z + sz / 2, color)


def light(name, x, y, z, color="#FFB45A", intensity=6, rng=8):
    add(name, "point_light", (x, y, z), (1, 1, 1), "FFFFB45A", 0, fields=("color " + color, "intensity %g" % intensity, "range %g" % rng))


# ---------------------------------------------------------------- ground, boundary, basement slab
box("Ground N", -32, 32, -1, 0, 10, 32, GROUND, 1)
box("Ground S", -32, 32, -1, 0, -32, -10, GROUND, 1)
box("Ground E", -18, 32, -1, 0, -10, 10, GROUND, 1)
box("Ground W", -32, -30, -1, 0, -10, 10, GROUND, 1)
for nm, a in (("Boundary N", ("x", 32.2)), ("Boundary S", ("x", -32.2)), ("Boundary E", ("z", 32.2)), ("Boundary W", ("z", -32.2))):
    wall(nm, a[0], a[1], -32.6, 32.6, (), 0.0, 4.0, STONE_DARK)

# Basement storeroom: x -30..-18, z -10..10, floor -3; slab on top with two stairwells whose tops are at z 0
box("Storeroom floor", -30, -18, BASE - 1, BASE, -10, 10, SLAB, 1)
box("Storeroom slab C", -28, -20, -0.3, 0, -10, 10, SLAB)
box("Storeroom slab W", -30, -28, -0.3, 0, 0, 10, SLAB)  # stairwell W: z -10..0
box("Storeroom slab E", -20, -18, -0.3, 0, -10, 0, SLAB)  # stairwell E: z 0..10
room("Storeroom", -30, -18, -10, 10, y0=BASE, height=-BASE - 0.3, color=STONE_DARK)
# Stairs rise from the basement floor to ground level; their tops meet the west hall (E) and the west strip (W)
ramp("Storeroom stair E", "z", 10, 0, BASE, 0.0, -20, -18, BASE)
ramp("Storeroom stair W", "z", -10, 0, BASE, 0.0, -30, -28, BASE)
box("Barrels 1", -27, -25.6, BASE, BASE + 1.2, 4, 5.4, WOOD)
box("Barrels 2", -23, -21.4, BASE, BASE + 1.2, -7, -5.6, WOOD)
box("Crates 1", -25, -22, BASE, BASE + 1.6, 1, 2.5, WOOD)
box("Crates 2", -27, -24.5, BASE, BASE + 1.6, -1.5, -0.5, WOOD)
herb("Frostroot source", "frostroot", -26, BASE, -4)
cabinet("Cabinet storeroom", -29.4, -7.5, "East", BASE)
light("Storeroom torch", -24, BASE + 2.2, 0, intensity=5, rng=9)

# ---------------------------------------------------------------- cloister ring and its four connectors
wall("Cloister outer N", "x", 14, -14.2, 14.2, ((0, "door", 4), (-11, "door"), (11, "door")))
wall("Cloister outer S", "x", -14, -14.2, 14.2, ((0, "door", 4), (-11, "door"), (11, "door")))
wall("Cloister outer E", "z", 14, -13.8, 13.8, ((0, "door", 4),))
wall("Cloister outer W", "z", -14, -13.8, 13.8, ((0, "door", 4),))
for side, ax, f in (("N", "x", 10), ("S", "x", -10), ("E", "z", 10), ("W", "z", -10)):
    wall("Cloister inner " + side, ax, f, -10.2 if ax == "x" else -9.8, 10.2 if ax == "x" else 9.8,
         ((0, "window"), (-6, "door"), (6, "door")))
wall("Hall N W", "z", -2, 14.2, 18)
wall("Hall N E", "z", 2, 14.2, 18)
wall("Hall E N", "x", 2, 14.2, 18)
wall("Hall E S", "x", -2, 14.2, 18)
wall("Hall W N", "x", 2, -18, -14.2)
wall("Hall W S", "x", -2, -18, -14.2)
add("Hall N barrier", "Barrier", (0, 1.1, 16), (3.6, 2.2, T), "FFA06CF0")
add("Hall E barrier", "Barrier", (16, 1.1, 0), (T, 2.2, 3.6), "FFA06CF0")
add("Hall W barrier", "Barrier", (-16, 1.1, 0), (T, 2.2, 3.6), "FFA06CF0")
add("Hall S barrier", "Barrier", (0, 1.1, -15), (3.6, 2.2, T), "FFA06CF0")
for i, (x, z, look) in enumerate(((-12, 7, "armor"), (12, 7, "armor"), (-12, -7, "stone"), (12, -7, "stone"))):
    statue("Cloister statue %d" % (i + 1), look, x, z)

# ---------------------------------------------------------------- courtyard and tower (roof +6, ramps on S, E, N sides)
box("Tower", -4, 4, 0, ROOF, -4, 4, TOWER)
ramp("Tower ramp S", "x", -4, 4, 0.0, ROOF / 3, -6.5, -4, 0.0)
box("Tower landing SE", 4, 6.5, 0, ROOF / 3, -6.5, -4, RAMP)
ramp("Tower ramp E", "z", -4, 4, ROOF / 3, ROOF * 2 / 3, 4, 6.5, 0.0)
box("Tower landing NE", 4, 6.5, 0, ROOF * 2 / 3, 4, 6.5, RAMP)
ramp("Tower ramp N", "x", 4, -4, ROOF * 2 / 3, ROOF, 4, 6.5, 0.0)
box("Tower landing NW", -6.5, -4, 0, ROOF, 4, 6.5, RAMP)
# West balcony at roof height: joins the last landing to the roof along a whole side (a ramp touching the roof only at
# its top end left the bots a gap of about one nav cell, so they never reached the moonpetal)
box("Tower balcony W", -6.5, -4, 0, ROOF, -4, 4, RAMP)
herb("Moonpetal source", "moonpetal", 0, ROOF, 0)
box("Telescope", 1.5, 2.5, ROOF, ROOF + 1.4, 1.5, 2.5, "FF8C929C")
for i, (x, z, look) in enumerate(((-8.3, -8.3, "angel"), (8.3, -8.3, "angel"), (-8.3, 8.3, "stone"), (8.3, 8.3, "bust"),
                                  (-8.3, 0, "bust"), (8.3, 0, "stone"))):
    statue("Courtyard statue %d" % (i + 1), look, x, z)

# ---------------------------------------------------------------- great hall (NW): cauldron 1
room("Great hall", -30, -14, 14, 30, s=((-22, "door"), (-16, "barrier")), e=((22, "window"), (17, "door")), w=((22, "door"),))
for i, (x0, x1, z) in enumerate(((-28, -24.5, 18), (-19.5, -16, 18), (-28, -24.5, 26), (-19.5, -16, 26))):
    box("Hall table %d" % (i + 1), x0, x1, 0, 0.8, z - 0.6, z + 0.6, WOOD)
cauldron("Cauldron 1", -22, 22)
cabinet("Cabinet hall", -29.4, 16, "East")
statue("Hall statue 1", "armor", -28, 29)
statue("Hall statue 2", "armor", -16, 29)
light("Cauldron 1 candle", -22, 1.6, 22)

# ---------------------------------------------------------------- library (N): wispbloom, shelf maze
room("Library", -10, 10, 18, 30, s=((0, "door", 3.6), (-7.5, "door"), (7.5, "door")), e=((24, "door"),), w=((26, "window"),))
for i, (x0, x1, z) in enumerate(((-8, -2, 27), (2, 8, 27), (-8, -4, 23.4), (-2, 2, 23.4), (4, 8, 23.4), (-7, 7, 20.6))):
    box("Shelf %d" % (i + 1), x0, x1, 0, 2.2, z - 0.4, z + 0.4, WOOD)
herb("Wispbloom source", "wispbloom", 0, 0, 28.6)
cabinet("Cabinet library W", -9.4, 29, "East")
cabinet("Cabinet library E", 9.4, 29, "West")
light("Library candles", 0, 2.2, 25, intensity=5, rng=10)

# ---------------------------------------------------------------- alchemy lab (NE): embermoss
room("Alchemy", 14, 30, 14, 30, s=((17, "door"), (25, "door")), w=((22, "window"), (27, "door")))
box("Lab table 1", 17.5, 21.5, 0, 0.9, 19, 20.5, WOOD)
box("Lab table 2", 26, 27.5, 0, 0.9, 17.5, 21.5, WOOD)
box("Lab table 3", 17.5, 19, 0, 0.9, 24, 28, WOOD)
herb("Embermoss source", "embermoss", 24, 0, 24)
cabinet("Cabinet alchemy", 29.4, 28.5, "West")
light("Alchemy brazier", 24, 1.6, 24, intensity=7, rng=9)

# ---------------------------------------------------------------- greenhouse (E): starcap, planters are vaultable
room("Greenhouse", 18, 30, -10, 10, n=((24, "door"),), s=((24, "door"),), w=((0, "door", 3.6), (6, "window")))
for i, (x, z) in enumerate(((20.8, 4.5), (24.8, 4.5), (20.8, -4.5), (24.8, -4.5))):
    add("Planter %d" % (i + 1), "VaultWindow", (x, 0.45, z), (1.6, 0.9, 5), "FF2E5A3C")
herb("Starcap source", "starcap", 27.5, 0, 0)
cabinet("Cabinet greenhouse", 29.4, -8, "West")
light("Greenhouse lamp", 24, 2.2, 0, color="#9FB8FF", intensity=4, rng=10)

# ---------------------------------------------------------------- chapel (SE): cauldron 2
room("Chapel", 14, 30, -30, -14, n=((16.5, "barrier"), (26, "door")), w=((-22, "window"), (-27, "door")))
for i, (x0, x1, z) in enumerate(((16.5, 20, -18), (24, 27.5, -18), (16.5, 20, -26), (24, 27.5, -26))):
    box("Pew %d" % (i + 1), x0, x1, 0, 0.7, z - 0.4, z + 0.4, WOOD)
box("Altar", 28, 29.5, 0, 1.1, -23.5, -20.5, "FF6E6A66")
cauldron("Cauldron 2", 22, -22)
cabinet("Cabinet chapel", 29.4, -28.5, "West")
statue("Chapel statue 1", "angel", 16, -29)
statue("Chapel statue 2", "angel", 28, -15.5)
statue("Chapel statue 3", "stone", 16, -15.5)
light("Cauldron 2 candle", 22, 1.6, -22)

# ---------------------------------------------------------------- fountain garden (S): mandrake, open with hedges
wall("Garden edge W", "x", -16, -12, -2.4, ((-8.5, "window"),), 0.0, 1.2, HEDGE)
wall("Garden edge E", "x", -16, 2.4, 12, (), 0.0, 1.2, HEDGE)
box("Hedge N W", -10, -4, 0, 1.2, -19, -18, HEDGE)
box("Hedge N E", 4, 10, 0, 1.2, -19, -18, HEDGE)
box("Hedge S", -10, 10, 0, 1.2, -28, -27, HEDGE)
box("Hedge W", -11, -10, 0, 1.2, -26, -21, HEDGE)
box("Hedge E", 10, 11, 0, 1.2, -26, -21, HEDGE)
box("Fountain W", -3, -2.4, 0, 0.7, -26, -21.6, "FF5E6D80")
box("Fountain E", 2.4, 3, 0, 0.7, -26, -21.6, "FF5E6D80")
box("Fountain S", -3, 3, 0, 0.7, -26.6, -26, "FF5E6D80")
herb("Mandrake source", "mandrake", 0, 0, -24)
for i, (x, z, look) in enumerate(((-7, -21, "stone"), (7, -21, "bust"), (-7, -25, "angel"), (7, -25, "stone"))):
    statue("Garden statue %d" % (i + 1), look, x, z)
light("Fountain glow", 0, 1.2, -23.5, color="#9FB8FF", intensity=4, rng=7)

# ---------------------------------------------------------------- ritual yard (SW): cauldron 3, graves
wall("Yard fence", "x", -14, -30, -18, ((-24, "window"),), 0.0, 1.2, STONE_DARK)
for i, (x, z) in enumerate(((-27, -17), (-17, -27), (-27, -27), (-17, -18))):
    box("Grave %d" % (i + 1), x - 0.6, x + 0.6, 0, 1.0, z - 0.3, z + 0.3, GRAVE)
cauldron("Cauldron 3", -22, -22)
statue("Yard statue", "angel", -29, -29)
light("Cauldron 3 candle", -22, 1.6, -22)
cabinet("Cabinet cloister SW", -14.8, -10.5, "West")

# ---------------------------------------------------------------- spawns, match area
for i, (x, z) in enumerate(((12, 0), (12, 12), (0, 12), (-12, 12), (-12, 0), (-12, -12), (0, -12), (12, -12))):
    add("Spawn %d" % (i + 1), "spawn", (x, 0.9, z), (1, 1, 1), "FFFFFFFF")
add("Match area", "MatchArea", (0, 4, 0), (66, 18, 66), "FF4080FF")


ENV = """# MealKit scene (generated by art/maps/make_academy_scene.py; edit that file and rerun)
@format scene 4

sun 0.5 0.6 -0.45
sunColor 0.32 0.4 0.66
sky 0.05 0.08 0.18
groundColor 0.04 0.04 0.05
fog 0.06 0.08 0.15 0.018
post toneMapping true
post punchy true
post exposure 0
post lut lut/moonlight.cube
post bloomIntensity 0.4
post bloomThreshold 1
post bloomTint 1 1 1
post vignette 0.25
"""


def fmt(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def main():
    out = [ENV]
    for i, (name, kind, pos, scale, color, flags, rot, fields) in enumerate(e for e in ents if e is not None):
        lines = ["entity", "id %d" % (i + 1), "name " + name, "kind " + kind, "position " + " ".join(fmt(v) for v in pos),
                 "rotation " + " ".join(fmt(v) for v in rot), "scale " + " ".join(fmt(v) for v in scale), "color " + color,
                 "flags %d" % flags] + ["field " + f for f in fields] + ["end", ""]
        out.append("\n".join(lines))
    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(here, "..", "..", "assets", "scenes", "academy.scene")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print("%s: %d entities" % (os.path.normpath(path), len(ents)))


if __name__ == "__main__":
    main()
