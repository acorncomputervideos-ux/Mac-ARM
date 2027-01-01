/*
 * Ninefold Navigator - the portable core (original code; see core.h).
 */
#include "core.h"

const uint8_t bw_sizes[8] = { 9, 10, 12, 14, 18, 24, 30, 36 };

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
    /* Latin Extended-A without its accents */
    static const char plain[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
    _Static_assert(sizeof plain == 129, "one for each");
    if (cp >= 0x100 && cp < 0x180)
        return (uint8_t)plain[cp - 0x100];
    switch (cp) {                       /* near enough */
    case 0x2023: case 0x25aa: case 0x25a0: case 0x25cf: case 0x2219: case 0x26ab: case 0x2b24: return 0xa5;
    case 0x25b6: case 0x25b8: case 0x25ba: case 0x276f: case 0x203c: case 0x279c: case 0x2794: case 0x27a4: case 0x21d2: return '>';
    case 0x25c0: case 0x25c2: case 0x276e: return '<';
    case 0x2713: case 0x2714: return 0xc3;
    case 0x2605: case 0x2606: case 0x22c6: case 0x2217: return '*';
    case 0x2215: return 0xda;
    case 0x223c: return '~';
    case 0x2223: case 0x2502: return '|';
    case 0x2015: return 0xd1;
    case 0x2028: case 0x2029: return ' ';
    case 0x2010: case 0x2011: case 0x2012: case 0x2212: return '-';
    case 0x2032: return '\'';
    case 0x2033: return '"';
    case 0x00ad: case 0x200b: case 0x200c: case 0x200d: case 0xfeff: return 0;   /* invisible */
    case 0x2002: case 0x2003: case 0x2004: case 0x2005: case 0x2006: case 0x2007: case 0x2008: case 0x2009: case 0x200a: case 0x3000: case 0x202f: return ' ';
    case 0x00d7: return 'x';
    case 0x2192: return '>';
    case 0x2190: return '<';
    case 0x00b2: return '2';
    case 0x00b3: return '3';
    case 0x00b9: return '1';
    case 0x00bc: case 0x00bd: case 0x00be: return '/';
    }
    /* signs, icon fonts' own characters, little pictures: better nothing
     * than a row of question marks */
    if ((cp >= 0x200e && cp < 0x2070) || (cp >= 0x2190 && cp < 0x2c00) || (cp >= 0xe000 && cp < 0xf900) || (cp >= 0xfe00 && cp < 0xfe10) || cp >= 0x1f000)
        return 0;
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
            h->too_far = vl >= (int)sizeof h->location;
            bw_copy(h->location, sizeof h->location, val, h->too_far ? 0 : vl);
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
    int d = 0, tenths = 0, hundredths = 0;
    while (*p && *p != ')' && !bw_digit(*p) && *p != '.')
        p++;
    if (!bw_digit(*p) && *p != '.')
        return false;
    while (bw_digit(*p))
        d = d > 999 ? d : d * 10 + (*p - '0'), p++;
    if (*p == '.' && bw_digit(p[1]))
        for (tenths = p[1] - '0', hundredths = bw_digit(p[2]) ? p[2] - '0' : 0, p++; bw_digit(*p); p++)
            ;
    *v = *p == '%' ? (d * 10 + tenths) * of / 1000 : of == 100 ? d * 100 + tenths * 10 + hundredths : d; /* (100: how solid it is) */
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

/* solid: how much so, of 255. */
static bool colour_read(const char *s, uint32_t *rgb, int *solid)
{
    *solid = 255;
    while (bw_space(*s))
        s++;
    int n = 0;
    uint32_t v = 0;
    const char *h = *s == '#' ? s + 1 : s;
    while (n < 9 && hexval(h[n]) >= 0)
        v = v << 4 | (uint32_t)hexval(h[n++]);
    if ((n == 3 || n == 6 || ((n == 4 || n == 8) && *s == '#')) && !bw_alpha(h[n]) && !bw_digit(h[n]) && (*s == '#' || n == 6)) {
        if (n == 4 || n == 8) {                 /* the last says how solid it is: hardly there is not there */
            *solid = n == 4 ? (int)(v & 15) * 17 : (int)(v & 255);
            v >>= n == 4 ? 4 : 8;
            n = n == 4 ? 3 : 6;
        }
        *rgb = n == 6 ? v : (v >> 8) * 0x110000 | (v >> 4 & 15) * 0x1100 | (v & 15) * 0x11;
        return true;
    }
    bool hsl = bw_starts(s, strlen(s), "hsl");
    if (hsl || bw_starts(s, strlen(s), "rgb")) {
        int c[3], a;
        for (n = 0; n < 3; n++)
            if (!colour_part(&s, hsl ? 1000 : 255, &c[n]))
                return false;
        if (colour_part(&s, 100, &a))
            *solid = a > 100 ? 255 : (a * 255 + 50) / 100;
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
            *solid = colours[i].rgb == 0xffffffff ? 0 : 255;
            return true;
        }
    return false;
}

bool bw_colour(const char *s, uint32_t *rgb)
{
    int solid;
    return colour_read(s, rgb, &solid) && solid >= 128;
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

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#include "style.c"

/* ---- layout ---- */
#define MARGIN 10
#define INDENT 30
#define LEADING 2

enum { SIZE_9, SIZE_10, SIZE_12, SIZE_14, SIZE_18, SIZE_24, SIZE_30, SIZE_36 };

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
    int lead;                   /* a line's height in hundredths of the text's size, 0: as it comes */
    int trail;                  /* measuring: the space inside right edges */
    uint8_t layer, solid;       /* when it is drawn; how solid it is, per cent */
    bool unsure;                /* what is behind the text is a picture: its colour is the page's business */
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
    bool item, holds;           /* it is a column's or float's own element; floats in it stay inside it */
    int32_t y0;                 /* where it began */
    int floats;                 /* and the floats there had been */
    int kids;                   /* elements in it so far */
    struct who prev;            /* the last of them (tag 0: none) */
    int pill, line, pill_x, tail;       /* words with a background: their first run and its line, -1: none; space after it */
    uint32_t pill_rgb, at;      /* ... where it is in the HTML */
    int32_t pill_edge;
    int pill_up, pill_box;
    int left, right;            /* the runs of lines down its sides, -1: none */
    int under_h;
    int first;                  /* its first run */
    bool placed;                /* things placed freely in it go by its edges: */
    int px0, px1;
    int32_t top;                /* ... where its box begins, */
    int least, pads;            /* how tall it is at least, with its padding (pads); 0: as it comes */
    int dx, dy;                 /* drawn so far from its place */
    const struct bw_box *box;
};
#define MAX_DEPTH 200
static struct el els[MAX_DEPTH];
static struct who no_prev;
static const struct who *css_above(int k) { return &els[k].who; }
static const struct who *css_before(int k) { return k > 0 && els[k - 1].prev.tag ? &els[k - 1].prev : NULL; }

/* Something at the side, with the text going round it. */
struct flo { int32_t top, bottom; int edge, id; bool right; };
#define MAX_FLOATS 24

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
    uint32_t here;              /* where in the HTML the tag or text being read is */
    int edge_gap;               /* what they say of the space at its edge, -1: nothing */
    bool side;                  /* it goes on in the line */
    int nest;                   /* tables this is in */
    bool measuring;             /* only finding out how wide it wants to be: */
    int min, max;               /* ... at least, and with room for everything */
    int wrapped;                /* enum bw_join: why this line began */
    struct flo fl[MAX_FLOATS];
    int nfl, floats;            /* those that still count; all there have been */
    int fl_wide;                /* measuring: side by side they take so much */
    bool item;                  /* the next element is what this reader was made for */
    int own_fill, own_frame;    /* ... and its background's and edge's runs */
    const struct who *item_prev;
    int item_nth;
    int page_w, page_fill;      /* the page's width; its own background's run, -1: none */
    int32_t low;                /* the lowest end of something placed freely */
    int btn_box, btn_px, btn_py, btn_w; /* the <button>'s look */
    uint32_t btn_rgb;
    size_t icon, icon_end;      /* the <svg> on it */
    bool free;                  /* what this reader was made for is placed freely */
    const char *html;
    int button;                 /* in <button>: its label is being collected */
    char hint[64];              /* ... and what it says of itself when it has none */
    char label[64];
    int label_n;
};
static const struct sty no_style;

static uint8_t cur_style(const struct lay *l)
{
    int fam = l->k.mono ? BW_MONO : l->k.fam ? l->k.fam - 1 : l->k.head ? BW_HEAD : BW_SERIF, px = l->k.px;
    int size = px <= 10 ? SIZE_9 : px <= 12 ? SIZE_10 : px <= 14 ? SIZE_12 : px <= 17 ? SIZE_14 : px <= 22 ? SIZE_18 : px <= 28 ? SIZE_24 : px <= 35 ? SIZE_30 : SIZE_36;
    size += l->k.big - l->k.small - (l->k.mono && !l->k.head) + l->d->zoom;
    if (size < SIZE_9)
        size = SIZE_9;
    if (size > SIZE_36)
        size = SIZE_36;
    int face = (l->k.bold || (l->k.head && !l->k.thin) ? BW_BOLD : 0) | (l->k.italic ? BW_ITALIC : 0) |
               (l->k.uline || (l->link >= 0 && !l->k.plain) ? BW_ULINE : 0);
    return BW_STYLE(fam, size, face);
}

static int cur_colour(const struct lay *l)
{
    return l->link >= 0 ? BW_LINK : l->k.grey ? BW_GREY : BW_BLACK;
}

static int light(uint32_t c) { return (int)((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10; }

static uint32_t blend(uint32_t a, uint32_t b, int part, int of)         /* so much of b on a */
{
    uint32_t c = 0;
    for (int i = 0; i < 24; i += 8)
        c |= (uint32_t)(((int)(a >> i & 255) * (of - part) + (int)(b >> i & 255) * part + of / 2) / of) << i;
    return c;
}

/* The colour for text: what the page asks for, as long as it can be read
 * on what is behind it (which this browser may not have drawn). */
static uint32_t cur_rgb(const struct lay *l)
{
    bool link = l->link >= 0;
    uint32_t c = link ? (l->k.link_rgb ? l->k.rgb : l->seen ? 0x6a2a8c : l->linkc) : l->k.has_rgb ? l->k.rgb : l->k.grey ? 0x707070 : l->text;
    int d = light(c) - light(l->k.bg);
    if (l->k.solid < 100)
        c = blend(l->k.bg, c, l->k.solid < 30 ? 30 : l->k.solid, 100);
    else if (d > -60 && d < 60 && !(l->k.unsure && l->k.has_rgb))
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
    r->box = -1;
    r->layer = l->k.layer;
    d->layers |= (uint8_t)(1u << l->k.layer);
    r->rgb = cur_rgb(l);
    r->at = l->here;
    r->join = (uint8_t)(l->line_start == d->nruns - 1 ? l->wrapped : BW_APART);
    return r;
}

static bool is_text(const struct bw_run *r) { return r->kind == BW_TEXT || r->kind == BW_BULLET; }

/* The edges for a line at y: floats narrow it. */
static int left_at(const struct lay *l, int32_t y)
{
    int x = l->k.left;
    for (int i = 0; i < l->nfl; i++)
        if (!l->fl[i].right && l->fl[i].top <= y && l->fl[i].bottom > y && l->fl[i].edge > x)
            x = l->fl[i].edge;
    return x;
}

static int right_at(const struct lay *l, int32_t y)
{
    int x = l->k.right;
    for (int i = 0; i < l->nfl; i++)
        if (l->fl[i].right && l->fl[i].top <= y && l->fl[i].bottom > y && l->fl[i].edge < x)
            x = l->fl[i].edge;
    return x;
}

#define LEFT(l) ((l)->nfl ? left_at(l, (l)->y) : (l)->k.left)
#define RIGHT(l) ((l)->nfl ? right_at(l, (l)->y) : (l)->k.right)

/* The nearest place below y where a float ends; y: there is none. */
static int32_t next_bottom(const struct lay *l, int32_t y)
{
    int32_t b = y;
    for (int i = 0; i < l->nfl; i++)
        if (l->fl[i].bottom > y && (b == y || l->fl[i].bottom < b))
            b = l->fl[i].bottom;
    return b;
}

/* The bottom of the floats on these sides (1: left, 2: right) that came
 * after the first `since` ones. */
static int32_t floats_end(const struct lay *l, int sides, int since)
{
    int32_t b = l->y;
    for (int i = 0; i < l->nfl; i++)
        if (l->fl[i].id >= since && (sides & (l->fl[i].right ? 2 : 1)) && l->fl[i].bottom > b)
            b = l->fl[i].bottom;
    return b;
}

/* An empty line begins: past floats that leave too little room beside them. */
static void line_home(struct lay *l)
{
    for (int32_t b; l->nfl && RIGHT(l) - LEFT(l) < 70 && RIGHT(l) - LEFT(l) < l->k.right - l->k.left && (b = next_bottom(l, l->y)) > l->y;)
        l->y = b;
    l->x = LEFT(l);
}

/* How far a box hangs below the baseline (backgrounds of words say). */
static int hang(const struct bw_run *r) { return r->kind == BW_FILL || r->kind == BW_FRAME ? r->len : 3; }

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
            rd = hang(r);               /* boxes sit on the baseline, a little below */
            ra = r->h - rd;
        }
        if (ra > asc)
            asc = ra;
        if (rd > desc)
            desc = rd;
        if (r->x + r->w > maxx)
            maxx = r->x + r->w;
    }
    if (l->measuring && maxx + l->k.trail > l->max)
        l->max = (int)maxx + l->k.trail;
    int shift = !any || l->measuring ? 0 : l->k.ralign ? RIGHT(l) - (int)maxx : l->k.center ? (RIGHT(l) - (int)maxx) / 2 : 0;
    if (shift < 0)
        shift = 0;
    int lead = LEADING, text = 0;
    if (l->k.lead) {                            /* the sheets say how far apart lines are */
        for (int i = l->line_start; i < d->nruns; i++)
            if (is_text(&d->runs[i]) && bw_sizes[BW_SIZE_IX(d->runs[i].style)] > text)
                text = bw_sizes[BW_SIZE_IX(d->runs[i].style)];
        text = (text ? text : bw_sizes[BW_SIZE_IX(cur_style(l))]) * l->k.lead / 100 - asc - desc;
        if (text > lead) {
            asc += (text - lead) / 2;
            lead = text - (text - lead) / 2;
        }
    }
    for (int i = l->line_start; i < d->nruns; i++) {
        struct bw_run *r = &d->runs[i];
        r->x += shift;
        if (is_text(r))
            r->y = l->y + asc;
        else if (r->kind == BW_RULE)
            r->y = l->y + (asc + desc) / 2;
        else
            r->y = l->y + asc - (r->h - hang(r));
        if (r->x + r->w > d->width && !l->measuring)
            d->width = r->x + r->w;
    }
    l->y += asc + desc + lead;
    l->line_start = d->nruns;
    line_home(l);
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
        if (l->nfl)
            line_home(l);
    }
    l->started = true;
}

/* Only its bullet or number so far? */
static bool only_bullet(const struct lay *l)
{
    const struct bw_run *r = &l->d->runs[l->line_start];
    return l->line_start == l->d->nruns - 1 && l->x == LEFT(l) && (r->kind == BW_BULLET || r->kind == BW_TEXT) && r->x + r->w <= LEFT(l);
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
    line_home(l);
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
    if (!line_empty(l) && !l->space && !l->k.pre && !l->loose && l->x + ww > RIGHT(l))
        take_along(l);
    if (!line_empty(l) && l->x + sw + ww > RIGHT(l) && !l->k.pre) {
        end_line(l);
        l->wrapped = BW_WRAPPED;
        sw = 0;
    }
    if (l->measuring && l->k.left + ww + l->k.trail > l->min)
        l->min = l->k.left + ww + l->k.trail;
    /* a word too long for a line: cut it */
    while (line_empty(l) && !l->k.pre && ww > RIGHT(l) - LEFT(l) && n > 1) {
        int fit = n - 1;
        while (fit > 1 && d->measure(d->ctx, st, w, fit) > RIGHT(l) - LEFT(l))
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
    while (l->wrap && l->x + d->measure(d->ctx, st, s, n) > RIGHT(l) && !d->truncated) {
        int fit = 0, over = n;                  /* so much fits; so much doesn't */
        while (over - fit > 1) {
            int k = (fit + over) / 2;
            if (l->x + d->measure(d->ctx, st, s, k) > RIGHT(l))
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
    if (!line_empty(l) && l->x + sw + w > RIGHT(l)) {
        end_line(l);
        l->wrapped = BW_WRAPPED;
        sw = 0;
    }
    int least = kind == BW_IMAGE && w > 64 ? 64 : w;  /* a big picture can shrink */
    if (l->measuring && l->k.left + least + l->k.trail > l->min)
        l->min = l->k.left + least + l->k.trail;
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
        if (LEN_UNIT(len) == U_CALC)
            return l->measuring ? 0 : MAX(css_px(len, l->k.px, l->k.right - l->k.left), 0);
        return LEN_UNIT(len) == U_AUTO ? 0 : css_px(len, l->k.px, 0);
    }
    return attr(t, n, name, v, sizeof v) ? length_of(v, pct) : 0;
}

/* A colour of the sheets as it is here, on what is behind it. false: none. */
static bool tint(const struct lay *l, int32_t v, uint32_t *rgb)
{
    if (v == NO_COLOUR)
        return false;
    *rgb = v == INK_COLOUR ? cur_rgb(l) : blend(l->k.bg, (uint32_t)v & 0xffffff, 127 - (int)CLEAR_OF(v), 127);
    return true;
}
static int solid_of(int32_t v) { return v == NO_COLOUR ? 0 : v == INK_COLOUR ? 255 : (127 - (int)CLEAR_OF(v)) * 255 / 127; }

static bool background_of(const struct lay *l, const struct sty *st, const char *t, int n, uint32_t *rgb)
{
    char v[80];
    if (HAS(st, C_BACK))
        return tint(l, st->v[C_BACK], rgb);
    return attr(t, n, "bgcolor", v, sizeof v) && bw_colour(v, rgb);
}

/* An edge (0: top, 1: right, 2: bottom, 3: left): how thick it is and its colour. */
static int edge_of(const struct lay *l, const struct sty *s, int side, uint32_t *rgb)
{
    if (!HAS(s, C_LINE_S + side) || !s->v[C_LINE_S + side] || !tint(l, HAS(s, C_LINE_C + side) ? s->v[C_LINE_C + side] : INK_COLOUR, rgb))
        return 0;
    int32_t len = HAS(s, C_LINE_W + side) ? s->v[C_LINE_W + side] : LEN(300, U_PX);
    int w = css_px(len, l->k.px, 0);
    return w > 40 ? 40 : w < 1 && LEN_VALUE(len) > 0 ? 1 : w < 0 ? 0 : w;
}

/* The same line all round? */
static bool edges_of(const struct lay *l, const struct sty *s, int w[4], uint32_t c[4])
{
    bool same = true;
    for (int i = 0; i < 4; i++) {
        c[i] = 0;
        w[i] = edge_of(l, s, i, &c[i]);
        same = same && w[i] == w[0] && (c[i] == c[0] || !w[0]);
    }
    return same && w[0];
}

/* ---- boxes with more to them than a colour ---- */
/* The next part of a list with commas: its length. */
static int part_of(const char *s, int n, int *i, int *from)
{
    while (*i < n && bw_space(s[*i]))
        (*i)++;
    *from = *i;
    for (int deep = 0; *i < n && (s[*i] != ',' || deep > 0); (*i)++)
        deep += s[*i] == '(' ? 1 : s[*i] == ')' ? -1 : 0;
    int k = (*i)++ - *from;
    while (k > 0 && bw_space(s[*from + k - 1]))
        k--;
    return k;
}

static void read_gradient(const struct lay *l, const char *s, struct bw_box *b)
{
    int at[BW_STOPS], n = (int)strlen(s), i = 0, a, k;
    b->over = s[0] == '^';
    b->radial = css_has(s, n, "radial-gradient(");
    b->angle = 180;
    b->nstops = 0;
    bool old = bw_starts(s + b->over, (size_t)(n - b->over), "-");
    while (i < n && s[i] != '(')
        i++;
    i++;
    for (int first = 1; i < n && b->nstops < BW_STOPS; first = 0) {
        k = part_of(s, n, &i, &a);
        if (k <= 0)
            break;
        int j = 0, v, w = css_word(s + a, k, &j);
        int32_t c;
        if (!css_colour(s + a, w, &c)) {
            if (!first)
                continue;
            int used = css_number(s + a, k, &v);
            if (used && !b->radial) {
                v = css_has(s + a, k, "turn") ? v * 36 / 10 : css_has(s + a, k, "rad") ? v * 573 / 1000 : v / 100;
                b->angle = (int16_t)(old ? 90 - v : v);
            } else if (!b->radial) {
                int x = css_has(s + a, k, "right") - css_has(s + a, k, "left"), y = css_has(s + a, k, "bottom") - css_has(s + a, k, "top");
                x = old ? -x : x, y = old ? -y : y;
                b->angle = (int16_t)(!x ? (y < 0 ? 0 : 180) : x > 0 ? 90 + 45 * y : 270 - 45 * y);
            }
            continue;
        }
        bool any = false;
        for (int m; b->nstops < BW_STOPS && ((m = css_word(s + a, k, &j)) > 0 || !any); any = true) {
            int32_t len;
            bool pct = m > 0 && css_length(s + a + j - m, m, &len) && LEN_UNIT(len) == U_PCT;
            at[b->nstops] = pct ? LEN_VALUE(len) / 100 : m > 0 && LEN_UNIT(len) == U_PX && !LEN_VALUE(len) ? 0 : -1;
            b->stop[b->nstops].solid = (uint8_t)solid_of(c);
            b->stop[b->nstops].rgb = c == INK_COLOUR ? cur_rgb(l) : c == NO_COLOUR ? 0 : (uint32_t)c & 0xffffff;
            b->nstops++;
            if (m <= 0)
                break;
        }
    }
    if (!b->nstops)
        return;
    k = b->nstops;
    for (int j = 0; j < k; j++)                 /* what shows through has its neighbour's colour */
        if (!b->stop[j].solid)
            b->stop[j].rgb = j ? b->stop[j - 1].rgb : k > 1 ? b->stop[1].rgb : 0;
    at[0] = at[0] < 0 ? 0 : at[0];
    at[k - 1] = at[k - 1] < 0 ? 100 : at[k - 1];
    for (int j = 1; j < k; j++) {
        int e = j;
        while (at[e] < 0)
            e++;
        for (int m = j; m < e; m++)
            at[m] = at[j - 1] + (at[e] - at[j - 1]) * (m - j + 1) / (e - j + 1);
    }
    for (int j = 0; j < k; j++) {
        at[j] = at[j] > 100 ? 100 : at[j] < 0 ? 0 : at[j];
        at[j] = j && at[j] < at[j - 1] ? at[j - 1] : at[j];
        b->stop[j].at = (uint8_t)at[j];
    }
}

static uint32_t gradient_mean(const struct bw_box *b, uint32_t behind)
{
    int sum[3] = { 0 };
    for (int i = 0; i < b->nstops; i++) {
        uint32_t c = blend(behind, b->stop[i].rgb, b->stop[i].solid, 255);
        for (int k = 0; k < 3; k++)
            sum[k] += (int)(c >> (8 * k) & 255);
    }
    int n = b->nstops ? b->nstops : 1;
    return (uint32_t)(sum[2] / n) << 16 | (uint32_t)(sum[1] / n) << 8 | (uint32_t)(sum[0] / n);
}

static void shadow_of(const struct lay *l, const char *s, struct bw_box *b)
{
    int i = 0, a, n = (int)strlen(s), best = 0;
    while (i < n) {                             /* the one that shows most, of several */
        int k = part_of(s, n, &i, &a), px[4] = { 0 }, np = 0, solid = 255;
        uint32_t c = 0;
        bool in = false;
        for (int j = 0, w; (w = css_word(s + a, k, &j)) > 0;) {
            const char *t = s + a + j - w;
            int32_t len;
            if (css_is(t, w, "inset"))
                in = true;
            else if (np < 4 && css_length(t, w, &len))
                px[np++] = css_px(len, l->k.px, 0);
            else if (css_colour(t, w, &len))
                solid = solid_of(len), c = len == INK_COLOUR ? cur_rgb(l) : len == NO_COLOUR ? 0 : (uint32_t)len & 0xffffff;
        }
        int size = px[2] + (px[3] > 0 ? 2 * px[3] : 0) + (px[0] < 0 ? -px[0] : px[0]) + (px[1] < 0 ? -px[1] : px[1]);
        if (in || np < 2 || !solid || solid * (size > 8 ? 8 : size) <= best)
            continue;
        best = solid * (size > 8 ? 8 : size);
        b->sx = (int16_t)MAX(MIN(px[0], 60), -60);
        b->sy = (int16_t)MAX(MIN(px[1], 60), -60);
        b->blur = (uint8_t)MAX(MIN(px[2], 60), 0);
        b->spread = (int16_t)MAX(MIN(px[3], 40), -40);
        b->shade = c;
        b->shade_solid = (uint8_t)solid;
    }
}

/* "center top", "20px 50%": where the picture goes, one way. */
static void placing(const struct lay *l, const char *s, struct bw_box *b)
{
    int n = (int)strlen(s), a, i = 0, set = 0;
    n = part_of(s, n, &i, &a);
    s += a;
    b->px = b->py = 0;
    b->px_pct = b->py_pct = true;
    i = 0;
    for (int w; (w = css_word(s, n, &i)) > 0;) {
        const char *t = s + i - w;
        int32_t len;
        if (css_is(t, w, "left") || css_is(t, w, "right")) {
            b->px = css_is(t, w, "left") ? 0 : 10000, b->px_pct = true, set |= 1;
        } else if (css_is(t, w, "top") || css_is(t, w, "bottom")) {
            b->py = css_is(t, w, "top") ? 0 : 10000, b->py_pct = true, set |= 2;
        } else if (css_is(t, w, "center") || css_length(t, w, &len)) {
            bool pct = css_is(t, w, "center") || LEN_UNIT(len) == U_PCT;
            int v = css_is(t, w, "center") ? 5000 : pct ? LEN_VALUE(len) : css_px(len, l->k.px, 0);
            v = MAX(MIN(v, 30000), -30000);
            pct = pct || !v;
            if (!(set & 1))
                b->px = (int16_t)v, b->px_pct = pct, set |= 1;
            else
                b->py = (int16_t)v, b->py_pct = pct, set |= 2;
        }
    }
    if (set == 1)
        b->py = 5000, b->py_pct = true;
    else if (set == 2)
        b->px = 5000, b->px_pct = true;
}

static void sizing(const struct lay *l, const char *s, struct bw_box *b)
{
    int n = (int)strlen(s), a, i = 0, k = 0;
    n = part_of(s, n, &i, &a);
    s += a;
    b->fit = css_is(s, n, "cover") ? BW_FIT_COVER : css_is(s, n, "contain") ? BW_FIT_INSIDE : BW_FIT_OWN;
    i = 0;
    for (int w; b->fit >= BW_FIT_OWN && k < 2 && (w = css_word(s, n, &i)) > 0; k++) {
        int32_t len;
        if (!css_length(s + i - w, w, &len))
            return;
        bool pct = LEN_UNIT(len) == U_PCT;
        int v = LEN_UNIT(len) == U_AUTO ? 0 : pct ? LEN_VALUE(len) / 100 : css_px(len, l->k.px, 0);
        v = MAX(MIN(v, 30000), 0);
        if (k)
            b->ph = (int16_t)v, b->h_pct = pct;
        else
            b->pw = (int16_t)v, b->w_pct = pct;
        if (v)
            b->fit = BW_FIT_SIZE;
    }
}

static bool rounding(const struct lay *l, const struct sty *s, int w, struct bw_box *b)
{
    bool any = false;
    for (int i = 0; i < 4; i++) {
        int v = HAS(s, C_ROUND + i) ? css_px(s->v[C_ROUND + i], l->k.px, w > 0 ? w : 200) : 0;
        b->round[i] = (int16_t)MAX(MIN(v, 999), 0);
        any = any || b->round[i];
    }
    return any;
}

/* The box for an element's background and edge: its place in the page's
 * boxes, or -1 when its colours say it all. w: how wide it is. */
static int box_of(struct lay *l, const struct sty *s, int w, int thick, uint32_t edge, int *image)
{
    struct bw_doc *d = l->d;
    struct bw_box b;
    memset(&b, 0, sizeof b);
    bool any = rounding(l, s, w, &b);
    b.solid = (uint8_t)(HAS(s, C_BACK) ? solid_of(s->v[C_BACK]) : 255);
    b.solid = (uint8_t)(b.solid * l->k.solid / 100);
    b.thick = (uint8_t)thick;
    b.edge = edge;
    any = any || thick > 1 || b.solid != 255;
    if (HAS(s, C_SHADOW) && s->v[C_SHADOW])
        shadow_of(l, notes + s->v[C_SHADOW], &b), any = any || b.shade_solid;
    if (HAS(s, C_GRAD) && s->v[C_GRAD])
        read_gradient(l, notes + s->v[C_GRAD], &b), any = any || b.nstops;
    *image = -1;
    if (HAS(s, C_PIC) && s->v[C_PIC] && d->nimages < BW_MAX_IMAGES && !(HAS(s, C_INK) && s->v[C_INK])) {
        const char *src = notes + s->v[C_PIC];
        int nw, nh;
        struct bw_image *im = &d->images[d->nimages];
        im->src = pool_add(l, src, (int)strlen(src));
        im->alt = 0;
        im->w = im->h = d->picture && d->picture(d->ctx, src, &nw, &nh) ? 1 : 0;        /* (there is no place to make for it) */
        if (!d->truncated) {
            *image = d->nimages++;
            any = true;
            b.repeat = (uint8_t)(HAS(s, C_REPEAT) ? s->v[C_REPEAT] : 3);
            placing(l, notes + (HAS(s, C_PLACE) ? s->v[C_PLACE] : 0), &b);
            sizing(l, notes + (HAS(s, C_SCALE) ? s->v[C_SCALE] : 0), &b);
        }
    }
    if (!any || d->nboxes >= BW_MAX_BOXES)
        return -1;
    d->boxes[d->nboxes] = b;
    return d->nboxes++;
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

/* <meta http-equiv=refresh content="0; url=...">: one without an address
 * only asks for the same page again, which the reader can do. */
static void read_refresh(struct bw_doc *d, const char *v)
{
    int wait = 0, i = 0;
    while (bw_space(v[i]))
        i++;
    for (; bw_digit(v[i]) && wait < 100000; i++)
        wait = wait * 10 + v[i] - '0';
    while (v[i] == '.' || bw_digit(v[i]) || v[i] == ';' || v[i] == ',' || bw_space(v[i]))
        i++;
    if (!bw_starts(v + i, strlen(v + i), "url"))
        return;
    i += 3;
    while (bw_space(v[i]))
        i++;
    if (v[i++] != '=')
        return;
    while (bw_space(v[i]))
        i++;
    char quote = v[i] == '"' || v[i] == '\'' ? v[i++] : 0;
    int k = 0;
    while (v[i + k] && v[i + k] != quote && k < BW_URL_MAX - 1)
        k++;
    bw_copy(d->next, sizeof d->next, v + i, k);
    d->next_wait = wait;
}

/* Is the element not to be shown at all? */
static bool hidden(const char *name, const char *t, int n, const struct sty *st)
{
    if (bw_eq(name, "body") || bw_eq(name, "html") || bw_eq(name, "input"))
        return false;
#define SAYS(p) (HAS(st, p) && st->v[p])
#define TINY(p) (HAS(st, p) && LEN_UNIT(st->v[p]) == U_PX && LEN_VALUE(st->v[p]) <= 100)
    if ((HAS(st, C_SHOW) && st->v[C_SHOW] == SHOW_NONE) || SAYS(C_HIDE) || SAYS(C_AWAY) || SAYS(C_CLIP))
        return true;
    bool free = HAS(st, C_POS) && (st->v[C_POS] == POS_LOOSE || st->v[C_POS] == POS_FIXED);
    bool kept = (SAYS(C_PT) && LEN_UNIT(st->v[C_PT]) == U_PCT) || (SAYS(C_PB) && LEN_UNIT(st->v[C_PB]) == U_PCT);      /* (that is its height) */
    if ((free && SAYS(C_FAINT)) || (SAYS(C_OVER) && TINY(C_HEIGHT) && !kept && (TINY(C_WIDTH) || !LEN_VALUE(st->v[C_HEIGHT]))))
        return true;
    if (SAYS(C_OVER) && HAS(st, C_MAXH) && TINY(C_MAXH) && !LEN_VALUE(st->v[C_MAXH]))
        return true;
    if (free && ((SAYS(C_MOVEX) && LEN_UNIT(st->v[C_MOVEX]) == U_PCT && (LEN_VALUE(st->v[C_MOVEX]) >= 10000 || LEN_VALUE(st->v[C_MOVEX]) <= -10000)) ||
                 (SAYS(C_MOVEY) && LEN_UNIT(st->v[C_MOVEY]) == U_PCT && LEN_VALUE(st->v[C_MOVEY]) <= -10000 && HAS(st, C_TOP) && !LEN_VALUE(st->v[C_TOP]))))
        return true;                            /* waiting beside the window */
    return n && !is_void(name) && ((has_attr(t, n, "hidden") && !HAS(st, C_SHOW)) || (bw_eq(name, "dialog") && !has_attr(t, n, "open")));
}

/* ---- the elements it is inside ---- */
static __attribute__((noinline)) void identify(struct who *w, const char *name, const char *t, int n, int nth)
{
    char v[600];
    memset(w, 0, sizeof *w);
    w->t = t;
    w->n = n;
    w->nth = nth;
    w->tag = hash_of(name, (int)strlen(name), true);
    if (n > 4 && attr(t, n, "id", v, sizeof v) && v[0])
        w->id = hash_of(v, (int)strlen(v), false);
    if (n > 6 && attr(t, n, "class", v, sizeof v))
        for (int i = 0, k; w->ncls < 12 && (k = css_word(v, (int)strlen(v), &i)) > 0;)
            w->cls[w->ncls++] = hash_of(v + i - k, k, false);
}

static __attribute__((noinline)) void style_of(const struct lay *l, const struct who *w, const char *t, int n, struct sty *s)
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
    e->side = e->block = e->item = e->holds = false;
    e->y0 = l->y;
    e->floats = l->floats;
    e->kids = 0;
    e->prev.tag = 0;
    e->pill = e->left = e->right = -1;
    e->at = l->here;
    e->tail = 0;
    e->first = l->d->nruns;
    e->placed = false;
    e->least = e->pads = e->dx = e->dy = 0;
    e->box = NULL;
    return true;
}

/* Words with a background or an edge of their own, all on one line: that
 * goes in behind them. */
static void end_pill(struct lay *l, struct el *e)
{
    struct bw_doc *d = l->d;
    int at = e->pill;
    if (e->line != l->line_start || at < l->line_start || at >= d->nruns || d->runs[at].x < e->pill_x)
        return;
    int up = 0, down = 0;
    for (int i = at; i < d->nruns; i++) {
        int asc = d->runs[i].h - hang(&d->runs[i]), desc = hang(&d->runs[i]);
        if (is_text(&d->runs[i]))
            d->metrics(d->ctx, d->runs[i].style, &asc, &desc);
        up = MAX(up, asc);
        down = MAX(down, desc);
    }
    for (int j = 0; j < 2; j++) {               /* the edge, then behind it the background */
        if (j ? e->pill_rgb == (uint32_t)NO_COLOUR : e->pill_edge == NO_COLOUR)
            continue;
        if (!new_run(l))
            return;
        memmove(&d->runs[at + 1], &d->runs[at], sizeof d->runs[0] * (size_t)(d->nruns - 1 - at));
        struct bw_run *r = &d->runs[at];
        memset(r, 0, sizeof *r);
        r->kind = j ? BW_FILL : BW_FRAME;
        r->layer = l->k.layer;
        r->box = (int16_t)e->pill_box;
        r->at = e->at;
        r->rgb = j ? e->pill_rgb : (uint32_t)e->pill_edge;
        r->link = r->input = r->image = -1;
        r->x = e->pill_x;
        r->w = l->x + e->tail / 256 - e->pill_x;
        r->h = up + down + 2 * e->pill_up;
        r->len = (uint16_t)(down + e->pill_up);
    }
    l->x += e->tail / 256;
    e->tail %= 256;
}

static void place_loose(struct lay *l, int el, int32_t tall);

static void round_picture(struct bw_doc *d, struct bw_run *r, const struct el *e, int32_t bottom)
{
    const struct bw_box *own = r->box >= 0 ? &d->boxes[r->box] : NULL;
    if (r->kind != BW_IMAGE || (!own && d->nboxes >= BW_MAX_BOXES) || (own && (own->round[0] | own->round[1] | own->round[2] | own->round[3])))
        return;
    bool left = r->x <= e->px0 + 2, right = r->x + r->w >= e->px1 - 2, top = r->y <= e->top + 2, foot = r->y + r->h >= bottom - 2;
    struct bw_box b;
    memset(&b, 0, sizeof b);
    b.solid = 255;
    b.round[0] = left && top ? e->box->round[0] : 0;
    b.round[1] = right && top ? e->box->round[1] : 0;
    b.round[2] = right && foot ? e->box->round[2] : 0;
    b.round[3] = left && foot ? e->box->round[3] : 0;
    if (own)
        memcpy(d->boxes[r->box].round, b.round, sizeof b.round);
    if (own || !(b.round[0] | b.round[1] | b.round[2] | b.round[3]))
        return;
    d->boxes[d->nboxes] = b;
    r->box = (int16_t)d->nboxes++;
}

/* The innermost element ends: its background gets its height, and what it
 * changed goes back to how it was. */
static void el_end(struct lay *l)
{
    struct el *e = &els[--l->nels];
    struct bw_doc *d = l->d;
    if ((e->fill >= 0 || e->frame >= 0 || e->under != NO_COLOUR || e->block || e->placed || e->least || e->pad || e->left >= 0 || e->right >= 0) && !line_empty(l))
        end_line(l);
    if (e->pill >= 0)
        end_pill(l, e);
    if (e->tail && !line_empty(l))
        l->x += e->tail;
    if (l->nfl && l->floats > e->floats && line_empty(l) && (e->holds || e->fill >= 0 || e->frame >= 0 || l->y - e->y0 < 24)) {
        /* it is as tall as the floats in it (when it holds nothing else, that was meant) */
        l->y = floats_end(l, 3, e->floats);
        l->started = true;
    }
    l->y += e->pad;
    if (e->least && !l->measuring && l->y < e->top + e->least) {
        l->y = e->top + e->least;
        l->started = true;
        l->gap = 0;
    }
    if (e->left >= 0 && e->left < d->nruns)
        d->runs[e->left].h = l->y - d->runs[e->left].y;
    if (e->right >= 0 && e->right < d->nruns)
        d->runs[e->right].h = l->y - d->runs[e->right].y;
    if (e->placed)
        place_loose(l, l->nels, l->y - e->top);
    if (e->item) {
        l->own_fill = e->fill;
        l->own_frame = e->frame;
    }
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
            r->h = e->under_h;
            l->y += e->under_h;
            l->line_start = d->nruns;
        }
    }
    if (e->box && e->holds && !l->measuring)    /* pictures in its corners are cut round with it */
        for (int i = e->fill + 1; i < d->nruns; i++)
            round_picture(d, &d->runs[i], e, l->y);
    if ((e->dx || e->dy) && !l->measuring && line_empty(l))
        for (int i = e->first; i < d->nruns; i++)
            d->runs[i].x += e->dx, d->runs[i].y += e->dy;
    l->k = e->was;
    if (line_empty(l))
        line_home(l);
    if (l->nels > 0)
        els[l->nels - 1].prev = e->who;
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
    if (HAS(s, C_POS) && s->v[C_POS]) {
        int z = HAS(s, C_Z) ? s->v[C_Z] : 0, up = z == 0 ? 2 : z < 2 ? 3 : z < 10 ? 4 : z < 100 ? 5 : z < 1000 ? 6 : 7;
        l->k.layer = z < 0 ? (l->k.layer > 1 ? l->k.layer : 0) : up > l->k.layer ? (uint8_t)up : l->k.layer;
    }
    if (HAS(s, C_SOLID))
        l->k.solid = (uint8_t)(l->k.solid * s->v[C_SOLID] / 100);
    if (HAS(s, C_INK) && s->v[C_INK] && HAS(s, C_GRAD) && s->v[C_GRAD]) {        /* letters cut out of a gradient: its colour */
        struct bw_box b = { 0 };
        read_gradient(l, notes + s->v[C_GRAD], &b);
        l->k.rgb = gradient_mean(&b, l->k.bg);
        l->k.has_rgb = true;
        l->k.link_rgb = l->link >= 0;
    } else if (HAS(s, C_COLOUR) && s->v[C_COLOUR] == INK_COLOUR) {
        if (bw_eq(name, "a") && l->link >= 0) {         /* a link the colour of the words round it */
            l->k.rgb = l->k.has_rgb ? l->k.rgb : l->k.grey ? 0x707070 : l->text;
            l->k.has_rgb = l->k.link_rgb = true;
        }
    } else if (HAS(s, C_COLOUR) || (font && attr(t, n, "color", v, sizeof v) && bw_colour(v, &c))) {
        if (HAS(s, C_COLOUR))
            tint(l, s->v[C_COLOUR], &c);
        l->k.rgb = c;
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
    if (HAS(s, C_LEAD)) {
        int32_t v = s->v[C_LEAD];
        int lead = LEN_UNIT(v) == U_EM ? LEN_VALUE(v) : l->k.px ? css_px(v, l->k.px, 0) * 100 / l->k.px : 0;
        l->k.lead = lead < 100 ? 0 : lead > 250 ? 250 : lead;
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

/* How far a margin below nothing pulls it out. */
static int pull_px(const struct lay *l, const struct sty *s, enum prop p, int most)
{
    int k = HAS(s, p) && LEN_UNIT(s->v[p]) != U_AUTO && (LEN_UNIT(s->v[p]) < U_PCT || !l->measuring) ? css_px(s->v[p], l->k.px, l->k.right - l->k.left) : 0;
    return k < 0 ? MIN(-k, most) : 0;
}

/* The colour a background's run has: unmixed when the painter mixes it. */
static uint32_t solid_back(const struct sty *s, uint32_t c, const struct bw_box *b)
{
    return b && b->solid && HAS(s, C_BACK) && s->v[C_BACK] >= 0 ? (uint32_t)s->v[C_BACK] & 0xffffff : c;
}

/* The whole page's picture or gradient: behind everything, as tall as it is. */
static void page_back(struct lay *l, const struct sty *s)
{
    if (l->nest || l->page_fill >= 0 || !((HAS(s, C_GRAD) && s->v[C_GRAD]) || (HAS(s, C_PIC) && s->v[C_PIC])) || !line_empty(l))
        return;
    int image = -1, box = box_of(l, s, l->page_w, 0, 0, &image);
    struct bw_run *r = box >= 0 ? new_run(l) : NULL;
    if (!r)
        return;
    struct bw_box *b = &l->d->boxes[box];
    l->page_fill = l->d->nruns - 1;
    memset(b->round, 0, sizeof b->round);
    r->kind = BW_FILL;
    r->box = (int16_t)box;
    r->image = (int16_t)image;
    r->layer = 0;
    l->d->layers |= 1;
    b->solid = 0;
    if (b->nstops && !(HAS(s, C_BACK) && s->v[C_BACK] != NO_COLOUR))
        l->d->bg = l->k.bg = gradient_mean(b, 0xffffff);
    r->rgb = l->k.bg;
    r->w = l->page_w;
    r->h = 1;
    l->k.unsure = image >= 0 && l->d->images[image].w;
    l->line_start = l->d->nruns;
}

/* ... and of the block it is: width, indents, background, edges. e: its
 * place on the stack; before: the look it began in. */
static void el_box(struct lay *l, struct el *e, const char *name, const struct sty *s)
{
    bool list = bw_eq(name, "ul") || bw_eq(name, "ol") || bw_eq(name, "menu"), page = bw_eq(name, "body") || bw_eq(name, "html");
    int room = l->k.right - l->k.left, was = l->k.left, part = e->item ? 4 : 5;        /* (at most so much of the room, in halves of it) */
    e->holds = (HAS(s, C_OVER) && s->v[C_OVER]) || e->item;
    if (page && HAS(s, C_ML) && !l->nest && LEN_UNIT(s->v[C_ML]) != U_AUTO && LEN_VALUE(s->v[C_ML]) < 500 && l->k.left == MARGIN) {
        int out = LEN_VALUE(s->v[C_ML]) ? 6 : MARGIN;   /* a page that goes to the window's edges */
        l->k.left -= out;
        l->k.right += out;
        if (!l->started)
            l->y = 0;
    }
    if (list && (HAS(s, C_PL) || HAS(s, C_ML)) && l->k.nlists > e->was.nlists) {
        int in = (HAS(s, C_PL) ? side_px(l, s, C_PL) : INDENT) + side_px(l, s, C_ML);
        l->k.left = e->was.left + (in > 100 ? 100 : in);
    } else if (!list && !page) {
        if ((bw_eq(name, "blockquote") || bw_eq(name, "dd")) && HAS(s, C_ML))
            l->k.left -= INDENT, was -= INDENT; /* (the sheet says, not the usual) */
        int in = side_px(l, s, C_ML) + side_px(l, s, C_PL), out = side_px(l, s, C_MR) + side_px(l, s, C_PR);
        in = MIN(in, room * 2 / part);
        out = MIN(out, room * 2 / part);
        if (!e->item) {                         /* out over what is round it: margins below nothing */
            int a = MIN(pull_px(l, s, C_ML, 60), MAX(l->k.left, 0)), b = pull_px(l, s, C_MR, 60), up = pull_px(l, s, C_MT, 300);
            was -= a, l->k.left -= a, l->k.right += b;
            if (l->measuring)
                l->k.trail -= b;
            if (up && line_empty(l) && !l->nfl) {
                place_gap(l);
                l->low = MAX(l->low, l->y);
                l->y = MAX(l->y - up, 0);
                line_home(l);
            }
        }
        l->k.left += in;
        l->k.right -= out;
        if (l->measuring)
            l->k.trail += out;
    }
    room = l->k.right - l->k.left;
    if (!e->item && !(HAS(s, C_FLOAT) && s->v[C_FLOAT])) {      /* (theirs has been seen to) */
        int px = 0;
        for (int i = 0; i < 2; i++) {
            enum prop w = i ? C_MAXW : C_WIDTH;
            if (!HAS(s, w) || LEN_UNIT(s->v[w]) == U_AUTO || (l->measuring && LEN_UNIT(s->v[w]) > U_REM))
                continue;
            int k = css_px(s->v[w], l->k.px, room);
            px = k > 0 && (!px || k < px) ? k : px;
        }
        if (px >= 60 && px < room) {
            bool a = HAS(s, C_ML) && LEN_UNIT(s->v[C_ML]) == U_AUTO, b = HAS(s, C_MR) && LEN_UNIT(s->v[C_MR]) == U_AUTO;
            if (!l->measuring)
                l->k.left += a && b ? (room - px) / 2 : a ? room - px : 0;
            l->k.right = l->k.left + px;
            if (l->measuring && HAS(s, C_WIDTH) && LEN_UNIT(s->v[C_WIDTH]) < U_PCT && l->k.right + l->k.trail > l->max)
                l->max = l->k.right + l->k.trail;
        }
    }
    if (line_empty(l) && (l->k.left != was || l->nfl))
        line_home(l);
    if (page) {
        page_back(l, s);
        return;
    }
    if (!line_empty(l))
        return;
    uint32_t c = l->k.bg, ec[4];
    int ew[4], image = -1;
    bool tall = false, back = background_of(l, s, "", 0, &c), frame = edges_of(l, s, ew, ec), ink = HAS(s, C_INK) && s->v[C_INK];
    bool grad = HAS(s, C_GRAD) && s->v[C_GRAD] && !ink, pic = HAS(s, C_PIC) && s->v[C_PIC] && !ink, shade = HAS(s, C_SHADOW) && s->v[C_SHADOW];
    back = ((back && c != l->k.bg) || grad || pic || shade) && !ink;
    bool lines = !frame && (ew[0] || ew[1] || ew[2] || ew[3]);
    int pl = side_px(l, s, C_PL), pr = side_px(l, s, C_PR), pt = side_px(l, s, C_PT);
    e->pad = side_px(l, s, C_PB);
    e->pad = e->pad > 60 && LEN_UNIT(s->v[C_PB]) != U_PCT ? 60 : MIN(e->pad, 1500);
    pt = pt > 60 && LEN_UNIT(s->v[C_PT]) != U_PCT ? 60 : MIN(pt, 1500);
    for (int i = 0; i < 2; i++) {               /* how tall it is to be */
        enum prop p = i ? C_MINH : C_HEIGHT;
        if (!HAS(s, p) || LEN_UNIT(s->v[p]) == U_AUTO || LEN_UNIT(s->v[p]) == U_PCT)
            continue;
        int v = css_px(s->v[p], l->k.px, 0);
        v += v > 0 && !(HAS(s, C_BOX) && s->v[C_BOX]) ? pt + e->pad : 0;
        e->least = MAX(e->least, MIN(v, 3000));
    }
    if (!e->least && HAS(s, C_RATIO) && s->v[C_RATIO] > 0 && !l->measuring)
        e->least = (int)MIN((int64_t)(l->k.right - l->k.left + pl + pr) * 1000 / s->v[C_RATIO], 3000);
    e->pads = pt + e->pad;
    e->placed = HAS(s, C_POS) && s->v[C_POS];
    if (e->placed && s->v[C_POS] == POS_NEAR) {
        e->dx = HAS(s, C_LEFT) ? css_px(s->v[C_LEFT], l->k.px, room) : HAS(s, C_RIGHT) ? -css_px(s->v[C_RIGHT], l->k.px, room) : 0;
        e->dy = HAS(s, C_TOP) ? css_px(s->v[C_TOP], l->k.px, 0) : HAS(s, C_BOTTOM) ? -css_px(s->v[C_BOTTOM], l->k.px, 0) : 0;
        e->dx = MAX(MIN(e->dx, 300), -300), e->dy = MAX(MIN(e->dy, 300), -300);
    }
    tall = e->least || e->placed;
    if (!back && !frame && !lines) {
        if ((pt > 4 && !list) || tall) {        /* space at its top, though nothing shows whose it is */
            place_gap(l);
            e->top = l->y;
            e->px0 = l->k.left - pl, e->px1 = l->k.right + pr;
            l->y += pt;
            line_home(l);
        } else {
            e->pad = e->pad > 4 && !list ? e->pad : 0;
        }
        return;
    }
    place_gap(l);
    e->top = l->y;
    /* its padding has moved the text in: the background is round it */
    bool close = e->holds || tall || (HAS(s, C_ROUND) && s->v[C_ROUND]) || shade || pic;        /* (a sheet that means what it says) */
    pl = MIN(pl, l->k.left - was);
    pr = MIN(pr, room * 2 / part);
    if ((back || frame || ew[3]) && !close) {
        if (pl < 4 && (e->item || l->k.left - 4 < e->was.left - 4))
            l->k.left += 4 - pl, l->k.right -= pr < 4 ? 4 - pr : 0, l->k.trail += l->measuring && pr < 4 ? 4 - pr : 0;
        pl = pl < 4 ? 4 : pl;
        pr = pr < 4 ? 4 : pr;
        e->pad = e->pad < 3 ? 3 : e->pad;
        pt = pt < 3 ? 3 : pt;
    }
    if (ew[3] > 2)
        l->k.left += ew[3];
    if (ew[1] > 2)
        l->k.right -= ew[1], l->k.trail += l->measuring ? ew[1] : 0;
    int x0 = LEFT(l) - (LEFT(l) > l->k.left ? 0 : pl + (ew[3] > 2 ? ew[3] : 0)), x1 = RIGHT(l) + (RIGHT(l) < l->k.right ? 0 : pr + (ew[1] > 2 ? ew[1] : 0));
    e->px0 = x0, e->px1 = x1;
    int box = l->measuring ? -1 : box_of(l, s, x1 - x0, frame ? ew[0] : 0, ec[0], &image);
    const struct bw_box *bx = box >= 0 ? &l->d->boxes[box] : NULL;
    if (grad && !(HAS(s, C_BACK) && s->v[C_BACK] != NO_COLOUR) && bx && bx->nstops) {
        c = gradient_mean(bx, l->k.bg);
        l->d->boxes[box].solid = 0;             /* (where colours can't run together, one is there) */
    } else if (!HAS(s, C_BACK) || s->v[C_BACK] == NO_COLOUR) {
        c = l->k.bg;
        if (bx)
            l->d->boxes[box].solid = 0;
    }
    e->box = bx && (bx->round[0] | bx->round[1] | bx->round[2] | bx->round[3]) ? bx : NULL;
    for (int i = 0; i < 2; i++) {
        if (i ? !frame : !back)
            continue;
        struct bw_run *r = new_run(l);
        if (!r)
            break;
        r->kind = i ? BW_FRAME : BW_FILL;
        r->rgb = i ? ec[0] : solid_back(s, c, bx);
        r->box = (int16_t)box;
        r->image = (int16_t)(i ? -1 : image);
        r->x = x0;
        r->y = l->y;
        r->w = l->measuring ? 1 : x1 - x0;
        *(i ? &e->frame : &e->fill) = l->d->nruns - 1;
        l->line_start = l->d->nruns;
    }
    for (int i = 0; i < 4 && lines; i++) {      /* lines at some of its sides: those beside it as tall as it is */
        if (!ew[i])
            continue;
        if (i == 2) {
            e->under = (int32_t)ec[2];
            e->under_x = x0;
            e->under_w = l->measuring ? 1 : x1 - x0;
            e->under_h = ew[2];
            continue;
        }
        struct bw_run *r = new_run(l);
        if (!r)
            break;
        r->kind = BW_FILL;
        r->rgb = ec[i];
        r->x = i == 1 ? x1 - ew[1] : x0;
        r->y = l->y;
        r->w = l->measuring ? 1 : i ? ew[i] : x1 - x0;
        r->h = ew[0];
        if (i == 3 && e->frame < 0)
            e->frame = l->d->nruns - 1;         /* (this one goes on when its box is made taller) */
        else if (i)
            *(i == 1 ? &e->right : &e->left) = l->d->nruns - 1;
        l->line_start = l->d->nruns;
    }
    l->y += ew[0] > 2 || lines ? ew[0] : 0;
    e->pad += frame && ew[0] > 2 ? ew[0] : 0;
    if (back)
        l->k.bg = c;
    if (image >= 0 && l->d->images[image].w)
        l->k.unsure = true;
    else if (back && bx && l->d->boxes[box].solid > 200)
        l->k.unsure = false;
    l->y += pt;
    line_home(l);
}

/* ... and of words in a line: the space beside them, and what is behind them. */
static void el_inline(struct lay *l, struct el *e, const struct sty *s)
{
    int ml = side_px(l, s, C_ML), mr = side_px(l, s, C_MR), pl = side_px(l, s, C_PL), pr = side_px(l, s, C_PR), up = side_px(l, s, C_PT);
    uint32_t c = 0, ec[4];
    int ew[4], image;
    bool back = background_of(l, s, "", 0, &c) && c != l->k.bg, edge = edges_of(l, s, ew, ec);
    if (HAS(s, C_GRAD) && s->v[C_GRAD] && !(HAS(s, C_INK) && s->v[C_INK]) && !back) {
        struct bw_box b = { 0 };
        read_gradient(l, notes + s->v[C_GRAD], &b);
        c = gradient_mean(&b, l->k.bg);
        back = b.nstops;
    }
    ml = ml > 40 ? 40 : ml, mr = mr > 40 ? 40 : mr, pl = pl > 30 ? 30 : pl, pr = pr > 30 ? 30 : pr;
    if (back || edge)
        pl = pl < 3 ? 3 : pl, pr = pr < 3 ? 3 : pr;
    if (!(ml + mr + pl + pr) || l->k.pre)
        return;
    if (l->space && !line_empty(l))             /* (its space is before it, not in it) */
        l->x += l->d->measure(l->d->ctx, cur_style(l), " ", 1), l->space = false;
    l->x += ml;
    e->tail = mr;
    if (back || edge) {
        e->pill = l->d->nruns;
        e->line = l->line_start;
        e->pill_x = l->x;
        e->pill_rgb = back ? c : (uint32_t)NO_COLOUR;
        e->pill_edge = edge ? (int32_t)ec[0] : NO_COLOUR;
        e->pill_box = l->measuring ? -1 : box_of(l, s, 200, edge ? ew[0] : 0, ec[0], &image);
        if (e->pill_box >= 0 && HAS(s, C_GRAD) && s->v[C_GRAD])
            l->d->boxes[e->pill_box].solid = 0;
        if (e->pill_box >= 0 && l->d->boxes[e->pill_box].solid && back)
            e->pill_rgb = solid_back(s, c, &l->d->boxes[e->pill_box]);
        e->pill_up = up < 1 ? 1 : up > 12 ? 12 : up;
        e->tail += pr * 256;
        if (back)
            l->k.bg = c;
        l->loose = false;
    } else {
        e->tail += pr;
    }
    l->x += pl;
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

/* How the sheets want a button or field: its box (-1: as Ninefold draws
 * them), the space round its words and how wide it is to be (0: as it comes). */
static void dress_button(struct lay *l, const struct sty *s, bool field)
{
    uint32_t c = 0xffffff, ec[4];
    int ew[4], image, asked = 0;
    l->btn_box = -1;
    l->btn_px = field ? 4 : 10, l->btn_py = field ? 3 : 4, l->btn_w = 0;
    l->btn_rgb = 0;
    bool edge = edges_of(l, s, ew, ec), back = HAS(s, C_BACK) || (HAS(s, C_GRAD) && s->v[C_GRAD]), lined = HAS(s, C_LINE_S);
    if (HAS(s, C_WIDTH) && LEN_UNIT(s->v[C_WIDTH]) != U_AUTO && !(l->measuring && LEN_UNIT(s->v[C_WIDTH]) > U_REM))
        asked = css_px(s->v[C_WIDTH], l->k.px, RIGHT(l) - LEFT(l));
    l->btn_w = MAX(MIN(asked, RIGHT(l) - LEFT(l)), 0);
    if (HAS(s, C_PT) && HAS(s, C_PL)) {
        l->btn_py = MIN(MAX(side_px(l, s, C_PT), field ? 3 : 2), 20);
        l->btn_px = MIN(MAX(side_px(l, s, C_PL), 4), 40);
    }
    if (HAS(s, C_HEIGHT) && LEN_UNIT(s->v[C_HEIGHT]) < U_PCT)
        l->btn_py = MAX(l->btn_py, (MIN(css_px(s->v[C_HEIGHT], l->k.px, 0), 60) - 16) / 2);
    if (!back && !lined && !HAS(s, C_ROUND))
        return;
    if (back && HAS(s, C_BACK) && s->v[C_BACK] != NO_COLOUR)
        tint(l, s->v[C_BACK], &c);
    else
        c = back ? l->k.bg : field ? 0xffffff : 0xeeeeee;
    if (!l->measuring)
        l->btn_box = box_of(l, s, 200, edge ? MAX(ew[0], 1) : !lined ? 1 : 0, edge ? ec[0] : 0x777777, &image);
    if (!l->measuring && l->btn_box < 0 && l->d->nboxes < BW_MAX_BOXES) {
        struct bw_box b;
        memset(&b, 0, sizeof b);
        b.solid = 255;
        b.thick = (uint8_t)(edge ? ew[0] : !lined);
        b.edge = edge ? ec[0] : 0x777777;
        l->d->boxes[l->btn_box = l->d->nboxes++] = b;
    }
    if (l->btn_box >= 0) {
        struct bw_box *b = &l->d->boxes[l->btn_box];
        if (b->nstops)
            c = gradient_mean(b, c);
        b->back = c;
        b->solid = HAS(s, C_BACK) && s->v[C_BACK] == NO_COLOUR && !b->nstops ? 0 : 255;
    }
    uint32_t was = l->k.bg, ink = 0;
    l->k.bg = c;
    if (HAS(s, C_COLOUR))
        tint(l, s->v[C_COLOUR], &ink);
    int dl = light(ink) - light(c);
    l->btn_rgb = dl > -50 && dl < 50 ? (light(c) > 128 ? 0 : 0xffffff) : ink;
    l->k.bg = was;
}

static __attribute__((noinline)) void add_input(struct lay *l, const char *t, int n, const char *kind_override, const char *label)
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
    bool is_area = bw_eq(type, "textarea");
    if (d->ninputs >= BW_MAX_INPUTS)
        return;
    struct bw_input *in = &d->inputs[d->ninputs];
    memset(in, 0, sizeof *in);
    in->form = (int16_t)l->form;
    in->at = l->here;
    in->type = (uint8_t)it;
    attr(t, n, "name", in->name, sizeof in->name);
    if (attr(t, n, "value", v, sizeof v)) {
        /* to Mac Roman, as the field shows it */
        int k = decode(v, strlen(v), BW_UTF8, false, in->value, (int)sizeof in->value - 1);
        in->value[k] = 0;
    }
    in->checked = has_attr(t, n, "checked");
    int idx = d->ninputs++;
    if (it == BW_IN_HIDDEN || it == BW_IN_SELECT || (HAS(l->st, C_SHOW) && l->st->v[C_SHOW] == SHOW_NONE) || hidden("", "", 0, l->st) ||
        (HAS(l->st, C_FAINT) && l->st->v[C_FAINT]))
        return;                                 /* (its value is still sent) */
    uint8_t st = BW_STYLE(BW_SANS, SIZE_12, 0);
    int a, ds;
    d->metrics(d->ctx, st, &a, &ds);
    struct bw_run *r = NULL;
    if (!kind_override || !label)
        dress_button(l, l->st, it == BW_IN_TEXT || it == BW_IN_PASSWORD);
    if (it == BW_IN_TEXT || it == BW_IN_PASSWORD) {
        char sz[8];
        int cols = 20, rows = 2;
        for (int k = 0; k < 2 && is_area; k++)
            if (attr(t, n, k ? "rows" : "cols", sz, sizeof sz) && bw_digit(sz[0])) {
                int v2 = 0;
                for (char *p = sz; bw_digit(*p) && v2 < 200; p++)
                    v2 = v2 * 10 + (*p - '0');
                *(k ? &rows : &cols) = MAX(v2, 1);
            }
        in->area = is_area && rows > 1;         /* (one line: a field like any other) */
        if (!is_area && attr(t, n, "size", sz, sizeof sz)) {
            cols = 0;
            for (char *p = sz; bw_digit(*p) && cols < 200; p++)
                cols = cols * 10 + (*p - '0');
            if (cols < 4)
                cols = 20;
        }
        int w = cols * d->measure(d->ctx, st, "n", 1) + 8;
        bool pct;
        int asked = size_attr(l, t, n, "", C_WIDTH, &pct), room = RIGHT(l) - LEFT(l) - (l->item ? 0 : 10);
        if (l->item && !l->measuring)
            w = room;                           /* (a column of its own) */
        else if (asked && !(pct && l->measuring))
            w = pct ? room * asked / 100 : asked;
        if (w > room)
            w = room;
        if (w < 60)
            w = 60;
        int tall = a + ds + 2 * l->btn_py;
        if (in->area) {
            tall += (MIN(rows, 30) - 1) * (a + ds);
            int set = size_attr(l, t, n, "", C_HEIGHT, &pct);
            if (set > tall && !pct)
                tall = MIN(set, 600);
        }
        r = add_box(l, BW_FIELD, w, tall);
        if (r && attr(t, n, "placeholder", v, sizeof v) && v[0]) {  /* the grey words while it is empty */
            char hint[80];
            int k = decode(v, strlen(v), BW_UTF8, false, hint, (int)sizeof hint - 1);
            in->options = pool_add(l, hint, k);
            in->noptions = in->options != 0;
        }
    } else if (it == BW_IN_SUBMIT) {
        if (!in->value[0])
            bw_copy(in->value, sizeof in->value, label ? label : bw_eq(type, "reset") ? "Reset" : "Submit", -1);
        int w = d->measure(d->ctx, BW_STYLE(BW_SANS, SIZE_12, 0), in->value, (int)strlen(in->value)) + 2 * l->btn_px;
        w = l->item && !l->measuring && l->btn_w ? RIGHT(l) - LEFT(l) : MAX(w, l->btn_w);
        r = add_box(l, BW_BUTTON, MIN(w, MAX(RIGHT(l) - LEFT(l), 30)), a + ds + 2 * l->btn_py);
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
        if (it != BW_IN_CHECK && it != BW_IN_RADIO) {
            r->box = (int16_t)l->btn_box;
            r->rgb = l->btn_rgb;
        }
    }
}

static void end_button(struct lay *l);

/* A <select>: h[a..b) holds its options. */
static void add_select(struct lay *l, const char *t, int n, const char *h, size_t a, size_t b);

/* Where the value of an attribute stands in the tag. */
static bool attr_at(const char *t, int n, const char *name, size_t *from, size_t *to)
{
    int k = (int)strlen(name);
    char q = 0;
    for (int i = 0; i + k + 1 < n; i++) {
        if (q) {
            q = t[i] == q ? 0 : q;
        } else if (t[i] == '"' || t[i] == '\'') {
            q = t[i];
        } else if ((!i || bw_space(t[i - 1])) && bw_starts(t + i, (size_t)(n - i), name) && t[i + k] == '=') {
            int a = i + k + 1;
            char end = t[a] == '"' || t[a] == '\'' ? t[a++] : 0;
            int e = a;
            while (e < n && (end ? t[e] != end : !bw_space(t[e]) && t[e] != '>'))
                e++;
            return *from = (size_t)a, *to = (size_t)e, true;
        }
    }
    return false;
}

static void inside_name(char *out, int cap, char kind, const char *h, size_t from, size_t to, uint32_t rgb, int32_t fill)
{
    static const char hex[] = "0123456789abcdef";
    uint32_t v[5] = { 2166136261u, (uint32_t)from, (uint32_t)to, rgb, (uint32_t)fill };
    for (size_t i = from; i < to; i++)
        v[0] = (v[0] ^ (uint8_t)h[i]) * 16777619u;
    int o = 0;
    out[o++] = 1;
    out[o++] = kind;
    for (int i = 0; i < 5 && o + 10 < cap; i++)
        for (int k = 28; k >= 0; k -= 4)
            out[o++] = hex[v[i] >> k & 15];
    out[o] = 0;
}

/* Round corners, and how it fills its place. */
static void dress_picture(struct lay *l, struct bw_run *r)
{
    struct bw_doc *d = l->d;
    struct bw_box b;
    uint32_t ec[4];
    int ew[4];
    memset(&b, 0, sizeof b);
    b.solid = (uint8_t)(255 * l->k.solid / 100 * (HAS(l->st, C_SOLID) ? l->st->v[C_SOLID] : 100) / 100);
    b.fit = HAS(l->st, C_FIT) ? (uint8_t)l->st->v[C_FIT] : BW_FIT_FILL;
    bool round = rounding(l, l->st, (int)r->w, &b);
    if (edges_of(l, l->st, ew, ec))
        b.thick = (uint8_t)ew[0], b.edge = ec[0];
    if (HAS(l->st, C_SHADOW) && l->st->v[C_SHADOW])
        shadow_of(l, notes + l->st->v[C_SHADOW], &b);
    if (d->nboxes >= BW_MAX_BOXES || !(round || b.fit || b.thick || b.shade_solid || b.solid < 250))
        return;
    d->boxes[d->nboxes] = b;
    r->box = (int16_t)d->nboxes++;
}

enum { M_TEXT, M_NOTE, M_OPEN, M_CLOSE };       /* a lone '<'; a comment or doctype; tags */
struct mark { int kind; char name[16]; const char *t; int n; size_t next; };
static void read_mark(const char *h, size_t n, size_t i, struct mark *m);

/* What the sheets say of the shapes in a drawing, as ",where:fill:line" for
 * each, 8 hex digits every one: added to its name, for drawing_bytes. */
static void dress_shapes(struct lay *l, const char *h, size_t from, size_t to, char *out, int cap)
{
    static const char hex[] = "0123456789abcdef";
    int o = (int)strlen(out), was = l->nels, nth = 0;
    struct mark m;
    if (!nsels)
        return;
    for (size_t i = from; i < to && o + 26 < cap;) {
        if (h[i] != '<') {
            i++;
            continue;
        }
        size_t at = i;
        read_mark(h, to, i, &m);
        i = m.next > i ? m.next : i + 1;
        if (m.kind == M_CLOSE && l->nels > was)
            l->nels--;
        if (m.kind != M_OPEN || l->nels >= MAX_DEPTH)
            continue;
        struct who w;
        struct sty s;
        identify(&w, m.name, m.t, m.n, ++nth);
        if (at > from && w.ncls + (w.id != 0)) {
            style_of(l, &w, "", 0, &s);
            if (HAS(&s, C_FILL) || HAS(&s, C_STROKE)) {
                uint32_t v[3] = { (uint32_t)(at - from), HAS(&s, C_FILL) ? (uint32_t)(s.v[C_FILL] < 0 ? s.v[C_FILL] : s.v[C_FILL] & 0xffffff) : (uint32_t)-3,
                                  HAS(&s, C_STROKE) ? (uint32_t)(s.v[C_STROKE] < 0 ? s.v[C_STROKE] : s.v[C_STROKE] & 0xffffff) : (uint32_t)-3 };
                for (int k = 0; k < 3; k++)
                    for (int b = 28; b >= 0; b -= 4)
                        out[o++] = hex[v[k] >> b & 15];
            }
        }
        if (at == from || !(m.n && m.t[m.n - 1] == '/')) {
            els[l->nels].who = w;
            els[l->nels].prev = no_prev;
            l->nels++;
        }
    }
    l->nels = was;
    out[o] = 0;
}

static void end_button(struct lay *l)
{
    l->button = 0;
    while (l->label_n && l->label[l->label_n - 1] == ' ')
        l->label_n--;
    l->label[l->label_n] = 0;
    struct bw_doc *d = l->d;
    int runs = d->nruns, wide = l->label_n ? d->measure(d->ctx, BW_STYLE(BW_SANS, SIZE_12, 0), l->label, l->label_n) : 0;
    bool icon = l->icon_end && d->nimages < BW_MAX_IMAGES && (!l->label_n || (l->btn_w && l->btn_w <= 64 && wide > l->btn_w));
    if (!l->label_n && !l->hint[0] && !icon)
        return;
    char words[64] = " ";                       /* (a button as large as its drawing, with no words) */
    if (!icon)
        bw_copy(words, sizeof words, l->label_n ? l->label : l->hint, -1);
    add_input(l, "", 0, "submit", words);
    struct bw_run *r = icon && d->nruns > runs ? &d->runs[d->nruns - 1] : NULL;
    if (!r || r->kind != BW_BUTTON || l->measuring)
        return;
    char src[60 + 24 * 24];
    int side = MAX(MIN(MIN(r->w, r->h) - 6, 24), 10);
    inside_name(src, sizeof src, 's', l->html, l->icon, l->icon_end, r->box >= 0 ? r->rgb : 0, -3);
    dress_shapes(l, l->html, l->icon, l->icon_end, src, sizeof src);
    struct bw_image *im = &d->images[d->nimages];
    im->src = pool_add(l, src, (int)strlen(src));
    im->alt = 0;
    im->w = im->h = side;
    if (!d->truncated)
        r->image = (int16_t)d->nimages++;
}

/* A drawing in the page itself, h[from..to) an <svg>: its place. */
static void add_drawing(struct lay *l, const char *t, int n, const char *h, size_t from, size_t to)
{
    struct bw_doc *d = l->d;
    bool wp, hp;
    int w = size_attr(l, t, n, "width", C_WIDTH, &wp), hh = size_attr(l, t, n, "height", C_HEIGHT, &hp), vw = 0, vh = 0, room = RIGHT(l) - LEFT(l);
    char v[80], src[60 + 24 * 24];
    if (attr(t, n, "viewBox", v, sizeof v)) {
        int box[4] = { 0 }, k = 0, len = (int)strlen(v);
        for (int i = 0; i < len && k < 4;) {
            while (i < len && (bw_space(v[i]) || v[i] == ','))
                i++;
            int used = css_number(v + i, len - i, &box[k]);
            if (!used)
                break;
            k++;
            for (i += used; i < len && !bw_space(v[i]) && v[i] != ','; i++)
                ;
        }
        vw = k == 4 ? box[2] : 0, vh = k == 4 ? box[3] : 0;
    }
    if (d->nimages >= BW_MAX_IMAGES || room < 4)
        return;
    w = wp ? (l->measuring ? 0 : room * w / 100) : w;
    hh = hp ? 0 : hh;
    if (!w && !hh && !wp) {                     /* as large as it says it was drawn, if that is an icon's size */
        int px = vw / 100;
        w = vw > 0 ? MIN(px, px > 48 ? room : 48) : MIN(room, 300);
    }
    if (!w)
        w = vw > 0 && vh > 0 ? (int)((int64_t)hh * vw / vh) : hh;
    if (!hh)
        hh = vw > 0 && vh > 0 ? (int)((int64_t)w * vh / vw) : w;
    if (w > room && w > 0)
        hh = (int)((int64_t)hh * room / w), w = room;
    if (w <= 2 || hh <= 2 || hh > 4000)
        return;                                 /* (a store of shapes for others, or nothing) */
    uint32_t ink = cur_rgb(l);
    if (HAS(l->st, C_COLOUR))
        tint(l, l->st->v[C_COLOUR], &ink);
    inside_name(src, sizeof src, 's', h, from, to, ink, HAS(l->st, C_FILL) ? (l->st->v[C_FILL] < 0 ? l->st->v[C_FILL] : l->st->v[C_FILL] & 0xffffff) : -3);
    dress_shapes(l, h, from, to, src, sizeof src);
    struct bw_image *im = &d->images[d->nimages];
    im->src = pool_add(l, src, (int)strlen(src));
    im->alt = 0;
    im->w = w, im->h = hh;
    if (d->truncated)
        return;
    struct bw_run *r = add_box(l, BW_IMAGE, w, hh);
    if (r)
        r->image = (int16_t)d->nimages++;
}

/* A picture: its place, or its words while its size isn't known. */
static __attribute__((noinline)) void add_image(struct lay *l, const char *t, int n)
{
    struct bw_doc *d = l->d;
    char src[BW_URL_MAX], alt[120], m[124];
    static const char *const srcs[] = { "src", "data-src", "data-original", "data-lazy-src" };
    bool have = false;
    for (int i = 0; i < 4 && !have; i++)
        have = attr(t, n, srcs[i], src, sizeof src) && src[0] && !bw_starts(src, strlen(src), "data:");
    if (!have && d->inside && attr(t, n, "src", src, sizeof src) && bw_starts(src, strlen(src), "data:image")) {
        size_t a, e;
        have = attr_at(t, n, "src", &a, &e) && e - a > 100;     /* (a short one only keeps a place) */
        if (have)
            inside_name(src, sizeof src, 'd', l->html, (size_t)(t - l->html) + a, (size_t)(t - l->html) + e, 0, NO_COLOUR);
    }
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
    int room = RIGHT(l) - LEFT(l);
    if (wp && l->item)
        w = 100;
    if (wp)
        w = l->measuring ? 0 : (int)((int64_t)room * w / 100);
    if (known && w && !h)
        h = (int)((int64_t)nh * w / nw);
    else if (known && h && !w)
        w = (int)((int64_t)nw * h / nh);
    else if (known && !w)
        w = nw, h = nh;
    if (w && !h && HAS(l->st, C_RATIO) && l->st->v[C_RATIO] > 0)
        h = (int)((int64_t)w * 1000 / l->st->v[C_RATIO]);
    bool later = w && !h && l->item && l->free; /* (one placed freely may get its height later) */
    if (later)
        h = 1;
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
            d->images[idx].w = later ? 0 : w;
            d->images[idx].h = h;
            dress_picture(l, r);
        }
        return;
    }
    if (!k && l->link < 0)
        return;
    if (!k)
        memcpy(m + 1, "image", 5), k = 5;
    m[0] = '[';
    m[k + 1] = ']';
    if (l->k.right - l->k.left < 24)
        return;
    int least = l->min;                         /* its words can be cut short */
    if (!l->measuring && d->measure(d->ctx, cur_style(l), m, k + 2) > room) {
        while (k > 1 && d->measure(d->ctx, cur_style(l), m, k + 1) > room - 6)
            k--;
        m[k + 1] = ']';
        for (int i = 1; i <= k; i++)
            m[i] = m[i] == ' ' ? (char)0xca : m[i];
    }
    l->k.grey++;
    l->loose = true;
    add_text(l, m, k + 2);
    if (l->measuring)
        l->min = MAX(least, MIN(l->min, l->k.left + 40 + l->k.trail));
    l->loose = false;
    l->k.grey--;
}

/* The space at a block's edge: what the style sheets say, or as usual. */
#define EDGE(usual) (l->edge_gap >= 0 ? l->edge_gap : (usual))

static __attribute__((noinline)) void open_tag(struct lay *l, const char *name, const char *t, int n)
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
        if (!l->nest && background_of(l, l->st, t, n, &d->bg))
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
        if (l->nfl && attr(t, n, "clear", v, sizeof v)) {
            if (!line_empty(l))
                end_line(l);
            l->y = floats_end(l, bw_eq(v, "left") ? 1 : bw_eq(v, "right") ? 2 : 3, 0);
            line_home(l);
            return;
        }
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
            r->x = LEFT(l);
            r->w = l->measuring ? 1 : RIGHT(l) - LEFT(l);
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
        line_home(l);
    } else if (IS("ul") || IS("ol") || IS("menu") || IS("dir") || IS("dl")) {
        block(l, EDGE(l->k.nlists ? 0 : 8));
        if (l->k.nlists < 8) {
            char st[8];
            l->lists[l->k.nlists++] = IS("ol") ? (attr(t, n, "start", st, sizeof st) && bw_digit(st[0]) ?
                                                    st[0] - '0' : 1) : IS("dl") ? -2 : -1;
        }
        if (!IS("dl") && !l->side) {
            l->k.left += INDENT;
            line_home(l);
        }
    } else if (IS("li")) {
        block(l, EDGE(2));
        if (l->side || l->item || !l->k.dots || (HAS(l->st, C_BULLET) && !l->st->v[C_BULLET]))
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
                r->x = LEFT(l) - w - 6;
                r->w = w;
            }
        } else {
            r = new_run(l);
            if (r) {
                r->kind = BW_BULLET;
                r->style = st;
                r->x = LEFT(l) - 14;
                r->w = 6;
                r->h = (int16_t)l->k.nlists;   /* depth: disc, circle, square */
            }
        }
        if (r && r->x < 0)
            r->x = 0;
        line_home(l);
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
        l->icon = l->icon_end = 0;
        l->label_n = 0;
        dress_button(l, l->st, false);
        if (attr(t, n, "type", v, sizeof v) && bw_eq(v, "button"))
            l->hint[0] = 0;
        else if (attr(t, n, "aria-label", v, sizeof v) || attr(t, n, "title", v, sizeof v) || attr(t, n, "value", v, sizeof v))
            l->hint[decode(v, strlen(v), BW_UTF8, false, l->hint, (int)sizeof l->hint - 1)] = 0;
        else
            bw_copy(l->hint, sizeof l->hint, "Go", -1);
    } else if (IS("textarea")) {
        add_input(l, t, n, "textarea", NULL);   /* (the reader puts its text in it) */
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
    } else if (IS("meta")) {
        if (!d->next[0] && attr(t, n, "http-equiv", v, sizeof v) && bw_eq(v, "refresh") && attr(t, n, "content", v, sizeof v))
            read_refresh(d, v);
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
        line_home(l);
    } else if (IS("ul") || IS("ol") || IS("menu") || IS("dir") || IS("dl")) {
        if (l->k.nlists) {
            bool dl = l->lists[l->k.nlists - 1] == -2;
            l->k.nlists--;
            if (!dl && !l->side) {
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
static void cell_el(struct lay *c, const char *name, const char *t, int n, int nth)
{
    struct who w;
    struct sty s;
    identify(&w, name, t, n, nth);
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
    uint8_t lines;              /* the sides that line is at */
    uint32_t bg;
    int fill, frame, run, run_end, anchor, anchor_end;
    int32_t h;
    int32_t top;                /* (cell n of a table: row n's top) */
    /* columns and floats: */
    bool item, text;            /* an element; words between elements */
    bool ml_auto, mr_auto;
    uint8_t self;               /* PUT_: where in its row (or, one below the other, across) */
    int grow, shrink, base, least, w, x, nth;
    int mt, mb;                 /* above and below it */
    struct mark prev;           /* the element before it */
    int prev_nth;
    int own_fill, own_frame;
    bool picture, loose;        /* loose: placed freely on the page, if that were done here */
};
static struct cell cells[BW_MAX_CELLS];
static int ncells;

static void read_html(struct lay *l, const char *h, size_t i, size_t n);

/* How narrow and how wide the cells and columns met so far want to be:
 * asked for again each time what they are in is laid out. */
#define MAX_KNOWN 8192
static struct { uint32_t key, end; int min, max; } known[MAX_KNOWN];

static void read_cell(struct lay *l, struct lay *c, const struct cell *q, const char *h, int left, int right, int32_t y)
{
    *c = *l;
    c->k.left = c->x = left;
    c->k.right = right > left + 10 ? right : left + 10;
    c->y = y;
    c->line_start = l->d->nruns;
    c->space = c->started = c->pre_start = c->side = c->item = false;
    c->gap = c->cells = c->nfl = c->floats = c->fl_wide = c->k.trail = 0;
    c->own_fill = c->own_frame = -1;
    c->wrapped = q->col ? BW_CELL : BW_APART;
    c->nest = l->nest + 1;
    c->min = c->max = 0;
    if (q->item || q->text) {
        struct who prev;
        c->base = c->nels;
        c->item = q->item;
        c->item_nth = q->nth;
        c->item_prev = NULL;
        if (q->item && q->prev.name[0]) {
            identify(&prev, q->prev.name, q->prev.t, q->prev.n, q->prev_nth);
            c->item_prev = &prev;
        }
        if (q->picture) {                       /* (it has no box to keep these in) */
            c->k.left = c->x = left + q->pad;
            c->k.right -= q->pad;
        }
        read_html(c, h, q->a, q->b);
        c->item_prev = NULL;
    } else {
        c->k.uline = c->k.mono = c->k.pre = c->k.head = c->k.nlists = c->button = 0;
        c->link = -1;
        c->k.link_rgb = false;
        if (q->part_t)
            cell_el(c, q->part, q->part_t, q->part_n, 0);
        if (q->row_t)
            cell_el(c, "tr", q->row_t, q->row_n, q->row + 1);
        c->k.bold = q->th;
        cell_el(c, q->th ? "th" : "td", q->t, q->tn, q->col + 1);
        c->base = c->nels;
        c->k.center = q->center;
        c->k.ralign = q->right;
        if (q->has_bg)
            c->k.bg = q->bg;
        c->form = q->form >= 0 ? q->form : l->form;
        read_html(c, h, q->a, q->b);
    }
    if (c->button)
        end_button(c);
    if (!line_empty(c))
        end_line(c);
    while (c->nels > c->base)
        el_end(c);
    if (c->nfl)
        c->y = floats_end(c, 3, 0);
    if (q->item || q->text)
        while (c->nels > l->nels)
            el_end(c);
}

static void measure_cell(struct lay *l, struct cell *q, const char *h)
{
    struct bw_doc *d = l->d;
    uint32_t pool_n = d->pool_n, key = (uint32_t)q->a << 1 | (q->item || q->text), at = key * 2654435761u % MAX_KNOWN;
    if (known[at].key != key + 1 || known[at].end != q->b) {
        int nruns = d->nruns, nlinks = d->nlinks, ninputs = d->ninputs, nforms = d->nforms, nanchors = d->nanchors, nimages = d->nimages;
        struct lay c, from = *l;
        struct bw_form form = l->form >= 0 ? d->forms[l->form] : (struct bw_form){ 0 };
        from.measuring = true;
        read_cell(&from, &c, q, h, 0, 20000, 0);
        c.max = c.max > c.fl_wide ? c.max : c.fl_wide;
        known[at].key = key + 1;
        known[at].end = (uint32_t)q->b;
        known[at].min = c.min;
        known[at].max = c.max > c.min ? c.max : c.min;
        if (l->form >= 0)
            d->forms[l->form] = form;
        d->pool_n = pool_n;
        d->nruns = nruns;
        d->nlinks = nlinks;
        d->ninputs = ninputs;
        d->nforms = nforms;
        d->nanchors = nanchors;
        d->nimages = nimages;
        d->truncated = false;
    }
    q->min = known[at].min;
    q->max = known[at].max;
    if (q->nowrap)
        q->min = q->max;
}

/* As find_end, for an item: <li> and the like may end without an end tag,
 * where the next one begins. */
static size_t item_end(const char *h, size_t n, size_t i, const char *name, size_t *next)
{
    bool li = bw_eq(name, "li"), term = bw_eq(name, "dt") || bw_eq(name, "dd");
    if (!li && !term)
        return find_end(h, n, i, name, next);
    struct mark m;
    for (int lists = 0; i < n;) {
        if (h[i] != '<') {
            i++;
            continue;
        }
        read_mark(h, n, i, &m);
        bool list = bw_eq(m.name, "ul") || bw_eq(m.name, "ol") || bw_eq(m.name, "dl") || bw_eq(m.name, "menu");
        bool one = li ? bw_eq(m.name, "li") : bw_eq(m.name, "dt") || bw_eq(m.name, "dd");
        if (m.kind >= M_OPEN && !lists && (one || (list && m.kind == M_CLOSE))) {
            *next = m.kind == M_CLOSE && one ? m.next : i;
            return i;
        }
        if (m.kind >= M_OPEN && list)
            lists += m.kind == M_OPEN ? 1 : -1;
        i = m.kind == M_OPEN && is_raw(m.name) ? raw_end(h, n, m.next, m.name) : m.next;
    }
    *next = n;
    return n;
}

static bool goes_free(const struct sty *s);
static void add_loose(struct lay *l, const struct mark *m, const struct sty *s, const char *h, size_t at, size_t end, int nth);
static int nloose;

/* ---- things side by side ----
 * What flex rows, grids and floats have in them is read like the cells of
 * a table: measured first, then laid out in the width it gets. */

/* The style's part of an item: h[at..] is the element m, its style s. */
static void item_of(struct lay *l, struct cell *q, const struct mark *m, const struct sty *s, size_t at, size_t end)
{
    int room = l->measuring ? 0 : l->k.right - l->k.left;
    memset(q, 0, sizeof *q);
    q->item = true;
    q->a = at;
    q->b = end;
    q->form = q->own_fill = q->own_frame = -1;
    q->cols = q->rows = 1;
    q->shrink = HAS(s, C_SHRINK) ? s->v[C_SHRINK] : 100;
    q->grow = HAS(s, C_GROW) ? s->v[C_GROW] : 0;
    q->grow = q->grow > 100000 ? 100000 : q->grow;
    q->self = HAS(s, C_SELF) ? (uint8_t)(s->v[C_SELF] + 1) : 0;         /* 0: as the row says */
    q->picture = bw_eq(m->name, "img") || bw_eq(m->name, "svg");
    q->loose = HAS(s, C_POS) && goes_free(s);
    q->ml_auto = HAS(s, C_ML) && LEN_UNIT(s->v[C_ML]) == U_AUTO;
    q->mr_auto = HAS(s, C_MR) && LEN_UNIT(s->v[C_MR]) == U_AUTO;
    int sides = side_px(l, s, C_ML) + side_px(l, s, C_MR), in = HAS(s, C_BOX) && s->v[C_BOX] ? 0 : side_px(l, s, C_PL) + side_px(l, s, C_PR);
    q->base = -1;
    q->fixed = 0;
    for (int i = 0; i < 2 && q->base < 0; i++) {
        enum prop p = i ? C_WIDTH : C_BASIS;
        if (HAS(s, p) && LEN_UNIT(s->v[p]) != U_AUTO && (room || LEN_UNIT(s->v[p]) < U_PCT)) {
            q->base = css_px(s->v[p], l->k.px, room);
            q->base += q->base || i ? sides + in : sides;
        }
    }
    if (HAS(s, C_MAXW) && LEN_UNIT(s->v[C_MAXW]) != U_AUTO && (room || LEN_UNIT(s->v[C_MAXW]) < U_PCT))
        q->fixed = css_px(s->v[C_MAXW], l->k.px, room) + sides + in;    /* (at most) */
    q->least = HAS(s, C_MINW) && (room || LEN_UNIT(s->v[C_MINW]) < U_PCT) ? css_px(s->v[C_MINW], l->k.px, room) : -1;
    if (q->least > 0)
        q->least += sides + in;
    if (q->least < 0 && HAS(s, C_OVER) && s->v[C_OVER])
        q->least = 0;
    q->mt = side_px(l, s, C_MT);
    q->mb = side_px(l, s, C_MB);
    if (q->picture) {
        q->pad = sides / 2;
        bool pct;
        const struct sty *was = l->st;
        l->st = s;
        int w = size_attr(l, m->t, m->n, "width", C_WIDTH, &pct);
        l->st = was;
        if (pct && room)
            q->base = room * w / 100 + sides;
    }
}

/* Lay the item out at x, y: its height. */
static int32_t put_item(struct lay *l, struct cell *q, const char *h, int x, int w, int32_t y)
{
    struct lay c;
    struct bw_doc *d = l->d;
    q->run = d->nruns;
    q->anchor = d->nanchors;
    read_cell(l, &c, q, h, x, x + w, y + q->mt);
    q->run_end = d->nruns;
    q->anchor_end = d->nanchors;
    q->own_fill = c.own_fill;
    q->own_frame = c.own_frame;
    if (l->form < 0 && c.form >= 0 && !q->item)
        l->form = c.form;
    l->low = MAX(l->low, c.low);
    return c.y + q->mb - y;
}

static void move_item(struct lay *l, const struct cell *q, int32_t dy)
{
    for (int j = q->run; j < q->run_end; j++)
        l->d->runs[j].y += dy;
    for (int j = q->anchor; j < q->anchor_end; j++)
        l->d->anchors[j].y += dy;
}

/* A float: the element at `at`, which goes to the side with the text round
 * it. */
static void add_float(struct lay *l, const struct mark *m, const struct sty *s, const char *h, size_t at, size_t end, bool right, int nth)
{
    struct bw_doc *d = l->d;
    if (ncells >= BW_MAX_CELLS)
        return;
    struct cell *q = &cells[ncells++];
    struct who was = l->nels ? els[l->nels - 1].prev : no_prev;
    item_of(l, q, m, s, at, end);
    q->nth = nth;
    measure_cell(l, q, h);
    q->min += 2 * q->pad;
    q->max += 2 * q->pad;
    int w = q->base >= 0 ? q->base : q->max;
    w = q->fixed && w > q->fixed ? q->fixed : w;
    if (l->measuring) {
        l->fl_wide += w;
        int least = l->k.left + (q->base >= 0 ? q->base : q->min) + l->k.trail;
        l->min = least > l->min ? least : l->min;
        ncells--;
        return;
    }
    int full = l->k.right - l->k.left;
    if (line_empty(l))
        place_gap(l);
    if (q->base < 0 && w > full)
        w = q->min > full ? q->min : full;
    w = w > full ? full : w < 1 ? 1 : w;
    if (l->nfl >= MAX_FLOATS) {                 /* forget those that are past */
        int k = 0;
        for (int i = 0; i < l->nfl; i++)
            if (l->fl[i].bottom > l->y)
                l->fl[k++] = l->fl[i];
        l->nfl = k;
        if (k >= MAX_FLOATS) {
            if (!line_empty(l))
                end_line(l);
            l->y = floats_end(l, 3, 0);
            l->nfl = 0;
        }
    }
    int32_t y = l->y, b;
    if (!line_empty(l) && l->x + w > RIGHT(l)) {        /* below the line it was met in */
        int a, ds;
        d->metrics(d->ctx, cur_style(l), &a, &ds);
        y += a + ds + LEADING;
    }
    for (int i = 0; i < l->nfl; i++)            /* not above the ones before it */
        y = l->fl[i].top > y ? l->fl[i].top : y;
    while (right_at(l, y) - left_at(l, y) < w && (b = next_bottom(l, y)) > y)
        y = b;
    int x = right ? right_at(l, y) - w : left_at(l, y), line = d->nruns - l->line_start;
    if (line > 60) {
        end_line(l);
        line = 0;
    }
    struct bw_run held[60];                     /* the line that is being filled comes after it */
    memcpy(held, &d->runs[d->nruns - line], sizeof held[0] * (size_t)line);
    int from = d->nruns - line;
    d->nruns = from;
    int32_t tall = put_item(l, q, h, x, w, y);
    if (d->nruns + line > d->runs_cap)
        d->truncated = true;
    else
        memcpy(&d->runs[d->nruns], held, sizeof held[0] * (size_t)line), d->nruns += line;
    l->line_start = d->nruns - line;
    for (int k = 0; k < l->nels; k++)
        if (els[k].pill >= from)
            els[k].pill = -1;
    if (l->nels)
        els[l->nels - 1].prev = was;
    if (tall > 0 && w > 1) {
        l->fl[l->nfl++] = (struct flo){ y, y + tall, right ? x : x + w, l->floats++, right };
        l->started = true;
        if (d->width < x + w)
            d->width = x + w;
        if (line_empty(l))
            line_home(l);
    }
    ncells--;
}

/* ---- things placed freely on the page (position: absolute) ---- */
static bool goes_free(const struct sty *s)
{
    int p = s->v[C_POS];
    /* (what keeps to the window's foot stays where it was met: it would be in the way) */
    return p == POS_LOOSE || (p == POS_FIXED && HAS(s, C_TOP) && LEN_UNIT(s->v[C_TOP]) != U_AUTO);
}

/* Those whose place depends on how tall what they are in turns out to be. */
#define MAX_LOOSE 300
static struct loose { int el, run, run_end, anchor, anchor_end, fill, frame, em; bool picture, fills; int32_t top, bottom, tall, y; int part; } loose[MAX_LOOSE];
static int nloose;

static void place_loose(struct lay *l, int el, int32_t tall)
{
    struct bw_doc *d = l->d;
    while (nloose && loose[nloose - 1].el >= el) {
        const struct loose *q = &loose[--nloose];
        int32_t dy = 0;
        bool top = LEN_UNIT(q->top) != U_AUTO, foot = LEN_UNIT(q->bottom) != U_AUTO;
        if (top)
            dy = css_px(q->top, q->em, tall);
        else if (foot)
            dy = tall - css_px(q->bottom, q->em, tall) - q->tall;
        int32_t full = tall - (top ? css_px(q->top, q->em, tall) : 0) - (foot ? css_px(q->bottom, q->em, tall) : 0);
        if (q->part && full > 0)
            full = full * q->part / 100;
        for (int i = q->run; i < q->run_end && i < d->nruns; i++) {
            d->runs[i].y += dy;
            if (q->fills && full > 0 && (i == q->fill || i == q->frame || (q->picture && d->runs[i].kind == BW_IMAGE)))
                d->runs[i].h = full;
        }
        for (int i = q->anchor; i < q->anchor_end && i < d->nanchors; i++)
            d->anchors[i].y += dy;
        if (el < 0)
            l->low = MAX(l->low, q->y + dy + q->tall);
    }
}

static void add_loose(struct lay *l, const struct mark *m, const struct sty *s, const char *h, size_t at, size_t end, int nth)
{
    struct bw_doc *d = l->d;
    if (ncells >= BW_MAX_CELLS || l->measuring || l->nest >= BW_MAX_NEST || d->truncated)
        return;
    int k = l->nels - 1;
    while (k >= 0 && !(els[k].placed && s->v[C_POS] != POS_FIXED))
        k--;
    int x0 = k >= 0 ? els[k].px0 : 0, x1 = k >= 0 ? els[k].px1 : l->page_w, whole = MAX(x1 - x0, 1), em = l->k.px;
    int32_t y0 = k >= 0 ? els[k].top : 0;
#define GIVEN(p) (HAS(s, p) && LEN_UNIT(s->v[p]) != U_AUTO)
    bool left = GIVEN(C_LEFT), right = GIVEN(C_RIGHT), top = GIVEN(C_TOP), foot = GIVEN(C_BOTTOM);
    int from = left ? css_px(s->v[C_LEFT], em, whole) : 0, to = right ? css_px(s->v[C_RIGHT], em, whole) : 0;
    struct cell *q = &cells[ncells++];
    struct who was = l->nels ? els[l->nels - 1].prev : no_prev;
    int kl = l->k.left, kr = l->k.right;
    l->k.left = x0, l->k.right = x1;            /* (widths are parts of what it is placed in) */
    item_of(l, q, m, s, at, end);
    l->k.left = kl, l->k.right = kr;
    q->nth = nth;
    measure_cell(l, q, h);
    q->min += 2 * q->pad;
    q->max += 2 * q->pad;
    int room = whole - from - to, w = q->base > 0 ? q->base : left && right && !q->picture ? room : MIN(q->max, MAX(room, q->min));
    w = q->fixed && w > q->fixed ? q->fixed : w;
    w = MAX(MIN(w, 4000), 1);
    int x = left ? x0 + from : right ? x1 - to - w : line_empty(l) ? LEFT(l) : l->x;
    if (left && right && q->ml_auto && q->mr_auto)
        x = x0 + from + (room - w) / 2;
    if (HAS(s, C_MOVEX))
        x += css_px(s->v[C_MOVEX], em, w);
    if (line_empty(l) && !top && !foot)
        place_gap(l);
    int32_t y = top || foot ? y0 : l->y;
    struct bw_run held[60];                     /* the line that is being filled comes after it */
    int line = d->nruns - l->line_start, width = d->width, floats = l->floats;
    if (line > 60) {
        end_line(l);
        line = 0;
    }
    memcpy(held, &d->runs[d->nruns - line], sizeof held[0] * (size_t)line);
    int first = d->nruns - line;
    d->nruns = first;
    l->free = true;
    int32_t tall = put_item(l, q, h, x, w, y);
    l->free = false;
    bool own = HAS(s, C_HEIGHT) && LEN_UNIT(s->v[C_HEIGHT]) == U_PCT && LEN_VALUE(s->v[C_HEIGHT]) > 0, fills = own || (top && foot && !GIVEN(C_HEIGHT));
    int32_t dy = HAS(s, C_MOVEY) ? css_px(s->v[C_MOVEY], em, tall) : 0;
    if (dy)
        move_item(l, q, dy);
    if ((top || foot || fills) && nloose < MAX_LOOSE) {
        loose[nloose++] = (struct loose){ k, q->run, q->run_end, q->anchor, q->anchor_end, q->own_fill, q->own_frame, em, q->picture, fills,
                                          top ? s->v[C_TOP] : LEN(0, U_AUTO), foot ? s->v[C_BOTTOM] : LEN(0, U_AUTO), tall, y + dy,
                                          own ? (int)MIN(LEN_VALUE(s->v[C_HEIGHT]) / 100, 1000) : 0 };
    }
#undef GIVEN
    d->width = width;
    l->floats = floats;
    if (k >= 0 && !els[k].holds && x < l->page_w && x + w > 0 && top && LEN_UNIT(s->v[C_TOP]) != U_PCT)
        l->low = MAX(l->low, y + dy + css_px(s->v[C_TOP], em, 0) + tall);
    if (d->nruns + line > d->runs_cap)
        d->truncated = true;
    else
        memcpy(&d->runs[d->nruns], held, sizeof held[0] * (size_t)line), d->nruns += line;
    l->line_start = d->nruns - line;
    for (int i = 0; i < l->nels; i++)
        if (els[i].pill >= first)
            els[i].pill += l->line_start - first;
    if (l->nels)
        els[l->nels - 1].prev = was;
    ncells--;
}

/* One of the words of a grid's columns: "200px", "1fr", "minmax(0, 2fr)". */
struct track { int fixed, fr, least, w, min, max; bool snug; };         /* fixed: -1: as wide as what is in it; fr in hundredths */

static void one_track(const struct lay *l, const char *s, int n, int room, struct track *t)
{
    int v, k = css_number(s, n, &v);
    int32_t len;
    memset(t, 0, sizeof *t);
    t->fixed = t->least = -1;
    if (bw_starts(s, (size_t)n, "minmax(") || bw_starts(s, (size_t)n, "fit-content(")) {
        int a = 7, c = 7, deep = 0;
        while (c < n - 1 && (s[c] != ',' || deep))
            deep += s[c] == '(' ? 1 : s[c] == ')' ? -1 : 0, c++;
        if (c >= n - 1)
            return;
        int b = c + 1, e = n - 1, ae = c;
        while (b < e && bw_space(s[b]))
            b++;
        while (ae > a && bw_space(s[ae - 1]))
            ae--;
        struct track low;
        one_track(l, s + b, e - b, room, t);
        one_track(l, s + a, ae - a, room, &low);
        t->least = low.fixed;
        if (t->fixed >= 0 && low.fixed < 0)
            t->least = -1;
        if (t->fixed >= 0 && low.fixed >= 0 && t->fixed < low.fixed)
            t->fixed = low.fixed;
    } else if (k && css_is(s + k, n - k, "fr")) {
        t->fr = v > 0 ? v : 1;
    } else if (css_is(s, n, "min-content")) {
        t->snug = true;
    } else if (css_length(s, n, &len) && LEN_UNIT(len) != U_AUTO && (room || LEN_UNIT(len) < U_PCT)) {
        t->fixed = css_px(len, l->k.px, room);
        t->fixed = t->fixed < 0 ? 0 : t->fixed;
    }
}

/* All of them, repeat() too: how many. */
#define MAX_TRACKS 24
static int read_tracks(const struct lay *l, const char *s, int n, int room, int gap, int items, struct track *t, int most)
{
    int got = 0;
    for (int i = 0, k; got < most && (k = css_word(s, n, &i)) > 0;) {
        const char *w = s + i - k;
        if (w[0] == '[' || w[0] == '/')
            continue;
        if (!bw_starts(w, (size_t)k, "repeat(")) {
            one_track(l, w, k, room, &t[got++]);
            continue;
        }
        int a = 7, c, times, v;
        while (a < k && bw_space(w[a]))
            a++;
        for (c = a; c < k && w[c] != ','; c++)
            ;
        if (c >= k)
            return 0;
        struct track in[8];
        int each = most - got > 8 ? 8 : most - got, sum = 0;
        each = read_tracks(l, w + c + 1, k - c - 2, room, gap, items, in, each);
        if (!each)
            return 0;
        if (css_number(w + a, c - a, &v)) {
            times = v / 100;
        } else {                                /* auto-fill, auto-fit: as many as there is room for */
            for (int j = 0; j < each; j++)
                sum += (in[j].least > in[j].fixed ? in[j].least : in[j].fixed) + gap;
            times = sum > 0 && room ? (room + gap) / sum : items;
            if (bw_starts(w + a, (size_t)(c - a), "auto-fit") && times * each > items)
                times = (items + each - 1) / each;
        }
        times = times < 1 ? 1 : times;
        for (int j = 0; j < times * each && got < most; j++)
            t[got++] = in[j % each];
    }
    return got;
}

/* Where "2 / span 3" puts something along one way: *at from 0 (-1: anywhere), *of. */
static void grid_line(const char *s, int count, int *at, int *of)
{
    int n = (int)strlen(s), v, from = 0, to = 0, span = 0;
    bool second = false;
    for (int i = 0, k; (k = css_word(s, n, &i)) > 0;) {
        const char *w = s + i - k;
        int cut = 1;
        while (cut < k && w[cut] != '/' && w[0] != '/')
            cut++;
        if (cut < k)                            /* "1/3": the rest again */
            i -= k - cut, k = cut;
        if (w[0] == '/')
            second = true;
        else if (css_is(w, k, "span"))
            span = 1;
        else if (css_number(w, k, &v) == k) {
            if (span == 1)
                span = v / 100 + 1;             /* (one more, to tell it from the word) */
            else
                *(second ? &to : &from) = v / 100;
        }
    }
    span = span > 1 ? span - 1 : span;
    from = from < 0 ? count + 2 + from : from;
    to = to < 0 ? count + 2 + to : to;
    *of = to > from && from ? to - from : span ? span : 1;
    *at = from ? from - 1 : to && span ? to - span - 1 : -1;
    *of = *of > 1000 ? 1000 : *of < 1 ? 1 : *of;
}

/* Where the area `name` is in "'a a' 'b c'". */
static bool grid_area(const char *s, const char *name, int *row, int *col, int *rows, int *cols)
{
    int r = -1, c = 0, n = (int)strlen(name), r0 = -1, r1 = 0, c0 = 99, c1 = 0;
    char q = 0;
    while (n && bw_space(name[n - 1]))
        n--;
    for (int i = 0; s[i];) {
        if (!q) {
            if (s[i] == '\'' || s[i] == '"')
                q = s[i], r++, c = 0;
            i++;
        } else if (s[i] == q) {
            q = 0;
            i++;
        } else if (bw_space(s[i])) {
            i++;
        } else {
            int k = i;
            while (s[k] && s[k] != q && !bw_space(s[k]))
                k++;
            if (n && k - i == n && !memcmp(s + i, name, (size_t)n)) {
                r0 = r0 < 0 ? r : r0;
                r1 = r;
                c0 = c < c0 ? c : c0;
                c1 = c > c1 ? c : c1;
            }
            c++;
            i = k;
        }
    }
    if (r0 < 0 || c1 >= MAX_TRACKS) {
        *cols = c;                              /* (how many there are in the last row) */
        return false;
    }
    *row = r0, *col = c0, *rows = r1 - r0 + 1, *cols = c1 - c0 + 1;
    return true;
}

/* The widths in a row of n items that share `room`. */
static void share_row(struct cell *q, int n, int room)
{
    int64_t sum = 0, give = 0;
    for (int i = 0; i < n; i++) {
        q[i].w = q[i].base;
        sum += q[i].w;
        give += q[i].base > q[i].least && q[i].shrink ? q[i].base - q[i].least : 0;
    }
    if (sum > room) {
        int64_t over = sum - room;
        for (int i = 0; i < n; i++)
            if (give > 0 && q[i].base > q[i].least && q[i].shrink)
                q[i].w -= (int)((q[i].base - q[i].least) * (over < give ? over : give) / give);
        if (over > give) {                      /* still too much: everyone a little */
            sum -= give;
            for (int i = 0; i < n && sum > 0; i++)
                q[i].w = (int)((int64_t)q[i].w * room / sum);
        }
        return;
    }
    for (int round = 0; round < 4; round++) {
        int64_t grow = 0, left = room;
        for (int i = 0; i < n; i++) {
            bool can = q[i].grow && !(q[i].fixed && q[i].w >= q[i].fixed);
            grow += can ? q[i].grow : 0;
            left -= q[i].w;
        }
        if (!grow || left <= 0)
            return;
        /* those that begin at nothing get equal shares, not equal additions */
        for (int i = 0; i < n; i++)
            if (q[i].grow && !(q[i].fixed && q[i].w >= q[i].fixed)) {
                q[i].w += (int)(left * q[i].grow / grow);
                if (q[i].fixed && q[i].w > q[i].fixed)
                    q[i].w = q[i].fixed;
            }
    }
}

/* What h[a..b) has in it, side by side as the style s of the element round
 * it (the innermost one now) says. false: not done, it is to be laid out
 * one below the other. */
static bool columns(struct lay *l, const struct sty *s, const char *h, size_t a, size_t b)
{
    struct bw_doc *d = l->d;
    int base = ncells, n = 0, nth = 0, room = l->k.right - l->k.left;
    bool any = false, cellular = s->v[C_SHOW] == SHOW_TABLE, sized = cellular && HAS(s, C_WIDTH) && LEN_UNIT(s->v[C_WIDTH]) != U_AUTO;
    bool grid = s->v[C_SHOW] == SHOW_GRID, down = !grid && HAS(s, C_DIR) && s->v[C_DIR] == DIR_COLUMN;
    int cgap = HAS(s, C_COLGAP) ? side_px(l, s, C_COLGAP) : 0, rgap = HAS(s, C_ROWGAP) ? side_px(l, s, C_ROWGAP) : 0;
    int put = HAS(s, C_JUST) ? s->v[C_JUST] : PUT_STRETCH, across = HAS(s, C_ITEMS) ? s->v[C_ITEMS] : PUT_STRETCH;
    const char *areas = notes + (HAS(s, C_AREAS) ? s->v[C_AREAS] : 0), *cols = notes + (HAS(s, C_COLS) ? s->v[C_COLS] : 0);
    struct mark m, prev = { .kind = 0 };
    struct cell *q0 = &cells[base];
    for (size_t i = a; i < b;) {                /* list them */
        size_t at = i;
        if (ncells >= BW_MAX_CELLS - 1) {
            ncells = base;
            return false;
        }
        struct cell *q = &cells[ncells];
        if (h[i] != '<') {
            bool words = false;
            for (; i < b && h[i] != '<'; i++)
                words = words || !bw_space(h[i]);
            if (words) {
                memset(q, 0, sizeof *q);
                q->text = true;
                q->a = at;
                q->b = i;
                q->base = q->least = q->form = q->own_fill = q->own_frame = -1;
                q->cols = q->rows = 1;
                q->shrink = 100;
                ncells++;
            }
            continue;
        }
        read_mark(h, b, i, &m);
        i = m.next;
        if (m.kind != M_OPEN)
            continue;
        nth++;
        size_t next = i;
        if (is_raw(m.name)) {
            size_t e = raw_end(h, b, i, m.name);
            read_mark(h, b, e < b ? e : i - 1, &m);
            next = e < b ? m.next : b;
            if (!bw_starts(h + at + 1, b - at - 1, "textarea")) {
                i = next;
                continue;
            }
            read_mark(h, b, at, &m);
        } else if (!is_void(m.name)) {
            item_end(h, b, i, m.name, &next);
        }
        i = next;
        struct who who;
        struct sty st;
        identify(&who, m.name, m.t, m.n, nth);
        els[l->nels - 1].prev.tag = 0;
        if (prev.name[0])
            identify(&els[l->nels - 1].prev, prev.name, prev.t, prev.n, nth - 1);
        style_of(l, &who, m.t, m.n, &st);
        char kind[8];
        bool field = bw_eq(m.name, "input") && attr(m.t, m.n, "type", kind, sizeof kind) && bw_eq(kind, "hidden");
        any = any || (HAS(&st, C_SHOW) && st.v[C_SHOW] == SHOW_CELL);
        if (cellular && !any && (field || (HAS(&st, C_POS) && goes_free(&st)))) {       /* not a row of cells */
            ncells = base;
            return false;
        }
        if (field) {
            const struct sty *was = l->st;
            l->st = &no_style;
            if (!l->measuring)
                add_input(l, m.t, m.n, NULL, NULL);
            l->st = was;
        }
        if (field || bw_eq(m.name, "br") || bw_eq(m.name, "link") || bw_eq(m.name, "meta") || bw_eq(m.name, "template") || (bw_eq(m.name, "svg") && !d->inside) ||
            hidden(m.name, m.t, m.n, &st)) {
            prev = m;
            continue;
        }
        if (HAS(&st, C_POS) && goes_free(&st)) {
            l->space = false;
            add_loose(l, &m, &st, h, at, next, nth);
            prev = m;
            continue;
        }
        item_of(l, q, &m, &st, at, next);
        if (cellular) {
            q->grow = sized && !HAS(&st, C_WIDTH) ? 100 : 0;
            q->self = (uint8_t)((HAS(&st, C_VALIGN) && !st.v[C_VALIGN] ? PUT_CENTER : PUT_STRETCH) + 1);
        }
        if (bw_eq(m.name, "li") && !cellular && !grid && !down && !cgap && !HAS(s, C_COLGAP) && !HAS(&st, C_ML) && !HAS(&st, C_MR) && !HAS(&st, C_PL) && !HAS(&st, C_PR))
            cgap = 8;                           /* (what keeps them apart is something not known here) */
        q->nth = nth;
        q->prev = prev;
        q->prev_nth = nth - 1;
        prev = m;
        if (grid) {                             /* where it asks to be */
            const char *area = HAS(&st, C_AREA) ? notes + st.v[C_AREA] : "";
            int r = -1, c = -1, k = 0;
            q->row = q->col = -1;
            if (area[0] && areas[0] && grid_area(areas, area, &r, &c, &q->rows, &q->cols)) {
                q->row = r;
                q->col = c;
            } else {
                q->rows = q->cols = 1;
                if (HAS(&st, C_COLUMN)) {
                    struct track t[MAX_TRACKS];
                    k = cols[0] ? read_tracks(l, cols, (int)strlen(cols), l->measuring ? 0 : room, cgap, 1, t, MAX_TRACKS) : 1;
                    grid_line(notes + st.v[C_COLUMN], k, &q->col, &q->cols);
                    q->col = q->col >= MAX_TRACKS ? -1 : q->col;
                }
                if (HAS(&st, C_ROW))
                    grid_line(notes + st.v[C_ROW], 1, &q->row, &q->rows);
                q->row = q->row > 500 ? -1 : q->row;
            }
        }
        ncells++;
    }
    if (cellular && !any) {
        ncells = base;
        return false;
    }
    n = ncells - base;
    int drop = 0;
    for (int i = 0; i < n; i++) {               /* how wide they are; those with nothing in them go */
        struct cell q = q0[i];
        measure_cell(l, &q, h);
        q.min += 2 * q.pad;
        q.max += 2 * q.pad;
        if (!q.max && q.base <= 0 && (!grid || q.loose) && !(q.grow && !down)) {
            drop++;
            continue;
        }
        q.least = q.least < 0 ? q.min : q.least < q.min && q.least > 0 ? q.min : q.least;
        q.base = q.base < 0 ? q.max : q.base;
        if (q.fixed && q.base > q.fixed)
            q.base = q.fixed;
        q.least = q.fixed && q.least > q.fixed ? q.fixed : q.least;
        q.base = q.base < q.least ? q.least : q.base;
        q0[i - drop] = q;
    }
    ncells -= drop;
    n -= drop;
    if (!n) {
        ncells = base;
        return true;
    }
    int rows = 0;
    if (!grid && down) {                        /* one below the other */
        int lo = 0, hi = 0;
        for (int i = 0; i < n; i++) {
            struct cell *q = &q0[i];
            int how = q->self ? q->self - 1 : across;
            q->row = i;
            lo = q->least > lo ? q->least : lo;
            hi = q->base > hi && q->max < q->base ? q->base : q->max > hi ? q->max : hi;
            bool tight = (how != PUT_STRETCH && how != PUT_BETWEEN) || q->ml_auto || q->mr_auto || q->picture;
            q->w = tight ? (q->max < room ? q->max : room) : room;
            q->w = q->fixed && q->w > q->fixed ? q->fixed : q->w;
            int spare = room - q->w;
            q->x = (q->ml_auto && q->mr_auto) || (!q->ml_auto && !q->mr_auto && how == PUT_CENTER) ? spare / 2 : q->ml_auto || how == PUT_END ? spare : 0;
        }
        rows = n;
        cgap = 0;
        if (l->measuring) {
            l->min = MAX(l->min, l->k.left + lo + l->k.trail);
            l->max = MAX(l->max, l->k.left + MAX(hi, lo) + l->k.trail);
        }
    } else if (!grid) {                         /* rows */
        int64_t lo = 0, hi = 0, one = 0;
        for (int i = 0; i < n; i++)
            lo += q0[i].least, hi += q0[i].base, one = MAX(one, q0[i].least);
        lo += cgap * (n - 1);
        hi += cgap * (n - 1);
        bool wrap = (HAS(s, C_WRAP) && s->v[C_WRAP]) || lo > room;
        if (l->measuring) {
            l->min = MAX(l->min, l->k.left + (int)MIN(wrap ? one : lo, 20000) + l->k.trail);
            l->max = MAX(l->max, l->k.left + (int)MIN(hi, 20000) + l->k.trail);
        } else {
            for (int i = 0, j; i < n; i = j, rows++) {
                int64_t sum = 0;
                for (j = i; j < n; j++) {
                    int next = (int)MIN(q0[j].base, room) + (j > i ? cgap : 0);
                    if (wrap && j > i && sum + next > room)
                        break;
                    sum += next;
                }
                int cnt = j - i, space = room - cgap * (cnt - 1), used = 0, autos = 0, x = 0, more = 0;
                share_row(&q0[i], cnt, space);
                for (int k = i; k < j; k++) {
                    q0[k].row = rows;
                    q0[k].col = k - i;
                    used += q0[k].w;
                    autos += q0[k].ml_auto + q0[k].mr_auto;
                }
                int spare = MAX(space - used, 0);
                if (!autos)
                    x = put == PUT_CENTER ? spare / 2 : put == PUT_END ? spare : put == PUT_AROUND ? spare / (2 * cnt) : 0;
                more = autos ? 0 : put == PUT_BETWEEN && cnt > 1 ? spare / (cnt - 1) : put == PUT_AROUND ? spare / cnt : 0;
                bool back = HAS(s, C_DIR) && s->v[C_DIR] == DIR_BACK;
                for (int z = 0; z < cnt; z++) {
                    struct cell *q = &q0[back ? j - 1 - z : i + z];
                    x += q->ml_auto ? spare / autos : 0;
                    q->x = x;
                    x += q->w + cgap + more + (q->mr_auto ? spare / autos : 0);
                }
            }
        }
    } else {                                    /* a grid */
        struct track t[MAX_TRACKS];
        int nt = cols[0] ? read_tracks(l, cols, (int)strlen(cols), l->measuring ? 0 : room, cgap, n, t, MAX_TRACKS) : 0, wide = 0;
        for (int i = 0; i < n; i++)
            wide = MAX(wide, q0[i].col + q0[i].cols);
        if (!nt && areas[0]) {
            int x1, x2, x3;
            grid_area(areas, "", &x1, &x2, &x3, &wide);
        }
        wide = MIN(MAX(wide, 1), MAX_TRACKS);
        while (nt < wide) {
            memset(&t[nt], 0, sizeof t[0]);
            t[nt].fixed = t[nt].least = -1;
            nt++;
        }
        uint32_t taken[64] = { 0 };             /* the first rows' places */
        int at_row = 0, at_col = 0;
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < n; i++) {
                struct cell *q = &q0[i];
                bool placed = q->row >= 0 && q->col >= 0;
                if (placed != !pass)
                    continue;
                q->cols = q->cols > nt ? nt : q->cols;
                if (q->col + q->cols > nt)
                    q->col = nt - q->cols;
                if (pass) {
                    uint32_t bits = q->cols >= 32 ? ~0u : (1u << q->cols) - 1;
                    int r = q->row >= 0 ? q->row : at_row, c = q->col >= 0 ? q->col : q->row >= 0 ? 0 : at_col;
                    if (q->col >= 0 && q->row < 0 && c < at_col)
                        r++;
                    for (;;) {
                        if (c + q->cols > nt) {
                            c = q->col >= 0 ? q->col : 0;
                            r++;
                        }
                        if (r >= 64 || !(taken[r] >> c & bits))
                            break;
                        if (q->col >= 0)
                            r++;
                        else
                            c++;
                    }
                    if (q->row < 0)
                        at_row = r, at_col = c + q->cols;
                    q->row = r;
                    q->col = c;
                }
                for (int r = q->row; r < q->row + q->rows && r < 64; r++)
                    taken[r] |= (q->cols >= 32 ? ~0u : (1u << q->cols) - 1) << q->col;
                rows = MAX(rows, q->row + 1);
            }
        for (int i = 0; i < n; i++)
            q0[i].rows = q0[i].row + q0[i].rows > rows ? rows - q0[i].row : q0[i].rows;
        for (int pass = 1; pass < 3; pass++)    /* those in one column, then what the wider ones still need */
            for (int i = 0; i < n; i++) {
                const struct cell *q = &q0[i];
                if ((q->cols == 1) != (pass == 1))
                    continue;
                int lo = cgap * (q->cols - 1), hi = lo, open = 0;
                for (int c = q->col; c < q->col + q->cols; c++)
                    lo += t[c].min, hi += t[c].max, open += t[c].fixed < 0;
                for (int c = q->col; c < q->col + q->cols && open; c++)
                    if (t[c].fixed < 0) {
                        t[c].min += q->least > lo ? (q->least - lo) / open : 0;
                        t[c].max += q->base > hi ? (q->base - hi) / open : 0;
                    }
            }
        int64_t used = 0, fr = 0, give = 0, lo = 0, hi = 0;
        int space = room - cgap * (nt - 1), autos = 0;
        for (int c = 0; c < nt; c++) {
            struct track *k = &t[c];
            k->max = MAX(k->max, k->min);
            if (k->fixed >= 0)
                k->min = k->max = k->fixed;
            if (k->fr && k->least >= 0)
                k->min = k->least;
            if (k->snug)
                k->max = k->min;
            lo += k->min;
            hi += k->max;
            fr += k->fr;
            k->w = k->fr ? 0 : k->max;
            used += k->w;
            give += k->fr ? 0 : k->max - k->min;
            autos += !k->fr && k->fixed < 0 && !k->snug;
        }
        if (l->measuring) {
            l->min = MAX(l->min, l->k.left + (int)MIN(lo + cgap * (nt - 1), 20000) + l->k.trail);
            l->max = MAX(l->max, l->k.left + (int)MIN(hi + cgap * (nt - 1), 20000) + l->k.trail);
        } else {
            int64_t floor = 0;
            for (int c = 0; c < nt; c++)
                floor += t[c].fr ? t[c].min : 0;
            if (used + floor > space && give > 0) {
                int64_t over = MIN(used + floor - space, give);
                for (int c = 0; c < nt; c++)
                    if (!t[c].fr)
                        t[c].w -= (int)((t[c].max - t[c].min) * over / give);
                used -= over;
            }
            bool set[MAX_TRACKS] = { false };
            int64_t left = MAX(space - used, 0);
            for (int again = 1; again && fr;) {
                again = 0;
                for (int c = 0; c < nt; c++)
                    if (t[c].fr && !set[c] && left * t[c].fr / MAX(fr, 1) < t[c].min) {
                        set[c] = true;
                        t[c].w = t[c].min;
                        left = MAX(left - t[c].min, 0);
                        fr -= t[c].fr;
                        again = 1;
                        break;
                    }
            }
            for (int c = 0; c < nt; c++)
                if (t[c].fr && !set[c])
                    t[c].w = (int)(left * t[c].fr / MAX(fr, 1));
            int64_t sum = 0;
            for (int c = 0; c < nt; c++)
                sum += t[c].w;
            if (sum < space && autos && put == PUT_STRETCH)
                for (int c = 0; c < nt; c++)
                    if (!t[c].fr && t[c].fixed < 0 && !t[c].snug)
                        t[c].w += (int)((space - sum) / autos);
            if (sum > space && sum > 0)
                for (int c = 0; c < nt; c++)
                    t[c].w = (int)(t[c].w * (int64_t)MAX(space, nt) / sum);
            int x[MAX_TRACKS + 1], at = put == PUT_CENTER && sum < space ? (int)(space - sum) / 2 : 0;
            for (int c = 0; c < nt; c++)
                x[c] = at, at += t[c].w + cgap;
            x[nt] = at;
            for (int i = 0; i < n; i++) {
                struct cell *q = &q0[i];
                q->x = x[q->col];
                q->w = x[q->col + q->cols] - cgap - q->x;
                if (q->ml_auto && q->mr_auto && q->max < q->w)
                    q->x += (q->w - q->max) / 2, q->w = q->max;
            }
        }
    }
    if (l->measuring) {
        ncells = base;
        l->started = true;
        return true;
    }

    place_gap(l);
    int32_t y = l->y, began = y;
    const struct el *own = l->nels ? &els[l->nels - 1] : NULL;
    int full = own && own->least ? own->least - own->pads : 0;  /* as tall as it is to be */
    for (int r = 0; r < rows && !d->truncated; r++) {
        int32_t tall = 0;
        bool any = false;
        for (int i = 0; i < n && !d->truncated; i++) {
            struct cell *q = &q0[i];
            if (q->row != r)
                continue;
            any = true;
            q->top = y;
            q->h = put_item(l, q, h, l->k.left + q->x, MAX(q->w, 1), y);
            if (d->width < l->k.left + q->x + q->w)
                d->width = l->k.left + q->x + q->w;
        }
        if (rows == 1 && !down && full > tall)
            tall = full;
        for (int i = 0; i < n; i++)
            if (q0[i].row <= r && q0[i].row + q0[i].rows - 1 == r)
                tall = MAX(tall, q0[i].h - (y - q0[i].top)), any = true;
        for (int i = 0; i < n; i++) {
            struct cell *q = &q0[i];
            if (q->row > r || q->row + q->rows - 1 != r || down)
                continue;
            int32_t spare = y + tall - q->top - q->h;
            int how = q->self ? q->self - 1 : across;
            if (spare <= 0)
                continue;
            if (how == PUT_CENTER || how == PUT_END)
                move_item(l, q, how == PUT_CENTER ? spare / 2 : spare);
            else if (how == PUT_STRETCH)        /* only its background grows */
                for (int j = 0; j < 2; j++) {
                    int f = j ? q->own_frame : q->own_fill;
                    if (f >= q->run && f < q->run_end)
                        d->runs[f].h += spare;
                }
        }
        y += tall + (any && tall && r < rows - 1 ? rgap : 0);
    }
    if (full > y - began && down && (put == PUT_CENTER || put == PUT_END || (put == PUT_BETWEEN && n > 1))) {
        int32_t spare = full - (y - began);
        for (int i = 0; i < n; i++)
            move_item(l, &q0[i], put == PUT_CENTER ? spare / 2 : put == PUT_END ? spare : spare * i / (n - 1));
        y += spare;
    }
    ncells = base;
    l->y = y;
    l->line_start = d->nruns;
    l->space = false;
    l->started = true;
    l->gap = 0;
    line_home(l);
    return true;
}

static void aligns(const struct lay *l, const struct sty *st, const char *t, int n, struct cell *q)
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
    if (background_of(l, st, t, n, &c)) {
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
static __attribute__((noinline)) bool table(struct lay *l, const char *t, int tn, const char *h, size_t i, size_t n)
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
    aligns(l, ts, t, tn, &of_table);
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
            identify(&who, m.name, m.t, m.n, 0);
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
            aligns(l, &s, m.t, m.n, &of_row);
            of_part = of_row;
        } else if (tr) {
            if (open >= 0)
                cells[open].b = at;
            open = -1;
            fresh = true;
            of_row = of_table.part_t ? of_part : of_table;
            l->nels = part_depth;
            identify(&who, "tr", m.t, m.n, row + 2);
            style_of(l, &who, m.t, m.n, &s);
            aligns(l, &s, m.t, m.n, &of_row);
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
            identify(&who, m.name, m.t, m.n, col + 1);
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
            aligns(l, &s, m.t, m.n, q);
            q->t = m.t;
            q->tn = m.n;
            q->nowrap = has_attr(m.t, m.n, "nowrap") || (HAS(&s, C_WHITE) && s.v[C_WHITE] == WHITE_NOWRAP);
            q->pad = HAS(&s, C_PL) ? css_px(s.v[C_PL], l->k.px, 0) : -1;
            q->pad = q->pad > 40 ? 40 : q->pad;
            uint32_t edge = 0;
            q->edge = edge_of(l, &s, 0, &edge) || edge_of(l, &s, 1, &edge) || edge_of(l, &s, 2, &edge) ? (int32_t)edge : NO_COLOUR;
            q->lines = 0;
            for (int j = 0; j < 4; j++) {
                uint32_t own;
                q->lines |= (uint8_t)((edge_of(l, &s, j, &own) > 0) << j);
            }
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
                bool some = j && !border && q->lines != 15;     /* not all round: the one below it, or above */
                if (some && !(q->lines & 5))
                    continue;
                struct bw_run *r = new_run(l);
                if (!r)
                    break;
                r->kind = j && !some ? BW_FRAME : BW_FILL;
                r->h = some;
                r->rgb = j ? (q->edge == NO_COLOUR ? 0xa0a0a0 : (uint32_t)q->edge) : q->bg;
                r->x = cx[q->col];
                r->y = y;
                r->w = w;
                if (!some || q->lines & 4)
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
            if (q->frame >= 0 && d->runs[q->frame].kind == BW_FILL)
                d->runs[q->frame].y += full - 1;
            else if (q->frame >= 0)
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
    line_home(l);
    l->space = false;
    l->started = true;
    return true;
}

/* A sheet's text and, before it, the sheets it asks for with @import.
 * from: where it is, "": the page itself. */
static void take_sheet(struct lay *l, const char *css, size_t n, const char *from, int deep);

static void ask_sheet(struct lay *l, const char *href, int deep)
{
    struct bw_doc *d = l->d;
    const char *css;
    size_t len;
    if (!href[0] || d->nsheets >= BW_MAX_SHEETS)
        return;
    uint32_t at = pool_add(l, href, (int)strlen(href));
    if (d->truncated)
        return;
    d->sheets[d->nsheets++] = at;
    if (d->sheet && d->sheet(d->ctx, href, &css, &len))
        take_sheet(l, css, len, d->pool + at, deep);
}

static void take_sheet(struct lay *l, const char *css, size_t n, const char *from, int deep)
{
    for (size_t i = 0; i < n && deep < 4;) {    /* they come first, or not at all */
        if (bw_space(css[i])) {
            i++;
        } else if (bw_starts(css + i, n - i, "/*")) {
            for (i += 2; i < n && !(css[i] == '*' && i + 1 < n && css[i + 1] == '/'); i++)
                ;
            i += 2;
        } else if (css[i] == '@' && (bw_starts(css + i, n - i, "@import") || bw_starts(css + i, n - i, "@charset") || bw_starts(css + i, n - i, "@layer"))) {
            size_t a = i, e, h;
            char q = 0, href[BW_URL_MAX];
            for (e = i; e < n && (q || (css[e] != ';' && css[e] != '{')); e++)
                q = q ? (css[e] == q ? 0 : q) : css[e] == '"' || css[e] == '\'' ? css[e] : 0;
            if (e >= n || css[e] == '{')
                break;
            i = e + 1;
            if (!bw_starts(css + a, n - a, "@import"))
                continue;
            for (a += 7; a < e && (bw_space(css[a]) || css[a] == '(' || css[a] == '"' || css[a] == '\'' || bw_starts(css + a, e - a, "url(")); a++)
                a += bw_starts(css + a, e - a, "url(") ? 3 : 0;
            for (h = a; h < e && !bw_space(css[h]) && css[h] != ')' && css[h] != '"' && css[h] != '\''; h++)
                ;
            css_address(from, css + a, (int)(h - a), href, sizeof href);
            while (h < e && (css[h] == ')' || css[h] == '"' || css[h] == '\'' || bw_space(css[h])))
                h++;
            if (bw_starts(css + h, e - h, "layer"))
                for (h += 5; h < e && (css[h - 1] != ')' && !bw_space(css[h])); h++)
                    ;
            if (bw_starts(css + h, e - h, "supports") || css_media(css + h, (int)(e - h)))
                ask_sheet(l, href, deep + 1);
        } else {
            break;
        }
    }
    css_take(css, n, from);
}

/* The page's style sheets, in their order, before anything is laid out. */
static void read_sheets(struct lay *l, const char *h, size_t n, int width)
{
    struct bw_doc *d = l->d;
    struct mark m;
    css_begin(width);
    if (d->no_sheets)
        return;
    for (size_t i = 0; i < n && !d->truncated;) {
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
            if (style)
                take_sheet(l, h + i, e - i, "", 0);
            else if (attr(m.t, m.n, "rel", v, sizeof v) && css_has(v, (int)strlen(v), "stylesheet") && !css_has(v, (int)strlen(v), "alternate") &&
                     attr(m.t, m.n, "href", v, sizeof v))
                ask_sheet(l, v, 0);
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
        l->here = (uint32_t)i;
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
        if (!l->item)
            el_implied(l, m.name);
        struct who who;
        struct sty s;
        bool item = l->item;
        struct el *in = l->nels ? &els[l->nels - 1] : NULL;
        int nth = item ? l->item_nth : in ? ++in->kids : 0;
        if (item && in) {
            in->prev = l->item_prev ? *l->item_prev : no_prev;
            l->item_prev = NULL;
        }
        identify(&who, m.name, m.t, m.n, nth);
        style_of(l, &who, m.t, m.n, &s);
        if (in && is_void(m.name))
            in->prev = who;
        bool nothing = is_void(m.name), listed = bw_eq(m.name, "li");
        if (look && hidden(m.name, m.t, m.n, &s)) {
            if (nothing)
                continue;
            size_t next, e = find_end(h, n, i, m.name, &next);
            if (e < n) {
                i = next;
                if (in)
                    in->prev = who;
                continue;
            }
            look = false;
        }
        l->st = &s;
        int show = HAS(&s, C_SHOW) ? s.v[C_SHOW] : 0;
        bool page = bw_eq(m.name, "body") || bw_eq(m.name, "html");
        if (l->nfl && HAS(&s, C_CLEAR) && s.v[C_CLEAR]) {
            if (!line_empty(l))
                end_line(l);
            l->y = floats_end(l, s.v[C_CLEAR], 0);
            line_home(l);
        }
        if (!item && !l->skip && !l->button && !page && l->nest < BW_MAX_NEST && l->nels && HAS(&s, C_POS) && goes_free(&s) && !bw_eq(m.name, "input")) {
            size_t next = i, e = nothing || is_raw(m.name) ? i : item_end(h, n, i, m.name, &next);
            if (e < n || nothing) {
                add_loose(l, &m, &s, h, (size_t)(m.t - h) - strlen(m.name) - 1, next, nth);
                if (in)
                    in->prev = who;
                l->st = &no_style;
                i = next;
                continue;
            }
        }
        if (!item && !l->skip && !l->button && !page && l->nest < BW_MAX_NEST && l->nels) {
            /* to the side? (blocks of a given width that go in a line are much the same) */
            char v[8];
            int side = HAS(&s, C_FLOAT) ? s.v[C_FLOAT] : 0;
            if (!HAS(&s, C_FLOAT) && (bw_eq(m.name, "img") || bw_eq(m.name, "table")) && attr(m.t, m.n, "align", v, sizeof v))
                side = bw_eq(v, "left") ? 1 : bw_eq(v, "right") ? 2 : 0;
            if (!side && show == SHOW_INLINE && is_block(m.name) && HAS(&s, C_WIDTH) && LEN_UNIT(s.v[C_WIDTH]) != U_AUTO && !l->k.center)
                side = 1;
            if (side && !bw_eq(m.name, "input") && !bw_eq(m.name, "br")) {
                size_t next = i, e = nothing || is_raw(m.name) ? i : item_end(h, n, i, m.name, &next);
                if (e < n || nothing) {
                    add_float(l, &m, &s, h, (size_t)(m.t - h) - strlen(m.name) - 1, next, side == 2, nth);
                    if (in)
                        in->prev = who;
                    l->st = &no_style;
                    i = next;
                    continue;
                }
            }
        }
        if (bw_eq(m.name, "svg") && l->button) {    /* (its words aren't the button's) */
            size_t next, e = find_end(h, n, i, "svg", &next);
            if (e < n && !l->icon_end && d->inside)
                l->icon = (size_t)(m.t - h) - 4, l->icon_end = next;
            l->st = &no_style;
            i = next;
            continue;
        }
        if (bw_eq(m.name, "svg") && d->inside && !l->skip && !l->button) {
            size_t next, e = find_end(h, n, i, "svg", &next);
            l->item = false;
            if (show == SHOW_BLOCK)
                block(l, 0);
            if (e < n)
                add_drawing(l, m.t, m.n, h, (size_t)(m.t - h) - 4, next);
            if (show == SHOW_BLOCK)
                block(l, 0);
            l->st = &no_style;
            i = next;
            continue;
        }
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
            l->item = false;
            int was_left = l->k.left, was_right = l->k.right;
            if (l->nfl && !l->measuring) {      /* beside the floats if there is room, or below them */
                if (RIGHT(l) - LEFT(l) < (was_right - was_left) / 2)
                    l->y = floats_end(l, 3, 0);
                int left = LEFT(l), right = RIGHT(l);
                l->k.left = l->x = left;
                l->k.right = right;
            }
            bool on = el_push(l, &who, m.name), fits;
            el_look(l, m.name, m.t, m.n, &s);
            l->k.center = on ? els[l->nels - 1].was.center : l->k.center;       /* (that is for its cells) */
            l->k.ralign = on ? els[l->nels - 1].was.ralign : l->k.ralign;
            fits = table(l, m.t, m.n, h, i, e);
            if (on)
                el_end(l);
            l->k.left = was_left;
            l->k.right = was_right;
            if (line_empty(l))
                line_home(l);
            if (fits) {
                l->st = &no_style;
                block(l, 6);
                i = next;
                continue;
            }
        }
        /* beside the one before, or on its own though its kind isn't */
        int k = -1;
        bool drawn = bw_eq(m.name, "img") || bw_eq(m.name, "input") || bw_eq(m.name, "button") || bw_eq(m.name, "select") || bw_eq(m.name, "textarea") || bw_eq(m.name, "table");
        bool beside = (show == SHOW_ROW || show == SHOW_GRID || show == SHOW_TABLE) && !nothing && !drawn && !is_raw(m.name) && !l->skip && !l->button && l->nest < BW_MAX_NEST;
        bool side = !item && is_block(m.name) && (show == SHOW_INLINE || (listed && l->k.row));
        bool alone = !is_block(m.name) && (show == SHOW_BLOCK || beside || (item && !drawn)) && !l->skip && !page;
        if (alone)
            block(l, HAS(&s, C_MT) ? side_px(l, &s, C_MT) : 0);
        if (!nothing && el_push(l, &who, m.name)) {
            k = l->nels - 1;
            els[k].side = side;
            els[k].block = alone;
            els[k].item = item;
            if (HAS(&s, C_MB)) {
                els[k].gap = side_px(l, &s, C_MB);
                els[k].gap = els[k].gap > 50 ? 50 : els[k].gap;
            }
        }
        l->side = side;
        l->edge_gap = HAS(&s, C_MT) ? side_px(l, &s, C_MT) : -1;
        l->edge_gap = l->edge_gap > 50 ? 50 : l->edge_gap;
        open_tag(l, m.name, m.t, m.n);
        l->side = l->item = l->free = false;
        l->edge_gap = -1;
        if (k >= 0) {
            el_look(l, m.name, m.t, m.n, &s);
            if (bw_eq(m.name, "body") || bw_eq(m.name, "html")) {
                l->k.has_rgb = false;           /* (its colour is the page's) */
                uint32_t c;
                if (background_of(l, &s, "", 0, &c) && !l->nest)
                    d->bg = l->k.bg = c;
                if (HAS(&s, C_COLOUR))
                    l->text = (uint32_t)s.v[C_COLOUR];
            }
            l->k.row = (bw_eq(m.name, "ul") || bw_eq(m.name, "ol") || bw_eq(m.name, "menu")) && show == SHOW_ROW;
            if ((is_block(m.name) && !side) || alone || page)
                el_box(l, &els[k], m.name, &s);
            else if ((!side || show == SHOW_INLINE) && !l->skip && !drawn && !l->button)
                el_inline(l, &els[k], &s);
            if (beside && line_empty(l)) {
                size_t next, e = find_end(h, n, i, m.name, &next);
                int left = l->k.left, right = l->k.right;
                if (l->nfl && !l->measuring) {
                    if (RIGHT(l) - LEFT(l) < (right - left) / 2)
                        l->y = floats_end(l, 3, 0);
                    int a = LEFT(l), b = RIGHT(l);
                    l->k.left = a;
                    l->k.right = b;
                }
                if (columns(l, &s, h, i, e))
                    i = e;
                l->k.left = left;
                l->k.right = right;
                if (line_empty(l))
                    line_home(l);
            }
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
                    char *to = v;
                    bool lines = d->inputs[d->ninputs - 1].area;
                    if (v[0] == '\r' && v[1] == '\n')    /* (the line end after the tag doesn't count) */
                        v += 2;
                    else if (v[0] == '\n')
                        v++;
                    for (; *v; v++)
                        if (!(v[0] == '\r' && v[1] == '\n'))
                            *to++ = lines && (*v == '\n' || *v == '\r') ? '\n' : bw_space(*v) ? ' ' : *v;
                    *to = 0;
                }
            } else if (bw_eq(m.name, "title") || bw_eq(m.name, "xmp") || bw_eq(m.name, "plaintext")) {
                text_chunk(l, h + i, e - i);
            }
            i = e;
        }
    }
}

size_t bw_body_gap(const char *h, size_t n)
{
    static const char *const head[] = { "html", "head", "title", "style", "script", "meta", "link", "base", "noscript" };
    size_t at = n;
    bool sheets = false;
    struct mark m;
    for (size_t i = 0; i < n;) {
        if (h[i] != '<') {
            if (at == n && !bw_space(h[i]))
                at = i;
            i++;
            continue;
        }
        size_t was = i;
        read_mark(h, n, i, &m);
        i = m.next > i ? m.next : i + 1;
        if (m.kind < M_OPEN)
            continue;
        if (bw_eq(m.name, "body") || bw_eq(m.name, "frameset"))
            return n;
        sheets = sheets || bw_eq(m.name, "style") || bw_eq(m.name, "link");
        bool in_head = false;
        for (int k = 0; k < (int)(sizeof head / sizeof head[0]); k++)
            in_head = in_head || bw_eq(m.name, head[k]);
        if (!in_head && at == n)
            at = was;
        if (m.kind == M_OPEN && is_raw(m.name))
            i = raw_end(h, n, i, m.name);
    }
    return sheets ? at : n;
}

void bw_layout(struct bw_doc *d, const char *h, size_t n, enum bw_charset cs, bool plain, int width)
{
    d->pool_n = 1;              /* offset 0 is "" */
    if (d->pool_cap)
        d->pool[0] = 0;
    d->nruns = d->nlinks = d->ninputs = d->nforms = d->nanchors = d->nimages = d->nsheets = d->nboxes = 0;
    d->layers = 0;
    css_tall = d->tall > 200 ? d->tall : 700;
    d->title[0] = d->base[0] = d->next[0] = 0;
    d->width = d->height = 0;
    d->truncated = false;
    d->bg = 0xffffff;
    ncells = 0;
    memset(known, 0, sizeof known);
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
    l->k.layer = 1;
    l->k.solid = 100;
    l->page_w = width;
    l->page_fill = -1;
    l->btn_box = -1;
    l->html = h;
    nloose = 0;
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
        el_push(l, &no_prev, "");               /* what is round the page: it ends with it */
        l->base = l->nels;
        read_html(l, h, 0, n);
    }
    if (l->button)
        end_button(l);
    if (!line_empty(l))
        end_line(l);
    while (l->nels)
        el_end(l);
    if (l->nfl)
        l->y = floats_end(l, 3, 0);
    for (int i = 0; d->truncated && i < d->nruns; i++)
        l->y = MAX(l->y, d->runs[i].y + (is_text(&d->runs[i]) ? 0 : d->runs[i].h));
    place_loose(l, -1, MIN(l->y, css_tall));
    d->height = MAX(l->y, l->low) + (l->y < l->low ? 0 : 16);
    if (l->page_fill >= 0)
        d->runs[l->page_fill].h = MAX(d->height, css_tall);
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
    for (int layer = 7; layer >= 0; layer--) {  /* what is in front first */
        bool box = false;
        if (!(d->layers >> layer & 1))
            continue;
        for (int i = 0; i < d->nruns; i++) {
            const struct bw_run *r = &d->runs[i];
            int32_t top, bottom;
            if (r->layer != layer || x < r->x || x >= r->x + r->w)
                continue;
            if (r->kind == BW_FILL || r->kind == BW_FRAME) {
                box = box || (r->kind == BW_FILL && y >= r->y && y < r->y + r->h);
                continue;
            }
            run_box(d, r, &top, &bottom);
            if (y >= top && y < bottom)
                return i;
        }
        if (box && layer > 2)
            return -1;                          /* (it covers what is behind it) */
    }
    for (int i = 0; i < d->nruns; i++) {        /* boxes to tick are small: near is good enough */
        const struct bw_run *r = &d->runs[i];
        if (r->kind == BW_CHECK && x >= r->x - 5 && x < r->x + r->w + 5 && y >= r->y - 5 && y < r->y + r->h + 5)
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
