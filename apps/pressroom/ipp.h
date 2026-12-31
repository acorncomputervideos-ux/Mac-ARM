#pragma once
/*
 * Finding printers and talking to them (1.9; original code;
 * docs/PRINTING.md). No calls of the system here, so that a PC can test it:
 *
 *  - questions and answers of multicast DNS (RFC 6762) and its lists of
 *    services (RFC 6763). They are asked from an ordinary port, so the
 *    answers come back to it alone ("legacy" questions, 6762 section 6.7);
 *  - the Internet Printing Protocol (RFC 8010 and 8011): what a printer can
 *    do, "print this", and how that is going;
 *  - pages as pixels: PWG Raster (PWG 5102.4) and the raster of AirPrint
 *    ("URF"), which are packed alike.
 */

/* ---- bytes written one after another ---- */
struct out { uint8_t *p; uint32_t n, cap; bool full; };
static void o_put(struct out *o, const void *s, uint32_t n)
{
    if (o->n + n > o->cap || o->n + n < n) {
        o->full = true;
        return;
    }
    memcpy(o->p + o->n, s, n);
    o->n += n;
}
static void o_8(struct out *o, uint32_t v) { uint8_t b = (uint8_t)v; o_put(o, &b, 1); }
static void o_16(struct out *o, uint32_t v) { o_8(o, v >> 8), o_8(o, v); }
static void o_32(struct out *o, uint32_t v) { o_16(o, v >> 16), o_16(o, v); }
static void o_str(struct out *o, const char *s) { o_put(o, s, (uint32_t)strlen(s)); }

static int pr_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool pr_same(const char *a, const char *b)
{
    while (*a && pr_low((uint8_t)*a) == pr_low((uint8_t)*b))
        a++, b++;
    return !*a && !*b;
}
static bool pr_begins(const char *s, const char *with)
{
    while (*with && pr_low((uint8_t)*s) == pr_low((uint8_t)*with))
        s++, with++;
    return !*with;
}
static bool pr_has(const char *s, const char *w)
{
    for (; *s; s++)
        if (pr_begins(s, w))
            return true;
    return false;
}

/* ---- printers on the network ---- */
enum { PR_MOST = 24 };
struct printer {
    char id[128];                       /* its whole name: "Kitchen._ipp._tcp.local" */
    char name[64];                      /* the part for people */
    char host[80], path[64], make[64], place[64];
    uint32_t ip;
    uint16_t port;
    bool asked;
};
static struct printer pr_list[PR_MOST];
static int pr_n;
static bool pr_news;                    /* something was learnt */

static void md_name(struct out *o, const char *id)      /* the first label may have dots in it: it ends at "._" */
{
    const char *p = id;
    bool first = true;
    while (*p) {
        int n = 0;
        while (p[n] && !(p[n] == '.' && (!first || p[n + 1] == '_' || pr_same(p + n, ".local"))))
            n++;
        o_8(o, (uint32_t)MIN(n, 63));
        o_put(o, p, (uint32_t)MIN(n, 63));
        p += n + (p[n] == '.');
        first = false;
    }
    o_8(o, 0);
}
/* The question: which printers are there; or all about the ones of which
 * too little is known yet. Its length; 0: nothing to ask. */
static uint32_t md_ask(uint8_t *buf, uint32_t cap, uint16_t id, bool details)
{
    struct out o = { buf, 0, cap, false };
    int n = 0;
    o_16(&o, id), o_16(&o, 0), o_16(&o, 0), o_16(&o, 0), o_16(&o, 0), o_16(&o, 0);
    if (!details) {
        md_name(&o, "_ipp._tcp.local");
        o_16(&o, 12), o_16(&o, 0x8001);
        n = 1;
    } else {
        for (int i = 0; i < pr_n && o.n < 1000; i++) {
            const struct printer *p = &pr_list[i];
            if (!p->port || !p->path[0]) {
                md_name(&o, p->id), o_16(&o, 33), o_16(&o, 0x8001);
                md_name(&o, p->id), o_16(&o, 16), o_16(&o, 0x8001);
                n += 2;
            } else if (!p->ip && p->host[0]) {
                md_name(&o, p->host), o_16(&o, 1), o_16(&o, 0x8001);
                n++;
            }
        }
    }
    buf[4] = (uint8_t)(n >> 8), buf[5] = (uint8_t)n;
    return n && !o.full ? o.n : 0;
}

static uint32_t md_read_name(const uint8_t *b, uint32_t n, uint32_t at, char *out, uint32_t cap)       /* where it ends; 0: spoilt */
{
    uint32_t k = 0, end = 0;
    for (int hops = 0; hops < 40; hops++) {
        if (at >= n)
            return 0;
        uint32_t c = b[at];
        if (c >= 0xc0) {
            if (at + 1 >= n)
                return 0;
            if (!end)
                end = at + 2;
            at = (c & 63) << 8 | b[at + 1];
            continue;
        }
        if (c > 63 || at + 1 + c > n)
            return 0;
        if (!c) {
            out[k] = 0;
            return end ? end : at + 1;
        }
        if (k && k + 1 < cap)
            out[k++] = '.';
        for (uint32_t i = 0; i < c && k + 1 < cap; i++)
            out[k++] = (char)(b[at + 1 + i] ? b[at + 1 + i] : ' ');
        at += 1 + c;
    }
    return 0;
}
static struct printer *md_find(const char *id)
{
    for (int i = 0; i < pr_n; i++)
        if (pr_same(pr_list[i].id, id))
            return &pr_list[i];
    return NULL;
}
static void pr_copy(char *to, const char *from, uint32_t n, uint32_t cap)
{
    n = MIN(n, cap - 1);
    while (n && n == cap - 1 && ((uint8_t)from[n] & 0xc0) == 0x80)      /* not in the middle of a letter */
        n--;
    memcpy(to, from, n);
    to[n] = 0;
}
static void md_hear(const uint8_t *b, uint32_t n)       /* an answer */
{
    static char who[256], what[256];
    if (n < 12 || !(b[2] & 0x80))
        return;
    uint32_t qs = (uint32_t)b[4] << 8 | b[5], rr = ((uint32_t)b[6] << 8 | b[7]) + ((uint32_t)b[8] << 8 | b[9]) + ((uint32_t)b[10] << 8 | b[11]), start = 12;
    for (; qs; qs--)
        if (!(start = md_read_name(b, n, start, who, sizeof who)) || (start += 4) > n)
            return;
    for (int pass = 0; pass < 3; pass++) {      /* who there is; then where and what; then the addresses */
        uint32_t at = start;
        for (uint32_t i = 0; i < rr; i++) {
            if (!(at = md_read_name(b, n, at, who, sizeof who)) || at + 10 > n)
                break;
            uint32_t type = (uint32_t)b[at] << 8 | b[at + 1], len = (uint32_t)b[at + 8] << 8 | b[at + 9];
            const uint8_t *ttl = b + at + 4;
            bool gone = !(ttl[0] | ttl[1] | ttl[2] | ttl[3]);
            at += 10;
            if (at + len > n)
                break;
            struct printer *p;
            if (!pass && type == 12 && pr_same(who, "_ipp._tcp.local")) {
                if (md_read_name(b, n, at, what, sizeof what) && !md_find(what) && !gone && pr_n < PR_MOST && strlen(what) < sizeof p->id) {
                    p = &pr_list[pr_n];
                    memset(p, 0, sizeof *p);
                    pr_copy(p->id, what, (uint32_t)strlen(what), sizeof p->id);
                    uint32_t k = 0;
                    while (what[k] && !(what[k] == '.' && what[k + 1] == '_'))
                        k++;
                    if (k) {
                        pr_copy(p->name, what, k, sizeof p->name);
                        pr_n++;
                        pr_news = true;
                    }
                }
            } else if (pass == 1 && type == 33 && len > 6 && (p = md_find(who)) != NULL) {
                uint16_t port = (uint16_t)(b[at + 4] << 8 | b[at + 5]);
                if (md_read_name(b, n, at + 6, what, sizeof what) && strlen(what) < sizeof p->host && (port != p->port || !pr_same(p->host, what))) {
                    p->port = port;
                    pr_copy(p->host, what, (uint32_t)strlen(what), sizeof p->host);
                    pr_news = true;
                }
            } else if (pass == 1 && type == 16 && (p = md_find(who)) != NULL) {
                if (!p->path[0])
                    pr_copy(p->path, "ipp/print", 9, sizeof p->path), pr_news = true;
                for (uint32_t k = at; k < at + len && k + 1 + b[k] <= at + len; k += 1u + b[k]) {
                    const char *t = (const char *)b + k + 1;
                    uint32_t m = b[k];
                    if (m > 3 && !memcmp(t, "rp=", 3))
                        pr_copy(p->path, t + 3, m - 3, sizeof p->path);
                    else if (m > 3 && !memcmp(t, "ty=", 3))
                        pr_copy(p->make, t + 3, m - 3, sizeof p->make);
                    else if (m > 5 && !memcmp(t, "note=", 5))
                        pr_copy(p->place, t + 5, m - 5, sizeof p->place);
                }
            } else if (pass == 2 && type == 1 && len == 4) {
                uint32_t ip = (uint32_t)b[at] << 24 | (uint32_t)b[at + 1] << 16 | (uint32_t)b[at + 2] << 8 | b[at + 3];
                for (int k = 0; k < pr_n; k++)
                    if (pr_same(pr_list[k].host, who) && pr_list[k].ip != ip && ip)
                        pr_list[k].ip = ip, pr_news = true;
            }
            at += len;
        }
    }
}
static bool pr_ready(const struct printer *p) { return p->ip && p->port && p->path[0]; }

/* ---- the Internet Printing Protocol: asking ---- */
enum { IPP_PRINT = 2, IPP_CANCEL = 8, IPP_JOB = 9, IPP_ABOUT = 11 };
static void ipp_attr(struct out *o, int tag, const char *name, const void *v, uint32_t n)
{
    o_8(o, (uint32_t)tag);
    o_16(o, (uint32_t)strlen(name)), o_str(o, name);
    o_16(o, n), o_put(o, v, n);
}
static void ipp_text(struct out *o, int tag, const char *name, const char *v) { ipp_attr(o, tag, name, v, (uint32_t)strlen(v)); }
static void ipp_int(struct out *o, int tag, const char *name, int32_t v)
{
    uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    ipp_attr(o, tag, name, b, 4);
}
static void ipp_begin(struct out *o, int op, uint32_t id, const char *uri)
{
    o_16(o, 0x0101), o_16(o, (uint32_t)op), o_32(o, id);        /* 1.1: every printer knows it */
    o_8(o, 1);
    ipp_text(o, 0x47, "attributes-charset", "utf-8");
    ipp_text(o, 0x48, "attributes-natural-language", "en");
    ipp_text(o, 0x45, "printer-uri", uri);
}
static void ipp_ask_about(struct out *o, uint32_t id, const char *uri)
{
    static const char *const want[] = {
        "printer-make-and-model", "printer-info", "printer-state", "printer-state-message", "printer-state-reasons", "printer-is-accepting-jobs",
        "document-format-supported", "pwg-raster-document-resolution-supported", "pwg-raster-document-type-supported",
        "pwg-raster-document-sheet-back", "urf-supported", "color-supported", "print-color-mode-supported", "sides-supported", "copies-supported",
        "media-supported", "media-default", "media-ready", "marker-names", "marker-colors", "marker-levels" };
    ipp_begin(o, IPP_ABOUT, id, uri);
    ipp_text(o, 0x42, "requesting-user-name", "Ninefold");
    for (unsigned i = 0; i < ARRAY_SIZE(want); i++)
        ipp_text(o, 0x44, i ? "" : "requested-attributes", want[i]);
    o_8(o, 3);
}
struct ipp_job { char title[80]; const char *format, *media; int copies, dpi; bool two_sided, short_edge, colour, says_colour, best, says_fit; };
static void ipp_ask_print(struct out *o, uint32_t id, const char *uri, const struct ipp_job *j)
{
    ipp_begin(o, IPP_PRINT, id, uri);
    ipp_text(o, 0x42, "requesting-user-name", "Ninefold");
    ipp_text(o, 0x42, "job-name", j->title);
    ipp_text(o, 0x49, "document-format", j->format);
    o_8(o, 2);
    if (j->copies > 1)
        ipp_int(o, 0x21, "copies", j->copies);
    if (j->media[0])
        ipp_text(o, 0x44, "media", j->media);
    if (j->two_sided)
        ipp_text(o, 0x44, "sides", j->short_edge ? "two-sided-short-edge" : "two-sided-long-edge");
    if (j->says_colour)
        ipp_text(o, 0x44, "print-color-mode", j->colour ? "color" : "monochrome");
    if (j->best)
        ipp_int(o, 0x23, "print-quality", 5);
    o_8(o, 3);
}
static void ipp_ask_job(struct out *o, int op, uint32_t id, const char *uri, int32_t job)
{
    ipp_begin(o, op, id, uri);
    ipp_int(o, 0x21, "job-id", job);
    ipp_text(o, 0x42, "requesting-user-name", "Ninefold");
    o_8(o, 3);
}

/* ---- and the answers ---- */
struct ipp_about {
    char make[64], info[64], message[128];
    char why[8][48];                    /* "media-empty-warning" and so on */
    int nwhy, state;                    /* 3 idle, 4 printing, 5 stopped */
    bool refuses, pdf, pwg, urf, jpeg;
    bool pwg_rgb, pwg_grey, urf_rgb, urf_grey;
    int res[12], nres, ures[12], nures;
    int back, uback;                    /* the back of a sheet: 0 as it is, 1 flipped, 2 turned round, 3 turned for tumbling */
    bool colour, modes, two_sided;
    int copies;
    char media[48][48], paper[48], ready[8][48];
    int nmedia, nready;
    struct { char name[40]; uint32_t rgb; int level; } ink[10];
    int ninks, nrgb, nlevels;
    /* a job's */
    int32_t job;
    int job_state;                      /* 3 waiting, 4 held, 5 printing, 6 stopped, 7 cancelled, 8 given up, 9 done */
    char job_why[48];
    int status;                         /* the answer's own: below 0x100, well */
};
static uint32_t ipp_hex(const char *s)
{
    uint32_t v = 0;
    for (; *s; s++) {
        int c = pr_low(*s);
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d >= 0)
            v = v << 4 | (uint32_t)d;
    }
    return v & 0xffffff;
}
static int ipp_number(const char **s)
{
    int v = 0;
    while (**s >= '0' && **s <= '9')
        v = MIN(v, 100000) * 10 + *(*s)++ - '0';
    return v;
}
static void ipp_take(struct ipp_about *a, const char *name, int tag, const uint8_t *v, uint32_t n)
{
    char s[128];
    int32_t i = n >= 4 ? (int32_t)((uint32_t)v[0] << 24 | (uint32_t)v[1] << 16 | (uint32_t)v[2] << 8 | v[3]) : n == 1 ? v[0] : 0;
    if (tag == 0x35 || tag == 0x36) {           /* text with its language first */
        uint32_t k = n >= 2 ? 2u + ((uint32_t)v[0] << 8 | v[1]) + 2 : n;
        if (k > n)
            return;
        v += k, n -= k;
    }
    pr_copy(s, (const char *)v, n, sizeof s);
#define IS(x) (!strcmp(name, x))
    if (tag >= 0x10 && tag <= 0x1f)
        return;                                 /* "unknown", "no value" */
    if (IS("printer-make-and-model"))
        ksnprintf(a->make, sizeof a->make, "%s", s);
    else if (IS("printer-info"))
        ksnprintf(a->info, sizeof a->info, "%s", s);
    else if (IS("printer-state-message") || IS("status-message"))
        ksnprintf(a->message, sizeof a->message, "%s", s);
    else if (IS("printer-state"))
        a->state = i;
    else if (IS("printer-is-accepting-jobs"))
        a->refuses = n == 1 && !v[0];
    else if (IS("printer-state-reasons") && a->nwhy < 8 && strcmp(s, "none"))
        ksnprintf(a->why[a->nwhy++], sizeof a->why[0], "%s", s);
    else if (IS("document-format-supported")) {
        a->pdf |= pr_same(s, "application/pdf"), a->pwg |= pr_same(s, "image/pwg-raster"), a->urf |= pr_same(s, "image/urf"), a->jpeg |= pr_same(s, "image/jpeg");
    } else if (IS("pwg-raster-document-resolution-supported") && n == 9 && a->nres < 12) {
        int y = (int)((uint32_t)v[4] << 24 | (uint32_t)v[5] << 16 | (uint32_t)v[6] << 8 | v[7]);
        if (i == y && v[8] == 3)
            a->res[a->nres++] = i;
    } else if (IS("pwg-raster-document-type-supported")) {
        a->pwg_rgb |= pr_same(s, "srgb_8"), a->pwg_grey |= pr_same(s, "sgray_8");
    } else if (IS("pwg-raster-document-sheet-back")) {
        a->back = pr_same(s, "flipped") ? 1 : pr_same(s, "rotated") ? 2 : pr_same(s, "manual-tumble") ? 3 : 0;
    } else if (IS("urf-supported")) {
        a->urf_rgb |= pr_begins(s, "SRGB24"), a->urf_grey |= pr_same(s, "W8");
        if (pr_begins(s, "DM"))
            a->uback = s[2] >= '1' && s[2] <= '4' ? s[2] - '1' : 0;
        if (pr_begins(s, "RS"))
            for (const char *p = s + 2; *p && a->nures < 12; p += *p == '-') {
                int r = ipp_number(&p);
                if (r)
                    a->ures[a->nures++] = r;
                if (*p && *p != '-')
                    break;
            }
    } else if (IS("color-supported"))
        a->colour = n == 1 && v[0];
    else if (IS("print-color-mode-supported"))
        a->modes |= pr_same(s, "monochrome");
    else if (IS("sides-supported"))
        a->two_sided |= pr_begins(s, "two-sided-long");
    else if (IS("copies-supported") && n == 8)
        a->copies = (int)((uint32_t)v[4] << 24 | (uint32_t)v[5] << 16 | (uint32_t)v[6] << 8 | v[7]);
    else if (IS("media-supported") && a->nmedia < 48 && strlen(s) < 48)
        ksnprintf(a->media[a->nmedia++], 48, "%s", s);
    else if (IS("media-ready") && a->nready < 8 && strlen(s) < 48)
        ksnprintf(a->ready[a->nready++], 48, "%s", s);
    else if (IS("media-default"))
        ksnprintf(a->paper, sizeof a->paper, "%s", s);
    else if (IS("marker-names") && a->ninks < 10)
        ksnprintf(a->ink[a->ninks++].name, 40, "%s", s);
    else if (IS("marker-colors") && a->nrgb < 10)
        a->ink[a->nrgb++].rgb = ipp_hex(s);
    else if (IS("marker-levels") && a->nlevels < 10)
        a->ink[a->nlevels++].level = MIN(i, 100);
    else if (IS("job-id"))
        a->job = i;
    else if (IS("job-state"))
        a->job_state = i;
    else if (IS("job-state-reasons") && strcmp(s, "none"))
        ksnprintf(a->job_why, sizeof a->job_why, "%s", s);
#undef IS
}
static bool ipp_read(struct ipp_about *a, const uint8_t *b, uint32_t n) /* false: it isn't one */
{
    char name[64] = "";
    int deep = 0;
    if (n < 9 || b[0] < 1 || b[0] > 2)
        return false;
    a->status = b[2] << 8 | b[3];
    for (uint32_t at = 8; at < n;) {
        int tag = b[at++];
        if (tag == 3)
            return true;
        if (tag < 0x10) {                       /* another group */
            name[0] = 0, deep = 0;
            continue;
        }
        if (at + 2 > n)
            return false;
        uint32_t k = (uint32_t)b[at] << 8 | b[at + 1];
        at += 2;
        if (at + k + 2 > n)
            return false;
        if (k && !deep)
            pr_copy(name, (const char *)b + at, k, sizeof name);
        at += k;
        uint32_t len = (uint32_t)b[at] << 8 | b[at + 1];
        at += 2;
        if (at + len > n)
            return false;
        if (tag == 0x34)
            deep++;                             /* a collection: what is in it is passed over */
        else if (tag == 0x37)
            deep -= deep > 0;
        else if (!deep)
            ipp_take(a, name, tag, b + at, len);
        at += len;
    }
    return false;
}

/* ---- paper ---- */
/* "iso_a4_210x297mm": its size, in hundredths of a millimetre */
static bool paper_size(const char *s, int *w, int *h)
{
    const char *p = s, *last = NULL;
    for (; *p; p++)
        if (*p == '_')
            last = p + 1;
    if (!last)
        return false;
    int v[2], k;
    p = last;
    for (k = 0; k < 2; k++) {
        if (*p < '0' || *p > '9')
            return false;
        v[k] = ipp_number(&p) * 1000;
        if (*p == '.') {
            int scale = 100;
            for (p++; *p >= '0' && *p <= '9'; p++, scale /= 10)
                v[k] += (*p - '0') * scale;
        }
        if (!k && *p++ != 'x')
            return false;
    }
    bool inch = pr_same(p, "in");
    if (!inch && !pr_same(p, "mm"))
        return false;
    *w = inch ? (int)((int64_t)v[0] * 254 / 100) : v[0] / 10;
    *h = inch ? (int)((int64_t)v[1] * 254 / 100) : v[1] / 10;
    return *w >= 2000 && *h >= 2000 && *w < 100000 && *h < 200000;
}
static void paper_name(const char *s, char *out, uint32_t cap)
{
    static const struct { const char *is, *name; } known[] = {
        { "iso_a4_", "A4" }, { "iso_a5_", "A5" }, { "iso_a6_", "A6" }, { "iso_a3_", "A3" }, { "iso_b5_", "B5" }, { "jis_b5_", "B5 (JIS)" },
        { "na_letter_", "US Letter" }, { "na_legal_", "US Legal" }, { "na_executive_", "Executive" }, { "na_index-4x6_", "Photo, 4 x 6 inches" },
        { "na_5x7_", "Photo, 5 x 7 inches" }, { "na_govt-letter_", "8 x 10 inches" }, { "oe_photo-l_", "Photo, 3.5 x 5 inches" }, { "iso_dl_", "Envelope, DL" }, { "iso_c5_", "Envelope, C5" },
        { "iso_c6_", "Envelope, C6" }, { "na_number-10_", "Envelope, No. 10" }, { "na_index-3x5_", "Card, 3 x 5 inches" } };
    int w, h;
    for (unsigned i = 0; i < ARRAY_SIZE(known); i++)
        if (pr_begins(s, known[i].is)) {
            ksnprintf(out, cap, "%s", known[i].name);
            return;
        }
    if (paper_size(s, &w, &h))
        ksnprintf(out, cap, "%d x %d mm", (w + 50) / 100, (h + 50) / 100);
    else
        ksnprintf(out, cap, "%s", s);
}

/* ---- what a printer says is the matter ---- */
static const char *ipp_reason(const char *s)    /* NULL: nothing to trouble anyone with */
{
    static const struct { const char *is, *say; } known[] = {
        { "media-empty", "It is out of paper." }, { "media-needed", "It needs paper." }, { "media-jam", "The paper is jammed." },
        { "input-tray-missing", "The paper tray is out." }, { "door-open", "A door is open." }, { "cover-open", "The lid is open." }, { "interlock-open", "A door is open." },
        { "toner-empty", "The toner has run out." }, { "marker-supply-empty", "The ink has run out." }, { "marker-supply-low", "The ink is low." }, { "toner-low", "The toner is low." },
        { "marker-waste-full", "Its waste ink pad is full." }, { "output-tray-missing", "The output tray is out." }, { "output-area-full", "The output tray is full." },
        { "media-low", "The paper is nearly finished." }, { "paused", "It is paused." }, { "stopped-partly", "Part of it has stopped." }, { "shutdown", "It is off." },
        { "offline", "It is off line." }, { "spool-area-full", "Its memory is full." }, { "fuser", "Its heater needs a look." }, { "opc", "Its drum needs a look." } };
    for (unsigned i = 0; i < ARRAY_SIZE(known); i++)
        if (pr_begins(s, known[i].is))
            return known[i].say;
    return NULL;
}
static const char *ipp_problem(const struct ipp_about *a)
{
    const char *mild = NULL;
    for (int i = 0; i < a->nwhy; i++) {
        const char *t = ipp_reason(a->why[i]);
        if (t && !pr_has(a->why[i], "-low") && !pr_has(a->why[i], "-warning"))
            return t;
        mild = t ? t : mild;
    }
    return mild ? mild : a->state == 5 ? "It has stopped." : NULL;
}

/* ---- pages as pixels ---- */
struct raster { bool urf; int bytes, w, h, dpi, points_w, points_h, pages; bool two_sided, tumble, best; int back; const char *media; };
/* Which way round the back of a sheet is sent. Bit 0: from right to left; bit 1: from the bottom up. */
static int raster_turn(const struct raster *r, bool back)
{
    if (!back || !r->two_sided)
        return 0;
    switch (r->back) {
    case 1: return r->tumble ? 1 : 2;
    case 2: return r->tumble ? 0 : 3;
    case 3: return r->tumble ? 3 : 0;
    default: return 0;
    }
}
static void raster_begin(struct out *o, const struct raster *r)
{
    if (r->urf)
        o_put(o, "UNIRAST\0", 8), o_32(o, (uint32_t)r->pages);
    else
        o_str(o, "RaS2");
}
static void raster_word(uint8_t *h, int at, uint32_t v) { h[at] = (uint8_t)(v >> 24), h[at + 1] = (uint8_t)(v >> 16), h[at + 2] = (uint8_t)(v >> 8), h[at + 3] = (uint8_t)v; }
static void raster_page(struct out *o, const struct raster *r, bool back)
{
    static uint8_t h[1796];
    int turn = raster_turn(r, back);
    memset(h, 0, sizeof h);
    if (r->urf) {
        h[0] = (uint8_t)(r->bytes * 8), h[1] = r->bytes == 3, h[2] = r->two_sided ? (r->tumble ? 2 : 3) : 1, h[3] = r->best ? 5 : 4;
        raster_word(h, 12, (uint32_t)r->w), raster_word(h, 16, (uint32_t)r->h), raster_word(h, 20, (uint32_t)r->dpi);
        o_put(o, h, 32);
        return;
    }
    memcpy(h, "PwgRaster", 9);
    raster_word(h, 272, r->two_sided);
    raster_word(h, 276, (uint32_t)r->dpi), raster_word(h, 280, (uint32_t)r->dpi);
    raster_word(h, 340, 1);                                     /* one copy: the job says how many */
    raster_word(h, 352, (uint32_t)r->points_w), raster_word(h, 356, (uint32_t)r->points_h);
    raster_word(h, 368, r->two_sided && r->tumble);
    raster_word(h, 372, (uint32_t)r->w), raster_word(h, 376, (uint32_t)r->h);
    raster_word(h, 384, 8), raster_word(h, 388, (uint32_t)r->bytes * 8), raster_word(h, 392, (uint32_t)(r->bytes * r->w));
    raster_word(h, 400, r->bytes == 3 ? 19 : 18);               /* sRGB, or grey */
    raster_word(h, 420, (uint32_t)r->bytes);
    raster_word(h, 452, (uint32_t)r->pages);
    raster_word(h, 456, turn & 1 ? 0xffffffff : 1), raster_word(h, 460, turn & 2 ? 0xffffffff : 1);
    raster_word(h, 472, (uint32_t)r->w), raster_word(h, 476, (uint32_t)r->h);           /* the box that is painted: all of it */
    raster_word(h, 480, 0xffffff);
    raster_word(h, 484, r->best ? 5 : 4);
    ksnprintf((char *)h + 1732, 64, "%s", r->media);
    o_put(o, h, sizeof h);
}
/* A row of w pixels of `size` bytes, and how many rows running are the same (up to 256). */
static void raster_row(struct out *o, const uint8_t *p, int w, int size, int times)
{
    o_8(o, (uint32_t)times - 1);
    for (int x = 0; x < w;) {
        int n = 1;
        const uint8_t *a = p + x * size;
        while (x + n < w && n < 128 && !memcmp(a, a + n * size, (size_t)size))
            n++;
        if (n > 1 || x + 1 == w) {
            o_8(o, (uint32_t)n - 1);
            o_put(o, a, (uint32_t)size);
            x += n;
            continue;
        }
        while (x + n < w && n < 128 && !(x + n + 1 < w && !memcmp(a + n * size, a + (n + 1) * size, (size_t)size)))
            n++;
        if (n == 1) {
            o_8(o, 0);
        } else {
            o_8(o, 257u - (uint32_t)n);
        }
        o_put(o, a, (uint32_t)(n * size));
        x += n;
    }
}
static uint32_t raster_most(int w, int size) { return (uint32_t)(w * size + w / 2 + 8); }     /* what a row can take */
/* The resolution to draw at, and how many times each dot is repeated: */
static int raster_dpi(const int *res, int n, int most, int *times)
{
    int best = 0;
    for (int i = 0; i < n; i++)
        if (res[i] >= 100 && res[i] <= most && res[i] > best)
            best = res[i];
    *times = 1;
    if (best >= 200)
        return best;
    for (int k = 2; k <= 8; k++)
        for (int i = 0; i < n; i++)
            if (res[i] % k == 0 && res[i] / k <= most && res[i] / k >= 200) {
                *times = k;
                return res[i];
            }
    return best;
}
