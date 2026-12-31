#pragma once
/*
 * VECTOR at the pictures (original): the film before the title, cut to its own
 * music; how each of the four arrives, and how it goes. Nothing here changes
 * the game: while it is on, the world waits.
 */
static void big_words(int x, int y, const char *s, uint32_t c);
static int big_wide(const char *s);
static void small_words(int x, int y, const char *s, uint32_t c);
static void title_eye(void);
static void feel(int strong, int weak, int ms);
static char *put_words(char *t, const char *s);
static char *put_number(char *t, int n);

static int32_t part_way(int32_t a, int32_t b, int e) { return a + (int32_t)((int64_t)(b - a) * e >> 8); }
static int eased(int t, int of) { int k = MAX(0, MIN(256, t * 256 / MAX(1, of))); return k * k * (768 - 2 * k) >> 16; }
static void bars(int h) { box(0, 0, SW, h, 0x000000, 256), box(0, SH - h, SW, h, 0x000000, 256); }
struct seat { int32_t x, y, z; int yaw, pitch; };
static struct seat seat_now(void) { return (struct seat){ cam.x, cam.y, cam.z, cam.yaw, cam.pitch }; }
static void sit(struct seat s) { cam.x = s.x, cam.y = s.y, cam.z = s.z, cam.yaw = s.yaw & 65535, cam.pitch = s.pitch; }
static void sit_between(struct seat a, struct seat b, int e)
{
    sit((struct seat){ part_way(a.x, b.x, e), part_way(a.y, b.y, e), part_way(a.z, b.z, e), a.yaw + (int)((int64_t)turn_to(a.yaw, b.yaw) * e >> 8), part_way(a.pitch, b.pitch, e) });
}

/* letters of any size, for things that ought to be said loudly. size: 256 as they are */
static void huge_word(int x, int y, const char *s, uint32_t c, int size, int much)
{
    for (; *s; s++) {
        if (*s < 32 || *s > 126) continue;
        struct pic p = pic_of(P_BIG + *s - 32);
        int w = p.w * size >> 8, h = p.h * size >> 8;
        for (int j = MAX(0, -y); j < h && y + j < SH; j++)
            for (int k = MAX(0, -x); k < w && x + k < SW; k++) {
                int u = k * 65536 / size, v = j * 65536 / size, a = u >> 8, b = v >> 8, f = u & 255, g = v & 255, q[4];
                for (int i = 0; i < 4; i++) {
                    int px = a + (i & 1), py = b + (i >> 1), m = px < p.w && py < p.h ? p.px[py * p.w + px] : 0;
                    q[i] = m ? (int)(sm32(p.pal + 4 * m) & 255) + 1 : 0;
                }
                int m = ((q[0] * (256 - f) + q[1] * f) * (256 - g) + (q[2] * (256 - f) + q[3] * f) * g) >> 16;
                m = MAX(0, MIN(256, (m - 64) * 2));                     /* the edge stays an edge */
                if (m) scr[y + j][x + k] = mixed(scr[y + j][x + k], c, m * much >> 8);
            }
        x += (p.w - 8) * size >> 8;
    }
}
static void huge_mid(int y, const char *s, uint32_t c, int size, int much)
{
    int x = (SW - (big_wide(s) * size >> 8)) / 2 - (4 * size >> 8);
    for (int k = 0; k < 4; k++) huge_word(x + (k & 1 ? 3 : -1), y + (k & 2 ? 3 : -1), s, 0x0a1022, size, much);
    huge_word(x, y, s, c, size, much);
}

/* ---- how they arrive ---- */
enum { ARRIVE = 40, HIT = 84, NAMED = 106, LEAVE = 216, ENTRANCE = 256 };
static struct { int t, stop, pend, over, was; bool seen; } scene;       /* t: into the entrance; stop: the blow lands, and everything holds its breath; over: since the last blow */
static struct world shown;                      /* the world as the film has it */
static bool on_show(void) { return scene.t || scene.over; }
static void boss_comes(struct world *w, int t)
{
    const struct foedef *d = &lvl.foe[lvl.boss];
    struct boss *b = &w->b;
    int k = MAX(0, MIN(256, (t - ARRIVE) * 256 / (HIT - ARRIVE))), after = MAX(0, t - HIT);
    int32_t fall = 65536 - k * k;               /* it does not drift down */
    V f = beyond(&lvl, 1);
    int way = fatan(f.x, f.z);
    b->x = d->x, b->y = d->y, b->z = d->z, b->state = 1, b->t = (int16_t)(60 + after), b->yaw = (int16_t)(way + 32768), sunk = 0;
    switch (d->kind) {
    case C_HARVESTER:
        b->y += (int32_t)((int64_t)fall * 30 * P >> 16);
        if (after < 16) b->y += (int32_t)((int64_t)fsin(after * 2048) * P * 2 / 3 >> 14);
        else if (after < 26) b->y += (int32_t)((int64_t)fsin((after - 16) * 3276) * P / 5 >> 14);
        break;
    case C_FOREMAN:
        sunk = (256 - eased(t - 26, 40)) * 20;
        b->y += t < HIT - 9 ? 9 * P - (int32_t)((int64_t)(256 - eased(t - 26, 34)) * 26 * P >> 8) : t < HIT ? (HIT - t) * P : 0;
        b->state = (int16_t)(t < HIT ? M_LIFT : M_SHAKE), b->t = (int16_t)after;
        break;
    case C_WARDEN: {                            /* out of the dark, over the edge, like a fish */
        int32_t far = 256 - k;
        b->x += (int32_t)((int64_t)f.x * 16 * 20 * far >> 8), b->z += (int32_t)((int64_t)f.z * 16 * 20 * far >> 8);
        b->y += P - 10 * P * far / 256 + (int32_t)((int64_t)44 * P * k * far >> 16);
        break;
    }
    default:
        b->y += 7 * P + (int32_t)((int64_t)fall * 16 * P >> 16);
        break;
    }
}
static void boss_seat(int t)                    /* from in front of it, and from below */
{
    const struct foedef *d = &lvl.foe[lvl.boss];
    V f = beyond(&lvl, 1), at = VV(d->x >> 4, d->y >> 4, d->z >> 4);
    static const int16_t dist[4] = { 2500, 4700, 2500, 2700 }, high[4] = { 330, 700, 330, 700 }, aim[4] = { 640, 1500, 560, 2150 };
    int i = d->kind - C_HARVESTER;
    look_from(at, fatan(f.x, f.z) + 5200 - t * 16, dist[i] - MIN(300, MAX(0, t - HIT) * 2), high[i], aim[i]);
}
static void boss_lands(void)                    /* the moment itself */
{
    const struct foedef *d = &lvl.foe[lvl.boss];
    V at = VV(d->x >> 4, d->y >> 4, d->z >> 4);
    cam.shake = 34;
    if (d->kind == C_NULL) at.y += U(7), burst(B_GLOW, at, 16, 60, 500, 0xff40a0, 40, 0, 0), bit_add(B_RING, at, VV(0, 0, 0), 300, 90, 0xff60b0, 36, 0, 0);
    else {
        bit_add(B_RING, VV(at.x, at.y + 20, at.z), VV(0, 0, 0), 300, 110, 0xffc080, 24, 0, 0);
        burst(B_PUFF, at, 26, 90, 260, 0xd0c4b0, 44, 0, 0), burst(B_CHUNK, at, 16, 90, 90, 0xffffff, 60, 5, d->kind == C_WARDEN ? X_SLAB : X_GIRDER);
    }
    play_sound(SND_BOOM), play_sound(SND_ROAR);
}
static void entrance_step(int press)
{
    scene.t++;
    if (scene.t == HIT) boss_lands(), feel(255, 200, 500), him.mood = MOOD_WIDE, him.moodt = 200, him.squash = 700;
    if (scene.t == NAMED) play_sound(SND_SLAM), feel(160, 80, 160), cam.shake = MAX(cam.shake, 12);
    if (cam.shake) cam.shake--;
    him.squash = him.squash * 7 / 8;
    if (press & (K_JUMP | K_OK | K_BACK) && scene.t > 20 && scene.t < LEAVE) scene.t = LEAVE;
    if (scene.t >= ENTRANCE) scene.t = 0, sunk = 0;
    bits_step();
}
static void entrance_name(int t)
{
    static const char *const n[4] = { "THE HARVESTER", "THE FOREMAN", "THE WARDEN", "THE NULL" };
    static const char *const line[4] = { "Forty tons, one eye, and no brakes", "Never missed a shift", "Nobody leaves without a light", "It never asked for anything" };
    int i = lvl.foe[lvl.boss].kind - C_HARVESTER, k = t - NAMED, out = MAX(0, t - LEAVE + 10);
    if (k < -7 || out > 16) return;
    int size = k < 0 ? 480 - k * 260 : 480 + (k < 8 ? (8 - k) * 6 : 0), y = SH - 96 - (size * 9 >> 8) + out * 14;
    huge_mid(y, n[i], k >= 0 && k < 3 ? 0xffffff : 0xffcc18, size, k < 0 ? 256 + k * 24 : 256);
    if (k > 16) small_words((SW - words_wide(line[i])) / 2, SH - 40 + out * 14, line[i], 0xfafaf4);
    if (k >= 0 && k < 4) box(0, 0, SW, SH, 0xffffff, 150 - k * 36);
}
/* what is seen of a level with one of them in it */
static void show_draw(int mood_lv)
{
    if (!on_show()) { scene_draw(&lvl, &wld, mood_lv); return; }
    struct seat home = seat_now();
    int e;
    if (scene.t) {
        shown = wld, shown.time += (uint32_t)scene.t, boss_comes(&shown, scene.t);
        V to = VV(shown.b.x - wld.x, 0, shown.b.z - wld.z);
        shown.yaw = (uint16_t)(wld.yaw + (turn_to(wld.yaw, fatan(to.x, to.z)) * eased(scene.t, 30) >> 8)), shown.vx = shown.vz = 0;
        e = scene.t < LEAVE ? eased(scene.t, 38) : 256 - eased(scene.t - LEAVE, ENTRANCE - LEAVE);
        boss_seat(MIN(scene.t, LEAVE));
    } else {                                    /* round it, as it goes to pieces */
        shown = wld, e = scene.over > 210 ? 256 - eased(scene.over - 210, 46) : 256;
        bool high = lvl.foe[lvl.boss].kind == C_NULL;
        look_from(VV(wld.b.x >> 4, (high ? wld.b.y : lvl.foe[lvl.boss].y) >> 4, wld.b.z >> 4), scene.was + 9000 + scene.over * 60, 3000 - MIN(scene.over, 150) * 5, 640, 520);
    }
    struct seat there = seat_now();
    sit_between(home, there, e);
    scene_draw(&lvl, &shown, mood_lv);
    sit(home);
    bars(e * 26 >> 8);
    if (scene.t) entrance_name(scene.t);
    else if (scene.over < 6) box(0, 0, SW, SH, 0xffffff, 256 - scene.over * 42);
}

/* ---- how he arrives: back along the whole of the level, from where it ends to where he stands ---- */
enum { FLY = 372, SETTLE = 48, FLOWN = FLY + SETTLE };
static V fly_at(int u)                          /* 0: where he starts; 65536: the end. The corners are cut */
{
    int64_t x = 0, y = 0, z = 0;
    for (int k = -4; k <= 4; k++) {
        int v = MAX(0, MIN(65536, u + k * 65536 / MAX(6, lvl.npath - 1) / 3)) , n = lvl.npath - 1;
        int64_t q = (int64_t)v * n;
        int i = MIN(n - 1, (int)(q >> 16)), f = (int)(q - ((int64_t)i << 16)) >> 8;
        const struct box *a = &lvl.box[lvl.path[i]], *b = &lvl.box[lvl.path[i + 1]];
        x += part_way(a->x, b->x, f), y += part_way(a->top, b->top, f), z += part_way(a->z, b->z, f);
    }
    return VV((int32_t)(x / 144), (int32_t)(y / 144), (int32_t)(z / 144));
}
static struct seat fly_seat(int t)
{
    int fine = MAX(0, MIN(65536, t * 65536 / FLY)); /* 256 places are not enough to be smooth */
    int u = 65536 - (int)((int64_t)fine * fine / 65536 * (3 * 65536 - 2 * fine) / 65536);
    V a = fly_at(u), b = fly_at(MIN(65536, u + 9000)), c = fly_at(MAX(0, u - 9000));
    int yaw = fatan(b.x - c.x, b.z - c.z);
    look_from(a, yaw, 2700, 1350, 700);
    return seat_now();
}
static void fly_draw(int t)
{
    cam_start(&lvl, &wld);
    struct seat home = seat_now(), from = fly_seat(MIN(t, FLY));
    if (t > FLY - 60) {                         /* and down, behind him */
        sit_between(from, home, eased(t - FLY + 60, SETTLE + 60));
    }
    scene_draw(&lvl, &wld, ui.lv);
    int in = eased(t, 20), out = eased(t - FLY - 16, 32);
    bars((in - out) * 26 >> 8);
}
static void fly_name(int t)                     /* it has a name, and says it */
{
    const char *s = words_of(ui.lv, 0);
    int k = t - 34, out = MAX(0, t - 176), most = MIN(400, (SW - 36) * 256 / MAX(1, big_wide(s)));
    if (k < -8 || out > 20) return;
    int size = k < 0 ? most - k * 170 : most + (k < 8 ? (8 - k) * 4 : 0), y = SH / 2 - 52 - (size * 9 >> 8);
    huge_mid(y - out * out / 2, s, k >= 0 && k < 3 ? 0xffffff : 0xfff4dc, size, k < 0 ? 256 + k * 26 : 256);
    if (k > 12) {
        char w[60], *e = put_words(w, world_name[(ui.lv - 1) / 5]);
        e = put_words(e, secret(ui.lv) ? "   secret" : "   ");
        if (!secret(ui.lv)) put_number(e, (ui.lv - 1) % 5 + 1);
        small_words((SW - words_wide(w)) / 2, SH / 2 - 20 + (most >> 5) + out * out / 2, w, 0xffe070);
    }
}

/* ---- the film: 120 steps to a bar ---- */
enum { BAR = 120, FILM = 15 * BAR };
enum { SEE_DARK, SEE_WAY, SEE_EYE, SEE_FALL, SEE_CROSS, SEE_YEARS, SEE_WAKE, SEE_RUN, SEE_BOSS, SEE_HERO };
enum { BY_FRONT, BY_SIDE, BY_LOW, BY_FAR };
static const struct cut { int16_t from; uint8_t lv, mood, see, how; int8_t clip; } film_cuts[] = {
    { 0, 16, 16, SEE_DARK, 0, 0 },
    { 1 * BAR, 1, 1, SEE_WAY, 0, 0 },
    { 2 * BAR, 3, 3, SEE_WAY, 1, 0 },
    { 3 * BAR, 16, 16, SEE_EYE, 0, 0 },
    { 4 * BAR, 3, 8, SEE_FALL, 0, 0 },
    { 5 * BAR, 2, 5, SEE_FALL, 1, 0 },
    { 5 * BAR + 60, 8, 8, SEE_CROSS, 0, 0 },
    { 6 * BAR, 1, 5, SEE_YEARS, 0, 0 },
    { 7 * BAR, 1, 1, SEE_WAKE, 0, 0 },
    { 8 * BAR, 1, 1, SEE_RUN, BY_FRONT, 0 },
    { 9 * BAR, 6, 6, SEE_RUN, BY_SIDE, 1 },
    { 10 * BAR, 4, 4, SEE_BOSS, 0, 0 },
    { 10 * BAR + 60, 9, 9, SEE_BOSS, 0, 0 },
    { 11 * BAR, 11, 11, SEE_RUN, BY_SIDE, 2 },
    { 12 * BAR, 14, 14, SEE_BOSS, 0, 0 },
    { 12 * BAR + 60, 16, 16, SEE_RUN, BY_LOW, 3 },
    { 13 * BAR + 60, 19, 19, SEE_BOSS, 0, 0 },
    { 14 * BAR, 2, 1, SEE_HERO, 0, 0 },
};
static const uint8_t *film_data;                /* clips: which level, steps to be gone through first, steps, what he can do; then all the steps */
static uint32_t film_len;
static struct { int cut, run, end; const uint8_t *tape; V at; int way; int16_t on[MAX_PROP]; } film;
static const uint8_t *clip_at(int n, int *first, int *len, int *has)
{
    const uint8_t *p = film_data, *end = film_data + film_len;
    for (; p && end - p >= 8; n--) {
        int a = w16(p + 2), b = w16(p + 4);
        if (a < 0 || b < 0 || (int64_t)(a + b) * 4 > end - p - 8) break;
        if (!n) { *first = a, *len = b, *has = w16(p + 6); return p + 8; }
        p += 8 + (a + b) * 4;
    }
    return 0;
}
static struct in taped(const uint8_t *d) { return (struct in){ d[0] << 8 | d[1], (d[2] << 8 | d[3]) >> 5, d[3] & 31 }; }
static void film_cut(int n)
{
    const struct cut *c = &film_cuts[n];
    film.cut = n, film.tape = 0, film.run = 0;
    scene_load(c->lv), him.away = c->see != SEE_WAKE && c->see != SEE_RUN && c->see != SEE_HERO, wld.ground = 1, guest.on = false, guest.only = c->see != SEE_BOSS, sunk = 0;
    if (c->see == SEE_RUN) {
        int first = 0, len = 0, has = 0;
        film.tape = clip_at(c->clip, &first, &len, &has), film.end = first + len;
        world_start(&lvl, &wld, has);
        for (; film.tape && film.run < first; film.run++) { struct in in = taped(film.tape + film.run * 4); world_step(&lvl, &wld, &in); if (!wld.down) wld.cells = 4; }
        film.at = VV(wld.x >> 4, wld.y >> 4, wld.z >> 4), film.way = wld.yaw;
    }
    if (c->see == SEE_FALL) {                   /* what stands on what */
        lvl.nthing = lvl.nfoe = lvl.ndev = 0, lvl.boss = -1;
        for (int i = 0; i < lvl.nprop; i++) {
            const struct prop *g = &lvl.prop[i];
            film.on[i] = -1;
            for (int k = 0; k < lvl.nbox; k++) if (over(&lvl.box[k], g->x - lvl.box[k].x, g->z - lvl.box[k].z, P) && ABS(g->y - lvl.box[k].top) < 2 * P) film.on[i] = (int16_t)k;
        }
    }
    if (c->see == SEE_BOSS) wld.x = lvl.foe[lvl.boss].x - beyond(&lvl, 1).x * 16 * 8, wld.z = lvl.foe[lvl.boss].z - beyond(&lvl, 1).z * 16 * 8;
    if (c->see == SEE_WAKE) him.act = ACT_SLEEP, him.dim = 256;
}
static int32_t dropped(int i, int t) { int s = t - (int)(hash2(i, 4, 9) % 56); return s > 0 ? s * 90 : 0; }     /* in this step alone */
static void film_step(int press)
{
    int t = ui.t - 1, n = 0;
    while (n + 1 < (int)ARRAY_SIZE(film_cuts) && film_cuts[n + 1].from <= t) n++;
    if (t == 0 || n != film.cut) film_cut(n);
    const struct cut *c = &film_cuts[n];
    int k = t - c->from;
    wld.time++, bits_step();
    if (cam.shake) cam.shake--;
    if (him.blink) him.blink--; else him.blink = 130;
    if (him.moodt) him.moodt--;
    switch (c->see) {
    case SEE_EYE: if (k == 90) play_sound(SND_ROAR); break;
    case SEE_FALL:
        if (!k) play_sound(SND_BOOM), cam.shake = 40;
        if (k % 25 == 12) play_sound(SND_BREAK), cam.shake = MAX(cam.shake, 16);
        for (int i = 0; i < lvl.nbox; i++) { int32_t d = dropped(i, k); lvl.box[i].top -= d, lvl.box[i].bot -= d; }
        for (int i = 0; i < lvl.nprop; i++) lvl.prop[i].y -= dropped(MAX(0, film.on[i]), k);
        for (int i = 0; i < lvl.nbox; i++) if (k == (int)(hash2(i, 4, 9) % 56) && i % 2) { V p = VV(lvl.box[i].x >> 4, lvl.box[i].top >> 4, lvl.box[i].z >> 4); burst(B_CHUNK, p, 5, 60, 130, 0xffffff, 70, 5, X_ROCK), burst(B_PUFF, p, 3, 40, 300, 0x908070, 50, 0, 0); }
        break;
    case SEE_CROSS: if (!k) play_sound(SND_ROAR), cam.shake = 20; break;
    case SEE_YEARS: if (k % 60 == 30) play_sound(SND_TICK); break;
    case SEE_WAKE:
        him.dim = k < 30 ? 256 : k < 36 ? 80 : k < 60 ? 256 : k < 66 ? 40 : k < 74 ? 200 : 0;
        him.mood = k < 60 ? MOOD_SHUT : k < 78 ? MOOD_SLEEPY : MOOD_WIDE, him.moodt = 2;
        if (k == 30 || k == 60) play_sound(SND_SWITCH);
        if (k == 78) him.act = ACT_NONE, him.squash = -500, him.squashv = -60, play_sound(SND_HUH);
        him.squashv += -him.squash / 7 - him.squashv / 4, him.squash += him.squashv;
        break;
    case SEE_RUN:
        if (film.tape && film.run < film.end) {
            struct in in = taped(film.tape + film.run++ * 4);
            wld.time--, world_step(&lvl, &wld, &in);
            if (!wld.down) wld.cells = 4;
            ui.quiet = 9, events();
        }
        film.at.x += ((wld.x >> 4) - film.at.x) / 5, film.at.y += ((wld.y >> 4) - film.at.y) / 2, film.at.z += ((wld.z >> 4) - film.at.z) / 5;
        film.way = (film.way + turn_to(film.way, wld.yaw) / 22) & 65535;
        break;
    case SEE_BOSS: if (k == 18) boss_lands(); break;
    case SEE_HERO:
        if (k == 24) play_sound(SND_SPIN);
        wld.spin = k >= 24 && k < 48 ? (int16_t)(38 - (k - 24)) : 0;
        if (k == 56) him.mood = MOOD_CROSS, him.moodt = 100;
        if (k == 72) wld.ground = 0, wld.vy = 1700, him.squash = -500, play_sound(SND_JUMP), play_sound(SND_WHEE), burst(B_PUFF, VV(wld.x >> 4, wld.y >> 4, wld.z >> 4), 8, 24, 80, 0xe0e0d8, 20, 0, 0);
        if (k > 72) wld.y += MAX(260, 1500 - (k - 72) * 30), wld.z -= 225;
        him.squash = him.squash * 7 / 8;
        break;
    }
    if (press & (K_JUMP | K_OK | K_BACK)) go_to(U_TITLE, 0);
    else if (t >= FILM) enter(U_TITLE, 1);
}
static void film_draw(void)
{
    const struct cut *c = &film_cuts[film.cut];
    int t = MAX(0, ui.t - 1), k = t - c->from;
    V m = middle(1, 2);
    him.lx = him.ly = 0;
    switch (c->see) {
    case SEE_DARK: look_from(m, 2000 + k * 14, U(40) - k * 20, U(16) - k * 8, 300); break;
    case SEE_WAY: {                             /* low over the water, and up */
        V a = middle(c->how ? 4 : 1, 8), b = middle(c->how ? 7 : 4, 8);
        int e = k * 256 / BAR;
        look_from(VV(part_way(a.x, b.x, e), part_way(a.y, b.y, e), part_way(a.z, b.z, e)), fatan(b.x - a.x, b.z - a.z) + (c->how ? -9000 + k * 40 : 7000 - k * 40), U(13), U(4) + k * 6, 100);
        break;
    }
    case SEE_EYE: case SEE_CROSS:
        m.y += U(9);
        look_from(m, 3000 + k * 14, (c->see == SEE_EYE ? 3300 : 1900) - k * (c->see == SEE_EYE ? 11 : 9), 100, 40);
        guest.on = true, guest.x = m.x, guest.y = m.y, guest.z = m.z, guest.r = 420, guest.yaw = cam.yaw + 32768, guest.pitch = 0, guest.broken = 22;
        guest.shut = c->see == SEE_CROSS ? MIN(300, 90 + MAX(0, k - 30) * 9) : k < 24 ? 270 : k < 90 ? 270 - (k - 24) * 5 / 2 : MAX(0, 105 - (k - 90) * 12);
        break;
    case SEE_FALL: look_from(m, (c->how ? 30000 : 4000) + k * 16, U(c->how ? 26 : 33), U(c->how ? 9 : 13), -k * 3); break;
    case SEE_YEARS: break;
    case SEE_WAKE: look_from(VV(wld.x >> 4, wld.y >> 4, wld.z >> 4), wld.yaw + 32768 + 2600 - k * 12, 1000 - k * 2, 330, 270); break;
    case SEE_RUN:
        if (c->how == BY_FRONT) look_from(film.at, film.way + 32768 + 3600, 1450, 330, 300);
        else if (c->how == BY_SIDE) look_from(film.at, film.way + (c->clip == 1 ? 13500 : -13500) + k * 20, 1500, 420, 270);
        else look_from(film.at, film.way + 2600, 950, 230, 300);
        break;
    case SEE_BOSS: break;
    case SEE_HERO: {
        int e = eased(k - 40, 40);
        int32_t ground = lvl.box[lvl.path[0]].top >> 4;
        V v = VV(wld.x >> 4, ground + ((wld.y >> 4) - ground), lvl.z0 >> 4);
        wld.yaw = 32768;
        look_from(v, 1500 - k * 14, part_way(1500, 900, e), part_way(420, 60, e), part_way(300, 390, e));
        break;
    }
    }
    if (c->see == SEE_YEARS) {
        box(0, 0, SW, SH, 0x000000, 256);
        if (k > 24) huge_mid(94, "250 YEARS LATER", 0xfafaf4, 300, MIN(256, (k - 24) * 12) * MIN(16, BAR - k) / 16);
        return;
    }
    if (c->see == SEE_BOSS) {
        shown = wld, boss_comes(&shown, k + HIT - 18), boss_seat(k + HIT - 18);
        scene_draw(&lvl, &shown, c->mood);
    } else shown = wld, shown.safe = 0, scene_draw(&lvl, &shown, c->mood);
    if (c->see == SEE_DARK) {
        box(0, 0, SW, SH, 0x000000, k < 56 ? 256 : MAX(0, 256 - (k - 56) * 7));
        const char *a = "INDIGO COMPUTERS", *b = "presents";
        if (k > 8 && k < 56) small_words((SW - words_wide(a)) / 2, 104, a, 0xfafaf4), small_words((SW - words_wide(b)) / 2, 120, b, 0xa4acb8);
    }
    if (c->see == SEE_FALL && k < 10) box(0, 0, SW, SH, 0xffffff, 256 - k * 25);
    if (c->see == SEE_WAKE && k < 60) box(0, 0, SW, SH, 0x000000, k < 30 ? 256 : k < 36 ? 60 : 170);
    if (c->from >= 8 * BAR && k < 3) box(0, 0, SW, SH, 0xffffff, 190 - k * 60);     /* on the beat */
    if (c->see == SEE_HERO && k > 104) box(0, 0, SW, SH, 0xffffff, MIN(256, (k - 104) * 18));
    bars(26);
}
