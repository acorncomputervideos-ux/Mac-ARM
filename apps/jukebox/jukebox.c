/*
 * Jukebox - a native Ninefold music player (original code and design).
 *
 * A library of the MP3 and WAV files on the card (the Music folder, and any
 * others added), with their tags read; songs, artists and albums to
 * browse, a search field, playlists; internet radio (Shoutcast/Icecast
 * MP3 streams over plain HTTP, with the station directory at
 * radio-browser.info searched by name or genre); and visualisers that
 * move with the music, in the window or full screen.
 *
 * The sound: src/media/mp3.c decodes (integers only), into the Sound
 * Manager's double buffers at the file's own rate; the buffers are
 * refilled from the double-back callback, which the Event Manager calls
 * whenever this program waits, so music keeps going under menus and
 * dialogs. What is playing is kept a second longer in a ring for the
 * visualisers, which look at the part being heard (by the clock).
 *
 * Files: meta.c (tags, station lists, ICY metadata: no Toolbox calls),
 * visuals.c (FFT and pictures), apps/browser/core.c (URLs, HTTP heads).
 * docs/MUSIC.md describes it.
 */
#include "ninefold.h"

#define MP3_NO_STRING
#include "media/mp3.c"
#include "kernel/macroman.c"
#include "../browser/core.c"
#include "meta.c"
#include "visuals.c"

/* ---- resources and menus ---- */
#define MBAR_ID 128
#define ALRT_ABOUT 128
#define ALRT_NOTE 129                   /* "^0" with an OK button */
#define DLOG_ASK 130                    /* "^0" above a text field; OK, Cancel */
enum { M_APPLE = 128, M_FILE, M_EDIT, M_CONTROLS, M_RADIO, M_VISUALS };
enum { I_ABOUT = 1 };
enum { I_ADD = 1, I_RESCAN, I_F1, I_NEWPL, I_RENAMEPL, I_DELPL, I_F2, I_QUIT };
enum { I_UNDO = 1, I_E1, I_CUT, I_COPY, I_PASTE, I_CLEAR, I_SELALL };
enum { I_PLAY = 1, I_NEXT, I_PREV, I_C1, I_SHUFFLE, I_REPEAT_OFF, I_REPEAT_ALL, I_REPEAT_ONE, I_C2, I_VOLUP, I_VOLDOWN };
enum { I_FIND = 1, I_ADDURL, I_KEEP, I_FORGET, I_R1, I_BYNAME, I_BYGENRE };
enum { I_SHOWVIS = 1, I_FULL, I_V1, I_VIS0 };

/* ---- layout ---- */
#define SIDE_W 168
#define TOP_H 70
#define BOT_H 26
#define HEAD_H 19
#define ROW_H 18
#define SB_W 15

/* ---- the library ---- */
#define MAX_SONGS 3000
#define PATH_MAX_ 160

struct song {
    char path[PATH_MAX_];
    char title[JB_TITLE];
    char artist[JB_NAME];
    char album[JB_NAME];
    char genre[24];
    uint16_t track, year;
    uint32_t ms;
    uint32_t size;
};

#define MAX_PL 24
#define PL_MAX 1000
struct playlist {
    char name[JB_NAME];
    int n;
    uint16_t *items;                    /* song numbers */
};

#define MAX_STATIONS 200
#define MAX_FOUND 80

static struct song *songs;
static int nsongs;
static struct playlist pls[MAX_PL];
static int npls;
static struct jb_station *stations, *found;
static int nstations, nfound;
static bool lib_dirty;
static char volume_root[64];            /* "/CARD": the volume Jukebox is on */

/* ---- views ---- */
enum { SRC_SONGS, SRC_ARTISTS, SRC_ALBUMS, SRC_RADIO, SRC_FIND, SRC_PL0 };
enum { COL_TITLE, COL_TIME, COL_ARTIST, COL_ALBUM };
static int src = SRC_SONGS;
static int *rows;                       /* what the list shows: songs, groups or stations */
static int nrows, sel = -1, top_row;
static int sort_col = COL_ARTIST;
struct group { int first; int count; };  /* artists, albums: a song of it, and how many */
static struct group *groups;
static int ngroups;
static char search[64];
static bool search_focus;
static int filter_kind;                 /* 0, SRC_ARTISTS or SRC_ALBUMS: songs of one */
static char filter_name[JB_NAME], filter_artist[JB_NAME];
static bool search_by_genre;
static bool show_vis;
static char status[160];                /* the bottom line's message, if any */
static uint32_t status_until;

static WindowPtr win;
static bool quitting;

/* ---- helpers ---- */
static void set_rgb(uint32_t c)
{
    RGBColor col = { (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    RGBForeColor(&col);
}

static void fill_rgb(const Rect *r, uint32_t c)
{
    set_rgb(c);
    PaintRect(r);
}

static Rect rect(int t, int l, int b, int r) { return (Rect){ (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r }; }

static int str_width(const char *s)
{
    uint8_t p[256];
    return StringWidth(nf_pstr(p, s));
}

/* Text at (x, y: the baseline), cut with "…" to fit in w. */
static void draw_fit(int x, int y, const char *s, int w)
{
    char t[256];
    jb_copy(t, sizeof t, s, -1);
    if (w > 0 && str_width(t) > w) {
        int n = (int)strlen(t);
        while (n > 0) {
            t[--n] = 0;
            char u[260];
            ksnprintf(u, sizeof u, "%s\xc9", t);
            if (str_width(u) <= w) {
                jb_copy(t, sizeof t, u, -1);
                break;
            }
        }
    }
    uint8_t p[256];
    MoveTo((int16_t)x, (int16_t)y);
    DrawString(nf_pstr(p, t));
}

static void say(const char *fmt, ...);
static int vz_mode_saved(void);

static int strncmp_(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i] || !a[i])
            return (uint8_t)a[i] - (uint8_t)b[i];
    }
    return 0;
}

static void ask_note(const char *msg)
{
    uint8_t p[256];
    ParamText(nf_pstr(p, msg), (const uint8_t *)"", (const uint8_t *)"", (const uint8_t *)"");
    NoteAlert(ALRT_NOTE, NULL);
}

/* A line of text from the user, with a prompt; false: cancelled. */
static bool ask_text(const char *prompt, char *out, int cap)
{
    uint8_t p[256];
    ParamText(nf_pstr(p, prompt), (const uint8_t *)"", (const uint8_t *)"", (const uint8_t *)"");
    DialogPtr d = GetNewDialog(DLOG_ASK, 0, kFirstWindowOfClass);
    if (!d)
        return false;
    int16_t type;
    Handle h;
    Rect box;
    GetDialogItem(d, 4, &type, &h, &box);
    SetDialogItemText(h, nf_pstr(p, out));
    SetDialogDefaultItem(d, 1);
    SetDialogCancelItem(d, 2);
    SelectDialogItemText(d, 4, 0, 32767);
    ShowWindow(d);
    int16_t item;
    do
        ModalDialog(NULL, &item);
    while (item != 1 && item != 2);
    if (item == 1) {
        Str255 t;
        GetDialogItemText(h, t);
        int n = t[0] < cap - 1 ? t[0] : cap - 1;
        memcpy(out, t + 1, (size_t)n);
        out[n] = 0;
        jb_trim(out);
    }
    DisposeDialog(d);
    SetPort(win);
    return item == 1 && out[0];
}

static void redraw(void)
{
    Rect r;
    SetPort(win);
    GetPortRect(&r);
    InvalRect(&r);
}

/* ======================================================================
 * Playback
 * ====================================================================== */
#define BUF_FRAMES 8192
#define IB_SIZE (192 * 1024)            /* compressed sound waiting to be decoded */
#define VRING 65536                     /* mono samples kept for the visualisers */

static SndChannelPtr chan;
static Ptr dbl_hdr, dbl_buf[2];
static int out_rate;                    /* the rate the buffers are at; 0: no output */
static uint8_t *ib;                     /* compressed bytes, [ib_lo, ib_hi) */
static int ib_lo, ib_hi;
static struct mp3_decoder mdec;
static char station_name[JB_TITLE];     /* the station playing, or last played */
static char station_url[256];
static bool resume_station;             /* play goes back to it (it was paused) */
static uint32_t info_until;             /* the song's name shows over full-screen pictures until */
static bool rate_changed;               /* a station changed its sample rate */
static int16_t pcm[MP3_MAX_SAMPLES * 2];
static int pcm_n, pcm_at;
static int16_t vring[VRING];
static uint32_t vw;                     /* samples written to the ring, ever */
static uint32_t bstart[2], bframes[2];  /* each buffer's place in the ring */
static uint32_t bsong[2], breal[2];     /* ... and in the song: where it starts, how much is sound */
static uint32_t bgen[2], song_gen;      /* which song it holds */
static uint32_t play_tick;              /* when the buffer playing started */
static int play_buf = -1;
static int volume = 200;                /* 0..256 */
static bool shuffle;
static int repeat;                      /* 0 off, 1 all, 2 one */

enum { P_STOPPED, P_PLAYING, P_PAUSED };
static int pstate = P_STOPPED;
static bool advance;                    /* the song has ended: go on to the next (main loop) */
static bool radio;                      /* playing a stream, not a file */

/* the song playing */
static int cur_song = -1;
static int16_t fref;                    /* its file, open; 0: none */
static int32_t f_pos, f_end;            /* read up to; the sound ends at */
static int32_t f_audio;                 /* where the sound starts (after the ID3v2 tag) */
static bool f_eof;
static uint32_t song_samples;           /* made since the song (or a seek) began */
static uint32_t skip_samples;           /* still to drop (the encoder's delay) */
static uint32_t total_samples;          /* 0: not known */
static uint32_t seek_ms;                /* where the last seek went */
static uint32_t song_ms;                /* its length */
static uint8_t toc[100];                /* the Xing table of contents */
static bool have_toc;
static int f_rate;
static struct jb_wav wav;               /* a WAV file's shape; block 0: it is MP3 */

/* the play order: song numbers, and where in it */
static int *order;
static int norder, opos;

static void stop_output(void)
{
    if (chan) {
        SndDisposeChannel(chan, true);
        chan = 0;
    }
    out_rate = 0;
    play_buf = -1;
}

static void close_file(void)
{
    if (fref) {
        FSClose(fref);
        fref = 0;
    }
}

static void radio_stop(void);

static void stop_all(void)
{
    stop_output();
    close_file();
    radio_stop();
    radio = false;
    pstate = P_STOPPED;
    cur_song = -1;
    advance = false;
}

/* Read more of the file into ib. */
static void file_refill(void)
{
    if (!fref || f_eof)
        return;
    if (ib_lo > 0) {
        memmove(ib, ib + ib_lo, (size_t)(ib_hi - ib_lo));
        ib_hi -= ib_lo;
        ib_lo = 0;
    }
    int32_t want = IB_SIZE - ib_hi;
    if (want > 32768)
        want = 32768;
    if (f_pos + want > f_end)
        want = f_end - f_pos;
    if (want <= 0) {
        f_eof = true;
        return;
    }
    int32_t got = want;
    OSErr e = FSRead(fref, &got, ib + ib_hi);
    if (got > 0) {
        ib_hi += got;
        f_pos += got;
    }
    if (e != noErr || got < want)
        f_eof = true;
}

static void net_pump(void);

static int read_at(void *ctx, int32_t at, void *buf, int n)      /* for jb_wav_parse */
{
    int32_t k = n;
    int16_t ref = *(int16_t *)ctx;
    if (SetFPos(ref, 1, at) != noErr)
        return 0;
    OSErr e = FSRead(ref, &k, buf);
    return e == noErr || e == -39 /* eofErr */ ? (int)k : 0;
}
/* Decode the next frame into pcm[]; false if none can be had now. */
static bool next_frame(void)
{
    if (!radio && wav.block) {
        int each = wav.block * jb_wav_halves(&wav);
        if (ib_hi - ib_lo < each * MP3_MAX_SAMPLES)
            file_refill();
        int n = (ib_hi - ib_lo) / each;
        n = n < MP3_MAX_SAMPLES ? n : MP3_MAX_SAMPLES;
        jb_wav_make(&wav, ib + ib_lo, pcm, n);
        ib_lo += n * each;
        pcm_n = n;
        pcm_at = 0;
        return n > 0;
    }
    for (int tries = 0; tries < 64; tries++) {
        if (!radio && ib_hi - ib_lo < MP3_MAX_FRAME * 2)
            file_refill();
        int avail = ib_hi - ib_lo;
        if (avail < 4)
            return false;
        struct mp3_header h;
        int o = mp3_find(ib + ib_lo, avail, &h);
        if (o < 0) {                    /* nothing like a frame: keep the last bytes, which may begin one */
            if (avail > 4)
                ib_lo = ib_hi - 3;
            if (radio || f_eof)
                return false;
            continue;
        }
        if (o + h.bytes > avail) {
            ib_lo += o;
            if (radio || f_eof)
                return false;
            file_refill();
            continue;
        }
        const uint8_t *f = ib + ib_lo + o;
        int n = mp3_decode(&mdec, f, h.bytes, pcm, &h);
        ib_lo += o + h.bytes;
        if (n <= 0)
            continue;                   /* a Xing frame, or one it could not read */
        if (radio && f_rate && h.rate != f_rate)
            rate_changed = true;        /* the station changed its rate: the main loop starts the output again */
        f_rate = h.rate;
        pcm_n = n;
        pcm_at = 0;
        if (skip_samples) {
            int k = (int)skip_samples < n ? (int)skip_samples : n;
            pcm_at = k;
            skip_samples -= (uint32_t)k;
        }
        if (total_samples && song_samples + (uint32_t)(pcm_n - pcm_at) > total_samples) {
            int keep = (int)(total_samples - song_samples);
            pcm_n = pcm_at + (keep > 0 ? keep : 0);
        }
        if (pcm_at < pcm_n)
            return true;
    }
    return false;
}

static bool rebuffering;

/* Fill double buffer i (called back when it has played). */
static void fill(int i)
{
    if (!dbl_buf[i])
        return;
    uint8_t *b = Gn(dbl_buf[i], 16 + BUF_FRAMES * 4);
    int16_t *o = (int16_t *)(b + 16);
    int frames = 0;
    if (radio)
        net_pump();
    bstart[i] = vw;
    bsong[i] = song_samples;
    bgen[i] = song_gen;
    bool sound = pstate == P_PLAYING && !rebuffering;
    while (sound && frames < BUF_FRAMES) {
        if (pcm_at >= pcm_n) {
            if (!radio && total_samples && song_samples >= total_samples)
                break;
            if (!next_frame())
                break;
        }
        int k = pcm_n - pcm_at;
        if (k > BUF_FRAMES - frames)
            k = BUF_FRAMES - frames;
        const int16_t *s = pcm + pcm_at * 2;
        for (int j = 0; j < k; j++) {
            int16_t l = s[2 * j], r = s[2 * j + 1];
            o[(frames + j) * 2] = (int16_t)__builtin_bswap16((uint16_t)l);
            o[(frames + j) * 2 + 1] = (int16_t)__builtin_bswap16((uint16_t)r);
            vring[vw++ & (VRING - 1)] = (int16_t)((l + r) / 2);
        }
        frames += k;
        pcm_at += k;
        song_samples += (uint32_t)k;
    }
    breal[i] = (uint32_t)frames;
    if (sound && frames < BUF_FRAMES) {
        if (radio) {
            if (!frames)
                rebuffering = true;     /* the stream fell behind: wait for more */
        } else {
            advance = true;             /* the song is over */
        }
    }
    if (!frames) {                      /* nothing to play: a short silence keeps the channel going */
        frames = 1024;
        memset(o, 0, 1024 * 4);
        for (int j = 0; j < 1024; j++)
            vring[vw++ & (VRING - 1)] = 0;
    }
    bframes[i] = (uint32_t)frames;
    wr32(dbl_buf[i], (uint32_t)frames);
    wr32(dbl_buf[i] + 4, 1);            /* dbBufferReady */
}

static void snd_back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd != SND_DOUBLEBACK)
        return;
    int i = cmd->param1 & 1;
    play_buf = i ^ 1;                   /* the other one is playing now */
    play_tick = TickCount();
    fill(i);
}

static void set_volume(void)
{
    if (!chan)
        return;
    uint32_t v = (uint32_t)volume;
    SndCommand c = { volumeCmd, 0, (int32_t)(v << 16 | v) };
    SndDoImmediate(chan, &c);
}

/* Start the double buffers at `rate`. */
static bool start_output(int rate)
{
    stop_output();
    if (!dbl_hdr) {
        dbl_hdr = NewPtrClear(24);
        dbl_buf[0] = NewPtrClear(16 + BUF_FRAMES * 4);
        dbl_buf[1] = NewPtrClear(16 + BUF_FRAMES * 4);
        if (!dbl_hdr || !dbl_buf[0] || !dbl_buf[1])
            return false;
    }
    if (SndNewChannel(&chan, sampledSynth, 0, 0) != noErr) {
        chan = 0;
        return false;
    }
    SndSetNativeCallBack(chan, snd_back);
    set_volume();
    wr16(dbl_hdr, 2);
    wr16(dbl_hdr + 2, 16);
    wr16(dbl_hdr + 4, 0);
    wr16(dbl_hdr + 6, 0);
    wr32(dbl_hdr + 8, (uint32_t)rate << 16);
    wr32(dbl_hdr + 12, dbl_buf[0]);
    wr32(dbl_hdr + 16, dbl_buf[1]);
    wr32(dbl_hdr + 20, 0);
    fill(0);
    fill(1);
    out_rate = rate;
    play_buf = 0;
    play_tick = TickCount();
    if (SndPlayDoubleBuffer(chan, dbl_hdr) != noErr) {
        stop_output();
        return false;
    }
    return true;
}

/* Milliseconds into the song that are being heard now. */
static uint32_t heard_samples(void)
{
    if (play_buf < 0 || !out_rate)
        return vw;
    uint32_t d = (TickCount() - play_tick) * (uint32_t)out_rate / 60;
    if (d > bframes[play_buf])
        d = bframes[play_buf];
    return bstart[play_buf] + d;
}

/* Where in the song the sound being heard is, in milliseconds. */
static uint32_t position_ms(void)
{
    if ((cur_song < 0 && !radio) || !f_rate)
        return 0;
    if (play_buf < 0 || bgen[play_buf] != song_gen)
        return seek_ms;
    uint32_t d = (TickCount() - play_tick) * (uint32_t)out_rate / 60;
    if (d > breal[play_buf])
        d = breal[play_buf];
    return (uint32_t)((uint64_t)(bsong[play_buf] + d) * 1000 / (uint32_t)f_rate);
}

/* Open song n and start it. false: it can't be played (said why). */
static bool play_song(int n)
{
    if (n < 0 || n >= nsongs)
        return false;
    bool was_radio = radio;
    radio_stop();
    radio = false;
    resume_station = false;
    info_until = TickCount() + 5 * 60;          /* its name shows over full-screen visuals */
    close_file();
    struct song *s = &songs[n];
    FSSpec spec;
    if (NFPathToSpec(s->path, &spec) != noErr || FSpOpenDF(&spec, 1, &fref) != noErr) {
        fref = 0;
        say("\"%s\" can't be found: it may have been moved or deleted.", s->title);
        return false;
    }
    GetEOF(fref, &f_end);
    if (!jb_wav_parse(read_at, &fref, f_end, &wav, NULL))
        wav.block = 0;
    /* the ID3v2 tag, then the first frame (perhaps Xing) */
    uint8_t h[10];
    int32_t k = 10;
    f_audio = 0;
    SetFPos(fref, 1, 0);
    if (wav.block)
        f_audio = wav.data, f_end = wav.data + wav.len;
    else if (FSRead(fref, &k, h) == noErr && k == 10 && jb_id3v2_size(h))
        f_audio = (int32_t)jb_id3v2_size(h);
    if (f_end >= 128 && !wav.block) {   /* an ID3v1 tag at the end isn't sound */
        uint8_t t[3];
        k = 3;
        SetFPos(fref, 1 /* fsFromStart */, f_end - 128);
        if (FSRead(fref, &k, t) == noErr && k == 3 && !memcmp(t, "TAG", 3))
            f_end -= 128;
    }
    SetFPos(fref, 1, f_audio);
    f_pos = f_audio;
    f_eof = false;
    ib_lo = ib_hi = 0;
    mp3_init(&mdec);
    pcm_n = pcm_at = 0;
    song_samples = 0;
    skip_samples = 0;
    total_samples = 0;
    have_toc = false;
    seek_ms = 0;
    f_rate = 0;
    file_refill();
    struct mp3_header hd;
    memset(&hd, 0, sizeof hd);
    int o = 0;
    if (wav.block) {
        int each = wav.block * jb_wav_halves(&wav);
        hd.rate = wav.rate / jb_wav_halves(&wav);
        total_samples = (uint32_t)(wav.len / each);
    } else {
        o = mp3_find(ib, ib_hi, &hd);
    }
    if (o < 0) {
        close_file();
        say("\"%s\" isn't an MP3 or WAV file Jukebox can play.", s->title);
        return false;
    }
    f_rate = hd.rate;
    struct mp3_info info;
    if (!wav.block && mp3_xing(ib + o, ib_hi - o, &info)) {
        if (info.delay >= 0)
            skip_samples = (uint32_t)info.delay + 529;
        if (info.frames)
            total_samples = info.frames * (uint32_t)hd.samples - (info.delay >= 0 ? (uint32_t)info.delay + (uint32_t)info.padding : 0);
        /* the table of contents: flags at 4..7, after frames and bytes */
        const uint8_t *x = NULL;
        for (int i = o + 4; i + 8 < ib_hi && i < o + 64; i++)
            if (!memcmp(ib + i, "Xing", 4) || !memcmp(ib + i, "Info", 4)) {
                x = ib + i;
                break;
            }
        if (x && (x[7] & 4)) {
            int at = 8 + ((x[7] & 1) ? 4 : 0) + ((x[7] & 2) ? 4 : 0);
            if (x + at + 100 <= ib + ib_hi) {
                memcpy(toc, x + at, 100);
                have_toc = true;
            }
        }
    }
    song_ms = total_samples ? (uint32_t)((uint64_t)total_samples * 1000 / (uint32_t)hd.rate)
                            : (hd.bitrate ? (uint32_t)((uint64_t)(f_end - f_audio - o) * 8 / (uint32_t)hd.bitrate) : s->ms);
    if (song_ms && (!s->ms || s->ms > song_ms + 2000 || s->ms + 2000 < song_ms)) {
        s->ms = song_ms;
        lib_dirty = true;
    }
    cur_song = n;
    song_gen++;
    pstate = P_PLAYING;
    advance = false;
    rebuffering = false;
    if (out_rate != hd.rate || !chan || was_radio) {
        if (!start_output(hd.rate)) {
            say("The sound can't be started.");
            stop_all();
            return false;
        }
    }
    redraw();
    return true;
}

/* Jump to ms into the song. */
static void seek_to(uint32_t ms)
{
    if (radio || !fref || !song_ms)
        return;
    if (ms >= song_ms)
        ms = song_ms - 1;
    int32_t span = f_end - f_audio;
    int32_t at;
    if (have_toc) {
        int pct = (int)((uint64_t)ms * 100 / song_ms);
        int a = toc[pct], b = pct < 99 ? toc[pct + 1] : 256;
        int64_t fine = (int64_t)ms * 100 * 1000 / song_ms % 1000;   /* thousandths within the percent */
        at = (int32_t)(((int64_t)a * 1000 + (b - a) * fine) * span / 256000);
    } else {
        at = (int32_t)((uint64_t)ms * (uint32_t)span / song_ms);
    }
    if (wav.block)                      /* at the start of a sample, wherever that is */
        at = (int32_t)((uint64_t)ms * (uint32_t)f_rate / 1000) * wav.block * jb_wav_halves(&wav);
    SetFPos(fref, 1, f_audio + at);
    f_pos = f_audio + at;
    f_eof = false;
    ib_lo = ib_hi = 0;
    mp3_init(&mdec);
    pcm_n = pcm_at = 0;
    skip_samples = 0;
    seek_ms = ms;
    song_samples = (uint32_t)((uint64_t)ms * (uint32_t)f_rate / 1000);
    song_gen++;                         /* the buffers queued are from before */
    advance = false;
}

static void shuffle_order(void)
{
    static uint32_t seed = 12345;
    seed ^= TickCount();
    for (int i = norder - 1; i > 0; i--) {
        seed = seed * 1103515245u + 12345u;
        int j = (int)((seed >> 8) % (uint32_t)(i + 1));
        int t = order[i];
        order[i] = order[j];
        order[j] = t;
    }
}

/* Play from the list shown, starting at row r. */
static void build_rows(void);
static void play_station_row(int r);

static void play_from_rows(int r)
{
    norder = 0;
    for (int i = 0; i < nrows && norder < MAX_SONGS; i++)
        order[norder++] = rows[i];
    opos = r;
    if (shuffle && norder > 1) {
        int first = order[r];
        shuffle_order();
        for (int i = 0; i < norder; i++)
            if (order[i] == first) {
                order[i] = order[0];
                order[0] = first;
            }
        opos = 0;
    }
    for (int tries = 0; tries < norder; tries++) {
        if (play_song(order[opos]))
            return;
        opos = (opos + 1) % norder;
    }
    stop_all();
}

static void next_song(int dir, bool by_user)
{
    if (radio || !norder) {
        if (!by_user)
            stop_all();
        return;
    }
    if (repeat == 2 && !by_user) {
        play_song(order[opos]);
        return;
    }
    if (dir < 0 && position_ms() > 3000) {   /* back: to this song's start first */
        seek_to(0);
        return;
    }
    for (int tries = 0; tries < norder; tries++) {
        opos += dir;
        if (opos >= norder) {
            if (repeat == 0 && !by_user) {
                stop_all();
                redraw();
                return;
            }
            if (shuffle)
                shuffle_order();
            opos = 0;
        }
        if (opos < 0)
            opos = norder - 1;
        if (play_song(order[opos]))
            return;
    }
    stop_all();
}

static void play_station(const char *name, const char *url);

static void play_pause(void)
{
    if (radio && (pstate == P_PLAYING || pstate == P_PAUSED)) {
        if (pstate == P_PLAYING) {              /* a live station stops, and starts afresh when resumed */
            char name[JB_TITLE], url[256];
            jb_copy(name, sizeof name, station_name, -1);
            jb_copy(url, sizeof url, station_url, -1);
            stop_all();
            radio = false;
            jb_copy(station_name, sizeof station_name, name, -1);
            jb_copy(station_url, sizeof station_url, url, -1);
            resume_station = true;
        }
    } else if (resume_station && pstate == P_STOPPED && station_url[0]) {
        resume_station = false;
        play_station(station_name, station_url);
    } else if (pstate == P_PLAYING) {
        pstate = P_PAUSED;
    } else if (pstate == P_PAUSED) {
        pstate = P_PLAYING;
        rebuffering = false;
    } else if (nrows) {
        if (src == SRC_RADIO || src == SRC_FIND) {
            play_station_row(sel >= 0 ? sel : 0);
        } else if (src == SRC_SONGS || src >= SRC_PL0 || filter_kind) {
            play_from_rows(sel >= 0 ? sel : 0);
        }
    }
    redraw();
}

/* ======================================================================
 * The library
 * ====================================================================== */
#define LIB_NAME "Jukebox Library"
#define TAG_READ 65536

static uint8_t *tagbuf;

static void clean_field(char *s)
{
    for (; *s; s++)
        if (*s == '\t' || *s == '\n' || *s == '\r')
            *s = ' ';
}

/* Read a file's tags and length into s (path set). false: not MP3, nor WAV. */
static bool read_song(struct song *s, const char *display_name)
{
    FSSpec spec;
    int16_t r;
    if (NFPathToSpec(s->path, &spec) != noErr || FSpOpenDF(&spec, 1, &r) != noErr)
        return false;
    int32_t size = 0;
    GetEOF(r, &size);
    s->size = (uint32_t)size;
    struct jb_tags t;
    memset(&t, 0, sizeof t);
    int32_t k = 10, audio = 0;
    struct jb_wav w;
    uint32_t ms = 0;
    if (jb_wav_parse(read_at, &r, size, &w, &t)) {
        FSClose(r);
        ms = (uint32_t)((uint64_t)(uint32_t)(w.len / w.block) * 1000 / (uint32_t)w.rate);
        goto tags;
    }
    SetFPos(r, 1, 0);
    if (FSRead(r, &k, tagbuf) == noErr && k == 10 && jb_id3v2_size(tagbuf)) {
        audio = (int32_t)jb_id3v2_size(tagbuf);
        int32_t n = audio < TAG_READ ? audio : TAG_READ;
        SetFPos(r, 1, 0);
        k = n;
        FSRead(r, &k, tagbuf);
        jb_id3v2_parse(tagbuf, (int)k, &t);
    }
    int32_t end = size;
    if (size > 128) {
        SetFPos(r, 1, size - 128);
        k = 128;
        if (FSRead(r, &k, tagbuf) == noErr && k == 128 && jb_id3v1_parse(tagbuf, &t))
            end = size - 128;
    }
    /* the length: from the Xing frame, the tag, or the bit rate */
    SetFPos(r, 1, audio);
    k = 8192;
    FSRead(r, &k, tagbuf);
    FSClose(r);
    struct mp3_header h;
    int o = k > 4 ? mp3_find(tagbuf, (int)k, &h) : -1;
    if (o < 0)
        return false;
    struct mp3_info info;
    if (mp3_xing(tagbuf + o, (int)k - o, &info) && info.frames) {
        uint64_t smp = (uint64_t)info.frames * (uint32_t)h.samples;
        if (info.delay >= 0 && smp > (uint64_t)(info.delay + info.padding))
            smp -= (uint32_t)(info.delay + info.padding);
        ms = (uint32_t)(smp * 1000 / (uint32_t)h.rate);
    } else if (t.ms) {
        ms = t.ms;
    } else if (h.bitrate) {
        ms = (uint32_t)((uint64_t)(end - audio - o) * 8 / (uint32_t)h.bitrate);
    }
tags:
    s->ms = ms;
    if (!t.title[0])
        jb_title_from_name(display_name, t.title, sizeof t.title);
    jb_copy(s->title, sizeof s->title, t.title, -1);
    jb_copy(s->artist, sizeof s->artist, t.artist, -1);
    jb_copy(s->album, sizeof s->album, t.album, -1);
    jb_copy(s->genre, sizeof s->genre, t.genre, -1);
    clean_field(s->title), clean_field(s->artist), clean_field(s->album), clean_field(s->genre);
    s->track = (uint16_t)(t.track < 1000 ? t.track : 0);
    s->year = (uint16_t)(t.year < 10000 ? t.year : 0);
    return true;
}

static int find_song(const char *path)
{
    for (int i = 0; i < nsongs; i++)
        if (!strcmp(songs[i].path, path))
            return i;
    return -1;
}

/* Add the file at path (if it is MP3 or WAV and not there already): its number, or -1. */
static int add_song(const char *path, const char *display_name)
{
    int i = find_song(path);
    if (i >= 0)
        return i;
    if (nsongs >= MAX_SONGS || strlen(path) >= PATH_MAX_)
        return -1;
    struct song *s = &songs[nsongs];
    memset(s, 0, sizeof *s);
    jb_copy(s->path, sizeof s->path, path, -1);
    if (!read_song(s, display_name))
        return -1;
    lib_dirty = true;
    return nsongs++;
}

/* ---- saving and loading: a text file, a line a thing, fields by tabs ---- */
static void save_library(void)
{
    uint32_t cap = (uint32_t)nsongs * 420 + (uint32_t)nstations * 400 + 8192;
    for (int p = 0; p < npls; p++)
        cap += (uint32_t)pls[p].n * (PATH_MAX_ + 4) + 64;
    Ptr gp = NewPtr(cap);
    if (!gp)
        return;
    char *b = Gn(gp, cap);
    uint32_t n = 0;
#define OUT(...) do { if (n < cap) n += (uint32_t)ksnprintf(b + n, cap - n, __VA_ARGS__); } while (0)
    OUT("NFJUKEBOX\t1\n");
    OUT("O\tvolume\t%d\nO\tshuffle\t%d\nO\trepeat\t%d\nO\tvisual\t%d\nO\tgenre\t%d\n", volume, shuffle, repeat,
        vz_mode_saved(), search_by_genre);
    for (int i = 0; i < nsongs; i++) {
        const struct song *s = &songs[i];
        OUT("S\t%s\t%s\t%s\t%s\t%s\t%u\t%u\t%u\t%u\n", s->path, s->title, s->artist, s->album, s->genre, s->track,
            s->year, s->ms, s->size);
    }
    for (int p = 0; p < npls; p++) {
        OUT("L\t%s\n", pls[p].name);
        for (int i = 0; i < pls[p].n; i++)
            OUT("I\t%s\n", songs[pls[p].items[i]].path);
    }
    for (int i = 0; i < nstations; i++) {
        const struct jb_station *st = &stations[i];
        OUT("R\t%s\t%s\t%s\t%d\t%s\n", st->name, st->url, st->genre, st->bitrate, st->country);
    }
#undef OUT
    if (n > cap)
        n = cap;
    FSSpec spec;
    uint8_t pn[64];
    OSErr e = FSMakeFSSpec(0, 0, nf_pstr(pn, LIB_NAME), &spec);
    if (e == fnfErr)
        e = FSpCreate(&spec, FOUR_CC('N', 'f', 'J', 'b'), FOUR_CC('J', 'l', 'i', 'b'), 0);
    int16_t r;
    if ((e == noErr || e == dupFNErr) && FSpOpenDF(&spec, 3, &r) == noErr) {
        SetEOF(r, 0);
        int32_t k = (int32_t)n;
        FSWrite(r, &k, b);
        FSClose(r);
        lib_dirty = false;
    }
    DisposePtr(gp);
}

/* The next tab-separated field of a line, NUL-ended in place. */
static char *field(char **p)
{
    char *s = *p;
    if (!s)
        return (char *)"";
    char *t = s;
    while (*t && *t != '\t')
        t++;
    if (*t) {
        *t = 0;
        *p = t + 1;
    } else {
        *p = NULL;
    }
    return s;
}

static int vz_saved_mode;

static void load_library(void)
{
    FSSpec spec;
    uint8_t pn[64];
    int16_t r;
    if (FSMakeFSSpec(0, 0, nf_pstr(pn, LIB_NAME), &spec) != noErr || FSpOpenDF(&spec, 1, &r) != noErr)
        return;
    int32_t size = 0;
    GetEOF(r, &size);
    Ptr gp = size > 0 && size < 8 * 1024 * 1024 ? NewPtr((uint32_t)size + 1) : 0;
    if (!gp) {
        FSClose(r);
        return;
    }
    char *b = Gn(gp, (uint32_t)size + 1);
    int32_t k = size;
    FSRead(r, &k, b);
    FSClose(r);
    b[k] = 0;
    int pl = -1;
    char *p = b;
    while (*p) {
        char *line = p;
        while (*p && *p != '\n')
            p++;
        if (*p)
            *p++ = 0;
        char *f = line;
        char *kind = field(&f);
        if (!strcmp(kind, "S") && nsongs < MAX_SONGS) {
            struct song *s = &songs[nsongs];
            memset(s, 0, sizeof *s);
            jb_copy(s->path, sizeof s->path, field(&f), -1);
            jb_copy(s->title, sizeof s->title, field(&f), -1);
            jb_copy(s->artist, sizeof s->artist, field(&f), -1);
            jb_copy(s->album, sizeof s->album, field(&f), -1);
            jb_copy(s->genre, sizeof s->genre, field(&f), -1);
            s->track = (uint16_t)jb_atoi(field(&f));
            s->year = (uint16_t)jb_atoi(field(&f));
            s->ms = (uint32_t)jb_atoi(field(&f));
            s->size = (uint32_t)jb_atoi(field(&f));
            if (s->path[0] && find_song(s->path) < 0)
                nsongs++;
        } else if (!strcmp(kind, "L") && npls < MAX_PL) {
            pl = npls++;
            jb_copy(pls[pl].name, sizeof pls[pl].name, field(&f), -1);
            pls[pl].n = 0;
        } else if (!strcmp(kind, "I") && pl >= 0 && pls[pl].n < PL_MAX) {
            int i = find_song(field(&f));
            if (i >= 0)
                pls[pl].items[pls[pl].n++] = (uint16_t)i;
        } else if (!strcmp(kind, "R") && nstations < MAX_STATIONS) {
            struct jb_station *st = &stations[nstations];
            memset(st, 0, sizeof *st);
            jb_copy(st->name, sizeof st->name, field(&f), -1);
            jb_copy(st->url, sizeof st->url, field(&f), -1);
            jb_copy(st->genre, sizeof st->genre, field(&f), -1);
            st->bitrate = jb_atoi(field(&f));
            jb_copy(st->country, sizeof st->country, field(&f), -1);
            st->mp3 = true;
            if (st->name[0] && st->url[0])
                nstations++;
        } else if (!strcmp(kind, "O")) {
            char *key = field(&f);
            int v = jb_atoi(field(&f));
            if (!strcmp(key, "volume"))
                volume = v > 256 ? 256 : v;
            else if (!strcmp(key, "shuffle"))
                shuffle = v;
            else if (!strcmp(key, "repeat"))
                repeat = v % 3;
            else if (!strcmp(key, "visual"))
                vz_saved_mode = v % VZ_COUNT;
            else if (!strcmp(key, "genre"))
                search_by_genre = v;
        }
    }
    DisposePtr(gp);
}

/* ---- finding music in folders, a few files at a time ---- */
#define SCAN_DIRS 48
#define SCAN_FILES 400
static char (*scan_dirs)[PATH_MAX_];
static int nscan_dirs;
static struct { char path[PATH_MAX_]; char name[64]; } *scan_files;
static int nscan_files, scan_at, scan_added, scan_seen;
static bool scanning;

static void scan_folder_later(const char *path)
{
    if (nscan_dirs < SCAN_DIRS && strlen(path) < PATH_MAX_)
        jb_copy(scan_dirs[nscan_dirs++], PATH_MAX_, path, -1);
    if (!scanning) {
        scanning = true;
        scan_added = scan_seen = 0;
    }
}

static void scan_step(void)
{
    if (!scanning)
        return;
    uint32_t until = TickCount() + 2;
    while (TickCount() <= until) {
        if (scan_at < nscan_files) {
            if (find_song(scan_files[scan_at].path) < 0) {
                int before = nsongs;
                add_song(scan_files[scan_at].path, scan_files[scan_at].name);
                scan_added += nsongs - before;
            }
            scan_at++;
            continue;
        }
        nscan_files = scan_at = 0;
        if (!nscan_dirs) {
            scanning = false;
            if (scan_added) {
                save_library();
                say("%d song%s added to the library.", scan_added, scan_added == 1 ? "" : "s");
            } else if (scan_seen) {
                say("No new music: the library has every song there.");
            }
            build_rows();
            redraw();
            return;
        }
        char dir[PATH_MAX_];
        jb_copy(dir, sizeof dir, scan_dirs[--nscan_dirs], -1);
        FSSpec fs;
        if (NFPathToSpec(dir, &fs) != noErr)
            continue;
        NFCatItem it;
        for (int16_t i = 1; NFGetIndItem(&fs, i, &it) == noErr; i++) {
            char path[PATH_MAX_], name[64];
            if (NFSpecToPath(&it.spec, path, sizeof path) != noErr)
                continue;
            jb_copy(name, sizeof name, (const char *)it.spec.name + 1, it.spec.name[0]);
            if (it.isFolder) {
                if (nscan_dirs < SCAN_DIRS)
                    jb_copy(scan_dirs[nscan_dirs++], PATH_MAX_, path, -1);
            } else if ((jb_has_ext(name, "mp3") || jb_has_ext(name, "wav") || it.fdType == FOUR_CC('W', 'A', 'V', 'E') || it.fdType == FOUR_CC('M', 'P', 'G', '3') ||
                        it.fdType == FOUR_CC('M', 'p', '3', ' ')) && nscan_files < SCAN_FILES) {
                jb_copy(scan_files[nscan_files].path, PATH_MAX_, path, -1);
                jb_copy(scan_files[nscan_files].name, 64, name, -1);
                nscan_files++;
                scan_seen++;
            }
        }
    }
    if (!(TickCount() & 15))
        redraw();
}

/* ======================================================================
 * Views
 * ====================================================================== */
static int cmp_song(int a, int b)
{
    const struct song *x = &songs[a], *y = &songs[b];
    int c = 0;
    switch (sort_col) {
    case COL_TITLE: c = jb_compare(x->title, y->title); break;
    case COL_TIME: c = (int)(x->ms / 1000) - (int)(y->ms / 1000); break;
    case COL_ALBUM:
        c = jb_compare(x->album, y->album);
        if (!c)
            c = x->track - y->track;
        break;
    default:
        c = jb_compare(x->artist, y->artist);
        if (!c)
            c = jb_compare(x->album, y->album);
        if (!c)
            c = x->track - y->track;
        break;
    }
    if (!c)
        c = jb_compare(x->title, y->title);
    return c ? c : a - b;
}

static int (*sort_cmp)(int, int);

static void sort_ints(int *v, int n)
{
    for (int gap = n / 2; gap > 0; gap = gap == 2 ? 1 : gap * 5 / 11)
        for (int i = gap; i < n; i++) {
            int t = v[i], j = i;
            while (j >= gap && sort_cmp(v[j - gap], t) > 0) {
                v[j] = v[j - gap];
                j -= gap;
            }
            v[j] = t;
        }
}

static int cmp_artist(int a, int b)
{
    int c = jb_compare(songs[a].artist, songs[b].artist);
    return c ? c : a - b;
}

static int cmp_album(int a, int b)
{
    int c = jb_compare(songs[a].album, songs[b].album);
    if (!c)
        c = jb_compare(songs[a].artist, songs[b].artist);
    return c ? c : a - b;
}

static bool song_matches(const struct song *s)
{
    if (filter_kind == SRC_ARTISTS && strcmp(s->artist, filter_name))
        return false;
    if (filter_kind == SRC_ALBUMS && (strcmp(s->album, filter_name) || strcmp(s->artist, filter_artist)))
        return false;
    return jb_contains(s->title, search) || jb_contains(s->artist, search) || jb_contains(s->album, search) ||
           jb_contains(s->genre, search);
}

static bool is_song_view(void) { return src == SRC_SONGS || src >= SRC_PL0 || filter_kind; }

static void build_rows(void)
{
    int keep = sel >= 0 && sel < nrows ? rows[sel] : -1;
    nrows = 0;
    if (filter_kind || src == SRC_SONGS) {
        for (int i = 0; i < nsongs; i++)
            if (song_matches(&songs[i]))
                rows[nrows++] = i;
        sort_cmp = cmp_song;
        sort_ints(rows, nrows);
    } else if (src >= SRC_PL0) {
        struct playlist *p = &pls[src - SRC_PL0];
        for (int i = 0; i < p->n; i++)
            if (song_matches(&songs[p->items[i]]))
                rows[nrows++] = p->items[i];
    } else if (src == SRC_ARTISTS || src == SRC_ALBUMS) {
        int n = 0;
        for (int i = 0; i < nsongs; i++)
            rows[n++] = i;
        sort_cmp = src == SRC_ARTISTS ? cmp_artist : cmp_album;
        sort_ints(rows, n);
        ngroups = 0;
        for (int i = 0; i < n; i++) {
            const struct song *s = &songs[rows[i]];
            if (ngroups) {
                const struct song *g = &songs[groups[ngroups - 1].first];
                if (src == SRC_ARTISTS ? !strcmp(g->artist, s->artist)
                                       : !strcmp(g->album, s->album) && !strcmp(g->artist, s->artist)) {
                    groups[ngroups - 1].count++;
                    continue;
                }
            }
            groups[ngroups].first = rows[i];
            groups[ngroups].count = 1;
            ngroups++;
        }
        for (int g = 0; g < ngroups; g++) {
            const struct song *s = &songs[groups[g].first];
            if (src == SRC_ARTISTS ? jb_contains(s->artist, search)
                                   : jb_contains(s->album, search) || jb_contains(s->artist, search))
                rows[nrows++] = g;
        }
    } else if (src == SRC_RADIO) {
        for (int i = 0; i < nstations; i++)
            if (jb_contains(stations[i].name, search) || jb_contains(stations[i].genre, search))
                rows[nrows++] = i;
    } else if (src == SRC_FIND) {
        for (int i = 0; i < nfound; i++)
            rows[nrows++] = i;
    }
    sel = -1;
    if (keep >= 0)
        for (int i = 0; i < nrows; i++)
            if (rows[i] == keep) {
                sel = i;
                break;
            }
    if (top_row > nrows - 1)
        top_row = nrows > 0 ? nrows - 1 : 0;
    if (top_row < 0)
        top_row = 0;
}

static void set_source(int s)
{
    src = s;
    filter_kind = 0;
    sel = -1;
    top_row = 0;
    if (s != SRC_FIND)
        search[0] = 0;
    search_focus = s == SRC_FIND;
    build_rows();
    redraw();
}

/* ======================================================================
 * Internet radio: an HTTP (not HTTPS) connection whose answer is MP3,
 * perhaps with ICY metadata, or a .pls/.m3u that names the stream
 * ====================================================================== */
enum { N_IDLE, N_DNS, N_CONNECT, N_SEND, N_HEAD, N_BODY, N_STREAM };

struct netjob {
    int state;
    struct bw_url u;
    uint32_t ip;
    int conn;
    char req[1400];
    int req_n, req_sent;
    char head[8192];
    int head_n;
    uint32_t last;                      /* ticks: when something last happened */
    int redirects;
};

static struct netjob rj;                /* the station playing */
static struct jb_icy icy;
static char *body;                      /* a playlist or the directory's answer */
static int body_n;
#define BODY_CAP (256 * 1024)
static bool body_is_playlist;
static int prebuffer;                   /* bytes to have before playing */

static void job_close(struct netjob *j)
{
    if (j->state >= N_CONNECT && j->conn >= 0)
        NetTCPAbort(j->conn);
    j->state = N_IDLE;
    j->conn = -1;
}

static void radio_stop(void)
{
    job_close(&rj);
    rebuffering = false;
}

/* Start fetching url with job j; false (and a message) if it can't be. */
static bool job_start(struct netjob *j, const char *url, bool icy_meta)
{
    job_close(j);
    if (!bw_url_parse(url, &j->u)) {
        say("\"%s\" isn't a web address.", url);
        return false;
    }
    if (!strcmp(j->u.scheme, "https")) {
        say("That needs a secure (https) connection, which Ninefold can't make yet.");
        return false;
    }
    if (strcmp(j->u.scheme, "http")) {
        say("Jukebox plays stations with http:// addresses.");
        return false;
    }
    NetInfo ni;
    NetGetInfo(&ni);
    if (!ni.ready) {
        say("The network isn't ready (%s).", ni.status);
        return false;
    }
    char host[160];
    if (j->u.port && j->u.port != 80)
        ksnprintf(host, sizeof host, "%s:%d", j->u.host, j->u.port);
    else
        ksnprintf(host, sizeof host, "%s", j->u.host);
    j->req_n = ksnprintf(j->req, sizeof j->req,
                         "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: NinefoldJukebox/1.0\r\nAccept: */*\r\n%s\r\n",
                         j->u.path, host, icy_meta ? "Icy-MetaData: 1\r\n" : "");
    if (j->req_n >= (int)sizeof j->req)
        j->req_n = (int)sizeof j->req - 1;
    j->req_sent = 0;
    j->head_n = 0;
    j->conn = -1;
    j->last = TickCount();
    if (NetParseAddress(j->u.host, &j->ip)) {
        j->conn = NetTCPConnect(j->ip, (uint16_t)(j->u.port ? j->u.port : 80));
        j->state = j->conn >= 0 ? N_CONNECT : N_IDLE;
        if (j->conn < 0)
            say("The connection couldn't be opened.");
        return j->conn >= 0;
    }
    j->state = N_DNS;
    return true;
}

/* Move job j along. Returns -1 on failure (said why), 1 when the head
 * has come (j->head, j->head_n: what came after it is in j->head too,
 * from the returned offset... see job_head_len), else 0. */
static int head_len;

static int job_step(struct netjob *j, const char *what)
{
    uint32_t now = TickCount();
    if (j->state == N_DNS) {
        int e = NetLookup(j->u.host, &j->ip);
        if (e == E_AGAIN)
            return (int32_t)(now - j->last) > 15 * 60 ? (say("No answer from the name server for %s.", j->u.host), job_close(j), -1) : 0;
        if (e < 0) {
            say("There is no server called %s.", j->u.host);
            job_close(j);
            return -1;
        }
        j->conn = NetTCPConnect(j->ip, (uint16_t)(j->u.port ? j->u.port : 80));
        if (j->conn < 0) {
            say("The connection couldn't be opened.");
            j->state = N_IDLE;
            return -1;
        }
        j->state = N_CONNECT;
        j->last = now;
    }
    if (j->state == N_CONNECT) {
        int st = NetTCPState(j->conn);
        if (st == kNetEstablished) {
            j->state = N_SEND;
            j->last = now;
        } else if (st == kNetClosed || (int32_t)(now - j->last) > 20 * 60) {
            say("%s didn't accept the connection.", what);
            job_close(j);
            return -1;
        } else {
            return 0;
        }
    }
    if (j->state == N_SEND) {
        while (j->req_sent < j->req_n) {
            int k = NetTCPSend(j->conn, j->req + j->req_sent, j->req_n - j->req_sent);
            if (k == E_AGAIN || k == 0)
                return 0;
            if (k < 0) {
                say("Sending to %s failed.", what);
                job_close(j);
                return -1;
            }
            j->req_sent += k;
        }
        j->state = N_HEAD;
        j->last = now;
    }
    if (j->state == N_HEAD) {
        for (;;) {
            int k = NetTCPReceive(j->conn, j->head + j->head_n, (int)sizeof j->head - 1 - j->head_n);
            if (k == E_AGAIN)
                break;
            if (k <= 0) {
                say("%s closed the connection without answering.", what);
                job_close(j);
                return -1;
            }
            j->head_n += k;
            j->last = now;
            j->head[j->head_n] = 0;
            /* the head ends at a blank line */
            for (int i = 3; i < j->head_n; i++)
                if (j->head[i] == '\n' && (j->head[i - 1] == '\n' || (j->head[i - 1] == '\r' && j->head[i - 2] == '\n'))) {
                    head_len = i + 1;
                    return 1;
                }
            if (j->head_n >= (int)sizeof j->head - 1) {
                say("%s's answer was too long.", what);
                job_close(j);
                return -1;
            }
        }
        if ((int32_t)(now - j->last) > 20 * 60) {
            say("%s didn't answer.", what);
            job_close(j);
            return -1;
        }
    }
    return 0;
}

/* The response head in j: its HTTP status (ICY counts as HTTP), and the
 * parsed fields; -1 if it isn't HTTP. */
static int job_status(struct netjob *j, struct bw_http *h)
{
    char tmp[8200];
    int n = head_len;
    if (n > (int)sizeof tmp - 8)
        n = (int)sizeof tmp - 8;
    if (!memcmp(j->head, "ICY ", 4)) {          /* "ICY 200 OK": an old Shoutcast answer */
        memcpy(tmp, "HTTP/1.0 ", 9);
        memcpy(tmp + 9, j->head + 4, (size_t)(n - 4));
        n += 5;
    } else {
        memcpy(tmp, j->head, (size_t)n);
    }
    tmp[n] = 0;
    if (bw_http_head(tmp, (size_t)n, h) <= 0)
        return -1;
    return h->status;
}

static bool url_is_playlist(const char *path)
{
    char p[256];
    jb_copy(p, sizeof p, path, -1);
    for (char *q = p; *q; q++)
        if (*q == '?') {
            *q = 0;
            break;
        }
    return jb_has_ext(p, "pls") || jb_has_ext(p, "m3u") || jb_has_ext(p, "m3u8");
}

static void begin_stream(void)
{
    radio = true;
    pstate = P_PLAYING;
    ib_lo = ib_hi = 0;
    mp3_init(&mdec);
    pcm_n = pcm_at = 0;
    song_samples = skip_samples = total_samples = 0;
    seek_ms = 0;
    f_rate = 0;
    song_gen++;
    rebuffering = true;
    prebuffer = 48 * 1024;
}

/* Play the station at url. */
static void play_station(const char *name, const char *url)
{
    stop_output();
    close_file();
    cur_song = -1;
    jb_copy(station_name, sizeof station_name, name, -1);
    jb_copy(station_url, sizeof station_url, url, -1);
    rj.redirects = 0;
    radio = true;
    pstate = P_PLAYING;
    jb_icy_start(&icy, 0);
    begin_stream();
    if (!job_start(&rj, url, true)) {
        stop_all();
        redraw();
        return;
    }
    say("Connecting to %s\xc9", name);
    redraw();
}

static void play_station_row(int r)
{
    if (r < 0 || r >= nrows)
        return;
    const struct jb_station *st = src == SRC_FIND ? &found[rows[r]] : &stations[rows[r]];
    if (!st->mp3) {
        say("\"%s\" doesn't send MP3 sound, which is what Jukebox plays.", st->name);
        return;
    }
    play_station(st->name, st->url);
}

static void radio_fail(void)
{
    stop_all();
    redraw();
}

/* Keep the station's sound coming (from the main loop and the sound
 * callback): read what has arrived, and start the sound once there is
 * enough. */
static void net_pump(void)
{
    if (!radio || rj.state == N_IDLE)
        return;
    if (rj.state < N_BODY) {
        int r = job_step(&rj, station_name[0] ? station_name : "The station");
        if (r < 0) {
            radio_fail();
            return;
        }
        if (r == 0)
            return;
        struct bw_http h;
        int st = job_status(&rj, &h);
        if ((st == 301 || st == 302 || st == 303 || st == 307 || st == 308) && h.location[0]) {
            char next[BW_URL_MAX];
            char base[300];
            bw_url_format(&rj.u, base, sizeof base);
            bw_url_resolve(base, h.location, next, sizeof next);
            if (++rj.redirects > 5) {
                say("The station's address leads round in circles.");
                radio_fail();
                return;
            }
            int redirects = rj.redirects;
            if (!job_start(&rj, next, true)) {
                radio_fail();
                return;
            }
            rj.redirects = redirects;
            return;
        }
        if (st != 200) {
            if (st < 0)
                say("The station's answer wasn't one Jukebox understands.");
            else
                say("The station answered with error %d.", st);
            radio_fail();
            return;
        }
        char v[64];
        bool pl = url_is_playlist(rj.u.path) || !strcmp(h.ctype, "audio/x-scpls") || !strcmp(h.ctype, "audio/x-mpegurl") ||
                  !strcmp(h.ctype, "audio/mpegurl") || !strcmp(h.ctype, "application/pls+xml") ||
                  !strcmp(h.ctype, "application/vnd.apple.mpegurl");
        if (!pl && h.ctype[0] && strcmp(h.ctype, "audio/mpeg") && strcmp(h.ctype, "audio/mp3") &&
            strcmp(h.ctype, "audio/mpeg3") && strcmp(h.ctype, "application/octet-stream")) {
            if (!strcmp(h.ctype, "audio/aac") || !strcmp(h.ctype, "audio/aacp") || !strcmp(h.ctype, "audio/mp4"))
                say("This station sends AAC sound; Jukebox plays MP3 stations.");
            else if (!strcmp(h.ctype, "audio/ogg") || !strcmp(h.ctype, "application/ogg"))
                say("This station sends Ogg sound; Jukebox plays MP3 stations.");
            else
                say("This station sends \"%s\", not MP3 sound.", h.ctype);
            radio_fail();
            return;
        }
        int after = rj.head_n - head_len;
        if (pl) {
            body_n = 0;
            if (after > 0 && after < BODY_CAP) {
                memcpy(body, rj.head + head_len, (size_t)after);
                body_n = after;
            }
            body_is_playlist = true;
            rj.state = N_BODY;
            return;
        }
        int mi = jb_header(rj.head, head_len, "icy-metaint", v, sizeof v) ? jb_atoi(v) : 0;
        jb_icy_start(&icy, mi);
        char nm[JB_TITLE];
        if (jb_header(rj.head, head_len, "icy-name", nm, sizeof nm) && nm[0] && !station_name[0])
            jb_copy(station_name, sizeof station_name, nm, -1);
        rj.state = N_STREAM;
        if (after > 0) {
            memcpy(ib, rj.head + head_len, (size_t)after);
            ib_hi = jb_icy_feed(&icy, ib, after);
        }
        say("Buffering %s\xc9", station_name);
    }
    if (rj.state == N_BODY) {                       /* a playlist: read it all, then go to its stream */
        for (;;) {
            int k = NetTCPReceive(rj.conn, body + body_n, BODY_CAP - 1 - body_n);
            if (k == E_AGAIN) {
                if ((int32_t)(TickCount() - rj.last) > 20 * 60) {
                    say("The station's playlist didn't arrive.");
                    radio_fail();
                }
                return;
            }
            if (k > 0) {
                body_n += k;
                rj.last = TickCount();
                if (body_n < BODY_CAP - 1)
                    continue;
            }
            break;
        }
        body[body_n] = 0;
        char next[256];
        if (!jb_playlist_url(body, body_n, next, sizeof next)) {
            say("The station's playlist has no stream Jukebox can play.");
            radio_fail();
            return;
        }
        if (++rj.redirects > 5 || !job_start(&rj, next, true)) {
            radio_fail();
            return;
        }
        return;
    }
    if (rj.state == N_STREAM) {
        if (ib_lo > IB_SIZE / 2 || IB_SIZE - ib_hi < 16384) {
            memmove(ib, ib + ib_lo, (size_t)(ib_hi - ib_lo));
            ib_hi -= ib_lo;
            ib_lo = 0;
        }
        for (int rounds = 0; rounds < 8 && IB_SIZE - ib_hi > 4096; rounds++) {
            int k = NetTCPReceive(rj.conn, ib + ib_hi, IB_SIZE - ib_hi);
            if (k == E_AGAIN)
                break;
            if (k <= 0) {
                say("The station stopped sending.");
                radio_fail();
                return;
            }
            ib_hi += jb_icy_feed(&icy, ib + ib_hi, k);
            rj.last = TickCount();
        }
        if ((int32_t)(TickCount() - rj.last) > 15 * 60) {
            say("The station has gone quiet.");
            radio_fail();
            return;
        }
        if (icy.new_title) {
            icy.new_title = false;
            info_until = TickCount() + 5 * 60;
            redraw();
        }
        if (rebuffering && ib_hi - ib_lo >= prebuffer) {
            rebuffering = false;
            status[0] = 0;
            if (!chan) {
                struct mp3_header h;
                int o = mp3_find(ib + ib_lo, ib_hi - ib_lo, &h);
                if (o < 0) {
                    say("The station isn't sending MP3 sound.");
                    radio_fail();
                    return;
                }
                f_rate = h.rate;
                prebuffer = h.bitrate * 1000 / 8 * 2;     /* after this, two seconds' worth before going on */
                if (prebuffer < 16384)
                    prebuffer = 16384;
                if (!start_output(h.rate)) {
                    say("The sound can't be started.");
                    radio_fail();
                    return;
                }
            }
            redraw();
        }
    }
}

/* ---- the station directory (radio-browser.info, over HTTP) ---- */
#define DIRECTORY_HOST "all.api.radio-browser.info"
static struct netjob dj;
static char dj_query[64];
static char *dbody;                     /* its answer */
static int dbody_n;

static void directory_search(const char *q)
{
    if (!q[0])
        return;
    jb_copy(dj_query, sizeof dj_query, q, -1);
    char utf[200], enc[400], url[700];
    macroman_to_utf8((const uint8_t *)q, (int)strlen(q), utf, sizeof utf);
    enc[0] = 0;
    bw_url_encode(enc, sizeof enc, utf);
    ksnprintf(url, sizeof url,
              "http://" DIRECTORY_HOST "/json/stations/search?%s=%s&codec=MP3&is_https=false&hidebroken=true"
              "&order=clickcount&reverse=true&limit=%d",
              search_by_genre ? "tag" : "name", enc, MAX_FOUND);
    dbody_n = 0;
    if (job_start(&dj, url, false))
        say("Searching the station directory for \"%s\"\xc9", q);
}

static void directory_pump(void)
{
    if (dj.state == N_IDLE)
        return;
    if (dj.state < N_BODY) {
        int r = job_step(&dj, "The station directory");
        if (r <= 0)
            return;
        struct bw_http h;
        int st = job_status(&dj, &h);
        if (st >= 300 && st < 400) {
            if (!strncmp_(h.location, "https:", 6))
                say("The station directory only answers securely (https), which Ninefold can't do yet. Use "
                    "Radio > Add Station to type a station's address.");
            else
                say("The station directory sent Jukebox elsewhere (%d).", st);
            job_close(&dj);
            return;
        }
        if (st != 200) {
            say("The station directory answered with error %d.", st);
            job_close(&dj);
            return;
        }
        int after = dj.head_n - head_len;
        dbody_n = after > 0 ? after : 0;
        memcpy(dbody, dj.head + head_len, (size_t)dbody_n);
        dj.state = N_BODY;
        dj.req_n = h.chunked;                       /* remembered for the end */
    }
    for (;;) {
        int k = NetTCPReceive(dj.conn, dbody + dbody_n, BODY_CAP - 1 - dbody_n);
        if (k == E_AGAIN) {
            if ((int32_t)(TickCount() - dj.last) > 30 * 60) {
                say("The station directory stopped answering.");
                job_close(&dj);
            }
            return;
        }
        if (k > 0 && dbody_n + k < BODY_CAP - 1) {
            dbody_n += k;
            dj.last = TickCount();
            continue;
        }
        break;
    }
    if (dj.req_n)
        dbody_n = (int)bw_http_dechunk(dbody, (size_t)dbody_n);
    job_close(&dj);
    nfound = jb_parse_stations(dbody, dbody_n, found, MAX_FOUND);
    int ok = 0;                                     /* those Jukebox can play first */
    for (int i = 0; i < nfound; i++)
        if (found[i].mp3 && !found[i].https) {
            struct jb_station t = found[ok];
            found[ok++] = found[i];
            found[i] = t;
        }
    nfound = ok;
    if (!nfound)
        say("No MP3 stations found for \"%s\".", dj_query);
    else
        say("%d station%s found for \"%s\". Double-click one to listen.", nfound, nfound == 1 ? "" : "s", dj_query);
    if (src == SRC_FIND) {
        build_rows();
        redraw();
    }
}

/* ======================================================================
 * Visuals: drawn into a canvas of host pixels, turned into a PixMap's
 * and copied (scaled) into the window, or the whole screen
 * ====================================================================== */
#define VMAX_W 640
#define VMAX_H 400
static struct vz_canvas vc;
static struct vz_analysis vza;
static struct vz_audio vaud;
static uint32_t *vbuf[2];
static PixMapHandle vpm;
static uint8_t *vpx;
static Rect vis_dest;                   /* where the picture goes (local) */
static int vis_w, vis_h;
static uint32_t vis_last;
static WindowPtr fs_win;                /* full screen */

static int vz_mode_saved(void) { return vc.mode; }

static void vis_size(const Rect *dest)
{
    vis_dest = *dest;
    int w = dest->right - dest->left, h = dest->bottom - dest->top;
    int scale = 1;
    while (w / scale > VMAX_W || h / scale > VMAX_H)
        scale++;
    w /= scale, h /= scale;
    if (w < 8)
        w = 8;
    if (h < 8)
        h = 8;
    if (w != vis_w || h != vis_h) {
        vis_w = w, vis_h = h;
        vz_init(&vc, vbuf[0], vbuf[1], w, h);
    }
}

/* The station's or song's title for showing. */
static void now_title(char *t, int cap, char *sub, int scap)
{
    t[0] = sub[0] = 0;
    if (resume_station && !radio && cur_song < 0) {
        jb_copy(t, cap, station_name, -1);
        jb_copy(sub, scap, "Paused: press Play to listen again", -1);
    } else if (radio) {
        jb_copy(t, cap, icy.title[0] ? icy.title : station_name, -1);
        jb_copy(sub, scap, icy.title[0] ? station_name : "Internet radio", -1);
    } else if (cur_song >= 0) {
        const struct song *s = &songs[cur_song];
        jb_copy(t, cap, s->title, -1);
        if (s->artist[0] && s->album[0])
            ksnprintf(sub, (size_t)scap, "%s \xd1 %s", s->artist, s->album);
        else
            jb_copy(sub, scap, s->artist[0] ? s->artist : s->album, -1);
    }
}

static void vis_frame(void)
{
    if (!vpx)
        return;
    /* the samples being heard now */
    uint32_t at = pstate == P_PLAYING ? heard_samples() : vw;
    for (int i = 0; i < VZ_N; i++)
        vaud.wave[i] = pstate == P_PLAYING ? vring[(at - VZ_N + (uint32_t)i) & (VRING - 1)] : 0;
    vz_analyse(&vza, &vaud, out_rate ? out_rate : 44100);
    vz_draw(&vc, &vaud);
    const uint32_t *s = vc.buf[vc.cur];
    for (int y = 0; y < vis_h; y++) {
        uint32_t *o = (uint32_t *)(vpx + (size_t)y * VMAX_W * 4);
        const uint32_t *in = s + y * vis_w;
        for (int x = 0; x < vis_w; x++)
            o[x] = __builtin_bswap32(in[x]);      /* 0x00RRGGBB to the PixMap's bytes 0, R, G, B */
    }
    GrafPtr port;
    GetPort(&port);
    Rect srcr = rect(0, 0, vis_h, vis_w);
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&black);
    RGBBackColor(&white);
    CopyBits(rd32(vpm), port + 2, &srcr, &vis_dest, 0, 0);
    if (fs_win && TickCount() < info_until) {       /* the song's name, over the picture */
        char t[128], sub[128];
        now_title(t, sizeof t, sub, sizeof sub);
        TextFont(systemFont);
        TextSize(24);
        TextFace(bold);
        int x = vis_dest.left + 48, y = vis_dest.bottom - 84;
        set_rgb(0x000000);
        draw_fit(x + 2, y + 2, t, vis_dest.right - x - 48);
        set_rgb(0xffffff);
        draw_fit(x, y, t, vis_dest.right - x - 48);
        TextSize(14);
        TextFace(0);
        set_rgb(0xd8d8e8);
        draw_fit(x, y + 28, sub, vis_dest.right - x - 48);
        TextFont(applFont);
        TextSize(12);
    }
}

static void list_rect(Rect *r);

static void full_screen(bool on)
{
    if (on == (fs_win != 0))
        return;
    if (on) {
        GrafPtr save, wm;
        GetPort(&save);
        GetWMgrPort(&wm);
        SetPort(wm);
        Rect sr;
        GetPortRect(&sr);
        SetPort(save);
        HideMenuBar();
        fs_win = NewCWindow(0, &sr, (const uint8_t *)"\0", true, plainDBox, kFirstWindowOfClass, false, 0);
        if (!fs_win) {
            ShowMenuBar();
            return;
        }
        SetPort(fs_win);
        Rect r;
        GetPortRect(&r);
        set_rgb(0);
        PaintRect(&r);
        vis_size(&r);
        HideCursor();
        info_until = TickCount() + 5 * 60;
    } else {
        ShowCursor();
        DisposeWindow(fs_win);
        fs_win = 0;
        ShowMenuBar();
        DrawMenuBar();
        SetPort(win);
        if (show_vis) {
            Rect r;
            list_rect(&r);
            vis_size(&r);
        }
        redraw();
    }
}

/* ======================================================================
 * Drawing the window
 * ====================================================================== */
static int win_w, win_h;

static void list_rect(Rect *r) { *r = rect(TOP_H, SIDE_W, win_h - BOT_H, win_w); }

/* the top bar's parts */
static Rect r_prev(void) { return rect(19, 14, 51, 46); }
static Rect r_play(void) { return rect(14, 52, 56, 94); }
static Rect r_next(void) { return rect(19, 100, 51, 132); }
static Rect r_vol(void) { return rect(28, 150, 42, 238); }
static Rect r_lcd(void) { return rect(8, 254, 62, win_w - 236); }
static Rect r_progress(void)
{
    Rect l = r_lcd();
    return rect(l.bottom - 15, l.left + 50, l.bottom - 9, l.right - 50);
}
static Rect r_search(void) { return rect(25, win_w - 222, 45, win_w - 58); }
static Rect r_visbtn(void) { return rect(19, win_w - 48, 51, win_w - 14); }
/* the bottom bar's */
static Rect r_newpl(void) { return rect(win_h - BOT_H + 4, 8, win_h - 4, 30); }
static Rect r_shuffle(void) { return rect(win_h - BOT_H + 4, 36, win_h - 4, 96); }
static Rect r_repeat(void) { return rect(win_h - BOT_H + 4, 102, win_h - 4, 162); }

static void gradient(const Rect *r, uint32_t a, uint32_t b)
{
    int h = r->bottom - r->top;
    for (int y = 0; y < h; y++) {
        int t = h > 1 ? y * 255 / (h - 1) : 0;
        uint32_t c = 0;
        for (int sh = 0; sh < 24; sh += 8) {
            int ca = (int)(a >> sh & 255), cb = (int)(b >> sh & 255);
            c |= (uint32_t)(ca + (cb - ca) * t / 255) << sh;
        }
        Rect l = rect(r->top + y, r->left, r->top + y + 1, r->right);
        fill_rgb(&l, c);
    }
}

/* A filled triangle pointing right (dir 1) or left (-1), x the point's opposite side. */
static void triangle(int x, int cy, int h, int dir)
{
    for (int i = 0; i <= h; i++) {
        int half = h / 2 - (i * h / 2) / (h ? h : 1);
        (void)half;
    }
    for (int dx = 0; dx < h; dx++) {
        int half = (h - dx) / 2 + 0;
        int px = dir > 0 ? x + dx : x - dx;
        Rect l = rect(cy - half, px, cy + half + ((h - dx) & 1), px + 1);
        PaintRect(&l);
    }
}

static void round_button(const Rect *r, bool down)
{
    set_rgb(0x6a6e7a);
    PaintOval(r);
    Rect in = *r;
    InsetRect(&in, 1, 1);
    int h = in.bottom - in.top;
    for (int y = 0; y < h; y++) {           /* a lit dome: light at the top */
        int t = y * 255 / (h - 1);
        uint32_t c = down ? 0xb8bcc8 - (uint32_t)(t / 8) * 0x010101 : 0xfbfbfd - (uint32_t)(t * 60 / 255) * 0x010101;
        set_rgb(c);
        /* the oval's width on this row */
        int rr = h / 2, dy = y - rr;
        int half = (int)vz_isqrt((uint64_t)(rr * rr - dy * dy > 0 ? rr * rr - dy * dy : 0));
        int cx = (in.left + in.right) / 2;
        Rect l = rect(in.top + y, cx - half, in.top + y + 1, cx + half);
        PaintRect(&l);
    }
}

static void draw_transport(void)
{
    Rect r = r_prev();
    round_button(&r, false);
    set_rgb(0x2a2d36);
    triangle(r.left + 15, (r.top + r.bottom) / 2, 9, -1);
    triangle(r.left + 22, (r.top + r.bottom) / 2, 9, -1);
    Rect bar = rect((r.top + r.bottom) / 2 - 5, r.left + 8, (r.top + r.bottom) / 2 + 5, r.left + 10);
    PaintRect(&bar);
    r = r_next();
    round_button(&r, false);
    set_rgb(0x2a2d36);
    triangle(r.left + 9, (r.top + r.bottom) / 2, 9, 1);
    triangle(r.left + 16, (r.top + r.bottom) / 2, 9, 1);
    bar = rect((r.top + r.bottom) / 2 - 5, r.right - 10, (r.top + r.bottom) / 2 + 5, r.right - 8);
    PaintRect(&bar);
    r = r_play();
    round_button(&r, false);
    set_rgb(0x2a2d36);
    int cy = (r.top + r.bottom) / 2;
    if (pstate == P_PLAYING) {
        Rect a = rect(cy - 8, r.left + 14, cy + 8, r.left + 19), b = rect(cy - 8, r.left + 23, cy + 8, r.left + 28);
        PaintRect(&a);
        PaintRect(&b);
    } else {
        triangle(r.left + 16, cy, 15, 1);
    }
    /* volume: a speaker, a groove and a knob */
    Rect v = r_vol();
    set_rgb(0x4a4e5a);
    Rect sp = rect(v.top + 4, v.left - 10, v.top + 10, v.left - 7);
    PaintRect(&sp);
    triangle(v.left - 4, v.top + 7, 7, -1);
    Rect groove = rect(v.top + 5, v.left + 4, v.top + 9, v.right - 4);
    fill_rgb(&groove, 0x9a9eaa);
    Rect lit = rect(v.top + 5, v.left + 4, v.top + 9, v.left + 4 + (v.right - v.left - 8) * volume / 256);
    fill_rgb(&lit, 0x5a7ad0);
    int kx = v.left + 4 + (v.right - v.left - 8) * volume / 256;
    Rect knob = rect(v.top, kx - 6, v.bottom, kx + 6);
    round_button(&knob, false);
}

static void draw_lcd(void)
{
    Rect l = r_lcd();
    set_rgb(0x7c8070);
    FrameRoundRect(&l, 14, 14);
    Rect in = l;
    InsetRect(&in, 1, 1);
    gradient(&in, 0xf4f6ea, 0xdfe4cc);
    /* rounded corners: repaint them with the bar's colour */
    char t[128], sub[128];
    now_title(t, sizeof t, sub, sizeof sub);
    int w = in.right - in.left - 24;
    TextFont(systemFont);
    TextSize(12);
    TextFace(bold);
    set_rgb(0x20241a);
    if (!t[0]) {
        const char *idle = scanning ? "Looking for music\xc9" : nsongs ? "Jukebox" : "No music yet";
        int tw = str_width(idle);
        MoveTo((int16_t)((in.left + in.right - tw) / 2), (int16_t)(in.top + 19));
        uint8_t p[64];
        DrawString(nf_pstr(p, idle));
        TextFace(0);
        TextFont(applFont);
        TextSize(11);
        const char *hint = nsongs ? "Double-click a song, or choose a station." : "Put MP3 or WAV files in the Music folder, or choose File > Add.";
        set_rgb(0x50544a);
        tw = str_width(hint);
        if (tw > w)
            tw = w;
        draw_fit((in.left + in.right - tw) / 2, in.top + 37, hint, w);
        TextSize(12);
        return;
    }
    int tw = str_width(t);
    draw_fit(tw < w ? (in.left + in.right - tw) / 2 : in.left + 12, in.top + 16, t, w);
    TextFace(0);
    TextFont(applFont);
    TextSize(11);
    set_rgb(0x40443a);
    tw = str_width(sub);
    draw_fit(tw < w ? (in.left + in.right - tw) / 2 : in.left + 12, in.top + 30, sub, w);
    if (!radio && cur_song < 0) {               /* a paused station: no time to show */
        TextSize(12);
        return;
    }
    /* time, and the progress bar (or "live") */
    Rect pr = r_progress();
    char a[16], b[16];
    uint32_t pos = position_ms();
    jb_format_time(pos, a, sizeof a);
    set_rgb(0x30342a);
    MoveTo((int16_t)(in.left + 10), (int16_t)(pr.bottom + 1));
    uint8_t p[32];
    DrawString(nf_pstr(p, a));
    if (radio) {
        const char *live = rebuffering ? "Buffering\xc9" : pstate == P_PAUSED ? "Paused" : "Live";
        MoveTo((int16_t)(in.right - 10 - str_width(live)), (int16_t)(pr.bottom + 1));
        DrawString(nf_pstr(p, live));
        Rect track = pr;
        fill_rgb(&track, 0xc8ccb8);
        int n = (int)(TickCount() / 4 % 40);
        for (int x = pr.left + n - 40; x < pr.right; x += 40) {
            Rect seg = rect(pr.top, x < pr.left ? pr.left : x, pr.bottom, x + 20 > pr.right ? pr.right : x + 20);
            if (seg.right > seg.left && pstate == P_PLAYING && !rebuffering)
                fill_rgb(&seg, 0x8a9a70);
        }
    } else {
        uint32_t len = song_ms ? song_ms : (cur_song >= 0 ? songs[cur_song].ms : 0);
        uint32_t left = len > pos ? len - pos : 0;
        ksnprintf(b, sizeof b, "-%s", "");
        jb_format_time(left, b + 1, (int)sizeof b - 1);
        MoveTo((int16_t)(in.right - 10 - str_width(b)), (int16_t)(pr.bottom + 1));
        DrawString(nf_pstr(p, b));
        Rect track = pr;
        fill_rgb(&track, 0xc8ccb8);
        set_rgb(0x9a9e8a);
        FrameRect(&track);
        if (len) {
            int x = pr.left + (int)((uint64_t)(pr.right - pr.left) * (pos < len ? pos : len) / len);
            Rect done = rect(pr.top, pr.left, pr.bottom, x);
            fill_rgb(&done, 0x6a7a50);
            Rect diamond = rect(pr.top - 3, x - 4, pr.bottom + 3, x + 4);
            set_rgb(0x30342a);
            PaintOval(&diamond);
        }
    }
    TextSize(12);
}

static void draw_search(void)
{
    Rect r = r_search();
    fill_rgb(&r, 0xffffff);
    set_rgb(search_focus ? 0x5a7ad0 : 0x8a8e9a);
    FrameRoundRect(&r, 18, 18);
    if (search_focus) {
        Rect r2 = r;
        InsetRect(&r2, -1, -1);
        FrameRoundRect(&r2, 20, 20);
    }
    /* a magnifying glass */
    Rect lens = rect(r.top + 5, r.left + 8, r.top + 13, r.left + 16);
    set_rgb(0x60646e);
    FrameOval(&lens);
    MoveTo((int16_t)(r.left + 15), (int16_t)(r.top + 12));
    LineTo((int16_t)(r.left + 18), (int16_t)(r.top + 15));
    TextFont(applFont);
    TextSize(12);
    TextFace(0);
    if (search[0]) {
        set_rgb(0x101010);
        draw_fit(r.left + 24, r.top + 15, search, r.right - r.left - 32);
    } else {
        set_rgb(0x9a9ea8);
        draw_fit(r.left + 24, r.top + 15, src == SRC_FIND ? (search_by_genre ? "Find stations by genre" : "Find stations")
                                                         : "Search", r.right - r.left - 32);
    }
    if (search_focus && (TickCount() / 30) % 2 == 0) {
        int x = r.left + 24 + str_width(search) + 1;
        if (x < r.right - 6) {
            set_rgb(0x101010);
            MoveTo((int16_t)x, (int16_t)(r.top + 4));
            LineTo((int16_t)x, (int16_t)(r.top + 16));
        }
    }
}

static void draw_visbtn(void)
{
    Rect r = r_visbtn();
    round_button(&r, show_vis);
    /* a little wave */
    set_rgb(show_vis ? 0x3050b0 : 0x3a3e48);
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    MoveTo((int16_t)(cx - 9), (int16_t)cy);
    for (int x = -9; x <= 9; x++)
        LineTo((int16_t)(cx + x), (int16_t)(cy - VZ_SIN(x * 57) * 6 / 32767));
    Rect bar1 = rect(cy + 4, cx - 6, cy + 7, cx - 4), bar2 = rect(cy + 2, cx - 1, cy + 7, cx + 1), bar3 = rect(cy + 3, cx + 4, cy + 7, cx + 6);
    PaintRect(&bar1);
    PaintRect(&bar2);
    PaintRect(&bar3);
}

static void draw_top(void)
{
    Rect t = rect(0, 0, TOP_H, win_w);
    gradient(&t, 0xf3f3f6, 0xc9cad2);
    Rect line = rect(TOP_H - 1, 0, TOP_H, win_w);
    fill_rgb(&line, 0x8a8c96);
    draw_transport();
    draw_lcd();
    draw_search();
    draw_visbtn();
}

/* ---- the sidebar ---- */
struct side_item { int src; const char *name; int y; };
static struct side_item side[SRC_PL0 + MAX_PL];
static int nside;
static int side_heads[3];

static void layout_side(void)
{
    int y = TOP_H + 8;
    nside = 0;
    side_heads[0] = y + 11;
    y += 18;
    static const char *const lib[] = { "Songs", "Artists", "Albums" };
    for (int i = 0; i < 3; i++, y += 20)
        side[nside++] = (struct side_item){ i, lib[i], y };
    y += 8;
    side_heads[1] = y + 11;
    y += 18;
    side[nside++] = (struct side_item){ SRC_RADIO, "My Stations", y };
    y += 20;
    side[nside++] = (struct side_item){ SRC_FIND, "Find Stations", y };
    y += 28;
    side_heads[2] = y + 11;
    y += 18;
    for (int p = 0; p < npls; p++, y += 20)
        side[nside++] = (struct side_item){ SRC_PL0 + p, pls[p].name, y };
}

static void side_icon(int s, int x, int y, bool white)
{
    set_rgb(white ? 0xffffff : 0x50607a);
    Rect r;
    switch (s) {
    case SRC_SONGS:                             /* a note */
        r = rect(y + 9, x + 2, y + 14, x + 8);
        PaintOval(&r);
        r = rect(y + 1, x + 7, y + 12, x + 8);
        PaintRect(&r);
        r = rect(y + 1, x + 7, y + 3, x + 12);
        PaintRect(&r);
        break;
    case SRC_ARTISTS:                           /* a head and shoulders */
        r = rect(y + 1, x + 4, y + 7, x + 10);
        PaintOval(&r);
        r = rect(y + 8, x + 1, y + 16, x + 13);
        PaintOval(&r);
        break;
    case SRC_ALBUMS:                            /* a disc */
        r = rect(y + 1, x, y + 15, x + 14);
        PaintOval(&r);
        set_rgb(white ? 0x3d6fd9 : 0xe4e8f0);
        r = rect(y + 6, x + 5, y + 10, x + 9);
        PaintOval(&r);
        break;
    case SRC_RADIO:                             /* a mast and its waves */
    case SRC_FIND:
        r = rect(y + 6, x + 6, y + 15, x + 8);
        PaintRect(&r);
        r = rect(y + 3, x + 3, y + 11, x + 11);
        FrameOval(&r);
        r = rect(y, x, y + 14, x + 14);
        if (s == SRC_FIND) {
            r = rect(y + 1, x + 1, y + 9, x + 9);
            FrameOval(&r);
            MoveTo((int16_t)(x + 8), (int16_t)(y + 8));
            LineTo((int16_t)(x + 13), (int16_t)(y + 13));
        } else {
            FrameOval(&r);
        }
        break;
    default:                                    /* a list */
        for (int i = 0; i < 4; i++) {
            r = rect(y + 2 + i * 3 + 1, x + 1, y + 2 + i * 3 + 2, x + 3);
            PaintRect(&r);
            r = rect(y + 2 + i * 3 + 1, x + 5, y + 2 + i * 3 + 2, x + 13);
            PaintRect(&r);
        }
        break;
    }
}

static int drop_target = -1;            /* a playlist being dragged to */

static void draw_side(void)
{
    layout_side();
    Rect s = rect(TOP_H, 0, win_h - BOT_H, SIDE_W);
    fill_rgb(&s, 0xe6e9f0);
    Rect edge = rect(TOP_H, SIDE_W - 1, win_h - BOT_H, SIDE_W);
    fill_rgb(&edge, 0xa0a4ae);
    static const char *const heads[3] = { "LIBRARY", "RADIO", "PLAYLISTS" };
    TextFont(applFont);
    TextSize(10);
    TextFace(bold);
    set_rgb(0x7a8090);
    for (int i = 0; i < 3; i++) {
        MoveTo(12, (int16_t)side_heads[i]);
        uint8_t p[32];
        DrawString(nf_pstr(p, heads[i]));
    }
    if (!npls) {
        TextFace(0);
        TextSize(11);
        draw_fit(24, side_heads[2] + 18, "(+ makes one)", SIDE_W - 30);
    }
    TextSize(12);
    for (int i = 0; i < nside; i++) {
        bool on = side[i].src == src || (filter_kind && side[i].src == filter_kind && src == filter_kind);
        bool drop = side[i].src == drop_target;
        if (side[i].y + 20 > win_h - BOT_H)
            break;
        if (on || drop) {
            Rect h = rect(side[i].y, 1, side[i].y + 20, SIDE_W - 1);
            if (drop) {
                set_rgb(0x3d6fd9);
                PenSize(2, 2);
                FrameRoundRect(&h, 8, 8);
                PenSize(1, 1);
            } else {
                gradient(&h, 0x6a90e8, 0x3d6fd9);
            }
        }
        side_icon(side[i].src, 16, side[i].y + 2, on && !drop);
        TextFace(on ? bold : 0);
        set_rgb(on && !drop ? 0xffffff : 0x20242c);
        draw_fit(38, side[i].y + 15, side[i].name, SIDE_W - 46);
    }
    TextFace(0);
}

/* ---- the list ---- */
struct col { const char *name; int x, w; int key; };
static struct col cols[5];
static int ncols;

static void layout_cols(void)
{
    Rect L;
    list_rect(&L);
    int w = L.right - L.left - SB_W, x = L.left;
    ncols = 0;
    if (is_song_view()) {
        int tw = w * 36 / 100, aw = w * 24 / 100;
        cols[ncols++] = (struct col){ "Name", x, tw, COL_TITLE };
        cols[ncols++] = (struct col){ "Time", x + tw, 52, COL_TIME };
        cols[ncols++] = (struct col){ "Artist", x + tw + 52, aw, COL_ARTIST };
        cols[ncols++] = (struct col){ "Album", x + tw + 52 + aw, w - tw - 52 - aw, COL_ALBUM };
    } else if (src == SRC_ARTISTS) {
        cols[ncols++] = (struct col){ "Artist", x, w - 90, -1 };
        cols[ncols++] = (struct col){ "Songs", x + w - 90, 90, -1 };
    } else if (src == SRC_ALBUMS) {
        cols[ncols++] = (struct col){ "Album", x, w * 45 / 100, -1 };
        cols[ncols++] = (struct col){ "Artist", x + w * 45 / 100, w * 40 / 100, -1 };
        cols[ncols++] = (struct col){ "Songs", x + w * 85 / 100, w - w * 85 / 100, -1 };
    } else {
        cols[ncols++] = (struct col){ "Station", x, w * 46 / 100, -1 };
        cols[ncols++] = (struct col){ "Genre", x + w * 46 / 100, w * 28 / 100, -1 };
        cols[ncols++] = (struct col){ "Bit rate", x + w * 74 / 100, w * 14 / 100, -1 };
        cols[ncols++] = (struct col){ "Country", x + w * 88 / 100, w - w * 88 / 100, -1 };
    }
}

static int visible_rows(void)
{
    Rect L;
    list_rect(&L);
    return (L.bottom - L.top - HEAD_H) / ROW_H;
}

static void cell_text(int r, int c, char *out, int cap)
{
    out[0] = 0;
    int v = rows[r];
    if (is_song_view()) {
        const struct song *s = &songs[v];
        switch (c) {
        case 0: jb_copy(out, cap, s->title, -1); break;
        case 1: if (s->ms) jb_format_time(s->ms, out, cap); break;
        case 2: jb_copy(out, cap, s->artist[0] ? s->artist : "Unknown Artist", -1); break;
        case 3: jb_copy(out, cap, s->album, -1); break;
        }
    } else if (src == SRC_ARTISTS || src == SRC_ALBUMS) {
        const struct song *s = &songs[groups[v].first];
        if (c == ncols - 1)
            ksnprintf(out, (size_t)cap, "%d", groups[v].count);
        else if (src == SRC_ARTISTS || c == 1)
            jb_copy(out, cap, s->artist[0] ? s->artist : "Unknown Artist", -1);
        else
            jb_copy(out, cap, s->album[0] ? s->album : "Unknown Album", -1);
    } else {
        const struct jb_station *st = src == SRC_FIND ? &found[v] : &stations[v];
        switch (c) {
        case 0: jb_copy(out, cap, st->name, -1); break;
        case 1: jb_copy(out, cap, st->genre, -1); break;
        case 2: if (st->bitrate) ksnprintf(out, (size_t)cap, "%d kbit/s", st->bitrate); break;
        case 3: jb_copy(out, cap, st->country, -1); break;
        }
    }
}

static void draw_scrollbar(void)
{
    Rect L;
    list_rect(&L);
    Rect sb = rect(L.top, L.right - SB_W, L.bottom, L.right);
    fill_rgb(&sb, 0xeceef2);
    set_rgb(0xb0b4bc);
    MoveTo((int16_t)sb.left, (int16_t)sb.top);
    LineTo((int16_t)sb.left, (int16_t)sb.bottom);
    int vis = visible_rows();
    if (nrows <= vis)
        return;
    int track = sb.bottom - sb.top - 4;
    int th = track * vis / nrows;
    if (th < 24)
        th = 24;
    int ty = sb.top + 2 + (track - th) * top_row / (nrows - vis);
    Rect thumb = rect(ty, sb.left + 3, ty + th, sb.right - 2);
    set_rgb(0x9aa0ac);
    PaintRoundRect(&thumb, 10, 10);
}

static void draw_list(void)
{
    if (show_vis || fs_win) {
        Rect L;
        list_rect(&L);
        if (fs_win) {                           /* the pictures are on the whole screen just now */
            fill_rgb(&L, 0x0c0c1c);
            return;
        }
        vis_size(&L);
        vis_frame();
        return;
    }
    layout_cols();
    Rect L;
    list_rect(&L);
    Rect h = rect(L.top, L.left, L.top + HEAD_H, L.right - SB_W);
    gradient(&h, 0xfafafc, 0xdcdee4);
    Rect hl = rect(L.top + HEAD_H - 1, L.left, L.top + HEAD_H, L.right - SB_W);
    fill_rgb(&hl, 0xa0a4ae);
    TextFont(applFont);
    TextSize(11);
    for (int c = 0; c < ncols; c++) {
        bool sorted = cols[c].key == sort_col && cols[c].key >= 0 && src == SRC_SONGS;
        if (sorted) {
            Rect sh = rect(L.top, cols[c].x, L.top + HEAD_H - 1, cols[c].x + cols[c].w);
            gradient(&sh, 0xdde6f8, 0xb8c8ec);
        }
        TextFace(sorted ? bold : 0);
        set_rgb(0x30343c);
        draw_fit(cols[c].x + 8, L.top + 13, cols[c].name, cols[c].w - 12);
        if (c) {
            Rect sep = rect(L.top + 3, cols[c].x, L.top + HEAD_H - 3, cols[c].x + 1);
            fill_rgb(&sep, 0xb8bcc4);
        }
    }
    TextFace(0);
    TextSize(12);
    int vis = visible_rows() + 1;
    for (int i = 0; i < vis; i++) {
        int r = top_row + i;
        int y = L.top + HEAD_H + i * ROW_H;
        if (y >= L.bottom)
            break;
        Rect row = rect(y, L.left, y + ROW_H > L.bottom ? L.bottom : y + ROW_H, L.right - SB_W);
        bool on = r == sel && r < nrows;
        if (on)
            gradient(&row, 0x5a86e4, 0x3d6fd9);
        else
            fill_rgb(&row, i & 1 ? 0xf1f4fa : 0xffffff);
        if (r >= nrows)
            continue;
        bool playing = is_song_view() && rows[r] == cur_song && !radio;
        if (!playing && (src == SRC_RADIO || src == SRC_FIND) && radio) {
            const struct jb_station *st = src == SRC_FIND ? &found[rows[r]] : &stations[rows[r]];
            playing = !strcmp(st->url, station_url);
        }
        for (int c = 0; c < ncols; c++) {
            char t[128];
            cell_text(r, c, t, sizeof t);
            set_rgb(on ? 0xffffff : c == 0 ? 0x101218 : 0x404450);
            int x = cols[c].x + 8;
            if (c == 0) {
                x += 14;
                if (playing) {                  /* a speaker by what is playing */
                    set_rgb(on ? 0xffffff : 0x3d6fd9);
                    Rect sp = rect(y + 7, cols[0].x + 6, y + 11, cols[0].x + 8);
                    PaintRect(&sp);
                    triangle(cols[0].x + 13, y + 9, 7, -1);
                    set_rgb(on ? 0xffffff : 0x101218);
                }
            }
            if (c == 1 && is_song_view()) {     /* times right-aligned */
                int tw = str_width(t);
                x = cols[c].x + cols[c].w - 8 - tw;
            }
            draw_fit(x, y + 13, t, cols[c].x + cols[c].w - x - 6);
        }
    }
    if (!nrows) {
        set_rgb(0x8a8e98);
        const char *m = src == SRC_FIND ? "Type a station's name (or a genre) above and press Return."
                      : src == SRC_RADIO ? "No stations yet: use Find Stations, or Radio > Add Station."
                      : src >= SRC_PL0 ? "Drag songs here from the library."
                      : search[0] ? "Nothing matches." : scanning ? "Looking for music\xc9" : "No songs yet.";
        int tw = str_width(m);
        draw_fit((L.left + L.right - tw) / 2 > L.left + 8 ? (L.left + L.right - tw) / 2 : L.left + 8,
                 L.top + HEAD_H + 40, m, L.right - L.left - 16);
    }
    draw_scrollbar();
}

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(status, sizeof status, fmt, ap);
    va_end(ap);
    status_until = TickCount() + 8 * 60;
    if (win) {
        GrafPtr save;
        GetPort(&save);
        SetPort(win);
        Rect r = rect(win_h - BOT_H, 0, win_h, win_w);
        InvalRect(&r);
        SetPort(save);
    }
}

static void pill(const Rect *r, const char *label, bool on)
{
    if (on)
        gradient(r, 0x6a90e8, 0x3d6fd9);
    else
        gradient(r, 0xfbfbfd, 0xd8dae0);
    set_rgb(on ? 0x2a4ea8 : 0x8a8e98);
    FrameRoundRect(r, 8, 8);
    TextSize(11);
    set_rgb(on ? 0xffffff : 0x30343c);
    int tw = str_width(label);
    MoveTo((int16_t)((r->left + r->right - tw) / 2), (int16_t)(r->bottom - 5));
    uint8_t p[32];
    DrawString(nf_pstr(p, label));
    TextSize(12);
}

static void draw_bottom(void)
{
    Rect b = rect(win_h - BOT_H, 0, win_h, win_w);
    gradient(&b, 0xe6e7ec, 0xc4c6ce);
    Rect line = rect(win_h - BOT_H, 0, win_h - BOT_H + 1, win_w);
    fill_rgb(&line, 0x8a8c96);
    Rect r = r_newpl();
    pill(&r, "+", false);
    r = r_shuffle();
    pill(&r, "Shuffle", shuffle);
    r = r_repeat();
    pill(&r, repeat == 2 ? "Repeat 1" : "Repeat", repeat != 0);
    char t[160];
    if (status[0] && TickCount() < status_until) {
        jb_copy(t, sizeof t, status, -1);
    } else if (scanning) {
        ksnprintf(t, sizeof t, "Looking for music\xc9 %d found", nsongs);
    } else if (is_song_view()) {
        uint64_t ms = 0;
        for (int i = 0; i < nrows; i++)
            ms += songs[rows[i]].ms;
        uint32_t mins = (uint32_t)(ms / 60000);
        if (mins >= 120)
            ksnprintf(t, sizeof t, "%d song%s, %u.%u hours", nrows, nrows == 1 ? "" : "s", mins / 60, mins % 60 / 6);
        else
            ksnprintf(t, sizeof t, "%d song%s, %u minutes", nrows, nrows == 1 ? "" : "s", mins);
    } else if (src == SRC_ARTISTS) {
        ksnprintf(t, sizeof t, "%d artist%s", nrows, nrows == 1 ? "" : "s");
    } else if (src == SRC_ALBUMS) {
        ksnprintf(t, sizeof t, "%d album%s", nrows, nrows == 1 ? "" : "s");
    } else {
        ksnprintf(t, sizeof t, "%d station%s", nrows, nrows == 1 ? "" : "s");
    }
    TextSize(11);
    set_rgb(0x30343c);
    int x0 = 176, w = win_w - x0 - 24;
    int tw = str_width(t);
    draw_fit(tw < w ? x0 + (w - tw) / 2 : x0, win_h - 8, t, w);
    TextSize(12);
    /* a grow box's ridges */
    set_rgb(0x8a8c96);
    for (int i = 0; i < 3; i++) {
        MoveTo((int16_t)(win_w - 4 - i * 4), (int16_t)(win_h - 2));
        LineTo((int16_t)(win_w - 2), (int16_t)(win_h - 4 - i * 4));
    }
}

static void draw_all(void)
{
    Rect pr;
    GetPortRect(&pr);
    win_w = pr.right - pr.left;
    win_h = pr.bottom - pr.top;
    TextFont(applFont);
    TextSize(12);
    draw_top();
    draw_side();
    draw_list();
    draw_bottom();
}

/* ======================================================================
 * Doing things
 * ====================================================================== */
static void wait_tick(void)
{
    EventRecord e;
    WaitNextEvent(0, &e, 1, 0);         /* lets the sound callback run while the mouse is held */
}

static bool in(const Rect *r, Point p) { return p.h >= r->left && p.h < r->right && p.v >= r->top && p.v < r->bottom; }

static void refresh_top(void)
{
    SetPort(win);
    Rect t = rect(0, 0, TOP_H, win_w);
    InvalRect(&t);
}

static void new_playlist(void)
{
    if (npls >= MAX_PL) {
        ask_note("There are as many playlists as Jukebox can keep.");
        return;
    }
    char name[JB_NAME];
    ksnprintf(name, sizeof name, "Playlist %d", npls + 1);
    if (!ask_text("Name of the new playlist:", name, sizeof name))
        return;
    jb_copy(pls[npls].name, sizeof pls[npls].name, name, -1);
    clean_field(pls[npls].name);
    pls[npls].n = 0;
    npls++;
    save_library();
    set_source(SRC_PL0 + npls - 1);
}

static void add_to_playlist(int p, int song)
{
    if (p < 0 || p >= npls || song < 0)
        return;
    struct playlist *pl = &pls[p];
    if (pl->n >= PL_MAX) {
        say("\"%s\" is full.", pl->name);
        return;
    }
    pl->items[pl->n++] = (uint16_t)song;
    save_library();
    say("\"%s\" added to \"%s\".", songs[song].title, pl->name);
    if (src == SRC_PL0 + p)
        build_rows();
}

static void keep_station(const struct jb_station *st)
{
    for (int i = 0; i < nstations; i++)
        if (!strcmp(stations[i].url, st->url)) {
            say("\"%s\" is in My Stations already.", st->name);
            return;
        }
    if (nstations >= MAX_STATIONS) {
        say("My Stations is full.");
        return;
    }
    stations[nstations++] = *st;
    save_library();
    say("\"%s\" added to My Stations.", st->name);
}

/* Remove the selected row from where it is (a playlist, the library, My Stations). */
static void delete_selected(void)
{
    if (sel < 0 || sel >= nrows)
        return;
    int v = rows[sel];
    if (src >= SRC_PL0) {
        struct playlist *pl = &pls[src - SRC_PL0];
        for (int i = 0; i < pl->n; i++)
            if (pl->items[i] == v) {
                memmove(&pl->items[i], &pl->items[i + 1], (size_t)(pl->n - i - 1) * sizeof pl->items[0]);
                pl->n--;
                break;
            }
    } else if (src == SRC_RADIO) {
        memmove(&stations[v], &stations[v + 1], (size_t)(nstations - v - 1) * sizeof stations[0]);
        nstations--;
    } else if (is_song_view()) {
        if (v == cur_song)
            stop_all();
        /* out of the library, and every playlist; the numbers after it shift down */
        for (int p = 0; p < npls; p++) {
            int o = 0;
            for (int i = 0; i < pls[p].n; i++)
                if (pls[p].items[i] != v)
                    pls[p].items[o++] = (uint16_t)(pls[p].items[i] > v ? pls[p].items[i] - 1 : pls[p].items[i]);
            pls[p].n = o;
        }
        memmove(&songs[v], &songs[v + 1], (size_t)(nsongs - v - 1) * sizeof songs[0]);
        nsongs--;
        if (cur_song > v)
            cur_song--;
        norder = 0;
        say("Removed from the library (the file is still on the card).");
    } else {
        return;
    }
    int s = sel;
    save_library();
    build_rows();
    sel = s < nrows ? s : nrows - 1;
    redraw();
}

static void add_files(void)
{
    StandardFileReply reply;
    StandardGetFile(NULL, -1, NULL, &reply);
    if (!reply.sfGood)
        return;
    char path[PATH_MAX_], name[64];
    if (NFSpecToPath(&reply.sfFile, path, sizeof path) != noErr)
        return;
    jb_copy(name, sizeof name, (const char *)reply.sfFile.name + 1, reply.sfFile.name[0]);
    /* its folder, with every song in it */
    int n = (int)strlen(path);
    while (n > 1 && path[n - 1] != '/')
        n--;
    char folder[PATH_MAX_];
    jb_copy(folder, sizeof folder, path, n > 1 ? n - 1 : n);
    int i = add_song(path, name);
    if (i < 0) {
        ask_note("That file isn't an MP3 or WAV file Jukebox can play.");
        return;
    }
    save_library();
    scan_folder_later(folder);
    say("Adding the music in that folder\xc9");
    build_rows();
    redraw();
}

static void open_spec(const FSSpec *spec)
{
    char path[PATH_MAX_], name[64];
    if (NFSpecToPath(spec, path, sizeof path) != noErr)
        return;
    jb_copy(name, sizeof name, (const char *)spec->name + 1, spec->name[0]);
    if (jb_has_ext(name, "pls") || jb_has_ext(name, "m3u")) {
        /* a station's playlist file: play the stream it names */
        int16_t r;
        if (FSpOpenDF(spec, 1, &r) != noErr)
            return;
        int32_t k = BODY_CAP - 1;
        FSRead(r, &k, body);
        FSClose(r);
        char url[256], title[JB_TITLE];
        if (k > 0 && jb_playlist_url(body, (int)k, url, sizeof url)) {
            jb_title_from_name(name, title, sizeof title);
            play_station(title, url);
        } else {
            ask_note("That playlist has no internet radio address in it.");
        }
        return;
    }
    int i = add_song(path, name);
    if (i < 0) {
        ask_note("That file isn't an MP3 or WAV file Jukebox can play.");
        return;
    }
    if (lib_dirty)
        save_library();
    set_source(SRC_SONGS);
    for (int r = 0; r < nrows; r++)
        if (rows[r] == i) {
            sel = r;
            play_from_rows(r);
            break;
        }
}

/* Open the selected group (artist, album): its songs. */
static void open_group(int r)
{
    const struct song *s = &songs[groups[rows[r]].first];
    filter_kind = src;
    jb_copy(filter_name, sizeof filter_name, src == SRC_ARTISTS ? s->artist : s->album, -1);
    jb_copy(filter_artist, sizeof filter_artist, s->artist, -1);
    search[0] = 0;
    sel = -1;
    top_row = 0;
    build_rows();
    redraw();
}

static void scroll_to_sel(void)
{
    int vis = visible_rows();
    if (sel < 0)
        return;
    if (sel < top_row)
        top_row = sel;
    if (sel >= top_row + vis)
        top_row = sel - vis + 1;
}

/* Drag song row r: to a playlist in the sidebar. */
static void drag_row(int r, Point start)
{
    Point p = start;
    bool moved = false;
    while (StillDown()) {
        wait_tick();
        GetMouse(&p);
        if (!moved && (p.h - start.h) * (p.h - start.h) + (p.v - start.v) * (p.v - start.v) < 25)
            continue;
        moved = true;
        int t = -1;
        if (p.h < SIDE_W)
            for (int i = 0; i < nside; i++)
                if (side[i].src >= SRC_PL0 && p.v >= side[i].y && p.v < side[i].y + 20)
                    t = side[i].src;
        if (t != drop_target) {
            drop_target = t;
            draw_side();
        }
    }
    if (drop_target >= SRC_PL0)
        add_to_playlist(drop_target - SRC_PL0, rows[r]);
    drop_target = -1;
    if (moved)
        draw_side();
}

static void click_list(Point p, bool dbl)
{
    Rect L;
    list_rect(&L);
    if (show_vis) {
        if (dbl)
            full_screen(true);
        return;
    }
    if (p.h >= L.right - SB_W) {                   /* the scroll bar */
        int vis = visible_rows();
        if (nrows <= vis)
            return;
        int track = L.bottom - L.top - 4;
        int th = track * vis / nrows;
        if (th < 24)
            th = 24;
        int ty = L.top + 2 + (track - th) * top_row / (nrows - vis);
        if (p.v >= ty && p.v < ty + th) {           /* drag the thumb */
            int grab = p.v - ty, last = -1;
            while (StillDown()) {
                wait_tick();
                Point m;
                GetMouse(&m);
                int y = m.v - grab - L.top - 2;
                int t = track > th ? y * (nrows - vis) / (track - th) : 0;
                if (t < 0)
                    t = 0;
                if (t > nrows - vis)
                    t = nrows - vis;
                if (t != last) {
                    top_row = last = t;
                    draw_list();
                }
            }
        } else {                                    /* a page up or down */
            top_row += p.v < ty ? -vis : vis;
            if (top_row > nrows - vis)
                top_row = nrows - vis;
            if (top_row < 0)
                top_row = 0;
            draw_list();
        }
        return;
    }
    if (p.v < L.top + HEAD_H) {                     /* a column heading: sort by it */
        if (src != SRC_SONGS)
            return;
        for (int c = 0; c < ncols; c++)
            if (p.h >= cols[c].x && p.h < cols[c].x + cols[c].w && cols[c].key >= 0) {
                sort_col = cols[c].key;
                build_rows();
                redraw();
            }
        return;
    }
    int r = top_row + (p.v - L.top - HEAD_H) / ROW_H;
    if (r >= nrows) {
        sel = -1;
        draw_list();
        return;
    }
    sel = r;
    draw_list();
    if (dbl) {
        if (src == SRC_ARTISTS || src == SRC_ALBUMS)
            open_group(r);
        else if (src == SRC_RADIO || src == SRC_FIND)
            play_station_row(r);
        else
            play_from_rows(r);
        return;
    }
    if (is_song_view())
        drag_row(r, p);
}

static void click_side(Point p, bool dbl)
{
    for (int i = 0; i < nside; i++)
        if (p.v >= side[i].y && p.v < side[i].y + 20) {
            if (dbl && side[i].src >= SRC_PL0) {
                struct playlist *pl = &pls[side[i].src - SRC_PL0];
                char name[JB_NAME];
                jb_copy(name, sizeof name, pl->name, -1);
                if (ask_text("Rename the playlist:", name, sizeof name)) {
                    clean_field(name);
                    jb_copy(pl->name, sizeof pl->name, name, -1);
                    save_library();
                }
                redraw();
                return;
            }
            set_source(side[i].src);
            return;
        }
}

static void click_top(Point p)
{
    Rect r;
    if (r = r_play(), in(&r, p)) {
        play_pause();
    } else if (r = r_prev(), in(&r, p)) {
        next_song(-1, true);
    } else if (r = r_next(), in(&r, p)) {
        next_song(1, true);
    } else if (r = r_vol(), (p.h >= r.left - 8 && p.h < r.right + 8 && p.v >= r.top - 4 && p.v < r.bottom + 4)) {
        do {
            Point m;
            GetMouse(&m);
            int v = (m.h - r.left - 4) * 256 / (r.right - r.left - 8);
            volume = v < 0 ? 0 : v > 256 ? 256 : v;
            set_volume();
            draw_top();
            wait_tick();
        } while (StillDown());
        lib_dirty = true;
    } else if (r = r_progress(), (!radio && cur_song >= 0 && p.h >= r.left - 4 && p.h < r.right + 4 && p.v >= r.top - 6 &&
                                  p.v < r.bottom + 6)) {
        uint32_t len = song_ms;
        Point m = p;
        while (StillDown()) {
            wait_tick();
            GetMouse(&m);
        }
        if (len) {
            int x = m.h < r.left ? r.left : m.h > r.right ? r.right : m.h;
            seek_to((uint32_t)((uint64_t)(x - r.left) * len / (uint32_t)(r.right - r.left)));
        }
    } else if (r = r_search(), in(&r, p)) {
        search_focus = true;
    } else if (r = r_visbtn(), in(&r, p)) {
        show_vis = !show_vis;
        redraw();
        return;
    } else {
        search_focus = false;
    }
    refresh_top();
}

static void click_bottom(Point p)
{
    Rect r;
    if (r = r_newpl(), in(&r, p))
        new_playlist();
    else if (r = r_shuffle(), in(&r, p))
        shuffle = !shuffle, lib_dirty = true;
    else if (r = r_repeat(), in(&r, p))
        repeat = (repeat + 1) % 3, lib_dirty = true;
    SetPort(win);
    Rect b = rect(win_h - BOT_H, 0, win_h, win_w);
    InvalRect(&b);
}

static uint32_t last_click;
static Point last_click_at;

static void content_click(const EventRecord *e)
{
    SetPort(win);
    Point p = e->where;
    GlobalToLocal(&p);
    bool dbl = e->when - last_click < 30 && (p.h - last_click_at.h) * (p.h - last_click_at.h) +
                                                    (p.v - last_click_at.v) * (p.v - last_click_at.v) < 25;
    last_click = dbl ? 0 : e->when;
    last_click_at = p;
    if (p.v < TOP_H) {
        click_top(p);
        return;
    }
    if (search_focus && src != SRC_FIND) {
        search_focus = false;
        refresh_top();
    }
    if (p.v >= win_h - BOT_H)
        click_bottom(p);
    else if (p.h < SIDE_W)
        click_side(p, dbl);
    else
        click_list(p, dbl);
}

static void key_down(char ch, int mods)
{
    uint8_t c = (uint8_t)ch;
    if (fs_win) {
        if (c == 27 || c == 13)
            full_screen(false);
        else if (c == 0x1c || c == 0x1d) {
            vc.mode = (vc.mode + (c == 0x1d ? 1 : VZ_COUNT - 1)) % VZ_COUNT;
            info_until = 0;
            vis_w = 0;
            vis_size(&vis_dest);
            lib_dirty = true;
        } else if (c == ' ')
            play_pause();
        return;
    }
    if (search_focus) {
        size_t n = strlen(search);
        if (c == 13 || c == 3) {
            if (src == SRC_FIND)
                directory_search(search);
            else
                search_focus = false;
        } else if (c == 8) {
            if (n)
                search[n - 1] = 0;
        } else if (c == 27) {
            search[0] = 0;
            search_focus = false;
        } else if (c >= ' ' && c != 0x7f && n + 1 < sizeof search) {
            search[n] = (char)c;
            search[n + 1] = 0;
        } else if (c < 0x1c || c > 0x1f) {
            return;
        }
        if (c < 0x1c || c > 0x1f) {
            if (src != SRC_FIND) {
                sel = -1;
                top_row = 0;
                build_rows();
            }
            redraw();
            return;
        }
    }
    switch (c) {
    case ' ':
        play_pause();
        return;
    case 13:
    case 3:
        if (sel >= 0) {
            if (src == SRC_ARTISTS || src == SRC_ALBUMS)
                open_group(sel);
            else if (src == SRC_RADIO || src == SRC_FIND)
                play_station_row(sel);
            else
                play_from_rows(sel);
        }
        return;
    case 0x1e:                                  /* up */
    case 0x1f:                                  /* down */
        if (!nrows)
            return;
        sel = sel < 0 ? 0 : sel + (c == 0x1f ? 1 : -1);
        if (sel < 0)
            sel = 0;
        if (sel >= nrows)
            sel = nrows - 1;
        scroll_to_sel();
        if (!show_vis)
            draw_list();
        return;
    case 0x1c:                                  /* left: back from an artist or album */
        if (filter_kind) {
            set_source(filter_kind);
            return;
        }
        if (mods & optionKey)
            next_song(-1, true);
        return;
    case 0x1d:
        if (mods & optionKey)
            next_song(1, true);
        return;
    case 8:
    case 0x7f:
        delete_selected();
        return;
    case 27:
        if (filter_kind)
            set_source(filter_kind);
        return;
    }
    if (c > ' ' && c != 0x7f) {                 /* typing searches */
        search_focus = true;
        key_down(ch, mods);
    }
}

/* ---- menus ---- */
static void update_menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), c = GetMenuHandle(M_CONTROLS), r = GetMenuHandle(M_RADIO),
               v = GetMenuHandle(M_VISUALS), e = GetMenuHandle(M_EDIT);
    if (src >= SRC_PL0) {
        EnableItem(f, I_RENAMEPL);
        EnableItem(f, I_DELPL);
    } else {
        DisableItem(f, I_RENAMEPL);
        DisableItem(f, I_DELPL);
    }
    if (sel >= 0 && (is_song_view() || src == SRC_RADIO))
        EnableItem(e, I_CLEAR);
    else
        DisableItem(e, I_CLEAR);
    uint8_t p[64];
    SetMenuItemText(c, I_PLAY, nf_pstr(p, pstate == P_PLAYING ? "Pause" : "Play"));
    CheckItem(c, I_SHUFFLE, shuffle);
    CheckItem(c, I_REPEAT_OFF, repeat == 0);
    CheckItem(c, I_REPEAT_ALL, repeat == 1);
    CheckItem(c, I_REPEAT_ONE, repeat == 2);
    if (src == SRC_FIND && sel >= 0)
        EnableItem(r, I_KEEP);
    else
        DisableItem(r, I_KEEP);
    if (src == SRC_RADIO && sel >= 0)
        EnableItem(r, I_FORGET);
    else
        DisableItem(r, I_FORGET);
    CheckItem(r, I_BYNAME, !search_by_genre);
    CheckItem(r, I_BYGENRE, search_by_genre);
    CheckItem(v, I_SHOWVIS, show_vis);
    for (int i = 0; i < VZ_COUNT; i++)
        CheckItem(v, (int16_t)(I_VIS0 + i), vc.mode == i);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_ADD)
            add_files();
        else if (item == I_RESCAN) {
            char m[PATH_MAX_];
            ksnprintf(m, sizeof m, "%s/Music", volume_root);
            scan_folder_later(m);
            say("Looking for new music in the Music folder\xc9");
        } else if (item == I_NEWPL)
            new_playlist();
        else if (item == I_RENAMEPL && src >= SRC_PL0) {
            char name[JB_NAME];
            jb_copy(name, sizeof name, pls[src - SRC_PL0].name, -1);
            if (ask_text("Rename the playlist:", name, sizeof name)) {
                clean_field(name);
                jb_copy(pls[src - SRC_PL0].name, JB_NAME, name, -1);
                save_library();
            }
            redraw();
        } else if (item == I_DELPL && src >= SRC_PL0) {
            int p = src - SRC_PL0;
            uint16_t *keep = pls[p].items;
            for (int i = p; i < npls - 1; i++) {
                pls[i] = pls[i + 1];
            }
            npls--;
            pls[npls].items = keep;             /* each slot keeps an item array of its own */
            save_library();
            set_source(SRC_SONGS);
        } else if (item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (item == I_CLEAR)
            delete_selected();
        else if (item == I_SELALL)
            ;
        break;
    case M_CONTROLS:
        if (item == I_PLAY)
            play_pause();
        else if (item == I_NEXT)
            next_song(1, true);
        else if (item == I_PREV)
            next_song(-1, true);
        else if (item == I_SHUFFLE)
            shuffle = !shuffle;
        else if (item >= I_REPEAT_OFF && item <= I_REPEAT_ONE)
            repeat = item - I_REPEAT_OFF;
        else if (item == I_VOLUP || item == I_VOLDOWN) {
            volume += item == I_VOLUP ? 32 : -32;
            volume = volume < 0 ? 0 : volume > 256 ? 256 : volume;
            set_volume();
        }
        lib_dirty = true;
        redraw();
        break;
    case M_RADIO:
        if (item == I_FIND) {
            set_source(SRC_FIND);
        } else if (item == I_ADDURL) {
            char url[256] = "http://";
            if (ask_text("The station's address (an http:// stream, .pls or .m3u):", url, sizeof url)) {
                char name[JB_TITLE];
                struct bw_url u;
                if (!bw_url_parse(url, &u)) {
                    ask_note("That isn't a web address.");
                    break;
                }
                jb_copy(name, sizeof name, u.host, -1);
                if (!ask_text("A name for the station:", name, sizeof name))
                    jb_copy(name, sizeof name, u.host, -1);
                struct jb_station st;
                memset(&st, 0, sizeof st);
                jb_copy(st.name, sizeof st.name, name, -1);
                clean_field(st.name);
                jb_copy(st.url, sizeof st.url, url, -1);
                clean_field(st.url);
                st.mp3 = true;
                keep_station(&st);
                set_source(SRC_RADIO);
                play_station(st.name, st.url);
            }
        } else if (item == I_KEEP && src == SRC_FIND && sel >= 0) {
            keep_station(&found[rows[sel]]);
        } else if (item == I_FORGET && src == SRC_RADIO) {
            delete_selected();
        } else if (item == I_BYNAME || item == I_BYGENRE) {
            search_by_genre = item == I_BYGENRE;
            lib_dirty = true;
            refresh_top();
        }
        break;
    case M_VISUALS:
        if (item == I_SHOWVIS) {
            show_vis = !show_vis;
            redraw();
        } else if (item == I_FULL) {
            full_screen(!fs_win);
        } else if (item >= I_VIS0 && item < I_VIS0 + VZ_COUNT) {
            vc.mode = item - I_VIS0;
            vis_w = 0;
            if (!show_vis && !fs_win)
                show_vis = true;
            redraw();
            lib_dirty = true;
        }
        break;
    }
    HiliteMenu(0);
}

static void mouse_down(const EventRecord *e)
{
    if (fs_win) {
        full_screen(false);
        return;
    }
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 4000, 8000 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGrow: {
        Rect lim = { 400, 680, 4000, 8000 };
        int32_t sz = GrowWindow(w, e->where, &lim);
        if (sz) {
            SizeWindow(w, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
            SetPort(win);
            redraw();
        }
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quitting = true;
        break;
    case inZoomIn:
    case inZoomOut:
        if (TrackBox(w, e->where, (int16_t)part)) {
            ZoomWindow(w, (int16_t)part, true);
            redraw();
        }
        break;
    case inContent:
        if (w != FrontWindow())
            SelectWindow(w);
        else if (w == win)
            content_click(e);
        break;
    }
}

static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    OSErr e = AEGetParamDesc(ev, keyDirectObject, typeAEList, &docs);
    if (e != noErr)
        return e;
    int32_t n = 0;
    AECountItems(&docs, &n);
    for (int32_t i = 1; i <= n; i++) {
        FSSpec spec;
        AEKeyword key;
        DescType type;
        int32_t got;
        if (AEGetNthPtr(&docs, i, typeFSS, &key, &type, &spec, (int32_t)sizeof spec, &got) == noErr)
            open_spec(&spec);
    }
    AEDisposeDesc(&docs);
    return noErr;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quitting = true;
    return noErr;
}

static Ptr alloc(uint32_t n)
{
    Ptr p = NewPtrClear(n);
    return p;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    /* memory: the library, lists, buffers and the visualisers' pictures */
    Ptr p_songs = alloc(MAX_SONGS * sizeof(struct song)), p_rows = alloc(MAX_SONGS * sizeof(int) + 64),
        p_order = alloc(MAX_SONGS * sizeof(int) + 64), p_groups = alloc(MAX_SONGS * sizeof(struct group) + 64),
        p_pl = alloc(MAX_PL * PL_MAX * 2), p_st = alloc(MAX_STATIONS * sizeof(struct jb_station)),
        p_found = alloc(MAX_FOUND * sizeof(struct jb_station)), p_ib = alloc(IB_SIZE + 16), p_body = alloc(BODY_CAP), p_dbody = alloc(BODY_CAP),
        p_tag = alloc(TAG_READ + 16), p_dirs = alloc(SCAN_DIRS * PATH_MAX_), p_files = alloc(SCAN_FILES * (PATH_MAX_ + 64)),
        p_v0 = alloc(VMAX_W * VMAX_H * 4), p_v1 = alloc(VMAX_W * VMAX_H * 4);
    vpm = NewPixMap32(VMAX_W, VMAX_H);
    if (!p_songs || !p_rows || !p_order || !p_groups || !p_pl || !p_st || !p_found || !p_ib || !p_body || !p_dbody || !p_tag ||
        !p_dirs || !p_files || !p_v0 || !p_v1 || !vpm) {
        ask_note("Jukebox hasn't enough memory to start. Give it more with Get Info in the Finder.");
        return 1;
    }
    songs = Gn(p_songs, MAX_SONGS * sizeof(struct song));
    rows = Gn(p_rows, MAX_SONGS * sizeof(int));
    order = Gn(p_order, MAX_SONGS * sizeof(int));
    groups = Gn(p_groups, MAX_SONGS * sizeof(struct group));
    uint16_t *pl_items = Gn(p_pl, MAX_PL * PL_MAX * 2);
    for (int i = 0; i < MAX_PL; i++)
        pls[i].items = pl_items + i * PL_MAX;
    stations = Gn(p_st, MAX_STATIONS * sizeof(struct jb_station));
    found = Gn(p_found, MAX_FOUND * sizeof(struct jb_station));
    ib = Gn(p_ib, IB_SIZE);
    body = Gn(p_body, BODY_CAP);
    dbody = Gn(p_dbody, BODY_CAP);
    tagbuf = Gn(p_tag, TAG_READ);
    scan_dirs = Gn(p_dirs, SCAN_DIRS * PATH_MAX_);
    scan_files = Gn(p_files, SCAN_FILES * (PATH_MAX_ + 64));
    vbuf[0] = Gn(p_v0, VMAX_W * VMAX_H * 4);
    vbuf[1] = Gn(p_v1, VMAX_W * VMAX_H * 4);
    vpx = Gn(rd32(rd32(vpm)), VMAX_W * VMAX_H * 4);
    rj.conn = dj.conn = -1;

    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);

    /* where Jukebox is: its library file is beside it; the card's Music folder is looked through */
    {
        FSSpec me;
        uint8_t pn[16];
        char path[PATH_MAX_];
        OSErr fe = FSMakeFSSpec(0, 0, nf_pstr(pn, LIB_NAME), &me);
        OSErr pe = fe == noErr || fe == fnfErr ? NFSpecToPath(&me, path, sizeof path) : fe;
        if (pe == noErr || pe == fnfErr) {          /* fnfErr: no library yet, the first time */
            int n = 1;
            while (path[n] && path[n] != '/')
                n++;
            jb_copy(volume_root, sizeof volume_root, path, n);
        }
    }
    load_library();
    vc.mode = vz_saved_mode;
    win = GetNewCWindow(128, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    {
        Rect pr;
        GetPortRect(&pr);
        win_w = pr.right, win_h = pr.bottom;
    }
    vis_size(&(Rect){ TOP_H, SIDE_W, (int16_t)(win_h - BOT_H), (int16_t)win_w });
    ShowWindow(win);
    SelectWindow(win);
    build_rows();
    {
        char m[PATH_MAX_];
        ksnprintf(m, sizeof m, "%s/Music", volume_root);
        FSSpec fs;
        if (volume_root[0] && NFPathToSpec(m, &fs) == noErr)
            scan_folder_later(m);
    }

    uint32_t last_top = 0, last_save = TickCount();
    while (!quitting) {
        EventRecord e;
        bool busy = pstate == P_PLAYING || scanning || rj.state != N_IDLE || dj.state != N_IDLE || show_vis || fs_win;
        bool ev = WaitNextEvent(everyEvent, &e, busy ? 1 : 20, 0);
        net_pump();
        directory_pump();
        scan_step();
        if (advance) {
            advance = false;
            next_song(1, false);
        }
        if (rate_changed) {
            rate_changed = false;
            if (radio && f_rate)
                start_output(f_rate);
        }
        uint32_t now = TickCount();
        if ((show_vis || fs_win) && now - vis_last >= 2) {      /* 30 pictures a second */
            vis_last = now;
            GrafPtr save;
            GetPort(&save);
            SetPort(fs_win ? fs_win : win);
            vis_frame();
            SetPort(save);
        }
        if (!fs_win && now - last_top >= 30) {                   /* the time, twice a second */
            last_top = now;
            SetPort(win);
            draw_lcd();
            if (search_focus)
                draw_search();
            if (status[0] && now >= status_until) {
                status[0] = 0;
                draw_bottom();
            }
        }
        if (lib_dirty && !scanning && now - last_save > 600) {   /* settings changed: saved within ten seconds */
            last_save = now;
            save_library();
        }
        if (!ev)
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            if ((e.modifiers & cmdKey) && !fs_win) {
                update_menus();
                do_command(MenuKey((int16_t)(e.message & charCodeMask)));
            } else if ((e.modifiers & cmdKey) && (char)(e.message & charCodeMask) == 'f') {
                full_screen(false);
            } else {
                key_down((char)(e.message & charCodeMask), e.modifiers);
            }
            break;
        case updateEvt:
            if ((WindowPtr)e.message == win) {
                SetPort(win);
                BeginUpdate(win);
                draw_all();
                EndUpdate(win);
            } else if (fs_win && (WindowPtr)e.message == fs_win) {
                SetPort(fs_win);
                BeginUpdate(fs_win);
                EndUpdate(fs_win);
            }
            break;
        case activateEvt:
            redraw();
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    full_screen(false);
    stop_all();
    job_close(&dj);
    if (lib_dirty)
        save_library();
    DisposeWindow(win);
    return 0;
}
