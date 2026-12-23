#pragma once
/*
 * Oompah's tunes (0.99; original code; docs/OOMPAH.md), knowing nothing of
 * the Toolbox: up to twelve parts, each two bars of notes for four players
 * and a drum kit, and the order they are played in. A tune is saved as
 * plain words, a line a thing. tests/host/test_oompah.c runs this.
 */
enum { TN_TRACKS = 4, TN_STEPS = 32, TN_PARTS = 12, TN_ORDER = 32, TN_NOTES = 96, TN_DRUMS = 8, TN_LOW = 24, TN_HIGH = 107 };
enum { TN_SOFT = 1, TN_LOUD = 2 };      /* a drum's stroke */
struct tn_note { uint8_t at, len, pitch; };             /* in sixteenths; pitch as in MIDI: 60 is middle C */
struct tn_part { struct tn_note n[TN_TRACKS][TN_NOTES]; uint8_t count[TN_TRACKS], drum[TN_DRUMS][TN_STEPS]; };
struct tune {
    uint8_t tempo, swing, key, scale;                   /* beats a minute; 0 to 100; 0 is C; one of tn_scales */
    uint8_t norder, order[TN_ORDER];
    struct { uint8_t inst, vol, pan, echo, mute; } track[TN_TRACKS];
    uint8_t drum_vol, drum_mute;
    struct tn_part part[TN_PARTS];
};
static const char *const tn_drums[TN_DRUMS] = { "Cowbell", "High tom", "Low tom", "Clap", "Open hat", "Hat", "Snare", "Kick" };
static const char *const tn_drum_words[TN_DRUMS] = { "bell", "hitom", "lotom", "clap", "open", "hat", "snare", "kick" };
static const char *const tn_keys[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
enum { TN_ALL, TN_MAJOR, TN_MINOR, TN_FIVE, TN_BLUES, TN_SCALES };
static const char *const tn_scales[TN_SCALES] = { "Every note", "Major", "Minor", "Five notes", "Blues" };
static const uint16_t tn_in[TN_SCALES] = { 0xfff, 0xab5, 0x5ad, 0x295, 0x4e9 };        /* a bit for each half-step up from the key */

static bool tn_fits(const struct tune *t, int pitch) { return tn_in[t->scale] >> ((pitch - t->key + 120) % 12) & 1; }
static void tn_new(struct tune *t)
{
    memset(t, 0, sizeof *t);
    t->tempo = 116, t->scale = TN_MAJOR, t->norder = 1, t->drum_vol = 200;
    static const uint8_t inst[TN_TRACKS] = { 0, 5, 8, 2 }, vol[TN_TRACKS] = { 190, 160, 140, 210 }, pan[TN_TRACKS] = { 128, 90, 168, 128 }, echo[TN_TRACKS] = { 60, 70, 30, 0 };
    for (int i = 0; i < TN_TRACKS; i++)
        t->track[i].inst = inst[i], t->track[i].vol = vol[i], t->track[i].pan = pan[i], t->track[i].echo = echo[i];
}
static int tn_at(const struct tn_part *p, int track, int step, int pitch)       /* the note there, or -1 */
{
    for (int i = 0; i < p->count[track]; i++) {
        const struct tn_note *n = &p->n[track][i];
        if (n->pitch == pitch && step >= n->at && step < n->at + n->len)
            return i;
    }
    return -1;
}
static void tn_drop(struct tn_part *p, int track, int i)
{
    p->n[track][i] = p->n[track][--p->count[track]];
}
/* Puts a note in, taking out or shortening those of its pitch that are in the way; its place, or -1: too many. */
static int tn_put(struct tn_part *p, int track, int at, int len, int pitch)
{
    if (at < 0 || at >= TN_STEPS || pitch < TN_LOW || pitch > TN_HIGH)
        return -1;
    len = MIN(MAX(len, 1), TN_STEPS - at);
    for (int i = p->count[track] - 1; i >= 0; i--) {
        struct tn_note *n = &p->n[track][i];
        if (n->pitch != pitch || n->at >= at + len || n->at + n->len <= at)
            continue;
        if (n->at < at)
            n->len = (uint8_t)(at - n->at);
        else
            tn_drop(p, track, i);
    }
    if (p->count[track] >= TN_NOTES)
        return -1;
    p->n[track][p->count[track]] = (struct tn_note){ (uint8_t)at, (uint8_t)len, (uint8_t)pitch };
    return p->count[track]++;
}
static bool tn_empty(const struct tn_part *p)
{
    for (int i = 0; i < TN_TRACKS; i++)
        if (p->count[i])
            return false;
    for (int i = 0; i < TN_DRUMS * TN_STEPS; i++)
        if (p->drum[i / TN_STEPS][i % TN_STEPS])
            return false;
    return true;
}
/* The part's players (or one, or -1: all) up or down; false, and nothing changed: it would go off the end. */
static bool tn_shift(struct tn_part *p, int track, int by)
{
    for (int k = 0; k < TN_TRACKS; k++)
        for (int i = 0; (track < 0 || k == track) && i < p->count[k]; i++)
            if (p->n[k][i].pitch + by < TN_LOW || p->n[k][i].pitch + by > TN_HIGH)
                return false;
    for (int k = 0; k < TN_TRACKS; k++)
        for (int i = 0; (track < 0 || k == track) && i < p->count[k]; i++)
            p->n[k][i].pitch = (uint8_t)(p->n[k][i].pitch + by);
    return true;
}

/* ---- made up by the computer ---- */
static uint32_t tn_seed = 1;
static int tn_rand(int n)
{
    tn_seed ^= tn_seed << 13, tn_seed ^= tn_seed >> 17, tn_seed ^= tn_seed << 5;
    return (int)(tn_seed % (uint32_t)n);
}
static void tn_make_drums(struct tn_part *p)
{
    static const char *const kicks[] = { "x...x...x...x...", "x.....x.x.......", "x..x..x...x.....", "x.......x.x....." };
    static const char *const snares[] = { "....x.......x...", "....x.......x..x", "....x..x....x..." };
    int k = tn_rand(4), s = tn_rand(3), h = tn_rand(3), clap = tn_rand(3) == 0;
    memset(p->drum, 0, sizeof p->drum);
    for (int i = 0; i < TN_STEPS; i++) {
        int b = i % 16;
        p->drum[7][i] = kicks[k][b] == 'x' ? TN_LOUD : 0;
        p->drum[6][i] = snares[s][b] == 'x' ? (b % 8 == 4 ? TN_LOUD : TN_SOFT) : 0;
        p->drum[3][i] = clap && b % 8 == 4 ? TN_LOUD : 0;
        p->drum[5][i] = h == 0 ? (b % 4 == 2 ? TN_LOUD : 0) : h == 1 ? (b % 2 ? 0 : b % 4 ? TN_SOFT : TN_LOUD) : b % 4 == 2 ? TN_LOUD : TN_SOFT;
        if (b == 14 && tn_rand(2))
            p->drum[4][i] = TN_SOFT, p->drum[5][i] = 0;
        if (i >= 28 && tn_rand(2))      /* a turn at the end */
            p->drum[i < 30 ? 1 : 2][i] = TN_LOUD;
    }
}
static int tn_degree(const struct tune *t, int octave, int d)   /* the d-th note of the key up from C `octave` */
{
    static const uint8_t major[7] = { 0, 2, 4, 5, 7, 9, 11 }, minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    while (d < 0)
        d += 7, octave--;
    int p = 12 * (octave + 1 + d / 7) + t->key + (t->scale == TN_MINOR || t->scale == TN_BLUES ? minor : major)[d % 7];
    return MIN(MAX(p, TN_LOW), TN_HIGH);
}
static void tn_make_tune(struct tune *t, struct tn_part *p)     /* chords, a bass under them and a tune over them */
{
    static const int8_t roots[][4] = { { 0, 4, 5, 3 }, { 0, 5, 3, 4 }, { 0, 3, 4, 0 }, { 5, 3, 0, 4 }, { 0, 2, 3, 4 } };
    static const uint8_t beats[][5] = { { 0, 2, 4, 6, 99 }, { 0, 3, 6, 99 }, { 0, 4, 99 }, { 0, 2, 3, 4, 99 }, { 0, 4, 6, 99 } };
    const int8_t *r = roots[tn_rand(5)];
    int d = 7 + tn_rand(5), bass = tn_rand(3);
    memset(p->count, 0, sizeof p->count);
    for (int c = 0; c < 4; c++) {
        int at = c * 8, root = r[c];
        for (int k = 0; k < 3; k++)
            tn_put(p, 2, at, 8, tn_degree(t, 3, root + 2 * k));
        for (int k = 0; k < 8; k += 2)
            if (bass == 0 || (bass == 1 && k % 4 == 0) || (bass == 2 && k != 2))
                tn_put(p, 3, at + k, bass == 1 ? 3 : 2, tn_degree(t, 2, root + (bass == 0 && k == 6 ? 4 : bass == 1 && k == 4 ? 4 : 0)));
        const uint8_t *b = beats[tn_rand(5)];
        for (int k = 0; b[k] < 99; k++) {
            int next = MIN(b[k + 1], 8);
            if (b[k] % 4 == 0) {        /* on the beat: the chord's own notes, whichever is near */
                int best = d, far = 99;
                for (int o = 0; o < 21; o++)
                    if ((o % 7 == root % 7 || o % 7 == (root + 2) % 7 || o % 7 == (root + 4) % 7) && ABS(o - d) < far && (o != d || !tn_rand(3)))
                        best = o, far = ABS(o - d);
                d = best;
            } else {
                d += tn_rand(2) ? 1 : -1;
            }
            d = MIN(MAX(d, 4), 13);
            tn_put(p, 0, at + b[k], next - b[k], tn_degree(t, 4, d));
        }
    }
}

/* ---- files ---- */
static const char *tn_voice_word(int inst);     /* synth.h's */
static int tn_voices(void);
struct tn_out { char *s; int n, cap; };
static void tn_say(struct tn_out *o, const char *s)
{
    for (; *s; s++, o->n++)
        if (o->n < o->cap)
            o->s[o->n] = *s;
}
static void tn_num(struct tn_out *o, int v)
{
    char t[12];
    int k = sizeof t - 1;
    t[k] = 0;
    do
        t[--k] = (char)('0' + v % 10);
    while (v /= 10);
    tn_say(o, " ");
    tn_say(o, t + k);
}
static int tn_write(const struct tune *t, char *s, int cap)     /* its length, or -1 */
{
    struct tn_out o = { s, 0, cap };
    char w[2] = "A";
    tn_say(&o, "Oompah tune 1\ntempo"), tn_num(&o, t->tempo), tn_say(&o, "\nswing"), tn_num(&o, t->swing);
    tn_say(&o, "\nkey"), tn_num(&o, t->key), tn_num(&o, t->scale);
    for (int i = 0; i < TN_TRACKS; i++) {
        tn_say(&o, "\nplayer"), tn_num(&o, i), tn_say(&o, " "), tn_say(&o, tn_voice_word(t->track[i].inst));
        tn_num(&o, t->track[i].vol), tn_num(&o, t->track[i].pan), tn_num(&o, t->track[i].echo), tn_num(&o, t->track[i].mute);
    }
    tn_say(&o, "\ndrums"), tn_num(&o, t->drum_vol), tn_num(&o, t->drum_mute), tn_say(&o, "\norder ");
    for (int i = 0; i < t->norder; i++)
        w[0] = (char)('A' + t->order[i]), tn_say(&o, w);
    for (int k = 0; k < TN_PARTS; k++) {
        const struct tn_part *p = &t->part[k];
        if (tn_empty(p))
            continue;
        w[0] = (char)('A' + k);
        tn_say(&o, "\npart "), tn_say(&o, w);
        for (int i = 0; i < TN_TRACKS; i++)
            for (int n = 0; n < p->count[i]; n++) {
                tn_say(&o, n % 8 ? " " : "\nnotes");
                if (n % 8 == 0)
                    tn_num(&o, i);
                tn_num(&o, p->n[i][n].at), tn_num(&o, p->n[i][n].len), tn_num(&o, p->n[i][n].pitch);
            }
        for (int d = 0; d < TN_DRUMS; d++) {
            char row[TN_STEPS + 1];
            bool any = false;
            for (int i = 0; i < TN_STEPS; i++)
                row[i] = ".xX"[p->drum[d][i]], any |= p->drum[d][i] != 0;
            row[TN_STEPS] = 0;
            if (any)
                tn_say(&o, "\nbeat "), tn_say(&o, tn_drum_words[d]), tn_say(&o, " "), tn_say(&o, row);
        }
    }
    tn_say(&o, "\n");
    return o.n > cap ? -1 : o.n;
}
struct tn_in { const char *s, *end; char w[40]; };
static bool tn_word(struct tn_in *in)   /* the line's next */
{
    int k = 0;
    while (in->s < in->end && (*in->s == ' ' || *in->s == '\t'))
        in->s++;
    while (in->s < in->end && (uint8_t)*in->s > ' ') {
        if (k < (int)sizeof in->w - 1)
            in->w[k++] = *in->s;
        in->s++;
    }
    in->w[k] = 0;
    return k > 0;
}
static bool tn_int(struct tn_in *in, int lo, int hi, int *v)
{
    if (!tn_word(in))
        return false;
    int n = 0;
    for (const char *c = in->w; *c; c++) {
        if (*c < '0' || *c > '9')
            return false;
        n = n < 100000 ? n * 10 + *c - '0' : n;
    }
    *v = MIN(MAX(n, lo), hi);
    return true;
}
static bool tn_read(struct tune *t, const char *s, int n)       /* false: not one of ours, and t is a new tune */
{
    struct tn_in in = { s, s + n, "" };
    struct tn_part *p = NULL;
    int a, b, c;
    tn_new(t);
    if (n < 13 || memcmp(s, "Oompah tune 1", 13))
        return false;
    while (in.s < in.end) {
        while (in.s < in.end && *in.s != '\n' && *in.s != '\r')
            in.s++;
        while (in.s < in.end && (*in.s == '\n' || *in.s == '\r'))
            in.s++;
        if (!tn_word(&in))
            continue;
        if (!strcmp(in.w, "tempo")) {
            if (tn_int(&in, 40, 240, &a))
                t->tempo = (uint8_t)a;
        } else if (!strcmp(in.w, "swing")) {
            if (tn_int(&in, 0, 100, &a))
                t->swing = (uint8_t)a;
        } else if (!strcmp(in.w, "key")) {
            if (tn_int(&in, 0, 11, &a) && tn_int(&in, 0, TN_SCALES - 1, &b))
                t->key = (uint8_t)a, t->scale = (uint8_t)b;
        } else if (!strcmp(in.w, "player")) {
            if (!tn_int(&in, 0, TN_TRACKS - 1, &a) || !tn_word(&in))
                continue;
            for (int i = 0; i < tn_voices(); i++)
                if (!strcmp(in.w, tn_voice_word(i)))
                    t->track[a].inst = (uint8_t)i;
            if (tn_int(&in, 0, 255, &b))
                t->track[a].vol = (uint8_t)b;
            if (tn_int(&in, 0, 255, &b))
                t->track[a].pan = (uint8_t)b;
            if (tn_int(&in, 0, 255, &b))
                t->track[a].echo = (uint8_t)b;
            if (tn_int(&in, 0, 1, &b))
                t->track[a].mute = (uint8_t)b;
        } else if (!strcmp(in.w, "drums")) {
            if (tn_int(&in, 0, 255, &a))
                t->drum_vol = (uint8_t)a;
            if (tn_int(&in, 0, 1, &a))
                t->drum_mute = (uint8_t)a;
        } else if (!strcmp(in.w, "order")) {
            if (!tn_word(&in))
                continue;
            t->norder = 0;
            for (const char *w = in.w; *w && t->norder < TN_ORDER; w++)
                if (*w >= 'A' && *w < 'A' + TN_PARTS)
                    t->order[t->norder++] = (uint8_t)(*w - 'A');
            if (!t->norder)
                t->norder = 1, t->order[0] = 0;
        } else if (!strcmp(in.w, "part")) {
            p = tn_word(&in) && in.w[0] >= 'A' && in.w[0] < 'A' + TN_PARTS ? &t->part[in.w[0] - 'A'] : NULL;
        } else if (!strcmp(in.w, "notes") && p) {
            int k;
            if (tn_int(&in, 0, TN_TRACKS - 1, &k))
                while (tn_int(&in, 0, TN_STEPS - 1, &a) && tn_int(&in, 1, TN_STEPS, &b) && tn_int(&in, TN_LOW, TN_HIGH, &c))
                    tn_put(p, k, a, b, c);
        } else if (!strcmp(in.w, "beat") && p) {
            int d = 0;
            if (!tn_word(&in))
                continue;
            while (d < TN_DRUMS && strcmp(in.w, tn_drum_words[d]))
                d++;
            if (d < TN_DRUMS && tn_word(&in))
                for (int i = 0; i < TN_STEPS && in.w[i]; i++)
                    p->drum[d][i] = in.w[i] == 'X' ? TN_LOUD : in.w[i] == 'x' ? TN_SOFT : 0;
        }
    }
    return true;
}
