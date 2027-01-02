"""The players of Route One (original): a figure of bones and padding is stood
in every position a footballer gets into, seen from sixteen sides, and painted
in few colours the way a studio would have done it in 1994. What is kept for
every dot is what it is (skin, sock, a stripe of the shirt...) and how much
light falls on it, so that any team can wear any kit.

    people.py DIR        a sheet to look at
"""
import math
import os
import sys

import numpy as np

SCALE, OVER, TILT = 18.0, 4, .36                # dots to a metre; each is made of 4 x 4; how far down we look (its sine)
SIDES, SHADES = 16, 5
W, H, FX, FY = 76, 68, 38, 54                   # the sheet one is painted on; where the ground below the body is
MATS = ("skin", "hair", "tail", "shirt", "shirt_u", "shirt_v", "shirt_uv", "sleeve", "shorts", "trim", "sock", "turn", "boot", "glove")
M = {k: i for i, k in enumerate(MATS)}
EDGE = 1                                        # palette: 0 nothing, 1 the edge, 2... MATS x SHADES
rad = math.radians


def rot(axis, a):
    c, s = math.cos(a), math.sin(a)
    return np.array({"x": ((1, 0, 0), (0, c, -s), (0, s, c)), "y": ((c, 0, s), (0, 1, 0), (-s, 0, c)), "z": ((c, -s, 0), (s, c, 0), (0, 0, 1))}[axis], float)


DENSE = [1.0]                                   # more of them, for a large picture


STOUT = 1.16                                    # nobody was thin in 1994


class Heap:
    """Points of a body: x forward, y to its left, z up, in metres."""
    def __init__(self):
        self.p, self.n, self.m = [], [], []

    def add(self, p, n, m):
        self.p.append(p), self.n.append(n), self.m.append(m if isinstance(m, np.ndarray) else np.full(len(p), m))

    def limb(self, a, b, ra, rb, mat, frame=None, flat=1.0, mats=None):
        """from a to b, padded ra to rb thick; flat: how deep it is for its width, in frame"""
        a, b = np.asarray(a, float), np.asarray(b, float)
        ra, rb = ra * STOUT, rb * STOUT
        d = b - a
        ln = max(np.linalg.norm(d), 1e-6)
        d = d / ln
        if frame is None:
            u = np.cross(d, (0, 1, 0) if abs(d[1]) < .9 else (1, 0, 0))
            u /= np.linalg.norm(u)
            v = np.cross(d, u)
        else:
            u, v = frame
        k, q = max(int((ln + ra + rb) * 190 * DENSE[0]), 6), max(int(max(ra, rb) * 560 * DENSE[0]), 14)
        t, th = np.meshgrid(np.linspace(-.5 * math.pi, 1.5 * math.pi, 1), np.linspace(0, 2 * math.pi, q, endpoint=False))
        th = th.ravel()
        ring = np.cos(th)[:, None] * u * flat + np.sin(th)[:, None] * v
        nor = np.cos(th)[:, None] * u / max(flat, .3) + np.sin(th)[:, None] * v
        nor /= np.linalg.norm(nor, axis=1)[:, None]
        P, N, T, A = [], [], [], []
        for s in np.linspace(0, 1, k):
            r = ra + (rb - ra) * s
            P.append(a + d * ln * s + ring * r), N.append(nor), T.append(np.full(q, s)), A.append(th)
        for end, c, r, sg in ((0, a, ra, -1), (1, b, rb, 1)):       # round ends
            for e in np.linspace(.12, math.pi / 2, max(int(r * 110 * DENSE[0]), 4)):
                P.append(c + ring * r * math.cos(e) + d * sg * r * math.sin(e) * min(1, .5 + flat / 2)), T.append(np.full(q, float(end))), A.append(th)
                N.append(nor * math.cos(e) + d * sg * math.sin(e))
        P, N, T, A = np.concatenate(P), np.concatenate(N), np.concatenate(T), np.concatenate(A)
        self.add(P, N, mats(P, T, A) if mats else mat)

    def ball(self, c, r, mat, squash=(1, 1, 1), R=None, mats=None):
        r *= 1 + (STOUT - 1) * .6
        n = max(int(r * r * 42000 * DENSE[0] ** 2), 60)
        i = np.arange(n) + .5
        ph, th = np.arccos(1 - 2 * i / n), math.pi * (1 + 5 ** .5) * i
        q = np.stack((np.cos(th) * np.sin(ph), np.sin(th) * np.sin(ph), np.cos(ph)), 1)
        s = np.asarray(squash, float)
        P, N = q * r * s, q / s
        N /= np.linalg.norm(N, axis=1)[:, None]
        m = mats(q) if mats else mat
        if R is not None:
            P, N = P @ R.T, N @ R.T
        self.add(P + c, N, m)


def pose(lean=6, side=0, twist=0, z=0, hip=(0, 0), knee=(8, 8), out=(4, 4), arm=(0, 0), bend=(25, 25), wide=(12, 12), head=0, look=0, toe=(0, 0), pitch=0, roll=0, lift=0, turn=0, fore=0, held=0, inward=(0, 0)):
    """Angles in degrees, (left, right): hip and arm forward are positive, lean is forward; pitch and roll turn all of it about the hips, which lift raises."""
    return dict(locals())


def body(q, keeper=False):
    h = Heap()
    thigh, shin, torso = .44, .45, .52
    root = rot("z", rad(q["turn"])) @ rot("y", rad(q["pitch"])) @ rot("x", rad(q["roll"]))
    up = root @ rot("y", rad(q["lean"])) @ rot("x", rad(q["side"]))
    chest = up @ rot("z", rad(q["twist"]))
    hips = root @ rot("z", rad(-q["twist"] * .5))
    legs, low = [], 0
    for i, s in ((0, 1), (1, -1)):
        j = hips @ np.array((0, s * .105, 0))
        L = hips @ rot("x", rad(s * q["out"][i])) @ rot("y", rad(-q["hip"][i]))
        k = j + L @ np.array((0, 0, -thigh))
        S = L @ rot("y", rad(q["knee"][i]))
        a = k + S @ np.array((0, 0, -shin))
        F = S @ rot("y", rad(q["toe"][i]))
        t = a + F @ np.array((.16, 0, -.055))
        legs.append((j, k, a, t, F, L))
        low = min(low, a[2] - .075, t[2] - .035)
    o = np.array((q["fore"], 0, -low + q["lift"]))
    if q["z"]:
        o[2] = q["z"]
    hipw = o
    neck = o + up @ np.array((0, 0, torso + .02))
    for i, (j, k, a, t, F, L) in enumerate(legs):
        j, k, a, t = j + o, k + o, a + o, t + o
        mid = j + (k - j) * .66
        h.limb(j, mid, .118, .128, M["shorts"], mats=lambda P, T, A, b=mid, c=j: np.where(T > .86, M["trim"], M["shorts"]))
        h.limb(j + (k - j) * .55, k, .088, .066, M["skin"])
        h.limb(k, a, .066, .048, M["sock"], mats=lambda P, T, A: np.where(T < .1, M["skin"], np.where(T < .27, M["turn"], M["sock"])))
        h.limb(a, a + (k - a) * .45, .056, .07, M["sock"])      # the calf
        heel = a + F @ np.array((-.045, 0, -.03))
        h.limb(heel, t, .052, .044, M["boot"])
    fr = (chest @ np.array((1., 0, 0)), chest @ np.array((0, 1., 0)))

    def shirt(P, T, A):
        loc = (P - hipw) @ chest
        u = np.floor((loc[:, 1] + .40) / .082).astype(int) & 1
        v = np.floor((loc[:, 2] + .3) / .115).astype(int) & 1
        return M["shirt"] + u + 2 * v
    h.limb(hipw + up @ np.array((0, 0, -.02)), hipw + up @ np.array((0, 0, .1)), .165, .165, M["shorts"], fr, .74)
    h.limb(hipw + up @ np.array((0, 0, .1)), hipw + up @ np.array((0, 0, torso - .1)), .168, .208, M["shirt"], fr, .7, shirt)
    h.limb(neck + up @ np.array((0, .1, -.07)), neck + up @ np.array((0, -.1, -.07)), .088, .088, M["shirt"], None, 1, shirt)
    h.limb(neck - up @ np.array((0, 0, .05)), neck + up @ np.array((.01, 0, .07)), .062, .058, M["skin"])
    hands = []
    for i, s in ((0, 1), (1, -1)):
        j = neck + chest @ np.array((0, s * .2, -.075))
        U = chest @ rot("x", rad(s * q["wide"][i])) @ rot("y", rad(-q["arm"][i]))
        e = j + U @ np.array((0, 0, -.28))
        V = U @ rot("x", rad(-s * q["inward"][i])) @ rot("y", rad(-q["bend"][i]))
        w = e + V @ np.array((0, 0, -.25))
        h.limb(j, j + (e - j) * .72, .076, .072, M["sleeve"])
        h.limb(j + (e - j) * .6, e, .05, .045, M["sleeve"] if keeper else M["skin"])
        h.limb(e, w, .046, .036, M["sleeve"] if keeper else M["skin"])
        g = w + V @ np.array((0, 0, -.045))
        h.ball(g, .062 if keeper else .05, M["glove"] if keeper else M["skin"], (1, .8, 1.1))
        hands.append(g)
    hd = up @ rot("z", rad(q["look"])) @ rot("y", rad(q["head"] - q["lean"] * .7))
    c = neck + up @ np.array((.01, 0, .07)) + hd @ np.array((.02, 0, .125))

    def face(n):                                # hair on top and behind, ears left out
        cap = (n[:, 2] > .46 + .22 * (n[:, 0] > .3)) | ((n[:, 0] < -.12) & (n[:, 2] > -.25))
        nape = (n[:, 0] < -.15) & ~cap
        return np.where(cap, M["hair"], np.where(nape, M["tail"], M["skin"]))
    h.ball(c, .142, M["skin"], (1.0, .86, 1.12), hd, face)
    h.ball(c + hd @ np.array((-.085, 0, -.14)), .075, M["tail"], (.7, 1.2, 1.1), hd)
    h.ball(c + hd @ np.array((.14, 0, -.02)), .028, M["skin"])  # a nose
    return h, hands


def cat(n):
    """Edwin, rather larger than life: he would like that"""
    h, t = Heap(), 2 * math.pi * n / 6
    run = n < 6
    z = .36 + (.05 * abs(math.sin(t)) if run else 0)
    fur, white, eye = M["shirt"], M["glove"], M["turn"]
    if run:
        h.limb((-.34, 0, z), (.3, 0, z + .02), .13, .125, fur)
        for x, s, ph in ((.27, .07, 0), (.27, -.07, .9), (-.3, .07, 3.1), (-.3, -.07, 4)):
            f = math.sin(t + ph)
            k = (x + .16 * f, s, z - .17)
            h.limb((x, s, z - .04), k, .065, .045, fur), h.limb(k, (x + .3 * f, s, max(.04, z - .33 + .12 * max(0, math.cos(t + ph)))), .042, .04, fur)
        h.limb((-.42, 0, z + .04), (-.66, 0, z + .24), .045, .04, fur), h.limb((-.66, 0, z + .24), (-.72, 0, z + .46), .04, .035, fur)
        c = np.array((.46, 0, z + .2))
    else:                                       # sits down in the middle of it all
        h.limb((-.16, 0, .16), (.08, 0, .42), .17, .12, fur)
        for s in (.07, -.07):
            h.limb((.1, s, .36), (.17, s, .04), .05, .045, fur), h.limb((-.1, s * 1.6, .1), (.12, s * 1.8, .05), .08, .05, fur)
        h.limb((-.26, 0, .07), (-.3, .34, .05), .045, .04, fur)
        c = np.array((.16, 0, .64))
    h.ball(c, .145, fur, (1, 1, .92))
    h.ball(c + (-.01, 0, -.15) if not run else c + (.02, 0, -.15), .075, white)
    for s in (1, -1):
        h.limb(c + (0, s * .085, .09), c + (-.01, s * .105, .2), .045, .012, fur)
        h.ball(c + (.115, s * .06, .03), .036, eye)
    return h


LIGHT = np.array((-.52, -.50, .69))             # on the picture: right, down, towards us
CUTS = (.06, .30, .56, .80)


def paint(h, side, scale=SCALE, size=(W, H, FX, FY), fine=None, over=OVER):
    """(indices, W x H); fine: how many shades in place of five, and then it is (what, how light)"""
    W, H, FX, FY = size
    OVER = over
    a = side * 2 * math.pi / SIDES
    c, s = math.cos(a), math.sin(a)
    p, n, m = np.concatenate(h.p), np.concatenate(h.n), np.concatenate(h.m)
    B = np.array(((c, s, 0), (s, -c, 0), (0, 0, 1)))                    # X up and to the right of the picture, Y down and to the right
    r2, e = math.sqrt(.5), math.asin(TILT)
    V = np.array(((r2, r2, 0), (-r2 * math.sin(e), r2 * math.sin(e), -math.cos(e)), (-r2 * math.cos(e), r2 * math.cos(e), math.sin(e))))
    q, k = p @ B.T @ V.T, n @ B.T @ V.T
    w, hh = W * OVER, H * OVER
    x, y = np.floor(q[:, 0] * scale * OVER + FX * OVER).astype(int), np.floor(q[:, 1] * scale * OVER + FY * OVER).astype(int)
    ok = (x >= 0) & (x < w) & (y >= 0) & (y < hh) & (k[:, 2] > -.1)
    x, y, z, m, k = x[ok], y[ok], q[ok, 2], m[ok], k[ok]
    o = np.argsort(z, kind="stable")
    at = y[o] * w + x[o]
    mat, lit = np.full(w * hh, -1), np.zeros(w * hh)
    dep = np.full(w * hh, -9.)
    mat[at], lit[at], dep[at] = m[o], (k[o] @ LIGHT), z[o]
    g = lambda v: v.reshape(H, OVER, W, OVER).transpose(0, 2, 1, 3).reshape(H, W, OVER * OVER)
    mat, lit, dep = g(mat), g(lit), g(dep)
    there = mat >= 0
    cover = there.sum(2)
    votes = np.stack([(mat == i).sum(2) for i in range(len(MATS))], 2) * np.array([1.35 if MATS[i] in ("turn", "trim", "glove") else 1. for i in range(len(MATS))])
    best = votes.argmax(2)
    light = np.where(there, lit, 0).sum(2) / np.maximum(cover, 1)
    shade = np.digitize(light, CUTS)
    solid = cover >= OVER * OVER * .42
    if fine:
        return np.where(solid, best, -1), light, np.where(there, dep, 0).sum(2) / np.maximum(cover, 1)
    d = np.where(there, dep, 0).sum(2) / np.maximum(cover, 1)
    out = np.where(solid, 2 + best * SHADES + shade, 0)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):                   # a limb in front darkens what is behind it
        near, was = np.roll(d, (dy, dx), (0, 1)), np.roll(solid, (dy, dx), (0, 1))
        dark = solid & was & (near - d > .16) & (shade > 0)
        out = np.where(dark, 2 + best * SHADES + np.maximum(shade - 2, 0), out)
    rim = np.zeros_like(solid)
    for dy, dx in ((0, 1), (1, 0), (1, 1), (0, -1), (-1, 0)):
        rim |= np.roll(solid, (dy, dx), (0, 1))
    return out.astype(np.uint8)


def strides(n, hipf, hipb, kneeup, lean, armf, elbow, bob, lower):
    out = []
    for i in range(n):
        t = 2 * math.pi * i / n
        def leg(t):
            s = math.sin(t)
            hip = (hipf + hipb) / 2 * s + (hipf - hipb) / 2
            lifting = max(0, math.cos(t))           # coming forward: the knee is bent
            return hip, lower + kneeup * lifting ** 1.2 + 14 * max(0, -math.cos(t)) * 0 + (12 if s < -.8 else 0)
        (hl, kl), (hr, kr) = leg(t), leg(t + math.pi)
        s = math.sin(t)
        out.append(pose(lean=lean, twist=-9 * s, hip=(hl, hr), knee=(kl, kr), out=(2, 2), arm=(-armf * s - 4, armf * s - 4), bend=(elbow + 18 * max(0, -s), elbow + 18 * max(0, s)), wide=(10, 10),
                        toe=(25 * max(0, -s), 25 * max(0, s)), lift=bob * abs(math.cos(t)), inward=(14, 14)))
    return out


def actions():
    """name, its positions, whether the goalkeeper's"""
    P = pose
    return [
        ("STAND", [P(3, hip=(4, -3), out=(7, 7), arm=(4, -2), bend=(18, 22)), P(5, hip=(8, 0), knee=(14, 10), out=(7, 7), arm=(6, 0), bend=(24, 28))], 0),
        ("JOG", strides(6, 26, 20, 52, 7, 26, 62, .02, 10), 0),
        ("RUN", strides(8, 52, 36, 84, 17, 48, 82, .05, 12), 0),
        ("KICK", [P(-4, twist=22, hip=(14, -38), knee=(22, 78), out=(8, 10), arm=(38, -30), bend=(30, 30), wide=(42, 30), toe=(0, 30)),
                  P(-9, twist=10, hip=(10, -8), knee=(24, 72), out=(8, 12), arm=(20, -24), bend=(25, 30), wide=(52, 34), toe=(0, 32)),
                  P(-8, twist=-14, hip=(4, 34), knee=(20, 16), out=(8, 6), arm=(-18, 24), bend=(25, 20), wide=(54, 40), toe=(0, 30)),
                  P(-12, twist=-26, hip=(-4, 78), knee=(14, 6), out=(8, 2), arm=(-34, 40), bend=(20, 20), wide=(50, 44), toe=(28, 30), lift=.03),
                  P(3, twist=-12, hip=(-6, 44), knee=(14, 40), out=(8, 4), arm=(-16, 20), bend=(25, 30), wide=(34, 30))], 0),
        ("SLIDE", [P(-34, hip=(18, 62), knee=(70, 20), out=(8, 4), arm=(-30, -36), bend=(20, 15), wide=(30, 26), lift=-.08),
                   P(-58, hip=(38, 84), knee=(112, 4), out=(26, 2), arm=(-44, -58), bend=(10, 10), wide=(34, 20), z=.17, toe=(0, 12)),
                   P(-64, hip=(44, 80), knee=(118, 10), out=(28, 4), arm=(-40, -62), bend=(12, 10), wide=(40, 20), z=.16, toe=(0, 14))], 0),
        ("HEAD", [P(14, hip=(34, 24), knee=(62, 50), arm=(-36, -36), bend=(40, 40), wide=(20, 20)),
                  P(-16, hip=(-14, -22), knee=(36, 58), arm=(30, 30), bend=(70, 70), wide=(48, 48), head=-14, lift=.34, toe=(35, 35)),
                  P(30, hip=(30, 16), knee=(24, 40), arm=(-30, -34), bend=(40, 40), wide=(44, 44), head=26, lift=.40, toe=(35, 35))], 0),
        ("THROW", [P(-10, hip=(16, -14), knee=(16, 20), arm=(168, 168), bend=(58, 58), wide=(4, 4), inward=(22, 22), held=1),
                   P(-18, hip=(18, -18), knee=(20, 20), arm=(186, 186), bend=(78, 78), wide=(4, 4), inward=(22, 22), held=1),
                   P(20, hip=(18, -24), knee=(14, 26), arm=(118, 118), bend=(12, 12), wide=(8, 8), toe=(0, 30))], 0),
        ("FALL", [P(40, hip=(40, -34), knee=(50, 60), arm=(70, 60), bend=(30, 30), wide=(36, 40), lift=.02),
                  P(0, pitch=72, hip=(10, -14), knee=(30, 46), arm=(150, 120), bend=(20, 30), wide=(30, 40), z=.34, head=-20),
                  P(0, pitch=88, hip=(4, 14), knee=(16, 60), arm=(140, 60), bend=(40, 70), wide=(40, 50), z=.15, head=-24, out=(12, 20)),
                  P(38, hip=(78, 10), knee=(96, 104), arm=(30, 40), bend=(20, 30), wide=(16, 20), head=-10)], 0),
        ("HURT", [P(0, roll=84, hip=(82, 70), knee=(110, 96), arm=(70, 80), bend=(50, 60), z=.17, head=20), P(0, roll=78, hip=(70, 58), knee=(100, 110), arm=(80, 70), bend=(64, 50), z=.17, head=26)], 0),
        ("CHEER", [P(-6, hip=(40, -24), knee=(60, 50), arm=(160, 160), bend=(8, 8), wide=(22, 22), head=-10, lift=.05),
                   P(-6, hip=(-24, 40), knee=(50, 60), arm=(164, 164), bend=(14, 14), wide=(30, 30), head=-10, lift=.05),
                   P(-8, hip=(-10, -16), knee=(60, 70), arm=(172, 150), bend=(6, 6), wide=(20, 10), head=-12, lift=.36, toe=(30, 30)),
                   P(-16, hip=(4, -4), knee=(116, 116), out=(14, 14), arm=(100, 100), bend=(6, 6), wide=(70, 70), head=-18, z=.5)], 0),
        ("PLANE", [P(12, side=-16, hip=(50, -30), knee=(30, 84), arm=(0, 0), bend=(0, 0), wide=(92, 92), lift=.03), P(12, side=16, hip=(-30, 50), knee=(84, 30), arm=(0, 0), bend=(0, 0), wide=(92, 92), lift=.03)], 0),
        ("SAD", [P(16, hip=(4, -4), out=(8, 8), arm=(150, 150), bend=(132, 132), wide=(40, 40), inward=(30, 30), head=22)], 0),
        ("OVERHEAD", [P(-30, hip=(40, 10), knee=(60, 30), arm=(50, 50), bend=(20, 20), wide=(40, 40), lift=.15),
                      P(0, pitch=-70, hip=(74, 10), knee=(60, 40), arm=(-30, -20), bend=(10, 10), wide=(60, 60), z=1.0, head=20),
                      P(0, pitch=-96, hip=(20, 96), knee=(70, 4), arm=(-50, -40), bend=(10, 10), wide=(50, 50), z=1.05, head=24, toe=(0, 20)),
                      P(0, pitch=-92, hip=(46, 20), knee=(70, 60), arm=(-60, -60), bend=(10, 10), wide=(50, 50), z=.17, head=20)], 0),
        ("CARD", [P(0, hip=(4, -4), out=(7, 7), arm=(4, 172), bend=(20, 4), wide=(10, 6))], 0),
        ("KSTAND", [P(16, hip=(30, 24), knee=(46, 40), out=(16, 16), arm=(34, 34), bend=(44, 44), wide=(34, 34), head=-6), P(20, hip=(36, 30), knee=(56, 50), out=(18, 18), arm=(40, 40), bend=(40, 40), wide=(40, 40), head=-8)], 1),
        ("KRUN", strides(8, 44, 32, 74, 14, 42, 80, .04, 12), 1),
        ("KLEFT", [P(10, side=-34, roll=-22, hip=(20, 30), knee=(50, 34), out=(24, 4), arm=(80, 60), bend=(30, 30), wide=(70, 10), lift=.05),
                   P(0, roll=-74, hip=(4, 24), knee=(10, 44), out=(6, 6), arm=(168, 158), bend=(6, 10), wide=(4, 4), z=.78),
                   P(0, roll=-84, hip=(20, 46), knee=(40, 70), arm=(160, 146), bend=(16, 20), wide=(4, 4), z=.19)], 1),
        ("KRIGHT", [P(10, side=34, roll=22, hip=(30, 20), knee=(34, 50), out=(4, 24), arm=(60, 80), bend=(30, 30), wide=(10, 70), lift=.05),
                    P(0, roll=74, hip=(24, 4), knee=(44, 10), out=(6, 6), arm=(158, 168), bend=(10, 6), wide=(4, 4), z=.78),
                    P(0, roll=84, hip=(46, 20), knee=(70, 40), arm=(146, 160), bend=(20, 16), wide=(4, 4), z=.19)], 1),
        ("KHOLD", [P(4, hip=(6, -4), out=(6, 6), arm=(40, 40), bend=(88, 88), wide=(8, 8), inward=(34, 34), held=1)], 1),
        ("KLOW", [P(52, hip=(70, 40), knee=(96, 92), arm=(50, 50), bend=(16, 16), wide=(6, 6), inward=(14, 14), head=-20, held=1)], 1),
        ("KUP", [P(-4, hip=(20, -10), knee=(50, 30), arm=(150, 150), bend=(16, 16), wide=(8, 8), inward=(14, 14), head=-14, lift=.3, held=1)], 1),
        ("KTHROW", [P(-10, twist=30, hip=(30, -20), knee=(30, 20), arm=(50, -60), bend=(20, 20), wide=(20, 60), held=2), P(16, twist=-26, hip=(40, -30), knee=(30, 30), arm=(-20, 130), bend=(20, 8), wide=(20, 14))], 1),
        ("KWOB", [P(12, side=-9, hip=(34, 20), knee=(58, 34), out=(30, -20), arm=(70, 30), bend=(30, 50), wide=(80, 40), head=-6, look=18),
                  P(10, hip=(40, 40), knee=(74, 74), out=(-18, -18), arm=(50, 50), bend=(40, 40), wide=(66, 66), head=-8),
                  P(12, side=9, hip=(20, 34), knee=(34, 58), out=(-20, 30), arm=(30, 70), bend=(50, 30), wide=(40, 80), head=-6, look=-18),
                  P(8, hip=(46, 46), knee=(80, 80), out=(34, 34), arm=(60, 60), bend=(30, 30), wide=(84, 84), head=-8, lift=-.02)], 1),
    ]


def nine(c):                                    # eight steps of each colour, and no more: it was all there was
    return tuple(int(round(max(0, min(255, v)) / 255 * 7) * 255 // 7) for v in c)


def ramp(c):
    """five shades, of three tones"""
    c = np.array(c, float)
    light = 255 - (255 - c) * .45 if c.max() > 90 else c + 50
    return [nine(v) for v in (c * .42, c * .68, c, c, light)]


def kit(shirt, other=None, how="", sleeve=None, shorts=(20, 20, 24), trim=None, sock=None, turn=None, skin=(236, 166, 84), hair=(36, 20, 10), tail=None, glove=(240, 240, 240), boot=(36, 34, 40)):
    other = other or shirt
    a = {"shirt": shirt, "shirt_u": other if "u" in how else shirt, "shirt_v": other if "v" in how else shirt}
    a["shirt_uv"] = other if how in ("u", "v") else shirt
    a.update(skin=skin, hair=hair, tail=tail or skin, sleeve=sleeve or shirt, shorts=shorts, trim=trim or shorts, sock=sock or shirt, turn=turn or other, boot=boot, glove=glove)
    pal = [(255, 0, 255), (0, 0, 0)]
    for k in MATS:
        pal += ramp(a[k])
    return np.array(pal, np.uint8)


if __name__ == "__main__":
    from PIL import Image
    kits = [kit((236, 236, 240), (28, 28, 34), "u", shorts=(28, 28, 34), sock=(28, 28, 34), turn=(236, 236, 240)), kit((250, 212, 40), (20, 120, 70), sleeve=(250, 212, 40), shorts=(40, 80, 190), sock=(240, 240, 240), skin=(120, 74, 48), hair=(24, 18, 16)),
            kit((210, 40, 44), (255, 255, 255), "v", shorts=(240, 240, 240), hair=(210, 170, 80), tail=(210, 170, 80))]
    acts = actions()
    rows = []
    for a, (name, ps, k) in enumerate(acts):
        for i, p in enumerate(ps):
            if len(sys.argv) > 2 and name not in sys.argv[2:]:
                continue
            b, _ = body(p, k)
            pal = kits[a % 3]
            row = np.concatenate([pal[paint(b, s)] for s in range(0, 16, 2)], 1)
            rows.append(row)
    im = np.concatenate(rows)
    im[(im == (255, 0, 255)).all(2)] = (76, 138, 62)
    Image.fromarray(im).save(os.path.join(sys.argv[1], "people.png"))
    print(im.shape)
