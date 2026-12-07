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
 */
#include "toolbox/fonts.h"
#include "kprintf.h"

#define T_FOND FOUR_CC('F', 'O', 'N', 'D')
#define T_NFNT FOUR_CC('N', 'F', 'N', 'T')

void GetFontName(int16_t id, uint8_t *name)
{
    name[0] = 0;
    if (id == applFont)
        id = kFontSans;
    Handle h = GetResource(T_FOND, id);
    if (h)
        GetResInfo(h, NULL, NULL, name);
}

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
        int score = (d < 0 ? -d * 2 + 1 : d * 2) * 64 + __builtin_popcount((unsigned)(style & ~st));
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
    out->family = family;
    out->size = gs;
    out->style = style;
    out->synth = (uint8_t)(style & ~gst);
    return true;
}

bool fm_get(int16_t family, int16_t size, uint8_t style, struct fm_font *out)
{
    for (int i = 0; i < CACHE; i++)
        if (cache[i].used && cache[i].family == family && cache[i].size == size && cache[i].style == style) {
            *out = cache[i].f;
            if (deref(out->nfnt))
                return true;
            cache[i].used = false;              /* purged: look it up again */
        }
    int16_t fam = family == applFont ? kFontSans : family;
    if (size <= 0)
        size = 12;
    if (!lookup(fam, size, style, out) && !lookup(kFontSans, size, style, out) &&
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

int fm_draw(const struct fm_font *f, const struct fm_target *t, int x, int baseline,
            const char *str, int n, uint32_t pixel)
{
    struct strike s;
    if (!strike(f, &s))
        return 0;
    int pen = x, top = baseline - s.ascent, emb = (f->synth & bold) ? 1 : 0;
    int rowbytes = 2 * s.rw;
    for (int i = 0; n < 0 ? str[i] != 0 : i < n; i++) {
        int g = glyph(&s, (uint8_t)str[i]);
        uint16_t ow = be16(s.ow + 2 * g);
        int gx0 = be16(s.loc + 2 * g), gx1 = be16(s.loc + 2 * g + 2);
        int left = pen + s.kern + (ow >> 8);
        if (left + (gx1 - gx0) + emb > t->x0 && left < t->x1) {
            for (int r = 0; r < s.frh; r++) {
                int y = top + r;
                if (y < t->y0 || y >= t->y1)
                    continue;
                const uint8_t *row = s.image + r * rowbytes;
                uint32_t *out = t->px + (size_t)y * (size_t)t->stride;
                for (int bx = gx0; bx < gx1; bx++) {
                    if (!(row[bx >> 3] & (0x80 >> (bx & 7))))
                        continue;
                    int X = left + bx - gx0;
                    for (int e = 0; e <= emb; e++)
                        if (X + e >= t->x0 && X + e < t->x1)
                            out[X + e] = pixel;
                }
            }
        }
        pen += (ow & 0xff) + emb;
    }
    if (f->synth & underline) {
        int y = baseline + 1;
        if (y >= t->y0 && y < t->y1)
            for (int X = MAX(x, t->x0); X < MIN(pen, t->x1); X++)
                t->px[(size_t)y * (size_t)t->stride + (size_t)X] = pixel;
    }
    return pen - x;
}
