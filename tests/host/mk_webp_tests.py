#!/usr/bin/env python3
"""WebP files of every kind and what Pillow (libwebp) makes of them (original)."""
import os
import random
import sys
from PIL import Image, ImageDraw, ImageFilter

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
random.seed(4)
n = 0


def art(w, h, clear=False, seed=0, smooth=True):
    r = random.Random(seed)
    im = Image.new("RGBA", (w, h), (r.randrange(256), r.randrange(256), r.randrange(256), 0 if clear else 255))
    d = ImageDraw.Draw(im)
    for _ in range(12):
        x, y = r.randrange(w), r.randrange(h)
        c = tuple(r.randrange(256) for _ in range(3)) + (r.choice([255, 255, 128, 40]) if clear else 255,)
        (d.ellipse if r.random() < .5 else d.rectangle)([x, y, x + r.randrange(1, w + 1), y + r.randrange(1, h + 1)], fill=c)
    d.text((2, 2), "Ninefold", fill=(0, 0, 0, 255))
    if smooth:
        im = im.filter(ImageFilter.GaussianBlur(1))
    return im if clear else im.convert("RGB")


def put(frames, **how):
    global n
    p = "%s/%d.webp" % (out, n)
    frames[0].save(p, "WEBP", **(dict(save_all=True, append_images=frames[1:], **how) if len(frames) > 1 else how))
    im = Image.open(p)
    with open("%s/%d.raw" % (out, n), "wb") as f:
        for i in range(getattr(im, "n_frames", 1)):
            im.seek(i)
            f.write(im.convert("RGBA").tobytes())
    with open("%s/%d.how" % (out, n), "w") as f:
        f.write("1" if how.get("lossless") or how.get("minimize_size") else "0")
    n += 1


for i, (w, h) in enumerate([(1, 1), (16, 16), (17, 33), (100, 75), (320, 200), (333, 127), (2, 50), (640, 480)]):
    for q in (0, 30, 75, 100):
        put([art(w, h, seed=i)], quality=q, method=(i + q) % 7)
    put([art(w, h, True, seed=i)], quality=60, alpha_quality=[100, 50, 0][i % 3], method=4)
    for m in (0, 3, 6):
        put([art(w, h, i % 2 == 0, seed=i, smooth=m != 3)], lossless=True, quality=[0, 50, 100][m // 3], method=m, exact=True)
for colours in (1, 2, 4, 9, 16, 40, 256):        # few colours: an index, several to a pixel
    im = art(151, 90, seed=colours).quantize(colours).convert("RGB")
    put([im], lossless=True, quality=80, method=5)
noise = Image.frombytes("RGB", (80, 60), bytes(random.randrange(256) for _ in range(80 * 60 * 3)))
put([noise], lossless=True, quality=100, method=6)
put([noise], quality=90)
put([art(200, 120, k % 2 == 0, seed=k) .convert("RGBA") for k in range(6)], lossless=True, duration=70)
base = art(160, 100, seed=3).convert("RGBA")
moving = []
for k in range(8):
    f = base.copy()
    ImageDraw.Draw(f).ellipse([k * 15, 20, k * 15 + 40, 60], fill=(255, 40 * k % 256, 0, 200))
    moving.append(f)
put(moving, quality=80, duration=[50, 100, 20, 500, 50, 50, 50, 50])
put(moving, lossless=True, minimize_size=True, duration=40)
print(n, "files")
