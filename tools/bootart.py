#!/usr/bin/env python3
"""Ninefold's brand artwork, as C data for the kernel.

    bootart.py ART_DIR OUT_DIR       writes OUT_DIR/boot_art.h, brand_icons.h and brand48.h

ART_DIR is art/brand (see its README): PNGs supplied by the project's
owner. Needs Pillow (pip install pillow); only to remake the headers, not
to build.

boot_art.h, the start-up screen: the Ninefold OS lockup and the Indigo
Computers wordmark, each trimmed to its visible part, scaled, reduced to
at most 256 colours with their transparency (0xAARRGGBB, so they lie on
the screen's gradient) and run-length coded, so the kernel can draw them
before the SD card is read. Then the icons of the start-up row (what is
starting: processors, sound, USB, storage, network), drawn by
tools/icons.py, as 32x32 0xAARRGGBB.

brand_icons.h, the Ninefold icon at 16 pixels for the menu bar, as
0xAARRGGBB with its alpha (the bar is grey or, clicked, blue), and at 32
for the About window, laid on white: 0x00RRGGBB, 0xff000000 where clear.

Run-length code, one byte stream per image, rows one after another:
  n < 128     the next n + 1 bytes are palette indices
  n >= 128    the next byte repeats n - 125 times (3..130)
"""
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icons as icon_art  # noqa: E402

BACKGROUND = (0xED, 0xEA, 0xF2)         # a pale lavender grey; the edge of bootscreen.c's gradient
IMAGES = [
    # name, file, width on screen
    ("boot_lockup", "Ninefold_OS_Logo_transparent_1024px.png", 440),
    ("boot_maker", "Indigo_Computers_purple_900x240.png", 170),
    ("about_lockup", "Ninefold_OS_Logo_transparent_1024px.png", 150),   # About This Computer
]


# The start-up row: (name, drawing in tools/icons.py), in the order
# bootscreen.h's enum boot_part names them.
BOOT_ICONS = [
    ("cpu", "kernel"), ("sound", "speaker"), ("usb", "usb_drive"),
    ("storage", "sd_card"), ("network", "network"),
]


def prepare(path, width):
    im = Image.open(path).convert("RGBA")
    im = im.crop(im.getchannel("A").getbbox())
    height = round(im.height * width / im.width)
    return im.resize((width, height), Image.LANCZOS)


def quantize_rgba(im):
    """(palette of 0xRRGGBB, colour index bytes, alpha bytes): the colours
    (straight, not over any background) reduced to 256, and the alpha kept
    whole in a plane of its own, so soft shadows survive."""
    alpha = im.getchannel("A").tobytes()
    rgb = im.convert("RGB")
    # where nothing shows, any colour does: take the one next to it, for long runs
    flat = bytearray(rgb.tobytes())
    for k in range(1, len(alpha)):
        if alpha[k] == 0:
            flat[3 * k:3 * k + 3] = flat[3 * k - 3:3 * k]
    rgb = Image.frombytes("RGB", im.size, bytes(flat))
    q = rgb.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:3 * 256]
    idx = q.tobytes()
    ncol = max(idx) + 1
    colours = [pal[3 * c] << 16 | pal[3 * c + 1] << 8 | pal[3 * c + 2] for c in range(ncol)]
    return colours, idx, alpha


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
LARGE = [("brand_icon48", "Ninefold_Icon_transparent_1024px.png", 48, None)]      # the switcher's (2.3)


def icons(art_dir, out_path, which=ICONS):
    parts = ["/* The Ninefold icon, made by tools/bootart.py from art/brand (supplied by the\n"
             " * project's owner; see art/brand/README.md). Do not edit. */\n",
             "#pragma once\n#include <stdint.h>\n\n"]
    for name, fname, size, bg in which:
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
    icons(art_dir, out_dir + "/brand48.h", LARGE)
    out_path = out_dir + "/boot_art.h"
    parts = ["/* The start-up screen's artwork, made by tools/bootart.py from art/brand\n"
             " * (supplied by the project's owner; see art/brand/README.md). Do not edit. */\n",
             "#pragma once\n#include <stdint.h>\n\n",
             "#define BOOT_ART_BG 0x%02x%02x%02x\n\n" % BACKGROUND,
             "struct boot_image {\n    int w, h;\n    const uint32_t *palette;     /* 0xRRGGBB */\n"
             "    const uint8_t *rle;          /* palette indices */\n"
             "    const uint8_t *alpha;        /* coverage, 0-255, coded the same way */\n};\n\n"]
    for name, fname, width in IMAGES:
        im = prepare("%s/%s" % (art_dir, fname), width)
        colours, idx, alpha = quantize_rgba(im)
        ncol = len(colours)
        data = rle(idx)
        adata = rle(alpha)
        parts.append("static const uint32_t %s_palette[%d] = {\n" % (name, ncol))
        for k in range(0, ncol, 8):
            parts.append("    " + ", ".join("0x%06x" % v for v in colours[k:k + 8]) + ",\n")
        parts.append("};\n\nstatic const uint8_t %s_rle[%d] = {\n" % (name, len(data)))
        for k in range(0, len(data), 20):
            parts.append("    " + ",".join("%d" % b for b in data[k:k + 20]) + ",\n")
        parts.append("};\n\nstatic const uint8_t %s_alpha[%d] = {\n" % (name, len(adata)))
        for k in range(0, len(adata), 20):
            parts.append("    " + ",".join("%d" % v for v in adata[k:k + 20]) + ",\n")
        parts.append("};\n\nstatic const struct boot_image %s = { %d, %d, %s_palette, %s_rle, %s_alpha };\n\n"
                     % (name, im.width, im.height, name, name, name))
        print("bootart: %s: %dx%d, %d colours, %d + %d bytes" % (name, im.width, im.height, ncol, len(data), len(adata)))
    parts.append("/* The start-up row's icons (tools/icons.py), 32x32, 0xAARRGGBB. */\n")
    for name, draw in BOOT_ICONS:
        px = getattr(icon_art, draw)().pixels()
        words = []
        for row in px:
            for p in row:
                if p is None:
                    words.append(0)
                else:
                    r, g, b, a = p
                    words.append(int(a * 255 + 0.5) << 24 | int(r + 0.5) << 16 | int(g + 0.5) << 8 | int(b + 0.5))
        parts.append("static const uint32_t boot_icon_%s[32 * 32] = {\n" % name)
        for k in range(0, len(words), 8):
            parts.append("    " + ", ".join("0x%08x" % v for v in words[k:k + 8]) + ",\n")
        parts.append("};\n\n")
    parts.append("static const uint32_t *const boot_icons[%d] = { %s };\n"
                 % (len(BOOT_ICONS), ", ".join("boot_icon_" + n for n, _ in BOOT_ICONS)))
    with open(out_path, "w") as f:
        f.write("".join(parts))


if __name__ == "__main__":
    main(sys.argv)
