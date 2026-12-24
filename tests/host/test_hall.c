/* Corner Pocket and Green Baize themselves, run with a pretend system
 * (tests/pretend/cue): games played through by the machine and by a careless
 * hand, seen from everywhere, without a dot written outside the picture.
 * Built once for each (-DGAME="..."). "test_hall shots DIR" saves pictures,
 * "test_hall time" times the drawing. */
#include <time.h>
#define main game_main
#include GAME
#undef main
static struct app *it;
static int bad, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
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
static void ticks(int n, int every)     /* so many ticks go by, drawn now and then */
{
    for (int i = 0; i < n; i += 2) {
        pretend_ticks += 2;
        it->tick();
        if (every && i % every < 2)
            cv_use(&app_canvas), it->draw();
    }
}
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }

int main(int argc, char **argv)
{
    game_main();
    cv_new(&app_canvas, it->w, it->h);
    pretend_ticks = 1000;
    it->start();
    q_seed = 77;
    it->draw();
    if (argc > 1 && !strcmp(argv[1], "time")) {
        for (int k = 0; k < 2; k++) {
            double t = now_ms();
            for (int i = 0; i < 100; i++)
                view_scene();
            printf("%s: %.2f ms a picture\n", k ? "playing" : "title", (now_ms() - t) / 100);
            do_hot(H_PLAY);
            ticks(200, 0);
        }
        return 0;
    }
    const char *dir = argc > 2 ? argv[2] : 0;
    int over = 0, strokes = 0, foul = 0;
    int kinds_ = 0;
    while (view_kinds[kinds_] >= 0)
        kinds_++;
    for (int k = 0; k < (kinds_ < 4 ? 8 : 4); k++) {
        prefs.kind = (uint8_t)view_kinds[k % kinds_], prefs.against = (uint8_t)(k % 4 + 2), prefs.frames = 0, prefs.cloth = (uint8_t)(k % 4);
        begin(prefs.kind, 1, true);     /* the machine against itself, on the title's page */
        ticks(900, 60);
        CHECK(state != P_END || g.over, "an end without one");
        do_hot(H_PLAY);
        int saw = 0;
        for (int n = 0; n < 60000 && !g.over; n++) {     /* a careless player who aims at what is easiest */
            if (state == P_AIM && my_turn()) {
                strokes++;
                it->press(300 + q_rand(400), 100 + q_rand(400), 1, 0);
                it->drag(q_rand(it->w), q_rand(it->h - HUD));
                it->release(500, 300);
                CHECK(g.k.b[0].on, "no cue ball to play");
                if (placing)
                    CHECK(may_place(g.k.b[0].x, g.k.b[0].y), "the cue ball is where it may not be");
                if (strokes % 3) {
                    int to = 0;
                    if (chances(&g.k, &to) && to)
                        aim.a = q_angle(g.k.b[to].y - g.k.b[0].y, g.k.b[to].x - g.k.b[0].x);
                }
                turn_spin(q_rand(400) - 200, q_rand(400) - 200);
                CHECK(aim.side * aim.side + aim.up * aim.up <= 129 * 129, "spin %d %d", aim.side, aim.up);
                it->wheel(300, 300, q_rand(9) - 4);
                it->key("123rf=-"[q_rand(7)], 0, 0);
                it->menus();
                ticks(20, 10);
                if (state != P_AIM)     /* it is being shown again */
                    continue;
                if (dir && saw < 3 && strokes % 4 == 1) {
                    char name[40];
                    snprintf(name, sizeof name, "k%d_%d", k, saw++);
                    cv_use(&app_canvas), it->draw();
                    save(dir, name);
                }
                power = 200 + q_rand(800);
                play_now();
            } else if (state == P_END && !g.over) {
                CHECK(false, "stuck");
            }
            int was = g.foul;
            ticks(8, n % 12 ? 0 : 8);
            foul += g.foul && !was;
        }
        CHECK(g.over, "kind %d never ended", prefs.kind);
        over += g.over;
        ticks(150, 30);
        it->draw();
        if (dir)
            save(dir, k ? "end" : "end0");
        do_hot(H_LEAVE);
    }
    printf("test_hall (%s): %d checks, %d failures; %d games, %d strokes, %d fouls, %d sounds\n", view_name, checks, bad, over, strokes, foul, app_sounds);
    return bad != 0;
}
#ifdef HALL                             /* Green Baize: eyes anywhere at all */
__attribute__((constructor)) static void anywhere(void)
{
    struct app a = { .w = 320, .h = 220 };
    it = &a;
    cv_new(&app_canvas, a.w, a.h);
    prefs.against = 3;
    for (int i = 0; i < 480; i++) {
        if (i % 120 == 0)
            begin(i / 120, 1, true);
        now = (struct place){ UN(q_rand(tb.w)), UN(q_rand(tb.h)), q_rand(FULL), q_rand(FULL / 4), (100 + q_rand(3500)) * M16, q_rand(40) - 20 };
        aim.a = q_rand(FULL), pull = q_rand(400);
        cv_use(&app_canvas);
        look_from();
        hall_draw(true, true);
        checks++;
    }
}
#endif
