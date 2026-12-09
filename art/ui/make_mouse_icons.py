"""Writes assets/ui/icons/mouse_left.png, mouse_right.png, mouse_middle.png: a mouse seen from above with the pressed button lit
(python3 -I art/ui/make_mouse_icons.py). Standard library only: a signed-distance drawing at 4x, boxed down to 48x64 RGBA."""
import math
import os
import struct
import zlib

W, H, SS = 48, 64, 4
INK = (236, 240, 250)     # outline
BODY = (20, 24, 36, 150)  # body fill (alpha)
LIT = (255, 196, 72)      # the pressed button


def sd_round_box(px, py, cx, cy, hx, hy, r):
    qx, qy = abs(px - cx) - hx + r, abs(py - cy) - hy + r
    return math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - r


def sample(px, py, lit):
    d = sd_round_box(px, py, 24, 32, 18, 29.5, 17)           # the body
    if d > 0.75:
        return (0, 0, 0, 0)
    inside_split = py < 27                                   # buttons are the top part, the palm the rest
    left = inside_split and px < 24
    right = inside_split and px >= 24
    wheel = sd_round_box(px, py, 24, 13.5, 3.2, 7.5, 3.2) < 0
    color, alpha = BODY[:3], BODY[3]
    if (lit == "left" and left and not wheel) or (lit == "right" and right and not wheel) or (lit == "middle" and wheel):
        color, alpha = LIT, 255
    seam = (inside_split and abs(py - 27) < 0.9) or (inside_split and abs(px - 24) < 0.9 and py < 27 and not wheel)
    wheel_edge = abs(sd_round_box(px, py, 24, 13.5, 3.2, 7.5, 3.2)) < 0.9
    if d > -1.7 or seam or wheel_edge:
        color, alpha = INK, 255
    return (*color, alpha)


def render(lit):
    rows = []
    for y in range(H):
        row = bytearray([0])
        for x in range(W):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(SS):
                for sx in range(SS):
                    r, g, b, a = sample(x + (sx + 0.5) / SS, y + (sy + 0.5) / SS, lit)
                    acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a
            n = SS * SS
            a = acc[3] / n
            row += bytes([round(acc[0] / acc[3]) if acc[3] else 0, round(acc[1] / acc[3]) if acc[3] else 0,
                          round(acc[2] / acc[3]) if acc[3] else 0, round(a)])
        rows.append(bytes(row))
    raw = b"".join(rows)
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "..", "..", "assets", "ui", "icons")
for lit in ("left", "right", "middle"):
    path = os.path.join(out, "mouse_%s.png" % lit)
    with open(path, "wb") as f:
        f.write(render(lit))
    print(os.path.normpath(path), os.path.getsize(path), "bytes")
