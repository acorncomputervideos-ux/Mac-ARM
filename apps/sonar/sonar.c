/*
 * Sonar - a native Ninefold application (original code; docs/NATIVE.md,
 * docs/NETWORK.md, docs/SOUND.md).
 *
 * Type a host name or an address and press Return: Sonar looks the name
 * up, pings it four times, a second apart, and sounds a tone for each
 * reply, higher for a quick answer. It shows the network's settings at
 * the top of its window. It is the sample for the network calls (Net...)
 * and the Sound Manager in a native program.
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_SOUND = 131 };
enum { I_ABOUT = 1 };
enum { I_PING = 1, I_STOP = 2, I_QUIT = 4 };
enum { I_CLEAR = 3 };
enum { I_SOUND_ON = 1, I_LOW = 3, I_MIDDLE = 4, I_HIGH = 5 };

enum { PINGS = 4, LOG_LINES = 12, LINE = 16 };

static WindowPtr win;
static bool quitting;

static char host[64];                   /* what is typed */
static char log_[LOG_LINES][80];
static int log_n;

/* What a ping run is doing. */
static enum { IDLE, RESOLVING, PINGING } state;
static uint32_t target;                 /* the address being pinged */
static int sent, answered;
static uint16_t seq, seq_base = 1;
static uint32_t sent_at;                /* TickCount of the last ping */
static uint32_t total_ms;

static SndChannelPtr chan;              /* square wave; 0: no sound */
static bool sound_on = true;
static int pitch = 1;                   /* 0 low, 1 middle, 2 high */

static void redraw(void)
{
    SetPort(win);
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
}

static void say(const char *fmt, ...)
{
    if (log_n == LOG_LINES) {
        for (int i = 1; i < LOG_LINES; i++)
            memcpy(log_[i - 1], log_[i], sizeof log_[0]);
        log_n--;
    }
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(log_[log_n++], sizeof log_[0], fmt, ap);
    va_end(ap);
    redraw();
}

/* A tone for a reply: a MIDI note, higher for a faster answer. */
static void tone(uint32_t ms)
{
    if (!chan || !sound_on)
        return;
    int note = 72 + 12 * (pitch - 1) - (ms > 200 ? 7 : ms > 50 ? 4 : 0);
    SndCommand c = { freqDurationCmd, 240, note };   /* 240 half-ms: 120 ms */
    SndDoImmediate(chan, &(SndCommand){ quietCmd, 0, 0 });
    SndDoCommand(chan, &c, true);
}

static void stop(const char *why)
{
    if (state == PINGING && sent)
        say("%d sent, %d answered%s", sent, answered, why);
    else if (why[0])
        say("stopped%s", why);
    if (state == PINGING && answered)
        say("average %u ms", total_ms / (uint32_t)answered);
    state = IDLE;
}

static void start(void)
{
    if (!host[0]) {
        SysBeep(1);
        return;
    }
    NetInfo ni;
    NetGetInfo(&ni);
    if (!ni.ready) {
        say("The network is not ready: %s.", ni.status);
        SysBeep(1);
        return;
    }
    if (state != IDLE)
        stop(" (restarted)");
    sent = answered = 0;
    total_ms = 0;
    if (NetParseAddress(host, &target)) {
        state = PINGING;
        sent_at = 0;
    } else {
        state = RESOLVING;
        say("looking up %s...", host);
    }
}

/* Called every time round the event loop. */
static void step(void)
{
    if (state == RESOLVING) {
        int e = NetLookup(host, &target);
        if (e == E_AGAIN)
            return;
        if (e < 0) {
            say("%s: no such host (%d)", host, e);
            state = IDLE;
            SysBeep(1);
            return;
        }
        state = PINGING;
        sent_at = 0;
    }
    if (state != PINGING)
        return;
    uint32_t now = TickCount();
    if (sent > 0 && seq != 0) {                  /* waiting for a reply to seq */
        uint32_t rtt;
        if (NetPingReply(seq, &rtt) == 0) {
            uint32_t ms = (rtt + 500) / 1000;
            char a[20];
            NetFormatAddress(target, a, sizeof a);
            say("reply from %s: %u ms", a, ms);
            answered++;
            total_ms += ms;
            tone(ms);
            seq = 0;
        } else if (now - sent_at >= 120) {      /* two seconds */
            say("no reply (%d)", sent);
            seq = 0;
        }
    }
    if (seq == 0 && (sent == 0 || now - sent_at >= 60)) {
        if (sent == PINGS) {
            stop("");
            return;
        }
        seq = seq_base++;
        if (!seq_base)
            seq_base = 1;
        int e = NetPing(target, seq);
        if (e < 0) {
            say("can't ping (%d)", e);
            seq = 0;
            stop("");
            return;
        }
        sent++;
        sent_at = now;
    }
}

static void draw_text(int x, int y, const char *s)
{
    uint8_t p[256];
    MoveTo((int16_t)x, (int16_t)y);
    DrawString(nf_pstr(p, s));
}

static void draw(void)
{
    Rect r;
    GetPortRect(&r);
    EraseRect(&r);
    NetInfo ni;
    NetGetInfo(&ni);
    char a[20], m[20], g[20], d[20], t[128];
    NetFormatAddress(ni.ip, a, sizeof a);
    NetFormatAddress(ni.mask, m, sizeof m);
    NetFormatAddress(ni.router, g, sizeof g);
    NetFormatAddress(ni.dns, d, sizeof d);
    TextFace(bold);
    draw_text(12, 20, "Network");
    TextFace(0);
    ksnprintf(t, sizeof t, "%s%s", ni.status, ni.dhcp ? " (DHCP)" : "");
    draw_text(90, 20, t);
    ksnprintf(t, sizeof t, "Address %s   mask %s", ni.ip ? a : "none", m);
    draw_text(90, 20 + LINE, t);
    ksnprintf(t, sizeof t, "Router %s   DNS %s", g, d);
    draw_text(90, 20 + 2 * LINE, t);

    TextFace(bold);
    draw_text(12, 76, "Host");
    TextFace(0);
    Rect box = { 62, 88, 82, (int16_t)(r.right - 12) };
    FrameRect(&box);
    ksnprintf(t, sizeof t, "%s_", host);
    draw_text(94, 76, t);

    for (int i = 0; i < log_n; i++)
        draw_text(12, 104 + i * LINE, log_[i]);
}

static void update_menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), s = GetMenuHandle(M_SOUND);
    if (state == IDLE)
        DisableItem(f, I_STOP);
    else
        EnableItem(f, I_STOP);
    CheckItem(s, I_SOUND_ON, sound_on && chan);
    for (int i = 0; i < 3; i++)
        CheckItem(s, (int16_t)(I_LOW + i), pitch == i);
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
        if (item == I_PING)
            start();
        else if (item == I_STOP && state != IDLE)
            stop(" (stopped)");
        else if (item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (item == I_CLEAR) {
            log_n = 0;
            redraw();
        }
        break;
    case M_SOUND:
        if (item == I_SOUND_ON)
            sound_on = !sound_on;
        else if (item >= I_LOW && item <= I_HIGH) {
            pitch = item - I_LOW;
            tone(10);                           /* let it be heard */
        }
        break;
    }
    HiliteMenu(0);
}

static void key(char ch)
{
    size_t n = strlen(host);
    if (ch == '\r' || ch == 3) {
        start();
    } else if (ch == 8) {
        if (n)
            host[n - 1] = 0;
    } else if (ch == 27) {
        host[0] = 0;
    } else if ((uint8_t)ch > ' ' && (uint8_t)ch < 127 && n + 1 < sizeof host) {
        host[n] = ch;
        host[n + 1] = 0;
    } else {
        return;
    }
    redraw();
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quitting = true;
        break;
    case inContent:
        if (w != FrontWindow())
            SelectWindow(w);
        break;
    }
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quitting = true;
    return noErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    ShowWindow(win);
    SelectWindow(win);
    if (SndNewChannel(&chan, squareWaveSynth, 0, 0) != noErr)
        chan = 0;                               /* no sound: pings still work */
    say("Type a host name or address and press Return.");

    NetInfo last = { 0 };
    while (!quitting) {
        EventRecord e;
        /* short sleeps while a run is going, so replies are timed well */
        bool ev = WaitNextEvent(everyEvent, &e, state == IDLE ? 30 : 1, 0);
        step();
        NetInfo ni;
        NetGetInfo(&ni);
        if (ni.ready != last.ready || ni.ip != last.ip || strcmp(ni.status, last.status))
            redraw();
        last = ni;
        if (!ev)
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            if (e.modifiers & cmdKey) {
                update_menus();
                do_command(MenuKey((int16_t)(e.message & charCodeMask)));
            } else {
                key((char)(e.message & charCodeMask));
            }
            break;
        case updateEvt:
            SetPort(win);
            BeginUpdate(win);
            draw();
            EndUpdate(win);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    if (chan)
        SndDisposeChannel(chan, true);
    DisposeWindow(win);
    return 0;
}
