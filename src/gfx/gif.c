/* GIF pictures: see gif.h. Original code. */
#include "gfx/gif.h"
#include "heap.h"
#include "kprintf.h"

#define MAX_FRAMES 2000
#define CLEAR 0xffffffffu
struct frame { uint32_t at; uint16_t delay; int16_t clear; uint8_t dispose; };      /* at: its image block; clear: see-through colour, -1 none */
struct gif {
    const uint8_t *d;
    uint32_t len, palette;              /* the global colours' offset, 0: none */
    int w, h, n, ncolors, shown;        /* shown: the frame in px, -1 none */
    uint32_t *px, *back, *out;          /* the canvas, a copy for "restore to previous", what is handed out */
    uint8_t *line;                      /* one frame's colour numbers */
    struct frame f[];
};

bool gif_is_gif(const uint8_t *d, uint32_t len)
{
    return len > 13 && !memcmp(d, "GIF8", 4) && (d[4] == '7' || d[4] == '9') && d[5] == 'a';
}

static uint32_t le16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }

static uint32_t skip_blocks(const uint8_t *d, uint32_t len, uint32_t p)    /* past the sub-blocks; 0: cut short */
{
    while (p < len) {
        uint32_t n = d[p++];
        if (!n)
            return p;
        p += n;
    }
    return 0;
}

/* Goes over the blocks, noting frames if f is not NULL; how many there are. */
static int scan(const uint8_t *d, uint32_t len, uint32_t p, struct frame *f)
{
    struct frame cur = { 0, 100, -1, 0 };
    int n = 0;
    while (p && p + 1 < len && n < MAX_FRAMES) {
        if (d[p] == 0x21) {                             /* an extension */
            if (d[p + 1] == 0xf9 && p + 7 < len && d[p + 2] == 4) {        /* how to show the next frame */
                uint32_t t = le16(d + p + 4) * 10;
                cur.delay = (uint16_t)(t < 20 ? 100 : MIN(t, 60000u));      /* 0 and 1: browsers use a tenth of a second */
                cur.clear = d[p + 3] & 1 ? d[p + 6] : -1;
                cur.dispose = d[p + 3] >> 2 & 7;
            }
            p = skip_blocks(d, len, p + 2);
        } else if (d[p] == 0x2c && p + 10 < len) {      /* a frame */
            uint32_t q = p + 10;
            if (d[p + 9] & 0x80)
                q += 3u << ((d[p + 9] & 7) + 1);
            if (q + 1 >= len)
                break;
            cur.at = p;
            if (f)
                f[n] = cur;
            n++;
            cur = (struct frame){ 0, 100, -1, 0 };
            p = skip_blocks(d, len, q + 1);             /* a frame cut short still shows what there is */
        } else {
            break;                                      /* the end, or damage */
        }
    }
    return n;
}

struct gif *gif_open(const uint8_t *d, uint32_t len)
{
    if (!gif_is_gif(d, len))
        return NULL;
    uint32_t p = 13, pal = 0, nc = 0;
    int w = (int)le16(d + 6), h = (int)le16(d + 8);
    if (d[10] & 0x80) {
        pal = 13;
        nc = 2u << (d[10] & 7);
        p += 3 * nc;
    }
    if (p >= len || w < 1 || h < 1 || (int64_t)w * h > 40000000)
        return NULL;
    int n = scan(d, len, p, NULL);
    if (!n)
        return NULL;
    struct gif *g = kzalloc(sizeof *g + (size_t)n * sizeof g->f[0]);
    if (!g)
        return NULL;
    size_t area = (size_t)w * (size_t)h;
    g->d = d, g->len = len, g->palette = pal, g->ncolors = (int)nc;
    g->w = w, g->h = h, g->n = n, g->shown = -1;
    g->px = kmalloc(area * 4);
    g->back = kmalloc(area * 4);
    g->out = kmalloc(area * 4);
    g->line = kmalloc(area);
    if (!g->px || !g->back || !g->out || !g->line) {
        gif_close(g);
        return NULL;
    }
    scan(d, len, p, g->f);
    return g;
}

void gif_close(struct gif *g)
{
    if (!g)
        return;
    kfree(g->px);
    kfree(g->back);
    kfree(g->out);
    kfree(g->line);
    kfree(g);
}

void gif_size(const struct gif *g, int *w, int *h, int *frames)
{
    *w = g->w;
    *h = g->h;
    *frames = g->n;
}

int gif_delay(const struct gif *g, int frame) { return frame >= 0 && frame < g->n ? g->f[frame].delay : 100; }

/* LZW: colour numbers from the sub-blocks at p into out; how many. */
static uint32_t unpack(const struct gif *g, uint32_t p, uint8_t *out, uint32_t cap)
{
    static uint16_t prev[4096];
    static uint8_t last[4096], stack[4097];
    const uint8_t *d = g->d;
    int first = d[p++];
    if (first < 1 || first > 8)
        return 0;
    int clear = 1 << first, next = clear + 2, bits = first + 1, old = -1;
    uint32_t acc = 0, nacc = 0, left = 0, n = 0;
    uint8_t head = 0;
    for (int i = 0; i < clear; i++)
        last[i] = (uint8_t)i;
    for (;;) {
        while ((int)nacc < bits) {
            if (!left) {
                if (p >= g->len || !(left = d[p++]))
                    return n;
            }
            if (p >= g->len)
                return n;
            acc |= (uint32_t)d[p++] << nacc;
            nacc += 8;
            left--;
        }
        int code = (int)(acc & ((1u << bits) - 1));
        acc >>= bits;
        nacc -= (uint32_t)bits;
        if (code == clear) {
            bits = first + 1;
            next = clear + 2;
            old = -1;
            continue;
        }
        if (code == clear + 1 || code > next || (code == next && old < 0) || (old < 0 && code >= clear))
            return n;                                   /* the end, or damage */
        int c = code, sp = 0;
        if (code == next) {                             /* the string being made just now */
            stack[sp++] = head;
            c = old;
        }
        while (c >= clear + 2 && sp < 4096) {
            stack[sp++] = last[c];
            c = prev[c];
        }
        head = last[c];
        stack[sp++] = head;
        while (sp) {
            if (n >= cap)
                return n;
            out[n++] = stack[--sp];
        }
        if (old >= 0 && next < 4096) {
            prev[next] = (uint16_t)old;
            last[next] = head;
            if (++next == 1 << bits && bits < 12)
                bits++;
        }
        old = code;
    }
}

static void paint(struct gif *g, const struct frame *f)
{
    const uint8_t *b = g->d + f->at;
    int x0 = (int)le16(b + 1), y0 = (int)le16(b + 3), w = (int)le16(b + 5), h = (int)le16(b + 7);
    uint32_t p = f->at + 10, pal = g->palette;
    int nc = g->ncolors;
    if (b[9] & 0x80) {
        pal = p;
        nc = 2 << (b[9] & 7);
        p += 3 * (uint32_t)nc;
    }
    if (!w || !h || (int64_t)w * h > (int64_t)g->w * g->h)
        return;
    uint32_t got = unpack(g, p, g->line, (uint32_t)(w * h));
    int row = 0, pass = b[9] & 0x40 ? 0 : 4;            /* interlaced: every 8th row, then those between */
    static const uint8_t from[4] = { 0, 4, 2, 1 }, step[4] = { 8, 8, 4, 2 };
    for (int i = 0; i < h && (uint32_t)i * (uint32_t)w < got; i++) {
        int y = i;
        if (pass < 4) {
            while (pass < 3 && from[pass] + row * step[pass] >= h) {
                pass++;
                row = 0;
            }
            y = from[pass] + row++ * step[pass];
        }
        if (y + y0 >= g->h || y >= h)
            continue;
        for (int x = 0; x < w && x + x0 < g->w; x++) {
            uint32_t k = (uint32_t)(i * w + x);
            if (k >= got)
                break;
            int c = g->line[k];
            if (c == f->clear || c >= nc)
                continue;
            const uint8_t *q = g->d + pal + 3 * c;
            g->px[(size_t)(y + y0) * (size_t)g->w + (size_t)(x + x0)] = (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2];
        }
    }
}

const uint32_t *gif_frame(struct gif *g, int frame)
{
    size_t area = (size_t)g->w * (size_t)g->h;
    frame = frame < 0 ? 0 : MIN(frame, g->n - 1);
    if (frame < g->shown)
        g->shown = -1;
    while (g->shown < frame) {
        if (g->shown < 0) {
            memset(g->px, 0xff, area * 4);
        } else {                                        /* what becomes of the frame before */
            const struct frame *o = &g->f[g->shown];
            const uint8_t *b = g->d + o->at;
            if (o->dispose == 2) {
                int x0 = (int)le16(b + 1), y0 = (int)le16(b + 3);
                int x1 = MIN(g->w, x0 + (int)le16(b + 5)), y1 = MIN(g->h, y0 + (int)le16(b + 7));
                for (int y = y0; y < y1; y++)
                    for (int x = x0; x < x1; x++)
                        g->px[(size_t)y * (size_t)g->w + (size_t)x] = CLEAR;
            } else if (o->dispose == 3) {
                memcpy(g->px, g->back, area * 4);
            }
        }
        g->shown++;
        if (g->f[g->shown].dispose == 3)
            memcpy(g->back, g->px, area * 4);
        paint(g, &g->f[g->shown]);
    }
    for (size_t i = 0; i < area; i++)
        g->out[i] = g->px[i] == CLEAR ? CLEAR : g->px[i] & 0xffffff;
    return g->out;
}
