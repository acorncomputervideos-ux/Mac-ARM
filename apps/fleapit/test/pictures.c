/* A film's pictures against those another decoder made of it.
 * pictures film.h264 pictures.yuv helpers */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../h264.h"

static void *grab(size_t n) { return calloc(1, n); }
static struct hv *h;
static volatile int stop;
static void *helper(void *a) { while (!stop) if (!hv_work(h)) sched_yield(); return a; }
static uint8_t *load(const char *p, long *n)
{
    FILE *f = fopen(p, "rb");
    if (!f) exit(2);
    fseek(f, 0, SEEK_END), *n = ftell(f), rewind(f);
    uint8_t *d = calloc(1, (size_t)*n + 64);
    if (fread(d, 1, (size_t)*n, f) != (size_t)*n) exit(2);
    fclose(f);
    return d;
}
struct got { int epoch, poc; uint8_t *d; } *got;
static int ngot, out_of_time;
static int order(const void *a, const void *b) { const struct got *x = a, *y = b; return x->epoch != y->epoch ? x->epoch - y->epoch : x->poc - y->poc; }
static int W, H;
static void collect(void)
{
    for (int i = 0; i < HV_PICS; i++) {
        struct hv_pic *p = hv_any(h, i);
        if (!p->users || p->shown || !hv_ready(p)) continue;
        int st, x, y, aw, ah, m; bool full;
        hv_size(h, &W, &H, &st, &x, &y, &aw, &ah, &m, &full);
        uint8_t *d = malloc((size_t)(W * H * 3 / 2)), *o = d;
        for (int j = 0; j < H; j++, o += W) memcpy(o, p->y + (y + j) * st + x, (size_t)W);
        for (int c = 0; c < 2; c++)
            for (int j = 0; j < H / 2; j++, o += W / 2) memcpy(o, (c ? p->v : p->u) + (y / 2 + j) * (st / 2) + x / 2, (size_t)W / 2);
        out_of_time += p->left_out;
        got = realloc(got, sizeof *got * (size_t)(ngot + 1));
        got[ngot++] = (struct got){ p->epoch, p->poc, d };
        hv_shown(h, p);
    }
}
int main(int argc, char **argv)
{
    long n, rn = 0;
    uint8_t *d = load(argv[1], &n), *ref = strcmp(argv[2], "-") ? load(argv[2], &rn) : NULL;
    int helpers = argc > 3 ? atoi(argv[3]) : 0, bad = 0, pics = 0;
    pthread_t t[8];
    h = hv_new(grab);
    for (int i = 0; i < helpers; i++) pthread_create(&t[i], NULL, helper, NULL);
    uint8_t *au = malloc((size_t)n * 2 + 64);
    int len = 0;
    bool pic = false;
    clock_t c0 = clock();
    for (long i = 0; i <= n;) {
        while (i < n && !(d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1)) i++;
        long s = i + 3, e = s;
        while (e < n && !(d[e] == 0 && d[e + 1] == 0 && (d[e + 2] == 1 || (d[e + 2] == 0 && d[e + 3] == 1)))) e++;
        int k = s < n ? d[s] & 31 : 9;
        bool slice = k == 1 || k == 5;
        if (pic && (!slice || d[s + 1] & 0x80 || i >= n)) {
            int r;
            while ((r = hv_feed(h, au, len, pics)) == HV_FULL) { if (!helpers) while (hv_work(h)) ; collect(); }
            if (r != HV_OK) { if (bad++ < 5) printf("picture %d: %d %s\n", pics, r, hv_why(h)); if (r == HV_NOT) return 1; }
            pics++, len = 0, pic = false;
            if (!helpers) while (hv_work(h)) ;
        }
        if (i >= n) break;
        int l = (int)(e - s);
        au[len++] = (uint8_t)(l >> 24), au[len++] = (uint8_t)(l >> 16), au[len++] = (uint8_t)(l >> 8), au[len++] = (uint8_t)l;
        memcpy(au + len, d + s, (size_t)l), len += l;
        pic |= slice;
        i = e;
    }
    while (hv_busy(h)) if (!helpers) hv_work(h); else sched_yield();
    stop = 1;
    for (int i = 0; i < helpers; i++) pthread_join(t[i], NULL);
    collect();
    double sec = (double)(clock() - c0) / CLOCKS_PER_SEC;
    qsort(got, (size_t)ngot, sizeof *got, order);
    if (!ref) { printf("%d pictures, %d bad, %.2f s\n", ngot, bad, sec); return 0; }
    long fs = W * H * 3 / 2;
    int wrong = 0;
    if (rn / fs != ngot) printf("%ld expected, %d made\n", rn / fs, ngot), bad++;
    for (int i = 0; i < ngot && (i + 1) * fs <= rn; i++) {
        uint8_t *a = got[i].d, *b = ref + i * fs;
        if (!memcmp(a, b, (size_t)fs)) continue;
        if (wrong++ < 3) {
            long k = 0;
            while (a[k] == b[k]) k++;
            if (k < W * H) printf("picture %d: Y %ld,%ld is %d, not %d\n", i, k % W, k / W, a[k], b[k]);
            else { long q = k - W * H; int c = q >= W * H / 4; q %= W * H / 4; printf("picture %d: %c %ld,%ld is %d, not %d\n", i, "UV"[c], q % (W / 2), q / (W / 2), a[k], b[k]); }
        }
    }
    printf("%d pictures, %d wrong, %d bad, %.2f s\n", ngot, wrong, bad, sec);
    return wrong || bad;
}
