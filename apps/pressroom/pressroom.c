/*
 * Press Room - prints on a printer on the network (1.9; original code;
 * docs/PRINTING.md). What a program prints waits in the folder Print Queue
 * as a PDF file; this shows it, asks how, turns each page into pixels with
 * Galley's reader, and sends them. ipp.h finds the printers and speaks to
 * them.
 */
#include "apps/common/app.h"
#include "apps/common/letters.h"
#include "media/inflate.c"
#include "apps/galley/page.h"
#include "apps/pressroom/ipp.h"

enum { M_FILE = 129, M_EDIT, M_PRINTER };
enum { F_OPEN = 1, F_TEST, F_CLOSE = 4, F_QUIT = 6 };
enum { P_USE = 1, P_PDF, P_AGAIN = 4, P_ADDRESS };
enum { W = 680, H = 470, LIST = 250, FOOT = 46, TOP = 74 };
enum { B_USE = 1, B_TEST, B_ADD, B_PRINT, B_CANCEL, B_PDF, B_BEFORE, B_NEXT, B_LESS, B_MORE, B_ALL, B_SOME, B_COLOUR, B_GREY, B_TWO, B_BEST, B_FIT, B_STOP, B_AGAIN, B_BACK };
#define QUEUE "Print Queue"
static enum { PRINTERS, JOB, WORK } mode;

/* what is kept in Preferences */
static struct { char magic[4]; bool chosen; struct printer p; bool colour, two, best; char paper[48]; } prefs = { "PrR1", false, { "", "", "", "", "", "", 0, 0, false }, true, false, false, "" };
static int cur = -1;                    /* the printer in the list that is looked at */
static struct ipp_about about;          /* what it can do */
static bool known;                      /* and whether it has said so yet */
static char trouble[160], said[200];
static char address[80];
static struct app_field address_f = { address, sizeof address, 0 };
static bool typing;
static char looking_up[80];

/* ---- what the PDF engine asks for ---- */
static uint32_t patience;
static void *og_alloc(size_t n)
{
    Ptr p = n < (50u << 20) ? NewPtrClear((int32_t)n) : 0;
    return p ? Gn(p, (uint32_t)n) : NULL;
}
static void og_free(void *p)
{
    if (p)
        DisposePtr((Ptr)GA(p));
}
static bool pg_stop(void) { return TickCount() > patience; }
static struct slice pg_outline(int i)
{
    static Handle face[12];
    if (!face[i] && (face[i] = GetResource(FOUR_CC('s', 'f', 'n', 't'), (int16_t)(128 + i))) != 0)
        HLock(face[i]);
    uint32_t n = face[i] ? (uint32_t)GetHandleSize(face[i]) : 0;
    return (struct slice){ face[i] ? (const uint8_t *)Gn(deref(face[i]), n) : (const uint8_t *)"", n };
}
static uint32_t *pg_jpeg(const uint8_t *p, uint32_t n, int *w, int *h, int wantw, int wanth)
{
    NFPictureInfo info;
    int32_t ref = NFOpenPictureData(p, (int32_t)n, &info);
    uint32_t *o = NULL;
    if (ref <= 0)
        return NULL;
    *w = MIN(info.width, MAX(wantw, 1)), *h = MIN(info.height, MAX(wanth, 1));
    if ((o = og_alloc((size_t)*w * (size_t)*h * 4)) != NULL) {
        NFCopyPicture(ref, 0, 0, 0, 0, info.width, info.height, o, *w, *w, *h);
        for (int i = 0; i < *w * *h; i++)
            o[i] = __builtin_bswap32(o[i]) & 0xffffff;
    }
    NFClosePicture(ref);
    return o;
}

/* ---- the document ---- */
static uint8_t *file;
static uint32_t file_n;
static int32_t picture;                 /* it is a picture, not a PDF file */
static NFPictureInfo pic_info;
static FSSpec doc;
static bool from_queue, for_a_job, auto_quit;
static uint32_t quit_at, started;
static char title[64];
static int pages, page, copies = 1, first = 1, last = 1;
static bool all_pages = true, fit;
static char from_s[6] = "1", to_s[6] = "1";
static struct app_field from_f = { from_s, sizeof from_s, 0 }, to_f = { to_s, sizeof to_s, 0 };
static int field;                       /* 1 from, 2 to */
static FSSpec waiting[16];
static int nwaiting;

static bool colour_on(void) { return prefs.colour && (!known || about.colour); }

static void shut(void)
{
    if (picture)
        NFClosePicture(picture);
    picture = 0;
    pg_forget();
    pd_close();
    og_free(file);
    file = NULL;
    pages = 0;
}
static bool load(const FSSpec *spec)
{
    int16_t ref;
    int32_t n;
    bool ok = false;
    shut();
    if (FSpOpenDF(spec, fsRdPerm, &ref))
        return false;
    if (!GetEOF(ref, &n) && n > 0 && n < 24 << 20 && (file = og_alloc((size_t)n)) != NULL) {
        int32_t got = n;
        ok = !FSRead(ref, &got, file) && got == n;
        file_n = (uint32_t)n;
    }
    FSClose(ref);
    if (ok && pd_open(file, file_n) && pd_npages) {
        pages = pd_npages;
        return true;
    }
    pd_close();
    og_free(file);
    file = NULL;
    picture = NFOpenPicture(spec, &pic_info);
    if (picture <= 0) {
        picture = 0;
        return false;
    }
    pages = 1;
    return true;
}

/* The sheet as w by h pixels: `rows` of them from y0, 0xRRGGBB each. The
 * page goes in the middle, turned if it is wide and the paper is tall. */
static int paper_w = 21000, paper_h = 29700;            /* hundredths of a millimetre */
static void compose(int p, uint32_t *px, int w, int h, int y0, int rows)
{
    int pw, ph;
    fx z = FXI(w) * 2540 / (72 * (int64_t)paper_w), sw, sh;     /* pixels to a point, at its own size */
    for (int i = 0; i < w * rows; i++)
        px[i] = 0xffffff;
    if (picture)
        pw = pic_info.width, ph = pic_info.height;
    else
        pg_size(p, &pw, &ph);
    bool turn = (pw > ph && w < h) || (pw < ph && w > h);
    int tw = turn ? ph : pw, th = turn ? pw : ph;
    int edge = picture && !(paper_w < 13000) ? w * 500 / paper_w : 0;
    fx most = MIN(fx_div(FXI(w - 2 * edge), FXI(tw)), fx_div(FXI(h - 2 * edge), FXI(th)));
    if (picture || most < z * 985 / 1000 || (fit && most > z * 1015 / 1000))
        z = most;
    sw = tw * z, sh = th * z;
    int ox = (int)((FXI(w) - sw) / 2 >> 20), oy = (int)((FXI(h) - sh) / 2 >> 20), iw = (int)(sw >> 20), ih = (int)(sh >> 20);
    if (!picture) {
        fx tall = ph * z;
        pg_after = turn ? (struct mat){ 0, FX1, -FX1, 0, tall + FXI(ox), FXI(oy - y0) } : (struct mat){ FX1, 0, 0, FX1, FXI(ox), FXI(oy - y0) };
        patience = TickCount() + 60 * 30;
        pg_draw(p, px, w, rows, z);
        pg_after = (struct mat){ FX1, 0, 0, FX1, 0, 0 };
        return;
    }
    int a = MAX(y0, oy), b = MIN(y0 + rows, oy + ih);           /* the rows of the picture that are wanted */
    if (a >= b || iw < 1 || ih < 1)
        return;
    int from = a - oy, n = b - a;
    if (!turn) {
        int32_t s0 = (int32_t)((int64_t)from * ph / ih), s1 = (int32_t)MAX((int64_t)(from + n) * ph / ih, s0 + 1);
        uint32_t *to = px + (size_t)(a - y0) * (size_t)w + (size_t)ox;
        NFCopyPicture(picture, 0, 0, 0, s0, pw, MIN(s1, ph) - s0, to, w, iw, n);
        for (int y = 0; y < n; y++)
            for (int x = 0; x < iw; x++)
                to[y * w + x] = __builtin_bswap32(to[y * w + x]) & 0xffffff;
        return;
    }
    uint32_t *t = og_alloc((size_t)n * (size_t)iw * 4);         /* a slice of its width, stood up */
    if (!t)
        return;
    int32_t s0 = (int32_t)((int64_t)from * pw / ih), s1 = (int32_t)MAX((int64_t)(from + n) * pw / ih, s0 + 1);
    NFCopyPicture(picture, 0, 0, s0, 0, MIN(s1, pw) - s0, ph, t, n, n, iw);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < iw; x++)
            px[(a - y0 + y) * w + ox + x] = __builtin_bswap32(t[(iw - 1 - x) * n + y]) & 0xffffff;
    og_free(t);
}
static uint32_t grey_of(uint32_t c) { return ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 150 + (c & 255) * 29 + 128) >> 8; }

/* ---- the sheet as it will be, small ---- */
enum { VX = 24, VY = 24, VW = 250, VH = 362 };
static uint32_t *view;
static int view_w, view_h;
static bool view_old = true;
static void make_view(void)
{
    view_old = false;
    view_h = VH, view_w = (int)((int64_t)VH * paper_w / paper_h);
    if (view_w > VW)
        view_w = VW, view_h = (int)((int64_t)VW * paper_h / paper_w);
    og_free(view);
    view = og_alloc((size_t)(view_w * 2) * (size_t)(view_h * 2) * 4);   /* twice the size, then halved: smoother */
    if (!view)
        return;
    NFSetBusy(true);
    compose(page, view, view_w * 2, view_h * 2, 0, view_h * 2);
    NFSetBusy(false);
    for (int y = 0; y < view_h; y++)
        for (int x = 0; x < view_w; x++) {
            const uint32_t *s = view + (size_t)(y * 2) * (size_t)(view_w * 2) + (size_t)(x * 2);
            uint32_t a = s[0], b = s[1], c = s[view_w * 2], d = s[view_w * 2 + 1];
            uint32_t rb = ((a & 0xff00ff) + (b & 0xff00ff) + (c & 0xff00ff) + (d & 0xff00ff)) >> 2 & 0xff00ff;
            uint32_t g = ((a & 0xff00) + (b & 0xff00) + (c & 0xff00) + (d & 0xff00)) >> 2 & 0xff00, v = rb | g;
            view[y * view_w + x] = colour_on() ? v : grey_of(v) * 0x10101;
        }
}

/* ---- talking to the printer: one question at a time ---- */
enum { T_NONE, T_ABOUT, T_PRINT, T_JOB, T_CANCEL };
enum { CHUNK = 256 << 10, REPLY = 128 << 10 };
static struct {
    int what, step;                     /* 1 connecting, 2 sending, 3 waiting */
    int c;
    uint32_t since, id;
    uint8_t *o;                         /* what is to be sent now */
    uint32_t n, sent;
    uint8_t *in;
    uint32_t got;
    bool more;                          /* pages follow */
} tk = { .c = -1 };
static struct ipp_job job;
static struct raster ra;
static struct { int sheet, sheets, row, base_w, base_h, times, dpi; bool raw, begun, whole; uint32_t *band; int band_at, band_n; uint8_t *line, *before; } mk;
static int32_t job_id;
static enum { W_CONNECT, W_SEND, W_PRINTING, W_DONE, W_FAILED } work;
static uint32_t ask_at, work_since;

static void uri_of(const struct printer *p, char *out, int cap)
{
    char ip[20];
    NetFormatAddress(p->ip, ip, sizeof ip);
    ksnprintf(out, (size_t)cap, "ipp://%s:%u/%s", ip, p->port, p->path[0] == '/' ? p->path + 1 : p->path);
}
static void hang_up(void)
{
    if (tk.c >= 0)
        NetTCPClose(tk.c);
    tk.c = -1;
    tk.what = tk.step = 0;
}
static void work_failed(const char *s)
{
    ksnprintf(trouble, sizeof trouble, "%s", s);
    work = W_FAILED;
    app_dirty = true;
}
static bool talk(int what)              /* ask the printer that is looked at */
{
    struct printer *p = cur >= 0 ? &pr_list[cur] : NULL;
    if (tk.what || !p || !pr_ready(p))
        return false;
    if (!tk.o)
        tk.o = og_alloc(CHUNK + 64);
    if (!tk.in)
        tk.in = og_alloc(REPLY + 1);
    if (!tk.o || !tk.in)
        return false;
    static uint8_t body[4096];
    struct out b = { body, 0, sizeof body, false };
    char uri[160], ip[20], head[400];
    uri_of(p, uri, sizeof uri);
    tk.id++;
    if (what == T_ABOUT)
        ipp_ask_about(&b, tk.id, uri);
    else if (what == T_PRINT)
        ipp_ask_print(&b, tk.id, uri, &job);
    else
        ipp_ask_job(&b, what == T_JOB ? IPP_JOB : IPP_CANCEL, tk.id, uri, job_id);
    NetFormatAddress(p->ip, ip, sizeof ip);
    int k = ksnprintf(head, sizeof head, "POST /%s HTTP/1.1\r\nHost: %s:%u\r\nContent-Type: application/ipp\r\nUser-Agent: Ninefold\r\nConnection: close\r\n",
                      p->path[0] == '/' ? p->path + 1 : p->path, ip, p->port);
    struct out o = { tk.o, 0, CHUNK, false };
    o_put(&o, head, (uint32_t)k);
    if (what == T_PRINT) {
        k = ksnprintf(head, sizeof head, "Transfer-Encoding: chunked\r\n\r\n%x\r\n", (unsigned)b.n);
        o_put(&o, head, (uint32_t)k);
        o_put(&o, body, b.n);
        o_str(&o, "\r\n");
    } else {
        k = ksnprintf(head, sizeof head, "Content-Length: %u\r\n\r\n", (unsigned)b.n);
        o_put(&o, head, (uint32_t)k);
        o_put(&o, body, b.n);
    }
    tk.c = NetTCPConnect(p->ip, p->port);
    if (tk.c < 0)
        return false;
    tk.what = what, tk.step = 1, tk.since = TickCount(), tk.n = o.n, tk.sent = tk.got = 0, tk.more = what == T_PRINT;
    return true;
}

/* ---- the pages, made as they are sent ---- */
enum { BAND = 256 };
static void make_end(void)
{
    og_free(mk.band), og_free(mk.line), og_free(mk.before);
    memset(&mk, 0, sizeof mk);
}
static bool make_begin(void)
{
    int n = (all_pages ? pages : MAX(last - first + 1, 1));
    make_end();
    ra = (struct raster){ 0 };
    ra.two_sided = prefs.two && about.two_sided && n > 1;
    ra.tumble = false;
    ra.best = prefs.best;
    ra.media = job.media;
    bool grey_only;
    const int *res;
    int nres;
    if (about.pwg && (about.pwg_grey || about.pwg_rgb) && about.nres)
        res = about.res, nres = about.nres, ra.back = about.back, grey_only = !about.pwg_rgb;
    else if (about.urf)
        ra.urf = true, res = about.ures, nres = about.nures, ra.back = about.uback, grey_only = !about.urf_rgb;
    else if (about.pdf && !picture) {
        mk.raw = true;
        job.format = "application/pdf";
        mk.sheets = pages;
        return true;
    } else
        return false;
    static const int usual[] = { 300 };
    if (!nres)
        res = usual, nres = 1;
    mk.dpi = raster_dpi(res, nres, 360, &mk.times);
    if (!mk.dpi)
        return false;
    bool rgb = colour_on() && !grey_only;
    if (!rgb && !(ra.urf ? about.urf_grey : about.pwg_grey))
        rgb = true;                     /* only colours: greys in colour, then */
    ra.bytes = rgb ? 3 : 1;
    ra.dpi = mk.dpi;
    mk.base_w = (int)((int64_t)paper_w * (mk.dpi / mk.times) / 2540), mk.base_h = (int)((int64_t)paper_h * (mk.dpi / mk.times) / 2540);
    ra.w = mk.base_w * mk.times, ra.h = mk.base_h * mk.times;
    ra.points_w = paper_w * 72 / 2540, ra.points_h = paper_h * 72 / 2540;
    int again = copies > 1 && about.copies < copies ? copies : 1;
    if (again > 1)
        job.copies = 1;
    mk.whole = again > 1;
    mk.sheets = n * again;
    ra.pages = mk.sheets;
    job.format = ra.urf ? "image/urf" : "image/pwg-raster";
    job.two_sided = ra.two_sided;
    job.dpi = mk.dpi;
    mk.band = og_alloc((size_t)mk.base_w * BAND * 4);
    mk.line = og_alloc((size_t)ra.w * 3 + 16), mk.before = og_alloc((size_t)ra.w * 3 + 16);
    if (mk.base_w > OG_WIDE - 2 || !mk.band || !mk.line || !mk.before) {
        make_end();
        return false;
    }
    return true;
}
static int make_page(int sheet) { return (all_pages ? 0 : first - 1) + sheet % (all_pages ? pages : MAX(last - first + 1, 1)); }
static void make_line(int i, bool flip, bool mirror, uint8_t *to)
{
    const uint32_t *s = mk.band + (size_t)(flip ? mk.band_n - 1 - i : i) * (size_t)mk.base_w;
    int k = mk.times;
    for (int x = 0; x < mk.base_w; x++) {
        uint32_t c = s[mirror ? mk.base_w - 1 - x : x], g = ra.bytes == 1 || !colour_on() ? grey_of(c) : 0;
        for (int t = 0; t < k; t++) {
            if (ra.bytes == 1)
                *to++ = (uint8_t)g;
            else if (!colour_on())
                *to++ = (uint8_t)g, *to++ = (uint8_t)g, *to++ = (uint8_t)g;
            else
                *to++ = (uint8_t)(c >> 16), *to++ = (uint8_t)(c >> 8), *to++ = (uint8_t)c;
        }
    }
}
/* The next part of the document into tk.o, as one "chunk". */
static void make_more(void)
{
    enum { HEAD = 10 };
    struct out o = { tk.o + HEAD, 0, CHUNK - HEAD - 2, false };
    tk.sent = 0;
    if (mk.raw) {
        uint32_t at = (uint32_t)mk.row, n = MIN(file_n - at, o.cap);
        o_put(&o, file + at, n);
        mk.row += (int)n;
        if (!n)
            goto end;
    } else {
        if (!mk.begun)
            raster_begin(&o, &ra), mk.begun = true;
        if (mk.sheet >= mk.sheets && !o.n)
            goto end;
        uint32_t most = raster_most(ra.w, ra.bytes);
        while (mk.sheet < mk.sheets && o.n + most + 1800 < o.cap) {
            int side = mk.whole ? mk.sheet % (mk.sheets / copies) : mk.sheet, turn = raster_turn(&ra, side & 1);
            bool flip = turn & 2, mirror = turn & 1;
            if (mk.row == mk.band_at + mk.band_n) {
                if (o.n > 2000)
                    break;              /* send that much first: drawing takes a while */
                if (!mk.row)
                    raster_page(&o, &ra, side & 1);
                int n = MIN(BAND, mk.base_h - mk.row);
                mk.band_at = mk.row, mk.band_n = n;
                compose(make_page(mk.sheet), mk.band, mk.base_w, mk.base_h, flip ? mk.base_h - mk.row - n : mk.row, n);
            }
            int i = mk.row - mk.band_at, same = 1;
            const uint32_t *s = mk.band + (size_t)(flip ? mk.band_n - 1 - i : i) * (size_t)mk.base_w;
            while (i + same < mk.band_n && (same + 1) * mk.times <= 256 &&
                   !memcmp(s, mk.band + (size_t)(flip ? mk.band_n - 1 - i - same : i + same) * (size_t)mk.base_w, (size_t)mk.base_w * 4))
                same++;
            make_line(i, flip, mirror, mk.line);
            raster_row(&o, mk.line, ra.w, ra.bytes, same * mk.times);
            mk.row += same;
            if (mk.row >= mk.base_h)
                mk.sheet++, mk.row = mk.band_at = mk.band_n = 0;
        }
    }
    {
        char head[HEAD + 1];
        ksnprintf(head, sizeof head, "%08x\r\n", (unsigned)o.n);
        memcpy(tk.o, head, HEAD);
        memcpy(tk.o + HEAD + o.n, "\r\n", 2);
        tk.n = HEAD + o.n + 2;
    }
    return;
end:
    memcpy(tk.o, "0\r\n\r\n", 5);
    tk.n = 5;
    tk.more = false;
}

/* ---- its answers ---- */
static int http_int(const char *p, bool hex)
{
    int v = 0;
    while (*p == ' ')
        p++;
    for (;; p++) {
        int c = pr_low(*p), d = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0 || v > 1 << 24)
            return v;
        v = v * (hex ? 16 : 10) + d;
    }
}
/* All there? Its body moves to the start of tk.in: how long; -1: more is to come. *code: HTTP's own */
static int http_answer(bool ended, int *code)
{
    char *s = (char *)tk.in;
    s[tk.got] = 0;
    for (;;) {
        uint32_t h = 0;
        while (h + 4 <= tk.got && memcmp(s + h, "\r\n\r\n", 4))
            h++;
        if (h + 4 > tk.got)
            return -1;
        *code = pr_begins(s, "HTTP/1.") ? http_int(s + 8, false) : 0;
        int len = -1;
        bool chunked = false;
        for (uint32_t i = 0; i < h; i++)
            if (s[i] == '\n') {
                if (pr_begins(s + i + 1, "Content-Length:"))
                    len = http_int(s + i + 16, false);
                else if (pr_begins(s + i + 1, "Transfer-Encoding:") && pr_begins(s + i + 19 + (s[i + 19] == ' '), "chunked"))
                    chunked = true;
            }
        h += 4;
        if (*code == 100) {
            memmove(s, s + h, tk.got - h + 1);
            tk.got -= h;
            continue;
        }
        if (chunked) {
            uint32_t at = h, n = 0;
            for (;;) {
                uint32_t e = at;
                while (e < tk.got && s[e] != '\n')
                    e++;
                if (e >= tk.got)
                    return -1;
                int k = http_int(s + at, true);
                if (!k)
                    break;
                if (e + 1 + (uint32_t)k + 2 > tk.got)
                    return -1;
                memmove(s + n, s + e + 1, (size_t)k);
                n += (uint32_t)k, at = e + 1 + (uint32_t)k + 2;
            }
            return (int)n;
        }
        if (len < 0 ? !ended : tk.got < h + (uint32_t)len)
            return -1;
        uint32_t n = len < 0 ? tk.got - h : (uint32_t)len;
        memmove(s, s + h, n);
        return (int)n;
    }
}
static void begin_work(void);
static void answered(int what, int n, int code)
{
    static struct ipp_about a;
    memset(&a, 0, sizeof a);
    bool ok = code == 200 && ipp_read(&a, tk.in, (uint32_t)n);
    app_dirty = true;
    if (!ok) {
        const char *s = code == 426 ? "The printer only takes secure connections (IPPS), which Press Room can't make yet." :
                        code == 401 || code == 403 ? "The printer wants a password, or won't let this computer print." :
                        code == 404 ? "There is no printer at that address." : "The printer's answer made no sense.";
        if (what == T_ABOUT) {
            ksnprintf(trouble, sizeof trouble, "%s", s);
            known = false;
        } else if (what == T_PRINT) {
            work_failed(s);
        }
        return;
    }
    switch (what) {
    case T_ABOUT:
        if (a.status < 0x100) {
            about = a;
            known = true;
            trouble[0] = 0;
        } else {
            ksnprintf(trouble, sizeof trouble, "The printer won't say what it can do (%x).", (unsigned)a.status);
        }
        ask_at = TickCount() + 600;
        break;
    case T_PRINT:
        if (a.status >= 0x100) {
            static char t[160];
            char m[128];
            int k = 0;
            for (const char *p = a.message; *p && k < 100; p++)
                m[k++] = (uint8_t)*p < 128 ? *p : '?';
            m[k] = 0;
            ksnprintf(t, sizeof t, a.status == 0x507 ? "The printer is busy with something else. Try again in a moment." :
                      a.status == 0x506 ? "The printer is not taking anything to print just now." :
                      a.status == 0x40a ? "The printer can't read what Press Room sends." : "The printer said no: %s (%x).", k ? m : "it didn't say why", (unsigned)a.status);
            work_failed(t);
            break;
        }
        job_id = a.job;
        work = W_PRINTING;
        work_since = TickCount();
        ask_at = TickCount() + 60;
        break;
    case T_JOB:
        ask_at = TickCount() + 90;
        if (a.status >= 0x100 || a.job_state == 9) {            /* done; or so long done that it is forgotten */
            work = W_DONE;
            work_since = TickCount();
        } else if (a.job_state == 7 || a.job_state == 8) {
            work_failed(a.job_state == 7 ? "It was cancelled at the printer." : "The printer gave up on it.");
        } else {
            about.job_state = a.job_state;
        }
        break;
    }
}
static void talk_failed(const char *s)
{
    int what = tk.what;
    hang_up();
    if (what == T_PRINT) {
        work_failed(s);
    } else if (what == T_ABOUT) {
        ksnprintf(trouble, sizeof trouble, "%s", s);
        known = false;
        ask_at = TickCount() + 300;
    } else {
        ask_at = TickCount() + 180;
    }
    app_dirty = true;
}
static void talk_step(void)
{
    if (!tk.what)
        return;
    int state = NetTCPState(tk.c);
    if (tk.step == 1) {
        if (state == kNetEstablished) {
            tk.step = 2;
            if (tk.what == T_PRINT)
                work = W_SEND, app_dirty = true;
        } else if (state < 0 || state == kNetClosed || TickCount() - tk.since > 60 * 12)
            talk_failed("The printer isn't answering. Is it switched on, and on the same network?");
        return;
    }
    uint32_t until = TickCount() + 4;
    while (tk.step == 2 && TickCount() < until) {
        if (tk.sent == tk.n) {
            if (!tk.more) {
                tk.step = 3, tk.since = TickCount();
                break;
            }
            make_more();
            app_dirty = true;
        }
        int k = NetTCPSend(tk.c, tk.o + tk.sent, (int)MIN(tk.n - tk.sent, 32768u));
        if (k > 0) {
            tk.sent += (uint32_t)k;
            tk.since = TickCount();
        } else {
            if (k < 0 && k != -11)
                tk.step = 3, tk.more = false, tk.since = TickCount();   /* it may have said why */
            break;
        }
    }
    bool ended = false;
    for (;;) {
        int k = tk.got < REPLY ? NetTCPReceive(tk.c, tk.in + tk.got, (int)(REPLY - tk.got)) : 0;
        if (k > 0) {
            tk.got += (uint32_t)k;
            tk.since = TickCount();
            continue;
        }
        ended = k != -11;
        break;
    }
    int code = 0, n = tk.got ? http_answer(ended, &code) : -1;
    if (n >= 0) {
        int what = tk.what;
        hang_up();
        answered(what, n, code);
    } else if (ended || TickCount() - tk.since > 60 * 90) {
        talk_failed(tk.what == T_PRINT ? "The printer stopped listening halfway." : "The printer isn't answering properly.");
    }
}

/* ---- looking for printers ---- */
static int udp = -1;
static uint32_t look_at, looked_since;
static void look_step(void)
{
    static uint8_t b[4096];
    uint32_t ip;
    uint16_t port;
    NetInfo net;
    if (udp < 0) {
        NetGetInfo(&net);
        if (!net.ready || (udp = NetUDPOpen(0)) < 0)
            return;
        look_at = 0;
        looked_since = TickCount();
    }
    for (int i = 0; i < 20; i++) {
        int n = NetUDPReceive(udp, b, sizeof b, &ip, &port);
        if (n <= 0)
            break;
        if (port == 5353)
            md_hear(b, (uint32_t)n);
    }
    if (pr_news) {
        pr_news = false;
        app_dirty = true;
        if (cur < 0 && pr_n && mode != WORK)
            cur = 0, known = false, ask_at = 0;
        look_at = MIN(look_at, TickCount() + 20);
    }
    if (TickCount() >= look_at) {
        static int turn;
        uint32_t n = md_ask(b, sizeof b, (uint16_t)(turn + 1), true);
        if (n)
            NetUDPSend(udp, 0xE00000FB, 5353, b, (int)n);
        n = md_ask(b, sizeof b, (uint16_t)(turn + 1), false);
        NetUDPSend(udp, 0xE00000FB, 5353, b, (int)n);
        look_at = TickCount() + (turn < 4 ? 90 : 600);
        turn++;
    }
    if (looking_up[0]) {
        int r = NetParseAddress(looking_up, &ip) ? 0 : NetLookup(looking_up, &ip);
        if (r == -11)
            return;
        if (r) {
            ksnprintf(said, sizeof said, "There is nothing called \"%s\".", looking_up);
        } else if (pr_n < PR_MOST) {
            struct printer *p = &pr_list[pr_n];
            memset(p, 0, sizeof *p);
            ksnprintf(p->id, sizeof p->id, "=%s", looking_up);
            ksnprintf(p->name, sizeof p->name, "%s", looking_up);
            ksnprintf(p->path, sizeof p->path, "ipp/print");
            p->ip = ip, p->port = 631;
            cur = pr_n++, known = false, ask_at = 0;
        }
        looking_up[0] = 0;
        app_dirty = true;
    }
}

/* ---- paper ---- */
static char paper[24][48];
static int npapers, paper_now;
static void add_paper(const char *s)
{
    int w, h;
    if (npapers == 24 || !paper_size(s, &w, &h) || w > 33000)
        return;
    for (int i = 0; i < npapers; i++) {
        int a, b;
        paper_size(paper[i], &a, &b);
        if (a == w && b == h)
            return;
    }
    ksnprintf(paper[npapers++], sizeof paper[0], "%s", s);
}
static void find_papers(void)           /* those in its trays first, then the usual ones it knows */
{
    static const char *const usual[] = { "iso_a4_210x297mm", "na_letter_8.5x11in", "iso_a5_148x210mm", "na_index-4x6_4x6in", "na_5x7_5x7in", "iso_a6_105x148mm", "na_legal_8.5x14in" };
    int w, h, dw = 21000, dh = 29700, best = 1 << 30;
    npapers = paper_now = 0;
    for (int i = 0; i < about.nready; i++)
        add_paper(about.ready[i]);
    if (about.paper[0])
        add_paper(about.paper);
    for (unsigned k = 0; k < ARRAY_SIZE(usual); k++) {
        bool can = !about.nmedia && k < 2;
        for (int i = 0; i < about.nmedia; i++)
            can |= !strcmp(about.media[i], usual[k]);
        if (can)
            add_paper(usual[k]);
    }
    if (!npapers)
        add_paper(usual[0]);
    if (!picture && pages) {            /* the paper nearest to the page, if it has it; for a picture, what is in the tray */
        pg_size(0, &w, &h);
        dw = MIN(w, h) * 2540 / 72, dh = MAX(w, h) * 2540 / 72;
        for (int i = 0; i < npapers; i++) {
            int a, b;
            paper_size(paper[i], &a, &b);
            int off = ABS(a - dw) + ABS(b - dh) + (i >= MAX(about.nready, 1) ? 1200 : 0);
            if (off < best)
                best = off, paper_now = i;
        }
    }
    for (int i = 0; i < npapers; i++)
        if (prefs.paper[0] && !strcmp(paper[i], prefs.paper))
            paper_now = i;
    paper_size(paper[paper_now], &paper_w, &paper_h);
    view_old = true;
}

/* ---- buttons for where we are ---- */
static int number(const char *s) { return http_int(s, false); }
static void buttons(void)
{
    int y = H - 35, x = VX + VW + 32;
    app_nbuttons = 0;
    app_down = -1;
    app_dirty = true;
    if (mode == PRINTERS) {
        bool mine = cur >= 0 && prefs.chosen && pr_same(prefs.p.id, pr_list[cur].id);
        app_add_button(B_ADD, B_PUSH, LIST - 36, y, 56, 24, "Add");
        app_button(B_ADD)->off = !address[0];
        app_add_button(B_TEST, B_PUSH, W - 296, y, 124, 24, "Print a Test Page");
        app_add_button(B_USE, B_PUSH, W - 164, y, 144, 24, mine ? "PDF Files Instead" : "Use This Printer");
        app_button(B_USE)->off = cur < 0;
        app_button(B_TEST)->off = !known;
        return;
    }
    if (mode == WORK) {
        if (work == W_DONE)
            app_add_button(B_BACK, B_PUSH, W - 114, y, 94, 24, nwaiting ? "Next" : "Done");
        else if (work == W_FAILED) {
            app_add_button(B_AGAIN, B_PUSH, W - 114, y, 94, 24, "Try Again");
            app_add_button(B_BACK, B_PUSH, W - 216, y, 94, 24, "Give Up");
        } else
            app_add_button(B_STOP, B_PUSH, W - 114, y, 94, 24, "Stop");
        return;
    }
    app_add_button(B_LESS, B_PUSH, x + 134, 124, 24, 22, "-");
    app_add_button(B_MORE, B_PUSH, x + 162, 124, 24, 22, "+");
    app_add_button(B_ALL, B_RADIO, x + 92, 158, 60, 18, "All");
    app_add_button(B_SOME, B_RADIO, x + 154, 158, 60, 18, "From");
    app_button(B_ALL)->on = all_pages, app_button(B_SOME)->on = !all_pages, app_button(B_SOME)->off = pages < 2;
    app_add_button(B_COLOUR, B_RADIO, x + 92, 222, 74, 18, "Colour");
    app_add_button(B_GREY, B_RADIO, x + 172, 222, 120, 18, "Black and white");
    app_button(B_COLOUR)->on = colour_on(), app_button(B_GREY)->on = !colour_on(), app_button(B_COLOUR)->off = known && !about.colour;
    app_add_button(B_TWO, B_CHECK, x + 92, 250, 200, 18, "On both sides of the paper");
    app_button(B_TWO)->on = prefs.two && about.two_sided && pages > 1, app_button(B_TWO)->off = !about.two_sided || pages < 2;
    app_add_button(B_BEST, B_CHECK, x + 92, 272, 200, 18, "Best quality (slower)");
    app_button(B_BEST)->on = prefs.best;
    app_add_button(B_FIT, B_CHECK, x + 92, 294, 200, 18, "Make it fill the paper");
    app_button(B_FIT)->on = fit || picture, app_button(B_FIT)->off = picture != 0;
    app_add_button(B_BEFORE, B_PUSH, VX, y, 28, 24, "<");
    app_add_button(B_NEXT, B_PUSH, VX + VW - 28, y, 28, 24, ">");
    app_button(B_BEFORE)->off = page == 0, app_button(B_NEXT)->off = page + 1 >= pages;
    app_add_button(B_PRINT, B_PUSH, W - 104, y, 84, 24, "Print");
    app_button(B_PRINT)->off = !known;
    app_add_button(B_CANCEL, B_PUSH, W - 192, y, 80, 24, "Cancel");
    app_add_button(B_PDF, B_PUSH, W - 310, y, 110, 24, "Save as PDF");
    app_button(B_PDF)->off = picture != 0;
}

/* ---- jobs ---- */
static void to_queue(const FSSpec *s)
{
    if (nwaiting < 16)
        waiting[nwaiting++] = *s;
}
static void next_job(void);
static void drop_doc(void)              /* done with it: a copy in the queue goes */
{
    shut();
    if (from_queue)
        FSpDelete(&doc);
    from_queue = false;
}
static void next_job(void)
{
    char path[300];
    mode = PRINTERS;
    while (nwaiting) {
        doc = waiting[0];
        memmove(waiting, waiting + 1, sizeof *waiting * (size_t)--nwaiting);
        from_queue = !NFSpecToPath(&doc, path, sizeof path) && pr_has(path, "/" QUEUE "/");
        int k = MIN((int)doc.name[0], 60);
        memcpy(title, doc.name + 1, (size_t)k), title[k] = 0;
        for (int i = k - 1; i > 0 && i > k - 6; i--)
            if (title[i] == '.')
                title[i] = 0;
        if (!load(&doc)) {
            ksnprintf(said, sizeof said, "\"%s\" is not a PDF file or a picture that can be read.", title);
            drop_doc();
            continue;
        }
        mode = JOB;
        page = 0, copies = 1, all_pages = true, fit = false, field = 0;
        first = 1, last = pages;
        ksnprintf(from_s, sizeof from_s, "1"), ksnprintf(to_s, sizeof to_s, "%d", pages);
        find_papers();
        break;
    }
    if (mode == PRINTERS && auto_quit)
        app_quit = true;
    buttons();
}
static void begin_work(void)
{
    trouble[0] = said[0] = 0;
    mode = WORK, work = W_CONNECT;
    memset(&job, 0, sizeof job);
    int n = 0;
    for (const char *p = title; *p && n < 70; p++)
        n += tk_put_utf8(job.title + n, (uint8_t)*p < 128 ? (uint8_t)*p : tk_roman[(uint8_t)*p - 128]);
    job.title[n] = 0;
    job.media = paper[paper_now];
    job.copies = copies;
    job.colour = colour_on(), job.says_colour = about.modes;
    job.best = prefs.best;
    job.format = "";
    if (tk.what)
        hang_up();
    if (!make_begin())
        work_failed("This printer doesn't understand PDF files or AirPrint's pictures, so Press Room can't print on it.");
    else if (!talk(T_PRINT))
        work_failed("The printer can't be reached.");
    buttons();
}
static void save_prefs(void) { app_save("Press Room", &prefs, sizeof prefs); }
static void use_printer(bool on)
{
    char mac[64];
    int n = 0;
    prefs.chosen = on;
    if (on) {
        prefs.p = pr_list[cur];
        for (const char *p = prefs.p.name; *p && n < 60;) {     /* its name as our text */
            uint32_t c = (uint8_t)*p++;
            int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
            c &= more == 3 ? 7 : more == 2 ? 15 : more == 1 ? 31 : 127;
            while (more-- && *p)
                c = c << 6 | ((uint8_t)*p++ & 63);
            n += tk_put_roman(mac + n, c);
        }
    }
    mac[n] = 0;
    NFSetPrinter(mac);
    save_prefs();
}

static void save_pdf(void)
{
    char p[160];
    FSSpec to;
    OSErr e = bdNamErr;
    uint8_t s[64];
    NFPathToSpec("/boot/Printouts", &to);
    int32_t dir;
    FSpDirCreate(&to, smSystemScript, &dir);
    for (int i = 1; i < 100; i++) {
        ksnprintf(p, sizeof p, i > 1 ? "/boot/Printouts/%s %d.pdf" : "/boot/Printouts/%s.pdf", title, i);
        if ((e = NFPathToSpec(p, &to)) == fnfErr) {
            e = app_write(&to, file, (int32_t)file_n, FOUR_CC('p', 'r', 'v', 'w'), FOUR_CC('P', 'D', 'F', ' '));
            break;
        }
    }
    if (e) {
        ksnprintf(said, sizeof said, "It could not be saved: the disk may be full.");
        SysBeep(5);
        return;
    }
    memcpy(s, to.name, to.name[0] + 1u);
    ksnprintf(said, sizeof said, "Saved in the Printouts folder.");
    drop_doc();
    next_job();
}

/* A page to see that all is well: colours, greys, thin lines and words. */
static void ink(uint32_t c)
{
    RGBColor k = { (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    RGBForeColor(&k);
}
static void words(int x, int y, int font, int size, int face, const char *s)
{
    TextFont((int16_t)font), TextSize((int16_t)size), TextFace((uint8_t)face);
    MoveTo((int16_t)x, (int16_t)y);
    DrawText(s, 0, (int16_t)strlen(s));
}
static void test_page(void)
{
    static const uint32_t tile[9] = { 0xe04838, 0xf08a28, 0xf4c430, 0x58b848, 0x28a8a0, 0x2888d8, 0x4858c8, 0x8848b8, 0xd84890 };
    bool a4 = paper_w * 14 < paper_h * 10;
    int w = a4 ? 595 : 612, h = a4 ? 842 : 792;
    uint8_t t[64], f[64];
    Rect all = { 0, 0, (int16_t)h, (int16_t)w }, r;
    if (NFPrintOpen((int16_t)w, (int16_t)h))
        return;
    SetPort(app_canvas.gw);
    ClipRect(&all);
    PicHandle pic = OpenPicture(&all);
    PenNormal();
    for (int i = 0; i < 9; i++) {
        ink(tile[i]);
        SetRect(&r, (int16_t)(60 + i % 3 * 34), (int16_t)(60 + i / 3 * 34), (int16_t)(90 + i % 3 * 34), (int16_t)(90 + i / 3 * 34));
        PaintRoundRect(&r, 9, 9);
    }
    ink(0x14141c);
    words(184, 104, 20, 36, bold, "It works!");
    words(184, 130, 20, 14, 0, "Printed by Ninefold, from its Press Room.");
    words(60, 206, 20, 14, bold, "Colours");
    static const uint32_t bar[7] = { 0x00a0e0, 0xe0208c, 0xf8e000, 0xe02020, 0x20a040, 0x2040c0, 0x000000 };
    for (int i = 0; i < 7; i++) {
        ink(bar[i]);
        SetRect(&r, (int16_t)(60 + i * 67), 216, (int16_t)(60 + i * 67 + 62), 256);
        PaintRect(&r);
    }
    ink(0x14141c);
    words(60, 288, 20, 14, bold, "Greys");
    for (int i = 0; i < 16; i++) {
        ink((uint32_t)(i * 17) * 0x10101);
        SetRect(&r, (int16_t)(60 + i * 29), 298, (int16_t)(60 + i * 29 + 29), 330);
        PaintRect(&r);
    }
    ink(0x14141c);
    SetRect(&r, 60, 298, 524, 330);
    FrameRect(&r);
    words(60, 362, 20, 14, bold, "Fine lines and circles");
    for (int i = 0; i < 24; i++) {
        MoveTo((int16_t)(60 + i * 5), 372), LineTo((int16_t)(60 + i * 10), 440);
    }
    for (int i = 0; i < 6; i++) {
        SetRect(&r, (int16_t)(370 + i * 6), (int16_t)(374 + i * 6), (int16_t)(440 - i * 6), (int16_t)(444 - i * 6));
        FrameOval(&r);
    }
    int y = 482;
    static const int sizes[] = { 9, 10, 12, 14, 18, 24 };
    for (unsigned i = 0; i < ARRAY_SIZE(sizes); i++) {
        words(60, y, i & 1 ? 21 : 20, sizes[i], 0, "The quick black cat jumps over the lazy printer.");
        y += sizes[i] + 9;
    }
    ink(0x6a6a74);
    words(60, h - 60, 21, 10, 0, "\xa9 Indigo Computers 2026. If something is missing at the edges, that is only the printer's margin.");
    ClosePicture();
    Rect mine = { 0, 0, H, W };
    ClipRect(&mine);
    ForeColor(blackColor);
    TextFace(0);
    OSErr e = NFPrintPage(pic);
    KillPicture(pic);
    NFPrintClose(e ? NULL : nf_pstr(t, "Test Page"), f);
}

/* ---- drawing ---- */
static void clip(int x, int y, int w, const char *s, uint32_t c)
{
    char t[260];
    ksnprintf(t, sizeof t, "%s", s);
    int n = (int)strlen(t);
    while (n > 1 && cv_width(t) > w) {
        n--;
        t[n - 1] = '\xc9', t[n] = 0;
    }
    cv_text(x, y, t, c);
}
static int wrap(int x, int y, int w, int step, const char *s, uint32_t c)
{
    char t[200];
    int n = 0, good = 0;
    for (;; s++) {
        if (*s == ' ' || !*s) {
            t[n] = 0;
            if (cv_width(t) > w && good) {
                t[good] = 0;
                cv_text(x, y, t, c);
                y += step;
                memmove(t, t + good + 1, (size_t)(n - good));
                n -= good + 1;
            }
            good = n;
            if (!*s)
                break;
        }
        if (n < 198)
            t[n++] = *s;
    }
    t[n] = 0;
    cv_text(x, y, t, c);
    return y + step;
}
static void roman(char *out, int cap, const char *s)    /* UTF-8 as our text */
{
    int n = 0;
    while (*s && n < cap - 6) {
        uint32_t c = (uint8_t)*s++;
        int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        c &= more == 3 ? 7u : more == 2 ? 15u : more == 1 ? 31u : 127u;
        while (more-- && *s)
            c = c << 6 | ((uint8_t)*s++ & 63);
        n += tk_put_roman(out + n, c);
    }
    out[n] = 0;
}
static void quad(int x0, int x1, int y0, int x2, int x3, int y1, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_pt(x0 * 16, y0 * 16), cv_pt(x1 * 16, y0 * 16), cv_pt(x3 * 16, y1 * 16), cv_pt(x2 * 16, y1 * 16);
    cv_close();
    cv_fill(a, b);
}
/* A printer s pixels wide, `out` of 256 of a sheet out of it */
static void printer(int x, int y, int s, int out, bool light, bool grey)
{
#define P(v) ((v) * s / 100)
    uint32_t a = grey ? 0xe6e6ea : 0xf6f7fb, b = grey ? 0xb8b8c0 : 0xb9c2d6, line = 0x4a5264;
    quad(x + P(24), x + P(76), y + P(4), x + P(22), x + P(78), y + P(34), 0x8a92a4, 0x8a92a4);          /* the paper behind */
    quad(x + P(25), x + P(75), y + P(5), x + P(23), x + P(77), y + P(34), 0xffffff, 0xdfe6f2);
    cv_box(x, y + P(30), s, P(44), P(9), line, line);
    cv_box(x + 1, y + P(30) + 1, s - 2, P(44) - 2, P(8), a, b);
    cv_box(x + P(6), y + P(34), P(88), P(6), P(3), 0xffffff, 0xe4e9f4);
    cv_box(x + P(14), y + P(52), P(72), P(12), P(3), 0x20242e, 0x3a4050);
    if (out) {
        int l = P(44) * out / 256;
        quad(x + P(20), x + P(80), y + P(58), x + P(20) - l / 12, x + P(80) + l / 12, y + P(58) + l, 0x7a8294, 0x7a8294);
        quad(x + P(20) + 1, x + P(80) - 1, y + P(58), x + P(20) + 1 - l / 12, x + P(80) - 1 + l / 12, y + P(58) + l - 1, 0xe6ebf5, 0xffffff);
        for (int i = 1; i * P(6) < l - P(4); i++)
            cv_rect(x + P(30), y + P(58) + l - i * P(6), P(i % 3 ? 40 : 26), MAX(P(1), 1), 0x9aa6c0);
    }
    cv_disc(x + P(86), y + P(46), MAX(P(3), 2), light ? 0xb4ff9a : 0x9aa0b0, light ? 0x34b040 : 0x70788a);
    cv_box(x + P(62), y + P(43), P(16), P(6), 2, 0x7ecbe8, 0x3e88b8);
#undef P
}
static void well(int x, int y, int w, int h)
{
    cv_rect(x - 1, y - 1, w + 2, h + 2, 0x70707a);
    cv_rect(x, y, w, h, 0xffffff);
}
static void draw_printers(void)
{
    char s[200], t[80];
    int h = H - TOP - FOOT;
    printer(24, 12, 54, 0, true, false);
    cv_font(kFontSans, 18, bold);
    cv_text(94, 36, "Printers", 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    NFPrinter(t);
    if (t[0])
        ksnprintf(s, sizeof s, "What you print goes to %s.", t);
    else
        ksnprintf(s, sizeof s, "What you print becomes a PDF file, in the Printouts folder. Choose a printer to put it on paper.");
    clip(94, 56, W - 110, s, 0x44444e);
    well(20, TOP, LIST - 20, h);
    for (int i = 0; i < pr_n && i < h / 48; i++) {
        int y = TOP + i * 48;
        bool on = i == cur, mine = prefs.chosen && pr_same(prefs.p.id, pr_list[i].id);
        if (on)
            cv_rect(20, y, LIST - 20, 48, 0x33449c);
        printer(30, y + 5, 40, 0, pr_ready(&pr_list[i]), !pr_ready(&pr_list[i]));
        cv_font(kFontSans, 12, bold);
        roman(t, sizeof t, pr_list[i].name);
        clip(80, y + 21, LIST - 90 - (mine ? 16 : 0), t, on ? 0xffffff : 0x1c1c24);
        cv_font(kFontSans, 10, 0);
        roman(t, sizeof t, pr_list[i].place[0] ? pr_list[i].place : pr_list[i].make);
        clip(80, y + 36, LIST - 90, t, on ? 0xd0d8ff : 0x6a6a74);
        if (mine)
            cv_disc(LIST - 12, y + 16, 4, 0x9af080, 0x2f9440);
    }
    if (!pr_n) {
        int dots = (int)(TickCount() / 30 % 4);
        cv_font(kFontSans, 12, 0);
        ksnprintf(s, sizeof s, udp < 0 ? "Not on a network yet" : TickCount() - looked_since < 60 * 12 ? "Looking for printers%s" : "None found so far", &"..."[3 - dots]);
        cv_text(20 + (LIST - 20) / 2 - 62, TOP + h / 2 - 20, s, 0x44444e);
        if (udp >= 0 && TickCount() - looked_since >= 60 * 12) {
            wrap(34, TOP + h / 2, LIST - 48, 16, "Is it switched on, and on the same Wi-Fi? You can also type its address below.", 0x6a6a74);
        }
    }
    cv_font(kFontSans, 12, 0);
    app_field_draw(&address_f, 20, H - 34, LIST - 64, 22, typing);
    if (!address[0] && !typing)
        cv_text(27, H - 18, "or its address", 0x9a9aa6);
    int x = LIST + 24, w = W - x - 20, y = TOP + 6;
    if (cur < 0) {
        cv_font(kFontSans, 12, 0);
        wrap(x, y + 12, w, 17, "Ninefold can print on almost any printer from the last ten years or so that is on your network: those that say AirPrint, Mopria or IPP Everywhere on the box.", 0x44444e);
        wrap(x, y + 74, w, 17, "Nothing needs to be installed. When you have chosen one, Print in any program goes to it.", 0x44444e);
    } else {
        struct printer *p = &pr_list[cur];
        bool busy = about.state == 4;
        printer(x, y, 92, busy ? 128 + cv_sin((int)TickCount()) / 40 : 0, known, !known);
        roman(t, sizeof t, p->name);
        cv_font(kFontSans, 14, bold);
        clip(x + 108, y + 20, w - 108, t, 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        roman(t, sizeof t, about.make[0] && known ? about.make : p->make);
        clip(x + 108, y + 38, w - 108, t, 0x44444e);
        const char *bad = known ? ipp_problem(&about) : NULL;
        if (known)
            clip(x + 108, y + 58, w - 108, bad ? bad : busy ? "Printing" : "Ready", bad ? 0xb06010 : 0x2a7a3a);
        else if (trouble[0])
            wrap(x + 108, y + 58, w - 108, 16, trouble, 0xb02a20);
        else
            clip(x + 108, y + 58, w - 108, "Asking what it can do...", 0x6a6a74);
        y += 112;
        if (known) {
            char q[60];
            ksnprintf(s, sizeof s, "%s%s", about.colour ? "Colour" : "Black and white", about.two_sided ? ", both sides of the paper" : "");
            cv_text(x, y, s, 0x24242e);
            y += 20;
            s[0] = 0;
            for (int i = 0; i < about.nready && strlen(s) < 120; i++) {
                paper_name(about.ready[i], q, sizeof q);
                int n = (int)strlen(s);
                ksnprintf(s + n, sizeof s - (size_t)n, "%s%s", i ? ", " : "Paper in it: ", q);
            }
            if (s[0])
                clip(x, y, w, s, 0x24242e), y += 20;
            y += 14;
            if (about.nlevels && about.ninks) {
                int n = MIN(about.ninks, about.nlevels), each = MIN(w / n, 76);
                for (int i = 0; i < n; i++) {
                    int lx = x + i * each, level = about.ink[i].level;
                    uint32_t c = about.ink[i].rgb;
                    cv_box(lx, y, 26, 76, 5, 0x5a6070, 0x5a6070);
                    cv_box(lx + 1, y + 1, 24, 74, 4, 0xf0f2f6, 0xffffff);
                    if (level > 0)
                        cv_box(lx + 3, y + 73 - 70 * level / 100, 20, MAX(70 * level / 100, 3), 3, cv_mix(c, 0xffffff, 70), c);
                    cv_font(kFontSans, 10, 0);
                    if (level >= 0)
                        ksnprintf(s, sizeof s, "%d%%", level);
                    else
                        ksnprintf(s, sizeof s, "?");
                    cv_text(lx + 30, y + 72, s, level >= 0 && level < 12 ? 0xb02a20 : 0x44444e);
                    roman(t, sizeof t, about.ink[i].name);
                    clip(lx, y + 90, each - 6, t, 0x6a6a74);
                }
            }
        }
    }
    cv_font(kFontSans, 12, 0);
    if (said[0])
        clip(x, H - FOOT - 6, w, said, 0x8a2a20);
}
static int popup_w(void) { return W - 20 - (VX + VW + 32) - 92; }
static void popup(int x, int y, const char *s)
{
    int w = popup_w();
    cv_box(x, y, w, 24, 5, 0x3a3a44, 0x24242c);
    cv_box(x + 1, y + 1, w - 2, 22, 4, 0xffffff, 0xd4d4dc);
    cv_font(kFontSans, 12, 0);
    clip(x + 10, y + 16, w - 34, s, 0x1c1c24);
    cv_begin();
    cv_pt((x + w - 19) * 16, (y + 10) * 16), cv_pt((x + w - 9) * 16, (y + 10) * 16), cv_pt((x + w - 14) * 16, (y + 16) * 16);
    cv_close();
    cv_fill(0x3a3a90, 0x3a3a90);
}
static void put_view(int x, int y, int vis)     /* the sheet, or the top of it */
{
    cv_rect(x + 3, y + 3, view_w, MAX(vis - 3, 0) + 3, 0xa4a4ae);
    cv_rect(x - 1, y - 1, view_w + 2, vis + 2, 0x5a5a64);
    for (int j = 0; view && j < vis; j++)
        for (int i = 0; i < view_w; i++)
            cv_px[(y + j) * cv->w + x + i] = __builtin_bswap32(view[j * view_w + i]);
}
static void draw_job(void)
{
    char s[120], q[60];
    int x = VX + VW + 32;
    if (view_old)
        make_view(), cv_use(&app_canvas);
    put_view(VX + (VW - view_w) / 2, VY + (VH - view_h) / 2, view_h);
    cv_font(kFontSans, 12, 0);
    ksnprintf(s, sizeof s, "%d of %d", page + 1, pages);
    cv_centre(VX + VW / 2, H - 19, s, 0x24242e);
    cv_font(kFontSans, 18, bold);
    clip(x, 44, W - x - 20, title, 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    cv_text(x, 88, "Printer", 0x24242e);
    if (cur >= 0)
        roman(q, sizeof q, pr_list[cur].name);
    popup(x + 92, 72, cur >= 0 ? q : udp < 0 ? "Not on a network yet" : "Looking for printers...");
    cv_font(kFontSans, 10, 0);
    const char *bad = known ? ipp_problem(&about) : trouble[0] ? trouble : NULL;
    if (bad)
        clip(x + 92, 110, popup_w(), bad, 0xb06010);
    else
        cv_text(x + 92, 110, known ? about.state == 4 ? "It is printing something; yours comes after." : "Ready" : "", 0x2a7a3a);
    cv_font(kFontSans, 12, 0);
    cv_text(x, 140, "Copies", 0x24242e);
    ksnprintf(s, sizeof s, "%d", copies);
    cv_text(x + 98, 140, s, 0x24242e);
    cv_text(x, 172, "Pages", 0x24242e);
    app_field_draw(&from_f, x + 212, 156, 34, 22, field == 1);
    cv_text(x + 252, 172, "to", 0x24242e);
    app_field_draw(&to_f, x + 270, 156, 34, 22, field == 2);
    cv_text(x, 205, "Paper", 0x24242e);
    paper_name(paper[paper_now], q, sizeof q);
    popup(x + 92, 188, q);
    cv_font(kFontSans, 12, 0);
    cv_text(x, 236, "Ink", 0x24242e);
    if (said[0])
        clip(x, H - FOOT - 8, W - x - 20, said, 0x8a2a20);
}
static void draw_work(void)
{
    char s[200], q[80];
    int cx = 190, x = 370, w = W - x - 24;
    uint32_t t = TickCount();
    int out = work == W_DONE ? 256 : work == W_PRINTING ? (int)(t * 2 % 320) : 0;
    printer(cx - 110, 120, 220, MIN(out, 256), work != W_FAILED || t / 20 % 2, work == W_FAILED);
    if (view && work == W_SEND) {       /* the sheet goes down into it */
        int part = mk.raw ? (int)((int64_t)mk.row * 100 / MAX(file_n, 1)) : mk.base_h ? mk.row * 100 / mk.base_h : 0;
        int shown = 104 * (100 - part) / 100, top = 134 - shown;
        for (int j = 0; j < shown; j++)
            for (int i = 0; i < 110; i++)
                if (view_w && view_h)
                    cv_set(cx - 55 + i, top + j, view[j * view_h / 156 * view_w + i * view_w / 110]);
        cv_rect(cx - 56, top, 1, shown, 0x7a8294), cv_rect(cx + 55, top, 1, shown, 0x7a8294), cv_rect(cx - 56, top - 1, 112, 1, 0x7a8294);
    }
    cv_font(kFontSans, 18, bold);
    cv_text(x, 150, work == W_DONE ? "It's printed" : work == W_FAILED ? "It didn't print" : work == W_PRINTING ? "Printing" : work == W_SEND ? "Sending it" : "Calling the printer", 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    clip(x, 172, w, title, 0x44444e);
    if (cur >= 0)
        roman(q, sizeof q, pr_list[cur].name);
    else
        q[0] = 0;
    if (work == W_FAILED) {
        wrap(x, 200, w, 17, trouble, 0xb02a20);
    } else if (work == W_SEND && !mk.raw) {
        int all = MAX(mk.sheets * mk.base_h, 1), done = MIN(mk.sheet * mk.base_h + mk.row, all);
        cv_rect(x, 190, w, 12, 0x55555c);
        cv_rect(x + 1, 191, w - 2, 10, 0xffffff);
        cv_box(x + 2, 192, MAX((w - 4) * (done / 16) / MAX(all / 16, 1), 2), 8, 2, 0x8aa0f0, 0x3a50b8);
        ksnprintf(s, sizeof s, "Page %d of %d, to %s", MIN(mk.sheet + 1, mk.sheets), mk.sheets, q);
        clip(x, 222, w, s, 0x44444e);
    } else if (work != W_DONE) {
        clip(x, 200, w, q, 0x44444e);
    }
    const char *bad = known && work == W_PRINTING ? ipp_problem(&about) : NULL;
    if (bad)
        wrap(x, 226, w, 17, bad, 0xb06010);
}
static void draw(void)
{
    cv_rect(0, 0, W, H, 0xdddde2);
    if (mode == PRINTERS)
        draw_printers();
    else if (mode == JOB)
        draw_job();
    else
        draw_work();
    app_draw_buttons();
}

/* ---- doing ---- */
static int choose(int x, int y, char (*items)[80], int n, int now)
{
    Str255 s;
    MenuHandle m = NewMenu(200, nf_pstr(s, "x"));
    if (!m)
        return -1;
    for (int i = 0; i < n; i++)
        AppendMenu(m, nf_pstr(s, "x")), SetMenuItemText(m, (int16_t)(i + 1), nf_pstr(s, items[i]));
    if (now >= 0)
        CheckItem(m, (int16_t)(now + 1), true);
    Point p = { (int16_t)y, (int16_t)x };
    SetPort(app_win);
    LocalToGlobal(&p);
    int k = (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)(now + 1)) & 0xffff) - 1;
    DisposeMenu(m);
    SetPort(app_win);
    app_dirty = true;
    return k;
}
static void pick_printer(int i)
{
    if (i < 0 || i >= pr_n || (i == cur && known))
        return;
    cur = i, known = false, trouble[0] = said[0] = 0, ask_at = 0;
    memset(&about, 0, sizeof about);
    if (tk.what)
        hang_up();
    buttons();
}
static void read_range(void)
{
    first = MAX(MIN(number(from_s), pages), 1), last = MAX(MIN(number(to_s), pages), first);
}
static void add_address(void)
{
    if (!address[0])
        return;
    ksnprintf(looking_up, sizeof looking_up, "%s", address);
    address[0] = 0, address_f.caret = 0, typing = false, said[0] = 0;
    buttons();
}
static void button(int id)
{
    switch (id) {
    case B_ADD: add_address(); return;
    case B_USE:
        use_printer(!(prefs.chosen && pr_same(prefs.p.id, pr_list[cur].id)));
        break;
    case B_TEST:
        if (!(prefs.chosen && pr_same(prefs.p.id, pr_list[cur].id)))
            use_printer(true);
        test_page();
        break;
    case B_BEFORE: page = MAX(page - 1, 0), view_old = true; break;
    case B_NEXT: page = MIN(page + 1, pages - 1), view_old = true; break;
    case B_LESS: copies = MAX(copies - 1, 1); break;
    case B_MORE: copies = MIN(copies + 1, 99); break;
    case B_ALL: all_pages = true, field = 0; break;
    case B_SOME: all_pages = false, field = 1; break;
    case B_COLOUR: prefs.colour = true, view_old = true; break;
    case B_GREY: prefs.colour = false, view_old = true; break;
    case B_TWO: prefs.two = !prefs.two; break;
    case B_BEST: prefs.best = !prefs.best; break;
    case B_FIT: fit = !fit, view_old = true; break;
    case B_PRINT:
        read_range();
        if (!(prefs.chosen && pr_same(prefs.p.id, pr_list[cur].id)) && !prefs.chosen)
            use_printer(true);
        save_prefs();
        begin_work();
        return;
    case B_AGAIN: begin_work(); return;
    case B_PDF: save_pdf(); return;
    case B_CANCEL:
    case B_BACK:
        make_end();
        drop_doc();
        next_job();
        return;
    case B_STOP:
        hang_up();
        make_end();
        if (work == W_PRINTING && job_id)
            talk(T_CANCEL);
        ksnprintf(said, sizeof said, "Stopped.");
        drop_doc();
        next_job();
        return;
    }
    buttons();
}
static void press(int x, int y, int clicks, int mods)
{
    static char items[PR_MOST][80];
    (void)clicks, (void)mods;
    typing = false, field = 0;
    app_dirty = true;
    if (mode == PRINTERS) {
        if (x >= 20 && x < LIST && y >= TOP && y < H - FOOT)
            pick_printer((y - TOP) / 48);
        else if (x >= 20 && x < LIST - 44 && y >= H - 36)
            typing = true;
    } else if (mode == JOB) {
        int px = VX + VW + 32 + 92;
        if (x >= px && x < W - 20 && y >= 72 && y < 96 && pr_n) {
            for (int i = 0; i < pr_n; i++)
                roman(items[i], sizeof items[i], pr_list[i].name);
            pick_printer(choose(px, 72, items, pr_n, cur));
        } else if (x >= px && x < W - 20 && y >= 188 && y < 212) {
            for (int i = 0; i < npapers; i++)
                paper_name(paper[i], items[i], sizeof items[i]);
            int k = choose(px, 188, items, npapers, paper_now);
            if (k >= 0) {
                paper_now = k;
                paper_size(paper[k], &paper_w, &paper_h);
                view_old = true;
            }
        } else if (y >= 156 && y < 178 && pages > 1 && x >= px + 120 && x < px + 154) {
            field = 1, all_pages = false;
        } else if (y >= 156 && y < 178 && pages > 1 && x >= px + 178 && x < px + 212) {
            field = 2, all_pages = false;
        }
        buttons();
    }
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (mode == PRINTERS) {
        if (ch == 13 || ch == 3) {
            if (typing)
                add_address();
            else if (cur >= 0)
                button(B_USE);
        } else if (typing || ch > 32) {
            typing = true;
            app_field_key(&address_f, ch);
            buttons();
        } else if (ch == 30 || ch == 31) {
            pick_printer(cur + (ch == 31 ? 1 : -1));
        }
    } else if (mode == JOB) {
        if (field && ((ch >= '0' && ch <= '9') || ch == 8 || ch == 28 || ch == 29)) {
            app_field_key(field == 1 ? &from_f : &to_f, ch);
        } else if (field && ch == 9) {
            field = 3 - field;
        } else if ((ch == 13 || ch == 3) && known) {
            button(B_PRINT);
        } else if (ch == 27) {
            button(B_CANCEL);
        } else if (ch == 28 || ch == 30) {
            button(B_BEFORE);
        } else if (ch == 29 || ch == 31) {
            button(B_NEXT);
        }
    } else if (ch == 27) {
        button(work == W_DONE || work == W_FAILED ? B_BACK : B_STOP);
    } else if (ch == 13 && work >= W_DONE) {
        button(work == W_DONE ? B_BACK : B_AGAIN);
    }
    app_dirty = true;
}
static void open_doc(const FSSpec *spec)
{
    if (!started || TickCount() - started < 180)
        for_a_job = true;
    auto_quit = for_a_job;
    to_queue(spec);
    if (mode == PRINTERS || (mode == WORK && work == W_DONE)) {
        if (mode == WORK)
            make_end(), drop_doc();
        if (started)
            next_job();
    }
}
static void command(int menu, int item)
{
    if (menu == M_FILE) {
        if (item == F_OPEN) {
            StandardFileReply r;
            OSType types[4] = { FOUR_CC('P', 'D', 'F', ' '), FOUR_CC('J', 'P', 'E', 'G'), FOUR_CC('P', 'N', 'G', 'f'), FOUR_CC('G', 'I', 'F', 'f') };
            StandardGetFile(0, 4, types, &r);
            if (r.sfGood)
                open_doc(&r.sfFile);
        } else if (item == F_TEST) {
            button(B_TEST);
        } else if (item == F_CLOSE || item == F_QUIT) {
            app_quit = true;
        }
    } else if (menu == M_PRINTER) {
        if (item == P_USE)
            use_printer(true);
        else if (item == P_PDF)
            use_printer(false);
        else if (item == P_AGAIN)
            look_at = 0, looked_since = TickCount(), ask_at = 0;
        else if (item == P_ADDRESS && mode == PRINTERS)
            typing = true;
        buttons();
    }
}
static void menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), p = GetMenuHandle(M_PRINTER);
    bool mine = cur >= 0 && prefs.chosen && pr_same(prefs.p.id, pr_list[cur].id);
    if (mode == PRINTERS && known) EnableItem(f, F_TEST); else DisableItem(f, F_TEST);
    if (cur >= 0) EnableItem(p, P_USE); else DisableItem(p, P_USE);
    CheckItem(p, P_USE, mine);
    CheckItem(p, P_PDF, !prefs.chosen);
}
static void tick(void)
{
    static bool was_known;
    static int was_work = -1, was_mode = -1, was_cur = -2;
    look_step();
    talk_step();
    if (!tk.what && cur >= 0 && TickCount() >= ask_at) {
        ask_at = TickCount() + 300;
        if (mode == WORK && work == W_PRINTING) {
            static int turn;
            talk(turn++ & 1 ? T_ABOUT : T_JOB);
            ask_at = 0;                 /* the answer says when */
        } else if (mode != WORK) {
            talk(T_ABOUT);
        }
    }
    if (mode == WORK && work == W_PRINTING && tk.what == T_NONE)
        ask_at = MIN(ask_at, TickCount() + 90);
    if (known != was_known || (int)work != was_work || (int)mode != was_mode || cur != was_cur) {
        if (known && !was_known && mode == JOB)
            find_papers();
        if (mode == WORK && work == W_DONE && was_work != W_DONE)
            app_sound(128);
        was_known = known, was_work = (int)work, was_mode = (int)mode, was_cur = cur;
        buttons();
    }
    if (mode == WORK && work == W_DONE && TickCount() - work_since > 60 * 4 && (auto_quit || nwaiting))
        button(B_BACK);
    if (mode == WORK || (mode == PRINTERS && (!pr_n || about.state == 4)))
        app_dirty = true;
    (void)quit_at;
}
static void start(void)
{
    static struct { char b[sizeof prefs]; } was;
    if (app_load("Press Room", &was, sizeof was) == (int32_t)sizeof prefs && !memcmp(&was, "PrR1", 4)) {
        memcpy(&prefs, &was, sizeof prefs);
        if (prefs.p.id[0]) {
            pr_list[0] = prefs.p;
            pr_n = 1, cur = 0;
        }
    }
    char t[64];
    NFPrinter(t);
    prefs.chosen = prefs.p.id[0] && t[0];       /* the Chooser may have said otherwise */
    started = TickCount();
    buttons();
    if (nwaiting)
        next_job();
}
static bool close_it(void)
{
    if (mode == WORK && work < W_PRINTING)
        hang_up();
    if (mode != PRINTERS)
        make_end(), drop_doc();
    if (udp >= 0)
        NetUDPClose(udp);
    hang_up();
    return true;
}
int main(void)
{
    static struct app a = { .name = "Press Room", .creator = FOUR_CC('N', 'f', 'P', 'r'), .w = W, .h = H, .period = 3, .background = true,
        .start = start, .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .open = open_doc, .close = close_it, .button = button,
        .fit = FIT_FIXED };
    return app_run(&a);
}
