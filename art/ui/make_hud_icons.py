"""Draws the HUD pictures of docs/IMPROVEMENTS_2026-12-09.md 3 (python3 -I art/ui/make_hud_icons.py [--sheet]).

assets/ui/icons/:
  herb_<id>.png, herb_<id>_fill.png   six herbs, each with its own shape (not only its color): outline = needed, fill = obtained
  portrait_<set>_<survivor|tagger>.png  head and shoulders of the eight forms (the survivor's emblem stays on the tagger form)
  map_survivor / map_tagger / map_cauldron / map_statue.png, map_me_00..23.png (the arrow turned in 15 degree steps)
  ability_<set>.png                   the four tagger abilities
  heart.png                          the terror radius heart (beats faster as a tagger comes closer)
  cd_00..cd_32.png                    the cooldown pie: frame n = n/32 of the time gone, a dark clockwise sweep over what is left
White on transparent (the HUD tints them with theme tokens), same drawing method as make_perk_icons.py: signed distance fields, 1 pixel
antialiasing, PNG from the standard library only, so the output is the same on every machine. --sheet writes art/ui/hud_icons_sheet.png.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_perk_icons as P  # noqa: E402

SIZE = 128


# ---------------------------------------------------------------- filled shapes (signed distance in grid units, negative inside)
def disc(cx, cy, r):
    return lambda x, y: math.hypot(x - cx, y - cy) - r


def ell(cx, cy, rx, ry):
    return lambda x, y: (math.hypot((x - cx) / rx, (y - cy) / ry) - 1.0) * min(rx, ry)


def union(*fs):
    return lambda x, y: min(f(x, y) for f in fs)


def cut(a, b):
    return lambda x, y: max(a(x, y), -b(x, y))


def clip(a, b):
    return lambda x, y: max(a(x, y), b(x, y))


def below(y0):  # the half plane y >= y0 (screen y grows downward)
    return lambda x, y: y0 - y


def above(y0):
    return lambda x, y: y - y0


def thick(ax, ay, bx, by, w):
    def d(x, y):
        px, py, vx, vy = x - ax, y - ay, bx - ax, by - ay
        t = max(0.0, min(1.0, (px * vx + py * vy) / (vx * vx + vy * vy or 1e-9)))
        return math.hypot(px - vx * t, py - vy * t) - w / 2
    return d


def outline(f, w=2.0):
    return lambda x, y: abs(f(x, y)) - w / 2


def tri(*pts):
    return P.fill_poly(*pts)


def mirror(f):
    return lambda x, y: f(24.0 - x, y)


def around(f, cx, cy, k, n):  # n copies of f turned about (cx, cy) by 360/n degrees
    def d(x, y):
        best = 1e9
        for i in range(n):
            a = -2 * math.pi * i / n
            dx, dy = x - cx, y - cy
            best = min(best, f(cx + dx * math.cos(a) - dy * math.sin(a), cy + dx * math.sin(a) + dy * math.cos(a)))
        return best
    return d


# ---------------------------------------------------------------- herbs: six shapes
HERBS = {
    # a flame drop: ember moss glows
    "embermoss": union(disc(12, 15, 6.2), tri(6.0, 13.5, 12, 1.5, 18.0, 13.5)),
    # a crystal with roots: frost root
    "frostroot": union(tri(12, 2, 17.5, 10, 12, 18, 6.5, 10), thick(12, 18, 12, 22.5, 1.8), thick(12, 18, 8, 22, 1.5), thick(12, 18, 16, 22, 1.5)),
    # a root with two leaves: mandrake
    "mandrake": union(tri(7.5, 10.5, 16.5, 10.5, 13, 22.5, 11, 22.5), disc(12, 12, 4.8), tri(12, 8, 5.5, 2, 9.5, 9), tri(12, 8, 18.5, 2, 14.5, 9)),
    # a crescent: moon petal
    "moonpetal": cut(disc(11.5, 12, 9), disc(16, 9.5, 7.2)),
    # a mushroom with spots: star cap
    "starcap": union(cut(clip(disc(12, 12, 9), above(12.5)), union(disc(9, 8.5, 1.5), disc(14.5, 7, 1.2), disc(15.5, 10.5, 1.0))),
                     tri(9.5, 12, 14.5, 12, 15.5, 21.5, 8.5, 21.5)),
    # a five petal flower: wisp bloom
    "wispbloom": cut(union(around(disc(12, 6.4, 3.9), 12, 12, 1, 5), disc(12, 12, 3.0)), disc(12, 12, 1.5)),
}


def herb_outline(f):
    return outline(f, 1.9)


# ---------------------------------------------------------------- portraits: head and shoulders
def bust():
    return union(disc(12, 9.3, 5.0), clip(ell(12, 24, 9.5, 7.2), above(24.0)))


def eyes(dy=0.0):
    return union(disc(10.1, 9.6 + dy, 0.8), disc(13.9, 9.6 + dy, 0.8))


def horns():
    return union(tri(7.6, 6.0, 6.2, 0.8, 10.2, 4.2), tri(16.4, 6.0, 17.8, 0.8, 13.8, 4.2))


def flame_on(cx, cy, k):
    return union(disc(cx, cy, 1.1 * k), tri(cx - 1.1 * k, cy, cx, cy - 3.2 * k, cx + 1.1 * k, cy))


SETS = ("flame", "frost", "shadow", "vine", "wind", "mirror", "bell", "book")


def portrait(set_id, tagger):
    base = bust()
    if set_id == "flame":  # candle flame on the head; the tagger's flame is huge and its wax runs down the face
        shape = union(base, flame_on(12, 3.6, 2.2 if tagger else 1.2))
        if tagger:
            shape = union(shape, thick(8.3, 11, 8.3, 14.5, 1.1), thick(15.8, 11, 15.8, 13.5, 1.1), disc(8.3, 14.7, 0.8), disc(15.8, 13.8, 0.8))
    elif set_id == "frost":  # a scarf; the tagger's scarf is icicles
        shape = union(base, ell(12, 15.2, 6.4, 1.6), tri(13.5, 15, 17.5, 16, 16.2, 21.5, 13, 19))
        if tagger:
            shape = union(shape, tri(4.5, 17, 6.5, 17, 5.2, 23), tri(17.5, 17, 19.5, 17, 18.8, 23), tri(8, 15.5, 10, 16.5, 8.6, 22))
    elif set_id == "shadow":  # a hood; the tagger's hood holds only two eyes
        hood = union(disc(12, 9.0, 6.9), clip(ell(12, 24, 10.0, 7.6), above(24.0)))
        face = disc(12, 10.4, 3.9 if not tagger else 4.2)
        shape = cut(hood, face)
        shape = union(shape, eyes(0.6) if tagger else disc(12, 11.4, 2.3))
        if tagger:
            return union(shape, horns())
        return shape
    elif set_id == "wind":  # a cloak blowing to one side; the tagger's is a storm with swirls
        shape = union(base, tri(4.5, 18, 12, 13.5, 22.5, 15, 20, 23))
        if tagger:
            shape = union(shape, outline(disc(20, 6, 2.6), 1.0), outline(disc(4.5, 9, 1.8), 1.0))
    elif set_id == "mirror":  # a hand mirror held up; the tagger's face is a mirror with a crack
        shape = union(base, outline(ell(19.5, 13, 2.4, 3.2), 1.2), thick(19.5, 16.2, 19.5, 21, 1.4))
        if tagger:
            shape = union(cut(base, ell(12, 9.6, 3.6, 4.0)), outline(ell(12, 9.6, 3.6, 4.0), 0.8), thick(10.5, 7, 13.5, 12, 0.6))
            return union(shape, horns(), outline(ell(19.5, 13, 2.4, 3.2), 1.2))
    elif set_id == "bell":  # a little bell on the chest; the tagger's head is a bell
        shape = cut(base, outline(union(clip(disc(12, 20, 2.6), above(20.5)), thick(9.4, 20.5, 14.6, 20.5, 0.6)), 0.7))
        if tagger:
            bell = union(clip(ell(12, 9, 6.2, 7.2), above(10.5)), thick(4.8, 10.5, 19.2, 10.5, 1.6), disc(12, 13, 1.4))
            shape = cut(union(clip(ell(12, 24, 9.5, 7.2), above(24.0)), bell), eyes(-1.0))
            return shape
    elif set_id == "book":  # glasses and a book under the arm; the tagger floats a book open over the head
        shape = cut(union(base, tri(15, 17, 21.5, 15.5, 22.5, 22, 16, 23)), union(outline(disc(10.1, 9.6, 1.4), 0.6), outline(disc(13.9, 9.6, 1.4), 0.6)))
        if tagger:
            shape = union(base, tri(5.5, 2.5, 12, 4, 12, 0.5, 5.5, -1), tri(18.5, 2.5, 12, 4, 12, 0.5, 18.5, -1))
    else:  # bandages (the vine set became a bandage / mummy set)
        shape = union(base, ell(12, 3.2, 0.1, 0.1))
        cuts = [thick(7.3, 7.2, 16.7, 5.4, 0.9), thick(7.2, 10.4, 16.8, 8.7, 0.9), thick(8.0, 4.4, 15.8, 12.5, 0.8)]
        if tagger:
            cuts += [thick(7.5, 13.0, 16.5, 11.6, 0.8), thick(8.2, 14.4, 15.6, 14.4, 0.8)]
            shape = union(shape, thick(16.5, 15.6, 21.5, 22, 1.5), thick(7.5, 16.5, 3.5, 22.5, 1.4))
        for c in cuts:
            shape = cut(shape, c)
    if tagger:
        shape = cut(union(shape, horns()), eyes())
    return shape


# ---------------------------------------------------------------- minimap pictures
def arrow(deg):
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    pts = [(12, 1.5), (19.5, 21), (12, 16.5), (4.5, 21)]
    turned = []
    for x, y in pts:
        dx, dy = x - 12, y - 12
        turned += [12 + dx * ca - dy * sa, 12 + dx * sa + dy * ca]
    return tri(*turned)


MAP = {
    "survivor": disc(12, 12, 7.5),
    "tagger": union(disc(12, 13.5, 6.2), tri(5.0, 11, 4.0, 2.5, 10, 8.5), tri(19.0, 11, 20.0, 2.5, 14, 8.5)),
    "cauldron": union(cut(disc(12, 13, 8.3), above(13.0)), clip(ell(12, 13, 8.3, 4.2), above(13.0)), thick(4.2, 13, 19.8, 13, 2.0),
                      thick(7.5, 20.5, 6.5, 23.0, 1.8), thick(16.5, 20.5, 17.5, 23.0, 1.8)),
    "statue": union(tri(12, 1.5, 19.5, 12, 12, 22.5, 4.5, 12)),
    # someone or something on the level above / below mine (docs/IMPROVEMENTS_2026-12-09c/08_MAP_UI.md 1): a small chevron
    "up": union(tri(12, 3, 21, 14, 3, 14), thick(12, 12, 12, 21, 4.0)),
    "down": union(tri(12, 21, 21, 10, 3, 10), thick(12, 3, 12, 12, 4.0)),
}

# ---------------------------------------------------------------- abilities (stroke icons like the perk icons)
ABILITY = {
    "flame": [P.poly(12, 2.5, 18, 11, 17.5, 17.5, 12, 21.5, 6.5, 17.5, 6, 11, closed=True), P.poly(12, 12, 9.5, 16, 12, 19, 14.5, 16, closed=True)],
    "frost": [P.seg(12, 2.5, 12, 21.5), P.seg(3.5, 7.2, 20.5, 16.8), P.seg(3.5, 16.8, 20.5, 7.2), P.poly(9.5, 4.5, 12, 7, 14.5, 4.5),
              P.poly(9.5, 19.5, 12, 17, 14.5, 19.5)],
    "shadow": [P.poly(3, 12, 10, 12), P.poly(7, 8, 11.5, 12, 7, 16), P.poly(14.5, 12, 21, 12), P.poly(17.5, 8, 22, 12, 17.5, 16), P.dot(12, 12, 1.4)],
    "vine": [P.arc(12, 12, 8, 200, 20), P.arc(12, 12, 4.2, 20, 200), P.lens(14, 6, 20.5, 2.8, 4.5), P.lens(7, 18.5, 3.2, 21.8, 4.5)],
    # Gust: three wind strokes curling at the end
    "wind": [P.seg(3, 8, 15, 8), P.arc(15, 5.5, 2.5, 270, 450), P.seg(3, 13, 19, 13), P.arc(19, 15.5, 2.5, 90, 270), P.seg(3, 18, 12, 18)],
    # Decoy: two figures, one solid and one dashed behind
    "mirror": [P.ring(9, 6.5, 2.5), P.poly(4.5, 21, 5.5, 11, 12.5, 11, 13.5, 21), P.dot(16, 6.5, 0.8), P.dot(18.5, 9.5, 0.8),
               P.dot(19.5, 13.5, 0.8), P.dot(20, 17.5, 0.8), P.dot(20.5, 21, 0.8)],
    # Toll: a bell with sound rings
    "bell": [P.poly(7, 17, 8, 9, 12, 5, 16, 9, 17, 17), P.seg(5, 17, 19, 17), P.dot(12, 20, 1.4), P.arc(12, 11, 9.5, 300, 330),
             P.arc(12, 11, 9.5, 210, 240)],
    # Seal Note: a paper slip with a seal mark
    "book": [P.poly(7, 2.5, 17, 2.5, 17, 21.5, 7, 21.5, closed=True), P.ring(12, 14, 2.6), P.seg(9.5, 6.5, 14.5, 6.5), P.seg(9.5, 9, 14.5, 9)],
}


# ---------------------------------------------------------------- rendering
def heart(runes=0):
    """The terror radius heart (docs/IMPROVEMENTS_2026-12-09c/09_UI_ART.md 5): an anatomical heart (a fuller left lobe, a smaller right
    one, two vessels on top) with `runes` rune strokes cut out of it, one more for each step closer to a tagger (1, 2, 3)."""
    body = union(ell(9.4, 12.2, 5.6, 6.2), ell(14.6, 11.6, 4.6, 5.4), tri(4.4, 13.5, 18.8, 13.0, 11.6, 22.0))
    vessels = union(thick(10.0, 7.5, 9.0, 1.8, 2.4), thick(13.4, 7.0, 15.6, 2.6, 2.0), thick(15.6, 2.6, 18.4, 2.2, 1.8))
    shape = union(body, vessels)
    strokes = [thick(9.2, 9.8, 9.2, 17.0, 1.1), thick(12.4, 9.4, 14.6, 13.6, 1.0), thick(14.6, 13.6, 12.4, 17.2, 1.0)]
    cuts = []
    if runes >= 1:
        cuts.append(strokes[0])
    if runes >= 2:
        cuts.append(strokes[1])
    if runes >= 3:
        cuts.append(strokes[2])
    for c in cuts:
        shape = cut(shape, c)
    return shape


def noise():
    """A loud noise notification (2nd round 6): a dot with two ripples, the way DbD marks one for the killer."""
    return union(disc(12, 12, 2.6), outline(disc(12, 12, 6.2), 1.4), outline(disc(12, 12, 10.2), 1.2))


def stir_arrow():
    """Which way to stir (2nd round 4.2): a ring arrow turning clockwise, open at the top left; mirrored for counter-clockwise."""
    def ring(x, y):
        dx, dy = x - 12, y - 12
        a = math.degrees(math.atan2(dx, -dy)) % 360  # 0 at the top, growing clockwise
        d = abs(math.hypot(dx, dy) - 8.0) - 1.3
        if a > 300:  # the gap the head points into
            d = max(d, min(a - 300, 360 - a) * 0.14)
        return d
    px, py = 12 + 8 * math.sin(math.radians(300)), 12 - 8 * math.cos(math.radians(300))
    tx, ty = 0.5, -0.866  # clockwise tangent at 300 degrees
    nx, ny = -ty, tx
    head = tri(px + tx * 3.6, py + ty * 3.6, px + nx * 3.0, py + ny * 3.0, px - nx * 3.0, py - ny * 3.0)
    return union(ring, head)


def render_sdf(f, size=SIZE, color=(255, 255, 255)):
    scale = size / 24.0
    rows = []
    for py in range(size):
        row = bytearray()
        for px in range(size):
            d = f((px + 0.5) / scale, (py + 0.5) / scale)
            a = max(0.0, min(1.0, 0.5 - d * scale))
            row += bytes((*color, int(round(a * 255))))
        rows.append(bytes(row))
    return rows


def cooldown_frame(n, steps=32, size=96):
    """Frame n of `steps`: n/steps of the time is gone; the dark sweep still covers the clockwise part from there to the top again."""
    elapsed = n / steps
    rows = []
    r = size / 2.0
    for py in range(size):
        row = bytearray()
        for px in range(size):
            dx, dy = px + 0.5 - r, py + 0.5 - r
            dist = math.hypot(dx, dy)
            turn = (math.atan2(dx, -dy) / (2 * math.pi)) % 1.0  # 0 at the top, growing clockwise
            inside = max(0.0, min(1.0, r - dist))
            covered = 1.0 if turn >= elapsed - 1e-9 and n < steps else 0.0
            # a 1 pixel soft edge on the sweep line, so the hand reads while it turns
            if n < steps and 0.0 < n:
                edge = abs(turn - elapsed) * 2 * math.pi * max(dist, 1.0)
                if edge < 1.0:
                    covered = max(covered, 1.0 - edge) if turn < elapsed else covered
            row += bytes((10, 13, 19, int(round(inside * covered * 0.78 * 255))))
        rows.append(bytes(row))
    return rows


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "..", "assets", "ui", "icons")
    os.makedirs(out, exist_ok=True)
    sheet = []

    def save(name, rows, size=SIZE, show=True):
        P.write_png(os.path.join(out, name + ".png"), rows, size, size)
        if show:
            sheet.append((name, rows, size))

    for h, f in HERBS.items():
        save("herb_" + h, render_sdf(herb_outline(f)))
        save("herb_%s_fill" % h, render_sdf(f))
    for s in SETS:
        for t in (False, True):
            save("portrait_%s_%s" % (s, "tagger" if t else "survivor"), render_sdf(portrait(s, t)))
    for name, f in MAP.items():
        save("map_" + name, render_sdf(f, 64), 64)
    for i in range(24):
        save("map_me_%02d" % i, render_sdf(arrow(i * 15), 64), 64, show=i == 0)
    for name, prims in ABILITY.items():
        save("ability_" + name, P.render(prims))
    save("heart", render_sdf(heart()))
    for n in (1, 2, 3):
        save("heart_%d" % n, render_sdf(heart(n)))
    save("noise", render_sdf(noise()))
    save("stir_cw", render_sdf(stir_arrow()))
    save("stir_ccw", render_sdf(mirror(stir_arrow())))
    for n in range(33):
        save("cd_%02d" % n, cooldown_frame(n), 96, show=n in (0, 8, 16, 24))
    if "--sheet" in sys.argv:  # review sheet on night ink, not shipped
        cols, pad, bg = 8, 16, (0x12, 0x17, 0x22)
        cell = 128
        rows_n = (len(sheet) + cols - 1) // cols
        w, h = cols * (cell + pad) + pad, rows_n * (cell + pad) + pad
        canvas = [bytearray(bytes((*bg, 255)) * w) for _ in range(h)]
        for i, (name, rows, size) in enumerate(sheet):
            ox, oy = pad + (i % cols) * (cell + pad) + (cell - size) // 2, pad + (i // cols) * (cell + pad) + (cell - size) // 2
            for y, r in enumerate(rows):
                for x in range(size):
                    a = r[x * 4 + 3] / 255.0
                    o = (ox + x) * 4
                    for c in range(3):
                        canvas[oy + y][o + c] = int(round(bg[c] + (r[x * 4 + c] if name.startswith("cd") is False else 120) * a - bg[c] * a))
        P.write_png(os.path.join(here, "hud_icons_sheet.png"), [bytes(r) for r in canvas], w, h)


if __name__ == "__main__":
    main()
