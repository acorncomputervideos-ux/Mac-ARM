/* Help balloons: an original rounded balloon with a tail, rendered into a
 * private buffer and shown with gfx_overlay_set (never the back buffer). */
#include "ui/balloon.h"
#include "kprintf.h"

#define TEXT_W   230                    /* most text per line */
#define PAD      8
#define RADIUS   7
#define TAIL_X   12                     /* the tail's reach, sideways and down */
#define TAIL_Y   14
#define MAXW     (TEXT_W + 2 * PAD + TAIL_X + 2)
#define MAXH     200
#define MAXLINES 10

static bool on;
static char shown[300];
static int shown_x = -1, shown_y = -1;
static uint32_t px[MAXW * MAXH];
static uint8_t in[MAXW * MAXH];

bool balloon_on(void) { return on; }

void balloon_set_on(bool v)
{
    on = v;
    if (!v)
        balloon_hide();
}

void balloon_hide(void)
{
    if (shown[0] || shown_x >= 0)
        gfx_overlay_set(NULL, 0, 0, 0, 0);
    shown[0] = 0;
    shown_x = shown_y = -1;
}

/* Break text into lines no wider than TEXT_W; returns the line count. */
static int wrap(const char *t, char lines[][128], int *widest)
{
    int n = 0;
    *widest = 0;
    while (*t && n < MAXLINES) {
        while (*t == ' ')
            t++;
        char line[128];
        int len = 0, fit = 0;
        const char *p = t, *after = t;
        for (;;) {                          /* add whole words while they fit */
            const char *w = p;
            while (*w == ' ')
                w++;
            const char *e = w;
            while (*e && *e != ' ')
                e++;
            if (e == w)
                break;
            int nl = len + (int)(e - p);
            if (nl >= (int)sizeof line - 1)
                break;
            char trial[128];
            memcpy(trial, line, (size_t)len);
            memcpy(trial + len, p, (size_t)(e - p));
            trial[nl] = 0;
            if (gfx_text_width(trial) > TEXT_W && fit)
                break;
            memcpy(line, trial, (size_t)nl + 1);
            len = nl;
            fit++;
            p = after = e;
        }
        if (!fit) {                         /* nothing fitted: stop */
            break;
        }
        line[len] = 0;
        memcpy(lines[n], line, (size_t)len + 1);
        int w = gfx_text_width(line);
        if (w > *widest)
            *widest = w;
        n++;
        t = after;
    }
    return n;
}

static bool in_rounded(int x, int y, int bx, int by, int bw, int bh)
{
    if (x < bx || y < by || x >= bx + bw || y >= by + bh)
        return false;
    int cx = x < bx + RADIUS ? bx + RADIUS : x >= bx + bw - RADIUS ? bx + bw - RADIUS - 1 : x;
    int cy = y < by + RADIUS ? by + RADIUS : y >= by + bh - RADIUS ? by + bh - RADIUS - 1 : y;
    int dx = x - cx, dy = y - cy;
    return dx * dx + dy * dy <= RADIUS * RADIUS;
}

static int side(int ax, int ay, int bx, int by, int x, int y)
{
    return (bx - ax) * (y - ay) - (by - ay) * (x - ax);
}

static bool in_tri(int x, int y, const int t[6])
{
    int a = side(t[0], t[1], t[2], t[3], x, y), b = side(t[2], t[3], t[4], t[5], x, y),
        c = side(t[4], t[5], t[0], t[1], x, y);
    return (a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0);
}

void balloon_show(int x, int y, const char *text)
{
    if (!text || !*text) {
        balloon_hide();
        return;
    }
    if (x == shown_x && y == shown_y && !strcmp(text, shown))
        return;
    static char lines[MAXLINES][128];
    int widest, n = wrap(text, lines, &widest);
    if (!n) {
        balloon_hide();
        return;
    }
    int lh = gfx_font_height();
    int bw = widest + 2 * PAD, bh = n * lh + 2 * PAD - 2;
    int W = bw + TAIL_X, H = bh + TAIL_Y;
    if (H > MAXH)
        H = MAXH, bh = H - TAIL_Y;
    /* Above and to the right of the point, unless that leaves the screen. */
    bool left = x + W >= screen.w, below = y - H < 24;
    int ox = left ? x - W + 1 : x, oy = below ? y : y - H + 1;
    int bx = left ? 0 : TAIL_X, by = below ? TAIL_Y : 0;
    /* The tail: from the point to the body's edge near its corner. */
    int tipx = left ? W - 1 : 0, tipy = below ? 0 : H - 1;
    int edge = below ? by + 2 : by + bh - 3;
    int b1 = left ? bx + bw - 10 : bx + 10, b2 = left ? bx + bw - 26 : bx + 26;
    const int tri[6] = { tipx, tipy, b1, edge, b2, edge };
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++)
            in[j * W + i] = in_rounded(i, j, bx, by, bw, bh) || in_tri(i, j, tri);
    gfx_offscreen_begin(px, W, H);
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            if (!in[j * W + i])
                continue;
            bool rim = i == 0 || j == 0 || i == W - 1 || j == H - 1 || !in[j * W + i - 1] ||
                       !in[j * W + i + 1] || !in[(j - 1) * W + i] || !in[(j + 1) * W + i];
            px[j * W + i] = rim ? 0x202020 : 0xFFFDE6;
        }
    for (int k = 0; k < n; k++)
        gfx_text(bx + PAD, by + PAD - 1 + k * lh, lines[k], 0x000000);
    gfx_offscreen_end();
    for (int k = 0; k < W * H; k++)
        px[k] = in[k] ? 0xff000000u | (px[k] & 0xffffff) : 0;
    gfx_overlay_set(px, W, H, ox, oy);
    ksnprintf(shown, sizeof shown, "%s", text);
    shown_x = x;
    shown_y = y;
}
