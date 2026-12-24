/* Night Fair's pictures on a PC: every state of the table drawn, and nothing
 * outside the screen touched (the sanitisers watch). With a folder, writes some. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void tb_dummy(void);
#include "apps/nightfair/paint.h"
static const char *said;
static void tb_sound(int id) { (void)id; }
static void tb_say(const char *s) { said = s; }
static void tb_dummy(void) { (void)tb_nudge; }
static void out(const char *dir, const char *name)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6\n%d %d\n255\n", LW * 2, LH * 2);
    for (int y = 0; y < LH * 2; y++)
        for (int x = 0; x < LW * 2; x++) {
            uint32_t c = px_rgb(px_scr[y / 2][x / 2], y / 2);
            fputc(c >> 16, f), fputc(c >> 8 & 255, f), fputc(c & 255, f);
        }
    fclose(f);
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : NULL;
    tb_dummy();
    tb_setup();
    paint_table();
    struct show w = { .place = 1, .best = { 1234567, 456700, 98000, 5000, 0 } };
    paint(&w);
    if (dir) out(dir, "wait");
    int frames = 0, bad = 0, lines = 0;
    char all[4000] = "";
    for (int game = 0; game < (dir ? 2 : 12); game++) {
        tb_seed = 991u + (uint32_t)game * 7u;
        tb_new_game();
        for (int t = 0; t < 60 * 60 * 6 && tb_ballno; t++) {
            if (tb_ball[0].lane) tb_launch(40 + tb_rand(60));
            for (int s = 0; s < 2; s++) {
                bool hit = false;
                for (int i = 0; i < TB_BALLS; i++) {
                    int x = tb_ball[i].x >> 16, y = tb_ball[i].y >> 16, dx = s ? tb_flip[1].x - x : x - tb_flip[0].x;
                    hit |= tb_ball[i].live && dx > 14 && dx < 62 && y > 566 && y < 622;
                }
                tb_flipper(s, hit && t % 12 < 8);
            }
            for (int i = 0; i < TB_STEPS; i++) tb_step();
            if (t % 7 && !dir) continue;
            w.age = t, w.wheel = t * 6, w.shown = tb_score, w.pull = t % 101, w.say = t % 300 < 150 ? said : NULL, w.new_words = t & 1, w.demo = t % 5000 > 4800;
            paint(&w), frames++;
            for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) bad += px_scr[y][x] > 31;
            if (said && !strstr(all, said) && strlen(all) + strlen(said) + 2 < sizeof all) {       /* each saying fits its three lines */
                strcat(all, said), strcat(all, "|");
                px = px_scr;
                int q = 0; const char *s = said;
                q = say_wrapped(270, 39, 79, s, 1), bad += q > 3 || !q, lines++;
                for (int i = 0; s[i]; i++) { int gw; bad += s[i] != ' ' && glyph(s[i], &gw) < 0; }
            }
            if (dir && game == 0 && (t == 200 || t == 900 || t == 2000)) { char n[20]; snprintf(n, sizeof n, "t%d", t); out(dir, n); }
        }
    }
    tb_ballno = 2, tb_mult = 4, tb_multi = tb_wheel_lit = true, tb_frenzy = 100, tb_flash = 500, tb_target[0] = tb_target[2] = true, tb_bump[1] = 90, tb_sling[0] = 9, tb_bell = 9, tb_bell_high = 80, tb_spin_left = 0;
    tb_ball[0] = (struct tb_ball){ TB_PX(200), TB_PX(430), 0, 0, true, false, 0 }, tb_ball[1] = (struct tb_ball){ TB_PX(120), TB_PX(330), 0, 0, true, false, 0 };
    w.shown = 1284500, w.say = "JACKPOT  25,000", w.demo = false, w.age = 13, w.pull = 60, tb_flip[0].a = -4500;
    paint(&w);
    if (dir) out(dir, "party");
    w.shown = 4294967295u, w.say = "THE BIG WHEEL IS LIT", paint(&w);
    printf("nightfair_look: %d pictures, %d sayings, %d wrong\n", frames, lines, bad);
    return bad != 0;
}
