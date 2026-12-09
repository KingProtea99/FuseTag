"""Draws the effect pictures of docs/IMPROVEMENTS_2026-12-09.md 2, 6 (python3 -I art/vfx/make_vfx_textures.py [--sheet]).

assets/textures/vfx/ (white on transparent: the view tints them with the sprite color):
  footprint_left / footprint_right  a sole with a small rune cut into it (the footprints only taggers see, 6.6)
  aura_ring                         the tagger's rune circle on the floor (2)
  seal_grid                         the rune lattice on a sealed window (Sealing Sill)
  star                              a five point star (stun and down, 6.5)
  streak                            one speed streak, flown past the camera as a particle (2nd round 3.6; 16 x 128)
  slats                             the cabinet's vents seen from inside (2nd round 1.3; 256 x 144, dark, not tinted)
  crack                             cracks over a vulnerable survivor's portrait (2nd round 3.1)
Same drawing method as make_hud_icons.py: signed distance fields, 1 pixel antialiasing, PNG from the standard library only.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "ui"))
import make_hud_icons as H  # noqa: E402
import make_perk_icons as P  # noqa: E402


def box(cx, cy, hx, hy):
    def d(x, y):
        qx, qy = abs(x - cx) - hx, abs(y - cy) - hy
        return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0)
    return d


def mirror(f):
    return lambda x, y: f(24.0 - x, y)


def sole(left):
    # forefoot and four toes, a narrow arch, a round heel: the toe points up (-y)
    shape = H.union(H.ell(11.0, 8.2, 4.7, 5.4), H.ell(12.0, 13.6, 3.2, 3.6), H.ell(12.4, 18.6, 3.3, 3.9),
                    H.disc(8.0, 2.4, 1.15), H.disc(10.0, 1.7, 1.2), H.disc(12.2, 1.6, 1.2), H.disc(14.3, 2.3, 1.05))
    runes = H.union(H.thick(12, 6.5, 12, 19, 0.8), H.thick(12, 9, 9.3, 6.6, 0.7), H.thick(12, 9, 14.7, 6.6, 0.7),
                    H.thick(12, 13, 9.6, 11.2, 0.7), H.thick(12, 13, 14.4, 11.2, 0.7), H.disc(12, 17, 0.9))
    shape = H.cut(shape, runes)
    return shape if left else mirror(shape)


def aura_ring():
    ticks = H.around(H.thick(12, 0.7, 12, 2.0, 0.55), 12, 12, 1, 24)
    glyph = H.around(H.union(H.thick(12, 3.7, 12, 5.6, 0.6), H.thick(12, 4.5, 10.8, 3.5, 0.5), H.thick(12, 4.5, 13.2, 3.5, 0.5)), 12, 12, 1, 6)
    return H.union(H.outline(H.disc(12, 12, 11.4), 0.8), H.outline(H.disc(12, 12, 10.2), 0.35), ticks, glyph,
                   H.outline(H.disc(12, 12, 6.2), 0.3))


def seal_grid():
    frame = H.outline(box(12, 12, 11.2, 11.2), 0.9)
    inner = H.outline(box(12, 12, 8.6, 8.6), 0.4)
    cross = H.union(H.thick(12, 0.8, 12, 23.2, 0.5), H.thick(0.8, 12, 23.2, 12, 0.5))
    diag = H.union(H.thick(3, 3, 21, 21, 0.4), H.thick(21, 3, 3, 21, 0.4))
    eye = H.union(H.outline(H.disc(12, 12, 3.4), 0.7), H.disc(12, 12, 1.2))
    return H.union(frame, inner, cross, diag, eye)


def star():
    pts = []
    for i in range(10):
        r = 10.5 if i % 2 == 0 else 4.4
        a = -math.pi / 2 + i * math.pi / 5
        pts += [12 + r * math.cos(a), 12.6 + r * math.sin(a)]
    return P.fill_poly(*pts)


def streak(w=16, h=128):
    """One speed streak (docs/IMPROVEMENTS_2026-12-09b.md 3.6): a soft line, brightest a third of the way along, fading to both ends."""
    rows = []
    for py in range(h):
        row = bytearray()
        v = (py + 0.5) / h
        along = min(1.0, v / 0.3) if v < 0.3 else max(0.0, (1.0 - v) / 0.7)
        for px in range(w):
            u = abs((px + 0.5) / w * 2 - 1)
            a = max(0.0, 1.0 - u) ** 2 * along
            row += bytes((255, 255, 255, int(round(a * 255))))
        rows.append(bytes(row))
    return rows


def slats(w=256, h=144):
    """Looking out of a cabinet (2nd round 1.3): dark wood with horizontal vents across the middle, darker toward the edges."""
    rows = []
    for py in range(h):
        row = bytearray()
        y = (py + 0.5) / h
        for px in range(w):
            x = (px + 0.5) / w
            band = 0.0
            if 0.12 < x < 0.88 and 0.18 < y < 0.82:
                k = (y - 0.18) / 0.64 * 7.0  # seven vents
                slit = abs((k % 1.0) - 0.5) * 2.0  # 0 in a vent's middle
                band = max(0.0, min(1.0, (0.62 - slit) / 0.08))
                side = min(x - 0.12, 0.88 - x) / 0.05
                band *= max(0.0, min(1.0, side))
            edge = min(1.0, math.hypot((x - 0.5) / 0.5, (y - 0.5) / 0.5) * 0.6)
            a = (1.0 - band) * 0.96 + band * edge * 0.35
            row += bytes((14, 10, 8, int(round(a * 255))))
        rows.append(bytes(row))
    return rows


def crack():
    """Cracks over a vulnerable survivor's portrait in the top bar (3.1): jagged lines from one corner."""
    lines = [(3, 2, 8, 8), (8, 8, 7, 13), (7, 13, 11, 17), (11, 17, 10, 22), (8, 8, 13, 10), (13, 10, 15, 7), (13, 10, 17, 14),
             (17, 14, 22, 15), (7, 13, 3, 15)]
    return H.union(*[H.thick(ax, ay, bx, by, 0.55) for ax, ay, bx, by in lines])


def main():
    out = os.path.join(HERE, "..", "..", "assets", "textures", "vfx")
    os.makedirs(out, exist_ok=True)
    items = [("footprint_left", H.render_sdf(sole(True), 64), 64, 64), ("footprint_right", H.render_sdf(sole(False), 64), 64, 64),
             ("aura_ring", H.render_sdf(aura_ring(), 256), 256, 256), ("seal_grid", H.render_sdf(seal_grid(), 128), 128, 128),
             ("star", H.render_sdf(star(), 64), 64, 64), ("streak", streak(), 16, 128),
             ("crack", H.render_sdf(crack(), 128), 128, 128), ("slats", slats(), 256, 144)]
    for name, rows, w, h in items:
        P.write_png(os.path.join(out, name + ".png"), rows, w, h)
    if "--sheet" in sys.argv:
        cell, pad, bg = 256, 16, (0x12, 0x17, 0x22)
        W, Hh = len(items) * (cell + pad) + pad, cell + 2 * pad
        canvas = [bytearray(bytes((*bg, 255)) * W) for _ in range(Hh)]
        for i, (name, rows, w, h) in enumerate(items):
            ox, oy = pad + i * (cell + pad) + (cell - w) // 2, pad + (cell - h) // 2
            for y, r in enumerate(rows):
                for x in range(w):
                    a = r[x * 4 + 3] / 255.0
                    for c in range(3):
                        canvas[oy + y][(ox + x) * 4 + c] = int(round(bg[c] + (r[x * 4 + c] - bg[c]) * a))
        P.write_png(os.path.join(HERE, "vfx_sheet.png"), [bytes(r) for r in canvas], W, Hh)


if __name__ == "__main__":
    main()
