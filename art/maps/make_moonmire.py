"""Writes the Moonmire swamp map: assets/scenes/moonmire.scene + its terrain files (heightmap, splat, scatter layers).

    python3 -I art/swamp/make_ground_layers.py                                   # ground layer textures (once)
    blender -b --factory-startup --python art/swamp/make_swamp_pack.py           # the asset pack models (once)
    python3 -I art/maps/make_moonmire.py [--png art/maps/moonmire_top.png]      # this: scene, terrain, splat, scatter

Plan: docs/VISUAL_OVERHAUL_2026-12-10/08_MAP_REDESIGN.md (layout), 02, 07. The play area is a right-angled polygon (OUTLINE, about
9,200 m², +z north) on one continuous heightmap terrain (128 x 112 m, 513 samples: 25 cm cells), closed by a bank cliff all round. Ground
comes in two kinds only: walkable (gentle, at most about 25 degrees) and cliffs (55 degrees and up, rock-textured): move.maxSlope (50) sits
between, so a slope either takes you up or is a wall. The pond in the north west and the channel across the map are deep water (slowing in
it comes with the water effects, overhaul step 4); it is crossed dry at three places: the west plank bridge (swamp_bridge), the stranded ship and the east ford. Landmarks: the Glasswake (stranded greenhouse river-ship, boardable), Hermit's Hollow (the strong loop
house with a root cellar), the salt store on stilts in a drained hollow, the mother willow, the old dock and boathouse. Chase tiles in
between (shrines with a window, split boats and peat stacks with a barrier, fallen logs, root arches, overturned boats).

Collision and looks: every structure is a solid with its model (art/swamp/make_swamp_pack.py): the game collides with the model's own
triangles. Layout numbers shared with the pack are in art/swamp/layouts.py. Windows, barriers and exit gates are axis aligned, so anything
holding one is turned in 90 degree steps. Edit here and rerun; editor edits to the scene are lost on the next run (the terrain
can be repainted in MkRender afterwards: the scene keeps pointing at the same files).
"""
import math
import os
import random
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "art", "swamp"))
import layouts as L  # noqa: E402

ASSETS = os.path.join(ROOT, "assets")
SCENE_NAME = "moonmire"
MODEL = "models/environment/swamp/%s.glb"

# ---------------------------------------------------------------- terrain grid
TX, TZ = 128.0, 112.0          # terrain box (m), centered at the origin
N = 513                        # samples per side
T_BOTTOM, T_RANGE = -6.0, 16.0  # heights stored as (h - T_BOTTOM) / T_RANGE
# The play area: right-angled, not a rectangle (a north tongue, two south notches, the gate bays east and west). Clockwise from the north
# west; a bank cliff rises just outside it, with invisible walls inside the cliff
OUTLINE = [(-50, 40), (-12, 40), (-12, 47), (22, 47), (22, 38), (54, 38), (54, 6), (59, 6), (59, -20), (46, -20), (46, -45), (8, -45),
           (8, -38), (-28, -38), (-28, -47), (-54, -47), (-54, -14), (-59, -14), (-59, 22), (-50, 22)]
MAP_X, MAP_Z = 59.0, 47.0      # half extents of the outline's bounding box
WATER = -1.15                  # the black water sheet (decoration, no collision)
DEEP = -2.3                    # floor of the pond and channel: deep water; the banks shelve into it
xs = np.linspace(-TX / 2, TX / 2, N)
zs = np.linspace(-TZ / 2, TZ / 2, N)
GX, GZ = np.meshgrid(xs, zs)   # [iz, ix], iz 0 = -z (flipped when written: image top row = +z)
rng = random.Random(1907)


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def waves(x, z, seed, scale, octaves=4):
    """Smooth deterministic noise: sums of rotated sine waves (no lattice artefacts at this size)."""
    r = random.Random(seed)
    out = np.zeros_like(x)
    amp, total, freq = 1.0, 0.0, 1.0 / scale
    for _ in range(octaves):
        for _k in range(3):
            a = r.uniform(0, math.pi)
            out += amp * np.sin((x * math.cos(a) + z * math.sin(a)) * freq * 2 * math.pi + r.uniform(0, 6.3))
            total += amp
        amp *= 0.5
        freq *= 2.03
    return out / total


def seg_dist(px, pz, pts):
    """Distance from every grid point to a polyline."""
    d = np.full(px.shape, 1e9)
    for (ax, az), (bx, bz) in zip(pts, pts[1:]):
        vx, vz = bx - ax, bz - az
        t = np.clip(((px - ax) * vx + (pz - az) * vz) / (vx * vx + vz * vz), 0, 1)
        d = np.minimum(d, np.hypot(px - ax - t * vx, pz - az - t * vz))
    return d


# the water: a pond in the north west and a channel across the map from it to the east edge (deep, slow); the dry crossings
POND = (-42.0, 25.0, 8.5)
CHANNEL = [(-42.0, 23.0), (-34.0, 18.0), (-24.0, 12.0), (-12.0, 8.0), (0.0, 3.0), (12.0, 0.0), (24.0, -2.0), (36.0, 0.0), (46.0, -1.0),
           (62.0, 2.0)]
CROSSINGS = {"bridge": (-22.0, 11.2), "ship": (0.0, 3.0), "ford": (27.0, -2.0)}
# cliffs: (polyline, height, the side the high ground is on: +1 = left of the direction of travel). The willow knoll's cliff face, the
# rock ridge in the south (high on both sides: a wall with ramps at its ends)
WILLOW_KNOLL = (26.0, 26.0, 9.0, 2.6)  # center, radius of the top, height
RIDGE = [(-8.0, -18.0), (4.0, -23.0), (15.0, -21.0)]
RIDGE_H = 3.2


def inside_outline(px, pz, poly=None):
    """Even-odd test of grid points against a polygon (default OUTLINE)."""
    poly = poly or OUTLINE
    inside = np.zeros(px.shape, bool)
    for (ax, az), (bx, bz) in zip(poly, poly[1:] + poly[:1]):
        cross = ((az > pz) != (bz > pz)) & (px < (bx - ax) * (pz - az) / ((bz - az) or 1e-9) + ax)
        inside ^= cross
    return inside


def outline_distance(px, pz):
    """Signed distance to the outline: negative inside."""
    d = seg_dist(px, pz, OUTLINE + OUTLINE[:1])
    return np.where(inside_outline(px, pz), -d, d)


def cliff(d, height, width=1.6):
    """Height profile across a cliff edge: d < 0 low side, d > 0 high side; steep (about 60 degrees) over `width`."""
    return height * smoothstep(-width / 2, width / 2, d)


def base_height():
    # walkable ground: low, broad swells only (stays under about 10 degrees)
    h = 0.25 + waves(GX, GZ, 1, 30.0) * 0.45 + waves(GX, GZ, 2, 9.0, 3) * 0.08
    for cx, cz, r, a in ((-36, -8, 12, 0.8), (36, 24, 10, 0.6), (-8, 32, 12, 0.6), (40, -36, 10, 0.7), (-40, -36, 10, 0.5)):
        h += a * np.exp(-((GX - cx) ** 2 + (GZ - cz) ** 2) / (r * r))
    # the willow's knoll: a plateau with a cliff face to the south west and a long ramp up from the north east
    kx, kz, kr, kh = WILLOW_KNOLL
    dk = np.hypot(GX - kx, GZ - kz) - kr
    ne = smoothstep(-3.0, 3.0, (GX - kx) * 0.7071 + (GZ - kz) * 0.7071)  # 1 on the north-east half
    ramp = kh * (1.0 - smoothstep(0.0, 11.0, dk))                       # 2.6 m over 11 m: about 13 degrees
    wall = cliff(-dk, kh, 1.6)
    h += ne * ramp + (1.0 - ne) * wall
    # the rock ridge: steep on both sides, walked onto only at its ends
    dr = seg_dist(GX, GZ, RIDGE)
    from_end = np.minimum(np.hypot(GX - RIDGE[0][0], GZ - RIDGE[0][1]), np.hypot(GX - RIDGE[-1][0], GZ - RIDGE[-1][1]))
    h += RIDGE_H * smoothstep(0.0, 10.0, from_end) * (1.0 - smoothstep(1.6, 2.8, dr))  # ends: 3.2 m over 10 m, sides: over 1.2 m
    # the water: pond and channel carved deep, the banks steep enough to read as banks but walkable (under 35 degrees: out of the water
    # anywhere, and the nav grid's 0.4 m step per 0.5 m cell connects them)
    d = np.minimum(seg_dist(GX, GZ, CHANNEL) - 3.4 - 0.8 * (waves(GX, GZ, 3, 18.0, 2) + 1), np.hypot(GX - POND[0], GZ - POND[1]) - POND[2])
    low = DEEP + waves(GX, GZ, 4, 5.0, 2) * 0.06
    h = h + (low - h) * smoothstep(4.0, -2.5, d)
    # the edge: a bank cliff just outside the outline (about 3.5 m, steep), rising on into the tree wall
    e = outline_distance(GX, GZ)
    h += cliff(e - 1.2, 3.4 + waves(GX, GZ, 5, 9.0, 2) * 0.6, 1.8) + smoothstep(2.0, 12.0, e) * 2.0
    return h


H = base_height()


def height_at(x, z):
    fx = (x + TX / 2) / TX * (N - 1)
    fz = (z + TZ / 2) / TZ * (N - 1)
    ix, iz = min(int(fx), N - 2), min(int(fz), N - 2)
    tx, tz = fx - ix, fz - iz
    a = H[iz, ix] * (1 - tx) + H[iz, ix + 1] * tx
    b = H[iz + 1, ix] * (1 - tx) + H[iz + 1, ix + 1] * tx
    return float(a * (1 - tz) + b * tz)


def pad_rect(cx, cz, yaw, x0, x1, z0, z1, target, blend=3.0):
    """Flatten a (turned) rectangle to target height, blending over `blend` meters outside it."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    # world -> local: inverse of x' = x c + z s, z' = -x s + z c
    dx, dz = GX - cx, GZ - cz
    lx = dx * c - dz * s
    lz = dx * s + dz * c
    ox = np.maximum(np.maximum(x0 - lx, lx - x1), 0)
    oz = np.maximum(np.maximum(z0 - lz, lz - z1), 0)
    d = np.hypot(ox, oz)
    w = 1.0 - smoothstep(0.0, blend, d)
    H[:] = H + (target - H) * w
    return lx, lz


def low_ground(x, z, r):
    """Lowest ground within r of (x, z): a small prop stands there and sinks into the higher side instead of floating off the lower."""
    return min(height_at(x + dx * r, z + dz * r) for dx, dz in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7)))


def pad_circle(cx, cz, r, target, blend=3.0):
    d = np.hypot(GX - cx, GZ - cz) - r
    H[:] = H + (target - H) * (1.0 - smoothstep(0.0, blend, d))


# ---------------------------------------------------------------- scene entities
ents = []  # (name, kind, pos, rot quat, scale, color, model, fields)
LIGHTS = []
KEEP_OUT = []  # (x, z, radius): trees and scatter stay clear


def quat_yaw(deg):
    a = math.radians(deg) / 2
    return (0.0, math.sin(a), 0.0, math.cos(a))


def quat_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def quat_axis(axis, deg):
    a = math.radians(deg) / 2
    s = math.sin(a)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(a))


OWNER = [""]   # the place (landmark, tile, tree) the next entities belong to: overlap checks compare only different owners
OWNERS = []    # per entity in ents


def add(name, kind, pos, scale=(1, 1, 1), color="FFFFFFFF", rot=(0, 0, 0, 1), model=None, fields=()):
    ents.append((name, kind, tuple(pos), tuple(rot), tuple(scale), color, model, tuple(fields)))
    OWNERS.append(OWNER[0] or name)


class Place:
    """An asset's frame: origin (x, y, z) and a yaw in degrees (multiples of 90 for anything holding a window or barrier)."""

    def __init__(self, name, x, z, yaw=0.0, y=None):
        self.name, self.x, self.z, self.yaw = name, x, z, yaw
        self.y = height_at(x, z) if y is None else y
        OWNER[0] = name
        self.c, self.s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))

    def p(self, lx, lz, ly=0.0):
        return (self.x + lx * self.c + lz * self.s, self.y + ly, self.z - lx * self.s + lz * self.c)

    def model(self, asset, label=None, pad=False, lx=0.0, lz=0.0, yaw=0.0):
        """The asset's model as a solid: the game collides with its own triangles (engine mesh collision), so what you see is what
        stops you. Only smoothing ramps under steps, windows, barriers and gameplay spots are added on top. pad: level the ground
        under its footprint (and 0.6 m round it) to the frame's height, so no corner stands in the air."""
        x, _, z = self.p(lx, lz)
        if pad:
            (bx0, bz0), (bx1, bz1) = model_bounds(MODEL % asset)
            pad_rect(x, z, self.yaw + yaw, bx0 - 0.6, bx1 + 0.6, bz0 - 0.6, bz1 + 0.6, self.y, 2.5)
        add(label or self.name, "solid", (x, self.y, z), rot=quat_yaw(self.yaw + yaw), model=MODEL % asset)

    def box(self, label, lx, ly, lz, sx, sy, sz, yaw=0.0, extra=None):
        """Collision box (center local, size), turned by the frame's yaw plus its own; extra = another rotation applied first."""
        q = quat_yaw(self.yaw + yaw)
        if extra:
            q = quat_mul(q, extra)
        add("%s %s" % (self.name, label), "solid", self.p(lx, lz, ly), (sx, sy, sz), "00FFFFFF", q)

    def ramp(self, label, a, b, width, th=0.5):
        """Collision ramp from local point a to b ((x, z, y) each): a plank whose top runs along the line."""
        (ax, az, ay), (bx, bz, by) = a, b
        run = math.hypot(bx - ax, bz - az)
        ln = math.hypot(run, by - ay)
        yaw = math.degrees(math.atan2(-(bz - az), bx - ax))
        pitch = math.degrees(math.atan2(by - ay, run))
        nx, ny = math.sin(math.radians(pitch)) * th / 2, -math.cos(math.radians(pitch)) * th / 2  # down from the top, in the run plane
        cx = (ax + bx) / 2 + nx * (bx - ax) / max(run, 1e-6)
        cz = (az + bz) / 2 + nx * (bz - az) / max(run, 1e-6)
        self.box(label, cx, (ay + by) / 2 + ny, cz, ln, th, width, yaw, extra=quat_axis((0, 0, 1), pitch))

    def wall(self, label, a, b, y0, height, thick=0.6):
        (ax, az), (bx, bz) = a, b
        ln = math.hypot(bx - ax, bz - az)
        if ln < 0.05:
            return
        yaw = math.degrees(math.atan2(-(bz - az), bx - ax))
        self.box(label, (ax + bx) / 2, y0 + height / 2, (az + bz) / 2, ln + 0.05, height, thick, yaw)

    def _axis(self, sx, sz):
        return (sz, sx) if round(self.yaw / 90) % 2 else (sx, sz)

    def window(self, label, lx, lz, width, along_x, ly=0.0):
        sx, sz = (width, 0.6) if along_x else (0.6, width)
        sx, sz = self._axis(sx, sz)
        add("%s %s window" % (self.name, label), "VaultWindow", self.p(lx, lz, ly + L.SILL_H / 2), (sx, L.SILL_H, sz), "FF8C6A48",
            fields=("model " + MODEL % "swamp_window",))

    def barrier(self, label, lx, lz, width, along_x, ly=0.0):
        sx, sz = (width, 0.6) if along_x else (0.6, width)
        sx, sz = self._axis(sx, sz)
        add("%s %s barrier" % (self.name, label), "Barrier", self.p(lx, lz, ly + 1.1), (sx, 2.2, sz), "FFA06CF0",
            fields=("model " + MODEL % "swamp_barrier",))

    def cauldron(self, label, lx, lz, ly=0.0):
        """A cauldron on the floor at (lx, ly, lz): the model, its collision block and the Cauldron spot (rules v3: 7 on the map)."""
        x, y, z = self.p(lx, lz, ly)
        add_cauldron("%s %s cauldron" % (self.name, label), x, y, z)

    def light(self, lx, ly, lz, color="#FFB45A", intensity=6.0, rng_m=8.0):
        x, y, z = self.p(lx, lz, ly)
        LIGHTS.append((x, y, z, color, intensity, rng_m))

    def keep(self, radius, lx=0.0, lz=0.0):
        x, _, z = self.p(lx, lz)
        KEEP_OUT.append((x, z, radius))



def wall_pieces(a, b, openings):
    ax, az = a
    bx, bz = b
    ln = math.hypot(bx - ax, bz - az)
    dx, dz = (bx - ax) / ln, (bz - az) / ln
    pos = 0.0
    for c, w, kind in sorted(openings):
        if c - w / 2 > pos:
            yield (ax + dx * pos, az + dz * pos), (ax + dx * (c - w / 2), az + dz * (c - w / 2)), "wall"
        yield (ax + dx * (c - w / 2), az + dz * (c - w / 2)), (ax + dx * (c + w / 2), az + dz * (c + w / 2)), kind
        pos = c + w / 2
    if pos < ln:
        yield (ax + dx * pos, az + dz * pos), (bx, bz), "wall"


def segments(poly):
    return [(poly[i], poly[(i + 1) % len(poly)]) for i in range(len(poly))]


# ================================================================ landmarks

def hermits_hollow(x, z):
    """The killer-shack role: one strong loop round the house (its north window), a barrier sealing the south-west yard pocket, a root
    cellar with a cauldron: a dangerous dead end."""
    floor = max(height_at(x, z) * 0.3 + 0.75, L.CELLAR["depth"] + WATER + 0.15)  # a low mound; the cellar floor stays above the water
    lx, lz = pad_rect(x, z, 0, -9.5, 14.0, -14.0, 7.5, floor, 4.0)
    P = Place("Hollow", x, z, 0, floor)
    # the cellar pit and its stair, carved in the pad
    c, st = L.CELLAR, L.CELLAR_STAIR
    inside = (lx > c["x0"] - 0.3) & (lx < c["x1"] + 0.3) & (lz > c["z0"] - 0.3) & (lz < c["z1"] + 0.3)
    H[inside] = floor - c["depth"]
    on_stair = (lx > st["x0"] - 0.25) & (lx < st["x1"] + 0.25) & (lz > st["z0"] - 0.3) & (lz < st["z1"])
    t = np.clip((st["z1"] - lz) / (st["z1"] - st["z0"]), 0, 1)
    H[on_stair] = floor - c["depth"] * t[on_stair]
    P.model("landmark_hollow", "Hermit's Hollow")
    # the window in the walls (the walls themselves collide as the model's mesh)
    for poly in (L.HOLLOW_HOUSE, L.HOLLOW_DRY):
        for seg in segments(poly):
            if poly is L.HOLLOW_DRY and seg[0] == L.HOLLOW_SHARED:
                continue
            for i, (s, e, kind) in enumerate(wall_pieces(seg[0], seg[1], L.HOLLOW_OPENINGS.get(seg, []))):
                if kind == "window":
                    P.window("north", (s[0] + e[0]) / 2, (s[1] + e[1]) / 2, abs(e[0] - s[0]), True)
    bx, bz, bw, bd = L.HOLLOW_BARRIER
    P.barrier("yard", bx, bz, bw, True)
    # cellar: walls round the pit (stone, up to the mound), stair side walls, a roof slab under the sod
    d = c["depth"]
    P.cauldron("cellar", L.CELLAR_CAULDRON[0], L.CELLAR_CAULDRON[1], -d)  # the dead-end cauldron: quick to defend, one way out
    # light: hearth glow through the north window, the yard lantern, the cellar candle
    P.light(-2.8 * L.HOLLOW_S, 1.2, 0.8, "#FF8A3C", 7.0, 9.0)
    P.light(4.9 * L.HOLLOW_S, 2.05, 4.6 * L.HOLLOW_S, "#FFB45A", 6.0, 9.0)
    P.light((c["x0"] + c["x1"]) / 2, -d + 1.6, (c["z0"] + c["z1"]) / 2, "#FFC070", 4.0, 6.0)
    P.keep(15.0, 2.0, -2.5)


def glasswake(x, z, yaw):
    """The main building, stranded across the channel: one of the three dry crossings (a gangplank to each bank)."""
    S, G = L.SHIP, L.SHIP_GREENHOUSE
    ground = DEEP + 0.85  # the hull sits in the channel mud
    pad_rect(x, z, yaw, -12.5, 12.5, -4.0, 4.0, ground, 7.0)  # a long blend: the hull's trench must be walkable out of the water
    P = Place("Glasswake", x, z, yaw, ground)
    P.model("landmark_glasswake", "Glasswake")
    deck = L.SHIP_DECK_Y
    # greenhouse: a window in the bow wall
    wx, wz = L.SHIP_WINDOW
    P.window("greenhouse", wx, wz, 2.0, False, deck)
    for i, (sx, side, sw) in enumerate(L.SHIP_SIDE_WINDOWS):  # out of the greenhouse's sides onto the walkways
        P.window("side %d" % (i + 1), sx, side * G["half_w"], sw, True, deck)
    bx, bw = L.SHIP_BARRIER
    P.barrier("gangplank", bx, L.SHIP_RAMP["z"], bw, False, deck)  # across the stern plank's top
    # the still and chimney on the aft deck
    # gangplanks: stern deck down to one bank, bow deck down to the other (ends on the real ground height there)
    for label, R in (("gangplank", L.SHIP_RAMP), ("bow gangplank", L.SHIP_BOW_RAMP)):
        bx, by, bz = P.p(R["x0"], R["z"], R["bank"])
        pad_rect(bx, bz, P.yaw, -1.5, 1.5, -2.0, 2.0, by, 3.0)  # the bank at the plank's foot, level with it
        P.ramp(label, (R["x1"], R["z"], deck), (R["x0"], R["z"], R["bank"]), R["width"])
    P.cauldron("greenhouse", 0.5, 0.0, deck)  # in the greenhouse aisle: in by its aft door, out by the bow window or back
    P.light(S["length"] * 0.38 + 0.7, deck + 2.05, 0.0, "#FFB45A", 6.0, 10.0)
    P.light(0.5, deck + 1.6, 0.0, "#9FE8C8", 5.0, 9.0)  # the greenhouse's green glow
    P.keep(15.0, -3.0, 0.0)


def salt_store(x, z):
    S = L.SALT
    floor_ground = -0.95  # a drained hollow: below the banks, just above the water
    pad_rect(x, z, 0, -9.0, 11.0, -9.0, 7.5, floor_ground, 5.0)
    P = Place("Salt store", x, z, 0, floor_ground)
    P.model("landmark_salt_store", "Salt store")
    w, d, sh = S["w"], S["d"], S["stilt_h"]
    fy = sh + S["floor_t"]
    for i in range(S["cols"]):
        for j in range(S["rows"]):
            sx = -w / 2 + 0.3 + i * (w - 0.6) / (S["cols"] - 1)
            sz = -d / 2 + 0.3 + j * (d - 0.6) / (S["rows"] - 1)
    hw, hd, wall_h = L.SALT_HOUSE
    corners = [(-hw, -hd), (hw, -hd), (hw, hd), (-hw, hd)]
    open_map = {((hw, -hd), (hw, hd)): [(L.SALT_DOOR[0], L.SALT_DOOR[1], "door")],
                ((-hw, hd), (-hw, -hd)): [(L.SALT_WINDOW[0], L.SALT_WINDOW[1], "window")]}
    for seg in segments(corners):
        for i, (s, e, kind) in enumerate(wall_pieces(seg[0], seg[1], open_map.get(seg, []))):
            if kind == "window":
                P.window("west", (s[0] + e[0]) / 2, (s[1] + e[1]) / 2, abs(e[1] - s[1]), False, fy)
    # stair: a ramp along the east edge, ground (south) to the floor (north)
    st = L.SALT_STAIR
    ln = math.hypot(st["z1"] - st["z0"], fy)
    pitch = math.degrees(math.atan2(fy, st["z1"] - st["z0"]))
    th = 0.5
    cz = (st["z0"] + st["z1"]) / 2 + math.sin(math.radians(pitch)) * th / 2
    cy = fy / 2 - math.cos(math.radians(pitch)) * th / 2
    P.box("stair", st["x"], cy, cz, st["w"], th, ln, extra=quat_axis((1, 0, 0), -pitch))
    P.box("landing", st["x"], fy - th / 2, (st["z1"] + st["top"]) / 2, st["w"], th, st["top"] - st["z1"])
    P.cauldron("upper floor", -1.5, 0.0, fy)  # up the stair: seen from below, one way up
    P.light(0, fy + 1.8, 0, "#FFB45A", 5.0, 9.0)
    P.light(0, 1.2, 0, "#7FE0FF", 3.0, 7.0)
    P.keep(13.0)


def mother_willow(x, z):
    top = height_at(x, z)
    pad_circle(x, z, 4.5, top, 6.0)
    # turned so the root cave opens north, onto the plateau the ramp climbs to (its roots fence the other sides, the cliff the south)
    P = Place("Mother willow", x, z, 180, top)
    P.model("landmark_mother_willow", "Mother willow")
    P.cauldron("cave mouth", 0.0, -5.5)  # on the plateau, in front of the root cave: reached by the long north-east ramp only
    P.light(0.0, 0.8, -2.9, "#FFC070", 5.0, 8.0)   # the offering candles at the cave mouth
    P.light(2.6, 0.5, 2.2, "#40F0B0", 3.0, 6.0)    # glowing fungus
    P.keep(12.0)


def old_dock(x, z):
    D = L.DOCK
    bank = 0.05
    P = Place("Dock", x, z, 90, bank)
    hx, hz, hw, hd = D["house"]
    pad_rect(x, z, 90, hx - hw / 2 - 2.5, 1.5, -2.5, hz + hd / 2 + 1.5, bank, 3.0)
    P.model("landmark_dock", "Old dock")
    ln, wd, dy = D["length"], D["width"], D["deck_y"]
    corners = [(hx - hw / 2, hz - hd / 2), (hx + hw / 2, hz - hd / 2), (hx + hw / 2, hz + hd / 2), (hx - hw / 2, hz + hd / 2)]
    openings = {(corners[0], corners[1]): [(hw / 2, L.DOOR_W, "door")], (corners[2], corners[3]): [(hw / 2, L.DOCK_WINDOW_W, "window")]}
    for seg in segments(corners):
        for i, (s, e, kind) in enumerate(wall_pieces(seg[0], seg[1], openings.get(seg, []))):
            if kind == "window":
                P.window("boathouse", (s[0] + e[0]) / 2, (s[1] + e[1]) / 2, abs(e[0] - s[0]), True)
    P.light(ln + 0.3, dy + 2.05, wd / 2 - 0.2, "#FFB45A", 6.0, 10.0)
    P.cauldron("boathouse", hx, hz)  # inside: a door on one side, a window on the other
    P.light(hx, 2.0, hz, "#FFB45A", 4.0, 7.0)
    P.keep(9.0, hx, hz)
    for t in range(0, int(ln), 4):
        P.keep(3.0, t, 0)


# ================================================================ chase tiles

def tile(kind, name, x, z, yaw):
    g = height_at(x, z)
    if kind == "shrine":  # U of ruined walls, a window under the arch in the south wall
        pad_rect(x, z, yaw, -4.5, 6.5, -2.5, 4.0, g, 3.0)
        P = Place(name, x, z, yaw, g)
        P.model("tile_shrine", pad=True)
        wx, wz = L.SHRINE_WINDOW
        P.window("arch", wx, wz, 2.0, True)
        bx, bz, bw = L.SHRINE_BARRIER
        P.barrier("north", bx, bz, bw, True)
        P.keep(7.0, 1.0, 1.0)
        return P
    if kind == "boat_split":  # two halves of a boat, a barrier in the gap
        pad_rect(x, z, yaw, -5.5, 6.5, -2.5, 2.5, g, 3.0)
        P = Place(name, x, z, yaw, g)
        P.model("tile_boat_split", pad=True)
        bx, by = L.BOAT_SPLIT_SHIFT
        P.barrier("gap", (bx - 0.2) / 2, by / 2, bx + 0.2, True)
        P.keep(7.0)
        return P
    if kind == "peat":  # two stacks with a 2 m gap: a barrier
        pad_rect(x, z, yaw, -6.0, 6.0, -1.8, 1.8, g, 3.0)
        P = Place(name, x, z, yaw, g)
        for side in (-1, 1):
            P.model("tile_peat_stack", "%s stack %d" % (name, side), pad=True, lx=side * 3.2)
        P.barrier("gap", 0.0, 0.0, 2.0, True)
        P.keep(7.0)
        return P
    if kind == "log":  # a fallen giant: a long low wall to loop round
        P = Place(name, x, z, yaw, g)
        pad_rect(x, z, yaw, -8.5, 7.0, -1.5, 1.5, g, 2.5)
        P.model("tile_fallen_log", pad=True)
        P.keep(8.0)
        return P
    if kind == "arch":  # three roots arching over a 5 m tunnel
        pad_rect(x, z, yaw, -4.5, 4.5, -2.5, 2.5, g, 2.5)
        P = Place(name, x, z, yaw, g)
        P.model("tile_root_arch", pad=True)
        P.keep(6.0)
        return P
    if kind == "boat_over":  # an overturned boat and a crate stack: an L to break line of sight
        pad_rect(x, z, yaw, -4.5, 4.5, -2.0, 4.5, g, 2.5)
        P = Place(name, x, z, yaw, g)
        P.model("tile_boat_overturned", pad=True)
        add(name + " crates", "solid", P.p(-2.8, 3.0), rot=quat_yaw(yaw + 90), model=MODEL % "prop_crate_stack")
        P.keep(6.0)
        return P
    if kind == "gym":  # plank fences: a window in the long wall, a barrier in the short wall's gap (a jungle gym)
        pad_rect(x, z, yaw, -5.5, 3.0, -1.5, 8.5, g, 3.0)
        P = Place(name, x, z, yaw, g)
        P.model("tile_gym", pad=True)
        wx, wz, ww = L.GYM_WINDOW
        P.window("fence", wx, wz, ww, True)
        bx, bz, bw = L.GYM_BARRIER
        P.barrier("gap", bx, bz, bw, False)
        P.keep(7.0, -1.0, 3.5)
        return P
    if kind == "rack":  # the drying rack: see-through
        P = Place(name, x, z, yaw, g)
        P.model("tile_drying_rack", pad=True)
        P.keep(4.0)
        return P
    raise ValueError(kind)


# ================================================================ build

def add_cauldron(name, x, y, z):
    add(name, "solid", (x, y, z), (1.2, 1.0, 1.2), model="models/props/cauldron.glb")  # collides as its mesh
    add(name + " spot", "Cauldron", (x, y + 0.5, z), color="FFB070FF")
    LIGHTS.append((x, y + 1.4, z, "#FFB070", 6.0, 8.0))


def small_places():
    """The south ruins and the north rise (08_MAP_REDESIGN.md: small places filling the gaps between landmarks): a cauldron each, the
    ruins with a window in their wall, the stone ring with a barrier between its south stones."""
    g = height_at(-11.0, -36.0)
    pad_rect(-11.0, -36.0, 0, -7.0, 5.0, -3.0, 5.5, g, 3.0)
    P = Place("South ruins", -11.0, -36.0, 0, g)
    P.model("place_ruin", pad=True)
    wx, wz, ww = L.RUIN_WINDOW
    P.window("wall", wx, wz, ww, True)
    P.cauldron("ruins", 0.0, 0.0)
    P.keep(8.0, -1.0, 1.0)
    g = height_at(0.5, 32.0)
    pad_circle(0.5, 32.0, 6.5, g, 3.0)
    P = Place("North rise", 0.5, 32.0, 0, g)
    P.model("place_henge", pad=True)
    bx, bz, bw = L.HENGE_BARRIER
    P.barrier("ring", bx, bz, bw, True)
    P.cauldron("ring", 0.0, 0.0)
    P.keep(7.0)


def dressing():
    """Looks only (decorations, no collision): the edge's bank pieces along the outline at the cliff foot, facing in; rock outcrops
    along both sides of the south ridge."""
    OWNER[0] = ""
    gates = [(-58.4, 4.0), (58.4, -13.0)]
    k = 0
    for (ax, az), (bx, bz) in zip(OUTLINE, OUTLINE[1:] + OUTLINE[:1]):
        ln = math.hypot(bx - ax, bz - az)
        dx, dz = (bx - ax) / ln, (bz - az) / ln
        ox, oz = -dz, dx  # outward (the outline runs clockwise)
        yaw = math.degrees(math.atan2(-dz, dx))  # local x along the edge, local +z outward: the face (-z) looks in
        n = max(1, int(ln / 6.2))
        for i in range(n):
            t = (i + 0.5) * ln / n
            x, z = ax + dx * t + ox * 1.2, az + dz * t + oz * 1.2
            if any(math.hypot(x - gx, z - gz) < 6.0 for gx, gz in gates):
                continue
            y = height_at(ax + dx * t - ox * 0.6, az + dz * t - oz * 0.6) - 0.25
            add("Edge bank %d" % k, "decoration", (x, y, z), rot=quat_yaw(yaw + random.Random(k).uniform(-4, 4)),
                model=MODEL % ("edge_bank_a" if k % 2 else "edge_bank_b"))
            k += 1
    k = 0
    for (ax, az), (bx, bz) in zip(RIDGE, RIDGE[1:]):
        ln = math.hypot(bx - ax, bz - az)
        dx, dz = (bx - ax) / ln, (bz - az) / ln
        for side in (-1, 1):
            nx, nz = -dz * side, dx * side  # away from the ridge on this side
            # local -z must look away from the ridge: local +z = (-dz', dx') of the direction we turn to, so pick it per side
            tx, tz = (dx, dz) if side == -1 else (-dx, -dz)
            yaw = math.degrees(math.atan2(-tz, tx))
            n = max(1, int(ln / 3.2))
            for i in range(n):
                t = (i + 0.5) * ln / n
                x, z = ax + dx * t + nx * 2.3, az + dz * t + nz * 2.3
                if min(math.hypot(x - RIDGE[0][0], z - RIDGE[0][1]), math.hypot(x - RIDGE[-1][0], z - RIDGE[-1][1])) < 5.0:
                    continue  # the ramps at the ends stay clear
                add("Ridge rock %d" % k, "decoration", (x, height_at(x + nx * 0.8, z + nz * 0.8) - 0.4, z),
                    rot=quat_yaw(yaw + random.Random(50 + k).uniform(-8, 8)), model=MODEL % ("ridge_rock_a" if k % 2 else "ridge_rock_b"))
                k += 1


def build():
    # landmarks (layout: docs/VISUAL_OVERHAUL_2026-12-10/08_MAP_REDESIGN.md): each one a cauldron and a reason to go there
    glasswake(0.0, 3.0, 90)        # across the channel: the middle crossing
    hermits_hollow(-32.0, -22.0)   # south west: the cellar dead end
    salt_store(32.0, -28.0)        # south east: the upper floor, seen from below
    mother_willow(26.0, 26.0)      # on the knoll: cliff to the south west, ramp from the north east
    old_dock(-42.0, 32.0)          # north west, into the pond
    # the west crossing: a plank bridge on the channel (the ford in the east is a shallow bar in the terrain)
    OWNER[0] = ""  # from here on each entity is its own owner
    bx, bz = CROSSINGS["bridge"]
    # across the channel (it runs about 18 degrees off east there); deck top at 0.1, collides as its mesh (planks, posts; not the rope)
    add("Plank bridge", "solid", (bx, 0.1, bz), rot=quat_yaw(18), model=MODEL % "swamp_bridge")
    fx, fz = CROSSINGS["ford"]
    pad_rect(fx, fz, 0, -2.2, 2.2, -9.0, 9.0, WATER + 0.15, 2.5)
    add("Ford stones", "decoration", (fx, WATER + 0.15, fz), model=MODEL % "ford_stones")  # stepping stones: looks only
    # cauldrons off the landmarks (rules v3: 7 on the map, 5 to brew): the south ruins and the north rise, each a small place (before
    # the tiles: their ground pads blend out over the neighbours', and the tiles' pads must come last to sit flat)
    small_places()
    OWNER[0] = ""
    # chase tiles: 21, 8 to 15 m apart, each a different look; shrines and gyms are window + barrier pairs
    for kind, name, x, z, yaw in (("shrine", "Shrine west", -46.0, 6.0, 90), ("boat_split", "Split boat north", -20.0, 24.0, 90),
                                  ("arch", "Root arch north", -13.0, 22.0, 10), ("log", "Log centre", 14.0, 16.0, 25),
                                  ("shrine", "Shrine east", 40.0, 12.0, 270), ("log", "Log east", 46.0, -14.0, 80),
                                  ("peat", "Peat south", 14.0, -32.0, 0), ("peat", "Peat west", -46.0, -30.0, 90),
                                  ("boat_over", "Overturned boat", -18.0, -8.0, 45), ("arch", "Root arch south", 18.0, -10.0, 100),
                                  ("log", "Log west", -34.0, 0.0, -60), ("boat_split", "Split boat east", 36.0, -12.0, 0),
                                  ("shrine", "Shrine south", -2.0, -32.0, 0), ("peat", "Peat north", 40.0, 30.0, 0),
                                  ("boat_over", "Overturned boat north", -22.0, 36.0, -20), ("rack", "Drying rack", -13.0, -29.0, 0),
                                  ("gym", "Gym north", 8.0, 39.0, 0), ("gym", "Gym willow", 15.0, 29.0, 270),
                                  ("gym", "Gym south east", 46.0, -38.0, 90), ("gym", "Gym south west", -38.0, -43.0, 0),
                                  ("peat", "Peat east bay", 52.0, -6.0, 90)):
        tile(kind, name, x, z, yaw)
    OWNER[0] = ""
    # exit gates (rules v3): in the bays on the west and east edges, the ground in front flattened into an approach
    for nm, gx, gz in (("West", -59.0 + 0.6, 4.0), ("East", 59.0 - 0.6, -13.0)):
        inward = 4.0 if gx < 0 else -4.0
        y = height_at(gx + inward, gz)
        pad_rect(gx + inward / 2, gz, 0.0, -4.0, 4.0, -3.5, 3.5, y, 3.0)
        add("Exit gate " + nm, "ExitGate", (gx, y + 2.0, gz), (1.2, 4.0, 5.0), "FF78C8FF")
        LIGHTS.append((gx + inward / 2, y + 3.0, gz, "#9FD8FF", 5.0, 9.0))
        KEEP_OUT.append((gx + inward / 2, gz, 6.0))
    # hatch spots (rules v3): one is picked each round; the corners, never next to a gate
    for i, (hx, hz) in enumerate(((-50.0, -36.0), (38.0, -40.0), (50.0, 34.0), (-6.0, 43.0))):
        y = height_at(hx, hz)
        pad_circle(hx, hz, 1.5, y, 2.0)
        add("Hatch %d" % (i + 1), "EscapeHatch", (hx, y, hz), color="FF8CFFC8")
        KEEP_OUT.append((hx, hz, 2.0))
    # spawns, spread round the map
    for i, (sx, sz) in enumerate(((-10.0, -26.0), (-40.0, -6.0), (-28.0, 24.0), (8.0, 24.0), (40.0, 20.0), (28.0, -14.0), (24.0, -38.0),
                                  (-22.0, -34.0))):
        add("Spawn %d" % (i + 1), "spawn", (sx, height_at(sx, sz) + 0.9, sz))
        KEEP_OUT.append((sx, sz, 2.0))
    add("Match area", "MatchArea", (0, 2, 0), (2 * MAP_X + 2, 24, 2 * MAP_Z + 2), "FF4080FF")
    # the edge: an invisible wall along every side of the outline, just outside it (the bank cliff rises behind)
    for i, ((ax, az), (bx, bz)) in enumerate(zip(OUTLINE, OUTLINE[1:] + OUTLINE[:1])):
        ln = math.hypot(bx - ax, bz - az)
        ox, oz = -(bz - az) / ln, (bx - ax) / ln  # outward (the outline runs clockwise)
        cx, cz = (ax + bx) / 2 + ox * 0.5, (az + bz) / 2 + oz * 0.5
        sx, sz = (ln + 1.0, 1.0) if az == bz else (1.0, ln + 1.0)
        add("Edge %d" % (i + 1), "solid", (cx, 3.0, cz), (sx, 14.0, sz), "00FFFFFF")


def trees():
    """Cypresses and dead trees on the dry ground (collision trunks), a dense wall of them past the edge (looks only)."""
    r = random.Random(77)
    placed = []
    kinds = ("nat_cypress_a", "nat_cypress_b", "nat_cypress_c", "nat_dead_tree")

    solids = [f for f in (footprint(e) for e in ents) if f]
    boxes = [(min(p[0] for p in f), max(p[0] for p in f), min(p[1] for p in f), max(p[1] for p in f), f) for f in solids]

    def clear_of_solids(x, z, r):
        sq = [(x - r, z - r), (x + r, z - r), (x + r, z + r), (x - r, z + r)]
        return not any(x0 - r < x < x1 + r and z0 - r < z < z1 + r and _overlap(sq, f, 0.0) for x0, x1, z0, z1, f in boxes)

    def free(x, z, gap):
        if any((x - kx) ** 2 + (z - kz) ** 2 < (kr + 1.5) ** 2 for kx, kz, kr in KEEP_OUT):
            return False
        if not clear_of_solids(x, z, 2.0):  # the trunk and its roots
            return False
        return all((x - px) ** 2 + (z - pz) ** 2 > gap * gap for px, pz, _ in placed)

    tries = 0
    inner = 0
    while inner < 34 and tries < 6000:
        tries += 1
        x, z = r.uniform(-MAP_X + 3, MAP_X - 3), r.uniform(-MAP_Z + 3, MAP_Z - 3)
        if outline_distance(np.array([x]), np.array([z]))[0] > -3.0 or height_at(x, z) < WATER + 0.25 or not free(x, z, 9.0):
            continue
        k = kinds[3] if r.random() < 0.22 else kinds[r.randint(0, 2)]
        placed.append((x, z, k))
        inner += 1
    # the low channel gets a few drowned cypresses standing in the water
    for x, z in ((-12.0, 8.0), (14.0, 0.5), (-32.0, 17.0), (40.0, -1.5), (-46.0, 22.0)):
        if free(x, z, 4.0):
            placed.append((x, z, kinds[r.randint(0, 2)]))
    for i, (x, z, k) in enumerate(placed):
        yaw = r.uniform(0, 360)
        s = r.uniform(0.85, 1.2)
        # the root fan reaches 3-4 m: stand on the lowest ground under its inner half and sink, so no root hangs over a slope and
        # only the root tops show
        y = low_ground(x, z, 1.8 * s) - 0.3 * s
        OWNER[0] = "Tree %d" % (i + 1)
        add("Tree %d" % (i + 1), "solid", (x, y, z), (s, s, s), rot=quat_yaw(yaw), model=MODEL % k)
    # the outer wall: trees on the banks past the edge, no collision (the edge walls stop players)
    outer = 0
    for i in range(400):
        x, z = r.uniform(-TX / 2 + 2, TX / 2 - 2), r.uniform(-TZ / 2 + 2, TZ / 2 - 2)
        if not 3.0 < outline_distance(np.array([x]), np.array([z]))[0] < 11.0 or outer >= 90 or not clear_of_solids(x, z, 4.0):
            continue  # past the edge, and its canopy clear of every structure
        s = r.uniform(1.0, 1.5)
        add("Edge tree %d" % i, "decoration", (x, height_at(x, z) - 0.2, z), (s, s, s), rot=quat_yaw(r.uniform(0, 360)),
            model=MODEL % kinds[r.randint(0, 3) if r.random() < 0.15 else r.randint(0, 2)])
        outer += 1
    return placed


def props():
    """Lantern posts on the paths (lit), anchors and barrels by the water, mushroom rings at tree feet."""
    OWNER[0] = ""
    r = random.Random(91)
    for i, (x, z, yaw) in enumerate(((-26.0, 5.0, 0), (-17.0, 17.0, 180), (6.0, 20.0, 180), (7.0, -17.0, 90), (22.0, 6.0, 0),
                                     (32.0, -8.0, 270), (36.0, 34.0, 200), (-46.0, -18.0, 90), (-30.0, 34.0, 0), (24.0, -40.0, 0))):
        y = low_ground(x, z, 0.5)
        add("Lantern %d" % (i + 1), "solid", (x, y, z), rot=quat_yaw(yaw), model=MODEL % "prop_lantern_post")
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        LIGHTS.append((x + 0.7 * c, y + 2.05, z - 0.7 * s, "#FFB45A", 5.0, 9.0))
        KEEP_OUT.append((x, z, 1.5))
    for i, (k, x, z) in enumerate((("prop_anchor", -30.0, 8.0), ("prop_barrel_rot", 9.5, -15.5), ("prop_barrel_rot", -30.0, 30.0),
                                   ("prop_crate_stack", 20.0, -20.0), ("prop_anchor", 35.0, 8.5), ("prop_barrel_rot", -24.0, -14.0))):
        y, yaw = height_at(x, z), r.uniform(0, 360)
        (bx0, bz0), (bx1, bz1) = model_bounds(MODEL % k)
        pad_rect(x, z, yaw, bx0 - 0.4, bx1 + 0.4, bz0 - 0.4, bz1 + 0.4, y, 1.5)
        add("Prop %d" % (i + 1), "solid", (x, y, z), rot=quat_yaw(yaw), model=MODEL % k)
        KEEP_OUT.append((x, z, 2.0))


# ---------------------------------------------------------------- splat (layer weights) and scatter layers

def splat_and_scatter(tree_spots):
    S = 512
    sx = np.linspace(-TX / 2, TX / 2, S)
    sz = np.linspace(-TZ / 2, TZ / 2, S)
    PX, PZ = np.meshgrid(sx, sz)
    hi = np.array(Image.fromarray(H.astype(np.float32)).resize((S, S), Image.BILINEAR))
    # layer 1 moss on the higher dry ground, broken by noise; layer 3 roots and stones round trees and under structures; layer 0 mud
    moss = smoothstep(-0.2, 0.7, hi + waves(PX, PZ, 21, 6.0, 3) * 0.55) * smoothstep(-0.3, 0.5, waves(PX, PZ, 22, 13.0, 3) + 0.25)
    roots = np.zeros_like(hi)
    for x, z, k in tree_spots:
        roots = np.maximum(roots, 1.0 - smoothstep(1.5, 5.5, np.hypot(PX - x, PZ - z) + waves(PX, PZ, 23, 2.0, 2) * 0.9))
    for x, z, rad in KEEP_OUT:
        if rad >= 6:
            roots = np.maximum(roots, 0.55 * (1.0 - smoothstep(rad * 0.45, rad * 0.9, np.hypot(PX - x, PZ - z))))
    wet = 1.0 - smoothstep(WATER - 0.05, WATER + 0.45, hi)
    w0 = np.ones_like(hi) * 0.35
    w1 = moss * (1 - roots * 0.6) * (1 - wet)
    w2 = wet * 0.9
    w3 = roots * (1 - wet * 0.7)
    stack = np.stack([w0, w1, w2, w3], -1)
    stack = stack / stack.sum(-1, keepdims=True)
    rgba = np.round(stack * 255).astype(np.int32)
    rgba[..., 0] += 255 - rgba.sum(-1)
    img = Image.fromarray(np.clip(rgba, 0, 255).astype(np.uint8)[::-1], "RGBA")
    os.makedirs(os.path.join(ASSETS, "terrain"), exist_ok=True)
    img.save(os.path.join(ASSETS, "terrain", SCENE_NAME + "_splat.png"))
    # scatter layers: reeds along the water's edge, moss clumps on the dry ground, mushrooms at tree feet, pads on the water
    r = random.Random(55)

    def clear(x, z, pad=0.0):
        return all((x - kx) ** 2 + (z - kz) ** 2 > (kr * 0.7 + pad) ** 2 for kx, kz, kr in KEEP_OUT)

    layers = {"reeds": [], "moss": [], "mushrooms": []}
    for _ in range(26000):
        x, z = r.uniform(-MAP_X - 6, MAP_X + 6), r.uniform(-MAP_Z - 6, MAP_Z + 6)
        y = height_at(x, z)
        if WATER - 0.35 < y < WATER + 0.55 and len(layers["reeds"]) < 800 and clear(x, z) and \
                waves(np.array(x), np.array(z), 31, 5.0, 2) > -0.25:
            layers["reeds"].append((x, y, z, r.uniform(0, 6.28), r.uniform(0.7, 1.35)))
        elif y > WATER + 0.6 and len(layers["moss"]) < 900 and clear(x, z, 0.5) and r.random() < 0.25:
            layers["moss"].append((x, y - 0.05, z, r.uniform(0, 6.28), r.uniform(0.6, 1.6)))
    for x, z, k in tree_spots:
        for _ in range(r.randint(1, 3)):
            a, d = r.uniform(0, 6.28), r.uniform(1.4, 3.0)
            px, pz = x + math.cos(a) * d, z + math.sin(a) * d
            layers["mushrooms"].append((px, height_at(px, pz), pz, r.uniform(0, 6.28), r.uniform(0.7, 1.4)))
    for name, inst in layers.items():
        with open(os.path.join(ASSETS, "terrain", "%s_%s.scatter" % (SCENE_NAME, name)), "w", encoding="utf-8", newline="\n") as f:
            f.write("# MealKit scatter layer: i x y z yaw scale (generated by art/maps/make_moonmire.py)\n@format scatter 1\n")
            for x, y, z, yaw, s in inst:
                f.write("i %.3f %.3f %.3f %.3f %.3f\n" % (x, y, z, yaw, s))
    return {k: len(v) for k, v in layers.items()}


def write_heightmap():
    samples = np.clip((H - T_BOTTOM) / T_RANGE, 0, 1) * 65535.0
    img = Image.fromarray(np.ascontiguousarray(np.round(samples).astype(np.uint16)[::-1]))  # 16-bit grey (I;16)
    img.save(os.path.join(ASSETS, "terrain", SCENE_NAME + ".png"))


ENV = """# MealKit scene (generated by art/maps/make_moonmire.py; edit that file and rerun)
@format scene 4

sun 0.42 0.62 -0.66
sunColor 0.22 0.36 0.46
sky 0.010 0.030 0.040
groundColor 0.035 0.045 0.035
fog 0.035 0.065 0.060 0.006
hdri textures/night_sky.hdr
hdriIntensity 0.55
hdriRotation 40
post toneMapping false
post punchy false
post exposure 0.1
post lut lut/moonlight.cube
post bloomIntensity 0.38
post bloomThreshold 0.9
post bloomTint 1 0.95 0.85
post vignette 0.3
post grain 0.05
post heightFogDensity 0.07
post heightFogBase -1.6
post heightFogFalloff 0.55
post heightFogMaxOpacity 0.6
"""


def fmt(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def write_scene(counts):
    out = [ENV]
    head = [("Terrain", "terrain", (0.0, T_BOTTOM + T_RANGE / 2, 0.0), (0, 0, 0, 1), (TX, T_RANGE, TZ), "FFFFFFFF", None,
             ("heightmap terrain/%s.png" % SCENE_NAME, "layers " + MODEL % "terrain_layers", "splatmap terrain/%s_splat.png" % SCENE_NAME,
              "tiling0 3.5", "tiling1 4.5", "tiling2 5", "tiling3 3", "rockSlope 0.38", "wetHeight %g" % (WATER + 0.15), "wetBand 0.5",
              "bump 0.07")),
            ("Water", "decoration", (0.0, WATER, 0.0), (0, 0, 0, 1), (TX / 2, 1.0, TZ / 2), "FFFFFFFF", MODEL % "nat_pool", ()),
            # the rule side of the water: inside this box below its top everyone wades slower (sim Water area)
            ("Water area", "Water", (0.0, WATER - 2.0, 0.0), (0, 0, 0, 1), (TX, 4.0, TZ), "00FFFFFF", None, ())]
    scatter = [("Reeds", "nat_reeds", 0.6, 0.8, 1.3), ("Moss clumps", "nat_moss_clump", 0.3, 0.6, 1.6), ("Mushrooms", "nat_mushrooms", 0.2, 0.7, 1.4)]
    for (label, model, dens, lo, hi), key in zip(scatter, ("reeds", "moss", "mushrooms")):
        head.append((label, "scatter", (0, 0, 0), (0, 0, 0, 1), (1, 1, 1), "FFFFFFFF", None,
                     ("model " + MODEL % model, "file terrain/%s_%s.scatter" % (SCENE_NAME, key), "density %g" % dens, "minScale %g" % lo,
                      "maxScale %g" % hi, "drawDistance %g" % (45 if key == "reeds" else 55))))
    lights = [("Light %d" % (i + 1), "point_light", (x, y, z), (0, 0, 0, 1), (1, 1, 1), "FFFFB45A", None,
               ("color " + col, "intensity %g" % inten, "range %g" % rg)) for i, (x, y, z, col, inten, rg) in enumerate(LIGHTS)]
    for i, (name, kind, pos, rot, scale, color, model, fields) in enumerate(head + ents + lights):
        lines = ["entity", "id %d" % (i + 1), "name " + name, "kind " + kind, "position " + " ".join(fmt(v) for v in pos),
                 "rotation " + " ".join(fmt(v) for v in rot), "scale " + " ".join(fmt(v) for v in scale), "color " + color, "flags 0"] + \
                (["model " + model] if model else []) + ["field " + f for f in fields] + ["end", ""]
        out.append("\n".join(lines))
    path = os.path.join(ASSETS, "scenes", SCENE_NAME + ".scene")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    kinds = {}
    for e in head + ents + lights:
        kinds[e[1]] = kinds.get(e[1], 0) + 1
    print("%s: %d entities" % (os.path.relpath(path, ROOT), len(head) + len(ents) + len(lights)))
    print("  " + ", ".join("%s %d" % kv for kv in sorted(kinds.items())))
    print("  scatter " + ", ".join("%s %d" % kv for kv in counts.items()))


def top_png(path, tree_spots):
    """A top view for review: height shaded, water, collision boxes, game objects."""
    from PIL import ImageDraw
    px = 8  # pixels per meter
    W, Hh = int(TX * px), int(TZ * px)
    hs = Image.fromarray(H.astype(np.float32)).resize((W, Hh), Image.BILINEAR)
    a = np.array(hs)[::-1]
    gy, gx = np.gradient(a)
    shade = np.clip(0.55 + (gx - gy) * 1.6, 0.2, 1.0)
    base = np.clip((a + 2.0) / 7.0, 0, 1)
    rgb = np.stack([0.25 + base * 0.35, 0.28 + base * 0.4, 0.18 + base * 0.2], -1) * shade[..., None]
    water = a < WATER
    rgb[water] = rgb[water] * 0.35 + np.array([0.02, 0.10, 0.12])
    img = Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8))
    d = ImageDraw.Draw(img)

    def to_px(x, z):
        return ((x + TX / 2) * px, (TZ / 2 - z) * px)

    col = {"solid": (230, 230, 230), "VaultWindow": (255, 170, 60), "Barrier": (190, 120, 255), "ExitGate": (120, 200, 255),
           "EscapeHatch": (140, 255, 200), "Cauldron": (255, 120, 40), "spawn": (255, 255, 255)}
    for name, kind, pos, rot, scale, color, model, fields in ents:
        if kind not in col or name.startswith("Edge"):
            continue
        yaw = 2 * math.atan2(rot[1], rot[3])
        c, s = math.cos(yaw), math.sin(yaw)
        hx, hz = scale[0] / 2, scale[2] / 2
        pts = [to_px(pos[0] + lx * c + lz * s, pos[2] - lx * s + lz * c) for lx, lz in ((-hx, -hz), (hx, -hz), (hx, hz), (-hx, hz))]
        if kind == "solid":
            d.polygon(pts, outline=col[kind])
        else:
            d.polygon(pts, fill=col[kind])
    for x, z, k in tree_spots:
        cx, cz = to_px(x, z)
        d.ellipse((cx - 5, cz - 5, cx + 5, cz + 5), fill=(30, 70, 30))
    d.polygon([to_px(x, z) for x, z in OUTLINE], outline=(255, 60, 60))
    img.save(path)
    print("top view: " + os.path.relpath(path, ROOT))


# ---------------------------------------------------------------- layout checks

_BOUNDS = {}


def model_bounds(model):
    """XZ bounds of a model in engine coordinates (glTF z flipped), from the glb's accessor min/max."""
    if model not in _BOUNDS:
        import json
        import struct
        with open(os.path.join(ASSETS, model), "rb") as f:
            data = f.read()
        j = json.loads(data[20:20 + struct.unpack("<I", data[12:16])[0]])
        lo, hi = [1e9, 1e9], [-1e9, -1e9]
        for node in j["nodes"]:
            if "mesh" not in node:
                continue
            t = node.get("translation", [0, 0, 0])
            for prim in j["meshes"][node["mesh"]]["primitives"]:
                mat = j["materials"][prim["material"]] if "material" in prim else {}
                if mat.get("extras", {}).get("mealkit_noCollide"):
                    continue  # leaves, thatch, rope: not part of what you bump into
                a = j["accessors"][prim["attributes"]["POSITION"]]
                for k, axis, sign in ((0, 0, 1), (1, 2, -1)):
                    for v in (a["min"][axis] + t[axis], a["max"][axis] + t[axis]):
                        lo[k], hi[k] = min(lo[k], sign * v), max(hi[k], sign * v)
        _BOUNDS[model] = (lo, hi)
    return _BOUNDS[model]


def footprint(ent):
    """The entity's ground footprint as 4 XZ corners, or None (not a solid). Trees: their trunk."""
    name, kind, pos, rot, scale, color, model, fields = ent
    if kind != "solid" or name.startswith("Edge "):
        return None
    yaw = 2 * math.atan2(rot[1], rot[3])
    if name.startswith("Tree "):
        r = 0.7 * scale[0]
        lo, hi = (-r, -r), (r, r)
    elif model:
        (lx, lz), (hx, hz) = model_bounds(model)
        lo, hi = (lx * scale[0], lz * scale[2]), (hx * scale[0], hz * scale[2])
    else:
        lo, hi = (-scale[0] / 2, -scale[2] / 2), (scale[0] / 2, scale[2] / 2)
    c, sn = math.cos(yaw), math.sin(yaw)
    return [(pos[0] + x * c + z * sn, pos[2] - x * sn + z * c) for x, z in ((lo[0], lo[1]), (hi[0], lo[1]), (hi[0], hi[1]), (lo[0], hi[1]))]


def _overlap(a, b, margin):
    """Separating-axis test of two convex quads, each shrunk by margin (touching is fine)."""
    for poly in (a, b):
        for i in range(4):
            (x0, z0), (x1, z1) = poly[i], poly[(i + 1) % 4]
            nx, nz = z1 - z0, x0 - x1
            ln = math.hypot(nx, nz) or 1.0
            nx, nz = nx / ln, nz / ln
            pa = [x * nx + z * nz for x, z in a]
            pb = [x * nx + z * nz for x, z in b]
            if max(pa) - margin <= min(pb) + margin or max(pb) - margin <= min(pa) + margin:
                return False
    return True


def check_layout():
    """Stops the build on structures of different places that overlap, and on ground structures with a corner in the air."""
    problems = []
    fps = [(i, footprint(e)) for i, e in enumerate(ents)]
    fps = [(i, f) for i, f in fps if f]
    for k, (i, a) in enumerate(fps):
        ax = [p[0] for p in a]
        az = [p[1] for p in a]
        for j, b in fps[k + 1:]:
            if OWNERS[i] == OWNERS[j]:
                continue
            if max(p[0] for p in b) < min(ax) or min(p[0] for p in b) > max(ax) or max(p[1] for p in b) < min(az) or min(p[1] for p in b) > max(az):
                continue
            if _overlap(a, b, 0.2):
                problems.append("overlap: %s / %s" % (ents[i][0], ents[j][0]))
    for i, f in fps:
        name, kind, pos = ents[i][:3]
        if not ents[i][6] or name.startswith("Tree "):
            continue
        ground = [height_at(x, z) for x, z in f] + [height_at(pos[0], pos[2])]
        gap = pos[1] - min(ground)
        size = math.hypot(max(p[0] for p in f) - min(p[0] for p in f), max(p[1] for p in f) - min(p[1] for p in f))
        if 0.25 < gap < 1.0 and size < 12.0:  # standing on the terrain (higher ones stand on a deck or floor; landmarks pad their own)
            problems.append("floating %.2f m: %s" % (gap, name))
    for p in problems:
        print("  LAYOUT " + p)
    return problems


def coverage(report=True):
    """Dead zones: dry ground farther than DEAD_ZONE m from every window and barrier (a chased survivor there has nothing to play).
    Prints the worst spots, a few meters apart; returns their count."""
    loops = [(e[2][0], e[2][2]) for e in ents if e[1] in ("VaultWindow", "Barrier")]
    spots = []
    for x in np.arange(-MAP_X + 2, MAP_X - 1, 2.0):
        for z in np.arange(-MAP_Z + 2, MAP_Z - 1, 2.0):
            if outline_distance(np.array([x]), np.array([z]))[0] > -2.0 or height_at(x, z) < WATER:
                continue
            d = min(math.hypot(x - lx, z - lz) for lx, lz in loops)
            if d > DEAD_ZONE:
                spots.append((d, x, z))
    spots.sort(reverse=True)
    worst = []
    for d, x, z in spots:
        if all(math.hypot(x - wx, z - wz) > 10.0 for _, wx, wz in worst):
            worst.append((d, x, z))
    if report:
        print("  windows %d, barriers %d; dead zones (> %.0f m from a window or barrier): %d cells" %
              (sum(e[1] == "VaultWindow" for e in ents), sum(e[1] == "Barrier" for e in ents), DEAD_ZONE, len(spots)))
        for d, x, z in worst[:8]:
            print("    %.1f m at (%.0f, %.0f)" % (d, x, z))
    return len(spots)


DEAD_ZONE = 14.0  # m: about 4 s of running from the last loop


def main():
    build()
    props()
    dressing()
    spots = trees()
    if check_layout() and "--force" not in sys.argv:
        sys.exit("layout problems (above); fix them, or --force to write anyway")
    coverage()
    write_heightmap()
    counts = splat_and_scatter(spots)
    write_scene(counts)
    print("  heights %.2f .. %.2f m, lights %d" % (H.min(), H.max(), len(LIGHTS)))
    if "--png" in sys.argv:
        top_png(sys.argv[sys.argv.index("--png") + 1], spots)
    import runpy  # the HUD minimap follows the map
    runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ui", "make_minimap_moonmire.py"), run_name="__main__")


if __name__ == "__main__":
    main()
