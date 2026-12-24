#!/usr/bin/env python3
"""The small pictures of the themes in Appearance (art/themes/views.jpg).

  tools/themeviews.py VIEWER ROM.rsrc System.rsrc art/wallpapers OUT.jpg

VIEWER is tests/host/theme_views.c, compiled ("make themeviews" does all of
it): it draws a window in every theme with the system's own Window, Menu
and Control Managers. Here each is made a third of the size, and they are
put one above the other, in the order of the themes. Original code.
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

W, H = 88, 60
BIG = 3

viewer, rom, system, pictures, out = sys.argv[1:]
with tempfile.TemporaryDirectory() as t:
    for name in os.listdir(pictures):
        if name.endswith(".jpg"):
            im = Image.open(os.path.join(pictures, name)).convert("RGB")
            w = min(im.width, im.height * W // H)
            h = w * H // W
            x, y = (im.width - w) // 2, (im.height - h) // 2
            im.crop((x, y, x + w, y + h)).resize((W * BIG, H * BIG), Image.LANCZOS).save(os.path.join(t, name[:-4] + ".ppm"))
    views = os.path.join(t, "views")
    os.mkdir(views)
    subprocess.run([viewer, rom, system, t, views, str(W * BIG), str(H * BIG)], check=True)
    files = sorted(os.listdir(views))
    strip = Image.new("RGB", (W, H * len(files)))
    for i, f in enumerate(files):
        strip.paste(Image.open(os.path.join(views, f)).resize((W, H), Image.LANCZOS), (0, i * H))
    os.makedirs(os.path.dirname(out), exist_ok=True)
    strip.save(out, quality=94, subsampling=0, optimize=True)
    print("%s: %d themes, %d bytes" % (out, len(files), os.path.getsize(out)))
