/* Night Fair's table played by a machine, thousands of balls: they stay
 * on the table, always come to an end, and every part of it is reached.
 * -v prints how it plays. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static long sounds[20];
static int launches_low;
static void tb_sound(int id) { sounds[id]++; }
#include "apps/nightfair/table.h"
static long said, mb, extra, close_;
static void tb_say(const char *s) { said++; mb += !strncmp(s, "ALL", 3); extra += !strncmp(s, "EXTRA", 5); close_ += !strncmp(s, "HAVE", 4); }

static int cmp(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }

/* skill: 0 never flips, 1 flips at random, 2 flips when the ball is in reach */
static int play(int games, int skill, bool verbose)
{
    static uint32_t scores[5000];
    double time = 0;
    long longest = 0;
    int out = 0;
    for (int g = 0; g < games; g++) {
        tb_new_game();
        long steps = 0;
        int hold[2] = { 0, 0 };
        while (tb_ballno && steps < 3600l * TB_HZ) {
            if (steps % TB_STEPS == 0) {
                tb_launch(20 + tb_rand(80));
                for (int s = 0; s < 2; s++) {
                    bool want = false;
                    if (skill == 1)
                        want = hold[s] ? tb_rand(12) != 0 : tb_rand(25) == 0;
                    for (int i = 0; skill == 2 && i < TB_BALLS; i++) {
                        const struct tb_ball *b = &tb_ball[i];
                        int x = b->x >> 16, y = b->y >> 16;
                        int from = tb_flip[s].x, dx = s ? from - x : x - from;
                        want = want || (b->live && b->vy > -TB_SPEED(60) && dx > 14 + tb_rand(12) && dx < 62 && y > 566 && y < 622);
                    }
                    if (want)
                        hold[s] = 8;
                    else if (hold[s])
                        hold[s]--;
                    tb_flipper(s, hold[s] > 0);
                }
                if (skill && tb_rand(2000) == 0)
                    tb_nudge(tb_rand(3) - 1);
            }
            tb_step();
            steps++;
            for (int i = 0; i < TB_BALLS; i++) {
                const struct tb_ball *b = &tb_ball[i];
                if (b->live && (b->x < TB_PX(20) || b->x > TB_PX(420) || b->y < TB_PX(20) || b->y > TB_PX(TB_H + 40)) && !out++)
                    printf("  a ball left the table at %d, %d (v %d %d)\n", b->x >> 16, b->y >> 16, b->vx, b->vy);
            }
        }
        if (tb_ballno) {
            printf("  a game that never ended: ball at %d, %d lane %d\n", tb_ball[0].x >> 16, tb_ball[0].y >> 16, tb_ball[0].lane);
            return 1;
        }
        longest = steps > longest ? steps : longest;
        time += steps;
        scores[g] = tb_score;
    }
    qsort(scores, (size_t)games, sizeof scores[0], cmp);
    if (verbose)
        printf("  player %d: %.0f s a ball, longest game %ld s; scores %u, %u, %u (lowest, middle, best)\n", skill,
               time / games / 3 / TB_HZ, longest / TB_HZ, scores[0], scores[games / 2], scores[games - 1]);
    return out;
}

int main(int argc, char **argv)
{
    bool verbose = argc > 1 && !strcmp(argv[1], "-v");
    int bad = 0;
    for (int a = 0; a < 65536; a += 97)
        if (fabs(ph_sin(a) - 16384 * sin(a * 2 * M_PI / 65536)) > 24)
            bad++;
    for (int64_t v = 1; v < 1ll << 45; v = v * 3 + 1)
        if (llabs(ph_root(v) - (int64_t)sqrt((double)v)) > 1)
            bad++;
    if (bad)
        printf("  the sine or the root is wrong\n");
    tb_setup();
    for (int p = 0; p <= 100; p += 10) {        /* from the plunger: a full pull always gets round */
        tb_new_game();
        tb_launch(p);
        for (int i = 0; i < 4 * TB_HZ && tb_ball[0].lane; i++)
            tb_step();
        launches_low += tb_ball[0].lane;
        if (p >= 60 && tb_ball[0].lane) {
            printf("  a pull of %d did not reach the top\n", p);
            bad++;
        }
    }
    bad += play(40, 0, verbose);
    bad += play(40, 1, verbose);
    memset(sounds, 0, sizeof sounds);
    said = mb = extra = close_ = 0;
    bad += play(40, 2, verbose);
    if (verbose) {
        printf("  weak pulls that fell back: %d of 11; two-ball rides %ld, extra balls %ld, saves %ld; events:", launches_low, mb, extra, close_);
        for (int i = 1; i <= S_KICK; i++)
            printf(" %ld", sounds[i]);
        printf("\n");
    }
    for (int i = 1; i <= S_KICK; i++)
        if (!sounds[i] && i != S_TILT) {
            printf("  nothing ever made sound %d\n", i);
            bad++;
        }
    printf(bad ? "pinball: %d FAILED\n" : "pinball: 120 games played to the end\n", bad);
    return bad != 0;
}
