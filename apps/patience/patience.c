/*
 * Patience - the card game (Klondike), a native Ninefold program (0.80;
 * original code and artwork; docs/NATIVE.md). The rules are the
 * traditional ones: build each suit from ace to king at the top right,
 * laying cards downwards in alternating colours on the seven columns.
 */
#define THIS_GAME TG_PATIENCE
#include "apps/common/app.h"
#include "apps/patience/cards.h"

enum { M_GAME = 129, M_EDIT = 130, M_CARDS = 131 };
enum { I_NEW = 1, I_AGAIN = 2, I_HINT = 4, I_FINISH = 5, I_ONE = 7, I_THREE = 8, I_SOUND = 10, I_SCORES = 11, I_QUIT = 13 };
enum { S_DEAL = 200, S_CARD, S_HOME, S_NO, S_WIN };
enum { W = 780, H = 590, BAR = 26, TOP = 14, LEFT = 30, GAP = 104, ROW2 = TOP + CH + 22 };

/* A card is 0 to 51, suit * 13 + rank - 1, plus UP when it faces up.
 * Piles: 0 the stock, 1 what is turned from it, 2-5 the suits' piles
 * ("home"), 6-12 the columns. */
enum { UP = 64, STOCK = 0, WASTE = 1, HOME = 2, COLS = 6, NPILES = 13 };
struct table {
    uint8_t card[NPILES][28];
    uint8_t n[NPILES];
    int16_t score, moves;
};
static struct table t, dealt, undo[400];
static int nundo;
static bool won, cheat;                 /* cheat: finishing by itself */
static uint32_t secs, sec_at;
static struct { int back, three, mute, played, won, best; } prefs = { 0, 0, 0, 0, 0, 0 };
static bool counted;                    /* this game is in "played" */

static int rank_of(int c) { return (c & 63) % 13 + 1; }
static int suit_of(int c) { return (c & 63) / 13; }
static bool red(int c) { return suit_of(c) == 1 || suit_of(c) == 2; }
static int top_of(int p) { return t.n[p] ? t.card[p][t.n[p] - 1] : -1; }

/* ---- where things are ---- */
static int pile_x(int p) { return p >= COLS ? LEFT + (p - COLS) * GAP : p < HOME ? LEFT + p * GAP : LEFT + (p + 1) * GAP; }
static int step_of(int p, int i)        /* how far below card i its neighbour is */
{
    int up = 0, down = 0;
    for (int k = 0; k < t.n[p]; k++)
        *(t.card[p][k] & UP ? &up : &down) += 1;
    int room = H - BAR - ROW2 - CH - 6 - down * 9;
    int s = up > 1 ? MIN(26, room / (up - 1)) : 26;
    return t.card[p][i] & UP ? s : 9;
}
static int shown_waste(void) { return MIN(prefs.three ? 3 : 1, (int)t.n[WASTE]); }

static void card_at(int p, int i, int *x, int *y)
{
    *x = pile_x(p);
    *y = p >= COLS ? ROW2 : TOP;
    if (p >= COLS)
        for (int k = 0; k < i; k++)
            *y += step_of(p, k);
    else if (p == WASTE)
        *x += MAX(0, i - (t.n[WASTE] - shown_waste())) * 20;
}

/* ---- drawing ---- */
static struct { int from, first, n, x, y, dx, dy; } held = { -1, 0, 0, 0, 0, 0, 0 };     /* cards in the air */
static uint8_t air[14];
static int hint_p = -1, hint_i, hint_to = -1, hint_ticks;
static uint32_t *felt;

static void draw_card(int c, int x, int y)
{
    if (c & UP)
        cv_blit(&sheet, (rank_of(c) - 1) * CW, suit_of(c) * CH, CW, CH, x, y, KEY);
    else
        cv_blit(&sheet, prefs.back * CW, 4 * CH, CW, CH, x, y, KEY);
}

static void card_shadow(int x, int y, int n, int grow)
{
    cv_begin();
    cv_round((x + grow) * 16, (y + grow + 1) * 16, CW * 16, (CH + (n - 1) * 26) * 16, 8 * 16);
    cv_fill_at(0x04140a, 0x04140a, 70, 0, 0);
}

static void place(int p)                /* an empty pile's outline */
{
    int x = pile_x(p), y = p >= COLS ? ROW2 : TOP;
    cv_begin();
    cv_round(x * 16, y * 16, CW * 16, CH * 16, 8 * 16);
    cv_fill_at(0x000000, 0x000000, 40, 0, 0);
    if (p >= HOME && p < COLS) {
        suit_path(p - HOME, (x + CW / 2) * 16, (y + CH / 2) * 16, 60, false);
        cv_fill_at(0xffffff, 0xffffff, 36, 0, 0);
    } else if (p == STOCK) {
        cv_begin();
        cv_ellipse((x + CW / 2) * 16, (y + CH / 2) * 16, 20 * 16, 20 * 16);
        cv_arc((x + CW / 2) * 16, (y + CH / 2) * 16, 14 * 16, 14 * 16, 0, 252);
        cv_hole();
        cv_fill_at(0xffffff, 0xffffff, 40, 0, 0);
    }
}

static void glow(int x, int y, int h)
{
    cv_begin();
    cv_round((x - 4) * 16, (y - 4) * 16, (CW + 8) * 16, (h + 8) * 16, 11 * 16);
    cv_fill_at(0xffe36a, 0xffc020, 220, 0, 0);
}

static void draw(void)
{
    if (!felt) {                        /* green cloth, darker to the edges; kept */
        static uint32_t cloth[(H - BAR) * W];
        for (int y = 0; y < H - BAR; y++)
            for (int x = 0; x < W; x++) {
                int dx = (x - W / 2) * 256 / W, dy = (y - H / 2) * 256 / H;
                int d = MIN((dx * dx + dy * dy) / 160, 256);
                uint32_t c = cv_mix(0x2f8a58, 0x14502e, d);
                cloth[y * W + x] = __builtin_bswap32(cv_mix(c, cv_rand(2) ? 0xffffff : 0, cv_rand(9)));
            }
        felt = cloth;
    }
    memcpy(cv_px, felt, sizeof(uint32_t) * (H - BAR) * W);
    for (int p = 0; p < NPILES; p++) {
        int n = t.n[p] - (held.from == p ? held.n : 0);
        if (hint_to == p && !n)
            glow(pile_x(p), p >= COLS ? ROW2 : TOP, CH);
        if (!n || p == STOCK)
            place(p);
        int from = p >= COLS ? 0 : p == WASTE ? MAX(0, n - 3) : MAX(0, n - 1);
        for (int i = from; i < n; i++) {
            int x, y;
            card_at(p, i, &x, &y);
            if (p == STOCK)
                for (int k = 0; k < MIN(3, n / 7); k++)
                    draw_card(t.card[p][i], x - 3 + k, y - 3 + k);
            if ((hint_p == p && hint_i == i) || (hint_to == p && i == n - 1))
                glow(x, y, hint_p == p ? CH + (n - 1 - i) * 26 : CH);
            else if (i == n - 1 || p >= COLS)
                card_shadow(x, y, 1, 1);
            draw_card(t.card[p][i], x, y);
        }
    }
    if (held.n) {
        card_shadow(held.x, held.y, held.n, 5);
        for (int i = 0; i < held.n; i++)
            draw_card(air[i], held.x, held.y + i * 26);
    }
    /* the bar */
    cv_rect(0, H - BAR, W, BAR, 0xeeeef5);
    cv_rect(0, H - BAR, W, 1, 0x55555c);
    cv_rect(0, H - BAR + 1, W, 1, 0xffffff);
    char s[96];
    cv_font(kFontSans, 12, 0);
    ksnprintf(s, sizeof s, "Score %d     Moves %d     Time %d:%02d", t.score, t.moves, (int)secs / 60, (int)secs % 60);
    cv_text(12, H - 9, s, 0x22222a);
    ksnprintf(s, sizeof s, "Won %d of %d", prefs.won, prefs.played);
    cv_text(W - 12 - cv_width(s), H - 9, s, 0x22222a);
}

/* ---- moving cards ---- */
static void redraw(void)
{
    app_dirty = true;
    app_present();
}

/* n cards from pile p to pile q, sliding, unless `quick`. */
static void slide(int p, int q, int n, int x0, int y0, bool quick)
{
    int x1, y1;
    for (int i = 0; i < n; i++)
        air[i] = t.card[p][t.n[p] - n + i];
    t.n[p] = (uint8_t)(t.n[p] - n);
    /* where it will lie */
    memcpy(t.card[q] + t.n[q], air, (size_t)n);
    t.n[q] = (uint8_t)(t.n[q] + n);
    card_at(q, t.n[q] - n, &x1, &y1);
    if (!quick) {
        held.from = q;
        held.n = n;
        int far = cv_sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)), steps = MIN(MAX(far / 45, 3), 9);
        for (int k = 1; k <= steps; k++) {
            uint32_t at = TickCount();
            held.x = x0 + (x1 - x0) * k / steps;
            held.y = y0 + (y1 - y0) * k / steps;
            redraw();
            while (TickCount() == at) {
                EventRecord e;
                EventAvail(0, &e);
            }
        }
    }
    held.from = -1;
    held.n = 0;
}

static void remember(void)
{
    if (nundo == (int)ARRAY_SIZE(undo)) {
        memmove(undo, undo + 1, sizeof undo - sizeof undo[0]);
        nundo--;
    }
    undo[nundo++] = t;
    hint_p = hint_to = -1;
    if (!counted) {
        counted = true;
        prefs.played++;
        trophy_if(prefs.played >= 100, 4);
    }
}

static bool fits(int c, int n, int q)   /* may n cards, the first c, go on pile q? */
{
    int on = top_of(q);
    if (q >= COLS)
        return on < 0 ? rank_of(c) == 13 : (on & UP) && red(on) != red(c) && rank_of(on) == rank_of(c) + 1;
    if (q >= HOME)
        return n == 1 && suit_of(c) == q - HOME && rank_of(c) == (on < 0 ? 1 : rank_of(on) + 1);
    return false;
}

static void turn_up(int p)              /* the card a move has uncovered */
{
    if (p >= COLS && t.n[p] && !(top_of(p) & UP)) {
        t.card[p][t.n[p] - 1] |= UP;
        t.score = (int16_t)(t.score + 5);
        app_sound(S_CARD);
    }
}

static void save(void)
{
    app_save("Patience Preferences", &prefs, sizeof prefs);
}

static void party(void);
static bool is_won(void) { return t.n[2] + t.n[3] + t.n[4] + t.n[5] == 52; }

static void move(int p, int q, int n, int x, int y, bool quick)
{
    if (!cheat)
        remember();
    slide(p, q, n, x, y, quick);
    t.moves++;
    if (q >= HOME && q < COLS) {
        t.score = (int16_t)(t.score + 10);
        app_sound(S_HOME);
    } else {
        if (p >= HOME && p < COLS)
            t.score = (int16_t)(t.score - 15);
        else if (p == WASTE)
            t.score = (int16_t)(t.score + 5);
        app_sound(S_CARD);
    }
    turn_up(p);
    app_dirty = true;
    if (!won && is_won()) {
        won = true;
        prefs.won++;
        if (!prefs.best || (int)secs < prefs.best)
            prefs.best = (int)secs;
        save();
        trophy_won(0), trophy_if(prefs.won >= 10, 1), trophy_if(secs < 180, 2), trophy_if(prefs.three, 3);
        best_score((int32_t)secs);
        party();
    }
}

static void deal_more(void)             /* the stock is clicked */
{
    if (!t.n[STOCK] && !t.n[WASTE])
        return;
    remember();
    if (!t.n[STOCK]) {
        while (t.n[WASTE])
            t.card[STOCK][t.n[STOCK]++] = t.card[WASTE][--t.n[WASTE]] & ~UP;
        t.score = (int16_t)MAX(0, t.score - (prefs.three ? 20 : 100));
        app_sound(S_DEAL);
    } else {
        for (int i = 0; i < (prefs.three ? 3 : 1) && t.n[STOCK]; i++) {
            t.card[STOCK][t.n[STOCK] - 1] |= UP;
            slide(STOCK, WASTE, 1, pile_x(STOCK), TOP, false);
        }
        app_sound(S_CARD);
    }
    t.moves++;
    app_dirty = true;
}

static void begin(void)
{
    nundo = 0;
    won = cheat = counted = false;
    secs = 0;
    sec_at = 0;
    hint_p = hint_to = -1;
    held.n = 0;
    held.from = -1;
    app_dirty = true;
}

static void new_game(void)
{
    uint8_t deck[52];
    for (int i = 0; i < 52; i++)
        deck[i] = (uint8_t)i;
    for (int i = 51; i > 0; i--) {
        int j = cv_rand(i + 1);
        uint8_t c = deck[i];
        deck[i] = deck[j];
        deck[j] = c;
    }
    memset(&t, 0, sizeof t);
    begin();
    memcpy(t.card[STOCK], deck, 52 - 28);
    t.n[STOCK] = 24;
    int k = 24;
    struct table whole = t;
    for (int c = 0; c < 7; c++)
        for (int i = 0; i <= c; i++)
            whole.card[COLS + c][whole.n[COLS + c]++] = (uint8_t)(deck[k++] | (i == c ? UP : 0));
    app_sound(S_DEAL);
    if (IsWindowCollapsed(app_win) || !FrontWindow()) {
        t = whole;
    } else {
        for (int row = 0; row < 7; row++)       /* dealt a row at a time */
            for (int c = row; c < 7; c++) {
                t.card[COLS + c][t.n[COLS + c]++] = whole.card[COLS + c][row];
                if (c % 2 == 0)
                    redraw();
            }
    }
    t = dealt = whole;
    app_dirty = true;
}

/* A move worth making: (p, i) onto q. */
static bool find_move(int *fp, int *fi, int *fq, bool home_only)
{
    for (int pass = 0; pass < 2; pass++)
        for (int p = NPILES - 1; p >= WASTE; p--) {
            if ((p >= HOME && p < COLS) || !t.n[p])
                continue;
            if (!pass) {                        /* first: can the top card go home? */
                for (int q = HOME; q < COLS; q++)
                    if ((top_of(p) & UP) && fits(top_of(p), 1, q)) {
                        *fp = p, *fi = t.n[p] - 1, *fq = q;
                        return true;
                    }
                continue;
            }
            if (home_only)
                continue;
            int i = t.n[p] - 1;
            if (p >= COLS)
                while (i > 0 && (t.card[p][i - 1] & UP))
                    i--;
            for (int q = COLS; q < NPILES; q++)
                if (q != p && fits(t.card[p][i], t.n[p] - i, q) && !(i == 0 && p >= COLS && !t.n[q])) {
                    *fp = p, *fi = i, *fq = q;
                    return true;
                }
        }
    return false;
}

static void send_home(void)             /* every card that can go */
{
    int p, i, q;
    if (won || !find_move(&p, &i, &q, true)) {
        app_sound(S_NO);
        return;
    }
    remember();
    cheat = true;
    while (!won && find_move(&p, &i, &q, true)) {
        int x, y;
        card_at(p, i, &x, &y);
        move(p, q, 1, x, y, false);
    }
    cheat = false;
}

static void hint(void)
{
    int p, i, q;
    if (find_move(&p, &i, &q, false)) {
        hint_p = p, hint_i = i, hint_to = q;
    } else if (t.n[STOCK] || t.n[WASTE]) {
        hint_p = STOCK, hint_i = t.n[STOCK] - 1, hint_to = t.n[STOCK] ? -1 : STOCK;
    } else {
        app_sound(S_NO);
        return;
    }
    hint_ticks = 24;
    app_dirty = true;
}

/* ---- a win: the cards whirl up in a spiral, each with its trail ---- */
static void party(void)
{
    draw();
    app_sound(S_WIN);
    for (int k = 0; k < 52 * 5 + 30; k++) {
        EventRecord e;
        uint32_t at = TickCount();
        if (GetNextEvent(mDownMask | keyDownMask, &e))
            break;
        cv_use(&app_canvas);
        for (int c = 0; c < 52; c++) {
            int age = k - c * 5;
            if (age < 0 || age > 34)
                continue;
            int suit = c % 4, x0 = pile_x(HOME + suit), y0 = TOP;
            int r = age * 11, a = age * 9 + suit * 64 + c * 5;
            int cx = x0 + (W / 2 - CW / 2 - x0) * MIN(age, 20) / 20, cy = y0 + (H / 2 - 30 - CH / 2 - y0) * MIN(age, 20) / 20;
            draw_card((suit * 13 + 12 - c / 4) | UP, cx + r * cv_cos(a) / 4096, cy + r * 3 / 4 * cv_sin(a) / 4096);
        }
        char s[64];
        cv_box(W / 2 - 170, H / 2 - 46, 340, 74, 14, 0xfffaea, 0xf0e2bc);
        cv_font(kFontSans, 24, bold);
        cv_centre(W / 2, H / 2 - 14, "Well played!", 0x2a6a40);
        cv_font(kFontSans, 12, 0);
        ksnprintf(s, sizeof s, "%d:%02d, %d moves, score %d", (int)secs / 60, (int)secs % 60, t.moves, t.score);
        cv_centre(W / 2, H / 2 + 12, s, 0x40382a);
        app_dirty = false;
        app_present();
        while (TickCount() - at < 2)
            EventAvail(0, &e);
    }
    app_dirty = false;                  /* left as it is until the next game */
}

/* ---- the mouse ---- */
static int hit(int x, int y, int *card)
{
    for (int p = 0; p < NPILES; p++)
        for (int i = t.n[p] - 1; i >= -1; i--) {
            int cx = pile_x(p), cy = p >= COLS ? ROW2 : TOP;
            if (i >= 0)
                card_at(p, i, &cx, &cy);
            if (x >= cx && x < cx + CW && y >= cy && y < cy + CH) {
                *card = i;
                return p;
            }
            if (i >= 0 && p < COLS && p != WASTE)
                break;
        }
    return -1;
}

static void press(int x, int y, int clicks, int mods)
{
    int i, p = hit(x, y, &i);
    (void)mods;
    hint_p = hint_to = -1;
    app_dirty = true;
    if (won) {
        new_game();
        return;
    }
    if (p < 0)
        return;
    if (p == STOCK) {
        deal_more();
        return;
    }
    if (i < 0 || !(t.card[p][i] & UP) || (p == WASTE && i != t.n[p] - 1))
        return;
    if (clicks >= 2 && i == t.n[p] - 1 && !(p >= HOME && p < COLS))
        for (int q = HOME; q < COLS; q++)
            if (fits(t.card[p][i], 1, q)) {
                int cx, cy;
                card_at(p, i, &cx, &cy);
                move(p, q, 1, cx, cy, false);
                return;
            }
    int cx, cy;
    card_at(p, i, &cx, &cy);
    held.from = p;
    held.first = i;
    held.n = t.n[p] - i;
    held.x = cx;
    held.y = cy;
    held.dx = x - cx;
    held.dy = y - cy;
    memcpy(air, t.card[p] + i, (size_t)held.n);
}

static void drag(int x, int y)
{
    if (!held.n)
        return;
    held.x = x - held.dx;
    held.y = y - held.dy;
    app_dirty = true;
}

static void release(int x, int y)
{
    (void)x, (void)y;
    if (!held.n)
        return;
    int p = held.from, n = held.n, best = -1, most = 0;
    for (int q = HOME; q < NPILES; q++) {           /* the pile it covers most of, of those that take it */
        int qx = pile_x(q), qy = TOP;
        if (q == p || !fits(air[0], n, q))
            continue;
        if (q >= COLS && t.n[q])
            card_at(q, t.n[q] - 1, &qx, &qy);
        else if (q >= COLS)
            qy = ROW2;
        int ox = CW - ABS(held.x - qx), oy = CH - ABS(held.y - qy);
        if (ox > 0 && oy > 0 && ox * oy > most) {
            most = ox * oy;
            best = q;
        }
    }
    if (best >= 0) {
        move(p, best, n, held.x, held.y, false);
        return;
    }
    int hx, hy, sx = held.x, sy = held.y;           /* back where it came from */
    card_at(p, held.first, &hx, &hy);
    if (ABS(sx - hx) + ABS(sy - hy) > 6)
        for (int k = 1; k <= 5; k++) {
            held.x = sx + (hx - sx) * k / 5;
            held.y = sy + (hy - sy) * k / 5;
            redraw();
        }
    held.n = 0;
    held.from = -1;
    app_dirty = true;
}

/* ---- the rest ---- */
static void tick(void)
{
    if (hint_ticks && !--hint_ticks) {
        hint_p = hint_to = -1;
        app_dirty = true;
    }
    if (won || !counted)
        return;
    if (!sec_at)
        sec_at = TickCount();
    if (TickCount() - sec_at >= 60) {
        sec_at = TickCount();
        secs++;
        if (!held.n)
            app_dirty = true;
    }
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), c = GetMenuHandle(M_CARDS), e = GetMenuHandle(M_EDIT);
    CheckItem(g, I_ONE, !prefs.three);
    CheckItem(g, I_THREE, prefs.three);
    CheckItem(g, I_SOUND, !prefs.mute);
    for (int i = 0; i < NBACKS; i++)
        CheckItem(c, (int16_t)(i + 1), i == prefs.back);
    if (nundo && !won)
        EnableItem(e, 1);
    else
        DisableItem(e, 1);
}

static void command(int menu, int item)
{
    if (menu == M_CARDS) {
        prefs.back = item - 1;
        save();
    } else if (menu == M_EDIT && item == 1 && nundo && !won) {
        int16_t moves = t.moves;
        t = undo[--nundo];
        t.moves = (int16_t)(moves + 1);
        app_sound(S_CARD);
    } else if (menu == M_GAME) {
        switch (item) {
        case I_NEW:   new_game(); break;
        case I_AGAIN: t = dealt; begin(); break;
        case I_HINT:  hint(); break;
        case I_FINISH: send_home(); return;
        case I_ONE:
        case I_THREE:
            prefs.three = item == I_THREE;
            save();
            new_game();
            break;
        case I_SOUND:
            prefs.mute = app_mute = !prefs.mute;
            save();
            break;
        case I_SCORES: {
            char s[120];
            uint8_t p[121];
            if (prefs.best)
                ksnprintf(s, sizeof s, "You have won %d of %d games. The quickest took %d:%02d.", prefs.won, prefs.played,
                          prefs.best / 60, prefs.best % 60);
            else
                ksnprintf(s, sizeof s, "You have played %d game%s, with a win still to come.", prefs.played, prefs.played == 1 ? "" : "s");
            ParamText(nf_pstr(p, s), NULL, NULL, NULL);
            NoteAlert(129, NULL);
            break;
        }
        case I_QUIT: app_quit = true; break;
        }
    }
    app_dirty = true;
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (won)
        new_game();
    else if (ch == ' ')
        deal_more();
    else if (ch == 'h' || ch == '?')
        hint();
}

static bool closing(void)
{
    save();
    return true;
}

static void start(void)
{
    if (app_load("Patience Preferences", &prefs, sizeof prefs) != sizeof prefs || prefs.back < 0 || prefs.back >= NBACKS) {
        memset(&prefs, 0, sizeof prefs);
    }
    app_mute = prefs.mute;
    if (!cards_make())
        app_quit = true;
    cv_use(&app_canvas);
    ShowWindow(app_win);
    if (!app_quit)
        new_game();
}

int main(void)
{
    static struct app a = { "Patience", FOUR_CC('N', 'f', 'P', 't'), W, H, 5, false, start, tick, draw,
                            press, drag, release, key, menus, command, NULL, closing };
    return app_run(&a);
}
