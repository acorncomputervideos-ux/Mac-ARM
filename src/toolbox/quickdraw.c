/*
 * QuickDraw - original implementation (see quickdraw.h for conventions).
 *
 * Every drawing call turns its shape into a native region (qdshapes.c),
 * intersects it with the port's visRgn, clipRgn, portRect and the bounds
 * of its pixels, and paints the result with a pattern and transfer mode.
 * Local coordinates are the coordinates of the port's BitMap/PixMap
 * (bounds.topLeft is the local position of its first pixel).
 */
#include "toolbox/qdshapes.h"
#include "toolbox/picture.h"
#include "toolbox/fonts.h"
#include "toolbox/resource.h"
#include "kprintf.h"

const Pattern qdWhite  = { { 0, 0, 0, 0, 0, 0, 0, 0 } };
const Pattern qdBlack  = { { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff } };
const Pattern qdGray   = { { 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55 } };
const Pattern qdLtGray = { { 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22 } };
const Pattern qdDkGray = { { 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd } };

void (*qd_dirty_hook)(int16_t top, int16_t left, int16_t bottom, int16_t right);

static GrafPtr the_port;
static Ptr port_var;                    /* guest qd.thePort, after InitGraf */
static PixMapHandle screen_pm;
static uint32_t rand_seed = 1;

/* recording */
static bool rgn_open;
static struct nrgn rgn_acc;             /* XOR of framed shapes */
static Point *rec_a, *rec_b;            /* line segments while recording a region */
static int rec_n, rec_cap;
static PolyHandle poly_open;

/* ---- port field access ---- */
static inline int16_t pf16(int off) { return (int16_t)rd16(the_port + (uint32_t)off); }
static inline void pw16(int off, int v) { wr16(the_port + (uint32_t)off, (uint16_t)v); }
static inline uint32_t pf32(int off) { return rd32(the_port + (uint32_t)off); }
static inline void pw32(int off, uint32_t v) { wr32(the_port + (uint32_t)off, v); }

bool qd_is_color_port(GrafPtr p) { return p && (rd16(p + cpPortVersion) & 0xc000) == 0xc000; }
static bool color(void) { return qd_is_color_port(the_port); }
GrafPtr qd_port(void) { return the_port; }
PixMapHandle qd_screen_pixmap(void) { return screen_pm; }

/* ---- pixel destinations ---- */
struct bits {
    uint8_t *base;              /* native */
    Ptr gbase;
    int rowbytes, depth;        /* depth 1 or 32; SRC_DEEP for a source only (below) */
    Rect bounds;
    int pixsize;                /* with SRC_DEEP: 2, 4 or 8 (indexed) or 16 (direct) */
    uint32_t ctab;              /* with SRC_DEEP and indexed: the ColorTable (guest) */
};

/* An indexed (2, 4, 8 bits) or 16-bit PixMap can be read as CopyBits'
 * source, its pixels turned into colours through its colour table
 * (Imaging With QuickDraw 4-10, 4-46); QuickDraw draws into 1 and 32 only. */
#define SRC_DEEP 8

#define PM_PIXELSIZE 32

static bool bits_from_pixmap(uint32_t pm, struct bits *b)
{
    b->gbase = rd32(pm);
    b->rowbytes = rd16(pm + 4) & 0x3fff;
    rd_rect(pm + 6, &b->bounds);
    b->depth = rd16(pm + PM_PIXELSIZE) == 32 ? 32 : 1;
    if (rd16(pm + PM_PIXELSIZE) != 32 && rd16(pm + PM_PIXELSIZE) != 1)
        return false;                           /* other depths: not yet */
    b->base = b->gbase ? G(b->gbase) : NULL;
    return b->base != NULL;
}

/* A BitMap, a PixMap, or the portBits field of a CGrafPort. */
static bool resolve_bits(Ptr p, struct bits *b)
{
    if (!p)
        return false;
    uint16_t rb = rd16(p + 4);
    if ((rb & 0xc000) == 0xc000) {              /* &cport->portBits: a PixMap handle, then portVersion */
        uint32_t h = rd32(p);
        return h && deref(h) && bits_from_pixmap(deref(h), b);
    }
    if (rb & 0x8000)
        return bits_from_pixmap(p, b);
    b->gbase = rd32(p);
    b->rowbytes = rb & 0x3fff;
    rd_rect(p + 6, &b->bounds);
    /* An old-style port on the (deep) screen draws in the screen's depth. */
    if (screen_pm && deref(screen_pm) && b->gbase == rd32(deref(screen_pm))) {
        Rect lb = b->bounds;
        if (!bits_from_pixmap(deref(screen_pm), b))
            return false;
        b->bounds = lb;
        return true;
    }
    b->depth = 1;
    b->base = b->gbase ? G(b->gbase) : NULL;
    return b->base != NULL;
}

/* As resolve_bits, and also a deeper PixMap to read from */
static bool resolve_src_bits(Ptr p, struct bits *b)
{
    if (resolve_bits(p, b))
        return true;
    if (!p)
        return false;
    uint16_t rb = rd16(p + 4);
    uint32_t pm = p;
    if ((rb & 0xc000) == 0xc000)
        pm = rd32(p) ? deref(rd32(p)) : 0;
    else if (!(rb & 0x8000))
        return false;
    if (!pm)
        return false;
    int n = rd16(pm + PM_PIXELSIZE), type = rd16(pm + 30);
    uint32_t ct = rd32(pm + 42);
    if (type == 0 && (n == 2 || n == 4 || n == 8)) {
        if (!ct || !deref(ct))
            return false;
        b->ctab = deref(ct);
    } else if (n != 16) {
        return false;
    }
    b->gbase = rd32(pm);
    b->rowbytes = rd16(pm + 4) & 0x3fff;
    rd_rect(pm + 6, &b->bounds);
    b->depth = SRC_DEEP;
    b->pixsize = n;
    b->base = b->gbase ? G(b->gbase) : NULL;
    return b->base != NULL;
}

static bool port_bits(struct bits *b) { return the_port && resolve_bits(the_port + gpPortBits, b); }

static uint32_t *px32(const struct bits *b, int x, int y)
{
    return (uint32_t *)(b->base + (size_t)(y - b->bounds.top) * (size_t)b->rowbytes) + (x - b->bounds.left);
}

/* Mac 32-bit pixels are big-endian xRGB; these are the native words. */
static inline uint32_t word_of_rgb(uint32_t rgb) { return __builtin_bswap32(rgb & 0xffffff); }
static inline uint32_t rgb_of_word(uint32_t w) { return __builtin_bswap32(w) & 0xffffff; }

static bool bit_get(const struct bits *b, int x, int y)
{
    const uint8_t *row = b->base + (size_t)(y - b->bounds.top) * (size_t)b->rowbytes;
    int i = x - b->bounds.left;
    return row[i >> 3] & (0x80 >> (i & 7));
}

static void bit_set(const struct bits *b, int x, int y, bool v)
{
    uint8_t *row = b->base + (size_t)(y - b->bounds.top) * (size_t)b->rowbytes;
    int i = x - b->bounds.left;
    if (v) row[i >> 3] |= (uint8_t)(0x80 >> (i & 7));
    else   row[i >> 3] &= (uint8_t)~(0x80 >> (i & 7));
}

static bool is_screen(const struct bits *b)
{
    return screen_pm && deref(screen_pm) && b->gbase == rd32(deref(screen_pm));
}

static void dirty(const struct bits *b, const Rect *r)
{
    if (qd_dirty_hook && is_screen(b) && r->top < r->bottom)
        qd_dirty_hook((int16_t)(r->top - b->bounds.top), (int16_t)(r->left - b->bounds.left),
                      (int16_t)(r->bottom - b->bounds.top), (int16_t)(r->right - b->bounds.left));
}

/* ---- colours ---- */
static uint32_t rgb_from(const RGBColor *c) { return (uint32_t)(c->red >> 8) << 16 | (uint32_t)(c->green >> 8) << 8 | (c->blue >> 8); }
static void rd_rgb(uint32_t a, RGBColor *c) { c->red = rd16(a); c->green = rd16(a + 2); c->blue = rd16(a + 4); }
static void wr_rgb(uint32_t a, const RGBColor *c) { wr16(a, c->red); wr16(a + 2, c->green); wr16(a + 4, c->blue); }

static uint32_t old_color_rgb(int32_t c)
{
    switch (c) {
    case whiteColor:   return 0xffffff;
    case redColor:     return 0xdd0806;
    case greenColor:   return 0x1fb714;
    case blueColor:    return 0x0000d4;
    case cyanColor:    return 0x02abea;
    case magentaColor: return 0xf20884;
    case yellowColor:  return 0xfcf305;
    default:           return 0x000000;
    }
}

/* RGB colours in basic (old-style) ports. Colour QuickDraw keeps an RGB
 * colour given to a basic GrafPort as the best match on the device; the
 * screen here is direct, so the RGB itself is kept, beside the port (the
 * record has no room for it), and fgColor/bkColor get the nearest of the
 * eight basic colours for programs that read them. ForeColor/BackColor,
 * InitPort and ClosePort forget it. A full table keeps the basic colour. */
#define MAX_OLD_RGB 96
static struct { GrafPtr port; bool has[2]; uint32_t rgb[2]; } old_rgb[MAX_OLD_RGB];

static int old_slot(GrafPtr p, bool make)
{
    int free_slot = -1;
    for (int i = 0; i < MAX_OLD_RGB; i++) {
        if (old_rgb[i].port == p && p)
            return i;
        if (!old_rgb[i].port && free_slot < 0)
            free_slot = i;
    }
    if (!make || free_slot < 0)
        return -1;
    old_rgb[free_slot].port = p;
    old_rgb[free_slot].has[0] = old_rgb[free_slot].has[1] = false;
    return free_slot;
}

static void old_forget(GrafPtr p)
{
    int i = old_slot(p, false);
    if (i >= 0)
        old_rgb[i].port = 0;
}

static int32_t nearest_old_color(uint32_t rgb)
{
    int r = (int)(rgb >> 16 & 0xff), g = (int)(rgb >> 8 & 0xff), bl = (int)(rgb & 0xff);
    int hi = r > g ? (r > bl ? r : bl) : (g > bl ? g : bl), lo = r < g ? (r < bl ? r : bl) : (g < bl ? g : bl);
    if (hi - lo < 0x40)                         /* greys: black or white by brightness */
        return (r * 30 + g * 59 + bl * 11) / 100 >= 0x80 ? whiteColor : blackColor;
    static const int32_t all[8] = { blackColor, whiteColor, redColor, greenColor, blueColor, cyanColor,
                                    magentaColor, yellowColor };
    int32_t best = blackColor;
    long bd = -1;
    for (int i = 0; i < 8; i++) {
        uint32_t o = old_color_rgb(all[i]);
        long dr = (long)(rgb >> 16 & 0xff) - (long)(o >> 16 & 0xff), dg = (long)(rgb >> 8 & 0xff) - (long)(o >> 8 & 0xff),
             db = (long)(rgb & 0xff) - (long)(o & 0xff);
        long d = dr * dr + dg * dg + db * db;
        if (bd < 0 || d < bd) { bd = d; best = all[i]; }
    }
    return best;
}

static uint32_t old_port_rgb(int which)         /* 0: foreground, 1: background */
{
    int i = old_slot(the_port, false);
    if (i >= 0 && old_rgb[i].has[which])
        return old_rgb[i].rgb[which];
    return old_color_rgb((int32_t)pf32(which ? gpBkColor : gpFgColor));
}

static uint32_t fg_rgb(void)
{
    if (color()) { RGBColor c; rd_rgb(the_port + cpRGBFgColor, &c); return rgb_from(&c); }
    return old_port_rgb(0);
}

static uint32_t bk_rgb(void)
{
    if (color()) { RGBColor c; rd_rgb(the_port + cpRGBBkColor, &c); return rgb_from(&c); }
    return old_port_rgb(1);
}

/* ---- patterns: inline in old ports, type-0 PixPats in colour ports ---- */
#define PP_SIZE 28
#define PP_PAT1 20

static PixPatHandle new_pixpat(const Pattern *p)
{
    Handle h = NewHandleClear(PP_SIZE);
    if (h) {
        wr16(deref(h) + 14, 0xffff);            /* patXValid: no expanded data */
        memcpy(G(deref(h) + PP_PAT1), p->pat, 8);
    }
    return h;
}

/* which: gpBkPat / gpPnPat / gpFillPat */
static int pixpat_field(int which) { return which == gpBkPat ? cpBkPixPat : which == gpPnPat ? cpPnPixPat : cpFillPixPat; }

static void get_pat(int which, Pattern *p)
{
    if (color()) {
        Handle h = pf32(pixpat_field(which));
        if (h && deref(h)) { memcpy(p->pat, G(deref(h) + PP_PAT1), 8); return; }
        *p = which == gpBkPat ? qdWhite : qdBlack;
        return;
    }
    memcpy(p->pat, G(the_port + (uint32_t)which), 8);
}

void qd_get_pat(int which, Pattern *p) { get_pat(which, p); }

static void set_pat(int which, const Pattern *p)
{
    if (color()) {
        Handle h = pf32(pixpat_field(which));
        if (!h) {
            h = new_pixpat(p);
            pw32(pixpat_field(which), h);
        } else if (deref(h)) {
            wr16(deref(h), 0);                  /* back to an old-style pattern */
            memcpy(G(deref(h) + PP_PAT1), p->pat, 8);
        }
        return;
    }
    memcpy(G(the_port + (uint32_t)which), p->pat, 8);
}

/* PixPat (Imaging With QuickDraw, chapter 4): patType (2), patMap (4),
 * patData (4), patXData (4), patXValid (2), patXMap (4), pat1Data (8).
 * patType 0 is an old pattern (pat1Data, in the port's colours), 1 a full
 * colour pattern, 2 an RGB pattern (MakeRGBPat). An RGB pattern is its
 * colour, exactly, on the direct screen. A full-colour pattern is its
 * PixMap (patMap) and pixels (patData), tiled from the bitmap's origin as
 * the one-bit kind is: 1-, 2-, 4- and 8-bit indexed pixels through its
 * colour table (pmTable), 16- and 32-bit direct; at most 64 by 64. In a
 * 1-bit destination, or if its pixels can't be read, the one-bit form,
 * pat1Data, is drawn instead, as the book says QuickDraw does where it
 * can't use the colours. Ninefold's own: an RGB pattern keeps its colour
 * in patXData (QuickDraw's private expanded data), as an RGBColor. */
static void rgb_to_color(uint32_t rgb, RGBColor *c);
enum { PP_TYPE = 0, PP_MAP = 2, PP_DATA = 6, PP_XDATA = 10, PP_XVALID = 14, PP_XMAP = 16 };
enum { oldPat = 0, newPat = 1, rgbPat = 2 };

static bool pp_rgb(Handle h, uint32_t *rgb)
{
    if (!h || !deref(h) || (int16_t)rd16(deref(h) + PP_TYPE) != rgbPat)
        return false;
    Handle x = rd32(deref(h) + PP_XDATA);
    if (!x || !deref(x) || GetHandleSize(x) < 6)
        return false;
    RGBColor c;
    rd_rgb(deref(x), &c);
    *rgb = rgb_from(&c);
    return true;
}

static void pp_pat1(Handle h, Pattern *p)
{
    if (h && deref(h))
        memcpy(p->pat, G(deref(h) + PP_PAT1), 8);
    else
        *p = qdBlack;
}

PixPatHandle NewPixPat(void)
{
    Handle h = NewHandleClear(PP_SIZE);
    if (!h)
        return 0;
    Handle map = NewHandleClear(50), data = NewHandleClear(0);   /* a PixMap record; no pixels yet */
    uint32_t b = deref(h);
    wr16(b + PP_TYPE, newPat);
    wr32(b + PP_MAP, map);
    wr32(b + PP_DATA, data);
    wr16(b + PP_XVALID, 0xffff);
    memcpy(G(b + PP_PAT1), qdBlack.pat, 8);
    return h;
}

void DisposePixPat(PixPatHandle h)
{
    if (!h || !deref(h))
        return;
    uint32_t b = deref(h);
    Handle map = rd32(b + PP_MAP);
    Handle parts[5] = { map, rd32(b + PP_DATA), rd32(b + PP_XDATA), rd32(b + PP_XMAP),
                        map && deref(map) && GetHandleSize(map) >= 50 ? rd32(deref(map) + 42) : 0 };   /* pmTable */
    for (int i = 0; i < 5; i++)
        if (parts[i])
            DisposeHandle(parts[i]);
    DisposeHandle(h);
}

/* MakeRGBPat: the pattern becomes the colour (patType 2); its pat1Data
 * is black where the colour is darker than mid-grey, else white */
void MakeRGBPat(PixPatHandle h, const RGBColor *c)
{
    if (!h || !deref(h))
        return;
    Handle x = rd32(deref(h) + PP_XDATA);
    if (!x) {
        x = NewHandleClear(6);
        if (!x)
            return;
        wr32(deref(h) + PP_XDATA, x);
    } else if (GetHandleSize(x) < 6) {
        SetHandleSize(x, 6);
        if (GetHandleSize(x) < 6)
            return;
    }
    wr16(deref(x), c->red);
    wr16(deref(x) + 2, c->green);
    wr16(deref(x) + 4, c->blue);
    uint32_t b = deref(h);
    wr16(b + PP_TYPE, rgbPat);
    wr16(b + PP_XVALID, 0xffff);
    bool dark = (uint32_t)c->red * 30 + (uint32_t)c->green * 59 + (uint32_t)c->blue * 11 < 0x8000u * 100;
    memcpy(G(b + PP_PAT1), (dark ? qdBlack : qdWhite).pat, 8);
}

/* a copy of a handle's contents into the handle in field `off` of
 * dst's record (made if there is none); false if memory ran out */
static bool copy_part(Handle dst, uint32_t off, Handle from)
{
    Handle to = rd32(deref(dst) + off);
    Size n = from && deref(from) ? GetHandleSize(from) : 0;
    if (!to) {
        to = NewHandle(n);
        if (!to)
            return false;
        wr32(deref(dst) + off, to);
    } else {
        SetHandleSize(to, n);
        if (GetHandleSize(to) != n)
            return false;
    }
    if (n)
        memmove(G(deref(to)), G(deref(from)), (size_t)n);
    return true;
}

/* the type, one-bit form and colour or pixels of one pattern into another */
static void pp_copy(Handle dst, Handle src)
{
    if (!dst || !src || !deref(dst) || !deref(src) || dst == src)
        return;
    uint32_t rgb;
    if (pp_rgb(src, &rgb)) {
        RGBColor c;
        rgb_to_color(rgb, &c);
        MakeRGBPat(dst, &c);
        return;
    }
    int16_t type = (int16_t)rd16(deref(src) + PP_TYPE);
    Handle smap = rd32(deref(src) + PP_MAP);
    if (type == newPat && smap && deref(smap) && GetHandleSize(smap) >= 50) {
        Handle dmap = rd32(deref(dst) + PP_MAP);
        Handle oldct = dmap && deref(dmap) && GetHandleSize(dmap) >= 50 ? rd32(deref(dmap) + 42) : 0;
        if (!copy_part(dst, PP_MAP, smap) || !copy_part(dst, PP_DATA, rd32(deref(src) + PP_DATA)))
            type = oldPat;                      /* no room: its one-bit form */
        else {
            dmap = rd32(deref(dst) + PP_MAP);
            Handle sct = rd32(deref(dmap) + 42), ct = 0;
            if (sct && deref(sct)) {            /* its own copy of the colour table */
                Size n = GetHandleSize(sct);
                ct = oldct ? oldct : NewHandle(n);
                if (ct && oldct) SetHandleSize(ct, n);
                if (ct && GetHandleSize(ct) == n)
                    memmove(G(deref(ct)), G(deref(sct)), (size_t)n);
                else
                    ct = 0;
            } else if (oldct)
                DisposeHandle(oldct);
            wr32(deref(dmap) + 42, ct);
        }
    }
    wr16(deref(dst) + PP_TYPE, (uint16_t)type);
    memcpy(G(deref(dst) + PP_PAT1), G(deref(src) + PP_PAT1), 8);
}

/* GetPixPat: a 'ppat' resource (Imaging With QuickDraw, "The Pixel
 * Pattern Resource"): the PixPat record, then a PixMap record, the
 * pixels and the colour table, where the record's patMap and patData and
 * the PixMap's pmTable hold offsets from the resource's start. A new
 * PixPat with handles of its own; 0 if there is no such resource or it
 * doesn't hold together. */
PixPatHandle GetPixPat(int16_t id)
{
    Handle r = GetResource(FOUR_CC('p', 'p', 'a', 't'), id);
    if (!r || !deref(r))
        return 0;
    uint32_t n = (uint32_t)GetHandleSize(r), b = deref(r);
    if (n < PP_SIZE + 50)
        return 0;
    int16_t type = (int16_t)rd16(b + PP_TYPE);
    uint32_t mo = rd32(b + PP_MAP), dof = rd32(b + PP_DATA);
    if (mo > n - 50 || dof > n)
        return 0;
    uint32_t m = b + mo, ct = rd32(m + 42);
    Rect bd;
    rd_rect(m + 6, &bd);
    uint32_t rows = (uint32_t)(bd.bottom - bd.top), rb = rd16(m + 4) & 0x3fff;
    uint32_t dlen = rows * rb;
    if (bd.bottom <= bd.top || dof + dlen > n || (ct && (ct > n - 8)))
        return 0;
    uint32_t ctlen = ct ? 8 + 8 * (uint32_t)((int16_t)rd16(b + ct + 6) + 1) : 0;
    if (ct && ct + ctlen > n)
        return 0;
    PixPatHandle h = NewHandleClear(PP_SIZE);
    Handle map = NewHandle(50), data = NewHandle((Size)dlen), cth = ct ? NewHandle((Size)ctlen) : 0;
    if (!h || !map || !data || (ct && !cth)) {
        if (h) DisposeHandle(h);
        if (map) DisposeHandle(map);
        if (data) DisposeHandle(data);
        if (cth) DisposeHandle(cth);
        return 0;
    }
    b = deref(r);                               /* (allocation may have moved it) */
    memmove(G(deref(map)), G(b + mo), 50);
    if (dlen) memmove(G(deref(data)), G(b + dof), dlen);
    if (cth) memmove(G(deref(cth)), G(b + ct), ctlen);
    wr32(deref(map), 0);                        /* baseAddr: the pixels are patData's */
    wr32(deref(map) + 42, cth);
    uint32_t p = deref(h);
    wr16(p + PP_TYPE, (uint16_t)(type == oldPat ? oldPat : newPat));
    wr32(p + PP_MAP, map);
    wr32(p + PP_DATA, data);
    wr16(p + PP_XVALID, 0xffff);
    memcpy(G(p + PP_PAT1), G(b + PP_PAT1), 8);
    return h;
}

static uint32_t src_rgb(const struct bits *b, int x, int y);

/* A full-colour pattern's pixels as colours, row by row; false if it has
 * none Ninefold can read. */
#define TILE_MAX 64
struct tile { int w, h; uint32_t px[TILE_MAX * TILE_MAX]; };
static struct tile the_tile;

static bool pp_tile(Handle h, struct tile *t)
{
    if (!h || !deref(h) || (int16_t)rd16(deref(h) + PP_TYPE) != newPat)
        return false;
    Handle map = rd32(deref(h) + PP_MAP), data = rd32(deref(h) + PP_DATA);
    if (!map || !deref(map) || GetHandleSize(map) < 50 || !data || !deref(data))
        return false;
    uint32_t m = deref(map);
    Rect bd;
    rd_rect(m + 6, &bd);
    int w = bd.right - bd.left, hh = bd.bottom - bd.top, rb = rd16(m + 4) & 0x3fff;
    int n = rd16(m + PM_PIXELSIZE);
    if (w <= 0 || hh <= 0 || w > TILE_MAX || hh > TILE_MAX || rb * 8 < w * n || GetHandleSize(data) < (Size)rb * hh)
        return false;
    uint32_t ct = 0;
    if (n <= 8) {
        Handle cth = rd32(m + 42);
        if (n != 1 && n != 2 && n != 4 && n != 8)
            return false;
        if (!cth || !deref(cth) || GetHandleSize(cth) < 8)
            return false;
        ct = deref(cth);
        if ((uint32_t)GetHandleSize(cth) < 8 + 8 * (uint32_t)((int16_t)rd16(ct + 6) + 1))
            return false;
    } else if (n != 16 && n != 32)
        return false;
    struct bits sb = { .base = G(deref(data)), .rowbytes = rb, .depth = SRC_DEEP, .bounds = { 0, 0, (int16_t)hh, (int16_t)w },
                       .pixsize = n, .ctab = ct };
    const uint8_t *base = G(deref(data));
    t->w = w;
    t->h = hh;
    for (int y = 0; y < hh; y++)
        for (int x = 0; x < w; x++) {
            uint32_t c;
            if (n == 32) {
                const uint8_t *q = base + (size_t)y * (size_t)rb + 4 * (size_t)x;
                c = (uint32_t)q[1] << 16 | (uint32_t)q[2] << 8 | q[3];
            } else
                c = src_rgb(&sb, x, y);
            t->px[y * w + x] = c;
        }
    return true;
}


void CopyPixPat(PixPatHandle src, PixPatHandle dst) { pp_copy(dst, src); }

/* PenPixPat, BackPixPat: in a colour port, the port's own pattern takes
 * the given one's (so the program keeps its handle to dispose of); in an
 * old port, its one-bit form */
static void pixpat_into(int which, PixPatHandle pp)
{
    if (!the_port || !pp || !deref(pp))
        return;
    Pattern p;
    pp_pat1(pp, &p);
    set_pat(which, &p);
    if (color())
        pp_copy(pf32(pixpat_field(which)), pp);
}
void PenPixPat(PixPatHandle pp) { pixpat_into(gpPnPat, pp); }
void BackPixPat(PixPatHandle pp) { pixpat_into(gpBkPat, pp); }

/* ---- the painter ---- */
/* The port's clip as a native region: visRgn ∩ clipRgn ∩ portRect ∩ bounds. */
static bool port_clip(const struct bits *b, struct nrgn *clip)
{
    struct nrgn v, c, t;
    nr_init(&v); nr_init(&c); nr_init(&t);
    nr_from_handle(&v, pf32(gpVisRgn));
    nr_from_handle(&c, pf32(gpClipRgn));
    Rect pr;
    rd_rect(the_port + gpPortRect, &pr);
    SectRect(&pr, &b->bounds, &pr);
    nr_rect(&t, pr.left, pr.top, pr.right, pr.bottom);
    if (!pf32(gpVisRgn)) nr_copy(&v, &t);
    if (!pf32(gpClipRgn)) nr_copy(&c, &t);
    nr_op(&v, &c, NR_SECT, clip);
    nr_op(clip, &t, NR_SECT, &v);
    nr_free(clip);
    *clip = v;
    nr_free(&c); nr_free(&t);
    return !nr_empty(clip);
}

uint32_t qd_paper = ~0u;

/* ---- night (2.0; see quickdraw.h) ---- */
bool qd_night;
bool (*qd_night_port)(GrafPtr p);
const uint32_t *qd_glass;
int qd_glass_w;
bool qd_is_night(void) { return qd_night && the_port && (!qd_night_port || qd_night_port(the_port)); }

/* what a grey of each lightness becomes, white first: a step is 17 */
static const uint32_t night_grey[16] = {
    0xf5f3ff, 0xf0edff, 0xe6e2fb, 0xdad5f4, 0xcbc5ea, 0xbbb4e0, 0xaaa2d4, 0x9a92c8,
    0x8981b8, 0x7870a6, 0x675f94, 0x574f82, 0x484071, 0x3b3362, 0x2f2755, 0x1f1842,
};
static uint32_t between(uint32_t a, uint32_t b, int t)          /* t of 256 is b */
{
    uint32_t v = 0;
    for (int s = 0; s < 24; s += 8)
        v |= (uint32_t)((int)(a >> s & 255) + ((int)(b >> s & 255) - (int)(a >> s & 255)) * t / 256) << s;
    return v;
}
uint32_t qd_night_fill(uint32_t c)
{
    if (c == QD_WHITE)
        return 0xffffff;
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
    int hi = MAX(r, MAX(g, b)), lo = MIN(r, MIN(g, b)), l = (r * 30 + g * 59 + b * 11) / 100;
    int keep = MIN(MAX((hi - lo - 44) * 4, 0), 256);            /* how much of a colour it is */
    uint32_t n = between(night_grey[l / 17], night_grey[MIN(l / 17 + 1, 15)], l % 17 * 256 / 17);
    return keep ? between(n, c, keep) : n;
}
uint32_t qd_night_ink(uint32_t c)
{
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
    if (r + g + b > 640)
        return c;                           /* white words are on something strong */
    uint32_t n = qd_night_fill(c);
    int l = (int)((n >> 16 & 255) * 30 + (n >> 8 & 255) * 59 + (n & 255) * 11) / 100;
    return l < 150 ? between(n, 0xffffff, (150 - l) * 200 / 150) : n;       /* a deep colour as bright as can be read */
}
static bool inking;                         /* what is painted is words */

static uint32_t paper_line(int y) { return y & 2 ? qd_paper - 0x040404u : qd_paper + 0x040404u; }
bool qd_lined;                              /* paper has fine stripes (Glass) */

/* Paint `shape` (local coordinates) on bits b, already clipped. */
static void paint_spans(const struct bits *b, const struct nrgn *area, const Pattern *pat, int mode,
                        uint32_t fg, uint32_t bk)
{
    if (mode == hilite)
        mode = patXor;
    if (mode < srcCopy || mode > notPatBic)
        mode = patCopy;
    bool inv = mode & 4;                                     /* notPat* (and notSrc*) */
    int op = mode & 3;                                       /* copy, or, xor, bic */
    uint32_t wf = word_of_rgb(fg), wb = word_of_rgb(bk), wx = word_of_rgb(0xffffff);
    bool fbit = fg != 0xffffff, bbit = bk == 0x000000;      /* 1-bit: black ink sets bits */
    bool gf = false, gb = false;
    const uint32_t *behind = NULL;
    if (b->depth == 32 && op != 2 && qd_is_night()) {
        if (qd_glass && is_screen(b))
            gf = fg == qd_paper && !inking, gb = bk == qd_paper, behind = qd_glass;
        wf = word_of_rgb(inking ? qd_night_ink(fg) : qd_night_fill(fg));
        wb = word_of_rgb(qd_night_fill(bk));
    }
    int sw = b->bounds.right - b->bounds.left;
    for (int i = 0; i < area->nb; i++) {
        const struct nband *bd = &area->b[i];
        for (int y = bd->top; y < bd->bot; y++) {
            uint8_t prow = pat->pat[(y - b->bounds.top) & 7];
            if (qd_lined && qd_paper <= 0xffffff && b->depth == 32) {
                wf = word_of_rgb(fg == qd_paper ? paper_line(y) : fg);
                wb = word_of_rgb(bk == qd_paper ? paper_line(y) : bk);
            }
            for (int k = 0; k < bd->n; k++) {
                const struct nspan *s = &area->s[bd->first + k];
                if (b->depth == 32) {
                    uint32_t *p = px32(b, s->l, y);
                    if (gf || gb) {
                        const uint32_t *g = behind + (y - b->bounds.top) * sw + s->l - b->bounds.left;
                        for (int x = s->l; x < s->r; x++, p++, g++) {
                            bool bit = ((prow >> (7 - ((x - b->bounds.left) & 7))) & 1) ^ inv;
                            if (bit && op != 3)
                                *p = gf ? word_of_rgb(*g) : wf;
                            else if (!bit == !op)
                                *p = gb ? word_of_rgb(*g) : wb;
                        }
                        continue;
                    }
                    for (int x = s->l; x < s->r; x++, p++) {
                        bool bit = ((prow >> (7 - ((x - b->bounds.left) & 7))) & 1) ^ inv;
                        switch (op) {
                        case 0: *p = bit ? wf : wb; break;
                        case 1: if (bit) *p = wf; break;
                        case 2: if (bit) *p ^= wx; break;
                        default: if (bit) *p = wb; break;
                        }
                    }
                } else {
                    for (int x = s->l; x < s->r; x++) {
                        bool bit = ((prow >> (7 - ((x - b->bounds.left) & 7))) & 1) ^ inv;
                        switch (op) {
                        case 0: bit_set(b, x, y, bit ? fbit : bbit); break;
                        case 1: if (bit) bit_set(b, x, y, fbit); break;
                        case 2: if (bit) bit_set(b, x, y, !bit_get(b, x, y)); break;
                        default: if (bit) bit_set(b, x, y, bbit); break;
                        }
                    }
                }
            }
        }
    }
}

/* Draw a shape region in the current port with a pattern and mode, in
 * the given colours. */
static void paint_in(const struct nrgn *shape, const Pattern *pat, int mode, uint32_t fg, uint32_t bk)
{
    struct bits b;
    struct nrgn clip, area;
    if (!port_bits(&b) || nr_empty(shape))
        return;
    nr_init(&clip); nr_init(&area);
    if (port_clip(&b, &clip)) {
        nr_op(shape, &clip, NR_SECT, &area);
        paint_spans(&b, &area, pat, mode, fg, bk);
        dirty(&b, &area.bbox);
    }
    nr_free(&clip); nr_free(&area);
}

static void paint(const struct nrgn *shape, const Pattern *pat, int mode) { paint_in(shape, pat, mode, fg_rgb(), bk_rgb()); }

/* Draw a shape with a full-colour pattern's pixels: patXor inverts where
 * the pattern isn't white (as the one-bit kind inverts where its bits are
 * set); every other mode copies them. Only into a 32-bit destination. */
static bool paint_tile(const struct nrgn *shape, Handle pp, int mode)
{
    struct bits b;
    if (!port_bits(&b) || b.depth != 32 || !pp_tile(pp, &the_tile))
        return false;
    const struct tile *t = &the_tile;
    struct nrgn clip, area;
    nr_init(&clip); nr_init(&area);
    if (!nr_empty(shape) && port_clip(&b, &clip)) {
        nr_op(shape, &clip, NR_SECT, &area);
        uint32_t wx = word_of_rgb(0xffffff);
        for (int i = 0; i < area.nb; i++) {
            const struct nband *bd = &area.b[i];
            for (int y = bd->top; y < bd->bot; y++) {
                const uint32_t *row = t->px + ((y - b.bounds.top) % t->h + t->h) % t->h * t->w;
                for (int k = 0; k < bd->n; k++) {
                    const struct nspan *sp = &area.s[bd->first + k];
                    uint32_t *p = px32(&b, sp->l, y);
                    for (int x = sp->l; x < sp->r; x++, p++) {
                        uint32_t c = row[((x - b.bounds.left) % t->w + t->w) % t->w];
                        if (mode == patXor || mode == notPatXor || mode == hilite) {
                            if (c != 0xffffff)
                                *p ^= wx;
                        } else
                            *p = word_of_rgb(c);
                    }
                }
            }
        }
        dirty(&b, &area.bbox);
    }
    nr_free(&clip); nr_free(&area);
    return true;
}

/* the FillC... calls' pattern, while one runs */
static PixPatHandle fill_pp;

/* a pattern of the port's (pen or background) that is an RGB pattern:
 * all its colour */
static bool port_rgb_pat(int which, uint32_t *rgb) { return color() && pp_rgb(pf32(pixpat_field(which)), rgb); }

/* Verbs */
enum verb { FRAME, PAINT, ERASE, INVERT, FILL };

static void record_shape(const struct nrgn *shape)
{
    struct nrgn t;
    nr_init(&t);
    nr_op(&rgn_acc, shape, NR_XOR, &t);
    nr_free(&rgn_acc);
    rgn_acc = t;
}

static void do_verb(enum verb v, const struct nrgn *shape, const Pattern *fillpat)
{
    Pattern p;
    uint32_t rgb;
    switch (v) {
    case FRAME:
    case PAINT:
        if (pf16(gpPnVis) < 0)
            return;
        if (port_rgb_pat(gpPnPat, &rgb)) {
            paint_in(shape, &qdBlack, pf16(gpPnMode), rgb, bk_rgb());
            break;
        }
        if (color() && paint_tile(shape, pf32(cpPnPixPat), pf16(gpPnMode)))
            break;
        get_pat(gpPnPat, &p);
        paint(shape, &p, pf16(gpPnMode));
        break;
    case ERASE:
        if (port_rgb_pat(gpBkPat, &rgb)) {
            paint_in(shape, &qdBlack, patCopy, rgb, rgb);
            break;
        }
        if (color() && paint_tile(shape, pf32(cpBkPixPat), patCopy))
            break;
        get_pat(gpBkPat, &p);
        paint(shape, &p, patCopy);
        break;
    case INVERT:
        paint(shape, &qdBlack, patXor);
        break;
    case FILL:
        if (fill_pp && pp_rgb(fill_pp, &rgb))
            paint_in(shape, &qdBlack, patCopy, rgb, bk_rgb());
        else if (fill_pp && paint_tile(shape, fill_pp, patCopy))
            ;
        else
            paint(shape, fillpat, patCopy);
        break;
    }
}

/* Outline = shape minus the same shape inset by the pen size. */
static void frame_of(struct nrgn *shape, const struct nrgn *inner)
{
    struct nrgn t;
    nr_init(&t);
    nr_op(shape, inner, NR_DIFF, &t);
    nr_free(shape);
    *shape = t;
}

/* ---- rectangles, ovals, round rects, arcs ---- */
static void rect_verb(enum verb v, const Rect *r, const Pattern *pat)
{
    if (!rgn_open && pic_recording()) {
        pic_rec_shape(PIC_RECT, v, r, 0, 0, pat);
        return;
    }
    struct nrgn s, in;
    nr_init(&s); nr_init(&in);
    sh_rect(&s, r);
    if (v == FRAME) {
        if (rgn_open) {
            record_shape(&s);
        } else {
            Rect i = *r;
            InsetRect(&i, pf16(gpPnSize + 2), pf16(gpPnSize));
            sh_rect(&in, &i);
            frame_of(&s, &in);
            do_verb(v, &s, pat);
        }
    } else {
        do_verb(v, &s, pat);
    }
    nr_free(&s); nr_free(&in);
}

void FrameRect(const Rect *r)  { rect_verb(FRAME, r, NULL); }
void PaintRect(const Rect *r)  { rect_verb(PAINT, r, NULL); }
void EraseRect(const Rect *r)  { rect_verb(ERASE, r, NULL); }
void InvertRect(const Rect *r) { rect_verb(INVERT, r, NULL); }
void FillRect(const Rect *r, const Pattern *p) { rect_verb(FILL, r, p); }

static void oval_verb(enum verb v, const Rect *r, const Pattern *pat)
{
    if (!rgn_open && pic_recording()) {
        pic_rec_shape(PIC_OVAL, v, r, 0, 0, pat);
        return;
    }
    struct nrgn s, in;
    nr_init(&s); nr_init(&in);
    sh_oval(&s, r);
    if (v == FRAME && rgn_open) {
        record_shape(&s);
    } else {
        if (v == FRAME) {
            Rect i = *r;
            InsetRect(&i, pf16(gpPnSize + 2), pf16(gpPnSize));
            sh_oval(&in, &i);
            frame_of(&s, &in);
        }
        do_verb(v, &s, pat);
    }
    nr_free(&s); nr_free(&in);
}

void FrameOval(const Rect *r)  { oval_verb(FRAME, r, NULL); }
void PaintOval(const Rect *r)  { oval_verb(PAINT, r, NULL); }
void EraseOval(const Rect *r)  { oval_verb(ERASE, r, NULL); }
void InvertOval(const Rect *r) { oval_verb(INVERT, r, NULL); }
void FillOval(const Rect *r, const Pattern *p) { oval_verb(FILL, r, p); }

static void rrect_verb(enum verb v, const Rect *r, int ow, int oh, const Pattern *pat)
{
    if (!rgn_open && pic_recording()) {
        pic_rec_shape(PIC_RRECT, v, r, ow, oh, pat);
        return;
    }
    struct nrgn s, in;
    nr_init(&s); nr_init(&in);
    sh_roundrect(&s, r, ow, oh);
    if (v == FRAME && rgn_open) {
        record_shape(&s);
    } else {
        if (v == FRAME) {
            int pw = pf16(gpPnSize + 2), ph = pf16(gpPnSize);
            Rect i = *r;
            InsetRect(&i, (int16_t)pw, (int16_t)ph);
            sh_roundrect(&in, &i, ow - 2 * pw, oh - 2 * ph);
            frame_of(&s, &in);
        }
        do_verb(v, &s, pat);
    }
    nr_free(&s); nr_free(&in);
}

void FrameRoundRect(const Rect *r, int16_t ow, int16_t oh)  { rrect_verb(FRAME, r, ow, oh, NULL); }
void PaintRoundRect(const Rect *r, int16_t ow, int16_t oh)  { rrect_verb(PAINT, r, ow, oh, NULL); }
void EraseRoundRect(const Rect *r, int16_t ow, int16_t oh)  { rrect_verb(ERASE, r, ow, oh, NULL); }
void InvertRoundRect(const Rect *r, int16_t ow, int16_t oh) { rrect_verb(INVERT, r, ow, oh, NULL); }
void FillRoundRect(const Rect *r, int16_t ow, int16_t oh, const Pattern *p) { rrect_verb(FILL, r, ow, oh, p); }

static void arc_verb(enum verb v, const Rect *r, int start, int arc, const Pattern *pat)
{
    if (!rgn_open && pic_recording()) {
        pic_rec_shape(PIC_ARC, v, r, start, arc, pat);
        return;
    }
    struct nrgn s;
    nr_init(&s);
    if (v == FRAME) {                           /* only the curved edge, pen-thick */
        Rect i = *r;
        InsetRect(&i, pf16(gpPnSize + 2), pf16(gpPnSize));
        sh_arc(&s, r, start, arc, &i);
    } else {
        sh_arc(&s, r, start, arc, NULL);
    }
    do_verb(v, &s, pat);
    nr_free(&s);
}

void FrameArc(const Rect *r, int16_t s, int16_t a)  { arc_verb(FRAME, r, s, a, NULL); }
void PaintArc(const Rect *r, int16_t s, int16_t a)  { arc_verb(PAINT, r, s, a, NULL); }
void EraseArc(const Rect *r, int16_t s, int16_t a)  { arc_verb(ERASE, r, s, a, NULL); }
void InvertArc(const Rect *r, int16_t s, int16_t a) { arc_verb(INVERT, r, s, a, NULL); }
void FillArc(const Rect *r, int16_t s, int16_t a, const Pattern *p) { arc_verb(FILL, r, s, a, p); }

/* ---- regions as shapes ---- */
static void rgn_verb(enum verb v, RgnHandle h, const Pattern *pat)
{
    if (!rgn_open && pic_recording()) {
        pic_rec_rgn(v, h, pat);
        return;
    }
    struct nrgn s, in;
    nr_init(&s); nr_init(&in);
    nr_from_handle(&s, h);
    if (v == FRAME && rgn_open) {
        record_shape(&s);
    } else {
        if (v == FRAME) {
            nr_copy(&in, &s);
            nr_inset(&in, pf16(gpPnSize + 2), pf16(gpPnSize));
            frame_of(&s, &in);
        }
        do_verb(v, &s, pat);
    }
    nr_free(&s); nr_free(&in);
}

void FrameRgn(RgnHandle r)  { rgn_verb(FRAME, r, NULL); }
void PaintRgn(RgnHandle r)  { rgn_verb(PAINT, r, NULL); }
void EraseRgn(RgnHandle r)  { rgn_verb(ERASE, r, NULL); }
void InvertRgn(RgnHandle r) { rgn_verb(INVERT, r, NULL); }
void FillRgn(RgnHandle r, const Pattern *p) { rgn_verb(FILL, r, p); }

/* ---- pen and lines ---- */
void HidePen(void) { pw16(gpPnVis, pf16(gpPnVis) - 1); }
void ShowPen(void) { pw16(gpPnVis, pf16(gpPnVis) + 1); }
void GetPen(Point *p) { p->v = pf16(gpPnLoc); p->h = pf16(gpPnLoc + 2); }
void PenSize(int16_t w, int16_t h) { pw16(gpPnSize, h); pw16(gpPnSize + 2, w); }
void PenMode(int16_t m) { pw16(gpPnMode, m); }
void PenPat(const Pattern *p) { set_pat(gpPnPat, p); }

void PenNormal(void)
{
    PenSize(1, 1);
    PenMode(patCopy);
    PenPat(&qdBlack);
}

void MoveTo(int16_t h, int16_t v) { pw16(gpPnLoc, v); pw16(gpPnLoc + 2, h); }
void Move(int16_t dh, int16_t dv) { MoveTo((int16_t)(pf16(gpPnLoc + 2) + dh), (int16_t)(pf16(gpPnLoc) + dv)); }

static void record_segment(Point a, Point b)
{
    if (rec_n == rec_cap) {
        int nc = rec_cap ? rec_cap * 2 : 64;
        Point *na = qd_alloc(sizeof(Point) * 2 * (size_t)nc);
        if (!na)
            return;
        if (rec_a) {
            memcpy(na, rec_a, sizeof(Point) * (size_t)rec_n);
            memcpy(na + nc, rec_b, sizeof(Point) * (size_t)rec_n);
            qd_free(rec_a);
        }
        rec_a = na;
        rec_b = na + nc;
        rec_cap = nc;
    }
    rec_a[rec_n] = a;
    rec_b[rec_n++] = b;
}

static void poly_add(Point p);

void LineTo(int16_t h, int16_t v)
{
    Point a, b = { v, h };
    GetPen(&a);
    if (rgn_open)
        record_segment(a, b);
    if (poly_open) {
        if (rd16(deref(poly_open)) == 10)
            poly_add(a);                        /* the polygon starts at the pen location */
        poly_add(b);
    }
    if (!rgn_open && !poly_open && pic_recording()) {
        pic_rec_line(a, b);
    } else if (!rgn_open && !poly_open) {
        struct nrgn s;
        nr_init(&s);
        sh_line(&s, a, b, pf16(gpPnSize + 2), pf16(gpPnSize));
        do_verb(PAINT, &s, NULL);
        nr_free(&s);
    }
    MoveTo(h, v);
}

void Line(int16_t dh, int16_t dv) { LineTo((int16_t)(pf16(gpPnLoc + 2) + dh), (int16_t)(pf16(gpPnLoc) + dv)); }

/* ---- region recording ---- */
void OpenRgn(void)
{
    nr_init(&rgn_acc);
    rec_n = 0;
    rgn_open = true;
    HidePen();
}

void CloseRgn(RgnHandle dst)
{
    if (!rgn_open)
        return;
    struct nrgn e, t;
    nr_init(&e); nr_init(&t);
    sh_edges(&e, rec_a, rec_b, rec_n);           /* even-odd inside the recorded lines */
    nr_op(&rgn_acc, &e, NR_XOR, &t);
    nr_to_handle(&t, dst);
    nr_free(&e); nr_free(&t); nr_free(&rgn_acc);
    qd_free(rec_a);
    rec_a = rec_b = NULL;
    rec_n = rec_cap = 0;
    rgn_open = false;
    ShowPen();
}

/* ---- polygons: polySize (2), polyBBox (8), points (v, h) ---- */
static void poly_add(Point p)
{
    Size n = GetHandleSize(poly_open);
    SetHandleSize(poly_open, n + 4);
    if (MemError())
        return;
    uint32_t q = deref(poly_open);
    wr16(q + (uint32_t)n, (uint16_t)p.v);
    wr16(q + (uint32_t)n + 2, (uint16_t)p.h);
    wr16(q, (uint16_t)(n + 4));
    Rect bb;
    rd_rect(q + 2, &bb);
    if (n == 10) {
        bb = (Rect){ p.v, p.h, p.v, p.h };
    } else {
        bb.top = MIN(bb.top, p.v); bb.left = MIN(bb.left, p.h);
        bb.bottom = MAX(bb.bottom, p.v); bb.right = MAX(bb.right, p.h);
    }
    wr_rect(q + 2, &bb);
}

PolyHandle OpenPoly(void)
{
    poly_open = NewHandleClear(10);
    if (!poly_open)
        return 0;
    wr16(deref(poly_open), 10);
    HidePen();                                  /* the first LineTo adds the pen location */
    return poly_open;
}

void ClosePoly(void)
{
    if (poly_open) {
        poly_open = 0;
        ShowPen();
    }
}

void KillPoly(PolyHandle p) { if (p) DisposeHandle(p); }

void OffsetPoly(PolyHandle p, int16_t dh, int16_t dv)
{
    uint32_t q = deref(p);
    int n = (rd16(q) - 10) / 4;
    for (int i = 0; i < n; i++) {
        uint32_t a = q + 10 + 4 * (uint32_t)i;
        wr16(a, (uint16_t)(rd16(a) + dv));
        wr16(a + 2, (uint16_t)(rd16(a + 2) + dh));
    }
    Rect bb;
    rd_rect(q + 2, &bb);
    OffsetRect(&bb, dh, dv);
    wr_rect(q + 2, &bb);
}

static int poly_points(PolyHandle p, Point **pts)
{
    uint32_t q = p ? deref(p) : 0;
    if (!q)
        return 0;
    int n = (rd16(q) - 10) / 4;
    *pts = qd_alloc(sizeof(Point) * (size_t)(n + 1));
    if (!*pts)
        return 0;
    for (int i = 0; i < n; i++) {
        (*pts)[i].v = (int16_t)rd16(q + 10 + 4 * (uint32_t)i);
        (*pts)[i].h = (int16_t)rd16(q + 12 + 4 * (uint32_t)i);
    }
    return n;
}

static void poly_verb(enum verb v, PolyHandle ph, const Pattern *pat)
{
    if (!rgn_open && !poly_open && pic_recording()) {
        pic_rec_poly(v, ph, pat);
        return;
    }
    Point *p = NULL;
    int n = poly_points(ph, &p);
    if (n < 2) {
        qd_free(p);
        return;
    }
    if (v == FRAME) {                           /* the lines as recorded (not closed) */
        Point save;
        GetPen(&save);
        MoveTo(p[0].h, p[0].v);
        for (int i = 1; i < n; i++)
            LineTo(p[i].h, p[i].v);
        MoveTo(save.h, save.v);
    } else {
        Point *b = qd_alloc(sizeof(Point) * (size_t)n);
        if (b) {
            for (int i = 0; i < n; i++)
                b[i] = p[(i + 1) % n];          /* closed implicitly */
            struct nrgn s;
            nr_init(&s);
            sh_edges(&s, p, b, n);
            do_verb(v, &s, pat);
            nr_free(&s);
            qd_free(b);
        }
    }
    qd_free(p);
}

void FramePoly(PolyHandle p)  { poly_verb(FRAME, p, NULL); }
void PaintPoly(PolyHandle p)  { poly_verb(PAINT, p, NULL); }
void ErasePoly(PolyHandle p)  { poly_verb(ERASE, p, NULL); }
void InvertPoly(PolyHandle p) { poly_verb(INVERT, p, NULL); }
void FillPoly(PolyHandle p, const Pattern *pat) { poly_verb(FILL, p, pat); }

/* FillCRect and the others: the verbs with a PixPat */
#define FILLC(call) do { Pattern p1; pp_pat1(pp, &p1); fill_pp = pp; call; fill_pp = 0; } while (0)
void FillCRect(const Rect *r, PixPatHandle pp) { FILLC(rect_verb(FILL, r, &p1)); }
void FillCOval(const Rect *r, PixPatHandle pp) { FILLC(oval_verb(FILL, r, &p1)); }
void FillCRoundRect(const Rect *r, int16_t ow, int16_t oh, PixPatHandle pp) { FILLC(rrect_verb(FILL, r, ow, oh, &p1)); }
void FillCArc(const Rect *r, int16_t s, int16_t a, PixPatHandle pp) { FILLC(arc_verb(FILL, r, s, a, &p1)); }
void FillCRgn(RgnHandle r, PixPatHandle pp) { FILLC(rgn_verb(FILL, r, &p1)); }
void FillCPoly(PolyHandle ph, PixPatHandle pp) { FILLC(poly_verb(FILL, ph, &p1)); }

/* ---- text ---- */
void TextFont(int16_t f) { pw16(gpTxFont, f); }
void TextFace(int16_t f) { wr8(the_port + gpTxFace, (uint8_t)f); }
void TextMode(int16_t m) { pw16(gpTxMode, m); }
void TextSize(int16_t s) { pw16(gpTxSize, s); }

static bool port_font(struct fm_font *f)
{
    int16_t size = pf16(gpTxSize);
    return fm_get(pf16(gpTxFont), size ? size : 12, rd8(the_port + gpTxFace), f);
}

int16_t TextWidth(const void *text, int16_t first, int16_t count)
{
    struct fm_font f;
    if (!port_font(&f) || count <= 0)
        return 0;
    return (int16_t)fm_text_width(&f, (const char *)text + first, count);
}

int16_t CharWidth(uint8_t c) { return TextWidth(&c, 0, 1); }
int16_t StringWidth(const uint8_t *s) { return TextWidth(s + 1, 0, s[0]); }

void GetFontInfo(FontInfo *info)
{
    struct fm_font f;
    struct fm_metrics m = { 0, 0, 0, 0 };
    if (port_font(&f))
        fm_metrics(&f, &m);
    info->ascent = (int16_t)m.ascent;
    info->descent = (int16_t)m.descent;
    info->widMax = (int16_t)m.widmax;
    info->leading = (int16_t)m.leading;
}

/* Smooth text: in a 32-bit destination, srcOr and srcCopy text with a
 * greymap is blended into the pixels by its coverage (the foreground colour
 * over what is there), inside the port's clip. Other modes, 1-bit
 * destinations and region recording take the 1-bit path below. */
static bool smooth_text(const struct fm_font *f, const char *s, int count, Point pen,
                        const struct fm_metrics *m, int w, int h, int pad, int mw)
{
    struct bits b;
    int mode = pf16(gpTxMode);
    if ((mode != srcOr && mode != srcCopy) || !port_bits(&b) || b.depth != 32)
        return false;
    uint32_t *cov = qd_alloc(sizeof(uint32_t) * (size_t)mw * (size_t)h);
    if (!cov)
        return false;
    memset(cov, 0, sizeof(uint32_t) * (size_t)mw * (size_t)h);
    struct fm_target t = { cov, mw, 0, 0, mw, h, FM_COVER };
    fm_draw(f, &t, pad, m->ascent, s, count, 0);
    if (mode == srcCopy) {
        struct nrgn box;
        nr_init(&box);
        nr_rect(&box, pen.h, pen.v - m->ascent, pen.h + w, pen.v + m->descent);
        paint(&box, &qdWhite, patCopy);
        nr_free(&box);
    }
    struct nrgn clip;
    nr_init(&clip);
    if (port_clip(&b, &clip)) {
        uint32_t ink = word_of_rgb(qd_is_night() ? qd_night_ink(fg_rgb()) : fg_rgb());
        int x0 = pen.h - pad, y0 = pen.v - m->ascent;
        Rect drawn = { 0x7fff, 0x7fff, -0x7fff, -0x7fff };
        struct nr_cursor cur;
        nr_cursor_init(&cur, &clip);
        for (int r = 0; r < h; r++) {
            int y = y0 + r, ns;
            const struct nspan *sp = nr_row(&cur, y, &ns);
            for (int k = 0; k < ns; k++) {
                int l = MAX(sp[k].l, x0), rt = MIN(sp[k].r, x0 + mw);
                for (int x = l; x < rt; x++) {
                    uint32_t c = cov[r * mw + (x - x0)];
                    if (!c)
                        continue;
                    uint32_t *p = px32(&b, x, y);
                    if (c >= 255) {
                        *p = ink;
                    } else {
                        uint32_t o = *p, out = 0;
                        for (int sh = 0; sh < 32; sh += 8) {
                            int a = (int)((o >> sh) & 0xff), bb = (int)((ink >> sh) & 0xff);
                            out |= (uint32_t)(a + ((bb - a) * (int)c + 127) / 255) << sh;
                        }
                        *p = out;
                    }
                    if (x < drawn.left) drawn.left = (int16_t)x;
                    if (x >= drawn.right) drawn.right = (int16_t)(x + 1);
                    if (y < drawn.top) drawn.top = (int16_t)y;
                    if (y >= drawn.bottom) drawn.bottom = (int16_t)(y + 1);
                }
            }
        }
        dirty(&b, &drawn);
    }
    nr_free(&clip);
    qd_free(cov);
    return true;
}

/* Render the text as a 1-bit mask, turn it into a region, and paint that
 * in the text mode: srcOr ink only, srcCopy also the background box. */
void DrawText(const void *text, int16_t first, int16_t count)
{
    struct fm_font f;
    if (count <= 0 || !port_font(&f))
        return;
    const char *s = (const char *)text + first;
    struct fm_metrics m;
    fm_metrics(&f, &m);
    int w = fm_text_width(&f, s, count), h = m.ascent + m.descent + 2;
    Point pen;
    GetPen(&pen);
    if (!rgn_open && pic_recording()) {
        pic_rec_text(pen, (const uint8_t *)s, count);
        MoveTo((int16_t)(pen.h + w), pen.v);
        return;
    }
    int pad = 8, mw = w + 2 * pad;
    if (!rgn_open && f.grey && smooth_text(&f, s, count, pen, &m, w, h, pad, mw)) {
        MoveTo((int16_t)(pen.h + w), pen.v);
        return;
    }
    uint32_t *mask = qd_alloc(sizeof(uint32_t) * (size_t)mw * (size_t)h);
    if (mask) {
        memset(mask, 0, sizeof(uint32_t) * (size_t)mw * (size_t)h);
        struct fm_target t = { mask, mw, 0, 0, mw, h, FM_SET };
        fm_draw(&f, &t, pad, m.ascent, s, count, 1);
        struct nrgn ink, box;
        nr_init(&ink); nr_init(&box);
        for (int y = 0; y < h; y++) {
            nr_add_band(&ink, pen.v - m.ascent + y, pen.v - m.ascent + y + 1);
            int x = 0;
            while (x < mw) {
                while (x < mw && !mask[y * mw + x]) x++;
                int st = x;
                while (x < mw && mask[y * mw + x]) x++;
                if (x > st)
                    nr_add_span(&ink, pen.h - pad + st, pen.h - pad + x);
            }
        }
        nr_finish(&ink);
        int mode = pf16(gpTxMode);
        bool inv = mode >= notSrcCopy && mode <= notSrcBic;
        if (inv) {                              /* the ink becomes the box minus the glyphs */
            struct nrgn t2;
            nr_init(&t2);
            nr_rect(&box, pen.h, pen.v - m.ascent, pen.h + w, pen.v + m.descent);
            nr_op(&box, &ink, NR_DIFF, &t2);
            nr_free(&ink);
            ink = t2;
            mode -= 4;
        }
        if (mode == srcCopy) {
            nr_rect(&box, pen.h, pen.v - m.ascent, pen.h + w, pen.v + m.descent);
            paint(&box, &qdWhite, patCopy);
            mode = srcOr;
        }
        int pmode = mode == srcXor ? patXor : mode == srcBic ? patBic : patOr;
        inking = true;
        paint(&ink, &qdBlack, pmode);
        inking = false;
        nr_free(&ink); nr_free(&box);
        qd_free(mask);
    }
    MoveTo((int16_t)(pen.h + w), pen.v);
}

void DrawChar(uint8_t c) { DrawText(&c, 0, 1); }
void DrawString(const uint8_t *s) { DrawText(s + 1, 0, s[0]); }
void qd_draw_cstring(const char *s) { DrawText(s, 0, (int16_t)strlen(s)); }

/* ---- CopyBits ---- */
static uint32_t src_rgb(const struct bits *b, int x, int y)
{
    if (b->depth == 32)
        return rgb_of_word(*px32(b, x, y));
    if (b->depth == SRC_DEEP) {
        const uint8_t *row = b->base + (size_t)(y - b->bounds.top) * (size_t)b->rowbytes;
        int i = x - b->bounds.left, n = b->pixsize;
        if (n == 16) {                          /* xRRRRRGGGGGBBBBB */
            unsigned v = (unsigned)row[2 * i] << 8 | row[2 * i + 1];
            unsigned r = v >> 10 & 31, g = v >> 5 & 31, bl = v & 31;
            return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (bl << 3 | bl >> 2);
        }
        int bit = i * n;
        unsigned v = (unsigned)row[bit >> 3] >> (8 - n - (bit & 7)) & ((1u << n) - 1);
        /* ColorTable: ctSeed, ctFlags, ctSize (entries - 1), then ColorSpecs
         * of value and RGB; a device table (ctFlags bit 15) is in index order */
        uint32_t ct = b->ctab;
        int count = (int16_t)rd16(ct + 6) + 1;
        bool dev = rd16(ct + 4) & 0x8000;
        for (int k = 0; k < count; k++) {
            uint32_t e = ct + 8 + 8 * (uint32_t)k;
            if (dev ? (unsigned)k == v : (rd16(e) & 0xff) == v)
                return (uint32_t)(rd16(e + 2) >> 8) << 16 | (uint32_t)(rd16(e + 4) >> 8) << 8 | rd16(e + 6) >> 8;
        }
        return v ? 0x000000 : 0xffffff;
    }
    return bit_get(b, x, y) ? 0x000000 : 0xffffff;
}

void CopyBits(Ptr srcBits, Ptr dstBits, const Rect *sr, const Rect *dr, int16_t mode, RgnHandle mask)
{
    struct bits s, d;
    if (!resolve_src_bits(srcBits, &s) || !resolve_bits(dstBits, &d))
        return;
    int sw = sr->right - sr->left, sh = sr->bottom - sr->top;
    int dw = dr->right - dr->left, dh = dr->bottom - dr->top;
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0)
        return;
    /* destination clip: dstRect ∩ bounds (∩ port clip if drawing into the
     * current port) ∩ maskRgn; source pixels outside its bounds are skipped */
    struct nrgn clip, t, area;
    nr_init(&clip); nr_init(&t); nr_init(&area);
    uint32_t *snap = NULL;
    Rect r;
    SectRect(dr, &d.bounds, &r);
    nr_rect(&area, r.left, r.top, r.right, r.bottom);
    struct bits pb;
    if (port_bits(&pb) && pb.gbase == d.gbase && pic_recording()) {
        uint32_t *px = qd_alloc(sizeof(uint32_t) * (size_t)sw * (size_t)sh);
        if (px) {                               /* into a picture: the source pixels */
            for (int y = 0; y < sh; y++)
                for (int x = 0; x < sw; x++) {
                    int sx = sr->left + x, sy = sr->top + y;
                    bool in = sx >= s.bounds.left && sx < s.bounds.right && sy >= s.bounds.top && sy < s.bounds.bottom;
                    px[y * sw + x] = in ? src_rgb(&s, sx, sy) : 0xffffff;
                }
            pic_rec_pixels(px, sw, sh, dr, mode);
            qd_free(px);
        }
        goto out;
    }
    if (port_bits(&pb) && pb.gbase == d.gbase) {
        if (!port_clip(&d, &clip))
            goto out;                       /* nothing of the port is visible */
        nr_op(&area, &clip, NR_SECT, &t);
        nr_copy(&area, &t);
    }
    if (mask) {
        nr_from_handle(&clip, mask);
        nr_op(&area, &clip, NR_SECT, &t);
        nr_copy(&area, &t);
    }
    /* overlapping copy within one bitmap (scrolling): read from a snapshot */
    if (s.gbase == d.gbase) {
        snap = qd_alloc(sizeof(uint32_t) * (size_t)sw * (size_t)sh);
        if (!snap)
            goto out;
        for (int y = 0; y < sh; y++)
            for (int x = 0; x < sw; x++) {
                int sx = sr->left + x, sy = sr->top + y;
                bool in = sx >= s.bounds.left && sx < s.bounds.right && sy >= s.bounds.top && sy < s.bounds.bottom;
                snap[y * sw + x] = in ? src_rgb(&s, sx, sy) : 0x80000000u;
            }
    }
    bool inv = mode >= notSrcCopy && mode <= notSrcBic;
    int op = mode == transparent ? 4 : (mode & 3);
    uint32_t fg = the_port ? fg_rgb() : 0, bk = the_port ? bk_rgb() : 0xffffff;
    if (s.depth == 1 && d.depth == 32 && port_bits(&pb) && pb.gbase == d.gbase && qd_is_night())
        fg = qd_night_ink(fg), bk = qd_night_fill(bk);
    if (!snap && !inv && op == 0 && s.depth == 32 && d.depth == 32 && sr->left >= s.bounds.left &&
        sr->top >= s.bounds.top && sr->right <= s.bounds.right && sr->bottom <= s.bounds.bottom) {
        /* the common case, 32 bits to 32 bits copied (and perhaps scaled):
         * a row at a time, the same pixels as the general loop below
         * (xs = (x - left) * sw / dw, stepped without dividing) */
        for (int i = 0; i < area.nb; i++) {
            const struct nband *bd = &area.b[i];
            for (int y = bd->top; y < bd->bot; y++) {
                int ys = (int)((int64_t)(y - dr->top) * sh / dh);
                const uint32_t *srow = px32(&s, sr->left, sr->top + ys);
                for (int k = 0; k < bd->n; k++) {
                    const struct nspan *sp = &area.s[bd->first + k];
                    uint32_t *o = px32(&d, sp->l, y);
                    int n = sp->r - sp->l;
                    if (sw == dw) {
                        const uint32_t *in = srow + (sp->l - dr->left);
                        for (int x = 0; x < n; x++)
                            o[x] = in[x] & 0xffffff00u;     /* xRGB with x = 0, as word_of_rgb makes it */
                        continue;
                    }
                    int64_t acc = (int64_t)(sp->l - dr->left) * sw;
                    int xs = (int)(acc / dw), rem = (int)(acc % dw);
                    for (int x = 0; x < n; x++) {
                        o[x] = srow[xs] & 0xffffff00u;
                        rem += sw;
                        while (rem >= dw) {
                            rem -= dw;
                            xs++;
                        }
                    }
                }
            }
        }
        goto done;
    }
    for (int i = 0; i < area.nb; i++) {
        const struct nband *bd = &area.b[i];
        for (int y = bd->top; y < bd->bot; y++) {
            int ys = (int)((int64_t)(y - dr->top) * sh / dh);
            for (int k = 0; k < bd->n; k++) {
                const struct nspan *sp = &area.s[bd->first + k];
                for (int x = sp->l; x < sp->r; x++) {
                    int xs = (int)((int64_t)(x - dr->left) * sw / dw);
                    uint32_t c;
                    if (snap) {
                        c = snap[ys * sw + xs];
                        if (c & 0x80000000u) continue;
                    } else {
                        int sx = sr->left + xs, sy = sr->top + ys;
                        if (sx < s.bounds.left || sx >= s.bounds.right || sy < s.bounds.top || sy >= s.bounds.bottom)
                            continue;
                        c = src_rgb(&s, sx, sy);
                    }
                    if (inv)
                        c ^= 0xffffff;
                    bool ink = c != 0xffffff;           /* "black" source pixel */
                    /* 1-bit sources are colourised with the port's colours */
                    uint32_t ic = s.depth == 1 ? fg : c;
                    uint32_t out;
                    uint32_t cur = d.depth == 32 ? rgb_of_word(*px32(&d, x, y)) : (bit_get(&d, x, y) ? 0 : 0xffffff);
                    switch (op) {
                    case 0: out = s.depth == 1 ? (ink ? fg : bk) : c; break;   /* srcCopy */
                    case 1: out = ink ? ic : cur; break;                     /* srcOr */
                    case 2: out = ink ? cur ^ 0xffffff : cur; break;          /* srcXor */
                    case 3: out = ink ? bk : cur; break;                      /* srcBic */
                    default: out = c != bk ? (s.depth == 1 ? fg : c) : cur; break;  /* transparent */
                    }
                    if (d.depth == 32) {
                        *px32(&d, x, y) = word_of_rgb(out);
                    } else {
                        /* luminance below one half is black */
                        uint32_t lum = ((out >> 16 & 0xff) * 30 + (out >> 8 & 0xff) * 59 + (out & 0xff) * 11) / 100;
                        bit_set(&d, x, y, lum < 128);
                    }
                }
            }
        }
    }
done:
    dirty(&d, &area.bbox);
out:
    qd_free(snap);
    nr_free(&clip); nr_free(&t); nr_free(&area);
}

/* Native: copy w x h host pixels (0xRRGGBB, row stride in pixels) into
 * the current port with their top-left corner at (left, top), in local
 * coordinates and clipped like any drawing. With `keyed`, the top byte
 * is the transparency: 0 opaque, 0xff clear, in between blended over
 * what is there (half or more is clear in 1-bit). For the kernel's own images (the
 * shell's pictures and icons), which live outside guest memory. */
void qd_blit_native(const uint32_t *px, int w, int h, int stride, int16_t left, int16_t top, bool keyed)
{
    struct bits d;
    if (w <= 0 || h <= 0 || !port_bits(&d))
        return;
    if (pic_recording()) {
        uint32_t *rows = qd_alloc(sizeof(uint32_t) * (size_t)w * (size_t)h);
        if (rows) {                             /* left-alone pixels become white */
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    uint32_t c = px[(size_t)y * (size_t)stride + (size_t)x];
                    rows[y * w + x] = keyed && (c >> 24) >= 0x80 ? 0xffffff : c & 0xffffff;
                }
            Rect dr = { top, left, (int16_t)(top + h), (int16_t)(left + w) };
            pic_rec_pixels(rows, w, h, &dr, keyed ? srcOr : srcCopy);
            qd_free(rows);
        }
        return;
    }
    struct nrgn clip, t, area;
    nr_init(&clip); nr_init(&t); nr_init(&area);
    Rect dr = { top, left, (int16_t)(top + h), (int16_t)(left + w) }, r;
    SectRect(&dr, &d.bounds, &r);
    nr_rect(&area, r.left, r.top, r.right, r.bottom);
    if (!port_clip(&d, &clip))
        nr_clear(&area);
    nr_op(&area, &clip, NR_SECT, &t);
    nr_copy(&area, &t);
    for (int i = 0; i < area.nb; i++) {
        const struct nband *bd = &area.b[i];
        for (int y = bd->top; y < bd->bot; y++) {
            const uint32_t *row = px + (size_t)(y - top) * (size_t)stride - left;
            for (int k = 0; k < bd->n; k++) {
                const struct nspan *sp = &area.s[bd->first + k];
                for (int x = sp->l; x < sp->r; x++) {
                    uint32_t c = row[x], t = keyed ? c >> 24 : 0;
                    if (t == 0xff || (t >= 0x80 && d.depth != 32))
                        continue;
                    if (d.depth == 32) {
                        if (t) {                /* blend over what is there */
                            uint32_t u = rgb_of_word(*px32(&d, x, y)), o = 0;
                            for (int s = 0; s < 24; s += 8)
                                o |= ((((c >> s) & 0xff) * (255 - t) + ((u >> s) & 0xff) * t + 127) / 255) << s;
                            c = o;
                        }
                        *px32(&d, x, y) = word_of_rgb(c);
                    } else {
                        uint32_t lum = ((c >> 16 & 0xff) * 30 + (c >> 8 & 0xff) * 59 + (c & 0xff) * 11) / 100;
                        bit_set(&d, x, y, lum < 128);
                    }
                }
            }
        }
    }
    dirty(&d, &area.bbox);
    nr_free(&clip); nr_free(&t); nr_free(&area);
}

void ScrollRect(const Rect *r, int16_t dh, int16_t dv, RgnHandle update)
{
    Rect dst = *r, vis;
    OffsetRect(&dst, dh, dv);
    struct nrgn a, b, u;
    nr_init(&a); nr_init(&b); nr_init(&u);
    if (SectRect(&dst, r, &vis)) {
        Rect src = vis;
        OffsetRect(&src, (int16_t)-dh, (int16_t)-dv);
        CopyBits(the_port + gpPortBits, the_port + gpPortBits, &src, &vis, srcCopy, 0);
        nr_rect(&b, vis.left, vis.top, vis.right, vis.bottom);
    }
    nr_rect(&a, r->left, r->top, r->right, r->bottom);
    nr_op(&a, &b, NR_DIFF, &u);
    Pattern bk;
    get_pat(gpBkPat, &bk);
    paint(&u, &bk, patCopy);
    if (update)
        nr_to_handle(&u, update);
    nr_free(&a); nr_free(&b); nr_free(&u);
}

/* ---- ports ---- */
#define PM_SIZE 50

/* ---- colour tables ----
 * A CTab is ctSeed (4), ctFlags (2), ctSize (2: entries - 1), then
 * ColorSpecs of value (2) and an RGBColor (6) (Imaging With QuickDraw 4-90).
 * Direct pixmaps get a shared, empty one in the system heap, since programs
 * may look at pmTable whatever the depth. */
static Handle direct_ctab, mono_ctab;
static uint32_t ctab_seed = 1024;

uint32_t qd_new_ctseed(void) { return ++ctab_seed; }

static Handle make_ctab(int n, uint32_t seed)
{
    Handle h = NewHandleClear(8 + 8 * (Size)n);
    if (!h)
        return 0;
    wr32(deref(h), seed);
    wr16(deref(h) + 6, (uint16_t)(n - 1));
    return h;
}

static void ctab_set(Handle ct, int i, uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t e = deref(ct) + 8 + 8 * (uint32_t)i;
    wr16(e, (uint16_t)i);
    wr16(e + 2, (uint16_t)(r * 0x101));
    wr16(e + 4, (uint16_t)(g * 0x101));
    wr16(e + 6, (uint16_t)(b * 0x101));
}

static Handle shared_ctab(Handle *slot, int depth)
{
    if (*slot && deref(*slot))
        return *slot;
    THz z = GetZone();
    SetZone(SystemZone());
    *slot = depth == 1 ? make_ctab(2, 1) : make_ctab(0, (uint32_t)depth);
    if (*slot && depth == 1) {
        ctab_set(*slot, 0, 255, 255, 255);
        ctab_set(*slot, 1, 0, 0, 0);
    }
    SetZone(z);
    return *slot;
}

Handle qd_direct_ctab(void) { return shared_ctab(&direct_ctab, 32); }
bool qd_shared_ctab(Handle h) { return h && (h == direct_ctab || h == mono_ctab); }

/* The standard colour tables, made the way Inside Macintosh describes them
 * (Imaging With QuickDraw 4-27): 'clut' 1, 2, 4 and 8 for colour screens of
 * those depths, 33-36 and 40 the gray ones. 8 bits: the 6x6x6 cube from
 * white down (without black), ramps of ten reds, greens, blues and grays,
 * then black. Values are Ninefold's own reckoning; programs that need the
 * exact Apple tables bring their own 'clut'. */
Handle qd_std_ctab(int16_t id)
{
    static const uint8_t four[16][3] = {
        { 255, 255, 255 }, { 252, 243, 5 }, { 255, 100, 2 }, { 221, 8, 6 },
        { 242, 8, 132 }, { 70, 0, 165 }, { 0, 0, 212 }, { 2, 171, 234 },
        { 31, 183, 20 }, { 0, 100, 17 }, { 86, 44, 5 }, { 144, 113, 58 },
        { 192, 192, 192 }, { 128, 128, 128 }, { 64, 64, 64 }, { 0, 0, 0 },
    };
    int depth = id > 32 ? id - 32 : id;
    bool grays = id > 32;
    if (!(depth == 1 || depth == 2 || depth == 4 || depth == 8) || (id > 32 && id != 33 && id != 34 && id != 36 && id != 40) || (id < 32 && id > 8))
        return 0;
    int n = 1 << depth;
    Handle ct = make_ctab(n, (uint32_t)id);
    if (!ct)
        return 0;
    for (int i = 0; i < n; i++) {
        uint8_t r, g, b;
        if (grays || depth <= 2) {
            r = g = b = (uint8_t)(255 - i * 255 / (n - 1));
        } else if (depth == 4) {
            r = four[i][0], g = four[i][1], b = four[i][2];
        } else if (i < 215) {
            static const uint8_t lv[6] = { 255, 204, 153, 102, 51, 0 };
            r = lv[i / 36], g = lv[i / 6 % 6], b = lv[i % 6];
        } else if (i < 255) {
            static const uint8_t ramp[10] = { 238, 221, 187, 170, 136, 119, 85, 68, 34, 17 };
            int k = (i - 215) / 10, v = ramp[(i - 215) % 10];
            r = (uint8_t)(k == 0 || k == 3 ? v : 0);
            g = (uint8_t)(k == 1 || k == 3 ? v : 0);
            b = (uint8_t)(k == 2 || k == 3 ? v : 0);
        } else {
            r = g = b = 0;
        }
        ctab_set(ct, i, r, g, b);
    }
    return ct;
}

static PixMapHandle new_pixmap(Ptr base, int16_t w, int16_t h, int16_t rowbytes)
{
    Handle ct = qd_direct_ctab();
    Handle pm = NewHandleClear(PM_SIZE);
    if (!pm)
        return 0;
    uint32_t p = deref(pm);
    wr32(p, base);
    wr16(p + 4, (uint16_t)(rowbytes | 0x8000));
    Rect b = { 0, 0, h, w };
    wr_rect(p + 6, &b);
    wr32(p + 22, 72u << 16);                    /* hRes, vRes: 72 dpi */
    wr32(p + 26, 72u << 16);
    wr16(p + 30, 16);                           /* pixelType: RGBDirect */
    wr16(p + 32, 32);                           /* pixelSize */
    wr16(p + 34, 3);                            /* cmpCount */
    wr16(p + 36, 8);                            /* cmpSize */
    wr32(p + 42, ct);                           /* pmTable */
    return pm;
}

void qd_init_screen(Ptr base, int16_t w, int16_t h, int16_t rowbytes)
{
    THz z = GetZone();
    SetZone(SystemZone());
    screen_pm = new_pixmap(base, w, h, rowbytes);
    SetZone(z);
}

/* QDGlobals as seen from qd.thePort (Imaging With QuickDraw 2-36):
 * thePort, white -8, black -16, gray -24, ltGray -32, dkGray -40,
 * arrow -108 (Cursor, 68 bytes), screenBits -122 (BitMap), randSeed -126. */
static const uint16_t arrow_data[16] = {
    0x0000, 0x4000, 0x6000, 0x7000, 0x7800, 0x7c00, 0x7e00, 0x7f00,
    0x7f80, 0x7c00, 0x6c00, 0x4600, 0x0600, 0x0300, 0x0300, 0x0000,
};
static const uint16_t arrow_mask[16] = {
    0xc000, 0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00, 0xff00, 0xff80,
    0xffc0, 0xffe0, 0xfe00, 0xef00, 0xcf00, 0x0780, 0x0780, 0x0380,
};

void qd_arrow(Cursor *c)
{
    memcpy(c->data, arrow_data, sizeof c->data);
    memcpy(c->mask, arrow_mask, sizeof c->mask);
    c->hotSpot = (Point){ 1, 1 };
}

void InitGraf(Ptr tp)
{
    port_var = tp;
    wr32(tp, 0);
    memcpy(G(tp - 8), qdWhite.pat, 8);
    memcpy(G(tp - 16), qdBlack.pat, 8);
    memcpy(G(tp - 24), qdGray.pat, 8);
    memcpy(G(tp - 32), qdLtGray.pat, 8);
    memcpy(G(tp - 40), qdDkGray.pat, 8);
    for (int i = 0; i < 16; i++) {
        wr16(tp - 108 + 2 * (uint32_t)i, arrow_data[i]);
        wr16(tp - 76 + 2 * (uint32_t)i, arrow_mask[i]);
    }
    wr16(tp - 44, 1);                           /* hotSpot v */
    wr16(tp - 42, 1);                           /* hotSpot h */
    uint32_t sb = tp - 122;
    if (screen_pm && deref(screen_pm)) {
        uint32_t pm = deref(screen_pm);
        wr32(sb, rd32(pm));
        wr16(sb + 4, rd16(pm + 4) & 0x3fff);
        memcpy(G(sb + 6), G(pm + 6), 8);
    }
    wr32(tp - 126, 1);
    rand_seed = 1;
    the_port = 0;
}

void SetPort(GrafPtr p)
{
    the_port = p;
    if (port_var)
        wr32(port_var, p);
}

void GetPort(GrafPtr *p) { *p = the_port; }

static void init_common(GrafPtr p, const Rect *bounds)
{
    the_port = p;
    wr_rect(p + gpPortRect, bounds);
    RgnHandle vis = NewRgn(), clip = NewRgn();
    RectRgn(vis, bounds);
    SetRectRgn(clip, -32767, -32767, 32767, 32767);
    wr32(p + gpVisRgn, vis);
    wr32(p + gpClipRgn, clip);
    wr32(p + gpPnLoc, 0);
    wr16(p + gpPnSize, 1);
    wr16(p + gpPnSize + 2, 1);
    wr16(p + gpPnMode, patCopy);
    wr16(p + gpPnVis, 0);
    wr16(p + gpTxFont, 0);
    wr16(p + gpTxFace, 0);
    wr16(p + gpTxMode, srcOr);
    wr16(p + gpTxSize, 0);
    wr32(p + gpSpExtra, 0);
    wr32(p + gpFgColor, blackColor);
    wr32(p + gpBkColor, whiteColor);
    wr16(p + gpColrBit, 0);
    wr16(p + gpPatStretch, 0);
    wr32(p + gpPicSave, 0);
    wr32(p + gpRgnSave, 0);
    wr32(p + gpPolySave, 0);
    wr32(p + gpGrafProcs, 0);
    SetPort(p);
}

static Rect screen_rect(void)
{
    Rect r = { 0, 0, 342, 512 };
    if (screen_pm && deref(screen_pm))
        rd_rect(deref(screen_pm) + 6, &r);
    return r;
}

void InitPort(GrafPtr p)
{
    old_forget(p);
    memset(G(p), 0, kGrafPortSize);
    wr16(p + gpDevice, 0);
    Rect r = screen_rect();
    if (screen_pm && deref(screen_pm)) {        /* portBits = screenBits */
        uint32_t pm = deref(screen_pm);
        wr32(p + gpPortBits, rd32(pm));
        wr16(p + gpPortBits + 4, rd16(pm + 4) & 0x3fff);
        wr_rect(p + gpPortBits + 6, &r);
    }
    memcpy(G(p + gpBkPat), qdWhite.pat, 8);
    memcpy(G(p + gpFillPat), qdBlack.pat, 8);
    memcpy(G(p + gpPnPat), qdBlack.pat, 8);
    init_common(p, &r);
}

void OpenPort(GrafPtr p) { InitPort(p); }

void InitCPort(CGrafPtr p)
{
    old_forget(p);
    memset(G(p), 0, kGrafPortSize);
    Rect r = screen_rect();
    PixMapHandle pm = 0;
    if (screen_pm && deref(screen_pm)) {
        uint32_t s = deref(screen_pm);
        pm = new_pixmap(rd32(s), r.right, r.bottom, (int16_t)(rd16(s + 4) & 0x3fff));
    }
    wr32(p + cpPortPixMap, pm);
    wr16(p + cpPortVersion, 0xc000);
    wr32(p + cpGrafVars, NewHandleClear(26));
    wr16(p + cpPnLocHFrac, 0x8000);
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    wr_rgb(p + cpRGBFgColor, &black);
    wr_rgb(p + cpRGBBkColor, &white);
    wr32(p + cpBkPixPat, new_pixpat(&qdWhite));
    wr32(p + cpPnPixPat, new_pixpat(&qdBlack));
    wr32(p + cpFillPixPat, new_pixpat(&qdBlack));
    init_common(p, &r);
}

void OpenCPort(CGrafPtr p) { InitCPort(p); }

void ClosePort(GrafPtr p)
{
    old_forget(p);
    DisposeRgn(rd32(p + gpVisRgn));
    DisposeRgn(rd32(p + gpClipRgn));
    wr32(p + gpVisRgn, 0);
    wr32(p + gpClipRgn, 0);
    if (the_port == p)
        the_port = 0;
}

void CloseCPort(CGrafPtr p)
{
    if (qd_is_color_port(p)) {
        DisposeHandle(rd32(p + cpPortPixMap));
        DisposeHandle(rd32(p + cpGrafVars));
        DisposePixPat(rd32(p + cpBkPixPat));          /* with any pixels they were given */
        DisposePixPat(rd32(p + cpPnPixPat));
        DisposePixPat(rd32(p + cpFillPixPat));
    }
    ClosePort(p);
}

GrafPtr NewPortNative(bool col)
{
    GrafPtr p = NewPtrClear(kGrafPortSize);
    if (p) {
        if (col) OpenCPort(p);
        else OpenPort(p);
    }
    return p;
}

void SetPortBits(Ptr bm)
{
    if (color())
        return;                                 /* SetPortPix for colour ports */
    memcpy(G(the_port + gpPortBits), G(bm), 14);
}

/* A colour port takes the PixMap itself; an old one its BitMap part. */
void SetPortPix(PixMapHandle pm)
{
    if (!the_port || !pm || !deref(pm))
        return;
    if (color())
        pw32(cpPortPixMap, pm);
    else {
        memcpy(G(the_port + gpPortBits), G(deref(pm)), 14);
        wr16(the_port + gpPortBits + 4, rd16(deref(pm) + 4) & 0x3fff);
    }
}

void PortSize(int16_t w, int16_t h)
{
    Rect r;
    rd_rect(the_port + gpPortRect, &r);
    r.right = (int16_t)(r.left + w);
    r.bottom = (int16_t)(r.top + h);
    wr_rect(the_port + gpPortRect, &r);
}

static uint32_t bounds_field(void)
{
    if (color()) {
        Handle pm = pf32(cpPortPixMap);
        return pm && deref(pm) ? deref(pm) + 6 : 0;
    }
    return the_port + gpPortBits + 6;
}

/* Place the port's top-left at global (left, top): bounds move the other way. */
void MovePortTo(int16_t left, int16_t top)
{
    uint32_t bf = bounds_field();
    if (!bf)
        return;
    Rect b, pr;
    rd_rect(bf, &b);
    rd_rect(the_port + gpPortRect, &pr);
    int w = b.right - b.left, h = b.bottom - b.top;
    b.left = (int16_t)(pr.left - left);
    b.top = (int16_t)(pr.top - top);
    b.right = (int16_t)(b.left + w);
    b.bottom = (int16_t)(b.top + h);
    wr_rect(bf, &b);
}

void SetOrigin(int16_t h, int16_t v)
{
    Rect pr;
    rd_rect(the_port + gpPortRect, &pr);
    int dh = h - pr.left, dv = v - pr.top;
    OffsetRect(&pr, (int16_t)dh, (int16_t)dv);
    wr_rect(the_port + gpPortRect, &pr);
    uint32_t bf = bounds_field();
    if (bf) {
        Rect b;
        rd_rect(bf, &b);
        OffsetRect(&b, (int16_t)dh, (int16_t)dv);
        wr_rect(bf, &b);
    }
    OffsetRgn(pf32(gpVisRgn), (int16_t)dh, (int16_t)dv);
}

void SetClip(RgnHandle r) { CopyRgn(r, pf32(gpClipRgn)); }
void GetClip(RgnHandle r) { CopyRgn(pf32(gpClipRgn), r); }
void ClipRect(const Rect *r) { RectRgn(pf32(gpClipRgn), r); }
void GetPortRect(Rect *r) { rd_rect(the_port + gpPortRect, r); }

void GlobalToLocal(Point *p)
{
    uint32_t bf = bounds_field();
    if (bf) { p->h = (int16_t)(p->h + (int16_t)rd16(bf + 2)); p->v = (int16_t)(p->v + (int16_t)rd16(bf)); }
}

void LocalToGlobal(Point *p)
{
    uint32_t bf = bounds_field();
    if (bf) { p->h = (int16_t)(p->h - (int16_t)rd16(bf + 2)); p->v = (int16_t)(p->v - (int16_t)rd16(bf)); }
}

void BackPat(const Pattern *p) { set_pat(gpBkPat, p); }

static void rgb_to_color(uint32_t rgb, RGBColor *c)
{
    c->red = (uint16_t)((rgb >> 16 & 0xff) * 0x101);
    c->green = (uint16_t)((rgb >> 8 & 0xff) * 0x101);
    c->blue = (uint16_t)((rgb & 0xff) * 0x101);
}

static void old_color(int which, int32_t c)
{
    pw32(which ? gpBkColor : gpFgColor, (uint32_t)c);
    if (color()) {
        RGBColor rc;
        rgb_to_color(old_color_rgb(c), &rc);
        wr_rgb(the_port + (which ? cpRGBBkColor : cpRGBFgColor), &rc);
    } else {
        int i = old_slot(the_port, false);
        if (i >= 0)
            old_rgb[i].has[which] = false;
    }
}

static void rgb_color(int which, const RGBColor *c)
{
    if (!the_port)
        return;
    if (color()) {
        wr_rgb(the_port + (which ? cpRGBBkColor : cpRGBFgColor), c);
        return;
    }
    uint32_t rgb = rgb_from(c);
    pw32(which ? gpBkColor : gpFgColor, (uint32_t)nearest_old_color(rgb));
    int i = old_slot(the_port, true);
    if (i >= 0) {
        old_rgb[i].has[which] = true;
        old_rgb[i].rgb[which] = rgb;
    }
}

void ForeColor(int32_t c) { old_color(0, c); }
void BackColor(int32_t c) { old_color(1, c); }
void RGBForeColor(const RGBColor *c) { rgb_color(0, c); }
void RGBBackColor(const RGBColor *c) { rgb_color(1, c); }

void qd_port_back_color(GrafPtr p, RGBColor *c)
{
    GrafPtr save = the_port;
    the_port = p;
    rgb_to_color(bk_rgb(), c);
    the_port = save;
}

bool qd_port_bounds(GrafPtr p, Rect *r)
{
    GrafPtr save = the_port;
    the_port = p;
    uint32_t bf = bounds_field();
    the_port = save;
    if (bf)
        rd_rect(bf, r);
    return bf != 0;
}
void GetForeColor(RGBColor *c) { rgb_to_color(fg_rgb(), c); }
void GetBackColor(RGBColor *c) { rgb_to_color(bk_rgb(), c); }

/* ---- 32-bit pixmaps and offscreen worlds ---- */
PixMapHandle NewPixMap32(int16_t w, int16_t h)
{
    int16_t rb = (int16_t)(w * 4);
    Ptr px = NewPtrClear((Size)rb * h);
    if (!px)
        return 0;
    PixMapHandle pm = new_pixmap(px, w, h, rb);
    if (!pm)
        DisposePtr(px);
    return pm;
}

void DisposePixMap32(PixMapHandle pm)
{
    if (pm && deref(pm))
        DisposePtr(rd32(deref(pm)));
    DisposeHandle(pm);
}

/* A 1-bit PixMap: pixelType 0 (indexed), one 1-bit component, the
 * black-and-white colour table. */
PixMapHandle NewPixMap1(int16_t w, int16_t h)
{
    int16_t rb = (int16_t)((w + 15) / 16 * 2);
    Ptr px = NewPtrClear((Size)rb * h);
    if (!px)
        return 0;
    PixMapHandle pm = new_pixmap(px, w, h, rb);
    if (!pm) {
        DisposePtr(px);
        return 0;
    }
    uint32_t p = deref(pm);
    wr16(p + 30, 0);
    wr16(p + 32, 1);
    wr16(p + 34, 1);
    wr16(p + 36, 1);
    wr32(p + 42, shared_ctab(&mono_ctab, 1));
    return pm;
}

GWorldPtr qd_new_gworld_depth(const Rect *bounds, int depth)
{
    int16_t w = (int16_t)(bounds->right - bounds->left), h = (int16_t)(bounds->bottom - bounds->top);
    if (w <= 0 || h <= 0 || (depth != 1 && depth != 32))
        return 0;
    GrafPtr save = the_port;
    GrafPtr p = NewPortNative(true);
    if (!p)
        return 0;
    PixMapHandle pm = depth == 1 ? NewPixMap1(w, h) : NewPixMap32(w, h);
    if (!pm) {
        CloseCPort(p);
        DisposePtr(p);
        the_port = save;
        return 0;
    }
    DisposeHandle(rd32(p + cpPortPixMap));
    wr32(p + cpPortPixMap, pm);
    wr_rect(deref(pm) + 6, bounds);
    wr_rect(p + gpPortRect, bounds);
    RectRgn(rd32(p + gpVisRgn), bounds);
    SetPort(save);
    return p;
}

GWorldPtr qd_new_gworld(const Rect *bounds)
{
    int16_t w = (int16_t)(bounds->right - bounds->left), h = (int16_t)(bounds->bottom - bounds->top);
    if (w <= 0 || h <= 0)
        return 0;
    GrafPtr save = the_port;
    GrafPtr p = NewPortNative(true);
    if (!p)
        return 0;
    PixMapHandle pm = NewPixMap32(w, h);
    if (!pm) {
        CloseCPort(p);
        DisposePtr(p);
        the_port = save;
        return 0;
    }
    DisposeHandle(rd32(p + cpPortPixMap));
    wr32(p + cpPortPixMap, pm);
    wr_rect(deref(pm) + 6, bounds);             /* local coordinates = bounds */
    wr_rect(p + gpPortRect, bounds);
    RectRgn(rd32(p + gpVisRgn), bounds);
    SetPort(save);
    return p;
}

void qd_dispose_gworld(GWorldPtr gw)
{
    if (!gw)
        return;
    DisposePixMap32(rd32(gw + cpPortPixMap));
    wr32(gw + cpPortPixMap, 0);
    CloseCPort(gw);
    DisposePtr(gw);
}

GWorldPtr NFNewGWorld(int16_t width, int16_t height)
{
    Rect r = { 0, 0, height, width };
    return qd_new_gworld(&r);
}
void NFDisposeGWorld(GWorldPtr gw) { qd_dispose_gworld(gw); }

PixMapHandle GetGWorldPixMap(GWorldPtr gw) { return rd32(gw + cpPortPixMap); }

/* ---- rectangles and points ---- */
void SetRect(Rect *r, int16_t l, int16_t t, int16_t rt, int16_t b) { *r = (Rect){ t, l, b, rt }; }
void OffsetRect(Rect *r, int16_t dh, int16_t dv)
{
    r->left = (int16_t)(r->left + dh); r->right = (int16_t)(r->right + dh);
    r->top = (int16_t)(r->top + dv); r->bottom = (int16_t)(r->bottom + dv);
}
void InsetRect(Rect *r, int16_t dh, int16_t dv)
{
    r->left = (int16_t)(r->left + dh); r->right = (int16_t)(r->right - dh);
    r->top = (int16_t)(r->top + dv); r->bottom = (int16_t)(r->bottom - dv);
    if (r->left >= r->right || r->top >= r->bottom)
        *r = (Rect){ 0, 0, 0, 0 };
}
bool EmptyRect(const Rect *r) { return r->left >= r->right || r->top >= r->bottom; }
bool SectRect(const Rect *a, const Rect *b, Rect *d)
{
    Rect r = { MAX(a->top, b->top), MAX(a->left, b->left), MIN(a->bottom, b->bottom), MIN(a->right, b->right) };
    if (EmptyRect(&r)) {
        *d = (Rect){ 0, 0, 0, 0 };
        return false;
    }
    *d = r;
    return true;
}
void UnionRect(const Rect *a, const Rect *b, Rect *d)
{
    if (EmptyRect(a)) { *d = *b; return; }
    if (EmptyRect(b)) { *d = *a; return; }
    *d = (Rect){ MIN(a->top, b->top), MIN(a->left, b->left), MAX(a->bottom, b->bottom), MAX(a->right, b->right) };
}
bool PtInRect(Point p, const Rect *r) { return p.h >= r->left && p.h < r->right && p.v >= r->top && p.v < r->bottom; }
bool EqualRect(const Rect *a, const Rect *b)
{
    return a->top == b->top && a->left == b->left && a->bottom == b->bottom && a->right == b->right;
}
void Pt2Rect(Point a, Point b, Rect *d)
{
    *d = (Rect){ MIN(a.v, b.v), MIN(a.h, b.h), MAX(a.v, b.v), MAX(a.h, b.h) };
}
void SetPt(Point *p, int16_t h, int16_t v) { p->h = h; p->v = v; }
void AddPt(Point s, Point *d) { d->h = (int16_t)(d->h + s.h); d->v = (int16_t)(d->v + s.v); }
void SubPt(Point s, Point *d) { d->h = (int16_t)(d->h - s.h); d->v = (int16_t)(d->v - s.v); }

/* Park and Miller's minimal standard generator, kept in qd.randSeed. */
int16_t Random(void)
{
    uint32_t seed = port_var ? rd32(port_var - 126) : rand_seed;
    if (!seed)
        seed = 1;
    seed = (uint32_t)(((uint64_t)seed * 16807u) % 0x7fffffffu);
    if (port_var)
        wr32(port_var - 126, seed);
    else
        rand_seed = seed;
    int16_t r = (int16_t)(seed & 0xffff);
    return r == -32768 ? 0 : r;
}

/* ---- 8e: pixels, pen state, masks, mapping (Imaging With QuickDraw) ---- */

/* Is the pixel at (h, v), in local coordinates of the current port, not
 * white? On a black-and-white port, that is: is it black. */
bool GetPixel(int16_t h, int16_t v)
{
    struct bits b;
    if (!port_bits(&b) || h < b.bounds.left || h >= b.bounds.right || v < b.bounds.top || v >= b.bounds.bottom)
        return false;
    if (b.depth == 32)
        return rgb_of_word(*px32(&b, h, v)) != 0xffffff;
    return bit_get(&b, h, v);
}

void GetPenState(PenState *s)
{
    GetPen(&s->pnLoc);
    s->pnSize.v = pf16(gpPnSize);
    s->pnSize.h = pf16(gpPnSize + 2);
    s->pnMode = pf16(gpPnMode);
    get_pat(gpPnPat, &s->pnPat);
}

void SetPenState(const PenState *s)
{
    MoveTo(s->pnLoc.h, s->pnLoc.v);
    PenSize(s->pnSize.h, s->pnSize.v);
    PenMode(s->pnMode);
    PenPat(&s->pnPat);
}

void SpaceExtra(int32_t extra) { if (the_port) pw32(gpSpExtra, (uint32_t)extra); }

/* Copy the source where the mask is black, as srcCopy: the mask is mapped
 * onto the destination rectangle like the source. */
void CopyMask(Ptr srcBits, Ptr maskBits, Ptr dstBits, const Rect *sr, const Rect *mr, const Rect *dr)
{
    struct bits m;
    if (!resolve_bits(maskBits, &m))
        return;
    int mw = mr->right - mr->left, mh = mr->bottom - mr->top;
    int dw = dr->right - dr->left, dh = dr->bottom - dr->top;
    if (mw <= 0 || mh <= 0 || dw <= 0 || dh <= 0)
        return;
    struct nrgn r;
    nr_init(&r);
    for (int y = dr->top; y < dr->bottom; y++) {
        nr_add_band(&r, y, y + 1);
        int my = mr->top + (int)((int64_t)(y - dr->top) * mh / dh);
        for (int x = dr->left; x < dr->right; x++) {
            int mx = mr->left + (int)((int64_t)(x - dr->left) * mw / dw);
            if (mx < m.bounds.left || mx >= m.bounds.right || my < m.bounds.top || my >= m.bounds.bottom)
                continue;
            bool black = m.depth == 32 ? rgb_of_word(*px32(&m, mx, my)) != 0xffffff : bit_get(&m, mx, my);
            if (black)
                nr_add_span(&r, x, x + 1);
        }
    }
    nr_finish(&r);
    RgnHandle h = NewRgn();
    if (h && !r.oom) {
        nr_to_handle(&r, h);
        CopyBits(srcBits, dstBits, sr, dr, srcCopy, h);
    }
    if (h)
        DisposeRgn(h);
    nr_free(&r);
}

static int16_t map1(int v, int s0, int s1, int d0, int d1)
{
    if (s1 == s0)
        return (int16_t)v;
    return (int16_t)(d0 + (int)((int64_t)(v - s0) * (d1 - d0) / (s1 - s0)));
}

/* A width and height scaled from one rectangle's size to the other's;
 * at least 1, as pen sizes need. */
void ScalePt(Point *p, const Rect *s, const Rect *d)
{
    int sw = s->right - s->left, sh = s->bottom - s->top;
    if (sw > 0) p->h = (int16_t)((int64_t)p->h * (d->right - d->left) / sw);
    if (sh > 0) p->v = (int16_t)((int64_t)p->v * (d->bottom - d->top) / sh);
    if (p->h < 1) p->h = 1;
    if (p->v < 1) p->v = 1;
}

void MapPt(Point *p, const Rect *s, const Rect *d)
{
    p->h = map1(p->h, s->left, s->right, d->left, d->right);
    p->v = map1(p->v, s->top, s->bottom, d->top, d->bottom);
}

void MapRect(Rect *r, const Rect *s, const Rect *d)
{
    Point a = { r->top, r->left }, b = { r->bottom, r->right };
    MapPt(&a, s, d);
    MapPt(&b, s, d);
    *r = (Rect){ a.v, a.h, b.v, b.h };
}

/* Every band edge and span edge is mapped; the mapping keeps order, so the
 * result is the region scaled (edges that meet merge). */
void MapRgn(RgnHandle rgn, const Rect *s, const Rect *d)
{
    if (!rgn || s->right <= s->left || s->bottom <= s->top || d->right <= d->left || d->bottom <= d->top)
        return;
    struct nrgn a, b;
    nr_init(&a); nr_init(&b);
    nr_from_handle(&a, rgn);
    for (int i = 0; i < a.nb; i++) {
        const struct nband *bd = &a.b[i];
        nr_add_band(&b, map1(bd->top, s->top, s->bottom, d->top, d->bottom),
                    map1(bd->bot, s->top, s->bottom, d->top, d->bottom));
        for (int k = 0; k < bd->n; k++) {
            const struct nspan *sp = &a.s[bd->first + k];
            nr_add_span(&b, map1(sp->l, s->left, s->right, d->left, d->right),
                        map1(sp->r, s->left, s->right, d->left, d->right));
        }
    }
    nr_finish(&b);
    if (!b.oom)
        nr_to_handle(&b, rgn);
    nr_free(&a); nr_free(&b);
}

void MapPoly(PolyHandle poly, const Rect *s, const Rect *d)
{
    uint32_t q = poly ? deref(poly) : 0;
    if (!q)
        return;
    int n = (rd16(q) - 10) / 4;
    for (int i = 0; i < n; i++) {
        uint32_t at = q + 10 + 4 * (uint32_t)i;
        Point p = { (int16_t)rd16(at), (int16_t)rd16(at + 2) };
        MapPt(&p, s, d);
        wr16(at, (uint16_t)p.v);
        wr16(at + 2, (uint16_t)p.h);
    }
    Rect bb;
    rd_rect(q + 2, &bb);
    MapRect(&bb, s, d);
    wr_rect(q + 2, &bb);
}

/* Which plane to draw in, for printers with colour planes: kept, no effect. */
void ColorBit(int16_t which) { if (the_port) pw32(gpColrBit, (uint32_t)which); }

bool qd_on_screen(void)
{
    struct bits b;
    return the_port && port_bits(&b) && is_screen(&b);
}
