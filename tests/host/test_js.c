/* Runs JavaScript through the browser's engine and prints what it says:
 *     test_js file.js...            each in an engine of its own
 *     test_js -small n file.js      with n KB of memory
 *     test_js -fuzz seed n file.js...   the files, broken up at random: nothing may crash */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "js.h"

static bool quiet;
static uint64_t clock_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
}
static double date_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    return (double)t.tv_sec * 1000 + (double)t.tv_nsec / 1e6;
}
static void say(void *ctx, const char *s, int n)
{
    if (!quiet)
        printf("%.*s\n", n, s);
}
static char *slurp(const char *path, int *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    *n = (int)ftell(f);
    rewind(f);
    char *t = malloc((size_t)*n + 1);
    *n = (int)fread(t, 1, (size_t)*n, f);
    t[*n] = 0;
    fclose(f);
    return t;
}
static bool run(const char *src, int n, const char *name, size_t size, int ms, size_t stack)
{
    void *m = aligned_alloc(16, size);
    js *J = js_new(m, size);
    bool ok = false;
    if (J) {
        char *exact = malloc((size_t)n);        /* so that reading past its end is seen */
        memcpy(exact, src, (size_t)n);
        js_stack(J, stack);
        js_report(J, say, NULL);
        js_set_date(J, date_ms, 0);
        js_limits(J, clock_us, ms);
        ok = js_eval(J, exact, n, name);
        while (js_jobs(J) && !js_stuck(J))
            ;
        if (!quiet && getenv("JS_USED"))
            fprintf(stderr, "%s: %zu KB\n", name, js_used(J) / 1024);
        free(exact);
    }
    free(m);
    return ok;
}
static uint64_t seed;
static uint32_t rnd(uint32_t n)
{
    seed ^= seed << 13, seed ^= seed >> 7, seed ^= seed << 17;
    return (uint32_t)((seed * 0x2545f4914f6cdd1dull >> 32) % n);
}
int main(int argc, char **argv)
{
    size_t size = 24 << 20;
    int i = 1, n, fuzz = 0;
    for (; i < argc && argv[i][0] == '-'; i++)
        if (!strcmp(argv[i], "-small"))
            size = (size_t)atoi(argv[++i]) << 10;
        else if (!strcmp(argv[i], "-fuzz"))
            seed = (uint64_t)atoi(argv[++i]) * 7919 + 1, fuzz = atoi(argv[++i]), quiet = !getenv("FUZZ_SAY");
    if (!fuzz) {
        bool ok = true;
        for (; i < argc; i++) {
            char *s = slurp(argv[i], &n);
            const char *name = strrchr(argv[i], '/');
            ok &= run(s, n, name ? name + 1 : argv[i], size, 60000, 1 << 20);
            free(s);
        }
        return !ok;
    }
    int files = argc - i;
    char *src[64];
    int len[64];
    for (int k = 0; k < files; k++)
        src[k] = slurp(argv[i + k], &len[k]);
    static const char *const bits[] = { "(", ")", "{", "}", "[", "]", ";", ",", "=>", "=", "...", "`", "${", "/", "'", "\"", "\\", "yield ", "await ", "async ", "function*", "class ", "super", "this", "new ", "?.", "?\?=", "**", "#x", "get ", "static ", "for(", "of ", "in ", "let ", "const ", "return ", "break ", "continue ", "a:", "0", "1e999", "-1", "null", "undefined", ".length=", "delete ", "try{", "catch{", "finally{", "switch(", "case ", "default:", "//", "/*", "\xe2\x80\xa8", "\xff", "arguments" };
    for (int k = 0; k < fuzz; k++) {
        int a = (int)rnd((uint32_t)files), at = (int)rnd((uint32_t)len[a]), most = 200 + (int)rnd(6000);
        while (at > 0 && src[a][at - 1] != '\n')        /* whole lines, mostly */
            at--;
        int m = len[a] - at < most ? len[a] - at : most;
        char *t = malloc((size_t)m * 2 + 4096);
        memcpy(t, src[a] + at, (size_t)m);
        for (int e = (int)rnd(6); e > 0 && m; e--) {
            int p = (int)rnd((uint32_t)m), q = (int)rnd(30);
            switch (rnd(4)) {
            case 0:             /* take some out */
                q = q > m - p ? m - p : q;
                memmove(t + p, t + p + q, (size_t)(m - p - q)), m -= q;
                break;
            case 1: {           /* put something in */
                const char *b = bits[rnd(sizeof bits / sizeof *bits)];
                int l = (int)strlen(b);
                memmove(t + p + l, t + p, (size_t)(m - p)), memcpy(t + p, b, (size_t)l), m += l;
                break;
            }
            case 2:             /* some of it again, somewhere else */
                q = q * 4 > m - p ? m - p : q * 4;
                if (m + q < most * 2) {
                    int w = (int)rnd((uint32_t)m);
                    char c[200];
                    memcpy(c, t + p, (size_t)q);
                    memmove(t + w + q, t + w, (size_t)(m - w)), memcpy(t + w, c, (size_t)q), m += q;
                }
                break;
            default:
                t[p] = (char)rnd(256);
            }
        }
        if (getenv("FUZZ_KEEP")) {
            FILE *f = fopen(getenv("FUZZ_KEEP"), "wb");
            fwrite(t, 1, (size_t)m, f);
            fclose(f);
        }
        run(t, m, "fuzz", (size_t)(3 + rnd(6)) << 20, 40, 40000 + rnd(60000));
        free(t);
    }
    for (int k = 0; k < files; k++)
        free(src[k]);
    printf("%d broken scripts, none of them trouble\n", fuzz);
    return 0;
}
