# Trees, rocks and bushes for Map 1 (docs/IMPROVEMENTS_2026-12-09b.md 13): assets/models/props/<name>.glb.
#
#   blender -b -P art/blender/make_map_props.py
#
# Low-poly shapes with the map textures (art/textures/make_map_textures.py): bark is the wood texture, leaves the hedge texture,
# rocks the rock texture. Each model is unit sized (-0.5..0.5 on every axis, the bottom at -0.5): the scene stretches it to the
# prop's box (art/maps/make_academy_scene.py PROP_LOOK). Seeded, so a rerun gives the same shapes. Prop budget: 3000 triangles, 2 materials.
import math
import os
import random

import bmesh
import bpy
from mathutils import Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
TEX = os.path.join(PROJECT, "assets", "textures", "map")
OUT = os.path.join(PROJECT, "assets", "models", "props")


def reset():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)


def material(name, tex, rough=0.9, tint=(1, 1, 1, 1)):
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.use_backface_culling = True  # single sided: the engine culls back faces anyway
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = rough
    col = nt.nodes.new("ShaderNodeTexImage")
    col.image = bpy.data.images.load(os.path.join(TEX, tex + "_c.png"), check_existing=True)
    nt.links.new(col.outputs["Color"], bsdf.inputs["Base Color"])
    nrm = nt.nodes.new("ShaderNodeTexImage")
    nrm.image = bpy.data.images.load(os.path.join(TEX, tex + "_n.png"), check_existing=True)
    nrm.image.colorspace_settings.name = "Non-Color"
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return m


def blob(bm, center, radius, squash=1.0, rough=0.25, seed=0, subdiv=2):
    """A lumpy sphere (leaf clump or boulder) added to bm."""
    made = bmesh.ops.create_icosphere(bm, subdivisions=subdiv, radius=1.0)
    verts = made["verts"]
    off = Vector((seed * 3.1, seed * 1.7, seed * 2.3))
    for v in verts:
        d = v.co.normalized()
        k = 1.0 + rough * noise.noise(d * 1.8 + off)
        v.co = Vector((d.x * radius * k + center[0], d.y * radius * k + center[1], d.z * radius * k * squash + center[2]))
    return verts


def cone(bm, center, r1, r2, depth, segments=9, twist=0.0):
    made = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segments, radius1=r1, radius2=r2, depth=depth)
    for v in made["verts"]:
        x, y = v.co.x, v.co.y
        a = twist * (v.co.z / depth + 0.5)
        v.co.x = x * math.cos(a) - y * math.sin(a) + center[0]
        v.co.y = x * math.sin(a) + y * math.cos(a) + center[1]
        v.co.z += center[2]
    return made["verts"]


def finish(name, parts):
    """parts: list of (bmesh, material). Joins them, scales into the unit box (bottom at -0.5), UVs by cube projection, exports."""
    objs = []
    for bm, mat in parts:
        mesh = bpy.data.meshes.new(name)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        mesh.materials.append(mat)
        for p in mesh.polygons:
            p.use_smooth = mat.name != "rock"
        objs.append(obj)
    for o in bpy.data.objects:
        o.select_set(o in objs)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    # fit into -0.5..0.5 (x, y), bottom at -0.5 (z)
    pts = [v.co for v in obj.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    size = hi - lo
    for v in obj.data.vertices:
        v.co = Vector(((v.co.x - (lo.x + hi.x) / 2) / size.x, (v.co.y - (lo.y + hi.y) / 2) / size.y, (v.co.z - lo.z) / size.z - 0.5))
    # cube-projected UVs in the original meters (so the texture keeps its scale on the stretched model)
    uv = obj.data.uv_layers.new(name="UVMap")
    for poly in obj.data.polygons:
        n = poly.normal
        ax = max(range(3), key=lambda k: abs(n[k]))
        for li in poly.loop_indices:
            p = obj.data.vertices[obj.data.loops[li].vertex_index].co
            w = Vector((p.x * size.x, p.y * size.y, (p.z + 0.5) * size.z))
            tile = 2.0
            uv.data[li].uv = (w.y / tile, w.z / tile) if ax == 0 else (w.x / tile, w.z / tile) if ax == 1 else (w.x / tile, w.y / tile)
    obj.data.calc_loop_triangles()
    tris = len(obj.data.loop_triangles)
    path = os.path.join(OUT, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True)
    print("%-10s %4d triangles -> %s" % (name, tris, path))
    reset()


def tree_oak(seed):
    rnd = random.Random(seed)
    bark, leaf = material("bark", "wood", 0.9), material("leaves", "hedge", 0.85)
    trunk = bmesh.new()
    cone(trunk, (0, 0, 1.2), 0.32, 0.18, 2.4, segments=8, twist=0.4)
    for a in (0.3, 2.4, 4.4):  # three branches
        br = bmesh.ops.create_cone(trunk, cap_ends=True, segments=6, radius1=0.12, radius2=0.05, depth=1.3)
        for v in br["verts"]:
            z = v.co.z + 0.65
            x, y = v.co.x + z * 0.55, v.co.y
            v.co = Vector((x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z * 0.8 + 2.0))
    crown = bmesh.new()
    for k in range(6):
        a = k * 2 * math.pi / 6 + rnd.uniform(-0.3, 0.3)
        r = rnd.uniform(0.9, 1.3)
        blob(crown, (math.cos(a) * 1.0, math.sin(a) * 1.0, 3.3 + rnd.uniform(-0.3, 0.4)), r, 0.8, 0.3, seed * 10 + k)
    blob(crown, (0, 0, 4.0), 1.5, 0.85, 0.3, seed * 10 + 9)
    return [(trunk, bark), (crown, leaf)]


def tree_pine(seed):
    rnd = random.Random(seed)
    bark, leaf = material("bark", "wood", 0.9), material("needles", "hedge", 0.85)
    trunk = bmesh.new()
    cone(trunk, (0, 0, 1.0), 0.26, 0.12, 2.0, segments=7)
    crown = bmesh.new()
    for k, (z, r, d) in enumerate(((2.0, 1.7, 2.0), (3.2, 1.35, 1.8), (4.3, 1.0, 1.6), (5.3, 0.6, 1.4))):
        verts = cone(crown, (0, 0, z), r, 0.05, d, segments=10, twist=rnd.uniform(-0.2, 0.2))
        for v in verts:  # ragged rims
            if v.co.z < z:
                v.co.x *= 1 + 0.15 * noise.noise(Vector((v.co.x, v.co.y, seed + k)))
                v.co.y *= 1 + 0.15 * noise.noise(Vector((v.co.y, v.co.x, seed - k)))
    return [(trunk, bark), (crown, leaf)]


def rock(seed, squash):
    bm = bmesh.new()
    blob(bm, (0, 0, 0), 1.0, squash, 0.45, seed, subdiv=2)
    blob(bm, (0.7, 0.2, -0.2), 0.55, squash, 0.4, seed + 5, subdiv=1)
    return [(bm, material("rock", "rock", 0.95))]


def bush(seed):
    rnd = random.Random(seed)
    bm = bmesh.new()
    for k in range(5):
        a = k * 2 * math.pi / 5
        blob(bm, (math.cos(a) * 0.5, math.sin(a) * 0.5, 0.45 + rnd.uniform(0, 0.2)), rnd.uniform(0.55, 0.75), 0.75, 0.3, seed * 7 + k)
    blob(bm, (0, 0, 0.8), 0.7, 0.8, 0.3, seed * 7 + 6)
    return [(bm, material("leaves", "hedge", 0.85))]


def main():
    reset()
    finish("tree_oak", tree_oak(3))
    finish("tree_pine", tree_pine(5))
    finish("rock_a", rock(7, 0.6))
    finish("rock_b", rock(9, 1.1))
    finish("bush", bush(11))


if __name__ == "__main__":
    main()
