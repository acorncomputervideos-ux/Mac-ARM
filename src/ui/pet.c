/* The desktop hedgehog: see pet.h. Original code and artwork. */
#include "ui/pet.h"
#include "ui/wm.h"
#include "toolbox/eventmgr.h"
#include "toolbox/menus.h"
#include "toolbox/windows.h"
#include "kprintf.h"
#include "settings.h"
#include "timer.h"

enum { AW = 24, AH = 16, S = 2, PW = AW * S + 24, PH = AH * S + 20 };   /* the picture, with room for a "z" */

/* k outline, b spines, l spines in the light, f face, h cheek, p foot */
static const char *const top[13] = {
    "........................",
    "......k..k..k...........",
    "....k.kkbkkbkk.k........",
    "...kkbblbblbblkkk.......",
    "..kklbbbbbbbbbbbbk......",
    "..kbbblbblbblbblbbkk....",
    ".kkblbbbbbbbbbbbbkffk...",
    ".kbbbbblbblbblbbkfffffk.",
    "kkblbbbbbbbbbbbbkffeeffk",
    ".kbbbblbblbblbbkfffeefkk",
    "kkblbbbbbbbbbbbkhhffffkk",
    ".kkbbblbblbbbbfkhhffffk.",
    "..kkbbfffffffffffffkkk..",
};
static const char *const legs[4][3] = {
    { "...kkfffffffffffffk.....", "....kppk......kppk......", ".....kk........kk......." },
    { "...kkfffffffffffffk.....", ".....kppk....kppk.......", "......kk......kk........" },
    { "...kkfffffffffffffk.....", "......kppk..kppk........", ".......kk....kk........." },
    { "...kkfffffffffffffk.....", "...kppk........kppk.....", "....kk..........kk......" },
};
static const char *const ball[2][16] = { {
    "........................", ".........k..k...........", "......k.kkkkkk.k........", ".......kkblbbkk.........",
    ".....kkkbbbbblkkk.......", ".....kblbblbbbbbk.......", "....kkbbbbbbblbbkk......", ".....klbblbbbbbbk.......",
    "....kkbbbbbblbblkk......", ".....kbblbbbbbbbk.......", "....kkbbbbblbbbbkk......", ".....klbbbbbbblbk.......",
    "......kkblbblbkk........", ".....k.kkbbbbkk.k.......", ".........kkkk...........", "........................" }, {
    "........................", ".......k...k..k.........", ".....k..kkkkkk..........", "......kkkbblbkkk........",
    "....k.kbbbbbbbbk........", ".....kbblbblbblbkk......", ".....kkbbbbbbbbbk.......", "....kkblbblbblbbk.......",
    ".....kbbbbbbbbbbkk......", "....kkbblbblbbbbk.......", ".....klbbbbbbblbkk......", ".....kbbblbbbbbbk.......",
    "....k.kkbbblbbkk........", "......kkkbbbbkk.k.......", ".......k..kkkk..........", "........................" } };

static uint32_t colour(char c)
{
    switch (c) {
    case 'k': return 0xff34221a;
    case 'b': return 0xff7a5638;
    case 'l': return 0xffb48a5c;
    case 'f': return 0xfff2d6ae;
    case 'h': return 0xfff0a890;
    case 'e': return 0xff18100c;
    case 'p': return 0xffd9a878;
    }
    return 0;
}

enum state { SIT, WALK, CHASE, JUMP, FALL, ROLL, NAP };
static struct {
    enum state st;
    int x, y;                           /* its feet, in the middle; 1/16 pixels */
    int dir, vx, vy;
    int left;                           /* steps until it thinks again */
    int step;                           /* for its legs */
    int jx, jy, tx, ty, jt, jn;         /* a jump: from, to, how far through */
    bool to_nap;
    uint32_t born;
} pet;
static int on = -1;
static bool shown;
static uint32_t rng = 0x1d872b41;

static int rnd(int n)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

bool pet_on(void)
{
    if (on < 0)
        on = strcmp(settings_get("desktop.pet", "on"), "off") != 0;
    return on;
}

void pet_set_on(bool v)
{
    on = v;
    pet.born = 0;                       /* it comes back from the side */
    settings_set("desktop.pet", v ? "on" : "off");
    settings_save();
    if (!v)
        pet_hide();
}

void pet_hide(void)
{
    if (shown)
        gfx_pet_set(NULL, 0, 0, 0, 0);
    shown = false;
}

/* ---- where it can stand ---- */
struct ledge { int x0, x1, y; };
#define MAXLEDGE 24
static struct ledge ledges[MAXLEDGE];
static int nledges;

static void window_rect(WindowPtr w, rect_t *r)
{
    Ptr p = rd32(rd32(w + wStrucRgn));                  /* the region: its size, then its bounds */
    int t = (int16_t)rd16(p + 2), l = (int16_t)rd16(p + 4), b = (int16_t)rd16(p + 6), rt = (int16_t)rd16(p + 8);
    *r = R(l, t, rt - l, b - t);
}

/* The parts of every window's top edge that no window in front covers. */
static void find_ledges(rect_t bin)
{
    nledges = 0;
    ledges[nledges++] = (struct ledge){ 0, screen.w, screen.h - 1 };
    ledges[nledges++] = (struct ledge){ bin.x + 6, bin.x + bin.w - 6, bin.y + 2 };
    rect_t over[24];
    int n = 0;
    for (WindowPtr w = wm_first_window(); w && n < 24; w = wm_next_window(w)) {
        if (!wm_is_visible(w))
            continue;
        rect_t r;
        window_rect(w, &r);
        if (r.y > MENU_H + 34) {                /* room to stand under the menu bar */
            int x = MAX(r.x, 0), end = MIN(r.x + r.w, screen.w);
            while (x < end && nledges < MAXLEDGE) {
                int stop = end, skip = 0;
                for (int i = 0; i < n; i++) {
                    if (r.y < over[i].y - 2 || r.y > over[i].y + over[i].h)
                        continue;
                    if (x >= over[i].x && x < over[i].x + over[i].w)
                        skip = MAX(skip, over[i].x + over[i].w);
                    else if (over[i].x > x)
                        stop = MIN(stop, over[i].x);
                }
                if (skip) {
                    x = skip;
                    continue;
                }
                if (stop - x > 30)
                    ledges[nledges++] = (struct ledge){ x, stop, r.y + 1 };
                x = stop + 1;
            }
        }
        over[n++] = r;
    }
}

static const struct ledge *under(int x, int y)          /* the one these feet are on */
{
    for (int i = 0; i < nledges; i++)
        if (y == ledges[i].y && x >= ledges[i].x0 && x < ledges[i].x1)
            return &ledges[i];
    return NULL;
}

/* ---- what it does ---- */
static void jump_to(int x, int y)
{
    pet.st = JUMP;
    pet.jx = pet.x / 16;
    pet.jy = pet.y / 16;
    pet.tx = x;
    pet.ty = y;
    pet.jt = 0;
    int far = ABS(x - pet.jx) + ABS(y - pet.jy) * 2;
    pet.jn = MIN(MAX(far / 16, 10), 34);
    pet.dir = x < pet.jx ? -1 : 1;
}

static void sit(int steps)
{
    pet.st = SIT;
    pet.left = steps;
}

static void think(const struct ledge *l, rect_t bin)
{
    int x = pet.x / 16;
    if (pet.to_nap || rnd(14) == 0) {                   /* sleepy: off to the Bin */
        pet.to_nap = true;
        if (l && l->y == bin.y + 2) {
            pet.to_nap = false;
            pet.st = NAP;
            pet.left = 500 + rnd(700);
        } else {
            jump_to(bin.x + bin.w / 2, bin.y + 2);
        }
        return;
    }
    switch (rnd(6)) {
    case 0:
    case 1:
        sit(30 + rnd(70));
        break;
    case 2: {                                           /* somewhere else */
        const struct ledge *t = &ledges[rnd(nledges)];
        if (t != l) {
            jump_to(t->x0 + 16 + rnd(MAX(1, t->x1 - t->x0 - 32)), t->y);
            break;
        }
    }
        /* fallthrough */
    default:
        pet.st = WALK;
        pet.left = 40 + rnd(160);
        if (rnd(3) == 0)
            pet.dir = -pet.dir;
        if (l && x < l->x0 + 40)
            pet.dir = 1;
        else if (l && x > l->x1 - 40)
            pet.dir = -1;
    }
}

static void move(rect_t bin)
{
    static Point was;
    Point m = em_mouse();
    int mx = m.h - was.h, my = m.v - was.v;
    was = m;
    int x = pet.x / 16, y = pet.y / 16;
    bool touching = ABS(m.h - x) < 22 && m.v > y - 32 && m.v < y + 4;
    if (touching && ABS(mx) + ABS(my) > 24 && pet.st != JUMP && pet.st != FALL && pet.st != ROLL) {
        pet.st = ROLL;                                  /* bowled over */
        pet.vx = (mx < 0 ? -1 : 1) * MIN(ABS(mx) * 6 + 60, 260);
        pet.dir = mx < 0 ? -1 : 1;
    }
    const struct ledge *l = under(x, y);
    if (!l && pet.st != JUMP && pet.st != FALL) {       /* the window went from under it */
        pet.vx = pet.st == ROLL ? pet.vx : 0;
        pet.st = FALL;
        pet.vy = 0;
    }
    static uint32_t chase_at;
    if ((pet.st == SIT || pet.st == WALK) && ABS(mx) + ABS(my) > 6 && TickCount() > chase_at) {
        chase_at = TickCount() + 600;
        if (rnd(3) == 0) {
            pet.st = CHASE;
            pet.left = 140;
            pet.to_nap = false;
        }
    }
    switch (pet.st) {
    case SIT:
        if (--pet.left <= 0)
            think(l, bin);
        break;
    case NAP:
        if (--pet.left <= 0 || (touching && (mx || my)))
            sit(40);
        break;
    case WALK:
    case CHASE: {
        int speed = pet.st == CHASE ? 70 : 24;
        if (pet.st == CHASE) {
            int d = m.h - x;
            if (ABS(d) > 12)
                pet.dir = d < 0 ? -1 : 1;
            else {                                      /* below it: a leap at the pointer, or a rest */
                pet.left -= 10;
                speed = 0;
                if (m.v < y - 40 && m.v > y - 260 && rnd(8) == 0) {
                    pet.st = FALL;
                    pet.vx = 0;
                    pet.vy = -140;
                    break;
                }
            }
        }
        int nx = pet.x + pet.dir * speed;
        pet.step += speed;
        if (nx / 16 < 14 || nx / 16 > screen.w - 14)
            pet.dir = -pet.dir;
        else if (l && (nx / 16 < l->x0 + 4 || nx / 16 >= l->x1 - 4)) {
            if (pet.st == CHASE || rnd(4) == 0) {       /* over the edge */
                pet.x = nx + pet.dir * 128;
                pet.vx = pet.dir * 30;
                pet.vy = -40;
                pet.st = FALL;
                break;
            }
            pet.dir = -pet.dir;
        } else
            pet.x = nx;
        if (--pet.left <= 0)
            think(l, bin);
        break;
    }
    case JUMP: {
        pet.jt++;
        int high = 40 + ABS(pet.ty - pet.jy) / 8, n = pet.jn, t = pet.jt;
        pet.x = (pet.jx * 16) + (pet.tx - pet.jx) * 16 * t / n;
        pet.y = (pet.jy * 16) + (pet.ty - pet.jy) * 16 * t / n - high * 16 * 4 * t * (n - t) / (n * n);
        if (t >= n) {
            pet.x = pet.tx * 16;
            pet.y = pet.ty * 16;
            if (under(pet.tx, pet.ty)) {
                sit(pet.to_nap ? 8 : 15);
            } else {                                    /* it moved meanwhile */
                pet.st = FALL;
                pet.vx = pet.vy = 0;
            }
        }
        break;
    }
    case FALL: {
        pet.vy = MIN(pet.vy + 12, 320);
        int ny = pet.y + pet.vy;
        pet.x = MIN(MAX(pet.x + pet.vx, 14 * 16), (screen.w - 14) * 16);
        int best = 0;
        for (int i = 0; i < nledges && pet.vy > 0; i++)
            if (pet.x / 16 >= ledges[i].x0 && pet.x / 16 < ledges[i].x1 && ledges[i].y * 16 > pet.y &&
                ledges[i].y * 16 <= ny && (!best || ledges[i].y < best))
                best = ledges[i].y;
        pet.y = best ? best * 16 : MIN(ny, (screen.h - 1) * 16);
        if (best || pet.y >= (screen.h - 1) * 16)
            sit(20);
        break;
    }
    case ROLL:
        pet.x += pet.vx;
        pet.step += ABS(pet.vx);
        if (pet.x < 14 * 16 || pet.x > (screen.w - 14) * 16) {
            pet.x = pet.x < 14 * 16 ? 14 * 16 : (screen.w - 14) * 16;
            pet.vx = -pet.vx;
        }
        pet.vx -= pet.vx / 24 + (pet.vx > 0 ? 1 : -1);
        if (ABS(pet.vx) < 12)
            sit(50);
        break;
    }
}

static void draw(void)
{
    static uint32_t px[PW * PH];
    static int sig = -1;
    bool balled = pet.st == ROLL || pet.st == NAP;
    int leg = pet.st == WALK || pet.st == CHASE ? pet.step / 100 % 4 : pet.st == JUMP || pet.st == FALL ? 3 : 0;
    int turn = pet.st == ROLL ? pet.step / 160 % 2 : 0;
    int z = pet.st == NAP ? 1 + pet.left / 16 % 3 : 0;
    bool blink = pet.st == SIT && pet.left % 40 < 3;
    bool flip = pet.dir < 0;
    int now = balled << 8 | leg << 6 | turn << 5 | z << 3 | blink << 1 | flip;
    int at_x = pet.x / 16 - AW * S / 2, at_y = pet.y / 16 - PH + (balled ? 2 : 0);
    if (now != sig) {
        sig = now;
        memset(px, 0, sizeof px);
        for (int y = 0; y < AH; y++)
            for (int x = 0; x < AW; x++) {
                const char *row = balled ? ball[turn][y] : y < 13 ? top[y] : legs[leg][y - 13];
                char c = row[flip ? AW - 1 - x : x];
                if (c == 'e' && blink)
                    c = y == 9 ? 'k' : 'f';
                uint32_t v = colour(c);
                if (v)
                    for (int k = 0; k < S * S; k++)
                        px[(PH - AH * S + y * S + k / S) * PW + x * S + k % S] = v;
            }
        /* a "z" or two, rising from it */
        for (int k = 0; k < z; k++) {
            int zx = 36 + k * 9, zy = 16 - k * 7, n = 5 + k;
            for (int i = 0; i < n; i++)
                for (int t = 0; t < 2; t++) {
                    px[zy * PW + zx + i + t] = px[(zy + n - 1) * PW + zx + i + t] = 0xff4a3a9a;
                    px[(zy + i) * PW + zx + n - 1 - i + t] = 0xff4a3a9a;
                }
        }
    }
    gfx_pet_set(px, PW, PH, at_x, at_y);
    shown = true;
}

void pet_idle(rect_t bin)
{
    static uint64_t next;
    if (!pet_on())
        return;
    if (mm_bar_hidden()) {                              /* a program has the whole screen */
        pet_hide();
        return;
    }
    uint64_t t = timer_us();
    if (t < next)
        return;
    next = t + 45000;
    find_ledges(bin);
    if (!pet.born) {
        pet.born = 1;
        rng ^= (uint32_t)t;
        pet.x = 20 * 16;
        pet.y = (screen.h - 1) * 16;
        pet.dir = 1;
        pet.st = WALK;
        pet.left = 120;
    }
    int ox = pet.x / 16, oy = pet.y / 16;
    enum state was = pet.st;
    move(bin);
    if (!shown || pet.x / 16 != ox || pet.y / 16 != oy || pet.st != was || pet.st == SIT || pet.st == NAP)
        draw();
}
