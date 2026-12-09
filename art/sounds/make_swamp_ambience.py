"""Moonmire swamp ambience: synthesized in code and written as WAVs to assets/sounds/ (no outside files, same output every run).

    python3 -I art/sounds/make_swamp_ambience.py

Mono 16-bit 22050 Hz, like make_sounds.py. Loops are seamless (the tail is crossfaded into the head). Events are in
assets/sounds.events (mixbus ambience, events amb*). Not played yet: the swamp map (docs/VISUAL_OVERHAUL_2026-12-10/02_MAP_SWAMP.md)
starts the bed and the spot loops from view/ when it lands.
"""
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "assets", "sounds")
rng = random.Random(23)


def write(name, samples, peak=0.8):
    m = max(1e-9, max(abs(s) for s in samples))
    scale = peak / m
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * scale)) * 32767)) for s in samples))
    print("wrote", name, f"{len(samples) / RATE:.2f}s")


def lowpass(s, cutoff):
    k = 1.0 - math.exp(-2.0 * math.pi * cutoff / RATE)
    out, y = [], 0.0
    for x in s:
        y += k * (x - y)
        out.append(y)
    return out


def highpass(s, cutoff):
    low = lowpass(s, cutoff)
    return [a - b for a, b in zip(s, low)]


def noise(n):
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def seamless(s, fade):
    """Crossfades the last `fade` seconds into the first ones and drops them: the result loops without a click."""
    f = int(fade * RATE)
    body = s[:-f]
    for i in range(f):
        t = i / f
        body[i] = body[i] * t + s[len(s) - f + i] * (1.0 - t)
    return body


def bed(length=20.0):
    """Low wind over still mud: two noise bands with slow swells."""
    n = int((length + 2.0) * RATE)
    low = lowpass(lowpass(noise(n), 180), 180)
    mid = lowpass(highpass(noise(n), 300), 900)
    out = []
    for i in range(n):
        t = i / RATE
        swell = 0.6 + 0.4 * math.sin(2 * math.pi * t / 7.3) * math.sin(2 * math.pi * t / 11.1)
        out.append(low[i] * 2.2 + mid[i] * 0.35 * swell)
    return seamless(out, 2.0)


def frogs(length=12.0):
    """Scattered croaks: short trains of resonant pulses, two voices (deep and small)."""
    n = int((length + 1.0) * RATE)
    out = [0.0] * n
    for voice, (f0, rate, count, gain) in enumerate([(110.0, 9.0, 9, 1.0), (420.0, 22.0, 14, 0.45)]):
        t = rng.uniform(0.2, 1.0)
        while t < length:
            pulses = rng.randint(2, 4)
            for p in range(pulses):
                start = int((t + p / rate) * RATE)
                dur = int(0.06 * RATE)
                f = f0 * rng.uniform(0.95, 1.05)
                for i in range(dur):
                    if start + i >= n:
                        break
                    e = math.sin(math.pi * i / dur) ** 2
                    out[start + i] += gain * e * math.sin(2 * math.pi * f * i / RATE) * (1 + 0.5 * math.sin(2 * math.pi * f * 2.01 * i / RATE))
            t += length / count * rng.uniform(0.6, 1.4)
    return seamless(lowpass(out, 2500), 1.0)


def insects(length=10.0):
    """Night insects: a high chirp field with amplitude pulses, slowly drifting."""
    n = int((length + 1.0) * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        chirp = 0.5 + 0.5 * math.sin(2 * math.pi * 14.0 * t)
        group = 0.5 + 0.5 * math.sin(2 * math.pi * t / 2.7)
        out.append((math.sin(2 * math.pi * 4300 * t) * 0.6 + math.sin(2 * math.pi * 5150 * t) * 0.4) * chirp ** 3 * group)
    return seamless(out, 1.0)


def creak(seed):
    """Old wood creaking (boat, stilt house): a stick-slip buzz with a falling pitch."""
    r = random.Random(seed)
    dur = r.uniform(0.9, 1.4)
    n = int(dur * RATE)
    out, phase = [], 0.0
    f0, f1 = r.uniform(170, 230), r.uniform(90, 130)
    for i in range(n):
        t = i / n
        f = f0 + (f1 - f0) * t + 15 * math.sin(2 * math.pi * 6 * t)
        phase += f / RATE
        stick = 1.0 if (phase % 1.0) < 0.12 else 0.0
        e = math.sin(math.pi * t) ** 0.7
        out.append((stick - 0.12) * e)
    return lowpass(highpass(out, 120), 1800)


def bell_far():
    """The bell at the end of the old pier, heard from far away: inharmonic partials, long decay, dull."""
    dur = 4.0
    n = int(dur * RATE)
    partials = [(220.0, 1.0, 2.2), (440.0 * 1.19, 0.5, 1.6), (220.0 * 2.76, 0.35, 1.1), (220.0 * 4.07, 0.2, 0.7)]
    out = []
    for i in range(n):
        t = i / RATE
        out.append(sum(g * math.exp(-t / d) * math.sin(2 * math.pi * f * t) for f, g, d in partials))
    return lowpass(out, 1200)


def main():
    write("amb_swamp_bed.wav", bed(), 0.7)
    write("amb_frogs.wav", frogs(), 0.6)
    write("amb_insects.wav", insects(), 0.35)
    write("amb_creak_1.wav", creak(1), 0.6)
    write("amb_creak_2.wav", creak(2), 0.6)
    write("amb_bell_far.wav", bell_far(), 0.5)


if __name__ == "__main__":
    main()
