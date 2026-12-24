/* Knick-Knacks (apps/knickknacks) with a pretend system: the wax stays in its
 * bottle and goes round, the snow stays in its globe, flies when it is shaken
 * and settles again, and the balls keep in order and lose nothing they
 * shouldn't. "test_knickknacks shots DIR" saves pictures, "time" times one. */
#include <time.h>
#define main game_main
#include "apps/knickknacks/knickknacks.c"
#undef main
static struct app *it;
static int bad, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static int app_run(struct app *a) { it = a; return 0; }
static void save(const char *dir, const char *name)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    if (!f)
        return;
    fprintf(f, "P6 %d %d 255\n", it->w, it->h);
    for (int i = 0; i < it->w * it->h; i++)
        fwrite((uint8_t *)&pretend_px[app_canvas.gw][i * 4] + 1, 1, 3, f);
    fclose(f);
}
static int lying(void) { int n = 0; for (int i = 0; i < FLURRY; i++) n += bits[i].lies; return n; }
static void sound(const char *when)
{
    for (int i = 0; i < WAXES; i++) {
        int up = -wax[i].y / 256;
        CHECK(up >= 0 && up + wax[i].r <= LAMP_H && ABS(wax[i].x) / 256 <= lamp_half(up), "%s: wax %d at %d, %d", when, i, wax[i].x / 256, up);
    }
    for (int i = 0; i < FLURRY; i++) {
        int x = bits[i].x >> 8, y = bits[i].y >> 8;
        CHECK(x * x + y * y <= (GLOBE_R - 3) * (GLOBE_R - 3) && y <= ground_at(x), "%s: a flake at %d, %d", when, x, y);
    }
    for (int i = 0; i < BALLS; i++) {
        CHECK(ABS(ball[i].a) <= 81000, "%s: ball %d at %d", when, i, ball[i].a);
        CHECK(!i || ball[i].a >= ball[i - 1].a - 1000, "%s: ball %d through %d: %d, %d", when, i - 1, i, ball[i - 1].a, ball[i].a);
    }
    CHECK(ABS(globe_x) < 200 * 256 && ABS(globe_y) < 200 * 256, "%s: the globe at %d, %d", when, globe_x / 256, globe_y / 256);
}
static void go(int n, const char *when) { for (int i = 0; i < n; i++) pretend_ticks += 2, it->tick(), sound(when); }

int main(int argc, char **argv)
{
    const char *dir = argc > 2 ? argv[2] : 0;
    game_main();
    cv_new(&app_canvas, it->w, it->h);
    pretend_ticks = 1000;
    it->start(), it->draw();
    if (argc > 1 && !strcmp(argv[1], "time")) {
        clock_t t = clock();
        for (int i = 0; i < 100; i++)
            it->draw();
        printf("%.2f ms a picture\n", (double)(clock() - t) * 10 / CLOCKS_PER_SEC);
        return 0;
    }
    /* the lamp: every blob goes up and down */
    int hi[WAXES], lo[WAXES];
    for (int i = 0; i < WAXES; i++)
        hi[i] = 0, lo[i] = 999;
    for (int n = 0; n < 60 * 60 * 3; n++) {
        lamp_step();
        for (int i = 0; i < WAXES; i++)
            hi[i] = MAX(hi[i], -wax[i].y / 256), lo[i] = MIN(lo[i], -wax[i].y / 256);
    }
    for (int i = 0; i < WAXES; i++)
        CHECK(hi[i] > 110 && lo[i] < 50, "wax %d went from %d to %d", i, lo[i], hi[i]);
    sound("the lamp");
    /* one ball let go: one flies off at the other end, nearly as far, and the middle ones hardly stir */
    for (int k = 1; k <= 3; k++) {
        memset(ball, 0, sizeof ball);
        it->key('0' + k, 0, 0);
        int far = 0, mid = 0, back = 0;
        for (int i = 0; i < 80; i++)
            cradle_step(), far = MAX(far, ball[BALLS - 1].a), mid = k == 1 ? MAX(mid, ABS(ball[2].a)) : 0;
        for (int i = 0; i < 80; i++)
            cradle_step(), back = MIN(back, ball[0].a);
        CHECK(far > 37000 && far < 43000 && mid < 1500 && back < -36000, "%d let go: %d out, %d in the middle, %d back", k, far, mid, back);
    }
    for (int f = 0; f < 2; f++) {                       /* they run down, unless asked not to */
        memset(ball, 0, sizeof ball), ball_forever = f, it->key('1', 0, 0);
        int late = 0;
        for (int i = 0; i < 60 * 240; i++) {
            cradle_step();
            if (i > 60 * 230)
                for (int k = 0; k < BALLS; k++)
                    late = MAX(late, ABS(ball[k].a));
        }
        CHECK(f ? late > 38000 && late < 46000 : late < 9000, "after four minutes, %d: %d", f, late);
    }
    ball_forever = false;
    if (dir)
        go(20, "at first"), it->draw(), save(dir, "a");
    /* the globe */
    CHECK(lying() == FLURRY, "it snows before it is shaken");
    it->press(GLOBE_X, GLOBE_Y, 1, 0);
    for (int i = 0; i < 40; i++)
        it->drag(GLOBE_X + (i / 4 & 1 ? 70 : -70), GLOBE_Y - 40), go(1, "shaken");
    if (dir)
        it->draw(), save(dir, "b");
    CHECK(lying() < FLURRY / 6, "%d still lie", lying());
    it->release(GLOBE_X, GLOBE_Y);
    go(40, "let go");
    if (dir)
        dim = true, backdrop_old = true, it->draw(), save(dir, "c");
    CHECK(lying() < FLURRY / 2, "%d lie already", lying());
    go(1500, "put down");
    CHECK(lying() > FLURRY * 9 / 10 && !(globe_x / 256) && !(globe_y / 256), "%d lie; at %d, %d", lying(), globe_x, globe_y);
    /* hands everywhere */
    srand(5);
    for (int n = 0; n < 1500; n++) {
        int x = rand() % W, y = rand() % H;
        it->press(x, y, 1, 0);
        for (int i = rand() % 12; i > 0; i--)
            it->drag(rand() % (W + 400) - 200, rand() % (H + 400) - 200), go(1 + rand() % 3, "at random");
        if (n % 60 == 0)
            it->draw();
        it->release(x, y);
        it->key("1234 "[rand() % 5], 0, 0);
        if (n % 7 == 0)
            it->menus(), it->command(130 + rand() % 3, 1 + rand() % 7);
    }
    if (dir)
        for (wax_is = 0; wax_is < WAX_COLOURS; wax_is++) {
            char s[8];
            snprintf(s, sizeof s, "w%d", wax_is), backdrop_old = true, dim = wax_is & 1, it->draw(), save(dir, s);
        }
    printf("knick-knacks: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
