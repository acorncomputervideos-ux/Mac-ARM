#include "apps/common/owner.gen.h"
#pragma once
#ifndef BOOK
#define BOOK 1                          /* 1 Death Keeps Time; 2 Death Takes the Sleeper, whose own parts are in apps/sleeper/book.h */
#endif
/*
 * Death Keeps Time: the engine (original; docs/TESSEL.md). A room of
 * 320 x 144 dots with people in it, a panel of 56 lines below, and the
 * story (story.txt, packed by story.py) run a step at a time. No
 * floating point and nothing from the system: the program and the host
 * test both include this. The caller gives play_sound and play_music.
 */
enum { SW = 320, SH = 200, RH = 144, NONE16 = 0xffff };
enum { V_LOOK, V_TALK, V_TAKE, V_OPEN, V_USE, V_SHOW, V_WALK, V_WITH };
enum { O_END, O_SAY, O_JMP, O_JZ, O_SET, O_CLEAR, O_GET, O_LOSE, O_NOTE, O_GOTO, O_CALL, O_ASK, O_WAIT, O_CARD, O_SOUND, O_MUSIC, O_HIDE, O_REACH, O_CREDITS, O_ALT, O_PAPER };
enum { FACE_DOWN, FACE_UP, FACE_LEFT, FACE_RIGHT };
enum { M_TITLE, M_ROOM, M_BOOK, M_CREDITS, M_BOARD, M_TITLES, M_PARLOUR, M_ALBUM, M_SHORT, M_LOG };
enum { W_NONE, W_IDLE, W_SAY, W_WAIT, W_ASK, W_CARD, W_OUT, W_IN };
enum { WANT_NONE, WANT_NEW, WANT_RESUME, WANT_OPEN };   /* what the title asks its owner for */
enum { FXFIRE, FXLAMP, FXPEND, FXSPARK, FXSPOT, FXTICK, FXWATER, FXSTEAM, FXMIST, FXBIGPEND, FXRED, FXMOTES, FXGEAR };

static void play_sound(int id);
static void play_music(int id);

/* ---- what is saved ---- */
struct game {
    uint32_t magic, story, sum;
    int32_t room, x, y, dir, nitems, nnotes, ticks;
    uint8_t flags[32], once[64], alts[64], items[32], notes[32];
};
static struct game gm;
#if BOOK == 1
#define GAME_MAGIC 0x444b5433u
enum { CUT_OUTS = 3, SMALL_VOICE = 8 };          /* the last so many props are cut out of a room; the prop that stands for a voice */
#else
#define GAME_MAGIC 0x444c5331u
enum { CUT_OUTS = 0, SMALL_VOICE = 0 };          /* the telephone; and after it a door, for a voice from behind one */
#endif

/* ---- the story and the pictures ---- */
static const uint8_t *T, *A;            /* the two blobs */
static uint32_t T_len;
static const uint8_t *t_strs, *t_code, *t_conds, *t_items, *t_speakers, *t_notes, *t_rows, *t_goals, *t_scripts, *t_rooms, *t_pins, *t_links, *t_ends;
static int n_strings, n_pics, n_props, n_figs, n_flags;
static uint32_t scr[SH][SW];            /* 00RRGGBB */

static int r16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int s16(const uint8_t *p) { return (int16_t)r16(p); }
static const uint8_t *story_part(int i) { return T + r32(T + 8 + i * 4); }
static const uint8_t *art_part(int i) { return A + r32(A + 20 + i * 4); }
static const char *str(int i) { return (const char *)t_strs + n_strings * 4 + r32(t_strs + i * 4); }

struct hot { int obj, name, x, y, w, h, ax, ay, dir, verb, cond; };
struct who { int sp, obj, x, y, dir, ax, ay, adir, cond; };
struct prop { int id, x, y, z, cond; };
struct fx { int kind, x, y, w, cond; };
static struct {
    int name, pic, music, bits, tint[3], sx, sy, sdir, enter;
    int nwalk, nhot, nwho, nprop, nfx;
    struct { int x, lo, hi; } walk[16];
    struct hot hot[40];
    struct who who[12];
    struct prop prop[12];
    struct fx fx[10];
} R;

/* ---- the state between saves ---- */
static struct {
    int mode, wait, timer, pc, stack[8], sp, verb, held, mx, my, page, pages, scroll, t, want;
    int to_room, to_x, to_y, to_dir;
    int speaker, say_page, say_pages, nopt, opt[12], reach, music, credits, scene, look;
    const char *line, *head;            /* head: of a newspaper, or none */
    int board, pick, hint, snap;        /* which board; the card in hand; how much help is given; a string that came to nothing */
    int snap_a, snap_b;
    uint32_t hidden;
    int tx, ty, walking, walked, pend_verb, pend_a, pend_b, pend_dir;
    bool can_resume, moved, show_all;
    int speed;                          /* 0 slow, 1 normal, 2 quick */
} P;

/* what has been said lately, to be read again; and who has said anything in this case */
enum { SAID = 128, MET = 448 };         /* MET: the bits of gm.once from there are not used by the questions (story.py sees to that) */
static struct utter { const char *line; int sp; } said_[SAID];
static int said_at, said_n;
static void utter(int sp, const char *s)
{
    said_[said_at] = (struct utter){ s, sp }, said_at = (said_at + 1) & (SAID - 1), said_n += said_n < SAID;
    if (sp > 0 && sp < 32)
        gm.once[(MET + sp) >> 3] |= (uint8_t)(1 << (sp & 7));
}
static bool is_met(int sp) { return gm.once[(MET + sp) >> 3] >> (sp & 7) & 1; }
#if BOOK == 1
#include "apps/tessel/people.h"
#else
#include "apps/sleeper/people.h"
#endif

static void draw_lying_card(void), draw_edwin(void), cat_enter(void), extras_tick(void), draw_toast(void), draw_log(void);
#if BOOK == 1
static void draw_short(void), draw_album(void), short_open(void), album_open(void), short_click(int x, int y), album_click(int x, int y), parlour_tick(void);
#endif
static void log_click(int x, int y), extras_key(int c), stroke_cat(void), log_open(void), take_card(void);
static bool on_card(int x, int y), on_cat(int x, int y);
static bool cat_here(int *y);

static int iabs(int v) { return v < 0 ? -v : v; }
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int length(const char *s) { int n = 0; while (s[n]) n++; return n; }

static bool flag(int f) { return gm.flags[f >> 3] >> (f & 7) & 1; }
static void put_flag(int f, bool on)
{
    gm.flags[f >> 3] = (uint8_t)((gm.flags[f >> 3] & ~(1 << (f & 7))) | on << (f & 7));
}
static bool holds(int c)                /* is this condition so? */
{
    if (c == NONE16)
        return true;
    uint32_t st = 0;                    /* a pile of bits, the top one lowest */
    for (const uint8_t *p = t_conds + c; *p; p++) {
        if (*p == 1)
            st = st << 1 | flag(*++p);
        else if (*p == 2)
            st = st << 1 | (gm.room == *++p);
        else if (*p == 3)
            st ^= 1;
        else if (*p == 4)
            st = (st >> 1 & ~1u) | (st >> 1 & st & 1);
        else
            st = (st >> 1 & ~1u) | ((st >> 1 | st) & 1);
    }
    return st & 1;
}
static bool is_item(int obj) { return obj < r16(t_items); }

/* ---- a room ---- */
static void load_room(int id)
{
    const uint8_t *p = t_rooms + 2 + r16(t_rooms) * 4 + r32(t_rooms + 2 + id * 4);
    int v[11];
    for (int i = 0; i < 11; i++, p += 2)
        v[i] = r16(p);
    R.name = v[0], R.pic = v[1], R.music = v[2], R.bits = v[3], R.tint[0] = v[4], R.tint[1] = v[5], R.tint[2] = v[6], R.sx = v[7], R.sy = v[8], R.sdir = v[9], R.enter = v[10];
#define TABLE(count, max, fields, ...) { int n = r16(p); p += 2; count = 0; for (int i = 0; i < n; i++, p += 2 * fields) if (i < max) { __VA_ARGS__; count++; } }
#define F(k) r16(p + 2 * (k))
    TABLE(R.nwalk, 16, 3, R.walk[i].x = F(0), R.walk[i].lo = F(1), R.walk[i].hi = F(2))
    TABLE(R.nhot, 40, 11, R.hot[i] = (struct hot){ F(0), F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8), F(9), F(10) })
    TABLE(R.nwho, 12, 9, R.who[i] = (struct who){ F(0), F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8) })
    TABLE(R.nprop, 12, 5, R.prop[i] = (struct prop){ F(0), F(1), F(2), F(3), F(4) })
    TABLE(R.nfx, 10, 5, R.fx[i] = (struct fx){ F(0), F(1), F(2), F(3), F(4) })
#undef F
#undef TABLE
    gm.room = id;
    P.hidden = 0;
    P.walking = 0;
    P.pend_verb = -1;
    P.verb = P.held = -1;
}
static bool nohero(void) { return R.bits & 1; }
static void band(int x, int *lo, int *hi)       /* the floor under x */
{
    *lo = 120, *hi = 140;
    if (!R.nwalk)
        return;
    int i = 0;
    while (i < R.nwalk - 1 && R.walk[i + 1].x <= x)
        i++;
    if (i == R.nwalk - 1 || x <= R.walk[0].x) {
        *lo = R.walk[i].lo, *hi = R.walk[i].hi;
        return;
    }
    int x0 = R.walk[i].x, d = R.walk[i + 1].x - x0, k = x - x0;
    *lo = R.walk[i].lo + (R.walk[i + 1].lo - R.walk[i].lo) * k / d;
    *hi = R.walk[i].hi + (R.walk[i + 1].hi - R.walk[i].hi) * k / d;
}
static void place(int x, int y, int *px, int *py)       /* the nearest floor */
{
    int lo, hi;
    if (R.nwalk)
        x = lim(x, R.walk[0].x, R.walk[R.nwalk - 1].x);
    band(x, &lo, &hi);
    *px = x, *py = lim(y, lo, hi);
}
static const char *speaker_name(int sp) { return str(r16(t_speakers + 2 + sp * 8)); }
static uint32_t speaker_colour(int sp)
{
    const uint8_t *p = t_speakers + 2 + sp * 8;
    return (uint32_t)(r16(p + 2) << 16 | r16(p + 4) << 8 | r16(p + 6));
}
static struct who *person(int sp)
{
    for (int i = 0; i < R.nwho; i++)
        if (R.who[i].sp == sp && !(P.hidden >> sp & 1) && holds(R.who[i].cond))
            return &R.who[i];
    return 0;
}
static bool is_person(int obj)
{
    int n = r16(t_items);
    return obj >= n && obj < n + r16(t_speakers);
}

/* ---- letters ---- */
static const uint8_t *letter(int c)
{
    if (c < 32 || c > 126)
        c = '?';
    return art_part(n_pics + n_props + 1 + n_figs) + (c - 32) * 30;
}
static int text_w(const char *s, int n)
{
    int w = 0;
    for (int i = 0; i < n && s[i]; i++)
        w += r16(letter((uint8_t)s[i]));
    return w;
}
static void dot(int x, int y, uint32_t c)
{
    if ((unsigned)x < SW && (unsigned)y < SH)
        scr[y][x] = c;
}
static void text(int x, int y, const char *s, int n, uint32_t c, int k)      /* y: the top of its line of ten; k: how large */
{
    for (int i = 0; i < n && s[i]; i++) {
        const uint8_t *g = letter((uint8_t)s[i]);
        for (int r = 0; r < 14; r++)
            for (int b = r16(g + 2 + r * 2), q = 0; b; b >>= 1, q++)
                if (b & 1)
                    for (int v = 0; v < k * k; v++)
                        dot(x + q * k + v % k, y + r * k + v / k, c);
        x += r16(g) * k;
    }
}
static void text_edged(int x, int y, const char *s, int n, uint32_t c, int k)
{
    for (int d = 0; d < 9; d++)
        if (d != 4)
            text(x + d % 3 - 1, y + d / 3 - 1, s, n, 0x140c18, k);
    text(x, y, s, n, c, k);
}
/* Where each line of s starts, no wider than w; '|' ends one too. */
static int wrap(const char *s, int w, int *at, int *len, int max)
{
    int n = 0, i = 0;
    while (s[i] && n < max) {
        int from = i, cut = -1, x = 0;
        while (s[i] && s[i] != '|') {
            if (s[i] == ' ')
                cut = i;
            x += r16(letter((uint8_t)s[i]));
            if (x > w && cut >= 0)
                break;
            i++;
        }
        if (s[i] && s[i] != '|')
            i = cut;
        at[n] = from, len[n++] = i - from;
        if (s[i])
            i++;
    }
    return n;
}
static int para(int x, int y, int w, const char *s, uint32_t c, bool draw)     /* its height */
{
    int at[24], len[24], n = wrap(s, w, at, len, 24);
    for (int i = 0; draw && i < n; i++)
        text(x, y + i * 10, s + at[i], len[i], c, 1);
    return n * 10;
}
static void box(int x, int y, int w, int h, uint32_t c)
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < SH; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < SW; i++)
            scr[j][i] = c;
}
static uint32_t mix(uint32_t a, uint32_t b, int k)      /* k of 256 of b */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - k) + (b & 0xff00ff) * (uint32_t)k) >> 8 & 0xff00ff;
    uint32_t g = ((a & 0xff00) * (uint32_t)(256 - k) + (b & 0xff00) * (uint32_t)k) >> 8 & 0xff00;
    return rb | g;
}
static void add_dot(int x, int y, int r, int g, int b)
{
    if ((unsigned)x >= SW || (unsigned)y >= RH)
        return;
    uint32_t c = scr[y][x];
    scr[y][x] = (uint32_t)(lim((int)(c >> 16) + r, 0, 255) << 16 | lim((int)(c >> 8 & 255) + g, 0, 255) << 8 | lim((int)(c & 255) + b, 0, 255));
}

/* ---- pictures and people ---- */
static const uint8_t *front;            /* for each dot: hidden behind it, whoever stands above this line */
static const uint8_t *lights;           /* how this room lights people, 40 by 18, 128 for as they are painted; before it, how the floor shines, and after it where it is bare */
static void picture(int id)
{
    const uint8_t *p = art_part(id), *d = p + 600;
    uint32_t pal[200];
    for (int i = 0; i < 200; i++)
        pal[i] = (uint32_t)(p[i * 3] << 16 | p[i * 3 + 1] << 8 | p[i * 3 + 2]);
    for (int y = 0; y < RH; y++)
        for (int x = 0; x < SW; x++)
            scr[y][x] = pal[*d++];
    front = d, lights = d + SW * RH + 4;
}
static void sprite(int part, int frame, int x, int y, int z, bool mirror, const int *tint)      /* (x, y): its box's corner, or the middle when it is mirrored */
{
    const uint8_t *p = art_part(part);
    if (frame >= r16(p + 768))
        frame = 0;
    const uint8_t *s = p + r32(p + 770 + frame * 4);
    int x0 = s16(s), y0 = s16(s + 2), w = s16(s + 4), h = s16(s + 6);
    s += 8;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++, s++) {
            if (!*s)
                continue;
            int px = mirror ? x - x0 - i : x + x0 + i, py = y + y0 + j;
            if ((unsigned)px >= SW || (unsigned)py >= SH || (z >= 0 && py < RH && front && front[py * SW + px] > z))
                continue;
            const uint8_t *c = p + *s * 3;
            scr[py][px] = tint ? (uint32_t)(c[0] * tint[0] / 255 << 16 | c[1] * tint[1] / 255 << 8 | c[2] * tint[2] / 255) : (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]);
        }
}
static int light_at(int x, int y, int c)        /* between the four nearest */
{
    x = lim(x - 4, 0, 311), y = lim(y - 4, 0, 135);
    const uint8_t *l = lights + (y / 8 * 40 + x / 8) * 3 + c;
    int fx = x & 7, fy = y & 7;
    return ((l[0] * (8 - fx) + l[3] * fx) * (8 - fy) + (l[120] * (8 - fx) + l[123] * fx) * fy) >> 6;
}
static void lit_sprite(int part, int frame, int x, int y, int z, bool mirror)      /* somebody in the light of the room, and under him the floor that shines */
{
    const uint8_t *p = art_part(part);
    if (frame >= r16(p + 768))
        frame = 0;
    const uint8_t *s = p + r32(p + 770 + frame * 4);
    int x0 = s16(s), y0 = s16(s + 2), w = s16(s + 4), h = s16(s + 6), shine = lights[-4];
    s += 8;
    for (int j = h - 1; shine && j >= 0 && h - 1 - j < 26; j--)
        for (int i = 0, py = z + (h - 1 - j) * 5 / 6 + 1; i < w; i++) {
            int px = mirror ? x - x0 - i : x + x0 + i, k = shine * (26 - (h - 1 - j)) * 2 / 26;
            if (!s[j * w + i] || (unsigned)px >= SW || py >= RH || !(lights[2160 + py * 40 + px / 8] >> (px & 7) & 1) || front[py * SW + px] > z)
                continue;
            const uint8_t *c = p + s[j * w + i] * 3;
            scr[py][px] = mix(scr[py][px], (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]), lim(k, 0, 200));
        }
    int mid = lim(y + y0 + h / 3, 0, RH - 1), side = light_at(x + (mirror ? -22 : 22) + 14, mid, 0) + light_at(x + (mirror ? -22 : 22) + 14, mid, 2) - light_at(x + (mirror ? -22 : 22) - 14, mid, 0) - light_at(x + (mirror ? -22 : 22) - 14, mid, 2);
    if (mirror)
        side = -side;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++, s++) {
            if (!*s)
                continue;
            int px = mirror ? x - x0 - i : x + x0 + i, py = y + y0 + j;
            if ((unsigned)px >= SW || (unsigned)py >= SH || (py < RH && front[py * SW + px] > z))
                continue;
            const uint8_t *c = p + *s * 3;
            int v[3], k = 128;
            /* the edge towards the lamp is brighter, and the one away from it darker */
            bool l = i < 2 || !s[-2], r = i > w - 3 || !s[2], top = j < 2 || !s[-2 * w];
            if (top)
                k += 14;
            if (l != r)
                k += lim((r ? side : -side) * 3 / 4, -34, 44);
            for (int q = 0; q < 3; q++)
                v[q] = lim(((c[q] * R.tint[q] / 255 * light_at(px, py, q)) >> 7) * k >> 7, 0, 255);
            scr[py][px] = (uint32_t)(v[0] << 16 | v[1] << 8 | v[2]);
        }
}
static void figure(int fig, int frame, int x, int y, bool left)
{
    for (int j = -2; j <= 2; j++)       /* its shadow */
        for (int i = -11; i <= 11; i++) {
            int px = x + i, py = y + j;
            if (i * i + j * j * 25 < 125 && (unsigned)px < SW && (unsigned)py < RH && front[py * SW + px] <= y)
                scr[py][px] = mix(scr[py][px], 0, 150 - (i * i + j * j * 25));
        }
    lit_sprite(n_pics + n_props + 1 + fig, frame, left ? x + 22 : x - 22, y - 58, y, left);
}
static void figure_box(int fig, int x, int y, bool left, int *b)
{
    const uint8_t *p = art_part(n_pics + n_props + 1 + fig), *s = p + r32(p + 770);
    int x0 = s16(s), w = s16(s + 4);
    b[0] = left ? x + 22 - x0 - w : x - 22 + x0;
    b[1] = y - 58 + s16(s + 2), b[2] = w, b[3] = s16(s + 6);
}
static bool talking(int sp) { return P.wait == W_SAY && P.speaker == sp; }
static int mouth(int seed)              /* which of a talker's pictures */
{
    static const uint8_t m[8] = { 1, 2, 1, 0, 2, 1, 0, 1 };
    int k = m[(P.t / 3 + seed) & 7], g = (P.t / 26 + seed) % 5;
    if (P.timer < 10)
        return 0;                       /* the last word has been said */
    return g == 1 ? (k ? 4 : 6) : g == 3 && k ? 5 : k;
}
static void one_person(const struct who *w)
{
    int f = talking(w->sp) ? mouth(P.line[0]) : (P.t + w->sp * 37) % 83 < 3 ? 3 : 0;
    figure(2 + w->sp, f, w->x, w->y, w->dir == FACE_LEFT);
}
static void hero(void)
{
    int fig = gm.dir == FACE_UP ? 2 : gm.dir == FACE_DOWN ? 1 : 0, f = 0;
    if (P.walking)
        f = 5 + (P.walked * 2 / 7 & 7);
    else if (P.reach > 0)
        f = 4;
    else if (talking(0))
        f = P.timer < 10 ? 0 : (P.t / 3 + P.line[0]) % 3;
    else if (P.t % 71 < 3)
        f = 3;
    figure(fig, f, gm.x, gm.y, gm.dir == FACE_LEFT);
}

/* ---- things that move by themselves ---- */
static const int8_t sines[32] = { 0, 12, 24, 36, 45, 53, 59, 63, 64, 63, 59, 53, 45, 36, 24, 12, 0, -12, -24, -36, -45, -53, -59, -63, -64, -63, -59, -53, -45, -36, -24, -12 };
static int sn(int a) { return sines[a & 31]; }
static int sn8(int a) { a &= 255; return (sines[a >> 3] * (8 - (a & 7)) + sines[(a >> 3) + 1 & 31] * (a & 7)) / 8; }       /* 256 to a turn */
static void glow(int cx, int cy, int r, int cr, int cg, int cb, int k)
{
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            int d = (x - cx) * (x - cx) + (y - cy) * (y - cy), q = r * r;
            if (d < q) {
                int v = (q - d) * k / q;
                add_dot(x, y, cr * v >> 8, cg * v >> 8, cb * v >> 8);
            }
        }
}
static void effects(bool above)         /* some are behind the people, some before them */
{
    for (int i = 0; i < R.nfx; i++) {
        const struct fx *f = &R.fx[i];
        int x = f->x, y = f->y, t = P.t;
        if (!holds(f->cond))
            continue;
        if (!above && f->kind == FXFIRE) {
            int w = f->w ? f->w : 18;
            for (int k = 0; k < w; k++) {
                int a = iabs(k * 2 - w), h = 3 + (w - a) * 5 / w + (sn(t * 3 + k * 9) + sn(t * 5 - k * 5)) / 32 + (t * 7 + k * 13 & 3);
                for (int j = 0; j < h; j++)
                    if ((unsigned)(x - w / 2 + k) < SW)
                        scr[y - j][x - w / 2 + k] = j * 3 < h ? 0xfff0a0 : j * 3 < h * 2 ? 0xffb038 : 0xe85c18;
            }
            glow(x, y, 34, 90, 42, 10, 90 + sn(t * 3) / 2 + sn(t * 7) / 3);
        } else if (!above && f->kind == FXPEND) {
            int s = sn(t * 8 / 5) / 20, px = lim(x, 5, SW - 6);
            uint32_t back = scr[y][px - 4];
            box(px - 3, y - 2, 7, 5, back);
            box(px + s - 1, y - 1, 3, 3, 0xd8a840), dot(px + s - 1, y - 1, 0xf8e090);
            for (int k = 1; k < 9; k++)
                if (y - 2 - k >= 0)
                    dot(px + s * (9 - k) / 9, y - 2 - k, 0xa88040);
        } else if (!above && f->kind == FXGEAR) {      /* five spokes, going round in the hole of a painted wheel */
            int r = f->w & 255, a0 = f->w & 256 ? -(t * 40 / r) : t * 40 / r, in = r * 26 / 100, out = r * 74 / 100;
            for (int dy = -out; dy <= out; dy++)
                for (int dx = -out; dx <= out; dx++) {
                    int d2 = dx * dx + dy * dy;
                    if (d2 < out * out && d2 >= in * in)
                        dot(x + dx, y + dy, 0x302418);
                }
            for (int k = 0; k < 5; k++) {
                int c = sn8(a0 + k * 51 + 64), s = sn8(a0 + k * 51);
                for (int d = in; d < out; d++)
                    for (int w = 0; w < (r > 15 ? 3 : r > 9 ? 2 : 1); w++)
                        dot(x + (c * d - s * w) / 64, y + (s * d + c * w) / 64, w ? 0xa87830 : 0xd8a848);
            }
        } else if (!above && f->kind == FXSPARK) {
            for (int j = 0; j < 7 + (t & 1); j++)
                add_dot(x + (sn(t * 5 + j * 4) * j / 200), y - j, 30, 80, 200), add_dot(x + 1 + (sn(t * 5 + j * 4) * j / 200), y - j, 30, 80, 200);
        } else if (!above && f->kind == FXWATER) {
            for (int r = y; r < f->y + 32 && r < RH; r++) {
                int s = (sn(t + r * 5) + sn(t * 2 - r * 3)) / 45;
                uint32_t row[SW];
                for (int k = 0; k < SW; k++)
                    row[k] = scr[r][k];
                for (int k = 50; k < SW; k++)
                    if (k + s >= 0 && k + s < SW)
                        scr[r][k] = row[k + s];
            }
        } else if (!above && f->kind == FXSPOT) {
            for (int s = 0; s < 2; s++) {
                int cx = 200 + sn8(t * (s ? 3 : 2) + s * 90) * 60 / 64, cy = 76;
                for (int b = 20; b < 100; b++)
                    for (int a = cx - 20; a < cx + 20; a++) {
                        int d = (a - cx) * (a - cx) * 3 + (b - cy) * (b - cy);
                        if (d < 900)
                            add_dot(a, b, s ? 10 : 34, 16, s ? 44 : 14);
                    }
            }
        } else if (above && f->kind == FXSTEAM) {
            for (int k = 0; k < 7; k++) {
                int a = (t + k * 9) % 63, r = 2 + a / 8;
                glow(x + sn(a + k * 5) * a / 400, y - a / 2, r, 150, 150, 160, 100 - a * 3 / 2);
            }
        } else if (above && f->kind == FXMIST) {
            for (int b = y; b < RH; b++)
                for (int a = 0; a < SW; a++) {
                    int v = sn8(a * 2 + t / 2 + b) + sn8(a * 3 - t / 3 - b * 5) + sn8(b * 6 + t / 4);
                    if (v > 0)
                        scr[b][a] = mix(scr[b][a], 0x98a4c0, v * lim(b - y, 0, 40) / 160);
                }
        } else if (above && f->kind == FXLAMP) {
            glow(x, y, 26, 80, 60, 24, 40 + sn(t) / 6 + (int)((uint32_t)t * 2654435u >> 9 & 7));
        } else if (above && f->kind == FXRED) {
            glow(x, y, 16, 160, 20, 10, 60 + sn8(t * 5));
        } else if (above && f->kind == FXMOTES) {
            for (int k = 0; k < 14; k++) {
                int a = (k * 71 + t / 5 + sn8(t + k * 40) / 9) % SW, b = (k * 37 + t / (7 + k % 5)) % 100 + 10;
                add_dot(a, b, 40, 36, 26);
            }
        }
    }
}

/* ---- the whole room ---- */
static bool shown(const struct who *w) { return !(P.hidden >> w->sp & 1) && holds(w->cond); }
static void draw_room(void)
{
    picture(R.pic);
    for (int i = 0; i < R.nprop; i++)
        if (R.prop[i].x == NONE16 && holds(R.prop[i].cond))
            sprite(n_pics + R.prop[i].id, 0, 0, 0, -1, false, 0);
    effects(false);
    int cat_y = 0;
    bool cat = cat_here(&cat_y) && P.mode == M_ROOM;
    /* everybody, from the back to the front */
    int done = -1;
    uint32_t drew[1] = { 0 };
    for (;;) {
        int best = -1, bz = 9999;
        for (int i = 0; i < R.nwho + R.nprop + 1 + cat; i++) {
            int z;
            if (drew[0] >> i & 1)
                continue;
            if (i < R.nwho)
                z = shown(&R.who[i]) ? R.who[i].y : -1;
            else if (i < R.nwho + R.nprop)
                z = R.prop[i - R.nwho].x != NONE16 && holds(R.prop[i - R.nwho].cond) ? R.prop[i - R.nwho].z : -1;
            else if (i == R.nwho + R.nprop)
                z = nohero() ? -1 : gm.y;
            else
                z = cat_y;
            if (z >= 0 && z < bz)
                best = i, bz = z;
        }
        if (best < 0)
            break;
        drew[0] |= 1u << best;
        done = best;
        if (best < R.nwho) {
            one_person(&R.who[best]);
        } else if (best < R.nwho + R.nprop) {
            const struct prop *q = &R.prop[best - R.nwho];
            const uint8_t *p = art_part(n_pics + q->id), *s = p + r32(p + 770);
            if (q->id >= n_props - CUT_OUTS)   /* cut out of the room itself */
                sprite(n_pics + q->id, 0, 0, 0, q->z, false, 0);
            else
                sprite(n_pics + q->id, 0, q->x - s16(s) - s16(s + 4) / 2, q->y - s16(s + 2) - s16(s + 6), q->z, false, 0);
        } else if (best == R.nwho + R.nprop) {
            hero();
        } else {
            draw_edwin();
        }
    }
    (void)done;
    draw_lying_card();
    effects(true);
    if (nohero())                       /* where one can go */
        for (int i = 0; i < R.nhot; i++) {
            const struct hot *h = &R.hot[i];
            if ((h->verb & 15) != V_WALK || !holds(h->cond))
                continue;
            int x = h->x + 17, y = h->y - 6 + sn(P.t * 2 + i * 7) / 40;
            for (int r = 0; r < 7; r++)
                box(x - (7 - r) / 2, y + r, 8 - r, 1, r ? 0xd83828 : 0xf88868);
            dot(x - 1, y + 2, 0xfff0d0), dot(x, y + 2, 0xfff0d0);
        }
}

/* ---- what is under the pointer ---- */
struct target { int obj, verb, ax, ay, dir; bool exit; const char *name; };
static struct target target_at(int x, int y)
{
    struct target t = { -1, 0, 0, 0, 0, false, 0 };
    int best = 1 << 30;
    if (y < 0 || y >= RH || x < 0 || x >= SW)
        return t;
    for (int i = 0; i < R.nhot; i++) {
        const struct hot *h = &R.hot[i];
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h && h->w * h->h < best && holds(h->cond)) {
            best = h->w * h->h;
            t = (struct target){ h->obj, h->verb & 15, h->ax, h->ay, h->dir, (h->verb & 16) != 0, str(h->name) };
        }
    }
    int near = -1;
    for (int i = 0; i < R.nwho; i++) {
        const struct who *w = &R.who[i];
        int b[4];
        if (!shown(w))
            continue;
        figure_box(2 + w->sp, w->x, w->y, w->dir == FACE_LEFT, b);
        if (x >= b[0] && x < b[0] + b[2] && y >= b[1] && y < b[1] + b[3] && w->y > near && front && front[y * SW + x] <= w->y && (best > 260 || near >= 0)) {
            near = w->y;
            best = 0;
            t = (struct target){ w->obj, V_TALK, w->ax, w->ay, w->adir, false, speaker_name(w->sp) };
        }
    }
    return t;
}
static const char *item_name(int it) { return str(r16(t_items + 2 + it * 4 + 2)); }

/* ---- the script ---- */
static int find(int v, int a, int b)
{
    int n = r16(t_scripts);
    for (int i = 0; i < n; i++) {
        const uint8_t *p = t_scripts + 2 + i * 8;
        if (r16(p) == v && r16(p + 2) == a && r16(p + 4) == b)
            return r16(p + 6);
    }
    return -1;
}
static void run(int pc)
{
    P.pc = pc;
    P.sp = 0;
    P.wait = pc < 0 ? W_IDLE : W_NONE;
}
static void perform(int v, int a, int b)        /* the story's answer, or a general one */
{
    int pc = -1;
    if (v == V_SHOW || v == V_WITH) {
        pc = find(v, a, b);
        if (pc < 0 && v == V_WITH)
            pc = find(V_WITH, b, a);
        if (pc < 0)
            pc = find(v == V_SHOW ? V_WITH : V_SHOW, a, b);
        if (pc < 0)
            pc = is_person(b) ? find(V_SHOW, NONE16, NONE16) : find(V_WITH, NONE16, NONE16);
    } else {
        pc = find(v, a, NONE16);
        if (pc < 0 && v != V_WALK)
            pc = find(v, NONE16, NONE16);
    }
    run(pc);
}
static bool page_of(const char *s, int page, int *from, int *n)         /* four lines at a time */
{
    static int at[24], len[24];
    int lines = wrap(s, 250, at, len, 24);
    P.say_pages = (lines + 3) / 4;
    *from = page * 4;
    *n = lines - *from < 4 ? lines - *from : 4;
    return *n > 0;
}
static int page_time(void)
{
    int at[24], len[24], n = wrap(P.line, 250, at, len, 24), c = 0;
    for (int i = P.say_page * 4; i < n && i < P.say_page * 4 + 4; i++)
        c += len[i];
    int t = 26 + c * 4 / 3;
    return P.speed == 0 ? t * 3 / 2 : P.speed == 2 ? t * 2 / 3 : t;
}
static void fresh_page(void)            /* and it is said aloud, after a fashion (voice.h) */
{
    int from, n, at[24], len[24];
    P.timer = page_time();
    if (!page_of(P.line, P.say_page, &from, &n))
        return;
    wrap(P.line, 250, at, len, 24);
    play_voice(P.speaker, P.line + at[from], at[from + n - 1] + len[from + n - 1] - at[from]);
}
static void enter_room(int id, int x, int y, int dir)
{
    load_room(id);
    gm.x = x == NONE16 ? R.sx : x, gm.y = x == NONE16 ? R.sy : y, gm.dir = x == NONE16 ? R.sdir : dir;
    if (!nohero())
        place(gm.x, gm.y, &gm.x, &gm.y);
    if (P.music != R.music)
        play_music(P.music = R.music);
}
static int option(int i, int f)         /* a field of the question's option: text, condition, once, where */
{
    return r16(t_code + P.pc + 2 + i * 8 + f * 2);
}
static bool once_done(int k) { return k != NONE16 && (gm.once[k >> 3] >> (k & 7) & 1); }
static void ask(void)                   /* P.pc is just after the O_ASK */
{
    int n = r16(t_code + P.pc);
    P.nopt = 0;
    for (int i = 0; i < n && P.nopt < 12; i++)
        if (holds(option(i, 1)) && !once_done(option(i, 2)))
            P.opt[P.nopt++] = i;
    if (P.nopt)
        P.wait = W_ASK;
    else
        P.pc = r16(t_code + P.pc + 2 + n * 8);
}
static void choose(int k)
{
    if (k < 0 || k >= P.nopt)
        return;
    int i = P.opt[k], o = option(i, 2);
    if (o != NONE16)
        gm.once[o >> 3] |= (uint8_t)(1 << (o & 7));
    utter(0, str(option(i, 0)));
    P.pc = option(i, 3);
    P.wait = W_NONE;
}
static void script(void)                /* until it waits for something */
{
    for (int guard = 0; P.wait == W_NONE && guard < 2000; guard++) {
        const uint8_t *p = t_code + P.pc;
        int a = r16(p + 1);
        switch (*p) {
        case O_END:
            if (P.sp)
                P.pc = P.stack[--P.sp];
            else
                P.wait = W_IDLE;
            break;
        case O_SAY:
            P.speaker = a, P.line = str(r16(p + 3)), P.say_page = 0, P.pc += 5, P.wait = W_SAY;
            utter(a, P.line);
            fresh_page();
            break;
        case O_JMP: P.pc = a; break;
        case O_JZ: P.pc = holds(a) ? P.pc + 5 : r16(p + 3); break;
        case O_SET: put_flag(a, true), P.pc += 3; break;
        case O_CLEAR: put_flag(a, false), P.pc += 3; break;
        case O_GET:
            if (!flag(a) && gm.nitems < 32)
                gm.items[gm.nitems++] = (uint8_t)a;
            put_flag(a, true), P.pc += 3;
            P.scroll = gm.nitems > 16 ? (gm.nitems - 9) / 8 * 8 : 0;
            break;
        case O_LOSE:
            for (int i = 0; i < gm.nitems; i++)
                if (gm.items[i] == a) {
                    for (int j = i; j < gm.nitems - 1; j++)
                        gm.items[j] = gm.items[j + 1];
                    gm.nitems--;
                    break;
                }
            if (P.scroll >= gm.nitems)
                P.scroll = 0;
            put_flag(a, false), P.pc += 3;
            break;
        case O_NOTE: {
            bool have = false;
            for (int i = 0; i < gm.nnotes; i++)
                have |= gm.notes[i] == a;
            if (!have && gm.nnotes < 32) {
                gm.notes[gm.nnotes++] = (uint8_t)a;
                P.look = 60;
                play_sound(7);
            }
            P.pc += 3;
            break;
        }
        case O_GOTO:
            P.to_room = a, P.to_x = r16(p + 3), P.to_y = r16(p + 5), P.to_dir = r16(p + 7);
            P.wait = W_OUT, P.timer = 6;
            break;
        case O_CALL:
            if (P.sp < 8)
                P.stack[P.sp++] = P.pc + 3;
            P.pc = a;
            break;
        case O_ASK: P.pc++, ask(); break;
        case O_WAIT: P.timer = a, P.wait = W_WAIT, P.pc += 3; break;
        case O_PAPER: P.speaker = a, P.head = str(r16(p + 3)), P.line = str(r16(p + 5)), P.timer = 200 + length(P.line) * 2, P.wait = W_CARD, P.pc += 7; play_sound(8); break;
        case O_CARD: P.head = 0, P.line = str(a), P.timer = 60 + length(P.line), P.wait = W_CARD, P.pc += 3; break;
        case O_SOUND: play_sound(a), P.pc += 3; break;
        case O_MUSIC: play_music(P.music = a), P.pc += 3; break;
        case O_HIDE: P.hidden |= 1u << a, P.pc += 3; break;
        case O_REACH: P.reach = 9, P.timer = 9, P.wait = W_WAIT, P.pc++; break;
        case O_CREDITS: P.mode = M_CREDITS, P.credits = 0, P.wait = W_IDLE, P.can_resume = false; break;
        case O_ALT: {
            int n = r16(p + 3), k = gm.alts[a & 63]++ % n;
            P.pc = r16(p + 5 + k * 2);
            break;
        }
        default: P.wait = W_IDLE; break;
        }
    }
}

/* ---- saving ---- */
static uint32_t game_sum(const struct game *g)
{
    uint32_t h = 2166136261u;
    const uint8_t *p = (const uint8_t *)g;
    for (uint32_t i = 12; i < sizeof *g; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static uint32_t story_sum(void)         /* a game goes with the story it was begun in */
{
    uint32_t h = T_len;
    for (uint32_t i = 0; i < T_len; i += 61)
        h = (h ^ T[i]) * 16777619u;
    return h;
}
/* 1.0's story had the same places, things, notes and flags; its questions were numbered otherwise */
#if BOOK == 1
#define OLD_STORY 0xb5948f34u
#else
#define OLD_STORY story_sum()
#endif
static bool can_save(void) { return P.mode != M_TITLE && P.mode != M_TITLES && P.mode != M_CREDITS && P.mode < M_PARLOUR && P.wait == W_IDLE; }
static void game_seal(struct game *g) { *g = gm; g->magic = GAME_MAGIC; g->story = story_sum(); g->sum = game_sum(g); }
static bool game_good(const struct game *g)
{
    if (g->magic != GAME_MAGIC || (g->story != story_sum() && g->story != OLD_STORY) || g->sum != game_sum(g) || g->room < 0 || g->room >= r16(t_rooms) ||
        g->nitems < 0 || g->nitems > 32 || g->nnotes < 0 || g->nnotes > 32 || g->x < 0 || g->x >= SW || g->y < 0 || g->y >= RH || g->dir < 0 || g->dir > 3)
        return false;
    for (int i = 0; i < g->nitems; i++)
        if (!is_item(g->items[i]))
            return false;
    for (int i = 0; i < g->nnotes; i++)
        if (g->notes[i] >= r16(t_notes))
            return false;
    return true;
}
static void play_resume(const struct game *g)   /* one that game_good has passed */
{
    gm = *g;
    if (gm.story != story_sum()) {
        for (int i = 0; i < 64; i++)
            gm.once[i] = gm.alts[i] = 0;
        gm.story = story_sum();
    }
    int x = gm.x, y = gm.y, d = gm.dir;
    P.mode = M_ROOM, P.reach = 0, P.scroll = 0, said_n = 0;
    enter_room(gm.room, x, y, d);
    P.wait = W_IN, P.timer = 6, P.pc = -1;
}
static void play_new(void)
{
    uint8_t *p = (uint8_t *)&gm;
    for (uint32_t i = 0; i < sizeof gm; i++)
        p[i] = 0;
    P.mode = M_ROOM, P.reach = 0, P.scroll = 0, said_n = 0;
    enter_room(0, NONE16, 0, 0);
    run(R.enter);
}
static bool play_init(const uint8_t *story, uint32_t len, const uint8_t *art)
{
    T = story, T_len = len, A = art;
    if (r32(T) != 0x32544b44 || r32(A) != 0x41544b44)
        return false;
    n_pics = (int)r32(A + 8), n_props = (int)r32(A + 12), n_figs = (int)r32(A + 16);
    n_flags = r16(story_part(0) + 6), n_strings = r16(story_part(0) + 8);
    t_strs = story_part(1), t_code = story_part(2), t_conds = story_part(3), t_items = story_part(4), t_speakers = story_part(5), t_notes = story_part(6);
    t_rows = story_part(7), t_goals = story_part(8), t_scripts = story_part(9), t_rooms = story_part(10), t_pins = story_part(11), t_links = story_part(12), t_ends = story_part(13);
    P.mode = M_TITLE, P.wait = W_IDLE, P.verb = P.held = P.pend_verb = P.pick = -1, P.speed = 1, P.music = -1;
    return true;
}
static void to_title(void)
{
    P.mode = M_TITLE, P.wait = W_IDLE;
    play_music(P.music = 7);
}

static void titles_tick(void);

/* ---- walking, and time ---- */
static void walk_to(int x, int y, int v, int a, int b, int dir)
{
    P.pend_verb = v, P.pend_a = a, P.pend_b = b, P.pend_dir = dir;
    if (nohero()) {
        P.walking = 0;
        P.tx = gm.x, P.ty = gm.y;
    } else {
        place(x, y, &P.tx, &P.ty);
    }
    P.walking = 1;
}
static void arrive(void)
{
    P.walking = 0;
    if (P.pend_dir >= 0)
        gm.dir = P.pend_dir;
    int v = P.pend_verb;
    P.pend_verb = -1;
    if (v >= 0)
        perform(v, P.pend_a, P.pend_b);
}
static void step(void)
{
    int dx = P.tx - gm.x, dy = P.ty - gm.y;
    if (!dx && !dy) {
        arrive();
        return;
    }
    int sx = lim(dx, -3, 3), x = gm.x + sx, y = gm.y, lo, hi;
    if (dy)                             /* slantwise, so as to be there when x is */
        y += iabs(dx) > 3 ? lim(dy * 3 / iabs(dx) + (P.t % iabs(dx) < iabs(dy * 3) % iabs(dx) ? (dy < 0 ? -1 : 1) : 0), -2, 2) : lim(dy, -2, 2);
    band(x, &lo, &hi);
    if (y < lo - 2 || y > hi + 2)       /* round the corner of something: first down, then along */
        x = gm.x, y = gm.y + (y < lo ? 2 : -2);
    else
        y = lim(y, lo, hi);
    gm.dir = x == gm.x ? (iabs(dx) > 6 ? gm.dir : y < gm.y ? FACE_UP : FACE_DOWN) : iabs(dy) > iabs(dx) * 2 ? (dy < 0 ? FACE_UP : FACE_DOWN) : dx < 0 ? FACE_LEFT : FACE_RIGHT;
    if (x == gm.x && y == gm.y) {
        gm.x = P.tx, gm.y = P.ty;
        return;
    }
    P.walked += iabs(x - gm.x) + iabs(y - gm.y);
    gm.x = x, gm.y = y;
}
static void next_page(void)
{
    int f, n;
    page_of(P.line, 0, &f, &n);
    if (++P.say_page < P.say_pages)
        fresh_page();
    else
        P.wait = P.mode == M_BOARD ? W_IDLE : W_NONE;
}
static void play_tick(void)             /* twenty a second */
{
    P.t++;
    if (P.look)
        P.look--;
    extras_tick();
    if (P.mode == M_CREDITS && ++P.credits > 2000)
        to_title();
    if (P.mode == M_TITLES)
        titles_tick();
#if BOOK == 1
    if (P.mode == M_PARLOUR)
        parlour_tick();
#endif
    if (P.mode == M_BOARD) {
        if (P.snap)
            P.snap--;
        if (P.wait == W_SAY && --P.timer <= 0)
            next_page();
    }
    if (P.mode != M_ROOM)
        return;
    gm.ticks++;
    if (P.reach)
        P.reach--;
    switch (P.wait) {
    case W_SAY:
        if (--P.timer <= 0)
            next_page();
        break;
    case W_WAIT: case W_CARD:
        if (--P.timer <= 0)
            P.wait = W_NONE;
        break;
    case W_OUT:
        if (--P.timer <= 0) {
            enter_room(P.to_room, P.to_x, P.to_y, P.to_dir);
            P.wait = W_IN, P.timer = 6, P.pc = R.enter == NONE16 ? -1 : R.enter;
            P.moved = true;
            cat_enter();
        }
        break;
    case W_IN:
        if (--P.timer <= 0)
            run(P.pc);
        break;
    case W_IDLE:
        if (P.walking)
            step();
        break;
    default:
        break;
    }
    if (P.wait == W_NONE)
        script();
}

/* ---- the panel ---- */
static const char *const verb_names[8] = { "Look at", "Talk to", "Take", "Open", "Use", "Show", "Walk to", "Use" };
enum { INV_X = 96, INV_Y = 156, SLOT_W = 22, SLOT_H = 22 };
static int verb_at(int x, int y) { return x >= 2 && x < 94 && y >= 156 && y < 198 ? (y - 156) / 14 * 2 + (x - 2) / 46 : -1; }
static int slot_at(int x, int y)
{
    if (x < INV_X || x >= INV_X + 8 * SLOT_W || y < INV_Y || y >= INV_Y + 2 * SLOT_H)
        return -1;
    int i = (y - INV_Y) / SLOT_H * 8 + (x - INV_X) / SLOT_W + P.scroll;
    return i < gm.nitems ? i : -1;
}
static bool on_book(int x, int y) { return x >= 276 && x < 318 && y >= 158 && y < 177; }
static bool on_board(int x, int y) { return x >= 276 && x < 318 && y >= 178 && y < 199; }
static bool on_more(int x, int y) { return gm.nitems > 16 && x >= 272 && x < 318 && y >= 144 && y < 157; }
static void shade(int x, int y, int w, int h, uint32_t a, uint32_t b)    /* from a, above, to b */
{
    for (int j = 0; j < h; j++)
        box(x, y + j, w, 1, mix(a, b, h > 1 ? j * 256 / (h - 1) : 0));
}
enum { BRASS = 0xc89848, BRASS_HI = 0xf4d890, BRASS_LO = 0x7c5428 };
static void raised(int x, int y, int w, int h, uint32_t c, bool in)     /* a plate with its corners cut, in a thin frame of brass */
{
    shade(x + 1, y + 1, w - 2, h - 2, mix(c, in ? 0 : 0xffffff, in ? 70 : 36), mix(c, in ? 0xffffff : 0, in ? 20 : 80));
    box(x + 1, y, w - 2, 1, in ? BRASS_LO : BRASS), box(x + 1, y + h - 1, w - 2, 1, in ? BRASS : BRASS_LO), box(x, y + 1, 1, h - 2, in ? BRASS_LO : BRASS), box(x + w - 1, y + 1, 1, h - 2, BRASS_LO);
    dot(x + 1, y + 1, BRASS), dot(x + w - 2, y + 1, BRASS), dot(x + 1, y + h - 2, BRASS_LO), dot(x + w - 2, y + h - 2, BRASS_LO);
}
static void button(int x, int y, int w, int h, const char *s, int how)     /* 0, 1 with the pointer over it, 2 in, 3 not to be had */
{
    raised(x, y, w, h, how == 3 ? 0x2c2430 : how == 2 ? 0x8c5c30 : how ? 0x7c4c3c : 0x4c2c3c, how == 2);
    text(x + w / 2 - text_w(s, 40) / 2, y + h / 2 - 7, s, 40, how == 3 ? 0x6c6068 : how ? 0xfff0c0 : 0xe8cc94, 1);
}
static void bar_(int top)               /* black lacquer and a rail of brass, down to the bottom of the screen */
{
    shade(0, top, SW, SH - top, 0x34202e, 0x180e18);
    for (int y = top + 3; y < SH; y++)
        for (int x = 0; x < SW; x++)
            if ((sn8(x * 2 + y * 23) + sn8(x * 5 - y * 41)) / 16 > 2)
                scr[y][x] = mix(scr[y][x], 0x5c3440, 60);
    box(0, top, SW, 1, BRASS_HI), box(0, top + 1, SW, 1, 0xa87838), box(0, top + 2, SW, 1, 0x0c060c);
}
static int join(char *d, int at, int cap, const char *s)
{
    while (*s && at < cap - 1)
        d[at++] = *s++;
    d[at] = 0;
    return at;
}
static void sentence(char *d, int cap)
{
    struct target t = target_at(P.mx, P.my);
    int s = slot_at(P.mx, P.my), n = 0;
    const char *what = t.obj >= 0 ? t.name : s >= 0 ? item_name(gm.items[s]) : 0;
    d[0] = 0;
    if (P.held < 0 && (on_card(P.mx, P.my) || on_cat(P.mx, P.my))) {
        join(d, n, cap, on_card(P.mx, P.my) ? "Pick up a cigarette card" : "Stroke Edwin, who is passing");
        return;
    }
    if (P.held >= 0) {
        bool who = t.obj >= 0 && is_person(t.obj), show = who || P.verb == V_SHOW;
        n = join(d, n, cap, show ? "Show " : "Use ");
        n = join(d, n, cap, item_name(P.held));
        n = join(d, n, cap, show ? " to " : " with ");
        if (what && !(s >= 0 && t.obj < 0 && gm.items[s] == P.held))
            join(d, n, cap, what);
        else if (what)
            join(d, n, cap, "itself");
    } else if (what) {
        int v = P.verb >= 0 ? P.verb : t.obj >= 0 ? t.verb : V_LOOK;
        if (P.verb < 0 && t.obj < 0) {
            join(d, n, cap, what);
            return;
        }
        n = join(d, n, cap, verb_names[v]);
        n = join(d, n, cap, " ");
        join(d, n, cap, what);
    } else if (P.verb >= 0) {
        join(d, n, cap, verb_names[P.verb]);
    } else {
        join(d, n, cap, str(R.name));
    }
}
static void thread(int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = x1 - x0, dy = y1 - y0, n = iabs(dx) > iabs(dy) ? iabs(dx) : iabs(dy);
    for (int i = 0; i <= n; i++)
        dot(x0 + (n ? dx * i / n : 0), y0 + (n ? dy * i / n : 0), c);
}
static const char *const verb_words[6] = { "Look", "Talk", "Take", "Open", "Use", "Show" };
static const char *const verb_art[6] = {        /* 9 by 9: a glass, words, a hand, a door, a key, a card */
    "..###....|.#...#...|#..o..#..|#.o...#..|#.....#..|.#...##..|..###.##.|......###|.......##", ".#######.|#.......#|#.ooooo.#|#.......#|#.ooo...#|#.......#|.##.####.|.#.#.....|.##......",
    "...#.#...|.#.#.#.#.|.#.#.#.#.|.#.#.#.#.|.#######.|#.#####..|########.|.#######.|..#####..", "#######..|#....###.|#....####|#....####|#...o####|#....####|#....####|#######.#|......#..",
    "..###....|.#ooo#...|.#o.o#...|.#ooo#...|..###....|...#.....|...###...|...#.....|...###...", "#########|#ooo....#|#ooo.oo.#|#ooo....#|#....ooo#|#.......#|#.ooooo.#|#.......#|#########" };
static void verb_icon(int v, int x, int y, uint32_t c)
{
    for (int j = 0; j < 9; j++)
        for (int i = 0; i < 9; i++) {
            char k = verb_art[v][j * 10 + i];
            if (k != '.')
                dot(x + i, y + j, k == 'o' ? mix(c, 0x4c2c3c, 110) : c);
        }
}
static void draw_panel(void)
{
    char s[96];
    bar_(RH);
    bool busy = P.wait != W_IDLE;
    int over = verb_at(P.mx, P.my);
    for (int i = 0; i < 6; i++) {
        int x = 2 + i % 2 * 46, y = 157 + i / 2 * 14;
        bool on = P.verb == i;
        uint32_t c = busy ? 0x8c7c80 : on ? 0xfff0c0 : over == i ? 0xffe08c : 0xe8cc94;
        raised(x, y, 45, 13, on ? 0x8c5c30 : over == i && !busy ? 0x6c4048 : 0x4c2c3c, on);
        verb_icon(i, x + 3, y + 2, c), text(x + 14, y - 1, verb_words[i], 9, c, 1);
    }
    /* the pockets: one tray lined with velvet, and only what is there is seen */
    int tx = INV_X - 1, ty = INV_Y, tw = 8 * SLOT_W + 1, th = 2 * SLOT_H;
    shade(tx, ty, tw, th, 0x180c1c, 0x3a1c34);
    box(tx, ty, tw, 1, BRASS_LO), box(tx, ty, 1, th, BRASS_LO), box(tx, ty + th - 1, tw, 1, BRASS), box(tx + tw - 1, ty, 1, th, BRASS);
    for (int i = 1; i < 8; i++)
        dot(tx + i * SLOT_W, ty + SLOT_H, 0x9c7440), dot(tx + i * SLOT_W - 1, ty + SLOT_H, 0x5c3c30), dot(tx + i * SLOT_W, ty + SLOT_H + 1, 0x5c3c30);
    for (int i = 0; i < 16 && i + P.scroll < gm.nitems; i++) {
        int x = INV_X + i % 8 * SLOT_W, y = INV_Y + i / 8 * SLOT_H, k = i + P.scroll;
        bool on = gm.items[k] == P.held, lit = slot_at(P.mx, P.my) == k && !busy;
        shade(x + 1, y + 1, SLOT_W - 3, SLOT_H - 2, on ? 0xa07038 : lit ? 0x6c4458 : 0x44283c, on ? 0x6c4428 : lit ? 0x50304a : 0x301a2c);
        if (on)
            box(x + 1, y + 1, SLOT_W - 3, 1, BRASS_HI), box(x + 1, y + SLOT_H - 2, SLOT_W - 3, 1, BRASS_HI);
        sprite(n_pics + n_props, gm.items[k], x, y, -1, false, 0);
    }
    /* what would be done: on a name plate with wings */
    if (!busy) {
        sentence(s, sizeof s);
        int w = text_w(s, 96), x = SW / 2 - w / 2;
        shade(x - 8, 146, w + 16, 10, 0x140a14, 0x2c1824);
        box(x - 9, 147, 1, 8, BRASS), box(x + w + 8, 147, 1, 8, BRASS), dot(x - 8, 146, BRASS), dot(x + w + 7, 146, BRASS), dot(x - 8, 155, BRASS), dot(x + w + 7, 155, BRASS);
        for (int k = 0; k < 3; k++) {
            int l = lim(x - 14, 0, 60) - k * 14;
            if (l > 4)
                box(x - 11 - l, 148 + k * 3, l, 1, k ? BRASS_LO : BRASS), box(x + w + 11, 148 + k * 3, l, 1, k ? BRASS_LO : BRASS);
        }
        text(x, 144, s, 96, P.held >= 0 || P.verb >= 0 ? 0xffe08c : 0xf0e0c0, 1);
    }
    if (gm.nitems > 16)
        button(276, 145, 42, 12, "more", on_more(P.mx, P.my));
    /* the notebook: it opens by itself for a moment when something is written */
    bool bright = on_book(P.mx, P.my) || (P.look && P.look / 6 % 2);
    raised(276, 157, 42, 20, bright ? 0x7c4c3c : 0x3c2434, false);
    shade(283, 160, 27, 14, bright ? 0xc84c58 : 0xa03440, 0x6c1c28), box(284, 174, 27, 1, 0xf0e8d0), box(310, 161, 1, 13, 0xf0e8d0), box(283, 160, 27, 1, 0xe08088);
    box(287, 163, 14, 7, 0xf4e8c8), box(289, 165, 10, 1, 0x605040), box(289, 167, 7, 1, 0x605040), shade(304, 160, 3, 14, 0xf4d070, 0xa87830);
    /* the board, with its string */
    bright = on_board(P.mx, P.my);
    raised(276, 179, 42, 20, bright ? 0x7c4c3c : 0x3c2434, false);
    box(282, 181, 30, 16, 0x5c3820), shade(283, 182, 28, 14, bright ? 0xe0b880 : 0xc49c64, 0x9c7844);
    box(285, 184, 7, 5, 0xf8f0dc), box(300, 184, 8, 5, 0xf8f0dc), box(292, 190, 8, 5, 0xf8f0dc);
    thread(288, 185, 303, 185, 0xd02830), thread(303, 185, 296, 191, 0xd02830), dot(288, 185, 0xff8080), dot(303, 185, 0xff8080), dot(296, 191, 0xff8080);
}
static int ask_top(void)
{
    int h = 6, at[24], len[24];
    for (int k = 0; k < P.nopt; k++)
        h += wrap(str(option(P.opt[k], 0)), 298, at, len, 24) * 10 + 1;
    return h > SH - RH ? SH - h : RH;
}
static int ask_at(int x, int y)
{
    int top = ask_top() + 4, at[24], len[24];
    if (x < 0 || x >= SW)
        return -1;
    for (int k = 0; k < P.nopt; k++) {
        int h = wrap(str(option(P.opt[k], 0)), 298, at, len, 24) * 10 + 1;
        if (y >= top && y < top + h)
            return k;
        top += h;
    }
    return -1;
}
static void draw_ask(void)
{
    int top = ask_top(), y = top + 4, over = ask_at(P.mx, P.my);
    bar_(top);
    for (int k = 0; k < P.nopt; k++) {
        if (over == k)
            shade(2, y + 1, SW - 4, para(14, y, 298, str(option(P.opt[k], 0)), 0, false) + 1, 0x5c3440, 0x40242e);
        for (int d = 0; d < 5; d++)
            box(8 - (d < 3 ? d : 4 - d), y + 4 + d, (d < 3 ? d : 4 - d) * 2 + 1, 1, over == k ? 0xffe08c : 0xb08848);
        y += para(16, y, 298, str(option(P.opt[k], 0)), over == k ? 0xffe8a0 : 0xe0d0e0, true) + 1;
    }
}
static void speech_plate(int cx, int y, int most, int n, uint32_t c)     /* smoked glass behind the words */
{
    int x0 = cx - most / 2 - 5, w = most + 10, h = n * 11 + 4;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int a = x0 + i, b = y + j;
            bool end = i == 0 || i == w - 1, lid = j == 0 || j == h - 1;
            if ((unsigned)a < SW && (unsigned)b < RH && !(end && lid))
                scr[b][a] = end || lid ? mix(scr[b][a], mix(c, 0x100a18, 90), 170) : mix(scr[b][a], 0x100a18, 158);
        }
}
static void draw_speech(void)
{
    int at[24], len[24], from, n;
    if (!page_of(P.line, P.say_page, &from, &n))
        return;
    wrap(P.line, 250, at, len, 24);
    int x = SW / 2, y = 60;
    struct who *w = person(P.speaker);
    if (P.speaker == 0 && !nohero()) {
        x = gm.x, y = gm.y - 56;
    } else if (w) {
        int b[4];
        figure_box(2 + w->sp, w->x, w->y, false, b);
        x = w->x, y = b[1];
    } else {
        for (int i = 0; i < R.nhot; i++) {      /* the parrot, or a voice from under the bed */
            const struct hot *h = &R.hot[i];
            const char *a = str(h->name);
            if (P.speaker == r16(t_speakers) - 2 ? a[0] == 'p' && a[1] == 'a' && a[2] == 'r' : a[0] == 'u' && a[1] == 'n' && a[2] == 'd')
                x = h->x + h->w / 2, y = h->y - 2;
        }
        if (nohero() && P.speaker == 1)
            x = 250, y = 90;
        else if (nohero())
            x = SW / 2, y = 80;
    }
    int most = 0;
    for (int i = from; i < from + n; i++) {
        int k = text_w(P.line + at[i], len[i]);
        most = k > most ? k : most;
    }
    x = lim(x, most / 2 + 7, SW - most / 2 - 7);
    y = lim(y - 3 - n * 11, 3, RH - n * 11);
    speech_plate(x, y, most, n, speaker_colour(P.speaker));
    for (int i = 0; i < n; i++)
        text_edged(x - text_w(P.line + at[from + i], len[from + i]) / 2, y + i * 11, P.line + at[from + i], len[from + i], speaker_colour(P.speaker), 1);
}
static void big_picture(int sp, int x, int y, int w, int h)     /* somebody at twice their size, as far as there is room */
{
    const uint8_t *p = art_part(sp < n_figs - 2 ? n_pics + n_props + 1 + (sp ? 2 + sp : 1) : n_pics + SMALL_VOICE + (BOOK == 2 && sp == n_figs - 1)), *s = p + r32(p + 770);
    int sw = s16(s + 4), sh = s16(s + 6);
    s += 8;
    for (int j = 0; j < h - 6 && j / 2 < sh; j++)
        for (int i = 0; i < sw * 2; i++) {
            const uint8_t *c = p + s[j / 2 * sw + i / 2] * 3;
            int a = w / 2 - sw + i;
            if (s[j / 2 * sw + i / 2] && a >= 0 && a < w)
                dot(x + a, y + 6 + j, (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]));
        }
}
static void draw_paper(void)            /* the front page: whom they took, and in what spirit */
{
    int at[24], len[24], n;
    box(0, 0, SW, SH, 0x100a14), box(23, 7, 280, 190, 0x06040a), box(20, 4, 280, 190, 0xe8e0cc);
    const char *name = BOOK == 1 ? "THE LONDON LANTERN" : "THE DRUMBOGLE BUGLE";
    text(160 - text_w(name, 40), 6, name, 40, 0x201c20, 2);
    box(28, 29, 264, 1, 0x504840), box(28, 31, 264, 1, 0x504840);
    text(30, 32, "Late Extra", 20, 0x504840, 1), text(290 - text_w("One Penny", 9), 32, "One Penny", 9, 0x504840, 1);
    box(28, 45, 264, 1, 0x504840);
    n = wrap(P.head, 128, at, len, 2);
    for (int i = 0; i < n; i++)
        text(160 - text_w(P.head + at[i], len[i]), 48 + i * 23, P.head + at[i], len[i], 0x181418, 2);
    int y = 52 + n * 23, h = 186 - y;
    box(30, y, 76, h, 0x504840), box(31, y + 1, 74, h - 2, 0xb8b0a0);
    big_picture(P.speaker, 31, y + 1, 74, h - 2);
    for (int b = y; b < SH; b++)        /* and in no colours */
        for (int a = 30; a < 106; a++) {
            uint32_t c = scr[b][a];
            int v = (int)((c >> 16) * 5 + (c >> 8 & 255) * 9 + (c & 255) * 2) / 16;
            scr[b][a] = b < y + h ? (uint32_t)(v * 0x10101) - (uint32_t)(v / 12) : b < 194 ? 0xe8e0cc : 0x06040a;
        }
    y += para(114, y - 2, 176, P.line, 0x201c20, true) + 6;
    for (int c = 0; c < 2; c++)         /* and so on, for two columns */
        for (int b = y; b < 184; b += 4)
            box(114 + c * 90, b, 84 - (b * 7 + c * 31) % 19, 1, 0x988c7c);
}
static bool film_feet = true;           /* the suns in the lower corners */
static void film_frame(void)            /* a frame like a silent film's, and behind it a fan of the time */
{
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            int dx = x - 160, dy = 214 - y, ray = (dx * 9 / dy + 90) & 1, r = iabs(dx) + dy * 3 / 2;
            scr[y][x] = mix(ray ? 0x24142c : 0x180e20, 0x0c0610, lim(r * 256 / 420, 0, 256));
        }
    for (int i = 0; i < 2; i++) {
        int a = 9 + i * 4;
        uint32_t c = i ? BRASS_LO : BRASS;
        box(a + 14, a, SW - 2 * a - 28, 1, c), box(a + 14, SH - 1 - a, SW - 2 * a - 28, 1, c), box(a, a + 14, 1, SH - 2 * a - 28, c), box(SW - 1 - a, a + 14, 1, SH - 2 * a - 28, c);
    }
    for (int q = 0; q < 4; q++) {       /* steps at the corners, and a quarter of a sun in each */
        int sx = q & 1 ? -1 : 1, sy = q & 2 ? -1 : 1, ox = q & 1 ? SW - 1 - 9 : 9, oy = q & 2 ? SH - 1 - 9 : 9;
#define AT_(a, b, c) dot(ox + (a) * sx, oy + (b) * sy, c)
        for (int k = 0; k < 8; k++)
            AT_(14, k, BRASS), AT_(k, 14, BRASS), AT_(7 + k, 7, BRASS), AT_(7, 7 + k, BRASS);
        for (int b = 0; b < 26 && (q < 2 || film_feet); b++)
            for (int a = 0; a < 26; a++) {
                int d = a * a + b * b;
                if (d < 26 && d > 0)
                    AT_(17 + a, 17 + b, BRASS_HI);
                else if (d >= 49 && d < 420 && (a * 8 / (b + 1) % 3 == 1 || b * 8 / (a + 1) % 3 == 1) && (a > b ? b * 8 / (a + 1) % 3 == 1 : a * 8 / (b + 1) % 3 == 1))
                    AT_(17 + a, 17 + b, mix(BRASS, 0x180e20, d * 200 / 420));
            }
#undef AT_
    }
}
static void draw_card(void)
{
    if (P.head) {
        draw_paper();
        return;
    }
    film_frame();
    int at[24], len[24], n = wrap(P.line, 270, at, len, 24), big = P.line[0] == 'P' && P.line[1] == 'A' && P.line[2] == 'R', y = SH / 2 - n * 7 - (big ? 8 : 0);
    for (int i = 0; i < n; i++) {
        int k = big && i == 0 ? 2 : 1;
        text(SW / 2 - text_w(P.line + at[i], len[i]) * k / 2, y, P.line + at[i], len[i], k == 2 ? 0xe8b860 : 0xf0e4c8, k);
        y += k == 2 ? 32 : 14;
    }
}

static void small_picture(int obj, int x, int y);
/* ---- the notebook ---- */
static int book(bool draw)              /* returns how many pages it has */
{
    int col = 0, y = 21, n;
    const uint32_t ink = 0x2c2444, red = 0xa02c30;
#define FLOW(h) if (y + (h) > 192) { col++; y = 21; }
#define HERE (draw && col / 2 == P.page)
#define COLX (col % 2 ? 172 : 14)
#define SAY(s, c) { int h_ = para(0, 0, 134, s, 0, false); FLOW(h_) para(COLX, y, 134, s, c, HERE); y += h_ + 4; }
#define HEAD(s) { FLOW(34) if (HERE) { text(COLX, y, s, 40, red, 1); box(COLX, y + 11, 134, 1, 0xc89090); } y += 15; }
    HEAD("TO BE DONE")
    n = r16(t_goals);
    for (int i = 0; i < n; i++) {
        const uint8_t *p = t_goals + 2 + i * 6;
        if (!holds(r16(p + 2)))
            continue;
        SAY(str(r16(p)), ink)
        if (r16(p + 4))
            break;
    }
    n = r16(t_rows);
    bool any = false;
    for (int i = 0; i < n; i++) {
        const uint8_t *p = t_rows + 2 + i * 8;
        if (!flag(r16(p)))
            continue;
        if (!any)
            HEAD("THE TABLE")
        any = true;
        FLOW(24)
        if (HERE) {
            text(COLX, y, str(r16(p + 2)), 40, ink, 1);
            text(COLX + 6, y + 10, "house", 5, 0x8c7c74, 1), text(COLX + 42, y + 10, str(r16(p + 4)), 8, red, 1);
            text(COLX + 74, y + 10, "truth", 5, 0x8c7c74, 1), text(COLX + 110, y + 10, str(r16(p + 6)), 8, 0x2c6c3c, 1);
        }
        y += 24;
    }
    if (gm.nnotes)
        HEAD("WHAT I KNOW")
    for (int i = 0; i < gm.nnotes; i++)
        SAY(str(r16(t_notes + 2 + gm.notes[i] * 2)), ink)
    any = false;
    for (int i = 1; i < 31; i++) {      /* everybody who has said anything in this case */
        if (!is_met(i) || !who_lines[i])
            continue;
        if (!any)
            HEAD("WHO IS WHO")
        any = true;
        int h = para(0, 0, 106, who_lines[i], 0, false) + 14;
        h = h < 29 ? 29 : h;
        FLOW(h)
        if (HERE) {
            box(COLX - 1, y + 1, 24, 24, 0x8c6c48), shade(COLX, y + 2, 22, 22, 0xc8d0c8, 0x8c9c9c), small_picture(r16(t_items) + i, COLX, y + 2);
            text(COLX + 28, y, speaker_name(i), 40, red, 1), para(COLX + 28, y + 10, 108, who_lines[i], ink, true);
        }
        y += h;
    }
#undef SAY
#undef HEAD
#undef COLX
#undef HERE
#undef FLOW
    return col / 2 + 1;
}
static void draw_book(void)
{
    box(0, 0, SW, SH, 0x3c1c24);
    for (int y = 5; y < 196; y++)
        for (int x = 5; x < 315; x++) {
            int d = iabs(x - 160), k = d < 14 ? 60 - d * 4 : 0;
            uint32_t c = (y - 7) % 10 == 9 && y > 16 ? 0xdcd8d0 : 0xf4ecd4;
            scr[y][x] = mix(c, 0x6c5040, k + (x < 7 || x > 312 ? 40 : 0));
        }
    P.pages = book(false);
    P.page = lim(P.page, 0, P.pages - 1);
    book(true);
    if (P.page)
        button(12, 6, 40, 13, "back", P.mx < 130 ? 1 : 0);
    if (P.page < P.pages - 1)
        button(268, 6, 40, 13, "more", P.mx >= 190 ? 1 : 0);
    button(138, 6, 44, 13, "close", P.my < 20 && P.mx >= 130 && P.mx < 190 ? 1 : 0);
}

/* ---- the board: what is known, on cards, and red string ---- */
enum { CARD_W = 48, CARD_H = 47 };
static bool noted(int n)
{
    for (int i = 0; i < gm.nnotes; i++)
        if (gm.notes[i] == n)
            return true;
    return false;
}
static bool card_at(int n, int *x, int *y)      /* the corner of its place on this board */
{
    const uint8_t *p = t_pins + 2 + n * 6;
    int k = 0, all = 0, bit = P.board + 1;
    if (!(r16(p + 4) & bit))
        return false;
    for (int i = 0; i < r16(t_pins); i++)
        if (r16(t_pins + 2 + i * 6 + 4) & bit)
            all++, k += i < n;
    int per = all > 10 ? 6 : 5, dx = per == 6 ? 52 : 62, dy = per == 6 ? 50 : 62;
    *x = (SW - per * dx) / 2 + 2 + k % per * dx + (n * 5 & 3) - 1;
    *y = (per == 6 ? 4 : 18) + k / per * dy + (n * 7 & 3) - 1;
    return noted(n);
}
static int card_under(int x, int y)
{
    int cx, cy;
    for (int i = r16(t_notes) - 1; i >= 0; i--)
        if (card_at(i, &cx, &cy) && x >= cx && x < cx + CARD_W && y >= cy && y < cy + CARD_H)
            return i;
    return -1;
}
static const uint8_t *link(int i) { return t_links + 2 + i * 8; }
static int tied(void)
{
    int n = 0;
    for (int i = 0; i < r16(t_links); i++)
        n += flag(r16(link(i) + 4));
    return n;
}
static int loose(int board)             /* two cards that are up there and go together */
{
    for (int i = 0; i < r16(t_links); i++) {
        const uint8_t *p = link(i);
        int both = r16(t_pins + 2 + r16(p) * 6 + 4) & r16(t_pins + 2 + r16(p + 2) * 6 + 4);
        if (!flag(r16(p + 4)) && noted(r16(p)) && noted(r16(p + 2)) && both >> board & 1)
            return i;
    }
    return -1;
}
static bool has_second(void)            /* the second board is for the second day */
{
    for (int i = 0; i < gm.nnotes; i++)
        if (r16(t_pins + 2 + gm.notes[i] * 6 + 4) == 2)
            return true;
    return false;
}
static void string_between(int x0, int y0, int x1, int y1, uint32_t c, int sag)
{
    int n = iabs(x1 - x0) + iabs(y1 - y0) + 1, px = x0, py = y0;
    for (int i = 1; i <= 12; i++) {
        int x = x0 + (x1 - x0) * i / 12, y = y0 + (y1 - y0) * i / 12 + (sag * n / 100) * i * (12 - i) / 36;
        thread(px + 1, py + 2, x + 1, y + 2, 0x6c4c2c);
        thread(px, py, x, y, c), thread(px, py + 1, x, y + 1, mix(c, 0, 80));
        px = x, py = y;
    }
}
static void draw_pin(int x, int y) { box(x - 1, y - 1, 4, 4, 0x5c3c24), box(x - 2, y - 2, 4, 4, 0xc82830), dot(x - 1, y - 1, 0xffb0a8); }
static void small_picture(int obj, int x, int y)        /* 22 square: a thing, or somebody's head */
{
    int n = r16(t_items);
    if (obj < n) {
        sprite(n_pics + n_props, obj, x, y, -1, false, 0);
        return;
    }
    int sp = obj - n;
    if (sp >= n_figs - 2) {             /* the parrot */
        sprite(n_pics + SMALL_VOICE + (BOOK == 2 && sp == n_figs - 1), 0, x, y - 2, -1, false, 0);
        return;
    }
    const uint8_t *p = art_part(n_pics + n_props + 1 + (sp ? 2 + sp : 1)), *s = p + r32(p + 770);
    int x0 = s16(s), y0 = s16(s + 2), w = s16(s + 4), h = s16(s + 6);
    (void)y0;
    s += 8;
    for (int j = 0; j < 22 && j < h; j++)
        for (int i = 0; i < w; i++) {
            const uint8_t *c = p + s[j * w + i] * 3;
            int a = x0 + i - 11;
            if (s[j * w + i] && a >= 0 && a < 22)
                dot(x + a, y + j, (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]));
        }
}
static const char *const board_words[3] = { "close", "a hint", "the other board" };
static int board_word(int x, int y)
{
    if (y < 186)
        return -1;
    return x >= 280 ? 0 : x >= 236 ? 1 : x < 100 && has_second() ? 2 : -1;
}
static void draw_board(void)
{
    int x, y, a, b, over = card_under(P.mx, P.my), n = r16(t_notes);
    for (int j = 0; j < SH; j++)
        for (int i = 0; i < SW; i++) {
            uint32_t q = (uint32_t)(i * 7919 + j * 104729) * 2654435761u, r = (q ^ q >> 15) * 2246822519u >> 28;
            scr[j][i] = mix(r < 3 ? 0x94703c : r > 13 ? 0xc49c64 : 0xb08850, 0x2c1808, lim((iabs(i - 160) + iabs(j - 76) * 2) * 80 / 312 - 20, 0, 90));
        }
    box(0, 0, SW, 1, 0x8c5c34), box(0, 1, SW, 1, 0x5c3820), box(0, 2, SW, 1, 0x3c2414), box(0, 0, 1, 154, 0x8c5c34), box(1, 1, 1, 153, 0x4c2c18), box(SW - 1, 0, 1, 154, 0x3c2414), box(SW - 2, 1, 1, 153, 0x6c4428);
    int help = P.hint && P.wait == W_IDLE ? loose(P.board) : -1;
    for (int i = 0; i < n; i++) {
        if (!card_at(i, &x, &y))
            continue;
        bool lit = i == P.pick || (over == i && P.wait == W_IDLE);
        if (help >= 0 && P.t & 8 && (i == r16(link(help)) || (P.hint > 1 && i == r16(link(help) + 2))))
            lit = true;
        for (int j = 0; j < CARD_H; j++)        /* its shadow on the cork */
            for (int q = 0; q < CARD_W; q++)
                if (y + j + 3 < SH)
                    scr[y + j + 3][lim(x + q + 2, 0, SW - 1)] = mix(0x5c4020, 0x94703c, 60);
        shade(x, y, CARD_W, CARD_H, lit ? 0xfffcec : 0xf4ecd4, lit ? 0xfff0c0 : 0xd8c8a4), box(x + 3, y + 24, CARD_W - 6, 1, 0xc8b48c);
        if (lit)
            box(x, y, CARD_W, 1, 0xd02830), box(x, y + CARD_H - 1, CARD_W, 1, 0xd02830), box(x, y, 1, CARD_H, 0xd02830), box(x + CARD_W - 1, y, 1, CARD_H, 0xd02830);
    }
    for (int i = 0; i < r16(t_links); i++) {
        const uint8_t *p = link(i);
        if (flag(r16(p + 4)) && card_at(r16(p), &x, &y) && card_at(r16(p + 2), &a, &b))
            string_between(x + CARD_W / 2, y + 2, a + CARD_W / 2, b + 2, 0xd82830, 8);
    }
    if (P.snap && card_at(P.snap_a, &x, &y) && card_at(P.snap_b, &a, &b)) {     /* it falls */
        int d = 14 - P.snap;
        string_between(x + CARD_W / 2, y + 2 + d * d, a + CARD_W / 2, b + 2 + d * d, 0x9c7878, 12 + d * 3);
    }
    for (int i = 0; i < n; i++) {       /* over the string, so that it can be read */
        if (!card_at(i, &x, &y))
            continue;
        const uint8_t *p = t_pins + 2 + i * 6;
        small_picture(r16(p + 2), x + 13, y + 3);
        int at[4], len[4], k = wrap(str(r16(p)), 46, at, len, 2);
        for (int q = 0; q < k; q++)
            text(x + CARD_W / 2 - text_w(str(r16(p)) + at[q], len[q]) / 2, y + 24 + q * 10 + (k == 1 ? 5 : 0), str(r16(p)) + at[q], len[q], 0x2c2444, 1);
    }
    for (int i = 0; i < n; i++)
        if (card_at(i, &x, &y))
            draw_pin(x + CARD_W / 2, y + 2);
    if (P.pick >= 0 && card_at(P.pick, &x, &y))
        string_between(x + CARD_W / 2, y + 2, P.mx, P.my, 0xf04038, 14);
    /* below: what the card says, or what he makes of it */
    bar_(154);
    if (P.wait == W_SAY) {
        int at[24], len[24], from, k;
        if (page_of(P.line, P.say_page, &from, &k)) {
            wrap(P.line, 250, at, len, 24);
            box(7, 162, 24, 24, 0xb08848), shade(8, 163, 22, 22, 0x4c4460, 0x2c2438), small_picture(r16(t_items), 8, 163);
            for (int i = 0; i < k; i++)
                text(40, 157 + i * 10, P.line + at[from + i], len[from + i], speaker_colour(0), 1);
        }
        return;
    }
    char s[64];
    if (over >= 0)
        para(8, 157, 304, str(r16(t_notes + 2 + over * 2)), 0xf0e4c8, true);
    else
        para(8, 157, 304, !gm.nnotes ? "Whatever I find out will be pinned up here." : P.pick >= 0 ? "And what does it go with?" :
             loose(P.board) >= 0 ? "Two of these belong together. Pull a string from one card to the other." : "Nothing more goes together, for the present.", 0xb8a8c0, true);
    ksnprintf(s, sizeof s, "%d of %d strings tied", tied(), r16(t_links));
    text(160 - text_w(s, 64) / 2, 187, s, 64, 0x9c8468, 1);
    int w = board_word(P.mx, P.my);
    button(281, 187, 37, 12, board_words[0], w == 0), button(236, 187, 43, 12, board_words[1], loose(P.board) < 0 ? 3 : w == 1);
    if (has_second())
        button(2, 187, 96, 12, board_words[2], w == 2);
}
static void board_open(void)
{
    P.mode = M_BOARD, P.verb = P.held = -1, P.walking = 0, P.pend_verb = -1, P.pick = -1, P.hint = 0, P.snap = 0;
    P.board = has_second() && loose(0) < 0;
}
static void board_join(int a, int b)
{
    static const char *const no[] = { "No. I can hear the string complaining.", "They are both true, and they have nothing to say to each other.", "I should like it to be so. It is not so.", "No, no. That is how the Inspector would do it." };
    P.pick = -1;
    P.speaker = 0, P.say_page = 0;
    for (int i = 0; i < r16(t_links); i++) {
        const uint8_t *p = link(i);
        if ((r16(p) == a && r16(p + 2) == b) || (r16(p) == b && r16(p + 2) == a)) {
            bool was = flag(r16(p + 4));
            put_flag(r16(p + 4), true);
            P.line = str(r16(p + 6)), P.hint = 0;
            play_sound(was ? 0 : 1);
            P.wait = W_SAY;
            fresh_page();
            return;
        }
    }
    P.line = no[(a * 5 + b + P.t) & 3];
    P.snap = 14, P.snap_a = a, P.snap_b = b;
    P.wait = W_SAY;
    fresh_page();
}
static void board_click(int x, int y)
{
    if (P.wait == W_SAY) {
        next_page();
        return;
    }
    int c = card_under(x, y), w = board_word(x, y);
    if (c >= 0 && P.pick >= 0 && c != P.pick) {
        board_join(P.pick, c);
    } else if (c >= 0) {
        P.pick = P.pick == c ? -1 : c;
        play_sound(0);
    } else {
        P.pick = -1;
        if (w == 0)
            P.mode = M_ROOM;
        else if (w == 1 && loose(P.board) >= 0)
            P.hint = P.hint < 2 ? P.hint + 1 : 0;
        else if (w == 2)
            P.board ^= 1, P.hint = 0;
        if (w >= 0)
            play_sound(0);
    }
}
static void play_release(int x, int y)  /* the string can be pulled across, too */
{
    int c = P.mode == M_BOARD && P.wait == W_IDLE && P.pick >= 0 ? card_under(x, y) : -1;
    if (c >= 0 && c != P.pick)
        board_join(P.pick, c);
}

/* ---- the title and the end ---- */
#if BOOK == 1
static const char *const title_words[6] = { "A New Case", "Go On", "Open a Case", "Parlour Game", "Short Cases", "The Album" };
static int title_at(int x, int y) { return y >= 178 && y < 195 && x >= 12 && x < 312 && (x - 12) % 100 < 96 ? 3 + (x - 12) / 100 : y >= 151 && y < 173 && x >= 12 && x < 312 && (x - 12) % 100 < 96 ? (x - 12) / 100 : -1; }
static void draw_title(void)
{
    picture(n_pics - 1);
    for (int b = 60; b < RH; b++)       /* the fog goes by */
        for (int a = 0; a < SW; a++) {
            int v = sn8(a * 2 + P.t / 2 + b) + sn8(a * 3 - P.t / 3 - b * 5);
            if (v > 0)
                scr[b][a] = mix(scr[b][a], 0x8490b0, v * (b - 60) / 180);
        }
    glow(20, 46, 30, 80, 60, 24, 50 + sn(P.t) / 5), glow(249, 54, 30, 60, 44, 12, 40 + sn8(P.t * 3) / 4);
    for (int i = 0; i < 3; i++)
        R.tint[i] = 215;
    figure(P.t % 160 < 60 ? 1 : 0, P.t % 71 < 3 ? 3 : 0, 70, 141, false);
    figure(3, P.t % 83 < 3 ? 3 : 0, 154, 141, true);
    bar_(RH);
    for (int j = 0; j < OWNER_H; j++)
        for (int i = 0; i < OWNER_W; i++)
            if (owner_at(i, j))
                dot(SW - OWNER_W - 2 + i, RH - 14 + j, 0x100c18), dot(SW - OWNER_W - 3 + i, RH - 15 + j, 0xe8dcc0);
    int over = title_at(P.mx, P.my);
    for (int i = 0; i < 3; i++) {
        bool off = i == 1 && !P.can_resume;
        raised(12 + i * 100, 151, 96, 22, off ? 0x2c2430 : over == i ? 0x7c5038 : 0x4c3444, false);
        text(12 + i * 100 + 48 - text_w(title_words[i], 20) / 2, 157, title_words[i], 20, off ? 0x6c6068 : over == i ? 0xfff0c0 : 0xe0c890, 1);
    }
    for (int i = 3; i < 6; i++) {
        raised(12 + (i - 3) * 100, 178, 96, 17, over == i ? 0x7c5038 : 0x3c3050, false);
        text(12 + (i - 3) * 100 + 48 - text_w(title_words[i], 20) / 2, 181, title_words[i], 20, over == i ? 0xfff0c0 : 0xd0c0e0, 1);
    }
}
static const char *const credit_lines[] = {
    "DEATH KEEPS TIME", "", "A mystery for Ninefold", "", "", "with", "Anatole Tessel", "Miss Winifred Bell", "", "Inspector Grubb of the Yard", "Constable Wimple, now quite warm", "", "Stokes, who did not do it", "Lady Cordelia, who never looked",
    "Captain Carrow, who missed", "Dr. Moule, who was late", "Mrs. Pettigrew, who used sugar", "Miss Ivy, who sang", "Elsie, who was on time", "", "Mr. Finch and the Harmonia", "Mr. Pottle, whom one may ring at night", "Miss Crumb, who liked it all",
    "Tuppence, who kept the change", "Mr. Trundle, who never lost a bag", "Mr. Dole and Old Barnaby", "Mr. Vane, who was never late", "Bert Noakes, half a crown richer", "Madame Olga, of all the Russias", "Mrs. Lawes, who saw it coming", "Gus Lamont and his Thursday Men", "The Commodore, as himself", "", "Sergeant Huckaby, now in Hull", "The Great Zambini (Alf Potts)", "Mr. Tansy, still on duty", "Miss Prudence Quill, inventor", "Sergeant-Major Bristow and his cocoa", "Miss Kit Farraday, upside down", "Mr. Amos Oakapple and the Great Clock", "",
    "and Mr. Julian Sable,", "who missed his train,", "and then his aeroplane", "", "", "No clocks were harmed.", "Two were.", "They are both going again.", "", "", "*1", "*2", "*3", "", "", "THE END" };
#else
#include "apps/sleeper/book.h"
#endif
static const char *credit(int i, char *d, int cap)       /* the last lines are about the player */
{
    const char *s = credit_lines[i];
    if (s[0] != '*')
        return s;
    int k = tied(), all = r16(t_links), e = 0, n = r16(t_ends);
    for (int q = 0; q < n; q++)
        e += flag(r16(t_ends + 2 + q * 2));
    if (s[1] == '1')
        ksnprintf(d, cap, "Strings tied: %d of %d", k, all);
    else if (s[1] == '2')
        ksnprintf(d, cap, "Cases closed too soon: %d of %d", e, n);
    else
        ksnprintf(d, cap, "You think like %s", k == all ? "Mr. Tessel" : k * 3 >= all * 2 ? "Miss Bell" : k * 3 >= all ? "a sergeant" : k ? "Inspector Grubb" : "the parrot");
    return d;
}
static void draw_credits(void)
{
    char own[64];
    picture(n_pics - 1);
    front = 0;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            scr[y][x] = y < RH ? mix(scr[y][x], 0x0c0814, 190) : 0x0c0814;
    int n = (int)(sizeof credit_lines / sizeof *credit_lines);
    for (int i = 0; i < n; i++) {
        int k = i == 0 || i == n - 1 ? 2 : 1, y = 200 + i * 16 + (i ? 14 : 0) - P.credits / 2, last = 200 + (n - 1) * 16 + 14 - P.credits / 2;
        if (last < 90)                  /* and there it stays */
            y += 90 - last;
        if (y > -30 && y < SH)
            text_edged(SW / 2 - text_w(credit(i, own, sizeof own), 60) * k / 2, y, credit(i, own, sizeof own), 60, k == 2 ? 0xe8b860 : 0xf0e4c8, k);
    }
}

/* ---- the opening titles: a film of the time, and no colour in it until the end ----
 * The players are seen close to, in rooms and clothes of their own: the
 * pictures of the game itself at twice their size, through a round shutter. */
struct scene { int8_t room; int16_t x, y; uint8_t ticks; const char *over, *before, *name, *after; };
#if BOOK == 1
static const struct scene scenes[] = {      /* room -1: words alone; (x, y): what is in the middle */
    { -1, 0, 0, 72, 0, "", "INDIGO COMPUTERS", "present" },
    { -1, 0, 0, 56, 0, "a", "NINEFOLD", "picture" },
    { 0, 190, 84, 80, "Starring", "Mr. Anatole", "TESSEL", "who is never late" },
    { 0, 100, 88, 74, "and", "Miss Winifred", "BELL", "at the wheel" },
    { 4, 246, 82, 60, "with", "Inspector", "GRUBB", "of Scotland Yard" },
    { 2, 154, 74, 56, 0, "Constable", "WIMPLE", "in the cold" },
    { 3, 232, 78, 56, 0, "", "STOKES", "the butler" },
    { 5, 146, 76, 56, 0, "Lady", "CORDELIA", "late of the stage" },
    { 5, 226, 84, 56, 0, "Captain", "CARROW", "a friend of the family" },
    { 7, 92, 78, 56, 0, "Dr. Crispin", "MOULE", "a medical man" },
    { 6, 252, 82, 56, 0, "Mrs.", "PETTIGREW", "below stairs" },
    { 7, 206, 52, 60, 0, "Miss", "IVY", "and a song" },
    { 17, 172, 70, 56, 0, "Mr. Julian", "SABLE", "a man of law" },
    { 15, 236, 70, 56, 0, "Miss Hester", "CRUMB", "among the bottles" },
    { 5, 272, 58, 60, "and introducing", "The", "COMMODORE", "a parrot" },
    { 4, 164, 88, 64, "with", "Sir", "HECTOR", "Marchbanks, deceased" },
    { 7, 42, 84, 88, "and", "Mrs.", "LAWES", "as Herself" },
    { -2, 0, 0, 110, 0, 0, "Clocks by Finch of Clerkenwell|Music by Gus Lamont and his Thursday Men|Refreshments by Mrs. Lawes|Fog by arrangement with London||Passed by the Board of Timetables|(c) Indigo Computers MMXXVI", 0 },
    { -3, 0, 0, 120, 0, 0, 0, 0 },          /* the title: the clock strikes, and the colour comes */
};
#else
#include "apps/sleeper/reel.h"
#endif
enum { SCENES = sizeof scenes / sizeof *scenes, REEL_X = 84, REEL_Y = 100, REEL_R = 62, SHUT_X = BOOK == 1 ? 249 : 286, SHUT_Y = BOOK == 1 ? 54 : 20 };
static const uint8_t *deco_letter(int c)
{
    static const char order[] = "ABCDEFGHIKLMNOPRSTUVWY";
    for (int i = 0; order[i]; i++)
        if (order[i] == c) {
            const uint8_t *p = art_part(n_pics + n_props + n_figs + 2);
            return p + r32(p + 770 + i * 4);
        }
    return 0;
}
static int deco(int x, int y, const char *s, bool draw)     /* returns how wide it is */
{
    int x0 = x, close = length(s) == 9 || length(s) == 10;      /* the longest names are set closer */
    for (; *s; s++) {
        const uint8_t *g = deco_letter((uint8_t)*s), *p = art_part(n_pics + n_props + n_figs + 2);
        if (!g) {
            x += 8;
            continue;
        }
        int w = s16(g + 4), h = s16(g + 6);
        for (int i = 0; draw && i < w * h; i++) {
            const uint8_t *c = p + g[8 + i] * 3;
            if (g[8 + i])
                dot(x - 1 + i % w, y - 1 + i / w, (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]));
        }
        x += w - 1 - close;
    }
    return x - x0 - 2 + close;
}
static void middle_text(int x, int y, const char *s, uint32_t c, int k)
{
    if (s)
        text(x - text_w(s, 99) * k / 2, y, s, 99, c, k);
}
static void set_scene(int i)
{
    P.scene = i, P.credits = 0;
    if (scenes[i].room >= 0) {
        load_room(scenes[i].room);
        gm.x = R.sx, gm.y = i == 2 ? R.sy : -1, gm.dir = FACE_LEFT;    /* the hero is in his own scene only */
    } else if (scenes[i].room == -3) {
        play_sound(BOOK == 1 ? 9 : 6);
    }
}
static void play_titles(void)
{
    uint8_t *p = (uint8_t *)&gm;            /* everybody where they are when it begins */
    for (uint32_t i = 0; i < sizeof gm; i++)
        p[i] = 0;
    to_title();
    P.mode = M_TITLES, P.reach = 0;
    set_scene(0);
}
static void titles_tick(void)
{
    if (++P.credits < scenes[P.scene].ticks)
        return;
    if (P.scene + 1 < SCENES)
        set_scene(P.scene + 1);
    else
        P.mode = M_TITLE;                   /* the picture and the tune go on */
}
static void old_film(int k)                 /* k of 256: how much of it is left */
{
    int shake = 256 - (int)((uint32_t)(P.t / 2) * 2654435761u >> 28);
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            uint32_t c = scr[y][x];
            int v = ((int)(c >> 16) * 5 + (int)(c >> 8 & 255) * 9 + (int)(c & 255) * 2) / 16 * shake / 256;
            scr[y][x] = mix(c, (uint32_t)(v << 16 | v * 244 / 256 << 8 | v * 222 / 256), k);
        }
    if (k < 200)
        return;
    uint32_t r = (uint32_t)(P.t / 2) * 2654435761u;
    for (int i = 0; i < 3; i++, r = r * 1103515245u + 12345u) {     /* dust */
        int x = (int)(r >> 8) % SW, y = (int)(r >> 20) % SH;
        dot(iabs(x), y, 0xd8d0c0), dot(iabs(x) + 1, y + (int)(r >> 30 & 1), 0xd8d0c0);
    }
    if (P.t / 9 % 7 == 3)                   /* and a scratch */
        for (int y = 0; y < SH; y++)
            if ((y * 7 + P.t) % 11)
                dot(40 + P.t / 63 * 97 % 240, y, mix(scr[y][40 + P.t / 63 * 97 % 240], 0xffffff, 70));
}
static void draw_titles(void)
{
    static uint32_t near[REEL_R + 2][REEL_R + 2];
    const struct scene *s = &scenes[P.scene];
    int t = P.credits, left = s->ticks - t, k = lim(lim(t * 26, 0, 256), 0, left * 32);
    if (s->room == -3) {                    /* the shutter opens on the tower */
        draw_title();
        int c = lim((t - 50) * 5, 0, 256), r = t * t / 2 + t * 4;
        for (int y = 0; y < SH; y++)
            for (int x = 0; x < SW; x++)
                scr[y][x] = y >= RH ? mix(0x100a14, scr[y][x], c) : (x - SHUT_X) * (x - SHUT_X) + (y - SHUT_Y) * (y - SHUT_Y) > r * r ? 0x100a14 : scr[y][x];
        old_film(256 - c);
        return;
    }
    bool side = P.scene & 1;                /* they take turns to be on the left */
    int cx = side ? SW - REEL_X : REEL_X, tx = side ? 90 : SW - 90;
    if (s->room >= 0) {                     /* close to: the camera moves a very little */
        draw_room();
        int x0 = lim(s->x - REEL_R / 2 - 3 + t / 14, 0, SW - REEL_R - 2), y0 = lim(s->y - REEL_R / 2, 0, RH - REEL_R - 2);
        for (int y = 0; y < REEL_R + 2; y++)
            for (int x = 0; x < REEL_R + 2; x++)
                near[y][x] = scr[y0 + y][x0 + x];
    }
    film_frame();
    if (s->room == -2) {
        int at[12], len[12], n = wrap(s->name, 270, at, len, 12);
        for (int i = 0; i < n; i++)
            text(SW / 2 - text_w(s->name + at[i], len[i]) / 2, 44 + i * 16, s->name + at[i], len[i], i < 4 ? 0xf0e4c8 : 0xc8a058, 1);
    } else {
        int x = s->room < 0 ? SW / 2 : tx;
        middle_text(x, 42, s->over, 0xc8a058, 1);
        middle_text(x, 66, s->before, 0xf0e4c8, 1);
        deco(x - deco(0, 0, s->name, false) / 2, 84, s->name, true);
        for (int i = 0; i < 3; i++)         /* steps, as below the title */
            box(x - 40 + i * 12, 114 + i * 4, 80 - i * 24, 2, i == 0 ? 0xf4cc70 : i == 1 ? 0xd89838 : 0xa86424);
        middle_text(x, 130, s->after, 0xf0e4c8, 1);
        if (P.scene == 0)
            middle_text(x, 166, "A click or a key goes straight to the game", 0x8c6c3c, 1);
    }
    for (int y = 16; y < SH - 16; y++)      /* the words come and go */
        for (int e = y > 34 && y < SH - 34 ? 16 : 34, x = e; x < SW - e; x++)
            scr[y][x] = mix(0x100a14, scr[y][x], k);
    if (s->room >= 0) {
        int r = lim(lim(t * 7, 0, REEL_R), 0, left * 9);
        for (int y = -REEL_R - 6; y <= REEL_R + 6; y++)
            for (int x = -REEL_R - 6; x <= REEL_R + 6; x++) {
                int d = x * x + y * y, e = REEL_R;
                if (d < r * r)
                    dot(cx + x, REEL_Y + y, near[(y + e) / 2][(x + e) / 2]);
                else if (d < (e + 1) * (e + 1))
                    dot(cx + x, REEL_Y + y, 0x08050c);
                else if (d < (e + 3) * (e + 3))
                    dot(cx + x, REEL_Y + y, 0xd8a850);
                else if (d >= (e + 5) * (e + 5) && d < (e + 6) * (e + 6))
                    dot(cx + x, REEL_Y + y, 0x8c6c3c);
            }
    }
    old_film(256);
}
#if BOOK == 1
#include "apps/tessel/parlour.h"
#include "apps/tessel/extras.h"
static bool cat_here(int *y) { *y = Cat.y; return Cat.here; }
static void take_card(void)
{
    int c = card_here();
    AL.cards |= 1u << c, X.toast = cards[c].name, X.toast_t = 110;
    album_seal();
    play_sound(7);
}
#else
#include "apps/sleeper/rest.h"
#endif
static void draw_all(void)
{
#if BOOK == 1
    if (P.mode == M_PARLOUR || P.mode == M_ALBUM || P.mode == M_SHORT) {
        P.mode == M_PARLOUR ? draw_parlour() : P.mode == M_ALBUM ? draw_album() : draw_short();
        return;
    }
#endif
    if (P.mode == M_LOG) {
        draw_log();
        return;
    }
    if (P.mode == M_TITLES) {
        draw_titles();
        return;
    }
    if (P.mode == M_TITLE) {
        draw_title();
        return;
    }
    if (P.mode == M_CREDITS) {
        draw_credits();
        return;
    }
    if (P.mode == M_BOOK) {
        draw_book();
        return;
    }
    if (P.mode == M_BOARD) {
        draw_board();
        return;
    }
    if (P.wait == W_CARD) {
        draw_card();
        return;
    }
    draw_room();
    if (P.show_all && P.wait == W_IDLE)
        for (int i = 0; i < R.nhot; i++) {
            const struct hot *h = &R.hot[i];
            if (holds(h->cond)) {
                int x = h->x + h->w / 2, y = h->y + h->h / 2;
                uint32_t c = P.t & 8 ? 0xffffff : 0xffd860;
                for (int k = -2; k <= 2; k++)
                    dot(x + k, y, c), dot(x, y + k, c);
            }
        }
    if (P.wait == W_OUT || P.wait == W_IN) {    /* closing and opening like an eye */
        int k = P.wait == W_OUT ? P.timer : 6 - P.timer, r = k * k * 6, cx = nohero() ? 160 : gm.x, cy = nohero() ? 72 : gm.y - 30;
        for (int y = 0; y < RH; y++)
            for (int x = 0; x < SW; x++)
                if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r)
                    scr[y][x] = 0x0c0814;
    }
    draw_panel();
    if (P.wait == W_SAY)
        draw_speech();
    if (P.wait == W_ASK)
        draw_ask();
}

static void play_draw(void)
{
    draw_all();
    draw_toast();
}

/* ---- being told things ---- */
static void play_skip(void)             /* the rest of what is being said */
{
    if (P.mode == M_CREDITS)
        to_title();
    else if (P.mode == M_ROOM && P.wait == W_SAY)
        next_page();
    else if (P.mode == M_ROOM && (P.wait == W_CARD || P.wait == W_WAIT))
        P.timer = 1;
}
static void face(int x, int y)
{
    int dx = x - gm.x;
    if (iabs(dx) < 14)
        gm.dir = y < gm.y - 10 ? FACE_UP : FACE_DOWN;
    else
        gm.dir = dx < 0 ? FACE_LEFT : FACE_RIGHT;
}
static void act(int v, const struct target *t)
{
    if (v == V_LOOK) {
        P.walking = 0;
        if (!nohero())
            face(P.mx, P.my);
        perform(V_LOOK, t->obj, 0);
    } else {
        walk_to(t->ax, t->ay, v, t->obj, NONE16, t->dir);
    }
}
static void play_click(int x, int y, bool right, bool twice)
{
    P.mx = x, P.my = y;
    if (P.mode == M_TITLES) {
        to_title();
        return;
    }
    if (P.mode == M_TITLE) {
        int k = title_at(x, y);
#if BOOK == 1
        if (k == 3)
            play_sound(0), parlour_open();
        else if (k > 3)
            play_sound(0), k == 4 ? short_open() : album_open();
        else
#endif
        if (k >= 0 && !(k == 1 && !P.can_resume))
            play_sound(0), P.want = WANT_NEW + k;
        return;
    }
#if BOOK == 1
    if (P.mode == M_PARLOUR || P.mode == M_ALBUM || P.mode == M_SHORT) {
        P.mode == M_PARLOUR ? parlour_click(x, y) : P.mode == M_ALBUM ? album_click(x, y) : short_click(x, y);
        return;
    }
#endif
    if (P.mode == M_LOG) {
        log_click(x, y);
        return;
    }
    if (P.mode == M_BOOK) {
        if (y < 20 && x >= 130 && x < 190)
            P.mode = M_ROOM;
        else if (x >= 160 && P.page < P.pages - 1)
            P.page++;
        else if (x < 160 && P.page)
            P.page--;
        else
            P.mode = M_ROOM;
        play_sound(0);
        return;
    }
    if (P.mode == M_BOARD) {
        board_click(x, y);
        return;
    }
    if (P.mode != M_ROOM || P.wait == W_SAY || P.wait == W_CARD || P.wait == W_WAIT) {
        play_skip();
        return;
    }
    if (P.wait == W_ASK) {
        choose(ask_at(x, y));
        return;
    }
    if (P.wait != W_IDLE)
        return;
    if (twice && P.walking) {           /* a hurry */
        gm.x = P.tx, gm.y = P.ty;
        return;
    }
    if (y >= RH) {
        int v = verb_at(x, y), s = slot_at(x, y);
        if (on_book(x, y)) {
            P.mode = M_BOOK, P.page = 0, P.verb = P.held = -1, P.walking = 0, P.pend_verb = -1;
            P.pages = book(false);
            play_sound(0);
        } else if (on_board(x, y)) {
            board_open();
            play_sound(0);
        } else if (on_more(x, y)) {
            P.scroll = P.scroll + 16 < gm.nitems ? P.scroll + 8 : 0;
        } else if (v >= 0) {
            P.verb = P.verb == v ? -1 : v;
            P.held = -1;
            play_sound(0);
        } else if (s >= 0) {
            int it = gm.items[s];
            P.walking = 0, P.pend_verb = -1;
            if (right || (P.held < 0 && P.verb == V_LOOK)) {
                perform(V_LOOK, it, 0);
            } else if (P.held == it) {
                int pc = find(V_USE, it, NONE16);
                if (pc < 0)
                    pc = find(V_OPEN, it, NONE16);
                if (pc < 0)
                    pc = find(V_LOOK, it, NONE16);
                run(pc);
            } else if (P.held >= 0) {
                perform(V_WITH, P.held, it);
            } else if (P.verb == V_OPEN || P.verb == V_TAKE || P.verb == V_TALK) {
                perform(P.verb, it, 0);
            } else {
                P.held = it;
                return;
            }
            P.verb = P.held = -1;
        } else {
            P.verb = P.held = -1;
        }
        return;
    }
    if (P.held < 0 && on_card(x, y)) {
        take_card();
        return;
    }
    if (P.held < 0 && on_cat(x, y)) {
        P.verb = -1;
        face(x, y);
        stroke_cat();
        return;
    }
    struct target t = target_at(x, y);
    P.pend_verb = -1;
    if (t.obj < 0) {
        P.verb = P.held = -1;
        if (!nohero())
            walk_to(x, y, -1, 0, 0, -1);
        return;
    }
    if (right) {
        act(V_LOOK, &t);
    } else if (P.held >= 0) {
        walk_to(t.ax, t.ay, is_person(t.obj) ? V_SHOW : V_WITH, P.held, t.obj, t.dir);
    } else if (P.verb == V_SHOW) {
        return;                         /* show what? */
    } else {
        act(P.verb >= 0 ? P.verb : t.verb, &t);
    }
    P.verb = P.held = -1;
}
static void play_key(int c)
{
#if BOOK == 1
    if (P.mode == M_PARLOUR) {
        parlour_key(c);
        return;
    }
#endif
    if (P.mode >= M_ALBUM) {
        extras_key(c);
        return;
    }
    if (P.mode == M_TITLES)
        to_title();
    if (P.mode == M_TITLE)
        return;
    if (P.mode == M_BOOK) {
        if (c == 28 || c == 30)
            P.page -= P.page > 0;
        else if (c == 29 || c == 31)
            P.page += P.page < P.pages - 1;
        else
            P.mode = M_ROOM;
        return;
    }
    if (P.mode == M_BOARD) {
        if (P.wait == W_SAY)
            next_page();
        else if (P.pick >= 0)
            P.pick = -1;
        else
            P.mode = M_ROOM;
        return;
    }
    if (P.wait == W_ASK) {
        choose(c - '1');
        return;
    }
    if (P.wait != W_IDLE) {
        play_skip();
        return;
    }
    static const char keys[] = "ltgous";
    c |= c >= 'A' && c <= 'Z' ? 32 : 0;
    for (int i = 0; i < 6; i++)
        if (c == keys[i])
            P.verb = P.verb == i ? -1 : i, P.held = -1;
    if (c == 'n') {
        P.mode = M_BOOK, P.page = 0, P.walking = 0, P.pend_verb = -1;
        P.pages = book(false);
    } else if (c == 'b') {
        board_open();
    } else if (c == 'r') {
        log_open();
    } else if (c == 27) {
        P.verb = P.held = -1;
    } else if (c == 9) {
        P.show_all = !P.show_all;
    }
}
