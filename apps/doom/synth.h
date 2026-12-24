#pragma once
/*
 * The music: MUS and MIDI files played by two-operator FM voices, with the
 * instruments every Doom data file brings along for the AdLib card (its
 * GENMIDI lump). Original code; the way such a chip's envelopes, waves and
 * levels behave is what is publicly known of the YM3812. No windows, no
 * files, no floating point: tests/host/test_doom.c listens to it too.
 */
#include <stdbool.h>
#include <stdint.h>
#include "synth_tables.h"

enum { SY_RATE = 44100, SY_CHIP = 49716, SY_VOICES = 32, SY_TRACKS = 64 };
enum { SY_OFF, SY_ATTACK, SY_DECAY, SY_SUSTAIN, SY_RELEASE };

struct sy_op {
    const uint8_t *def;                 /* 20h, 60h, 80h, E0h, 40h's top bits, 40h's level */
    uint32_t phase, step;
    int env, state, loss, ksr;          /* env: 0 loud to 511 */
    int out, before;
};
struct sy_voice {
    struct sy_op op[2];
    int chan, note, vel, detune, key;   /* key: the note the file asked for */
    int feedback;
    bool additive, held;                /* held by the pedal */
    uint32_t age;
};
struct sy_chan { int program, volume, expression, pan, bend; bool pedal; };
struct sy_track { const uint8_t *p, *end; uint32_t at; uint8_t status; bool over; };

struct synth {
    const uint8_t *genmidi;             /* 175 instruments of 36 bytes, or NULL */
    struct sy_voice v[SY_VOICES];
    struct sy_chan ch[16];
    uint32_t age, chip, chip_part, lfo;
    /* the piece */
    bool playing, loop, mus;
    const uint8_t *data;
    uint32_t len, tick, left, part;     /* left: samples to the next tick; part: what is over, in millionths */
    uint32_t tempo, division;           /* microseconds a beat, ticks a beat */
    struct sy_track t[SY_TRACKS];
    int nt;
    uint8_t mus_vel[16];
    uint32_t mus_wait;
};

static uint32_t sy_be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }

/* ---- one operator ---- */
static int sy_wave(int phase, int loss, int form)       /* phase: 1024 to a turn */
{
    phase &= 1023;
    bool neg = phase & 512;
    if ((form == 1 && neg) || (form == 3 && phase & 256))
        return 0;
    int q = phase & 256 ? 255 - (phase & 255) : phase & 255, at = sy_logsin[q] + (loss << 3);
    if (at >= 13 << 8)
        return 0;
    int s = (sy_exp[255 - (at & 255)] + 1024) * 2 >> (at >> 8);
    return neg && !form ? -s : s;
}
/* One step of the chip's clock. */
static void sy_envelope(struct sy_op *o, uint32_t clock)
{
    static const uint8_t slow[4][8] = { { 0, 1, 0, 1, 0, 1, 0, 1 }, { 0, 1, 0, 1, 1, 1, 0, 1 }, { 0, 1, 1, 1, 0, 1, 1, 1 }, { 0, 1, 1, 1, 1, 1, 1, 1 } };
    static const uint8_t fast[4][8] = { { 1, 1, 1, 1, 1, 1, 1, 1 }, { 1, 1, 1, 2, 1, 1, 1, 2 }, { 1, 2, 1, 2, 1, 2, 1, 2 }, { 1, 2, 2, 2, 1, 2, 2, 2 } };
    int r, floor = o->def[2] >> 4;
    floor = floor == 15 ? 496 : floor << 4;
    if (o->state == SY_DECAY && o->env >= floor)
        o->state = SY_SUSTAIN;
    switch (o->state) {
    case SY_ATTACK: r = o->def[1] >> 4; break;
    case SY_DECAY: r = o->def[1] & 15; break;
    case SY_SUSTAIN: r = o->def[0] & 0x20 ? 0 : o->def[2] & 15; break;
    case SY_RELEASE: r = o->def[2] & 15; break;
    default: return;
    }
    if (!r)
        return;
    r = r * 4 + (o->def[0] & 0x10 ? o->ksr : o->ksr >> 2);
    r = r > 63 ? 63 : r;
    int hi = r >> 2, by;
    if (o->state == SY_ATTACK && hi == 15) {
        o->env = 0;
        o->state = SY_DECAY;
        return;
    }
    if (hi < 12) {
        int sh = 12 - hi;
        if (clock & ((1u << sh) - 1))
            return;
        by = slow[r & 3][clock >> sh & 7];
    } else {
        by = hi == 15 ? 8 : fast[r & 3][clock & 7] << (hi - 12);
    }
    if (o->state == SY_ATTACK) {
        o->env += (~o->env * by) >> 3;
        if (o->env <= 0) {
            o->env = 0;
            o->state = SY_DECAY;
        }
    } else if ((o->env += by) >= 511) {
        o->env = 511;
        if (o->state != SY_DECAY)
            o->state = SY_OFF;
    }
}

/* ---- voices ---- */
static void sy_tune(struct synth *s, struct sy_voice *v)
{
    static const uint8_t rom[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 }, by[4] = { 8, 1, 2, 0 };
    static const uint8_t mult[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };       /* halves */
    int p = v->note * 32 + s->ch[v->chan].bend * 64 / 8192 + v->detune;
    p = p < 0 ? 0 : p > 127 * 32 ? 127 * 32 : p;
    uint32_t hz = sy_pitch[p % 384] >> (10 - p / 384);          /* * 65536 */
    uint32_t f = (uint32_t)(((uint64_t)hz << 4) / SY_CHIP), block = 0;      /* the chip's number for it, in octave 0 */
    while (f > 1023 && block < 7)
        f >>= 1, block++;
    f = f > 1023 ? 1023 : f;
    int ksl = (rom[f >> 6] << 2) - (int)((8 - block) << 5);
    ksl = ksl < 0 ? 0 : ksl;
    const struct sy_chan *c = &s->ch[v->chan];
    int quiet = sy_loss[v->vel] + sy_loss[c->volume] + sy_loss[c->expression];
    for (int i = 0; i < 2; i++) {
        struct sy_op *o = &v->op[i];
        o->step = (uint32_t)(((uint64_t)hz << 15) / SY_RATE * mult[o->def[0] & 15]);
        o->ksr = (int)(block << 1 | f >> 9);
        o->loss = (o->def[5] & 63) * 4 + (ksl >> by[o->def[4] >> 6]) + (i || v->additive ? quiet : 0);
    }
}
static void sy_retune(struct synth *s, int chan)
{
    for (int i = 0; i < SY_VOICES; i++)
        if (s->v[i].op[1].state && s->v[i].chan == chan)
            sy_tune(s, &s->v[i]);
}
static void sy_let_go(struct sy_voice *v)
{
    for (int i = 0; i < 2; i++)
        if (v->op[i].state)
            v->op[i].state = SY_RELEASE;
    v->held = false;
}
static void sy_off(struct synth *s, int chan, int key)
{
    for (int i = 0; i < SY_VOICES; i++) {
        struct sy_voice *v = &s->v[i];
        if (v->chan == chan && (key < 0 || v->key == key) && v->op[1].state && v->op[1].state != SY_RELEASE) {
            if (s->ch[chan].pedal && key >= 0)
                v->held = true;
            else
                sy_let_go(v);
        }
    }
}
static void sy_on(struct synth *s, int chan, int key, int vel)
{
    sy_off(s, chan, key);
    if (!vel || !s->genmidi)
        return;
    int which = s->ch[chan].program;
    if (chan == 9) {
        if (key < 35 || key > 81)
            return;
        which = 128 + key - 35;
    }
    const uint8_t *in = s->genmidi + 36 * which;
    int flags = in[0] | in[1] << 8;
    for (int half = 0; half < (flags & 4 ? 2 : 1); half++) {
        const uint8_t *d = in + 4 + 16 * half;
        struct sy_voice *v = &s->v[0];
        for (int i = 0; i < SY_VOICES; i++) {   /* a free one, or the quietest, or the oldest */
            struct sy_voice *o = &s->v[i];
            int a = o->op[1].state ? o->op[1].state == SY_RELEASE ? 1 : 0 : 2, b = v->op[1].state ? v->op[1].state == SY_RELEASE ? 1 : 0 : 2;
            if (a > b || (a == b && (a == 1 ? o->op[1].env > v->op[1].env : o->age < v->age)))
                v = o;
        }
        *v = (struct sy_voice){ .chan = chan, .key = key, .vel = vel, .age = ++s->age };
        int off = (int16_t)(d[14] | d[15] << 8);
        v->note = flags & 1 ? in[3] : key + (chan == 9 ? 0 : off);
        if (chan == 9 && !(flags & 1))
            v->note = 60 + off;
        while (v->note < 0)
            v->note += 12;
        while (v->note > 127)
            v->note -= 12;
        v->detune = half ? (in[2] - 128) / 4 : 0;
        v->feedback = d[6] >> 1 & 7;
        v->additive = d[6] & 1;
        v->op[0].def = d, v->op[1].def = d + 7;
        for (int i = 0; i < 2; i++)
            v->op[i].env = 511, v->op[i].state = SY_ATTACK;
        sy_tune(s, v);
    }
}
static void sy_control(struct synth *s, int chan, int what, int value)
{
    struct sy_chan *c = &s->ch[chan];
    switch (what) {
    case 7: c->volume = value; break;
    case 10: c->pan = value; return;
    case 11: c->expression = value; break;
    case 64:
        c->pedal = value >= 64;
        for (int i = 0; i < SY_VOICES && !c->pedal; i++)
            if (s->v[i].chan == chan && s->v[i].held)
                sy_let_go(&s->v[i]);
        return;
    case 120:
        for (int i = 0; i < SY_VOICES; i++)
            if (s->v[i].chan == chan)
                s->v[i].op[0].state = s->v[i].op[1].state = SY_OFF;
        return;
    case 121: c->expression = 127, c->bend = 0, c->pedal = false; break;
    case 123: sy_off(s, chan, -1); return;
    default: return;
    }
    sy_retune(s, chan);
}
static void sy_bend(struct synth *s, int chan, int bend)        /* -8192 to 8191: two semitones */
{
    s->ch[chan].bend = bend;
    sy_retune(s, chan);
}
static void sy_quiet(struct synth *s)
{
    for (int i = 0; i < SY_VOICES; i++)
        s->v[i].op[0].state = s->v[i].op[1].state = SY_OFF;
    for (int i = 0; i < 16; i++)
        s->ch[i] = (struct sy_chan){ 0, 100, 127, 64, 0, false };
}

/* ---- the piece ---- */
static uint32_t sy_var(const uint8_t **p, const uint8_t *end)
{
    uint32_t v = 0;
    for (int i = 0; i < 4 && *p < end; i++) {
        uint8_t b = *(*p)++;
        v = v << 7 | (b & 127);
        if (!(b & 128))
            break;
    }
    return v;
}
static bool sy_rewind(struct synth *s)
{
    const uint8_t *d = s->data;
    s->tick = 0, s->left = 0, s->part = 0, s->nt = 0;
    if (s->mus) {
        uint32_t len = d[4] | (uint32_t)d[5] << 8, at = d[6] | (uint32_t)d[7] << 8;
        if (at >= s->len)
            return false;
        s->t[0] = (struct sy_track){ .p = d + at, .end = d + (at + len > s->len ? s->len : at + len) };
        s->nt = 1;
        s->tempo = 1000000, s->division = 140;
        for (int i = 0; i < 16; i++)
            s->mus_vel[i] = 100;
        return true;
    }
    uint32_t at = 8 + sy_be(d + 4, 4);
    s->division = sy_be(d + 12, 2);
    if (!s->division || s->division & 0x8000)
        return false;
    s->tempo = 500000;
    while (s->nt < SY_TRACKS && at <= s->len && s->len - at >= 8) {
        uint32_t n = sy_be(d + at + 4, 4);
        n = n > s->len - at - 8 ? s->len - at - 8 : n;
        if (sy_be(d + at, 4) == 0x4d54726b) {   /* MTrk */
            struct sy_track *t = &s->t[s->nt++];
            *t = (struct sy_track){ .p = d + at + 8, .end = d + at + 8 + n };
            t->at = sy_var(&t->p, t->end);
        }
        at += 8 + n;
    }
    return s->nt > 0;
}
static bool sy_play(struct synth *s, const void *data, uint32_t len, bool loop)
{
    const uint8_t *d = data;
    s->playing = false;
    sy_quiet(s);
    s->data = d, s->len = len, s->loop = loop;
    if (len >= 16 && d[0] == 'M' && d[1] == 'U' && d[2] == 'S' && d[3] == 26)
        s->mus = true;
    else if (len >= 14 && sy_be(d, 4) == 0x4d546864)            /* MThd */
        s->mus = false;
    else
        return false;
    return s->playing = sy_rewind(s);
}

static void sy_midi_event(struct synth *s, struct sy_track *t)
{
    static const uint8_t more[8] = { 2, 2, 2, 2, 1, 1, 2, 0 };
    uint8_t st = *t->p;
    if (st & 128)
        t->p++;
    else
        st = t->status;
    if (st >= 0xf0) {
        if (st == 0xff && t->p < t->end) {
            int kind = *t->p++;
            uint32_t n = sy_var(&t->p, t->end);
            if (kind == 0x2f || n > (uint32_t)(t->end - t->p)) {
                t->over = true;
                return;
            }
            if (kind == 0x51 && n == 3 && sy_be(t->p, 3))
                s->tempo = sy_be(t->p, 3);
            t->p += n;
        } else {
            uint32_t n = sy_var(&t->p, t->end);
            t->p += n > (uint32_t)(t->end - t->p) ? (uint32_t)(t->end - t->p) : n;
        }
        return;
    }
    int n = more[st >> 4 & 7], c = st & 15;
    if (st < 128 || t->end - t->p < n) {
        t->over = true;
        return;
    }
    t->status = st;
    int a = t->p[0] & 127, b = n > 1 ? t->p[1] & 127 : 0;
    t->p += n;
    switch (st >> 4) {
    case 8: sy_off(s, c, a); break;
    case 9: sy_on(s, c, a, b); break;
    case 11: sy_control(s, c, a, b); break;
    case 12: s->ch[c].program = a; break;
    case 14: sy_bend(s, c, (b << 7 | a) - 8192); break;
    }
}
/* The events up to a pause; false at the end of the score. */
static bool sy_mus_events(struct synth *s)
{
    static const uint8_t cc[10] = { 0, 0, 1, 7, 10, 11, 91, 93, 64, 67 }, sys[5] = { 120, 123, 126, 127, 121 };
    struct sy_track *t = &s->t[0];
    for (;;) {
        if (t->end - t->p < 1)
            return false;
        uint8_t e = *t->p++;
        int c = e & 15, kind = e >> 4 & 7;
        c = c == 15 ? 9 : c == 9 ? 15 : c;
        if (kind == 6)
            return false;
        if (kind != 5 && kind != 7 && t->end - t->p < (kind == 4 ? 2 : 1))
            return false;
        switch (kind) {
        case 0: sy_off(s, c, *t->p++ & 127); break;
        case 1: {
            int k = *t->p++;
            if (k & 128 && t->p < t->end)
                s->mus_vel[c] = *t->p++ & 127;
            sy_on(s, c, k & 127, s->mus_vel[c]);
            break;
        }
        case 2: sy_bend(s, c, (*t->p++ - 128) * 64); break;
        case 3: {
            int k = *t->p++;
            if (k >= 10 && k <= 14)
                sy_control(s, c, sys[k - 10], 0);
            break;
        }
        case 4: {
            int k = *t->p++, v = *t->p++ & 127;
            if (!k)
                s->ch[c].program = v;
            else if (k < 10)
                sy_control(s, c, cc[k], v);
            break;
        }
        }
        if (e & 128) {
            t->at = s->tick + sy_var(&t->p, t->end);
            return true;
        }
    }
}
static bool sy_tick(struct synth *s)    /* false: the piece is over */
{
    bool any = false;
    if (s->mus)
        while (s->t[0].at == s->tick)
            if (!sy_mus_events(s))
                return false;
    for (int i = 0; i < s->nt && !s->mus; i++) {
        struct sy_track *t = &s->t[i];
        while (!t->over && t->at == s->tick) {
            if (t->p >= t->end) {
                t->over = true;
                break;
            }
            sy_midi_event(s, t);
            if (!t->over)
                t->at += sy_var(&t->p, t->end);
        }
        any |= !t->over;
    }
    s->tick++;
    return s->mus || any;
}

/* ---- sound: n frames added to left and right, about 16 bits ---- */
static void sy_voices(struct synth *s, int32_t *out, int n)
{
    for (int i = 0; i < SY_VOICES; i++) {
        struct sy_voice *v = &s->v[i];
        if (!v->op[1].state)
            continue;
        int pan = s->ch[v->chan].pan, l = pan > 64 ? 128 - pan * 3 / 4 + 48 : 128, r = pan < 64 ? 32 + pan * 3 / 2 : 128;
        uint32_t chip = s->chip, part = s->chip_part, lfo = s->lfo;
        struct sy_op *m = &v->op[0], *c = &v->op[1];
        for (int k = 0; k < n; k++) {
            for (part += SY_CHIP; part >= SY_RATE; part -= SY_RATE) {
                chip++;
                sy_envelope(m, chip);
                sy_envelope(c, chip);
            }
            lfo++;
            int trem = (int)(lfo / (SY_RATE / 48) % 13), vib = (int)(lfo / (SY_RATE / 49) % 8);
            trem = (trem > 6 ? 13 - trem : trem) * 5 / 6;
            vib = vib < 4 ? (vib == 2 ? 2 : vib & 1) : -(vib == 6 ? 2 : vib & 1);
            m->phase += m->def[0] & 0x40 ? m->step + (uint32_t)((int32_t)(m->step >> 9) * vib) : m->step;
            c->phase += c->def[0] & 0x40 ? c->step + (uint32_t)((int32_t)(c->step >> 9) * vib) : c->step;
            int fb = v->feedback ? (m->out + m->before) >> (9 - v->feedback) : 0;
            m->before = m->out;
            m->out = m->state ? sy_wave((int)(m->phase >> 22) + fb, m->env + m->loss + (m->def[0] & 0x80 ? trem : 0), m->def[3] & 3) : 0;
            int o = c->state ? sy_wave((int)(c->phase >> 22) + (v->additive ? 0 : m->out), c->env + c->loss + (c->def[0] & 0x80 ? trem : 0), c->def[3] & 3) : 0;
            if (v->additive)
                o += m->out;
            out[k * 2] += o * l >> 7;
            out[k * 2 + 1] += o * r >> 7;
        }
    }
    uint64_t whole = (uint64_t)s->chip_part + (uint64_t)n * SY_CHIP;
    s->chip += (uint32_t)(whole / SY_RATE);
    s->chip_part = (uint32_t)(whole % SY_RATE);
    s->lfo += (uint32_t)n;
}
static void sy_render(struct synth *s, int32_t *out, int n)
{
    while (n > 0) {
        int idle = 0;
        while (s->playing && !s->left) {
            if (!sy_tick(s)) {
                for (int i = 0; i < 16; i++)
                    s->ch[i].pedal = false, sy_off(s, i, -1);
                if (!s->loop || !sy_rewind(s) || ++idle > 2) {  /* (a piece with nothing in it would go round for ever) */
                    s->playing = false;
                    break;
                }
                continue;
            }
            uint64_t t = (uint64_t)s->tempo * SY_RATE + s->part, per = (uint64_t)s->division * 1000000;
            s->left = (uint32_t)(t / per);
            s->part = (uint32_t)(t % per);
        }
        int k = s->playing && s->left < (uint32_t)n ? (int)s->left : n;
        sy_voices(s, out, k);
        out += k * 2, n -= k;
        if (s->playing)
            s->left -= (uint32_t)k;
    }
}
