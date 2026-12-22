#!/usr/bin/env python3
"""GIF files for test_gif.c, and what Pillow makes of their frames."""
import os
import random
import sys
from PIL import Image, ImageDraw, ImageSequence

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
random.seed(5)


def noise(w, h, n):
    im = Image.new("P", (w, h))
    im.putpalette([random.randrange(256) for _ in range(3 * n)])
    im.putdata([random.randrange(n) for _ in range(w * h)])
    return im


def ball(w, h, k, mode="RGB"):
    im = Image.new(mode, (w, h), (240, 230, 200) if mode == "RGB" else (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse((k * 9, 10 + k * 4, k * 9 + 24, 34 + k * 4), fill=(200, 40 + k * 20, 60) + ((255,) if mode == "RGBA" else ()))
    return im


files = []
for w, h, n, kw in ((40, 30, 2, {}), (61, 47, 16, {"interlace": 0}), (130, 90, 256, {"interlace": 1}), (300, 200, 250, {}), (1, 1, 2, {}), (7, 5, 4, {"interlace": 1})):
    noise(w, h, n).save("%s/%d.gif" % (out, len(files)), **kw)
    files.append(1)
Image.radial_gradient("L").save("%s/%d.gif" % (out, len(files)))
files.append(1)
for mode, disp in (("RGB", 0), ("RGB", 1), ("RGBA", 2), ("RGBA", 1), ("RGBA", 3)):
    fr = [ball(100, 80, k, mode) for k in range(8)]
    fr[0].save("%s/%d.gif" % (out, len(files)), save_all=True, append_images=fr[1:], duration=[40 + 10 * k for k in range(8)], loop=0, disposal=disp)
    files.append(1)
for i in range(len(files)):
    im = Image.open("%s/%d.gif" % (out, i))
    with open("%s/%d.raw" % (out, i), "wb") as f:
        for fr in ImageSequence.Iterator(im):
            a = fr.convert("RGBA")
            f.write(Image.alpha_composite(Image.new("RGBA", a.size, "white"), a).convert("RGB").tobytes())
