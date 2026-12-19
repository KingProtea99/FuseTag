"""Modelling helpers for the Moonmire asset pack (Blender 5.x, run inside Blender: make_swamp_pack.py imports this).

Conventions (docs/VISUAL_OVERHAUL_2026-12-10/04_ASSET_PACK.md, 07):
  - meters, Blender +Z up, origin at ground level; layouts.py holds engine coordinates (x, z north), bl() converts (engine +z = Blender +Y: the engine flips glTF z)
  - one joined mesh per asset, materials from the shared palette below (stylized dark fairy tale: ART_DIRECTION.md)
  - vertex color RGB = painted grounding (darker and greener near the ground, a wet line), A = wind weight (0 root, 1 tip)
  - material custom properties "mealkit_<feature>" become engine material features (export_extras): wind, rim, outline; noCollide
    (NO_COLLIDE below) keeps a material out of the game's mesh collision
Everything is seeded: rerunning makes the same meshes.
"""
import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

# ---------------------------------------------------------------- scene

def clear_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.meshes):
        if m.users == 0:
            bpy.data.meshes.remove(m)


def link(obj, collection=None):
    (collection or bpy.context.scene.collection).objects.link(obj)
    return obj


def new_object(name, mesh):
    return link(bpy.data.objects.new(name, mesh))


def select_only(objs):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]


def apply_all(obj):
    select_only([obj])
    bpy.ops.object.convert(target="MESH")
    return bpy.context.view_layer.objects.active


def join(objs, name):
    objs = [o for o in objs if o is not None and o.type == "MESH" and len(o.data.polygons)]
    for o in objs:
        if o.modifiers:
            apply_all(o)
    select_only(objs)
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = name
    obj.data.name = name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    return obj


def triangles(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


# ---------------------------------------------------------------- materials

PALETTE = {
    # 2026-12-14 readability over mood: what you collide with (wood, bark, roots, stone, iron) is lifted 1.4-1.9x with a rim light (an outline hull went black when the camera came inside one), so
    # it reads against the dark mud and moss of the ground (trees and roots: lifted only)
    # name: (base color linear, roughness, metallic, extras)
    "wood_old": ((0.281, 0.190, 0.119), 0.86, 0.0, {"mealkit_rim": 1.0}),
    "wood_dark": ((0.142, 0.099, 0.068), 0.9, 0.0, {"mealkit_rim": 1.0}),
    "wood_bleached": ((0.450, 0.383, 0.300), 0.88, 0.0, {"mealkit_rim": 1.0}),
    "wood_red": ((0.300, 0.090, 0.060), 0.8, 0.0, {"mealkit_rim": 1.0}),
    "bark": ((0.189, 0.148, 0.115), 0.95, 0.0, {}),
    "bark_knee": ((0.189, 0.148, 0.115), 0.95, 0.0, {}),  # cypress knees: bark you walk through (pockets between them trapped bodies)
    "bark_pale": ((0.294, 0.266, 0.231), 0.92, 0.0, {}),
    "root": ((0.238, 0.170, 0.119), 0.92, 0.0, {}),
    "moss": ((0.085, 0.140, 0.045), 0.95, 0.0, {}),
    "leaves": ((0.070, 0.125, 0.045), 0.8, 0.0, {"mealkit_wind": 0.10}),
    "leaves_willow": ((0.105, 0.160, 0.060), 0.75, 0.0, {"mealkit_wind": 0.22}),
    "hanging_moss": ((0.190, 0.215, 0.140), 0.9, 0.0, {"mealkit_wind": 0.30}),
    "reeds": ((0.180, 0.170, 0.070), 0.85, 0.0, {"mealkit_wind": 0.18}),
    "stone": ((0.320, 0.312, 0.288), 0.9, 0.0, {"mealkit_rim": 1.0}),
    "stone_dark": ((0.209, 0.209, 0.199), 0.9, 0.0, {"mealkit_rim": 1.0}),
    "mud": ((0.090, 0.070, 0.050), 0.6, 0.0, {}),
    "iron": ((0.196, 0.112, 0.070), 0.65, 0.7, {"mealkit_rim": 1.0}),
    "brass": ((0.520, 0.360, 0.120), 0.35, 1.0, {}),
    "glass": ((0.080, 0.170, 0.160), 0.06, 0.0, {}),
    # the swamp water: translucent (glTF alphaMode BLEND, engine kMaterialBlend), so the bed shows and the deep reads darker than the bank
    # kMaterialWater (engine: waves, Fresnel sky/probe reflection, sun glint, depth color, shoreline foam): base color + alpha = the shallow water, the deep color is the black-green of the pond
    "water": ((0.090, 0.220, 0.210), 0.08, 0.0, {"alpha": 0.46, "mealkit_water": 0.07, "mealkit_waterWaveLength": 13.0, "mealkit_waterWaveSpeed": 0.6,
                                                 "mealkit_waterDeepColor": (0.020, 0.075, 0.085), "mealkit_waterDepth": 1.4, "mealkit_waterFoamWidth": 0.5,
                                                 "mealkit_waterFoam": 0.55, "mealkit_waterNormalTiling": 5.0, "mealkit_waterFlow": 0.012, "mealkit_waterReflection": 0.9}),
    "thatch": ((0.200, 0.160, 0.075), 0.95, 0.0, {"mealkit_wind": 0.03}),
    "cloth": ((0.300, 0.230, 0.150), 0.9, 0.0, {"mealkit_wind": 0.08}),
    "cloth_dye": ((0.170, 0.090, 0.200), 0.9, 0.0, {"mealkit_wind": 0.08}),
    "rope": ((0.330, 0.270, 0.170), 0.95, 0.0, {}),
    "herbs": ((0.160, 0.170, 0.060), 0.9, 0.0, {"mealkit_wind": 0.05}),
    "salt": ((0.700, 0.680, 0.620), 0.7, 0.0, {}),
    "pot": ((0.300, 0.150, 0.080), 0.6, 0.0, {}),
    "lantern_glow": ((1.0, 0.62, 0.25), 0.5, 0.0, {"emit": (1.0, 0.55, 0.18, 6.0)}),
    "candle_glow": ((1.0, 0.75, 0.40), 0.5, 0.0, {"emit": (1.0, 0.62, 0.25, 3.0)}),
    "fungus_glow": ((0.45, 0.85, 0.70), 0.5, 0.0, {"emit": (0.25, 0.95, 0.70, 2.0)}),
    "barrier_glow": ((0.55, 0.38, 0.95), 0.5, 0.0, {"emit": (0.62, 0.40, 1.0, 2.2)}),  # the barrier's violet (every map's barrier cue)
    "mushroom": ((0.380, 0.240, 0.160), 0.7, 0.0, {}),
    "bone": ((0.560, 0.520, 0.440), 0.7, 0.0, {}),
}

# Materials the game's mesh collision leaves out (engine kMaterialNoCollide): thatch eaves, foliage, hanging moss, ropes, cloth, glows and
# small dressing. Everything else in a model is what players bump into
NO_COLLIDE = {"water", "bark_knee", "leaves", "leaves_willow", "hanging_moss", "reeds", "thatch", "cloth", "cloth_dye", "rope", "herbs", "lantern_glow",
              "candle_glow", "fungus_glow", "mushroom", "bone"}


def material(name):
    m = bpy.data.materials.get(name)
    if m:
        return m
    color, rough, metal, extras = PALETTE[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    alpha = extras.get("alpha")
    if alpha is not None:
        bsdf.inputs["Alpha"].default_value = alpha
        if hasattr(m, "surface_render_method"):
            m.surface_render_method = "BLENDED"  # Blender 4.2+: the glTF exporter writes alphaMode BLEND
        if hasattr(m, "blend_method"):
            m.blend_method = "BLEND"
    emit = extras.get("emit")
    if emit:
        bsdf.inputs["Emission Color"].default_value = (emit[0], emit[1], emit[2], 1.0)
        bsdf.inputs["Emission Strength"].default_value = emit[3]
    for k, v in extras.items():
        if k.startswith("mealkit_"):
            m[k] = v
    if name in NO_COLLIDE:
        m["mealkit_noCollide"] = 1.0  # the game's mesh collision leaves these triangles out
    if name in ("leaves", "leaves_willow", "hanging_moss", "reeds", "cloth", "cloth_dye", "thatch", "glass", "herbs"):
        m.use_backface_culling = False  # glTF doubleSided: thin cards seen from both sides
    else:
        m.use_backface_culling = True
    return m


def set_material(obj, name):
    obj.data.materials.clear()
    obj.data.materials.append(material(name))
    return obj


# ---------------------------------------------------------------- vertex colors (grounding, wet line, wind)

def paint(obj, ground=0.0, wind=None, moss_line=0.6, wet_line=0.35, base=1.0, seed=0):
    """RGB: darken and green toward the ground, a darker wet band below wet_line; A: wind weight.
    wind: None = 0, 'height' = 0 at the lowest vertex .. 1 at the highest, a float = constant."""
    me = obj.data
    if "Color" in me.color_attributes:
        me.color_attributes.remove(me.color_attributes["Color"])
    attr = me.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
    me.color_attributes.active_color = attr
    mw = obj.matrix_world
    zs = [(mw @ v.co).z for v in me.vertices]
    zmin, zmax = (min(zs), max(zs)) if zs else (0, 1)
    span = max(zmax - zmin, 1e-3)
    per_vertex = []
    for v, z in zip(me.vertices, zs):
        p = mw @ v.co
        h = z - ground
        g = min(max(h / 1.6, 0.0), 1.0)
        k = base * (0.55 + 0.45 * g)
        n = noise.noise(p * 0.7 + Vector((seed, 0, 0))) * 0.08
        r, gg, b = k + n, k + n, k + n
        if h < moss_line:  # moss creeping up from the ground
            m = 1.0 - max(h, 0.0) / moss_line
            r *= 1.0 - 0.35 * m
            b *= 1.0 - 0.45 * m
        if h < wet_line:
            r *= 0.8
            gg *= 0.8
            b *= 0.82
        if wind == "height":
            a = (z - zmin) / span
        elif isinstance(wind, (int, float)):
            a = float(wind)
        else:
            a = 0.0
        per_vertex.append((min(max(r, 0), 1), min(max(gg, 0), 1), min(max(b, 0), 1), min(max(a, 0), 1)))
    for loop in me.loops:
        attr.data[loop.index].color = per_vertex[loop.vertex_index]
    return obj


def paint_wind(obj, root_z=None, tip_z=None, value=None):
    """Only the wind weight (alpha), keeps RGB (white if none)."""
    me = obj.data
    if "Color" not in me.color_attributes:
        paint(obj, ground=-100)
    attr = me.color_attributes["Color"]
    mw = obj.matrix_world
    zs = [(mw @ v.co).z for v in me.vertices]
    lo = min(zs) if root_z is None else root_z
    hi = max(zs) if tip_z is None else tip_z
    for loop in me.loops:
        c = list(attr.data[loop.index].color)
        z = zs[loop.vertex_index]
        c[3] = value if value is not None else min(max((z - lo) / max(hi - lo, 1e-3), 0), 1)
        attr.data[loop.index].color = c


def hanging_wind(obj, top_z):
    """Hanging strands: weight grows with the distance below their attachment."""
    me = obj.data
    if "Color" not in me.color_attributes:
        paint(obj, ground=-100)
    attr = me.color_attributes["Color"]
    mw = obj.matrix_world
    for loop in me.loops:
        z = (mw @ me.vertices[loop.vertex_index].co).z
        c = list(attr.data[loop.index].color)
        c[3] = min(max((top_z - z) / 3.0, 0.0), 1.0)
        attr.data[loop.index].color = c


# ---------------------------------------------------------------- geometry helpers

def displace(obj, scale=1.0, strength=0.1, seed=0, octaves=3, axis=None):
    """Noise displacement along normals (or one axis) in world-ish space (object space)."""
    me = obj.data
    me.calc_normals() if hasattr(me, "calc_normals") else None
    off = Vector((seed * 17.3, seed * 7.1, seed * 3.7))
    for v in me.vertices:
        p = v.co * scale + off
        d = noise.fractal(p, 0.5, 2.0, octaves) * strength
        if axis is None:
            v.co += v.normal * d
        else:
            v.co += Vector(axis) * d
    me.update()
    return obj


def bevel(obj, width=0.02, segments=1):
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    return obj


def subsurf(obj, levels=1):
    mod = obj.modifiers.new("Subsurf", "SUBSURF")
    mod.levels = levels
    mod.render_levels = levels
    return obj


def solidify(obj, thickness):
    mod = obj.modifiers.new("Solidify", "SOLIDIFY")
    mod.thickness = thickness
    mod.offset = 0
    return obj


def box(name, size, loc=(0, 0, 0), rot=(0, 0, 0), mat="wood_old", bev=0.0):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bm.to_mesh(me)
    bm.free()
    obj = new_object(name, me)
    obj.location = loc
    obj.rotation_euler = rot
    set_material(obj, mat)
    if bev > 0:
        bevel(obj, bev)
    return obj


def cylinder(name, radius, depth, loc=(0, 0, 0), rot=(0, 0, 0), mat="wood_old", verts=10, radius2=None, cap=True):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=cap, cap_tris=False, segments=verts, radius1=radius,
                          radius2=radius if radius2 is None else radius2, depth=depth)
    bm.to_mesh(me)
    bm.free()
    obj = new_object(name, me)
    obj.location = loc
    obj.rotation_euler = rot
    set_material(obj, mat)
    return obj


def ico(name, radius, loc=(0, 0, 0), subdiv=2, mat="leaves", scale=(1, 1, 1)):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=subdiv, radius=radius)
    bm.to_mesh(me)
    bm.free()
    obj = new_object(name, me)
    obj.location = loc
    obj.scale = scale
    set_material(obj, mat)
    return obj


def tube(name, points, radii, mat="root", sides=8, cap=True):
    """Swept tube along a polyline with per-point radius (roots, branches, rope, pipes)."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rings = []
    pts = [Vector(p) for p in points]
    for i, p in enumerate(pts):
        if i == 0:
            t = (pts[1] - pts[0])
        elif i == len(pts) - 1:
            t = (pts[-1] - pts[-2])
        else:
            t = (pts[i + 1] - pts[i - 1])
        t.normalize()
        up = Vector((0, 0, 1)) if abs(t.z) < 0.95 else Vector((1, 0, 0))
        a = t.cross(up).normalized()
        b = t.cross(a).normalized()
        ring = []
        for s in range(sides):
            ang = 2 * math.pi * s / sides
            ring.append(bm.verts.new(p + (a * math.cos(ang) + b * math.sin(ang)) * radii[i]))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for s in range(sides):
            bm.faces.new((rings[i][s], rings[i][(s + 1) % sides], rings[i + 1][(s + 1) % sides], rings[i + 1][s]))
    if cap:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    obj = new_object(name, me)
    set_material(obj, mat)
    if sides >= 6:
        me.shade_smooth()
    return obj


def curve_points(a, b, sag=0.0, n=8, wobble=0.0, seed=0):
    """Points from a to b with a downward sag (rope) or upward bow (negative), and noise wobble."""
    a, b = Vector(a), Vector(b)
    pts = []
    for i in range(n + 1):
        t = i / n
        p = a.lerp(b, t)
        p.z -= sag * 4 * t * (1 - t)
        if wobble:
            p += noise.noise_vector(p * 0.8 + Vector((seed, 0, 0))) * wobble
        pts.append(p)
    return pts


def ribbon(name, top, length, width, segments=8, twist=1.0, mat="hanging_moss", seed=0, sway=0.15):
    """Hanging strand (moss, willow leaves): a tapered vertical strip, double sided."""
    rnd = random.Random(seed)
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    top = Vector(top)
    ang0 = rnd.uniform(0, math.pi)
    prev = None
    for i in range(segments + 1):
        t = i / segments
        w = width * (1 - 0.85 * t)
        ang = ang0 + twist * t * math.pi
        c = top + Vector((math.sin(t * 3 + seed) * sway * t, math.cos(t * 2.3 + seed) * sway * t, -length * t))
        d = Vector((math.cos(ang), math.sin(ang), 0)) * w * 0.5
        v1, v2 = bm.verts.new(c - d), bm.verts.new(c + d)
        if prev:
            bm.faces.new((prev[0], prev[1], v2, v1))
        prev = (v1, v2)
    bm.to_mesh(me)
    bm.free()
    obj = new_object(name, me)
    set_material(obj, mat)
    return obj


def skin_tree(name, verts, edges, radii, mat="bark", subdiv=1, root=0, smooth=True):
    """Organic trunk/branches/roots from a vertex graph with per-vertex radius (skin modifier)."""
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], edges, [])
    obj = new_object(name, me)
    mod = obj.modifiers.new("Skin", "SKIN")
    mod.use_smooth_shade = smooth
    for i, r in enumerate(radii):
        sv = me.skin_vertices[0].data[i]
        sv.radius = (r, r) if not isinstance(r, tuple) else r
        sv.use_root = i == root
    if subdiv:
        subsurf(obj, subdiv)
    set_material(obj, mat)
    obj = apply_all(obj)
    obj.data.shade_smooth()
    return obj


def bark_detail(obj, strength=0.06, scale=(3.0, 3.0, 0.6), seed=0):
    """Vertical bark ridges: noise stretched along Z, pushed along normals."""
    me = obj.data
    off = Vector((seed * 13.1, seed * 5.3, seed * 1.7))
    for v in me.vertices:
        p = Vector((v.co.x * scale[0], v.co.y * scale[1], v.co.z * scale[2])) + off
        d = (noise.fractal(p, 0.6, 2.0, 3)) * strength
        v.co += v.normal * d
    me.update()


def cut_faces(o, inside):
    """Delete the faces of a mesh object whose center (object space) passes inside(center): a notch, a doorway in a shell."""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    kill = [f for f in bm.faces if inside(f.calc_center_median())]
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    bm.to_mesh(o.data)
    bm.free()
    o.data.update()
    return len(kill)


def plank_strip(name, length, width, thick, loc, rot, mat="wood_old", seed=0, sag=0.0, broken=0.0):
    """One plank (box with a slight random warp; broken = fraction cut off at the end)."""
    rnd = random.Random(seed)
    l = length * (1 - broken * rnd.random())
    o = box(name, (l, width * rnd.uniform(0.85, 1.0), thick), loc, rot, mat, bev=0.008)
    apply_all(o)
    if sag:
        for v in o.data.vertices:
            v.co.z -= sag * (1 - (2 * v.co.x / l) ** 2)
    return o


def stone_block(name, size, loc, rot_z=0.0, mat="stone", seed=0, rough=0.25):
    rnd = random.Random(seed)
    s = Vector(size)
    o = box(name, (s.x * rnd.uniform(0.85, 1.0), s.y * rnd.uniform(0.85, 1.0), s.z * rnd.uniform(0.8, 1.0)), loc,
            (rnd.uniform(-0.04, 0.04), rnd.uniform(-0.04, 0.04), rot_z + rnd.uniform(-0.06, 0.06)), mat)
    bevel(o, min(s) * 0.18, 1)
    o = apply_all(o)
    displace(o, 2.0, min(s) * rough, seed=seed, octaves=2)
    return o


def stone_wall(prefix, a, b, height, block=(0.55, 0.42, 0.32), seed=0, mat="stone", ruin=0.0):
    """Coursed rubble wall from a to b (ground level), blocks offset per course; ruin = chance a top block is missing."""
    rnd = random.Random(seed)
    a, b = Vector(a), Vector(b)
    d = b - a
    length = d.length
    ang = math.atan2(d.y, d.x)
    courses = max(1, int(height / block[2]))
    out = []
    for c in range(courses):
        z = c * block[2] + block[2] * 0.5
        x = -rnd.uniform(0, block[0] * 0.5) if c % 2 else 0.0
        top_course = c >= courses - 2
        while x < length:
            w = block[0] * rnd.uniform(0.7, 1.3)
            if ruin and top_course and rnd.random() < ruin * (1 + (c - courses + 2)):
                x += w
                continue
            cx = min(max(x + w * 0.5, w * 0.25), length - w * 0.25)
            p = a + d.normalized() * cx
            out.append(stone_block(f"{prefix}_s{len(out)}", (min(w, length) * 0.97, block[1], block[2] * 0.97),
                                   (p.x, p.y, z), ang, mat, seed * 1000 + len(out)))
            x += w
    return out


def arch_points(center, radius, height, n=16, axis="x"):
    pts = []
    for i in range(n + 1):
        a = math.pi * i / n
        h = math.sin(a) * height
        r = -math.cos(a) * radius
        pts.append(Vector(center) + (Vector((r, 0, h)) if axis == "x" else Vector((0, r, h))))
    return pts


# ---------------------------------------------------------------- hull (boats)

def hull_mesh(name, length, beam, depth, sections=36, ring=22, sheer=0.5, bow_sharp=1.0, transom=0.35, mat="wood_old",
              plank_rows=9, seed=0):
    """Open boat hull along +X (bow at +X), keel at z = 0, deck line at depth (+sheer toward the ends).
    Plank rows: alternating vertex shades and a groove, so planking reads without textures."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rows = []
    for i in range(sections + 1):
        t = i / sections
        x = (t - 0.5) * length
        if t > 0.55:
            k = (t - 0.55) / 0.45
            w = (1 - k ** (1.6 * bow_sharp)) * beam * 0.5
        else:
            k = (0.55 - t) / 0.55
            w = beam * 0.5 * (1 - (1 - transom) * k ** 3.0)
        w = max(w, 0.02)
        top = depth + sheer * ((2 * t - 1) ** 2)
        keel = 0.0 + 0.35 * max(0, (t - 0.8) / 0.2) ** 2  # bow rises
        row = []
        for j in range(ring + 1):
            a = -math.pi / 2 + math.pi * j / ring
            s = math.sin(a)
            c = math.cos(a)
            y = w * (abs(s) ** 0.7) * (1 if s >= 0 else -1)
            z = keel + (top - keel) * (1 - abs(c) ** 0.55)
            row.append(bm.verts.new((x, y, z)))
        rows.append(row)
    for i in range(sections):
        for j in range(ring):
            bm.faces.new((rows[i][j], rows[i + 1][j], rows[i + 1][j + 1], rows[i][j + 1]))
    bm.faces.new([rows[0][j] for j in range(ring + 1)])  # transom
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    obj = new_object(name, me)
    set_material(obj, mat)
    solidify(obj, 0.09)
    subsurf(obj, 1)
    obj = apply_all(obj)
    # planking: groove at row borders + alternating shade
    me = obj.data
    zs = [v.co.z for v in me.vertices]
    zmax = max(zs)
    for v in me.vertices:
        f = v.co.z / max(zmax, 1e-3) * plank_rows
        groove = abs(f - round(f))
        if groove < 0.07:
            v.co -= v.normal * 0.018
    me.update()
    return obj
