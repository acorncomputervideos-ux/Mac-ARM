#pragma once
/*
 * Ninefold Navigator - the Reader (original code): finds the article in a
 * page and writes it out again as a plain page of its own, without the
 * menus, adverts and boxes round it. Included after core.c, whose reading
 * of tags it uses; no Ninefold calls: tests/host/test_browser.c runs it on
 * a PC.
 *
 * How it finds it: the page's blocks are listed with how much is written
 * in each and how much of that is links. From the top, it goes down into
 * whichever block has nearly all the paragraphs, until they part ways.
 */
struct rd_block {
    uint32_t at, end;           /* its tag, and past its end */
    int32_t up;                 /* the block it is in */
    int32_t own, linked;        /* characters written in it directly; those in links */
    int32_t all, all_linked;    /* with the blocks in it */
    int32_t para;               /* those in paragraphs */
    uint8_t kind;
    bool bad;                   /* not part of what is being read */
};
enum { RK_BOX, RK_P, RK_CELL, RK_LIST, RK_ITEM, RK_HEAD, RK_ARTICLE, RK_MAIN, RK_FIGURE, RK_PRE };
enum { RD_ROOM = 16000 * (int)sizeof(struct rd_block), RD_DEPTH = 200 };
enum { RD_PAPER, RD_WHITE, RD_NIGHT, RD_LOOKS };

static const struct { const char *name; uint8_t kind; } rd_blocks[] = {
    { "div", RK_BOX }, { "p", RK_P }, { "section", RK_BOX }, { "article", RK_ARTICLE }, { "main", RK_MAIN }, { "td", RK_CELL }, { "th", RK_CELL },
    { "tr", RK_BOX }, { "table", RK_BOX }, { "li", RK_ITEM }, { "ul", RK_LIST }, { "ol", RK_LIST }, { "blockquote", RK_P }, { "pre", RK_PRE },
    { "dl", RK_LIST }, { "dt", RK_ITEM }, { "dd", RK_ITEM }, { "figure", RK_FIGURE }, { "figcaption", RK_FIGURE }, { "h1", RK_HEAD }, { "h2", RK_HEAD },
    { "h3", RK_HEAD }, { "h4", RK_HEAD }, { "h5", RK_HEAD }, { "h6", RK_HEAD }, { "header", RK_BOX }, { "footer", RK_BOX }, { "nav", RK_BOX },
    { "aside", RK_BOX }, { "form", RK_BOX }, { "center", RK_BOX }, { "details", RK_BOX }, { "address", RK_BOX }, { "button", RK_BOX }, { "body", RK_BOX },
};

static int rd_kind(const char *name)
{
    for (int i = 0; i < (int)(sizeof rd_blocks / sizeof rd_blocks[0]); i++)
        if (bw_eq(name, rd_blocks[i].name))
            return rd_blocks[i].kind;
    return -1;
}

/* Is one of the words, with bars between them, in s? */
static bool rd_has(const char *s, const char *words)
{
    for (const char *w = words; *w;) {
        int k = 0;
        while (w[k] && w[k] != '|')
            k++;
        for (const char *p = s; *p; p++)
            if (*p == *w || (*p | 32) == *w) {
                int i = 0;
                while (i < k && p[i] && (p[i] >= 'A' && p[i] <= 'Z' ? p[i] | 32 : p[i]) == w[i])
                    i++;
                if (i == k)
                    return true;
            }
        w += k + (w[k] == '|');
    }
    return false;
}

/* Something round the article rather than in it, by what it is called? */
static bool rd_around(const char *name, const char *t, int n)
{
    char v[200];
    if (bw_eq(name, "nav") || bw_eq(name, "aside") || bw_eq(name, "footer") || bw_eq(name, "form") || bw_eq(name, "button"))
        return true;
    if (bw_eq(name, "body") || bw_eq(name, "article") || bw_eq(name, "main") || bw_eq(name, "p") || bw_eq(name, "tr"))
        return false;
    if (has_attr(t, n, "hidden") || (attr(t, n, "aria-hidden", v, sizeof v) && bw_eq(v, "true")))
        return true;
    if (attr(t, n, "style", v, sizeof v) && (rd_has(v, "display:none|display: none")))
        return true;
    if (attr(t, n, "role", v, sizeof v) && rd_has(v, "navigation|complementary|banner|contentinfo|search|dialog|menu"))
        return true;
    for (int i = 0; i < 2; i++)
        if (attr(t, n, i ? "id" : "class", v, sizeof v) &&
            rd_has(v, "advert|ad-break|ad-slot|banner|breadcrumb|comment|cookie|consent|disqus|footer|masthead|navbar|navbox|navigation|menu|related|recommend|sidebar|"
                      "social|sponsor|pagination|popup|promo|newsletter|subscribe|share|sharing|signup|toolbar|infobox|editsection|mw-jump|catlinks|noprint|reflist|hatnote|outbrain|taboola") &&
            !rd_has(v, "article|main|content-body|post-body|story-body|has-sidebar|with-sidebar|entry-content"))
            return true;
    return false;
}

static bool rd_skipped(const char *name)        /* nothing in them is words to read */
{
    return is_raw(name) || bw_eq(name, "svg") || bw_eq(name, "noscript") || bw_eq(name, "iframe") || bw_eq(name, "template") || bw_eq(name, "select") || bw_eq(name, "head");
}

/* The page's blocks, in the order they begin. */
static int rd_list(const char *h, size_t n, struct rd_block *b, int cap)
{
    static int open[RD_DEPTH];
    int nb = 1, depth = 1, link = 0;
    memset(&b[0], 0, sizeof b[0]);
    b[0].end = (uint32_t)n;
    b[0].up = -1;
    open[0] = 0;
    struct mark m;
    for (size_t i = 0; i < n;) {
        if (h[i] != '<') {
            struct rd_block *in = &b[open[depth - 1]];
            if ((uint8_t)h[i] > ' ')
                in->own++, in->linked += link > 0;
            i++;
            continue;
        }
        size_t at = i;
        read_mark(h, n, i, &m);
        i = m.next > i ? m.next : i + 1;
        if (m.kind < M_OPEN)
            continue;
        if (bw_eq(m.name, "a")) {
            link = m.kind == M_OPEN && has_attr(m.t, m.n, "href");
            continue;
        }
        if (m.kind == M_OPEN && rd_skipped(m.name)) {
            if (is_raw(m.name))
                i = raw_end(h, n, i, m.name);
            else
                find_end(h, n, i, m.name, &i);
            continue;
        }
        int kind = rd_kind(m.name);
        if (kind < 0)
            continue;
        int cut = depth;                        /* what it closes: open[cut] and those in it */
        if (m.kind == M_CLOSE) {
            while (cut > 1) {
                struct mark o;
                read_mark(h, n, b[open[cut - 1]].at, &o);
                if (bw_eq(o.name, m.name))
                    break;
                cut--;
            }
            if (cut <= 1)
                continue;
            cut--;
        } else {
            uint8_t last = b[open[depth - 1]].kind;
            if (depth > 1 && ((last == RK_P && h[b[open[depth - 1]].at + 1] != 'b' && h[b[open[depth - 1]].at + 1] != 'B') || (kind == RK_ITEM && last == RK_ITEM) ||
                              (kind == RK_CELL && last == RK_CELL)))
                cut--;
        }
        for (; depth > cut; depth--)
            b[open[depth - 1]].end = (uint32_t)(m.kind == M_CLOSE && depth - 1 == cut ? i : at);
        if (m.kind == M_CLOSE)
            continue;
        if (nb >= cap || depth >= RD_DEPTH)
            continue;
        struct rd_block *x = &b[nb];
        memset(x, 0, sizeof *x);
        x->at = (uint32_t)at;
        x->end = (uint32_t)n;
        x->up = open[depth - 1];
        x->kind = (uint8_t)kind;
        x->bad = b[x->up].bad || rd_around(m.name, m.t, m.n);
        if (bw_eq(m.name, "body"))
            x->bad = false;
        open[depth++] = nb++;
    }
    for (; depth > 1; depth--)
        b[open[depth - 1]].end = (uint32_t)n;
    for (int k = nb - 1; k >= 0; k--) {         /* (those in a block come after it) */
        struct rd_block *x = &b[k];
        if (x->bad)
            continue;
        x->all += x->own;
        x->all_linked += x->linked;
        int least = x->kind == RK_P || x->kind == RK_PRE ? 30 : x->kind == RK_HEAD || x->kind == RK_FIGURE ? 0x7fffffff : x->kind == RK_ITEM ? 80 : 120;
        if (x->own >= least && x->linked * 2 < x->own)
            x->para += x->own;
        if (k) {
            b[x->up].all += x->all;
            b[x->up].all_linked += x->all_linked;
            b[x->up].para += x->para;
        }
    }
    return nb;
}

/* The block with the article in it; -1: this isn't a page to read through. */
static int rd_find(const struct rd_block *b, int nb)
{
    int at = 0;
    if (b[0].para < 500)
        return -1;
    for (int k = 1; k < nb; k++)                /* marked as what it is */
        if ((b[k].kind == RK_ARTICLE || b[k].kind == RK_MAIN) && !b[k].bad && b[k].para * 2 > b[0].para && (at == 0 || b[k].para * 10 > b[at].para * 9))
            at = k;
    for (bool deeper = true; deeper;) {
        deeper = false;
        for (int k = at + 1; k < nb && b[k].at < b[at].end; k++)
            if (b[k].up == at && !b[k].bad && b[k].kind != RK_P && b[k].kind != RK_PRE && b[k].para * 100 > b[at].para * 88) {
                at = k;
                deeper = true;
                break;
            }
    }
    int paras = 0, heads = 0;
    for (int k = at; k < nb && b[k].at < b[at].end; k++) {
        paras += !b[k].bad && b[k].para && b[k].para == b[k].own;
        heads += !b[k].bad && b[k].kind == RK_HEAD && b[k].linked * 2 > b[k].own;     /* (the front of a newspaper) */
    }
    const struct rd_block *x = &b[at];
    if (x->para < 500 || x->para * 2 < x->all || x->all_linked * 5 > x->all * 2 || (paras < 3 && x->para < 1200) || (heads > 3 && heads * 2 > paras))
        return -1;
    return at;
}

struct rd_out { char *s; size_t n, cap; };
static void rd_put(struct rd_out *o, const char *s, size_t n)
{
    if (o->n + n < o->cap) {
        memcpy(o->s + o->n, s, n);
        o->n += n;
    }
}
static void rd_say(struct rd_out *o, const char *s) { rd_put(o, s, strlen(s)); }
/* An attribute as it stands, its quotes the double kind. */
static void rd_attr(struct rd_out *o, const char *name, const char *v, size_t n)
{
    rd_say(o, " ");
    rd_say(o, name);
    rd_say(o, "=\"");
    for (size_t i = 0; i < n; i++)
        v[i] == '"' ? rd_say(o, "&quot;") : rd_put(o, v + i, 1);
    rd_say(o, "\"");
}

/* What the page's head says of itself: where the value stands in the page. */
static bool rd_meta(const char *h, size_t n, const char *const *names, size_t *from, size_t *to)
{
    struct mark m;
    char v[60];
    for (; *names; names++)
        for (size_t i = 0; i < n && i < 400000;) {
            if (h[i] != '<') {
                i++;
                continue;
            }
            read_mark(h, n, i, &m);
            size_t next = m.next > i ? m.next : i + 1;
            if (m.kind == M_OPEN && bw_eq(m.name, "body"))
                break;
            if (m.kind == M_OPEN && bw_eq(m.name, "meta") && ((attr(m.t, m.n, "property", v, sizeof v) && bw_eq(v, *names)) || (attr(m.t, m.n, "name", v, sizeof v) && bw_eq(v, *names)))) {
                size_t a, b;
                if (attr_at(m.t, m.n, "content", &a, &b) && b > a) {
                    *from = (size_t)(m.t - h) + a;
                    *to = (size_t)(m.t - h) + b;
                    return true;
                }
            }
            i = m.kind == M_OPEN && is_raw(m.name) ? raw_end(h, n, next, m.name) : next;
        }
    return false;
}

/* The words of h[a..b) without its tags. */
static void rd_words(struct rd_out *o, const char *h, size_t a, size_t b)
{
    struct mark m;
    bool gap = false, any = false;
    while (a < b) {
        if (h[a] == '<') {
            read_mark(h, b, a, &m);
            a = m.next > a ? m.next : a + 1;
            gap = gap || (m.kind >= M_OPEN && rd_kind(m.name) >= 0) || (m.kind >= M_OPEN && bw_eq(m.name, "br"));
            continue;
        }
        if (bw_space(h[a])) {
            gap = true;
        } else {
            if (gap && any)
                rd_say(o, " ");
            gap = false, any = true;
            h[a] == '>' ? rd_say(o, "&gt;") : rd_put(o, h + a, 1);
        }
        a++;
    }
}

static bool rd_same(const char *a, size_t an, const char *b, size_t bn)     /* the same letters, near enough */
{
    size_t i = 0, j = 0, same = 0;
    while (i < an && j < bn) {
        if (!bw_alpha(a[i])) { i++; continue; }
        if (!bw_alpha(b[j])) { j++; continue; }
        if ((a[i] | 32) != (b[j] | 32))
            return false;
        i++, j++, same++;
    }
    return same > 3;
}

/* A picture of the article, if it is one: small ones are buttons and counters. */
static void rd_picture(struct rd_out *o, const char *t, int n, bool alone)
{
    static const char *const where[] = { "data-src", "data-original", "data-lazy-src", "src" };
    char v[80], first[BW_URL_MAX];
    size_t a = 0, b = 0;
    for (int i = 0; i < 2; i++)
        if (attr(t, n, i ? "height" : "width", v, sizeof v) && bw_digit(v[0])) {
            int px = 0;
            for (const char *p = v; bw_digit(*p) && px < 10000; p++)
                px = px * 10 + *p - '0';
            if (px < 50)
                return;
        }
    bool ok = false;
    for (int i = 0; i < 4 && !ok; i++)
        ok = attr_at(t, n, where[i], &a, &b) && b > a && !bw_starts(t + a, b - a, "data:");
    if (!ok) {                                  /* the first of several sizes */
        if (!(attr(t, n, "srcset", first, sizeof first) || attr(t, n, "data-srcset", first, sizeof first)))
            return;
        size_t k = 0, s = 0;
        while (bw_space(first[s]))
            s++;
        while (first[s + k] && !bw_space(first[s + k]))
            k++;
        if (!k)
            return;
        rd_say(o, alone ? "<div class=pic><img" : "<img");
        rd_attr(o, "src", first + s, k);
    } else {
        rd_say(o, alone ? "<div class=pic><img" : "<img");
        rd_attr(o, "src", t + a, b - a);
    }
    if (attr_at(t, n, "alt", &a, &b) && b > a)
        rd_attr(o, "alt", t + a, b - a);
    rd_say(o, alone ? "></div>" : ">");
}

/* Only the word over or under an advert? */
static bool rd_advert(const char *h, size_t from, const struct rd_block *x)
{
    char w[16];
    size_t k = 0;
    struct mark m;
    if (x->all < 2 || x->all > 13 || x->end - x->at > 4000)
        return false;
    for (size_t i = from; i < x->end && k < sizeof w - 1;)
        if (h[i] == '<') {
            read_mark(h, x->end, i, &m);
            i = m.next > i ? m.next : i + 1;
            if (m.kind == M_OPEN && rd_skipped(m.name)) {
                if (is_raw(m.name))
                    i = raw_end(h, x->end, i, m.name);
                else
                    find_end(h, x->end, i, m.name, &i);
            }
        } else {
            if ((uint8_t)h[i] > ' ')
                w[k++] = h[i];
            i++;
        }
    w[k] = 0;
    return bw_eq(w, "ad") || bw_eq(w, "ads") || bw_eq(w, "regad") || bw_eq(w, "advert") || bw_eq(w, "advertisement") || bw_eq(w, "sponsored");
}

static const char *const rd_looks[RD_LOOKS] = {  /* paper, white, night: the page, its words, its links, its small print, its lines */
    "body{background:#f8f3e6;color:#2c261c}a{color:#7a4a12}.by,.ways,figcaption{color:#857a66}.ways{border-color:#ddd2b8}blockquote{border-color:#d2c19a}pre{background:#efe7d2}",
    "body{background:#ffffff;color:#1c1e24}a{color:#2848b0}.by,.ways,figcaption{color:#747a88}.ways{border-color:#dcdfe8}blockquote{border-color:#b8c0e0}pre{background:#f2f3f7}",
    "body{background:#1d1f2a;color:#d2d4de}a{color:#98b0f4}.by,.ways,figcaption{color:#8a8ea4}.ways{border-color:#3c4054}blockquote{border-color:#565c80}pre{background:#282b3a}",
};

/* The article in h[0..n) as a page of its own, in the same character set.
 * room: RD_ROOM bytes to work in. base: what its links are beside. Its
 * length; 0: there is none (with out NULL, 1 if there is). */
static size_t rd_article(const char *h, size_t n, const char *base, int look, void *room, char *out, size_t cap)
{
    struct rd_block *b = room;
    int nb = rd_list(h, n, b, RD_ROOM / (int)sizeof *b), top = rd_find(b, nb);
    if (top < 0 || !out)
        return top >= 0;
    struct rd_out o = { out, 0, cap - 200 };
    struct mark m;
    size_t a, e, t0 = 0, t1 = 0;
    /* its title: what it says for others, or the window's without the site's name */
    static const char *const title_names[] = { "og:title", "twitter:title", NULL }, *const site_names[] = { "og:site_name", "application-name", NULL },
                      *const who_names[] = { "author", "article:author", "parsely-author", NULL }, *const day_names[] = { "article:published_time", "date", "pubdate", NULL };
    if (!rd_meta(h, n, title_names, &t0, &t1))
        for (size_t i = 0; i < n && !t1; i++)
            if (h[i] == '<' && bw_starts(h + i, n - i, "<title")) {
                read_mark(h, n, i, &m);
                t0 = m.next;
                t1 = raw_end(h, n, t0, "title");
            }
    for (size_t k = t1; k-- > t0 + 9 && t1 - k < 36;)           /* " - Name of the Site" */
        if (h[k] == ' ' && k + 2 < t1 && (h[k + 1] == '|' || h[k + 1] == '-' || h[k + 1] == ':' || (uint8_t)h[k + 1] == 0xe2 || (uint8_t)h[k + 1] == 0xc2 || bw_starts(h + k + 1, t1 - k - 1, "&"))) {
            size_t w = k + 1;
            while (w < t1 && h[w] != ' ')
                w++;
            if (w < t1 && (w < k + 5 || (h[k + 1] == '&' && h[w - 1] == ';')) && !bw_starts(h + k + 1, t1 - k - 1, "&amp;") && !bw_starts(h + k + 1, t1 - k - 1, "&quot;")) {
                t1 = k;
                break;
            }
        }
    for (int k = 0; k < nb; k++) {              /* the page's heading may say it in full */
        char said[400];
        struct rd_out words = { said, 0, sizeof said };
        if (b[k].kind != RK_HEAD || b[k].bad || b[k].end - b[k].at > 1000 || !bw_starts(h + b[k].at, n - b[k].at, "<h1"))
            continue;
        read_mark(h, n, b[k].at, &m);
        rd_words(&words, h, m.next, b[k].end);
        if (words.n > t1 - t0 && words.n < sizeof said - 8 && rd_same(said, words.n, h + t0, t1 - t0))
            t0 = m.next, t1 = b[k].end;
        break;
    }
    rd_say(&o, "<html><head><title>");
    rd_words(&o, h, t0, t1);
    rd_say(&o, "</title><base");
    rd_attr(&o, "href", base, strlen(base));
    rd_say(&o, "><style>.all{max-width:680px;margin:26px auto 50px auto;font-family:serif;font-size:18px;line-height:1.5}"
               "h1{font-size:30px;line-height:1.2;margin:4px 0 10px 0}h2{font-size:24px;line-height:1.25;margin:26px 0 8px 0}h3,h4{font-size:18px;margin:20px 0 6px 0}"
               "p{margin:0 0 16px 0}.by,.ways,figcaption{font-family:sans-serif;font-size:12px;line-height:1.5}.by{margin:0 0 22px 0}.pic{text-align:center;margin:6px 0 10px 0}"
               "img{max-width:100%;height:auto}figure{margin:16px 0}figcaption{text-align:center}blockquote{margin:16px 0 16px 10px;padding:0 0 0 16px;border-left:3px solid}"
               "pre{padding:10px;font-size:12px}.ways{border-top:1px solid;padding:8px 0 0 0;margin:30px 0 0 0}li{margin:0 0 6px 0}");
    rd_say(&o, rd_looks[look >= 0 && look < RD_LOOKS ? look : 0]);
    rd_say(&o, "</style></head><body><div class=all>");
    if (rd_meta(h, n, site_names, &a, &e)) {
        rd_say(&o, "<div class=by style=\"margin:0\"><b>");
        rd_words(&o, h, a, e);
        rd_say(&o, "</b></div>");
    }
    rd_say(&o, "<h1>");
    rd_words(&o, h, t0, t1);
    rd_say(&o, "</h1><div class=by>");
    if (rd_meta(h, n, who_names, &a, &e) && e - a < 90 && !bw_starts(h + a, e - a, "http")) {
        rd_say(&o, "By ");
        rd_words(&o, h, a, e);
        rd_say(&o, " &nbsp;&middot;&nbsp; ");
    }
    if (rd_meta(h, n, day_names, &a, &e) && e - a >= 10 && bw_digit(h[a]) && bw_digit(h[a + 1]) && bw_digit(h[a + 3]) && h[a + 4] == '-' && h[a + 7] == '-') {
        static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
        int mm = (h[a + 5] - '0') * 10 + h[a + 6] - '0';
        if (mm >= 1 && mm <= 12 && bw_digit(h[a + 8]) && bw_digit(h[a + 9])) {
            rd_put(&o, h + a + 8 + (h[a + 8] == '0'), h[a + 8] == '0' ? 1 : 2);
            rd_say(&o, " ");
            rd_say(&o, months[mm - 1]);
            rd_say(&o, " ");
            rd_put(&o, h + a, 4);
            rd_say(&o, " &nbsp;&middot;&nbsp; ");
        }
    }
    int minutes = (b[top].para + 600) / 1150;   /* about 230 words of five letters */
    char num[12];
    int k = (int)sizeof num, v = minutes < 1 ? 1 : minutes;
    num[--k] = 0;
    for (int w = v; w; w /= 10)
        num[--k] = (char)('0' + w % 10);
    rd_say(&o, num + k);
    rd_say(&o, v == 1 ? " minute to read</div>" : " minutes to read</div>");

    int next = top + 1, depth = 0;
    const char *open[64];                       /* what has been begun, to end it */
    size_t head_from = 0, head_to = 0;          /* the last heading written */
    bool in_head = false;
    size_t i = b[top].at;
    if (top) {
        read_mark(h, n, i, &m);
        i = m.next;
    }
    while (i < b[top].end && !(o.n + 3000 > o.cap)) {
        if (h[i] != '<') {
            size_t s = i;
            while (i < b[top].end && h[i] != '<')
                i++;
            rd_put(&o, h + s, i - s);
            continue;
        }
        size_t at = i;
        read_mark(h, n, i, &m);
        i = m.next > i ? m.next : i + 1;
        if (m.kind == M_TEXT) {
            rd_say(&o, "&lt;");
            i = at + 1;
            continue;
        }
        if (m.kind == M_NOTE)
            continue;
        if (m.kind == M_OPEN && rd_skipped(m.name)) {
            if (is_raw(m.name))
                i = raw_end(h, n, i, m.name);
            else
                find_end(h, n, i, m.name, &i);
            continue;
        }
        int kind = rd_kind(m.name);
        if (kind >= 0) {
            while (next < nb && b[next].at < at)
                next++;
            const struct rd_block *x = m.kind == M_OPEN && next < nb && b[next].at == at ? &b[next] : NULL;
            bool links = x && x->kind != RK_P && x->kind != RK_CELL && x->all > 40 && x->all_linked * 10 > x->all * 7 && x->para * 3 < x->all;
            char said[200];
            struct rd_out bare_head = { said, 0, sizeof said };
            if (x && x->kind == RK_HEAD)
                rd_words(&bare_head, h, m.next, x->end);
            bool again = x && x->kind == RK_HEAD && x->all && x->end - x->at < 1000 && (m.name[1] == '1' || next < top + 12) && rd_same(said, bare_head.n, h + t0, t1 - t0);
            if (x && (x->bad || links || again || (x->kind == RK_ITEM && !x->all) || rd_advert(h, m.next, x))) {
                size_t k = head_to;
                while (k < o.n && bw_space(o.s[k]))
                    k++;
                if (links && head_to && k == o.n)
                    o.n = head_from;            /* (the heading over them) */
                i = x->end > i ? x->end : i;
                continue;
            }
            bool keep = kind != RK_BOX || bw_eq(m.name, "table") || bw_eq(m.name, "tr");
            const char *name = "div";
            for (int q = 0; q < (int)(sizeof rd_blocks / sizeof rd_blocks[0]) && keep && kind != RK_ARTICLE && kind != RK_MAIN; q++)
                if (bw_eq(m.name, rd_blocks[q].name))
                    name = rd_blocks[q].name;
            if (bw_eq(m.name, "h1"))
                name = "h2";
            if (m.kind == M_CLOSE) {            /* only what was begun ends, and all that is in it */
                int k = depth;
                while (k > 0 && strcmp(open[k - 1], name))
                    k--;
                while (k && depth >= k) {
                    rd_say(&o, "</");
                    rd_say(&o, open[--depth]);
                    rd_say(&o, ">");
                }
                if (kind == RK_HEAD)
                    head_to = o.n, in_head = false;
                continue;
            }
            if (depth == 64)
                continue;
            if (kind == RK_HEAD)
                head_from = o.n, head_to = 0, in_head = true;
            open[depth++] = name;
            rd_say(&o, "<");
            rd_say(&o, name);
            if (kind == RK_CELL)
                for (int q = 0; q < 2; q++)
                    if (attr_at(m.t, m.n, q ? "rowspan" : "colspan", &a, &e))
                        rd_attr(&o, q ? "rowspan" : "colspan", m.t + a, e - a);
            if (bw_eq(m.name, "table"))
                rd_say(&o, " cellpadding=4");
            rd_say(&o, ">");
            continue;
        }
        if (bw_eq(m.name, "img") && m.kind == M_OPEN) {
            rd_picture(&o, m.t, m.n, true);
        } else if (bw_eq(m.name, "a")) {
            if (m.kind == M_CLOSE) {
                rd_say(&o, "</a>");
            } else if (attr_at(m.t, m.n, "href", &a, &e) && !bw_starts(m.t + a, e - a, "javascript:") && !(in_head && m.t[a] == '#')) {
                rd_say(&o, "<a");
                rd_attr(&o, "href", m.t + a, e - a);
                if (attr_at(m.t, m.n, "id", &a, &e) || attr_at(m.t, m.n, "name", &a, &e))
                    rd_attr(&o, "name", m.t + a, e - a);
                rd_say(&o, ">");
            }
        } else if (bw_eq(m.name, "span") || bw_eq(m.name, "sup")) {
            char v[120];
            if (m.kind == M_OPEN && attr(m.t, m.n, "class", v, sizeof v) && rd_has(v, "editsection|noprint|sr-only|visually-hidden|screen-reader")) {
                find_end(h, n, i, m.name, &i);
            } else if (m.name[1] == 'u') {
                rd_say(&o, m.kind == M_OPEN ? "<sup>" : "</sup>");
            }
        } else {
            static const char *const kept[] = { "b", "strong", "i", "em", "code", "kbd", "samp", "sub", "q", "cite", "br", "hr", "u", "s", "del", "var", "tt" };
            for (int q = 0; q < (int)(sizeof kept / sizeof kept[0]); q++)
                if (bw_eq(m.name, kept[q])) {
                    rd_say(&o, m.kind == M_OPEN ? "<" : "</");
                    rd_say(&o, kept[q]);
                    rd_say(&o, ">");
                }
        }
    }
    while (depth > 0 && o.n + 1000 < cap) {
        rd_say(&o, "</");
        rd_say(&o, open[--depth]);
        rd_say(&o, ">");
    }
    o.cap = cap;
    rd_say(&o, "<div class=ways><a href=\"about:reader?whole\">Show the whole page</a> &nbsp;&middot;&nbsp; <a href=\"about:reader?paper\">Paper</a> &nbsp; "
               "<a href=\"about:reader?white\">White</a> &nbsp; <a href=\"about:reader?night\">Night</a></div></div></body></html>");
    return o.n;
}
