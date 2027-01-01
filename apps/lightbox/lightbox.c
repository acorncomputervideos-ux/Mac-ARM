/*
 * Lightbox - looks at pictures (0.81; original code; docs/NATIVE.md):
 * PNG, JPEG, GIF and WebP (moving ones move), SVG and BMP, one folder at a time, with a
 * strip of small ones, a slideshow, and Use as Desktop Picture. The files
 * are read and scaled by the system (src/toolbox/nfsys.h).
 */
#include "apps/common/app.h"

enum { M_FILE = 129, M_EDIT = 130, M_VIEW = 131 };
enum { I_OPEN = 1, I_CLOSE = 2, I_DESK = 4, I_PRINT = 6, I_QUIT = 8 };
enum { I_NEXT = 1, I_PREV = 2, I_BIG = 4, I_SMALL = 5, I_ACTUAL = 6, I_FIT = 7, I_TURN = 9, I_SHOW = 11, I_SHUFFLE = 12 };
enum { W0 = 900, H0 = 640, STRIP = 82, BAR = 40, TW = 92, TH = 62 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define VH (H - STRIP - BAR)
enum { B_PREV = 1, B_NEXT, B_SMALL, B_BIG, B_FIT, B_TURN, B_SHOW, B_DESK };
enum { MAXPIC = 500, SECS = 5 };

static FSSpec pic[MAXPIC];              /* the folder's pictures */
static int32_t size_of[MAXPIC];
static int8_t thumb[MAXPIC];            /* 0 not made, 1 made, -1 can't be */
static struct canvas thumbs;            /* made ones, a ring of SLOTS */
enum { SLOTS = 40 };
static int slot_of[SLOTS];
static int npic, cur = -1;
static int32_t ref;
static NFPictureInfo info;
static int turn, zoom, px, py;          /* zoom: percent, 0 fits; px, py: the view's middle in the picture */
static int frame;
static uint32_t frame_at, quiet_at;
static const char *trouble;
static bool full;
static uint32_t slide_at;

static bool ext_is(const uint8_t *p, const char *e)
{
    int n = p[0], k = (int)strlen(e);
    if (n <= k || p[n - k] != '.')
        return false;
    for (int i = 0; i < k; i++)
        if ((p[n - k + 1 + i] | 32) != e[i])
            return false;
    return true;
}
static bool is_picture(const NFCatItem *it)
{
    return !it->isFolder && (it->fdType == FOUR_CC('J', 'P', 'E', 'G') || ext_is(it->spec.name, "png") || ext_is(it->spec.name, "jpg") ||
                             ext_is(it->spec.name, "jpeg") || ext_is(it->spec.name, "gif") || ext_is(it->spec.name, "bmp") ||
                             ext_is(it->spec.name, "webp") || ext_is(it->spec.name, "svg"));
}

static int pw(void) { return turn & 1 ? info.height : info.width; }
static int ph(void) { return turn & 1 ? info.width : info.height; }
static int percent(int w, int h)        /* of its size, in a view w by h */
{
    if (zoom && !full)
        return zoom;
    int a = w * 100 / pw(), b = h * 100 / ph(), z = MIN(a, b);
    return MAX(1, full ? MIN(z, 400) : MIN(z, 100));
}

static void go(int i)
{
    if (i < 0 || i >= npic)
        return;
    if (ref > 0)
        NFClosePicture(ref);
    cur = i;
    turn = zoom = frame = 0;
    trouble = NULL;
    ref = NFOpenPicture(&pic[i], &info);
    if (ref <= 0)
        trouble = ref == memFullErr ? "There isn't enough memory to show it." : ref == fnfErr ? "It isn't there any more." :
                  "Ninefold can't read this picture.";
    px = ref > 0 ? info.width / 2 : 0;
    py = ref > 0 ? info.height / 2 : 0;
    frame_at = quiet_at = TickCount();
    slide_at = TickCount();
    app_dirty = true;
}

/* All the pictures in the folder it is in, and show this one. */
static void open_spec(const FSSpec *spec)
{
    char path[300];
    int last = 0;
    FSSpec dir;
    if (NFSpecToPath(spec, path, sizeof path))
        return;
    for (int i = 0; path[i]; i++)
        if (path[i] == '/')
            last = i;
    path[last] = 0;
    npic = 0;
    memset(thumb, 0, sizeof thumb);
    memset(slot_of, 0xff, sizeof slot_of);
    int at = -1;
    if (NFPathToSpec(path, &dir) == noErr) {
        static NFCatItem it;
        for (int16_t i = 1; npic < MAXPIC && NFGetIndItem(&dir, i, &it) == noErr; i++) {
            if (!is_picture(&it))
                continue;
            if (it.spec.name[0] == spec->name[0] && !memcmp(it.spec.name, spec->name, (size_t)spec->name[0] + 1))
                at = npic;
            size_of[npic] = it.dataSize;
            pic[npic++] = it.spec;
        }
    }
    if (at < 0) {                       /* one with an unusual name */
        at = MIN(npic, MAXPIC - 1);
        pic[at] = *spec;
        npic = at + 1;
    }
    go(at);
}

/* The picture into a part of the canvas in use. */
static void paint(int x, int y, int w, int h)
{
    if (ref <= 0)
        return;
    int z = percent(w, h), sw = MIN(pw(), w * 100 / z), sh = MIN(ph(), h * 100 / z);
    int dw = MAX(MIN(w, (int)((int64_t)sw * z / 100)), 1), dh = MAX(MIN(h, (int)((int64_t)sh * z / 100)), 1);
    int sx = zoom && !full ? MIN(MAX(px - sw / 2, 0), pw() - sw) : (pw() - sw) / 2;
    int sy = zoom && !full ? MIN(MAX(py - sh / 2, 0), ph() - sh) : (ph() - sh) / 2;
    px = sx + sw / 2;
    py = sy + sh / 2;
    x += (w - dw) / 2;
    y += (h - dh) / 2;
    NFCopyPicture(ref, (int16_t)frame, (int16_t)turn, sx, sy, sw, sh, cv_px + y * cv->w + x, cv->w, dw, dh);
}

static int strip_from(void)             /* the first small picture shown */
{
    int n = (W - 10) / (TW + 6);
    return MAX(0, MIN(cur - n / 2, npic - n));
}

static void name_of(int i, char *s, int cap)
{
    int n = MIN((int)pic[i].name[0], cap - 1);
    memcpy(s, pic[i].name + 1, (size_t)n);
    s[n] = 0;
}

static void draw(void)
{
    static const char *const formats[] = { "", "BMP", "JPEG", "PNG", "GIF", "WebP", "SVG" };
    char s[160], nm[70];
    cv_rect(0, 0, W, VH, 0x3a3a42);
    if (cur < 0) {
        cv_font(kFontSans, 18, bold);
        cv_centre(W / 2, VH / 2, "Choose Open to look at a picture", 0xc8c8d2);
    } else if (trouble) {
        cv_font(kFontSans, 14, 0);
        cv_centre(W / 2, VH / 2, trouble, 0xe0c0c0);
    } else {
        paint(0, 0, W, VH);
    }
    cv_rect(0, VH, W, STRIP, 0x24242a);
    int from = strip_from();
    for (int i = from, x = 8; i < npic && x + TW < W; i++, x += TW + 6) {
        if (i == cur)
            cv_box(x - 3, VH + 7, TW + 6, TH + 6, 5, 0xffc94a, 0xf0a020);
        cv_rect(x, VH + 10, TW, TH, 0x3a3a42);
        if (slot_of[i % SLOTS] == i && thumb[i] == 1)
            cv_blit(&thumbs, 0, i % SLOTS * TH, TW, TH, x, VH + 10, -1);
        else if (thumb[i] < 0) {
            cv_font(kFontSans, 10, 0);
            cv_centre(x + TW / 2, VH + 44, size_of[i] > 0 ? "?" : "", 0x9a9aa8);
        }
    }
    cv_rect(0, H - BAR, W, BAR, 0xeeeef5);
    cv_rect(0, H - BAR, W, 1, 0x55555c);
    cv_rect(0, H - BAR + 1, W, 1, 0xffffff);
    if (cur >= 0) {
        name_of(cur, nm, sizeof nm);
        cv_font(kFontSans, 12, bold);
        while (nm[0] && cv_width(nm) > 226)
            nm[strlen(nm) - 1] = 0;
        cv_text(12, H - 22, nm, 0x1c1c24);
        cv_font(kFontSans, 10, 0);
        if (ref > 0) {
            ksnprintf(s, sizeof s, "%s, %d x %d, at %d%%. %d of %d", formats[info.format], (int)info.width, (int)info.height,
                      percent(W, VH), cur + 1, npic);
            cv_text(12, H - 8, s, 0x44444e);
        }
    }
    app_button(B_PREV)->off = cur <= 0;
    app_button(B_NEXT)->off = cur + 1 >= npic;
    for (int b = B_SMALL; b <= B_DESK; b++)
        app_button(b)->off = ref <= 0;
    app_draw_buttons();
}

/* ---- the slideshow ----
 * Since 1.8 each picture melts into the next as it drifts slowly across the
 * screen. One of another shape than the screen (a tall one, say) stands in
 * the middle, with itself behind it, large, dark and soft. `slide` is a
 * picture made ready: a tenth larger than the screen, for room to drift. */
enum { MELT = 75 };                     /* ticks */
static struct slide { Ptr at; uint32_t *px; int x0, y0, x1, y1; } slides[2];
static int sw_, sh_, on_show;           /* a slide's size; which one is the new one */
static bool shuffled, held;
static uint32_t held_at, shuffle_seed;

static void slide_soft(uint32_t *to)    /* the picture, large, dark and soft, for behind it */
{
    enum { GW = 20, GH = 12 };
    static uint32_t g[GW * GH];
    int w = MIN(pw(), ph() * sw_ / sh_), h = MIN(ph(), pw() * sh_ / sw_);
    NFCopyPicture(ref, (int16_t)frame, (int16_t)turn, (pw() - w) / 2, (ph() - h) / 2, MAX(w, 1), MAX(h, 1), g, GW, GW, GH);
    for (int y = 0; y < sh_; y++) {
        int v = y * (GH - 1) * 256 / sh_, gy = v >> 8, fy = v & 255;
        for (int x = 0; x < sw_; x++) {
            int u = x * (GW - 1) * 256 / sw_, gx = u >> 8, fx = u & 255;
            const uint32_t *q = g + gy * GW + gx;
            uint32_t out = 0;
            for (int k = 8; k < 32; k += 8) {      /* 00 RR GG BB in memory */
                int t = (int)(q[0] >> k & 255) * (256 - fx) + (int)(q[1] >> k & 255) * fx;
                int b = (int)(q[GW] >> k & 255) * (256 - fx) + (int)(q[GW + 1] >> k & 255) * fx;
                out |= (uint32_t)((t * (256 - fy) + b * fy) >> 16) * 2 / 5 << k;
            }
            to[y * sw_ + x] = out;
        }
    }
}

static void slide_make(int which)       /* the picture that is open */
{
    struct slide *s = &slides[which];
    int w = app_full.w, h = app_full.h;
    int over = MAX(pw() * h * 100 / (ph() * w), ph() * w * 100 / (pw() * h));
    if (over <= 135 && pw() * 3 >= w) {         /* nearly the screen's shape: it fills it, and drifts */
        int cw = MIN(pw(), ph() * sw_ / sh_), ch = MIN(ph(), pw() * sh_ / sw_);
        NFCopyPicture(ref, (int16_t)frame, (int16_t)turn, (pw() - cw) / 2, (ph() - ch) / 2, MAX(cw, 1), MAX(ch, 1), s->px, sw_, sw_, sh_);
        int k = (cur * 7 + 1) & 3;
        s->x0 = k & 1 ? 0 : sw_ - w, s->x1 = sw_ - w - s->x0;
        s->y0 = k & 2 ? 0 : sh_ - h, s->y1 = sh_ - h - s->y0;
        return;
    }
    slide_soft(s->px);
    int z = MIN(MIN(w * 94 * 4 / pw(), h * 94 * 4 / ph()), 1600);       /* in 1/400ths; at most four times its size */
    int dw = MAX(pw() * z / 400, 1), dh = MAX(ph() * z / 400, 1), x = (sw_ - dw) / 2, y = (sh_ - dh) / 2;
    for (int e = 6; e > 0; e--)                 /* a soft shadow, and the picture on it */
        for (int j = MAX(y - e, 0); j < MIN(y + dh + e, sh_); j++)
            for (int i = MAX(x - e, 0); i < MIN(x + dw + e, sw_); i++) {
                if (j >= y && j < y + dh && i == x)
                    i = x + dw;                 /* not where the picture goes */
                if (i < MIN(x + dw + e, sw_))
                    s->px[j * sw_ + i] = (s->px[j * sw_ + i] >> 3 & 0x1f1f1f1f) * 7;
            }
    NFCopyPicture(ref, (int16_t)frame, (int16_t)turn, 0, 0, pw(), ph(), s->px + y * sw_ + x, sw_, dw, dh);
    s->x0 = s->x1 = (sw_ - w) / 2;
    s->y0 = s->y1 = (sh_ - h) / 2;
}

static const uint32_t *slide_row(const struct slide *s, int y, int at, int of)
{
    int x = s->x0 + (s->x1 - s->x0) * at / of;
    return s->px + (s->y0 + (s->y1 - s->y0) * at / of + y) * sw_ + x;
}

static void show_full(void)
{
    uint32_t t = (held ? held_at : TickCount()) - slide_at;
    int of = SECS * 60 + MELT, a = MIN((int)(t * 256 / MELT), 256), at = MIN((int)t, of), w = app_full.w, h = app_full.h;
    a = a * a / 256 * (768 - 2 * a) / 256;      /* gently in, gently out */
    cv_use(&app_full);
    const struct slide *s = &slides[on_show], *o = &slides[!on_show];
    for (int y = 0; y < h; y++) {
        uint32_t *to = cv_px + y * w;
        const uint32_t *p = slide_row(s, y, at, of), *q = slide_row(o, y, MIN(at + SECS * 60, of), of);
        if (a >= 256) {
            memcpy(to, p, (size_t)w * 4);
            continue;
        }
        for (int x = 0; x < w; x++) {
            uint32_t m = p[x] >> 8, n = q[x] >> 8;      /* 00 RR GG BB in memory */
            uint32_t rb = (m & 0xff00ff) * (uint32_t)a + (n & 0xff00ff) * (uint32_t)(256 - a);
            to[x] = (rb & 0xff00ff00) | (((m & 0xff00) * (uint32_t)a + (n & 0xff00) * (uint32_t)(256 - a)) & 0xff0000);
        }
    }
    if (held)                                   /* two bars in the corner */
        for (int i = 0; i < 2; i++)
            cv_rect(w - 52 + i * 16, 28, 10, 28, 0xffffff);
    app_show_full();
    cv_use(&app_canvas);
}

static void next_slide(int by)
{
    held = false;
    if (npic < 2) {
        slide_at = TickCount() - MELT;
        return;
    }
    if (shuffled) {
        shuffle_seed = shuffle_seed * 1103515245u + 12345u;
        by = 1 + (int)((shuffle_seed >> 8) % (uint32_t)(npic - 1));
    }
    int tries = 0;
    do
        go((cur + by + npic) % npic);
    while (ref <= 0 && ++tries < npic);
    if (ref > 0) {
        on_show = !on_show;
        slide_make(on_show);
    }
    slide_at = TickCount();
}

static void end_show(void)
{
    full = false;
    for (int i = 0; i < 2; i++) {
        if (slides[i].at)
            DisposePtr(slides[i].at);
        slides[i].at = 0;
        slides[i].px = NULL;
    }
    app_end_full();
}

static void slideshow(void)
{
    if (cur < 0 || ref <= 0)
        return;
    if (!app_go_full()) {
        SysBeep(10);
        return;
    }
    full = true;
    held = false;
    shuffle_seed = TickCount();
    sw_ = app_full.w * 11 / 10;
    sh_ = app_full.h * 11 / 10;
    for (int i = 0; i < 2; i++) {
        slides[i].at = NewPtr((uint32_t)(sw_ * sh_ * 4));
        slides[i].px = slides[i].at ? (uint32_t *)G(slides[i].at) : NULL;
    }
    if (!slides[0].px || !slides[1].px) {
        end_show();
        SysBeep(10);
        return;
    }
    memset(slides[!on_show].px, 0, (size_t)sw_ * (size_t)sh_ * 4);      /* out of the dark */
    slide_make(on_show);
    slide_at = TickCount();
    show_full();
}

static bool event(const EventRecord *e)
{
    if (!full)
        return false;
    switch (e->what) {
    case keyDown:
    case autoKey: {
        int ch = (int)(e->message & charCodeMask);
        if (ch == ' ') {                        /* stay on this one, or go on */
            uint32_t now = TickCount();
            if (held)
                slide_at += now - held_at;
            held = !held;
            held_at = now;
            show_full();
        } else if (ch == 29 || ch == 31) {
            next_slide(1);
        } else if (ch == 28 || ch == 30) {
            next_slide(-1);
        } else {
            end_show();
        }
        return true;
    }
    case mouseDown:
        end_show();
        return true;
    case updateEvt:
        if ((WindowPtr)e->message == app_fullwin) {
            BeginUpdate(app_fullwin);
            app_show_full();
            EndUpdate(app_fullwin);
            return true;
        }
    }
    return false;
}

static void make_thumb(void)            /* one at a time, when nothing else is going on */
{
    int from = strip_from();
    for (int i = from; i < npic && i < from + (W - 10) / (TW + 6); i++) {
        if (thumb[i] < 0 || (thumb[i] && slot_of[i % SLOTS] == i))
            continue;
        NFPictureInfo in;
        int32_t r = size_of[i] > 12000000 ? -1 : NFOpenPicture(&pic[i], &in);
        thumb[i] = r > 0 ? 1 : -1;
        if (r > 0) {
            int w = TW, h = MAX(in.height * TW / in.width, 1);
            if (h > TH) {
                h = TH;
                w = MAX(in.width * TH / in.height, 1);
            }
            cv_use(&thumbs);
            cv_rect(0, i % SLOTS * TH, TW, TH, 0x3a3a42);
            NFCopyPicture(r, 0, 0, 0, 0, in.width, in.height, cv_px + (i % SLOTS * TH + (TH - h) / 2) * TW + (TW - w) / 2, TW, w, h);
            cv_use(&app_canvas);
            NFClosePicture(r);
            slot_of[i % SLOTS] = i;
        }
        app_dirty = true;
        return;
    }
}

static void tick(void)
{
    uint32_t now = TickCount();
    if (ref > 0 && info.frames > 1 && (now - frame_at) * 17 >= (uint32_t)NFPictureDelay(ref, (int16_t)frame)) {
        frame_at = now;
        frame = (frame + 1) % info.frames;
        if (full)
            slide_make(on_show);
        else
            app_dirty = true;
    }
    if (full) {
        if (!held && now - slide_at > SECS * 60)
            next_slide(1);
        if (!held)
            show_full();
    } else if (now - quiet_at > 20 && npic) {
        make_thumb();
    }
}

static void set_zoom(int to)            /* 1: bigger, -1: smaller, else a percentage */
{
    static const int16_t steps[] = { 5, 10, 17, 25, 33, 50, 67, 100, 150, 200, 300, 400, 800 };
    int z = percent(W, VH), n = (int)ARRAY_SIZE(steps);
    if (to == 1) {
        int i = 0;
        while (i < n - 1 && steps[i] <= z)
            i++;
        z = steps[i];
    } else if (to == -1) {
        int i = n - 1;
        while (i > 0 && steps[i] >= z)
            i--;
        z = steps[i];
    } else {
        z = to;
    }
    zoom = z;
    app_dirty = true;
}

static int grab_x, grab_y;
static bool grabbed;
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    grabbed = false;
    quiet_at = TickCount();
    if (y >= VH && y < VH + STRIP) {
        int i = strip_from() + (x - 8) / (TW + 6);
        if (x >= 8 && i < npic && i != cur)
            go(i);
    } else if (y < VH && ref > 0) {
        if (clicks == 2) {
            if (zoom) {
                zoom = 0;
            } else {                    /* to its real size, where it was clicked */
                int z = percent(W, VH);
                px = (pw() / 2) + (x - W / 2) * 100 / z;
                py = (ph() / 2) + (y - VH / 2) * 100 / z;
                zoom = z == 100 ? 200 : 100;
            }
            app_dirty = true;
        }
        grabbed = true;
        grab_x = x;
        grab_y = y;
    }
}
static void drag(int x, int y)
{
    if (!grabbed || !zoom)
        return;
    int nx = px - (x - grab_x) * 100 / zoom, ny = py - (y - grab_y) * 100 / zoom;
    if (nx != px)
        grab_x = x;
    if (ny != py)
        grab_y = y;
    px = nx;
    py = ny;
    app_dirty = true;
}

static void choose(void)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (r.sfGood)
        open_spec(&r.sfFile);
}

static void as_desktop(void)
{
    if (cur < 0)
        return;
    if (NFUseAsDesktopPicture(&pic[cur]) != noErr)
        SysBeep(10);
}

static void button(int id)
{
    switch (id) {
    case B_PREV:  go(cur - 1); break;
    case B_NEXT:  go(cur + 1); break;
    case B_SMALL: set_zoom(-1); break;
    case B_BIG:   set_zoom(1); break;
    case B_FIT:   zoom = 0; break;
    case B_TURN:  turn = (turn + 1) & 3; px = pw() / 2; py = ph() / 2; break;
    case B_SHOW:  slideshow(); break;
    case B_DESK:  as_desktop(); break;
    }
    app_dirty = true;
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (ch == 28 || ch == 30)
        go(cur - 1);
    else if (ch == 29 || ch == 31 || ch == ' ')
        go(cur + 1);
    else if (ch == '+' || ch == '=')
        set_zoom(1);
    else if (ch == '-')
        set_zoom(-1);
    else if (ch == 13)
        slideshow();
}

static void menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), v = GetMenuHandle(M_VIEW);
    (ref > 0 ? EnableItem : DisableItem)(f, I_DESK);
    (ref > 0 ? EnableItem : DisableItem)(f, I_PRINT);
    for (int16_t i = I_NEXT; i <= I_SHUFFLE; i++)
        if (i != 3 && i != 8 && i != 10)
            (ref > 0 ? EnableItem : DisableItem)(v, i);
    CheckItem(v, I_FIT, !zoom);
    CheckItem(v, I_SHUFFLE, shuffled);
}

static void command(int menu, int item)
{
    if (menu == M_FILE) {
        if (item == I_OPEN)
            choose();
        else if (item == I_DESK)
            as_desktop();
        else if (item == I_PRINT)
            NFPrintFile(&pic[cur]);
        else
            app_quit = true;
    } else if (menu == M_VIEW) {
        switch (item) {
        case I_NEXT:   go(cur + 1); break;
        case I_PREV:   go(cur - 1); break;
        case I_BIG:    set_zoom(1); break;
        case I_SMALL:  set_zoom(-1); break;
        case I_ACTUAL: set_zoom(100); break;
        case I_FIT:    zoom = 0; break;
        case I_TURN:   button(B_TURN); break;
        case I_SHOW:   slideshow(); break;
        case I_SHUFFLE: shuffled = !shuffled; break;
        }
    }
    app_dirty = true;
}

static void start(void)
{
    static const struct { int id, w; const char *label; } b[] = {
        { B_PREV, 34, "<" }, { B_NEXT, 34, ">" }, { B_SMALL, 34, "-" }, { B_BIG, 34, "+" }, { B_FIT, 44, "Fit" },
        { B_TURN, 54, "Turn" }, { B_SHOW, 90, "Slideshow" }, { B_DESK, 174, "Use as Desktop Picture" },
    };
    int x = 312;
    for (unsigned i = 0; i < ARRAY_SIZE(b); i++) {
        app_add_button(b[i].id, B_PUSH, x, H - 31, b[i].w, 22, b[i].label);
        x += b[i].w + (b[i].id == B_NEXT || b[i].id == B_FIT || b[i].id == B_TURN ? 14 : 6);
    }
    if (!cv_new(&thumbs, TW, SLOTS * TH))
        app_quit = true;
    memset(slot_of, 0xff, sizeof slot_of);
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    key(n < 0 ? 28 : 29, 0, 0);
}

static void resized(void)
{
    static const int8_t of[] = { B_PREV, B_NEXT, B_SMALL, B_BIG, B_FIT, B_TURN, B_SHOW, B_DESK };
    for (unsigned i = 0; i < ARRAY_SIZE(of); i++)
        app_put(of[i], app_button(of[i])->x, H - 31);
}
int main(void)
{
    static struct app a = { "Lightbox", FOUR_CC('N', 'f', 'L', 'x'), W0, H0, 2, false, start, tick, draw, press, drag, NULL,
                            key, menus, command, open_spec, NULL, button, event, NULL, { 0, 0, 0, 0 } };
    a.wheel = wheel;
    a.fit = FIT_FLOW;
    a.minw = 900;
    a.minh = 400;
    a.resized = resized;
    return app_run(&a);
}
