#pragma once
/*
 * Bedpan Alley: the title, the buttons and all the boards that open over
 * the hospital (original; docs/BEDPAN.md). Everything that can be pressed
 * is put in a list as it is drawn, and a press looks for it there. No
 * Toolbox: tests/host/bedpan_look.c plays it on a PC.
 */
enum { S_TITLE, S_PLACES, S_HOW, S_PLAY };
enum { P_NONE, P_ROOMS, P_THINGS, P_STAFF_, P_BOOKS, P_RULES, P_MENU, P_FOLK, P_THING_, P_ROOM, P_WON, P_LOST };
enum { TL_NONE, TL_ROOM, TL_THING, TL_HELD };
enum { IN_U = 1, IN_D = 2, IN_L = 4, IN_R = 8 };
enum { SO_CLICK = 1, SO_BUILD, SO_TILL, SO_CURED, SO_FAILED, SO_POST, SO_HONK, SO_BANG, SO_IDEA, SO_NO, SO_POP, SO_PURR, SO_MACHINE, SO_WIN, SO_BOING };
enum { BED_MAGIC = 0x42656431 };
static struct {
    uint32_t magic;
    uint8_t no_music, no_sound, stars[PLACES], saved, seen_how;
    uint16_t best[PLACES];
    uint32_t ever;                                              /* cured, in all of them */
    struct world kept;
} prefs;
static void play_sound(int id);                                 /* the window does these */
static void play_music(int id);
static void keep(void);
static void want_full(void);

static struct {
    int screen, back, panel, tab, sel, page, place;
    int tool, kind, face, drag, x0, y0, x1, y1, dx, dy, dway;   /* drag: 1 being drawn, 2 drawn */
    int px, py, cx, cy;                                         /* the pointer, and the square under it */
    bool down, panning, moved, on_map, half;
    int pan, speed, was, pan_x, pan_y, idle, t, credits;
    char note[96];
    int note_t, say_i, say_t, sad;
    int may, may_x, may_y, may_f, may_k;
    bool won_told;
} G;
struct btn { int16_t x, y, w, h, id, arg; };
static struct btn btn[120];
static int nbtn;
static struct { int16_t x, y, t, n; uint8_t what; } puff[24];
static int npuff;
static struct world aside;                                      /* a game that is waiting while the title shows its own */

enum { ID_NOTHING, ID_PANEL, ID_SPEED, ID_CLOSE, ID_TAB, ID_ROOM, ID_THING, ID_HIRE, ID_PRICE, ID_SURE, ID_REST, ID_BORROW, ID_LETTER, ID_PICK, ID_SACK, ID_SELL, ID_RAISE, ID_BUILD, ID_UNDO, ID_TURN,
       ID_RESUME, ID_SAVE, ID_HOW, ID_MUSIC, ID_SOUND, ID_FULL, ID_QUIT, ID_START, ID_ON, ID_PLACES, ID_PLACE, ID_BACK, ID_PAGE, ID_FOLLOW, ID_GUESS, ID_SHOO, ID_WALLS, ID_NEXT };

/* ---- enamel and tin ---- */
enum { CREAM_ = K_CREAM + 3, PAPER = K_CREAM + 4, INK_ = K_INK, DIM = K_CREAM + 1, HEAD = K_GREEN + 1, HEADL = K_GREEN + 2, WHITE_ = K_WHITE + 5, RED_ = K_RED + 2 };
static bool over(int x, int y, int w, int h) { return G.px >= x && G.px < x + w && G.py >= y && G.py < y + h; }
static void spot(int x, int y, int w, int h, int id, int arg)
{
    if (nbtn < (int)ARRAY_SIZE(btn))
        btn[nbtn++] = (struct btn){ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)id, (int16_t)arg };
}
static void plate(int x, int y, int w, int h, int face, int lit, int dark)
{
    rect(x + 1, y, w - 2, h, INK_), rect(x, y + 1, w, h - 2, INK_);
    rect(x + 1, y + 1, w - 2, h - 2, face);
    rect(x + 1, y + 1, w - 2, 1, lit), rect(x + 1, y + 1, 1, h - 2, lit);
    rect(x + 1, y + h - 2, w - 2, 1, dark), rect(x + w - 2, y + 1, 1, h - 2, dark);
}
static void shadow_box(int x, int y, int w, int h)
{
    for (int j = MAX(0, y); j < MIN(VH, y + h); j++)
        for (int i = MAX(0, x); i < MIN(VW, x + w); i++)
            scr[j * VW + i] = darker[darker[scr[j * VW + i]]];
}
static void board_(int x, int y, int w, int h, const char *title, bool shuts)   /* an enamel sign, screwed on */
{
    shadow_box(x + 4, y + 4, w, h);
    plate(x, y, w, h, CREAM_, K_CREAM + 5, K_CREAM + 1);
    rect(x + 3, y + 3, w - 6, 16, HEAD), rect(x + 3, y + 3, w - 6, 1, HEADL), rect(x + 3, y + 18, w - 6, 1, K_GREEN);
    text(x + 10, y + 5, title, WHITE_);
    spot(x, y, w, h, ID_NOTHING, 0);
    if (shuts) {
        bool o = over(x + w - 18, y + 4, 14, 14);
        plate(x + w - 18, y + 4, 14, 14, o ? K_RED + 3 : RED_, K_RED + 4, K_RED + 1);
        for (int i = 0; i < 6; i++)
            rect(x + w - 14 + i, y + 8 + i, 1, 1, WHITE_), rect(x + w - 13 + i, y + 8 + i, 1, 1, WHITE_), rect(x + w - 9 - i, y + 8 + i, 1, 1, WHITE_), rect(x + w - 8 - i, y + 8 + i, 1, 1, WHITE_);
        spot(x + w - 18, y + 4, 14, 14, ID_CLOSE, 0);
    }
}
static void button(int x, int y, int w, int h, const char *label, int id, int arg, int how_)    /* how_: 1 pressed in, 2 not now */
{
    bool o = how_ != 2 && over(x, y, w, h);
    int face = how_ == 2 ? K_GREY + 4 : how_ == 1 ? K_YELLOW + 3 : o ? K_WHITE + 5 : K_CREAM + 4, in = how_ == 1 || (o && G.down);
    plate(x, y, w, h, face, in ? K_CREAM + 1 : K_WHITE + 5, in ? K_WHITE + 5 : how_ == 2 ? K_GREY + 3 : K_CREAM + 1);
    text_mid(x, w, y + (h - 11) / 2 + in, label, how_ == 2 ? K_GREY + 2 : INK_);
    if (how_ != 2)
        spot(x, y, w, h, id, arg);
}
static int para(int x, int y, int w, const char *s, int col)    /* to a width; | is a new paragraph. Gives back the line after */
{
    char line[120];
    int n = 0, last = 0;
    for (;; s++) {
        if (*s && *s != '|' && n < 118) {
            line[n++] = *s, line[n] = 0;
            if (*s == ' ')
                last = n;
            if (text_w(line) <= w || !last)
                continue;
            int over_ = n - last;
            s -= over_, line[last] = 0;
            text(x, y, line, col), y += 12, n = last = 0;
            continue;
        }
        line[n] = 0, text(x, y, line, col), y += 12, n = last = 0;
        if (!*s)
            return y;
        y += 5;
    }
}
static void bar(int x, int y, int w, int v, int all, int col)
{
    rect(x, y, w, 7, INK_), rect(x + 1, y + 1, w - 2, 5, K_CREAM + 1);
    int n = (w - 2) * lim(v, 0, all) / MAX(all, 1);
    rect(x + 1, y + 1, n, 5, col + 2), rect(x + 1, y + 1, n, 2, col + 3);
}
static const char *pounds(int n)
{
    static char b[4][20];
    static int k;
    char *p = b[k++ & 3];
    const char *m = n < 0 ? "-" : "";
    n = ABS(n);
    if (n >= 1000000)
        SPRINT_N(p, 20, "%s`%d,%03d,%03d", m, n / 1000000, n / 1000 % 1000, n % 1000);
    else if (n >= 1000)
        SPRINT_N(p, 20, "%s`%d,%03d", m, n / 1000, n % 1000);
    else
        SPRINT_N(p, 20, "%s`%d", m, n);
    return p;
}
static void note(const char *s) { SPRINT_N(G.note, sizeof G.note, "%s", s), G.note_t = 200; }
static void text_out(int x, int y, const char *s, int col)      /* with a dark edge, to lie on the picture */
{
    static const int8_t at[8][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 } };
    for (int i = 0; i < 8; i++)
        text(x + at[i][0], y + at[i][1], s, INK_);
    text(x, y, s, col);
}

/* ---- starting and stopping ---- */
static void demo_begin(void)
{
    static const uint8_t from[] = { 1, 4, 2, 3 };
    static int turn;
    struct spot g;
    world_new(from[turn++ % 4], 5), W.demo = 1, W.cash += 40000, robot_new();
    for (int k = 1; k < KINDS; k++)
        W.know |= 1u << k;
    g = gate();
    look_at(g.x, g.y - 6), G.sad = 2600;                        /* months go by before anybody looks */
}
static void to_title(void)
{
    if (G.screen == S_PLAY || (G.screen == S_HOW && G.back == S_PLAY)) {
        W.sum = world_sum(), memcpy(&aside, &W, sizeof W), prefs.saved = W.won != 2, memcpy(&prefs.kept, &W, sizeof W);
        keep();
    }
    G.screen = S_TITLE, G.panel = P_NONE, G.tool = TL_NONE, G.idle = 0, npuff = 0, G.note_t = 0, G.say_t = 0;
    view_h = VH, demo_begin(), play_music(1);
}
static void begin(int where)
{
    world_new(where, 0x9e3779b9u ^ ((uint32_t)G.t * 2654435u + (uint32_t)where + 1));
    G.screen = S_PLAY, G.panel = P_NONE, G.tool = TL_NONE, G.speed = 1, G.won_told = false, npuff = 0, view_h = VH - BAR, G.say_t = 900;
    struct spot g = gate();
    look_at(g.x, g.y - 7), play_music(2), play_sound(SO_POST);
    note("Start with a Front Desk. It is under Things.");
}
static bool go_on(void)
{
    if (!prefs.saved)
        return false;
    memcpy(&W, &prefs.kept, sizeof W);
    if (!world_sound()) {
        prefs.saved = 0, note("The saved hospital has come to pieces. Sorry.");
        demo_begin();
        return false;
    }
    w_map();
    G.screen = S_PLAY, G.panel = P_NONE, G.tool = TL_NONE, G.speed = 0, G.won_told = W.won == 1, npuff = 0, view_h = VH - BAR, G.say_t = 900;
    struct spot g = gate();
    look_at(g.x, g.y - 7), play_music(2);
    note("The clock is stopped. Press Space when you are ready.");
    return true;
}

/* ---- what is being put down ---- */
static void room_rect(int *x, int *y, int *w, int *h)
{
    const struct room_kind *k = &room_kind[G.kind];
    int lo = MIN(k->w, k->h), hi = MAX(k->w, k->h), dx = G.x1 - G.x0, dy = G.y1 - G.y0;
    *w = ABS(dx) + 1, *h = ABS(dy) + 1;
    if (*w > *h || (*w == *h && k->w > k->h))
        *w = MAX(*w, hi), *h = MAX(*h, lo);
    else
        *w = MAX(*w, lo), *h = MAX(*h, hi);
    *x = dx < 0 ? G.x0 - *w + 1 : G.x0, *y = dy < 0 ? G.y0 - *h + 1 : G.y0;
}
static void room_drawn(void)
{
    int x, y, w, h;
    room_rect(&x, &y, &w, &h);
    bool door = false;
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++)
            door |= inside(x + a, y + b) && door_way(x + a, y + b);
    if (!floor_free(x, y, w, h))
        note(door ? "That would be in front of a door." : no_why[NO_ROOM_HERE]), G.drag = 0, play_sound(SO_NO);
    else if (W.cash < room_cost(G.kind, w, h))
        note(no_why[NO_MONEY]), G.drag = 0, play_sound(SO_NO);
    else if (!room_door(G.kind, x, y, w, h, &G.dx, &G.dy, &G.dway))
        note("It would be in everybody's way there. Try another place."), G.drag = 0, play_sound(SO_NO);
    else
        G.drag = 2, play_sound(SO_CLICK);
}
static void room_build(void)
{
    int x, y, w, h;
    room_rect(&x, &y, &w, &h);
    int r = room_put(G.kind, x, y, w, h, G.dx, G.dy, G.dway, false);
    if (r < 0) {
        note(no_why[-r]), play_sound(SO_NO), G.drag = 0;
        return;
    }
    play_sound(SO_BUILD), G.drag = 0, G.tool = TL_NONE;
    const struct room_kind *k = &room_kind[G.kind];
    if (k->staff[0] >= 0 && !count(k->staff[0])) {
        char b[96];
        SPRINT(b, "It needs a %s. They are under Staff.", k->staff[0] == DOCTOR ? "doctor" : k->staff[0] == NURSE ? "nurse" : "receptionist");
        note(b);
    }
}
static void door_to(int cx, int cy)                             /* the wall nearest to where was pressed */
{
    int x, y, w, h, way = -1;
    room_rect(&x, &y, &w, &h);
    if (cy < y && cx >= x && cx < x + w) way = N_, cy = y;
    else if (cy >= y + h && cx >= x && cx < x + w) way = S_, cy = y + h - 1;
    else if (cx < x && cy >= y && cy < y + h) way = W_, cx = x;
    else if (cx >= x + w && cy >= y && cy < y + h) way = E_, cx = x + w - 1;
    else if (cx >= x && cx < x + w && cy >= y && cy < y + h)
        way = cy == y + h - 1 ? S_ : cx == x + w - 1 ? E_ : cy == y ? N_ : cx == x ? W_ : -1;
    if (way < 0)
        return;
    if (room_put(G.kind, x, y, w, h, cx, cy, way, true) >= 0)
        G.dx = cx, G.dy = cy, G.dway = way, play_sound(SO_CLICK);
    else
        note("A door there would be no use to anybody."), play_sound(SO_NO);
}
static int thing_ok(void)                                       /* asked once for every square */
{
    if (G.may_x != G.cx || G.may_y != G.cy || G.may_f != G.face || G.may_k != G.kind || G.t % 30 == 0)
        G.may = W.cash < thing_kind[G.kind].cost ? NO_MONEY : inside(G.cx, G.cy) ? thing_may(G.kind, G.cx, G.cy, G.face) : NO_ROOM_HERE, G.may_x = G.cx, G.may_y = G.cy, G.may_f = G.face, G.may_k = G.kind;
    return G.may;
}
static void thing_face(void)                                    /* turned by itself to whichever wall is there */
{
    if (!(thing_kind[G.kind].flags & F_WALL) || !inside(G.cx, G.cy))
        return;
    if (!backed(G.kind, G.cx, G.cy, G.face) && backed(G.kind, G.cx, G.cy, !G.face))
        G.face = !G.face;
}
static void drop_tool(void)
{
    if (G.tool == TL_HELD && W.folk[G.sel].state == ST_HELD) {  /* back where they came from, or by the door */
        struct folk *p = &W.folk[G.sel];
        struct spot g = gate();
        if (!put_down(p, p->cx, p->cy))
            put_down(p, g.x, g.y - 1);
    }
    G.tool = TL_NONE, G.drag = 0;
}

/* ---- pressing ---- */
static int folk_at(int sx, int sy)
{
    int best = -1, q = 0;
    EACH(i) {
        const struct folk *p = &W.folk[i];
        int x = at_x(p->x, p->y), y = at_y(p->x, p->y);
        if (ABS(sx - x) < 9 && sy > y - 36 && sy < y + 4 && near_of(p->x, p->y) > q)
            q = near_of(p->x, p->y), best = i;
    }
    return best;
}
static int thing_at(int sx, int sy)                             /* what stands there, and is as tall as that */
{
    int best = -1, q = 0;
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        if (!t->kind)
            continue;
        const uint8_t *p = pic_at(P_THING + (t->kind * 2 + t->face) * 5);
        int x = at_x(t->x * ONE, t->y * ONE) - (int16_t)b16(p + 4), y = at_y(t->x * ONE, t->y * ONE) - (int16_t)b16(p + 6), w = b16(p), h = b16(p + 2), z = near_of(t->x * ONE, t->y * ONE);
        if (sx >= x && sx < x + w && sy >= y && sy < y + h && p[10 + (sy - y) * w + sx - x] && z > q)
            q = z, best = i;
    }
    return best;
}
static void open_(int panel) { drop_tool(), G.panel = panel, play_sound(SO_CLICK); }
static void map_press(void)
{
    bool on = G.cx >= 0 && inside(G.cx, G.cy);
    if (G.tool == TL_ROOM) {
        if (G.drag == 2) {
            door_to(G.cx, G.cy);
        } else if (on && ground_at(G.cx, G.cy)) {
            G.x0 = G.x1 = G.cx, G.y0 = G.y1 = G.cy, G.drag = 1;
        }
    } else if (G.tool == TL_THING) {
        int no = thing_ok();
        if (no) {
            note(no_why[no]), play_sound(SO_NO);
            return;
        }
        int i = thing_put(G.kind, G.cx, G.cy, G.face);
        G.may_x = -1;
        if (i < 0)
            note(no_why[-i]), play_sound(SO_NO);
        else if (play_sound(SO_BUILD), G.kind == T_DESK) {
            G.tool = TL_NONE;
            if (!count(CLERK))
                note("It needs a receptionist. They are under Staff.");
        }
    } else if (G.tool == TL_HELD) {
        if (put_down(&W.folk[G.sel], G.cx, G.cy))
            G.tool = TL_NONE, play_sound(SO_BOING);
        else
            note("They would rather not be put down there."), play_sound(SO_NO);
    } else {
        G.panning = true, G.moved = false, G.pan_x = G.px, G.pan_y = G.py;
    }
}
static void map_click(void)                                     /* pressed and let go in the same place */
{
    int i = folk_at(G.px, G.py);
    G.panel = P_NONE;
    if (i >= 0) {
        struct folk *p = &W.folk[i];
        if (p->what == CAT) {
            say(p, B_HEART, 3), play_sound(SO_PURR);
            return;
        }
        if (p->what == GOOSE)
            play_sound(SO_HONK);
        G.sel = i, G.panel = P_FOLK, play_sound(SO_CLICK);
    } else if ((i = thing_at(G.px, G.py)) >= 0) {
        bool whole = W.thing[i].kind == T_DESK || thing_fixed(i);
        G.sel = whole ? W.thing[i].room : i, G.panel = whole && W.thing[i].room >= 0 ? P_ROOM : P_THING_, play_sound(SO_CLICK);
    } else if (inside(G.cx, G.cy) && W.in[AT(G.cx, G.cy)]) {
        G.sel = W.in[AT(G.cx, G.cy)] - 1, G.panel = P_ROOM, play_sound(SO_CLICK);
    }
}
static void do_button(int id, int arg)
{
    static const int8_t step[] = { -10, 10 };
    play_sound(SO_CLICK);
    switch (id) {
    case ID_PANEL: open_(G.panel == arg ? P_NONE : arg); break;
    case ID_SPEED: G.speed = arg == 0 && !G.speed ? MAX(G.was, 1) : arg, G.was = G.speed ? G.speed : G.was; break;
    case ID_CLOSE: case ID_RESUME: G.panel = P_NONE; break;
    case ID_TAB: G.tab = arg; break;
    case ID_ROOM: G.panel = P_NONE, G.tool = TL_ROOM, G.kind = arg, G.drag = 0; break;
    case ID_THING: G.panel = P_NONE, G.tool = TL_THING, G.kind = arg, G.may_x = -1; break;
    case ID_HIRE: {
        int i = hire(G.tab, arg);
        if (i < 0)
            note("There is not the money, or not the room.");
        else
            G.sel = i, play_sound(SO_TILL);
        break;
    }
    case ID_PRICE: W.price = (uint8_t)lim(W.price + step[arg], 50, 200); break;
    case ID_SURE: W.sure_at = (uint8_t)lim(W.sure_at + step[arg] / 2, 30, 100); break;
    case ID_REST: W.rest_at = (uint8_t)lim(W.rest_at + step[arg] / 2, 30, 95); break;
    case ID_BORROW: borrow(arg * 1000); break;
    case ID_LETTER: letter_answer(0, arg); break;
    case ID_PICK: {
        struct folk *p = &W.folk[G.sel];
        if (is_staff(p) && p->state != ST_LEAVE && p->state != ST_GONE)
            pick_up(p), G.tool = TL_HELD, G.panel = P_NONE, play_sound(SO_BOING);
        break;
    }
    case ID_SACK: if (is_staff(&W.folk[G.sel])) sack(&W.folk[G.sel]), G.panel = P_NONE; break;
    case ID_RAISE: if (is_staff(&W.folk[G.sel])) W.folk[G.sel].wage = (int16_t)MIN(W.folk[G.sel].wage + 5, 900), cheer(&W.folk[G.sel], 150), say(&W.folk[G.sel], B_HEART, 3); break;
    case ID_SHOO: if (W.folk[G.sel].what == PATIENT && W.folk[G.sel].state != ST_SEEN && W.folk[G.sel].state != ST_LEAVE && W.folk[G.sel].state != ST_GONE) leave(&W.folk[G.sel]), please(-3), G.panel = P_NONE; break;
    case ID_GUESS: if (W.folk[G.sel].what == PATIENT) W.folk[G.sel].tried |= 31; break;
    case ID_SELL:
        if (arg)
            room_sell(G.sel);
        else if (!thing_sell(G.sel))
            note("The room is no use without it.");
        G.panel = P_NONE;
        break;
    case ID_BUILD: room_build(); break;
    case ID_UNDO: G.drag = 0; break;
    case ID_TURN: G.face = !G.face; break;
    case ID_SAVE: W.sum = world_sum(), memcpy(&prefs.kept, &W, sizeof W), prefs.saved = 1, keep(), note("Saved."), G.panel = P_NONE; break;
    case ID_HOW: G.back = G.screen, G.screen = S_HOW, G.page = 0; break;
    case ID_MUSIC: prefs.no_music = !prefs.no_music; break;
    case ID_SOUND: prefs.no_sound = !prefs.no_sound; break;
    case ID_FULL: want_full(); break;
    case ID_WALLS: walls_low = !walls_low; break;
    case ID_QUIT: to_title(); break;
    case ID_START: case ID_PLACES: G.screen = S_PLACES, G.panel = P_NONE, view_h = VH; break;
    case ID_ON: go_on(); break;
    case ID_PLACE: G.place = arg; break;
    case ID_NEXT: begin(G.place); break;
    case ID_BACK:
        if (G.screen == S_HOW)
            G.screen = G.back;
        else
            G.screen = S_TITLE;
        break;
    case ID_PAGE: G.page = lim(G.page + arg, 0, (int)ARRAY_SIZE(how) - 1); break;
    default: break;
    }
}
static void ptr_move(int x, int y)
{
    G.px = x, G.py = y, G.idle = 0;
    if (!square_at(x, y, &G.cx, &G.cy) && G.cx < 0)
        G.cx = -1;
    G.on_map = y < view_h;
    for (int i = 0; i < nbtn && G.on_map; i++)
        if (over(btn[i].x, btn[i].y, btn[i].w, btn[i].h))
            G.on_map = false;
    if (G.drag == 1)
        G.x1 = lim(G.cx, 0, GW - 1), G.y1 = lim(G.cy, 0, GH - 1);
    if (G.panning) {
        int dx = x - G.pan_x, dy = y - G.pan_y;
        if (ABS(dx) + ABS(dy) > 4 || G.moved)
            G.moved = true, cam_x -= dx, cam_y -= dy, G.pan_x = x, G.pan_y = y;
    }
    if (G.tool == TL_THING)
        thing_face();
}
static bool showing_off(void) { return G.screen == S_TITLE && G.idle > 900; }   /* the attract mode */
static void ptr_down(int x, int y)
{
    bool away = showing_off();
    ptr_move(x, y);
    if (away)
        return;
    G.down = true;
    for (int i = nbtn - 1; i >= 0; i--)
        if (over(btn[i].x, btn[i].y, btn[i].w, btn[i].h)) {
            if (btn[i].id != ID_NOTHING)
                do_button(btn[i].id, btn[i].arg);
            return;
        }
    if (G.screen == S_PLAY && y < view_h)
        map_press();
}
static void ptr_up(int x, int y)
{
    ptr_move(x, y);
    G.down = false;
    if (G.drag == 1)
        room_drawn();
    if (G.panning && !G.moved && G.screen == S_PLAY)
        map_click();
    G.panning = false;
}
static void go_back(void)
{
    if (G.screen == S_PLAY) {
        if (G.drag == 2)
            G.drag = 0;
        else if (G.tool)
            drop_tool();
        else
            G.panel = G.panel ? P_NONE : P_MENU;
    } else if (G.screen != S_TITLE) {
        do_button(ID_BACK, 0);
    }
}
static void ptr_right(void)
{
    if (G.tool == TL_THING)
        G.face = !G.face;
    else if (G.screen == S_PLAY && (G.tool || G.panel))
        go_back();
}
static void key_down(int ch)                                    /* small letters; 13 return, 27 escape */
{
    bool away = showing_off();
    G.idle = 0;
    if (away)
        return;
    if (ch == 27) {
        go_back();
        return;
    }
    if (G.screen == S_TITLE) {
        if (ch == 13 || ch == ' ')
            do_button(prefs.saved ? ID_ON : ID_START, 0);
    } else if (G.screen == S_PLACES) {
        if (ch == 13)
            do_button(ID_NEXT, 0);
        else if (ch == 28 || ch == 30)
            G.place = MAX(G.place - 1, 0);
        else if (ch == 29 || ch == 31)
            G.place = MIN(G.place + 1, PLACES - 1);
    } else if (G.screen == S_HOW) {
        do_button(G.page == (int)ARRAY_SIZE(how) - 1 && ch != 28 ? ID_BACK : ID_PAGE, ch == 28 ? -1 : 1);
    } else {
        static const char keys[] = "rtsbp";
        static const uint8_t to[] = { P_ROOMS, P_THINGS, P_STAFF_, P_BOOKS, P_RULES };
        for (int i = 0; i < 5; i++)
            if (ch == keys[i])
                do_button(ID_PANEL, to[i]);
        if (ch >= '1' && ch <= '3')
            do_button(ID_SPEED, ch - '0');
        else if (ch == ' ')
            do_button(ID_SPEED, 0);
        else if (ch == 'x')
            G.face = !G.face;
        else if (ch == 'v')
            walls_low = !walls_low;
        else if (ch == 13 && G.drag == 2)
            room_build();
        else if (ch == 13 && W.nletter)
            letter_answer(0, 1);
    }
}

/* ---- one step: sixty of them to the second ---- */
static void add_puff(int what, int x, int y, int n)
{
    if (npuff == (int)ARRAY_SIZE(puff))
        memmove(puff, puff + 1, sizeof *puff * --npuff);
    puff[npuff].x = (int16_t)x, puff[npuff].y = (int16_t)y, puff[npuff].t = 0, puff[npuff].n = (int16_t)n, puff[npuff++].what = (uint8_t)what;
}
static void events(void)
{
    static int hush[24];
    for (int i = 0; i < nev; i++) {
        static const uint8_t snd[] = { [EV_CURED] = SO_CURED, [EV_FAILED] = SO_FAILED, [EV_LETTER] = SO_POST, [EV_HONK] = SO_HONK, [EV_BROKEN] = SO_BANG, [EV_IDEA] = SO_IDEA, [EV_MACHINE] = SO_MACHINE, [EV_MONEY] = SO_TILL, [EV_NO] = 0 };
        int k = ev[i].what, s = k < (int)ARRAY_SIZE(snd) ? snd[k] : 0;
        if (k == EV_MONEY || k == EV_CURED || k == EV_BUILT || k == EV_POP || k == EV_BROKEN)
            add_puff(k, ev[i].x, ev[i].y, ev[i].n);
        if (G.screen == S_PLAY && s && G.t - hush[s] > (s == SO_TILL ? 90 : s == SO_MACHINE ? 240 : 30)) {
            int x = at_x(ev[i].x * ONE, ev[i].y * ONE), y = at_y(ev[i].x * ONE, ev[i].y * ONE);
            if (k == EV_LETTER || seen(x, y, 60))
                hush[s] = G.t, play_sound(s);
        }
    }
    nev = 0;
}
static void game_begin(const uint8_t *data)
{
    view_init(data);
    G.speed = 1;
    to_title();
}
static void game_step(int held)                                 /* IN_ bits: looking around */
{
    G.t++, G.idle++;
    if (G.note_t)
        G.note_t--;
    int fast = 6;
    if (G.screen == S_PLAY) {
        cam_x += (held & IN_R ? fast : 0) - (held & IN_L ? fast : 0), cam_y += (held & IN_D ? fast : 0) - (held & IN_U ? fast : 0);
        if (!G.panning && !G.panel && G.idle < 4000 && (G.px || G.py))
            cam_x += (G.px >= VW - 2 ? 4 : 0) - (G.px <= 1 ? 4 : 0), cam_y += (G.py >= VH - 2 ? 4 : 0) - (G.py <= 1 ? 4 : 0);
        cam_keep();
        if (held || G.idle < 2 || G.tool) {
            int i = G.idle;
            ptr_move(G.px, G.py), G.idle = i;
        }
        if (G.say_t-- < -500)
            G.say_t = 1500 + (int)((uint32_t)G.t * 7919u & 2047), G.say_i = (G.say_i * 7 + 11) % (int)ARRAY_SIZE(tannoy);
    }
    int n = 0;
    G.half = false;
    if (G.screen == S_PLAY && G.panel != P_MENU && G.panel != P_WON && G.panel != P_LOST)
        n = G.speed == 1 ? G.t & 1 : G.speed == 2 ? 1 : G.speed == 3 ? 3 : 0, G.half = G.speed == 1 && (G.t & 1);
    else if (G.screen != S_PLAY && !(G.screen == S_HOW && G.back == S_PLAY))
        n = G.sad > 0 ? 40 : G.t & 1, G.half = G.sad <= 0 && (G.t & 1);
    if (n)
        EACH(i)
            was_x[i] = W.folk[i].x, was_y[i] = W.folk[i].y;
    for (int i = 0; i < n; i++) {
        sim_step();
        if (W.demo) {
            if (W.steps % 2 == 0 || G.sad > 0)
                robot();
            if (G.sad > 0)
                G.sad--, nev = 0;
        }
    }
    if (n || G.t & 1)
        tick_ += G.t & 1;
    halfway = G.half;
    events();
    for (int i = 0; i < npuff; i++)
        if (++puff[i].t > 70)
            memmove(puff + i, puff + i + 1, sizeof *puff * (size_t)(--npuff - i)), i--;
    if (showing_off()) {                                        /* a stroll round somebody else's hospital */
        struct spot g = gate();
        int k = G.idle - 900, far_ = (cv_wave(k / 12 & 255) * 60) / 9, up = (cv_wave((k / 19 + 64) & 255) * 50) / 9;
        cam_x = (g.x - g.y + 6) * 16 - VW / 2 + far_, cam_y = (g.x + g.y - 9) * 8 - VH / 2 + up, cam_keep();
        if (k > 60 * 75)
            to_title(), G.idle = 901;
    }
    if (G.screen == S_PLAY) {
        if (W.won == 1 && !G.won_told) {
            int m = W.year * 12 + W.month + 1, s = 1 + (W.failed * 20 <= W.cured) + (m <= 10 + W.where * 4);
            G.won_told = true, drop_tool(), G.panel = P_WON, play_sound(SO_WIN);
            G.tab = s;
            if (s > prefs.stars[W.where])
                prefs.stars[W.where] = (uint8_t)s;
            if (!prefs.best[W.where] || m < prefs.best[W.where])
                prefs.best[W.where] = (uint16_t)m;
            prefs.ever += W.cured;
            W.sum = world_sum(), memcpy(&prefs.kept, &W, sizeof W), prefs.saved = 1, keep();
        } else if (W.won == 2 && G.panel != P_LOST) {
            drop_tool(), G.panel = P_LOST, prefs.saved = 0, play_sound(SO_FAILED), keep();
        }
        if ((G.panel == P_FOLK && W.folk[G.sel].what == GONE) || (G.panel == P_THING_ && !W.thing[G.sel].kind) || (G.panel == P_ROOM && !W.room[G.sel].kind))
            G.panel = P_NONE;
        if (G.tool == TL_HELD && W.folk[G.sel].state != ST_HELD)
            G.tool = TL_NONE;
    }
}

/* ---- drawing what lies over the hospital ---- */
static void tint(int x, int y, int col)                         /* a square of the floor */
{
    int sx = at_x(x * ONE, y * ONE), sy = at_y(x * ONE, y * ONE);
    for (int j = 0; j < 16; j++) {
        int n = j < 8 ? 2 * (j + 1) : 2 * (16 - j);
        for (int i = -n; i < n; i++) {
            int a = sx + i, b = sy + j;
            if (a >= 0 && a < VW && b >= 0 && b < view_h && ((a + b) & 1 || ABS(i) >= n - 2))
                scr[b * VW + a] = (uint8_t)col;
        }
    }
}
static void draw_ghost(void)
{
    if (G.tool == TL_ROOM && (G.drag || G.on_map)) {
        int x, y, w, h;
        if (!G.drag)
            G.x0 = G.x1 = G.cx, G.y0 = G.y1 = G.cy;
        room_rect(&x, &y, &w, &h);
        bool ok = floor_free(x, y, w, h);
        for (int b = 0; b < h; b++)
            for (int a = 0; a < w; a++)
                if (inside(x + a, y + b))
                    tint(x + a, y + b, ok ? (G.drag == 2 ? K_BLUE + 3 : K_GREEN + 4) : floor_free(x + a, y + b, 1, 1) ? K_YELLOW + 3 : K_RED + 3);
        if (G.drag == 2) {
            bool side = G.dway & 1;
            int cx = G.dx + (G.dway == E_), cy = G.dy + (G.dway == S_);
            blit(P_DOOR + side * 3 + 1, at_x(cx * ONE, cy * ONE), at_y(cx * ONE, cy * ONE), 3000, false, plain);
        }
    } else if (G.tool == TL_THING && G.on_map && G.cx >= 0) {
        static uint8_t red[256];
        int no = thing_ok(), w, h;
        for (int i = 1; i < K_COUNT; i++)
            red[i] = (uint8_t)(K_RED + (i - 1) % 6);
        size_of(G.kind, G.face, &w, &h);
        for (int b = 0; b < h; b++)
            for (int a = 0; a < w; a++)
                tint(G.cx + a, G.cy + b, no ? K_RED + 3 : K_GREEN + 4);
        blit(P_THING + (G.kind * 2 + G.face) * 5, at_x(G.cx * ONE, G.cy * ONE), at_y(G.cx * ONE, G.cy * ONE), 3000, false, no ? red : plain);
    } else if (G.tool == TL_HELD && G.on_map && inside(G.cx, G.cy)) {
        tint(G.cx, G.cy, ground_at(G.cx, G.cy) && !block[AT(G.cx, G.cy)] ? K_GREEN + 4 : K_RED + 3);
    }
}
static void draw_puffs(void)
{
    for (int i = 0; i < npuff; i++) {
        int x = at_x(puff[i].x * ONE + 128, puff[i].y * ONE + 128), y = at_y(puff[i].x * ONE + 128, puff[i].y * ONE + 128) - 34, t = puff[i].t;
        if (!seen(x, y, 30))
            continue;
        if (puff[i].what == EV_MONEY) {
            char b[16];
            SPRINT(b, "+%s", pounds(puff[i].n));
            text_out(x - text_w(b) / 2, y - 8 - t / 3, b, K_YELLOW + 4);
        } else if (puff[i].what == EV_CURED) {
            for (int k = 0; k < 8 && t < 40; k++) {
                int a = k * 32 + t, r = 6 + t / 2;
                blit(P_ICON + B_HEART, x + cv_wave((a + 64) & 255) * r / 9 - 3, y + 16 + cv_wave(a & 255) * r / 14 - t / 4, -1, false, plain);
                if (k & 1)
                    rect(x + cv_wave((a + 80) & 255) * r / 7, y + 14 + cv_wave((a + 16) & 255) * r / 10 - t / 4, 2, 2, K_YELLOW + 4);
            }
        } else if (t < 24) {                                    /* dust */
            for (int k = 0; k < 10; k++) {
                int a = k * 26, r = 10 + t, s = 5 - t / 5;
                rect(x + cv_wave((a + 64) & 255) * r / 9, y + 32 + cv_wave(a & 255) * r / 18 - t / 3, s, s, puff[i].what == EV_BROKEN ? K_DARK + 2 + k % 3 : K_WHITE + 3 + k % 3);
            }
        }
    }
}
static const char *month_name(int m)
{
    static const char *const n[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    return n[lim(m, 0, 11)];
}
static void draw_bar(void)
{
    int y = VH - BAR;
    char b[64];
    rect(0, y, VW, BAR, HEAD), rect(0, y, VW, 1, INK_), rect(0, y + 1, VW, 1, HEADL + 1), rect(0, y + 2, VW, 1, HEADL), rect(0, VH - 2, VW, 2, K_GREEN);
    spot(0, y, VW, BAR, ID_NOTHING, 0);
    plate(5, y + 6, 130, 31, K_INK + 1, K_INK, K_INK + 4);      /* the till */
    text(12, y + 9, "Bank", K_GREY + 2);
    const char *m = pounds(W.cash);
    text(128 - text_w(m), y + 9, m, W.cash < 0 ? K_RED + 3 : K_YELLOW + 4);
    SPRINT(b, "%s, year %d", month_name(W.month), W.year + 1);
    text(12, y + 22, b, K_GREEN + 4);
    rect(12, y + 33, 116, 1, K_INK + 3), rect(12, y + 33, (int)(W.steps % MONTH) * 116 / MONTH, 1, K_GREEN + 4);
    static const char *const name[] = { "Rooms", "Things", "Staff", "Books", "Rules", "Menu" };
    static const uint8_t to[] = { P_ROOMS, P_THINGS, P_STAFF_, P_BOOKS, P_RULES, P_MENU };
    for (int i = 0; i < 6; i++) {
        int x = 144 + i * 47;
        bool in = G.panel == to[i], o = over(x, y + 4, 45, 35);
        plate(x, y + 4, 45, 35, in ? K_YELLOW + 3 : o ? K_WHITE + 5 : PAPER, in ? K_YELLOW + 1 : K_WHITE + 5, in ? K_YELLOW + 4 : K_CREAM + 1);
        blit(P_PRESS + i, x + 22, y + 26 - (o && !in), -1, false, plain);
        text_mid(x, 45, y + 26, name[i], INK_);
        spot(x, y + 4, 45, 35, ID_PANEL, to[i]);
    }
    plate(430, y + 6, 124, 31, K_INK + 1, K_INK, K_INK + 4);    /* how it is going */
    blit(P_ICON + B_HEART, 436, y + 11, -1, false, plain);
    bar(447, y + 11, 74, W.liked, 1000, K_RED);
    int want = 447 + 1 + 72 * place[W.where].liked / 1000;
    rect(want, y + 9, 1, 11, WHITE_);
    SPRINT(b, "%d%%", W.liked / 10), text(525, y + 8, b, WHITE_);
    SPRINT(b, "Cured %d of %d", W.cured, place[W.where].cured), text(437, y + 22, b, W.cured >= place[W.where].cured ? K_GREEN + 5 : K_CREAM + 4);
    for (int i = 0; i < 4; i++) {
        int x = 561 + i * 19;
        bool in = G.speed == i;
        plate(x, y + 9, 18, 25, in ? K_YELLOW + 3 : over(x, y + 9, 18, 25) ? WHITE_ : PAPER, in ? K_YELLOW + 1 : WHITE_, K_CREAM + 1);
        if (!i)
            rect(x + 5, y + 17, 3, 9, INK_), rect(x + 10, y + 17, 3, 9, INK_);
        else
            for (int k = 0; k < i; k++)
                for (int q = 0; q < 4; q++)
                    rect(x + 9 - i * 2 + k * 4 + q, y + 17 + q, 1, 9 - 2 * q, INK_);
        spot(x, y + 9, 18, 25, ID_SPEED, i);
    }
}
static void draw_post(void)                                     /* the first letter, on the right */
{
    if (!W.nletter || (G.panel && G.panel != P_FOLK && G.panel != P_ROOM && G.panel != P_THING_))
        return;
    char b[200];
    const struct letter *l = &W.letter[0];
    letter_text(l, b, sizeof b);
    int x = VW - 206, y = 8, two = letter_asks(l->kind) == 2, lines = 1, w = 0;
    for (const char *s = b; *s; s++)
        w += letter_w(*s);
    lines = w / 168 + 1;
    int h = 30 + lines * 12 + 18;
    shadow_box(x + 3, y + 3, 198, h);
    plate(x, y, 198, h, K_WHITE + 4, WHITE_, K_WHITE + 2);
    for (int i = 0; i < 198 - 4; i++)                           /* airmail */
        rect(x + 2 + i, y + 2, 1, 4, i / 8 % 3 == 0 ? RED_ : i / 8 % 3 == 1 ? K_WHITE + 5 : K_BLUE + 2);
    spot(x, y, 198, h, ID_NOTHING, 0);
    int e = para(x + 10, y + 10, 178, b, INK_) + 3;
    if (two)
        button(x + 10, e, 84, 17, l->kind == L_BUS ? "Let them in" : "Oh, all right", ID_LETTER, 1, 0), button(x + 104, e, 84, 17, l->kind == L_BUS ? "We are full" : "No", ID_LETTER, 0, 0);
    else
        button(x + 130, e, 58, 17, "Right", ID_LETTER, 0, 0);
    if (W.nletter > 1 && !two)
        SPRINT(b, "%d more", W.nletter - 1), text(x + 10, e + 3, b, K_GREY + 1);
}
static void draw_rooms(void)
{
    static const char *const group[] = { "Finding out", "Curing", "For everybody" };
    board_(8, 8, 420, 300, "Rooms", true);
    int show = -1;
    for (int g = 0; g < 3; g++) {
        int n = 0, x = 18 + (g == 2 ? 0 : g) * 128, y = 32 + (g == 2 ? 118 : 0);
        text(x, y, group[g], HEAD), rect(x, y + 12, 118, 1, K_CREAM + 1);
        for (int k = 2; k < KINDS; k++) {
            if (room_kind[k].group != g + 1)
                continue;
            int yy = y + 16 + n++ * 19, known = knows(k);
            button(x, yy, 120, 18, known ? room_kind[k].name : "? ? ?", ID_ROOM, k, known ? W.cash < room_kind[k].cost ? 2 : 0 : 2);
            if (over(x, yy, 120, 18))
                show = k;
        }
    }
    static int last = R_LOOK;
    if (show >= 0)
        last = show;
    const struct room_kind *k = &room_kind[last];
    rect(276, 30, 1, 268, K_CREAM + 1);
    char b[96];
    if (!knows(last)) {
        text(286, 32, "Not invented yet", RED_), para(286, 50, 134, "A doctor in the Shed will think of it in the end.", INK_);
        return;
    }
    text(286, 32, k->name, HEAD);
    plate(286, 48, 134, 92, K_MINT + 4, K_MINT + 2, K_MINT + 5);
    int w, h;
    size_of(k->kit[0], 0, &w, &h);
    blit(P_THING + k->kit[0] * 10 + (G.t / 12 & 3) + 1, 353 - (w - h) * 8, 124 - (w + h) * 8 + 0, -1, false, plain);
    if (!pic_at(P_THING + k->kit[0] * 10 + 1))
        blit(P_THING + k->kit[0] * 10, 353 - (w - h) * 8, 124 - (w + h) * 8, -1, false, plain);
    int y = para(286, 146, 132, k->about, INK_) + 4;
    SPRINT(b, "%s", pounds(k->cost)), text(286, y, b, W.cash < k->cost ? RED_ : K_GREEN + 1);
    SPRINT(b, "%d by %d or more", k->w, k->h), text(420 - text_w(b), y, b, K_CREAM), y += 14;
    if (k->staff[0] >= 0) {
        SPRINT(b, "Needs a %s%s", k->staff[0] == DOCTOR ? "doctor" : k->staff[0] == NURSE ? "nurse" : "receptionist", k->staff[1] == NURSE ? " and a nurse" : "");
        y = para(286, y, 132, b, INK_) + 2;
    }
    if (k->fee)
        SPRINT(b, "Each visit pays %s", pounds(fee_of(last))), text(286, y, b, INK_);
}
static void draw_things(void)
{
    static const uint8_t list[] = { T_DESK, T_CHAIRS, T_PLANT, T_BIN, T_TEA, T_WIRELESS, T_CABINET, T_SKELETON, T_BED, T_SOFA, T_LOO, T_BASIN, T_SCREEN };
    static const char *const about[] = { "Where everybody starts. A second one halves the queue.", "For outside a door. People who sit are people who wait.", "Cheers up everybody near it. Somebody has to water it.", "So that the floor isn't one.",
        "Tea, of a sort. It earns a little.", "Dance music. Waiting seems shorter.", "Full of important drawers.", "He is called Alan. Visitors like him.", "Another bed for a Ward.", "For a Kettle Room. Two more can sit down.", "For a Loo. Another one.",
        "For washing what needs washing.", "For patients who are shy." };
    board_(8, 8, 420, 282, "Things", true);
    int show = -1;
    for (int i = 0; i < (int)ARRAY_SIZE(list); i++) {
        int x = 16 + i % 5 * 53, y = 30 + i / 5 * 62, k = list[i], w, h;
        bool o = over(x, y, 50, 58), dear = W.cash < thing_kind[k].cost;
        plate(x, y, 50, 58, o ? WHITE_ : K_MINT + 4, K_MINT + 5, K_MINT + 2);
        size_of(k, 0, &w, &h);
        if (w * h > 1) {                                        /* large ones are shown half as big */
            const uint8_t *p = pic_at(P_THING + k * 10);
            int pw = b16(p), ph = b16(p + 2);
            for (int b = 0; b < ph / 2; b++)
                for (int a = 0; a < pw / 2; a++) {
                    const uint8_t *q = p + 10 + b * 2 * pw + a * 2;
                    int c = q[0] && q[0] != K_INK ? q[0] : q[1] ? q[1] : q[pw] ? q[pw] : q[0];
                    if (c)
                        rect(x + 25 - pw / 4 + a, y + 41 - ph / 2 + b, 1, 1, c);
                }
        } else {
            blit(P_THING + k * 10, x + 25, y + 42 - 16, -1, false, plain);
        }
        const char *c = pounds(thing_kind[k].cost);
        text_mid(x, 50, y + 45, c, dear ? RED_ : INK_);
        spot(x, y, 50, 58, ID_THING, k);
        if (o)
            show = i;
    }
    static int last = 1;
    if (show >= 0)
        last = show;
    rect(286, 30, 1, 248, K_CREAM + 1);
    text(296, 32, thing_kind[list[last]].name, HEAD);
    int y = para(296, 50, 124, about[last], INK_) + 6;
    y = para(296, y, 124, thing_kind[list[last]].flags & F_WALL ? "It stands against a far wall." : "It stands anywhere.", K_CREAM) + 6;
    para(296, y, 124, "X or the right button turns it. Press again and again for more; Esc when that is enough.", K_CREAM);
}
static void draw_staff(void)
{
    static const char *const tab[] = { "Doctors", "Nurses", "Porters", "Reception" };
    char b[80];
    board_(8, 8, 360, 302, "Staff", true);
    for (int i = 0; i < ROLES; i++)
        button(16 + i * 87, 26, 84, 18, tab[i], ID_TAB, i, G.tab == i);
    G.tab = lim(G.tab, 0, 3);
    for (int i = 0; i < POOL; i++) {
        const struct offer *o = &W.pool[G.tab][i];
        int y = 50 + i * 53;
        plate(16, y, 344, 50, o->wage ? PAPER : K_CREAM + 2, K_CREAM + 5, K_CREAM + 1);
        if (!o->wage) {
            text_mid(16, 344, y + 18, "Somebody new next month", K_CREAM);
            continue;
        }
        struct folk f = { .look = o->look, .first = o->first, .last = o->last };
        static const uint8_t base[] = { 0, 1, 2, 3 };
        rect(20, y + 4, 36, 42, K_MINT + 4);
        blit(P_STAFF + base[G.tab] * 2 * P_SHAPE + A_STAND, 38, y + 44, -1, false, dyed(&f));
        SPRINT(b, "%s %s", first_name[o->first], last_name[o->last]), text(64, y + 5, b, HEAD);
        text(64, y + 20, "Skill", INK_), bar(92, y + 22, 90, o->skill, 100, K_BLUE);
        text(64, y + 34, habit_name[o->habit], o->habit == H_CLUMSY || o->habit == H_MOAN ? RED_ : K_CREAM);
        SPRINT(b, "%s a month", pounds(o->wage)), text(352 - text_w(b), y + 5, b, INK_);
        button(282, y + 26, 70, 18, "Hire", ID_HIRE, i, W.cash < o->wage ? 2 : 0);
    }
    int many = count(G.tab);
    SPRINT(b, "%d %s%s here. All the wages: %s a month.", many, G.tab == DOCTOR ? "doctor" : G.tab == NURSE ? "nurse" : G.tab == PORTER ? "porter" : "receptionist", many == 1 ? "" : "s", pounds(wages()));
    text(18, 266, b, INK_);
    text(18, 281, "They find their own work. Press on one to move them.", K_CREAM);
}
static void line_(int x0, int y0, int x1, int y1, int c)
{
    int n = MAX(MAX(ABS(x1 - x0), ABS(y1 - y0)), 1);
    for (int i = 0; i <= n; i++)
        rect(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, 2, 2, c);
}
static void draw_books(void)
{
    char b[80];
    const struct place *p = &place[W.where];
    board_(8, 8, 420, 292, "The Books", true);
    text(18, 30, p->name, HEAD);
    static const char *const what[] = { "People cured", "How much we are liked", "In the bank" };
    for (int i = 0; i < 3; i++) {
        int y = 46 + i * 15, v = i == 0 ? W.cured : i == 1 ? W.liked / 10 : W.cash - W.loan, w = i == 0 ? p->cured : i == 1 ? p->liked / 10 : p->bank;
        bool ok = goal_met(i);
        plate(18, y, 11, 11, ok ? K_GREEN + 3 : WHITE_, K_CREAM + 1, K_CREAM + 5);
        if (ok)
            line_(20, y + 5, 22, y + 7, WHITE_), line_(22, y + 7, 26, y + 2, WHITE_);
        text(36, y, what[i], INK_);
        SPRINT(b, i == 1 ? "%d%% of %d%%" : "%d of %d", v, w);
        if (i == 2)
            SPRINT(b, "%s of %s", pounds(v), pounds(w));
        text(270 - text_w(b), y, b, ok ? K_GREEN + 1 : INK_);
    }
    plate(18, 98, 252, 150, K_INK + 1, K_INK, K_INK + 3);       /* the graph */
    for (int i = 1; i < 6; i++)
        rect(20, 98 + i * 25, 248, 1, K_INK + 3);
    static const uint8_t col[] = { K_YELLOW + 3, K_RED + 3, K_GREEN + 4 };
    static const char *const nm[] = { "Money", "Liked", "Cured" };
    for (int k = 0; k < 3; k++) {
        int lo = 0, hi = k == 1 ? 1000 : 10, n = W.ngraph;
        for (int i = 0; i < n; i++)
            lo = MIN(lo, W.graph[k][i]), hi = MAX(hi, W.graph[k][i]);
        for (int i = 1; i < n; i++)
            line_(24 + (i - 1) * 238 / MAX(n - 1, 1), 242 - (W.graph[k][i - 1] - lo) * 136 / (hi - lo), 24 + i * 238 / MAX(n - 1, 1), 242 - (W.graph[k][i] - lo) * 136 / (hi - lo), col[k]);
        rect(22 + k * 70, 255, 8, 8, INK_), rect(23 + k * 70, 256, 6, 6, col[k]), text(34 + k * 70, 253, nm[k], INK_);
    }
    if (W.ngraph < 2)
        text_mid(18, 252, 166, "Nothing to draw until next month", K_GREY + 2);
    SPRINT(b, "Sent down the road: %d.  Left in a huff: %d.", W.failed, W.cross), text(18, 274, b, K_CREAM);
    rect(280, 28, 1, 262, K_CREAM + 1);
    text(290, 30, "Last month", HEAD);
    static const char *const row[] = { "Taken", "Spent", "of it, wages" };
    for (int i = 0; i < 3; i++) {
        const char *m = pounds(i == 0 ? W.took_was : i == 1 ? W.spent_was : W.wages_was);
        text(290 + (i == 2) * 8, 46 + i * 14, row[i], INK_), text(418 - text_w(m), 46 + i * 14, m, INK_);
    }
    text(290, 100, "So far this month", HEAD);
    for (int i = 0; i < 2; i++) {
        const char *m = pounds(i == 0 ? W.took : W.spent);
        text(290, 116 + i * 14, row[i], INK_), text(418 - text_w(m), 116 + i * 14, m, INK_);
    }
    text(290, 156, "The bank", HEAD);
    SPRINT(b, "We owe them %s", pounds(W.loan)), text(290, 172, b, W.loan ? RED_ : INK_);
    SPRINT(b, "That costs %s a month.", pounds(W.loan / 100)), text(290, 186, b, K_CREAM);
    button(290, 204, 128, 18, "Borrow `1,000", ID_BORROW, 1, W.loan >= 20000 ? 2 : 0);
    button(290, 226, 128, 18, "Pay back `1,000", ID_BORROW, -1, !W.loan || W.cash < 1000 ? 2 : 0);
    if (W.idea_for) {
        text(290, 254, "The Shed is thinking", HEAD);
        bar(290, 270, 128, W.ideas, MAX(room_kind[W.idea_for].idea, 1), K_PURPLE);
    }
}
static void draw_rules(void)
{
    static const char *const name[] = { "Prices", "Treat them when we are", "Staff rest when they are" };
    static const char *const about[] = { "What everything costs. Dear: some won't pay, and the rest grumble.", "Lower is quicker, and wrong more often. They would like you to be sure.", "A tired doctor is slow, and then cross, and then gone." };
    char b[40];
    board_(8, 8, 330, 222, "House Rules", true);
    for (int i = 0; i < 3; i++) {
        int y = 32 + i * 64, v = i == 0 ? W.price : i == 1 ? W.sure_at : W.rest_at;
        text(18, y, name[i], HEAD);
        SPRINT(b, i == 0 ? "%d%%" : i == 1 ? "%d%% sure" : "%d%% tired", v), text(300 - text_w(b) + 28, y, b, INK_);
        button(18, y + 15, 22, 18, "-", ID_PRICE + i, 0, 0), button(306, y + 15, 22, 18, "+", ID_PRICE + i, 1, 0);
        bar(48, y + 20, 250, i == 0 ? v - 50 : v - 30, i == 0 ? 150 : 70, i == 0 ? K_YELLOW : i == 1 ? K_BLUE : K_PURPLE);
        para(18, y + 37, 312, about[i], K_CREAM);
    }
}
static void draw_menu(void)
{
    board_(220, 60, 200, 216, "Bedpan Alley", true);
    button(240, 86, 160, 19, "Carry on", ID_RESUME, 0, 0), button(240, 108, 160, 19, "Save", ID_SAVE, 0, 0), button(240, 130, 160, 19, "How to play", ID_HOW, 0, 0);
    button(240, 152, 160, 19, "Full screen", ID_FULL, 0, 0);
    button(240, 174, 78, 19, prefs.no_music ? "Music off" : "Music on", ID_MUSIC, 0, !prefs.no_music), button(322, 174, 78, 19, prefs.no_sound ? "Sounds off" : "Sounds on", ID_SOUND, 0, !prefs.no_sound);
    button(240, 196, 160, 19, "Another hospital", ID_PLACES, 0, 0), button(240, 218, 160, 19, "Save, and back to the title", ID_QUIT, 0, 0);
    text_mid(220, 200, 250, "It is saved when you leave.", K_CREAM);
}
static const char *doing(const struct folk *p)
{
    static char b[80];
    const char *r = p->room >= 0 && p->room < ROOMS && W.room[p->room].kind ? room_kind[W.room[p->room].kind].name : "";
    switch (p->state) {
    case ST_WALK_IN: return "Just coming in";
    case ST_QUEUE: case ST_SEATED: SPRINT(b, "Waiting: %s", r); return b;
    case ST_CALLED: SPRINT(b, "On the way: %s", r); return b;
    case ST_SEEN: SPRINT(b, "Being seen to: %s", r); return b;
    case ST_LOO: case ST_ON_LOO: return "Busy. Do you mind?";
    case ST_TEA: case ST_DRINK: return "Having a cup of tea";
    case ST_BED: return "In bed";
    case ST_LEAVE: case ST_GONE: return "Off home";
    case ST_LOST: return "Looking for somewhere to go";
    case ST_IDLE: case ST_STROLL: return "Nothing to do just now";
    case ST_TO_WORK: SPRINT(b, "On the way: %s", r); return b;
    case ST_WORK: SPRINT(b, "At work: %s", r); return b;
    case ST_TO_REST: case ST_REST: return "Having a sit down";
    case ST_JOB: case ST_DOING: return p->kind == JOB_MESS ? "Sweeping up" : p->kind == JOB_MEND ? "Hitting a machine with a spanner" : p->kind == JOB_WATER ? "Watering a plant" : "Seeing to a goose";
    default: return "Thinking";
    }
}
static void draw_folk_card(void)
{
    const struct folk *p = &W.folk[G.sel];
    char b[96];
    int x = 8, y = 8, w = 204;
    if (p->what == GOOSE || p->what == GUEST) {
        board_(x, y, w, 76, p->what == GOOSE ? "A goose" : "The Inspector", true);
        para(x + 10, y + 26, w - 20, p->what == GOOSE ? "It is not ill. It is not sorry either. A porter will show it out." : "From the Ministry. He is counting the plants, and sniffing.", INK_);
        return;
    }
    SPRINT(b, "%s %s", NAME_OF(p));
    bool staff = is_staff(p);
    int h = staff ? 190 : 212;
    board_(x, y, w, h, b, true);
    plate(x + 10, y + 26, 44, 50, K_MINT + 4, K_MINT + 2, K_MINT + 5);
    if (staff)
        blit(P_STAFF + p->what * 2 * P_SHAPE + A_STAND, x + 32, y + 72, -1, false, dyed(p));
    else
        blit((lady(p) ? P_WOMAN : P_MAN) + (p->cured ? 18 : p->ill) * 2 * P_SHAPE + (G.t / 20 & 1), x + 32, y + 72, -1, false, dyed(p));
    text(x + 62, y + 26, staff ? role_name[p->what] : p->cured ? "All better" : p->sure >= 50 || (p->tried & 2) ? ill[p->ill].name : "Not seen yet", HEAD);
    para(x + 62, y + 40, w - 70, staff ? habit_name[p->habit] : mood_word[lim(p->mood / 170, 0, 5)], K_CREAM);
    int yy = para(x + 10, y + 82, w - 20, doing(p), INK_) + 4;
    if (staff) {
        text(x + 10, yy, "Skill", INK_), bar(x + 62, yy + 2, 132, p->skill, 100, K_BLUE);
        text(x + 10, yy + 14, "Spirits", INK_), bar(x + 62, yy + 16, 132, p->mood, 1000, K_GREEN);
        text(x + 10, yy + 28, "Tired", INK_), bar(x + 62, yy + 30, 132, p->tired, 1000, K_RED);
        SPRINT(b, "%s a month.  %d seen to.", pounds(p->wage), p->done), text(x + 10, yy + 43, b, K_CREAM);
        button(x + 10, y + h - 24, 64, 18, "Pick up", ID_PICK, 0, 0), button(x + 78, y + h - 24, 58, 18, "A rise", ID_RAISE, 0, 0), button(x + 140, y + h - 24, 54, 18, "Goodbye", ID_SACK, 0, 0);
    } else {
        text(x + 10, yy, "Spirits", INK_), bar(x + 62, yy + 2, 132, p->mood, 1000, K_GREEN);
        text(x + 10, yy + 14, "We are", INK_), bar(x + 62, yy + 16, 104, p->sure, 100, K_BLUE), text(x + 170, yy + 14, "sure", INK_);
        if (p->tried & 2)
            para(x + 10, yy + 30, w - 20, ill[p->ill].about, K_CREAM);
        button(x + 10, y + h - 24, 108, 18, "Stop looking, treat", ID_GUESS, 0, p->cured || !(p->tried & 2) || (p->tried & 31) == 31 ? 2 : 0), button(x + 122, y + h - 24, 72, 18, "Send home", ID_SHOO, 0, p->state == ST_SEEN || p->state == ST_LEAVE || p->state == ST_GONE ? 2 : 0);
    }
}
static void draw_room_card(void)
{
    const struct room *o = &W.room[G.sel];
    const struct room_kind *k = &room_kind[o->kind];
    char b[96];
    board_(8, 8, 204, 190, k->name, true);
    int y = para(18, 34, 184, k->about, K_CREAM) + 4;
    if (o->shut)
        text(18, y, "Broken. A porter is wanted.", RED_), y += 14;
    for (int i = 0; i < 2; i++)
        if (k->staff[i] >= 0) {
            if (o->who[i] >= 0)
                SPRINT(b, "%s %s", NAME_OF(&W.folk[o->who[i]]));
            else
                SPRINT(b, "No %s just now", k->staff[i] == DOCTOR ? "doctor" : k->staff[i] == NURSE ? "nurse" : "receptionist");
            text(18, y, b, o->who[i] >= 0 ? INK_ : RED_), y += 14;
        }
    if (k->group != G_HOUSE || o->kind == R_DESK) {
        SPRINT(b, "%d waiting.  %d seen.", o->nq, o->seen), text(18, y, b, INK_), y += 14;
        if (k->fee)
            SPRINT(b, "It has earned %s.", pounds(o->earned)), text(18, y, b, INK_), y += 14;
    }
    if (o->main >= 0 && (thing_kind[W.thing[o->main].kind].flags & F_MACHINE))
        text(18, y, "Machine", INK_), bar(70, y + 2, 132, W.thing[o->main].cond, 100, W.thing[o->main].cond < 35 ? K_RED : K_GREEN);
    button(18, 174, 184, 18, "Knock it down", ID_SELL, 1, 0);
}
static void draw_thing_card(void)
{
    const struct thing *t = &W.thing[G.sel];
    char b[64];
    board_(8, 8, 204, 92, thing_kind[t->kind].name, true);
    if (t->kind == T_PLANT)
        text(18, 34, "Watered", INK_), bar(70, 36, 132, t->water, 100, K_BLUE);
    else
        para(18, 34, 184, t->kind == T_SKELETON ? "He is called Alan. Please don't shake his hand." : t->kind == T_TEA ? "It hums. It has always hummed." : "Just where you left it.", K_CREAM);
    SPRINT(b, "Sell it for %s", pounds(thing_kind[t->kind].cost / 2));
    button(18, 76, 184, 18, b, ID_SELL, 0, 0);
}
static void star(int x, int y, bool on)
{
    static const char *const s[] = { "....#....", "...###...", "#########", ".#######.", "..#####..", "..#####..", ".###.###.", ".#.....#." };
    for (int j = 0; j < 8 && on; j++)
        for (int i = 0; i < 9; i++)
            if (s[j][i] == '#')
                rect(x + i * 2 - 1, y + j * 2 - 1, 4, 4, K_YELLOW);
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 9; i++)
            if (s[j][i] == '#')
                rect(x + i * 2, y + j * 2, 2, 2, on ? K_YELLOW + (j < 3 ? 4 : 3) : K_CREAM + 1);
}
static void draw_end(bool won)
{
    char b[96];
    board_(180, 70, 280, won ? 176 : 130, won ? "Three cheers!" : "Oh dear", false);
    if (won) {
        SPRINT(b, "%s is in the best of health.", place[W.where].name), text_mid(180, 280, 98, b, HEAD);
        for (int i = 0; i < 3; i++)
            star(272 + i * 38, 118, G.tab > i && G.t / 30 > 0);
        static const char *const why[] = { "All the goals", "Hardly anybody sent down the road", "Quickly, too" };
        for (int i = 0; i < 3; i++)
            text_mid(180, 280, 142 + i * 13, why[i], i < G.tab ? INK_ : K_CREAM + 2);
        button(196, 216, 118, 20, "The next hospital", ID_PLACES, 0, 0), button(326, 216, 118, 20, "Stay here a while", ID_CLOSE, 0, 0);
    } else {
        para(196, 98, 250, "The bank has taken the beds, the kettle and the skeleton. He waved.", INK_);
        button(196, 170, 118, 20, "Another go", ID_PLACES, 0, 0), button(326, 170, 118, 20, "Back to the title", ID_QUIT, 0, 0);
    }
}
static void draw_play(void)
{
    draw_world(), draw_ghost(), draw_puffs();
    if (W.dark)
        for (int i = 0; i < VW * view_h; i++)
            scr[i] = darker[darker[scr[i]]];
    draw_bar(), draw_post();
    switch (G.panel) {
    case P_ROOMS: draw_rooms(); break;
    case P_THINGS: draw_things(); break;
    case P_STAFF_: draw_staff(); break;
    case P_BOOKS: draw_books(); break;
    case P_RULES: draw_rules(); break;
    case P_MENU: draw_menu(); break;
    case P_FOLK: draw_folk_card(); break;
    case P_ROOM: draw_room_card(); break;
    case P_THING_: draw_thing_card(); break;
    case P_WON: draw_end(true); break;
    case P_LOST: draw_end(false); break;
    }
    if (G.tool == TL_ROOM) {
        char b[96];
        int x, y, w, h;
        room_rect(&x, &y, &w, &h);
        board_(8, view_h - 48, 348, 42, room_kind[G.kind].name, false);
        if (G.drag == 2) {
            SPRINT(b, "%s. Press a wall to move the door.", pounds(room_cost(G.kind, w, h))), text(18, view_h - 24, b, INK_);
            button(230, view_h - 28, 60, 18, "Build it", ID_BUILD, 0, 0), button(294, view_h - 28, 54, 18, "No", ID_UNDO, 0, 0);
        } else {
            if (G.drag)
                SPRINT(b, "%d by %d: %s", w, h, pounds(room_cost(G.kind, w, h)));
            else
                SPRINT(b, "Press and drag on the floor to draw it. Esc: never mind.");
            text(18, view_h - 24, b, INK_);
        }
    } else if (G.tool == TL_THING) {
        char b[96];
        SPRINT(b, "%s, %s. X turns it. Esc when that is enough.", thing_kind[G.kind].name, pounds(thing_kind[G.kind].cost));
        text_out(12, view_h - 18, b, WHITE_);
    }
    if (G.tool == TL_HELD) {
        held_x = G.px, held_y = G.py;
        draw_folk(G.sel);
    }
    if (G.say_t < 0 && !G.tool && !G.panel) {                   /* the tannoy */
        const char *s = tannoy[G.say_i];
        int w = text_w(s) + 34, x = (VW - w) / 2, y = view_h - 24 + MAX(0, (G.say_t < -470 ? -470 - G.say_t : 0)) + MAX(0, 30 + G.say_t);
        plate(x, y, w, 19, K_INK + 2, K_INK + 4, K_INK);
        rect(x + 7, y + 8, 3, 4, K_YELLOW + 3), rect(x + 10, y + 6, 2, 8, K_YELLOW + 3), rect(x + 12, y + 4, 2, 12, K_YELLOW + 4);
        if (G.t / 8 & 1)
            rect(x + 17, y + 6, 1, 8, K_YELLOW + 4);
        text(x + 24, y + 4, s, K_YELLOW + 5);
    }
    if (G.note_t) {
        int w = text_w(G.note) + 20, x = (VW - w) / 2, y = G.panel ? view_h - 24 : 10;
        plate(x, y, w, 20, K_YELLOW + 4, K_YELLOW + 5, K_YELLOW + 2), text(x + 10, y + 5, G.note, INK_);
    }
}
static void draw_title(void)
{
    draw_world(), draw_puffs();
    spot(0, 0, VW, VH, ID_NOTHING, 0);
    if (showing_off()) {
        if (G.idle / 40 % 2 == 0)
            text_out((VW - text_w("Press anything to start")) / 2, VH - 26, "Press anything to start", K_YELLOW + 4);
        blit(P_LOGO, VW / 2, 10 - MIN(130, MAX(0, G.idle - 1100)), -1, false, plain);
        return;
    }
    for (int i = 0; i < VW * VH; i++)
        scr[i] = darker[scr[i]];
    int drop = MIN(0, (G.idle > 40 || prefs.seen_how ? 0 : G.idle * 3 - 120));
    blit(P_LOGO, VW / 2, 28 + drop, -1, false, plain);
    int high = prefs.saved ? 132 : 105;
    shadow_box(242, 160, 164, high), plate(238, 156, 164, high, CREAM_, K_CREAM + 5, K_CREAM + 1), rect(241, 159, 158, high - 6, HEAD), rect(243, 161, 154, high - 10, CREAM_);
    button(252, 170, 136, 22, prefs.saved ? "Carry on" : "New hospital", prefs.saved ? ID_ON : ID_START, 0, 0);
    button(252, 197, 136, 22, prefs.saved ? "New hospital" : "How to play", prefs.saved ? ID_START : ID_HOW, 0, 0);
    if (prefs.saved)
        button(252, 224, 136, 22, "How to play", ID_HOW, 0, 0);
    button(252, prefs.saved ? 251 : 224, 136, 22, "Full screen", ID_FULL, 0, 0);
    blit(P_OWNER, VW / 2, VH - 22, -1, false, plain);
    if (G.note_t)
        text_out((VW - text_w(G.note)) / 2, 300, G.note, K_YELLOW + 4);
}
static void draw_places(void)
{
    char b[64];
    draw_world();
    for (int i = 0; i < VW * VH; i++)
        scr[i] = darker[darker[scr[i]]];
    spot(0, 0, VW, VH, ID_NOTHING, 0);
    board_(40, 24, 560, 312, "Which hospital?", false);
    for (int i = 0; i < PLACES; i++) {
        int y = 48 + i * 31;
        button(52, y, 196, 28, "", ID_PLACE, i, G.place == i);
        text(62, y + 8, place[i].name, INK_);
        for (int k = 0; k < 3; k++)
            if (prefs.stars[i] > k)
                star(184 + k * 20, y + 6, true);
    }
    const struct place *p = &place[G.place];
    text(264, 50, p->name, HEAD);
    plate(264, 66, 322, 120, K_GREEN + 2, K_GREEN + 1, K_GREEN + 3);
    for (int q = 0; q < BLOCKS; q++)                            /* the floor of it, small */
        for (int j = 0; j < p->block[q][3]; j++)
            for (int i = 0; i < p->block[q][2]; i++) {
                int x = p->block[q][0] + i, y = p->block[q][1] + j;
                rect(425 + (x - y) * 3 - 20, 70 + (x + y) * 3 / 2, 6, 3, (x + y) & 1 ? K_LINO + 3 : K_LINO + 4);
            }
    rect(425 + (p->door[0] - p->door[1]) * 3 - 20, 72 + (p->door[0] + p->door[1]) * 3 / 2, 8, 4, RED_);
    int y = para(264, 194, 322, p->about, INK_) + 6;
    SPRINT(b, "Cure %d, be liked %d%%, and have %s in the bank.", p->cured, p->liked / 10, pounds(p->bank)), y = para(264, y, 322, p->bank ? b : "Cure 15 people, and be liked 42%.", K_GREEN + 1);
    SPRINT(b, "To start with: %s", pounds(p->cash)), text(264, y, b, K_CREAM);
    if (prefs.best[G.place])
        SPRINT(b, "Best: %d months", prefs.best[G.place]), text(264, y + 13, b, K_CREAM);
    button(264, 306, 150, 22, "Open the doors", ID_NEXT, 0, 0), button(486, 306, 100, 22, "Back", ID_BACK, 0, 0);
}
static void draw_how(void)
{
    char b[16];
    draw_world();
    for (int i = 0; i < VW * VH; i++)
        scr[i] = darker[darker[scr[i]]];
    spot(0, 0, VW, VH, ID_NOTHING, 0);
    board_(90, 50, 460, 250, how[G.page].head, false);
    para(110, 82, 420, how[G.page].text, INK_);
    SPRINT(b, "%d of %d", G.page + 1, (int)ARRAY_SIZE(how)), text_mid(90, 460, 276, b, K_CREAM);
    button(104, 270, 90, 20, "Back", ID_PAGE, -1, G.page ? 0 : 2);
    if (G.page < (int)ARRAY_SIZE(how) - 1)
        button(446, 270, 90, 20, "Next", ID_PAGE, 1, 0);
    else
        button(446, 270, 90, 20, "Right then", ID_BACK, 0, 0);
}
static void game_draw(void)
{
    nbtn = 0;
    if (G.screen == S_TITLE)
        draw_title();
    else if (G.screen == S_PLACES)
        draw_places();
    else if (G.screen == S_HOW)
        draw_how();
    else
        draw_play();
}
