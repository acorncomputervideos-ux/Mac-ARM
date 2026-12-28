/*
 * Sound Manager (see sound.h). Original implementation from "Inside
 * Macintosh: Sound", chapter 2: the commands and their parameters, the
 * SndChannel, SoundHeader, ExtSoundHeader and CmpSoundHeader layouts and
 * the 'snd ' resource formats 1 and 2. The mixer, the resampler and the
 * synthesizers are Ninefold's own.
 *
 * Interpretation of what the book leaves open, noted where it is used:
 *  - freqDurationCmd / freqCmd param2: the low 3 bytes are a MIDI note
 *    value (60 is middle C) when below 128, else a frequency in Hz; the
 *    high byte, when not 0, is the amplitude (0-255) for that note.
 *  - waitCmd, freqDurationCmd and restCmd durations are in half
 *    milliseconds (2000 = one second).
 *  - squareWaveSynth timbre 0 is a soft (rounded) tone and 254 a pure
 *    square wave; values between blend the two.
 */
#include "toolbox/sound.h"
#include "toolbox/memory.h"
#include "toolbox/resource.h"
#include "kprintf.h"

struct snd_platform snd_platform;
bool snd_output;
const char *snd_output_name = "none";

#define MAX_CHANS 16
#define QLEN      stdQLength
#define MAX_CBS   32

struct voice {                         /* a sampled sound being played */
    bool on;
    uint32_t addr, frames;             /* guest address of frame 0, frames */
    uint8_t nch, bytes;                /* channels (1, 2); bytes per sample (1, 2) */
    bool sign8, le;                    /* 8-bit two's complement; 16-bit little-endian */
    uint32_t rate;                     /* Fixed: the sound's sample rate */
    uint32_t loop_start, loop_end;     /* frames; loop when end > start */
    uint8_t base_note;
    uint64_t pos, step;                /* frame position and step, 32.32 */
    bool loop;                         /* looping (a note held from an instrument) */
};

struct chan {
    bool used, ours;                   /* ours: we allocated the guest record */
    bool temp;                         /* a channel SndPlay made for itself */
    uint32_t guest, owner;
    int synth;
    SndCommand q[QLEN];
    int qh, qn;
    uint64_t wait;                     /* frames before the next command */
    bool paused, disposed;
    /* sampled synthesizer */
    struct voice v;                    /* playing (bufferCmd, notes) */
    struct voice inst;                 /* the instrument from soundCmd */
    bool buffer_blocks;                /* a bufferCmd: commands wait until it ends */
    uint32_t rate_mult;                /* Fixed */
    /* note synthesizers */
    bool tone;                         /* a note is sounding */
    bool timed_note;                   /* ... until the wait is over */
    uint32_t phase, phase_step;
    uint32_t note_freq;                /* Fixed Hz */
    uint8_t amp, timbre;
    uint32_t wt_addr; uint16_t wt_len; /* wave table in guest memory */
    uint16_t vol_l, vol_r;             /* 0x0100: unity */
    /* callbacks waiting for snd_idle */
    SndCommand cb[MAX_CBS];
    int cbh, cbn;
    snd_native_callback native_cb;
    /* SndPlayDoubleBuffer */
    uint32_t dbl_hdr;                  /* guest address of the header; 0: not double buffering */
    int dbl_cur;                       /* the buffer playing (0, 1); -1: waiting for one */
    int dbl_next;                      /* the one to play next */
    bool dbl_last;                     /* the buffer playing is the last */
    /* status */
    uint64_t played, started;
};

static struct chan chans[MAX_CHANS];
static uint32_t out_volume = 0x01000100, beep_volume = 0x01000100;
static int16_t beep_state = 1;         /* sysBeepEnable */
static SndChannelPtr beep_chan, ui_chan;
static bool ui_on = true;              /* "sound.ui": interface sounds (0.72) */
static char alert_name[64] = "Chime";

static void lock(void) { if (snd_platform.lock) snd_platform.lock(); }
static void unlock(void) { if (snd_platform.unlock) snd_platform.unlock(); }
static void wait_a_while(void) { if (snd_platform.wait) snd_platform.wait(); }

/* ---- notes -------------------------------------------------------------- */
static const uint32_t octave4[12] = {   /* MIDI 60-71 in Hz, 16.16 */
    17145893, 18165441, 19245614, 20390018, 21602472, 22887021,
    24247954, 25689813, 27217409, 28835840, 30550508, 32367136,
};

uint32_t snd_note_freq(int note)
{
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    int oct = note / 12 - 5, semi = note % 12;
    uint32_t f = octave4[semi];
    return oct >= 0 ? f << oct : f >> -oct;
}

/* param2 of freqCmd / freqDurationCmd: see the top of the file */
static uint32_t param_freq(int32_t p2)
{
    uint32_t v = (uint32_t)p2 & 0xffffff;
    if (v < 128)
        return snd_note_freq((int)v);
    return v > 0xffff ? 0xffff0000u : v << 16;
}

static uint64_t half_ms_frames(int32_t half_ms)
{
    if (half_ms <= 0)
        return 0;
    return (uint64_t)half_ms * SND_RATE / 2000;
}

/* step through a sound at rate `rate` (Fixed Hz) as a 32.32 frame step */
static uint64_t step_for(uint64_t rate, uint32_t mult)
{
    if (rate > ((uint64_t)1 << 40))
        rate = (uint64_t)1 << 40;
    uint64_t eff = rate * mult >> 16;                /* Fixed Hz */
    return (eff << 16) / SND_RATE;
}

/* ---- channels ----------------------------------------------------------- */
static struct chan *find(SndChannelPtr p)
{
    if (!p)
        return NULL;
    for (int i = 0; i < MAX_CHANS; i++)
        if (chans[i].used && !chans[i].disposed && chans[i].guest == p)
            return &chans[i];
    return NULL;
}

static void chan_reset(struct chan *c)
{
    c->qh = c->qn = 0;
    c->wait = 0;
    c->paused = false;
    c->v.on = c->inst.on = false;
    c->buffer_blocks = false;
    c->tone = c->timed_note = false;
    c->rate_mult = 0x10000;
    c->amp = 255;
    c->timbre = 0;
    c->wt_addr = 0;
    c->wt_len = 0;
    c->dbl_hdr = 0;
}

OSErr SndNewChannel(SndChannelPtr *chanp, int16_t synth, int32_t init, uint32_t userRoutine)
{
    (void)init;
    if (!chanp)
        return badChannel;
    if (synth && synth != squareWaveSynth && synth != waveTableSynth && synth != sampledSynth)
        return resProblem;
    bool ours = false;
    uint32_t g = *chanp;
    if (!g) {
        g = NewPtrClear(SND_CHANNEL_SIZE);
        if (!g)
            return memFullErr;
        wr16(g + scQLength, stdQLength);
        ours = true;
    } else if (g + SND_CHANNEL_SIZE > guest_size)
        return badChannel;
    lock();
    struct chan *c = NULL;
    for (int i = 0; i < MAX_CHANS; i++)
        if (!chans[i].used) {
            c = &chans[i];
            break;
        }
    if (!c) {
        unlock();
        if (ours)
            DisposePtr(g);
        return notEnoughHardwareErr;
    }
    memset(c, 0, sizeof *c);
    c->used = true;
    c->ours = ours;
    c->guest = g;
    c->owner = snd_platform.owner ? snd_platform.owner() : 0;
    c->synth = synth ? synth : sampledSynth;
    c->vol_l = c->vol_r = 0x100;
    chan_reset(c);
    unlock();
    wr32(g + scCallBack, userRoutine);
    *chanp = g;
    return noErr;
}

bool snd_busy(SndChannelPtr p)
{
    lock();
    struct chan *c = find(p);
    bool busy = c && (c->qn || c->wait || c->v.on || c->tone || c->cbn || c->dbl_hdr);
    unlock();
    return busy;
}

static void chan_free(struct chan *c)
{
    uint32_t g = c->guest;
    bool ours = c->ours;
    c->used = false;
    if (ours)
        DisposePtr(g);
}

OSErr SndDisposeChannel(SndChannelPtr p, bool quietNow)
{
    lock();
    struct chan *c = find(p);
    if (!c) {
        unlock();
        return badChannel;
    }
    if (quietNow)
        chan_reset(c);
    unlock();
    if (!quietNow)
        while (snd_busy(p)) {
            snd_idle();
            wait_a_while();
        }
    snd_idle();                         /* the last callbacks */
    lock();
    c->disposed = true;
    chan_reset(c);
    c->cbn = 0;
    unlock();
    chan_free(c);
    return noErr;
}

int snd_channels_open(void)
{
    int n = 0;
    for (int i = 0; i < MAX_CHANS; i++)
        n += chans[i].used;
    return n;
}

void snd_set_native_callback(SndChannelPtr p, snd_native_callback fn)
{
    lock();
    struct chan *c = find(p);
    if (c)
        c->native_cb = fn;
    unlock();
}

void SndSetNativeCallBack(SndChannelPtr p, snd_native_callback fn) { snd_set_native_callback(p, fn); }

/* Has it a channel that something is playing or waiting on? */
bool snd_owner_plays(uint32_t owner)
{
    for (int i = 0; i < MAX_CHANS; i++)
        if (chans[i].used && chans[i].owner == owner &&
            (chans[i].qn || chans[i].wait || chans[i].tone || chans[i].dbl_hdr || chans[i].v.on))
            return true;
    return false;
}

void snd_owner_ended(uint32_t owner)
{
    for (int i = 0; i < MAX_CHANS; i++) {
        lock();
        struct chan *c = &chans[i];
        bool mine = c->used && c->owner == owner;
        if (mine) {
            c->disposed = true;
            chan_reset(c);
            c->cbn = 0;
        }
        unlock();
        if (mine) {
            c->used = false;            /* its memory goes with the program's heap */
            if (c->guest == beep_chan)
                beep_chan = 0;
            if (c->guest == ui_chan)
                ui_chan = 0;
        }
    }
}

/* ---- sound headers ------------------------------------------------------ */
/* Read the header at guest address h into a voice. */
static OSErr parse_header(uint32_t h, struct voice *v)
{
    if (h < 0x100 || h + 22 > guest_size)
        return badFormat;
    memset(v, 0, sizeof *v);
    uint32_t sample_ptr = rd32(h + 0);
    uint32_t len = rd32(h + 4);
    v->rate = rd32(h + 8);
    v->loop_start = rd32(h + 12);
    v->loop_end = rd32(h + 16);
    uint8_t enc = rd8(h + 20);
    v->base_note = rd8(h + 21);
    uint32_t data = h + 22;
    v->nch = 1;
    v->bytes = 1;
    if (enc == stdSH) {
        v->frames = len;
    } else if (enc == extSH || enc == cmpSH) {
        if (h + 64 > guest_size)
            return badFormat;
        v->nch = (uint8_t)len;
        v->frames = rd32(h + 22);
        data = h + 64;
        if (enc == extSH) {
            uint16_t bits = rd16(h + 48);
            if (bits != 8 && bits != 16)
                return badFormat;
            v->bytes = (uint8_t)(bits / 8);
        } else {
            uint32_t format = rd32(h + 40);
            int16_t comp = (int16_t)rd16(h + 56);
            uint16_t bits = rd16(h + 62);
            if (comp != 0 && comp != -1)
                return badFormat;      /* MACE 3:1 / 6:1 and the rest: not supported */
            if (comp == -1 && format != FOUR_CC('t','w','o','s') && format != FOUR_CC('s','o','w','t')
                && format != FOUR_CC('r','a','w',' ') && format != 0)
                return badFormat;      /* 'ima4', 'MAC3', 'MAC6', 'ulaw', ...: not supported */
            if (bits != 8 && bits != 16)
                return badFormat;
            v->bytes = (uint8_t)(bits / 8);
            v->le = format == FOUR_CC('s','o','w','t');
            v->sign8 = format == FOUR_CC('t','w','o','s');
        }
        if (v->nch < 1 || v->nch > 2)
            return badFormat;
    } else
        return badFormat;
    v->addr = sample_ptr ? sample_ptr : data;
    uint64_t bytes = (uint64_t)v->frames * v->nch * v->bytes;
    if (v->addr >= guest_size || bytes > guest_size - v->addr)
        return badFormat;
    if (v->loop_end > v->frames || v->loop_start >= v->loop_end)
        v->loop_start = v->loop_end = 0;
    if (!v->rate)
        v->rate = (uint32_t)22050 << 16;
    if (!v->base_note || v->base_note > 127)
        v->base_note = 60;
    return noErr;
}

/* ---- the mixer side: commands ------------------------------------------- */
static void put_cb(struct chan *c, const SndCommand *cmd)
{
    if (c->cbn < MAX_CBS) {
        c->cb[(c->cbh + c->cbn) % MAX_CBS] = *cmd;
        c->cbn++;
    }
}

static void start_note(struct chan *c, uint32_t freq, int32_t p2)
{
    uint8_t amp = (uint8_t)((uint32_t)p2 >> 24);
    if (amp)
        c->amp = amp;
    c->note_freq = freq;
    if (c->synth == sampledSynth) {
        if (!c->inst.on)
            return;
        c->v = c->inst;
        c->v.pos = 0;
        c->v.loop = c->inst.loop_end > c->inst.loop_start;
        uint32_t base = snd_note_freq(c->inst.base_note);
        uint64_t rate = (uint64_t)c->inst.rate * freq / base;
        c->v.step = step_for(rate, c->rate_mult);
        c->v.on = true;
        c->buffer_blocks = false;
    } else {
        c->tone = true;
        c->phase_step = (uint32_t)(((uint64_t)freq << 16) / SND_RATE);
    }
}

static void stop_sound(struct chan *c)
{
    c->timed_note = false;
    c->v.on = false;
    c->tone = false;
    c->buffer_blocks = false;
}

/* Carry out one command. Called with the lock held, from the mixer or
 * from SndDoImmediate. */
static void do_command(struct chan *c, const SndCommand *cmd, bool immediate)
{
    int32_t p2 = cmd->param2;
    switch (cmd->cmd) {
    case nullCmd: case initCmd: case freeCmd: case syncCmd: case loadCmd: case totalLoadCmd:
    case continueCmd: case phaseCmd: case sizeCmd: case convertCmd: case doubleBufferCmd:
        break;
    case quietCmd:
        stop_sound(c);
        c->wait = 0;
        c->dbl_hdr = 0;                 /* double buffering stops too */
        break;
    case flushCmd:
        c->qh = c->qn = 0;
        break;
    case reInitCmd:
        chan_reset(c);
        break;
    case waitCmd:
        c->wait = half_ms_frames(cmd->param1);
        break;
    case pauseCmd:
        c->paused = true;
        break;
    case resumeCmd:
        c->paused = false;
        break;
    case callBackCmd:
        put_cb(c, cmd);
        break;
    case availableCmd:                  /* param2: where to put the answer (a short) */
        if (p2 && (uint32_t)p2 + 2 <= guest_size)
            wr16((uint32_t)p2, 1);
        break;
    case versionCmd:
        if (p2 && (uint32_t)p2 + 4 <= guest_size)
            wr32((uint32_t)p2, 0x00030000);
        break;
    case freqDurationCmd:
        start_note(c, param_freq(p2), p2);
        c->wait = half_ms_frames(cmd->param1);
        if (!c->wait)
            c->wait = 1;
        c->buffer_blocks = false;
        c->timed_note = true;           /* it stops when the duration is over */
        break;
    case restCmd:
        stop_sound(c);
        c->wait = half_ms_frames(cmd->param1);
        break;
    case freqCmd:
        start_note(c, param_freq(p2), p2);
        break;
    case ampCmd:
        c->amp = (uint8_t)(cmd->param1 < 0 ? 0 : cmd->param1 > 255 ? 255 : cmd->param1);
        break;
    case timbreCmd:
        c->timbre = (uint8_t)(cmd->param1 < 0 ? 0 : cmd->param1 > 254 ? 254 : cmd->param1);
        break;
    case getAmpCmd:
        if (p2 && (uint32_t)p2 + 2 <= guest_size)
            wr16((uint32_t)p2, c->amp);
        break;
    case volumeCmd:
        c->vol_l = (uint16_t)((uint32_t)p2 & 0xffff);
        c->vol_r = (uint16_t)((uint32_t)p2 >> 16);
        break;
    case getVolumeCmd:
        if (p2 && (uint32_t)p2 + 4 <= guest_size)
            wr32((uint32_t)p2, (uint32_t)c->vol_r << 16 | c->vol_l);
        break;
    case waveTableCmd:
        if (cmd->param1 > 0 && (uint32_t)p2 < guest_size && (uint32_t)cmd->param1 <= guest_size - (uint32_t)p2) {
            c->wt_addr = (uint32_t)p2;
            c->wt_len = (uint16_t)cmd->param1;
        }
        break;
    case soundCmd: {
        struct voice v;
        if (parse_header((uint32_t)p2, &v) == noErr) {
            c->inst = v;
            c->inst.on = true;
        }
        break;
    }
    case bufferCmd: {
        struct voice v;
        if (parse_header((uint32_t)p2, &v) == noErr && v.frames) {
            c->v = v;
            c->v.on = true;
            c->v.loop = false;
            c->v.step = step_for(v.rate, c->rate_mult);
            c->buffer_blocks = !immediate;
            c->tone = false;
        }
        break;
    }
    case rateCmd:                       /* param2: the playback rate as a multiple of the sound's own */
        c->rate_mult = (uint32_t)p2;
        if (c->v.on)
            c->v.step = step_for(c->v.rate, c->rate_mult);
        break;
    case rateMultiplierCmd:
        c->rate_mult = (uint32_t)p2;
        if (c->v.on)
            c->v.step = step_for(c->v.rate, c->rate_mult);
        break;
    case getRateCmd:
    case getRateMultiplierCmd:
        if (p2 && (uint32_t)p2 + 4 <= guest_size)
            wr32((uint32_t)p2, c->rate_mult);
        break;
    default:
        break;
    }
}

/* ---- the mixer side: samples -------------------------------------------- */
static inline int32_t sample_at(const struct voice *v, uint32_t frame, int ch)
{
    if (frame >= v->frames)
        frame = v->frames - 1;
    if (ch >= v->nch)
        ch = 0;
    const uint8_t *p = guest_mem + v->addr + ((size_t)frame * v->nch + (size_t)ch) * v->bytes;
    if (v->bytes == 1)
        return v->sign8 ? (int32_t)(int8_t)p[0] * 256 : ((int32_t)p[0] - 128) * 256;
    return v->le ? (int16_t)(p[0] | p[1] << 8) : (int16_t)(p[0] << 8 | p[1]);
}

/* The next frame of a sampled voice (both sides), linear interpolation. */
static bool voice_next(struct voice *v, int32_t *l, int32_t *r)
{
    uint32_t f = (uint32_t)(v->pos >> 32);
    if (v->loop && v->loop_end > v->loop_start && f >= v->loop_end) {
        uint64_t span = (uint64_t)(v->loop_end - v->loop_start) << 32;
        v->pos = ((uint64_t)v->loop_start << 32) + (v->pos - ((uint64_t)v->loop_start << 32)) % span;
        f = (uint32_t)(v->pos >> 32);
    }
    if (f >= v->frames) {
        v->on = false;
        return false;
    }
    if (v->addr >= guest_size || (uint64_t)v->frames * v->nch * v->bytes > guest_size - v->addr) {
        v->on = false;                  /* the memory went away */
        return false;
    }
    uint32_t frac = (uint32_t)(v->pos >> 16) & 0xffff;
    uint32_t nf = f + 1;
    if (v->loop && v->loop_end > v->loop_start && nf >= v->loop_end)
        nf = v->loop_start;
    for (int ch = 0; ch < 2; ch++) {
        int32_t a = sample_at(v, f, ch), b = nf < v->frames ? sample_at(v, nf, ch) : a;
        int32_t s = a + (int32_t)(((int64_t)(b - a) * frac) >> 16);
        if (ch == 0) *l = s; else *r = s;
    }
    v->pos += v->step;
    return true;
}

/* a rounded tone: a parabola per half period */
static int32_t soft_wave(uint32_t phase)
{
    int32_t x = (int32_t)(phase >> 16) - 32768;      /* -32768..32767 over the period */
    int32_t ax = x < 0 ? -x : x;                      /* 0..32768 */
    int32_t y = (int32_t)(((int64_t)ax * (32768 - ax)) >> 13);   /* 0..32768 */
    return x < 0 ? y : -y;
}

static int32_t tone_next(struct chan *c)
{
    int32_t s;
    if (c->synth == waveTableSynth && c->wt_len) {
        uint32_t i = (uint32_t)(((uint64_t)c->phase * c->wt_len) >> 32);
        if (c->wt_addr + c->wt_len > guest_size)
            s = 0;
        else
            s = ((int32_t)guest_mem[c->wt_addr + i] - 128) * 256;
    } else {
        int32_t sq = c->phase < 0x80000000u ? 32767 : -32767;
        int32_t soft = soft_wave(c->phase);
        s = (sq * c->timbre + soft * (254 - c->timbre)) / 254;
    }
    c->phase += c->phase_step;
    return s * c->amp / 255 / 4;        /* a note at full amplitude is a quarter of full scale */
}

/* ---- double buffering ----
 * SndDoubleBufferHeader: numChannels 0, sampleSize 2, compressionID 4,
 * packetSize 6, sampleRate 8, bufferPtr[2] 12 and 16, doubleBack 20.
 * SndDoubleBuffer: numFrames 0, flags 4, userInfo[2] 8, soundData 16. */
enum { dbBufferReady = 1, dbLastBuffer = 4 };

static void dbl_stop(struct chan *c)
{
    c->dbl_hdr = 0;
    c->v.on = false;
    c->buffer_blocks = false;
}

/* Start buffer i if the program has made it ready; else wait for it. */
static void dbl_start(struct chan *c, int i)
{
    uint32_t h = c->dbl_hdr;
    uint32_t b = rd32(h + 12 + 4 * (uint32_t)i);
    if (b < 0x100 || b + 16 > guest_size) {
        dbl_stop(c);
        return;
    }
    uint32_t flags = rd32(b + 4);
    if (!(flags & dbBufferReady)) {
        c->dbl_cur = -1;
        c->dbl_next = i;
        return;
    }
    uint16_t nch = rd16(h), bits = rd16(h + 2);
    struct voice v = { 0 };
    v.on = true;
    v.addr = b + 16;
    v.frames = rd32(b);
    v.nch = (uint8_t)(nch == 2 ? 2 : 1);
    v.bytes = (uint8_t)(bits == 16 ? 2 : 1);
    v.rate = rd32(h + 8);
    if ((uint64_t)v.frames * v.nch * v.bytes > guest_size - v.addr || !v.rate) {
        dbl_stop(c);
        return;
    }
    v.step = step_for(v.rate, c->rate_mult);
    c->v = v;
    c->buffer_blocks = true;            /* commands wait while it plays */
    c->dbl_cur = i;
    c->dbl_last = flags & dbLastBuffer;
}

/* The buffer playing is over: hand it back to the program (its doubleBack
 * routine, through snd_idle), then play the other. */
static void dbl_done(struct chan *c)
{
    int i = c->dbl_cur;
    if (i < 0)
        return;
    uint32_t b = rd32(c->dbl_hdr + 12 + 4 * (uint32_t)i);
    wr32(b + 4, rd32(b + 4) & ~(uint32_t)dbBufferReady);
    if (c->dbl_last) {
        dbl_stop(c);
        return;
    }
    SndCommand back = { SND_DOUBLEBACK, (int16_t)i, (int32_t)b };
    put_cb(c, &back);
    c->dbl_cur = -1;
    c->dbl_next = i ^ 1;
}

OSErr SndPlayDoubleBuffer(SndChannelPtr p, uint32_t hdr)
{
    if (!hdr || hdr + 24 > guest_size)
        return paramErr;
    uint16_t nch = rd16(hdr), bits = rd16(hdr + 2);
    int16_t comp = (int16_t)rd16(hdr + 4);
    if ((nch != 1 && nch != 2) || (bits != 8 && bits != 16) || comp != 0)
        return badFormat;
    lock();
    struct chan *c = find(p);
    if (!c) {
        unlock();
        return badChannel;
    }
    c->dbl_hdr = hdr;
    c->dbl_cur = -1;
    c->dbl_next = 0;
    c->dbl_last = false;
    c->tone = false;
    unlock();
    return noErr;
}

/* The offset of the sound header in a 'snd ' resource: the data offset
 * of its first soundCmd or bufferCmd. */
OSErr GetSoundHeaderOffset(Handle h, int32_t *offset)
{
    if (!h || !rd32(h))
        return nilHandleErr;
    uint32_t d = rd32(h);
    Size size = GetHandleSize(h);
    if (size < 6)
        return badFormat;
    uint32_t at;
    uint16_t format = rd16(d);
    if (format == 1) {
        uint16_t nmods = rd16(d + 2);
        at = d + 4 + nmods * 6u;
    } else if (format == 2)
        at = d + 4;
    else
        return badFormat;
    if ((Size)(at - d) + 2 > size)
        return badFormat;
    uint16_t n = rd16(at);
    at += 2;
    for (uint16_t i = 0; i < n && (Size)(at - d) + 8 <= size; i++, at += 8) {
        uint16_t cmd = rd16(at);
        if (cmd == (dataOffsetFlag | soundCmd) || cmd == (dataOffsetFlag | bufferCmd)) {
            if (offset)
                *offset = (int32_t)rd32(at + 4);
            return noErr;
        }
    }
    return badFormat;
}

static bool chan_blocked(const struct chan *c)
{
    return c->paused || c->wait || (c->buffer_blocks && c->v.on);
}

static void mix_channel(struct chan *c, int32_t *acc, uint32_t frames)
{
    for (uint32_t i = 0; i < frames; i++) {
        if (c->v.on && !c->v.loop && (c->v.pos >> 32) >= c->v.frames) {
            c->v.on = false;            /* over: the next command starts on this frame */
            if (c->dbl_hdr)
                dbl_done(c);
        }
        if (c->dbl_hdr && c->dbl_cur < 0)
            dbl_start(c, c->dbl_next);
        if (c->buffer_blocks && !c->v.on)
            c->buffer_blocks = false;
        while (!chan_blocked(c) && c->qn) {
            SndCommand cmd = c->q[c->qh];
            c->qh = (c->qh + 1) % QLEN;
            c->qn--;
            do_command(c, &cmd, false);
        }
        if (c->buffer_blocks && !c->v.on)
            c->buffer_blocks = false;
        int32_t l = 0, r = 0;
        bool sounding = false;
        if (c->v.on && !c->paused)
            sounding = voice_next(&c->v, &l, &r);
        if (c->tone && !c->paused) {
            int32_t t = tone_next(c);
            l += t;
            r += t;
            sounding = true;
        }
        if (c->wait && !c->paused && !--c->wait && c->timed_note) {
            stop_sound(c);              /* a freqDurationCmd note is over */
            c->timed_note = false;
        }
        if (sounding) {
            acc[2 * i] += l * c->vol_l >> 8;
            acc[2 * i + 1] += r * c->vol_r >> 8;
        }
    }
    c->played += frames;
}

void snd_mix(int16_t *out, uint32_t frames)
{
    static int32_t acc[2 * 512];
    while (frames) {
        uint32_t n = frames > 512 ? 512 : frames;
        memset(acc, 0, sizeof(int32_t) * 2 * n);
        lock();
        for (int i = 0; i < MAX_CHANS; i++)
            if (chans[i].used && !chans[i].disposed)
                mix_channel(&chans[i], acc, n);
        uint32_t vl = out_volume & 0xffff, vr = out_volume >> 16;
        unlock();
        for (uint32_t i = 0; i < n; i++) {
            int32_t l = (int32_t)((int64_t)acc[2 * i] * vl >> 8), r = (int32_t)((int64_t)acc[2 * i + 1] * vr >> 8);
            out[2 * i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
            out[2 * i + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
        }
        out += 2 * n;
        frames -= n;
    }
}

/* ---- the Toolbox side --------------------------------------------------- */
void snd_idle(void)
{
    uint32_t me = snd_platform.owner ? snd_platform.owner() : 0;
    for (int i = 0; i < MAX_CHANS; i++) {
        for (;;) {
            lock();
            struct chan *c = &chans[i];
            /* a program's callbacks run while it is the one running */
            if (!c->used || c->disposed || !c->cbn || (c->owner && c->owner != me)) {
                unlock();
                break;
            }
            SndCommand cmd = c->cb[c->cbh];
            c->cbh = (c->cbh + 1) % MAX_CBS;
            c->cbn--;
            uint32_t g = c->guest, hdr = c->dbl_hdr;
            snd_native_callback ncb = c->native_cb;
            unlock();
            if (ncb)
                ncb(g, &cmd);                   /* native: double-backs come here too */
            else if (snd_platform.callback) {
                uint32_t routine = cmd.cmd == SND_DOUBLEBACK ? (hdr ? rd32(hdr + 20) : 0) : rd32(g + scCallBack);
                if (routine)
                    snd_platform.callback(g, routine, &cmd);
            }
        }
    }
}

OSErr SndDoCommand(SndChannelPtr p, const SndCommand *cmd, bool noWait)
{
    if (!cmd)
        return paramErr;
    for (;;) {
        lock();
        struct chan *c = find(p);
        if (!c) {
            unlock();
            return badChannel;
        }
        if (c->qn < QLEN) {
            c->q[(c->qh + c->qn) % QLEN] = *cmd;
            c->qn++;
            unlock();
            return noErr;
        }
        unlock();
        if (noWait)
            return queueFull;
        snd_idle();
        wait_a_while();
    }
}

OSErr SndDoImmediate(SndChannelPtr p, const SndCommand *cmd)
{
    if (!cmd)
        return paramErr;
    lock();
    struct chan *c = find(p);
    if (!c) {
        unlock();
        return badChannel;
    }
    if (cmd->cmd == waitCmd || cmd->cmd == freqDurationCmd || cmd->cmd == restCmd) {
        unlock();
        return badChannel;              /* not allowed immediately */
    }
    do_command(c, cmd, true);
    unlock();
    return noErr;
}

/* 'snd ' resources: format 1 (synthesizers, then commands) and format 2. */
OSErr SndPlay(SndChannelPtr p, Handle h, bool async)
{
    if (!h || !rd32(h))
        return nilHandleErr;
    Size size = GetHandleSize(h);
    uint8_t state = HGetState(h);
    HLock(h);
    uint32_t d = rd32(h);
    OSErr err = noErr;
    int synth = 0;
    uint32_t at;
    if (size < 4) {
        err = badFormat;
        goto out;
    }
    uint16_t format = rd16(d);
    if (format == 1) {
        uint16_t nmods = rd16(d + 2);
        at = d + 4;
        if (nmods > 8 || (Size)(4 + nmods * 6 + 2) > size) {
            err = badFormat;
            goto out;
        }
        if (nmods)
            synth = (int16_t)rd16(at);
        at += nmods * 6u;
    } else if (format == 2) {
        at = d + 4;                     /* refCount */
    } else {
        err = badFormat;
        goto out;
    }
    uint16_t ncmds = rd16(at);
    at += 2;
    if ((Size)(at - d) + ncmds * 8 > size) {
        err = badFormat;
        goto out;
    }
    if (!synth)
        synth = sampledSynth;
    if (synth != sampledSynth && synth != squareWaveSynth && synth != waveTableSynth) {
        err = resProblem;
        goto out;
    }
    bool temp = !p;
    if (async && !p) {
        err = badChannel;
        goto out;
    }
    if (temp && (err = SndNewChannel(&p, (int16_t)synth, 0, 0)) != noErr)
        goto out;
    if (!temp) {
        lock();
        struct chan *c = find(p);
        if (c && format == 1 && c->synth != synth && !c->qn && !c->v.on && !c->tone)
            c->synth = synth;           /* the resource names its synthesizer */
        unlock();
        if (!c) {
            err = badChannel;
            goto out;
        }
    }
    for (uint16_t i = 0; i < ncmds; i++, at += 8) {
        SndCommand cmd = { rd16(at), (int16_t)rd16(at + 2), (int32_t)rd32(at + 4) };
        if (cmd.cmd & dataOffsetFlag) {
            cmd.cmd &= ~dataOffsetFlag;
            if ((uint32_t)cmd.param2 >= (uint32_t)size) {
                err = badFormat;
                break;
            }
            cmd.param2 += (int32_t)d;
        }
        if ((err = SndDoCommand(p, &cmd, false)) != noErr)
            break;
    }
    if (!async) {
        while (snd_busy(p)) {
            snd_idle();
            wait_a_while();
        }
    }
    if (temp)
        SndDisposeChannel(p, true);
    if (async)
        return err;                     /* the handle stays locked while it plays */
out:
    HSetState(h, state);
    return err;
}

OSErr SndChannelStatus(SndChannelPtr p, int16_t length, SCStatus *st)
{
    if (!st || length < 24)
        return paramErr;
    lock();
    struct chan *c = find(p);
    if (!c) {
        unlock();
        return badChannel;
    }
    memset(st, 0, sizeof *st);
    st->scChannelBusy = c->qn || c->wait || c->v.on || c->tone;
    st->scChannelPaused = c->paused;
    if (c->v.on && c->v.rate) {
        /* seconds as Fixed: frames / rate */
        st->scEndTime = (int32_t)(((uint64_t)c->v.frames << 32) / c->v.rate);
        st->scCurrentTime = (int32_t)(((c->v.pos >> 32) << 32) / c->v.rate);
    }
    unlock();
    return noErr;
}

OSErr SndControl(int16_t id, SndCommand *cmd)
{
    if (!cmd)
        return paramErr;
    if (cmd->cmd == availableCmd) {
        cmd->param1 = id == sampledSynth || id == squareWaveSynth || id == waveTableSynth;
        return noErr;
    }
    if (cmd->cmd == versionCmd) {
        cmd->param2 = 0x00030000;
        return noErr;
    }
    return noErr;
}

uint32_t SndSoundManagerVersion(void) { return 0x03008000; }   /* 3.0 final */
OSErr GetDefaultOutputVolume(int32_t *level) { if (level) *level = (int32_t)out_volume; return noErr; }
OSErr GetSysBeepVolume(int32_t *level) { if (level) *level = (int32_t)beep_volume; return noErr; }
OSErr SndGetSysBeepState(int16_t *state) { if (state) *state = beep_state; return noErr; }
OSErr SndSetSysBeepState(int16_t state) { beep_state = state ? 1 : 0; return noErr; }

static uint32_t clamp_volume(int32_t level)
{
    uint32_t l = (uint32_t)level & 0xffff, r = (uint32_t)level >> 16;
    return (r > 0x100 ? 0x100 : r) << 16 | (l > 0x100 ? 0x100 : l);
}

OSErr SetDefaultOutputVolume(int32_t level)
{
    lock();
    out_volume = clamp_volume(level);
    unlock();
    return noErr;
}

OSErr SetSysBeepVolume(int32_t level)
{
    beep_volume = clamp_volume(level);
    return noErr;
}

const char *snd_alert_name(void) { return alert_name; }

void snd_set_alert_name(const char *name)
{
    size_t n = strlen(name);
    if (n >= sizeof alert_name)
        n = sizeof alert_name - 1;
    memcpy(alert_name, name, n);
    alert_name[n] = 0;
}

/* The alert sound, on a channel of the system's own (no owner), at the
 * alert volume. False: it would not be heard (no output, the volume or
 * the sound is off, no such sound), and the caller flashes the menu bar. */
/* A system channel of the System heap, no program's (beep_chan, ui_chan). */
bool snd_system_channel(SndChannelPtr *ch)
{
    if (*ch && find(*ch))
        return true;
    *ch = 0;
    uint32_t (*saved)(void) = snd_platform.owner;
    snd_platform.owner = NULL;
    THz z = GetZone();
    SetZone(SystemZone());
    OSErr e = SndNewChannel(ch, sampledSynth, 0, 0);
    SetZone(z);
    snd_platform.owner = saved;
    return e == noErr;
}

void snd_set_ui_sounds(bool on) { ui_on = on; }
bool snd_ui_sounds(void) { return ui_on; }

/* An interface sound (0.72): 'snd ' 8300 + which, at the alert volume.
 * A new one cuts off the one before. */
void snd_ui(enum snd_ui which)
{
    if ((!ui_on && which != SND_UI_START) || !snd_output || !beep_volume || !out_volume)
        return;
    Handle h = GetResource(FOUR_CC('s', 'n', 'd', ' '), (int16_t)(8300 + which));
    if (!h || !snd_system_channel(&ui_chan))
        return;
    SndCommand q = { quietCmd, 0, 0 }, f = { flushCmd, 0, 0 };
    SndDoImmediate(ui_chan, &f);
    SndDoImmediate(ui_chan, &q);
    SndCommand v = { volumeCmd, 0, (int32_t)beep_volume };
    SndDoImmediate(ui_chan, &v);
    HNoPurge(h);
    SndPlay(ui_chan, h, true);
}

bool snd_alert(void)
{
    if (!snd_output || !beep_state || !beep_volume || !out_volume)
        return false;
    uint8_t pname[64];
    size_t n = strlen(alert_name);
    pname[0] = (uint8_t)n;
    memcpy(pname + 1, alert_name, n);
    Handle h = GetNamedResource(FOUR_CC('s', 'n', 'd', ' '), pname);
    if (!h)
        return false;
    if (!beep_chan || !find(beep_chan)) {
        beep_chan = 0;
        uint32_t (*saved)(void) = snd_platform.owner;
        snd_platform.owner = NULL;      /* the system's: no program owns it */
        THz z = GetZone();
        SetZone(SystemZone());
        OSErr e = SndNewChannel(&beep_chan, sampledSynth, 0, 0);
        SetZone(z);
        snd_platform.owner = saved;
        if (e != noErr)
            return false;
    }
    SndCommand q = { quietCmd, 0, 0 }, f = { flushCmd, 0, 0 };
    SndDoImmediate(beep_chan, &f);
    SndDoImmediate(beep_chan, &q);
    SndCommand v = { volumeCmd, 0, (int32_t)beep_volume };
    SndDoImmediate(beep_chan, &v);
    HNoPurge(h);
    return SndPlay(beep_chan, h, true) == noErr;
}
