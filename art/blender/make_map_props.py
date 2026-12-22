# Trees, rocks and bushes for Map 1 (docs/IMPROVEMENTS_2026-12-09b.md 13): assets/models/props/<name>.glb.
#
#   blender -b -P art/blender/make_map_props.py
#
# Plants use vertex colors. Rocks use the map rock texture from art/textures/make_map_textures.py.
# Each model is unit sized (-0.5..0.5 on every axis, the bottom at -0.5): the scene stretches it to the
# prop's box (art/maps/make_academy_scene.py PROP_LOOK). Seeded, so a rerun gives the same shapes. Prop budget: 3000 triangles, 2 materials.
import math
import os
import random
import sys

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


def branch(bm, start, end, base, tip, sides=8):
    a, b = Vector(start), Vector(end)
    axis = b - a
    transform = axis.to_track_quat("Z", "Y").to_matrix().to_4x4()
    transform.translation = (a + b) / 2
    bmesh.ops.create_cone(bm, cap_ends=True, segments=sides, radius1=base, radius2=tip,
                          depth=axis.length, matrix=transform)


def rooted_trunk(rnd, radius, height):
    trunk = bmesh.new()
    branch(trunk, (0, 0, 0), (0, 0, height), radius, radius * 0.47, 10)
    for k in range(7):
        a = k * math.tau / 7 + rnd.uniform(-0.17, 0.17)
        reach = radius * rnd.uniform(1.65, 2.46)
        branch(trunk, (0, 0, radius * rnd.uniform(0.9, 1.7)),
               (reach * math.cos(a), reach * math.sin(a), 0.041), radius * 0.63, 0.039, 6)
    return trunk


def paint_plant(mesh, kind):
    # Vertex color bands follow the local canopy slope and the height of the tree.
    # Cool recessed leaves, warm tips, and vertical ridges on the bark.
    layer = mesh.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT")
    mesh.color_attributes.active_color = layer
    mesh.color_attributes.render_color_index = 0
    colors = {
        "bark": ((0.17, 0.079, 0.092), (0.55, 0.324, 0.157)),
        "needles": ((0.052, 0.12, 0.18), (0.24, 0.56, 0.43)),
        "leaves": ((0.079, 0.19, 0.174), (0.58, 0.74, 0.28)),
        "shrub": ((0.06, 0.164, 0.164), (0.34, 0.63, 0.302)),
        "berries": ((0.52, 0.065, 0.16), (1.0, 0.52, 0.213)),
    }
    shade, sun = (Vector(rgb) for rgb in colors[kind])
    height = max(v.co.z for v in mesh.vertices)
    for v in mesh.vertices:
        x, y, z = v.co
        if kind == "bark":
            t = 0.46 + 0.25 * math.sin(13 * math.atan2(y, x)) + 0.12 * z / height
        else:
            t = 0.22 + 0.42 * z / height + 0.39 * v.normal.z + 0.23 * noise.noise(v.co * 2.5)
        rgb = shade.lerp(sun, min(1, max(0, t)))
        layer.data[v.index].color_srgb = (*rgb, 1)


def plant_material(name):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.use_backface_culling = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (1, 1, 1, 1)
    shader.inputs["Roughness"].default_value = 0.91
    return mat


def finish(name, parts):
    """parts: list of (bmesh, material). Joins them, scales into the unit box (bottom at -0.5), UVs by cube projection, exports."""
    objs = []
    for bm, mat in parts:
        mesh = bpy.data.meshes.new(name)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(mesh)
        bm.free()
        if mat.name != "rock":
            mesh.update()
            paint_plant(mesh, mat.name)
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        mesh.materials.append(mat)
        for p in mesh.polygons:
            p.use_smooth = mat.name not in ("rock", "bark", "needles")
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
    if tris > 3000 or len(parts) > 2:
        raise ValueError(f"{name}: prop budget exceeded")
    path = os.path.join(OUT, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_vertex_color="ACTIVE")
    print("%-10s %4d triangles -> %s" % (name, tris, path))
    reset()


def tree_oak(seed):
    rnd = random.Random(seed)
    trunk = rooted_trunk(rnd, 0.365, 2.81)
    crown = bmesh.new()
    for k in range(6):
        a = k * math.tau / 6 + rnd.uniform(-0.24, 0.24)
        x, y = math.cos(a), math.sin(a)
        z = rnd.uniform(2.78, 3.51)
        fork = (0.74 * x, 0.74 * y, z - 0.91)
        branch(trunk, (0, 0, 1.32 + 0.13 * k), fork, 0.187, 0.139)
        branch(trunk, fork, (1.29 * x, 1.29 * y, z), 0.142, 0.065)
        blob(crown, (1.19 * x, 1.19 * y, z), rnd.uniform(0.91, 1.24), 0.74, 0.32, seed * 10 + k)
        for j in range(3):
            b = a + (j - 1) * 0.37
            center = (1.85 * math.cos(b), 1.85 * math.sin(b), z + rnd.uniform(-0.24, 0.27))
            blob(crown, center, rnd.uniform(0.39, 0.64), 0.82, 0.22, 33 * k + j)
    for k in range(5):
        a = math.tau * k / 5
        blob(crown, (0.78 * math.cos(a), 0.78 * math.sin(a), 3.84 + 0.2 * math.sin(a)),
             1.16, 0.82, 0.25, seed * 40 + k)
    blob(crown, (0.1, -0.08, 4.38), 1.06, 0.79, 0.22, seed)
    return [(trunk, plant_material("bark")), (crown, plant_material("leaves"))]


def tree_pine(seed):
    rnd = random.Random(seed)
    trunk = rooted_trunk(rnd, 0.24, 4.62)
    crown = bmesh.new()
    # Stagger drooping boughs around the trunk, with a raised ridge on each fan.
    for level, (z, r, count) in enumerate(((1.18, 1.54, 12), (2.01, 1.42, 11), (2.84, 1.21, 10),
                                           (3.61, 0.99, 9), (4.32, 0.73, 8), (4.98, 0.47, 6))):
        for k in range(count):
            a = math.tau * k / count + 0.64 * level
            length = r * rnd.uniform(0.88, 1.09)
            base = z + rnd.uniform(-0.16, 0.16)
            width = length * math.pi / count * 1.35
            rise = 0.61 + length * 0.57

            def point(u, v, h):
                return crown.verts.new((length * u * math.cos(a) - width * v * math.sin(a),
                                        length * u * math.sin(a) + width * v * math.cos(a), base + h * rise))

            root, ridge, tip = point(-0.08, 0, 1), point(0.52, 0, 0.58), point(1.05, 0, 0)
            left, right = point(0.73, -1, 0.18), point(0.73, 1, 0.18)
            bottom = point(0.22, 0, 0.16)
            for side in (left, right):
                for p, q in ((root, ridge), (ridge, tip), (tip, bottom), (bottom, root)):
                    crown.faces.new((side, p, q))
    branch(crown, (0, 0, 4.97), (0.046, 0, 6.16), 0.359, 0.008, 9)
    return [(trunk, plant_material("bark")), (crown, plant_material("needles"))]


def rock(seed, squash):
    bm = bmesh.new()
    blob(bm, (0, 0, 0), 1.0, squash, 0.45, seed, subdiv=2)
    blob(bm, (0.7, 0.2, -0.2), 0.55, squash, 0.4, seed + 5, subdiv=1)
    return [(bm, material("rock", "rock", 0.95))]


def bush(seed):
    rnd = random.Random(seed)
    leaves, berries = bmesh.new(), bmesh.new()
    for k in range(7):
        a = k * math.tau / 7
        x, y = math.cos(a), math.sin(a)
        z = rnd.uniform(0.39, 0.64)
        blob(leaves, (x * 0.61, y * 0.61, z), 0.585, 0.85, 0.32, seed * 7 + k)
        for j in range(3):
            b = a + 0.25 * (j - 1)
            blob(leaves, (math.cos(b) * 0.92, math.sin(b) * 0.92, z + rnd.uniform(-0.15, 0.2)),
                 rnd.uniform(0.265, 0.391), 0.9, 0.3, 23 * k + j, subdiv=1)
        for dx, dz in ((0, 0.061), (-0.074, -0.036), (0.074, -0.036)):
            blob(berries, (1.001 * x - dx * y, 1.001 * y + dx * x, z + 0.348 + dz), 0.077, 1, 0.07, k, subdiv=1)
    for k in range(4):
        a = math.tau * k / 4
        blob(leaves, (0.34 * math.cos(a), 0.34 * math.sin(a), 0.83), 0.577, 0.88, 0.26, 41 * k)
    return [(leaves, plant_material("shrub")), (berries, plant_material("berries"))]


def main():
    reset()
    finish("tree_oak", tree_oak(3))
    finish("tree_pine", tree_pine(5))
    if "--plants-only" not in sys.argv:
        finish("rock_a", rock(7, 0.6))
        finish("rock_b", rock(9, 1.1))
    finish("bush", bush(11))


if __name__ == "__main__":
    main()
