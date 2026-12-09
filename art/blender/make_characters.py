# The eight character forms of docs/IMPROVEMENTS_2026-12-09.md 1 (four pairs: a survivor form and the tagger it turns into).
#
#   blender -b -P art/blender/make_characters.py                 # builds assets/models/characters/forms/<set>_<survivor|tagger>.glb
#   blender -b -P art/blender/make_characters.py -- --sheet out.png   # also renders all eight side by side (workbench, rest pose) for a look
#
# Every form starts from one of the KayKit characters already in assets/models/characters (they all share one 41 bone rig, so kaykit.anim and its
# clips work unchanged), drops the parts that belong to the old look (hat, cape, helmet, skull ...) and adds the set's own parts: simple shapes
# (cones, rings, spheres, boxes) that are skinned to one bone each (weight 1), so they move with the animation. Colors are flat materials.
# Nothing is fixed by hand afterwards: change a number here and rerun. Shapes are made in world coordinates (z up, the character faces -y, its
# right hand is at -x) around the rest pose, and converted to the armature's own space before they are bound.
#
# Common rules of the tagger forms: eyes and the signature prop glow purple (the aura color of view/Vfx.cpp), the warm colors of the survivor form
# are faded. The tagger's height (x1.3) is not in the mesh: tables/sets.table `taggerScale` does it.
import math
import os
import sys

import bpy
import bmesh
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
SOURCE = os.path.join(PROJECT, "assets", "models", "characters")
OUT = os.path.join(SOURCE, "forms")

PURPLE = (0.69, 0.41, 1.0)   # the aura color: eyes and props of the tagger forms glow in it
WAX = (0.91, 0.85, 0.63)
CREAM = (0.95, 0.91, 0.79)
BANDAGE = (0.85, 0.81, 0.68)
BANDAGE_OLD = (0.72, 0.67, 0.52)
WOOD = (0.60, 0.42, 0.24)
ICE = (0.62, 0.88, 1.0)
VOID = (0.03, 0.02, 0.06)

_materials = {}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _materials.clear()


def material(rgb, emit=0.0, name=None):
    key = (tuple(round(c, 3) for c in rgb), round(emit, 2))
    if key in _materials:
        return _materials[key]
    m = bpy.data.materials.new(name or "form_%02x%02x%02x%s" % (int(rgb[0] * 255), int(rgb[1] * 255), int(rgb[2] * 255), "_glow" if emit else ""))
    m.use_nodes = True
    m.use_backface_culling = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
    bsdf.inputs["Roughness"].default_value = 0.8
    bsdf.inputs["Metallic"].default_value = 0.0
    if emit > 0.0:
        bsdf.inputs["Emission Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
        bsdf.inputs["Emission Strength"].default_value = emit
    _materials[key] = m
    return m


class Form:
    def __init__(self, base, name):
        reset()
        bpy.ops.import_scene.gltf(filepath=os.path.join(SOURCE, base + ".glb"))
        for o in [o for o in bpy.data.objects if o.name.startswith("Icosphere")]:  # the importer's bone shape helper
            bpy.data.objects.remove(o, do_unlink=True)
        self.name = name
        self.arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
        self.inv = self.arm.matrix_world.inverted()
        self.parts = 0
        # Parts are authored on the character as it stands in the Idle clip (arms down), not in the T-pose of the rig: a sword that points up
        # there still points up when the arm hangs. Each part is converted back to rest space through its bone's pose before it is bound
        idle = next((a for a in bpy.data.actions if a.name.lower().startswith("idle")), None)
        if idle is not None:
            if self.arm.animation_data is None:
                self.arm.animation_data_create()
            self.arm.animation_data.action = idle
            bpy.context.scene.frame_set(1)
        bpy.context.view_layer.update()
        self.pose = {pb.name: (self.arm.matrix_world @ pb.head, self.arm.matrix_world @ pb.tail, pb.matrix.copy()) for pb in self.arm.pose.bones}
        if idle is not None:
            self.arm.animation_data.action = None

    # ---- the base character
    def mesh(self, part):  # the base mesh whose name contains `part`
        return next((o for o in bpy.data.objects if o.type == "MESH" and part in o.name), None)

    def drop(self, *parts):
        for o in [o for o in bpy.data.objects if o.type == "MESH" and not o.name.startswith(self.name) and any(p in o.name for p in parts)]:
            bpy.data.objects.remove(o, do_unlink=True)

    def recolor(self, part, rgb, emit):
        o = self.mesh(part)
        if o is None:
            return
        o.data.materials.clear()
        o.data.materials.append(material(rgb, emit))

    def bounds(self, part):
        o = self.mesh(part)
        pts = [o.matrix_world @ Vector(c) for c in o.bound_box]
        lo = Vector((min(p[i] for p in pts) for i in range(3)))
        hi = Vector((max(p[i] for p in pts) for i in range(3)))
        return lo, hi

    def bone(self, name):  # head and tail in world space in the Idle pose
        head, tail, _ = self.pose[name]
        return head, tail

    def head(self):  # (center x, center y, top z, bottom z, radius) of the head mesh as it is now (before drop)
        for part in ("Head_Hooded", "Skull", "_Head"):
            if self.mesh(part):
                lo, hi = self.bounds(part)
                return ((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, hi.z, lo.z, (hi.x - lo.x) / 2)
        return (0.0, 0.0, 0.85, 0.65, 0.2)

    # ---- added parts: every shape is made in world space, then bound to one bone
    def add(self, label, shape, loc, scale, color, bone, rot=(0.0, 0.0, 0.0), emit=0.0, minor=0.25):
        bm = bmesh.new()
        if shape == "sphere":
            bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
        elif shape == "cone":
            bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=12, radius1=1.0, radius2=0.0, depth=1.0)
        elif shape == "cyl":
            bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=14, radius1=1.0, radius2=1.0, depth=1.0)
        elif shape == "cube":
            bmesh.ops.create_cube(bm, size=1.0)
        elif shape == "ring":  # a torus lying flat: major radius 1, tube radius `minor`
            seg, tube = 18, 6
            rings = []
            for i in range(seg):
                a = 2 * math.pi * i / seg
                ring = []
                for j in range(tube):
                    b = 2 * math.pi * j / tube
                    r = 1.0 + minor * math.cos(b)
                    ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), minor * math.sin(b))))
                rings.append(ring)
            for i in range(seg):
                for j in range(tube):
                    bm.faces.new((rings[i][j], rings[(i + 1) % seg][j], rings[(i + 1) % seg][(j + 1) % tube], rings[i][(j + 1) % tube]))
        else:
            raise ValueError(shape)
        world = Matrix.Translation(Vector(loc)) @ Euler(rot).to_matrix().to_4x4() @ Matrix.Diagonal(Vector((*scale, 1.0)))
        skin = self.arm.data.bones[bone].matrix_local @ self.pose[bone][2].inverted()  # rest = skin(bone) applied to the posed shape
        bmesh.ops.transform(bm, matrix=skin @ self.inv @ world, verts=bm.verts)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        mesh = bpy.data.meshes.new("%s_%s" % (self.name, label))
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new("%s_%s" % (self.name, label), mesh)
        bpy.context.scene.collection.objects.link(obj)
        obj.parent = self.arm
        group = obj.vertex_groups.new(name=bone)
        group.add([v.index for v in mesh.vertices], 1.0, "REPLACE")
        mod = obj.modifiers.new("Armature", "ARMATURE")
        mod.object = self.arm
        mesh.materials.append(material(color, emit))
        if shape in ("sphere", "ring"):
            for poly in mesh.polygons:
                poly.use_smooth = True
        self.parts += 1
        return obj

    def along(self, bone, t):  # a point on the bone (0 head .. 1 tail) and its direction
        h, tl = self.bone(bone)
        return h + (tl - h) * t, (tl - h).normalized()

    def band(self, label, bone, t, radius, thick, color, squash=1.0, emit=0.0):
        """A bandage ring around a limb bone at `t` along it (squash: the y radius relative to x for the body)."""
        at, d = self.along(bone, t)
        rot = Vector((0, 0, 1)).rotation_difference(d).to_euler()
        return self.add(label, "ring", at, (radius, radius * squash, radius), color, bone, rot=rot, emit=emit, minor=thick / radius)

    def export(self):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, self.name + ".glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_animations=True, export_skins=True, export_yup=True)
        print("%-18s %2d parts, %d meshes -> %s" % (self.name, self.parts, sum(1 for o in bpy.data.objects if o.type == "MESH"), path))


def tri_count():
    total = 0
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.data.calc_loop_triangles()
            total += len(o.data.loop_triangles)
    return total


# ----------------------------------------------------------------------------------------------------------------- the eight forms
def flame_survivor():
    f = Form("Barbarian", "flame_survivor")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Hat", "Cape")
    # a candle apprentice: a pointed hat with a candle stuck in its tip, a scorched apron
    f.add("brim", "cyl", (cx, cy, top - 0.03), (hr * 1.35, hr * 1.35, 0.03), (0.35, 0.16, 0.14), "head")
    f.add("hat", "cone", (cx, cy, top + 0.12), (hr * 0.9, hr * 0.9, 0.30), (0.42, 0.20, 0.17), "head")
    f.add("candle", "cyl", (cx, cy, top + 0.30), (0.04, 0.04, 0.12), CREAM, "head")
    f.add("wax", "sphere", (cx + 0.04, cy, top + 0.35), (0.03, 0.03, 0.03), CREAM, "head")
    f.add("flame", "cone", (cx, cy, top + 0.43), (0.045, 0.045, 0.14), (1.0, 0.62, 0.2), "head", emit=1.0)
    lo, hi = f.bounds("Body")
    f.add("apron", "cube", ((lo.x + hi.x) / 2, lo.y - 0.005, (lo.z + hi.z) / 2 - 0.02), (0.20, 0.03, 0.22), (0.22, 0.2, 0.19), "chest")
    f.add("scorch", "cube", ((lo.x + hi.x) / 2 + 0.05, lo.y - 0.02, (lo.z + hi.z) / 2 - 0.1), (0.07, 0.015, 0.06), (0.1, 0.09, 0.09), "chest")
    f.export()


def flame_tagger():
    f = Form("Skeleton_Mage", "flame_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Hat")
    f.recolor("Eyes", PURPLE, 1.0)
    # a wax wraith: melted wax on shoulders and arms, a candle stub on the skull with a flame as big as a torch
    f.add("stub", "cyl", (cx, cy, top + 0.02), (hr * 0.75, hr * 0.75, 0.10), WAX, "head")
    f.add("meltcap", "sphere", (cx, cy, top - 0.02), (hr * 0.95, hr * 0.95, hr * 0.55), WAX, "head")
    f.add("flame_base", "sphere", (cx, cy, top + 0.12), (0.12, 0.12, 0.14), PURPLE, "head", emit=1.0)
    f.add("flame", "cone", (cx, cy, top + 0.36), (0.115, 0.115, 0.42), PURPLE, "head", emit=1.0)
    f.add("core", "sphere", (cx, cy, top + 0.14), (0.065, 0.065, 0.09), (0.95, 0.88, 1.0), "head", emit=1.0)
    ch, ct = f.bone("chest")
    for side, sign in (("l", 1), ("r", -1)):
        f.add("shoulder_" + side, "sphere", (sign * 0.17, ch.y, ct.z - 0.02), (0.10, 0.09, 0.07), WAX, "chest")
        at, _ = f.along("upperarm." + side, 0.55)
        f.add("drip_" + side, "sphere", (at.x, at.y, at.z - 0.06), (0.045, 0.045, 0.14), WAX, "upperarm." + side)
        f.add("drip2_" + side, "sphere", (at.x + sign * 0.07, at.y, at.z - 0.04), (0.035, 0.035, 0.09), WAX, "upperarm." + side)
    f.add("chestwax", "sphere", (cx, ch.y - 0.07, ch.z + 0.1), (0.13, 0.05, 0.16), WAX, "chest")
    f.export()


def frost_survivor():
    f = Form("Knight", "frost_survivor")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Helmet", "Cape")
    # a scarfed apprentice knight: a long scarf with two tails and a wooden sword
    f.add("scarf", "cyl", (cx, cy, bottom + 0.02), (hr * 1.12, hr * 1.02, 0.06), ICE, "chest")
    f.add("scarf_top", "ring", (cx, cy, bottom + 0.06), (hr * 1.0, hr * 0.92, hr * 1.0), (0.45, 0.72, 0.88), "chest", minor=0.12)
    f.add("tail_back", "cube", (cx + 0.05, cy + hr * 0.85, bottom - 0.14), (0.09, 0.025, 0.34), ICE, "chest", rot=(0.12, 0.0, 0.0))
    f.add("tail_back2", "cube", (cx - 0.05, cy + hr * 0.9, bottom - 0.22), (0.08, 0.025, 0.40), (0.45, 0.72, 0.88), "chest", rot=(0.18, 0.0, 0.0))
    f.add("tail_front", "cube", (cx + 0.1, cy - hr * 0.9, bottom - 0.10), (0.08, 0.025, 0.26), (0.45, 0.72, 0.88), "chest", rot=(-0.1, 0.0, 0.0))
    h, _ = f.bone("handslot.r")
    f.add("grip", "cyl", (h.x, h.y, h.z), (0.022, 0.022, 0.11), (0.35, 0.22, 0.12), "handslot.r")
    f.add("guard", "cube", (h.x, h.y, h.z + 0.06), (0.15, 0.03, 0.03), (0.42, 0.30, 0.18), "handslot.r")
    f.add("blade", "cube", (h.x, h.y, h.z + 0.30), (0.05, 0.016, 0.46), WOOD, "handslot.r")
    f.add("tip", "cone", (h.x, h.y, h.z + 0.56), (0.025, 0.008, 0.07), WOOD, "handslot.r")
    f.export()


def frost_tagger():
    f = Form("Skeleton_Warrior", "frost_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Cloak")
    f.recolor("Eyes", PURPLE, 1.0)
    # a frozen knight: the scarf became a cape of icicles, the sword a great blade of ice
    ch, ct = f.bone("chest")
    for i in range(9):
        x = (i - 4) * 0.045
        length = 0.30 + 0.12 * math.sin(i * 1.7)
        f.add("icicle%d" % i, "cone", (x, ch.y + 0.13, ct.z - 0.05 - length / 2), (0.032, 0.032, length), ICE, "chest", rot=(math.pi, 0.0, 0.0), emit=0.35)
    f.add("collar", "cyl", (cx, cy, bottom + 0.0), (hr * 1.2, hr * 1.1, 0.05), (0.7, 0.9, 1.0), "chest", emit=0.2)
    for side, sign in (("l", 1), ("r", -1)):
        f.add("spike_" + side, "cone", (sign * 0.2, ch.y, ct.z + 0.04), (0.045, 0.045, 0.17), ICE, "chest", rot=(0.0, sign * 0.5, 0.0), emit=0.35)
    h, _ = f.bone("handslot.r")
    f.add("grip", "cyl", (h.x, h.y, h.z), (0.025, 0.025, 0.12), (0.2, 0.25, 0.32), "handslot.r")
    f.add("guard", "cube", (h.x, h.y, h.z + 0.07), (0.26, 0.05, 0.05), (0.45, 0.6, 0.72), "handslot.r")
    f.add("blade", "cube", (h.x, h.y, h.z + 0.46), (0.10, 0.03, 0.72), ICE, "handslot.r", emit=0.45)
    f.add("tip", "cone", (h.x, h.y, h.z + 0.86), (0.05, 0.015, 0.14), ICE, "handslot.r", emit=0.45)
    f.export()


def shadow_survivor():
    f = Form("Rogue_Hooded", "shadow_survivor")
    # a hooded fortune teller: the big hood of the base, a crystal ball held in the left hand
    h, _ = f.bone("handslot.l")
    f.add("ballbase", "cyl", (h.x, h.y, h.z + 0.01), (0.05, 0.05, 0.035), (0.2, 0.17, 0.3), "handslot.l")
    f.add("ball", "sphere", (h.x, h.y, h.z + 0.11), (0.095, 0.095, 0.095), (0.62, 0.55, 1.0), "handslot.l", emit=0.7)
    f.add("glint", "sphere", (h.x + 0.03, h.y - 0.04, h.z + 0.15), (0.02, 0.02, 0.02), (1.0, 1.0, 1.0), "handslot.l", emit=1.0)
    ch, ct = f.bone("chest")
    f.add("charm", "sphere", (0.0, ch.y - 0.11, ct.z - 0.06), (0.035, 0.015, 0.035), (0.95, 0.8, 0.35), "chest", emit=0.3)
    f.export()


def shadow_tagger():
    f = Form("Skeleton_Rogue", "shadow_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Head", "Jaw")
    f.recolor("Eyes", PURPLE, 1.0)
    # an empty hood: nothing but the dark inside and two glowing eyes; the crystal ball turned into a black orb with a glowing ring
    f.add("void", "sphere", (cx, cy + 0.05, (top + bottom) / 2 + 0.02), (hr * 0.8, hr * 0.7, hr * 0.85), VOID, "head")
    h, _ = f.bone("handslot.l")
    f.add("orb", "sphere", (h.x, h.y, h.z + 0.12), (0.11, 0.11, 0.11), VOID, "handslot.l")
    f.add("orbring", "ring", (h.x, h.y, h.z + 0.12), (0.145, 0.145, 0.145), PURPLE, "handslot.l", rot=(0.5, 0.3, 0.0), emit=1.0, minor=0.08)
    f.export()


def bandage_survivor():
    f = Form("Mage", "bandage_survivor")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Hat", "Cape")
    # a bandaged healer: a bandage on the head and both upper arms, a medicine bag on the hip
    f.add("headband", "ring", (cx, cy, top - 0.06), (hr * 0.98, hr * 0.96, hr * 0.98), BANDAGE, "head", minor=0.07)
    f.add("headband2", "ring", (cx, cy, top - 0.115), (hr * 1.02, hr * 1.0, hr * 1.02), BANDAGE_OLD, "head", minor=0.07)
    f.add("knot", "cube", (cx - hr * 0.8, cy + hr * 0.6, top - 0.09), (0.1, 0.03, 0.04), BANDAGE, "head", rot=(0.0, 0.0, 0.7))
    for side in ("l", "r"):
        for k, t in enumerate((0.35, 0.55, 0.75)):
            f.band("armband_%s%d" % (side, k), "upperarm." + side, t, 0.075, 0.016, BANDAGE if k % 2 == 0 else BANDAGE_OLD)
    hh, ht = f.bone("hips")
    f.add("bag", "cube", (0.15, hh.y - 0.02, hh.z + 0.08), (0.15, 0.10, 0.15), (0.55, 0.36, 0.2), "hips")
    f.add("bagflap", "cube", (0.15, hh.y - 0.075, hh.z + 0.12), (0.16, 0.02, 0.07), (0.42, 0.27, 0.15), "hips")
    f.add("cross1", "cube", (0.15, hh.y - 0.088, hh.z + 0.08), (0.07, 0.01, 0.02), (0.85, 0.1, 0.1), "hips")
    f.add("cross2", "cube", (0.15, hh.y - 0.088, hh.z + 0.08), (0.02, 0.01, 0.07), (0.85, 0.1, 0.1), "hips")
    f.add("strap", "cube", (0.0, hh.y - 0.06, hh.z + 0.15), (0.34, 0.02, 0.025), (0.3, 0.2, 0.12), "hips")
    f.export()


def bandage_tagger():
    f = Form("Skeleton_Minion", "bandage_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Cloak")
    f.recolor("Eyes", PURPLE, 1.0)
    # a mummy: wrapped from head to toe, loose ends dragging on the floor
    for k, z in enumerate((top - 0.02, top - 0.075)):  # above the eyes only
        f.add("wrap_head%d" % k, "ring", (cx, cy, z), (hr * 1.0, hr * 0.96, hr * 1.0), BANDAGE if k % 2 == 0 else BANDAGE_OLD, "head", minor=0.07)
    f.add("wrap_neck", "ring", (cx, cy, bottom + 0.02), (hr * 0.6, hr * 0.55, hr * 0.6), BANDAGE_OLD, "head", minor=0.1)
    ch, ct = f.bone("chest")
    for k in range(5):
        z = ch.z + (ct.z - ch.z) * (k / 4.0 + 0.0) - 0.0
        f.add("wrap_chest%d" % k, "ring", (0.0, ch.y, z), (0.17, 0.12, 0.17), BANDAGE if k % 2 == 0 else BANDAGE_OLD, "chest", minor=0.12)
    hh, ht = f.bone("hips")
    for k in range(3):
        f.add("wrap_hips%d" % k, "ring", (0.0, hh.y, hh.z + 0.06 * k), (0.15, 0.115, 0.15), BANDAGE_OLD if k % 2 == 0 else BANDAGE, "hips", minor=0.1)
    for side in ("l", "r"):
        for k, t in enumerate((0.15, 0.38, 0.6, 0.82)):
            f.band("wrap_ua_%s%d" % (side, k), "upperarm." + side, t, 0.07, 0.018, BANDAGE if k % 2 == 0 else BANDAGE_OLD)
        for k, t in enumerate((0.1, 0.5, 0.9)):
            f.band("wrap_la_%s%d" % (side, k), "lowerarm." + side, t, 0.06, 0.016, BANDAGE_OLD if k % 2 == 0 else BANDAGE)
        for k, t in enumerate((0.1, 0.35, 0.6, 0.85)):
            f.band("wrap_ul_%s%d" % (side, k), "upperleg." + side, t, 0.085, 0.02, BANDAGE if k % 2 == 0 else BANDAGE_OLD)
        for k, t in enumerate((0.1, 0.4, 0.7)):
            f.band("wrap_ll_%s%d" % (side, k), "lowerleg." + side, t, 0.07, 0.018, BANDAGE_OLD if k % 2 == 0 else BANDAGE)
    # loose ends: a strip hanging from the left forearm and two from the hips, reaching the floor
    at, _ = f.along("lowerarm.l", 0.9)
    f.add("end_arm", "cube", (at.x + 0.02, at.y, at.z - 0.18), (0.06, 0.012, 0.36), BANDAGE, "lowerarm.l", rot=(0.0, 0.1, 0.0))
    f.add("end_hip1", "cube", (0.1, hh.y + 0.07, hh.z - 0.1), (0.07, 0.012, 0.44), BANDAGE_OLD, "hips", rot=(0.2, 0.0, 0.1))
    f.add("end_hip2", "cube", (-0.08, hh.y + 0.08, hh.z - 0.12), (0.06, 0.012, 0.40), BANDAGE, "hips", rot=(0.25, 0.0, -0.12))
    f.export()


# ---- second round (docs/IMPROVEMENTS_2026-12-09b.md 5.1): wind, mirror, bell, book
STEEL = (0.72, 0.76, 0.84)
BRASS = (0.79, 0.59, 0.25)
PAPER = (0.93, 0.89, 0.78)
LEATHER = (0.45, 0.28, 0.17)
TEAL = (0.42, 0.78, 0.68)


def wind_survivor():
    f = Form("Rogue_Hooded", "wind_survivor")
    # a kite flyer: a teal cape blown sideways and a little kite on a string from the right hand
    ch, ct = f.bone("chest")
    for i in range(3):
        f.add("cape%d" % i, "cube", (0.06 * i - 0.02, ch.y + 0.14 + 0.03 * i, ct.z - 0.2 - 0.05 * i), (0.26 - 0.04 * i, 0.02, 0.36),
              TEAL if i % 2 == 0 else (0.3, 0.62, 0.55), "chest", rot=(0.35 + 0.1 * i, 0.0, 0.35))
    h, _ = f.bone("handslot.r")
    f.add("string", "cyl", (h.x - 0.05, h.y, h.z + 0.32), (0.006, 0.006, 0.6), (0.9, 0.9, 0.9), "handslot.r", rot=(0.0, -0.15, 0.0))
    f.add("kite", "cube", (h.x - 0.12, h.y, h.z + 0.68), (0.16, 0.012, 0.16), (0.95, 0.45, 0.3), "handslot.r", rot=(0.0, math.pi / 4, 0.0))
    f.add("kitetail", "cube", (h.x - 0.12, h.y, h.z + 0.5), (0.015, 0.01, 0.16), (0.95, 0.8, 0.3), "handslot.r")
    f.export()


def wind_tagger():
    f = Form("Skeleton_Rogue", "wind_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.recolor("Eyes", PURPLE, 1.0)
    # a storm cloak: a swirl of rings around the body and a glowing whirlwind over the head
    for k in range(3):
        z = bottom - 0.04 - 0.11 * k
        f.add("swirl%d" % k, "ring", (cx, cy, z), (0.24 + 0.03 * k, 0.24 + 0.03 * k, 0.24), (0.55, 0.75, 0.8), "chest",
              rot=(0.15 * (k % 2 * 2 - 1), 0.1, 0.0), emit=0.25, minor=0.05)
    f.add("vortex", "cone", (cx, cy, top + 0.22), (0.16, 0.16, 0.34), PURPLE, "head", rot=(math.pi, 0.0, 0.0), emit=1.0)
    f.export()


def mirror_survivor():
    f = Form("Knight", "mirror_survivor")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Helmet", "Cape")
    # a mirrorsmith: a round hand mirror in the left hand, a polished collar
    h, _ = f.bone("handslot.l")
    f.add("handle", "cyl", (h.x, h.y, h.z + 0.02), (0.02, 0.02, 0.12), BRASS, "handslot.l")
    f.add("frame", "ring", (h.x, h.y, h.z + 0.2), (0.11, 0.11, 0.11), BRASS, "handslot.l", rot=(math.pi / 2, 0.0, 0.0), minor=0.14)
    f.add("glass", "cyl", (h.x, h.y, h.z + 0.2), (0.1, 0.1, 0.01), (0.85, 0.92, 1.0), "handslot.l", rot=(math.pi / 2, 0.0, 0.0), emit=0.4)
    f.add("collar", "ring", (cx, cy, bottom + 0.03), (hr * 0.95, hr * 0.9, hr), STEEL, "chest", minor=0.1)
    f.export()


def mirror_tagger():
    f = Form("Skeleton_Warrior", "mirror_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Cloak")
    f.recolor("Eyes", PURPLE, 1.0)
    # a mirror knight: shards floating at the shoulders and a tall mirror shield
    ch, ct = f.bone("chest")
    for side, sign in (("l", 1), ("r", -1)):
        for k in range(2):
            f.add("shard_%s%d" % (side, k), "cube", (sign * (0.26 + 0.07 * k), ch.y, ct.z + 0.05 + 0.1 * k), (0.06, 0.012, 0.14),
                  (0.8, 0.88, 1.0), "chest", rot=(0.0, sign * (0.4 + 0.3 * k), 0.2), emit=0.5)
    h, _ = f.bone("handslot.l")
    f.add("shield", "cube", (h.x + 0.02, h.y - 0.05, h.z + 0.1), (0.05, 0.36, 0.52), STEEL, "handslot.l")
    f.add("shieldglass", "cube", (h.x + 0.05, h.y - 0.05, h.z + 0.1), (0.02, 0.3, 0.44), (0.8, 0.88, 1.0), "handslot.l", emit=0.6)
    f.add("crack", "cube", (h.x + 0.065, h.y - 0.05, h.z + 0.12), (0.01, 0.02, 0.3), PURPLE, "handslot.l", rot=(0.5, 0.0, 0.0), emit=1.0)
    f.export()


def bell_survivor():
    f = Form("Barbarian", "bell_survivor")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Hat", "Cape")
    # a bell ringer: a knit cap with a bell, a hand bell in the right hand
    f.add("cap", "sphere", (cx, cy, top - 0.02), (hr * 1.05, hr * 1.05, hr * 0.6), (0.6, 0.22, 0.2), "head")
    f.add("capbell", "sphere", (cx, cy, top + 0.12), (0.045, 0.045, 0.045), BRASS, "head", emit=0.2)
    h, _ = f.bone("handslot.r")
    f.add("bhandle", "cyl", (h.x, h.y, h.z + 0.02), (0.022, 0.022, 0.1), LEATHER, "handslot.r")
    f.add("bell", "cone", (h.x, h.y, h.z + 0.14), (0.09, 0.09, 0.15), BRASS, "handslot.r", rot=(math.pi, 0.0, 0.0))
    f.export()


def bell_tagger():
    f = Form("Skeleton_Minion", "bell_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Cloak")
    f.recolor("Eyes", PURPLE, 1.0)
    # a bell wraith: a great bronze bell worn over the skull, the clapper glowing below, a chain in hand
    f.add("bigbell", "cyl", (cx, cy, top + hr * 0.25), (hr * 0.75, hr * 0.75, hr * 0.9), (0.55, 0.4, 0.2), "head")
    f.add("dome", "sphere", (cx, cy, top + hr * 0.7), (hr * 0.75, hr * 0.75, hr * 0.5), (0.55, 0.4, 0.2), "head")
    f.add("lip", "ring", (cx, cy, top - hr * 0.2), (hr * 0.95, hr * 0.95, hr * 0.95), (0.62, 0.46, 0.22), "head", minor=0.12)
    f.add("knob", "sphere", (cx, cy, top + hr * 1.25), (0.05, 0.05, 0.05), (0.62, 0.46, 0.22), "head")
    f.add("clapper", "sphere", (cx, cy - hr * 0.2, bottom - 0.02), (0.06, 0.06, 0.06), PURPLE, "head", emit=1.0)
    h, _ = f.bone("handslot.r")
    for k in range(4):
        f.add("chain%d" % k, "ring", (h.x, h.y, h.z - 0.06 - 0.07 * k), (0.035, 0.035, 0.035), (0.35, 0.33, 0.36), "handslot.r",
              rot=(math.pi / 2 * (k % 2), 0.0, 0.0), minor=0.3)
    f.export()


def book_survivor():
    f = Form("Mage", "book_survivor")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Hat")
    # a bookworm: round glasses, a thick book in the left hand, paper slips in the belt
    for side, sign in (("l", 1), ("r", -1)):
        f.add("lens_" + side, "ring", (cx + sign * hr * 0.42, cy - hr * 0.98, (top + bottom) / 2 + 0.01), (0.05, 0.05, 0.05), (0.2, 0.18, 0.2), "head",
              rot=(math.pi / 2, 0.0, 0.0), minor=0.18)
    h, _ = f.bone("handslot.l")
    f.add("book", "cube", (h.x, h.y, h.z + 0.1), (0.06, 0.22, 0.28), (0.45, 0.2, 0.18), "handslot.l")
    f.add("pages", "cube", (h.x + 0.005, h.y - 0.005, h.z + 0.1), (0.05, 0.215, 0.26), PAPER, "handslot.l")
    hh, ht = f.bone("hips")
    for k in range(3):
        f.add("slip%d" % k, "cube", (-0.12 + 0.08 * k, hh.y - 0.12, hh.z + 0.06), (0.05, 0.008, 0.12), PAPER, "hips", rot=(0.0, 0.15 * (k - 1), 0.0))
    f.export()


def book_tagger():
    f = Form("Skeleton_Mage", "book_tagger")
    cx, cy, top, bottom, hr = f.head()
    f.drop("Hat")
    f.recolor("Eyes", PURPLE, 1.0)
    # a forbidden librarian: an open book floating over the head, seal notes stuck all over the robe
    f.add("page_l", "cube", (cx + 0.12, cy, top + 0.22), (0.22, 0.16, 0.015), PAPER, "head", rot=(0.0, -0.35, 0.0))
    f.add("page_r", "cube", (cx - 0.12, cy, top + 0.22), (0.22, 0.16, 0.015), PAPER, "head", rot=(0.0, 0.35, 0.0))
    f.add("cover", "cube", (cx, cy, top + 0.18), (0.48, 0.18, 0.02), (0.3, 0.12, 0.25), "head")
    f.add("rune", "sphere", (cx, cy, top + 0.3), (0.05, 0.05, 0.05), PURPLE, "head", emit=1.0)
    ch, ct = f.bone("chest")
    for k, (x, z, r) in enumerate(((0.08, 0.05, 0.2), (-0.1, -0.05, -0.3), (0.0, -0.18, 0.1), (0.12, -0.25, -0.2))):
        f.add("note%d" % k, "cube", (x, ch.y - 0.13, ch.z + z), (0.07, 0.008, 0.15), PAPER, "chest", rot=(0.0, r, 0.0))
    f.export()


FORMS = (flame_survivor, flame_tagger, frost_survivor, frost_tagger, shadow_survivor, shadow_tagger, bandage_survivor, bandage_tagger,
         wind_survivor, wind_tagger, mirror_survivor, mirror_tagger, bell_survivor, bell_tagger, book_survivor, book_tagger)


def sheet(path, only=None):
    """All exported forms side by side (survivors in front, taggers behind), workbench shading, rest pose: only for looking."""
    reset()
    names = [f.__name__ for f in FORMS if only is None or f.__name__.split("_")[0] in only]
    for i, n in enumerate(names):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(OUT, n + ".glb"))
        new = [o for o in bpy.data.objects if o not in before]
        roots = [o for o in new if o.parent is None]
        for o in roots:
            o.location.x += (i // 2 - (len(names) / 4 - 0.5)) * 2.0 + (0.5 if i % 2 else -0.5)
        for o in new:
            if o.name.startswith("Icosphere"):
                bpy.data.objects.remove(o, do_unlink=True)
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "MATERIAL"
    sc.render.resolution_x, sc.render.resolution_y = 450 * len(names) // 2, 560
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 1.05 * len(names)
    cam.location = (0.0, -6.0, 0.7)
    cam.rotation_euler = (math.radians(90), 0.0, 0.0)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--only-sheet" in argv:
        sheet(argv[argv.index("--sheet") + 1])
        return
    only = argv[argv.index("--only") + 1].split(",") if "--only" in argv else None  # e.g. --only wind,book
    for build in FORMS:
        if only is None or build.__name__.split("_")[0] in only:
            build()
    if "--sheet" in argv:
        sheet(argv[argv.index("--sheet") + 1], only)


# Each build function above is named <set>_<role>: that is the file name too (the Form name inside is the same)
if __name__ == "__main__":
    main()
