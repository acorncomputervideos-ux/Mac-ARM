"""What the terraces sing in Route One (original, or so old that it is
everybody's): arithmetic for the singing and the clapping, and a few shouted
lines made with a speech model and multiplied by a few hundred. What was made
is in songs/, and that goes into the game:

    songs.py OUT FANS [NAME...]                 make them again
"""
import math
import os
import sys

import numpy as np

RATE, TAU = 32000, 2 * math.pi
AH, OH, EH = ((700, 150, 1), (1120, 200, .7), (2600, 380, .25)), ((470, 120, 1), (860, 150, .7), (2450, 320, .14)), ((560, 140, 1), (1750, 260, .6), (2500, 350, .3))
SCALE = dict(zip("CDEFGAB", (0, 2, 4, 5, 7, 9, 11)))
NAMES = ("saints", "syne", "ohs", "claps", "stripes", "pies", "ref")


def ring(a, secs=.9, wet=.5, seed=1):
    """a stand with a tin roof"""
    rng, n = np.random.RandomState(seed), int(secs * RATE)
    h = rng.normal(size=n) * np.exp(-np.arange(n) / RATE * 6.9 / secs)
    f = np.fft.rfft(h)
    hz = np.fft.rfftfreq(n, 1 / RATE)
    h = np.fft.irfft(f * (hz > 130) / (1 + (hz / 2600) ** 2), n)
    h /= math.sqrt((h ** 2).sum())
    m = len(a) + n
    w = np.fft.irfft(np.fft.rfft(a, m) * np.fft.rfft(h, m), m)
    out = np.zeros(m)
    out[:len(a)] = a * (1 - wet)
    return out + w * wet


def choir(tune, bpm, key, vowels=(OH,), n=64, seed=1, tail=.5):
    """tune: "G4:1.5 A4:.5 -:1 ..."; everybody has a go at it, a little early or late and a little off it"""
    rng, at, notes = np.random.RandomState(seed), 0., []
    for w in tune.split():
        p, d = w.split(":")
        d = float(d) * 60 / bpm
        if p != "-":
            notes.append((at, d, 12 * int(p[-1]) + 12 + SCALE[p[0]] + p.count("#") + key))
        at += d
    m = int((at + tail) * RATE)
    t, out = np.arange(m) / RATE, np.zeros(m)
    for i in range(n):
        off, late, drift = rng.normal(0, .28), rng.normal(.03, .045), rng.uniform(.1, .5)
        octave = -12 if rng.rand() < .8 else 0
        pitch, loud = np.zeros(m), np.zeros(m)
        last = None
        for s, d, k in notes:
            a, b = int(max(0, s + late + rng.normal(0, .018)) * RATE), int(min(at + tail, s + late + d) * RATE)
            if b <= a:
                continue
            u = np.arange(b - a) / RATE
            target = k + octave + off + rng.normal(0, .12)
            pitch[a:b] = target - (min(3.5, max(-3.5, target - last)) if last is not None else 2) * np.exp(-u / rng.uniform(.025, .07)) - .25 * u / max(d, .1)
            loud[a:b] = np.clip(u / rng.uniform(.03, .08), 0, 1) * np.clip((b - a) / RATE - u, 0, rng.uniform(.05, .12)) / .12 * (1.15 - .35 * u / d)
            last = target
            pitch[b:] = target
        pitch[pitch == 0] = pitch[pitch > 0][0]
        hz = 440 * 2 ** ((pitch - 69 + .18 * np.sin(TAU * rng.uniform(4.5, 6) * t + rng.uniform(0, TAU)) + drift * np.sin(TAU * rng.uniform(.2, .6) * t)) / 12)
        ph = TAU * np.cumsum(hz) / RATE
        f = float(np.median(hz))
        v = np.zeros(m)
        size = rng.uniform(.92, 1.12)
        for h in range(1, 26):
            if f * h > 4500:
                break
            g = sum(a * math.exp(-((f * h - c * size) / (w * 1.2)) ** 2) for c, w, a in vowels[i % len(vowels)]) + .12 / h
            v += g * np.sin(h * ph + rng.uniform(0, TAU))
        breath = np.convolve(rng.normal(size=m), np.ones(6) / 6, "same")
        out += (v + .25 * breath) * loud * rng.uniform(.35, 1)
    return out


def hands(beats, bpm, secs, people=120, seed=2, soft=.022):
    """beats: when; everybody claps, some of them on it"""
    rng, out = np.random.RandomState(seed), np.zeros(int(secs * RATE))
    for b in beats:
        for _ in range(people):
            a = int(max(0, b * 60 / bpm + rng.normal(.01, soft)) * RATE)
            n, f = int(.035 * RATE), rng.uniform(900, 2300)
            u = np.arange(n) / RATE
            x = rng.normal(size=n) * np.exp(-u / rng.uniform(.002, .006)) * (.5 + np.cos(TAU * f * u)) * rng.uniform(.2, 1)
            if a + n < len(out):
                out[a:a + n] += x
    return out


def shout(fans, which, beats, bpm, secs, seed=3, copies=14):
    """fans: the recordings; which: the pieces of them that say it"""
    import soundfile as sf
    from scipy.signal import resample
    rng, bits = np.random.RandomState(seed), []
    for name, b, e in which:
        a, r = sf.read(os.path.join(fans, name + ".wav"))
        a = a[int(max(0, b - .02) * r):int((e + .08) * r)]
        bits.append((a / np.sqrt((a ** 2).mean()), r))
    out = np.zeros(int(secs * RATE))
    for at in beats:
        for c in range(copies * len(bits) // 3):
            a, r = bits[(c + int(at * 7)) % len(bits)]
            stretch = rng.uniform(.98, 1.09)    # no two of them the same size
            x = resample(a, int(len(a) * RATE / r * stretch))
            i = int(max(0, at * 60 / bpm + rng.normal(.0, .016)) * RATE)
            k = min(len(x), len(out) - i)
            out[i:i + k] += x[:k] * rng.uniform(.2, 1) ** 2
    return out


def unit(a):
    return a / np.sqrt((a ** 2).mean() + 1e-12)


def even(a):                                    # thirty thousand people are their own compressor
    a = a / np.abs(a).max()
    return np.tanh(2.2 * a) / math.tanh(2.2)


DUN = (("fan1", .17, 1.39), ("fan1", 1.64, 2.84), ("fan1", 3.10, 4.17), ("fan2", .07, .95), ("fan2", 1.19, 2.14), ("fan2", 2.42, 3.42), ("fan3", .03, .84), ("fan3", 1.05, 1.95), ("fan3", 2.17, 3.07))
PIE = (("fan1", 4.39, 5.61), ("fan1", 5.84, 7.05), ("fan2", 3.72, 4.76), ("fan2", 4.98, 5.98), ("fan2", 6.19, 7.10), ("fan3", 3.27, 4.23), ("fan3", 4.49, 5.56), ("fan3", 5.82, 7.02))
REF = (("fan1", 8.81, 9.97), ("fan1", 10.36, 11.58), ("fan2", 7.39, 8.52), ("fan2", 8.85, 10.03), ("fan3", 7.26, 8.47), ("fan0", 6.52, 7.6))


def saints(_):                                  # (traditional, older than any of the grounds)
    a = choir("C4:1 E4:1 F4:1 G4:5 C4:1 E4:1 F4:1 G4:5 C4:1 E4:1 F4:1 G4:2 E4:2 C4:2 E4:2 D4:5 E4:1 E4:1 D4:1 C4:3 C4:1 E4:2 G4:2 G4:1 F4:4 E4:1 F4:1 G4:2 E4:2 C4:2 D4:2 C4:4", 176, 0, (OH, AH, OH))
    return unit(a) + .5 * unit(hands([3 + 2 * i for i in range(33)], 176, len(a) / RATE))


def syne(_):                                    # (traditional: the chorus)
    return unit(choir("C4:1 F4:1.5 F4:.5 F4:1 A4:1 G4:1.5 F4:.5 G4:1 A4:1 F4:1.5 F4:.5 A4:1 C5:1 D5:3 D5:1 C5:1.5 A4:.5 A4:1 F4:1 G4:1.5 F4:.5 G4:1 A4:1 F4:1.5 D4:.5 D4:1 C4:1 F4:3", 104, -2, (OH, AH), seed=7))


def ohs(_):                                     # (original)
    t = "E4:.5 G4:.5 A4:2 G4:1 E4:1 -:.5 E4:.5 G4:.5 A4:.5 B4:1 A4:1 G4:1 -:.5 E4:.5 G4:.5 A4:2 G4:1 E4:1 D4:1 E4:1 D4:1 C4:2 -:1"
    a = choir(t + " " + t, 132, 1, (OH, OH, AH), seed=5)
    return unit(a) + .55 * unit(hands([1 + i for i in range(0, 37)], 132, len(a) / RATE, seed=8))


def claps(_):
    one = (0, 1, 2, 2.5, 3, 4, 4.5, 5, 5.5)
    secs = 24 * 60 / 138 + .6
    a = hands([b + 8 * k for k in range(3) for b in one], 138, secs, 170, 6, .016)
    b = choir(" ".join(["-:6.5 A4:1.5"] * 3), 138, 0, (EH, AH), 50, 9, .6)
    b = np.pad(b, (0, max(0, len(a) - len(b))))[:len(a)]
    return unit(a) + .9 * unit(b)


def stripes(fans):
    secs = 24 * 60 / 126 + .6
    a = shout(fans, DUN, [6 * k for k in range(4)], 126, secs)
    return unit(a) + .8 * unit(hands([6 * k + b for k in range(4) for b in (3, 4, 4.5, 5)], 126, secs, 150, 11, .016))


def pies(fans):
    secs = 16 * 60 / 126 + .6
    a = shout(fans, PIE, [4 * k for k in range(4)], 126, secs, 4)
    return unit(a) + .7 * unit(hands([4 * k + b for k in range(4) for b in (2.5, 3, 3.5)], 126, secs, 150, 12, .016))


def ref(fans):
    return unit(shout(fans, REF, (0, 4, 8), 132, 12 * 60 / 132 + .5, 5))


if __name__ == "__main__":
    import soundfile
    out, fans = sys.argv[1:3]
    for name in sys.argv[3:] or NAMES:
        a = even(ring(globals()[name](fans), .9, .3 if name in ("stripes", "pies", "ref") else .5))
        a = a[:len(a) - int(.3 * RATE)]
        fade = np.minimum(1, np.minimum(np.arange(len(a)) / (.02 * RATE), (len(a) - np.arange(len(a))) / (.35 * RATE)))
        a = a * fade * 10 ** (-17 / 20) / np.sqrt((a ** 2).mean())
        soundfile.write(os.path.join(out, name + ".wav"), np.clip(a, -.97, .97), RATE, subtype="PCM_16")
        print(name, "%.1fs peak %.2f" % (len(a) / RATE, np.abs(a).max()), flush=True)
