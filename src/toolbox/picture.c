/*
 * QuickDraw pictures - original implementation (see picture.h). The
 * opcodes and their data are those "Inside Macintosh: Imaging With
 * QuickDraw", appendix A ("Picture Opcodes") documents.
 *
 * Playing: the opcodes call the ordinary QuickDraw routines on the current
 * port, with every coordinate mapped from the picture's frame to the
 * destination rectangle. The port's pen, text, patterns, colours and clip
 * are saved first and put back after.
 *
 * Recording: while a picture is open in a port (its picSave field), the
 * drawing routines in quickdraw.c call pic_rec_* instead of drawing. Each
 * records the state the drawing depends on, where it differs from what
 * the picture has so far, then the drawing opcode.
 */
#include "toolbox/picture.h"
#include "toolbox/print.h"
#include "toolbox/qdint.h"
#include "toolbox/resource.h"
#include "toolbox/fonts.h"
#include "kprintf.h"

/* The state a picture starts with when it is played (and so the state a
 * recording assumes at its start). */
struct pic_state {
    Point pn_size, ov_size;
    int16_t pn_mode, tx_font, tx_mode, tx_size;
    uint8_t tx_face;
    Pattern pn_pat, bk_pat, fill_pat;
    RGBColor fg, bk;
};

static void initial_state(struct pic_state *s)
{
    memset(s, 0, sizeof *s);
    s->pn_size = (Point){ 1, 1 };
    s->pn_mode = patCopy;
    s->tx_mode = srcOr;
    memset(s->pn_pat.pat, 0xff, 8);
    memset(s->fill_pat.pat, 0xff, 8);
    s->bk = (RGBColor){ 0xffff, 0xffff, 0xffff };
}

/* ================= recording ================= */

static struct {
    GrafPtr port;
    PicHandle pic;
    uint8_t *buf;
    uint32_t len, cap;
    bool oom;
    struct pic_state st;
    Rect frame, clip;
    bool clip_known;
} rec;

static void put(const void *p, uint32_t n)
{
    if (rec.oom)
        return;
    if (rec.len + n > rec.cap) {
        uint32_t cap = rec.cap ? rec.cap * 2 : 1024;
        while (cap < rec.len + n)
            cap *= 2;
        uint8_t *b = qd_alloc(cap);
        if (!b) {
            rec.oom = true;
            return;
        }
        if (rec.len)
            memcpy(b, rec.buf, rec.len);
        qd_free(rec.buf);
        rec.buf = b;
        rec.cap = cap;
    }
    memcpy(rec.buf + rec.len, p, n);
    rec.len += n;
}

static void put8(int v) { uint8_t b = (uint8_t)v; put(&b, 1); }
static void put16(int v) { uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v }; put(b, 2); }
static void put32(uint32_t v) { put16((int)(v >> 16)); put16((int)(v & 0xffff)); }
static void put_pt(Point p) { put16(p.v); put16(p.h); }
static void put_rect(const Rect *r) { put16(r->top); put16(r->left); put16(r->bottom); put16(r->right); }
static void op(int o)
{
    if (rec.len & 1)
        put8(0);                                /* version 2: opcodes start on a word */
    put16(o);
}

bool pic_recording(void)
{
    GrafPtr p = qd_port();
    return rec.pic && p && p == rec.port && rd32(p + gpPicSave) == rec.pic;
}

static bool same_rgb(const RGBColor *a, const RGBColor *b)
{
    return a->red == b->red && a->green == b->green && a->blue == b->blue;
}

static void sync_clip(void)
{
    RgnHandle c = rd32(rec.port + gpClipRgn);
    Rect r = { -32767, -32767, 32767, 32767 };
    if (c && deref(c))
        GetRegionBounds(c, &r);
    /* A picture holds only what is inside its frame, and a wide-open clip
     * overflows when the picture is scaled (Inside Macintosh warns of it,
     * and other readers refuse it), so the clip is kept to the frame. */
    if (!SectRect(&r, &rec.frame, &r))
        r = (Rect){ rec.frame.top, rec.frame.left, rec.frame.top, rec.frame.left };
    if (rec.clip_known && EqualRect(&r, &rec.clip))
        return;
    rec.clip = r;
    rec.clip_known = true;
    op(0x0001);                                 /* clipRgn: a rectangular region */
    put16(10);
    put_rect(&r);
}

static void sync_colors(void)
{
    RGBColor fg, bk;
    GetForeColor(&fg);
    GetBackColor(&bk);
    if (!same_rgb(&fg, &rec.st.fg)) {
        rec.st.fg = fg;
        op(0x001A);
        put16(fg.red); put16(fg.green); put16(fg.blue);
    }
    if (!same_rgb(&bk, &rec.st.bk)) {
        rec.st.bk = bk;
        op(0x001B);
        put16(bk.red); put16(bk.green); put16(bk.blue);
    }
}

static void sync_pat(int opcode, Pattern *have, const Pattern *want)
{
    if (!memcmp(have->pat, want->pat, 8))
        return;
    *have = *want;
    op(opcode);
    put(want->pat, 8);
}

static void sync_pen(void)
{
    Point sz = { (int16_t)rd16(rec.port + gpPnSize), (int16_t)rd16(rec.port + gpPnSize + 2) };
    if (sz.v != rec.st.pn_size.v || sz.h != rec.st.pn_size.h) {
        rec.st.pn_size = sz;
        op(0x0007);
        put_pt(sz);
    }
    int16_t mode = (int16_t)rd16(rec.port + gpPnMode);
    if (mode != rec.st.pn_mode) {
        rec.st.pn_mode = mode;
        op(0x0008);
        put16(mode);
    }
    Pattern p;
    qd_get_pat(gpPnPat, &p);
    sync_pat(0x0009, &rec.st.pn_pat, &p);
}

static void sync_text(void)
{
    int16_t font = (int16_t)rd16(rec.port + gpTxFont), mode = (int16_t)rd16(rec.port + gpTxMode);
    int16_t size = (int16_t)rd16(rec.port + gpTxSize);
    uint8_t face = rd8(rec.port + gpTxFace);
    if (font != rec.st.tx_font) { rec.st.tx_font = font; op(0x0003); put16(font); }
    if (face != rec.st.tx_face) { rec.st.tx_face = face; op(0x0004); put8(face); }
    if (mode != rec.st.tx_mode) { rec.st.tx_mode = mode; op(0x0005); put16(mode); }
    if (size != rec.st.tx_size) { rec.st.tx_size = size; op(0x000D); put16(size); }
}

/* the state a verb draws with */
static void sync_for(int verb, const Pattern *fill)
{
    sync_clip();
    sync_colors();
    if (verb <= 1) {
        sync_pen();
    } else if (verb == 2) {
        Pattern p;
        qd_get_pat(gpBkPat, &p);
        sync_pat(0x0002, &rec.st.bk_pat, &p);
    } else if (verb == 4 && fill) {
        sync_pat(0x000A, &rec.st.fill_pat, fill);
    }
}

void pic_rec_shape(int kind, int verb, const Rect *r, int a, int b, const Pattern *fill)
{
    sync_for(verb, fill);
    static const int base[] = { 0x30, 0x40, 0x50, 0x60 };
    if (kind == PIC_RRECT && (b != rec.st.ov_size.v || a != rec.st.ov_size.h)) {
        rec.st.ov_size = (Point){ (int16_t)b, (int16_t)a };     /* ovSize: height, width */
        op(0x000B);
        put_pt(rec.st.ov_size);
    }
    op(base[kind] + verb);
    put_rect(r);
    if (kind == PIC_ARC) {
        put16(a);
        put16(b);
    }
}

static void rect_cb(const Rect *r, void *ctx)
{
    int verb = *(int *)ctx;
    pic_rec_shape(PIC_RECT, verb, r, 0, 0, verb == 4 ? &rec.st.fill_pat : NULL);
}

void pic_rec_rgn(int verb, RgnHandle rgn, const Pattern *fill)
{
    if (!rgn || !deref(rgn))
        return;
    if (rd16(deref(rgn)) == 10) {               /* a rectangle: exact */
        Rect r;
        GetRegionBounds(rgn, &r);
        sync_for(verb, fill);
        op(0x0080 + verb);
        put16(10);
        put_rect(&r);
        return;
    }
    /* Ninefold's region data means nothing to other readers: the rectangles */
    if (verb == 4 && fill)
        sync_pat(0x000A, &rec.st.fill_pat, fill);
    if (verb == 0) {                            /* the frame, painted with the pen */
        RgnHandle in = NewRgn();
        if (!in)
            return;
        CopyRgn(rgn, in);
        InsetRgn(in, (int16_t)rd16(rec.port + gpPnSize + 2), (int16_t)rd16(rec.port + gpPnSize));
        DiffRgn(rgn, in, in);
        int paint = 1;
        qd_rgn_rects(in, rect_cb, &paint);
        DisposeRgn(in);
        return;
    }
    qd_rgn_rects(rgn, rect_cb, &verb);
}

void pic_rec_poly(int verb, PolyHandle poly, const Pattern *fill)
{
    if (!poly || !deref(poly))
        return;
    uint32_t n = rd16(deref(poly));
    if (n < 10 || n > (uint32_t)GetHandleSize(poly))
        return;
    sync_for(verb, fill);
    op(0x0070 + verb);
    put(G(deref(poly)), n);
}

void pic_rec_line(Point from, Point to)
{
    sync_for(1, NULL);
    op(0x0020);
    put_pt(from);
    put_pt(to);
}

void pic_rec_text(Point at, const uint8_t *text, int count)
{
    sync_clip();
    sync_colors();
    sync_text();
    while (count > 0) {
        int n = count > 255 ? 255 : count;
        op(0x0028);                             /* longText: location, count, characters */
        put_pt(at);
        put8(n);
        put(text, (uint32_t)n);
        at.h = (int16_t)(at.h + TextWidth(text, 0, (int16_t)n));
        text += n;
        count -= n;
    }
}

/* PackBits: n bytes of `in` as runs (-k+1: the next byte k times) and
 * literals (k-1: the next k bytes), as the Toolbox's PackBits writes them. */
static void put_packbits(const uint8_t *in, int n)
{
    int i = 0;
    while (i < n) {
        int run = 1;
        while (i + run < n && run < 128 && in[i + run] == in[i])
            run++;
        if (run >= 3) {
            put8(1 - run);
            put8(in[i]);
            i += run;
            continue;
        }
        int lit = 0;                            /* up to the next run of 3 */
        while (i + lit < n && lit < 128) {
            if (i + lit + 2 < n && in[i + lit] == in[i + lit + 1] && in[i + lit] == in[i + lit + 2])
                break;
            lit++;
        }
        put8(lit - 1);
        put(in + i, (uint32_t)lit);
        i += lit;
    }
}

void pic_rec_pixels(const uint32_t *px, int w, int h, const Rect *dst, int mode)
{
    if (w <= 0 || h <= 0 || w > 0x3fff / 4)
        return;
    int rb = w * 4;
    bool packed = rb >= 8;                      /* rows under 8 bytes are never packed */
    sync_clip();
    sync_colors();
    op(0x009A);                                 /* DirectBitsRect */
    put32(0x000000ff);                          /* baseAddr (ignored) */
    put16(0x8000 | rb);                         /* a PixMap's rowBytes */
    Rect b = { 0, 0, (int16_t)h, (int16_t)w };
    put_rect(&b);
    put16(0);                                   /* pmVersion */
    put16(packed ? 4 : 1);                      /* packType 4: planes, PackBits; 1: as they are */
    put32(0);                                   /* packSize */
    put32(0x00480000); put32(0x00480000);       /* 72 dpi */
    put16(16);                                  /* pixelType: RGBDirect */
    put16(32);                                  /* pixelSize */
    put16(3); put16(8);                         /* cmpCount, cmpSize */
    put32(0); put32(0); put32(0);               /* planeBytes, pmTable, pmReserved */
    put_rect(&b);                               /* srcRect */
    put_rect(dst);
    put16(mode);
    uint8_t *planes = packed ? qd_alloc((size_t)w * 3) : NULL;
    if (packed && !planes) {
        rec.oom = true;
        return;
    }
    for (int y = 0; y < h; y++) {
        const uint32_t *row = px + (size_t)y * (size_t)w;
        if (!packed) {
            for (int x = 0; x < w; x++) {
                uint8_t q[4] = { 0, (uint8_t)(row[x] >> 16), (uint8_t)(row[x] >> 8), (uint8_t)row[x] };
                put(q, 4);
            }
            continue;
        }
        for (int x = 0; x < w; x++) {           /* red plane, green plane, blue plane */
            planes[x] = (uint8_t)(row[x] >> 16);
            planes[w + x] = (uint8_t)(row[x] >> 8);
            planes[2 * w + x] = (uint8_t)row[x];
        }
        uint32_t at = rec.len;                  /* the byte count, then the row */
        if (rb > 250) put16(0); else put8(0);
        put_packbits(planes, w * 3);
        if (!rec.oom) {
            uint32_t c = rec.len - at - (rb > 250 ? 2 : 1);
            if (rb > 250) {
                rec.buf[at] = (uint8_t)(c >> 8);
                rec.buf[at + 1] = (uint8_t)c;
            } else {
                rec.buf[at] = (uint8_t)c;
            }
        }
    }
    qd_free(planes);
}

PicHandle OpenPicture(const Rect *frame)
{
    GrafPtr port = qd_port();
    if (!port || !frame || rec.pic)
        return 0;                               /* one picture at a time */
    PicHandle pic = NewHandle(10);
    if (!pic)
        return 0;
    memset(&rec, 0, sizeof rec);
    rec.port = port;
    rec.pic = pic;
    rec.frame = *frame;
    initial_state(&rec.st);
    put16(0);                                   /* picSize, set by ClosePicture */
    put_rect(frame);
    op(0x0011);                                 /* version 2 */
    put16(0x02ff);
    op(0x0C00);                                 /* header: extended version 2 */
    put16(-2);
    put16(0);
    put32(0x00480000); put32(0x00480000);       /* 72 dpi */
    put_rect(frame);
    put32(0);
    wr32(port + gpPicSave, pic);
    HidePen();
    return pic;
}

void ClosePicture(void)
{
    if (!rec.pic)
        return;
    op(0x00FF);
    PicHandle pic = rec.pic;
    if (rec.port && rd32(rec.port + gpPicSave) == pic) {
        wr32(rec.port + gpPicSave, 0);
        GrafPtr saved = qd_port();
        SetPort(rec.port);
        ShowPen();
        SetPort(saved);
    }
    if (!rec.oom) {
        rec.buf[0] = (uint8_t)(rec.len >> 8);   /* picSize: the low 16 bits, as on the Mac */
        rec.buf[1] = (uint8_t)rec.len;
        SetHandleSize(pic, (Size)rec.len);
        if (!MemError())
            memcpy(G(deref(pic)), rec.buf, rec.len);
    }
    qd_free(rec.buf);
    memset(&rec, 0, sizeof rec);
}

/* The Print Manager's way of closing a picture: the recording itself,
 * not a handle in the application's heap (print.h). */
bool pic_take(uint8_t **buf, uint32_t *len)
{
    if (!rec.pic)
        return false;
    op(0x00FF);
    PicHandle pic = rec.pic;
    if (rec.port && rd32(rec.port + gpPicSave) == pic) {
        wr32(rec.port + gpPicSave, 0);
        GrafPtr saved = qd_port();
        SetPort(rec.port);
        ShowPen();
        SetPort(saved);
    }
    DisposeHandle(pic);
    bool ok = !rec.oom && rec.buf;
    if (ok) {
        rec.buf[0] = (uint8_t)(rec.len >> 8);
        rec.buf[1] = (uint8_t)rec.len;
        *buf = rec.buf;
        *len = rec.len;
    } else {
        qd_free(rec.buf);
    }
    memset(&rec, 0, sizeof rec);
    return ok;
}

void KillPicture(PicHandle pic)
{
    if (pic)
        DisposeHandle(pic);
}

PicHandle GetPicture(int16_t id) { return GetResource(FOUR_CC('P', 'I', 'C', 'T'), id); }

void PicComment(int16_t kind, int16_t size, Handle data)
{
    if (!pic_recording())
        return;
    if (size <= 0 || !data || !deref(data)) {
        op(0x00A0);
        put16(kind);
        return;
    }
    if (size > GetHandleSize(data))
        size = (int16_t)GetHandleSize(data);
    op(0x00A1);
    put16(kind);
    put16(size);
    put(G(deref(data)), (uint32_t)size);
}

/* ================= playing ================= */

struct rd {
    const uint8_t *p;
    uint32_t n, i;
    bool bad;
};

static uint8_t g8(struct rd *r)
{
    if (r->i + 1 > r->n) { r->bad = true; return 0; }
    return r->p[r->i++];
}
static uint16_t g16(struct rd *r)
{
    if (r->i + 2 > r->n) { r->bad = true; r->i = r->n; return 0; }
    uint16_t v = be16(r->p + r->i);
    r->i += 2;
    return v;
}
static uint32_t g32(struct rd *r) { uint32_t hi = g16(r); return hi << 16 | g16(r); }
static void skip(struct rd *r, uint32_t n)
{
    if (n > r->n - r->i) { r->bad = true; r->i = r->n; return; }
    r->i += n;
}
static Point gpt(struct rd *r) { Point p; p.v = (int16_t)g16(r); p.h = (int16_t)g16(r); return p; }
static Rect grect(struct rd *r)
{
    Rect x;
    x.top = (int16_t)g16(r); x.left = (int16_t)g16(r); x.bottom = (int16_t)g16(r); x.right = (int16_t)g16(r);
    return x;
}

struct player {
    bool v2;
    Rect frame, dst;
    int32_t fw, fh, dw, dh;
    int32_t odh, odv;                           /* origin changes (the origin opcode) */
    Point pen, txloc;                           /* picture coordinates */
    Rect last[4];                               /* for the "same" opcodes: rect, rrect, oval, arc */
    int16_t arc_start, arc_angle;
    Point ov;
    int16_t tx_size;
    Pattern fill;
    PolyHandle last_poly;
    Rect last_rgn;
    RgnHandle clip0, tmp;
};

static int16_t clamp16(int32_t v) { return (int16_t)(v < -32767 ? -32767 : v > 32767 ? 32767 : v); }
static int16_t map_h(const struct player *pl, int32_t x)
{
    return clamp16(pl->dst.left + (x - pl->odh - pl->frame.left) * pl->dw / pl->fw);
}
static int16_t map_v(const struct player *pl, int32_t y)
{
    return clamp16(pl->dst.top + (y - pl->odv - pl->frame.top) * pl->dh / pl->fh);
}
static Rect map_rect(const struct player *pl, Rect r)
{
    return (Rect){ map_v(pl, r.top), map_h(pl, r.left), map_v(pl, r.bottom), map_h(pl, r.right) };
}
static int16_t scale_w(const struct player *pl, int32_t w)
{
    int32_t s = w * pl->dw / pl->fw;
    return clamp16(w > 0 && s < 1 ? 1 : s);
}
static int16_t scale_h(const struct player *pl, int32_t h)
{
    int32_t s = h * pl->dh / pl->fh;
    return clamp16(h > 0 && s < 1 ? 1 : s);
}

static void verb_shape(struct player *pl, int kind, int verb, Rect r)
{
    Rect m = map_rect(pl, r);
    int16_t ow = scale_w(pl, pl->ov.h), oh = scale_h(pl, pl->ov.v);
    switch (kind) {
    case PIC_RECT:
        switch (verb) {
        case 0: FrameRect(&m); break;
        case 1: PaintRect(&m); break;
        case 2: EraseRect(&m); break;
        case 3: InvertRect(&m); break;
        case 4: FillRect(&m, &pl->fill); break;
        }
        break;
    case PIC_RRECT:
        switch (verb) {
        case 0: FrameRoundRect(&m, ow, oh); break;
        case 1: PaintRoundRect(&m, ow, oh); break;
        case 2: EraseRoundRect(&m, ow, oh); break;
        case 3: InvertRoundRect(&m, ow, oh); break;
        case 4: FillRoundRect(&m, ow, oh, &pl->fill); break;
        }
        break;
    case PIC_OVAL:
        switch (verb) {
        case 0: FrameOval(&m); break;
        case 1: PaintOval(&m); break;
        case 2: EraseOval(&m); break;
        case 3: InvertOval(&m); break;
        case 4: FillOval(&m, &pl->fill); break;
        }
        break;
    case PIC_ARC: {
        int16_t s = pl->arc_start, a = pl->arc_angle;
        switch (verb) {
        case 0: FrameArc(&m, s, a); break;
        case 1: PaintArc(&m, s, a); break;
        case 2: EraseArc(&m, s, a); break;
        case 3: InvertArc(&m, s, a); break;
        case 4: FillArc(&m, s, a, &pl->fill); break;
        }
        break;
    }
    }
}

static void verb_rgn(struct player *pl, int verb, Rect bbox)
{
    Rect m = map_rect(pl, bbox);
    RectRgn(pl->tmp, &m);
    switch (verb) {
    case 0: FrameRgn(pl->tmp); break;
    case 1: PaintRgn(pl->tmp); break;
    case 2: EraseRgn(pl->tmp); break;
    case 3: InvertRgn(pl->tmp); break;
    case 4: FillRgn(pl->tmp, &pl->fill); break;
    }
}

static void verb_poly(struct player *pl, int verb)
{
    PolyHandle p = pl->last_poly;
    if (!p)
        return;
    switch (verb) {
    case 0: FramePoly(p); break;
    case 1: PaintPoly(p); break;
    case 2: ErasePoly(p); break;
    case 3: InvertPoly(p); break;
    case 4: FillPoly(p, &pl->fill); break;
    }
}

/* A polygon's data (polySize, bbox, points), mapped, as a new polygon. */
static void read_poly(struct player *pl, struct rd *r)
{
    uint32_t start = r->i;
    uint16_t size = g16(r);
    if (size < 10 || (size - 10) % 4 || size > r->n - start) {
        r->bad = true;
        return;
    }
    if (pl->last_poly)
        KillPoly(pl->last_poly);
    pl->last_poly = NewHandle(size);
    if (!pl->last_poly) {
        skip(r, size - 2u);
        return;
    }
    uint32_t q = deref(pl->last_poly);
    wr16(q, size);
    Rect bb = map_rect(pl, grect(r));
    wr16(q + 2, (uint16_t)bb.top); wr16(q + 4, (uint16_t)bb.left);
    wr16(q + 6, (uint16_t)bb.bottom); wr16(q + 8, (uint16_t)bb.right);
    for (uint32_t o = 10; o < size; o += 4) {
        Point p = gpt(r);
        wr16(q + o, (uint16_t)map_v(pl, p.v));
        wr16(q + o + 2, (uint16_t)map_h(pl, p.h));
    }
}

/* A region's data: its bounding box (see picture.h). */
static Rect read_rgn(struct rd *r)
{
    uint32_t start = r->i;
    uint16_t size = g16(r);
    Rect bb = grect(r);
    if (size < 10 || size > r->n - start)
        r->bad = true;
    else
        skip(r, size - 10u);
    return bb;
}

static void set_clip(struct player *pl, Rect bb)
{
    Rect m = map_rect(pl, bb);
    RectRgn(pl->tmp, &m);
    SectRgn(pl->tmp, pl->clip0, pl->tmp);
    SetClip(pl->tmp);
}

static void text_at(struct player *pl, struct rd *r)
{
    uint8_t n = g8(r);
    if (r->bad || n > r->n - r->i) {
        r->bad = true;
        return;
    }
    MoveTo(map_h(pl, pl->txloc.h), map_v(pl, pl->txloc.v));
    DrawText(r->p + r->i, 0, n);
    r->i += n;
}

/* A pattern opcode of version 2 (BkPixPat, PnPixPat, FillPixPat): the
 * old-style pattern in it is used; a full colour pattern is skipped. */
static void pixpat(struct rd *r, Pattern *out)
{
    uint16_t type = g16(r);
    for (int i = 0; i < 8; i++)
        out->pat[i] = g8(r);
    if (type == 2) {                            /* dither pattern: an RGB colour */
        skip(r, 6);
        return;
    }
    if (type != 1)
        return;
    uint16_t rb = g16(r) & 0x3fff;              /* a PixMap without its baseAddr */
    Rect b = grect(r);
    skip(r, 36);
    skip(r, 6);                                 /* colour table: ctSeed, ctFlags */
    uint16_t cts = g16(r);
    skip(r, 8u * ((uint32_t)cts + 1));
    int h = b.bottom - b.top;
    for (int y = 0; y < h && !r->bad; y++) {
        if (rb < 8) {
            skip(r, rb);
        } else {
            uint16_t c = rb > 250 ? g16(r) : g8(r);
            skip(r, c);
        }
    }
}

/* PackBits (byte units) into out[0..want); false if the data is wrong. */
static bool unpack8(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t want)
{
    uint32_t i = 0, o = 0;
    while (i < n && o < want) {
        int8_t c = (int8_t)in[i++];
        if (c >= 0) {
            uint32_t k = (uint32_t)c + 1;
            if (i + k > n || o + k > want)
                return false;
            memcpy(out + o, in + i, k);
            i += k;
            o += k;
        } else if (c != -128) {
            uint32_t k = (uint32_t)(1 - c);
            if (i >= n || o + k > want)
                return false;
            memset(out + o, in[i++], k);
            o += k;
        }
    }
    return o == want;
}

/* PackBits in 16-bit units (16-bit pixels, packType 3). */
static bool unpack16(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t want)
{
    uint32_t i = 0, o = 0;
    while (i < n && o < want) {
        int8_t c = (int8_t)in[i++];
        if (c >= 0) {
            uint32_t k = 2 * ((uint32_t)c + 1);
            if (i + k > n || o + k > want)
                return false;
            memcpy(out + o, in + i, k);
            i += k;
            o += k;
        } else if (c != -128) {
            uint32_t k = (uint32_t)(1 - c);
            if (i + 2 > n || o + 2 * k > want)
                return false;
            for (uint32_t j = 0; j < k; j++, o += 2) {
                out[o] = in[i];
                out[o + 1] = in[i + 1];
            }
            i += 2;
        }
    }
    return o == want;
}

static uint32_t gray(uint32_t level, uint32_t max)
{
    uint32_t v = 255 - level * 255 / (max ? max : 1);
    return v << 16 | v << 8 | v;
}

/* BitsRect, BitsRgn, PackBitsRect, PackBitsRgn, DirectBitsRect, DirectBitsRgn */
static void bits_op(struct player *pl, struct rd *r, int opc)
{
    bool direct = opc >= 0x9A, packed = opc >= 0x98, with_rgn = opc & 1;
    if (direct)
        g32(r);                                 /* baseAddr */
    uint16_t rb = g16(r);
    bool pixmap = direct || (rb & 0x8000);
    rb &= 0x3fff;
    Rect bounds = grect(r);
    int psize = 1, pack = 0, cmp = 1;
    static uint32_t ctab[256];
    if (pixmap) {
        g16(r);                                 /* pmVersion */
        pack = g16(r);
        skip(r, 12);                            /* packSize, hRes, vRes */
        g16(r);                                 /* pixelType */
        psize = g16(r);
        cmp = g16(r);
        skip(r, 14);                            /* cmpSize, planeBytes, pmTable, pmReserved */
        if (!direct) {
            for (int i = 0; i < 256; i++)
                ctab[i] = gray((uint32_t)i, psize < 8 ? (1u << psize) - 1 : 255);
            skip(r, 4);                         /* ctSeed */
            uint16_t flags = g16(r), n = g16(r);
            for (uint32_t i = 0; i <= n && !r->bad; i++) {
                uint16_t v = g16(r), cr = g16(r), cg = g16(r), cb = g16(r);
                uint32_t idx = (flags & 0x8000) ? i : (v & 0xff);
                if (idx < 256)
                    ctab[idx] = (uint32_t)(cr >> 8) << 16 | (uint32_t)(cg >> 8) << 8 | (cb >> 8);
            }
        }
    } else {
        ctab[0] = 0xffffff;
        ctab[1] = 0x000000;
    }
    Rect sr = grect(r), dr = grect(r);
    int mode = g16(r) & ~64;                    /* (ditherCopy) */
    if (with_rgn)
        read_rgn(r);
    int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
    if (r->bad || w <= 0 || h <= 0 || w > 4096 || h > 4096 || !rb ||
        (psize != 1 && psize != 2 && psize != 4 && psize != 8 && psize != 16 && psize != 32)) {
        r->bad = true;
        return;
    }
    /* each row, unpacked */
    uint32_t rowlen = rb;
    if (direct && psize == 32 && pack == 2)
        rowlen = (uint32_t)w * 3;
    else if (direct && psize == 32 && (pack == 0 || pack == 4) && rb >= 8)
        rowlen = (uint32_t)w * (uint32_t)cmp;   /* one plane per component */
    if (rowlen == rb && (uint64_t)rb * 8 < (uint64_t)w * (uint32_t)psize) {
        r->bad = true;                          /* rows too short for the width */
        return;
    }
    uint32_t *img = qd_alloc(sizeof(uint32_t) * (size_t)w * (size_t)h);
    uint8_t *row = qd_alloc(rowlen + 16);
    if (!img || !row) {
        qd_free(img);
        qd_free(row);
        r->bad = true;
        return;
    }
    bool raw = !packed || rb < 8;
    if (direct)
        raw = rb < 8 || pack == 1 || pack == 2 || (psize == 16 && pack != 0 && pack != 3);
    for (int y = 0; y < h && !r->bad; y++) {
        if (raw) {
            if (rowlen > r->n - r->i) { r->bad = true; break; }
            memcpy(row, r->p + r->i, rowlen);
            r->i += rowlen;
        } else {
            uint32_t c = rb > 250 ? g16(r) : g8(r);
            if (r->bad || c > r->n - r->i) { r->bad = true; break; }
            bool ok = psize == 16 ? unpack16(r->p + r->i, c, row, rowlen) : unpack8(r->p + r->i, c, row, rowlen);
            if (!ok) { r->bad = true; break; }
            r->i += c;
        }
        uint32_t *out = img + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            uint32_t c;
            if (psize == 32) {
                if (rowlen == rb)                           /* x r g b */
                    c = (uint32_t)row[4 * x + 1] << 16 | (uint32_t)row[4 * x + 2] << 8 | row[4 * x + 3];
                else if (pack == 2)                         /* r g b */
                    c = (uint32_t)row[3 * x] << 16 | (uint32_t)row[3 * x + 1] << 8 | row[3 * x + 2];
                else {                                      /* planes: (alpha,) red, green, blue */
                    int o = cmp == 4 ? w : 0;
                    c = (uint32_t)row[o + x] << 16 | (uint32_t)row[o + w + x] << 8 | row[o + 2 * w + x];
                }
            } else if (psize == 16) {
                uint32_t v = (uint32_t)row[2 * x] << 8 | row[2 * x + 1];
                uint32_t cr = v >> 10 & 31, cg = v >> 5 & 31, cb = v & 31;
                c = (cr << 3 | cr >> 2) << 16 | (cg << 3 | cg >> 2) << 8 | (cb << 3 | cb >> 2);
            } else {
                uint32_t bit = (uint32_t)x * (uint32_t)psize;
                uint32_t v = row[bit / 8] >> (8 - psize - (int)(bit % 8)) & ((1u << psize) - 1);
                c = ctab[v];
            }
            out[x] = c;
        }
    }
    if (!r->bad) {
        Rect m = map_rect(pl, dr);
        int ow = m.right - m.left, oh = m.bottom - m.top;
        int sw = sr.right - sr.left, sh = sr.bottom - sr.top;
        uint32_t *dst = ow > 0 && oh > 0 && ow <= 4096 && oh <= 4096 && sw > 0 && sh > 0
                            ? qd_alloc(sizeof(uint32_t) * (size_t)ow * (size_t)oh) : NULL;
        if (dst) {
            for (int y = 0; y < oh; y++)
                for (int x = 0; x < ow; x++) {
                    int sx = sr.left + x * sw / ow - bounds.left, sy = sr.top + y * sh / oh - bounds.top;
                    uint32_t c = 0xff000000;                /* outside the bits: left alone */
                    if (sx >= 0 && sy >= 0 && sx < w && sy < h) {
                        c = img[(size_t)sy * (size_t)w + (size_t)sx];
                        bool white = c == 0xffffff, black = c == 0;
                        if (mode == notSrcCopy)
                            c ^= 0xffffff;
                        else if ((mode == srcOr || mode == transparent) && white)
                            c = 0xff000000;
                        else if (mode == srcBic)
                            c = black ? 0xffffff : 0xff000000;
                    }
                    dst[(size_t)y * (size_t)ow + (size_t)x] = c;
                }
            qd_blit_native(dst, ow, oh, ow, m.left, m.top, true);
            qd_free(dst);
        }
    }
    qd_free(img);
    qd_free(row);
}

/* One opcode; false at the end or on data that can't be right. */
static bool play_op(struct player *pl, struct rd *r)
{
    int opc;
    if (pl->v2) {
        if (r->i & 1)
            r->i++;
        opc = g16(r);
    } else {
        opc = g8(r);
    }
    if (r->bad)
        return false;
    if (opc >= 0x100) {                         /* version 2's reserved ranges (and the header) */
        if (opc <= 0x7fff)
            skip(r, (uint32_t)(opc >> 8) * 2);
        else if (opc >= 0x8100)
            skip(r, g32(r));
        return !r->bad;
    }
    Pattern p;
    switch (opc) {
    case 0x00: break;
    case 0x01: set_clip(pl, read_rgn(r)); break;
    case 0x02: for (int i = 0; i < 8; i++) p.pat[i] = g8(r); BackPat(&p); break;
    case 0x03: TextFont((int16_t)g16(r)); break;
    case 0x04: TextFace(g8(r)); break;
    case 0x05: TextMode((int16_t)g16(r)); break;
    case 0x06: skip(r, 4); break;               /* spExtra */
    case 0x07: { Point s = gpt(r); PenSize(scale_w(pl, s.h), scale_h(pl, s.v)); break; }
    case 0x08: PenMode((int16_t)g16(r)); break;
    case 0x09: for (int i = 0; i < 8; i++) p.pat[i] = g8(r); PenPat(&p); break;
    case 0x0A: for (int i = 0; i < 8; i++) pl->fill.pat[i] = g8(r); break;
    case 0x0B: pl->ov = gpt(r); break;
    case 0x0C: pl->odh += (int16_t)g16(r); pl->odv += (int16_t)g16(r); break;
    case 0x0D:
        pl->tx_size = (int16_t)g16(r);
        TextSize(pl->dh == pl->fh || !pl->tx_size ? pl->tx_size : scale_h(pl, pl->tx_size));
        break;
    case 0x0E: ForeColor((int32_t)g32(r)); break;
    case 0x0F: BackColor((int32_t)g32(r)); break;
    case 0x10: skip(r, 8); break;               /* txRatio */
    case 0x11: skip(r, pl->v2 ? 2 : 1); break;  /* version */
    case 0x12: pixpat(r, &p); BackPat(&p); break;
    case 0x13: pixpat(r, &p); PenPat(&p); break;
    case 0x14: pixpat(r, &pl->fill); break;
    case 0x15: case 0x16: skip(r, 2); break;    /* pnLocHFrac, chExtra */
    case 0x17: case 0x18: case 0x19: case 0x1C: case 0x1E: break;
    case 0x1A: case 0x1B: {
        RGBColor c;
        c.red = g16(r); c.green = g16(r); c.blue = g16(r);
        if (opc == 0x1A) RGBForeColor(&c); else RGBBackColor(&c);
        break;
    }
    case 0x1D: case 0x1F: skip(r, 6); break;    /* hilite colour, op colour */
    case 0x20: {
        Point a = gpt(r), b = gpt(r);
        MoveTo(map_h(pl, a.h), map_v(pl, a.v));
        LineTo(map_h(pl, b.h), map_v(pl, b.v));
        pl->pen = b;
        break;
    }
    case 0x21: {
        Point b = gpt(r);
        MoveTo(map_h(pl, pl->pen.h), map_v(pl, pl->pen.v));
        LineTo(map_h(pl, b.h), map_v(pl, b.v));
        pl->pen = b;
        break;
    }
    case 0x22: {
        Point a = gpt(r);
        int8_t dh = (int8_t)g8(r), dv = (int8_t)g8(r);
        Point b = { (int16_t)(a.v + dv), (int16_t)(a.h + dh) };
        MoveTo(map_h(pl, a.h), map_v(pl, a.v));
        LineTo(map_h(pl, b.h), map_v(pl, b.v));
        pl->pen = b;
        break;
    }
    case 0x23: {
        int8_t dh = (int8_t)g8(r), dv = (int8_t)g8(r);
        Point b = { (int16_t)(pl->pen.v + dv), (int16_t)(pl->pen.h + dh) };
        MoveTo(map_h(pl, pl->pen.h), map_v(pl, pl->pen.v));
        LineTo(map_h(pl, b.h), map_v(pl, b.v));
        pl->pen = b;
        break;
    }
    case 0x28: pl->txloc = gpt(r); text_at(pl, r); break;
    case 0x29: pl->txloc.h = (int16_t)(pl->txloc.h + g8(r)); text_at(pl, r); break;
    case 0x2A: pl->txloc.v = (int16_t)(pl->txloc.v + g8(r)); text_at(pl, r); break;
    case 0x2B:
        pl->txloc.h = (int16_t)(pl->txloc.h + g8(r));
        pl->txloc.v = (int16_t)(pl->txloc.v + g8(r));
        text_at(pl, r);
        break;
    case 0x2C: {                                /* fontName: the font by name, if Ninefold has it */
        uint16_t n = g16(r);
        uint32_t end = r->i + n;
        if (n >= 3 && end <= r->n) {
            int16_t id = (int16_t)g16(r);
            uint8_t len = g8(r);
            int16_t found = 0;
            if (len < n - 2) {
                uint8_t name[256];
                name[0] = len;
                memcpy(name + 1, r->p + r->i, len);
                GetFNum(name, &found);
            }
            TextFont(found ? found : id);
        }
        r->i = end <= r->n ? end : r->n;
        if (end > r->n)
            r->bad = true;
        break;
    }
    case 0x24: case 0x25: case 0x26: case 0x27: case 0x2D: case 0x2E: case 0x2F:
    case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
    case 0x9C: case 0x9D: case 0x9E: case 0x9F:
        skip(r, g16(r));
        break;
    case 0x30: case 0x31: case 0x32: case 0x33: case 0x34:
        pl->last[PIC_RECT] = grect(r);
        verb_shape(pl, PIC_RECT, opc & 7, pl->last[PIC_RECT]);
        break;
    case 0x38: case 0x39: case 0x3A: case 0x3B: case 0x3C:
        verb_shape(pl, PIC_RECT, opc & 7, pl->last[PIC_RECT]);
        break;
    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44:
        pl->last[PIC_RRECT] = grect(r);
        verb_shape(pl, PIC_RRECT, opc & 7, pl->last[PIC_RRECT]);
        break;
    case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C:
        verb_shape(pl, PIC_RRECT, opc & 7, pl->last[PIC_RRECT]);
        break;
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x54:
        pl->last[PIC_OVAL] = grect(r);
        verb_shape(pl, PIC_OVAL, opc & 7, pl->last[PIC_OVAL]);
        break;
    case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C:
        verb_shape(pl, PIC_OVAL, opc & 7, pl->last[PIC_OVAL]);
        break;
    case 0x60: case 0x61: case 0x62: case 0x63: case 0x64:
        pl->last[PIC_ARC] = grect(r);
        pl->arc_start = (int16_t)g16(r);
        pl->arc_angle = (int16_t)g16(r);
        verb_shape(pl, PIC_ARC, opc & 7, pl->last[PIC_ARC]);
        break;
    case 0x68: case 0x69: case 0x6A: case 0x6B: case 0x6C:
        pl->arc_start = (int16_t)g16(r);
        pl->arc_angle = (int16_t)g16(r);
        verb_shape(pl, PIC_ARC, opc & 7, pl->last[PIC_ARC]);
        break;
    case 0x35: case 0x36: case 0x37: case 0x45: case 0x46: case 0x47:
    case 0x55: case 0x56: case 0x57:
        skip(r, 8);
        break;
    case 0x65: case 0x66: case 0x67: skip(r, 12); break;
    case 0x6D: case 0x6E: case 0x6F: skip(r, 4); break;
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74:
        read_poly(pl, r);
        if (!r->bad)
            verb_poly(pl, opc & 7);
        break;
    case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: verb_poly(pl, opc & 7); break;
    case 0x75: case 0x76: case 0x77: case 0x85: case 0x86: case 0x87: read_rgn(r); break;
    case 0x80: case 0x81: case 0x82: case 0x83: case 0x84:
        pl->last_rgn = read_rgn(r);
        if (!r->bad)
            verb_rgn(pl, opc & 7, pl->last_rgn);
        break;
    case 0x88: case 0x89: case 0x8A: case 0x8B: case 0x8C: verb_rgn(pl, opc & 7, pl->last_rgn); break;
    case 0x90: case 0x91: case 0x98: case 0x99: case 0x9A: case 0x9B: bits_op(pl, r, opc); break;
    case 0xA0: skip(r, 2); break;               /* shortComment */
    case 0xA1: skip(r, 2); skip(r, g16(r)); break;
    case 0xFF: return false;                    /* the end */
    default:
        if ((opc >= 0x3D && opc <= 0x3F) || (opc >= 0x4D && opc <= 0x4F) || (opc >= 0x5D && opc <= 0x5F) ||
            (opc >= 0x7D && opc <= 0x7F) || (opc >= 0x8D && opc <= 0x8F) || (opc >= 0xB0 && opc <= 0xCF))
            break;                              /* reserved, no data */
        if (opc >= 0xA2 && opc <= 0xAF) { skip(r, g16(r)); break; }
        if (opc >= 0xD0 && opc <= 0xFE) { skip(r, g32(r)); break; }
        return false;                           /* not an opcode */
    }
    return !r->bad;
}

void DrawPicture(PicHandle pic, const Rect *dst)
{
    GrafPtr port = qd_port();
    if (!pic || !deref(pic) || !port || !dst)
        return;
    Size n = GetHandleSize(pic);
    if (n < 12)
        return;
    uint8_t state = HGetState(pic);
    HLock(pic);
    struct rd r = { G(deref(pic)), (uint32_t)n, 10, false };
    struct player pl;
    memset(&pl, 0, sizeof pl);
    pl.frame = (Rect){ (int16_t)be16(r.p + 2), (int16_t)be16(r.p + 4), (int16_t)be16(r.p + 6), (int16_t)be16(r.p + 8) };
    pl.dst = *dst;
    pl.fw = pl.frame.right - pl.frame.left;
    pl.fh = pl.frame.bottom - pl.frame.top;
    pl.dw = dst->right - dst->left;
    pl.dh = dst->bottom - dst->top;
    if (r.p[10] == 0x00 && r.p[11] == 0x11 && be16(r.p + 12) == 0x02ff)
        pl.v2 = true;
    else if (!(r.p[10] == 0x11 && r.p[11] == 0x01)) {
        HSetState(pic, state);
        return;                                 /* neither version 1 nor 2 */
    }
    if (pl.fw <= 0 || pl.fh <= 0) {
        HSetState(pic, state);
        return;
    }
    /* the port's state, to put back */
    Point pen, pnsize = { (int16_t)rd16(port + gpPnSize), (int16_t)rd16(port + gpPnSize + 2) };
    GetPen(&pen);
    int16_t pnmode = (int16_t)rd16(port + gpPnMode), txfont = (int16_t)rd16(port + gpTxFont);
    int16_t txmode = (int16_t)rd16(port + gpTxMode), txsize = (int16_t)rd16(port + gpTxSize);
    uint8_t txface = rd8(port + gpTxFace);
    Pattern pnpat, bkpat;
    qd_get_pat(gpPnPat, &pnpat);
    qd_get_pat(gpBkPat, &bkpat);
    uint32_t fg = rd32(port + gpFgColor), bk = rd32(port + gpBkColor);
    RGBColor fgc, bkc;                  /* in basic ports too (kept beside the port) */
    GetForeColor(&fgc);
    GetBackColor(&bkc);
    pl.clip0 = NewRgn();
    pl.tmp = NewRgn();
    if (pl.clip0 && pl.tmp) {
        GetClip(pl.clip0);
        struct pic_state init;
        initial_state(&init);
        PenSize(1, 1);
        PenMode(patCopy);
        PenPat(&init.pn_pat);
        BackPat(&init.bk_pat);
        pl.fill = init.fill_pat;
        TextFont(0);
        TextFace(0);
        TextMode(srcOr);
        TextSize(0);
        ForeColor(blackColor);
        BackColor(whiteColor);
        while (play_op(&pl, &r)) { }
        SetClip(pl.clip0);
    }
    if (pl.clip0) DisposeRgn(pl.clip0);
    if (pl.tmp) DisposeRgn(pl.tmp);
    if (pl.last_poly) KillPoly(pl.last_poly);
    MoveTo(pen.h, pen.v);
    PenSize(pnsize.h, pnsize.v);
    PenMode(pnmode);
    PenPat(&pnpat);
    BackPat(&bkpat);
    TextFont(txfont);
    TextFace(txface);
    TextMode(txmode);
    TextSize(txsize);
    RGBForeColor(&fgc);
    RGBBackColor(&bkc);
    wr32(port + gpFgColor, fg);
    wr32(port + gpBkColor, bk);
    HSetState(pic, state);
}
