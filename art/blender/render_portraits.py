# Portraits for the HUD top bar (docs/IMPROVEMENTS_2026-12-09b.md 3.1): head and shoulders of every character form and statue, 3/4 front,
# transparent background, 256 x 256.
#   blender -b -P art/blender/render_portraits.py      # writes assets/ui/portraits/<form>.png and statue_<look>.png
# The forms come from art/blender/make_characters.py (assets/models/characters/forms/*.glb), the statues from assets/models/props/statue_*.glb.
# The frame is fitted to the top of each model's bounds, so a taller hat or a new form needs no number changed here.
import bpy
import math
import os
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FORMS = os.path.join(ROOT, "assets", "models", "characters", "forms")
PROPS = os.path.join(ROOT, "assets", "models", "props")
OUT = os.path.join(ROOT, "assets", "ui", "portraits")
SIZE = 256
HEAD_UP = 0.22      # frame center above the head bone's root (m): the middle of the face
HEAD_FRAME = 0.95   # frame height (m): head and shoulders
YAW = math.radians(28)  # 3/4 view: the camera turns this far around from straight in front


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def bounds(objs):
    lo = Vector((1e9, 1e9, 1e9))
    hi = Vector((-1e9, -1e9, -1e9))
    for o in objs:
        if o.type != "MESH":
            continue
        for c in o.bound_box:
            w = o.matrix_world @ Vector(c)
            lo = Vector(map(min, lo, w))
            hi = Vector(map(max, hi, w))
    return lo, hi


def light(name, kind, energy, rot, color=(1, 1, 1)):
    l = bpy.data.objects.new(name, bpy.data.lights.new(name, kind))
    l.data.energy = energy
    l.data.color = color
    l.rotation_euler = rot
    bpy.context.scene.collection.objects.link(l)


def render(src, dst, statue=False):
    reset()
    bpy.ops.import_scene.gltf(filepath=src)
    objs = [o for o in bpy.data.objects if not o.name.startswith("Icosphere")]
    for o in list(bpy.data.objects):
        if o.name.startswith("Icosphere"):
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.context.view_layer.update()
    lo, hi = bounds(objs)
    height = hi.z - lo.z
    top = hi.z
    bottom = lo.z  # statues: the whole figure
    center = Vector(((lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, (top + bottom) * 0.5))
    head = next((o.matrix_world @ b.head_local for o in objs if o.type == "ARMATURE" for b in o.data.bones if b.name == "head"), None)
    if head is not None and not statue:  # characters: framed on the head bone, so hats and props sticking up don't push the face out
        center = Vector((head.x, head.y, head.z + HEAD_UP))
        top, bottom = center.z + HEAD_FRAME * 0.5, center.z - HEAD_FRAME * 0.5
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_EEVEE" if "BLENDER_EEVEE" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE_NEXT"
    sc.render.film_transparent = True
    sc.render.resolution_x = sc.render.resolution_y = SIZE
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.08, 0.08, 0.12, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.6
    sc.world = world
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = (top - bottom) * 1.15
    dist = 6.0
    # characters face -y: the camera stands in front (-y) turned by YAW, slightly above, looking at the center
    cam.location = center + Vector((-math.sin(YAW) * dist, -math.cos(YAW) * dist, (top - bottom) * 0.12))
    direction = center - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    light("key", "SUN", 3.2, (math.radians(50), 0, math.radians(-35)), (1.0, 0.95, 0.88))
    light("rim", "SUN", 2.4, (math.radians(70), 0, math.radians(160)), (0.62, 0.55, 1.0))  # purple moonlight from behind
    light("fill", "SUN", 0.8, (math.radians(80), 0, math.radians(40)), (0.7, 0.8, 1.0))
    sc.render.filepath = dst
    bpy.ops.render.render(write_still=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    for f in sorted(os.listdir(FORMS)):
        if f.endswith(".glb"):
            render(os.path.join(FORMS, f), os.path.join(OUT, f[:-4] + ".png"))
    for f in sorted(os.listdir(PROPS)):
        if f.startswith("statue_") and f.endswith(".glb"):
            render(os.path.join(PROPS, f), os.path.join(OUT, f[:-4] + ".png"), statue=True)


if __name__ == "__main__":
    main()
