"""Route One's pictures (original): the footballers (people.py), the ground
(ground.py), flags (teams.py), the name of the game and what stands behind it.

    art.py DIR [look]

makes DIR/men.bin, ground.bin and pics.bin, and art.gen.h beside this file."""
import hashlib
import math
import os
import struct
import sys
from multiprocessing import Pool

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")   # four of them are at work already
import numpy as np  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import eightbit  # noqa: E402,F401
import ground  # noqa: E402
import pen  # noqa: E402
import people  # noqa: E402
import teams  # noqa: E402
import wordmark  # noqa: E402

BAYER = np.array(((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))) / 16. - .47


def one(job):
    name, i, keeper = job
    b = people.cat(i) if name == "CAT" else people.body(people.pose(**{k: v for k, v in ACTS[name][0][i].items()}), keeper)[0]
    out = []
    for side in range(people.SIDES):
        a = people.paint(b, side)
        ys, xs = np.where(a.any(1))[0], np.where(a.any(0))[0]
        y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
        out.append((x1 - x0, y1 - y0, x0 - people.FX, y0 - people.FY, a[y0:y1, x0:x1].tobytes()))
    return out


ACTS = {n: (p, k) for n, p, k in people.actions()}


def men():
    jobs = [(name, i, k) for name, (ps, k) in ACTS.items() for i in range(len(ps))]
    jobs += [("CAT", i, 0) for i in range(7)]
    with Pool(4) as p:
        done = [s for f in p.map(one, jobs, 2) for s in f]
    head, data = b"", b""
    for w, h, x, y, px in done:
        head += struct.pack(">IBBbb", len(data), w, h, x, y)
        data += px
    return struct.pack(">II", len(done), 8 + len(head)) + head + data


def rgba(a, clear=None):
    o = np.zeros(a.shape[:2] + (4,), np.uint8)
    o[:, :, :3], o[:, :, 3] = a, 255
    if clear is not None:
        o[(a == clear).all(2), 3] = 0
    return o


def balls():
    """8 x 8, turning over"""
    out = []
    y, x = np.mgrid[0:8, 0:8] - 3.5
    r = np.hypot(x, y)
    for k in range(4):
        a = np.zeros((8, 8, 4), np.uint8)
        z = np.sqrt(np.maximum(3.3 ** 2 - r * r, 0)) / 3.3
        c, s = math.cos(k * math.pi / 8), math.sin(k * math.pi / 8)
        nx, ny, nz = x / 3.3, (y * c - z * 3.3 * s) / 3.3, (y * s + z * 3.3 * c) / 3.3
        spots = np.maximum.reduce([np.abs(nx * p + ny * q + nz * t) for p, q, t in ((0, 0, 1), (.89, 0, .45), (.28, .85, .45), (-.72, .53, .45), (-.72, -.53, .45), (.28, -.85, .45))])
        lit = (-x * .5 - y * .6) / 3.3 + z * .6
        on = r < 3.35
        a[on] = (236, 238, 242, 255)
        a[on & (lit < .15)] = (186, 190, 204, 255)
        a[on & (lit < -.25)] = (128, 132, 152, 255)
        a[on & (spots > .9)] = (44, 46, 60, 255)
        a[(r >= 3.35) & (r < 4.2)] = (20, 30, 24, 255)
        out.append(a)
    return out


SW, SH = 480, 270                               # as large as it gets; a square television has the middle of it


def dither(v, n):
    """v from 0 to 1, in n steps"""
    h, w = v.shape
    return np.clip(np.floor(v * (n - 1) + .5 + np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w] * .9), 0, n - 1).astype(int)


O_ = [(1.5, 0), (4.5, 0), (6, 1.5), (6, 8.5), (4.5, 10), (1.5, 10), (0, 8.5), (0, 1.5), (1.5, 0), (4.5, 0)]
GLYPH = {                                       # the letters, as strokes with their corners cut off, on a grid of 6 by 10
    "A": [[(0, 10), (0, 1.5), (1.5, 0), (4.5, 0), (6, 1.5), (6, 10)], [(0, 6), (6, 6)]],
    "B": [[(0, 5), (4.6, 5), (6, 6.4), (6, 8.6), (4.6, 10), (0, 10), (0, 0), (4.2, 0), (5.6, 1.3), (5.6, 3.7), (4.4, 5)]],
    "C": [[(6, 1.8), (4.5, 0), (1.5, 0), (0, 1.5), (0, 8.5), (1.5, 10), (4.5, 10), (6, 8.2)]],
    "D": [[(0, 0), (4.3, 0), (6, 1.7), (6, 8.3), (4.3, 10), (0, 10), (0, 0)]],
    "E": [[(6, 0), (0, 0), (0, 10), (6, 10)], [(0, 5), (4.6, 5)]],
    "F": [[(6, 0), (0, 0), (0, 10)], [(0, 5), (4.6, 5)]],
    "G": [[(6, 1.6), (4.5, 0), (1.5, 0), (0, 1.5), (0, 8.5), (1.5, 10), (4.5, 10), (6, 8.5), (6, 5.4), (3.4, 5.4)]],
    "H": [[(0, 0), (0, 10)], [(6, 0), (6, 10)], [(0, 5), (6, 5)]], "I": [[(3, 0), (3, 10)]], "J": [[(6, 0), (6, 8.5), (4.5, 10), (1.5, 10), (0, 8.5), (0, 7)]],
    "K": [[(0, 0), (0, 10)], [(6, 0), (1, 5), (6, 10)]], "L": [[(0, 0), (0, 10), (6, 10)]], "M": [[(0, 10), (0, 0), (3, 4.4), (6, 0), (6, 10)]], "N": [[(0, 10), (0, 0), (6, 10), (6, 0)]],
    "O": [O_], "P": [[(0, 10), (0, 0), (4.6, 0), (6, 1.4), (6, 4.3), (4.7, 5.7), (0, 5.7)]], "Q": [O_, [(3.6, 7), (6, 10.4)]],
    "R": [[(0, 10), (0, 0), (4.6, 0), (6, 1.4), (6, 4), (4.8, 5.3), (0, 5.3)], [(3.2, 5.3), (6, 10)]],
    "S": [[(6, 1.5), (4.5, 0), (1.5, 0), (0, 1.5), (0, 3.7), (1.3, 5), (4.7, 5), (6, 6.3), (6, 8.5), (4.5, 10), (1.5, 10), (0, 8.5)]],
    "T": [[(0, 0), (6, 0)], [(3, 0), (3, 10)]], "U": [[(0, 0), (0, 8.5), (1.5, 10), (4.5, 10), (6, 8.5), (6, 0)]], "V": [[(0, 0), (0, 5), (3, 10), (6, 5), (6, 0)]],
    "W": [[(0, 0), (0, 10), (3, 5.6), (6, 10), (6, 0)]], "X": [[(0, 0), (6, 10)], [(6, 0), (0, 10)]], "Y": [[(0, 0), (0, 2), (3, 5.2), (6, 2), (6, 0)], [(3, 5.2), (3, 10)]], "Z": [[(0, 0), (6, 0), (0, 10), (6, 10)]],
    "0": [O_], "1": [[(1.4, 1.6), (3.4, 0), (3.4, 10)]], "2": [[(0, 1.5), (1.5, 0), (4.5, 0), (6, 1.5), (6, 3.8), (0, 10), (6, 10)]], "3": [[(0, 0), (6, 0), (3, 4.2), (4.5, 4.2), (6, 5.7), (6, 8.5), (4.5, 10), (1.5, 10), (0, 8.5)]],
    "4": [[(4.6, 10), (4.6, 0), (0, 6.8), (6.4, 6.8)]], "5": [[(6, 0), (0, 0), (0, 4.2), (4.6, 4.2), (6, 5.6), (6, 8.5), (4.5, 10), (0, 10)]], "6": [[(5.4, 0), (1.5, 0), (0, 1.5), (0, 8.5), (1.5, 10), (4.5, 10), (6, 8.5), (6, 5.9), (4.6, 4.5), (0, 4.5)]],
    "7": [[(0, 0), (6, 0), (2, 10)]], "8": [[(1.4, 4.8), (.2, 3.5), (.2, 1.4), (1.5, 0), (4.5, 0), (5.8, 1.4), (5.8, 3.5), (4.6, 4.8), (1.4, 4.8), (0, 6.2), (0, 8.5), (1.5, 10), (4.5, 10), (6, 8.5), (6, 6.2), (4.6, 4.8)]],
    "9": [[(6, 5.5), (1.4, 5.5), (0, 4.1), (0, 1.5), (1.5, 0), (4.5, 0), (6, 1.5), (6, 8.5), (4.5, 10), (.6, 10)]],
    "!": [[(3, 0), (3, 6)], [(3, 9.9), (3, 10.1)]], "-": [[(1, 5), (5, 5)]], ".": [[(3, 9.9), (3, 10.1)]], "'": [[(3, 0), (3, 1.6)]], ":": [[(3, 2.9), (3, 3.1)], [(3, 7.9), (3, 8.1)]], "&": [[(6, 10), (1, 2.6), (1, 1), (2, 0), (3.6, 0), (4.4, 1), (4.4, 2.4), (0, 6.4), (0, 8.5), (1.5, 10), (3.6, 10), (6, 6.6)]]}
BIG = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!-.':&"


def letters(text, wide, high, thick, gap, lean):
    """(how deep inside a letter every dot is, in dots; which letter)"""
    from PIL import Image, ImageDraw
    z = 4
    n = len(text.replace(" ", ""))
    w = int(n * (wide + thick) + (n - 1) * gap + text.count(" ") * 16 + lean * (high + thick) + 24)
    h = int(high + thick + 20)
    im = Image.new("L", (w * z, h * z))
    d = ImageDraw.Draw(im)
    x = 10.
    for c in text:
        if c == " ":
            x += 16
            continue
        for st in GLYPH[c]:
            p = [(x + thick / 2 + a / 6 * wide + lean * (high + thick / 2 - b / 10 * high), 10 + thick / 2 + b / 10 * high) for a, b in st]
            d.line([(a * z, b * z) for a, b in p], fill=255, width=int(thick * z), joint="curve")
            for k, (a, b) in enumerate(p):      # square ends
                q = thick / 2 * (.98 if k in (0, len(p) - 1) else .8)
                d.polygon([((a + i) * z, (b + j) * z) for i, j in ((-q + lean * q, -q), (q + lean * q, -q), (q - lean * q, q), (-q - lean * q, q))], fill=255)
        x += wide + thick + gap
    a = np.asarray(im.resize((w, h), Image.BOX)) > 127
    return a


def depth(a):
    """how many dots from the outside"""
    d, left = np.zeros(a.shape, int), a.copy()
    while left.any():
        d += left
        m = left.copy()
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            m &= np.roll(left, (dy, dx), (0, 1))
        left = m
    return d


def chess(v, cols):
    """v from 0 to 1 over the colours, two of them in squares wherever it is between"""
    y, x = np.mgrid[0:v.shape[0], 0:v.shape[1]]
    return np.array(cols, np.uint8)[np.clip(np.floor(v * len(cols) + ((x + y) & 1) * .5 - .25), 0, len(cols) - 1).astype(int)]


def big(c, wide=8, high=13, thick=3):
    """one of the letters for headings: gold, with black round it"""
    m = letters(c, wide if c not in "I!.':1" else 3, high, thick, 2, .14)
    h, w = m.shape
    out = np.zeros_like(m)
    for dy in range(-1, 2):
        for dx in range(-1, 2):
            out |= np.roll(m, (dy, dx), (0, 1))
    out |= np.roll(out, (1, 1), (0, 1))
    a = np.zeros((h, w, 4), np.uint8)
    a[out] = (0, 0, 0, 255)
    y = np.mgrid[0:h, 0:w][0]
    g = chess(np.clip((y - 10) / (high + thick), 0, .999), [(255, 255, 219), (255, 219, 73), (255, 182, 0), (219, 109, 0), (255, 255, 182), (255, 219, 73), (219, 146, 0)])
    a[m, :3] = g[m]
    xs = np.where(m.any(0))[0]
    lean = .14 * (high + thick)
    x0 = int(xs[0]) - 1
    return a[7:10 + high + thick + 3, x0:int(round(xs[-1] - lean)) + 3 + int(lean)]


def logo():
    """gold and red, as everything was"""
    m = letters("ROUTE ONE", 22, 40, 10, 2, .16)
    h, w = m.shape
    a = np.zeros((h, w, 4), np.uint8)
    d = depth(m)
    out = np.zeros_like(m)
    for dy in range(-3, 4):
        for dx in range(-3, 4):
            if abs(dx) + abs(dy) <= 4:
                out |= np.roll(m, (dy, dx), (0, 1))
    drop = np.roll(out, (3, 3), (0, 1)) | out
    a[drop] = (0, 0, 0, 255)
    rim = np.zeros_like(m)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (-1, -1), (1, -1), (-1, 1)):
        rim |= np.roll(m, (dy, dx), (0, 1))
    y = np.mgrid[0:h, 0:w][0]
    top, tall = 10, 50
    a[rim & ~m] = (255, 255, 255, 255)
    v = np.clip((y - top) / tall, 0, .999)
    gold = chess(v, [(255, 255, 182), (255, 219, 73), (219, 146, 0), (146, 73, 0), (255, 255, 219), (255, 219, 73), (219, 146, 0), (182, 109, 0)])
    ring = m & (d <= 2)
    a[ring, :3], a[ring, 3] = gold[ring], 255
    line = m & (d == 3)
    a[line] = (73, 0, 0, 255)
    red = chess(np.clip((y - top - 3) / (tall - 6), 0, .999), [(146, 0, 0), (182, 0, 0), (219, 0, 0), (255, 36, 36), (255, 109, 109), (255, 219, 219), (109, 0, 0), (146, 0, 0), (182, 0, 0), (219, 0, 0), (255, 36, 36)])
    inner = m & (d >= 4)
    a[inner, :3], a[inner, 3] = red[inner], 255
    for cx, cy, r in ((33, 12, 6), (157, 11, 5), (w - 46, 57, 5), (108, 58, 4)):       # it has been polished
        for k in range(-r, r + 1):
            for px, py in ((cx + k, cy), (cx, cy + k)):
                if 0 <= px < w and 0 <= py < h:
                    a[py, px] = (255, 255, 255, 255) if abs(k) < r - 1 else (255, 219, 146, 255)
        a[max(cy - 1, 0):cy + 2, cx - 1:cx + 2] = (255, 255, 255, 255)
    ys, xs = np.where(a[:, :, 3].any(1))[0], np.where(a[:, :, 3].any(0))[0]
    return a[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1]


def plate():
    """the firm's own, with its corners off"""
    p = pen.Pen(92, 46)
    a = p.a
    a[2:44, 2:90] = (0, 0, 0, 255)
    a[3:43, 3:89] = (255, 255, 255, 255)
    a[4:42, 87:89] = a[41:43, 4:89] = (146, 146, 146, 255)
    for y, x in ((2, 2), (2, 89), (43, 2), (43, 89)):
        a[y, x] = 0
    for k, c in enumerate(((73, 36, 182), (109, 73, 219), (146, 109, 255))):           # three strokes of something fast
        for y in range(18):
            x = 21 + k * 13 + (17 - y) // 2
            a[8 + y, x:x + 9] = c + (255,)
    font = pen.font(True)
    text = "INDIGO GAMES"
    got = [font[ord(c) - 32] for c in text]
    wide = sum(g.shape[1] for g in got)
    x = 46 - wide // 2
    assert wide < 86
    for g in got:
        a[28:42, x:x + g.shape[1]][g[:, :, 3] > 0] = (36, 0, 109, 255)
        x += g.shape[1]
    return a


def behind(a):
    """the same, gone blue, for the menus to stand in front of"""
    l = a.astype(float) @ (.3, .59, .11) / 255
    return chess(np.clip(l * .95, 0, .999), [(0, 0, 36), (0, 0, 73), (0, 36, 73), (0, 36, 109), (36, 73, 146), (73, 109, 182)])


def title(where, whole=False):
    """the ground on a good day, out of a brochure: a scan, in the colours there were to spare"""
    data = open(os.path.join(where, "ground.bin"), "rb").read()
    im, n = np.frombuffer(data[1024:], np.uint8).reshape(ground.H, ground.W), struct.unpack(">H", data[8:10])[0]
    pal = ground.base()
    for i in range(n):
        pal[ground.CROWD + i] = ground.CLOTHES[data[10 + 4 * ground.CROWD + 3 * i]]
    full = np.array(pal, np.uint8)[im].astype(float)
    # the corner by the far goal, people and all, at half its size
    k, x0, y0 = 2, 1126, 24
    a = full[y0:y0 + SH * k, x0:x0 + SW * k].reshape(SH, k, SW, k, 3).mean((1, 3))
    y, x = np.mgrid[0:SH, 0:SW]
    lum = a @ (.3, .59, .11)
    lum = (lum - 20) / 190
    grass = (a[:, :, 1] > a[:, :, 0] * 1.15) & (a[:, :, 1] > a[:, :, 2] * 1.25)
    for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
        grass |= np.roll(grass, (dy, dx), (0, 1)) & (lum > .6)
    warm = [(0, 0, 0), (36, 36, 36), (73, 36, 36), (109, 73, 73), (146, 109, 109), (219, 146, 146), (255, 219, 219)]
    green = [(0, 36, 0), (36, 73, 0), (36, 109, 0), (73, 146, 36), (182, 219, 146)]
    out = np.where(grass[:, :, None], chess(np.clip(lum * 1.15 + .04, 0, .999), green), chess(np.clip(lum * 1.05 + .1, 0, .999), warm))
    if whole:
        return out.astype(np.uint8)
    dark = np.clip((y - 168) / 50, 0, 1)        # it goes to black, where the words are
    b = np.tile(BAYER, (SH // 4 + 1, SW // 4 + 1))[:SH, :SW] + .47
    out[dark > b] = 0
    return out.astype(np.uint8)


def cup():
    """the thing itself: 40 x 56, a tin one"""
    y, x = np.mgrid[0:58, 0:44].astype(float)
    x -= 21.5
    a = np.zeros((58, 44, 4), np.uint8)
    wide = np.select([y < 2, y < 24, y < 32, y < 42, y < 46, y < 57], [15, 14 - ((y - 2) / 22) ** 2 * 5, 9 - (y - 24) * .8, 2.6, 7, 12], 0)
    gold = np.array(((74, 42, 16), (128, 78, 20), (186, 124, 28), (232, 176, 48), (252, 222, 110), (255, 250, 214)), np.uint8)
    on = np.abs(x) < wide
    u = np.where(on, x / np.maximum(wide, 1), 0)
    l = .62 - .55 * u - .5 * u * u + .5 * np.exp(-((u + .5) / .16) ** 2)
    a[on, :3] = gold[dither(np.clip(l, 0, 1), 6)][on]
    a[on, 3] = 255
    base = on & (y >= 46)
    wood = np.array(((30, 18, 14), (48, 30, 22), (72, 46, 32), (98, 66, 46)), np.uint8)
    a[base, :3] = wood[dither(np.clip(l, 0, 1), 4)][base]
    plate = (np.abs(x) < 6) & (y > 48) & (y < 54)
    a[plate] = (226, 200, 120, 255)
    for s in (-1, 1):
        r = np.hypot((x - s * 14) / 6.5, (y - 11) / 8.5)
        h = (r < 1) & (r > .62) & ~on
        a[h] = (210, 150, 38, 255)
        a[h & (r > .85)] = (128, 78, 20, 255)
    p = pen.Pen(46, 60)
    p.a[1:59, 1:45] = a
    p.outline(0x120c20)
    return p.a


def everything(where):
    f = [("FLAG", [rgba(teams.flag(t[1])) for t in teams.TEAMS]), ("BALL", balls()), ("LOGO", [logo()]), ("TITLE", [rgba(title(where))]), ("BEHIND", [rgba(behind(title(where, True)))]), ("PLATE", [plate()]), ("BIG", [big(c) for c in BIG]), ("CUP", [cup()]),
         ("OWNER", [wordmark.owner("\xa9 1994 Indigo Computers", 0xffffff, 0).a]), ("FONT", pen.font(True))]
    return pen.bundle(f)


def kept(where, name, files, make_it):          # what is made already is not made again
    h = hashlib.sha1()
    for n in files:
        h.update(open(os.path.join(HERE, n), "rb").read())
    path = os.path.join(where, name)
    if os.path.exists(path) and os.path.exists(path + ".of") and open(path + ".of").read() == h.hexdigest():
        return open(path, "rb").read()
    data = make_it()
    open(path, "wb").write(data)
    open(path + ".of", "w").write(h.hexdigest())
    return data


def the_ground():
    im, trio = ground.make()
    base = ground.base()
    head = struct.pack(">HHHHH", ground.W, ground.H, ground.OX, ground.OY, len(trio)) + b"".join(struct.pack(">I", c[0] << 16 | c[1] << 8 | c[2]) for c in base[:ground.CROWD]) + b"".join(bytes(t) for t in trio)
    return head + b"\0" * (1024 - len(head)) + im.tobytes()


def make(where):
    os.makedirs(where, exist_ok=True)
    teams.header(os.path.join(HERE, "teams.gen.h"))
    first, n = [], 0
    for name, c in [(k, len(v[0])) for k, v in ACTS.items()] + [("CAT", 7)]:
        first.append((name, n, c))
        n += c
    kept(where, "men.bin", ("people.py",), men)
    kept(where, "ground.bin", ("ground.py", "../common/pen.py"), the_ground)
    data, names = everything(where)
    open(os.path.join(where, "pics.bin"), "wb").write(data)
    count = struct.unpack(">I", data[:4])[0]
    o = ["/* made by apps/routeone/art.py */", "enum { " + ", ".join("P_%s = %d" % n for n in names) + ", P_COUNT = %d };" % count,
         "enum { " + ", ".join("F_%s = %d, N_%s = %d" % (n, k, n, c) for n, k, c in first) + " };",
         "enum { MATS = %d, SHADES = %d, CROWD = %d, GROUND_W = %d, GROUND_H = %d };" % (len(people.MATS), people.SHADES, ground.CROWD, ground.W, ground.H),
         "enum { ACROSS = %d, DOWN = %d, UPWARD = %d };     /* dots to a sixteenth of a centimetre, 22 bits of fraction */" % tuple(round(v / 1600 * (1 << 22)) for v in (ground.K, ground.K * ground.TILT, ground.UP)),
         "enum { " + ", ".join("MAT_%s" % m.upper() for m in people.MATS) + " };"]
    text = "\n".join(o) + "\n"
    path = os.path.join(HERE, "art.gen.h")
    if not os.path.exists(path) or open(path).read() != text:
        open(path, "w").write(text)


if __name__ == "__main__":
    if len(sys.argv) > 2:
        from PIL import Image
        make(sys.argv[1])
        t = rgba(title(sys.argv[1]))[15:255, 80:400]
        l = logo()
        for p, x, y in ((l, (320 - l.shape[1]) // 2, 74), (plate(), 14, 12), (cup(), 250, 8), (wordmark.owner("\xa9 1994 Indigo Computers", 0xffffff, 0).a, 92, 150)):
            m = p[:, :, 3] > 0
            t[y:y + p.shape[0], x:x + p.shape[1]][m] = p[m]
        x, y = 4, 168
        for c in BIG:
            g = big(c)
            if x + g.shape[1] > 318:
                x, y = 4, y + 22
            m = g[:, :, 3] > 0
            t[y:y + g.shape[0], x:x + g.shape[1]][m] = g[m]
            x += g.shape[1] - 2
        print(l.shape)
        Image.fromarray(t[:, :, :3]).resize((960, 720), 0).save(os.path.join(sys.argv[1], "title.png"))
    else:
        make(sys.argv[1])
