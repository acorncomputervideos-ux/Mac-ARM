/*
 * Parrot - says what you type (0.80; original code and artwork;
 * docs/SPEECH.md). A native Ninefold program round the system's voice:
 * NFSpeak and its friends (src/toolbox/speak.h).
 */
#include "apps/common/app.h"

enum { M_FILE = 129, M_EDIT = 130, M_SAY = 131 };
enum { I_OPEN = 1, I_CLOSE = 2, I_QUIT = 4 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_ALL = 8 };
enum { I_SPEAK = 1, I_STOP = 2, I_TIME = 4, I_JOKE = 5, I_CLIP = 6 };
enum { W = 580, H = 356, TX = 222, TY = 16, TW = 342, TH = 170 };
enum { B_SPEAK = 1, B_STOP, B_SLOWER, B_FASTER, B_ALERTS, B_HOURS, B_VOICE };

static TEHandle te;
static NFSpeechPrefs prefs;
static bool talking;
static int beak, blink, bob;            /* the parrot's face */

/* What is being said, a piece at a time: the voice takes 1000 characters */
static char script[32001];
static int script_n, script_at;

static void say_next(void)
{
    static char part[904];
    while (script_at < script_n && (uint8_t)script[script_at] <= ' ')
        script_at++;
    int n = MIN(script_n - script_at, 900);
    if (n <= 0)
        return;
    if (script_at + n < script_n) {             /* cut after a sentence, else after a word */
        int k = n;
        while (k > 200 && !((script[script_at + k - 1] == '.' || script[script_at + k - 1] == '!' ||
                             script[script_at + k - 1] == '?') && (uint8_t)script[script_at + k] <= ' '))
            k--;
        if (k == 200)
            for (k = n; k > 1 && (uint8_t)script[script_at + k - 1] > ' ';)
                k--;
        n = k > 1 ? k : n;
    }
    memcpy(part, script + script_at, (size_t)n);
    part[n] = 0;
    script_at += n;
    if (NFSpeak(part, prefs.voice, prefs.rate) != noErr) {
        script_n = 0;
        SysBeep(10);
    }
    talking = true;
    app_dirty = true;
}

static void say(const char *s, int n)
{
    script_n = MIN(n, (int)sizeof script - 1);
    memcpy(script, s, (size_t)script_n);
    script_at = 0;
    say_next();
}
static void say_c(const char *s) { say(s, (int)strlen(s)); }

static void say_text(void)              /* the selection, or all of it */
{
    int from = (int16_t)rd16(rd32(te) + teSelStart), to = (int16_t)rd16(rd32(te) + teSelEnd);
    Handle h = TEGetText(te);
    int len = (int16_t)rd16(rd32(te) + teLength);
    if (from >= to || to > len) {
        from = 0;
        to = len;
    }
    if (to > from)
        say((const char *)G(rd32(h)) + from, to - from);
    else
        say_c("Type something first, then I'll say it.");
}

static void stop(void)
{
    script_n = 0;
    NFStopSpeech();
    app_dirty = true;
}

static void joke(void)
{
    static const char *const jokes[] = {
        "Why did the computer go to the doctor? It had caught a virus.",
        "What is a computer's favourite snack? Micro chips.",
        "Why was the computer cold? It had left its windows open.",
        "How does a computer get drunk? It takes screen shots.",
        "Why did the hedgehog cross the road? To see his flat mate.",
        "What do you call a parrot that has flown away? A polygon.",
        "Why was the keyboard so tired? It had two shifts.",
        "What did the big disk say to the little disk? You will go far, when you are formatted.",
        "I would tell you a joke about memory, but I have forgotten it.",
        "Why do programmers muddle up Halloween and Christmas? Because oct 31 equals dec 25.",
        "Knock knock. Who's there? Interrupting parrot. Interrupting pa... Squawk!",
        "There are ten kinds of people. Those who understand binary, and those who don't.",
        "What sits on your shoulder and says, pieces of seven, pieces of seven? A parity error.",
        "My owner said I repeat myself too much. My owner said I repeat myself too much.",
    };
    static int last = -1;
    int i;
    do
        i = cv_rand((int)ARRAY_SIZE(jokes));
    while (i == last);
    last = i;
    say_c(jokes[i]);
}

static void clip(void)
{
    uint32_t off;
    int32_t n = GetScrap(0, FOUR_CC('T', 'E', 'X', 'T'), &off);
    Handle h = NewHandle(0);
    if (n > 0 && h && GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) > 0)
        say((const char *)G(rd32(h)), n);
    else
        say_c("There are no words on the clipboard.");
    if (h)
        DisposeHandle(h);
}

/* ---- pictures ---- */
static void feather(int x, int y, int x1, int y1, int w, uint32_t c0, uint32_t c1)
{
    cv_begin();
    cv_line(x * 16, y * 16, x1 * 16, y1 * 16, w * 16);
    cv_fill(c0, c1);
}

static void parrot(int cx, int cy)
{
    int open = beak;
    cv_begin();                                         /* the perch */
    cv_round((cx - 82) * 16, (cy + 92) * 16, 164 * 16, 11 * 16, 80);
    cv_fill(0xb8834a, 0x7a4e24);
    cy += bob;
    feather(cx - 14, cy + 70, cx - 24, cy + 146, 16, 0x3aa65a, 0x1a6a8a);      /* tail */
    feather(cx + 2, cy + 74, cx - 2, cy + 158, 16, 0x48b860, 0x2a50b0);
    feather(cx + 16, cy + 70, cx + 18, cy + 142, 14, 0x3aa65a, 0x1a6a8a);
    cv_begin();                                         /* body */
    cv_pt((cx - 34) * 16, (cy - 30) * 16);
    cv_curve((cx - 70) * 16, (cy + 20) * 16, (cx - 46) * 16, (cy + 96) * 16, cx * 16, (cy + 96) * 16);
    cv_curve((cx + 46) * 16, (cy + 96) * 16, (cx + 62) * 16, (cy + 20) * 16, (cx + 34) * 16, (cy - 30) * 16);
    cv_close();
    cv_fill(0x62cc6a, 0x26884a);
    cv_begin();                                         /* a paler chest */
    cv_ellipse((cx + 12) * 16, (cy + 40) * 16, 26 * 16, 44 * 16);
    cv_fill(0xc8ee8a, 0x86cc66);
    for (int r = 0; r < 4; r++)
        for (int i = 0; i < 3; i++) {
            cv_begin();
            cv_arc((cx + i * 14 - 2 + (r % 2) * 7) * 16, (cy + 18 + r * 14) * 16, 80, 64, 8, 120);
            cv_arc((cx + i * 14 - 2 + (r % 2) * 7) * 16, (cy + 16 + r * 14) * 16, 80, 64, 8, 120);
            cv_hole();
            cv_fill_at(0x5aa84e, 0x5aa84e, 150, 0, 0);
        }
    cv_begin();                                         /* the wing */
    cv_pt((cx - 36) * 16, (cy - 14) * 16);
    cv_curve((cx - 70) * 16, (cy + 20) * 16, (cx - 60) * 16, (cy + 70) * 16, (cx - 34) * 16, (cy + 92) * 16);
    cv_curve((cx - 8) * 16, (cy + 60) * 16, (cx - 8) * 16, (cy + 10) * 16, (cx - 36) * 16, (cy - 14) * 16);
    cv_close();
    cv_fill(0x2f9a58, 0x2858b8);
    for (int i = 0; i < 3; i++)
        feather(cx - 46 + i * 4, cy + 26 + i * 16, cx - 28 + i * 3, cy + 36 + i * 17, 3, 0xf6d040, 0xe8a828);
    for (int i = 0; i < 3; i++)                         /* the crest */
        feather(cx - 6 - i * 9, cy - 88 + i * 5, cx - 22 - i * 13, cy - 116 + i * 14, 9 - i, 0xffd84a, 0xf08a28);
    cv_begin();                                         /* the head */
    cv_ellipse(cx * 16, (cy - 52) * 16, 43 * 16, 41 * 16);
    cv_fill(0x7ade74, 0x3aa858);
    cv_begin();                                         /* the inside of the mouth */
    cv_ellipse((cx + 34) * 16, (cy - 34 + open / 2) * 16, 13 * 16, (6 + open / 2) * 16);
    cv_fill(0x8a2430, 0x5a1420);
    if (open > 3) {
        cv_begin();
        cv_ellipse((cx + 32) * 16, (cy - 32 + open) * 16, 8 * 16, 4 * 16);
        cv_fill(0xf08a8a, 0xd86a70);
    }
    cv_begin();                                         /* the lower beak */
    cv_pt((cx + 18) * 16, (cy - 32 + open) * 16);
    cv_curve((cx + 24) * 16, (cy - 16 + open) * 16, (cx + 42) * 16, (cy - 14 + open) * 16, (cx + 46) * 16, (cy - 26 + open) * 16);
    cv_curve((cx + 36) * 16, (cy - 24 + open) * 16, (cx + 26) * 16, (cy - 28 + open) * 16, (cx + 18) * 16, (cy - 32 + open) * 16);
    cv_close();
    cv_fill(0x8a8a92, 0x4a4a52);
    cv_begin();                                         /* the upper */
    cv_pt((cx + 20) * 16, (cy - 66) * 16);
    cv_curve((cx + 58) * 16, (cy - 76) * 16, (cx + 72) * 16, (cy - 44) * 16, (cx + 56) * 16, (cy - 16) * 16);
    cv_curve((cx + 52) * 16, (cy - 34) * 16, (cx + 40) * 16, (cy - 34) * 16, (cx + 18) * 16, (cy - 34) * 16);
    cv_curve((cx + 12) * 16, (cy - 46) * 16, (cx + 12) * 16, (cy - 60) * 16, (cx + 20) * 16, (cy - 66) * 16);
    cv_close();
    cv_fill(0xffc24a, 0xe07a1c);
    cv_disc(cx + 28, cy - 56, 2, 0x8a4a12, 0x8a4a12);
    cv_begin();                                         /* the eye, in its pale patch */
    cv_ellipse((cx + 2) * 16, (cy - 58) * 16, 16 * 16, 15 * 16);
    cv_fill(0xffffff, 0xe6f0e6);
    if (blink) {
        cv_begin();
        cv_line((cx - 6) * 16, (cy - 57) * 16, (cx + 10) * 16, (cy - 57) * 16, 40);
        cv_fill(0x2a3a30, 0x2a3a30);
    } else {
        cv_disc(cx + 4, cy - 58, 8, 0xf4b83a, 0xd88a18);
        cv_disc(cx + 5, cy - 58, 5, 0x16120e, 0x16120e);
        cv_disc(cx + 7, cy - 61, 2, 0xffffff, 0xffffff);
    }
    for (int s = -1; s <= 1; s += 2)                    /* its feet */
        for (int i = -1; i <= 1; i++)
            feather(cx + s * 15 + i * 5, cy - bob + 90, cx + s * 15 + i * 6, cy - bob + 99, 5, 0x9a9aa4, 0x6a6a74);
}

static void draw(void)
{
    cv_rect(0, 0, W, H, 0xdddde2);
    cv_box(12, 14, 196, 326, 10, 0x8a8a96, 0x8a8a96);
    cv_box(13, 15, 194, 324, 9, 0xbfe4f6, 0xf6efd8);
    cv_begin();                                         /* a sun, some leaves */
    cv_ellipse(172 * 16, 48 * 16, 18 * 16, 18 * 16);
    cv_fill(0xfff2b0, 0xffd870);
    for (int i = 0; i < 5; i++) {
        cv_begin();
        cv_pt((14 + i * 12) * 16, 338 * 16);
        cv_curve((10 + i * 14) * 16, 312 * 16, (16 + i * 20) * 16, 290 * 16, (30 + i * 22) * 16, (284 + i * 7) * 16);
        cv_curve((34 + i * 16) * 16, 306 * 16, (28 + i * 14) * 16, 326 * 16, (26 + i * 12) * 16, 338 * 16);
        cv_close();
        cv_fill(0x7ac488, 0x3a8a58);
    }
    parrot(104, 160);
    cv_rect(TX - 1, TY - 1, TW + 2, TH + 2, 0x55555c);
    cv_font(kFontSans, 12, bold);
    cv_text(TX, 212, "Voice", 0x1c1c24);
    cv_text(TX + 190, 212, "Everywhere", 0x1c1c24);
    cv_text(TX, 300, "Speed", 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    char s[40];
    ksnprintf(s, sizeof s, "%d%%", prefs.rate);
    cv_text(TX + 46, 300, s, 0x1c1c24);
    for (int i = 0; i < NFCountVoices(); i++)
        app_button(B_VOICE + i)->on = i == prefs.voice;
    app_button(B_ALERTS)->on = prefs.alerts;
    app_button(B_HOURS)->on = prefs.hours;
    app_button(B_STOP)->off = !talking;
    app_button(B_SLOWER)->off = prefs.rate <= 50;
    app_button(B_FASTER)->off = prefs.rate >= 200;
    app_draw_buttons();
}

/* ---- */
static void tick(void)
{
    int was = beak, b0 = blink, bob0 = bob;
    static int t;
    t++;
    bool busy = NFSpeechBusy();
    if (!busy && script_at < script_n) {
        say_next();
        busy = true;
    }
    if (busy != talking) {
        talking = busy;
        app_dirty = true;
    }
    beak = busy ? (t % 2 ? beak : cv_rand(4) * 5) : 0;
    bob = busy ? (t / 3 % 2 ? 1 : 0) : 0;
    if (blink)
        blink--;
    else if (cv_rand(60) == 0)
        blink = 3;
    if (was != beak || !b0 != !blink || bob0 != bob)
        app_dirty = true;
    if (app_win == FrontWindow()) {
        SetPort(app_win);
        TEIdle(te);
    }
}

static bool event(const EventRecord *e)
{
    WindowPtr w;
    SetPort(app_win);
    if (e->what == mouseDown && FindWindow(e->where, &w) == inContent && w == FrontWindow()) {
        Point p = e->where;
        GlobalToLocal(&p);
        if (p.h >= TX && p.h < TX + TW && p.v >= TY && p.v < TY + TH) {
            TEClick(p, (e->modifiers & shiftKey) != 0, te);
            return true;
        }
    } else if (e->what == updateEvt) {
        Rect r = { TY, TX, TY + TH, TX + TW };
        BeginUpdate(app_win);
        app_present();
        RGBColor white = { 0xffff, 0xffff, 0xffff };
        RGBBackColor(&white);
        EraseRect(&r);
        TEUpdate(&r, te);
        EndUpdate(app_win);
        return true;
    } else if (e->what == activateEvt) {
        if (e->modifiers & 1)
            TEActivate(te);
        else
            TEDeactivate(te);
        return true;
    }
    return false;
}

static void scroll_to_caret(void)       /* keep it in the box */
{
    Point c = TEGetPoint((int16_t)rd16(rd32(te) + teSelEnd), te);
    if (c.v > TY + TH - 6)
        TEScroll(0, (int16_t)(TY + TH - 10 - c.v), te);
    else if (c.v < TY + 12)
        TEScroll(0, (int16_t)(TY + 16 - c.v), te);
}

static void key(int ch, int vk, int mods)
{
    (void)mods;
    if (vk == 0x4c) {                   /* Enter speaks; Return is a new line */
        say_text();
        return;
    }
    if (ch == 27) {
        stop();
        return;
    }
    SetPort(app_win);
    TEKey((uint8_t)ch, te);
    scroll_to_caret();
}

static void press(int x, int y, int clicks, int mods)
{
    static const char *const lines[] = { "Squawk!", "Hello, hello.", "Who's a pretty computer?", "Pieces of eight bits!",
                                         "Polly wants a cracker.", "Mind my feathers.", "I am a parrot." };
    (void)clicks, (void)mods;
    if (x < 208 && y < 340)
        say_c(lines[cv_rand((int)ARRAY_SIZE(lines))]);
}

static void button(int id)
{
    if (id == B_SPEAK) {
        say_text();
        return;
    }
    if (id == B_STOP) {
        stop();
        return;
    }
    if (id >= B_VOICE) {
        prefs.voice = (int16_t)(id - B_VOICE);
        char s[60];
        ksnprintf(s, sizeof s, "Hello, I am %s.", NFVoiceName(prefs.voice));
        say_c(s);
    } else if (id == B_SLOWER) {
        prefs.rate = (int16_t)MAX(50, prefs.rate - 10);
    } else if (id == B_FASTER) {
        prefs.rate = (int16_t)MIN(200, prefs.rate + 10);
    } else if (id == B_ALERTS) {
        prefs.alerts = !prefs.alerts;
    } else if (id == B_HOURS) {
        prefs.hours = !prefs.hours;
    }
    NFSetSpeechPrefs(&prefs);
}

static void open_file(const FSSpec *spec)
{
    int16_t ref;
    static char buf[30000];
    int32_t n = sizeof buf;
    if (FSpOpenDF(spec, fsRdPerm, &ref) != noErr) {
        SysBeep(10);
        return;
    }
    FSRead(ref, &n, buf);
    FSClose(ref);
    for (int i = 0; i < n; i++)
        if (buf[i] == '\n')
            buf[i] = '\r';
    SetPort(app_win);
    TESetText(buf, n, te);
    TESetSelect(0, 0, te);
    Rect r = { TY, TX, TY + TH, TX + TW };
    InvalRect(&r);
    app_dirty = true;
}

static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_SAY);
    if (talking)
        EnableItem(m, I_STOP);
    else
        DisableItem(m, I_STOP);
}

static void command(int menu, int item)
{
    SetPort(app_win);
    if (menu == M_FILE) {
        if (item == I_OPEN) {
            StandardFileReply r;
            OSType types[1] = { FOUR_CC('T', 'E', 'X', 'T') };
            StandardGetFile(NULL, 1, types, &r);
            if (r.sfGood)
                open_file(&r.sfFile);
        } else {
            app_quit = true;
        }
    } else if (menu == M_EDIT) {
        switch (item) {
        case I_CUT:
            TECut(te);
            ZeroScrap();
            TEToScrap();
            break;
        case I_COPY:
            TECopy(te);
            ZeroScrap();
            TEToScrap();
            break;
        case I_PASTE:
            TEFromScrap();
            TEPaste(te);
            scroll_to_caret();
            break;
        case I_CLEAR: TEDelete(te); break;
        case I_ALL:   TESetSelect(0, 32767, te); break;
        }
    } else if (menu == M_SAY) {
        switch (item) {
        case I_SPEAK: say_text(); break;
        case I_STOP:  stop(); break;
        case I_TIME:  script_n = 0; NFSpeakTime(); break;
        case I_JOKE:  joke(); break;
        case I_CLIP:  clip(); break;
        }
    }
    app_dirty = true;
}

static bool closing(void)
{
    stop();
    return true;
}

static void start(void)
{
    static const char welcome[] = "Hello! I am Parrot, and I can say anything you type. "
        "Change these words, or pick another voice, then press Speak.\r\rClick me for a squawk. "
        "There are some terrible jokes in the Say menu.";
    NFGetSpeechPrefs(&prefs);
    app_add_button(B_SPEAK, B_PUSH, W - 100, H - 40, 84, 24, "Speak");
    app_add_button(B_STOP, B_PUSH, W - 194, H - 40, 84, 24, "Stop");
    app_add_button(B_SLOWER, B_PUSH, TX + 86, 286, 60, 20, "Slower");
    app_add_button(B_FASTER, B_PUSH, TX + 152, 286, 60, 20, "Faster");
    app_add_button(B_ALERTS, B_CHECK, TX + 190, 220, 150, 18, "Read alerts aloud");
    app_add_button(B_HOURS, B_CHECK, TX + 190, 240, 150, 18, "Say the hour");
    for (int i = 0; i < NFCountVoices(); i++)
        app_add_button(B_VOICE + i, B_RADIO, TX + i / 3 * 90, 218 + i % 3 * 20, 86, 18, NFVoiceName((int16_t)i));
    Rect view = { TY, TX, TY + TH, TX + TW }, dest = { TY + 5, TX + 7, TY + TH - 4, TX + TW - 7 };
    SetPort(app_win);
    TextFont(kFontSans);
    TextSize(14);
    te = TENew(&dest, &view);
    if (!te) {
        app_quit = true;
        return;
    }
    TESetText(welcome, (int32_t)strlen(welcome), te);
    TESetSelect(0, 0, te);
    TEActivate(te);
}

int main(void)
{
    static struct app a = { "Parrot", FOUR_CC('N', 'f', 'S', 'q'), W, H, 5, true, start, tick, draw, press, NULL, NULL,
                            key, menus, command, open_file, closing, button, event, NULL, { TY, TX, TY + TH, TX + TW } };
    a.fit = FIT_FIXED;
    return app_run(&a);
}
