#pragma once
/* What every case of Mr. Tessel's has (original; docs/TESSEL.md): a cat, and
 * all that has been said, to be read again. The story says where the cat may
 * come (cat_may) and what is said when he is stroked (stroke_cat). */
static void centred(int y, const char *s, uint32_t c, int k) { text(SW / 2 - text_w(s, 99) * k / 2, y, s, 99, c, k); }

/* ---- something said that is not in the story ---- */
static void say_own(int sp, const char *s)      /* a zero after the last script is the end of one */
{
    P.pc = (int)(story_part(3) - story_part(2)) - 1, P.sp = 0;
    P.speaker = sp, P.line = s, P.say_page = 0, P.wait = W_SAY, P.walking = 0, P.pend_verb = -1;
    fresh_page();
}

/* ---- Edwin: he has his own business wherever Mr. Tessel goes ---- */
static struct { bool here; int x, y, to, t, left; } Cat;
static const char *const cat_art[3][14] = {
    { "k..............k.k..", "kk.............kkkk.", ".k.............kkyk.", ".kk...........kkkkkk", "..kkkkkkkkkkkkkkkkk.", "...kkkkkkkkkkkkwk...", "...kkkkkkkkkkkwwk...", "...kkkkkkkkkkkkk....", "...kkk.....kkkk.....", "..kk.kk...kk..kk....", "..k...k...k....k....", 0 },
    { ".k.............k.k..", "kk.............kkkk.", "k..............kkyk.", "kk............kkkkkk", ".kkkkkkkkkkkkkkkkkk.", "...kkkkkkkkkkkkwk...", "...kkkkkkkkkkkwwk...", "...kkkkkkkkkkkkk....", "...kkk.....kkk......", "....kk......kk......", "....k........k......", 0 },
    { "...........k...k....", "...........kk.kk....", "...........kkkkk....", "...........kykyk....", "...........kkkkk....", "............kkk.....", "...........kkwwk....", "..........kkkwwk....", ".........kkkkkwk....", ".........kkkkkkk....", "........kkkkkkkk....", "....kk..kkkkkkkk....", ".....kkkkkkk.kkk....", 0 } };
static void cat_enter(void)             /* is he here? now and then */
{
    uint32_t h = ((uint32_t)gm.ticks * 31u + (uint32_t)gm.room * 977u + (uint32_t)P.t) * 2654435761u >> 24;
    Cat.here = !nohero() && R.nwalk && cat_may() && h % 5 == 0;
    if (!Cat.here)
        return;
    int a = R.walk[0].x, b = R.walk[R.nwalk - 1].x, lo, hi;
    Cat.x = gm.x > (a + b) / 2 ? a + 12 : b - 12;
    band(Cat.x, &lo, &hi);
    Cat.y = (lo + hi) / 2, Cat.to = (a + b) / 2 + (int)(h % 60) - 30, Cat.t = 0, Cat.left = 3;
}
static void cat_tick(void)
{
    if (!Cat.here)
        return;
    if (Cat.t > 0) {                    /* sitting */
        Cat.t--;
        return;
    }
    if (iabs(Cat.x - Cat.to) < 2) {
        int a = R.walk[0].x, b = R.walk[R.nwalk - 1].x;
        if (Cat.left-- <= 0) {
            Cat.here = false;
            return;
        }
        Cat.t = 120 + (P.t * 37 & 127);
        Cat.to = Cat.left ? a + 14 + (P.t * 53 & 0x7fff) % (b - a > 40 ? b - a - 28 : 12) : a + 4;
        return;
    }
    if (P.t & 1) {
        int lo, hi;
        Cat.x += Cat.x < Cat.to ? 1 : -1;
        band(Cat.x, &lo, &hi);
        int y = (lo + hi) / 2;
        Cat.y += (y > Cat.y) - (y < Cat.y);
    }
}
static bool on_cat(int x, int y) { return Cat.here && P.mode == M_ROOM && iabs(x - Cat.x) < 10 && y <= Cat.y && y > Cat.y - 14; }
static void draw_cat(int x, int y, int pose, bool left, int lift)
{
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; cat_art[pose][j]; j++) {
            int n = 0;
            while (cat_art[pose][n])
                n++;
            for (int i = 0; i < 20; i++) {
                char c = cat_art[pose][j][i];
                int px = x + (left ? 10 - i : i - 10), py = y - n + j + lift;
                if (c == '.' || (unsigned)px >= SW || (unsigned)py >= RH || (front && front[py * SW + px] > y))
                    continue;
                if (!pass)
                    for (int k = 0; k < 4; k++) {       /* a rim of light: he is black, and so is London */
                        int qx = px + (k == 0) - (k == 1), qy = py + (k == 2) - (k == 3);
                        if ((unsigned)qx < SW && (unsigned)qy < RH)
                            scr[qy][qx] = mix(scr[qy][qx], 0x8088a8, 110);
                    }
                else
                    scr[py][px] = c == 'w' ? 0xf4f0f0 : c == 'y' ? (P.t % 97 < 4 ? 0x181420 : 0xc8e050) : j < 5 ? 0x201c2c : 0x14101c;
            }
        }
}
static void draw_edwin(void) { draw_cat(Cat.x, Cat.y, Cat.t ? 2 : P.t / 4 & 1, Cat.t ? P.t / 200 & 1 : Cat.to < Cat.x, 0); }

/* ---- what has been said ---- */
static int log_top;
static void log_open(void)
{
    if (P.mode == M_ROOM)
        P.mode = M_LOG, log_top = 0, P.walking = 0, P.pend_verb = -1, P.verb = P.held = -1;
}
static void draw_log(void)              /* the newest at the bottom, and back from there */
{
    shade(0, 0, SW, SH, 0x20141f, 0x140c18), shade(0, 0, SW, 14, 0x4c2c3c, 0x301c2a), box(0, 14, SW, 1, BRASS);
    int y = 184;
    for (int i = log_top; i < said_n && y > 18; i++) {
        const struct utter *u = &said_[(said_at - 1 - i) & (SAID - 1)];
        int h = para(0, 0, 226, u->line, 0, false);
        y -= h + 3;
        if (i & 1)
            shade(4, lim(y + 1, 16, SH), SW - 8, h + 2 - (y < 15 ? 15 - y : 0), 0x2c1c2a, 0x2c1c2a);
        for (int k = 0, at[24], len[24], n = wrap(u->line, 226, at, len, 24); k < n; k++)
            if (y + k * 10 > 15)
                text(86, y + k * 10, u->line + at[k], len[k], 0xe8dcc8, 1);
        if (y > 15)
            text(8, y, speaker_name(u->sp), 14, speaker_colour(u->sp), 1);
    }
    if (!said_n)
        centred(90, "Nothing yet. It is early.", 0x9c8468, 1);
    shade(0, 0, SW, 14, 0x4c2c3c, 0x301c2a), box(0, 14, SW, 1, BRASS);
    text(8, 0, "What has been said", 40, 0xe8b860, 1), button(279, 1, 39, 12, "close", P.my < 14);
    bar_(185);
    button(3, 187, 48, 12, "earlier", log_top < said_n - 1 ? P.my >= 187 && P.mx < 160 : 3), button(275, 187, 43, 12, "later", log_top ? P.my >= 187 && P.mx >= 160 : 3);
}
static void log_move(int by) { log_top = lim(log_top + by, 0, said_n ? said_n - 1 : 0); }
static void log_click(int x, int y)
{
    if (y < 15)
        P.mode = M_ROOM;
    else
        log_move(x < SW / 2 ? 4 : -4);
    play_sound(0);
}

