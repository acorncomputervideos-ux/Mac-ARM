/* The welcome and the login screen: see welcome.h. Original code, words and
 * drawing. */
#include "ui/welcome.h"
#include "canvas.h"
#include "gfx/image.h"
#include "media/mp3.h"
#include "ui/bootscreen.h"
#include "ui/living.h"
#include "ui/pet.h"
#include "ui/sky.h"
#include "ui/wm.h"
#include "ui/petsay.h"
#include "toolbox/theme.h"
#include "toolbox/utils.h"
#include "clock.h"
#include "crypto.h"
#include "heap.h"
#include "nethost.h"
#include "rng.h"
#include "settings.h"
#include "sha1.h"
#include "timer.h"
#include "vfs.h"
#include "version.h"

/* ---- who it is ------------------------------------------------------------- */
enum { NAME_MAX = 32, PASS_MAX = 40, HINT_MAX = 60, ROUNDS = 10000, FACES = 12 };
#define FORGET "/boot/ninefold/Forget Password.txt"

const char *user_name(void) { return settings_get("user.name", ""); }
bool user_has_password(void) { return settings_get("user.password", "")[0] != 0; }
static int user_face(void)
{
    const char *s = settings_get("user.picture", "1");
    int n = 0;
    for (; *s >= '0' && *s <= '9'; s++)
        n = n * 10 + *s - '0';
    return n >= 1 && n <= FACES ? n - 1 : 0;
}
static bool yes(const char *key, const char *def) { return !strcmp(settings_get(key, def), "on"); }

static void hex(char *to, const uint8_t *b, int n)
{
    for (int i = 0; i < n; i++)
        ksnprintf(to + i * 2, 3, "%02x", b[i]);
}
static int unhex(uint8_t *to, int cap, const char **s)
{
    int n = 0;
    for (; n < cap * 2; n++, ++*s) {
        int c = **s, v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0)
            break;
        to[n / 2] = (uint8_t)(n & 1 ? to[n / 2] | v : v << 4);
    }
    return n / 2;
}
/* "1 salt key", both in hexadecimal: PBKDF2-HMAC-SHA1, ROUNDS times */
static void password_set(const char *p)
{
    uint8_t salt[16], key[20];
    char said[80];
    if (!p[0]) {
        settings_set("user.password", "");
        return;
    }
    if (!rng_bytes(salt, sizeof salt)) {        /* it has only to be different each time, not secret */
        uint64_t t[2] = { timer_us(), (uint64_t)clock_now() << 20 ^ em_input_count() };
        sha1(t, sizeof t, key);
        memcpy(salt, key, sizeof salt);
    }
    pbkdf2_sha1(p, strlen(p), salt, sizeof salt, ROUNDS, key, sizeof key);
    memcpy(said, "1 ", 2);
    hex(said + 2, salt, sizeof salt);
    said[34] = ' ';
    hex(said + 35, key, sizeof key);
    settings_set("user.password", said);
    crypto_wipe(key, sizeof key);
}
static bool password_is(const char *p)
{
    const char *s = settings_get("user.password", "");
    uint8_t salt[16], key[20], got[20], off = 0;
    if (!s[0])
        return true;
    if (s[0] != '1' || s[1] != ' ')
        return false;
    s += 2;
    if (unhex(salt, sizeof salt, &s) != sizeof salt || *s++ != ' ' || unhex(key, sizeof key, &s) != sizeof key)
        return false;
    pbkdf2_sha1(p, strlen(p), salt, sizeof salt, ROUNDS, got, sizeof got);
    for (int i = 0; i < (int)sizeof key; i++)
        off |= key[i] ^ got[i];
    return !off;
}

bool welcome_due(void) { return !settings_get("welcome", "")[0]; }
bool login_wanted(bool woken)
{
    return woken ? user_has_password() && yes("login.wake", "off") : user_has_password() || yes("login", "off");
}

/* ---- the music ------------------------------------------------------------- */
extern const uint8_t welcome_tune_start[], welcome_tune_end[];
enum { PLAY = 44100 / 2 };                      /* of each half of the buffer */
static struct {
    struct mp3_decoder *d;
    int16_t pcm[MP3_MAX_SAMPLES * 2];
    int at, n, skip;                            /* of pcm; to be left out at the start */
    const uint8_t *p;
    uint32_t left;                              /* samples to the end of the tune */
    SndChannelPtr chan;
    Ptr buf[2], hdr;
    volatile bool want[2];
    int volume;
} tune;

static void tune_again(void)
{
    struct mp3_header h;
    struct mp3_info in = { 0, 0, -1, -1 };
    mp3_init(tune.d);
    tune.p = welcome_tune_start;
    tune.at = tune.n = tune.skip = 0;
    tune.left = ~0u;
    int o = mp3_find(tune.p, (int)(welcome_tune_end - tune.p), &h);
    if (o >= 0 && mp3_xing(tune.p + o, h.bytes, &in) && in.frames && in.delay >= 0 && in.padding >= 0) {
        tune.p += o + h.bytes;
        tune.skip = in.delay + 529;
        tune.left = in.frames * (uint32_t)h.samples - (uint32_t)(in.delay + in.padding);
    }
}
static void tune_fill(int i)
{
    uint8_t *b = Gn(tune.buf[i], 16 + PLAY * 4);
    int16_t *o = (int16_t *)(void *)(b + 16);
    for (int k = 0, tries = 0; k < PLAY;) {
        if (tune.at >= tune.n) {
            struct mp3_header h;
            int f = tune.left ? mp3_find(tune.p, (int)(welcome_tune_end - tune.p), &h) : -1;
            if (f < 0) {
                if (tries++) {
                    memset(o + k * 2, 0, (size_t)(PLAY - k) * 4);
                    break;
                }
                tune_again();
                continue;
            }
            tune.p += f;
            int got = mp3_decode(tune.d, tune.p, h.bytes, tune.pcm, &h);    /* (never inside MAX, which would decode it twice) */
            tune.n = MAX(got, 0);
            tune.p += h.bytes;
            tune.at = MIN(tune.skip, tune.n);
            tune.skip -= tune.at;
            continue;
        }
        int n = MIN(MIN(tune.n - tune.at, PLAY - k), (int)MIN(tune.left, 1000000u));
        for (int j = 0; j < n * 2; j++)
            o[k * 2 + j] = (int16_t)__builtin_bswap16((uint16_t)tune.pcm[tune.at * 2 + j]);
        k += n, tune.at += n, tune.left -= (uint32_t)n;
        if (!tune.left)
            tune.at = tune.n;
        tries = 0;
    }
    wr32(tune.buf[i], PLAY);
    wr32(tune.buf[i] + 4, 1);
}
static void tune_back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd == SND_DOUBLEBACK)
        tune_fill(cmd->param1 & 1);
}
static void tune_volume(int v)                  /* of 256 */
{
    SndCommand c = { volumeCmd, 0, (int32_t)((uint32_t)v << 16 | (uint32_t)v) };
    tune.volume = v;
    if (tune.chan)
        SndDoImmediate(tune.chan, &c);
}
static void tune_stop(void)
{
    if (tune.chan)
        SndDisposeChannel(tune.chan, true);
    for (int i = 0; i < 2; i++)
        if (tune.buf[i])
            DisposePtr(tune.buf[i]);
    if (tune.hdr)
        DisposePtr(tune.hdr);
    kfree(tune.d);
    memset(&tune, 0, sizeof tune);
}
static void tune_start(void)
{
    if (!yes("sound.welcome", "on"))
        return;
    tune.d = kzalloc(sizeof *tune.d);
    tune.hdr = NewPtrClear(24);
    for (int i = 0; i < 2; i++)
        tune.buf[i] = NewPtrClear(16 + PLAY * 4);
    if (!tune.d || !tune.hdr || !tune.buf[0] || !tune.buf[1] || SndNewChannel(&tune.chan, sampledSynth, 0, 0) != noErr) {
        tune.chan = 0;
        tune_stop();
        return;
    }
    SndSetNativeCallBack(tune.chan, tune_back);
    tune_volume(200);
    wr16(tune.hdr, 2), wr16(tune.hdr + 2, 16), wr16(tune.hdr + 4, 0), wr16(tune.hdr + 6, 0);
    wr32(tune.hdr + 8, 44100u << 16);
    wr32(tune.hdr + 12, tune.buf[0]), wr32(tune.hdr + 16, tune.buf[1]), wr32(tune.hdr + 20, 0);
    tune_again();
    tune_fill(0), tune_fill(1);
    if (SndPlayDoubleBuffer(tune.chan, tune.hdr) != noErr)
        tune_stop();
}

/* ---- the whole screen ------------------------------------------------------ */
#define INK 0x2a2340
#define SOFT 0x6c6488
#define INDIGO 0x5b36c9
#define BAD 0xb3261e
static int W, H;
static uint32_t *sky, *shown, *old;             /* what is behind; what is shown; what was before (Mac order) */
static struct canvas art;                       /* the page, without what moves */
static GrafPtr their_port;
static uint32_t bytes;

static struct key { uint8_t ch; bool click; int16_t x, y; uint16_t mods; } keys[32];
static volatile int key_in, key_out;
static void told(const EventRecord *e)
{
    if (key_in - key_out >= (int)ARRAY_SIZE(keys) || (e->what != keyDown && e->what != autoKey && e->what != mouseDown))
        return;
    keys[key_in % (int)ARRAY_SIZE(keys)] = (struct key){ (uint8_t)e->message, e->what == mouseDown, e->where.h, e->where.v, e->modifiers };
    key_in++;
}
static bool next_key(struct key *k)
{
    if (key_in == key_out)
        return false;
    *k = keys[key_out % (int)ARRAY_SIZE(keys)];
    key_out++;
    return true;
}

static void drop(void)
{
    kfree(sky), kfree(shown), kfree(old);
    sky = shown = old = NULL;
    if (art.gw)
        NFDisposeGWorld(art.gw);
    art.gw = 0;
}
static uint32_t *before;                        /* the start-up screen */
void welcome_before(void)
{
    before = screen.mac_order ? kmalloc((size_t)(screen.stride * screen.h) * 4) : NULL;
    if (before)
        memcpy(before, screen.px, (size_t)(screen.stride * screen.h) * 4);
}
static bool take_screen(void)
{
    W = screen.w, H = screen.h;
    bytes = (uint32_t)(W * H) * 4;
    if (!screen.mac_order || screen.stride != W)
        return false;
    GetPort(&their_port);
    sky = kmalloc(bytes), shown = kmalloc(bytes), old = kmalloc(bytes);
    if (!sky || !shown || !old || !cv_new(&art, W, H)) {
        kprintf("welcome: not enough memory\n");
        drop();
        return false;
    }
    SetPort(their_port);
    memcpy(shown, before ? before : screen.px, bytes);
    kfree(before);
    before = NULL;
    pet_hide();
    gfx_shadows_show(false);
    gfx_front(shown);
    gfx_hold(false);                            /* (at the start: until now) */
    key_in = key_out = 0;
    em_tap(told);
    em_deaf(true);
    return true;
}
static void give_back(void)
{
    EventRecord e;
    em_tap(NULL);
    while (Button())
        EventAvail(everyEvent, &e);
    em_deaf(false);
    FlushEvents(everyEvent & ~(updateMask | activMask | diskMask), 0);
    gfx_shadows_show(true);
    gfx_front(NULL);
    gfx_present();
    drop();
    crypto_wipe(keys, sizeof keys);
}
/* Shows what there is, and lets the others have a turn. */
static void rest(uint64_t began)
{
    rescue_alive();
    EventRecord e;
    gfx_present();
    SetPort(their_port);
    int took = (int)((timer_us() - began) / 1000);
    em_rest((uint32_t)MAX(33 - took, 2));
    EventAvail(updateMask, &e);                 /* collects input */
}

/* two pictures to one: t of 256 of b */
static void blend(uint32_t *to, const uint32_t *a, const uint32_t *b, int n, int t)
{
    uint32_t u = (uint32_t)(256 - t), v = (uint32_t)t;
    for (int i = 0; i < n; i++) {               /* (any order of the four bytes will do) */
        uint32_t p = a[i], q = b[i];
        uint32_t x = ((p & 0xff00ff) * u + (q & 0xff00ff) * v) >> 8 & 0xff00ff;
        uint32_t y = (p >> 8 & 0xff00ff) * u + (q >> 8 & 0xff00ff) * v;
        to[i] = x | (y & 0xff00ff00);
    }
}
static void all_dirty(void) { gfx_mark_dirty(R(0, 0, W, H)); }
static void copy_rect(rect_t r)                 /* from the page to the glass */
{
    int x0 = MAX(r.x, 0), x1 = MIN(r.x + r.w, W), y1 = MIN(r.y + r.h, H);
    for (int y = MAX(r.y, 0); y < y1 && x1 > x0; y++)
        memcpy(shown + y * W + x0, cv_px + y * W + x0, (size_t)(x1 - x0) * 4);
    if (x1 > x0)
        gfx_mark_dirty(R(x0, MAX(r.y, 0), x1 - x0, MAX(y1 - MAX(r.y, 0), 0)));
}
/* From what is shown to the page, in ms */
static void cross(int ms)
{
    memcpy(old, shown, bytes);
    uint64_t t0 = timer_us();
    for (;;) {
        uint64_t now = timer_us();
        int t = (int)MIN((now - t0) * 256 / ((uint64_t)ms * 1000), 256u);
        blend(shown, old, cv_px, W * H, t);
        all_dirty();
        rest(now);
        if (t >= 256)
            break;
    }
}

static int ease(int t) { t = MIN(MAX(t, 0), 256); return t * t * (768 - 2 * t) / 65536; }      /* 0 to 256, gently */

static void paint_sky(uint32_t *to, int minute, int kind)
{
    struct sky_when w;
    living_now(&w);
    if (minute >= 0)
        w.minute = minute, w.kind = kind;
    struct sky *s = sky_new(W, H);
    if (s) {
        sky_begin(s, &w);
        while (!sky_more(s, to, 64))
            ;
    }
    for (int i = 0; i < W * H; i++)
        to[i] = s ? __builtin_bswap32(to[i]) : __builtin_bswap32(cv_mix(0x6f5fd0, 0xf0b0a0, i / W * 256 / H));
    sky_free(s);
}

/* ---- Edwin ----------------------------------------------------------------- */
enum { EDS = 3, ED_W = PET_W * EDS, ED_H = PET_H * EDS, ED_FOOT = 2 * EDS };
static struct {
    int x, y;                                   /* his feet: the middle, and what he stands on */
    int fx, fy, tx, ty;                         /* from where to where */
    uint64_t t0;
    int ms;                                     /* 0: he is there */
    bool leap, flip;
    int pose;                                   /* when he is there */
    rect_t was;
    char say[200];
    int letters;
    uint64_t said;
} ed;

static void ed_go(int x, int y, bool leap)
{
    if (x == ed.x && y == ed.y)
        return;
    int d = cv_sqrt((int64_t)(x - ed.x) * (x - ed.x) + (int64_t)(y - ed.y) * (y - ed.y));
    ed.fx = ed.x, ed.fy = ed.y, ed.tx = x, ed.ty = y;
    ed.leap = leap;
    ed.ms = leap ? 380 + d / 2 : MAX(d * 1000 / 260, 1);
    ed.flip = x < ed.x;
    ed.t0 = timer_us();
}
static void ed_step(uint64_t now)
{
    static uint32_t px[PET_W * PET_H];
    int what = ed.pose, n = (int)(now / 420000), up = 0;
    if (ed.ms) {
        int t = (int)((now - ed.t0) / 1000);
        if (t >= ed.ms) {
            ed.x = ed.tx, ed.y = ed.ty, ed.ms = 0;
        } else if (ed.leap) {
            int k = t * 256 / ed.ms;
            ed.x = ed.fx + (ed.tx - ed.fx) * k / 256, ed.y = ed.fy + (ed.ty - ed.fy) * k / 256;
            up = k * (256 - k) * 90 / 16384;
            what = k < 150 ? PET_LEAP : PET_DROP;
        } else {
            ed.x = ed.fx + (ed.tx - ed.fx) * t / ed.ms, ed.y = ed.fy;
            what = PET_WALK, n = t / 90;
        }
    }
    if (!ed.ms && what == PET_SIT) {            /* he blinks, and has a wash now and then */
        int s = (int)(now / 100000) % 173;
        what = s < 2 || (s > 60 && s < 63) ? PET_BLINK : s > 120 && s < 150 ? PET_WASH : PET_SIT;
        if (what == PET_WASH)
            n = (int)(now / 200000);
    }
    pet_picture(what, n, ed.flip, px);
    rect_t r = R(ed.x - ED_W / 2, ed.y - ED_H + ED_FOOT - up, ED_W, ED_H);
    copy_rect(ed.was);
    for (int j = 0; j < PET_H; j++)
        for (int i = 0; i < PET_W; i++) {
            uint32_t c = px[j * PET_W + i];
            if (!c)
                continue;
            c = __builtin_bswap32(c & 0xffffff);
            for (int v = 0; v < EDS; v++)
                for (int u = 0; u < EDS; u++) {
                    int x = r.x + i * EDS + u, y = r.y + j * EDS + v;
                    if (x >= 0 && x < W && y >= 0 && y < H)
                        shown[y * W + x] = c;
                }
        }
    gfx_mark_dirty(R(MAX(r.x, 0), MAX(r.y, 0), MAX(MIN(r.x + r.w, W) - MAX(r.x, 0), 0), MAX(MIN(r.y + r.h, H) - MAX(r.y, 0), 0)));
    ed.was = r;
}

/* What he says, in a bubble (its words may have \n); the tail points to (tx, ty). Returns where it is. */
static rect_t bubble_size(const char *t)
{
    char line[96];
    int w = 0, n = 0;
    cv_font(kFontSans, 15, 0);
    for (; *t; n++) {
        int k = 0;
        for (; *t && *t != '\n'; t++)
            if (k < (int)sizeof line - 1)
                line[k++] = *t;
        line[k] = 0;
        t += *t == '\n';
        w = MAX(w, cv_width(line));
    }
    return R(0, 0, w + 36, n * 21 + 22);
}
static void bubble(rect_t r, const char *t, int tx, int ty)
{
    int mid = MIN(MAX(tx, r.x + 26), r.x + r.w - 26);
    for (int pass = 0; pass < 2; pass++) {
        cv_begin();
        cv_round(r.x * 16, r.y * 16, r.w * 16, r.h * 16, 14 * 16);
        if (ty > r.y + r.h)
            cv_pt((mid - 11) * 16, (r.y + r.h - 1) * 16), cv_pt((mid + 11) * 16, (r.y + r.h - 1) * 16), cv_pt(tx * 16, ty * 16), cv_close();
        else if (ty < r.y)
            cv_pt((mid - 11) * 16, (r.y + 1) * 16), cv_pt((mid + 11) * 16, (r.y + 1) * 16), cv_pt(tx * 16, ty * 16), cv_close();
        else {
            int x = tx < r.x ? r.x + 1 : r.x + r.w - 1, y = MIN(MAX(ty, r.y + 22), r.y + r.h - 22);
            cv_pt(x * 16, (y - 10) * 16), cv_pt(x * 16, (y + 10) * 16), cv_pt(tx * 16, ty * 16), cv_close();
        }
        if (!pass)
            cv_fill_at(0x140a30, 0x140a30, 50, 16, 64);
        else
            cv_fill(0xffffff, 0xf7f4ff);
    }
    char line[96];
    cv_font(kFontSans, 15, 0);
    for (int y = r.y + 27; *t; y += 21) {
        int k = 0;
        for (; *t && *t != '\n'; t++)
            if (k < (int)sizeof line - 1)
                line[k++] = *t;
        line[k] = 0;
        t += *t == '\n';
        cv_text(r.x + 18, y, line, INK);
    }
}

/* ---- the pictures to choose from: each on a disc, in a square of 128 ------- */
static int fx, fy, fs;                          /* its top left; its size */
static int U(int v) { return v * fs / 8; }       /* of 128ths, in sixteenths of a pixel */
static void fe(int x, int y, int rx, int ry, uint32_t a, uint32_t b)
{
    cv_begin(), cv_ellipse(fx * 16 + U(x), fy * 16 + U(y), U(rx), U(ry)), cv_fill(a, b);
}
static void fb_(int x, int y, int w, int h, int r, uint32_t a, uint32_t b)
{
    cv_begin(), cv_round(fx * 16 + U(x), fy * 16 + U(y), U(w), U(h), U(r)), cv_fill(a, b);
}
static void fl(int x0, int y0, int x1, int y1, int w, uint32_t c)
{
    cv_begin(), cv_line(fx * 16 + U(x0), fy * 16 + U(y0), fx * 16 + U(x1), fy * 16 + U(y1), U(w)), cv_fill(c, c);
}
static void fp(uint32_t a, uint32_t b, int n, const int8_t *xy)     /* corners */
{
    cv_begin();
    for (int i = 0; i < n; i++)
        cv_pt(fx * 16 + U(xy[i * 2]), fy * 16 + U(xy[i * 2 + 1]));
    cv_close(), cv_fill(a, b);
}
#define FP(a, b, ...) fp(a, b, (int)sizeof((const int8_t[]){ __VA_ARGS__ }) / 2, (const int8_t[]){ __VA_ARGS__ })
#undef U
#define U(v) ((v) * fs / 8)
static void face(int i, int x, int y, int size)
{
    static const uint32_t back[FACES][2] = {
        { 0x8a6cf0, 0x4a2aa8 }, { 0x3b4a9a, 0x141a48 }, { 0x9be0b0, 0x3a9a78 }, { 0xa8d8ff, 0x4a8ad8 }, { 0xffd9a0, 0xe89048 }, { 0xff9aa8, 0xc83a68 },
        { 0x5a3a98, 0x1c1048 }, { 0xffe48a, 0xe0a830 }, { 0xa0e4f4, 0x3a94c8 }, { 0xc8b0ff, 0x7a58d8 }, { 0xffc0d8, 0xe06898 }, { 0xffb080, 0xd85848 },
    };
    fx = x, fy = y, fs = size;
    fe(64, 64, 64, 64, back[i][0], back[i][1]);
    switch (i) {
    case 0:                                     /* Edwin */
        FP(0x2a2634, 0x2a2634, 33, 52, 35, 18, 58, 38), FP(0x2a2634, 0x2a2634, 95, 52, 93, 18, 70, 38);
        FP(0xe08aa0, 0xe08aa0, 38, 44, 39, 27, 50, 38), FP(0xe08aa0, 0xe08aa0, 90, 44, 89, 27, 78, 38);
        fe(64, 62, 36, 31, 0x383244, 0x16131e);
        fe(50, 57, 9, 10, 0xf4f08a, 0xa8d048), fe(78, 57, 9, 10, 0xf4f08a, 0xa8d048);
        fe(51, 57, 3, 8, 0x14101c, 0x14101c), fe(77, 57, 3, 8, 0x14101c, 0x14101c);
        fe(48, 53, 2, 2, 0xffffff, 0xffffff), fe(75, 53, 2, 2, 0xffffff, 0xffffff);
        FP(0xe08aa0, 0xe08aa0, 59, 70, 69, 70, 64, 76);
        fl(44, 73, 24, 70, 1, 0xd8d0e8), fl(44, 77, 25, 80, 1, 0xd8d0e8), fl(84, 73, 104, 70, 1, 0xd8d0e8), fl(84, 77, 103, 80, 1, 0xd8d0e8);
        fe(64, 101, 14, 9, 0xffffff, 0xe0dcf0);
        break;
    case 1:                                     /* the moon */
        cv_begin(), cv_ellipse(fx * 16 + U(64), fy * 16 + U(64), U(38), U(38)), cv_fill(0xfff6d0, 0xf0d080);
        fe(80, 54, 32, 32, 0x343f8c, 0x1e2660);
        fe(88, 36, 3, 3, 0xffffff, 0xffffff), fe(100, 60, 2, 2, 0xffffff, 0xffffff), fe(82, 74, 2, 2, 0xffffff, 0xffffff), fe(40, 20, 2, 2, 0xffffff, 0xffffff), fe(96, 88, 3, 3, 0xffffff, 0xffffff);
        break;
    case 2:                                     /* a daisy */
        for (int k = 0; k < 8; k++) {
            int a = k * 32;
            cv_begin(), cv_line(fx * 16 + U(64) + U(20) * cv_cos(a) / 4096, fy * 16 + U(64) + U(20) * cv_sin(a) / 4096, fx * 16 + U(64) + U(34) * cv_cos(a) / 4096, fy * 16 + U(64) + U(34) * cv_sin(a) / 4096, U(20)), cv_fill(0xffffff, 0xeceafc);
        }
        fe(64, 64, 16, 16, 0xffdc50, 0xf0a020);
        break;
    case 3:                                     /* a football */
        fe(64, 66, 38, 38, 0xffffff, 0xd4d8e4);
        FP(0x2c2c38, 0x14141c, 64, 52, 78, 62, 73, 78, 55, 78, 50, 62);
        fl(64, 52, 64, 32, 3, 0x2c2c38), fl(78, 62, 97, 55, 3, 0x2c2c38), fl(73, 78, 85, 95, 3, 0x2c2c38), fl(55, 78, 43, 95, 3, 0x2c2c38), fl(50, 62, 31, 55, 3, 0x2c2c38);
        FP(0x2c2c38, 0x2c2c38, 54, 30, 74, 30, 64, 38), FP(0x2c2c38, 0x2c2c38, 99, 46, 101, 66, 92, 57), FP(0x2c2c38, 0x2c2c38, 29, 46, 27, 66, 36, 57);
        break;
    case 4:                                     /* a cup of tea */
        fe(88, 70, 15, 14, 0xffffff, 0xd8e4f4);
        fe(88, 70, 8, 7, 0xf0ac68, 0xeea25c);
        fb_(34, 50, 54, 46, 14, 0xffffff, 0xd8e4f4), fb_(34, 50, 54, 16, 7, 0xffffff, 0xffffff);
        fe(61, 56, 23, 5, 0xb8703c, 0x8a4a20);
        fb_(34, 74, 54, 6, 2, 0x5a7ce0, 0x5a7ce0);
        fl(52, 42, 55, 34, 4, 0xfff4e4), fl(55, 34, 51, 27, 4, 0xfff4e4), fl(69, 42, 72, 34, 4, 0xfff4e4), fl(72, 34, 68, 27, 4, 0xfff4e4);
        break;
    case 5:                                     /* a record */
        fe(64, 64, 42, 42, 0x34303c, 0x0c0a10);
        for (int k = 0; k < 3; k++)
            fe(64, 64, 37 - k * 6, 37 - k * 6, 0x48424e, 0x2c2832), fe(64, 64, 36 - k * 6, 36 - k * 6, 0x2a2630, 0x100e14);
        fe(64, 64, 15, 15, 0xffd060, 0xf08838), fe(64, 64, 3, 3, 0x1c1820, 0x1c1820);
        break;
    case 6:                                     /* a rocket */
        FP(0xff9050, 0xffe070, 56, 88, 72, 88, 64, 112);
        FP(0xf05068, 0xc02848, 48, 66, 48, 90, 34, 94), FP(0xf05068, 0xc02848, 80, 66, 80, 94 - 4, 94, 94);
        fe(64, 56, 17, 36, 0xffffff, 0xc4cce4);
        cv_begin(), cv_pt(fx * 16 + U(64), fy * 16 + U(18)), cv_curve(fx * 16 + U(72), fy * 16 + U(23), fx * 16 + U(77), fy * 16 + U(31), fx * 16 + U(79), fy * 16 + U(40)), cv_pt(fx * 16 + U(49), fy * 16 + U(40)), cv_curve(fx * 16 + U(51), fy * 16 + U(31), fx * 16 + U(56), fy * 16 + U(23), fx * 16 + U(64), fy * 16 + U(18)), cv_close(), cv_fill(0xf05068, 0xd03858);
        fe(64, 55, 9, 9, 0x3858a8, 0x3858a8), fe(64, 55, 7, 7, 0x9ce4ff, 0x4aa0e0);
        fe(28, 40, 2, 2, 0xffffff, 0xffffff), fe(100, 50, 2, 2, 0xffffff, 0xffffff), fe(36, 72, 2, 2, 0xffffff, 0xffffff), fe(94, 28, 3, 3, 0xffffff, 0xffffff);
        break;
    case 7:                                     /* a snail */
        fb_(26, 82, 76, 14, 7, 0xb8e070, 0x7ab040);
        fl(92, 86, 96, 58, 9, 0x9acc58), fl(95, 60, 90, 44, 3, 0x9acc58), fl(97, 60, 104, 46, 3, 0x9acc58), fe(90, 43, 4, 4, 0xffffff, 0xffffff), fe(104, 45, 4, 4, 0xffffff, 0xffffff), fe(91, 43, 2, 2, 0x202020, 0x202020), fe(105, 45, 2, 2, 0x202020, 0x202020);
        fe(58, 62, 28, 28, 0xf08878, 0xb83c58), fe(60, 64, 20, 20, 0xffc0a0, 0xe87868), fe(57, 66, 13, 13, 0xf08878, 0xc84c60), fe(59, 67, 6, 6, 0xffc8b0, 0xffb098);
        break;
    case 8:                                     /* a boat */
        fl(62, 26, 62, 82, 4, 0x8a5a38);
        FP(0xffffff, 0xe8ecf8, 66, 28, 66, 76, 96, 76), FP(0xff7868, 0xe04858, 58, 36, 58, 76, 36, 76);
        FP(0xa86a40, 0x6c3c20, 28, 82, 100, 82, 88, 98, 40, 98);
        for (int k = 0; k < 4; k++)
            fe(37 + k * 18, 101, 11, 4, 0xe8f8ff, 0xc0e8f8);
        break;
    case 9:                                     /* a friendly robot */
        fl(64, 34, 64, 24, 4, 0xe8ecf8), fe(64, 22, 5, 5, 0xffd860, 0xf0a030);
        fb_(26, 54, 10, 20, 4, 0xffd860, 0xf0a030), fb_(92, 54, 10, 20, 4, 0xffd860, 0xf0a030);
        fb_(34, 34, 60, 56, 14, 0xffffff, 0xc4cce8), fb_(41, 44, 46, 30, 10, 0x1c2048, 0x10122c);
        fe(53, 57, 5, 6, 0x60f0e0, 0x60f0e0), fe(75, 57, 5, 6, 0x60f0e0, 0x60f0e0), fl(58, 67, 70, 67, 2, 0x60f0e0);
        fb_(50, 92, 28, 10, 4, 0xe8ecf8, 0xa8b4d8);
        break;
    case 10:                                    /* an umbrella */
        fl(64, 30, 64, 94, 4, 0x6a4028);
        fl(64, 94, 68, 101, 4, 0x6a4028), fl(68, 101, 75, 101, 4, 0x6a4028), fl(75, 101, 78, 95, 4, 0x6a4028);
        cv_begin(), cv_arc(fx * 16 + U(64), fy * 16 + U(64), U(42), U(38), 128, 256), cv_close(), cv_fill(0x9a78f0, 0x6a48d0);
        cv_begin(), cv_arc(fx * 16 + U(64), fy * 16 + U(64), U(16), U(38), 128, 256), cv_close(), cv_fill(0xffe48a, 0xf4bc50);
        for (int k = 0; k < 4; k++) {
            static const int8_t at[] = { 35, 54, 74, 93 };
            fe(at[k], 65, k == 0 || k == 3 ? 13 : 8, 4, back[10][0], cv_mix(back[10][0], back[10][1], 128));
        }
        break;
    default:                                    /* a balloon */
        fl(50, 76, 56, 94, 2, 0x7a4828), fl(78, 76, 72, 94, 2, 0x7a4828);
        fe(64, 52, 32, 33, 0xffffff, 0xe8e0f4), fe(64, 52, 20, 33, 0x6ac8f0, 0x3a80d0), fe(64, 52, 8, 33, 0xffffff, 0xe8e0f4);
        fb_(54, 92, 20, 14, 4, 0xc88850, 0x8a5028);
    }
}

/* ---- the card, and what is on it ------------------------------------------- */
enum { GO = 1, BACK, SKIP, RESTART, SHUTDOWN, SCAN, FIELD = 10, TICK = 20, FACE = 30, LOOK_ = 60, NET = 100, NET_UP = 120, NET_DOWN };
static struct { rect_t r; int id; } spot[64];
static int nspot, over;                         /* the one under the pointer */
static rect_t card;
static void spot_add(rect_t r, int id) { if (nspot < (int)ARRAY_SIZE(spot)) spot[nspot].r = r, spot[nspot++].id = id; }
static int spot_at(int x, int y)
{
    for (int i = nspot; i-- > 0;)
        if (rect_contains(spot[i].r, x, y))
            return spot[i].id;
    return 0;
}

static void disc(int x16, int y16, int r16, uint32_t a, uint32_t b) { cv_begin(), cv_ellipse(x16, y16, r16, r16), cv_fill(a, b); }
static void box_a(rect_t r, int rad, uint32_t a, uint32_t b, int alpha)
{
    cv_begin(), cv_round(r.x * 16, r.y * 16, r.w * 16, r.h * 16, rad * 16), cv_fill_at(a, b, alpha, 0, 0);
}
static void page_begin(int w, int h, int y)
{
    memcpy(cv_px, sky, bytes);
    nspot = 0;
    card = R((W - w) / 2, y, w, h);
    for (int i = 9; i > 0; i -= 2)              /* a soft shadow */
        box_a(R(card.x - i, card.y - i + 7, card.w + i * 2, card.h + i * 2), 20 + i, 0x140a30, 0x140a30, 12);
    box_a(card, 20, 0xffffff, 0xf4f0ff, 236);
}
static void button(int x, int y, int w, const char *t, int id, bool main)
{
    rect_t r = R(x, y, w, 34);
    bool on = over == id;
    if (main) {
        box_a(R(r.x, r.y + 2, r.w, r.h), 17, 0x2a1060, 0x2a1060, 60);
        box_a(r, 17, on ? 0x8a68f4 : 0x7a56e8, on ? 0x5e38d4 : 0x4a26b8, 255);
        box_a(R(r.x + 8, r.y + 2, r.w - 16, 14), 7, 0xffffff, 0xffffff, 46);
    } else {
        box_a(r, 17, 0xc4bce0, 0xb0a6d4, 255);
        box_a(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 16, on ? 0xf4f0ff : 0xffffff, on ? 0xe0d8fc : 0xece8f8, 255);
    }
    cv_font(kFontSans, 14, 1);
    cv_centre(r.x + w / 2, r.y + 22, t, main ? 0xffffff : 0x3a2c70);
    spot_add(r, id);
}
static void tick(int x, int y, const char *t, bool on, int id)
{
    rect_t r = R(x, y, 18, 18);
    box_a(r, 5, over == id ? 0x8a68f4 : 0xa89cd0, over == id ? 0x6a48d8 : 0x9488c0, 255);
    box_a(R(x + 1, y + 1, 16, 16), 4, on ? 0x7a56e8 : 0xffffff, on ? 0x5230c0 : 0xf4f0ff, 255);
    if (on)
        cv_stroke(x + 4, y + 9, x + 7, y + 12, 34, 0xffffff), cv_stroke(x + 7, y + 12, x + 13, y + 5, 34, 0xffffff);
    cv_font(kFontSans, 13, 0);
    cv_text(x + 27, y + 14, t, INK);
    spot_add(R(x - 4, y - 4, 40 + cv_width(t), 26), id);
}

/* one line of typing */
struct field { char *t; int cap; const char *what; bool secret; rect_t r; };
static struct field field[3];
static int nfield, focus;
static void field_draw(int i, int x, int y, int w)
{
    struct field *f = &field[i];
    f->r = R(x, y, w, 32);
    bool on = focus == i;
    if (on)
        box_a(R(x - 3, y - 3, w + 6, 38), 11, 0x8a68f4, 0x8a68f4, 90);
    box_a(f->r, 8, on ? 0x6a48d8 : 0xb0a6d4, on ? 0x6a48d8 : 0xb0a6d4, 255);
    box_a(R(x + 1, y + 1, w - 2, 30), 7, 0xffffff, 0xffffff, 255);
    int n = (int)strlen(f->t), at = x + 11;
    cv_font(kFontSans, 15, 0);
    if (!n) {
        if (f->what)
            cv_text(at + (on ? 5 : 0), y + 21, f->what, 0xa49cb8);
    } else if (f->secret) {
        int from = MAX(n * 13 - (w - 30), 0) / 13;
        for (int k = from; k < n; k++, at += 13)
            disc(at * 16 + 80, (y + 16) * 16, 72, INK, INK);
    } else {
        const char *s = f->t;
        while (cv_width(s) > w - 26)
            s++;
        cv_text(at, y + 21, s, INK);
        at += cv_width(s);
    }
    if (on)
        cv_rect(at + 1, y + 8, 2, 17, INDIGO);
    spot_add(f->r, FIELD + i);
}
static bool field_key(uint8_t ch)
{
    if (focus < 0 || focus >= nfield)
        return false;
    struct field *f = &field[focus];
    size_t n = strlen(f->t);
    if (ch == 8 && n)
        f->t[n - 1] = 0;
    else if (ch >= 32 && ch != 127 && (int)n < f->cap - 1)
        f->t[n] = (char)ch, f->t[n + 1] = 0;
    else
        return false;
    return true;
}
static void title(const char *a, const char *b)
{
    cv_font(kFontSans, 26, 1);
    cv_centre(card.x + card.w / 2, card.y + 48, a, INK);
    cv_font(kFontSans, 14, 0);
    cv_centre(card.x + card.w / 2, card.y + 74, b, SOFT);
}

/* ---- what has been chosen -------------------------------------------------- */
enum page { P_YOU, P_PASS, P_LOOK, P_WIFI, P_DONE, PAGES };
static char my_name[NAME_MAX], pass1[PASS_MAX], pass2[PASS_MAX], my_hint[HINT_MAX], wifi_pass[65], note[120];
static bool note_bad, ask_start, ask_wake, keep_pass, show_pass;
static int my_face, my_look, net_top, net_on;
static struct wifi_status wf;

static const char *first_name(char *t, size_t cap, const char *name)
{
    size_t n = 0;
    for (; name[n] && name[n] != ' ' && n < cap - 1; n++)
        t[n] = name[n];
    t[n] = 0;
    return t;
}
static const char *part_of_day(void)
{
    DateTimeRec d;
    SecondsToDate(clock_now(), &d);
    return d.hour < 5 ? "You're up late" : d.hour < 12 ? "Good morning" : d.hour < 18 ? "Good afternoon" : "Good evening";
}

static const char *ed_line(enum page p)
{
    static char t[160];
    char n[NAME_MAX];
    switch (p) {
    case P_YOU:  return "Hello! I'm Edwin. I live here.\nWho are you, then?";
    case P_PASS:
        ksnprintf(t, sizeof t, "%s. Good name. You don't need a\npassword, but I won't look. Much.", first_name(n, sizeof n, my_name)[0] ? n : "Mysterious");
        return t;
    case P_LOOK: return "Pick something that goes with black fur.";
    case P_WIFI: return wf.state == WIFI_CONNECTED ? "Ooh, we're online. Look up fish." : "This is how the internet gets in.\nI'd have used the cat flap.";
    default:     return "That's that done. Come on,\nI'll show you round!";
    }
}

static void page_paint(enum page p, bool first)
{
    int ch = 430, cy = MAX((H - ch) / 2 + 52, 190);
    if (cy + ch > H - 8)
        cy = H - 8 - ch;
    page_begin(620, ch, cy);
    int x = card.x + 40, y = card.y + 98, w = card.w - 80;
    nfield = 0;
    char t[160], n[NAME_MAX];
    switch (p) {
    case P_YOU:
        title(first ? "Who's using this computer?" : "Name and picture", "Your name, and a picture to go with it.");
        field[nfield] = (struct field){ my_name, NAME_MAX, "Your name", false, { 0 } };
        field_draw(nfield++, x + 100, y, w - 200);
        for (int i = 0; i < FACES; i++) {
            int fx0 = card.x + card.w / 2 - 3 * 86 + i % 6 * 86 + 9, fy0 = y + 54 + i / 6 * 84;
            if (i == my_face)
                disc((fx0 + 34) * 16, (fy0 + 34) * 16, 40 * 16, INDIGO, INDIGO), disc((fx0 + 34) * 16, (fy0 + 34) * 16, 37 * 16, 0xffffff, 0xffffff);
            else if (over == FACE + i)
                disc((fx0 + 34) * 16, (fy0 + 34) * 16, 38 * 16, 0xcfc4f4, 0xcfc4f4);
            face(i, fx0, fy0, 68);
            spot_add(R(fx0, fy0, 68, 68), FACE + i);
        }
        tick(x + 90, y + 236, "Show the login screen when the computer starts", ask_start, TICK);
        break;
    case P_PASS:
        title("A password, if you want one", "Leave it empty, and a click lets you in.");
        face(my_face, card.x + 54, y + 14, 110);
        field[0] = (struct field){ pass1, PASS_MAX, keep_pass ? "The same as before" : "Password", !show_pass, { 0 } };
        field[1] = (struct field){ pass2, PASS_MAX, keep_pass ? "The same as before" : "The same again", !show_pass, { 0 } };
        field[2] = (struct field){ my_hint, HINT_MAX, "A hint, in case you forget it", false, { 0 } };
        nfield = 3;
        for (int i = 0; i < 3; i++)
            field_draw(i, card.x + 200, y + i * 44, 360);
        tick(card.x + 202, y + 140, "Show what I type", show_pass, TICK + 1);
        tick(card.x + 202, y + 168, "Ask for it after the screen saver too", ask_wake, TICK + 2);
        if (keep_pass)
            tick(card.x + 202, y + 196, "Take the password away", false, TICK + 3);
        cv_font(kFontSans, 12, 0);
        cv_centre(card.x + card.w / 2, y + 244, "It keeps people out of your desktop. It doesn't scramble the files on the card.", SOFT);
        break;
    case P_LOOK: {
        title("Pick a look", "You can change it any time, in the Indigo Menu, under Settings.");
        int cols = 6, cw = (card.w - 24) / cols;
        for (int i = 0; i < theme_count() && i < 18; i++) {
            const uint32_t *v = appearpanel_view(i);
            int x0 = card.x + 12 + i % cols * cw + (cw - 88) / 2, y0 = y - 6 + i / cols * 86;
            if (i == my_look || over == LOOK_ + i)
                box_a(R(x0 - 4, y0 - 4, 96, 68), 7, i == my_look ? INDIGO : 0xcfc4f4, i == my_look ? INDIGO : 0xcfc4f4, 255);
            for (int j = 0; v && j < 60; j++)
                for (int k = 0; k < 88; k++)
                    cv_set(x0 + k, y0 + j, v[j * 88 + k]);
            cv_font(kFontSans, 11, i == my_look);
            cv_centre(x0 + 44, y0 + 74, theme_at(i)->name, i == my_look ? INDIGO : INK);
            spot_add(R(x0 - 4, y0 - 4, 96, 82), LOOK_ + i);
        }
        break;
    }
    case P_WIFI: {
        wifi_get_status(&wf);
        bool joined = wf.state == WIFI_CONNECTED;
        if (joined)
            ksnprintf(t, sizeof t, "You're connected to %s.", wf.ssid);
        title("Wi-Fi", joined ? t : "Choose your network, then type its password.");
        rect_t l = R(card.x + 60, y - 6, card.w - 120, 168);
        box_a(l, 8, 0xb0a6d4, 0xb0a6d4, 255), box_a(R(l.x + 1, l.y + 1, l.w - 2, l.h - 2), 7, 0xffffff, 0xffffff, 255);
        net_top = MAX(MIN(net_top, wf.nbss - 6), 0);
        for (int i = net_top; i < wf.nbss && i < net_top + 6; i++) {
            rect_t r = R(l.x + 4, l.y + 3 + (i - net_top) * 27, l.w - 8, 27);
            bool on = i == net_on;
            if (on || over == NET + i - net_top)
                box_a(r, 6, on ? 0x7a56e8 : 0xece6ff, on ? 0x5e3ad0 : 0xe4dcff, 255);
            cv_font(kFontSans, 14, on);
            cv_text(r.x + 12, r.y + 19, wf.bss[i].ssid[0] ? wf.bss[i].ssid : "(no name)", on ? 0xffffff : INK);
            int bars = wf.bss[i].rssi > -55 ? 4 : wf.bss[i].rssi > -67 ? 3 : wf.bss[i].rssi > -78 ? 2 : 1;
            for (int k = 0; k < 4; k++)
                cv_rect(r.x + r.w - 34 + k * 6, r.y + 19 - k * 3, 4, 3 + k * 3, k < bars ? on ? 0xffffff : INDIGO : on ? 0x9a80ec : 0xd8d0ec);
            if (wf.bss[i].security != WIFI_OPEN) {
                uint32_t c = on ? 0xffffff : SOFT;
                box_a(R(r.x + r.w - 54, r.y + 12, 11, 8), 2, c, c, 255);
                cv_stroke(r.x + r.w - 52, r.y + 12, r.x + r.w - 52, r.y + 8, 24, c), cv_stroke(r.x + r.w - 46, r.y + 12, r.x + r.w - 46, r.y + 8, 24, c), cv_stroke(r.x + r.w - 52, r.y + 8, r.x + r.w - 46, r.y + 8, 24, c);
            }
            spot_add(r, NET + i - net_top);
        }
        if (!wf.nbss) {
            cv_font(kFontSans, 14, 0);
            cv_centre(l.x + l.w / 2, l.y + 88, wf.scanning ? "Looking for networks..." : "No networks were found. Is the router on?", SOFT);
        }
        if (wf.nbss > 6)
            button(l.x + l.w - 250, l.y + l.h + 52, 76, "More", net_top + 6 < wf.nbss ? NET_DOWN : NET_UP, false);
        field[0] = (struct field){ wifi_pass, sizeof wifi_pass, "Password", !show_pass, { 0 } };
        nfield = 1;
        field_draw(0, l.x, l.y + l.h + 12, l.w - 160);
        button(l.x + l.w - 146, l.y + l.h + 11, 146, wf.state == WIFI_JOINING ? "Joining..." : "Join", NET - 1, false);
        tick(l.x + 4, l.y + l.h + 58, "Show what I type", show_pass, TICK + 1);
        button(l.x + l.w - 146, l.y + l.h + 52, 146, "Look Again", SCAN, false);
        break;
    }
    default:
        ksnprintf(t, sizeof t, first_name(n, sizeof n, my_name)[0] ? "You're all set, %s" : "You're all set", n);
        title(t, first ? "Welcome to Ninefold OS " NINEFOLD_VERSION "." : "That's been saved.");
        face(my_face, card.x + card.w / 2 - 80, card.y + 100, 160);
        cv_font(kFontSans, 14, 0);
        if (first) {
            cv_centre(card.x + card.w / 2, card.y + 300, "Edwin would like to show you where everything is.", INK);
            cv_centre(card.x + card.w / 2, card.y + 322, "It takes a minute, and he has been practising.", SOFT);
        }
    }
    if (note[0]) {
        cv_font(kFontSans, 13, 1);
        cv_centre(card.x + card.w / 2, card.y + card.h - 62, note, note_bad ? BAD : 0x2e7d4f);
    }
    int by = card.y + card.h - 50, last = first ? P_DONE : P_PASS;
    if (p == P_DONE) {
        button(card.x + card.w / 2 + 8, by, 170, first ? "Show Me Round" : "Done", GO, true);
        if (first)
            button(card.x + card.w / 2 - 178, by, 170, "No, Thank You", SKIP, false);
    } else {
        button(card.x + card.w - 160, by, 130, (int)p == last ? "Save" : p == P_WIFI && wf.state != WIFI_CONNECTED ? "Not Now" : "Continue", GO, true);
        button(card.x + 30, by, 110, p > P_YOU ? "Back" : first ? "Skip All" : "Cancel", p > P_YOU ? BACK : SKIP, false);
        for (int i = 0, k = first ? 4 : 2; i < k; i++)
            disc((card.x + card.w / 2 - k * 9 + i * 18 + 9) * 16, (by + 17) * 16, i == (int)p ? 72 : 52, i == (int)p ? INDIGO : 0xc8bee4, i == (int)p ? INDIGO : 0xc8bee4);
    }
    if (ed.ms)                                  /* he says it when he is there */
        return;
    rect_t b = bubble_size(ed_line(p));         /* and what Edwin thinks */
    int ex = card.x + card.w - 110;
    b.x = MAX(ex - ED_W / 2 - 20 - b.w, 10), b.y = MAX(card.y - 110 + (64 - b.h) / 2, 6);
    bubble(b, ed_line(p), ex - 62, card.y - 84);
}

/* ---- the opening ----------------------------------------------------------- */
enum { BLOOM = 11429 };                         /* ms: bar 4 of the tune (tools/welcomemusic.py) */
static const uint32_t nine[9][2] = {
    { 0x7a5cf0, 0x4a2ab8 }, { 0x9a58e8, 0x6c30b8 }, { 0xc050d8, 0x8a2aa8 }, { 0xe04cb0, 0xa82a80 }, { 0xf45a84, 0xc03058 },
    { 0xfa7858, 0xd04a30 }, { 0xfc9c48, 0xd87020 }, { 0xfcc048, 0xe09820 }, { 0xfce068, 0xe4b430 },
};
static void tile(int x16, int y16, int half16, int turn, const uint32_t *c, int alpha)        /* turn: 256ths */
{
    int cs = cv_cos(turn), sn = cv_sin(turn), r = half16 / 3, h = half16;
    const int8_t at[4][2] = { { 1, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 } };
    for (int pass = 0; pass < 3; pass++) {
        if (pass == 2)
            h = half16 * 3 / 5;
        cv_begin();
        for (int k = 0; k < 4; k++)
            for (int a = -64 + k * 64; a <= k * 64; a += 16) {
                int px = at[k][0] * (h - r) + r * cv_cos(a) / 4096, py = at[k][1] * (h - r) + r * cv_sin(a) / 4096;
                cv_pt(x16 + (px * cs - py * sn) / 4096, y16 + (px * sn + py * cs) / 4096);
            }
        cv_close();
        if (!pass)
            cv_fill_at(0x080418, 0x080418, alpha / 4, 24, 80);
        else if (pass == 1)
            cv_fill_at(c[0], c[1], alpha, 0, 0);
        else
            cv_fill_at(0xffffff, 0xffffff, alpha / 8, 0, 0);
    }
}
static void logo_over(const uint32_t *px, int x, int y, int alpha)    /* with light behind it */
{
    int cx = x + BOOT_LOGO_W / 2, cy = y + BOOT_LOGO_H / 2, rx = 380, ry = 260;
    for (int j = MAX(cy - ry, 0); j < MIN(cy + ry, H); j++)
        for (int i = MAX(cx - rx, 0); i < MIN(cx + rx, W); i++) {
            int dx = (i - cx) * 256 / rx, dy = (j - cy) * 256 / ry, d = 256 - (dx * dx + dy * dy) / 256;
            uint32_t *at = &cv_px[j * W + i];
            if (d > 0)
                blend(at, at, (const uint32_t[]){ 0xffffffff }, 1, MIN(d * 5 / 4, 224) * alpha / 256);
            int lx = i - x, ly = j - y;
            if (lx >= 0 && ly >= 0 && lx < BOOT_LOGO_W && ly < BOOT_LOGO_H) {
                uint32_t c = px[ly * BOOT_LOGO_W + lx], m = __builtin_bswap32(c & 0xffffff);
                if (c >> 24)
                    blend(at, at, &m, 1, (int)(c >> 24) * alpha / 255);
            }
        }
}
static void opening(void)
{
    static uint16_t star[90][2];
    uint32_t *logo = kmalloc(BOOT_LOGO_W * BOOT_LOGO_H * 4);
    if (!logo)
        return;
    bootscreen_logo(logo);
    for (int y = 0; y < H; y++) {               /* night */
        uint32_t c = y < H * 3 / 4 ? cv_mix(0x07041a, 0x1c1050, y * 341 / H) : cv_mix(0x1c1050, 0x50267c, (y - H * 3 / 4) * 1024 / H);
        for (int x = 0; x < W; x++)
            old[y * W + x] = __builtin_bswap32(c);
    }
    for (int i = 0; i < 90; i++)
        star[i][0] = (uint16_t)cv_rand(W), star[i][1] = (uint16_t)cv_rand(H * 4 / 5);
    uint32_t *night = old;
    int cx = W / 2, cy = H / 2 - 20, unit = MIN(W, H) / 20;
    uint64_t t0 = timer_us();
    struct key k;
    while (next_key(&k))
        ;
    bool quick = false;
    for (;;) {
        uint64_t now = timer_us();
        int t = (int)((now - t0) / 1000);
        while (next_key(&k))
            quick = true;
        if (quick || t > BLOOM + 7200)
            break;
        int day = ease((t - 8600) * 256 / 4200);
        blend(cv_px, night, sky, W * H, day);
        for (int i = 0; i < 90 && day < 256; i++) {
            int a = (cv_sin(t / 14 + i * 37) + 4096) / 32 * (256 - day) / 256, r = 10 + i % 3 * 7;
            cv_begin(), cv_ellipse(star[i][0] * 16, star[i][1] * 16, r, r), cv_fill_at(0xffffff, 0xffffff, MIN(a, 255) * MIN(t, 1500) / 1500, 0, 0);
        }
        if (t < BLOOM + 200) {
            int fold = ease((t - 7600) * 256 / 1900), shut = ease((t - 9900) * 256 / 1450);
            for (int i = 0; i < 9; i++) {
                int in = ease((t - 400 - i * 714) * 256 / 1700), a = i * 256 / 9 + t / 60 - 64;
                if (in <= 0)
                    continue;
                int far = unit * (26 - in * 20 / 256) * 16, bob = unit * 16 * cv_sin(t / 12 + i * 40) / 4096 / 4;
                int rx = far * cv_cos(a + (256 - in) / 4) / 4096, ry = far * cv_sin(a + (256 - in) / 4) / 4096 + bob;
                int gap = unit * 16 * 21 / 10 * (256 - shut) / 256;
                int gx = (i % 3 - 1) * gap, gy = (i / 3 - 1) * gap;
                int turn = (256 - in) / 2 + t / 40 + i * 9, to = (turn + 32) / 64 * 64;
                int half = unit * (14 + shut / 26) ;
                tile(cx * 16 + rx + (gx - rx) * fold / 256, cy * 16 + ry + (gy - ry) * fold / 256, half, turn + (to - turn) * fold / 256, nine[i], MIN(in * 2, 255));
            }
        }
        int b = t - BLOOM;
        if (b > -60) {
            int a = ease((b + 60) * 256 / 500);
            if (b > 5600)
                a = 256 - ease((b - 5600) * 256 / 1500);
            logo_over(logo, cx - BOOT_LOGO_W / 2, cy - BOOT_LOGO_H / 2, a);
            if (b >= 0 && b < 2600)             /* the nine fly out again, as petals */
                for (int i = 0; i < 27; i++) {
                    int a2 = i * 256 / 27 + i % 3 * 5, d = unit * 16 * (2 + cv_sqrt((int64_t)b * (30 + i % 3 * 16)) * (20 + i % 4 * 3) / 400);
                    tile(cx * 16 + d * cv_cos(a2) / 4096, cy * 16 + d * cv_sin(a2) / 4096 + b * b / 9000 * 16, unit * (3 + i % 3) , b / 9 + i * 20, nine[i % 9], MIN((2600 - b) / 5, 255));
                }
            if (b >= 0 && b < 900) {
                uint32_t white = 0xffffffff;
                int f = (900 - b) * (900 - b) / 4200;
                for (int i = 0; i < W * H; i++)
                    blend(&cv_px[i], &cv_px[i], &white, 1, MIN(f, 192));
            }
        }
        memcpy(shown, cv_px, bytes);
        all_dirty();
        rest(now);
    }
    kfree(logo);
}

/* ---- one page after another ------------------------------------------------ */
static rect_t page_area(void)                   /* all that a page draws beside the sky */
{
    return R(0, MAX(card.y - 176, 0), W, H);
}
static bool page_ok(enum page p)                /* may it be left? */
{
    note[0] = 0;
    if (p == P_PASS && (pass1[0] || pass2[0]) && strcmp(pass1, pass2)) {
        ksnprintf(note, sizeof note, "Those two aren't the same. Try them again?");
        note_bad = true;
        focus = 1;
        return false;
    }
    return true;
}
static void save_who(void)
{
    char v[8];
    int k = (int)strlen(my_name);
    while (k && my_name[k - 1] == ' ')
        my_name[--k] = 0;
    settings_set("user.name", my_name);
    ksnprintf(v, sizeof v, "%d", my_face + 1);
    settings_set("user.picture", v);
    settings_set("user.hint", my_hint);
    settings_set("login", ask_start ? "on" : "off");
    settings_set("login.wake", ask_wake ? "on" : "off");
    if (!keep_pass || pass1[0])
        password_set(pass1);
    crypto_wipe(pass1, sizeof pass1), crypto_wipe(pass2, sizeof pass2);
}
static void join(void)
{
    if (net_on < 0 || net_on >= wf.nbss) {
        ksnprintf(note, sizeof note, "Click on your network first.");
        note_bad = true;
        return;
    }
    size_t n = strlen(wifi_pass);
    if (wf.bss[net_on].security != WIFI_OPEN && n != 64 && (n < 8 || n > 63)) {
        ksnprintf(note, sizeof note, "A Wi-Fi password has at least 8 letters.");
        note_bad = true;
        return;
    }
    note[0] = 0;
    settings_set("wifi.ssid", wf.bss[net_on].ssid);
    settings_set("wifi.password", wifi_pass);
    settings_save();
    wifi_request_join(wf.bss[net_on].ssid, wifi_pass);
}

/* true: all of it was gone through; false: skipped. go: he is to show round. */
static bool pages(bool first, bool *round)
{
    enum page p = P_YOU;
    bool paint = true, whole = true, walked = true;
    int state = -1, found = -1;
    focus = 0, over = 0, note[0] = 0, net_on = -1, net_top = 0, show_pass = false;
    ed.pose = PET_SIT, ed.was = R(0, 0, 0, 0), ed.ms = 0;
    ed.ms = 1;
    page_paint(p, first);
    cross(first ? 700 : 300);
    ed.y = card.y + 2, ed.flip = false;
    ed.x = card.x + 30;
    ed_go(card.x + card.w - 110, card.y + 2, false);
    wifi_get_status(&wf);
    for (;;) {
        uint64_t now = timer_us();
        struct key k;
        int id = 0;
        Point m = em_mouse();
        int o = spot_at(m.h, m.v);
        if (o != over)
            over = o, paint = true;
        while (!id && next_key(&k)) {
            paint = true;
            if (k.click) {
                id = spot_at(k.x, k.y);
            } else if (k.ch == '\r' || k.ch == 3) {
                id = p == P_WIFI && focus == 0 && wifi_pass[0] && wf.state != WIFI_CONNECTED && wf.state != WIFI_JOINING ? NET - 1 : GO;
            } else if (k.ch == 27) {
                id = p > P_YOU && p < P_DONE ? BACK : !first || p == P_DONE ? SKIP : 0;
            } else if (k.ch == '\t') {
                focus = nfield ? (focus + (k.mods & shiftKey ? nfield - 1 : 1)) % nfield : 0;
            } else if (k.ch >= 0x1c && k.ch <= 0x1f) {
                int by = k.ch == 0x1c ? -1 : k.ch == 0x1d ? 1 : k.ch == 0x1e ? -6 : 6;
                if (p == P_YOU)
                    my_face = (my_face + by + FACES) % FACES;
                if (p == P_LOOK)
                    my_look = (MAX(my_look, 0) + by + theme_count()) % theme_count();
                if (p == P_WIFI && wf.nbss) {
                    net_on = MIN(MAX(net_on + (by < 0 ? -1 : 1), 0), wf.nbss - 1);
                    net_top = MIN(MAX(net_top, net_on - 5), net_on);
                }
            } else if (field_key(k.ch)) {
                note[0] = 0;
            }
        }
        if (id == GO && p == P_DONE) {
            *round = first;
            return true;
        } else if (id == SKIP) {
            *round = false;
            return p == P_DONE;
        } else if (id == GO && page_ok(p)) {
            if (!first && p == P_PASS) {
                save_who();
                settings_save();
                p = P_DONE;
            } else {
                p = (enum page)(p + 1);
                if (p == P_WIFI && !wf.present)
                    p = P_DONE;
                if (p == P_DONE)
                    save_who();
            }
            if (p == P_WIFI)
                wifi_request_scan();
            whole = true;
        } else if (id == BACK) {
            p = (enum page)(p - 1);
            note[0] = 0;
            whole = true;
        } else if (id >= FIELD && id < FIELD + nfield) {
            focus = id - FIELD;
        } else if (id >= TICK && id < TICK + 4) {
            if (id == TICK)
                ask_start = !ask_start;
            else if (id == TICK + 1)
                show_pass = !show_pass;
            else if (id == TICK + 2)
                ask_wake = !ask_wake;
            else
                keep_pass = false, pass1[0] = pass2[0] = my_hint[0] = 0;
        } else if (id >= FACE && id < FACE + FACES) {
            my_face = id - FACE;
        } else if (id >= LOOK_ && id < LOOK_ + theme_count()) {
            my_look = id - LOOK_;
        } else if (id == NET - 1) {
            join();
        } else if (id >= NET && id < NET + 6) {
            net_on = id - NET + net_top;
            wifi_pass[0] = 0, note[0] = 0;
            if (net_on < wf.nbss && !strcmp(wf.bss[net_on].ssid, settings_get("wifi.ssid", "")))
                ksnprintf(wifi_pass, sizeof wifi_pass, "%s", settings_get("wifi.password", ""));
        } else if (id == NET_DOWN) {
            net_top += 6;
        } else if (id == NET_UP) {
            net_top = 0;
        } else if (id == SCAN) {
            wifi_request_scan();
            net_on = -1;
        }
        if (p == P_WIFI) {                      /* does the radio have anything to say? */
            wifi_get_status(&wf);
            int f = wf.nbss * 2 + wf.scanning;
            if (wf.nbss && net_on < 0 && !wf.scanning)
                net_on = 0;
            if ((int)wf.state != state || f != found) {
                if (wf.state == WIFI_FAILED && state == WIFI_JOINING)
                    ksnprintf(note, sizeof note, "%s.", wf.failure[0] ? wf.failure : "That didn't work"), note_bad = true;
                if (wf.state == WIFI_CONNECTED)
                    ksnprintf(note, sizeof note, "You're connected."), note_bad = false;
                state = (int)wf.state, found = f;
                paint = true;
            }
        }
        if (whole) {
            focus = 0, state = found = -1;
            page_paint(p, first);
            copy_rect(ed.was);
            cross(180);
            if (p == P_DONE)
                ed_go(card.x + card.w - 110, card.y + 1, true);
            snd_ui(SND_UI_MENU);
            whole = false, paint = false, walked = ed.ms != 0;
        } else if (paint) {
            page_paint(p, first);
            copy_rect(page_area());
            paint = false;
        }
        ed_step(now);
        paint |= walked && !ed.ms;
        walked = ed.ms != 0;
        rest(now);
    }
}

/* ---- Edwin shows round: over the real desktop ------------------------------ */
static void spotlight(const rect_t *r)
{
    bool ring = r->w > 0;
    for (int y = 0; y < H; y++) {
        int dy = y < r->y ? r->y - y : y >= r->y + r->h ? y - r->y - r->h + 1 : 0;
        for (int x = 0; x < W; x++) {
            int dx = x < r->x ? r->x - x : x >= r->x + r->w ? x - r->x - r->w + 1 : 0;
            int d = dx + dy ? cv_sqrt((int64_t)(dx * dx + dy * dy) * 256) / 16 : 0;
            uint32_t *at = &cv_px[y * W + x];
            if (ring && d >= 7 && d <= 9)
                *at = 0xffffffff;
            else if (d > 9 || !ring)
                blend(at, at, (const uint32_t[]){ __builtin_bswap32(0x140a30) }, 1, MIN(40 + d * 4, 140));
        }
    }
}
static void round_trip(const struct welcome_desk *d)
{
    struct welcome_spot s[10];
    int n = d->spots(s, (int)ARRAY_SIZE(s));
    bool dark = false;
    ed.pose = PET_SIT;
    for (int i = 0; i < n; i++) {
        memcpy(cv_px, screen.px, bytes);
        spotlight(&s[i].at);
        rect_t a = s[i].at, b = bubble_size(s[i].say);
        bool low = a.y + a.h / 2 > H / 2;
        b.h += 44, b.w = MAX(b.w, 240);         /* room for the buttons */
        int ex = MIN(MAX(a.x + a.w / 2, 120), W - 120), ey = low ? MAX(a.y - 26, 200) : MIN(a.y + a.h + 30 + ED_H, H - 30);
        if (a.w > W / 2)
            ex = W / 2;
        int side = ex > W / 2 ? -1 : 1;
        b.x = side < 0 ? ex - ED_W / 2 - 16 - b.w : ex + ED_W / 2 + 16;
        b.y = MIN(MAX(ey - ED_H + 10, 10), H - b.h - 10);
        bubble(b, s[i].say, ex + side * (ED_W / 2 - 34), ey - ED_H + 48);
        nspot = 0, over = 0;
        char t[16];
        ksnprintf(t, sizeof t, "%d of %d", i + 1, n);
        cv_font(kFontSans, 12, 0), cv_text(b.x + 18, b.y + b.h - 20, t, SOFT);
        button(b.x + b.w - 118, b.y + b.h - 44, 104, i == n - 1 ? "Off You Go" : "Next", GO, true);
        if (i < n - 1) {
            cv_font(kFontSans, 12, 0);
            int w = cv_width("Stop"), x = b.x + b.w - 130 - w;
            cv_text(x, b.y + b.h - 22, "Stop", INDIGO);
            spot_add(R(x - 8, b.y + b.h - 42, w + 14, 30), SKIP);
        }
        copy_rect(ed.was);
        ed.was = R(0, 0, 0, 0);
        cross(dark ? 260 : 600);
        if (!dark)
            ed.x = -100, ed.y = ey;
        dark = true;
        ed_go(ex, ey, true);
        for (;;) {
            uint64_t now = timer_us();
            struct key k;
            int id = 0;
            if (next_key(&k))
                id = k.click ? spot_at(k.x, k.y) : k.ch == 27 ? SKIP : k.ch == '\r' || k.ch == ' ' || k.ch == 3 ? GO : 0;
            ed_step(now);
            rest(now);
            if (id == SKIP)
                i = n;
            if (id == GO || id == SKIP)
                break;
        }
        snd_ui(SND_UI_MENU);
    }
    copy_rect(ed.was);
    memcpy(cv_px, screen.px, bytes);
    cross(400);
}
static void tune_fade(void)
{
    for (int v = tune.volume; tune.chan && v > 0; v -= 8) {
        uint64_t now = timer_us();
        tune_volume(v);
        rest(now);
    }
    tune_stop();
}

static void load_who(void)
{
    ksnprintf(my_name, sizeof my_name, "%s", user_name());
    ksnprintf(my_hint, sizeof my_hint, "%s", settings_get("user.hint", ""));
    my_face = user_face();
    my_look = -1;
    pass1[0] = pass2[0] = wifi_pass[0] = 0;
    keep_pass = user_has_password();
    ask_start = yes("login", welcome_due() ? "on" : "off");
    ask_wake = yes("login.wake", "off");
}

void welcome_run(const struct welcome_desk *d)
{
    bool round = false;
    if (!take_screen())
        return;
    kprintf("welcome: the first start\n");
    load_who();
    cv_use(&art);
    paint_sky(sky, 620, SKY_FAIR);
    tune_start();
    opening();
    bool all = pages(true, &round);
    settings_set("welcome", NINEFOLD_VERSION);
    if (!all && !user_name()[0])
        settings_set("login", "off");
    if (my_look >= 0 && my_look != theme_index())
        appearpanel_choose(my_look);
    settings_save();
    SetPort(their_port);
    d->apply();
    cv_use(&art);
    if (round) {
        round_trip(d);
    } else {
        copy_rect(ed.was);
        memcpy(cv_px, screen.px, bytes);
        cross(600);
    }
    tune_fade();
    SetPort(their_port);
    give_back();
}
void welcome_tour(const struct welcome_desk *d)
{
    if (!take_screen())
        return;
    cv_use(&art);
    ed.was = R(0, 0, 0, 0), ed.ms = 0;
    round_trip(d);
    SetPort(their_port);
    give_back();
}
void welcome_account(void)
{
    bool round;
    if (!take_screen())
        return;
    load_who();
    cv_use(&art);
    paint_sky(sky, -1, 0);
    pages(false, &round);
    copy_rect(ed.was);
    memcpy(cv_px, screen.px, bytes);
    cross(300);
    SetPort(their_port);
    give_back();
}

/* ---- the login screen ------------------------------------------------------ */
static void login_paint(bool locked, int shift, int wrong, bool busy)
{
    char t[120], n[NAME_MAX];
    DateTimeRec d;
    static const char *const day[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static const char *const month[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    bool secret = user_has_password();
    page_begin(420, 342, MAX((H - 342) / 2 + 60, 270));
    if (shift)
        memcpy(cv_px, sky, bytes), nspot = 0, card.x += shift, box_a(card, 20, 0xffffff, 0xf4f0ff, 236);
    SecondsToDate(clock_now(), &d);
    int hour = clock_24h() ? d.hour : (d.hour + 11) % 12 + 1, mid = W / 2;
    int big = H < 740 ? 64 : 84, ty = MAX(card.y / 2 - 50, 76);
    ksnprintf(t, sizeof t, "%d:%02d", hour, d.minute);
    cv_font(kFontSans, big, 1);
    cv_centre(mid + 1, ty + 3, t, 0x4a3a80);
    cv_centre(mid, ty, t, 0xffffff);
    ksnprintf(t, sizeof t, "%s %d %s", day[(d.dayOfWeek + 6) % 7], d.day, month[(d.month + 11) % 12]);
    cv_font(kFontSans, 20, 1);
    cv_centre(mid + 1, ty + 33, t, 0x4a3a80);
    cv_centre(mid, ty + 32, t, 0xffffff);

    int cx = card.x + card.w / 2, y = card.y + 24;
    disc(cx * 16, (y + 56) * 16, 60 * 16, 0xffffff, 0xe4dcfa);
    face(user_face(), cx - 56, y, 112);
    spot_add(R(cx - 56, y, 112, 112), GO);
    first_name(n, sizeof n, user_name());
    cv_font(kFontSans, 24, 1);
    cv_centre(cx, y + 148, user_name()[0] ? user_name() : "Ninefold", INK);
    cv_font(kFontSans, 14, 0);
    ksnprintf(t, sizeof t, n[0] ? "%s, %s." : "%s.", part_of_day(), n);
    cv_centre(cx, y + 172, t, SOFT);
    nfield = 0;
    if (secret) {
        field[0] = (struct field){ pass1, PASS_MAX, "Password", true, { 0 } };
        nfield = 1;
        field_draw(0, card.x + 70, y + 194, card.w - 190);
        button(card.x + card.w - 110, y + 193, 50, busy ? "..." : "Go", GO, true);
    } else {
        button(cx - 70, y + 193, 140, "Come In", GO, true);
    }
    cv_font(kFontSans, 13, wrong > 0);
    if (wrong)
        cv_centre(cx, y + 254, "That's not it. Try again?", BAD);
    cv_font(kFontSans, 12, 0);
    const char *hint = settings_get("user.hint", "");
    if (wrong > 2 && hint[0])
        ksnprintf(t, sizeof t, "Hint: %s", hint), cv_centre(cx, y + 274, t, INK);
    if (wrong > 2 && !locked)
        cv_centre(cx, y + 289, "Forgotten it? From another computer, put a file called", SOFT), cv_centre(cx, y + 304, "Forget Password.txt in the card's \"ninefold\" folder.", SOFT);
    if (!locked) {
        button(W / 2 - 128, H - 50, 120, "Restart", RESTART, false);
        button(W / 2 + 8, H - 50, 120, "Shut Down", SHUTDOWN, false);
    }
    if (wrong) {
        static const char *const no[] = { "Nope.", "Not that either.", "I know it. I'm not telling.", "Is it fish? It should be fish." };
        rect_t b = bubble_size(no[(wrong - 1) % 4]);
        b.x = card.x + card.w - 100 - ED_W / 2 - 10 - b.w, b.y = card.y - 84;
        if (!shift)
            bubble(b, no[(wrong - 1) % 4], card.x + card.w - 160, card.y - 80);
    }
}
/* Back in from another computer: a file with this name takes the password away. */
static void forget(void)
{
    struct vfs_dirent st;
    if (vfs_stat(FORGET, &st))
        return;
    settings_set("user.password", "");
    settings_set("user.hint", "");
    settings_save();
    vfs_unlink(FORGET);
    kprintf("login: the password has been taken away (%s)\n", FORGET);
}
enum login_said login_run(bool locked)
{
    enum login_said said = LOGIN_IN;
    int wrong = 0, minute = -1;
    bool paint = true;
    uint64_t typed = 0, later = 0;
    if (!locked)
        forget();
    if (!take_screen())
        return LOGIN_IN;
    cv_use(&art);
    paint_sky(sky, -1, 0);
    pass1[0] = 0, focus = 0, over = 0;
    login_paint(locked, 0, 0, false);
    memset(&ed.was, 0, sizeof ed.was);
    cross(400);
    ed.ms = 0, ed.x = card.x + card.w - 100, ed.y = card.y + 2, ed.flip = true;
    ed.pose = PET_NAP;
    for (;;) {
        uint64_t now = timer_us();
        struct key k;
        int id = 0;
        Point m = em_mouse();
        int o = spot_at(m.h, m.v), mi = (int)(clock_now() / 60);
        if (o != over || mi != minute)
            over = o, minute = mi, paint = true;
        while (!id && next_key(&k)) {
            typed = now;
            paint = true;
            if (k.click)
                id = spot_at(k.x, k.y);
            else if (k.ch == '\r' || k.ch == 3)
                id = GO;
            else if (k.ch == 27)
                pass1[0] = 0;
            else
                field_key(k.ch);
        }
        ed.pose = typed && now - typed < 20000000 ? PET_SIT : PET_NAP;
        if (id == RESTART || id == SHUTDOWN) {
            said = id == RESTART ? LOGIN_RESTART : LOGIN_SHUTDOWN;
            break;
        }
        if (id == GO && now >= later && (pass1[0] || !user_has_password())) {
            if (user_has_password()) {
                login_paint(locked, 0, 0, true);
                copy_rect(R(0, 0, W, H));
                ed_step(now);
                gfx_present();
            }
            bool right = password_is(pass1);
            crypto_wipe(pass1, sizeof pass1);
            if (right)
                break;
            wrong++;
            if (wrong > 4)                      /* one guess every few seconds from here on */
                later = timer_us() + 4000000;
            SysBeep(1);
            for (int i = 0; i < 7; i++) {       /* it shakes its head */
                static const int8_t to[] = { -14, 12, -10, 8, -5, 3, 0 };
                now = timer_us();
                login_paint(locked, to[i], wrong, false);
                copy_rect(R(0, 0, W, H));
                ed_step(now);
                rest(now);
            }
        }
        if (paint) {
            login_paint(locked, 0, wrong, false);
            copy_rect(R(0, 0, W, H));
            paint = false;
        }
        ed_step(now);
        rest(now);
    }
    crypto_wipe(pass1, sizeof pass1);
    if (said == LOGIN_IN) {
        copy_rect(ed.was);
        memcpy(cv_px, screen.px, bytes);
        cross(450);
    }
    SetPort(their_port);
    give_back();
    return said;
}

#include "rescue.inc"
