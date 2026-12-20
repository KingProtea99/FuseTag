"""Draws the six herb silhouettes (docs/VISUAL_OVERHAUL_2026-12-10/05_ILLUSTRATION_UI.md 6.2: colour + shape, so colour-blind players can tell herbs apart).
python3 -I art/ui/make_herb_icons.py [--sheet]

assets/ui/icons/herb_<id>.png (128 px, white on transparent; the HUD tints them with the herb colour) and herb_map_<id>.png (64 px, for the map):
  moonpetal = crescent petal, embermoss = flame clump, frostroot = icicle root, starcap = star-capped mushroom, mandrake = human-shaped root, wispbloom = bell flower
Same signed-distance method as make_hud_icons.py: the output is the same on every machine. --sheet writes art/ui/herb_icons_sheet.png.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_perk_icons as P  # noqa: E402
from make_hud_icons import disc, ell, union, cut, clip, below, above, thick, tri, render_sdf  # noqa: E402


def moonpetal():  # a crescent petal on a short stem
    crescent = cut(disc(12, 10, 8.0), disc(15.2, 8.2, 7.0))
    return union(crescent, thick(12, 17, 12, 23, 1.8), thick(12, 21, 8, 19, 1.4))


def embermoss():  # three flame tongues, big in the middle, on a low mound
    def tongue(cx, h, w):
        return union(disc(cx, 20 - w, w), tri(cx - w, 20 - w, cx, 20 - h, cx + w, 20 - w))
    return union(tongue(12, 17, 3.6), tongue(6.5, 11, 2.8), tongue(17.5, 11, 2.8), ell(12, 21.5, 9.5, 2.0))


def frostroot():  # an icicle: long tapering point, a short crown of stalks on top
    return union(tri(8, 8, 16, 8, 12, 23.5), thick(7, 3, 8.5, 9, 1.8), thick(12, 1.5, 12, 9, 2.0), thick(17, 3, 15.5, 9, 1.8), disc(12, 8.5, 4.0))


def starcap():  # a mushroom whose cap is crowned with a four-point star
    cap = clip(ell(12, 13, 9.5, 8.0), above(13.0))
    star = union(tri(12, 1.0, 13.0, 5.0, 11.0, 5.0), tri(6.0, 7.0, 9.2, 8.0, 9.2, 6.0), tri(18.0, 7.0, 14.8, 8.0, 14.8, 6.0))
    return union(cap, thick(12, 13, 12, 22, 4.4), star)


def mandrake():  # a root shaped like a person: round head, leaf tuft, arms and legs
    return union(disc(12, 9, 3.6), thick(12, 12, 12, 17, 5.0), thick(12, 13, 5.5, 18, 1.8), thick(12, 13, 18.5, 18, 1.8),
                 thick(10.5, 17, 8, 23, 2.0), thick(13.5, 17, 16, 23, 2.0), tri(12, 1.0, 14.5, 5.6, 9.5, 5.6))


def wispbloom():  # a bell flower hanging from a curved stem
    bell = cut(clip(ell(12, 13, 6.5, 8.0), above(13.0)), disc(12, 12.2, 0.01))
    return union(bell, thick(5.5, 14, 18.5, 14, 2.0), disc(12, 17.5, 1.6), thick(12, 5, 12, 1.5, 1.8), thick(12, 1.5, 16, 1.0, 1.6))


HERBS = {"moonpetal": moonpetal, "embermoss": embermoss, "frostroot": frostroot, "starcap": starcap, "mandrake": mandrake, "wispbloom": wispbloom}


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "..", "assets", "ui", "icons")
    os.makedirs(out, exist_ok=True)
    sheet = []
    for name, make in HERBS.items():
        f = make()
        big, small = render_sdf(f, 128), render_sdf(f, 64)
        P.write_png(os.path.join(out, "herb_%s.png" % name), big, 128, 128)
        P.write_png(os.path.join(out, "herb_map_%s.png" % name), small, 64, 64)
        sheet.append((big, 128))
    if "--sheet" in sys.argv:
        pad, bg = 16, (0x12, 0x17, 0x22)
        w, h = len(sheet) * (128 + pad) + pad, 128 + 2 * pad
        canvas = [bytearray(bytes((*bg, 255)) * w) for _ in range(h)]
        for i, (rows, size) in enumerate(sheet):
            ox = pad + i * (128 + pad)
            for y, r in enumerate(rows):
                for x in range(size):
                    a = r[x * 4 + 3] / 255.0
                    for c in range(3):
                        canvas[pad + y][(ox + x) * 4 + c] = int(round(bg[c] * (1 - a) + 255 * a))
        P.write_png(os.path.join(here, "herb_icons_sheet.png"), [bytes(r) for r in canvas], w, h)


if __name__ == "__main__":
    main()
