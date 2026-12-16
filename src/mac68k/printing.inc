/*
 * The Print Manager (_PrGlue), printing to PDF files. Original code,
 * written from "Inside Macintosh: Imaging With QuickDraw", chapter 9
 * ("Printing Manager"), and "Inside Macintosh II", chapter 5; included by
 * dispatch.c.
 *
 * Ninefold's one printer is a PDF file: each document printed becomes
 * Printouts/<window title>.pdf on the card (or on the disk chosen in the
 * Chooser; its paper is where new print records start). An application prints the way
 * it always has: PrOpen, PrintDefault or PrValidate, the Page Setup and
 * Print dialogs (PrStlDialog, PrJobDialog), then PrOpenDoc, PrOpenPage
 * and PrClosePage for each page, drawing into the printing port, and
 * PrCloseDoc. While a page is open the printing port records a QuickDraw
 * picture; PrClosePage hands it to the PDF writer (toolbox/print.c), which
 * turns it into vector PDF.
 *
 * The print record (TPrint, 120 bytes) is filled the way a 72 dpi printer
 * driver's is: US Letter or A4, portrait or landscape, half-inch margins.
 * The job is always "draft" (bJDocLoop = bDraftLoop), so applications do
 * not spool and PrPicFile has nothing to do. Ninefold keeps the paper and
 * orientation chosen in Page Setup in the record's printX words, which
 * belong to the driver.
 */
#include "toolbox/print.h"
#include "settings.h"
#include "toolbox/qdint.h"

enum {
    LM_PrintErr = 0x944, TPRINT_SIZE = 120, TPRPORT_SIZE = 178,
    iPrAbort = 128, iPrSavPFil = -1, noErrPr = 0,
    PR_VERSION = 3,                                     /* iPrVersion: Ninefold's driver */
    PX_PAPER = 82, PX_LANDSCAPE = 84,                   /* printX[0], printX[1] */
    PAPER_LETTER = 0, PAPER_A4 = 1,
    DLOG_STYLE = -8192, DLOG_JOB = -8191,               /* the ROM's Page Setup and Print dialogs */
    MARGIN = 36,                                        /* points: half an inch */
};

struct mac68k_print {
    struct pdf_doc *doc;
    uint32_t port;                  /* the printing port (TPPrPort) */
    bool our_port;                  /* PrOpenDoc allocated it */
    bool in_page;
    int page;                       /* pages begun */
    int first, last;                /* the range asked for in the Print dialog */
    int paper_w, paper_h;           /* the sheet, in points, as oriented */
    char title[64];
};

static void paper_size(int paper, bool landscape, int *w, int *h)
{
    int pw = paper == PAPER_A4 ? 595 : 612, ph = paper == PAPER_A4 ? 842 : 792;
    *w = landscape ? ph : pw;
    *h = landscape ? pw : ph;
}

/* fill a print record for a paper and orientation (keeping the job's page range if asked) */
static void print_fill(uint8_t *p, int paper, bool landscape, bool keep_job)
{
    uint8_t job[20];
    memcpy(job, p + 62, 20);
    memset(p, 0, TPRINT_SIZE);
    int w, h;
    paper_size(paper, landscape, &w, &h);
    #define W(o, v) (p[o] = (uint8_t)((uint16_t)(v) >> 8), p[(o) + 1] = (uint8_t)(v))
    W(0, PR_VERSION);                                   /* iPrVersion */
    for (int base = 2; base <= 32; base += 30) {        /* prInfo, prInfoPT */
        W(base + 2, 72), W(base + 4, 72);               /* iVRes, iHRes */
        W(base + 6, 0), W(base + 8, 0);                 /* rPage: the paper less the margins */
        W(base + 10, h - 2 * MARGIN), W(base + 12, w - 2 * MARGIN);
    }
    W(16, -MARGIN), W(18, -MARGIN), W(20, h - MARGIN), W(22, w - MARGIN);   /* rPaper */
    W(24, 0x0300);                                      /* prStl.wDev */
    W(26, h * 100 / 72), W(28, w * 100 / 72);           /* prStl.iPageV, iPageH: 1/100 inch */
    W(46, (w + 15) / 16 * 2);                           /* prXInfo.iRowBytes */
    W(48, h), W(50, w);                                 /* iBandV, iBandH: one band, the page */
    W(52, (w + 15) / 16 * 2 * h);                       /* iDevBytes */
    W(54, 1);                                           /* iBands */
    p[56] = 0, p[57] = 1, p[58] = 1, p[59] = 1;         /* bPatScale, bULThick, bULOffset, bULShadow */
    if (keep_job) {
        memcpy(p + 62, job, 20);
    } else {
        W(62, 1), W(64, 9999), W(66, 1);                /* prJob: first and last page, copies */
        p[68] = 0;                                      /* bJDocLoop: bDraftLoop */
    }
    W(PX_PAPER, paper);
    W(PX_LANDSCAPE, landscape ? 1 : 0);
    #undef W
}

static uint8_t *print_rec(struct trapctx *t, Handle h)
{
    if (!h || !deref(h) || GetHandleSize(h) < TPRINT_SIZE)
        return NULL;
    return arg_ptr(t, deref(h), TPRINT_SIZE);
}

/* The paper a new record starts with: the Chooser's ("print.paper", 0.72). */
static int default_paper(void) { return !strcmp(settings_get("print.paper", "letter"), "a4") ? PAPER_A4 : PAPER_LETTER; }

static int px_paper(const uint8_t *p) { int v = p[PX_PAPER] << 8 | p[PX_PAPER + 1]; return v == PAPER_A4 ? PAPER_A4 : PAPER_LETTER; }
static bool px_landscape(const uint8_t *p) { return (p[PX_LANDSCAPE] << 8 | p[PX_LANDSCAPE + 1]) == 1; }

/* PrValidate: a record that is not this driver's becomes the default; true if it changed */
static bool print_validate(uint8_t *p)
{
    uint8_t want[TPRINT_SIZE];
    bool ours = (p[0] << 8 | p[1]) == PR_VERSION;
    memcpy(want, p, TPRINT_SIZE);
    print_fill(want, ours ? px_paper(p) : default_paper(), ours && px_landscape(p), ours);
    if (!memcmp(want, p, TPRINT_SIZE))
        return false;
    memcpy(p, want, TPRINT_SIZE);
    return true;
}

/* ---- the dialogs ---- */
static void radio(DialogPtr d, int16_t item, bool on)
{
    int16_t type;
    Handle h;
    Rect box;
    GetDialogItem(d, item, &type, &h, &box);
    if (h)
        SetControlValue(h, on ? 1 : 0);
}

/* Page Setup: 1 OK, 2 Cancel, 4 US Letter, 5 A4, 7 Portrait, 8 Landscape */
static bool style_dialog(uint8_t *p)
{
    DialogPtr d = GetNewDialog(DLOG_STYLE, 0, kFirstWindowOfClass);
    if (!d)
        return false;
    int paper = px_paper(p);
    bool land = px_landscape(p);
    int16_t item = 0;
    for (;;) {
        radio(d, 4, paper == PAPER_LETTER);
        radio(d, 5, paper == PAPER_A4);
        radio(d, 7, !land);
        radio(d, 8, land);
        ModalDialog(NULL, &item);
        if (item == 1 || item == 2)
            break;
        if (item == 4 || item == 5)
            paper = item == 4 ? PAPER_LETTER : PAPER_A4;
        if (item == 7 || item == 8)
            land = item == 8;
    }
    DisposeDialog(d);
    if (item != 1)
        return false;
    print_fill(p, paper, land, true);
    return true;
}

static int item_number(DialogPtr d, int16_t item)
{
    int16_t type;
    Handle h;
    Rect box;
    uint8_t s[256];
    GetDialogItem(d, item, &type, &h, &box);
    if (!h)
        return 0;
    GetDialogItemText(h, s);
    int v = 0;
    for (int i = 1; i <= s[0]; i++)
        if (s[i] >= '0' && s[i] <= '9' && v < 100000)
            v = v * 10 + (s[i] - '0');
    return v;
}

/* Print: 1 Print, 2 Cancel, 5 All, 6 From, 7 from, 8 "to", 9 to */
static bool job_dialog(uint8_t *p)
{
    DialogPtr d = GetNewDialog(DLOG_JOB, 0, kFirstWindowOfClass);
    if (!d)
        return false;
    bool all = true;
    int16_t item = 0;
    for (;;) {
        radio(d, 5, all);
        radio(d, 6, !all);
        ModalDialog(NULL, &item);
        if (item == 1 || item == 2)
            break;
        if (item == 5)
            all = true;
        if (item == 6 || item == 7 || item == 9)
            all = false;
    }
    int first = 1, last = 9999;
    if (!all) {
        first = item_number(d, 7);
        last = item_number(d, 9);
        if (first < 1) first = 1;
        if (last < 1 || last > 9999) last = 9999;
        if (last < first) last = first;
    }
    DisposeDialog(d);
    if (item != 1)
        return false;
    #define W(o, v) (p[o] = (uint8_t)((uint16_t)(v) >> 8), p[(o) + 1] = (uint8_t)(v))
    W(62, first), W(64, last), W(66, 1);
    p[68] = 0;                                          /* draft: no spooling */
    p[69] = 1;                                          /* fFromUsr */
    #undef W
    return true;
}

/* ---- documents and pages ---- */
static struct mac68k_print *print_state(struct mac68k_app *app)
{
    if (!app->print) {
        app->print = qd_alloc(sizeof *app->print);
        if (app->print)
            memset(app->print, 0, sizeof *app->print);
    }
    return app->print;
}

static void print_end_doc(struct mac68k_app *app)
{
    struct mac68k_print *pr = app->print;
    if (!pr)
        return;
    if (pr->in_page) {                                  /* a page never closed: drop it */
        uint8_t *buf;
        uint32_t len;
        if (pic_take(&buf, &len))
            qd_free(buf);
        pr->in_page = false;
    }
    pdf_free(pr->doc);
    pr->doc = NULL;
    if (pr->port) {
        uint32_t port = pr->port;
        if (qd_port() == port)
            SetPort(0);
        PixMapHandle pm = rd32(port + cpPortPixMap);
        if (pm && deref(pm))
            DisposePtr(rd32(deref(pm)));                /* its page-sized 1-bit pixels */
        CloseCPort(port);
        if (pr->our_port)
            DisposePtr(port);
    }
    pr->port = 0;
}

static void print_free(struct mac68k_app *app)
{
    if (!app->print)
        return;
    print_end_doc(app);
    qd_free(app->print);
    app->print = NULL;
}

/* the file's name: the front window's title, else the application's */
static void print_title(struct mac68k_app *app, char *out, size_t cap)
{
    uint8_t t[256];
    t[0] = 0;
    WindowPtr w = FrontWindow();
    if (w)
        GetWTitle(w, t);
    if (!t[0])
        memcpy(t, app->name, app->name[0] + 1u);
    size_t n = 0;
    for (int i = 1; i <= t[0] && n + 1 < cap; i++) {
        uint8_t c = t[i];
        out[n++] = c == '/' || c == ':' || c == '\\' || c < 0x20 || c >= 0x7f ? '-' : (char)c;
    }
    out[n] = 0;
    if (!n)
        memcpy(out, "Printout", 9);
}

static void print_open_doc(struct trapctx *t, uint32_t b, uint32_t *res)
{
    struct mac68k_app *app = t->app;
    Handle hp = rd32(b + 8);
    uint32_t given = rd32(b + 4);
    uint8_t *p = print_rec(t, hp);
    struct mac68k_print *pr = print_state(app);
    if (t->failed)
        return;
    if (!p || !pr) {
        wr16(LM_PrintErr, (uint16_t)(p ? memFullErr : paramErr));
        return;
    }
    print_validate(p);
    print_end_doc(app);                                 /* a document left open */
    paper_size(px_paper(p), px_landscape(p), &pr->paper_w, &pr->paper_h);
    pr->first = p[62] << 8 | p[63];
    pr->last = p[64] << 8 | p[65];
    pr->page = 0;
    print_title(app, pr->title, sizeof pr->title);
    pr->doc = pdf_new();
    uint32_t port = given && arg_ptr(t, given, TPRPORT_SIZE) ? given : NewPtrClear(TPRPORT_SIZE);
    if (t->failed)
        return;
    if (!pr->doc || !port) {
        pdf_free(pr->doc);
        pr->doc = NULL;
        wr16(LM_PrintErr, (uint16_t)memFullErr);
        return;
    }
    pr->our_port = port != given;
    pr->port = port;
    /* a colour port over a page-sized 1-bit PixMap: drawing between pages
     * lands there; drawing in a page is recorded */
    GrafPtr save = qd_port();
    OpenCPort(port);
    Rect page = { 0, 0, (int16_t)(pr->paper_h - 2 * MARGIN), (int16_t)(pr->paper_w - 2 * MARGIN) };
    PixMapHandle pm = NewPixMap1(page.right, page.bottom);
    if (pm) {
        DisposeHandle(rd32(port + cpPortPixMap));
        wr32(port + cpPortPixMap, pm);
    }
    put_rect(port + gpPortRect, &page);
    RectRgn(rd32(port + gpVisRgn), &page);
    wr8(port + 176, pr->our_port ? 1 : 0);              /* fOurPtr */
    wr8(port + 177, 1);                                 /* fOurBits */
    SetPort(port);                                      /* PrOpenDoc leaves the printing port current */
    (void)save;
    wr16(LM_PrintErr, noErr);
    *res = port;
}

static bool print_port_ok(struct trapctx *t, uint32_t port)
{
    struct mac68k_print *pr = t->app->print;
    if (!pr || !pr->doc || port != pr->port) {
        wr16(LM_PrintErr, (uint16_t)paramErr);
        return false;
    }
    return true;
}

static void print_open_page(struct trapctx *t, uint32_t b)
{
    uint32_t port = rd32(b + 4);
    if (!print_port_ok(t, port))
        return;
    struct mac68k_print *pr = t->app->print;
    if (pr->in_page)
        return;
    pr->page++;
    /* the port as new for each page (Imaging With QuickDraw 9-34) */
    SetPort(port);
    PenNormal();
    TextFont(0);
    TextFace(0);
    TextSize(0);
    TextMode(srcOr);
    ForeColor(blackColor);
    BackColor(whiteColor);
    Rect page;
    get_rect(port + gpPortRect, &page);
    ClipRect(&page);
    MoveTo(0, 0);
    if (!OpenPicture(&page)) {                          /* another picture is being recorded */
        wr16(LM_PrintErr, (uint16_t)iPrAbort);
        return;
    }
    pr->in_page = true;
}

static void print_close_page(struct trapctx *t, uint32_t b)
{
    uint32_t port = rd32(b);
    if (!print_port_ok(t, port))
        return;
    struct mac68k_print *pr = t->app->print;
    if (!pr->in_page)
        return;
    pr->in_page = false;
    GrafPtr save = qd_port();
    SetPort(port);
    uint8_t *buf = NULL;
    uint32_t len = 0;
    bool ok = pic_take(&buf, &len);
    SetPort(save);
    if (!ok) {
        wr16(LM_PrintErr, (uint16_t)memFullErr);
        return;
    }
    if (pr->page >= pr->first && pr->page <= pr->last &&
        !pdf_page(pr->doc, buf, len, pr->paper_w, pr->paper_h, MARGIN, MARGIN))
        wr16(LM_PrintErr, (uint16_t)memFullErr);
    qd_free(buf);
}

/* the file: Printouts/<title>.pdf, or <title> 2.pdf and so on */
static int print_write(struct mac68k_print *pr, const uint8_t *data, uint32_t len, char *path, size_t cap)
{
    char dir[64] = "/boot/Printouts";           /* or on the disk the Chooser names (0.72) */
    const char *vn = settings_get("print.volume", "");
    for (int i = 0; vn[0] && i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        if (v && v->writable && !strcmp(v->name, vn))
            ksnprintf(dir, sizeof dir, "/%s/Printouts", v->name);
    }
    vfs_mkdir(dir);
    for (int n = 1; n < 1000; n++) {
        if (n == 1)
            ksnprintf(path, cap, "%s/%s.pdf", dir, pr->title);
        else
            ksnprintf(path, cap, "%s/%s %d.pdf", dir, pr->title, n);
        struct vfs_dirent e;
        if (vfs_stat(path, &e) != 0)
            break;
    }
    int r = vfs_write_file(path, data, len);
    if (!r)
        vfs_set_finder_info(path, FOUR_CC('P', 'D', 'F', ' '), FOUR_CC('p', 'r', 'v', 'w'), 0);
    return r;
}

static void print_close_doc(struct trapctx *t, uint32_t b)
{
    uint32_t port = rd32(b);
    if (!print_port_ok(t, port))
        return;
    struct mac68k_print *pr = t->app->print;
    if (pr->in_page) {
        uint8_t *buf;
        uint32_t len;
        if (pic_take(&buf, &len))
            qd_free(buf);
        pr->in_page = false;
    }
    const uint8_t *data;
    uint32_t len;
    char path[200];
    if ((rd16(LM_PrintErr) == noErr || (int16_t)rd16(LM_PrintErr) == iPrAbort) && pdf_pages(pr->doc) > 0 &&
        (int16_t)rd16(LM_PrintErr) != iPrAbort) {
        if (!pdf_finish(pr->doc, pr->title, &data, &len)) {
            wr16(LM_PrintErr, (uint16_t)memFullErr);
        } else {
            int r = print_write(pr, data, len, path, sizeof path);
            if (r) {
                say("mac68k: printing to %s: %s", path, vfs_strerror(r));
                wr16(LM_PrintErr, (uint16_t)ioErr);
            } else {
                say("mac68k: printed %d page%s to %s", pdf_pages(pr->doc), pdf_pages(pr->doc) == 1 ? "" : "s", path);
            }
        }
    }
    print_end_doc(t->app);
}

/* PrGeneral's operations (Imaging With QuickDraw 9-58): the resolution and
 * the orientation can be asked; draft bits are accepted */
enum { getRslDataOp = 4, setRslOp = 5, draftBitsOp = 6, noDraftBitsOp = 7, getRotnOp = 8,
       opNotImpl = 2, noSuchRsl = 1 };

static void print_general(struct trapctx *t, uint32_t d)
{
    if (!d || !arg_ptr(t, d, 8))
        return;
    int16_t op = (int16_t)rd16(d);
    int16_t err = noErr;
    switch (op) {
    case getRslDataOp:                                  /* TGetRslBlk: 72 dpi, one resolution */
        if (!arg_ptr(t, d, 128))
            return;
        wr16(d + 4, 1);                                 /* iRgType */
        wr16(d + 6, 72), wr16(d + 8, 72);               /* xRslRg: min, max */
        wr16(d + 10, 72), wr16(d + 12, 72);             /* yRslRg */
        wr16(d + 14, 1);                                /* iRslRecCnt */
        wr16(d + 16, 72), wr16(d + 18, 72);             /* rgRslRec[0]: x, y */
        break;
    case setRslOp: {                                    /* TSetRslBlk: only 72 dpi */
        if (!arg_ptr(t, d, 16))
            return;
        int16_t x = (int16_t)rd16(d + 8), y = (int16_t)rd16(d + 10);
        if (x != 72 || y != 72)
            err = noSuchRsl;
        break;
    }
    case draftBitsOp: case noDraftBitsOp:
        break;
    case getRotnOp: {                                   /* TGetRotnBlk: fLandscape */
        if (!arg_ptr(t, d, 12))
            return;
        uint8_t *p = print_rec(t, rd32(d + 4));
        wr8(d + 8, p && px_landscape(p) ? 1 : 0);
        break;
    }
    default:
        err = opNotImpl;
    }
    wr16(d + 2, (uint16_t)err);                         /* iError */
    if (err)
        wr16(LM_PrintErr, (uint16_t)err);
}

static void sp_PrGlue(struct trapctx *t)
{
    ARGS;
    if (!ok_range(sp, 4)) {
        bad(t, "a stack pointer outside its memory");
        return;
    }
    uint32_t sel = rd32(sp);
    const struct seltrap *st = find_sel(0xA8FD, sel);
    if (!st) {
        t->failed = true;
        end_app(t->app, "it called the Print Manager routine $%08X, which Ninefold doesn't have", sel);
        return;
    }
    uint32_t b = sp + 4, res = 0;
    if (!ok_range(b, (uint32_t)st->argbytes + st->resbytes)) {
        bad(t, "a stack pointer outside its memory");
        return;
    }
    switch (sel >> 24) {
    case 0xBA: res = rd16(LM_PrintErr); break;          /* PrError */
    case 0xC0: wr16(LM_PrintErr, rd16(b)); break;       /* PrSetError */
    case 0xC8: case 0x80:                               /* PrOpen, PrDrvrOpen: the PDF printer is always there */
        wr16(LM_PrintErr, noErr);
        break;
    case 0xD0: case 0x88: break;                        /* PrClose, PrDrvrClose */
    case 0xA0: break;                                   /* PrCtlCall: no device to control */
    case 0x94: res = 0; break;                          /* PrDrvrDCE: no driver in the unit table */
    case 0x9A: res = 1; break;                          /* PrDrvrVers */
    case 0x20: case 0x52: {                             /* PrintDefault, PrValidate */
        uint8_t *p = print_rec(t, rd32(b));
        if (t->failed)
            return;
        if (!p)
            break;
        if (sel >> 24 == 0x20)
            print_fill(p, default_paper(), false, false);
        else
            res = print_validate(p) ? 0x100 : 0;
        break;
    }
    case 0x2A: case 0x32: {                             /* PrStlDialog, PrJobDialog */
        uint8_t *p = print_rec(t, rd32(b));
        if (t->failed || !p)
            break;
        print_validate(p);
        uint8_t copy[TPRINT_SIZE];
        memcpy(copy, p, sizeof copy);
        bool ok = sel >> 24 == 0x2A ? style_dialog(copy) : job_dialog(copy);
        p = print_rec(t, rd32(b));                      /* the heap may have moved while the dialog was up */
        if (ok && p)
            memcpy(p, copy, sizeof copy);
        res = ok ? 0x100 : 0;
        break;
    }
    case 0x3C: case 0x44:                               /* PrStlInit, PrJobInit: no dialog to extend */
        res = 0;
        break;
    case 0x4A: {                                        /* PrDlgMain: the standard Print dialog, without the
                                                           application's additions */
        uint8_t *p = print_rec(t, rd32(b + 4));
        if (t->failed || !p)
            break;
        print_validate(p);
        uint8_t copy[TPRINT_SIZE];
        memcpy(copy, p, sizeof copy);
        bool ok = job_dialog(copy);
        p = print_rec(t, rd32(b + 4));
        if (ok && p)
            memcpy(p, copy, sizeof copy);
        res = ok ? 0x100 : 0;
        break;
    }
    case 0x58: {                                        /* PrJobMerge: the job from src into dst */
        uint8_t *src = print_rec(t, rd32(b + 4)), *dst = print_rec(t, rd32(b));
        if (src && dst) {
            print_validate(dst);
            memcpy(dst + 62, src + 62, 20);
        }
        break;
    }
    case 0x04: print_open_doc(t, b, &res); break;       /* PrOpenDoc */
    case 0x10: print_open_page(t, b); break;            /* PrOpenPage */
    case 0x18: print_close_page(t, b); break;           /* PrClosePage */
    case 0x08: print_close_doc(t, b); break;            /* PrCloseDoc */
    case 0x60: {                                        /* PrPicFile: drafts are already printed */
        uint32_t status = rd32(b);
        if (status && arg_ptr(t, status, 26))
            memset(G(status), 0, 26);
        break;
    }
    case 0x70: print_general(t, rd32(b)); break;        /* PrGeneral */
    }
    if (!t->failed)
        put_res(t, b + st->argbytes, st->resbytes, res);
}
