"""The cars of The Sunday Run (original): each is a solid, made of sums, and
photographed from behind at several angles, as games did it in 1994. Then the
photographs are cut down to small pictures of few colours."""
import math

import numpy as np

V = lambda *a: np.array(a, np.float32)
AA = 3


def norm(a):
    return a / (np.linalg.norm(a, axis=-1, keepdims=True) + 1e-9)


def smin(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def ell(p, c, r):
    r = V(*r)
    q = (p - V(*c)) / r
    k = np.linalg.norm(q, axis=-1)
    g = np.linalg.norm(q / r, axis=-1) + 1e-6
    return k * (k - 1) / g


def rbox(p, c, b, r):
    q = np.abs(p - V(*c)) - (V(*b) - r)
    return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r


def cyl(p, c, r, h, ax, e=.01):                 # round about an axis
    q = p - V(*c)
    o = [i for i in range(3) if i != ax]
    d = np.stack([np.hypot(q[..., o[0]], q[..., o[1]]) - r + e, np.abs(q[..., ax]) - h + e], -1)
    return np.linalg.norm(np.maximum(d, 0), axis=-1) + np.minimum(d.max(-1), 0) - e


def ring(p, c, R, r, ax):
    q = p - V(*c)
    o = [i for i in range(3) if i != ax]
    return np.hypot(np.hypot(q[..., o[0]], q[..., o[1]]) - R, q[..., ax]) - r


def stick(p, a, b, r):
    a, b = V(*a), V(*b)
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - r


# what a thing is made of: colour, shine (of the sky in it), gloss, light of its own
PAINT, CHROME, TYRE, DARK, LEATHER, LAMP, SKIN, CLOTH, SCARF, CAT, SPOT, GLASS, EYE, WHITE, PAINT2, PLATE, HUB = range(17)
STUFF = {
    CHROME: ((.62, .66, .74), .85, 90, 0), TYRE: ((.055, .055, .075), .04, 12, 0), DARK: ((.05, .04, .07), .05, 20, 0),
    LEATHER: ((.50, .27, .13), .08, 24, 0), LAMP: ((.62, .02, .03), .35, 60, .2), SKIN: ((.88, .60, .45), .04, 16, 0),
    CLOTH: ((.30, .32, .36), .02, 8, 0), SCARF: ((.95, .84, .62), .03, 10, 0), CAT: ((.045, .045, .07), .20, 22, 0),
    SPOT: ((.95, .95, .95), .05, 10, 0), GLASS: ((.35, .45, .55), .75, 120, 0), EYE: ((.9, .8, .1), .1, 50, .2),
    WHITE: ((.93, .92, .88), .15, 40, 0), PLATE: ((.92, .78, .2), .1, 20, .05), HUB: ((.55, .57, .62), .6, 60, 0),
}


def wheels(d, p, w, f, b, r, t):
    m = p * V(-1, 1, 1)
    q = np.where(p[..., :1] < 0, m, p)
    for z in (f, b):
        d(TYRE, smin(cyl(q, (w, r, z), r, t, 0, .05), cyl(q, (w, r, z), r - .03, t + .01, 0, .05), .02))
        d(HUB, cyl(q, (w + t - .02, r, z), r * .6, .04, 0))
    return q


def roadster(p, lean=0, cat=True):              # the Sunday car: 1962, or thereabouts; nobody's in particular
    out = []
    d = lambda m, v: out.append((m, v))
    q = wheels(d, p, .66, 1.25, -1.2, .335, .115)
    # the body: a long low shape, its haunches over the wheels
    b = ell(q, (0, .50, .1), (.74, .33, 2.12))
    b = smin(b, rbox(q, (0, .47, -.1), (.66, .2, 1.7), .17), .16)
    b = smin(b, ell(q, (.56, .55, -1.16), (.29, .33, .84)), .11)
    b = smin(b, ell(q, (.54, .53, 1.22), (.27, .32, .95)), .12)
    b = smin(b, ell(q, (0, .60, -1.35), (.52, .24, .78)), .15)          # the boot
    for z in (1.25, -1.2):                                              # arches
        b = np.maximum(b, -cyl(q, (.9, .335, z), .40, .32, 0, .02))
    b = np.maximum(b, -rbox(q, (0, .93, -.16), (.50, .28, .50), .14))   # where one sits
    b = np.maximum(b, .25 - p[..., 1])
    tail = lambda x, y: -1.93 + .32 * x * x + .22 * np.maximum(y - .5, 0)   # cut off short behind, a little round
    b = -smin(-b, q[..., 2] - tail(q[..., 0], q[..., 1]), .09)
    d(PAINT, np.maximum(b, -(np.abs(rbox(q, (0, .62, -1.62), (.40, .5, .42), .16)) - .006)))    # the lid of the boot, by its shut line
    d(LEATHER, rbox(q, (.25, .60, -.40), (.19, .28, .10), .09))
    d(DARK, rbox(q, (0, .46, -.1), (.50, .1, .5), .05))
    d(CHROME, np.minimum(ell(q, (.47, .385, -1.90), (.21, .042, .09)), stick(q, (.28, .385, -1.95), (.70, .395, -1.74), .034)))    # bumpers
    for x, y, r in ((.53, .60, .098), (.295, .595, .074)):              # four round lamps, each in its ring
        z = tail(x, y)
        d(LAMP, ell(q, (x, y, z), (r, r, .07)))
        d(CHROME, cyl(q, (x, y, z + .03), r + .022, .045, 2, .012))
    d(CHROME, np.maximum(cyl(q, (.33, .26, -1.95), .052, .2, 2, .01), -cyl(q, (.33, .26, -2.2), .036, .2, 2, .004)))
    d(CHROME, np.maximum(ring(p, (.25, .86, -.56), .15, .016, 2), .82 - p[..., 1]))
    d(PLATE, rbox(q, (0, .46, -1.94), (.19, .058, .03), .01))
    # the windscreen
    s = np.abs(ell(q, (0, .72, .1), (.64, .42, .48))) - .012
    s = np.maximum(np.maximum(s, .32 - p[..., 2]), .78 - p[..., 1])
    d(GLASS, s)
    d(CHROME, stick(q, (0, 1.14, .30), (.44, 1.06, .30), .016))
    d(CHROME, stick(q, (.44, 1.06, .30), (.55, .80, .36), .016))
    # somebody at the wheel, on the right, in a flat cap
    h = V(.25 + lean * .05, 0, 0)
    u = p - h
    d(CLOTH, smin(ell(u, (0, .80, -.22), (.21, .25, .14)), stick(u, (-.14, .84, -.16), (-.1, .78, .15), .06), .05))
    d(SKIN, smin(ell(u, (0, 1.16, -.20), (.098, .125, .115)), stick(u, (0, .98, -.2), (0, 1.1, -.2), .055), .03))
    d(CLOTH, smin(ell(u, (0, 1.245, -.18), (.128, .055, .15)), ell(u, (0, 1.225, -.06), (.09, .02, .1)), .03))
    fl = .05 * np.sin(u[..., 2] * 9)                                    # the scarf, in the wind
    d(SCARF, np.minimum(ring(u, (0, 1.005, -.2), .085, .035, 1), np.maximum(np.abs(u[..., 0] + .03 - fl) - .05, np.maximum(np.abs(u[..., 1] - 1.02 - .1 * np.sin(u[..., 2] * 5 + 1)) - .028, np.abs(u[..., 2] + .50) - .29))))
    if cat:                                     # and somebody who was told to stay at home
        c = p + V(.25 - lean * .03, 0, 0)
        k = np.stack([np.abs(c[..., 0]), c[..., 1], c[..., 2]], -1)
        g = smin(ell(c, (0, .82, -.24), (.13, .2, .13)), ell(c, (0, 1.06, -.22), (.115, .098, .105)), .05)
        ear = np.maximum(np.abs(k[..., 2] + .22) - .025, np.maximum(k[..., 1] - 1.13 - (k[..., 0] - .02) * 1.9, (k[..., 1] - 1.05) + (k[..., 0] - .125) * 5.5)) * .45
        g = smin(g, np.maximum(ear, 1.05 - k[..., 1]), .02)
        g = np.minimum(g, stick(c, (-.10, .74, -.34), (-.20, .98, -.40), .030))     # his tail, over the seat
        d(CAT, g)
        d(SCARF, ring(c, (0, .945, -.235), .088, .022, 1))
    return out


def saloon(p, lean=0, roof=1.38, long=1.95, boot=True):
    out = []
    d = lambda m, v: out.append((m, v))
    q = wheels(d, p, .68, 1.2, -1.15, .31, .11)
    b = rbox(q, (0, .56, 0), (.79, .30, long), .16)
    b = np.maximum(b, -cyl(q, (.9, .31, 1.2), .38, .3, 0, .02))
    b = np.maximum(b, -cyl(q, (.9, .31, -1.15), .38, .3, 0, .02))
    d(PAINT, b)
    top = rbox(q, (0, .98, -.15 if boot else -.5), (.66, roof - .98, 1.05 if boot else 1.35), .16)
    d(PAINT2, top)
    zb = -1.20 if boot else -1.85
    d(GLASS, np.maximum(rbox(q, (0, 1.07, zb + .02), (.54, .15, .05), .05), 0) - .004)
    d(GLASS, rbox(q, (.655, 1.07, -.15 if boot else -.5), (.02, .14, .8 if boot else 1.1), .015))
    d(CHROME, rbox(q, (0, .42, -long - .03), (.77, .05, .06), .04))
    d(LAMP, rbox(q, (.62, .64, -long + .01), (.10, .09, .04), .03))
    d(PLATE, rbox(p, (0, .56, -long), (.21, .055, .03), .01))
    return out


def van(p, lean=0):
    out = []
    d = lambda m, v: out.append((m, v))
    q = wheels(d, p, .74, 1.3, -1.25, .34, .12)
    d(PAINT, rbox(q, (0, .72, .1), (.86, .42, 2.05), .14))
    d(PAINT2, rbox(q, (0, 1.42, -.3), (.84, .56, 1.65), .16))
    d(DARK, rbox(q, (0, 1.1, -1.96), (.008, .78, .03), .004))
    d(GLASS, rbox(q, (.38, 1.55, -1.93), (.24, .20, .04), .04))
    d(CHROME, rbox(q, (0, .40, -2.0), (.84, .06, .08), .04))
    d(LAMP, rbox(q, (.76, .78, -1.94), (.05, .15, .04), .03))
    d(PLATE, rbox(p, (-.42, .62, -1.98), (.2, .055, .03), .01))
    return out


def warden(p, lean=0):                          # they don't roll. They hum
    out = []
    d = lambda m, v: out.append((m, v))
    q = np.where(p[..., :1] < 0, p * V(-1, 1, 1), p)
    b = ell(q, (0, .72, 0), (.98, .34, 2.1))
    b = smin(b, ell(q, (.62, .66, -.9), (.34, .22, 1.1)), .12)
    d(PAINT, b)
    d(GLASS, ell(q, (0, .92, .1), (.60, .42, 1.0)))
    d(DARK, ell(q, (0, .62, -2.0), (.70, .09, .14)))
    d(LAMP, np.minimum(ell(q, (.3, .62, -2.08), (.24, .035, .08)), ell(q, (.76, .66, -1.94), (.10, .05, .08))))
    d(CHROME, rbox(q, (0, .44, 0), (.66, .05, 1.5), .04))
    d(EYE, ell(q, (.19, 1.37, .05), (.15, .06, .09)))
    return out


SUN = norm(V(-.55, .75, -.45))


def sky(d):
    h = d[..., 1:2]
    up = np.clip(h, 0, 1) ** .6
    a = V(1.0, .80, .58) * (1 - up) + V(.26, .46, .86) * up
    a = a + np.exp(-(h - .10) ** 2 / .006) * .55
    g = V(.20, .14, .13)
    return np.where(h > 0, a, g * (1 - np.clip(-h * 2, 0, .6)))


def photo(solid, paint, paint2=None, w=120, h=72, yaw=0, lean=0, width=2.0, high=1.5, lit=False, y0=-.87, roll=0, more=None, aa=None):
    """from behind and a little above; width: metres across the picture"""
    AA = aa or 3
    W, H = w * AA, h * AA
    cy, sy = math.cos(yaw), math.sin(yaw)
    eye = V(0, 2.0, -9.0)
    look = norm(V(0, .62, 0) - eye)
    right = V(1, 0, 0)
    up = np.cross(look, right) * 1
    up = up if up[1] > 0 else -up
    jj, ii = np.mgrid[0:H, 0:W]
    px = ((ii + .5) / W - .5) * width
    py = ((H - jj - .5) / H) * (width * h / w) + y0
    at = V(0, .62, 0) + px[..., None] * right + py[..., None] * up
    rd = norm(at - eye).astype(np.float32).reshape(-1, 3)
    ro = np.broadcast_to(eye, rd.shape)
    cr, sr = math.cos(roll), math.sin(roll)

    def turn(v):
        x, y, z = v[..., 0], v[..., 1], v[..., 2]
        x, z = cy * x - sy * z, sy * x + cy * z
        return np.stack([cr * x - sr * y, sr * x + cr * y, z], -1)
    ro, rd = turn(ro), turn(rd)
    sun = turn(SUN[None])[0]

    def every(p):
        return solid(p, lean)

    def dist(p):
        return np.min([v for _, v in every(p)], 0)
    t = np.full(len(rd), 5.5, np.float32)
    live = np.arange(len(rd))
    hit = np.zeros(len(rd), bool)
    for _ in range(70):
        v = dist(ro[live] + rd[live] * t[live, None])
        t[live] += np.minimum(v * .8, .5)
        got = v < .003
        hit[live[got]] = True
        live = live[~got & (t[live] < 13.5)]
        if not len(live):
            break
    col = np.zeros((len(rd), 3), np.float32)
    ix = np.nonzero(hit)[0]
    p = ro[ix] + rd[ix] * t[ix, None]
    e = .004
    n = norm(np.stack([dist(p + V(*o) * e) - dist(p - V(*o) * e) for o in ((1, 0, 0), (0, 1, 0), (0, 0, 1))], -1))
    parts = every(p)
    which = np.argmin([v for _, v in parts], 0)
    mats = np.array([m for m, _ in parts])[which]
    stuff = dict(STUFF)
    stuff[PAINT] = (paint, .20, 70, 0)
    stuff[PAINT2] = (paint2 or paint, .30, 60, 0)
    stuff.update(more or {})
    top = max(stuff) + 1
    c, shine, gloss, own = (np.array([stuff.get(m, stuff[DARK])[k] for m in range(top)], np.float32)[mats] for k in range(4))
    # how much of the sky each place sees, and whether the sun does
    ao = np.ones(len(ix), np.float32)
    for k, s in ((.06, 1.5), (.16, .9), (.34, .5)):
        ao -= np.clip(k - dist(p + n * k), 0, 1) * s * 1.6
    ao = np.clip(ao, .15, 1)
    sh = np.ones(len(ix), np.float32)
    for s in np.linspace(.05, 1.4, 12):
        sh = np.minimum(sh, np.clip(dist(p + n * .02 + sun * s) * 9 / s + .25, 0, 1))
    lam = np.clip(n @ sun, 0, 1) * sh
    un = lambda v: np.stack([cy * v[..., 0] + sy * v[..., 2], v[..., 1], -sy * v[..., 0] + cy * v[..., 2]], -1)
    r = rd[ix] - 2 * np.sum(rd[ix] * n, -1, keepdims=True) * n
    fres = (1 - np.clip(-np.sum(rd[ix] * n, -1), 0, 1)) ** 4
    amb = sky(un(n)) * .62 + .12
    out = c * (lam[:, None] * V(1.25, 1.10, .86) + amb * ao[:, None])
    k = np.clip(shine + fres * .5 * (shine > .1), 0, 1)[:, None]
    out = out * (1 - k * .75) + sky(un(r)) * k * (.35 + .65 * ao[:, None])
    out += (np.clip(r @ sun, 0, 1) ** gloss * sh * (shine > .07))[:, None] * V(1.1, 1.0, .8)
    lamp = mats == LAMP
    out += own[:, None] * c * 1.2
    if lit:
        out[lamp] = V(1.0, .25, .16) * 1.25
    col[ix] = out
    col = np.clip(col, 0, 1.6)
    col = np.where(col > .8, .8 + (col - .8) * .35, col) ** .86
    a = hit.reshape(H, W).astype(np.float32).reshape(h, AA, w, AA).mean((1, 3))
    im = (col.reshape(H, W, 3) * hit.reshape(H, W, 1)).reshape(h, AA, w, AA, 3).mean((1, 3)) / np.maximum(a, .01)[..., None]
    return np.clip(im, 0, 1), a >= .5


if __name__ == "__main__":
    import sys
    from PIL import Image
    Z = 4
    sheet = Image.new("RGB", (4 * 130 * Z, 2 * 90 * Z), (120, 130, 150))
    todo = [(roadster, (.78, .06, .07), None, y, l) for y, l in ((0, 0), (.16, 1), (.34, 1), (-.34, -1))] + [
        (saloon, (.20, .45, .62), (.92, .9, .82), .1, 0), (van, (.85, .55, .2), (.93, .9, .8), -.1, 0), (warden, (.72, .76, .84), None, 0, 0), (warden, (.72, .76, .84), None, .3, 0)]
    for i, (s, a, b, y, l) in enumerate(todo):
        wide = s in (van, saloon, warden)
        im, m = photo(s, a, b, 130, 88, y, l, 3.1 if wide else 2.75)
        o = Image.fromarray((im * 255).astype(np.uint8)).resize((130 * Z, 88 * Z), 0)
        sheet.paste(o, (i % 4 * 130 * Z, i // 4 * 90 * Z), Image.fromarray((m * 255).astype(np.uint8)).resize((130 * Z, 88 * Z), 0))
    sheet.save(sys.argv[1])
