/* The packets of a film's file, for comparing with another reader's:
 * file film.mp4 [from, in millionths of a second]. With "fuzz N": N seconds of damaged copies. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../reel.h"
static uint8_t *d;
static long n;
static void *pool[4096];
static int np;
static void *grab(size_t k) { return np < 4096 ? pool[np++] = calloc(1, k) : NULL; }
static int rd(int64_t at, void *to, int k) { k = (int)MAX(0, MIN(n - at, k)); memcpy(to, d + at, (size_t)k); return k; }
static long run(int64_t from, bool say, int jumps)
{
    static struct reel r;
    long count = 0;
    np = 0;
    if (!reel_open(&r, n, rd, grab)) { if (say) printf("no: %s\n", r.why); goto out; }
    if (say) fprintf(stderr, "length %lld, %dx%d turned %d, sound %d %s %d Hz, %d cues\n", (long long)r.length, r.w, r.h, r.turn, r.sound, r.a_name, r.a_rate, r.ncue);
    for (int j = 0; j <= jumps; j++) {
        if (from || j) reel_seek(&r, j ? (int64_t)(rand() % 1000) * (r.length / 1000 + 1) : from);
        for (int idle = 0; idle < 2;) {
            idle++;
            for (int w = 0; w < 2; w++) {
                int64_t at; int len;
                if (reel_want(&r, w, &at, &len)) {
                    uint8_t *b = malloc((size_t)len);
                    int got = rd(at, b, len);
                    reel_took(&r, w, at, b, got);
                    free(b), idle = 0;
                }
                struct packet *p;
                while ((p = reel_packet(&r, w))) {
                    unsigned sum = 0;
                    for (uint32_t i = 0; i < p->size; i++) sum = sum * 31 + reel_bytes(&r, w, p)[i];
                    if (say) printf("%d %lld %u\n", w, (long long)p->pts, p->size);
                    count += 1 + (sum == 1234567);
                    reel_used(&r, w), idle = 0;
                }
            }
            if (!say && count > 4000) break;
        }
    }
out:
    while (np) free(pool[--np]);
    return count;
}
int main(int argc, char **argv)
{
    FILE *f = fopen(argv[1], "rb");
    fseek(f, 0, SEEK_END), n = ftell(f), rewind(f);
    d = malloc((size_t)n);
    if (fread(d, 1, (size_t)n, f) != (size_t)n) return 2;
    if (argc > 3) {
        uint8_t *o = malloc((size_t)n);
        long rounds = 0, whole = n, k = 0, head = 0;
        memcpy(o, d, (size_t)n);
        for (long i = 0; i + 4 < n && !head; i++) if (!memcmp(d + i, "moov", 4)) head = i;      /* most of the harm where it matters */
        srand(3);
        for (time_t t = time(0) + atoi(argv[3]); time(0) < t; rounds++) {
            memcpy(d, o, (size_t)whole);
            for (int i = 1 + rand() % 12; i--;) {
                long at = rand() % 4 ? head + rand() % 4000 : ((long)rand() << 16 ^ rand()) % whole;
                if (at < whole) d[at] = rand() % 2 ? (uint8_t)rand() : (uint8_t)(d[at] ^ 1 << rand() % 8);
            }
            n = rand() % 8 ? whole : rand() % whole;
            k += run(0, false, 2);
        }
        printf("%ld damaged films, %ld packets\n", rounds, k);
        return 0;
    }
    run(argc > 2 ? atoll(argv[2]) : 0, true, 0);
    return 0;
}
