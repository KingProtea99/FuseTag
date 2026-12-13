# FuseTag chase music rendered from a General MIDI SoundFont (replaces the synthesized square/triangle stems of make_sounds.py).
#   python art/sounds/make_music_sf.py
# Needs: fluidsynth, python-mido, soundfont-fluid (/usr/share/soundfonts/FluidR3_GM.sf2).
# Writes assets/sounds/music_{bass,drums,lead}.wav: mono 16-bit 44100 Hz, identical length, seamless loop (reverb tail folded onto the start).
# 132 bpm, 8 bars, D minor (Dm Bb C A) like before, so sounds.events (bpm 132, stems) stays as is. Same output every run (fixed seed).
import array
import os
import random
import shutil
import subprocess
import sys
import tempfile
import wave

import mido

RATE = 44100
BPM = 132
BARS = 8
TPB = 480
SF2 = next((p for p in ("/usr/share/soundfonts/FluidR3_GM.sf2", "/usr/share/soundfonts/default.sf2") if os.path.exists(p)), None)
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "assets", "sounds")
rng = random.Random(31)
CHORDS = [(62, 65, 69), (58, 62, 65), (60, 64, 67), (57, 61, 64)]  # Dm Bb C A (root, third, fifth), midi numbers
Q = TPB  # ticks per beat


def vel(base, spread=10):
    return max(1, min(127, base + rng.randint(-spread, spread)))


def track_events(notes, channel, program):
    """notes: (start_tick, length_tick, pitch, velocity)."""
    ev = [(0, mido.Message("program_change", channel=channel, program=program, time=0))]
    for s, l, p, v in notes:
        ev.append((s, mido.Message("note_on", channel=channel, note=p, velocity=v)))
        ev.append((s + l, mido.Message("note_off", channel=channel, note=p, velocity=0)))
    ev.sort(key=lambda e: (e[0], e[1].type == "note_on"))
    tr, last = mido.MidiTrack(), 0
    tr.append(mido.MetaMessage("set_tempo", tempo=mido.bpm2tempo(BPM), time=0))
    for t, m in ev:
        tr.append(m.copy(time=t - last))
        last = t
    return tr


def bass_notes():
    notes = []
    for bar in range(BARS):
        c = CHORDS[(bar // 2) % 4]
        t0 = bar * 4 * Q
        root = c[0] - 24
        for e in range(8):  # driving eighths; every 4th bar breaks the octave pattern to a root-fifth walk
            p = root + (12 if e % 2 and bar % 4 != 3 else 0)
            if bar % 4 == 3 and e in (3, 7):
                p = root + 7
            notes.append((t0 + e * Q // 2, Q // 2 - 40, p, vel(96, 8) if e % 2 == 0 else vel(78, 8)))
    return notes


def drum_notes():
    notes = []
    for bar in range(BARS):
        t0 = bar * 4 * Q
        for b in range(4):
            notes.append((t0 + b * Q, 90, 36, vel(112, 6)))  # kick on every beat
            if b % 2:
                notes.append((t0 + b * Q, 100, 38, vel(104, 6)))  # snare on 2 and 4
        for e in range(8):
            off = e % 2 == 1
            notes.append((t0 + e * Q // 2, 60, 46 if (off and bar % 2) else 42, vel(70 if off else 84, 8)))  # hats, open hat on some offbeats
        if bar % 2 == 1:
            notes.append((t0 + 3 * Q + Q // 2, 60, 38, vel(60, 6)))  # ghost snare
        if bar == BARS - 1:  # fill into the loop point
            for k in range(4):
                notes.append((t0 + 3 * Q + k * Q // 4, 70, (45, 47, 48, 50)[k], vel(100, 6)))
    return notes


def lead_notes():
    notes = []
    for bar in range(BARS):
        c = CHORDS[(bar // 2) % 4]
        t0 = bar * 4 * Q
        a = [c[2] + 12, c[1] + 12, c[2] + 12, c[0] + 24, c[2] + 12, c[1] + 12, c[0] + 12, c[1] + 12]
        b = [c[0] + 24, c[2] + 12, c[1] + 12, c[2] + 12, c[0] + 24, c[2] + 24, c[0] + 24, c[2] + 12]  # answer phrase for odd bars
        mel = a if bar % 2 == 0 else b
        for e, m in enumerate(mel):
            if (bar + e) % 3 == 2:
                continue  # rests keep the sneaky staccato feel
            notes.append((t0 + e * Q // 2, Q // 2 - 60, m, vel(88, 14)))
    return notes


def render(name, notes, channel, program, tmp):
    mid = mido.MidiFile(type=1, ticks_per_beat=TPB)
    mid.tracks.append(track_events(notes, channel, program))
    mpath, wpath = os.path.join(tmp, name + ".mid"), os.path.join(tmp, name + ".wav")
    mid.save(mpath)
    subprocess.run(["fluidsynth", "-ni", "-g", "1.0", "-r", str(RATE), "-F", wpath, SF2, mpath], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    with wave.open(wpath) as w:
        ch, raw = w.getnchannels(), w.readframes(w.getnframes())
    s = array.array("h")
    s.frombytes(raw)
    mono = [(s[i] + s[i + 1]) / 2 / 32768 for i in range(0, len(s), 2)] if ch == 2 else [v / 32768 for v in s]
    return mono


def loopify(samples, total):
    """Cut to exactly one loop; the reverb tail beyond it is added onto the start so the loop point is seamless."""
    body = samples[:total] + [0.0] * max(0, total - len(samples))
    for i, v in enumerate(samples[total:total * 2]):
        body[i % total] += v
    return body


def main():
    if not SF2 or not shutil.which("fluidsynth"):
        sys.exit("need fluidsynth and a GM soundfont (sudo pacman -S fluidsynth soundfont-fluid)")
    total = int(BARS * 4 * 60.0 / BPM * RATE)
    stems = {}
    with tempfile.TemporaryDirectory() as tmp:
        # Programs (0-based GM): 33 fingered bass, 45 pizzicato strings; drums use channel 9 (GM kit, program 0).
        stems["bass"] = loopify(render("bass", bass_notes(), 0, 33, tmp), total)
        stems["drums"] = loopify(render("drums", drum_notes(), 9, 0, tmp), total)
        stems["lead"] = loopify(render("lead", lead_notes(), 1, 45, tmp), total)
    mixed_peak = max(abs(a + b + c) for a, b, c in zip(*stems.values()))
    scale = 0.8 / max(mixed_peak, 1e-9)
    os.makedirs(OUT, exist_ok=True)
    for name, buf in stems.items():
        with wave.open(os.path.join(OUT, f"music_{name}.wav"), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(array.array("h", (int(max(-1.0, min(1.0, v * scale)) * 32767) for v in buf)).tobytes())
        print("wrote", f"music_{name}.wav", f"{len(buf) / RATE:.2f}s")


main()
