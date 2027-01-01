#pragma once
/* Earshot - the window: what it shows, and what the pointer and keys do. */

enum { DO_NONE, DO_VIEW, DO_SHOW, DO_HIT, DO_SHELF, DO_TAG, DO_ROW, DO_PLAY, DO_GET, DO_LATER, DO_DONE, DO_FOLLOW, DO_BACK, DO_SITE,
       DO_TOGGLE, DO_LESS, DO_MORE, DO_SPEED, DO_SLEEP, DO_SKIP, DO_SEEK, DO_VOLUME, DO_FIND, DO_GO, DO_SCROLL, DO_CURRENT, DO_UNKEEP, DO_REFRESH, DO_ITSELF };
static struct hot { int16_t x, y, w, h, what; int32_t arg; } hots[260];
static int nhots;
static void place(int x, int y, int w, int h, int what, int arg)
{
    if (y < VY && y + h > VY && x >= SIDE && y >= 0 && what != DO_FIND)
        h -= VY - y, y = VY;
    if (nhots < (int)ARRAY_SIZE(hots) && w > 0 && h > 0)
        hots[nhots++] = (struct hot){ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)what, arg };
}
/* The rows on the page, for the clicks and keys: the episode, and its show. */
static struct { const struct ep *e; const struct show *s; const struct item *k; int y, h; } rows[80];
static int nrows, first_row, all_rows;  /* those drawn, their first's number, and how many there are */

/* ---- drawing ---- */
static int cx0, cy0, cx1, cy1;          /* the part that may be drawn in, for the pictures */
static void clip(int x, int y, int w, int h)
{
    Rect r = { (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    cx0 = x, cy0 = y, cx1 = x + w, cy1 = y + h;
    SetPort(cv->gw);
    ClipRect(&r);
}
static bool seen(int y, int h) { return y + h > cy0 && y < cy1; }
static void words(int x, int y, const char *s, uint32_t c) { if (seen(y - 30, 40)) cv_text(x, y, s, c); }
/* One line, with "..." where it doesn't fit. The answer: its width. */
static int fit(int x, int y, int w, const char *s, uint32_t c)
{
    char t[200];
    ksnprintf(t, sizeof t, "%s", s);
    int n = (int)strlen(t);
    if (w < 12)
        return 0;
    if (cv_width(t) > w) {
        int lo = 0, hi = n;             /* the most letters that fit */
        while (lo < hi) {
            int m = (lo + hi + 1) / 2;
            if (TextWidth(t, 0, (int16_t)m) + 12 <= w)
                lo = m;
            else
                hi = m - 1;
        }
        while (lo && t[lo - 1] == ' ')
            lo--;
        t[lo] = (char)0xc9, t[lo + 1] = 0;
    }
    words(x, y, t, c);
    return cv_width(t);
}
/* In lines no wider than w: how many there are, `most` at most. c < 0: not drawn. */
static int wrap(int x, int y, int w, int lh, const char *s, int most, int64_t c)
{
    int n = 0;
    while (*s && n < most) {
        while (*s == ' ')
            s++;
        int len = (int)MIN(strlen(s), 250), k = 0, room = 0;
        if (!len)
            break;
        while (k < len) {
            int e = k + 1;
            while (e < len && s[e] != ' ')
                e++;
            if (TextWidth(s, 0, (int16_t)e) > w)
                break;
            room = k = e;
        }
        if (!room)                      /* one long word */
            for (room = 1; room < len && TextWidth(s, 0, (int16_t)(room + 1)) <= w; room++)
                ;
        if (c >= 0) {
            char t[256];
            bool more_after = n == most - 1 && s[room];
            memcpy(t, s, (size_t)room);
            t[room] = 0;
            if (more_after)
                ksnprintf(t + MAX(room - 2, 0), 4, "\xc9");
            words(x, y + n * lh, t, (uint32_t)c);
        }
        n++;
        s += room;
    }
    return n;
}
static uint32_t hue(uint32_t k, int light)      /* a colour of a show's own */
{
    static const uint32_t set[] = { 0x7a4fd8, 0x2f7fd0, 0x1f9a86, 0xd0562f, 0xc23a78, 0x8a7a1e, 0x4a66c8, 0xb0486a, 0x2e8a4e, 0xa85a1e };
    return cv_mix(set[k % ARRAY_SIZE(set)], light ? 0xffffff : 0x000000, light ? 70 : 60);
}
/* A show's picture, `side` across, with round corners; until it comes, its first letter. */
static void picture(int x, int y, int side, const char *url, const char *title)
{
    if (!seen(y, side))
        return;
    const uint32_t *p = art_of(url);
    uint32_t k = key_of(title), a = hue(k, 1), b = hue(k, 0);
    int r = MAX(side / 14, 3);
    for (int v = MAX(cy0 - y, 0); v < side && y + v < cy1; v++) {
        uint32_t flat = cv_mix(a, b, v * 256 / side);
        int sy0 = v * ART / side, sy1 = MAX((v + 1) * ART / side, sy0 + 1);
        for (int u = 0; u < side; u++) {
            if (x + u < cx0 || x + u >= cx1)
                continue;
            uint32_t c = flat;
            if (p) {
                int sx0 = u * ART / side, sx1 = MAX((u + 1) * ART / side, sx0 + 1), n = 0;
                uint32_t rr = 0, gg = 0, bb = 0;
                for (int j = sy0; j < sy1; j++)
                    for (int i = sx0; i < sx1; i++) {
                        uint32_t q = __builtin_bswap32(p[j * ART + i]);
                        rr += q >> 16 & 255, gg += q >> 8 & 255, bb += q & 255, n++;
                    }
                c = rr / (uint32_t)n << 16 | gg / (uint32_t)n << 8 | bb / (uint32_t)n;
            }
            int ex = u < r ? r - u : u >= side - r ? u - (side - r) + 1 : 0, ey = v < r ? r - v : v >= side - r ? v - (side - r) + 1 : 0;
            if (ex && ey) {             /* in a corner: 16 looks at each point */
                int in = 0;
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++) {
                        int dx = ex * 8 - i * 2 - 1, dy = ey * 8 - j * 2 - 1;
                        in += dx * dx + dy * dy <= r * r * 64;
                    }
                c = cv_mix(cv_get(x + u, y + v), c, in * 16);
            }
            cv_set(x + u, y + v, c);
        }
    }
    if (!p) {
        char t[2] = { title[0] ? title[0] : '?', 0 };
        t[0] = (char)(t[0] >= 'a' && t[0] <= 'z' ? t[0] - 32 : t[0]);
        cv_font(2, side * 6 / 10, 1);
        cv_centre(x + side / 2, y + side * 7 / 10, t, 0xffffff);
    }
}
static void triangle(int x, int y, int s, uint32_t c)   /* points right; its middle at x, y */
{
    cv_begin();
    cv_pt((x - s * 2 / 5) * 16, (y - s / 2) * 16), cv_pt((x + s * 3 / 5) * 16, y * 16), cv_pt((x - s * 2 / 5) * 16, (y + s / 2) * 16);
    cv_close();
    cv_fill(c, c);
}
static void bars(int x, int y, int s, uint32_t c) { int w = MAX(s / 4, 2); cv_rect(x - s / 2 + 1, y - s / 2, w, s, c), cv_rect(x + s / 2 - w - 1 + (s & 1), y - s / 2, w, s, c); }
static void circle(int x, int y, int r, uint32_t c0, uint32_t c1) { cv_disc(x, y, r, c0, c1); }
/* A button made of words. style 0: plain, 1: filled, 2: on a dark ground */
static int pill(int x, int y, const char *s, int style, int what, int arg)
{
    cv_font(kFontSans, 12, style == 1);
    int w = cv_width(s) + 26, h = 26;
    if (seen(y, h)) {
        if (style == 1) {
            cv_box(x, y, w, h, 13, 0x8a5cf0, 0x5e34c4);
        } else if (style == 2) {
            cv_box(x, y, w, h, 13, 0x57507a, 0x453f66);
        } else {
            cv_box(x, y, w, h, 13, 0xc9c1dd, 0xb9b0d2);
            cv_box(x + 1, y + 1, w - 2, h - 2, 12, 0xffffff, 0xf3f0fa);
        }
        cv_text(x + 13, y + 17, s, style ? 0xffffff : 0x4a3a86);
        place(x, y, w, h, what, arg);
    }
    return w + 8;
}
static void meter(int x, int y, int w, int h, uint32_t at, uint32_t all, uint32_t bed, uint32_t c)
{
    int k = all ? (int)((uint64_t)MIN(at, all) * (uint32_t)w / all) : 0;
    if (!seen(y, h))
        return;
    cv_box(x, y, w, h, h / 2, bed, bed);
    if (k > h)
        cv_box(x, y, k, h, h / 2, c, c);
}
static void lively(int x, int y, uint32_t c)    /* three little bars that move with the sound */
{
    int t = (int)TickCount(), on = pl.state == P_PLAYING && !pl.starved ? MIN(loud / 900, 12) + 2 : 2;
    for (int i = 0; i < 4; i++) {
        int h = 3 + on * (cv_sin(t * (5 + i * 2) + i * 70) + 4096) / 8192;
        cv_rect(x + i * 4, y - h, 3, h, c);
    }
}

/* ---- one episode ---- */
static int open_w(void) { return VW - PAD * 2 - 60; }
static int notes_h(const struct ep *e)
{
    cv_font(kFontSans, 13, 0);
    return wrap(0, 0, open_w(), 18, e->about, 14, -1) * 18 + 48;
}
static void row(int x, int y, int w, const struct ep *e, const struct show *s, const struct item *k, bool art, int number)
{
    bool opened = e->id == open_id;
    int h = ROW + (opened ? notes_h(e) : 0);
    if (!seen(y, h))
        return;
    if (nrows < (int)ARRAY_SIZE(rows))
        rows[nrows].e = e, rows[nrows].s = s, rows[nrows].k = k, rows[nrows].y = y, rows[nrows].h = h;
    int me = nrows++;
    if (me >= (int)ARRAY_SIZE(rows))
        return;
    (void)number;
    place(x, y, w, ROW, DO_ROW, me);
    bool mine = cur.e.id == e->id, on = mine && (pl.state == P_PLAYING || pl.state == P_OPENING);
    const struct place *p = place_of(e->id, false);
    bool done = p && p->done, half = begun(p), fresh = false;
    if (s && !k) {
        int i = show_at(s->url);
        fresh = i >= 0 && is_new(&shows[i], e);
    }
    if (opened)
        cv_box(x, y + 2, w, h - 4, 10, 0xf6f2ff, 0xf1ecfc);
    else
        cv_rect(x + 12, y + ROW - 1, w - 24, 1, 0xefecf5);
    int tx = x + 58, by = y + 31;
    /* the button */
    if (done && !mine)
        circle(x + 29, by, 16, 0xe9e5f3, 0xe0dbee);
    else
        circle(x + 29, by, 16, on ? 0xf6a14a : 0x8a5cf0, on ? 0xe07a1c : 0x5e34c4);
    if (on)
        bars(x + 29, by, 12, 0xffffff);
    else
        triangle(x + 29, by, 13, done && !mine ? 0x8d84a8 : 0xffffff);
    place(x + 11, y + 13, 36, 36, DO_PLAY, me);
    if (art) {
        const char *a = k ? k->art : s ? s->art : "";
        picture(tx, y + 9, 44, a, k ? k->show : s ? s->title : "");
        tx += 56;
    }
    /* what it is */
    char t[200], b[40];
    const struct item *q = kept_of(e->id);
    int right = x + w - 14, tw = right - tx;
    uint32_t fl = q ? q->flags : 0;
    if (fl & K_HERE) {                  /* on the disk: an arrow onto a line */
        circle(right - 8, by, 9, 0x35b078, 0x1f8c5a);
        cv_stroke(right - 8, by - 5, right - 8, by + 3, 28, 0xffffff), cv_stroke(right - 12, by, right - 8, by + 4, 28, 0xffffff), cv_stroke(right - 4, by, right - 8, by + 4, 28, 0xffffff);
        tw -= 28;
    } else if (fl & K_WANT) {
        meter(right - 60, by - 3, 60, 6, (uint32_t)(q->have / 1024), (uint32_t)(q->whole / 1024), 0xddd6ec, 0x2fa06c);
        tw -= 72;
    }
    if (mine) {
        lively(tx + tw - 18, by + 5, ACC2);
        tw -= 28;
    }
    cv_font(kFontSans, 14, fresh || mine);
    if (fresh)
        circle(tx + 4, y + 23, 4, ACC2, ACC2);
    fit(tx + (fresh ? 14 : 0), y + 28, tw - (fresh ? 14 : 0), e->title, done && !mine ? 0x9a93ae : INK);
    cv_font(kFontSans, 12, 0);
    ago(e->date, b, sizeof b);
    int o = 0;
    t[0] = 0;
    if (art)
        o += ksnprintf(t, sizeof t, "%s", k ? k->show : s ? s->title : "");
    if (b[0])
        o += ksnprintf(t + o, sizeof t - (size_t)o, "%s%s", o ? "  \xa5  " : "", b);
    uint32_t len = p && p->len ? p->len : (uint32_t)e->secs * 1000, at = mine && pl.state != P_STOPPED && pl.state != P_FAILED ? heard_ms() : half ? p->ms : 0;
    if (mine && pl.len)
        len = pl.len;
    if (done && !mine)
        ksnprintf(t + o, sizeof t - (size_t)o, "%sPlayed", o ? "  \xa5  " : "");
    else if (len) {
        mins((int)((len - MIN(at, len)) / 1000), b, sizeof b);
        ksnprintf(t + o, sizeof t - (size_t)o, "%s%s%s", o ? "  \xa5  " : "", b, half || at > 5000 ? " left" : "");
    }
    int used = fit(tx, y + 46, tw - (half ? 100 : 0), t, DIM);
    if ((half || mine) && len)
        meter(tx + used + 14, y + 40, 80, 5, at, len, 0xe2dcf0, ACC2);
    if (!opened)
        return;
    cv_font(kFontSans, 13, 0);
    int ny = y + ROW + 12, n = wrap(x + 58, ny, open_w(), 18, e->about, 14, 0x4a4560), bx = x + 58;
    ny += n * 18 - 6;
    bx += pill(bx, ny, on ? "Pause" : half ? "Carry On" : "Play", 1, DO_PLAY, me);
    bx += pill(bx, ny, fl & K_NEXT ? "Not Up Next" : "Up Next", 0, DO_LATER, me);
    bx += pill(bx, ny, fl & K_HERE ? "Delete Download" : fl & K_WANT ? "Stop Downloading" : "Download", 0, DO_GET, me);
    bx += pill(bx, ny, done ? "Not Played" : "Played", 0, DO_DONE, me);
    (void)bx;
}
static int row_h(const struct ep *e) { return ROW + (e->id == open_id ? notes_h(e) : 0); }
static void heading(int y, const char *s, const char *small)
{
    cv_font(kFontSans, 20, 1);
    words(VX + PAD, y, s, INK);
    int w = cv_width(s);
    cv_font(kFontSans, 12, 0);
    if (small)
        words(VX + PAD + w + 12, y, small, DIM);
}
/* A show as a tile: its picture, name and maker. */
enum { TILE = 132, TILE_H = TILE + 52 };
static int across(void) { return MAX((VW - PAD * 2 + 20) / (TILE + 20), 1); }
static void tile(int i, int y, const char *url, const char *title, const char *by, int what, int arg)
{
    int n = across(), gap = (VW - PAD * 2 - n * TILE) / MAX(n - 1, 1), x = VX + PAD + i % n * (TILE + gap);
    y += i / n * (TILE_H + 8);
    if (!seen(y, TILE_H))
        return;
    cv_box(x + 1, y + 3, TILE, TILE, 10, 0xe4dff0, 0xe4dff0);
    picture(x, y, TILE, url, title);
    cv_font(kFontSans, 13, 1);
    fit(x, y + TILE + 18, TILE, title, INK);
    cv_font(kFontSans, 11, 0);
    fit(x, y + TILE + 33, TILE, by, DIM);
    place(x, y, TILE, TILE_H - 8, what, arg);
}
static int tiles_h(int n) { return (n + across() - 1) / across() * (TILE_H + 8); }

/* ---- the pages ---- */
static int shelf_page(int y)            /* where to begin */
{
    char u[120];
    cv_font(kFontSans, 12, 0);
    int x = VX + PAD;
    for (int i = 0; i < (int)ARRAY_SIZE(tags); i++) {
        int w = cv_width(tags[i][0]) + 34;
        if (x + w > VX + VW - PAD)
            x = VX + PAD, y += 34;
        x += pill(x, y, tags[i][0], tag_on == i, DO_TAG, i);
    }
    y += 62;
    if (tag_on >= 0 && view == V_FIND)
        return y;
    heading(y, "A shelf to start with", "or search, above, for any of the rest");
    y += 18;
    for (int i = 0; i < (int)ARRAY_SIZE(shelf); i++) {
        ksnprintf(u, sizeof u, BBC "%s", shelf[i].file);
        int k = show_at(u);
        const char *a = k >= 0 ? shows[k].art : "";
        tile(i, y, a, shelf[i].title, shelf[i].by, DO_SHELF, i);
    }
    return y + tiles_h((int)ARRAY_SIZE(shelf)) + 20;
}
static int by_when[MAX_KEPT];
static int half_heard(void)             /* the latest first */
{
    int n = 0;
    for (int i = 0; i < nkept; i++) {
        const struct place *p = place_of(kept[i].e.id, false);
        if (!begun(p) || kept[i].e.id == cur.e.id)
            continue;
        int k = n++;
        while (k && place_of(kept[by_when[k - 1]].e.id, false)->when < p->when)
            by_when[k] = by_when[k - 1], k--;
        by_when[k] = i;
    }
    return n;
}
static struct { int16_t s, k; int64_t date; } news[MAX_SHOWS * 6];
static int all_news(void)
{
    int n = 0;
    for (int i = 0; i < nshows; i++)
        for (int k = 0; k < shows[i].nrec; k++) {
            const struct ep *e = &shows[i].rec[k];
            const struct place *p = place_of(e->id, false);
            if (e->id != open_id && ((p && p->done) || (k && e->date <= shows[i].since) || (begun(p) && e->id != cur.e.id)))
                continue;
            int j = n++;
            while (j && news[j - 1].date < e->date)
                news[j] = news[j - 1], j--;
            news[j].s = (int16_t)i, news[j].k = (int16_t)k, news[j].date = e->date;
        }
    return n;
}
static int home_page(int y)
{
    int half = half_heard(), n = all_news();
    if (!nshows && !half) {
        cv_font(kFontSans, 26, 1);
        words(VX + PAD, y + 34, "What would you like to listen to?", INK);
        cv_font(kFontSans, 14, 0);
        y += 34 + 24 + wrap(VX + PAD, y + 62, VW - PAD * 2, 20, "Follow a few shows, and their new episodes will be here each day, free, as they come out. "
                            "Whatever you stop listening to, Earshot carries on from there.", 4, DIM) * 20 + 22;
        return shelf_page(y);
    }
    if (half) {
        heading(y + 26, "Carry on listening", NULL);
        y += 40;
        int two = VW > 640 ? 2 : 1, w = (VW - PAD * 2 - (two - 1) * 14) / two;
        half = MIN(half, two * 2);
        for (int i = 0; i < half; i++) {
            const struct item *k = &kept[by_when[i]];
            const struct place *p = place_of(k->e.id, false);
            int x = VX + PAD + i % two * (w + 14), yy = y + i / two * 100;
            if (seen(yy, 88)) {
                cv_box(x, yy, w, 88, 12, 0xf3effb, 0xeae4f7);
                picture(x + 10, yy + 10, 68, k->art, k->show);
                cv_font(kFontSans, 14, 1);
                wrap(x + 90, yy + 24, w - 150, 17, k->e.title, 2, INK);
                char t[80], b[40];
                mins((int)((p->len > p->ms ? p->len - p->ms : 60000) / 1000), b, sizeof b);
                ksnprintf(t, sizeof t, "%s left", b);
                cv_font(kFontSans, 12, 0);
                int u = fit(x + 90, yy + 74, 90, t, DIM);
                meter(x + 90 + u + 12, yy + 68, w - 150 - u - 14, 5, p->ms, p->len, 0xd8cfec, ACC2);
                circle(x + w - 32, yy + 44, 18, 0x8a5cf0, 0x5e34c4);
                triangle(x + w - 32, yy + 44, 14, 0xffffff);
                place(x, yy, w, 88, DO_CURRENT, by_when[i]);
            }
        }
        y += (half + two - 1) / two * 100 + 10;
    }
    if (nshows) {
        char t[60];
        int64_t last = 0;
        for (int i = 0; i < nshows; i++)
            last = MAX(last, shows[i].looked);
        bool busy = job == J_FOLLOWED;
        for (int i = 0; i < nshows; i++)
            busy |= shows[i].wants;
        ago(last, t, sizeof t);
        heading(y + 26, "New episodes", busy ? "Looking for more\xc9" : NULL);
        y += 38;
        if (!n) {
            cv_font(kFontSans, 14, 0);
            words(VX + PAD, y + 24, "You've heard everything. Well done!", DIM);
            y += 50;
        }
    }
    n = MIN(n, 60);
    for (int i = 0; i < n; i++) {
        const struct show *s = &shows[news[i].s];
        const struct ep *e = &s->rec[news[i].k];
        row(VX + PAD - 8, y, VW - PAD * 2 + 16, e, s, NULL, true, i);
        y += row_h(e);
    }
    return y + 20;
}
static int find_page(int y)
{
    if (!asked[0] && tag_on < 0) {
        heading(y + 30, "Find a show", "by its name, who makes it, or what it's about");
        return shelf_page(y + 48);
    }
    if (tag_on >= 0) {
        heading(y + 30, tags[tag_on][0], looking ? "Looking\xc9" : "the shows most people follow");
        y = shelf_page(y + 48) - 16;
    } else {
        char t[120];
        ksnprintf(t, sizeof t, looking ? "Looking\xc9" : nhits == 1 ? "1 show" : "%d shows", nhits);
        char h[120];
        ksnprintf(h, sizeof h, "\"%s\"", asked);
        heading(y + 30, h, t);
        y += 48;
    }
    if (!nhits && !looking) {
        cv_font(kFontSans, 14, 0);
        words(VX + PAD, y + 20, "Nothing was found. Try fewer words, or the address of the show's feed.", DIM);
        return y + 60;
    }
    for (int i = 0; i < nhits; i++)
        tile(i, y, hits[i].art, hits[i].title, hits[i].author[0] ? hits[i].author : hits[i].text, DO_HIT, i);
    return y + tiles_h(nhits) + 10;
}
static int by_order[MAX_KEPT];
static int kept_with(uint32_t flags)
{
    int n = 0;
    for (int i = 0; i < nkept; i++) {
        if (!(kept[i].flags & flags) || (flags == K_NEXT && kept[i].e.id == cur.e.id))
            continue;
        int k = n++;
        while (k && kept[by_order[k - 1]].order > kept[i].order)
            by_order[k] = by_order[k - 1], k--;
        by_order[k] = i;
    }
    return n;
}
static int kept_page(int y)
{
    bool next = view == V_NEXT;
    int n = kept_with(next ? K_NEXT : K_WANT | K_HERE);
    char t[100];
    int64_t all = 0;
    for (int i = 0; i < n; i++)
        all += next ? kept[by_order[i]].e.secs : kept[by_order[i]].whole;
    if (next)
        mins((int)all, t, sizeof t);
    else {
        int64_t room = NFStoreRoom("/boot");
        ksnprintf(t, sizeof t, room >= 0 ? "%d MB, and %d MB free on the disk" : "%d MB", (int)(all >> 20), (int)(room >> 20));
    }
    heading(y + 30, next ? "Up Next" : "Downloads", n ? t : NULL);
    y += 44;
    if (!n) {
        cv_font(kFontSans, 14, 0);
        wrap(VX + PAD, y + 24, VW - PAD * 2, 20, next ? "Nothing is waiting. Click an episode, then Up Next, and it plays when this one ends."
                                                      : "Nothing is on the disk. Click an episode, then Download, to have it where there is no network.", 3, DIM);
        return y + 80;
    }
    for (int i = 0; i < n; i++) {
        const struct item *k = &kept[by_order[i]];
        row(VX + PAD - 8, y, VW - PAD * 2 + 16, &k->e, NULL, k, true, i);
        y += row_h(&k->e);
    }
    return y + 20;
}
static int show_page(int y)
{
    int x = VX + PAD, side = 150, tx = x + side + 22, w = VX + VW - PAD - tx;
    bool ours = show_at(vs.url) >= 0;
    cv_box(x + 2, y + 24, side, side, 12, 0xddd6ec, 0xddd6ec);
    picture(x, y + 20, side, vs.art, vs.title);
    cv_font(kFontSans, 24, 1);
    fit(tx, y + 42, w, vs.title, INK);
    cv_font(kFontSans, 13, 0);
    fit(tx, y + 62, w, vs.author, ACC);
    int n = wrap(tx, y + 84, w, 17, vs.text, 3, 0x4a4560);
    (void)n;
    int bx = tx, by = y + 144;
    if (neps || ours)
        bx += pill(bx, by, ours ? "Following" : "Follow", !ours, DO_FOLLOW, 0);
    if (ours)
        bx += pill(bx, by, shows[show_at(vs.url)].itself ? "Downloads New Ones" : "Download New Ones", shows[show_at(vs.url)].itself, DO_ITSELF, 0);
    if (vs.site[0])
        bx += pill(bx, by, "Website", 0, DO_SITE, 0);
    y += side + 40;
    char t[100];
    if (view_coming) {
        if (raw_n && job)
            ksnprintf(t, sizeof t, "Fetching the list of episodes\xc9 %d KB", raw_n / 1024);
        else
            ksnprintf(t, sizeof t, "Fetching the list of episodes\xc9");
    } else {
        ksnprintf(t, sizeof t, neps == 1 ? "1 episode" : "%d episodes", neps);
    }
    cv_font(kFontSans, 12, 1);
    words(x, y + 12, t, DIM);
    y += 22;
    if (view_why[0]) {
        cv_font(kFontSans, 14, 0);
        y += wrap(x, y + 20, VW - PAD * 2, 20, view_why, 4, 0xb03a2a) * 20 + 20;
    }
    int at = y;
    for (int i = 0; i < neps; i++) {
        if (filter[0] && !holds(eps[i].title, filter) && !holds(eps[i].about, filter))
            continue;
        int h = eps[i].id == open_id ? row_h(&eps[i]) : ROW;
        if (seen(at, h))
            row(VX + PAD - 8, at, VW - PAD * 2 + 16, &eps[i], &vs, NULL, false, i);
        at += h;
    }
    return at + 20;
}

/* ---- the rest of the window ---- */
static void logo(int x, int y)          /* an ear, with sound on its way to it */
{
    cv_disc(x + 11, y + 11, 11, 0x9a6cf8, 0x5a30c0);
    for (int i = 0; i < 3; i++) {
        int r = 3 + i * 3;
        for (int a = -40; a < 40; a += 8)
            cv_stroke(x + 7 + r * cv_cos(a) / 4096, y + 11 + r * cv_sin(a) / 4096, x + 7 + r * cv_cos(a + 8) / 4096, y + 11 + r * cv_sin(a + 8) / 4096, 26, 0xffffff);
    }
}
static void side(void)
{
    static const char *const names[] = { "Home", "Find Shows", "Up Next", "Downloads" };
    int nnext = kept_with(K_NEXT), ndown = kept_with(K_WANT | K_HERE), y = 62;
    clip(0, 0, SIDE, H - BAR);
    cv_rect(0, 0, SIDE, H - BAR, SIDEC);
    cv_rect(SIDE - 1, 0, 1, H - BAR, 0xd8d2e6);
    logo(16, 14);
    cv_font(kFontSans, 18, 1);
    cv_text(46, 32, "Earshot", 0x3a2a78);
    for (int i = 0; i < 4; i++, y += 30) {
        bool on = view == i;
        if (on)
            cv_box(8, y, SIDE - 17, 28, 7, 0x8a5cf0, 0x6a3fd4);
        cv_font(kFontSans, 13, on);
        cv_text(22, y + 18, names[i], on ? 0xffffff : 0x3b3450);
        int k = i == 2 ? nnext : i == 3 ? ndown : 0;
        if (k) {
            char t[8];
            ksnprintf(t, sizeof t, "%d", k);
            cv_font(kFontSans, 11, 0);
            cv_text(SIDE - 22 - cv_width(t), y + 18, t, on ? 0xe6dcff : DIM);
        }
        place(8, y, SIDE - 17, 28, DO_VIEW, i);
    }
    y += 14;
    cv_font(kFontSans, 11, 1);
    cv_text(18, y + 10, nshows ? "YOUR SHOWS" : "", 0x8d86a4);
    y += 20;
    clip(0, y, SIDE, H - BAR - y);
    int top = y, tall_side = nshows * 40;
    side_scroll = MAX(MIN(side_scroll, tall_side - (H - BAR - top)), 0);
    y -= side_scroll;
    for (int i = 0; i < nshows; i++, y += 40) {
        if (!seen(y, 40))
            continue;
        bool on = view == V_SHOW && pod_same(vs.url, shows[i].url);
        if (on)
            cv_box(8, y, SIDE - 17, 38, 7, 0xdcd1f6, 0xd2c5f0);
        picture(14, y + 4, 30, shows[i].art, shows[i].title);
        int w = SIDE - 66;
        if (shows[i].nnew) {
            char t[8];
            ksnprintf(t, sizeof t, "%d", shows[i].nnew);
            cv_font(kFontSans, 11, 1);
            int tw = cv_width(t) + 12;
            cv_box(SIDE - 16 - tw, y + 11, tw, 17, 8, 0xf6a14a, 0xe07a1c);
            cv_text(SIDE - 10 - tw, y + 23, t, 0xffffff);
            w -= tw + 6;
        }
        cv_font(kFontSans, 12, 0);
        fit(52, y + 23, w, shows[i].title, 0x3b3450);
        place(8, MAX(y, top), SIDE - 17, 38, DO_SHOW, i);
    }
    clip(0, 0, W, H);
}
static void head(void)
{
    cv_rect(SIDE, 0, W - SIDE, TB, 0xfaf8fd);
    cv_rect(SIDE, TB - 1, W - SIDE, 1, 0xe0dbea);
    int x = SIDE + PAD;
    if (view == V_SHOW)
        x += pill(x, 12, "Back", 0, DO_BACK, 0) + 4;
    /* the search field: a round one, with its glass */
    int w = MIN(W - x - PAD, 420), y = 11, h = 28;
    cv_box(x, y, w, h, 14, typing ? 0x8a5cf0 : 0xc9c1dd, typing ? 0x6a3fd4 : 0xb9b0d2);
    cv_box(x + 1, y + 1, w - 2, h - 2, 13, 0xffffff, 0xffffff);
    cv_disc(x + 15, y + 13, 5, 0x8d86a4, 0x8d86a4);
    cv_disc(x + 15, y + 13, 4, 0xffffff, 0xffffff);
    cv_stroke(x + 18, y + 16, x + 22, y + 20, 32, 0x8d86a4);
    cv_font(kFontSans, 13, 0);
    char *s = view == V_SHOW ? filter : find;
    bool any = s[0] != 0;
    int at = MIN(find_field.caret, (int)strlen(s));
    const char *from = s;
    while (typing && at > 0 && TextWidth(from, 0, (int16_t)at) > w - 50)
        from++, at--;
    clip(x + 26, y, w - 40, h);
    cv_text(x + 28, y + 19, any ? from : typing ? "" : view == V_SHOW ? "Look through these episodes" : "Search for a show, or paste its address", any ? INK : 0xa29bb6);
    if (typing)
        cv_rect(x + 28 + TextWidth(from, 0, (int16_t)at), y + 6, 1, h - 12, INK);
    clip(0, 0, W, H);
    place(x, y, w, h, DO_FIND, 0);
}
static int seek_x, seek_w, vol_x, dragging, drag_at;    /* dragging: DO_SEEK, DO_VOLUME or DO_SCROLL */
static void round_arrow(int x, int y, bool back, const char *n)
{
    int d = back ? -1 : 1;
    for (int a = 0; a < 208; a += 13)
        cv_stroke(x + d * 11 * cv_sin(a) / 4096, y - 11 * cv_cos(a) / 4096, x + d * 11 * cv_sin(a + 13) / 4096, y - 11 * cv_cos(a + 13) / 4096, 30, 0xe8e2ff);
    cv_begin();
    cv_pt((x - d * 1) * 16, (y - 16) * 16), cv_pt((x + d * 6) * 16, (y - 11) * 16), cv_pt((x - d * 1) * 16, (y - 6) * 16);
    cv_close();
    cv_fill(0xe8e2ff, 0xe8e2ff);
    cv_font(kFontSans, 10, 1);
    cv_centre(x, y + 5, n, 0xe8e2ff);
}
static void player(void)
{
    int y = H - BAR;
    char t[80], a[20], b[20];
    for (int i = 0; i < BAR; i++)
        cv_rect(0, y + i, W, 1, cv_mix(0x3d3568, 0x211b3c, i * 256 / BAR));
    cv_rect(0, y, W, 1, 0x5b518c);
    bool any = cur.e.url[0] != 0;
    int cx = W / 2 + 10, tw = cx - 170 - 96;
    if (any) {
        picture(14, y + 14, 64, cur.art, cur.show);
        place(0, y, 90 + tw, BAR, DO_CURRENT, -1);
        cv_font(kFontSans, 13, 1);
        int n = wrap(90, y + 32, tw, 16, cur.e.title, 2, 0xffffff);
        cv_font(kFontSans, 12, 0);
        const char *w = pl.state == P_FAILED ? pl.why : pl.state == P_OPENING ? "Connecting\xc9" : pl.state == P_PLAYING && pl.starved ? "Waiting for more\xc9" : cur.show;
        fit(90, y + 34 + n * 16, tw, w, pl.state == P_FAILED ? 0xffb09a : 0xb8aee0);
    } else {
        cv_font(kFontSans, 13, 0);
        cv_text(20, y + 50, "Nothing is playing", 0x9a90c4);
    }
    bool on = pl.state == P_PLAYING || (pl.state == P_OPENING && !pl.pause_first);
    round_arrow(cx - 58, y + 30, true, "15");
    place(cx - 78, y + 8, 40, 42, DO_LESS, 0);
    circle(cx, y + 30, 21, any ? 0xffffff : 0x7a72a0, any ? 0xd9d0f2 : 0x6a628e);
    if (on)
        bars(cx, y + 30, 16, 0x3a2a78);
    else
        triangle(cx, y + 30, 18, 0x3a2a78);
    place(cx - 24, y + 6, 48, 48, DO_TOGGLE, 0);
    round_arrow(cx + 58, y + 30, false, "30");
    place(cx + 38, y + 8, 40, 42, DO_MORE, 0);
    /* where it is */
    uint32_t len = pl.len ? pl.len : (uint32_t)cur.e.secs * 1000, at = any && pl.state != P_STOPPED && pl.state != P_FAILED ? heard_ms() : 0;
    if (any && (pl.state == P_STOPPED || pl.state == P_FAILED) && begun(place_of(cur.e.id, false)))
        at = place_of(cur.e.id, false)->ms;
    if (dragging == DO_SEEK && len)
        at = (uint32_t)((uint64_t)len * (uint32_t)MIN(MAX(drag_at - seek_x, 0), seek_w) / (uint32_t)MAX(seek_w, 1));
    seek_x = cx - 130, seek_w = 260;
    clock_of(at, a, sizeof a);
    clock_of(len > at ? len - at : 0, b, sizeof b);
    ksnprintf(t, sizeof t, "-%s", b);
    cv_font(kFontSans, 11, 0);
    if (any) {
        cv_text(seek_x - 10 - cv_width(a), y + 75, a, 0xc8bff0);
        cv_text(seek_x + seek_w + 10, y + 75, t, 0xc8bff0);
    }
    cv_box(seek_x, y + 69, seek_w, 6, 3, 0x17122e, 0x2a2348);
    if (any && len) {
        if (pl.net && pl.total > 0) {   /* how much has come */
            int64_t from = pl.sound + (pl.total - pl.sound) * at / len, to = cb_base + cb_n;
            int x0 = (int)((uint64_t)at * (uint32_t)seek_w / len), x1 = (int)(MIN(to, pl.total) * seek_w / pl.total);
            if (to > from && x1 > x0 + 2)
                cv_box(seek_x + x0, y + 69, x1 - x0, 6, 3, 0x5e548a, 0x6a5f98);
        }
        int k = (int)((uint64_t)MIN(at, len) * (uint32_t)seek_w / len);
        if (k > 5)
            cv_box(seek_x, y + 69, k, 6, 3, 0xffb765, 0xf08a2c);
        circle(seek_x + k, y + 72, 7, 0xffffff, 0xd8cff0);
        place(seek_x - 6, y + 60, seek_w + 12, 24, DO_SEEK, 0);
    }
    /* speed, sleep, loudness */
    int x = MAX(cx + 190, W - 236);
    ksnprintf(t, sizeof t, pl.percent % 10 ? "%d.%02d\x78" : "%d.%d\x78", pl.percent / 100, pl.percent % 10 ? pl.percent % 100 : pl.percent / 10 % 10);
    x += pill(x, y + 17, t, pl.percent != 100 ? 1 : 2, DO_SPEED, 0);
    if (sleep_kind > 0)
        ksnprintf(t, sizeof t, "Sleep %d", MAX((int)((int32_t)(sleep_at - TickCount()) / 3600) + 1, 1));
    else
        ksnprintf(t, sizeof t, sleep_kind ? "Sleep: End" : "Sleep");
    pill(x, y + 17, t, sleep_kind ? 1 : 2, DO_SLEEP, 0);
    vol_x = MAX(cx + 190, W - 236) + 24;
    int vy = y + 66;
    cv_begin();                         /* a loudspeaker */
    cv_pt((vol_x - 22) * 16, (vy - 3) * 16), cv_pt((vol_x - 18) * 16, (vy - 3) * 16), cv_pt((vol_x - 13) * 16, (vy - 7) * 16);
    cv_pt((vol_x - 13) * 16, (vy + 7) * 16), cv_pt((vol_x - 18) * 16, (vy + 3) * 16), cv_pt((vol_x - 22) * 16, (vy + 3) * 16);
    cv_close();
    cv_fill(0xc8bff0, 0xc8bff0);
    cv_box(vol_x, vy - 3, 110, 6, 3, 0x17122e, 0x2a2348);
    cv_box(vol_x, vy - 3, MAX(110 * volume / 256, 6), 6, 3, 0xb9a6ff, 0x8f74f0);
    circle(vol_x + 110 * volume / 256, vy, 6, 0xffffff, 0xd8cff0);
    place(vol_x - 8, vy - 12, 126, 24, DO_VOLUME, 0);
}
static void thumb(int *y, int *h)
{
    *h = MAX(VH * VH / MAX(tall, 1), 36);
    *y = VY + (int)((int64_t)(VH - *h) * scroll / MAX(tall - VH, 1));
}
static void draw(void)
{
    nhots = nrows = 0;
    clip(VX, VY, VW, VH);
    cv_rect(VX, VY, VW + SB, VH, PAGE);
    int y = VY - scroll, end = view == V_HOME ? home_page(y) : view == V_FIND ? find_page(y) : view == V_SHOW ? show_page(y) : kept_page(y);
    tall = end - y;
    if (scroll > MAX(tall - VH, 0)) {
        scroll = MAX(tall - VH, 0);
        app_dirty = true;               /* again, where there is something */
    }
    clip(0, 0, W, H);
    cv_rect(W - SB, VY, SB, VH, 0xf6f4fa);
    if (tall > VH) {
        int ty, th;
        thumb(&ty, &th);
        cv_box(W - SB + 3, ty + 2, SB - 6, th - 4, 4, 0xc4bbdd, 0xb4a9d2);
        place(W - SB, VY, SB, VH, DO_SCROLL, 0);
    }
    head();
    side();
    player();
    if (status[0]) {                    /* a few words, over the foot of the page for a while */
        cv_font(kFontSans, 13, 0);
        int w = MIN(cv_width(status) + 40, VW - 40), x = VX + (VW - w) / 2;
        cv_box(x, H - BAR - 46, w, 32, 16, 0x4a4278, 0x332b5a);
        fit(x + 20, H - BAR - 25, w - 38, status, 0xffffff);
    }
}

/* ---- what is done ---- */
static void row_item(int i, struct item *it)
{
    if (rows[i].k)
        *it = *rows[i].k;
    else
        make_item(it, rows[i].s, rows[i].e);
}
static void scroll_to(int y)
{
    scroll = MAX(MIN(y, tall - VH), 0);
    app_dirty = true;
}
static void do_row(int what, int i)
{
    static struct item it;
    if (i >= nrows)
        return;
    row_item(i, &it);
    uint64_t id = it.e.id;
    if (what == DO_ROW) {
        open_id = open_id == id ? 0 : id;
    } else if (what == DO_PLAY) {
        if (cur.e.id == id && pl.state != P_STOPPED && pl.state != P_FAILED)
            toggle();
        else {
            struct item *k = kept_of(id);
            if (k && k->flags & K_NEXT)
                k->flags &= ~(uint32_t)K_NEXT, dirty_kept = true;
            const struct place *p = place_of(id, false);
            if (p && p->done)
                mark(id, false);
            start_item(&it, false);
        }
    } else if (what == DO_LATER) {
        struct item *k = kept_of(id);
        if (k && k->flags & K_NEXT) {
            k->flags &= ~(uint32_t)K_NEXT;
            drop_unused();
        } else if ((k = keep(&it)) != NULL) {
            k->flags |= K_NEXT, k->order = next_order++;
        }
        dirty_kept = true;
    } else if (what == DO_GET) {
        struct item *k = kept_of(id);
        if (k && k->flags & (K_HERE | K_WANT))
            undownload(k);
        else if (online())
            want_download(&it);
    } else if (what == DO_DONE) {
        const struct place *p = place_of(id, false);
        mark(id, !(p && p->done));
        drop_unused();
    }
    app_dirty = true;
}
static const int speeds[] = { 80, 100, 125, 150, 175, 200 };
static const int sleeps[] = { 15, 30, 45, 60, -1 };
static void set_sleep(int k)
{
    sleep_kind = k;
    sleep_at = TickCount() + (uint32_t)MAX(k, 0) * 3600;
    app_dirty = true;
}
static void set_speed(int p)
{
    play_speed(p);
    dirty_shows = true;
    app_dirty = true;
}
static void show_current(void)          /* the page of the show in the player */
{
    static struct pod_found f;
    if (!cur.surl[0])
        return;
    memset(&f, 0, sizeof f);
    ksnprintf(f.url, sizeof f.url, "%s", cur.surl);
    ksnprintf(f.title, sizeof f.title, "%s", cur.show);
    ksnprintf(f.art, sizeof f.art, "%s", cur.art);
    view_url(&f);
    open_id = cur.e.id;
}
static void on_shelf(int i)
{
    static struct pod_found f;
    memset(&f, 0, sizeof f);
    ksnprintf(f.url, sizeof f.url, BBC "%s", shelf[i].file);
    ksnprintf(f.title, sizeof f.title, "%s", shelf[i].title);
    ksnprintf(f.author, sizeof f.author, "%s", shelf[i].by);
    view_url(&f);
}
static void drag(int x, int y)
{
    (void)y;
    if (dragging == DO_VOLUME)
        set_volume((x - vol_x) * 256 / 110), dirty_shows = true;
    else if (dragging == DO_SEEK)
        drag_at = x;
    else if (dragging == DO_SCROLL) {
        int ty, th;
        thumb(&ty, &th);
        scroll_to((int)((int64_t)(y - VY - drag_at) * (tall - VH) / MAX(VH - th, 1)));
    }
    if (dragging)
        app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    const struct hot *h = NULL;
    for (int i = nhots; i-- > 0 && !h;)
        if (x >= hots[i].x && x < hots[i].x + hots[i].w && y >= hots[i].y && y < hots[i].y + hots[i].h &&
            !(hots[i].x >= SIDE && (hots[i].y + hots[i].h > VY && y < VY && hots[i].what != DO_FIND && hots[i].what != DO_BACK)))
            h = &hots[i];
    dragging = 0;
    bool was = typing;
    typing = false;
    if (was)
        app_dirty = true;
    if (!h || (y >= H - BAR && h->y < H - BAR - 1))
        return;
    int a = h->arg;
    switch (h->what) {
    case DO_VIEW: back_to = a; go_view(a); if (a == V_FIND) asked[0] = 0, tag_on = -1, nhits = 0, typing = true, find[0] = 0, find_field.caret = 0; break;
    case DO_SHOW: view_followed(a); break;
    case DO_HIT: view_url(&hits[a]); break;
    case DO_SHELF: on_shelf(a); break;
    case DO_TAG: by_tag(a); break;
    case DO_ROW:
        if (clicks == 2)
            do_row(DO_PLAY, a);
        else
            do_row(DO_ROW, a);
        break;
    case DO_PLAY: case DO_GET: case DO_LATER: case DO_DONE: do_row(h->what, a); break;
    case DO_FOLLOW: follow(); break;
    case DO_ITSELF: {
        int i = show_at(vs.url);
        if (i >= 0)
            shows[i].itself = !shows[i].itself, dirty_shows = true,
            say(shows[i].itself ? "New episodes of this show will be on the disk, ready." : "New episodes of this show won't be downloaded by themselves.");
        break;
    }
    case DO_BACK: go_view(back_to); break;
    case DO_SITE: if (!web_open("Earshot", vs.site)) say("Navigator couldn't be opened."); break;
    case DO_TOGGLE: toggle(); break;
    case DO_LESS: skip(-15000); break;
    case DO_MORE: skip(30000); break;
    case DO_SPEED:
        for (int i = 1; i < (int)ARRAY_SIZE(speeds); i++)
            if (speeds[i] == pl.percent) {
                set_speed(speeds[i + 1 < (int)ARRAY_SIZE(speeds) ? i + 1 : 1]);
                return;
            }
        set_speed(100);
        break;
    case DO_SLEEP:
        for (int i = 0; i < (int)ARRAY_SIZE(sleeps); i++)
            if (sleeps[i] == sleep_kind) {
                set_sleep(i + 1 < (int)ARRAY_SIZE(sleeps) ? sleeps[i + 1] : 0);
                return;
            }
        set_sleep(15);
        break;
    case DO_CURRENT:
        if (a < 0)
            show_current();
        else if (a < nkept) {
            static struct item it;
            it = kept[a];
            start_item(&it, false);
        }
        break;
    case DO_FIND:
        typing = true;
        find_field = (struct app_field){ view == V_SHOW ? filter : find, view == V_SHOW ? (int)sizeof filter : (int)sizeof find, 0 };
        find_field.caret = (int)strlen(find_field.s);
        break;
    case DO_SEEK: case DO_VOLUME:
        dragging = h->what;
        drag_at = x;
        drag(x, y);
        break;
    case DO_SCROLL: {
        int ty, th;
        thumb(&ty, &th);
        dragging = DO_SCROLL;
        drag_at = y >= ty && y < ty + th ? y - ty : th / 2;
        drag(x, y);
        break;
    }
    }
    app_dirty = true;
}
static void release(int x, int y)
{
    (void)y;
    if (dragging == DO_SEEK) {
        uint32_t len = pl.len ? pl.len : 0;
        go_to((uint32_t)((uint64_t)len * (uint32_t)MIN(MAX(x - seek_x, 0), seek_w) / (uint32_t)MAX(seek_w, 1)));
        note_place(true);
    }
    if (dragging)
        app_dirty = true;
    dragging = 0;
}
static void wheel(int x, int y, int n)
{
    if (x < SIDE && y < H - BAR)
        side_scroll += n * 40, app_dirty = true;
    else
        scroll_to(scroll + n * 60);
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (typing) {
        if (ch == '\r' || ch == 3) {
            if (view == V_SHOW)
                typing = false;
            else
                search();
        } else if (ch == 27) {
            typing = false;
            if (view == V_SHOW)
                filter[0] = 0;
        } else {
            app_field_key(&find_field, ch);
        }
        app_dirty = true;
        return;
    }
    int at = -1;
    for (int i = 0; i < nrows; i++)
        if (rows[i].e->id == open_id)
            at = i;
    if (ch == ' ') {
        toggle();
    } else if (ch == 28) {
        skip(-15000);
    } else if (ch == 29) {
        skip(30000);
    } else if (ch == 30 || ch == 31) {          /* the row above, or below */
        int to = at < 0 ? 0 : at + (ch == 31 ? 1 : -1);
        if (to >= 0 && to < nrows) {
            open_id = rows[to].e->id;
            if (rows[to].y < VY + 10)
                scroll_to(scroll + rows[to].y - VY - 20);
            else if (rows[to].y + ROW + 200 > VY + VH)
                scroll_to(scroll + rows[to].y + ROW + 220 - VY - VH);
        }
    } else if ((ch == '\r' || ch == 3) && at >= 0) {
        do_row(DO_PLAY, at);
    } else if (ch == 11 || ch == 12) {
        scroll_to(scroll + (ch == 12 ? VH - 60 : 60 - VH));
    } else if (ch == 1 || ch == 4) {
        scroll_to(ch == 1 ? 0 : tall);
    } else if (ch == 27 && view == V_SHOW) {
        go_view(back_to);
    }
    app_dirty = true;
}

/* ---- menus ---- */
enum { M_FILE = 129, M_EDIT, M_PLAY, M_EPISODE, M_SHOW };
static int open_row(void)
{
    for (int i = 0; i < nrows; i++)
        if (rows[i].e->id == open_id)
            return i;
    return -1;
}
static void menus(void)
{
    MenuHandle file = GetMenuHandle(M_FILE), edit = GetMenuHandle(M_EDIT), play = GetMenuHandle(M_PLAY), epi = GetMenuHandle(M_EPISODE), sh = GetMenuHandle(M_SHOW);
    uint8_t t[60];
#define ON(m, i, c) ((c) ? EnableItem(m, i) : DisableItem(m, i))
    ON(file, 3, nshows), ON(file, 5, nshows);
    for (int i = 3; i <= 5; i++)
        ON(edit, (int16_t)i, typing);
    bool live = pl.state == P_PLAYING || pl.state == P_PAUSED;
    SetMenuItemText(play, 1, nf_pstr(t, pl.state == P_PLAYING ? "Pause" : "Play"));
    ON(play, 1, cur.e.url[0] || next_up()), ON(play, 2, live), ON(play, 3, live), ON(play, 4, next_up() != NULL), ON(play, 5, cur.e.url[0]);
    for (int i = 0; i < 6; i++)
        CheckItem(play, (int16_t)(7 + i), pl.percent == speeds[i]);
    for (int i = 0; i < 5; i++)
        CheckItem(play, (int16_t)(14 + i), sleep_kind == sleeps[i]);
    int r = open_row();
    const struct item *k = r >= 0 ? kept_of(rows[r].e->id) : NULL;
    const struct place *p = r >= 0 ? place_of(rows[r].e->id, false) : NULL;
    for (int i = 1; i <= 4; i++)
        ON(epi, (int16_t)i, r >= 0);
    CheckItem(epi, 2, k && k->flags & K_NEXT);
    CheckItem(epi, 3, k && k->flags & (K_HERE | K_WANT));
    CheckItem(epi, 4, p && p->done);
    bool heard = false;
    for (int i = 0; i < nkept; i++) {
        const struct place *q = place_of(kept[i].e.id, false);
        heard |= kept[i].flags & K_HERE && q && q->done;
    }
    ON(epi, 6, heard);
    int s = view == V_SHOW ? show_at(vs.url) : -1;
    ON(sh, 1, view == V_SHOW && (neps || s >= 0)), ON(sh, 2, s >= 0), ON(sh, 3, view == V_SHOW && neps), ON(sh, 5, view == V_SHOW && vs.site[0]);
    ON(sh, 6, view == V_SHOW);
    CheckItem(sh, 1, s >= 0);
    CheckItem(sh, 2, s >= 0 && shows[s].itself);
}
static void copy_text(const char *s)
{
    int n = (int)strlen(s);
    Ptr p = NewPtr(n + 1);
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}
static void paste(void)
{
    uint32_t off;
    Handle h = NewHandle(0);
    int32_t n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    for (int32_t i = 0; i < MIN(n, 600); i++) {
        uint8_t c = ((const uint8_t *)G(rd32(h)))[i];
        app_field_key(&find_field, c < 32 ? 0 : c);
    }
    if (h)
        DisposeHandle(h);
}
static int listed;
static void listed_one(void *ctx, const char *title, const char *url, const char *folder)
{
    (void)ctx, (void)folder;
    if (nshows == MAX_SHOWS || show_at(url) >= 0 || strlen(url) >= sizeof shows[0].url)
        return;
    struct show *s = &shows[nshows++];
    memset(s, 0, sizeof *s);
    ksnprintf(s->url, sizeof s->url, "%s", url);
    ksnprintf(s->title, sizeof s->title, "%s", title[0] ? title : pod_bare(url));
    s->since = now_utc() - 7 * 86400;
    s->wants = true;
    listed++;
}
static void read_list(const FSSpec *spec)
{
    static char text[262144], utf[262144];
    int16_t ref;
    if (FSpOpenDF(spec, fsRdPerm, &ref)) {
        say("That file couldn't be read.");
        return;
    }
    int32_t n = sizeof text;
    OSErr e = FSRead(ref, &n, text);
    FSClose(ref);
    listed = 0;
    int k = e && e != eofErr ? -1 : pr_opml(utf, pr_to_utf8(text, n, "", utf, sizeof utf), listed_one, NULL);
    char t[100];
    ksnprintf(t, sizeof t, k < 0 ? "That isn't a list of shows (an OPML file)." : listed == 1 ? "1 show added." : "%d shows added.", listed);
    dirty_shows = true;
    go_view(V_HOME);
    say(t);
}
static void write_list(void)
{
    static char text[262144];
    uint8_t q[60], name[60];
    StandardFileReply r;
    StandardPutFile(nf_pstr(q, "Save the list of shows as:"), nf_pstr(name, "My Shows.opml"), &r);
    if (!r.sfGood)
        return;
    int n = ksnprintf(text, sizeof text, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<opml version=\"2.0\">\n<head><title>Earshot</title></head>\n<body>\n");
    for (int i = 0; i < nshows && n < (int)sizeof text - 9000; i++) {
        static char t[700], u[4000];
        pr_xml(t, sizeof t, shows[i].title, tk_roman);
        pr_xml(u, sizeof u, shows[i].url, tk_roman);
        n += ksnprintf(text + n, sizeof text - (size_t)n, "<outline type=\"rss\" text=\"%s\" xmlUrl=\"%s\"/>\n", t, u);
    }
    n += ksnprintf(text + n, sizeof text - (size_t)n, "</body>\n</opml>\n");
    say(app_write(&r.sfFile, text, n, app->creator, FOUR_CC('T', 'E', 'X', 'T')) ? "It couldn't be saved there." : "The list is saved. Other podcast programs can read it too.");
}
static void to_find(void)
{
    if (view != V_FIND)
        go_view(V_FIND);
    typing = true;
    find_field = (struct app_field){ find, sizeof find, (int)strlen(find) };
}
static void command(int menu, int item)
{
    if (menu == M_FILE) {
        if (item == 1)
            to_find();
        else if (item == 2) {
            StandardFileReply g;
            StandardGetFile(NULL, -1, NULL, &g);
            if (g.sfGood)
                read_list(&g.sfFile);
        } else if (item == 3)
            write_list();
        else if (item == 5) {
            if (online())
                look_all();
        } else if (item == 7)
            app_quit = true;
    } else if (menu == M_EDIT && typing) {
        if (item == 3 || item == 4)
            copy_text(find_field.s);
        if (item == 3)
            find_field.s[0] = 0, find_field.caret = 0;
        if (item == 5)
            paste();
    } else if (menu == M_PLAY) {
        if (item == 1)
            toggle();
        else if (item == 2)
            skip(-15000);
        else if (item == 3)
            skip(30000);
        else if (item == 4)
            note_place(true), play_next();
        else if (item == 5)
            show_current();
        else if (item >= 7 && item <= 12)
            set_speed(speeds[item - 7]);
        else if (item >= 14 && item <= 18)
            set_sleep(sleep_kind == sleeps[item - 14] ? 0 : sleeps[item - 14]);
    } else if (menu == M_EPISODE) {
        int r = open_row();
        if (item == 6) {
            int n = 0;
            for (int i = 0; i < nkept; i++) {
                const struct place *q = place_of(kept[i].e.id, false);
                if (kept[i].flags & K_HERE && q && q->done && kept[i].e.id != cur.e.id)
                    undownload(&kept[i]), n++, i = -1;
            }
            char t[80];
            ksnprintf(t, sizeof t, n == 1 ? "1 download deleted." : "%d downloads deleted.", n);
            say(t);
        } else if (r >= 0) {
            do_row(item == 1 ? DO_PLAY : item == 2 ? DO_LATER : item == 3 ? DO_GET : DO_DONE, r);
        }
    } else if (menu == M_SHOW) {
        int s = show_at(vs.url);
        if (item == 1)
            follow();
        else if (item == 2 && s >= 0)
            shows[s].itself = !shows[s].itself, dirty_shows = true;
        else if (item == 3) {
            for (int i = 0; i < neps; i++)
                if (i < 200 || place_of(eps[i].id, false))      /* (the oldest of a thousand say nothing new by it) */
                    mark(eps[i].id, true);
            drop_unused();
        } else if (item == 5)
            web_open("Earshot", vs.site);
        else if (item == 6)
            copy_text(vs.url), say("The show's address is on the clipboard.");
    }
    app_dirty = true;
}

/* ---- time goes by ---- */
static void tick(void)
{
    playing_say(pl.state == P_PLAYING ? cur.e.title : "", cur.show);
    static uint32_t drawn, looked;
    static int was_state;
    uint32_t now = TickCount();
    play_step();
    feed_step();
    dir_step();
    art_step();
    dl_step();
    if (pl.state != was_state)
        was_state = pl.state, app_dirty = true;
    if (pl.state == P_PLAYING && pl.over && (int32_t)(now - play_tick) > (int32_t)(bframes[MAX(play_buf, 0)] * 60 / (uint32_t)MAX(out_rate, 1)))
        over();
    if (pl.state == P_PLAYING && now - drawn >= 12)
        drawn = now, app_dirty = true;
    if (pl.state == P_OPENING && pl.net && F_BUSY(&aud) && now - drawn >= 20)
        drawn = now, app_dirty = true;
    note_place(false);
    if (sleep_kind > 0 && (int32_t)(now - sleep_at) >= 0) {
        sleep_kind = 0;
        if (pl.state == P_PLAYING)
            toggle();
        say("Good night.");
    }
    if (status[0] && now - status_at > 60 * 12)
        status[0] = 0, app_dirty = true;
    if (now - save_at > 60 * 20) {
        save_at = now;
        save_all();
    }
    if (nshows && now - looked > 60 * 60 * 30) {        /* every half an hour */
        looked = now;
        NetInfo n;
        NetGetInfo(&n);
        if (n.ready)
            look_all();
        else
            looked = now - 60 * 60 * 30 + 60 * 20;
    }
}
static bool closing(void)
{
    note_place(true);
    play_stop();
    fetch_stop(&feed), fetch_stop(&art_f), fetch_stop(&dir[0]), fetch_stop(&dir[1]);
    dl_drop();
    io_free = true;
    dirty_kept = true;
    save_all();
    return true;
}
static void start(void)
{
    if (!(io_mem = NewPtr(IO_MAX)) || !(eps_mem = NewPtr(MAX_EPS * (int32_t)sizeof(struct ep)))) {
        SysBeep(10);
        ExitToShell();
    }
    io = Gn(io_mem, IO_MAX);
    eps = Gn(eps_mem, MAX_EPS * sizeof(struct ep));
    int32_t n = load_file("Places", places, sizeof places);
    nplaces = n > 0 ? n / (int)sizeof places[0] : 0;
    load_shows();
    load_kept();
    for (int i = 0; i < nkept; i++)     /* a download that was cut short begins again */
        if (kept[i].flags & K_WANT)
            kept[i].have = 0;
    count();
    struct item *k = last_id ? kept_of(last_id) : NULL;
    if (k) {                            /* there it is again, waiting to go on */
        cur = *k;
        pl.state = P_STOPPED;
    }
    drop_unused();
    save_at = TickCount();
}
static void resized(void) { app_dirty = true; }
int main(void)
{
    static struct app a = {
        .name = "Earshot", .creator = FOUR_CC('N', 'f', 'E', 's'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 880, .minh = 460, .resized = resized, .period = 1, .background = true,
        .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command,
        .close = closing, .wheel = wheel, .open = read_list,
    };
    return app_run(&a);
}
