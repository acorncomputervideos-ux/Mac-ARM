#pragma once
/*
 * Earshot - the player (original code; docs/EARSHOT.md). One MP3 at a
 * time, from the disk or as it comes over the network: `cb` holds a
 * stretch of the file, from cb_base on. A jump inside it is only a jump;
 * one outside it opens the file, or asks the server, at the new place.
 * When the line drops, it is asked again from where it stopped.
 *
 * The sound goes to the Sound Manager's double buffers, which are filled
 * from the double-back callback whenever this program waits, so it goes
 * on under menus and dialogs (as in Jukebox).
 */
enum { CB_MAX = 6 << 20, CB_BEHIND = 1 << 20, BUF_FRAMES = 12288, FIFO = 8192 };
enum { P_STOPPED, P_OPENING, P_PLAYING, P_PAUSED, P_FAILED };

static struct {
    int state;
    bool pause_first;                   /* be ready, but silent (put there by the last visit) */
    bool net, over, starved;            /* over: the end has been heard */
    char url[1024];
    char why[200];
    int16_t ref;                        /* the file, open; 0: none */
    int64_t total;                      /* bytes; 0: not known */
    int32_t sound;                      /* where the MP3 begins, after the tag */
    uint32_t ms, len;                   /* the last jump went here; its length; 0: not known */
    uint32_t want;                      /* to go here once it is known how */
    int rate, percent;                  /* percent: 100 is its own speed */
    int64_t gone;                       /* frames of the sound used since the last jump */
    uint32_t gen;
    bool has_toc;
    uint8_t toc[100];
    int tries;
    uint32_t again;                     /* when to ask the server again */
} pl = { .percent = 100 };

static Ptr cb_mem;
static uint8_t *cb;
static int cb_n, cb_r;                  /* held, and read, from cb_base */
static int64_t cb_base;
static struct fetch aud;
static bool aud_ranged;                 /* the server knows about beginning in the middle */
static int64_t aud_from, aud_drop;      /* asked from; bytes to throw away, when it doesn't */

static struct mp3_decoder mp3d;
static int16_t fifo[FIFO * 2];
static int fifo_n, fifo_at;             /* frames */
static struct stretch st;
static int16_t made[4800 * 2];          /* a step of the stretch */
static int made_n, made_at;

static SndChannelPtr chan;
static Ptr dbl_hdr, dbl_buf[2];
static int out_rate, play_buf = -1;
static uint32_t play_tick, bframes[2], bgen[2];
static uint32_t bms[2];                 /* where in the sound each buffer begins */
static int bpercent[2];
static int volume = 220;                /* of 256 */
static int loud;                        /* of the last buffer made, for the little bars */

/* ---- more of it ---- */
static bool aud_headed(struct fetch *f)
{
    if (f->h.status == 206) {
        aud_ranged = true;
        aud_drop = 0;
        if (f->h.length >= 0)
            pl.total = aud_from + f->h.length;
        return true;
    }
    if (f->h.status != 200) {
        ksnprintf(pl.why, sizeof pl.why, f->h.status == 404 || f->h.status == 410 ? "The show has taken this episode away." : "The server said no (%d).", f->h.status);
        return false;
    }
    if (bw_starts(f->h.ctype, strlen(f->h.ctype), "text/html")) {
        ksnprintf(pl.why, sizeof pl.why, "The server sent a web page instead of the episode.");
        return false;
    }
    aud_drop = aud_from;
    if (f->h.length >= 0)
        pl.total = f->h.length;
    return true;
}
static bool aud_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    int skip = (int)MIN(aud_drop, (int64_t)n);
    aud_drop -= skip;
    n -= skip;
    if (n > CB_MAX - cb_n)
        return false;                   /* (net_pump saw to it that there is room) */
    memcpy(cb + cb_n, d + skip, (size_t)n);
    cb_n += n;
    pl.tries = 0;
    return true;
}
static void net_ask(int64_t from)
{
    static char range[60];
    fetch_stop(&aud);
    aud.headed = aud_headed;
    aud.take = aud_take;
    fetch_ready(&aud, pl.url, NULL, "audio/mpeg, audio/*;q=0.8, */*;q=0.5");
    aud_from = from;
    aud_drop = 0;
    if (from) {
        ksnprintf(range, sizeof range, "Range: bytes=%lld-\r\n", (long long)from);
        aud.extra = range;
    }
    fetch_ask(&aud);
}
static void make_room(void)             /* what was heard a while ago goes */
{
    if (cb_r > CB_BEHIND && cb_n > CB_MAX - 262144) {
        int k = cb_r - CB_BEHIND;
        memmove(cb, cb + k, (size_t)(cb_n - k));
        cb_base += k, cb_n -= k, cb_r -= k;
    }
}
static bool all_here(void) { return pl.total > 0 && cb_base + cb_n >= pl.total; }
static void more(void)
{
    if (!cb || pl.state == P_STOPPED || pl.state == P_FAILED)
        return;
    make_room();
    if (!pl.net) {
        while (pl.ref && !all_here() && cb_n - cb_r < 262144 && CB_MAX - cb_n >= 131072) {
            int32_t k = 131072;
            OSErr e = FSRead(pl.ref, &k, cb + cb_n);
            cb_n += MAX(k, 0);
            if (e || k <= 0) {
                pl.total = cb_base + cb_n;      /* it is shorter than it was said to be */
                break;
            }
        }
        return;
    }
    if (F_BUSY(&aud)) {
        for (int i = 0; i < 6 && F_BUSY(&aud); i++) {
            if (CB_MAX - cb_n < 300000) {       /* full: the server can wait */
                aud.since = TickCount();
                return;
            }
            uint32_t had = aud.got;
            fetch_step(&aud);
            if (aud.got == had)
                break;
        }
        return;
    }
    if (all_here())
        return;
    if (aud.state == F_DONE && !aud.cut && !pl.total && aud.got) {
        pl.total = cb_base + cb_n;              /* it never said how long it was: now we know */
        return;
    }
    if (pl.why[0]) {
        if (cb_n - cb_r < 4096 || pl.state == P_OPENING)
            pl.state = P_FAILED;
        return;
    }
    if ((int32_t)(TickCount() - pl.again) < 0)
        return;
    if (pl.tries > 5) {
        ksnprintf(pl.why, sizeof pl.why, "%s", aud.why[0] ? aud.why : "The connection was lost.");
        return;
    }
    pl.again = TickCount() + 60u * (uint32_t)(1 << MIN(pl.tries, 4)) - 40;
    if (pl.tries++ || aud.state == F_DONE || aud.state == F_FAILED)
        net_ask(cb_base + cb_n);
}

/* ---- sound out of it ---- */
static void fresh_sound(uint32_t ms)
{
    mp3_init(&mp3d);
    fifo_n = fifo_at = made_n = made_at = 0;
    if (pl.rate)
        st_start(&st, pl.rate);
    pl.ms = ms;
    pl.gone = 0;
    pl.gen++;
    pl.over = false;
    pl.starved = false;
}
static void to_place(int64_t at)        /* a place in the file */
{
    if (at >= cb_base && at < cb_base + cb_n) {
        cb_r = (int)(at - cb_base);
        return;
    }
    cb_base = at;
    cb_n = cb_r = 0;
    pl.why[0] = 0;
    pl.tries = 0;
    if (pl.net)
        net_ask(at);
    else
        SetFPos(pl.ref, fsFromStart, (int32_t)at);
}
static void go_to(uint32_t ms)
{
    if (pl.state == P_OPENING) {
        pl.want = ms;
        return;
    }
    if (pl.state != P_PLAYING && pl.state != P_PAUSED)
        return;
    if (pl.len && ms + 500 > pl.len)
        ms = pl.len > 500 ? pl.len - 500 : 0;
    if (!pl.len || !pl.total)
        return;
    int64_t span = pl.total - pl.sound, at;
    if (pl.has_toc) {
        int pct = (int)((uint64_t)ms * 100 / pl.len), a = pl.toc[pct], b = pct < 99 ? pl.toc[pct + 1] : 256;
        int64_t fine = (int64_t)ms * 100000 / pl.len % 1000;
        at = ((int64_t)a * 1000 + (b - a) * fine) * span / 256000;
    } else {
        at = (int64_t)ms * span / pl.len;
    }
    to_place(pl.sound + at);
    fresh_sound(ms);
}
/* What it is, from its first bytes. true: it is known. */
static bool learn(void)
{
    struct mp3_header h;
    struct mp3_info x;
    if (!pl.sound && cb_n >= 10 && !memcmp(cb, "ID3", 3)) {
        pl.sound = (int32_t)((uint32_t)(cb[6] & 127) << 21 | (uint32_t)(cb[7] & 127) << 14 | (uint32_t)(cb[8] & 127) << 7 | (cb[9] & 127)) + 10;
        if (pl.net && pl.sound > 400000)
            to_place(pl.sound);
        else
            cb_r = pl.sound;
    }
    int have = cb_n - cb_r;
    if (have < 16384 && !all_here())
        return false;
    if (have < 8)
        goto no;
    const uint8_t *p = cb + cb_r;
    if (!memcmp(p + 4, "ftyp", 4) || (p[0] == 0xff && (p[1] & 0xf6) == 0xf0)) {
        ksnprintf(pl.why, sizeof pl.why, "This show sends its sound as AAC, and Earshot plays only MP3.");
        pl.state = P_FAILED;
        return false;
    }
    int o = mp3_find(p, MIN(have, 200000), &h);
    if (o < 0) {
        if (have < 200000 && !all_here())
            return false;
        goto no;
    }
    pl.sound = (int32_t)(cb_base + cb_r + o);
    cb_r += o;
    pl.rate = h.rate;
    pl.len = pl.total && h.bitrate ? (uint32_t)((pl.total - pl.sound) * 8 / h.bitrate) : 0;
    pl.has_toc = false;
    if (mp3_xing(p + o, have - o, &x)) {
        if (x.frames)
            pl.len = (uint32_t)((uint64_t)x.frames * (uint32_t)h.samples * 1000 / (uint32_t)h.rate);
        for (const uint8_t *q = p + o + 4; q < p + o + 64 && q + 120 < p + have; q++)
            if (!memcmp(q, "Xing", 4) && (q[7] & 4)) {
                memcpy(pl.toc, q + 8 + ((q[7] & 1) ? 4 : 0) + ((q[7] & 2) ? 4 : 0), 100);
                pl.has_toc = true;
                break;
            }
    }
    return true;
no:
    ksnprintf(pl.why, sizeof pl.why, "That isn't sound Earshot can play. It plays MP3.");
    pl.state = P_FAILED;
    return false;
}
/* Another frame of the MP3 into the queue; false: none is to be had now. */
static bool next_frame(void)
{
    static int16_t pcm[MP3_MAX_SAMPLES * 2];
    struct mp3_header h;
    for (int turn = 0; turn < 40; turn++) {
        int have = MIN(cb_n - cb_r, 65536), o;
        if (have < MP3_MAX_FRAME * 2 && !pl.net && !all_here())
            more(), have = MIN(cb_n - cb_r, 65536);
        if (have < 4)
            break;
        if (!all_here() && have < MP3_MAX_FRAME * 2)
            return false;
        if ((o = mp3_find(cb + cb_r, have, &h)) < 0) {
            cb_r += MAX(have - 3, 1);
            continue;
        }
        if (o + h.bytes > have) {
            if (all_here())
                cb_r = cb_n;
            else
                cb_r += o;
            break;
        }
        int n = mp3_decode(&mp3d, cb + cb_r + o, h.bytes, pcm, &h);
        cb_r += o + h.bytes;
        if (n <= 0 || h.rate != pl.rate)        /* (an advertisement put in at another rate is passed over, not played as chipmunks) */
            continue;
        if (fifo_at) {
            memmove(fifo, fifo + fifo_at * 2, (size_t)(fifo_n - fifo_at) * 4);
            fifo_n -= fifo_at, fifo_at = 0;
        }
        n = MIN(n, FIFO - fifo_n);
        memcpy(fifo + fifo_n * 2, pcm, (size_t)n * 4);
        fifo_n += n;
        return true;
    }
    if (all_here() && cb_r >= cb_n - 4)
        cb_r = cb_n;
    return false;
}
static uint32_t used_ms(void) { return pl.ms + (pl.rate ? (uint32_t)(pl.gone * 1000 / pl.rate) : 0); }
/* Up to `most` frames, at the speed chosen. */
static int produce(int16_t *o, int most)
{
    int n = 0;
    while (n < most) {
        if (made_at < made_n) {
            int k = MIN(made_n - made_at, most - n);
            memcpy(o + n * 2, made + made_at * 2, (size_t)k * 4);
            made_at += k, n += k;
            continue;
        }
        int need = pl.percent == 100 ? 1 : st_wants(pl.rate, pl.percent);
        while (fifo_n - fifo_at < need && next_frame())
            ;
        int have = fifo_n - fifo_at;
        if (!have || (have < need && !(all_here() && cb_r >= cb_n)))
            break;
        if (pl.percent == 100 || have < need) {
            int k = MIN(have, most - n);
            memcpy(o + n * 2, fifo + fifo_at * 2, (size_t)k * 4);
            fifo_at += k, n += k, pl.gone += k;
            continue;
        }
        int used = st_step(&st, fifo + fifo_at * 2, pl.percent, made);
        fifo_at += used, pl.gone += used;
        made_n = st_makes(pl.rate), made_at = 0;
    }
    return n;
}
static void fill(int i)
{
    if (!dbl_buf[i])
        return;
    static int16_t pcm[BUF_FRAMES * 2];
    uint8_t *b = Gn(dbl_buf[i], 16 + BUF_FRAMES * 4);
    int16_t *o = (int16_t *)(b + 16);
    int n = 0;
    bms[i] = used_ms();
    bgen[i] = pl.gen;
    bpercent[i] = pl.percent;
    if (pl.net && pl.state == P_PLAYING)
        more();
    if (pl.state == P_PLAYING && !pl.over) {
        if (pl.starved && (cb_n - cb_r > 65536 || all_here() || pl.why[0]))
            pl.starved = false;         /* a few seconds are in hand again */
        if (!pl.starved)
            n = produce(pcm, BUF_FRAMES);
        if (n < BUF_FRAMES && !pl.starved) {
            if (all_here() && cb_r >= cb_n)
                pl.over = true;
            else
                pl.starved = true;
        }
    }
    int top = 0;
    for (int k = 0; k < n * 2; k++) {
        top = ABS(pcm[k]) > top ? ABS(pcm[k]) : top;
        o[k] = (int16_t)__builtin_bswap16((uint16_t)pcm[k]);
    }
    loud = top;
    if (!n)                             /* a short silence keeps the channel going */
        memset(o, 0, 1024 * 4), n = 1024;
    bframes[i] = (uint32_t)n;
    wr32(dbl_buf[i], (uint32_t)n);
    wr32(dbl_buf[i] + 4, 1);            /* dbBufferReady */
}
static void snd_back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd != SND_DOUBLEBACK)
        return;
    int i = cmd->param1 & 1;
    play_buf = i ^ 1;
    play_tick = TickCount();
    fill(i);
}
static void stop_output(void)
{
    if (chan)
        SndDisposeChannel(chan, true);
    chan = 0;
    out_rate = 0;
    play_buf = -1;
}
static void set_volume(int v)
{
    volume = MIN(MAX(v, 0), 256);
    SndCommand c = { volumeCmd, 0, (int32_t)((uint32_t)volume << 16 | (uint32_t)volume) };
    if (chan)
        SndDoImmediate(chan, &c);
}
static bool start_output(void)
{
    stop_output();
    for (int i = 0; i < 2; i++)
        if (!dbl_buf[i] && !(dbl_buf[i] = NewPtrClear(16 + BUF_FRAMES * 4)))
            return false;
    if (!dbl_hdr && !(dbl_hdr = NewPtrClear(24)))
        return false;
    if (SndNewChannel(&chan, sampledSynth, 0, 0) != noErr) {
        chan = 0;
        return false;
    }
    SndSetNativeCallBack(chan, snd_back);
    set_volume(volume);
    wr16(dbl_hdr, 2);
    wr16(dbl_hdr + 2, 16);
    wr16(dbl_hdr + 4, 0);
    wr16(dbl_hdr + 6, 0);
    wr32(dbl_hdr + 8, (uint32_t)pl.rate << 16);
    wr32(dbl_hdr + 12, dbl_buf[0]);
    wr32(dbl_hdr + 16, dbl_buf[1]);
    wr32(dbl_hdr + 20, 0);
    fill(0);
    fill(1);
    out_rate = pl.rate;
    play_buf = 0;
    play_tick = TickCount();
    if (SndPlayDoubleBuffer(chan, dbl_hdr) != noErr) {
        stop_output();
        return false;
    }
    return true;
}
/* Where the sound being heard is. */
static uint32_t heard_ms(void)
{
    if (pl.state == P_OPENING)
        return pl.want;
    if (play_buf < 0 || !out_rate || bgen[play_buf] != pl.gen)
        return pl.ms;
    uint32_t d = MIN((TickCount() - play_tick) * (uint32_t)out_rate / 60, bframes[play_buf]);
    uint32_t t = bms[play_buf] + (uint32_t)((uint64_t)d * 10 * (uint32_t)bpercent[play_buf] / (uint32_t)out_rate);
    return pl.len && t > pl.len ? pl.len : MIN(t, used_ms());
}

/* ---- for the program ---- */
static void play_stop(void)
{
    fetch_stop(&aud);
    if (pl.ref)
        FSClose(pl.ref);
    pl.ref = 0;
    stop_output();
    pl.state = P_STOPPED;
}
/* path: the file, or NULL: it comes from url. It begins at ms, or waits there. */
static bool play_start(const char *path, const char *url, uint32_t ms, bool wait)
{
    play_stop();
    if (!cb_mem && (cb_mem = NewPtr(CB_MAX)) != 0)
        cb = Gn(cb_mem, CB_MAX);
    pl.why[0] = 0;
    pl.pause_first = wait;
    pl.want = ms;
    pl.total = 0;
    pl.sound = 0;
    pl.len = 0;
    pl.rate = 0;
    pl.tries = 0;
    pl.again = 0;
    cb_base = 0;
    cb_n = cb_r = 0;
    fresh_sound(ms);
    if (!cb) {
        ksnprintf(pl.why, sizeof pl.why, "There isn't enough memory to play it.");
        pl.state = P_FAILED;
        return false;
    }
    pl.net = !path;
    ksnprintf(pl.url, sizeof pl.url, "%s", url);
    if (path) {
        FSSpec s;
        int32_t n = 0;
        if (NFPathToSpec(path, &s) || FSpOpenDF(&s, fsRdPerm, &pl.ref)) {
            pl.ref = 0;
            pl.state = P_STOPPED;
            return false;
        }
        GetEOF(pl.ref, &n);
        pl.total = n;
    } else {
        net_ask(0);
    }
    pl.state = P_OPENING;
    return true;
}
static void play_step(void)             /* every tick */
{
    more();
    if (pl.state != P_OPENING || !learn())
        return;
    bool wait = pl.pause_first;
    uint32_t ms = pl.want;
    pl.state = P_PAUSED;
    fresh_sound(0);
    if (ms > 2000)
        go_to(ms);
    pl.state = wait ? P_PAUSED : P_PLAYING;
    if (!wait && !start_output()) {
        ksnprintf(pl.why, sizeof pl.why, "The sound can't be started.");
        pl.state = P_FAILED;
    }
}
static void play_pause(void)
{
    if (pl.state == P_OPENING) {
        pl.pause_first = !pl.pause_first;
    } else if (pl.state == P_PLAYING) {
        go_to(heard_ms());              /* what waits in the buffers is made again */
        pl.state = P_PAUSED;
        stop_output();
    } else if (pl.state == P_PAUSED) {
        pl.state = P_PLAYING;
        if (!start_output())
            pl.state = P_PAUSED;
    }
}
static void play_speed(int percent)
{
    uint32_t at = heard_ms();
    if (percent == pl.percent)
        return;
    pl.percent = percent;
    if (pl.state == P_PLAYING || pl.state == P_PAUSED)
        go_to(at);
}
