/*
 * Waddlers - a native Ninefold game (original code and artwork; docs/NATIVE.md).
 *
 * Little builders in yellow hard hats drop from a hatch and walk, turning
 * at walls and falling off edges, until they reach the hut. Give them
 * jobs to get enough of them home: a Brolly to float down a long drop,
 * a Stopper to turn the others round, a Builder to lay a stair, a
 * Tunneller to dig sideways through a wall and a Digger to dig down.
 * The kind of game where you steer walkers by giving them skills; the
 * walkers, levels, pictures and names here are all Ninefold's own.
 *
 * The field is a 320 x 160 grid of materials (air, earth, rock, brick),
 * drawn at twice the size: each frame it goes into a 32-bit PixMap with
 * the walkers over it, and CopyBits puts that in the window. The game
 * steps 15 times a second (every 4 ticks).
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_GAME = 129, M_EDIT = 130, M_LEVEL = 131 };
enum { I_ABOUT = 1 };
enum { I_RESTART = 1, I_PAUSE = 2, I_FASTER = 4, I_SLOWER = 5, I_ALLGO = 7, I_QUIT = 9 };

enum { FW = 320, FH = 160, SCALE = 2, PANEL = 64, WW = FW * SCALE, WH = FH * SCALE + PANEL };
enum { AIR = 0, EARTH = 1, ROCK = 2, BRICK = 3 };
enum { MAXW = 60, NSKILLS = 5 };
enum { SK_BROLLY, SK_STOPPER, SK_BUILDER, SK_TUNNEL, SK_DIGGER };
static const char *const skill_name[NSKILLS] = { "Brolly", "Stopper", "Builder", "Tunneller", "Digger" };

static WindowPtr win;
static bool quitting, paused;
static SndChannelPtr chan;

/* ---- the field ---- */
static uint8_t mat[FH][FW];
static uint32_t shade[FH][FW];          /* each pixel's colour, made when the level is set up */
static bool solid(int x, int y)
{
    if (x < 0 || x >= FW)
        return true;                    /* the sides are walls */
    if (y < 0 || y >= FH)
        return false;
    return mat[y][x] != AIR;
}

static uint32_t mix(uint32_t a, uint32_t b, int t)        /* t of 256 */
{
    uint32_t r = ((a >> 16 & 255) * (256 - t) + (b >> 16 & 255) * t) >> 8;
    uint32_t g = ((a >> 8 & 255) * (256 - t) + (b >> 8 & 255) * t) >> 8;
    uint32_t bl = ((a & 255) * (256 - t) + (b & 255) * t) >> 8;
    return r << 16 | g << 8 | bl;
}

/* Smooth bumps for the far hills: a value every 32 columns, eased
 * between (no floating point in native programs). */
static int bump(int x, int period, uint32_t seed)
{
    int i = x / period, f = x % period * 256 / period;
    uint32_t a = (uint32_t)i * 2654435761u ^ seed, b = (uint32_t)(i + 1) * 2654435761u ^ seed;
    int va = (int)(a >> 24 & 63), vb = (int)(b >> 24 & 63);
    int e = f * f * (768 - 2 * f) / 65536;                      /* smoothstep, of 256 */
    return va + (vb - va) * e / 256;
}

/* The sky behind: a dusk gradient, with two rows of far hills. */
static uint32_t sky(int x, int y)
{
    uint32_t c = mix(0x23305f, 0xf0ad7c, y * 256 / FH);
    if (y > 70 + bump(x, 48, 0x51ed270b) / 2)
        c = mix(c, 0x6a5a86, 150);
    if (y > 88 + bump(x + 500, 30, 0x2f0b1c5e) / 2)
        c = mix(c, 0x463d66, 170);
    return c;
}

/* The colour of one pixel of material, with grain. */
static uint32_t paint(int x, int y)
{
    uint32_t n = (uint32_t)x * 0x9e3779b1u + (uint32_t)y * 0x85ebca77u;
    n ^= n >> 15;
    n *= 0x2c1b3c6du;
    n ^= n >> 12;
    int g = (int)(n >> 27);                                   /* 0..31 */
    switch (mat[y][x]) {
    case EARTH: {
        bool top = y == 0 || mat[y - 1][x] == AIR;
        bool near_top = y > 1 && (mat[y - 2][x] == AIR || mat[y - 1][x] == AIR);
        if (top || near_top)
            return mix(0x4caf50, 0x2e7d32, g * 6);                 /* grass */
        return mix(0x8d5a34, 0x5d3a1f, g * 7 + (y % 9 == 0 ? 30 : 0));
    }
    case ROCK:
        return mix(0x9aa0ab, 0x5c6270, g * 6 + ((x / 6 + y / 4) % 2) * 40);
    case BRICK:
        return (x + (y / 2 % 2) * 2) % 5 == 0 || y % 2 == 0 ? 0xb5553c : 0xd9784f;
    default:
        return sky(x, y);
    }
}

static void repaint(int x0, int y0, int x1, int y1)
{
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < FH; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < FW; x++)
            shade[y][x] = paint(x, y);
}

static void fill(int x0, int y0, int x1, int y1, int m)
{
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (x >= 0 && x < FW && y >= 0 && y < FH)
                mat[y][x] = (uint8_t)m;
}

/* A mound: earth under a curve between x0 and x1 that rises h above base. */
static void mound(int x0, int x1, int base, int h)
{
    for (int x = x0; x <= x1; x++) {
        int t = (x - x0) * 2 * 64 / (x1 - x0) - 64;          /* -64..64 */
        int top = base - h * (4096 - t * t) / 4096;
        fill(x, top, x, FH - 1, EARTH);
    }
}

/* ---- levels ----
 * Each is set up by code: its ground, the hatch and the hut, how many
 * walkers come, how many must get home, the jobs to hand out, the time. */
struct level {
    const char *name, *hint;
    int count, need, rate, minutes;
    int skills[NSKILLS];
    void (*build)(void);
    int hatch_x, hatch_y, hut_x, hut_y;     /* hatch: where walkers appear; hut: its door's floor */
};

static void l_meadow(void)
{
    fill(0, 120, FW - 1, FH - 1, EARTH);
    mound(60, 150, 120, 18);
    mound(170, 260, 120, 10);
}

static void l_gap(void)
{
    fill(0, 110, 135, FH - 1, EARTH);           /* and no floor in the gap */
    fill(176, 110, FW - 1, FH - 1, EARTH);
}

static void l_burrow(void)
{
    fill(0, 60, FW - 1, 96, EARTH);             /* a thick shelf */
    fill(0, 140, FW - 1, FH - 1, EARTH);
}

static void l_walls(void)
{
    fill(0, 120, FW - 1, FH - 1, EARTH);
    fill(100, 70, 118, 119, EARTH);
    fill(190, 60, 206, 119, EARTH);
    fill(250, 80, 262, 119, EARTH);
}

static void l_cliff(void)
{
    fill(0, 40, 90, 52, EARTH);                 /* a high ledge */
    fill(0, 140, FW - 1, FH - 1, EARTH);
    mound(120, 220, 140, 12);
}

static void l_mixed(void)
{
    fill(0, 40, 100, 50, EARTH);                /* a high ledge: brollies */
    fill(0, 150, 199, FH - 1, EARTH);
    fill(150, 60, 170, 149, EARTH);             /* a wall: tunnel */
    fill(150, 60, 170, 64, ROCK);
    fill(236, 150, FW - 1, FH - 1, EARTH);      /* a gap after it: build */
}

static const struct level levels[] = {
    { "First Steps", "Just let them walk to the hut.", 10, 8, 50, 2, { 0, 0, 0, 0, 0 }, l_meadow, 40, 95, 285, 119 },
    { "Mind the Gap", "A Builder lays a stair across the gap.", 15, 12, 45, 3, { 0, 2, 4, 0, 0 }, l_gap, 30, 85, 290, 109 },
    { "Underground", "Dig down through the shelf.", 15, 12, 45, 3, { 0, 1, 0, 0, 3 }, l_burrow, 160, 30, 290, 139 },
    { "Wall to Wall", "Tunnel through the walls.", 20, 15, 40, 4, { 0, 1, 1, 4, 0 }, l_walls, 30, 95, 300, 119 },
    { "Long Drop", "The ledge is high: open a brolly.", 20, 16, 40, 4, { 20, 2, 0, 0, 1 }, l_cliff, 20, 15, 290, 139 },
    { "Odd Jobs", "A bit of everything.", 25, 18, 35, 5, { 12, 2, 4, 2, 1 }, l_mixed, 30, 25, 290, 149 },
};
enum { NLEVELS = sizeof levels / sizeof levels[0] };

/* ---- walkers ---- */
enum st { NONE, FALL, WALK, STOP, BUILD, TUNNEL, DIG, HOME, SPLAT, POP };
struct walker {
    enum st st;
    int x, y, dir;          /* y: the row their feet are on (the ground is y + 1) */
    int fallen, t, bricks;
    bool brolly;
};
static struct walker w[MAXW];
static int lvl, released, saved, lost, skills[NSKILLS], chosen = SK_BUILDER;
static int rate, ticks_left, until_next, frame, alldone_t, intro;
static bool still_drawn;                /* the field under a banner is drawn and holds still */
static char panel_sig[160];             /* what the panel shows, to draw it only when that changes */
static bool level_over, all_go;

static void tone(int note, int halfms)
{
    if (!chan)
        return;
    SndDoImmediate(chan, &(SndCommand){ quietCmd, 0, 0 });
    SndDoCommand(chan, &(SndCommand){ freqDurationCmd, (int16_t)halfms, note }, true);
}

static void set_level(int n)
{
    const struct level *L = &levels[n];
    lvl = n;
    memset(mat, AIR, sizeof mat);
    memset(w, 0, sizeof w);
    L->build();
    /* the hut stands on its floor: clear the space it takes */
    fill(L->hut_x - 9, L->hut_y - 18, L->hut_x + 9, L->hut_y, AIR);
    fill(L->hut_x - 11, L->hut_y + 1, L->hut_x + 11, L->hut_y + 3, ROCK);
    repaint(0, 0, FW - 1, FH - 1);
    released = saved = lost = 0;
    for (int i = 0; i < NSKILLS; i++)
        skills[i] = L->skills[i];
    rate = L->rate;
    ticks_left = L->minutes * 60 * 15;
    until_next = 20;
    level_over = all_go = paused = false;
    alldone_t = 0;
    intro = 45;
    still_drawn = false;
    panel_sig[0] = 0;
    chosen = SK_BUILDER;
    for (int i = 0; i < NSKILLS; i++)
        if (skills[i]) {
            chosen = i;
            break;
        }
}

/* Dig out a circle-ish block (not rock); false if rock was in the way. */
static bool carve(int x0, int y0, int x1, int y1)
{
    bool rock = false;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            if (x < 0 || x >= FW || y < 0 || y >= FH)
                continue;
            if (mat[y][x] == ROCK)
                rock = true;
            else
                mat[y][x] = AIR;
        }
    repaint(x0, y0 - 2, x1, y1 + 2);
    return !rock;
}

static bool stopper_at(const struct walker *me, int x, int y)
{
    for (int i = 0; i < MAXW; i++)
        if (&w[i] != me && w[i].st == STOP && x >= w[i].x - 3 && x <= w[i].x + 3 && y >= w[i].y - 9 &&
            y <= w[i].y + 2)
            return true;
    return false;
}

static void walk(struct walker *k)
{
    const struct level *L = &levels[lvl];
    if (!solid(k->x, k->y + 1)) {
        k->st = FALL;
        k->fallen = 0;
        return;
    }
    if (k->x >= L->hut_x - 2 && k->x <= L->hut_x + 2 && k->y >= L->hut_y - 2 && k->y <= L->hut_y) {
        k->st = HOME;
        k->t = 0;
        saved++;
        tone(84, 120);
        return;
    }
    int nx = k->x + k->dir;
    if (stopper_at(k, nx, k->y)) {
        k->dir = -k->dir;
        return;
    }
    /* up a step of at most 6, else a wall */
    int up = 0;
    while (up <= 6 && solid(nx, k->y - up))
        up++;
    if (up > 6 || solid(nx, k->y - up - 8)) {
        k->dir = -k->dir;
        return;
    }
    k->x = nx;
    k->y -= up;
    /* down a step of at most 3 */
    for (int d = 0; d < 3 && !solid(k->x, k->y + 1); d++)
        k->y++;
}

static void step_walker(struct walker *k)
{
    k->t++;
    switch (k->st) {
    case WALK:
        walk(k);
        break;
    case FALL: {
        int speed = k->brolly && k->fallen > 14 ? 1 : 3;
        for (int i = 0; i < speed; i++) {
            if (solid(k->x, k->y + 1)) {
                if (k->fallen > 58 && !k->brolly) {
                    k->st = SPLAT;
                    k->t = 0;
                    lost++;
                    tone(40, 160);
                } else {
                    k->st = WALK;
                }
                return;
            }
            k->y++;
            k->fallen++;
            if (k->y >= FH + 10) {
                k->st = NONE;
                lost++;
                return;
            }
        }
        break;
    }
    case BUILD:
        if (k->t % 5)
            break;
        if (k->bricks >= 12 || solid(k->x + k->dir * 2, k->y - 9)) {
            k->st = WALK;
            break;
        }
        for (int i = 0; i < 6; i++) {
            int bx = k->x + k->dir * (i - 1);
            if (bx >= 0 && bx < FW && k->y >= 0 && k->y < FH && mat[k->y][bx] == AIR)
                mat[k->y][bx] = BRICK;
        }
        repaint(k->x - 7, k->y - 2, k->x + 7, k->y + 2);
        k->bricks++;
        tone(76 + k->bricks % 4, 30);
        k->x += k->dir * 2;
        k->y -= 1;
        if (k->bricks >= 10)
            tone(64, 40);                   /* nearly out of bricks */
        break;
    case TUNNEL: {
        int ax = k->x + k->dir * 4;
        bool any = false;
        for (int s = 0; s < 8 && !any; s++)
            for (int y = k->y - 8; y <= k->y; y++)
                if (solid(ax + k->dir * s, y) && ax + k->dir * s >= 0 && ax + k->dir * s < FW)
                    any = true;
        if (!any) {
            if (k->bricks) {                    /* through: back to walking */
                k->st = WALK;
                break;
            }
            walk(k);                            /* not there yet: walk on until a wall */
            if (k->st == WALK)
                k->st = TUNNEL;
            break;
        }
        k->bricks = 1;                          /* has dug */
        if (k->t % 2)
            break;
        if (!carve(ax - (k->dir < 0), k->y - 8, ax + (k->dir > 0), k->y)) {
            k->st = WALK;                   /* rock */
            k->dir = -k->dir;
            tone(45, 60);
            break;
        }
        k->x += k->dir;
        if (!solid(k->x, k->y + 1)) {
            k->st = FALL;
            k->fallen = 0;
        }
        break;
    }
    case DIG:
        if (k->t % 3)
            break;
        if (!solid(k->x, k->y + 1) && !solid(k->x - 2, k->y + 1) && !solid(k->x + 2, k->y + 1)) {
            k->st = FALL;
            k->fallen = 0;
            break;
        }
        if (!carve(k->x - 4, k->y + 1, k->x + 4, k->y + 1)) {
            k->st = WALK;
            tone(45, 60);
            break;
        }
        k->y++;
        break;
    case HOME:
        if (k->t > 12)
            k->st = NONE;
        break;
    case SPLAT:
    case POP:
        if (k->t > 14)
            k->st = NONE;
        break;
    case STOP:
        if (!solid(k->x, k->y + 1)) {
            k->st = FALL;
            k->fallen = 0;
        }
        break;
    default:
        break;
    }
}

static int alive(void)
{
    int n = 0;
    for (int i = 0; i < MAXW; i++)
        n += w[i].st != NONE && w[i].st != HOME && w[i].st != SPLAT && w[i].st != POP;
    return n;
}

static void level_finished(void);

static void tick(void)
{
    const struct level *L = &levels[lvl];
    if (level_over)
        return;
    if (intro > 0) {
        if (--intro == 0)
            still_drawn = false;
        return;
    }
    frame++;
    if (ticks_left > 0)
        ticks_left--;
    if (released < L->count && !all_go && --until_next <= 0) {
        for (int i = 0; i < MAXW; i++)
            if (w[i].st == NONE) {
                w[i] = (struct walker){ FALL, L->hatch_x, L->hatch_y + 6, 1, 0, 0, 0, false };
                released++;
                break;
            }
        until_next = rate;
    }
    for (int i = 0; i < MAXW; i++)
        if (w[i].st != NONE)
            step_walker(&w[i]);
    bool none_left = (released == L->count || all_go) && !alive();
    if (!ticks_left && alive()) {
        for (int i = 0; i < MAXW; i++)          /* time's up: everyone still out goes pop */
            if (w[i].st != NONE && w[i].st != HOME && w[i].st != SPLAT && w[i].st != POP) {
                w[i].st = POP;
                w[i].t = 0;
                lost++;
            }
    }
    if (none_left) {
        if (++alldone_t > 15) {
            level_over = true;
            still_drawn = false;
            level_finished();
            tone(saved >= L->need ? 79 : 48, 400);
        }
    }
}

/* ---- best scores ---- */
/* The most walkers got home on each level, kept in a small file beside the
 * game: "Waddlers Scores", 'WdS1' then one byte a level. */
static uint8_t best[NLEVELS];
static bool new_best;
static const uint8_t scores_name[] = "\x0f" "Waddlers Scores";

static void load_best(void)
{
    FSSpec spec;
    int16_t ref;
    if (FSMakeFSSpec(0, 0, scores_name, &spec) != noErr || FSpOpenDF(&spec, fsRdPerm, &ref) != noErr)
        return;
    uint8_t buf[4 + NLEVELS];
    int32_t n = sizeof buf;
    FSRead(ref, &n, buf);
    FSClose(ref);
    if (n >= 4 && !memcmp(buf, "WdS1", 4))
        for (int i = 0; i < NLEVELS && 4 + i < n; i++)
            best[i] = buf[4 + i] <= levels[i].count ? buf[4 + i] : 0;
}

static void save_best(void)
{
    FSSpec spec;
    int16_t ref;
    OSErr e = FSMakeFSSpec(0, 0, scores_name, &spec);
    if (e != noErr && e != fnfErr)
        return;
    e = FSpCreate(&spec, 0x4E665764 /* 'NfWd' */, 0x5764536B /* 'WdSk' */, smSystemScript);
    if ((e != noErr && e != dupFNErr) || FSpOpenDF(&spec, fsRdWrPerm, &ref) != noErr) {
        kprintf("Waddlers: can't save the best scores (error %d)\n", e);
        return;
    }
    uint8_t buf[4 + NLEVELS];
    memcpy(buf, "WdS1", 4);
    memcpy(buf + 4, best, NLEVELS);
    int32_t n = sizeof buf;
    FSWrite(ref, &n, buf);
    SetEOF(ref, sizeof buf);
    FSClose(ref);
}

static void level_finished(void)
{
    new_best = saved > best[lvl];
    if (new_best) {
        best[lvl] = (uint8_t)saved;
        save_best();
    }
}

/* ---- drawing ---- */
static PixMapHandle field_pm;
static uint8_t *field_px;               /* the PixMap's pixels: 4 bytes each, 0 R G B */

static void px(int x, int y, uint32_t c)
{
    if (x < 0 || x >= FW || y < 0 || y >= FH)
        return;
    uint8_t *p = field_px + (y * FW + x) * 4;
    p[0] = 0, p[1] = (uint8_t)(c >> 16), p[2] = (uint8_t)(c >> 8), p[3] = (uint8_t)c;
}

/* A walker, 7 wide and 10 tall, feet on row y. Art by letter:
 * h hat, s skin, b overalls, l legs/boots, w white, r red, k brick. */
static const char *const art_walk[2][10] = {
    { "  hhh  ", " hhhhh ", "  sss  ", "  sss  ", "  bbb  ", " sbbbs ", "  bbb  ", "  bbb  ", "  l l  ", " ll  l " },
    { "  hhh  ", " hhhhh ", "  sss  ", "  sss  ", "  bbb  ", "  bbs  ", "  bbb  ", "  bbb  ", "  ll   ", "  ll   " },
};
static const char *const art_stop[10] = {
    "  hhh  ", " hhhhh ", "  sss  ", "  sss  ", "  bbb  ", "sbbbbbs", "  bbb  ", "  bbb  ", " l   l ", "ll   ll",
};
static const char *const art_build[10] = {
    "  hhh  ", " hhhhh ", "  sss  ", "  sss  ", "  bbb  ", "  bbbsk", "  bbb k", "  bbb  ", "  l l  ", " ll ll ",
};
static const char *const art_dig[10] = {
    "       ", "       ", "  hhh  ", " hhhhh ", "  sss  ", " sbbbs ", " sbbbs ", "  bbb  ", " l   l ", "ll   ll",
};
static const char *const art_brolly[6] = {
    " rwrwr ", "rwrwrwr", "   l   ", "   l   ", "   l   ", "   l   ",
};

static uint32_t art_colour(char c)
{
    switch (c) {
    case 'h': return 0xf6c90e;
    case 's': return 0xf2c6a0;
    case 'b': return 0x2f6fd6;
    case 'l': return 0x3a2a20;
    case 'w': return 0xffffff;
    case 'r': return 0xe0352b;
    case 'k': return 0xd9784f;
    default:  return 0;
    }
}

static void sprite(const char *const *rows, int n, int x, int y, int dir)
{
    for (int j = 0; j < n; j++)
        for (int i = 0; i < 7; i++) {
            char c = rows[j][dir < 0 ? 6 - i : i];
            if (c != ' ')
                px(x - 3 + i, y - n + 1 + j, art_colour(c));
        }
}

static void draw_walker(const struct walker *k)
{
    switch (k->st) {
    case WALK:
        sprite(art_walk[(k->t / 2) & 1], 10, k->x, k->y, k->dir);
        break;
    case FALL:
        if (k->brolly && k->fallen > 14) {
            sprite(art_brolly, 6, k->x, k->y - 10, 1);
            sprite(art_stop, 10, k->x, k->y, k->dir);
        } else {
            sprite(art_walk[1], 10, k->x, k->y, k->dir);
        }
        break;
    case STOP:
        sprite(art_stop, 10, k->x, k->y, k->dir);
        break;
    case BUILD:
        sprite(art_build, 10, k->x, k->y, k->dir);
        break;
    case TUNNEL:
        sprite(art_walk[(k->t / 2) & 1], 10, k->x, k->y, k->dir);
        px(k->x + k->dir * 4, k->y - 4 + (k->t & 3), 0x777777);           /* the pick */
        break;
    case DIG:
        sprite(art_dig, 10, k->x, k->y, k->dir);
        break;
    case HOME:
        sprite(art_walk[k->t & 1], 10 - k->t / 2 > 0 ? 10 - k->t / 2 : 1, k->x, k->y, k->dir);
        break;
    case SPLAT:
    case POP:
        for (int i = 0; i < 8; i++) {
            int r = k->t / 2 + 1;
            int dx = (i % 3 - 1) * r + (i == 3 ? r : 0), dy = -(i / 3) * r / 2 - (k->st == POP ? k->t / 2 : 0);
            px(k->x + dx, k->y + dy, k->st == POP ? (i & 1 ? 0xffffff : 0xf6c90e) : (i & 1 ? 0x2f6fd6 : 0xf6c90e));
        }
        break;
    default:
        break;
    }
}

static void draw_hatch(void)
{
    const struct level *L = &levels[lvl];
    int x = L->hatch_x, y = L->hatch_y;
    for (int j = -4; j <= 4; j++)
        for (int i = -10; i <= 10; i++) {
            bool edge = j == -4 || j == 4 || i == -10 || i == 10;
            px(x + i, y + j, edge ? 0x4a2f1a : ((i + 10) % 5 == 0 ? 0x6b4423 : 0x8a5a33));
        }
    bool open = released < L->count || frame < 10;
    for (int i = -6; i <= 6; i++)
        px(x + i, y + 5, open ? 0x1a1a1a : 0x6b4423);
}

static void draw_hut(void)
{
    const struct level *L = &levels[lvl];
    int x = L->hut_x, y = L->hut_y;
    for (int j = 0; j < 12; j++)                    /* walls */
        for (int i = -8; i <= 8; i++)
            px(x + i, y - j, i == -8 || i == 8 ? 0x6b4423 : 0xc7924f);
    for (int j = 0; j < 7; j++)                     /* roof */
        for (int i = -10 + j; i <= 10 - j; i++)
            px(x + i, y - 12 - j, j == 0 ? 0x8c2b1e : 0xb23a28);
    uint32_t glow = (frame / 4) % 2 ? 0xffe28a : 0xffd45c;
    for (int j = 0; j < 8; j++)                     /* the door, lit */
        for (int i = -2; i <= 2; i++)
            px(x + i, y - j, glow);
    px(x - 5, y - 8, 0x5fd3ff);                     /* windows */
    px(x + 5, y - 8, 0x5fd3ff);
    px(x - 5, y - 7, 0x5fd3ff);
    px(x + 5, y - 7, 0x5fd3ff);
}

static void draw_field(void)
{
    if (!field_px)
        return;
    for (int y = 0; y < FH; y++)
        for (int x = 0; x < FW; x++)
            px(x, y, shade[y][x]);
    draw_hut();
    draw_hatch();
    for (int i = 0; i < MAXW; i++)
        if (w[i].st != NONE)
            draw_walker(&w[i]);
    GrafPtr port;
    GetPort(&port);
    Rect src = { 0, 0, FH, FW }, dst = { 0, 0, FH * SCALE, FW * SCALE };
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&black);
    RGBBackColor(&white);
    CopyBits(rd32(field_pm), port + 2, &src, &dst, 0 /* srcCopy */, 0);
}

static void text_at(int x, int y, const char *s)
{
    uint8_t p[256];
    MoveTo((int16_t)x, (int16_t)y);
    DrawString(nf_pstr(p, s));
}

static Rect button_rect(int i)
{
    Rect r = { (int16_t)(FH * SCALE + 6), (int16_t)(8 + i * 82), (int16_t)(FH * SCALE + 58), (int16_t)(8 + i * 82 + 76) };
    return r;
}

static void draw_panel(void)
{
    const struct level *L = &levels[lvl];
    char sig[160];
    ksnprintf(sig, sizeof sig, "%d %d %d %d %d %d %d %d %d %d %d %d %d", lvl, chosen, skills[0], skills[1], skills[2],
              skills[3], skills[4], alive(), saved, ticks_left / 15, rate, paused, level_over);
    if (!strcmp(sig, panel_sig))
        return;
    memcpy(panel_sig, sig, sizeof sig);
    Rect pr = { FH * SCALE, 0, WH, WW };
    RGBColor bg = { 0xd6d6, 0xd6d6, 0xdede }, ink = { 0x2020, 0x2020, 0x2828 }, sel = { 0xf6f6, 0xc9c9, 0x0e0e },
             face = { 0xefef, 0xefef, 0xf4f4 }, dim = { 0x8888, 0x8888, 0x9090 };
    RGBForeColor(&bg);
    PaintRect(&pr);
    char t[96];
    for (int i = 0; i < NSKILLS; i++) {
        Rect r = button_rect(i);
        RGBForeColor(i == chosen ? &sel : &face);
        PaintRoundRect(&r, 10, 10);
        RGBForeColor(&ink);
        FrameRoundRect(&r, 10, 10);
        RGBForeColor(skills[i] ? &ink : &dim);
        TextFace(bold);
        ksnprintf(t, sizeof t, "%d", skills[i]);
        uint8_t p[32];
        MoveTo((int16_t)(r.left + (76 - StringWidth(nf_pstr(p, t))) / 2), (int16_t)(r.top + 22));
        DrawString(p);
        TextFace(0);
        MoveTo((int16_t)(r.left + (76 - StringWidth(nf_pstr(p, skill_name[i]))) / 2), (int16_t)(r.top + 40));
        DrawString(p);
        ksnprintf(t, sizeof t, "%d", i + 1);
        RGBForeColor(&dim);
        text_at(r.left + 6, r.top + 14, t);
    }
    RGBForeColor(&ink);
    int sx = 8 + NSKILLS * 82 + 6;
    TextFace(bold);
    text_at(sx, FH * SCALE + 18, L->name);
    TextFace(0);
    int secs = ticks_left / 15;
    ksnprintf(t, sizeof t, "Out %d   Home %d, need %d", alive(), saved, L->need);
    text_at(sx, FH * SCALE + 36, t);
    ksnprintf(t, sizeof t, "Time %d:%02d   Rate %d%s", secs / 60, secs % 60, 100 - rate, paused ? "   Paused" : "");
    text_at(sx, FH * SCALE + 54, t);
}

static void draw_banner(void)
{
    const struct level *L = &levels[lvl];
    char a[96], b[96];
    if (level_over) {
        bool won = saved >= L->need;
        ksnprintf(a, sizeof a, won ? "Well done! %d of %d got home.%s" : "Only %d of %d got home.%s", saved, L->count,
                  new_best && saved ? " A new best!" : "");
        ksnprintf(b, sizeof b, won ? (lvl + 1 < NLEVELS ? "Click for the next level." : "That was the last level!")
                                   : "You needed %d. Click to try again.", L->need);
    } else if (intro > 0) {
        if (best[lvl])
            ksnprintf(a, sizeof a, "Level %d: %s   (best %d)", lvl + 1, L->name, best[lvl]);
        else
            ksnprintf(a, sizeof a, "Level %d: %s", lvl + 1, L->name);
        ksnprintf(b, sizeof b, "%s Get %d of %d home.", L->hint, L->need, L->count);
    } else {
        return;
    }
    uint8_t p[128];
    TextFace(bold);
    int wa = StringWidth(nf_pstr(p, a));
    TextFace(0);
    int wb = StringWidth(nf_pstr(p, b));
    int bw = (wa > wb ? wa : wb) + 40;
    Rect r = { 100, (int16_t)((WW - bw) / 2), 160, (int16_t)((WW + bw) / 2) };
    RGBColor card = { 0xffff, 0xfafa, 0xeaea }, ink = { 0x2020, 0x2020, 0x2828 };
    RGBForeColor(&card);
    PaintRoundRect(&r, 16, 16);
    RGBForeColor(&ink);
    FrameRoundRect(&r, 16, 16);
    TextFace(bold);
    text_at((WW - wa) / 2, 124, a);
    TextFace(0);
    text_at((WW - wb) / 2, 145, b);
}

static void draw_all(void)
{
    SetPort(win);
    if (intro > 0 || level_over) {
        if (!still_drawn) {
            draw_field();
            draw_banner();
            still_drawn = true;
        }
    } else {
        draw_field();
    }
    draw_panel();
}

/* ---- playing ---- */
static void click(Point where)
{
    GlobalToLocal(&where);
    if (level_over) {
        set_level(saved >= levels[lvl].need && lvl + 1 < NLEVELS ? lvl + 1 : lvl);
        frame = 0;
        return;
    }
    if (intro > 0) {
        intro = 0;
        still_drawn = false;
        return;
    }
    if (where.v >= FH * SCALE) {
        for (int i = 0; i < NSKILLS; i++) {
            Rect r = button_rect(i);
            if (PtInRect(where, &r)) {
                chosen = i;
                tone(72, 20);
            }
        }
        return;
    }
    int fx = where.h / SCALE, fy = where.v / SCALE;
    int best = -1, bd = 99;
    for (int i = 0; i < MAXW; i++) {
        struct walker *k = &w[i];
        if (k->st != WALK && k->st != FALL && k->st != BUILD && k->st != TUNNEL && k->st != DIG)
            continue;
        int dx = fx - k->x, dy = fy - (k->y - 5);
        int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (d < bd && d <= 7)
            bd = d, best = i;
    }
    if (best < 0 || !skills[chosen]) {
        if (best >= 0)
            tone(36, 40);
        return;
    }
    struct walker *k = &w[best];
    bool ok = true;
    switch (chosen) {
    case SK_BROLLY:
        ok = !k->brolly;
        k->brolly = true;
        break;
    case SK_STOPPER:
        ok = k->st == WALK || k->st == BUILD || k->st == TUNNEL || k->st == DIG;
        if (ok)
            k->st = STOP;
        break;
    case SK_BUILDER:
    case SK_TUNNEL:
    case SK_DIGGER:
        ok = k->st == WALK || ((k->st == BUILD || k->st == TUNNEL || k->st == DIG) &&
                               k->st != (chosen == SK_BUILDER ? BUILD : chosen == SK_TUNNEL ? TUNNEL : DIG));
        if (ok) {
            k->st = chosen == SK_BUILDER ? BUILD : chosen == SK_TUNNEL ? TUNNEL : DIG;
            k->t = 0;
            k->bricks = 0;
        }
        break;
    }
    if (ok) {
        skills[chosen]--;
        tone(67, 30);
    } else {
        tone(36, 40);
    }
}

static void update_menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), l = GetMenuHandle(M_LEVEL);
    CheckItem(g, I_PAUSE, paused);
    for (int i = 0; i < NLEVELS; i++)
        CheckItem(l, (int16_t)(i + 1), i == lvl);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_GAME:
        if (item == I_RESTART)
            set_level(lvl), frame = 0;
        else if (item == I_PAUSE)
            paused = !paused;
        else if (item == I_FASTER && rate > 10)
            rate -= 5;
        else if (item == I_SLOWER && rate < 90)
            rate += 5;
        else if (item == I_ALLGO && !level_over) {
            all_go = true;
            for (int i = 0; i < MAXW; i++)
                if (w[i].st != NONE && w[i].st != HOME && w[i].st != SPLAT && w[i].st != POP) {
                    w[i].st = POP;
                    w[i].t = 0;
                    lost++;
                }
        } else if (item == I_QUIT)
            quitting = true;
        break;
    case M_LEVEL:
        if (item >= 1 && item <= NLEVELS)
            set_level(item - 1), frame = 0;
        break;
    }
    HiliteMenu(0);
}

static void key(char ch)
{
    if (ch >= '1' && ch < '1' + NSKILLS)
        chosen = ch - '1';
    else if (ch == 'p' || ch == 'P' || ch == ' ')
        paused = !paused;
    else if (ch == '+' || ch == '=')
        do_command((int32_t)M_GAME << 16 | I_FASTER);
    else if (ch == '-')
        do_command((int32_t)M_GAME << 16 | I_SLOWER);
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr wp;
    int part = FindWindow(e->where, &wp);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(wp, e->where, &limit);
        break;
    }
    case inGoAway:
        if (TrackGoAway(wp, e->where))
            quitting = true;
        break;
    case inContent:
        if (wp != FrontWindow())
            SelectWindow(wp);
        else
            click(e->where);
        break;
    }
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quitting = true;
    return noErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    field_pm = NewPixMap32(FW, FH);
    if (!field_pm)
        return 1;
    field_px = Gn(rd32(rd32(field_pm)), FW * FH * 4);
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    ShowWindow(win);
    SelectWindow(win);
    if (SndNewChannel(&chan, squareWaveSynth, 0, 0) != noErr)
        chan = 0;
    load_best();
    set_level(0);

    uint32_t last = TickCount();
    while (!quitting) {
        EventRecord e;
        bool ev = WaitNextEvent(everyEvent, &e, 1, 0);
        uint32_t now = TickCount();
        if (now - last >= 4) {
            last = now;
            if (!paused && win == FrontWindow())
                tick();
            draw_all();
        }
        if (!ev)
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            if (e.modifiers & cmdKey) {
                update_menus();
                do_command(MenuKey((int16_t)(e.message & charCodeMask)));
            } else {
                key((char)(e.message & charCodeMask));
            }
            break;
        case updateEvt:
            SetPort(win);
            BeginUpdate(win);
            still_drawn = false;
            panel_sig[0] = 0;
            draw_all();
            EndUpdate(win);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    if (chan)
        SndDisposeChannel(chan, true);
    DisposeWindow(win);
    DisposePixMap32(field_pm);
    return 0;
}
