"""Writes assets/ui/minimap_<level>.png: one top-down picture per level of Map 1 v4 for the HUD minimap and the big map
(python3 -I art/ui/make_minimap.py). docs/IMPROVEMENTS_2026-12-09c/08_MAP_UI.md 1.

Read from assets/scenes/academy.scene. North up (+z up, +x right), PPM pixels per metre over the whole map (X0..X1, Z0..Z1, like
ViewTuning mapMinX .. mapMaxZ). Like the cave and layer modes of the Minecraft minimap mods, a level's picture cuts away everything above
it: that level's floors in full, the level below dimly where this one has no floor (so drops and holes show), nothing higher. Walls that
stand at this level are light, low cover dark green, stairs and ramps that touch this level striped across their run, so the ways
up and down are easy to spot. Standard library only.
"""
import math
import os
import struct
import zlib

X0, X1, Z0, Z1, PPM = -48.0, 48.0, -40.0, 40.0, 4
W, H = int((X1 - X0) * PPM), int((Z1 - Z0) * PPM)
HERE = os.path.dirname(os.path.abspath(__file__))
SCENE = os.path.join(HERE, "..", "..", "assets", "scenes", "academy.scene")
OUT = os.path.join(HERE, "..", "..", "assets", "ui", "minimap_%s.png")
LEVELS = (("b1", -4.0), ("f1", 0.0), ("f2", 4.0), ("f3", 8.0))  # names used by view/Hud.cpp

BG = (10, 14, 24, 236)
WALL, WALL_EDGE = (176, 188, 220, 255), (214, 224, 246, 255)
LOW = (52, 96, 70, 255)
STAIR_A, STAIR_B = (196, 170, 112, 255), (120, 104, 72, 255)
BORDER = (96, 112, 150, 255)
FLOOR = {-4.0: (40, 50, 78), 0.0: (44, 64, 70), 4.0: (68, 78, 100), 8.0: (96, 96, 122)}


def read_scene():
    entities, block = [], {}
    for line in open(SCENE, encoding="utf-8").read().splitlines() + ["end"]:
        if line == "end":
            if block:
                entities.append(block)
            block = {}
        elif " " in line:
            k, v = line.split(" ", 1)
            block.setdefault(k, v)
    return entities


def shapes():
    """Plain boxes (x0, x1, z0, z1, bottom, top, name) and ramps (x0, x1, z0, z1, axis, low end, y at x0/z0, y at x1/z1)."""
    boxes, ramps = [], []
    for e in read_scene():
        if e.get("kind") != "solid" or "name" not in e:
            continue
        name = e["name"]
        if name.startswith("Boundary") or name.endswith(" block") or name.startswith(("Stall post", "Mezzanine post", "Gallery pillar", "Hall pillar")):
            continue  # thin posts and prop trunks would only be noise
        px, py, pz = map(float, e["position"].split())
        sx, sy, sz = map(float, e["scale"].split())
        qx, qy, qz, qw = map(float, e["rotation"].split())
        if abs(qw) < 0.9999:  # a ramp: the top face's two ends (rotate the local ends of the top face by the quaternion)
            def rot(v):
                tx = 2 * (qy * v[2] - qz * v[1])
                ty = 2 * (qz * v[0] - qx * v[2])
                tz = 2 * (qx * v[1] - qy * v[0])
                return (v[0] + qw * tx + (qy * tz - qz * ty), v[1] + qw * ty + (qz * tx - qx * tz), v[2] + qw * tz + (qx * ty - qy * tx))
            along_x = abs(qz) > abs(qx)
            half = (sx / 2, 0, 0) if along_x else (0, 0, sz / 2)
            ends = []
            for sgn in (-1, 1):
                d = rot((half[0] * sgn, sy / 2, half[2] * sgn))
                ends.append((px + d[0], py + d[1], pz + d[2]))
            ends.sort(key=lambda e: e[0] if along_x else e[2])
            if along_x:
                ramps.append((ends[0][0], ends[1][0], pz - sz / 2, pz + sz / 2, "x", ends[0][1], ends[1][1]))
            else:
                ramps.append((px - sx / 2, px + sx / 2, ends[0][2], ends[1][2], "z", ends[0][1], ends[1][1]))
            continue
        boxes.append((px - sx / 2, px + sx / 2, pz - sz / 2, pz + sz / 2, py - sy / 2, py + sy / 2, name))
    return boxes, ramps


def to_px(x, z):
    return int(round((x - X0) * PPM)), int(round((Z1 - z) * PPM))


def span(x0, x1, z0, z1):
    ax, ay = to_px(x0, z1)
    bx, by = to_px(x1, z0)
    return max(0, ax), min(W, bx), max(0, ay), min(H, by)


def png(rows):
    raw = b"".join(b"\x00" + b"".join(bytes(p) for p in row) for row in rows)

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def picture(level, boxes, ramps):
    # the highest floor at or below this level, per pixel
    top = [[-99.0] * W for _ in range(H)]
    for x0, x1, z0, z1, bottom, t, name in boxes:
        if t > level + 0.6:
            continue
        ax, bx, ay, by = span(x0, x1, z0, z1)
        for y in range(ay, by):
            row = top[y]
            for x in range(ax, bx):
                if t > row[x]:
                    row[x] = t
    pixels = [[BG] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            t = top[y][x]
            if t >= level - 0.6:
                pixels[y][x] = FLOOR.get(level, (60, 70, 90)) + (255,)
            elif t >= level - 4.6:  # the level below, dim and blue
                c = FLOOR.get(level - 4.0, (30, 40, 60))
                pixels[y][x] = (int(c[0] * 0.45 + 8), int(c[1] * 0.45 + 12), int(c[2] * 0.45 + 22), 255)
    # stairs and ramps that touch this level: stripes across the run
    for x0, x1, z0, z1, axis, y_a, y_b in ramps:
        lo, hi = min(y_a, y_b), max(y_a, y_b)
        if not (lo <= level + 0.6 and hi >= level - 0.6) or hi - lo < 1.0:
            continue
        ax, bx, ay, by = span(x0, x1, z0, z1)
        for y in range(ay, by):
            for x in range(ax, bx):
                k = x if axis == "x" else y
                pixels[y][x] = STAIR_A if (k // 3) % 2 == 0 else STAIR_B
    # low cover and walls standing on this level
    for x0, x1, z0, z1, bottom, t, name in boxes:
        if name.startswith(("Ground", "Plateau", "Catacomb slab", "Catacomb floor", "Gallery", "Library mezzanine", "Watch house roof", "Dorm balcony")):
            continue
        if bottom > level + 0.6 or t < level + 0.2:
            continue
        thin = min(x1 - x0, z1 - z0) <= 0.8
        tall = t >= level + 1.6
        ax, bx, ay, by = span(x0, x1, z0, z1)
        if t > level + 4.5 and not thin:  # a block rising through the level above (towers): a wall outline
            color, edge = WALL, WALL_EDGE
        elif thin and tall:
            color, edge = WALL, None
        elif tall:
            color, edge = WALL, WALL_EDGE
        else:
            color, edge = LOW, None
        for y in range(ay, by):
            for x in range(ax, bx):
                border = edge is not None and (x in (ax, bx - 1) or y in (ay, by - 1))
                pixels[y][x] = edge if border else color
    for i in range(W):
        for t in (0, 1, H - 2, H - 1):
            pixels[t][i] = BORDER
    for i in range(H):
        for t in (0, 1, W - 2, W - 1):
            pixels[i][t] = BORDER
    return pixels


def main():
    boxes, ramps = shapes()
    for name, level in LEVELS:
        path = OUT % name
        with open(path, "wb") as f:
            f.write(png(picture(level, boxes, ramps)))
        print(os.path.normpath(path), "%dx%d" % (W, H))
    old = os.path.join(HERE, "..", "..", "assets", "ui", "minimap.png")
    if os.path.exists(old):
        os.remove(old)


if __name__ == "__main__":
    main()
