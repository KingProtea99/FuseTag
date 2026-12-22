# The floating capsule character (docs/IMPROVEMENTS_2026-12-09c/03_CHARACTER.md 1): assets/models/characters/capsule/*.glb.
#
#   blender -b -P art/blender/make_capsule_character.py
#
# Separate parts, each at its real size (meters) around its own center, so the view (source/view/Draw.cpp drawCapsuleFigure) places
# and turns them one by one: walking is procedural (hands and feet circle, nothing joins them to the body), the head turns to where
# the player looks, and a downed character falls over part by part. Colors are vertex colors (glTF COLOR_0) on one plain material:
#   body.glb   the capsule (white: the set's color tints it), a darker belt
#   head.glb   a skin colored ball with eyes and a mouth (not tinted)
#   hand.glb   a mitten ball (white: tinted a little)
#   foot.glb   a rounded shoe, longer toward +z (forward)
#   outfit_<set>.glb  untinted clothing attached to the torso
#   prop_<set>.glb  each set's sign on top: a hat, a scarf, a hood, a bandage, a leaf, a crown, a bell, a book
# Coordinates: the engine reads glTF with a z flip, so the engine point (x, y, z) is the Blender point (x, z, y); forward (+z in the
# engine, where the face looks) is Blender +y.
import math
import os

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(PROJECT, "assets", "models", "characters", "capsule")

WHITE = (1.0, 1.0, 1.0, 1.0)
SKIN = (1.0, 0.86, 0.72, 1.0)
DARK = (0.08, 0.07, 0.09, 1.0)
BELT = (0.32, 0.26, 0.36, 1.0)
SHOE = (0.35, 0.27, 0.22, 1.0)
BODY_RADIUS = 0.36
BODY_HEIGHT = 0.95  # the capsule's whole height
HEAD_RADIUS = 0.27


def rgb(c):  # colors below are written as sRGB (as a color picker shows them); Part.add stores them linear
    return c


def srgb_to_linear(c):
    return tuple(((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in c[:3]) + (c[3],)


class Part:
    def __init__(self):
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.color.new("Col")

    def add(self, geom_fn, color, matrix=Matrix.Identity(4), **kw):
        """Adds a primitive made by geom_fn (a bmesh.ops.create_* call) with one color, placed by matrix."""
        before = set(self.bm.faces)
        geom_fn(self.bm, matrix=matrix, **kw)
        linear = srgb_to_linear(color)
        for f in self.bm.faces:
            if f in before:
                continue
            f.smooth = True
            for loop in f.loops:
                loop[self.col] = linear
        return self

    def save(self, name):
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces[:])
        mesh = bpy.data.meshes.new(name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        mesh.materials.append(material())
        if mesh.color_attributes:
            mesh.color_attributes.active_color = mesh.color_attributes[0]
            mesh.color_attributes.render_color_index = 0
        for o in bpy.data.objects:
            o.select_set(o == obj)
        bpy.context.view_layer.objects.active = obj
        path = os.path.join(OUT, name + ".glb")
        try:
            bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_apply=True,
                                      export_vertex_color="ACTIVE")
        except TypeError:
            bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_apply=True,
                                      export_colors=True)
        print("%-20s %5d triangles" % (name + ".glb", sum(len(p.vertices) - 2 for p in mesh.polygons)))
        bpy.data.objects.remove(obj, do_unlink=True)


def material():
    m = bpy.data.materials.get("capsule_vc")
    if m:
        return m
    m = bpy.data.materials.new("capsule_vc")
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = 0.7
    bsdf.inputs["Base Color"].default_value = (1, 1, 1, 1)
    return m


def sphere(bm, matrix, radius, segments=20, rings=12):
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=radius, matrix=matrix)


def cone(bm, matrix, r1, r2, depth, segments=20, cap=True):
    bmesh.ops.create_cone(bm, cap_ends=cap, cap_tris=False, segments=segments, radius1=r1, radius2=r2, depth=depth, matrix=matrix)


def torus(bm, matrix, major, minor, seg=24, ring=8):
    verts = []
    for i in range(seg):
        a = 2 * math.pi * i / seg
        row = []
        for j in range(ring):
            b = 2 * math.pi * j / ring
            r = major + minor * math.cos(b)
            row.append(bm.verts.new(matrix @ Vector((r * math.cos(a), r * math.sin(a), minor * math.sin(b)))))
        verts.append(row)
    for i in range(seg):
        for j in range(ring):
            a, b = verts[i][j], verts[(i + 1) % seg][j]
            c, d = verts[(i + 1) % seg][(j + 1) % ring], verts[i][(j + 1) % ring]
            bm.faces.new((a, b, c, d))


def capsule(bm, matrix, radius, height, segments=24):
    """A capsule along Blender z (the engine's up), centered."""
    rings = 16
    half = height / 2 - radius
    made = bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=radius, matrix=matrix)
    centre = matrix.translation
    for v in made["verts"]:
        local = v.co - centre
        if abs(local.z) < 1e-5:
            continue
        v.co.z += half if local.z > 0 else -half


def at(x, y, z):
    """A translation to the engine point (x, y, z)."""
    return Matrix.Translation((x, z, y))


def scaled(m, sx, sy, sz):
    """Scales by the engine axes (x, y, z)."""
    return m @ Matrix.Diagonal((sx, sz, sy, 1.0))


def body():
    p = Part()
    p.add(capsule, WHITE, at(0, 0, 0), radius=BODY_RADIUS, height=BODY_HEIGHT)
    p.add(cone, BELT, at(0, -0.12, 0), r1=BODY_RADIUS + 0.012, r2=BODY_RADIUS + 0.012, depth=0.07, segments=24)
    # Layered collar. Badges belong to the outfit so they do not pierce the mantle.
    p.add(torus, BELT, at(0, 0.35, 0), major=0.245, minor=0.055)
    p.add(torus, WHITE, at(0, 0.39, 0), major=0.218, minor=0.044)
    for y in (0.11, 0.015):
        p.add(sphere, BELT, at(0, y, BODY_RADIUS), radius=0.029, segments=10, rings=6)
    p.add(bmesh_cube, WHITE, scaled(at(0, -0.12, 0.374), 0.116, 0.088, 0.026))
    p.save("body")


def head():
    p = Part()
    hair = (0.29, 0.16, 0.20, 1)
    blush = (1, 0.55, 0.46, 1)

    def oval(color, pos, radii, tilt=0):
        transform = at(*pos) @ Matrix.Rotation(tilt, 4, 'Y')
        p.add(sphere, color, scaled(transform, *radii), radius=1, segments=12, rings=8)

    p.add(sphere, SKIN, at(0, 0, 0), radius=HEAD_RADIUS, segments=24, rings=16)
    p.add(sphere, hair, scaled(at(0, 0.025, -0.062), 1.04, 0.94, 0.89), radius=HEAD_RADIUS)
    for side in (-1, 1):
        oval(SKIN, (side * 0.26, -0.038, 0.04), (0.05, 0.064, 0.041))
        oval(blush, (side * 0.275, -0.038, 0.071), (0.022, 0.032, 0.012))
        oval(hair, (side * 0.224, 0.071, 0.091), (0.048, 0.115, 0.083), -side * 0.28)
        oval(DARK, (side * 0.098, 0.009, 0.248), (0.036, 0.053, 0.023))
        oval(WHITE, (side * 0.098 - 0.008, 0.028, 0.269), (0.012, 0.013, 0.006))
        oval(blush, (side * 0.152, -0.056, 0.215), (0.042, 0.022, 0.023))
    oval(hair, (-0.078, 0.165, 0.187), (0.121, 0.053, 0.046), -0.39)
    oval(hair, (0.09, 0.164, 0.181), (0.097, 0.046, 0.043), 0.48)
    oval(DARK, (0, -0.069, 0.26), (0.037, 0.029, 0.012))
    oval(blush, (0, -0.08, 0.269), (0.021, 0.011, 0.005))
    p.save("head")


def hand():
    p = Part()
    p.add(sphere, WHITE, scaled(at(0, 0, 0), 1.0, 1.05, 0.95), radius=0.1, segments=16, rings=10)
    p.add(sphere, WHITE, at(0.0, 0.03, 0.07), radius=0.045, segments=10, rings=6)  # thumb
    p.add(torus, BELT, at(0, 0.069, 0), major=0.074, minor=0.016, seg=16, ring=6)
    p.save("hand")


def foot():
    p = Part()
    p.add(sphere, SHOE, scaled(at(0, 0, 0.02), 1.0, 0.7, 1.55), radius=0.1, segments=16, rings=10)
    p.add(cone, DARK, scaled(at(0, -0.06, 0.02), 1.0, 1.0, 1.5), r1=0.1, r2=0.1, depth=0.02, segments=16)  # sole
    p.add(torus, WHITE, at(0, 0.05, -0.032), major=0.067, minor=0.017, seg=16, ring=6)
    p.save("foot")


TOP = HEAD_RADIUS  # props sit around a head at the origin (the view draws them with the head)


GOLD = (1, 0.74, 0.27, 1)
CREAM = (1, 0.93, 0.78, 1)
INK = (0.19, 0.13, 0.26, 1)
RUBY = (0.77, 0.14, 0.22, 1)
ICE = (0.29, 0.63, 0.87, 1)
MINT = (0.21, 0.64, 0.54, 1)
LEAF = (0.54, 0.79, 0.24, 1)


def puff(p, color, pos, radii, angle=0):
    m = at(*pos) @ Matrix.Rotation(angle, 4, "Y")
    p.add(sphere, color, scaled(m, *radii), radius=1, segments=12, rings=8)


def panel(p, color, pos, size, angle=0):
    m = at(*pos) @ Matrix.Rotation(angle, 4, "Y")
    p.add(bmesh_cube, color, scaled(m, *size))


def piping(p, color, y, radius, width):
    p.add(torus, color, at(0, y, 0), major=radius, minor=width, seg=24, ring=6)


def mantle(bm, matrix, lobes, drop, flare, edge):
    # Closed shoulder shell with a scalloped hem. The binding follows the same curve.
    rows = []
    profile = [(0.234, 0.38), (0.334, 0.30), (flare, 0.19), (flare - 0.022, 0.19), (0.22, 0.36)]
    if edge:
        profile = [(flare + 0.002, 0.22), (flare + 0.006, 0.185), (flare - 0.023, 0.185), (flare - 0.023, 0.22)]
    for i in range(lobes * 6):
        a = math.tau * i / (lobes * 6)
        depth = drop * (0.5 + 0.5 * math.cos(lobes * a))
        rows.append([bm.verts.new(matrix @ Vector((r * math.sin(a), r * math.cos(a), y - (depth if y < 0.25 else 0))))
                     for r, y in profile])
    for i, row in enumerate(rows):
        prev = rows[i - 1]
        for j in range(len(row)):
            bm.faces.new((prev[j - 1], prev[j], row[j], row[j - 1]))


def costume(name):
    p = Part()
    # Keep the lower torso visible for the player's set color.
    if name in ("flame", "shadow", "bell", "mirror"):
        cloth, trim, lobes, drop, flare = {
            "flame": ((0.64, 0.12, 0.16, 1), GOLD, 6, 0.12, 0.398),
            "shadow": (INK, (0.75, 0.43, 1, 1), 8, 0.19, 0.416),
            "bell": (RUBY, CREAM, 10, 0.09, 0.394),
            "mirror": ((0.21, 0.32, 0.55, 1), WHITE, 4, 0.085, 0.384),
        }[name]
        for edge, color in ((False, cloth), (True, trim)):
            p.add(mantle, color, lobes=lobes, drop=drop, flare=flare, edge=edge)
        piping(p, trim, 0.374, 0.25, 0.023)
        if name == "bell":
            for i in range(lobes):
                a = math.tau * i / lobes
                p.add(sphere, GOLD, at(flare * math.sin(a), 0.09, flare * math.cos(a)), radius=0.037, segments=10, rings=6)
        elif name == "shadow":
            for side in (-1, 1):
                puff(p, trim, (0.108 * side, 0.155, -0.411), (0.064, 0.023, 0.015), 0.38 * side)
        elif name == "mirror":
            for side in (-1, 1):
                puff(p, WHITE, (side * 0.326, 0.257, 0), (0.116, 0.094, 0.187), side * 0.25)
                panel(p, ICE, (0, 0.212, side * 0.398), (0.105, 0.105, 0.033), math.pi / 4)
        else:
            for side in (-1, 1):
                puff(p, GOLD, (0, 0.193, side * 0.401), (0.084, 0.084, 0.024))
                puff(p, RUBY, (0, 0.193, side * 0.425), (0.05, 0.05, 0.018))
    elif name == "frost":
        for i in range(14):
            a = math.tau * i / 14
            puff(p, WHITE, (0.308 * math.sin(a), 0.302, 0.308 * math.cos(a)), (0.093, 0.098, 0.093))
        for side in (-1, 1):
            puff(p, ICE, (side * 0.097, 0.114, -0.368), (0.081, 0.208, 0.04), -side * 0.22)
        piping(p, WHITE, -0.169, 0.354, 0.026)
    elif name == "vine":
        for i in range(12):
            a = math.tau * i / 12
            m = Matrix.Rotation(a, 4, "Z") @ at(0, 0.272, 0.31) @ Matrix.Rotation(0.52, 4, "X")
            p.add(sphere, LEAF if i % 2 else MINT, scaled(m, 0.102, 0.165, 0.043), radius=1, segments=12, rings=8)
        for side in (-1, 1):
            for i in range(5):
                a = math.tau * i / 5
                puff(p, CREAM, (0.065 * math.sin(a), 0.216 + 0.065 * math.cos(a), side * 0.391), (0.048, 0.048, 0.024))
            puff(p, GOLD, (0, 0.216, side * 0.42), (0.046, 0.046, 0.028))
    elif name == "wind":
        piping(p, MINT, 0.33, 0.288, 0.054)
        for side in (-1, 1):
            for i in range(3):
                puff(p, CREAM if i == 0 else WHITE, (side * (0.317 - i * 0.035), 0.275 - i * 0.088, -0.205),
                     (0.068, 0.235 - i * 0.032, 0.055), side * 0.86)
            puff(p, GOLD, (side * 0.247, 0.167, -0.263), (0.068, 0.068, 0.044))
    elif name == "book":
        for side in (-1, 1):
            for front in (-1, 1):
                puff(p, INK, (side * 0.199, 0.105, front * 0.277), (0.054, 0.27, 0.047), -side * 0.154)
            panel(p, GOLD, (side * 0.196, 0.088, 0.32), (0.088, 0.066, 0.022))
        panel(p, INK, (0, 0.06, -0.366), (0.46, 0.43, 0.186))
        panel(p, (0.55, 0.26, 0.16, 1), (0, 0.151, -0.464), (0.474, 0.218, 0.049))
        panel(p, GOLD, (0, 0.045, -0.503), (0.1, 0.1, 0.034), math.pi / 4)
        for i, color in enumerate((RUBY, CREAM, MINT)):
            panel(p, color, (0, 0.29 + i * 0.041, -0.345), (0.416 - i * 0.034, 0.04, 0.183))
    if name in ("wind", "book"):
        for color, offset, size in ((INK, 0.337, 0.14), (GOLD, 0.359, 0.085)):
            badge = at(0, 0.26, offset) @ Matrix.Rotation(0.41, 4, "X") @ Matrix.Rotation(math.pi / 4, 4, "Y")
            p.add(bmesh_cube, color, scaled(badge, size, size, 0.036))
    p.save("outfit_" + name)


def prop_flame():  # a wizard hat
    p = Part()
    red, band = rgb((0.95, 0.42, 0.16, 1)), rgb((0.98, 0.8, 0.3, 1))
    p.add(cone, red, at(0, TOP + 0.02, 0), r1=0.42, r2=0.40, depth=0.03, segments=28)
    p.add(cone, red, at(0, TOP + 0.24, 0), r1=0.24, r2=0.0, depth=0.44, segments=24)
    p.add(cone, band, at(0, TOP + 0.07, 0), r1=0.235, r2=0.22, depth=0.06, segments=24)
    piping(p, GOLD, TOP + 0.02, 0.408, 0.015)
    for side in (-1, 1):
        panel(p, RUBY, (0, TOP + 0.092, side * 0.229), (0.095, 0.095, 0.035), math.pi / 4)
        panel(p, CREAM, (0, TOP + 0.092, side * 0.251), (0.055, 0.055, 0.019), math.pi / 4)
    p.save("prop_flame")


def prop_frost():  # a scarf with a hanging end
    p = Part()
    blue, white = rgb((0.56, 0.79, 0.9, 1)), WHITE
    p.add(torus, blue, at(0, -TOP + 0.02, 0), major=0.24, minor=0.065)
    p.add(sphere, blue, scaled(at(0.13, -TOP - 0.12, 0.19), 0.6, 1.6, 0.35), radius=0.08, segments=12, rings=8)
    p.add(sphere, white, at(0, TOP + 0.02, 0), radius=0.07, segments=12, rings=8)  # a pompom on a beanie
    p.add(sphere, blue, scaled(at(0, TOP - 0.1, 0), 1.0, 0.55, 1.0), radius=HEAD_RADIUS + 0.02, segments=24, rings=12)
    piping(p, WHITE, 0.129, 0.278, 0.034)
    for side in (-1, 1):
        puff(p, ICE, (side * 0.27, 0.02, 0), (0.066, 0.109, 0.099))
        puff(p, WHITE, (side * 0.308, 0.02, 0), (0.047, 0.078, 0.075))
    p.save("prop_frost")


def prop_shadow():  # a pointed hood
    p = Part()
    dark = rgb((0.32, 0.2, 0.5, 1))
    p.add(sphere, dark, scaled(at(0, 0.03, -0.04), 1.08, 1.05, 1.08), radius=HEAD_RADIUS + 0.03, segments=24, rings=14)
    # open in front: the face looks out of the hood (Blender +y is forward, z is up)
    front = [f for f in p.bm.faces if f.calc_center_median().y > 0.06 and f.calc_center_median().z < 0.17]
    bmesh.ops.delete(p.bm, geom=front, context="FACES")
    p.add(cone, dark, at(0, TOP + 0.12, -0.08), r1=0.12, r2=0.0, depth=0.22, segments=16)
    for side in (-1, 1):
        m = at(side * 0.213, 0.28, 0) @ Matrix.Rotation(side * 0.34, 4, "Y")
        p.add(cone, INK, m, r1=0.115, r2=0.014, depth=0.26, segments=10)
        p.add(cone, (0.76, 0.43, 1, 1), m @ at(0, -0.015, 0.045), r1=0.069, r2=0.007, depth=0.167, segments=10)
    p.save("prop_shadow")


def prop_vine():  # a leafy bandage band
    p = Part()
    band, leaf = rgb((0.92, 0.88, 0.78, 1)), rgb((0.42, 0.62, 0.3, 1))
    p.add(cone, band, at(0, 0.11, 0), r1=HEAD_RADIUS - 0.005, r2=HEAD_RADIUS - 0.035, depth=0.07, segments=24)
    for a in (-0.6, 0.0, 0.6):
        p.add(sphere, leaf, scaled(at(math.sin(a) * 0.12, TOP + 0.03, -0.05 + math.cos(a) * 0.04), 0.5, 0.25, 1.0), radius=0.09,
              segments=10, rings=6)
    for side in (-1, 1):
        puff(p, LEAF, (side * 0.094, 0.368, 0), (0.067, 0.154, 0.037), side * 0.99)
    puff(p, MINT, (0, 0.314, 0), (0.024, 0.107, 0.024))
    p.save("prop_vine")


def prop_wind():  # a cap with a feather
    p = Part()
    teal, feather = rgb((0.5, 0.82, 0.73, 1)), WHITE
    p.add(sphere, teal, scaled(at(0, TOP - 0.08, 0), 1.0, 0.6, 1.0), radius=HEAD_RADIUS + 0.02, segments=24, rings=12)
    p.add(cone, teal, scaled(at(0, TOP - 0.13, 0.2), 1.0, 1.0, 0.6), r1=0.18, r2=0.18, depth=0.02, segments=20)  # visor
    p.add(sphere, feather, scaled(at(0.244, 0.311, -0.05) @ Matrix.Rotation(0.6, 4, "Y"), 0.55, 1.86, 0.35), radius=0.1,
          segments=10, rings=6)
    piping(p, MINT, 0.156, 0.278, 0.023)
    puff(p, GOLD, (0.21, 0.193, 0.174), (0.057, 0.057, 0.032))
    p.save("prop_wind")


def prop_mirror():  # a silver crown
    p = Part()
    silver, gem = rgb((0.86, 0.9, 0.96, 1)), rgb((0.55, 0.75, 1.0, 1))
    p.add(cone, silver, at(0, TOP - 0.02, 0), r1=0.17, r2=0.19, depth=0.09, segments=20)
    for k in range(5):
        a = 2 * math.pi * k / 5
        p.add(cone, silver, at(math.sin(a) * 0.17, TOP + 0.07, math.cos(a) * 0.17), r1=0.035, r2=0.0, depth=0.1, segments=8)
    p.add(sphere, gem, at(0, TOP - 0.01, 0.19), radius=0.03, segments=10, rings=6)
    piping(p, GOLD, 0.207, 0.178, 0.017)
    for side in (-1, 1):
        panel(p, ICE, (0, 0.302, side * 0.182), (0.088, 0.088, 0.039), math.pi / 4)
        puff(p, silver, (side * 0.179, 0.337, 0), (0.042, 0.127, 0.043), side * 0.38)
    p.save("prop_mirror")


def prop_bell():  # a jester bell cap
    p = Part()
    gold, red = rgb((0.79, 0.6, 0.25, 1)), rgb((0.7, 0.18, 0.2, 1))
    p.add(sphere, red, scaled(at(0, TOP - 0.08, 0), 1.0, 0.6, 1.0), radius=HEAD_RADIUS + 0.02, segments=24, rings=12)
    p.add(cone, gold, at(0, TOP + 0.08, 0), r1=0.09, r2=0.035, depth=0.12, segments=16)
    p.add(sphere, gold, at(0, TOP + 0.16, 0), radius=0.035, segments=10, rings=6)
    piping(p, GOLD, 0.138, 0.273, 0.026)
    for side in (-1, 1):
        puff(p, red, (side * 0.242, 0.27, 0), (0.077, 0.153, 0.084), -side * 1.05)
        puff(p, GOLD, (side * 0.358, 0.164, 0), (0.071, 0.077, 0.071))
        piping_center = at(side * 0.358, 0.136, 0)
        p.add(torus, INK, piping_center, major=0.065, minor=0.008, seg=12, ring=5)
    p.save("prop_bell")


def prop_book():  # a book balanced on the head
    p = Part()
    cover, pages = rgb((0.6, 0.38, 0.24, 1)), rgb((0.95, 0.92, 0.82, 1))
    m = Matrix.Rotation(0.3, 4, "Z")
    p.add(bmesh_cube, cover, m @ scaled(at(0, TOP + 0.03, 0), 0.34, 0.06, 0.26))
    p.add(bmesh_cube, pages, m @ scaled(at(0.012, TOP + 0.03, 0), 0.32, 0.045, 0.27))
    panel(p, RUBY, (0, 0.346, 0), (0.394, 0.044, 0.286))
    panel(p, CREAM, (0, 0.378, 0), (0.354, 0.034, 0.26))
    panel(p, RUBY, (0, 0.404, 0), (0.394, 0.019, 0.286))
    for side in (-1, 1):
        p.add(torus, INK, at(side * 0.103, 0.01, 0.278) @ Matrix.Rotation(math.pi / 2, 4, "X"),
              major=0.088, minor=0.012, seg=20, ring=6)
    panel(p, GOLD, (0, 0.016, 0.279), (0.046, 0.016, 0.015))
    p.save("prop_book")


def bmesh_cube(bm, matrix):
    bmesh.ops.create_cube(bm, size=1.0, matrix=matrix)


def main():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    os.makedirs(OUT, exist_ok=True)
    for fn in (body, head, hand, foot, prop_flame, prop_frost, prop_shadow, prop_vine, prop_wind, prop_mirror, prop_bell, prop_book):
        fn()
    for name in ("flame", "frost", "shadow", "vine", "wind", "mirror", "bell", "book"):
        costume(name)


if __name__ == "__main__":
    main()
