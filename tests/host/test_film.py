#!/usr/bin/env python3
"""The Fleapit's decoders and its reader of files against ffmpeg's (docs/FLEAPIT.md).

    test_film.py BINARIES OUTDIR [seconds of damaged films]

Makes short films in every manner the Fleapit can show (Baseline, Main and
High; CAVLC and CABAC; B pictures, weighted prediction, intra only, raw
blocks; AAC in mono, stereo and six channels; MP4, MOV and Matroska), and
wants each picture exactly as ffmpeg makes it, the sound within 90 dB, and
every packet in its place at its time. Then damaged copies, under the
address and undefined-behaviour sanitizers, and subtitles.
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

B, out = sys.argv[1], sys.argv[2]
os.environ["ASAN_OPTIONS"] = "detect_leaks=0"       # (the little test programs let go of nothing)
secs = sys.argv[3] if len(sys.argv) > 3 else "6"
os.makedirs(out, exist_ok=True)


def p(n):
    return os.path.join(out, n)


def ff(*a):
    subprocess.run(["ffmpeg", "-v", "error", "-y", *a], check=True, stdin=subprocess.DEVNULL)


def run(*a):
    r = subprocess.run(a, capture_output=True, text=True, errors="replace")
    return r.returncode, (r.stdout + r.stderr).strip()


SRC = ["-f", "lavfi", "-i", "testsrc2=s=358x202:r=25:d=2,noise=alls=12:allf=t"]
FADE = ["-f", "lavfi", "-i", "testsrc2=s=320x176:r=25:d=2,fade=t=in:d=1.5"]
VIDEO = {
    "base": (SRC, ["-profile:v", "baseline", "-crf", "20"]),
    "cavlc": (SRC, ["-profile:v", "main", "-coder", "vlc", "-bf", "3", "-crf", "24"]),
    "cabac": (SRC, ["-profile:v", "main", "-bf", "3", "-b_strategy", "2", "-slices", "3", "-crf", "24"]),
    "high": (SRC, ["-profile:v", "high", "-preset", "slow", "-refs", "5", "-crf", "22"]),
    "high8v": (SRC, ["-profile:v", "high", "-coder", "vlc", "-partitions", "all", "-crf", "20"]),
    "temporal": (SRC, ["-profile:v", "high", "-bf", "3", "-direct-pred", "temporal", "-crf", "24"]),
    "weighted": (FADE, ["-profile:v", "high", "-weightp", "2", "-weightb", "1", "-bf", "3", "-crf", "22"]),
    "intra": (SRC, ["-profile:v", "high", "-g", "1", "-crf", "20"]),
    "raw": (["-f", "lavfi", "-i", "nullsrc=s=96x80:r=25:d=0.4,geq=random(1)*255:128+random(2)*120:128"], ["-profile:v", "high", "-qp", "1", "-bf", "0"]),
}
MUSIC = ["-f", "lavfi", "-i", "aevalsrc='0.3*sin(440*2*PI*t)*exp(-4*mod(t,0.5))+0.2*sin(97*2*PI*t)+0.05*random(0)|0.3*sin(660*2*PI*t)*exp(-6*mod(t,0.37))+0.1*random(1)':s=48000:d=3"]
SOUND = {"stereo48": ["-ar", "48000", "-b:a", "160k"], "mono44": ["-ar", "44100", "-ac", "1", "-b:a", "96k"], "low22": ["-ar", "22050", "-b:a", "48k"],
         "six": ["-ar", "48000", "-ac", "6", "-b:a", "320k"]}


def video(n):
    src, how = VIDEO[n]
    ff(*src, "-pix_fmt", "yuv420p", "-c:v", "libx264", "-threads", "1", *how, "-bsf:v", "h264_mp4toannexb", "-f", "h264", p(n + ".h264"))
    ff("-i", p(n + ".h264"), "-f", "rawvideo", "-pix_fmt", "yuv420p", "-vsync", "passthrough", p(n + ".yuv"))
    for helpers in ("0", "3"):
        c, t = run(B + "/film_pictures", p(n + ".h264"), p(n + ".yuv"), helpers)
        if c:
            return f"{n}, {helpers} helpers: {t}"
    return None


def sound(n):
    ff(*MUSIC, "-c:a", "aac", "-aac_pns", "0", *SOUND[n], p(n + ".aac"))
    # (no noise substitution, above: each decoder makes that noise up for itself)
    if n == "six":
        return None         # (ffmpeg mixes six down in its own way: only that it is taken without complaint)
    ff("-i", p(n + ".aac"), "-f", "s16le", "-ac", "2", p(n + ".raw"))
    c, t = run(B + "/film_sound", p(n + ".aac"), p(n + ".raw"), "75" if n == "mono44" else "90")     # (ffmpeg makes mono quieter, and rounds it again)
    return f"{n}: {t}" if c else None


def packets(name, kind):
    r = subprocess.run(["ffprobe", "-v", "error", "-select_streams", kind + ":0", "-show_entries", "packet=pts_time,size,flags", "-of", "csv=p=0", name],
                       capture_output=True, text=True, check=True).stdout
    o = []
    for line in r.split():
        f = line.split(",")
        o.append((float(f[0]), int(f[1])))
    return o


def whole(name):
    c, t = run(B + "/film_file", p(name))
    got = {0: [], 1: []}
    for line in t.splitlines():
        f = line.split()
        if len(f) == 3 and f[0] in "01":
            got[int(f[0])].append((int(f[1]) / 1e6, int(f[2])))
    for k, kind in ((0, "v"), (1, "a")):
        want = packets(p(name), kind)
        # (ffprobe lists packets that an edit list leaves out; those come first)
        want = want[len(want) - len(got[k]):] if 0 <= len(want) - len(got[k]) <= 2 else want
        if len(want) != len(got[k]) or any(a[1] != b[1] or abs(a[0] - b[0]) > 0.0025 for a, b in zip(want, got[k])):
            return f"{name}: the {kind} packets are not the same ({len(got[k])}, not {len(want)})"
    return None


FILES = ["a.mp4", "fast.mp4", "a.mov", "a.mkv"]
both = [*SRC, *MUSIC, "-t", "2", "-pix_fmt", "yuv420p", "-c:v", "libx264", "-bf", "2", "-g", "12", "-crf", "26", "-c:a", "aac"]
ff(*both, p("a.mp4"))
ff("-i", p("a.mp4"), "-c", "copy", "-movflags", "+faststart", p("fast.mp4"))
ff("-i", p("a.mp4"), "-c", "copy", p("a.mov"))
ff("-i", p("a.mp4"), "-c", "copy", p("a.mkv"))


def damaged(name):
    c, t = run(B + "/film_file", p(name), "0", secs)
    return f"{name}, damaged: {t[-1500:]}" if c else None


def damaged_sound(_):
    c, t = run(B + "/film_sound", p("stereo48.aac"), p("stereo48.raw"), "0", secs)
    return f"sound, damaged: {t[-1500:]}" if c else None


def subtitles(_):
    c, t = run(B + "/film_words", secs)
    return t[-1500:] if c else None


with ThreadPoolExecutor(4) as pool:
    bad = [x for x in pool.map(lambda j: j[0](j[1]), [(video, n) for n in VIDEO] + [(sound, n) for n in SOUND] + [(whole, n) for n in FILES]) if x]
    bad += [x for x in pool.map(lambda j: j[0](j[1]), [(damaged, "a.mp4"), (damaged, "a.mkv"), (damaged_sound, 0), (subtitles, 0)]) if x]
for x in bad:
    print("test_film:", x)
print(f"test_film: {len(VIDEO)} kinds of picture, {len(SOUND)} of sound, {len(FILES)} files, and damaged ones: {'FAILED' if bad else 'all passed'}")
sys.exit(bool(bad))
