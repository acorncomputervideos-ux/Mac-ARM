/* HID report descriptors: see hidreport.h. Written from the HID 1.11
 * specification and the HID Usage Tables. */
#include "hidreport.h"
#include "gamepad.h"
#include "kprintf.h"

struct globals { uint32_t page, id, size, count; int32_t lmin, lmax; uint32_t lmaxu; };

int hid_key_of(uint32_t page, uint32_t usage)
{
    if (page == 1)
        return usage == 0x81 ? HK_POWER : usage == 0x82 ? HK_SLEEP : HK_NONE;
    if (page == 0x0c)
        switch (usage) {
        case 0x30: return HK_POWER;
        case 0x32: return HK_SLEEP;
        case 0xe9: return HK_LOUDER;
        case 0xea: return HK_SOFTER;
        case 0xe2: return HK_MUTE;
        }
    return HK_NONE;
}

static void add(struct hid_layout *l, struct hid_field f)
{
    if (l->n >= HID_FIELDS || !f.size || f.size > 32)
        return;
    if (f.what == HF_X)
        l->mouse = true;
    if (f.what == HF_KEY || f.what == HF_KEYS)
        l->keys = true;
    if (f.what == HF_PAD_BUTTON || f.what == HF_AXIS)
        l->pad = true;
    l->f[l->n++] = f;
}

/* What a usage is on a game controller, in f. */
static bool pad_field(struct hid_field *f, uint32_t page, uint32_t w, const struct globals *g)
{
    /* an unsigned axis whose top was written in too few bytes: 25 FF for 255 */
    int32_t top = g->lmin >= 0 && g->lmax < g->lmin ? (int32_t)g->lmaxu : g->lmax;
    f->least = g->lmin;
    f->usage = (uint32_t)top;
    if (page == 9 && w >= 1 && w <= 32) {
        f->what = HF_PAD_BUTTON, f->arg = (uint8_t)w;
    } else if (page == 1 && w >= 0x90 && w <= 0x93) {
        static const uint8_t bit[4] = { PH_UP, PH_DOWN, PH_RIGHT, PH_LEFT };
        f->what = HF_HAT_BIT, f->arg = bit[w - 0x90];
    } else if (top <= g->lmin) {
        return false;
    } else if (page == 1 && w >= 0x30 && w <= 0x35) {
        f->what = HF_AXIS, f->arg = (uint8_t)(w - 0x30);
    } else if (page == 2 && (w == 0xc4 || w == 0xc5)) {     /* accelerator, brake */
        f->what = HF_AXIS, f->arg = w == 0xc4 ? 7 : 6;
    } else if (page == 1 && w == 0x39) {
        f->what = HF_HAT;
    } else {
        return false;
    }
    return true;
}

void hid_layout_read(struct hid_layout *l, const uint8_t *d, int len)
{
    struct globals g = { 0 }, stack[4];
    int depth = 0;
    uint32_t usages[32], umin = 0, umax = 0;    /* page << 16 | usage */
    int nu = 0;
    bool range = false;
    uint32_t bits[16] = { 0 };                  /* how long each report is so far */
    uint8_t idof[16] = { 0 };
    int nrep = 1, rep = 0, inside = 0;
    bool pad = false;                           /* inside a game controller's collection */

    memset(l, 0, sizeof *l);
    for (int i = 0; i < len;) {
        uint8_t b = d[i++];
        if (b == 0xfe) {                        /* a long item: none are defined */
            if (i >= len)
                break;
            i += d[i] + 2;
            continue;
        }
        int n = (b & 3) == 3 ? 4 : b & 3;
        if (i + n > len)
            break;
        uint32_t u = 0;
        for (int k = 0; k < n; k++)
            u |= (uint32_t)d[i + k] << (8 * k);
        int32_t s = n == 1 ? (int8_t)u : n == 2 ? (int16_t)u : (int32_t)u;
        i += n;
        uint32_t full = n == 4 ? u : g.page << 16 | u;
        switch (b & 0xfc) {
        /* globals */
        case 0x04: g.page = u & 0xffff; break;
        case 0x14: g.lmin = s; break;
        case 0x24: g.lmax = s; g.lmaxu = u; break;
        case 0x74: g.size = u; break;
        case 0x94: g.count = u; break;
        case 0x84:
            g.id = u & 0xff;
            l->ids = true;
            for (rep = 0; rep < nrep && idof[rep] != g.id; rep++)
                ;
            if (rep == nrep) {
                if (nrep == 16)
                    return;
                idof[nrep++] = (uint8_t)g.id;
            }
            break;
        case 0xa4:
            if (depth < 4)
                stack[depth++] = g;
            break;
        case 0xb4:
            if (depth > 0) {
                g = stack[--depth];
                for (rep = 0; rep < nrep - 1 && idof[rep] != g.id; rep++)
                    ;
            }
            break;
        /* locals */
        case 0x08:
            if (nu < 32)
                usages[nu++] = full;
            break;
        case 0x18: umin = full; range = true; break;
        case 0x28: umax = full; range = true; break;
        /* main items */
        case 0x80:                              /* Input */
            if (g.size > 32 || g.count > 4096 || bits[rep] + g.size * g.count > 4096)
                return;                         /* no report is that long */
            if (!(u & 1)) {
                struct hid_field f = { .id = (uint8_t)g.id, .size = (uint8_t)g.size, .bit = (uint16_t)bits[rep] };
                bool relative = u & 4;
                if (!(u & 2)) {                 /* an array: each entry says which one is down */
                    uint32_t first = range ? umin : nu ? usages[0] : 0;
                    if (first >> 16 == 0x0c || (first >> 16 == 1 && (first & 0xffff) >= 0x80 && (first & 0xffff) < 0xb8)) {
                        /* usages listed one by one: a field for each does not fit an array, so only a run counts */
                        bool run = range;
                        for (int k = 1; !range && k < nu; k++)
                            run = usages[k] == usages[k - 1] + 1;
                        if (run || nu == 1) {
                            f.what = HF_KEYS;
                            f.arg = (uint8_t)(first >> 16);
                            f.usage = first & 0xffff;
                            f.least = g.lmin;
                            f.count = (uint16_t)g.count;
                            add(l, f);
                        } else {                /* out of order: entry k stands for usages[k] */
                            for (int k = 0; k < nu; k++) {
                                int key = hid_key_of(usages[k] >> 16, usages[k] & 0xffff);
                                if (!key)
                                    continue;
                                struct hid_field one = f;
                                one.what = HF_KEYS;
                                one.arg = 0;    /* `usage` is the key itself, `least` the entry for it */
                                one.usage = (uint32_t)key;
                                one.least = g.lmin + k;
                                one.count = (uint16_t)g.count;
                                add(l, one);
                            }
                        }
                    }
                } else {
                    for (uint32_t k = 0; k < g.count; k++, f.bit = (uint16_t)(f.bit + g.size)) {
                        uint32_t use = range ? MIN(umin + k, umax) : nu ? usages[MIN(k, (uint32_t)nu - 1)] : 0;
                        if (range && umin + k > umax)
                            break;
                        uint32_t page = use >> 16, w = use & 0xffff;
                        struct hid_field one = f;
                        if (pad) {
                            if (!relative && pad_field(&one, page, w, &g))
                                add(l, one);
                            continue;
                        }
                        if (page == 9 && w >= 1 && w <= 3)
                            one.what = HF_BUTTON, one.arg = (uint8_t)w;
                        else if (page == 1 && relative && w >= 0x30 && w <= 0x31)
                            one.what = w == 0x30 ? HF_X : HF_Y;
                        else if (page == 1 && relative && w == 0x38)
                            one.what = HF_WHEEL;
                        else if (hid_key_of(page, w))
                            one.what = HF_KEY, one.arg = (uint8_t)hid_key_of(page, w);
                        else
                            continue;
                        add(l, one);
                    }
                }
            }
            bits[rep] += g.size * g.count;
            goto done;
        case 0xa0:
            if (!inside++) {
                uint32_t what = nu ? usages[0] : 0;
                pad = what == 0x10004 || what == 0x10005 || what == 0x10008;    /* joystick, gamepad, one with many axes */
                if (what == 0x10004)
                    l->joystick = true;
            }
            goto done;
        case 0xc0:
            if (inside && !--inside)
                pad = false;
            goto done;
        done:
        case 0x90: case 0xb0:                /* Output, Feature */
            nu = 0;
            range = false;
            umin = umax = 0;
            break;
        }
    }
}

static uint32_t take(const uint8_t *r, int len, uint32_t bit, int size)
{
    uint32_t v = 0;
    for (int i = 0; i < size; i++, bit++)
        if ((int)(bit >> 3) < len && (r[bit >> 3] >> (bit & 7) & 1))
            v |= 1u << i;
    return v;
}

static int32_t sign(uint32_t v, int size)
{
    return size < 32 && (v >> (size - 1) & 1) ? (int32_t)(v | ~0u << size) : (int32_t)v;
}

void hid_layout_apply(const struct hid_layout *l, const uint8_t *r, int len, struct hid_seen *s)
{
    uint8_t id = 0;
    memset(s, 0, sizeof *s);
    if (l->ids) {
        if (len < 1)
            return;
        id = *r++;
        len--;
    }
    for (int i = 0; i < l->n; i++) {
        const struct hid_field *f = &l->f[i];
        if (f->id != id || f->bit + f->size > len * 8)
            continue;
        uint32_t v = take(r, len, f->bit, f->size);
        switch (f->what) {
        case HF_BUTTON:
            s->has_buttons = true;
            if (v)
                s->buttons |= (uint8_t)(1u << (f->arg - 1));
            break;
        case HF_X: s->dx += sign(v, f->size); break;
        case HF_Y: s->dy += sign(v, f->size); break;
        case HF_WHEEL: s->wheel += sign(v, f->size); break;
        case HF_KEY:
            s->has_keys = true;
            if (v)
                s->keys |= (uint8_t)(1u << f->arg);
            break;
        case HF_KEYS:
            s->has_keys = true;
            for (int k = 0; k < f->count; k++) {
                int64_t e = take(r, len, f->bit + (uint32_t)k * f->size, f->size);
                int key = !f->arg ? (e == f->least ? (int)f->usage : HK_NONE)
                          : e < f->least ? HK_NONE : hid_key_of(f->arg, (uint32_t)(f->usage + (e - f->least)));
                if (key)
                    s->keys |= (uint8_t)(1u << key);
            }
            break;
        }
    }
}

bool hid_pad_apply(const struct hid_layout *l, const uint8_t *r, int len, struct pad_raw *p)
{
    uint8_t id = 0;
    bool any = false;
    if (l->ids) {
        if (len < 1)
            return false;
        id = *r++;
        len--;
    }
    for (int i = 0; i < l->n; i++) {
        const struct hid_field *f = &l->f[i];
        if (f->id != id || f->bit + f->size > len * 8)
            continue;
        uint32_t u = take(r, len, f->bit, f->size);
        int64_t v = f->least < 0 ? sign(u, f->size) : (int64_t)u, top = (int32_t)f->usage;
        switch (f->what) {
        case HF_PAD_BUTTON:
            p->buttons = (p->buttons & ~(1u << (f->arg - 1))) | (uint32_t)(u != 0) << (f->arg - 1);
            break;
        case HF_AXIS:
            v = MIN(MAX(v, f->least), top);
            p->axis[f->arg] = (int32_t)((2 * v - f->least - top) * 32767 / (top - f->least));
            p->axes |= (uint8_t)(1 << f->arg);
            break;
        case HF_HAT: {
            static const uint8_t way[8] = { PH_UP, PH_UP | PH_RIGHT, PH_RIGHT, PH_RIGHT | PH_DOWN, PH_DOWN, PH_DOWN | PH_LEFT, PH_LEFT, PH_LEFT | PH_UP };
            int64_t at = v - f->least, places = top - f->least + 1;
            p->hat = v < f->least || v > top ? 0 : places == 4 ? way[at * 2] : at < 8 ? way[at] : 0;     /* outside its ends: let go */
            break;
        }
        case HF_HAT_BIT:
            p->hat = (uint8_t)(u ? p->hat | f->arg : p->hat & ~f->arg);
            break;
        default:
            continue;
        }
        any = true;
    }
    return any;
}
