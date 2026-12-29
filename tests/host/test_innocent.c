/*
 * It Was Like That (docs/INNOCENT.md): every ledge of every room can be
 * reached from the floor, everything on them can be broken, every task can
 * be done, the box works and standing about does not, and nights of nonsense
 * leave everything where it can be. Usage: test_innocent DIR [PICTURES]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/innocent/game.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *dir;
static uint8_t *file(const char *name, uint32_t *n)
{
    char p[400];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { printf("no %s\n", p); exit(1); }
    fseek(f, 0, SEEK_END), *n = (uint32_t)ftell(f), rewind(f);
    uint8_t *b = malloc(*n);
    if (fread(b, 1, *n, f) != *n) exit(1);
    fclose(f);
    return b;
}
static bool room_get(int room)
{
    static uint8_t *b;
    uint32_t n;
    char t[20];
    free(b);
    snprintf(t, sizeof t, "room%d.bin", room + 1);
    b = file(t, &n);
    CHECK(!room_open(b, n - 1, &sh_.room, &Q.place), "a room cut short was opened");
    return room_open(b, n, &sh_.room, &Q.place);
}
static struct night g;
static void sane(const struct night *q, const char *when)
{
    int x = q->x >> 8, y = q->y >> 8;
    CHECK(x >= 14 && x <= RW - 14 && y <= FLOOR && y > -60, "%s: he is at %d, %d", when, x, y);
    CHECK(q->air || y == (q->ledge < 0 ? FLOOR : q->p->ledge[q->ledge].y), "%s: he stands on nothing at %d", when, y);
    CHECK(q->sus >= 0 && q->sus < 140 && q->noise >= 0 && q->noise <= 100 && q->strikes <= 3 && q->charge <= 100 && q->light >= 0 && q->light <= 256 && q->up_light >= 0 && q->up_light <= 256, "%s: numbers", when);
    CHECK(q->hx >= 0 && q->hx <= RW, "%s: the human is at %d", when, q->hx);
}
static void put(struct night *q, int x, int y)
{
    q->x = x * 256, q->y = y * 256, q->vx = q->vy = 0, q->air = 0, q->ledge = -1, q->pose = P_FREE;
    for (int i = 0; i < q->p->nledge; i++) if (q->p->ledge[i].y == y && x >= q->p->ledge[i].x0 - 5 && x <= q->p->ledge[i].x1 + 5) q->ledge = i;
}
static void steps(struct night *q, int n, int in) { while (n--) night_step(q, in); }
static void quiet(struct night *q) { q->h = H_ASLEEP, q->noise = 0, q->sus = 0, q->ht = 0; }

static void ways(const struct place *p)         /* the floor, then wherever one jump goes from where he has been */
{
    bool been[MAXL + 1] = { true };
    for (bool more = true; more;) {
        more = false;
        for (int s = 0; s <= p->nledge; s++) {
            if (!been[s]) continue;
            int x0 = s ? p->ledge[s - 1].x0 : 16, x1 = s ? p->ledge[s - 1].x1 : RW - 16, y = s ? p->ledge[s - 1].y : FLOOR;
            for (int x = x0; x <= x1; x += 6)
                for (int d = -1; d <= 1; d++)
                    for (int lead = 0; lead < 14; lead += 13) {
                        begin_night(&g, p, 5), put(&g, x, y);
                        int go = d < 0 ? IN_LEFT : d ? IN_RIGHT : 0;
                        steps(&g, lead, go);
                        for (int t = 0; t < 90 && (t < 2 || g.air); t++) night_step(&g, go | IN_JUMP);
                        if (!been[g.ledge + 1]) been[g.ledge + 1] = more = true;
                    }
        }
    }
    for (int i = 0; i < p->nledge; i++) CHECK(been[i + 1], "%s: no way up to the ledge at %d, %d", p->name, p->ledge[i].x0, p->ledge[i].y);
}
static void breaks(const struct place *p)       /* walk up behind each and keep at it */
{
    for (int i = 0; i < p->nthing; i++)
        for (int d = -1; d <= 1; d += 2) {
            begin_night(&g, p, 9);
            CHECK(g.thing[i].ledge >= 0, "%s: thing %d stands on nothing", p->name, i);
            for (int j = 0; j < p->nthing; j++) if (j != i) g.thing[j].state = T_GONE;
            int w = 0;
            for (; w < 60 && g.thing[i].state == T_STANDS; w++) {
                put(&g, (g.thing[i].x >> 8) - d * 12, p->thing[i].y), g.dir = d, g.was = 0, quiet(&g);
                night_step(&g, IN_PAW), steps(&g, 17, 0);
            }
            steps(&g, 120, 0);
            CHECK(g.thing[i].state == T_GONE && g.broken == 1 && g.score > 0, "%s: thing %d will not go %d", p->name, i, d);
            CHECK(w < 20, "%s: thing %d took %d blows", p->name, i, w);
        }
}
static void visit(const struct place *p, int x, int y, int in, int before, int want_caught, const char *what)
{
    begin_night(&g, p, 21), g.thing[0].x = -100 * 256;                      /* one thing on the floor, far from him */
    steps(&g, 90, 0);
    int bx = g.mess[0].x;
    if (abs(bx - x) < 80) return;
    put(&g, x, y), g.noise = 0, g.h = H_ASLEEP;
    noise(&g, 100, bx);
    steps(&g, before, 0);
    int t = 0;
    while (g.h != H_BACK && t++ < 3000) { sane(&g, what); night_step(&g, in); }
    CHECK(g.h == H_BACK, "%s: %s: never went back to bed", p->name, what);
    CHECK((g.strikes > 0) == want_caught, "%s: %s: told off %d times", p->name, what, g.strikes);
    CHECK(want_caught || g.innocent == 1, "%s: %s: innocent %d", p->name, what, g.innocent);
    for (int i = 0; i < MESSES; i++) CHECK(!g.mess[i].state, "%s: %s: not swept", p->name, what);
}
static void tasks(const struct place *p)
{
    begin_night(&g, p, 33);
    int in = p->special == SP_KEYS ? IN_DOWN : IN_PAW;
    put(&g, (p->sp0 + p->sp1) / 2, p->spy);
    for (int t = 0; t < 1500 && !g.worked; t++) { quiet(&g); night_step(&g, in); }
    CHECK(g.worked, "%s: its own task can't be done", p->name);
    /* fed, twice */
    for (int k = 1; k <= 2; k++) {
        begin_night(&g, p, 34 + (uint32_t)k), g.fed = k - 1, g.bowl = k == 1 ? 0 : 2;
        put(&g, p->box, FLOOR), g.noise = 0, noise(&g, 100, 300);
        for (int t = 0; t < 900 && g.h != H_WALKS; t++) night_step(&g, IN_DOWN);
        night_step(&g, IN_DOWN | IN_MEOW);
        for (int t = 0; t < 1500 && g.bowl != 1; t++) night_step(&g, IN_DOWN);
        CHECK(g.bowl == 1, "%s: nobody fills the bowl", p->name);
        put(&g, p->bowl - 20, FLOOR), steps(&g, 60, IN_DOWN);
        CHECK(g.fed == k && g.bowl == 2, "%s: fed %d, bowl %d", p->name, g.fed, g.bowl);
    }
    /* cheese and onion */
    begin_night(&g, p, 40), put(&g, p->crispx - 14, p->crispy), g.dir = 1;
    for (int i = 0; i < p->nthing; i++) if (g.thing[i].y / 256 == p->crispy) g.thing[i].state = T_GONE;
    for (int k = 0; k < 3; k++) night_step(&g, IN_PAW), steps(&g, 17, 0);
    CHECK(g.crisps == 3, "%s: the bag is still shut", p->name);
    steps(&g, 130, IN_DOWN);
    CHECK(g.crisps == 4 && g.charge == 100, "%s: the crisps are not eaten", p->name);
    /* and off he goes */
    put(&g, 300, FLOOR), steps(&g, 2, 0), steps(&g, 1, IN_ZOOM);
    CHECK(g.zoom, "no zoomies");
    /* something for a slipper to find */
    begin_night(&g, p, 41), g.hair_t = 0, put(&g, 200, FLOOR), night_step(&g, IN_HAIR), steps(&g, 90, 0);
    CHECK(g.hairball > 200, "no hairball");
    put(&g, p->box, FLOOR), g.noise = 0, g.mess[0] = (struct mess){ 500, K_MUG, M_THERE, 1 }, noise(&g, 100, 500);
    steps(&g, 1400, IN_DOWN);
    CHECK(g.hairs == 1 && !g.hairball, "%s: nobody trod in it", p->name);
    /* the dot */
    begin_night(&g, p, 47), steps(&g, 1000, 0);
    CHECK(g.dot, "no dot");
    put(&g, (g.dotx >> 8) > 40 ? (g.dotx >> 8) - 20 : 20, FLOOR), g.dir = 1, g.was = 0, g.doty = g.dotgy = FLOOR * 256, g.dotgx = g.dotx;
    night_step(&g, IN_PAW), steps(&g, 8, 0);
    CHECK(g.dots == 1, "%s: the dot was not caught: %d %d, he %d %d, paw %d pose %d dir %d", p->name, g.dotx >> 8, g.doty >> 8, g.x >> 8, g.y >> 8, g.paw, g.pose, g.dir);
}
static void nonsense(int nights)
{
    static const uint8_t keys[] = { IN_LEFT, IN_RIGHT, IN_RIGHT | IN_JUMP, IN_LEFT | IN_JUMP, IN_PAW, IN_PAW, IN_DOWN, IN_MEOW, IN_ZOOM, IN_HAIR, 0, IN_DOWN | IN_JUMP, IN_JUMP };
    int broken = 0, told = 0, asleep = 0;
    for (int n = 0; n < nights; n++) {
        uint32_t r = (uint32_t)n * 99991u + 7;
        Q.room = n % ROOMS_;
        CHECK(to_title(r), "room %d", Q.room);
        for (int t = 0; t < 700; t++) game_step(0, 0, r);
        CHECK(begin(r), "begin");
        for (int t = 0; t < 12; t++) game_step(0, 0, r);
        game_step(0, MK_YES, r);
        CHECK(Q.screen == S_PLAY, "not playing");
        for (int t = 0, in = 0; Q.screen == S_PLAY && t < HOUR + 50; t++) {
            r = r * 1664525u + 1013904223u;
            if ((r >> 20) % 14 == 0) in = keys[(r >> 8) % sizeof keys];
            game_step(in, 0, r), sane(&Q.g, "nonsense");
            for (int i = 0; i < Q.g.nev; i++) CHECK(Q.g.ev[i] > 0 && Q.g.ev[i] < EV_COUNT, "event %d", Q.g.ev[i]);
            asleep += Q.g.h == H_ASLEEP;
            if (t % 211 == 0) game_draw(0, 640, 0);
            if (t % 1013 == 0) game_draw(97, 97 + 455, 200);
        }
        CHECK(Q.screen == S_TALLY && Q.g.over, "the night never ended");
        broken += Q.g.broken, told += Q.g.strikes;
        for (int t = 0; t < 130; t++) game_step(0, 0, r);
        game_draw(0, 640, 0);
    }
    printf("%d nights of nonsense: %d broken, told off %d times\n", nights, broken, told);
    CHECK(broken > nights && told > 0, "too quiet");
}
static void shot(const char *to, const char *name)
{
    char p[400];
    snprintf(p, sizeof p, "%s/%s.ppm", to, name);
    FILE *f = fopen(p, "wb");
    if (!f) return;
    fprintf(f, "P6 640 512 255\n");
    for (int i = 0; i < FW * FH; i++) { uint32_t v = fb[i / FW][i % FW]; fputc(v >> 16, f), fputc(v >> 8 & 255, f), fputc(v & 255, f); }
    fclose(f);
}
int main(int c, char **v)
{
    uint32_t n;
    setbuf(stdout, 0);
    dir = v[1];
    art = file("art.bin", &n);
    CHECK(f32(art) == P_COUNT, "the pictures are not these");
    fb = malloc(FW * FH * 4), lit = malloc(FW * (UP_H + RH) * 4), lux = malloc(FW * (UP_H + RH) * 4);
    const uint8_t *up = file("room0.bin", &n);
    CHECK(room_open(up, n, &sh_.up, 0), "no upstairs");
    for (int i = 0; i < ROOMS_; i++) {
        CHECK(room_get(i) && !strcmp(Q.place.name, room_name[i]), "room %d", i);
        const struct place *p = &Q.place;
        ways(p), breaks(p), tasks(p);
        visit(p, p->box, FLOOR, IN_DOWN, 0, 0, "in the box");
        visit(p, (p->nap0 + p->nap1) / 2, p->napy, IN_DOWN, 0, 0, "asleep");
        visit(p, 440, FLOOR, IN_DOWN, 0, 0, "sitting nicely");
        visit(p, 440, FLOOR, 0, 0, 1, "standing about");
        for (int k = 0; k < NTASK; k++) CHECK(wide(p->task[k].text) < 300 && p->task[k].kind <= TK_ZOOM, "%s: task %d", p->name, k);
    }
    for (int i = 0; i < EV_COUNT; i++) CHECK(wave(i * 9) <= 4096 && wave(i * 9) >= -4096, "wave");
    CHECK(wave(64) == 4096 && wave(0) == 0 && abs(wave(32) - 2896) < 40, "wave %d %d", wave(64), wave(32));
    memset(&K, 0, sizeof K);
    CHECK(may(0) && !may(1), "the kitchen is open");
    K.done[0] = 5;
    CHECK(may(1), "the kitchen is shut");
    nonsense(c > 2 ? 5 : 15);
    if (c > 2) {
        memset(&K, 0, sizeof K), Q.room = 0;
        to_title(3), Q.t = 40, game_draw(0, 640, 0), shot(v[2], "title");
        Q.room = 1, to_title(3), game_draw(97, 97 + 455, 200), shot(v[2], "small");
        Q.screen = S_HOW, game_draw(0, 640, 0), shot(v[2], "how");
        Q.room = 4, begin(3), game_draw(0, 640, 0), shot(v[2], "plan");
        Q.screen = S_TALLY, Q.t = 400, Q.g.broken = 12, Q.g.score = 12345, Q.better = true, Q.g.done[1] = Q.g.done[2] = Q.g.done[3] = true, game_draw(0, 640, 0), shot(v[2], "tally");
    }
    printf("innocent: %d failed\n", fails);
    return fails != 0;
}
