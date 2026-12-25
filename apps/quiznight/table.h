#pragma once
/* Quiz Night's pictures (original): a table in a pub, the board on it, the
 * question in the middle and everybody down the side. */
enum { W = 960, H = 568, BX = 14, BY = 48, CELL = 66, MX = BX + CELL, MY = BY + CELL, MW = 8 * CELL, MH = 5 * CELL, SX = 690, SW = 256 };
enum { S_START = 1, S_GO_ON, S_LENGTH, S_TIME, S_DIE, S_NEXT, S_HOME, S_AGAIN, S_WAY = 10, S_OPTION = 20, S_CAT = 30, S_NAME = 40, S_KIND = 50, S_GUEST = 60 };
enum { FACE = 240 };                                    /* Ninefold Rounded */
static struct { int id, x, y, w, h; } spots[40];        /* what can be clicked, as drawn last */
static int nspots, hover;
static uint32_t now;
static const uint32_t cat_c[CATS] = { 0x2f7fd0, 0xc98a1e, 0x2f9a58, 0xc2408f, 0x7a52c4, 0xd9532f };
static const uint32_t who_c[PEOPLE] = { 0xe0403c, 0x3074e0, 0x2da45a, 0xf0b020 };
static const char *const kind_name[KINDS] = { "Nobody", "Person", "Computer: easy", "Computer: clever", "Computer: genius" };
static const char buzzer[PEOPLE] = { 'Q', 'P', 'Z', 'M' };
static struct canvas back;
static int back_has;                                    /* 1: the bare table, 2: the board on it */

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
/* Words in lines no wider than w, in the middle of x; returns the last line's y. */
static int words(int x, int y, int w, int lead, const char *s, uint32_t c)
{
    char line[160];
    int n = 0, cut = 0;
    for (;; s++) {
        bool end = !*s;
        if (*s == ' ' || end) {
            line[n] = 0;
            if (cut && cv_width(line) > w) {
                char rest[160];
                ksnprintf(rest, sizeof rest, "%s", line + cut + 1);
                line[cut] = 0;
                cv_centre(x, y, line, c);
                y += lead;
                ksnprintf(line, sizeof line, "%s", rest);
                n = (int)strlen(line);
            }
            cut = n;
        }
        if (end)
            break;
        if (n < (int)sizeof line - 2)
            line[n++] = *s;
    }
    line[n] = 0;
    cv_centre(x, y, line, c);
    return y;
}

/* ---- small drawings ---- */
static void frame(int x, int y, int w, int h, int r, int t, uint32_t c0, uint32_t c1)      /* a rounded line t thick, inside the edge */
{
    cv_begin(), cv_round(x * 16, y * 16, w * 16, h * 16, r * 16);
    int x0 = (x + r) * 16, x1 = (x + w - r) * 16, y0 = (y + r) * 16, y1 = (y + h - r) * 16, q = (r - t) * 16;
    cv_arc(x1, y0, q, q, -64, 0), cv_arc(x1, y1, q, q, 0, 64), cv_arc(x0, y1, q, q, 64, 128), cv_arc(x0, y0, q, q, 128, 192);
    cv_hole(), cv_fill(c0, c1);
}
static void blob(int x, int y, int rx, int ry, uint32_t c) { cv_begin(), cv_ellipse(x * 16 + 8, y * 16 + 8, rx * 16, ry * 16), cv_fill(c, c); }
static void cat_mark(int cat, int x, int y, int r, uint32_t c, uint32_t under)
{
    int w = MAX(r * 3, 24);
    switch (cat) {
    case 0:                                             /* a globe */
        cv_disc(x, y, r, c, c), cv_disc(x, y, r - r / 6 - 1, under, under);
        cv_begin(), cv_ellipse(x * 16 + 8, y * 16 + 8, r * 8, r * 15), cv_arc(x * 16 + 8, y * 16 + 8, r * 8 - w * 3 / 4, r * 15 - w * 3 / 4, 0, 252), cv_hole(), cv_fill(c, c);
        cv_stroke(x - r + 1, y, x + r - 1, y, w * 2 / 3, c);
        cv_stroke(x - r * 5 / 6, y - r / 2, x + r * 5 / 6, y - r / 2, w / 2, c), cv_stroke(x - r * 5 / 6, y + r / 2, x + r * 5 / 6, y + r / 2, w / 2, c);
        break;
    case 1:                                             /* an hourglass */
        cv_stroke(x - r * 3 / 4, y - r, x + r * 3 / 4, y - r, w, c), cv_stroke(x - r * 3 / 4, y + r, x + r * 3 / 4, y + r, w, c);
        cv_begin(), cv_pt((x - r * 2 / 3) * 16, (y - r) * 16), cv_pt((x + r * 2 / 3) * 16 + 16, (y - r) * 16), cv_pt(x * 16 + 24, y * 16), cv_pt((x + r * 2 / 3) * 16 + 16, (y + r) * 16), cv_pt((x - r * 2 / 3) * 16, (y + r) * 16), cv_pt(x * 16 - 8, y * 16), cv_close(), cv_fill(c, c);
        cv_begin(), cv_pt((x - r / 3) * 16, (y - r * 3 / 4) * 16), cv_pt((x + r / 3) * 16 + 16, (y - r * 3 / 4) * 16), cv_pt(x * 16 + 8, (y - r / 4) * 16), cv_close(), cv_fill(under, under);
        break;
    case 2:                                             /* a flask */
        cv_begin(), cv_pt((x - r / 4) * 16, (y - r) * 16), cv_pt((x + r / 4) * 16 + 16, (y - r) * 16), cv_pt((x + r / 4) * 16 + 16, (y - r / 5) * 16), cv_pt((x + r * 5 / 6) * 16 + 16, (y + r) * 16), cv_pt((x - r * 5 / 6) * 16, (y + r) * 16), cv_pt((x - r / 4) * 16, (y - r / 5) * 16), cv_close(), cv_fill(c, c);
        cv_stroke(x - r / 2, y - r, x + r / 2, y - r, w * 2 / 3, c);
        cv_disc(x - r / 6, y + r / 2, MAX(r / 6, 1), under, under), cv_disc(x + r / 4, y + r / 4, MAX(r / 7, 1), under, under);
        break;
    case 3:                                             /* two notes */
        blob(x - r / 2, y + r * 2 / 3, r * 2 / 5, r / 3, c), blob(x + r / 2, y + r / 2, r * 2 / 5, r / 3, c);
        cv_stroke(x - r / 5, y + r * 2 / 3, x - r / 5, y - r * 2 / 3, w * 2 / 3, c), cv_stroke(x + r * 4 / 5, y + r / 2, x + r * 4 / 5, y - r * 5 / 6, w * 2 / 3, c);
        cv_stroke(x - r / 5, y - r * 2 / 3, x + r * 4 / 5, y - r * 5 / 6, w * 5 / 4, c);
        break;
    case 4:                                             /* an open book */
        cv_begin(), cv_pt(x * 16 + 8, (y - r / 2) * 16), cv_curve((x - r / 2) * 16, (y - r) * 16, (x - r / 2) * 16, (y - r) * 16, (x - r) * 16, (y - r * 3 / 4) * 16), cv_pt((x - r) * 16, (y + r * 2 / 3) * 16), cv_curve((x - r / 2) * 16, (y + r / 2) * 16, (x - r / 2) * 16, (y + r / 2) * 16, x * 16 + 8, (y + r) * 16);
        cv_curve((x + r / 2) * 16, (y + r / 2) * 16, (x + r / 2) * 16, (y + r / 2) * 16, (x + r) * 16 + 16, (y + r * 2 / 3) * 16), cv_pt((x + r) * 16 + 16, (y - r * 3 / 4) * 16), cv_curve((x + r / 2) * 16, (y - r) * 16, (x + r / 2) * 16, (y - r) * 16, x * 16 + 8, (y - r / 2) * 16), cv_close(), cv_fill(c, c);
        cv_stroke(x, y - r / 2, x, y + r * 4 / 5, w / 2, under);
        break;
    default:                                            /* a cup */
        cv_disc(x - r * 3 / 5, y - r / 3, r * 2 / 5, c, c), cv_disc(x + r * 3 / 5, y - r / 3, r * 2 / 5, c, c);
        cv_disc(x - r * 3 / 5, y - r / 3, r / 5, under, under), cv_disc(x + r * 3 / 5, y - r / 3, r / 5, under, under);
        cv_begin(), cv_pt((x - r * 3 / 5) * 16, (y - r) * 16), cv_pt((x + r * 3 / 5) * 16 + 16, (y - r) * 16), cv_curve((x + r * 3 / 5) * 16, (y + r / 3) * 16, (x + r / 4) * 16, (y + r / 3) * 16, x * 16 + 8, (y + r / 3) * 16), cv_curve((x - r / 4) * 16, (y + r / 3) * 16, (x - r * 3 / 5) * 16, (y + r / 3) * 16, (x - r * 3 / 5) * 16, (y - r) * 16), cv_close(), cv_fill(c, c);
        cv_stroke(x, y + r / 4, x, y + r * 3 / 4, w, c), cv_stroke(x - r / 2, y + r, x + r / 2, y + r, w * 5 / 4, c);
    }
}
static void paw(int x, int y, int r, uint32_t c)
{
    blob(x, y + r / 3, r * 3 / 5, r / 2, c);
    for (int i = 0; i < 4; i++)
        blob(x + (2 * i - 3) * r * 3 / 10, y - (i == 1 || i == 2 ? r * 3 / 5 : r / 4), r / 5, r / 4, c);
}
static void bell(int x, int y, int r, uint32_t c)
{
    cv_begin(), cv_arc(x * 16 + 8, (y + r / 3) * 16, r * 15, r * 16, 128, 256), cv_close(), cv_fill(c, c);
    cv_stroke(x - r, y + r / 2, x + r, y + r / 2, MAX(r * 4, 32), c);
    cv_disc(x, y - r * 3 / 4, MAX(r / 5, 2), c, c);
}
static void star(int x, int y, int r, uint32_t c)
{
    cv_begin();
    for (int i = 0; i < 10; i++)
        cv_pt(x * 16 + 8 + cv_sin(i * 256 / 10) * (i & 1 ? r * 7 : r * 16) / 4096, y * 16 + 8 - cv_cos(i * 256 / 10) * (i & 1 ? r * 7 : r * 16) / 4096);
    cv_close(), cv_fill(c, c);
}
static void pawn(int x, int y, int r, int who)          /* x, y: its foot's middle */
{
    uint32_t c = who_c[who], lit = cv_mix(c, 0xffffff, 120), dark = cv_mix(c, 0, 120);
    cv_begin(), cv_ellipse(x * 16 + 24, y * 16 + 16, r * 17, r * 7), cv_fill_at(0, 0, 80, 0, 0);
    cv_begin(), cv_ellipse(x * 16, y * 16, r * 16, r * 7), cv_fill(dark, dark);
    cv_begin(), cv_pt((x - r * 3 / 4) * 16, (y - 1) * 16), cv_curve((x - r / 4) * 16, (y - r) * 16, (x - r / 4) * 16, (y - r) * 16, (x - r / 4) * 16, (y - r * 7 / 4) * 16), cv_pt((x + r / 4) * 16, (y - r * 7 / 4) * 16), cv_curve((x + r / 4) * 16, (y - r) * 16, (x + r / 4) * 16, (y - r) * 16, (x + r * 3 / 4) * 16, (y - 1) * 16), cv_close(), cv_fill(lit, dark);
    cv_disc(x, y - r * 2, r * 5 / 8 + 1, dark, dark), cv_disc(x, y - r * 2, r * 5 / 8, lit, c);
    cv_disc(x - r / 5, y - r * 9 / 4, MAX(r / 6, 1), 0xffffff, 0xffffff);
}
/* Edwin, from the desktop's own pictures. */
static void draw_edwin(int pose, int x, int y, int k)
{
    int cx = 0, cy = 0, n = 0;
    char c = 0;
    for (const char *p = edwin[pose]; *p; p++) {
        if (*p == '|') {
            cx = 0, cy++;
            continue;
        }
        c = *p, n = 0;
        while (p[1] >= '0' && p[1] <= '9')
            n = n * 10 + *++p - '0';
        n = MAX(n, 1);
        if (c != '.')
            cv_rect(x + cx * k, y + cy * k, n * k, k, edwin_colour(c) & 0xffffff);
        cx += n;
    }
}
static void button(int id, int x, int y, int w, int h, const char *s, uint32_t c)
{
    bool on = hover == id;
    cv_box(x, y + 3, w, h, h / 3, cv_mix(c, 0, 150), cv_mix(c, 0, 150));
    cv_box(x, y + on, w, h, h / 3, cv_mix(c, 0xffffff, on ? 90 : 60), c);
    cv_font(h > 40 ? kFontSans : FACE, h > 40 ? 14 : 12, bold);
    cv_centre(x + w / 2, y + on + h / 2 + 5, s, 0xffffff);
    spot(id, x, y, w, h + 3);
}

/* ---- the table and the board ---- */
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
static void wood(void)
{
    uint32_t seed = 77;
    for (int y = 0; y < H; y++) {
        int plank = y / 71;
        uint32_t c = cv_mix(0x6e4123, 0x55301a, (plank * 97) % 256);
        for (int x = 0; x < W; x++) {
            int v = cv_sin((x / 5 + y * 9 + cv_sin(x / 3 + plank * 70) / 144 + plank * 50) & 255);
            cv_set(x, y, cv_mix(c, 0x2c170b, 30 + v / 144 + (y % 71 < 2 ? 120 : 0)));
        }
    }
    for (int i = 0; i < 900; i++) {                     /* the grain */
        seed = seed * 1664525 + 1013904223;
        cv_rect((int)(seed >> 8 & 1023) - 40, (int)((seed >> 18) % H), 20 + (int)(seed & 63), 1, seed & 64 ? 0x5f3820 : 0x4a2a16);
    }
}
static void draw_back(void)
{
    wood();
    cv_box(BX - 7, BY - 3, 10 * CELL + 16, 7 * CELL + 18, 14, 0x1d0f07, 0x1d0f07);
    cv_box(BX - 7, BY - 7, 10 * CELL + 14, 7 * CELL + 14, 14, 0xe0b566, 0x9a6a28);
    cv_box(BX - 3, BY - 3, 10 * CELL + 6, 7 * CELL + 6, 10, 0x1c3a34, 0x14292a);
    cv_box(MX + 3, MY + 3, MW - 6, MH - 6, 12, 0x24594c, 0x17403c);
    for (int i = 0; i < SQUARES; i++) {
        int x, y, sq = board[i];
        square(i, &x, &y);
        uint32_t c = sq < CATS ? cat_c[sq] : sq == SQ_START ? 0xe9dcc0 : sq == SQ_ANY ? 0xf2c33c : sq == SQ_ALL ? 0xf4f1e6 : 0x2b2b37;
        cv_box(x + 3, y + 3, CELL - 6, CELL - 6, 9, cv_mix(c, 0, 90), cv_mix(c, 0, 90));
        cv_box(x + 3, y + 2, CELL - 6, CELL - 7, 9, cv_mix(c, 0xffffff, 70), c);
        int mx = x + CELL / 2, my = y + CELL / 2 - 2;
        cv_font(FACE, 12, bold);
        if (sq < CATS)
            cat_mark(sq, mx, my, 15, 0xffffff, cv_mix(c, 0xffffff, 30));
        else if (sq == SQ_START)
            star(mx, my - 5, 14, 0xc8402e), cv_centre(mx, y + CELL - 11, "START", 0x5a3a20);
        else if (sq == SQ_ANY)
            star(mx, my - 5, 14, 0xffffff), cv_centre(mx, y + CELL - 11, "Choose", 0x5a3a08);
        else if (sq == SQ_ALL)
            bell(mx, my - 4, 12, 0xd04038), cv_centre(mx, y + CELL - 11, "All play", 0x5a3a20);
        else
            paw(mx, my - 4, 18, 0xf8f8f4), cv_centre(mx, y + CELL - 11, "Edwin", 0xf8f8f4);
    }
}

static void die_face(int x, int y, int s, int n)
{
    static const uint16_t dots[7] = { 0, 0x010, 0x101, 0x111, 0x145, 0x155, 0x16d };
    cv_box(x + 4, y + 6, s, s, s / 5, 0x0c2622, 0x0c2622);
    cv_box(x, y, s, s, s / 5, 0xffffff, 0xd8d4c8);
    for (int i = 0; i < 9; i++)
        if (dots[n] >> i & 1)
            cv_disc(x + s / 2 + (i % 3 - 1) * s * 27 / 100, y + s / 2 + (i / 3 - 1) * s * 27 / 100, s / 11, 0xa02020, 0xd03838);
}
static void draw_people(void)
{
    for (int i = 0; i < PEOPLE; i++) {
        const struct guest *g = &gm.who[i];
        int y = 41 + i * 119;
        if (!g->kind) {
            if (i == PEOPLE - 1)                        /* Edwin has the empty chair */
                draw_edwin(now / 200 % 3 == 2 ? E_BLINK : E_SIT, SX + SW - 150, y + 12, 2);
            continue;
        }
        bool on = gm.phase == P_ASK && gm.mode == M_ALL ? gm.buzzed == i : gm.phase != P_WON ? gm.turn == i : gm.winner == i;
        if (on)
            cv_box(SX - 4, y - 4, SW + 8, 118, 15, 0xffe07a, 0xf0a828);
        cv_box(SX, y, SW, 110, 12, on ? 0xfff8e6 : 0xeadfc8, on ? 0xf4e2b8 : 0xcdbd9c);
        pawn(SX + 26, y + 48, 14, i);
        cv_font(kFontSans, 18, bold);
        cv_text(SX + 50, y + 27, g->name, 0x2c1a0c);
        cv_font(FACE, 12, 0);
        char t[48];
        if (gm.phase == P_ASK && gm.mode == M_ALL)
            ksnprintf(t, sizeof t, gm.out >> i & 1 ? "Out of this one" : gm.buzzed == i ? "Answering..." : person(i) ? "Buzzer: %c" : "Thinking...", buzzer[i]);
        else if (g->asked)
            ksnprintf(t, sizeof t, "%d right of %d%s", g->right, g->asked, g->miss ? ", misses a go" : "");
        else
            ksnprintf(t, sizeof t, "%s%s", person(i) ? "Ready" : kind_name[g->kind], g->miss ? ", misses a go" : "");
        cv_text(SX + 50, y + 46, t, 0x6a4a2c);
        if (g->nudge)
            paw(SX + SW - 20, y + 20, 12, 0x2b2b37);
        for (int c = 0; c < CATS; c++) {
            int x = SX + 26 + c * 41;
            bool has = g->badges >> c & 1;
            cv_disc(x, y + 82, 17, has ? cv_mix(cat_c[c], 0, 90) : 0xb9a888, has ? cv_mix(cat_c[c], 0, 90) : 0xc9b998);
            cv_disc(x, y + 82, 15, has ? cv_mix(cat_c[c], 0xffffff, 70) : 0xd8cbb0, has ? cat_c[c] : 0xe0d4ba);
            cat_mark(c, x, y + 82, 8, has ? 0xffffff : 0xb9a888, has ? cat_c[c] : 0xdccfb4);
        }
        if (gm.phase == P_ASK && gm.mode == M_ALL)
            spot(S_GUEST + i, SX, y, SW, 110);
    }
}
static void draw_pawns(void)
{
    static const int8_t off[PEOPLE][2] = { { 19, 34 }, { 46, 34 }, { 19, 58 }, { 46, 58 } };
    int x, y;
    if (gm.phase == P_CHOOSE)
        for (int w = 0; w < 2; w++) {
            int to = go_to(me()->at, w, gm.die), glow = ABS((int)(now * 6 & 255) - 128);
            square(to, &x, &y);
            frame(x, y, CELL, CELL, 12, 5, cv_mix(0xffffff, 0xffc020, MIN(glow * 2, 255)), cv_mix(0xffffff, 0xffc020, MIN(glow * 2, 255)));
            if (person(gm.turn))
                spot(S_WAY + w, x, y, CELL, CELL);
        }
    for (int k = 0; k < PEOPLE; k++) {
        int i = k;
        if (!gm.who[i].kind)
            continue;
        square(gm.who[i].at, &x, &y);
        int hop = i == gm.turn && gm.phase == P_MOVE ? MAX(0, 10 - (int)(now - gm.since) * 2) : 0;
        pawn(x + off[i][0], y + off[i][1] - hop, 10, i);
    }
}
static void ribbon(int cat, const char *s)
{
    uint32_t c = cat_c[cat];
    cv_box(MX + 16, MY + 14, MW - 32, 34, 10, cv_mix(c, 0xffffff, 50), c);
    cat_mark(cat, MX + 38, MY + 31, 10, 0xffffff, c);
    cv_font(kFontSans, 14, bold);
    cv_text(MX + 60, MY + 36, cat_name[cat], 0xffffff);
    cv_text(MX + MW - 30 - cv_width(s), MY + 36, s, 0xffffff);
}
static void draw_question(void)
{
    const struct question *q = &quest[gm.cat][gm.q];
    char t[80];
    bool show = gm.phase == P_SHOW;
    int cx = MX + MW / 2, who = answering();
    if (gm.mode == M_ALL)
        ribbon(gm.cat, "For everybody");
    else
        ksnprintf(t, sizeof t, gm.mode == M_LAST ? "%s: to win!" : "%s", me()->name), ribbon(gm.cat, t);
    cv_font(kFontSans, 18, bold);
    int lines = cv_width(q->ask) > 480;
    words(cx, MY + (lines ? 84 : 95), 480, 24, q->ask, 0xffffff);
    for (int i = 0; i < 4; i++) {
        int x = MX + 16 + (i & 1) * 252, y = MY + 130 + (i >> 1) * 56, a = gm.order[i];
        bool gone = gm.gone >> i & 1 && !(show && gm.said == i), can = !show && !gone && (who >= 0 ? person(who) : people() == 1);
        uint32_t top = 0xfffaf0, low = 0xe6d8bc, ink = 0x2c1a0c;
        if (show && !a)
            top = 0x9be88c, low = 0x44b04e, ink = 0x0c3012;
        else if (show && gm.said == i)
            top = 0xf6a08e, low = 0xd04a3c, ink = 0x3a0a06;
        else if (gone || show)
            top = 0x4a7468, low = 0x3a6258, ink = 0x8fb0a6;
        else if (can && hover == S_OPTION + i)
            top = 0xffffff, low = 0xffe9a8;
        cv_box(x, y + 3, 244, 46, 12, 0x0c2622, 0x0c2622);
        cv_box(x, y, 244, 46, 12, top, low);
        cv_disc(x + 24, y + 23, 13, gone || (show && a && gm.said != i) ? 0x2c5048 : cat_c[gm.cat], gone || (show && a && gm.said != i) ? 0x2c5048 : cat_c[gm.cat]);
        ksnprintf(t, sizeof t, "%d", i + 1);
        cv_font(kFontSans, 14, bold);
        cv_centre(x + 24, y + 28, t, 0xffffff);
        cv_text(x + 46, y + 28, q->say[a], ink);
        if (can)
            spot(S_OPTION + i, x, y, 244, 49);
    }
    if (show) {
        cv_font(kFontSans, 14, bold);
        words(cx, MY + 262, 480, 20, gm.note, 0xffe9a8);
        button(S_NEXT, cx - 55, MY + MH - 42, 110, 28, "Go On", 0x3f8f5c);
        return;
    }
    cv_font(kFontSans, 14, 0);
    if (gm.mode == M_ALL && who < 0)
        ksnprintf(t, sizeof t, people() == 1 ? "Be quick: press the number of your answer." : people() ? "Press your own buzzer first!" : "Who will be first?");
    else if (person(who))
        ksnprintf(t, sizeof t, "%s: click an answer, or press 1 to 4.", gm.who[who].name);
    else
        ksnprintf(t, sizeof t, "%s is thinking...", gm.who[who].name);
    cv_centre(cx, MY + 268, t, 0xd6ece4);
    if (gm.until && !(gm.slow && gm.buzzed < 0 && gm.mode == M_ALL)) {
        int left = MAX(0, (int)(gm.until - now)), all = 30 * 60, w = MIN(left * (MW - 48) / all, MW - 48);
        cv_box(MX + 24, MY + MH - 34, MW - 48, 12, 6, 0x0f302b, 0x0f302b);
        if (w >= 12)
            cv_box(MX + 24, MY + MH - 34, w, 12, 6, left < 300 ? 0xff8a70 : 0xffe07a, left < 300 ? 0xd03a2c : 0xe8a020);
    }
}
static void draw_middle(void)
{
    char t[96];
    int cx = MX + MW / 2;
    switch (gm.phase) {
    case P_ASK:
    case P_SHOW:
        draw_question();
        return;
    case P_ROLL:
    case P_ROLLING:
    case P_CHOOSE:
    case P_MOVE: {
        int n = gm.phase == P_ROLLING ? (int)(now / 5 * 7 % 6) + 1 : MAX((int)gm.die, 1), hop = gm.phase == P_ROLLING ? ABS(cv_sin((int)(now - gm.since) * 9 & 255)) / 170 : 0;
        cv_font(kFontSans, 24, bold);
        ksnprintf(t, sizeof t, "%s", me()->name);
        cv_centre(cx, MY + 58, t, 0xffffff);
        die_face(cx - 40, MY + 96 - hop, 80, n);
        if (gm.phase == P_ROLL && person(gm.turn))
            spot(S_DIE, cx - 50, MY + 86, 100, 104);
        cv_font(kFontSans, 14, 0);
        if (gm.phase == P_ROLL)
            ksnprintf(t, sizeof t, person(gm.turn) ? "Click the die, or press Space, to roll it." : "is rolling the die...");
        else if (gm.phase == P_CHOOSE)
            ksnprintf(t, sizeof t, person(gm.turn) ? "Which way? Click a square that glows, or press Left or Right." : "is choosing a way to go...");
        else
            t[0] = 0;
        cv_centre(cx, MY + 218, t, 0xd6ece4);
        if (gm.phase == P_CHOOSE && person(gm.turn))
            for (int side = 0; side < 2; side++) {
                int w = left_way() ^ side, to = board[go_to(me()->at, w, gm.die)];
                static const char *const other[4] = { "Start", "Choose your own", "All play", "Edwin" };
                ksnprintf(t, sizeof t, side ? "%s >" : "< %s", to < CATS ? cat_name[to] : other[to - CATS]);
                button(S_WAY + w, side ? cx + 12 : cx - 212, MY + 244, 200, 34, t, to < CATS ? cat_c[to] : 0x8a6a3a);
            }
        else if (gm.phase == P_ROLL)
            draw_edwin(now / 200 & 1 ? E_SIT : E_BLINK, cx - 32, MY + MH - 74, 1);
        return;
    }
    case P_PICK:
        cv_font(kFontSans, 18, bold);
        ksnprintf(t, sizeof t, person(gm.turn) ? "%s, choose what you like!" : "%s is choosing...", me()->name);
        cv_centre(cx, MY + 50, t, 0xffffff);
        for (int c = 0; c < CATS; c++) {
            int x = MX + 20 + (c % 2) * 248, y = MY + 80 + c / 2 * 70;
            bool on = hover == S_CAT + c;
            cv_box(x, y + 3, 240, 56, 12, 0x0c2622, 0x0c2622);
            cv_box(x, y + on, 240, 56, 12, cv_mix(cat_c[c], 0xffffff, 60), cat_c[c]);
            cat_mark(c, x + 32, y + 28 + on, 15, 0xffffff, cat_c[c]);
            cv_font(kFontSans, 14, bold);
            cv_text(x + 62, y + 33 + on, cat_name[c], 0xffffff);
            if (me()->badges >> c & 1)
                star(x + 220, y + 28 + on, 9, 0xffe07a);
            if (person(gm.turn))
                spot(S_CAT + c, x, y, 240, 59);
        }
        return;
    case P_NOTE:
        if (gm.after == A_ALL)
            bell(cx, MY + 92, 44, 0xf0b83c);
        else if (gm.after == A_ASK && gm.mode == M_LAST)
            star(cx, MY + 92, 50, 0xffd44a);
        else
            draw_edwin(gm.after == A_NEXT ? E_SIT : E_HAPPY, cx - 96, MY + 22, 3);
        cv_font(kFontSans, 18, bold);
        words(cx, MY + 194, 460, 24, gm.note, 0xffffff);
        button(S_NEXT, cx - 60, MY + MH - 56, 120, 32, "Go On", 0x3f8f5c);
        return;
    default:
        for (int i = 0; i < 40; i++) {                  /* paper streamers */
            int x = MX + 20 + (i * 137) % (MW - 40), y = MY + 14 + (i * 89 + (int)now) % (MH - 30);
            cv_rect(x + cv_sin(((int)now * 2 + i * 40) & 255) / 400, y, 7, 5, i % 3 ? cat_c[i % CATS] : 0xffe07a);
        }
        cv_font(kFontSans, 24, bold);
        ksnprintf(t, sizeof t, "%s wins Quiz Night!", gm.who[MAX(gm.winner, 0)].name);
        cv_centre(cx, MY + 64, t, 0xffffff);
        cat_mark(5, cx - 70, MY + 142, 46, 0xffd44a, 0x1d4c44);
        draw_edwin(E_HAPPY, cx + 6, MY + 100, 2);
        button(S_AGAIN, cx - 170, MY + MH - 70, 160, 36, "Play Again", 0x3f8f5c);
        button(S_HOME, cx + 10, MY + MH - 70, 160, 36, "Change Players", 0x3074c0);
    }
}

/* ---- the opening screen ---- */
static int editing = -1;                                /* whose name */
static bool can_go_on;
static uint8_t opt_need = 6, opt_slow;
static void draw_title(void)
{
    char t[64];
    cv_box(24, 28, 330, H - 52, 20, 0x2a6a58, 0x123630);
    frame(32, 36, 314, H - 68, 14, 2, 0xe0b566, 0xb07c30);
    cv_font(20, 48, bold);
    cv_centre(191, 104, "Quiz", 0x0c2622), cv_centre(191, 158, "Night", 0x0c2622);
    cv_centre(189, 101, "Quiz", 0xffe28a), cv_centre(189, 155, "Night", 0xffe28a);
    for (int c = 0; c < CATS; c++) {
        int x = 109 + c % 3 * 80, y = 208 + c / 3 * 66;
        cv_disc(x, y + 2, 27, 0x0c2622, 0x0c2622), cv_disc(x, y, 26, cv_mix(cat_c[c], 0xffffff, 70), cat_c[c]);
        cat_mark(c, x, y, 13, 0xffffff, cat_c[c]);
    }
    cv_box(60, 478, 258, 14, 7, 0x9a6a38, 0x5e3a1a);
    draw_edwin(now / 180 % 4 == 3 ? E_BLINK : E_SIT, 189 - 78, 350, 3);

    cv_box(376, 28, 560, H - 52, 20, 0xf7ecd4, 0xe0cda4);
    cv_font(kFontSans, 24, bold);
    cv_text(404, 74, "Who's playing?", 0x3a2412);
    cv_font(FACE, 12, 0);
    cv_text(404, 96, "Two to four, round one computer. Click a name to change it.", 0x7a5a38);
    for (int i = 0; i < PEOPLE; i++) {
        struct guest *g = &gm.who[i];
        int y = 112 + i * 60;
        uint32_t c = g->kind ? who_c[i] : 0xb0a080;
        cv_box(400, y, 512, 52, 12, g->kind ? 0xffffff : 0xebdfc2, g->kind ? 0xfaf2e0 : 0xe4d6b4);
        if (g->kind)
            pawn(428, y + 40, 14, i);
        else
            cv_disc(428, y + 26, 10, c, c);
        if (g->kind) {
            bool on = editing == i;
            cv_box(456, y + 11, 200, 30, 7, on ? 0x3074e0 : 0xcbb88e, on ? 0x3074e0 : 0xcbb88e);
            cv_box(457 + on, y + 12 + on, 198 - 2 * on, 28 - 2 * on, 6, 0xffffff, 0xffffff);
            cv_font(kFontSans, 14, bold);
            cv_text(466, y + 31, g->name, 0x2c1a0c);
            if (on)
                cv_rect(467 + cv_width(g->name), y + 17, 2, 18, 0x3074e0);
            spot(S_NAME + i, 456, y + 11, 200, 30);
        } else {
            cv_font(kFontSans, 14, 0);
            cv_text(456, y + 31, "An empty chair", 0x9a8660);
        }
        button(S_KIND + i, 670, y + 9, 226, 32, kind_name[g->kind], c);
    }
    cv_font(kFontSans, 14, bold);
    cv_text(404, 380, "Game", 0x3a2412), cv_text(404, 424, "Time to answer", 0x3a2412);
    button(S_LENGTH, 540, 360, 356, 30, opt_need == 6 ? "Full: all six badges" : "Short: any four badges", 0x7a52c4);
    button(S_TIME, 540, 404, 356, 30, opt_slow ? "As long as you like" : "Half a minute", 0x7a52c4);
    int n = 0;
    for (int i = 0; i < PEOPLE; i++)
        n += gm.who[i].kind != K_NONE;
    if (n < 2) {
        cv_font(kFontSans, 14, 0);
        cv_centre(656, 484, "It takes two: fill another chair.", 0xa03020);
    } else if (can_go_on) {
        button(S_START, 404, 456, 240, 44, "New Game", 0x3f8f5c), button(S_GO_ON, 662, 456, 234, 44, "Go On with the Last One", 0x3074c0);
    } else {
        button(S_START, 540, 456, 240, 44, "Start", 0x3f8f5c);
    }
    cv_font(FACE, 12, 0);
    ksnprintf(t, sizeof t, "Buzzers: Q, P, Z and M, from the top chair down.");
    cv_centre(656, 526, t, 0x7a5a38);
}
