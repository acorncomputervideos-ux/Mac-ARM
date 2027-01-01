/*
 * Tin Cans - an instant messenger whose friends are played by AI (0.82;
 * original code, pictures, words and sounds; docs/TINCANS.md). talk.h is
 * what goes over the wire, friends.h who the friends are; this is the
 * window, the pictures, and the talk with the network.
 */
#include "apps/common/app.h"
#include "apps/tincans/talk.h"
#include "apps/tincans/friends.h"

enum { M_FILE = 129, M_EDIT = 130, M_FRIENDS = 131 };
enum { I_SETTINGS = 1, I_SAVE = 3, I_CLEAR, I_QUIT = 6 };
enum { I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_COPYLAST = 7, I_COPYALL };
enum { I_TWANG = 1, I_ALOUD = 2, I_NEW = 4, I_CHANGE = 5, I_FORGET = 6 };
enum { W0 = 760, H0 = 520, LW = 214, ROW = 43, LISTY = 44, HEAD = 56, FOOT = 58, CX = LW + 1, TOP = HEAD + 1 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define CW (W - LW - 1)
#define BOTTOM (H - FOOT)
enum { MINE = 4, TINS = 6, NF = 1 + FR_COUNT + MINE, CHAT = 24000 };      /* friend 0: the model as itself */
enum { S_SEND = 201, S_GOT = 202, S_TWANG = 203, S_ON = 204 };
enum { B_SEND = 1, B_SET, B_DONE, B_TRY, B_NONE = 10, B_CLAUDE, B_OWN, B_OPUS = 20, B_SONNET, B_HAIKU, B_SAVE = 30, B_CANCEL, B_FACE = 40 };
static const char *const claude_model[3] = { "claude-opus-5-6", "claude-sonnet-5-6", "claude-haiku-5-5" };

/* ---- what is kept (Preferences > Tin Cans, Tin Cans Chats) ---- */
#define MAGIC 0x54434e31u
static struct {
    uint32_t magic;
    int32_t service, model, aloud, spare;
    char key[240], host[80], own[64];
    struct { int32_t used, face; char name[24], who[120], how[120], likes[120]; } mine[MINE];
} set;
static struct { char text[CHAT + 8]; int32_t n; } chat[NF];     /* as talk.h's `chat`: kind, words, \1 */
static bool unsaved;
static uint32_t saved_at;

static bool there(int f) { return f <= FR_COUNT || (f < NF && set.mine[f - 1 - FR_COUNT].used); }
static const char *name_of(int f)
{
    return f == 0 ? (set.service == TK_OWN && set.own[0] ? set.own : "Claude") : f <= FR_COUNT ? fr_all[f - 1].name : set.mine[f - 1 - FR_COUNT].name;
}
static const char *line_of(int f)
{
    return f == 0 ? (set.service == TK_OWN ? "The model, as itself" : "AI, made by Anthropic") : f <= FR_COUNT ? fr_all[f - 1].line : set.mine[f - 1 - FR_COUNT].who;
}
static bool online(void)                /* a service is chosen and has what it needs */
{
    return (set.service == TK_CLAUDE && set.key[0]) || (set.service == TK_OWN && set.host[0] && set.own[0]);
}

/* ---- the window's state ---- */
static int cur = 1, view, scroll, tall;        /* view: 0 talk, 1 settings, 2 a friend of one's own */
static bool unread[NF], grabbed;
static char typed[NF][700], ed[4][240];
static struct app_field field[NF], edf[4];
static int focus, face_pick, editing;          /* editing: which of mine, or -1 for a new one */
static int shake;
static Point home;
static char note[200];                         /* under the settings */

static void wire_words(const char *s, int n);
static void wire_failed(const char *why);
static void wire_over(void);
#include "apps/tincans/wire.h"

static void changed(void) { unsaved = true; app_dirty = true; }
/* Room for n more letters, letting go of the oldest messages. */
static void room(int f, int n)
{
    int cut = 0;
    if (chat[f].n + n <= CHAT)
        return;
    while (cut < chat[f].n && (cut < CHAT / 3 || chat[f].text[cut - 1] != '\1'))
        cut++;
    memmove(chat[f].text, chat[f].text + cut, (size_t)(chat[f].n - cut));
    chat[f].n -= cut;
}
static void add(int f, char kind, const char *s)
{
    int n = MIN((int)strlen(s), CHAT / 2);
    if (!n)
        return;
    room(f, n + 2);
    char *p = chat[f].text + chat[f].n;
    *p++ = kind;
    for (int i = 0; i < n; i++)
        p[i] = s[i] == '\1' ? ' ' : s[i];
    p[n] = '\1';
    chat[f].n += n + 2;
    changed();
}
static void more(int f, const char *s, int n)  /* onto the last message */
{
    room(f, n);
    if (n > CHAT - chat[f].n)
        return;
    char *p = chat[f].text + chat[f].n - 1;
    for (int i = 0; i < n; i++)
        p[i] = s[i] == '\1' ? ' ' : s[i];
    p[n] = '\1';
    chat[f].n += n;
    changed();
}
static int last_of(int f)               /* where the last message begins, or -1 */
{
    int i = chat[f].n - 2;
    while (i > 0 && chat[f].text[i - 1] != '\1')
        i--;
    return i < 0 ? -1 : i;
}

static void save_chats(void)
{
    static char all[NF * (CHAT + 16)];
    int n = 4;
    uint32_t m = MAGIC;
    memcpy(all, &m, 4);
    for (int f = 0; f < NF; f++) {
        memcpy(all + n, &chat[f].n, 4);
        memcpy(all + n + 4, chat[f].text, (size_t)chat[f].n);
        n += 4 + chat[f].n;
    }
    if (app_save("Tin Cans Chats", all, n))
        unsaved = false;
    saved_at = TickCount();
}
static void load_chats(void)
{
    static char all[NF * (CHAT + 16)];
    int32_t n = app_load("Tin Cans Chats", all, sizeof all), at = 4;
    uint32_t m = 0;
    if (n >= 4)
        memcpy(&m, all, 4);
    for (int f = 0; m == MAGIC && f < NF && at + 4 <= n; f++) {
        int32_t k;
        memcpy(&k, all + at, 4);
        if (k < 0 || k > CHAT || at + 4 + k > n || (k && all[at + 3 + k] != '\1'))
            break;
        memcpy(chat[f].text, all + at + 4, (size_t)k);
        chat[f].n = k;
        at += 4 + k;
    }
}
static void save_settings(void) { app_save("Tin Cans", &set, sizeof set); }

/* ---- words from a friend ---- */
static bool looking(int f) { return view == 0 && cur == f && FrontWindow() == app_win; }
static void arrived(int f, bool aloud)  /* the message is whole */
{
    app_sound(S_GOT);
    unread[f] |= !looking(f);
    int at = last_of(f);
    if (aloud && set.aloud && at >= 0) {
        static char say[1500];
        int n = MIN(chat[f].n - at - 2, (int)sizeof say - 1);
        memcpy(say, chat[f].text + at + 1, (size_t)n);
        say[n] = 0;
        NFSpeak(say, (int16_t)(f == 0 ? -1 : f % MAX(NFCountVoices(), 1)), 0);
    }
    changed();
}
static void wire_failed(const char *why)
{
    int f = net.who;
    hang_up();
    add(f, '-', why);
    unread[f] |= !looking(f);
}
static void who_text(int f, char *out, int cap)
{
    if (f == 0)
        ksnprintf(out, (size_t)cap, "You are talking with someone through Tin Cans, an instant messenger on a small home computer that looks like it is from 1999. "
                  "Write as people do in a messenger: usually one to four short sentences, longer when the question needs it. "
                  "Use plain text only: no Markdown, no headings, no emoji. Characters outside Mac Roman cannot be shown.");
    else if (f <= FR_COUNT)
        ksnprintf(out, (size_t)cap, "%s", fr_all[f - 1].who);
    else
        ksnprintf(out, (size_t)cap, "You are %s, a character somebody made up. Who you are: %s. How you talk: %s. What you like: %s.%s",
                  set.mine[f - 1 - FR_COUNT].name, set.mine[f - 1 - FR_COUNT].who, set.mine[f - 1 - FR_COUNT].how[0] ? set.mine[f - 1 - FR_COUNT].how : "as you please",
                  set.mine[f - 1 - FR_COUNT].likes[0] ? set.mine[f - 1 - FR_COUNT].likes : "good company", FR_RULES);
}
static void ask_service(int f)
{
    static char who[2400];
    who_text(f, who, sizeof who);
    struct tk_ask a = { set.service, set.service == TK_CLAUDE ? "api.anthropic.com" : set.host,
                        set.service == TK_CLAUDE ? claude_model[MIN(MAX(set.model, 0), 2)] : set.own, set.key, who, chat[f].text, chat[f].n };
    net.who = f;
    wire_begin(&a);
}
static void wire_words(const char *s, int n) /* some of the answer */
{
    if (!n)
        return;
    if (!net.begun) {
        while (n && (*s == ' ' || *s == '\n'))
            s++, n--;
        if (!n)
            return;
        net.begun = true;
        static char first[TK_SAY + 1];
        memcpy(first, s, (size_t)n);
        first[n] = 0;
        add(net.who, 'b', first);
    } else {
        more(net.who, s, n);
    }
    net.since = TickCount();
}
static void wire_over(void)
{
    static char say[TK_SAY];
    char why[320];
    int f = net.who, n = tk_end(&in, say, sizeof say), state = in.state;
    wire_words(say, n);
    if (state == TK_DECLINED && net.begun)      /* what came before a refusal is not an answer */
        chat[f].n = last_of(f);
    bool got = net.begun && state != TK_DECLINED;
    tk_explain(&in, why, sizeof why);
    hang_up();
    if (got)
        arrived(f, true);
    if (why[0] || !got) {
        add(f, '-', why[0] ? why : "The answer was empty.");
        unread[f] |= !looking(f);
    }
}
static void time_now(int *h, int *m)
{
    uint32_t t = NFClockNow();
    *h = (int)(t / 3600 % 24);
    *m = (int)(t / 60 % 60);
}
static void say_to(int f, const char *s)
{
    if (net.step != N_IDLE)
        return;
    add(f, 'u', s);
    scroll = 0;
    app_sound(s[0] == '*' && s[1] == 't' && s[2] == 'w' ? S_TWANG : S_SEND);
    if (online()) {
        ask_service(f);
    } else if (f == 0 || f > FR_COUNT) {
        add(f, '-', f ? "A friend of your own needs a service to play them. Choose one in Settings." : "Claude is not here yet: choose a service in Settings, and give it a key.");
    } else {
        int h, m;
        time_now(&h, &m);
        if (s[0] == '*' && s[1] == 't' && s[2] == 'w') {
            static const char *const back[FR_COUNT] = { "Kindly do not pluck the string in the reading room.", "*jumps, becomes a ball* ...oh. It's you.", "AAH! I mean- HA! I was not startled!",
                                                        "A most resonant twang. B flat, I believe.", "THE STRING WENT BEEP!! DO IT AGAIN!" };
            ksnprintf(net.script, sizeof net.script, "%s", back[f - 1]);
        } else {
            fr_answer(f - 1, s, (unsigned)cv_rand(1 << 20), h, m, net.script, sizeof net.script);
        }
        net.who = f;
        net.step = N_SCRIPT;
        net.due = TickCount() + 50 + (uint32_t)MIN((int)strlen(net.script) * 2, 150);
    }
}

/* ---- faces, 40 units across, in a box s pixels wide ---- */
static int fx, fy, fs;
static int X(int v) { return fx * 16 + v * fs * 16 / 400; }     /* v: tenths of a unit */
static int Y(int v) { return fy * 16 + v * fs * 16 / 400; }
static void f_oval(int x, int y, int rx, int ry, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_ellipse(X(x), Y(y), rx * fs * 16 / 400, ry * fs * 16 / 400);
    cv_fill(a, b);
}
static void f_box(int x, int y, int w, int h, int r, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_round(X(x), Y(y), w * fs * 16 / 400, h * fs * 16 / 400, r * fs * 16 / 400);
    cv_close();
    cv_fill(a, b);
}
static void f_line(int x0, int y0, int x1, int y1, int w, uint32_t c)
{
    cv_begin();
    cv_line(X(x0), Y(y0), X(x1), Y(y1), w * fs * 16 / 400);
    cv_fill(c, c);
}
static void f_poly(const int16_t *p, int n, uint32_t a, uint32_t b)
{
    cv_begin();
    for (int i = 0; i < n; i++)
        cv_pt(X(p[2 * i]), Y(p[2 * i + 1]));
    cv_close();
    cv_fill(a, b);
}
#define F_POLY(a, b, ...) do { static const int16_t p_[] = { __VA_ARGS__ }; f_poly(p_, (int)ARRAY_SIZE(p_) / 2, a, b); } while (0)
static void f_eyes(int x, int y, int gap, int r, uint32_t c)
{
    f_oval(x - gap, y, r, r * 5 / 4, c, c);
    f_oval(x + gap, y, r, r * 5 / 4, c, c);
}
static void f_smile(int x, int y, int w, int deep, uint32_t c)
{
    for (int i = -4; i < 4; i++)
        f_line(x + i * w / 4, y + deep - deep * i * i / 16, x + (i + 1) * w / 4, y + deep - deep * (i + 1) * (i + 1) / 16, 16, c);
}
static const uint32_t can_colour[TINS][2] = { { 0x6fb7f2, 0x2f6fb8 }, { 0x8ed88a, 0x3a9450 }, { 0xf7c95c, 0xd08a1c }, { 0xf39ab8, 0xc2487a }, { 0xb9a2ee, 0x6d4fc0 }, { 0x7fd9d2, 0x268f92 } };
static void can(uint32_t a, uint32_t b)         /* a tin can with a face on its label */
{
    f_box(70, 50, 260, 310, 40, 0x3a3a48, 0x24242e);
    f_box(82, 62, 236, 286, 30, 0xf2f3f8, 0xa9adbc);
    f_box(82, 120, 236, 180, 4, a, b);
    f_line(90, 105, 310, 105, 8, 0x8a8e9e);
    f_line(90, 316, 310, 316, 8, 0x7a7e8e);
    f_oval(200, 72, 112, 22, 0xffffff, 0xc4c8d6);
    f_eyes(200, 185, 46, 17, 0x20202a);
    f_oval(150, 178, 5, 6, 0xffffff, 0xffffff);
    f_oval(242, 178, 5, 6, 0xffffff, 0xffffff);
    f_smile(200, 222, 44, 28, 0x20202a);
}
static void face(int f, int which, int x, int y, int s)
{
    fx = x, fy = y, fs = s;
    static const uint32_t back[6][2] = { { 0xfdeee2, 0xf0cdb4 }, { 0xe6efe0, 0xb8cfae }, { 0xfff3d0, 0xf0d48e }, { 0x3a2a5c, 0x1c1236 }, { 0xf3ead6, 0xd8c39a }, { 0xd6f0ff, 0x9acbee } };
    const uint32_t *b = f <= FR_COUNT ? back[f] : (const uint32_t[2]){ 0xffffff, 0xdfe3ee };
    f_box(0, 0, 400, 400, 60, 0x55556a, 0x3a3a4c);
    f_box(12, 12, 376, 376, 50, b[0], b[1]);
    switch (f) {
    case 0:
        can(0xe9a07c, 0xc4623c);
        break;
    case 1:                             /* Miss Index: a bun with a pencil through it, and spectacles */
        F_POLY(0x4d7f86, 0x2c5560, 70, 388, 110, 316, 200, 296, 290, 316, 330, 388);
        f_line(110, 40, 290, 100, 14, 0xf2b632);
        f_oval(200, 72, 54, 44, 0x8b8f9c, 0x5f6370);
        f_oval(200, 190, 116, 120, 0x9a9eac, 0x62667a);
        f_oval(200, 214, 92, 104, 0xffe2cc, 0xf0bd9c);
        F_POLY(0x9a9eac, 0x7a7e8e, 106, 190, 130, 110, 200, 92, 270, 110, 294, 190, 236, 134, 164, 134);
        f_oval(156, 214, 38, 34, 0x2a2a36, 0x2a2a36);
        f_oval(244, 214, 38, 34, 0x2a2a36, 0x2a2a36);
        f_oval(156, 214, 29, 25, 0xf4fbff, 0xd4ecf6);
        f_oval(244, 214, 29, 25, 0xf4fbff, 0xd4ecf6);
        f_line(190, 210, 210, 210, 10, 0x2a2a36);
        f_eyes(200, 217, 42, 11, 0x20202a);
        f_smile(200, 272, 24, 10, 0xa84050);
        break;
    case 2:                             /* Edwin: black, and the white spot */
        F_POLY(0x2c2c38, 0x101016, 84, 388, 104, 300, 200, 276, 296, 300, 316, 388);
        F_POLY(0x30303c, 0x181820, 82, 176, 84, 44, 178, 104);
        F_POLY(0x30303c, 0x181820, 318, 176, 316, 44, 222, 104);
        F_POLY(0x80606c, 0x5e4654, 102, 140, 102, 80, 148, 112);
        F_POLY(0x80606c, 0x5e4654, 298, 140, 298, 80, 252, 112);
        f_oval(200, 200, 124, 106, 0x34343f, 0x14141a);
        f_oval(200, 342, 34, 32, 0xffffff, 0xe4e4e0);
        f_oval(150, 192, 32, 34, 0xf0ec70, 0xb8b82c);
        f_oval(250, 192, 32, 34, 0xf0ec70, 0xb8b82c);
        f_oval(152, 192, 10, 28, 0x101014, 0x101014);
        f_oval(248, 192, 10, 28, 0x101014, 0x101014);
        f_oval(157, 178, 6, 6, 0xffffff, 0xffffff);
        f_oval(253, 178, 6, 6, 0xffffff, 0xffffff);
        F_POLY(0xd898a0, 0xb07880, 186, 232, 214, 232, 200, 248);
        f_smile(186, 254, 14, 8, 0x74748a);
        f_smile(214, 254, 14, 8, 0x74748a);
        for (int k = -1; k <= 1; k++) {
            f_line(140, 246 + k * 8, 58, 240 + k * 24, 4, 0xc9c9d2);
            f_line(260, 246 + k * 8, 342, 240 + k * 24, 4, 0xc9c9d2);
        }
        break;
    case 3:                             /* The Virus: spikes, a grin, and a cape */
        F_POLY(0xd83a50, 0x8a1430, 40, 388, 90, 250, 200, 210, 310, 250, 360, 388);
        for (int a = 0; a < 256; a += 32) {
            int c = cv_cos(a), n = cv_sin(a);
            f_line(200, 185, 200 + c * 150 / 4096, 185 + n * 150 / 4096, 22, 0x58b83c);
            f_oval(200 + c * 150 / 4096, 185 + n * 150 / 4096, 20, 20, 0xb8f28a, 0x4aa030);
        }
        f_oval(200, 185, 106, 106, 0xa6ec74, 0x3f9a34);
        F_POLY(0x20202a, 0x20202a, 120, 140, 180, 164, 178, 176, 122, 156);
        F_POLY(0x20202a, 0x20202a, 280, 140, 220, 164, 222, 176, 278, 156);
        f_oval(158, 186, 20, 20, 0xffffff, 0xffffff);
        f_oval(242, 186, 20, 20, 0xffffff, 0xffffff);
        f_eyes(200, 188, 40, 9, 0x20202a);
        F_POLY(0x20202a, 0x20202a, 136, 222, 264, 222, 240, 258, 200, 268, 160, 258);
        F_POLY(0xffffff, 0xffffff, 146, 222, 170, 222, 158, 240);
        F_POLY(0xffffff, 0xffffff, 230, 222, 254, 222, 242, 240);
        break;
    case 4:                             /* Old Serif: a letter with a moustache */
        F_POLY(0x4c4038, 0x241c18, 60, 60, 340, 60, 340, 130, 318, 130, 296, 92, 232, 92, 232, 316, 276, 330, 276, 350, 124, 350, 124, 330, 168, 316, 168, 92, 104, 92, 82, 130, 60, 130);
        f_oval(200, 176, 88, 84, 0xffe6cf, 0xeabf9c);
        f_line(136, 142, 176, 146, 16, 0xf4f4f4);
        f_line(224, 146, 264, 142, 16, 0xf4f4f4);
        f_eyes(200, 172, 34, 10, 0x20202a);
        f_oval(246, 172, 30, 30, 0xc89a34, 0xa87820);
        f_oval(246, 172, 23, 23, 0xfafdff, 0xe0eef4);
        f_oval(242, 173, 9, 11, 0x20202a, 0x20202a);
        f_oval(200, 200, 14, 18, 0xf0b894, 0xdc9a74);
        F_POLY(0xffffff, 0xd2d2da, 200, 214, 232, 208, 266, 224, 292, 212, 276, 246, 236, 246, 200, 230, 164, 246, 124, 246, 108, 212, 134, 224, 168, 208);
        break;
    case 5:                             /* Beep: a loudspeaker on a very small robot */
        f_line(200, 40, 200, 90, 12, 0x3a3a48);
        f_oval(200, 44, 20, 20, 0xff8a8a, 0xd02a3a);
        f_box(80, 86, 240, 200, 36, 0x3a3a48, 0x24242e);
        f_box(92, 98, 216, 176, 28, 0xffe27a, 0xf0a626);
        f_oval(152, 156, 32, 32, 0xffffff, 0xe8f0f8);
        f_oval(248, 156, 32, 32, 0xffffff, 0xe8f0f8);
        f_eyes(200, 160, 48, 15, 0x20202a);
        for (int i = 0; i < 4; i++)
            f_line(140, 214 + i * 14, 260, 214 + i * 14, 6, 0x6a4310);
        f_box(130, 290, 140, 60, 16, 0x9aa0b4, 0x5e6478);
        f_line(120, 306, 84, 276, 14, 0x5e6478);
        f_line(280, 306, 322, 262, 14, 0x5e6478);
        break;
    default:
        can(can_colour[which % TINS][0], can_colour[which % TINS][1]);
    }
}
static void face_of(int f, int x, int y, int s) { face(f, f > FR_COUNT ? set.mine[f - 1 - FR_COUNT].face : 0, x, y, s); }

/* ---- the talk, laid out ---- */
static void word_font(void) { cv_font(kFontSans, 12, 0); }
/* Break s into lines w wide; calls for each, and tells how many. widest: of all the lines */
static int lay(const char *s, int n, int w, int *widest, int x, int y, uint32_t ink, bool draw)
{
    static uint8_t cw[256];
    static bool known;
    char b[200];
    if (!known)
        for (int c = 32; c < 256; c++)
            cw[c] = (uint8_t)CharWidth((uint8_t)c);
    known = true;
    int lines = 0;
    for (int i = 0; i < n || !lines;) {
        int k = i, wide = 0, stop = -1, at = 0;
        while (k < n && s[k] != '\n' && k - i < 190) {
            int c = cw[(uint8_t)s[k]];
            if (wide + c > w && k > i)
                break;
            if (s[k] == ' ')
                stop = k, at = wide;
            wide += c;
            k++;
        }
        bool broke = k < n && s[k] != '\n';
        if (broke && stop > i)
            k = stop, wide = at;
        *widest = MAX(*widest, wide);
        if (draw && y + lines * 16 > TOP - 16 && y + lines * 16 < BOTTOM + 16) {
            memcpy(b, s + i, (size_t)(k - i));
            b[k - i] = 0;
            cv_text(x, y + lines * 16, b, ink);
        }
        lines++;
        i = k + (k < n && (s[k] == '\n' || (broke && s[k] == ' ')));
        if (k >= n)
            break;
    }
    return lines;
}
/* Every message from y down; its height. */
static int talk(int f, int y, bool draw)
{
    const char *t = chat[f].text;
    int from = y;
    char before = 0;
    word_font();
    for (int i = 0; i < chat[f].n;) {
        char kind = t[i++];
        int s = i;
        while (i < chat[f].n && t[i] != '\1')
            i++;
        int n = i++ - s, wide = 0;
        while (n > 1 && (t[s + n - 1] == '\n' || t[s + n - 1] == ' '))
            n--;
        if (kind == '-') {
            int lines = lay(t + s, n, 380, &wide, 0, 0, 0, false);
            y += 4;
            if (draw && y < BOTTOM && y + lines * 16 + 10 > TOP) {
                int x = CX + (CW - wide) / 2 - 6;
                cv_box(x - 10, y, wide + 32, lines * 16 + 8, 8, 0xfff2c4, 0xfbe6a2);
                lay(t + s, n, 380, &wide, x + 6, y + 15, 0x6a5010, true);
            }
            y += lines * 16 + 14;
        } else {
            int lines = lay(t + s, n, 340, &wide, 0, 0, 0, false), h = lines * 16 + 12;
            bool me = kind == 'u';
            y += before == kind ? 3 : 9;
            if (draw && y < BOTTOM && y + h + 6 > TOP) {
                int x = me ? CX + CW - 34 - wide - 20 : CX + 54;
                cv_box(x, y + 1, wide + 22, h, 10, me ? 0x9db6d8 : 0xb4b6c0, me ? 0x88a4cc : 0xa2a4b0);
                cv_box(x, y, wide + 22, h, 10, me ? 0xd8ebff : 0xffffff, me ? 0xb4d6fc : 0xeeeff4);
                if (before != kind) {
                    if (!me)
                        face_of(f, CX + 14, y, 32);
                }
                word_font();
                lay(t + s, n, 340, &wide, x + 11, y + 18, 0x16161e, true);
            }
            y += h;
        }
        before = kind;
    }
    return y - from + 14;
}

static void string_line(int x0, int y0, int x1, int y1, int sag)       /* the string between the cans */
{
    int px = x0, py = y0;
    for (int i = 1; i <= 16; i++) {
        int x = x0 + (x1 - x0) * i / 16, y = y0 + (y1 - y0) * i / 16 + sag * i * (16 - i) / 64;
        cv_stroke(px, py, x, y, 24, 0xc89c5a);
        px = x, py = y;
    }
}
static void bar(int x, int y, int w, int h) { for (int i = 0; i < h; i++) cv_rect(x, y + i, w, 1, cv_mix(0xf6f6fa, 0xd2d3de, i * 256 / h)); }
static void cut(char *s, int w)         /* so that it fits */
{
    if (cv_width(s) <= w)
        return;
    int n = (int)strlen(s);
    while (n > 1 && cv_width(s) > w) {
        s[--n] = 0;
        s[n - 1] = (char)0xc9;
    }
}

static void draw_list(void)
{
    char s[140];
    cv_rect(0, 0, LW, H, 0xe6e9f2);
    bar(0, 0, LW, LISTY - 1);
    cv_rect(0, LISTY - 1, LW, 1, 0xc6c8da);
    cv_font(20, 18, 0);
    cv_text(14, 28, "Friends", 0x2c2c3c);
    string_line(92, 13, 202, 11, 20);
    int y = LISTY;
    for (int f = 0; f < NF; f++) {
        if (!there(f))
            continue;
        bool on = f == cur && view != 1;
        if (on)
            for (int i = 0; i < ROW - 1; i++)
                cv_rect(0, y + i, LW, 1, cv_mix(0x8a78ec, 0x5f4bd2, i * 256 / ROW));
        cv_rect(0, y + ROW - 1, LW, 1, 0xcfd3e0);
        face_of(f, 9, y + 4, 34);
        bool ai = online(), here = ai || (f && f <= FR_COUNT);
        cv_disc(41, y + 35, 6, 0xffffff, 0xffffff);
        cv_disc(41, y + 35, 4, !here ? 0xc4c6d0 : ai ? 0x66dc6a : 0xffd45c, !here ? 0x9c9eaa : ai ? 0x209a38 : 0xe09a18);
        cv_font(kFontSans, 12, bold);
        ksnprintf(s, sizeof s, "%s", name_of(f));
        cut(s, unread[f] ? 128 : 146);
        cv_text(55, y + 18, s, on ? 0xffffff : 0x1c1c28);
        cv_font(kFontSans, 10, 0);
        ksnprintf(s, sizeof s, "%s", net.step && net.who == f ? "is typing\xc9" : !here ? "Away: see Settings" : line_of(f));
        cut(s, 148);
        cv_text(55, y + 33, s, on ? 0xdfe8ff : 0x6a6c7c);
        if (unread[f])
            cv_disc(198, y + 17, 6, 0xff7a6a, 0xd82a2a);
        y += ROW;
    }
    cv_rect(LW, 0, 1, H, 0xc6c8da);
}
static void draw_talk(void)
{
    char s[200];
    for (int y = TOP; y < BOTTOM; y++)
        cv_rect(CX, y, CW, 1, cv_mix(0xf7f8fc, 0xe9ecf5, (y - TOP) * 256 / (BOTTOM - TOP)));
    tall = talk(cur, 0, false);
    bool typing = net.step && net.who == cur && !(net.step == N_HEAR && net.begun);
    int whole = tall + (typing ? 40 : 0), see = BOTTOM - TOP;
    scroll = MIN(MAX(scroll, 0), MAX(whole - see, 0));
    int y = whole > see ? BOTTOM - whole + scroll : TOP;
    talk(cur, y, true);
    if (typing && y + tall < BOTTOM) {
        int k = (int)(TickCount() / 12) % 4;
        face_of(cur, CX + 14, y + tall - 6, 32);
        cv_box(CX + 54, y + tall - 6, 52, 26, 10, 0xffffff, 0xeeeff4);
        for (int i = 0; i < 3; i++)
            cv_disc(CX + 68 + i * 12, y + tall + 7 - (k == i ? 3 : 0), 3, 0x9a9cac, 0x7a7c8c);
    }
    if (whole > see) {                  /* where we are */
        int h = MAX(see * see / whole, 20);
        cv_box(W - 10, TOP + 2 + (see - 4 - h) * (whole - see - scroll) / (whole - see), 6, h, 3, 0xb4b8ca, 0x9ca0b6);
    }
    bar(CX, 0, CW, HEAD);
    cv_rect(CX, HEAD, CW, 1, 0xc6c8da);
    face_of(cur, CX + 10, 6, 44);
    cv_font(20, 18, 0);
    ksnprintf(s, sizeof s, "%s", name_of(cur));
    cut(s, 330);
    cv_text(CX + 64, 26, s, 0x20202c);
    cv_font(kFontSans, 10, 0);
    bool ai = online();
    ksnprintf(s, sizeof s, "%s", ai ? (set.service == TK_CLAUDE ? "Played by an AI model: Claude, over a secure connection" : "Played by an AI model on your own server")
                                    : cur && cur <= FR_COUNT ? "Reading from a script: no AI, no network" : "Not here until a service is chosen in Settings");
    cv_text(CX + 64, 44, s, ai ? 0x1c7a30 : 0x8a6410);
    bar(CX, BOTTOM, CW, FOOT);
    cv_rect(CX, BOTTOM, CW, 1, 0xc6c8da);
    cv_font(kFontSans, 12, 0);
    app_field_draw(&field[cur], CX + 12, BOTTOM + 14, CW - 24 - 92, 30, FrontWindow() == app_win);
    if (!typed[cur][0])
        cv_text(CX + 22, BOTTOM + 34, "Type a message, then Return", 0xa4a6b4);
}
static void label(int x, int y, const char *s) { cv_font(kFontSans, 12, bold); cv_text(x, y, s, 0x2c2c3c); }
static void small(int x, int y, const char *s) { cv_font(kFontSans, 10, 0); cv_text(x, y, s, 0x64667a); }
static void draw_settings(void)
{
    int x = CX + 24;
    char s[240];
    cv_rect(CX, 0, CW, H, 0xf2f3f8);
    cv_font(20, 18, 0);
    cv_text(x, 32, "Who plays your friends?", 0x20202c);
    small(x + 18, 72, "They look for a word in yours and answer from a list. It works anywhere, but it is a trick.");
    small(x + 18, 116, "What you type is sent to Anthropic, and answers are paid for by the key's owner.");
    small(x + 18, 208, "An Ollama server on your own network. The words travel in the open, but stay at home.");
    bool c = set.service == TK_CLAUDE, o = set.service == TK_OWN;
    cv_font(kFontSans, 12, 0);
    cv_text(x + 18, 140, "Key", c ? 0x20202c : 0x9a9cac);
    int n = (int)strlen(set.key);
    if (focus == 0 && c) {
        app_field_draw(&edf[0], x + 80, 124, 390, 24, true);
    } else {                            /* kept from shoulders: the last four letters */
        ksnprintf(s, sizeof s, n > 8 ? "Kept. It ends in %s" : n ? "Kept" : "None yet: click here to type or paste it", set.key + MAX(n - 4, 0));
        cv_rect(x + 80, 124, 390, 24, 0xb0b2c0);
        cv_rect(x + 81, 125, 388, 22, 0xffffff);
        cv_text(x + 86, 141, s, 0x6a6c7c);
    }
    cv_text(x + 18, 172, "Model", c ? 0x20202c : 0x9a9cac);
    cv_text(x + 18, 236, "Address", o ? 0x20202c : 0x9a9cac);
    app_field_draw(&edf[1], x + 80, 220, 390, 24, o && focus == 1);
    cv_font(kFontSans, 12, 0);
    cv_text(x + 18, 266, "Model", o ? 0x20202c : 0x9a9cac);
    app_field_draw(&edf[2], x + 80, 250, 390, 24, o && focus == 2);
    cv_rect(x, 292, CW - 48, 1, 0xc4c6d4);
    static const char *const help[] = {
        "A key comes from the Claude Console (platform.claude.com). It is long, so there is an easier way than",
        "typing: on another computer, save it as claude-key.txt in the card's ninefold folder. Tin Cans reads it",
        "when it opens. The key is kept on this card as it is, not locked: anyone with the card can read it.",
        "",
        "Opus is the cleverest. Sonnet costs about half as much, and Haiku a small part of that.",
        "If a model declines a message, the service may let another of its models answer instead.",
        "",
        "Address: like 192.168.1.20:11434. The server must be told to listen to other computers",
        "(OLLAMA_HOST=0.0.0.0), and its model fetched first. Model: its name there, like llama3.2.",
    };
    for (int i = 0; i < (int)ARRAY_SIZE(help); i++)
        small(x, 314 + i * 15, help[i]);
    cv_font(kFontSans, 12, 0);
    cv_text(x, 500, note, 0x8a2a2a);
}
static void draw_friend(void)
{
    int x = CX + 24;
    static const char *const what[4] = { "Name", "Who are they?", "How do they talk?", "What do they like?" };
    static const char *const such[4] = { "", "a retired sea captain who now drives a bus", "gruffly, with a great many weather metaphors", "fog, strong tea, punctuality" };
    cv_rect(CX, 0, CW, H, 0xf2f3f8);
    cv_font(20, 18, 0);
    cv_text(x, 34, editing < 0 ? "A new friend" : "Change this friend", 0x20202c);
    for (int i = 0; i < 4; i++) {
        label(x, 70 + i * 62, what[i]);
        cv_font(kFontSans, 12, 0);
        app_field_draw(&edf[i], x, 78 + i * 62, i ? 490 : 220, 26, focus == i);
        if (!ed[i][0] && i && focus != i)
            cv_text(x + 8, 96 + i * 62, such[i], 0xa8aaba);
    }
    label(x, 324, "Tin");
    for (int i = 0; i < TINS; i++) {
        if (i == face_pick)
            cv_box(x + i * 66 - 4, 332, 60, 60, 12, 0x8a78ec, 0x5f4bd2);
        face(NF, i, x + i * 66, 336, 52);
    }
    small(x, 420, online() ? "The AI you chose in Settings will play them." : "They need a service to play them: choose one in Settings.");
    cv_font(kFontSans, 12, 0);
    cv_text(x, 500, note, 0x8a2a2a);
}
static void buttons(void)
{
    app_nbuttons = 0;
    int x = CX + 24;
    app_add_button(B_SET, B_PUSH, 12, H - 34, LW - 24, 24, view == 1 ? "Back" : "Settings\xc9");
    if (view == 0) {
        bool busy = net.step && net.who == cur;
        app_add_button(B_SEND, B_PUSH, W - 92, BOTTOM + 15, 80, 28, busy ? "Stop" : "Send");
        app_button(B_SEND)->off = !busy && (net.step || !typed[cur][0]);
    } else if (view == 1) {
        app_add_button(B_NONE, B_RADIO, x, 44, 300, 18, "A script: no network, no AI");
        app_add_button(B_CLAUDE, B_RADIO, x, 88, 300, 18, "Claude, over the internet");
        app_add_button(B_OPUS, B_RADIO, x + 80, 158, 110, 20, "Opus 5.6");
        app_add_button(B_SONNET, B_RADIO, x + 200, 158, 110, 20, "Sonnet 5.6");
        app_add_button(B_HAIKU, B_RADIO, x + 330, 158, 110, 20, "Haiku 5.5");
        app_add_button(B_OWN, B_RADIO, x, 180, 300, 18, "A model of your own");
        app_button(B_NONE + set.service)->on = true;
        app_button(B_OPUS + set.model)->on = true;
        for (int i = 0; i < 3; i++)
            app_button(B_OPUS + i)->off = set.service != TK_CLAUDE;
        app_add_button(B_DONE, B_PUSH, W - 110, H - 38, 90, 26, "Done");
    } else {
        app_add_button(B_CANCEL, B_PUSH, W - 210, H - 38, 90, 26, "Cancel");
        app_add_button(B_SAVE, B_PUSH, W - 110, H - 38, 90, 26, editing < 0 ? "Add" : "Save");
        app_button(B_SAVE)->off = !ed[0][0] || !ed[1][0];
    }
}
static void draw(void)
{
    if (view == 0)
        draw_talk();
    else if (view == 1)
        draw_settings();
    else
        draw_friend();
    draw_list();
    buttons();
    app_draw_buttons();
}

/* ---- doing things ---- */
static void trim(char *s)               /* no blanks at the ends */
{
    int a = 0, n = (int)strlen(s);
    while (s[a] == ' ')
        a++;
    while (n > a && (uint8_t)s[n - 1] <= 32)
        n--;
    memmove(s, s + a, (size_t)(n - a));
    s[n - a] = 0;
}
static void keep_settings(void)         /* from the fields */
{
    if (view != 1)
        return;
    trim(ed[0]);
    trim(ed[1]);
    trim(ed[2]);
    if (ed[0][0])
        ksnprintf(set.key, sizeof set.key, "%s", ed[0]);
    const char *h = tk_starts(ed[1], "http://") ? ed[1] + 7 : ed[1];
    ksnprintf(set.host, sizeof set.host, "%s", h);
    int n = (int)strlen(set.host);
    if (n && set.host[n - 1] == '/')
        set.host[n - 1] = 0;
    ksnprintf(set.own, sizeof set.own, "%s", ed[2]);
    save_settings();
}
static void go_settings(void)
{
    view = 1;
    note[0] = 0;
    focus = set.service == TK_OWN ? 1 : set.service == TK_CLAUDE && !set.key[0] ? 0 : -1;
    ed[0][0] = 0;                       /* the key is never shown again */
    ksnprintf(ed[1], sizeof ed[1], "%s", set.host);
    ksnprintf(ed[2], sizeof ed[2], "%s", set.own);
    static const int cap[3] = { sizeof set.key, sizeof set.host, sizeof set.own };
    for (int i = 0; i < 3; i++)
        edf[i] = (struct app_field){ ed[i], cap[i], 999 };
    app_dirty = true;
}
static bool leave_settings(void)
{
    keep_settings();
    if (set.key[0] && !tk_word_ok(set.key))
        ksnprintf(note, sizeof note, "The key has a letter in it that a key can't have.");
    else if ((set.host[0] && !tk_word_ok(set.host)) || (set.own[0] && !tk_word_ok(set.own)))
        ksnprintf(note, sizeof note, "The address and the model's name can't have blanks in them.");
    else {
        view = 0;
        if (online() && net.step == N_IDLE)
            app_sound(S_ON);
    }
    app_dirty = true;
    return view == 0;
}
static void go_friend(int which)
{
    view = 2;
    editing = which;
    focus = 0;
    note[0] = 0;
    face_pick = which < 0 ? 0 : set.mine[which].face;
    for (int i = 0; i < 4; i++) {
        ed[i][0] = 0;
        edf[i] = (struct app_field){ ed[i], i ? 120 : 24, 999 };
    }
    if (which >= 0) {
        ksnprintf(ed[0], sizeof ed[0], "%s", set.mine[which].name);
        ksnprintf(ed[1], sizeof ed[1], "%s", set.mine[which].who);
        ksnprintf(ed[2], sizeof ed[2], "%s", set.mine[which].how);
        ksnprintf(ed[3], sizeof ed[3], "%s", set.mine[which].likes);
    }
    app_dirty = true;
}
static void save_friend(void)
{
    int k = editing;
    for (int i = 0; i < 4; i++)
        trim(ed[i]);
    for (int i = 0; k < 0 && i < MINE; i++)
        if (!set.mine[i].used)
            k = i;
    if (k < 0 || !ed[0][0] || !ed[1][0])
        return;
    if (editing < 0)
        chat[1 + FR_COUNT + k].n = 0;
    set.mine[k].used = 1;
    set.mine[k].face = face_pick;
    ksnprintf(set.mine[k].name, sizeof set.mine[k].name, "%s", ed[0]);
    ksnprintf(set.mine[k].who, sizeof set.mine[k].who, "%s", ed[1]);
    ksnprintf(set.mine[k].how, sizeof set.mine[k].how, "%s", ed[2]);
    ksnprintf(set.mine[k].likes, sizeof set.mine[k].likes, "%s", ed[3]);
    save_settings();
    cur = 1 + FR_COUNT + k;
    view = 0;
    changed();
}
static void go_to(int f)
{
    if (view == 1 && !leave_settings())
        return;
    view = 0;
    cur = f;
    scroll = 0;
    unread[f] = false;
    if (!chat[f].n && f && f <= FR_COUNT)
        add(f, 'b', fr_all[f - 1].hello);
    app_dirty = true;
}
static void send_typed(void)
{
    trim(typed[cur]);
    if (!typed[cur][0] || net.step != N_IDLE)
        return;
    static char s[700];
    ksnprintf(s, sizeof s, "%s", typed[cur]);
    typed[cur][0] = 0;
    field[cur].caret = 0;
    say_to(cur, s);
}
static void stop(void)
{
    if (!net.step)
        return;
    int f = net.who;
    hang_up();
    add(f, '-', "Stopped.");
}
static void button(int id)
{
    if (id == B_SET) {
        if (view == 1)
            leave_settings();
        else
            go_settings();
    } else if (id == B_DONE) {
        leave_settings();
    } else if (id == B_SEND) {
        if (net.step)
            stop();
        else
            send_typed();
    } else if (id >= B_NONE && id <= B_OWN) {
        keep_settings();
        set.service = id - B_NONE;
        go_settings();
    } else if (id >= B_OPUS && id <= B_HAIKU) {
        set.model = id - B_OPUS;
    } else if (id == B_CANCEL) {
        view = 0;
    } else if (id == B_SAVE) {
        save_friend();
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    grabbed = false;
    if (x < LW) {
        int row = LISTY;
        for (int f = 0; f < NF; f++) {
            if (!there(f))
                continue;
            if (y >= row && y < row + ROW)
                go_to(f);
            row += ROW;
        }
    } else if (view == 0) {
        grabbed = y >= TOP && y < BOTTOM;
    } else if (view == 1) {
        static const int at[3] = { 124, 220, 250 };
        for (int i = 0; i < 3; i++)
            if (y >= at[i] && y < at[i] + 24 && x > CX + 100 && x < CX + 494) {
                if (set.service != (i ? TK_OWN : TK_CLAUDE)) {
                    keep_settings();
                    set.service = i ? TK_OWN : TK_CLAUDE;
                    go_settings();
                }
                focus = i;
            }
    } else {
        for (int i = 0; i < 4; i++)
            if (y >= 78 + i * 62 && y < 104 + i * 62)
                focus = i;
        if (y >= 332 && y < 392 && x >= CX + 24 && x < CX + 24 + TINS * 66)
            face_pick = (x - CX - 24) / 66;
    }
    app_dirty = true;
}
static int drag_y = -1;
static void drag(int x, int y)          /* the paper is pulled */
{
    (void)x;
    if (grabbed && drag_y >= 0 && y != drag_y)
        scroll += y - drag_y, app_dirty = true;
    drag_y = y;
}
static void release(int x, int y) { (void)x, (void)y; drag_y = -1; }
static struct app_field *active(void) { return view == 0 ? &field[cur] : focus < 0 ? NULL : &edf[focus]; }
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    int n = view == 1 ? 3 : 4;
    if (ch == 30 || ch == 31 || ch == 11 || ch == 12) {
        int d = ch == 30 || ch == 11 ? 1 : -1;
        if (view == 0)
            scroll += d * (ch < 13 ? 300 : 48);
        else
            focus = (MAX(focus, 0) + n - d) % n;
        app_dirty = true;
        return;
    }
    if (ch == 27) {
        if (view == 0)
            stop();
        else if (view == 1)
            leave_settings();
        else
            view = 0;
        app_dirty = true;
        return;
    }
    if (ch == 9) {
        if (view == 0) {
            int f = cur;
            do
                f = (f + 1) % NF;
            while (!there(f));
            go_to(f);
        } else {
            focus = (focus + 1) % n;
        }
        app_dirty = true;
        return;
    }
    if (ch == 13 || ch == 3) {
        if (view == 0)
            send_typed();
        else if (view == 1)
            leave_settings();
        else
            save_friend();
        app_dirty = true;
        return;
    }
    if (active())
        app_field_key(active(), ch);
}

static void to_clip(const char *s, int n)
{
    Ptr p = n > 0 ? NewPtr(n) : 0;
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}
static void paste(void)
{
    uint32_t off;
    Handle h = NewHandle(0);
    int n = h && active() ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    const uint8_t *p = n > 0 ? G(rd32(h)) : NULL;
    for (int i = 0; i < n && i < 700; i++)
        if (p[i] >= 32)
            app_field_key(active(), p[i]);
        else if (i + 1 < n && view == 0)
            app_field_key(active(), ' ');
    if (h)
        DisposeHandle(h);
}
static char whole[CHAT + 40000];
static int as_text(int f)               /* the conversation, with who said what */
{
    int n = 0;
    for (int i = 0; i < chat[f].n;) {
        int a = i + 1;
        while (i < chat[f].n && chat[f].text[i] != '\1')
            i++;
        const char *who = chat[f].text[a - 1] == 'u' ? "You" : chat[f].text[a - 1] == '-' ? "(Tin Cans)" : name_of(f);
        if (n + i - a + 60 > (int)sizeof whole)
            break;
        n += ksnprintf(whole + n, sizeof whole - (size_t)n, "%s: ", who);
        for (; a < i; a++)
            whole[n++] = chat[f].text[a] == '\n' ? '\r' : chat[f].text[a];
        whole[n++] = '\r', whole[n++] = '\r';
        i++;
    }
    return n;
}
static void save_talk(void)
{
    StandardFileReply r;
    uint8_t name[64], ask[40];
    char t[60];
    ksnprintf(t, sizeof t, "Talk with %s", name_of(cur));
    t[31] = 0;
    nf_pstr(name, t);
    nf_pstr(ask, "Save this conversation as:");
    StandardPutFile(ask, name, &r);
    app_dirty = true;
    if (!r.sfGood)
        return;
    int n = as_text(cur);
    if (app_write(&r.sfFile, whole, n, FOUR_CC('t', 't', 'x', 't'), FOUR_CC('T', 'E', 'X', 'T')))
        SysBeep(5);
}
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), f = GetMenuHandle(M_FRIENDS);
    bool talk = view == 0, mine = talk && cur > FR_COUNT;
    int spare = 0;
    for (int i = 0; i < MINE; i++)
        spare += !set.mine[i].used;
    struct { MenuHandle m; int item; bool on; } all[] = {
        { e, I_CUT, active() != NULL }, { e, I_COPY, active() != NULL }, { e, I_PASTE, active() != NULL }, { e, I_COPYLAST, talk && chat[cur].n }, { e, I_COPYALL, talk && chat[cur].n }, { GetMenuHandle(M_FILE), I_SAVE, talk && chat[cur].n },
        { f, I_TWANG, talk && !net.step }, { f, I_NEW, talk && spare }, { f, I_CHANGE, mine }, { f, I_FORGET, mine && !net.step } };
    for (int i = 0; i < (int)ARRAY_SIZE(all); i++)
        (all[i].on ? EnableItem : DisableItem)(all[i].m, (int16_t)all[i].item);
    CheckItem(f, I_ALOUD, set.aloud != 0);
}
static void command(int menu, int item)
{
    struct app_field *a = active();
    if (menu == M_FILE) {
        if (item == I_SETTINGS && view != 1)
            go_settings();
        else if (item == I_CLEAR && view == 0 && !(net.step && net.who == cur)) {
            chat[cur].n = 0;
            go_to(cur);
            changed();
        } else if (item == I_SAVE && view == 0 && chat[cur].n)
            save_talk();
        else if (item == I_QUIT)
            app_quit = true;
    } else if (menu == M_EDIT) {
        if ((item == I_CUT || item == I_COPY) && a) {
            to_clip(a->s, (int)strlen(a->s));
            if (item == I_CUT)
                a->s[0] = 0, a->caret = 0;
        } else if (item == I_PASTE) {
            paste();
        } else if (item == I_COPYALL && chat[cur].n) {
            to_clip(whole, as_text(cur));
        } else if (item == I_COPYLAST && chat[cur].n) {
            int at = last_of(cur);
            to_clip(chat[cur].text + at + 1, chat[cur].n - at - 2);
        }
    } else if (menu == M_FRIENDS) {
        if (item == I_TWANG && view == 0 && !net.step) {
            SetPort(app_win);
            home = (Point){ 0, 0 };
            LocalToGlobal(&home);
            shake = 14;
            say_to(cur, "*twang*");
        } else if (item == I_ALOUD) {
            set.aloud = !set.aloud;
            if (!set.aloud)
                NFStopSpeech();
            save_settings();
        } else if (item == I_NEW) {
            go_friend(-1);
        } else if (item == I_CHANGE && cur > FR_COUNT) {
            go_friend(cur - 1 - FR_COUNT);
        } else if (item == I_FORGET && cur > FR_COUNT && !net.step) {
            set.mine[cur - 1 - FR_COUNT].used = 0;
            chat[cur].n = 0;
            typed[cur][0] = 0;
            save_settings();
            go_to(1);
            changed();
        }
    }
    app_dirty = true;
}

static void tick(void)
{
    static uint32_t blink;
    static bool front;
    if (net.step == N_SCRIPT && (int32_t)(TickCount() - net.due) >= 0) {
        int f = net.who;
        net.step = N_IDLE;
        add(f, 'b', net.script);
        arrived(f, true);
    }
    wire_step();
    if (shake) {
        shake--;
        MoveWindow(app_win, (int16_t)(home.h + (shake ? (shake % 2 ? 1 : -1) * (shake / 2 + 1) : 0)), home.v, false);
    }
    if (net.step && TickCount() - blink > 12)
        blink = TickCount(), app_dirty = true;
    if (front != (FrontWindow() == app_win)) {
        front = !front;
        app_dirty = true;
        if (front && view == 0)
            unread[cur] = false;
    }
    if (unsaved && !net.step && TickCount() - saved_at > 60 * 60)
        save_chats();
}
static void read_key_file(void)         /* the easy way to bring a key: a file from another computer */
{
    FSSpec spec;
    int16_t ref;
    char b[300];
    int32_t n = sizeof b - 1;
    if (NFPathToSpec("/boot/ninefold/claude-key.txt", &spec) || FSpOpenDF(&spec, fsRdPerm, &ref))
        return;
    OSErr e = FSRead(ref, &n, b);
    FSClose(ref);
    if (e && e != eofErr)
        return;
    int from = n >= 3 && (uint8_t)b[0] == 0xef ? 3 : 0, k = 0;          /* past a byte order mark */
    while (from < n && (uint8_t)b[from] <= 32)
        from++;
    while (from + k < n && (uint8_t)b[from + k] > 32)
        k++;
    b[from + k] = 0;
    if (k < 8 || k >= (int)sizeof set.key || !tk_word_ok(b + from) || !strcmp(set.key, b + from))
        return;
    ksnprintf(set.key, sizeof set.key, "%s", b + from);
    set.service = TK_CLAUDE;
    save_settings();
}
static void start(void)
{
    if (app_load("Tin Cans", &set, sizeof set) != (int32_t)sizeof set || set.magic != MAGIC) {
        memset(&set, 0, sizeof set);
        set.magic = MAGIC;
    }
    set.key[sizeof set.key - 1] = set.host[sizeof set.host - 1] = set.own[sizeof set.own - 1] = 0;
    set.service = MIN(MAX(set.service, 0), TK_OWN);
    set.model = MIN(MAX(set.model, 0), 2);
    for (int i = 0; i < MINE; i++) {
        set.mine[i].name[23] = set.mine[i].who[119] = set.mine[i].how[119] = set.mine[i].likes[119] = 0;
        set.mine[i].face = MIN(MAX(set.mine[i].face, 0), TINS - 1);
    }
    load_chats();
    read_key_file();
    for (int f = 0; f < NF; f++)
        field[f] = (struct app_field){ typed[f], sizeof typed[f], 0 };
    go_to(online() ? 0 : 1);
    unsaved = false;
    saved_at = TickCount();
}
static bool close_up(void)
{
    if (view == 1)
        keep_settings();
    if (net.step)
        hang_up();
    if (unsaved)
        save_chats();
    NFStopSpeech();
    return true;
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    if (view == 0)
        scroll -= n * 48, app_dirty = true;      /* measured from the end; draw keeps it in bounds */
}

int main(void)
{
    static struct app a = { .name = "Tin Cans", .creator = FOUR_CC('N', 'f', 'T', 'c'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 660, .minh = 520, .period = 2, .background = true,
                            .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key,
                            .menus = menus, .command = command, .close = close_up, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
