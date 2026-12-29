/*
 * The forge, first part (original): what the walls and floors of Hellcat are
 * made of. Each is 64 x 64 dots, two metres: a colour and a height for each
 * dot, lit from the top left, then cut down to a few dozen colours.
 */
typedef struct { float r, g, b; } rgb;
static rgb C(unsigned v) { return (rgb){ (v >> 16 & 255) / 255.f, (v >> 8 & 255) / 255.f, (v & 255) / 255.f }; }
static rgb mix(rgb a, rgb b, float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return (rgb){ a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
static rgb scale(rgb a, float k) { return (rgb){ a.r * k, a.g * k, a.b * k }; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static unsigned hash2(int x, int y, int s) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static float h01(int x, int y, int s) { return (hash2(x, y, s) & 0xffff) / 65535.f; }
static int wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
static float smooth(float t) { return t * t * (3 - 2 * t); }
static float noise(float x, float y, int cells, int s)          /* joins itself after `cells` */
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = smooth(x - ix), fy = smooth(y - iy);
    float a = h01(wrap(ix, cells), wrap(iy, cells), s), b = h01(wrap(ix + 1, cells), wrap(iy, cells), s), c = h01(wrap(ix, cells), wrap(iy + 1, cells), s), d = h01(wrap(ix + 1, cells), wrap(iy + 1, cells), s);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
static float cloud(int x, int y, int cells, int s)               /* for a dot: 0 to 1, several sizes together */
{
    float v = 0, k = .5f, all = 0;
    for (int i = 0; i < 4 && cells <= 32; i++, cells *= 2, k *= .55f) v += k * noise(x * cells / 64.f, y * cells / 64.f, cells, s + i), all += k;
    return v / all;
}
static float cells(int x, int y, int n, int s, float *edge, int *which)          /* stones: how far to the nearest middle, and to the crack */
{
    float a = 9, b = 9, fx = x * n / 64.f, fy = y * n / 64.f;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            int cx = (int)floorf(fx) + i, cy = (int)floorf(fy) + j, wx = wrap(cx, n), wy = wrap(cy, n);
            float dx = cx + .15f + .7f * h01(wx, wy, s) - fx, dy = cy + .15f + .7f * h01(wx, wy, s + 9) - fy, d = sqrtf(dx * dx + dy * dy);
            if (d < a) b = a, a = d, *which = wy * n + wx;
            else if (d < b) b = d;
        }
    *edge = b - a;
    return a;
}
enum { X_COAL, X_BRICK, X_WHITEWASH, X_FLAGS, X_PLANKS, X_BEAMS, X_SEWER, X_SLIME, X_WATER, X_LAVA, X_BONES, X_TOMB, X_EARTH, X_VET, X_VETLINE, X_LINO, X_STEEL, X_GRATE, X_PIPES, X_DUST,
       X_BATH, X_MARBLE, X_ROCK, X_CRACKS, X_BURNT, X_WINDOW, X_SLATES, X_COBBLES, X_KENNEL, X_STRAW, X_GOLD, X_DOOR, X_DOORFISH, X_DOORMOUSE, X_DOORBIRD, X_FLAP, X_LAMP, X_SKY, X_CRATE, X_LIFT,
       X_CARPET, X_PAPER, X_PAW, X_SPIKE, X_SKULLS, X_POSTER, X_REDTILE, X_CHIMNEY, X_SISAL, X_SOFA, X_CLOCK, X_VINYL, X_COUNT };
static struct { rgb c[64][64]; float h[64][64]; unsigned char g[64][64]; } tx;
static void put(int x, int y, rgb c, float h) { x = wrap(x, 64), y = wrap(y, 64), tx.c[y][x] = c, tx.h[y][x] = h; }
static void block(int x0, int y0, int w, int h, rgb c, float high) { for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) put(x, y, c, high); }
static void round_(float cx, float cy, float rx, float ry, rgb c, float high)
{
    for (int y = (int)(cy - ry); y <= cy + ry; y++) for (int x = (int)(cx - rx); x <= cx + rx; x++) {
        float a = (x + .5f - cx) / rx, b = (y + .5f - cy) / ry;
        if (a * a + b * b <= 1) put(x, y, c, high + sqrtf(1 - a * a - b * b) * .6f);
    }
}
static void bricks(int bw, int bh, rgb a, rgb b, rgb mortar, int s, float rough)
{
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        int row = y / bh, off = row & 1 ? bw / 2 : 0, k = wrap(x + off, 64) / bw, u = wrap(x + off, bw), v = y % bh;
        float n = cloud(x, y, 8, s);
        bool gap = u == 0 || v == 0;
        rgb c = mix(a, b, h01(k, row, s) * .8f + (n - .5f) * rough);
        if (!gap && h01(k, row, s + 3) > .93f) c = scale(c, .7f);
        tx.c[y][x] = gap ? scale(mortar, .7f + .6f * n) : c, tx.h[y][x] = gap ? 0 : .7f + n * .5f - (u == 1 || v == 1 || u == bw - 1 || v == bh - 1) * .25f;
    }
}
static void planks(int pw, rgb a, rgb b, int s, bool across)
{
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        int p = across ? y : x, q = across ? x : y, k = p / pw, u = p % pw;
        float grain = noise(u * .9f + k * 7, q / 10.f + k * 3, 64, s) * .6f + noise(u * 2.f, q / 4.f, 64, s + 2) * .4f;
        int end = (int)(h01(k, 1, s) * 64);
        bool gap = u == 0 || q == end;
        tx.c[y][x] = gap ? scale(a, .35f) : mix(scale(a, .8f + .4f * h01(k, 0, s)), b, grain * .9f), tx.h[y][x] = gap ? 0 : .7f + grain * .3f;
        if (!gap && u == pw / 2 && (wrap(q - end, 64) == 3 || wrap(q - end, 64) == 60)) tx.c[y][x] = C(0x201814), tx.h[y][x] = .3f;
    }
}
static void tiles(int n, rgb a, rgb b, rgb gap, int s, float gloss)
{
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        int u = x % n, v = y % n, k = (x / n + y / n) & 1;
        float m = cloud(x, y, 4, s);
        bool e = u == 0 || v == 0;
        rgb c = scale(k ? a : b, .92f + .16f * h01(x / n, y / n, s) - .12f * m);
        if (!e && u + v < n * .6f && u + v > n * .42f && u > 1 && v > 1) c = mix(c, C(0xffffff), gloss);
        tx.c[y][x] = e ? gap : c, tx.h[y][x] = e ? .3f : .6f - ((u == n - 1 || v == n - 1) ? .2f : 0);
    }
}
static void shape(const char *const *p, int x0, int y0, int k, rgb c, float h) { for (int y = 0; p[y]; y++) for (int x = 0; p[y][x]; x++) if (p[y][x] != ' ') block(x0 + x * k, y0 + y * k, k, k, c, h); }
static const char *const sh_fish[] = { "   ####    ", " ######## #", "## ########", "###########", " ######## #", "   ####    ", 0 };
static const char *const sh_mouse[] = { " ##   ##   ", "####  ###  ", " ######### ", "###########", " ######### ", "  ## ##   #", 0 };
static const char *const sh_bird[] = { "   ###     ", " ## ##    #", "########## ", "  #######  ", "   #####   ", "    # #    ", 0 };
static const char *const sh_paw[] = { "  ## ##  ", "  ## ##  ", "##     ##", "## ### ##", "  #####  ", " ####### ", " ####### ", "  ## ##  ", 0 };
static void door(rgb a, rgb plate, const char *const *sign)
{
    planks(16, scale(a, .8f), a, 71, false);
    block(0, 0, 64, 5, C(0x3a3a42), 1.2f), block(0, 59, 64, 5, C(0x3a3a42), 1.2f), block(0, 5, 4, 54, C(0x3a3a42), 1.2f), block(60, 5, 4, 54, C(0x3a3a42), 1.2f);
    for (int i = 0; i < 8; i++) round_(2 + i * 8.5f, 2.5f, 1.5f, 1.5f, C(0x8a8a94), 1.4f), round_(2 + i * 8.5f, 61.5f, 1.5f, 1.5f, C(0x8a8a94), 1.4f);
    if (sign) block(14, 18, 36, 26, C(0x26262c), 1.1f), block(15, 19, 34, 24, scale(plate, .35f), 1.0f), shape(sign, 16, 22, 3, plate, 1.5f);
}
static void texture(int id)
{
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) tx.g[y][x] = 0, tx.h[y][x] = 0, tx.c[y][x] = (rgb){ 0, 0, 0 };
    float e; int w;
#define EACH for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++)
#define SET(c_, h_) tx.c[y][x] = c_, tx.h[y][x] = h_
    switch (id) {
    case X_COAL: EACH { float d = cells(x, y, 9, 1, &e, &w); SET(mix(C(0x0c0c12), mix(C(0x34343e), C(0x565a6a), h01(w, 0, 4)), clamp01(e * 2.4f)), 1.3f - d * 1.5f); } break;
    case X_BRICK: bricks(16, 8, C(0x6a3a2c), C(0x8e523c), C(0x3a3230), 11, .9f); EACH { float n = cloud(x, y, 4, 15); if (n > .56f) tx.c[y][x] = mix(tx.c[y][x], C(0x241c20), (n - .56f) * 5); } break;
    case X_WHITEWASH: bricks(16, 8, C(0xb0a890), C(0xc8c0a8), C(0x8a8070), 12, .7f); EACH { float n = cloud(x, y, 4, 16); if (n > .55f) tx.c[y][x] = mix(tx.c[y][x], C(0x7a5a48), clamp01((n - .55f) * 9)); } break;
    case X_FLAGS: EACH { cells(x, y, 4, 21, &e, &w); float n = cloud(x, y, 8, 22); SET(e < .07f ? C(0x26242a) : scale(mix(C(0x5c5a5e), C(0x7e7a74), h01(w, 1, 5)), .75f + .5f * n), e < .07f ? 0 : .6f + n * .5f); } break;
    case X_PLANKS: planks(11, C(0x5a3a22), C(0x8a6038), 31, false); break;
    case X_BEAMS: planks(16, C(0x3c2818), C(0x5e422a), 32, true); break;
    case X_SEWER: bricks(16, 8, C(0x3c4a34), C(0x5a6a48), C(0x242c22), 13, .9f); EACH { float n = noise(x * .5f, y * .06f, 32, 17); if (n > .62f) tx.c[y][x] = mix(tx.c[y][x], C(0x7a9a38), (n - .62f) * 2.4f); } break;
    case X_SLIME: EACH { float n = cloud(x, y, 4, 41), d = cells(x, y, 5, 42, &e, &w); SET(mix(C(0x2c5410), C(0x8ad028), clamp01(n * 1.5f - .3f + (d < .22f) * .25f)), n); } break;
    case X_WATER: EACH { float n = cloud(x, y, 4, 43), m = 1 - fabsf(cloud(x, y, 6, 44) - .5f) * 7; SET(mix(mix(C(0x0c2c4a), C(0x1c5a80), n), C(0x7ac8e0), clamp01(m) * .5f), n * .2f); } break;
    case X_LAVA: EACH { float d = cells(x, y, 5, 45, &e, &w), n = cloud(x, y, 8, 46), hot = clamp01(1.25f - e * 2.2f - n * .5f); rgb c = hot > .6f ? mix(C(0xff8010), C(0xfff070), (hot - .6f) * 2.5f) : mix(C(0x5a1408), C(0xff7008), hot / .6f); (void)d; SET(c, 0); tx.g[y][x] = 1; } break;
    case X_BONES: case X_SKULLS:
        EACH { float n = cloud(x, y, 8, 51); SET(scale(C(0x3a2e26), .7f + .6f * n), 0); }
        if (id == X_BONES) for (int i = 0; i < 26; i++) { int bx = hash2(i, 0, 52) % 64, by = i * 64 / 26, len = 9 + hash2(i, 1, 52) % 9; rgb c = mix(C(0xa89878), C(0xe0d4b4), h01(i, 2, 52)); for (int k = 0; k < len; k++) block(bx + k, by + k * ((int)(hash2(i, 3, 52) % 3) - 1) / 4, 1, 2, c, 1); round_(bx, by + 1, 2, 2.2f, c, 1), round_(bx + len, by + 1 + len * ((int)(hash2(i, 3, 52) % 3) - 1) / 4, 2, 2.2f, c, 1); }
        else for (int r = 0; r < 4; r++) for (int i = 0; i < 4; i++) {          /* cats, all of them, and all smiling */
            float cx = i * 16 + 8 + (r & 1) * 8, cy = r * 16 + 9; rgb c = mix(C(0xb0a080), C(0xe8dcc0), h01(i, r, 53));
            block((int)cx - 6, (int)cy - 8, 3, 5, c, 1), block((int)cx + 3, (int)cy - 8, 3, 5, c, 1), round_(cx, cy - 1, 7, 6, c, 1), round_(cx, cy + 3, 4.5f, 3.5f, c, 1.1f);
            round_(cx - 3, cy - 1, 1.9f, 2.4f, C(0x140c0c), 0), round_(cx + 3, cy - 1, 1.9f, 2.4f, C(0x140c0c), 0), block((int)cx - 1, (int)cy + 2, 2, 1, C(0x140c0c), .2f);
            for (int k = -3; k < 4; k += 2) block((int)cx + k, (int)cy + 4, 1, 2, C(0x3a2e26), .2f); }
        break;
    case X_TOMB: bricks(32, 16, C(0x5a5662), C(0x76727a), C(0x26242c), 14, .8f); EACH if (cloud(x, y, 8, 18) > .66f) tx.c[y][x] = mix(tx.c[y][x], C(0x40583a), .6f); break;
    case X_EARTH: EACH { float n = cloud(x, y, 8, 61), d = cells(x, y, 8, 62, &e, &w); bool st = d < .28f && h01(w, 2, 63) > .6f; SET(st ? C(0x8a7a66) : scale(C(0x5a4230), .6f + .8f * n), st ? 1 - d : n * .6f); } break;
    case X_VET: tiles(16, C(0xd4dcd8), C(0xe4eae6), C(0x8a9a98), 64, .5f); break;
    case X_VETLINE: tiles(16, C(0xd4dcd8), C(0xe4eae6), C(0x8a9a98), 64, .5f); EACH if (y >= 32 && y < 48 && x % 16 && y % 16) tx.c[y][x] = scale(C(0x3aa08a), .8f + .3f * h01(x / 16, 0, 65)); break;
    case X_LINO: tiles(32, C(0xa8b4a8), C(0x4c6a68), C(0x3c504e), 66, .06f); break;
    case X_STEEL: EACH { float n = noise(x * .15f, y * 2.f, 64, 67); int u = x % 32, v = y % 32; bool g = !u || !v; SET(g ? C(0x2a2e36) : mix(C(0x6a7280), C(0x8a94a2), n), g ? 0 : .7f); } for (int i = 0; i < 16; i++) round_(4 + i % 2 * 24 + i / 8 * 32 + (i % 2) + .5f, 4 + i / 2 % 2 * 24 + i / 4 % 2 * 32 + .5f, 1.6f, 1.6f, C(0xb0b8c4), .9f); break;
    case X_GRATE: EACH { int u = x % 8, v = y % 8; bool b = u < 2 || v < 2; SET(b ? C(0x6a6660) : C(0x0a0a0e), b ? 1 : 0); } break;
    case X_PIPES: EACH SET(scale(C(0x3a3a40), .7f + .5f * cloud(x, y, 8, 68)), 0); for (int k = 0; k < 4; k++) { rgb c = C(k == 1 ? 0xb06030 : k == 2 ? 0x4a7a5a : 0x7a7e88); for (int x = 0; x < 13; x++) for (int y = 0; y < 64; y++) { float a = (x + .5f) / 6.5f - 1; put(k * 16 + x, y, scale(c, .45f + .75f * sqrtf(1 - a * a) - .25f * a), .5f + sqrtf(1 - a * a)); if (y % 32 < 5) put(k * 16 + x, y + k * 9, scale(c, .65f + .5f * sqrtf(1 - a * a) - .25f * a), 1.8f); } } break;
    case X_DUST: EACH { float n = cloud(x, y, 6, 69), f = noise(x * .8f, y * .3f, 64, 70); SET(mix(C(0x5a5460), C(0xa098a4), n * .7f + f * .3f), n * 1.4f); } break;
    case X_BATH: tiles(16, C(0xe0a0b0), C(0xf0c0c8), C(0xf4ecec), 72, .5f); break;
    case X_REDTILE: tiles(16, C(0x8a2420), C(0xa83428), C(0x3a1412), 73, .35f); break;
    case X_MARBLE: EACH { float v = fabsf(sinf((x + 24 * cloud(x, y, 4, 74)) * 6.2832f / 32)); SET(mix(C(0x9a90a0), C(0xf0ecf0), clamp01(v * 1.6f)), .5f); if (!(x % 32) || !(y % 32)) SET(C(0x6a6274), 0); } break;
    case X_ROCK: case X_CRACKS: EACH { cells(x, y, 5, 75, &e, &w); float n = cloud(x, y, 8, 76); bool cr = e < .09f; SET(cr ? C(0x120c10) : scale(mix(C(0x3e3236), C(0x5a4844), h01(w, 3, 77)), .6f + .8f * n), cr ? 0 : .5f + n + e * .4f); if (cr && id == X_CRACKS) SET(mix(C(0xffd050), C(0xf05008), e / .09f), 0), tx.g[y][x] = 1; } break;
    case X_BURNT: bricks(16, 8, C(0x4a2c28), C(0x6e4438), C(0x1c1618), 19, 1.f); EACH { float n = cloud(x, y, 4, 78); tx.c[y][x] = scale(tx.c[y][x], 1.2f - clamp01(n - .35f) * 1.5f); } break;
    case X_WINDOW: bricks(16, 8, C(0x4a2c28), C(0x6e4438), C(0x1c1618), 19, 1.f); block(14, 10, 36, 44, C(0x2a2022), 1.4f); for (int k = 0; k < 4; k++) for (int y = 0; y < 19; y++) for (int x = 0; x < 14; x++) { int X = 17 + k % 2 * 16 + x, Y = 13 + k / 2 * 21 + y; float n = noise(X * .15f, Y * .2f, 64, 79); put(X, Y, mix(C(0xe05010), C(0xffe070), clamp01(n * .8f + y / 40.f)), .4f), tx.g[Y][X] = 1; } break;
    case X_SLATES: EACH { int r = y / 8, u = wrap(x + (r & 1) * 8, 16), v = y % 8; float n = cloud(x, y, 8, 80); bool g = !u || v == 7; SET(g ? C(0x181a24) : scale(mix(C(0x3a4054), C(0x565c70), h01((x + (r & 1) * 8) / 16, r, 81)), .8f + .4f * n), g ? 0 : .4f + v * .1f); } break;
    case X_COBBLES: EACH { float d = cells(x, y, 8, 82, &e, &w); SET(e < .1f ? C(0x1a1618) : scale(mix(C(0x504650), C(0x7a6c68), h01(w, 4, 83)), .9f), e < .1f ? 0 : 1.4f - d * 1.6f); } break;
    case X_KENNEL: planks(8, C(0x7a2420), C(0xa84030), 33, false); EACH if (y < 6) SET(scale(C(0xd8d0c0), .8f + .3f * noise(x * .3f, y, 64, 84)), 1.2f); break;
    case X_STRAW: EACH SET(C(0x6a5020), 0); for (int i = 0; i < 150; i++) { int x = hash2(i, 0, 85) % 64, y = hash2(i, 1, 85) % 64, l = 6 + hash2(i, 2, 85) % 8, s = (int)(hash2(i, 3, 85) % 5) - 2; rgb c = mix(C(0xa88030), C(0xf0d070), h01(i, 4, 85)); for (int k = 0; k < l; k++) put(x + k, y + k * s / 3, c, .5f + i / 150.f); } break;
    case X_GOLD: tiles(32, C(0xc89028), C(0xd8a838), C(0x6a4410), 86, .4f); shape(sh_paw, 12 - 5, 12 - 4, 2, C(0xf8d868), 1.3f), shape(sh_paw, 39, 40, 2, C(0xf8d868), 1.3f); break;
    case X_DOOR: door(C(0x7a5434), C(0), 0); block(28, 26, 8, 12, C(0x2a2a30), 1.4f), round_(32, 32, 2.5f, 2.5f, C(0xe0b040), 1.8f); break;
    case X_DOORFISH: door(C(0x2c5a78), C(0x60d0ff), sh_fish); break;
    case X_DOORMOUSE: door(C(0x7a6420), C(0xffd840), sh_mouse); break;
    case X_DOORBIRD: door(C(0x7a2c30), C(0xff6060), sh_bird); break;
    case X_FLAP: door(C(0x3a6a3a), C(0), 0); block(16, 28, 32, 30, C(0x20241e), 1.4f); for (int y = 0; y < 25; y++) for (int x = 0; x < 28; x++) { put(18 + x, 31 + y, mix(C(0x50ff90), C(0xe0ffe0), 1 - fabsf(x - 14.f) / 14.f), .3f), tx.g[31 + y][18 + x] = 1; } shape(sh_paw, 23, 34, 2, C(0x106030), .3f); break;
    case X_LAMP: EACH { bool f = x % 32 < 3 || y % 32 < 3 || x % 32 > 29 || y % 32 > 29; SET(f ? C(0x3a3a44) : C(0xfff4d8), f ? 1.2f : .4f); tx.g[y][x] = !f; } break;
    case X_SKY: break;
    case X_CRATE: planks(11, C(0x7a5a34), C(0xa8804c), 34, true); block(0, 0, 64, 7, C(0x8a6438), 1.4f), block(0, 57, 64, 7, C(0x8a6438), 1.4f), block(0, 0, 7, 64, C(0x94703e), 1.5f), block(57, 0, 7, 64, C(0x94703e), 1.5f); for (int k = 0; k < 50; k++) block(7 + k, 7 + k, 1, 7, C(0x9a7440), 1.3f); shape(sh_fish, 21, 25, 2, C(0x3a2414), .6f); break;
    case X_LIFT: EACH { int u = wrap(x + y, 16), v = wrap(x - y, 16); bool d = (u < 3 && v < 7) || (v < 3 && u < 7); SET(d ? C(0xa0a4ac) : C(0x5a6068), d ? 1 : .4f); if (x < 5 || y < 5 || x > 58 || y > 58) SET(wrap(x + y, 12) < 6 ? C(0xe8b820) : C(0x1c1c20), .9f); } break;
    case X_CARPET: EACH { int u = wrap(x + y, 32), v = wrap(x - y, 32); bool p = (u < 2) || (v < 2); float n = h01(x, y, 87); SET(scale(p ? C(0xd8a040) : C(0x7a1c2c), .8f + .3f * n), .3f * n); } break;
    case X_PAPER: EACH { bool s = x % 16 < 8; float n = cloud(x, y, 4, 88); SET(scale(s ? C(0x5a7a5a) : C(0x6c8c66), 1.1f - .3f * n), .3f); } for (int i = 0; i < 8; i++) shape(sh_fish, i % 2 * 32 + 2 + i / 2 % 2 * 16, i / 2 * 16 + 4, 1, C(0xd8d0a0), .3f); break;
    case X_PAW: EACH { float n = cloud(x, y, 8, 89); SET(scale(C(0x54505c), .7f + .5f * n), .5f + n * .3f); } shape(sh_paw, 14, 16, 4, C(0xff9030), .1f); EACH if (tx.h[y][x] == .1f) tx.g[y][x] = 1; break;
    case X_SPIKE: EACH { cells(x, y, 6, 90, &e, &w); SET(scale(C(0x4a3034), .6f + e), e); } for (int k = 0; k < 4; k++) for (int y = 0; y < 40; y++) block(k * 16 + 8 - y / 6, 12 + y, y / 3 + 1, 1, mix(C(0xf0e8d0), C(0x8a7a68), y / 40.f), 1 + y / 40.f); break;
    case X_POSTER: tiles(16, C(0xd4dcd8), C(0xe4eae6), C(0x8a9a98), 64, .5f); block(12, 8, 40, 48, C(0x3a4a5a), 1.2f), block(14, 10, 36, 44, C(0xf4ecd0), 1.1f), round_(32, 26, 9, 8, C(0x303038), 1.1f), block(23, 15, 5, 7, C(0x303038), 1.1f), block(36, 15, 5, 7, C(0x303038), 1.1f), round_(28.5f, 26, 2, 2.5f, C(0xf0e050), 1.2f), round_(35.5f, 26, 2, 2.5f, C(0xf0e050), 1.2f), block(18, 40, 28, 3, C(0xc03030), 1.1f), block(20, 46, 24, 2, C(0x707070), 1.1f); break;
    case X_SISAL: EACH { int v = wrap(y + (x >= 0 ? (int)(1.5f * sinf(x * .1963f)) : 0), 8); float a = v / 3.5f - 1, n = noise(x * .5f + y * .3f, y * .5f, 64, 91); bool tw = wrap(x + v * 2, 8) < 2; SET(v == 7 ? C(0x3a2a18) : scale(C(0xc8a468), (.62f + .42f * sqrtf(clamp01(1 - a * a))) * (tw ? .8f : 1) * (.85f + .3f * n)), v == 7 ? 0 : 1.2f - a * a); } for (int i = 0; i < 9; i++) { int x = hash2(i, 0, 92) % 64, y = hash2(i, 1, 92) % 64; for (int k = 0; k < 9; k++) put(x, y + k, C(0x7a5c34), .5f), put(x + 3, y + k + 1, C(0x7a5c34), .5f); } break;
    case X_SOFA: EACH { float n = h01(x, y, 93), c = cloud(x, y, 6, 94); int u = x % 32, v = y % 32; bool seam = !u || !v; SET(seam ? C(0x2a3a4a) : scale(C(0x4a6a86), .75f + .25f * n + .3f * (c - .5f) + .2f * sinf(u * .098f) * sinf(v * .098f)), seam ? 0 : .8f + n * .3f); } break;
    case X_CLOCK: bricks(16, 8, C(0x6a3a2c), C(0x8e523c), C(0x3a3230), 11, .9f); round_(32, 32, 29, 29, C(0x2a2018), 1.6f), round_(32, 32, 26, 26, C(0xf0e8d0), 1.2f); for (int i = 0; i < 12; i++) { float a = i * .5236f; round_(32 + 22 * sinf(a), 32 - 22 * cosf(a), i % 3 ? 1.2f : 2.4f, i % 3 ? 1.2f : 2.4f, C(0x201820), 1.2f); } block(31, 12, 3, 21, C(0x201820), 1.4f), block(31, 31, 15, 3, C(0x201820), 1.4f), round_(32.5f, 32.5f, 3, 3, C(0xc02828), 1.6f); break;       /* it is always three */
    case X_VINYL: EACH { float n = noise(x * .3f, y * 2.f, 64, 95); SET(scale(C(0x24242c), .7f + .6f * n + (y % 4 == 0) * .3f), (y & 1) * .5f); } break;
    case X_CHIMNEY: bricks(16, 8, C(0x7a4a30), C(0x9a6440), C(0x3a2a24), 20, .8f); EACH if (y < 8) SET(C(0x2a2224), 1.3f); break;
    }
}
/* Cut down to n colours: the box with most in it is halved until there are enough. */
struct made { unsigned char dot[64 * 64], glow[256]; unsigned pal[256]; int flags; };
static int by_axis; static unsigned char (*sort_px)[3];
static int by_colour(const void *a, const void *b) { return sort_px[*(const int *)a][by_axis] - sort_px[*(const int *)b][by_axis]; }
static void reduce(unsigned char (*px)[3], const unsigned char *kind, int count, int n, int first, unsigned char *out, unsigned *pal, int only)
{
    int *idx = malloc((size_t)count * sizeof *idx), m = 0, boxes = 1, b0[256], b1[256];
    for (int i = 0; i < count; i++) if (kind[i] == only) idx[m++] = i;
    if (!m) { free(idx); return; }
    b0[0] = 0, b1[0] = m, sort_px = px;
    while (boxes < n) {
        int best = -1, axis = 0; float most = 0;
        for (int b = 0; b < boxes; b++) {
            int lo[3] = { 255, 255, 255 }, hi[3] = { 0, 0, 0 };
            for (int i = b0[b]; i < b1[b]; i++) for (int k = 0; k < 3; k++) { int v = px[idx[i]][k]; if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; }
            for (int k = 0; k < 3; k++) { float s = (hi[k] - lo[k]) * sqrtf(b1[b] - b0[b]); if (s > most && hi[k] - lo[k] > 3) most = s, best = b, axis = k; }
        }
        if (best < 0) break;
        by_axis = axis, qsort(idx + b0[best], (size_t)(b1[best] - b0[best]), sizeof *idx, by_colour);
        int mid = (b0[best] + b1[best]) / 2;
        b0[boxes] = mid, b1[boxes] = b1[best], b1[best] = mid, boxes++;
    }
    for (int b = 0; b < boxes; b++) {
        long s[3] = { 0, 0, 0 }; int c = b1[b] - b0[b];
        for (int i = b0[b]; i < b1[b]; i++) { out[idx[i]] = (unsigned char)(first + b); for (int k = 0; k < 3; k++) s[k] += px[idx[i]][k]; }
        pal[first + b] = c ? (unsigned)(s[0] / c) << 16 | (unsigned)(s[1] / c) << 8 | (unsigned)(s[2] / c) : 0;
    }
    free(idx);
}
static void texture_make(int id, struct made *o)
{
    static unsigned char px[64 * 64][3];
    memset(o, 0, sizeof *o), texture(id);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float d = tx.h[y][x] - tx.h[wrap(y - 1, 64)][wrap(x - 1, 64)], k = tx.g[y][x] || id == X_WATER || id == X_SLIME ? 1 : 1 + (d < -.6f ? -.6f : d > .6f ? .6f : d) * .55f;
        rgb c = scale(tx.c[y][x], k);
        px[y * 64 + x][0] = (unsigned char)(clamp01(c.r) * 255), px[y * 64 + x][1] = (unsigned char)(clamp01(c.g) * 255), px[y * 64 + x][2] = (unsigned char)(clamp01(c.b) * 255);
    }
    reduce(px, &tx.g[0][0], 4096, 40, 0, o->dot, o->pal, 0), reduce(px, &tx.g[0][0], 4096, 24, 40, o->dot, o->pal, 1);
    for (int i = 40; i < 64; i++) o->glow[i] = 1;
    o->flags = (id == X_LAVA || id == X_WATER || id == X_SLIME) | (id == X_SKY) << 1 | (id == X_LAVA) << 2;
}
