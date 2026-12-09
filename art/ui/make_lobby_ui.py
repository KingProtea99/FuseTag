"""Lobby pictures (docs/IMPROVEMENTS_2026-12-09c/09_UI_ART.md 3): python3 -I art/ui/make_lobby_ui.py

assets/ui/icons/perk_diamond.png       128 x 128  the perk tile: a dark diamond with a faint rune pattern and a thin rim (white: tinted)
assets/ui/icons/perk_diamond_rim.png   128 x 128  a thicker bright rim drawn over a chosen perk (tinted gold)
Standard library only (make_perk_icons.py's PNG writer).
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_perk_icons as P  # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "ui", "icons")


def clamp01(v):
    return max(0.0, min(1.0, v))


def diamond(x, y, c, r):
    return (abs(x - c) + abs(y - c)) / math.sqrt(2) - r / math.sqrt(2)  # signed distance to a square turned 45 degrees


def tile(x, y):
    d = diamond(x, y, 64, 60)
    inside = clamp01(0.5 - d)
    pattern = 0.5 + 0.5 * math.sin((x + y) * 0.35) * math.sin((x - y) * 0.35)
    v = 0.1 + 0.05 * pattern
    rim = clamp01(1.2 - abs(d + 2.5))
    col = v + (0.75 - v) * rim
    return (col, col, col * 1.1, inside * 0.95)


def rim(x, y):
    d = diamond(x, y, 64, 62)
    a = clamp01(3.0 - abs(d + 3.0)) * clamp01(0.5 - d + 6)
    return (1.0, 1.0, 1.0, a)


def save(name, fn):
    rows = []
    for py in range(128):
        row = bytearray()
        for px in range(128):
            r, g, b, a = fn(px + 0.5, py + 0.5)
            row += bytes((int(clamp01(r) * 255), int(clamp01(g) * 255), int(clamp01(b) * 255), int(clamp01(a) * 255)))
        rows.append(bytes(row))
    P.write_png(os.path.join(OUT, name), rows, 128, 128)
    print("wrote", name)


if __name__ == "__main__":
    save("perk_diamond.png", tile)
    save("perk_diamond_rim.png", rim)
