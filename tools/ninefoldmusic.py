#!/usr/bin/env python3
"""Makes the sample music on Ninefold's card: three short original pieces,
synthesised here from nothing but sine waves, noise and envelopes (no
samples, no recordings), then encoded as MP3 files with ID3 tags by
ffmpeg's LAME encoder.

    python3 tools/ninefoldmusic.py OUTDIR

They are written for Ninefold and are as free as the rest of its code.
"""
import os
import subprocess
import sys

import numpy as np

RATE = 44100
ALBUM = "Ninefold Sampler"
ARTIST = "The Ninefold Band"


def note_hz(n):
    """MIDI note number to Hz."""
    return 440.0 * 2 ** ((n - 69) / 12)


def env(n, attack, release, sustain=1.0):
    """An envelope n samples long: a linear attack, then an exponential
    fall towards `sustain` and a release at the end."""
    t = np.arange(n) / RATE
    e = np.minimum(1.0, t / max(attack, 1e-4))
    e *= sustain + (1 - sustain) * np.exp(-t / max(release, 1e-4))
    tail = min(n, int(0.02 * RATE))
    if tail:
        e[-tail:] *= np.linspace(1, 0, tail)
    return e


def tone(freq, dur, shape="sine", attack=0.005, release=0.3, sustain=0.0, detune=0.0):
    n = int(dur * RATE)
    t = np.arange(n) / RATE
    ph = 2 * np.pi * freq * t
    if shape == "sine":
        w = np.sin(ph)
    elif shape == "bell":                       # two inharmonic partials
        w = np.sin(ph) + 0.5 * np.sin(ph * 2.76) * np.exp(-t * 6) + 0.25 * np.sin(ph * 5.4) * np.exp(-t * 12)
    elif shape == "saw":                        # band-limited: a few harmonics
        w = sum(np.sin(ph * k) / k for k in range(1, 12) if freq * k < RATE / 2.2)
        if detune:
            w += sum(np.sin(ph * (1 + detune) * k) / k for k in range(1, 12) if freq * k < RATE / 2.2)
            w *= 0.5
    elif shape == "square":
        w = sum(np.sin(ph * k) / k for k in range(1, 16, 2) if freq * k < RATE / 2.2)
    elif shape == "organ":
        w = np.sin(ph) + 0.5 * np.sin(2 * ph) + 0.3 * np.sin(3 * ph) + 0.2 * np.sin(4 * ph)
    else:
        raise ValueError(shape)
    return w * env(n, attack, release, sustain)


def kick(dur=0.35):
    n = int(dur * RATE)
    t = np.arange(n) / RATE
    f = 45 + 110 * np.exp(-t * 30)
    return np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t * 9)


def snare(rng, dur=0.22):
    n = int(dur * RATE)
    t = np.arange(n) / RATE
    noise = rng.standard_normal(n)
    noise = np.diff(noise, prepend=0)           # brighter
    return (0.25 * noise * np.exp(-t * 18) + 0.5 * np.sin(2 * np.pi * 190 * t) * np.exp(-t * 25)) * 0.6


def hat(rng, dur=0.06, open_=False):
    n = int((0.25 if open_ else dur) * RATE)
    t = np.arange(n) / RATE
    x = np.diff(np.diff(rng.standard_normal(n), prepend=0), prepend=0)
    return x * np.exp(-t * (10 if open_ else 60)) * 0.03


class Mix:
    def __init__(self, seconds):
        self.buf = np.zeros((int(seconds * RATE) + RATE, 2))

    def add(self, sig, at, gain=1.0, pan=0.0):
        i = int(at * RATE)
        if i >= len(self.buf):
            return
        sig = sig[: len(self.buf) - i]
        l, r = np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)
        self.buf[i:i + len(sig), 0] += sig * gain * l
        self.buf[i:i + len(sig), 1] += sig * gain * r

    def echo(self, delay, feedback, mix):
        d = int(delay * RATE)
        out = self.buf.copy()
        for k in range(1, 5):
            g = mix * feedback ** (k - 1)
            out[d * k:] += self.buf[: len(self.buf) - d * k][:, ::-1] * g   # ping-pong
        self.buf = out

    def master(self, seconds):
        b = self.buf[: int(seconds * RATE)]
        n = int(1.5 * RATE)
        b[-n:] *= np.linspace(1, 0, n)[:, None]
        b /= np.max(np.abs(b)) / 0.89
        return b


def chords(root, kind):
    return [root + i for i in {"maj": (0, 4, 7), "min": (0, 3, 7), "maj7": (0, 4, 7, 11), "min7": (0, 3, 7, 10),
                                "sus": (0, 5, 7), "add9": (0, 4, 7, 14)}[kind]]


def track_platinum(rng):
    """Platinum Morning: an easy-going electric-piano groove, 96 bpm."""
    bpm, bars = 96, 20
    beat = 60 / bpm
    m = Mix(bars * 4 * beat)
    prog = [(62, "maj7"), (59, "min7"), (64, "min7"), (57, "sus")]       # D, Bm, Em, A
    for bar in range(bars):
        t0 = bar * 4 * beat
        root, kind = prog[bar % 4]
        for i, n in enumerate(chords(root, kind)):
            for hit in (0, 1.5, 2.5):
                m.add(tone(note_hz(n), beat * 1.4, "bell", 0.004, 0.5), t0 + hit * beat + i * 0.012, 0.11, -0.3 + i * 0.2)
        bass = root - 24
        for hit, off in ((0, 0), (1.5, 0), (2, 7), (3, 12)):
            m.add(tone(note_hz(bass + off), beat * 0.9, "saw", 0.01, 0.25, 0.25), t0 + hit * beat, 0.25)
        if bar >= 2:
            for b4 in range(4):
                m.add(kick(), t0 + b4 * beat, 0.7 if b4 % 2 == 0 else 0.0)
                if b4 % 2:
                    m.add(snare(rng), t0 + b4 * beat, 0.55, 0.1)
                for h in (0, 0.5):
                    m.add(hat(rng, open_=(b4 == 3 and h)), t0 + (b4 + h) * beat, 1.0, 0.35)
        if 4 <= bar < 16:                       # a melody, two phrases repeated
            phrase = [(0, 74, 1), (1, 76, 0.5), (1.5, 78, 1.5), (3, 76, 1)] if bar % 2 == 0 else \
                     [(0, 81, 1.5), (1.5, 78, 0.5), (2, 76, 1), (3, 73, 1)]
            for at, n, d in phrase:
                m.add(tone(note_hz(n), d * beat * 1.1, "sine", 0.02, 0.6, 0.4), t0 + at * beat, 0.16, 0.15)
    m.echo(beat * 0.75, 0.45, 0.25)
    return m.master(bars * 4 * beat)


def track_chime(rng):
    """Startup Chime Waltz: a slow waltz of bells and an organ, 3/4 at 84 bpm."""
    bpm, bars = 84, 24
    beat = 60 / bpm
    m = Mix(bars * 3 * beat)
    prog = [(60, "maj"), (65, "maj"), (57, "min"), (67, "sus"), (60, "add9"), (62, "min"), (67, "maj"), (60, "maj")]
    melody = [72, 76, 79, 77, 76, 74, 72, 74, 76, 72, 69, 71]
    for bar in range(bars):
        t0 = bar * 3 * beat
        root, kind = prog[bar % 8]
        m.add(tone(note_hz(root - 24), beat * 2.8, "organ", 0.05, 1.5, 0.5), t0, 0.22)
        for b in (1, 2):
            for i, n in enumerate(chords(root, kind)):
                m.add(tone(note_hz(n), beat * 0.9, "organ", 0.02, 0.4, 0.3), t0 + b * beat, 0.07, -0.4 + 0.4 * i)
        if bar >= 4:
            n = melody[(bar - 4) % len(melody)]
            m.add(tone(note_hz(n), beat * 2.5, "bell", 0.003, 1.2), t0, 0.28, 0.2)
            if bar % 2:
                m.add(tone(note_hz(n + 7), beat, "bell", 0.003, 0.8), t0 + 2 * beat, 0.12, -0.3)
        if bar >= 8 and bar < 20:
            m.add(hat(rng, open_=True), t0 + beat, 0.5, 0.4)
            m.add(hat(rng, open_=True), t0 + 2 * beat, 0.4, -0.4)
            m.add(kick(0.5), t0, 0.45)
    m.echo(beat * 0.5, 0.5, 0.3)
    return m.master(bars * 3 * beat)


def track_arcade(rng):
    """Night Drive Arcade: a quick square-wave chase over driving drums, 132 bpm."""
    bpm, bars = 132, 32
    beat = 60 / bpm
    m = Mix(bars * 4 * beat)
    prog = [(57, "min"), (53, "maj"), (60, "maj"), (55, "maj")]        # Am, F, C, G
    arp = [0, 1, 2, 1, 2, 3, 2, 1]
    lead = [81, 79, 76, 79, 81, 84, 83, 79, 77, 76, 72, 74, 76, 79, 76, 74]
    for bar in range(bars):
        t0 = bar * 4 * beat
        root, kind = prog[bar % 4]
        ch = chords(root, kind) + [root + 12]
        for s in range(8):
            n = ch[arp[s]] + 12
            m.add(tone(note_hz(n), beat * 0.45, "square", 0.002, 0.12), t0 + s * beat / 2, 0.06, 0.5 if s % 2 else -0.5)
        for s in range(8):
            m.add(tone(note_hz(root - 24 + (12 if s % 2 else 0)), beat * 0.45, "saw", 0.003, 0.15, 0.3),
                  t0 + s * beat / 2, 0.22)
        if bar >= 4:
            for b4 in range(4):
                m.add(kick(0.3), t0 + b4 * beat, 0.75)
                if b4 % 2:
                    m.add(snare(rng), t0 + b4 * beat, 0.6)
                for h in range(4):
                    m.add(hat(rng), t0 + (b4 + h / 4) * beat, 0.7 if h % 2 == 0 else 0.4, 0.3)
        if 8 <= bar < 28:
            i = (bar - 8) % 4 * 4
            for k in range(4):
                n = lead[i + k]
                m.add(tone(note_hz(n), beat * 0.95, "saw", 0.01, 0.4, 0.5, detune=0.006), t0 + k * beat, 0.13, 0.1)
    m.echo(beat * 0.75, 0.35, 0.2)
    return m.master(bars * 4 * beat)


TRACKS = [
    (1, "Platinum Morning", track_platinum),
    (2, "Startup Chime Waltz", track_chime),
    (3, "Night Drive Arcade", track_arcade),
]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "art/music"
    os.makedirs(out, exist_ok=True)
    for num, title, fn in TRACKS:
        rng = np.random.default_rng(num)
        pcm = (fn(rng) * 32767).astype("<i2")
        path = os.path.join(out, f"{num:02d} {title}.mp3")
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", "2", "-i", "-",
                        "-c:a", "libmp3lame", "-b:a", "128k", "-id3v2_version", "3",
                        "-metadata", f"title={title}", "-metadata", f"artist={ARTIST}",
                        "-metadata", f"album={ALBUM}", "-metadata", f"track={num}/{len(TRACKS)}",
                        "-metadata", "genre=Electronic", "-metadata", "date=2026",
                        "-fflags", "+bitexact", "-flags:a", "+bitexact", path],
                       input=pcm.tobytes(), check=True)
        print(f"{path}: {len(pcm) / RATE:.0f} s, {os.path.getsize(path) // 1024} KB")


if __name__ == "__main__":
    main()
