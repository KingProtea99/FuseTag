# Brings an asset pack (CC0 packs like KayKit, Quaternius, Kenney: .glb/.gltf/.fbx/.obj files) into the FuseTag look in one pass
# (docs/DBD_OVERHAUL.md 1.1): one shared palette-atlas material (roughness 0.8, metal 0, toon outline), a target height per model,
# a triangle budget check, and glTF export to assets/models/. Nobody fixes models by hand: change a rule here and rerun.
#
#   blender -b -P art/blender/import_pack.py -- --pack <file or folder> --out assets/models/<folder>
#           [--atlas art/atlas/palette.png] [--height <name>=<meters> ...] [--kind character|prop] [--make-atlas <png>]
#
#   --pack        a model file, or a folder (every .glb .gltf .fbx .obj in it, not recursive)
#   --out         where the .glb files go (relative to the project folder, or absolute); the file name is kept
#   --atlas       the 256x256 palette texture every model shares (UVs must point into its cells: that is how the packs are made).
#                 Without it the models keep their base colors and only get the shared material settings
#   --height      scale one model (file name without extension) so it is that tall (1 unit = 1 m: survivors 1.7, taggers 2.1-2.4, doors 2.4)
#   --kind        triangle budget: character 4000, prop 1500 (default prop). Over budget is a warning, never a silent decimate
#   --keep-actions  comma list: only these animation clips are exported (a KayKit character carries 76-95; the game uses a dozen)
#   --drop-meshes   comma list of name parts: mesh objects whose name contains one are removed (weapons, shields, props held in the hands)
#   --make-atlas  writes the palette texture of docs/DBD_OVERHAUL.md 1.2 (16x16 cells, vertical gradients) to that png and exits
# Rigged models: the scale goes on the armature (not applied), and the animations are kept. The importer flips z, and view/Draw.cpp turns
# characters half way round (see make_models.py).
import math
import os
import sys

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
BUDGET = {"character": 4000, "prop": 1500}
OUTLINE = 0.02
OUTLINE_COLOR = [0.04, 0.04, 0.06]
EXTENSIONS = (".glb", ".gltf", ".fbx", ".obj")

# The palette of docs/DBD_OVERHAUL.md 1.2 (rows of the atlas; each row is a light-to-dark gradient of that color, 16 cells wide)
PALETTE = [
    "3B4252", "5E6779", "3A2A22", "6B4A35", "9FB8FF", "FFB45A", "C8102E", "2EC4B6",
    "E9C46A", "F3722C", "8ECAE6", "7B2CBF", "6A994E", "F2F4F8", "A8B0BE", "1B1F27",
]


def args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = {"pack": None, "out": None, "atlas": None, "height": {}, "kind": "prop", "make_atlas": None, "keep_actions": None, "drop_meshes": None}
    i = 0
    while i < len(argv):
        a = argv[i]
        if a in ("--pack", "--out", "--atlas", "--kind", "--make-atlas", "--keep-actions", "--drop-meshes") and i + 1 < len(argv):
            out[a[2:].replace("-", "_")] = argv[i + 1]
            i += 2
        elif a == "--height" and i + 1 < len(argv):
            name, _, value = argv[i + 1].partition("=")
            out["height"][name] = float(value)
            i += 2
        else:
            sys.exit("unknown or incomplete argument: " + a)
    return out


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def make_atlas(path):
    size = 256
    cell = size // 16
    pixels = []
    for y in range(size):
        row = y // cell
        shade = 1.15 - 0.45 * ((y % cell) / (cell - 1))  # light at the top of a cell, dark at the bottom
        hexcolor = PALETTE[row % len(PALETTE)]
        base = [int(hexcolor[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
        rgb = [min(1.0, c * shade) for c in base]
        for x in range(size):
            pixels.extend((rgb[0], rgb[1], rgb[2], 1.0))
    image = bpy.data.images.new("palette", size, size)
    image.pixels = pixels
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    print("atlas written:", path)


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_file(path):
    ext = os.path.splitext(path)[1].lower()
    if ext in (".glb", ".gltf"):
        bpy.ops.import_scene.gltf(filepath=path)
    elif ext == ".fbx":
        bpy.ops.import_scene.fbx(filepath=path)
    else:
        bpy.ops.wm.obj_import(filepath=path)


def shared_material(atlas):
    m = bpy.data.materials.new("palette")
    m.use_backface_culling = True  # glTF single sided (MealKit culls back faces)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Roughness"].default_value = 0.8
    bsdf.inputs["Metallic"].default_value = 0.0
    if atlas:
        tex = m.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(atlas)
        tex.interpolation = "Closest"  # cells stay flat colors
        m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    m["mealkit_outline"] = OUTLINE
    m["mealkit_outlineColor"] = OUTLINE_COLOR
    return m


def unify_materials(meshes, atlas):
    shared = shared_material(atlas) if atlas else None
    for obj in meshes:
        for slot in obj.material_slots:
            old = slot.material
            if old is None:
                continue
            if shared is not None:
                slot.material = shared
                continue
            # No atlas: keep the base color, but the same shading rules
            if old.use_nodes and old.node_tree.nodes.get("Principled BSDF"):
                bsdf = old.node_tree.nodes["Principled BSDF"]
                bsdf.inputs["Roughness"].default_value = 0.8
                bsdf.inputs["Metallic"].default_value = 0.0
            old.use_backface_culling = True
            old["mealkit_outline"] = OUTLINE
            old["mealkit_outlineColor"] = OUTLINE_COLOR
    if shared is not None:
        for m in list(bpy.data.materials):
            if m is not shared and m.users == 0:
                bpy.data.materials.remove(m)


def bounds(meshes):
    low = [math.inf] * 3
    high = [-math.inf] * 3
    for obj in meshes:
        for corner in obj.bound_box:
            world = obj.matrix_world @ Vector(corner)
            for axis in range(3):
                low[axis] = min(low[axis], world[axis])
                high[axis] = max(high[axis], world[axis])
    return low, high


def scale_to_height(meshes, roots, height):
    low, high = bounds(meshes)
    current = high[2] - low[2]  # Blender is z-up
    if current <= 0.0001:
        print("  height: the model has no size, skipped")
        return
    factor = height / current
    for obj in roots:
        obj.scale = (obj.scale[0] * factor, obj.scale[1] * factor, obj.scale[2] * factor)
    bpy.context.view_layer.update()
    rigged = any(o.type == "ARMATURE" for o in bpy.data.objects)
    if not rigged:  # props: bake the scale into the mesh; rigged characters keep it on the armature
        bpy.ops.object.select_all(action="DESELECT")
        for obj in meshes:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = meshes[0]
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    print("  height: %.3f m -> %.3f m (x%.3f)%s" % (current, height, factor, " on the armature" if rigged else ""))


def triangles(meshes):
    total = 0
    for obj in meshes:
        mesh = obj.data
        mesh.calc_loop_triangles()
        total += len(mesh.loop_triangles)
    return total


def drop_meshes(parts):
    for obj in [o for o in bpy.data.objects if o.type == "MESH"]:
        if any(part in obj.name for part in parts):
            bpy.data.objects.remove(obj, do_unlink=True)


def keep_actions(names):
    for action in list(bpy.data.actions):
        if action.name not in names:
            bpy.data.actions.remove(action)
    for obj in bpy.data.objects:  # the NLA strips and the active action must not point at removed clips
        if obj.animation_data and obj.animation_data.action and obj.animation_data.action.name not in names:
            obj.animation_data.action = None
    missing = [n for n in names if n not in bpy.data.actions]
    if missing:
        print("  warning: clips not found:", ", ".join(missing))


def process(path, out_dir, atlas, heights, kind, keep=None, drop=None):
    reset()
    import_file(path)
    name = os.path.splitext(os.path.basename(path))[0]
    if drop:
        drop_meshes(drop)
    if keep:
        keep_actions(keep)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    roots = [o for o in bpy.data.objects if o.parent is None]
    print(name, "- %d mesh object(s)" % len(meshes))
    if not meshes:
        print("  no meshes, skipped")
        return False
    unify_materials(meshes, atlas)
    if name in heights:
        scale_to_height(meshes, roots, heights[name])
    tris = triangles(meshes)
    budget = BUDGET[kind]
    print("  triangles: %d (budget %d)%s" % (tris, budget, "  OVER BUDGET" if tris > budget else ""))
    os.makedirs(out_dir, exist_ok=True)
    target = os.path.join(out_dir, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=target, export_format="GLB", export_animations=True, export_skins=True, export_yup=True)
    print("  written:", target)
    return True


def main():
    a = args()
    if a["make_atlas"]:
        make_atlas(a["make_atlas"] if os.path.isabs(a["make_atlas"]) else os.path.join(PROJECT, a["make_atlas"]))
        return
    if not a["pack"] or not a["out"]:
        sys.exit("usage: blender -b -P art/blender/import_pack.py -- --pack <file or folder> --out <assets/models/folder> [options] (see the top of the file)")
    if a["kind"] not in BUDGET:
        sys.exit("--kind is character or prop")
    pack = a["pack"] if os.path.isabs(a["pack"]) else os.path.join(PROJECT, a["pack"])
    out_dir = a["out"] if os.path.isabs(a["out"]) else os.path.join(PROJECT, a["out"])
    atlas = a["atlas"] and (a["atlas"] if os.path.isabs(a["atlas"]) else os.path.join(PROJECT, a["atlas"]))
    files = [pack] if os.path.isfile(pack) else sorted(os.path.join(pack, f) for f in os.listdir(pack) if f.lower().endswith(EXTENSIONS))
    if not files:
        sys.exit("no model files in " + pack)
    keep = a["keep_actions"].split(",") if a["keep_actions"] else None
    drop = a["drop_meshes"].split(",") if a["drop_meshes"] else None
    done = sum(1 for f in files if process(f, out_dir, atlas, a["height"], a["kind"], keep, drop))
    print("import_pack: %d of %d file(s) written to %s" % (done, len(files), out_dir))


main()
