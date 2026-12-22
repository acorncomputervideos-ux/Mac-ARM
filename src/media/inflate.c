/*
 * Inflate and deflate, written from RFC 1951 (DEFLATE) and RFC 1950
 * (zlib). Every read and write is bounded: damaged input gives an error,
 * never a stray access.
 */
#include "media/inflate.h"
#include "kprintf.h"

static const uint16_t len_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59,
                                       67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const uint8_t len_extra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
                                       4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const uint16_t dist_base[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513,
                                        769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
static const uint8_t dist_extra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8,
                                        9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

struct bits { const uint8_t *in; size_t len, pos; uint32_t buf; int n; bool bad; };

static uint32_t get(struct bits *b, int n)
{
    while (b->n < n) {
        if (b->pos >= b->len) {
            b->bad = true;
            return 0;
        }
        b->buf |= (uint32_t)b->in[b->pos++] << b->n;
        b->n += 8;
    }
    uint32_t v = b->buf & ((1u << n) - 1);
    b->buf >>= n;
    b->n -= n;
    return v;
}

/* A canonical code: how many codes of each length, and the symbols in
 * order of their codes. */
struct code { uint16_t count[16], sym[288]; };

static bool make_code(struct code *c, const uint8_t *lens, int n)
{
    uint16_t at[16];
    for (int i = 0; i < 16; i++)
        c->count[i] = 0;
    for (int i = 0; i < n; i++)
        c->count[lens[i]]++;
    c->count[0] = 0;
    int left = 1;
    for (int i = 1; i < 16; i++) {
        left = left * 2 - c->count[i];
        if (left < 0)
            return false;                       /* more codes than there is room for */
    }
    at[1] = 0;
    for (int i = 1; i < 15; i++)
        at[i + 1] = (uint16_t)(at[i] + c->count[i]);
    for (int i = 0; i < n; i++)
        if (lens[i])
            c->sym[at[lens[i]]++] = (uint16_t)i;
    return true;
}

static int symbol(struct bits *b, const struct code *c)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= (int)get(b, 1);
        if (b->bad)
            return -1;
        int n = c->count[len];
        if (code - n < first)
            return c->sym[index + (code - first)];
        index += n;
        first = (first + n) << 1;
        code <<= 1;
    }
    return -1;
}

static bool read_codes(struct bits *b, struct code *lit, struct code *dist)
{
    static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    uint8_t lens[320] = { 0 };
    int nl = (int)get(b, 5) + 257, nd = (int)get(b, 5) + 1, nc = (int)get(b, 4) + 4;
    if (b->bad || nl > 286 || nd > 30)
        return false;
    for (int i = 0; i < nc; i++)
        lens[order[i]] = (uint8_t)get(b, 3);
    struct code *cl = lit;                      /* the table is free until it is made below */
    if (b->bad || !make_code(cl, lens, 19))
        return false;
    uint8_t out[320];
    int i = 0;
    while (i < nl + nd) {
        int s = symbol(b, cl);
        if (s < 0)
            return false;
        if (s < 16) {
            out[i++] = (uint8_t)s;
            continue;
        }
        int prev = 0, rep;
        if (s == 16) {
            if (!i)
                return false;
            prev = out[i - 1];
            rep = 3 + (int)get(b, 2);
        } else {
            rep = s == 17 ? 3 + (int)get(b, 3) : 11 + (int)get(b, 7);
        }
        if (b->bad || i + rep > nl + nd)
            return false;
        while (rep--)
            out[i++] = (uint8_t)prev;
    }
    return make_code(lit, out, nl) && make_code(dist, out + nl, nd);
}

int64_t inflate_raw(const uint8_t *in, size_t len, uint8_t *out, size_t cap, size_t *used)
{
    struct bits b = { in, len, 0, 0, 0, false };
    size_t o = 0;
    bool last;
    do {
        last = get(&b, 1);
        int type = (int)get(&b, 2);
        if (b.bad || type == 3)
            return -1;
        if (type == 0) {
            b.buf = 0;
            b.n = 0;
            if (b.len - b.pos < 4)
                return -1;
            uint32_t n = b.in[b.pos] | (uint32_t)b.in[b.pos + 1] << 8;
            uint32_t m = b.in[b.pos + 2] | (uint32_t)b.in[b.pos + 3] << 8;
            b.pos += 4;
            if (n != (m ^ 0xffff) || n > b.len - b.pos || n > cap - o)
                return -1;
            memcpy(out + o, b.in + b.pos, n);
            o += n;
            b.pos += n;
            continue;
        }
        struct code lit, dist;
        if (type == 1) {
            uint8_t l[288];
            for (int i = 0; i < 288; i++)
                l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            make_code(&lit, l, 288);
            for (int i = 0; i < 30; i++)
                l[i] = 5;
            make_code(&dist, l, 30);
        } else if (!read_codes(&b, &lit, &dist)) {
            return -1;
        }
        for (;;) {
            int s = symbol(&b, &lit);
            if (s < 0)
                return -1;
            if (s < 256) {
                if (o >= cap)
                    return -1;
                out[o++] = (uint8_t)s;
                continue;
            }
            if (s == 256)
                break;
            s -= 257;
            if (s >= 29)
                return -1;
            uint32_t n = len_base[s] + get(&b, len_extra[s]);
            int d = symbol(&b, &dist);
            if (d < 0 || d >= 30)
                return -1;
            uint32_t back = dist_base[d] + get(&b, dist_extra[d]);
            if (b.bad || back > o || n > cap - o)
                return -1;
            for (; n; n--, o++)
                out[o] = out[o - back];
        }
    } while (!last);
    if (used)
        *used = b.pos - (size_t)(b.n / 8);
    return (int64_t)o;
}

static uint32_t adler(const uint8_t *p, size_t n)
{
    uint32_t a = 1, b = 0;
    while (n) {
        size_t k = n < 5552 ? n : 5552;
        n -= k;
        while (k--) {
            a += *p++;
            b += a;
        }
        a %= 65521;
        b %= 65521;
    }
    return b << 16 | a;
}

int64_t inflate_zlib(const uint8_t *in, size_t len, uint8_t *out, size_t cap)
{
    if (len < 6 || (in[0] & 15) != 8 || (in[0] << 8 | in[1]) % 31 || (in[1] & 0x20))
        return -1;
    size_t used;
    int64_t n = inflate_raw(in + 2, len - 2, out, cap, &used);
    if (n < 0 || len - 2 - used < 4)
        return -1;
    const uint8_t *t = in + 2 + used;
    uint32_t want = (uint32_t)t[0] << 24 | (uint32_t)t[1] << 16 | (uint32_t)t[2] << 8 | t[3];
    return want == adler(out, (size_t)n) ? n : -1;
}

/* ---- packing ---- */
struct put { uint8_t *out; size_t cap, pos; uint32_t buf; int n; bool full; };

static void put(struct put *p, uint32_t v, int n)
{
    p->buf |= v << p->n;
    p->n += n;
    while (p->n >= 8) {
        if (p->pos < p->cap)
            p->out[p->pos++] = (uint8_t)p->buf;
        else
            p->full = true;
        p->buf >>= 8;
        p->n -= 8;
    }
}

static void put_rev(struct put *p, uint32_t code, int n)    /* Huffman codes go top bit first */
{
    uint32_t r = 0;
    for (int i = 0; i < n; i++)
        r |= (code >> i & 1) << (n - 1 - i);
    put(p, r, n);
}

static void put_lit(struct put *p, int s)
{
    if (s < 144)      put_rev(p, (uint32_t)(0x30 + s), 8);
    else if (s < 256) put_rev(p, (uint32_t)(0x190 + s - 144), 9);
    else if (s < 280) put_rev(p, (uint32_t)(s - 256), 7);
    else              put_rev(p, (uint32_t)(0xc0 + s - 280), 8);
}

size_t deflate_zlib(const uint8_t *in, size_t len, uint8_t *out, size_t cap, void *work)
{
    if (cap < 8 || len >= 0xffffffffu)
        return 0;
    uint32_t *head = work, *prev = head + 32768;            /* positions + 1; 0: none */
    memset(head, 0, DEFLATE_WORK);
    struct put p = { out, cap, 2, 0, 0, false };
    out[0] = 0x78;
    out[1] = 0x01;
    put(&p, 1, 1);
    put(&p, 1, 2);
    size_t i = 0;
    while (i < len) {
        uint32_t best = 0, back = 0;
        if (len - i >= 3) {
            uint32_t h = ((in[i] | (uint32_t)in[i + 1] << 8 | (uint32_t)in[i + 2] << 16) * 2654435761u) >> 17;
            uint32_t c = head[h];
            size_t most = len - i < 258 ? len - i : 258;
            for (int tries = 16; c && tries; tries--) {
                size_t at = c - 1;
                if (i - at > 32768 - 1)
                    break;
                uint32_t n = 0;
                if (!best || in[at + best] == in[i + best] || best == most)
                    while (n < most && in[at + n] == in[i + n])
                        n++;
                if (n > best) {
                    best = n;
                    back = (uint32_t)(i - at);
                    if (n == most)
                        break;
                }
                uint32_t next = prev[at & 32767];
                if (next >= c)
                    break;
                c = next;
            }
        }
        size_t step = 1;
        if (best >= 3 && !(best == 3 && back > 4096)) {
            int s = 28;
            while (len_base[s] > best)
                s--;
            put_lit(&p, 257 + s);
            put(&p, best - len_base[s], len_extra[s]);
            int d = 29;
            while (dist_base[d] > back)
                d--;
            put_rev(&p, (uint32_t)d, 5);
            put(&p, back - dist_base[d], dist_extra[d]);
            step = best;
        } else {
            put_lit(&p, in[i]);
        }
        for (; step; step--, i++)
            if (len - i >= 3) {
                uint32_t h = ((in[i] | (uint32_t)in[i + 1] << 8 | (uint32_t)in[i + 2] << 16) * 2654435761u) >> 17;
                prev[i & 32767] = head[h];
                head[h] = (uint32_t)i + 1;
            }
    }
    put_lit(&p, 256);
    if (p.n)
        put(&p, 0, 8 - p.n);
    uint32_t a = adler(in, len);
    for (int k = 24; k >= 0; k -= 8)
        put(&p, a >> k & 255, 8);
    return p.full ? 0 : p.pos;
}

uint32_t crc32_of(uint32_t crc, const uint8_t *p, size_t n)
{
    static const uint32_t tab[16] = { 0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c, 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c };
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        crc = crc >> 4 ^ tab[crc & 15];
        crc = crc >> 4 ^ tab[crc & 15];
    }
    return ~crc;
}
