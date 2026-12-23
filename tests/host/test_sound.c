/*
 * Host test for the Sound Manager (src/toolbox/sound.c): sounds are made
 * in guest memory as 'snd ' resources and sound headers, played, and the
 * mixer's output is checked sample by sample: lengths, levels, pitch
 * (zero crossings), volume, rates, loops, timing of waits and callbacks,
 * queue limits, errors, then random resources (with ASan/UBSan).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/memory.h"
#include "toolbox/sound.h"
#include "drivers/iec958.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* everything the mixer makes, while a call waits */
#define CAP_MAX (44100 * 20)
static int16_t *cap;
static uint32_t cap_n;
static bool capturing = true;

static void mix_some(uint32_t n)
{
    static int16_t junk[2 * 4096];
    if (capturing && cap_n + n <= CAP_MAX) {
        snd_mix(cap + 2 * cap_n, n);
        cap_n += n;
    } else
        snd_mix(junk, n > 4096 ? 4096 : n);
}
static void wait_hook(void) { mix_some(441); }
static void cap_reset(void) { cap_n = 0; }

static uint32_t current_owner = 7;
static uint32_t owner_hook(void) { return current_owner; }

/* ---- building sounds ---------------------------------------------------- */
static uint8_t *P(Handle h) { return G(rd32(h)); }
static void pbe16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void pbe32(uint8_t *p, uint32_t v) { pbe16(p, (uint16_t)(v >> 16)); pbe16(p + 2, (uint16_t)v); }

/* a format 1 'snd ' with one sampledSynth modifier and one bufferCmd
 * pointing at a standard header (8-bit, mono) after it */
static Handle snd_std(const uint8_t *samples, uint32_t n, uint32_t rate_hz, int format)
{
    uint32_t hdr_off = format == 1 ? 20 : 14;
    Handle h = NewHandleClear((Size)(hdr_off + 22 + n));
    uint8_t *p = P(h);
    if (format == 1) {
        pbe16(p, 1); pbe16(p + 2, 1); pbe16(p + 4, sampledSynth); pbe32(p + 6, 0);
        pbe16(p + 10, 1);
        pbe16(p + 12, 0x8000 | bufferCmd); pbe16(p + 14, 0); pbe32(p + 16, hdr_off);
    } else {
        pbe16(p, 2); pbe16(p + 2, 0); pbe16(p + 4, 1);
        pbe16(p + 6, 0x8000 | bufferCmd); pbe16(p + 8, 0); pbe32(p + 10, hdr_off);
    }
    uint8_t *hd = p + hdr_off;
    pbe32(hd, 0); pbe32(hd + 4, n); pbe32(hd + 8, rate_hz << 16); pbe32(hd + 12, 0); pbe32(hd + 16, 0);
    hd[20] = stdSH; hd[21] = 60;
    memcpy(hd + 22, samples, n);
    return h;
}

/* an extended header in a pointer block (for bufferCmd from a program) */
static Ptr ext_header(const int16_t *frames, uint32_t nframes, int nch, uint32_t rate_hz)
{
    Ptr p = NewPtrClear((Size)(64 + nframes * nch * 2));
    uint8_t *q = G(p);
    pbe32(q, 0); pbe32(q + 4, (uint32_t)nch); pbe32(q + 8, rate_hz << 16);
    q[20] = extSH; q[21] = 60;
    pbe32(q + 22, nframes);
    pbe16(q + 48, 16);
    for (uint32_t i = 0; i < nframes * (uint32_t)nch; i++)
        pbe16(q + 64 + 2 * i, (uint16_t)frames[i]);
    return p;
}

static Ptr std_header(const uint8_t *s, uint32_t n, uint32_t rate_hz, uint32_t ls, uint32_t le, int base)
{
    Ptr p = NewPtrClear((Size)(22 + n));
    uint8_t *q = G(p);
    pbe32(q + 4, n); pbe32(q + 8, rate_hz << 16); pbe32(q + 12, ls); pbe32(q + 16, le);
    q[20] = stdSH; q[21] = (uint8_t)base;
    memcpy(q + 22, s, n);
    return p;
}

/* ---- measuring ---------------------------------------------------------- */
static uint32_t last_nonzero(int side)
{
    uint32_t last = 0;
    for (uint32_t i = 0; i < cap_n; i++)
        if (cap[2 * i + side])
            last = i + 1;
    return last;
}
static uint32_t first_nonzero(int side)
{
    for (uint32_t i = 0; i < cap_n; i++)
        if (cap[2 * i + side])
            return i;
    return cap_n;
}
/* frequency from rising zero crossings between frames a and b */
static double freq_of(uint32_t a, uint32_t b)
{
    int n = 0;
    uint32_t first = 0, last = 0;
    for (uint32_t i = a + 1; i < b; i++)
        if (cap[2 * (i - 1)] < 0 && cap[2 * i] >= 0) {
            if (!n) first = i;
            last = i;
            n++;
        }
    return n > 1 ? (double)(n - 1) * SND_RATE / (last - first) : 0;
}

static void play_and_drain(SndChannelPtr c)
{
    while (snd_busy(c)) {
        snd_idle();
        wait_hook();
    }
}

/* ---- callbacks ---------------------------------------------------------- */
static int cb_count;
static uint32_t cb_frame[8];
static int16_t cb_p1[8];
static void native_cb(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cb_count < 8) {
        cb_frame[cb_count] = cap_n;
        cb_p1[cb_count] = cmd->param1;
    }
    cb_count++;
}

/* the double-back: fill the buffer again (value 1000 * fill number) */
static int db_fills;
static Ptr db_bufs[2];
static void db_back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd != SND_DOUBLEBACK)
        return;
    Ptr b = (Ptr)cmd->param2;
    CHECK(b == db_bufs[cmd->param1 & 1], "double-back names its buffer");
    db_fills++;
    for (int k = 0; k < 1000; k++) wr16(b + 16 + 2 * (uint32_t)k, (uint16_t)(1000 * db_fills));
    wr32(b + 4, 1u | (db_fills == 4 ? 4u : 0u));        /* ready; the 4th is the last */
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    uint32_t size = 16u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);
    SetZone(z);
    cap = calloc(2 * CAP_MAX, sizeof(int16_t));
    snd_platform.wait = wait_hook;
    snd_platform.owner = owner_hook;
    snd_output = true;

    /* 1. a format 1 resource, 8-bit at 22050 Hz: a 100 Hz square wave for
     * half a second plays for a second's worth of 22050 frames... at 44.1
     * kHz: twice the frames, and the pitch is kept */
    {
        uint32_t n = 11025;
        uint8_t *s = malloc(n);
        for (uint32_t i = 0; i < n; i++)
            s[i] = (i % 221) < 110 ? 128 + 100 : 128 - 100;
        Handle h = snd_std(s, n, 22050, 1);
        cap_reset();
        CHECK(SndPlay(0, h, false) == noErr, "SndPlay format 1");
        uint32_t len = last_nonzero(0);
        CHECK(len >= 22040 && len <= 22052, "22050 Hz sound lasts %u frames at 44.1 kHz", len);
        double f = freq_of(100, 20000);
        CHECK(f > 99 && f < 101, "pitch kept: %.2f Hz", f);
        CHECK(cap[2 * 500] == 100 * 256 || cap[2 * 500] == -100 * 256, "8-bit offset binary level %d", cap[2 * 500]);
        CHECK(cap[2 * 500] == cap[2 * 500 + 1], "mono to both sides");
        CHECK(snd_channels_open() == 0, "SndPlay's own channel went");
        CHECK((HGetState(h) & kHandleLockedMask) == 0, "the handle's state was restored");
        /* format 2 */
        Handle h2 = snd_std(s, n, 22050, 2);
        cap_reset();
        CHECK(SndPlay(0, h2, false) == noErr, "SndPlay format 2");
        len = last_nonzero(0);
        CHECK(len >= 22040 && len <= 22052, "format 2 lasts %u frames", len);
        free(s);
    }

    /* 2. a channel, an extended header, 16-bit stereo at 44.1 kHz: exact levels */
    SndChannelPtr ch = 0;
    CHECK(SndNewChannel(&ch, sampledSynth, 0, 0) == noErr && ch, "SndNewChannel");
    CHECK(rd16(ch + scQLength) == stdQLength, "qLength %u", rd16(ch + scQLength));
    {
        int16_t fr[2 * 1000];
        for (int i = 0; i < 1000; i++) { fr[2 * i] = 1000; fr[2 * i + 1] = -2000; }
        Ptr hdr = ext_header(fr, 1000, 2, 44100);
        SndCommand b = { bufferCmd, 0, (int32_t)hdr };
        cap_reset();
        CHECK(SndDoCommand(ch, &b, false) == noErr, "bufferCmd");
        play_and_drain(ch);
        CHECK(cap[2 * 10] == 1000 && cap[2 * 10 + 1] == -2000, "16-bit stereo levels %d %d", cap[20], cap[21]);
        CHECK(last_nonzero(0) == 1000, "1000 frames: %u", last_nonzero(0));
        /* 3. channel volume: left half, right a quarter */
        SndCommand v = { volumeCmd, 0, 0x00400080 };
        CHECK(SndDoImmediate(ch, &v) == noErr, "volumeCmd");
        cap_reset();
        SndDoCommand(ch, &b, false);
        play_and_drain(ch);
        CHECK(cap[20] == 500 && cap[21] == -500, "channel volume: %d %d", cap[20], cap[21]);
        Ptr res = NewPtrClear(4);
        SndCommand gv = { getVolumeCmd, 0, (int32_t)res };
        SndDoImmediate(ch, &gv);
        CHECK(rd32(res) == 0x00400080, "getVolumeCmd %08x", rd32(res));
        SndCommand v1 = { volumeCmd, 0, 0x01000100 };
        SndDoImmediate(ch, &v1);
        /* 4. the output volume */
        SetDefaultOutputVolume(0x00800080);
        int32_t ov;
        GetDefaultOutputVolume(&ov);
        CHECK(ov == 0x00800080, "output volume %08x", (unsigned)ov);
        cap_reset();
        SndDoCommand(ch, &b, false);
        play_and_drain(ch);
        CHECK(cap[20] == 500 && cap[21] == -1000, "output volume applied: %d %d", cap[20], cap[21]);
        SetDefaultOutputVolume(0x7fff7fff);
        GetDefaultOutputVolume(&ov);
        CHECK(ov == 0x01000100, "volume clamped: %08x", (unsigned)ov);
        /* 5. rate multiplier 2: half as long */
        SndCommand rm = { rateMultiplierCmd, 0, 0x20000 };
        SndDoImmediate(ch, &rm);
        cap_reset();
        SndDoCommand(ch, &b, false);
        play_and_drain(ch);
        CHECK(last_nonzero(0) == 500, "rate x2: %u frames", last_nonzero(0));
        SndCommand gr = { getRateMultiplierCmd, 0, (int32_t)res };
        SndDoImmediate(ch, &gr);
        CHECK(rd32(res) == 0x20000, "getRateMultiplierCmd %08x", rd32(res));
        rm.param2 = 0x10000;
        SndDoImmediate(ch, &rm);
        /* 6. two buffers queue one after the other, then waitCmd and a callback */
        snd_set_native_callback(ch, native_cb);
        cb_count = 0;
        cap_reset();
        SndCommand w = { waitCmd, 2000, 0 };            /* one second */
        SndCommand cb = { callBackCmd, 42, 7 };
        SndDoCommand(ch, &b, false);
        SndDoCommand(ch, &b, false);
        SndDoCommand(ch, &w, false);
        SndDoCommand(ch, &cb, false);
        play_and_drain(ch);
        CHECK(last_nonzero(0) == 2000, "two buffers back to back: %u", last_nonzero(0));
        CHECK(cb_count == 1 && cb_p1[0] == 42, "callback delivered (%d, %d)", cb_count, cb_p1[0]);
        CHECK(cb_frame[0] >= 2000 + 44100 && cb_frame[0] <= 2000 + 44100 + 1000,
              "callback after the wait: frame %u", cb_frame[0]);
        /* 7. a queue of 128, then queueFull */
        OSErr e = noErr;
        int queued = 0;
        for (int i = 0; i < 200 && e == noErr; i++)
            if ((e = SndDoCommand(ch, &w, true)) == noErr)
                queued++;
        CHECK(e == queueFull && queued == stdQLength, "queueFull after %d", queued);
        SndCommand fl = { flushCmd, 0, 0 }, qu = { quietCmd, 0, 0 };
        SndDoImmediate(ch, &fl);
        SndDoImmediate(ch, &qu);
        CHECK(!snd_busy(ch), "flush + quiet empties the channel");
        /* 8. quietCmd stops a long buffer at once */
        int16_t *longf = malloc(2 * 44100 * 2);
        for (int i = 0; i < 2 * 44100; i++) longf[i] = 3000;
        Ptr lh = ext_header(longf, 44100, 2, 44100);
        SndCommand lb = { bufferCmd, 0, (int32_t)lh };
        cap_reset();
        SndDoCommand(ch, &lb, false);
        for (int i = 0; i < 10; i++) wait_hook();
        SndDoImmediate(ch, &qu);
        for (int i = 0; i < 10; i++) wait_hook();
        CHECK(last_nonzero(0) == 4410, "quietCmd stopped it at %u", last_nonzero(0));
        free(longf);
        /* status */
        SCStatus st;
        CHECK(SndChannelStatus(ch, 24, &st) == noErr && !st.scChannelBusy, "status: not busy");
        CHECK(SndChannelStatus(ch, 4, &st) == paramErr, "short status record");
        /* pause / resume */
        SndCommand pa = { pauseCmd, 0, 0 }, re = { resumeCmd, 0, 0 };
        cap_reset();
        SndDoCommand(ch, &b, false);
        wait_hook();                                        /* 441 frames */
        SndDoImmediate(ch, &pa);
        for (int i = 0; i < 5; i++) wait_hook();
        SndDoImmediate(ch, &re);
        play_and_drain(ch);
        CHECK(last_nonzero(0) == 1000 + 5 * 441 && first_nonzero(0) == 0, "paused for 5 x 441 frames: %u", last_nonzero(0));
        CHECK(SndDoImmediate(ch, &w) == badChannel, "waitCmd cannot be immediate");
    }
    CHECK(SndDisposeChannel(ch, true) == noErr, "dispose");
    CHECK(SndDoCommand(ch, &(SndCommand){ nullCmd, 0, 0 }, true) == badChannel, "disposed channel refused");

    /* 9. the square wave synthesizer: A (69) for half a second is 440 Hz */
    {
        SndChannelPtr sq = 0;
        CHECK(SndNewChannel(&sq, squareWaveSynth, 0, 0) == noErr, "square channel");
        SndCommand t = { timbreCmd, 254, 0 }, n = { freqDurationCmd, 1000, 69 };
        SndDoImmediate(sq, &t);
        cap_reset();
        SndDoCommand(sq, &n, false);
        play_and_drain(sq);
        uint32_t len = last_nonzero(0);
        CHECK(len >= 22049 && len <= 22050, "note lasts half a second: %u", len);
        double f = freq_of(0, len);
        CHECK(f > 439.5 && f < 440.5, "A is 440 Hz: %.2f", f);
        CHECK(cap[2 * 10] == 8191 || cap[2 * 10] == -8191, "square at a quarter of full scale: %d", cap[20]);
        /* middle C, soft, with amplitude in param2's high byte */
        SndCommand t0 = { timbreCmd, 0, 0 }, c4 = { freqDurationCmd, 400, (int32_t)(128u << 24 | 60) };
        SndDoImmediate(sq, &t0);
        cap_reset();
        SndDoCommand(sq, &c4, false);
        play_and_drain(sq);
        f = freq_of(0, last_nonzero(0));
        CHECK(f > 261 && f < 262.3, "middle C %.2f", f);
        int peak = 0;
        for (uint32_t i = 0; i < cap_n; i++) if (abs(cap[2 * i]) > peak) peak = abs(cap[2 * i]);
        CHECK(peak > 3900 && peak < 4200, "amplitude 128: peak %d", peak);
        /* a frequency in Hz (above 127) and restCmd */
        SndCommand hz = { freqDurationCmd, 200, 1000 }, rest = { restCmd, 200, 0 };
        cap_reset();
        SndDoCommand(sq, &rest, false);
        SndDoCommand(sq, &hz, false);
        play_and_drain(sq);
        CHECK(first_nonzero(0) >= 4409 && first_nonzero(0) <= 4411, "rest of 0.1 s: %u", first_nonzero(0));
        f = freq_of(first_nonzero(0), last_nonzero(0));
        CHECK(f > 998 && f < 1002, "1000 Hz: %.1f", f);
        SndDisposeChannel(sq, false);
    }

    /* 10. a wave table */
    {
        SndChannelPtr wt = 0;
        SndNewChannel(&wt, waveTableSynth, 0, 0);
        Ptr tab = NewPtr(512);
        for (int i = 0; i < 512; i++) wr8(tab + (uint32_t)i, i < 256 ? 200 : 56);
        SndCommand wc = { waveTableCmd, 512, (int32_t)tab }, n = { freqDurationCmd, 200, 81 };   /* A5 880 Hz */
        SndDoCommand(wt, &wc, false);
        cap_reset();
        SndDoCommand(wt, &n, false);
        play_and_drain(wt);
        double f = freq_of(0, last_nonzero(0));
        CHECK(f > 879 && f < 881, "wave table at 880 Hz: %.1f", f);
        CHECK(cap[2 * 5] == (72 << 8) / 4, "wave table level %d", cap[10]);
        SndDisposeChannel(wt, true);
    }

    /* 11. an instrument (soundCmd) played as notes, looping */
    {
        SndChannelPtr in = 0;
        SndNewChannel(&in, sampledSynth, 0, 0);
        uint8_t s[2205];
        for (int i = 0; i < 2205; i++) s[i] = (i % 100) < 50 ? 200 : 56;   /* 441 Hz at 44.1 kHz */
        Ptr hdr = std_header(s, 2205, 44100, 1000, 2000, 69);
        SndCommand sc = { soundCmd, 0, (int32_t)hdr }, n = { freqDurationCmd, 2000, 69 };
        SndDoCommand(in, &sc, false);
        cap_reset();
        SndDoCommand(in, &n, false);
        play_and_drain(in);
        uint32_t len = last_nonzero(0);
        CHECK(len >= 44090 && len <= 44100, "looped note held for a second: %u", len);
        double f = freq_of(0, len);
        CHECK(f > 440 && f < 442, "base note plays at its own pitch: %.1f", f);
        SndCommand up = { freqDurationCmd, 1000, 81 };       /* an octave up */
        cap_reset();
        SndDoCommand(in, &up, false);
        play_and_drain(in);
        f = freq_of(0, last_nonzero(0));
        CHECK(f > 880 && f < 884, "an octave up: %.1f", f);
        /* background music, as Death Keeps Time has it: all of the sound, round and round, quietly, until quietCmd */
        hdr = std_header(s, 2200, 44100, 0, 2200, 60);
        SndCommand mus = { soundCmd, 0, (int32_t)hdr }, vol = { volumeCmd, 0, 65 << 16 | 65 }, go = { freqCmd, 0, 60 }, hush = { quietCmd, 0, 0 };
        SndDoImmediate(in, &vol), SndDoImmediate(in, &mus), SndDoImmediate(in, &go);
        cap_reset();
        mix_some(44100);
        CHECK(last_nonzero(0) == 44100, "the tune goes on: %u", last_nonzero(0));
        int top = 0;
        for (int i = 0; i < 44100; i++) top = MAX(top, abs(cap[2 * i]));
        CHECK(top > (72 << 8) * 60 / 256 && top < (72 << 8) * 70 / 256, "a quarter as loud: %d", top);
        SndDoImmediate(in, &hush);
        cap_reset();
        mix_some(2000);
        CHECK(last_nonzero(0) == 0, "and stops");
        SndDisposeChannel(in, true);
    }

    /* 12. errors */
    {
        uint8_t s[64] = {0};
        Handle h = snd_std(s, 64, 22050, 1);
        pbe16(P(h), 3);
        CHECK(SndPlay(0, h, false) == badFormat, "format 3");
        pbe16(P(h), 1);
        P(h)[20 + 20] = cmpSH;                               /* compressed: the extended fields are missing */
        CHECK(SndPlay(0, h, false) == noErr, "a bad header is ignored as the command runs");
        Handle mace = NewHandleClear(20 + 64 + 64);
        uint8_t *p = P(mace);
        pbe16(p, 1); pbe16(p + 2, 1); pbe16(p + 4, sampledSynth); pbe16(p + 10, 1);
        pbe16(p + 12, 0x8000 | bufferCmd); pbe32(p + 16, 20);
        uint8_t *hd = p + 20;
        pbe32(hd + 4, 1); pbe32(hd + 8, 22050u << 16); hd[20] = cmpSH; pbe32(hd + 22, 64);
        pbe32(hd + 40, ('M' << 24) | ('A' << 16) | ('C' << 8) | '3'); pbe16(hd + 56, 3); pbe16(hd + 62, 8);
        cap_reset();
        CHECK(SndPlay(0, mace, false) == noErr && last_nonzero(0) == 0, "MACE is not played");
        pbe16(P(h) + 16, 0); pbe16(P(h) + 18, 0x7000);           /* offset past the end */
        CHECK(SndPlay(0, h, false) == badFormat, "offset outside the resource");
        CHECK(SndPlay(0, 0, false) == nilHandleErr, "nil handle");
        CHECK(SndPlay(0, h, true) == badChannel, "async needs a channel");
        SndChannelPtr bad = 0;
        CHECK(SndNewChannel(&bad, 9, 0, 0) == resProblem, "unknown synthesizer");
        CHECK(SndDisposeChannel(0x12345, true) == badChannel, "not a channel");
        /* sixteen channels at most */
        SndChannelPtr many[17] = {0};
        int ok = 0;
        for (int i = 0; i < 17; i++)
            if (SndNewChannel(&many[i], 0, 0, 0) == noErr) ok++;
        CHECK(ok == 16, "16 channels: %d", ok);
        /* 13. a program ends: its channels go */
        current_owner = 8;
        SndChannelPtr other = 0;
        CHECK(SndNewChannel(&other, 0, 0, 0) == notEnoughHardwareErr, "17th refused");
        snd_owner_ended(7);
        CHECK(snd_channels_open() == 0, "owner 7's channels gone: %d left", snd_channels_open());
        CHECK(SndNewChannel(&other, 0, 0, 0) == noErr, "room again");
        snd_owner_ended(8);
    }
    CHECK(SndSoundManagerVersion() >> 24 == 3, "version 3");

    /* 14. random resources and commands: nothing may read outside guest
     * memory or crash (ASan/UBSan) */
    {
        capturing = false;
        srand(9);
        SndChannelPtr fc = 0;
        SndNewChannel(&fc, sampledSynth, 0, 0);
        for (int it = 0; it < 20000; it++) {
            Size n = 4 + rand() % 200;
            Handle h = NewHandle(n);
            uint8_t *p = P(h);
            for (Size i = 0; i < n; i++) p[i] = (uint8_t)rand();
            if (rand() % 2) { pbe16(p, (uint16_t)(1 + rand() % 2)); if (n > 4) pbe16(p + 2, (uint16_t)(rand() % 3)); }
            SndPlay(fc, h, true);
            SndCommand rc = { (uint16_t)(rand() % 100), (int16_t)rand(), (int32_t)((uint32_t)rand() << 1 ^ (uint32_t)rand()) };
            if (rc.cmd != waitCmd && rc.cmd != freqDurationCmd && rc.cmd != restCmd)
                SndDoImmediate(fc, &rc);
            mix_some(64);
            if (it % 50 == 0) {
                SndCommand q = { quietCmd, 0, 0 }, f = { flushCmd, 0, 0 };
                SndDoImmediate(fc, &f);
                SndDoImmediate(fc, &q);
            }
            snd_idle();
            DisposeHandle(h);           /* (a real program keeps it until the sound is over) */
            if (it % 50 == 0) {
                SndCommand q = { quietCmd, 0, 0 }, f = { flushCmd, 0, 0 };
                SndDoImmediate(fc, &f);
                SndDoImmediate(fc, &q);
            }
        }
        SndDisposeChannel(fc, true);
        capturing = true;
        CHECK(snd_channels_open() == 0, "fuzz: channels closed");
    }

    /* 14b. SndPlayDoubleBuffer: 16-bit mono at 44.1 kHz, 1000 frames per
     * buffer, refilled from the double-back (a native callback here) with
     * the buffer's number of fills; the fourth fill is the last */
    {
        SndChannelPtr db = 0;
        SndNewChannel(&db, sampledSynth, 0, 0);
        Ptr hdr = NewPtrClear(24);
        Ptr bufs[2];
        for (int i = 0; i < 2; i++) {
            bufs[i] = NewPtrClear(16 + 2000);
            wr32(bufs[i], 1000);
            for (int k = 0; k < 1000; k++) wr16(bufs[i] + 16 + 2 * (uint32_t)k, (uint16_t)(1000 * (i + 1)));
            wr32(bufs[i] + 4, 1);                           /* dbBufferReady */
            wr32(hdr + 12 + 4 * (uint32_t)i, bufs[i]);
        }
        wr16(hdr, 1); wr16(hdr + 2, 16); wr16(hdr + 4, 0); wr32(hdr + 8, 44100u << 16);
        db_fills = 2;
        db_bufs[0] = bufs[0]; db_bufs[1] = bufs[1];
        snd_set_native_callback(db, db_back);
        cap_reset();
        CHECK(SndPlayDoubleBuffer(db, hdr) == noErr, "SndPlayDoubleBuffer");
        play_and_drain(db);
        CHECK(last_nonzero(0) == 4000, "four buffers, back to back: %u", last_nonzero(0));
        int gaps = 0;
        for (uint32_t i = 0; i < 4000; i++) if (!cap[2 * i]) gaps++;
        CHECK(gaps == 0, "no gaps between buffers (%d silent frames)", gaps);
        CHECK(cap[2 * 500] == 1000 && cap[2 * 1500] == 2000 && cap[2 * 2500] == 3000 && cap[2 * 3500] == 4000,
              "the refilled data plays: %d %d %d %d", cap[1000], cap[3000], cap[5000], cap[7000]);
        wr16(hdr + 4, (uint16_t)-1);
        CHECK(SndPlayDoubleBuffer(db, hdr) == badFormat, "compressed double buffers refused");
        SndDisposeChannel(db, true);
        Handle h = snd_std((const uint8_t *)"\x80\x80", 2, 22050, 1);
        int32_t off = 0;
        CHECK(GetSoundHeaderOffset(h, &off) == noErr && off == 20, "GetSoundHeaderOffset %d", off);
    }

    /* 15. HDMI audio: IEC 958 subframes, checked against an independent
     * reading of the layout (alsa-lib's: bits 4-27 sample, 30 status, 31
     * even parity of 4-30, preamble Z 8 / X 2 / Y 4) */
    {
        struct iec958 s;
        iec958_init(&s, 44100);
        CHECK(s.status[0] == 0x04 && s.status[3] == 0x00 && s.status[4] == 0x02, "channel status bytes");
        int16_t in[2 * 400];
        uint32_t out[2 * 400];
        srand(3);
        for (int i = 0; i < 800; i++) in[i] = (int16_t)(rand() - RAND_MAX / 2);
        in[0] = -1; in[1] = 0x1234;
        iec958_pack(&s, in, out, 400);
        int bad = 0;
        for (int i = 0; i < 400; i++)
            for (int ch = 0; ch < 2; ch++) {
                uint32_t w = out[2 * i + ch];
                int k = i % 192;
                uint32_t want = ((uint32_t)(uint16_t)in[2 * i + ch]) << 12;
                if (s.status[k / 8] & (1 << (k % 8))) want |= 1u << 30;
                int ones = 0;
                for (int b = 4; b <= 30; b++) ones += (want >> b) & 1;
                if (ones & 1) want |= 1u << 31;
                want |= ch ? 4 : k == 0 ? 8 : 2;
                if (w != want) bad++;
                int par = 0;
                for (int b = 4; b <= 31; b++) par += (w >> b) & 1;
                if (par & 1) bad++;
            }
        CHECK(!bad, "IEC 958 subframes: %d wrong", bad);
        CHECK((out[2 * 192] & 15) == 8 && (out[2 * 191] & 15) == 2 && (out[1] & 15) == 4, "block starts every 192 frames");
        CHECK(hdmi_audio_n(44100) == 5644 && hdmi_audio_n(48000) == 6144, "N %u", hdmi_audio_n(44100));
        CHECK(hdmi_audio_cts(148500, 44100) == 148478, "CTS %u", hdmi_audio_cts(148500, 44100));
        CHECK(hdmi_audio_cts(148500, 48000) == 148500, "CTS 48k %u", hdmi_audio_cts(148500, 48000));
        uint32_t n, m;
        hdmi_mai_ratio(108000000, 44100, &n, &m);
        CHECK(n == 120000 && m == 49, "MAI ratio %u/%u", n, m);
        hdmi_mai_ratio(108000000, 48000, &n, &m);
        CHECK((uint64_t)n * 48000 == 108000000ull * m, "MAI ratio 48k %u/%u", n, m);
    }

    printf("test_sound: %d checks, %d failures\n", checks, fails);
    if (!fails)
        printf("test_sound: all passed\n");
    return fails != 0;
}
