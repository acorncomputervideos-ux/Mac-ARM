#pragma once
/*
 * Paper Round - what comes from the papers (original code; docs/PAPERROUND.md):
 * RSS 0.9x, 1.0 and 2.0 and Atom 1.0 read into articles, the articles kept in
 * a block of memory that is also the file, lists of papers (OPML), and the
 * paper a web page says it has. No Toolbox calls: tests/host/test_feed.c runs
 * all of it on a PC. It stands on the Web Browser's core.c (addresses,
 * character references, Mac Roman).
 *
 * Written from the RSS 2.0 and 1.0 specifications, RFC 4287 (Atom), RFC 822
 * and 3339 (dates) and the OPML 2.0 specification. Feeds are often not quite
 * XML: nothing here gives up at the first mistake.
 */
#define PR_BODY 65536                   /* the most kept of one article */

/* ---- XML, forgiving ---- */
enum { PX_END, PX_TEXT, PX_OPEN, PX_CLOSE };
struct px {
    const char *s;
    int n, i;
    char ns[24], name[40];              /* of a tag, in small letters: "dc" and "date" */
    const char *t;                      /* the text, or the tag's attributes */
    int tn;
    int from;                           /* where the tag began */
    bool cdata, shut;                   /* text as it is; <x/> */
};
static int px_look(const struct px *x, int i, const char *w)    /* where w is, or the end */
{
    int k = (int)strlen(w);
    for (; i + k <= x->n; i++)
        if (x->s[i] == w[0] && !memcmp(x->s + i, w, (size_t)k))
            return i;
    return x->n;
}
static int px_next(struct px *x)
{
    for (;;) {
        const char *s = x->s;
        int i = x->i, n = x->n;
        if (i >= n)
            return PX_END;
        x->from = i;
        x->cdata = x->shut = false;
        bool tag = s[i] == '<' && i + 1 < n && (bw_alpha(s[i + 1]) || s[i + 1] == '/' || s[i + 1] == '!' || s[i + 1] == '?' || s[i + 1] == '_');
        if (!tag) {
            int e = i + 1;
            while (e < n && s[e] != '<')
                e++;
            x->t = s + i;
            x->tn = e - i;
            x->i = e;
            return PX_TEXT;
        }
        if (n - i >= 9 && !memcmp(s + i, "<![CDATA[", 9)) {
            int e = px_look(x, i + 9, "]]>");
            x->t = s + i + 9;
            x->tn = e - i - 9;
            x->cdata = true;
            x->i = MIN(e + 3, n);
            return PX_TEXT;
        }
        if (n - i >= 4 && !memcmp(s + i, "<!--", 4)) {
            x->i = MIN(px_look(x, i + 4, "-->") + 3, n);
            continue;
        }
        if (s[i + 1] == '!' || s[i + 1] == '?') {
            int deep = 0;
            for (i++; i < n && (s[i] != '>' || deep > 0); i++)
                deep += s[i] == '[' ? 1 : s[i] == ']' ? -1 : 0;
            x->i = MIN(i + 1, n);
            continue;
        }
        bool close = s[++i] == '/';
        i += close;
        int k = 0;
        x->ns[0] = 0;
        for (; i < n && !bw_space(s[i]) && s[i] != '>' && s[i] != '/'; i++) {
            if (s[i] == ':' && !x->ns[0]) {
                x->name[k] = 0;
                bw_copy(x->ns, sizeof x->ns, x->name, k);
                k = 0;
            } else if (k < (int)sizeof x->name - 1) {
                x->name[k++] = bw_lower(s[i]);
            }
        }
        x->name[k] = 0;
        x->t = s + i;
        char q = 0;
        for (; i < n && (s[i] != '>' || q); i++)
            q = q ? (s[i] == q ? 0 : q) : s[i] == '"' || s[i] == '\'' ? s[i] : 0;
        x->tn = (int)(s + i - x->t);
        x->shut = !close && x->tn && x->t[x->tn - 1] == '/';
        x->i = MIN(i + 1, n);
        return close ? PX_CLOSE : PX_OPEN;
    }
}

/* Is it a feed at all? 'r', 'a' (Atom), 'o' (OPML), 'h' (a web page) or 0. */
static int pr_kind(const char *s, int n)
{
    struct px x = { .s = s, .n = MIN(n, 65536) };
    for (int e; (e = px_next(&x)) != PX_END;)
        if (e == PX_OPEN)
            return !strcmp(x.name, "rss") || !strcmp(x.name, "rdf") ? 'r' : !strcmp(x.name, "feed") ? 'a' : !strcmp(x.name, "opml") ? 'o'
                 : !strcmp(x.name, "html") || !strcmp(x.name, "head") || !strcmp(x.name, "meta") || !strcmp(x.name, "body") ? 'h' : 0;
    return 0;
}

/* ---- letters ---- */
static int pr_utf8(char *out, uint32_t c)       /* 4 bytes at most */
{
    if (c < 0x80) {
        out[0] = (char)c;
        return 1;
    }
    int k = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
    for (int i = k; i; i--, c >>= 6)
        out[i] = (char)(0x80 | (c & 0x3f));
    out[0] = (char)((0xff00 >> (k + 1) & 0xff) | c);
    return k + 1;
}
/* What came, as UTF-8 in out: its length. */
static int pr_to_utf8(const char *s, int n, const char *http_cs, char *out, int cap)
{
    const uint8_t *b = (const uint8_t *)s;
    int o = 0;
    bool be = n > 1 && ((b[0] == 0xfe && b[1] == 0xff) || (!b[0] && b[1] == '<'));
    bool le = n > 1 && ((b[0] == 0xff && b[1] == 0xfe) || (b[0] == '<' && !b[1]));
    if (be || le) {
        for (int i = 0; i + 1 < n && o + 4 < cap; i += 2) {
            uint32_t c = (uint32_t)(b[i + le] << 8 | b[i + be]);
            if (c >= 0xd800 && c < 0xdc00 && i + 3 < n) {
                uint32_t d = (uint32_t)(b[i + 2 + le] << 8 | b[i + 2 + be]);
                if (d >= 0xdc00 && d < 0xe000)
                    c = 0x10000 + ((c - 0xd800) << 10) + d - 0xdc00, i += 2;
            }
            if (c && c != 0xfeff)
                o += pr_utf8(out + o, c);
        }
        out[o] = 0;
        return o;
    }
    if (n > 2 && b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf)
        s += 3, n -= 3, b += 3, http_cs = "utf-8";
    char cs[32];
    bw_copy(cs, sizeof cs, http_cs ? http_cs : "", -1);
    for (int i = 0; !cs[0] && i + 9 < MIN(n, 200) && s[i] != '>'; i++)
        if (!memcmp(s + i, "encoding=", 9)) {
            int e = i + 10;
            while (e < n && s[e] != s[i + 9] && e - i < 40)
                e++;
            bw_copy(cs, sizeof cs, s + i + 10, e - i - 10);
        }
    enum bw_charset set = bw_guess_charset(s, (size_t)n, cs);
    for (int i = 0; i < n && o + 4 < cap; i++) {
        if (!b[i])
            continue;
        if (b[i] < 0x80 || set != BW_LATIN1)
            out[o++] = s[i];
        else
            o += pr_utf8(out + o, b[i] < 0xa0 && cp1252[b[i] - 0x80] ? cp1252[b[i] - 0x80] : b[i]);
    }
    out[o] = 0;
    return o;
}
/* Character references undone once, as UTF-8; those that would make a NUL are left out. */
static int pr_unescape(const char *s, int n, char *out, int cap)
{
    int o = 0;
    for (int i = 0; i < n && o + 4 < cap;) {
        uint32_t c;
        int k = s[i] == '&' ? char_ref(s + i, (size_t)(n - i), &c) : 0;
        if (k) {
            o += pr_utf8(out + o, c > 0x10ffff ? '?' : c);
            i += k;
        } else {
            out[o++] = s[i++];
        }
    }
    return o;
}
/* The words of a piece of HTML, one space between them, in Mac Roman. */
static int pr_plain(const char *s, int n, char *out, int cap)
{
    int o = 0;
    bool gap = false;
    for (int i = 0; i < n && o < cap - 2;) {
        if (s[i] == '<' && i + 1 < n && (bw_alpha(s[i + 1]) || s[i + 1] == '/' || s[i + 1] == '!')) {
            struct px x = { .s = s, .n = n, .i = i };
            int e = px_next(&x);
            if (e == PX_TEXT) {                 /* CDATA in there */
                i = x.i;
                continue;
            }
            static const char *const within[] = { "a", "b", "i", "em", "strong", "span", "u", "font", "sub", "sup", "code", "small", "abbr", "cite", "q" };
            bool in = false;
            for (int k = 0; k < (int)(sizeof within / sizeof within[0]); k++)
                in = in || !strcmp(within[k], x.name);
            gap = gap || !in;
            i = MAX(x.i, i + 1);
            if (e == PX_OPEN && !x.shut && (!strcmp(x.name, "script") || !strcmp(x.name, "style"))) {
                while (i < n && !(s[i] == '<' && i + 1 < n && s[i + 1] == '/'))
                    i++;
            }
            continue;
        }
        int e = i + 1;                          /* one character */
        if (s[i] == '&') {
            uint32_t c;
            int k = char_ref(s + i, (size_t)(n - i), &c);
            e = i + MAX(k, 1);
        } else {
            while (e < n && ((uint8_t)s[e] & 0xc0) == 0x80 && (uint8_t)s[i] >= 0xc0)
                e++;
        }
        char m[8];
        int k = decode(s + i, (size_t)(e - i), BW_UTF8, true, m, sizeof m);
        i = e;
        for (int j = 0; j < k && o < cap - 2; j++) {
            if ((uint8_t)m[j] <= ' ' || (uint8_t)m[j] == 0xca) {
                gap = true;
            } else {
                if (gap && o)
                    out[o++] = ' ';
                gap = false;
                out[o++] = m[j];
            }
        }
    }
    out[o] = 0;
    return o;
}

/* ---- dates: seconds since 1970, or 0 ---- */
static int64_t pr_days(int y, int m, int d)     /* since 1 January 1970 (Howard Hinnant's well-known way) */
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int yoe = (int)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
static int pr_num(const char **s, int most)
{
    int v = 0, k = 0;
    while (k < most && bw_digit(**s))
        v = v * 10 + *(*s)++ - '0', k++;
    return k ? v : -1;
}
static int64_t pr_date(const char *s)
{
    static const char mon[] = "janfebmaraprmayjunjulaugsepoctnovdec";
    int y, m, d, hh = 0, mm = 0, ss = 0, off = 0;
    while (bw_space(*s))
        s++;
    const char *p = s;
    y = pr_num(&p, 4);
    if (y >= 1000 && *p == '-') {               /* 2026-12-24T10:00:00.5+01:00 */
        p++;
        m = pr_num(&p, 2);
        p += *p == '-';
        d = pr_num(&p, 2);
        if (d < 0)
            d = 1;
        if (*p == 'T' || *p == 't' || *p == ' ')
            p++;
    } else {                                    /* Thu, 24 Dec 2026 10:00:00 +0100 */
        p = s;
        int k = 0;                              /* the day's name goes */
        while (bw_alpha(p[k]))
            k++;
        if (k && (p[k] == ',' || bw_starts(p, 3, "mon") || bw_starts(p, 3, "tue") || bw_starts(p, 3, "wed") ||
                  bw_starts(p, 3, "thu") || bw_starts(p, 3, "fri") || bw_starts(p, 3, "sat") || bw_starts(p, 3, "sun")))
            p += k;
        while (*p && !bw_digit(*p) && !bw_alpha(*p))
            p++;
        d = pr_num(&p, 2);
        while (*p && !bw_alpha(*p))
            p++;
        m = 0;
        for (int i = 0; i < 12 && p[0] && p[1] && p[2]; i++)
            if (bw_lower(p[0]) == mon[i * 3] && bw_lower(p[1]) == mon[i * 3 + 1] && bw_lower(p[2]) == mon[i * 3 + 2])
                m = i + 1;
        while (bw_alpha(*p) || *p == '-' || *p == ' ' || *p == '.')
            p++;
        if (d < 0)                              /* Dec 24, 2026 */
            d = pr_num(&p, 2);
        while (*p && !bw_digit(*p))
            p++;
        y = pr_num(&p, 4);
        y += y >= 0 && y < 70 ? 2000 : y >= 70 && y < 100 ? 1900 : 0;
        while (*p == ' ' || *p == ',')
            p++;
    }
    if (y < 1970 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31)
        return 0;
    if (bw_digit(*p)) {
        hh = pr_num(&p, 2);
        p += *p == ':';
        mm = pr_num(&p, 2);
        if (*p == ':')
            p++, ss = pr_num(&p, 2);
        if (*p == '.')
            for (p++; bw_digit(*p); p++)
                ;
    }
    while (*p == ' ')
        p++;
    if (*p == '+' || *p == '-') {
        int sign = *p++ == '-' ? -1 : 1, a = pr_num(&p, 2);
        p += *p == ':';
        int b = pr_num(&p, 2);
        off = sign * (MAX(a, 0) * 60 + MAX(b, 0));
    } else {
        static const struct { char z[5]; int m; } zones[] = { { "est", -300 }, { "edt", -240 }, { "cst", -360 }, { "cdt", -300 }, { "mst", -420 }, { "mdt", -360 },
                                                              { "pst", -480 }, { "pdt", -420 }, { "bst", 60 }, { "cet", 60 }, { "cest", 120 } };
        for (int i = 0; i < (int)(sizeof zones / sizeof zones[0]); i++) {
            int k = (int)strlen(zones[i].z);
            if (bw_starts(p, strlen(p), zones[i].z) && !bw_alpha(p[k]))
                off = zones[i].m;
        }
    }
    if (hh > 24 || mm > 59 || ss > 60 || off < -1440 || off > 1440)
        hh = mm = ss = off = 0;
    return pr_days(y, m, d) * 86400 + hh * 3600 + MAX(mm, 0) * 60 + MAX(ss, 0) - off * 60;
}

/* ---- a feed ---- */
struct pr_item {
    uint64_t id;
    int64_t date;                       /* 0: it doesn't say */
    char title[240], author[80];        /* Mac Roman */
    char link[1024], image[1024], audio[1024], talk[1024];      /* whole addresses, or ""; talk: its comments */
    const char *body;                   /* HTML, UTF-8 */
    int body_n;
    int secs, size;                     /* of its sound (1.9, for Earshot): how long, and bytes; 0: it doesn't say */
};
struct pr_about { char title[80], site[400]; int items; char author[80], image[1024], text[900]; };
typedef void (*pr_take)(void *ctx, struct pr_item *it);

static uint64_t pr_hash(const char *s, uint64_t h)
{
    h = h ? h : 0xcbf29ce484222325u;
    for (; *s; s++)
        h = (h ^ (uint8_t)*s) * 0x100000001b3u;
    return h ? h : 1;
}
/* A whole http address of what a feed calls it, or "". */
static void pr_address(const char *base, const char *ref, char *out, int cap)
{
    static char t[BW_URL_MAX];
    while (bw_space(*ref))
        ref++;
    int n = (int)strlen(ref);
    while (n && bw_space(ref[n - 1]))
        n--;
    static char r[BW_URL_MAX];
    int o = 0;
    for (int i = 0; i < n && o < (int)sizeof r - 4; i++)        /* (a space in the middle, or a letter beyond ASCII) */
        if ((uint8_t)ref[i] <= ' ' || (uint8_t)ref[i] >= 0x7f || ref[i] == '"' || ref[i] == '<')
            r[o++] = '%', r[o++] = "0123456789ABCDEF"[(uint8_t)ref[i] >> 4], r[o++] = "0123456789ABCDEF"[ref[i] & 15];
        else
            r[o++] = ref[i];
    r[o] = 0;
    out[0] = 0;
    if (!o)
        return;
    bw_url_resolve(base, r, t, sizeof t);
    if ((bw_starts(t, strlen(t), "http://") || bw_starts(t, strlen(t), "https://")) && (int)strlen(t) < cap)
        bw_copy(out, cap, t, -1);
}

enum { PF_NONE, PF_TITLE, PF_LINK, PF_ID, PF_DATE, PF_LATER, PF_AUTHOR, PF_SUM, PF_BODY, PF_TALK, PF_SECS, PF_ABOUT, PF_BY };
static char pr_cap[PR_BODY + 8], pr_sum[PR_BODY + 8], pr_body[PR_BODY + 8];

static int pr_secs(const char *s)       /* "1:02:03", "62:03" or "3723" */
{
    int64_t all = 0, v = 0;
    while (bw_space(*s))
        s++;
    for (; bw_digit(*s) || *s == ':'; s++)
        if (*s == ':')
            all = (all + v) * 60, v = 0;
        else
            v = MIN(v * 10 + *s - '0', 10000000);
    all += v;
    return all > 0 && all < 1000000 ? (int)all : 0;
}
static bool pr_sounds(const char *type, const char *url)        /* is this sound? by its name, where the feed doesn't say what it is */
{
    if (bw_starts(type, strlen(type), "audio"))
        return true;
    if (type[0] && !bw_starts(type, strlen(type), "application/octet"))
        return false;
    for (int i = 0; url[i]; i++)
        if (bw_starts(url + i, strlen(url + i), ".mp3"))
            return true;
    return false;
}

/* utf8: from pr_to_utf8; url: where it came from. false: that isn't a feed. */
static bool pr_read(const char *utf8, int n, const char *url, struct pr_about *about, pr_take take, void *ctx)
{
    static struct pr_item it;
    static char guid[1024], v[1024];
    struct px x = { .s = utf8, .n = n };
    char root_ns[24] = "", close_on[40] = "", close_ns[24] = "", skip[40] = "";
    bool atom = pr_kind(utf8, n) == 'a', in = false, by = false, html = false, begun = false;
    int field = PF_NONE, nest = 0, cap = 0, sum_n = 0, body_n = 0, skip_nest = 0;
    int64_t later = 0;
    memset(about, 0, sizeof *about);
    if (!atom && pr_kind(utf8, n) != 'r')
        return false;
    for (int e; (e = px_next(&x)) != PX_END;) {
        if (!begun) {
            if (e == PX_OPEN)
                begun = true, bw_copy(root_ns, sizeof root_ns, atom ? x.ns : "", -1);
            continue;
        }
        if (e != PX_TEXT && root_ns[0] && !strcmp(x.ns, root_ns))
            x.ns[0] = 0;
        if (skip[0]) {                          /* a part with a title and link of its own */
            if (e != PX_TEXT && !strcmp(x.name, skip))
                skip_nest += e == PX_CLOSE ? -1 : !x.shut;
            if (skip_nest <= 0)
                skip[0] = 0;
            continue;
        }
        bool last = field && e == PX_CLOSE && !strcmp(x.name, close_on) && !strcmp(x.ns, close_ns) && !nest--;
        if (field && !last) {
            if (e != PX_CLOSE && e == PX_OPEN && !x.shut && !strcmp(x.name, close_on) && !strcmp(x.ns, close_ns))
                nest++;
            if (e == PX_CLOSE && in && (!strcmp(x.name, "item") || !strcmp(x.name, "entry")))
                last = true;                    /* (it was never closed) */
        }
        if (field && !last) {
            if (e != PX_TEXT || (html && !x.cdata)) {   /* markup in the open: as it stands */
                int k = MIN(x.i - x.from, PR_BODY - cap);
                memcpy(pr_cap + cap, x.s + x.from, (size_t)MAX(k, 0));
                cap += MAX(k, 0);
            } else if (x.cdata) {
                int k = MIN(x.tn, PR_BODY - cap);
                memcpy(pr_cap + cap, x.t, (size_t)MAX(k, 0));
                cap += MAX(k, 0);
            } else {
                cap += pr_unescape(x.t, x.tn, pr_cap + cap, PR_BODY - cap);
            }
            continue;
        }
        if (last) {
            pr_cap[cap] = 0;
            int f = field;
            field = PF_NONE;
            if (f == PF_TITLE) {
                char *to = in ? it.title : about->title;
                if (!to[0]) {
                    pr_plain(pr_cap, cap, to, in ? (int)sizeof it.title : (int)sizeof about->title);
                    int k = decode(to, strlen(to), BW_MACROMAN, true, pr_cap, PR_BODY);         /* (some escape them twice) */
                    if (k < (int)strlen(to))
                        bw_copy(to, k + 1, pr_cap, k);
                }
            } else if (f == PF_LINK) {
                if (in && !it.link[0])
                    pr_address(url, pr_cap, it.link, sizeof it.link);
                else if (!in && !about->site[0])
                    pr_address(url, pr_cap, about->site, sizeof about->site);
            } else if (f == PF_TALK) {
                pr_address(url, pr_cap, it.talk, sizeof it.talk);
            } else if (f == PF_ID) {
                bw_copy(guid, sizeof guid, pr_cap, -1);
            } else if (f == PF_DATE) {
                if (!it.date)
                    it.date = pr_date(pr_cap);
            } else if (f == PF_LATER) {
                later = later ? later : pr_date(pr_cap);
            } else if (f == PF_AUTHOR) {
                if (!it.author[0])
                    pr_plain(pr_cap, cap, it.author, sizeof it.author);
            } else if (f == PF_SECS) {
                it.secs = pr_secs(pr_cap);
            } else if (f == PF_ABOUT && !about->text[0]) {
                pr_plain(pr_cap, cap, about->text, sizeof about->text);
            } else if (f == PF_BY && !about->author[0]) {
                pr_plain(pr_cap, cap, about->author, sizeof about->author);
            } else if (f == PF_SUM && !sum_n) {
                memcpy(pr_sum, pr_cap, (size_t)(sum_n = cap));
            } else if (f == PF_BODY && !body_n) {
                memcpy(pr_body, pr_cap, (size_t)(body_n = cap));
            }
            if (strcmp(x.name, "item") && strcmp(x.name, "entry"))
                continue;
        }
        if (e == PX_TEXT)
            continue;
        const char *w = x.name;
        bool own = !x.ns[0];
        if (e == PX_CLOSE) {
            by = by && strcmp(w, "author");
            if (!in || (strcmp(w, "item") && strcmp(w, "entry")))
                continue;
            in = false;
            char *body = body_n ? pr_body : pr_sum;
            int k = body_n ? body_n : sum_n;
            if (body_n && sum_n > body_n * 2)   /* (some have the whole of it in the "summary") */
                body = pr_sum, k = sum_n;
            while (k && ((uint8_t)body[k - 1] & 0xc0) == 0x80 && k > PR_BODY - 8)
                k--;                            /* (cut in the middle of a letter) */
            body[k] = 0;
            it.body = body;
            it.body_n = k;
            it.date = it.date ? it.date : later;
            it.id = pr_hash(guid[0] ? guid : it.link[0] ? it.link : it.title, 0);
            if (!guid[0] && !it.link[0])
                it.id = pr_hash(body, it.id);
            if (!it.link[0] && (bw_starts(guid, strlen(guid), "http://") || bw_starts(guid, strlen(guid), "https://")))
                pr_address(url, guid, it.link, sizeof it.link);
            if (!it.title[0]) {                 /* a note without a heading: its first words */
                int m = pr_plain(body, k, it.title, 90);
                if (m >= 87) {
                    while (m > 40 && it.title[m - 1] != ' ')
                        m--;
                    it.title[m - 1] = (char)0xc9;
                    it.title[m] = 0;
                }
            }
            if (it.title[0] || it.body_n) {
                about->items++;
                take(ctx, &it);
            }
            continue;
        }
        if (own && (!strcmp(w, "item") || !strcmp(w, "entry"))) {
            in = !x.shut;
            by = false;
            memset(&it, 0, sizeof it);
            guid[0] = 0;
            later = 0;
            sum_n = body_n = 0;
            continue;
        }
        if (own && ((in && !strcmp(w, "source")) || (!in && (!strcmp(w, "image") || !strcmp(w, "textinput") || !strcmp(w, "cloud"))))) {
            if (!x.shut)
                bw_copy(skip, sizeof skip, w, -1), skip_nest = 1;
            continue;
        }
        html = false;
        if (!strcmp(w, "link") && (atom || !strcmp(x.ns, "atom") || !strcmp(x.ns, "atom10")) && attr(x.t, x.tn, "href", v, sizeof v)) {
            char rel[24], type[40];
            attr(x.t, x.tn, "rel", rel, sizeof rel);
            attr(x.t, x.tn, "type", type, sizeof type);
            char *to = in ? it.link : about->site;
            int room = in ? (int)sizeof it.link : (int)sizeof about->site;
            if (atom && (!rel[0] || bw_eq(rel, "alternate")) && !to[0])
                pr_address(url, v, to, room);
            else if (in && bw_eq(rel, "enclosure") && bw_starts(type, strlen(type), "audio/"))
                pr_address(url, v, it.audio, sizeof it.audio);
            else if (in && bw_eq(rel, "enclosure") && bw_starts(type, strlen(type), "image/"))
                pr_address(url, v, it.image, sizeof it.image);
            else if (in && bw_eq(rel, "replies"))
                pr_address(url, v, it.talk, sizeof it.talk);
            continue;
        }
        if (!strcmp(x.ns, "itunes") && !strcmp(w, "image")) {
            char *to = in ? it.image : about->image;
            if (!to[0] && attr(x.t, x.tn, "href", v, sizeof v))
                pr_address(url, v, to, sizeof it.image);
            continue;
        }
        if (in && ((own && !strcmp(w, "enclosure")) || (!strcmp(x.ns, "media") && (!strcmp(w, "content") || !strcmp(w, "thumbnail"))))) {
            char type[40];
            attr(x.t, x.tn, "type", type, sizeof type);
            if (!type[0])
                attr(x.t, x.tn, "medium", type, sizeof type);
            char wide[8];
            bool tiny = attr(x.t, x.tn, "width", wide, sizeof wide) && strlen(wide) < 3 && wide[0];     /* somebody's face, 30 across */
            if (!tiny && attr(x.t, x.tn, "url", v, sizeof v)) {
                if (pr_sounds(type, v) && !it.audio[0]) {
                    pr_address(url, v, it.audio, sizeof it.audio);
                    char many[16];
                    int64_t k = 0;
                    if (attr(x.t, x.tn, "length", many, sizeof many))
                        for (const char *p = many; bw_digit(*p); p++)
                            k = k * 10 + *p - '0';
                    it.size = k < 0x7fffffff ? (int)k : 0;
                } else if ((bw_starts(type, strlen(type), "image") || !strcmp(w, "thumbnail")) && !it.image[0])
                    pr_address(url, v, it.image, sizeof it.image);
            }
            continue;
        }
        if (atom && own && !strcmp(w, "author")) {
            by = !x.shut;
            continue;
        }
        bool dc = !strcmp(x.ns, "dc") || !strcmp(x.ns, "dcterms");
        if (own && !strcmp(w, "title"))
            field = PF_TITLE;
        else if (own && !strcmp(w, "link") && !atom)
            field = PF_LINK;
        else if (!in && own && (!strcmp(w, "description") || !strcmp(w, "subtitle")))
            field = PF_ABOUT;
        else if (!in && !strcmp(x.ns, "itunes") && !strcmp(w, "author"))
            field = PF_BY;
        else if (!in)
            ;
        else if (!strcmp(x.ns, "itunes") && !strcmp(w, "duration"))
            field = PF_SECS;
        else if (own && (!strcmp(w, "guid") || !strcmp(w, "id")))
            field = PF_ID;
        else if ((own && (!strcmp(w, "pubdate") || !strcmp(w, "published") || !strcmp(w, "issued") || !strcmp(w, "date"))) ||
                 (dc && (!strcmp(w, "date") || !strcmp(w, "issued"))))
            field = PF_DATE;
        else if ((own || dc) && (!strcmp(w, "updated") || !strcmp(w, "modified") || !strcmp(w, "created")))
            field = PF_LATER;
        else if ((own && !strcmp(w, "author")) || (dc && !strcmp(w, "creator")) || (by && own && !strcmp(w, "name")))
            field = PF_AUTHOR;
        else if (own && (!strcmp(w, "description") || !strcmp(w, "summary")))
            field = PF_SUM;
        else if ((atom && own && !strcmp(w, "content")) || (!strcmp(x.ns, "content") && !strcmp(w, "encoded")) || (own && !strcmp(w, "body")))
            field = PF_BODY;
        else if (own && !strcmp(w, "comments"))
            field = PF_TALK;
        if (x.shut)
            field = PF_NONE;
        if (field) {
            char type[40];
            bw_copy(close_on, sizeof close_on, x.name, -1);
            bw_copy(close_ns, sizeof close_ns, x.ns, -1);
            nest = cap = 0;
            attr(x.t, x.tn, "type", type, sizeof type);
            html = atom && (bw_eq(type, "xhtml") || ((field == PF_TITLE || field == PF_SUM || field == PF_BODY) && (!type[0] || bw_eq(type, "text"))));
        }
    }
    return true;
}

/* ---- articles kept: a block of memory, and a file ---- */
enum { PR_READ = 1, PR_SAVED = 2, PR_NEW = 4 };
enum { PS_TITLE, PS_LINK, PS_AUTHOR, PS_IMAGE, PS_AUDIO, PS_TALK, PS_PAPER, PS_START, PS_BODY, PS_PARTS };   /* PS_START: its first words */
struct pr_rec {                         /* then its parts, each ended by a NUL; the size a multiple of 8 */
    uint32_t size, flags;
    uint64_t id;
    int64_t date, seen;                 /* seconds since 1970 */
};
struct pr_store { char *d; int n, cap; };

static const char *pr_part(const struct pr_rec *r, int k)
{
    const char *p = (const char *)(r + 1);
    while (k--)
        p += strlen(p) + 1;
    return p;
}
static struct pr_rec *pr_at(const struct pr_store *s, int at) { return at >= 0 && at < s->n ? (struct pr_rec *)(void *)(s->d + at) : NULL; }
static struct pr_rec *pr_next(const struct pr_store *s, const struct pr_rec *r)
{
    return pr_at(s, r ? (int)((const char *)r - s->d) + (int)r->size : 0);
}
static struct pr_rec *pr_find(const struct pr_store *s, uint64_t id)
{
    struct pr_rec *r = NULL;
    while ((r = pr_next(s, r)) != NULL)
        if (r->id == id)
            return r;
    return NULL;
}
static int pr_count(const struct pr_store *s)
{
    int n = 0;
    for (struct pr_rec *r = NULL; (r = pr_next(s, r)) != NULL;)
        n++;
    return n;
}
/* What a file has given: is every record whole? What is not is cut off. */
static void pr_check(struct pr_store *s)
{
    int i = 0;
    while (i + (int)sizeof(struct pr_rec) < s->n) {
        const struct pr_rec *r = pr_at(s, i);
        if (r->size < sizeof *r + PS_PARTS || r->size > (uint32_t)(s->n - i) || r->size & 7)
            break;
        int nul = 0, last = 0;
        for (int k = (int)sizeof *r; k < (int)r->size; k++)
            if (!s->d[i + k])
                nul++, last = k;
        if (nul < PS_PARTS || last != (int)r->size - 1)
            break;
        i += (int)r->size;
    }
    s->n = i;
}
static bool pr_copy(struct pr_store *s, const struct pr_rec *r)
{
    if (s->n + (int)r->size > s->cap)
        return false;
    memcpy(s->d + s->n, r, r->size);
    s->n += (int)r->size;
    return true;
}
static bool pr_add(struct pr_store *s, const struct pr_item *it, const char *paper, uint32_t flags, int64_t seen)
{
    static char start[420];
    int k0 = pr_plain(it->body, MIN(it->body_n, 6000), start, sizeof start);
    if (k0 > (int)sizeof start - 4) {           /* more than fits: whole words, and three dots */
        while (k0 > 300 && start[k0 - 1] != ' ')
            k0--;
        start[k0 - 1] = (char)0xc9;
        start[k0] = 0;
    }
    const char *part[PS_PARTS] = { it->title, it->link, it->author, it->image, it->audio, it->talk, paper, start, it->body };
    int size = (int)sizeof(struct pr_rec);
    for (int k = 0; k < PS_PARTS; k++)
        size += (int)strlen(part[k]) + 1;
    int whole = (size + 7) & ~7;
    if (s->n + whole > s->cap)
        return false;
    struct pr_rec *r = (struct pr_rec *)(void *)(s->d + s->n);
    *r = (struct pr_rec){ (uint32_t)whole, flags, it->id, it->date ? it->date : seen, seen };
    char *p = (char *)(r + 1);
    for (int k = 0; k < PS_PARTS; k++) {
        size_t m = strlen(part[k]) + 1;
        memcpy(p, part[k], m);
        p += m;
    }
    memset(p, 0, (size_t)(s->d + s->n + whole - p));
    s->n += whole;
    return true;
}
static void pr_remove(struct pr_store *s, uint64_t id)
{
    struct pr_rec *r = pr_find(s, id);
    if (!r)
        return;
    char *a = (char *)r, *b = a + r->size;
    int size = (int)r->size;
    memmove(a, b, (size_t)(s->d + s->n - b));
    s->n -= size;
}

/* A paper has come: the articles in it, what was read among them still so,
 * then those kept from before, up to `keep` in all. `to` starts empty. */
struct pr_merge { struct pr_store *to; const struct pr_store *was; const char *paper; int64_t now; int fresh, order, keep; };
static void pr_merge_take(void *ctx, struct pr_item *it)
{
    struct pr_merge *m = ctx;
    if (m->order >= m->keep || pr_find(m->to, it->id))
        return;
    const struct pr_rec *old = pr_find(m->was, it->id);
    int64_t seen = old ? old->seen : m->now - m->order;     /* (undated ones stay in the paper's order) */
    if (it->date > m->now + 3600)
        it->date = seen;                        /* from the future: when it was first seen */
    if (pr_add(m->to, it, m->paper, old ? old->flags & ~(uint32_t)PR_NEW : PR_NEW, seen))
        m->order++, m->fresh += !old;
}
static void pr_merge_end(struct pr_merge *m)
{
    int n = m->order;
    for (struct pr_rec *r = NULL; (r = pr_next(m->was, r)) != NULL && n < m->keep;)
        if (!pr_find(m->to, r->id)) {
            if (!pr_copy(m->to, r))
                break;
            n++;
        }
}

/* ---- lists of papers ---- */
typedef void (*pr_paper)(void *ctx, const char *title, const char *url, const char *folder);
static int pr_opml(const char *utf8, int n, pr_paper take, void *ctx)
{
    static char url[1024], raw[400], title[80];
    char folder[8][40];
    bool is_folder[32] = { false };
    int deep = 0, nf = 0, got = 0;
    struct px x = { .s = utf8, .n = n };
    if (pr_kind(utf8, n) != 'o')
        return -1;
    for (int e; (e = px_next(&x)) != PX_END;) {
        if (e == PX_TEXT || strcmp(x.name, "outline"))
            continue;
        if (e == PX_CLOSE) {
            if (deep && --deep < 32 && is_folder[deep])
                nf--;
            continue;
        }
        if (!attr(x.t, x.tn, "text", raw, sizeof raw) || !raw[0])
            attr(x.t, x.tn, "title", raw, sizeof raw);
        pr_plain(raw, (int)strlen(raw), title, sizeof title);
        bool feed = attr(x.t, x.tn, "xmlurl", url, sizeof url) && url[0];
        if (feed) {
            static char whole[1024];
            const char *u = bw_starts(url, strlen(url), "feed:") ? url + 5 : url;       /* feed:https://... or feed://... */
            pr_address("http://localhost/", u, whole, sizeof whole);
            if (whole[0])
                take(ctx, title, whole, nf ? folder[nf - 1] : ""), got++;
        }
        if (x.shut)
            continue;
        bool f = !feed && title[0] && nf < 8 && deep < 32;
        if (f)
            bw_copy(folder[nf++], sizeof folder[0], title, -1);
        if (deep < 32)
            is_folder[deep] = f;
        deep++;
    }
    return got;
}
/* Mac Roman, safe within an XML attribute (its other letters as numbers). */
static int pr_xml(char *out, int cap, const char *s, const uint16_t *high)      /* high: Unicode for 0x80 to 0xff */
{
    int o = 0;
    for (; *s && o < cap - 10; s++) {
        uint8_t c = (uint8_t)*s;
        if (c == '&' || c == '<' || c == '>' || c == '"' || c >= 0x80)
            o += ksnprintf(out + o, (size_t)(cap - o), "&#%d;", c >= 0x80 ? high[c - 0x80] : c);
        else if (c >= ' ')
            out[o++] = (char)c;
    }
    out[o] = 0;
    return o;
}

/* The papers a web page says it has: the first one's address. */
static bool pr_discover(const char *html, int n, const char *base, char *out, int cap)
{
    static char v[1024];
    struct px x = { .s = html, .n = n };
    out[0] = 0;
    for (int e; (e = px_next(&x)) != PX_END;) {
        char rel[40], type[60];
        if (e != PX_OPEN || strcmp(x.name, "link"))
            continue;
        attr(x.t, x.tn, "rel", rel, sizeof rel);
        attr(x.t, x.tn, "type", type, sizeof type);
        if (!bw_eq(rel, "alternate") || !(bw_eq(type, "application/rss+xml") || bw_eq(type, "application/atom+xml")))
            continue;
        if (attr(x.t, x.tn, "href", v, sizeof v))
            pr_address(base, v, out, cap);
        if (out[0])
            return true;
    }
    return false;
}

/* Is one of these words (with commas between) in the text, capitals or not? */
static bool pr_has(const char *text, const char *words)
{
    while (*words) {
        while (*words == ',' || *words == ' ')
            words++;
        int k = 0;
        while (words[k] && words[k] != ',')
            k++;
        int m = k;
        while (m && words[m - 1] == ' ')
            m--;
        for (const char *t = text; m && *t; t++) {
            if ((t > text && (bw_alpha(t[-1]) || bw_digit(t[-1]))))
                continue;                       /* only from the start of a word */
            int i = 0;
            while (i < m && t[i] && bw_lower(t[i]) == bw_lower(words[i]))
                i++;
            if (i == m)
                return true;
        }
        words += k;
    }
    return false;
}
