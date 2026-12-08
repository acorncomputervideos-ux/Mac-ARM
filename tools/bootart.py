#!/usr/bin/env python3
"""Ninefold's brand artwork, as C data for the kernel.

    bootart.py ART_DIR OUT_DIR       writes OUT_DIR/boot_art.h and OUT_DIR/brand_icons.h

ART_DIR is art/brand (see its README): PNGs supplied by the project's
owner. Needs Pillow (pip install pillow); only to remake the headers, not
to build.

boot_art.h, the start-up screen: the Ninefold OS lockup and the Indigo
Computers wordmark, each trimmed to its visible part, scaled, laid on the
screen's background colour, reduced to at most 256 colours and
run-length coded, so the kernel can draw it before the SD card is read.

brand_icons.h, the Ninefold icon at 16 pixels for the menu bar, as
0xAARRGGBB with its alpha (the bar is grey or, clicked, blue), and at 32
for the About window, laid on white: 0x00RRGGBB, 0xff000000 where clear.

Run-length code, one byte stream per image, rows one after another:
  n < 128     the next n + 1 bytes are palette indices
  n >= 128    the next byte repeats n - 125 times (3..130)
"""
import sys

from PIL import Image

BACKGROUND = (0xED, 0xEA, 0xF2)         # a pale lavender grey; bootscreen.c BOOT_BG
IMAGES = [
    # name, file, width on screen
    ("boot_lockup", "Ninefold_OS_Logo_transparent_1024px.png", 440),
    ("boot_maker", "Indigo_Computers_purple_900x240.png", 170),
]


def prepare(path, width):
    im = Image.open(path).convert("RGBA")
    im = im.crop(im.getchannel("A").getbbox())
    height = round(im.height * width / im.width)
    im = im.resize((width, height), Image.LANCZOS)
    bg = Image.new("RGBA", im.size, BACKGROUND + (255,))
    return Image.alpha_composite(bg, im).convert("RGB")


def rle(data):
    out = bytearray()
    i = 0
    lit = bytearray()

    def flush():
        while lit:
            chunk = lit[:128]
            out.append(len(chunk) - 1)
            out.extend(chunk)
            del lit[:128]

    while i < len(data):
        j = i
        while j < len(data) and data[j] == data[i] and j - i < 130:
            j += 1
        if j - i >= 3:
            flush()
            out.append(j - i + 125)
            out.append(data[i])
            i = j
        else:
            lit.append(data[i])
            i += 1
    flush()
    return bytes(out)


ICONS = [
    # name, file, size, background
    ("brand_icon16", "Ninefold_Icon_transparent_16px.png", 16, None),         # alpha kept
    ("brand_icon32", "Ninefold_Icon_transparent_32px.png", 32, (0xFF, 0xFF, 0xFF)),
]


def icons(art_dir, out_path):
    parts = ["/* The Ninefold icon, made by tools/bootart.py from art/brand (supplied by the\n"
             " * project's owner; see art/brand/README.md). Do not edit. */\n",
             "#pragma once\n#include <stdint.h>\n\n"]
    for name, fname, size, bg in ICONS:
        im = Image.open("%s/%s" % (art_dir, fname)).convert("RGBA")
        if im.size != (size, size):
            im = im.resize((size, size), Image.LANCZOS)
        px = []
        for y in range(size):
            for x in range(size):
                r, g, b, a = im.getpixel((x, y))
                if bg is None:
                    px.append(a << 24 | r << 16 | g << 8 | b)
                elif a < 24:
                    px.append(0xFF000000)
                else:
                    mix = [(c * a + k * (255 - a)) // 255 for c, k in zip((r, g, b), bg)]
                    px.append(mix[0] << 16 | mix[1] << 8 | mix[2])
        parts.append("static const uint32_t %s[%d * %d] = {\n" % (name, size, size))
        for k in range(0, len(px), 8):
            parts.append("    " + ", ".join("0x%08x" % v for v in px[k:k + 8]) + ",\n")
        parts.append("};\n\n")
    with open(out_path, "w") as f:
        f.write("".join(parts))
    print("bootart: %s" % out_path)


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    art_dir, out_dir = argv[1], argv[2]
    icons(art_dir, out_dir + "/brand_icons.h")
    out_path = out_dir + "/boot_art.h"
    parts = ["/* The start-up screen's artwork, made by tools/bootart.py from art/brand\n"
             " * (supplied by the project's owner; see art/brand/README.md). Do not edit. */\n",
             "#pragma once\n#include <stdint.h>\n\n",
             "#define BOOT_ART_BG 0x%02x%02x%02x\n\n" % BACKGROUND,
             "struct boot_image {\n    int w, h;\n    const uint32_t *palette;     /* 0xRRGGBB */\n"
             "    const uint8_t *rle;\n};\n\n"]
    for name, fname, width in IMAGES:
        im = prepare("%s/%s" % (art_dir, fname), width)
        q = im.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        pal = q.getpalette()[:3 * 256]
        idx = q.tobytes()
        ncol = max(idx) + 1
        data = rle(idx)
        parts.append("static const uint32_t %s_palette[%d] = {\n" % (name, ncol))
        for k in range(0, ncol, 8):
            parts.append("    " + ", ".join("0x%06x" % (pal[3 * c] << 16 | pal[3 * c + 1] << 8 | pal[3 * c + 2])
                                              for c in range(k, min(k + 8, ncol))) + ",\n")
        parts.append("};\n\nstatic const uint8_t %s_rle[%d] = {\n" % (name, len(data)))
        for k in range(0, len(data), 20):
            parts.append("    " + ",".join("%d" % b for b in data[k:k + 20]) + ",\n")
        parts.append("};\n\nstatic const struct boot_image %s = { %d, %d, %s_palette, %s_rle };\n\n"
                     % (name, im.width, im.height, name, name))
        print("bootart: %s: %dx%d, %d colours, %d bytes" % (name, im.width, im.height, ncol, len(data)))
    with open(out_path, "w") as f:
        f.write("".join(parts))


if __name__ == "__main__":
    main(sys.argv)
