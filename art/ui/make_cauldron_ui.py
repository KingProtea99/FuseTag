"""The 2D stirring stage (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 3): python3 -I art/ui/make_cauldron_ui.py

assets/ui/cauldron/:
  cauldron.png  560 x 560  the cauldron seen from above: an iron rim with rivets and two handles, a glow of fire under it; the middle is
                           open (the liquid is drawn under it)
  liquid.png    560 x 560  white swirling liquid with bubbles (the HUD tints it: murky green at the start, clear violet near the end)
  ladle.png     160 x 160  the stirring stick's top seen from above (where the cursor is), with a little shadow
  hint.png       96 x  96  a see-through hand cursor (the first time: it circles to show what to do, no text)
  runes_dim.png / runes_lit.png  520 x 56  the gauge: ten runes, dark and lit (the lit one is clipped by the progress)
assets/ui/icons/ghost_mouse.png, ghost_mouse_down.png  48 x 64  the herb missions' see-through pointer (07_QUEST_UI.md 1), left
                           button lit while pressing
White or colored on transparent, standard library only (same PNG writer as make_perk_icons.py), the same output on every machine.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_perk_icons as P  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "assets", "ui", "cauldron")


def clamp01(v):
    return max(0.0, min(1.0, v))


def smooth(e0, e1, x):
    t = clamp01((x - e0) / (e1 - e0))
    return t * t * (3 - 2 * t)


def over(dst, src):
    """src over dst, both (r, g, b, a) floats 0..1 (straight alpha)."""
    sa = src[3]
    da = dst[3] * (1 - sa)
    a = sa + da
    if a <= 0:
        return (0.0, 0.0, 0.0, 0.0)
    return tuple((src[i] * sa + dst[i] * da) / a for i in range(3)) + (a,)


def save(name, w, h, pixel):
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            r, g, b, a = pixel(x + 0.5, y + 0.5)
            row += bytes((int(round(clamp01(r) * 255)), int(round(clamp01(g) * 255)), int(round(clamp01(b) * 255)),
                          int(round(clamp01(a) * 255))))
        rows.append(bytes(row))
    P.write_png(os.path.join(OUT, name), rows, w, h)
    print("wrote", name)


def noise(x, y, seed=0):
    """Smooth value noise 0..1."""
    def h(ix, iy):
        n = (ix * 374761393 + iy * 668265263 + seed * 2246822519) & 0xFFFFFFFF
        n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
        return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a, b, c, d = h(ix, iy), h(ix + 1, iy), h(ix, iy + 1), h(ix + 1, iy + 1)
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy


S = 560
C = S / 2
INNER = 200  # the liquid's radius
RIM = 236    # the rim's outer radius


def cauldron(x, y):
    dx, dy = x - C, y - C
    r = math.hypot(dx, dy)
    a = math.atan2(dy, dx)
    px = (0.0, 0.0, 0.0, 0.0)
    # fire glow around and under the pot
    glow = smooth(RIM + 44, RIM - 10, r) * smooth(RIM - 12, RIM, r) * 0.55 * (0.8 + 0.2 * noise(a * 3 + 10, r / 30, 4))
    px = over(px, (1.0, 0.48, 0.15, glow))
    # handles at left and right: iron rings
    for side in (-1, 1):
        hx, hy = C + side * (RIM + 6), C
        hr = math.hypot(x - hx, y - hy)
        ring = 1 - smooth(5, 7, abs(hr - 26))
        if ring > 0 and side * (x - hx) > -8:
            px = over(px, (0.2, 0.2, 0.24, ring))
    # the rim: a thick iron ring, lit from the top left
    rim = smooth(RIM + 1, RIM - 1, r) * smooth(INNER - 1, INNER + 1, r)
    if rim > 0:
        t = (r - INNER) / (RIM - INNER)  # 0 inner edge .. 1 outer edge
        bevel = math.cos((t - 0.35) * math.pi * 1.1)
        light = 0.5 + 0.5 * (-(dx + dy) / max(r, 1) * 0.7071)
        v = 0.12 + 0.16 * bevel * (0.5 + light) + 0.05 * noise(x / 9, y / 9, 1)
        col = (v * 0.92, v * 0.95, v * 1.08)
        # rivets
        for k in range(16):
            ra = 2 * math.pi * k / 16
            rx, ry = C + math.cos(ra) * (INNER + RIM) / 2, C + math.sin(ra) * (INNER + RIM) / 2
            d = math.hypot(x - rx, y - ry)
            if d < 7:
                hl = clamp01(1 - math.hypot(x - rx + 2, y - ry + 2) / 5)
                col = tuple(c * 0.6 + 0.35 * hl for c in col)
        # a rim shadow inside (the liquid sits lower)
        px = over(px, col + (rim,))
    inner_shadow = smooth(INNER + 2, INNER - 22, r) * (1 - smooth(INNER - 1, INNER + 1, r))
    px = over(px, (0.0, 0.0, 0.0, 0.55 * (1 - inner_shadow) * smooth(INNER - 26, INNER, r) * (1 - smooth(INNER, INNER + 2, r))))
    return px


_rnd = random.Random(11)
BUBBLES = []
for _ in range(34):
    _r, _a = _rnd.uniform(0, INNER - 16), _rnd.uniform(0, 2 * math.pi)
    BUBBLES.append((C + math.cos(_a) * _r, C + math.sin(_a) * _r, _rnd.uniform(4, 11)))


def liquid(x, y):
    dx, dy = x - C, y - C
    r = math.hypot(dx, dy)
    if r > INNER + 2:
        return (1.0, 1.0, 1.0, 0.0)
    a = math.atan2(dy, dx)
    swirl = math.sin(a * 3 + r / 18.0) * 0.5 + 0.5
    n = noise(x / 22, y / 22, 7)
    v = 0.55 + 0.25 * swirl * (r / INNER) + 0.2 * n
    for bx, by, bs in BUBBLES:
        d = math.hypot(x - bx, y - by)
        if d < bs:
            v = max(v, 0.85 + 0.15 * (1 - abs(d - bs * 0.75) / (bs * 0.25 + 1)))
    edge = smooth(INNER + 2, INNER - 1, r)
    return (v, v, v, edge)


def ladle(x, y):
    c = 80.0
    dx, dy = x - c, y - c
    r = math.hypot(dx, dy)
    px = (0.0, 0.0, 0.0, 0.0)
    shadow = smooth(30, 18, math.hypot(dx - 8, dy - 10)) * 0.45
    px = over(px, (0.0, 0.0, 0.0, shadow))
    if r < 24:  # the stick's end: wood rings
        ring = 0.5 + 0.5 * math.sin(r * 1.3 + noise(x / 6, y / 6, 3) * 3)
        light = clamp01(0.6 - (dx + dy) / 60)
        base = (0.55 + 0.15 * ring + 0.2 * light, 0.36 + 0.1 * ring + 0.12 * light, 0.2 + 0.05 * ring)
        a = smooth(24, 22.5, r)
        rim = smooth(19, 23, r) * 0.35
        px = over(px, (base[0] * (1 - rim), base[1] * (1 - rim), base[2] * (1 - rim), a))
    return px


def hint(x, y):
    c = 48.0
    dx, dy = x - c, y - c
    r = math.hypot(dx, dy)
    ring = (1 - smooth(2.5, 4.0, abs(r - 30))) * 0.9
    dot = smooth(14, 11, r)
    return (1.0, 1.0, 1.0, max(ring, dot) * 0.6)


RUNE_PATHS = [  # each rune: strokes in a 0..1 box
    [((0.5, 0.1), (0.5, 0.9)), ((0.5, 0.3), (0.8, 0.1)), ((0.5, 0.5), (0.8, 0.3))],
    [((0.3, 0.1), (0.3, 0.9)), ((0.3, 0.1), (0.75, 0.35)), ((0.75, 0.35), (0.3, 0.6))],
    [((0.2, 0.9), (0.5, 0.1)), ((0.5, 0.1), (0.8, 0.9)), ((0.3, 0.6), (0.7, 0.6))],
    [((0.5, 0.1), (0.5, 0.9)), ((0.2, 0.35), (0.8, 0.65)), ((0.8, 0.35), (0.2, 0.65))],
    [((0.3, 0.1), (0.3, 0.9)), ((0.7, 0.1), (0.7, 0.9)), ((0.3, 0.5), (0.7, 0.5))],
    [((0.2, 0.2), (0.8, 0.8)), ((0.8, 0.2), (0.2, 0.8)), ((0.5, 0.1), (0.5, 0.35))],
    [((0.3, 0.1), (0.7, 0.5)), ((0.7, 0.5), (0.3, 0.9)), ((0.3, 0.1), (0.3, 0.9))],
    [((0.5, 0.1), (0.8, 0.5)), ((0.8, 0.5), (0.5, 0.9)), ((0.5, 0.9), (0.2, 0.5)), ((0.2, 0.5), (0.5, 0.1))],
    [((0.5, 0.1), (0.5, 0.9)), ((0.2, 0.1), (0.8, 0.1)), ((0.2, 0.9), (0.8, 0.9))],
    [((0.2, 0.1), (0.5, 0.5)), ((0.8, 0.1), (0.5, 0.5)), ((0.5, 0.5), (0.5, 0.9))],
]


def seg_dist(px, py, a, b):
    vx, vy = b[0] - a[0], b[1] - a[1]
    t = clamp01(((px - a[0]) * vx + (py - a[1]) * vy) / (vx * vx + vy * vy or 1e-9))
    return math.hypot(px - a[0] - vx * t, py - a[1] - vy * t)


def runes(lit):
    cell = 52.0

    def px(x, y):
        k = int(x // cell)
        if k >= len(RUNE_PATHS):
            return (0, 0, 0, 0)
        lx, ly = (x - k * cell) / cell, (y - 2) / cell
        d = min(seg_dist(lx, ly, a, b) for a, b in RUNE_PATHS[k]) * cell
        stroke = smooth(3.2, 2.0, d)
        if lit:
            glow = smooth(12, 2, d) * 0.5
            return over((0.62, 0.72, 1.0, glow), (0.92, 0.95, 1.0, stroke))
        return (0.6, 0.64, 0.72, stroke * 0.35)
    return px


def poly_inside(x, y, pts):
    inside = False
    for i in range(len(pts)):
        (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % len(pts)]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
            inside = not inside
    return inside


def poly_dist(x, y, pts):
    d = min(seg_dist(x, y, pts[i], pts[(i + 1) % len(pts)]) for i in range(len(pts)))
    return -d if poly_inside(x, y, pts) else d


ARROW = [(2, 2), (2, 30), (9, 23), (14, 34), (19, 32), (14, 21), (23, 21)]


def ghost_mouse(pressed):
    """A pointer (tip at the top left corner) and a small mouse beside it; pressed: its left button lit."""
    def px(x, y):
        out = (0.0, 0.0, 0.0, 0.0)
        d = poly_dist(x, y, ARROW)
        out = over(out, (0.05, 0.06, 0.09, smooth(2.6, 1.4, d)))  # dark outline
        out = over(out, (1.0, 1.0, 1.0, smooth(0.6, -0.6, d)))
        # the mouse: a rounded body, a line between the buttons, the left one lit when pressed
        mx, my, rw, rh = 34.0, 47.0, 10.0, 14.0
        e = (math.hypot((x - mx) / rw, (y - my) / rh) - 1.0) * rw
        out = over(out, (0.05, 0.06, 0.09, smooth(2.2, 1.0, e)))
        if e < 0.5:
            body = (0.92, 0.94, 1.0)
            if pressed and y < my - 1 and x < mx - 0.6:
                body = (0.62, 0.78, 1.0)
            if abs(y - (my - 1)) < 0.7 or (y < my - 1 and abs(x - mx) < 0.6):
                body = (0.05, 0.06, 0.09)
            out = over(out, body + (smooth(0.6, -0.6, e),))
        return out
    return px


def main():
    os.makedirs(OUT, exist_ok=True)
    icons = os.path.join(HERE, "..", "..", "assets", "ui", "icons")
    os.makedirs(icons, exist_ok=True)
    for pressed, name in ((False, "ghost_mouse.png"), (True, "ghost_mouse_down.png")):
        rows = []
        f = ghost_mouse(pressed)
        for y in range(64):
            row = bytearray()
            for x in range(48):
                r, g, b, a = f(x + 0.5, y + 0.5)
                row += bytes((int(round(clamp01(r) * 255)), int(round(clamp01(g) * 255)), int(round(clamp01(b) * 255)),
                              int(round(clamp01(a) * 255))))
            rows.append(bytes(row))
        P.write_png(os.path.join(icons, name), rows, 48, 64)
        print("wrote", name)
    save("cauldron.png", S, S, cauldron)
    save("liquid.png", S, S, liquid)
    save("ladle.png", 160, 160, ladle)
    save("hint.png", 96, 96, hint)
    save("runes_dim.png", 520, 56, runes(False))
    save("runes_lit.png", 520, 56, runes(True))


if __name__ == "__main__":
    main()
