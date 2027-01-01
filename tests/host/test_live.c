/* Navigator's live pages: pages with scripts, as the browser would run
 * them. usage: test_live [-html] [-fuzz seed n] page.html ...
 * A page prints with console.log; at the end, with -html, the page as it
 * is laid out is printed. Files it asks for come from the page's folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "js.h"
#include "live.h"
#define BROWSER_HOST 1
#include "core.h"

static int char_ref_(const char *s, size_t n, uint32_t *cp);
#include "core.c"
static int char_ref_(const char *s, size_t n, uint32_t *cp) { return char_ref(s, n, cp); }

static char dir[1000];
static uint64_t now_us = 1000000;
static uint64_t clock_(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000; }
static int64_t now_ms_(void) { return 1700000000000 + (int64_t)(now_us / 1000); }
static bool quiet;
static void say(void *c, const char *t, int n) { (void)c; if (!quiet) printf("%.*s\n", n, t); }
struct want { int id; char url[500], method[20], head[2000], body[5000]; struct want *next; };
static struct want *wants;
static void ask(void *c, int id, const char *url, const char *method, const char *head, const char *body, int n, bool script)
{
    (void)c, (void)script;
    struct want *w = calloc(1, sizeof *w), **at = &wants;
    w->id = id;
    snprintf(w->url, sizeof w->url, "%s", url), snprintf(w->method, sizeof w->method, "%s", method), snprintf(w->head, sizeof w->head, "%s", head), snprintf(w->body, sizeof w->body, "%.*s", n, body ? body : "");
    while (*at)
        at = &(*at)->next;
    *at = w;
}
static void drop(void *c, int id) { (void)c; for (struct want **w = &wants; *w; w = &(*w)->next) if ((*w)->id == id) { struct want *x = *w; *w = x->next; free(x); return; } }
static void go(void *c, int how, const char *url, const char *post, const char *type) { (void)c; if (!quiet) printf("[go %d %s%s%s %s]\n", how, url, post ? " post " : "", post ? post : "", type ? type : ""); }
static void address(void *c, const char *url, bool push) { (void)c; if (!quiet) printf("[address %s %d]\n", url, push); }
static void scroll_(void *c, int y) { (void)c; if (!quiet) printf("[scroll %d]\n", y); }
static void focus(void *c, int32_t at) { (void)c; if (!quiet) printf("[focus %s]\n", at >= 0 ? "yes" : "no"); }
static bool dialog(void *c, int kind, const char *w, char *a, int cap) { (void)c, (void)cap; if (!quiet) printf("[dialog %d %s %s]\n", kind, w, a); return kind != LIVE_CONFIRM; }
static char stored[3][80000];
static int words(void *c, int what, const char *in, char *out, int cap)
{
    (void)c;
    if (what == LIVE_AGENT)
        return snprintf(out, (size_t)cap, "NinefoldNavigator/4.0");
    if (what == LIVE_COOKIES)
        return snprintf(out, (size_t)cap, "%s", stored[2]);
    if (what == LIVE_SET_COOKIE)
        snprintf(stored[2], sizeof stored[2], "%s", in);
    if (what == LIVE_STORE)
        return snprintf(out, (size_t)cap, "%s", stored[*in == 's']);
    if (what == LIVE_SET_STORE)
        snprintf(stored[*in == 's'], sizeof stored[0], "%s", in + 1);
    return 0;
}
static struct live *L;
static bool box(void *c, uint32_t a, uint32_t b, int32_t *r) { (void)c; r[0] = 10, r[1] = (int32_t)a, r[2] = 100, r[3] = (int32_t)(b - a); return true; }
static void view(void *c, int32_t *v) { (void)c; v[0] = 800, v[1] = 600, v[2] = 0, v[3] = 800, v[4] = 2000, v[5] = 1024, v[6] = 768; }
static void lay_out_(void *c) { (void)c; size_t n; live_html(L, &n); }

static char *load(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = (size_t)ftell(f);
    rewind(f);
    char *s = malloc(*n + 1);
    *n = fread(s, 1, *n, f);
    s[*n] = 0;
    fclose(f);
    return s;
}
static uint32_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; return rs ^= rs << 5; }

static int32_t find(const char *what)           /* where that is in the page's HTML */
{
    size_t n;
    const char *h = live_html(L, &n);
    size_t k = strlen(what);
    for (size_t i = 0; h && i + k <= n; i++)
        if (!memcmp(h + i, what, k))
            return (int32_t)i;
    return -1;
}
static void answer(void)
{
    struct want *w = wants;
    wants = w->next;
    char path[1600];
    const char *name = strrchr(w->url, '/');
    snprintf(path, sizeof path, "%s/%s", dir, name ? name + 1 : w->url);
    char *q = strpbrk(path, "?#");
    if (q)
        *q = 0;
    size_t n = 0;
    char *b = load(path, &n);
    char echo[8000];
    if (strstr(w->url, "/echo"))
        n = (size_t)snprintf(echo, sizeof echo, "%s %s\n%s%s", w->method, w->url, w->head, w->body), b = strdup(echo);
    const char *h = b ? "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nX-Test: yes\r\n" : "HTTP/1.1 404 Not Found\r\n";
    if (strstr(w->url, "/dead"))
        live_reply(L, w->id, 0, w->url, "", 0, "", 0);
    else
        live_reply(L, w->id, b ? 200 : 404, w->url, h, (int)strlen(h), b ? b : "", n);
    free(b), free(w);
}
static void run(const char *html, size_t n, bool show)
{
    size_t size = 24u << 20;
    void *m = aligned_alloc(16, size);
    struct live_api a = { .clock = clock_, .now_ms = now_ms_, .char_ref = char_ref_, .say = say, .ask = ask, .drop = drop, .go = go, .address = address, .scroll = scroll_, .focus = focus, .dialog = dialog,
                          .words = words, .box = box, .view = view, .lay_out = lay_out_ };
    L = live_new(m, size, &a, "https://example.test/dir/page.html?x=1#top", html, n, false, 400000);
    if (!L) {
        printf("no room\n");
        exit(1);
    }
    uint64_t t0 = clock_();
    live_start(L);
    int idle = 0;
    for (int i = 0; i < 4000 && idle < 3; i++) {
        int ms = live_step(L);
        if (live_stuck(L)) {
            say(NULL, "[stuck]", 7);
            break;
        }
        if (wants)
            answer();
        else if (ms < 0)
            idle++;
        now_us += ms > 0 ? (uint64_t)ms * 1000 : 1000;
    }
    /* what the page asks the reader to do: <!--do: click TEXT; type TEXT~words; key TEXT~c --> */
    const char *d = strstr(html, "<!--do:");
    while (d && *d && strncmp(d, "-->", 3) && !live_stuck(L)) {
        d = strchr(d, ' ');
        char verb[20] = "", what[200] = "", val[200] = "";
        if (!d || sscanf(d, " %19[a-z] %199[^;~\n]~%199[^;\n]", verb, what, val) < 2)
            break;
        int32_t at = find(what);
        if (!strcmp(verb, "click") && !live_mouse(L, "mousedown", at, 5, 5, 0, 0) && !live_mouse(L, "mouseup", at, 5, 5, 0, 0))
            printf("click %s: %d\n", what, live_mouse(L, "click", at, 5, 5, 0, 0));
        else if (!strcmp(verb, "move"))
            live_mouse(L, "mousemove", at, 5, 5, 0, 0);
        else if (!strcmp(verb, "type"))
            live_focus(L, at, true), live_typed(L, at, val, false, 0), live_settled(L, at), live_focus(L, at, false);
        else if (!strcmp(verb, "pick"))
            live_typed(L, at, "", atoi(val) != 0, atoi(val)), live_settled(L, at);
        else if (!strcmp(verb, "key"))
            printf("key %s: %d\n", what, live_key(L, "keydown", at, val[0], 0));
        else if (!strcmp(verb, "submit"))
            live_submit(L, at, true);
        for (int i = 0; i < 50; i++) {
            live_step(L);
            if (wants)
                answer();
            now_us += 20000;
        }
        d = strchr(d + 1, ';');
    }
    size_t k;
    const char *h = live_html(L, &k);
    if (show && h)
        printf("%.*s\n", (int)k, h);
    if (getenv("LIVE_TIME"))
        fprintf(stderr, "%.1f ms, %zu KB, %d errors, %zu letters\n", (double)(clock_() - t0) / 1000, k / 1024, live_errors(L), live_words(L));
    while (wants)
        drop(NULL, wants->id);
    free(m);
}
int main(int argc, char **argv)
{
    bool show = false;
    int fuzz = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-html")) {
            show = true;
            continue;
        }
        if (!strcmp(argv[i], "-fuzz")) {
            rs = (uint32_t)atoi(argv[++i]), fuzz = atoi(argv[++i]);
            quiet = true;
            continue;
        }
        size_t n;
        char *h = load(argv[i], &n);
        if (!h)
            return 1;
        snprintf(dir, sizeof dir, "%s", argv[i]);
        char *s = strrchr(dir, '/');
        if (s)
            *s = 0;
        else
            strcpy(dir, ".");
        for (int k = 0; k < fuzz; k++) {
            char *c = malloc(n + 1);
            size_t m = n;
            memcpy(c, h, n + 1);
            for (uint32_t t = 1 + rnd() % 8; t--;) {
                static const char junk[] = "<>/!-\"'= &;\0{}()";
                size_t at = rnd() % m;
                if (rnd() % 3)
                    c[at] = junk[rnd() % (sizeof junk - 1)];
                else if (rnd() % 2)
                    c[at] = (char)rnd();
                else {
                    size_t len = rnd() % 40, to = rnd() % m;
                    len = MIN(len, m - at), len = MIN(len, m - to);
                    memmove(c + to, c + at, len);
                }
            }
            char *e = memmem(c, m, "<!--do:", 7);
            if (e)
                m = (size_t)(e - c), c[m] = 0;
            for (size_t z = 0; z < m; z++)
                if (!c[z])
                    c[z] = ' ';
            run(c, m, false);
            free(c);
        }
        if (!fuzz)
            run(h, n, show);
        free(h);
    }
    return 0;
}
