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

bool bw_colour(const char *s, uint32_t *rgb)
{
    while (bw_space(*s))
        s++;
    int n = 0;
    uint32_t v = 0;
    const char *h = *s == '#' ? s + 1 : s;
    while (n < 7 && hexval(h[n]) >= 0)
        v = v << 4 | (uint32_t)hexval(h[n++]);
    if ((n == 3 || n == 6) && !bw_alpha(h[n]) && !bw_digit(h[n]) && (*s == '#' || n == 6)) {
        *rgb = n == 6 ? v : (v >> 8) * 0x110000 | (v >> 4 & 15) * 0x1100 | (v & 15) * 0x11;
        return true;
    }
    if (bw_starts(s, strlen(s), "rgb")) {
        uint32_t c = 0;
        for (n = 0; n < 3; n++) {
            while (*s && !bw_digit(*s))
                s++;
            if (!*s)
                return false;
            uint32_t d = 0;
            while (bw_digit(*s) && d < 1000)
                d = d * 10 + (uint32_t)(*s++ - '0');
            if (*s == '%')
                d = d * 255 / 100;
            while (*s && *s != ',' && *s != ' ' && *s != ')')
                s++;
            c = c << 8 | (d > 255 ? 255 : d);
        }
        *rgb = c;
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

/* ---- layout ---- */
#define MARGIN 10
#define INDENT 30
#define LEADING 2

enum { SIZE_9, SIZE_10, SIZE_12, SIZE_14, SIZE_18, SIZE_24 };

/* An element that changed the look: what to go back to when it ends. */
struct el {
    char name[12];
    int depth;                  /* the same element, plain, open inside it */
    int bold, small, big, center, right;
    bool has_rgb, link_rgb;
    uint32_t rgb, bg;
    int fill;                   /* its background's run, -1: none */
};

struct lay {
    struct bw_doc *d;
    enum bw_charset cs;
    int right;                  /* the right edge for text */
    int left;                   /* the left edge now (indents) */
    int x;                      /* where the next word goes */
    int32_t y;                  /* the top of the line being filled */
    int line_start;             /* the line's first run */
    bool space;                 /* a collapsed space is waiting */
    int gap;                    /* space wanted above the next line */
    bool started;               /* something has been laid out */
    /* the current style */
    int bold, italic, uline, mono, small, big, center, pre, grey;
    bool pre_start;             /* just after <pre>: a newline here is dropped */
    int head;                   /* 1-6: in <hN> */
    int link;                   /* the current link, -1: none */
    int skip;                   /* inside script, style, head, select... */
    int title;                  /* in <title> */
    int form;                   /* the current form, -1 */
    int lists[8];               /* -1: <ul>, else the next number of an <ol> */
    int nlists;
    int cells;                  /* cells so far in this table row */
    int ralign;                 /* lines end at the right edge */
    bool has_rgb, link_rgb;     /* a colour was asked for; inside the link */
    uint32_t rgb, bg, text, linkc;      /* it; what is behind; the page's own two */
    struct el els[32];
    int nels;
    int nest;                   /* tables this is in */
    bool measuring;             /* only finding out how wide it wants to be: */
    int min, max;               /* ... at least, and with room for everything */
    int wrapped;                /* enum bw_join: why this line began */
    int button;                 /* in <button>: its label is being collected */
    char label[64];
    int label_n;
};

static uint8_t cur_style(const struct lay *l)
{
    int fam = l->mono ? BW_MONO : l->head ? BW_HEAD : BW_SERIF;
    int size;
    if (l->head)
        size = l->head == 1 ? SIZE_24 : l->head == 2 ? SIZE_18 : l->head == 3 ? SIZE_14 : l->head == 4 ? SIZE_12
                                                                                                      : SIZE_10;
    else if (l->mono)
        size = SIZE_10;
    else
        size = SIZE_12;
    size += l->big - l->small;
    if (size < SIZE_9)
        size = SIZE_9;
    if (size > SIZE_24)
        size = SIZE_24;
    int face = (l->bold || l->head ? BW_BOLD : 0) | (l->italic ? BW_ITALIC : 0) |
               (l->uline || l->link >= 0 ? BW_ULINE : 0);
    return BW_STYLE(fam, size, face);
}

static int cur_colour(const struct lay *l)
{
    return l->link >= 0 ? BW_LINK : l->grey ? BW_GREY : BW_BLACK;
}

static int light(uint32_t c) { return (int)((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10; }

/* The colour for text: what the page asks for, as long as it can be read
 * on what is behind it (which this browser may not have drawn). */
static uint32_t cur_rgb(const struct lay *l)
{
    bool link = l->link >= 0;
    uint32_t c = link ? (l->link_rgb ? l->rgb : l->linkc) : l->has_rgb ? l->rgb : l->grey ? 0x707070 : l->text;
    int d = light(c) - light(l->bg);
    if (d > -60 && d < 60)
        c = light(l->bg) > 128 ? (link ? 0x0000cc : 0x000000) : (link ? 0x99ccff : 0xffffff);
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
    int shift = !any || l->measuring ? 0 : l->ralign ? l->right - (int)maxx : l->center ? (l->right - (int)maxx) / 2 : 0;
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
    l->x = l->left;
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

static void block(struct lay *l, int gap)
{
    if (!line_empty(l))
        end_line(l);
    if (gap > l->gap)
        l->gap = gap;
    l->x = l->left;
    l->space = false;
}

static void add_word(struct lay *l, const char *w, int n)
{
    struct bw_doc *d = l->d;
    uint8_t st = cur_style(l);
    int sw = l->space && !line_empty(l) ? d->measure(d->ctx, st, " ", 1) : 0;
    int ww = d->measure(d->ctx, st, w, n);
    if (!line_empty(l) && l->x + sw + ww > l->right && !l->pre) {
        end_line(l);
        l->wrapped = BW_WRAPPED;
        sw = 0;
    }
    if (l->measuring && l->left + ww > l->min)
        l->min = l->left + ww;
    /* a word too long for a line: cut it */
    while (line_empty(l) && !l->pre && ww > l->right - l->left && n > 1) {
        int fit = n - 1;
        while (fit > 1 && d->measure(d->ctx, st, w, fit) > l->right - l->left)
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

/* Text between tags, already in Mac Roman. */
static void add_text(struct lay *l, const char *s, int n)
{
    if (l->button) {
        for (int i = 0; i < n && l->label_n < (int)sizeof l->label - 1; i++)
            if (!(bw_space(s[i]) && (!l->label_n || l->label[l->label_n - 1] == ' ')))
                l->label[l->label_n++] = bw_space(s[i]) ? ' ' : s[i];
        return;
    }
    if (l->pre) {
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
            /* tabs to spaces (8 columns) */
            char buf[512];
            int bn = 0, col = 0;
            for (int k = i; k < j && bn < (int)sizeof buf - 8; k++) {
                if (s[k] == '\t') {
                    do
                        buf[bn++] = ' ';
                    while (++col % 8 && bn < (int)sizeof buf - 1);
                } else {
                    buf[bn++] = s[k];
                    col++;
                }
            }
            if (bn)
                add_word(l, buf, bn);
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
    if (!line_empty(l) && l->x + sw + w > l->right) {
        end_line(l);
        l->wrapped = BW_WRAPPED;
        sw = 0;
    }
    int least = kind == BW_IMAGE && w > 64 ? 64 : w;  /* a big picture can shrink */
    if (l->measuring && l->left + least > l->min)
        l->min = l->left + least;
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

/* What a style="" attribute says about `prop` (the last word counts). */
static bool css(const char *st, const char *prop, char *out, int cap)
{
    bool found = false;
    int pl = (int)strlen(prop);
    while (*st) {
        while (bw_space(*st) || *st == ';')
            st++;
        const char *e = st;
        int par = 0;
        while (*e && (*e != ';' || par > 0)) {
            par += *e == '(' ? 1 : *e == ')' ? -1 : 0;
            e++;
        }
        if (bw_starts(st, (size_t)(e - st), prop)) {
            const char *v = st + pl;
            while (v < e && bw_space(*v))
                v++;
            if (v < e && *v == ':') {
                v++;
                while (v < e && bw_space(*v))
                    v++;
                bw_copy(out, cap, v, (int)(e - v));
                found = true;
            }
        }
        st = e;
    }
    return found;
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

static int size_attr(const char *t, int n, const char *name, bool *pct)
{
    char v[16], st[200];
    *pct = false;
    if (attr(t, n, "style", st, sizeof st) && css(st, name, v, sizeof v)) {
        int k = length_of(v, pct);
        if (k)
            return k;
    }
    return attr(t, n, name, v, sizeof v) ? length_of(v, pct) : 0;
}

static bool background_of(const char *t, int n, uint32_t *rgb)
{
    char st[300], v[80];
    if (attr(t, n, "style", st, sizeof st) &&
        ((css(st, "background-color", v, sizeof v) && bw_colour(v, rgb)) || (css(st, "background", v, sizeof v) && bw_colour(v, rgb))))
        return true;
    return attr(t, n, "bgcolor", v, sizeof v) && bw_colour(v, rgb);
}

static bool is_block(const char *n)
{
    static const char *const names[] = { "div", "p", "section", "article", "header", "footer", "nav", "main", "aside", "center",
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
static bool hidden(const char *name, const char *t, int n)
{
    char v[200], w[16];
    if (is_void(name) || bw_eq(name, "body") || bw_eq(name, "html"))
        return false;
    if (attr(t, n, "style", v, sizeof v) && css(v, "display", w, sizeof w) && bw_starts(w, strlen(w), "none"))
        return true;
    return has_attr(t, n, "hidden") || (bw_eq(name, "dialog") && !has_attr(t, n, "open"));
}

static void el_pop(struct lay *l)
{
    struct el *e = &l->els[--l->nels];
    l->bold = e->bold;
    l->small = e->small;
    l->big = e->big;
    l->center = e->center;
    l->ralign = e->right;
    l->has_rgb = e->has_rgb;
    l->link_rgb = e->link_rgb;
    l->rgb = e->rgb;
    l->bg = e->bg;
    if (e->fill >= 0 && e->fill < l->d->nruns) {
        l->y += 3;
        l->d->runs[e->fill].h = l->y - l->d->runs[e->fill].y;
    }
}

/* After an element's start tag: the colours, size and alignment it asks for. */
static void el_open(struct lay *l, const char *name, const char *t, int n)
{
    struct el *top = l->nels ? &l->els[l->nels - 1] : NULL;
    if (is_void(name) || bw_eq(name, "body") || bw_eq(name, "html"))
        return;
    char st[300] = "", v[80];
    bool any = n > 0 && attr(t, n, "style", st, sizeof st), font = bw_eq(name, "font"), blk = is_block(name);
    struct el e = { .fill = -1, .bold = l->bold, .small = l->small, .big = l->big, .center = l->center, .right = l->ralign,
                    .has_rgb = l->has_rgb, .link_rgb = l->link_rgb, .rgb = l->rgb, .bg = l->bg };
    bool did = false;
    uint32_t c;
    if (((any && css(st, "color", v, sizeof v)) || (font && attr(t, n, "color", v, sizeof v))) && bw_colour(v, &c)) {
        l->rgb = c;
        l->has_rgb = did = true;
        l->link_rgb = l->link >= 0;
    }
    if (font && attr(t, n, "size", v, sizeof v)) {
        int k = v[0] == '+' || v[0] == '-' ? 3 + (v[0] == '-' ? -1 : 1) * (bw_digit(v[1]) ? v[1] - '0' : 0) : bw_digit(v[0]) ? v[0] - '0' : 3;
        l->small = k < 3;
        l->big = k < 4 ? 0 : k < 6 ? 1 : 2;
        did = true;
    }
    if (any && css(st, "font-weight", v, sizeof v)) {
        l->bold = v[0] == 'b' || (v[0] >= '6' && v[0] <= '9');
        did = true;
    }
    if (blk && ((any && css(st, "text-align", v, sizeof v)) || attr(t, n, "align", v, sizeof v))) {
        l->center = bw_starts(v, strlen(v), "center") || bw_eq(v, "middle");
        l->ralign = bw_starts(v, strlen(v), "right");
        did = true;
    }
    if (blk && any && background_of(t, n, &c) && c != l->bg && l->nels < 32) {
        place_gap(l);
        l->bg = c;
        struct bw_run *r = new_run(l);
        if (r) {
            r->kind = BW_FILL;
            r->rgb = c;
            r->x = l->left - 4;
            r->y = l->y;
            r->w = l->right - l->left + 8;
            e.fill = l->d->nruns - 1;
            l->line_start = l->d->nruns;
            l->y += 3;
        }
        did = true;
    }
    if (did && l->nels < 32) {
        bw_copy(e.name, sizeof e.name, name, -1);
        l->els[l->nels++] = e;
    } else if (top && bw_eq(top->name, name)) {
        top->depth++;
    }
}

/* After its end tag: back to how things were. */
static void el_close(struct lay *l, const char *name)
{
    int k = l->nels - 1;
    while (k >= 0 && !bw_eq(l->els[k].name, name))
        k--;
    if (k < 0)
        return;
    if (l->els[k].depth) {
        l->els[k].depth--;
        return;
    }
    while (l->nels > k)
        el_pop(l);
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
    if (it == BW_IN_HIDDEN || it == BW_IN_SELECT)
        return;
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
        if (w > l->right - l->left - 10)
            w = l->right - l->left - 10;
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
    int w = size_attr(t, n, "width", &wp), h = size_attr(t, n, "height", &hp), nw = 0, nh = 0;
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
    int room = l->right - l->left;
    if (wp)
        w = l->measuring ? 0 : (int)((int64_t)room * w / 100);
    if (known && w && !h)
        h = (int)((int64_t)nh * w / nw);
    else if (known && h && !w)
        w = (int)((int64_t)nw * h / nh);
    else if (known && !w)
        w = nw, h = nh;
    if (idx >= 0 && w > 0 && h > 0) {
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
    l->grey++;
    add_text(l, m, k + 2);
    l->grey--;
}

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
        if (!l->nest && background_of(t, n, &d->bg)) {
            l->bg = d->bg;
        }
        if (attr(t, n, "text", v, sizeof v))
            bw_colour(v, &l->text);
        if (attr(t, n, "link", v, sizeof v))
            bw_colour(v, &l->linkc);
        char st[300];
        if (attr(t, n, "style", st, sizeof st) && css(st, "color", v, sizeof v))
            bw_colour(v, &l->text);
    } else if (IS("p") || IS("address")) {
        block(l, 8);
    } else if (IS("div") || IS("section") || IS("article") || IS("header") || IS("footer") || IS("nav") ||
               IS("main") || IS("aside") || IS("figure") || IS("figcaption") || IS("form") || IS("fieldset") ||
               IS("details") || IS("summary") || IS("caption") || IS("legend")) {
        block(l, 0);
        if (IS("form") && d->nforms < BW_MAX_FORMS) {
            char m[8];
            attr(t, n, "action", v, sizeof v);
            d->forms[d->nforms].action = pool_add(l, v, (int)strlen(v));
            d->forms[d->nforms].post = attr(t, n, "method", m, sizeof m) && bw_eq(m, "post");
            l->form = d->nforms++;
        }
        if (IS("figcaption") || IS("caption"))
            l->grey++;
    } else if (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]) {
        int lev = name[1] - '0';
        block(l, lev <= 2 ? 14 : 10);
        l->head = lev;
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
            r->x = l->left;
            r->w = l->measuring ? 1 : l->right - l->left;
            r->h = 2;
        }
        end_line(l);
        l->gap = 6;
    } else if (IS("b") || IS("strong") || IS("th") || IS("dt")) {
        l->bold++;
        if (IS("th") || IS("dt"))
            goto cell;
    } else if (IS("i") || IS("em") || IS("cite") || IS("var") || IS("dfn")) {
        l->italic++;
    } else if (IS("u") || IS("ins")) {
        l->uline++;
    } else if (IS("tt") || IS("code") || IS("kbd") || IS("samp")) {
        l->mono++;
    } else if (IS("pre") || IS("listing") || IS("xmp") || IS("plaintext")) {
        block(l, 8);
        l->mono++;
        l->pre++;
        l->pre_start = true;
    } else if (IS("small") || IS("sub") || IS("sup")) {
        l->small++;
    } else if (IS("big")) {
        l->big++;
    } else if (IS("center")) {
        block(l, 0);
        l->center++;
    } else if (IS("blockquote") || IS("dd")) {
        block(l, IS("dd") ? 0 : 8);
        l->left += INDENT;
        l->x = l->left;
    } else if (IS("ul") || IS("ol") || IS("menu") || IS("dir") || IS("dl")) {
        block(l, l->nlists ? 0 : 8);
        if (l->nlists < 8) {
            char st[8];
            l->lists[l->nlists++] = IS("ol") ? (attr(t, n, "start", st, sizeof st) && bw_digit(st[0]) ?
                                                    st[0] - '0' : 1) : IS("dl") ? -2 : -1;
        }
        if (!IS("dl")) {
            l->left += INDENT;
            l->x = l->left;
        }
    } else if (IS("li")) {
        block(l, 2);
        place_gap(l);
        int kind = l->nlists ? l->lists[l->nlists - 1] : -1;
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
            l->lists[l->nlists - 1]++;
            int w = d->measure(d->ctx, st, num, k);
            r = new_run(l);
            if (r) {
                r->kind = BW_TEXT;
                r->style = st;
                r->text = pool_add(l, num, k);
                r->len = (uint16_t)k;
                r->x = l->left - w - 6;
                r->w = w;
            }
        } else {
            r = new_run(l);
            if (r) {
                r->kind = BW_BULLET;
                r->style = st;
                r->x = l->left - 14;
                r->w = 6;
                r->h = (int16_t)l->nlists;   /* depth: disc, circle, square */
            }
        }
        if (r && r->x < 0)
            r->x = 0;
        l->x = l->left;
    } else if (IS("a")) {
        if (attr(t, n, "name", v, sizeof v))
            add_anchor(l, v);
        if (attr(t, n, "href", v, sizeof v) && d->nlinks < BW_MAX_LINKS) {
            d->links[d->nlinks] = pool_add(l, v, (int)strlen(v));
            l->link = d->nlinks++;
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
        block(l, 8);
    } else if (IS("div") || IS("section") || IS("article") || IS("header") || IS("footer") || IS("nav") ||
               IS("main") || IS("aside") || IS("figure") || IS("figcaption") || IS("form") || IS("fieldset") ||
               IS("details") || IS("summary") || IS("caption") || IS("legend")) {
        block(l, 0);
        if (IS("form"))
            l->form = -1;
        if (IS("figcaption") || IS("caption"))
            dec(&l->grey);
    } else if (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]) {
        block(l, 8);
        l->head = 0;
    } else if (IS("b") || IS("strong") || IS("th") || IS("dt")) {
        dec(&l->bold);
        if (IS("dt"))
            block(l, 0);
    } else if (IS("i") || IS("em") || IS("cite") || IS("var") || IS("dfn")) {
        dec(&l->italic);
    } else if (IS("u") || IS("ins")) {
        dec(&l->uline);
    } else if (IS("tt") || IS("code") || IS("kbd") || IS("samp")) {
        dec(&l->mono);
    } else if (IS("pre") || IS("listing") || IS("xmp")) {
        dec(&l->pre);
        dec(&l->mono);
        block(l, 8);
    } else if (IS("small") || IS("sub") || IS("sup")) {
        dec(&l->small);
    } else if (IS("big")) {
        dec(&l->big);
    } else if (IS("center")) {
        block(l, 0);
        dec(&l->center);
    } else if (IS("blockquote") || IS("dd")) {
        block(l, IS("dd") ? 0 : 8);
        l->left -= INDENT;
        if (l->left < MARGIN)
            l->left = MARGIN;
        l->x = l->left;
    } else if (IS("ul") || IS("ol") || IS("menu") || IS("dir") || IS("dl")) {
        if (l->nlists) {
            bool dl = l->lists[l->nlists - 1] == -2;
            l->nlists--;
            if (!dl) {
                l->left -= INDENT;
                if (l->left < MARGIN)
                    l->left = MARGIN;
            }
        }
        block(l, l->nlists ? 0 : 8);
    } else if (IS("li")) {
        block(l, 0);
    } else if (IS("a")) {
        l->link = -1;
        l->link_rgb = false;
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
    int asc, ds, room = l->right - l->left - 10;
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
    int row, col, cols, rows, form;
    int min, max, fixed, pct;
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
    c->left = c->x = left;
    c->right = right > left + 10 ? right : left + 10;
    c->y = y;
    c->line_start = l->d->nruns;
    c->space = c->started = c->pre_start = false;
    c->gap = c->uline = c->mono = c->pre = c->head = c->nlists = c->nels = c->button = c->cells = 0;
    c->wrapped = q->col ? BW_CELL : BW_APART;
    c->link = -1;
    c->link_rgb = false;
    c->bold = q->th;
    c->center = q->center;
    c->ralign = q->right;
    if (q->has_bg)
        c->bg = q->bg;
    c->form = q->form >= 0 ? q->form : l->form;
    c->nest = l->nest + 1;
    c->min = c->max = 0;
    read_html(c, h, q->a, q->b);
    if (c->button)
        end_button(c);
    if (!line_empty(c))
        end_line(c);
    while (c->nels)
        el_pop(c);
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

static void aligns(const char *t, int n, struct cell *q)
{
    char v[60], st[200];
    bool any = attr(t, n, "style", st, sizeof st);
    if ((any && css(st, "text-align", v, sizeof v)) || attr(t, n, "align", v, sizeof v)) {
        q->center = bw_starts(v, strlen(v), "center") || bw_eq(v, "middle");
        q->right = bw_starts(v, strlen(v), "right");
    }
    if ((any && css(st, "vertical-align", v, sizeof v)) || attr(t, n, "valign", v, sizeof v))
        q->valign = bw_starts(v, strlen(v), "top") || bw_starts(v, strlen(v), "baseline") ? 1 : bw_starts(v, strlen(v), "bottom") ? 2 : 0;
    uint32_t c;
    if (background_of(t, n, &c)) {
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
    struct cell of_table = { .form = -1, .fill = -1, .frame = -1 }, of_row;
    int form = l->form;
    aligns(t, tn, &of_table);                   /* (align= places the table itself) */
    bool t_center = of_table.center || (l->center && !of_table.right), t_right = of_table.right || l->ralign;
    of_table.center = of_table.right = false;
    of_table.valign = 0;
    of_row = of_table;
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
        } else if (tr) {
            if (open >= 0)
                cells[open].b = at;
            open = -1;
            fresh = true;
            of_row = of_table;
            aligns(m.t, m.n, &of_row);
            if (hidden("tr", m.t, m.n))
                find_end(h, n, i, "tr", &i);
        } else if (cell) {
            if (open >= 0)
                cells[open].b = at;
            open = -1;
            if (hidden("td", m.t, m.n)) {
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
                return false;
            }
            struct cell *q = &cells[open = ncells++];
            *q = of_row;
            q->th = bw_eq(m.name, "th");
            if (q->th)
                q->center = true;
            aligns(m.t, m.n, q);
            q->nowrap = has_attr(m.t, m.n, "nowrap");
            q->a = i;
            q->b = n;
            q->row = row;
            q->col = col;
            q->cols = number_attr(m.t, m.n, "colspan", 1, BW_MAX_COLS - col);
            q->rows = number_attr(m.t, m.n, "rowspan", 1, 9999);
            q->cols = q->cols < 1 ? 1 : q->cols;
            q->rows = q->rows < 1 ? 9999 : q->rows;             /* 0: to the end */
            bool pct;
            int w = size_attr(m.t, m.n, "width", &pct);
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
    int count = ncells - base;
    struct cell *q0 = &cells[base];
    if (caption_end > caption && !l->measuring) {
        l->grey++;
        l->center++;
        read_html(l, h, caption, caption_end);
        block(l, 2);
        l->center--;
        l->grey--;
    }
    if (!count) {
        l->form = form;
        return true;
    }

    /* how wide each column wants to be */
    bool wp;
    int want = size_attr(t, tn, "width", &wp), pad = number_attr(t, tn, "cellpadding", 3, 30);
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
        q->min += 2 * pad;
        q->max += 2 * pad;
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
    int spaces = gap * (cols + 1), room = l->right - l->left - spaces;
    for (int c = 0; c < cols; c++) {
        cmax[c] = cmax[c] > cmin[c] ? cmax[c] : cmin[c];
        least += cmin[c];
        most += cmax[c];
    }
    if (l->measuring) {
        int lo = l->left + spaces + (int)(least > 20000 ? 20000 : least), hi = l->left + spaces + (int)(most > 20000 ? 20000 : most);
        if (want && !wp && l->left + want > lo)
            lo = hi = l->left + want;
        l->min = lo > l->min ? lo : l->min;
        l->max = hi > l->max ? hi : l->max;
        ncells = base;
        return true;
    }
    room = room < cols * 8 ? cols * 8 : room;
    int inner = want ? (wp ? (int)((int64_t)(l->right - l->left) * want / 100) : want) - spaces : (int)(most < room ? most : room);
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
    int x = l->left + gap, over = l->right - l->left - used - spaces;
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
                if (j ? !border : !q->has_bg)
                    continue;
                struct bw_run *r = new_run(l);
                if (!r)
                    break;
                r->kind = j ? BW_FRAME : BW_FILL;
                r->rgb = j ? 0xa0a0a0 : q->bg;
                r->x = cx[q->col];
                r->y = y;
                r->w = w;
                *(j ? &q->frame : &q->fill) = d->nruns - 1;
            }
            struct lay c;
            q->run = d->nruns;
            q->anchor = d->nanchors;
            read_cell(l, &c, q, h, cx[q->col] + pad, cx[q->col] + w - pad, y + pad);
            q->run_end = d->nruns;
            q->anchor_end = d->nanchors;
            q->h = c.y + pad - y;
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
    l->x = l->left;
    l->space = false;
    l->started = true;
    return true;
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
            close_tag(l, m.name);
            el_close(l, m.name);
            continue;
        }
        if (look && m.n && hidden(m.name, m.t, m.n)) {
            size_t next, e = find_end(h, n, i, m.name, &next);
            if (e < n) {
                i = next;
                continue;
            }
            look = false;
        }
        if (l->nels && bw_eq(l->els[l->nels - 1].name, "p") && (is_block(m.name) || bw_eq(m.name, "table") || bw_eq(m.name, "ul"))) {
            block(l, 8);                        /* a paragraph ends where a block begins */
            el_pop(l);
        }
        if (bw_eq(m.name, "select") && !l->skip) {
            size_t next, e = find_end(h, n, i, "select", &next);
            add_select(l, m.t, m.n, h, i, e);
            i = next;
            continue;
        }
        if (bw_eq(m.name, "table") && l->nest < BW_MAX_NEST && !l->skip) {
            size_t next, e = find_end(h, n, i, "table", &next);
            block(l, 6);
            place_gap(l);
            if (table(l, m.t, m.n, h, i, e)) {
                block(l, 6);
                i = next;
                continue;
            }
        }
        open_tag(l, m.name, m.t, m.n);
        el_open(l, m.name, m.t, m.n);
        if (is_raw(m.name)) {                   /* their contents, up to the end tag */
            size_t k = raw_end(h, n, i, m.name);
            if (bw_eq(m.name, "textarea")) {
                if (d->ninputs && !d->inputs[d->ninputs - 1].value[0]) {
                    char *v = d->inputs[d->ninputs - 1].value;
                    v[decode(h + i, k - i, l->cs, true, v, BW_VALUE_MAX - 1)] = 0;
                    for (; *v; v++)
                        if (bw_space(*v))
                            *v = ' ';
                }
            } else if (bw_eq(m.name, "title") || bw_eq(m.name, "xmp") || bw_eq(m.name, "plaintext")) {
                text_chunk(l, h + i, k - i);
            }
            i = k;
        }
    }
}

void bw_layout(struct bw_doc *d, const char *h, size_t n, enum bw_charset cs, bool plain, int width)
{
    d->pool_n = 1;              /* offset 0 is "" */
    if (d->pool_cap)
        d->pool[0] = 0;
    d->nruns = d->nlinks = d->ninputs = d->nforms = d->nanchors = d->nimages = 0;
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
    l->left = l->x = MARGIN;
    l->right = width - MARGIN;
    if (l->right < l->left + 80)
        l->right = l->left + 80;
    l->y = 8;
    l->link = -1;
    l->form = -1;
    l->bg = 0xffffff;
    l->linkc = 0x0000cc;
    if (plain) {
        l->pre = l->mono = 1;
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
        read_html(l, h, 0, n);
    }
    if (l->button)
        end_button(l);
    if (!line_empty(l))
        end_line(l);
    while (l->nels)
        el_pop(l);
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
