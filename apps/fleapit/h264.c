/* H.264 pictures: see h264.h. Original code. */
#include "h264.h"
#include "h264tab.h"
#include "kprintf.h"

#define INL static inline __attribute__((always_inline))
enum { MAXSL = 128, W_MAX = 2048, H_MAX = 1200 };
enum { K_INTER, K_I4, K_I8, K_I16, K_PCM };
enum { A_LEFT = 1, A_TOP = 2, A_RIGHT = 4, A_CORNER = 8 };

struct sps {
    bool ok, frames, infer, mult;       /* mult: its own scaling */
    int profile, level, chroma, log2_fn, poc_type, log2_poc, refs, w, h, crop[4], aw, ah, matrix;
    bool full, delta0;
    int off_nonref, off_top, ncycle, cycle[256];
    uint8_t s4[6][16], s8[2][64];
};
struct pps {
    bool ok, cabac, pocs, wp, deblock, constrained, redundant, t8, mult;
    int sps, refs[2], wbi, qp, cqp[2];
    uint8_t s4[6][16], s8[2][64];
};
struct slice {                          /* what making a picture has to know of each */
    struct hv_pic *list[2][32];
    int n[2];
    int type;                           /* 0 P, 1 B, 2 I */
    int weigh;                          /* 0 no, 1 told, 2 by distance */
    int ld[2];                          /* how finely the weights are told: brightness, colour */
    int16_t w[2][32][3], o[2][32][3];
    int8_t near[32][32];                /* by distance: the second one's weight */
    int dbk, alpha, beta;
    int cqp[2];
};
struct mb {
    uint32_t at;                        /* its numbers, in sixteens */
    uint32_t nz;                        /* which 4x4 blocks have any: 16 of Y in coding order, 4 of U, 4 of V */
    uint16_t slice;
    uint8_t kind, t8, qp, have, mode, cmode;    /* have: A_ neighbours it may be foretold from */
    uint8_t part, sub[4];               /* 0 whole, 1 two wide, 2 two tall, 3 quarters (each the same way) */
    uint8_t modes[16];
};
struct job {
    volatile int state;                 /* 0 free, 1 being read, 2 to be made */
    struct hv_pic *pic;
    struct mb *mb;
    int16_t *num;
    uint32_t nnum;
    struct slice *sl;
    int nsl;
    struct hv_pic *keep[32];            /* those it is made from */
    int nkeep;
    volatile int done;
    volatile bool decided;
};
struct ent { struct hv_pic *p; int fn, wrap, lt; bool lg; };
struct cab { uint64_t val; uint32_t range; int bits; const uint8_t *p, *end; };
struct bits { const uint8_t *d; int at, end; };

struct hv {
    void *(*grab)(size_t);
    const char *why;
    int nal_len;
    struct sps sps[32], *s;
    struct pps pps[256], *pp;
    int mw, mh, stride;
    struct hv_pic pic[HV_PICS];
    int npic;
    struct job job[HV_JOBS];
    volatile int head, tail;            /* jobs to be made, from head up to tail */
    volatile int64_t ticket;            /* the next row to be made, of all there ever were */
    volatile bool late;
    uint8_t *lines;                     /* the last row of each row of macroblocks, before its edges were smoothed */
    volatile int *prog;
    /* ---- reading ---- */
    uint8_t *raw;
    int raw_cap;
    struct ent dpb[18];
    int ndpb;
    int prev_fn, prev_msb, prev_lsb, prev_off, epoch;
    bool prev_five, started;
    uint32_t serial;
    struct job *j;
    struct hv_pic *cur;
    struct bits b;
    struct cab c;
    uint8_t ctx[460];
    bool cabac;
    int type, qp, last_dqp, nact[2], sn, skip_run, rows_read;
    bool spatial, constrained;
    bool dq_ok;
    int32_t dq4[6][52][16], dq8[2][52][64];
    /* the slice's first slice header */
    int fn, idr, ref_idc, idr_id, mmco[36][3], nmmco;
    bool adaptive, long_ref;
    int top_poc, bot_poc;
    /* each macroblock, and the blocks along the edges of those read */
    uint16_t *sof;                      /* its slice; 0xffff: not read */
    struct nb { uint8_t intra, nxn, skip, direct16, i16, t8, cbp, cmode, pcm, refpos; } *nb;
    uint8_t (*tnz)[8];
    uint8_t lnz[8];
    uint8_t (*tmode)[4], lmode[4];
    uint8_t (*tmvd)[2][4][2], lmvd[2][4][2];
    int mx, my, mbn;
    bool al, at, ar, ac;
    int16_t num[24 * 16];
    /* the macroblock's motion, with a border: cache index C(x, y) */
    int32_t mvc[2][48];
    int8_t rc[2][48];
    uint8_t md[2][48][2];
};
#define C(x, y) (9 + (x) + 8 * (y))

static const uint8_t zig4[16] = { 0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15 };
static uint8_t zig8[64];
static const uint8_t blk_x[16] = { 0, 1, 0, 1, 2, 3, 2, 3, 0, 1, 0, 1, 2, 3, 2, 3 }, blk_y[16] = { 0, 0, 1, 1, 0, 0, 1, 1, 2, 2, 3, 3, 2, 2, 3, 3 };
static const uint8_t cqp_of[52] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29,
                                    29, 30, 31, 32, 32, 33, 34, 34, 35, 35, 36, 36, 37, 37, 37, 38, 38, 38, 39, 39, 39, 39 };
static uint8_t step[128][2];            /* an arithmetic context's next: [0] the likely came, [1] the unlikely */
static uint16_t tok[4][1024];           /* by the next 10 bits: length << 8 | number */
static uint16_t tok_deep[4][1024];      /* ... after 6 noughts */
static uint16_t ctok[256], zer[15][512], czer[3][8], runv[7][2048];
static bool tables;

INL int clip3(int a, int b, int v) { return v < a ? a : v > b ? b : v; }
INL uint8_t px(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
INL int32_t MV(int x, int y) { return (int32_t)((uint32_t)y << 16 | (uint16_t)x); }
INL int mvx(int32_t m) { return (int16_t)m; }
INL int mvy(int32_t m) { return m >> 16; }
INL void add(volatile int *p, int n) { __atomic_add_fetch(p, n, __ATOMIC_ACQ_REL); }
INL int clip_cqp(int qp, int off) { return cqp_of[clip3(0, 51, qp + off)]; }

/* ======================================================================
 * Bits
 * ====================================================================== */
INL uint32_t peek(struct bits *b, int n)        /* up to 25 */
{
    int at = b->at >> 3;
    uint32_t v = (uint32_t)b->d[at] << 24 | (uint32_t)b->d[at + 1] << 16 | (uint32_t)b->d[at + 2] << 8 | b->d[at + 3];
    return v << (b->at & 7) >> (32 - n);
}
INL void skip(struct bits *b, int n) { b->at = MIN(b->at + n, b->end); }       /* (there are noughts after the end) */
static uint32_t get(struct bits *b, int n)
{
    uint32_t v = 0;
    if (n > 16)
        v = peek(b, 16), skip(b, 16), n -= 16, v <<= n;
    if (n)
        v |= peek(b, n), skip(b, n);
    return v;
}
static int ue(struct bits *b)
{
    int z = 0;
    while (z < 32 && b->at < b->end && !peek(b, 1))
        skip(b, 1), z++;
    skip(b, 1);
    if (z > 30)
        return 0x7ffffff;
    return (int)((1u << z) - 1 + (z ? get(b, z) : 0));
}
static int se(struct bits *b) { int v = ue(b); return v & 1 ? (v + 1) >> 1 : -(v >> 1); }

static void lay(uint16_t *t, int wide, int cut, int len, int code, int value)   /* a code into a table of the next `wide` bits after `cut` noughts */
{
    len -= cut;
    if (len < 1 || len > wide)
        return;
    for (int i = 0; i < 1 << (wide - len); i++)
        t[(code << (wide - len)) + i] = (uint16_t)((len + cut) << 8 | value);
}
static void make_tables(void)
{
    if (tables)
        return;
    int x = 0, y = 0;
    for (int i = 0; i < 64; i++) {              /* to and fro, in slanting lines */
        zig8[i] = (uint8_t)(y * 8 + x);
        if ((x + y) & 1)
            y == 7 ? x++ : x == 0 ? y++ : (x--, y++);
        else
            x == 7 ? y++ : y == 0 ? x++ : (x++, y--);
    }
    for (int s = 0; s < 64; s++)
        for (int m = 0; m < 2; m++) {
            step[s * 2 + m][0] = (uint8_t)(hv_next[s][1] * 2 + m);
            step[s * 2 + m][1] = (uint8_t)(hv_next[s][0] * 2 + (s ? m : !m));
        }
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 68; i++)
            if (hv_token_len[k][i]) {
                if (hv_token_len[k][i] <= 10)
                    lay(tok[k], 10, 0, hv_token_len[k][i], hv_token_bits[k][i], i);
                if (hv_token_len[k][i] > 6 && !(hv_token_bits[k][i] >> (hv_token_len[k][i] - 6)))
                    lay(tok_deep[k], 10, 6, hv_token_len[k][i], hv_token_bits[k][i], i);
            }
    for (int i = 0; i < 20; i++)
        if (hv_ctoken_len[i])
            lay(ctok, 8, 0, hv_ctoken_len[i], hv_ctoken_bits[i], i);
    for (int k = 0; k < 15; k++)
        for (int i = 0; i < 16; i++)
            if (hv_zeros_len[k][i])
                lay(zer[k], 9, 0, hv_zeros_len[k][i], hv_zeros_bits[k][i], i);
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < 4; i++)
            if (hv_czeros_len[k][i])
                lay(czer[k], 3, 0, hv_czeros_len[k][i], hv_czeros_bits[k][i], i);
    for (int k = 0; k < 7; k++)
        for (int i = 0; i < 16; i++)
            if (hv_run_len[k][i])
                lay(runv[k], 11, 0, hv_run_len[k][i], hv_run_bits[k][i], i);
    tables = true;
}

/* ======================================================================
 * The parameter sets
 * ====================================================================== */
static const uint8_t aspects[17][2] = { { 0, 0 }, { 1, 1 }, { 12, 11 }, { 10, 11 }, { 16, 11 }, { 40, 33 }, { 24, 11 }, { 20, 11 }, { 32, 11 }, { 80, 33 },
                                        { 18, 11 }, { 15, 11 }, { 64, 33 }, { 160, 99 }, { 4, 3 }, { 3, 2 }, { 2, 1 } };
/* Scaling lists: those not sent are as the one before them, or as `back`. */
static void scaling(struct bits *b, uint8_t s4[6][16], uint8_t s8[2][64], const uint8_t b4[6][16], const uint8_t b8[2][64], int n)
{
    for (int i = 0; i < 8; i++) {
        uint8_t *to = i < 6 ? s4[i] : s8[i - 6];
        int size = i < 6 ? 16 : 64;
        bool first = i == 0 || i == 3 || i >= 6;
        const uint8_t *dflt = i < 6 ? hv_scale4[i / 3] : hv_scale8[i - 6], *back = !first ? s4[i - 1] : i < 6 ? b4[i] : b8[i - 6];
        if (i >= n || !get(b, 1)) {
            memmove(to, back, (size_t)size);
            continue;
        }
        int last = 8, next = 8;
        for (int k = 0; k < size; k++) {
            if (next) {
                next = (last + se(b)) & 255;
                if (!k && !next) {
                    memcpy(to, dflt, (size_t)size);
                    break;
                }
            }
            last = next ? next : last;
            to[size == 16 ? zig4[k] : zig8[k]] = (uint8_t)last;
        }
    }
}
static int read_sps(struct hv *h, struct bits *b)
{
    static struct sps s;
    memset(&s, 0, sizeof s);
    s.profile = (int)get(b, 8);
    skip(b, 8);
    s.level = (int)get(b, 8);
    int id = ue(b);
    if (id > 31)
        return HV_BAD;
    s.chroma = 1;
    memset(s.s4, 16, sizeof s.s4), memset(s.s8, 16, sizeof s.s8);
    if (s.profile == 100 || s.profile == 110 || s.profile == 122 || s.profile == 244 || s.profile == 44 || s.profile == 83 || s.profile == 86 || s.profile == 118 || s.profile == 128) {
        s.chroma = ue(b);
        if (s.chroma == 3)
            skip(b, 1);
        int dy = ue(b), dc = ue(b);
        if (s.chroma != 1 || dy || dc || get(b, 1)) {
            h->why = "This film has more colours in it than the Fleapit can show (10 bits, or 4:2:2).";
            return HV_NOT;
        }
        s.mult = get(b, 1);
        if (s.mult) {
            uint8_t b4[6][16], b8[2][64];
            for (int i = 0; i < 6; i++)
                memcpy(b4[i], hv_scale4[i / 3], 16);
            memcpy(b8, hv_scale8, sizeof b8);
            scaling(b, s.s4, s.s8, (const uint8_t (*)[16])b4, (const uint8_t (*)[64])b8, 8);
        }
    }
    s.log2_fn = ue(b) + 4;
    s.poc_type = ue(b);
    if (s.poc_type == 0) {
        s.log2_poc = ue(b) + 4;
    } else if (s.poc_type == 1) {
        s.delta0 = get(b, 1);
        s.off_nonref = se(b);
        s.off_top = se(b);
        s.ncycle = ue(b);
        if (s.ncycle > 255)
            return HV_BAD;
        for (int i = 0; i < s.ncycle; i++)
            s.cycle[i] = se(b);
    }
    s.refs = ue(b);
    skip(b, 1);
    s.w = ue(b) + 1, s.h = ue(b) + 1;
    s.frames = get(b, 1);
    if (s.log2_fn > 16 || s.log2_poc > 16 || s.poc_type > 2 || s.refs > 16 || s.w < 1 || s.h < 1 || s.w > 512 || s.h > 512)
        return HV_BAD;
    if (!s.frames) {
        h->why = "This film is interlaced, as television used to be. The Fleapit can't show those.";
        return HV_NOT;
    }
    s.infer = get(b, 1);
    if (get(b, 1))
        for (int i = 0; i < 4; i++)
            s.crop[i] = ue(b) * 2;
    if (s.w * 16 > W_MAX || s.h * 16 > H_MAX) {
        h->why = "This film is bigger than 1920 by 1080, and the screen here isn't that big.";
        return HV_NOT;
    }
    if (s.crop[0] + s.crop[1] >= s.w * 16 || s.crop[2] + s.crop[3] >= s.h * 16)
        memset(s.crop, 0, sizeof s.crop);
    s.aw = s.ah = 1;
    s.matrix = s.h * 16 >= 720 ? 1 : 6;
    if (get(b, 1)) {
        if (get(b, 1)) {
            int k = (int)get(b, 8);
            if (k == 255)
                s.aw = (int)get(b, 16), s.ah = (int)get(b, 16);
            else if (k && k < 17)
                s.aw = aspects[k][0], s.ah = aspects[k][1];
            if (!s.aw || !s.ah)
                s.aw = s.ah = 1;
        }
        if (get(b, 1))
            skip(b, 1);
        if (get(b, 1)) {
            skip(b, 3);
            s.full = get(b, 1);
            if (get(b, 1)) {
                skip(b, 16);
                int m = (int)get(b, 8);
                if (m != 2)
                    s.matrix = m;
            }
        }
    }
    s.ok = true;
    h->sps[id] = s;
    h->dq_ok = false;
    return HV_OK;
}
static int read_pps(struct hv *h, struct bits *b)
{
    struct pps p;
    memset(&p, 0, sizeof p);
    int id = ue(b);
    p.sps = ue(b);
    if (id > 255 || p.sps > 31)
        return HV_BAD;
    p.cabac = get(b, 1);
    p.pocs = get(b, 1);
    if (ue(b)) {
        h->why = "This film's pictures are cut up in a way the Fleapit can't put together.";
        return HV_NOT;
    }
    p.refs[0] = ue(b) + 1, p.refs[1] = ue(b) + 1;
    p.wp = get(b, 1);
    p.wbi = (int)get(b, 2);
    p.qp = se(b) + 26;
    se(b);
    p.cqp[0] = p.cqp[1] = se(b);
    p.deblock = get(b, 1);
    p.constrained = get(b, 1);
    p.redundant = get(b, 1);
    const struct sps *s = &h->sps[p.sps];
    memcpy(p.s4, s->s4, sizeof p.s4), memcpy(p.s8, s->s8, sizeof p.s8);
    if (!s->ok)
        memset(p.s4, 16, sizeof p.s4), memset(p.s8, 16, sizeof p.s8);
    int end = b->end;                           /* is there more than the bit that ends it? */
    while (end > b->at && !(b->d[(end - 1) >> 3] >> (7 - ((end - 1) & 7)) & 1))
        end--;
    if (b->at < end - 1) {
        p.t8 = get(b, 1);
        if (get(b, 1)) {
            uint8_t b4[6][16], b8[2][64];
            for (int i = 0; i < 6; i++)
                memcpy(b4[i], s->mult ? s->s4[i] : hv_scale4[i / 3], 16);
            memcpy(b8, s->mult ? s->s8 : hv_scale8, sizeof b8);
            scaling(b, p.s4, p.s8, (const uint8_t (*)[16])b4, (const uint8_t (*)[64])b8, 6 + 2 * p.t8);
        }
        p.cqp[1] = se(b);
    }
    if (p.refs[0] > 32 || p.refs[1] > 32)
        return HV_BAD;
    p.ok = true;
    h->pps[id] = p;
    h->dq_ok = false;
    return HV_OK;
}
static void make_dq(struct hv *h)
{
    static const uint8_t n4[6][3] = { { 10, 16, 13 }, { 11, 18, 14 }, { 13, 20, 16 }, { 14, 23, 18 }, { 16, 25, 20 }, { 18, 29, 23 } };
    static const uint8_t n8[6][6] = { { 20, 18, 32, 19, 25, 24 }, { 22, 19, 35, 21, 28, 26 }, { 26, 23, 42, 24, 33, 31 },
                                      { 28, 25, 45, 26, 35, 33 }, { 32, 28, 51, 30, 40, 38 }, { 36, 32, 58, 34, 46, 43 } };
    if (h->dq_ok)
        return;
    h->dq_ok = true;
    for (int q = 0; q < 52; q++) {
        for (int k = 0; k < 6; k++)
            for (int i = 0; i < 16; i++)
                h->dq4[k][q][i] = (h->pp->s4[k][i] * n4[q % 6][(i & 1) && (i & 4) ? 1 : !(i & 1) && !(i & 4) ? 0 : 2]) << (q / 6);
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < 64; i++) {
                int x = i & 3, y = i >> 3 & 3;
                int c = !x && !y ? 0 : x & 1 && y & 1 ? 1 : x == 2 && y == 2 ? 2 : (!x && y & 1) || (x & 1 && !y) ? 3 : (!x && y == 2) || (x == 2 && !y) ? 4 : 5;
                h->dq8[k][q][i] = (h->pp->s8[k][i] * n8[q % 6][c]) << (q / 6);
            }
    }
}

/* ======================================================================
 * Where things are kept
 * ====================================================================== */
static bool make_room(struct hv *h)
{
    struct sps *s = h->s;
    if (h->mw == s->w && h->mh == s->h && h->npic)
        return true;
    if (h->npic) {
        h->why = "This film changes its size on the way, and the Fleapit lost its place.";
        return false;
    }
    h->mw = s->w, h->mh = s->h, h->stride = s->w * 16;
    size_t n = (size_t)s->w * (size_t)s->h;
    h->npic = MIN(MAX(s->refs, 1) + 9, HV_PICS);
    bool ok = true;
    for (int i = 0; i < h->npic; i++) {
        struct hv_pic *p = &h->pic[i];
        uint8_t *m = h->grab(n * 384 + 64);
        int32_t *v = h->grab(n * 16 * 4 * 2);
        int8_t *r = h->grab(n * 4 * 2 + n * 2 + sizeof(uint32_t) * 64 * MAXSL + 16);
        ok = ok && m && v && r;
        if (!ok)
            break;
        p->y = m, p->u = m + n * 256, p->v = p->u + n * 64;
        p->mv[0] = v, p->mv[1] = v + n * 16;
        p->list = (uint32_t (*)[2][32])(void *)r;
        r += sizeof(uint32_t) * 64 * MAXSL;
        p->slice = (uint16_t *)(void *)r, r += n * 2;
        p->ri[0] = r, p->ri[1] = r + n * 4;
    }
    for (int i = 0; i < HV_JOBS && ok; i++) {
        h->job[i].mb = h->grab(n * sizeof(struct mb));
        h->job[i].num = h->grab((n * 384 + 1024) * 2);
        h->job[i].sl = h->grab(MAXSL * sizeof(struct slice));
        ok = h->job[i].mb && h->job[i].num && h->job[i].sl;
    }
    h->lines = h->grab((size_t)h->mh * (size_t)h->stride * 2);
    h->prog = h->grab((size_t)h->mh * sizeof(int));
    h->sof = h->grab(n * 2);
    h->nb = h->grab(n * sizeof *h->nb);
    h->tnz = h->grab((size_t)h->mw * 8), h->tmode = h->grab((size_t)h->mw * 4), h->tmvd = h->grab((size_t)h->mw * sizeof *h->tmvd);
    if (!ok || !h->lines || !h->prog || !h->sof || !h->nb || !h->tnz || !h->tmode || !h->tmvd) {
        h->why = "There isn't enough memory to show this film. Quit some other programs, and try again.";
        h->npic = 0;
        return false;
    }
    return true;
}

/* ======================================================================
 * The arithmetic decoder
 * ====================================================================== */
INL void cab_more(struct cab *c)
{
    if (c->bits >= 16)
        return;
    uint32_t v = (uint32_t)c->p[0] << 24 | (uint32_t)c->p[1] << 16 | (uint32_t)c->p[2] << 8 | c->p[3];
    if (c->p < c->end)
        c->p += 4;
    c->val = c->val << 32 | v;
    c->bits += 32;
}
static void cab_start(struct cab *c, const uint8_t *p, const uint8_t *end)
{
    c->p = p, c->end = end;
    c->range = 510;
    c->val = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    c->p += 4;
    c->bits = 23;
}
INL int bin(struct cab *c, uint8_t *st)
{
    uint32_t s = *st, lps = hv_lps[s >> 1][c->range >> 6 & 3], r = c->range - lps;
    uint64_t sc = (uint64_t)r << c->bits;
    if (c->val < sc) {
        *st = step[s][0];
        int k = r < 256;
        c->range = r << k;
        c->bits -= k;
        cab_more(c);
        return (int)(s & 1);
    }
    c->val -= sc;
    *st = step[s][1];
    int k = __builtin_clz(lps) - 23;
    c->range = lps << k;
    c->bits -= k;
    cab_more(c);
    return (int)(~s & 1);
}
INL int even(struct cab *c)                     /* a bin as likely 0 as 1 */
{
    c->bits--;
    uint64_t sc = (uint64_t)c->range << c->bits;
    int v = c->val >= sc;
    if (v)
        c->val -= sc;
    cab_more(c);
    return v;
}
static int cab_end(struct cab *c)
{
    c->range -= 2;
    if (c->val >= (uint64_t)c->range << c->bits)
        return 1;
    if (c->range < 256)
        c->range <<= 1, c->bits--;
    cab_more(c);
    return 0;
}
#define B(i) bin(&h->c, &h->ctx[i])

/* ======================================================================
 * The numbers of a block. Each puts them, scaled, at out[scan[...]], and
 * says how many there were.
 * ====================================================================== */
static const uint8_t straight[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
static int cab_block(struct hv *h, int cat, int max, int16_t *out, const uint8_t *scan, const int32_t *dq, int half, int down)
{
    static const uint16_t sig0[6] = { 105, 120, 134, 149, 152, 402 }, last0[6] = { 166, 181, 195, 210, 213, 417 }, abs0[6] = { 227, 237, 247, 257, 266, 426 };
    struct cab c = h->c;
    uint8_t *sig = h->ctx + sig0[cat], *last = h->ctx + last0[cat], *lev = h->ctx + abs0[cat];
    uint8_t at[64];
    int n = 0, i = 0;
    if (cat == 5) {
        for (; i < 63; i++)
            if (bin(&c, sig + hv_sig8[i])) {
                at[n++] = (uint8_t)i;
                if (bin(&c, last + hv_last8[i]))
                    break;
            }
    } else if (cat == 3) {
        for (; i < 3; i++)
            if (bin(&c, sig + MIN(i, 2))) {
                at[n++] = (uint8_t)i;
                if (bin(&c, last + MIN(i, 2)))
                    break;
            }
    } else {
        for (; i < max - 1; i++)
            if (bin(&c, sig + i)) {
                at[n++] = (uint8_t)i;
                if (bin(&c, last + i))
                    break;
            }
    }
    if (i == max - 1)
        at[n++] = (uint8_t)i;
    int ones = 1, more = 0, top = cat == 3 ? 3 : 4;     /* (ones: one more than there were, or 0 once there was a bigger one) */
    for (int k = n - 1; k >= 0; k--) {
        int v = 1;
        if (bin(&c, lev + (more ? 0 : MIN(ones, 4)))) {
            uint8_t *s = lev + 5 + MIN(more, top);
            for (v = 2; v < 15 && bin(&c, s);)
                v++;
            if (v == 15) {
                int e = 0;
                while (e < 20 && even(&c))
                    v += 1 << e++;
                while (e--)
                    v += even(&c) << e;
            }
            more++;
        } else {
            ones++;
        }
        if (even(&c))
            v = -v;
        int p = scan[at[k]];
        out[p] = (int16_t)(dq ? (v * dq[p] + half) >> down : v);
    }
    h->c = c;
    return n;
}
static int vlc_block(struct hv *h, int nc, int max, int16_t *out, const uint8_t *scan, const int32_t *dq, int half, int down)
{
    struct bits *b = &h->b;
    int16_t val[16];
    uint16_t t;
    if (nc < 0) {
        t = ctok[peek(b, 8)];
    } else {
        int k = nc < 2 ? 0 : nc < 4 ? 1 : nc < 8 ? 2 : 3;
        uint32_t v = peek(b, 16);
        t = v >> 10 ? tok[k][v >> 6] : tok_deep[k][v & 1023];
        if (!t)
            t = tok[k][v >> 6];
    }
    if (!t) {
        b->at = b->end;
        return 0;
    }
    skip(b, t >> 8);
    int total = (t & 255) >> 2, ones = t & 3;
    if (!total)
        return 0;
    if (total > max) {
        b->at = b->end;
        return 0;
    }
    int suffix = total > 10 && ones < 3, i = 0;
    for (; i < ones; i++)
        val[i] = get(b, 1) ? -1 : 1;
    for (; i < total; i++) {
        int z = 0;
        while (z < 16 && !peek(b, 1) && b->at < b->end)
            skip(b, 1), z++;
        skip(b, 1);
        int code = MIN(15, z) << suffix, size = z == 14 && !suffix ? 4 : z >= 15 ? z - 3 : suffix;
        if (size)
            code += (int)get(b, size);
        if (z >= 15 && !suffix)
            code += 15;
        if (z >= 16)
            code += (1 << (z - 3)) - 4096;
        if (i == ones && ones < 3)
            code += 2;
        int v = code & 1 ? (-code - 1) >> 1 : (code + 2) >> 1;
        val[i] = (int16_t)v;
        if (!suffix)
            suffix = 1;
        if (ABS(v) > 3 << (suffix - 1) && suffix < 6)
            suffix++;
    }
    int zeros = 0;
    if (total < max) {
        t = nc < 0 ? czer[total - 1][peek(b, 3)] : zer[total - 1][peek(b, 9)];
        skip(b, t >> 8);
        zeros = t & 255;
    }
    int at = zeros + total - 1;
    for (i = 0; i < total; i++) {
        if (at >= max || at < 0) {
            b->at = b->end;
            return total;
        }
        int p = scan[at];
        out[p] = (int16_t)(dq ? (val[i] * dq[p] + half) >> down : val[i]);
        int run = 0;
        if (zeros > 0 && i < total - 1) {
            t = runv[MIN(zeros, 7) - 1][peek(b, 11)];
            skip(b, t >> 8);
            run = t & 255;
            zeros -= run;
        }
        at -= 1 + run;
    }
    return total;
}

/* How many there were in the blocks to the left and above: for Y, x and y in
 * blocks; for U and V (1, 2) in theirs. -1: there is no such block. */

/* ======================================================================
 * Motion, foretold
 * ====================================================================== */
enum { NONE = -1, NOT_THERE = -2 };
static void load_motion(struct hv *h, int l)
{
    struct hv_pic *p = h->cur;
    const int32_t *mv = p->mv[l];
    const int8_t *ri = p->ri[l];
    int32_t *m = h->mvc[l];
    int8_t *r = h->rc[l];
    int n = h->mbn;
    memset(r, NOT_THERE, sizeof h->rc[l]);
    memset(h->md[l], 0, sizeof h->md[l]);
    if (h->at) {
        int a = n - h->mw;
        for (int x = 0; x < 4; x++) {
            m[C(x, -1)] = mv[a * 16 + 12 + x];
            r[C(x, -1)] = ri[a * 4 + 2 + (x >> 1)];
            h->md[l][C(x, -1)][0] = h->tmvd[h->mx][l][x][0], h->md[l][C(x, -1)][1] = h->tmvd[h->mx][l][x][1];
        }
    }
    if (h->ar)
        m[C(4, -1)] = mv[(n - h->mw + 1) * 16 + 12], r[C(4, -1)] = ri[(n - h->mw + 1) * 4 + 2];
    if (h->ac)
        m[C(-1, -1)] = mv[(n - h->mw - 1) * 16 + 15], r[C(-1, -1)] = ri[(n - h->mw - 1) * 4 + 3];
    if (h->al)
        for (int y = 0; y < 4; y++) {
            m[C(-1, y)] = mv[(n - 1) * 16 + y * 4 + 3];
            r[C(-1, y)] = ri[(n - 1) * 4 + (y >> 1) * 2 + 1];
            h->md[l][C(-1, y)][0] = h->lmvd[l][y][0], h->md[l][C(-1, y)][1] = h->lmvd[l][y][1];
        }
}
INL int mid(int a, int b, int c) { int lo = MIN(a, b), hi = MAX(a, b); return c < lo ? lo : c > hi ? hi : c; }
static int corner(struct hv *h, int l, int x, int y, int w, int32_t *m)
{
    int at = C(x + w, y - 1);
    if (h->rc[l][at] == NOT_THERE)
        at = C(x - 1, y - 1);
    *m = h->mvc[l][at];
    return h->rc[l][at];
}
static int32_t foretell(struct hv *h, int l, int ref, int x, int y, int w, int hh)
{
    int a = C(x - 1, y), b = C(x, y - 1);
    const int8_t *r = h->rc[l];
    const int32_t *m = h->mvc[l];
    int32_t mc, ma = r[a] >= 0 ? m[a] : 0, mb = r[b] >= 0 ? m[b] : 0;
    int rc = corner(h, l, x, y, w, &mc);
    if (rc < 0)
        mc = 0;
    if (w == 4 && hh == 2) {
        if (!y && r[b] == ref)
            return mb;
        if (y && r[a] == ref)
            return ma;
    } else if (w == 2 && hh == 4) {
        if (!x && r[a] == ref)
            return ma;
        if (x && rc == ref)
            return mc;
    }
    int same = (r[a] == ref) + (r[b] == ref) + (rc == ref);
    if (same == 1)
        return r[a] == ref ? ma : r[b] == ref ? mb : mc;
    if (r[b] == NOT_THERE && rc == NOT_THERE && r[a] != NOT_THERE)
        return ma;
    return MV(mid(mvx(ma), mvx(mb), mvx(mc)), mid(mvy(ma), mvy(mb), mvy(mc)));
}
INL void fill(struct hv *h, int l, int x, int y, int w, int hh, int ref, int32_t m)
{
    for (int j = y; j < y + hh; j++)
        for (int i = x; i < x + w; i++)
            h->rc[l][C(i, j)] = (int8_t)ref, h->mvc[l][C(i, j)] = m;
}
static void store_motion(struct hv *h)
{
    struct hv_pic *p = h->cur;
    for (int l = 0; l < 2; l++)
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++) {
                p->mv[l][h->mbn * 16 + y * 4 + x] = h->rc[l][C(x, y)] >= 0 ? h->mvc[l][C(x, y)] : 0;
                p->ri[l][h->mbn * 4 + (y >> 1) * 2 + (x >> 1)] = (int8_t)MAX(h->rc[l][C(x, y)], -1);
            }
}
static void no_motion(struct hv *h)
{
    struct hv_pic *p = h->cur;
    for (int l = 0; l < 2; l++) {
        memset(&p->mv[l][h->mbn * 16], 0, 64);
        memset(&p->ri[l][h->mbn * 4], -1, 4);
    }
    memset(h->tmvd[h->mx], 0, sizeof h->tmvd[0]);
    memset(h->lmvd, 0, sizeof h->lmvd);
}

/* ---- motion nobody sent: from the neighbours, or from the picture after ---- */
struct direct { int32_t mv[2][16]; int8_t ref[2][4]; };
static void col_of(struct hv *h, int k, int *ref, int32_t *mv, uint32_t *serial)       /* what the same place did there; k: of 16 */
{
    struct hv_pic *c = h->j->sl[h->sn].list[1][0];
    int b8 = (k >> 3) * 2 + (k >> 1 & 1), n = h->mbn, l = 0;
    *ref = -1, *mv = 0, *serial = 0;
    if (!c || !c->mv[0])
        return;
    if (c->ri[0][n * 4 + b8] < 0)
        l = 1;
    if (c->ri[l][n * 4 + b8] < 0)
        return;
    *ref = c->ri[l][n * 4 + b8];
    *mv = c->mv[l][n * 16 + k];
    *serial = c->list[c->slice[n]][l][*ref & 31];
}
static int scale_of(int cur, int p0, int p1)    /* how far this one is between those, in 256ths */
{
    int tb = clip3(-128, 127, cur - p0), td = clip3(-128, 127, p1 - p0);
    if (!td)
        return 256;
    int tx = (16384 + ABS(td / 2)) / td;
    return clip3(-1024, 1023, (tb * tx + 32) >> 6);
}
static bool is_long(struct hv *h, struct hv_pic *p)
{
    for (int i = 0; i < h->ndpb; i++)
        if (h->dpb[i].p == p)
            return h->dpb[i].lg;
    return false;
}
static void directly(struct hv *h, struct direct *d)    /* (the borders of both lists are loaded, and the inside is not) */
{
    struct slice *s = &h->j->sl[h->sn];
    static const uint8_t far[16] = { 0, 0, 3, 3, 0, 0, 3, 3, 12, 12, 15, 15, 12, 12, 15, 15 };
    if (h->spatial) {
        int ref[2];
        int32_t mv[2] = { 0, 0 };
        for (int l = 0; l < 2; l++) {
            int32_t m;
            int a = h->rc[l][C(-1, 0)], b = h->rc[l][C(0, -1)], c = corner(h, l, 0, 0, 4, &m);
            unsigned r = MIN(MIN((unsigned)a, (unsigned)b), (unsigned)c);       /* (below nought: very big) */
            ref[l] = r < 32 ? (int)r : -1;
            if (ref[l] >= 0)
                mv[l] = foretell(h, l, ref[l], 0, 0, 4, 4);
        }
        bool nil = ref[0] < 0 && ref[1] < 0;
        if (nil)
            ref[0] = ref[1] = 0;
        for (int l = 0; l < 2; l++)
            memset(d->ref[l], ref[l], 4);
        bool still = !nil && s->list[1][0] && !is_long(h, s->list[1][0]) && (ref[0] == 0 || ref[1] == 0);
        for (int k = 0; k < 16; k++) {
            int32_t m0 = ref[0] >= 0 ? mv[0] : 0, m1 = ref[1] >= 0 ? mv[1] : 0;
            if (still) {
                int cr;
                int32_t cm;
                uint32_t id;
                col_of(h, h->s->infer ? far[k] : k, &cr, &cm, &id);
                if (cr == 0 && mvx(cm) >= -1 && mvx(cm) <= 1 && mvy(cm) >= -1 && mvy(cm) <= 1) {
                    if (ref[0] == 0)
                        m0 = 0;
                    if (ref[1] == 0)
                        m1 = 0;
                }
            }
            d->mv[0][k] = m0, d->mv[1][k] = m1;
        }
        return;
    }
    memset(d->ref, 0, sizeof d->ref);
    for (int k = 0; k < 16; k++) {
        int cr, r0 = 0;
        int32_t cm;
        uint32_t id;
        col_of(h, h->s->infer ? far[k] : k, &cr, &cm, &id);
        if (cr >= 0)
            for (int i = 0; i < s->n[0]; i++)
                if (s->list[0][i] && s->list[0][i]->serial == id) {
                    r0 = i;
                    break;
                }
        d->ref[0][(k >> 3) * 2 + (k >> 1 & 1)] = (int8_t)r0;
        struct hv_pic *p0 = s->list[0][r0], *p1 = s->list[1][0];
        if (!p0 || !p1 || p0->poc == p1->poc || is_long(h, p0)) {
            d->mv[0][k] = cm, d->mv[1][k] = 0;
            continue;
        }
        int sc = scale_of(h->cur->poc, p0->poc, p1->poc), x = (sc * mvx(cm) + 128) >> 8, y = (sc * mvy(cm) + 128) >> 8;
        d->mv[0][k] = MV(x, y), d->mv[1][k] = MV(x - mvx(cm), y - mvy(cm));
    }
}
static void fill_direct(struct hv *h, const struct direct *d, int l, int b8)
{
    int x0 = (b8 & 1) * 2, y0 = (b8 >> 1) * 2;
    for (int y = y0; y < y0 + 2; y++)
        for (int x = x0; x < x0 + 2; x++)
            h->rc[l][C(x, y)] = d->ref[l][b8], h->mvc[l][C(x, y)] = d->mv[l][y * 4 + x];
}

/* ======================================================================
 * Macroblocks
 * ====================================================================== */
static int read_ref(struct hv *h, int l, int b8, const uint8_t pos[2][4])
{
    int n = h->nact[l];
    if (n == 1)
        return 0;
    if (!h->cabac) {
        if (n == 2)
            return !get(&h->b, 1);
        int v = ue(&h->b);
        return v < n ? v : 0;
    }
    int a = b8 & 1 ? pos[l][b8 - 1] : h->al && h->nb[h->mbn - 1].refpos >> (l * 4 + b8 + 1) & 1;
    int b = b8 & 2 ? pos[l][b8 - 2] : h->at && h->nb[h->mbn - h->mw].refpos >> (l * 4 + b8 + 2) & 1;
    int c = (a ? 1 : 0) + (b ? 2 : 0), v = 0;
    while (B(54 + c)) {
        c = (c >> 2) + 4;
        if (++v >= 32)
            return 0;
    }
    return v < n ? v : 0;
}
static int cab_mvd(struct hv *h, int base, int sum)
{
    if (!B(base + (sum < 3 ? 0 : sum > 32 ? 2 : 1)))
        return 0;
    int v = 1, c = 3;
    while (v < 9 && B(base + c)) {
        if (c < 6)
            c++;
        v++;
    }
    if (v >= 9) {
        int k = 3;
        while (k < 20 && even(&h->c))
            v += 1 << k++;
        while (k--)
            v += even(&h->c) << k;
    }
    return even(&h->c) ? -v : v;
}
static void read_mv(struct hv *h, int l, int x, int y, int w, int hh, int ref)
{
    int32_t p = foretell(h, l, ref, x, y, w, hh);
    int dx, dy;
    if (h->cabac) {
        const uint8_t *a = h->md[l][C(x - 1, y)], *b = h->md[l][C(x, y - 1)];
        dx = cab_mvd(h, 40, a[0] + b[0]);
        dy = cab_mvd(h, 47, a[1] + b[1]);
        for (int j = y; j < y + hh; j++)
            for (int i = x; i < x + w; i++)
                h->md[l][C(i, j)][0] = (uint8_t)MIN(ABS(dx), 100), h->md[l][C(i, j)][1] = (uint8_t)MIN(ABS(dy), 100);
    } else {
        dx = se(&h->b);
        dy = se(&h->b);
    }
    fill(h, l, x, y, w, hh, ref, MV(mvx(p) + dx, mvy(p) + dy));
}
static void edges_of_mvd(struct hv *h)
{
    if (!h->cabac)
        return;
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 2; k++)
                h->tmvd[h->mx][l][i][k] = h->md[l][C(i, 3)][k], h->lmvd[l][i][k] = h->md[l][C(3, i)][k];
}
static void simplest(struct hv *h, struct mb *m)        /* all of it may move as one, or as quarters */
{
    bool one = true, quarters = true;
    for (int l = 0; l < 2; l++) {
        const int32_t *v = h->mvc[l];
        const int8_t *r = h->rc[l];
        for (int b = 0; b < 4; b++) {
            int x = (b & 1) * 2, y = (b >> 1) * 2;
            int32_t o = v[C(x, y)];
            if (r[C(x, y)] != r[C(0, 0)] || (r[C(x, y)] >= 0 && o != v[C(0, 0)]))
                one = false;
            if (r[C(x, y)] >= 0 && (v[C(x + 1, y)] != o || v[C(x, y + 1)] != o || v[C(x + 1, y + 1)] != o))
                quarters = one = false;
        }
    }
    m->part = one ? 0 : 3;
    memset(m->sub, quarters ? 0 : 3, 4);
}

static const uint8_t b_uses[18][2] = { { 1, 1 }, { 1, 1 }, { 2, 2 }, { 2, 2 }, { 1, 2 }, { 1, 2 }, { 2, 1 }, { 2, 1 }, { 1, 3 }, { 1, 3 }, { 2, 3 }, { 2, 3 },
                                       { 3, 1 }, { 3, 1 }, { 3, 2 }, { 3, 2 }, { 3, 3 }, { 3, 3 } };
static const uint8_t bs_uses[13] = { 0, 1, 2, 3, 1, 1, 2, 2, 3, 3, 1, 2, 3 }, bs_shape[13] = { 0, 0, 0, 0, 1, 2, 1, 2, 1, 2, 3, 3, 3 };

static int cab_sub(struct hv *h, bool b)
{
    if (!b)
        return B(21) ? 0 : !B(22) ? 1 : B(23) ? 2 : 3;
    if (!B(36))
        return 0;
    if (!B(37))
        return 1 + B(39);
    int t = 3;
    if (B(38)) {
        if (B(39))
            return 11 + B(39);
        t += 4;
    }
    t += 2 * B(39);
    return t + B(39);
}

/* The motion of a macroblock whose type is told: P 0 to 4, B 1 to 22. True
 * if its numbers may come in eights. */
static bool inter(struct hv *h, struct mb *m, int type)
{
    bool b = h->type == 1, eights = true;
    uint8_t uses[4], shape = 0, pos[2][4];
    int sub[4] = { 0 }, ref[2][4];
    bool dir[4] = { false }, quarters = b ? type == 22 : type >= 3;
    struct direct d;
    struct nb *nb = &h->nb[h->mbn];
    memset(pos, 0, sizeof pos);
    memset(ref, -1, sizeof ref);
    load_motion(h, 0);
    load_motion(h, 1);
    if (quarters) {
        shape = 3;
        for (int i = 0; i < 4; i++) {
            sub[i] = h->cabac ? cab_sub(h, b) : ue(&h->b);
            if (sub[i] > (b ? 12 : 3))
                sub[i] = 0;
            uses[i] = b ? bs_uses[sub[i]] : 1;
            m->sub[i] = b ? bs_shape[sub[i]] : (uint8_t)sub[i];
            dir[i] = b && !sub[i];
            if (dir[i] ? !h->s->infer : m->sub[i])
                eights = false;
        }
        if (dir[0] || dir[1] || dir[2] || dir[3]) {
            directly(h, &d);
            if (!h->s->infer)
                for (int i = 0; i < 4; i++)
                    if (dir[i])
                        m->sub[i] = 3;
        }
    } else if (!b || type < 4) {
        shape = b ? 0 : (uint8_t)type;
        memset(uses, b ? type : 1, 4);
    } else {
        shape = type & 1 ? 2 : 1;
        const uint8_t *u = b_uses[type - 4];
        for (int i = 0; i < 4; i++)
            uses[i] = u[shape == 1 ? i >> 1 : i & 1];
    }
    m->part = shape;
    static const uint8_t firsts[4] = { 1, 5, 3, 15 };   /* the quarter each part begins with */
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < 4; i++) {
            if (!(firsts[shape] >> i & 1))
                continue;
            int r = dir[i] || !(uses[i] >> l & 1) ? -1 : !b && type == 4 ? 0 : read_ref(h, l, i, (const uint8_t (*)[4])pos);
            for (int k = 0; k < 4; k++)
                if (shape == 0 || (shape == 1 && k >> 1 == i >> 1) || (shape == 2 && (k & 1) == (i & 1)) || k == i)
                    ref[l][k] = r, pos[l][k] = r > 0;
        }
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < 4; i++) {
            if (!(firsts[shape] >> i & 1))
                continue;
            int x = (i & 1) * 2, y = (i >> 1) * 2, w = shape == 0 || shape == 1 ? 4 : 2, hh = shape == 0 || shape == 2 ? 4 : 2, r = ref[l][i];
            if (dir[i]) {
                fill_direct(h, &d, l, i);
            } else if (r < 0) {
                fill(h, l, x, y, w, hh, -1, 0);
            } else if (shape < 3 || !m->sub[i]) {
                read_mv(h, l, x, y, w, hh, r);
            } else {
                int sw = m->sub[i] == 1 ? 2 : 1, sh = m->sub[i] == 2 ? 2 : 1;
                for (int v = 0; v < 2; v += sh)
                    for (int u = 0; u < 2; u += sw)
                        read_mv(h, l, x + u, y + v, sw, sh, r);
            }
        }
    nb->refpos = 0;
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < 4; i++)
            nb->refpos |= (uint8_t)(pos[l][i] << (l * 4 + i));
    store_motion(h);
    edges_of_mvd(h);
    return eights;
}
static void pskip(struct hv *h, struct mb *m)
{
    load_motion(h, 0);
    int a = C(-1, 0), b = C(0, -1);
    int32_t v = 0;
    if (!(h->rc[0][a] == NOT_THERE || h->rc[0][b] == NOT_THERE || (h->rc[0][a] == 0 && !h->mvc[0][a]) || (h->rc[0][b] == 0 && !h->mvc[0][b])))
        v = foretell(h, 0, 0, 0, 0, 4, 4);
    int n = h->mbn;
    for (int i = 0; i < 16; i++)
        h->cur->mv[0][n * 16 + i] = v, h->cur->mv[1][n * 16 + i] = 0;
    memset(&h->cur->ri[0][n * 4], 0, 4);
    memset(&h->cur->ri[1][n * 4], -1, 4);
    memset(h->tmvd[h->mx], 0, sizeof h->tmvd[0]);
    memset(h->lmvd, 0, sizeof h->lmvd);
    m->part = 0;
}
static void bdirect(struct hv *h, struct mb *m)
{
    struct direct d;
    load_motion(h, 0);
    load_motion(h, 1);
    directly(h, &d);
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < 4; i++)
            fill_direct(h, &d, l, i);
    simplest(h, m);
    store_motion(h);
    memset(h->tmvd[h->mx], 0, sizeof h->tmvd[0]);
    memset(h->lmvd, 0, sizeof h->lmvd);
}

static int cab_intra_type(struct hv *h, int base, bool islice)
{
    if (islice) {
        int c = (h->al && !h->nb[h->mbn - 1].nxn) + (h->at && !h->nb[h->mbn - h->mw].nxn);
        if (!B(base + c))
            return 0;
        base += 2;
    } else if (!B(base)) {
        return 0;
    }
    if (cab_end(&h->c))
        return 25;
    int s = islice, t = 1 + 12 * B(base + 1);
    if (B(base + 2))
        t += 4 + 4 * B(base + 2 + s);
    t += 2 * B(base + 3 + s);
    return t + B(base + 3 + 2 * s);
}
static int cab_type(struct hv *h)               /* as CAVLC numbers them: P's intra from 5, B's from 23 */
{
    if (h->type == 2)
        return cab_intra_type(h, 3, true);
    if (h->type == 0) {
        if (B(14))
            return 5 + cab_intra_type(h, 17, false);
        if (!B(15))
            return 3 * B(16);
        return 2 - B(17);
    }
    int c = (h->al && !h->nb[h->mbn - 1].direct16) + (h->at && !h->nb[h->mbn - h->mw].direct16);
    if (!B(27 + c))
        return 0;
    if (!B(30))
        return 1 + B(32);
    int v = B(31) << 3;
    v |= B(32) << 2;
    v |= B(32) << 1;
    v |= B(32);
    if (v < 8)
        return v + 3;
    if (v == 13)
        return 23 + cab_intra_type(h, 32, false);
    if (v == 14)
        return 11;
    if (v == 15)
        return 22;
    v = v << 1 | B(32);
    return v - 4;
}
static int cab_cbp(struct hv *h)
{
    int a = h->al ? h->nb[h->mbn - 1].cbp : 15, b = h->at ? h->nb[h->mbn - h->mw].cbp : 15, v = 0;
    v |= B(73 + !(a >> 1 & 1) + 2 * !(b >> 2 & 1));
    v |= B(73 + !(v & 1) + 2 * !(b >> 3 & 1)) << 1;
    v |= B(73 + !(a >> 3 & 1) + 2 * !(v & 1)) << 2;
    v |= B(73 + !(v >> 2 & 1) + 2 * !(v >> 1 & 1)) << 3;
    a = h->al ? a >> 4 : 0, b = h->at ? b >> 4 : 0;
    if (B(77 + !!a + 2 * !!b))
        v |= (1 + B(81 + (a == 2) + 2 * (b == 2))) << 4;
    return v;
}

static void fold(struct hv *h, struct mb *m, uint32_t nz)       /* the numbers, without the empty blocks, to where they are kept */
{
    struct job *j = h->j;
    m->at = j->nnum, m->nz = nz;
    int16_t *to = j->num + j->nnum * 16;
    for (uint32_t w = nz; w; w &= w - 1, to += 16)
        memcpy(to, h->num + __builtin_ctz(w) * 16, 32);
    j->nnum += (uint32_t)__builtin_popcount(nz);
}
static void no_numbers(struct hv *h)
{
    memset(h->tnz[h->mx], 0, 8);
    memset(h->lnz, 0, 8);
}

static void numbers(struct hv *h, struct mb *m, int cbp)
{
    /* Each block's count, with a row above and a column to the left: Y, U, V. */
    int8_t n[3][5][5];
    bool intra = m->kind != K_INTER;
    int gone = h->cabac ? intra : -1;           /* what stands for a block that isn't there */
    for (int c = 0; c < 3; c++) {
        int wide = c ? 2 : 4, off = c ? 2 + c * 2 : 0;
        for (int i = 0; i < wide; i++) {
            n[c][0][i + 1] = (int8_t)(h->at ? h->tnz[h->mx][off + i] : gone);
            n[c][i + 1][0] = (int8_t)(h->al ? h->lnz[off + i] : gone);
        }
    }
    for (int c = 0; c < 3; c++)
        for (int y = 1; y < 5; y++)
            memset(&n[c][y][1], 0, 4);
    memset(h->num, 0, sizeof h->num);
    uint32_t nz = 0;
    int qp = m->qp;
    struct nb *nb = &h->nb[h->mbn], *L = h->al ? nb - 1 : NULL, *T = h->at ? nb - h->mw : NULL;
#define NC(t, x, y) ({ int a_ = (t)[(y) + 1][x], b_ = (t)[y][(x) + 1]; a_ >= 0 && b_ >= 0 ? (a_ + b_ + 1) >> 1 : a_ >= 0 ? a_ : b_ >= 0 ? b_ : 0; })
#define CF(t, x, y) (((t)[(y) + 1][x] != 0) + 2 * ((t)[y][(x) + 1] != 0))
    int dc = 0;
    nb->pcm = 0;
    if (m->kind == K_I16) {
        int16_t v[16] = { 0 };
        int got = 0;
        if (h->cabac) {
            int a = L ? L->pcm & 1 : 1, b = T ? T->pcm & 1 : 1;
            if (B(85 + a + 2 * b))
                got = cab_block(h, 0, 16, v, zig4, NULL, 0, 0), dc = 1;
        } else {
            got = vlc_block(h, NC(n[0], 0, 0), 16, v, zig4, NULL, 0, 0);
        }
        if (got) {
            int32_t t[16], f = h->dq4[0][qp][0];
            for (int i = 0; i < 4; i++) {
                int a = v[i * 4] + v[i * 4 + 1], b = v[i * 4] - v[i * 4 + 1], c = v[i * 4 + 2] + v[i * 4 + 3], d = v[i * 4 + 2] - v[i * 4 + 3];
                t[i * 4] = a + c, t[i * 4 + 1] = a - c, t[i * 4 + 2] = b - d, t[i * 4 + 3] = b + d;
            }
            for (int i = 0; i < 4; i++) {
                int a = t[i] + t[4 + i], b = t[i] - t[4 + i], c = t[8 + i] + t[12 + i], d = t[8 + i] - t[12 + i];
                int o[4] = { a + c, a - c, b - d, b + d };
                for (int y = 0; y < 4; y++) {
                    int k = (y & 1) * 2 + (i & 1) + (y >> 1) * 8 + (i >> 1) * 4, w = (o[y] * f + 32) >> 6;
                    h->num[k * 16] = (int16_t)w;
                    if (w)
                        nz |= 1u << k;
                }
            }
        }
    }
    for (int q = 0; q < 4; q++) {
        if (!(cbp >> q & 1))
            continue;
        int list = intra ? 0 : 3;
        if (m->t8 && h->cabac) {
            cab_block(h, 5, 64, h->num + q * 64, zig8, h->dq8[!intra][qp], 32, 6);
            nz |= 15u << q * 4;
            for (int i = 0; i < 4; i++)
                n[0][(q >> 1) * 2 + (i >> 1) + 1][(q & 1) * 2 + (i & 1) + 1] = 1;
            continue;
        }
        for (int i = 0; i < 4; i++) {
            int k = q * 4 + i, x = blk_x[k], y = blk_y[k], got = 0;
            if (m->t8) {
                uint8_t scan[16];
                for (int z = 0; z < 16; z++)
                    scan[z] = zig8[z * 4 + i];
                got = vlc_block(h, NC(n[0], x, y), 16, h->num + q * 64, scan, h->dq8[!intra][qp], 32, 6);
                if (got)
                    nz |= 15u << q * 4;
            } else if (m->kind == K_I16) {
                if (!h->cabac)
                    got = vlc_block(h, NC(n[0], x, y), 15, h->num + k * 16, zig4 + 1, h->dq4[0][qp], 8, 4);
                else if (B(85 + 4 + CF(n[0], x, y)))
                    got = cab_block(h, 1, 15, h->num + k * 16, zig4 + 1, h->dq4[0][qp], 8, 4);
            } else {
                if (!h->cabac)
                    got = vlc_block(h, NC(n[0], x, y), 16, h->num + k * 16, zig4, h->dq4[list][qp], 8, 4);
                else if (B(85 + 8 + CF(n[0], x, y)))
                    got = cab_block(h, 2, 16, h->num + k * 16, zig4, h->dq4[list][qp], 8, 4);
            }
            n[0][y + 1][x + 1] = (int8_t)got;
            if (got && !m->t8)
                nz |= 1u << k;
        }
    }
    struct slice *s = &h->j->sl[h->sn];
    if (cbp >> 4) {
        for (int c = 0; c < 2; c++) {
            int16_t v[4] = { 0 };
            int got = 0;
            if (h->cabac) {
                int a = L ? L->pcm >> (c + 1) & 1 : intra, b = T ? T->pcm >> (c + 1) & 1 : intra;
                if (B(85 + 12 + a + 2 * b))
                    got = cab_block(h, 3, 4, v, straight, NULL, 0, 0), dc |= 2 << c;
            } else {
                got = vlc_block(h, -1, 4, v, straight, NULL, 0, 0);
            }
            if (got) {
                int f = h->dq4[(intra ? 1 : 4) + c][clip_cqp(qp, s->cqp[c])][0];
                int o[4] = { v[0] + v[1] + v[2] + v[3], v[0] - v[1] + v[2] - v[3], v[0] + v[1] - v[2] - v[3], v[0] - v[1] - v[2] + v[3] };
                for (int i = 0; i < 4; i++) {
                    int w = (o[i] * f) >> 5;
                    h->num[(16 + c * 4 + i) * 16] = (int16_t)w;
                    if (w)
                        nz |= 1u << (16 + c * 4 + i);
                }
            }
        }
    }
    if (cbp >> 4 == 2)
        for (int c = 0; c < 2; c++) {
            const int32_t *dq = h->dq4[(intra ? 1 : 4) + c][clip_cqp(qp, s->cqp[c])];
            for (int i = 0; i < 4; i++) {
                int x = i & 1, y = i >> 1, k = 16 + c * 4 + i, got = 0;
                if (!h->cabac)
                    got = vlc_block(h, NC(n[c + 1], x, y), 15, h->num + k * 16, zig4 + 1, dq, 8, 4);
                else if (B(85 + 16 + CF(n[c + 1], x, y)))
                    got = cab_block(h, 4, 15, h->num + k * 16, zig4 + 1, dq, 8, 4);
                n[c + 1][y + 1][x + 1] = (int8_t)got;
                if (got)
                    nz |= 1u << k;
            }
        }
    nb->pcm = (uint8_t)dc;
    for (int c = 0; c < 3; c++) {
        int wide = c ? 2 : 4, off = c ? 2 + c * 2 : 0;
        for (int i = 0; i < wide; i++)
            h->tnz[h->mx][off + i] = (uint8_t)n[c][wide][i + 1], h->lnz[off + i] = (uint8_t)n[c][i + 1][wide];
    }
    fold(h, m, nz);
}

static void mode_edges(struct hv *h, const uint8_t *m)  /* m: 16 in rows, or NULL: all 2 */
{
    for (int i = 0; i < 4; i++)
        h->tmode[h->mx][i] = m ? m[12 + i] : 2, h->lmode[i] = m ? m[i * 4 + 3] : 2;
}

static int read_mb(struct hv *h)                /* HV_ */
{
    struct mb *m = &h->j->mb[h->mbn];
    struct nb *nb = &h->nb[h->mbn];
    struct slice *s = &h->j->sl[h->sn];
    int type = h->cabac ? cab_type(h) : ue(&h->b), it = -1;
    if (h->type == 2)
        it = type;
    else if (h->type == 0 && type >= 5)
        it = type - 5;
    else if (h->type == 1 && type >= 23)
        it = type - 23;
    if (it > 25 || h->j->nnum > (uint32_t)(h->mw * h->mh) * 24)
        return HV_BAD;                          /* (the same place told again and again fills it up) */
    memset(nb, 0, sizeof *nb);
    m->t8 = 0, m->nz = 0, m->at = h->j->nnum;
    int cbp = 0;
    if (it >= 0) {
        nb->intra = 1, nb->nxn = it == 0, nb->i16 = it > 0 && it < 25;
        no_motion(h);
        bool con = h->constrained;
        int W = h->mw, n = h->mbn;
        m->have = (uint8_t)((h->al && (!con || h->nb[n - 1].intra) ? A_LEFT : 0) | (h->at && (!con || h->nb[n - W].intra) ? A_TOP : 0) |
                            (h->ar && (!con || h->nb[n - W + 1].intra) ? A_RIGHT : 0) | (h->ac && (!con || h->nb[n - W - 1].intra) ? A_CORNER : 0));
    }
    if (it == 25) {
        m->kind = K_PCM, m->qp = 0;
        uint8_t *to = (uint8_t *)(h->j->num + h->j->nnum * 16);
        const uint8_t *from;
        if (h->cabac) {
            const uint8_t *base = h->raw;       /* (ending it read 7 bits more) */
            int bit = (int)(h->c.p - base) * 8 - h->c.bits + 7;
            bit = (bit + 7) & ~7;
            from = base + bit / 8;
            if (from + 384 > h->c.end)
                return HV_BAD;
            memcpy(to, from, 384);
            cab_start(&h->c, from + 384, h->c.end);
        } else {
            h->b.at = (h->b.at + 7) & ~7;
            if (h->b.at + 384 * 8 > h->b.end)
                return HV_BAD;
            memcpy(to, h->b.d + h->b.at / 8, 384);
            h->b.at += 384 * 8;
        }
        h->j->nnum += 12;
        memset(h->tnz[h->mx], 16, 8), memset(h->lnz, 16, 8);
        nb->cbp = 0x2f, nb->pcm = 7;
        mode_edges(h, NULL);
        h->last_dqp = 0;
        return HV_OK;
    }
    bool t8_may = false;
    if (it == 0) {
        m->kind = K_I4;
        if (h->pp->t8) {
            int c = (h->al && h->nb[h->mbn - 1].t8) + (h->at && h->nb[h->mbn - h->mw].t8);
            m->t8 = (uint8_t)(h->cabac ? B(399 + c) : (int)get(&h->b, 1));
        }
        if (m->t8)
            m->kind = K_I8;
        int8_t g[5][5];
        /* above and to the left: nothing (-1), something foretold otherwise (2), or its mode */
        for (int i = 0; i < 4; i++) {
            g[0][i + 1] = (int8_t)(!h->at || (h->constrained && !h->nb[h->mbn - h->mw].intra) ? -1 : h->tmode[h->mx][i]);
            g[i + 1][0] = (int8_t)(!h->al || (h->constrained && !h->nb[h->mbn - 1].intra) ? -1 : h->lmode[i]);
        }
        for (int k = 0; k < 16; k += m->t8 ? 4 : 1) {
            int x = blk_x[k], y = blk_y[k], a = g[y + 1][x], b = g[y][x + 1], p = a < 0 || b < 0 ? 2 : MIN(a, b), v;
            if (h->cabac ? B(68) : (int)get(&h->b, 1)) {
                v = p;
            } else {
                int r;
                if (h->cabac)
                    r = B(69), r |= B(69) << 1, r |= B(69) << 2;
                else
                    r = (int)get(&h->b, 3);
                v = r + (r >= p);
            }
            for (int j = 0; j < (m->t8 ? 2 : 1); j++)
                for (int i = 0; i < (m->t8 ? 2 : 1); i++)
                    g[y + 1 + j][x + 1 + i] = (int8_t)v, m->modes[(y + j) * 4 + x + i] = (uint8_t)v;
        }
        mode_edges(h, m->modes);
    } else if (it > 0) {
        m->kind = K_I16;
        m->mode = (uint8_t)((it - 1) & 3);
        cbp = (it >= 13 ? 15 : 0) | ((it - 1) / 4 % 3) << 4;
        mode_edges(h, NULL);
    } else {
        m->kind = K_INTER;
        mode_edges(h, NULL);
        if (h->type == 1 && !type) {
            bdirect(h, m);
            nb->direct16 = 1;
            t8_may = h->s->infer;
        } else if (type > (h->type == 1 ? 22 : 4)) {
            return HV_BAD;
        } else {
            t8_may = inter(h, m, type);
        }
    }
    if (it >= 0) {
        int v;
        if (h->cabac) {
            int c = (h->al && h->nb[h->mbn - 1].cmode) + (h->at && h->nb[h->mbn - h->mw].cmode);
            v = !B(64 + c) ? 0 : !B(67) ? 1 : !B(67) ? 2 : 3;
        } else {
            v = ue(&h->b);
        }
        if (v > 3)
            return HV_BAD;
        m->cmode = nb->cmode = (uint8_t)v;
    }
    if (it <= 0) {
        if (h->cabac) {
            cbp = cab_cbp(h);
        } else {
            int v = ue(&h->b);
            if (v > 47)
                return HV_BAD;
            cbp = it == 0 ? hv_cbp_intra[v] : hv_cbp_inter[v];
        }
        if (it < 0 && (cbp & 15) && h->pp->t8 && t8_may) {
            int c = (h->al && h->nb[h->mbn - 1].t8) + (h->at && h->nb[h->mbn - h->mw].t8);
            m->t8 = (uint8_t)(h->cabac ? B(399 + c) : (int)get(&h->b, 1));
        }
    }
    nb->cbp = (uint8_t)cbp, nb->t8 = m->t8;
    if (!cbp && it <= 0) {
        no_numbers(h);
        m->qp = (uint8_t)h->qp;
        h->last_dqp = 0;
        return HV_OK;
    }
    int dqp;
    if (h->cabac) {
        int c = h->last_dqp != 0, v = 0;
        while (B(60 + c)) {
            c = 2 + (c >> 1);
            if (++v > 104)
                return HV_BAD;
        }
        dqp = v & 1 ? (v + 1) >> 1 : -(v >> 1);
    } else {
        dqp = se(&h->b);
    }
    h->last_dqp = dqp;
    h->qp = ((h->qp + dqp) % 52 + 52) % 52;
    m->qp = (uint8_t)h->qp;
    (void)s;
    numbers(h, m, cbp);
    return HV_OK;
}

static void place(struct hv *h, int n)
{
    h->mbn = n, h->mx = n % h->mw, h->my = n / h->mw;
    uint16_t me = (uint16_t)h->sn;
    h->al = h->mx && h->sof[n - 1] == me;
    h->at = h->my && h->sof[n - h->mw] == me;
    h->ar = h->my && h->mx < h->mw - 1 && h->sof[n - h->mw + 1] == me;
    h->ac = h->my && h->mx && h->sof[n - h->mw - 1] == me;
}
static void skipped(struct hv *h)
{
    struct mb *m = &h->j->mb[h->mbn];
    struct nb *nb = &h->nb[h->mbn];
    memset(nb, 0, sizeof *nb);
    nb->skip = nb->direct16 = 1;
    m->kind = K_INTER, m->t8 = 0, m->nz = 0, m->at = h->j->nnum, m->qp = (uint8_t)h->qp;
    if (h->type == 1)
        bdirect(h, m);
    else
        pskip(h, m);
    no_numbers(h);
    mode_edges(h, NULL);
    h->last_dqp = 0;
}
static int read_slice_data(struct hv *h, int n)
{
    int all = h->mw * h->mh;
    h->last_dqp = 0;
    if (h->cabac)
        cab_start(&h->c, h->b.d + ((h->b.at + 7) >> 3), h->b.d + (h->b.end >> 3));
    for (;; n++) {
        if (n >= all)
            return h->cabac ? HV_BAD : HV_OK;
        bool skip_it = false;
        if (!h->cabac && h->type != 2) {
            int run = ue(&h->b);
            if (run > all - n)
                return HV_BAD;
            while (run--) {
                place(h, n);
                h->sof[n] = h->cur->slice[n] = h->j->mb[n].slice = (uint16_t)h->sn;
                skipped(h);
                n++;
            }
            int end = h->b.end;
            if (h->b.at >= end)
                return HV_OK;
            if (n >= all)
                return HV_BAD;
        }
        place(h, n);
        h->sof[n] = h->cur->slice[n] = h->j->mb[n].slice = (uint16_t)h->sn;
        if (h->cabac && h->type != 2) {
            int c = (h->al && !h->nb[n - 1].skip) + (h->at && !h->nb[n - h->mw].skip);
            skip_it = B((h->type == 1 ? 24 : 11) + c);
        }
        if (skip_it) {
            skipped(h);
        } else {
            int r = read_mb(h);
            if (r != HV_OK) {
                h->sof[n] = 0xffff;
                return r;
            }
        }
        if (h->cabac) {
            if (cab_end(&h->c))
                return HV_OK;
            if (h->c.p >= h->c.end + 8)
                return HV_BAD;
        } else if (h->b.at >= h->b.end) {
            return HV_OK;
        }
    }
}

/* ======================================================================
 * Which pictures a picture is made from
 * ====================================================================== */
static void drop(struct hv *h, int i)
{
    add(&h->dpb[i].p->users, -1);
    memmove(&h->dpb[i], &h->dpb[i + 1], (size_t)(h->ndpb - i - 1) * sizeof h->dpb[0]);
    h->ndpb--;
}
static void drop_all(struct hv *h) { while (h->ndpb) drop(h, h->ndpb - 1); }
static void window(struct hv *h)                /* room for one more: the oldest goes */
{
    while (h->ndpb >= MAX(h->s->refs, 1)) {
        int old = -1;
        for (int i = 0; i < h->ndpb; i++)
            if (!h->dpb[i].lg && (old < 0 || h->dpb[i].wrap < h->dpb[old].wrap))
                old = i;
        drop(h, old < 0 ? 0 : old);
    }
}
static void wraps(struct hv *h, int fn)
{
    for (int i = 0; i < h->ndpb; i++)
        h->dpb[i].wrap = h->dpb[i].fn > fn ? h->dpb[i].fn - (1 << h->s->log2_fn) : h->dpb[i].fn;
}
static void hold(struct hv *h, struct hv_pic *p, int fn)
{
    add(&p->users, 1);
    h->dpb[h->ndpb++] = (struct ent){ .p = p, .fn = fn, .wrap = fn };
}
static void gaps(struct hv *h)                  /* pictures that were left out on purpose, or lost: the last one stands for them */
{
    int max = 1 << h->s->log2_fn;
    if (h->idr || h->fn == h->prev_fn || h->fn == (h->prev_fn + 1) % max || !h->ndpb)
        return;
    struct hv_pic *last = h->dpb[h->ndpb - 1].p;
    int n = (h->fn - h->prev_fn - 1 + max) % max;
    for (int i = MAX(0, n - h->s->refs); i < n; i++) {
        int fn = (h->prev_fn + 1 + i) % max;
        add(&last->users, 1);
        wraps(h, fn);
        window(h);
        hold(h, last, fn);
        add(&last->users, -1);
        h->prev_fn = fn;
    }
}
static void find_poc(struct hv *h, int lsb, int d_bot, int d0, int d1)
{
    struct sps *s = h->s;
    int max_fn = 1 << s->log2_fn;
    if (h->idr)
        h->prev_msb = h->prev_lsb = 0;
    if (s->poc_type == 0) {
        int max = 1 << s->log2_poc, msb = h->prev_msb;
        if (lsb < h->prev_lsb && h->prev_lsb - lsb >= max / 2)
            msb += max;
        else if (lsb > h->prev_lsb && lsb - h->prev_lsb > max / 2)
            msb -= max;
        h->top_poc = msb + lsb, h->bot_poc = h->top_poc + d_bot;
        if (h->ref_idc)
            h->prev_msb = msb, h->prev_lsb = lsb;
        return;
    }
    int off = h->idr ? 0 : h->prev_five ? 0 : h->prev_fn > h->fn ? h->prev_off + max_fn : h->prev_off;
    if (s->poc_type == 1) {
        int abs = s->ncycle ? off + h->fn : 0, sum = 0, v = 0;
        for (int i = 0; i < s->ncycle; i++)
            sum += s->cycle[i];
        if (abs > 0 && !h->ref_idc)
            abs--;
        if (abs > 0) {
            int cyc = (abs - 1) / s->ncycle, in = (abs - 1) % s->ncycle;
            v = cyc * sum;
            for (int i = 0; i <= in; i++)
                v += s->cycle[i];
        }
        if (!h->ref_idc)
            v += s->off_nonref;
        h->top_poc = v + d0, h->bot_poc = h->top_poc + s->off_top + d1;
    } else {
        h->top_poc = h->bot_poc = h->idr ? 0 : 2 * (off + h->fn) - !h->ref_idc;
    }
    h->prev_off = off;
}
static void swap_sort(struct ent **e, int n, int how)   /* 0 wrap down, 1 lt up, 2 poc down, 3 poc up */
{
    for (int i = 1; i < n; i++)
        for (int k = i; k > 0; k--) {
            int a = how == 0 ? -e[k]->wrap : how == 1 ? e[k]->lt : how == 2 ? -e[k]->p->poc : e[k]->p->poc;
            int b = how == 0 ? -e[k - 1]->wrap : how == 1 ? e[k - 1]->lt : how == 2 ? -e[k - 1]->p->poc : e[k - 1]->p->poc;
            if (a >= b)
                break;
            struct ent *t = e[k];
            e[k] = e[k - 1], e[k - 1] = t;
        }
}
static void first_lists(struct hv *h, struct ent *out[2][34])
{
    struct ent *sh[18], *lg[18];
    int ns = 0, nl = 0, poc = h->cur->poc;
    memset(out, 0, sizeof(struct ent *) * 2 * 34);
    for (int i = 0; i < h->ndpb; i++)
        if (h->dpb[i].lg)
            lg[nl++] = &h->dpb[i];
        else
            sh[ns++] = &h->dpb[i];
    swap_sort(lg, nl, 1);
    if (h->type == 0) {
        swap_sort(sh, ns, 0);
        memcpy(out[0], sh, (size_t)ns * sizeof sh[0]);
        memcpy(out[0] + ns, lg, (size_t)nl * sizeof sh[0]);
        return;
    }
    struct ent *b[18], *a[18];
    int nb = 0, na = 0;
    for (int i = 0; i < ns; i++)
        if (sh[i]->p->poc < poc)
            b[nb++] = sh[i];
        else
            a[na++] = sh[i];
    swap_sort(b, nb, 2);
    swap_sort(a, na, 3);
    int n = ns + nl;
    memcpy(out[0], b, (size_t)nb * sizeof b[0]), memcpy(out[0] + nb, a, (size_t)na * sizeof a[0]), memcpy(out[0] + ns, lg, (size_t)nl * sizeof a[0]);
    memcpy(out[1], a, (size_t)na * sizeof a[0]), memcpy(out[1] + na, b, (size_t)nb * sizeof b[0]), memcpy(out[1] + ns, lg, (size_t)nl * sizeof a[0]);
    if (n > 1 && !memcmp(out[0], out[1], (size_t)n * sizeof a[0])) {
        struct ent *t = out[1][0];
        out[1][0] = out[1][1], out[1][1] = t;
    }
}
static void reorder(struct hv *h, struct bits *b, struct ent **list, int n)
{
    int pred = h->fn, max = 1 << h->s->log2_fn;
    for (int at = 0; at < 66; at++) {
        int op = ue(b);
        if (op >= 3)
            return;
        int v = ue(b);
        struct ent *e = NULL;
        if (op < 2) {
            pred += op ? v + 1 : -(v + 1);
            pred = (pred % max + max) % max;
            int num = pred > h->fn ? pred - max : pred;
            for (int i = 0; i < h->ndpb; i++)
                if (!h->dpb[i].lg && h->dpb[i].wrap == num)
                    e = &h->dpb[i];
        } else {
            for (int i = 0; i < h->ndpb; i++)
                if (h->dpb[i].lg && h->dpb[i].lt == v)
                    e = &h->dpb[i];
        }
        if (!e || at >= n)
            continue;
        for (int i = n; i > at; i--)
            list[i] = list[i - 1];
        list[at] = e;
        int to = at + 1;
        for (int i = at + 1; i <= n; i++)
            if (list[i] != e)
                list[to++] = list[i];
        for (; to <= n; to++)
            list[to] = NULL;
        list[n] = NULL;
    }
}
static void mark(struct hv *h)                  /* after a picture others are made from */
{
    bool lg = false;
    int lt = 0, fn = h->fn;
    h->prev_five = false;
    if (h->idr) {
        drop_all(h);
        lg = h->long_ref;
    } else if (!h->adaptive) {
        wraps(h, fn);
        window(h);
    } else {
        wraps(h, fn);
        for (int k = 0; k < h->nmmco; k++) {
            int op = h->mmco[k][0], a = h->mmco[k][1], v = h->mmco[k][2];
            if (op == 4) {
                for (int i = h->ndpb - 1; i >= 0; i--)
                    if (h->dpb[i].lg && h->dpb[i].lt >= a)
                        drop(h, i);
            } else if (op == 5) {
                drop_all(h);
                h->prev_five = true;
            } else if (op == 6 || op == 3) {
                int to = op == 6 ? a : v;
                struct hv_pic *who = NULL;
                for (int i = 0; op == 3 && i < h->ndpb; i++)
                    if (!h->dpb[i].lg && h->dpb[i].wrap == fn - a - 1)
                        who = h->dpb[i].p;
                for (int i = h->ndpb - 1; i >= 0; i--)
                    if (h->dpb[i].lg && h->dpb[i].lt == to && h->dpb[i].p != who)
                        drop(h, i);
                for (int i = 0; who && i < h->ndpb; i++)
                    if (!h->dpb[i].lg && h->dpb[i].wrap == fn - a - 1)
                        h->dpb[i].lg = true, h->dpb[i].lt = to;
                if (op == 6)
                    lg = true, lt = a;
            } else {
                for (int i = h->ndpb - 1; i >= 0; i--)
                    if (op == 1 ? !h->dpb[i].lg && h->dpb[i].wrap == fn - a - 1 : h->dpb[i].lg && h->dpb[i].lt == a)
                        drop(h, i);
            }
        }
        while (h->ndpb > 16)
            drop(h, 0);
        if (!lg)
            window(h);
    }
    if (h->prev_five) {
        int low = MIN(h->top_poc, h->bot_poc);
        h->cur->poc = 0, h->top_poc -= low;
        h->prev_msb = 0, h->prev_lsb = h->top_poc;
        h->prev_off = 0, fn = 0;
        h->epoch++;
        h->cur->epoch = h->epoch;
    }
    hold(h, h->cur, fn);
    h->dpb[h->ndpb - 1].lg = lg, h->dpb[h->ndpb - 1].lt = lt;
    h->prev_fn = fn;
}

static struct hv_pic *free_pic(struct hv *h)
{
    for (int i = 0; i < h->npic; i++)
        if (!__atomic_load_n(&h->pic[i].users, __ATOMIC_ACQUIRE))
            return &h->pic[i];
    return NULL;
}

static int read_slice(struct hv *h, struct bits *b, int nal, int ref_idc)
{
    int first = ue(b), type = ue(b) % 5, pid = ue(b);
    if (type > 2 || pid > 255 || !h->pps[pid].ok || !h->sps[h->pps[pid].sps].ok)
        return type > 2 && type < 5 ? HV_NOT : HV_BAD;
    if (!h->cur || h->pp != &h->pps[pid])
        h->dq_ok = h->dq_ok && h->pp == &h->pps[pid];
    h->pp = &h->pps[pid];
    struct sps *s = h->s = &h->sps[h->pp->sps];
    struct pps *pp = h->pp;
    int fn = (int)get(b, s->log2_fn), lsb = 0, d_bot = 0, d0 = 0, d1 = 0;
    bool idr = nal == 5;
    if (idr)
        ue(b);
    if (s->poc_type == 0) {
        lsb = (int)get(b, s->log2_poc);
        if (pp->pocs)
            d_bot = se(b);
    } else if (s->poc_type == 1 && !s->delta0) {
        d0 = se(b);
        if (pp->pocs)
            d1 = se(b);
    }
    if (pp->redundant && ue(b))
        return HV_OK;
    if (!h->cur) {                              /* a new picture */
        if (!idr && !h->started && type != 2)
            return HV_BAD;                      /* (from the middle of nowhere) */
        if (!make_room(h))
            return HV_NOT;
        struct hv_pic *p = free_pic(h);
        struct job *j = &h->job[h->tail % HV_JOBS];
        if (!p || __atomic_load_n(&j->state, __ATOMIC_ACQUIRE))
            return HV_FULL;
        h->fn = fn, h->idr = idr, h->ref_idc = ref_idc;
        h->started = true;
        gaps(h);
        find_poc(h, lsb, d_bot, d0, d1);
        if (idr)
            h->epoch++;
        p->users = 1;                           /* being read and made */
        add(&p->users, 1);                      /* and to be shown */
        p->ready = p->shown = p->left_out = false;
        p->ref = ref_idc != 0;
        p->serial = ++h->serial;
        p->poc = MIN(h->top_poc, h->bot_poc), p->epoch = h->epoch;
        h->cur = p;
        h->j = j;
        j->state = 1, j->pic = p, j->nnum = 0, j->nsl = 0, j->nkeep = 0, j->done = 0, j->decided = false;
        memset(h->sof, 0xff, (size_t)(h->mw * h->mh) * 2);
        for (int i = 0; i < h->ndpb; i++)
            add(&h->dpb[i].p->users, 1), j->keep[j->nkeep++] = h->dpb[i].p;
    }
    if (h->j->nsl >= MAXSL)
        return HV_BAD;
    h->type = type;
    h->sn = h->j->nsl;
    struct slice *sl = &h->j->sl[h->sn];
    memset(sl, 0, sizeof *sl);
    sl->type = type;
    if (type == 1)
        h->spatial = get(b, 1);
    h->nact[0] = type == 2 ? 0 : pp->refs[0], h->nact[1] = type == 1 ? pp->refs[1] : 0;
    if (type != 2 && get(b, 1)) {
        h->nact[0] = ue(b) + 1;
        if (type == 1)
            h->nact[1] = ue(b) + 1;
    }
    if (h->nact[0] > 32 || h->nact[1] > 32)
        return HV_BAD;
    if (type != 2) {
        struct ent *e[2][34];
        wraps(h, h->fn);
        first_lists(h, e);
        for (int l = 0; l <= type; l++) {
            e[l][h->nact[l]] = NULL;
            if (get(b, 1))
                reorder(h, b, e[l], h->nact[l]);
            sl->n[l] = h->nact[l];
            struct hv_pic *any = NULL;
            for (int i = 0; i < 33 && !any; i++)
                any = e[l][i] ? e[l][i]->p : NULL;
            if (!any && h->ndpb)
                any = h->dpb[h->ndpb - 1].p;
            for (int i = 0; i < h->nact[l]; i++)
                sl->list[l][i] = e[l][i] ? e[l][i]->p : any;
        }
    }
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < 32; i++)
            h->cur->list[h->sn][l][i] = sl->list[l][i] ? sl->list[l][i]->serial : 0;
    if ((pp->wp && type == 0) || (pp->wbi == 1 && type == 1)) {
        sl->weigh = 1;
        sl->ld[0] = ue(b) & 7;
        sl->ld[1] = ue(b) & 7;
        for (int l = 0; l <= type; l++)
            for (int i = 0; i < h->nact[l]; i++) {
                for (int c = 0; c < 3; c++)
                    sl->w[l][i][c] = (int16_t)(1 << sl->ld[c > 0]), sl->o[l][i][c] = 0;
                if (get(b, 1))
                    sl->w[l][i][0] = (int16_t)se(b), sl->o[l][i][0] = (int16_t)se(b);
                if (get(b, 1))
                    for (int c = 1; c < 3; c++)
                        sl->w[l][i][c] = (int16_t)se(b), sl->o[l][i][c] = (int16_t)se(b);
            }
    } else if (pp->wbi == 2 && type == 1) {
        sl->weigh = 2;
        for (int i = 0; i < h->nact[0]; i++)
            for (int k = 0; k < h->nact[1]; k++) {
                struct hv_pic *p0 = sl->list[0][i], *p1 = sl->list[1][k];
                int w = 32;
                if (p0 && p1 && p0->poc != p1->poc && !is_long(h, p0) && !is_long(h, p1)) {
                    w = scale_of(h->cur->poc, p0->poc, p1->poc) >> 2;
                    if (w < -64 || w > 128)
                        w = 32;
                }
                sl->near[i][k] = (int8_t)(w - 32);      /* (-96 to 96) */
            }
    }
    h->nmmco = 0, h->adaptive = false, h->long_ref = false;
    if (ref_idc) {
        if (idr) {
            skip(b, 1);
            h->long_ref = get(b, 1);
        } else if (get(b, 1)) {
            h->adaptive = true;
            for (;;) {
                int op = ue(b), a = 0, v = 0;
                if (!op || op > 6 || h->nmmco >= 35)
                    break;
                if (op != 5)
                    a = ue(b);
                if (op == 3)
                    v = ue(b);
                h->mmco[h->nmmco][0] = op, h->mmco[h->nmmco][1] = a, h->mmco[h->nmmco++][2] = v;
            }
        }
    }
    h->cabac = pp->cabac;
    int idc = 0;
    if (h->cabac && type != 2 && (idc = ue(b)) > 2)
        return HV_BAD;
    h->qp = clip3(0, 51, pp->qp + se(b));
    if (pp->deblock) {
        sl->dbk = ue(b);
        if (sl->dbk != 1)
            sl->alpha = se(b) * 2, sl->beta = se(b) * 2;
    }
    sl->cqp[0] = pp->cqp[0], sl->cqp[1] = pp->cqp[1];
    h->constrained = pp->constrained;
    if (type != 2 && !sl->list[0][0])
        return HV_BAD;                          /* nothing to make it from */
    make_dq(h);
    if (h->cabac) {
        const int8_t (*t)[2] = hv_ctx[type == 2 ? 0 : idc + 1];
        for (int i = 0; i < 460; i++) {
            int v = clip3(1, 126, ((t[i][0] * h->qp) >> 4) + t[i][1]);
            h->ctx[i] = (uint8_t)(v <= 63 ? (63 - v) * 2 : (v - 64) * 2 + 1);
        }
    }
    h->j->nsl++;
    h->b = *b;
    if (!h->cabac) {                            /* up to the last 1, which only ends it */
        int end = b->end;
        while (end > b->at && !(b->d[(end - 1) >> 3] >> (7 - ((end - 1) & 7)) & 1))
            end--;
        h->b.end = MAX(end - 1, b->at);
    }
    if (first >= h->mw * h->mh)
        return HV_BAD;
    return read_slice_data(h, first);
}

/* What was never read (damage) is as in the picture before. */
static void mend(struct hv *h)
{
    int n = h->mw * h->mh, bad = 0;
    for (int i = 0; i < n; i++)
        bad += h->sof[i] == 0xffff;
    if (!bad)
        return;
    struct job *j = h->j;
    int sn = j->nsl < MAXSL ? j->nsl++ : MAXSL - 1;
    struct slice *s = &j->sl[sn];
    memset(s, 0, sizeof *s);
    s->dbk = 1;
    s->n[0] = 1;
    s->list[0][0] = h->ndpb ? h->dpb[h->ndpb - 1].p : NULL;
    memset(h->cur->list[sn], 0, sizeof h->cur->list[sn]);
    for (int i = 0; i < n; i++)
        if (h->sof[i] == 0xffff) {
            struct mb *m = &j->mb[i];
            memset(m, 0, sizeof *m);
            m->slice = h->cur->slice[i] = (uint16_t)sn;
            m->at = 0;
            memset(&h->cur->mv[0][i * 16], 0, 64), memset(&h->cur->mv[1][i * 16], 0, 64);
            memset(&h->cur->ri[0][i * 4], 0, 4), memset(&h->cur->ri[1][i * 4], -1, 4);
        }
}

int hv_feed(struct hv *h, const uint8_t *d, int len, int64_t pts)
{
    int result = HV_OK;
    if (h->npic && (__atomic_load_n(&h->job[h->tail % HV_JOBS].state, __ATOMIC_ACQUIRE) || !free_pic(h)))
        return HV_FULL;                         /* (before any work is done in vain) */
    if (h->raw_cap < len + 64) {
        int cap = MAX(len + 64, h->raw_cap * 2);
        cap = MAX(cap, 1 << 20);
        uint8_t *p = h->grab((size_t)cap);
        if (!p) {
            h->why = "There isn't enough memory to show this film.";
            return HV_NOT;
        }
        h->raw = p, h->raw_cap = cap;           /* (the smaller one stays where it is until the film is put away) */
    }
    h->cur = NULL;
    for (int at = 0; at + h->nal_len < len;) {
        uint32_t n = 0;
        for (int i = 0; i < h->nal_len; i++)
            n = n << 8 | d[at++];
        if (!n || n > (uint32_t)(len - at))
            break;
        const uint8_t *s = d + at;
        at += (int)n;
        int nal = s[0] & 31, out = 0, r = HV_OK;
        if (nal != 1 && nal != 5 && nal != 7 && nal != 8)
            continue;
        if (nal == 2 || nal == 3 || nal == 4)
            continue;
        for (uint32_t i = 1, z = 0; i < n; i++) {       /* without the 3s that keep 0 0 1 from turning up */
            if (z >= 2 && s[i] == 3) {
                z = 0;
                continue;
            }
            h->raw[out++] = s[i];
            z = s[i] ? 0 : z + 1;
        }
        memset(h->raw + out, 0, 16);
        struct bits b = { h->raw, 0, out * 8 };
        if (nal == 7)
            r = h->cur ? HV_OK : read_sps(h, &b);
        else if (nal == 8)
            r = h->cur ? HV_OK : read_pps(h, &b);
        else
            r = read_slice(h, &b, nal, s[0] >> 5 & 3);
        if (!h->cur && (r == HV_FULL || r == HV_NOT))
            return r;
        if (r != HV_OK)
            result = HV_BAD;
    }
    if (!h->cur)
        return HV_BAD;
    mend(h);
    h->cur->pts = pts;
    if (h->ref_idc)
        mark(h);
    else
        h->prev_fn = h->fn, h->prev_five = false;
    __atomic_store_n(&h->j->state, 2, __ATOMIC_RELEASE);
    add(&h->tail, 1);
    return result;
}

/* ======================================================================
 * Making the picture: from its neighbours
 * ====================================================================== */
enum { YS = 32 };                               /* a row of the workbench */
INL uint8_t av2(int a, int b) { return (uint8_t)((a + b + 1) >> 1); }
INL uint8_t av3(int a, int b, int c) { return (uint8_t)((a + 2 * b + c + 2) >> 2); }

/* N by N from e: e[0] is the corner, e[1...] above (2N), e[-1...] to the left. */
static void slant(uint8_t *d, const uint8_t *e, int n, int mode)
{
#define D(x, y) d[(y) * YS + (x)]
#define T(i) e[1 + (i)]
#define L(i) e[-1 - (i)]
    switch (mode) {
    case 0:
        for (int y = 0; y < n; y++)
            memcpy(&D(0, y), e + 1, (size_t)n);
        break;
    case 1:
        for (int y = 0; y < n; y++)
            memset(&D(0, y), L(y), (size_t)n);
        break;
    case 3:                                     /* down and to the left */
        for (int k = 0; k < 2 * n - 1; k++) {
            uint8_t v = k == 2 * n - 2 ? av3(T(2 * n - 2), T(2 * n - 1), T(2 * n - 1)) : av3(T(k), T(k + 1), T(k + 2));
            for (int y = MAX(0, k - n + 1); y <= MIN(k, n - 1); y++)
                D(k - y, y) = v;
        }
        break;
    case 4:                                     /* down and to the right */
        for (int k = -(n - 1); k < n; k++) {
            uint8_t v = av3(e[k - 1], e[k], e[k + 1]);
            for (int y = 0; y < n; y++)
                if (k + y >= 0 && k + y < n)
                    D(k + y, y) = v;
        }
        break;
    case 5:                                     /* mostly down, a little to the right */
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int z = 2 * x - y, i = x - (y >> 1);
                D(x, y) = z >= 0 && !(z & 1) ? av2(e[i], e[i + 1]) : z >= 0 ? av3(e[i - 1], e[i], e[i + 1]) : z == -1 ? av3(L(0), e[0], T(0)) :
                          av3(e[-(y - 2 * x)], e[-(y - 2 * x) + 1], e[-(y - 2 * x) + 2]);
            }
        break;
    case 6:                                     /* mostly to the right, a little down */
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int z = 2 * y - x, i = y - (x >> 1);
                D(x, y) = z >= 0 && !(z & 1) ? av2(e[-i], e[-i - 1]) : z >= 0 ? av3(e[-i + 1], e[-i], e[-i - 1]) : z == -1 ? av3(L(0), e[0], T(0)) :
                          av3(e[x - 2 * y], e[x - 2 * y - 1], e[x - 2 * y - 2]);
            }
        break;
    case 7:                                     /* down, a little to the left */
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int i = x + (y >> 1);
                D(x, y) = y & 1 ? av3(T(i), T(i + 1), T(i + 2)) : av2(T(i), T(i + 1));
            }
        break;
    case 8:                                     /* to the right, a little up */
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int z = x + 2 * y, i = y + (x >> 1), end = 2 * n - 3;
                D(x, y) = z > end ? L(n - 1) : z == end ? av3(L(n - 2), L(n - 1), L(n - 1)) : z & 1 ? av3(L(i), L(i + 1), L(i + 2)) : av2(L(i), L(i + 1));
            }
        break;
    }
}
static void flat(uint8_t *d, const uint8_t *e, int n, int have)
{
    int s = 0;
    if (have & A_TOP)
        for (int i = 0; i < n; i++)
            s += T(i);
    if (have & A_LEFT)
        for (int i = 0; i < n; i++)
            s += L(i);
    bool both = (have & A_TOP) && (have & A_LEFT);
    int v = both ? (s + n) / (2 * n) : have & (A_TOP | A_LEFT) ? (s + n / 2) / n : 128;
    for (int y = 0; y < n; y++)
        memset(&D(0, y), v, (size_t)n);
}
static void edge_of(uint8_t *e, const uint8_t *d, int n, int have)     /* from the workbench, around the block at d */
{
    for (int i = 0; i < n; i++)
        e[-1 - i] = have & A_LEFT ? d[i * YS - 1] : 128;
    e[0] = have & A_CORNER ? d[-YS - 1] : 128;
    if (have & A_TOP) {
        memcpy(e + 1, d - YS, (size_t)n);
        if (have & A_RIGHT)
            memcpy(e + 1 + n, d - YS + n, (size_t)n);
        else
            memset(e + 1 + n, d[-YS + n - 1], (size_t)n);
    } else {
        memset(e + 1, 128, (size_t)n * 2);
    }
}
static void soften(uint8_t *e, int have)        /* an 8 by 8's border */
{
    uint8_t o[25], *s = o + 8;
    memcpy(o, e - 8, 25);
    if (have & A_TOP) {
        e[1] = have & A_CORNER ? av3(s[0], s[1], s[2]) : (uint8_t)((3 * s[1] + s[2] + 2) >> 2);
        for (int i = 2; i < 16; i++)
            e[i] = av3(s[i - 1], s[i], s[i + 1]);
        e[16] = (uint8_t)((s[15] + 3 * s[16] + 2) >> 2);
    }
    if (have & A_CORNER)
        e[0] = (have & A_TOP) && (have & A_LEFT) ? av3(s[-1], s[0], s[1]) : have & A_TOP ? (uint8_t)((3 * s[0] + s[1] + 2) >> 2) :
               have & A_LEFT ? (uint8_t)((3 * s[0] + s[-1] + 2) >> 2) : s[0];
    if (have & A_LEFT) {
        e[-1] = have & A_CORNER ? av3(s[0], s[-1], s[-2]) : (uint8_t)((3 * s[-1] + s[-2] + 2) >> 2);
        for (int i = 2; i < 8; i++)
            e[-i] = av3(s[-i + 1], s[-i], s[-i - 1]);
        e[-8] = (uint8_t)((s[-7] + 3 * s[-8] + 2) >> 2);
    }
}
static void slope(uint8_t *d, int n)            /* a plane, 16 or 8 */
{
    int h = 0, v = 0, c = n / 2;
    for (int i = 1; i <= c; i++) {
        h += i * (d[-YS + c - 1 + i] - d[-YS + c - 1 - i]);
        v += i * (d[(c - 1 + i) * YS - 1] - d[(c - 1 - i) * YS - 1]);
    }
    int b = n == 16 ? (5 * h + 32) >> 6 : (34 * h + 32) >> 6, g = n == 16 ? (5 * v + 32) >> 6 : (34 * v + 32) >> 6;
    int a = 16 * (d[(n - 1) * YS - 1] + d[-YS + n - 1]);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            D(x, y) = px((a + b * (x - c + 1) + g * (y - c + 1) + 16) >> 5);
}

/* ---- the numbers, back into differences ---- */
static void idct4(uint8_t *d, int st, const int16_t *c)
{
    int t[16];
    if (!(c[1] | c[2] | c[3] | c[4] | c[5] | c[6] | c[7] | c[8] | c[9] | c[10] | c[11] | c[12] | c[13] | c[14] | c[15])) {
        int v = (c[0] + 32) >> 6;
        for (int y = 0; y < 4; y++, d += st)
            for (int x = 0; x < 4; x++)
                d[x] = px(d[x] + v);
        return;
    }
    for (int i = 0; i < 4; i++) {
        const int16_t *s = c + i * 4;
        int a = s[0] + s[2], b = s[0] - s[2], e = (s[1] >> 1) - s[3], f = s[1] + (s[3] >> 1);
        t[i * 4] = a + f, t[i * 4 + 1] = b + e, t[i * 4 + 2] = b - e, t[i * 4 + 3] = a - f;
    }
    for (int i = 0; i < 4; i++) {
        int a = t[i] + t[8 + i], b = t[i] - t[8 + i], e = (t[4 + i] >> 1) - t[12 + i], f = t[4 + i] + (t[12 + i] >> 1);
        d[i] = px(d[i] + ((a + f + 32) >> 6));
        d[st + i] = px(d[st + i] + ((b + e + 32) >> 6));
        d[2 * st + i] = px(d[2 * st + i] + ((b - e + 32) >> 6));
        d[3 * st + i] = px(d[3 * st + i] + ((a - f + 32) >> 6));
    }
}
#define EIGHT(I, O) do { \
        int a0 = I(0) + I(4), a2 = I(0) - I(4), a4 = (I(2) >> 1) - I(6), a6 = I(2) + (I(6) >> 1); \
        int b0 = a0 + a6, b2 = a2 + a4, b4 = a2 - a4, b6 = a0 - a6; \
        int a1 = I(5) - I(3) - I(7) - (I(7) >> 1), a3 = I(1) + I(7) - I(3) - (I(3) >> 1); \
        int a5 = I(7) - I(1) + I(5) + (I(5) >> 1), a7 = I(3) + I(5) + I(1) + (I(1) >> 1); \
        int b1 = a1 + (a7 >> 2), b7 = a7 - (a1 >> 2), b3 = a3 + (a5 >> 2), b5 = (a3 >> 2) - a5; \
        O(0, b0 + b7); O(1, b2 + b5); O(2, b4 + b3); O(3, b6 + b1); O(4, b6 - b1); O(5, b4 - b3); O(6, b2 - b5); O(7, b0 - b7); } while (0)
static void idct8(uint8_t *d, int st, const int16_t *c)
{
    int t[64];
    for (int i = 0; i < 8; i++) {
#define I1(k) c[i * 8 + (k)]
#define O1(k, v) t[i * 8 + (k)] = (v)
        EIGHT(I1, O1);
    }
    for (int i = 0; i < 8; i++) {
#define I2(k) t[(k) * 8 + i]
#define O2(k, v) d[(k) * st + i] = px(d[(k) * st + i] + (((v) + 32) >> 6))
        EIGHT(I2, O2);
    }
}

/* ======================================================================
 * Making the picture: from other pictures
 * ====================================================================== */
#define SIX(a, b, c, d, e, f) ((a) - 5 * (b) + 20 * (c) + 20 * (d) - 5 * (e) + (f))
#define TAPS(W) \
static void h6_##W(uint8_t *restrict d, int ds, const uint8_t *restrict s, int ss, int h) \
{ for (int y = 0; y < h; y++, d += ds, s += ss) for (int x = 0; x < W; x++) { \
    int16_t v = (int16_t)(SIX(s[x - 2], s[x - 1], s[x], s[x + 1], s[x + 2], s[x + 3]) + 16); v = (int16_t)(v >> 5); d[x] = px(v); } } \
static void v6_##W(uint8_t *restrict d, int ds, const uint8_t *restrict s, int ss, int h) \
{ for (int y = 0; y < h; y++, d += ds, s += ss) for (int x = 0; x < W; x++) { \
    int16_t v = (int16_t)(SIX(s[x - 2 * ss], s[x - ss], s[x], s[x + ss], s[x + 2 * ss], s[x + 3 * ss]) + 16); v = (int16_t)(v >> 5); d[x] = px(v); } } \
static void c6_##W(uint8_t *restrict d, int ds, const uint8_t *restrict s, int ss, int h) \
{ int16_t t[21][W + 8]; s -= 2 * ss; \
  for (int y = 0; y < h + 5; y++, s += ss) for (int x = 0; x < W; x++) \
    t[y][x] = (int16_t)SIX(s[x - 2], s[x - 1], s[x], s[x + 1], s[x + 2], s[x + 3]); \
  for (int y = 0; y < h; y++, d += ds) for (int x = 0; x < W; x++) { \
    int v = (SIX(t[y][x], t[y + 1][x], t[y + 2][x], t[y + 3][x], t[y + 4][x], t[y + 5][x]) + 512) >> 10; d[x] = px(v); } } \
static void av_##W(uint8_t *restrict d, int ds, const uint8_t *restrict s, int ss, int h) \
{ for (int y = 0; y < h; y++, d += ds, s += ss) for (int x = 0; x < W; x++) d[x] = (uint8_t)((d[x] + s[x] + 1) >> 1); } \
static void cp_##W(uint8_t *restrict d, int ds, const uint8_t *restrict s, int ss, int h) \
{ for (int y = 0; y < h; y++, d += ds, s += ss) memcpy(d, s, W); } \
static void bl_##W(uint8_t *restrict d, int ds, const uint8_t *restrict s, int ss, int h, int fx, int fy) \
{ uint16_t a = (uint16_t)((8 - fx) * (8 - fy)), b = (uint16_t)(fx * (8 - fy)), c = (uint16_t)((8 - fx) * fy), e = (uint16_t)(fx * fy); \
  for (int y = 0; y < h; y++, d += ds, s += ss) for (int x = 0; x < W; x++) \
    d[x] = (uint8_t)((uint16_t)(a * s[x] + b * s[x + 1] + c * s[x + ss] + e * s[x + ss + 1] + 32) >> 6); } \
static void luma_##W(uint8_t *d, int ds, const uint8_t *s, int ss, int h, int fx, int fy) \
{ \
    uint8_t t[16 * 16]; \
    if (!fx && !fy) { cp_##W(d, ds, s, ss, h); return; } \
    if (!fy) { h6_##W(d, ds, s, ss, h); if (fx != 2) av_##W(d, ds, s + (fx == 3), ss, h); return; } \
    if (!fx) { v6_##W(d, ds, s, ss, h); if (fy != 2) av_##W(d, ds, s + (fy == 3 ? ss : 0), ss, h); return; } \
    if (fx == 2 && fy == 2) { c6_##W(d, ds, s, ss, h); return; } \
    if (fx == 2) { c6_##W(d, ds, s, ss, h); h6_##W(t, 16, s + (fy == 3 ? ss : 0), ss, h); av_##W(d, ds, t, 16, h); return; } \
    if (fy == 2) { c6_##W(d, ds, s, ss, h); v6_##W(t, 16, s + (fx == 3), ss, h); av_##W(d, ds, t, 16, h); return; } \
    h6_##W(d, ds, s + (fy == 3 ? ss : 0), ss, h); v6_##W(t, 16, s + (fx == 3), ss, h); av_##W(d, ds, t, 16, h); \
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
TAPS(16)
TAPS(8)
TAPS(4)
TAPS(2)
#pragma GCC diagnostic pop

/* If a block reaches over the picture's edge, a copy of it with the edge drawn out. */
static const uint8_t *within(const uint8_t *s, int st, int pw, int ph, int x, int y, int w, int h, int before, int after, uint8_t *tmp, int *ss)
{
    if (x >= before && y >= before && x + w + after <= pw && y + h + after <= ph) {
        *ss = st;
        return s + y * st + x;
    }
    int tw = w + before + after, th = h + before + after;
    for (int j = 0; j < th; j++) {
        const uint8_t *r = s + clip3(0, ph - 1, y - before + j) * st;
        for (int i = 0; i < tw; i++)
            tmp[j * 32 + i] = r[clip3(0, pw - 1, x - before + i)];
    }
    *ss = 32;
    return tmp + before * 32 + before;
}
struct made { uint8_t *d[3]; int st[2]; };
static void fetch(struct hv *h, const struct hv_pic *r, int x, int y, int w, int hh, int32_t mv, const struct made *to)
{
    uint8_t tmp[32 * 32];
    int pw = h->stride, ph = h->mh * 16, ss, mx = mvx(mv), my = mvy(mv);
    int ix = x + (mx >> 2), iy = y + (my >> 2), fx = mx & 3, fy = my & 3, round = fx || fy;
    const uint8_t *s = within(r->y, h->stride, pw, ph, ix, iy, w, hh, round ? 2 : 0, round ? 3 : 0, tmp, &ss);
    (w == 16 ? luma_16 : w == 8 ? luma_8 : luma_4)(to->d[0], to->st[0], s, ss, hh, fx, fy);
    ix = x / 2 + (mx >> 3), iy = y / 2 + (my >> 3), fx = mx & 7, fy = my & 7;
    for (int c = 0; c < 2; c++) {
        s = within(c ? r->v : r->u, h->stride / 2, pw / 2, ph / 2, ix, iy, w / 2, hh / 2, 0, 1, tmp, &ss);
        if (!fx && !fy)
            (w == 16 ? cp_8 : w == 8 ? cp_4 : cp_2)(to->d[c + 1], to->st[1], s, ss, hh / 2);
        else
            (w == 16 ? bl_8 : w == 8 ? bl_4 : bl_2)(to->d[c + 1], to->st[1], s, ss, hh / 2, fx, fy);
    }
}
static void weigh1(uint8_t *d, int st, int w, int h, int ld, int a, int o)
{
    int half = ld ? 1 << (ld - 1) : 0;
    for (int y = 0; y < h; y++, d += st)
        for (int x = 0; x < w; x++)
            d[x] = px(((d[x] * a + half) >> ld) + o);
}
static void weigh2(uint8_t *restrict d, int st, const uint8_t *restrict s, int ss, int w, int h, int ld, int a, int b, int o)
{
    for (int y = 0; y < h; y++, d += st, s += ss)
        for (int x = 0; x < w; x++)
            d[x] = px(((d[x] * a + s[x] * b + (1 << ld)) >> (ld + 1)) + o);
}
static void part(struct hv *h, struct job *j, const struct slice *s, int n, int bx, int by, int w, int hh, int x0, int y0)     /* bx, by: in blocks of 4 */
{
    const struct hv_pic *p = j->pic;
    int b8 = (by >> 1) * 2 + (bx >> 1), k = by * 4 + bx, r0 = p->ri[0][n * 4 + b8], r1 = p->ri[1][n * 4 + b8], x = x0 + bx * 4, y = y0 + by * 4;
    int st = h->stride;
    struct made to = { { p->y + y * st + x, p->u + y / 2 * (st / 2) + x / 2, p->v + y / 2 * (st / 2) + x / 2 }, { st, st / 2 } };
    uint8_t other[16 * 16 + 2 * 64];
    struct made two = { { other, other + 256, other + 320 }, { 16, 8 } };
    const struct hv_pic *a = r0 >= 0 ? s->list[0][r0 & 31] : NULL, *b = r1 >= 0 ? s->list[1][r1 & 31] : NULL;
    if (!a && !b) {
        for (int i = 0; i < hh; i++)
            memset(to.d[0] + i * st, 128, (size_t)w);
        for (int i = 0; i < hh / 2; i++)
            memset(to.d[1] + i * (st / 2), 128, (size_t)w / 2), memset(to.d[2] + i * (st / 2), 128, (size_t)w / 2);
        return;
    }
    if (a)
        fetch(h, a, x, y, w, hh, p->mv[0][n * 16 + k], &to);
    if (b)
        fetch(h, b, x, y, w, hh, p->mv[1][n * 16 + k], a ? &two : &to);
    if (a && b) {
        int near = s->weigh == 2 ? s->near[r0 & 31][r1 & 31] : 0;
        for (int c = 0; c < 3; c++) {
            int cw = c ? w / 2 : w, ch = c ? hh / 2 : hh, ds = to.st[c > 0], ss = two.st[c > 0];
            if (s->weigh == 1)
                weigh2(to.d[c], ds, two.d[c], ss, cw, ch, s->ld[c > 0], s->w[0][r0 & 31][c], s->w[1][r1 & 31][c], (s->o[0][r0 & 31][c] + s->o[1][r1 & 31][c] + 1) >> 1);
            else if (near)
                weigh2(to.d[c], ds, two.d[c], ss, cw, ch, 5, 32 - near, 32 + near, 0);
            else
                (cw == 16 ? av_16 : cw == 8 ? av_8 : cw == 4 ? av_4 : av_2)(to.d[c], ds, two.d[c], ss, ch);
        }
    } else if (s->weigh == 1) {
        int l = a ? 0 : 1, r = a ? r0 & 31 : r1 & 31;
        for (int c = 0; c < 3; c++)
            if (s->w[l][r][c] != 1 << s->ld[c > 0] || s->o[l][r][c])
                weigh1(to.d[c], to.st[c > 0], c ? w / 2 : w, c ? hh / 2 : hh, s->ld[c > 0], s->w[l][r][c], s->o[l][r][c]);
    }
}

/* ======================================================================
 * The edges between blocks, smoothed
 * ====================================================================== */
static const uint8_t alphas[52] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 5, 6, 7, 8, 9, 10, 12, 13, 15, 17, 20, 22, 25, 28, 32, 36, 40, 45, 50, 56, 63, 71,
                                    80, 90, 101, 113, 127, 144, 162, 182, 203, 226, 255, 255 };
static const uint8_t betas[52] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12,
                                   13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18 };
static const uint8_t tc0s[52][3] = { { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 },
    { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 2 }, { 1, 1, 2 },
    { 1, 1, 2 }, { 1, 1, 2 }, { 1, 2, 3 }, { 1, 2, 3 }, { 2, 2, 3 }, { 2, 2, 4 }, { 2, 3, 4 }, { 2, 3, 4 }, { 3, 3, 5 }, { 3, 4, 6 }, { 3, 4, 6 }, { 4, 5, 7 },
    { 4, 5, 8 }, { 4, 6, 9 }, { 5, 7, 10 }, { 6, 8, 11 }, { 6, 8, 13 }, { 7, 10, 14 }, { 8, 11, 16 }, { 9, 12, 18 }, { 10, 13, 20 }, { 11, 15, 23 }, { 13, 17, 25 } };

/* across: how far apart the pixels over the edge are; along: those beside it */
static void smooth_y(uint8_t *d, int across, int along, const uint8_t bs[4], int ia, int ib)
{
    int alpha = alphas[ia], beta = betas[ib];
    if (!alpha || !beta)
        return;
    for (int k = 0; k < 4; k++) {
        int s = bs[k];
        if (!s) {
            d += 4 * along;
            continue;
        }
        int tc0 = s < 4 ? tc0s[ia][s - 1] : 0;
        for (int i = 0; i < 4; i++, d += along) {
            int p0 = d[-across], q0 = d[0], p1 = d[-2 * across], q1 = d[across];
            if (ABS(p0 - q0) >= alpha || ABS(p1 - p0) >= beta || ABS(q1 - q0) >= beta)
                continue;
            int p2 = d[-3 * across], q2 = d[2 * across];
            bool ap = ABS(p2 - p0) < beta, aq = ABS(q2 - q0) < beta;
            if (s < 4) {
                int tc = tc0 + ap + aq, v = clip3(-tc, tc, ((q0 - p0) * 4 + p1 - q1 + 4) >> 3);
                d[-across] = px(p0 + v), d[0] = px(q0 - v);
                if (ap)
                    d[-2 * across] = (uint8_t)(p1 + clip3(-tc0, tc0, (p2 + ((p0 + q0 + 1) >> 1) - 2 * p1) >> 1));
                if (aq)
                    d[across] = (uint8_t)(q1 + clip3(-tc0, tc0, (q2 + ((p0 + q0 + 1) >> 1) - 2 * q1) >> 1));
            } else {
                bool close = ABS(p0 - q0) < (alpha >> 2) + 2;
                if (ap && close) {
                    int p3 = d[-4 * across];
                    d[-across] = (uint8_t)((p2 + 2 * p1 + 2 * p0 + 2 * q0 + q1 + 4) >> 3);
                    d[-2 * across] = (uint8_t)((p2 + p1 + p0 + q0 + 2) >> 2);
                    d[-3 * across] = (uint8_t)((2 * p3 + 3 * p2 + p1 + p0 + q0 + 4) >> 3);
                } else {
                    d[-across] = (uint8_t)((2 * p1 + p0 + q1 + 2) >> 2);
                }
                if (aq && close) {
                    int q3 = d[3 * across];
                    d[0] = (uint8_t)((p1 + 2 * p0 + 2 * q0 + 2 * q1 + q2 + 4) >> 3);
                    d[across] = (uint8_t)((p0 + q0 + q1 + q2 + 2) >> 2);
                    d[2 * across] = (uint8_t)((2 * q3 + 3 * q2 + q1 + q0 + p0 + 4) >> 3);
                } else {
                    d[0] = (uint8_t)((2 * q1 + q0 + p1 + 2) >> 2);
                }
            }
        }
    }
}
static void smooth_c(uint8_t *d, int across, int along, const uint8_t bs[4], int ia, int ib)
{
    int alpha = alphas[ia], beta = betas[ib];
    if (!alpha || !beta)
        return;
    for (int k = 0; k < 4; k++) {
        int s = bs[k];
        if (!s) {
            d += 2 * along;
            continue;
        }
        int tc = s < 4 ? tc0s[ia][s - 1] + 1 : 0;
        for (int i = 0; i < 2; i++, d += along) {
            int p0 = d[-across], q0 = d[0], p1 = d[-2 * across], q1 = d[across];
            if (ABS(p0 - q0) >= alpha || ABS(p1 - p0) >= beta || ABS(q1 - q0) >= beta)
                continue;
            if (s < 4) {
                int v = clip3(-tc, tc, ((q0 - p0) * 4 + p1 - q1 + 4) >> 3);
                d[-across] = px(p0 + v), d[0] = px(q0 - v);
            } else {
                d[-across] = (uint8_t)((2 * p1 + p0 + q1 + 2) >> 2), d[0] = (uint8_t)((2 * q1 + q0 + p1 + 2) >> 2);
            }
        }
    }
}
INL bool apart(int32_t a, int32_t b) { return ABS(mvx(a) - mvx(b)) >= 4 || ABS(mvy(a) - mvy(b)) >= 4; }
static int moved(const struct job *j, int na, int ka, int nb, int kb)  /* do these two blocks move differently? */
{
    const struct hv_pic *p = j->pic;
    int ba = (ka >> 3) * 2 + (ka >> 1 & 1), bb = (kb >> 3) * 2 + (kb >> 1 & 1);
    const struct slice *sa = &j->sl[j->mb[na].slice], *sb = &j->sl[j->mb[nb].slice];
    int a0 = p->ri[0][na * 4 + ba], a1 = p->ri[1][na * 4 + ba], b0 = p->ri[0][nb * 4 + bb], b1 = p->ri[1][nb * 4 + bb];
    const struct hv_pic *pa0 = a0 >= 0 ? sa->list[0][a0] : NULL, *pa1 = a1 >= 0 ? sa->list[1][a1] : NULL;
    const struct hv_pic *pb0 = b0 >= 0 ? sb->list[0][b0] : NULL, *pb1 = b1 >= 0 ? sb->list[1][b1] : NULL;
    int32_t ma0 = p->mv[0][na * 16 + ka], ma1 = p->mv[1][na * 16 + ka], mb0 = p->mv[0][nb * 16 + kb], mb1 = p->mv[1][nb * 16 + kb];
    if (!((pa0 == pb0 && pa1 == pb1) || (pa0 == pb1 && pa1 == pb0)))
        return 1;
    if (pa0 != pa1) {
        if (pa0 == pb0)
            return (pa0 && apart(ma0, mb0)) || (pa1 && apart(ma1, mb1));
        return (pa0 && apart(ma0, mb1)) || (pa1 && apart(ma1, mb0));
    }
    return (apart(ma0, mb0) || apart(ma1, mb1)) && (apart(ma0, mb1) || apart(ma1, mb0));
}
static const uint8_t to_k[16] = { 0, 1, 4, 5, 2, 3, 6, 7, 8, 9, 12, 13, 10, 11, 14, 15 };       /* a block's place in rows: its place in the order */
static void smooth(struct hv *h, struct job *j, int mx, int my)
{
    int n = my * h->mw + mx, st = h->stride;
    const struct mb *m = &j->mb[n];
    const struct slice *s = &j->sl[m->slice];
    if (s->dbk == 1)
        return;
    uint8_t *y = j->pic->y + my * 16 * st + mx * 16, *uv[2] = { j->pic->u + my * 8 * (st / 2) + mx * 8, j->pic->v + my * 8 * (st / 2) + mx * 8 };
    bool intra = m->kind != K_INTER;
    for (int dir = 0; dir < 2; dir++) {         /* upright edges, then level ones */
        int off = dir ? h->mw : 1;
        bool outer = dir ? my > 0 : mx > 0;
        if (outer && s->dbk == 2 && j->mb[n - off].slice != m->slice)
            outer = false;
        for (int e = outer ? 0 : 1; e < 4; e++) {
            uint8_t bs[4];
            const struct mb *o = e ? m : m - off;
            int no = e ? n : n - off;
            if (e && m->t8 && e & 1)
                continue;
            if (intra || o->kind != K_INTER) {
                memset(bs, e ? 3 : 4, 4);
            } else {
                if (e && !m->nz && (m->part == 0 || (m->part == (dir ? 2 : 1)) || ((e & 1) && (m->part < 3 || !(m->sub[0] | m->sub[1] | m->sub[2] | m->sub[3])))))
                    continue;
                for (int i = 0; i < 4; i++) {
                    int kq = dir ? e * 4 + i : i * 4 + e, kp = e ? (dir ? kq - 4 : kq - 1) : dir ? 12 + i : i * 4 + 3;
                    bs[i] = (m->nz >> to_k[kq] & 1) || (o->nz >> to_k[kp] & 1) ? 2 : (uint8_t)moved(j, n, kq, no, kp);
                }
                if (!(bs[0] | bs[1] | bs[2] | bs[3]))
                    continue;
            }
            int q = (m->qp + o->qp + 1) >> 1, across = dir ? st : 1, along = dir ? 1 : st;
            smooth_y(y + e * 4 * across, across, along, bs, clip3(0, 51, q + s->alpha), clip3(0, 51, q + s->beta));
            if (!(e & 1))
                for (int c = 0; c < 2; c++) {
                    int qc = (clip_cqp(m->qp, s->cqp[c]) + clip_cqp(o->qp, s->cqp[c]) + 1) >> 1;
                    across = dir ? st / 2 : 1, along = dir ? 1 : st / 2;
                    smooth_c(uv[c] + e * 2 * across, across, along, bs, clip3(0, 51, qc + s->alpha), clip3(0, 51, qc + s->beta));
                }
        }
    }
}

/* ======================================================================
 * A row of macroblocks
 * ====================================================================== */
struct left { uint8_t y[16], u[8], v[8]; };
static void make_mb(struct hv *h, struct job *j, int mx, int my, struct left *lf)
{
    int n = my * h->mw + mx, st = h->stride, cs = st / 2;
    const struct mb *m = &j->mb[n];
    uint8_t *fy = j->pic->y + my * 16 * st + mx * 16, *fc[2] = { j->pic->u + my * 8 * cs + mx * 8, j->pic->v + my * 8 * cs + mx * 8 };
    const int16_t *num = j->num + m->at * 16;
    if (m->kind == K_INTER) {
        const struct slice *s = &j->sl[m->slice];
        int x0 = mx * 16, y0 = my * 16;
        if (m->part == 0) {
            part(h, j, s, n, 0, 0, 16, 16, x0, y0);
        } else if (m->part == 1) {
            part(h, j, s, n, 0, 0, 16, 8, x0, y0), part(h, j, s, n, 0, 2, 16, 8, x0, y0);
        } else if (m->part == 2) {
            part(h, j, s, n, 0, 0, 8, 16, x0, y0), part(h, j, s, n, 2, 0, 8, 16, x0, y0);
        } else {
            for (int q = 0; q < 4; q++) {
                int bx = (q & 1) * 2, by = (q >> 1) * 2, w = m->sub[q] & 2 ? 1 : 2, hh = m->sub[q] & 1 ? 1 : 2;
                if (m->sub[q] == 3)
                    w = hh = 1;
                for (int v = 0; v < 2; v += hh)
                    for (int u = 0; u < 2; u += w)
                        part(h, j, s, n, bx + u, by + v, w * 4, hh * 4, x0, y0);
            }
        }
        if (m->nz & 0xffff) {
            if (m->t8) {
                for (int q = 0; q < 4; q++)
                    if (m->nz >> q * 4 & 1)
                        idct8(fy + (q >> 1) * 8 * st + (q & 1) * 8, st, num), num += 64;
            } else {
                for (uint32_t w = m->nz & 0xffff; w; w &= w - 1, num += 16) {
                    int k = __builtin_ctz(w);
                    idct4(fy + blk_y[k] * 4 * st + blk_x[k] * 4, st, num);
                }
            }
        }
        for (uint32_t w = m->nz >> 16; w; w &= w - 1, num += 16) {
            int k = __builtin_ctz(w);
            idct4(fc[k >> 2] + (k >> 1 & 1) * 4 * cs + (k & 1) * 4, cs, num);
        }
    } else if (m->kind == K_PCM) {
        const uint8_t *s = (const uint8_t *)num;
        for (int y = 0; y < 16; y++)
            memcpy(fy + y * st, s + y * 16, 16);
        for (int c = 0; c < 2; c++)
            for (int y = 0; y < 8; y++)
                memcpy(fc[c] + y * cs, s + 256 + c * 64 + y * 8, 8);
    } else {
        uint8_t bench[YS * 17 + 8], *d = bench + YS + 8;        /* (8 before, and as many after what is above) */
        const uint8_t *up = my ? h->lines + (my - 1) * st * 2 : NULL;
        int have = m->have;
        if (up) {
            int x = mx * 16;
            memcpy(d - YS, up + x, 16);
            if (mx < h->mw - 1)
                memcpy(d - YS + 16, up + x + 16, 8);
            if (mx)
                d[-YS - 1] = up[x - 1];
        }
        for (int y = 0; y < 16; y++)
            d[y * YS - 1] = lf->y[y];
        if (m->kind == K_I16) {
            uint8_t eb[56], *e = eb + 16;
            edge_of(e, d, 16, (have & ~A_RIGHT));
            if (m->mode == 0)
                slant(d, e, 16, 0);
            else if (m->mode == 1)
                slant(d, e, 16, 1);
            else if (m->mode == 2)
                flat(d, e, 16, have);
            else
                slope(d, 16);
            for (uint32_t w = m->nz & 0xffff; w; w &= w - 1, num += 16) {
                int k = __builtin_ctz(w);
                idct4(d + blk_y[k] * 4 * YS + blk_x[k] * 4, YS, num);
            }
        } else if (m->kind == K_I8) {
            for (int q = 0; q < 4; q++) {
                int x = (q & 1) * 8, y = (q >> 1) * 8, hv_ = 0;
                if (x || have & A_LEFT)
                    hv_ |= A_LEFT;
                if (y || have & A_TOP)
                    hv_ |= A_TOP;
                if (x ? (y || have & A_TOP) : y ? (have & A_LEFT) != 0 : (have & A_CORNER) != 0)
                    hv_ |= A_CORNER;
                if (q == 0 ? have & A_TOP : q == 1 ? have & A_RIGHT : q == 2)
                    hv_ |= A_RIGHT;
                uint8_t eb[32], *e = eb + 8, *to = d + y * YS + x;
                edge_of(e, to, 8, hv_);
                soften(e, hv_);
                int mode = m->modes[(y / 4) * 4 + x / 4];
                if (mode == 2)
                    flat(to, e, 8, hv_);
                else
                    slant(to, e, 8, mode);
                if (m->nz >> q * 4 & 1)
                    idct8(to, YS, num), num += 64;
            }
        } else {
            for (int k = 0; k < 16; k++) {
                int x = blk_x[k], y = blk_y[k], hv_ = 0;
                if (x || have & A_LEFT)
                    hv_ |= A_LEFT;
                if (y || have & A_TOP)
                    hv_ |= A_TOP;
                if (x ? (y || have & A_TOP) : y ? (have & A_LEFT) != 0 : (have & A_CORNER) != 0)
                    hv_ |= A_CORNER;
                if (!y ? (x == 3 ? have & A_RIGHT : have & A_TOP) : !(0xa888u >> k & 1))
                    hv_ |= A_RIGHT;
                uint8_t eb[16], *e = eb + 4, *to = d + y * 4 * YS + x * 4;
                edge_of(e, to, 4, hv_);
                int mode = m->modes[y * 4 + x];
                if (mode == 2)
                    flat(to, e, 4, hv_);
                else
                    slant(to, e, 4, mode);
                if (m->nz >> k & 1)
                    idct4(to, YS, num), num += 16;
            }
        }
        for (int y = 0; y < 16; y++)
            memcpy(fy + y * st, d + y * YS, 16);
        for (int c = 0; c < 2; c++) {
            const uint8_t *cu = up ? up + st + c * cs : NULL, *cl = c ? lf->v : lf->u;
            if (cu) {
                memcpy(d - YS, cu + mx * 8, 8);
                if (mx)
                    d[-YS - 1] = cu[mx * 8 - 1];
            }
            for (int y = 0; y < 8; y++)
                d[y * YS - 1] = cl[y];
            uint8_t eb[32], *e = eb + 8;
            edge_of(e, d, 8, have & ~A_RIGHT);
            if (m->cmode == 0) {
                for (int q = 0; q < 4; q++) {   /* each quarter by itself, and those in the corners by what suits them */
                    int x = (q & 1) * 4, y = (q >> 1) * 4, t = 0, l = 0;
                    bool ht = have & A_TOP, hl = have & A_LEFT;
                    for (int i = 0; i < 4; i++)
                        t += e[1 + x + i], l += e[-1 - y - i];
                    int v = q == 1 ? (ht ? (t + 2) >> 2 : hl ? (l + 2) >> 2 : 128) : q == 2 ? (hl ? (l + 2) >> 2 : ht ? (t + 2) >> 2 : 128) :
                            ht && hl ? (t + l + 4) >> 3 : ht ? (t + 2) >> 2 : hl ? (l + 2) >> 2 : 128;
                    for (int i = 0; i < 4; i++)
                        memset(d + (y + i) * YS + x, v, 4);
                }
            } else if (m->cmode == 1) {
                slant(d, e, 8, 1);
            } else if (m->cmode == 2) {
                slant(d, e, 8, 0);
            } else {
                slope(d, 8);
            }
            for (int i = 0; i < 4; i++)
                if (m->nz >> (16 + c * 4 + i) & 1)
                    idct4(d + (i >> 1) * 4 * YS + (i & 1) * 4, YS, num), num += 16;
            for (int y = 0; y < 8; y++)
                memcpy(fc[c] + y * cs, d + y * YS, 8);
        }
    }
    uint8_t *ln = h->lines + my * st * 2;
    memcpy(ln + mx * 16, fy + 15 * st, 16);
    memcpy(ln + st + mx * 8, fc[0] + 7 * cs, 8);
    memcpy(ln + st + cs + mx * 8, fc[1] + 7 * cs, 8);
    for (int y = 0; y < 16; y++)
        lf->y[y] = fy[y * st + 15];
    for (int y = 0; y < 8; y++)
        lf->u[y] = fc[0][y * cs + 7], lf->v[y] = fc[1][y * cs + 7];
}

INL void breathe(void)
{
#ifdef __aarch64__
    __asm__ volatile("yield");
#endif
}
static void make_row(struct hv *h, struct job *j, int my)
{
    struct left lf;
    int seen = my ? 0 : h->mw;
    memset(&lf, 128, sizeof lf);
    for (int mx = 0; mx < h->mw; mx++) {
        int need = MIN(mx + 2, h->mw);
        while (seen < need) {
            seen = __atomic_load_n(&h->prog[my - 1], __ATOMIC_ACQUIRE);
            if (seen < need)
                breathe();
        }
        make_mb(h, j, mx, my, &lf);
        smooth(h, j, mx, my);
        __atomic_store_n(&h->prog[my], mx + 1, __ATOMIC_RELEASE);
    }
}
static void put_away(struct hv *h, struct job *j)
{
    struct hv_pic *p = j->pic;
    for (int i = 0; i < j->nkeep; i++)
        add(&j->keep[i]->users, -1);
    __atomic_store_n(&p->ready, true, __ATOMIC_RELEASE);
    add(&p->users, -1);
    __atomic_store_n(&j->state, 0, __ATOMIC_RELEASE);
    add(&h->head, 1);
}
bool hv_work(struct hv *h)
{
    if (__atomic_load_n(&h->head, __ATOMIC_ACQUIRE) == __atomic_load_n(&h->tail, __ATOMIC_ACQUIRE))
        return false;
    int64_t t = __atomic_load_n(&h->ticket, __ATOMIC_ACQUIRE);
    int n = (int)(t / h->mh), row = (int)(t % h->mh);
    if (n != __atomic_load_n(&h->head, __ATOMIC_ACQUIRE) || n == __atomic_load_n(&h->tail, __ATOMIC_ACQUIRE))
        return false;                           /* (one picture at a time: the next may be made from this one) */
    if (!__atomic_compare_exchange_n(&h->ticket, &t, t + 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return true;
    struct job *j = &h->job[n % HV_JOBS];
    if (!row) {                                 /* the first decides for them all */
        if (h->late && !j->pic->ref)
            j->pic->left_out = true;
        __atomic_store_n(&j->decided, true, __ATOMIC_RELEASE);
    }
    while (!__atomic_load_n(&j->decided, __ATOMIC_ACQUIRE))
        breathe();
    if (!j->pic->left_out)
        make_row(h, j, row);
    if (__atomic_add_fetch(&j->done, 1, __ATOMIC_ACQ_REL) == h->mh) {
        memset((void *)h->prog, 0, (size_t)h->mh * sizeof(int));
        put_away(h, j);
    }
    return true;
}
bool hv_busy(struct hv *h) { return __atomic_load_n(&h->head, __ATOMIC_ACQUIRE) != h->tail; }
bool hv_ready(struct hv_pic *p) { return __atomic_load_n(&p->ready, __ATOMIC_ACQUIRE); }
void hv_hurry(struct hv *h, bool late) { h->late = late; }

struct hv_pic *hv_find(struct hv *h, int64_t pts)
{
    for (int i = 0; i < h->npic; i++)
        if (h->pic[i].users && !h->pic[i].shown && h->pic[i].pts == pts)
            return &h->pic[i];
    return NULL;
}
struct hv_pic *hv_any(struct hv *h, int i) { return &h->pic[i]; }
void hv_shown(struct hv *h, struct hv_pic *p)
{
    (void)h;
    if (!p->shown) {
        p->shown = true;
        add(&p->users, -1);
    }
}
void hv_restart(struct hv *h)
{
    while (hv_work(h))
        ;
    drop_all(h);
    for (int i = 0; i < h->npic; i++)
        if (h->pic[i].users && !h->pic[i].shown)
            hv_shown(h, &h->pic[i]);
    h->started = false;
    h->cur = NULL;
    h->prev_fn = h->prev_msb = h->prev_lsb = h->prev_off = 0;
}
const char *hv_why(struct hv *h) { return h->why ? h->why : "This film is damaged."; }

struct hv *hv_new(void *(*grab)(size_t))
{
    make_tables();
    struct hv *h = grab(sizeof *h);
    if (!h)
        return NULL;
    memset(h, 0, sizeof *h);
    h->grab = grab;
    h->nal_len = 4;
    return h;
}
int hv_setup(struct hv *h, const uint8_t *d, int len)
{
    if (len < 7)
        return HV_BAD;
    h->nal_len = (d[4] & 3) + 1;
    int at = 5, r = HV_OK;
    for (int kind = 0; kind < 2 && at < len; kind++) {
        int n = kind ? d[at] : d[at] & 31;
        at++;
        for (int i = 0; i < n && at + 2 <= len; i++) {
            int l = d[at] << 8 | d[at + 1];
            at += 2;
            if (l < 2 || at + l > len || l > 4000)
                return HV_BAD;
            static uint8_t t[4064];
            int out = 0;
            for (int k = 1, z = 0; k < l; k++) {
                if (z >= 2 && d[at + k] == 3) {
                    z = 0;
                    continue;
                }
                t[out++] = d[at + k];
                z = d[at + k] ? 0 : z + 1;
            }
            memset(t + out, 0, 16);
            struct bits b = { t, 0, out * 8 };
            int got = kind ? read_pps(h, &b) : read_sps(h, &b);
            if (got != HV_OK)
                r = got;
            at += l;
        }
    }
    return r;
}
void hv_size(struct hv *h, int *w, int *ht, int *stride, int *x, int *y, int *aw, int *ah, int *matrix, bool *full)
{
    const struct sps *s = h->s;
    for (int i = 0; !s && i < 32; i++)
        if (h->sps[i].ok)
            s = &h->sps[i];
    *w = *ht = *stride = *x = *y = 0, *aw = *ah = 1, *matrix = 6, *full = false;
    if (!s)
        return;
    *w = s->w * 16 - s->crop[0] - s->crop[1], *ht = s->h * 16 - s->crop[2] - s->crop[3], *stride = s->w * 16;
    *x = s->crop[0], *y = s->crop[2], *aw = s->aw, *ah = s->ah, *matrix = s->matrix, *full = s->full;
}
