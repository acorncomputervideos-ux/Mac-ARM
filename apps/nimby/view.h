#pragma once
/*
 * What Nimby shows (0.991; original code; docs/NIMBY.md): a picture 476 dots
 * by 308 in 128 colours, which the window doubles. The first 64 are the
 * town's, and change with the season and the hour; the other 64 are the
 * same, unchanged, for the panels. The pictures are art.py's. Nothing here
 * is the Toolbox's, so tests/host/nimby_look.c can make a picture on a PC.
 */
enum { SW_ = 476, SH_ = 308, UI = 64 };
static int VX = 84, VY = 18, VW = SW_ - 84, VH = 274;  /* where the town is seen */
enum { INK = 1, G1, G2, G3, G4, G5, WHITE, GR0, GR1, GR2, GR3, T0, T1, T2, T3, W0, W1, W2, W3, SAND, SAND2, B0, B1, B2, N0, N1, N2, Y0, Y1, Y2, OR,
       A0, A1, A2, P0, P1, C0, C1, PINK, WIN, WIN2, BEACON, R0, R1, LINE, D1, D0, F0, F1, F2, S0, S1, TAN, DEEP, SNOW, V0, LIME, SKY, MOSS, GOLD, WINE, SL0, OLIVE };
static uint8_t scr[SH_][SW_];
static uint32_t pal[128], pal_base[64];
struct pic { const uint8_t *px; int16_t w, h, ox, oy, smoke[6]; };
enum { PICS = 200 };
static struct pic pics[PICS];
static char pic_name[PICS][9];
static int npics;
static const uint8_t *letters;
static int cx0, cy0, cx1 = SW_, cy1 = SH_;      /* where may be drawn */

/* ---- the pictures ---- */
static int le16(const uint8_t *b) { return (int16_t)(b[0] | b[1] << 8); }
static const struct pic *find(const char *name)
{
    for (int i = 0; i < npics; i++)
        if (!strcmp(pic_name[i], name))
            return &pics[i];
    return &pics[0];
}
static const struct pic *find_n(const char *name, int n)
{
    char t[16];
    int k = 0;
    while (name[k])
        t[k] = name[k], k++;
    if (n >= 10)
        t[k++] = (char)('0' + n / 10);
    t[k++] = (char)('0' + n % 10), t[k] = 0;
    return find(t);
}
static const struct pic *p_zone[3][4][6], *p_empty[3], *p_grass[4], *p_trees[4], *p_water[16], *p_road[16], *p_wire[16], *p_over[2], *p_bridge[2], *p_car[8], *p_flame[3],
    *p_rubble[2], *p_puff[4], *p_twist[3], *p_cat[16], *p_wind[3], *p_kind[KINDS], *p_tool[TOOLS], *p_bolt, *p_boat[2];
static int n_zone[3][4];
static bool v_start(const uint8_t *b)
{
    npics = MIN(le16(b), (int)PICS);
    const uint8_t *h = b + 2, *after = h + npics * 32, *dots = after + 960 + 192;
    for (int i = 0; i < npics; i++, h += 32) {
        memcpy(pic_name[i], h, 8), pic_name[i][8] = 0;
        pics[i] = (struct pic){ dots + c_get(h + 28), (int16_t)le16(h + 8), (int16_t)le16(h + 10), (int16_t)le16(h + 12), (int16_t)le16(h + 14), { 0 } };
        for (int k = 0; k < 6; k++)
            pics[i].smoke[k] = (int16_t)le16(h + 16 + 2 * k);
    }
    letters = after;
    for (int i = 0; i < 64; i++)
        pal_base[i] = (uint32_t)after[960 + i * 3] << 16 | (uint32_t)after[961 + i * 3] << 8 | after[962 + i * 3], pal[UI + i] = pal[i] = pal_base[i];
    static const char *const zone[3] = { "home", "shop", "work" }, *const empty[3] = { "zhome", "zshop", "zwork" };
    for (int z = 0; z < 3; z++) {
        p_empty[z] = find(empty[z]);
        for (int l = 0; l < 4; l++)
            for (int i = 0; i < 6; i++) {
                char t[9];
                memcpy(t, zone[z], 4), t[4] = (char)('1' + l), t[5] = (char)('a' + i), t[6] = 0;
                const struct pic *p = find(t);
                if (p == pics && strcmp(t, pic_name[0]))
                    break;
                p_zone[z][l][n_zone[z][l]++] = p;
            }
    }
    for (int i = 0; i < 16; i++)
        p_water[i] = find_n("water", i), p_road[i] = find_n("road", i), p_wire[i] = find_n("wire", i);
    for (int i = 0; i < 8; i++)
        p_car[i] = find_n("car", i);
    for (int i = 0; i < 4; i++)
        p_grass[i] = find_n("grass", i), p_trees[i] = find_n("trees", i), p_puff[i] = find_n("puff", i);
    for (int i = 0; i < 3; i++)
        p_flame[i] = find_n("flame", i), p_twist[i] = find_n("twist", i), p_wind[i] = find_n("wind", i);
    for (int i = 0; i < 2; i++)
        p_over[i] = find_n("over", i), p_bridge[i] = find_n("bridge", i), p_rubble[i] = find_n("rubble", i), p_boat[i] = find_n("boat", i);
    static const struct { uint8_t k; const char *n; } kinds[] = { { K_PARK, "park" }, { K_FOUNTAIN, "fountain" }, { K_POLICE, "police" }, { K_FIRE, "fire" }, { K_SCHOOL, "school" },
        { K_COAL, "coal" }, { K_STADIUM, "stadium" }, { K_HALL, "hall" }, { K_STATUE, "statue" }, { K_WIND, "wind0" } };
    for (unsigned i = 0; i < sizeof kinds / sizeof *kinds; i++)
        p_kind[kinds[i].k] = find(kinds[i].n);
    static const char *const tools[TOOLS] = { "ilook", "iclear", "iroad", "iwire", "ihome", "ishop", "iwork", "ipark", "ipolice", "ifire", "ischool", "icoal", "iwind", "istadium", "ihall",
                                              "istatue" };
    for (int i = 0; i < TOOLS; i++) {
        char t[9];                      /* names are eight letters at most */
        int k = 0;
        for (; tools[i][k] && k < 8; k++)
            t[k] = tools[i][k];
        t[k] = 0, p_tool[i] = find(t);
    }
    static const char *const hex = "0123456789abcdef";
    for (int i = 0; i < 16; i++)
        p_cat[i] = find((char[]){ 'c', 'a', 't', hex[i], 0 });
    p_bolt = find("ibolt");
    return npics > 100;
}

/* ---- marks ---- */
static void clip(int x, int y, int w, int h) { cx0 = MAX(x, 0), cy0 = MAX(y, 0), cx1 = MIN(x + w, (int)SW_), cy1 = MIN(y + h, (int)SH_); }
static void unclip(void) { clip(0, 0, SW_, SH_); }
static void dot(int x, int y, int c) { if (x >= cx0 && x < cx1 && y >= cy0 && y < cy1) scr[y][x] = (uint8_t)c; }
static void box(int x, int y, int w, int h, int c)
{
    int x0 = MAX(x, cx0), x1 = MIN(x + w, cx1);
    for (int j = MAX(y, cy0); x0 < x1 && j < MIN(y + h, cy1); j++)
        memset(&scr[j][x0], c, (size_t)(x1 - x0));
}
static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static void shade(int x, int y, int w, int h, int a, int b, int t0, int t1)     /* from a to b, dotted, down */
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            dot(x + i, y + j, bayer[y + j & 3][x + i & 3] < t0 + (t1 - t0) * j / h ? b : a);
}
/* from, to: draw only those columns of it. add: to every colour. thin: every other dot */
static void put_part(const struct pic *p, int x, int y, int from, int to, int add, bool thin)
{
    int left = x - p->ox, top = y - p->oy, i0 = MAX(MAX(from, cx0) - left, 0), i1 = MIN(MIN(to, cx1) - left, (int)p->w);
    for (int j = MAX(cy0 - top, 0); j < MIN(cy1 - top, (int)p->h); j++) {
        const uint8_t *s = p->px + j * p->w;
        uint8_t *d = &scr[top + j][0] + left;
        for (int i = i0; i < i1; i++)
            if (s[i] && !(thin && (left + i + top + j) & 1))
                d[i] = (uint8_t)(s[i] + add);
    }
}
static void put(const struct pic *p, int x, int y) { put_part(p, x, y, -999, 9999, 0, false); }
static void put_ui(const struct pic *p, int x, int y) { put_part(p, x + p->ox, y + p->oy, -999, 9999, UI, false); }
static int width(const char *s)
{
    int w = 0;
    for (; *s; s++)
        w += letters[10 * ((*s < 32 || *s > 126 ? '?' : *s) - 32)] + 1;
    return w - (w > 0);
}
static int text(int x, int y, const char *s, int c)     /* y: the top; gives where it ends */
{
    for (; *s; s++) {
        const uint8_t *g = letters + 10 * ((*s < 32 || *s > 126 ? '?' : *s) - 32);
        for (int j = 0; j < 9; j++)
            for (int i = 0; i < g[0]; i++)
                if (g[1 + j] >> i & 1)
                    dot(x + i, y + j, c);
        x += g[0] + 1;
    }
    return x;
}
static void centre(int x, int y, const char *s, int c) { text(x - width(s) / 2, y, s, c); }
static void right(int x, int y, const char *s, int c) { text(x - width(s), y, s, c); }
static void shadowed(int x, int y, const char *s, int c) { text(x + 1, y + 1, s, UI + INK), text(x, y, s, c); }
static void wrapped(int x, int y, int w, const char *s, int c)
{
    char line[120];
    while (*s) {
        int n = 0, last = 0;
        while (s[n] && n < 118) {
            line[n] = s[n], line[n + 1] = 0;
            if (width(line) > w)
                break;
            n++;
            if (s[n] == ' ' || !s[n])
                last = n;
        }
        if (!last)
            last = MAX(n, 1);
        memcpy(line, s, (size_t)last), line[last] = 0;
        text(x, y, line, c), y += 10;
        s += last;
        while (*s == ' ')
            s++;
    }
}
static void number(char *t, int64_t v, bool money)      /* 1,234,567 */
{
    char b[32];
    int n = 0, k = 0;
    bool neg = v < 0;
    if (neg)
        v = -v;
    do {
        if (n % 4 == 3)
            b[n++] = ',';
        b[n++] = (char)('0' + v % 10), v /= 10;
    } while (v);
    if (neg)
        t[k++] = '-';
    if (money)
        t[k++] = '~';                   /* a pound, in these letters */
    while (n)
        t[k++] = b[--n];
    t[k] = 0;
}
static void raised(int x, int y, int w, int h, bool in)         /* a slab */
{
    int a = in ? G2 : WHITE, b = in ? WHITE : G2;
    box(x, y, w, h, UI + INK);
    box(x + 1, y + 1, w - 2, h - 2, UI + (in ? G3 : G4));
    box(x + 1, y + 1, w - 2, 1, UI + a), box(x + 1, y + 1, 1, h - 2, UI + a);
    box(x + 1, y + h - 2, w - 2, 1, UI + b), box(x + w - 2, y + 1, 1, h - 2, UI + b);
}

/* ---- the state of what is seen ---- */
enum { M_TOWN, M_POWER, M_TRAFFIC, M_SMOKE, M_CRIME, M_VALUE, M_POLICE, M_FIRES, M_SCHOOLS, MAPS };
static const char *const map_name[MAPS] = { "Town", "Power", "Traffic", "Smoke", "Crime", "Land value", "Police", "Fire cover", "Schools" };
enum { P_NONE, P_TITLE, P_NEW, P_BUDGET, P_GRAPHS, P_PEOPLE, P_LOOK, P_DISK };
enum { U_NONE, U_TOOL, U_SPEED = 40, U_MAP = 50, U_MINI, U_NEWS, U_CLOSE, U_BUDGET, U_GRAPHS, U_PEOPLE, U_START, U_LAND = 60, U_HARD = 70, U_ANOTHER = 80, U_TAX = 81, U_FUND = 82, U_LOAN = 86,
       U_PANEL, U_T_NEW, U_T_SAMPLE, U_T_OPEN, U_NAME };
static struct city town, plan_land;     /* plan_land: a look at what a new one would have */
static struct {
    int x, y;                           /* the middle of the view, in dots of the whole town's picture */
    int tool, map, speed, panel, down;  /* down: the button held */
    int hx, hy;                         /* the square under the pointer; -1: none */
    int frame, land, hard, news_at;
    bool night, seasons, stats_soon;
    int look_x, look_y;
    char hint[80];
    int hint_for;
    char name[24];
    uint32_t seed;
} see = { .x = 0, .y = CN * 8, .speed = 1, .hx = -1, .seasons = true };
static uint16_t plan[CN * CN];
static int nplan, plan_cost;
static bool plan_bad;
static struct { int16_t id, x, y, w, h; } hot[60];
static int nhot;
static void button_at(int id, int x, int y, int w, int h)
{
    if (nhot < 60)
        hot[nhot].id = (int16_t)id, hot[nhot].x = (int16_t)x, hot[nhot].y = (int16_t)y, hot[nhot].w = (int16_t)w, hot[nhot++].h = (int16_t)h;
}
static int hit(int x, int y)
{
    for (int i = nhot - 1; i >= 0; i--)
        if (x >= hot[i].x && y >= hot[i].y && x < hot[i].x + hot[i].w && y < hot[i].y + hot[i].h)
            return hot[i].id;
    return U_NONE;
}
static void push(int id, int x, int y, int w, int h, const char *s, bool on)
{
    bool in = see.down == id || on;
    raised(x, y, w, h, in);
    centre(x + w / 2 + (see.down == id), y + (h - 7) / 2 + (see.down == id), s, UI + (on ? WHITE : INK));
    button_at(id, x, y, w, h);
}

/* ---- the season and the hour ---- */
static uint32_t blend(uint32_t a, uint32_t b, int t)    /* t of 256 */
{
    uint32_t r = 0;
    for (int s = 0; s < 24; s += 8)
        r |= (uint32_t)(((int)(a >> s & 255) * (256 - t) + (int)(b >> s & 255) * t) / 256) << s;
    return r;
}
static void colours(const struct city *c)
{
    static const int16_t snow[13] = { 256, 230, 70, 0, 0, 0, 0, 0, 0, 0, 0, 130, 256 }, gold[13] = { 40, 0, 0, 0, 0, 0, 0, 0, 40, 200, 256, 160, 40 };
    static const uint32_t white[8] = { 0xa8b8cc, 0xc4d0de, 0xdce4ee, 0xf0f4fa, 0x4a5c5c, 0x7c9494, 0xb8c8cc, 0xeef4f8 };
    static const uint32_t autumn[8] = { 0x55703a, 0x708444, 0x8c9c50, 0xa8ac58, 0x5c3426, 0x94502a, 0xc87a34, 0xe4a848 };
    int m = c->month % 12, f = c->phase * 16, s = see.seasons ? (snow[m] * (256 - f) + snow[m + 1] * f) / 256 : 0, g = see.seasons ? (gold[m] * (256 - f) + gold[m + 1] * f) / 256 : 0;
    for (int i = 0; i < 64; i++) {
        uint32_t v = pal_base[i];
        if (i >= GR0 && i <= T3)
            v = blend(blend(v, autumn[i - GR0], g * (i < T0 ? 120 : 240) / 256), white[i - GR0], s * (i < T0 ? 230 : 170) / 256);
        if (see.night) {
            static const uint32_t dark = 0x10143c;
            if (i == WIN2)
                v = 0xffe48a;
            else if (i != BEACON && !(i >= F0 && i <= F2) && i != LINE)
                v = blend(v, dark, i == WIN ? 90 : 150);
        }
        pal[i] = v;
    }
}

/* ---- the town ---- */
static void spot(int tx, int ty, int *x, int *y)        /* where a square's top corner is seen */
{
    *x = VX + VW / 2 + (tx - ty) * 16 - see.x, *y = VY + VH / 2 + (tx + ty) * 8 - see.y;
}
static void square_at(int x, int y, int *tx, int *ty)   /* and back */
{
    int wx = x - VX - VW / 2 + see.x, wy = y - VY - VH / 2 + see.y;
    *tx = (wx + 2 * wy) >> 5, *ty = (2 * wy - wx) >> 5;
}
static int sides(const struct city *c, int x, int y, bool (*is)(int), bool edge)
{
    int m = 0;
    for (int d = 0; d < 4; d++) {
        int nx = x + c_dx[d], ny = y + c_dy[d];
        if (c_in(nx, ny) ? is(c->kind[ny][nx]) : edge)
            m |= 1 << d;
    }
    return m;
}
static bool is_land(int k) { return k != K_WATER && k != K_BRIDGE; }
static void tint(int x, int y, int a, int b, int t)     /* a square in dots of two colours */
{
    for (int j = 0; j < 16; j++) {
        int half = j < 8 ? 2 * j + 2 : 2 * (16 - j) ;
        for (int i = -half; i < half; i++)
            dot(x + i, y + j, bayer[y + j & 3][x + i & 3] < t ? b : a);
    }
}
static void edge_of(int x, int y, int c)
{
    for (int j = 0; j < 8; j++)
        for (int k = 0; k < 2; k++)
            dot(x + 2 * j + k, y + j, c), dot(x - 1 - 2 * j - k, y + j, c), dot(x + 2 * j + k, y + 15 - j, c), dot(x - 1 - 2 * j - k, y + 15 - j, c);
}
static bool looked_after(int k) { return c_zone(k) || (k >= K_POLICE && k != K_COAL && k != K_WIND); }  /* wants electricity */
/* For the maps: 0 to 255; -1: nothing to say. *good: more is better */
static int measure(const struct city *c, int map, int x, int y, bool *good)
{
    int k = c->kind[y][x];
    *good = map >= M_VALUE;
    switch (map) {
    case M_TRAFFIC: return c_road(k) ? MIN(c->traffic[y][x] * 2, 255) : -1;
    case M_SMOKE:   return MIN(c->smoke[y][x] * 2, 255);
    case M_CRIME:   return MIN(c->crime[y][x] * 2, 255);
    case M_VALUE:   return MIN(c->value[y][x] * 2, 255);
    case M_POLICE:  return c->cover[0][y][x];
    case M_FIRES:   return c->cover[1][y][x];
    case M_SCHOOLS: return c->cover[2][y][x];
    default:        return -1;
    }
}
static const uint8_t ramp[2][6] = { { G4, Y2, Y1, OR, B2, WINE }, { G2, A0, A1, C1, LIME, Y2 } };
static void ramp_at(int v, bool good, int *a, int *b, int *t)
{
    int i = v * 5 / 256;
    *a = ramp[good][i], *b = ramp[good][i + 1], *t = (v * 5 - i * 256) / 16;
}
static uint32_t scatter(int a, int b) { uint32_t h = (uint32_t)a * 0x9e3779b1u ^ (uint32_t)b * 0x85ebca77u; h ^= h >> 13, h *= 0x2c1b3c6du; return h ^ h >> 15; }
static void cars(const struct city *c, int tx, int ty, int x, int y)
{
    int busy = c->traffic[ty][tx], m = sides(c, tx, ty, c_road, true), k = c->kind[ty][tx];
    if (busy < 6)
        return;
    for (int way = 0; way < 2; way++) {
        if (!(m & (way ? 5 : 10)))
            continue;
        int along = way ? ty : tx, across = way ? tx : ty, gap = busy > 90 ? 24 : busy > 45 ? 48 : busy > 18 ? 96 : 176;
        for (int lane = -1; lane < 2; lane += 2) {
            int t = (see.frame * (busy > 90 ? 1 : 2) / 2 + (int)(scatter(across, way * 2 + (lane > 0)) % 1000)) % gap, g = along * 16;
            /* cars are at t + n gap, or the other way at -t + n gap */
            int first = lane > 0 ? t : gap - t, n = (g - first + gap * 100) / gap - 100;
            for (int i = n; i <= n + 16 / gap + 1; i++) {
                int at = first + i * gap - g;
                if (at < 0 || at >= 16)
                    continue;
                int a = at - 8, b = lane * 3, dx = way ? b - a : a - b, dy = (a + b) / 2;
                if (way)
                    dx = (lane > 0 ? -3 : 3) - a, dy = ((lane > 0 ? -3 : 3) + a) / 2;
                put(p_car[(scatter(i, across * 4 + way * 2 + (lane > 0)) & 3) * 2 + (unsigned)way], x + dx, y + dy - (k == K_BRIDGE ? 4 : 0));
            }
        }
    }
}
static void smoke(const struct pic *p, int x, int y, int tx, int ty)
{
    for (int k = 0; k < 3; k++) {
        if (p->smoke[2 * k] == 999)
            break;
        for (int i = 0; i < 4; i++) {
            int age = (see.frame + i * 16 + (int)(scatter(tx * 3 + k, ty) & 63)) % 64;
            const struct pic *q = p_puff[age / 16];
            if (age > 52 && see.frame + i & 1)
                continue;
            put(q, x + p->smoke[2 * k] + q->ox - q->w / 2 + age * age / 220, y + p->smoke[2 * k + 1] + q->oy - q->h / 2 - age / 2);
        }
    }
}
static const struct pic *picture_of(const struct city *c, int tx, int ty)      /* a building's */
{
    int k = c->kind[ty][tx], lvl = c->lvl[ty][tx];
    unsigned v = c->var[ty][tx];
    return c_zone(k) ? lvl ? p_zone[k - K_HOME][lvl - 1][v % (unsigned)n_zone[k - K_HOME][lvl - 1]] : p_empty[k - K_HOME] : k == K_WIND ? p_wind[(see.frame / 3 + (int)v) % 3] : p_kind[k];
}
/* The giant cat, his feet at (x, y); his pictures face right. */
static void draw_cat(const struct c_actor *a, int x, int y)
{
    int t = a->ticks, k;
    switch (a->pose) {
    case CAT_WALK:   k = t & 7; break;
    case CAT_SIT:    k = t % 17 < 2 ? 10 : 8 + (t / 4 & 1); break;
    case CAT_WASH:   k = 11 + (t / 2 & 1); break;
    case CAT_CROUCH: k = 13, x += t & 1 ? 1 : -1; break;            /* the wiggle */
    case CAT_LAND:   k = 15; break;
    case CAT_LEAP:   k = a->left < 4 ? 15 : 14; break;
    default:         k = 14; break;
    }
    const struct pic *p = p_cat[k];
    int w = a->high > 60 ? 0 : 38 - a->high / 3;                    /* his shadow, dotted */
    for (int j = -w / 4; j <= w / 4; j++)
        for (int i = -w; i <= w; i++)
            if (i * i + 16 * j * j <= w * w && (x + i + y + j) & 1)
                dot(x + i, y + j, INK);
    int left = x - (a->back ? p->w - 1 - p->ox : p->ox), top = y - a->high - p->oy + 2;
    for (int j = 0; j < p->h; j++)
        for (int i = 0; i < p->w; i++) {
            int v = p->px[j * p->w + (a->back ? p->w - 1 - i : i)];
            if (v)
                dot(left + i, top + j, v);
        }
    if (a->pose == CAT_LAND)                                        /* dust */
        for (int i = 0; i < 6; i++)
            put(p_puff[MIN(3, 5 - a->left)], x + (i - 3) * 14 + 7, y + (i & 1) * 5 - (5 - a->left) * 2);
}
static void draw_town(const struct city *c)
{
    clip(VX, VY, VW, VH);
    /* beyond the map: a dark sea, dotted */
    shade(VX, VY, VW, VH, A0, W0, 3, 9);
    int y0 = see.y - VH / 2, s0 = MAX(y0 / 8 - 3, 0), s1 = MIN((y0 + VH) / 8 + 16, 2 * CN - 2), blink = see.frame / 8 & 1;
    bool plain = see.map == M_TOWN;
    for (int pass = 0; pass < 2; pass++)
        for (int s = s0; s <= s1; s++)
            for (int tx = MAX(s - CN + 1, 0); tx <= MIN(s, CN - 1); tx++) {
                int ty = s - tx, x, y, k = c->kind[ty][tx];
                spot(tx, ty, &x, &y);
                if (x < VX - 48 || x > VX + VW + 48)
                    continue;
                unsigned v = c->var[ty][tx];
                if (!pass) {
                    if (tx == CN - 1 || ty == CN - 1) {         /* the edge of the world is cut like a cake */
                        for (int i = 0; i < 16; i++)
                            for (int j = 0; j < 9; j++) {
                                if (ty == CN - 1)
                                    dot(x - 16 + i, y + 9 + i / 2 + j, k == K_WATER ? j < 4 ? W1 : W0 : j < 2 ? N2 : j < 6 ? N1 : N0);
                                if (tx == CN - 1)
                                    dot(x + i, y + 16 - i / 2 + j, k == K_WATER ? W0 : j < 2 ? N1 : N0);
                            }
                    }
                    if (k == K_WATER) {
                        put(p_water[sides(c, tx, ty, is_land, false)], x, y);
                        uint32_t h = scatter(tx + see.frame / 10 * 7, ty);     /* it glints */
                        if (h % 5 == 0) {
                            int gx = x - 8 + (int)(h >> 8 & 15), gy = y + 5 + (int)(h >> 14 & 7);
                            dot(gx, gy, W3), dot(gx + 1, gy, W3), dot(gx + 2, gy, W3);
                        }
                        continue;
                    }
                    if (k == K_BRIDGE) {
                        put(p_bridge[sides(c, tx, ty, c_road, false) & 10 ? 0 : 1], x, y);
                        continue;
                    }
                    if (!plain) {
                        bool good;
                        int m = measure(c, see.map, tx, ty, &good), a, b, t;
                        if (see.map == M_POWER) {
                            bool on = c->power[ty][tx], wants = looked_after(k);
                            tint(x, y, wants ? on ? Y1 : blink ? B2 : B1 : k == K_COAL || k == K_WIND ? WHITE : c_wired(k) ? OR : c_road(k) ? G3 : MOSS, wants && on ? Y2 : GR0, c_wired(k) ? 5 : 3);
                        } else if (m < 0) {
                            tint(x, y, MOSS, GR0, 6);
                        } else {
                            ramp_at(m, good, &a, &b, &t);
                            tint(x, y, a, b, t);
                        }
                        if (c_road(k) && see.map != M_TRAFFIC)
                            tint(x, y, G2, G3, 8);
                        else if (k >= K_HOME && !c->part[ty][tx])
                            edge_of(x, y, INK);
                        continue;
                    }
                    if (c_road(k))
                        put(p_road[sides(c, tx, ty, c_road, true)], x, y);
                    else if (k == K_RUBBLE)
                        put(p_rubble[v & 1], x, y);
                    else if (k < K_HOME && k != K_FLAME)
                        put(p_grass[v & 3], x, y);
                    continue;
                }
                if (k == K_FLAME) {
                    put(p_flame[(see.frame / 3 + (int)v) % 3], x, y);
                    const struct pic *q = p_puff[(see.frame / 6 + (int)v) & 3];
                    put(q, x + q->ox - 4 + (int)(v & 7), y + q->oy - 22 - see.frame % 24);
                    continue;
                }
                if (!plain) {
                    if (k == K_BRIDGE || see.map != M_TRAFFIC || !c_road(k))
                        continue;
                }
                if (c_road(k))
                    cars(c, tx, ty, x, y);
                if (k == K_ROADWIRE)
                    put(p_over[sides(c, tx, ty, c_wired, false) & 10 ? 0 : 1], x, y);
                else if (k == K_WIRE)
                    put(p_wire[sides(c, tx, ty, c_wired, false)], x, y);
                else if (k == K_TREES)
                    put(p_trees[v & 3], x, y);
                if (k < K_HOME)
                    continue;
                int lvl = c->lvl[ty][tx], n = c_size(k, lvl), px = c->part[ty][tx] & 3, py = c->part[ty][tx] >> 2;
                if (px != n - 1 && py != n - 1)
                    continue;           /* the front squares draw it, each its own strip */
                const struct pic *p = picture_of(c, tx, ty);
                int bx = x - (px - py) * 16, by = y - (px + py) * 8;
                put_part(p, bx, by, px == n - 1 && py == n - 1 ? n == 1 ? -999 : x - 16 : py == n - 1 ? px ? x - 16 : -999 : x, px == n - 1 && py == n - 1 ? n == 1 ? 9999 : x + 16
                         : px == n - 1 ? py ? x + 16 : 9999 : x, 0, false);
                if (px == n - 1 && py == n - 1) {
                    if (c->power[ty][tx] || k == K_COAL)
                        smoke(p, bx, by, tx, ty);
                    if (!c->power[ty][tx] && looked_after(k) && see.panel != P_TITLE && !blink)
                        put(p_bolt, bx + p_bolt->ox - 4, by + p_bolt->oy + n * 8 - 6);
                }
            }
    if (c->act.kind) {                  /* a visitor */
        int fx = c->act.x, fy = c->act.y, x = VX + VW / 2 + (fx - fy) / 16 - see.x, y = VY + VH / 2 + (fx + fy) / 32 - see.y;
        if (c->act.kind == 2) {
            draw_cat(&c->act, x, y);
        } else {
            const struct pic *p = p_twist[see.frame / 2 % 3];
            put(p, x, y - p->h + 4 + p->oy);
        }
    }
}
/* The square of whatever is seen at (x, y): a tower hides what is behind it. */
static void seen_at(const struct city *c, int x, int y, int *tx, int *ty)
{
    int gx, gy;
    square_at(x, y, &gx, &gy);
    for (int s = MIN(gx + gy + 16, 2 * CN - 2); see.map == M_TOWN && s >= MAX(gx + gy - 4, 0); s--)
        for (int i = MAX(s - CN + 1, 0); i <= MIN(s, CN - 1); i++) {
            int j = s - i, sx, sy;
            if (c->kind[j][i] < K_HOME || c->part[j][i])
                continue;
            const struct pic *p = picture_of(c, i, j);
            spot(i, j, &sx, &sy);
            int a = x - sx + p->ox, b = y - sy + p->oy;
            if (a >= 0 && b >= 0 && a < p->w && b < p->h && p->px[b * p->w + a]) {
                *tx = i, *ty = j;
                return;
            }
        }
    *tx = gx, *ty = gy;
}
static void draw_plan(const struct city *c)     /* what the tool would do */
{
    clip(VX, VY, VW, VH);
    if (see.hx < 0 || see.panel)
        return;
    int x, y, tool = see.tool, kind = c_tools[tool].kind;
    int size = kind < 0 || tool == T_CLEAR ? 1 : c_size(kind, 0);
    for (int i = 0; i < nplan; i++) {
        int tx = plan[i] % CN, ty = plan[i] / CN;
        for (int k = 0; k < size * size; k++) {
            spot(tx + k % size, ty + k / size, &x, &y);
            if (plan_bad && nplan == 1) {
                edge_of(x, y, B2);
                continue;
            }
            for (int j = 0; j < 16; j++) {
                int half = j < 8 ? 2 * j + 2 : 2 * (16 - j);
                for (int q = -half; q < half; q++)
                    if ((x + q + y + j) & 1)
                        dot(x + q, y + j, plan_bad ? B2 : tool == T_CLEAR ? OR : WHITE);
            }
        }
        if (size > 1 || (tool >= T_PARK && nplan == 1)) {
            spot(tx, ty, &x, &y);
            if (p_kind[kind] && !plan_bad)
                put_part(p_kind[kind], x, y, -999, 9999, 0, true);
        }
    }
    if (!nplan) {
        int tx = see.hx, ty = see.hy;
        spot(tx, ty, &x, &y);
        edge_of(x, y, UI + WHITE);
        return;
    }
    if (plan_cost) {
        char t[24];
        spot(plan[nplan - 1] % CN, plan[nplan - 1] / CN, &x, &y);
        number(t, plan_cost, true);
        int w = width(t) + 6, by = MAX(y - 14, VY + 1);
        box(x - w / 2, by, w, 11, UI + INK), box(x - w / 2 + 1, by + 1, w - 2, 9, UI + (plan_cost > c->money ? B2 : Y2));
        centre(x, by + 2, t, UI + (plan_cost > c->money ? WHITE : INK));
    }
}

/* ---- the panels ---- */
static const char *const month_name[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
static int add(char *t, int n, const char *s) { while (*s) t[n++] = *s++; t[n] = 0; return n; }
static int add_n(char *t, int n, int64_t v, bool money) { char b[32]; number(b, v, money); return add(t, n, b); }
static void draw_mini(const struct city *c, int x0, int y0)     /* a dot to a square */
{
    static const uint8_t col[KINDS] = { GR2, T1, W1, N1, F1, G4, G4, N0, G4, GR3, SKY, GOLD, LIME, LIME, A0, B2, Y2, INK, WHITE, P1, WHITE, GOLD };
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int k = c->kind[y][x], v = col[k];
            bool good;
            if (c_zone(k) && c->lvl[y][x])
                v = k == K_HOME ? (c->lvl[y][x] > 2 ? DEEP : GR0) : k == K_SHOP ? A1 : N2;
            if (see.map && k != K_WATER) {
                int m = measure(c, see.map, x, y, &good), a, b, t;
                if (see.map == M_POWER)
                    v = looked_after(k) ? c->power[y][x] ? Y1 : B2 : k == K_COAL || k == K_WIND ? WHITE : c_wired(k) ? OR : MOSS;
                else if (m < 0)
                    v = MOSS;
                else
                    ramp_at(m, good, &a, &b, &t), v = bayer[y & 3][x & 3] < t ? b : a;
            }
            scr[y0 + y][x0 + x] = (uint8_t)(UI + v);
        }
    if (c->act.kind && see.frame & 4)
        box(x0 + c->act.x / 256 - 1, y0 + c->act.y / 256 - 1, 3, 3, UI + (c->act.kind == 2 ? PINK : WHITE));
    int corner[5][2];                   /* what is in view */
    for (int i = 0; i < 4; i++)
        square_at(VX + (i == 1 || i == 2 ? VW : 0), VY + (i > 1 ? VH : 0), &corner[i][0], &corner[i][1]);
    corner[4][0] = corner[0][0], corner[4][1] = corner[0][1];
    clip(x0, y0, CN, CN);
    for (int i = 0; i < 4; i++) {
        int dx = corner[i + 1][0] - corner[i][0], dy = corner[i + 1][1] - corner[i][1], n = MAX(MAX(ABS(dx), ABS(dy)), 1);
        for (int k = 0; k <= n; k++)
            dot(x0 + corner[i][0] + dx * k / n, y0 + corner[i][1] + dy * k / n, UI + WHITE);
    }
    unclip();
}
static void window(int x, int y, int w, int h, const char *title)
{
    for (int j = 0; j < h; j++)                 /* its shadow */
        for (int i = 0; i < w; i++)
            if ((x + i + y + j) & 1)
                dot(x + i + 4, y + j + 4, UI + INK);
    raised(x, y, w, h, false);
    shade(x + 3, y + 3, w - 6, 12, UI + A1, UI + A0, 2, 14);
    centre(x + w / 2 + 1, y + 6, title, UI + INK), centre(x + w / 2, y + 5, title, UI + WHITE);
}
static void slider(int id, int x, int y, int w, int v, int top)
{
    box(x, y + 3, w, 4, UI + INK), box(x + 1, y + 4, w - 2, 2, UI + G2), box(x + 1, y + 4, (w - 8) * v / top + 3, 2, UI + Y1);
    raised(x + (w - 8) * v / top, y, 8, 10, false);
    button_at(id, x, y - 2, w, 14);
}
static void bar(int x, int y, int w, int v, int c)      /* v of 100 */
{
    box(x, y, w, 7, UI + INK), box(x + 1, y + 1, w - 2, 5, UI + G2), box(x + 1, y + 1, (w - 2) * MIN(MAX(v, 0), 100) / 100, 5, UI + c);
}
static void line_of(int x, int w, int y, const char *what, int64_t v, int c)
{
    char t[32];
    number(t, v, true);
    text(x, y, what, UI + INK), right(x + w, y, t, UI + c);
}
static void draw_budget(const struct city *c)
{
    static const char *const what[4] = { "Roads", "Police", "Fire", "Schools" };
    int x = 142, y = 46, w = 276, h = 218;
    char t[60];
    window(x, y, w, h, "The Town's Money");
    int n = add(t, 0, "Rates: ");
    n = add_n(t, n, c->tax, false), add(t, n, "%");
    text(x + 12, y + 24, t, UI + INK), slider(U_TAX, x + 80, y + 22, 100, c->tax, 20);
    text(x + 188, y + 24, c->tax > 10 ? "Too high!" : c->tax > 7 ? "They grumble" : c->tax > 4 ? "Fair" : "They love you", UI + (c->tax > 10 ? B1 : G2));
    line_of(x + 12, w - 24, y + 42, "The rates bring in, a year", c->income, C0);
    line_of(x + 12, w - 24, y + 54, "The county's share", -c->share, B1);
    line_of(x + 12, w - 24, y + 66, "Coal for the power stations", -c->fuel, B1);
    for (int i = 0; i < 4; i++) {
        text(x + 12, y + 82 + i * 14, what[i], UI + INK);
        slider(U_FUND + i, x + 60, y + 80 + i * 14, 100, c->funds[i], 100);
        n = add_n(t, 0, c->funds[i], false), add(t, n, "%");
        right(x + 190, y + 82 + i * 14, t, UI + G2);
        number(t, -c->cost[i], true), right(x + w - 12, y + 82 + i * 14, t, UI + B1);
    }
    if (c->loan > 0)
        line_of(x + 12, w - 24, y + 140, "Paying back the loan", -600, B1);
    box(x + 12, y + 151, w - 24, 1, UI + INK);
    int year = c_year(c);
    line_of(x + 12, w - 24, y + 156, "Each year, all told", year, year < 0 ? B1 : C0);
    line_of(x + 12, w - 24, y + 168, "In the bank", c->money, c->money < 0 ? B1 : INK);
    if (c->loan > 0) {
        n = add(t, 0, "Still owed: "), add_n(t, n, c->loan, true);
        text(x + 14, y + h - 21, t, UI + G2);
    } else {
        push(U_LOAN, x + 12, y + h - 26, 110, 17, "Borrow ~5,000", false);
    }
    push(U_CLOSE, x + w - 72, y + h - 26, 60, 17, "Done", false);
}
static void draw_graphs(const struct city *c)
{
    static const char *const what[6] = { "People", "Shop jobs", "Works jobs", "Money", "Smoke", "Crime" };
    static const uint8_t col[6] = { GR3, SKY, GOLD, WHITE, G4, B2 };
    int x = 118, y = 46, w = 324, h = 206, gx = x + 12, gy = y + 24, gw = C_MONTHS, gh = 140;
    window(x, y, w, h, "The Last Twenty Years");
    box(gx - 1, gy - 1, gw + 2, gh + 2, UI + INK), box(gx, gy, gw, gh, UI + A0);
    for (int i = 0; i < gw; i++)
        for (int j = 0; j < gh; j++)
            if ((C_MONTHS - i + c->month) % 60 == 0 ? j & 1 : j % 35 == 0 && i & 1)
                scr[gy + j][gx + i] = UI + A1;
    for (int k = 0; k < 6; k++) {
        int64_t top = k < 3 ? 100 : k == 3 ? 1000 : 100;
        for (int i = 0; i < C_MONTHS; i++)
            for (int j = 0; j < (k < 3 ? 3 : 1); j++)
                top = MAX(top, (int64_t)(k < 3 ? c->past[j][i] : c->past[k][i]));
        int was = -1;
        for (int i = 0; i < C_MONTHS; i++) {
            if (C_MONTHS - i > c->month)
                continue;
            int at = gy + gh - 2 - (int)(MAX((int64_t)c->past[k][i], (int64_t)0) * (gh - 6) / top);
            for (int j = was < 0 ? at : MIN(was, at); j <= (was < 0 ? at : MAX(was, at)); j++)
                scr[j][gx + i] = (uint8_t)(UI + col[k]);
            was = at;
        }
        box(gx + gw + 8, gy + 4 + k * 22, 8, 8, UI + INK), box(gx + gw + 9, gy + 5 + k * 22, 6, 6, UI + col[k]);
        text(gx + gw + 19, gy + 4 + k * 22, what[k], UI + INK);
    }
    text(gx, y + h - 27, "Each line is to its own scale.", UI + G2);
    push(U_CLOSE, x + w - 72, y + h - 26, 60, 17, "Done", false);
}
static void draw_people(const struct city *c)
{
    static const char *const what[7] = { "Smoke", "Crime", "Traffic jams", "The rates", "No electricity", "No work", "No school" };
    int x = 142, y = 48, w = 276, h = 206, n;
    char t[60];
    window(x, y, w, h, "What People Think");
    n = add(t, 0, c->name[0] ? c->name : "Your town"), n = add(t, n, ", "), add(t, n, c_rank(c));
    text(x + 12, y + 24, t, UI + INK);
    n = add_n(t, 0, c->people, false), add(t, n, " people");
    right(x + w - 12, y + 24, t, UI + INK);
    text(x + 12, y + 40, "Content", UI + INK), bar(x + 90, y + 40, 130, c->happy, c->happy > 65 ? GR3 : c->happy > 40 ? Y1 : B2);
    n = add_n(t, 0, c->happy, false), add(t, n, "%"), right(x + w - 12, y + 40, t, UI + INK);
    text(x + 12, y + 58, "They complain of:", UI + G2);
    for (int i = 0; i < 7; i++)
        text(x + 12, y + 72 + i * 12, what[i], UI + INK), bar(x + 90, y + 72 + i * 12, 130, c->gripe[i], c->gripe[i] > 50 ? B2 : c->gripe[i] > 25 ? OR : Y1);
    int jobs = c->shop_jobs + c->work_jobs;
    n = add(t, 0, "Work for "), n = add_n(t, n, jobs, false), n = add(t, n, ". Power: "), n = add_n(t, n, c->need, false), n = add(t, n, " used of "), add_n(t, n, c->supply, false);
    text(x + 12, y + 162, t, UI + G2);
    push(U_CLOSE, x + w - 72, y + h - 26, 60, 17, "Done", false);
}
static const char *degree(int v, const char *const w[4]) { return w[v < 20 ? 0 : v < 60 ? 1 : v < 110 ? 2 : 3]; }
static void draw_look(const struct city *c)
{
    static const char *const names[KINDS] = { "Grass", "Trees", "Water", "Rubble", "Fire!", "Road", "Bridge", "Power line", "Road and power line", "Homes", "Shops", "Works", "Park", "Fountain",
        "Police station", "Fire station", "School", "Coal power station", "Windmill", "Stadium", "Town hall", "Statue of a cat" };
    static const char *const sizes[3][5] = { { "Land for homes", "Cottage", "Terrace", "Flats", "Tower block" }, { "Land for shops", "Corner shop", "Stores", "Offices", "Skyscraper" },
        { "Land for works", "Workshop", "Factory", "Mill", "Great works" } };
    static const char *const none_much[4] = { "none", "a little", "a lot", "terrible" }, *const worth[4] = { "poor", "fair", "good", "the best" };
    int x = 292, y = 28, w = 176, h = 122, tx = see.look_x, ty = see.look_y, k = c->kind[ty][tx], l = c->lvl[ty][tx], n;
    char t[60];
    window(x, y, w, h, c_zone(k) ? sizes[k - K_HOME][l] : names[k]);
    const char *why = "";
    if (c_zone(k)) {
        int z = k - K_HOME;
        n = add_n(t, 0, c_folk[z][l], false), add(t, n, z ? " work here" : " live here");
        text(x + 10, y + 21, t, UI + INK);
        why = c->reach[ty][tx] > 3 ? "It is too far from a road." : !c->power[ty][tx] ? "It has no electricity." : !z && l && !c->trip[ty][tx] ? "They cannot get to work or the shops."
            : z == 0 && c->smoke[ty][tx] > 70 ? "The smoke keeps people away." : z < 2 && c->crime[ty][tx] > 70 ? "Crime keeps people away." : c->demand[z] < -10 ? "There are too many of these already."
            : z < 2 && c->value[ty][tx] < 48 ? "Parks nearby would make it nicer." : l < 4 && c->demand[z] > 10 ? "It is doing well, and growing." : "All is well here.";
    } else if (k == K_COAL || k == K_WIND) {
        n = add(t, 0, "Makes power for "), add_n(t, n, k == K_COAL ? COAL_POWER : WIND_POWER, false);
        text(x + 10, y + 21, t, UI + INK);
        why = k == K_COAL ? "Strong, but its smoke drifts." : "Clean, but it takes a row of them.";
    } else if (looked_after(k)) {
        why = !c->power[ty][tx] ? "It has no electricity." : c->reach[ty][tx] > 3 ? "It needs a road." : "Open for business.";
    } else if (c_road(k)) {
        n = add(t, 0, "Traffic: "), add(t, n, degree(c->traffic[ty][tx], none_much));
        text(x + 10, y + 21, t, UI + INK);
    }
    static const char *const m[3] = { "Land:", "Smoke:", "Crime:" };
    for (int i = 0; i < 3; i++) {
        int v = i == 0 ? c->value[ty][tx] : i == 1 ? c->smoke[ty][tx] : c->crime[ty][tx];
        text(x + 10, y + 35 + i * 11, m[i], UI + G2), text(x + 50, y + 35 + i * 11, degree(i ? v : v - 25, i ? none_much : worth), UI + INK);
    }
    wrapped(x + 10, y + 72, w - 20, why, UI + A0);
    push(U_CLOSE, x + w - 58, y + h - 23, 48, 15, "OK", false);
}
static void draw_new(void)
{
    static const char *const ease[3] = { "Easy, ~20,000", "Fair, ~12,000", "Hard, ~7,000" };
    int x = 118, y = 48, w = 324, h = 204;
    window(x, y, w, h, "A New Town");
    text(x + 12, y + 25, "Name:", UI + INK);
    box(x + 46, y + 21, 150, 15, UI + INK), box(x + 47, y + 22, 148, 13, UI + WHITE);
    int e = text(x + 51, y + 25, see.name, UI + INK);
    if (see.frame / 8 & 1)
        box(e + 1, y + 24, 1, 9, UI + INK);
    text(x + 12, y + 46, "The land:", UI + G2);
    for (int i = 0; i < LANDS; i++)
        push(U_LAND + i, x + 12 + (i & 1) * 94, y + 58 + (i >> 1) * 19, 90, 16, c_lands[i], see.land == i);
    text(x + 12, y + 102, "The purse:", UI + G2);
    for (int i = 0; i < 3; i++)
        push(U_HARD + i, x + 12, y + 114 + i * 18, 184, 16, ease[i], see.hard == i);
    box(x + 209, y + 21, CN + 38, CN + 38, UI + INK), box(x + 210, y + 22, CN + 36, CN + 36, UI + G3);
    static const uint8_t col[3] = { GR2, T1, W1 };
    for (int j = 0; j < 98; j++)        /* a little larger than one to one */
        for (int i = 0; i < 98; i++)
            scr[y + 23 + j][x + 211 + i] = (uint8_t)(UI + col[MIN(plan_land.kind[j * CN / 98][i * CN / 98], 2)]);
    push(U_ANOTHER, x + 209, y + 126, 102, 16, "Another", false);
    push(U_CLOSE, x + 156, y + h - 26, 70, 17, "Cancel", false), push(U_START, x + 236, y + h - 26, 76, 17, "Start", false);
}
static void draw_title(void)
{
    static const char *const words = "Homes, shops, works and a cat";
    const struct pic *p = find("logo");
    int x = SW_ / 2;
    put_ui(p, x - p->w / 2, 44 + (int)(cv_wave(see.frame * 3) * 3 / 4096));
    int w = width(words) + 16;
    box(x - w / 2, 110, w, 13, UI + INK), centre(x, 113, words, UI + Y2);
    push(U_T_SAMPLE, x - 62, 150, 124, 20, "Take over Edwinton", false);
    push(U_T_NEW, x - 62, 176, 124, 20, "Begin a new town", false);
    push(U_T_OPEN, x - 62, 202, 124, 20, "Open a town...", false);
}
static void draw_frame(const struct city *c)    /* the bar at the top, the tools, the news */
{
    static const char *const speeds[4] = { "ipause", "iplay", "ifast", "ifaster" };
    char t[96];
    int n;
    unclip();
    raised(0, 0, SW_, VY, false);
    text(8, 6, c->name[0] ? c->name : "A Town", UI + INK);
    n = add(t, 0, month_name[c->month % 12]), t[n++] = ' ', n += 4;
    int year = 1950 + c->month / 12;
    for (int i = 1; i < 5; i++, year /= 10)
        t[n - i] = (char)('0' + year % 10);
    t[n] = 0;
    text(146, 6, t, UI + A0);
    number(t, c->money, true), text(204, 6, t, UI + (c->money < 0 ? B1 : DEEP)), button_at(U_BUDGET, 200, 1, 76, 16);
    n = add_n(t, 0, c->people, false), add(t, n, " people"), text(284, 6, t, UI + INK), button_at(U_PEOPLE, 280, 1, 80, 16);
    static const uint8_t dc[3] = { GR0, A1, Y0 };
    for (int i = 0; i < 3; i++) {       /* what is wanted */
        static const char *const l[3] = { "H", "S", "W" };
        int x = 368 + i * 35, d = c->demand[i] * 11 / 100;
        text(x, 6, l[i], UI + INK);
        box(x + 7, 5, 25, 8, UI + INK), box(x + 8, 6, 23, 6, UI + G5);
        if (d >= 0)
            box(x + 19, 6, d + 1, 6, UI + dc[i]);
        else
            box(x + 19 + d, 6, -d, 6, UI + B2);
        box(x + 19, 5, 1, 8, UI + INK);
    }
    /* the tools */
    raised(0, VY - 1, VX, SH_ - VY - 14, false);
    for (int i = 0; i < TOOLS; i++) {
        int x = 3 + i % 3 * 26, y = VY + 2 + i / 3 * 21;
        bool on = see.tool == i, may = c_unlocked(c, i);
        raised(x, y, 26, 21, on);
        if (on)
            shade(x + 2, y + 2, 22, 17, UI + G4, UI + Y1, 7, 7);
        if (may)
            put_ui(p_tool[i], x + 2 + on, y + 3 + on);
        else
            centre(x + 13, y + 7, "?", UI + G3);
        button_at(U_TOOL + i, x, y, 26, 21);
    }
    int y = VY + 2 + 6 * 21;
    push(U_GRAPHS, 29, y - 21, 52, 21, "Graphs", see.panel == P_GRAPHS);
    centre(VX / 2, y + 4, c_unlocked(c, see.tool) ? c_tools[see.tool].name : "Not yet", UI + INK);
    int cost = c_tools[see.tool].cost;
    if (cost)
        n = add_n(t, 0, cost, true), add(t, n, see.tool == T_ROAD || see.tool == T_WIRE || (see.tool >= T_HOME && see.tool <= T_WORK) ? " a square" : ""), centre(VX / 2, y + 14, t, UI + G2);
    else
        centre(VX / 2, y + 14, see.tool == T_LOOK ? "drag to move" : "a gift", UI + G2);
    int my = y + 27;
    box(9, my - 1, CN + 2, CN + 2, UI + INK), draw_mini(c, 10, my), button_at(U_MINI, 10, my, CN, CN);
    push(U_MAP, 6, my + CN + 3, VX - 12, 14, map_name[see.map], see.map != 0);
    for (int i = 0; i < 4; i++) {
        const struct pic *p = find(speeds[i]);
        int x = 6 + i * 18, by = my + CN + 19;
        raised(x, by, 18, 13, see.speed == i || see.down == U_SPEED + i);
        put_ui(p, x + 9 - p->w / 2, by + 6 - p->h / 2), button_at(U_SPEED + i, x, by, 18, 13);
    }
    if (see.map > M_POWER) {            /* what the colours mean */
        box(VX + 6, VY + VH - 18, 130, 13, UI + INK);
        for (int i = 0; i < 60; i++) {
            bool good = see.map >= M_VALUE;
            int a, b, q;
            ramp_at(i * 255 / 60, good, &a, &b, &q);
            for (int j = 0; j < 7; j++)
                scr[VY + VH - 15 + j][VX + 36 + i] = (uint8_t)(UI + (bayer[j & 3][i & 3] < q ? b : a));
        }
        text(VX + 10, VY + VH - 15, "less", UI + WHITE), text(VX + 101, VY + VH - 15, "more", UI + WHITE);
    }
    /* the news */
    box(0, SH_ - 16, SW_, 16, UI + INK), box(1, SH_ - 15, SW_ - 2, 14, UI + A0);
    box(3, SH_ - 13, 34, 10, UI + B2), centre(20, SH_ - 12, "NEWS", UI + WHITE);
    const char *s = see.hint_for > 0 ? see.hint : c->news[0] ? c_news[c->news[0]] : c->people ? "A quiet day. The band practises in the park." : "Lay a road, mark out land beside it, and bring it electricity.";
    clip(40, SH_ - 15, SW_ - 44, 14);
    int slide = MAX(24 - (see.frame - see.news_at) * 2, 0);
    text(43 + (see.hint_for > 0 ? 0 : slide * 8), SH_ - 12, s, UI + (see.hint_for > 0 ? Y1 : WHITE));
    unclip();
    button_at(U_NEWS, 0, SH_ - 16, SW_, 16);
}
static void draw_all(void)
{
    bool title = see.panel == P_TITLE;
    VX = title ? 0 : 84, VY = title ? 0 : 18, VW = SW_ - VX, VH = title ? SH_ : 274;
    nhot = 0;
    colours(&town);
    unclip();
    draw_town(&town);
    draw_plan(&town);
    unclip();
    if (!title)
        draw_frame(&town);
    if (see.panel && see.panel != P_LOOK)       /* nothing behind can be pressed */
        nhot = 0;
    if (title)
        draw_title();
    else if (see.panel == P_NEW)
        draw_new();
    else if (see.panel == P_BUDGET)
        draw_budget(&town);
    else if (see.panel == P_GRAPHS)
        draw_graphs(&town);
    else if (see.panel == P_PEOPLE)
        draw_people(&town);
    else if (see.panel == P_LOOK)
        draw_look(&town);
}
