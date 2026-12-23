#pragma once
/*
 * Oompah's players (0.99; original code): a small synthesiser in whole
 * numbers. Waves with their corners rounded off so that high notes do not
 * whistle, plucked strings, bells made by one wave bending another, a
 * filter that opens and shuts, drums made from sines and noise, an echo.
 */
enum { SY_VOICES = 28, SY_CTRL = 32, SY_STRING = 2048, SY_ECHO = 65536, SY_MARKS = 64 };
enum { W_SQUARE, W_SAW, W_TRI, W_SINE, W_BELL, W_ORGAN, W_WIDE, W_PLUCK };
struct sy_inst {
    const char *name, *word;
    uint8_t wave, width;                /* of a square, of 256 */
    int8_t octave;
    uint8_t vibrato;                    /* depth, 1/256 of a half-step */
    uint16_t attack, decay, sustain, release;   /* milliseconds, and a level of 256 */
    uint16_t cut, open, shut;           /* the filter: this many times the note (16ths), how much further it opens (16ths), and for how long; 0: none */
    uint16_t ratio, bend, bent;         /* W_BELL: the other wave's pitch (256ths), how much, how long */
    uint16_t gain;                      /* of 256 */
};
static const struct sy_inst sy_insts[] = {
    { "Square Lead", "square", W_SQUARE, 128, 0, 40, 4, 500, 170, 90, 0, 0, 0, 0, 0, 0, 150 },
    { "Thin Lead", "thin", W_SQUARE, 34, 0, 50, 4, 700, 180, 90, 0, 0, 0, 0, 0, 0, 200 },
    { "Rubber Bass", "rubber", W_SAW, 0, 0, 0, 3, 600, 150, 60, 24, 180, 260, 0, 0, 0, 300 },
    { "Chip Bass", "chip", W_TRI, 0, 0, 0, 2, 900, 220, 40, 0, 0, 0, 0, 0, 0, 180 },
    { "Saw Lead", "saw", W_SAW, 0, 0, 45, 6, 700, 180, 120, 60, 160, 500, 0, 0, 0, 190 },
    { "Pluck", "pluck", W_PLUCK, 0, 0, 0, 1, 0, 256, 160, 0, 0, 0, 0, 0, 0, 330 },
    { "Flute", "flute", W_TRI, 0, 0, 70, 50, 400, 210, 140, 0, 0, 0, 0, 0, 0, 180 },
    { "Bell", "bell", W_BELL, 0, 0, 0, 1, 2600, 0, 900, 0, 0, 0, 896, 330, 1400, 240 },
    { "Warm Strings", "strings", W_WIDE, 0, 0, 20, 160, 900, 210, 420, 40, 60, 900, 0, 0, 0, 170 },
    { "Electric Piano", "piano", W_BELL, 0, 0, 0, 2, 1700, 40, 260, 0, 0, 0, 256, 300, 600, 260 },
    { "Organ", "organ", W_ORGAN, 0, 0, 30, 6, 100, 256, 60, 0, 0, 0, 0, 0, 0, 170 },
    { "Brass Band", "brass", W_WIDE, 0, 0, 30, 40, 500, 200, 130, 24, 110, 420, 0, 0, 0, 280 },
    { "Tuba", "tuba", W_SAW, 0, 0, 0, 24, 500, 190, 90, 26, 60, 220, 0, 0, 0, 240 },
    { "Music Box", "box", W_BELL, 0, 1, 0, 1, 900, 0, 500, 0, 0, 0, 1024, 160, 200, 230 },
};
enum { SY_INSTS = sizeof sy_insts / sizeof *sy_insts };
static const char *tn_voice_word(int i) { return sy_insts[i].word; }
static int tn_voices(void) { return SY_INSTS; }

struct sy_voice {
    bool on, held;
    uint8_t track, inst, pitch;
    int left;                           /* steps before it is let go; -1: until told */
    uint32_t age, ph[3], inc, inc2;
    int32_t env, filter_env, bend_env, low, band;
    int stage;                          /* 0 rising, 1 after */
    int wr, len8, damp, last;           /* a string's */
    int vib;
};
struct sy_drum { int t, vel; uint32_t ph[6]; int32_t low, band, env; };
struct sy {
    int rate;
    struct sy_voice v[SY_VOICES];
    struct sy_drum d[TN_DRUMS];
    uint32_t age, frames, noise;
    bool playing, over;                 /* over: the song has ended by itself */
    int slot, step, only;               /* only: the part that is played again and again, or -1 */
    bool again;                         /* the whole song goes round */
    int64_t wait;                       /* samples (16.16) before the next step */
    int echo_at;
    int32_t echo_low;
    int peak[TN_TRACKS + 1];            /* how loud each has just been, for show */
    struct { uint32_t frame; int16_t slot, step; } mark[SY_MARKS];      /* when the last steps began */
    int nmark;
};
static int16_t sy_strings[SY_VOICES][SY_STRING], sy_echoes[SY_ECHO], sy_sine[1025];

static int sy_sin(uint32_t ph)          /* of 16384 */
{
    int i = (int)(ph >> 22), f = (int)(ph >> 14 & 255);
    return sy_sine[i] + (((sy_sine[i + 1] - sy_sine[i]) * f) >> 8);
}
static uint32_t sy_inc(const struct sy *s, int pitch, int bent)         /* a turn is 2^32; bent: 1/256 half-steps */
{
    static const uint32_t top[13] = { 274334289, 290647054, 307929828, 326240288, 345639545, 366192342, 387967272, 411037006, 435478539, 461373440, 488808132, 517874176, 548668578 };
    int p = pitch * 256 + bent, o = p >> 8, k = o % 12, f = p & 255;    /* the notes from 108 up, in 1/65536 Hz */
    uint32_t hz = top[k] + (uint32_t)((uint64_t)(top[k + 1] - top[k]) * (uint32_t)f >> 8);
    uint64_t inc = ((uint64_t)hz << 16) / (uint32_t)s->rate;
    int down = 9 - o / 12;
    return (uint32_t)(down >= 0 ? inc >> down : inc << -down);
}
static int32_t sy_fall(const struct sy *s, int ms) { return (int32_t)MIN((int64_t)(1 << 24) * 6900 / MAX((int64_t)ms * s->rate, 1), 1 << 24); }  /* a thousandth is left after ms */
static int sy_noise(struct sy *s)       /* +-16384 */
{
    s->noise ^= s->noise << 13, s->noise ^= s->noise >> 17, s->noise ^= s->noise << 5;
    return (int)(s->noise & 32767) - 16384;
}
static void sy_quiet(struct sy *s)      /* everything stops dead */
{
    memset(s->v, 0, sizeof s->v);
    for (int i = 0; i < TN_DRUMS; i++)
        s->d[i].t = -1;
    memset(sy_echoes, 0, sizeof sy_echoes);
    s->echo_low = 0;
}
static void sy_init(struct sy *s, int rate)
{
    int64_t c = 1 << 30, d = 0;         /* a turn in 1024 steps */
    for (int i = 0; i <= 1024; i++) {
        int64_t e = (c * 1073721611 - d * 6588356) >> 30, f = (c * 6588356 + d * 1073721611) >> 30;
        sy_sine[i] = (int16_t)((d + (1 << 15)) >> 16);
        c = e, d = f;
    }
    memset(s, 0, sizeof *s);
    s->rate = rate, s->noise = 0x1234567, s->only = -1;
    sy_quiet(s);
}
static void sy_note(struct sy *s, int track, int inst, int pitch, int steps)
{
    struct sy_voice *v = &s->v[0];
    for (int i = 0; i < SY_VOICES; i++) {       /* a free one; or the oldest let go; or the oldest */
        struct sy_voice *w = &s->v[i];
        if (!w->on) {
            v = w;
            break;
        }
        if (w->held < v->held || (w->held == v->held && w->age < v->age))
            v = w;
    }
    const struct sy_inst *in = &sy_insts[inst];
    memset(v, 0, sizeof *v);
    v->on = v->held = true;
    v->track = (uint8_t)track, v->inst = (uint8_t)inst, v->pitch = (uint8_t)MIN(MAX(pitch + 12 * in->octave, 0), 119);
    v->left = steps;
    v->age = ++s->age;
    v->inc = sy_inc(s, v->pitch, 0);
    v->filter_env = v->bend_env = 1 << 24;
    v->ph[1] = in->wave == W_BELL ? 0 : 0x55555555, v->ph[2] = 0xaaaaaaaa;     /* a bell's both begin at nothing, or it would lean to one side */
    if (in->wave == W_PLUCK) {
        int16_t *q = sy_strings[v - s->v];
        v->len8 = (int)MIN(((uint64_t)1 << 40) / v->inc - 128, (SY_STRING - 4) * 256);         /* the filter in the loop is half a sample long */
        v->len8 = MAX(v->len8, 512);
        int n = v->len8 / 256 + 2, soft = 0;
        for (int i = 0; i < SY_STRING; i++) {
            soft += (sy_noise(s) - soft) / 2;
            q[i] = (int16_t)(i < n ? soft : 0);
        }
        v->wr = n;
    }
}
static void sy_hit(struct sy *s, int drum, int stroke)
{
    struct sy_drum *d = &s->d[drum];
    memset(d, 0, sizeof *d);
    d->vel = stroke == TN_LOUD ? 256 : 130;
    d->env = 1 << 24;
    if (drum == 5)
        s->d[4].t = -1;                 /* a shut hat stops an open one */
}
static void sy_let_go(struct sy *s)
{
    for (int i = 0; i < SY_VOICES; i++)
        s->v[i].held = false;
}
static void sy_play(struct sy *s, int slot, int only, bool again)
{
    sy_let_go(s);
    s->playing = true, s->over = false;
    s->slot = slot, s->step = -1, s->only = only, s->again = again;
    s->wait = 0;
}
static void sy_stop(struct sy *s) { s->playing = false, sy_let_go(s); }

static void sy_step(struct sy *s, const struct tune *t)         /* the next sixteenth begins */
{
    for (int i = 0; i < SY_VOICES; i++)
        if (s->v[i].on && s->v[i].left > 0 && !--s->v[i].left)
            s->v[i].held = false;
    if (++s->step >= TN_STEPS) {
        s->step = 0;
        if (s->only < 0)
            s->slot++;
    }
    if (s->only < 0 && s->slot >= t->norder) {
        if (!s->again) {
            s->over = true;
            sy_stop(s);
            return;
        }
        s->slot = 0;
    }
    const struct tn_part *p = &t->part[s->only >= 0 ? s->only : t->order[s->slot]];
    for (int k = 0; k < TN_TRACKS; k++)
        for (int i = 0; i < p->count[k]; i++)
            if (p->n[k][i].at == s->step && !t->track[k].mute)
                sy_note(s, k, t->track[k].inst, p->n[k][i].pitch, p->n[k][i].len);
    for (int d = 0; d < TN_DRUMS; d++)
        if (p->drum[d][s->step] && !t->drum_mute)
            sy_hit(s, d, p->drum[d][s->step]);
    s->mark[s->nmark % SY_MARKS].frame = s->frames;
    s->mark[s->nmark % SY_MARKS].slot = (int16_t)s->slot;
    s->mark[s->nmark % SY_MARKS].step = (int16_t)s->step;
    s->nmark++;
    int64_t len = ((int64_t)s->rate * 15 << 16) / t->tempo, by = len * t->swing / 300;
    s->wait += s->step & 1 ? len - by : len + by;
}

/* What to add where a wave jumps, so that it doesn't jump quite so suddenly. */
static int sy_round(uint32_t ph, uint32_t inc)
{
    if (ph < inc) {
        int x = (int)(((uint64_t)ph << 14) / inc);
        return x + x - (x * x >> 14) - 16384;
    }
    if (ph > (uint32_t)-inc) {
        int x = (int)(((uint64_t)(uint32_t)-ph << 14) / inc);
        return 16384 - x - x + (x * x >> 14);
    }
    return 0;
}
static int sy_saw(uint32_t ph, uint32_t inc) { return (int)(ph >> 17) - 16384 - sy_round(ph, inc); }

static void sy_voice_run(struct sy *s, struct sy_voice *v, int32_t *out, int n)         /* adds n samples, +-16384 or so */
{
    const struct sy_inst *in = &sy_insts[v->inst];
    int16_t *q = sy_strings[v - s->v];
    if (in->vibrato) {
        v->vib += n;
        int since = v->vib - s->rate / 4;       /* it comes in after a little */
        if (since > 0)
            v->inc = sy_inc(s, v->pitch, sy_sin((uint32_t)((uint64_t)since * 5600 / (uint32_t)s->rate * 4294967u)) * (in->vibrato * MIN(since, s->rate / 2) / (s->rate / 2)) >> 14);
    }
    int32_t up = (int32_t)MIN((int64_t)(1 << 24) * 1000 / (in->attack * s->rate), 1 << 24), fall = sy_fall(s, in->decay), rel = sy_fall(s, in->release);
    int32_t hold = in->sustain << 16, f = 0;
    if (in->cut) {                      /* 2 pi times the cut-off, as a part of the rate */
        v->filter_env -= (int32_t)((int64_t)v->filter_env * sy_fall(s, in->shut) >> 24) * n;
        v->filter_env = MAX(v->filter_env, 0);
        int64_t at = (int64_t)v->inc * (in->cut + ((int64_t)in->open * v->filter_env >> 24)) >> 4;
        f = (int32_t)MIN(at * 411775 >> 33, 38000);     /* 2 pi in 16.16; of 65536 */
    }
    uint32_t inc2 = in->wave == W_BELL ? (uint32_t)((uint64_t)v->inc * in->ratio >> 8) : 0, a = v->inc + (v->inc >> 8), b = v->inc - (v->inc >> 8);
    int bend = 0;
    if (in->wave == W_BELL) {
        v->bend_env -= (int32_t)((int64_t)v->bend_env * MIN(sy_fall(s, in->bent) * (int64_t)n, 1 << 24) >> 24);
        bend = (int)((int64_t)in->bend * v->bend_env >> 24);
        if (v->pitch > 72)
            bend = bend * 72 / v->pitch * 72 / v->pitch;
    }
    for (int i = 0; i < n; i++) {
        int x;
        uint32_t ph = v->ph[0];
        switch (in->wave) {
        case W_SQUARE: {
            uint32_t w = (uint32_t)in->width << 24, other = ph - w;
            x = (ph < w ? 16384 : -16384) + sy_round(ph, v->inc) - sy_round(other, v->inc);
            x = x * 3 / 4 + (128 - in->width) * 96;
            break;
        }
        case W_SAW: x = sy_saw(ph, v->inc); break;
        case W_TRI:
            x = (int)(ph >> 16);
            x = x < 32768 ? x - 16384 : 49151 - x;
            break;
        case W_BELL:
            x = sy_sin(ph + (uint32_t)(sy_sin(v->ph[1]) * bend) * 512u);
            v->ph[1] += inc2;
            break;
        case W_ORGAN: x = (sy_sin(ph) * 5 + sy_sin(ph * 2) * 4 + sy_sin(ph * 3) * 2 + sy_sin(ph * 4) * 2 + sy_sin(ph * 8)) / 11; break;
        case W_WIDE:
            x = (sy_saw(ph, v->inc) + sy_saw(v->ph[1], a) + sy_saw(v->ph[2], b)) / 2;
            v->ph[1] += a, v->ph[2] += b;
            break;
        case W_PLUCK: {
            int back = v->len8, i0 = v->wr - (back >> 8), fr = back & 255;
            int y = (q[i0 & (SY_STRING - 1)] * (256 - fr) + q[(i0 - 1) & (SY_STRING - 1)] * fr) >> 8;
            x = y;
            q[v->wr & (SY_STRING - 1)] = (int16_t)(((y + v->last) / 2 * (v->held ? 4090 : 4040)) >> 12);
            v->last = y;
            v->wr = (v->wr + 1) & (SY_STRING * 2 - 1);
            break;
        }
        default: x = sy_sin(ph);
        }
        v->ph[0] += v->inc;
        if (f) {
            v->low += (int32_t)((int64_t)f * v->band >> 16);
            int high = x - v->low - v->band * 3 / 4;
            v->band += (int32_t)((int64_t)f * high >> 16);
            x = v->low;
        }
        if (!v->held)
            v->env -= (int32_t)((int64_t)v->env * rel >> 24);
        else if (!v->stage)
            v->env += up, v->stage = v->env >= 1 << 24, v->env = MIN(v->env, 1 << 24);
        else
            v->env -= (int32_t)((int64_t)(v->env - hold) * fall >> 24);
        out[i] += (int32_t)((int64_t)x * (v->env >> 8) >> 16) * in->gain >> 8;
    }
    if ((!v->held || (v->stage && !hold)) && v->env < 1 << 14)
        v->on = false;
}

static void sy_drum_run(struct sy *s, int k, int32_t *out, int n)
{
    static const struct { uint16_t ms; } kit[TN_DRUMS] = { { 260 }, { 380 }, { 480 }, { 260 }, { 520 }, { 90 }, { 260 }, { 420 } };
    static const uint16_t metal[6] = { 2050, 3069, 3710, 5230, 5405, 8210 };
    struct sy_drum *d = &s->d[k];
    int32_t fall = sy_fall(s, kit[k].ms);
    uint32_t hz = 4294967296ull / (uint32_t)s->rate;
    int ms = d->t * 1000 / s->rate;
    for (int i = 0; i < n; i++, d->t++) {
        int x = 0, env = d->env >> 12;          /* of 4096 */
        if (k == 7 || k == 1 || k == 2) {       /* a skin: a falling tone, and the knock of the stick */
            int f = k == 7 ? 47 : k == 1 ? 150 : 95, more = k == 7 ? 190 : k == 1 ? 90 : 60, quick = MAX(256 - d->t * 256 * 24 / s->rate, 0);
            f += more * quick / 256 * quick / 256;
            d->ph[0] += hz * (uint32_t)f;
            x = sy_sin(d->ph[0]) * (k == 7 ? 7 : 4) / 4;
            if (d->t < s->rate / 400)
                x += sy_noise(s) / 3;
        } else if (k == 6) {                    /* a snare: two tones, and wires */
            int z = sy_noise(s);
            d->ph[0] += hz * 182, d->ph[1] += hz * 334;
            d->low += (z - d->low) / 4;
            x = (z - d->low) * 3 / 4 + (ms < 90 ? (sy_sin(d->ph[0]) + sy_sin(d->ph[1]) / 2) * (90 - ms) / 90 : 0);
        } else if (k == 3) {                    /* hands: a few bursts close together */
            int z = sy_noise(s), in_burst = ms < 30 ? 256 - ms % 10 * 22 : 256;
            d->low += (int32_t)((int64_t)9500 * d->band >> 16);
            d->band += (int32_t)((int64_t)9500 * (z - d->low - d->band / 2) >> 16);
            x = d->band * 3 / 2 * in_burst / 256;
        } else if (k == 0) {
            d->ph[0] += hz * 562, d->ph[1] += hz * 845;
            int z = (d->ph[0] >> 31 ? 8000 : -8000) + (d->ph[1] >> 31 ? 8000 : -8000);
            d->low += (int32_t)((int64_t)7000 * d->band >> 16);
            d->band += (int32_t)((int64_t)7000 * (z - d->low - d->band / 2) >> 16);
            x = d->band * 3 / 4;
        } else {                                /* metal: six squares that don't agree, and only the top of them */
            int z = sy_noise(s) / 3;
            for (int j = 0; j < 6; j++)
                d->ph[j] += hz * metal[j], z += d->ph[j] >> 31 ? 2600 : -2600;
            d->low += (z - d->low) * 5 / 8;
            int h = z - d->low;
            d->band += (h - d->band) * 5 / 8;
            x = (h - d->band) * 3;
        }
        out[i] += (x * env >> 12) * d->vel >> 8;
        d->env -= (int32_t)((int64_t)d->env * fall >> 24);
    }
    if (d->t > s->rate / 1000 * kit[k].ms * 2)
        d->t = -1;
}
/* n frames, left and right, into `out`; the tune may be changed between calls. */
static void sy_render(struct sy *s, const struct tune *t, int16_t *out, int n)
{
    static int32_t lane[TN_TRACKS + 1][SY_CTRL];
    int gap = MIN((int)((int64_t)s->rate * 45 / t->tempo), SY_ECHO - 1);        /* three sixteenths */
    for (int done = 0; done < n;) {
        int k = MIN(n - done, SY_CTRL);
        if (s->playing) {
            while (s->playing && s->wait < 1 << 16)
                sy_step(s, t);
            if (s->playing)
                k = MIN(k, (int)(s->wait >> 16)), s->wait -= (int64_t)k << 16;
        }
        memset(lane, 0, sizeof lane);
        for (int i = 0; i < SY_VOICES; i++)
            if (s->v[i].on)
                sy_voice_run(s, &s->v[i], lane[s->v[i].track], k);
        for (int i = 0; i < TN_DRUMS; i++)
            if (s->d[i].t >= 0)
                sy_drum_run(s, i, lane[TN_TRACKS], k);
        for (int i = 0; i < k; i++) {
            int l = 0, r = 0, send = 0;
            for (int j = 0; j <= TN_TRACKS; j++) {
                int vol = j < TN_TRACKS ? t->track[j].vol : t->drum_vol, pan = j < TN_TRACKS ? t->track[j].pan : 128;
                int x = lane[j][i] * vol / 256;
                if (ABS(x) > s->peak[j])
                    s->peak[j] = ABS(x);
                l += x * MIN(256 - pan, 128) / 160, r += x * MIN(pan, 128) / 160;
                if (j < TN_TRACKS)
                    send += x * t->track[j].echo / 256;
            }
            int back = sy_echoes[(s->echo_at - gap) & (SY_ECHO - 1)], back2 = sy_echoes[(s->echo_at - gap * 2) & (SY_ECHO - 1)];
            s->echo_low += (back - s->echo_low) / 2;
            int put = send * 3 / 4 + s->echo_low * 2 / 5;
            sy_echoes[s->echo_at] = (int16_t)MIN(MAX(put, -32767), 32767);
            s->echo_at = (s->echo_at + 1) & (SY_ECHO - 1);
            l += back * 3 / 4 + back2 / 8, r += back / 2 + back2 / 2;
            for (int side = 0; side < 2; side++) {      /* loud things are pressed down, not cut off */
                int x = side ? r : l, a = ABS(x);
                if (a > 20000)
                    a = 20000 + (int)((int64_t)(a - 20000) * 12000 / (a - 20000 + 12000));
                *out++ = (int16_t)(x < 0 ? -a : a);
            }
        }
        done += k;
        s->frames += (uint32_t)k;
    }
}
