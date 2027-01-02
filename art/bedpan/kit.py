"""Bedpan Alley's drawing kit (original; docs/BEDPAN.md): small solid models,
lit from the left, seen from the corner (a square of the floor is 32 dots
across and 16 down) and turned into pixels of a fixed set of colours. Every
dot knows how far off it is, so the game can put people behind a desk."""
import math
import numpy as np

PX, PY, PZ, SS = 16, 8, 20, 3                   # a square, and a unit of height, in dots; dots to a dot

# six shades of each, dark to light; the first ones are changed for each person
RAMPS = dict(
    SKIN="5a2c34 8c4a44 bc7458 dc9a72 f2bc92 fcdcb8", HAIR="2a1a24 44282c 663c30 8a5638 ac744a cc9864",
    SHIRT="1c2450 2c3c7c 3c5ca8 5480cc 7ca8e4 b0d0f4", LEGS="20202c 30323f 444858 5c6274 7a8294 a0a8b4",
    INK="14101c 1c1826 262232 32303e 403e4c 504e5c", WHITE="5c6480 8c98b0 b4c0d0 d4dce6 ecf0f4 ffffff",
    STEEL="2c3448 465268 66768c 8c9cb0 b4c4d0 e0ecf0", DARK="1c1c2c 2c2e42 40445a 585e76 747c92 98a0b0",
    WOOD="3c2024 5c3428 804c30 a46a3c c48c50 deb070", PINE="6c4430 946440 b88854 d4a86c e8c68c f8e2b0",
    GREEN="143830 1c5440 2c7448 489854 74bc64 acdc84", MINT="2c5c60 44847c 68ac98 90ccb0 b8e4c8 dcf6e0",
    RED="4c1428 7c1c30 b02c34 d84c40 f07c5c fcb08c", PINK="74304c a84c68 d4748c ec9cac f8c4c8 fee4e0",
    BLUE="1c2450 28407c 3464ac 4c90d0 7cb8e8 b8e0f8", AQUA="1c4860 2c6c84 4098a8 6cc0c4 a0e0dc d8f8f0",
    YELLOW="74401c a46820 d09428 ecbc3c fcdc68 fef4a8", ORANGE="6c2820 9c4020 cc6428 e88c3c f8b460 fedc98",
    PURPLE="30204c 4c3070 6c4898 9068b8 b490d4 d8c0ec", CREAM="7c6858 a49078 c8b498 e0d0b0 f0e6cc fffaea",
    GREY="34344a 50546c 707890 949eb0 b8c2cc dce2e6", MOSS="28341c 445424 687830 8c9c44 b4c064 dce098",
    FLOOR="6c7890 8490a4 9cabb8 b2c0c8 c6d2d6 dae2e2", LINO="5c7c78 74988e 8cb0a2 a2c4b2 b8d4c2 d0e4d4",
    GRASS="1e4c34 2c6438 3c7c3c 509444 68ac4c 88c45c", STONE="58506c 746c84 9088 9c a8a4b0 c2c0c6 dcdcdc".replace("9088 9c", "90889c"),
    TILE="5880a0 7ca4bc a0c4d4 c0dce4 dcf0f2 f6ffff", ROSE="84586c a47484 c4949c dcb2b2 eccccc f8e4e0",
    SKIN1="74404c b0685c dc9478 f4b898 fcd4b8 fff0dc", SKIN2="3c2028 64342c 8c5038 b07048 cc9060 e4b484", SKIN3="241820 402824 603c30 805440 a07054 c09074", BLOND="5c3c2c 8c6030 bc8c3c dcb450 f4d878 fcf0b0", GINGER="501c1c 80301c b04c20 d46c2c ec9448 f8bc78")
NAMES = list(RAMPS)
C = {n: 1 + 6 * i for i, n in enumerate(NAMES)}             # the darkest shade of each
PAL = [(0, 0, 0)] + [tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for n in NAMES for h in RAMPS[n].split()]
assert len(PAL) < 236, len(PAL)
LIGHT = np.array([.22, .50, .84]) / np.linalg.norm([.22, .50, .84])
STEP = 1 / (22.6 * SS)


def V(*v):
    return np.array(v, float)


def rx(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def ry(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rz(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


class Model:
    def __init__(self):
        self.p, self.n, self.m, self.stamps = [], [], [], []

    def add(self, p, n, m):
        n = np.broadcast_to(n, p.shape)
        if callable(m):
            m = m(p)
        elif isinstance(m, str):
            m = C[m]
        self.p.append(p), self.n.append(n), self.m.append(np.broadcast_to(m, len(p)))
        return self

    def quad(self, o, u, v, n, m):
        a, b = max(2, int(np.linalg.norm(u) / STEP * 1.3) + 1), max(2, int(np.linalg.norm(v) / STEP * 1.3) + 1)
        s, t = np.meshgrid((np.arange(a) + .5) / a, (np.arange(b) + .5) / b)
        p = o + s.reshape(-1, 1) * np.asarray(u, float) + t.reshape(-1, 1) * np.asarray(v, float)
        return self.add(p, V(*n), m)

    def box(self, x, y, z, w, d, h, m, top=None, right=None):
        """its far corner at x, y, z; only the three sides one can see"""
        self.quad(V(x, y, z + h), (w, 0, 0), (0, d, 0), (0, 0, 1), top or m)
        self.quad(V(x, y + d, z), (w, 0, 0), (0, 0, h), (0, 1, 0), m)
        self.quad(V(x + w, y, z), (0, d, 0), (0, 0, h), (1, 0, 0), right or m)
        return self

    def ball(self, x, y, z, r, m, rz_=None, ry_=None):
        k = max(60, int(5 * (r / STEP) ** 2 * 1.6))
        i = np.arange(k) + .5
        ph, th = np.arccos(1 - 2 * i / k), math.pi * (1 + 5 ** .5) * i
        n = np.stack([np.cos(th) * np.sin(ph), np.sin(th) * np.sin(ph), np.cos(ph)], 1)
        return self.add(V(x, y, z) + n * V(r, ry_ or r, rz_ or r), n, m)

    def rod(self, a, b, r, m, r1=None):
        """round, from a to b, with rounded ends"""
        a, b = V(*a), V(*b)
        r1 = r if r1 is None else r1
        ax = b - a
        L = np.linalg.norm(ax)
        ax = ax / L if L > 1e-6 else V(0, 0, 1)
        u = np.cross(ax, V(0, 0, 1) if abs(ax[2]) < .9 else V(1, 0, 0))
        u /= np.linalg.norm(u)
        v = np.cross(ax, u)
        k, q = max(2, int(L / STEP * 1.3)), max(8, int(7 * max(r, r1) / STEP))
        t, th = np.meshgrid((np.arange(k) + .5) / k, np.arange(q) * 2 * math.pi / q)
        t, th = t.reshape(-1, 1), th.reshape(-1, 1)
        n = np.cos(th) * u + np.sin(th) * v
        self.add(a + t * (b - a) + n * (r + (r1 - r) * t), n, m)
        self.ball(*a, r, m), self.ball(*b, r1, m)
        return self

    def drum(self, x, y, z, r, h, m, top=None, r1=None):
        """standing on its end, flat on top; r1: the top's"""
        r1 = r if r1 is None else r1
        k, q = max(2, int(h / STEP * 1.3)), max(10, int(8 * max(r, r1) / STEP))
        t, th = np.meshgrid((np.arange(k) + .5) / k, np.arange(q) * 2 * math.pi / q)
        t, th = t.reshape(-1, 1), th.reshape(-1, 1)
        n = np.concatenate([np.cos(th), np.sin(th), th * 0], 1)
        self.add(V(x, y, z) + n * (r + (r1 - r) * t) + t * V(0, 0, h), n, m)
        k = max(20, int(5 * (r1 / STEP) ** 2))
        i = np.arange(k) + .5
        a = math.pi * (1 + 5 ** .5) * i
        rr = r1 * np.sqrt(i / k)
        return self.add(np.stack([x + rr * np.cos(a), y + rr * np.sin(a), np.full(k, z + h)], 1), V(0, 0, 1), top or m)

    def dot(self, x, y, z, m, shade=0, near=.2):
        """one dot of the finished picture, if it can be seen"""
        self.stamps.append((V(x, y, z), C[m] + shade, near))
        return self

    def line(self, a, b, m, shade=0, near=.2):
        a, b = V(*a), V(*b)
        k = int(max(abs(((b - a)[0] - (b - a)[1]) * PX), abs((b - a)[0] + (b - a)[1]) * PY + abs((b - a)[2]) * PZ)) + 1
        for i in range(k + 1):
            self.dot(*(a + (b - a) * i / k), m, shade, near)
        return self

    def turn(self, R, at=(0, 0, 0)):
        o = V(*at)
        self.p = [(p - o) @ R.T + o for p in self.p]
        self.n = [n @ R.T for n in self.n]
        self.stamps = [((p - o) @ R.T + o, c, q) for p, c, q in self.stamps]
        return self

    def move(self, *v):
        self.p = [p + V(*v) for p in self.p]
        self.stamps = [(p + V(*v), c, q) for p, c, q in self.stamps]
        return self

    def swap(self):
        """turned so that its back is to the other far wall"""
        f = lambda p: p[..., [1, 0, 2]]
        self.p, self.n = [f(p) for p in self.p], [f(np.array(n)) for n in self.n]
        self.stamps = [(f(p), c, q) for p, c, q in self.stamps]
        return self

    def scale(self, k):
        self.p = [p * k for p in self.p]
        self.stamps = [(p * k, c, q) for p, c, q in self.stamps]
        return self

    def put(self, o):
        self.p += o.p
        self.n += o.n
        self.m += o.m
        self.stamps += o.stamps
        return self

    def draw(self, ink=True, pad=3):
        """(pixels, how near each is, in 16ths of a square, and where 0, 0, 0 is)"""
        P, N, M = np.concatenate(self.p), np.concatenate(self.n), np.concatenate(self.m)
        X, Y = (P[:, 0] - P[:, 1]) * PX, (P[:, 0] + P[:, 1]) * PY - P[:, 2] * PZ
        sx = [(p[0] - p[1]) * PX for p, _, _ in self.stamps]
        sy = [(p[0] + p[1]) * PY - p[2] * PZ for p, _, _ in self.stamps]
        x0, x1 = int(math.floor(min([X.min()] + sx))) - pad, int(math.ceil(max([X.max()] + sx))) + pad
        y0, y1 = int(math.floor(min([Y.min()] + sy))) - pad, int(math.ceil(max([Y.max()] + sy))) + pad
        w, h = x1 - x0, y1 - y0
        ix, iy = ((X - x0) * SS).astype(int), ((Y - y0) * SS).astype(int)
        far = P[:, 0] + P[:, 1]
        o = np.argsort(far + P[:, 2] * .001, kind="stable")
        mat, lum, dep = np.zeros((h * SS, w * SS), int), np.zeros((h * SS, w * SS)), np.full((h * SS, w * SS), -99.)
        lit = np.clip(N @ LIGHT, -.3, 1)
        mat[iy[o], ix[o]], lum[iy[o], ix[o]], dep[iy[o], ix[o]] = M[o], lit[o], far[o]
        cut = lambda a: a.reshape(h, SS, w, SS).swapaxes(1, 2).reshape(h, w, SS * SS)
        m, l, d = cut(mat), cut(lum), cut(dep)
        full = (m > 0).sum(2) * 2 > SS * SS
        srt = np.sort(m, 2)                     # whichever there is most of
        best, run, top = srt[..., 0].copy(), np.ones((h, w), int), np.zeros((h, w), int)
        for i in range(1, SS * SS):
            same = srt[..., i] == srt[..., i - 1]
            run = np.where(same, run + 1, 1)
            better = (run > top) & (srt[..., i] > 0)
            top, best = np.where(better, run, top), np.where(better, srt[..., i], best)
        mine = m == best[..., None]
        k = np.maximum(mine.sum(2), 1)
        L, Z = (l * mine).sum(2) / k, (np.where(mine, d, 0)).sum(2) / k
        s = np.clip(np.floor(1.35 + L * 4.1), 0, 5).astype(int)
        near = np.where(full, Z, -99)           # a darker dot where something stands out before what is behind it
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            q = np.roll(near, (dy, dx), (0, 1))
            s = np.where(full & (q > -50) & (q > Z + .17), np.maximum(s - 2, 0), s)
        pic = np.where(full, best + s, 0)
        if ink:                                 # and a dark line round all of it
            edge = np.zeros((h, w), bool)
            z2 = np.full((h, w), -99.)
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                f = np.roll(full, (dy, dx), (0, 1))
                edge |= f & ~full
                z2 = np.maximum(z2, np.where(f, np.roll(Z, (dy, dx), (0, 1)), -99))
            pic, Z = np.where(edge, C["INK"] + 0, pic), np.where(edge, z2, Z)
        for (p, c, q), a, b in zip(self.stamps, sx, sy):
            i, j = int(math.floor(b - y0)), int(math.floor(a - x0))
            if 0 <= i < h and 0 <= j < w and (not full[i, j] or p[0] + p[1] > Z[i, j] - q):
                pic[i, j] = c
                Z[i, j] = max(Z[i, j], p[0] + p[1]) if full[i, j] else p[0] + p[1]
        ys, xs = np.nonzero(pic)
        a, b, c_, d_ = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        return pic[a:b, c_:d_].astype(np.uint8), np.clip(np.round(Z[a:b, c_:d_] * 16) + 32, 0, 255).astype(np.uint8), -(x0 + c_), -(y0 + a)


def rgba(pic):
    from PIL import Image
    im = Image.fromarray(pic, "P")
    im.putpalette(sum(PAL, ()))
    a = im.convert("RGBA")
    a.putalpha(Image.fromarray(np.where(pic > 0, 255, 0).astype(np.uint8)))
    return a
