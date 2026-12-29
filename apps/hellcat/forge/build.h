/*
 * The forge, second part (original): a place is hollowed out of solid stone,
 * its faces are gathered into rectangles, and the light is worked out: every
 * lamp with its shadows, then what the walls hand on to each other.
 */
static struct place P;
static uint8_t lux[LUX];
static int nlux;
static float albedo[X_COUNT][3];
static int wall_ = X_BRICK, floor_ = X_FLAGS, roof_ = X_BEAMS;
static void use(int w, int f, int c) { wall_ = w, floor_ = f, roof_ = c; }
static bool inside(int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x < MX && y < MY && z < MZ; }
static unsigned at(int x, int y, int z) { return inside(x, y, z) ? P.vox[VOX(x, y, z)] : X_ROCK + 1; }
static void setv(int x, int y, int z, int t, int shape_) { if (inside(x, y, z)) P.vox[VOX(x, y, z)] = (uint16_t)(t < 0 ? 0 : (t + 1) | shape_ << 8); }
static void dress(int x, int y, int z, int t) { unsigned v = at(x, y, z); if (inside(x, y, z) && V_MAT(v)) setv(x, y, z, t, V_SHAPE(v)); }
/* from x0, z0 to x1, z1 (not counting it), y0 to y1 in half metres: made hollow, and its walls, floor and roof dressed.
 * Two rooms in one: what is hollow already stays hollow. */
static void room(int x0, int z0, int x1, int z1, int y0, int y1)
{
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) setv(x, y, z, -1, 0);
    for (int y = y0; y < y1; y++) {
        for (int z = z0; z < z1; z++) dress(x0 - 1, y, z, wall_), dress(x1, y, z, wall_);
        for (int x = x0; x < x1; x++) dress(x, y, z0 - 1, wall_), dress(x, y, z1, wall_);
    }
    for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) dress(x, y0 - 1, z, floor_), dress(x, y1, z, roof_);
}
static void solid(int x0, int z0, int x1, int z1, int y0, int y1, int t) { for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) setv(x, y, z, t, 0); }
static void hole(int x0, int z0, int x1, int z1, int y0, int y1) { solid(x0, z0, x1, z1, y0, y1, -1); }
static void corner(int x, int z, int y0, int y1, int shape_, int t) { for (int y = y0; y < y1; y++) setv(x, y, z, t, shape_); }
/* a room without its corners: n metres are cut off each */
static void hall(int x0, int z0, int x1, int z1, int y0, int y1, int n)
{
    room(x0, z0, x1, z1, y0, y1);
    for (int i = 0; i < n; i++) for (int k = 0; k < n - i; k++) {
        bool edge = k == n - i - 1;
        corner(x0 + k, z0 + i, y0, y1, edge ? SH_SW : 0, wall_), corner(x1 - 1 - k, z0 + i, y0, y1, edge ? SH_SE : 0, wall_);
        corner(x0 + k, z1 - 1 - i, y0, y1, edge ? SH_NW : 0, wall_), corner(x1 - 1 - k, z1 - 1 - i, y0, y1, edge ? SH_NE : 0, wall_);
    }
}
/* a round pillar three metres across, or a thin one of two */
static void pillar(int x, int z, int y0, int y1, int t)
{
    solid(x, z, x + 3, z + 3, y0, y1, t);
    corner(x, z, y0, y1, SH_NE, t), corner(x + 2, z, y0, y1, SH_NW, t), corner(x, z + 2, y0, y1, SH_SE, t), corner(x + 2, z + 2, y0, y1, SH_SW, t);
}
static void post(int x, int z, int y0, int y1, int t) { corner(x, z, y0, y1, SH_NE, t), corner(x + 1, z, y0, y1, SH_NW, t), corner(x, z + 1, y0, y1, SH_SE, t), corner(x + 1, z + 1, y0, y1, SH_SW, t); }
/* steps going up toward the east, west, north or south, half a metre each metre; the first is y0 + 1 high */
static void steps(int x0, int z0, int x1, int z1, int y0, int way, int t)
{
    for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int k = way == 'e' ? x - x0 : way == 'w' ? x1 - 1 - x : way == 'n' ? z - z0 : z1 - 1 - z;
        solid(x, z, x + 1, z + 1, y0, y0 + k + 1, t);
    }
}
static struct lamp { float x, y, z, r, c[3]; } lamps[400];
static int nlamps;
static void lamp(float x, float z, float y, float r, unsigned c, float k)       /* y in half metres, as everywhere here */
{
    if (nlamps < 400) lamps[nlamps++] = (struct lamp){ x, y / 2, z, r, { (c >> 16 & 255) / 255.f * k, (c >> 8 & 255) / 255.f * k, (c & 255) / 255.f * k } };
}
static float ambient[3], sunc[3], sund[3], skyc[3];
static void thing(int kind, float x, float z, int y, int turn, int tag)
{
    if (P.nthing < THINGS) P.thing[P.nthing++] = (struct thing){ (int16_t)(x * 256), (int16_t)(y * 128), (int16_t)(z * 256), (uint8_t)kind, (uint8_t)turn, (uint8_t)tag, 0 };
    else fprintf(stderr, "too many things\n"), exit(1);
}
static void hard(int skill) { P.thing[P.nthing - 1].skill = (uint8_t)skill; }  /* the last one: only from this difficulty on */
static int used;
static int words(const char *s)
{
    int k = used, n = (int)strlen(s) + 1;
    if (used + n > WORDS) fprintf(stderr, "too many words\n"), exit(1);
    memcpy(P.words + used, s, (size_t)n), used += n;
    return k;
}
static void mover(int kind, int x0, int z0, int x1, int z1, int y0, int y1, int travel, int key, int tex, int tag)
{
    if (P.nmover >= MOVERS) fprintf(stderr, "too many movers\n"), exit(1);
    P.mover[P.nmover++] = (struct mover){ (int16_t)(x0 * 256), (int16_t)(y0 * 128), (int16_t)(z0 * 256), (int16_t)(x1 * 256), (int16_t)(y1 * 128), (int16_t)(z1 * 256),
        (int16_t)(travel * 128), (int16_t)(kind == MV_LIFT ? 7 : kind == MV_CRUSHER ? 4 : 10), 240, (uint8_t)kind, (uint8_t)key, (uint8_t)tex, (uint8_t)tag };
}
static void doorway(int x0, int z0, int x1, int z1, int y, int key, int tex, int tag)    /* two metres high, in a wall a metre thick */
{
    hole(x0, z0, x1, z1, y, y + 4);
    for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) dress(x, y - 1, z, X_STEEL), dress(x, y + 4, z, X_STEEL);
    for (int k = y; k < y + 4; k++) for (int z = z0 - 1; z <= z1; z++) for (int x = x0 - 1; x <= x1; x++) if ((x < x0 || x >= x1) != (z < z0 || z >= z1) && at(x, k, z) == X_ROCK + 1) dress(x, k, z, X_STEEL);
    mover(MV_DOOR, x0, z0, x1, z1, y, y + 4, 4, key, tex, tag);
    struct mover *m = &P.mover[P.nmover - 1];
    if (x1 - x0 == 1) m->x0 += 88, m->x1 -= 88; else m->z0 += 88, m->z1 -= 88;
    m->travel -= 12;
}
static void door_(int x0, int z0, int x1, int z1, int y, int key) { doorway(x0, z0, x1, z1, y, key, X_DOOR + key, 0); }
static void gate(int x0, int z0, int x1, int z1, int y, int tag) { doorway(x0, z0, x1, z1, y, 0, X_STEEL, tag); }      /* shut until its tag */
static void lift(int x0, int z0, int x1, int z1, int y, int up) { mover(MV_LIFT, x0, z0, x1, z1, y - 1, y, up, 0, X_LIFT, 0); }
static void hidden(int x0, int z0, int x1, int z1, int y0, int y1, int tex) { mover(MV_SECRET, x0, z0, x1, z1, y0, y1, y1 - y0, 0, tex, 0); }
static void trigger(int what, int x0, int z0, int x1, int z1, int y0, int y1, int tag, const char *say)
{
    if (P.ntrigger >= TRIGGERS) fprintf(stderr, "too many triggers\n"), exit(1);
    P.trigger[P.ntrigger++] = (struct trigger){ (int16_t)(x0 * 256), (int16_t)(y0 * 128), (int16_t)(z0 * 256), (int16_t)(x1 * 256), (int16_t)(y1 * 128), (int16_t)(z1 * 256), (uint8_t)what, (uint8_t)tag, (int16_t)(say ? words(say) : 0) };
}
static void secret(int x0, int z0, int x1, int z1, int y0, int y1) { trigger(TR_SECRET, x0, z0, x1, z1, y0, y1, 0, 0); }
static void tell(int x0, int z0, int x1, int z1, int y0, int y1, const char *s) { trigger(TR_WORDS, x0, z0, x1, z1, y0, y1, 0, s); }
static void finish_to(int x0, int z0, int x1, int z1, int y0, int y1, int next) { trigger(TR_EXIT, x0, z0, x1, z1, y0, y1, next + 1, 0); }
static void finish(int x0, int z0, int x1, int z1, int y0, int y1) { trigger(TR_EXIT, x0, z0, x1, z1, y0, y1, 0, 0); }
static void begin(float x, float z, int y, int turn, const char *name, const char *line)
{
    P.sx = (int16_t)(x * 256), P.sy = (int16_t)(y * 128), P.sz = (int16_t)(z * 256), P.sturn = (uint8_t)turn;
    snprintf(P.name, sizeof P.name, "%s", name), snprintf(P.line, sizeof P.line, "%s", line);
}
static void clear(void)
{
    memset(&P, 0, sizeof P), nlamps = 0, nlux = 0, used = 1, P.magic = 0x48434154, P.floors[X_LAVA + 1] = 1, P.floors[X_SLIME + 1] = 2, P.floors[X_SISAL + 1] = 4;
    for (int i = 0; i < MX * MY * MZ; i++) P.vox[i] = X_ROCK + 1;
    for (int k = 0; k < 3; k++) ambient[k] = .085f, sunc[k] = 0, skyc[k] = 0;
    sund[0] = .4f, sund[1] = .8f, sund[2] = .45f;
}

/* ---- faces ---- */
static bool touches(unsigned v, int face)                       /* does it fill that side of its cell? */
{
    if (!V_MAT(v)) return false;
    int s = V_SHAPE(v);
    if (!s || face == F_UP || face == F_DOWN) return true;
    return (face == F_W && (s == SH_SW || s == SH_NW)) || (face == F_E && (s == SH_SE || s == SH_NE)) || (face == F_S && (s == SH_SW || s == SH_SE)) || (face == F_N && (s == SH_NW || s == SH_NE));
}
static int mod64(int v) { return wrap(v, 64); }
static void surf_put(int face, int tex, int x, int y, int z, int across, int down, int tri)     /* x, y, z: v[0], in 1/256 m */
{
    if (P.nsurf >= SURFS) fprintf(stderr, "too many surfaces\n"), exit(1);
    struct surf *s = &P.surf[P.nsurf++];
    const int16_t *u = face_u[face], *v = face_v[face];
    int c[3] = { x, y, z };
    *s = (struct surf){ .n = 4, .face = (uint8_t)face, .tex = (uint8_t)tex };
    int slant = face >= F_NE, U = slant ? 181 : 128;    /* a slant has as many in one direction as in the other */
    for (int k = 0; k < 3; k++) {
        int ux = slant ? (u[k] > 0) - (u[k] < 0) : u[k] / 16384, vx = v[k] / 16384;
        int a = across, b = down;
        s->v[0][k] = (int16_t)c[k], s->v[1][k] = (int16_t)(c[k] + ux * a), s->v[2][k] = (int16_t)(c[k] + ux * a + vx * b), s->v[3][k] = (int16_t)(c[k] + vx * b);
    }
    (void)U;
    s->w = (int16_t)((slant ? across * 181 / 128 : across) / 8), s->h = (int16_t)(down / 8);
    s->lw = (uint8_t)((s->w + 15) / 16 + 1), s->lh = (uint8_t)((s->h + 15) / 16 + 1);
    int uu = face == F_E ? z : face == F_W ? -z : face == F_N ? -x : face == F_NE || face == F_NW ? -x : x;
    s->tu = (uint8_t)mod64(uu / 8), s->tv = (uint8_t)mod64(face == F_UP ? -z / 8 : face == F_DOWN ? z / 8 : -y / 8);
    if (tri) {                                          /* half of one square of a floor or roof: which corner is left */
        int keep[3], n = 0;
        for (int k = 0; k < 4; k++) {
            int e = s->v[k][0] > (s->v[0][0] + s->v[1][0]) / 2 , nn = s->v[k][2] > (s->v[0][2] + s->v[2][2]) / 2;
            int lost = tri == SH_SW ? e && nn : tri == SH_SE ? !e && nn : tri == SH_NE ? !e && !nn : e && !nn;
            if (!lost) keep[n++] = k;
        }
        int16_t was[4][3];
        memcpy(was, s->v, sizeof was);
        for (int k = 0; k < 3; k++) memcpy(s->v[k], was[keep[k]], sizeof was[0]);
        memcpy(s->v[3], was[0], sizeof was[0]), s->n = 3;       /* the last is where the picture begins, on the surface or not */
    }
}
static void faces(void)
{
    static unsigned char seen[MX * MY * MZ];
    static const int step[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (int f = 0; f < 6; f++) {
        memset(seen, 0, sizeof seen);
        int back = f ^ 1;
#define SHOWN(x, y, z) (inside(x, y, z) && !seen[VOX(x, y, z)] && V_MAT(at(x, y, z)) && inside(x + step[f][0], y + step[f][1], z + step[f][2]) && touches(at(x, y, z), f) && !touches(at(x + step[f][0], y + step[f][1], z + step[f][2]), back) && at(x, y, z) == v0)
        for (int y = 0; y < MY; y++) for (int z = 0; z < MZ; z++) for (int x = 0; x < MX; x++) {
            unsigned v0 = at(x, y, z);
            if (!SHOWN(x, y, z)) continue;
            /* along a, then along b */
            int na = 1, nb = 1, tri = (f == F_UP || f == F_DOWN) ? V_SHAPE(v0) : 0;
            int ax = f >= F_UP, az = f < F_UP, bz = f == F_UP || f == F_DOWN, by = !bz, mb = by ? 8 : 4;
            if (!tri) {
                while (na < 4 && SHOWN(x + na * ax, y, z + na * az) && ((az ? z : x) + na) % 4) na++;
                for (; nb < mb && ((by ? y : z) + nb) % mb; nb++) {
                    bool all = true;
                    for (int i = 0; i < na; i++) all = all && SHOWN(x + i * ax, y + nb * by, z + i * az + nb * bz);
                    if (!all) break;
                }
            }
            for (int j = 0; j < nb; j++) for (int i = 0; i < na; i++) seen[VOX(x + i * ax, y + j * by, z + i * az + j * bz)] = 1;
            int X0 = x * 256, X1 = (x + na) * 256, Z0 = z * 256, Z1 = (z + (az ? na : bz ? nb : 1)) * 256, Y0 = y * 128, Y1 = (y + (by ? nb : 1)) * 128, tex = (int)V_MAT(v0) - 1;
            switch (f) {
            case F_E: surf_put(f, tex, X0 + 256, Y1, Z0, Z1 - Z0, Y1 - Y0, 0); break;
            case F_W: surf_put(f, tex, X0, Y1, Z1, Z1 - Z0, Y1 - Y0, 0); break;
            case F_UP: surf_put(f, tex, X0, Y1, Z1, X1 - X0, Z1 - Z0, tri); break;
            case F_DOWN: surf_put(f, tex, X0, Y0, Z0, X1 - X0, Z1 - Z0, tri); break;
            case F_N: surf_put(f, tex, X1, Y1, Z0 + 256, X1 - X0, Y1 - Y0, 0); break;
            case F_S: surf_put(f, tex, X0, Y1, Z0, X1 - X0, Y1 - Y0, 0); break;
            }
        }
    }
    for (int y = 0; y < MY - 1; y++) for (int z = 0; z < MZ; z++) for (int x = 0; x < MX; x++) {   /* floors and roofs half hidden by something cut across */
        static const int other[5] = { 0, SH_NE, SH_NW, SH_SW, SH_SE };
        unsigned a = at(x, y, z), b = at(x, y + 1, z);
        if (!V_MAT(a) || !V_MAT(b) || V_SHAPE(a) == V_SHAPE(b)) continue;
        if (V_SHAPE(b)) surf_put(F_UP, (int)V_MAT(a) - 1, x * 256, (y + 1) * 128, z * 256 + 256, 256, 256, V_SHAPE(a) ? (int)V_SHAPE(a) : (int)other[V_SHAPE(b)]);
        if (V_SHAPE(a)) surf_put(F_DOWN, (int)V_MAT(b) - 1, x * 256, (y + 1) * 128, z * 256, 256, 256, V_SHAPE(b) ? (int)V_SHAPE(b) : (int)other[V_SHAPE(a)]);
    }
    for (int z = 0; z < MZ; z++) for (int x = 0; x < MX; x++) for (int y = 0; y < MY;) {        /* the slants */
        unsigned v = at(x, y, z);
        int s = V_MAT(v) ? V_SHAPE(v) : 0, n = 1;
        if (!s) { y++; continue; }
        while (n < 8 && (y + n) % 8 && at(x, y + n, z) == v) n++;
        int X0 = x * 256, Z0 = z * 256, top = (y + n) * 128, tex = (int)V_MAT(v) - 1;
        if (s == SH_SW) surf_put(F_NE, tex, X0 + 256, top, Z0, 256, n * 128, 0);
        if (s == SH_SE) surf_put(F_NW, tex, X0 + 256, top, Z0 + 256, 256, n * 128, 0);
        if (s == SH_NE) surf_put(F_SW, tex, X0, top, Z0 + 256, 256, n * 128, 0);
        if (s == SH_NW) surf_put(F_SE, tex, X0, top, Z0, 256, n * 128, 0);
        y += n;
    }
}

/* ---- light ---- */
static bool full_at(float x, float y, float z)
{
    int ix = (int)floorf(x), iy = (int)floorf(y * 2), iz = (int)floorf(z);
    unsigned v = at(ix, iy, iz);
    if (!V_MAT(v)) return false;
    float u = x - ix, w = z - iz;
    switch (V_SHAPE(v)) { case SH_SW: return u + w < 1; case SH_SE: return w < u; case SH_NE: return u + w > 1; case SH_NW: return w > u; }
    return true;
}
/* From o along d (length 1) for at most `far`: how far it got; what it met is in *what, 0 for nothing. */
static float march(const float o[3], const float d[3], float far, unsigned *what)
{
    float p[3] = { o[0], o[1] * 2, o[2] }, q[3] = { d[0], d[1] * 2, d[2] }, t = 0, side[3], inv[3];
    int c[3], st[3];
    for (int k = 0; k < 3; k++) c[k] = (int)floorf(p[k]), st[k] = q[k] > 0 ? 1 : -1, inv[k] = fabsf(q[k]) > 1e-6f ? fabsf(1 / q[k]) : 1e9f, side[k] = (q[k] > 0 ? c[k] + 1 - p[k] : p[k] - c[k]) * inv[k];
    *what = 0;
    while (t < far) {
        unsigned v = at(c[0], c[1], c[2]);
        float next = fminf(side[0], fminf(side[1], side[2]));
        if (V_MAT(v)) {
            if (!V_SHAPE(v)) { *what = v; return t; }
            for (int i = 0; i < 6; i++) { float s = t + (fminf(next, far) - t) * (i + .5f) / 6; if (full_at(o[0] + d[0] * s, o[1] + d[1] * s, o[2] + d[2] * s)) { *what = v; return s; } }
        }
        int k = side[0] <= side[1] && side[0] <= side[2] ? 0 : side[1] <= side[2] ? 1 : 2;
        t = side[k], side[k] += inv[k], c[k] += st[k];
    }
    return far;
}
static void direct(const float p[3], const float *n, float out[3])
{
    unsigned w;
    out[0] = out[1] = out[2] = 0;
    for (int i = 0; i < nlamps; i++) {
        const struct lamp *l = &lamps[i];
        float d[3] = { l->x - p[0], l->y - p[1], l->z - p[2] }, q = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (q > l->r * l->r) continue;
        float len = sqrtf(q) + 1e-4f, dot = n ? (d[0] * n[0] + d[1] * n[1] + d[2] * n[2]) / len : .6f;
        if (dot <= 0) continue;
        float f = 1 - q / (l->r * l->r), seen = 0;
        for (int s = 0; s < 4; s++) {                   /* a lamp is not a point: its shadows have soft edges */
            float e[3] = { d[0] + (s & 1 ? .22f : -.22f), d[1] + (s & 2 ? .16f : -.16f), d[2] + (s == 1 || s == 2 ? .22f : -.22f) }, m = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) + 1e-4f;
            for (int k = 0; k < 3; k++) e[k] /= m;
            march(p, e, m - .02f, &w), seen += !w;
        }
        f = f * f * (.35f + .65f * dot) * seen / 4;
        for (int k = 0; k < 3; k++) out[k] += l->c[k] * f;
    }
    if (sunc[0] + sunc[1] + sunc[2] > 0) {
        float dot = n ? sund[0] * n[0] + sund[1] * n[1] + sund[2] * n[2] : .6f;
        if (dot > 0) { march(p, sund, 90, &w); if (!w || V_MAT(w) == X_SKY + 1) for (int k = 0; k < 3; k++) out[k] += sunc[k] * dot; }
    }
}
static float (*cell)[4];                                /* the light in each hollow cell, handed on */
static void passed_on(const float p[3], const float *n, int rays, float out[3])
{
    static unsigned seed = 7;
    out[0] = out[1] = out[2] = 0;
    for (int i = 0; i < rays; i++) {
        float d[3], q;
        do { for (int k = 0; k < 3; k++) seed = seed * 1664525u + 1013904223u, d[k] = (seed >> 8) / 8388608.f - 1; q = d[0] * d[0] + d[1] * d[1] + d[2] * d[2]; } while (q > 1 || q < .01f);
        q = sqrtf(q);
        for (int k = 0; k < 3; k++) d[k] /= q;
        if (n) { for (int k = 0; k < 3; k++) d[k] += n[k] * 1.02f; q = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); for (int k = 0; k < 3; k++) d[k] /= q; }
        unsigned w;
        float t = march(p, d, 30, &w);
        if (!w) continue;
        int m = (int)V_MAT(w) - 1;
        if (m == X_SKY) { for (int k = 0; k < 3; k++) out[k] += skyc[k]; continue; }
        if (m == X_LAVA) { out[0] += 2.6f, out[1] += 1.0f, out[2] += .2f; continue; }
        if (m == X_SLIME) { out[0] += .35f, out[1] += .8f, out[2] += .1f; }
        t -= .06f;
        int cx = (int)floorf(p[0] + d[0] * t), cy = (int)floorf((p[1] + d[1] * t) * 2), cz = (int)floorf(p[2] + d[2] * t);
        if (inside(cx, cy, cz)) { const float *c = cell[VOX(cx, cy, cz)]; if (c[3] > 0) for (int k = 0; k < 3; k++) out[k] += c[k] / c[3] * albedo[m][k]; }
    }
    for (int k = 0; k < 3; k++) out[k] /= rays;
}
static uint8_t byte_of(float v) { v = v <= 0 ? 0 : v; v = v / (1 + v * .22f) * 128; return (uint8_t)(v > 255 ? 255 : v); }
static void bake(void)
{
    static float sum[LUX][3], pos[LUX][3];
    float m = sqrtf(sund[0] * sund[0] + sund[1] * sund[1] + sund[2] * sund[2]);
    for (int k = 0; k < 3; k++) sund[k] /= m;
    cell = calloc(MX * MY * MZ, sizeof *cell);
    nlux = 0;
    for (int i = 0; i < P.nsurf; i++) {
        struct surf *s = &P.surf[i];
        s->lux = (uint32_t)nlux * 3;
        float n[3], u[3], v[3], c[3] = { 0, 0, 0 };
        for (int k = 0; k < 3; k++) n[k] = face_n[s->face][k] / 16384.f, u[k] = face_u[s->face][k] / 16384.f, v[k] = face_v[s->face][k] / 16384.f;
        for (int j = 0; j < s->n; j++) for (int k = 0; k < 3; k++) c[k] += s->v[j][k] / 256.f / s->n;
        for (int y = 0; y < s->lh; y++) for (int x = 0; x < s->lw; x++, nlux++) {
            if ((nlux + 1) * 3 > LUX) fprintf(stderr, "too much light\n"), exit(1);
            float a = fminf(x * .5f, s->w / 32.f), b = fminf(y * .5f, s->h / 32.f), p[3];
            a = fmaxf(fminf(a, s->w / 32.f - .06f), .06f), b = fmaxf(fminf(b, s->h / 32.f - .06f), .06f);
            for (int k = 0; k < 3; k++) p[k] = s->v[0][k] / 256.f + u[k] * a + v[k] * b + n[k] * .05f;
            for (int g = 0; g < 8 && full_at(p[0], p[1], p[2]); g++) for (int k = 0; k < 3; k++) p[k] += (c[k] + n[k] * .05f - p[k]) * .2f;
            memcpy(pos[nlux], p, sizeof p), direct(p, n, sum[nlux]);
            int cx = (int)floorf(p[0]), cy = (int)floorf(p[1] * 2), cz = (int)floorf(p[2]);
            if (inside(cx, cy, cz)) { float *q = cell[VOX(cx, cy, cz)]; for (int k = 0; k < 3; k++) q[k] += sum[nlux][k] + ambient[k]; q[3]++; }
        }
    }
    static float more[LUX][3];
    for (int round = 0; round < 2; round++) {           /* twice over: a lamp round the corner, and round the next */
        int j = 0;
        float (*next)[4] = calloc(MX * MY * MZ, sizeof *next);
        for (int i = 0; i < P.nsurf; i++) {
            float n[3];
            for (int k = 0; k < 3; k++) n[k] = face_n[P.surf[i].face][k] / 16384.f;
            for (int e = j + P.surf[i].lw * P.surf[i].lh; j < e; j++) {
                passed_on(pos[j], n, round ? 40 : 16, more[j]);
                int cx = (int)floorf(pos[j][0]), cy = (int)floorf(pos[j][1] * 2), cz = (int)floorf(pos[j][2]);
                if (inside(cx, cy, cz)) { float *q = next[VOX(cx, cy, cz)]; for (int k = 0; k < 3; k++) q[k] += sum[j][k] + more[j][k] + ambient[k]; q[3]++; }
            }
        }
        if (!round) free(cell), cell = next; else free(next);
    }
    for (int i = 0, j = 0; i < P.nsurf; i++) {          /* a little smoothing within each, then out */
        int w = P.surf[i].lw, h = P.surf[i].lh;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int k = 0; k < 3; k++) {
            float a = 0, c = 0;
            for (int q = -1; q <= 1; q++) for (int p = -1; p <= 1; p++) { int X = x + p, Y = y + q; if (X >= 0 && Y >= 0 && X < w && Y < h) a += more[j + Y * w + X][k], c++; }
            lux[(j + y * w + x) * 3 + k] = byte_of(sum[j + y * w + x][k] + a / c + ambient[k]);
        }
        j += w * h;
    }
    for (int y = 0; y < MY / 4; y++) for (int z = 0; z < MZ; z++) for (int x = 0; x < MX; x++) {
        uint8_t *o = P.air[(y * MZ + z) * MX + x];
        float p[3] = { x + .5f, y * 2 + .9f, z + .5f }, a[3], b[3];
        for (int up = 0; up < 3 && full_at(p[0], p[1], p[2]); up++) p[1] += .5f;
        if (full_at(p[0], p[1], p[2])) continue;
        direct(p, 0, a), passed_on(p, 0, 24, b);
        for (int k = 0; k < 3; k++) o[k] = byte_of(a[k] + b[k] + ambient[k]);
    }
    free(cell);
    P.nlux = nlux * 3;
}
