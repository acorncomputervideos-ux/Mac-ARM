/* .zip reading (original): test_zip DIR unpacks DIR/N.zip and prints
 * "N path size crc" lines for mk_zip_tests.py to check; then damages it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "media/zip.h"
#include "media/inflate.h"
static int go(const uint8_t *d, uint32_t len, int id)
{
    uint32_t list, k = 0;
    int n = zip_open(d, len, &list);
    struct zip_entry e;
    for (int i = 0; i < n; i++) {
        if (!zip_next(d, len, &list, &e)) { if (id >= 0) printf("%d damaged\n", id); break; }
        for (const char *p = e.path; *p; p++)            /* nothing gets out of its folder */
            if ((p == e.path || p[-1] == '/') && (*p == '/' || (p[0] == '.' && p[1] == '.' && (!p[2] || p[2] == '/')))) { printf("BAD PATH %s\n", e.path); exit(1); }
        if (e.size > 50000000 || !e.path[0]) { if (id >= 0 && !e.path[0]) printf("%d left-out\n", id); continue; }
        uint8_t *o = malloc(e.size + !e.size);
        int r = zip_unpack(d, len, &e, o);
        if (id >= 0) printf("%d %s%s\t%u %08x %d\n", id, e.path, e.dir ? "/" : "", e.size, r ? 0 : crc32_of(0, o, e.size), r);
        k += (uint32_t)r;
        free(o);
    }
    return n;
}
int main(int c, char **v)
{
    (void)c;
    for (int i = 0; ; i++) {
        char p[500];
        snprintf(p, sizeof p, "%s/%d.zip", v[1], i);
        FILE *f = fopen(p, "rb");
        if (!f) break;
        fseek(f, 0, SEEK_END); uint32_t n = (uint32_t)ftell(f); rewind(f);
        uint8_t *d = malloc(n + 1);
        if (fread(d, 1, n, f) != n) return 2;
        fclose(f);
        printf("%d entries %d\n", i, go(d, n, i));
        srand((unsigned)i);
        for (int t = 0; t < 1500; t++) {
            uint32_t m = t % 4 ? n : (uint32_t)rand() % (n + 1), tail = MIN(m, 400u);
            uint8_t *e = malloc(m + !m);
            memcpy(e, d, m);
            for (int k = rand() % 8; k >= 0 && m; k--) e[t % 2 ? (uint32_t)rand() % m : m - 1 - (uint32_t)rand() % tail] = (uint8_t)rand();
            go(e, m, -1);
            free(e);
        }
        free(d);
    }
    return 0;
}
