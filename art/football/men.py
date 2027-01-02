"""The men of Dunfermline Manager's match (original; docs/DUNFERMLINE.md): a
jointed figure, posed by arithmetic, seen from eight sides and turned into
dots. No dot has a colour of its own: it is hair, skin, shirt or boot, and
how well lit, and the program puts in whose. Writes men.bin, which is kept
beside this file because numpy is wanted to make it.
  men.py            men.bin
  men.py PICTURE    and a picture of some of them"""
import math
import os
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT, HAIR, SKIN, BOOT, SHORTS, SOCK, TOP, GLOVE, SLEEVE, SHIRT = range(1, 11)   # SHIRT + 8: with the bits of its pattern
D = math.pi / 180
LOOK = 24 * D                                   # how far above them one stands

ROOM = 700000                                   # men_raw in apps/dunfermline/pitch.h


def rx(a):                                      # body axes: x forward, y to his left, z up
    c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def ry(a):                                      # a > 0: forward and down
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rz(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def man(lean=4, twist=0, hips=((0, 0, 4), (0, 0, 4)), arms=((0, 12, 20), (0, 12, 20)), head=0, lie=None, lift=0., feet=(0, 0), bow=0):
    """hips: forward, out, knee; arms: forward, out, elbow; left first; in degrees. lie: (pitch, roll, height) of the whole of him."""
    R = np.eye(3)
    if lie:
        R = ry(lie[0] * D) @ rx(lie[1] * D)
    parts, joints = [], []
    V = lambda *v: np.array(v, float)
    P = V(0, 0, 0)
    T = ry(lean * D) @ rz(twist * D)
    chest = P + T @ V(0, 0, .40)
    parts += [("torso", P + T @ V(0, 0, .03), chest, .135, .165)]
    parts += [("pants", P + V(0, .0, .04), P + V(0, 0, -.06), .135, .15)]
    neck = chest + T @ V(.01, 0, .14)
    H = T @ ry(head * D)
    parts += [("neck", chest + T @ V(0, 0, .08), neck + H @ V(0, 0, .06), .062, .062), ("head", neck + H @ V(.015, 0, .15), H, .135, .15)]
    for s, (f, o, k), ft in ((1, hips[0], feet[0]), (-1, hips[1], feet[1])):
        L = rx(s * o * D) @ ry(-f * D)
        hip = P + V(0, s * .09, -.05)
        knee = hip + L @ V(0, 0, -.42)
        S = L @ ry(k * D)
        ankle = knee + S @ V(0, 0, -.40)
        mid = hip + (knee - hip) * .62
        parts += [("short", hip, mid, .105, .1), ("thigh", mid, knee, .072, .06), ("knee", knee, knee + (ankle - knee) * .22, .06, .058),
                  ("socktop", knee + (ankle - knee) * .24, knee + (ankle - knee) * .34, .064, .064), ("sock", knee + (ankle - knee) * .36, ankle, .062, .045)]
        toe = ankle + S @ ry(ft * D) @ V(.17, 0, -.05)
        parts += [("boot", ankle + S @ V(-.03, 0, -.035), toe, .05, .042)]
        joints += [ankle + S @ V(-.03, 0, -.085), toe + V(0, 0, -.042)]
    for s, (f, o, e) in ((1, arms[0]), (-1, arms[1])):
        A = T @ rx(s * o * D) @ ry(-f * D)
        sh = chest + T @ V(0, s * .2, .07)
        el = sh + A @ V(0, 0, -.27)
        B = A @ ry(-e * D)
        wr = el + B @ V(0, 0, -.25)
        parts += [("sleeve", sh, sh + (el - sh) * .78, .075, .066), ("arm", sh + (el - sh) * .8, el, .047, .045), ("fore", el, wr, .045, .038), ("hand", wr, wr + B @ V(0, 0, -.06), .045, .04)]
    out = []
    for p in parts:
        out.append((p[0], R @ p[1], (R @ p[2]) if p[0] != "head" else R @ H, p[3], p[4]))
    low = min((R @ j)[2] for j in joints)
    if lie:
        up = lie[2]
    else:
        up = -low + lift
    return [(n, a + V(0, 0, up), b if n == "head" else b + V(0, 0, up), r0, r1) for n, a, b, r0, r1 in out]


G = (1 + 5 ** .5) / 2


def ball(n):
    i = np.arange(n) + .5
    ph, th = np.arccos(1 - 2 * i / n), 2 * np.pi * i / G
    return np.stack([np.cos(th) * np.sin(ph), np.sin(th) * np.sin(ph), np.cos(ph)], 1)


B9, B5 = ball(2600), ball(700)
LIGHT = np.array([-.45, -.55, .75]) / np.linalg.norm([-.45, -.55, .75])          # of the screen: right, toward us, up
WHAT = dict(torso=SHIRT, pants=SHORTS, neck=SKIN, head=SKIN, short=SHORTS, thigh=SKIN, knee=SKIN, socktop=TOP, sock=SOCK, boot=BOOT, sleeve=SLEEVE, arm=SKIN, fore=SKIN, hand=GLOVE)


def dots(parts, way, size, box=(64, 56), ss=3):
    """way: 0 to 7, eighths of a turn from facing right, toward us next; size: dots to a metre"""
    R = rz(-way * 45 * D)                       # screen: x right, y away from us
    w, h = box[0] * ss, box[1] * ss
    ox, oy = w // 2, h - 14 * ss
    P, N, M = [], [], []
    for n, a, b, r0, r1 in parts:
        if n == "head":
            p = B9 * np.array([r1, r0 * .93, r1 * 1.02])
            nn = B9
            q = a + p @ b.T
            hair = (B9[:, 0] < .30 - .75 * np.maximum(0, -B9[:, 2])) & (B9[:, 2] > -.42) | (B9[:, 2] > .5)
            m = np.where(hair, HAIR, SKIN)
            P.append(q), N.append(nn @ b.T), M.append(m)
            continue
        L = np.linalg.norm(b - a)
        k = max(2, int(L * size * ss / 1.6))
        flat = .78 if n in ("torso", "pants") else 1
        ax = (b - a) / max(L, 1e-6)
        side = np.array([0, 1., 0]) - ax * ax[1]
        side = side / max(np.linalg.norm(side), 1e-6)
        fwd = np.cross(side, ax)
        for t in np.linspace(0, 1, k):
            r = r0 + (r1 - r0) * t
            u = B5 if n != "torso" else B5
            p = np.outer(u @ side, side) * r * (1.28 if n in ("torso", "pants") else 1) + np.outer(u @ fwd, fwd) * r * flat + np.outer(u @ ax, ax) * r * (.55 if n == "torso" else .5 if n in ("sleeve", "short", "sock", "socktop") else 1)
            P.append(a + (b - a) * t + p), N.append(u), M.append(np.full(len(u), WHAT[n]))
    P, N, M = np.concatenate(P) @ R.T, np.concatenate(N) @ R.T, np.concatenate(M)
    sx = np.round(ox + P[:, 0] * size * ss).astype(int)
    sy = np.round(oy - (P[:, 2] * math.cos(LOOK) + P[:, 1] * math.sin(LOOK)) * size * ss).astype(int)
    z = P[:, 1] * math.cos(LOOK) - P[:, 2] * math.sin(LOOK)     # less: nearer
    lit = np.clip((N * np.array([1, 1, 1])) @ LIGHT, -1, 1)
    sx, sy, z, M, lit = [np.concatenate([v + d if i == 0 else w_ for d in (0, 1)]) for i, (v, w_) in enumerate(((sx, None),))] + [np.concatenate([q, q]) for q in (sy, z, M, lit)]
    ok = (sx >= 0) & (sx < w) & (sy >= 0) & (sy < h)
    sx, sy, z, M, lit = sx[ok], sy[ok], z[ok], M[ok], lit[ok]
    o = np.argsort(-z, kind="stable")
    mat, lum = np.zeros((h, w), int), np.zeros((h, w))
    mat[sy[o], sx[o]], lum[sy[o], sx[o]] = M[o], lit[o]
    # small dots to large: whichever there is most of, boots and socks counting for more so that they are not lost
    H, W = box[1], box[0]
    m = mat.reshape(H, ss, W, ss).swapaxes(1, 2).reshape(H, W, ss * ss)
    l = lum.reshape(H, ss, W, ss).swapaxes(1, 2).reshape(H, W, ss * ss)
    worth = np.array([1.05, 0, 1, 1.1, 1.3, 1, 1.15, 1.5, 1.05, 1, 1])
    count = np.stack([(m == c).sum(2) * worth[c] for c in range(11)], 2)
    big = count.argmax(2)
    light = np.where(m == big[..., None], l, 0).sum(2) / np.maximum((m == big[..., None]).sum(2), 1)
    shade = np.digitize(light, [-.12, .28, .68])
    # the pattern of the shirt: across him and along him, as they lie on the screen
    t = next(p for p in parts if p[0] == "torso")
    a, b = [(R @ v) for v in (t[1], t[2])]
    a, b = [np.array([W / 2 + v[0] * size, H - 14 - (v[2] * math.cos(LOOK) + v[1] * math.sin(LOOK)) * size]) for v in (a, b)]
    along = b - a
    if np.linalg.norm(along) < .18 * size:
        along = np.array([0, -1.])
    along = along / np.linalg.norm(along)
    if abs(along[0]) < .35:
        along = np.array([along[0] * .5, math.copysign(1, along[1])])
    out = np.zeros((H, W), np.uint8)
    wide = max(1, round(size * .105))
    for y in range(H):
        for x in range(W):
            c = big[y, x]
            if c == SHIRT:
                d = np.array([x + .5, y + .5]) - a
                u, v = -d[0] * along[1] + d[1] * along[0], d @ along
                c += (int(math.floor(u / wide + .5)) & 1) | (int(math.floor(v / wide / 1.25)) & 1) << 1 | (u > 0) << 2
                band = .17 * size < v < .32 * size
                c += 8 * band
            if c:
                out[y, x] = c << 2 | shade[y, x]
    solid = out > 0
    near = np.zeros_like(solid)
    near[1:] |= solid[:-1]; near[:-1] |= solid[1:]; near[:, 1:] |= solid[:, :-1]; near[:, :-1] |= solid[:, 1:]
    out[near & ~solid] = OUT << 2
    return out


def gait(p, hip, knee, arm, lean, hop=0, up=None):      # p: 0 to 1 of two paces
    def leg(q):
        a = math.sin(2 * math.pi * q)
        swing = max(0, math.cos(2 * math.pi * (q + .06)))
        return (hip * a + hip * .22, 2, 10 + knee * swing ** 1.3 + (8 if a < 0 else 0))
    l, r = leg(p), leg(p + .5)
    s = math.sin(2 * math.pi * p)
    arms = up or ((-arm * s, 10, 45 + arm * .8), (arm * s, 10, 45 + arm * .8))
    return man(lean=lean, twist=-s * hip * .25, hips=(l, r), arms=arms, head=-lean * .7, lift=hop * abs(math.sin(2 * math.pi * p)) ** 2, feet=(25 if l[0] < 0 else -8, 25 if r[0] < 0 else -8))


def mixed(a, b, t):
    f = lambda x, y: tuple(f(i, j) for i, j in zip(x, y)) if isinstance(x, tuple) else x + (y - x) * t
    k = {**a, **b}
    base = dict(lean=4, twist=0, hips=((0, 2, 4), (0, 2, 4)), arms=((0, 12, 20), (0, 12, 20)), head=0, lift=0., feet=(0, 0))
    return {n: f(a.get(n, base.get(n)), b.get(n, base.get(n))) if n in base or (n in a and n in b) else k[n] for n in k}


def keys(n, *at):                               # n pictures through the poses given
    out = []
    for i in range(n):
        t = i * (len(at) - 1) / max(n - 1, 1)
        k = min(int(t), len(at) - 2)
        out.append(man(**mixed(at[k], at[k + 1], t - k)))
    return out


STAND = dict(lean=3, hips=((3, 5, 5), (-3, 5, 5)), arms=((4, 14, 22), (-2, 14, 22)))
READY = dict(lean=22, hips=((30, 12, 48), (30, 12, 48)), arms=((40, 35, 40), (40, 35, 40)), head=-16)
BACK = dict(lean=8, twist=-22, hips=((14, 4, 18), (-52, 6, 78)), arms=((38, 50, 20), (-45, 30, 30)), feet=(0, 30))
HIT = dict(lean=10, twist=6, hips=((-6, 4, 12), (28, 4, 18)), arms=((10, 62, 15), (-8, 40, 20)), feet=(0, 35))
THRU = dict(lean=-8, twist=24, hips=((-16, 4, 8), (74, 2, 10)), arms=((-40, 50, 20), (52, 35, 15)), head=12, feet=(20, 30))
CROUCH = dict(lean=24, hips=((38, 4, 72), (30, 4, 66)), arms=((-40, 20, 40), (-40, 20, 40)), lift=0.)
LEAP = dict(lean=-16, hips=((-14, 5, 50), (-22, 5, 62)), arms=((50, 55, 45), (50, 55, 45)), head=-14, lift=.34)
NOD = dict(lean=26, hips=((4, 5, 40), (-6, 5, 52)), arms=((-20, 60, 40), (-20, 60, 40)), head=22, lift=.38)
GLAD = dict(lean=-6, hips=((4, 8, 6), (-4, 8, 6)), arms=((168, 16, 10), (168, 16, 10)), head=-16)
GLAD2 = dict(GLAD, lift=.2, hips=((10, 8, 50), (-10, 8, 60)))
SAD = dict(lean=14, hips=((3, 6, 8), (-3, 6, 8)), arms=((150, 46, 128), (150, 46, 128)), head=26)
WING = ((0, 86, 6), (0, 86, 6))


def lying(pitch, roll, height, **k):
    return man(**dict(dict(lean=0), lie=(pitch, roll, height), **k))


POSES = [                                       # the program counts on this order
    ("stand", keys(2, STAND, dict(STAND, lean=5, arms=((6, 17, 30), (0, 17, 30))))),
    ("walk", [gait(i / 8, 22, 34, 18, 3) for i in range(8)]),
    ("jog", [gait(i / 8, 34, 72, 36, 9, .03) for i in range(8)]),
    ("run", [gait(i / 8, 50, 100, 58, 15, .07) for i in range(8)]),
    ("kick", keys(7, BACK, HIT, THRU, dict(STAND, hips=((-6, 5, 6), (30, 3, 24))))),
    ("head", keys(6, CROUCH, LEAP, NOD, dict(CROUCH, hips=((20, 4, 36), (16, 4, 30))))),
    ("slide", [lying(-38, 10, .50, lean=-6, hips=((50, 6, 30), (70, 4, 50)), arms=((-50, 40, 10), (10, 50, 20)), head=18),
               lying(-62, 14, .24, lean=8, hips=((26, 6, 6), (40, 4, 70)), arms=((-70, 30, 8), (30, 50, 30)), head=30),
               lying(-66, 12, .22, lean=14, hips=((22, 6, 4), (36, 4, 74)), arms=((-66, 34, 8), (40, 50, 30)), head=34),
               lying(-44, 6, .34, lean=22, hips=((50, 6, 70), (46, 4, 96)), arms=((-50, 30, 8), (20, 40, 40)), head=20)]),
    ("down", [man(lean=30, hips=((30, 4, 50), (-30, 4, 60)), arms=((70, 30, 30), (60, 40, 30))),
              lying(55, 0, .46, lean=8, hips=((10, 6, 40), (-10, 6, 60)), arms=((110, 30, 20), (100, 30, 20)), head=-20),
              lying(86, 30, .15, lean=6, hips=((6, 8, 40), (30, 6, 70)), arms=((120, 30, 60), (70, 20, 70)), head=-10),
              lying(-88, 20, .15, lean=14, hips=((60, 10, 100), (20, 6, 40)), arms=((60, 10, 60), (50, 10, 80)), head=20),
              lying(-88, -20, .15, lean=10, hips=((76, 10, 116), (40, 6, 70)), arms=((70, 10, 40), (60, 10, 50)), head=26),
              man(lean=40, hips=((80, 6, 120), (4, 4, 96)), arms=((60, 20, 20), (30, 30, 20)))]),
    ("dive", [man(**dict(READY, hips=((34, 4, 70), (30, 26, 40)), arms=((60, 50, 10), (60, 10, 30)))),   # to his left
              lying(0, -52, .62, lean=6, hips=((10, 4, 24), (-4, 20, 20)), arms=((166, 6, 4), (150, -6, 10))),
              lying(0, -84, .62, lean=4, hips=((4, 2, 10), (-14, 16, 34)), arms=((174, 4, 2), (168, -6, 4))),
              lying(0, -92, .34, lean=4, hips=((10, 2, 20), (-10, 14, 50)), arms=((172, 4, 2), (164, -6, 10))),
              lying(4, -90, .17, lean=10, hips=((20, 2, 40), (10, 10, 70)), arms=((150, 4, 20), (140, -6, 40)))]),
    ("ready", keys(2, READY, dict(READY, lean=26, hips=((34, 14, 58), (34, 14, 58))))),
    ("carry", [man(lean=6, hips=((6, 5, 8), (-4, 5, 8)), arms=((38, -4, 92), (38, -4, 92))), man(lean=8, hips=((8, 5, 14), (-2, 5, 12)), arms=((40, -4, 94), (40, -4, 94)))]),
    ("arms up", [gait(i / 8, 34, 72, 36, 2, .05, ((165, 20, 10), (165, 20, 10))) for i in range(8)]),
    ("glad", keys(4, CROUCH, GLAD2, GLAD2, GLAD)),
    ("wings", [gait(i / 8, 42, 86, 36, 12, .05, ((0, 84 + 14 * math.sin(i * math.pi / 4), 6), (0, 84 - 14 * math.sin(i * math.pi / 4), 6))) for i in range(8)]),
    ("knees", [lying(-14, 0, .52, lean=-10, hips=((4, 8, 104), (4, 8, 104)), arms=((20, 70, 10), (20, 70, 10)), head=-14),
               lying(-26, 0, .49, lean=-14, hips=((6, 10, 112), (6, 10, 112)), arms=((120, 50, 10), (120, 50, 10)), head=-20),
               lying(-20, 0, .50, lean=-8, hips=((6, 10, 110), (6, 10, 110)), arms=((160, 30, 10), (160, 30, 10)), head=-16)]),
    ("alas", keys(2, dict(SAD, head=8), SAD)),
    ("card", [man(lean=2, hips=((3, 5, 4), (-3, 5, 4)), arms=((2, 10, 15), (172, 8, 4)))]),
    ("flag", [man(lean=2, hips=((3, 5, 4), (-3, 5, 4)), arms=((2, 10, 15), (88, 2, 4))), man(lean=2, hips=((3, 5, 4), (-3, 5, 4)), arms=((2, 10, 15), (160, 4, 4)))]),
]
SIZES = (18.2, 13.0)                            # dots to a metre: near, and the whole pitch


def made():
    from concurrent.futures import ProcessPoolExecutor
    jobs = [(p, w, s) for s in SIZES for _, ps in POSES for p in ps for w in range(8)]
    with ProcessPoolExecutor(3) as x:
        return jobs, list(x.map(one, jobs, chunksize=24))


def one(j):
    return dots(*j)


def packed(pics):
    """How many poses and sizes; how many pictures each pose has; then for each picture where it begins, and its corner and size; then the dots"""
    heads, body = bytearray([len(POSES), len(SIZES)] + [len(p) for _, p in POSES]), bytearray()
    index = bytearray()
    for a in pics:
        ys, xs = np.nonzero(a)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        index += len(body).to_bytes(4, "little") + bytes([(x0 - 32) & 255, (y0 - 42) & 255, x1 - x0, y1 - y0])
        body += a[y0:y1, x0:x1].tobytes()
    assert len(heads + index + body) <= ROOM
    return bytes(heads + index + body).ljust(ROOM, b"\0")


if __name__ == "__main__":
    os.environ["OMP_NUM_THREADS"] = "1"
    jobs, pics = made()
    raw = packed(pics)
    open(os.path.join(HERE, "men.bin"), "wb").write(zlib.compress(raw, 9))
    print("men.bin: %d pictures, %d bytes, %d packed" % (len(pics), len(raw), os.path.getsize(os.path.join(HERE, "men.bin"))))
    if len(sys.argv) > 1:
        from PIL import Image
        C = {HAIR: (70, 45, 28), SKIN: (226, 172, 132), BOOT: (22, 22, 28), SHORTS: (30, 32, 42), SOCK: (36, 38, 48), TOP: (236, 238, 242), GLOVE: (226, 172, 132), SLEEVE: (236, 238, 242)}
        n = sum(len(p) for _, p in POSES)
        im = np.zeros((n * 44, 8 * 64, 3), np.uint8) + np.array([52, 124, 62], np.uint8)
        for i in range(n):
            for w in range(8):
                a = pics[i * 8 + w][8:52]
                for y, x in zip(*np.nonzero(a)):
                    c, sh = a[y, x] >> 2, a[y, x] & 3
                    if c == OUT:
                        v = np.array([14, 34, 20])
                    else:
                        v = np.array((236, 238, 242) if c >= SHIRT and (c - SHIRT) & 1 else (28, 30, 38) if c >= SHIRT else C[c]) * (.62, .8, 1, 1.12)[sh]
                    im[i * 44 + y, w * 64 + x] = np.clip(v, 0, 255)
        Image.fromarray(im).save(sys.argv[1])
