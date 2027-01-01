#pragma once
/*
 * Corner Shop - the shelf's list (1.2; original code; docs/SHOP.md): a text
 * file of what there is, written by tools/mkshop.py. It comes from a
 * network, so nothing in it is believed: a line that makes no sense makes
 * its item unfit, and a name can only be that of a file on the shelf.
 * No calls of Ninefold's but ksnprintf: tests/host/test_shelf.c runs it.
 *
 *   Ninefold Shelf 1
 *   issue 12                            the higher, the newer
 *   date 24 December 2026
 *   sheet icons-12.png                  the pictures of all, 64 x 64, one below the other
 *   item Death Keeps Time
 *   version 2.1
 *   shelf Games                         "System": Ninefold itself
 *   by Indigo Computers
 *   needs 1.0
 *   opens Applications/Death Keeps Time
 *   line In a few words
 *   about In a few sentences
 *   icon 0                              its place on the sheet
 *   picture death-keeps-time.jpg
 *   file death-keeps-time-2.1.nfapp SIZE SHA-256
 *   * What is new, a line for each
 */
#define SHELF_FILE_MAX (160u << 20)      /* no package is bigger */

struct shelf_item {
    char name[64], version[16], shelf[20], by[48], needs[16], opens[200], line[100], about[640], notes[900];
    char file[80], picture[80];         /* "": none */
    uint32_t size;
    uint8_t sum[32];
    int icon;                           /* -1: none */
    bool bad, system;
};
struct shelf {
    int issue, n;
    char date[32], sheet[80];
    struct shelf_item item[64];
};

/* As the system does it: numbers with anything between them. */
static int shelf_compare(const char *a, const char *b)
{
    while (*a || *b) {
        uint32_t x = 0, y = 0;
        for (; *a >= '0' && *a <= '9'; a++)
            x = x * 10 + (uint32_t)(*a - '0');
        for (; *b >= '0' && *b <= '9'; b++)
            y = y * 10 + (uint32_t)(*b - '0');
        if (x != y)
            return x < y ? -1 : 1;
        while (*a && (*a < '0' || *a > '9'))
            a++;
        while (*b && (*b < '0' || *b > '9'))
            b++;
    }
    return 0;
}

static const char *shelf_after(const char *s, const char *word)        /* NULL: it begins otherwise */
{
    while (*word)
        if (*s++ != *word++)
            return NULL;
    return s;
}
/* A file's name on the shelf: small letters, figures, '-' and '.', never first. */
static bool shelf_name(const char *s)
{
    if (!*s || *s == '.' || *s == '-')
        return false;
    for (; *s; s++)
        if (!(*s >= 'a' && *s <= 'z') && !(*s >= '0' && *s <= '9') && *s != '-' && *s != '.')
            return false;
    return true;
}
static bool shelf_ends(const char *s, const char *end)
{
    size_t a = strlen(s), b = strlen(end);
    return a > b && !strcmp(s + a - b, end);
}
static bool shelf_number(const char **s, uint32_t most, uint32_t *v)
{
    uint64_t x = 0;
    const char *p = *s;
    for (; *p >= '0' && *p <= '9'; p++)
        if ((x = x * 10 + (uint64_t)(*p - '0')) > most)
            return false;
    if (p == *s)
        return false;
    *s = p;
    *v = (uint32_t)x;
    return true;
}
static bool shelf_sum(const char *s, uint8_t out[32])
{
    for (int i = 0; i < 64; i++) {
        int c = s[i], v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0)
            return false;
        out[i / 2] = (uint8_t)(i & 1 ? out[i / 2] | v : v << 4);
    }
    return !s[64];
}
static bool shelf_put(char *out, size_t cap, const char *s)     /* false: too long */
{
    if (strlen(s) >= cap)
        return false;
    ksnprintf(out, cap, "%s", s);
    return true;
}

static void shelf_line(struct shelf *s, struct shelf_item *i, const char *l)
{
    const char *v;
    uint32_t n;
    if (!i) {
        if ((v = shelf_after(l, "issue ")) && shelf_number(&v, 1000000, &n))
            s->issue = (int)n;
        else if ((v = shelf_after(l, "date ")))
            shelf_put(s->date, sizeof s->date, v);
        else if ((v = shelf_after(l, "sheet ")) && shelf_name(v))
            shelf_put(s->sheet, sizeof s->sheet, v);
        return;
    }
    const struct { const char *word; char *to; size_t cap; } text[] = {
        { "version ", i->version, sizeof i->version }, { "shelf ", i->shelf, sizeof i->shelf }, { "by ", i->by, sizeof i->by },
        { "needs ", i->needs, sizeof i->needs }, { "opens ", i->opens, sizeof i->opens }, { "line ", i->line, sizeof i->line },
        { "about ", i->about, sizeof i->about }, { "picture ", i->picture, sizeof i->picture },
    };
    for (size_t k = 0; k < sizeof text / sizeof *text; k++)
        if ((v = shelf_after(l, text[k].word))) {
            i->bad |= !shelf_put(text[k].to, text[k].cap, v);
            return;
        }
    if ((v = shelf_after(l, "icon ")) && shelf_number(&v, 63, &n) && !*v) {
        i->icon = (int)n;
    } else if ((v = shelf_after(l, "file "))) {
        size_t k = 0;
        while (*v && *v != ' ' && k + 1 < sizeof i->file)
            i->file[k++] = *v++;
        i->file[k] = 0;
        i->bad |= *v++ != ' ' || !shelf_name(i->file) || !shelf_number(&v, SHELF_FILE_MAX, &i->size) || !i->size || *v++ != ' ' || !shelf_sum(v, i->sum);
    } else if ((v = shelf_after(l, "* "))) {
        size_t have = strlen(i->notes);
        if (have + strlen(v) + 2 < sizeof i->notes)
            ksnprintf(i->notes + have, sizeof i->notes - have, "%s%s", have ? "\n" : "", v);
    }
}

static void shelf_check(struct shelf_item *i)
{
    i->system = !strcmp(i->shelf, "System");
    i->bad |= !i->version[0] || !i->shelf[0] || (i->picture[0] && !shelf_name(i->picture));
    if (i->system)
        i->bad |= i->file[0] && !shelf_ends(i->file, "-update.zip");
    else
        i->bad |= !shelf_ends(i->file, ".nfapp");
    for (const char *p = i->name; *p; p++)
        i->bad |= *p == '/' || *p == ':';
    if (i->opens[0])                    /* where a package may put a program */
        i->bad |= !shelf_after(i->opens, "Applications/");
    for (const char *p = i->opens; *p; p++)
        i->bad |= p[0] == '.' && p[1] == '.';
}

/* false: it isn't a list, or a kind made for a newer shop. Unfit items are left out. */
static bool shelf_read(struct shelf *s, const char *t)
{
    static char line[800];
    struct shelf_item *i = NULL;
    memset(s, 0, sizeof *s);
    if (!*t)
        return false;
    for (bool first = true; *t; first = false) {
        size_t n = 0, cut = 0;
        for (; *t && *t != '\n'; t++)
            if (*t != '\r') {
                if (n + 1 < sizeof line)
                    line[n++] = (uint8_t)*t < ' ' ? ' ' : *t;
                else
                    cut = 1;
            }
        line[n] = 0;
        t += *t == '\n';
        if (first) {
            if (strcmp(line, "Ninefold Shelf 1"))
                return false;
            continue;
        }
        const char *v = shelf_after(line, "item ");
        if (v) {
            if (i) {
                shelf_check(i);
                s->n += !i->bad;
            }
            if (s->n == (int)(sizeof s->item / sizeof *s->item))
                return true;
            i = &s->item[s->n];
            memset(i, 0, sizeof *i);
            i->icon = -1;
            i->bad = cut || !*v || !shelf_put(i->name, sizeof i->name, v);
        } else if (cut) {
            if (i)
                i->bad = true;
        } else {
            shelf_line(s, i, line);
        }
    }
    if (i) {
        shelf_check(i);
        s->n += !i->bad;
    }
    return true;
}
