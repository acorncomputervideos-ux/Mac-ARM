#pragma once
/*
 * The Sunday Run's places (original code): each is a list of bends, hills and
 * what stands beside them, laid out from a few words, always the same way.
 */
enum { E_ = 256 };                              /* the road's edge, for where things stand */
static uint32_t dice;
static int roll(int n) { dice = dice * 1664525u + 1013904223u; return n > 0 ? (int)((dice >> 12) % (uint32_t)n) : 0; }

static int lay_left, lay_right, lay_y, lay_bend, lay_mid;
static void put_thing(int at, int x, int pic, bool flip, int lamp, bool solid)
{
    if (nthings >= MOST_THING || at < 0 || at >= MOST_SEG)
        return;
    things[nthings++] = (struct thing){ at, (int16_t)x, (int16_t)pic, flip, (uint8_t)lamp, solid, x > 0 && at < segs && road[at].twin };
}
/* `n` pieces that go up by `up`, and bend by `bend` once they are into it */
static void lay(int n, int bend, int up)
{
    int y0 = lay_y;
    for (int i = 0; i < n && segs < MOST_SEG; i++) {
        int t = (i + 1) * 256 / n, rise = (int)((int64_t)up * t * t / 256 * (768 - 2 * t) / 65536);
        int in = MIN(256, i * 1024 / n), out = MIN(256, (n - i) * 1024 / n), k = MIN(in, out);
        road[segs] = (struct seg){ (int16_t)(lay_bend + (bend - lay_bend) * k / 256), y0 + rise, (uint8_t)lay_left, (uint8_t)lay_right, lay_mid, 0 };
        segs++;
    }
    lay_y = y0 + up;
}

/* who stands where: every so many pieces, a few of these */
struct crowd { int16_t pic, every, jitter, from, wide, side; uint8_t lamp, solid; };    /* side: -1, 1, 0 both */
static void people(int from, int to, const struct crowd *c, int n)
{
    for (int k = 0; k < n; k++)
        for (int at = from + roll(c[k].every); at < to; at += c[k].every + roll(c[k].jitter + 1)) {
            int s = c[k].side ? c[k].side : roll(2) ? 1 : -1;
            if ((s < 0 ? road[at].left : road[at].right) == G_SEA)
                continue;
            if (c[k].pic < 0)
                continue;
            put_thing(at, s * (c[k].from + roll(c[k].wide + 1)), c[k].pic, roll(2) && c[k].lamp < 2, c[k].lamp, c[k].solid);
        }
}
static void row(int from, int to, int every, int x, int pic, bool flip, int lamp, bool solid)
{
    for (int at = from; at < to; at += every)
        put_thing(at, x, pic, flip, lamp, solid);
}
static void sharp(int from, int to, int bend)                   /* the arrows on the outside of a bend */
{
    for (int at = from; at < to; at += 9)
        put_thing(at, bend > 0 ? -330 : 330, P_CHEVRON, bend < 0, 0, true);
}
static int by_at(const struct thing *a, const struct thing *b) { return a->at - b->at; }
static void settle(void)                        /* in the order they stand, and where each piece's begin */
{
    static struct thing spare[MOST_THING];
    for (int w = 1; w < nthings; w *= 2) {
        for (int i = 0; i < nthings; i += 2 * w) {
            int a = i, b = MIN(i + w, nthings), e1 = b, e2 = MIN(i + 2 * w, nthings), o = i;
            while (a < e1 || b < e2)
                spare[o++] = b >= e2 || (a < e1 && by_at(&things[a], &things[b]) <= 0) ? things[a++] : things[b++];
        }
        for (int i = 0; i < nthings; i++)
            things[i] = spare[i];
    }
    for (int s = 0, t = 0; s <= segs; s++) {
        while (t < nthings && things[t].at < s)
            t++;
        first_thing[s] = t;
    }
}

/* ---- the hours ----      top       mid       low       light     haze      cloud     sun        x    y   r  dark wet rain stars mist */
static const struct hour
    AFTERNOON = { 0x2a78d0, 0x62a8e8, 0xd6ecf0, 0x868480, 0xb8d8ec, 0x80807e, 0xfff2b8, 330, 92, 11, 0, 0, 0, 0, 10 },
    GOLDEN = { 0x3c5cb4, 0xe89a78, 0xffdc8a, 0x907a66, 0xf2b88c, 0x907868, 0xffe080, 300, 40, 19, 0, 0, 0, 0, 26 },
    SUNSET = { 0x3a2a78, 0xd44e78, 0xffb04e, 0x8a5e64, 0xd87a70, 0x984e64, 0xffb040, 262, 15, 25, 70, 0, 0, 30, 34 },
    STORM = { 0x1c2434, 0x36445a, 0x5e6c7c, 0x50586a, 0x4c5a6c, 0x3a4254, 0x5e6c7c, 262, -30, 0, 130, 210, 256, 0, 90 },
    NIGHT = { 0x070b26, 0x141c4c, 0x343a7c, 0x363e6c, 0x20285a, 0x262c58, 0xdfe8ff, 380, 96, 9, 256, 0, 0, 256, 30 },
    DUSK = { 0x141a50, 0x5a3c86, 0xe07a78, 0x565a7e, 0x6a4c80, 0x4c4070, 0xffb070, 262, 2, 20, 150, 0, 0, 110, 34 },
    DAWN = { 0x3454a0, 0xc890b0, 0xffe0a8, 0x7e7478, 0xe8b8b0, 0x8a7480, 0xfff0c0, 250, 26, 20, 0, 0, 0, 20, 40 },
    SNOW = { 0x6c84b0, 0xa8b8d4, 0xe4e8f2, 0x7c8088, 0xd0d8e6, 0x808692, 0xfff6e0, 320, 60, 12, 0, 0, -256, 0, 70 },
    FROST = { 0x081034, 0x183a6a, 0x3c7a9a, 0x485888, 0x2c4878, 0x30406c, 0xe8f0ff, 380, 90, 10, 230, 0, -120, 256, 30 },
    NEON = { 0x0c0828, 0x38105a, 0xc22c80, 0x4c3c76, 0x4e1e62, 0x3c2058, 0xffd0f0, 120, 84, 10, 256, 150, 0, 170, 40 };

static const struct crowd
    lanes[] = { { P_TREE, 9, 16, 420, 1500, 0, 0, 1 }, { P_TREE2, 12, 22, 440, 1600, 0, 0, 1 }, { P_GORSE, 11, 14, 330, 500, 0, 0, 0 }, { P_BUSH, 13, 20, 330, 900, 0, 0, 0 }, { P_SHEEP, 30, 44, 460, 700, 0, 0, 1 }, { P_BLOSSOM, 50, 60, 420, 900, 0, 0, 1 } },
    shore[] = { { P_GORSE, 8, 12, 330, 700, 0, 0, 0 }, { P_BUSH, 15, 24, 340, 900, 0, 0, 0 }, { P_TREE2, 40, 50, 700, 1400, 0, 0, 1 }, { P_SHEEP, 50, 70, 480, 700, 0, 0, 1 } },
    moor[] = { { P_STONE, 60, 90, 360, 700, 0, 0, 1 }, { P_PINE, 9, 14, 420, 1500, 0, 0, 1 }, { P_GORSE, 18, 26, 330, 700, 0, 0, 0 }, { P_SHEEP, 44, 60, 420, 700, 0, 0, 1 } },
    town[] = { { P_TOWER1, 17, 16, 620, 260, 0, 1, 1 }, { P_TOWER2, 19, 18, 660, 420, 0, 1, 1 }, { P_TOWER3, 23, 18, 700, 600, 0, 1, 1 }, { P_NEON1, 70, 60, 380, 60, 0, 2, 1 }, { P_NEON2, 84, 70, 380, 60, 0, 2, 1 }, { P_NEON3, 92, 60, 380, 60, 0, 2, 1 } };
static const struct crowd
    forest[] = { { P_PINE, 4, 5, 380, 500, 0, 0, 1 }, { P_PINE, 5, 6, 800, 1500, 0, 0, 1 }, { P_AUTUMN, 12, 16, 400, 900, 0, 0, 1 }, { P_BUSH, 12, 16, 330, 500, 0, 0, 0 } },
    autumn[] = { { P_AUTUMN, 9, 12, 410, 1400, 0, 0, 1 }, { P_TREE2, 24, 30, 440, 1500, 0, 0, 1 }, { P_GORSE, 12, 16, 330, 600, 0, 0, 0 }, { P_SHEEP, 30, 40, 460, 700, 0, 0, 1 }, { P_STONE, 120, 160, 380, 500, 0, 0, 1 } },
    snowy[] = { { P_PINE, 7, 9, 400, 1400, 0, 0, 1 }, { P_STONE, 70, 90, 380, 600, 0, 0, 1 }, { P_SHEEP, 80, 90, 420, 700, 0, 0, 1 } };
#define PEOPLE(a, b, c) people(a, b, c, (int)ARRAY_SIZE(c))

static void village(int at, int n)              /* cottages in a row, a telephone, and nothing but walls between */
{
    static const int16_t home[3] = { P_COTTAGE, P_COTTAGE2, P_COTTAGE3 };
    for (int i = 0; i < n; i++)
        for (int s = -1; s <= 1; s += 2)
            if ((s < 0 ? road[at].left : road[at].right) != G_SEA)
                put_thing(at + i * 20 + (s > 0 ? 8 : 0), s * (620 + roll(50)), home[roll(3)], s > 0, 1, true);
    put_thing(at + 10, road[at].left == G_SEA ? 350 : -350, P_PHONE, false, 1, true);
}
static void clean_road(int left, int right)
{
    segs = nthings = 0, lay_y = 0, lay_bend = 0, lay_mid = 0, lay_left = left, lay_right = right;
}
