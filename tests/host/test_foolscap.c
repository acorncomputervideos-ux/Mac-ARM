/*
 * Foolscap's documents on a PC: editing against a simple model, undo all
 * the way back, lines and pages, rich text there and back, damaged files.
 *   test_foolscap FILE.rtf...    also: these open and are not empty
 *   test_foolscap text IN OUT    IN (RTF) as plain text, for test_foolscap.py
 *   test_foolscap facts IN       what each paragraph of IN is
 *   test_foolscap again IN OUT   IN read and written again
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#pragma GCC diagnostic ignored "-Wunused-function"
#include "apps/foolscap/doc.h"

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 20) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)
static int wide(int look, int c)
{
    int s = fs_sizes[look >> 3 & 7];
    return (c == 'i' || c == 'l' || c == ' ' ? s / 3 : c == 'W' ? s : s / 2) + ((look & FL_BOLD) != 0);
}
static void tall(int look, int *a, int *d) { int s = fs_sizes[look >> 3 & 7]; *a = s, *d = s / 4 + 1; }
static char file[8 << 20], file2[8 << 20];
static struct fs_run keep(void)
{
    struct fs_run r = { malloc((size_t)fs.n), malloc((size_t)fs.n * 2), malloc((size_t)fs.n * 2), fs.n };
    memcpy(r.t, fs.t, (size_t)fs.n), memcpy(r.l, fs.l, (size_t)fs.n * 2), memcpy(r.p, fs.p, (size_t)fs.n * 2);
    return r;
}
static bool same(const struct fs_run *a, const struct fs_run *b)
{
    if (a->n != b->n || memcmp(a->t, b->t, (size_t)a->n) || memcmp(a->l, b->l, (size_t)a->n * 2))
        return false;
    for (int i = 0; i < a->n; i++)
        if (a->t[i] == '\n' && a->p[i] != b->p[i])
            return false;
    return true;
}
static void let(struct fs_run *r) { free(r->t), free(r->l), free(r->p); }
static void type(int at, const char *s, int look, int para, int kind)
{
    int n = (int)strlen(s);
    for (int i = 0; i < n; i++)
        fs_spare.t[i] = s[i], fs_spare.l[i] = (uint16_t)look, fs_spare.p[i] = (uint16_t)para;
    CHECK(fs_put(at, 0, &fs_spare, n, kind), "typed");
}
static void anything(int n)             /* random words in fs_spare */
{
    for (int i = 0; i < n; i++) {
        int k = rand() % 40;
        fs_spare.t[i] = (char)(k < 6 ? ' ' : k == 6 ? '\n' : k == 7 ? '\t' : k == 8 ? "\\{}-"[rand() % 4] : k == 9 ? 128 + rand() % 128 : "ilWabcde"[rand() % 8]);
        fs_spare.l[i] = (uint16_t)(i && rand() % 9 ? fs_spare.l[i - 1] : rand() & 0x7fff);
        if ((fs_spare.l[i] & FL_FONT) >= FF_N)
            fs_spare.l[i] &= (uint16_t)~FL_FONT;
        int p = rand() & 0x3fff;
        if ((p & FP_LIST) == FP_LIST)
            p &= ~FP_LIST;
        if ((p & FP_SPACING) == FP_SPACING)
            p &= ~FP_SPACING;
        if ((p & FP_STYLE) >> 10 >= FS_STYLES)
            p &= ~FP_STYLE;
        fs_spare.p[i] = (uint16_t)p;
    }
}
static void laid_out(void)              /* what must be so of any layout */
{
    fs_layout();
    CHECK(fs_nlines && fs_lines[0].from == 0 && fs_lines[0].page == 0, "begins at the beginning");
    for (int k = 0; k < fs_nlines; k++) {
        const struct fs_line *l = &fs_lines[k], *m = l + 1;
        int p = fs.p[fs_end(l->from)], to = fs_to(k);
        CHECK(to > l->from, "a line has something in it");
        for (int i = l->from; i < to - 1; i++)
            CHECK(fs.t[i] != '\n', "a new line after '\\n'");
        CHECK(l->w <= fs_avail(p) || to - l->from == 1 || fs.t[l->from + 1] == '\n' || fs.t[l->from + 1] == ' ', "line %d too wide: %d of %d", k, l->w, fs_avail(p));
        CHECK(l->y >= fs_page.margin && (l->y + l->asc < fs_page.h - fs_page.margin || l->y == fs_page.margin), "on the paper: %d", l->y);
        if (k + 1 < fs_nlines)
            CHECK(m->page == l->page ? m->y >= l->y + l->h : m->page == l->page + 1, "line %d after line %d", k + 1, k);
        int x = l->x;
        for (int i = l->from; i < to; i++) {
            int at = fs_along(k, i, 0);
            CHECK(at >= x && fs_line_of(i) == k, "left to right");
            x = at;
            if (i < to - 1)
                CHECK(fs_along(k, -1, at) == i || fs_along(k, i + 1, 0) - at < 2, "found again");
        }
        if (fs_extra(k)) {
            int e = to;
            while (e > l->from && fs.t[e - 1] == ' ')
                e--;
            CHECK(fs_along(k, e, 0) == fs_left(p) + fs_avail(p) || e == to, "reaches the edge");
        }
    }
    CHECK(fs_pages == fs_lines[fs_nlines - 1].page + 1, "pages");
}
static void load(const char *name)
{
    FILE *f = fopen(name, "rb");
    int n = f ? (int)fread(file, 1, sizeof file, f) : 0;
    if (f)
        fclose(f);
    fs_new();
    fs_page.numbers = false;
    if (!fs_read_rtf(file, n)) {
        printf("%s: not RTF\n", name);
        exit(1);
    }
    fs_whole();
}
static void store(const char *name, int n)
{
    FILE *f = fopen(name, "wb");
    if (!f || n < 0 || fwrite(file2, 1, (size_t)n, f) != (size_t)n || fclose(f))
        exit(1);
}
int main(int argc, char **argv)
{
    fs_width = wide, fs_height = tall;
    if (argc == 4 && !strcmp(argv[1], "text")) {
        load(argv[2]);
        store(argv[3], fs_write_text(file2, sizeof file2, 0, fs.n));
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "again")) {
        load(argv[2]);
        store(argv[3], fs_write_rtf(file2, sizeof file2, 0, fs.n, true));
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "facts")) {
        load(argv[2]);
        printf("%d %d %d %d\n", fs_page.w, fs_page.h, fs_page.margin, fs_page.numbers);
        for (int i = 0; i < fs.n; i = fs_end(i) + 1) {
            int p = fs.p[fs_end(i)];
            printf("%d %d %d %d %d %d %d|", p & 3, p >> 2 & 3, p >> 4 & 3, p >> 6 & 7, p >> 9 & 1, p >> 10 & 7, p >> 13);
            for (int k = i; k < fs_end(i); k++)
                printf("%s%x,", k == i || fs.l[k] != fs.l[k - 1] ? "/" : "", k == i || fs.l[k] != fs.l[k - 1] ? fs.l[k] : (uint8_t)fs.t[k]);
            puts("");
        }
        return 0;
    }
    for (int i = 1; i < argc; i++) {
        load(argv[i]);
        CHECK(fs.n > 50, "%s has something in it", argv[i]);
        laid_out();
    }
    int a, b;
    srand(11);
    fs_new();
    type(0, "Hello", 0x10, 0, 1), type(5, " there", 0x10, 0, 1);
    CHECK(fs_nrec == 1 && fs.n == 12, "typing is one change");
    fs_put(10, 1, &fs_spare, 0, 2), fs_put(9, 1, &fs_spare, 0, 2);
    CHECK(fs_nrec == 2 && !memcmp(fs.t, "Hello the\n", 10), "rubbing out is another");
    CHECK(fs_undo(-1, &a, &b) && !memcmp(fs.t, "Hello there\n", 12) && a == 9 && b == 11, "back");
    CHECK(fs_undo(-1, &a, &b) && fs.n == 1 && !fs_undo(-1, &a, &b) && fs_undo(1, &a, &b) && fs.n == 12, "and forward");
    CHECK(!fs_put(3, 9, &fs_spare, 0, 0) && !fs_put(0, 13, &fs_spare, 0, 0), "the last end stays");
    fs_new(), type(0, "A title\nWords\n", 0x10, 0, 0);
    fs_paras(0, 3, FP_STYLE | FP_ALIGN, FS_TITLE << 10 | 1, 0, 0x65);
    CHECK((fs.p[7] >> 10 & 7) == FS_TITLE && !(fs.p[13] & FP_STYLE) && fs.l[7] == 0x65 && fs.l[8] == 0x10, "one paragraph changed");
    fs_cut(7, 8, 2);
    CHECK(!memcmp(fs.t, "A titleWords\n", 13) && (fs.p[12] >> 10 & 7) == FS_TITLE, "joined, the first's kind stays");
    fs_new(), type(0, "\nWords\n", 0x10, FS_QUOTE << 10, 0), fs.p[0] = FS_TITLE << 10, fs_cut(0, 1, 2);
    CHECK((fs.p[5] >> 10 & 7) == FS_QUOTE, "joined to an empty one, the second's stays");
    fs_new(), type(0, "The cat, the CAT and the caf\x8e; don't concat\xd5" "enate", 0x10, 0, 0);
    CHECK(fs_find("cat", 0) == 4 && fs_find("cat", 5) == 13 && fs_find("CAF\x83", 0) == 25 && fs_find("dog", 0) < 0 && fs_find("don\xd5t", 0) == 31, "found");
    CHECK(fs_words(0, fs.n) == 9, "%d words", fs_words(0, fs.n));
    CHECK(fs_replace_all("cat", "kitten") == 3 && !memcmp(fs.t, "The kitten, the kitten and", 26) && fs_replace_all("kitten", "") == 3 && !memcmp(fs.t, "The , the  and", 14), "replaced");
    CHECK(fs_undo(-1, &a, &b) && fs_undo(-1, &a, &b) && !memcmp(fs.t, "The cat, the CAT", 16), "and back");
    /* numbers */
    fs_new(), type(0, "a\nb\nc\nd\ne\nf\n", 0x10, FP_NUMBERS, 0);
    fs.p[5] |= 1 << 6, fs.p[7] = 0;
    fs_layout();
    CHECK(fs_lines[0].num == 1 && fs_lines[1].num == 2 && fs_lines[2].num == 1 && fs_lines[3].num == 0 && fs_lines[4].num == 1 && fs_lines[5].num == 2, "numbered");
    /* a heading at the foot of a page goes over with what it heads */
    for (int n = 30; n < 60; n++) {
        fs_new();
        for (int i = 0; i < n; i++)
            type(0, "x\n", 0x10, 0, 0);
        fs_paras(2 * (n - 2), 2 * (n - 2), FP_STYLE, FS_HEADING << 10, 0, -1);
        fs_layout();
        CHECK(fs_lines[n - 2].page == fs_lines[n - 1].page, "a heading alone at the foot, %d", n);
        laid_out();
    }
    /* a lot of random changes, checked by going back over all of them */
    for (int round = 0; round < 60; round++) {
        struct fs_run was[41];
        int kept = 0;
        fs_new();
        for (int i = 0; i < 40; i++) {
            was[kept++] = keep();
            int at = rand() % fs.n, to = at + rand() % (fs.n - at + 1), n = rand() % 120;
            fs_seal();
            switch (rand() % 5) {
            case 0: fs_cut(at, MIN(to, at + 50), 2); break;
            case 1: fs_look(at, to, FL_SIZE | FL_BOLD, (rand() % 8) << 3); break;
            case 2: fs_paras(at, MIN(to, fs.n - 1), FP_ALIGN | FP_LIST, rand() % 4 | (rand() % 3) << 4, rand() % 3 - 1, rand() % 2 ? -1 : 0x20); break;
            default: anything(n), fs_put(at, 0, &fs_spare, n, 0);
            }
            CHECK(fs.t[fs.n - 1] == '\n', "ends with an end");
        }
        laid_out();
        struct fs_run end = keep();
        for (int i = 0; i < 40 && fs_undo(-1, &a, &b); i++)
            CHECK(a >= 0 && a <= b && b < fs.n, "a place in it");
        CHECK(same(&fs, &was[0]), "all undone");
        while (fs_undo(1, &a, &b))
            ;
        CHECK(same(&fs, &end), "all done again");
        /* there and back as rich text */
        int k = fs_write_rtf(file, sizeof file, 0, fs.n, true);
        struct { int w, h, margin; bool numbers; } pg = { fs_page.w, fs_page.h, fs_page.margin, fs_page.numbers };
        fs_new();
        CHECK(k > 0 && fs_read_rtf(file, k) == 1, "read again");
        fs_whole();
        CHECK(fs_page.w == pg.w && fs_page.h == pg.h && fs_page.margin == pg.margin && fs_page.numbers == pg.numbers, "its paper");
        CHECK(same(&fs, &end), "rich text there and back, round %d: %d and %d", round, fs.n, end.n);
        for (int i = 0; i < fs.n && fs.n == end.n && bad && bad < 4; i++)
            if (fs.t[i] != end.t[i] || fs.l[i] != end.l[i] || (fs.t[i] == '\n' && fs.p[i] != end.p[i])) {
                printf("  at %d: %02x %04x %04x, was %02x %04x %04x\n", i, (uint8_t)fs.t[i], fs.l[i], fs.p[i], (uint8_t)end.t[i], end.l[i], end.p[i]);
                break;
            }
        for (int i = 0; i < 60; i++) {  /* damaged */
            memcpy(file2, file, (size_t)k);
            for (int j = rand() % 20; j >= 0; j--)
                file2[6 + rand() % (k - 6)] = "{}\\\\09'ulsa *-"[rand() % 14];
            if (fs_read_rtf(file2, i % 4 ? k : rand() % k))
                checks++;
        }
        while (kept)
            let(&was[--kept]);
        let(&end);
    }
    /* a full one: refused at the limit, and undo gives up the oldest */
    fs_new();
    while (fs.n + 5000 <= FS_MAX) {
        anything(5000);
        CHECK(fs_put(rand() % fs.n, 0, &fs_spare, 5000, 0) && fs_used() <= FS_POOL, "filled");
    }
    anything(5000);
    CHECK(!fs_put(0, 0, &fs_spare, 5000, 0), "full");
    for (int i = 0; i < 5; i++)
        CHECK(fs_look(0, fs.n, FL_BOLD, i & 1 ? FL_BOLD : 0) && fs_nrec >= 1 && fs_used() <= FS_POOL, "all of it changed: %d kept", fs_nrec);
    laid_out();
    CHECK(fs_replace_all("a", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") == -1, "no room");
    fs_new();
    memset(file, '\n', FS_MAX);
    CHECK(fs_read_text(file, FS_MAX - 1, 0x3d, 0), "all ends");
    fs_whole(), laid_out();
    /* plain words */
    const char *u = "\xef\xbb\xbf" "caf\xc3\xa9 \xe2\x80\x9cyes\xe2\x80\x9d\r\nnext\rlast";
    fs_read_text(u, (int)strlen(u), 0x10, 0), fs_whole();
    CHECK(fs.n == 21 && !memcmp(fs.t, "caf\x8e \xd2yes\xd3\nnext\nlast\n", 21), "UTF-8 read: %d", fs.n);
    a = fs_write_text(file, 100, 0, fs.n);
    CHECK(a == 26 && !memcmp(file, "caf\xc3\xa9 \xe2\x80\x9cyes\xe2\x80\x9d\nnext\nlast\n", 26), "and written: %d", a);
    fs_read_text("caf\x8e", 4, 0x10, 0);
    CHECK(fs_spare.n == 4 && fs_spare.t[3] == (char)0x8e, "Mac Roman read");
    printf("foolscap: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
