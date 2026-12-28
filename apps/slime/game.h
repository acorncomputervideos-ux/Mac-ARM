#pragma once
/*
 * Slime and Punishment on a screen of 384 x 240 (original): the ground
 * painted and blown up, everything that flies about, the title, who plays,
 * and the bag of weapons. The rules are snails.h's. The program gives it
 * keys and a place to put sounds; the host test takes pictures with it.
 */
#include "apps/slime/art.gen.h"
#include "apps/common/small.h"
#include "apps/slime/snails.h"

static void play_sound(int id);                         /* the program's */
static void play_music(int id);
static void keep(void);
enum { MU_NONE, MU_TITLE, MU_PLAY, MU_WIN };
enum { U_TITLE, U_SETUP, U_PLAY };
enum { PLACES = 5, ROWS = 9, SM_MAGIC = 0x536e3131 };
static struct { uint32_t magic; uint8_t kind[TEAMS], per, health, secs, place, no_music, no_sound; uint16_t wins[TEAMS], games; } prefs;
static struct { uint8_t screen, paused, bag, row, pick, held, bow, banner, quiet; int camx, camy, shake, theme, over; uint32_t t; const char *news; int news_t; } ui;
static const char *const snail_name[SNAILS] = { "Shelly", "Trevor", "Doris", "Clive", "Sheldon", "Gladys", "Nigel", "Pauline", "Norman", "Beryl", "Slick", "Maureen", "Gooey", "Derek", "Hyacinth", "Keith" };
static const char *const team_name[TEAMS] = { "Red Hot Shells", "Blue Suede Slime", "The Green Machine", "Mellow Yellows" };
static const char *const kind_name[KINDS] = { "Nobody", "A person", "Computer: easy", "Computer: clever", "Computer: crafty" };
static const char *const place_name[PLACES + 1] = { "The Garden", "The Seaside", "The Churchyard", "The Birthday Tea", "The Cheese Moon", "Surprise me" };
static const uint32_t team_col[TEAMS] = { 0xff7070, 0x78b0ff, 0x70e080, 0xffd050 };
static const int healths[3] = { 50, 100, 150 }, times[3] = { 30, 45, 60 };

/* ---- what they say ---- */
static const char *const lines[SAYS][7] = {
    { "Incoming!", "Catch!", "Mind your heads!", "With love!", "Eat your greens!", "Ta-da!", "Fore!" },
    { "Ow!", "My shell!", "I felt that.", "Rude!", "How dare you!", "That's slander!", "Ooof!" },
    { "Oops.", "It's the wind.", "I meant that.", "Nobody saw.", "Practice.", "Bother.", "The sun was in my eyes." },
    { "Tell my slime...", "Goodbye, lettuce.", "I'm too slow to die!", "So long!", "Well, that's me.", "Not the beer trap!", "Remember me!" },
    { "Right.", "At last!", "Watch this.", "Let's crawl.", "Hold my lettuce.", "My go!", "Slowly does it." },
    { "Easy peasy!", "Slime of the times!", "Champions!", "Get in!", "Too quick for them!", "Shell yeah!", "We won? We won!" },
};
static struct { const char *s; int t; } says[SNAILS];
static uint32_t dice = 77;                              /* its own: the game must not notice */
static int toss(int n) { dice = dice * 1103515245u + 12345u; return (int)((dice >> 12) % (uint32_t)n); }
static void gn_say(int who, int what) { says[who].s = lines[what][toss(7)], says[who].t = what == SAY_WIN ? 400 : 110; }
static void gn_sound(int id) { if (!ui.quiet) play_sound(id); }

/* ---- bits in the air, and bangs ---- */
static struct bit { int x, y, vx, vy; int16_t life, whole; uint32_t c; uint8_t size, floats; } bits[320];
static struct { int x, y, t, big; } bangs[10];
static struct { int x, dir, t; } gulls;
static int bit_next, bang_next;
static void bit_new(int x, int y, int vx, int vy, int life, uint32_t c, int size, int floats)
{
    bits[bit_next] = (struct bit){ x * Q, y * Q, vx, vy, (int16_t)life, (int16_t)life, c, (uint8_t)size, (uint8_t)floats };
    bit_next = (bit_next + 1) % (int)(sizeof bits / sizeof bits[0]);
}
static uint32_t ground[WH][WW];
static void gn_puff(int what, int x, int y, int n)
{
    static const uint32_t star[4] = { 0xffffff, 0xffe060, 0xff90c0, 0x90f0ff }, fire[4] = { 0xffd040, 0xff8030, 0xfff0a0, 0xa09090 };
    switch (what) {
    case PUFF_BIG:
        ui.shake = 26;
        /* fall through */
    case PUFF_BOOM:
        bangs[bang_next].x = x, bangs[bang_next].y = y, bangs[bang_next].t = 24, bangs[bang_next].big = what == PUFF_BIG;
        bang_next = (bang_next + 1) % 10;
        if (ui.shake < 8)
            ui.shake = 8;
        for (int i = 0; i < n; i++) {
            int a = toss(256), v = 200 + toss(900);
            bit_new(x, y, gn_cos(a) * v / 4096, gn_sin(a) * v / 4096 - 400, 30 + toss(40), i % 3 ? mixed(ground_top[gn.theme][toss(2)], 0x402818, 90) : fire[toss(4)], 1 + toss(3), 0);
        }
        break;
    case PUFF_SPLASH:
        for (int i = 0; i < n * 2; i++)
            bit_new(x + toss(13) - 6, y - 2, toss(500) - 250, -300 - toss(700), 40, gn.theme == 2 ? 0xb0ff70 : gn.theme == 3 ? 0xffe870 : gn.theme == 4 ? 0xd8a8ff : 0xc0f0ff, 1 + toss(2), 0);
        break;
    case PUFF_BUBBLE:
        for (int i = 0; i < n; i++)
            bit_new(x + toss(15) - 7, y + toss(8), toss(60) - 30, -60 - toss(60), 40 + toss(50), 0xffffff, 2, 1);
        break;
    case PUFF_SALT: {                                   /* n says which way */
        int dir = n < 0 ? -1 : 1, aim = (n < 0 ? -n : n) - 128;
        for (int i = 0; i < 46; i++) {
            int a = aim + toss(33) - 16, v = 500 + toss(900);
            bit_new(x, y, gn_cos(a) * v / 4096 * dir, gn_sin(a) * v / 4096, 14 + toss(14), i % 4 ? 0xffffff : 0xc0d0e8, 1, 1);
        }
        break;
    }
    case PUFF_DIRT:
        for (int i = 0; i < n; i++)
            bit_new(x, y, toss(500) - 250, -toss(500), 26, mixed(ground_top[gn.theme][0], 0x402818, 90), 1 + toss(2), 0);
        break;
    case PUFF_STAR:
        for (int i = 0; i < n; i++)
            bit_new(x, y, toss(700) - 350, -toss(600), 30, star[toss(4)], 1 + toss(2), 1);
        break;
    case PUFF_MAIL:
        for (int i = 0; i < n; i++)
            bit_new(x, y, toss(500) - 250, -toss(400), 44, i % 3 ? 0xfff8e8 : 0xe84848, 2, 1);
        break;
    case PUFF_PEA: bit_new(x, y, 0, 0, 12, 0xb0f080, 1, 1); break;
    case PUFF_SLIME:                                    /* it stays there */
        for (int k = -3; k < 4; k++)
            for (int q = y - 3; q < y + 5; q++)
                if (solid(x + k, q) && !solid(x + k, q - 1)) {
                    ground[q][x + k] = mixed(ground[q][x + k], 0xe8ffd8, 150);
                    break;
                }
        break;
    }
}
static void gn_dug(int cx, int cy, int r)               /* the hole gets a burnt edge */
{
    int o = r + 3;
    for (int y = cy - o < 1 ? 1 : cy - o; y <= cy + o && y < WH - 1; y++)
        for (int x = cx - o < 1 ? 1 : cx - o; x <= cx + o && x < WW - 1; x++) {
            int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (land[y][x] && d <= o * o)
                ground[y][x] = d <= (r + 1) * (r + 1) ? mixed(ground[y][x], 0x201018, 170) : mixed(ground[y][x], 0x301810, (x + y) & 1 ? 90 : 40);
        }
}

/* ---- the ground, painted ---- */
static uint32_t pic_at(struct pic p, int x, int y) { return sm32(p.pal + 4 * p.px[y * p.w + x]); }
static void land_paint(void)
{
    struct pic d = pic_of(P_DIRT + gn.theme);
    const unsigned *top = ground_top[gn.theme];
    for (int x = 0; x < WW; x++) {
        int deep = 0, tuft = (x * 7 + x / 3 * 5) % 4;
        for (int y = 0; y < WH; y++) {
            if (!land[y][x]) {
                deep = 0;
                continue;
            }
            uint32_t c = pic_at(d, x & 63, y & 63);
            deep++;
            if (deep == 1) c = mixed(top[2], 0x201430, 60);
            else if (deep < 4) c = top[2];
            else if (deep < 7) c = top[1];
            else if (deep < 9 + tuft) c = top[0];
            else if (deep < 12 + tuft) c = mixed(c, 0x201018, 70);
            else if (y + 2 < WH && (!land[y + 1][x] || !land[y + 2][x])) c = mixed(c, 0x201018, 150);
            else if (x > 1 && x < WW - 2 && (!land[y][x - 1] || !land[y][x + 1])) c = mixed(c, 0x201018, 130);
            else c = mixed(c, 0x201830, (y - 200 > 0 ? y - 200 : 0) / 3);
            ground[y][x] = c;
        }
    }
}
static void ornaments(void)                             /* big silly things, as solid as the rest */
{
    for (int k = 0, tries = 0; k < 6 && tries < 300; tries++) {
        int i = P_PROP + gn.theme * 3 + (k + gn_rand(2)) % 3;
        struct pic p = pic_of(i);
        int x = 60 + gn_rand(WW - 120 - p.w), top = 999, low = 0;
        bool flip = gn_rand(2) && i != P_PROP + 6;         /* words read one way */
        for (int c = 6; c < p.w - 6; c++) {
            int y = 30;
            while (y < WH - 1 && !land[y][x + c])
                y++;
            if (y < top) top = y;
            if (y > low) low = y;
        }
        if (low - top > 9 || low > gn.water - 30 || top < 80)
            continue;
        int y0 = low + 2 - p.h;
        bool clear = true;
        for (int q = 0; q < p.h - 12; q += 3)
            for (int c = 0; c < p.w; c += 3)
                clear &= !land[y0 + q][x + c];
        if (!clear)
            continue;
        for (int q = 0; q < p.h; q++)
            for (int c = 0; c < p.w; c++) {
                int from = flip ? p.w - 1 - c : c;
                if (p.px[q * p.w + from] && !land[y0 + q][x + c])
                    land[y0 + q][x + c] = 1, ground[y0 + q][x + c] = pic_at(p, from, q);
            }
        k++, tries = 0;
    }
}
static void game_new(uint32_t seed)
{
    for (int i = 0; i < SNAILS; i++) says[i].t = 0;
    for (int i = 0; i < 320; i++) bits[i].life = 0;
    for (int i = 0; i < 10; i++) bangs[i].t = 0;
    gulls.t = 0;
    for (int k = 0; k < 50; k++) {
        gn_new(seed + (uint32_t)k * 7919, ui.theme);
        land_paint();
        ornaments();
        if (gn_begin())
            break;
    }
    ui.over = 0, ui.bag = ui.paused = 0, ui.shake = 0, ui.news_t = 0;
    ui.camx = me()->x / Q - SW / 2, ui.camy = me()->y / Q - 140;
}
static void play_new(uint32_t seed)
{
    for (int t = 0; t < TEAMS; t++)
        gn.t[t].kind = prefs.kind[t];
    gn.per = prefs.per, gn.health = (uint8_t)healths[prefs.health], gn.secs = (uint8_t)times[prefs.secs];
    ui.theme = prefs.place < PLACES ? prefs.place : (int)((seed >> 5) % PLACES);
    ui.screen = U_PLAY, ui.quiet = 0;
    game_new(seed);
    play_music(MU_PLAY);
}
static void to_title(void)                              /* four of the computer's play behind it */
{
    ui.screen = U_TITLE, ui.quiet = 1, ui.paused = ui.bag = 0;
    for (int t = 0; t < TEAMS; t++)
        gn.t[t].kind = K_CRAFTY;
    gn.per = 2, gn.health = 100, gn.secs = 30;
    ui.theme = toss(PLACES);
    game_new(dice + ui.t * 31);
    play_music(MU_TITLE);
}
static void to_setup(void) { ui.screen = U_SETUP, ui.row = ROWS - 1; }

/* ---- drawing the land and all upon it ---- */
static void turned(int i, int cx, int cy, int a, bool flip)     /* about its middle; 256 to the round */
{
    struct pic p = pic_of(i);
    int s = gn_sin(a), c = gn_cos(a), r = (p.w > p.h ? p.w : p.h) * 3 / 4;
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            int u = (x * c + y * s) / 4096, v = (y * c - x * s) / 4096;
            u = p.w / 2 + (flip ? -u : u), v += p.h / 2;
            if (u >= 0 && v >= 0 && u < p.w && v < p.h && p.px[v * p.w + u])
                dot(cx + x, cy + y, pic_at(p, u, v));
        }
}
static void mid(int i, int x, int y, bool flip) { struct pic p = pic_of(i); blit(i, x - p.w / 2, y - p.h / 2, flip, 0, 0); }
static void tag(int x, int y, const char *s, uint32_t c)
{
    int w = words_wide(s);
    x = x - w / 2 < 3 ? 3 + w / 2 : x + w / 2 > SW - 3 ? SW - 3 - w / 2 : x;
    write_at(x - w / 2, y, s, c);
}
static void bubble(int x, int y, const char *s)
{
    int w = words_wide(s) + 10;
    x = x < w / 2 + 3 ? w / 2 + 3 : x > SW - w / 2 - 3 ? SW - w / 2 - 3 : x;
    box(x - w / 2 - 1, y - 1, w + 2, 17, 0x201430, 256), box(x - w / 2, y, w, 15, 0xffffff, 256);
    for (int k = 0; k < 4; k++)
        box(x - 3 + k, y + 15 + k, 7 - 2 * k, 1, 0xffffff, 256);
    int px = x - w / 2 + 5;
    for (; *s; s++)
        if (*s >= 32 && *s < 127)
            blit(P_FONT + *s - 32, px, y + 1, false, 0x201430, 256), px += pic_of(P_FONT + *s - 32).w;
}
static bool flying(int *x, int *y)                      /* what the eye should follow */
{
    for (int i = 0; i < SHOTS; i++)
        if (gn.shot[i].on && (gn.shot[i].kind != W_TRAP || gn.shot[i].armed)) {
            *x = gn.shot[i].x / Q, *y = gn.shot[i].y / Q;
            return true;
        }
    for (int i = 0; i < SNAILS; i++)
        if (alive(i) && gn.s[i].state == S_FLY && i != gn.who) {
            *x = gn.s[i].x / Q, *y = gn.s[i].y / Q;
            return true;
        }
    for (int i = 0; i < PARCELS; i++)
        if (gn.box[i].on && !gn.box[i].landed) {
            *x = gn.box[i].x / Q, *y = gn.box[i].y / Q;
            return true;
        }
    return false;
}
static void camera(void)
{
    int x = me()->x / Q, y = me()->y / Q - 12;
    if (gn.phase == T_PLAY && arms[gn.t[gn.team].weapon].point && person())
        x = gn.tx, y = gn.ty;
    else if (gn.phase == T_PLAY && gn.t[gn.team].weapon == W_TRAP)
        ;
    else if (gn.phase == T_GONE || gn.phase == T_HURT) {
        for (int i = 0; i < SNAILS; i++)
            if (alive(i) && (gn.s[i].owed || gn.s[i].hp <= 0)) {
                x = gn.s[i].x / Q, y = gn.s[i].y / Q;
                break;
            }
    } else if (gn.phase == T_OVER && gn.winner >= 0) {
        for (int i = gn.winner * PER; i < gn.winner * PER + PER; i++)
            if (alive(i)) {
                x = gn.s[i].x / Q, y = gn.s[i].y / Q;
                break;
            }
    } else {
        flying(&x, &y);
    }
    x -= SW / 2, y -= SH * 9 / 16;
    x = x < 0 ? 0 : x > WW - SW ? WW - SW : x, y = y < -90 ? -90 : y > WH - SH + 14 ? WH - SH + 14 : y;
    ui.camx += (x - ui.camx) / 9 + (x > ui.camx) - (x < ui.camx), ui.camy += (y - ui.camy) / 9 + (y > ui.camy) - (y < ui.camy);
}
static void one_snail(int i, int ox, int oy)
{
    struct snail *s = &gn.s[i];
    int t = team_of(i), x = s->x / Q - ox, y = s->y / Q - oy, sp = gn_abs(s->vx) + gn_abs(s->vy);
    bool now = i == gn.who && (gn.phase == T_PLAY || gn.phase == T_AWAY), won = gn.phase == T_OVER && gn.winner == t;
    if (x < -40 || x > SW + 40 || y < -30 || y > SH + 40)
        return;
    if (s->state == S_FLY && sp > 700) {
        mid(P_ROLL + t * 4 + (s->anim / 4 * (s->vx < 0 ? 3 : 1)) % 4, x, y - 8, false);
    } else {
        int pose = s->armour ? 9 : s->owed ? 6 : won ? 7 + (int)(ui.t / 12 + (uint32_t)i) % 2 : now && gn.power ? 5 : s->still < 6 && s->state == S_STAND && now ? s->anim / 7 % 4 : (s->anim + i * 37) % 190 < 9 ? 4 : 0;
        int up = won ? gn_abs(gn_sin((int)(ui.t * 5) + i * 40)) * 5 / 4096 : 0;
        blit(P_SNAIL + t * 10 + pose, x - 14, y - 22 - up, s->dir < 0, 0xffffff, s->owed && ui.t / 4 % 2 ? 110 : 0);
    }
    if (now && gn.phase == T_PLAY) {
        int w = gn.t[gn.team].weapon, a = arms[w].aim ? s->aim : 0, c = gn_cos(a) * s->dir, d = gn_sin(a);
        if (gn.digging)
            w = W_TROWEL;
        if (w != W_SHELL)
            turned(P_ARM + w, x + c * 13 / 4096 + s->dir * 2, y - 8 + d * 13 / 4096, s->dir < 0 ? -a : a, s->dir < 0);
        if (arms[w].aim && !gn.digging) {
            int far = 52;
            for (int k = 20; k < far - 8 && gn.power; k += 6)
                if ((k - 20) * 100 / 24 < gn.power)
                    box(x + c * k / 4096 - 2, y - 8 + d * k / 4096 - 2, 4, 4, mixed(0xffe860, 0xff3020, (k - 20) * 9), 256);
            mid(P_AIM, x + c * far / 4096, y - 8 + d * far / 4096, false);
        }
    }
}
static void labels(int ox, int oy)
{
    for (int i = 0; i < SNAILS; i++) {
        struct snail *s = &gn.s[i];
        if (says[i].t && s->x > 0 && s->x < WW * Q && s->y / Q - oy < SH + 60 && s->y / Q - oy > 20 && s->x / Q - ox > -20 && s->x / Q - ox < SW + 20)
            bubble(s->x / Q - ox, s->y / Q - oy - (alive(i) ? 62 : 44), says[i].s);
        if (!alive(i) || s->state == S_FLY)
            continue;
        int x = s->x / Q - ox, y = s->y / Q - oy;
        if (x < -20 || x > SW + 20 || y < 0 || y > SH + 30)
            continue;
        char b[8];
        number(b, s->hp);
        uint32_t c = team_col[team_of(i)];
        if (!(i == gn.who && (gn.power || gn.phase == T_AWAY)))
            tag(x, y - 48, snail_name[i], i == gn.who && ui.t / 20 % 2 && gn.phase < T_AWAY ? 0xffffff : c);
        tag(x, y - 37, b, c);
        if (i == gn.who && !says[i].t && (gn.phase == T_READY || (gn.phase == T_PLAY && !gn.moved)))
            mid(P_ARROW, x, y - 60 - gn_abs(gn_sin((int)ui.t * 4)) * 5 / 4096, false);
    }
}
static void world_draw(void)
{
    int ox = ui.camx, oy = ui.camy, th = gn.theme;
    if (ui.shake)
        ox += toss(ui.shake / 3 + 1) - ui.shake / 6, oy += toss(ui.shake / 3 + 1) - ui.shake / 6;
    ox = ox < 0 ? 0 : ox > WW - SW ? WW - SW : ox;
    blit(P_SKY + th, 0, 0, false, 0, 0);
    ribbon(P_FAR + th, ox / 3, 146 - oy / 5);
    int wy = gn.water - oy - 5;
    ribbon(P_WATER + th * 4 + (int)(ui.t / 10) % 4, ox + 20, wy - 5);
    for (int y = oy < 0 ? -oy : 0; y < SH && y + oy < WH; y++)
        for (int x = 0; x < SW; x++)
            if (land[y + oy][x + ox])
                scr[y][x] = ground[y + oy][x + ox];
    for (int i = 0; i < SNAILS; i++)                    /* where they fell */
        if (gn.s[i].state == S_DEAD && gn.s[i].name == i && gn.t[team_of(i)].kind && i % PER < gn.per && !gn.s[i].drowned)
            blit(P_GRAVE + team_of(i), gn.s[i].x / Q - ox - 10, gn.s[i].y / Q - oy - 18, false, 0, 0);
    for (int i = 0; i < PARCELS; i++)
        if (gn.box[i].on)
            blit(P_PARCEL + gn.box[i].landed, gn.box[i].x / Q - ox - 12, gn.box[i].y / Q - oy - 32, false, 0, 0);
    for (int i = 0; i < SHOTS; i++) {
        struct shot *b = &gn.shot[i];
        int x = b->x / Q - ox, y = b->y / Q - oy;
        if (!b->on)
            continue;
        if (b->kind == W_TRAP) {
            blit(P_ARM + W_TRAP, x - 8, y - 14, false, 0xff4040, b->armed && b->fuse / 6 % 2 ? 150 : 0);
        } else if (b->kind == W_HOG) {
            blit(P_HOG + b->age / 5 % 2, x - 11, y - 14, b->dir < 0, 0, 0);
        } else if (b->kind == BIT) {
            turned(P_GHERKIN, x, y, b->spin, false);
        } else if (b->kind == DROPPING) {
            mid(P_DROPPING, x, y - 4, false);
        } else {
            turned(P_ARM + b->kind, x, y - 4, b->kind == W_SPROUT ? 0 : b->spin, b->vx < 0);
            if (b->fuse < 330 && b->kind != W_SPROUT) {
                char t[8];
                number(t, (b->fuse + 59) / 60);
                write_mid(x, y - 24, t, 0xffffff);
            }
        }
        if (y < -8 && x > 0 && x < SW)                  /* it's up there somewhere */
            blit(P_ARROW, x - 7, 4, false, 0, 0);
    }
    for (int i = 0; i < SNAILS; i++)
        if (alive(i) && i != gn.who)
            one_snail(i, ox, oy);
    if (alive(gn.who))
        one_snail(gn.who, ox, oy);
    if (gulls.t)
        for (int i = 0; i < 3; i++)
            blit(P_GULL + (int)(ui.t / 7 + (uint32_t)i) % 2, gulls.x - ox - i * 34 * gulls.dir, -46 - oy + i % 2 * 12, gulls.dir < 0, 0, 0);
    for (int i = 0; i < 10; i++)
        if (bangs[i].t) {
            int k = 3 - bangs[i].t / 6;
            mid((bangs[i].big ? P_BIGBOOM : P_BOOM) + (k < 0 ? 0 : k), bangs[i].x - ox, bangs[i].y - oy, false);
            if (bangs[i].t > 14)
                glow(bangs[i].x - ox, bangs[i].y - oy, bangs[i].big ? 90 : 56, 0xffc060, 70);
        }
    for (int i = 0; i < 320; i++)
        if (bits[i].life && (bits[i].life > 6 || bits[i].life % 2))
            box(bits[i].x / Q - ox, bits[i].y / Q - oy, bits[i].size, bits[i].size, bits[i].c, 256);
    ribbon(P_WATER + th * 4 + (int)(ui.t / 8 + 1) % 4, ox * 5 / 4, wy);
    static const uint32_t deep[PLACES] = { 0x3088d8, 0x18a8b8, 0x409838, 0xe8b020, 0x7038c0 };
    box(0, wy + 26, SW, SH, deep[th], 256);
    if (gn.phase == T_PLAY && arms[gn.t[gn.team].weapon].point) {
        int x = (int)gn.tx - ox, y = (int)gn.ty - oy, r = 9 + (int)(ui.t / 8 % 3);
        mid(P_AIM, x, y, false);
        for (int k = 0; k < 4; k++)
            box(x + (k == 0) * r - (k == 1) * (r + 4) - (k > 1), y + (k == 2) * r - (k == 3) * (r + 4) - (k < 2), k < 2 ? 5 : 2, k < 2 ? 2 : 5, 0xffffff, 256);
    }
}
static void frame(int x, int y, int w, int h, uint32_t c)       /* a panel */
{
    box(x, y, w, h, 0x201430, 256), box(x + 1, y + 1, w - 2, h - 2, c, 256), box(x + 2, y + 2, w - 4, h - 4, 0x2c2448, 256);
}
static void hud(void)
{
    char b[24];
    struct team *t = &gn.t[gn.team];
    uint32_t c = team_col[gn.team];
    if (gn.phase == T_PLAY || gn.phase == T_READY) {
        frame(6, SH - 30, 28, 24, c);
        number(b, (gn.clock + 59) / 60);
        write_mid(20, SH - 24, b, gn.clock < 300 && ui.t / 15 % 2 ? 0xff5050 : 0xffffff);
    }
    if (gn.phase == T_PLAY && person()) {
        int w = t->weapon, wide = words_wide(arms[w].name) + 30;
        frame(38, SH - 30, wide, 24, c);
        blit(P_ARM + w, 42, SH - 26, false, 0, 0);
        write_at(60, SH - 24, arms[w].name, 0xffffff);
        if (t->ammo[w] > 0 || w == W_EGG || w == W_GHERKIN) {
            int n = 0;
            if (t->ammo[w] > 0)
                b[n++] = 'x', n += number(b + n, t->ammo[w]), b[n++] = ' ';
            if (w == W_EGG || w == W_GHERKIN)
                n += number(b + n, t->fuse), b[n++] = 's';
            b[n] = 0;
            write_at(42 + wide, SH - 24, b, 0xffe060);
        }
    }
    int n = 0, most = gn.per * gn.health;
    for (int i = 0; i < TEAMS; i++)
        n += gn.t[i].kind != 0;
    for (int i = 0, y = SH - 7 - n * 7; i < TEAMS; i++)  /* how everybody is */
        if (gn.t[i].kind) {
            int v = team_health(i) * 80 / most;
            v = v > 100 ? 100 : v;
            box(SW - 88, y, 82, 6, 0x201430, 256), box(SW - 87, y + 1, v, 4, team_col[i], 256), box(SW - 87, y + 1, v, 1, 0xffffff, 110);
            y += 7;
        }
    int v = gn.wind * 26 / 80;                          /* the wind */
    box(SW - 148, SH - 14, 56, 8, 0x201430, 256), box(SW - 120, SH - 13, 1, 6, 0x9090b0, 256);
    for (int k = 0; k < gn_abs(v); k++)
        box(SW - 120 + (v < 0 ? -k - 1 : k + 1), SH - 13 + ((k + (int)(ui.t / 4) * (v < 0 ? 1 : 3)) % 4 < 2), 1, 5, v < 0 ? 0x78b0ff : 0xff8060, 256);
    write_mid(SW - 120, SH - 27, "Wind", 0xc8c8e0);
    if (gn.phase == T_READY) {
        const char *s = team_name[gn.team], *name = snail_name[gn.who];
        int w = words_wide(s) + words_wide(name) + 34;
        w = person() && w < 292 ? 292 : w;
        frame((SW - w) / 2, 12, w, person() ? 34 : 20, c);
        int x = (SW - words_wide(s) - words_wide(name) - 10) / 2;
        write_at(x, 15, s, c), write_at(x + words_wide(s) + 10, 15, name, 0xffffff);
        if (person())
            write_mid(SW / 2, 29, gn.turns <= n * 2 ? "Arrows crawl and aim, hold Space, Q for the bag" : "Your turn: press any key", 0xffe8a0);
    } else if (ui.news_t) {
        int w = words_wide(ui.news) + 20;
        frame((SW - w) / 2, 12, w, 20, 0xffe060);
        write_mid(SW / 2, 15, ui.news, 0xffffff);
    }
}
static void bag_draw(void)
{
    enum { X = 40, Y = 30, CW = 43, CH = 40 };
    struct team *t = &gn.t[gn.team];
    frame(X - 6, Y - 6, 7 * CW + 11, 2 * CH + 76, team_col[gn.team]);
    write_mid(SW / 2, Y - 1, "What's in the bag?", team_col[gn.team]);
    for (int w = 0; w < WEAPONS; w++) {
        int x = X + w % 7 * CW, y = Y + 16 + w / 7 * CH;
        bool ok = t->ammo[w] != 0;
        box(x + 1, y + 1, CW - 3, CH - 3, w == ui.pick ? 0xffe060 : 0x504478, 256), box(x + 2, y + 2, CW - 5, CH - 5, w == ui.pick ? 0x685898 : 0x3c3260, 256);
        blit(P_ARM + w, x + 13, y + 4, false, 0x3c3260, ok ? 0 : 200);
        char b[8] = "";
        if (t->ammo[w] > 0) number(b, t->ammo[w]);
        write_mid(x + CW / 2, y + 22, ok ? t->ammo[w] < 0 ? "lots" : b : "-", ok ? 0xe0e0ff : 0x8078a0);
    }
    write_mid(SW / 2, Y + 100, arms[ui.pick].name, 0xffe060);
    write_mid(SW / 2, Y + 114, arms[ui.pick].what, 0xffffff);
    write_mid(SW / 2, Y + 130, "Arrows, then Space", 0xa8a0d0);
}
static int row_y(int r) { return r < 4 ? 32 + r * 22 : r == 8 ? 211 : 128 + (r - 4) * 19; }
static const char *setting(int r, char *b)
{
    if (r < 4) return kind_name[prefs.kind[r]];
    if (r == 4) return number(b, prefs.per), b;
    if (r == 5) return number(b, healths[prefs.health]), b;
    if (r == 6) { int n = number(b, times[prefs.secs]); const char *s = " seconds"; do b[n++] = *s; while (*s++); return b; }
    return place_name[prefs.place];
}
static void setup_draw(void)
{
    static const char *const what[4] = { "Snails each", "Health", "A turn lasts", "Where" };
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            scr[y][x] = mixed(scr[y][x], 0x1c1438, 190);
    write_mid(SW / 2, 10, "Who's crawling?", 0xffe060);
    for (int r = 0; r < ROWS; r++) {
        int y = row_y(r);
        bool on = r == ui.row;
        char b[24];
        if (r == 8) {
            frame(SW / 2 - 50, y, 100, 20, on ? 0xffffff : 0x60d040);
            box(SW / 2 - 47, y + 3, 94, 14, on ? 0x48b830 : 0x2c8c30, 256);
            write_mid(SW / 2, y + 4, "Let them loose!", 0xffffff);
            continue;
        }
        frame(40, y, 304, r < 4 ? 20 : 17, on ? 0xffe060 : r < 4 ? mixed(team_col[r], 0x201430, 120) : 0x504478);
        if (r < 4) {
            blit(P_SNAIL + r * 10 + (prefs.kind[r] ? on ? 7 + (int)(ui.t / 12) % 2 : 0 : 9), 46, y - 6, false, 0x2c2448, prefs.kind[r] ? 0 : 130);
            write_at(80, y + 4, team_name[r], prefs.kind[r] ? team_col[r] : 0x8078a0);
        } else {
            write_at(80, y + 2, what[r - 4], 0xe0e0ff);
        }
        const char *s = setting(r, b);
        int ty = y + (r < 4 ? 4 : 2);
        write_mid(268, ty, s, on ? 0xffffff : 0xc8c0e8);
        if (on)
            write_mid(208, ty, "<", 0xffe060), write_mid(330, ty, ">", 0xffe060);
    }
}
static void game_draw(void)
{
    clip(0, 0, SW, SH);
    world_draw();
    if (ui.screen == U_TITLE) {
        blit(P_LOGO, (SW - pic_of(P_LOGO).w) / 2, 14 + gn_sin((int)ui.t) * 3 / 4096, false, 0, 0);
        if (ui.t / 32 % 4)
            write_mid(SW / 2, 206, "Press Space", 0xffffff);
        write_mid(SW / 2, 222, "Snails, sprouts and no hard feelings", 0xffe8a0);
        return;
    }
    if (ui.screen == U_SETUP) {
        setup_draw();
        return;
    }
    labels(ui.camx, ui.camy);
    hud();
    if (ui.bag)
        bag_draw();
    if (gn.phase == T_OVER) {
        const char *s = gn.winner < 0 ? "Nobody's left. Everybody loses!" : team_name[gn.winner];
        int w = words_wide(s) + 60;
        w = w < 200 ? 200 : w;
        frame((SW - w) / 2, 14, w, 52, gn.winner < 0 ? 0xc0c0d0 : team_col[gn.winner]);
        write_mid(SW / 2, 20, s, gn.winner < 0 ? 0xffffff : team_col[gn.winner]);
        write_mid(SW / 2, 34, gn.winner < 0 ? "How very untidy." : "are the champions of the garden!", 0xffffff);
        if (ui.over > 90)
            write_mid(SW / 2, 49, "Space: again    Esc: change things", 0xffe060);
    }
    if (ui.paused) {
        frame(SW / 2 - 90, 90, 180, 46, 0xffe060);
        write_mid(SW / 2, 98, "Having a breather", 0xffe060), write_mid(SW / 2, 114, "P goes on, Esc gives up", 0xffffff);
    }
}

/* ---- a tick, and what is pressed ---- */
static void change_row(int by)
{
    int r = ui.row;
    if (r < 4) prefs.kind[r] = (uint8_t)((prefs.kind[r] + by + KINDS) % KINDS);
    else if (r == 4) prefs.per = (uint8_t)((prefs.per - 1 + by + PER) % PER + 1);
    else if (r == 5) prefs.health = (uint8_t)((prefs.health + by + 3) % 3);
    else if (r == 6) prefs.secs = (uint8_t)((prefs.secs + by + 3) % 3);
    else if (r == 7) prefs.place = (uint8_t)((prefs.place + by + PLACES + 1) % (PLACES + 1));
    play_sound(SO_PICK);
}
static void let_loose(void)
{
    int n = 0;
    for (int t = 0; t < TEAMS; t++)
        n += prefs.kind[t] != 0;
    if (n < 2) {                                        /* nobody to throw things at */
        play_sound(SO_TICK);
        for (int t = 0; t < TEAMS && n < 2; t++)
            if (!prefs.kind[t])
                prefs.kind[t] = K_EASY, n++;
        return;
    }
    keep();
    play_new(dice ^ ui.t * 2654435761u);
}
static void menu_keys(int fresh)
{
    if (fresh & IN_U) ui.row = (uint8_t)((ui.row + ROWS - 1) % ROWS), play_sound(SO_CLICK);
    if (fresh & IN_D) ui.row = (uint8_t)((ui.row + 1) % ROWS), play_sound(SO_CLICK);
    if (ui.row < 8 && fresh & (IN_L | IN_R | IN_FIRE | IN_HOP)) change_row(fresh & IN_L ? -1 : 1);
    else if (fresh & (IN_FIRE | IN_HOP)) let_loose();
}
static bool bag_may(void) { return ui.screen == U_PLAY && gn.phase == T_PLAY && person() && !gn.power && !gn.peas && !gn.digging && !ui.paused; }
static void bag_open(void)
{
    if (ui.bag || bag_may())
        ui.bag = !ui.bag, ui.pick = gn.t[gn.team].weapon, play_sound(SO_CLICK);
}
static void bag_take(int w)
{
    if (!gn.t[gn.team].ammo[w]) {
        play_sound(SO_TICK);
        return;
    }
    choose(w), ui.bag = 0;
}
static void bag_keys(int fresh)
{
    if (fresh & IN_L) ui.pick = (uint8_t)((ui.pick + WEAPONS - 1) % WEAPONS), play_sound(SO_CLICK);
    if (fresh & IN_R) ui.pick = (uint8_t)((ui.pick + 1) % WEAPONS), play_sound(SO_CLICK);
    if (fresh & (IN_U | IN_D)) ui.pick = (uint8_t)((ui.pick + 7) % WEAPONS), play_sound(SO_CLICK);
    if (fresh & (IN_FIRE | IN_HOP)) bag_take(ui.pick);
}
static void next_fuse(void)
{
    if (bag_may())
        gn.t[gn.team].fuse = (uint8_t)(gn.t[gn.team].fuse % 5 + 1), play_sound(SO_CLICK);
}
static void again(void)
{
    if (ui.screen == U_PLAY && gn.phase == T_OVER && ui.over > 60)
        play_new(dice ^ ui.t * 2654435761u);
}
static void escape(void)
{
    if (ui.bag) ui.bag = 0;
    else if (ui.screen == U_PLAY && gn.phase != T_OVER && !ui.paused) ui.paused = 1;
    else if (ui.screen == U_PLAY) to_title(), to_setup();
    else if (ui.screen == U_SETUP) ui.screen = U_TITLE;
}
static void game_step(int in)
{
    int fresh = in & ~ui.held;
    ui.held = (uint8_t)in, ui.t++;
    toss(2);
    if (ui.paused)
        return;
    if (ui.screen == U_PLAY) {
        if (ui.bag) {
            if (!bag_may())
                ui.bag = 0;
            else
                bag_keys(fresh);
            in = 0, gn.held = 0xff;                     /* that Space was for the bag */
        }
        if (gn.phase == T_OVER) {
            if (!ui.over++) {
                play_music(MU_WIN);
                prefs.games++;
                if (gn.winner >= 0) prefs.wins[gn.winner]++;
                keep();
            }
            if (fresh & IN_FIRE)
                again();
        }
    } else if (ui.screen == U_SETUP) {
        menu_keys(fresh);
        if (ui.screen != U_SETUP)
            return;
        in = 0;
    } else {
        if (fresh & (IN_FIRE | IN_HOP))
            to_setup(), play_sound(SO_POP);
        in = 0;
    }
    if (ui.screen != U_PLAY && gn.phase == T_OVER && ++ui.over > 300) {
        ui.theme = (ui.theme + 1) % PLACES;
        game_new(dice);
    }
    int flood = gn.warned, had = gulls.t;
    for (int i = 0; i < SHOTS; i++)
        had |= gn.shot[i].on && gn.shot[i].kind == DROPPING;
    gn_step(in);
    if (!had)
        for (int i = 0; i < SHOTS; i++)
            if (gn.shot[i].on && gn.shot[i].kind == DROPPING) {
                gulls.dir = gn.shot[i].dir, gulls.t = 150, gulls.x = gn.shot[i].x / Q - gulls.dir * 260;
                break;
            }
    if (gulls.t)
        gulls.t--, gulls.x += gulls.dir * 5;
    if (gn.warned && !flood)
        ui.news = "The water is rising!", ui.news_t = 200;
    if (ui.news_t) ui.news_t--;
    if (ui.shake) ui.shake--;
    for (int i = 0; i < SNAILS; i++)
        if (says[i].t) says[i].t--;
    for (int i = 0; i < 10; i++)
        if (bangs[i].t) bangs[i].t--;
    for (int i = 0; i < 320; i++)
        if (bits[i].life) {
            bits[i].life--, bits[i].x += bits[i].vx, bits[i].y += bits[i].vy;
            if (!bits[i].floats) {
                bits[i].vy += 22;
                if (solid(bits[i].x / Q, bits[i].y / Q)) bits[i].vy = -bits[i].vy / 3, bits[i].vx /= 2;
            } else {
                bits[i].vx = bits[i].vx * 15 / 16, bits[i].vy = bits[i].vy * 15 / 16;
            }
        }
    camera();
}
static void game_click(int x, int y)                    /* in dots of the small screen */
{
    if (ui.screen == U_TITLE) {
        to_setup(), play_sound(SO_POP);
    } else if (ui.screen == U_SETUP) {
        for (int r = 0; r < ROWS; r++)
            if (y >= row_y(r) && y < row_y(r) + (r < 4 || r == 8 ? 20 : 17) && x >= 40 && x < 344) {
                ui.row = (uint8_t)r;
                if (r == 8) let_loose();
                else change_row(x > 200 && x < 240 ? -1 : 1);
                return;
            }
    } else if (ui.paused) {
        ui.paused = 0;
    } else if (ui.bag) {
        int c = (x - 40) / 43, r = (y - 46) / 40;
        if (x >= 40 && c < 7 && y >= 46 && r < 2) bag_take(r * 7 + c);
        else ui.bag = 0;
    } else if (gn.phase == T_OVER) {
        again();
    } else if (gn.phase == T_PLAY && person()) {
        if (y > SH - 32 && x > 36 && x < 170) {
            bag_open();
        } else if (arms[gn.t[gn.team].weapon].point) {
            int nx = x + ui.camx, ny = y + ui.camy;
            gn.tx = nx < 0 ? 0 : nx > WW - 1 ? WW - 1 : nx, gn.ty = ny < 0 ? 0 : ny > gn.water ? gn.water : ny;
            if (me()->state == S_STAND) gn.moved = 1, fire();
        }
    } else if (gn.phase == T_READY && person()) {
        gn.wait = 1;
    }
}
static void game_first(void)
{
    if (prefs.magic != SM_MAGIC || prefs.per < 1 || prefs.per > PER || prefs.health > 2 || prefs.secs > 2 || prefs.place > PLACES || prefs.kind[0] >= KINDS || prefs.kind[1] >= KINDS || prefs.kind[2] >= KINDS || prefs.kind[3] >= KINDS) {
        memset(&prefs, 0, sizeof prefs);
        prefs.magic = SM_MAGIC, prefs.per = 3, prefs.health = 1, prefs.secs = 1, prefs.place = PLACES;
        prefs.kind[0] = K_PERSON, prefs.kind[1] = K_EASY;
    }
    to_title();
}
