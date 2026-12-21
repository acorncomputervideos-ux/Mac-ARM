#!/usr/bin/env python3
"""Test files for src/media/mp3.c (tests/host/test_mp3.c).

    mk_mp3_tests.py OUTDIR

Makes a few seconds of music-like sound (chords, a bass line, drum hits
that force short blocks, noise, a different left and right), encodes it
with LAME through ffmpeg at every sample rate MP3 has, mono and stereo,
joint and not, constant and variable bit rate, and once with shine (a
different encoder: no bit reservoir tricks, MPEG-1 and 2). Each NAME.mp3
gets NAME.pcm, ffmpeg's own decoding of it (16-bit, mono or stereo, encoder
delay and padding removed), and a line in OUTDIR/cases.txt:
NAME RATE CHANNELS.
"""
import math
import os
import random
import struct
import subprocess
import sys

import numpy as np

out = sys.argv[1]
os.makedirs(out, exist_ok=True)


def music(rate, secs, stereo):
    n = int(rate * secs)
    t = np.arange(n) / rate
    rnd = np.random.default_rng(7)
    left = np.zeros(n)
    right = np.zeros(n)
    chords = [(220.0, 277.18, 329.63), (196.0, 246.94, 293.66), (174.61, 220.0, 261.63), (196.0, 246.94, 311.13)]
    beat = 0.5
    for i, ch in enumerate(chords * int(secs / (4 * beat) + 1)):
        a, b = int(i * beat * rate), int((i + 1) * beat * rate)
        if a >= n:
            break
        b = min(b, n)
        tt = t[a:b] - t[a]
        env = np.minimum(1, tt * 40) * np.exp(-tt * 1.5)
        for k, f in enumerate(ch):
            if f >= rate / 2:
                continue
            tone = np.sin(2 * np.pi * f * tt) + 0.3 * np.sin(2 * np.pi * 2 * f * tt + 0.5)
            left[a:b] += 0.12 * env * tone * (1.0 if k != 2 else 0.6)
            right[a:b] += 0.12 * env * tone * (0.6 if k != 0 else 1.0)
        bass = np.sin(2 * np.pi * ch[0] / 2 * tt) * np.exp(-tt * 3)
        left[a:b] += 0.2 * bass
        right[a:b] += 0.2 * bass
        # a drum hit: a click of noise and a falling thump (short blocks)
        hit = (rnd.standard_normal(b - a) * np.exp(-tt * 60) * 0.35 +
               np.sin(2 * np.pi * 60 * tt * np.exp(-tt * 8)) * np.exp(-tt * 20) * 0.4)
        left[a:b] += hit
        right[a:b] += hit * 0.8
    hiss = rnd.standard_normal(n) * 0.01
    left += hiss
    right += np.roll(hiss, 17)
    if not stereo:
        left = (left + right) / 2
        right = left
    pcm = np.clip(np.stack([left, right], 1) * 0.9, -1, 1)
    return (pcm * 32767).astype("<i2")


CASES = [
    # name, rate, channels, ffmpeg encoder options
    ("cbr128_44k_js", 44100, 2, ["-c:a", "libmp3lame", "-b:a", "128k"]),
    ("vbr_48k_js", 48000, 2, ["-c:a", "libmp3lame", "-q:a", "2"]),
    ("cbr320_32k", 32000, 2, ["-c:a", "libmp3lame", "-b:a", "320k"]),
    ("cbr192_44k_lr", 44100, 2, ["-c:a", "libmp3lame", "-b:a", "192k", "-joint_stereo", "0"]),
    ("cbr64_44k_mono", 44100, 1, ["-c:a", "libmp3lame", "-b:a", "64k"]),
    ("lsf96_24k_js", 24000, 2, ["-c:a", "libmp3lame", "-b:a", "96k"]),
    ("lsf64_22k_mono", 22050, 1, ["-c:a", "libmp3lame", "-b:a", "64k"]),
    ("lsf32_16k_js", 16000, 2, ["-c:a", "libmp3lame", "-b:a", "32k"]),
    ("m25_11k_mono", 11025, 1, ["-c:a", "libmp3lame", "-b:a", "24k"]),
    ("m25_12k", 12000, 2, ["-c:a", "libmp3lame", "-b:a", "32k"]),
    ("m25_8k_mono", 8000, 1, ["-c:a", "libmp3lame", "-b:a", "16k"]),
    ("vbr_low_44k", 44100, 2, ["-c:a", "libmp3lame", "-q:a", "8"]),
    ("shine_44k", 44100, 2, ["-c:a", "libshine", "-b:a", "128k"]),
    ("shine_32k_mono", 32000, 1, ["-c:a", "libshine", "-b:a", "40k"]),
]

lines = []
for name, rate, nch, opts in CASES:
    raw = os.path.join(out, name + ".src.raw")
    music(rate, 3.0, nch == 2).tofile(raw)
    mp3 = os.path.join(out, name + ".mp3")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(rate), "-ac", "2", "-i", raw,
                    "-ac", str(nch)] + opts + [mp3], check=True)
    # ffmpeg's own decoding (its float decoder), as 16-bit stereo
    pcm = os.path.join(out, name + ".pcm")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-c:a", "mp3float", "-i", mp3, "-f", "s16le", "-ac", str(nch), pcm],
                   check=True)
    os.remove(raw)
    lines.append("%s %d %d" % (name, rate, nch))

# an ID3v2 tag in front, with a picture-like run of 0xFF bytes in it
data = open(os.path.join(out, "cbr128_44k_js.mp3"), "rb").read()
payload = b"TIT2" + struct.pack(">I", 6) + b"\0\0" + b"\0Song" + b"\0"
junk = b"APIC" + struct.pack(">I", 300) + b"\0\0" + bytes([0xFF, 0xFB, 0x90, 0x44] * 75)
body = payload + junk
size = len(body)
syncsafe = bytes([(size >> 21) & 127, (size >> 14) & 127, (size >> 7) & 127, size & 127])
open(os.path.join(out, "tagged.mp3"), "wb").write(b"ID3\x03\x00\x00" + syncsafe + body + data)
os.link(os.path.join(out, "cbr128_44k_js.pcm"), os.path.join(out, "tagged.pcm"))
lines.append("tagged 44100 2")
open(os.path.join(out, "cases.txt"), "w").write("\n".join(lines) + "\n")
print("mp3 tests:", len(lines), "files in", out)
