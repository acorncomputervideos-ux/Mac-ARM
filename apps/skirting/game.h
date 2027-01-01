#pragma once
/*
 * Skirting Board Grand Prix from the title to the cup: the screens, the
 * two halves of the road, and what is kept (1.5; original). race.h is what
 * happens in a race. The caller gives play_sound, play_music, engine, keep
 * and track_load.
 */
#include "apps/skirting/art.gen.h"
#include "apps/common/small.h"
#include "apps/skirting/race.h"

enum { S_TITLE, S_WHO, S_WHERE, S_CARD, S_RACE, S_RESULT, S_CUP };
enum { M_CUP, M_ONE, M_CLOCK, M_TWO, MODES };
enum { SO_BUMP = 200, SO_SPIN, SO_FALL, SO_BOOST, SO_HOP, SO_LAND, SO_PARCEL, SO_LAP, SO_DONE, SO_SPLAT, SO_THUMP, SO_BEEP, SO_GO, SO_PICK, SO_MARBLES, SO_BAND, SO_BACK };
enum { MU_NONE, MU_TITLE, MU_KITCHEN, MU_DESK, MU_BEDROOM, MU_GARDEN, MU_CUP };
static void play_sound(int id);
static void play_music(int id);
static void engine(int player, int hz, int loud);       /* loud 0: it is off */
static void keep(void);
static bool track_load(int i);                          /* into G2.t */

#define SK_MAGIC 0x536b4731u
static struct {
    uint32_t magic;
    uint8_t no_music, no_sound, who[2], skill, at, cup[3], pad[3];      /* cup: 1 is gold */
    int32_t lap[TRACKS], race[TRACKS];
    uint8_t lap_by[TRACKS], race_by[TRACKS];
} prefs;

enum { BITS = 90, GHOST = 1500 };
struct bit { int x, y, vx, vy, left, kind; };           /* dust, stars and drops */
struct eye { int x, y; };                               /* a camera, in 256ths */
struct trace { int16_t x, y; uint8_t a, up; };
static int together = -1;                               /* with the house next door: which side is mine (apps/common/sidebyside.h) */
static struct {
    int screen, age, mode, pick, where, was, was2, players, over, choose[2], shown_lap[2], say_age[2];
    bool paused, ready[2], record_lap, record_race, demo;
    const char *say[2];
    struct track t;
    int loaded;                                         /* which track that is, and 1 */
    uint32_t pal[256], pal2[256];
    struct race r;
    struct eye eye[2];
    struct bit bit[BITS];
    struct trace ghost[GHOST], now[GHOST];              /* against the clock: the best lap, driven again */
    int ghost_n, now_n, ghost_track;
    int points[CARS], who[CARS], got[CARS], round;
    uint32_t seed;
} G2;
static uint8_t marks[1400 * 1010];                      /* tyre marks, on top of the track */

static const char *const driver[DRIVERS] = { "Penny Farthing", "Al Fresco", "Miles Behind", "Rhoda Carr", "Terry Dactyl", "Barb Dwyer", "Cliff Hanger", "Edwin" };
static const char *const drives[DRIVERS] = { "Very quick, and tells everybody.", "Never melts under pressure.", "Two more will be along in a minute.", "Flames make it faster. Ask anyone.", "Extinct? Not on this bend.",
                                             "Slow to anger. Quick off the line.", "Always gets there in the end.", "One skate, no plan." };
static const uint32_t paint_of[DRIVERS] = { 0xf04850, 0xf8a8cc, 0xf86860, 0xf8c830, 0x68c860, 0x60a0f0, 0x70d0d8, 0xb880f0 };
static const char *const speed_of[3] = { "Dawdle", "Brisk", "Flat Out" };
static const char *const place_of[4] = { "Kitchen table", "Writing desk", "Bedroom floor", "Garden path" };
static const char *const nth[CARS] = { "1st", "2nd", "3rd", "4th", "5th", "6th" };
static const int points_of[CARS] = { 10, 7, 5, 3, 2, 1 };
enum { YELLOW = 0xffe470, WHITE_ = 0xffffff, PALE = 0xc8d4f0, SEA = 0x90e0d0 };

/* ---- larger words, and small sums ---- */
static void big_words(int x, int y, const char *s, uint32_t c, int k)
{
    for (int pass = 0; pass < 2; pass++) {
        int at = x;
        for (const char *q = s; *q; q++) {
            if (*q < 32 || *q > 126)
                continue;
            struct pic p = pic_of(P_FONT + *q - 32);
            for (int r = 0; r < p.h; r++)
                for (int i = 0; i < p.w; i++)
                    if (p.px[r * p.w + i]) {
                        if (pass) box(at + i * k, y + r * k, k, k, r < p.h / 2 - 1 ? mixed(c, 0xffffff, 110) : c, 256);
                        else box(at + i * k - 1, y + r * k - 1, k + 2, k + 3, 0x181420, 256);
                    }
            at += p.w * k;
        }
    }
}
static void big_mid(int x, int y, const char *s, uint32_t c, int k) { big_words(x - words_wide(s) * k / 2, y, s, c, k); }
static char *clock_of(char *t, int v)                   /* frames, as 1:23.4 */
{
    int k = number(t, v / 3600), s = v / 60 % 60, d = v % 60 / 6;
    t[k++] = ':', t[k++] = (char)('0' + s / 10), t[k++] = (char)('0' + s % 10), t[k++] = '.', t[k++] = (char)('0' + d), t[k] = 0;
    return t;
}
static uint32_t chance(void) { G2.seed = G2.seed * 1664525u + 1013904223u; return G2.seed >> 16; }

/* ---- the track and all that is on it ---- */
static void track_ready(int i)
{
    if (G2.loaded != i + 1) {
        G2.loaded = track_load(i) ? i + 1 : 0;
        for (int c = 0; c < 256 && G2.loaded; c++) {
            G2.pal[c] = (uint32_t)G2.t.pal[3 * c] << 16 | (uint32_t)G2.t.pal[3 * c + 1] << 8 | G2.t.pal[3 * c + 2];
            G2.pal2[c] = mixed(G2.pal[c], 0x14101c, 90);
        }
    }
    for (int k = 0; k < G2.t.w * G2.t.h; k++)
        marks[k] = 0;
    for (int k = 0; k < BITS; k++)
        G2.bit[k].left = 0;
}
static void bit_add(int x, int y, int vx, int vy, int left, int kind)
{
    for (int i = 0; i < BITS; i++)
        if (!G2.bit[i].left) {
            G2.bit[i] = (struct bit){ x, y, vx, vy, left, kind };
            return;
        }
}
static void shade_of(int i, int x, int y)                 /* of picture i */
{
    struct pic p = pic_of(i);
    for (int r = 0; r < p.h; r++) {
        int sy = y + r;
        if (sy < clip_y0 || sy >= clip_y1)
            continue;
        for (int c = 0; c < p.w; c++)
            if (p.px[r * p.w + c] && x + c >= clip_x0 && x + c < clip_x1)
                scr[sy][x + c] = scr[sy][x + c] >> 1 & 0x7f7f7f;
    }
}
static void shrunk(int i, int x, int y, int k)          /* about its middle, k of 256 as large */
{
    struct pic p = pic_of(i);
    int w = p.w * k / 256, h = p.h * k / 256;
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            int v = p.px[r * p.h / h * p.w + c * p.w / w];
            if (v)
                dot(x - w / 2 + c, y - h / 2 + r, sm32(p.pal + 4 * v));
        }
}
static void sieve(int i, int x, int y)                  /* every other dot: it is only a memory */
{
    struct pic p = pic_of(i);
    for (int r = 0; r < p.h; r++)
        for (int c = 0; c < p.w; c++)
            if (p.px[r * p.w + c] && (x + c + y + r) & 1)
                dot(x + c, y + r, mixed(sm32(p.pal + 4 * p.px[r * p.w + c]), 0xffffff, 120));
}
static int car_pic(int who, int ang) { return P_CAR + who * 32 + (((ang + 1024) >> 11) & 31); }
static void road_draw(const struct eye *e, int x0, int w)       /* what this eye sees, in its part of the screen */
{
    const struct track *t = &G2.t;
    const struct race *r = &G2.r;
    int ox = (e->x >> 8) - w / 2, oy = (e->y >> 8) - SH / 2;
    ox = ox < 0 ? 0 : ox > t->w - w ? t->w - w : ox, oy = oy < 0 ? 0 : oy > t->h - SH ? t->h - SH : oy;
    clip(x0, 0, w, SH);
    for (int y = 0; y < SH; y++) {
        const uint8_t *p = t->px + (y + oy) * t->w + ox, *m = marks + (y + oy) * t->w + ox;
        uint32_t *to = scr[y] + x0;
        for (int x = 0; x < w; x++)
            to[x] = m[x] ? G2.pal2[p[x]] : G2.pal[p[x]];
    }
    ox -= x0;
    for (int i = 0; i < t->parcels && r->cars > 1; i++)
        if (!r->gone[i]) {
            int f = P_PARCEL + (G2.age / 8 + i) % 4;
            shade_of(f, t->parcel[i][0] - 7 - ox, t->parcel[i][1] - 7 - oy), blit(f, t->parcel[i][0] - 10 - ox, t->parcel[i][1] - 10 - oy, false, 0, 0);
        } else if (r->gone[i] < 30 && r->gone[i] & 2) {
            blit(P_PARCEL, t->parcel[i][0] - 10 - ox, t->parcel[i][1] - 10 - oy, false, 0, 0);
        }
    for (int i = 0; i < DROPS; i++) {
        const struct drop *d = &r->drop[i];
        int x = (d->x >> 8) - ox, y = (d->y >> 8) - oy;
        if (d->kind == T_MARBLES && (d->left > 90 || d->left & 4))
            shade_of(P_DROP, x - 3, y - 3), blit(P_DROP, x - 5, y - 5, false, 0, 0);
        else if (d->kind == T_BAND)
            shade_of(P_BAND + d->left / 2 % 8, x - 7, y - 5), blit(P_BAND + d->left / 2 % 8, x - 10, y - 10, false, 0, 0);
    }
    for (int i = 0; i < t->moves; i++) {                /* those on the ground */
        struct where v = mover_at(&t->move[i], r->time);
        const struct mover *m = &t->move[i];
        int x = v.x - ox, y = v.y - oy, a = toward((m->x1 - m->x0) * (v.dir ? -1 : 1), (m->y1 - m->y0) * (v.dir ? -1 : 1));
        int f = m->kind == SNAIL ? P_SNAIL + (((a + 2048) >> 12) & 15) : m->kind == MOUSE ? P_MOUSE + (((a + 2048) >> 12) & 15) : m->kind == TRAIN ? P_TRAIN : m->kind == MARBLE ? P_MARBLE + ((v.dir ? -v.x : v.x) / 6 % 6 + 6) % 6 : 0;
        if (m->kind == PAW || m->kind == TOAST) {
            if (v.there && v.z) {                       /* its shadow comes first */
                int k = 34 - v.z / 6;
                for (int q = -k; q <= k; q++)
                    for (int s = -k; s <= k; s++)
                        if (q * q + s * s < k * k && x + s >= clip_x0 && x + s < clip_x1 && y + q >= 0 && y + q < SH)
                            scr[y + q][x + s] = mixed(scr[y + q][x + s], 0x100c18, 120 - v.z / 2);
            }
            continue;
        }
        struct pic p = pic_of(f);
        if (m->kind == TRAIN)
            x -= 14;
        shade_of(f, x - p.w / 2 + 3, y - p.h / 2 + 4), blit(f, x - p.w / 2, y - p.h / 2, false, 0, 0);
    }
    if (G2.mode == M_CLOCK && G2.ghost_track == G2.loaded && r->time > 0) {
        int k = (r->time - r->car[0].lap_from) / 3;
        if (k < G2.ghost_n)
            sieve(car_pic(r->car[0].who, G2.ghost[k].a << 8), G2.ghost[k].x - 14 - ox, G2.ghost[k].y - 14 - G2.ghost[k].up - oy);
    }
    for (int pass = 0; pass < 2; pass++)                /* the cars: those in the air last */
        for (int i = 0; i < r->cars; i++) {
            const struct car *c = &r->car[i];
            int x = (c->x >> 8) - ox, y = (c->y >> 8) - oy, z = c->z >> 8, f = car_pic(c->who, c->ang);
            if ((z > 3) != pass || (c->blink & 4))
                continue;
            if (c->lost) {
                shrunk(f, x, y, c->lost > 25 ? c->lost * 4 + 16 : 0);
                continue;
            }
            shade_of(f, x - 14 + 2 + z / 2, y - 14 + 3 + z / 2), blit(f, x - 14, y - 14 - z, false, 0, 0);
            if (c->wet > 20)
                dot(x + (i * 7 + G2.age) % 9 - 4, y - z + G2.age % 7 - 3, 0xd8f0ff);
        }
    for (int i = 0; i < BITS; i++) {
        const struct bit *b = &G2.bit[i];
        int x = (b->x >> 8) - ox, y = (b->y >> 8) - oy;
        if (!b->left)
            continue;
        if (b->kind == 0) blit(P_PUFF + 3 - (b->left > 23 ? 23 : b->left) / 6, x - 8, y - 8, false, 0, 0);
        else if (b->kind == 1) blit(P_STAR + b->left / 4 % 4, x - 5, y - 5, false, 0, 0);
        else box(x, y, 2, 2, (uint32_t)b->kind, 256);
    }
    for (int i = 0; i < t->moves; i++) {                /* and what comes from above */
        struct where v = mover_at(&t->move[i], r->time);
        if (!v.there)
            continue;
        int x = v.x - ox, y = v.y - oy;
        if (t->move[i].kind == TOAST) {
            int k = 256 + v.z * 2;
            if (v.z < 95)
                shrunk(P_TOAST, x, y - v.z * 2, k);
        } else if (t->move[i].kind == PAW) {
            struct pic p = pic_of(P_PAW + v.dir);
            int back = v.z * 26 / 10;
            x = v.dir == 0 ? x - 206 - back : v.dir == 1 ? x - 34 + back : x - p.w / 2;
            y = v.dir == 2 ? y - 206 - back : v.dir == 3 ? y - 34 + back : y - p.h / 2;
            if (!v.z)
                shade_of(P_PAW + v.dir, x + 5, y + 6);
            blit(P_PAW + v.dir, x, y, false, 0, 0);
        }
    }
}
static void look_at(struct eye *e, const struct car *c, bool now)
{
    int x = c->x + c->vx * 22, y = c->y + c->vy * 16;
    e->x += now ? x - e->x : (x - e->x) / 14, e->y += now ? y - e->y : (y - e->y) / 14;
}
static void dust(void)                                  /* what the last moment left behind */
{
    struct race *r = &G2.r;
    for (int i = 0; i < BITS; i++) {
        struct bit *b = &G2.bit[i];
        if (b->left)
            b->left--, b->x += b->vx, b->y += b->vy;
    }
    for (int i = 0; i < r->cars; i++) {
        const struct car *c = &r->car[i];
        uint32_t e = r->ev[i];
        int cs = cosine(c->ang), sn = sine(c->ang);
        if (e & E_LAND)
            for (int k = 0; k < 5; k++)
                bit_add(c->x, c->y, (int)(chance() % 300) - 150, (int)(chance() % 300) - 150, 20, 0);
        if (e & (E_SPIN | E_BUMP | E_PARCEL))
            for (int k = 0; k < (e & E_BUMP ? 3 : 6); k++)
                bit_add(c->x, c->y, (int)(chance() % 500) - 250, (int)(chance() % 500) - 250, 22, 1);
        if (e & E_SPLAT)
            for (int k = 0; k < 9; k++)
                bit_add(c->x, c->y, (int)(chance() % 600) - 300, (int)(chance() % 600) - 300, 16, c->under == JAM ? (G2.t.place == GARDEN ? 0x5c4028 : G2.t.place == BEDROOM ? 0x58c870 : G2.t.place == DESK ? 0xe4e4ec : 0xb8244c) : G2.t.place == KITCHEN ? 0xf4f6fc : 0x68a0c4);
        if (c->z || c->lost)
            continue;
        if (c->boost && r->time % 2 == 0)
            bit_add(c->x - cs * 11, c->y - sn * 11, -cs / 2 + (int)(chance() % 80) - 40, -sn / 2 + (int)(chance() % 80) - 40, 12, chance() & 1 ? 0xffc838 : 0xf87828);
        if ((c->skid || c->wet) && r->time > 0)
            for (int k = -1; k < 2; k += 2)
                for (int q = 0; q < 3; q++) {
                    int x = (c->x - cs * (6 - q) - sn * 5 * k) >> 8, y = (c->y - sn * (6 - q) + cs * 5 * k) >> 8;
                    if (x > 0 && y > 0 && x < G2.t.w - 1 && y < G2.t.h - 1 && G2.t.surf[y * G2.t.w + x] != VOID && G2.t.surf[y * G2.t.w + x] != WALL)
                        marks[y * G2.t.w + x] = 1;
                }
        if ((c->skid || (c->under == ROUGH && (c->vx > 200 || c->vx < -200 || c->vy > 200 || c->vy < -200))) && chance() % 5 == 0)
            bit_add(c->x - cs * 9, c->y - sn * 9, 0, 0, 20, 0);
    }
}

/* ---- from one screen to the next ---- */
static void go(int s) { G2.screen = s, G2.age = 0, G2.paused = false; }
static void quiet(void) { engine(0, 0, 0), engine(1, 0, 0); }
static void demo_begin(void)
{
    int who[CARS];
    G2.where = (int)(chance() % TRACKS), G2.mode = M_ONE, G2.players = 1, G2.demo = true;
    track_ready(G2.where);
    for (int i = 0; i < CARS; i++)
        who[i] = (i * 3 + G2.where) % DRIVERS;
    race_begin(&G2.r, &G2.t, who, CARS, 0, 99, 1, chance());
    G2.r.time = -20;
    look_at(&G2.eye[0], &G2.r.car[3], true);
}
static void to_title(void)
{
    quiet();
    go(S_TITLE);
    G2.pick = 0;
    demo_begin();
    play_music(MU_TITLE);
}
static void two_houses(void)                            /* who is who, for two and no others */
{
    to_title();
    G2.mode = M_TWO, G2.players = 2, G2.ready[0] = G2.ready[1] = false;
    go(S_WHO);
}
static void to_card(int where)
{
    quiet();
    G2.where = where, G2.demo = false;
    go(S_CARD);
    play_music(MU_KITCHEN + where / 2);
}
static void begin(void)                                 /* the track is known, and who is on it */
{
    int cars = G2.mode == M_CLOCK ? 1 : CARS;
    track_ready(G2.where);
    if (G2.ghost_track != G2.loaded)
        G2.ghost_n = 0, G2.ghost_track = G2.loaded;
    G2.now_n = 0, G2.over = 0, G2.record_lap = G2.record_race = false;
    race_begin(&G2.r, &G2.t, G2.who, cars, G2.players, G2.mode == M_CLOCK ? 5 : LAPS, prefs.skill, chance());
    for (int p = 0; p < 2; p++) {
        G2.say[p] = 0, G2.say_age[p] = 0;
        look_at(&G2.eye[p], &G2.r.car[p < G2.players ? p : 0], true);
    }
    go(S_RACE);
}
static void line_up(void)                               /* the people, and whoever else turns up */
{
    int n = G2.players, k = (int)(chance() % DRIVERS);
    for (int p = 0; p < n; p++)
        G2.who[p] = prefs.who[p];
    for (; n < CARS; k++) {
        bool in = false;
        for (int j = 0; j < n; j++)
            in |= G2.who[j] == k % DRIVERS;
        if (!in)
            G2.who[n++] = k % DRIVERS;
    }
    for (int i = 0; i < CARS; i++)
        G2.points[i] = G2.got[i] = 0;
    G2.round = 0;
}
static void results(void)
{
    struct race *r = &G2.r;
    quiet();
    int best = 1 << 30, by = 0;
    for (int i = 0; i < r->cars; i++) {
        G2.got[i] = points_of[r->car[i].place], G2.points[i] += G2.got[i];
        if (i < r->humans && r->car[i].best && r->car[i].best < best)
            best = r->car[i].best, by = r->car[i].who;
        if (i < r->humans && r->car[i].done && G2.mode != M_CLOCK && (!prefs.race[G2.where] || r->car[i].done < prefs.race[G2.where]))
            prefs.race[G2.where] = r->car[i].done, prefs.race_by[G2.where] = (uint8_t)r->car[i].who, G2.record_race = true;
    }
    if (best < 1 << 30 && (!prefs.lap[G2.where] || best < prefs.lap[G2.where]))
        prefs.lap[G2.where] = best, prefs.lap_by[G2.where] = (uint8_t)by, G2.record_lap = true;
    prefs.at = (uint8_t)G2.where;
    keep();
    go(S_RESULT);
}
static int cup_place(int i)                             /* after so many points, who is where */
{
    int n = 0;
    for (int j = 0; j < CARS; j++)
        n += G2.points[j] > G2.points[i] || (G2.points[j] == G2.points[i] && j < i);
    return n;
}
static void onward(void)                                /* from the results */
{
    if (G2.mode == M_CUP && ++G2.round < TRACKS) {
        to_card(G2.round);
    } else if (G2.mode == M_CUP) {
        int p = cup_place(0) + 1;
        if (p < 4 && (!prefs.cup[prefs.skill] || p < prefs.cup[prefs.skill]))
            prefs.cup[prefs.skill] = (uint8_t)p;
        keep();
        go(S_CUP);
        play_music(MU_CUP);
    } else {
        go(S_WHERE);
        G2.pick = G2.where;
        play_music(MU_TITLE);
    }
}
static void game_escape(void)
{
    play_sound(SO_BACK);
    if (G2.screen == S_TITLE)
        return;
    if (together >= 0 && (G2.screen != S_RACE || G2.paused)) {     /* there is no title with two houses */
        two_houses();
        return;
    }
    if (G2.screen == S_RACE && !G2.paused) {
        G2.paused = true, quiet();
        return;
    }
    if (G2.screen == S_WHERE) {
        go(S_WHO), G2.ready[0] = G2.ready[1] = false;
        return;
    }
    if (G2.screen == S_RACE && G2.mode == M_CLOCK && G2.r.car[0].best) {        /* that's enough: but the times count */
        results();
        return;
    }
    to_title();
}

/* ---- a sixtieth of a second. in: what is held, by the left player and the right ---- */
static void say(int p, const char *s) { G2.say[p] = s, G2.say_age[p] = 0; }
static void race_tick(const int *in)
{
    struct race *r = &G2.r;
    static const int noise_of[16] = { SO_BUMP, SO_SPIN, SO_FALL, SO_BOOST, SO_HOP, SO_LAND, SO_PARCEL, 0, SO_LAP, SO_LAP, SO_DONE, SO_SPLAT, SO_THUMP, SO_BEEP, SO_GO, 0 };
    int had[2] = { r->car[0].thing, r->car[1].thing };
    race_step(r, in);
    dust();
    for (int i = 0; i < r->cars; i++)
        for (int k = 0; k < 16; k++) {
            if (!(r->ev[i] >> k & 1) || !noise_of[k] || (i >= G2.players && !(1u << k & (E_THUMP | E_BEEP | E_GO))))
                continue;
            if (1u << k == E_THUMP) {                   /* only if somebody is near enough to hear it */
                bool near = false;
                for (int m = 0; m < r->t->moves; m++)
                    for (int p = 0; p < G2.players; p++) {
                        int dx = r->t->move[m].x1 - (r->car[p].x >> 8), dy = r->t->move[m].y1 - (r->car[p].y >> 8);
                        near |= (r->t->move[m].kind == PAW || r->t->move[m].kind == TOAST) && dx * dx + dy * dy < 260 * 260;
                    }
                if (!near)
                    continue;
            }
            play_sound(noise_of[k]);
        }
    for (int p = 0; p < G2.players; p++) {
        struct car *c = &r->car[p];
        if (r->ev[p] & E_USE && (had[p] == T_MARBLES || had[p] == T_BAND))
            play_sound(had[p] == T_MARBLES ? SO_MARBLES : SO_BAND);
        if (r->ev[p] & E_DONE) say(p, G2.mode == M_CLOCK ? "Time!" : c->place == 0 ? "You win!" : nth[c->place]);
        else if (r->ev[p] & E_BEST) say(p, "Best lap!");
        else if (r->ev[p] & E_LAP && c->lap == r->laps - 1) say(p, "Last lap!");
        else if (r->ev[p] & E_GO) say(p, "Go!");
        else if (r->ev[p] & E_FALL) say(p, G2.t.place == GARDEN ? "Splosh!" : "Aaaaaa...");
        if (r->ev[0] & E_GO) say(p, "Go!");
        G2.say_age[p]++;
        look_at(&G2.eye[p], c, false);
        int v = root((uint32_t)(c->vx * c->vx + c->vy * c->vy)), gear = v / 230;
        if (together < 0 || p == together)
            engine(together < 0 ? p : 0, c->lost || c->done ? 0 : 60 + v / 11 + (v - gear * 230) / 5 + (c->z ? 40 : 0) + c->who % 3 * 6, c->lost ? 0 : G2.players > 1 ? 34 : 44);
    }
    if (G2.mode == M_CLOCK && r->time > 0) {            /* remember the lap, in case it is a good one */
        const struct car *c = &r->car[0];
        if (r->ev[0] & E_LAP) {
            if (c->best && r->time - c->lap_from == 0 && (!G2.ghost_n || r->ev[0] & E_BEST || c->lap == 1)) {
                bool better = !G2.ghost_n || G2.now_n < G2.ghost_n;
                for (int k = 0; k < G2.now_n && better; k++)
                    G2.ghost[k] = G2.now[k];
                G2.ghost_n = better ? G2.now_n : G2.ghost_n;
            }
            G2.now_n = 0;
        }
        if ((r->time - c->lap_from) % 3 == 0 && G2.now_n < GHOST)
            G2.now[G2.now_n++] = (struct trace){ (int16_t)(c->x >> 8), (int16_t)(c->y >> 8), (uint8_t)(c->ang >> 8), (uint8_t)(c->z >> 8) };
    }
    bool all = true, any = false;
    for (int p = 0; p < G2.players; p++)
        all &= r->car[p].done != 0;
    for (int i = 0; i < r->cars; i++)
        any |= r->car[i].done != 0;
    if (all) G2.over += 6;
    else if (any) G2.over++;
    if (G2.over > 60 * 45)                              /* it is getting late */
        results();
}
static void game_step(int left, int right)
{
    int in[2] = { G2.players > 1 ? left : left | right, right }, both = left | right;
    int hit = both & ~G2.was, hits[2] = { left & ~G2.was, right & ~G2.was2 };
    bool yes = hit & (IN_USE | 32);
    /* `was` keeps the two together for one player's screens, apart for two */
    if (G2.players > 1 && G2.screen == S_WHO)
        hits[0] = left & ~(G2.was >> 8), hits[1] = right & ~G2.was2;
    G2.was = both | left << 8, G2.was2 = right;
    if (G2.paused) {
        if (hit & (IN_USE | 32))
            G2.paused = false;
        return;
    }
    G2.age++;
    switch (G2.screen) {
    case S_TITLE: {
        static const int none[2];
        race_step(&G2.r, none), dust();
        int first = 0;
        for (int i = 0; i < CARS; i++)
            first = G2.r.car[i].place == 2 ? i : first;
        look_at(&G2.eye[0], &G2.r.car[first], false);
        if (hit & IN_GO) G2.pick = (G2.pick + MODES - 1) % MODES, play_sound(SO_PICK);
        if (hit & IN_BACK) G2.pick = (G2.pick + 1) % MODES, play_sound(SO_PICK);
        if (yes && G2.age > 10) {
            play_sound(SO_GO);
            G2.mode = G2.pick, G2.players = G2.mode == M_TWO ? 2 : 1;
            G2.ready[0] = G2.ready[1] = false;
            if (prefs.who[1] == prefs.who[0])
                prefs.who[1] = (uint8_t)((prefs.who[0] + 1) % DRIVERS);
            go(S_WHO);
        }
        break;
    }
    case S_WHO:
        if (G2.players < 2)
            hits[0] = hit;
        for (int p = 0; p < G2.players; p++) {
            int other = G2.players > 1 ? prefs.who[1 - p] : -1, step = hits[p] & IN_R ? 1 : hits[p] & IN_L ? DRIVERS - 1 : 0;
            if (!G2.ready[p] && step) {
                do prefs.who[p] = (uint8_t)((prefs.who[p] + step) % DRIVERS); while (prefs.who[p] == other);
                play_sound(SO_PICK);
            }
            if (hits[p] & IN_GO && prefs.skill < 2) prefs.skill++, play_sound(SO_PICK);
            if (hits[p] & IN_BACK && prefs.skill > 0) prefs.skill--, play_sound(SO_PICK);
            if (hits[p] & (IN_USE | 32) && G2.age > 10)
                G2.ready[p] = !G2.ready[p], play_sound(SO_LAP);
        }
        if (G2.ready[0] && (G2.players < 2 || G2.ready[1])) {
            line_up(), keep();
            if (G2.mode == M_CUP) {
                to_card(0);
            } else {
                go(S_WHERE);
                G2.pick = prefs.at < TRACKS ? prefs.at : 0;
            }
        }
        break;
    case S_WHERE:
        if (hit & IN_R) G2.pick = (G2.pick + 1) % TRACKS;
        if (hit & IN_L) G2.pick = (G2.pick + TRACKS - 1) % TRACKS;
        if (hit & (IN_GO | IN_BACK)) G2.pick = (G2.pick + 4) % TRACKS;
        if (hit & 15) play_sound(SO_PICK);
        if (yes && G2.age > 10) {
            play_sound(SO_GO);
            line_up(), to_card(G2.pick);
        }
        break;
    case S_CARD:
        if (G2.age > 100 || (yes && G2.age > 20))
            begin();
        break;
    case S_RACE:
        if (yes && G2.over && G2.r.car[0].done && (G2.players < 2 || G2.r.car[1].done))
            results();
        else
            race_tick(in);
        break;
    case S_RESULT:
        if (yes && G2.age > 40)
            onward();
        break;
    case S_CUP:
        if (yes && G2.age > 60)
            to_title();
        break;
    }
}

/* ---- the screens ---- */
static void backdrop(uint32_t a, uint32_t b)            /* chequers, going by */
{
    clip(0, 0, SW, SH);
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            scr[y][x] = mixed(((x + G2.age / 3) / 24 + (y + G2.age / 3) / 24) & 1 ? a : b, 0x100c20, y * 110 / SH + ((x ^ y) & 1) * 5);
}
static void panel(int x, int y, int w, int h, uint32_t edge)
{
    box(x + 3, y + 4, w, h, 0, 90), box(x, y, w, h, 0x141226, 226);
    box(x, y, w, 1, edge, 256), box(x, y + h - 1, w, 1, edge, 256), box(x, y, 1, h, edge, 256), box(x + w - 1, y, 1, h, edge, 256);
}
static void hud(int p, int x0, int w)
{
    const struct race *r = &G2.r;
    const struct car *c = &r->car[p];
    char t[24];
    clip(x0, 0, w, SH);
    if (r->cars > 1)
        big_words(x0 + 6, 3, nth[c->place], c->place == 0 ? YELLOW : 0xe8ecff, 2);
    int lap = c->lap < 0 ? 1 : c->lap + 1 > r->laps ? r->laps : c->lap + 1, k = 0;
    t[k++] = 'L', t[k++] = 'a', t[k++] = 'p', t[k++] = ' ';
    k += number(t + k, lap), t[k++] = '/', number(t + k, r->laps);
    write_at(x0 + w - 6 - words_wide(t), 4, t, WHITE_);
    clock_of(t, c->done ? c->done : r->time > 0 ? r->time : 0);
    write_at(x0 + w - 6 - words_wide(t), 18, t, PALE);
    if (G2.mode == M_CLOCK) {
        int best = prefs.lap[G2.where];
        write_at(x0 + 8, 4, "This lap", PALE), write_at(x0 + 64, 4, clock_of(t, r->time > 0 ? r->time - c->lap_from : 0), WHITE_);
        write_at(x0 + 8, 18, "Best", PALE), write_at(x0 + 64, 18, c->best || best ? clock_of(t, c->best && (!best || c->best < best) ? c->best : best) : "-", YELLOW);
    } else {
        box(x0 + 6, SH - 30, 24, 24, 0x141226, 190), box(x0 + 6, SH - 30, 24, 1, 0x8890b8, 256), box(x0 + 6, SH - 7, 24, 1, 0x8890b8, 256), box(x0 + 6, SH - 30, 1, 24, 0x8890b8, 256), box(x0 + 29, SH - 30, 1, 24, 0x8890b8, 256);
        if (c->thing)
            blit(P_THING + c->thing, x0 + 9, SH - 27, false, 0, 0);
    }
    if (G2.players == 1 || together >= 0) {             /* a little map */
        int mx = SW - 96, my = SH - 72;
        for (int i = 0; i < G2.t.n; i += 2)
            box(mx + G2.t.way[i].x / 16, my + G2.t.way[i].y / 16, 3, 3, 0x141226, 150);
        for (int i = 0; i < G2.t.n; i += 2)
            box(mx + G2.t.way[i].x / 16 + 1, my + G2.t.way[i].y / 16 + 1, 1, 1, 0xe8ecff, 200);
        for (int i = r->cars - 1; i >= 0; i--) {
            int x = mx + (r->car[i].x >> 12), y = my + (r->car[i].y >> 12);
            box(x - (i == p), y - (i == p), i != p ? 3 : 5, i != p ? 3 : 5, i != p ? paint_of[r->car[i].who] : G2.age & 8 ? 0xffffff : paint_of[r->car[i].who], 256);
        }
    }
    if (r->time < 0) {
        number(t, -r->time / 60 + 1);
        if (r->time >= -180)
            big_mid(x0 + w / 2, 78 - (-r->time % 60 > 52 ? (-r->time % 60 - 52) * 3 : 0), t, YELLOW, 4);
        else
            write_mid(x0 + w / 2, 90, "Ready?", WHITE_);
    } else if (G2.say[p] && (G2.say_age[p] < 100 || c->done)) {
        big_mid(x0 + w / 2, 62 - (G2.say_age[p] < 6 ? (6 - G2.say_age[p]) * 4 : 0), G2.say[p], c->done ? YELLOW : 0xf8f0ff, c->done && words_wide(G2.say[p]) < 40 ? 4 : 2);
    }
}
static void who_panel(int p, int x, int w)
{
    int who = prefs.who[p];
    char t[8];
    panel(x, 40, w, 134, G2.ready[p] ? YELLOW : paint_of[who]);
    glow(x + w / 2, 90, 44, paint_of[who], 120);
    int f = P_BIG + who * 24 + G2.age / 5 % 24;
    shade_of(f, x + w / 2 - 34 + 5, 90 - 34 + 7), blit(f, x + w / 2 - 34, 90 - 34, false, 0, 0);
    write_mid(x + w / 2, 128, driver[who], paint_of[who]);
    paragraph(x + 8, 143, w - 16, drives[who], PALE, true, true);
    if (G2.ready[p]) {
        write_mid(x + w / 2, 45, "Ready!", YELLOW);
    } else if (G2.age / 20 & 1) {
        write_at(x + 7, 84, "<", WHITE_), write_at(x + w - 14, 84, ">", WHITE_);
    }
    if (G2.players > 1)
        t[0] = 'P', t[1] = (char)('1' + p), t[2] = 0, write_at(x + 6, 45, t, WHITE_);
}
static void bars(int who, int x, int y)
{
    static const char *const what[4] = { "Speed", "Pull", "Grip", "Turn" };
    const uint8_t v[4] = { model[who].top, model[who].go, model[who].grip, model[who].turn };
    for (int i = 0; i < 4; i++) {
        write_at(x, y + 14 * i, what[i], PALE);
        for (int k = 0; k < 7; k++)
            box(x + 38 + 8 * k, y + 14 * i + 4, 6, 6, k < (v[i] - 91) / 2 ? paint_of[who] : 0x3c3860, 256);
    }
}
static void game_draw(void)
{
    char t[40];
    const struct race *r = &G2.r;
    switch (G2.screen) {
    case S_TITLE: {
        static const char *const item[MODES] = { "Grand Prix", "One Race", "Against the Clock", "Two Players" };
        static const char *const what[MODES] = { "Eight tracks, one cup, five rivals", "Any track you like", "Just you, and your own ghost", "One keyboard: elbows in" };
        road_draw(&G2.eye[0], 0, SW);
        clip(0, 0, SW, SH);
        box(0, 0, SW, SH, 0x141030, 70);
        blit(P_LOGO, 36, 16 + (G2.age < 24 ? -(24 - G2.age) * 5 : 0), false, 0, 0);
        panel(118, 120, 148, 78, 0x8890b8);
        for (int i = 0; i < MODES; i++) {
            if (i == G2.pick)
                box(121, 125 + 17 * i, 142, 16, 0xf87020, 200), blit(P_CAR + prefs.who[0] * 32, 104 + (G2.age / 6 & 1), 119 + 17 * i, false, 0, 0);
            write_mid(192, 126 + 17 * i, item[i], i == G2.pick ? WHITE_ : PALE);
        }
        write_mid(192, 203, what[G2.pick], YELLOW);
        blit(P_OWNER, 192 - pic_of(P_OWNER).w / 2, 223, false, 0, 0);
        for (int i = 0; i < 3; i++)
            if (prefs.cup[i] && prefs.cup[i] < 4)
                shrunk(P_CUP + prefs.cup[i] - 1, 300 + 26 * i, 176, 100), write_mid(300 + 26 * i, 192, i == 0 ? "D" : i == 1 ? "B" : "F", PALE);
        break;
    }
    case S_WHO:
        backdrop(0x4838a0, 0x382c84);
        big_mid(SW / 2, 6, G2.players > 1 ? "Who's who?" : "Who are you?", YELLOW, 2);
        if (G2.players > 1) {
            who_panel(0, 14, 170), who_panel(1, 200, 170);
        } else {
            who_panel(0, 24, 190);
            panel(228, 40, 132, 74, 0x8890b8), bars(prefs.who[0], 238, 48);
            panel(228, 122, 132, 52, 0x8890b8);
            write_at(238, 126, "Arrows or WASD,", PALE), write_at(238, 140, "Up to go. Space uses", PALE), write_at(238, 154, "what's in a parcel.", PALE);
        }
        write_mid(SW / 2 - 90, 184, "Up, Down:", PALE);
        for (int i = 0; i < 3; i++)
            write_mid(SW / 2 - 20 + 60 * i, 184, speed_of[i], i == prefs.skill ? YELLOW : 0x7878a8);
        write_mid(SW / 2, 214, together >= 0 ? "Left, Right, then Space when you're ready" : G2.players > 1 ? "WASD and Q, or arrows and Return. When you're ready..." : "Space when you're ready", G2.age / 30 & 1 ? WHITE_ : PALE);
        break;
    case S_WHERE:
        backdrop(0x2c7888, 0x246474);
        big_mid(SW / 2, 4, "Where to?", YELLOW, 2);
        for (int i = 0; i < TRACKS; i++) {
            int x = 12 + 92 * (i % 4), y = 40 + 70 * (i / 4);
            struct pic p = pic_of(P_SMALL + i);
            box(x + 2, y + 3, 84, 60, 0, 100);
            for (int r2 = 0; r2 < 60; r2++)
                for (int c = 0; c < 84; c++)
                    scr[y + r2][x + c] = mixed(sm32(p.pal + 4 * p.px[r2 * p.h / 60 * p.w + c * p.w / 84]), 0x100c20, i == G2.pick ? 0 : 110);
            if (i == G2.pick)
                box(x - 2, y - 2, 88, 2, YELLOW, 256), box(x - 2, y + 60, 88, 2, YELLOW, 256), box(x - 2, y - 2, 2, 64, YELLOW, 256), box(x + 84, y - 2, 2, 64, YELLOW, 256);
        }
        write_mid(SW / 2, 182, track_name[G2.pick], WHITE_), write_mid(SW / 2, 196, place_of[G2.pick / 2], PALE);
        if (prefs.lap[G2.pick]) {
            int w = words_wide("Best lap ");
            write_at(SW / 2 - 90, 212, "Best lap ", PALE), write_at(SW / 2 - 90 + w, 212, clock_of(t, prefs.lap[G2.pick]), YELLOW);
            write_at(SW / 2 - 50 + w, 212, driver[prefs.lap_by[G2.pick] % DRIVERS], paint_of[prefs.lap_by[G2.pick] % DRIVERS]);
        }
        break;
    case S_CARD: {
        struct pic p = pic_of(P_SMALL + G2.where);
        backdrop(0xb84868, 0x983854);
        int x = 116, y = 60 + (G2.age < 12 ? (12 - G2.age) * 10 : 0);
        box(x - 1, y - 1, 158, 114, 0, 120), box(x - 6, y - 6, 164, 120, 0xf8f4e8, 256);
        blit(P_SMALL + G2.where, x, y, false, 0, 0);
        (void)p;
        big_mid(SW / 2, 14, track_name[G2.where], YELLOW, 2);
        write_mid(SW / 2, 186, place_of[G2.where / 2], WHITE_);
        if (G2.mode == M_CUP) {
            int k = 0;
            for (const char *s = "Race "; *s; s++) t[k++] = *s;
            k += number(t + k, G2.round + 1);
            for (const char *s = " of 8"; *s; s++) t[k++] = *s;
            t[k] = 0;
            write_mid(SW / 2, 204, t, PALE);
        } else if (G2.mode == M_CLOCK) {
            write_mid(SW / 2, 204, "Five laps. Beat your own ghost.", PALE);
        }
        break;
    }
    case S_RACE:
        if (together >= 0) {                            /* a whole screen each */
            road_draw(&G2.eye[together], 0, SW), hud(together, 0, SW);
            clip(0, 0, SW, SH);
        } else if (G2.players > 1) {
            road_draw(&G2.eye[0], 0, 190), road_draw(&G2.eye[1], 194, 190);
            hud(0, 0, 190), hud(1, 194, 190);
            clip(0, 0, SW, SH);
            box(190, 0, 4, SH, 0x141226, 256), box(191, 0, 2, SH, 0x8890b8, 256);
        } else {
            road_draw(&G2.eye[0], 0, SW), hud(0, 0, SW);
            clip(0, 0, SW, SH);
        }
        if (G2.age < 14)
            for (int y = 0; y < SH; y += 24)            /* it opens like a chequered flag */
                for (int x = 0; x < SW; x += 24)
                    if (((x + y) / 24 & 1 ? 7 : 14) > G2.age)
                        box(x, y, 24, 24, (x + y) / 24 & 1 ? 0xf8f8f8 : 0x181420, 256);
        if (G2.paused) {
            box(0, 0, SW, SH, 0x100c20, 150);
            big_mid(SW / 2, 84, "Tea break", YELLOW, 2), write_mid(SW / 2, 122, "Space to go on, Esc to stop", PALE);
        }
        break;
    case S_RESULT:
        backdrop(0x3c6ca8, 0x305890);
        if (G2.mode == M_CLOCK) {
            big_mid(SW / 2, 30, track_name[G2.where], YELLOW, 2);
            panel(92, 76, 200, 70, 0x8890b8);
            write_at(108, 86, "Best lap today", PALE), write_at(230, 86, r->car[0].best ? clock_of(t, r->car[0].best) : "-", WHITE_);
            write_at(108, 104, "Best lap ever", PALE), write_at(230, 104, prefs.lap[G2.where] ? clock_of(t, prefs.lap[G2.where]) : "-", YELLOW);
            write_at(108, 122, "All five", PALE), write_at(230, 122, r->car[0].done ? clock_of(t, r->car[0].done) : "-", WHITE_);
        } else {
            big_mid(SW / 2, 4, r->car[0].place == 0 || (G2.players > 1 && r->car[1].place == 0) ? "Hooray!" : r->car[0].place == CARS - 1 ? "Oh dear." : "Not bad!", YELLOW, 2);
            panel(30, 36, 324, 150, 0x8890b8);
            write_at(222, 40, "Time", 0x8890b8), write_at(276, 40, "Got", 0x8890b8), write_at(312, 40, G2.mode == M_CUP ? "So far" : "", 0x8890b8);
            for (int i = 0; i < CARS; i++) {
                int y = 54 + 21 * r->car[i].place;
                if (G2.age < 10 + (CARS - r->car[i].place) * 7)
                    continue;
                if (i < G2.players)
                    box(33, y - 1, 318, 20, paint_of[r->car[i].who], 80);
                write_at(40, y + 3, nth[r->car[i].place], r->car[i].place == 0 ? YELLOW : WHITE_);
                blit(P_CAR + r->car[i].who * 32, 72, y - 5, false, 0, 0);
                write_at(108, y + 3, driver[r->car[i].who], paint_of[r->car[i].who]);
                write_at(222, y + 3, r->car[i].done ? clock_of(t, r->car[i].done) : "Still out", r->car[i].done ? WHITE_ : 0x8890b8);
                number(t, G2.got[i]), write_at(280, y + 3, t, WHITE_);
                if (G2.mode == M_CUP)
                    number(t, G2.points[i]), write_at(320, y + 3, t, YELLOW);
            }
        }
        if (G2.record_lap || G2.record_race)
            write_mid(SW / 2, 194, G2.record_race ? "A new best time for the race!" : "A new best lap!", G2.age / 10 & 1 ? YELLOW : WHITE_);
        write_mid(SW / 2, 216, "Space to go on", PALE);
        break;
    case S_CUP: {
        int me = cup_place(0);
        backdrop(0xa07820, 0x886418);
        big_mid(SW / 2, 6, me == 0 ? "The cup is yours!" : me < 3 ? "On the podium!" : "Next time, then.", YELLOW, 2);
        static const int px[3] = { 156, 74, 238 }, ph[3] = { 62, 44, 32 };
        for (int k = 2; k >= 0; k--) {
            int i = 0, x = px[k], h = ph[k];
            for (int j = 0; j < CARS; j++)
                i = cup_place(j) == k ? j : i;
            box(x, 196 - h, 74, h + 44, 0x6a4418, 256), box(x, 196 - h, 74, 4, 0xf0d090, 256), box(x + 2, 200 - h, 70, h + 40, 0x9a6a2c, 256);
            big_mid(x + 37, 204 - h, k == 0 ? "1" : k == 1 ? "2" : "3", 0xf8e8b0, 2);
            int hop = k == 0 && G2.age % 40 < 16 ? (G2.age % 40 < 8 ? G2.age % 40 : 16 - G2.age % 40) : 0, f = P_BIG + G2.who[i] * 24 + (k == 0 ? G2.age / 4 % 24 : 3);
            shade_of(f, x + 3 + 5, 196 - h - 60 + 7), blit(f, x + 3, 196 - h - 60 - hop, false, 0, 0);
            write_mid(x + 37, 224, driver[G2.who[i]], paint_of[G2.who[i]]);
        }
        blit(P_CUP + (me < 3 ? me : 2), 14, 60, false, me < 3 ? 0 : 0x201830, me < 3 ? 0 : 180);
        number(t, G2.points[0]);
        write_mid(44, 138, t, WHITE_), write_mid(44, 152, "points", WHITE_);
        for (int k = 0; k < 40; k++) {                  /* bits of paper */
            int x = (k * 97 + G2.age * (1 + k % 3) / 3) % SW, y = (k * 53 + G2.age * (2 + k % 2) / 2) % SH;
            box(x, y, 2 + (G2.age / 8 + k) % 2, 3 - (G2.age / 8 + k) % 2, paint_of[k % DRIVERS], me < 3 ? 256 : 0);
        }
        break;
    }
    }
}
