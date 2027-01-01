/*
 * Font Manager - original implementation.
 *
 * NFNT layout (bytes): fontType, firstChar, lastChar, widMax, kernMax,
 * nDescent, fRectWidth, fRectHeight, owTLoc (at 16), ascent, descent,
 * leading, rowWords (16-bit each, 26 bytes), then the bit image
 * (rowWords * fRectHeight words), the location table and, at
 * 16 + 2 * owTLoc, the offset/width table (lastChar - firstChar + 3 words
 * each; offset/width 0xFFFF = missing; the entry after lastChar is the
 * missing-character symbol).
 *
 * FOND: 52-byte header (family ID at 2), then the font association table:
 * count - 1, then {size, style, NFNT id} entries.
 *
 * 'NGRY' (Ninefold's own resource, same ID as the NFNT it smooths; made by
 * tools/mksystem.py): u16 version 1, i16 first, i16 last, i16 ascent,
 * i16 descent, u16 count = last - first + 1, then count records {u32 offset
 * of the pixels from the resource start (0xFFFFFFFF: none), u8 width,
 * u8 height, i8 left bearing, i8 rows above the baseline}, then the pixels:
 * 4-bit coverage, high nibble first, rows padded to a byte. Advances and
 * all metrics come from the NFNT, so smooth and 1-bit text line up.
 */
#include "toolbox/fonts.h"
#include "kprintf.h"

#define T_FOND FOUR_CC('F', 'O', 'N', 'D')
#define T_NFNT FOUR_CC('N', 'F', 'N', 'T')
#define T_NGRY FOUR_CC('N', 'G', 'R', 'Y')

void GetFontName(int16_t id, uint8_t *name)
{
    name[0] = 0;
    if (id == applFont)
        id = kFontSans;
    Handle h = GetResource(T_FOND, id);
    if (h)
        GetResInfo(h, NULL, NULL, name);
}

/* Names programs ask for that Ninefold has no fonts by (0.63): each
 * gives the Ninefold family that plays its role, as tools/mksystem.py
 * numbers them (the classic family numbers). Ninefold's choice: none of
 * these fonts is in Ninefold, a family installed under the name itself
 * comes first, and GetFontName still gives the Ninefold family's own
 * name. Liberation Serif, Sans and Mono (Ninefold Serif,
 * Grotesque, Typewriter) have the widths of Times New Roman, Arial and
 * Courier New, so text set for those lays out as it should. */
static const struct { const char *name; int16_t family; } roles[] = {
    { "Chicago", 0 },         { "Charcoal", 0 },
    { "New York", 2 },        { "Palatino", 2 },
    { "Geneva", 3 },
    { "Monaco", 4 },
    { "Times", 20 },          { "Times New Roman", 20 },
    { "Helvetica", 21 },      { "Arial", 21 },
    { "Courier", 22 },        { "Courier New", 22 },
};

void GetFNum(const uint8_t *name, int16_t *id)
{
    *id = 0;
    int n = CountResources(T_FOND);
    for (int i = 1; i <= n; i++) {
        Handle h = GetIndResource(T_FOND, (int16_t)i);
        uint8_t nm[256];
        int16_t rid;
        if (!h)
            continue;
        GetResInfo(h, &rid, NULL, nm);
        if (pstr_equal(nm, name)) {
            *id = rid;
            return;
        }
    }
    /* No family by that name: a classic name finds the family in its role. */
    for (unsigned i = 0; i < sizeof roles / sizeof roles[0]; i++) {
        uint8_t r[64];
        size_t k = strlen(roles[i].name);
        r[0] = (uint8_t)k;
        memcpy(r + 1, roles[i].name, k);
        if (pstr_equal(r, name) && GetResource(T_FOND, roles[i].family)) {
            *id = roles[i].family;
            return;
        }
    }
}

/* Association table entry closest to the request; returns the NFNT id. */
static int16_t pick(Handle fond, int16_t size, uint8_t style, int16_t *got_size, uint8_t *got_style)
{
    const uint8_t *f = HandleBytes(fond);
    Size len = GetHandleSize(fond);
    if (!f || len < 54)
        return 0;
    int n = (int16_t)be16(f + 52) + 1;
    int best = -1, best_score = 1 << 30;
    for (int i = 0; i < n && 54 + 6 * i + 6 <= len; i++) {
        const uint8_t *e = f + 54 + 6 * i;
        int sz = (int16_t)be16(e), st = (int16_t)be16(e + 2);
        if (st & ~style)
            continue;                           /* has a style we did not ask for */
        int d = sz - size;
        /* nearest size (larger before smaller), then fewest synthetic
         * styles; italic counts double, as only bold is drawn synthetically */
        int miss = style & ~st;
        int score = (d < 0 ? -d * 2 + 1 : d * 2) * 64 + __builtin_popcount((unsigned)miss) + ((miss & italic) ? 1 : 0);
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    if (best < 0)
        return 0;
    const uint8_t *e = f + 54 + 6 * best;
    *got_size = (int16_t)be16(e);
    *got_style = (uint8_t)be16(e + 2);
    return (int16_t)be16(e + 4);
}

bool RealFont(int16_t family, int16_t size)
{
    struct fm_font f;
    return fm_get(family, size, normal, &f) && f.size == size;
}

#define CACHE 16
static struct { int16_t family, size; uint8_t style; struct fm_font f; bool used; } cache[CACHE];
static int cache_next;

void fm_flush(void)
{
    for (int i = 0; i < CACHE; i++)
        cache[i].used = false;
}

static bool lookup(int16_t family, int16_t size, uint8_t style, struct fm_font *out)
{
    Handle fond = GetResource(T_FOND, family);
    if (!fond)
        return false;
    int16_t gs = 0;
    uint8_t gst = 0;
    int16_t id = pick(fond, size, style, &gs, &gst);
    Handle nfnt = id ? GetResource(T_NFNT, id) : 0;
    if (!nfnt || GetHandleSize(nfnt) < 26)
        return false;
    out->nfnt = nfnt;
    out->grey = GetResource(T_NGRY, id);
    if (out->grey && GetHandleSize(out->grey) < 12)
        out->grey = 0;
    out->family = family;
    out->size = gs;
    out->style = style;
    out->synth = (uint8_t)(style & ~gst);
    return true;
}

/* ---- the system font choice ---- */
/* grow: points added to the size asked for, where that strike exists, so
 * a face with short lower-case letters matches the others (0.75: Book's
 * 14 has the same x-height as Ninefold System's 12). */
static const struct { const char *name; int16_t family; uint8_t style, grow; } sysfonts[] = {
    { "Ninefold System", systemFont, normal },  /* Inter SemiBold */
    { "Grotesque", 21, bold },                  /* Ninefold Grotesque Bold */
    { "Book", 2, bold, 2 },                     /* Ninefold Book Bold */
    { "Rounded", 240, normal },
    { "Casual", 241, normal },
    { "Future", 242, normal },
    { "Pixel", 243, normal },
    { "Arcade", 244, normal },
};
static int sysfont;
static bool sysfont_raw;

int fm_sysfont_count(void) { return (int)(sizeof sysfonts / sizeof sysfonts[0]); }
const char *fm_sysfont_name(int i) { return i >= 0 && i < fm_sysfont_count() ? sysfonts[i].name : ""; }
int fm_sysfont_index(void) { return sysfont; }

int fm_sysfont_find(const char *name)
{
    for (int i = 0; i < fm_sysfont_count(); i++)
        if (!strcmp(sysfonts[i].name, name))
            return i;
    return -1;
}

void fm_sysfont_font(int i, int16_t *family, uint8_t *style)
{
    if (i < 0 || i >= fm_sysfont_count())
        i = 0;
    *family = sysfonts[i].family;
    *style = sysfonts[i].style;
}

void fm_sysfont_raw(bool on)
{
    if (on != sysfont_raw && sysfont) {
        sysfont_raw = on;
        fm_flush();                         /* the cache holds family 0 as one or the other */
    }
    sysfont_raw = on;
}

bool fm_sysfont_choose(int i)
{
    if (i < 0 || i >= fm_sysfont_count())
        return false;
    if (i && !GetResource(T_FOND, sysfonts[i].family))
        return false;
    sysfont = i;
    fm_flush();
    return true;
}

bool fm_get(int16_t family, int16_t size, uint8_t style, struct fm_font *out)
{
    for (int i = 0; i < CACHE; i++)
        if (cache[i].used && cache[i].family == family && cache[i].size == size && cache[i].style == style) {
            *out = cache[i].f;
            if (deref(out->nfnt) && (!out->grey || deref(out->grey)))
                return true;
            cache[i].used = false;              /* purged: look it up again */
        }
    int16_t fam = family == applFont ? kFontSans : family;
    if (size <= 0)
        size = 12;
    bool found = false;
    if (fam == systemFont && sysfont && !sysfont_raw) {
        uint8_t st = (uint8_t)(style | sysfonts[sysfont].style);
        found = (sysfonts[sysfont].grow && lookup(sysfonts[sysfont].family, (int16_t)(size + sysfonts[sysfont].grow), st, out)) ||
                lookup(sysfonts[sysfont].family, size, st, out);
    }
    if (!found && !lookup(fam, size, style, out) && !lookup(kFontSans, size, style, out) &&
        !lookup(systemFont, size, style, out))
        return false;
    int i = cache_next++ % CACHE;
    cache[i].family = family;
    cache[i].size = size;
    cache[i].style = style;
    cache[i].f = *out;
    cache[i].used = true;
    return true;
}

/* ---- NFNT access ---- */
struct strike {
    const uint8_t *d;
    int first, last, kern, frh, ascent, descent, leading, rw, widmax;
    const uint8_t *image, *loc, *ow;
};

static bool strike(const struct fm_font *f, struct strike *s)
{
    const uint8_t *d = f->nfnt ? HandleBytes(f->nfnt) : NULL;
    if (!d)
        return false;
    Size len = GetHandleSize(f->nfnt);
    s->d = d;
    s->first = (int16_t)be16(d + 2);
    s->last = (int16_t)be16(d + 4);
    s->widmax = (int16_t)be16(d + 6);
    s->kern = (int16_t)be16(d + 8);
    s->frh = (int16_t)be16(d + 14);
    s->ascent = (int16_t)be16(d + 18);
    s->descent = (int16_t)be16(d + 20);
    s->leading = (int16_t)be16(d + 22);
    s->rw = (int16_t)be16(d + 24);
    s->image = d + 26;
    s->loc = s->image + 2 * s->rw * s->frh;
    s->ow = d + 16 + 2 * be16(d + 16);
    int n = s->last - s->first + 3;
    if (s->last < s->first || s->frh <= 0 || s->rw <= 0 ||
        s->loc + 2 * n > d + len || s->ow + 2 * n > d + len)
        return false;
    return true;
}

/* Glyph index for c: itself, or the missing-character symbol. */
static int glyph(const struct strike *s, uint8_t c)
{
    if (c >= s->first && c <= s->last && be16(s->ow + 2 * (c - s->first)) != 0xffff)
        return c - s->first;
    return s->last - s->first + 1;
}

void fm_metrics(const struct fm_font *f, struct fm_metrics *m)
{
    struct strike s;
    if (!strike(f, &s)) {
        m->ascent = m->descent = m->leading = m->widmax = 0;
        return;
    }
    m->ascent = s.ascent;
    m->descent = s.descent;
    m->leading = s.leading;
    m->widmax = s.widmax + ((f->synth & bold) ? 1 : 0);
}

static int advance(const struct fm_font *f, const struct strike *s, uint8_t c)
{
    return (be16(s->ow + 2 * glyph(s, c)) & 0xff) + ((f->synth & bold) ? 1 : 0);
}

int fm_char_width(const struct fm_font *f, uint8_t c)
{
    struct strike s;
    return strike(f, &s) ? advance(f, &s, c) : 0;
}

int fm_text_width(const struct fm_font *f, const char *str, int n)
{
    struct strike s;
    if (!strike(f, &s))
        return 0;
    int w = 0;
    for (int i = 0; n < 0 ? str[i] != 0 : i < n; i++)
        w += advance(f, &s, (uint8_t)str[i]);
    return w;
}

/* ---- 'NGRY' access ---- */
struct greymap {
    const uint8_t *d;
    Size len;
    int first, last;
};

static bool greymap(const struct fm_font *f, struct greymap *g)
{
    const uint8_t *d = f->grey ? HandleBytes(f->grey) : NULL;
    if (!d)
        return false;
    g->d = d;
    g->len = GetHandleSize(f->grey);
    g->first = (int16_t)be16(d + 2);
    g->last = (int16_t)be16(d + 4);
    return be16(d) == 1 && g->last >= g->first && 12 + 8 * (Size)(g->last - g->first + 1) <= g->len;
}

/* The greymap glyph for c, or NULL (then the NFNT glyph is drawn). */
static const uint8_t *grey_glyph(const struct greymap *g, uint8_t c, int *w, int *h, int *left, int *above)
{
    if (c < g->first || c > g->last)
        return NULL;
    const uint8_t *r = g->d + 12 + 8 * (c - g->first);
    uint32_t off = be32(r);
    *w = r[4];
    *h = r[5];
    *left = (int8_t)r[6];
    *above = (int8_t)r[7];
    if (off == 0xffffffff || off + (uint32_t)((*w + 1) / 2) * (uint32_t)*h > (uint32_t)g->len)
        return NULL;
    return g->d + off;
}

/* One pixel of coverage cov (0-255) at X,y; caller checked the clip. */
static inline void put(const struct fm_target *t, uint32_t *p, int cov, uint32_t pixel)
{
    switch (t->mode) {
    case FM_SET:
        if (cov >= 128)
            *p = pixel;
        break;
    case FM_COVER:
        if ((uint32_t)cov > *p)
            *p = (uint32_t)cov;
        break;
    case FM_BLEND:
        if (cov >= 255) {
            *p = pixel;
        } else {
            uint32_t o = *p, r = 0;
            for (int sh = 0; sh < 32; sh += 8) {
                int a = (int)((o >> sh) & 0xff), b = (int)((pixel >> sh) & 0xff);
                r |= (uint32_t)(a + ((b - a) * cov + 127) / 255) << sh;
            }
            *p = r;
        }
        break;
    }
}

bool fm_smooth_text = true;

int fm_draw(const struct fm_font *f, const struct fm_target *t, int x, int baseline,
            const char *str, int n, uint32_t pixel)
{
    struct strike s;
    if (!strike(f, &s))
        return 0;
    struct greymap gm = { 0 };
    bool smooth = fm_smooth_text && t->mode != FM_SET && greymap(f, &gm);
    int pen = x, top = baseline - s.ascent, emb = (f->synth & bold) ? 1 : 0;
    int rowbytes = 2 * s.rw;
    for (int i = 0; n < 0 ? str[i] != 0 : i < n; i++) {
        uint8_t c = (uint8_t)str[i];
        int g = glyph(&s, c);
        uint16_t ow = be16(s.ow + 2 * g);
        int gw, gh, gl, ga;
        const uint8_t *gp = smooth ? grey_glyph(&gm, c, &gw, &gh, &gl, &ga) : NULL;
        if (gp && gw) {
            /* coverage of the glyph, widened by emb for synthetic bold:
             * the larger of the pixel and its left neighbours */
            int left = pen + gl, gtop = baseline - ga, rb = (gw + 1) / 2;
            for (int r = 0; r < gh; r++) {
                int y = gtop + r;
                if (y < t->y0 || y >= t->y1)
                    continue;
                const uint8_t *row = gp + r * rb;
                uint32_t *out = t->px + (size_t)y * (size_t)t->stride;
                for (int gx = 0; gx < gw + emb; gx++) {
                    int X = left + gx;
                    if (X < t->x0 || X >= t->x1)
                        continue;
                    int v = 0;
                    for (int e = 0; e <= emb; e++) {
                        int sx = gx - e;
                        if (sx >= 0 && sx < gw) {
                            int lv = (row[sx >> 1] >> ((sx & 1) ? 0 : 4)) & 15;
                            if (lv > v)
                                v = lv;
                        }
                    }
                    if (v)
                        put(t, out + X, v * 17, pixel);
                }
            }
        } else {
            int gx0 = be16(s.loc + 2 * g), gx1 = be16(s.loc + 2 * g + 2);
            int left = pen + s.kern + (ow >> 8);
            if (left + (gx1 - gx0) + emb > t->x0 && left < t->x1) {
                for (int r = 0; r < s.frh; r++) {
                    int y = top + r;
                    if (y < t->y0 || y >= t->y1)
                        continue;
                    const uint8_t *row = s.image + r * rowbytes;
                    uint32_t *out = t->px + (size_t)y * (size_t)t->stride;
                    for (int X = left; X < left + (gx1 - gx0) + emb; X++) {
                        if (X < t->x0 || X >= t->x1)
                            continue;
                        bool on = false;
                        for (int e = 0; e <= emb && !on; e++) {
                            int bx = gx0 + X - left - e;
                            on = bx >= gx0 && bx < gx1 && (row[bx >> 3] & (0x80 >> (bx & 7)));
                        }
                        if (on)
                            put(t, out + X, 255, pixel);
                    }
                }
            }
        }
        pen += (ow & 0xff) + emb;
    }
    if (f->synth & underline) {
        int y = baseline + 1;
        if (y >= t->y0 && y < t->y1)
            for (int X = MAX(x, t->x0); X < MIN(pen, t->x1); X++)
                put(t, t->px + (size_t)y * (size_t)t->stride + (size_t)X, 255, pixel);
    }
    return pen - x;
}
