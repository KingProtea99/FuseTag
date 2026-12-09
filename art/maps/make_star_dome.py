"""Writes assets/models/props/stars.glb: a dome of small emissive cubes, the stars of Map 1 (python3 -I art/maps/make_star_dome.py).

The engine's HDRI sky baked into striped bands (one dark line per source row, also with a constant-colour .hdr), so the
sky is a plain gradient and the stars and the moon are models placed far from the map (scene entities "Stars" and "Moon").
The dome has radius 0.5 model units: scale it to the distance you want. Standard library only, deterministic.
"""
import json
import math
import os
import random
import struct

rng = random.Random(11)
positions, normals, indices = [], [], []
CUBE = [((1, 0, 0), ((1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1))), ((-1, 0, 0), ((-1, -1, 1), (-1, 1, 1), (-1, 1, -1), (-1, -1, -1))),
        ((0, 1, 0), ((-1, 1, -1), (-1, 1, 1), (1, 1, 1), (1, 1, -1))), ((0, -1, 0), ((-1, -1, 1), (-1, -1, -1), (1, -1, -1), (1, -1, 1))),
        ((0, 0, 1), ((-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1))), ((0, 0, -1), ((1, -1, -1), (-1, -1, -1), (-1, 1, -1), (1, 1, -1)))]
count = 0
while count < 170:
    y = rng.uniform(0.04, 1.0)                    # above the horizon only
    a = rng.uniform(0, 2 * math.pi)
    r = math.sqrt(1 - y * y)
    c = (0.5 * r * math.cos(a), 0.5 * y, 0.5 * r * math.sin(a))
    s = rng.choice((0.0005, 0.0007, 0.0007, 0.001, 0.0014))  # half size in model units
    for n, quad in CUBE:
        base = len(positions)
        for v in quad:
            positions.append((c[0] + v[0] * s, c[1] + v[1] * s, c[2] + v[2] * s))
            normals.append(n)
        indices += [base, base + 1, base + 2, base, base + 2, base + 3]
    count += 1

pos = b"".join(struct.pack("<3f", *p) for p in positions)
nor = b"".join(struct.pack("<3f", *n) for n in normals)
idx = b"".join(struct.pack("<H", i) for i in indices)
idx += b"\0" * (-len(idx) % 4)
blob = pos + nor + idx
lo = [min(p[k] for p in positions) for k in range(3)]
hi = [max(p[k] for p in positions) for k in range(3)]
doc = {"asset": {"version": "2.0", "generator": "make_star_dome.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "stars"}],
       "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2, "material": 0}]}],
       "materials": [{"name": "star", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "metallicFactor": 0, "roughnessFactor": 1},
                      "emissiveFactor": [1, 1, 1]}],
       "buffers": [{"byteLength": len(blob)}],
       "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(pos), "target": 34962},
                       {"buffer": 0, "byteOffset": len(pos), "byteLength": len(nor), "target": 34962},
                       {"buffer": 0, "byteOffset": len(pos) + len(nor), "byteLength": len(indices) * 2, "target": 34963}],
       "accessors": [{"bufferView": 0, "componentType": 5126, "count": len(positions), "type": "VEC3", "min": lo, "max": hi},
                     {"bufferView": 1, "componentType": 5126, "count": len(positions), "type": "VEC3"},
                     {"bufferView": 2, "componentType": 5123, "count": len(indices), "type": "SCALAR"}]}
js = json.dumps(doc, separators=(",", ":")).encode()
js += b" " * (-len(js) % 4)
glb = struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(js) + 8 + len(blob)) + struct.pack("<I4s", len(js), b"JSON") + js + struct.pack("<I4s", len(blob), b"BIN\0") + blob
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "models", "props", "stars.glb")
with open(path, "wb") as f:
    f.write(glb)
print(os.path.normpath(path), len(glb) // 1024, "KB,", len(indices) // 3, "triangles")
