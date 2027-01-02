/*
 * What Dunfermline Manager shows, made on a PC. With OUT and some presses
 * ("id:arg", or "go" for Continue, "match" to play what is on, "tN" for N
 * ticks) a picture; without, everything there is pressed at random:
 *   dunfermline_look ALL.bin [OUT.ppm [press ...]]
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ksnprintf snprintf
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wformat-truncation"
#include "apps/dunfermline/game.h"
#include "apps/dunfermline/view.h"
static void v_sound(int id) { if (id >= V_SOUNDS) abort(); }
int64_t inflate_zlib(const uint8_t *in, size_t len, uint8_t *out, size_t cap);          /* src/media/inflate.c */
static bool unpack(const uint8_t *from, int len, uint8_t *to, int room) { return inflate_zlib(from, (size_t)len, to, (size_t)room) == room ? true : (puts("a picture is spoilt"), exit(1), false); }

#ifndef MATCHES
#define MATCHES 6
#endif
#define STR(x) STR_(x)
#define STR_(x) #x
int main(int argc, char **argv)
{
    static uint8_t all[1 << 21];
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : 0;
    int n = f ? (int)fread(all, 1, sizeof all, f) : 0;
    if (n < 1000 || !f_data(all + le32(all), n - le32(all)))        /* the letters, then the clubs */
        return puts("no data"), 1;
    letters = all;
    if (argc < 3) {
        srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 5);
        int nav = 0;
        long presses = 0, seasons = 0, times[SCREENS] = { 0 };
        draw_all();
        for (int i = 0; i < (getenv("PRESSES") ? atoi(getenv("PRESSES")) : 6000); i++) {
            if (see.screen == S_LIVE && kicked && !over && rand() % 5)
                for (int k = 0; k < 40; k++)
                    live_tick();
            if (see.screen == S_LIVE && over && rand() % 2)
                act(I_GO, 0);
            draw_all();
            times[see.screen]++;
            if (!nhot)
                return printf("nothing to press on page %d\n", see.screen), 1;
            int h = rand() % nhot, year = W.year;
            if (see.screen < NAVS && !see.deal && rand() % 25 == 0)     /* only some pages have a button at a time */
                act(I_NAV, nav++ % NAVS);
            else if (rand() % 40 == 0 && see.screen < NAVS && !see.deal)
                act(I_GO, 0);
            else if (hot[h].id == I_GO && see.screen < NAVS ? rand() % 9 == 0 : see.screen > S_AFTER || hot[h].id != I_NAV || rand() % 3 == 0)
                act(hot[h].id, hot[h].arg);
            if (see.screen == S_TEAM && f_trouble() && rand() % 3 == 0)
                act(I_SET, 9);
            if (f_trouble() && W.me != FREE && f_nsquad[W.me] < 15)
                f_fill(W.me), f_index();
            seasons += W.year > year, presses++;
        }
        for (int s = 0; s < SCREENS; s++)
            if (!times[s])
                return printf("page %d was never seen\n", s), 1;
        f_seal();
        if (!f_sound())
            return puts("the game is spoilt"), 1;
        /* and a match runs smoothly: nobody jumps, but for a cut or a man coming on, nor does the ball */
        long steps = 0, moves = 0;
        for (int match = 0; match < MATCHES; match++) {
            f_new(20261996u + (unsigned)match, 40, "Alex", "Marshall"), settle();
            see.view = M_PITCH, see.speed = 1;
            while (see.screen != S_LIVE) {
                act(I_GO, 0);
                if (see.screen == S_TEAM)
                    act(I_SET, 9);
            }
            act(I_KICK, 0);
            for (int still = 0; !over; steps++) {
                struct still_ was = field.past[field.npast - 1];
                int cut = field.wipe || field.replay, minute = live.minute, ev = seen_ev;
                live_tick();
                if (see.panel == 2)     /* half-time: they change ends behind it */
                    act(I_TALK, vr(4)), cut = 1;
                still = live.minute == minute && seen_ev == ev ? still + 1 : 0;
                if (still > 900)
                    return printf("match %d stands still at minute %d\n", match, live.minute), 1;
                const struct still_ *q = &field.past[field.npast - 1];
                if (cut || see.panel || field.wipe || field.replay || live.half == SHOOTOUT)
                    continue;
                for (int k = 0; k < 2; k++)     /* nobody in the net, and the ball does not come back out through it */
                    for (int i = 0; i < 16; i++) {
                        int x = q->man[k][i].x / 16, y = q->man[k][i].y / 16;
                        if (q->man[k][i].on && (x < 0 || x > 1000) && y > 438 && y < 562)
                            return printf("man %d of side %d is in the net at step %ld, minute %d (%d, %d)\n", i, k, steps, live.minute, x, y), 1;
                    }
                for (int e = 0; e < 2; e++) {
                    int from = e ? was.bx / 16 - 1000 : -was.bx / 16, to = e ? q->bx / 16 - 1000 : -q->bx / 16, y = (q->by + was.by) / 32;
                    if (from > 2 && to <= 2 && y > 446 && y < 554 && q->bz / 16 < 24)
                        return printf("the ball comes back through the net at step %ld, minute %d\n", steps, live.minute), 1;
                }
                if (far_(q->bx - was.bx, q->by - was.by) / 16 > 90)
                    return printf("the ball jumps at step %ld, minute %d\n", steps, live.minute), 1;
                for (int k = 0; k < 2; k++)
                    for (int i = 0; i < 16; i++)
                        if (q->man[k][i].on && was.man[k][i].on && ++moves && far_(q->man[k][i].x - was.man[k][i].x, q->man[k][i].y - was.man[k][i].y) / 16 > 16)
                            return printf("man %d of side %d jumps at step %ld, minute %d\n", i, k, steps, live.minute), 1;
            }
        }
        printf("dunfermline: %ld steps of " STR(MATCHES) " matches, %ld moves, all smooth\n", steps, moves);
        printf("dunfermline: %ld things pressed, %ld summers\n", presses, seasons);
        return 0;
    }
    int me = 0;
    while (strcmp(club_[me].shortly, "Dunfermline"))
        me++;
    v_seed = 99;
    see.begin_club = me;
    f_new(20261996u, me, "Alex", "Marshall"), settle();
    for (int i = 3; i < argc; i++) {
        int id = 0, arg = 0;
        draw_all();
        if (!strcmp(argv[i], "go"))
            act(I_GO, 0);
        else if (!strcmp(argv[i], "quiet"))
            see.hint_for = 0;
        else if (!strcmp(argv[i], "man"))       /* the page of our third man */
            show_man(f_squad[W.me][2]);
        else if (!strcmp(argv[i], "title"))
            see.screen = S_TITLE;
        else if (!strcmp(argv[i], "match")) {
            while (see.screen != S_LIVE) {
                act(I_GO, 0);
                if (see.screen == S_TEAM)
                    act(I_SET, 9);
            }
            act(I_KICK, 0);
        } else if (!strncmp(argv[i], "weeks", 5)) {
            for (int k = 0; k < atoi(argv[i] + 5) || (see.screen != S_NEWS && see.screen != S_TODAY); k++) {
                act(I_GO, 0);
                if (see.screen == S_LIVE)
                    live_skip();
                if (see.screen == S_TEAM)
                    act(I_SET, 9);
            }
        } else if (!strncmp(argv[i], "press", 5)) {      /* the papers ask that question */
            XT.press = 0, x_question(atoi(argv[i] + 5) % QUESTIONS, f_squad[W.me][3], x_club("Celtic")), see.screen = S_NEWS, see.story = 0;
        } else if (!strncmp(argv[i], "sky", 3)) {        /* that weather, in the match that is on */
            live.weather = (uint8_t)(atoi(argv[i] + 3) % WEATHERS), field_new(&live);
        } else if (!strncmp(argv[i], "until", 5)) {     /* until a move of that kind has reached its end */
            for (int k = 0; k < 9000 && !(field_busy() && field.act[field.at].kind == atoi(argv[i] + 5) && field.t > 2); k++)
                live_tick();
        } else if (argv[i][0] == 't')
            for (int k = 0; k < atoi(argv[i] + 1); k++)
                live_tick();
        else if (sscanf(argv[i], "%d:%d", &id, &arg) == 2)
            act(id, arg);
    }
    draw_all();
    f = fopen(argv[2], "wb");
    fprintf(f, "P6 %d %d 255\n", (int)PW, (int)PH);
    for (int i = 0; i < PW * PH; i++) {
        uint32_t c = ((const uint32_t *)scr)[i];
        fputc(c >> 16 & 255, f), fputc(c >> 8 & 255, f), fputc(c & 255, f);
    }
    fclose(f);
    return 0;
}
