/*
 * The Ore Run to look at (original): the cart, what it runs on, and who else is
 * on the line. Read by scene.h, which has what it is all made of.
 */
enum { GAUGE = 118, BED = 74 };                 /* half as wide as the rails are apart; how far under a rail's top the wood is */
enum { AIR_OPEN, AIR_CAVE, AIR_MINE };          /* box.chan: what is round it */

static void strip(V a, V b, V side, int32_t w, V up, int32_t h, int tex, int n, const int *lit, const int *dim)     /* a beam from a to b: its top, and the side to be seen */
{
    V l0 = VV(a.x - side.x * w / 256, a.y, a.z - side.z * w / 256), r0 = VV(a.x + side.x * w / 256, a.y, a.z + side.z * w / 256), l1 = VV(b.x - side.x * w / 256, b.y, b.z - side.z * w / 256), r1 = VV(b.x + side.x * w / 256, b.y, b.z + side.z * w / 256);
    int32_t u[4] = { 0, 1023, 1023, 0 }, v[4] = { 0, 0, 1023 * n, 1023 * n };
    patch((V[4]){ l0, r0, r1, l1 }, u, v, 1, n, tex, DRAW_SOLID, lit, false);
    bool right = (int64_t)(eye.x - a.x) * side.x + (int64_t)(eye.z - a.z) * side.z > 0;
    V p = right ? r0 : l0, q = right ? r1 : l1;
    patch((V[4]){ p, VV(p.x, p.y - h, p.z), VV(q.x, q.y - h, q.z), q }, u, v, 1, n, tex, DRAW_SOLID, dim, false);
    (void)up;
}
static void post(V a, V b, int32_t r, int tex, uint32_t c)
{
    struct pose p = pose_at(0, 0, 0, 0, 0, 0, 256);
    stand(VV(a.x, a.y + 200, a.z)), fine = 5, plated(c, tex, 0), tube(&p, a, b, r, r * 5 / 4, 0), fine = 8;
}
static int32_t dropping(const struct world *w, const struct box *b)            /* a loose one goes when he has been */
{
    int32_t t = (w->s - b->my - 2 * b->hz - 2 * P) / CART;
    return b->phase & R_LOOSE && t > 0 ? t * t * 3 / 2 : 0;
}
static void draw_rail(const struct level *l, const struct world *w, int i)
{
    const struct box *b = &l->box[i];
    int32_t d = dropping(w, b);
    if (!b->arg || b->arg == R_GAP || d > U(40)) return;
    V a = VV(b->x >> 4, (b->top >> 4) - d, b->z >> 4), e = VV((b->x + b->mx) >> 4, ((b->top + b->rise) >> 4) - d - (d ? MIN(d, 500) : 0), (b->z + b->mz) >> 4), mid = VV((a.x + e.x) / 2, (a.y + e.y) / 2, (a.z + e.z) / 2);
    int32_t len = 2 * b->hz >> 4;
    if (!seen(mid, len + U(3))) return;
    int32_t far = to_eye(mid.x, mid.y, mid.z).z - len / 2;
    int yaw = fatan(b->mx, b->mz), pitch = fatan(b->rise, 2 * b->hz);
    V side = VV(fcos(yaw) >> 6, 0, -fsin(yaw) >> 6);
    int lit[3], dim[3], wood[3];
    light_of(0, 16384, 0, lit), light_of(side.x * 40, 6000, side.z * 40, dim);
    for (int j = 0; j < 3; j++) wood[j] = lit[j] * 3 / 4, lit[j] = lit[j] * 7 / 8;
    int n = far < U(24) ? MAX(1, cuts(len, U(5))) : 1;
    for (int s = -1; s <= 1; s += 2) {
        V o = VV(side.x * GAUGE * s / 256, 0, side.z * GAUGE * s / 256);
        strip(VV(a.x + o.x, a.y, a.z + o.z), VV(e.x + o.x, e.y, e.z + o.z), side, far < U(30) ? 17 : 26, o, 40, X_PLATE, n, lit, dim);
        if (b->chan == AIR_CAVE) continue;       /* and the long timbers they lie on */
        V k = VV(side.x * 150 * s / 256, 0, side.z * 150 * s / 256);
        strip(VV(a.x + k.x, a.y - BED - 34, a.z + k.z), VV(e.x + k.x, e.y - BED - 34, e.z + k.z), side, 34, k, 80, X_BARK, n, wood, wood);
    }
    if (far < U(52)) {                          /* sleepers */
        int many = MAX(1, len / (far < U(30) ? 400 : 800));
        stand(VV(mid.x, mid.y + 200, mid.z));
        for (int k = 0; k < many; k++) {
            int32_t f = (2 * k + 1) * 128 / many;
            uint32_t h = hash2(i, k, 3);
            struct pose p = pose_at(a.x + (e.x - a.x) * f / 256, a.y + (e.y - a.y) * f / 256 - BED + 14, a.z + (e.z - a.z) * f / 256, yaw + (int)(h % 1400) - 700, -pitch, 0, 256);
            plated(h % 5 ? 0xc89c6c : 0xa07850, X_PLANK, 0), brick(&p, 0, 0, 0, 220 + (int32_t)(h >> 8) % 40, 26, 62, 256, 256);
        }
    }
    if (b->chan == AIR_CAVE) {                   /* a floor of rock, and a wall behind it */
        int rock[3], face[3];
        light_of(0, 16384, 0, rock), light_of(-side.x * 64, 3000, -side.z * 64, face);
        int wide = 760;
        for (int s = -1; s <= 1; s += 2) {
            V q0 = VV(a.x + side.x * wide * s / 256, a.y - BED - 40, a.z + side.z * wide * s / 256), q1 = VV(e.x + side.x * wide * s / 256, e.y - BED - 40, e.z + side.z * wide * s / 256), m0 = VV(a.x, a.y - BED - 10, a.z), m1 = VV(e.x, e.y - BED - 10, e.z);
            int32_t u[4] = { 0, wide, wide, 0 }, v0 = (b->my >> 4) & 1023, v[4] = { v0, v0, v0 + len, v0 + len };
            patch((V[4]){ m0, q0, q1, m1 }, u, v, 2, n, X_ROCK, DRAW_SOLID, rock, false);
            patch((V[4]){ q0, VV(q0.x - side.x * s, q0.y - U(9), q0.z - side.z * s), VV(q1.x - side.x * s, q1.y - U(9), q1.z - side.z * s), q1 }, (int32_t[4]){ 0, U(9), U(9), 0 }, (int32_t[4]){ v0, v0, v0 + len, v0 + len }, 2, n, X_ROCK, DRAW_SOLID, face, false);
        }
        if (i % 2) {                            /* a rock or two */
            uint32_t h = hash2(i, 7, 7);
            int s = h & 1 ? 1 : -1;
            struct pose p = pose_at(mid.x + side.x * s * 640 / 256, mid.y - BED - 30, mid.z + side.z * s * 640 / 256, (int)h, 0, 0, 256);
            stand(VV(p.at.x, p.at.y + 300, p.at.z)), fine = 5, plated(0xb09088, X_ROCK, 0), egg(&p, 0, 40, 0, 170 + (int32_t)(h >> 9) % 90, 130 + (int32_t)(h >> 5) % 120, 190), fine = 8;
        }
    } else if (b->arg != R_HIGH && far < U(80)) {      /* what holds it up: two legs and a brace, down out of sight */
        V p[2], q[2];
        int32_t deep = U(20);
        for (int s = 0; s < 2; s++) p[s] = VV(a.x + side.x * (s ? 170 : -170) / 256, a.y - BED - 60, a.z + side.z * (s ? 170 : -170) / 256), q[s] = VV(a.x + side.x * (s ? 520 : -520) / 256, a.y - deep, a.z + side.z * (s ? 520 : -520) / 256);
        for (int s = 0; s < 2; s++) post(p[s], q[s], 46, X_BARK, 0xb08a64);
        if (far < U(50)) for (int k = 1; k < 4; k++) {
            int f = k * 64, g = f - 50;
            post(VV(p[0].x + (q[0].x - p[0].x) * g / 256, p[0].y + (q[0].y - p[0].y) * g / 256, p[0].z + (q[0].z - p[0].z) * g / 256), VV(p[1].x + (q[1].x - p[1].x) * f / 256, p[1].y + (q[1].y - p[1].y) * f / 256, p[1].z + (q[1].z - p[1].z) * f / 256), 26, X_BARK, 0xa07c58);
        }
    }
    if (b->chan == AIR_MINE && b->arg != R_HIGH && i % 2 == 0 && !d && far < U(80)) {       /* props, and a lamp that swings */
        /* on the far side only, and braced: it is looked at from the other */
        V foot = VV(a.x - side.x * 620 / 256, a.y - U(5), a.z - side.z * 620 / 256), head = VV(a.x - side.x * 560 / 256, a.y + 2350, a.z - side.z * 560 / 256);
        post(foot, head, 60, X_BARK, 0xc09468);
        post(VV(a.x - side.x * 570 / 256, a.y + 1750, a.z - side.z * 570 / 256), VV(a.x, a.y + 2360, a.z), 34, X_BARK, 0xb08860);
        struct pose p = pose_at(a.x, a.y + 2400, a.z, yaw, 0, 0, 256);
        stand(p.at), plated(0xc89c6c, X_PLANK, 0), brick(&p, -260, 0, 0, 440, 60, 74, 256, 256);
        struct pose q = pose_in(&p, 0, -60, 0, 0, fsin((int)now * 420 + i * 9000) >> 4, 0);
        plated(0x5c6478, X_WHITE, 60), tube(&q, VV(0, 0, 0), VV(0, -260, 0), 10, 10, 0), tube(&q, VV(0, -330, 0), VV(0, -250, 0), 90, 30, 0);
        lit_up(0xfff0b0, 300), ball(&q, 0, -350, 0, 56);
    }
    /* where it stops, two red lamps say so; and the rails hang down */
    if (i + 1 < l->nbox && l->box[i + 1].arg == R_GAP) {
        for (int s = -1; s <= 1; s += 2) {
            struct pose p = pose_at(e.x + side.x * s * 210 / 256, e.y - 60, e.z + side.z * s * 210 / 256, yaw, 0, 0, 256), r = pose_in(&p, -s * (210 - GAUGE), 50, 0, 0, 9000, 0);
            stand(p.at), plated(0x5c6478, X_WHITE, 60), tube(&p, VV(0, -60, -60), VV(0, 210, -60), 20, 16, 0);
            lit_up(0xff5040, 300), ball(&p, 0, 240, -60, 46);
            plated(0xa8b0c4, X_PLATE, 90), brick(&r, 0, -10, 120, 17, 18, 130, 256, 256);
        }
    }
}
/* The cart: a tub with a turned-over edge, four wheels, a lamp in front. */
static void draw_cart(const struct pose *p, uint32_t c, int rolled, bool lamp, int load)
{
    static const int16_t lo[4][2] = { { -120, 170 }, { 120, 170 }, { 120, -170 }, { -120, -170 } }, hi[4][2] = { { -176, 236 }, { 176, 236 }, { 176, -236 }, { -176, -236 } };
    plated(0x484e60, X_GIRDER, 40), brick(p, 0, 96, 0, 104, 22, 190, 256, 256);
    for (int s = -1; s <= 1; s += 2)
        for (int k = -1; k <= 1; k += 2) {
            struct pose a = pose_in(p, s * GAUGE, 62, k * 118, 0, rolled, 0);
            fine = 10, plated(0x9098ac, X_PLATE, 120), tube(&a, VV(-s * 14, 0, 0), VV(s * 14, 0, 0), 62, 62, 3), plated(0xffb040, X_WHITE, 90), tube(&a, VV(s * 12, 0, 0), VV(s * 24, 0, 0), 24, 18, 3), plated(0x5c6478, X_WHITE, 40), brick(&a, s * 16, 0, 0, 4, 54, 9, 256, 256), fine = 8;
        }
    for (int k = 0; k < 4; k++) {
        int m = (k + 1) & 3;
        V a = VV(hi[k][0], 330, hi[k][1]), b = VV(hi[m][0], 330, hi[m][1]), e = VV(lo[m][0], 112, lo[m][1]), f = VV(lo[k][0], 112, lo[k][1]);
        static const int16_t no[4][3] = { { 0, -4000, 15880 }, { 15880, -4000, 0 }, { 0, -4000, -15880 }, { -15880, -4000, 0 } };
        plated(c, X_RUST, 70), sheet(p, a, b, e, f, VV(no[k][0], no[k][1], no[k][2]), 0, 0, 1023, 1023);
        V i = VV(a.x * 15 / 16, 326, a.z * 15 / 16), j = VV(b.x * 15 / 16, 326, b.z * 15 / 16);
        plated(0x584840, X_RUST, 0), sheet(p, i, j, VV(e.x * 15 / 16, 126, e.z * 15 / 16), VV(f.x * 15 / 16, 126, f.z * 15 / 16), VV(-no[k][0], 8000, -no[k][2]), 0, 0, 1023, 1023);
        plated(0xffb040, X_WHITE, 120), tube(p, a, b, 20, 20, 0), ball(p, a.x, a.y, a.z, 24);
        plated(0x7c8498, X_WHITE, 90), tube(p, VV(a.x, a.y, a.z), f, 15, 15, 0);
    }
    plated(0x483c38, X_PLANK, 0), sheet(p, VV(-112, 130, 160), VV(112, 130, 160), VV(112, 130, -160), VV(-112, 130, -160), VV(0, 16384, 0), 0, 0, 1023, 1023);
    if (lamp) {
        plated(0x7c8498, X_WHITE, 120), tube(p, VV(0, 250, 214), VV(0, 250, 268), 40, 62, 1);
        lit_up(0xfff4c0, 320), globe(p, 0, 250, 262, 52, 52, 24, -16384, 16384);
    }
    for (int k = 0; k < load; k++) {            /* ore */
        uint32_t h = hash2(k, 2, 4);
        fine = 4, plated(k % 3 == 1 ? 0x70a8ff : 0xb09088, k % 3 == 1 ? X_WHITE : X_ROCK, k % 3 == 1 ? 240 : 20), egg(p, (int32_t)(h % 220) - 110, 330 + (int32_t)(h >> 9) % 50, (int32_t)(h >> 5) % 320 - 160, 88, 70, 80), fine = 8;
    }
}
static void ride_foe(const struct level *l, const struct world *w, int i, int age)
{
    const struct foedef *d = &l->foe[i];
    struct foe f = w->foe[i];
    int32_t s = f.vx, x, y, z, y1, t = f.t;
    if (d->kind == C_DRONE && !f.state) { draw_foe(d, &f, age); return; }
    if (f.state && t > 70) return;
    int yaw = (uint16_t)f.yaw, tum = 0, roll = 0, turned = (int)((int64_t)s * 10430 / (62 * 16) & 65535);
    way_at(l, s - P, &x, &y, &z), way_at(l, s + P, &x, &y1, &z);
    int pitch = fatan(y1 - y, 2 * P);           /* it faces the other way */
    x = f.x >> 4, y = f.y >> 4, z = f.z >> 4;
    if (f.state) {                              /* off the line, over and over */
        int out = i & 1 ? 1 : -1, by = t * (f.state == 1 ? 58 : 26);
        x += (int32_t)((int64_t)fcos(yaw) * by * out >> 14), z -= (int32_t)((int64_t)fsin(yaw) * by * out >> 14), y += t * (f.state == 1 ? 74 : 20) - t * t * 4;
        tum = t * 1700, roll = t * 1300 * out;
    }
    struct pose p = pose_at(x, y, z, yaw, pitch + tum, roll, 256);
    if (d->kind == C_DRONE) { f.x = x * 16, f.y = y * 16, f.z = z * 16, draw_foe(d, &f, age); return; }
    stand(VV(x, y + 200, z));
    draw_cart(&p, d->kind == C_CRAB ? 0x8890b8 : 0xb0a498, turned, d->kind == C_CRAB, d->kind == C_CRAB ? 0 : 7);
    if (d->kind == C_CRAB) {
        V q = placed(&p, 0, 190, 0);
        f.x = q.x * 16, f.y = q.y * 16, f.z = q.z * 16, f.state = 0;
        draw_foe(d, &f, age);
    }
}
static int cart_tilt(const struct level *l, const struct world *w)             /* nose up or down */
{
    int32_t x, y, z, y1;
    if (!w->ground) return MAX(-3600, MIN(3000, w->vy * 7 / 4));
    way_at(l, w->s - P, &x, &y, &z), way_at(l, w->s + P, &x, &y1, &z);
    return fatan(y1 - y, 2 * P);
}
static int track_yaw(const struct level *l, int32_t s) { int32_t x, y, z; const struct box *b = &l->box[way_at(l, s, &x, &y, &z)]; return fatan(b->mx, b->mz); }
