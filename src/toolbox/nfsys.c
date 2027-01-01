/* Ninefold's own calls for its newer programs: see nfsys.h. Original code. */
#include "trophies.h"
#include "toolbox/nfsys.h"
#include "toolbox/agenda.h"
#include "toolbox/memory.h"
#include "toolbox/nfaevents.h"
#include "toolbox/print.h"
#include "toolbox/printout.h"
#include "toolbox/process.h"
#include "toolbox/toolbox.h"
#include "gfx/bmp.h"
#include "gfx/gif.h"
#include "gfx/image.h"
#include "gfx/jpeg.h"
#include "gfx/png.h"
#include "gfx/svg.h"
#include "gfx/webp.h"
#include "ui/wm.h"
#include "board.h"
#include "clock.h"
#include "errors.h"
#include "heap.h"
#include "gamepad.h"
#include "kprintf.h"
#include "mbox.h"
#include "net.h"
#include "percpu.h"
#include "pmm.h"
#include "sched.h"
#include "rng.h"
#include "secure.h"
#include "settings.h"
#include "timer.h"
#include "version.h"
#include "vfs.h"

/* ---- picture files ---- */
enum { MAX_PICS = 400, MAX_FILE = 48 * 1024 * 1024, MAX_ALL = 192 * 1024 * 1024 };   /* MAX_ALL: bytes of pixels, everyone's */
static uint32_t came;                   /* programs that opened with the computer: a bit for each process */
static struct {
    bool used;
    int owner, w, h;
    uint32_t *px;                       /* a still picture's */
    uint8_t *file;                      /* a GIF's, a WebP's, an SVG's */
    uint32_t len;
    struct gif *gif;
    struct webp *webp;
    bool svg;                           /* drawn afresh at each size it is shown */
    uint32_t *shown;                    /* at the size it is shown, as it goes on the screen */
    int sw, sh, sframe;
    uint32_t clear;                     /* the most clear a pixel of shown is, 0-255 */
} pics[MAX_PICS];

static int64_t pixel_bytes(void)
{
    int64_t n = 0;
    for (int i = 0; i < MAX_PICS; i++)
        if (pics[i].used)
            n += (int64_t)pics[i].w * pics[i].h * 4 + (pics[i].shown ? (int64_t)pics[i].sw * pics[i].sh * 4 : 0);
    return n;
}

static void drop(int i)
{
    gif_close(pics[i].gif);
    webp_close(pics[i].webp);
    kfree(pics[i].file);
    kfree(pics[i].px);
    kfree(pics[i].shown);
    memset(&pics[i], 0, sizeof pics[i]);
}

static bool busy_of[MAX_PROCESSES];

void NFSetBusy(bool on)
{
    int p = proc_current();
    if (p >= 0 && p < MAX_PROCESSES)
        busy_of[p] = on;
}

bool nfsys_front_busy(void)
{
    int p = proc_front();
    return p >= 0 && p < MAX_PROCESSES && busy_of[p];
}

/* ---- printing ---- */
static struct pdf_doc *print_doc;
static int print_owner, print_w, print_h;

static void print_drop(void)
{
    if (print_doc)
        pdf_free(print_doc);
    print_doc = NULL;
}
OSErr NFPrintOpen(int16_t paperW, int16_t paperH)
{
    if (paperW < 72 || paperH < 72)
        return paramErr;
    if (print_doc && print_owner != proc_current())
        return fBsyErr;
    print_drop();
    print_doc = pdf_new();
    print_owner = proc_current();
    print_w = paperW, print_h = paperH;
    return print_doc ? noErr : memFullErr;
}
OSErr NFPrintPage(PicHandle page)
{
    if (!print_doc || print_owner != proc_current() || !page)
        return paramErr;
    uint32_t n = (uint32_t)GetHandleSize(page);
    return n > 10 && pdf_page(print_doc, Gn(deref(page), n), n, print_w, print_h, 0, 0) ? noErr : memFullErr;
}
OSErr NFPrintClose(const uint8_t *title, uint8_t *fileName)
{
    const uint8_t *data;
    uint32_t len;
    char t[28], path[200];
    OSErr e = noErr;
    if (!print_doc || print_owner != proc_current())
        return paramErr;
    if (title) {
        int n = 0;
        while (n < title[0] && n < (int)sizeof t - 1) {
            char c = (char)title[n + 1];
            t[n++] = (uint8_t)c < 32 || (uint8_t)c > 126 || c == '/' || c == ':' || c == '\\' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ? '-' : c;
        }
        t[n] = 0;
        if (!pdf_finish(print_doc, t, &data, &len))
            e = memFullErr;
        else if (print_write(n ? t : "Untitled", data, len, path, sizeof path))
            e = ioErr;
        if (!e && fileName) {
            const char *f = path;
            for (const char *p = path; *p; p++)
                if (*p == '/')
                    f = p + 1;
            int k = MIN((int)strlen(f), 63);
            fileName[0] = (uint8_t)k;
            memcpy(fileName + 1, f, (size_t)k);
        }
    }
    print_drop();
    return e;
}

void NFPrinter(char name[64]) { ksnprintf(name, 64, "%s", print_to_printer() ? settings_get("print.name", "") : ""); }
void NFSetPrinter(const char *name)
{
    settings_set("print.to", name[0] ? "printer" : "pdf");
    if (name[0])
        settings_set("print.name", name);
    settings_save();
}
OSErr NFPrintFile(const FSSpec *spec)
{
    char from[256], to[256];
    OSErr e = NFSpecToPath(spec, from, sizeof from);
    if (e)
        return e;
    const char *name = from;
    for (const char *p = from; *p; p++)
        if (*p == '/')
            name = p + 1;
    vfs_mkdir(PRINT_QUEUE);
    struct vfs_dirent there;
    ksnprintf(to, sizeof to, PRINT_QUEUE "/%s", name);
    for (int i = 2; i < 100 && !vfs_stat(to, &there); i++)
        ksnprintf(to, sizeof to, PRINT_QUEUE "/%d %s", i, name);
    const char *leaf = to + sizeof PRINT_QUEUE;
    int r = vfs_copy(from, PRINT_QUEUE, leaf, NULL, 0, NULL, NULL);
    if (r)
        return r == E_NOSPC ? dskFulErr : ioErr;
    vfs_set_finder_info(to, FOUR_CC('P', 'J', 'o', 'b'), FOUR_CC('N', 'f', 'P', 'r'), 0);
    proc_request_open(to);
    return noErr;
}

static struct nf_playing playing;
const struct nf_playing *nf_playing(void) { return &playing; }
void nfsys_owner_ended(int process)
{
    if (playing.owner == process)
        memset(&playing, 0, sizeof playing);
    if (print_doc && print_owner == process)
        print_drop();
    if (process >= 0 && process < MAX_PROCESSES)
        busy_of[process] = false, came &= ~(1u << process);
    for (int i = 0; i < MAX_PICS; i++)
        if (pics[i].used && pics[i].owner == process)
            drop(i);
}

static int pic_of(int32_t ref) { return ref >= 1 && ref <= MAX_PICS && pics[ref - 1].used ? (int)ref - 1 : -1; }

/* d: the file's bytes, kmalloc'd; taken over whatever happens. */
static int32_t open_picture(uint8_t *d, uint32_t len, NFPictureInfo *info)
{
    int i = 0, r;
    while (i < MAX_PICS && pics[i].used)
        i++;
    if (i == MAX_PICS || pixel_bytes() > MAX_ALL) {
        kfree(d);
        return i == MAX_PICS ? tmfoErr : memFullErr;
    }
    memset(info, 0, sizeof *info);
    info->frames = 1;
    if (gif_is_gif(d, len)) {
        struct gif *g = gif_open(d, len);
        if (!g) {
            kfree(d);
            return paramErr;
        }
        int n;
        pics[i].gif = g;
        pics[i].file = d;
        gif_size(g, &pics[i].w, &pics[i].h, &n);
        info->frames = (int16_t)n;
        info->format = 4;
    } else if (webp_is_webp(d, len)) {
        struct webp *g = webp_open(d, len);
        int n;
        if (!g || !webp_frame(g, 0)) {
            webp_close(g);
            kfree(d);
            return paramErr;
        }
        pics[i].webp = g;
        pics[i].file = d;
        webp_size(g, &pics[i].w, &pics[i].h, &n);
        info->frames = (int16_t)n;
        info->format = 5;
    } else if (svg_is_svg(d, len)) {
        pics[i].svg = true;
        pics[i].file = d;
        pics[i].len = len;
        svg_size(d, len, &pics[i].w, &pics[i].h);
        info->format = 6;
    } else {
        info->format = jpeg_is_jpeg(d, len) ? 2 : png_is_png(d, len) ? 3 : 1;
        r = png_is_png(d, len) ? png_decode_clear(d, len, &pics[i].px, &pics[i].w, &pics[i].h)
                               : image_decode(d, len, &pics[i].px, &pics[i].w, &pics[i].h);
        kfree(d);
        if (r) {
            pics[i].px = NULL;
            return r == E_NOMEM ? memFullErr : paramErr;
        }
    }
    pics[i].used = true;
    pics[i].owner = proc_current();
    info->width = pics[i].w;
    info->height = pics[i].h;
    return i + 1;
}

int32_t NFOpenPicture(const FSSpec *spec, NFPictureInfo *info)
{
    char path[300];
    uint8_t *d;
    uint32_t len;
    OSErr e = NFSpecToPath(spec, path, sizeof path);
    if (e)
        return e;
    int r = vfs_read_file(path, (void **)&d, &len, MAX_FILE);
    if (r)
        return r == E_NOMEM ? memFullErr : r == E_NOENT ? fnfErr : ioErr;
    return open_picture(d, len, info);
}

int32_t NFOpenPictureData(const void *data, int32_t len, NFPictureInfo *info)
{
    if (!data || len < 8 || len > MAX_FILE)
        return paramErr;
    uint8_t *d = kmalloc((size_t)len);
    if (!d)
        return memFullErr;
    memcpy(d, data, (size_t)len);
    return open_picture(d, (uint32_t)len, info);
}

static OSErr copy_picture(int32_t ref, int16_t frame, int16_t turn, int32_t x, int32_t y, int32_t w, int32_t h,
                          uint32_t *to, int32_t row, int32_t toW, int32_t toH, uint32_t *most);

static OSErr draw_svg(int i)
{
    uint32_t *px = pics[i].shown;
    if (!svg_draw(pics[i].file, pics[i].len, pics[i].sw, pics[i].sh, px))
        return memFullErr;
    pics[i].clear = 0;
    for (int64_t k = 0; k < (int64_t)pics[i].sw * pics[i].sh; k++) {
        pics[i].clear = MAX(pics[i].clear, px[k] >> 24);
        px[k] = __builtin_bswap32(px[k]);
    }
    return noErr;
}

static OSErr show_picture(int32_t ref, int16_t frame, int32_t showW, int32_t showH, int32_t x, int32_t y, int32_t w, int32_t h,
                          uint32_t *to, int32_t row, bool over)
{
    int i = pic_of(ref);
    if (i < 0 || showW < 1 || showH < 1 || showW > 4096 || showH > 20000 || x < 0 || y < 0 || w < 1 || h < 1 || x + w > showW || y + h > showH)
        return paramErr;
    if (!pics[i].shown || pics[i].sw != showW || pics[i].sh != showH || ((pics[i].gif || pics[i].webp) && pics[i].sframe != frame)) {
        if (!pics[i].shown || pics[i].sw != showW || pics[i].sh != showH) {
            kfree(pics[i].shown);
            pics[i].shown = pixel_bytes() + (int64_t)showW * showH * 4 > MAX_ALL ? NULL : kmalloc((size_t)showW * (size_t)showH * 4);
            pics[i].sw = showW;
            pics[i].sh = showH;
            if (!pics[i].shown)
                return memFullErr;
        }
        OSErr e = pics[i].svg ? draw_svg(i) : copy_picture(ref, frame, 0, 0, 0, pics[i].w, pics[i].h, pics[i].shown, showW, showW, showH, &pics[i].clear);
        if (e)
            return e;
        pics[i].sframe = frame;
    }
    for (int v = 0; v < h; v++) {
        const uint32_t *s = pics[i].shown + (int64_t)(y + v) * showW + x;
        uint32_t *d = to + (int64_t)v * row;
        if (!pics[i].clear) {
            memcpy(d, s, (size_t)w * 4);
            continue;
        }
        for (int u = 0; u < w; u++) {           /* bytes: how clear, red, green, blue */
            uint32_t k = s[u] & 0xff, c = s[u] >> 8, b = over ? d[u] >> 8 : 0xffffff;
            if (k) {                            /* (the colour has the white it was laid on in it) */
                uint32_t out = 0;
                for (int sh = 0; sh < 24; sh += 8) {
                    uint32_t ch = c >> sh & 255, less = k * (255 - (b >> sh & 255)) / 255;
                    out |= (ch > less ? ch - less : 0) << sh;
                }
                c = out;
            }
            d[u] = c << 8;
        }
    }
    return noErr;
}

OSErr NFShowPicture(int32_t ref, int16_t frame, int32_t showW, int32_t showH, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t *to, int32_t row)
{
    return show_picture(ref, frame, showW, showH, x, y, w, h, to, row, false);
}

OSErr NFShowPictureOver(int32_t ref, int16_t frame, int32_t showW, int32_t showH, int32_t x, int32_t y, int32_t w, int32_t h,
                        uint32_t *to, int32_t row)
{
    return show_picture(ref, frame, showW, showH, x, y, w, h, to, row, true);
}

bool NFPictureIsClear(int32_t ref)
{
    int i = pic_of(ref);
    return i >= 0 && pics[i].clear;
}

void NFClosePicture(int32_t ref)
{
    int i = pic_of(ref);
    if (i >= 0)
        drop(i);
}

int16_t NFPictureDelay(int32_t ref, int16_t frame)
{
    int i = pic_of(ref);
    return i < 0 ? 0 : pics[i].gif ? (int16_t)MIN(gif_delay(pics[i].gif, frame), 32767) : pics[i].webp ? (int16_t)MIN(webp_delay(pics[i].webp, frame), 32767) : 0;
}

OSErr NFCopyPicture(int32_t ref, int16_t frame, int16_t turn, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t *to, int32_t row, int32_t toW, int32_t toH)
{
    return copy_picture(ref, frame, turn, x, y, w, h, to, row, toW, toH, NULL);
}

/* most: NULL, or how clear each pixel is goes in its first byte, and the
 * most there is in *most */
static OSErr copy_picture(int32_t ref, int16_t frame, int16_t turn, int32_t x, int32_t y, int32_t w, int32_t h,
                          uint32_t *to, int32_t row, int32_t toW, int32_t toH, uint32_t *most)
{
    int i = pic_of(ref);
    if (i < 0 || toW < 1 || toH < 1 || w < 1 || h < 1)
        return paramErr;
    int pw = pics[i].w, ph = pics[i].h;
    if (pics[i].svg && !pics[i].px) {           /* drawn once, as big as it says it is */
        pics[i].px = kmalloc((size_t)pw * (size_t)ph * 4);
        if (!pics[i].px)
            return memFullErr;
        svg_draw(pics[i].file, pics[i].len, pw, ph, pics[i].px);
    }
    const uint32_t *px = pics[i].gif ? gif_frame(pics[i].gif, frame) : pics[i].webp ? webp_frame(pics[i].webp, frame) : pics[i].px;
    if (!px)
        return memFullErr;
    turn &= 3;
    int tw = turn & 1 ? ph : pw, th = turn & 1 ? pw : ph;
    if (x < 0 || y < 0 || x + w > tw || y + h > th)
        return paramErr;
    /* smaller: the average of the pixels each one covers (at most 4 x 4 of
     * them, spread out); bigger: whole pixels */
    int64_t sx = ((int64_t)w << 16) / toW, sy = ((int64_t)h << 16) / toH;
    int nx = sx <= 0x10000 ? 1 : (int)MIN((sx + 0xffff) >> 16, 4), ny = sy <= 0x10000 ? 1 : (int)MIN((sy + 0xffff) >> 16, 4);
    uint32_t n = (uint32_t)(nx * ny);
    if (most)
        *most = 0;
    for (int v = 0; v < toH; v++)
        for (int u = 0; u < toW; u++) {
            uint32_t r = 0, g = 0, b = 0, k0 = 0;
            for (int j = 0; j < ny; j++) {
                int ty = y + (int)((v * sy + sy * (2 * j + 1) / (2 * ny)) >> 16);
                for (int k = 0; k < nx; k++) {
                    int tx = x + (int)((u * sx + sx * (2 * k + 1) / (2 * nx)) >> 16);
                    uint32_t c;
                    switch (turn) {
                    case 0:  c = px[(int64_t)ty * pw + tx]; break;
                    case 1:  c = px[(int64_t)(ph - 1 - tx) * pw + ty]; break;
                    case 2:  c = px[(int64_t)(ph - 1 - ty) * pw + pw - 1 - tx]; break;
                    default: c = px[(int64_t)tx * pw + pw - 1 - ty]; break;
                    }
                    r += c >> 16 & 255;
                    g += c >> 8 & 255;
                    b += c & 255;
                    k0 += c >> 24;
                }
            }
            k0 = most ? k0 / n : 0;
            if (k0)
                *most = MAX(*most, k0);
            to[(int64_t)v * row + u] = __builtin_bswap32(k0 << 24 | (r / n) << 16 | (g / n) << 8 | b / n);
        }
    return noErr;
}

static int pack(const uint32_t *px, int32_t row, int32_t w, int32_t h, uint8_t **file, uint32_t *len)
{
    uint32_t *rgb = kmalloc((size_t)w * (size_t)h * 4);
    if (!rgb)
        return -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            rgb[y * w + x] = __builtin_bswap32(px[y * row + x]) & 0xffffff;
    int r = png_encode(rgb, w, h, w, file, len);
    kfree(rgb);
    return r;
}
Handle NFPackPicture(const uint32_t *px, int32_t row, int32_t w, int32_t h)
{
    uint8_t *file;
    uint32_t len;
    if (!px || w < 1 || h < 1 || w > 4096 || h > 4096 || row < w || pack(px, row, w, h, &file, &len))
        return 0;
    Handle to = NewHandle((Size)len);
    if (to)
        memcpy(Gn(deref(to), len), file, len);
    kfree(file);
    return to;
}
OSErr NFSavePicture(const FSSpec *spec, OSType creator, const uint32_t *px, int32_t row, int32_t w, int32_t h)
{
    if (!spec || !px || w < 1 || h < 1 || w > 4096 || h > 4096 || row < w)
        return paramErr;
    uint32_t len;
    uint8_t *file;
    if (pack(px, row, w, h, &file, &len))
        return memFullErr;
    int16_t ref;
    int32_t n = (int32_t)len;
    OSErr e = FSpCreate(spec, creator, 0x504e4766 /* 'PNGf' */, 0);
    if (!e || e == dupFNErr)
        e = FSpOpenDF(spec, fsRdWrPerm, &ref);
    if (!e) {
        e = FSWrite(ref, &n, file);
        if (!e)
            e = SetEOF(ref, (int32_t)len);
        FSClose(ref);
    }
    kfree(file);
    return e;
}

OSErr NFUseAsDesktopPicture(const FSSpec *spec)
{
    char path[300];
    const char *msg;
    OSErr e = NFSpecToPath(spec, path, sizeof path);
    if (e)
        return e;
    return appearance_set_picture(path, &msg) ? noErr : ioErr;
}

/* ---- what the computer is doing ---- */
void NFGetSystemStats(NFSystemStats *s)
{
    static uint64_t asked;
    static int16_t celsius;
    static int32_t mhz;
    memset(s, 0, sizeof *s);
    s->cores = (int16_t)cpus_online();
    for (int i = 0; i < MIN(MAX_CPUS, 4); i++)
        s->load[i] = cpus[i].online ? (int16_t)cpus[i].load_pct : 0;
    if (!asked || timer_us() - asked > 1000000) {       /* the firmware is slow to ask */
        asked = timer_us();
        uint32_t id = 0, v = 0;
        celsius = mbox_tag(TAG_GET_TEMPERATURE, &id, &v, 1) ? (int16_t)(v / 100) : 0;
        id = CLOCK_ARM;
        v = 0;
        mhz = mbox_tag(TAG_GET_CLOCK_RATE, &id, &v, 1) ? (int32_t)(v / 1000000) : 0;
    }
    s->celsius = celsius;
    s->clockMHz = mhz;
    s->memoryKB = (uint32_t)(pmm_total_pages() * 4);
    s->memoryFreeKB = (uint32_t)(pmm_free_pages() * 4);
    s->zoneKB = (SYSTEM_ZONE_END - SYSTEM_ZONE_START) / 1024;
    s->zoneFreeKB = s->zoneKB - (uint32_t)zone_used(SystemZone()) / 1024;
    net_traffic(&s->received, &s->sent);
    s->seconds = (uint32_t)(timer_us() / 1000000);
}

int16_t NFGetTasks(NFTaskStats *t, int16_t max)
{
    int n = 0;
    for (int p = 0; p < MAX_PROCESSES && n < max; p++) {
        uint32_t given = 0, used = 0;
        if (p && !proc_memory(p, &given, &used))
            continue;
        memset(&t[n], 0, sizeof t[n]);
        ksnprintf(t[n].name, sizeof t[n].name, "%s", p ? proc_name(p) : "Finder");
        t[n].application = true;
        t[n].process = (int16_t)p;
        t[n].milliseconds = (uint32_t)(proc_time(p) / 1000);
        t[n].memoryKB = given / 1024;
        n++;
    }
    static struct thread snap[MAX_THREADS];
    int k = thread_snapshot(snap, MAX_THREADS);
    for (int i = 0; i < k && n < max; i++) {
        if (snap[i].id == thread_current()->id)
            continue;                                   /* the desktop thread: the applications above */
        memset(&t[n], 0, sizeof t[n]);
        ksnprintf(t[n].name, sizeof t[n].name, "%s", snap[i].name);
        t[n].milliseconds = (uint32_t)(snap[i].run_ticks * 1000 / HZ);
        n++;
    }
    return (int16_t)n;
}

void NFBringToFront(int16_t p)
{
    if (p == 0 || (p > 0 && p < MAX_PROCESSES && proc_name(p)))
        proc_bring_front(p);
}

OSErr NFAskToQuit(int16_t p)
{
    return p > 0 && p < MAX_PROCESSES && proc_name(p) && proc_ask_quit(p) ? noErr : procNotFound;
}

OSErr NFMyFile(FSSpec *spec)
{
    const char *path = proc_path(proc_current());
    return path && *path ? NFPathToSpec(path, spec) : fnfErr;
}
void (*nf_post_hook)(int letters);              /* desktop.c */
void NFPostArrived(int16_t letters)
{
    if (nf_post_hook && letters > 0)
        nf_post_hook(letters);
}
void NFRumble(int16_t strong, int16_t weak, int16_t ms) { gamepad_rumble(strong, weak, ms); }
bool NFTrophy(const char *game, int16_t n, const char *title) { return game && title && toast_trophy(game, n, title); }
int16_t NFScore(const char *game, int32_t value, bool lowest) { return (int16_t)(game ? toast_score(game, value, lowest) : 0); }
bool NFFromGamesRoom(void) { return proc_opened_by(proc_current(), "Games Room"); }
void NFTell(const char *title, const char *words)
{
    toast_say(title ? title : "", words ? words : "");
}
bool NFRandomBytes(void *to, int32_t n) { return to && n > 0 && rng_bytes(to, (size_t)n); }

static struct { char who[32]; uint8_t note[512]; int32_t n; uint64_t until; } left;
static void note_playing(const char *s, int32_t n)
{
    if (n > 0 && s[0] == '\r' && playing.owner != proc_current())
        return;                         /* another one is playing by now */
    char *to = playing.title;
    int k = 0;
    memset(&playing, 0, sizeof playing);      /* (Mac Roman, as the widget draws) */
    playing.owner = proc_current();
    for (int32_t i = 0; i < n && s[i]; i++)
        if (s[i] == '\r' && to == playing.title)
            to = playing.by, k = 0;
        else if (k < (int)sizeof playing.title - 1)
            to[k++] = (uint8_t)s[i] < 32 ? ' ' : s[i];
}
bool NFLeaveFor(const char *program, const void *note, int32_t n)
{
    if (!program || !note || n < 1 || n > (int32_t)sizeof left.note)
        return false;
    if (!strcmp(program, "*Playing")) {
        note_playing(note, n);
        return true;
    }
    ksnprintf(left.who, sizeof left.who, "%s", program);
    memcpy(left.note, note, (size_t)n);
    left.n = n;
    left.until = timer_us() + 120000000;
    return true;
}
int32_t NFTakeLeft(void *to, int32_t cap)
{
    const char *me = proc_name(proc_current());
    int32_t n = left.n;
    if (!n || !me || strcmp(me, left.who) || (to && cap < n))
        return 0;
    if (!to)                            /* only asking */
        return n;
    bool late = timer_us() > left.until;
    if (!late)
        memcpy(to, left.note, (size_t)n);
    memset(&left, 0, sizeof left);
    return late ? 0 : n;
}

/* The programs that open with the computer: their names on the card, with | between. */
#define STARTERS "startup.programs"
static int starter_at(const char *list, const char *path)       /* where it is, or -1 */
{
    for (int i = 0; list[i];) {
        int k = 0;
        while (path[k] && list[i + k] == path[k])
            k++;
        if (!path[k] && (!list[i + k] || list[i + k] == '|'))
            return i;
        while (list[i] && list[i] != '|')
            i++;
        i += list[i] == '|';
    }
    return -1;
}
bool NFStartsWithComputer(void)
{
    const char *p = proc_path(proc_current());
    return p && *p && starter_at(settings_get(STARTERS, ""), p) >= 0;
}
OSErr NFStartWithComputer(bool on)
{
    const char *p = proc_path(proc_current()), *was = settings_get(STARTERS, "");
    char list[700];
    if (!p || !*p)
        return fnfErr;
    int at = starter_at(was, p), n = (int)strlen(was), k = (int)strlen(p);
    if (on == (at >= 0))
        return noErr;
    if (n + k + 2 > (int)sizeof list)
        return dskFulErr;
    if (on) {
        ksnprintf(list, sizeof list, "%s%s%s", was, n ? "|" : "", p);
    } else {
        memcpy(list, was, (size_t)n + 1);
        int end = at + k + (list[at + k] == '|');
        memmove(list + at, list + end, (size_t)(n - end) + 1);
        int m = (int)strlen(list);
        if (m && list[m - 1] == '|')
            list[m - 1] = 0;
    }
    settings_set(STARTERS, list);
    return settings_save() ? ioErr : noErr;
}
void nfsys_start_programs(void)
{
    const char *s = settings_get(STARTERS, "");
    for (int i = 0; s[i];) {
        char path[256];
        int n = 0;
        while (s[i] && s[i] != '|') {
            if (n < (int)sizeof path - 1)
                path[n++] = s[i];
            i++;
        }
        i += s[i] == '|';
        path[n] = 0;
        if (!n || proc_running(path) || proc_launch(path, NULL, 0))
            continue;
        for (int p = 1; p < MAX_PROCESSES; p++)
            if (proc_path(p) && !strcmp(proc_path(p), path))
                came |= 1u << p;
    }
}
bool NFCameWithComputer(void) { return came >> proc_current() & 1; }
void NFHide(void) { proc_hide(proc_current()); }
bool NFSticks(int16_t stick[4]) { return gamepad_sticks(stick); }
int16_t NFLastInput(void) { return (int16_t)gamepad_last(); }
bool nf_restart_wanted;
void NFRestart(void) { nf_restart_wanted = true; }
void NFSystemVersion(char version[16]) { ksnprintf(version, 16, "%s", NINEFOLD_VERSION); }
OSErr NFForceQuit(int16_t p) { return proc_force_quit(p) ? noErr : procNotFound; }
bool NFNotResponding(int16_t p) { return proc_hung(p); }

/* ---- reminders ---- */
struct reminder { struct agenda_event e; uint32_t upto; };     /* upto: looked at up to this time */
static struct reminder *rem;
static int nrem;
static bool stale = true;

void NFRemindersChanged(void) { stale = true; }

static uint32_t looked;                 /* when reminders were last looked for: a changed calendar goes on from there */
static void read_calendar(uint32_t now)
{
    static uint64_t next_try;
    if (timer_us() < next_try)
        return;
    uint8_t *d;
    uint32_t len;
    int r = vfs_read_file("/boot/ninefold/Preferences/Calendar", (void **)&d, &len, 256 * 1024);
    if (r && timer_us() < 60000000) {           /* the card may not be there yet */
        next_try = timer_us() + 3000000;
        return;
    }
    stale = false;
    kfree(rem);
    rem = NULL;
    nrem = 0;
    if (r)
        return;
    int lines = 1;
    for (uint32_t i = 0; i < len; i++)
        lines += d[i] == '\n' || d[i] == '\r';
    struct agenda_event *all = kmalloc((size_t)lines * sizeof *all);
    int n = all ? ag_read((const char *)d, len, all, lines) : 0;
    kfree(d);
    rem = n ? kmalloc((size_t)n * sizeof *rem) : NULL;
    for (int i = 0; rem && i < n; i++)
        if (all[i].remind >= 0)
            rem[nrem++] = (struct reminder){ all[i], looked && looked <= now ? looked : now - 60 };
    kfree(all);
}

bool reminders_due(char *text, int cap)
{
    uint32_t now = clock_now();
    if (stale)
        read_calendar(now);
    if (now > looked || looked - now > 60)
        looked = now;
    for (int i = 0; i < nrem; i++) {
        struct reminder *r = &rem[i];
        if (now < r->upto || now - r->upto > 86400)     /* the clock was set */
            r->upto = now - 1;
        uint32_t t = ag_due(&r->e, r->upto, now);
        if (!t) {
            r->upto = now;
            continue;
        }
        r->upto = t;
        int m = r->e.minute, h = m / 60;
        char at[32] = "Today";
        if (m >= 0 && clock_24h())
            ksnprintf(at, sizeof at, "%d:%02d", h, m % 60);
        else if (m >= 0)
            ksnprintf(at, sizeof at, "%d:%02d %s", (h + 11) % 12 + 1, m % 60, h < 12 ? "AM" : "PM");
        ksnprintf(text, (size_t)cap, "%s%s: %s", at, r->e.remind >= 1440 ? " tomorrow" : "", r->e.text);
        return true;
    }
    return false;
}

bool NFClock24(void) { return clock_24h(); }
uint32_t NFClockNow(void) { return clock_now(); }
int64_t NFClockUTC(void) { return secure_utc(); }
