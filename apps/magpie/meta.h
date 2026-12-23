#pragma once
/*
 * What is in a .torrent file (BEP 3; hybrid ones, BEP 52, by their older
 * half; padding, BEP 47) and in a magnet link (BEP 9). Names in it come
 * from strangers: they are made into plain names that stay in their
 * folder. Original code.
 */
#include "bencode.h"

enum { TT_BLOCK = 16384, TT_PIECES = 204800, TT_INFO_MAX = 8 << 20, TT_FILES = 4000, TT_TRACKERS = 24, TT_URL = 256, TT_NAME = 128 };

struct tfile {
    char *path;                         /* within the torrent's folder; NULL: padding */
    int64_t at, got;                    /* where it begins; bytes of it that are here */
    uint32_t size;
    bool want, made;                    /* made: it has been on the card */
};
struct meta {                           /* what an info dictionary says */
    char name[TT_NAME];
    bool one, priv;                     /* a single file; private: only the trackers may tell of peers */
    int64_t size;
    int piece, npieces, nfiles;
    const uint8_t *sha;                 /* npieces of 20 bytes, in the info */
    struct tfile *files;
    char *names;                        /* where the paths are */
};

static int64_t lim(int64_t v, int64_t lo, int64_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static void *tt_alloc(size_t n);
static void tt_free(void *p);

/* One part of a path, made safe for the card; its length. */
static int safe_name(char *out, int cap, const uint8_t *s, int n)
{
    int k = 0, dot = -1;
    for (int i = 0; i < n; i++)
        if (s[i] == '.' && n - i <= 12)
            dot = i;
    int ext = dot > 0 ? n - dot : 0, most = cap - 1;    /* a long name keeps its ending */
    for (int i = 0; i < n; i++) {
        if (ext && i < dot && k + ext >= most)
            i = dot;
        int c = s[i], len = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
        bool ok = len && i + len <= n;
        for (int j = 1; j < len && ok; j++)
            ok = (s[i + j] & 0xc0) == 0x80;
        if (!ok || len == 4)                    /* not UTF-8, or not in the card's alphabet */
            c = '_', i += ok ? 3 : 0, len = 1;
        if (len > 1) {
            if (k + len > most)
                break;
            for (int j = 0; j < len; j++)
                out[k++] = (char)s[i + j];
            i += len - 1;
            continue;
        }
        if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ||
            (c == '.' && !k))
            c = '_';
        if (k >= most)
            break;
        out[k++] = (char)c;
    }
    while (k && (out[k - 1] == ' ' || out[k - 1] == '.'))
        k--;
    if (!k)
        out[k++] = '_';
    out[k] = 0;
    return k;
}
static uint32_t name_sum(const char *s)         /* the same whatever the case */
{
    uint32_t h = 2166136261u;
    for (; *s; s++)
        h = (h ^ (uint8_t)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s)) * 16777619u;
    return h;
}

static void meta_free(struct meta *m)
{
    tt_free(m->files);
    tt_free(m->names);
    m->files = NULL;
    m->names = NULL;
}
/* NULL: all is well; otherwise what is wrong with it. */
static const char *meta_read(struct meta *m, const uint8_t *info, int n)
{
    static const char broken[] = "This torrent is damaged.";
    struct be d = be_whole(info, n), files = be_get(d, "files"), f = { NULL, NULL };
    const uint8_t *s;
    int64_t v;
    int k;
    memset(m, 0, sizeof *m);
    if (!be_is(d, 'd') || d.e != info + n)
        return broken;
    if (!be_get(d, "pieces").p)
        return be_get_int(d, "meta version", &v) ? "This torrent is of the newer kind only (version 2), which Magpie can't use yet." : broken;
    if (!be_get_text(d, "name.utf-8", &s, &k) && !be_get_text(d, "name", &s, &k))
        return broken;
    safe_name(m->name, 100, s, k);
    if (!be_get_int(d, "piece length", &v) || v < 1024 || v > 16 << 20)
        return "Its pieces are of a size Magpie can't use.";
    m->piece = (int)v;
    m->priv = be_get_int(d, "private", &v) && v == 1;
    if (!be_get_text(d, "pieces", &m->sha, &k) || k < 20 || k % 20)
        return broken;
    m->npieces = k / 20;
    m->one = !files.p;
    if (files.p && !be_is(files, 'l'))
        return broken;
    m->nfiles = m->one;
    int room = 256;
    while (!m->one && be_next(files, &f)) {
        struct be path = be_get(f, "path"), part = { NULL, NULL };
        if (++m->nfiles > TT_FILES)
            return "It has more files than Magpie can manage (4,000).";
        while (be_next(path, &part))
            room += be_text(part, &s, &k) ? MIN(k, 120) + 8 : 0;
    }
    if (!m->nfiles || m->npieces > TT_PIECES)
        return m->nfiles ? "It is in more pieces than Magpie can manage." : broken;
    m->files = tt_alloc(sizeof *m->files * (size_t)m->nfiles);
    m->names = tt_alloc((size_t)room + (size_t)m->nfiles * 8);
    uint32_t *sums = tt_alloc(sizeof *sums * (size_t)m->nfiles);
    if (!m->files || !m->names || !sums) {
        tt_free(sums);
        return "There isn't enough memory for it.";
    }
    char *p = m->names;
    const char *why = NULL;
    f = (struct be){ NULL, NULL };
    for (int i = 0; i < m->nfiles && !why; i++) {
        struct tfile *t = &m->files[i];
        struct be from = d;
        if (!m->one) {
            be_next(files, &f);
            from = f;
        }
        memset(t, 0, sizeof *t);
        if (!be_get_int(from, "length", &v) || v < 0) {
            why = broken;
            break;
        }
        if (v > 0xfffff000ll) {
            why = "It has a file of more than 4 GB, which the card can't hold.";
            break;
        }
        t->size = (uint32_t)v;
        t->at = m->size;
        t->want = true;
        m->size += v;
        bool pad = false;
        if (be_get_text(from, "attr", &s, &k))
            for (int j = 0; j < k; j++)
                pad |= s[j] == 'p';
        if (pad && !m->one) {
            t->want = false;
            continue;
        }
        t->path = p;
        if (m->one) {
            memcpy(p, m->name, strlen(m->name) + 1);
            p += strlen(p) + 1;
        } else {
            struct be path = be_get(from, "path.utf-8"), part = { NULL, NULL };
            if (!path.p)
                path = be_get(from, "path");
            int deep = 0, left = (int)(m->names + room + m->nfiles * 8 - p);
            char one[121];
            while (be_next(path, &part) && be_text(part, &s, &k)) {
                int l = safe_name(one, sizeof one, s, k);
                if (++deep > 12 || p - t->path + l > 400 || l + 8 > left) {
                    why = "Its folders are too deep for the card.";
                    break;
                }
                if (deep > 1)
                    *p++ = '/', left--;
                memcpy(p, one, (size_t)l);
                p += l;
                left -= l;
            }
            if (!deep)
                why = broken;
            *p++ = 0;
        }
        sums[i] = name_sum(t->path);
        for (int j = 0; j < i && !why; j++)
            if (m->files[j].path && sums[j] == sums[i]) {       /* two of one name: this one has its number put before it */
                char *b = p - 1;
                while (b > t->path && b[-1] != '/')
                    b--;
                char num[8];
                ksnprintf(num, sizeof num, "%d ", i + 1);
                memmove(b + strlen(num), b, (size_t)(p - b));
                memcpy(b, num, strlen(num));
                p += strlen(num);
                sums[i] = name_sum(t->path);
            }
    }
    tt_free(sums);
    if (!why && (m->size < 1 || m->npieces != (m->size + m->piece - 1) / m->piece))
        why = broken;
    return why;
}

/* ---- links ---- */
static int hex_of(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static bool same_start(const char *s, const char *w)    /* w in small letters */
{
    for (; *w; s++, w++)
        if ((*s >= 'A' && *s <= 'Z' ? *s + 32 : *s) != *w)
            return false;
    return true;
}
struct link {
    uint8_t hash[20];
    char name[TT_NAME];
    char tr[TT_TRACKERS][TT_URL];
    int ntr;
    char peer[8][64];
    int npeer;
};
static const char *magnet_read(struct link *l, const char *s)
{
    memset(l, 0, sizeof *l);
    bool found = false;
    while (*s == ' ')
        s++;
    if (!same_start(s, "magnet:?"))
        return "That isn't a magnet link: they begin with magnet:?";
    for (s += 8; *s;) {
        char key[8], v[600];
        int k = 0, n = 0;
        while (*s && *s != '=' && *s != '&') {
            if (k < 7)
                key[k++] = *s;
            s++;
        }
        key[k] = 0;
        if (*s == '=')
            s++;
        while (*s && *s != '&') {
            int c = (uint8_t)*s++;
            if (c == '+')
                c = ' ';
            if (c == '%' && hex_of(s[0]) >= 0 && hex_of(s[1]) >= 0)
                c = hex_of(s[0]) << 4 | hex_of(s[1]), s += 2;
            if (n < (int)sizeof v - 1 && c)
                v[n++] = (char)c;
        }
        v[n] = 0;
        while (*s == '&')
            s++;
        if (same_start(key, "xt") && same_start(v, "urn:btih:")) {
            const char *h = v + 9;
            int len = (int)strlen(h);
            bool ok = len == 40 || len == 32;
            if (len == 40)
                for (int i = 0; i < 20 && ok; i++) {
                    int a = hex_of(h[i * 2]), b = hex_of(h[i * 2 + 1]);
                    ok = a >= 0 && b >= 0;
                    l->hash[i] = (uint8_t)(a << 4 | (b & 15));
                }
            else if (len == 32)
                for (int i = 0; i < 32 && ok; i++) {
                    int c = h[i] | 32, x = c >= 'a' && c <= 'z' ? c - 'a' : h[i] >= '2' && h[i] <= '7' ? h[i] - '2' + 26 : -1;
                    ok = x >= 0;
                    for (int b = 0; b < 5 && ok; b++)
                        if (x >> (4 - b) & 1)
                            l->hash[(i * 5 + b) / 8] |= (uint8_t)(0x80 >> (i * 5 + b) % 8);
                }
            found = ok;
        } else if (!strcmp(key, "dn")) {
            safe_name(l->name, 100, (const uint8_t *)v, n);
        } else if (key[0] == 't' && key[1] == 'r' && (!key[2] || key[2] == '.') && n < TT_URL && l->ntr < TT_TRACKERS) {
            memcpy(l->tr[l->ntr++], v, (size_t)n + 1);
        } else if (!strcmp(key, "x.pe") && n < 64 && l->npeer < 8) {
            memcpy(l->peer[l->npeer++], v, (size_t)n + 1);
        }
    }
    return found ? NULL : "That link doesn't say which torrent it is for (or it is of the newer kind, version 2).";
}
