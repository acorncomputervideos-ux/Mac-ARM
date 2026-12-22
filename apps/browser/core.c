/*
 * Web Browser - the portable core (original code; see core.h).
 */
#include "core.h"

const uint8_t bw_sizes[6] = { 9, 10, 12, 14, 18, 24 };

/* ---- small string helpers (the includer may have no C library) ---- */
static char bw_lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool bw_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
static bool bw_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool bw_digit(char c) { return c >= '0' && c <= '9'; }

static void bw_copy(char *out, int cap, const char *s, int n)
{
    if (cap <= 0)
        return;
    if (n < 0)
        n = (int)strlen(s);
    if (n > cap - 1)
        n = cap - 1;
    memcpy(out, s, (size_t)n);
    out[n] = 0;
}

static void bw_cat(char *out, int cap, const char *s, int n)
{
    int l = (int)strlen(out);
    bw_copy(out + l, cap - l, s, n);
}

/* case-insensitive: does s[0..n) start with the lower-case word w? */
static bool bw_starts(const char *s, size_t n, const char *w)
{
    size_t k = strlen(w);
    if (n < k)
        return false;
    for (size_t i = 0; i < k; i++)
        if (bw_lower(s[i]) != w[i])
            return false;
    return true;
}

static bool bw_eq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (bw_lower(*a) != bw_lower(*b))
            return false;
    return *a == *b;
}

/* ---- Mac Roman ---- */
/* Unicode to Mac Roman for 0x80-0xFF of Mac Roman, from its published
 * mapping (sorted by code point). */
static const struct { uint16_t cp; uint8_t b; } mac_map[] = {
    {0x00a0, 0xca}, {0x00a1, 0xc1}, {0x00a2, 0xa2}, {0x00a3, 0xa3}, {0x00a5, 0xb4}, {0x00a7, 0xa4},
    {0x00a8, 0xac}, {0x00a9, 0xa9}, {0x00aa, 0xbb}, {0x00ab, 0xc7}, {0x00ac, 0xc2}, {0x00ae, 0xa8},
    {0x00af, 0xf8}, {0x00b0, 0xa1}, {0x00b1, 0xb1}, {0x00b4, 0xab}, {0x00b5, 0xb5}, {0x00b6, 0xa6},
    {0x00b7, 0xe1}, {0x00b8, 0xfc}, {0x00ba, 0xbc}, {0x00bb, 0xc8}, {0x00bf, 0xc0}, {0x00c0, 0xcb},
    {0x00c1, 0xe7}, {0x00c2, 0xe5}, {0x00c3, 0xcc}, {0x00c4, 0x80}, {0x00c5, 0x81}, {0x00c6, 0xae},
    {0x00c7, 0x82}, {0x00c8, 0xe9}, {0x00c9, 0x83}, {0x00ca, 0xe6}, {0x00cb, 0xe8}, {0x00cc, 0xed},
    {0x00cd, 0xea}, {0x00ce, 0xeb}, {0x00cf, 0xec}, {0x00d1, 0x84}, {0x00d2, 0xf1}, {0x00d3, 0xee},
    {0x00d4, 0xef}, {0x00d5, 0xcd}, {0x00d6, 0x85}, {0x00d8, 0xaf}, {0x00d9, 0xf4}, {0x00da, 0xf2},
    {0x00db, 0xf3}, {0x00dc, 0x86}, {0x00df, 0xa7}, {0x00e0, 0x88}, {0x00e1, 0x87}, {0x00e2, 0x89},
    {0x00e3, 0x8b}, {0x00e4, 0x8a}, {0x00e5, 0x8c}, {0x00e6, 0xbe}, {0x00e7, 0x8d}, {0x00e8, 0x8f},
    {0x00e9, 0x8e}, {0x00ea, 0x90}, {0x00eb, 0x91}, {0x00ec, 0x93}, {0x00ed, 0x92}, {0x00ee, 0x94},
    {0x00ef, 0x95}, {0x00f1, 0x96}, {0x00f2, 0x98}, {0x00f3, 0x97}, {0x00f4, 0x99}, {0x00f5, 0x9b},
    {0x00f6, 0x9a}, {0x00f7, 0xd6}, {0x00f8, 0xbf}, {0x00f9, 0x9d}, {0x00fa, 0x9c}, {0x00fb, 0x9e},
    {0x00fc, 0x9f}, {0x00ff, 0xd8}, {0x0131, 0xf5}, {0x0152, 0xce}, {0x0153, 0xcf}, {0x0178, 0xd9},
    {0x0192, 0xc4}, {0x02c6, 0xf6}, {0x02c7, 0xff}, {0x02d8, 0xf9}, {0x02d9, 0xfa}, {0x02da, 0xfb},
    {0x02db, 0xfe}, {0x02dc, 0xf7}, {0x02dd, 0xfd}, {0x03a9, 0xbd}, {0x03c0, 0xb9}, {0x2013, 0xd0},
    {0x2014, 0xd1}, {0x2018, 0xd4}, {0x2019, 0xd5}, {0x201a, 0xe2}, {0x201c, 0xd2}, {0x201d, 0xd3},
    {0x201e, 0xe3}, {0x2020, 0xa0}, {0x2021, 0xe0}, {0x2022, 0xa5}, {0x2026, 0xc9}, {0x2030, 0xe4},
    {0x2039, 0xdc}, {0x203a, 0xdd}, {0x2044, 0xda}, {0x20ac, 0xdb}, {0x2122, 0xaa},
    {0x2202, 0xb6}, {0x2206, 0xc6}, {0x220f, 0xb8}, {0x2211, 0xb7}, {0x221a, 0xc3}, {0x221e, 0xb0},
    {0x222b, 0xba}, {0x2248, 0xc5}, {0x2260, 0xad}, {0x2264, 0xb2}, {0x2265, 0xb3}, {0x25ca, 0xd7},
    {0xfb01, 0xde}, {0xfb02, 0xdf},
};

uint8_t bw_mac_roman(uint32_t cp)
{
    if (cp < 0x80)
        return (uint8_t)cp;
    int lo = 0, hi = (int)(sizeof mac_map / sizeof mac_map[0]) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (mac_map[mid].cp == cp)
            return mac_map[mid].b;
        if (mac_map[mid].cp < cp)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    switch (cp) {                       /* near enough */
    case 0x2010: case 0x2011: case 0x2012: case 0x2212: return '-';
    case 0x2032: return '\'';
    case 0x2033: return '"';
    case 0x00ad: case 0x200b: case 0x200c: case 0x200d: case 0xfeff: return 0;   /* invisible */
    case 0x2002: case 0x2003: case 0x2009: case 0x202f: return ' ';
    case 0x00d7: return 'x';
    case 0x2192: return '>';
    case 0x2190: return '<';
    case 0x00b2: return '2';
    case 0x00b3: return '3';
    case 0x00b9: return '1';
    case 0x00bc: case 0x00bd: case 0x00be: return '/';
    }
    return '?';
}

/* ---- URLs ---- */
static int default_port(const char *scheme)
{
    return bw_eq(scheme, "https") ? 443 : bw_eq(scheme, "http") ? 80 : 0;
}

bool bw_url_parse(const char *s, struct bw_url *u)
{
    memset(u, 0, sizeof *u);
    while (bw_space(*s))
        s++;
    int n = (int)strlen(s);
    while (n > 0 && bw_space(s[n - 1]))
        n--;
    if (!n)
        return false;
    /* a scheme: letters, digits, + - . then ':' */
    int k = 0;
    while (k < n && (bw_alpha(s[k]) || (k && (bw_digit(s[k]) || s[k] == '+' || s[k] == '-' || s[k] == '.'))))
        k++;
    const char *rest;
    int rn;
    if (k > 0 && k < n && s[k] == ':' && k < (int)sizeof u->scheme &&
        !(k + 1 < n && bw_digit(s[k + 1]) && !(k + 2 < n && s[k + 1] == '/'))) {   /* not "host:8080" */
        for (int i = 0; i < k; i++)
            u->scheme[i] = bw_lower(s[i]);
        rest = s + k + 1;
        rn = n - k - 1;
    } else {
        bw_copy(u->scheme, sizeof u->scheme, "http", -1);
        rest = s;
        rn = n;
        for (int i = 0; i < rn; i++)
            if (bw_space(rest[i]))
                return false;           /* words, not an address */
    }
    if (bw_eq(u->scheme, "about") || bw_eq(u->scheme, "mailto") || bw_eq(u->scheme, "javascript")) {
        bw_copy(u->path, sizeof u->path, rest, rn);
        return true;
    }
    if (rn >= 2 && rest[0] == '/' && rest[1] == '/') {
        rest += 2;
        rn -= 2;
    }
    /* authority */
    int a = 0;
    while (a < rn && rest[a] != '/' && rest[a] != '?' && rest[a] != '#')
        a++;
    int hs = 0;
    for (int i = 0; i < a; i++)
        if (rest[i] == '@')
            hs = i + 1;                 /* user info is dropped */
    int he = a;
    for (int i = hs; i < a; i++)
        if (rest[i] == ':') {
            he = i;
            int port = 0;
            for (int j = i + 1; j < a; j++) {
                if (!bw_digit(rest[j]))
                    return false;
                port = port * 10 + (rest[j] - '0');
                if (port > 65535)
                    return false;
            }
            u->port = port;
            break;
        }
    if (he - hs >= (int)sizeof u->host)
        return false;
    for (int i = hs; i < he; i++)
        u->host[i - hs] = bw_lower(rest[i]);
    if (!u->host[0] && !bw_eq(u->scheme, "file"))
        return false;
    if (u->port == default_port(u->scheme))
        u->port = 0;
    /* path and query, then the fragment */
    const char *p = rest + a;
    int pn = rn - a;
    int f = 0;
    while (f < pn && p[f] != '#')
        f++;
    if (f < pn)
        bw_copy(u->frag, sizeof u->frag, p + f + 1, pn - f - 1);
    if (f == 0 || p[0] != '/')
        bw_copy(u->path, sizeof u->path, "/", -1);
    bw_cat(u->path, sizeof u->path, p, f);
    return true;
}

void bw_url_format(const struct bw_url *u, char *out, int cap)
{
    out[0] = 0;
    bw_cat(out, cap, u->scheme, -1);
    if (bw_eq(u->scheme, "about") || bw_eq(u->scheme, "mailto") || bw_eq(u->scheme, "javascript")) {
        bw_cat(out, cap, ":", 1);
        bw_cat(out, cap, u->path, -1);
        return;
    }
    bw_cat(out, cap, "://", 3);
    bw_cat(out, cap, u->host, -1);
    if (u->port) {
        char pb[8];
        int n = 0, p = u->port;
        char t[8];
        do
            t[n++] = (char)('0' + p % 10);
        while ((p /= 10));
        pb[0] = ':';
        for (int i = 0; i < n; i++)
            pb[1 + i] = t[n - 1 - i];
        pb[1 + n] = 0;
        bw_cat(out, cap, pb, -1);
    }
    bw_cat(out, cap, u->path, -1);
    if (u->frag[0]) {
        bw_cat(out, cap, "#", 1);
        bw_cat(out, cap, u->frag, -1);
    }
}

/* RFC 3986 5.2.4: remove "." and ".." segments from an absolute path in
 * place (the query, after '?', is left alone). */
static void remove_dots(char *path)
{
    char q[BW_URL_MAX] = "", in[BW_URL_MAX], out[BW_URL_MAX];
    char *qm = path;
    while (*qm && *qm != '?')
        qm++;
    bw_copy(q, sizeof q, qm, -1);
    bw_copy(in, sizeof in, path, (int)(qm - path));
    int on = 0;
    char *p = in;
    while (*p) {
        if (p[0] == '.' && p[1] == '.' && p[2] == '/') {
            p += 3;
        } else if (p[0] == '.' && p[1] == '/') {
            p += 2;
        } else if (p[0] == '/' && p[1] == '.' && p[2] == '/') {
            p += 2;
        } else if (p[0] == '/' && p[1] == '.' && !p[2]) {
            p[1] = 0;
        } else if (p[0] == '/' && p[1] == '.' && p[2] == '.' && (p[3] == '/' || !p[3])) {
            if (p[3]) {
                p += 3;
            } else {
                p += 2;
                *p = '/';
            }
            while (on > 0 && out[on - 1] != '/')
                on--;
            if (on > 0)
                on--;
        } else if ((p[0] == '.' && !p[1]) || (p[0] == '.' && p[1] == '.' && !p[2])) {
            break;
        } else {
            if (*p == '/' && on < BW_URL_MAX - 1)
                out[on++] = *p++;
            while (*p && *p != '/' && on < BW_URL_MAX - 1)
                out[on++] = *p++;
        }
    }
    out[on] = 0;
    bw_copy(path, BW_URL_MAX, on ? out : "/", -1);
    bw_cat(path, BW_URL_MAX, q, -1);
}

void bw_url_resolve(const char *base, const char *ref, char *out, int cap)
{
    struct bw_url b, r;
    while (bw_space(*ref))
        ref++;
    int rl = (int)strlen(ref);
    while (rl > 0 && bw_space(ref[rl - 1]))
        rl--;
    char refc[BW_URL_MAX];
    /* a link's spaces and line breaks are dropped (the standard strips
     * tabs and newlines; inner spaces are percent-encoded) */
    int k = 0;
    for (int i = 0; i < rl && k < (int)sizeof refc - 4; i++) {
        if (ref[i] == '\n' || ref[i] == '\r' || ref[i] == '\t')
            continue;
        if (ref[i] == ' ') {
            refc[k++] = '%';
            refc[k++] = '2';
            refc[k++] = '0';
        } else {
            refc[k++] = ref[i];
        }
    }
    refc[k] = 0;
    if (!bw_url_parse(base, &b)) {
        bw_copy(out, cap, refc, -1);
        return;
    }
    /* has the reference a scheme of its own? */
    int s = 0;
    while (refc[s] && (bw_alpha(refc[s]) || (s && (bw_digit(refc[s]) || refc[s] == '+' || refc[s] == '-' ||
                                                   refc[s] == '.'))))
        s++;
    if (s > 0 && refc[s] == ':') {
        char sch[12];
        bw_copy(sch, sizeof sch, refc, s);
        if ((bw_eq(sch, "http") || bw_eq(sch, "https") || bw_eq(sch, "file")) && bw_url_parse(refc, &r))
            bw_url_format(&r, out, cap);
        else
            bw_copy(out, cap, refc, -1);        /* mailto:, about:, others: as they are */
        return;
    }
    r = b;
    r.frag[0] = 0;
    if (refc[0] == '/' && refc[1] == '/') {
        char t[BW_URL_MAX + 16];
        t[0] = 0;
        bw_cat(t, sizeof t, b.scheme, -1);
        bw_cat(t, sizeof t, ":", 1);
        bw_cat(t, sizeof t, refc, -1);
        if (bw_url_parse(t, &r))
            bw_url_format(&r, out, cap);
        else
            bw_copy(out, cap, t, -1);
        return;
    }
    const char *hash = refc;
    while (*hash && *hash != '#')
        hash++;
    char frag[96] = "";
    if (*hash) {
        bw_copy(frag, sizeof frag, hash + 1, -1);
        *(char *)hash = 0;
    }
    if (!refc[0]) {
        /* the same document */
    } else if (refc[0] == '/') {
        bw_copy(r.path, sizeof r.path, refc, -1);
    } else if (refc[0] == '?') {
        char *q = r.path;
        while (*q && *q != '?')
            q++;
        *q = 0;
        bw_cat(r.path, sizeof r.path, refc, -1);
    } else {
        char *q = r.path;
        while (*q && *q != '?')
            q++;
        *q = 0;
        int l = (int)strlen(r.path);
        while (l > 0 && r.path[l - 1] != '/')
            l--;
        r.path[l] = 0;
        if (!l)
            bw_copy(r.path, sizeof r.path, "/", -1);
        bw_cat(r.path, sizeof r.path, refc, -1);
    }
    remove_dots(r.path);
    bw_copy(r.frag, sizeof r.frag, frag, -1);
    bw_url_format(&r, out, cap);
}

void bw_url_encode(char *out, int cap, const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    int n = (int)strlen(out);
    for (; *s && n < cap - 4; s++) {
        uint8_t c = (uint8_t)*s;
        if (bw_alpha((char)c) || bw_digit((char)c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out[n++] = (char)c;
        } else if (c == ' ') {
            out[n++] = '+';
        } else {
            out[n++] = '%';
            out[n++] = hex[c >> 4];
            out[n++] = hex[c & 15];
        }
    }
    out[n] = 0;
}

/* ---- HTTP ---- */
int bw_http_head(const char *buf, size_t n, struct bw_http *h)
{
    memset(h, 0, sizeof *h);
    h->length = -1;
    size_t end = 0, body = 0;
    for (size_t i = 0; i + 1 < n; i++) {
        if (buf[i] == '\n' && buf[i + 1] == '\n') {
            end = i;
            body = i + 2;
            break;
        }
        if (i + 3 < n && buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            end = i;
            body = i + 4;
            break;
        }
    }
    if (!body)
        return n > 65536 ? -1 : (n >= 5 && !bw_starts(buf, n, "http/") ? -1 : 0);
    if (!bw_starts(buf, end, "http/"))
        return -1;
    size_t i = 5;
    while (i < end && buf[i] != ' ')
        i++;
    while (i < end && buf[i] == ' ')
        i++;
    int st = 0, nd = 0;
    while (i < end && bw_digit(buf[i]) && nd < 3) {
        st = st * 10 + (buf[i++] - '0');
        nd++;
    }
    if (nd != 3)
        return -1;
    h->status = st;
    /* header lines */
    while (i < end && buf[i] != '\n')
        i++;
    while (i < end) {
        i++;                                    /* past '\n' */
        size_t ls = i;
        while (i < end && buf[i] != '\n')
            i++;
        size_t le = i;
        if (le > ls && buf[le - 1] == '\r')
            le--;
        size_t c = ls;
        while (c < le && buf[c] != ':')
            c++;
        if (c >= le)
            continue;
        size_t v = c + 1;
        while (v < le && (buf[v] == ' ' || buf[v] == '\t'))
            v++;
        const char *name = buf + ls;
        size_t nl = c - ls;
        const char *val = buf + v;
        int vl = (int)(le - v);
        if (nl == 8 && bw_starts(name, nl, "location")) {
            bw_copy(h->location, sizeof h->location, val, vl);
        } else if (nl == 12 && bw_starts(name, nl, "content-type")) {
            int k = 0;
            while (k < vl && val[k] != ';' && !bw_space(val[k]))
                k++;
            bw_copy(h->ctype, sizeof h->ctype, val, k);
            for (char *p = h->ctype; *p; p++)
                *p = bw_lower(*p);
            for (int j = k; j + 8 <= vl; j++)
                if (bw_starts(val + j, (size_t)(vl - j), "charset=")) {
                    int s2 = j + 8, e2;
                    if (s2 < vl && (val[s2] == '"' || val[s2] == '\''))
                        s2++;
                    e2 = s2;
                    while (e2 < vl && val[e2] != ';' && val[e2] != '"' && val[e2] != '\'' && !bw_space(val[e2]))
                        e2++;
                    bw_copy(h->charset, sizeof h->charset, val + s2, e2 - s2);
                    for (char *p = h->charset; *p; p++)
                        *p = bw_lower(*p);
                    break;
                }
        } else if (nl == 17 && bw_starts(name, nl, "transfer-encoding")) {
            for (int j = 0; j + 7 <= vl; j++)
                if (bw_starts(val + j, (size_t)(vl - j), "chunked"))
                    h->chunked = true;
        } else if (nl == 19 && bw_starts(name, nl, "content-disposition")) {
            h->attachment = bw_starts(val, (size_t)vl, "attachment");
            for (int j = 0; j + 9 <= vl; j++)
                if (bw_starts(val + j, (size_t)(vl - j), "filename=")) {
                    int s2 = j + 9, e2;
                    char q = s2 < vl && val[s2] == '"' ? '"' : ';';
                    if (q == '"')
                        s2++;
                    for (e2 = s2; e2 < vl && val[e2] != q; e2++)
                        ;
                    bw_copy(h->filename, sizeof h->filename, val + s2, e2 - s2);
                    break;
                }
        } else if (nl == 14 && bw_starts(name, nl, "content-length")) {
            long l = 0;
            int j = 0;
            for (; j < vl && bw_digit(val[j]) && l < 1000000000L; j++)
                l = l * 10 + (val[j] - '0');
            if (j > 0)
                h->length = l;
        }
    }
    return (int)body;
}

static int hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

size_t bw_http_dechunk(char *body, size_t n)
{
    size_t in = 0, out = 0;
    while (in < n) {
        size_t size = 0;
        int digits = 0;
        while (in < n && hexval(body[in]) >= 0) {
            if (size < ((size_t)1 << 40))
                size = size * 16 + (size_t)hexval(body[in]);
            in++;
            digits++;
        }
        if (!digits)
            break;
        while (in < n && body[in] != '\n')      /* chunk extensions, CR */
            in++;
        in++;
        if (!size || in >= n)
            break;
        if (size > n - in)
            size = n - in;                      /* cut short: keep what came */
        memmove(body + out, body + in, size);
        out += size;
        in += size;
        while (in < n && (body[in] == '\r' || body[in] == '\n'))
            in++;
    }
    return out;
}

size_t bw_chunk_feed(struct bw_chunks *c, char *d, size_t n)
{
    enum { SIZE, REST, DATA, AFTER };
    size_t out = 0;
    for (size_t i = 0; i < n && !c->done;) {
        if (c->state == DATA) {
            size_t k = c->left < n - i ? c->left : n - i;
            memmove(d + out, d + i, k);
            out += k;
            i += k;
            c->left -= (uint32_t)k;
            if (!c->left)
                c->state = AFTER;
            continue;
        }
        char ch = d[i++];
        if (c->state == AFTER && (ch == '\r' || ch == '\n'))
            continue;
        if (c->state == AFTER)
            c->state = SIZE;
        if (c->state == SIZE) {
            int v = hexval(ch);
            if (v >= 0 && c->left < 0x8000000u) {
                c->left = c->left * 16 + (uint32_t)v;
                c->any = true;
                continue;
            }
            if (!c->any || v >= 0) {
                c->done = true;
                break;
            }
            c->state = REST;
        }
        if (ch == '\n') {                       /* the size's line is over */
            c->any = false;
            c->done = !c->left;
            c->state = DATA;
        }
    }
    return out;
}

/* ---- colours ---- */
static const struct { const char *name; uint32_t rgb; } colours[] = {
    {"black", 0}, {"white", 0xffffff}, {"red", 0xff0000}, {"green", 0x008000}, {"blue", 0x0000ff}, {"yellow", 0xffff00},
    {"gray", 0x808080}, {"grey", 0x808080}, {"silver", 0xc0c0c0}, {"maroon", 0x800000}, {"purple", 0x800080},
    {"fuchsia", 0xff00ff}, {"magenta", 0xff00ff}, {"lime", 0x00ff00}, {"olive", 0x808000}, {"navy", 0x000080},
    {"teal", 0x008080}, {"aqua", 0x00ffff}, {"cyan", 0x00ffff}, {"orange", 0xffa500}, {"pink", 0xffc0cb},
    {"brown", 0xa52a2a}, {"gold", 0xffd700}, {"darkblue", 0x00008b}, {"darkgreen", 0x006400}, {"darkred", 0x8b0000},
    {"darkgray", 0xa9a9a9}, {"darkgrey", 0xa9a9a9}, {"lightgray", 0xd3d3d3}, {"lightgrey", 0xd3d3d3},
    {"lightblue", 0xadd8e6}, {"lightyellow", 0xffffe0}, {"lightgreen", 0x90ee90}, {"skyblue", 0x87ceeb},
    {"steelblue", 0x4682b4}, {"royalblue", 0x4169e1}, {"indigo", 0x4b0082}, {"violet", 0xee82ee}, {"crimson", 0xdc143c},
    {"tomato", 0xff6347}, {"beige", 0xf5f5dc}, {"ivory", 0xfffff0}, {"tan", 0xd2b48c}, {"khaki", 0xf0e68c},
    {"whitesmoke", 0xf5f5f5}, {"dimgray", 0x696969}, {"dimgrey", 0x696969}, {"transparent", 0xffffffff},
};

/* A number of rgb() or hsl(), past what is before it; per cent as `of` says. */
static bool colour_part(const char **s, int of, int *v)
{
    const char *p = *s;
    int d = 0, tenths = 0;
    while (*p && *p != ')' && !bw_digit(*p) && *p != '.')
        p++;
    if (!bw_digit(*p) && *p != '.')
        return false;
    while (bw_digit(*p))
        d = d > 999 ? d : d * 10 + (*p - '0'), p++;
    if (*p == '.' && bw_digit(p[1]))
        for (tenths = p[1] - '0', p++; bw_digit(*p); p++)
            ;
    *v = *p == '%' ? (d * 10 + tenths) * of / 1000 : of == 10 ? d * 10 + tenths : d;    /* (10: how solid it is) */
    while (*p && *p != ',' && *p != ' ' && *p != ')' && *p != '/')
        p++;
    *s = p;
    return true;
}

static int hue_part(int lo, int hi, int h)     /* CSS Color: one of red, green and blue from a hue */
{
    h = (h % 360 + 360) % 360;
    return h < 60 ? lo + (hi - lo) * h / 60 : h < 180 ? hi : h < 240 ? lo + (hi - lo) * (240 - h) / 60 : lo;
}

bool bw_colour(const char *s, uint32_t *rgb)
{
    while (bw_space(*s))
        s++;
    int n = 0;
    uint32_t v = 0;
    const char *h = *s == '#' ? s + 1 : s;
    while (n < 9 && hexval(h[n]) >= 0)
        v = v << 4 | (uint32_t)hexval(h[n++]);
    if ((n == 3 || n == 6 || ((n == 4 || n == 8) && *s == '#')) && !bw_alpha(h[n]) && !bw_digit(h[n]) && (*s == '#' || n == 6)) {
        if (n == 4 || n == 8) {                 /* the last says how solid it is: hardly there is not there */
            if ((v & 15) < 8 && (n == 4 || (v & 255) < 128))
                return false;
            v >>= n == 4 ? 4 : 8;
            n = n == 4 ? 3 : 6;
        }
        *rgb = n == 6 ? v : (v >> 8) * 0x110000 | (v >> 4 & 15) * 0x1100 | (v & 15) * 0x11;
        return true;
    }
    bool hsl = bw_starts(s, strlen(s), "hsl");
    if (hsl || bw_starts(s, strlen(s), "rgb")) {
        int c[3], solid;
        for (n = 0; n < 3; n++)
            if (!colour_part(&s, hsl ? 1000 : 255, &c[n]))
                return false;
        if (colour_part(&s, 10, &solid) && solid < 5)
            return false;
        if (hsl) {
            int l = c[2] > 1000 ? 1000 : c[2], sat = c[1] > 1000 ? 1000 : c[1];
            int hi = l <= 500 ? l * (1000 + sat) / 1000 : l + sat - l * sat / 1000, lo = 2 * l - hi, hue = c[0] % 360;
            c[0] = hue_part(lo, hi, hue + 120) * 255 / 1000;
            c[1] = hue_part(lo, hi, hue) * 255 / 1000;
            c[2] = hue_part(lo, hi, hue - 120) * 255 / 1000;
        }
        v = 0;
        for (n = 0; n < 3; n++)
            v = v << 8 | (uint32_t)(c[n] > 255 ? 255 : c[n] < 0 ? 0 : c[n]);
        *rgb = v;
        return true;
    }
    for (n = 0; bw_alpha(s[n]); n++)
        ;
    for (unsigned i = 0; i < sizeof colours / sizeof colours[0]; i++)
        if ((int)strlen(colours[i].name) == n && bw_starts(s, (size_t)n, colours[i].name)) {
            *rgb = colours[i].rgb;
            return colours[i].rgb != 0xffffffff;
        }
    return false;
}

/* ---- character references (the common named ones) ---- */
static const struct { const char *name; uint16_t cp; } entities[] = {
    {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", 0xa0},
    {"copy", 0xa9}, {"reg", 0xae}, {"trade", 0x2122}, {"hellip", 0x2026}, {"mdash", 0x2014},
    {"ndash", 0x2013}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"ldquo", 0x201c}, {"rdquo", 0x201d},
    {"sbquo", 0x201a}, {"bdquo", 0x201e}, {"laquo", 0xab}, {"raquo", 0xbb}, {"lsaquo", 0x2039},
    {"rsaquo", 0x203a}, {"bull", 0x2022}, {"middot", 0xb7}, {"deg", 0xb0}, {"plusmn", 0xb1},
    {"times", 0xd7}, {"divide", 0xf7}, {"euro", 0x20ac}, {"pound", 0xa3}, {"yen", 0xa5},
    {"cent", 0xa2}, {"sect", 0xa7}, {"para", 0xb6}, {"dagger", 0x2020}, {"Dagger", 0x2021},
    {"iexcl", 0xa1}, {"iquest", 0xbf}, {"shy", 0xad}, {"micro", 0xb5}, {"frac12", 0xbd},
    {"frac14", 0xbc}, {"frac34", 0xbe}, {"le", 0x2264}, {"ge", 0x2265}, {"ne", 0x2260},
    {"infin", 0x221e}, {"pi", 0x3c0}, {"Omega", 0x3a9}, {"larr", 0x2190}, {"rarr", 0x2192},
    {"Auml", 0xc4}, {"Ouml", 0xd6}, {"Uuml", 0xdc}, {"auml", 0xe4}, {"ouml", 0xf6}, {"uuml", 0xfc},
    {"szlig", 0xdf}, {"Aring", 0xc5}, {"aring", 0xe5}, {"AElig", 0xc6}, {"aelig", 0xe6},
    {"Oslash", 0xd8}, {"oslash", 0xf8}, {"Ccedil", 0xc7}, {"ccedil", 0xe7}, {"Ntilde", 0xd1},
    {"ntilde", 0xf1}, {"eacute", 0xe9}, {"Eacute", 0xc9}, {"egrave", 0xe8}, {"Egrave", 0xc8},
    {"ecirc", 0xea}, {"euml", 0xeb}, {"aacute", 0xe1}, {"Aacute", 0xc1}, {"agrave", 0xe0},
    {"Agrave", 0xc0}, {"acirc", 0xe2}, {"atilde", 0xe3}, {"iacute", 0xed}, {"igrave", 0xec},
    {"icirc", 0xee}, {"iuml", 0xef}, {"oacute", 0xf3}, {"Oacute", 0xd3}, {"ograve", 0xf2},
    {"ocirc", 0xf4}, {"otilde", 0xf5}, {"uacute", 0xfa}, {"Uacute", 0xda}, {"ugrave", 0xf9},
    {"ucirc", 0xfb}, {"yuml", 0xff}, {"oelig", 0x153}, {"OElig", 0x152}, {"thinsp", 0x2009},
    {"ensp", 0x2002}, {"emsp", 0x2003}, {"zwnj", 0x200c}, {"zwj", 0x200d}, {"prime", 0x2032},
};

/* Windows-1252's 0x80-0x9F (0: unused) */
static const uint16_t cp1252[32] = { 0x20ac, 0, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160,
                                     0x2039, 0x152, 0, 0x17d, 0, 0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022,
                                     0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0, 0x17e, 0x178 };

/* A character reference at s[0..n) (s[0] == '&'): its code point and
 * length, or 0 if it isn't one. */
static int char_ref(const char *s, size_t n, uint32_t *cp)
{
    if (n < 3)
        return 0;
    if (s[1] == '#') {
        size_t i = 2;
        uint32_t v = 0;
        int nd = 0;
        if (i < n && (s[i] == 'x' || s[i] == 'X')) {
            i++;
            while (i < n && hexval(s[i]) >= 0 && nd < 8) {
                v = v * 16 + (uint32_t)hexval(s[i++]);
                nd++;
            }
        } else {
            while (i < n && bw_digit(s[i]) && nd < 8) {
                v = v * 10 + (uint32_t)(s[i++] - '0');
                nd++;
            }
        }
        if (!nd)
            return 0;
        if (i < n && s[i] == ';')
            i++;
        if (v >= 0x80 && v <= 0x9f)            /* Windows-1252 numbers, as browsers read them */
            v = cp1252[v - 0x80] ? cp1252[v - 0x80] : '?';
        *cp = v ? v : '?';
        return (int)i;
    }
    size_t i = 1;
    while (i < n && i < 10 && (bw_alpha(s[i]) || bw_digit(s[i])))
        i++;
    size_t len = i - 1;
    if (!len)
        return 0;
    for (unsigned k = 0; k < sizeof entities / sizeof entities[0]; k++) {
        const char *nm = entities[k].name;
        if (strlen(nm) == len && !memcmp(nm, s + 1, len)) {
            *cp = entities[k].cp;
            return (int)(i < n && s[i] == ';' ? i + 1 : i);
        }
    }
    return 0;
}

/* Decode s[0..n) (in cs, with character references if refs) to Mac
 * Roman in out (at most cap): its length. */
static int decode(const char *s, size_t n, enum bw_charset cs, bool refs, char *out, int cap)
{
    int o = 0;
    for (size_t i = 0; i < n && o < cap;) {
        uint8_t c = (uint8_t)s[i];
        uint32_t cp;
        if (c == '&' && refs) {
            int l = char_ref(s + i, n - i, &cp);
            if (l) {
                i += (size_t)l;
                uint8_t m = bw_mac_roman(cp);
                if (m)
                    out[o++] = (char)m;
                continue;
            }
        }
        if (c < 0x80 || cs == BW_MACROMAN) {
            out[o++] = (char)c;
            i++;
            continue;
        }
        if (cs == BW_LATIN1) {
            cp = c >= 0x80 && c <= 0x9f ? (cp1252[c - 0x80] ? cp1252[c - 0x80] : '?') : c;
            uint8_t m = bw_mac_roman(cp);
            if (m)
                out[o++] = (char)m;
            i++;
            continue;
        }
        /* UTF-8 */
        int extra = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (!extra) {
            out[o++] = '?';
            i++;
            continue;
        }
        cp = c & (0x3f >> extra);
        bool ok = true;
        for (int k = 1; k <= extra; k++) {
            if (i + (size_t)k >= n || ((uint8_t)s[i + (size_t)k] & 0xc0) != 0x80) {
                ok = false;
                break;
            }
            cp = cp << 6 | ((uint8_t)s[i + (size_t)k] & 0x3f);
        }
        if (!ok) {
            out[o++] = '?';
            i++;
            continue;
        }
        i += (size_t)extra + 1;
        uint8_t m = bw_mac_roman(cp);
        if (m)
            out[o++] = (char)m;
    }
    return o;
}

enum bw_charset bw_guess_charset(const char *html, size_t n, const char *http_charset)
{
    char cs[32] = "";
    if (http_charset && http_charset[0]) {
        bw_copy(cs, sizeof cs, http_charset, -1);
    } else {
        size_t lim = n < 2048 ? n : 2048;
        for (size_t i = 0; i + 8 < lim; i++)
            if (bw_starts(html + i, lim - i, "charset=")) {
                size_t s = i + 8, e;
                if (s < lim && (html[s] == '"' || html[s] == '\''))
                    s++;
                e = s;
                while (e < lim && e - s < 30 && (bw_alpha(html[e]) || bw_digit(html[e]) || html[e] == '-' ||
                                                 html[e] == '_'))
                    e++;
                bw_copy(cs, sizeof cs, html + s, (int)(e - s));
                break;
            }
    }
    if (cs[0]) {
        if (bw_eq(cs, "utf-8") || bw_eq(cs, "utf8"))
            return BW_UTF8;
        if (bw_eq(cs, "macintosh") || bw_eq(cs, "x-mac-roman") || bw_eq(cs, "mac"))
            return BW_MACROMAN;
        return BW_LATIN1;           /* iso-8859-1, windows-1252, us-ascii, ... */
    }
    /* valid UTF-8 with something beyond ASCII: UTF-8 */
    bool multi = false;
    for (size_t i = 0; i < n;) {
        uint8_t c = (uint8_t)html[i];
        if (c < 0x80) {
            i++;
            continue;
        }
        int extra = c >= 0xf0 && c < 0xf8 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 && c < 0xe0 ? 1 : -1;
        if (extra < 0 || i + (size_t)extra >= n)
            return BW_LATIN1;
        for (int k = 1; k <= extra; k++)
            if (((uint8_t)html[i + (size_t)k] & 0xc0) != 0x80)
                return BW_LATIN1;
        multi = true;
        i += (size_t)extra + 1;
    }
    (void)multi;
    return BW_UTF8;
}

#include "style.c"

/* ---- layout ---- */
#define MARGIN 10
#define INDENT 30
#define LEADING 2

enum { SIZE_9, SIZE_10, SIZE_12, SIZE_14, SIZE_18, SIZE_24 };

/* How things look now. An element's end brings back the look from before it. */
struct look {
    int bold, italic, uline, mono, small, big, center, ralign, grey, pre;
    int head;                   /* 1-6: in <hN> */
    int px;                     /* the size of text as style sheets count it */
    int fam;                    /* 1 + the family asked for, 0: none */
    int left, right;            /* the edges for text (indents) */
    int nlists;
    bool thin, plain;           /* a heading not bold; links not underlined */
    bool dots;                  /* lists have bullets and numbers */
    bool row;                   /* the items of this list go side by side */
    bool has_rgb, link_rgb;     /* a colour was asked for; inside the link */
    uint8_t casing;             /* enum CASE_ */
    uint32_t rgb, bg;           /* the colour; what is behind */
};

/* The elements the reader is inside, the outermost first. */
struct el {
    struct who who;             /* for selectors; tag 0: ended already, out of turn */
    char name[12];
    struct look was;            /* the look before it */
    int fill, frame;            /* its background's and edge's runs, -1: none */
    int32_t under;              /* the line below it, or NO_COLOUR */
    int32_t under_x, under_w;
    int pad;                    /* space inside its lower edge */
    int gap;                    /* and below it; -1: as usual */
    bool side, block;           /* it goes on in the line; it stands alone though its kind doesn't */
};
#define MAX_DEPTH 200
static struct el els[MAX_DEPTH];
static const struct who *css_above(int k) { return &els[k].who; }

struct lay {
    struct bw_doc *d;
    enum bw_charset cs;
    struct look k;
    int x;                      /* where the next word goes */
    int32_t y;                  /* the top of the line being filled */
    int line_start;             /* the line's first run */
    bool space;                 /* a collapsed space is waiting */
    int gap;                    /* space wanted above the next line */
    bool started;               /* something has been laid out */
    bool loose;                 /* what comes may begin a line, though no space is before it */
    bool wrap;                  /* a text file: its long lines go on below */
    bool pre_start;             /* just after <pre>: a newline here is dropped */
    int link;                   /* the current link, -1: none */
    bool seen;                  /* its page has been read before */
    int skip;                   /* inside script, style, head, select... */
    int title;                  /* in <title> */
    int form;                   /* the current form, -1 */
    int lists[8];               /* -1: <ul>, else the next number of an <ol> */
    int cells;                  /* cells so far in this table row */
    uint32_t text, linkc;       /* the page's own two colours */
    int nels, base;             /* elements it is inside; those before base aren't this reader's to end */
    const struct sty *st;       /* what the style sheets say of the element being opened */
    int edge_gap;               /* what they say of the space at its edge, -1: nothing */
    bool side;                  /* it goes on in the line */
    int nest;                   /* tables this is in */
    bool measuring;             /* only finding out how wide it wants to be: */
    int min, max;               /* ... at least, and with room for everything */
    int wrapped;                /* enum bw_join: why this line began */
    int button;                 /* in <button>: its label is being collected */
    char label[64];
    int label_n;
};
static const struct sty no_style;

static uint8_t cur_style(const struct lay *l)
{
    int fam = l->k.mono ? BW_MONO : l->k.fam ? l->k.fam - 1 : l->k.head ? BW_HEAD : BW_SERIF, px = l->k.px;
    int size = px <= 11 ? SIZE_9 : px <= 13 ? SIZE_10 : px <= 17 ? SIZE_12 : px <= 20 ? SIZE_14 : px <= 27 ? SIZE_18 : SIZE_24;
    size += l->k.big - l->k.small - (l->k.mono && !l->k.head) + l->d->zoom;
    if (size < SIZE_9)
        size = SIZE_9;
    if (size > SIZE_24)
        size = SIZE_24;
    int face = (l->k.bold || (l->k.head && !l->k.thin) ? BW_BOLD : 0) | (l->k.italic ? BW_ITALIC : 0) |
               (l->k.uline || (l->link >= 0 && !l->k.plain) ? BW_ULINE : 0);
    return BW_STYLE(fam, size, face);
}

static int cur_colour(const struct lay *l)
{
    return l->link >= 0 ? BW_LINK : l->k.grey ? BW_GREY : BW_BLACK;
}

static int light(uint32_t c) { return (int)((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10; }

/* The colour for text: what the page asks for, as long as it can be read
 * on what is behind it (which this browser may not have drawn). */
static uint32_t cur_rgb(const struct lay *l)
{
    bool link = l->link >= 0;
    uint32_t c = link ? (l->k.link_rgb ? l->k.rgb : l->seen ? 0x6a2a8c : l->linkc) : l->k.has_rgb ? l->k.rgb : l->k.grey ? 0x707070 : l->text;
    int d = light(c) - light(l->k.bg);
    if (d > -60 && d < 60)
        c = light(l->k.bg) > 128 ? (link ? 0x0000cc : 0x000000) : (link ? 0x99ccff : 0xffffff);
    return c;
}

static uint32_t pool_add(struct lay *l, const char *s, int n)
{
    struct bw_doc *d = l->d;
    if (d->pool_n + (uint32_t)n + 1 > d->pool_cap) {
        d->truncated = true;
        return 0;
    }
    uint32_t at = d->pool_n;
    memcpy(d->pool + at, s, (size_t)n);
    d->pool[at + (uint32_t)n] = 0;
    d->pool_n += (uint32_t)n + 1;
    return at;
}

static struct bw_run *new_run(struct lay *l)
{
    struct bw_doc *d = l->d;
    if (d->nruns >= d->runs_cap) {
        d->truncated = true;
        return NULL;
    }
    struct bw_run *r = &d->runs[d->nruns++];
    memset(r, 0, sizeof *r);
    r->link = -1;
    r->input = -1;
    r->image = -1;
    r->rgb = cur_rgb(l);
    r->join = (uint8_t)(l->line_start == d->nruns - 1 ? l->wrapped : BW_APART);
    return r;
}

static bool is_text(const struct bw_run *r) { return r->kind == BW_TEXT || r->kind == BW_BULLET; }

/* Finish the line being filled: give its runs their baseline, centre it. */
static void end_line(struct lay *l)
{
    struct bw_doc *d = l->d;
    int asc = 0, desc = 0;
    int a, ds;
    d->metrics(d->ctx, cur_style(l), &a, &ds);
    bool any = l->line_start < d->nruns;
    if (!any) {
        asc = a;
        desc = ds;
    }
    int32_t maxx = 0;
    for (int i = l->line_start; i < d->nruns; i++) {
        struct bw_run *r = &d->runs[i];
        int ra, rd;
        if (is_text(r)) {
            d->metrics(d->ctx, r->style, &ra, &rd);
        } else {
            ra = r->h - 3;              /* boxes sit on the baseline, a little below */
            rd = 3;
        }
        if (ra > asc)
            asc = ra;
        if (rd > desc)
            desc = rd;
        if (r->x + r->w > maxx)
            maxx = r->x + r->w;
    }
    if (l->measuring && maxx > l->max)
        l->max = (int)maxx;
    int shift = !any || l->measuring ? 0 : l->k.ralign ? l->k.right - (int)maxx : l->k.center ? (l->k.right - (int)maxx) / 2 : 0;
    if (shift < 0)
        shift = 0;
    for (int i = l->line_start; i < d->nruns; i++) {
        struct bw_run *r = &d->runs[i];
        r->x += shift;
        if (is_text(r))
            r->y = l->y + asc;
        else if (r->kind == BW_RULE)
            r->y = l->y + (asc + desc) / 2;
        else
            r->y = l->y + asc - (r->h - 3);
        if (r->x + r->w > d->width && !l->measuring)
            d->width = r->x + r->w;
    }
    l->y += asc + desc + LEADING;
    l->line_start = d->nruns;
    l->x = l->k.left;
    l->space = false;
    l->wrapped = BW_APART;
}

static bool line_empty(const struct lay *l)
{
    return l->line_start >= l->d->nruns;
}

/* Before content: the gap a block asked for. */
static void place_gap(struct lay *l)
{
    if (line_empty(l) && l->gap) {
        if (l->started)
            l->y += l->gap;
        l->gap = 0;
    }
    l->started = true;
}

/* Only its bullet or number so far? */
static bool only_bullet(const struct lay *l)
{
    const struct bw_run *r = &l->d->runs[l->line_start];
    return l->line_start == l->d->nruns - 1 && l->x == l->k.left && (r->kind == BW_BULLET || r->kind == BW_TEXT) && r->x + r->w <= l->k.left;
}

static void block(struct lay *l, int gap)
{
    if (l->side) {                              /* beside what is there already */
        if (!line_empty(l))
            l->x += 12;
        l->space = false;
        return;
    }
    if (!line_empty(l) && only_bullet(l))
        return;
    if (!line_empty(l))
        end_line(l);
    if (gap > l->gap)
        l->gap = gap;
    l->x = l->k.left;
    l->space = false;
}

/* A word that follows right after the last one, as the comma after
 * "<b>so</b>," does, and has no room on the line: the word it belongs to
 * goes to the next line with it. */
static void take_along(struct lay *l)
{
    struct bw_doc *d = l->d;
    struct bw_run *r = &d->runs[d->nruns - 1], tail = *r;
    if (r->kind != BW_TEXT || r->x + r->w != l->x)
        return;
    int k = r->len;
    while (k > 0 && d->pool[r->text + (uint32_t)k - 1] != ' ')
        k--;
    if (k > 0) {
        d->pool[r->text + (uint32_t)k - 1] = 0;
        r->len = (uint16_t)(k - 1);
        r->w = d->measure(d->ctx, r->style, d->pool + r->text, r->len);
        tail.text += (uint32_t)k;
        tail.len = (uint16_t)(tail.len - k);
        tail.w = d->measure(d->ctx, r->style, d->pool + tail.text, tail.len);
        l->x = r->x + r->w;
    } else if (d->nruns - 2 >= l->line_start && r[-1].x + r[-1].w < r->x && r[-1].kind != BW_BULLET) {
        d->nruns--;
        l->x = r[-1].x + r[-1].w;
    } else {
        return;
    }
    end_line(l);
    l->wrapped = BW_WRAPPED;
    struct bw_run *to = new_run(l);
    if (!to)
        return;
    tail.join = to->join;
    tail.x = l->x;
    *to = tail;
    l->x += tail.w;
}

static void add_word(struct lay *l, const char *w, int n)
{
    struct bw_doc *d = l->d;
    uint8_t st = cur_style(l);
    int sw = l->space && !line_empty(l) ? d->measure(d->ctx, st, " ", 1) : 0;
    int ww = d->measure(d->ctx, st, w, n);
    if (!line_empty(l) && !l->space && !l->k.pre && !l->loose && l->x + ww > l->k.right)
        take_along(l);
    if (!line_empty(l) && l->x + sw + ww > l->k.right && !l->k.pre) {
        end_line(l);
        l->wrapped = BW_WRAPPED;
        sw = 0;
    }
    if (l->measuring && l->k.left + ww > l->min)
        l->min = l->k.left + ww;
    /* a word too long for a line: cut it */
    while (line_empty(l) && !l->k.pre && ww > l->k.right - l->k.left && n > 1) {
        int fit = n - 1;
        while (fit > 1 && d->measure(d->ctx, st, w, fit) > l->k.right - l->k.left)
            fit--;
        add_word(l, w, fit);
        end_line(l);
        if (d->truncated)
            return;
        l->wrapped = BW_CUT;
        w += fit;
        n -= fit;
        ww = d->measure(d->ctx, st, w, n);
    }
    place_gap(l);
    /* join the last run when it has the same look and is on this line */
    struct bw_run *last = d->nruns > l->line_start ? &d->runs[d->nruns - 1] : NULL;
    if (last && last->kind == BW_TEXT && last->style == st && last->link == l->link &&
        last->colour == cur_colour(l) && last->rgb == cur_rgb(l) && last->text + last->len + 1 == d->pool_n && last->len + n + 1 < 60000 &&
        last->x + last->w == l->x) {
        uint32_t need = (uint32_t)(sw ? 1 : 0) + (uint32_t)n;
        if (d->pool_n + need > d->pool_cap) {
            d->truncated = true;
            return;
        }
        d->pool_n--;                            /* over its NUL */
        if (sw)
            d->pool[d->pool_n++] = ' ';
        memcpy(d->pool + d->pool_n, w, (size_t)n);
        d->pool_n += (uint32_t)n;
        d->pool[d->pool_n++] = 0;
        last->len = (uint16_t)(last->len + (sw ? 1 : 0) + n);
        last->w += sw + ww;
        l->x += sw + ww;
        l->space = false;
        return;
    }
    l->x += sw;
    struct bw_run *r = new_run(l);
    if (!r)
        return;
    r->kind = BW_TEXT;
    r->style = st;
    r->colour = (uint8_t)cur_colour(l);
    r->link = (int16_t)l->link;
    r->text = pool_add(l, w, n);
    r->len = (uint16_t)n;
    r->x = l->x;
    r->w = ww;
    int a, ds;
    d->metrics(d->ctx, st, &a, &ds);
    r->h = a + ds;
    l->x += ww;
    l->space = false;
}

/* A piece of a line of text as it was typed. */
static void add_pre(struct lay *l, const char *s, int n)
{
    struct bw_doc *d = l->d;
    uint8_t st = cur_style(l);
    while (l->wrap && l->x + d->measure(d->ctx, st, s, n) > l->k.right && !d->truncated) {
        int fit = 0, over = n;                  /* so much fits; so much doesn't */
        while (over - fit > 1) {
            int k = (fit + over) / 2;
            if (l->x + d->measure(d->ctx, st, s, k) > l->k.right)
                over = k;
            else
                fit = k;
        }
        int k = fit;
        while (k > fit - 40 && k > 0 && s[k - 1] != ' ')
            k--;
        if (k > 0 && k > fit - 40)
            fit = k;                            /* better between words */
        if (!fit && line_empty(l))
            fit = 1;
        if (fit)
            add_word(l, s, fit);
        end_line(l);
        l->wrapped = BW_CUT;
        s += fit;
        n -= fit;
    }
    if (n)
        add_word(l, s, n);
}

/* Text between tags, already in Mac Roman. */
static void add_text(struct lay *l, const char *s, int n)
{
    if (l->button) {
        for (int i = 0; i < n && l->label_n < (int)sizeof l->label - 1; i++)
            if (!(bw_space(s[i]) && (!l->label_n || l->label[l->label_n - 1] == ' ')))
                l->label[l->label_n++] = bw_space(s[i]) ? ' ' : s[i];
        return;
    }
    if (l->k.pre) {
        int i = 0;
        if (l->pre_start && n) {            /* HTML drops a newline right after <pre> */
            l->pre_start = false;
            if (s[0] == '\r')
                i++;
            if (i < n && s[i] == '\n')
                i++;
        }
        while (i < n) {
            int j = i;
            while (j < n && s[j] != '\n' && s[j] != '\r')
                j++;
            /* tabs to spaces (8 columns), and a long line in pieces */
            char buf[512];
            int bn = 0, col = 0;
            for (int k = i; k < j && !l->d->truncated; k++) {
                if (s[k] == '\t') {
                    do
                        buf[bn++] = ' ';
                    while (++col % 8);
                } else {
                    buf[bn++] = s[k];
                    col++;
                }
                if (bn > (int)sizeof buf - 9 || k == j - 1) {
                    add_pre(l, buf, bn);
                    bn = 0;
                }
            }
            if (j < n) {
                if (s[j] == '\r' && j + 1 < n && s[j + 1] == '\n')
                    j++;
                if (line_empty(l)) {
                    place_gap(l);
                    int a, ds;
                    l->d->metrics(l->d->ctx, cur_style(l), &a, &ds);
                    l->y += a + ds + LEADING;
                    l->wrapped = BW_APART;
                } else {
                    end_line(l);
                }
                j++;
            }
            i = j;
            if (l->d->truncated)
                return;
        }
        return;
    }
    int i = 0;
    while (i < n) {
        if (bw_space(s[i])) {
            l->space = true;
            i++;
            continue;
        }
        int j = i;
        while (j < n && !bw_space(s[j]))
            j++;
        add_word(l, s + i, j - i);
        if (l->d->truncated)
            return;
        i = j;
    }
}

/* A box: a form field, a button, a rule. */
static struct bw_run *add_box(struct lay *l, int kind, int w, int h)
{
    struct bw_doc *d = l->d;
    int sw = l->space && !line_empty(l) ? d->measure(d->ctx, cur_style(l), " ", 1) : 0;
    if (!line_empty(l) && l->x + sw + w > l->k.right) {
        end_line(l);
        l->wrapped = BW_WRAPPED;
        sw = 0;
    }
    int least = kind == BW_IMAGE && w > 64 ? 64 : w;  /* a big picture can shrink */
    if (l->measuring && l->k.left + least > l->min)
        l->min = l->k.left + least;
    place_gap(l);
    l->x += sw;
    struct bw_run *r = new_run(l);
    if (!r)
        return NULL;
    r->kind = (uint8_t)kind;
    r->style = cur_style(l);
    r->colour = (uint8_t)cur_colour(l);
    r->link = (int16_t)l->link;
    r->x = l->x;
    r->w = w;
    r->h = h;
    r->text = 0;
    l->x += w;
    l->space = false;
    return r;
}

/* ---- tags ---- */
/* The value of attribute `name` in tag text t[0..n) (after the name),
 * raw (character references decoded, bytes kept), in out. */
static bool attr(const char *t, int n, const char *name, char *out, int cap)
{
    int i = 0;
    out[0] = 0;
    while (i < n) {
        while (i < n && (bw_space(t[i]) || t[i] == '/'))
            i++;
        int ns = i;
        while (i < n && !bw_space(t[i]) && t[i] != '=' && t[i] != '>' && t[i] != '/')
            i++;
        int ne = i;
        while (i < n && bw_space(t[i]))
            i++;
        int vs = i, ve = i;
        if (i < n && t[i] == '=') {
            i++;
            while (i < n && bw_space(t[i]))
                i++;
            if (i < n && (t[i] == '"' || t[i] == '\'')) {
                char q = t[i++];
                vs = i;
                while (i < n && t[i] != q)
                    i++;
                ve = i;
                if (i < n)
                    i++;
            } else {
                vs = i;
                while (i < n && !bw_space(t[i]) && t[i] != '>')
                    i++;
                ve = i;
            }
        }
        if (ne == ns) {
            i++;
            continue;
        }
        if ((int)strlen(name) == ne - ns && bw_starts(t + ns, (size_t)(ne - ns), name)) {
            /* decode references, keep other bytes */
            int o = 0;
            for (int k = vs; k < ve && o < cap - 1;) {
                uint32_t cp;
                int len = t[k] == '&' ? char_ref(t + k, (size_t)(ve - k), &cp) : 0;
                if (len) {
                    if (cp < 0x80) {
                        out[o++] = (char)cp;
                    } else if (cp < 0x800 && o < cap - 2) {    /* back to UTF-8, as URLs want */
                        out[o++] = (char)(0xc0 | cp >> 6);
                        out[o++] = (char)(0x80 | (cp & 0x3f));
                    } else if (cp < 0x10000 && o < cap - 3) {
                        out[o++] = (char)(0xe0 | cp >> 12);
                        out[o++] = (char)(0x80 | (cp >> 6 & 0x3f));
                        out[o++] = (char)(0x80 | (cp & 0x3f));
                    }
                    k += len;
                } else {
                    out[o++] = t[k++];
                }
            }
            out[o] = 0;
            return true;
        }
    }
    return false;
}

static bool has_attr(const char *t, int n, const char *name)
{
    char v[4];
    return attr(t, n, name, v, sizeof v);
}

/* "120", "120px" or "50%" as a number; *pct: of the space there is. 0: none. */
static int length_of(const char *v, bool *pct)
{
    int n = 0, i = 0;
    *pct = false;
    while (bw_space(v[i]))
        i++;
    if (!bw_digit(v[i]))
        return 0;
    while (bw_digit(v[i]))
        n = n > 9999 ? n : n * 10 + (v[i] - '0'), i++;
    if (v[i] == '.')
        for (i++; bw_digit(v[i]); i++)
            ;
    if (v[i] == '%')
        *pct = true;
    else if (v[i] && v[i] != 'p' && !bw_space(v[i]) && v[i] != ';')
        return 0;                               /* em and the rest: not known here */
    return *pct && n > 100 ? 100 : n;
}

static int size_attr(const struct lay *l, const char *t, int n, const char *name, enum prop p, bool *pct)
{
    char v[16];
    *pct = false;
    if (HAS(l->st, p)) {
        int32_t len = l->st->v[p];
        if (LEN_UNIT(len) == U_PCT) {
            *pct = true;
            return LEN_VALUE(len) > 10000 ? 100 : (int)(LEN_VALUE(len) / 100);
        }
        return LEN_UNIT(len) == U_AUTO ? 0 : css_px(len, l->k.px, 0);
    }
    return attr(t, n, name, v, sizeof v) ? length_of(v, pct) : 0;
}

static bool background_of(const struct sty *st, const char *t, int n, uint32_t *rgb)
{
    char v[80];
    if (HAS(st, C_BACK)) {
        *rgb = (uint32_t)st->v[C_BACK];
        return st->v[C_BACK] != NO_COLOUR;
    }
    return attr(t, n, "bgcolor", v, sizeof v) && bw_colour(v, rgb);
}

static bool is_block(const char *n)
{
    static const char *const names[] = { "div", "p", "section", "article", "header", "footer", "nav", "main", "aside", "center",
                                         "li", "dd", "dt", "figcaption", "summary", "details", "caption", "legend", "ul", "ol", "dl",
                                         "blockquote", "pre", "h1", "h2", "h3", "h4", "h5", "h6", "form", "figure", "fieldset", "address" };
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++)
        if (bw_eq(n, names[i]))
            return true;
    return false;
}

static bool is_void(const char *n)
{
    static const char *const names[] = { "br", "hr", "img", "input", "meta", "link", "base", "col", "area", "wbr", "source", "track",
                                         "embed", "param", "frame" };
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++)
        if (bw_eq(n, names[i]))
            return true;
    return false;
}

/* Is the element not to be shown at all? */
static bool hidden(const char *name, const char *t, int n, const struct sty *st)
{
    if (bw_eq(name, "body") || bw_eq(name, "html") || bw_eq(name, "input"))
        return false;
    if ((HAS(st, C_SHOW) && st->v[C_SHOW] == SHOW_NONE) || (HAS(st, C_HIDE) && st->v[C_HIDE]))
        return true;
    return n && !is_void(name) && ((has_attr(t, n, "hidden") && !HAS(st, C_SHOW)) || (bw_eq(name, "dialog") && !has_attr(t, n, "open")));
}

/* ---- the elements it is inside ---- */
static void identify(struct who *w, const char *name, const char *t, int n)
{
    char v[600];
    memset(w, 0, sizeof *w);
    w->tag = hash_of(name, (int)strlen(name), true);
    if (n > 4 && attr(t, n, "id", v, sizeof v) && v[0])
        w->id = hash_of(v, (int)strlen(v), false);
    if (n > 6 && attr(t, n, "class", v, sizeof v))
        for (int i = 0, k; w->ncls < 12 && (k = css_word(v, (int)strlen(v), &i)) > 0;)
            w->cls[w->ncls++] = hash_of(v + i - k, k, false);
}

static void style_of(const struct lay *l, const struct who *w, const char *t, int n, struct sty *s)
{
    char st[1000] = "";
    if (n > 7)
        attr(t, n, "style", st, sizeof st);
    css_style(w, l->nels, st, s);
}

/* An element begins: false when there are too many for the stack. */
static bool el_push(struct lay *l, const struct who *w, const char *name)
{
    if (l->nels >= MAX_DEPTH)
        return false;
    struct el *e = &els[l->nels++];
    e->who = *w;
    bw_copy(e->name, sizeof e->name, name, -1);
    e->was = l->k;
    e->fill = e->frame = -1;
    e->under = NO_COLOUR;
    e->pad = 0;
    e->gap = -1;
    e->side = e->block = false;
    return true;
}

/* The innermost element ends: its background gets its height, and what it
 * changed goes back to how it was. */
static void el_end(struct lay *l)
{
    struct el *e = &els[--l->nels];
    struct bw_doc *d = l->d;
    if ((e->fill >= 0 || e->frame >= 0 || e->under != NO_COLOUR || e->block) && !line_empty(l))
        end_line(l);
    if (e->fill >= 0 || e->frame >= 0)
        l->y += e->pad > 3 ? e->pad : 3;
    if (e->fill >= 0 && e->fill < d->nruns)
        d->runs[e->fill].h = l->y - d->runs[e->fill].y;
    if (e->frame >= 0 && e->frame < d->nruns)
        d->runs[e->frame].h = l->y - d->runs[e->frame].y;
    if (e->under != NO_COLOUR) {
        struct bw_run *r = new_run(l);
        if (r) {
            r->kind = BW_FILL;
            r->rgb = (uint32_t)e->under;
            r->x = e->under_x;
            r->w = e->under_w;
            r->y = l->y;
            r->h = 1;
            l->y += 3;
            l->line_start = d->nruns;
        }
    }
    l->k = e->was;
    if (line_empty(l))
        l->x = l->k.left;
}

/* What an element asks of its text: colour, font, alignment. */
static void el_look(struct lay *l, const char *name, const char *t, int n, const struct sty *s)
{
    static const uint8_t heads[6] = { 200, 150, 117, 100, 83, 75 };
    char v[80];
    uint32_t c;
    bool font = bw_eq(name, "font");
    if (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2] && !HAS(s, C_SIZE))
        l->k.px = l->k.px * heads[name[1] - '1'] / 100;
    if (HAS(s, C_COLOUR) || (font && attr(t, n, "color", v, sizeof v) && bw_colour(v, &c))) {
        l->k.rgb = HAS(s, C_COLOUR) ? (uint32_t)s->v[C_COLOUR] : c;
        l->k.has_rgb = true;
        l->k.link_rgb = l->link >= 0;
    }
    if (font && attr(t, n, "size", v, sizeof v)) {
        int k = v[0] == '+' || v[0] == '-' ? 3 + (v[0] == '-' ? -1 : 1) * (bw_digit(v[1]) ? v[1] - '0' : 0) : bw_digit(v[0]) ? v[0] - '0' : 3;
        l->k.small = k < 3;
        l->k.big = k < 4 ? 0 : k < 6 ? 1 : 2;
    }
    if (HAS(s, C_SIZE)) {
        int px = css_px(s->v[C_SIZE], l->k.px, l->k.px);
        if (px > 0)
            l->k.px = px > 400 ? 400 : px;
        l->k.small = l->k.big = 0;
    }
    if (HAS(s, C_WEIGHT)) {
        l->k.bold = s->v[C_WEIGHT];
        l->k.thin = !s->v[C_WEIGHT];
    }
    if (HAS(s, C_ITALIC))
        l->k.italic = s->v[C_ITALIC];
    if (HAS(s, C_FAMILY)) {
        l->k.fam = s->v[C_FAMILY];
        l->k.mono = 0;
        if (l->k.fam == 1 + BW_MONO)
            l->k.fam = 0, l->k.mono = 1;
    }
    if (HAS(s, C_LINE)) {
        l->k.plain = !s->v[C_LINE];
        l->k.uline = s->v[C_LINE];
    }
    if (HAS(s, C_CASE))
        l->k.casing = (uint8_t)s->v[C_CASE];
    if (HAS(s, C_BULLET))
        l->k.dots = s->v[C_BULLET];
    if (HAS(s, C_WHITE))
        l->k.pre = s->v[C_WHITE] == WHITE_PRE;
    if (HAS(s, C_ALIGN)) {
        l->k.center = s->v[C_ALIGN] == 1;
        l->k.ralign = s->v[C_ALIGN] == 2;
    } else if (is_block(name) && attr(t, n, "align", v, sizeof v)) {
        l->k.center = bw_starts(v, strlen(v), "center") || bw_eq(v, "middle");
        l->k.ralign = bw_starts(v, strlen(v), "right");
    }
}

static int side_px(const struct lay *l, const struct sty *s, enum prop p)
{
    int k = HAS(s, p) ? css_px(s->v[p], l->k.px, l->k.right - l->k.left) : 0;
    return k < 0 ? 0 : k;
}

/* ... and of the block it is: width, indents, background, edges. e: its
 * place on the stack; before: the look it began in. */
static void el_box(struct lay *l, struct el *e, const char *name, const struct sty *s)
{
    bool list = bw_eq(name, "ul") || bw_eq(name, "ol") || bw_eq(name, "menu"), page = bw_eq(name, "body") || bw_eq(name, "html");
    int room = l->k.right - l->k.left, was = l->k.left;
    if (list && (HAS(s, C_PL) || HAS(s, C_ML)) && l->k.nlists > e->was.nlists) {
        int in = (HAS(s, C_PL) ? side_px(l, s, C_PL) : INDENT) + side_px(l, s, C_ML);
        l->k.left = e->was.left + (in > 100 ? 100 : in);
    } else if (!list && !page) {
        int in = side_px(l, s, C_ML) + side_px(l, s, C_PL), out = side_px(l, s, C_MR) + side_px(l, s, C_PR);
        l->k.left += in > room / 4 ? room / 4 : in;
        l->k.right -= out > room / 4 ? room / 4 : out;
    }
    room = l->k.right - l->k.left;
    enum prop w = HAS(s, C_MAXW) && LEN_UNIT(s->v[C_MAXW]) != U_AUTO ? C_MAXW : C_WIDTH;
    int px = HAS(s, w) && LEN_UNIT(s->v[w]) != U_PCT && LEN_UNIT(s->v[w]) != U_AUTO ? css_px(s->v[w], l->k.px, room) : 0;
    if (px >= 200 && px < room && !l->measuring) {
        bool a = HAS(s, C_ML) && LEN_UNIT(s->v[C_ML]) == U_AUTO, b = HAS(s, C_MR) && LEN_UNIT(s->v[C_MR]) == U_AUTO;
        l->k.left += a && b ? (room - px) / 2 : a ? room - px : 0;
        l->k.right = l->k.left + px;
    }
    if (l->k.left != was && line_empty(l))
        l->x = l->k.left;
    if (page || !line_empty(l))
        return;
    uint32_t c;
    bool back = background_of(s, "", 0, &c) && c != l->k.bg, frame = HAS(s, C_EDGE) && s->v[C_EDGE] != NO_COLOUR;
    if (HAS(s, C_EDGE_T) && s->v[C_EDGE_T] != NO_COLOUR && !frame) {
        place_gap(l);
        struct bw_run *r = new_run(l);
        if (r) {
            r->kind = BW_FILL;
            r->rgb = (uint32_t)s->v[C_EDGE_T];
            r->x = l->k.left;
            r->y = l->y;
            r->w = l->measuring ? 1 : l->k.right - l->k.left;
            r->h = 1;
            l->line_start = l->d->nruns;
            l->y += 4;
        }
    }
    if (HAS(s, C_EDGE_B)) {
        e->under = s->v[C_EDGE_B];
        e->under_x = l->k.left;
        e->under_w = l->measuring ? 1 : l->k.right - l->k.left;
    }
    if (!back && !frame)
        return;
    place_gap(l);
    /* its padding has moved the text in: the background is round it */
    int pl = side_px(l, s, C_PL), pr = side_px(l, s, C_PR), pt = side_px(l, s, C_PT);
    pl = pl < 4 ? 4 : pl > 40 ? 40 : pl;
    pr = pr < 4 ? 4 : pr > 40 ? 40 : pr;
    e->pad = side_px(l, s, C_PB);
    e->pad = e->pad > 40 ? 40 : e->pad;
    for (int i = 0; i < 2; i++) {
        if (i ? !frame : !back)
            continue;
        struct bw_run *r = new_run(l);
        if (!r)
            break;
        r->kind = i ? BW_FRAME : BW_FILL;
        r->rgb = i ? (uint32_t)s->v[C_EDGE] : c;
        r->x = l->k.left - pl;
        r->y = l->y;
        r->w = l->measuring ? 1 : l->k.right - l->k.left + pl + pr;
        *(i ? &e->frame : &e->fill) = l->d->nruns - 1;
        l->line_start = l->d->nruns;
    }
    if (back)
        l->k.bg = c;
    l->y += pt < 3 ? 3 : pt > 40 ? 40 : pt;
}

static void change_case(int how, char *s, int n)
{
    for (int i = 0; i < n; i++) {
        char c = s[i];
        if (how == CASE_LOWER)
            s[i] = bw_lower(c);
        else if (c >= 'a' && c <= 'z' && (how == CASE_UPPER || !i || bw_space(s[i - 1])))
            s[i] = (char)(c - 32);
    }
}

static void add_anchor(struct lay *l, const char *name)
{
    struct bw_doc *d = l->d;
    if (!name[0] || d->nanchors >= BW_MAX_ANCHORS)
        return;
    uint32_t at = pool_add(l, name, (int)strlen(name));
    if (d->truncated)
        return;
    d->anchors[d->nanchors].name = at;
    d->anchors[d->nanchors].y = l->y + (line_empty(l) && l->started ? l->gap : 0);
    d->nanchors++;
}

static void add_input(struct lay *l, const char *t, int n, const char *kind_override, const char *label)
{
    struct bw_doc *d = l->d;
    char type[16], v[BW_VALUE_MAX];
    if (kind_override)
        bw_copy(type, sizeof type, kind_override, -1);
    else if (!attr(t, n, "type", type, sizeof type))
        bw_copy(type, sizeof type, "text", -1);
    int it;
    if (bw_eq(type, "hidden"))
        it = BW_IN_HIDDEN;
    else if (bw_eq(type, "submit") || bw_eq(type, "image") || bw_eq(type, "button") || bw_eq(type, "reset"))
        it = BW_IN_SUBMIT;
    else if (bw_eq(type, "checkbox"))
        it = BW_IN_CHECK;
    else if (bw_eq(type, "radio"))
        it = BW_IN_RADIO;
    else if (bw_eq(type, "password"))
        it = BW_IN_PASSWORD;
    else if (bw_eq(type, "select"))
        it = BW_IN_SELECT;
    else if (bw_eq(type, "file"))
        return;
    else
        it = BW_IN_TEXT;
    if (d->ninputs >= BW_MAX_INPUTS)
        return;
    struct bw_input *in = &d->inputs[d->ninputs];
    memset(in, 0, sizeof *in);
    in->form = (int16_t)l->form;
    in->type = (uint8_t)it;
    attr(t, n, "name", in->name, sizeof in->name);
    if (attr(t, n, "value", v, sizeof v)) {
        /* to Mac Roman, as the field shows it */
        int k = decode(v, strlen(v), BW_UTF8, false, in->value, (int)sizeof in->value - 1);
        in->value[k] = 0;
    }
    in->checked = has_attr(t, n, "checked");
    int idx = d->ninputs++;
    if (it == BW_IN_HIDDEN || it == BW_IN_SELECT || (HAS(l->st, C_SHOW) && l->st->v[C_SHOW] == SHOW_NONE) || (HAS(l->st, C_HIDE) && l->st->v[C_HIDE]))
        return;                                 /* (its value is still sent) */
    uint8_t st = BW_STYLE(BW_SANS, SIZE_12, 0);
    int a, ds;
    d->metrics(d->ctx, st, &a, &ds);
    struct bw_run *r = NULL;
    if (it == BW_IN_TEXT || it == BW_IN_PASSWORD) {
        char sz[8];
        int cols = 20;
        if (attr(t, n, "size", sz, sizeof sz)) {
            cols = 0;
            for (char *p = sz; bw_digit(*p) && cols < 200; p++)
                cols = cols * 10 + (*p - '0');
            if (cols < 4)
                cols = 20;
        }
        int w = cols * d->measure(d->ctx, st, "n", 1) + 8;
        if (w > l->k.right - l->k.left - 10)
            w = l->k.right - l->k.left - 10;
        if (w < 60)
            w = 60;
        r = add_box(l, BW_FIELD, w, a + ds + 6);
    } else if (it == BW_IN_SUBMIT) {
        if (!in->value[0])
            bw_copy(in->value, sizeof in->value, label ? label : bw_eq(type, "reset") ? "Reset" : "Submit", -1);
        int w = d->measure(d->ctx, BW_STYLE(BW_SANS, SIZE_12, 0), in->value, (int)strlen(in->value)) + 20;
        r = add_box(l, BW_BUTTON, w, a + ds + 8);
        if (r) {
            r->text = pool_add(l, in->value, (int)strlen(in->value));
            r->len = (uint16_t)strlen(in->value);
        }
    } else {
        if (!in->value[0])
            bw_copy(in->value, sizeof in->value, "on", -1);
        r = add_box(l, BW_CHECK, 12, 12);
    }
    if (r) {
        r->input = (int16_t)idx;
        r->style = st;
        r->link = -1;
    }
}

static void end_button(struct lay *l)
{
    l->button = 0;
    l->label[l->label_n] = 0;
    add_input(l, "", 0, "submit", l->label_n ? l->label : "Submit");
}

/* A <select>: h[a..b) holds its options. */
static void add_select(struct lay *l, const char *t, int n, const char *h, size_t a, size_t b);

/* A picture: its place, or its words while its size isn't known. */
static void add_image(struct lay *l, const char *t, int n)
{
    struct bw_doc *d = l->d;
    char src[BW_URL_MAX], alt[120], m[124];
    static const char *const srcs[] = { "src", "data-src", "data-original", "data-lazy-src" };
    bool have = false;
    for (int i = 0; i < 4 && !have; i++)
        have = attr(t, n, srcs[i], src, sizeof src) && src[0] && !bw_starts(src, strlen(src), "data:");
    bool wp, hp;
    int w = size_attr(l, t, n, "width", C_WIDTH, &wp), h = size_attr(l, t, n, "height", C_HEIGHT, &hp), nw = 0, nh = 0;
    if (w && h && !wp && !hp && w <= 2 && h <= 2)
        return;                                 /* there to count visitors, not to be seen */
    if (hp)
        h = 0;
    int k = attr(t, n, "alt", alt, sizeof alt) ? decode(alt, strlen(alt), l->cs, false, m + 1, (int)sizeof m - 4) : 0;
    int idx = -1;
    bool known = false;
    if (have && d->nimages < BW_MAX_IMAGES) {
        idx = d->nimages;
        d->images[idx].src = pool_add(l, src, (int)strlen(src));
        d->images[idx].alt = pool_add(l, m + 1, k);
        d->images[idx].w = d->images[idx].h = 0;
        if (d->truncated)
            return;
        d->nimages++;
        known = d->picture && d->picture(d->ctx, src, &nw, &nh) && nw > 0 && nh > 0;
    }
    int room = l->k.right - l->k.left;
    if (wp)
        w = l->measuring ? 0 : (int)((int64_t)room * w / 100);
    if (known && w && !h)
        h = (int)((int64_t)nh * w / nw);
    else if (known && h && !w)
        w = (int)((int64_t)nw * h / nh);
    else if (known && !w)
        w = nw, h = nh;
    int most = HAS(l->st, C_MAXW) && LEN_UNIT(l->st->v[C_MAXW]) != U_AUTO ? css_px(l->st->v[C_MAXW], l->k.px, room) : 0;
    if (idx >= 0 && w > 0 && h > 0) {
        if (most > 0 && w > most) {
            h = (int)((int64_t)h * most / w);
            w = most;
        }
        if (w > room) {
            h = (int)((int64_t)h * room / w);
            w = room;
        }
        h = h < 1 ? 1 : h > 20000 ? 20000 : h;
        struct bw_run *r = add_box(l, BW_IMAGE, w, h);
        if (r) {
            r->image = (int16_t)idx;
            r->text = d->images[idx].alt;
            r->len = (uint16_t)k;
            d->images[idx].w = w;
            d->images[idx].h = h;
        }
        return;
    }
    if (!k && l->link < 0)
        return;
    if (!k)
        memcpy(m + 1, "image", 5), k = 5;
    m[0] = '[';
    m[k + 1] = ']';
    l->k.grey++;
    l->loose = true;
    add_text(l, m, k + 2);
    l->loose = false;
    l->k.grey--;
}

/* The space at a block's edge: what the style sheets say, or as usual. */
#define EDGE(usual) (l->edge_gap >= 0 ? l->edge_gap : (usual))

static void open_tag(struct lay *l, const char *name, const char *t, int n)
{
    struct bw_doc *d = l->d;
    char v[BW_URL_MAX];
    if (attr(t, n, "id", v, sizeof v))
        add_anchor(l, v);
#define IS(s) bw_eq(name, s)
    if (IS("script") || IS("style") || IS("head") || IS("svg") || IS("template") ||
        IS("iframe") || IS("object") || IS("noembed") || IS("datalist")) {
        l->skip++;
    } else if (IS("title")) {
        l->title++;
    } else if (IS("body")) {
        l->skip = 0;                            /* a stray <head> without its end */
        if (!l->nest && background_of(l->st, t, n, &d->bg))
            l->k.bg = d->bg;
        if (attr(t, n, "text", v, sizeof v))
            bw_colour(v, &l->text);
        if (attr(t, n, "link", v, sizeof v))
            bw_colour(v, &l->linkc);
        if (HAS(l->st, C_COLOUR))
            l->text = (uint32_t)l->st->v[C_COLOUR];
    } else if (IS("p") || IS("address")) {
        block(l, EDGE(8));
    } else if (IS("div") || IS("section") || IS("article") || IS("header") || IS("footer") || IS("nav") ||
               IS("main") || IS("aside") || IS("figure") || IS("figcaption") || IS("form") || IS("fieldset") ||
               IS("details") || IS("summary") || IS("caption") || IS("legend")) {
        block(l, EDGE(0));
        if (IS("form") && d->nforms < BW_MAX_FORMS) {
            char m[8];
            attr(t, n, "action", v, sizeof v);
            d->forms[d->nforms].action = pool_add(l, v, (int)strlen(v));
            d->forms[d->nforms].post = attr(t, n, "method", m, sizeof m) && bw_eq(m, "post");
            l->form = d->nforms++;
        }
        if (IS("figcaption") || IS("caption"))
            l->k.grey++;
    } else if (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]) {
        int lev = name[1] - '0';
        block(l, EDGE(lev <= 2 ? 14 : 10));
        l->k.head = lev;
    } else if (IS("br")) {
        if (line_empty(l)) {
            place_gap(l);
            int a, ds;
            d->metrics(d->ctx, cur_style(l), &a, &ds);
            l->y += a + ds + LEADING;
        } else {
            end_line(l);
        }
    } else if (IS("hr")) {
        block(l, 6);
        place_gap(l);
        struct bw_run *r = new_run(l);
        if (r) {
            r->kind = BW_RULE;
            r->x = l->k.left;
            r->w = l->measuring ? 1 : l->k.right - l->k.left;
            r->h = 2;
        }
        end_line(l);
        l->gap = 6;
    } else if (IS("b") || IS("strong") || IS("th") || IS("dt")) {
        l->k.bold++;
        if (IS("th") || IS("dt"))
            goto cell;
    } else if (IS("i") || IS("em") || IS("cite") || IS("var") || IS("dfn")) {
        l->k.italic++;
    } else if (IS("u") || IS("ins")) {
        l->k.uline++;
    } else if (IS("tt") || IS("code") || IS("kbd") || IS("samp")) {
        l->k.mono++;
    } else if (IS("pre") || IS("listing") || IS("xmp") || IS("plaintext")) {
        block(l, EDGE(8));
        l->k.mono++;
        l->k.pre++;
        l->pre_start = true;
    } else if (IS("small") || IS("sub") || IS("sup")) {
        l->k.small++;
    } else if (IS("big")) {
        l->k.big++;
    } else if (IS("center")) {
        block(l, 0);
        l->k.center++;
    } else if (IS("blockquote") || IS("dd")) {
        block(l, EDGE(IS("dd") ? 0 : 8));
        l->k.left += INDENT;
        l->x = l->k.left;
    } else if (IS("ul") || IS("ol") || IS("menu") || IS("dir") || IS("dl")) {
        block(l, EDGE(l->k.nlists ? 0 : 8));
        if (l->k.nlists < 8) {
            char st[8];
            l->lists[l->k.nlists++] = IS("ol") ? (attr(t, n, "start", st, sizeof st) && bw_digit(st[0]) ?
                                                    st[0] - '0' : 1) : IS("dl") ? -2 : -1;
        }
        if (!IS("dl")) {
            l->k.left += INDENT;
            l->x = l->k.left;
        }
    } else if (IS("li")) {
        block(l, EDGE(2));
        if (l->side || !l->k.dots || (HAS(l->st, C_BULLET) && !l->st->v[C_BULLET]))
            return;
        place_gap(l);
        int kind = l->k.nlists ? l->lists[l->k.nlists - 1] : -1;
        struct bw_run *r = NULL;
        uint8_t st = cur_style(l);
        if (kind >= 0) {
            char num[12];
            int k = 0, v2 = kind, nd = 0;
            char tmp[10];
            do
                tmp[nd++] = (char)('0' + v2 % 10);
            while ((v2 /= 10) && nd < 9);
            while (nd)
                num[k++] = tmp[--nd];
            num[k++] = '.';
            num[k] = 0;
            l->lists[l->k.nlists - 1]++;
            int w = d->measure(d->ctx, st, num, k);
            r = new_run(l);
            if (r) {
                r->kind = BW_TEXT;
                r->style = st;
                r->text = pool_add(l, num, k);
                r->len = (uint16_t)k;
                r->x = l->k.left - w - 6;
                r->w = w;
            }
        } else {
            r = new_run(l);
            if (r) {
                r->kind = BW_BULLET;
                r->style = st;
                r->x = l->k.left - 14;
                r->w = 6;
                r->h = (int16_t)l->k.nlists;   /* depth: disc, circle, square */
            }
        }
        if (r && r->x < 0)
            r->x = 0;
        l->x = l->k.left;
    } else if (IS("a")) {
        if (attr(t, n, "name", v, sizeof v))
            add_anchor(l, v);
        if (attr(t, n, "href", v, sizeof v) && d->nlinks < BW_MAX_LINKS) {
            d->links[d->nlinks] = pool_add(l, v, (int)strlen(v));
            l->link = d->nlinks++;
            l->seen = d->visited && d->visited(d->ctx, v);
        }
    } else if (IS("img")) {
        add_image(l, t, n);
    } else if (IS("input")) {
        add_input(l, t, n, NULL, NULL);
    } else if (IS("button")) {
        l->button = 1;
        l->label_n = 0;
    } else if (IS("textarea")) {
        add_input(l, t, n, "text", NULL);       /* (the reader puts its text in it) */
    } else if (IS("table")) {
        block(l, 6);
    } else if (IS("tr")) {
        block(l, 2);
        l->cells = 0;
    } else if (IS("td")) {
    cell:
        if (IS("td") || IS("th")) {
            if (l->cells++ && !line_empty(l)) {
                l->x += 12;
                l->space = false;
            }
        }
    } else if (IS("base")) {
        if (attr(t, n, "href", v, sizeof v))
            bw_copy(d->base, sizeof d->base, v, -1);
    } else if (IS("q")) {
        add_text(l, "\xd2", 1);
    }
#undef IS
}

static void dec(int *v)
{
    if (*v > 0)
        (*v)--;
}

static void close_tag(struct lay *l, const char *name)
{
#define IS(s) bw_eq(name, s)
    if (IS("script") || IS("style") || IS("head") || IS("svg") || IS("template") ||
        IS("iframe") || IS("object") || IS("noembed") || IS("datalist")) {
        dec(&l->skip);
    } else if (IS("title")) {
        dec(&l->title);
    } else if (IS("p") || IS("address")) {
        block(l, EDGE(8));
    } else if (IS("div") || IS("section") || IS("article") || IS("header") || IS("footer") || IS("nav") ||
               IS("main") || IS("aside") || IS("figure") || IS("figcaption") || IS("form") || IS("fieldset") ||
               IS("details") || IS("summary") || IS("caption") || IS("legend")) {
        block(l, EDGE(0));
        if (IS("form"))
            l->form = -1;
        if (IS("figcaption") || IS("caption"))
            dec(&l->k.grey);
    } else if (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]) {
        block(l, EDGE(8));
        l->k.head = 0;
    } else if (IS("b") || IS("strong") || IS("th") || IS("dt")) {
        dec(&l->k.bold);
        if (IS("dt"))
            block(l, 0);
    } else if (IS("i") || IS("em") || IS("cite") || IS("var") || IS("dfn")) {
        dec(&l->k.italic);
    } else if (IS("u") || IS("ins")) {
        dec(&l->k.uline);
    } else if (IS("tt") || IS("code") || IS("kbd") || IS("samp")) {
        dec(&l->k.mono);
    } else if (IS("pre") || IS("listing") || IS("xmp")) {
        dec(&l->k.pre);
        dec(&l->k.mono);
        block(l, EDGE(8));
    } else if (IS("small") || IS("sub") || IS("sup")) {
        dec(&l->k.small);
    } else if (IS("big")) {
        dec(&l->k.big);
    } else if (IS("center")) {
        block(l, 0);
        dec(&l->k.center);
    } else if (IS("blockquote") || IS("dd")) {
        block(l, EDGE(IS("dd") ? 0 : 8));
        l->k.left -= INDENT;
        if (l->k.left < MARGIN)
            l->k.left = MARGIN;
        l->x = l->k.left;
    } else if (IS("ul") || IS("ol") || IS("menu") || IS("dir") || IS("dl")) {
        if (l->k.nlists) {
            bool dl = l->lists[l->k.nlists - 1] == -2;
            l->k.nlists--;
            if (!dl) {
                l->k.left -= INDENT;
                if (l->k.left < MARGIN)
                    l->k.left = MARGIN;
            }
        }
        block(l, EDGE(l->k.nlists ? 0 : 8));
    } else if (IS("li")) {
        block(l, EDGE(0));
    } else if (IS("a")) {
        l->link = -1;
        l->k.link_rgb = false;
    } else if (IS("button")) {
        if (l->button)
            end_button(l);
    } else if (IS("table")) {
        block(l, 6);
    } else if (IS("tr")) {
        block(l, 0);
    } else if (IS("q")) {
        add_text(l, "\xd3", 1);
    }
#undef IS
}

/* Element k ends, and those inside it that were left open. */
static void end_els(struct lay *l, int k)
{
    while (l->nels > k + 1)
        el_end(l);
    char name[12];
    bw_copy(name, sizeof name, els[k].name, -1);
    l->side = els[k].side;
    l->edge_gap = els[k].gap;
    close_tag(l, name);
    l->side = false;
    l->edge_gap = -1;
    el_end(l);
    if (els[k].gap > l->gap && els[k].block)
        l->gap = els[k].gap;
}

/* An end tag. */
static void el_close(struct lay *l, const char *name)
{
    int k = l->nels - 1;
    bool blk = is_block(name), across = false;
    uint32_t tag = hash_of(name, (int)strlen(name), true);
    while (k >= l->base && els[k].who.tag != tag) {
        across = across || is_block(els[k].name);
        k--;
    }
    if (k < l->base) {
        close_tag(l, name);                     /* of nothing that is open */
        return;
    }
    if (blk || !across) {
        end_els(l, k);
        return;
    }
    /* </b> with a block begun inside the <b>: the block goes on, without it */
    close_tag(l, name);
    for (int i = k + 1; i < l->nels; i++) {
        int left = els[i].was.left, right = els[i].was.right, lists = els[i].was.nlists;
        els[i].was = els[k].was;
        els[i].was.left = left;
        els[i].was.right = right;
        els[i].was.nlists = lists;
    }
    int left = l->k.left, right = l->k.right, lists = l->k.nlists;
    l->k = els[k].was;
    l->k.left = left;
    l->k.right = right;
    l->k.nlists = lists;
    els[k].who.tag = 0;
}

/* Before <name>: what its beginning ends, though no end tag said so. */
static void el_implied(struct lay *l, const char *name)
{
    int k = l->nels - 1;
#define AT(i, s) (els[i].who.tag && bw_eq(els[i].name, s))
    if (is_block(name) || bw_eq(name, "table") || bw_eq(name, "hr") || bw_eq(name, "menu") || bw_eq(name, "dir")) {
        while (k >= l->base && !is_block(els[k].name))
            k--;
        if (k >= l->base && AT(k, "p")) {
            if (k == l->nels - 1) {
                end_els(l, k);
            } else {                            /* bold and the like go on into the next one */
                struct el e = els[k];
                block(l, e.gap >= 0 ? e.gap : 8);
                int left = e.was.left, right = e.was.right;
                struct look now = l->k;
                memmove(&els[k], &els[k + 1], sizeof els[0] * (size_t)(l->nels - k - 1));
                els[l->nels - 1] = e;           /* (it ends as if it were the innermost) */
                el_end(l);
                l->k = now;
                l->k.left = left;
                l->k.right = right;
                l->x = left;
                for (int i = k; i < l->nels; i++) {
                    els[i].was.left = left;
                    els[i].was.right = right;
                }
            }
        }
    }
    const char *a = bw_eq(name, "li") ? "li" : bw_eq(name, "dt") || bw_eq(name, "dd") ? "dt" : NULL, *b = a && a[0] == 'd' ? "dd" : a;
    if (!a)
        return;
    for (k = l->nels - 1; k >= l->base; k--) {
        if (AT(k, "ul") || AT(k, "ol") || AT(k, "dl") || AT(k, "menu") || AT(k, "dir"))
            return;
        if (AT(k, a) || AT(k, b)) {
            end_els(l, k);
            return;
        }
    }
#undef AT
}

/* A cell, its row or its part of the table, for the selectors and the look
 * of what is in it. */
static void cell_el(struct lay *c, const char *name, const char *t, int n)
{
    struct who w;
    struct sty s;
    identify(&w, name, t, n);
    style_of(c, &w, t, n, &s);
    el_push(c, &w, name);
    el_look(c, name, t, n, &s);
}

static bool is_part(const char *name) { return bw_eq(name, "tbody") || bw_eq(name, "thead") || bw_eq(name, "tfoot"); }

/* ---- the reader ---- */
static void text_chunk(struct lay *l, const char *s, size_t n)
{
    char buf[2048];
    while (n) {
        size_t take = n > 1500 ? 1500 : n;
        /* don't cut a reference or a UTF-8 sequence */
        if (take < n) {
            size_t k = take;
            while (k > take - 12 && k > 0 && s[k] != ' ' && s[k] != '\n')
                k--;
            if (k > take - 12)
                take = k + 1;
        }
        if (l->title && l->measuring) {
            return;
        } else if (l->title) {
            struct bw_doc *d = l->d;
            int have = (int)strlen(d->title);
            int k = decode(s, take, l->cs, true, d->title + have, (int)sizeof d->title - 1 - have);
            d->title[have + k] = 0;
            for (char *p = d->title; *p; p++)
                if (bw_space(*p))
                    *p = ' ';
        } else if (!l->skip) {
            int k = decode(s, take, l->cs, true, buf, sizeof buf);
            if (l->k.casing)
                change_case(l->k.casing, buf, k);
            add_text(l, buf, k);
        }
        s += take;
        n -= take;
        if (l->d->truncated)
            return;
    }
}

/* The markup at h[i], where there is a '<'. */
enum { M_TEXT, M_NOTE, M_OPEN, M_CLOSE };       /* a lone '<'; a comment or doctype; tags */
struct mark { int kind; char name[16]; const char *t; int n; size_t next; };

static void read_mark(const char *h, size_t n, size_t i, struct mark *m)
{
    m->name[0] = 0;
    m->t = "";
    m->n = 0;
    if (i + 3 < n && h[i + 1] == '!' && h[i + 2] == '-' && h[i + 3] == '-') {
        size_t j = i + 4;
        while (j + 2 < n && !(h[j] == '-' && h[j + 1] == '-' && h[j + 2] == '>'))
            j++;
        m->kind = M_NOTE;
        m->next = j + 3 > n ? n : j + 3;
        return;
    }
    if (i + 1 < n && (h[i + 1] == '!' || h[i + 1] == '?')) {
        size_t j = i + 2;
        while (j < n && h[j] != '>')
            j++;
        m->kind = M_NOTE;
        m->next = j < n ? j + 1 : n;
        return;
    }
    bool end = i + 1 < n && h[i + 1] == '/';
    size_t ns = i + (end ? 2 : 1), ne = ns;
    while (ne < n && (bw_alpha(h[ne]) || bw_digit(h[ne]) || h[ne] == '-'))
        ne++;
    if (ne == ns || !bw_alpha(h[ns])) {
        m->kind = M_TEXT;
        m->next = i + 1;
        return;
    }
    /* the tag's end, past quoted attribute values */
    size_t j = ne;
    char q = 0;
    while (j < n) {
        if (q) {
            if (h[j] == q)
                q = 0;
        } else if (h[j] == '"' || h[j] == '\'') {
            if (bw_space(h[j - 1]) || h[j - 1] == '=')
                q = h[j];
        } else if (h[j] == '>') {
            break;
        }
        j++;
    }
    int nl = (int)(ne - ns) < 15 ? (int)(ne - ns) : 15;
    for (int k = 0; k < nl; k++)
        m->name[k] = bw_lower(h[ns + (size_t)k]);
    m->name[nl] = 0;
    m->kind = end ? M_CLOSE : M_OPEN;
    m->t = h + ne;
    m->n = (int)(j - ne);
    m->next = j < n ? j + 1 : n;
}

/* Elements whose contents are not markup. */
static bool is_raw(const char *name)
{
    return bw_eq(name, "script") || bw_eq(name, "style") || bw_eq(name, "title") || bw_eq(name, "textarea") ||
           bw_eq(name, "xmp") || bw_eq(name, "plaintext");
}

static size_t raw_end(const char *h, size_t n, size_t k, const char *name)
{
    size_t len = strlen(name);
    while (k < n && !(h[k] == '<' && k + 1 < n && h[k + 1] == '/' && bw_starts(h + k + 2, n - k - 2, name) &&
                      (k + 2 + len >= n || !bw_alpha(h[k + 2 + len]))))
        k++;
    return k;
}

/* From i, inside an element: where its end tag starts (n: it has none);
 * *next: past that tag. */
static size_t find_end(const char *h, size_t n, size_t i, const char *name, size_t *next)
{
    int depth = 1;
    struct mark m;
    while (i < n) {
        if (h[i] != '<') {
            i++;
            continue;
        }
        read_mark(h, n, i, &m);
        if (m.kind >= M_OPEN && bw_eq(m.name, name)) {
            depth += m.kind == M_OPEN ? 1 : -1;
            if (!depth) {
                *next = m.next;
                return i;
            }
        }
        i = m.kind == M_OPEN && is_raw(m.name) ? raw_end(h, n, m.next, m.name) : m.next;
    }
    *next = n;
    return n;
}

static void add_select(struct lay *l, const char *t, int n, const char *h, size_t a, size_t b)
{
    struct bw_doc *d = l->d;
    int was = d->ninputs;
    add_input(l, t, n, "select", NULL);
    if (d->ninputs == was)
        return;
    struct bw_input *in = &d->inputs[was];
    in->value[0] = 0;
    in->options = d->pool_n;
    uint8_t st = BW_STYLE(BW_SANS, SIZE_12, 0);
    int wide = 40;
    struct mark m;
    while (a < b && in->noptions < 500 && !d->truncated) {
        if (h[a] != '<') {
            a++;
            continue;
        }
        read_mark(h, b, a, &m);
        a = m.next;
        if (m.kind != M_OPEN || !bw_eq(m.name, "option"))
            continue;
        size_t e = a;
        while (e < b && h[e] != '<')
            e++;
        while (a < e && bw_space(h[a]))
            a++;
        char label[120], v[BW_VALUE_MAX];
        int k = decode(h + a, e - a, l->cs, true, label, (int)sizeof label - 1), o = 0;
        for (int i = 0; i < k; i++)             /* one space where there are several */
            if (!bw_space(label[i]))
                label[o++] = label[i];
            else if (o && label[o - 1] != ' ')
                label[o++] = ' ';
        while (o && label[o - 1] == ' ')
            o--;
        label[o] = 0;
        for (int i = 0; i < o; i++)
            if (!label[i])
                label[i] = ' ';
        if (!attr(m.t, m.n, "value", v, sizeof v))
            bw_copy(v, sizeof v, label, -1);
        pool_add(l, label, o);
        pool_add(l, v, (int)strlen(v));
        if (d->truncated)
            break;
        int w = d->measure(d->ctx, st, label, o);
        wide = w > wide ? w : wide;
        if (!in->noptions || has_attr(m.t, m.n, "selected")) {
            in->chosen = in->noptions;
            bw_copy(in->value, sizeof in->value, v, -1);
        }
        in->noptions++;
        a = e;
    }
    if (d->truncated)
        in->noptions = in->chosen = 0;          /* (the last may be only half there) */
    int asc, ds, room = l->k.right - l->k.left - 10;
    d->metrics(d->ctx, st, &asc, &ds);
    wide += 30;
    wide = wide > 320 ? 320 : wide;
    struct bw_run *r = add_box(l, BW_MENU, wide > room && room > 60 ? room : wide, asc + ds + 6);
    if (r) {
        r->input = (int16_t)was;
        r->style = st;
        r->link = -1;
    }
}

/* ---- tables ----
 * Every cell is laid out twice: once without a right edge to find out how
 * wide it would like to be and how narrow it can be, and then in the
 * column width that the table settles on. */
struct cell {
    size_t a, b;                /* its contents */
    const char *t, *row_t, *part_t;     /* its tag, its row's and its part of the table's (NULL: none) */
    int tn, row_n, part_n;
    char part[8];
    int row, col, cols, rows, form;
    int min, max, fixed, pct, pad;      /* pad: -1: as the table says */
    int32_t edge;               /* the colour of a line round it, NO_COLOUR: the table's border */
    uint8_t valign;             /* 0 middle, 1 top, 2 bottom */
    bool th, center, right, nowrap, has_bg;
    uint32_t bg;
    int fill, frame, run, run_end, anchor, anchor_end;
    int32_t h;
    int32_t top;                /* (cell n of a table: row n's top) */
};
static struct cell cells[BW_MAX_CELLS];
static int ncells;

static void read_html(struct lay *l, const char *h, size_t i, size_t n);

static void read_cell(struct lay *l, struct lay *c, const struct cell *q, const char *h, int left, int right, int32_t y)
{
    *c = *l;
    c->k.left = c->x = left;
    c->k.right = right > left + 10 ? right : left + 10;
    c->y = y;
    c->line_start = l->d->nruns;
    c->space = c->started = c->pre_start = c->side = false;
    c->gap = c->k.uline = c->k.mono = c->k.pre = c->k.head = c->k.nlists = c->button = c->cells = 0;
    c->wrapped = q->col ? BW_CELL : BW_APART;
    c->link = -1;
    c->k.link_rgb = false;
    if (q->part_t)
        cell_el(c, q->part, q->part_t, q->part_n);
    if (q->row_t)
        cell_el(c, "tr", q->row_t, q->row_n);
    c->k.bold = q->th;
    cell_el(c, q->th ? "th" : "td", q->t, q->tn);
    c->base = c->nels;
    c->k.center = q->center;
    c->k.ralign = q->right;
    if (q->has_bg)
        c->k.bg = q->bg;
    c->form = q->form >= 0 ? q->form : l->form;
    c->nest = l->nest + 1;
    c->min = c->max = 0;
    read_html(c, h, q->a, q->b);
    if (c->button)
        end_button(c);
    if (!line_empty(c))
        end_line(c);
    while (c->nels > c->base)
        el_end(c);
}

static void measure_cell(struct lay *l, struct cell *q, const char *h)
{
    struct bw_doc *d = l->d;
    uint32_t pool_n = d->pool_n;
    int nruns = d->nruns, nlinks = d->nlinks, ninputs = d->ninputs, nforms = d->nforms, nanchors = d->nanchors, nimages = d->nimages;
    struct lay c, from = *l;
    from.measuring = true;
    read_cell(&from, &c, q, h, 0, 20000, 0);
    q->min = c.min;
    q->max = c.max > c.min ? c.max : c.min;
    if (q->nowrap)
        q->min = q->max;
    d->pool_n = pool_n;
    d->nruns = nruns;
    d->nlinks = nlinks;
    d->ninputs = ninputs;
    d->nforms = nforms;
    d->nanchors = nanchors;
    d->nimages = nimages;
    d->truncated = false;
}

static void aligns(const struct sty *st, const char *t, int n, struct cell *q)
{
    char v[60];
    if (HAS(st, C_ALIGN)) {
        q->center = st->v[C_ALIGN] == 1;
        q->right = st->v[C_ALIGN] == 2;
    } else if (attr(t, n, "align", v, sizeof v)) {
        q->center = bw_starts(v, strlen(v), "center") || bw_eq(v, "middle");
        q->right = bw_starts(v, strlen(v), "right");
    }
    if (HAS(st, C_VALIGN))
        q->valign = (uint8_t)st->v[C_VALIGN];
    else if (attr(t, n, "valign", v, sizeof v))
        q->valign = bw_starts(v, strlen(v), "top") || bw_starts(v, strlen(v), "baseline") ? 1 : bw_starts(v, strlen(v), "bottom") ? 2 : 0;
    uint32_t c;
    if (background_of(st, t, n, &c)) {
        q->bg = c;
        q->has_bg = true;
    }
}

static int number_attr(const char *t, int n, const char *name, int none, int most)
{
    char v[12];
    bool pct;
    if (!attr(t, n, name, v, sizeof v) || !bw_digit(v[0]))
        return none;
    int k = length_of(v, &pct);
    return k > most ? most : k;
}

/* The table whose contents are h[i..n). false: too big for this; its
 * cells are then shown one after another. */
static bool table(struct lay *l, const char *t, int tn, const char *h, size_t i, size_t n)
{
    struct bw_doc *d = l->d;
    int base = ncells, rows = 0, cols = 0, row = -1, col = 0, open = -1;
    int busy[BW_MAX_COLS] = { 0 };              /* rows a cell above still takes */
    struct cell of_table = { .form = -1, .fill = -1, .frame = -1 }, of_row, of_part;
    int form = l->form;
    const struct sty *ts = l->st;               /* the table's own */
    struct sty s;
    struct who who;
    int depth = l->nels, part_depth = depth;    /* its parts and rows stand on the stack while their cells are listed */
    char tv[16];
    aligns(ts, t, tn, &of_table);
    bool by_attr = attr(t, tn, "align", tv, sizeof tv);         /* (align= places the table itself, text-align what is in it) */
    bool t_center = (by_attr && bw_starts(tv, strlen(tv), "center")) || (l->k.center && !by_attr) ||
                    (HAS(ts, C_ML) && LEN_UNIT(ts->v[C_ML]) == U_AUTO && HAS(ts, C_MR) && LEN_UNIT(ts->v[C_MR]) == U_AUTO);
    bool t_right = (by_attr && bw_starts(tv, strlen(tv), "right")) || l->k.ralign;
    if (!HAS(ts, C_ALIGN))
        of_table.center = of_table.right = false;
    of_table.valign = 0;
    of_row = of_part = of_table;
    bool fresh = true;                          /* the next cell starts a row */
    struct mark m;
    size_t caption = 0, caption_end = 0;
    while (i < n) {
        if (h[i] != '<') {
            i++;
            continue;
        }
        size_t at = i;
        read_mark(h, n, i, &m);
        i = m.next;
        if (m.kind < M_OPEN)
            continue;
        bool cell = bw_eq(m.name, "td") || bw_eq(m.name, "th"), tr = bw_eq(m.name, "tr");
        if (m.kind == M_CLOSE) {
            if ((cell || tr) && open >= 0) {
                cells[open].b = at;
                open = -1;
            }
            if (tr)
                fresh = true;
            if (is_part(m.name) && open < 0) {
                of_table.part_t = NULL;
                l->nels = part_depth = depth;
            }
            if (open < 0 && bw_eq(m.name, "form"))
                form = -1;
            continue;
        }
        if (bw_eq(m.name, "table")) {
            find_end(h, n, i, "table", &i);
        } else if (is_raw(m.name)) {
            i = raw_end(h, n, i, m.name);
        } else if (bw_eq(m.name, "caption") && open < 0) {
            caption = i;
            caption_end = find_end(h, n, i, "caption", &i);
        } else if (is_part(m.name)) {
            if (open >= 0)
                cells[open].b = at;
            open = -1;
            fresh = true;
            l->nels = depth;
            identify(&who, m.name, m.t, m.n);
            style_of(l, &who, m.t, m.n, &s);
            of_table.part_t = NULL;
            of_row = of_table;
            if (hidden(m.name, m.t, m.n, &s)) {
                find_end(h, n, i, m.name, &i);
                continue;
            }
            of_table.part_t = m.t;
            of_table.part_n = m.n;
            bw_copy(of_table.part, sizeof of_table.part, m.name, -1);
            el_push(l, &who, m.name);
            part_depth = l->nels;
            of_row = of_table;
            aligns(&s, m.t, m.n, &of_row);
            of_part = of_row;
        } else if (tr) {
            if (open >= 0)
                cells[open].b = at;
            open = -1;
            fresh = true;
            of_row = of_table.part_t ? of_part : of_table;
            l->nels = part_depth;
            identify(&who, "tr", m.t, m.n);
            style_of(l, &who, m.t, m.n, &s);
            aligns(&s, m.t, m.n, &of_row);
            of_row.row_t = m.t;
            of_row.row_n = m.n;
            if (hidden("tr", m.t, m.n, &s))
                find_end(h, n, i, "tr", &i);
            else
                el_push(l, &who, "tr");
        } else if (cell) {
            if (open >= 0)
                cells[open].b = at;
            open = -1;
            identify(&who, m.name, m.t, m.n);
            style_of(l, &who, m.t, m.n, &s);
            if (hidden("td", m.t, m.n, &s)) {
                find_end(h, n, i, m.name, &i);
                continue;
            }
            if (fresh) {
                fresh = false;
                row++;
                col = 0;
                if (row)
                    for (int c = 0; c < BW_MAX_COLS; c++)
                        busy[c] -= busy[c] > 0;
            }
            while (col < BW_MAX_COLS && busy[col])
                col++;
            if (ncells >= BW_MAX_CELLS || col >= BW_MAX_COLS) {
                ncells = base;
                l->nels = depth;
                return false;
            }
            struct cell *q = &cells[open = ncells++];
            *q = of_row;
            q->th = bw_eq(m.name, "th");
            if (q->th)
                q->center = true;
            aligns(&s, m.t, m.n, q);
            q->t = m.t;
            q->tn = m.n;
            q->nowrap = has_attr(m.t, m.n, "nowrap") || (HAS(&s, C_WHITE) && s.v[C_WHITE] == WHITE_NOWRAP);
            q->pad = HAS(&s, C_PL) ? css_px(s.v[C_PL], l->k.px, 0) : -1;
            q->pad = q->pad > 40 ? 40 : q->pad;
            q->edge = HAS(&s, C_EDGE) ? s.v[C_EDGE] : HAS(&s, C_EDGE_B) ? s.v[C_EDGE_B] : NO_COLOUR;
            q->a = i;
            q->b = n;
            q->row = row;
            q->col = col;
            q->cols = number_attr(m.t, m.n, "colspan", 1, BW_MAX_COLS - col);
            q->rows = number_attr(m.t, m.n, "rowspan", 1, 9999);
            q->cols = q->cols < 1 ? 1 : q->cols;
            q->rows = q->rows < 1 ? 9999 : q->rows;             /* 0: to the end */
            bool pct;
            l->st = &s;
            int w = size_attr(l, m.t, m.n, "width", C_WIDTH, &pct);
            l->st = ts;
            q->fixed = pct ? 0 : w;
            q->pct = pct ? w : 0;
            q->form = form;
            for (int c = col; c < col + q->cols; c++)
                busy[c] = q->rows;
            col += q->cols;
            cols = col > cols ? col : cols;
            rows = row + 1;
        } else if (open < 0 && (bw_eq(m.name, "form") || (bw_eq(m.name, "input") && !l->measuring))) {
            if (bw_eq(m.name, "input")) {
                char ty[10];
                int was = l->form;
                l->form = form;
                if (attr(m.t, m.n, "type", ty, sizeof ty) && bw_eq(ty, "hidden"))
                    add_input(l, m.t, m.n, NULL, NULL);
                l->form = was;
            } else if (!l->measuring) {
                open_tag(l, m.name, m.t, m.n);
                form = l->form;
            }
        }
    }
    l->nels = depth;
    int count = ncells - base;
    struct cell *q0 = &cells[base];
    if (caption_end > caption && !l->measuring) {
        l->k.grey++;
        l->k.center++;
        int was = l->base;
        l->base = l->nels;                      /* (its end tags end nothing outside it) */
        read_html(l, h, caption, caption_end);
        block(l, 2);
        while (l->nels > l->base)
            el_end(l);
        l->base = was;
        l->k.center--;
        l->k.grey--;
    }
    if (!count) {
        l->form = form;
        return true;
    }

    /* how wide each column wants to be */
    bool wp;
    int want = size_attr(l, t, tn, "width", C_WIDTH, &wp), pad = number_attr(t, tn, "cellpadding", 3, 30);
    int gap = number_attr(t, tn, "cellspacing", 2, 30);
    char bv[8];
    bool border = attr(t, tn, "border", bv, sizeof bv) && bv[0] != '0';
    int cmin[BW_MAX_COLS] = { 0 }, cmax[BW_MAX_COLS] = { 0 }, cpct[BW_MAX_COLS] = { 0 }, wide[BW_MAX_COLS] = { 0 };
    bool cfix[BW_MAX_COLS] = { false };
    for (int k = 0; k < count; k++) {
        struct cell *q = &q0[k];
        if (q->rows > rows - q->row)
            q->rows = rows - q->row;
        measure_cell(l, q, h);
        q0 = &cells[base];
        q->pad = q->pad < 0 ? pad : q->pad;
        q->min += 2 * q->pad;
        q->max += 2 * q->pad;
        if (q->fixed)
            q->max = q->fixed > q->min ? q->fixed : q->min;
        if (q->cols > 1)
            continue;
        cmin[q->col] = q->min > cmin[q->col] ? q->min : cmin[q->col];
        cmax[q->col] = q->max > cmax[q->col] ? q->max : cmax[q->col];
        cpct[q->col] = q->pct > cpct[q->col] ? q->pct : cpct[q->col];
        cfix[q->col] = cfix[q->col] || q->fixed;
    }
    for (int k = 0; k < count; k++) {           /* what cells over several columns still need */
        const struct cell *q = &q0[k];
        if (q->cols < 2)
            continue;
        int lo = gap * (q->cols - 1), hi = lo;
        for (int c = q->col; c < q->col + q->cols; c++)
            lo += cmin[c], hi += cmax[c];
        for (int c = 0; c < q->cols; c++) {
            if (q->min > lo)
                cmin[q->col + c] += (q->min - lo) / q->cols + (c < (q->min - lo) % q->cols);
            if (q->max > hi)
                cmax[q->col + c] += (q->max - hi) / q->cols + (c < (q->max - hi) % q->cols);
        }
    }
    int64_t least = 0, most = 0;
    int spaces = gap * (cols + 1), room = l->k.right - l->k.left - spaces;
    for (int c = 0; c < cols; c++) {
        cmax[c] = cmax[c] > cmin[c] ? cmax[c] : cmin[c];
        least += cmin[c];
        most += cmax[c];
    }
    if (l->measuring) {
        int lo = l->k.left + spaces + (int)(least > 20000 ? 20000 : least), hi = l->k.left + spaces + (int)(most > 20000 ? 20000 : most);
        if (want && !wp && l->k.left + want > lo)
            lo = hi = l->k.left + want;
        l->min = lo > l->min ? lo : l->min;
        l->max = hi > l->max ? hi : l->max;
        ncells = base;
        return true;
    }
    room = room < cols * 8 ? cols * 8 : room;
    int inner = want ? (wp ? (int)((int64_t)(l->k.right - l->k.left) * want / 100) : want) - spaces : (int)(most < room ? most : room);
    if (!want)
        for (int c = 0; c < cols; c++)
            if (cpct[c] && (int64_t)cmax[c] * 100 / cpct[c] > inner)
                inner = (int)((int64_t)cmax[c] * 100 / cpct[c]);
    inner = inner < least ? (int)least : inner;
    inner = inner > room ? room : inner;
    most = 0;
    for (int c = 0; c < cols; c++) {
        if (cpct[c]) {
            int w = (int)((int64_t)inner * cpct[c] / 100);
            cmax[c] = w > cmin[c] ? w : cmin[c];
        }
        most += cmax[c];
    }
    int used = 0;
    if (inner >= most) {
        int64_t open_w = 0;
        bool all = true;
        for (int c = 0; c < cols; c++)
            if (!cfix[c] && !cpct[c])
                open_w += cmax[c] + 1, all = false;
        for (int c = 0; c < cols; c++) {
            wide[c] = cmax[c];
            if (all)
                wide[c] += (int)((int64_t)(inner - most) * (cmax[c] + 1) / (most + cols));
            else if (!cfix[c] && !cpct[c])
                wide[c] += (int)((int64_t)(inner - most) * (cmax[c] + 1) / open_w);
        }
    } else if (inner >= least) {
        for (int c = 0; c < cols; c++)
            wide[c] = cmin[c] + (int)((int64_t)(cmax[c] - cmin[c]) * (inner - least) / (most - least > 0 ? most - least : 1));
    } else {
        for (int c = 0; c < cols; c++)
            wide[c] = (int)((int64_t)cmin[c] * inner / (least ? least : 1));
    }
    int cx[BW_MAX_COLS + 1];
    for (int c = 0; c < cols; c++)
        used += wide[c];
    int x = l->k.left + gap, over = l->k.right - l->k.left - used - spaces;
    if (over > 0)
        x += t_right ? over : t_center ? over / 2 : 0;
    for (int c = 0; c < cols; c++) {
        cx[c] = x;
        x += wide[c] + gap;
    }

    /* the rows */
    int32_t y = l->y + gap;
    int k = 0;
    for (int rw = 0; rw < rows && !d->truncated; rw++) {
        q0[rw].top = y;                         /* (rows are no more than cells) */
        int32_t tall = 4;
        int first = k;
        for (; k < count && q0[k].row == rw && !d->truncated; k++) {
            struct cell *q = &q0[k];
            int w = gap * (q->cols - 1);
            for (int c = q->col; c < q->col + q->cols && c < cols; c++)
                w += wide[c];
            q->fill = q->frame = -1;
            for (int j = 0; j < 2; j++) {       /* behind it, then round it */
                if (j ? !border && q->edge == NO_COLOUR : !q->has_bg)
                    continue;
                struct bw_run *r = new_run(l);
                if (!r)
                    break;
                r->kind = j ? BW_FRAME : BW_FILL;
                r->rgb = j ? (q->edge == NO_COLOUR ? 0xa0a0a0 : (uint32_t)q->edge) : q->bg;
                r->x = cx[q->col];
                r->y = y;
                r->w = w;
                *(j ? &q->frame : &q->fill) = d->nruns - 1;
            }
            struct lay c;
            q->run = d->nruns;
            q->anchor = d->nanchors;
            read_cell(l, &c, q, h, cx[q->col] + q->pad, cx[q->col] + w - q->pad, y + (q->pad > 8 ? 8 : q->pad));
            q->run_end = d->nruns;
            q->anchor_end = d->nanchors;
            q->h = c.y + (q->pad > 8 ? 8 : q->pad) - y;
            if (q->form < 0)
                l->form = c.form;               /* a form begun in one cell goes on in the next */
        }
        for (int j = 0; j < k; j++)
            if (q0[j].row + q0[j].rows - 1 == rw && q0[j].top >= 0 && (j >= first || q0[j].rows > 1)) {
                int32_t need = q0[j].h - (y - q0[q0[j].row].top);
                tall = need > tall ? need : tall;
            }
        for (int j = 0; j < k; j++) {
            struct cell *q = &q0[j];
            if (q->row + q->rows - 1 != rw || (j < first && q->rows < 2))
                continue;
            int32_t full = y + tall - q0[q->row].top;
            if (q->fill >= 0)
                d->runs[q->fill].h = full;
            if (q->frame >= 0)
                d->runs[q->frame].h = full;
            int32_t dy = q->valign == 1 ? 0 : q->valign == 2 ? full - q->h : (full - q->h) / 2;
            if (dy > 0) {
                for (int j2 = q->run; j2 < q->run_end; j2++)
                    d->runs[j2].y += dy;
                for (int j2 = q->anchor; j2 < q->anchor_end; j2++)
                    d->anchors[j2].y += dy;
            }
        }
        y += tall + gap;
    }
    ncells = base;
    l->form = form;
    l->y = y;
    l->line_start = d->nruns;
    l->x = l->k.left;
    l->space = false;
    l->started = true;
    return true;
}

/* The page's style sheets, in their order, before anything is laid out. */
static void read_sheets(struct lay *l, const char *h, size_t n, int width)
{
    struct bw_doc *d = l->d;
    struct mark m;
    css_begin(width);
    if (d->no_sheets)
        return;
    for (size_t i = 0; i < n;) {
        if (h[i] != '<') {
            i++;
            continue;
        }
        read_mark(h, n, i, &m);
        i = m.next;
        if (m.kind != M_OPEN)
            continue;
        char v[BW_URL_MAX];
        bool style = bw_eq(m.name, "style");
        size_t e = is_raw(m.name) ? raw_end(h, n, i, m.name) : i;
        if ((style || bw_eq(m.name, "link")) && (!attr(m.t, m.n, "media", v, sizeof v) || css_media(v, (int)strlen(v)))) {
            const char *css;
            size_t len;
            if (style) {
                css_take(h + i, e - i);
            } else if (attr(m.t, m.n, "rel", v, sizeof v) && css_has(v, (int)strlen(v), "stylesheet") && !css_has(v, (int)strlen(v), "alternate") &&
                       attr(m.t, m.n, "href", v, sizeof v) && v[0] && d->nsheets < BW_MAX_SHEETS) {
                d->sheets[d->nsheets] = pool_add(l, v, (int)strlen(v));
                if (d->truncated)
                    return;
                d->nsheets++;
                if (d->sheet && d->sheet(d->ctx, v, &css, &len))
                    css_take(css, len);
            }
        }
        i = e;
    }
    css_end();
}

static void read_html(struct lay *l, const char *h, size_t i, size_t n)
{
    struct bw_doc *d = l->d;
    struct mark m;
    bool look = true;                           /* worth looking for the ends of hidden things */
    while (i < n && !d->truncated) {
        if (h[i] != '<') {
            size_t j = i;
            while (j < n && h[j] != '<')
                j++;
            text_chunk(l, h + i, j - i);
            i = j;
            continue;
        }
        read_mark(h, n, i, &m);
        i = m.next;
        if (m.kind == M_TEXT)
            text_chunk(l, "&lt;", 4);           /* a lone '<' */
        if (m.kind < M_OPEN)
            continue;
        if (m.kind == M_CLOSE) {
            el_close(l, m.name);
            continue;
        }
        el_implied(l, m.name);
        struct who who;
        struct sty s;
        identify(&who, m.name, m.t, m.n);
        style_of(l, &who, m.t, m.n, &s);
        bool nothing = is_void(m.name), listed = bw_eq(m.name, "li");
        if (look && hidden(m.name, m.t, m.n, &s)) {
            if (nothing)
                continue;
            size_t next, e = find_end(h, n, i, m.name, &next);
            if (e < n) {
                i = next;
                continue;
            }
            look = false;
        }
        l->st = &s;
        if (bw_eq(m.name, "select") && !l->skip) {
            size_t next, e = find_end(h, n, i, "select", &next);
            add_select(l, m.t, m.n, h, i, e);
            l->st = &no_style;
            i = next;
            continue;
        }
        if (bw_eq(m.name, "table") && l->nest < BW_MAX_NEST && !l->skip) {
            size_t next, e = find_end(h, n, i, "table", &next);
            block(l, 6);
            place_gap(l);
            bool on = el_push(l, &who, m.name), fits;
            el_look(l, m.name, m.t, m.n, &s);
            l->k.center = on ? els[l->nels - 1].was.center : l->k.center;       /* (that is for its cells) */
            l->k.ralign = on ? els[l->nels - 1].was.ralign : l->k.ralign;
            fits = table(l, m.t, m.n, h, i, e);
            if (on)
                el_end(l);
            if (fits) {
                l->st = &no_style;
                block(l, 6);
                i = next;
                continue;
            }
        }
        /* beside the one before, or on its own though its kind isn't */
        int show = HAS(&s, C_SHOW) ? s.v[C_SHOW] : 0, k = -1;
        bool side = is_block(m.name) && (show == SHOW_INLINE || (listed && (l->k.row || (HAS(&s, C_FLOAT) && s.v[C_FLOAT]))));
        bool alone = !is_block(m.name) && (show == SHOW_BLOCK) && !l->skip && !bw_eq(m.name, "body") && !bw_eq(m.name, "html");
        if (alone)
            block(l, HAS(&s, C_MT) ? side_px(l, &s, C_MT) : 0);
        if (!nothing && el_push(l, &who, m.name)) {
            k = l->nels - 1;
            els[k].side = side;
            els[k].block = alone;
            if (HAS(&s, C_MB)) {
                els[k].gap = side_px(l, &s, C_MB);
                els[k].gap = els[k].gap > 50 ? 50 : els[k].gap;
            }
        }
        l->side = side;
        l->edge_gap = HAS(&s, C_MT) ? side_px(l, &s, C_MT) : -1;
        l->edge_gap = l->edge_gap > 50 ? 50 : l->edge_gap;
        open_tag(l, m.name, m.t, m.n);
        l->side = false;
        l->edge_gap = -1;
        if (k >= 0) {
            el_look(l, m.name, m.t, m.n, &s);
            if (bw_eq(m.name, "body") || bw_eq(m.name, "html")) {
                l->k.has_rgb = false;           /* (its colour is the page's) */
                uint32_t c;
                if (background_of(&s, "", 0, &c) && !l->nest)
                    d->bg = l->k.bg = c;
                if (HAS(&s, C_COLOUR))
                    l->text = (uint32_t)s.v[C_COLOUR];
            }
            l->k.row = (bw_eq(m.name, "ul") || bw_eq(m.name, "ol") || bw_eq(m.name, "menu")) && show == SHOW_ROW;
            if ((is_block(m.name) && !side) || alone || bw_eq(m.name, "body") || bw_eq(m.name, "html"))
                el_box(l, &els[k], m.name, &s);
        } else if (alone) {
            block(l, 0);
        }
        l->st = &no_style;
        if (is_raw(m.name)) {                   /* their contents, up to the end tag */
            size_t e = raw_end(h, n, i, m.name);
            if (bw_eq(m.name, "textarea")) {
                if (d->ninputs && !d->inputs[d->ninputs - 1].value[0]) {
                    char *v = d->inputs[d->ninputs - 1].value;
                    v[decode(h + i, e - i, l->cs, true, v, BW_VALUE_MAX - 1)] = 0;
                    for (; *v; v++)
                        if (bw_space(*v))
                            *v = ' ';
                }
            } else if (bw_eq(m.name, "title") || bw_eq(m.name, "xmp") || bw_eq(m.name, "plaintext")) {
                text_chunk(l, h + i, e - i);
            }
            i = e;
        }
    }
}

void bw_layout(struct bw_doc *d, const char *h, size_t n, enum bw_charset cs, bool plain, int width)
{
    d->pool_n = 1;              /* offset 0 is "" */
    if (d->pool_cap)
        d->pool[0] = 0;
    d->nruns = d->nlinks = d->ninputs = d->nforms = d->nanchors = d->nimages = d->nsheets = 0;
    d->title[0] = d->base[0] = 0;
    d->width = d->height = 0;
    d->truncated = false;
    d->bg = 0xffffff;
    ncells = 0;
    static struct lay L;
    struct lay *l = &L;
    memset(l, 0, sizeof *l);
    l->d = d;
    l->cs = cs;
    l->st = &no_style;
    l->edge_gap = -1;
    l->k.px = 16;
    l->k.dots = true;
    l->k.left = l->x = MARGIN;
    l->k.right = width - MARGIN;
    if (l->k.right < l->k.left + 80)
        l->k.right = l->k.left + 80;
    l->y = 8;
    l->link = -1;
    l->form = -1;
    l->k.bg = 0xffffff;
    l->linkc = 0x0000cc;
    if (plain) {
        l->k.pre = l->k.mono = 1;
        l->wrap = true;
        css_begin(width);
        char buf[2048];
        size_t i = 0;
        while (i < n && !d->truncated) {
            size_t take = n - i > 1500 ? 1500 : n - i;
            while (take < n - i && take > 1 && ((uint8_t)h[i + take] & 0xc0) == 0x80)
                take--;
            int k = decode(h + i, take, cs, false, buf, sizeof buf);
            add_text(l, buf, k);
            i += take;
        }
    } else {
        read_sheets(l, h, n, width);
        read_html(l, h, 0, n);
    }
    if (l->button)
        end_button(l);
    if (!line_empty(l))
        end_line(l);
    while (l->nels)
        el_end(l);
    d->height = l->y + 16;
    if (d->width < width)
        d->width = width;
}

/* ---- finding things on the page ---- */
static void run_box(const struct bw_doc *d, const struct bw_run *r, int32_t *top, int32_t *bottom)
{
    *top = r->y;
    *bottom = r->y + r->h;
    if (r->kind == BW_TEXT) {
        int a, ds;
        d->metrics(d->ctx, r->style, &a, &ds);
        *top = r->y - a;
        *bottom = r->y + ds;
    }
}

int bw_hit(const struct bw_doc *d, int32_t x, int32_t y)
{
    for (int i = 0; i < d->nruns; i++) {
        const struct bw_run *r = &d->runs[i];
        int32_t top, bottom;
        if (r->kind == BW_FILL || r->kind == BW_FRAME || x < r->x || x >= r->x + r->w)
            continue;
        run_box(d, r, &top, &bottom);
        if (y >= top && y < bottom)
            return i;
    }
    return -1;
}

bool bw_place_at(const struct bw_doc *d, int32_t x, int32_t y, struct bw_place *p)
{
    int best = -1;
    int64_t least = 0;
    for (int i = 0; i < d->nruns; i++) {
        const struct bw_run *r = &d->runs[i];
        int32_t top, bottom;
        if (r->kind != BW_TEXT || !r->len)
            continue;
        run_box(d, r, &top, &bottom);
        int64_t dy = y < top ? top - y : y >= bottom ? y - bottom + 1 : 0, dx = x < r->x ? r->x - x : x > r->x + r->w ? x - r->x - r->w : 0;
        int64_t far = dy * 100 + dx;
        if (best < 0 || far < least)
            best = i, least = far;
    }
    if (best < 0)
        return false;
    const struct bw_run *r = &d->runs[best];
    int lo = 0, hi = r->len;                    /* the character edge nearest x */
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (r->x + (d->measure(d->ctx, r->style, d->pool + r->text, mid) + d->measure(d->ctx, r->style, d->pool + r->text, mid + 1)) / 2 < x)
            lo = mid + 1;
        else
            hi = mid;
    }
    p->run = best;
    p->off = lo;
    return true;
}

static int next_text(const struct bw_doc *d, int run)
{
    do
        run++;
    while (run < d->nruns && (d->runs[run].kind != BW_TEXT || !d->runs[run].len));
    return run;
}

/* What stands between two runs of text: a space, a tab, a new line, or 0. */
static char between(const struct bw_run *a, const struct bw_run *b)
{
    if (b->join == BW_CELL)
        return '\t';
    if (a->y == b->y && b->x >= a->x + a->w - 1)
        return b->x - a->x - a->w > 1 ? ' ' : 0;
    return b->join == BW_WRAPPED ? ' ' : b->join == BW_CUT ? 0 : '\r';
}

/* The character at a place, and on to the next one; 0 at the end. */
static char step(const struct bw_doc *d, struct bw_place *p)
{
    const struct bw_run *r = &d->runs[p->run];
    if (p->off < r->len) {
        char c = d->pool[r->text + (uint32_t)p->off++];
        return c ? c : ' ';
    }
    int nx = next_text(d, p->run);
    if (nx >= d->nruns)
        return 0;
    char c = between(r, &d->runs[nx]);
    p->run = nx;
    p->off = 0;
    return c ? c : step(d, p);
}

int bw_copy_text(const struct bw_doc *d, struct bw_place a, struct bw_place b, char *out, int cap)
{
    int n = 0;
    if (a.run >= d->nruns)
        return 0;
    while (n < cap - 1 && (a.run < b.run || (a.run == b.run && a.off < b.off))) {
        char c = step(d, &a);
        if (!c)
            break;
        out[n++] = c;
    }
    out[n] = 0;
    return n;
}

static char fold(char c) { return c == '\t' || c == '\r' || c == '\n' || (uint8_t)c == 0xca ? ' ' : bw_lower(c); }

bool bw_find(const struct bw_doc *d, const char *what, struct bw_place from, struct bw_place *start, struct bw_place *end)
{
    if (!what[0])
        return false;
    if (from.run >= d->nruns || d->runs[from.run].kind != BW_TEXT)
        from.run = next_text(d, from.run), from.off = 0;
    for (; from.run < d->nruns; from.run = next_text(d, from.run), from.off = 0) {
        const struct bw_run *r = &d->runs[from.run];
        for (int o = from.off; o < r->len; o++) {
            if (fold(d->pool[r->text + (uint32_t)o]) != fold(what[0]))
                continue;
            struct bw_place p = { from.run, o };
            const char *w = what;
            while (*w && fold(step(d, &p)) == fold(*w))
                w++;
            if (!*w) {
                *start = (struct bw_place){ from.run, o };
                *end = p;
                return true;
            }
        }
    }
    return false;
}

int32_t bw_anchor_y(const struct bw_doc *d, const char *name)
{
    for (int i = 0; i < d->nanchors; i++)
        if (!strcmp(d->pool + d->anchors[i].name, name))
            return d->anchors[i].y;
    return -1;
}
