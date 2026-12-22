#!/usr/bin/env python3
"""The busy pointer (original artwork): an hourglass whose sand runs
through and which then turns over. Drawn with Pillow at eight times its
size and made smaller; every pixel is solid or clear, as the pointer is.

    busyart.py > src/ui/busy_art.h
    busyart.py preview OUT.png
"""
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

N, K = 26, 8
RUN, TURN = 12, 5                       # frames: the sand running, turning over
INK = (30, 28, 56)


def half(y0, y1, w0, w1):
    """One bulb's outline: from half-width w0 at y0 to w1 at y1, bowed."""
    out = []
    for i in range(17):
        t = i / 16
        w = w0 + (w1 - w0) * (t ** 2.2)
        out.append((w, y0 + (y1 - y0) * t))
    return out


def glass(grow=0.0):
    top = half(5.2, 13, 5.6 + grow, 0.9 + grow)
    pts = top + [(w, 26 - y) for w, y in reversed(top)]
    return [((13 + w) * K, y * K) for w, y in pts] + [((13 - w) * K, y * K) for w, y in reversed(pts)]


def upright(t):
    im = Image.new("RGBA", (N * K, N * K))
    d = ImageDraw.Draw(im)
    d.polygon(glass(1.0), fill=INK + (255,))
    d.polygon(glass(), fill=(214, 236, 252, 255))
    inside = Image.new("L", im.size)
    ImageDraw.Draw(inside).polygon(glass(), fill=255)
    sand = Image.new("L", im.size)
    s = ImageDraw.Draw(sand)
    level = 6.6 + 6.0 * t ** 1.4                                # what is left above, dipping in the middle
    if t < 1:
        s.polygon([(5 * K, level * K), (13 * K, min(level + 1.2, 13) * K), (21 * K, level * K), (21 * K, 13 * K), (5 * K, 13 * K)], fill=255)
        s.rectangle((12.4 * K, 12 * K, 13.6 * K, 21 * K), fill=255)
    heap = 20.8 - 5.6 * t ** 0.75                               # and what has come down, in a heap
    if t > 0:
        s.polygon([(5 * K, min(heap + 2.6, 20.8) * K), (13 * K, heap * K), (21 * K, min(heap + 2.6, 20.8) * K), (21 * K, 21 * K), (5 * K, 21 * K)], fill=255)
    im.paste((240, 176, 40, 255), (0, 0), ImageChops.multiply(sand, inside))
    d.line([(9.2 * K, 7 * K), (10.6 * K, 10 * K)], fill=(255, 255, 255, 255), width=K)
    for y in (2.6, 20.6):                                       # its two ends
        d.rounded_rectangle((5.6 * K, y * K, 20.4 * K, (y + 2.8) * K), K, fill=INK + (255,))
        d.rectangle((6.6 * K, (y + 0.9) * K, 19.4 * K, (y + 1.9) * K), fill=(150, 112, 232, 255))
    return im


def frame(i):
    if i < RUN:
        im = upright(i / (RUN - 1))
    else:
        im = upright(1).rotate(-180 * (i - RUN + 1) / (TURN + 1), Image.BICUBIC)
    im = im.convert("RGBa").resize((N, N), Image.BOX).convert("RGBA")
    solid = im.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    rim = solid.filter(ImageFilter.MaxFilter(3))                # white round it, to show on anything dark
    out = Image.new("RGBA", im.size)
    out.paste((255, 255, 255, 255), (0, 0), rim)
    im.putalpha(255)
    out.paste(im, (0, 0), solid)
    return out


def main(argv):
    frames = [frame(i) for i in range(RUN + TURN)]
    if argv[1:2] == ["preview"]:
        k = 4
        sheet = Image.new("RGB", (len(frames) * N * k // 2 + N * k, 2 * N * k + N), (110, 110, 160))
        for i, f in enumerate(frames):
            b = f.resize((N * k, N * k), Image.NEAREST)
            sheet.paste(b, (i % 9 * N * k, i // 9 * N * k), b)
            sheet.paste(f, (i * N, 2 * N * k), f)
        sheet.save(argv[2])
        return
    strip = Image.new("RGB", (N, N * len(frames)))
    for i, f in enumerate(frames):
        strip.paste(f.convert("RGB"), (0, i * N))
    q = strip.quantize(31, method=Image.MEDIANCUT, dither=Image.NONE)
    pal = q.getpalette()[:31 * 3]
    pal += [0] * (31 * 3 - len(pal))
    print("/* Made by tools/busyart.py: the busy pointer (original artwork). */")
    print("#define BUSY_N %d" % N)
    print("#define BUSY_FRAMES %d" % len(frames))
    print("static const uint32_t busy_pal[32] = { 0, %s };" % ", ".join("0xff%02x%02x%02x" % tuple(pal[i * 3:i * 3 + 3]) for i in range(31)))
    print("static const uint8_t busy_art[BUSY_FRAMES][BUSY_N * BUSY_N] = {")
    for i, f in enumerate(frames):
        a, p = f.getchannel("A").tobytes(), q.crop((0, i * N, N, i * N + N)).tobytes()
        print("  {" + ",".join(str(p[j] + 1 if a[j] else 0) for j in range(N * N)) + "},")
    print("};")


if __name__ == "__main__":
    main(sys.argv)
