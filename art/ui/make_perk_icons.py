"""Draws the perk icons: assets/ui/icons/perk_<id>.png (python3 -I art/ui/make_perk_icons.py).

Line icons on a 24-unit grid, stroke 2 with round ends, white on transparent (the HUD tints them with theme tokens;
docs/ART_DIRECTION.md 5 PerkDiamond). Drawn as signed distance fields with 1-pixel antialiasing, written as PNG with
the standard library only, so the output is the same on every machine. --sheet also writes art/ui/perk_icons_sheet.png
(all icons on the night-ink background) for review.
"""
import math
import os
import struct
import sys
import zlib

SIZE = 128
UNIT = SIZE / 24.0
STROKE = 2.0  # grid units


# ---------------------------------------------------------------- primitives: each gives a signed distance in grid units
def seg(ax, ay, bx, by):
    def d(x, y):
        px, py, vx, vy = x - ax, y - ay, bx - ax, by - ay
        t = max(0.0, min(1.0, (px * vx + py * vy) / (vx * vx + vy * vy or 1e-9)))
        return math.hypot(px - vx * t, py - vy * t) - STROKE / 2
    return d


def poly(*pts, closed=False):
    pairs = list(zip(pts[0::2], pts[1::2]))
    segs = [seg(*pairs[i], *pairs[i + 1]) for i in range(len(pairs) - 1)]
    if closed:
        segs.append(seg(*pairs[-1], *pairs[0]))
    return lambda x, y: min(s(x, y) for s in segs)


def ring(cx, cy, r):
    return lambda x, y: abs(math.hypot(x - cx, y - cy) - r) - STROKE / 2


def dot(cx, cy, r):
    return lambda x, y: math.hypot(x - cx, y - cy) - r


def arc(cx, cy, r, a0, a1, w=STROKE):
    """Arc from a0 to a1 degrees (0 = right, 90 = down, screen coordinates), round ends, w units wide."""
    a0, a1 = math.radians(a0), math.radians(a1)
    ends = [(cx + r * math.cos(a), cy + r * math.sin(a)) for a in (a0, a1)]

    def d(x, y):
        a = math.atan2(y - cy, x - cx)
        span = (a1 - a0) % (2 * math.pi)
        if (a - a0) % (2 * math.pi) <= span:
            return abs(math.hypot(x - cx, y - cy) - r) - w / 2
        return min(math.hypot(x - ex, y - ey) for ex, ey in ends) - w / 2
    return d


def crescent(cx, cy, r, ox, oy, r2):
    """Filled disc at (cx, cy) with the disc at (ox, oy) cut out."""
    return lambda x, y: max(math.hypot(x - cx, y - cy) - r, -(math.hypot(x - ox, y - oy) - r2))


def lens(ax, ay, bx, by, w, steps=16):
    """Leaf outline from a to b, w units wide at the middle."""
    nx, ny = -(by - ay), bx - ax
    k = w / 2 / math.hypot(nx, ny)
    pts = []
    for side in (1, -1):
        for i in range(steps + 1):
            t = i / steps if side == 1 else 1 - i / steps
            o = side * k * math.sin(math.pi * t)
            pts += [ax + (bx - ax) * t + nx * o, ay + (by - ay) * t + ny * o]
    return poly(*pts, closed=True)


def ellipse(cx, cy, rx, ry, filled=False):
    def d(x, y):
        k = math.hypot((x - cx) / rx, (y - cy) / ry)
        e = (k - 1.0) * min(rx, ry)
        return e if filled else abs(e) - STROKE / 2
    return d


def fill_poly(*pts):
    pairs = list(zip(pts[0::2], pts[1::2]))

    def d(x, y):
        inside, best = False, 1e9
        for i in range(len(pairs)):
            (ax, ay), (bx, by) = pairs[i], pairs[(i + 1) % len(pairs)]
            if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
                inside = not inside
            px, py, vx, vy = x - ax, y - ay, bx - ax, by - ay
            t = max(0.0, min(1.0, (px * vx + py * vy) / (vx * vx + vy * vy or 1e-9)))
            best = min(best, math.hypot(px - vx * t, py - vy * t))
        return -best if inside else best
    return d


# ---------------------------------------------------------------- icons (24 x 24 grid, 2-unit margin)
ICONS = {
    # Cabinet opened fast: a cabinet with its door swung out and speed lines
    "quick_hands": [poly(9, 3, 20, 3, 20, 21, 9, 21, closed=True), poly(9, 3, 4, 6, 4, 18, 9, 21), dot(16.5, 12, 1.3),
                    seg(1.5, 9, 1.5, 9.01), seg(1.5, 15, 1.5, 15.01)],
    # Window sill sealed: an arched window crossed by a bar
    "sealing_sill": [poly(5, 21, 5, 10), poly(19, 21, 19, 10), arc(12, 10, 7, 180, 360), seg(3, 21, 21, 21), seg(12, 3, 12, 21),
                     seg(3, 14, 21, 14)],
    # Boil over: a cauldron with bubbles rising and a drip over the rim
    "boil_over": [seg(3, 11, 21, 11), arc(12, 11, 8, 0, 180), seg(7, 21, 7, 19.5), seg(17, 21, 17, 19.5), ring(9, 6, 1.6),
                  ring(14.5, 4, 1.2), dot(17.5, 7.5, 1.1), seg(4, 11, 4, 14.5)],
    # Hunter's eye: an eye with a slit pupil
    "hunters_eye": [arc(12, 20, 12, 222, 318), arc(12, 4, 12, 42, 138), ellipse(12, 12, 1.4, 3.2, filled=True)],
    # Dash: a double chevron with speed lines
    "dash": [poly(9, 5, 16, 12, 9, 19), poly(15, 5, 22, 12, 15, 19), seg(2, 9, 6, 9), seg(3.5, 15, 6, 15)],
    # Breakfall: an arrow down onto the ground with impact marks
    "breakfall": [seg(12, 2.5, 12, 14), poly(7.5, 10, 12, 14.5, 16.5, 10), seg(3, 19, 21, 19), seg(3.5, 15, 5.5, 16.5),
                  seg(20.5, 15, 18.5, 16.5)],
    # Leap: a jump arc over a sill
    "leap": [arc(12, 18, 8.5, 180, 345), poly(17.5, 13.5, 20.3, 15.8, 22.5, 12.5), poly(8.5, 21, 8.5, 16, 15.5, 16, 15.5, 21), seg(2, 21, 22, 21)],
    # Shadow step: a crescent moon over two footprints
    "shadow_step": [crescent(9, 8, 5.5, 11.8, 6.2, 4.6), ellipse(8, 18.5, 1.7, 2.6, filled=True), ellipse(15.5, 15, 1.7, 2.6, filled=True), dot(8, 14.7, 0.9), dot(15.5, 11.2, 0.9)],
    # Lightweight: a feather
    "lightweight": [arc(30, 22, 22, 196, 242), seg(4, 21, 9, 15), seg(11.3, 12.5, 16.5, 12.3), seg(9.5, 15.2, 14, 16),
                    seg(13.4, 9.5, 19, 7.5), poly(13, 4, 19.5, 3.5, 17.5, 9.5)],
    # Dead hard: a shield with a lightning bolt
    "dead_hard": [poly(12, 2.5, 20, 5.5, 20, 11, 12, 21.5, 4, 11, 4, 5.5, closed=True), poly(13, 6, 9.5, 12.5, 14, 12.5, 11, 18)],
    # Herb sense: a leaf with rays around it
    "herb_sense": [lens(5, 20, 19, 6, 9), seg(5, 20, 14.5, 10.5), seg(3, 9, 5.5, 10.5), seg(9.5, 2.5, 10.5, 5), seg(20.5, 15, 18, 14)],
    # Steady hands: the timing ring with a wide success zone and the needle
    "steady_hands": [ring(12, 12, 8.5), arc(12, 12, 8.5, 285, 340, w=4.5), seg(12, 12, 15.5, 5.5), dot(12, 12, 1.8)],
    # Hush: a finger over closed lips
    "hush": [arc(12, 10, 6, 20, 160), seg(6.5, 12, 17.5, 12), seg(12, 4, 12, 20), dot(12, 3.5, 1.4)],
    # Premonition: an open eye with three rays above
    "premonition": [arc(12, 22, 12, 225, 315), arc(12, 6, 12, 45, 135), dot(12, 14, 2), seg(12, 2.5, 12, 5), seg(5, 4.5, 6.5, 6.5), seg(19, 4.5, 17.5, 6.5)],
    # Camaraderie: two hands clasped (two arcs crossing) with a small cross
    "camaraderie": [arc(8, 14, 5, 180, 360), arc(16, 14, 5, 180, 360), seg(3, 14, 3, 21), seg(21, 14, 21, 21), seg(12, 2.5, 12, 7.5), seg(9.5, 5, 14.5, 5)],
    # Unbreakable: a cracked heart still whole
    "unbreakable": [poly(12, 20.5, 4, 12, 4, 7, 7, 4, 10, 4, 12, 7, 14, 4, 17, 4, 20, 7, 20, 12, closed=True), poly(12, 8, 10.5, 11.5, 13.5, 13, 12, 16.5)],
    # Quiet Pouch: a tied pouch with a muted wave
    "quiet_pouch": [poly(8, 7, 5, 12, 5, 19, 8, 21.5, 16, 21.5, 19, 19, 19, 12, 16, 7), seg(8, 7, 16, 7), poly(9, 3, 12, 7, 15, 3), seg(9.5, 14.5, 14.5, 14.5)],
    # Trickster: a barrier wall with a dash arrow past it
    "trickster": [poly(4, 21, 4, 5, 10, 5, 10, 21), seg(4, 13, 10, 13), seg(13, 9, 21, 9), poly(18, 6, 21, 9, 18, 12), seg(14, 15, 19, 15)],
    # Last Breath: an hourglass nearly empty
    "last_breath": [seg(5, 3, 19, 3), seg(5, 21, 19, 21), poly(7, 3, 7, 6, 12, 12, 17, 6, 17, 3), poly(7, 21, 7, 18, 12, 12, 17, 18, 17, 21), dot(12, 18.5, 1.6)],
    # Dark Affinity: a roof over a fading footprint
    "dark_affinity": [poly(3, 10, 12, 3, 21, 10), ellipse(12, 16, 2, 3, filled=True), dot(12, 11.3, 0.9), seg(6, 21, 7.5, 21), seg(16.5, 21, 18, 21)],
    # Predator's Ear: an ear with sound waves
    "predator_ear": [arc(10, 10, 6, 150, 400), poly(14.7, 13.5, 11, 17, 11, 21), arc(10, 10, 2.5, 170, 360), arc(14, 10, 8.5, 300, 360 + 30)],
    # Soft Step: a paw/boot with a shrinking ring
    "soft_step": [ellipse(12, 15, 2.6, 3.6, filled=True), dot(9.5, 9.5, 1), dot(12, 8.5, 1), dot(14.5, 9.5, 1), arc(12, 13, 9, 200, 340)],
    # Pursuer: eyes locked on a target ring
    "pursuer": [ring(15, 12, 6), dot(15, 12, 1.6), seg(2, 9, 7, 9), seg(2, 15, 7, 15), seg(15, 2.5, 15, 5), seg(15, 19, 15, 21.5)],
    # Ominous Aura: a cauldron with a pulse ring
    "ominous_aura": [seg(5, 13, 19, 13), arc(12, 13, 7, 0, 180), ring(12, 7, 2), arc(12, 7, 5, 200, 340)],
}


def render(prims, size=SIZE):
    scale = size / 24.0
    rows = []
    for py in range(size):
        row = bytearray()
        for px in range(size):
            x, y = (px + 0.5) / scale, (py + 0.5) / scale
            dmin = min(p(x, y) for p in prims)
            a = max(0.0, min(1.0, 0.5 - dmin * scale))
            row += bytes((255, 255, 255, int(round(a * 255))))
        rows.append(bytes(row))
    return rows


def write_png(path, rows, w, h):
    raw = b"".join(b"\x00" + r for r in rows)
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "..", "assets", "ui", "icons")
    os.makedirs(out, exist_ok=True)
    images = {}
    for name, prims in ICONS.items():
        images[name] = render(prims)
        write_png(os.path.join(out, "perk_%s.png" % name), images[name], SIZE, SIZE)
    if "--sheet" in sys.argv:  # review sheet: 6 columns on ink1 (#121722), not shipped
        cols, pad, bg = 6, 24, (0x12, 0x17, 0x22)
        rows_n = (len(ICONS) + cols - 1) // cols
        w, h = cols * (SIZE + pad) + pad, rows_n * (SIZE + pad) + pad
        canvas = [bytearray(bytes((*bg, 255)) * w) for _ in range(h)]
        for i, name in enumerate(ICONS):
            ox, oy = pad + (i % cols) * (SIZE + pad), pad + (i // cols) * (SIZE + pad)
            for y, r in enumerate(images[name]):
                for x in range(SIZE):
                    a = r[x * 4 + 3] / 255.0
                    o = (ox + x) * 4
                    for c in range(3):
                        canvas[oy + y][o + c] = int(round(bg[c] + (230 - bg[c]) * a))
        write_png(os.path.join(here, "perk_icons_sheet.png"), [bytes(r) for r in canvas], w, h)


if __name__ == "__main__":
    main()
