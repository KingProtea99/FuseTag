"""Moonmire ground layers: four tileable 1024² textures (RGB color, A height) for the layered terrain material.

    python3 art/swamp/make_ground_layers.py            -> assets/textures/swamp/ground_{mud,moss,wetmud,roots}.png
                                                         + art/swamp/sheets/ground_layers.png (preview sheet)

Layer order is the terrain material's (docs/VISUAL_OVERHAUL_2026-12-10/07 §3 R1):
  0 mud     dry cracked mud with pebbles          (painted default)
  1 moss    moss and low leafy ground cover       (painted)
  2 wetmud  dark wet mud with ripples              (rule: below the wet height)
  3 roots   gnarled roots and stone                (rule: steep slopes, triplanar)
Every noise is periodic on the texture so the tiles repeat without seams. Seeded: rerunning writes the same files.
Style: stylized dark fairy tale (ART_DIRECTION.md): readable value groups, painted color shifts, cavities darker, tops lighter.
"""
import os
import sys

import numpy as np
from PIL import Image

N = 1024
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "assets", "textures", "swamp")
SHEETS = os.path.join(HERE, "sheets")


def rng(seed):
    return np.random.default_rng(seed)


# ---------------------------------------------------------------- periodic noise

def value_noise(cells, seed):
    """Smooth value noise with `cells` lattice cells across the tile (periodic)."""
    g = rng(seed).random((cells, cells))
    t = np.arange(N) * cells / N
    i0 = np.floor(t).astype(int)
    f = t - i0
    f = f * f * f * (f * (f * 6 - 15) + 10)
    i1 = (i0 + 1) % cells
    a = g[np.ix_(i0, i0)]
    b = g[np.ix_(i0, i1)]
    c = g[np.ix_(i1, i0)]
    d = g[np.ix_(i1, i1)]
    fy = f[:, None]
    fx = f[None, :]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(base, octaves, seed, gain=0.5):
    out = np.zeros((N, N))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        cells = base * (2 ** o)
        if cells > N // 2:
            break
        out += value_noise(cells, seed + o * 101) * amp
        total += amp
        amp *= gain
    return out / total


def worley(cells, seed, jitter=1.0):
    """Periodic cellular noise: F1, F2 distances (in cell units) and the id of the nearest cell."""
    r = rng(seed)
    pts = r.random((cells, cells, 2)) * jitter + (1 - jitter) * 0.5
    ids = r.random((cells, cells))
    t = (np.arange(N) + 0.5) * cells / N
    cy, cx = np.meshgrid(t, t, indexing="ij")
    iy, ix = np.floor(cy).astype(int), np.floor(cx).astype(int)
    f1 = np.full((N, N), 9.0)
    f2 = np.full((N, N), 9.0)
    nid = np.zeros((N, N))
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            gy, gx = iy + dy, ix + dx
            p = pts[gy % cells, gx % cells]
            py, px = gy + p[..., 0], gx + p[..., 1]
            d = np.sqrt((py - cy) ** 2 + (px - cx) ** 2)
            closer = d < f1
            f2 = np.where(closer, f1, np.minimum(f2, d))
            nid = np.where(closer, ids[gy % cells, gx % cells], nid)
            f1 = np.where(closer, d, f1)
    return f1, f2, nid


def warp(field, amount, seed, base=4):
    """Domain warp a periodic field by periodic noise (keeps the tile seamless)."""
    wy = (fbm(base, 4, seed) - 0.5) * amount
    wx = (fbm(base, 4, seed + 7) - 0.5) * amount
    yy, xx = np.meshgrid(np.arange(N), np.arange(N), indexing="ij")
    sy = (yy + wy * N).astype(int) % N
    sx = (xx + wx * N).astype(int) % N
    return field[sy, sx]


def blur(a, r):
    """Periodic box blur (three passes ~ gaussian)."""
    for _ in range(3):
        acc = np.zeros_like(a)
        for d in range(-r, r + 1):
            acc += np.roll(a, d, axis=0)
        a = acc / (2 * r + 1)
        acc = np.zeros_like(a)
        for d in range(-r, r + 1):
            acc += np.roll(a, d, axis=1)
        a = acc / (2 * r + 1)
    return a


def norm(a):
    lo, hi = np.percentile(a, 0.5), np.percentile(a, 99.5)
    return np.clip((a - lo) / max(hi - lo, 1e-6), 0, 1)


def ramp(t, stops):
    """Color ramp: stops = [(pos, (r,g,b) 0..255), ...] -> N x N x 3 floats 0..1."""
    t = np.clip(t, 0, 1)
    pos = np.array([s[0] for s in stops])
    cols = np.array([s[1] for s in stops], dtype=float) / 255.0
    out = np.zeros(t.shape + (3,))
    for c in range(3):
        out[..., c] = np.interp(t, pos, cols[:, c])
    return out


def shade(color, height, cavity, light=0.22, dark=0.35):
    """Painted shading: tops lighter, cavities darker (keeps the look readable under the toon ramp)."""
    k = 1.0 - dark * (1.0 - cavity) + light * (height - 0.5)
    return np.clip(color * k[..., None], 0, 1)


def hue_shift(color, amount, seed):
    """Low-frequency warm/cool shifts like a painter's glazes."""
    n = fbm(2, 3, seed) - 0.5
    warm = np.array([1.06, 1.0, 0.92])
    cool = np.array([0.93, 1.0, 1.06])
    w = np.clip(n * 2 * amount, -1, 1)[..., None]
    return np.clip(color * np.where(w > 0, 1 + (warm - 1) * w, 1 + (cool - 1) * -w), 0, 1)


# ---------------------------------------------------------------- layers

def mud():
    f1, f2, nid = worley(9, 11)
    f1 = warp(f1, 0.03, 12)
    f2 = warp(f2, 0.03, 12)
    crack = np.clip((f2 - f1) * 6.0, 0, 1)            # 0 in the crack, 1 on the plates
    plates = 0.55 + 0.25 * nid + 0.2 * fbm(6, 5, 13)    # each plate its own tilt/height
    curl = np.clip(1 - f1 * 0.9, 0, 1) ** 2 * 0.15      # plate edges curl up
    h = plates * crack ** 0.6 + curl * crack
    # pebbles
    p1, _, pid = worley(42, 14, 0.9)
    peb = np.clip(1 - p1 / 0.28, 0, 1) ** 1.5 * (pid > 0.72)
    h = np.maximum(h, 0.55 + 0.45 * peb * (peb > 0.01))
    grain = fbm(64, 3, 15)
    h = norm(h * 0.85 + grain * 0.15)
    color = ramp(plates * 0.6 + fbm(5, 4, 16) * 0.4,
                 [(0.0, (58, 44, 33)), (0.45, (86, 66, 47)), (0.75, (104, 82, 58)), (1.0, (118, 96, 70))])
    pebcol = ramp(pid, [(0.0, (74, 68, 60)), (1.0, (100, 92, 80))])
    color = np.where((peb > 0.05)[..., None], pebcol, color)
    color = shade(color, h, crack)
    return hue_shift(color, 0.6, 17), h


def moss():
    base = fbm(8, 6, 21)
    f1, _, nid = worley(28, 22, 0.95)
    clumps = np.clip(1 - f1 / 0.75, 0, 1) ** 0.7 * (0.6 + 0.4 * nid)
    fine = fbm(96, 3, 23)
    # small leaves: elongated cells
    l1, l2, lid = worley(60, 24, 1.0)
    leaf = np.clip((l2 - l1) * 3.0, 0, 1) * (lid > 0.55)
    h = norm(base * 0.25 + clumps * 0.55 + fine * 0.15 + leaf * 0.12)
    t = norm(base * 0.4 + clumps * 0.4 + fbm(3, 3, 25) * 0.4)
    color = ramp(t, [(0.0, (36, 46, 26)), (0.35, (52, 66, 34)), (0.7, (74, 88, 42)), (1.0, (100, 108, 54))])
    # dead-leaf flecks: rust and ochre (the witch's swamp autumn)
    fleck = (lid > 0.9) & (leaf > 0.3)
    color = np.where(fleck[..., None], ramp(lid, [(0.9, (112, 70, 34)), (1.0, (140, 104, 46))]), color)
    color = shade(color, h, np.clip(clumps * 1.4, 0.3, 1), light=0.3, dark=0.3)
    return hue_shift(color, 0.5, 26), h


def wetmud():
    base = fbm(5, 6, 31)
    ripple = np.sin((warp(fbm(3, 3, 32), 0.05, 33) * 40.0)) * 0.5 + 0.5
    # puddles: smooth low spots of a slow noise (not cells, which read as polygons)
    puddle = np.clip((fbm(4, 4, 34) - 0.6) / 0.12, 0, 1)
    puddle = blur(puddle, 3)
    h = norm(base * 0.65 + ripple * 0.12 - puddle * 0.35 + fbm(80, 2, 35) * 0.1)
    color = ramp(norm(base * 0.7 + fbm(2, 3, 36) * 0.3),
                 [(0.0, (26, 21, 17)), (0.5, (38, 31, 24)), (1.0, (54, 45, 34))])
    # puddles: dark with a faint teal of reflected sky (roughness is low on this whole layer)
    color = np.where((puddle > 0.25)[..., None], color * 0.6 + np.array([0.02, 0.04, 0.045]), color)
    color = shade(color, h, np.ones_like(h), light=0.15, dark=0.0)
    return hue_shift(color, 0.4, 37), h


def roots():
    # gnarled roots: warped ridged noise in two directions
    a = np.abs(fbm(3, 5, 41) - 0.5) * 2
    b = np.abs(fbm(5, 5, 42) - 0.5) * 2
    ridge = 1 - np.minimum(warp(a, 0.08, 43), warp(b, 0.06, 44))
    ridge = np.clip((ridge - 0.72) / 0.28, 0, 1) ** 0.8
    # stones between
    f1, f2, nid = worley(5, 45, 0.8)
    stone = np.clip(1 - f1 / 0.55, 0, 1) ** 0.6 * (nid > 0.35) * (0.6 + 0.4 * nid)
    dirt = fbm(20, 4, 46)
    h = norm(np.maximum(ridge * 1.0, stone * 0.7) + dirt * 0.15)
    bark = norm(fbm(64, 3, 47) * 0.6 + ridge * 0.4)
    rootcol = ramp(bark, [(0.0, (46, 33, 24)), (0.6, (78, 58, 40)), (1.0, (104, 82, 58))])
    stonecol = ramp(nid * 0.6 + dirt * 0.4, [(0.0, (70, 70, 66)), (0.6, (98, 96, 88)), (1.0, (124, 120, 108))])
    dirtcol = ramp(dirt, [(0.0, (40, 32, 25)), (1.0, (66, 54, 40))])
    color = np.where((ridge > stone * 0.7)[..., None] & (ridge > 0.12)[..., None], rootcol,
                     np.where((stone > 0.25)[..., None], stonecol, dirtcol))
    # moss creeping onto stone tops
    mossy = (fbm(6, 4, 50) > 0.58) & (h > 0.6)
    color = np.where(mossy[..., None], color * 0.5 + np.array([0.12, 0.17, 0.08]), color)
    color = shade(color, h, np.clip(h * 1.5, 0.2, 1), light=0.3, dark=0.45)
    return hue_shift(color, 0.5, 51), h


def save(name, color, height):
    rgba = np.dstack([color, height])
    img = Image.fromarray((np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")
    path = os.path.join(OUT, f"ground_{name}.png")
    img.save(path, optimize=True)
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(SHEETS, exist_ok=True)
    layers = [("mud", mud), ("moss", moss), ("wetmud", wetmud), ("roots", roots)]
    sheet = Image.new("RGB", (4 * 512 + 5 * 16, 2 * 512 + 3 * 16), (18, 18, 22))
    for i, (name, make) in enumerate(layers):
        color, height = make()
        img = save(name, color, height)
        x = 16 + i * (512 + 16)
        sheet.paste(img.convert("RGB").resize((256, 256)).crop((0, 0, 256, 256)).resize((512, 512), Image.NEAREST), (x, 16))
        # 2x2 tiling check of the color, and the height under it
        tile = Image.new("RGB", (512, 512))
        small = img.convert("RGB").resize((256, 256))
        for ty in range(2):
            for tx in range(2):
                tile.paste(small, (tx * 256, ty * 256))
        sheet.paste(tile, (x, 16))
        hgt = Image.fromarray((height * 255).astype(np.uint8), "L").resize((512, 512)).convert("RGB")
        sheet.paste(hgt, (x, 16 * 2 + 512))
        print(f"ground_{name}.png  height mean {height.mean():.2f}")
    sheet.save(os.path.join(SHEETS, "ground_layers.png"))


if __name__ == "__main__":
    sys.exit(main())
