# Portraits of the floating capsule character (docs/IMPROVEMENTS_2026-12-09c/09_UI_ART.md 2): assets/ui/portraits/<form>_<role>.png
#
#   blender -b -P art/blender/render_capsule_portraits.py      (after make_capsule_character.py)
#
# Head and shoulders, three quarters from the front, transparent background, 256 x 256: the lobby's character cards and the HUD's top
# bar show the same figure the match draws. The body takes the set's color (tables/sets.table), the tagger form is the set's color
# mixed toward the tagger purple (view.tuning juice.taggerTint), a little bigger, with a purple rim light. File names keep the old
# form names (vine = bandage) so the HUD and the lobby find them.
import math
import os

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
PARTS = os.path.join(PROJECT, "assets", "models", "characters", "capsule")
MONSTERS = os.path.join(PROJECT, "assets", "models", "characters", "monster")  # make_monsters.py: the tagger forms
OUT = os.path.join(PROJECT, "assets", "ui", "portraits")

SETS = [  # (row, file name, color)
    ("flame", "flame", "F3722C"), ("frost", "frost", "8ECAE6"), ("shadow", "shadow", "7B2CBF"), ("vine", "bandage", "6A994E"),
    ("wind", "wind", "7FD1B9"), ("mirror", "mirror", "C9D3E6"), ("bell", "bell", "C9973F"), ("book", "book", "B5835A"),
]
TAGGER = (0x8A / 255, 0x4D / 255, 0xE0 / 255)
TAGGER_TINT = 0.45

# The figure's layout (source/view/ViewTuning.h FigureTuning defaults), engine meters: y up
HOVER, BODY_H, HEAD_GAP = 0.27, 0.95, 0.25


def srgb(hexcode):
    c = [int(hexcode[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in c]


def mix(a, b, k):
    return [a[i] + (b[i] - a[i]) * k for i in range(3)]


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)
    for m in list(bpy.data.materials):
        bpy.data.materials.remove(m)


def load(name, at, tint=None, scale=1.0, folder=PARTS):
    """Imports a part and places it at the engine point `at` (Blender (x, z, y)); tint multiplies its vertex colors."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(folder, name + ".glb"))
    objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    for o in objs:
        o.location = (at[0], at[2], at[1])
        o.scale = (scale, scale, scale)
        attr = o.data.color_attributes[0].name if o.data.color_attributes else None
        m = bpy.data.materials.new(name + "_mat")
        m.use_nodes = True
        nt = m.node_tree
        bsdf = nt.nodes["Principled BSDF"]
        bsdf.inputs["Roughness"].default_value = 0.6
        if attr:
            a = nt.nodes.new("ShaderNodeVertexColor")
            a.layer_name = attr
            mul = nt.nodes.new("ShaderNodeMix")
            mul.data_type = "RGBA"
            mul.blend_type = "MULTIPLY"
            mul.inputs[0].default_value = 1.0
            nt.links.new(a.outputs["Color"], mul.inputs[6])
            mul.inputs[7].default_value = (*(tint or (1, 1, 1)), 1)
            nt.links.new(mul.outputs[2], bsdf.inputs["Base Color"])
        o.data.materials.clear()
        o.data.materials.append(m)
    return objs


def light(name, kind, loc, energy, color=(1, 1, 1), size=1.0):
    d = bpy.data.lights.new(name, kind)
    d.energy = energy
    d.color = color
    if kind == "AREA":
        d.size = size
    o = bpy.data.objects.new(name, d)
    o.location = loc
    bpy.context.scene.collection.objects.link(o)
    o.rotation_euler = (Vector((0, 0, 1.3)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


def render(form, role, color, prop):
    clear()
    tagger = role == "tagger"
    s = 1.12 if tagger else 1.0
    body = mix(color, TAGGER, TAGGER_TINT) if tagger else color
    head_tint = mix((1, 1, 1), TAGGER, 0.15) if tagger else (1, 1, 1)
    hand = mix((1, 1, 1), body, 0.35)
    body_y = (HOVER + BODY_H / 2) * s
    head_y = (HOVER + BODY_H + HEAD_GAP) * s
    if tagger:  # the set's monster, in its own colors
        for part, at_, in (("body", (0, body_y, 0)), ("head", (0, head_y, 0)), ("hand", (0.5 * s, 0.75 * s, 0.12)), ("hand", (-0.5 * s, 0.75 * s, 0.12))):
            load(prop + "_" + part, at_, None, s, MONSTERS)
    else:
        load("body", (0, body_y, 0), body, s)
        load("outfit_" + prop, (0, body_y, 0), None, s)
        load("head", (0, head_y, 0), head_tint, s)
        load("prop_" + prop, (0, head_y, 0), head_tint, s)
        load("hand", (0.5 * s, 0.75 * s, 0.12), hand, s)
        load("hand", (-0.5 * s, 0.75 * s, 0.12), hand, s)

    scene = bpy.context.scene
    cam_d = bpy.data.cameras.new("cam")
    # Frame the two tall hats separately so their tips clear the card edge.
    tall_hat = prop == ("book" if tagger else "flame")
    cam_d.lens = 82 if tall_hat else (106 if tagger else 95)
    cam = bpy.data.objects.new("cam", cam_d)
    scene.collection.objects.link(cam)
    framing = -0.15
    if tall_hat:
        framing = -0.095 if tagger else 0.01
    target = Vector((0, 0, head_y + framing))
    cam.location = target + Vector((1.15, 3.4, 0.35)) * s * (1.25 if tagger else 1.0)  # monsters have tall hats and horns  # three quarters from the front (+y in Blender = engine +z, the face)
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    light("key", "AREA", (2.0, 3.0, 3.0), 300, size=2.0)
    light("fill", "AREA", (-3.0, 2.0, 1.5), 90, (0.75, 0.82, 1.0), size=3.0)
    light("rim", "AREA", (0.0, -3.0, 2.5), 400 if tagger else 160, TAGGER if tagger else (1.0, 0.9, 0.8), size=1.5)

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = 256
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    if not scene.world:
        scene.world = bpy.data.worlds.new("w")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.06, 0.09, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.6
    path = os.path.join(OUT, "%s_%s.png" % (form, role))
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    print("wrote", os.path.basename(path))


def main():
    os.makedirs(OUT, exist_ok=True)
    only = os.environ.get("ONLY")
    for row, form, hexcode in SETS:
        if only and row != only:
            continue
        for role in os.environ.get("ROLES", "survivor,tagger").split(","):
            render(form, role, srgb(hexcode), row)


if __name__ == "__main__":
    main()
