# The textured map meshes of Map 1 (docs/IMPROVEMENTS_2026-12-09b.md 13): assets/models/environment/academy_<quadrant>_<material>.glb.
#
#   python3 -I art/maps/make_academy_scene.py      # first: writes art/maps/academy_visual.json (and the scene)
#   blender -b -P art/blender/make_map_meshes.py   # then this
#
# Reads the visible boxes and floor quads of academy_visual.json and builds one mesh per (quadrant, material), every vertex already
# where it stands in the world (the scene places these models at the origin, scale 1). UVs are world-space box projections: a face
# uses the two world axes it spans, divided by the meters one texture tile covers (art/textures/make_map_textures.py TEXTURES), so a
# texture has the same scale on every wall and floor and two boxes sharing a face show the same pixels (no z-fighting between them).
# Faces of different materials that would share a plane are kept apart by a few millimetres per material (OFFSET).
# Coordinates: the engine reads glTF with a z flip, so the world point (x, y, z) is the Blender point (x, z, y).
#
# Less artificial ground (docs/IMPROVEMENTS_2026-12-09c/02_TERRAIN.md): every vertex carries a color (glTF COLOR_0, multiplied with the
# texture by the engine). Big floor tops are cut into cells of at most CELL m so that color can vary: a macro variation of two value-noise
# layers (32 m and 128 m) brightens and darkens the ground by about ten percent and shifts it a little warmer or cooler, which breaks the
# repetition of the tiles. Wall faces get a darker foot (a cheap ambient occlusion where they meet the floor). Floor patches (paths, room
# floors) are no longer rectangles: rounded corners and an uneven, noisy edge, a little darker at the rim, so zones blend into each other.
import json
import math
import os
import sys

import bmesh
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
DATA = os.path.join(PROJECT, "art", "maps", "academy_visual.json")
TEX = os.path.join(PROJECT, "assets", "textures", "map")
OUT = os.path.join(PROJECT, "assets", "models", "environment")
sys.path.insert(0, os.path.join(PROJECT, "art", "textures"))

METERS = {"stone_wall": 4.0, "stone_dark": 4.0, "flagstone": 4.0, "cobble": 3.0, "grass": 6.0, "dirt": 5.0, "wood": 2.0, "hedge": 2.0,
          "rock": 8.0, "roof": 4.0, "glass": 4.0, "water": 12.0, "trim": 2.0, "hay": 2.0}  # same as make_map_textures.py TEXTURES
ROUGH = {"glass": 0.25, "water": 0.1, "wood": 0.8, "trim": 0.75}
ORDER = sorted(METERS)
OFFSET = 0.0025  # per material index (m): faces of different materials never share a plane
CELL = 2.0       # m: big horizontal faces are cut into cells this size so the vertex colors can vary
OUTDOOR = {"grass", "dirt", "rock", "hedge"}  # materials that get the stronger macro variation


def hash01(ix, iz, seed):
    h = (ix * 374761393 + iz * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def value_noise(x, z, size, seed):
    gx, gz = x / size, z / size
    ix, iz = math.floor(gx), math.floor(gz)
    fx, fz = gx - ix, gz - iz
    fx, fz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
    a, b = hash01(ix, iz, seed), hash01(ix + 1, iz, seed)
    c, d = hash01(ix, iz + 1, seed), hash01(ix + 1, iz + 1, seed)
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fz  # 0..1


def macro_color(x, y, z, mat, normal_y):
    """The vertex color at a world point: macro brightness and warmth, a darker foot on walls."""
    k = 1.0 if mat in OUTDOOR else 0.55
    bright = 1.0 + k * (0.16 * (value_noise(x, z, 32.0, 1) - 0.5) + 0.12 * (value_noise(x, z, 128.0, 2) - 0.5))
    warm = k * 0.10 * (value_noise(x, z, 48.0, 3) - 0.5)
    r, g, b = bright * (1 + warm), bright * (1 + warm * 0.2), bright * (1 - warm)
    if abs(normal_y) < 0.5:  # a wall face: darker toward its foot (the floor it stands on is a multiple of 4 m or 3.6 m in this map)
        foot = min((y - math.floor(y / 4.0) * 4.0) / 1.2, 1.0) if y >= 0 else 1.0
        ao = 0.78 + 0.22 * foot
        r, g, b = r * ao, g * ao, b * ao
    return (min(r, 1.0), min(g, 1.0), min(b, 1.0), 1.0)


def split_face(pts, n):
    """A horizontal quad bigger than CELL is cut into a grid of cells (same plane, same winding)."""
    if abs(n[1]) < 0.99:
        return [pts]
    xs, zs = [p[0] for p in pts], [p[2] for p in pts]
    x0, x1, z0, z1, y = min(xs), max(xs), min(zs), max(zs), pts[0][1]
    if any(abs(p[1] - y) > 1e-4 for p in pts) or (x1 - x0 <= CELL and z1 - z0 <= CELL):
        return [pts]
    nx, nz = max(1, int(math.ceil((x1 - x0) / CELL))), max(1, int(math.ceil((z1 - z0) / CELL)))
    out = []
    for i in range(nx):
        for j in range(nz):
            a0, a1 = x0 + (x1 - x0) * i / nx, x0 + (x1 - x0) * (i + 1) / nx
            b0, b1 = z0 + (z1 - z0) * j / nz, z0 + (z1 - z0) * (j + 1) / nz
            out.append([(a0, y, b0), (a1, y, b0), (a1, y, b1), (a0, y, b1)])
    return out


def organic_patch(x0, x1, z0, z1, y):
    """A floor patch as a fan of triangles: a rounded rectangle whose edge wanders inward by noise (never outward, so it stays off
    the walls). Returns (centre, ring of edge points)."""
    w, d = x1 - x0, z1 - z0
    r = max(0.2, min(1.6, w * 0.25, d * 0.25))
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
    ring = []
    perim = 2 * (w + d)
    steps = max(16, int(perim / 0.5))
    for k in range(steps):
        t = k / steps * perim
        # walk the rectangle's edge counter-clockwise from (x0, z0)
        if t < w:
            px, pz = x0 + t, z0
        elif t < w + d:
            px, pz = x1, z0 + (t - w)
        elif t < 2 * w + d:
            px, pz = x1 - (t - w - d), z1
        else:
            px, pz = x0, z1 - (t - 2 * w - d)
        # round the corners: pull points within r of a corner onto the corner's circle
        qx, qz = min(max(px, x0 + r), x1 - r), min(max(pz, z0 + r), z1 - r)
        dx, dz = px - qx, pz - qz
        dist = math.hypot(dx, dz)
        if dist > r:
            px, pz = qx + dx / dist * r, qz + dz / dist * r
        # wander inward
        inward = min(0.45, min(w, d) * 0.12) * value_noise(px * 1.7, pz * 1.7, 1.0, 7)
        vx, vz = cx - px, cz - pz
        vl = math.hypot(vx, vz) or 1.0
        ring.append((px + vx / vl * inward, y, pz + vz / vl * inward))
    return (cx, y, cz), ring


def rotate(q, v):
    x, y, z, w = q
    tx = 2 * (y * v[2] - z * v[1])
    ty = 2 * (z * v[0] - x * v[2])
    tz = 2 * (x * v[1] - y * v[0])
    return (v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz), v[2] + w * tz + (x * ty - y * tx))


def group_of(cx, cz, groups):
    return groups[(1 if cx >= 0 else 0) + (2 if cz >= 0 else 0)]


def uv_for(p, n, mat):
    """World-space box projection: the face's two other axes, in tiles."""
    m = METERS[mat]
    ax = max(range(3), key=lambda k: abs(n[k]))
    if ax == 0:
        return (p[2] / m, p[1] / m)
    if ax == 1:
        return (p[0] / m, p[2] / m)
    return (p[0] / m, p[1] / m)


def main():
    data = json.load(open(DATA))
    floors, groups = data["floors"], data["groups"]
    # floors lists each slab's bottom and top in pairs (-5/-4, -0.4/0, 3.6/4 ...): things rest on the tops and on the lowest level
    ordered = sorted(floors)
    resting = set(ordered[1::2]) | {ordered[0]}
    faces = {}  # (group, material) -> list of (4 world points, world normal)

    def emit(group, mat, pts, normal, rim=None):
        for part in (split_face(pts, normal) if rim is None else [pts]):
            faces.setdefault((group, mat), []).append((part, normal, rim))

    for item in data["items"]:
        if item[0] == "quad":
            _, mat, x0, x1, z0, z1, y = item
            y += ORDER.index(mat) * 0.0005
            centre, ring = organic_patch(x0, x1, z0, z1, y)
            g = group_of((x0 + x1) / 2, (z0 + z1) / 2, groups)
            for k in range(len(ring)):
                emit(g, mat, [centre, ring[k], ring[(k + 1) % len(ring)]], (0, 1, 0), rim=(False, True, True))
            continue
        _, top, side, c, size, rot = item
        group = group_of(c[0], c[2], groups)
        turned = abs(rot[3]) < 0.9999
        for mat_face in ("top", "side", "bottom"):
            mat = top if mat_face == "top" else side
            g = ORDER.index(mat) * OFFSET
            hx, hy, hz = size[0] / 2 + g, size[1] / 2, size[2] / 2 + g
            lifted = (hy + g if mat_face == "top" else hy)
            # local faces: (normal, 4 corners) in the box's own frame
            local = []
            if mat_face == "top":
                local.append(((0, 1, 0), [(-hx, lifted, -hz), (hx, lifted, -hz), (hx, lifted, hz), (-hx, lifted, hz)]))
            elif mat_face == "bottom":
                bottom_y = c[1] - size[1] / 2
                # Standing on a floor slab's top (a wall, a prop) or on the lowest level: never seen. A slab's own bottom (-0.4, 3.6 ...)
                # is the ceiling of the level below and must stay, or the map is see-through looking up from the basement
                if not turned and any(abs(bottom_y - f) < 0.02 for f in resting):
                    continue
                local.append(((0, -1, 0), [(-hx, -hy, hz), (hx, -hy, hz), (hx, -hy, -hz), (-hx, -hy, -hz)]))
            else:
                local += [((1, 0, 0), [(hx, -hy, -hz), (hx, -hy, hz), (hx, lifted, hz), (hx, lifted, -hz)]),
                          ((-1, 0, 0), [(-hx, -hy, hz), (-hx, -hy, -hz), (-hx, lifted, -hz), (-hx, lifted, hz)]),
                          ((0, 0, 1), [(hx, -hy, hz), (-hx, -hy, hz), (-hx, lifted, hz), (hx, lifted, hz)]),
                          ((0, 0, -1), [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, lifted, -hz), (-hx, lifted, -hz)])]
            for n, corners in local:
                wn = rotate(rot, n)
                pts = [tuple(c[k] + rotate(rot, p)[k] for k in range(3)) for p in corners]
                emit(group, mat, pts, wn)

    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    os.makedirs(OUT, exist_ok=True)
    images = {}
    total = 0
    for (group, mat), quads in sorted(faces.items()):
        bm = bmesh.new()
        uv = bm.loops.layers.uv.new("UVMap")
        col = bm.loops.layers.color.new("Col")
        for pts, n, rim in quads:
            verts = [bm.verts.new((p[0], p[2], p[1])) for p in pts]  # world (x, y, z) -> Blender (x, z, y)
            f = bm.faces.new(verts)
            f.normal_update()
            want = (n[0], n[2], n[1])
            if f.normal.dot(want) < 0:
                f.normal_flip()
            for k, loop in enumerate(f.loops):
                p = loop.vert.co
                loop[uv].uv = uv_for((p.x, p.z, p.y), n, mat)
                c = macro_color(p.x, p.z, p.y, mat, n[1])
                if rim is not None:  # a patch's edge: a little darker, so it sinks into the ground around it
                    at = min(range(len(pts)), key=lambda i: (pts[i][0] - p.x) ** 2 + (pts[i][2] - p.y) ** 2)
                    if rim[at]:
                        c = (c[0] * 0.8, c[1] * 0.8, c[2] * 0.8, 1.0)
                loop[col] = c
        mesh = bpy.data.meshes.new("%s_%s" % (group, mat))
        bm.to_mesh(mesh)
        bm.free()
        if mesh.color_attributes:
            mesh.color_attributes.active_color = mesh.color_attributes[0]
            mesh.color_attributes.render_color_index = 0
        obj = bpy.data.objects.new(mesh.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        mesh.materials.append(material(mat, images))
        total += sum(len(q[0]) - 2 for q in quads)
        for o in bpy.data.objects:
            o.select_set(o == obj)
        bpy.context.view_layer.objects.active = obj
        path = os.path.join(OUT, "%s_%s.glb" % (group, mat))
        try:
            bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_apply=True,
                                      export_image_format="AUTO", export_vertex_color="ACTIVE")
        except TypeError:  # older exporters: colors are written when present
            bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_apply=True,
                                      export_image_format="AUTO", export_colors=True)
        bpy.data.objects.remove(obj, do_unlink=True)
        print("%-24s %5d triangles" % (os.path.basename(path), sum(len(q[0]) - 2 for q in quads)))
    print("map meshes: %d files, %d triangles" % (len(faces), total))


def material(name, images):
    m = bpy.data.materials.get("map_" + name)
    if m:
        return m
    m = bpy.data.materials.new("map_" + name)
    m.use_nodes = True
    m.use_backface_culling = True  # single sided: the engine culls back faces anyway
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = ROUGH.get(name, 0.92)
    col = nt.nodes.new("ShaderNodeTexImage")
    col.image = bpy.data.images.load(os.path.join(TEX, name + "_c.png"))
    nt.links.new(col.outputs["Color"], bsdf.inputs["Base Color"])
    nrm = nt.nodes.new("ShaderNodeTexImage")
    nrm.image = bpy.data.images.load(os.path.join(TEX, name + "_n.png"))
    nrm.image.colorspace_settings.name = "Non-Color"
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return m


if __name__ == "__main__":
    main()
