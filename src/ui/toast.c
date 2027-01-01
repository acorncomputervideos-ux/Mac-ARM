/*
 * "A trophy!", and what a program in the background has to tell (2.0;
 * original; docs/GAMESROOM.md, docs/FENCE.md): a dark card with a gold
 * cup on it that slides up over whatever is on the screen, a game with all
 * of it too, stays a while and goes. One after another if there are several.
 * And the file they are kept in.
 */
#include "trophies.h"
#include "clock.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"
#include "toolbox/fonts.h"
#include "toolbox/sound.h"
#include "toolbox/toolbox.h"
#include "vfs.h"

enum { HIGH = 68, LEFT = 78, MAXW = 470, QUEUE = 12, IN = 260000, STAY = 3600000, OUT = 240000 };
static struct { char title[TROPHY_TITLE], game[TROPHY_NAME + 32]; bool news; } line[QUEUE];
static int waiting, wide;
static uint32_t px[MAXW * HIGH];
static uint64_t since;                  /* this one came; 0: none is up */

/* ---- the cup ---- */
static bool in_ellipse(int x, int y, int cx, int cy, int rx, int ry)
{
    int64_t dx = (x - cx) * 1000 / rx, dy = (y - cy) * 1000 / ry;
    return dx * dx + dy * dy <= 1000000;
}
static int cup(int x, int y)            /* in quarters of a pixel, the middle of the top 0, 0; 0 none of it, 1 gold, 2 its dark inside, 3 the plinth */
{
    if (in_ellipse(x, y, 0, 0, 44, 8))
        return 2;
    if (y >= 0 && y < 62 && in_ellipse(x, y, 0, 0, 46, 62))
        return 1;
    for (int s = -1; s <= 1; s += 2)
        if (in_ellipse(x, y, s * 44, 20, 24, 20) && !in_ellipse(x, y, s * 44, 20, 15, 12))
            return 1;
    if (y >= 56 && y < 84 && ABS(x) < 6 + (y > 74 ? (y - 74) : 0))
        return 1;
    return y >= 84 && y < 100 && ABS(x) < 30 ? 3 : 0;
}
static int balloon(int x, int y)        /* the same for two speech balloons, the second with its lines */
{
    static const struct { int8_t x, y, w, h; } b[2] = { { -50, 0, 66, 46 }, { -18, 34, 66, 48 } };
    for (int i = 1; i >= 0; i--) {
        int l = b[i].x, t = b[i].y, w = b[i].w, h = b[i].h, r = 14;
        int cx = MIN(MAX(x, l + r), l + w - r), cy = MIN(MAX(y, t + r), t + h - r);
        bool tail = y >= t + h - 4 && y < t + h + 14 && (i ? x < l + w - 10 && x > l + w - 24 + (y - t - h) : x > l + 10 && x < l + 24 - (y - t - h));
        if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r || tail)
            return !i ? 3 : (y - t - 14) % 11 < 4 && y > t + 13 && y < t + 30 && x > l + 12 && x < l + w - 12 ? 2 : 1;
    }
    return 0;
}
static uint32_t mixed(uint32_t a, uint32_t b, int k, int of)
{
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8)
        o |= (((a >> s & 255) * (uint32_t)(of - k) + (b >> s & 255) * (uint32_t)k) / (uint32_t)of) << s;
    return o;
}
static void text(int x, int y, const char *s, int size, uint8_t style, uint32_t c)
{
    struct fm_font f;
    struct fm_target t = { px, wide, 0, 0, wide - 14, HIGH, FM_BLEND };
    if (fm_get(kFontSans, (int16_t)size, style, &f))
        fm_draw(&f, &t, x, y, s, -1, 0xff000000u | c);
}
static int text_wide(const char *s, int size, uint8_t style)
{
    struct fm_font f;
    return fm_get(kFontSans, (int16_t)size, style, &f) ? fm_text_width(&f, s, -1) : 0;
}
static void paint(const char *title, const char *game, bool news)
{
    char small[64];
    ksnprintf(small, sizeof small, news ? "%s" : "Trophy won in %s", game);
    wide = MIN(MAX(MAX(text_wide(title, 14, bold), text_wide(small, 12, normal)) + LEFT + 30, 280), MAXW);
    int r = HIGH / 2 * 4;
    for (int y = 0; y < HIGH; y++)
        for (int x = 0; x < wide; x++) {
            int all = 0, in = 0;
            for (int k = 0; k < 16; k++) {
                int qx = x * 4 + k % 4, qy = y * 4 + k / 4, cx = MIN(MAX(qx, r), wide * 4 - r - 1), d = (qx - cx) * (qx - cx) + (qy - r) * (qy - r);
                all += d <= r * r, in += d <= (r - 5) * (r - 5);
            }
            uint32_t back = mixed(0x3a2c66, 0x18122e, y, HIGH), c = mixed(mixed(0xffe9a0, 0xa87818, y, HIGH), back, in, 16);
            int got[4] = { 0, 0, 0, 0 };
            for (int k = 0; k < 16; k++)
                got[(news ? balloon : cup)((x - 42) * 4 + k % 4, (y - 20) * 4 + k / 4)]++;
            uint32_t gold = mixed(0xffe88c, 0xd08a10, MIN(MAX(y - 20, 0), 20), 20);
            if (news) {
                c = mixed(c, 0x8fd6c4, got[3], 16), c = mixed(c, 0xffffff, got[1], 16), c = mixed(c, 0x7a6ab0, got[2], 16);
                px[y * wide + x] = (uint32_t)(all * 255 / 16) << 24 | c;
                continue;
            }
            if (x - 42 < -2 && x - 42 > -7 && y > 23 && y < 32)
                gold = mixed(gold, 0xffffff, 9, 16);     /* the light on it */
            c = mixed(c, gold, got[1], 16), c = mixed(c, 0x8a5a08, got[2], 16), c = mixed(c, 0x6a4a9c, got[3], 16);
            px[y * wide + x] = (uint32_t)(all * 255 / 16) << 24 | c;
        }
    text(LEFT, 29, title, 14, bold, 0xffffff);
    text(LEFT, 48, small, 12, normal, 0xc4b8ec);
}

void toast_idle(void)
{
    if (!waiting)
        return;
    uint64_t now = timer_us();
    if (!since) {
        since = now;
        paint(line[0].title, line[0].game, line[0].news);
        if (!line[0].news)              /* (the program rings its own bell) */
            snd_ui(SND_UI_TROPHY);
    }
    uint64_t t = now - since;
    int to = HIGH + 30, up;                     /* how far up from under the bottom edge */
    if (t < IN)
        up = to - (int)((IN - t) * (IN - t) / 1000 * (uint64_t)to / (IN / 1000 * (uint64_t)IN));
    else if (t < IN + STAY)
        up = to;
    else if (t < IN + STAY + OUT)
        up = to - (int)((t - IN - STAY) * (uint64_t)to / OUT);
    else
        up = 0;
    bool over = t >= IN + STAY + OUT;
    static int last;
    if (!over && (up == last || up <= 0))       /* as it was; or not out yet, at the very first */
        return;
    last = up;
    if (!over) {
        gfx_toast_set(px, R((screen.w - wide) / 2, screen.h - up, wide, MIN(HIGH, up)));
        return;
    }
    gfx_toast_set(NULL, R(0, 0, 0, 0));
    since = 0, last = 0;
    memmove(line, line + 1, (size_t)--waiting * sizeof line[0]);
}

/* ---- the file ---- */
static bool known;
static void load(void)
{
    void *d;
    uint32_t n;
    if (known)
        return;
    known = true;
    if (!vfs_read_file(TROPHY_FILE, &d, &n, 128 * 1024)) {
        trophies_read(d, n);
        kfree(d);
    }
}
static void keep(void)
{
    enum { ROOM = 64 * 1024 };
    char *d = kmalloc(ROOM);
    if (!d)
        return;
    int e = vfs_write_file(TROPHY_FILE, d, trophies_write(d, ROOM));
    if (e)
        kprintf("trophies: not kept (%d)\n", e);
    kfree(d);
}
bool toast_trophy(const char *game, int n, const char *title)
{
    load();
    if (!trophy_give(game, n, title, clock_now()))
        return false;
    keep();
    if (waiting < QUEUE) {
        line[waiting].news = false;
        ksnprintf(line[waiting].title, sizeof line[0].title, "%s", title);
        ksnprintf(line[waiting++].game, sizeof line[0].game, "%s", game);
    }
    return true;
}
void toast_say(const char *title, const char *words)
{
    if (waiting == QUEUE)
        return;
    line[waiting].news = true;
    ksnprintf(line[waiting].title, sizeof line[0].title, "%s", title);
    ksnprintf(line[waiting++].game, sizeof line[0].game, "%s", words);
}
int toast_score(const char *game, int32_t value, bool lowest)
{
    load();
    int at = trophy_score(game, value, lowest, clock_now());
    if (at)
        keep();
    return at;
}
