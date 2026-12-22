/*
 * apps/browser/fetch.h over this machine's sockets:
 *   test_fetch URL ROOTS NOW HTTPS-PORT [POST]    (test_fetch.py runs it)
 * Prints: state|status|url|type|bytes|sum|cut|title
 */
#include "tests/host/sockets.h"
#include "apps/browser/core.c"
#include "apps/browser/cookies.c"
#include "apps/browser/fetch.h"

static int64_t fetch_now(void) { return now; }

static struct fetch f;
static uint32_t sum, most;
static int heads;
static bool headed(struct fetch *g) { (void)g; heads++; return true; }
static bool take(struct fetch *g, const char *d, int n)
{
    for (int i = 0; i < n; i++)
        sum = sum * 31 + (uint8_t)d[i];
    return !most || g->got < most;
}

int main(int argc, char **argv)
{
    static uint8_t roots[4096];
    if (argc < 5)
        return 2;
    FILE *r = fopen(argv[2], "rb");
    tls_extra_roots = roots;
    tls_extra_roots_size = r ? (uint32_t)fread(roots, 1, sizeof roots, r) : 0;
    if (r)
        fclose(r);
    now = atoll(argv[3]);
    claude_port = (uint16_t)atoi(argv[4]);
    most = strstr(argv[1], "enough") ? 5000 : 0;
    f.conn = -1;
    f.headed = headed;
    f.take = take;
    fetch_ready(&f, argv[1], argc > 5 && argv[5][0] ? argv[5] : NULL, "text/html");
    if (argc > 6) {                             /* a part of a page from this host */
        strcpy(f.from, argv[6]);
        f.part = true;
    }
    fetch_ask(&f);
    uint32_t t0 = TickCount();
    while (F_BUSY(&f) && (int32_t)(TickCount() - t0) < 20 * 60) {
        fetch_step(&f);
        usleep(100);
    }
    printf("%d|%d|%s|%s|%u|%u|%d|%s", f.state, f.h.status, f.url, f.h.ctype, f.got, sum, f.cut, f.title);
    return F_BUSY(&f) || opened != shut || f.conn != -1 || heads > 1;
}
