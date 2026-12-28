#pragma once
/* Quiz Night's pictures (original; 2.0: a small screen of 384 x 240 dots, as
 * the sixteen bit computers had it). art.py paints the pub, the regulars and
 * the board; this puts them where they go, and says what can be clicked. */
enum { Z = 2, W = SW * Z, H = SH * Z };                 /* the window; everything below is in the small screen's dots */
enum { BX = 6, BY = 16, CELL = 24, MX = BX + CELL, MY = BY + CELL, MW = 8 * CELL, MH = 5 * CELL, PX = 256, PW = 124 };
enum { S_START = 1, S_GO_ON, S_LENGTH, S_TIME, S_DIE, S_NEXT, S_HOME, S_AGAIN, S_WAY = 10, S_OPTION = 20, S_CAT = 30, S_NAME = 40, S_KIND = 50, S_GUEST = 60 };
enum { G_IDLE, G_BLINK, G_THINK, G_CHEER, G_SAD, POSES };
enum { INK = 0x1a1024, GOLD = 0xffe080, PAPER = 0xfff8e8 };
static struct { int id, x, y, w, h; } spots[40];        /* what can be clicked, as drawn last */
static int nspots, hover;
static uint32_t now;
static const uint32_t cat_c[CATS] = { 0x3c8ce0, 0xd8942a, 0x3cb468, 0xd84c9c, 0x8c60dc, 0xe86038 };
static const uint32_t who_c[PEOPLE] = { 0xd83c38, 0x3c78e0, 0x38ac58, 0xf0b428 };
static const char *const kind_name[KINDS] = { "Nobody", "Person", "Easy bot", "Clever bot", "Genius bot" };
static const char *const short_name[CATS] = { "World", "Long Ago", "Science", "Screen", "Words", "Sport" };
static const char buzzer[PEOPLE] = { 'Q', 'P', 'Z', 'M' };

static void spot(int id, int x, int y, int w, int h)
{
    if (nspots < (int)ARRAY_SIZE(spots))
        spots[nspots].id = id, spots[nspots].x = x, spots[nspots].y = y, spots[nspots].w = w, spots[nspots++].h = h;
}
static int spot_at(int x, int y)
{
    for (int i = nspots - 1; i >= 0; i--)
        if (x >= spots[i].x && y >= spots[i].y && x < spots[i].x + spots[i].w && y < spots[i].y + spots[i].h)
            return spots[i].id;
    return 0;
}

/* ---- small drawings ---- */
static void twice(int i, int x, int y)                  /* a picture at double size */
{
    struct pic p = pic_of(i);
    for (int r = 0; r < p.h * 2; r++)
        for (int c = 0; c < p.w * 2; c++) {
            int v = p.px[(r >> 1) * p.w + (c >> 1)];
            if (v)
                dot(x + c, y + r, sm32(p.pal + 4 * v));
        }
}
static void big_word(int x, int y, const char *s, uint32_t c)   /* letters at double size, in the middle of x, with a shadow */
{
    x -= words_wide(s);
    for (; *s; s++) {
        if (*s < 32 || *s > 126)
            continue;
        struct pic p = pic_of(P_FONT + *s - 32);
        for (int pass = 0; pass < 2; pass++)
            for (int r = 0; r < p.h * 2; r++)
                for (int q = 0; q < p.w * 2; q++)
                    if (p.px[(r >> 1) * p.w + (q >> 1)]) {
                        if (pass)
                            dot(x + q, y + r, mixed(0xffffff, c, MIN(r * 13, 256)));
                        else
                            box(x + q - 1, y + r - 1, 4, 5, INK, 256);
                    }
        x += p.w * 2;
    }
}
static void plate(int x, int y, int w, int h, uint32_t c)       /* a raised piece with its corners off */
{
    box(x + 1, y, w - 2, h, INK, 256), box(x, y + 1, w, h - 2, INK, 256);
    box(x + 1, y + 1, w - 2, h - 2, c, 256);
    box(x + 2, y + 1, w - 4, 1, mixed(c, 0xffffff, 130), 256), box(x + 1, y + 2, 1, h - 4, mixed(c, 0xffffff, 80), 256);
    box(x + 2, y + h - 3, w - 4, 2, mixed(c, INK, 100), 256), box(x + w - 2, y + 2, 1, h - 4, mixed(c, INK, 80), 256);
}
static void slate(int x, int y, int w, int h, uint32_t c, int see)      /* a panel with a gold line, for words */
{
    box(x + 1, y, w - 2, h, INK, 256), box(x, y + 1, w, h - 2, INK, 256);
    (void)see;
    for (int r = 2; r < h - 2; r++)
        box(x + 2, y + r, w - 4, 1, mixed(mixed(c, 0xffffff, 24), INK, r * 110 / h / 14 * 14), 256);
    box(x + 2, y + 1, w - 4, 1, 0xffe090, 256), box(x + 1, y + 2, 1, h - 4, 0xe0a840, 256);
    box(x + 2, y + h - 2, w - 4, 1, 0xa06820, 256), box(x + w - 2, y + 2, 1, h - 4, 0xc08830, 256);
}
static void button(int id, int x, int y, int w, int h, const char *s, uint32_t c)
{
    bool on = hover == id;
    plate(x, y, w, h, on ? mixed(c, 0xffffff, 70) : c);
    write_mid(x + w / 2, y + (h - 14) / 2 + 1, s, on ? 0xfff0a0 : 0xffffff);
    spot(id, x, y, w, h);
}
/* Edwin, from the desktop's own pictures. */
static void draw_edwin(int pose, int x, int y)
{
    int cx = 0, cy = 0;
    for (const char *p = edwin[pose]; *p; p++) {
        if (*p == '|') {
            cx = 0, cy++;
            continue;
        }
        char c = *p;
        int n = 0;
        while (p[1] >= '0' && p[1] <= '9')
            n = n * 10 + *++p - '0';
        n = MAX(n, 1);
        if (c != '.')
            box(x + cx, y + cy, n, 1, edwin_colour(c) & 0xffffff, 256);
        cx += n;
    }
}
static int breathing(int who) { return (now / 6 + (uint32_t)who * 11) % 34 == 0 ? G_BLINK : G_IDLE; }
static void confetti(int x0, int y0, int w, int h)
{
    for (int i = 0; i < 60; i++) {
        int x = x0 + (i * 137) % w, y = y0 + (int)(((uint32_t)(i * 89) + now * (2 + (uint32_t)(i & 1)) / 3) % (uint32_t)h);
        box(x + cv_sin(((int)now * 2 + i * 40) & 255) / 900, y, 3, (now / 8 + (uint32_t)i) & 1 ? 2 : 3, i % 3 ? cat_c[i % CATS] : GOLD, 256);
    }
}
static void badges(int who, int x, int y)
{
    for (int c = 0; c < CATS; c++)
        blit(P_BADGE + c + (gm.who[who].badges >> c & 1 ? CATS : 0), x + c * 12, y, false, 0, 0);
}

/* ---- the board ---- */
static void square(int i, int *x, int *y)
{
    int c = i < 10 ? i : i < 15 ? 9 : i < 25 ? 24 - i : 0, r = i < 10 ? 0 : i < 15 ? i - 9 : i < 25 ? 6 : 30 - i;
    *x = BX + c * CELL, *y = BY + r * CELL;
}
/* The way whose square is further left, for the Left key and the left button: along the bottom that's clockwise. */
static int left_way(void)
{
    int x[2], y[2];
    for (int w = 0; w < 2; w++)
        square(go_to(me()->at, w, gm.die), &x[w], &y[w]);
    return x[0] != x[1] ? x[1] < x[0] : y[1] > y[0];
}
static void draw_people(void)
{
    for (int i = 0; i < PEOPLE; i++) {
        const struct guest *g = &gm.who[i];
        int y = 5 + i * 58;
        if (!g->kind) {
            if (i == PEOPLE - 1)                        /* Edwin has the empty chair */
                blit(P_STOOL, PX + 32, y + 10, false, 0, 0), draw_edwin(now / 20 % 12 == 5 ? E_BLINK : E_SIT, PX + 30, y);
            continue;
        }
        bool on = gm.turn == i;
        int bob = on && (gm.phase == P_ROLL || gm.phase == P_CHOOSE) && now / 24 & 1;
        plate(PX, y, PW, 56, on ? mixed(who_c[i], 0xffffff, 40) : mixed(who_c[i], 0x30202c, 150));
        box(PX + 3, y + 3, 42, 49, INK, 256);
        for (int r = 0; r < 47; r++)
            box(PX + 4, y + 4 + r, 40, 1, mixed(0x6c5078, 0x342440, r * 5 / 8 * 8), 256);
        clip(PX + 4, y + 4, 40, 47);
        blit(P_GUEST + i * POSES + (gm.phase == P_CHOOSE && on ? G_THINK : gm.phase == P_NOTE && on && gm.after != A_NEXT ? G_CHEER : breathing(i)), PX - 4, y + 3 - bob, false, 0, 0);
        clip(0, 0, SW, SH);
        clip(PX, y, PW - 2, 56);
        write_at(PX + 48, y + 4, g->name, on ? 0xffffff : 0xe8dce0);
        clip(0, 0, SW, SH);
        char t[48];
        if (g->miss)
            ksnprintf(t, sizeof t, "Misses a go");
        else if (g->asked)
            ksnprintf(t, sizeof t, "%d of %d", g->right, g->asked);
        else
            ksnprintf(t, sizeof t, "%s", person(i) ? "Ready" : kind_name[g->kind]);
        write_at(PX + 48, y + 20, t, on ? GOLD : 0xc0acb8);
        if (g->nudge)
            blit(P_PAW, PX + PW - 19, y + 18, false, 0, 0);
        badges(i, PX + 48, y + 38);
    }
}
static void draw_pawns(void)
{
    static const int8_t off[PEOPLE][2] = { { -2, -6 }, { 9, -6 }, { -2, 3 }, { 9, 3 } };
    int x, y;
    if (gm.phase == P_CHOOSE)
        for (int w = 0; w < 2; w++) {
            int to = go_to(me()->at, w, gm.die), t = (int)(now / 6 & 3);
            uint32_t c = t & 1 ? 0xffffff : GOLD;
            square(to, &x, &y);
            for (int k = 0; k < 2; k++)
                box(x - 1 + k, y - 1 + k, 26 - 2 * k, 1, c, 256), box(x - 1 + k, y + 24 - k, 26 - 2 * k, 1, c, 256), box(x - 1 + k, y - 1 + k, 1, 26 - 2 * k, c, 256), box(x + 24 - k, y - 1 + k, 1, 26 - 2 * k, c, 256);
            if (person(gm.turn))
                spot(S_WAY + w, x, y, CELL, CELL);
        }
    for (int k = 0; k < PEOPLE; k++) {
        if (!gm.who[k].kind)
            continue;
        square(gm.who[k].at, &x, &y);
        bool moves = k == gm.turn && gm.phase == P_MOVE;
        int hop = moves ? MAX(0, 6 - (int)(now - gm.since)) : 0;
        box(x + off[k][0] + 3, y + off[k][1] + 19, 11, 3, INK, 120);
        blit(P_PAWN + k * 2 + (hop > 0), x + off[k][0], y + off[k][1] - hop, gm.way == 0 && moves, 0, 0);
    }
}
static void draw_middle(void)
{
    char t[96];
    int cx = MX + MW / 2;
    switch (gm.phase) {
    case P_PICK:
        ksnprintf(t, sizeof t, person(gm.turn) ? "%s, take your pick!" : "%s is choosing...", me()->name);
        write_mid(cx, MY + 6, t, GOLD);
        for (int c = 0; c < CATS; c++) {
            int x = MX + 5 + c % 3 * 62, y = MY + 25 + c / 3 * 46;
            bool on = hover == S_CAT + c;
            plate(x, y, 58, 42, on ? mixed(cat_c[c], 0xffffff, 70) : cat_c[c]);
            blit(P_ICON + c, x + 21, y + 5, false, 0, 0);
            write_mid(x + 29, y + 24, short_name[c], 0xffffff);
            if (me()->badges >> c & 1)
                blit(P_BADGE + CATS + c, x + 43, y + 3, false, 0, 0);
            if (person(gm.turn))
                spot(S_CAT + c, x, y, 58, 42);
        }
        return;
    case P_NOTE: {
        int lines = paragraph(0, 0, 176, gm.note, 0, true, false);
        draw_edwin(gm.after == A_NEXT ? E_SIT : E_HAPPY, cx - 32, MY + 4);
        paragraph(cx - 88, MY + 74 - lines * 6, 176, gm.note, PAPER, true, true);
        button(S_NEXT, cx - 30, MY + 97, 60, 19, "Go On", 0x3c9858);
        return;
    }
    default: {
        int hop = gm.phase == P_ROLLING ? ABS(cv_sin((int)(now - gm.since) * 9 & 255)) / 150 : 0;
        big_word(cx, MY + 6, me()->name, mixed(who_c[gm.turn], GOLD, 90));
        box(cx - 18 + hop / 5, MY + 84, 40 - hop * 2 / 5, 5, INK, 110);
        if (gm.phase == P_ROLLING)
            blit(P_TUMBLE + (int)(now / 4 & 3), cx - 22, MY + 45 - hop, false, 0, 0);
        else
            blit(P_DIE + MAX((int)gm.die, 1) - 1, cx - 22, MY + 45 - (gm.phase == P_ROLL && now / 24 & 1), false, 0, 0);
        if (gm.phase == P_ROLL)
            draw_edwin(now / 20 % 14 == 5 ? E_BLINK : E_SIT, MX + MW - 62, MY + MH - 45);
        if (gm.phase == P_ROLL && person(gm.turn))
            spot(S_DIE, cx - 26, MY + 38, 54, 54);
    }
    }
}
static void draw_hint(void)                             /* the slate under the board */
{
    char t[96];
    int cx = 125;
    bool mine = person(gm.turn);
    if (gm.phase == P_CHOOSE && mine) {
        slate(1, 192, 248, 45, 0x34305c, 256);
        write_mid(cx, 196, "Which way? Left or Right?", GOLD);
        for (int side = 0; side < 2; side++) {
            int w = left_way() ^ side, to = board[go_to(me()->at, w, gm.die)];
            static const char *const other[4] = { "Start", "Choose", "All play", "Edwin" };
            ksnprintf(t, sizeof t, side ? "%s >" : "< %s", to < CATS ? cat_name[to] : other[to - CATS]);
            button(S_WAY + w, side ? 126 : 6, 212, 118, 19, t, to < CATS ? cat_c[to] : 0x9a7040);
        }
        return;
    }
    slate(1, 196, 212, 38, 0x34305c, 256);
    blit(P_PINT, 219, 195, false, 0, 0);
    ksnprintf(t, sizeof t, gm.phase == P_ROLL ? mine ? "Click the die, or press Space, to roll it!" : "%s is about to roll..." : gm.phase == P_ROLLING ? "Round and round it goes..." : gm.phase == P_CHOOSE ? "%s is choosing a way to go..."
              : gm.phase == P_MOVE ? "Off goes %s!" : gm.phase == P_PICK ? mine ? "Any sort you like, and its badge if you're right." : "%s is thinking it over..." : gm.need == 6 ? "Six badges and one last question win." : "Any four badges and one last question win.", me()->name);
    int lines = paragraph(0, 0, 200, t, 0, true, false);
    paragraph(7, lines > 1 ? 202 : 208, 200, t, PAPER, true, true);
}

/* ---- a question: everybody at their desks ---- */
static void draw_question(void)
{
    const struct question *q = &quest[gm.cat][gm.q];
    char t[80];
    bool show = gm.phase == P_SHOW, all = gm.mode == M_ALL;
    int who = answering();
    uint32_t c = cat_c[gm.cat];
    plate(8, 5, 368, 20, c);
    blit(P_ICON + gm.cat, 14, 6, false, 0, 0);
    write_at(36, 8, cat_name[gm.cat], 0xffffff);
    ksnprintf(t, sizeof t, all ? "For everybody!" : gm.mode == M_LAST ? "%s: to win!" : "%s", me()->name);
    write_at(368 - words_wide(t), 8, t, GOLD);
    slate(8, 28, 368, 38, 0x34305c, 256);
    int lines = paragraph(0, 0, 344, q->ask, 0, true, false);
    paragraph(20, lines > 1 ? 34 : 40, 344, q->ask, PAPER, true, true);
    for (int i = 0; i < 4; i++) {
        int x = 8 + (i & 1) * 186, y = 70 + (i >> 1) * 24, a = gm.order[i];
        bool gone = gm.gone >> i & 1 && !(show && gm.said == i), can = !show && !gone && (who >= 0 ? person(who) : people() == 1), flash = show && !a && now / 10 & 1;
        uint32_t face = show && !a ? flash ? 0x78e080 : 0x3cb054 : show && gm.said == i ? 0xc83838 : gone || show ? 0x4c4058 : can && hover == S_OPTION + i ? 0x6c78d8 : 0x4450a8;
        plate(x, y, 182, 21, face);
        box(x + 3, y + 3, 15, 15, gone || (show && a && gm.said != i) ? 0x6c6078 : c, 256);
        ksnprintf(t, sizeof t, "%d", i + 1);
        write_mid(x + 11, y + 4, t, 0xffffff);
        write_at(x + 22, y + 4, q->say[a], (gone || (show && a && gm.said != i)) ? 0x9488a0 : 0xffffff);
        if (can)
            spot(S_OPTION + i, x, y, 182, 21);
    }
    /* the regulars */
    for (int i = 0; i < PEOPLE; i++) {
        const struct guest *g = &gm.who[i];
        int x = 6 + i * 94;
        bool on = who == i, buzz = all && person(i), out = gm.out >> i & 1;
        uint32_t w = g->kind ? who_c[i] : 0x6c5058;
        if (g->kind) {
            int pose = show ? on && gm.said >= 0 && !gm.order[gm.said] ? G_CHEER : on || out ? G_SAD : breathing(i) : out ? G_SAD : on || (all && who < 0) ? G_THINK : breathing(i);
            if (on)
                glow(x + 45, 172, 42, 0xffd880, 150);
            blit(P_GUEST + i * POSES + pose, x + 17, 150 - (pose == G_CHEER && now / 10 & 1) * 2, false, 0, 0);
        } else {
            draw_edwin(show && gm.said >= 0 && !gm.order[gm.said] ? E_HAPPY : now / 20 % 12 == 5 ? E_BLINK : E_SIT, x + 13, 161);
        }
        plate(x, 202, 90, 40, on ? mixed(w, 0xffffff, 60) : w);
        box(x + 1, 204, 88, 2, mixed(w, 0xffffff, 120), 256);
        clip(x + 2, 200, 86, 40);
        write_mid(x + 45, 208, g->kind ? g->name : "Edwin", 0xffffff);
        clip(0, 0, SW, SH);
        if (g->kind)
            badges(i, x + 9, 224);
        if (buzz) {                                     /* the buzzer, with its letter */
            int down = on ? 2 : 0;
            box(x + 3, 197, 20, 6, INK, 256), box(x + 4, 198, 18, 4, 0x8890a8, 256);
            box(x + 4, 184 + down, 18, 14, INK, 256), box(x + 5, 185 + down, 16, 12, out ? 0x604858 : on ? 0xff7860 : 0xe03838, 256);
            box(x + 6, 185 + down, 13, 1, out ? 0x8c7484 : 0xffb0a0, 256);
            t[0] = buzzer[i], t[1] = 0;
            write_mid(x + 13, 185 + down, t, 0xffffff);
            spot(S_GUEST + i, x, 150, 90, 90);
        }
    }
    if (show) {
        slate(8, 120, 298, 22, 0x34305c, 256);
        write_mid(157, 124, gm.note, GOLD);
        if (words_wide(gm.note) > 290) {
            slate(8, 119, 298, 33, 0x34305c, 256);
            paragraph(14, 123, 286, gm.note, GOLD, true, true);
        }
        button(S_NEXT, 312, 120, 64, 22, "Go On", 0x3c9858);
        return;
    }
    if (all && who < 0)
        ksnprintf(t, sizeof t, people() == 1 ? "Be quick: press the number of your answer!" : people() ? "Press your own buzzer first!" : "Who will be first?");
    else if (person(who))
        ksnprintf(t, sizeof t, "%s: click an answer, or press 1 to 4.", gm.who[who].name);
    else
        ksnprintf(t, sizeof t, "%s is thinking...", gm.who[who].name);
    write_mid(SW / 2, 118, t, PAPER);
    if (gm.until && !(gm.slow && gm.buzzed < 0 && all)) {
        int left = MAX(0, (int)(gm.until - now)), w = MIN(left * 364 / (30 * 60), 364);
        bool late = left < 300;
        box(8, 134, 368, 9, INK, 256);
        for (int k = 0; k * 7 < w; k++)
            box(10 + k * 7, 136, 6, 5, late ? now / 10 & 1 ? 0xff9070 : 0xe04030 : mixed(0xf0a828, 0x60d070, k * 5), 256), box(10 + k * 7, 136, 6, 1, 0xfff0c0, 150);
    }
}
static void draw_won(void)
{
    char t[64];
    int w = MAX(gm.winner, 0);
    big_word(SW / 2, 40, "The winner!", GOLD);
    glow(SW / 2, 140, 90, 0xffd870, 170);
    twice(P_GUEST + w * POSES + G_CHEER, SW / 2 - 56, 82 - (now / 12 & 1) * 3);
    int at = 0;
    for (int i = 0; i < PEOPLE; i++)
        if (i != w && gm.who[i].kind) {
            static const int xs[3] = { 28, 300, 84 };
            blit(P_GUEST + i * POSES + (now / 60 % 3 == (uint32_t)at ? G_CHEER : breathing(i)), xs[at], 142, false, 0, 0);
            at++;
        }
    draw_edwin(E_HAPPY + (int)(now / 14 & 1), 252, 154);
    box(0, 196, SW, 44, 0x3c1c18, 256), box(0, 196, SW, 3, 0xd0905a, 256), box(0, 199, SW, 2, INK, 256);
    confetti(0, 0, SW, 196);
    ksnprintf(t, sizeof t, "%s wins Quiz Night!", gm.who[w].name);
    slate(SW / 2 - 90, 188, 180, 22, 0x34305c, 256);
    write_mid(SW / 2, 192, t, 0xffffff);
    button(S_AGAIN, 74, 214, 112, 20, "Play Again", 0x3c9858);
    button(S_HOME, 198, 214, 112, 20, "Change Players", 0x3c68c0);
}

/* ---- the opening screen ---- */
static int editing = -1;                                /* whose name */
static bool can_go_on;
static uint8_t opt_need = 6, opt_slow;
static void draw_title(void)
{
    blit(P_PUB, 0, 0, false, 0, 0);
    blit(P_LOGO, 27, 14, false, 0, 0);
    for (int i = 0; i < PEOPLE; i++) {
        struct guest *g = &gm.who[i];
        int x = 6 + i * 94;
        uint32_t c = g->kind ? who_c[i] : 0x6c5058;
        if (g->kind)
            blit(P_GUEST + i * POSES + (hover == S_KIND + i || hover == S_NAME + i ? G_CHEER : breathing(i)), x + 17, 74, false, 0, 0);
        else
            blit(P_STOOL, x + 17, 74, false, 0, 0);
        plate(x, 128, 90, 46, c);
        if (g->kind) {
            bool on = editing == i;
            box(x + 4, 132, 82, 17, on ? GOLD : mixed(c, INK, 140), 256);
            box(x + 5, 133, 80, 15, on ? 0x3c3468 : mixed(c, INK, 190), 256);
            clip(x + 5, 130, 80, 20);
            int wide = words_wide(g->name), at = wide > 74 ? x + 82 - wide : x + 45 - wide / 2;
            write_at(at, 133, g->name, 0xffffff);
            if (on && now / 30 & 1)
                box(at + wide + 1, 134, 1, 12, GOLD, 256);
            clip(0, 0, SW, SH);
            spot(S_NAME + i, x + 4, 131, 82, 19);
        } else {
            write_mid(x + 45, 133, "Empty chair", 0xb8a0a8);
        }
        button(S_KIND + i, x + 4, 152, 82, 18, kind_name[g->kind], g->kind ? mixed(c, INK, 60) : 0x54404c);
    }
    button(S_LENGTH, 6, 179, 184, 19, opt_need == 6 ? "Full game: all six badges" : "Short game: any four badges", 0x7850c0);
    button(S_TIME, 194, 179, 184, 19, opt_slow ? "Answer: as long as you like" : "Answer: in half a minute", 0x7850c0);
    int n = 0;
    for (int i = 0; i < PEOPLE; i++)
        n += gm.who[i].kind != K_NONE;
    if (n < 2)
        write_mid(SW / 2, 205, "It takes two: fill another chair.", 0xff9880);
    else if (can_go_on)
        button(S_START, 54, 202, 124, 21, "New Game", 0x3c9858), button(S_GO_ON, 186, 202, 144, 21, "Go On with the Last", 0x3c68c0);
    else
        button(S_START, 130, 202, 124, 21, "Start", 0x3c9858);
    write_mid(SW / 2, 225, "Buzzers: Q, P, Z and M. Click a name to change it.", 0xe8d0b0);
}
