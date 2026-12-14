"""Writes assets/ui/minimap_{b1,f1,f2,f3}.png for the Moonmire map (python3 -I art/ui/make_minimap_moonmire.py; art/maps/make_moonmire.py
runs it after writing the scene, so the minimap follows the map).

The HUD (assets/ui/hud.ui, view/Hud.cpp, ViewTuning mapMinX..mapMaxZ, mapPpm, bigMapScale) shows one picture at 4 px/m over the whole map
(x -60..60, z -48..48: 480 x 384). Moonmire has one ground level (the ship deck and the salt store floor stay under the HUD's 2 m level
split), so the four level pictures are the same.
Look (same palette as art/ui/make_minimap.py, the academy's): terrain height in night-blue floor tones, water darker with a bank line,
outside the map's outline dim; structures from their own collision triangles seen from above: walls light, low cover dark green, decks
and floors above the ground a lighter floor; tree trunks as dots; windows and barriers marked like the academy's.
"""
import ast
import json
import math
import os
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
X0, X1, Z0, Z1, PPM = -60.0, 60.0, -48.0, 48.0, 4  # ViewTuning mapMinX = X0, mapMaxZ = Z1, mapWidth/mapDepth, mapPpm
W, H = int((X1 - X0) * PPM), int((Z1 - Z0) * PPM)
SS = 3  # supersampling
TX, TZ, T_BOTTOM, T_RANGE, WATER = 128.0, 112.0, -6.0, 16.0, -1.15  # art/maps/make_moonmire.py
WALL_H = 1.2  # a triangle reaching this far above the ground under it stops you: a wall (lower: cover you see over)

BG = (10, 14, 24)
WALL, LOW, DECK, TRUNK = (176, 188, 220), (52, 96, 70), (78, 92, 110), (120, 132, 150)
WINDOW, BARRIER = (214, 160, 92), (170, 120, 230)


def read_scene():
    ents, cur = [], None
    for line in open(os.path.join(ROOT, "assets", "scenes", "moonmire.scene"), encoding="utf-8").read().splitlines():
        if line == "entity":
            cur = {}
        elif line == "end" and cur is not None:
            ents.append(cur)
            cur = None
        elif cur is not None and " " in line:
            k, v = line.split(" ", 1)
            cur.setdefault(k, v)
    return ents


_MESH = {}


def mesh(model):
    """The model's collision triangles in engine coordinates (glTF z flipped), materials marked noCollide left out."""
    if model not in _MESH:
        data = open(os.path.join(ROOT, "assets", model), "rb").read()
        n = struct.unpack("<I", data[12:16])[0]
        j = json.loads(data[20:20 + n])
        blob = data[20 + n + 8:]

        def acc(i, comp):
            a = j["accessors"][i]
            bv = j["bufferViews"][a["bufferView"]]
            off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
            dt = {5126: np.float32, 5125: np.uint32, 5123: np.uint16}[a["componentType"]]
            arr = np.frombuffer(blob, dt, a["count"] * comp, off)
            return arr.reshape(-1, comp) if comp > 1 else arr

        tris = []
        for node in j["nodes"]:
            if "mesh" not in node:
                continue
            t = np.array(node.get("translation", [0, 0, 0]), dtype=np.float32)
            for p in j["meshes"][node["mesh"]]["primitives"]:
                mat = j["materials"][p["material"]] if "material" in p else {}
                if mat.get("extras", {}).get("mealkit_noCollide"):
                    continue
                pos = acc(p["attributes"]["POSITION"], 3) + t
                tris.append(pos[acc(p["indices"], 1)].reshape(-1, 3, 3))
        tri = np.concatenate(tris) if tris else np.zeros((0, 3, 3), np.float32)
        tri = tri * np.array([1, 1, -1], np.float32)
        _MESH[model] = tri
    return _MESH[model]


def outline():
    """OUTLINE from art/maps/make_moonmire.py (read, not run: the map script needs bpy-free numpy work and writes files)."""
    src = open(os.path.join(ROOT, "art", "maps", "make_moonmire.py"), encoding="utf-8").read()
    for node in ast.parse(src).body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == "OUTLINE" for t in node.targets):
            return ast.literal_eval(node.value)
    return []


def yaw_of(r):
    return 2 * math.atan2(r[1], r[3])  # the maps only turn models about y


def main():
    hm = np.array(Image.open(os.path.join(ROOT, "assets", "terrain", "moonmire.png")), dtype=np.float32)[::-1] / 65535.0
    h = hm * T_RANGE + T_BOTTOM  # [iz, ix], iz 0 = -z
    n = h.shape[0]

    def ground(x, z):
        fx = np.clip(((np.asarray(x) + TX / 2) / TX * (n - 1)).astype(int), 0, n - 1)
        fz = np.clip(((np.asarray(z) + TZ / 2) / TZ * (n - 1)).astype(int), 0, n - 1)
        return h[fz, fx]

    w, hh = W * SS, H * SS
    xs = np.linspace(X0, X1, w)
    zs = np.linspace(Z1, Z0, hh)  # image rows top = north
    gx_, gz_ = np.meshgrid(xs, zs)
    g = ground(gx_, gz_)
    gy, gx = np.gradient(g)
    shade = np.clip(1.0 + (gx * 0.8 - gy * 0.8) * 6.0, 0.6, 1.35)
    t = np.clip((g + 1.0) / 4.0, 0, 1)[..., None]
    land = (np.array([40, 56, 66]) * (1 - t) + np.array([66, 84, 92]) * t) * shade[..., None]
    water = np.array([18, 30, 46]) + np.zeros_like(land)
    rgb = np.where((g < WATER)[..., None], water, land)
    edge = (g < WATER).astype(np.float32)
    ring = np.array(Image.fromarray((edge * 255).astype(np.uint8)).filter(ImageFilter.FIND_EDGES)) > 0
    rgb[ring] = (84, 110, 130)
    img = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(img)

    def px(x, z):
        return ((x - X0) * PPM * SS, (Z1 - z) * PPM * SS)

    def box_quad(e):
        p = [float(v) for v in e["position"].split()]
        r = [float(v) for v in e["rotation"].split()]
        s = [float(v) for v in e["scale"].split()]
        a = yaw_of(r)
        c, sn = math.cos(a), math.sin(a)
        hx, hz = s[0] / 2, s[2] / 2
        return [px(p[0] + lx * c + lz * sn, p[2] - lx * sn + lz * c) for lx, lz in ((-hx, -hz), (hx, -hz), (hx, hz), (-hx, hz))], p, s

    ents = read_scene()
    layers = {"deck": [], "low": [], "wall": []}
    trunks = []
    for e in ents:
        kind, name, model = e.get("kind"), e.get("name", ""), e.get("model")
        if kind != "solid" or name.startswith("Edge "):
            continue
        if name.startswith("Tree "):
            p = [float(v) for v in e["position"].split()]
            trunks.append((p[0], p[2], 0.6 * float(e["scale"].split()[0])))
            continue
        if not model:  # a collision box: a ramp or a stair you walk on, or a wall
            pts, p, s = box_quad(e)
            if "bridge" in name or (e.get("color", "")[:2] == "00" and ("gangplank" in name or "stair" in name or "landing" in name or "ramp" in name)):
                layers["deck"].append(pts)
            else:
                layers["wall" if s[1] >= WALL_H else "low"].append(pts)
            continue
        tri = mesh(model)
        if not len(tri):
            continue
        p = [float(v) for v in e["position"].split()]
        a = yaw_of([float(v) for v in e["rotation"].split()])
        c, sn = math.cos(a), math.sin(a)
        sc = [float(v) for v in e["scale"].split()]
        x = tri[..., 0] * sc[0]
        z = tri[..., 2] * sc[2]
        wx = p[0] + x * c + z * sn
        wz = p[2] - x * sn + z * c
        wy = p[1] + tri[..., 1] * sc[1]
        cx, cz = wx.mean(1), wz.mean(1)
        above = wy.max(1) - ground(cx, cz)
        nrm = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        ny = np.abs(nrm[:, 1]) / (np.linalg.norm(nrm, axis=1) + 1e-9)
        low_part = wy.min(1) - ground(cx, cz) < 2.0  # reaches down to body height: something you bump into (not a roof)
        if model.split("/")[-1].startswith("landmark_"):  # buildings: their decks and floors, their walls
            floor = (ny > 0.7) & (above > 0.6) & (above < 4.5)  # (not roofs: a roof over a room hides the room)
            wall = (ny <= 0.7) & (above >= WALL_H) & low_part
            low = (ny <= 0.7) & (above >= 0.4) & (above < WALL_H)
        else:  # tiles and props: solid shapes seen from above
            floor = np.zeros(len(tri), bool)
            wall = (above >= WALL_H) & low_part
            low = (above >= 0.4) & (above < WALL_H)
        for mask, key in ((floor, "deck"), (low, "low"), (wall, "wall")):
            for i in np.nonzero(mask)[0]:
                layers[key].append([px(wx[i, k], wz[i, k]) for k in range(3)])
    for key, col in (("deck", DECK), ("low", LOW), ("wall", WALL)):
        for pts in layers[key]:
            d.polygon(pts, fill=col)
    for x, z, r in trunks:
        cx, cy = px(x, z)
        rr = r * PPM * SS
        d.ellipse((cx - rr, cy - rr, cx + rr, cy + rr), fill=TRUNK)
    for e in ents:
        if e.get("kind") in ("VaultWindow", "Barrier"):
            pts, _, _ = box_quad(e)
            d.polygon(pts, fill=WINDOW if e["kind"] == "VaultWindow" else BARRIER)
    # outside the outline: dimmed, the outline drawn
    poly = [px(x, z) for x, z in outline()]
    if len(poly) > 2:
        mask = Image.new("L", img.size, 0)
        ImageDraw.Draw(mask).polygon(poly, fill=255)
        dim = Image.eval(img, lambda v: int(v * 0.4))
        img = Image.composite(img, dim, mask)
        ImageDraw.Draw(img).line(poly + poly[:1], fill=(96, 112, 150), width=SS)
    img = img.resize((W, H), Image.LANCZOS).convert("RGBA")
    a = np.array(img)
    a[..., 3] = 236
    a[0, :, :3] = a[-1, :, :3] = a[:, 0, :3] = a[:, -1, :3] = (96, 112, 150)
    out = Image.fromarray(a)
    for level in ("b1", "f1", "f2", "f3"):
        out.save(os.path.join(ROOT, "assets", "ui", "minimap_%s.png" % level))
    print("assets/ui/minimap_{b1,f1,f2,f3}.png %d x %d (Moonmire)" % (W, H))


if __name__ == "__main__":
    main()
