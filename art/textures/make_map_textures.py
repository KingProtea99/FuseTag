"""Draws the tileable map textures: assets/textures/map/<name>_c.png (base color, sRGB) and <name>_n.png (tangent space normal).

    python3 -I art/textures/make_map_textures.py          # all of them (numpy; a few seconds each)
    python3 -I art/textures/make_map_textures.py --sheet  # also art/textures/map_textures_sheet.png for a look

Every texture wraps on both axes (periodic noise and cells), so the map meshes (art/blender/make_map_meshes.py) can repeat them in
world space at any size. Painted as heights first; the normal map comes from the height's slope and the color shades the grooves, so
mortar lines, cracks and leaf edges read in the moonlight even without the normal map. One texture is SIZE x SIZE and covers `meters`
(see TEXTURES) of the world.
"""
import os
import struct
import sys
import zlib

import numpy as np

SIZE = 512
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "assets", "textures", "map")


# ---------------------------------------------------------------- periodic noise
def value_noise(rng, cells, size=SIZE):
    """Smooth periodic noise in 0..1 with `cells` lattice cells across the tile."""
    g = rng.random((cells, cells))
    t = np.arange(size) * cells / size
    i0 = np.floor(t).astype(int)
    f = t - i0
    f = f * f * (3 - 2 * f)
    i1 = (i0 + 1) % cells
    i0 %= cells
    a = g[i0][:, i0] * (1 - f)[None, :] + g[i0][:, i1] * f[None, :]
    b = g[i1][:, i0] * (1 - f)[None, :] + g[i1][:, i1] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def fbm(rng, base, octaves=5, size=SIZE):
    out, amp, total = np.zeros((size, size)), 1.0, 0.0
    for o in range(octaves):
        cells = base * (2 ** o)
        if cells > size:
            break
        out += value_noise(rng, cells, size) * amp
        total += amp
        amp *= 0.5
    return out / total


def cells(rng, n, size=SIZE, jitter=1.0, aspect=1.0):
    """Periodic Voronoi: returns (F1 distance, F2 - F1 edge distance, cell id) in tile units (0..1)."""
    k = int(round(np.sqrt(n)))
    pts = []
    for gy in range(k):
        for gx in range(k):
            pts.append(((gx + 0.5 + (rng.random() - 0.5) * jitter) / k, (gy + 0.5 + (rng.random() - 0.5) * jitter) / k))
    pts = np.array(pts)
    y, x = np.mgrid[0:size, 0:size] / size
    d1 = np.full((size, size), 9.0)
    d2 = np.full((size, size), 9.0)
    cid = np.zeros((size, size), dtype=int)
    for i, (px, py) in enumerate(pts):
        dx = np.abs(x - px)
        dx = np.minimum(dx, 1 - dx) * aspect
        dy = np.abs(y - py)
        dy = np.minimum(dy, 1 - dy)
        d = np.sqrt(dx * dx + dy * dy)
        closer = d < d1
        d2 = np.where(closer, d1, np.minimum(d2, d))
        cid = np.where(closer, i, cid)
        d1 = np.where(closer, d, d1)
    return d1, d2 - d1, cid


def bricks(rows, cols, mortar, rng, size=SIZE, offset=0.5, jitter=0.0):
    """Running bond: returns (edge distance in tile units, brick id)."""
    y, x = np.mgrid[0:size, 0:size] / size
    row = np.floor(y * rows).astype(int)
    shift = (row % 2) * offset + rng.random(rows)[row % rows] * jitter
    u = (x * cols + shift) % cols
    col = np.floor(u).astype(int)
    fx, fy = u - col, y * rows - row
    edge = np.minimum(np.minimum(fx, 1 - fx) / cols, np.minimum(fy, 1 - fy) / rows)
    return edge, row * 97 + col


def smooth_step(e0, e1, v):
    t = np.clip((v - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def per_id(ids, rng, lo, hi):
    table = rng.uniform(lo, hi, ids.max() + 1)
    return table[ids]


def mix(a, b, t):
    t = t[..., None] if np.ndim(t) == 2 else t
    return np.asarray(a) * (1 - t) + np.asarray(b) * t


def rgb(h):
    return np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)])


# ---------------------------------------------------------------- the textures: each returns (color HxWx3 in 0..1, height 0..1, strength)
def stone_wall(rng):
    # ashlar: 0.5 m courses of 0.9..1.1 m blocks, each block its own shade, chipped edges, a little moss at the foot of the joints
    edge, ids = bricks(8, 4, 0.02, rng, jitter=0.15)
    chip = fbm(rng, 16) * 0.006
    joint = smooth_step(0.004, 0.012, edge + chip)
    grain = fbm(rng, 24)
    face = per_id(ids, rng, 0.82, 1.12)
    h = joint * (0.75 + 0.25 * grain) + (fbm(rng, 8) - 0.5) * 0.15
    base = mix(rgb("5A6274"), rgb("7C8498"), grain)
    col = base * face[..., None]
    col = mix(rgb("2A2F3A"), col, 0.35 + 0.65 * joint)
    moss = smooth_step(0.62, 0.8, fbm(rng, 6)) * (1 - joint)
    col = mix(col, rgb("3F5A3A"), moss * 0.6)
    return col, h, 3.0


def stone_dark(rng):
    col, h, s = stone_wall(rng)
    wet = fbm(rng, 5)
    return col * (0.55 + 0.15 * wet[..., None]) * np.array([0.9, 0.95, 1.05]), h, s


def flagstone(rng):
    # irregular slabs with dark joints and worn centres
    d1, edge, ids = cells(rng, 36, jitter=0.85)
    joint = smooth_step(0.006, 0.02, edge)
    face = per_id(ids, rng, 0.8, 1.15)
    wear = fbm(rng, 12)
    h = joint * (0.8 + 0.2 * wear)
    col = mix(rgb("4E5462"), rgb("6E7484"), wear) * face[..., None]
    col = mix(rgb("1E2128"), col, 0.25 + 0.75 * joint)
    crack = smooth_step(0.48, 0.5, fbm(rng, 20)) * smooth_step(0.52, 0.5, fbm(rng, 20, 3))
    col = mix(col, rgb("2A2E36"), crack * 0.4)
    return col, h, 2.5


def cobble(rng):
    # round cobbles packed tight (paths): dome per cell, grass in the gaps
    d1, edge, ids = cells(rng, 144, jitter=0.7)
    dome = np.clip(1 - (d1 * 12) ** 2, 0, 1)
    joint = smooth_step(0.003, 0.02, edge)
    h = dome * 0.6 + joint * 0.4
    face = per_id(ids, rng, 0.75, 1.2)
    col = mix(rgb("545A66"), rgb("7A7F8A"), fbm(rng, 16)) * face[..., None]
    gap = mix(rgb("2C3A2A"), rgb("262420"), fbm(rng, 10))
    col = mix(gap, col, joint)
    return col, h, 3.0


def grass(rng):
    n1, n2, blades = fbm(rng, 6), fbm(rng, 18), fbm(rng, 128, 2)
    h = 0.5 * n2 + 0.5 * blades
    col = mix(rgb("1F3122"), rgb("3B5A34"), n1 * 0.7 + blades * 0.3)
    dry = smooth_step(0.6, 0.78, fbm(rng, 4))
    col = mix(col, rgb("4C5638"), dry * 0.55)
    clover = smooth_step(0.7, 0.85, fbm(rng, 40))
    col = mix(col, rgb("2E4A2C"), clover * 0.5)
    return col, h, 1.5


def dirt(rng):
    n = fbm(rng, 10)
    d1, edge, ids = cells(rng, 400, jitter=1.0)
    pebble = np.clip(1 - d1 * 40, 0, 1) * (per_id(ids, rng, 0, 1) > 0.6)
    h = n * 0.6 + pebble * 0.6
    col = mix(rgb("2E2620"), rgb("4E4234"), n)
    col = mix(col, rgb("6A6660"), pebble * 0.7)
    return col, h, 2.0


def wood(rng):
    # planks 0.25 m wide, staggered ends, grain along x
    edge, ids = bricks(8, 2, 0.0, rng, offset=0.37, jitter=0.4)
    seam = smooth_step(0.002, 0.008, edge)
    y, x = np.mgrid[0:SIZE, 0:SIZE] / SIZE
    grain = 0.5 + 0.5 * np.sin((y * 160 + fbm(rng, 8) * 12) * np.pi)
    face = per_id(ids, rng, 0.75, 1.15)
    h = seam * (0.85 + 0.15 * grain)
    col = mix(rgb("3A2A1E"), rgb("6A4E36"), grain * 0.5 + fbm(rng, 30) * 0.5) * face[..., None]
    col = mix(rgb("150F0A"), col, 0.2 + 0.8 * seam)
    return col, h, 2.0


def hedge(rng):
    d1, edge, ids = cells(rng, 324, jitter=1.0)
    leaf = np.clip(1 - d1 * 30, 0, 1)
    n = fbm(rng, 12)
    h = leaf * 0.7 + n * 0.3
    col = mix(rgb("0F1F14"), rgb("2E5233"), leaf * 0.8 + n * 0.2) * per_id(ids, rng, 0.8, 1.2)[..., None]
    return col, h, 4.0


def rock(rng):
    # cliff faces and boulders: layered strata with cracks
    y, x = np.mgrid[0:SIZE, 0:SIZE] / SIZE
    n = fbm(rng, 8)
    strata = 0.5 + 0.5 * np.sin((y * 10 + n * 2.5) * 2 * np.pi)
    d1, edge, ids = cells(rng, 25, jitter=1.0)
    crack = smooth_step(0.004, 0.02, edge)
    h = strata * 0.4 + n * 0.3 + crack * 0.3
    col = mix(rgb("353840"), rgb("5D6068"), strata * 0.5 + n * 0.5) * per_id(ids, rng, 0.85, 1.1)[..., None]
    col = mix(rgb("1C1E22"), col, 0.4 + 0.6 * crack)
    moss = smooth_step(0.6, 0.75, fbm(rng, 5))
    col = mix(col, rgb("314A30"), moss * 0.5)
    return col, h, 3.0


def roof(rng):
    # slate tiles for the eaves and the tower caps
    edge, ids = bricks(16, 8, 0.0, rng, jitter=0.1)
    y = np.mgrid[0:SIZE, 0:SIZE][0] / SIZE
    lap = (y * 16) % 1.0
    h = smooth_step(0.0, 0.05, edge) * (0.4 + 0.6 * lap)
    col = mix(rgb("1E2230"), rgb("3A4054"), lap * 0.6 + fbm(rng, 20) * 0.4) * per_id(ids, rng, 0.8, 1.2)[..., None]
    return col, h, 3.0


def glass(rng):
    # greenhouse panes: a bright frame grid with misty glass
    y, x = np.mgrid[0:SIZE, 0:SIZE] / SIZE
    fx, fy = (x * 4) % 1, (y * 4) % 1
    frame = np.maximum(smooth_step(0.05, 0.03, np.minimum(fx, 1 - fx)), smooth_step(0.05, 0.03, np.minimum(fy, 1 - fy)))
    mist = fbm(rng, 6)
    h = 1 - frame
    col = mix(mix(rgb("355058"), rgb("5D8088"), mist), rgb("A8B4A0"), frame)
    return col, h, 1.0


def water(rng):
    n = fbm(rng, 6) * 0.5 + fbm(rng, 24) * 0.5
    return mix(rgb("0A1626"), rgb("1E3650"), n), n, 1.5


def trim(rng):
    # carved trim stone for plinths, cornices and lintels: smooth with fine chisel marks
    n = fbm(rng, 48)
    edge, ids = bricks(2, 2, 0.0, rng)
    seam = smooth_step(0.002, 0.008, edge)
    col = mix(rgb("6A7084"), rgb("8A90A4"), n) * per_id(ids, rng, 0.9, 1.08)[..., None]
    col = mix(rgb("30343E"), col, 0.3 + 0.7 * seam)
    return col, seam * 0.7 + n * 0.3, 2.0


def hay(rng):
    # pressed straw: fine streaks along x, darker binding twine every half metre
    y, x = np.mgrid[0:SIZE, 0:SIZE] / SIZE
    streak = fbm(rng, 6) * 0.4 + value_noise(rng, 128)[:, ::1] * 0.0
    straw = np.sin((y * 220 + fbm(rng, 12) * 30) * np.pi) * 0.5 + 0.5
    twine = smooth_step(0.02, 0.0, np.abs(((x * 4) % 1) - 0.5) - 0.47)
    h = straw * 0.7 + streak
    col = mix(rgb("6A5A2C"), rgb("B09A58"), straw * 0.6 + fbm(rng, 24) * 0.4)
    col = mix(col, rgb("3A2C1A"), twine * 0.8)
    return col, h, 2.0


# name: (painter, meters one tile covers)
TEXTURES = {
    "stone_wall": (stone_wall, 4.0), "stone_dark": (stone_dark, 4.0), "flagstone": (flagstone, 4.0), "cobble": (cobble, 3.0),
    "grass": (grass, 6.0), "dirt": (dirt, 5.0), "wood": (wood, 2.0), "hedge": (hedge, 2.0), "rock": (rock, 8.0),
    "roof": (roof, 4.0), "glass": (glass, 4.0), "water": (water, 12.0), "trim": (trim, 2.0),
    "hay": (hay, 2.0),
}


# ---------------------------------------------------------------- output
def normal_map(h, strength):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength * SIZE / 64
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength * SIZE / 64
    n = np.stack([-gx, gy, np.ones_like(h)], -1)  # +y up in the image is -v: OpenGL convention flips gy
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def write_png(path, img):
    img = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
    h, w, c = img.shape
    raw = b"".join(b"\x00" + img[y].tobytes() for y in range(h))
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    kind = 2 if c == 3 else 6
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, kind, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    os.makedirs(OUT, exist_ok=True)
    shown = []
    for i, (name, (paint, meters)) in enumerate(TEXTURES.items()):
        rng = np.random.default_rng(1000 + i)
        col, h, strength = paint(rng)
        h = (h - h.min()) / max(h.max() - h.min(), 1e-6)
        col = np.clip(col * (0.85 + 0.3 * h[..., None]), 0, 1)  # cavities a little darker
        write_png(os.path.join(OUT, name + "_c.png"), col)
        write_png(os.path.join(OUT, name + "_n.png"), normal_map(h, strength))
        shown.append(col)
        print("%-11s %g m" % (name, meters))
    if "--sheet" in sys.argv:
        small = [c[::4, ::4] for c in shown]
        cols = 5
        rows = (len(small) + cols - 1) // cols
        sheet = np.zeros((rows * 136 + 8, cols * 136 + 8, 3))
        for i, s in enumerate(small):
            y, x = 8 + (i // cols) * 136, 8 + (i % cols) * 136
            sheet[y:y + 128, x:x + 128] = s
        write_png(os.path.join(HERE, "map_textures_sheet.png"), sheet)


if __name__ == "__main__":
    main()
