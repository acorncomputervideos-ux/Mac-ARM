/* Ninefold's own calls for its newer programs: see nfsys.h. Original code. */
#include "toolbox/nfsys.h"
#include "toolbox/agenda.h"
#include "toolbox/memory.h"
#include "toolbox/nfaevents.h"
#include "toolbox/process.h"
#include "toolbox/toolbox.h"
#include "gfx/bmp.h"
#include "gfx/gif.h"
#include "gfx/image.h"
#include "gfx/jpeg.h"
#include "gfx/png.h"
#include "ui/wm.h"
#include "board.h"
#include "clock.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "mbox.h"
#include "net.h"
#include "percpu.h"
#include "pmm.h"
#include "sched.h"
#include "timer.h"
#include "vfs.h"

/* ---- picture files ---- */
enum { MAX_PICS = 400, MAX_FILE = 48 * 1024 * 1024, MAX_ALL = 192 * 1024 * 1024 };   /* MAX_ALL: bytes of pixels, everyone's */
static struct {
    bool used;
    int owner, w, h;
    uint32_t *px;                       /* a still picture's */
    uint8_t *file;                      /* a GIF's */
    struct gif *gif;
    uint32_t *shown;                    /* at the size it is shown, as it goes on the screen */
    int sw, sh, sframe;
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
    kfree(pics[i].file);
    kfree(pics[i].px);
    kfree(pics[i].shown);
    memset(&pics[i], 0, sizeof pics[i]);
}

void nfsys_owner_ended(int process)
{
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
    } else {
        info->format = jpeg_is_jpeg(d, len) ? 2 : png_is_png(d, len) ? 3 : 1;
        r = image_decode(d, len, &pics[i].px, &pics[i].w, &pics[i].h);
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

OSErr NFShowPicture(int32_t ref, int16_t frame, int32_t showW, int32_t showH, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t *to, int32_t row)
{
    int i = pic_of(ref);
    if (i < 0 || showW < 1 || showH < 1 || showW > 4096 || showH > 20000 || x < 0 || y < 0 || w < 1 || h < 1 || x + w > showW || y + h > showH)
        return paramErr;
    if (!pics[i].shown || pics[i].sw != showW || pics[i].sh != showH || (pics[i].gif && pics[i].sframe != frame)) {
        if (!pics[i].shown || pics[i].sw != showW || pics[i].sh != showH) {
            kfree(pics[i].shown);
            pics[i].shown = pixel_bytes() + (int64_t)showW * showH * 4 > MAX_ALL ? NULL : kmalloc((size_t)showW * (size_t)showH * 4);
            pics[i].sw = showW;
            pics[i].sh = showH;
            if (!pics[i].shown)
                return memFullErr;
        }
        OSErr e = NFCopyPicture(ref, frame, 0, 0, 0, pics[i].w, pics[i].h, pics[i].shown, showW, showW, showH);
        if (e)
            return e;
        pics[i].sframe = frame;
    }
    for (int v = 0; v < h; v++)
        memcpy(to + (int64_t)v * row, pics[i].shown + (int64_t)(y + v) * showW + x, (size_t)w * 4);
    return noErr;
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
    return i >= 0 && pics[i].gif ? (int16_t)MIN(gif_delay(pics[i].gif, frame), 32767) : 0;
}

OSErr NFCopyPicture(int32_t ref, int16_t frame, int16_t turn, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t *to, int32_t row, int32_t toW, int32_t toH)
{
    int i = pic_of(ref);
    if (i < 0 || toW < 1 || toH < 1 || w < 1 || h < 1)
        return paramErr;
    const uint32_t *px = pics[i].gif ? gif_frame(pics[i].gif, frame) : pics[i].px;
    int pw = pics[i].w, ph = pics[i].h;
    turn &= 3;
    int tw = turn & 1 ? ph : pw, th = turn & 1 ? pw : ph;
    if (x < 0 || y < 0 || x + w > tw || y + h > th)
        return paramErr;
    /* smaller: the average of the pixels each one covers (at most 4 x 4 of
     * them, spread out); bigger: whole pixels */
    int64_t sx = ((int64_t)w << 16) / toW, sy = ((int64_t)h << 16) / toH;
    int nx = sx <= 0x10000 ? 1 : (int)MIN((sx + 0xffff) >> 16, 4), ny = sy <= 0x10000 ? 1 : (int)MIN((sy + 0xffff) >> 16, 4);
    uint32_t n = (uint32_t)(nx * ny);
    for (int v = 0; v < toH; v++)
        for (int u = 0; u < toW; u++) {
            uint32_t r = 0, g = 0, b = 0;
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
                }
            }
            to[(int64_t)v * row + u] = __builtin_bswap32((r / n) << 16 | (g / n) << 8 | b / n);
        }
    return noErr;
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
