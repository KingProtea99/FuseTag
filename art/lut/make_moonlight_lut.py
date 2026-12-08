"""Writes assets/lut/moonlight.cube: the night grade of docs/ART_DIRECTION.md 6 (python3 art/lut/make_moonlight_lut.py).

Split tone in sRGB: shadows lean to moonlight blue, highlights to candle orange; 15% less saturation so only
the meaning colors (roles, herbs, cauldrons) stand out; a little contrast. Standard library only, deterministic.
"""
import os

SIZE = 33
SHADOW = (-0.020, 0.000, 0.045)    # moonlight #9FB8FF direction, added where it is dark
HIGHLIGHT = (0.030, 0.012, -0.020)  # candle #FFB45A direction, added where it is bright
DESATURATE = 0.15
CONTRAST = 1.06


def grade(r, g, b):
    lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
    r, g, b = (c + (lum - c) * DESATURATE for c in (r, g, b))
    dark, bright = (1.0 - lum) ** 2, lum ** 2
    r, g, b = (c + s * dark + h * bright for c, s, h in zip((r, g, b), SHADOW, HIGHLIGHT))
    r, g, b = ((c - 0.5) * CONTRAST + 0.5 for c in (r, g, b))
    return tuple(min(1.0, max(0.0, c)) for c in (r, g, b))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "..", "assets", "lut", "moonlight.cube")
    lines = ["# FuseTag moonlight grade (art/lut/make_moonlight_lut.py)", 'TITLE "FuseTag moonlight"', f"LUT_3D_SIZE {SIZE}"]
    n = SIZE - 1
    for bi in range(SIZE):  # red fastest
        for gi in range(SIZE):
            for ri in range(SIZE):
                lines.append("%.6f %.6f %.6f" % grade(ri / n, gi / n, bi / n))
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
