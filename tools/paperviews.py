#!/usr/bin/env python3
"""The small pictures of the desktop pictures in Appearance ("make paperviews"):
art/themes/papers.jpg, one above the other, and src/ui/paper_names.h, which
says whose they are. Pictures that people add are made small as they are
looked at. Original code.

  tools/paperviews.py art/wallpapers art/themes/papers.jpg src/ui/paper_names.h
"""
import os
import sys

from PIL import Image

W, H = 88, 60
folder, out, names_h = sys.argv[1:]
names = sorted(f for f in os.listdir(folder) if f.endswith(".jpg"))
strip = Image.new("RGB", (W, H * len(names)))
for i, name in enumerate(names):
    im = Image.open(os.path.join(folder, name)).convert("RGB")
    w = min(im.width, im.height * W // H)
    h = w * H // W
    x, y = (im.width - w) // 2, (im.height - h) // 2
    strip.paste(im.crop((x, y, x + w, y + h)).resize((W, H), Image.LANCZOS), (0, i * H))
strip.save(out, quality=94, subsampling=0, optimize=True)
with open(names_h, "w") as f:
    f.write("/* made by tools/paperviews.py */\nstatic const char *const paper_names[] = {\n")
    f.writelines('    "%s",\n' % n for n in names)
    f.write("};\n")
print("%s: %d pictures, %d bytes" % (out, len(names), os.path.getsize(out)))
