/* Edwin, the desktop cat: see pet.h. Original code and artwork. */
#include "ui/pet.h"
#include "ui/christmas.h"
#include "ui/petsay.h"
#include "ui/weather.h"
#include "ui/wm.h"
#include "toolbox/eventmgr.h"
#include "toolbox/menus.h"
#include "toolbox/windows.h"
#include "kprintf.h"
#include "settings.h"
#include "timer.h"
#include "toolbox/sound.h"

#include "toolbox/process.h"
#include "ui/edwin.h"
#include "clock.h"
enum { PW = EW, PH = EH + 14 };         /* the picture, with room above for a "z" or a heart */

enum state { SIT, WALK, CHASE, JUMP, FALL, FLOP, NAP, WASH, STRETCH, PURR, EAT, BAT, ZOOM, SHOVE };
static struct {
    enum state st;
    int x, y;                           /* its feet, in the middle; 1/16 pixels */
    int dir, vx, vy;
    int left;                           /* steps until it thinks again */
    int step;                           /* for its legs */
    int jx, jy, tx, ty, jt, jn;         /* a jump: from, to, how far through */
    bool to_nap;
    bool fish;                          /* there is one for him */
    int post;                           /* steps he still carries the letters for */
    int stood;                          /* step, when last drawn */
    int stroked;                        /* how much, lately */
    uint32_t born;
    int saying, letters;                /* steps it has been up, how many letters it has; 0: silent */
    int say_in;                         /* steps until he next has something to say */
    int gap;                            /* steps until the next line of a joke */
    int cross;                          /* clicks lately, times 260 */
    bool to_zoom;                       /* about to run about for no reason */
} pet;
static struct { int on, x, y, vx, vy, t; } mug;         /* somebody's. on: 1 where it was left, 2 on its way down, 3 in bits; x, y: 1/16 */
static void mug_gone(void);
static int on = -1;
static int fish_given;
static uint32_t fed_at = 1;             /* 1: not looked up yet */
static uint64_t huff;                   /* when he last went off in one */
static void hush(void);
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

/* ---- what he has to say ---- */
static int talks = -1;
bool pet_talks(void)
{
    if (talks < 0)
        talks = strcmp(settings_get("desktop.petsay", "on"), "off") != 0;
    return talks;
}

static uint32_t dice(void) { return (uint32_t)rnd(1 << 30); }
static void hush(void)
{
    pet.saying = 0;
    petsay_end();
}
static void say(enum say why, bool aloud)
{
    static const uint8_t voice[] = { SND_UI_MEOW, SND_UI_MEOW, SND_UI_PRRP, SND_UI_YOWL, SND_UI_MIP, SND_UI_MEW };
    pet.gap = 0, petsay_drop();
    if ((!pet_talks() && why != SAY_HUSHED) || mug.on)
        return;
    int p = proc_front();
    struct say_about a = { p > 0 ? proc_name(p) : NULL, clock_state() == CLOCK_GUESS ? -1 : (int)(clock_now() / 3600 % 24), why == SAY_ANY ? files_bin_count() : 0, christmas_on(), weather_kind() };
    pet.letters = petsay_begin(petsay_line(why, &a, dice));
    pet.saying = 1;
    pet.say_in = 1500 + rnd(3000);      /* a minute or three */
    if (aloud)
        snd_ui((enum snd_ui)voice[rnd((int)sizeof voice)]);
}
static void go_on(void)                 /* the next line of what he began */
{
    const char *s = mug.on || !pet_talks() ? NULL : petsay_more();
    if (!s)
        return;
    pet.letters = petsay_begin(s);
    pet.saying = 1;
    snd_ui(rnd(2) ? SND_UI_MIP : SND_UI_MEW);
}
static void talk(void)                  /* a step of it */
{
    if (!pet.saying)
        return;
    bool flying = pet.st == JUMP || pet.st == FALL || pet.st == FLOP;
    if (++pet.saying > pet.letters / 2 + 70 + pet.letters || (flying && pet.saying > 60)) {
        hush();
        if (flying)
            petsay_drop();
        pet.gap = flying ? 0 : 16;
        return;
    }
    petsay_at(pet.x / 16 + pet.dir * 10, pet.y / 16 - EH - 2, MIN(pet.saying, pet.letters));
}

void pet_set_talks(bool v)
{
    if (!v && pet_on())
        say(SAY_HUSHED, false);
    talks = v;
    settings_set("desktop.petsay", v ? "on" : "off");
    settings_save();
    if (v && pet_on())
        say(SAY_BACK, true);
}

void pet_feed(void)
{
    if (!pet_on())
        pet_set_on(true);
    pet.fish = true;
    fish_given++;
    fed_at = clock_now();
    char t[16];
    ksnprintf(t, sizeof t, "%u", fed_at);
    settings_set("desktop.pet.fed", t);
    settings_save();
}
uint32_t pet_fed(void)
{
    if (fed_at == 1) {
        fed_at = 0;
        for (const char *s = settings_get("desktop.pet.fed", ""); *s >= '0' && *s <= '9'; s++)
            fed_at = fed_at * 10 + (uint32_t)(*s - '0');
    }
    return fed_at;
}
int pet_today(int *fish)                /* (nfsys.h: kCatAway, kCatAbout, kCatAsleep, kCatOffended) */
{
    *fish = fish_given;
    return !pet_on() ? 0 : huff && timer_us() - huff < 20 * 60000000ull ? 3 : pet.st == NAP ? 2 : 1;
}

void pet_hide(void)
{
    if (shown)
        gfx_pet_set(NULL, 0, 0, 0, 0);
    shown = false;
    hush();
    pet.gap = 0;
    mug_gone();
}

static char post_app[256], post_open[256];
void pet_post(int letters, const char *app)
{
    if (!pet_on() || letters < 1)
        return;
    ksnprintf(post_app, sizeof post_app, "%s", app);
    pet.post = 2700;                    /* two minutes */
    snd_ui(SND_UI_MEW);
    say(SAY_POST, false);
}

bool pet_wants(char *app, int cap)
{
    if (!post_open[0])
        return false;
    ksnprintf(app, (size_t)cap, "%s", post_open);
    post_open[0] = 0;
    return true;
}

static bool night(void)                 /* by a clock that somebody has set */
{
    int h = (int)(clock_now() / 3600 % 24);
    return clock_state() != CLOCK_GUESS && (h >= 22 || h < 6);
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
        if (r.y > MENU_H + EH + 4) {                /* room to stand under the menu bar */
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
    const struct ledge *front = nledges > 2 ? &ledges[2] : NULL;        /* the window that is worked in */
    if (pet.post) {                                     /* the post: to where it will be seen, and there he waits */
        pet.to_nap = false;
        if (front && l != front && front->x1 - front->x0 > 60)
            jump_to(front->x0 + 30 + rnd(front->x1 - front->x0 - 60), front->y);
        else if (!front && l != &ledges[0])
            jump_to(60 + rnd(screen.w - 120), ledges[0].y);
        else
            sit(200);
        return;
    }
    int h = clock_state() == CLOCK_GUESS ? -1 : (int)(clock_now() / 3600 % 24);
    if (pet.to_zoom || (!pet.to_nap && rnd(h >= 2 && h < 5 ? 7 : 40) == 0)) {    /* about nothing, at full speed, best of all at three in the morning */
        pet.to_zoom = l != &ledges[0];
        if (pet.to_zoom) {
            jump_to(MIN(MAX(x, 60), screen.w - 60), ledges[0].y);
        } else {
            pet.st = ZOOM;
            pet.left = 130 + rnd(120);
            snd_ui(SND_UI_CHATTER);
        }
        return;
    }
    if (l && l != &ledges[0] && l != &ledges[1] && l->y < screen.h - 160 && l->x1 - l->x0 > 130 && !mug.on && !pet.to_nap && rnd(40) == 0) {
        bool left = x - l->x0 < l->x1 - x;              /* somebody has left a mug near the edge */
        int mx = left ? l->x0 + 13 : l->x1 - 13;
        if (mx > 40 && mx < screen.w - 40) {
            hush();
            mug.on = 1, mug.x = mx * 16, mug.y = l->y * 16, mug.vx = mug.vy = mug.t = 0;
            pet.st = SHOVE;
            pet.left = 70;
            return;
        }
    }
    if (pet.to_nap || rnd(night() ? 3 : 14) == 0) {     /* sleepy: off to the Bin */
        pet.to_nap = true;
        if (l && l->y == bin.y + 2) {
            pet.to_nap = false;
            pet.st = NAP;
            pet.left = (500 + rnd(700)) * (night() ? 4 : 1);
        } else {
            jump_to(bin.x + bin.w / 2, bin.y + 2);
        }
        return;
    }
    switch (rnd(8)) {
    case 0:
    case 1:
        sit(40 + rnd(120));
        break;
    case 5:
        pet.st = WASH;
        pet.left = 90 + rnd(90);
        break;
    case 6:
        if (rnd(2)) {
            pet.st = STRETCH;
            pet.left = 36;
            break;
        }
        sit(60);
        break;
    case 2: {                                           /* somewhere else */
        const struct ledge *t = front && rnd(5) < 3 ? front : &ledges[rnd(nledges)];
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

/* ---- the mug ---- */
enum { MUG_W = 52, MUG_H = 24 };
static void mug_gone(void)
{
    if (mug.on && !pet.saying)
        gfx_say_set(NULL, R(0, 0, 0, 0));
    mug.on = 0;
}
static void mug_step(void)
{
    static uint32_t px[MUG_W * MUG_H];
    static const char *const art[14] = { "kkkkkkkkkkk...", "kcccccccccckk.", "kwwwwwwwwwk.kk", "kwwwwwwwwwk..k", "kbbbbbbbbbk..k", "kwwwwwwwwwk..k", "kbbbbbbbbbk.kk", "kwwwwwwwwwkkk.", "kwwwwwwwwgk...", "kwwwwwwwwgk...", "kwwwwwwwggk...", ".kwwwwwggk....", "..kkkkkkk.....", ".............." };
    static const int8_t bit[7][4] = { { -22, 1, 5, 4 }, { -13, -5, 4, 3 }, { -6, 2, 7, 5 }, { 2, -7, 4, 4 }, { 8, 1, 6, 4 }, { 15, -3, 3, 3 }, { 20, 2, 5, 3 } };
    if (!mug.on)
        return;
    if (mug.on == 1 && pet.st != SHOVE)                 /* he was called away, or the window went: down it goes */
        mug.on = 2;
    if (mug.on == 2) {
        mug.vy = MIN(mug.vy + 14, 400);
        mug.x = MIN(MAX(mug.x + mug.vx, 28 * 16), (screen.w - 28) * 16), mug.y += mug.vy;
        if (mug.y >= (screen.h - 1) * 16) {
            mug.y = (screen.h - 1) * 16, mug.on = 3, mug.t = 0;
            snd_ui(SND_UI_CRASH);
        }
    } else if (mug.on == 3 && ++mug.t > 45) {
        mug_gone();
        say(SAY_SHOVED, false);
        return;
    }
    memset(px, 0, sizeof px);
    if (mug.on < 3) {
        for (int y = 0; y < 14; y++)
            for (int x = 0; x < 14; x++) {
                char c = art[y][x];
                if (c != '.')
                    px[(MUG_H - 14 + y) * MUG_W + 19 + x] = c == 'k' ? 0xff30344c : c == 'c' ? 0xff5a3420 : c == 'b' ? 0xff3a6cd0 : c == 'g' ? 0xffc4c8dc : 0xfffafaff;
            }
    } else {
        int out = MIN(mug.t + 3, 9);
        for (int i = 0; i < 7; i++)
            for (int y = 0; y < bit[i][3]; y++)
                for (int x = 0; x < bit[i][2]; x++) {
                    int qx = MUG_W / 2 + bit[i][0] * out / 9 + x, qy = MUG_H - bit[i][3] + y - (out < 9 ? MAX(-bit[i][1], 0) + 2 : 0);
                    if (qx >= 0 && qx < MUG_W && qy >= 0 && qy < MUG_H)
                        px[qy * MUG_W + qx] = !y || !x ? 0xff30344c : i % 3 ? 0xfffafaff : 0xff3a6cd0;
                }
    }
    gfx_say_set(px, R(mug.x / 16 - MUG_W / 2, mug.y / 16 - MUG_H + 1, MUG_W, MUG_H));
}

static void move(rect_t bin)
{
    static Point was;
    Point m = em_mouse();
    int mx = m.h - was.h, my = m.v - was.v;
    was = m;
    int x = pet.x / 16, y = pet.y / 16;
    bool touching = ABS(m.h - x) < 24 && m.v > y - EH && m.v < y + 4, grounded = pet.st != JUMP && pet.st != FALL && pet.st != FLOP;
    int moved = ABS(mx) + ABS(my);
    if (pet.post) {
        static bool was_down;
        bool down = Button();
        pet.post--;
        if (down && !was_down && ABS(m.h - x) < 34 && m.v > y - EH - 4 && m.v < y + 4) {
            ksnprintf(post_open, sizeof post_open, "%s", post_app);
            pet.post = 0;
        }
        was_down = down;
        if (grounded && pet.post && pet.st != SIT && pet.st != WALK && pet.st != EAT)
            sit(4);
    }
    static bool pressed_before;
    bool pressed_now = !pet.post && Button();
    if (pet.cross)
        pet.cross--;
    if (pressed_now && !pressed_before && touching && grounded && pet.st != EAT && pet.st != SHOVE) {
        pet.cross += 260;                               /* he keeps count */
        if (pet.cross > 6 * 260) {
            say(SAY_FURIOUS, false);
            snd_ui(SND_UI_YOWL);
            pet.cross = 0, pet.to_nap = true;
            huff = timer_us();
            sit(45);
        } else if (pet.cross > 3 * 260) {
            say(SAY_CROSS, false);
            snd_ui(SND_UI_GRUMBLE);
        } else {
            say(SAY_CLICK, true);
        }
    }
    pressed_before = pressed_now;
    if (pet.gap && !pet.saying && --pet.gap == 0) {
        if (grounded)
            go_on();
        else
            pet.gap = 4;                                /* when he has landed */
        if (pet.saying && (pet.st == SIT || pet.st == WALK))
            sit(pet.letters * 3 / 2 + 100);             /* and he waits for the laugh */
    }
    if (pet.st == NAP && !pet.saying && !pet.gap && --pet.say_in <= 0)
        say(SAY_ASLEEP, false);
    if (!pet.saying && !pet.gap && --pet.say_in <= 0 && !pet.post && (pet.st == SIT || pet.st == WALK || pet.st == WASH)) {
        say(SAY_ANY, true);
        if (pet.saying)
            sit(pet.letters * 3 / 2 + 100);
    }
    if (pet.fish && grounded) {                         /* whatever he was doing */
        pet.fish = pet.to_nap = false;
        pet.st = EAT;
        pet.left = 160;
        snd_ui(SND_UI_MEW);
    }
    if (touching && moved && moved <= 28 && grounded && pet.st != EAT && pet.st != BAT) {         /* stroked: gently, for a little while */
        pet.stroked = MIN(pet.stroked + 6, 120);
        if (pet.stroked > 50) {
            if (pet.st != PURR)
                snd_ui(SND_UI_PURR);
            if (pet.st != PURR)
                say(SAY_STROKED, false);
            pet.st = PURR;
            pet.left = 60;
            pet.to_nap = false;
        }
    } else if (pet.stroked) {
        pet.stroked--;
    }
    if (touching && moved > 60 && grounded && pet.st != EAT) {
        pet.st = FLOP;                                  /* bowled over */
        snd_ui(SND_UI_MEW);
        say(SAY_BOWLED, false);
        pet.vx = (mx < 0 ? -1 : 1) * MIN(ABS(mx) * 6 + 60, 260);
        pet.dir = mx < 0 ? -1 : 1;
    }
    const struct ledge *l = under(x, y);
    for (int i = 2; !l && grounded && i < nledges; i++)         /* the window was dragged a little: he rides it */
        if (ABS(ledges[i].y - y) <= 24 && x >= ledges[i].x0 && x < ledges[i].x1)
            l = &ledges[i], pet.y = l->y * 16, y = l->y;
    if (!l && pet.st != JUMP && pet.st != FALL) {       /* the window went from under it */
        pet.vx = pet.st == FLOP ? pet.vx : 0;
        pet.st = FALL;
        pet.vy = 0;
    }
    static uint32_t chase_at, bat_at;
    int away = ABS(m.h - x);
    if ((pet.st == SIT || pet.st == WALK) && !pet.post && !touching && moved && moved < 40 && away >= 10 && away < 58 && m.v > y - 74 && m.v < y - 8 &&
        TickCount() > bat_at) {                         /* it is dangled in front of him */
        pet.st = BAT;
        pet.left = 40 + rnd(40);
        pet.dir = m.h < x ? -1 : 1;
        bat_at = TickCount() + 300;
    }
    if ((pet.st == SIT || pet.st == WALK) && !pet.post && ABS(mx) + ABS(my) > 6 && TickCount() > chase_at) {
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
        if (--pet.left <= 0) {
            pet.st = STRETCH;
            pet.left = 40;
            snd_ui(SND_UI_YAWN);
        }
        break;
    case BAT:
        if (away >= 10)
            pet.dir = m.h < x ? -1 : 1;
        if (--pet.left <= 0 || away > 90)
            sit(20 + rnd(30));
        break;
    case ZOOM:
        pet.dir = pet.x < 40 * 16 ? 1 : pet.x > (screen.w - 40) * 16 ? -1 : rnd(90) ? pet.dir : -pet.dir;
        pet.x += pet.dir * 210;
        pet.step += 150;
        if (--pet.left <= 0) {
            sit(80);
            say(SAY_ZOOMED, false);
            snd_ui(SND_UI_MIP);
        }
        break;
    case SHOVE: {
        int side = l && mug.x / 16 < (l->x0 + l->x1) / 2 ? -1 : 1, to = mug.x / 16 - side * 27;         /* he stands on the inside of it */
        if (!l || mug.on != 1) {
            sit(60);
        } else if (pet.left == 70 && ABS(to - x) > 3) {
            pet.dir = to < x ? -1 : 1;
            pet.x += pet.dir * 30;
            pet.step += 30;
        } else {
            pet.dir = side;
            if (--pet.left <= 0) {
                mug.on = 2, mug.vx = side * 40, mug.vy = -30;
                sit(150);
            } else if (pet.left < 44 && pet.left % 14 == 0) {
                mug.x += side * 48;                     /* a little further. Looks at you. A little further */
                snd_ui(SND_UI_DROP);
            }
        }
        break;
    }
    case WASH:
    case STRETCH:
    case PURR:
    case EAT:
        if (--pet.left <= 0 && pet.st == EAT) {          /* a good fish */
            pet.st = PURR;
            pet.left = 70;
            snd_ui(SND_UI_PURR);
            say(SAY_FED, false);
        } else if (pet.left <= 0)
            sit(30 + rnd(40));
        break;
    case WALK:
    case CHASE: {
        int speed = pet.st == CHASE ? 84 : 26;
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
        if (speed)
            pet.step += speed;
        if (nx / 16 < 24 || nx / 16 > screen.w - 24)
            pet.dir = nx / 16 < 24 ? 1 : -1, pet.x = MIN(MAX(pet.x, 24 * 16), (screen.w - 24) * 16);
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
        pet.x = MIN(MAX(pet.x + pet.vx, 24 * 16), (screen.w - 24) * 16);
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
    case FLOP:
        pet.x += pet.vx;
        pet.step += ABS(pet.vx);
        if (pet.x < 24 * 16 || pet.x > (screen.w - 24) * 16) {
            pet.x = pet.x < 24 * 16 ? 24 * 16 : (screen.w - 24) * 16;
            pet.vx = -pet.vx;
        }
        pet.vx -= pet.vx / 24 + (pet.vx > 0 ? 1 : -1);
        if (ABS(pet.vx) < 12)
            pet.stroked = 0, sit(50);
        break;
    }
}

static int pose(void)
{
    int n = pet.left;
    switch (pet.st) {
    case WALK:    return E_WALK + pet.step / 52 % 8;
    case CHASE:   return pet.step == pet.stood ? E_SIT : E_RUN + pet.step / 110 % 8;
    case JUMP:    return pet.jt * 2 < pet.jn ? E_LEAP : E_DROP;
    case FALL:    return pet.vy < 0 ? E_LEAP : E_DROP;
    case FLOP:    return E_FLOP + pet.step / 700 % 2;
    case NAP:     return E_NAP + n / 24 % 2;
    case WASH:    return E_WASH + n / 7 % 2;
    case EAT:     return E_EAT + (n > 120 ? 0 : n > 60 ? 1 : n > 24 ? 2 : 3);
    case STRETCH: return E_STRETCH;
    case BAT:     return E_BAT + n / 5 % 2;
    case ZOOM:    return E_RUN + pet.step / 110 % 8;
    case SHOVE:   return n == 70 ? E_WALK + pet.step / 52 % 8 : n < 44 && n % 14 < 6 ? E_BAT : n < 44 && n % 14 > 11 ? E_BLINK : E_SIT;
    case PURR:    return E_HAPPY + n / 14 % 2;
    default:      return (n % 90 < 3 ? E_BLINK : E_SIT) + n / 18 % 2;
    }
}

/* One of his pictures by itself, for the screen saver. */
void pet_picture(int what, int n, bool flip, uint32_t *px)
{
    static const uint8_t first[] = { E_WALK, E_RUN, E_SIT, E_BLINK, E_WASH, E_STRETCH, E_LEAP, E_DROP, E_NAP }, many[] = { 8, 8, 2, 2, 2, 1, 1, 1, 2 };
    const char *c = edwin[first[what] + n % many[what]];
    memset(px, 0, EW * EH * 4);
    for (int y = 0; y < EH; y++, c++)
        for (int x = 0; *c != '|';) {
            uint32_t v = edwin_colour(*c++);
            int k = 0;
            while (*c >= '0' && *c <= '9')
                k = k * 10 + *c++ - '0';
            for (k = MAX(k, 1); k && x < EW; k--, x++)
                px[y * EW + (flip ? EW - 1 - x : x)] = v;
        }
}

/* His hat at Christmas: red, with white fur, falling back over one ear. */
static void hat(uint32_t *px, int p, bool flip)
{
    static const char *const art[13] = {
        "......rrrr......",
        "....rrRRRRr.....",
        "...rrRRRRRRr....",
        "..rrrrRRRRRRr...",
        ".www.rrRRRRRr...",
        "wwwww.rrRRRRRr..",
        "wwwwg.rrRRRRRr..",
        ".wgg.rrrrRRRRRr.",
        "....wwwwwwwwwwww",
        "...wwwwwwwwwwwww",
        "...gwwwwwwwwwwwg",
        "....gggggggggggg",
        "................",
    };
    int hx = edwin_head[p][0] - 9, hy = PH - EH + edwin_head[p][1] - 16;
    for (int y = 0; y < 13; y++)
        for (int x = 0; x < 16; x++) {
            char c = art[y][x];
            int at = hx + x, row = hy + y;
            if (c != '.' && row >= 0 && row < PH && at >= 0 && at < PW)
                px[row * PW + (flip ? PW - 1 - at : at)] = c == 'w' ? 0xfffbfbff : c == 'g' ? 0xffc4cce0 : c == 'R' ? 0xffe0303c : 0xffa81828;
        }
}

static void draw(void)
{
    static uint32_t px[PW * PH];
    static int sig = -1;
    static const char *const heart[5] = { ".x.x.", "xxxxx", "xxxxx", ".xxx.", "..x.." };
    int p = pose(), z = pet.st == NAP ? 1 + pet.left / 16 % 3 : pet.st == PURR ? 1 + pet.left / 10 % 3 : 0;
    bool flip = pet.dir < 0;
    bool hatted = christmas_on();
    int now = hatted << 12 | p << 5 | (pet.post ? 16 : 0) | z << 1 | flip;
    if (now != sig) {
        sig = now;
        memset(px, 0, sizeof px);
        const char *c = edwin[p];
        for (int y = 0; y < EH; y++, c++)               /* a row: letters and how many */
            for (int x = 0; *c != '|';) {
                uint32_t v = edwin_colour(*c++);
                int n = 0;
                while (*c >= '0' && *c <= '9')
                    n = n * 10 + *c++ - '0';
                for (n = MAX(n, 1); n && x < EW; n--, x++)
                    if (v)
                        px[(PH - EH + y) * PW + (flip ? EW - 1 - x : x)] = v;
            }
        if (hatted)
            hat(px, p, flip);
        if (pet.post) {                                 /* an envelope in his mouth */
            int my = p >= E_SIT && p < E_WASH ? 33 : p < E_SIT ? 37 : p == E_LEAP ? 30 : 40, mx = p >= E_SIT && p < E_WASH ? 41 : 48;
            for (int j = 0; j < 11; j++)
                for (int i = 0; i < 16; i++) {
                    bool edge = !j || j == 10 || !i || i == 15, fold = j == MIN(i, 15 - i) * 3 / 4 + 1, seal = ABS(i - 7) + ABS(j - 6) < 3;
                    int at = mx + i;
                    px[(my + j) * PW + (flip ? EW - 1 - at : at)] = edge ? 0xff6a5a48 : seal ? 0xffc83838 : fold ? 0xffb8a888 : 0xfffdf6e4;
                }
        }
        /* a "z" or two, or hearts, rising from him */
        for (int k = 0; k < z; k++) {
            int up = pet.st == NAP ? 26 - k * 9 : 12 - k * 5, zx = (flip ? 18 - k * 6 : 40 + k * 6), n = 5 + k;
            if (pet.st == PURR) {
                for (int i = 0; i < 25; i++)
                    if (heart[i / 5][i % 5] == 'x')
                        px[(up + i / 5) * PW + zx + (k & 1) * 6 + i % 5] = 0xffe8587a;
                continue;
            }
            for (int i = 0; i < n; i++)
                for (int t = 0; t < 2; t++) {
                    px[up * PW + zx + i + t] = px[(up + n - 1) * PW + zx + i + t] = 0xff4a3a9a;
                    px[(up + i) * PW + zx + n - 1 - i + t] = 0xff4a3a9a;
                }
        }
    }
    gfx_pet_set(px, PW, PH, pet.x / 16 - PW / 2, pet.y / 16 - PH + 1);
    shown = true;
    pet.stood = pet.step;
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
        pet.x = 24 * 16;
        pet.y = (screen.h - 1) * 16;
        pet.dir = 1;
        pet.st = WALK;
        pet.left = 120;
        pet.say_in = 500 + rnd(500);                    /* he waits half a minute, to be polite */
    }
    int ox = pet.x / 16, oy = pet.y / 16;
    enum state was = pet.st;
    move(bin);
    if (pet.st != JUMP && pet.st != FALL)
        christmas_tread(pet.x / 16, pet.y / 16);
    if (!shown || pet.x / 16 != ox || pet.y / 16 != oy || pet.st != was || pet.st == SIT || pet.st >= NAP)
        draw();
    mug_step();
    talk();
}
