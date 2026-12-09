"""Writes assets/textures/night_sky.hdr: the night sky of Map 1, an equirectangular Radiance HDR (python3 -I art/maps/make_night_sky.py).

A smooth gradient (teal haze at the horizon, deep blue overhead, dark below) with a soft glow around the moon. The moon disk and the stars
are models (props/moon.glb, props/stars.glb), so this image only gives the sky colour, the ambient light (SH) and the reflections.
The moon direction is the same as `sun` in make_academy_scene.py. Needs numpy; deterministic.
"""
import os
import numpy as np

W, H = 1024, 512
MOON = np.array([0.5, 0.6, -0.45])
MOON /= np.linalg.norm(MOON)

u = (np.arange(W) + 0.5) / W
v = (np.arange(H) + 0.5) / H
phi = (u - 0.5) * 2 * np.pi                      # Bake.cpp uv(): u = 0.5 + atan2(x, z) / 2pi, v = acos(y) / pi
theta = v * np.pi
x = np.sin(theta)[:, None] * np.sin(phi)[None, :]
y = np.repeat(np.cos(theta)[:, None], W, 1)
z = np.sin(theta)[:, None] * np.cos(phi)[None, :]

up = np.clip(y, 0, 1)
horizon = np.array([0.020, 0.040, 0.095])        # near the fog colour, so the far walls melt into the sky
zenith = np.array([0.004, 0.010, 0.040])
below = np.array([0.008, 0.012, 0.024])
img = horizon + (zenith - horizon) * (up ** 0.6)[..., None]
img = np.where((y < 0)[..., None], below + (horizon - below) * (1 + y)[..., None] ** 2, img)
glow = np.clip(x * MOON[0] + y * MOON[1] + z * MOON[2], 0, 1)
img = img + (glow ** 24)[..., None] * np.array([0.05, 0.065, 0.10]) + (glow ** 160)[..., None] * np.array([0.125, 0.15, 0.2])  # half (04_CAMERA_FX.md 3)
img = img.astype(np.float32)

# RGBE, flat scanlines: mantissa = c / 2^e * 256 with e from the largest component
m = img.max(-1)
e = np.ceil(np.log2(np.maximum(m, 1e-30)))
f = 256.0 / 2.0 ** e
mant = np.clip(np.round(img * f[..., None]), 0, 255).astype(np.uint8)
out = np.concatenate([mant, (e + 128).astype(np.uint8)[..., None]], -1)
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "textures", "night_sky.hdr")
os.makedirs(os.path.dirname(path), exist_ok=True)
with open(path, "wb") as fh:
    fh.write(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n" % (H, W))
    fh.write(out.tobytes())
print(os.path.normpath(path), os.path.getsize(path) // 1024, "KB")
