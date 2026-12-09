"""Gray copies of the herb models (docs/IMPROVEMENTS_2026-12-09c/07_QUEST_UI.md 2): python3 -I art/models/make_gray_herbs.py

assets/models/props/herb_<id>.glb -> herb_<id>_gray.glb: the same mesh, every material's base color turned to its luminance at
BRIGHTNESS and no emission. The view draws a herb I don't need with it (no color, darker, no glow), so needed herbs stand out by
color, brightness and glow together (readable without color vision too). The herb models have plain material colors (no textures),
so only the glTF JSON chunk changes; the binary chunk is copied as it is.
"""
import json
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
PROPS = os.path.join(HERE, "..", "..", "assets", "models", "props")
HERBS = ("moonpetal", "embermoss", "frostroot", "starcap", "mandrake", "wispbloom")
BRIGHTNESS = 0.6


def gray(path_in, path_out):
    data = open(path_in, "rb").read()
    magic, version, _ = struct.unpack("<III", data[:12])
    json_len, json_type = struct.unpack("<II", data[12:20])
    doc = json.loads(data[20:20 + json_len])
    rest = data[20 + json_len:]  # the binary chunk (header included)
    for m in doc.get("materials", []):
        pbr = m.setdefault("pbrMetallicRoughness", {})
        r, g, b, a = pbr.get("baseColorFactor", [1, 1, 1, 1])
        y = (0.2126 * r + 0.7152 * g + 0.0722 * b) * BRIGHTNESS  # linear luminance
        pbr["baseColorFactor"] = [y, y, y, a]
        m.pop("emissiveFactor", None)
        m.get("extensions", {}).pop("KHR_materials_emissive_strength", None)
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * ((4 - len(text) % 4) % 4)
    out = struct.pack("<III", magic, version, 12 + 8 + len(text) + len(rest)) + struct.pack("<II", len(text), json_type) + text + rest
    open(path_out, "wb").write(out)
    print("wrote", os.path.basename(path_out))


if __name__ == "__main__":
    for h in HERBS:
        gray(os.path.join(PROPS, "herb_%s.glb" % h), os.path.join(PROPS, "herb_%s_gray.glb" % h))
