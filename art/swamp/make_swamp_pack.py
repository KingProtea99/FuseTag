"""Moonmire asset pack, batch 1 (docs/VISUAL_OVERHAUL_2026-12-10/07_EXECUTION_2026-12-14.md §4).

    blender -b --factory-startup --python art/swamp/make_swamp_pack.py -- [names...] [--no-render]

Writes assets/models/environment/swamp/<name>.glb and a turntable-style preview per asset in art/swamp/sheets/<name>.png
(workbench, material colors). With no names, builds every asset. Seeded: the same meshes on every run.
Layout numbers that gameplay collision must match (house walls, openings, deck, stilts) come from layouts.py.
"""
import math
import os
import random
import sys

import bpy
from mathutils import Euler, Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import layouts as L  # noqa: E402
import swamp_kit as K  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "environment", "swamp")
SHEETS = os.path.join(HERE, "sheets")


def V(x, z, y=0.0):
    return Vector(L.bl(x, z, y))


# ================================================================ nature

def trunk_graph(rnd, height, base_r, lean=0.6, steps=9, flare=1.0, roots=6, root_len=2.0):
    """Trunk + buttress roots as a skin graph. Returns verts, edges, radii, top index list (per step)."""
    verts, edges, radii = [], [], []
    lx, ly = rnd.uniform(-1, 1) * lean, rnd.uniform(-1, 1) * lean
    prev = None
    chain = []
    for i in range(steps + 1):
        t = i / steps
        z = height * t
        p = (lx * t * t + math.sin(t * 5 + rnd.random()) * 0.12, ly * t * t + math.cos(t * 4 + rnd.random()) * 0.12, z)
        r = base_r * (1 - 0.72 * t) * (1 + flare * max(0, 0.25 - t) * 3.2)
        verts.append(p)
        radii.append(r)
        if prev is not None:
            edges.append((prev, len(verts) - 1))
        prev = len(verts) - 1
        chain.append(prev)
    for k in range(roots):
        a = 2 * math.pi * k / roots + rnd.uniform(-0.3, 0.3)
        ln = root_len * rnd.uniform(0.7, 1.25)
        start = chain[1]
        last = start
        for j, f in enumerate((0.45, 0.8, 1.0)):
            verts.append((math.cos(a) * ln * f, math.sin(a) * ln * f, height / steps * (1 - f) * 0.9 - 0.15 * f))
            radii.append(base_r * (0.55 - 0.4 * f))
            edges.append((last, len(verts) - 1))
            last = len(verts) - 1
    return verts, edges, radii, chain


def branch_from(verts, edges, radii, origin_idx, direction, length, r0, rnd, segs=4, droop=0.0):
    o = Vector(verts[origin_idx])
    d = Vector(direction).normalized()
    last = origin_idx
    tips = []
    for s in range(1, segs + 1):
        t = s / segs
        p = o + d * length * t + Vector((rnd.uniform(-.2, .2), rnd.uniform(-.2, .2), -droop * t * t))
        verts.append(tuple(p))
        radii.append(max(r0 * (1 - 0.8 * t), 0.04))
        edges.append((last, len(verts) - 1))
        last = len(verts) - 1
    return last


def leaf_pad(name, at, size, rnd, mat="leaves", flat=0.45, subdiv=2):
    """A foliage mass: a main blob and 3-4 lobes, noise-displaced, smooth shaded (reads as a painted clump under the toon ramp)."""
    at = Vector(at)
    blobs = []
    for k in range(rnd.randint(3, 4) + 1):
        off = Vector((0, 0, 0)) if k == 0 else Vector((rnd.uniform(-.6, .6), rnd.uniform(-.6, .6), rnd.uniform(-.15, .25))) * size
        s = size * (1.0 if k == 0 else rnd.uniform(0.45, 0.7))
        o = K.ico(f"{name}_{k}", 1.0, at + off, subdiv, mat, (s, s * rnd.uniform(0.8, 1.1), s * flat))
        o = K.apply_all(o)
        K.displace(o, 1.6 / max(size, 0.3), s * 0.22, seed=rnd.randint(0, 999), octaves=3)
        blobs.append(o)
    o = K.join(blobs, name)
    o.data.shade_smooth()
    return o


def knees(prefix, rnd, count, r_in, r_out):
    out = []
    for i in range(count):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(r_in, r_out)
        h = rnd.uniform(0.25, 0.8)
        c = K.cylinder(f"{prefix}_knee{i}", rnd.uniform(0.1, 0.18), h, (math.cos(a) * d, math.sin(a) * d, h * 0.45), mat="bark_knee", verts=8,
                       radius2=0.04)
        c = K.apply_all(c)
        K.displace(c, 4, 0.03, seed=i)
        out.append(c)
    return out


def moss_strands(prefix, rnd, anchors, count, length=(1.0, 2.6), width=0.35):
    out = []
    for i in range(count):
        a = Vector(rnd.choice(anchors)) + Vector((rnd.uniform(-.4, .4), rnd.uniform(-.4, .4), 0))
        s = K.ribbon(f"{prefix}_moss{i}", a, rnd.uniform(*length), width * rnd.uniform(0.7, 1.2), 10, rnd.uniform(0.3, 1.2),
                     "hanging_moss", seed=rnd.randint(0, 999))
        K.hanging_wind(s, a.z)
        out.append(s)
    return out


def cypress(seed, height=13.0, base_r=0.85):
    rnd = random.Random(seed)
    verts, edges, radii, chain = trunk_graph(rnd, height, base_r, lean=0.9, flare=2.2, roots=8, root_len=2.8)
    pads_at = []
    # cypress crown: short upswept limbs from the upper third, flat layered pads
    for k in range(9):
        src = chain[rnd.randint(int(len(chain) * 0.55), len(chain) - 1)]
        a = rnd.uniform(0, 2 * math.pi)
        tip = branch_from(verts, edges, radii, src, (math.cos(a), math.sin(a), rnd.uniform(0.15, 0.6)), rnd.uniform(1.8, 3.6),
                          radii[src] * 0.55, rnd, segs=3)
        pads_at.append(Vector(verts[tip]))
    pads_at.append(Vector(verts[chain[-1]]) + Vector((0, 0, 0.3)))
    trunk = K.skin_tree(f"cyp{seed}_trunk", verts, edges, radii, "bark", subdiv=1)
    K.bark_detail(trunk, 0.07, seed=seed)
    parts = [trunk]
    for i, p in enumerate(pads_at):
        s = rnd.uniform(1.5, 2.4)
        pad = leaf_pad(f"cyp{seed}_pad{i}", p + Vector((0, 0, 0.25)), s, rnd, flat=0.32)
        K.paint(pad, ground=-50, wind="height")
        parts.append(pad)
    parts += knees(f"cyp{seed}", rnd, 9, 1.6, 4.0)
    strands = moss_strands(f"cyp{seed}", rnd, [tuple(p - Vector((0, 0, 0.3))) for p in pads_at], 44, (1.4, 3.6), 0.4)
    for o in parts:
        if o.data.materials[0].name != "leaves":
            K.paint(o, ground=0.0, seed=seed)
    return parts + strands


def dead_tree(seed=5):
    rnd = random.Random(seed)
    verts, edges, radii, chain = trunk_graph(rnd, 8.5, 0.5, lean=1.4, roots=5, root_len=1.4)
    for k in range(7):
        src = chain[rnd.randint(3, len(chain) - 1)]
        a = rnd.uniform(0, 2 * math.pi)
        tip = branch_from(verts, edges, radii, src, (math.cos(a), math.sin(a), rnd.uniform(0.1, 0.9)), rnd.uniform(1.2, 3.0),
                          radii[src] * 0.6, rnd, segs=4)
        for j in range(2):  # twigs
            b = rnd.uniform(0, 2 * math.pi)
            branch_from(verts, edges, radii, tip, (math.cos(b), math.sin(b), rnd.uniform(0.2, 1.0)), rnd.uniform(0.5, 1.2), 0.07, rnd, segs=2)
    trunk = K.skin_tree("dead_trunk", verts, edges, radii, "bark_pale", subdiv=1)
    K.bark_detail(trunk, 0.05, seed=seed)
    K.paint(trunk, ground=0.0, seed=seed)
    tips = [verts[i] for i in range(len(verts)) if verts[i][2] > 4]
    strands = moss_strands("dead", rnd, tips, 10, (0.6, 1.8), 0.25)
    return [trunk] + strands


def reeds(seed=7):
    rnd = random.Random(seed)
    parts = []
    import bmesh
    for i in range(40):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0, 0.9) ** 0.6
        base = Vector((math.cos(a) * d, math.sin(a) * d, -0.05))
        h = rnd.uniform(0.9, 1.9)
        bend = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), 0)).normalized() * h * rnd.uniform(0.1, 0.35)
        pts = [base + bend * (t / 3) ** 2 + Vector((0, 0, h * t / 3)) for t in range(4)]
        side = Vector((-bend.y, bend.x, 0)).normalized() if bend.length > 1e-3 else Vector((1, 0, 0))
        me = bpy.data.meshes.new(f"reed{i}")
        bm = bmesh.new()
        rows = [(bm.verts.new(p - side * 0.03 * (1 - t / 3.2)), bm.verts.new(p + side * 0.03 * (1 - t / 3.2))) for t, p in enumerate(pts)]
        for r0, r1 in zip(rows, rows[1:]):
            bm.faces.new((r0[0], r0[1], r1[1], r1[0]))
        bm.to_mesh(me)
        bm.free()
        blade = K.new_object(f"reed{i}", me)
        K.set_material(blade, "reeds")
        parts.append(blade)
        pts = pts + [pts[-1]]
        if rnd.random() < 0.3:  # cattail head
            head = K.cylinder(f"reedh{i}", 0.04, 0.22, pts[-2], mat="wood_red", verts=5, cap=False)
            head.rotation_euler = (0, 0, 0)
            parts.append(head)
    for o in parts:
        K.paint(o, ground=0.0, wind="height", moss_line=0.3)
    return parts


def moss_clump(seed=8):
    rnd = random.Random(seed)
    parts = []
    for i in range(7):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0, 0.7)
        s = rnd.uniform(0.25, 0.55)
        o = K.ico(f"moss{i}", 1.0, (math.cos(a) * d, math.sin(a) * d, s * 0.1), 1, "moss", (s, s, s * 0.45))
        o = K.apply_all(o)
        K.displace(o, 4, s * 0.25, seed=i)
        K.paint(o, ground=-0.3)
        parts.append(o)
    return parts


def mushrooms(seed=9, glow=True):
    rnd = random.Random(seed)
    parts = []
    for i in range(11):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0, 0.5)
        h = rnd.uniform(0.08, 0.32)
        x, y = math.cos(a) * d, math.sin(a) * d
        stem = K.cylinder(f"mst{i}", h * 0.12, h, (x, y, h * 0.5), mat="bone", verts=8, radius2=h * 0.09)
        cap_mat = "fungus_glow" if glow and i % 3 == 0 else "mushroom"
        cap = K.ico(f"mcap{i}", 1.0, (x, y, h), 2, cap_mat, (h * 0.45, h * 0.45, h * 0.22))
        parts += [stem, cap]
    for o in parts:
        K.paint(o, ground=-0.2)
    return parts


# ================================================================ boats and tiles

def boat(name, length=7.0, beam=2.4, depth=1.2, seed=0):
    rnd = random.Random(seed)
    hull = K.hull_mesh(name + "_hull", length, beam, depth, sections=30, ring=18, sheer=0.35, transom=0.45, mat="wood_old",
                       plank_rows=7, seed=seed)
    ribs = []
    for i in range(7):
        x = (i / 6 - 0.5) * length * 0.75
        w = beam * 0.46 * (1 - abs(i / 6 - 0.5) * 0.6)
        pts = [Vector((x, -w, depth * 0.95)), Vector((x, -w * 0.8, depth * 0.3)), Vector((x, 0, 0.12)), Vector((x, w * 0.8, depth * 0.3)),
               Vector((x, w, depth * 0.95))]
        ribs.append(K.tube(f"{name}_rib{i}", pts, [0.06] * 5, "wood_dark", sides=5))
    thwart = [K.box(f"{name}_seat{i}", (0.3, beam * 0.8, 0.06), ((i - 0.5) * length * 0.3, 0, depth * 0.7), mat="wood_bleached")
              for i in range(2)]
    return [hull] + ribs + thwart


def tile_boat_overturned():
    parts = boat("bo", 7.5, 2.6, 1.3, seed=21)
    obj = K.join(parts, "boat_ov")
    # keel up, propped on a log at the bow so one side gaps (sight line under it)
    obj.rotation_euler = (math.pi, math.radians(-6), math.radians(3))
    obj.location = (0, 0, 1.35)
    K.select_only([obj])
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    log = K.tube("bo_log", [(2.6, -1.8, 0.2), (2.8, 1.8, 0.25)], [0.28, 0.24], "bark", sides=10)
    rnd = random.Random(3)
    planks = [K.plank_strip(f"bo_pl{i}", rnd.uniform(1.4, 2.6), 0.22, 0.04, (rnd.uniform(-4.5, 4.5), rnd.uniform(-2.2, 2.2), 0.03),
                            (0, 0, rnd.uniform(0, 3.1)), "wood_old", seed=i, broken=0.4) for i in range(6)]
    parts = [obj, log] + planks
    for o in parts:
        K.paint(o, ground=0.0)
    return parts


def tile_boat_split():
    rnd = random.Random(22)
    parts = boat("bs", 9.0, 3.0, 1.5, seed=22)
    obj = K.join(parts, "boat_sp")
    # cut in two halves with a gap: bisect by deleting faces around x = 0.6, then pull halves apart
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    kill = [f for f in bm.faces if -0.2 < f.calc_center_median().x < 1.2]
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    for v in bm.verts:
        if v.co.x > 0.5:
            v.co = Matrix.Rotation(math.radians(-14), 3, "Z") @ (v.co - Vector((1.2, 0, 0))) + Vector(L.BOAT_SPLIT_SHIFT + (0,))
        else:
            v.co = Matrix.Rotation(math.radians(9), 3, "X") @ v.co
    bm.to_mesh(obj.data)
    bm.free()
    obj.location = (0, 0, -0.25)
    K.select_only([obj])
    bpy.ops.object.transform_apply(location=True)
    debris = [K.plank_strip(f"bs_d{i}", rnd.uniform(0.8, 2.0), 0.2, 0.05, (rnd.uniform(-0.5, 2.5), rnd.uniform(-1.5, 2.5), 0.04),
                            (rnd.uniform(-0.2, 0.2), 0, rnd.uniform(0, 3.1)), "wood_old", seed=i, broken=0.5) for i in range(9)]
    ribs = []
    for i in range(4):  # broken ribs sticking out of the break
        x = rnd.uniform(-0.3, 0.3)
        ribs.append(K.tube(f"bs_r{i}", [(x, -1.2 + i * 0.8, 0.3), (x + rnd.uniform(0.3, 0.9), -1.2 + i * 0.8, rnd.uniform(1.0, 1.7))],
                           [0.07, 0.03], "wood_dark", sides=5))
    parts = [obj] + debris + ribs
    for o in parts:
        K.paint(o, ground=0.0)
    return parts


def tile_fallen_log():
    rnd = random.Random(31)
    pts = [Vector((x, math.sin(x * 0.35) * 0.4, 0.75 + math.sin(x * 0.7) * 0.08)) for x in [i * 0.8 - 6.4 for i in range(17)]]
    radii = [0.85 + 0.1 * math.sin(i) for i in range(17)]
    radii[0] = radii[-1] = 0.78
    log = K.tube("log", pts, radii, "bark", sides=28, cap=False)
    K.solidify(log, 0.18)
    K.subsurf(log, 1)
    log = K.apply_all(log)
    K.bark_detail(log, 0.06, scale=(0.6, 3, 3), seed=31)
    rootball = []
    for k in range(9):  # torn-up roots at the west end, a stub of branches at the east
        a = 2 * math.pi * k / 9
        p0 = pts[0] + Vector((0.2, math.cos(a) * 0.6, math.sin(a) * 0.6))
        p1 = p0 + Vector((-rnd.uniform(0.8, 1.6), math.cos(a) * rnd.uniform(0.6, 1.4), math.sin(a) * rnd.uniform(0.6, 1.4)))
        p1.z = max(p1.z, 0.05)
        rootball.append(K.tube(f"log_r{k}", [p0, (p0 + p1) / 2 + Vector((0, 0, 0.2)), p1], [0.22, 0.14, 0.05], "root", sides=7))
    stubs = [K.tube(f"log_b{k}", [pts[12 + k], pts[12 + k] + Vector((rnd.uniform(-.5, .5), rnd.uniform(-1.5, 1.5), rnd.uniform(0.8, 1.8)))],
                    [0.22, 0.08], "bark", sides=7) for k in range(3)]
    mossp = []
    for k in range(10):
        p = pts[rnd.randint(2, 14)] + Vector((0, rnd.uniform(-.3, .3), radii[0] * 0.92))
        m = K.ico(f"log_m{k}", 1.0, p, 2, "moss", (rnd.uniform(.4, .9), rnd.uniform(.3, .6), 0.12))
        mossp.append(m)
    parts = [log] + rootball + stubs + mossp + mushrooms(33)[:8]
    for o in parts[-8:]:
        o.location += Vector((rnd.uniform(-3, 3), 0.9, 0))
    for o in parts:
        K.paint(o, ground=0.0)
    return parts


def tile_root_arch():
    rnd = random.Random(41)
    parts = []
    # three cypress roots heaving out of the ground into arches a player runs under (2.3 m clear)
    for k, (y, span, h) in enumerate(((-1.4, 7.0, 2.8), (0.2, 5.6, 2.5), (1.6, 6.4, 3.0))):
        pts = []
        for i in range(13):
            t = i / 12
            x = (t - 0.5) * span
            z = math.sin(t * math.pi) * h - 0.2
            pts.append(Vector((x, y + math.sin(t * 6 + k) * 0.35, z)))
        r = [0.55 * (1 - 0.5 * math.sin(i / 12 * math.pi)) + 0.12 for i in range(13)]
        root = K.tube(f"arch{k}", pts, r, "root", sides=12)
        K.subsurf(root, 1)
        root = K.apply_all(root)
        K.bark_detail(root, 0.05, seed=k)
        parts.append(root)
    parts += knees("arch", rnd, 7, 3.0, 5.0)
    parts += moss_strands("arch", rnd, [(rnd.uniform(-1, 1), rnd.uniform(-1.5, 1.5), 2.6) for _ in range(8)], 12, (0.6, 1.3), 0.25)
    for o in parts:
        if o.data.materials[0].name != "hanging_moss":
            K.paint(o, ground=0.0)
    return parts


def tile_shrine():
    rnd = random.Random(51)
    parts = []
    parts += K.stone_wall("shr_a", V(-3.5, -1.0), V(-3.5, 3.0), 2.6, block=(0.55, 0.6, 0.32), seed=51, ruin=0.35)
    parts += K.stone_wall("shr_b", V(-3.5, 3.0), V(1.5, 3.0), 2.2, block=(0.55, 0.6, 0.32), seed=52, ruin=0.45)
    parts += K.stone_wall("shr_c", V(-3.5, -1.0), V(0.1, -1.0), 2.2, block=(0.55, 0.6, 0.32), seed=53, ruin=0.3)
    parts += K.stone_wall("shr_d", V(3.3, -1.0), V(5.5, -1.0), 1.8, block=(0.55, 0.6, 0.32), seed=54, ruin=0.5)
    bx, bz, bw = L.SHRINE_BARRIER  # a stub across the north opening: the barrier closes the gap between it and the north wall
    parts += K.stone_wall("shr_e", V(bx + bw / 2, bz), V(bx + bw / 2 + 1.5, bz), 2.0, block=(0.55, 0.6, 0.32), seed=55, ruin=0.3)
    # an arch on two piers facing south
    for x in (0.4, 3.0):
        parts += K.stone_wall(f"shr_p{x}", V(x - 0.3, -1.0), V(x + 0.3, -1.0), 2.4, block=(0.6, 0.6, 0.34), seed=int(x * 10))
    ap = K.arch_points(V(1.7, -1.0, 2.4), 1.3, 0.9, 12)
    for i in range(len(ap) - 1):
        mid = (ap[i] + ap[i + 1]) / 2
        parts.append(K.stone_block(f"shr_v{i}", (0.42, 0.6, 0.3), tuple(mid), 0, "stone", seed=i + 70))
    # rubble and a toppled statue base
    for i in range(14):
        parts.append(K.stone_block(f"shr_r{i}", (rnd.uniform(.3, .6), rnd.uniform(.3, .5), rnd.uniform(.2, .35)),
                                   tuple(V(rnd.uniform(-3, 3), rnd.uniform(-3, 2.5), 0.12)), rnd.uniform(0, 3), "stone_dark", seed=i + 90))
    base = K.cylinder("shr_base", 0.7, 0.5, tuple(V(-1.2, 0.8, 0.25)), mat="stone", verts=16)
    parts.append(base)
    for o in parts:
        K.paint(o, ground=0.0, moss_line=0.9)
    return parts


def tile_drying_rack():
    rnd = random.Random(61)
    parts = []
    for x in (-2.4, 0, 2.4):
        for y in (-0.6, 0.6):
            parts.append(K.cylinder(f"dr_post{x}{y}", 0.07, 2.2, (x, y, 1.1), (rnd.uniform(-.05, .05), rnd.uniform(-.05, .05), 0), "wood_old", 7))
    for y in (-0.6, 0.6):
        parts.append(K.tube(f"dr_bar{y}", K.curve_points((-2.6, y, 2.1), (2.6, y, 2.1), 0.06, 8, 0.02, seed=int(y * 9)), [0.05] * 9,
                            "wood_old", sides=6))
    for i in range(18):  # herb bundles and cloth strips hung from the bars
        x = rnd.uniform(-2.3, 2.3)
        y = rnd.choice((-0.6, 0.6))
        top = Vector((x, y, 2.05))
        if rnd.random() < 0.75:
            b = K.cylinder(f"dr_h{i}", 0.12, 0.55, top - Vector((0, 0, 0.32)), mat="herbs", verts=7, radius2=0.03)
            b = K.apply_all(b)
            K.displace(b, 6, 0.04, seed=i)
            K.paint_wind(b, value=0.6)
        else:
            b = K.ribbon(f"dr_c{i}", top, rnd.uniform(0.8, 1.3), 0.35, 8, 0.2, "cloth_dye" if i % 2 else "cloth", seed=i, sway=0.05)
            K.hanging_wind(b, top.z)
        parts.append(b)
    parts.append(K.box("dr_basket", (0.7, 0.5, 0.4), (1.8, -1.3, 0.2), (0, 0, 0.3), "wood_bleached", 0.03))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0)
    return parts


def tile_peat_stack():
    rnd = random.Random(71)
    parts = []
    for layer in range(5):
        n = 7 - layer
        for i in range(n):
            x = (i - (n - 1) / 2) * 0.62
            parts.append(K.stone_block(f"peat{layer}_{i}", (0.58, 1.2, 0.26), (x, rnd.uniform(-.05, .05), 0.13 + layer * 0.25),
                                       rnd.uniform(-0.1, 0.1), "mud", seed=layer * 20 + i, rough=0.15))
    parts.append(K.plank_strip("peat_spade", 1.3, 0.12, 0.04, (2.6, 0.3, 0.5), (0, math.radians(60), 0.4), "wood_old", seed=2))
    for o in parts:
        K.paint(o, ground=0.0, moss_line=0.4)
    return parts


# ================================================================ props

def prop_lantern_post():
    parts = [K.cylinder("lp_post", 0.09, 2.6, (0, 0, 1.3), (0.04, 0, 0), "wood_dark", 8)]
    parts.append(K.tube("lp_arm", [(0, 0, 2.45), (0.35, 0, 2.6), (0.7, 0, 2.5)], [0.04, 0.035, 0.03], "wood_dark", sides=6))
    parts.append(K.tube("lp_chain", [(0.7, 0, 2.5), (0.7, 0, 2.2)], [0.012, 0.012], "iron", sides=4))
    cage = K.cylinder("lp_cage", 0.13, 0.3, (0.7, 0, 2.05), mat="iron", verts=6)
    glow = K.cylinder("lp_glow", 0.09, 0.22, (0.7, 0, 2.05), mat="lantern_glow", verts=6)
    roof = K.cylinder("lp_roof", 0.17, 0.12, (0.7, 0, 2.26), mat="iron", verts=6, radius2=0.03)
    parts += [cage, glow, roof]
    for o in parts:
        K.paint(o, ground=0.0)
    K.paint_wind(cage, value=0.15)
    # Preserve the solid post, roof and cage used by mesh collision. Fit the luminous
    # panes outside the old cage and mark all new trim as visual only.
    trim = K.material("iron").copy()
    trim.name = "lamp_trim"
    trim["mealkit_noCollide"] = 1.0
    accents = []
    for z, radius in ((0.135, 0.121), (0.29, 0.115), (2.397, 0.116), (2.501, 0.115)):
        accents.append(K.cylinder("lp_binding", radius, 0.053, (0, -0.04 * (z - 1.3), z), (0.04, 0, 0), "lamp_trim", 8))
    accents.append(K.tube("lp_brace", [(0, -0.033, 2.09), (0.25, 0, 2.41), (0.46, 0, 2.56)],
                        [0.048, 0.034, 0.023], "lamp_trim", sides=6))
    lamp = [
        K.cylinder("lp_glass", 0.143, 0.263, (0.7, 0, 2.046), mat="lantern_glow", verts=8, radius2=0.149),
        K.cylinder("lp_base", 0.093, 0.065, (0.7, 0, 1.889), mat="lamp_trim", verts=8, radius2=0.147),
        K.cylinder("lp_cap", 0.171, 0.044, (0.7, 0, 2.193), mat="lamp_trim", verts=8),
        K.cylinder("lp_roof", 0.211, 0.15, (0.7, 0, 2.28), mat="lamp_trim", verts=8, radius2=0.042),
        K.ico("lp_drop", 0.056, (0.7, 0, 1.827), 1, "lamp_trim", (1, 1, 1.46)),
    ]
    for i in range(4):
        a = math.tau * i / 4 + math.pi / 4
        points = [(0.7 + r * math.cos(a), r * math.sin(a), z) for r, z in ((0.148, 1.905), (0.155, 2.19))]
        lamp.append(K.tube("lp_rib", points, [0.013, 0.016], "lamp_trim", sides=5))
    for o in accents + lamp:
        K.paint(o, ground=0.0)
    for o in lamp:
        K.paint_wind(o, value=0.15)
    parts += accents + lamp
    return parts


def prop_crate_stack():
    rnd = random.Random(81)
    parts = []
    spots = [(0, 0, 0, 1.0), (1.05, 0.1, 0, 0.9), (0.4, 0.05, 1, 0.85), (-0.9, 0.5, 0, 0.7)]
    for i, (x, y, lvl, s) in enumerate(spots):
        z = 0.5 * s + lvl * 0.95
        c = K.box(f"cr{i}", (s, s, s), (x, y, z), (0, 0, rnd.uniform(-0.3, 0.3)), "wood_old", 0.02)
        parts.append(c)
        for k in (-1, 1):  # slats
            parts.append(K.box(f"cr{i}s{k}", (s * 1.02, 0.08, s * 0.12), (x, y, z + k * s * 0.3), c.rotation_euler, "wood_dark"))
    parts.append(K.box("cr_sack", (0.7, 0.45, 0.35), (-0.2, -0.9, 0.18), (0, 0, 0.5), "cloth", 0.12))
    for o in parts:
        K.paint(o, ground=0.0)
    return parts


def prop_barrel_rot():
    """Three rotting barrels: built upright (bulged staves, iron hoops, sunk lid), then placed; one lies on its side."""
    parts = []
    for i, (x, y, lying, yaw) in enumerate(((0, 0, False, 0.2), (0.95, 0.25, False, 1.1), (0.35, 1.15, True, 0.4))):
        r, h = 0.42, 1.0
        group = []
        b = K.cylinder(f"br{i}", r, h, (0, 0, h / 2), mat="wood_old", verts=18)
        b = K.apply_all(b)
        for v in b.data.vertices:
            f = 1 + 0.13 * (1 - (2 * (v.co.z - h / 2) / h) ** 2)
            v.co.x *= f
            v.co.y *= f
        group.append(b)
        for k in (0.12, 0.88):
            group.append(K.cylinder(f"br{i}h{k}", r * 1.05, 0.06, (0, 0, k * h), mat="iron", verts=18))
        group.append(K.cylinder(f"br{i}lid", r * 0.92, 0.04, (0, 0, h - 0.05), mat="wood_dark", verts=18))
        o = K.join(group, f"barrel{i}")
        m = Matrix.Translation((x, y, r * 1.08 if lying else 0)) @ Matrix.Rotation(yaw, 4, "Z")
        if lying:
            m = m @ Matrix.Rotation(math.radians(90), 4, "X") @ Matrix.Translation((0, 0, -h / 2))
        o.matrix_world = m
        parts.append(o)
    for o in parts:
        K.paint(o, ground=0.0)
    return parts


def prop_anchor():
    parts = [K.tube("an_shank", [(0, 0, 0.1), (0, 0, 1.9)], [0.07, 0.06], "iron", sides=8)]
    arc = [Vector((math.sin(a) * 0.75, 0, 0.75 - math.cos(a) * 0.65)) for a in [(-1 + i / 6) * 1.3 for i in range(13)]]
    parts.append(K.tube("an_arms", arc, [0.06] * 13, "iron", sides=8))
    for s in (-1, 1):
        parts.append(K.ico(f"an_fluke{s}", 1, arc[0 if s < 0 else -1], 1, "iron", (0.18, 0.05, 0.16)))
    parts.append(K.tube("an_stock", [(-0.6, 0, 1.75), (0.6, 0, 1.75)], [0.05, 0.05], "wood_dark", sides=6))
    ring = [Vector((math.cos(a) * 0.16, 0, 2.05 + math.sin(a) * 0.16)) for a in [i / 12 * 2 * math.pi for i in range(13)]]
    parts.append(K.tube("an_ring", ring, [0.03] * 13, "iron", sides=6))
    rope = K.curve_points((0, 0, 2.0), (1.6, 0.6, 0.05), 0.4, 10, 0.05)
    parts.append(K.tube("an_rope", rope, [0.035] * 11, "rope", sides=6))
    for o in parts:
        o.rotation_euler = (0, math.radians(-25), 0) if o.name != "an_rope" else (0, 0, 0)
        K.paint(o, ground=-0.5)
    return parts


def nat_pool():
    """The swamp water sheet: a disc, glossy (reflects the sky) and translucent (the bed shows through, the deep darker)."""
    import bmesh
    # A dense grid clipped to the unit disc (the map scales it to the pond area, ~1.6 m cells at 128 m): the engine's water material moves the vertices with waves, so it needs vertices
    # about every 1.5 m (the shortest wave is 3 m). The rim is snapped onto the circle
    n = 80
    me = bpy.data.meshes.new("pool")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=n, y_segments=n, size=1.0)
    ext = max(max(abs(v.co.x), abs(v.co.y)) for v in bm.verts)
    for v in bm.verts:
        v.co.x /= ext
        v.co.y /= ext
    drop = [f for f in bm.faces if any(v.co.length > 1.05 for v in f.verts)]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    for v in bm.verts:
        if v.co.length > 1.0:
            v.co *= 1.0 / v.co.length
        v.co.z = 0.02
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(me)
    bm.free()
    o = K.new_object("pool", me)
    K.set_material(o, "water")
    o = K.apply_all(o)
    K.paint(o, ground=-1)
    return [o]


# ================================================================ Hermit's Hollow (작집)

def _segments(poly):
    return [(poly[i], poly[(i + 1) % len(poly)]) for i in range(len(poly))]


def _wall_pieces(a, b, openings):
    """Split a wall segment by its openings. Yields (start, end, kind) with kind 'wall' or the opening kind."""
    a, b = Vector(a), Vector(b)
    length = (b - a).length
    d = (b - a) / length
    cuts = sorted(openings, key=lambda o: o[0])
    pos = 0.0
    for c, w, kind in cuts:
        if c - w / 2 > pos:
            yield a + d * pos, a + d * (c - w / 2), "wall"
        yield a + d * (c - w / 2), a + d * (c + w / 2), kind
        pos = c + w / 2
    if pos < length:
        yield a + d * pos, b, "wall"


def _timber_wall(prefix, p0, p1, y0, y1, seed, mat="wood_old", lean=0.0):
    """Vertical board wall (engine 2D points) from height y0 to y1, boards with gaps and a top plate; lean tilts it outward."""
    rnd = random.Random(seed)
    a, b = Vector((p0[0], p0[1])), Vector((p1[0], p1[1]))
    length = (b - a).length
    if length < 0.05:
        return []
    d = (b - a) / length
    n = Vector((d.y, -d.x))
    out = []
    x = 0.0
    while x < length - 0.02:
        w = min(rnd.uniform(0.22, 0.32), length - x)
        c = a + d * (x + w / 2)
        h = (y1 - y0) * rnd.uniform(0.97, 1.0)
        ang = math.atan2(d.y, d.x)
        o = K.box(f"{prefix}_b{len(out)}", (w * 0.94, 0.06, h), (c.x, c.y, y0 + h / 2), (0, 0, ang), mat, 0.006)
        o.rotation_euler = Euler((lean * n.y, lean * n.x, ang))
        out.append(o)
        x += w
    # top and bottom plates
    for y in (y0 + 0.15, y1 - 0.12):
        c = (a + b) / 2
        out.append(K.box(f"{prefix}_plate{y:.1f}", (length + 0.1, 0.14, 0.14), (c.x, c.y, y), (0, 0, math.atan2(d.y, d.x)), "wood_dark"))
    return out


def landmark_hollow():
    rnd = random.Random(101)
    parts = []
    base_h = 1.25  # stone footing course height; timber above, leaning
    # ---- main house walls (stone base all round, timber upper, openings through both)
    for poly, roof_h in ((L.HOLLOW_HOUSE, L.ROOF_H), (L.HOLLOW_DRY, L.ROOF_H - 0.3)):
        for seg in _segments(poly):
            if poly is L.HOLLOW_DRY and seg[0] == L.HOLLOW_SHARED:
                continue  # shared wall with the house
            openings = L.HOLLOW_OPENINGS.get(seg, [])
            for s, e, kind in _wall_pieces(seg[0], seg[1], openings):
                key = f"w{len(parts)}"
                if kind == "wall":
                    parts += K.stone_wall(key, V(s.x, s.y), V(e.x, e.y), base_h, block=(0.5, L.WALL_T, 0.31), seed=len(parts))
                    parts += _timber_wall(key + "t", s, e, base_h, roof_h, seed=len(parts), lean=0.03)
                elif kind == "window":
                    parts += K.stone_wall(key, V(s.x, s.y), V(e.x, e.y), L.SILL_H, block=(0.45, L.WALL_T, 0.25), seed=len(parts))
                    parts += _timber_wall(key + "t", s, e, 2.35, roof_h, seed=len(parts))
                    c = (s + e) / 2
                    d = (e - s).normalized()
                    ang = math.atan2(d.y, d.x)
                    for side in (s, e):  # heavy window posts and a lintel, shutters hanging off one side
                        parts.append(K.box(f"{key}_post{side.x:.1f}", (0.18, 0.5, 2.4), (side.x, side.y, 1.2), (0, 0, ang), "wood_dark", 0.02))
                    parts.append(K.box(f"{key}_lintel", ((e - s).length + 0.5, 0.55, 0.22), (c.x, c.y, 2.42), (0, 0, ang), "wood_dark", 0.02))
                    sh = K.box(f"{key}_shutter", (0.85, 0.06, 1.2), (e.x + d.x * 0.5, e.y + d.y * 0.5 + 0.3, 1.75),
                               (0, 0, ang - 0.4), "wood_red", 0.01)
                    parts.append(sh)
                else:  # door: frame + lintel; the south porch gets a half-open door leaf
                    c = (s + e) / 2
                    d = (e - s).normalized()
                    ang = math.atan2(d.y, d.x)
                    for side in (s, e):
                        parts.append(K.box(f"{key}_jamb{side.x:.1f}{side.y:.1f}", (0.16, 0.55, L.DOOR_H), (side.x, side.y, L.DOOR_H / 2), (0, 0, ang),
                                           "wood_dark", 0.02))
                    parts.append(K.box(f"{key}_lintel", ((e - s).length + 0.4, 0.55, 0.2), (c.x, c.y, L.DOOR_H + 0.1), (0, 0, ang), "wood_dark"))
                    parts += _timber_wall(key + "over", s, e, L.DOOR_H + 0.2, roof_h, seed=len(parts))
                    if seg == (L.HOLLOW_HOUSE[1], L.HOLLOW_HOUSE[2]):
                        leaf = K.box(f"{key}_leaf", (1.5, 0.07, L.DOOR_H - 0.15), (s.x + 0.1, s.y - 0.65, L.DOOR_H / 2), (0, 0, ang - 1.3), "wood_red", 0.01)
                        parts.append(leaf)
    # ---- floors (plank), main house conical thatch roof with a tilted, bent chimney; drying room lean-to roof
    floor_poly = [V(x, z, L.HOUSE_FLOOR) for x, z in L.HOLLOW_HOUSE]
    import bmesh
    me = bpy.data.meshes.new("hollow_floor")
    bm = bmesh.new()
    vs = [bm.verts.new(p) for p in floor_poly]
    bm.faces.new(vs)
    bm.to_mesh(me)
    bm.free()
    fl = K.new_object("hollow_floor", me)
    K.set_material(fl, "wood_dark")
    K.solidify(fl, 0.12)
    parts.append(K.apply_all(fl))
    # roof: a squashed cone over the octagon, thatch layers as stacked, noisy rings (reads as bundled reed)
    cx, cz = 0.0, 0.0
    for i, (r0, r1, y) in enumerate(((6.4, 5.2, L.ROOF_H - 0.1), (5.4, 3.9, L.ROOF_H + 0.8), (4.1, 2.5, L.ROOF_H + 1.7),
                                     (2.7, 1.1, L.ROOF_H + 2.6), (1.3, 0.15, L.ROOF_H + 3.4))):
        r0, r1 = r0 * L.HOLLOW_S, r1 * L.HOLLOW_S
        ring = K.cylinder(f"thatch{i}", r0, 1.15, (cx, -cz, y + 0.5), mat="thatch", verts=40, radius2=r1, cap=False)
        ring.scale = (1.0, 0.8, 1.0)
        K.solidify(ring, 0.28)
        K.subsurf(ring, 1)
        ring = K.apply_all(ring)
        K.displace(ring, 2.5, 0.16, seed=i + 5, octaves=3)
        ring.rotation_euler = (math.radians(rnd.uniform(-2, 2)), math.radians(rnd.uniform(-3, 3)), 0)
        parts.append(ring)
    # moss patches on the roof
    for i in range(14):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(2.0, 5.2) * L.HOLLOW_S
        h = L.ROOF_H + 0.4 + (6.0 * L.HOLLOW_S - r) * 0.62
        parts.append(K.ico(f"roofmoss{i}", 1, (math.cos(a) * r, math.sin(a) * r * 0.8, h), 2, "moss", (rnd.uniform(.5, 1.1), .6, .18)))
    # chimney: stone stack on the west side, bending as it rises
    ch = []
    for k in range(9):
        t = k / 8
        ch.append(Vector((-3.4 * L.HOLLOW_S + t * t * 0.9, 0.6, 1.0 + t * 7.6)))
    chim = K.tube("chimney", ch, [0.55 - 0.15 * (k / 8) for k in range(9)], "stone_dark", sides=8)
    K.subsurf(chim, 1)
    chim = K.apply_all(chim)
    K.displace(chim, 3, 0.06, seed=3)
    parts.append(chim)
    parts.append(K.cylinder("chim_cap", 0.5, 0.25, tuple(ch[-1] + Vector((0, 0, 0.1))), mat="stone", verts=8, radius2=0.35))
    # drying room lean-to roof (planks, sagging)
    dx0, dx1 = L.HOLLOW_DRY[0][0], L.HOLLOW_DRY[1][0]
    for i in range(int((dx1 - dx0 + 0.4) / 0.32)):
        x = dx0 - 0.2 + i * 0.32
        parts.append(K.plank_strip(f"dry_roof{i}", 2 * L.HOLLOW_DRY[2][1] + 1.1, 0.3, 0.05, (x, 0, L.ROOF_H - 0.05), (math.radians(90), math.radians(-14), math.radians(90)),
                                   "wood_bleached", seed=i, sag=0.08, broken=0.1 if i % 5 else 0.35))
    # ---- stone L wall + rotten fence by the barrier gap
    for (a, b) in L.HOLLOW_STONE_WALL:
        parts += K.stone_wall(f"sw{a}", V(*a), V(*b), L.STONE_WALL_H, block=(0.5, 0.55, 0.28), seed=int(a[0] * 7 + b[1]), ruin=0.2)
    # ---- cellar: a stone vault under a sod mound, stair down from the drying room's south door
    c = L.CELLAR
    x0, x1, z0, z1, depth = c["x0"], c["x1"], c["z0"], c["z1"], c["depth"]
    for (a, b) in (((x0, z0), (x1, z0)), ((x1, z0), (x1, z1)), ((x0, z1), (x0, z0))):
        parts += K.stone_wall(f"cel{a}", V(*a, -depth), V(*b, -depth), depth + 0.9, block=(0.5, 0.5, 0.3), seed=int(a[0] * 3 + a[1]))
    # north wall of the vault with the stair opening
    st = L.CELLAR_STAIR
    parts += K.stone_wall("cel_n0", V(x0, z1, -depth), V(st["x0"], z1, -depth), depth + 0.9, block=(0.5, 0.5, 0.3), seed=7)
    parts += K.stone_wall("cel_n1", V(st["x1"], z1, -depth), V(x1, z1, -depth), depth + 0.9, block=(0.5, 0.5, 0.3), seed=8)
    # barrel vault + sod mound (the mound is what you see from the yard)
    mid = V((x0 + x1) / 2, (z0 + z1) / 2, 0.85)
    vault = K.cylinder("cel_vault", (z1 - z0) / 2 + 0.6, (x1 - x0) + 0.6, tuple(mid), (0, math.radians(90), 0), "stone_dark", 24, cap=False)
    vault.scale = (1.0, 1.0, 1.0)
    vault = K.apply_all(vault)
    import bmesh as _bm
    bm = _bm.new()
    bm.from_mesh(vault.data)
    _bm.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < mid.z - 0.05], context="VERTS")
    bm.to_mesh(vault.data)
    bm.free()
    for v in vault.data.vertices:
        v.co.z = mid.z + (v.co.z - mid.z) * 0.55
    K.solidify(vault, 0.35)
    parts.append(K.apply_all(vault))
    # the sod stops at the vault's north wall (the stair stays open to the sky) and keeps only what is above the ground, so the game's
    # mesh collision leaves the cellar and the stair their headroom
    sod = K.ico("cel_sod", 1, tuple(mid + Vector((0, 0, -0.2))), 3, "moss", ((x1 - x0) / 2 + 1.4, (z1 - z0) / 2 + 0.3, 1.9))
    sod = K.apply_all(sod)
    K.displace(sod, 0.9, 0.25, seed=12)
    bm = _bm.new()
    bm.from_mesh(sod.data)
    _bm.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -0.1], context="VERTS")
    bm.to_mesh(sod.data)
    bm.free()
    parts.append(sod)
    # stair: stone steps from ground (z -2) to the cellar floor (z -5)
    steps = 12
    for i in range(steps):
        t = (i + 0.5) / steps
        z = st["z1"] - (st["z1"] - st["z0"]) * t
        y = -depth * t
        parts.append(K.stone_block(f"step{i}", (st["x1"] - st["x0"], (st["z1"] - st["z0"]) / steps + 0.05, 0.3),
                                   tuple(V((st["x0"] + st["x1"]) / 2, z, y - 0.12)), 0, "stone", seed=200 + i, rough=0.08))
    # cellar dressing: shelves of jars, roots hanging through the vault, a lantern
    for i in range(int((x1 - x0 - 0.8) / 0.95)):
        x = x0 + 0.6 + i * 0.95
        parts.append(K.box(f"shelf{i}", (0.85, 0.35, 0.05), tuple(V(x, z0 + 0.3, -depth + 1.2)), mat="wood_dark"))
        for j in range(3):
            parts.append(K.cylinder(f"jar{i}{j}", 0.08, 0.2, tuple(V(x - 0.25 + j * 0.25, z0 + 0.3, -depth + 1.33)), mat="pot", verts=8))
    for i in range(10):
        p = V(rnd.uniform(x0 + 0.5, x1 - 0.5), rnd.uniform(z0 + 0.5, z1 - 0.5), 0.6)
        r = K.tube(f"cel_root{i}", [p, p + Vector((rnd.uniform(-.3, .3), rnd.uniform(-.3, .3), -rnd.uniform(0.6, 1.4)))], [0.06, 0.015], "root", 5)
        parts.append(r)
    parts.append(K.cylinder("cel_lamp", 0.08, 0.2, tuple(V((x0 + x1) / 2, (z0 + z1) / 2, 0.2)), mat="candle_glow", verts=6))
    # ---- yard dressing: porch step, rain barrel, herb pots, a hanging lantern at the north window
    door_x = L.HOLLOW_HOUSE[1][0] + 2.4 * L.HOLLOW_S
    parts.append(K.stone_block("porch", (L.DOOR_W + 0.4, 1.0, 0.22), tuple(V(door_x, L.HOLLOW_HOUSE[1][1] - 0.7, 0.08)), 0, "stone", seed=300, rough=0.1))
    parts += [o for o in prop_barrel_rot()[:3]]
    for o in parts[-3:]:
        o.location += V(-4.6 * L.HOLLOW_S, -3.6 * L.HOLLOW_S - 0.3)
    for i in range(5):
        px = L.HOLLOW_DRY[1][0] + 0.5
        parts.append(K.cylinder(f"pot{i}", 0.22, 0.35, tuple(V(px, -3.3 + i * 0.55, 0.17)), mat="pot", verts=10, radius2=0.28))
        parts.append(K.ico(f"pot_herb{i}", 1, tuple(V(px, -3.3 + i * 0.55, 0.45)), 1, "herbs", (0.25, 0.25, 0.2)))
    lamp = prop_lantern_post()
    for o in lamp:
        o.location += V(4.2 * L.HOLLOW_S, 4.6 * L.HOLLOW_S)
    parts += lamp
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.9, seed=1)
    return parts


# ================================================================ Glasswake (stranded greenhouse river-ship)

def landmark_glasswake():
    rnd = random.Random(201)
    S = L.SHIP
    parts = []
    hull = K.hull_mesh("gw_hull", S["length"], S["beam"], S["depth"], sections=64, ring=30, sheer=0.7, bow_sharp=1.2, transom=0.55,
                       mat="wood_old", plank_rows=12, seed=201)
    # notches in the raised stern and bow where the gangplanks come aboard (the hull rises 0.7 m above the deck at its ends)
    for R in (L.SHIP_RAMP, L.SHIP_BOW_RAMP):
        lo, hi = (-99.0, R["x1"] + 0.1) if R["x1"] < 0 else (R["x1"] - 0.1, 99.0)
        K.cut_faces(hull, lambda c: lo < c.x < hi and abs(c.y - R["z"]) < R["width"] / 2 + 0.05 and c.z > S["depth"] - 0.05)
    parts.append(hull)
    # hull damage: a few planks torn on the port bow, barnacle-ish growth line
    for i in range(8):
        x = rnd.uniform(4, 9)
        parts.append(K.plank_strip(f"gw_torn{i}", rnd.uniform(1.0, 2.2), 0.25, 0.05, (x, -S["beam"] * 0.47, rnd.uniform(0.6, 1.8)),
                                   (math.radians(rnd.uniform(60, 120)), 0, math.radians(rnd.uniform(-20, 20))), "wood_dark", seed=i))
    # deck planks
    deck_z = S["depth"] + 0.05
    n = int(S["length"] * 0.86 / 0.3)
    for i in range(n):
        x = -S["length"] * 0.45 + i * 0.3
        t = (x / S["length"]) + 0.5
        if t > 0.55:
            w = (1 - ((t - 0.55) / 0.45) ** 1.9) * S["beam"] * 0.5
        else:
            w = S["beam"] * 0.5 * (1 - 0.45 * ((0.55 - t) / 0.55) ** 3)
        if w < 0.3:
            continue
        broken = 0.5 if 0.65 < t < 0.75 and i % 3 == 0 else 0.03
        pz = deck_z + S["sheer"] * (2 * t - 1) ** 2 * 0.15 if "sheer" in S else deck_z
        parts.append(K.plank_strip(f"gw_deck{i}", 2 * w - 0.25, 0.28, 0.06, (x, 0, pz), (0, 0, math.radians(90)), "wood_bleached", seed=i,
                                   broken=broken))
        # a dark sub-floor under the planks, as wide as the spacing: the gaps still show, but feet and rays don't fall through them
        parts.append(K.box(f"gw_subdeck{i}", (0.31, 2 * w - 0.25, 0.02), (x, 0, pz - 0.035), mat="wood_dark"))
    # rails: posts + a top rail on both sides
    for side in (-1, 1):
        posts = []
        for i in range(16):
            x = -S["length"] * 0.42 + i * S["length"] * 0.8 / 15
            t = x / S["length"] + 0.5
            w = S["beam"] * 0.47 * (1 - max(0, (t - 0.6) / 0.4) ** 1.8)
            p = Vector((x, side * w, deck_z + 0.55))
            posts.append(p)
            parts.append(K.cylinder(f"gw_rp{side}{i}", 0.05, 1.0, tuple(p), mat="wood_dark", verts=6))
        parts.append(K.tube(f"gw_rail{side}", [p + Vector((0, 0, 0.5)) for p in posts], [0.05] * len(posts), "wood_dark", sides=6))
    # greenhouse: iron ribs (arches) along the deck, glass panes between, some missing
    G = L.SHIP_GREENHOUSE
    ribs = 7
    for i in range(ribs):
        x = G["x0"] + (G["x1"] - G["x0"]) * i / (ribs - 1)
        pts = [Vector((x, -G["half_w"], deck_z))] + [Vector((x, -math.cos(a) * G["half_w"], deck_z + 1.6 + math.sin(a) * 1.4))
                                                      for a in [j / 10 * math.pi for j in range(11)]] + [Vector((x, G["half_w"], deck_z))]
        parts.append(K.tube(f"gw_rib{i}", pts, [0.07] * len(pts), "iron", sides=6))
        if i < ribs - 1:
            x2 = G["x0"] + (G["x1"] - G["x0"]) * (i + 1) / (ribs - 1)
            for j in range(len(pts) - 1):
                if rnd.random() < 0.18:
                    continue  # broken pane
                bay = (x + x2) / 2
                if any(abs(bay - wx) < 0.1 and side * pts[j].y > 0 and min(pts[j].z, pts[j + 1].z) < deck_z + 2.3
                       for wx, side, _ in L.SHIP_SIDE_WINDOWS):
                    continue  # the side window's opening
                a, b = pts[j], pts[j + 1]
                mid = (a + b) / 2
                mid.x = (x + x2) / 2
                ang = math.atan2(b.z - a.z, b.y - a.y)
                pane = K.box(f"gw_pane{i}_{j}", ((x2 - x) * 0.96, (b - a).length * 0.96, 0.03), tuple(mid), (ang, 0, 0), "glass")
                parts.append(pane)
    # ridge beam and plant beds inside (overgrown: vines and leaf clumps bursting through the broken panes)
    parts.append(K.tube("gw_ridge", [(G["x0"] - 0.3, 0, deck_z + 3.0), (G["x1"] + 0.3, 0, deck_z + 3.0)], [0.08, 0.08], "iron", sides=6))
    for side in (-1, 1):
        gap = [wx for wx, s, _ in L.SHIP_SIDE_WINDOWS if s == side]  # the bed stops either side of that side's window
        spans = [(G["x0"] + 0.2, gap[0] - 0.9), (gap[0] + 0.9, G["x1"] - 0.2)] if gap else [(G["x0"] + 0.2, G["x1"] - 0.2)]
        for b0, b1 in spans:
            parts.append(K.box(f"gw_bed{side}{b0:.1f}", (b1 - b0, 0.8, 0.5), ((b0 + b1) / 2, side * (G["half_w"] - 0.5), deck_z + 0.25),
                               mat="wood_red", bev=0.02))
        for k in range(7):
            p = Vector((G["x0"] + 0.5 + k * (G["x1"] - G["x0"] - 1) / 6, side * (G["half_w"] - 0.5), deck_z + 0.7))
            if gap and abs(p.x - gap[0]) < 1.0:
                continue
            pad = leaf_pad(f"gw_plant{side}{k}", p, rnd.uniform(0.5, 0.9), rnd, "leaves", flat=0.9, subdiv=2)
            K.paint(pad, ground=-10, wind="height")
            parts.append(pad)
    for k in range(9):  # vines draped over the arches
        a = Vector((rnd.uniform(G["x0"], G["x1"]), rnd.uniform(-1.5, 1.5), deck_z + 2.9))
        s = K.ribbon(f"gw_vine{k}", a, rnd.uniform(1.5, 3.0), 0.3, 10, 0.4, "leaves_willow", seed=k)
        K.hanging_wind(s, a.z)
        parts.append(s)
    # still: a copper/brass distillation tower and a bent iron chimney aft of the greenhouse
    tx, ty = L.SHIP_STILL
    parts.append(K.cylinder("gw_still", 0.9, 2.2, (tx, ty, deck_z + 1.1), mat="brass", verts=24))
    parts.append(K.ico("gw_still_dome", 0.9, (tx, ty, deck_z + 2.2), 3, "brass", (1, 1, 0.7)))
    coil = [Vector((tx + math.cos(a) * 1.15, ty + math.sin(a) * 1.15, deck_z + 0.4 + a * 0.12)) for a in [i * 0.35 for i in range(48)]]
    parts.append(K.tube("gw_coil", coil, [0.05] * len(coil), "brass", sides=6))
    chim = [Vector((tx - 2.2, ty + 0.4, deck_z)), Vector((tx - 2.2, ty + 0.4, deck_z + 3.5)), Vector((tx - 2.0, ty + 0.4, deck_z + 5.5)),
            Vector((tx - 1.2, ty + 0.3, deck_z + 6.8))]
    parts.append(K.tube("gw_chimney", chim, [0.45, 0.42, 0.4, 0.38], "iron", sides=14))
    parts.append(K.cylinder("gw_chim_top", 0.6, 0.35, tuple(chim[-1]), mat="iron", verts=14, radius2=0.42))
    # pump wheel at the stern quarter (a paddle-less water wheel feeding the greenhouse)
    wc = Vector((-S["length"] * 0.36, -S["beam"] * 0.62, 1.7))
    rim = [wc + Vector((math.cos(a) * 1.7, 0, math.sin(a) * 1.7)) for a in [i / 32 * 2 * math.pi for i in range(33)]]
    parts.append(K.tube("gw_wheel", rim, [0.09] * 33, "wood_dark", sides=6))
    for i in range(8):
        a = i / 8 * 2 * math.pi
        parts.append(K.tube(f"gw_spoke{i}", [wc, wc + Vector((math.cos(a) * 1.7, 0, math.sin(a) * 1.7))], [0.06, 0.05], "wood_dark", sides=5))
        parts.append(K.box(f"gw_bucket{i}", (0.5, 0.45, 0.35), tuple(wc + Vector((math.cos(a) * 1.75, 0, math.sin(a) * 1.75))), (0, -a, 0), "wood_old"))
    parts.append(K.tube("gw_axle", [wc + Vector((0, -0.3, 0)), wc + Vector((0, 0.9, 0))], [0.12, 0.12], "iron", sides=8))
    # mooring ropes into the mud, a lantern on the bow
    for i, (a, b) in enumerate((((S["length"] * 0.42, 0, deck_z + 0.6), (S["length"] * 0.62, 2.5, 0)),
                                ((-S["length"] * 0.45, 2.5, deck_z + 0.5), (-S["length"] * 0.6, 5.5, 0)))):
        parts.append(K.tube(f"gw_rope{i}", K.curve_points(a, b, 0.6, 12, 0.02), [0.04] * 13, "rope", sides=6))
    lp = prop_lantern_post()
    for o in lp:
        o.location += Vector((S["length"] * 0.38, 0, deck_z))
    parts += lp
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=S["sink"], moss_line=1.0, wet_line=0.7)
    # the whole ship rolls a little and sinks into the mud
    for o in parts:
        o.matrix_world = Matrix.Translation((0, 0, -S["sink"])) @ Matrix.Rotation(math.radians(S["roll"]), 4, "X") @ o.matrix_world
    # gangplanks from the banks to the stern and bow decks (the collision ramps in make_moonmire.py use the same lines)
    for g, R in enumerate((L.SHIP_RAMP, L.SHIP_BOW_RAMP)):
        n = int(abs(R["x1"] - R["x0"]) / 0.36)
        for i in range(n):
            t = (i + 0.5) / n
            x = R["x0"] + (R["x1"] - R["x0"]) * t
            y = R["bank"] + (L.SHIP_DECK_Y - R["bank"]) * t - 0.04
            p = K.plank_strip(f"gw_gang{g}_{i}", R["width"], 0.33, 0.06, tuple(V(x, R["z"], y)), (0, 0, math.radians(90)), "wood_bleached",
                              seed=900 + 50 * g + i, broken=0.4 if i == 13 else 0.0)
            K.paint(p, ground=R["bank"])
            parts.append(p)
        # a sub-floor under the gaps, like the deck's
        mid, ln = (R["x0"] + R["x1"]) / 2, abs(R["x1"] - R["x0"])
        pitch = math.atan((L.SHIP_DECK_Y - R["bank"]) / (R["x1"] - R["x0"]))  # rise along +x
        parts.append(K.box(f"gw_gang{g}_sub", (math.hypot(ln, L.SHIP_DECK_Y - R["bank"]), R["width"] - 0.1, 0.02),
                           tuple(V(mid, R["z"], (R["bank"] + L.SHIP_DECK_Y) / 2 - 0.075)), (0, -pitch, 0), "wood_dark"))
        for side in (-1, 1):
            z = R["z"] + side * R["width"] / 2
            rail = K.tube(f"gw_gang{g}_rope{side}", K.curve_points(V(R["x0"], z, R["bank"] + 1.0), V(R["x1"], z, L.SHIP_DECK_Y + 1.0), 0.3, 10),
                          [0.03] * 11, "rope", 5)
            K.paint(rail, ground=-5)
            parts.append(rail)
    return parts


# ================================================================ Salt store (stilt pantry)

def landmark_salt_store():
    rnd = random.Random(301)
    S = L.SALT
    w, d, sh = S["w"], S["d"], S["stilt_h"]
    parts = []
    fy = sh + S["floor_t"]
    for i in range(S["cols"]):
        for j in range(S["rows"]):
            x = -w / 2 + 0.3 + i * (w - 0.6) / (S["cols"] - 1)
            z = -d / 2 + 0.3 + j * (d - 0.6) / (S["rows"] - 1)
            p = V(x, z)
            st = K.cylinder(f"st{i}{j}", 0.16, sh + 0.6, (p.x, p.y, (sh + 0.6) / 2 - 0.3), (rnd.uniform(-.04, .04), rnd.uniform(-.04, .04), 0),
                            "wood_dark", 10)
            st = K.apply_all(st)
            K.displace(st, 3, 0.02, seed=i * 9 + j)
            parts.append(st)
    # cross braces under the floor (the jungle gym: they're visual, collision is the stilts)
    for i in range(S["cols"] - 1):
        x0 = -w / 2 + 0.3 + i * (w - 0.6) / (S["cols"] - 1)
        x1 = -w / 2 + 0.3 + (i + 1) * (w - 0.6) / (S["cols"] - 1)
        for z in (-d / 2 + 0.3, d / 2 - 0.3):
            parts.append(K.tube(f"br{i}{z}", [V(x0, z, sh - 0.2), V(x1, z, 1.6)], [0.06, 0.06], "wood_old", sides=5))
    parts.append(K.box("floor", (w + 0.4, d + 0.4, S["floor_t"]), (0, 0, sh + S["floor_t"] / 2), mat="wood_dark", bev=0.03))
    # walls: board walls with a door on the north porch and a window on the west
    hw, hd, wall_h = L.SALT_HOUSE
    corners = [(-hw, -hd), (hw, -hd), (hw, hd), (-hw, hd)]
    open_map = {((hw, -hd), (hw, hd)): [(L.SALT_DOOR[0], L.SALT_DOOR[1], "door")], ((-hw, hd), (-hw, -hd)): [(L.SALT_WINDOW[0], L.SALT_WINDOW[1], "window")]}
    for seg in _segments(corners):
        for s, e, kind in _wall_pieces(seg[0], seg[1], open_map.get(seg, [])):
            if kind == "wall":
                parts += _timber_wall(f"sw{len(parts)}", s, e, fy, fy + wall_h, seed=len(parts), mat="wood_old")
            else:
                low = fy + (L.SILL_H if kind == "window" else 0.0)
                top = fy + (2.2 if kind == "window" else L.DOOR_H)
                parts += _timber_wall(f"sw{len(parts)}", s, e, top, fy + wall_h, seed=len(parts), mat="wood_old")
                if kind == "window":
                    parts += _timber_wall(f"sw{len(parts)}", s, e, fy, low, seed=len(parts), mat="wood_old")
    # sagging gable roof (two plank planes bowed in the middle) with salt crust streaks
    for side in (-1, 1):
        for i in range(int(w / 0.35)):
            x = -w / 2 - 0.4 + i * 0.35
            sag = 0.25 * math.sin(math.pi * i / int(w / 0.35))
            o = K.plank_strip(f"roof{side}{i}", d / 2 + 1.2, 0.34, 0.05, (x, side * (d / 4 + 0.3), fy + wall_h + 1.0 - sag),
                              (side * math.radians(-28), 0, math.radians(90)), "wood_bleached", seed=i * 3 + side, broken=0.15 if i % 7 else 0.5)
            o.rotation_euler = (side * math.radians(28), 0, math.radians(90))
            o.rotation_euler = Euler((0, 0, 0))
            o.matrix_world = Matrix.Translation((x, side * (d / 4 + 0.35), fy + wall_h + 0.95 - sag)) @ Matrix.Rotation(side * math.radians(-30), 4, "X") @ \
                Matrix.Rotation(math.radians(90), 4, "Z")
            parts.append(o)
    # salt sacks and crusted barrels on the porch, a hoist beam over the door
    for i in range(6):
        parts.append(K.box(f"sack{i}", (0.6, 0.4, 0.4), tuple(V(rnd.uniform(-hw, hw), hd + 0.9, fy + 0.2)), (0, 0, rnd.uniform(0, 3)), "salt", 0.14))
    parts.append(K.box("hoist", (0.2, 2.4, 0.2), tuple(V(hw - 1.5, hd + 0.8, fy + wall_h + 0.3)), mat="wood_dark"))
    parts.append(K.tube("hoist_rope", [V(hw - 1.5, hd + 1.8, fy + wall_h + 0.2), V(hw - 1.5, hd + 1.8, 1.2)], [0.03, 0.03], "rope", sides=5))
    # stair along the east side: south (ground) -> north (porch)
    stc = L.SALT_STAIR
    steps = 12
    for i in range(steps):
        t = (i + 0.5) / steps
        z = stc["z0"] + (stc["z1"] - stc["z0"]) * t
        parts.append(K.plank_strip(f"step{i}", stc["w"], 0.34, 0.07, tuple(V(stc["x"], z, fy * t)), (0, 0, 0), "wood_old", seed=40 + i,
                                   broken=0.3 if i == 5 else 0.0))
    n_land = 6
    for i in range(n_land):  # the landing: level with the deck
        z = stc["z1"] + (stc["top"] - stc["z1"]) * (i + 0.5) / n_land
        parts.append(K.plank_strip(f"landing{i}", stc["w"], (stc["top"] - stc["z1"]) / n_land + 0.02, 0.07, tuple(V(stc["x"], z, fy - 0.035)),
                                   (0, 0, 0), "wood_old", seed=60 + i))
    rx = stc["x"] + stc["w"] / 2 - 0.05
    parts.append(K.tube("stair_rail", [V(rx, stc["z0"], 1.0), V(rx, stc["z1"], fy + 1.0), V(rx, stc["top"], fy + 1.0)], [0.04, 0.04, 0.04],
                        "wood_dark", 5))
    # a sluice gate in the drained ditch to the south
    for x in (-1.2, 1.2):
        parts.append(K.box(f"sluice_p{x}", (0.3, 0.3, 2.2), tuple(V(x, -d / 2 - 3.0, 0.6)), mat="wood_dark"))
    parts.append(K.box("sluice_gate", (2.2, 0.15, 1.2), tuple(V(0, -d / 2 - 3.0, 0.4)), mat="wood_old", bev=0.02))
    parts.append(K.cylinder("sluice_wheel", 0.4, 0.08, tuple(V(0, -d / 2 - 3.0, 1.9)), (math.radians(90), 0, 0), "iron", 16))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.8)
    return parts


# ================================================================ old dock

def landmark_dock():
    rnd = random.Random(401)
    D = L.DOCK
    parts = []
    ln, wd, dy = D["length"], D["width"], D["deck_y"]
    for i in range(int(ln / 2.0) + 1):
        x = i * 2.0
        for z in (-wd / 2, wd / 2):
            p = V(x, z)
            parts.append(K.cylinder(f"post{i}{z}", 0.15, dy + 1.4, (p.x, p.y, (dy + 1.4) / 2 - 0.6), (rnd.uniform(-.06, .06), rnd.uniform(-.06, .06), 0),
                                    "wood_dark", 8))
    for i in range(int(ln / 0.32)):
        x = i * 0.32
        if rnd.random() < 0.06:
            continue
        p = V(x, 0, dy)
        parts.append(K.plank_strip(f"plank{i}", wd + rnd.uniform(-0.1, 0.2), 0.3, 0.06, tuple(p), (0, 0, math.radians(90) + rnd.uniform(-.03, .03)),
                                   "wood_bleached", seed=i, sag=0.02, broken=0.6 if rnd.random() < 0.08 else 0.0))
    # a dark sub-floor under the planks (see landmark_glasswake): the gaps and missing planks show, but nothing falls through them
    parts.append(K.box("dock_subfloor", (ln, wd - 0.1, 0.02), tuple(V(ln / 2 - 0.16, 0, dy - 0.045)), mat="wood_dark"))
    # boathouse on the dock's side
    hx, hz, hw, hd = D["house"]
    corners = [(hx - hw / 2, hz - hd / 2), (hx + hw / 2, hz - hd / 2), (hx + hw / 2, hz + hd / 2), (hx - hw / 2, hz + hd / 2)]
    openings = {(corners[0], corners[1]): [(hw / 2, L.DOOR_W, "door")], (corners[2], corners[3]): [(hw / 2, L.DOCK_WINDOW_W, "window")]}
    for seg in _segments(corners):
        for s, e, kind in _wall_pieces(seg[0], seg[1], openings.get(seg, [])):
            if kind == "wall":
                parts += _timber_wall(f"bh{len(parts)}", s, e, 0.0, L.ROOF_H, seed=len(parts), mat="wood_red", lean=0.02)
            elif kind == "window":
                parts += _timber_wall(f"bh{len(parts)}", s, e, 0.0, L.SILL_H, seed=len(parts), mat="wood_red")
                parts += _timber_wall(f"bh{len(parts)}", s, e, 2.2, L.ROOF_H, seed=len(parts), mat="wood_red")
            else:
                parts += _timber_wall(f"bh{len(parts)}", s, e, L.DOOR_H, L.ROOF_H, seed=len(parts), mat="wood_red")
    for side in (-1, 1):
        for i in range(int(hw / 0.33) + 2):
            x = hx - hw / 2 - 0.3 + i * 0.33
            o = K.plank_strip(f"bhroof{side}{i}", hd / 2 + 0.8, 0.32, 0.05, (0, 0, 0), (0, 0, 0), "wood_dark", seed=i + side * 50)
            o.matrix_world = Matrix.Translation((x, hz + side * (hd / 4 + 0.2), L.ROOF_H + 0.55)) @ Matrix.Rotation(side * math.radians(-27), 4, "X") @ \
                Matrix.Rotation(math.radians(90), 4, "Z")
            parts.append(o)
    # crane: A-frame derrick at the dock end with a boom, rope, and a hanging net of crates
    ex = ln - 1.0
    for z in (-1.0, 1.0):
        parts.append(K.tube(f"crane_leg{z}", [V(ex, z, dy), V(ex - 0.6, 0, dy + 4.2)], [0.12, 0.1], "wood_dark", sides=8))
    parts.append(K.tube("crane_boom", [V(ex - 0.6, 0, dy + 4.2), V(ex + 3.2, 0, dy + 5.0)], [0.1, 0.07], "wood_dark", sides=8))
    parts.append(K.tube("crane_rope", [V(ex + 3.1, 0, dy + 4.95), V(ex + 3.1, 0, dy + 1.4)], [0.025, 0.025], "rope", sides=5))
    parts.append(K.box("crane_load", (0.8, 0.8, 0.8), tuple(V(ex + 3.1, 0, dy + 1.0)), (0, 0, 0.4), "wood_old", 0.03))
    parts.append(K.tube("crane_stay", [V(ex - 0.6, 0, dy + 4.2), V(ex - 4.0, 0, dy)], [0.025, 0.025], "rope", sides=5))
    # a small skiff tied alongside, half sunk
    sk = boat("sk", 4.5, 1.5, 0.7, seed=405)
    skj = K.join(sk, "skiff")
    skj.matrix_world = Matrix.Translation(V(5.0, -wd / 2 - 1.3, -0.35)) @ Matrix.Rotation(math.radians(-8), 4, "X") @ Matrix.Rotation(0.1, 4, "Z")
    parts.append(skj)
    parts.append(K.tube("sk_rope", K.curve_points(V(3.0, -wd / 2, dy + 0.1), V(4.2, -wd / 2 - 1.0, 0.3), 0.25, 8), [0.03] * 9, "rope", 5))
    lp = prop_lantern_post()
    for o in lp:
        o.location += V(ln - 0.4, wd / 2 - 0.2, dy)
    parts += lp
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.7, wet_line=0.5)
    return parts


# ================================================================ mother willow

def landmark_mother_willow():
    rnd = random.Random(501)
    parts = []
    # braided trunk: five strands twisting around a hollow core; at the base they part into a cave you can see into
    strands = 5
    H = 9.0
    for k in range(strands):
        pts, radii = [], []
        for i in range(19):
            t = i / 18
            a = 2 * math.pi * k / strands + t * 1.6
            spread = 2.4 * (1 - t) ** 2 + 0.9
            pts.append(Vector((math.cos(a) * spread, math.sin(a) * spread, -0.3 + t * H)))
            radii.append(0.75 * (1 - 0.35 * t) + 0.25 * (1 - t) ** 3)
        tr = K.tube(f"mw_strand{k}", pts, radii, "bark", sides=16)
        K.subsurf(tr, 1)
        tr = K.apply_all(tr)
        K.bark_detail(tr, 0.09, seed=k)
        parts.append(tr)
    # buttress roots: big, writhing, half buried
    for k in range(7):
        a = 2 * math.pi * k / 7 + rnd.uniform(-0.2, 0.2)
        ln = rnd.uniform(5.5, 8.0)
        pts = [Vector((math.cos(a) * (2.2 + ln * t), math.sin(a) * (2.2 + ln * t), 1.6 * (1 - t) ** 1.5 - 0.3 + math.sin(t * 9) * 0.15))
               for t in [i / 10 for i in range(11)]]
        r = [0.85 * (1 - 0.8 * i / 10) + 0.08 for i in range(11)]
        root = K.tube(f"mw_root{k}", pts, r, "root", sides=12)
        K.subsurf(root, 1)
        root = K.apply_all(root)
        K.bark_detail(root, 0.06, seed=k + 20)
        parts.append(root)
    # crown: arching limbs; from each, long drooping strands of willow leaves and hanging moss
    top = Vector((0, 0, H - 0.5))
    anchors = []
    for k in range(11):
        a = 2 * math.pi * k / 11 + rnd.uniform(-0.15, 0.15)
        reach = rnd.uniform(6.0, 9.5)
        rise = rnd.uniform(2.0, 4.0)
        pts = []
        for i in range(9):
            t = i / 8
            pts.append(top + Vector((math.cos(a) * reach * t, math.sin(a) * reach * t, rise * math.sin(t * math.pi * 0.85) - t * t * 1.5)))
        limb = K.tube(f"mw_limb{k}", pts, [0.55 * (1 - 0.85 * i / 8) + 0.05 for i in range(9)], "bark", sides=10)
        K.subsurf(limb, 1)
        limb = K.apply_all(limb)
        parts.append(limb)
        anchors += pts[3:]
        for j in range(2):  # leaf masses along the limb
            p = pts[5 + j * 2]
            pad = leaf_pad(f"mw_pad{k}{j}", p + Vector((0, 0, 0.4)), rnd.uniform(1.4, 2.2), rnd, "leaves_willow", flat=0.5)
            K.paint(pad, ground=-50, wind="height")
            parts.append(pad)
    crown = leaf_pad("mw_crown", top + Vector((0, 0, 1.8)), 4.0, rnd, "leaves_willow", flat=0.45)
    K.paint(crown, ground=-50, wind="height")
    parts.append(crown)
    for i in range(240):
        a = rnd.choice(anchors) + Vector((rnd.uniform(-.5, .5), rnd.uniform(-.5, .5), -0.1))
        s = K.ribbon(f"mw_leafstr{i}", a, rnd.uniform(2.5, max(2.6, a.z - 0.6)), rnd.uniform(0.25, 0.45), 12, rnd.uniform(0.2, 0.8),
                     "leaves_willow" if i % 3 else "hanging_moss", seed=i, sway=0.25)
        K.hanging_wind(s, a.z)
        parts.append(s)
    # offerings at the cave mouth: candles, a ring of stones, glowing fungus on the roots
    for i in range(7):
        a = -math.pi / 2 + (i - 3) * 0.22
        parts.append(K.cylinder(f"mw_candle{i}", 0.05, rnd.uniform(0.15, 0.3), (math.cos(a) * 2.9, math.sin(a) * 2.9, 0.1), mat="candle_glow", verts=6))
    for i in range(12):
        a = 2 * math.pi * i / 12
        parts.append(K.stone_block(f"mw_ring{i}", (0.4, 0.35, 0.25), (math.cos(a) * 4.2, math.sin(a) * 4.2, 0.08), a, "stone", seed=600 + i))
    fung = mushrooms(507)
    for o in fung:
        o.location += Vector((2.6, -2.2, 0.1))
    parts += fung
    parts += knees("mw", rnd, 14, 5.0, 10.0)
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=1.2)
    return parts


# ================================================================ terrain layers model (the material's 4 textures)

def terrain_layers():
    """Four tiny quads, one per material, each material's base color = a ground layer texture (make_ground_layers.py).
    The terrain object's `layers` field points at this file; the engine takes the first four materials' base color textures."""
    parts = []
    for i, name in enumerate(("mud", "moss", "wetmud", "roots")):
        me = bpy.data.meshes.new(f"layer_{name}")
        me.from_pydata([(i, 0, 0), (i + 0.9, 0, 0), (i + 0.9, 0.9, 0), (i, 0.9, 0)], [], [(0, 1, 2, 3)])
        me.uv_layers.new(name="UVMap")
        o = K.new_object(f"layer_{name}", me)
        m = bpy.data.materials.new(f"ground_{name}")
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        tex = m.node_tree.nodes.new("ShaderNodeTexImage")
        path = os.path.join(ROOT, "assets", "textures", "swamp", f"ground_{name}.png")
        tex.image = bpy.data.images.load(path)
        m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = (0.92, 0.95, 0.3, 0.85)[i]
        o.data.materials.append(m)
        parts.append(o)
    return parts


# ================================================================ export + preview

def tile_gym():
    """A jungle gym of old plank fences: posts every 1.5 m, boards nailed across, a window gap in the long wall (the sill is the game's
    window), a barrier gap between the short wall and a stub."""
    rnd = random.Random(621)
    parts = []
    wx, wz, ww = L.GYM_WINDOW
    for k, (a, b) in enumerate(L.GYM_WALLS):
        pa, pb = Vector(a), Vector(b)
        pieces = [(pa, pb)]
        if k == 0:  # cut the window gap
            pieces = [(pa, Vector((wx - ww / 2, wz))), (Vector((wx + ww / 2, wz)), pb)]
        for i, (s, e) in enumerate(pieces):
            parts += _timber_wall(f"gym{k}_{i}", s, e, 0.0, L.GYM_WALL_H, seed=k * 10 + i, mat="wood_old", lean=0.01)
            n = max(1, int((e - s).length / 1.5))
            for j in range(n + 1):
                p = s + (e - s) * (j / n)
                parts.append(K.cylinder(f"gym_post{k}{i}{j}", 0.12, L.GYM_WALL_H + 0.3, (p.x, p.y, (L.GYM_WALL_H + 0.3) / 2 - 0.15),
                                        (rnd.uniform(-.04, .04), rnd.uniform(-.04, .04), 0), "wood_dark", 8))
    for i in range(5):  # moss and mushrooms at the foot
        a, b = L.GYM_WALLS[i % 3]
        t = rnd.random()
        p = Vector(a) + (Vector(b) - Vector(a)) * t
        parts.append(K.ico(f"gym_moss{i}", 1, (p.x + rnd.uniform(-.3, .3), p.y + rnd.uniform(-.3, .3), 0.05), 2, "moss", (0.5, 0.4, 0.15)))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.7)
    return parts


# ================================================================ swamp window sill and barrier (a 1 m box, thin side z: the game scales
# them to each window and barrier, view/Draw.cpp; the scene names them per object)

def swamp_window():
    """A mossy log lying across the gap, worn pale on top where people vault, root stubs at the ends."""
    rnd = random.Random(611)
    parts = []
    log = K.cylinder("sill_log", 0.44, 1.0, (0, 0, -0.06), (0, math.radians(90), 0), "bark", 16)
    log = K.apply_all(log)
    K.displace(log, 4, 0.025, seed=3)
    parts.append(log)
    for x in (-0.5, 0.5):  # cut ends: pale rings
        parts.append(K.cylinder(f"sill_end{x}", 0.4, 0.02, (x, 0, -0.06), (0, math.radians(90), 0), "wood_bleached", 16))
    for i, (x, w) in enumerate(((-0.36, 0.2), (0.38, 0.18), (-0.1, 0.1))):  # moss on the shoulders; the middle stays bare and worn
        parts.append(K.ico(f"sill_moss{i}", 1, (x, rnd.uniform(-0.1, 0.1), 0.3), 2, "moss", (w, 0.34, 0.1)))
    parts.append(K.cylinder("sill_worn", 0.445, 0.4, (0.05, 0, -0.058), (0, math.radians(90), 0), "wood_bleached", 16))
    for i, x in enumerate((-0.42, -0.3, 0.33, 0.45)):
        side = -1 if i % 2 else 1
        p0 = Vector((x, side * 0.3, -0.1))
        parts.append(K.tube(f"sill_root{i}", [p0, p0 + Vector((rnd.uniform(-.1, .1), side * 0.14, -0.22)), p0 + Vector((0, side * 0.2, -0.4))],
                            [0.06, 0.04, 0.02], "root", 6))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=-0.5, moss_line=0.2, wet_line=-0.3)
    return parts


def swamp_barrier():
    """Two crooked willow posts and a hurdle of woven withies with the barrier's violet glow through the weave, a reed bundle on top."""
    rnd = random.Random(613)
    parts = []
    for side in (-1, 1):
        x = side * 0.45
        parts.append(K.tube(f"bar_post{side}", [Vector((x, 0, -0.5)), Vector((x + side * 0.02, 0.01, 0.0)), Vector((x - side * 0.01, -0.01, 0.5))],
                            [0.06, 0.05, 0.045], "bark", 8))
    parts.append(K.box("bar_glow", (0.86, 0.01, 0.86), (0, 0, -0.04), mat="barrier_glow"))
    rows = 13
    for r in range(rows):  # withies over and under the stakes, alternating each row, the glow showing between the rows
        z = -0.44 + r * 0.07
        pts = []
        for k in range(17):
            x = -0.47 + k * 0.94 / 16
            pts.append(Vector((x, 0.035 * math.sin(math.pi * (k / 4 + r)), z + rnd.uniform(-0.006, 0.006))))
        parts.append(K.tube(f"bar_withy{r}", pts, [0.02] * len(pts), "wood_old", 6))
    for k in range(3):  # upright stakes the withies weave through
        x = -0.24 + k * 0.24
        parts.append(K.cylinder(f"bar_stake{k}", 0.025, 0.92, (x, 0, -0.04), mat="bark", verts=6))
    reed = K.cylinder("bar_reeds", 0.045, 1.0, (0, 0, 0.47), (0, math.radians(90), 0), "thatch", 10)
    parts.append(reed)
    for i, (x0, z0, x1, z1) in enumerate(((-0.3, -0.25, -0.3, 0.2), (-0.05, -0.2, 0.08, 0.25), (0.2, -0.2, 0.32, 0.05), (0.32, 0.05, 0.2, 0.25))):
        for face in (-1, 1):  # glowing rune strokes on both faces, over the weave
            parts.append(K.tube(f"bar_rune{i}{face}", [Vector((x0, face * 0.062, z0)), Vector((x1, face * 0.062, z1))], [0.016, 0.016], "barrier_glow", 5))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=-0.5, moss_line=-0.2, wet_line=-0.4)
    return parts


def swamp_bridge():
    """The west plank bridge over the channel: 14 m long (blender y, the engine's z), 2.4 m wide, deck top at 0. Cross planks on two
    stringers, pile pairs down into the water, a rope rail on low posts along both sides (posts collide, rope doesn't), planks worn
    pale down the middle so the walking line reads from afar."""
    rnd = random.Random(631)
    parts = []
    length, width = 14.0, 2.4
    n = int(length / 0.3)
    for i in range(n):  # cross planks (x across), small gaps
        y = -length / 2 + 0.15 + i * (length - 0.3) / (n - 1)
        mat = "wood_bleached" if rnd.random() < 0.35 else "wood_old"
        o = K.plank_strip(f"br_plank{i}", width, 0.27, 0.08, (rnd.uniform(-0.04, 0.04), y, -0.04),
                          (0, 0, math.radians(90 + rnd.uniform(-1.5, 1.5)) - math.pi / 2), mat, seed=700 + i)
        parts.append(o)
    for x in (-0.85, 0.85):  # stringers under the planks
        parts.append(K.box(f"br_stringer{x}", (0.22, length, 0.24), (x, 0, -0.2), mat="wood_dark", bev=0.02))
    piles = 5
    for k in range(piles):
        y = -length / 2 + 0.6 + k * (length - 1.2) / (piles - 1)
        parts.append(K.box(f"br_beam{k}", (width + 0.3, 0.24, 0.22), (0, y, -0.42), mat="wood_dark", bev=0.02))
        for x in (-1.2, 1.2):
            parts.append(K.cylinder(f"br_pile{k}{x}", 0.13, 2.6, (x, y, -1.5), (rnd.uniform(-.04, .04), rnd.uniform(-.04, .04), 0), "bark", 8))
            parts.append(K.cylinder(f"br_post{k}{x}", 0.07, 1.0, (x, y, 0.45), (0, 0, 0), "wood_dark", 8))
    for x in (-1.2, 1.2):  # rope rail, sagging between the posts
        pts, radii = [], []
        for k in range(piles - 1):
            y0 = -length / 2 + 0.6 + k * (length - 1.2) / (piles - 1)
            y1 = y0 + (length - 1.2) / (piles - 1)
            for j in range(6):
                t = j / 6
                pts.append(Vector((x, y0 + (y1 - y0) * t, 0.9 - 0.18 * math.sin(math.pi * t))))
        pts.append(Vector((x, length / 2 - 0.6, 0.9)))
        parts.append(K.tube(f"br_rope{x}", pts, [0.03] * len(pts), "rope", 6))
    for i in range(6):  # moss and a few reeds where the piles meet the water
        k = rnd.randrange(piles)
        y = -length / 2 + 0.6 + k * (length - 1.2) / (piles - 1)
        parts.append(K.ico(f"br_moss{i}", 1, (rnd.choice((-1.2, 1.2)), y + rnd.uniform(-.2, .2), -1.1), 2, "moss", (0.25, 0.25, 0.12)))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=-1.2, moss_line=0.4, wet_line=0.2)
    return parts


def edge_bank(seed=801):
    """The map's edge, seen from inside: a 6 m run (local x) of bank at the cliff foot, facing -z (the play area). Stacked rubble and
    peat, roots hanging over it and a driftwood log leaning on it, moss on top. Looks only (the edge walls stop players)."""
    rnd = random.Random(seed)
    parts = []
    for i in range(10):  # rubble, bigger at the bottom
        x = -3.0 + rnd.uniform(0, 6.0)
        z = rnd.uniform(0.0, 0.8)
        y = rnd.uniform(0.0, 1.6) if i > 4 else 0.2
        w = rnd.uniform(0.7, 1.3) * (1.3 if i <= 4 else 1.0)
        parts.append(K.stone_block(f"eb_s{i}", (w, w * 0.8, w * 0.6), tuple(V(x, z, y)), rnd.uniform(0, 3), rnd.choice(("stone", "stone_dark")),
                                   seed=seed + i, rough=0.3))
    peat = K.box("eb_peat", (6.4, 1.6, 2.8), tuple(V(0, 1.4, 1.4)), mat="mud")  # the bank's body behind the stones
    peat = K.apply_all(peat)
    K.displace(peat, 1.5, 0.25, seed=seed)
    parts.append(peat)
    for i in range(5):  # roots hanging down the face
        x = -2.6 + i * 1.3 + rnd.uniform(-0.3, 0.3)
        pts = [V(x, 0.7, 2.9), V(x + rnd.uniform(-.3, .3), -0.1, 2.0), V(x + rnd.uniform(-.4, .4), -0.4, 0.9), V(x + rnd.uniform(-.4, .4), -0.5, 0.0)]
        parts.append(K.tube(f"eb_root{i}", pts, [0.12, 0.09, 0.06, 0.04], "root", 6))
    lx = rnd.uniform(-1.5, 1.5)  # a driftwood log leaning on the bank
    parts.append(K.tube("eb_log", [V(lx - 1.6, -1.2, 0.1), V(lx, -0.6, 1.0), V(lx + 1.5, 0.1, 2.2)], [0.24, 0.22, 0.18], "wood_bleached", 10))
    for i in range(4):
        parts.append(K.ico(f"eb_moss{i}", 1, tuple(V(-2.4 + i * 1.6 + rnd.uniform(-.3, .3), 0.8, 2.85)), 2, "moss", (0.9, 0.7, 0.25)))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.6, seed=seed)
    return parts


def ridge_rock(seed):
    """An outcrop of the south rock ridge: a tilted slab and a few blocks, about 3.5 m long (local x) and 2.6 m tall, the steep face
    toward -z. Looks only: the ridge's terrain is what stops you."""
    rnd = random.Random(seed)
    parts = []
    slab = K.stone_block("rr_slab", (3.4, 1.4, 2.6), tuple(V(0, 0.3, 1.1)), 0, "stone", seed=seed, rough=0.18)
    slab.rotation_euler.x += math.radians(rnd.uniform(8, 14))
    parts.append(slab)
    for i in range(4):
        x = rnd.uniform(-1.8, 1.8)
        w = rnd.uniform(0.6, 1.1)
        parts.append(K.stone_block(f"rr_b{i}", (w, w, w * 0.8), tuple(V(x, rnd.uniform(-0.8, -0.2), w * 0.3)), rnd.uniform(0, 3), "stone_dark",
                                   seed=seed + i + 1, rough=0.3))
    parts.append(K.ico("rr_moss", 1, tuple(V(rnd.uniform(-1, 1), 0.5, 2.4)), 2, "moss", (1.2, 0.6, 0.2)))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.5, seed=seed)
    return parts


def ford_stones():
    """Stepping stones across the east ford: two wandering lines over 16 m (local z), tops 0.15 m over the ford bed (just out of the
    water). Looks only: the ford's bed is walkable."""
    rnd = random.Random(821)
    parts = []
    for i in range(12):
        z = -8.0 + i * 16.0 / 11
        for side in (-0.6, 0.6):
            if rnd.random() < 0.25:
                continue
            x = side + rnd.uniform(-0.35, 0.35)
            w = rnd.uniform(0.55, 0.8)
            parts.append(K.stone_block(f"fs_{i}{side}", (w, w * 0.8, 0.4), tuple(V(x, z, -0.05)), rnd.uniform(0, 3), "stone", seed=830 + i,
                                       rough=0.12))
    for o in parts:
        K.paint(o, ground=0.15, moss_line=0.1, wet_line=0.12)
    return parts


def place_ruin():
    """South ruins round a cauldron (at the origin): an L of ruined walls, a window in the north wall, a tower stump in the corner."""
    rnd = random.Random(841)
    parts = []
    wx, wz, ww = L.RUIN_WINDOW
    (a0, a1), (b0, b1) = L.RUIN_WALLS
    blk = (0.55, 0.6, 0.32)
    parts += K.stone_wall("ru_a0", V(*a0), V(wx - ww / 2, wz), L.RUIN_WALL_H, block=blk, seed=841, ruin=0.35)
    parts += K.stone_wall("ru_a1", V(wx + ww / 2, wz), V(*a1), L.RUIN_WALL_H, block=blk, seed=842, ruin=0.4)
    parts += K.stone_wall("ru_b", V(*b0), V(*b1), L.RUIN_WALL_H - 0.3, block=blk, seed=843, ruin=0.5)
    for x in (wx - ww / 2 - 0.25, wx + ww / 2 + 0.25):  # piers either side of the window
        parts += K.stone_wall(f"ru_p{x}", V(x - 0.25, wz), V(x + 0.25, wz), L.RUIN_WALL_H + 0.3, block=(0.5, 0.65, 0.34), seed=int(x * 10) + 850)
    tx, tz, tr, th = L.RUIN_TOWER
    tower = K.cylinder("ru_tower", tr, th, tuple(V(tx, tz, th / 2)), mat="stone", verts=14)
    tower = K.apply_all(tower)
    K.displace(tower, 2.0, 0.12, seed=844)
    parts.append(tower)
    parts.append(K.cylinder("ru_tower_top", tr * 0.8, 0.3, tuple(V(tx, tz, th + 0.1)), mat="stone_dark", verts=10))
    for i in range(12):  # fallen blocks inside and round the walls
        parts.append(K.stone_block(f"ru_r{i}", (rnd.uniform(.3, .6), rnd.uniform(.3, .5), rnd.uniform(.2, .35)),
                                   tuple(V(rnd.uniform(-4.5, 2.5), rnd.uniform(-1.0, 4.0), 0.12)), rnd.uniform(0, 3), "stone_dark", seed=860 + i))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.9)
    return parts


def place_henge():
    """North rise: a ring of standing stones round a cauldron (at the origin), each turned to face the middle; the two south stones
    frame a barrier."""
    rnd = random.Random(861)
    parts = []
    w, d, h = L.HENGE_STONE
    for i, (x, z) in enumerate(L.HENGE_STONES):
        face = math.atan2(-x, -z) if z > -4.0 else 0.0  # the south pair stands square, framing the barrier
        hh = h * rnd.uniform(0.85, 1.1)
        o = K.stone_block(f"hg_{i}", (w, d, hh), tuple(V(x, z, hh / 2 - 0.2)), 0, "stone", seed=870 + i, rough=0.15)
        o.rotation_euler.z = -face  # blender z turns the other way round from the engine's yaw
        o.rotation_euler.x += math.radians(rnd.uniform(-4, 4))
        parts.append(o)
        parts.append(K.ico(f"hg_m{i}", 1, tuple(V(x, z, hh - 0.25)), 2, "moss", (w * 0.4, d * 0.5, 0.12)))
    for i in range(6):  # a few fallen pieces
        parts.append(K.stone_block(f"hg_r{i}", (rnd.uniform(.4, .8), rnd.uniform(.3, .5), rnd.uniform(.2, .3)),
                                   tuple(V(rnd.uniform(-3, 3), rnd.uniform(-2, 3), 0.1)), rnd.uniform(0, 3), "stone_dark", seed=890 + i))
    for o in parts:
        if "Color" not in o.data.color_attributes:
            K.paint(o, ground=0.0, moss_line=0.7)
    return parts


ASSETS = {
    "edge_bank_a": lambda: edge_bank(801),
    "edge_bank_b": lambda: edge_bank(811),
    "ridge_rock_a": lambda: ridge_rock(851),
    "ridge_rock_b": lambda: ridge_rock(856),
    "ford_stones": ford_stones,
    "place_ruin": place_ruin,
    "place_henge": place_henge,
    "swamp_bridge": swamp_bridge,
    "tile_gym": tile_gym,
    "swamp_window": swamp_window,
    "swamp_barrier": swamp_barrier,
    "landmark_glasswake": landmark_glasswake,
    "landmark_mother_willow": landmark_mother_willow,
    "landmark_salt_store": landmark_salt_store,
    "landmark_hollow": landmark_hollow,
    "landmark_dock": landmark_dock,
    "tile_boat_overturned": tile_boat_overturned,
    "tile_boat_split": tile_boat_split,
    "tile_fallen_log": tile_fallen_log,
    "tile_root_arch": tile_root_arch,
    "tile_shrine": tile_shrine,
    "tile_drying_rack": tile_drying_rack,
    "tile_peat_stack": tile_peat_stack,
    "nat_cypress_a": lambda: cypress(11, 13.0, 0.85),
    "nat_cypress_b": lambda: cypress(12, 16.0, 1.0),
    "nat_cypress_c": lambda: cypress(13, 10.5, 0.7),
    "nat_dead_tree": dead_tree,
    "nat_reeds": reeds,
    "nat_moss_clump": moss_clump,
    "nat_mushrooms": mushrooms,
    "nat_pool": nat_pool,
    "prop_lantern_post": prop_lantern_post,
    "prop_crate_stack": prop_crate_stack,
    "prop_barrel_rot": prop_barrel_rot,
    "prop_anchor": prop_anchor,
    "terrain_layers": terrain_layers,
}


def export(name, obj):
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name + ".glb")
    K.select_only([obj])
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_extras=True,
                              export_vertex_color="ACTIVE", export_all_vertex_colors=False, export_normals=True,
                              export_image_format="AUTO" if name == "terrain_layers" else "NONE")
    return path


def preview(name, obj):
    os.makedirs(SHEETS, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    sh = scene.display.shading
    sh.light = "STUDIO"
    sh.color_type = "VERTEX" if False else "MATERIAL"
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.show_shadows = True
    sh.show_object_outline = True
    sh.background_type = "VIEWPORT"
    sh.background_color = (0.06, 0.065, 0.075) if hasattr(sh, "background_color") else None
    scene.display.shadow_focus = 0.6
    scene.render.resolution_x = 900
    scene.render.resolution_y = 700
    scene.render.film_transparent = False
    lo = Vector([min(v[i] for v in obj.bound_box) for i in range(3)])
    hi = Vector([max(v[i] for v in obj.bound_box) for i in range(3)])
    center = (lo + hi) / 2
    radius = max((hi - lo).length / 2, (hi.z - lo.z) * 0.62, 0.5)
    cam_data = bpy.data.cameras.new("cam")
    cam_data.lens = 50
    cam = K.new_object("cam", cam_data) if False else bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    direction = Vector((0.75, -1.0, 0.55)).normalized()
    cam.location = center + direction * radius * 3.1
    cam.rotation_euler = (center - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    # ground disc for contact
    gd = bpy.data.meshes.new("gd")
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_circle(bm, cap_ends=True, radius=radius * 1.6, segments=48)
    bm.to_mesh(gd)
    bm.free()
    g = bpy.data.objects.new("gd", gd)
    scene.collection.objects.link(g)
    g.location = (center.x, center.y, 0)
    g.data.materials.append(K.material("mud"))
    for m in bpy.data.materials:  # workbench material color = viewport display color
        if m.node_tree and "Principled BSDF" in m.node_tree.nodes:
            c = m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value
            m.diffuse_color = (c[0], c[1], c[2], 1)
            m.roughness = m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value
    scene.render.filepath = os.path.join(SHEETS, name + ".png")
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam, do_unlink=True)
    bpy.data.objects.remove(g, do_unlink=True)


def build(name, render=True):
    K.clear_scene()
    parts = ASSETS[name]()
    obj = K.join(parts, name)
    tris = K.triangles(obj)
    path = export(name, obj)
    if render and name != "terrain_layers":
        preview(name, obj)
    mats = len(obj.data.materials)
    print(f"[pack] {name:26s} {tris:7d} tris {mats:2d} materials -> {os.path.relpath(path, ROOT)}")
    return tris


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    render = "--no-render" not in argv
    names = [a for a in argv if not a.startswith("--")] or list(ASSETS)
    total = 0
    for n in names:
        total += build(n, render)
    print(f"[pack] {len(names)} assets, {total} triangles")


main()
