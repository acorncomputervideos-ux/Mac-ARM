/*
 * The forge, fourth part (original): solid shapes run together out of eggs,
 * rods and boxes, looked at from all round and written down as small pictures.
 * Metres; x is its right as one faces it, y up, z towards whom it looks at.
 */
struct part { int kind, ramp; float R[9], c[3], s[3], r, k, b; };        /* c: middle; s: size; b: as big as this at most */
static struct part part[260];
static int nparts;
static struct xf { float R[9], t[3]; } xf, xstack[8];
static int xn;
static void unit(void) { xf = (struct xf){ { 1, 0, 0, 0, 1, 0, 0, 0, 1 }, { 0, 0, 0 } }, xn = 0, nparts = 0; }
static void push(void) { xstack[xn++] = xf; }
static void pop(void) { xf = xstack[--xn]; }
static void out_(const float a[3], float o[3]) { for (int i = 0; i < 3; i++) o[i] = xf.R[i * 3] * a[0] + xf.R[i * 3 + 1] * a[1] + xf.R[i * 3 + 2] * a[2] + xf.t[i]; }
static void mul(const float *a, const float *b, float *o) { float r[9]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j]; memcpy(o, r, sizeof r); }
static void turn(char axis, float deg, float px, float py, float pz)    /* what follows is turned about that point */
{
    float a = deg * 3.14159265f / 180, s = sinf(a), c = cosf(a), p[3] = { px, py, pz }, o[3], q[3];
    float r[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
    if (axis == 'x') r[4] = c, r[5] = -s, r[7] = s, r[8] = c;
    if (axis == 'y') r[0] = c, r[2] = s, r[6] = -s, r[8] = c;
    if (axis == 'z') r[0] = c, r[1] = -s, r[3] = s, r[4] = c;
    out_(p, o), mul(xf.R, r, xf.R), out_(p, q);
    for (int i = 0; i < 3; i++) xf.t[i] += o[i] - q[i];
}
static void move(float x, float y, float z) { float p[3] = { x, y, z }, o[3]; out_(p, o), memcpy(xf.t, o, sizeof o); }
static struct part *add(int kind, int ramp, float x, float y, float z, float k)
{
    if (nparts >= 260) fprintf(stderr, "too many parts\n"), exit(1);
    struct part *q = &part[nparts++];
    float c[3] = { x, y, z };
    *q = (struct part){ .kind = kind, .ramp = ramp, .k = k }, memcpy(q->R, xf.R, sizeof q->R), out_(c, q->c);
    return q;
}
static void E(int ramp, float x, float y, float z, float rx, float ry, float rz, float k) { struct part *q = add(0, ramp, x, y, z, k); q->s[0] = rx, q->s[1] = ry, q->s[2] = rz, q->b = fmaxf(rx, fmaxf(ry, rz)); }
static void B(int ramp, float x, float y, float z, float hx, float hy, float hz, float round, float k) { struct part *q = add(2, ramp, x, y, z, k); q->s[0] = hx - round, q->s[1] = hy - round, q->s[2] = hz - round, q->r = round, q->b = sqrtf(hx * hx + hy * hy + hz * hz); }
static void K(int ramp, float x0, float y0, float z0, float x1, float y1, float z1, float r0, float r1, float k)
{
    struct part *q = add(1, ramp, x0, y0, z0, k);
    float a[3] = { x1, y1, z1 }, o[3], l = 0;
    out_(a, o);
    for (int i = 0; i < 3; i++) q->s[i] = o[i] - q->c[i], l += q->s[i] * q->s[i];
    q->r = r0, q->R[0] = r1, q->R[1] = l, q->b = sqrtf(l) + fmaxf(r0, r1);
}
static float part_at(const struct part *q, const float p[3])
{
    float d[3] = { p[0] - q->c[0], p[1] - q->c[1], p[2] - q->c[2] };
    if (q->kind == 1) {
        float t = q->R[1] > 0 ? clamp01((d[0] * q->s[0] + d[1] * q->s[1] + d[2] * q->s[2]) / q->R[1]) : 0, m = 0;
        for (int i = 0; i < 3; i++) d[i] -= q->s[i] * t, m += d[i] * d[i];
        return sqrtf(m) - (q->r + (q->R[0] - q->r) * t);
    }
    float l[3];
    for (int i = 0; i < 3; i++) l[i] = q->R[i] * d[0] + q->R[3 + i] * d[1] + q->R[6 + i] * d[2];
    if (!q->kind) {
        float a = 0, b = 0;
        for (int i = 0; i < 3; i++) { float u = l[i] / q->s[i]; a += u * u, b += u * u / (q->s[i] * q->s[i]); }
        a = sqrtf(a), b = sqrtf(b);
        return b > 1e-6f ? a * (a - 1) / b : -q->b;
    }
    float m = 0, in = -1e9f;
    for (int i = 0; i < 3; i++) { float u = fabsf(l[i]) - q->s[i]; in = fmaxf(in, u); if (u > 0) m += u * u; }
    return sqrtf(m) + fminf(in, 0) - q->r;
}
static int near_[260], nnear;
static float solid_at(const float p[3], int *ramp)
{
    float d = 1e9f, best = 1e9f;
    for (int i = 0; i < nnear; i++) {
        const struct part *q = &part[near_[i]];
        float e = part_at(q, p);
        if (e < best) best = e, *ramp = q->ramp;
        if (q->k > 0 && d < 1e8f) { float h = clamp01(.5f + .5f * (d - e) / q->k); d = d + (e - d) * h - q->k * h * (1 - h); }
        else d = fminf(d, e);
    }
    return d;
}
/* ---- colours: each ramp is eight shades, from the shadow to the shine ---- */
enum { R_NONE, R_CAT, R_WHITE, R_MOUSE, R_HOUND, R_EMBER, R_NAVY, R_BONE, R_RED, R_STEEL, R_RUBBER, R_GREEN, R_DKGREEN, R_PINK, R_EYE, R_PIGEON, R_PURPLE, R_WOOD, R_GOLD, R_BLUE, R_GOO, R_SKIN, R_COAT, R_BISCUIT, R_GLASS, R_REDGLOW, R_CARD, R_TEAL, R_FLAME, R_PAPER, R_IRON, R_LEAF, RAMPS };
static const struct { unsigned dark, mid, light; int shine; float fur, gloss; } ramps[32] = {
    [R_CAT] = { 0x08080e, 0x2a2838, 0x8884a4, 0, .16f, .25f }, [R_WHITE] = { 0x5a5870, 0xd0d0dc, 0xffffff, 0, .06f, .1f }, [R_MOUSE] = { 0x2a1c24, 0x86666a, 0xe0b8a8, 0, .14f, .1f },
    [R_HOUND] = { 0x0c0608, 0x3c2428, 0xa06858, 0, .2f, .3f }, [R_EMBER] = { 0xa02000, 0xff7010, 0xffe060, 1, .1f, 0 }, [R_NAVY] = { 0x0a0c22, 0x283468, 0x7088c8, 0, .05f, .1f },
    [R_BONE] = { 0x4a3a30, 0xc8b490, 0xfff4d8, 0, .05f, .2f }, [R_RED] = { 0x3c0610, 0xb82028, 0xff8068, 0, 0, .7f }, [R_STEEL] = { 0x20242e, 0x78849a, 0xf0f8ff, 0, 0, .9f },
    [R_RUBBER] = { 0x0c0c10, 0x34343c, 0x8c8c98, 0, 0, .4f }, [R_GREEN] = { 0x0c3010, 0x389030, 0xb8f070, 0, .1f, .5f }, [R_DKGREEN] = { 0x061c0c, 0x1c5828, 0x60a848, 0, .1f, .3f },
    [R_PINK] = { 0x5a1838, 0xe070a0, 0xffd0dc, 0, .03f, .2f }, [R_EYE] = { 0xc0a010, 0xffe838, 0xffffc0, 1, 0, 0 }, [R_PIGEON] = { 0x1c2030, 0x68748c, 0xc8d4e4, 0, .1f, .1f },
    [R_PURPLE] = { 0x201040, 0x6c3c98, 0xc890f0, 0, .1f, .5f }, [R_WOOD] = { 0x2a1408, 0x885028, 0xe0a868, 0, .12f, .2f }, [R_GOLD] = { 0x5a3000, 0xe0a020, 0xfff4a0, 0, 0, .9f },
    [R_BLUE] = { 0x1048c0, 0x40b0ff, 0xd0ffff, 1, 0, 0 }, [R_GOO] = { 0x208010, 0x60f040, 0xe8ffb0, 1, 0, 0 }, [R_SKIN] = { 0x48141c, 0xb85048, 0xffa890, 0, .04f, .3f },
    [R_COAT] = { 0x4a5468, 0xb8c4cc, 0xffffff, 0, .03f, .05f }, [R_BISCUIT] = { 0x5a2c0c, 0xd08838, 0xffe098, 0, .12f, .1f }, [R_GLASS] = { 0x6888a0, 0xe0ecf4, 0xffffff, 0, 0, 1 },
    [R_REDGLOW] = { 0xb00808, 0xff3020, 0xffc0a0, 1, 0, 0 }, [R_CARD] = { 0x44280f, 0xb08048, 0xe8c080, 0, .06f, 0 }, [R_TEAL] = { 0x08302e, 0x288880, 0x80e0d0, 0, .04f, .1f },
    [R_FLAME] = { 0xffb020, 0xfff080, 0xffffff, 1, 0, 0 }, [R_PAPER] = { 0x605040, 0xe8dcb8, 0xfffcec, 0, .04f, 0 }, [R_IRON] = { 0x141014, 0x443c44, 0xa89898, 0, .08f, .5f }, [R_LEAF] = { 0x143808, 0x509028, 0xb8e060, 0, .1f, .2f },
};
static unsigned ramp_colour(int c)
{
    int r = c >> 3; float t = (c & 7) / 7.f;
    rgb v = t < .5f ? mix(C(ramps[r].dark), C(ramps[r].mid), t * 2) : mix(C(ramps[r].mid), C(ramps[r].light), t * 2 - 1);
    return (unsigned)(v.r * 255) << 16 | (unsigned)(v.g * 255) << 8 | (unsigned)(v.b * 255);
}
/* ---- pictures ---- */
enum { PICS = 900, DOTS = 6000000 };
static struct sprite pics[PICS];
static unsigned char dots[DOTS];
static int npics, ndots;
static float burnt;                     /* how much has already gone up in embers */
/* yaw in degrees round it, 0 from the front; up: how far one looks down on it; per: dots to the metre; far: 0 flat, or how far the eye is off */
static int shoot(float yaw, float up, float per, float far)
{
    static unsigned char pic[640][640];
    float a = yaw * 3.14159265f / 180, b = up * 3.14159265f / 180;
    float R[3] = { cosf(a), 0, -sinf(a) }, F[3] = { -sinf(a) * cosf(b), -sinf(b), -cosf(a) * cosf(b) }, U[3] = { -sinf(a) * sinf(b), cosf(b), -cosf(a) * sinf(b) };
    int x0 = 640, x1 = -1, y0 = 640, y1 = -1;
    const int OX = 320, OY = 480;
    memset(pic, 0, sizeof pic);
    static float px_[260], py_[260], pr_[260];
    for (int i = 0; i < nparts; i++) {
        float m[3];
        for (int k = 0; k < 3; k++) m[k] = part[i].c[k];
        px_[i] = m[0] * R[0] + m[1] * R[1] + m[2] * R[2], py_[i] = m[0] * U[0] + m[1] * U[1] + m[2] * U[2], pr_[i] = part[i].b + part[i].k + .02f;
        float dz = m[0] * F[0] + m[1] * F[1] + m[2] * F[2];
        if (far > 0) { float s = far / fmaxf(far + dz - pr_[i], .1f), e = far / fmaxf(far + dz + pr_[i], .1f); float lo = fminf((px_[i] - pr_[i]) * s, (px_[i] - pr_[i]) * e), hi = fmaxf((px_[i] + pr_[i]) * s, (px_[i] + pr_[i]) * e), bl = fminf((py_[i] - pr_[i]) * s, (py_[i] - pr_[i]) * e), bh = fmaxf((py_[i] + pr_[i]) * s, (py_[i] + pr_[i]) * e); px_[i] = (lo + hi) / 2, py_[i] = (bl + bh) / 2, pr_[i] = fmaxf(hi - lo, bh - bl) / 2 * 1.2f; }
        x0 = (int)fminf(x0, OX + (px_[i] - pr_[i]) * per), x1 = (int)fmaxf(x1, OX + (px_[i] + pr_[i]) * per + 1), y0 = (int)fminf(y0, OY - (py_[i] + pr_[i]) * per), y1 = (int)fmaxf(y1, OY - (py_[i] - pr_[i]) * per + 1);
    }
    x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0, x1 = x1 > 639 ? 639 : x1, y1 = y1 > 639 ? 639 : y1;
    const float L[3] = { -.46f, .74f, .49f };
    int bx0 = 640, bx1 = -1, by0 = 640, by1 = -1;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float u = (x + .5f - OX) / per, v = (OY - y - .5f) / per;
        nnear = 0;
        for (int i = 0; i < nparts; i++) if (fabsf(u - px_[i]) < pr_[i] && fabsf(v - py_[i]) < pr_[i]) near_[nnear++] = i;
        if (!nnear) continue;
        float o[3], d[3], t = far > 0 ? .05f : 0;
        if (far > 0) { float m = 0; for (int k = 0; k < 3; k++) o[k] = -F[k] * far, d[k] = R[k] * u + U[k] * v + F[k] * far, m += d[k] * d[k]; m = sqrtf(m); for (int k = 0; k < 3; k++) d[k] /= m; }
        else for (int k = 0; k < 3; k++) o[k] = R[k] * u + U[k] * v - F[k] * 6, d[k] = F[k];
        int ramp = 0; bool hit = false;
        float p[3];
        for (int s = 0; s < 90 && t < 12; s++) {
            for (int k = 0; k < 3; k++) p[k] = o[k] + d[k] * t;
            float e = solid_at(p, &ramp);
            if (e < .003f) { hit = true; break; }
            t += fmaxf(e * .8f, .002f);
        }
        if (!hit) continue;
        if (burnt > 0) { float n = cloud(x * 2, y * 2, 8, 31) * .7f + h01(x, y, 5) * .3f, q = burnt * 1.15f; if (n < q * .8f + .05f) continue; if (n < q * .8f + .14f) ramp = R_EMBER; }
        float n[3], m = 0; int junk;
        for (int k = 0; k < 3; k++) { float q[3] = { p[0], p[1], p[2] }; q[k] += .006f; float e = solid_at(q, &junk); q[k] -= .012f; n[k] = e - solid_at(q, &junk), m += n[k] * n[k]; }
        m = sqrtf(m) + 1e-9f;
        float nl = 0, nv = 0, nh = 0, H[3], hm = 0, w[3] = { R[0] * L[0] + U[0] * L[1] - F[0] * L[2], R[1] * L[0] + U[1] * L[1] - F[1] * L[2], R[2] * L[0] + U[2] * L[1] - F[2] * L[2] };
        for (int k = 0; k < 3; k++) n[k] /= m, nl += n[k] * w[k], nv -= n[k] * d[k], H[k] = w[k] - d[k], hm += H[k] * H[k];
        hm = sqrtf(hm);
        for (int k = 0; k < 3; k++) nh += n[k] * H[k] / hm;
        float q[3] = { p[0] + n[0] * .06f, p[1] + n[1] * .06f, p[2] + n[2] * .06f }, ao = clamp01(solid_at(q, &junk) / .06f);
        float s = (.14f + .62f * fmaxf(nl, 0) + .10f * fmaxf(-nl, 0)) * (.45f + .55f * ao);
        if (nv < .35f) s += (.35f - nv) * .55f;                         /* a rim of light round the edge */
        s += ramps[ramp].gloss * powf(fmaxf(nh, 0), 22) * .75f;
        s += (h01(x, y / 2, 3) - .5f) * ramps[ramp].fur + (((x ^ y) & 1) ? .035f : -.035f);
        if (ramps[ramp].shine) s = .25f + nv * .6f + (h01(x, y, 9) - .5f) * .15f;
        int c = (int)(s * 8);
        pic[y][x] = (unsigned char)(ramp << 3 | (c < 0 ? 0 : c > 7 ? 7 : c));
        bx0 = x < bx0 ? x : bx0, bx1 = x > bx1 ? x : bx1, by0 = y < by0 ? y : by0, by1 = y > by1 ? y : by1;
    }
    if (npics >= PICS) fprintf(stderr, "too many pictures\n"), exit(1);
    struct sprite *s = &pics[npics];
    if (bx1 < bx0) bx0 = bx1 = OX, by0 = by1 = OY;
    *s = (struct sprite){ (int16_t)(bx1 - bx0 + 1), (int16_t)(by1 - by0 + 1), (int16_t)(OX - bx0), (int16_t)(OY - by0), (uint32_t)ndots };
    if (ndots + s->w * s->h > DOTS) fprintf(stderr, "too many dots\n"), exit(1);
    for (int y = by0; y <= by1; y++) memcpy(dots + ndots, pic[y] + bx0, (size_t)s->w), ndots += s->w;
    return npics++;
}
