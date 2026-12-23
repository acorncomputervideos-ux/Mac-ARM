#pragma once
/*
 * Foolscap's documents (0.95; original code; docs/FOOLSCAP.md), knowing
 * nothing of the Toolbox: the words with a look each, paragraphs, undo,
 * lines and pages, and rich text files (RTF, from Microsoft's published
 * "Rich Text Format Specification"). tests/host/test_foolscap.c runs it.
 *
 * Characters are Mac Roman. A paragraph ends with '\n', and what is so of
 * the whole paragraph is kept with that; the document always ends with one.
 */
#include "apps/common/letters.h"

enum { FS_MAX = 200000, FS_POOL = 3 << 20, FS_RECS = 2000, FS_TAB = 36, FS_LIST = 24 };
/* a character's look */
enum { FL_FONT = 7, FL_SIZE = 7 << 3, FL_BOLD = 64, FL_ITALIC = 128, FL_UNDER = 256, FL_STRIKE = 512, FL_COLOUR = 7 << 10, FL_MARK = 3 << 13 };
enum { FF_SERIF, FF_BOOK, FF_GROTESQUE, FF_SANS, FF_TYPEWRITER, FF_MONO, FF_N };
/* a paragraph's */
enum { FP_ALIGN = 3, FP_SPACING = 3 << 2, FP_LIST = 3 << 4, FP_BULLETS = 1 << 4, FP_NUMBERS = 2 << 4, FP_INDENT = 7 << 6, FP_NEWPAGE = 1 << 9,
       FP_STYLE = 7 << 10, FP_GAP = 1 << 13 };
enum { FS_BODY, FS_TITLE, FS_HEADING, FS_SUBHEADING, FS_QUOTE, FS_STYLES };
static const uint8_t fs_sizes[8] = { 9, 10, 12, 14, 18, 24, 30, 36 };
static const uint32_t fs_inks[8] = { 0x000000, 0xb02020, 0xc06010, 0x207a38, 0x2048b8, 0x7030a0, 0x707078, 0xc02880 };
static const uint32_t fs_marks[4] = { 0xffffff, 0xfff27a, 0xb6f2b0, 0xffc4dc };
#define FS_LOOK(font, size) ((font) | (size) << 3)
static const uint16_t fs_style_look[FS_STYLES] = { FS_LOOK(FF_SERIF, 2), FS_LOOK(FF_GROTESQUE, 5) | FL_BOLD, FS_LOOK(FF_GROTESQUE, 4) | FL_BOLD,
                                                   FS_LOOK(FF_GROTESQUE, 3) | FL_BOLD, FS_LOOK(FF_SERIF, 2) | FL_ITALIC };
static const uint16_t fs_style_para[FS_STYLES] = { FP_GAP, 1 | FP_GAP | FS_TITLE << 10, FP_GAP | FS_HEADING << 10, FP_GAP | FS_SUBHEADING << 10,
                                                   FP_GAP | FS_QUOTE << 10 | 1 << 6 };

struct fs_run { char *t; uint16_t *l, *p; int n; };     /* p counts only where t is '\n' */
static char fs_t0[FS_MAX + 1], fs_t1[FS_MAX + 1];
static uint16_t fs_l0[FS_MAX + 1], fs_l1[FS_MAX + 1], fs_p0[FS_MAX + 1], fs_p1[FS_MAX + 1];
static struct fs_run fs = { fs_t0, fs_l0, fs_p0, 0 };   /* the document */
static struct fs_run fs_spare = { fs_t1, fs_l1, fs_p1, 0 };     /* for what is going in */
static struct { int w, h, margin; bool numbers; } fs_page = { 595, 842, 72, true };

/* ---- changing it, and changing it back ---- */
static uint8_t fs_pool[FS_POOL];        /* for each change what went, then what came, 5 bytes a character */
static struct fs_rec { int at, cut, n, from; } fs_rec[FS_RECS];
static int fs_nrec, fs_now, fs_kind;    /* fs_kind: the last change was 1 typing, 2 rubbing out */
static bool fs_forgot;                  /* the last change was too large to keep */

static void fs_seal(void) { fs_kind = 0; }
static void fs_save(uint8_t *o, const struct fs_run *r, int at, int n)
{
    for (int i = at; i < at + n; i++, o += 5)
        o[0] = (uint8_t)r->t[i], o[1] = (uint8_t)r->l[i], o[2] = (uint8_t)(r->l[i] >> 8), o[3] = (uint8_t)r->p[i], o[4] = (uint8_t)(r->p[i] >> 8);
}
static void fs_gap(int at, int cut, int n)      /* n places at `at` for the cut that were there */
{
    size_t tail = (size_t)(fs.n - at - cut);
    memmove(fs.t + at + n, fs.t + at + cut, tail);
    memmove(fs.l + at + n, fs.l + at + cut, tail * 2);
    memmove(fs.p + at + n, fs.p + at + cut, tail * 2);
    fs.n += n - cut;
}
static void fs_swap(int at, int cut, const uint8_t *in, int n)
{
    fs_gap(at, cut, n);
    for (int i = at; i < at + n; i++, in += 5)
        fs.t[i] = (char)in[0], fs.l[i] = (uint16_t)(in[1] | in[2] << 8), fs.p[i] = (uint16_t)(in[3] | in[4] << 8);
}
static int fs_used(void) { return fs_nrec ? fs_rec[fs_nrec - 1].from + 5 * (fs_rec[fs_nrec - 1].cut + fs_rec[fs_nrec - 1].n) : 0; }
/* Puts the first n of `r` in place of `cut` characters. False, and nothing
 * changed: too long, or the last paragraph would have lost its end. */
static bool fs_put(int at, int cut, const struct fs_run *r, int n, int kind)
{
    if (at < 0 || cut < 0 || at + cut > fs.n || fs.n - cut + n > FS_MAX || (at + cut == fs.n && (n ? r->t[n - 1] : at ? fs.t[at - 1] : 0) != '\n'))
        return false;
    int need = 5 * (cut + n);
    struct fs_rec *last = fs_nrec ? &fs_rec[fs_nrec - 1] : NULL;
    fs_forgot = false;
    if (fs_now == fs_nrec && kind && kind == fs_kind && last && fs_used() + need <= FS_POOL &&
        (kind == 1 ? !cut && at == last->at + last->n : !n && !last->n && at + cut == last->at)) {
        uint8_t *p = fs_pool + last->from;
        if (kind == 1) {
            fs_save(fs_pool + fs_used(), r, 0, n);
            last->n += n;
        } else {
            memmove(p + need, p, (size_t)last->cut * 5);
            fs_save(p, &fs, at, cut);
            last->cut += cut;
            last->at = at;
        }
    } else {
        fs_nrec = fs_now;
        if (need > FS_POOL) {
            fs_nrec = 0;
            fs_forgot = true;
        } else {
            int k = 0;
            while (k < fs_nrec && (fs_nrec - k >= FS_RECS || fs_used() - fs_rec[k].from + need > FS_POOL))
                k++;                    /* the oldest are let go */
            if (k == fs_nrec) {
                fs_nrec = 0;
            } else if (k) {
                int off = fs_rec[k].from;
                memmove(fs_pool, fs_pool + off, (size_t)(fs_used() - off));
                for (int i = k; i < fs_nrec; i++)
                    fs_rec[i - k] = fs_rec[i], fs_rec[i - k].from -= off;
                fs_nrec -= k;
            }
            int from = fs_used();
            fs_save(fs_pool + from, &fs, at, cut);
            fs_save(fs_pool + from + 5 * cut, r, 0, n);
            fs_rec[fs_nrec++] = (struct fs_rec){ at, cut, n, from };
        }
        fs_now = fs_nrec;
    }
    fs_kind = kind;
    fs_gap(at, cut, n);
    memcpy(fs.t + at, r->t, (size_t)n);
    memcpy(fs.l + at, r->l, (size_t)n * 2);
    memcpy(fs.p + at, r->p, (size_t)n * 2);
    return true;
}
#include "apps/foolscap/shots.h"
static bool fs_can(int way) { return way < 0 ? fs_now > 0 : fs_now < fs_nrec; }
static bool fs_undo(int way, int *a, int *b)    /* -1 back, 1 forward; *a to *b is what came */
{
    if (!fs_can(way))
        return false;
    const struct fs_rec *r = &fs_rec[way < 0 ? --fs_now : fs_now++];
    const uint8_t *p = fs_pool + r->from;
    if (way < 0)
        fs_swap(r->at, r->n, p, r->cut);
    else
        fs_swap(r->at, r->cut, p + 5 * r->cut, r->n);
    *a = r->at;
    *b = MIN(r->at + (way < 0 ? r->cut : r->n), fs.n - 1);
    *a = MIN(*a, *b);
    fs_seal();
    return true;
}
static void fs_new(void)
{
    fs.n = 1;
    fs.t[0] = '\n';
    fs.l[0] = fs_style_look[FS_BODY];
    fs.p[0] = fs_style_para[FS_BODY];
    fs_nrec = fs_now = fs_kind = 0;
    fs_page.w = 595, fs_page.h = 842, fs_page.margin = 72, fs_page.numbers = true;
}
static int fs_start(int i)              /* of the paragraph */
{
    while (i > 0 && fs.t[i - 1] != '\n')
        i--;
    return i;
}
static int fs_end(int i)                /* its '\n' */
{
    while (fs.t[i] != '\n')
        i++;
    return i;
}
static void fs_take(int at, int n)      /* a copy of part of the document in fs_spare */
{
    memcpy(fs_spare.t, fs.t + at, (size_t)n);
    memcpy(fs_spare.l, fs.l + at, (size_t)n * 2);
    memcpy(fs_spare.p, fs.p + at, (size_t)n * 2);
    fs_spare.n = n;
}
/* Takes out a to b. When two paragraphs join, the first one's kind stays,
 * unless nothing is left of it. */
static bool fs_cut(int a, int b, int kind)
{
    b = MIN(b, fs.n - 1);
    if (a >= b)
        return false;
    bool joins = false;
    for (int i = a; i < b && !joins; i++)
        joins = fs.t[i] == '\n';
    if (!joins || a == 0 || fs.t[a - 1] == '\n')
        return fs_put(a, b - a, &fs_spare, 0, joins ? 0 : kind);
    int e = fs_end(b), p = fs.p[fs_end(a)];
    fs_take(b, e + 1 - b);
    fs_spare.p[e - b] = (uint16_t)p;
    return fs_put(a, e + 1 - a, &fs_spare, e + 1 - b, 0);
}
static bool fs_look(int a, int b, int mask, int look)   /* changes characters' looks */
{
    b = MIN(b, fs.n);
    fs_take(a, b - a);
    for (int i = 0; i < b - a; i++)
        fs_spare.l[i] = (uint16_t)((fs_spare.l[i] & ~mask) | look);
    return a < b && fs_put(a, b - a, &fs_spare, b - a, 0);
}
/* The paragraphs a to b touch: mask and p change them; more: levels of
 * indent to add; look: -1, or all their characters' new look. */
static bool fs_paras(int a, int b, int mask, int p, int more, int look)
{
    a = fs_start(a);
    if (b > a && fs.t[b - 1] == '\n')
        b--;                            /* up to the start of a paragraph isn't in it */
    b = fs_end(b) + 1;
    fs_take(a, b - a);
    for (int i = 0; i < b - a; i++) {
        if (look >= 0)
            fs_spare.l[i] = (uint16_t)look;
        if (fs_spare.t[i] == '\n') {
            int q = (fs_spare.p[i] & ~mask) | p, in = MIN(MAX((q >> 6 & 7) + more, 0), 7);
            fs_spare.p[i] = (uint16_t)((q & ~FP_INDENT) | in << 6);
        }
    }
    return fs_put(a, b - a, &fs_spare, b - a, 0);
}

/* ---- finding ---- */
static int fs_low(int c)                /* small letters, the accented ones too */
{
    static const uint8_t up[] = { 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0xcb, 0xcc, 0xcd, 0xce, 0xaf, 0xae };
    static const uint8_t low[] = { 0x8a, 0x8c, 0x8d, 0x8e, 0x96, 0x9a, 0x9f, 0x88, 0x8b, 0x9b, 0xcf, 0xbf, 0xbe };
    c &= 255;
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    if (c == 0xd4 || c == 0xd5)         /* a curly quote is found by a straight one */
        return '\'';
    if (c == 0xd2 || c == 0xd3)
        return '"';
    for (unsigned i = 0; c >= 0x80 && i < sizeof up; i++)
        if (up[i] == c)
            return low[i];
    return c;
}
static bool fs_here(const char *s, int n, int i)
{
    if (i + n > fs.n - 1)
        return false;
    for (int k = 0; k < n; k++)
        if (fs_low(fs.t[i + k]) != fs_low(s[k]))
            return false;
    return true;
}
static int fs_find(const char *s, int from)     /* round again from the top; -1: nowhere */
{
    int n = (int)strlen(s);
    for (int k = 0; n && k < fs.n; k++)
        if (fs_here(s, n, (from + k) % fs.n))
            return (from + k) % fs.n;
    return -1;
}
static int fs_replace_all(const char *s, const char *with)      /* how many; -1: too long */
{
    int n = (int)strlen(s), m = (int)strlen(with), first = -1, last = 0, count = 0, o = 0;
    for (int i = 0; n && i < fs.n;) {
        if (!fs_here(s, n, i)) {
            i++;
            continue;
        }
        first = first < 0 ? i : first;
        last = i += n;
        count++;
    }
    if (!count)
        return 0;
    if (fs.n + (int64_t)count * (m - n) > FS_MAX)
        return -1;
    for (int i = first; i < last;) {
        if (fs_here(s, n, i)) {
            for (int k = 0; k < m; k++)
                fs_spare.t[o] = with[k], fs_spare.l[o] = fs.l[i], fs_spare.p[o] = 0, o++;
            i += n;
        } else {
            fs_spare.t[o] = fs.t[i], fs_spare.l[o] = fs.l[i], fs_spare.p[o] = fs.p[i], o++, i++;
        }
    }
    return fs_put(first, last - first, &fs_spare, o, 0) ? count : -1;
}
static bool fs_letter(int c)
{
    c &= 255;
    return (c >= '0' && c <= '9') || (fs_low(c) >= 'a' && fs_low(c) <= 'z') || c == '\'' || c == 0xd5 || (c >= 0x80 && c <= 0x9f) || c == 0xa7 ||
           c == 0xae || c == 0xaf || c == 0xbe || c == 0xbf || (c >= 0xcb && c <= 0xcf) || (c >= 0xd8 && c <= 0xd9) || (c >= 0xde && c <= 0xdf) || c >= 0xe5;
}
static int fs_words(int a, int b)
{
    int n = 0;
    for (int i = a; i < b; i++) {
        bool in = fs_letter(fs.t[i]) && fs.t[i] != '\'' && fs.t[i] != (char)0xd5;
        n += in && (i == a || (!fs_letter(fs.t[i - 1]) && fs.t[i - 1] != '-') || ((fs.t[i - 1] == '\'' || fs.t[i - 1] == (char)0xd5) && (i - 1 == a || !fs_letter(fs.t[i - 2]))));
    }
    return n;
}

/* ---- lines and pages ---- */
struct fs_line { int from; int16_t page, y, x, w; uint16_t gaps, num; int16_t asc, h; };
static struct fs_line fs_lines[FS_MAX + 1];
static int fs_nlines, fs_pages;
static int (*fs_width)(int look, int c);                        /* the program says how wide a character is */
static void (*fs_height)(int look, int *asc, int *desc);        /* and how tall its font */

static int fs_left(int p) { return (p >> 6 & 7) * FS_TAB + (p & FP_LIST ? FS_LIST : 0); }
static int fs_avail(int p) { return fs_page.w - 2 * fs_page.margin - fs_left(p) - ((p & FP_STYLE) >> 10 == FS_QUOTE ? FS_TAB : 0); }
/* The size of the picture that character i is, in a paragraph of kind p: never larger than the page allows. */
static void fs_shown(int i, int p, int *w, int *h)
{
    const struct fs_use *u = fs_use_at(i);
    int most = fs_avail(p), tall = fs_page.h - 2 * fs_page.margin;
    *w = u ? u->w : 16, *h = u ? u->h : 16;
    if (*w > most)
        *h = MAX(*h * most / *w, 1), *w = most;
    if (*h > tall)
        *w = MAX(*w * tall / *h, 1), *h = tall;
}
static int fs_step(int p, int x, int i)
{
    if (fs.t[i] == FS_PIC) {
        int w, h;
        fs_shown(i, p, &w, &h);
        return w;
    }
    return fs.t[i] == '\t' ? FS_TAB - (fs_left(p) + x) % FS_TAB : fs_width(fs.l[i], (uint8_t)fs.t[i]);
}
static int fs_to(int k) { return k + 1 < fs_nlines ? fs_lines[k + 1].from : fs.n; }
static int fs_extra(int k)              /* to share between the gaps of a line filled out to both edges */
{
    const struct fs_line *l = &fs_lines[k];
    int p = fs.p[fs_end(l->from)];
    return (p & FP_ALIGN) == 3 && l->gaps && fs.t[fs_to(k) - 1] != '\n' ? fs_avail(p) - l->w : 0;
}
static void fs_layout(void)
{
    int bottom = fs_page.h - fs_page.margin, y = fs_page.margin, page = 0, count[8] = { 0 }, before = -1;
    fs_nlines = 0;
    for (int i = 0; i < fs.n;) {
        int end = fs_end(i), p = fs.p[end], left = fs_left(p), avail = fs_avail(p), in = p >> 6 & 7, first = fs_nlines, style = (p & FP_STYLE) >> 10;
        if ((p & FP_NEWPAGE) && y > fs_page.margin)
            page++, y = fs_page.margin;
        else if ((style == FS_HEADING || style == FS_SUBHEADING) && y > fs_page.margin)
            y += 8;
        if (!(p & FP_LIST))
            memset(count, 0, sizeof count);
        else if ((p & FP_LIST) == FP_NUMBERS)
            count[in]++;
        for (int k = in + 1; k < 8; k++)
            count[k] = 0;
        while (i <= end) {
            int x = 0, vis = 0, brk = -1, at_brk = 0, q, gaps = 0, w, next, asc = 0, desc = 0, words;
            for (q = i; q < end; q++) {
                int c = (uint8_t)fs.t[q], cw = fs_step(p, x, q);
                if (c == ' ') {
                    x += cw;
                    brk = q + 1, at_brk = vis;
                    continue;
                }
                if (c == FS_PIC && x)
                    brk = q, at_brk = vis;
                if (x + cw > avail && q > i)
                    break;
                vis = x += cw;
                if (c == '-' || c == FS_PIC || c == '\t' || c == 0xd0 || c == 0xd1)
                    brk = q + 1, at_brk = vis;
            }
            if (q == end)
                next = end + 1, w = vis;
            else if (brk > i)
                next = brk, w = at_brk;
            else
                next = q, w = vis;
            int seen = next;            /* past the last that shows */
            while (seen > i && (fs.t[seen - 1] == ' ' || fs.t[seen - 1] == '\n'))
                seen--;
            int pic = -1;
            for (int k = i, was = -1; k < next; k++) {
                if (fs.l[k] != was && (fs.t[k] != '\n' || k == i)) {
                    int a, d;
                    fs_height(was = fs.l[k], &a, &d);
                    asc = MAX(asc, a), desc = MAX(desc, d);
                }
                if (fs.t[k] == FS_PIC)
                    pic = k;
                if (k < seen)
                    gaps = fs.t[k] == '\t' ? 0 : gaps + (fs.t[k] == ' ');
            }
            words = asc + desc;
            for (int k = i; k <= pic; k++)      /* pictures stand on the line the letters stand on */
                if (fs.t[k] == FS_PIC) {
                    int pw, ph;
                    fs_shown(k, p, &pw, &ph);
                    asc = MAX(asc, ph);
                    if (pic == i && next >= end)
                        desc = 0;               /* alone: nothing hangs below */
                }
            int h = asc + desc, sp = (p & FP_SPACING) >> 2;
            h += sp == 1 ? words / 2 : sp == 2 ? words : 0;
            if (y + asc + desc > bottom && y > fs_page.margin) {
                page++, y = fs_page.margin;
                if (fs_nlines == first && before >= 0 && fs_lines[before].y > fs_page.margin && fs_lines[before].page == page - 1)
                    for (int k = before; k < first; k++) {      /* a heading goes with what it heads */
                        fs_lines[k].page = (int16_t)page;
                        fs_lines[k].y = (int16_t)y;
                        y += fs_lines[k].h + (k == first - 1 ? 8 : 0);
                    }
            }
            int al = p & FP_ALIGN;
            bool top = fs_nlines == first;
            fs_lines[fs_nlines++] = (struct fs_line){ i, (int16_t)page, (int16_t)y, (int16_t)(left + (al == 1 ? (avail - w) / 2 : al == 2 ? avail - w : 0)),
                (int16_t)w, (uint16_t)gaps, (uint16_t)(top && (p & FP_LIST) == FP_NUMBERS ? count[in] : 0), (int16_t)asc, (int16_t)h };
            y += h;
            i = next;
        }
        if (p & FP_GAP)
            y += 8;
        before = style == FS_HEADING || style == FS_SUBHEADING ? first : -1;
    }
    fs_pages = page + 1;
}
static int fs_line_of(int pos)
{
    int a = 0, b = fs_nlines - 1;
    while (a < b) {
        int m = (a + b + 1) / 2;
        if (fs_lines[m].from <= pos)
            a = m;
        else
            b = m - 1;
    }
    return a;
}
/* Along line k: how far from the margin character `pos` is, or, if pos is -1, which
 * character's edge is nearest to x. */
static int fs_along(int k, int pos, int x)
{
    const struct fs_line *l = &fs_lines[k];
    int to = fs_to(k), extra = fs_extra(k), at = l->x, gap = 0, p = fs.p[fs_end(l->from)], natural = 0, tab = l->from;
    for (int i = l->from; extra && i < to; i++)
        if (fs.t[i] == '\t')
            tab = i + 1;                /* only what follows the last tab is spread out */
    for (int i = l->from; i < to; i++) {
        if (i == pos)
            return at;
        int w = fs_step(p, natural, i);
        natural += w;
        if (fs.t[i] == ' ' && i >= tab && gap < l->gaps && extra)
            w += extra * (gap + 1) / l->gaps - extra * gap / l->gaps, gap++;
        if (pos < 0 && (x < at + w / 2 || i == to - 1))
            return i;
        at += w;
    }
    return pos < 0 ? to - 1 : at;
}
static int fs_x(int pos) { return fs_along(fs_line_of(pos), pos, 0); }
static int fs_hit(int page, int x, int y)       /* x from the left margin, y from the page's top */
{
    int a = 0, b = fs_nlines - 1;
    while (a < b) {
        int m = (a + b + 1) / 2;
        if (fs_lines[m].page < page || (fs_lines[m].page == page && fs_lines[m].y <= y))
            a = m;
        else
            b = m - 1;
    }
    if (fs_lines[a].page < page && a + 1 < fs_nlines)
        a++;                            /* in the top margin */
    return fs_along(a, -1, x);
}

/* ---- rich text, out ---- */
static const char *const fs_fonts[FF_N] = { "froman Times New Roman", "froman Georgia", "fswiss Arial", "fswiss Verdana", "fmodern Courier New", "fmodern Consolas" };
struct fs_out { char *s; int n, cap; };
static void fs_ch(struct fs_out *o, char c)
{
    if (o->n < o->cap)
        o->s[o->n] = c;
    o->n++;
}
static void fs_say(struct fs_out *o, const char *s)
{
    while (*s)
        fs_ch(o, *s++);
}
static void fs_num(struct fs_out *o, const char *word, int v)
{
    char t[12];
    int k = 0;
    fs_say(o, word);
    if (v < 0)
        fs_ch(o, '-'), v = -v;
    do
        t[k++] = (char)('0' + v % 10);
    while (v /= 10);
    while (k)
        fs_ch(o, t[--k]);
}
static void fs_write_shot(struct fs_out *o, const struct fs_use *u)
{
    const struct fs_file *f = &fs_files[u->file];
    fs_say(o, f->jpeg ? "{\\pict\\jpegblip" : "{\\pict\\pngblip");
    fs_num(o, "\\picw", f->w), fs_num(o, "\\pich", f->h);
    fs_num(o, "\\picwgoal", u->w * 20), fs_num(o, "\\pichgoal", u->h * 20);
    for (int i = 0; i < f->len; i++) {
        uint8_t b = fs_art[f->at + i];
        if (i % 64 == 0)
            fs_ch(o, '\n');
        fs_ch(o, "0123456789abcdef"[b >> 4]), fs_ch(o, "0123456789abcdef"[b & 15]);
    }
    fs_ch(o, '}');
}
/* a to b as RTF; its length, or -1: more than cap. `whole`: the paper too. */
static int fs_write_rtf(char *s, int cap, int a, int b, bool whole)
{
    struct fs_out o = { s, 0, cap };
    int runs = 0, run = 0;
    bool in = false;
    fs_say(&o, "{\\rtf1\\ansi\\ansicpg1252\\deff0\\uc1\n{\\fonttbl");
    for (int i = 0; i < FF_N; i++)
        fs_num(&o, "{\\f", i), fs_ch(&o, '\\'), fs_say(&o, fs_fonts[i]), fs_say(&o, ";}");
    fs_say(&o, "}\n{\\colortbl;");
    for (int i = 1; i < 8 + 3; i++) {
        uint32_t c = i < 8 ? fs_inks[i] : fs_marks[i - 7];
        fs_num(&o, "\\red", c >> 16 & 255), fs_num(&o, "\\green", c >> 8 & 255), fs_num(&o, "\\blue", c & 255), fs_ch(&o, ';');
    }
    fs_say(&o, "}\n{\\stylesheet{\\s0 Normal;}{\\s1 Title;}{\\s2\\outlinelevel0 heading 1;}{\\s3\\outlinelevel1 heading 2;}{\\s4 Quote;}}\n");
    /* each run of numbered paragraphs is a list of its own, so that it starts at 1 */
    for (int i = a; i < b; i++)
        if (fs.t[i] == '\n') {
            bool num = (fs.p[i] & FP_LIST) == FP_NUMBERS;
            runs += num && !in;
            in = num || (in && (fs.p[i] & FP_LIST));
        }
    fs_say(&o, "{\\*\\listtable");
    for (int i = 0; i <= runs; i++) {
        fs_num(&o, "{\\list\\listtemplateid", i + 1);
        for (int k = 0; k < 8; k++) {
            fs_say(&o, i ? "{\\listlevel\\levelnfc0\\levelstartat1\\levelfollow0{\\leveltext\\'02\\'0" : "{\\listlevel\\levelnfc23\\levelstartat1\\levelfollow0{\\leveltext\\'01\\u8226 ?;}{\\levelnumbers;}");
            if (i)
                fs_ch(&o, (char)('0' + k)), fs_say(&o, ".;}{\\levelnumbers\\'01;}");
            fs_num(&o, "\\fi-360\\li", (k * FS_TAB + FS_LIST) * 20), fs_ch(&o, '}');
        }
        fs_num(&o, "\\listid", i + 1), fs_ch(&o, '}');
    }
    fs_say(&o, "}\n{\\*\\listoverridetable");
    for (int i = 0; i <= runs; i++)
        fs_num(&o, "{\\listoverride\\listid", i + 1), fs_num(&o, "\\listoverridecount0\\ls", i + 1), fs_ch(&o, '}');
    fs_say(&o, "}\n");
    if (whole) {
        fs_num(&o, "\\paperw", fs_page.w == 595 ? 11906 : 12240), fs_num(&o, "\\paperh", fs_page.w == 595 ? 16838 : 15840);
        static const char *const edge[] = { "\\margl", "\\margr", "\\margt", "\\margb" };
        for (int i = 0; i < 4; i++)
            fs_num(&o, edge[i], fs_page.margin * 20);
        fs_say(&o, "\\deftab720\n");
        if (fs_page.numbers)
            fs_say(&o, "{\\footer\\pard\\qc\\f0\\fs20\\chpgn\\par}\n");
    }
    in = false;
    int number = 0, was = 0;            /* the look so far, after \plain */
    for (int i = a; i < b; i++) {
        if (i == a || fs.t[i - 1] == '\n') {            /* a paragraph */
            int e = MIN(fs_end(i), fs.n - 1), p = fs.p[e], style = (p & FP_STYLE) >> 10, list = p & FP_LIST, sp = (p & FP_SPACING) >> 2;
            bool num = list == FP_NUMBERS;
            run += num && !in;
            number = num && in ? number + 1 : 1;
            in = num || (in && list);
            fs_say(&o, "\\pard\\plain");
            was = -1;
            if (style)
                fs_num(&o, "\\s", style);
            if (style == FS_HEADING || style == FS_SUBHEADING)
                fs_num(&o, "\\keepn\\outlinelevel", style - FS_HEADING);
            fs_say(&o, (p & FP_ALIGN) == 1 ? "\\qc" : (p & FP_ALIGN) == 2 ? "\\qr" : (p & FP_ALIGN) == 3 ? "\\qj" : "\\ql");
            if (fs_left(p))
                fs_num(&o, "\\li", fs_left(p) * 20);
            if (style == FS_QUOTE)
                fs_num(&o, "\\ri", FS_TAB * 20);
            if (list)
                fs_num(&o, "\\fi-360\\ls", num ? run + 1 : 1), fs_num(&o, "\\ilvl", p >> 6 & 7);
            if (sp)
                fs_num(&o, "\\sl", sp == 1 ? 360 : 480), fs_say(&o, "\\slmult1");
            if (p & FP_GAP)
                fs_say(&o, "\\sa160");
            if (p & FP_NEWPAGE)
                fs_say(&o, "\\pagebb");
            if (num)
                fs_num(&o, "{\\listtext ", number), fs_say(&o, ".\\tab}");
            else if (list)
                fs_say(&o, "{\\listtext\\'95\\tab}");
        }
        int l = fs.l[i], c = (uint8_t)fs.t[i];
        if (l != was) {
            int d = was < 0 ? 0xffff : l ^ was;
            if (d & FL_FONT)
                fs_num(&o, "\\f", l & FL_FONT);
            if (d & FL_SIZE)
                fs_num(&o, "\\fs", fs_sizes[(l & FL_SIZE) >> 3] * 2);
            if (was < 0 ? l & FL_BOLD : d & FL_BOLD)
                fs_say(&o, l & FL_BOLD ? "\\b" : "\\b0");
            if (was < 0 ? l & FL_ITALIC : d & FL_ITALIC)
                fs_say(&o, l & FL_ITALIC ? "\\i" : "\\i0");
            if (was < 0 ? l & FL_UNDER : d & FL_UNDER)
                fs_say(&o, l & FL_UNDER ? "\\ul" : "\\ulnone");
            if (was < 0 ? l & FL_STRIKE : d & FL_STRIKE)
                fs_say(&o, l & FL_STRIKE ? "\\strike" : "\\strike0");
            if (was < 0 ? l & FL_COLOUR : d & FL_COLOUR)
                fs_num(&o, "\\cf", (l & FL_COLOUR) >> 10);
            if (was < 0 ? l & FL_MARK : d & FL_MARK)
                fs_num(&o, "\\highlight", l & FL_MARK ? (l >> 13 & 3) + 7 : 0);
            fs_ch(&o, ' ');
            was = l;
        }
        if (c == '\n')
            fs_say(&o, "\\par\n");
        else if (c == FS_PIC && fs_use_at(i))
            fs_write_shot(&o, fs_use_at(i));
        else if (c == '\t')
            fs_say(&o, "\\tab ");
        else if (c == '\\' || c == '{' || c == '}')
            fs_ch(&o, '\\'), fs_ch(&o, (char)c);
        else if (c < 0x80 && c != FS_PIC)
            fs_ch(&o, (char)c);
        else if (c >= 0x80)
            fs_num(&o, "\\u", (int16_t)tk_roman[c - 128]), fs_say(&o, " ?");
    }
    fs_say(&o, "}\n");
    return o.n > cap ? -1 : o.n;
}

/* ---- rich text, in ---- */
enum { FD_TEXT, FD_SKIP, FD_FONTS, FD_COLOURS, FD_STYLES, FD_LISTS, FD_OVERRIDES, FD_FOOTER, FD_PICT };
struct fs_state { uint16_t look; uint8_t align, spacing, list, style, dest, uc; bool gap, newpage, hidden, hangs; int left; };
struct fs_in {
    struct fs_state st[64];
    int depth, over;                    /* over: braces deeper than st */
    int font_num[96], nfonts, cur;
    uint8_t font_is[96];
    uint32_t rgb[64];
    int ncol, col;
    int style_num[128], nstyles;
    uint8_t style_is[128];
    int list_id[256], nlists, ls[256], nls, nfc, id;
    uint8_t list_is[256], ls_is[256];
    char name[48];
    int nname, skip, high, deff, cp, row;
    bool brk, lost, footer, newpage;
    struct { int depth, w, h, sx, sy, nib; bool ok; } pic;      /* the one being read */
};
static bool fs_has(const char *s, const char *w)        /* w somewhere in s, whichever case */
{
    for (; *s; s++) {
        int i = 0;
        while (w[i] && fs_low(s[i]) == fs_low(w[i]))
            i++;
        if (!w[i])
            return true;
    }
    return false;
}
static int fs_font_for(const char *s, int family)       /* the nearest we have; family: 0 serif, 1 sans, 2 typewriter */
{
    static const struct { const char *s; int f; } known[] = {
        { "Times", FF_SERIF }, { "Georgia", FF_BOOK }, { "Book", FF_BOOK }, { "Garamond", FF_BOOK }, { "Palatino", FF_BOOK }, { "Cambria", FF_BOOK }, { "New York", FF_BOOK },
        { "Arial", FF_GROTESQUE }, { "Helvetica", FF_GROTESQUE }, { "Liberation Sans", FF_GROTESQUE }, { "Grotesque", FF_GROTESQUE }, { "Courier", FF_TYPEWRITER }, { "Typewriter", FF_TYPEWRITER },
        { "Liberation Mono", FF_TYPEWRITER }, { "Consol", FF_MONO }, { "Mono", FF_MONO }, { "Menlo", FF_MONO }, { "Verdana", FF_SANS }, { "Geneva", FF_SANS }, { "Tahoma", FF_SANS }, { "Sans", FF_SANS },
        { "Calibri", FF_SANS }, { "Aptos", FF_SANS }, { "Serif", FF_SERIF } };
    for (unsigned i = 0; i < sizeof known / sizeof *known; i++)
        if (fs_has(s, known[i].s))
            return known[i].f;
    return family == 1 ? FF_GROTESQUE : family == 2 ? FF_TYPEWRITER : FF_SERIF;
}
static int fs_near(uint32_t c, const uint32_t *of, int n)
{
    int best = 0, far = 1 << 30;
    for (int i = 0; i < n; i++) {
        int r = (int)(c >> 16 & 255) - (int)(of[i] >> 16 & 255), g = (int)(c >> 8 & 255) - (int)(of[i] >> 8 & 255), b = (int)(c & 255) - (int)(of[i] & 255), d = r * r + g * g + b * b;
        if (d < far)
            far = d, best = i;
    }
    return best;
}
static void fs_add(struct fs_in *in, char c)            /* one of ours, with the look and paragraph of now */
{
    struct fs_state *s = &in->st[in->depth];
    struct fs_run *o = &fs_spare;
    if (c == '\n' && s->hangs && !s->list) {    /* a bullet or a number that was typed, with a tab after it, and hung out */
        int a = o->n, i;
        while (a > 0 && o->t[a - 1] != '\n')
            a--;
        i = a;
        while (i < o->n && o->t[i] >= '0' && o->t[i] <= '9' && i < a + 4)
            i++;
        int kind = i > a && i < o->n && (o->t[i] == '.' || o->t[i] == ')') ? 2 : i == a && i < o->n && ((uint8_t)o->t[i] == 0xa5 || (uint8_t)o->t[i] == 0xd0 || (uint8_t)o->t[i] == 0xe1) ? 1 : 0;
        if (kind && i + 1 < o->n && o->t[i + 1] == '\t') {
            i += 2;
            memmove(o->t + a, o->t + i, (size_t)(o->n - i));
            memmove(o->l + a, o->l + i, (size_t)(o->n - i) * 2);
            memmove(o->p + a, o->p + i, (size_t)(o->n - i) * 2);
            o->n -= i - a;
            struct fs_state was = *s;
            s->list = (uint8_t)kind;
            fs_add(in, c);
            *s = was;
            return;
        }
    }
    if (o->n >= FS_MAX - 1) {
        in->lost = true;
        return;
    }
    int left = s->list ? s->left - FS_LIST * 20 : s->left, ind = left > 0 ? MIN((left + 360) / 720, 7) : 0;
    o->t[o->n] = c;
    o->l[o->n] = s->look;
    o->p[o->n] = c != '\n' ? 0 : (uint16_t)(s->align | s->spacing << 2 | s->list << 4 | ind << 6 | (s->newpage || in->newpage ? FP_NEWPAGE : 0) | s->style << 10 | (s->gap ? FP_GAP : 0));
    if (c == '\n')
        in->newpage = false;
    o->n++;
}
static void fs_char(struct fs_in *in, uint32_t u)       /* a character met in the file, as Unicode */
{
    const struct fs_state *s = &in->st[in->depth];
    if (in->skip) {
        in->skip--;
        return;
    }
    if (s->dest == FD_FONTS || s->dest == FD_STYLES) {
        if (u != ';') {
            if (in->nname < (int)sizeof in->name - 1)
                in->name[in->nname++] = u < 128 ? (char)u : '?';
            return;
        }
        in->name[in->nname] = 0;
        const char *n = in->name;
        while (*n == ' ')
            n++;
        if (s->dest == FD_FONTS && in->nfonts < 96) {
            in->font_num[in->nfonts] = in->cur;
            in->font_is[in->nfonts++] = (uint8_t)fs_font_for(n, in->id);
        } else if (s->dest == FD_STYLES && in->nstyles < 128) {
            in->style_num[in->nstyles] = in->cur;
            in->style_is[in->nstyles++] = fs_has(n, "heading 1") ? FS_HEADING : fs_has(n, "heading") ? FS_SUBHEADING : fs_has(n, "subtitle") ? FS_SUBHEADING :
                                          fs_has(n, "title") ? FS_TITLE : fs_has(n, "quot") ? FS_QUOTE : FS_BODY;
        }
        in->nname = in->cur = in->id = 0;
        return;
    }
    if (s->dest == FD_COLOURS) {
        if (u == ';' && in->ncol < 64)
            in->rgb[in->ncol++] = (uint32_t)in->col;
        if (u == ';')
            in->col = 0;
        return;
    }
    if (s->dest == FD_FOOTER) {         /* a PAGE field: the pages are numbered */
        in->nname = u == (uint32_t)"PAGE"[in->nname & 3] ? in->nname + 1 : 0;
        in->footer |= in->nname == 4;
        in->nname &= 3;
    }
    if (s->dest != FD_TEXT || s->hidden)
        return;
    if (u == '\t' || u == '\n') {
        fs_add(in, (char)u);
        return;
    }
    char t[8];
    int n = tk_put_roman(t, u);
    for (int i = 0; i < n; i++)
        if ((uint8_t)t[i] >= 32 && t[i] != 127)
            fs_add(in, t[i]);
}
static void fs_pic_byte(struct fs_in *in, const void *p, int n)
{
    if (in->pic.ok && !fs_hold(p, n))
        in->pic.ok = false, in->lost = true, fs_held = 0;
}
static void fs_pic_end(struct fs_in *in)        /* its group has closed */
{
    int f = in->pic.ok ? fs_keep() : -1, w = in->pic.w / 20, h = in->pic.h / 20;
    fs_held = 0;
    in->pic.depth = 0;
    if (f < 0 || in->st[in->depth].dest != FD_TEXT || in->st[in->depth].hidden)
        return;
    if (w < 1 || h < 1)                 /* 96 to the inch, if it doesn't say */
        w = fs_files[f].w * 3 / 4, h = fs_files[f].h * 3 / 4;
    w = (int)((int64_t)w * in->pic.sx / 100), h = (int)((int64_t)h * in->pic.sy / 100);
    int u = fs_use(f, w, h), n = fs_spare.n;
    if (u >= 0)
        fs_add(in, FS_PIC);
    if (fs_spare.n > n)
        fs_spare.p[n] = (uint16_t)u;
    else
        in->lost = true;
}
static uint32_t fs_code(const struct fs_in *in, int c)  /* a byte of the file's own character set */
{
    static const uint16_t win[32] = { 0x20ac, '?', 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, '?', 0x17d, '?',
                                      '?', 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, '?', 0x17e, 0x178 };
    return in->cp == 10000 && c >= 128 ? tk_roman[c - 128] : c >= 128 && c < 160 ? win[c - 128] : (uint32_t)c;
}
static bool fs_is(const char *a, const char *b) { return !strcmp(a, b); }
static void fs_word(struct fs_in *in, const char *w, bool has, int v, bool star)
{
    struct fs_state *s = &in->st[in->depth];
    bool on = !has || v;
    static const struct { const char *w; int d; } dests[] = {
        { "fonttbl", FD_FONTS }, { "colortbl", FD_COLOURS }, { "stylesheet", FD_STYLES }, { "listtable", FD_LISTS }, { "listoverridetable", FD_OVERRIDES }, { "footer", FD_FOOTER },
        { "footerr", FD_FOOTER }, { "footerl", FD_FOOTER }, { "footerf", FD_FOOTER }, { "header", FD_SKIP }, { "headerr", FD_SKIP }, { "headerl", FD_SKIP }, { "headerf", FD_SKIP }, { "info", FD_SKIP },
        { "pict", FD_SKIP }, { "object", FD_SKIP }, { "listtext", FD_SKIP }, { "pntext", FD_SKIP }, { "footnote", FD_SKIP }, { "fldinst", FD_SKIP }, { "nonshppict", FD_SKIP },
        { "annotation", FD_SKIP }, { "xe", FD_SKIP }, { "tc", FD_SKIP }, { "listname", FD_SKIP }, { "leveltext", FD_SKIP }, { "levelnumbers", FD_SKIP }, { "generator", FD_SKIP }, { "filetbl", FD_SKIP },
        { "revtbl", FD_SKIP }, { "falt", FD_SKIP }, { "panose", FD_SKIP } };
    if (s->dest == FD_SKIP)
        return;
    if (s->dest == FD_PICT) {
        if (star)
            s->dest = FD_SKIP;
        else if (fs_is(w, "pngblip") || fs_is(w, "jpegblip"))
            in->pic.ok = true;
        else if (fs_is(w, "picwgoal"))
            in->pic.w = MIN(MAX(v, 0), 80000);
        else if (fs_is(w, "pichgoal"))
            in->pic.h = MIN(MAX(v, 0), 80000);
        else if (fs_is(w, "picscalex"))
            in->pic.sx = MIN(MAX(v, 1), 10000);
        else if (fs_is(w, "picscaley"))
            in->pic.sy = MIN(MAX(v, 1), 10000);
        return;
    }
    if (fs_is(w, "shppict"))            /* what is in it is an ordinary picture */
        return;
    if (fs_is(w, "pict") && s->dest == FD_TEXT && in->depth && !in->over) {
        s->dest = FD_PICT;
        memset(&in->pic, 0, sizeof in->pic);
        in->pic.depth = in->depth, in->pic.sx = in->pic.sy = 100, in->pic.nib = -1;
        fs_held = 0;
        return;
    }
    for (unsigned i = 0; i < sizeof dests / sizeof *dests; i++)
        if (fs_is(w, dests[i].w)) {
            if (dests[i].d == FD_COLOURS)
                in->ncol = in->col = 0;
            s->dest = s->dest == FD_FOOTER ? FD_FOOTER : (uint8_t)dests[i].d;
            return;
        }
    if (fs_is(w, "pn")) {               /* an older kind of list; what is in the group speaks of the paragraph outside */
        s->dest = FD_TEXT;
        return;
    }
    if (star) {
        s->dest = FD_SKIP;
        return;
    }
    if (fs_is(w, "ansicpg") || fs_is(w, "mac")) {
        in->cp = w[0] == 'm' ? 10000 : v;
    } else if (fs_is(w, "deff")) {
        in->deff = v;
    } else if (fs_is(w, "paperw")) {
        fs_page.w = v > 12000 ? 612 : 595, fs_page.h = v > 12000 ? 792 : 842;
    } else if (fs_is(w, "margl")) {
        fs_page.margin = v < 900 ? 36 : v < 1260 ? 54 : v < 1620 ? 72 : 90;
    } else if (fs_is(w, "chpgn")) {
        in->footer |= s->dest == FD_FOOTER;
    } else if (s->dest == FD_FONTS) {
        if (fs_is(w, "f"))
            in->cur = v;
        else if (fs_is(w, "fswiss"))
            in->id = 1;
        else if (fs_is(w, "fmodern"))
            in->id = 2;
    } else if (s->dest == FD_COLOURS) {
        int sh = fs_is(w, "red") ? 16 : fs_is(w, "green") ? 8 : fs_is(w, "blue") ? 0 : -1;
        if (sh >= 0)
            in->col |= (v & 255) << sh;
    } else if (s->dest == FD_STYLES) {
        if (fs_is(w, "s"))
            in->cur = v;
    } else if (s->dest == FD_LISTS) {
        if (fs_is(w, "list"))
            in->nfc = -1;
        else if (fs_is(w, "levelnfc") && in->nfc < 0)
            in->nfc = v;
        else if (fs_is(w, "listid") && in->nlists < 256)
            in->list_id[in->nlists] = v, in->list_is[in->nlists++] = in->nfc == 23 || in->nfc == 255 ? 1 : 2;
    } else if (s->dest == FD_OVERRIDES) {
        if (fs_is(w, "listid"))
            in->id = v;
        else if (fs_is(w, "ls") && in->nls < 256) {
            in->ls[in->nls] = v;
            in->ls_is[in->nls] = 1;
            for (int i = 0; i < in->nlists; i++)
                if (in->list_id[i] == in->id)
                    in->ls_is[in->nls] = in->list_is[i];
            in->nls++;
        }
    } else if (s->dest == FD_FOOTER) {
        ;
    } else if (fs_is(w, "par") || fs_is(w, "line") || fs_is(w, "row")) {
        fs_char(in, '\n');
    } else if (fs_is(w, "page") || fs_is(w, "sect")) {
        if (fs_spare.n && fs_spare.t[fs_spare.n - 1] != '\n')
            fs_char(in, '\n');
        in->newpage = true;
    } else if (fs_is(w, "trowd")) {
        in->row = fs_spare.n;
    } else if (fs_is(w, "tab") || fs_is(w, "cell")) {
        if (w[0] == 'c' && fs_spare.n > in->row && fs_spare.t[fs_spare.n - 1] == '\n')
            fs_spare.n--;               /* a row stays on one line */
        fs_char(in, '\t');
    } else if (fs_is(w, "pard")) {
        s->align = s->spacing = s->list = s->style = 0, s->gap = s->newpage = s->hangs = false, s->left = 0;
    } else if (fs_is(w, "plain")) {
        s->look = (uint16_t)(2 << 3), s->hidden = false;
        for (int i = 0; i < in->nfonts; i++)
            if (in->font_num[i] == in->deff)
                s->look = (uint16_t)(2 << 3 | in->font_is[i]);
    } else if (fs_is(w, "f")) {
        for (int i = 0; i < in->nfonts; i++)
            if (in->font_num[i] == v)
                s->look = (uint16_t)((s->look & ~FL_FONT) | in->font_is[i]);
    } else if (fs_is(w, "fs")) {
        int best = 0;
        for (int i = 1; i < 8; i++)
            if (ABS(fs_sizes[i] * 2 - MIN(MAX(v, 0), 1000)) < ABS(fs_sizes[best] * 2 - MIN(MAX(v, 0), 1000)))
                best = i;
        s->look = (uint16_t)((s->look & ~FL_SIZE) | best << 3);
    } else if (fs_is(w, "cf") || fs_is(w, "highlight") || fs_is(w, "cb") || fs_is(w, "chcbpat")) {
        uint32_t c = v > 0 && v < in->ncol ? in->rgb[v] : 0;
        if (w[1] == 'f')
            s->look = (uint16_t)((s->look & ~FL_COLOUR) | fs_near(c, fs_inks, 8) << 10);
        else
            s->look = (uint16_t)((s->look & ~FL_MARK) | (v > 0 && v < in->ncol ? fs_near(c, fs_marks, 4) : 0) << 13);
    } else if (fs_is(w, "b") || fs_is(w, "i") || fs_is(w, "strike") || fs_is(w, "ul") || fs_is(w, "ulnone") || fs_is(w, "ulw") || fs_is(w, "uld") || fs_is(w, "uldb")) {
        int bit = w[0] == 'b' ? FL_BOLD : w[0] == 'i' ? FL_ITALIC : w[0] == 's' ? FL_STRIKE : FL_UNDER;
        s->look = (uint16_t)(on && !fs_is(w, "ulnone") ? s->look | bit : s->look & ~bit);
    } else if (fs_is(w, "v")) {
        s->hidden = on;
    } else if (w[0] == 'q' && w[1] && !w[2]) {
        s->align = w[1] == 'c' ? 1 : w[1] == 'r' ? 2 : w[1] == 'j' || w[1] == 'd' ? 3 : 0;
    } else if (fs_is(w, "li") || fs_is(w, "lin")) {
        s->left = MIN(MAX(v, 0), 20000);
    } else if (fs_is(w, "fi")) {
        s->hangs = v < 0;
    } else if (fs_is(w, "sl")) {
        s->spacing = v >= 440 ? 2 : v >= 320 ? 1 : 0;
    } else if (fs_is(w, "sa")) {
        s->gap = v >= 80;
    } else if (fs_is(w, "pagebb")) {
        s->newpage = on;
    } else if (fs_is(w, "s")) {
        for (int i = 0; i < in->nstyles; i++)
            if (in->style_num[i] == v)
                s->style = in->style_is[i];
    } else if (fs_is(w, "outlinelevel")) {
        if (!s->style && v < 9)
            s->style = v ? FS_SUBHEADING : FS_HEADING;
    } else if (fs_is(w, "ls")) {
        s->list = 0;
        for (int i = 0; i < in->nls; i++)
            if (in->ls[i] == v)
                s->list = in->ls_is[i];
    } else if (fs_is(w, "pnlvlblt") || fs_is(w, "pnlvlbody") || fs_is(w, "pndec")) {
        for (int i = MAX(in->depth - 1, 0); i <= in->depth; i++)
            in->st[i].list = w[5] == 'b' && w[6] == 'l' ? 1 : 2;
    } else if (fs_is(w, "pntxta") || fs_is(w, "pntxtb")) {
        s->dest = FD_SKIP;
    } else if (fs_is(w, "uc")) {
        s->uc = (uint8_t)MIN(MAX(v, 0), 9);
    } else if (fs_is(w, "u")) {
        uint32_t u = (uint32_t)v & 0xffff;
        in->skip = 0;
        if (u >= 0xd800 && u < 0xdc00)
            in->high = (int)u;
        else if (u >= 0xdc00 && u < 0xe000)
            fs_char(in, in->high ? 0x10000 + (((uint32_t)in->high & 0x3ff) << 10) + (u & 0x3ff) : '?'), in->high = 0;
        else
            fs_char(in, u);
        in->skip = s->uc;
    } else {
        static const struct { const char *w; uint16_t u; } marks[] = { { "emdash", 0x2014 }, { "endash", 0x2013 }, { "bullet", 0x2022 }, { "lquote", 0x2018 }, { "rquote", 0x2019 },
            { "ldblquote", 0x201c }, { "rdblquote", 0x201d }, { "emspace", ' ' }, { "enspace", ' ' } };
        for (unsigned i = 0; i < sizeof marks / sizeof *marks; i++)
            if (fs_is(w, marks[i].w))
                fs_char(in, marks[i].u);
    }
}
static int fs_hexit(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
/* Into fs_spare. 0: not RTF. 1: read. 2: read as far as there was room for.
 * The paper is set as well, which the caller may put back. */
static int fs_read_rtf(const char *s, int n)
{
    static struct fs_in in;
    memset(&in, 0, sizeof in);
    fs_spare.n = 0;
    if (n < 6 || memcmp(s, "{\\rtf", 5))
        return 0;
    fs_held = 0;
    in.cp = 1252;
    in.st[0].uc = 1;
    in.st[0].look = 2 << 3;
    bool star = false;
    for (int i = 0; i < n;) {
        int c = (uint8_t)s[i++];
        struct fs_state *st = &in.st[in.depth];
        if (c == '{') {
            in.skip = 0;
            if (in.depth < 63)
                in.st[in.depth + 1] = *st, in.depth++;
            else
                in.over++;
        } else if (c == '}') {
            in.skip = 0;
            if (in.over)
                in.over--;
            else if (in.depth && in.depth-- == in.pic.depth)
                fs_pic_end(&in);
            if (!in.depth)
                break;                  /* anything after the document isn't in it */
        } else if (c == '\\' && i < n) {
            c = (uint8_t)s[i];
            if ((c | 32) >= 'a' && (c | 32) <= 'z') {
                char w[24];
                int k = 0, v = 0;
                bool neg = false, has = false;
                while (i < n && (s[i] | 32) >= 'a' && (s[i] | 32) <= 'z') {
                    if (k < (int)sizeof w - 1)
                        w[k++] = s[i];
                    i++;
                }
                w[k] = 0;
                if (i + 1 < n && s[i] == '-' && s[i + 1] >= '0' && s[i + 1] <= '9')
                    neg = true, i++;
                while (i < n && s[i] >= '0' && s[i] <= '9') {
                    v = v < 100000000 ? v * 10 + s[i] - '0' : v;
                    has = true, i++;
                }
                if (i < n && s[i] == ' ')
                    i++;
                v = neg ? -v : v;
                if (fs_is(w, "bin")) {
                    v = MIN(MAX(v, 0), n - i);
                    if (st->dest == FD_PICT && in.depth == in.pic.depth && !in.over)
                        fs_pic_byte(&in, s + i, v);
                    i += v;
                } else if (in.skip && !fs_is(w, "u")) {
                    in.skip--;          /* what stands for a character already had */
                } else {
                    fs_word(&in, w, has, v, star);
                }
                star = false;
                continue;
            }
            i++;
            if (c == '*') {
                star = true;
                continue;
            } else if (c == '\'') {
                int a = i < n ? fs_hexit(s[i]) : -1, b = i + 1 < n ? fs_hexit(s[i + 1]) : -1;
                if (a >= 0 && b >= 0) {
                    i += 2;
                    fs_char(&in, fs_code(&in, a << 4 | b));
                }
            } else if (c == '~') {
                fs_char(&in, ' ');
            } else if (c == '_') {
                fs_char(&in, '-');
            } else if (c == '\n' || c == '\r') {
                fs_word(&in, "par", false, 0, false);
            } else if (c == '\\' || c == '{' || c == '}') {
                fs_char(&in, (uint32_t)c);
            }
        } else if (st->dest == FD_PICT) {
            int x = in.depth == in.pic.depth && !in.over ? fs_hexit(c) : -1;
            if (x >= 0 && in.pic.nib >= 0) {
                uint8_t b = (uint8_t)(in.pic.nib << 4 | x);
                fs_pic_byte(&in, &b, 1);
                in.pic.nib = -1;
            } else if (x >= 0) {
                in.pic.nib = x;
            }
        } else if (c == '\t') {
            fs_char(&in, '\t');
        } else if (c >= 32) {
            fs_char(&in, fs_code(&in, c));
        }
        star = false;
    }
    fs_held = 0;
    fs_page.numbers = in.footer;
    return in.lost ? 2 : 1;
}
/* Plain words, UTF-8 if it is that and Mac Roman if not, into fs_spare; false: there wasn't room for all. */
static bool fs_read_text(const char *s, int n, int look, int para)
{
    bool utf = true;
    fs_spare.n = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n;) {
            int c = (uint8_t)s[i], k = !utf || c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
            uint32_t v = k > 1 ? (uint32_t)c & (0x7fu >> k) : (uint32_t)c;
            for (int j = 1; j < k; j++) {
                if (i + j >= n || ((uint8_t)s[i + j] & 0xc0) != 0x80) {
                    k = 0;
                    break;
                }
                v = v << 6 | ((uint8_t)s[i + j] & 0x3f);
            }
            if (!k) {
                utf = false;
                break;
            }
            i += k;
            if (!pass)
                continue;
            char t[8];
            int m = 1;
            if (v == '\r') {
                t[0] = '\n';
                i += i < n && s[i] == '\n';
            } else if (v == '\n' || v == '\t' || !utf) {
                t[0] = (char)v;
            } else {
                m = v == 0xfeff ? 0 : tk_put_roman(t, v);
            }
            for (int j = 0; j < m; j++) {
                if ((uint8_t)t[j] < 32 && t[j] != '\n' && t[j] != '\t')
                    continue;
                if (fs_spare.n >= FS_MAX - 1)
                    return false;
                fs_spare.t[fs_spare.n] = t[j], fs_spare.l[fs_spare.n] = (uint16_t)look, fs_spare.p[fs_spare.n++] = (uint16_t)para;
            }
        }
    return true;
}
static void fs_whole(void)              /* what is in fs_spare becomes the document */
{
    struct fs_run *r = &fs_spare;
    if (!r->n || r->t[r->n - 1] != '\n') {
        r->t[r->n] = '\n';
        r->l[r->n] = r->n ? r->l[r->n - 1] : fs_style_look[FS_BODY];
        r->p[r->n] = fs_style_para[FS_BODY];
        r->n++;
    }
    struct fs_run was = fs;
    fs = fs_spare;
    fs_spare = was;
    fs_nrec = fs_now = fs_kind = 0;
}
static int fs_write_text(char *s, int cap, int a, int b)        /* UTF-8; its length, or -1 */
{
    int n = 0;
    for (int i = a; i < b; i++) {
        if (n + 4 > cap)
            return -1;
        if (fs.t[i] != FS_PIC)
            n += tk_put_utf8(s + n, (uint8_t)fs.t[i] < 128 ? (uint32_t)fs.t[i] : tk_roman[(uint8_t)fs.t[i] - 128]);
    }
    return n;
}
