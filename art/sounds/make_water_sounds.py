# FuseTag water sounds: wading steps (splash_1..3.wav) and the splash of stepping or falling into the water (splash_in.wav), synthesized
# like make_sounds.py (no outside files, same output every run). python3 -I art/sounds/make_water_sounds.py
# Mono 16-bit 22050 Hz. Events: assets/sounds.events `splash`, `splashIn`; reactions: assets/game.feedback `Wade`, `SplashIn`.
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "assets", "sounds")
rng = random.Random(29)


def write(name, samples, peak):
    m = max(1e-9, max(abs(s) for s in samples))
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * peak / m)) * 32767)) for s in samples))
    print("wrote", name, f"{len(samples) / RATE:.2f}s")


def lowpass(s, cutoff):
    k = (1.0 / RATE) / (1.0 / (2 * math.pi * cutoff) + 1.0 / RATE)
    out, y = [], 0.0
    for v in s:
        y += k * (v - y)
        out.append(y)
    return out


def bandpass(s, lo, hi):
    a = lowpass(s, hi)
    return [x - y for x, y in zip(a, lowpass(a, lo))]


def splash(length, lo, hi, attack, decay, bubbles):
    """Filtered noise with a fast rise and a long wash, plus a few rising 'bloop' bubbles (water's tell)."""
    n = int(length * RATE)
    s = bandpass([rng.uniform(-1, 1) for _ in range(n)], lo, hi)
    out = []
    for i, v in enumerate(s):
        t = i / RATE
        out.append(v * min(1.0, t / attack) * math.exp(-t / decay))
    for _ in range(bubbles):
        start = rng.uniform(0.02, length * 0.6)
        f0 = rng.uniform(380, 900)
        dur = rng.uniform(0.03, 0.07)
        p = 0.0
        for i in range(int(dur * RATE)):
            t = i / RATE
            p += 2 * math.pi * f0 * (1 + 2.5 * t / dur) / RATE
            j = int(start * RATE) + i
            if j < n:
                out[j] += math.sin(p) * math.exp(-t / (dur * 0.4)) * 0.35
    return out


for k in range(3):
    write(f"splash_{k + 1}.wav", splash(0.28, 300 + k * 60, 2600 + k * 400, 0.004, 0.07, 2), 0.45)
write("splash_in.wav", splash(0.7, 180, 3200, 0.003, 0.18, 6), 0.75)
