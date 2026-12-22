/* Host test of Paintbox's painting (original code). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#include "apps/paintbox/core.h"
static int fails;
#define OK(c, ...) do { if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint32_t *temp;
static int32_t *todo;
static bool mask_clear(void) { for (int i = 0; i < MAXPX; i++) if (mask[i]) return false; return true; }
static uint32_t sum(void)
{
    uint32_t h = (uint32_t)(dw * 4099 + dh);
    for (int i = 0; i < dw * dh; i++) h = (h ^ doc[i]) * 16777619u;
    return h;
}
static void fresh(int w, int h) { dw = w; dh = h; for (int i = 0; i < w * h; i++) doc[i] = 0xffffff; nsteps = done = 0; }
static int rnd(int n) { return rand() % n; }

int main(void)
{
    doc = malloc(MAXPX * 4); was = malloc(MAXPX * 4); mask = calloc(MAXPX, 1); pool = malloc(POOL * 4u); temp = malloc(MAXPX * 4); todo = malloc(MAXPX * 4);
    fresh(200, 150);
    /* a round brush: as much ink as a disc and a bar have */
    static const int sizes[] = { 1, 2, 5, 12, 40 };
    for (int i = 0; i < 5; i++) {
        int s = sizes[i];
        work_begin();
        sweep(ROUND, s, 60 * 16 + 8, 60 * 16 + 8, 100 * 16 + 8, 90 * 16 + 8);
        double a = 0, want = 3.14159265 / 4 * s * s + 50 * s;
        for (int k = 0; k < dw * dh; k++) a += mask[k] / 255.0;
        OK(a > want * 0.94 - 1 && a < want * 1.06 + 2, "a brush of %d made %.1f, not %.1f", s, a, want);
        /* joints between pieces of a stroke do not show */
        uint8_t *m1 = malloc((size_t)(dw * dh));
        memcpy(m1, mask, (size_t)(dw * dh));
        for (int k = 0; k < 10; k++)
            sweep(ROUND, s, 60 * 16 + 8 + k * 64, 60 * 16 + 8 + k * 48, 60 * 16 + 72 + k * 64, 60 * 16 + 56 + k * 48);
        int most = 0;
        for (int k = 0; k < dw * dh; k++) most = MAX(most, abs(m1[k] - mask[k]));
        OK(most <= 20, "joints show: %d", most);
        free(m1);
        work_again();
        work_end("x");
        OK(mask_clear() && !nsteps, "nothing was painted, yet something is left");
    }
    /* flood: only inside a closed ring */
    fresh(200, 150);
    work_begin();
    for (int i = 0; i < 4; i++) {
        static const int c[5][2] = { { 50, 30 }, { 150, 30 }, { 150, 120 }, { 50, 120 }, { 50, 30 } };
        sweep(ROUND, 5, c[i][0] * 16, c[i][1] * 16, c[i + 1][0] * 16, c[i + 1][1] * 16);
    }
    work_show(touched, 256, SOLID, 0, 0, touched, false);
    work_end("ring");
    work_begin();
    struct box f = flood(100, 70, 32, todo);
    work_show(f, 256, SOLID, 0xff0000, 0, f, false);
    work_end("fill");
    OK(doc[70 * dw + 100] == 0xff0000 && doc[5 * dw + 5] == 0xffffff && doc[70 * dw + 40] == 0xffffff, "the fill got out, or stayed away");
    OK(mask_clear(), "the mask was left dirty");
    OK(done == 2, "%d steps", done);
    undo(); OK(doc[70 * dw + 100] == 0xffffff && doc[30 * dw + 100] == 0, "undo of the fill");
    undo(); OK(doc[30 * dw + 100] == 0xffffff, "undo of the ring");
    redo(); redo(); OK(doc[70 * dw + 100] == 0xff0000, "both again");
    /* and inside a smooth ring no pale rim is left: every pixel is some mix of the ring and the fill */
    int pale = 0;
    for (int i = 0; i < dw * dh; i++) if (i / dw > 32 && i / dw < 118 && i % dw > 52 && i % dw < 148 && (doc[i] & 0xff) > 80) pale++;
    OK(!pale, "%d pale pixels", pale);
    flood(-3, 4, 0, todo);
    clear_mask(all_of_it());
    /* turns come back to where they started */
    for (int i = 0; i < 200 * 150; i++) doc[i] = (uint32_t)rnd(1 << 24);
    uint32_t h0 = sum();
    for (int k = 0; k < 4; k++) { int w = dw, h = dh; turn_pixels(TURN_RIGHT, doc, was, w, h); become(h, w, "turn"); if (!k) OK(dw == 150 && dh == 200, "turned size"); }
    OK(sum() == h0, "four quarter turns");
    turn_pixels(TURN_RIGHT, doc, was, dw, dh); turn_pixels(TURN_LEFT, was, temp, dh, dw);
    OK(!memcmp(temp, doc, (size_t)(dw * dh) * 4), "right then left");
    effect(FX_INVERT, doc, dw, dh, dw, temp); effect(FX_INVERT, doc, dw, dh, dw, temp); OK(sum() == h0, "inverted twice");
    /* anything at random, remembered, then all undone and done again (with the edges of the picture) */
    for (int round = 0; round < 12; round++) {
        srand((unsigned)round);
        fresh(round == 0 ? 1 : round == 1 ? MAXW : 1 + rnd(400), round == 0 ? 1 : round == 1 ? MAXH : 1 + rnd(300));
        static uint32_t held[128 * 128];
        int n = 0;
        while (n < (round == 1 ? 25 : 150)) {
            int what = rnd(12);
            if (what < 8) {
                work_begin();
                struct box b = { 0, 0, 0, 0 };
                int x = rnd(dw + 60) - 30, y = rnd(dh + 60) - 30, x2 = x + rnd(120) - 60, y2 = y + rnd(120) - 60, s = 1 + rnd(64);
                if (what < 6) b = sweep(what, s, x * 16 + rnd(16), y * 16 + rnd(16), x2 * 16, y2 * 16);
                else if (what == 6) b = flood(x, y, rnd(64), todo);
                else smudge(held, s, x * 16, y * 16, x2 * 16, y2 * 16, true);
                if (what < 7) work_show(b, brush_alpha(what), rnd(NPATTERNS), (uint32_t)rnd(1 << 24), (uint32_t)rnd(1 << 24), b, rnd(2));
                if (rnd(8) == 0) work_again();
                work_end("x");
            } else if (what < 10) {
                work_begin();
                touch(all_of_it());
                effect(1 + rnd(12), doc, dw, dh, dw, temp);
                work_end("effect");
            } else if (what == 10 && dw <= MAXH) {
                turn_pixels(TURN_LEFT, doc, was, dw, dh);
                become(dh, dw, "turn");
            } else if (what == 11) {
                resize_doc(1 + rnd(MIN(MAXW, dw * 2)), 1 + rnd(MIN(MAXH, dh * 2)), rnd(40) - 20, rnd(40) - 20, 0x123456, "size");
            }
            n++;
            /* the picture after each step there still is, by its place counted from the end */
            static uint32_t trail[MAXUNDO + 1];
            if (n % 25 == 0) {
                int d = done;
                trail[d] = sum();
                for (int i = d; i > 0; i--) { undo(); trail[i - 1] = sum(); }
                OK(undo().x1 == 0, "undone too far");
                for (int i = 1; i <= d; i++) { redo(); OK(sum() == trail[i], "round %d: step %d of %d came back different", round, i, d); if (fails) return 1; }
                int back = rnd(d + 1);
                for (int i = 0; i < back; i++) undo();
            }
            OK(mask_clear(), "the mask was left dirty by %d", what);
            if (fails) return 1;
        }
        OK(dw >= 1 && dh >= 1 && dw <= MAXW && dh <= MAXH, "size");
    }
    printf("paintbox: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
