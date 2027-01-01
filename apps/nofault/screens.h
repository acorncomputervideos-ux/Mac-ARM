/* No Fault Found: what is on the screen, and what a press does (original).
 * 640 by 400 in sixteen colours. Every picture notes the places that can be
 * pressed as it is drawn: a mouse points at them, and arrows or a controller
 * go from one to the next. */

enum { SW = 640, SH = 400 };
enum { K_, NAVY, GREEN, TEAL, RED, PURPLE, BROWN, GREY, DARK, BLUE, LIME, CYAN, PINK, MAGENTA, YELLOW, WHITE };
static uint8_t scr[SH][SW];
static const uint8_t *art_data;
static const uint32_t ega[16] = { 0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa, 0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff };
static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static void mix(int x, int y, int w, int h, int a, int b, int t)        /* t of 16 of b */
{
    for (int j = MAX(0, y); j < MIN(SH, y + h); j++)
        for (int i = MAX(0, x); i < MIN(SW, x + w); i++)
            scr[j][i] = (uint8_t)(bayer[j & 3][i & 3] < t ? b : a);
}
static void box(int x, int y, int w, int h, int c) { mix(x, y, w, h, c, c, 0); }
static void dim(int x, int y, int w, int h)     /* half of it gone dark */
{
    for (int j = MAX(0, y); j < MIN(SH, y + h); j++)
        for (int i = MAX(0, x); i < MIN(SW, x + w); i++)
            if ((i + j) & 1)
                scr[j][i] = 0;
}
static void pic(int id, int x, int y)
{
    int w = arts[id].w, h = arts[id].h;
    const uint8_t *p = art_data + arts[id].at;
    for (int j = MAX(0, -y); j < h && y + j < SH; j++)
        for (int i = MAX(0, -x); i < w && x + i < SW; i++)
            if (p[j * w + i] != 255)
                scr[y + j][x + i] = p[j * w + i];
}
static void letter(int x, int y, int c, int ch, int wide, int tall)
{
    const uint8_t *g = letter8[(ch < 32 || ch > 126 ? '?' : ch) - 32];
    for (int r = 0; r < 8; r++)
        for (int q = 0; q < 8; q++)
            if (g[r] >> (7 - q) & 1)
                box(x + q * wide, y + r * tall, wide, tall, c);
}
static void text(int x, int y, int c, const char *s) { for (; *s; s++, x += 8) letter(x, y, c, (uint8_t)*s, 1, 2); }
static void small(int x, int y, int c, const char *s) { for (; *s; s++, x += 8) letter(x, y, c, (uint8_t)*s, 1, 1); }
static void middle(int x, int y, int c, const char *s) { text(x - (int)strlen(s) * 4, y, c, s); }
/* words folded at a width; how many lines, and only the first n letters are shown */
static int fold(int x, int y, int c, const char *s, int cols, int n, int step)
{
    int lines = 0;
    while (*s) {
        int k = 0, cut = 0;
        while (s[k] && s[k] != '|' && k < cols) {
            if (s[k] == ' ')
                cut = k;
            k++;
        }
        if (s[k] && s[k] != '|' && s[k] != ' ' && cut)
            k = cut;
        for (int i = 0; i < k; i++)
            if (n-- > 0 && c >= 0)
                letter(x + i * 8, y + lines * step, c, (uint8_t)s[i], 1, step >= 15 ? 2 : 1);
        s += k;
        if (*s == '|' || *s == ' ')
            s++, n--;
        lines++;
    }
    return lines;
}
static void frame(int x, int y, int w, int h, int c, int line)          /* a double line, and a shadow */
{
    for (int j = y + 8; j < MIN(SH, y + h + 8); j++)
        for (int i = x + 8; i < MIN(SW, x + w + 8); i++)
            if (j >= y + h || i >= x + w)
                scr[j][i] = scr[j][i] > 7 ? DARK : 0;
    box(x, y, w, h, c);
    for (int k = 3; k < 7; k += 3) {
        box(x + k, y + k, w - 2 * k, 1, line), box(x + k, y + h - 1 - k, w - 2 * k, 1, line);
        box(x + k, y + k, 1, h - 2 * k, line), box(x + w - 1 - k, y + k, 1, h - 2 * k, line);
    }
}
static void headline(int x, int y, int w, int c, int line, const char *s)
{
    int n = (int)strlen(s) * 8;
    box(x + w / 2 - n / 2 - 6, y, n + 12, 10, c), small(x + w / 2 - n / 2, y + 1, line, s);
}

/* ---- where a press would do something ---- */
enum { S_BOOT, S_TITLE, S_REEL, S_HOW, S_BEST, S_SHOP, S_BENCH, S_TUBE, S_PARTS, S_BOOK, S_POST, S_EVENING, S_TALE };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_OK = 16, IN_BACK = 32, IN_NEXT = 64 };
enum { Q_NONE, Q_VISIT, Q_BILL, Q_CALL, Q_SAY, Q_PART, Q_BRAD, Q_NEW, Q_LEAVE, Q_HOME };
enum { B_ANY = 1, B_VISITOR, B_BENCH, B_PARTS, B_BOOK, B_KETTLE, B_SHUT, B_PHONE, B_CAT, B_MENU, B_BACK, B_POWER, B_LID, B_GIVE, B_OTHER, B_START, B_GOON, B_HOW, B_CHOICE = 32, B_TOOL = 48, B_SPOT = 64, B_ROW = 96, B_JOB = 128 };
static struct spot { int16_t x, y, w, h; uint8_t id, key; } spots_[48];
static struct {
    int screen, t, since, nspots, focus, asked, tool, pick_part, tube_back, reel, idle, who, shake, end;
    int say_at, guest, toy;      /* guest: 1 + who has come back for theirs; toy: what they came for */
    bool demo, over, fixed;
    char say[420], name[40];
    struct { int kind, n, t; char says[420], name[40], opt[3][76]; } q;
    struct job show;
} G1;
static void keep(void);
static void play_music(int id);

static bool hot(int id) { return G1.focus == id && !G1.demo; }
static void spot(int id, int x, int y, int w, int h, int key)
{
    if (G1.nspots < (int)ARRAY_SIZE(spots_))
        spots_[G1.nspots++] = (struct spot){ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (uint8_t)id, (uint8_t)key };
}
static void corners(int x, int y, int w, int h, int c)
{
    int o = G1.t / 12 & 1;
    x -= o, y -= o, w += 2 * o, h += 2 * o;
    for (int k = 0; k < 2; k++)
        for (int m = 0; m < 2; m++) {
            int px = k ? x + w - 9 : x, py = m ? y + h - 9 : y;
            box(px - 1, (m ? py + 7 : py) - 1, 11, 4, K_), box((k ? px + 7 : px) - 1, py - 1, 4, 11, K_);
            box(px, m ? py + 7 : py, 9, 2, c), box(k ? px + 7 : px, py, 2, 9, c);
        }
}
static void button(int id, int x, int y, int w, const char *s, int key, bool on)        /* [K]ettle, and the like */
{
    bool h = on && hot(id);
    box(x + 2, y + 2, w, 18, K_), box(x, y, w, 18, h ? WHITE : on ? GREY : DARK), box(x, y, w, 1, WHITE), box(x, y + 17, w, 1, K_);
    int n = (int)strlen(s), px = x + (w - n * 8) / 2, done = 0;
    for (int i = 0; i < n; i++) {
        bool k = !done && on && (s[i] | 32) == key;
        done |= k;
        letter(px + i * 8, y + 1, k ? RED : on ? K_ : GREY, (uint8_t)s[i], 1, 2);
    }
    if (on)
        spot(id, x, y, w, 18, key);
}
static void says(const char *name, const char *s)
{
    if (G1.say != s)
        SPRINT(G1.say, "%s", s);
    SPRINT(G1.name, "%s", name);
    G1.say_at = G1.t;
}
static void goes_to(int screen) { G1.screen = screen, G1.since = G1.t, G1.focus = 0; }
static void ask(int kind, const char *name, const char *s, const char *a, const char *b, const char *c)
{
    G1.q.kind = kind, G1.q.t = G1.t, G1.q.n = c ? 3 : b ? 2 : 1, G1.focus = B_CHOICE;
    SPRINT(G1.q.says, "%s", s), SPRINT(G1.q.name, "%s", name);
    SPRINT(G1.q.opt[0], "%s", a), SPRINT(G1.q.opt[1], "%s", b ? b : ""), SPRINT(G1.q.opt[2], "%s", c ? c : "");
}

/* ---- along the top ---- */
static void pound(int x, int y, int c)          /* there isn't one among the letters */
{
    static const uint8_t g[8] = { 0x1c, 0x36, 0x30, 0x78, 0x30, 0x30, 0x7e, 0x00 };
    for (int r = 0; r < 16; r++)
        for (int q = 0; q < 8; q++)
            if (g[r / 2] >> (7 - q) & 1)
                box(x + q, y + r, 1, 1, c);
}
static int cash(int x, int y, int c, int v)
{
    char b[16];
    if (v < 0)
        letter(x, y, c, '-', 1, 2), x += 8, v = -v;
    SPRINT(b, "%d", v), pound(x, y, c), text(x + 8, y, c, b);
    return x + 8 + (int)strlen(b) * 8;
}
static const char *const weekday[5] = { "Mon", "Tue", "Wed", "Thu", "Fri" };
static int date_of(int day) { return 4 + (day - 1) / 5 * 7 + (day - 1) % 5; }   /* 4 March 1985 was a Monday */
static void top_bar(void)
{
    char b[60];
    box(0, 0, SW, 17, GREY), box(0, 17, SW, 1, K_);
    SPRINT(b, "%s %d March 1985   %d:%02d", weekday[(Y.day - 1) % 5], date_of(Y.day), Y.now / 60, Y.now % 60);
    text(8, 1, K_, b);
    cash(232, 1, Y.cash < 30 ? RED : K_, Y.cash);
    SPRINT(b, "%s", rank(Y.rep)), text(304, 1, NAVY, b);
    for (int k = 0; k < 5; k++)
        letter(SW - 92 + k * 12, 1, Y.rep >= k * 20 + 10 ? RED : DARK, '*', 1, 2);
    button(B_MENU, SW - 24, -1, 22, "=", 0, true);
}

/* ---- the shop ---- */
static void hand(int cx, int cy, int turn, int long_, int c)            /* turn: of 720 */
{
    static const int8_t sn[13] = { 0, 26, 50, 71, 87, 97, 100, 97, 87, 71, 50, 26, 0 };
    int a = turn * 24 / 720, s = a < 12 ? sn[a] : -sn[a - 12], b = (a + 6) % 24, k = b < 12 ? sn[b] : -sn[b - 12];
    for (int i = 0; i <= long_; i++)
        box(cx + s * i / 100, cy - k * i / 100, 2, 2, c);
}
static void shop_back(int now, int t)
{
    int s = now < 660 ? 0 : now < 1000 ? 1 : 2;
    box(0, 0, SW, SH, K_);
    pic(A_STREET0 + s, 14, 42);
    for (int k = 0; k < 4; k++) {               /* the traffic, such as it is */
        int x = (t * (k & 1 ? 1 : 2) / 2 + k * 260) % 1040;
        pic(A_CAR0 + k, k & 1 ? 400 - x : x - 200, 160 + (k & 1) * 8);
    }
    pic(A_SHOP, 0, 0);
    hand(390, 57, now % 720, 9, K_), hand(390, 57, now % 60 * 12, 14, K_);
}
static void shop_front(int t, int cat)
{
    pic(A_COUNTER, 0, 288), pic(A_TILL, 530, 204);
    pic(Y.ring && !G1.demo && t / 4 % 2 && t % 120 < 70 ? A_PHONE1 : A_PHONE0, 20, 250);
    pic(A_CAT0 + cat, 112, 236);
}
static int who_x(void) { int t = (G1.t - G1.who) * 3; return t > 60 ? 236 : 266 - t / 2; }
static void draw_shop(void)
{
    char b[120];
    shop_back(Y.now, G1.t);
    if (somebody() || G1.guest) {
        int up = MAX(0, 40 - (G1.t - G1.who) * 2);
        pic(A_WHO0 + (G1.guest ? G1.guest - 1 : Y.cust.who), who_x(), 92 + up + (G1.t / 40 % 2));
    }
    int mood = G1.t / 40 % 2;
    if (Y.seed >> 4 & 1)
        mood = G1.t % 260 < 8 ? 3 : 2;
    shop_front(G1.t, G1.t - G1.shake < 50 && G1.pick_part == B_CAT ? 4 : mood);
    if (somebody() || (G1.guest && G1.guest - 1 != W_RIVAL))
        pic(A_MINI0 + (G1.guest ? G1.toy : Y.cust.mach), 352, 192);
    if (somebody()) {
        spot(B_VISITOR, who_x() + 6, 100, 120, 186, 't');
        if (hot(B_VISITOR)) corners(who_x() + 2, 96, 126, 192, YELLOW);
    }
    if (Y.ring) {
        spot(B_PHONE, 20, 244, 70, 54, 'a');
        if (hot(B_PHONE)) corners(16, 238, 78, 62, YELLOW);
    }
    spot(B_CAT, 116, 236, 86, 60, 0);
    if (hot(B_CAT)) corners(112, 234, 92, 64, YELLOW);
    top_bar();
    frame(6, 308, SW - 20, 84, NAVY, WHITE);
    if (G1.name[0])
        headline(6, 307, 200, NAVY, YELLOW, G1.name);
    fold(22, 320, WHITE, G1.say, 74, (G1.t - G1.say_at) * 2, 15);
    button(B_VISITOR, 18, 366, 92, somebody() ? "Talk" : "-", 't', somebody());
    SPRINT(b, "Bench (%d)", waiting());
    button(B_BENCH, 118, 366, 92, b, 'b', waiting() > 0);
    button(B_PARTS, 218, 366, 92, "Parts", 'p', true);
    button(B_BOOK, 318, 366, 92, "Manual", 'm', true);
    button(B_KETTLE, 418, 366, 92, "Kettle", 'k', true);
    button(B_SHUT, 518, 366, 92, "Shut shop", 's', true);
}

/* ---- the bench ---- */
static const int16_t lay[2][PARTS][2] = {       /* where the parts are; the second for the ones with drives */
    { { 24, 92 }, { 24, 20 }, { 140, 22 }, { 186, 96 }, { 104, 92 }, { 24, 128 }, { 152, 128 }, { 220, 24 }, { 222, 138 }, { 214, 178 }, { 0, 0 }, { 0, 0 } },
    { { 24, 90 }, { 24, 20 }, { 140, 22 }, { 92, 90 }, { 208, 90 }, { 24, 122 }, { 146, 126 }, { 210, 132 }, { 24, 178 }, { 146, 182 }, { 218, 20 }, { 266, 128 } },
};
static const int16_t outside[MACHINES][3][4] = {        /* the plug, the brightness, the keys */
    { { 284, 178, 44, 34 }, { 228, 48, 30, 54 }, { 54, 178, 190, 40 } }, { { 276, 186, 36, 30 }, { 222, 44, 30, 54 }, { 46, 182, 216, 36 } },
    { { 276, 160, 40, 28 }, { 230, 38, 30, 54 }, { 46, 184, 222, 34 } }, { { 48, 138, 106, 44 }, { 228, 78, 28, 36 }, { 46, 194, 250, 26 } },
    { { 132, 10, 84, 22 }, { 140, 138, 66, 18 }, { 40, 176, 268, 38 } }, { { 232, 126, 62, 40 }, { 56, 142, 84, 20 }, { 38, 172, 272, 42 } },
    { { 222, 92, 118, 64 }, { 30, 136, 40, 20 }, { 28, 172, 290, 42 } }, { { 100, 168, 130, 20 }, { 106, 136, 26, 16 }, { 78, 192, 172, 24 } },
};
enum { BX = 148, BY = 24 };
static const char *const toolname[TOOLS] = { "Look", "Meter", "Press", "Clean", "Swap" };
static struct job *job_now(void) { return G1.demo ? &G1.show : &Y.jobs[Y.bench]; }
static int pic_of(const struct job *j, int part)
{
    int i = fault_at(j, part), p = i < 0 ? 0 : faults[j->f[i]].pic;
    return A_PART0_0 + part * 3 + p;
}
static void tool_icon(int k, int x, int y)
{
    if (k == T_LOOK)
        box(x + 2, y + 4, 12, 8, WHITE), box(x + 5, y + 4, 6, 8, BLUE), box(x + 7, y + 6, 2, 4, K_), box(x + 1, y + 3, 14, 1, K_), box(x + 1, y + 12, 14, 1, K_);
    else if (k == T_METER)
        box(x + 2, y + 1, 12, 14, YELLOW), box(x + 4, y + 3, 8, 5, K_), box(x + 7, y + 4, 1, 4, RED), box(x + 6, y + 10, 4, 3, K_);
    else if (k == T_PRESS)
        box(x + 4, y + 1, 5, 9, PINK), box(x + 1, y + 9, 13, 5, PINK), box(x + 5, y + 2, 3, 2, WHITE), box(x + 1, y + 14, 13, 1, K_);
    else if (k == T_CLEAN)
        box(x + 7, y + 1, 3, 8, BROWN), box(x + 3, y + 9, 11, 2, GREY), box(x + 3, y + 11, 11, 4, YELLOW);
    else
        box(x + 2, y + 2, 9, 9, K_), box(x + 5, y + 5, 9, 9, GREEN), box(x + 7, y + 7, 5, 5, LIME);
}
static void draw_bench(void)
{
    char b[80];
    struct job *j = job_now();
    const struct machine *m = &machines[j->mach];
    int tx = G1.t - G1.shake < 24 && zapped ? (G1.t * 7 % 5) - 2 : 0, hover = -1;
    box(0, 0, SW, SH, NAVY);
    pic(A_BENCH, 0, 16);
    if (j->lid) {
        int l = m->has >> P_DRIVE & 1;
        pic(A_BOARD0 + (j->mach == M_TOURIST || j->mach == M_LEDGER ? 1 : j->mach == M_INDIGO ? 2 : 0), BX + tx, BY);
        for (int p = 0; p < PARTS; p++) {
            if (!(m->has >> p & 1))
                continue;
            int id = pic_of(j, p), w = arts[id].w, h = arts[id].h, x = BX + lay[l][p][0] + tx, y = BY + lay[l][p][1];
            if (j->mach & 1)
                x = BX * 2 + 344 - x - w;
            pic(id, x, y);
            spot(B_SPOT + p, x, y, w, h, 0);
            if (j->known >> p & 1)
                box(x + w - 5, y - 1, 6, 6, K_), box(x + w - 4, y, 4, 4, fault_at(j, p) >= 0 && !(faults[j->f[fault_at(j, p)]].pic == 0) ? RED : LIME);
            if (hot(B_SPOT + p))
                corners(x - 4, y - 4, w + 8, h + 8, YELLOW), hover = p;
        }
    } else {
        pic(A_CASE0 + j->mach, BX + tx, BY + 12);
        const int16_t *s = screens[j->mach];
        if (j->power) {
            int sg = sign_of(j), c = sg == SY_DEAD || sg == SY_POP || sg == SY_DIM ? K_ : m->back ? m->back : K_;
            mix(BX + s[0] + 4 + tx, BY + 12 + s[1] + 4, s[2] - 8, s[3] - 8, c, sg == SY_BLANK ? CYAN : c, 8);
            if (c != K_ || (sg != SY_DEAD && sg != SY_POP && sg != SY_DIM))
                for (int k = 0; k < 6; k++)
                    box(BX + s[0] + 10 + tx, BY + 12 + s[1] + 12 + k * 9, 20 + (j->seed * (k + 3) & 63), 3, m->fore == m->back ? WHITE : m->fore);
        }
        for (int p = P_PLUG; p < SPOTS; p++) {
            const int16_t *o = outside[j->mach][p - P_PLUG];
            spot(B_SPOT + p, BX + o[0], BY + 12 + o[1], o[2], o[3], 0);
            if (hot(B_SPOT + p))
                corners(BX + o[0], BY + 12 + o[1], o[2], o[3], YELLOW), hover = p;
        }
    }
    /* the card tied to it */
    box(8, 26, 134, 216, K_), box(5, 23, 134, 216, WHITE), box(5, 23, 134, 20, RED), middle(72, 25, WHITE, "JOB");
    for (int y = 64; y < 232; y += 16)
        box(9, y, 126, 1, CYAN);
    small(11, 50, K_, whos[j->who].name), small(11, 66, NAVY, m->name);
    fold(11, 82, DARK, signs[faults[j->f[0]].sign], 15, 99, 16);
    if (j->n > 1 && j->seen)
        small(11, 114, DARK, "and more");
    small(11, 130, j->lid ? GREEN : DARK, j->lid ? "Lid: off" : "Lid: on"), small(11, 146, j->power ? RED : DARK, j->power ? "POWER: ON" : "Power: off");
    SPRINT(b, "In since %s", weekday[(j->day - 1) % 5]), small(11, 162, DARK, b);
    small(11, 178, DARK, "Parts:"), cash(64, 174, K_, j->spent);
    if (waiting() > 1) {
        SPRINT(b, "%d more waiting", waiting() - 1), small(11, 210, RED, b);
    }
    /* the tools */
    for (int k = 0; k < TOOLS; k++) {
        int y = 24 + k * 27;
        bool on = G1.tool == k, h = hot(B_TOOL + k);
        box(506, y + 2, 126, 24, K_), box(504, y, 126, 24, on ? YELLOW : h ? WHITE : GREY), box(504, y, 126, 1, WHITE), box(504, y + 23, 126, 1, K_);
        tool_icon(k, 509, y + 4), SPRINT(b, "%d %s", k + 1, toolname[k]), text(532, y + 4, K_, b);
        spot(B_TOOL + k, 504, y, 126, 24, '1' + k);
    }
    button(B_POWER, 504, 164, 126, j->power ? "Switch Off" : "Switch On", 'o', true);
    button(B_LID, 504, 187, 126, j->lid ? "Put lid on" : "Lid off", 'l', true);
    button(B_GIVE, 504, 210, 126, "Give it back", 'g', true);
    button(B_OTHER, 504, 233, 60, "Next", 'n', waiting() > 1), button(B_BACK, 570, 233, 60, "Shop", 's', true);
    top_bar();
    frame(6, 262, SW - 20, 130, NAVY, WHITE);
    if (hover >= 0) {
        SPRINT(b, hover < PARTS ? "%s: %s" : "%s", parts[hover].name, parts[hover].what);
        headline(6, 261, SW - 20, NAVY, YELLOW, b);
        if (hover < PARTS) {
            SPRINT(b, "On the shelf: %d", Y.stock[hover]), small(22, 374, CYAN, b);
        }
    } else {
        headline(6, 261, SW - 20, NAVY, YELLOW, m->about);
    }
    fold(22, 282, WHITE, G1.say, 74, (G1.t - G1.say_at) * 2, 18);
    if (somebody() && G1.t / 20 % 2)
        small(372, 374, YELLOW, "DING! Somebody at the counter");
    else if (Y.ring && G1.t / 10 % 2)
        small(444, 374, LIME, "The phone's ringing");
    else
        small(380, 374, CYAN, "1-5 or Space changes the tool");
    if (zapped && G1.t - G1.shake < 10 && G1.t & 2)
        for (int y = 0; y < SH; y++)
            for (int x = 0; x < SW; x++)
                scr[y][x] ^= 15;
    else if (G1.t - G1.shake > 24)
        zapped = 0;
}

/* ---- a screen, close to ---- */
static const char *pick4(const char *const *set, const struct job *j) { return set[j->seed & 3]; }
static const char *screen_words(const struct job *j, int sg)
{
    bool desk = machines[j->mach].wide == 64;
    switch (sg) {
    case SY_RAM: return pick4(desk ? ram_desk : ram_home, j);
    case SY_ODD: return pick4(desk ? odd_desk : odd_home, j);
    case SY_NOKEY: return pick4(desk ? nokey_desk : nokey_home, j);
    case SY_STICKY: return pick4(desk ? sticky_desk : sticky_home, j);
    case SY_DISK: return pick4(disk_desk, j);
    case SY_LUNCH: return pick4(lunch_desk, j);
    case SY_DATE: return pick4(date_desk, j);
    case SY_MOUSE: return pick4(mouse_any, j);
    case SY_HOT: return pick4(hot_desk, j);
    case SY_NOISE: return pick4(noise_desk, j);
    case SY_LOOP: return pick4(loop_any, j);
    }
    return 0;
}
static void tube_line(int x, int y, int c, int ch, int wide, int wob)
{
    letter(x + wob, y, c, ch, wide, 2);
}
static void draw_tube(const struct job *j, int t)
{
    const struct machine *m = &machines[j->mach];
    int sg = sign_of(j), fore = m->fore, back = m->back, edge = m->edge, wide = m->wide == 32 ? 2 : 1, cols = m->wide;
    bool dark = sg == SY_DEAD || sg == SY_POP || sg == SY_DIM || (sg == SY_HOT && t > 420) || (sg == SY_LOOP && t % 150 > 136);
    static const uint8_t shell[MACHINES][3] = { { K_, DARK, 8 }, { BROWN, K_, 6 }, { K_, DARK, 8 }, { GREY, WHITE, 9 }, { DARK, K_, 5 }, { GREY, WHITE, 4 }, { GREY, WHITE, 12 }, { GREY, WHITE, 11 } };
    mix(0, 0, SW, SH, shell[j->mach][0], shell[j->mach][1], shell[j->mach][2]);
    box(18, 10, SW - 36, 2, WHITE), box(18, SH - 28, SW - 36, 2, K_);
    for (int y = 0; y < 356; y++) {             /* the glass, with round corners */
        int d = y < 14 ? 14 - y : y > 341 ? y - 341 : 0, in = d * d / 9;
        box(28 + in, 14 + y, SW - 56 - 2 * in, 1, K_);
    }
    if (sg == SY_COLOUR) fore = back == K_ ? PINK : YELLOW, back = back == K_ ? PURPLE : GREEN, edge = MAGENTA;
    if (dark) fore = back = edge = K_;
    if (sg == SY_BLANK) back = (int[]){ CYAN, MAGENTA, BROWN, TEAL }[j->seed & 3], edge = back;
    for (int y = 0; y < 340; y++) {
        int d = y < 12 ? 12 - y : y > 327 ? y - 327 : 0, in = d * d / 9, c = edge;
        if (j->mach == M_THISTLE && !dark && t < 70)            /* the stripes it loads with */
            c = (y + t * 5) / 9 % 2 ? RED : CYAN;
        box(36 + in, 22 + y, SW - 72 - 2 * in, 1, c);
    }
    if (!dark)
        box(56, 30, 528, 324, back);
    /* the words, a letter at a time */
    const char *w = screen_words(j, sg), *h = sg == SY_RAM || sg == SY_ODD || sg == SY_NOKEY || sg == SY_LOOP ? "" : hello[j->mach];
    char all[700];
    if (sg == SY_FINE || sg == SY_WOBBLE || sg == SY_COLOUR || sg == SY_SLOW)
        w = j->mach == M_INDIGO ? "" : j->mach == M_SCRIVENER ? "Thank you for your letter of the 4th.|It was very long." : (cols == 32 ? happy_home : happy_desk)[j->seed % 5];
    if (j->mach == M_THISTLE && w && *w && t > 130)
        h = "";
    SPRINT(all, "%s%s%s", h, *h && w && *w && j->mach != M_SCRIVENER ? "|" : "", w ? w : "");
    if (cols == 64 && h[0] && j->mach != M_INDIGO && !(sg == SY_FINE && j->mach == M_SCRIVENER) && (sg == SY_DISK || sg == SY_LUNCH || sg == SY_DATE || sg == SY_HOT || sg == SY_NOISE || sg == SY_STICKY || sg == SY_MOUSE))
        SPRINT(all, "%s", w);
    int n = sg == SY_LOOP ? t % 150 * 2 / 3 : sg == SY_SLOW ? t / 14 : t * 3 / 2, x = 0, y = 0;
    if (!dark && sg != SY_BLANK && sg != SY_GARBAGE) {
        const char *s = all;
        for (; *s && n > 0 && y < 20; s++) {
            if (*s == '|') {
                x = 0, y++, n--;
                continue;
            }
            if (*s == 1) {                      /* the memory, counted */
                char b[8];
                int full = j->mach == M_LEDGER ? 64 : 256, v = MIN(full, n * 8);
                v = sg == SY_RAM ? MIN(v, 192 + (j->seed >> 4)) : v;
                SPRINT(b, "%03d", v);
                for (int k = 0; k < 3; k++)
                    letter(64 + x++ * 8, 32 + y * 16, fore, b[k], 1, 2);
                n -= v < full && v == n * 8 ? n : full / 8;
                continue;
            }
            if (x >= cols)
                x = 0, y++;
            int wob = sg == SY_WOBBLE ? cv_wave(t * 6 + y * 26) : 0;
            if (*s != ' ')
                tube_line(64 + x * 8 * wide, 32 + y * 16, fore, (uint8_t)*s, wide, wob);
            if (sg == SY_COLOUR && *s != ' ')
                tube_line(67 + x * 8 * wide, 32 + y * 16, LIME, (uint8_t)*s, 1, 0);
            x++, n--;
        }
        if (G1.t / 16 % 2 && y < 20 && x < cols)
            box(64 + x * 8 * wide, 32 + y * 16 + (wide == 1 ? 12 : 0), 8 * wide, wide == 1 ? 3 : 15, fore);
        if (j->mach == M_INDIGO && sg == SY_FINE) {     /* it is pleased to see you */
            box(276, 70, 88, 96, K_), box(280, 74, 80, 88, WHITE), box(288, 82, 64, 50, K_), box(290, 84, 60, 46, WHITE), box(304, 96, 4, 9, K_), box(330, 96, 4, 9, K_), box(318, 100, 3, 9, K_);
            for (int k = 0; k < 7; k++)
                box(305 + k * 4, 116 + (k < 2 ? k * 2 : k > 4 ? (6 - k) * 2 : 4), 5, 2, K_);
            box(322, 144, 28, 3, K_), box(286, 166, 68, 10, K_), box(290, 168, 60, 6, WHITE);
        }
    }
    if (sg == SY_GARBAGE) {
        uint32_t r = j->seed * 7919u + 1;
        for (int k = 0; k < MIN(t * 12, 20 * 64); k++) {
            r = r * 1103515245u + 12345u;
            int ch = 33 + (int)(r >> 16) % 90, c = r >> 9 & 7 ? fore : (int)(r >> 24) % 16;
            if (r >> 5 & 1)
                letter(64 + k % 64 * 8, 32 + k / 64 * 16, c, ch, 1, 2);
            else if (r >> 6 & 1)
                mix(64 + k % 64 * 8, 32 + k / 64 * 16, 8, 16, back, c, 8);
        }
    }
    if (sg == SY_POP && t < 60)
        for (int k = 0; k < 14; k++) {          /* it was inside, and now it isn't */
            int r = 6 + k % 5 * 3, px = 300 + (k * 53 % 130) - 60, py = 380 - t * (3 + k % 4) - k * 6;
            mix(px, py, r * 2, r * 2, GREY, WHITE, 8);
        }
    if (sg == SY_DIM && t > 40)                 /* if you put your nose to it */
        text(68, 40, NAVY, "A>");
    for (int k = 0; k < 40; k++)                /* the window behind you, in the glass */
        for (int q = 0; q < 46 - k; q++)
            if (((k + q) & 3) == 0 && scr[36 + k][540 + q - 8] == K_)
                scr[36 + k][540 + q - 8] = DARK;
    small(40, 380, K_, m->maker);
}

/* ---- paper ---- */
static void paper(int x, int y, int w, int h, int c)
{
    dim(0, 0, SW, SH);
    box(x + 8, y + 8, w, h, K_), box(x, y, w, h, c), box(x, y, w, 2, WHITE);
}
static void draw_parts(void)
{
    char b[80];
    shop_back(Y.now, G1.t), shop_front(G1.t, 0);
    paper(40, 24, 560, 354, WHITE);
    box(40, 24, 560, 24, GREEN), text(56, 28, WHITE, "DALKEITH ELECTRONIC SPARES   Catalogue 14   We deliver by nine"), G1.fixed = false;
    small(56, 54, DARK, "Part               What for                      Price  Shelf  Coming");
    for (int p = 0; p < PARTS; p++) {
        int y = 66 + p * 22, h = hot(B_ROW + p);
        box(46, y, 548, 21, h ? YELLOW : p & 1 ? WHITE : CYAN);
        if (!h && !(p & 1)) mix(46, y, 548, 21, WHITE, CYAN, 5);
        text(56, y + 3, K_, parts[p].name), small(208, y + 7, DARK, parts[p].what);
        cash(452, y + 3, Y.cash >= parts[p].price ? K_ : RED, parts[p].price);
        SPRINT(b, "%d", Y.stock[p]), text(512, y + 3, Y.stock[p] ? GREEN : DARK, b);
        SPRINT(b, "%d", Y.order[p]), text(568, y + 3, Y.order[p] ? BLUE : DARK, b);
        spot(B_ROW + p, 46, y, 548, 21, 0);
    }
    fold(56, 336, RED, G1.say, 52, 400, 15), button(B_BACK, 500, 340, 84, "Done", 'd', true);
    text(56, 356, K_, "In the till:"), cash(156, 356, Y.cash < 30 ? RED : K_, Y.cash);
}
static void draw_book(void)
{
    box(0, 0, SW, SH, BROWN), mix(0, 0, SW, SH, BROWN, K_, 7);
    paper(20, 10, 600, 376, WHITE);
    box(318, 12, 2, 372, GREY), box(20, 10, 600, 20, NAVY), text(36, 12, WHITE, "THE WORKSHOP MANUAL"), text(360, 12, YELLOW, "If it does this, look at these");
    for (int c = 0; c < 2; c++) {
        int y = 36;
        for (int sg = c ? SY_NOKEY : SY_FINE; sg < (c ? SYMPTOMS : SY_NOKEY); sg++) {
            char b[80] = "";
            uint32_t seen = 0;
            for (int f = 1; f < FAULTS; f++)
                if (faults[f].sign == sg && !(seen >> faults[f].part & 1)) {
                    seen |= 1u << faults[f].part;
                    size_t n = strlen(b);
                    SPRINT_N(b + n, sizeof b - n, "%s%s", n ? ", " : "", sg == SY_FINE ? "the person using it" : parts[faults[f].part].name);
                }
            small(32 + c * 300, y, RED, signs[sg]), small(40 + c * 300, y + 11, K_, b);
            y += 30;
        }
    }
    button(B_BACK, 528, 358, 84, "Shut", 's', true);
}
static void draw_letter(const char *s, int t)
{
    shop_back(OPEN, G1.t), shop_front(G1.t, 2);
    paper(28, 40, 584, 290, WHITE);
    for (int y = 64; y < 320; y += 15)
        box(28, y, 584, 1, CYAN);
    box(44, 40, 1, 290, PINK);
    fold(50, 50, NAVY, s, 69, t * 3, 15);
    button(B_GOON, 490, 342, 120, "Go on", 'g', true);
}
static void draw_evening(void)
{
    char b[80];
    shop_back(1100, G1.t), shop_front(G1.t, 0);
    dim(0, 0, SW, SH);
    frame(140, 60, 360, 270, NAVY, WHITE), headline(140, 59, 360, NAVY, YELLOW, "THE DAY'S BOOKS");
    SPRINT(b, "%s %d March 1985", weekday[(Y.day - 1) % 5], date_of(Y.day)), middle(320, 78, WHITE, b);
    static const char *const row[] = { "Taken", "Spent", "of which rent", "In the till" };
    int v[] = { Y.in, -Y.out, -rent(), Y.cash };
    for (int k = 0; k < 4; k++)
        if (G1.t - G1.since > k * 14) {
            text(176, 112 + k * 22 + (k == 3) * 8, k == 3 ? YELLOW : GREY, row[k]);
            cash(400, 112 + k * 22 + (k == 3) * 8, v[k] < 0 ? PINK : k == 3 ? YELLOW : WHITE, v[k]);
        }
    box(176, 180, 288, 1, WHITE);
    SPRINT(b, "People say you're: %s", rank(Y.rep)), middle(320, 222, CYAN, b);
    SPRINT(b, Y.day % 5 == 4 ? "Rent tomorrow!" : Y.day == DAYS ? "That was the last of the four weeks." : waiting() ? "%d still on the bench." : "Nothing left on the bench.", waiting()), middle(320, 246, GREY, b);
    button(B_GOON, 250, 284, 140, Y.cash < 0 ? "Oh." : "Good night", 'g', true);
}
static void draw_question(void)
{
    int opts = G1.q.n, lines = fold(0, 0, -1, G1.q.says, 72, 0, 16), h = 40 + lines * 16 + opts * 20, y = SH - h - 12, t = (G1.t - G1.q.t) * 2;
    G1.nspots = 0;
    frame(10, y, SW - 28, h, NAVY, WHITE);
    if (G1.q.name[0])
        headline(10, y - 1, 220, NAVY, YELLOW, G1.q.name);
    fold(28, y + 14, WHITE, G1.q.says, 72, t, 16);
    for (int k = 0; k < opts; k++) {
        int oy = y + 26 + lines * 16 + k * 20;
        bool on = hot(B_CHOICE + k);
        box(24, oy, SW - 58, 18, on ? TEAL : NAVY);
        letter(30, oy + 1, on ? WHITE : CYAN, '1' + k, 1, 2), text(50, oy + 1, on ? WHITE : CYAN, G1.q.opt[k]);
        spot(B_CHOICE + k, 24, oy, SW - 58, 18, '1' + k);
    }
}

/* ---- the front of it, which plays by itself ---- */
static void footer(void)
{
    box(0, 384, SW, 16, K_), small(20, 388, CYAN, "(C) 1985, 1992 INDIGO COMPUTERS. ALL RIGHTS RESERVED.");
    if (G1.t / 30 % 2)
        small(504, 388, YELLOW, "PRESS ANY KEY");
}
static void draw_boot(int t)
{
    int n = t * 2, x = 0, y = 1;
    box(0, 0, SW, SH, K_);
    for (const char *s = boot_words; *s && n > 0; s++) {
        if (*s == '|') {
            x = 0, y++, n -= 14;
        } else if (*s == 1) {
            char b[8];
            int v = MIN(640, n * 8);
            SPRINT(b, "%03d", v), text(16, y * 16, GREY, b), x += 3, n -= v < 640 ? n : 80;
        } else {
            letter(16 + x++ * 8, y * 16, GREY, (uint8_t)*s, 1, 2), n--;
        }
    }
    if (t / 10 % 2)
        box(16 + x * 8, y * 16 + 12, 8, 3, GREY);
}
static void draw_title(void)
{
    pic(A_TITLE, 0, 0);
    if (G1.t % 170 < 7)                         /* it blinks */
        box(277, 196, 16, 20, NAVY), box(325, 196, 16, 20, NAVY), box(279, 206, 13, 3, LIME), box(327, 206, 13, 3, LIME);
    if (!G1.demo) {
        frame(22, 196, 116, 124, NAVY, WHITE);
        static const char *const item[] = { "New shop", "Carry on", "How to", "Best" };
        static const uint8_t id[] = { B_START, B_GOON, B_HOW, B_OTHER }, key[] = { 'n', 'c', 'h', 'b' };
        for (int k = 0; k < 4; k++)
            button(id[k], 32, 208 + k * 26, 94, item[k], key[k], k != 1 || prefs.kept.magic == NF_MAGIC);
    }
    footer();
}
static void draw_how(void)
{
    box(0, 0, SW, SH, NAVY);
    frame(10, 10, 612, 366, NAVY, WHITE), headline(10, 9, 612, NAVY, YELLOW, "HOW TO MEND A COMPUTER");
    for (int k = 0; k < 8; k++)
        small(22, 30 + k * 18, k < 5 ? WHITE : CYAN, howto[k]);
    text(40, 184, YELLOW, "MOUSE"), text(210, 184, YELLOW, "KEYBOARD"), text(426, 184, YELLOW, "CONTROLLER"), box(22, 202, 590, 1, WHITE);
    static const char *const row[][3] = { { "Point and click", "Arrows and Return", "Stick and A" }, { "Click a tool", "1 to 5, or Space", "X: the next tool" }, { "The buttons", "Their red letters", "Go to them, then A" }, { "", "Esc: back", "B: back" }, { "", "F: full screen", "Options menu: full screen" } };
    for (int k = 0; k < 5; k++)
        for (int c = 0; c < 3; c++)
            small((int[]){ 40, 210, 426 - (k == 4) * 24 }[c], 212 + k * 18, WHITE, row[k][c]);
    fold(40, 312, LIME, "Edwin sleeps on the counter. He helps by not helping. You may stroke him at any time, and it will cost you a minute, and it will be worth it.", 68, 400, 14);
    if (!G1.demo)
        button(B_BACK, 500, 348, 100, "Right", 'r', true);
    footer();
}
static void draw_best(void)
{
    char b[80];
    shop_back(1100, G1.t), shop_front(G1.t, 2);
    frame(130, 70, 380, 200, NAVY, WHITE), headline(130, 69, 380, NAVY, YELLOW, "THE GREATEST REPAIR SHOPS OF 1985");
    static const char *const names[] = { "", "MEGABYTE CITY", "YOUR UNCLE", "YOUR AUNT, IN TWO DAYS", "EDWIN" };
    int v[] = { prefs.best, 900, 450, 1200, 9 };
    bool done[5] = { false };
    for (int k = 0; k < 5; k++) {
        int m = -1;
        for (int i = 0; i < 5; i++)
            if (!done[i] && (m < 0 || v[i] > v[m]))
                m = i;
        done[m] = true;
        SPRINT(b, "%d  %s", k + 1, m ? names[m] : prefs.best ? "YOU" : "YOU, ONE DAY");
        text(160, 100 + k * 28, m ? WHITE : LIME, b), cash(420, 100 + k * 28, m ? WHITE : LIME, v[m]);
    }
    if (!G1.demo)
        button(B_BACK, 270, 240, 100, "Back", 'b', true);
    footer();
}

static const char *letter_for(int day)
{
    for (size_t i = 0; i < ARRAY_SIZE(letters); i++)
        if (letters[i].day == day)
            return letters[i].says;
    return 0;
}
static const char *tale(void) { return G1.end == END_GOOD ? tale_good : G1.end == END_FAIR ? tale_fair : G1.end == END_POOR ? tale_poor : tale_broke; }
static void game_draw(void)
{
    G1.nspots = 0;
    switch (G1.screen) {
    case S_BOOT: draw_boot(G1.t - G1.since); break;
    case S_TITLE: draw_title(); break;
    case S_REEL: draw_tube(&G1.show, G1.t - G1.since); break;
    case S_HOW: draw_how(); break;
    case S_BEST: draw_best(); break;
    case S_SHOP: draw_shop(); break;
    case S_BENCH: draw_bench(); break;
    case S_TUBE: draw_tube(job_now(), G1.t - G1.since), button(B_BACK, 540, 376, 80, "Right", 'r', true); break;
    case S_PARTS: draw_parts(); break;
    case S_BOOK: draw_book(); break;
    case S_POST: draw_letter(letter_for(Y.day) ? letter_for(Y.day) : "", G1.t - G1.since); break;
    case S_EVENING: draw_evening(); break;
    case S_TALE: draw_letter(tale(), G1.t - G1.since); break;
    }
    if (G1.q.kind)
        draw_question();
    if (G1.demo && G1.screen == S_REEL)
        footer();
}

/* ---- what happens ---- */
static void comes_back(int who, int mach) { goes_to(S_SHOP), G1.guest = who + 1, G1.toy = mach, G1.who = G1.t, G1.say[0] = G1.name[0] = 0; }
static void greet(void)
{
    G1.guest = 0;
    if (Y.now >= SHUT)
        says("", "It's gone half past five. Nobody else will come. You can work on, or shut up shop.");
    else
        says("", news[0] ? news : somebody() ? "Somebody's at the counter." : Y.ring ? "The phone's ringing." : waiting() ? "It's quiet. There's work on the bench." : "It's quiet. Put the kettle on, and somebody will come. They always do.");
    news[0] = 0;
}
static void to_shop(void) { goes_to(S_SHOP), G1.focus = somebody() ? B_VISITOR : waiting() ? B_BENCH : B_KETTLE, greet(), play_music(2); }
static void to_bench(void)
{
    if (Y.jobs[Y.bench].who == 255)
        for (int i = 0; i < JOBS; i++)
            if (Y.jobs[i].who != 255)
                Y.bench = (int16_t)i;
    if (Y.jobs[Y.bench].who == 255) {
        to_shop();
        return;
    }
    goes_to(S_BENCH), G1.focus = B_POWER;
    says("", moans[faults[job_now()->f[0]].sign][job_now()->said]);
}
static void attract(bool first)
{
    memset(&G1.q, 0, sizeof G1.q);
    G1.demo = true, G1.reel = first ? 0 : 1, goes_to(first ? S_BOOT : S_TITLE), play_music(first ? 0 : 1);
}
static void attract_on(void)                    /* the next thing it shows */
{
    static const struct { uint8_t screen, mach, f, seed; int16_t t; } reel[] = {
        { S_BOOT, 0, 0, 0, 430 }, { S_TITLE, 0, 0, 0, 420 }, { S_REEL, M_MERCAT, F_RIBBON, 0, 260 }, { S_REEL, M_HADDOCK, F_TEA, 0, 240 }, { S_REEL, M_LEDGER, F_HEADS, 0, 300 }, { S_SHOP, 0, 0, 0, 420 },
        { S_REEL, M_THISTLE, F_ROM, 0, 240 }, { S_REEL, M_TOURIST, F_LUNCH, 1, 300 }, { S_REEL, M_KELSO, F_MOUSE, 0, 220 }, { S_BENCH, M_MERCAT, 0, 0, 480 }, { S_HOW, 0, 0, 0, 480 }, { S_BEST, 0, 0, 0, 360 } };
    int k = G1.reel;
    if (G1.t - G1.since < reel[k].t)
        return;
    k = G1.reel = k + 1 < (int)ARRAY_SIZE(reel) ? k + 1 : 1;
    goes_to(reel[k].screen), play_music(1);
    memset(&G1.show, 0, sizeof G1.show);
    G1.show.mach = reel[k].mach, G1.show.f[0] = reel[k].f ? reel[k].f : N_USER, G1.show.n = 1, G1.show.seed = reel[k].seed, G1.show.power = 1;
    if (reel[k].screen == S_SHOP || reel[k].screen == S_BENCH) {        /* nobody's shop: it is put back afterwards */
        uint32_t seed = (uint32_t)G1.t;
        new_game(1985), Y.seed = seed;
        Y.day = 9, Y.now = 690, Y.rep = 72, Y.cash = 214;
        make_job(&Y.cust, dice(W_RIVAL), dice(M_INDIGO), F_CAPS, 0), G1.who = G1.t;
        says(whos[Y.cust.who].name, whos[Y.cust.who].hi);
        make_job(&G1.show, W_GRANNY, M_MERCAT, F_LUNCH, F_HAIR), G1.show.lid = 1, G1.show.day = 8;
        if (reel[k].screen == S_BENCH)
            says("", faults[F_LUNCH].look), G1.tool = T_LOOK;
    }
}
static void to_title(void) { memset(&G1.q, 0, sizeof G1.q), G1.demo = false, goes_to(S_TITLE), G1.focus = prefs.kept.magic == NF_MAGIC ? B_GOON : B_START, play_music(1); }
static void begin_day(void)
{
    prefs.kept = Y, keep();
    if (letter_for(Y.day))
        goes_to(S_POST), G1.focus = B_GOON, play_music(2);
    else
        to_shop();
    G1.who = G1.t;
}
static void visit(void)
{
    const struct job *j = &Y.cust;
    char b[420];
    SPRINT(b, "%s||\"%s\"", whos[j->who].hi, j->who == W_STRANGER ? "I made it myself. It says squiggles, and then it forgets everything." : moans[faults[j->f[0]].sign][j->said]);
    ask(Q_VISIT, whos[j->who].name, b, waiting() < JOBS ? "Leave it with me." : "(The bench is full. Finish something first.)", j->who == W_STRANGER ? 0 : "Sorry, I can't just now.", 0);
}
static void brad(void)
{
    Y.brad = 1, comes_back(W_RIVAL, 0);
    ask(Q_BRAD, whos[W_RIVAL].name, "Brad Sterling, Megabyte City! We don't mend them, friend. We sell them another one. Come and work for me! There's a carpet.", "I'd miss the kettle.", "What colour is the carpet?", "Edwin, show him the door.");
}
static void call_up(void)
{
    int k = dice(CALLS), n = 0;
    while (Y.calls[k] && n++ < CALLS)           /* not one that has rung already, if there is another */
        k = (k + 1) % CALLS;
    Y.calls[k] = 1, Y.ring = 0, G1.pick_part = k, pass(5);
    ask(Q_CALL, "The telephone", calls[k].says, calls[k].say[0], calls[k].say[1], calls[k].say[2]);
}
static void give_back(void)
{
    struct job *j = job_now();
    char a[76], b[76], c[76];
    if (!mended(j)) {
        G1.pick_part = j->who, comes_back(j->who, j->mach);
        botched(j);
        char s[200];
        SPRINT(s, "It's switched on at the counter. It does exactly what it did before.||\"%s\"", whos[G1.pick_part].cross);
        play_sound(SO_CROSS), ask(Q_SAY, whos[G1.pick_part].name, s, "Ah.", 0, 0);
        return;
    }
    if (nothing_wrong(j)) {
        SPRINT(a, "Five pounds, for looking."), SPRINT(b, "You needed a new flux valve. 25 pounds."), SPRINT(c, "No fault found. No charge.");
    } else {
        int f = fair_bill(j);
        SPRINT(a, "%d pounds. Parts, and an honest hour.", f), SPRINT(b, "%d pounds. I had to adjust the flux.", f * 17 / 10), SPRINT(c, "Just the parts. %d pounds.", j->spent);
    }
    comes_back(j->who, j->mach);
    ask(Q_BILL, whos[j->who].name, "It works! What do I owe you?", a, b, c);
}
static void choose(int k)
{
    int kind = G1.q.kind;
    struct job *j = job_now();
    G1.q.kind = Q_NONE;
    switch (kind) {
    case Q_VISIT:
        if (k == 0 && take_in())
            play_sound(SO_CRUNCH), to_bench();
        else if (k == 0)
            to_bench();
        else
            send_away(), to_shop(), says("", "They go away. The bell on the door sounds disappointed.");
        break;
    case Q_BILL: {
        bool out;
        char s[300];
        int who = j->who, paid = bill(j, k, &out);
        (void)paid;
        play_sound(out ? SO_CROSS : SO_TILL);
        if (who == W_STRANGER)
            SPRINT(s, "The stranger switches it on. It says Hello. Neither of you says anything for a bit.||\"You looked first,\" the stranger says. \"Nobody looks first.\"");
        else
            SPRINT(s, out ? "\"There's no such thing,\" says a voice in the queue. \"I've a book on it.\" Word gets about.||\"%s\"" : "\"%s\"", out ? whos[who].cross : whos[who].thanks);
        ask(Q_SAY, whos[who].name, s, out ? "Ah." : "Mind how you go.", 0, 0);
        break;
    }
    case Q_CALL: {
        const struct call *c = &calls[G1.pick_part];
        regard(c->rep[k]), Y.cash += c->cash[k], Y.in += c->cash[k];
        ask(Q_SAY, "The telephone", c->then[k], "Goodbye!", 0, 0);
        break;
    }
    case Q_BRAD:
        regard(k == 2 ? 3 : 1);
        ask(Q_SAY, whos[W_RIVAL].name, (const char *[]){ "\"The KETTLE? We've a machine. It does soup.\" He looks at your kettle for a second too long.", "\"Magenta.\" He says it like a man who was not asked at the time.", "Edwin does not get up. He only looks. Brad finds the door by himself." }[k], "Mind the step.", 0, 0);
        break;
    case Q_SAY:
        to_shop();
        break;
    case Q_PART: {
        int p = G1.pick_part;
        if (k == 0) {
            bool ok = buy(p, true);
            says("", ok ? "You nip across the road. They charge you double, and try to sell you a carpet." : "There isn't enough in the till for that.");
            play_sound(ok ? SO_TILL : SO_BLAT);
        } else if (k == 1) {
            bool ok = buy(p, false);
            says("", ok ? "Ordered. The van comes before you open." : "There isn't enough in the till for that.");
            play_sound(ok ? SO_TILL : SO_BLAT);
        }
        G1.focus = B_SPOT + p;
        break;
    }
    case Q_NEW:
        if (!k)
            new_game((uint32_t)G1.t * 2654435761u + 1), begin_day();
        break;
    case Q_LEAVE:
        if (!k)
            to_title();
        break;
    case Q_HOME:
        if (!k) {
            G1.end = evening(), goes_to(S_EVENING), G1.focus = B_GOON, play_sound(SO_TILL);
        }
        break;
    }
}
static void use(int part)
{
    struct job *j = job_now();
    int s, was = mended(j);
    const char *w = bench(j, part, G1.tool, &s);
    play_sound(s), G1.shake = G1.t;
    if (!w) {
        char b[120], a[76], c[76];
        SPRINT(b, "There isn't a %s on the shelf.", parts[part].name);
        SPRINT(a, "Nip across the road to Megabyte City for one. %d pounds.", parts[part].price * 2), SPRINT(c, "Order one for tomorrow. %d pounds.", parts[part].price);
        G1.pick_part = part, ask(Q_PART, "", b, a, c, "Leave it for now.");
        return;
    }
    says("", w);
    if (!was && mended(j))
        play_sound(s);
}
static void act(int id)
{
    struct job *j = job_now();
    if (id >= B_CHOICE && id < B_CHOICE + 3) {
        play_sound(SO_KEY), choose(id - B_CHOICE);
        return;
    }
    if (id >= B_TOOL && id < B_TOOL + TOOLS) {
        G1.tool = id - B_TOOL, play_sound(SO_MOVE);
        return;
    }
    if (id >= B_ROW && id < B_ROW + PARTS) {
        bool ok = buy(id - B_ROW, false);
        says("", ok ? "Ordered, for tomorrow morning." : Y.cash < parts[id - B_ROW].price ? "Not enough in the till." : "That's plenty."), play_sound(ok ? SO_TILL : SO_BLAT);
        return;
    }
    if (id >= B_SPOT && id < B_SPOT + SPOTS) {
        use(id - B_SPOT);
        return;
    }
    play_sound(SO_KEY);
    switch (id) {
    case B_VISITOR: if (somebody()) visit(); break;
    case B_BENCH: to_bench(); break;
    case B_PARTS: goes_to(S_PARTS), G1.focus = B_ROW, says("", "Choose a part to order one."); break;
    case B_BOOK: goes_to(S_BOOK), G1.focus = B_BACK; break;
    case B_KETTLE:
        says("", kettles[dice(ARRAY_SIZE(kettles))]);
        {
            bool was = somebody(), rang = Y.ring != 0;
            pass(20);
            if (Y.now >= LATE)
                ask(Q_HOME, "", "It's eight o'clock. Edwin has turned the lights off.", "Good idea.", 0, 0);
            else if (news[0] || (!was && somebody()) || (!rang && Y.ring))
                greet(), G1.focus = somebody() ? B_VISITOR : B_KETTLE;
        }
        break;
    case B_SHUT:
        ask(Q_HOME, "", Y.now < SHUT ? "It isn't half past five yet. Shut up shop anyway?" : "Shut up shop and go home?", "Lights off.", "Not yet.", 0);
        break;
    case B_PHONE: call_up(); break;
    case B_CAT: says("Edwin", strokes[dice(ARRAY_SIZE(strokes))]), play_sound(SO_MIAOW), G1.shake = G1.t, G1.pick_part = B_CAT, pass(1); break;
    case B_MENU: ask(Q_LEAVE, "", "Go back to the front page? This morning is kept, and you can carry on from there.", "Yes.", "No, back to work.", 0); break;
    case B_BACK:
        if (G1.screen == S_TUBE) {
            goes_to(S_BENCH);
            int sg = sign_of(j);
            G1.focus = j->lid ? B_POWER : B_LID;
            if (sg == SY_POP)
                j->power = 0;
            says("", mended(j) && !nothing_wrong(j) ? "It works! Give it back before it changes its mind." : sg == SY_FINE ? "There's nothing wrong with that." : sg == SY_DEAD ? "Nothing at all. Is it getting any electricity?" : sg == SY_POP ? "BANG. Well, that's a clue." : sg == SY_DIM ? "It's humming. It's on. But it's black." : signs[sg]);
            if (mended(j))
                G1.focus = B_GIVE;
        } else if (G1.screen == S_HOW || G1.screen == S_BEST) {
            to_title();
        } else {
            to_shop();
        }
        break;
    case B_POWER:
        if (j->power) {
            j->power = 0, pass(1), says("", "Off.");
        } else {
            int sg = sign_of(j);
            j->power = 1, j->seen = 1, pass(4), goes_to(S_TUBE), G1.focus = B_BACK;
            play_sound(sg == SY_POP ? SO_BANG : sg == SY_DEAD ? SO_KEY : sg == SY_FINE ? SO_FIXED : sg == SY_DISK || sg == SY_LUNCH ? SO_DRIVE : sg == SY_NOISE ? SO_BRUSH : sg >= SY_NOKEY ? SO_BLAT : SO_BEEP);
        }
        break;
    case B_LID:
        j->lid ^= 1, pass(5), says("", j->lid ? j->power ? "The lid's off. And it's still ON, so keep your hands out and use the meter." : "The lid's off. Have a good look before you change anything." : "The lid's on, and there are two screws left over. There always are."), play_sound(SO_CRUNCH);
        break;
    case B_GIVE: give_back(); break;
    case B_OTHER:
        if (G1.screen == S_TITLE) {
            goes_to(S_BEST), G1.focus = B_BACK;
        } else if (waiting() > 1) {
            do
                Y.bench = (int16_t)((Y.bench + 1) % JOBS);
            while (Y.jobs[Y.bench].who == 255);
            to_bench();
        }
        break;
    case B_START:
        if (prefs.kept.magic == NF_MAGIC)
            ask(Q_NEW, "", "There's a shop open already. Shut it for good, and start another?", "Yes. A fresh start.", "No, I like that one.", 0);
        else
            new_game((uint32_t)G1.t * 2654435761u + 1), begin_day();
        break;
    case B_HOW: goes_to(S_HOW), G1.focus = B_BACK; break;
    case B_GOON:
        if (G1.screen == S_TITLE) {
            if (prefs.kept.magic == NF_MAGIC)
                Y = prefs.kept, begin_day();
        } else if (G1.screen == S_POST) {
            to_shop();
            if (Y.day == 5 && !Y.brad)
                brad();
        } else if (G1.screen == S_EVENING) {
            if (G1.end) {
                prefs.ends |= 1 << G1.end, prefs.best = MAX(prefs.best, Y.cash), prefs.kept.magic = 0, keep();
                goes_to(S_TALE), G1.focus = B_GOON, play_music(G1.end == END_GOOD ? 1 : 2);
            } else {
                Y.day++, morning(), comes_in(), begin_day();
                if (Y.day == 5 && !Y.brad && G1.screen == S_SHOP)
                    brad();
            }
        } else if (G1.screen == S_TALE) {
            G1.screen = S_BEST, G1.since = G1.t, G1.focus = B_BACK;
        }
        break;
    }
}
static void move_focus(int dx, int dy)          /* the nearest that way */
{
    int at = -1, best = 1 << 30, to = -1;
    for (int i = 0; i < G1.nspots; i++)
        if (spots_[i].id == G1.focus)
            at = i;
    if (at < 0) {
        if (G1.nspots)
            G1.focus = spots_[0].id;
        return;
    }
    int cx = spots_[at].x + spots_[at].w / 2, cy = spots_[at].y + spots_[at].h / 2;
    for (int i = 0; i < G1.nspots; i++) {
        int x = spots_[i].x + spots_[i].w / 2 - cx, y = spots_[i].y + spots_[i].h / 2 - cy, on = dx ? x * dx : y * dy, off = dx ? ABS(y) : ABS(x);
        if (spots_[i].id != G1.focus && on > 3 && on + off * 3 < best)
            best = on + off * 3, to = spots_[i].id;
    }
    if (to >= 0)
        G1.focus = to, play_sound(SO_MOVE);
}
static int spot_at(int x, int y)
{
    for (int i = G1.nspots - 1; i >= 0; i--)
        if (x >= spots_[i].x && x < spots_[i].x + spots_[i].w && y >= spots_[i].y && y < spots_[i].y + spots_[i].h)
            return spots_[i].id;
    return 0;
}
static void hover(int x, int y)
{
    int id = spot_at(x, y);
    if (id)
        G1.focus = id;
}
static bool still_typing(void)                  /* a first press shows the rest of the words */
{
    if (!G1.q.kind || (G1.t - G1.q.t) * 2 >= (int)strlen(G1.q.says))
        return false;
    G1.q.t = G1.t - 400;
    return true;
}
static void wake(void) { G1.idle = 0; if (G1.demo) to_title(); }
static void key_down(int ch)                    /* a letter on a button */
{
    if (G1.demo)
        return;
    for (int i = 0; i < G1.nspots; i++)
        if (spots_[i].key && spots_[i].key == ch) {
            if (!still_typing())
                G1.focus = spots_[i].id, act(spots_[i].id);
            return;
        }
}
static void back(void)
{
    if (G1.q.kind)
        act(B_CHOICE + G1.q.n - 1);
    else if (G1.screen == S_SHOP)
        act(B_MENU);
    else if (G1.screen == S_POST || G1.screen == S_EVENING || G1.screen == S_TALE)
        act(B_GOON);
    else if (G1.screen != S_TITLE)
        act(B_BACK);
}
static void game_step(int in)
{
    G1.t++;
    if (G1.demo) {
        attract_on();
        if (in)
            wake();
        return;
    }
    if (G1.screen == S_TITLE || G1.screen == S_HOW || G1.screen == S_BEST) {
        if (!in && !G1.q.kind && ++G1.idle > 1500) {
            G1.idle = 0, attract(false);
            return;
        }
    }
    if (in)
        G1.idle = 0;
    static int had;
    if (G1.screen == S_SHOP && !had && somebody())
        G1.who = G1.t;
    had = somebody();
    if (in & IN_L) move_focus(-1, 0);
    if (in & IN_R) move_focus(1, 0);
    if (in & IN_U) move_focus(0, -1);
    if (in & IN_D) move_focus(0, 1);
    if (in & IN_NEXT) {
        if (G1.screen == S_BENCH && !G1.q.kind)
            G1.tool = (G1.tool + 1) % TOOLS, play_sound(SO_MOVE);
        else
            in |= IN_OK;
    }
    if (in & IN_BACK)
        back();
    else if ((in & IN_OK) && G1.focus && !still_typing()) {
        for (int i = 0; i < G1.nspots; i++)     /* only what is there to be pressed */
            if (spots_[i].id == G1.focus) {
                act(G1.focus);
                break;
            }
    }
}
