#!/usr/bin/env python3
"""Ninefold's logo (original artwork).

The mark is a "9" made of one strip of paper folded four times: each
45-degree fold shows the other side of the paper, so the strip's colour
alternates, cream and amber, on an indigo tile. The wordmark is set in
Inter (SIL Open Font License), if installed.

    logo.py OUTDIR      writes ninefold-logo.svg, ninefold-logo-{1024,512,256,128,64,32,16}.png,
                        ninefold-lockup.png and ninefold-lockup-dark.png
    logo.py c OUT.h     the logo for the desktop: a 14x14 pixmap for the menu
                        bar, and 32x32 pixels on white for the About window
"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

# ---- geometry, in a 100 x 100 box ----
STRIP = 15.0                                   # strip width
PATH = [(70, 52), (30, 52), (30, 20), (70, 20), (70, 82), (28, 82)]   # its centre line
RADIUS = 22.0                                  # tile corners

TILE_TOP, TILE_BOTTOM = (0x5B, 0x5F, 0xD6), (0x23, 0x25, 0x6B)
FRONT, BACK = (0xFF, 0xF4, 0xDE), (0xF5, 0xA5, 0x24)
INK = (0x23, 0x25, 0x6B)
CREASE = (0x8A, 0x4B, 0x00)


def strip_polygons(path=PATH, w=STRIP):
    """One quadrilateral per straight part, with mitred (folded) ends."""
    def unit(a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        n = math.hypot(dx, dy)
        return dx / n, dy / n

    left, right = [], []
    for i, p in enumerate(path):
        ds = []
        if i > 0:
            ds.append(unit(path[i - 1], p))
        if i < len(path) - 1:
            ds.append(unit(p, path[i + 1]))
        normals = [(-d[1], d[0]) for d in ds]
        nx, ny = sum(n[0] for n in normals), sum(n[1] for n in normals)
        k = math.hypot(nx, ny)
        nx, ny = nx / k, ny / k
        scale = (w / 2) / (nx * normals[0][0] + ny * normals[0][1])   # miter length
        left.append((p[0] + nx * scale, p[1] + ny * scale))
        right.append((p[0] - nx * scale, p[1] - ny * scale))
    # the free end is cut at 45 degrees, like the end of a paper strip
    d = unit(path[-2], path[-1])
    left[-1] = (left[-1][0] - d[0] * w / 2, left[-1][1] - d[1] * w / 2)
    right[-1] = (right[-1][0] + d[0] * w / 2, right[-1][1] + d[1] * w / 2)
    return [[left[i], left[i + 1], right[i + 1], right[i]] for i in range(len(path) - 1)]


def creases():
    """The fold lines: where one part of the strip meets the next."""
    polys = strip_polygons()
    return [(polys[i][1], polys[i][2]) for i in range(len(polys) - 1)]


def colour(i):
    return FRONT if i % 2 == 0 else BACK


# ---- raster ----
def render(size, tile=True, ss=4):
    S = size * ss
    f = S / 100.0
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    if tile:
        grad = Image.new("RGBA", (S, S))
        gd = ImageDraw.Draw(grad)
        for y in range(S):                     # diagonal-ish: vertical blend
            t = y / (S - 1)
            gd.line([(0, y), (S, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(TILE_TOP, TILE_BOTTOM)) + (255,))
        mask = Image.new("L", (S, S), 0)
        ImageDraw.Draw(mask).rounded_rectangle([0, 0, S - 1, S - 1], radius=RADIUS * f, fill=255)
        img.paste(grad, (0, 0), mask)
    polys = [[(x * f, y * f) for x, y in p] for p in strip_polygons()]
    # a soft shadow under the strip
    sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sd = ImageDraw.Draw(sh)
    off = 2.2 * f
    for p in polys:
        sd.polygon([(x + off * 0.4, y + off) for x, y in p], fill=(10, 10, 40, 110))
    sh = sh.filter(ImageFilter.GaussianBlur(2.0 * f))
    img = Image.alpha_composite(img, sh)
    d = ImageDraw.Draw(img)
    for i, p in enumerate(polys):
        d.polygon(p, fill=colour(i) + (255,))
    if size >= 48:                             # too fine to see below that
        cr = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        cd = ImageDraw.Draw(cr)
        for a, b in creases():
            cd.line([(a[0] * f, a[1] * f), (b[0] * f, b[1] * f)], fill=CREASE + (90,), width=max(1, int(0.7 * f)))
        img = Image.alpha_composite(img, cr)
    return img.resize((size, size), Image.LANCZOS)


# ---- vector ----
def svg():
    def pts(p):
        return " ".join("%.2f,%.2f" % q for q in p)
    hexc = lambda c: "#%02X%02X%02X" % c
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100" width="512" height="512">',
           '  <title>Ninefold</title>',
           '  <defs>',
           '    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">',
           '      <stop offset="0" stop-color="%s"/><stop offset="1" stop-color="%s"/>' % (hexc(TILE_TOP), hexc(TILE_BOTTOM)),
           '    </linearGradient>',
           '    <filter id="shadow" x="-20%" y="-20%" width="140%" height="140%">',
           '      <feDropShadow dx="0.9" dy="2.2" stdDeviation="1.6" flood-color="#0A0A28" flood-opacity="0.45"/>',
           '    </filter>',
           '  </defs>',
           '  <rect width="100" height="100" rx="%g" fill="url(#tile)"/>' % RADIUS,
           '  <g filter="url(#shadow)">']
    for i, p in enumerate(strip_polygons()):
        out.append('    <polygon points="%s" fill="%s"/>' % (pts(p), hexc(colour(i))))
    out.append('  </g>')
    for a, b in creases():
        out.append('  <line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" stroke="%s" stroke-opacity="0.35" stroke-width="0.7"/>'
                   % (a[0], a[1], b[0], b[1], hexc(CREASE)))
    out += ['</svg>', '']
    return "\n".join(out)


# ---- lockup: the mark and the name ----
def find_font(size):
    for path in ("/usr/share/fonts/truetype/inter/InterDisplay-SemiBold.ttf",
                 "/usr/share/fonts/opentype/inter/InterDisplay-SemiBold.otf"):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    import subprocess
    try:
        path = subprocess.run(["fc-match", "-f", "%{file}", "Inter Display:semibold"],
                              capture_output=True, text=True).stdout.strip()
        return ImageFont.truetype(path, size)
    except Exception:
        return ImageFont.load_default()


def lockup(dark=False):
    mark = 256
    font = find_font(150)
    text = "Ninefold"
    tw = int(font.getlength(text))
    W, H = mark + 60 + tw + 80, mark + 80
    bg = (0x1B, 0x1C, 0x3A, 255) if dark else (255, 255, 255, 0)
    img = Image.new("RGBA", (W, H), bg)
    img.alpha_composite(render(mark), (40, 40))
    d = ImageDraw.Draw(img)
    asc, desc = font.getmetrics()
    y = 40 + mark // 2 - (asc - desc) // 2 - desc // 2 - 8
    d.text((40 + mark + 60, y), text, font=font, fill=(255, 244, 222) if dark else INK)
    return img


# The mark at 14 pixels, hinted by hand (snapping the vector art to so few
# pixels loses the 9): B tile, C the strip's front, A its back, . clear.
TILE_SMALL = (0x40, 0x44, 0xA8)
PIXEL_MARK = [
    "..BBBBBBBBBB..",
    ".BBBBBBBBBBBB.",
    "BBBCCCCCCCCBBB",
    "BBBACCCCCCABBB",
    "BBBAABBBBAABBB",
    "BBBAABBBBAABBB",
    "BBBACCCCCAABBB",
    "BBBCCCCCCAABBB",
    "BBBBBBBBBAABBB",
    "BBBBBBBBBAABBB",
    "BBBBBCCCCCABBB",
    "BBBCCCCCCCCBBB",
    ".BBBBBBBBBBBB.",
    "..BBBBBBBBBB..",
]


def c_header(path):
    hexc = lambda c: "%02x%02x%02x" % c
    rows = PIXEL_MARK
    img = render(32)
    px = []
    for y in range(32):
        for x in range(32):
            r, g, b, a = img.getpixel((x, y))
            if a < 16:
                px.append(0xff000000)                        # clear (keyed blit)
            else:                                            # blended onto white
                px.append(sum(int(c * a / 255 + 255 * (1 - a / 255)) << s for c, s in zip((r, g, b), (16, 8, 0))))
    with open(path, "w") as f:
        f.write("/* Ninefold's logo, generated by tools/logo.py (original artwork). */\n")
        f.write("#pragma once\n#include \"gfx/gfx.h\"\n\n")
        f.write("/* The menu bar's: 14x14, hinted by hand. */\n")
        f.write("static const char *const logo_rows[] = {\n")
        f.write('    "B%s C%s A%s",\n' % (hexc(TILE_SMALL), hexc(FRONT), hexc(BACK)))
        for r in rows:
            f.write('    "%s",\n' % r)
        f.write("};\nstatic const struct pixmap logo_pm = { 14, 14, logo_rows };\n\n")
        f.write("/* The About window's: 32x32, on white; 0xff000000 is clear. */\n")
        f.write("static const uint32_t logo32[32 * 32] = {\n")
        for i in range(0, len(px), 8):
            f.write("    " + ", ".join("0x%08x" % v for v in px[i:i + 8]) + ",\n")
        f.write("};\n")


def main(out):
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "ninefold-logo.svg"), "w") as f:
        f.write(svg())
    for s in (1024, 512, 256, 128, 64, 32, 16):
        render(s).save(os.path.join(out, "ninefold-logo-%d.png" % s))
    lockup().save(os.path.join(out, "ninefold-lockup.png"))
    lockup(dark=True).save(os.path.join(out, "ninefold-lockup-dark.png"))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "c":
        c_header(sys.argv[2])
    elif len(sys.argv) == 2:
        main(sys.argv[1])
    else:
        sys.exit(__doc__)
