/* No Fault Found played on the workbench: a careful player keeps the shop
 * open for four weeks, many times over; a careless one; and a cat.
 *   test_nofault DIR (art.bin in it) */
#define main prev_main
#include "apps/nofault/prev.c"
#undef main

static int bad, checks;
#define CHECK(c, ...) do { checks++; if (!(c) && bad++ < 20) printf("FAIL %s:%d: ", __FILE__, __LINE__), printf(__VA_ARGS__), puts(""); } while (0)

static void fits(const char *what, const char *s, int cols, int most)
{
    int n = fold(0, 0, -1, s, cols, 0, 16);
    CHECK(n <= most, "%s is %d lines of %d: %.40s", what, n, cols, s);
    for (const char *p = s; *p; p++)
        CHECK(*p == 1 || (*p >= 32 && *p < 127), "%s has a letter that isn't there: %.40s", what, s);
}
static void words(void)
{
    for (int f = 1; f < FAULTS; f++)
        fits("a look", faults[f].look, 74, 4), fits("a reading", faults[f].meter, 74, 4), fits("a mend", faults[f].done, 74, 4);
    for (int s = 0; s < SYMPTOMS; s++) {
        CHECK(strlen(signs[s]) <= 30, "sign %d", s);
        for (int k = 0; k < 3; k++) {
            CHECK(moans[s][k], "no moan %d %d", s, k);
            for (int w = 0; w < PEOPLE; w++) {
                char b[700];
                snprintf(b, sizeof b, "%s||\"%s\"", whos[w].hi, moans[s][k]);
                CHECK(strlen(b) < 420, "too much said");
                fits("a visit", b, 72, 7);
            }
        }
    }
    for (int c = 0; c < CALLS; c++)
        for (int k = 0; k < 3; k++)
            fits("a call", calls[c].says, 72, 3), fits("an answer", calls[c].say[k], 70, 1), fits("a reply", calls[c].then[k], 72, 3);
    for (size_t i = 0; i < ARRAY_SIZE(letters); i++)
        fits("a letter", letters[i].says, 69, 18);
    fits("a tale", tale_good, 69, 18), fits("a tale", tale_fair, 69, 18), fits("a tale", tale_poor, 69, 18), fits("a tale", tale_broke, 69, 18);
    for (int k = 0; k < 8; k++)
        CHECK(strlen(howto[k]) <= 73, "how to %d is %zu", k, strlen(howto[k]));
    for (int m = 0; m < MACHINES; m++)
        CHECK(strlen(machines[m].about) < 74, "about %d is %zu", m, strlen(machines[m].about));
    /* every machine with every fault, drawn all the way through */
    for (int m = 0; m < MACHINES; m++)
        for (int f = 1; f < FAULTS; f++)
            for (int s = 0; s < 4; s++) {
                struct job j = { .mach = (uint8_t)m, .n = 1, .f = { (uint8_t)f }, .seed = (uint8_t)(s * 67 + f), .power = 1 };
                if (on_bench(m, faults[f].part))
                    draw_tube(&j, s * 97 + 20), draw_tube(&j, 900);
            }
    /* and no part lies on another */
    for (int m = 0; m < MACHINES; m++)
        for (int a = 0; a < PARTS; a++)
            for (int b = a + 1; b < PARTS; b++) {
                int l = machines[m].has >> P_DRIVE & 1;
                const int16_t *p = lay[l][a], *q = lay[l][b];
                if (on_bench(m, a) && on_bench(m, b)) {
                    int wa = arts[A_PART0_0 + a * 3].w, ha = arts[A_PART0_0 + a * 3].h, wb = arts[A_PART0_0 + b * 3].w, hb = arts[A_PART0_0 + b * 3].h;
                    CHECK(p[0] + wa <= q[0] || q[0] + wb <= p[0] || p[1] + ha <= q[1] || q[1] + hb <= p[1], "on machine %d, part %d is on part %d", m, a, b);
                    CHECK(p[0] >= 14 && p[0] + wa <= 330 && p[1] >= 14 && p[1] + ha <= 212, "part %d is off the board of %d", a, m);
                }
            }
}
/* ---- somebody who reads the manual: only what a player can see is used ---- */
static bool mend(struct job *j, bool careful)
{
    int s;
    for (int round = 0; round < 4 && !mended(j); round++) {
        j->power = 0;
        for (int p = P_PLUG; p < P_KEYS; p++)
            if (fault_at(j, p) >= 0)
                bench(j, p, T_LOOK, &s), bench(j, p, T_PRESS, &s);
        for (int p = 0; p < PARTS && !mended(j); p++) {
            if (!on_bench(j->mach, p))
                continue;
            const char *w = bench(j, p, T_LOOK, &s);
            int i = fault_at(j, p);
            CHECK((i >= 0) == (w != parts[p].fine), "looking at part %d says the wrong thing", p);
            if (i >= 0) {
                int tool = faults[j->f[i]].tool;
                if (tool == T_SWAP && !Y.stock[p] && !buy(p, true))
                    return false;
                bench(j, p, tool, &s);
                CHECK(fault_at(j, p) < 0, "fault %d isn't mended by %d", j->f[i], tool);
            } else if (!careful && dice(6) == 0) {
                bench(j, p, T_CLEAN, &s);
            }
        }
    }
    return mended(j);
}
static int four_weeks(uint32_t seed, int manner, int *rep, int *jobs)
{
    new_game(seed);
    *jobs = 0;
    for (;;) {
        for (int guard = 0; Y.now < SHUT && guard < 200; guard++) {
            if (somebody() && take_in()) {
                struct job *j = &Y.jobs[Y.bench];
                bool out;
                pass(20);
                if (manner == 2 || !mend(j, manner == 0))
                    botched(j);
                else
                    bill(j, manner == 0 ? dice(4) == 0 ? 2 : 0 : 1, &out), ++*jobs;
            } else {
                pass(20);
            }
            CHECK(Y.rep >= 0 && Y.rep <= 100, "rep %d", Y.rep);
        }
        int e = evening();
        if (e) {
            *rep = Y.rep;
            return e;
        }
        Y.day++, morning(), comes_in();
    }
}
/* ---- a cat ---- */
static int seen;                        /* the screens that all the runs have been to, the attract mode's too: a key ends its film */
static void cat_on_keys(uint32_t seed, int steps)
{
    memset(&prefs, 0, sizeof prefs), memset(&G1, 0, sizeof G1);
    attract(true);
    uint32_t r = seed;
    for (int i = 0; i < steps; i++) {
        r = r * 1103515245u + 12345u;
        int k = (int)(r >> 16) % 24;
        game_step(k < 7 ? 1 << k : 0);
        if (k == 8)
            hover((int)(r >> 8) % 640, (int)(r >> 12) % 400), game_step(IN_OK);
        if (k == 9)
            key_down("tbpmksaolgnrd12345"[(r >> 20) % 18]);
        if (i % 3 == 0)
            game_draw();
        seen |= 1 << G1.screen;
        CHECK(G1.screen != S_BENCH || G1.demo || job_now()->who != 255, "the bench is empty");
        if (bad)
            return;
    }
}
int main(int n, char **v)
{
    char p[300];
    static uint8_t art[ART_BYTES];
    snprintf(p, sizeof p, "%s/art.bin", n > 1 ? v[1] : "build/nofault");
    FILE *f = fopen(p, "rb");
    if (!f || fread(art, 1, ART_BYTES, f) != ART_BYTES)
        return puts("no art"), 1;
    fclose(f), art_data = art;
    words();
    static const char *const manner[] = { "honest", "cheeky", "hopeless" };
    for (int m = 0; m < 3; m++) {
        int ends[5] = { 0 }, cash = 0, rep = 0, jobs = 0, N = 200;
        for (int s = 0; s < N; s++) {
            int r, j;
            ends[four_weeks((uint32_t)s * 7919 + 5, m, &r, &j)]++;
            cash += Y.cash, rep += r, jobs += j;
        }
        printf("ok   %s, %d shops: %d jobs, P%d and rep %d at the end; broke %d, poor %d, fair %d, good %d\n", manner[m], N, jobs / N, cash / N, rep / N, ends[1], ends[2], ends[3], ends[4]);
        CHECK(m != 0 || ends[END_GOOD] > N * 9 / 10, "an honest, careful shop should do well");
        CHECK(m != 2 || ends[END_GOOD] + ends[END_FAIR] == 0, "a hopeless one shouldn't");
    }
    /* the reel goes all the way round, and keeps nothing */
    memset(&prefs, 0, sizeof prefs), attract(true);
    for (int i = 0; i < 9600; i++) {
        game_step(0);
        seen |= 1 << G1.screen;
        if (i % 7 == 0) game_draw();
    }
    CHECK(G1.demo && !prefs.kept.magic && !prefs.best, "the attract mode kept something");
    for (int s = 1; s < 7; s++)
        cat_on_keys((uint32_t)s * 77777, 24000);
    CHECK((seen & 0xfff) == 0xfff, "never got to see everything: %x", seen);
    printf("nofault: %d checks, %s\n", checks, bad ? "FAILED" : "all good");
    return bad != 0;
}
