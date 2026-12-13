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

enum {
    CSS_COLOR = 1u << 0, CSS_SIZE = 1u << 1, CSS_FAMILY = 1u << 2,
    CSS_BOLD = 1u << 3, CSS_ITALIC = 1u << 4, CSS_ULINE = 1u << 5,
    CSS_CENTER = 1u << 6, CSS_DISPLAY = 1u << 7
};

struct css_style {
    uint16_t set;
    int8_t color, size, family, bold, italic, uline, center, display_none;
};

struct css_frame {
    char tag[16];
    struct css_style previous;
    int previous_hidden;
};

struct css_rule {
    char selector[64];
    struct css_style style;
    uint8_t specificity;
};

#define CSS_RULES_MAX 64
#define CSS_STACK_MAX 64
static struct css_rule css_rules[CSS_RULES_MAX];
static int css_rule_count;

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
    int button;                 /* in <button>: its label is being collected */
    char label[64];
    int label_n;
    struct css_style css;
    struct css_frame css_stack[CSS_STACK_MAX];
    int css_depth, css_overflow, css_hidden;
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
    if (l->css.set & CSS_FAMILY)
        fam = l->css.family;
    if (l->css.set & CSS_SIZE)
        size = l->css.size;
    if (size < SIZE_9)
        size = SIZE_9;
    if (size > SIZE_24)
        size = SIZE_24;
    int is_bold = l->css.set & CSS_BOLD ? l->css.bold : (l->bold || l->head);
    int is_italic = l->css.set & CSS_ITALIC ? l->css.italic : l->italic;
    int is_uline = l->css.set & CSS_ULINE ? l->css.uline : l->uline;
    int face = (is_bold ? BW_BOLD : 0) | (is_italic ? BW_ITALIC : 0) |
               (is_uline || l->link >= 0 ? BW_ULINE : 0);
    return BW_STYLE(fam, size, face);
}

static int cur_colour(const struct lay *l)
{
    if (l->link >= 0)
        return BW_LINK;
    if (l->grey)
        return BW_GREY;
    return l->css.set & CSS_COLOR ? l->css.color : BW_BLACK;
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
    return r;
}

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
        if (r->kind == BW_TEXT || r->kind == BW_BULLET) {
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
    int centered = l->css.set & CSS_CENTER ? l->css.center : l->center;
    int shift = centered && any ? (l->right - (int)maxx) / 2 : 0;
    if (shift < 0)
        shift = 0;
    for (int i = l->line_start; i < d->nruns; i++) {
        struct bw_run *r = &d->runs[i];
        r->x += shift;
        if (r->kind == BW_TEXT || r->kind == BW_BULLET)
            r->y = l->y + asc;
        else if (r->kind == BW_RULE)
            r->y = l->y + (asc + desc) / 2;
        else
            r->y = l->y + asc - (r->h - 3);
        if (r->x + r->w > d->width)
            d->width = r->x + r->w;
    }
    l->y += asc + desc + LEADING;
    l->line_start = d->nruns;
    l->x = l->left;
    l->space = false;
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
        sw = 0;
    }
    /* a word too long for a line: cut it */
    while (line_empty(l) && !l->pre && ww > l->right - l->left && n > 1) {
        int fit = n - 1;
        while (fit > 1 && d->measure(d->ctx, st, w, fit) > l->right - l->left)
            fit--;
        add_word(l, w, fit);
        end_line(l);
        w += fit;
        n -= fit;
        ww = d->measure(d->ctx, st, w, n);
    }
    place_gap(l);
    /* join the last run when it has the same look and is on this line */
    struct bw_run *last = d->nruns > l->line_start ? &d->runs[d->nruns - 1] : NULL;
    if (last && last->kind == BW_TEXT && last->style == st && last->link == l->link &&
        last->colour == cur_colour(l) && last->text + last->len + 1 == d->pool_n && last->len + n + 1 < 60000 &&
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
    r->h = (int16_t)(a + ds);
    l->x += ww;
    l->space = false;
}

/* Text between tags, already in Mac Roman. */
static void add_text(struct lay *l, const char *s, int n)
{
    if (l->css_hidden)
        return;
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
    if (!line_empty(l) && l->x + sw + w > l->right)
        end_line(l), sw = 0;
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
    r->h = (int16_t)h;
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

static void css_trim(char *s)
{
    size_t n = strlen(s), a = 0;
    while (a < n && bw_space(s[a]))
        a++;
    while (n > a && bw_space(s[n - 1]))
        n--;
    if (a)
        memmove(s, s + a, n - a);
    s[n - a] = 0;
}

static bool css_contains(const char *s, const char *needle)
{
    size_t n = strlen(needle);
    for (; *s; s++) {
        size_t i = 0;
        while (i < n && s[i] && bw_lower(s[i]) == bw_lower(needle[i])) i++;
        if (i == n) return true;
    }
    return false;
}

static int css_colour(const char *s)
{
    if (bw_eq(s, "black") || bw_eq(s, "#000") || bw_eq(s, "#000000")) return BW_BLACK;
    if (bw_eq(s, "blue") || bw_eq(s, "navy") || bw_eq(s, "#00f") || bw_eq(s, "#0000ff")) return BW_LINK;
    if (bw_eq(s, "gray") || bw_eq(s, "grey") || bw_eq(s, "#808080") || bw_eq(s, "#888")) return BW_GREY;
    if (bw_eq(s, "red") || bw_eq(s, "maroon") || bw_eq(s, "#f00") || bw_eq(s, "#ff0000")) return BW_RED;
    return -1;
}

static int css_size(const char *s)
{
    if (bw_eq(s, "xx-small")) return SIZE_9;
    if (bw_eq(s, "x-small") || bw_eq(s, "small")) return SIZE_10;
    if (bw_eq(s, "medium")) return SIZE_12;
    if (bw_eq(s, "large")) return SIZE_14;
    if (bw_eq(s, "x-large")) return SIZE_18;
    if (bw_eq(s, "xx-large")) return SIZE_24;
    int value = 0, i = 0;
    while (bw_digit(s[i])) {
        value = value * 10 + s[i++] - '0';
        if (value > 1000) return -1;
    }
    if (!value || (s[i] && !bw_starts(s + i, strlen(s + i), "px") &&
                   !bw_starts(s + i, strlen(s + i), "pt")))
        return -1;
    if (s[i] == 'p' && s[i + 1] == 't') {
        if (value <= 9) return SIZE_9;
        if (value <= 10) return SIZE_10;
        if (value <= 12) return SIZE_12;
        if (value <= 14) return SIZE_14;
        if (value <= 18) return SIZE_18;
        return SIZE_24;
    }
    if (value <= 10) return SIZE_9;
    if (value <= 11) return SIZE_10;
    if (value <= 13) return SIZE_12;
    if (value <= 16) return SIZE_14;
    if (value <= 21) return SIZE_18;
    return SIZE_24;
}

static void css_property(struct css_style *v, const char *name, char *value)
{
    css_trim(value);
    if (bw_eq(name, "color")) {
        int c = css_colour(value);
        if (c >= 0) v->set |= CSS_COLOR, v->color = (int8_t)c;
    } else if (bw_eq(name, "font-size")) {
        int s = css_size(value);
        if (s >= 0) v->set |= CSS_SIZE, v->size = (int8_t)s;
    } else if (bw_eq(name, "font-family")) {
        if (css_contains(value, "monospace") || css_contains(value, "courier"))
            v->set |= CSS_FAMILY, v->family = BW_MONO;
        else if (css_contains(value, "sans-serif") || css_contains(value, "arial"))
            v->set |= CSS_FAMILY, v->family = BW_SANS;
        else if (css_contains(value, "serif"))
            v->set |= CSS_FAMILY, v->family = BW_SERIF;
    } else if (bw_eq(name, "font-weight")) {
        v->set |= CSS_BOLD;
        v->bold = bw_eq(value, "bold") || bw_eq(value, "bolder") ||
                  (bw_digit(value[0]) && value[0] >= '6');
    } else if (bw_eq(name, "font-style")) {
        v->set |= CSS_ITALIC;
        v->italic = bw_eq(value, "italic") || bw_eq(value, "oblique");
    } else if (bw_eq(name, "text-decoration")) {
        v->set |= CSS_ULINE;
        v->uline = css_contains(value, "underline");
    } else if (bw_eq(name, "text-align")) {
        v->set |= CSS_CENTER;
        v->center = bw_eq(value, "center");
    } else if (bw_eq(name, "display")) {
        v->set |= CSS_DISPLAY;
        v->display_none = bw_eq(value, "none");
    }
}

static void css_declarations(struct css_style *v, const char *s, size_t n)
{
    size_t i = 0;
    while (i < n) {
        while (i < n && (bw_space(s[i]) || s[i] == ';')) i++;
        size_t start = i;
        while (i < n && s[i] != ':' && s[i] != ';') i++;
        if (i >= n || s[i] != ':') {
            while (i < n && s[i] != ';') i++;
            continue;
        }
        char name[32], value[64];
        size_t nn = i - start;
        if (nn >= sizeof name) nn = sizeof name - 1;
        memcpy(name, s + start, nn); name[nn] = 0; css_trim(name);
        start = ++i;
        while (i < n && s[i] != ';') i++;
        size_t vn = i - start;
        if (vn >= sizeof value) vn = sizeof value - 1;
        memcpy(value, s + start, vn); value[vn] = 0; css_trim(value);
        css_property(v, name, value);
    }
}

static void css_add_rule(const char *selector, size_t sn, const char *decl, size_t dn)
{
    while (sn && bw_space(*selector)) selector++, sn--;
    while (sn && bw_space(selector[sn - 1])) sn--;
    if (!sn || sn >= sizeof css_rules[0].selector || css_rule_count >= CSS_RULES_MAX || selector[0] == '@')
        return;
    for (size_t i = 0; i < sn; i++)
        if (bw_space(selector[i]) || selector[i] == '>' || selector[i] == '+' || selector[i] == '~')
            return;                         /* simple element, class or id selectors only */
    struct css_rule *r = &css_rules[css_rule_count++];
    memcpy(r->selector, selector, sn); r->selector[sn] = 0;
    size_t tag_n = 0;
    while (tag_n < sn && selector[tag_n] != '.' && selector[tag_n] != '#') tag_n++;
    r->specificity = selector[tag_n] == '#' ? 3 : selector[tag_n] == '.' ? 2 :
                     selector[0] == '*' ? 0 : 1;
    if (tag_n && selector[0] != '*') r->specificity++;
    memset(&r->style, 0, sizeof r->style);
    css_declarations(&r->style, decl, dn);
}

static void css_parse_rules(const char *s, size_t n)
{
    size_t i = 0;
    while (i < n && css_rule_count < CSS_RULES_MAX) {
        while (i < n && bw_space(s[i])) i++;
        if (i + 1 < n && s[i] == '/' && s[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/')) i++;
            i = i + 1 < n ? i + 2 : n;
            continue;
        }
        size_t ss = i;
        while (i < n && s[i] != '{') i++;
        if (i == n) break;
        size_t se = i++, ds = i;
        while (i < n && s[i] != '}') i++;
        size_t de = i;
        size_t part = ss;
        for (size_t k = ss; k <= se; k++)
            if (k == se || s[k] == ',') {
                css_add_rule(s + part, k - part, s + ds, de - ds);
                part = k + 1;
            }
        if (i < n) i++;
    }
}

static void css_read_styles(const char *h, size_t n)
{
    css_rule_count = 0;
    for (size_t i = 0; i + 6 < n && css_rule_count < CSS_RULES_MAX; i++) {
        if (h[i] != '<' || !bw_starts(h + i + 1, n - i - 1, "style") ||
            (i + 6 < n && !bw_space(h[i + 6]) && h[i + 6] != '>'))
            continue;
        size_t body = i + 6;
        while (body < n && h[body] != '>') body++;
        if (body == n) break;
        body++;
        size_t end = body;
        while (end + 7 < n && !(h[end] == '<' && h[end + 1] == '/' &&
                                bw_starts(h + end + 2, n - end - 2, "style")))
            end++;
        css_parse_rules(h + body, end - body);
        i = end;
    }
}

static bool css_class_has(const char *classes, const char *token, size_t tn)
{
    size_t i = 0;
    while (classes[i]) {
        while (bw_space(classes[i])) i++;
        size_t start = i;
        while (classes[i] && !bw_space(classes[i])) i++;
        if (i - start == tn && !memcmp(classes + start, token, tn)) return true;
    }
    return false;
}

static bool css_matches(const char *name, const char *attrs, int n, const char *sel)
{
    if (strcmp(sel, "*") == 0) return true;
    size_t tag_n = 0;
    while (sel[tag_n] && sel[tag_n] != '.' && sel[tag_n] != '#') tag_n++;
    if (tag_n) {
        if (strlen(name) != tag_n) return false;
        for (size_t i = 0; i < tag_n; i++)
            if (bw_lower(name[i]) != bw_lower(sel[i])) return false;
    }
    if (!sel[tag_n]) return tag_n != 0;
    char value[128];
    if (sel[tag_n] == '.')
        return attr(attrs, n, "class", value, sizeof value) && css_class_has(value, sel + tag_n + 1, strlen(sel + tag_n + 1));
    if (sel[tag_n] == '#')
        return attr(attrs, n, "id", value, sizeof value) && !strcmp(value, sel + tag_n + 1);
    return false;
}

static bool css_void_tag(const char *name)
{
    return bw_eq(name, "area") || bw_eq(name, "base") || bw_eq(name, "br") || bw_eq(name, "col") ||
           bw_eq(name, "embed") || bw_eq(name, "hr") || bw_eq(name, "img") || bw_eq(name, "input") ||
           bw_eq(name, "link") || bw_eq(name, "meta") || bw_eq(name, "param") || bw_eq(name, "source") ||
           bw_eq(name, "track") || bw_eq(name, "wbr");
}

static void css_enter(struct lay *l, const char *name, const char *attrs, int n)
{
    if (l->css_depth >= CSS_STACK_MAX) { l->css_overflow++; return; }
    struct css_frame *f = &l->css_stack[l->css_depth++];
    bw_copy(f->tag, sizeof f->tag, name, -1);
    f->previous = l->css;
    f->previous_hidden = l->css_hidden;
    l->css.set &= (uint16_t)~CSS_DISPLAY;      /* display is not inherited */
    /* Apply weaker selectors first. Within each specificity, later rules
     * replace earlier ones; inline declarations are applied afterward. */
    for (int specificity = 0; specificity <= 4; specificity++)
      for (int i = 0; i < css_rule_count; i++)
        if (css_rules[i].specificity == specificity &&
            css_matches(name, attrs, n, css_rules[i].selector)) {
            struct css_style *s = &css_rules[i].style;
            if (s->set & CSS_COLOR) l->css.set |= CSS_COLOR, l->css.color = s->color;
            if (s->set & CSS_SIZE) l->css.set |= CSS_SIZE, l->css.size = s->size;
            if (s->set & CSS_FAMILY) l->css.set |= CSS_FAMILY, l->css.family = s->family;
            if (s->set & CSS_BOLD) l->css.set |= CSS_BOLD, l->css.bold = s->bold;
            if (s->set & CSS_ITALIC) l->css.set |= CSS_ITALIC, l->css.italic = s->italic;
            if (s->set & CSS_ULINE) l->css.set |= CSS_ULINE, l->css.uline = s->uline;
            if (s->set & CSS_CENTER) l->css.set |= CSS_CENTER, l->css.center = s->center;
            if (s->set & CSS_DISPLAY) l->css.set |= CSS_DISPLAY, l->css.display_none = s->display_none;
        }
    char inline_style[512];
    if (attr(attrs, n, "style", inline_style, sizeof inline_style))
        css_declarations(&l->css, inline_style, strlen(inline_style));
    if ((l->css.set & CSS_DISPLAY) && l->css.display_none)
        l->css_hidden++;
}

static bool css_leave(struct lay *l, const char *name)
{
    if (l->css_overflow) { l->css_overflow--; return l->css_hidden > 0; }
    int i = l->css_depth - 1;
    while (i >= 0 && !bw_eq(l->css_stack[i].tag, name)) i--;
    if (i < 0) return l->css_hidden > 0;
    bool was_hidden = l->css_hidden > 0;
    l->css = l->css_stack[i].previous;
    l->css_hidden = l->css_stack[i].previous_hidden;
    l->css_depth = i;
    return was_hidden;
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
    char type[16], v[160];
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
    if (it == BW_IN_HIDDEN)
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

static void open_tag(struct lay *l, const char *name, const char *t, int n)
{
    struct bw_doc *d = l->d;
    char v[BW_URL_MAX];
    bool void_tag = css_void_tag(name);
    css_enter(l, name, t, n);
    if (l->css_hidden) {
        if (void_tag) css_leave(l, name);
        return;
    }
    if (attr(t, n, "id", v, sizeof v))
        add_anchor(l, v);
#define IS(s) bw_eq(name, s)
    if (IS("script") || IS("style") || IS("head") || IS("select") || IS("svg") || IS("template") ||
        IS("iframe") || IS("object") || IS("noembed") || IS("datalist")) {
        if (IS("select"))
            add_box(l, BW_FIELD, 80, 18);       /* a menu we can't show: its place */
        l->skip++;
    } else if (IS("title")) {
        l->title++;
    } else if (IS("body")) {
        l->skip = 0;                            /* a stray <head> without its end */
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
            r->w = l->right - l->left;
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
        char alt[120];
        if (attr(t, n, "alt", alt, sizeof alt) && alt[0]) {
            char m[120];
            int k = decode(alt, strlen(alt), l->cs, false, m + 1, (int)sizeof m - 3);
            m[0] = '[';
            m[k + 1] = ']';
            l->grey++;
            add_text(l, m, k + 2);
            l->grey--;
        } else if (l->link >= 0) {
            l->grey++;
            add_text(l, "[image]", 7);
            l->grey--;
        }
    } else if (IS("input")) {
        add_input(l, t, n, NULL, NULL);
    } else if (IS("button")) {
        l->button = 1;
        l->label_n = 0;
    } else if (IS("textarea")) {
        add_input(l, t, n, "text", NULL);
        l->skip++;                              /* its text: not shown (yet) */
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
    if (void_tag)
        css_leave(l, name);
}

static void dec(int *v)
{
    if (*v > 0)
        (*v)--;
}

static void close_tag(struct lay *l, const char *name)
{
    if (css_leave(l, name))
        return;
#define IS(s) bw_eq(name, s)
    if (IS("script") || IS("style") || IS("head") || IS("select") || IS("svg") || IS("template") ||
        IS("iframe") || IS("object") || IS("noembed") || IS("datalist") || IS("textarea")) {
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
        if (l->title) {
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

void bw_layout(struct bw_doc *d, const char *h, size_t n, enum bw_charset cs, bool plain, int width)
{
    d->pool_n = 1;              /* offset 0 is "" */
    if (d->pool_cap)
        d->pool[0] = 0;
    d->nruns = d->nlinks = d->ninputs = d->nforms = d->nanchors = 0;
    d->title[0] = d->base[0] = 0;
    d->width = d->height = 0;
    d->truncated = false;
    if (!plain)
        css_read_styles(h, n);
    else
        css_rule_count = 0;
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
    if (plain) {
        l->pre = l->mono = 1;
        {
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
        }
        goto done;
    }
    size_t i = 0;
    while (i < n && !d->truncated) {
        if (h[i] != '<') {
            size_t j = i;
            while (j < n && h[j] != '<')
                j++;
            text_chunk(l, h + i, j - i);
            i = j;
            continue;
        }
        /* a comment, a doctype, a processing instruction */
        if (i + 3 < n && h[i + 1] == '!' && h[i + 2] == '-' && h[i + 3] == '-') {
            size_t j = i + 4;
            while (j + 2 < n && !(h[j] == '-' && h[j + 1] == '-' && h[j + 2] == '>'))
                j++;
            i = j + 3 > n ? n : j + 3;
            continue;
        }
        if (i + 1 < n && (h[i + 1] == '!' || h[i + 1] == '?')) {
            size_t j = i + 2;
            while (j < n && h[j] != '>')
                j++;
            i = j + 1;
            continue;
        }
        bool end = i + 1 < n && h[i + 1] == '/';
        size_t ns = i + (end ? 2 : 1), ne = ns;
        while (ne < n && (bw_alpha(h[ne]) || bw_digit(h[ne]) || h[ne] == '-'))
            ne++;
        if (ne == ns || !bw_alpha(h[ns])) {
            text_chunk(l, "&lt;", 4);           /* a lone '<' */
            i++;
            continue;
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
        char name[16];
        int nl = (int)(ne - ns) < 15 ? (int)(ne - ns) : 15;
        for (int k = 0; k < nl; k++)
            name[k] = bw_lower(h[ns + (size_t)k]);
        name[nl] = 0;
        const char *attrs = h + ne;
        int an = (int)((j < n ? j : n) - ne);
        i = j < n ? j + 1 : n;
        if (end) {
            close_tag(l, name);
        } else {
            open_tag(l, name, attrs, an);
            /* raw text elements: their contents up to the end tag */
            if (bw_eq(name, "script") || bw_eq(name, "style") || bw_eq(name, "title") ||
                bw_eq(name, "textarea") || bw_eq(name, "xmp") || bw_eq(name, "plaintext")) {
                size_t k = i;
                size_t len = strlen(name);
                while (k < n) {
                    if (h[k] == '<' && k + 1 < n && h[k + 1] == '/' && bw_starts(h + k + 2, n - k - 2, name) &&
                        (k + 2 + len >= n || !bw_alpha(h[k + 2 + len])))
                        break;
                    k++;
                }
                if (bw_eq(name, "title") || bw_eq(name, "xmp") || bw_eq(name, "plaintext"))
                    text_chunk(l, h + i, k - i);
                i = k;
            }
        }
    }
    if (l->button)
        end_button(l);
done:
    if (!line_empty(l))
        end_line(l);
    d->height = l->y + 16;
    if (d->width < width)
        d->width = width;
}

int bw_hit(const struct bw_doc *d, int32_t x, int32_t y)
{
    for (int i = 0; i < d->nruns; i++) {
        const struct bw_run *r = &d->runs[i];
        int32_t top, bottom;
        if (r->kind == BW_TEXT) {
            int a, ds;
            d->metrics(d->ctx, r->style, &a, &ds);
            top = r->y - a;
            bottom = r->y + ds;
        } else {
            top = r->y;
            bottom = r->y + r->h;
        }
        if (x >= r->x && x < r->x + r->w && y >= top && y < bottom)
            return i;
    }
    return -1;
}

int32_t bw_anchor_y(const struct bw_doc *d, const char *name)
{
    for (int i = 0; i < d->nanchors; i++)
        if (!strcmp(d->pool + d->anchors[i].name, name))
            return d->anchors[i].y;
    return -1;
}
