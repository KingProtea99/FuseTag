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
BELT = (0.55, 0.5, 0.48, 1.0)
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
    p.add(sphere, BELT, at(0, -0.12, BODY_RADIUS + 0.01), radius=0.045, segments=10, rings=6)  # a buckle in front
    p.save("body")


def head():
    p = Part()
    p.add(sphere, SKIN, at(0, 0, 0), radius=HEAD_RADIUS, segments=24, rings=16)
    for side in (-1, 1):
        p.add(sphere, DARK, scaled(at(side * 0.095, 0.03, HEAD_RADIUS - 0.03), 1.0, 1.45, 0.6), radius=0.042, segments=12, rings=8)
        p.add(sphere, WHITE, at(side * 0.085, 0.055, HEAD_RADIUS - 0.006), radius=0.012, segments=8, rings=6)  # eye shine
        p.add(sphere, (1.0, 0.6, 0.55, 1.0), scaled(at(side * 0.16, -0.06, HEAD_RADIUS - 0.07), 1.0, 0.6, 0.4), radius=0.04,
              segments=10, rings=6)  # cheeks
    p.add(sphere, DARK, scaled(at(0, -0.075, HEAD_RADIUS - 0.02), 1.6, 0.45, 0.5), radius=0.03, segments=12, rings=6)  # mouth
    p.save("head")


def hand():
    p = Part()
    p.add(sphere, WHITE, scaled(at(0, 0, 0), 1.0, 1.05, 0.95), radius=0.1, segments=16, rings=10)
    p.add(sphere, WHITE, at(0.0, 0.03, 0.07), radius=0.045, segments=10, rings=6)  # thumb
    p.save("hand")


def foot():
    p = Part()
    p.add(sphere, SHOE, scaled(at(0, 0, 0.02), 1.0, 0.7, 1.55), radius=0.1, segments=16, rings=10)
    p.add(cone, DARK, scaled(at(0, -0.06, 0.02), 1.0, 1.0, 1.5), r1=0.1, r2=0.1, depth=0.02, segments=16)  # sole
    p.save("foot")


TOP = HEAD_RADIUS  # props sit around a head at the origin (the view draws them with the head)


def prop_flame():  # a wizard hat
    p = Part()
    red, band = rgb((0.95, 0.42, 0.16, 1)), rgb((0.98, 0.8, 0.3, 1))
    p.add(cone, red, at(0, TOP + 0.02, 0), r1=0.42, r2=0.40, depth=0.03, segments=28)
    p.add(cone, red, at(0, TOP + 0.24, 0), r1=0.24, r2=0.0, depth=0.44, segments=24)
    p.add(cone, band, at(0, TOP + 0.07, 0), r1=0.235, r2=0.22, depth=0.06, segments=24)
    p.save("prop_flame")


def prop_frost():  # a scarf with a hanging end
    p = Part()
    blue, white = rgb((0.56, 0.79, 0.9, 1)), WHITE
    p.add(torus, blue, at(0, -TOP + 0.02, 0), major=0.24, minor=0.065)
    p.add(sphere, blue, scaled(at(0.13, -TOP - 0.12, 0.19), 0.6, 1.6, 0.35), radius=0.08, segments=12, rings=8)
    p.add(sphere, white, at(0, TOP + 0.02, 0), radius=0.07, segments=12, rings=8)  # a pompom on a beanie
    p.add(sphere, blue, scaled(at(0, TOP - 0.1, 0), 1.0, 0.55, 1.0), radius=HEAD_RADIUS + 0.02, segments=24, rings=12)
    p.save("prop_frost")


def prop_shadow():  # a pointed hood
    p = Part()
    dark = rgb((0.32, 0.2, 0.5, 1))
    p.add(sphere, dark, scaled(at(0, 0.03, -0.04), 1.08, 1.05, 1.08), radius=HEAD_RADIUS + 0.03, segments=24, rings=14)
    # open in front: the face looks out of the hood (Blender +y is forward, z is up)
    front = [f for f in p.bm.faces if f.calc_center_median().y > 0.06 and f.calc_center_median().z < 0.17]
    bmesh.ops.delete(p.bm, geom=front, context="FACES")
    p.add(cone, dark, at(0, TOP + 0.12, -0.08), r1=0.12, r2=0.0, depth=0.22, segments=16)
    p.save("prop_shadow")


def prop_vine():  # a leafy bandage band
    p = Part()
    band, leaf = rgb((0.92, 0.88, 0.78, 1)), rgb((0.42, 0.62, 0.3, 1))
    p.add(cone, band, at(0, 0.11, 0), r1=HEAD_RADIUS - 0.005, r2=HEAD_RADIUS - 0.035, depth=0.07, segments=24)
    for a in (-0.6, 0.0, 0.6):
        p.add(sphere, leaf, scaled(at(math.sin(a) * 0.12, TOP + 0.03, -0.05 + math.cos(a) * 0.04), 0.5, 0.25, 1.0), radius=0.09,
              segments=10, rings=6)
    p.save("prop_vine")


def prop_wind():  # a cap with a feather
    p = Part()
    teal, feather = rgb((0.5, 0.82, 0.73, 1)), WHITE
    p.add(sphere, teal, scaled(at(0, TOP - 0.08, 0), 1.0, 0.6, 1.0), radius=HEAD_RADIUS + 0.02, segments=24, rings=12)
    p.add(cone, teal, scaled(at(0, TOP - 0.13, 0.2), 1.0, 1.0, 0.6), r1=0.18, r2=0.18, depth=0.02, segments=20)  # visor
    p.add(sphere, feather, Matrix.Rotation(-0.6, 4, "Y") @ scaled(at(0.18, TOP + 0.1, -0.05), 0.25, 1.8, 0.45), radius=0.1,
          segments=10, rings=6)
    p.save("prop_wind")


def prop_mirror():  # a silver crown
    p = Part()
    silver, gem = rgb((0.86, 0.9, 0.96, 1)), rgb((0.55, 0.75, 1.0, 1))
    p.add(cone, silver, at(0, TOP - 0.02, 0), r1=0.17, r2=0.19, depth=0.09, segments=20)
    for k in range(5):
        a = 2 * math.pi * k / 5
        p.add(cone, silver, at(math.sin(a) * 0.17, TOP + 0.07, math.cos(a) * 0.17), r1=0.035, r2=0.0, depth=0.1, segments=8)
    p.add(sphere, gem, at(0, TOP - 0.01, 0.19), radius=0.03, segments=10, rings=6)
    p.save("prop_mirror")


def prop_bell():  # a jester bell cap
    p = Part()
    gold, red = rgb((0.79, 0.6, 0.25, 1)), rgb((0.7, 0.18, 0.2, 1))
    p.add(sphere, red, scaled(at(0, TOP - 0.08, 0), 1.0, 0.6, 1.0), radius=HEAD_RADIUS + 0.02, segments=24, rings=12)
    p.add(cone, gold, at(0, TOP + 0.08, 0), r1=0.09, r2=0.035, depth=0.12, segments=16)
    p.add(sphere, gold, at(0, TOP + 0.16, 0), radius=0.035, segments=10, rings=6)
    p.save("prop_bell")


def prop_book():  # a book balanced on the head
    p = Part()
    cover, pages = rgb((0.6, 0.38, 0.24, 1)), rgb((0.95, 0.92, 0.82, 1))
    m = Matrix.Rotation(0.3, 4, "Z")
    p.add(bmesh_cube, cover, m @ scaled(at(0, TOP + 0.03, 0), 0.34, 0.06, 0.26))
    p.add(bmesh_cube, pages, m @ scaled(at(0.012, TOP + 0.03, 0), 0.32, 0.045, 0.27))
    p.save("prop_book")


def bmesh_cube(bm, matrix):
    bmesh.ops.create_cube(bm, size=1.0, matrix=matrix)


def main():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    os.makedirs(OUT, exist_ok=True)
    for fn in (body, head, hand, foot, prop_flame, prop_frost, prop_shadow, prop_vine, prop_wind, prop_mirror, prop_bell, prop_book):
        fn()


if __name__ == "__main__":
    main()
