# The calm music outside chases (assets/sounds.events "music explore"): a slow, eerie D minor loop in two stems.
#   python art/sounds/make_explore_music.py
# pad:   soft detuned drone chords (Dm Bb Gm A), always on
# pulse: a low heartbeat-like thump with a far bell, fading in with "tension" (a tagger getting near), like a terror radius
# The game crossfades to "music chase" (make_sounds.py) when a chase starts and back a while after it ends (GameSession, music state).
# Mono 16-bit 22050 Hz, same output every run.
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "assets", "sounds")
rng = random.Random(23)

bpm = 66  # half the chase tempo: bars line up when switching
beat = 60.0 / bpm
bars = 8
total = int(bars * 4 * beat * RATE)
chords = [(50, 57, 62, 65), (46, 53, 58, 62), (43, 50, 55, 58), (45, 52, 57, 61)]


def midi(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def write(name, samples, peak):
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))
    print("wrote", name, f"{len(samples) / RATE:.2f}s peak {peak:.2f}")


pad = [0.0] * total
pulse = [0.0] * total
bar_len = 4 * beat
for bar in range(bars):
    c = chords[(bar // 2) % 4]
    s0 = int(bar * bar_len * RATE)
    n = int(bar_len * RATE)
    for m in c:
        for detune in (-0.25, 0.25):  # two slightly detuned voices: a slow beating shimmer
            f = midi(m) * 2 ** (detune / 12 / 4)
            ph = rng.random() * 2 * math.pi
            for i in range(n):
                t = i / RATE
                a = min(1.0, t / 0.8) * min(1.0, (bar_len - t) / 0.8)  # swell in and out each bar, overlapping smoothly
                pad[(s0 + i) % total] += math.sin(2 * math.pi * f * t + ph) * 0.05 * (0.6 + 0.4 * a)
    for b in range(4):  # heartbeat: lub-dub on every beat
        for off, amp in ((0.0, 0.8), (0.18, 0.5)):
            p0 = int((bar * bar_len + b * beat + off) * RATE)
            for i in range(int(0.25 * RATE)):
                t = i / RATE
                f = 55 - 20 * min(1.0, t / 0.12)
                pulse[(p0 + i) % total] += math.sin(2 * math.pi * f * t) * math.exp(-t / 0.07) * amp
    if bar % 2 == 1:  # a far, dull bell every two bars
        p0 = int((bar * bar_len + 2 * beat) * RATE)
        for i in range(int(2.5 * RATE)):
            t = i / RATE
            v = sum(math.sin(2 * math.pi * midi(74) * r * t) * w for r, w in ((1.0, 1.0), (2.76, 0.4), (5.4, 0.2)))
            pulse[(p0 + i) % total] += v * math.exp(-t / 0.9) * 0.08

# simple one-pole lowpass on the pad for warmth
y = 0.0
k = 1 - math.exp(-2 * math.pi * 1800 / RATE)
for i in range(total):
    y += (pad[i] - y) * k
    pad[i] = y
both = max(max(abs(a + b) for a, b in zip(pad, pulse)), 1e-9)
scale = 0.7 / both
os.makedirs(OUT, exist_ok=True)
write("music_explore_pad.wav", [v * scale for v in pad], max(abs(v) for v in pad) * scale)
write("music_explore_pulse.wav", [v * scale for v in pulse], max(abs(v) for v in pulse) * scale)
