#pragma once
/*
 * Must Be This Tall: the title, the buttons and all the boards that open
 * over the park (original; docs/TALL.md). Everything that can be pressed is
 * put in a list as it is drawn, and a press looks for it there. No Toolbox:
 * tests/host/tall_look.c plays it on a PC.
 */
enum { S_TITLE, S_PLACES, S_HOW, S_PLAY };
enum { PN_NONE, PN_RIDES, PN_STALLS, PN_PATHS, PN_STAFF, PN_BOOKS, PN_MENU, PN_FOLK, PN_THING, PN_TRACK, PN_SHELF, PN_WON, PN_LOST };
enum { TL_NONE, TL_THING, TL_PATH, TL_KNOCK, TL_HELD, TL_READY };
enum { IN_U = 1, IN_D = 2, IN_L = 4, IN_R = 8 };
enum { SO_CLICK = 1, SO_BUILD, SO_TILL, SO_SCREAM, SO_BELL, SO_POST, SO_HONK, SO_BANG, SO_IDEA, SO_NO, SO_POP, SO_PURR, SO_SICK, SO_WIN, SO_BOING, SO_GULL, SO_RAIL, SO_ROCKET, SO_LOST };
enum { TALL_MAGIC = 0x4d425431 };
static struct {
    uint32_t magic;
    uint8_t no_music, no_sound, stars[PLACES], saved, seen_how;
    uint16_t best[PLACES];
    uint32_t ever;                                              /* through the gate, in all of them */
    uint8_t thrill, loops;                                      /* the best coaster yet */
    struct world kept;
} prefs;
static void play_sound(int id);                                 /* the window does these */
static void play_music(int id);
static void keep(void);
static void want_full(void);

static struct {
    int screen, back, panel, sel, page, place;
    int tool, kind, face, drag, x0, y0, x1, y1;
    int px, py, cx, cy;                                         /* the pointer, and the square under it */
    bool down, panning, moved, on_map, half;
    int pan, speed, was, pan_x, pan_y, idle, t, got;
    char note[110];
    int note_t, say_i, say_t, quick, rockets;
    int may, may_x, may_y, may_f, may_k;
    bool won_told;
} G;
struct btn { int16_t x, y, w, h, id, arg; };
static struct btn btn[120];
static int nbtn;
static struct { int16_t x, y, t, n; uint8_t what; } puff[24];
static int npuff;

enum { ID_NOTHING, ID_PANEL, ID_SPEED, ID_CLOSE, ID_THING, ID_HIRE, ID_FIRE, ID_GATE, ID_THINK, ID_PRICE, ID_BORROW, ID_LETTER, ID_PICK, ID_SACK, ID_SELL, ID_SHUT, ID_EDIT, ID_PATH, ID_KNOCK, ID_OWN, ID_READY, ID_PIECE, ID_UNDO, ID_FINISH, ID_CAR,
       ID_RESUME, ID_SAVE, ID_HOW, ID_MUSIC, ID_SOUND, ID_FULL, ID_QUIT, ID_START, ID_ON, ID_PLACES, ID_PLACE, ID_BACK, ID_PAGE, ID_NEXT };

/* ---- enamel and tin ---- */
enum { CREAM_ = K_CREAM + 3, PAPER = K_CREAM + 4, INK_ = K_INK, DIM = K_CREAM, HEAD = K_RED + 1, HEADL = K_RED + 2, WHITE_ = K_WHITE + 5, RED_ = K_RED + 2 };
static bool over_(int x, int y, int w, int h) { return G.px >= x && G.px < x + w && G.py >= y && G.py < y + h; }
#define over over_                                              /* the squares with track over them are done with here */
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
static const char *pence(int n)                                 /* to the penny, when there are any */
{
    static char b[4][20];
    static int k;
    char *p = b[k++ & 3];
    if (n % 100 == 0 || ABS(n) >= 100000)
        return pounds(n / 100);
    SPRINT_N(p, 20, "%s`%d.%02d", n < 0 ? "-" : "", ABS(n) / 100, ABS(n) % 100);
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
static void line_(int x0, int y0, int x1, int y1, int c)
{
    int n = MAX(MAX(ABS(x1 - x0), ABS(y1 - y0)), 1);
    for (int i = 0; i <= n; i++)
        rect(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, 2, 2, c);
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
static const char *month_name(int m)
{
    static const char *const n[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    return n[lim(m, 0, 11)];
}

/* ---- starting and stopping ---- */
static void demo_begin(void)
{
    static const uint8_t from[] = { 1, 4, 2, 3, 6 };
    static int turn;
    world_new(from[turn++ % 5], 11), W.demo = 1, W.cash += 3000000, robot_new();
    for (int k = 1; k < THINGS_; k++)
        W.know |= 1u << k;
    W.idea_for = 0;
    struct spot g = gate();
    look_at(g.x, g.y - 9), G.quick = MONTH * 9;                 /* months go by before anybody looks */
}
static void put_by(void) { W.sum = world_sum(), memcpy(&prefs.kept, &W, sizeof W), prefs.saved = W.won != 2; }
static void to_title(void)
{
    if (G.screen == S_PLAY || (G.screen == S_HOW && G.back == S_PLAY))
        put_by(), keep();
    G.screen = S_TITLE, G.panel = PN_NONE, G.tool = TL_NONE, G.idle = 0, npuff = 0, G.note_t = 0, G.say_t = 0, G.rockets = 0;
    view_h = VH, demo_begin(), play_music(1);
}
static void into_play(void)
{
    struct spot g = gate();
    G.screen = S_PLAY, G.panel = PN_NONE, G.tool = TL_NONE, npuff = 0, view_h = VH - BAR, G.say_t = 900, G.quick = 0, G.rockets = 0;
    look_at(g.x, g.y - 9), play_music(2);
}
static void begin(int where)
{
    world_new(where, 0x9e3779b9u ^ ((uint32_t)G.t * 2654435u + (uint32_t)where + 1));
    into_play(), G.speed = 1, G.won_told = false, play_sound(SO_POST);
    note("Put in something that goes round. It is under Rides.");
}
static bool go_on(void)
{
    if (!prefs.saved)
        return false;
    memcpy(&W, &prefs.kept, sizeof W);
    if (!world_sound()) {
        prefs.saved = 0, note("The saved park has blown away. Sorry.");
        demo_begin();
        return false;
    }
    into_play(), G.speed = 0, G.won_told = W.won == 1;
    note("The clock is stopped. Press Space when you are ready.");
    return true;
}

/* ---- what is being put down ---- */
static int thing_ok(void)                                       /* asked once for every square */
{
    if (G.may_x != G.cx || G.may_y != G.cy || G.may_f != G.face || G.may_k != G.kind + G.tool * 64 || G.t % 30 == 0) {
        bool shelf = G.tool == TL_READY;
        int cost = !inside(G.cx, G.cy) ? 0 : shelf ? ready_cost(G.kind) : thing_cost(G.kind, G.cx, G.cy, G.face);
        G.may = !inside(G.cx, G.cy) ? NO_OURS : W.cash < cost ? NO_MONEY : shelf ? ready_may(G.kind, G.cx, G.cy, G.face) : thing_may(G.kind, G.cx, G.cy, G.face);
        G.may_x = G.cx, G.may_y = G.cy, G.may_f = G.face, G.may_k = G.kind + G.tool * 64;
    }
    return G.may;
}
static void put_back(void)                                      /* whoever is being held */
{
    struct folk *p = &W.folk[G.sel];
    if (G.tool == TL_HELD && p->state == ST_HELD)
        p->x = (int16_t)(p->cx * ONE + 128), p->y = (int16_t)(p->cy * ONE + 128), stand_at(p), p->state = ST_IDLE, p->t = 30;
}
static void drop_tool(void) { put_back(), G.tool = TL_NONE, G.drag = 0; }
static int track_here(void) { return G.sel >= 0 && G.sel < THINGS && W.thing[G.sel].kind == T_COASTER ? track_of(G.sel) : -1; }
static void path_line(int (*each)(int x, int y))                /* along, and then up or down */
{
    int x = G.x0, y = G.y0, n = 0;
    for (;;) {
        each(x, y);
        if ((x == G.x1 && y == G.y1) || ++n > 200)
            return;
        if (x != G.x1) x += G.x1 > x ? 1 : -1;
        else y += G.y1 > y ? 1 : -1;
    }
}
static int path_no, path_sum, path_n;
static int path_cost_at(int x, int y)
{
    int no = inside(x, y) ? path_may(x, y) : NO_OURS;
    if (!no && !is_gate(x, y))
        path_sum += path_cost(x, y, G.kind);
    return path_n++;
}
static int path_build_at(int x, int y)
{
    int no = inside(x, y) ? path_put(x, y, G.kind) : NO_OURS;
    if (no)
        path_no = no;
    return path_n++;
}
static int knock_at(int x, int y)
{
    int i = inside(x, y) ? thing_on(x, y) : -1;
    if (knock(x, y))
        path_n++;
    else if (i >= 0)
        path_no = 100;
    return 0;
}
static void drag_done(void)
{
    path_no = path_n = 0;
    if (G.tool == TL_PATH) {
        path_line(path_build_at);
        play_sound(path_no ? SO_NO : SO_BUILD);
        if (path_no)
            note(no_why[path_no]);
    } else if (G.tool == TL_KNOCK) {
        path_line(knock_at);
        play_sound(path_n ? SO_BUILD : SO_NO);
        if (path_no == 100 && !path_n)
            note("Press the ride itself, when you are not knocking, to sell it.");
    }
    G.drag = 0;
}

/* ---- pressing ---- */
static int folk_at(int sx, int sy)
{
    int best = -1, q = 0;
    EACH(i) {
        const struct folk *p = &W.folk[i];
        int x = at_x(p->x, p->y), y = at_y(p->x, p->y);
        if (p->state != ST_RIDE && ABS(sx - x) < 7 && sy > y - 24 && sy < y + 4 && near_of(p->x, p->y) > q)
            q = near_of(p->x, p->y), best = i;
    }
    return best;
}
static int pic_of(const struct thing *t) { return t->kind == T_COASTER ? P_DECOR + D_STATION : t->kind < T_COASTER ? ride_pic[t->kind] : P_STALL + (t->kind - T_CHIPS) * 2; }
static int thing_at(int sx, int sy)                             /* what stands there, and is as tall as that */
{
    int best = -1, q = 0;
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        if (!t->kind)
            continue;
        const uint8_t *p = pic_at(pic_of(t));
        int w = b16(p), h = b16(p + 2), ox = (int16_t)b16(p + 4), a = at_x(t->x * ONE, t->y * ONE), x = t->face ? a + ox - w : a - ox, y = at_y(t->x * ONE, t->y * ONE) - (int16_t)b16(p + 6), z = near_of(t->x * ONE, t->y * ONE), c = t->face ? w - 1 - (sx - x) : sx - x;
        if (sx >= x && sx < x + w && sy >= y && sy < y + h && p[10 + (sy - y) * w + c] && z > q)
            q = z, best = i;
    }
    if (best < 0 && inside(G.cx, G.cy) && over_by[AT(G.cx, G.cy)] && W.track[over_by[AT(G.cx, G.cy)] - 1].used && !W.path[AT(G.cx, G.cy)])
        best = W.track[over_by[AT(G.cx, G.cy)] - 1].thing;      /* any bit of a coaster will do */
    return best;
}
static void open_(int panel) { drop_tool(), G.note_t = 0, G.panel = panel, play_sound(SO_CLICK); }
static void look_over(int i)                                    /* the board for a thing */
{
    int id = (G.sel = i, track_here());
    G.panel = id >= 0 && !W.track[id].done ? PN_TRACK : PN_THING, play_sound(SO_CLICK);
}
static void map_press(void)
{
    if (G.tool == TL_PATH || G.tool == TL_KNOCK) {
        if (inside(G.cx, G.cy))
            G.x0 = G.x1 = G.cx, G.y0 = G.y1 = G.cy, G.drag = 1;
    } else if (G.tool == TL_THING || G.tool == TL_READY) {
        int no = thing_ok(), i;
        if (no) {
            note(no_why[no]), play_sound(SO_NO);
            return;
        }
        i = G.tool == TL_READY ? ready_put(G.kind, G.cx, G.cy, G.face) : thing_put(G.kind, G.cx, G.cy, G.face);
        G.may_x = -1;
        if (i < 0) {
            note(no_why[-i]), play_sound(SO_NO);
            return;
        }
        play_sound(SO_BUILD);
        if (W.thing[i].kind == T_COASTER) {
            G.tool = TL_NONE, G.sel = i, G.panel = track_here() >= 0 && !W.track[track_here()].done ? PN_TRACK : PN_THING;
            if (G.panel == PN_THING)
                note("There she goes! Now lay a queue from her door to the path.");
        } else if (lines_up(W.thing[i].kind)) {
            struct spot d = door_of(&W.thing[i]);
            bool joined = false;
            for (int k = 0; k < 4; k++)
                joined |= inside(d.x + way_x[k], d.y + way_y[k]) && W.path[AT(d.x + way_x[k], d.y + way_y[k])] == PA_PATH;
            if (!joined)                                        /* straight on with the queue */
                G.tool = TL_PATH, G.kind = PA_QUEUE, note("Now drag a queue from its door to the grey path.");
            else
                G.tool = TL_NONE;
        } else if (thing_kind[W.thing[i].kind].group == G_STALL || W.thing[i].kind == T_LOOS || W.thing[i].kind == T_TENT)
            G.tool = TL_NONE;
    } else if (G.tool == TL_HELD) {
        struct folk *p = &W.folk[G.sel];
        if (inside(G.cx, G.cy) && W.path[AT(G.cx, G.cy)] == PA_PATH) {
            p->x = (int16_t)(G.cx * ONE + 128), p->y = (int16_t)(G.cy * ONE + 128), stand_at(p), p->state = ST_IDLE, p->t = 10, G.tool = TL_NONE, play_sound(SO_BOING);
        } else
            note("On a path, please. They have only the one pair of shoes."), play_sound(SO_NO);
    } else {
        G.panning = true, G.moved = false, G.pan_x = G.px, G.pan_y = G.py;
    }
}
static void map_click(void)                                     /* pressed and let go in the same place */
{
    int i = folk_at(G.px, G.py);
    if (G.panel == PN_TRACK)
        return;
    G.panel = PN_NONE;
    if (i >= 0) {
        struct folk *p = &W.folk[i];
        if (p->what == CAT) {
            say(p, B_HEART, 3), play_sound(SO_PURR);
            return;
        }
        if (p->what == GOOSE)
            play_sound(SO_HONK);
        G.sel = i, G.panel = PN_FOLK, play_sound(SO_CLICK);
    } else if ((i = thing_at(G.px, G.py)) >= 0) {
        look_over(i);
    }
}
static const char pieces[] = "suUdDlrjkmnO";
static void piece(int k)
{
    int id = track_here(), no;
    if (id < 0)
        return;
    no = track_add(id, pieces[k], true);
    if (no) {
        note(no == 8 ? no_why[NO_MONEY] : no == 9 ? "That is as long as they come." : piece_why[no]), play_sound(SO_NO);
        return;
    }
    play_sound(SO_RAIL);
}
static void track_told(int id)                                  /* it has come home */
{
    const struct track *t = &W.track[id];
    char b[110];
    if (t->fail) {
        note("It hasn't the speed for a loop. Undo some of it, and make the hill higher."), play_sound(SO_BANG);
        return;
    }
    SPRINT(b, "Finished! Thrill %d, queasy %d, and %d miles an hour. Now it wants a queue.", t->thrill, t->queasy, t->fast);
    note(b), G.panel = PN_THING;
}
static void do_button(int id, int arg)
{
    struct shop *o = G.sel >= 0 && G.sel < THINGS && (G.panel == PN_THING || G.panel == PN_TRACK) ? shop_of(G.sel) : 0;
    int k = track_here();
    if (id != ID_PIECE)
        play_sound(SO_CLICK);
    switch (id) {
    case ID_PANEL: open_(G.panel == arg ? PN_NONE : arg); break;
    case ID_SPEED: G.speed = arg == 0 && !G.speed ? MAX(G.was, 1) : arg, G.was = G.speed ? G.speed : G.was; break;
    case ID_CLOSE: case ID_RESUME: G.panel = PN_NONE; break;
    case ID_THING:
        if (arg == T_COASTER) {
            G.panel = PN_SHELF;
            break;
        }
        G.panel = PN_NONE, G.tool = TL_THING, G.kind = arg, G.may_x = -1;
        break;
    case ID_OWN: G.panel = PN_NONE, G.tool = TL_THING, G.kind = T_COASTER, G.may_x = -1; break;
    case ID_READY: G.panel = PN_NONE, G.tool = TL_READY, G.kind = arg, G.may_x = -1; break;
    case ID_PATH: G.panel = PN_NONE, G.tool = TL_PATH, G.kind = arg, G.drag = 0; break;
    case ID_KNOCK: G.panel = PN_NONE, G.tool = TL_KNOCK, G.drag = 0; break;
    case ID_PIECE:
        if (k >= 0) {
            piece(arg);
            if (W.track[k].done)
                track_told(k);
        }
        break;
    case ID_UNDO: if (k >= 0) track_undo(k), G.panel = PN_TRACK; break;
    case ID_FINISH:
        if (k >= 0) {
            if (track_finish(k) < 0)
                note("It can't find its own way home from there. Take a bit off, and try again."), play_sound(SO_NO);
            else
                track_told(k);
        }
        break;
    case ID_CAR: if (k >= 0) W.track[k].car = (uint8_t)((W.track[k].car + 1) % CARS); break;
    case ID_HIRE:
        if (W.cash < wage_of[arg] * 100)
            note(no_why[NO_MONEY]);
        else
            hire(arg), play_sound(SO_TILL);
        break;
    case ID_FIRE:
        EACH(i)
            if (W.folk[i].what == arg && W.folk[i].state != ST_LEAVE && W.folk[i].state != ST_JOB && W.folk[i].state != ST_DOING) {
                W.folk[i].state = ST_LEAVE;
                break;
            }
        break;
    case ID_GATE: W.gate_price = (int16_t)lim(W.gate_price + arg * 20, 0, 900); break;
    case ID_THINK: W.think = (uint8_t)lim(arg, 0, 3); break;
    case ID_PRICE: if (o) o->price = (int16_t)lim(o->price + arg * 10, 0, 1500); break;
    case ID_BORROW: borrow(arg * 1000); break;
    case ID_LETTER: letter_answer(0, arg); break;
    case ID_PICK:
        if (is_staff(&W.folk[G.sel]) && W.folk[G.sel].state != ST_LEAVE) {
            struct folk *p = &W.folk[G.sel];
            if (p->what == FIXER && p->shop >= 0)
                W.shop[p->shop].called = 0;
            p->shop = -1, p->walking = 0, p->state = ST_HELD, G.tool = TL_HELD, G.panel = PN_NONE, play_sound(SO_BOING);
        }
        break;
    case ID_SACK:
        if (is_staff(&W.folk[G.sel])) {
            struct folk *p = &W.folk[G.sel];
            if (p->what == FIXER && p->shop >= 0)
                W.shop[p->shop].called = 0;
            p->shop = -1, p->state = ST_LEAVE, G.panel = PN_NONE;
        }
        break;
    case ID_SELL: if (W.thing[G.sel].kind) thing_sell(G.sel), G.panel = PN_NONE, play_sound(SO_BUILD); break;
    case ID_SHUT: if (o && o->shut != 2 && (k < 0 || (W.track[k].done && !W.track[k].fail))) o->shut = !o->shut; break;
    case ID_EDIT: if (k >= 0) track_undo(k), G.panel = PN_TRACK; break;
    case ID_SAVE: put_by(), keep(), note("Saved."), G.panel = PN_NONE; break;
    case ID_HOW: G.back = G.screen, G.screen = S_HOW, G.page = 0, prefs.seen_how = 1; break;
    case ID_MUSIC: prefs.no_music = !prefs.no_music; break;
    case ID_SOUND: prefs.no_sound = !prefs.no_sound; break;
    case ID_FULL: want_full(); break;
    case ID_QUIT: to_title(); break;
    case ID_START: G.screen = S_PLACES; break;
    case ID_PLACES: to_title(), G.screen = S_PLACES; break;
    case ID_ON: go_on(); break;
    case ID_PLACE: G.place = arg; break;
    case ID_NEXT: begin(G.place); break;
    case ID_BACK: G.screen = G.screen == S_HOW ? G.back : S_TITLE; break;
    case ID_PAGE: G.page = lim(G.page + arg, 0, (int)ARRAY_SIZE(how) - 1); break;
    default: break;
    }
}
static void ptr_move(int x, int y)
{
    G.px = x, G.py = y, G.idle = 0;
    square_at(x, y, &G.cx, &G.cy);
    G.on_map = y < view_h;
    for (int i = 0; i < nbtn && G.on_map; i++)
        if (over(btn[i].x, btn[i].y, btn[i].w, btn[i].h))
            G.on_map = false;
    if (G.drag == 1)
        G.x1 = lim(G.cx, 0, GW - 1), G.y1 = lim(G.cy, 0, GH - 1);
    if (G.panning) {
        int dx = x - G.pan_x, dy = y - G.pan_y;
        if (ABS(dx) + ABS(dy) > 4 || G.moved)
            G.moved = true, cam_x -= dx, cam_y -= dy, G.pan_x = x, G.pan_y = y, cam_keep();
    }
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
        drag_done();
    if (G.panning && !G.moved && G.screen == S_PLAY)
        map_click();
    G.panning = false;
}
static void go_back(void)
{
    if (G.screen == S_PLAY) {
        if (G.drag)
            G.drag = 0;
        else if (G.tool)
            drop_tool();
        else if (G.panel != PN_WON && G.panel != PN_LOST)
            G.panel = G.panel ? PN_NONE : PN_MENU;
    } else if (G.screen != S_TITLE) {
        do_button(ID_BACK, 0);
    }
}
static void ptr_right(void)
{
    if (G.tool == TL_THING || G.tool == TL_READY)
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
    } else if (G.panel != PN_WON && G.panel != PN_LOST) {
        static const char keys[] = "rtpsb";
        for (int i = 0; i < 5; i++)
            if (ch == keys[i])
                do_button(ID_PANEL, PN_RIDES + i);
        if (ch >= '1' && ch <= '3')
            do_button(ID_SPEED, ch - '0');
        else if (ch == ' ')
            do_button(ID_SPEED, 0);
        else if (ch == 'x')
            G.face = !G.face;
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
        static const uint8_t snd[] = { [EV_MONEY] = SO_TILL, [EV_LETTER] = SO_POST, [EV_HONK] = SO_HONK, [EV_BROKEN] = SO_BANG, [EV_IDEA] = SO_IDEA, [EV_SCREAM] = SO_SCREAM, [EV_SICK] = SO_SICK, [EV_POP] = SO_POP, [EV_GULL] = SO_GULL, [EV_BELL] = SO_BELL, [EV_WIN] = SO_WIN };
        int k = ev[i].what, s = k < (int)ARRAY_SIZE(snd) ? snd[k] : 0;
        if (k == EV_MONEY || k == EV_BUILT || k == EV_POP || k == EV_BROKEN || k == EV_SICK)
            add_puff(k, ev[i].x, ev[i].y, ev[i].n);
        if (G.screen == S_PLAY && s && G.t - hush[s] > (s == SO_TILL ? 200 : s == SO_SCREAM ? 130 : s == SO_BELL ? 260 : 30)) {
            int x = at_x(ev[i].x * ONE, ev[i].y * ONE), y = at_y(ev[i].x * ONE, ev[i].y * ONE);
            if (k == EV_LETTER || k == EV_WIN || k == EV_IDEA || seen(x, y, 60))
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
        if (G.say_t-- < -560)
            G.say_t = 1500 + (int)((uint32_t)G.t * 7919u & 2047), G.say_i = (G.say_i * 7 + 11) % (int)ARRAY_SIZE(tannoy);
    }
    int n = 0;
    G.half = false;
    if (G.screen == S_PLAY && G.panel != PN_MENU && G.panel != PN_WON && G.panel != PN_LOST)
        n = G.speed == 1 ? G.t & 1 : G.speed == 2 ? 1 : G.speed == 3 ? 3 : 0, G.half = G.speed == 1 && (G.t & 1);
    else if (G.screen != S_PLAY && !(G.screen == S_HOW && G.back == S_PLAY))
        n = G.quick > 0 ? 90 : G.t & 1, G.half = G.quick <= 0 && (G.t & 1);
    if (n)
        EACH(i)
            was_x[i] = W.folk[i].x, was_y[i] = W.folk[i].y;
    for (int i = 0; i < n; i++) {
        sim_step();
        if (W.demo) {
            robot(), W.won = 0;
            if (G.quick > 0)
                G.quick--, nev = 0;
        }
    }
    if (n || G.t & 1)
        tick_ += G.t & 1;
    halfway = G.half;
    events();
    for (int i = 0; i < npuff; i++)
        if (++puff[i].t > 70)
            memmove(puff + i, puff + i + 1, sizeof *puff * (size_t)(--npuff - i)), i--;
    if (G.rockets > 0 && --G.rockets % 70 == 0)
        play_sound(SO_ROCKET);
    if (showing_off()) {                                        /* a stroll round somebody else's park */
        struct spot g = gate();
        int k = G.idle - 900, far_ = cv_wave(k / 12 & 255) * 17, up = cv_wave((k / 19 + 64) & 255) * 9;
        cam_x = (g.x - g.y + 11) * 16 - VW / 2 + far_, cam_y = (g.x + g.y - 11) * 8 - VH / 2 + up, cam_keep();
        if (k > 60 * 80)
            to_title(), G.idle = 901;
    }
    if (G.screen == S_PLAY) {
        for (int i = 0; i < TRACKS; i++)
            if (W.track[i].used && W.track[i].done && !W.track[i].fail)
                prefs.thrill = (uint8_t)MAX(prefs.thrill, W.track[i].thrill), prefs.loops = (uint8_t)MAX(prefs.loops, W.track[i].loops);
        if (W.won == 1 && !G.won_told) {
            int m = W.year * 12 + W.month - 2, s = 1 + (W.liked >= place[W.where].liked + 100) + (m <= 30 + W.where * 6);
            G.won_told = true, drop_tool(), G.panel = PN_WON, G.rockets = 1200, play_sound(SO_WIN);
            G.got = s;
            if (s > prefs.stars[W.where])
                prefs.stars[W.where] = (uint8_t)s;
            if (!prefs.best[W.where] || m < prefs.best[W.where])
                prefs.best[W.where] = (uint16_t)m;
            prefs.ever += W.came;
            put_by(), keep();
        } else if (W.won == 2 && G.panel != PN_LOST) {
            drop_tool(), G.panel = PN_LOST, prefs.saved = 0, play_sound(SO_LOST), keep();
        }
        if ((G.panel == PN_FOLK && W.folk[G.sel].what == GONE) || ((G.panel == PN_THING || G.panel == PN_TRACK) && !W.thing[G.sel].kind))
            G.panel = PN_NONE;
        if (G.tool == TL_HELD && W.folk[G.sel].state != ST_HELD)
            G.tool = TL_NONE;
    }
}

/* ---- drawing what lies over the park ---- */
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
static int tint_line(int x, int y)
{
    int no = !inside(x, y) ? NO_OURS : G.tool == TL_KNOCK ? 0 : path_may(x, y);
    if (inside(x, y))
        tint(x, y, no ? K_RED + 3 : G.tool == TL_KNOCK ? K_ORANGE + 3 : G.kind == PA_QUEUE ? K_ORANGE + 4 : K_GREEN + 4);
    return 0;
}
static void draw_ghost(void)
{
    static uint8_t red[256];
    if ((G.tool == TL_PATH || G.tool == TL_KNOCK) && (G.drag || G.on_map)) {
        if (!G.drag)
            G.x0 = G.x1 = G.cx, G.y0 = G.y1 = G.cy;
        path_line(tint_line);
    } else if ((G.tool == TL_THING || G.tool == TL_READY) && G.on_map) {
        int no = thing_ok(), w, h, k = G.tool == TL_READY ? T_COASTER : G.kind;
        struct thing t = { (uint8_t)k, (uint8_t)G.cx, (uint8_t)G.cy, (uint8_t)G.face, -1, 0 };
        if (!inside(G.cx, G.cy))
            return;
        for (int i = 1; i < K_COUNT; i++)
            red[i] = (uint8_t)(K_RED + (i - 1) % 6);
        size_of(k, G.face, &w, &h);
        if (G.tool == TL_READY) {                               /* where all of it would go */
            struct joint j = joint_start(&t), e;
            struct spot s[3];
            int l[3], m[3];
            for (const char *c = ready_made[G.kind].way; *c; c++) {
                int n = piece_cells(j, *c, s, &e);
                for (int i = 0; i < n; i++)
                    if (inside(s[i].x, s[i].y))
                        tint(s[i].x, s[i].y, no ? K_RED + 3 : K_YELLOW + 4);
                j = e;
            }
            j = joint_start(&t);
            for (const char *c = ready_made[G.kind].way; *c; c++) {
                piece_cells(j, *c, s, &e);
                l[0] = at_x(j.x * ONE + 128, j.y * ONE + 128), l[1] = at_y(j.x * ONE + 128, j.y * ONE + 128) - up_of(j.h * LEVEL + 90), l[2] = 3500, m[0] = at_x(e.x * ONE + 128, e.y * ONE + 128), m[1] = at_y(e.x * ONE + 128, e.y * ONE + 128) - up_of(e.h * LEVEL + 90), m[2] = 3500;
                rail_line(l, m, no ? K_RED + 3 : K_WHITE + 5), l[1]++, m[1]++, rail_line(l, m, no ? K_RED + 1 : K_INK);
                j = e;
            }
        }
        for (int b = 0; b < h; b++)
            for (int a = 0; a < w; a++)
                tint(G.cx + a, G.cy + b, no ? K_RED + 3 : K_GREEN + 4);
        if (has_door(k)) {
            struct spot d = door_of(&t);
            tint(d.x, d.y, no ? K_RED + 3 : K_ORANGE + 3);
        }
        blit(pic_of(&t), at_x(G.cx * ONE, G.cy * ONE), at_y(G.cx * ONE, G.cy * ONE), 3600, G.face, no ? red : plain);
    } else if (G.tool == TL_HELD && G.on_map && inside(G.cx, G.cy)) {
        tint(G.cx, G.cy, W.path[AT(G.cx, G.cy)] == PA_PATH ? K_GREEN + 4 : K_RED + 3);
    } else if (G.panel == PN_TRACK && track_here() >= 0 && !W.track[track_here()].done) {
        struct joint j = track_end(&W.track[track_here()]);     /* where the next piece goes */
        int x = j.x * ONE + 128, y = j.y * ONE + 128, sx = at_x(x, y), sy = at_y(x, y), up = up_of(j.h * LEVEL + 90), a = G.t / 6 & 3;
        if (inside(j.x, j.y))
            tint(j.x, j.y, K_YELLOW + 4);
        for (int i = 0; i < up; i += 2)
            rail_dot(sx, sy - i, 3900, K_YELLOW + 4);
        int dx = (way_x[j.way] - way_y[j.way]) * 2, dy = way_x[j.way] + way_y[j.way];
        for (int i = -6; i < 7; i++)                            /* an arrow */
            for (int k = -2; k < 3; k++) {
                int f = i + a, wide = f > 2 ? 7 - f : 2;
                if (ABS(k) * 2 <= wide * 2)
                    rect(sx + dx * f + k * ((dx > 0) == (dy > 0) ? -2 : 2), sy - up + dy * f + k, 2, 1, ABS(k) * 2 > wide * 2 - 2 ? K_INK : K_YELLOW + 4);
            }
    }
}
static void draw_puffs(void)
{
    for (int i = 0; i < npuff; i++) {
        int x = at_x(puff[i].x * ONE + 128, puff[i].y * ONE + 128), y = at_y(puff[i].x * ONE + 128, puff[i].y * ONE + 128) - 24, t = puff[i].t;
        if (!seen(x, y, 30))
            continue;
        if (puff[i].what == EV_MONEY) {
            if (t < 44) {
                char b[24];
                SPRINT(b, "+%s", pence(puff[i].n));
                text_out(x - text_w(b) / 2, y - 8 - t / 3, b, K_YELLOW + 4);
            }
        } else if (t < 24) {                                    /* dust */
            for (int k = 0; k < 10; k++) {
                int a = k * 26, r = 10 + t, s = 5 - t / 5, c = puff[i].what == EV_BROKEN ? K_DARK + 2 : puff[i].what == EV_SICK ? K_LIME + 2 : puff[i].what == EV_POP ? K_RED + 2 : K_WHITE + 3;
                rect(x + cv_wave((a + 64) & 255) * r / 9, y + 22 + cv_wave(a & 255) * r / 18 - t / 3, s, s, c + k % 3);
            }
        }
    }
}
static void draw_rockets(void)                                  /* somebody let them off early */
{
    static const uint8_t col[] = { K_LAMP + 2, K_NEON + 2, K_LIME + 3, K_BLUE + 3, K_RED + 3 };
    if (!G.rockets)
        return;
    for (int i = 0; i < 5; i++) {
        int t = 1200 - G.rockets + i * 43, n = t / 110, a = t % 110, h = hash2(n * 5 + i, 9), x = 60 + h % (VW - 120), y = 40 + h / 7 % 110;
        if (t < 110 && a < i * 20)
            continue;
        if (a < 34) {
            int yy = view_h - (view_h - y) * a / 34;
            rect(x, yy, 2, 5, K_LAMP + 4), rect(x, yy + 6, 1, 4, K_LAMP + 1);
        } else
            for (int k = 0; k < 44; k++) {
                int b = a - 34, r = (k % 2 ? 46 : 30) * (100 - (76 - b) * (76 - b) / 58) / 100, px = x + cv_wave((k * 23 + 64) & 255) * r / 9, py = y + cv_wave(k * 23 & 255) * r / 10 + b * b / 160;
                if (b < 54 || (k + b) % 3)
                    rect(px, py, b < 40 ? 2 : 1, b < 40 ? 2 : 1, col[(n + i) % 5] + (k + b / 5) % 3);
            }
    }
}
static void draw_bar(void)
{
    int y = VH - BAR;
    char b[64];
    const struct place *p = &place[W.where];
    rect(0, y, VW, BAR, HEAD), rect(0, y, VW, 1, INK_), rect(0, VH - 2, VW, 2, K_RED);
    for (int i = 0; i < VW; i += 12)                            /* a pelmet */
        rect(i, y + 1, 6, 3, K_CREAM + 4), rect(i + 6, y + 1, 6, 3, K_RED + 2), rect(i + 1, y + 4, 4, 1, K_CREAM + 2);
    spot(0, y, VW, BAR, ID_NOTHING, 0);
    plate(5, y + 7, 130, 31, K_INK + 1, K_INK, K_INK + 4);      /* the till */
    text(12, y + 10, "Bank", K_GREY + 2);
    const char *m = pounds(W.cash / 100);
    text(128 - text_w(m), y + 10, m, W.cash < 0 ? K_RED + 3 : K_YELLOW + 4);
    SPRINT(b, "%s, year %d", month_name(W.month), W.year + 1);
    text(12, y + 23, b, K_GREEN + 4);
    rect(12, y + 34, 116, 1, K_INK + 3), rect(12, y + 34, (int)(W.steps % MONTH) * 116 / MONTH, 1, K_GREEN + 4);
    static const char *const name[] = { "Rides", "Stalls", "Paths", "Staff", "Books", "Menu" };
    for (int i = 0; i < 6; i++) {
        int x = 144 + i * 47;
        bool in = G.panel == PN_RIDES + i, o = over(x, y + 5, 45, 35);
        plate(x, y + 5, 45, 35, in ? K_YELLOW + 3 : o ? K_WHITE + 5 : PAPER, in ? K_YELLOW + 1 : K_WHITE + 5, in ? K_YELLOW + 4 : K_CREAM + 1);
        blit(P_PRESS + i, x + 22, y + 28 - (o && !in), -1, false, plain);
        text_mid(x, 45, y + 27, name[i], INK_);
        spot(x, y + 5, 45, 35, ID_PANEL, PN_RIDES + i);
    }
    plate(430, y + 7, 124, 31, K_INK + 1, K_INK, K_INK + 4);    /* how it is going */
    blit(P_ICON + B_HEART, 436, y + 12, -1, false, plain);
    bar(447, y + 12, 74, W.liked, 1000, K_RED);
    rect(447 + 1 + 72 * p->liked / 1000, y + 10, 1, 11, WHITE_);
    SPRINT(b, "%d%%", W.liked / 10), text(525, y + 9, b, WHITE_);
    SPRINT(b, "%d here, %d came", W.here, (int)W.came), text(437, y + 23, b, W.came >= p->came ? K_GREEN + 5 : K_CREAM + 4);
    for (int i = 0; i < 4; i++) {
        int x = 561 + i * 19;
        bool in = G.speed == i;
        plate(x, y + 10, 18, 25, in ? K_YELLOW + 3 : over(x, y + 10, 18, 25) ? WHITE_ : PAPER, in ? K_YELLOW + 1 : WHITE_, K_CREAM + 1);
        if (!i)
            rect(x + 5, y + 18, 3, 9, INK_), rect(x + 10, y + 18, 3, 9, INK_);
        else
            for (int k = 0; k < i; k++)
                for (int q = 0; q < 4; q++)
                    rect(x + 9 - i * 2 + k * 4 + q, y + 18 + q, 1, 9 - 2 * q, INK_);
        spot(x, y + 10, 18, 25, ID_SPEED, i);
    }
}
static void draw_post(void)                                     /* the first letter, on the right: a picture postcard */
{
    if (!W.nletter || (G.panel && G.panel != PN_FOLK && G.panel != PN_THING && G.panel != PN_TRACK))
        return;
    char b[200];
    const struct letter *l = &W.letter[0];
    letter_text(l, b, sizeof b);
    int x = VW - 206, y = 8, two = letter_asks(l->kind) == 2, h = para(0, -900, 178, b, INK_) + 900 + 34;
    shadow_box(x + 3, y + 3, 198, h);
    plate(x, y, 198, h, K_WHITE + 4, WHITE_, K_WHITE + 2);
    for (int i = 0; i < 198 - 4; i++)
        rect(x + 2 + i, y + 2, 1, 4, i / 8 % 3 == 0 ? RED_ : i / 8 % 3 == 1 ? K_WHITE + 5 : K_BLUE + 2);
    spot(x, y, 198, h, ID_NOTHING, 0);
    int e = para(x + 10, y + 10, 178, b, INK_) + 3;
    if (two)
        button(x + 10, e, 84, 17, "Let them in", ID_LETTER, 1, 0), button(x + 104, e, 84, 17, "We are full", ID_LETTER, 0, 0);
    else
        button(x + 130, e, 58, 17, "Right", ID_LETTER, 0, 0);
    if (W.nletter > 1 && !two)
        SPRINT(b, "%d more", W.nletter - 1), text(x + 10, e + 3, b, K_GREY + 1);
}
static void small_pic(int n, int x, int y, int w, int h)        /* in a box, half as big if it has to be: the feet at the bottom */
{
    const uint8_t *p = pic_at(n);
    int pw = b16(p), ph = b16(p + 2), k = pw <= w && ph <= h ? 1 : pw <= w * 2 && ph <= h * 2 ? 2 : 3, a = x + (w - pw / k) / 2, b = y + h - ph / k;
    for (int j = 0; j < ph / k; j++)
        for (int i = 0; i < pw / k; i++) {
            const uint8_t *q = p + 10 + j * k * pw + i * k;
            int c = q[0];
            for (int z = 1; z < k * k && (!c || c == K_INK); z++)
                c = q[z / k * pw + z % k] ? q[z / k * pw + z % k] : c;
            if (c)
                rect(a + i, b + j, 1, 1, c);
        }
}
static void draw_rides(void)
{
    static int last = T_CUDDIES;
    char b[64];
    board_(8, 8, 420, 302, "Rides", true);
    for (int i = 0; i < 14; i++) {
        int k = T_CUDDIES + i, x = 16 + i % 4 * 64, y = 30 + i / 4 * 68, known = knows(k);
        bool o = over(x, y, 61, 65), dear = W.cash < thing_kind[k].cost * 100;
        plate(x, y, 61, 65, !known ? K_CREAM + 2 : o ? WHITE_ : K_BLUE + 5, K_WHITE + 5, K_BLUE + 3);
        if (known)
            small_pic(k == T_COASTER ? P_CAR + 2 * 32 * 5 + 80 + 2 : ride_pic[k] + (o ? 1 + G.t / 5 % ride_frames[k] : 0), x + 3, y + 3, 55, 47);
        else
            text_mid(x, 61, y + 22, "?", K_CREAM);
        text_mid(x, 61, y + 52, known ? pounds(thing_kind[k].cost) : "not yet", dear || !known ? RED_ : INK_);
        if (known)
            spot(x, y, 61, 65, ID_THING, k);
        if (o)
            last = k;
    }
    const struct thing_kind *k = &thing_kind[last];
    rect(278, 28, 1, 274, K_CREAM + 1);
    if (!knows(last)) {
        text(288, 32, "Nobody has thought of it", RED_), para(288, 50, 130, last == W.idea_for ? "But somebody is in the bath, thinking, at this very moment." : "Spend a little on ideas, in the Books, and it will come to somebody in the bath.", INK_);
        return;
    }
    text(288, 32, k->name, HEAD);
    int y = para(288, 50, 130, k->about, INK_) + 8;
    text(288, y, "Thrill", INK_), bar(332, y + 2, 84, k->thrill, 100, K_RED), y += 15;
    text(288, y, "Queasy", INK_), bar(332, y + 2, 84, k->queasy, 100, K_LIME), y += 18;
    if (k->tall)
        SPRINT(b, "Must be this tall: %d cm", k->tall), text(288, y, b, INK_), y += 15;
    else
        text(288, y, "All sizes", INK_), y += 15;
    SPRINT(b, "%d people at a time", k->seats), text(288, y, b, DIM), y += 15;
    SPRINT(b, "%s a month to run", pounds(k->upkeep)), text(288, y, b, DIM), y += 15;
    if (k->dry)
        text(288, y, "It has a roof", DIM), y += 15;
    if (last == T_COASTER)
        para(288, y + 4, 130, "Four of them will fit in a park, if the neighbours are deaf.", DIM);
}
static void draw_stalls(void)
{
    static const uint8_t list[] = { T_CHIPS, T_ICE, T_TEA, T_FLOSS, T_BALLOONS, T_HATS, T_BROLLIES, T_TENT, T_LOOS, T_BENCH, T_BIN, T_LAMP, T_FLOWERS, T_GNOME, T_TOPIARY, T_FOUNTAIN, T_SIGN };
    static int last = T_CHIPS;
    char b[64];
    board_(8, 8, 420, 284, "Stalls, and things to look at", true);
    for (int i = 0; i < (int)ARRAY_SIZE(list); i++) {
        int x = 16 + i % 5 * 53, y = 30 + i / 5 * 63, k = list[i], known = knows(k);
        bool o = over(x, y, 50, 60), dear = W.cash < thing_kind[k].cost * 100;
        plate(x, y, 50, 60, !known ? K_CREAM + 2 : o ? WHITE_ : K_BLUE + 5, K_WHITE + 5, K_BLUE + 3);
        if (known)
            small_pic(P_STALL + (k - T_CHIPS) * 2 + (o && G.t / 14 & 1), x + 3, y + 3, 44, 42);
        else
            text_mid(x, 50, y + 20, "?", K_CREAM);
        text_mid(x, 50, y + 47, known ? pounds(thing_kind[k].cost) : "not yet", dear || !known ? RED_ : INK_);
        if (known)
            spot(x, y, 50, 60, ID_THING, k);
        if (o)
            last = k;
    }
    rect(286, 28, 1, 256, K_CREAM + 1);
    const struct thing_kind *k = &thing_kind[last];
    if (!knows(last)) {
        para(296, 32, 124, "Nobody has thought of it yet. Spend a little on ideas, in the Books.", INK_);
        return;
    }
    text(296, 32, k->name, HEAD);
    int y = para(296, 50, 124, k->about, INK_) + 8;
    if (k->price)
        SPRINT(b, "Sells at %s", pence(k->price)), text(296, y, b, DIM), y += 15;
    if (k->upkeep)
        SPRINT(b, "%s a month to run", pounds(k->upkeep)), text(296, y, b, DIM), y += 15;
    para(296, y + 4, 124, has_door(last) ? "Its front goes on a path. X or the right button turns it round." : "Near a path is best, where they can see it. Press again and again for more; Esc when that is enough.", DIM);
}
static void draw_paths(void)
{
    static const char *const nm[] = { "Path", "Queue", "Knock down" };
    static const char *const about[] = { "Grey slabs, `8 a square. Everybody walks on these.", "Orange, and with a rope. From the door of a ride to the grey path. The longer it is, the more can stand in it.", "Paths, stalls, trees and rocks. Rides have to be sold: press on one." };
    board_(220, 160, 212, 150, "Paths", true);
    for (int i = 0; i < 3; i++) {
        int y = 184 + i * 41;
        button(230, y, 70, 34, nm[i], i < 2 ? ID_PATH : ID_KNOCK, i + 1, 0);
        para(308, y - 1, 118, i == 0 ? "Grey slabs, `8 each. For walking on." : i == 1 ? "With a rope. From a ride's door to the path." : "Paths, stalls, trees and rocks. Not rides.", DIM);
        (void)about;
    }
}
static void draw_staff(void)
{
    static const char *const about[] = { "Mends the rides, before they stop if possible. Comes with a spanner and an opinion.", "Follows the chip papers about. Deals with what the Bath did.", "Somebody in a goose. It waves at a queue until the queue stops moaning." };
    char b[80];
    int here_[ROLES] = { 0 };
    board_(8, 8, 360, 262, "Staff", true);
    for (int r = 0; r < ROLES; r++) {
        int y = 30 + r * 66;
        here_[r] = count(r);
        plate(16, y, 344, 62, PAPER, K_CREAM + 5, K_CREAM + 1);
        plate(20, y + 4, 44, 54, K_BLUE + 5, K_BLUE + 3, WHITE_);
        struct folk f = { .what = (uint8_t)r, .look = 5 };
        blit(crowd_pic(r, false, over(16, y, 344, 62) ? A_JOY + (G.t / 9 & 3) : G.t / 30 & 1), 42, y + (r == GOOSEY ? 52 : 46), -1, false, dyed(&f));
        static const char *const nm[] = { "Fixers", "Sweepers", "Geese" };
        text(74, y + 6, nm[r], HEAD);
        SPRINT(b, "%s a month each", pounds(wage_of[r])), text(74 + 70, y + 6, b, DIM);
        para(74, y + 21, 186, about[r], INK_);
        SPRINT(b, "%d", here_[r]), text_mid(272, 84, y + 8, b, INK_);
        button(272, y + 5, 24, 18, "-", ID_FIRE, r, here_[r] ? 0 : 2), button(332, y + 5, 24, 18, "+", ID_HIRE, r, W.cash < wage_of[r] * 100 ? 2 : 0);
        bar(272, y + 34, 84, here_[r], 12, r == FIXER ? K_ORANGE : r == SWEEPER ? K_MOSS : K_GREY);
    }
    SPRINT(b, "All the wages: %s a month.", pounds(wages())), text(18, 232, b, INK_);
    text(18, 248, "They find their own work. Press on one to move them.", DIM);
}
static void draw_books(void)
{
    char b[80];
    const struct place *p = &place[W.where];
    int best = 0;
    for (int i = 0; i < TRACKS; i++)
        if (W.track[i].used && W.track[i].done)
            best = MAX(best, W.track[i].thrill);
    board_(8, 8, 420, 302, "The Books", true);
    text(18, 30, p->name, HEAD);
    static const char *const what[] = { "Through the gate", "How much we are liked", "In the bank, less the loan", "A coaster with a thrill of" };
    for (int i = 0; i < 3 + (p->ride > 0); i++) {
        int y = 46 + i * 14, v = i == 0 ? (int)W.came : i == 1 ? W.liked / 10 : i == 2 ? (W.cash - W.loan) / 100 : best, w = i == 0 ? p->came : i == 1 ? p->liked / 10 : i == 2 ? p->bank : p->ride;
        bool ok = goal_met(i);
        plate(18, y, 11, 11, ok ? K_GREEN + 3 : WHITE_, K_CREAM + 1, K_CREAM + 5);
        if (ok)
            line_(20, y + 5, 22, y + 7, WHITE_), line_(22, y + 7, 26, y + 2, WHITE_);
        text(36, y, what[i], INK_);
        if (i == 1)
            SPRINT(b, "%d%% of %d%%", v, w);
        else if (i == 2)
            SPRINT(b, "%s of %s", pounds(v), pounds(w));
        else
            SPRINT(b, "%d of %d", v, w);
        text(270 - text_w(b), y, b, ok ? K_GREEN + 1 : INK_);
    }
    plate(18, 108, 252, 120, K_INK + 1, K_INK, K_INK + 3);      /* the graph */
    for (int i = 1; i < 5; i++)
        rect(20, 108 + i * 24, 248, 1, K_INK + 3);
    static const uint8_t col[] = { K_YELLOW + 3, K_RED + 3, K_GREEN + 4 };
    static const char *const nm[] = { "Money", "Liked", "People" };
    for (int k = 0; k < 3; k++) {
        int lo = 0, hi = k == 1 ? 1000 : 10, n = W.ngraph;
        for (int i = 0; i < n; i++)
            lo = MIN(lo, W.graph[k][i]), hi = MAX(hi, W.graph[k][i]);
        for (int i = 1; i < n; i++)
            line_(24 + (i - 1) * 238 / MAX(n - 1, 1), 222 - (W.graph[k][i - 1] - lo) * 108 / (hi - lo), 24 + i * 238 / MAX(n - 1, 1), 222 - (W.graph[k][i] - lo) * 108 / (hi - lo), col[k]);
        rect(22 + k * 70, 235, 8, 8, INK_), rect(23 + k * 70, 236, 6, 6, col[k]), text(34 + k * 70, 233, nm[k], INK_);
    }
    if (W.ngraph < 2)
        text_mid(18, 252, 162, "Nothing to draw until next month", K_GREY + 2);
    text(18, 252, "To get in", HEAD);
    button(84, 250, 20, 17, "-", ID_GATE, -1, 0), text_mid(104, 52, 253, W.gate_price ? pence(W.gate_price) : "nothing", INK_), button(156, 250, 20, 17, "+", ID_GATE, 1, 0);
    text(184, 253, W.gate_price > 60 + worth_it() * 7 ? "Too dear" : "Fair enough", W.gate_price > 60 + worth_it() * 7 ? RED_ : DIM);
    text(18, 274, "Ideas", HEAD);
    static const char *const th[] = { "None", "Some", "More", "Lots" };
    for (int i = 0; i < 4; i++)
        button(84 + i * 46, 272, 44, 17, th[i], ID_THINK, i, W.think == i);
    if (W.idea_for)
        bar(18, 295, 252, W.ideas, thing_kind[W.idea_for].idea * 30, K_PURPLE);
    else
        text(18, 292, "They have thought of everything.", DIM);
    rect(280, 28, 1, 276, K_CREAM + 1);
    text(290, 30, "Last month", HEAD);
    static const char *const row[] = { "Taken", "at the gate", "Spent", "on wages" };
    for (int i = 0; i < 4; i++) {
        const char *m = pounds((i == 0 ? W.took_was : i == 1 ? W.gate_was : i == 2 ? W.spent_was : W.wages_was) / 100);
        text(290 + (i & 1) * 8, 46 + i * 13, row[i], i & 1 ? DIM : INK_), text(418 - text_w(m), 46 + i * 13, m, i & 1 ? DIM : INK_);
    }
    text(290, 108, "So far this month", HEAD);
    for (int i = 0; i < 2; i++) {
        const char *m = pounds((i == 0 ? W.took : W.spent) / 100);
        text(290, 124 + i * 13, row[i * 2], INK_), text(418 - text_w(m), 124 + i * 13, m, INK_);
    }
    text(290, 160, "Every month", HEAD);
    SPRINT(b, "%s", pounds(wages())), text(290, 176, "Wages", INK_), text(418 - text_w(b), 176, b, INK_);
    SPRINT(b, "%s", pounds(upkeep())), text(290, 189, "Electric, and oil", INK_), text(418 - text_w(b), 189, b, INK_);
    SPRINT(b, "%s", pounds(think_cost[W.think])), text(290, 202, "Ideas", INK_), text(418 - text_w(b), 202, b, INK_);
    text(290, 226, "The bank", HEAD);
    SPRINT(b, "We owe %s", pounds(W.loan / 100)), text(290, 242, b, W.loan ? RED_ : INK_);
    button(290, 260, 128, 18, "Borrow `1,000", ID_BORROW, 1, W.loan >= 2000000 ? 2 : 0);
    button(290, 282, 128, 18, "Pay back `1,000", ID_BORROW, -1, !W.loan || W.cash < 100000 ? 2 : 0);
}
static void draw_menu(void)
{
    board_(220, 60, 200, 216, "Must Be This Tall", true);
    button(240, 86, 160, 19, "Carry on", ID_RESUME, 0, 0), button(240, 108, 160, 19, "Save", ID_SAVE, 0, 0), button(240, 130, 160, 19, "How to play", ID_HOW, 0, 0);
    button(240, 152, 160, 19, "Full screen", ID_FULL, 0, 0);
    button(240, 174, 78, 19, prefs.no_music ? "Music off" : "Music on", ID_MUSIC, 0, !prefs.no_music), button(322, 174, 78, 19, prefs.no_sound ? "Sounds off" : "Sounds on", ID_SOUND, 0, !prefs.no_sound);
    button(240, 196, 160, 19, "Another park", ID_PLACES, 0, 0), button(240, 218, 160, 19, "Save, and back to the title", ID_QUIT, 0, 0);
    text_mid(220, 200, 250, "It is saved when you leave.", DIM);
}
static const char *doing(const struct folk *p)
{
    static char b[80];
    const char *it = thing_kind[kind_of(p->shop)].name;
    bool there_ = p->shop >= 0 && kind_of(p->shop);
    switch (p->state) {
    case ST_WALK: if (!there_) return "Just coming in"; SPRINT(b, "Off to: %s", it); return b;
    case ST_QUEUE: SPRINT(b, "In the queue: %s", it); return b;
    case ST_RIDE: SPRINT(b, kind_of(p->shop) == T_LOOS ? "Busy. Do you mind?" : "On: %s", it); return b;
    case ST_SIT: return "Having a sit down";
    case ST_SICK: return "Looking at the path, closely";
    case ST_LEAVE: return "Off home";
    case ST_JOB: if (p->what == GOOSEY) return "Waddling to a queue"; if (p->what == SWEEPER) return "On the way to a mess"; SPRINT(b, "On the way: %s", it); return b;
    case ST_DOING: if (p->what == GOOSEY) return "Waving"; if (p->what == SWEEPER) return "Sweeping"; SPRINT(b, "Hitting this: %s", it); return b;
    default: return is_staff(p) ? "Strolling, and looking busy" : "Wandering about";
    }
}
static void draw_folk_card(void)
{
    const struct folk *p = &W.folk[G.sel];
    char b[130], c[40];
    int x = 8, y = 8, w = 210;
    if (p->what == GOOSE || p->what == INSPECTOR) {
        board_(x, y, w, 78, p->what == GOOSE ? "A goose" : "The Inspector", true);
        para(x + 10, y + 26, w - 20, p->what == GOOSE ? "It has not paid. It has no plans to pay. Any of the staff will see it off, given time." : "He is counting the screws. He does not like loose ones, or litter, or you.", INK_);
        return;
    }
    SPRINT(b, "%s %s", NAME_OF(p));
    bool staff = is_staff(p);
    int h = staff ? 132 : 214;
    board_(x, y, w, h, b, true);
    plate(x + 10, y + 26, 44, 50, K_BLUE + 5, K_BLUE + 3, WHITE_);
    blit(crowd_pic(p->what, false, G.t / 20 & 1), x + 32, y + (p->what == GOOSEY ? 70 : 64), -1, false, dyed(p));
    text(x + 62, y + 26, staff ? role_name[p->what] : mood_word[lim(p->happy / 170, 0, 5)], HEAD);
    if (!staff) {
        SPRINT(c, "%d cm tall%s", p->tall, p->hold & HOLD_HAT ? ", and a hat" : ""), text(x + 62, y + 40, c, DIM);
        SPRINT(c, "%s in a pocket", pence(p->purse * 10)), text(x + 62, y + 53, c, DIM);
        SPRINT(c, "%d ride%s so far", p->rides, p->rides == 1 ? "" : "s"), text(x + 62, y + 66, c, DIM);
        text(x + 10, y + 82, doing(p), INK_);
        int yy = y + 98;
        static const char *const nm[] = { "Happy", "Hungry", "Thirsty", "Tired", "Queasy", "Needs to go" };
        int v[] = { p->happy, p->food, p->drink, p->tired, p->sick, p->wee };
        static const uint8_t cl[] = { K_GREEN, K_YELLOW, K_BLUE, K_PURPLE, K_LIME, K_ORANGE };
        for (int i = 0; i < 6; i++)
            text(x + 10, yy + i * 12, nm[i], INK_), bar(x + 82, yy + 2 + i * 12, 118, v[i], 1000, cl[i]);
        SPRINT(c, "\"%s", thought(p, b, 120));
        char q[130];
        SPRINT(q, "\"%s\"", thought(p, b, 120));
        para(x + 10, yy + 76, w - 20, q, K_RED + 1);
    } else {
        para(x + 62, y + 42, w - 72, doing(p), INK_);
        SPRINT(c, "%s a month", pounds(wage_of[p->what])), text(x + 10, y + 84, c, DIM);
        button(x + 10, y + h - 26, 92, 18, "Pick up", ID_PICK, 0, 0), button(x + 108, y + h - 26, 92, 18, "Goodbye", ID_SACK, 0, p->state == ST_LEAVE ? 2 : 0);
    }
}
static void draw_thing_card(void)
{
    const struct thing *t = &W.thing[G.sel];
    const struct thing_kind *k = &thing_kind[t->kind];
    const struct shop *o = shop_of(G.sel);
    int id = track_here(), y = 32;
    char b[96];
    bool ride = k->group == G_RIDE;
    board_(8, 8, 212, !o ? 92 : ride ? 214 : 124, id >= 0 ? car_name[W.track[id].car % CARS] : k->name, true);
    if (!o) {
        para(18, 32, 190, k->about, DIM);
        SPRINT(b, "Sell it for %s", pounds(k->cost / 2));
        button(18, 76, 192, 18, b, ID_SELL, 0, 0);
        return;
    }
    if (o->shut == 2)
        text(18, y, o->nin ? "Stopped! With people on it!" : "Broken. A fixer is wanted.", RED_), y += 15;
    else if (o->shut)
        text(18, y, "Shut", RED_), y += 15;
    else if (ride && to_cell(gate().x, gate().y)[AT(q_end(t->shop).x, q_end(t->shop).y)] == FAR)
        text(18, y, "Nobody can get to it! Lay a path.", RED_), y += 15;
    else
        SPRINT(b, k->group == G_STALL ? "%d in front of it." : t->kind == T_BENCH ? "%d waiting.  %d on it." : t->kind == T_LOOS || t->kind == T_TENT ? "%d waiting.  %d inside." : "%d waiting.  %d on it.", o->nq + (k->group == G_STALL ? o->nin : 0), o->nin), text(18, y, b, INK_), y += 15;
    if (ride) {
        text(18, y, "Thrill", INK_), bar(70, y + 2, 120, o->thrill, 100, K_RED), SPRINT(b, "%d", o->thrill), text(194, y, b, INK_), y += 13;
        text(18, y, "Queasy", INK_), bar(70, y + 2, 120, o->queasy, 100, K_LIME), SPRINT(b, "%d", o->queasy), text(194, y, b, INK_), y += 13;
        text(18, y, "Condition", INK_), bar(70, y + 2, 120, o->cond, 100, o->cond < 40 ? K_RED : K_GREEN), y += 15;
    }
    if (id >= 0) {
        const struct track *r = &W.track[id];
        SPRINT(b, "%d mph, drop %d.%d, loops %d", r->fast, r->drop / 10, r->drop % 10, r->loops), text(18, y, b, DIM), y += 15;
    } else if (k->tall)
        SPRINT(b, "Must be this tall: %d cm", k->tall), text(18, y, b, DIM), y += 15;
    if (t->kind != T_BENCH && t->kind != T_TENT) {
        int fair = k->price + (o->thrill - k->thrill) * 6;
        text(18, y + 3, "Price", INK_), button(70, y, 20, 17, "-", ID_PRICE, -1, 0), text_mid(90, 50, y + 3, o->price ? pence(o->price) : "free", INK_), button(140, y, 20, 17, "+", ID_PRICE, 1, 0);
        text(166, y + 3, o->price > fair * 3 / 2 ? "Robbery" : o->price > fair * 6 / 5 ? "Dear" : o->price < fair * 3 / 4 ? "Cheap" : "Fair", o->price > fair * 6 / 5 ? RED_ : DIM), y += 22;
        SPRINT(b, "Took %s last month, %s so far", pounds(o->took_was / 100), pounds(o->took / 100)), text(18, y, b, INK_), y += 16;
    } else
        y = para(18, y, 190, k->about, DIM) + 2;
    button(18, y, 92, 18, o->shut == 1 ? "Open it" : "Shut it", ID_SHUT, 0, o->shut == 2 ? 2 : 0);
    SPRINT(b, "Sell: %s", pounds(k->cost / 2 + (id >= 0 ? W.track[id].n * 20 : 0)));
    button(118, y, 92, 18, b, ID_SELL, 0, 0), y += 22;
    if (id >= 0)
        button(18, y, 92, 18, "Change it", ID_EDIT, 0, 0), button(118, y, 92, 18, "Other cars", ID_CAR, 0, 0);
}
static void draw_shelf(void)
{
    static int last;
    char b[64];
    board_(8, 8, 420, 226, "A Roller Coaster", true);
    for (int i = 0; i < (int)ARRAY_SIZE(ready_made); i++) {
        int y = 32 + i * 32, cost = ready_cost(i);
        button(18, y, 180, 28, "", ID_READY, i, W.cash < cost ? 2 : 0);
        text(28, y + 3, ready_made[i].name, INK_), text(28, y + 15, pounds(cost / 100), W.cash < cost ? RED_ : K_GREEN + 1);
        if (over(18, y, 180, 28))
            last = i;
    }
    SPRINT(b, "Build your own, from %s", pounds(thing_kind[T_COASTER].cost));
    button(18, 168, 180, 26, b, ID_OWN, 0, W.cash < thing_kind[T_COASTER].cost * 100 ? 2 : 0);
    para(18, 202, 184, "`25 a piece, `150 for a loop.", DIM);
    rect(208, 30, 1, 196, K_CREAM + 1);
    plate(218, 32, 200, 118, K_GREEN + 2, K_GREEN + 1, K_GREEN + 3);        /* a small drawing of it */
    struct thing t = { T_COASTER, 10, 10, 0, -1, 0 };
    struct joint j = joint_start(&t), e;
    struct spot s[3];
    int px[PIECES + 2], py[PIECES + 2], n = 0, x0 = 9999, x1 = -9999, y0 = 9999, y1 = -9999;
    px[n] = (t.x - t.y) * 8, py[n++] = (t.x + t.y) * 4;
    for (const char *c = ready_made[last].way; ; c++) {
        px[n] = (j.x - j.y) * 8, py[n] = (j.x + j.y) * 4 - j.h * 5, n++;
        if (!*c)
            break;
        piece_cells(j, *c, s, &e), j = e;
    }
    for (int i = 0; i < n; i++)
        x0 = MIN(x0, px[i]), x1 = MAX(x1, px[i]), y0 = MIN(y0, py[i]), y1 = MAX(y1, py[i]);
    int ox = 318 - (x0 + x1) / 2, oy = 91 - (y0 + y1) / 2, at = G.t / 5 % n;
    for (int i = 1; i < n; i++)
        line_(ox + px[i - 1], oy + py[i - 1] + 2, ox + px[i], oy + py[i] + 2, K_GREEN), line_(ox + px[i - 1], oy + py[i - 1], ox + px[i], oy + py[i], rail_col[ready_made[last].car] + 3);
    rect(ox + px[at] - 2, oy + py[at] - 4, 6, 5, K_INK), rect(ox + px[at] - 1, oy + py[at] - 3, 4, 3, K_YELLOW + 4);
    text(218, 158, ready_made[last].name, HEAD), text(218, 171, car_name[ready_made[last].car], DIM);
    para(218, 188, 200, ready_made[last].about, INK_);
}
static void glyph(int k, int x, int y)                          /* what a piece does, in a few strokes; 20 by 16 */
{
    static const int8_t at[12][10] = {                          /* x y pairs; 127 ends it */
        { 2, 10, 18, 10, 127 }, { 2, 13, 18, 6, 127 }, { 4, 14, 16, 2, 127 }, { 2, 6, 18, 13, 127 }, { 4, 2, 16, 14, 127 },
        { 15, 14, 15, 8, 11, 4, 4, 4, 127 }, { 5, 14, 5, 8, 9, 4, 16, 4, 127 }, { 17, 14, 17, 9, 13, 5, 8, 5, 127 }, { 3, 14, 3, 9, 7, 5, 12, 5, 127 }, { 17, 14, 17, 9, 13, 5, 8, 5, 127 }, { 3, 14, 3, 9, 7, 5, 12, 5, 127 }, { 127 } };
    const int8_t *p = at[k];
    for (int i = 2; i < 10 && p[0] != 127 && p[i] != 127; i += 2)
        line_(x + p[i - 2], y + p[i - 1], x + p[i], y + p[i + 1], INK_);
    if (k == 11) {
        for (int i = 0; i < 24; i++)
            rect(x + 10 + cv_wave(i * 32 / 3 & 255) * 6 / 9, y + 8 + cv_wave((i * 32 / 3 + 64) & 255) * 6 / 9, 2, 2, INK_);
        line_(x + 1, y + 14, x + 18, y + 14, INK_);
        return;
    }
    int e = 0;
    while (e < 8 && p[e + 2] != 127)
        e += 2;
    rect(x + p[e] - 1, y + p[e + 1] - 1, 4, 4, RED_);           /* the end of it that goes on */
    if (k >= 7 && k <= 10)
        for (int i = 0; i < 4; i++)                             /* and up, or down */
            rect(x + (k & 1 ? 2 : 15) - i + 1, y + (k < 9 ? 8 + i : 14 - i) - 2, i * 2 + 1, 1, k < 9 ? K_GREEN + 2 : K_BLUE + 2);
}
static void draw_track_card(void)
{
    static const char *const nm[] = { "On", "Up", "Steep up", "Down", "Steep down", "Left", "Right", "Left, up", "Right, up", "Left, down", "Right, down", "A loop" };
    int id = track_here();
    char b[96];
    if (id < 0)
        return;
    const struct track *t = &W.track[id];
    struct joint j = track_end(t);
    board_(8, 8, 196, 226, "Build it, a piece at a time", true);
    int show = -1;
    for (int k = 0; k < 12; k++) {
        int x = 18 + k % 4 * 44, y = 30 + k / 4 * 27, no = t->done ? 9 : piece_may(j, pieces[k]);
        button(x, y, 41, 24, "", ID_PIECE, k, no ? 2 : 0);
        glyph(k, x + 10, y + 4);
        if (over(x, y, 41, 24))
            show = k;
    }
    if (show >= 0) {
        int no = t->done ? 0 : piece_may(j, pieces[show]);
        SPRINT(b, "%s. %s", nm[show], no ? piece_why[no] : pence(piece_cost(pieces[show])));
    } else
        SPRINT(b, t->n ? "%d pieces so far, and %d storeys up." : "It starts at the yellow arrow. Up is a good idea.", t->n, j.h);
    para(18, 114, 178, b, show >= 0 && !t->done && piece_may(j, pieces[show]) ? RED_ : DIM);
    text(18, 142, "The bank has", INK_), text(198 - text_w(pounds(W.cash / 100)), 142, pounds(W.cash / 100), INK_);
    button(18, 160, 84, 19, "Take one off", ID_UNDO, 0, t->n ? 0 : 2), button(110, 160, 84, 19, "Other cars", ID_CAR, 0, 0);
    button(18, 182, 176, 19, "Finish it for me", ID_FINISH, 0, t->done ? 2 : 0);
    button(18, 204, 176, 19, "Give up, and sell it", ID_SELL, 0, 0);
}
static void draw_end(bool won)
{
    char b[96];
    board_(180, 70, 280, won ? 176 : 130, won ? "Three cheers!" : "Oh dear", false);
    if (won) {
        SPRINT(b, "Everybody is talking about %s.", place[W.where].name), text_mid(180, 280, 98, b, HEAD);
        for (int i = 0; i < 3; i++)
            star(272 + i * 38, 118, G.got > i);
        static const char *const why[] = { "All the goals", "Well liked, and then some", "Quickly, too" };
        int q = 30 + W.where * 6, m = W.year * 12 + W.month - 2;
        bool ok[] = { true, W.liked >= place[W.where].liked + 100, m <= q };
        for (int i = 0; i < 3; i++)
            text_mid(180, 280, 142 + i * 13, why[i], ok[i] ? INK_ : K_CREAM + 2);
        button(196, 216, 118, 20, "The next park", ID_PLACES, 0, 0), button(326, 216, 118, 20, "Stay here a while", ID_CLOSE, 0, 0);
    } else {
        para(196, 98, 250, "The bank has taken the rides, the chips and the big goose. There was still somebody in it.", INK_);
        button(196, 170, 118, 20, "Another go", ID_PLACES, 0, 0), button(326, 170, 118, 20, "Back to the title", ID_QUIT, 0, 0);
    }
}
static void draw_play(void)
{
    char b[120];
    draw_world(), draw_ghost(), draw_puffs(), draw_rockets();
    draw_bar(), draw_post();
    switch (G.panel) {
    case PN_RIDES: draw_rides(); break;
    case PN_STALLS: draw_stalls(); break;
    case PN_PATHS: draw_paths(); break;
    case PN_STAFF: draw_staff(); break;
    case PN_BOOKS: draw_books(); break;
    case PN_MENU: draw_menu(); break;
    case PN_FOLK: draw_folk_card(); break;
    case PN_THING: draw_thing_card(); break;
    case PN_TRACK: draw_track_card(); break;
    case PN_SHELF: draw_shelf(); break;
    case PN_WON: draw_end(true); break;
    case PN_LOST: draw_end(false); break;
    }
    b[0] = 0;
    if (G.tool == TL_THING || G.tool == TL_READY)
        SPRINT(b, "%s, %s. X turns it. Esc: never mind.", G.tool == TL_READY ? ready_made[G.kind].name : thing_kind[G.kind].name, pounds(G.tool == TL_READY ? ready_cost(G.kind) / 100 : thing_kind[G.kind].cost));
    else if (G.tool == TL_PATH && G.drag)
        path_sum = path_n = 0, path_line(path_cost_at), SPRINT(b, "%s: %s", G.kind == PA_QUEUE ? "Queue" : "Path", pounds(path_sum / 100));
    else if (G.tool == TL_PATH)
        SPRINT(b, G.kind == PA_QUEUE ? "Press at the door, and drag the queue to the grey path. Esc when that is enough." : "Press and drag to lay a path. Esc when that is enough.");
    else if (G.tool == TL_KNOCK)
        SPRINT(b, "Press, or drag over what you don't want. Esc when that is enough.");
    if (b[0])
        text_out(12, view_h - 18, b, WHITE_);
    if (G.tool == TL_HELD) {
        held_x = G.px, held_y = G.py;
        draw_folk(G.sel);
    }
    if (G.say_t < 0 && !G.tool && !G.panel) {                   /* the tannoy */
        const char *s = tannoy[G.say_i];
        int w = text_w(s) + 34, x = (VW - w) / 2, y = view_h - 24 + MAX(0, (G.say_t < -530 ? -530 - G.say_t : 0)) + MAX(0, 30 + G.say_t);
        plate(x, y, w, 19, K_INK + 2, K_INK + 4, K_INK);
        rect(x + 7, y + 8, 3, 4, K_YELLOW + 3), rect(x + 10, y + 6, 2, 8, K_YELLOW + 3), rect(x + 12, y + 4, 2, 12, K_YELLOW + 4);
        if (G.t / 8 & 1)
            rect(x + 17, y + 6, 1, 8, K_YELLOW + 4);
        text(x + 24, y + 4, s, K_YELLOW + 5);
        draw_bar();
    }
    if (G.note_t) {
        int w = text_w(G.note) + 20, x = G.panel ? VW - w - 8 : (VW - w) / 2, y = G.panel || W.nletter ? view_h - 30 : 10;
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
        blit(P_LOGO, VW / 2, 6 - MIN(150, MAX(0, G.idle - 1100)), -1, false, plain);
        return;
    }
    for (int i = 0; i < VW * VH; i++)
        scr[i] = darker[scr[i]];
    int drop = MIN(0, (G.idle > 40 || prefs.seen_how ? 0 : G.idle * 4 - 160));
    blit(P_LOGO, VW / 2, 14 + drop, -1, false, plain);
    int high = prefs.saved ? 132 : 105;
    shadow_box(242, 164, 164, high), plate(238, 160, 164, high, CREAM_, K_CREAM + 5, K_CREAM + 1), rect(241, 163, 158, high - 6, HEAD), rect(243, 165, 154, high - 10, CREAM_);
    button(252, 174, 136, 22, prefs.saved ? "Carry on" : "New park", prefs.saved ? ID_ON : ID_START, 0, 0);
    button(252, 201, 136, 22, prefs.saved ? "New park" : "How to play", prefs.saved ? ID_START : ID_HOW, 0, 0);
    if (prefs.saved)
        button(252, 228, 136, 22, "How to play", ID_HOW, 0, 0);
    button(252, prefs.saved ? 255 : 228, 136, 22, "Full screen", ID_FULL, 0, 0);
    blit(P_OWNER, VW / 2, VH - 22, -1, false, plain);
    if (G.note_t)
        text_out((VW - text_w(G.note)) / 2, 306, G.note, K_YELLOW + 4);
}
static void dim_world(void)
{
    draw_world();
    for (int i = 0; i < VW * VH; i++)
        scr[i] = darker[darker[scr[i]]];
    spot(0, 0, VW, VH, ID_NOTHING, 0);
}
static void draw_places(void)
{
    static uint8_t small[CELLS];
    static int of = -1;
    char b[100];
    dim_world();
    board_(40, 24, 560, 312, "Which park?", false);
    for (int i = 0; i < PLACES; i++) {
        int y = 48 + i * 35;
        button(52, y, 196, 31, "", ID_PLACE, i, G.place == i);
        text(62, y + 9, place[i].name, INK_);
        for (int k = 0; k < 3; k++)
            if (prefs.stars[i] > k)
                star(184 + k * 20, y + 8, true);
    }
    if (of != G.place) {                                        /* the land is laid out for a moment, to look at */
        static uint8_t g0[CELLS], p0[CELLS];
        memcpy(g0, W.ground, CELLS), memcpy(p0, W.path, CELLS);
        land(place[G.place].land), of = G.place;
        for (int c = 0; c < CELLS; c++)
            small[c] = W.ground[c];
        memcpy(W.ground, g0, CELLS), memcpy(W.path, p0, CELLS);
    }
    const struct place *p = &place[G.place];
    text(264, 50, p->name, HEAD);
    plate(264, 66, 322, 112, K_GREEN + 1, K_GREEN, K_GREEN + 3);
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            static const uint8_t col[] = { K_GREEN + 1, K_GRASS + 3, K_SAND + 3, K_WATER + 2, K_STONE + 2, K_GREEN + 2, K_STONE + 4 };
            int g = small[AT(x, y)];
            if (g != G_OUT)
                rect(425 + (x - y) * 2, 74 + x + y, 4, 2, col[g]);
            if (g == G_TREE)
                rect(426 + (x - y) * 2, 72 + x + y, 2, 2, K_GREEN + 1);
        }
    int y = para(264, 186, 322, p->about, INK_) + 6, at;
    SPRINT(b, "%d people, liked %d%%, and %s in the bank.", p->came, p->liked / 10, pounds(p->bank)), y = para(264, y, 322, b, K_GREEN + 1);
    if (p->ride)
        SPRINT(b, "And a roller coaster with a thrill of %d.", p->ride), y = para(264, y, 322, b, K_GREEN + 1);
    at = y + 4;
    SPRINT(b, "To start with: %s%s%s", pounds(p->cash), p->loan ? ", and a loan of " : "", p->loan ? pounds(p->loan) : ""), text(264, at, b, DIM);
    if (prefs.best[G.place])
        SPRINT(b, "Best: %d months", prefs.best[G.place]), text(264, at + 13, b, DIM);
    button(264, 306, 150, 22, "Open the gate", ID_NEXT, 0, 0), button(486, 306, 100, 22, "Back", ID_BACK, 0, 0);
}
static void draw_how(void)
{
    char b[16];
    dim_world();
    board_(90, 50, 460, 250, how[G.page].head, false);
    para(110, 80, 420, how[G.page].text, INK_);
    SPRINT(b, "%d of %d", G.page + 1, (int)ARRAY_SIZE(how)), text_mid(90, 460, 276, b, DIM);
    int f = G.t / 5;                                            /* somebody to look at */
    for (int i = 0; i < 7 && G.page != 2; i++) {
        struct folk p = { .what = (uint8_t)(MAN + i % 4), .look = (uint8_t)(i * 29 + G.page * 7), .first = (uint8_t)i };
        if (G.page == 3 && i % 2)
            p.what = (uint8_t)(i == 1 ? FIXER : i == 3 ? GOOSEY : SWEEPER);
        blit(crowd_pic(p.what, false, A_WALK + (f + i * 3) % 8), 110 + (i * 62 + G.t / 2) % 420, 258, -1, true, dyed(&p));
    }
    if (G.page == 0)
        blit(ride_pic[T_CUDDIES] + 1 + f % ride_frames[T_CUDDIES], 240, 184, -1, false, plain), blit(P_STALL, 380, 212, -1, false, plain);
    else if (G.page == 1)
        blit(ride_pic[T_COSIES] + 1 + f % ride_frames[T_COSIES], 260, 186, -1, false, plain), blit(P_DECOR + D_BOOTH, 380, 200, -1, false, plain), blit(P_DECOR + D_HAND, 380, 200, -1, false, plain);
    else if (G.page == 2)
        for (int i = 0; i < 9; i++)
            blit(i % 3 ? P_LOOPER + 2 * 32 * 0 + (i / 3 * 2 + 1) * 64 + 16 * (i % 3) + f % 16 : P_CAR + (i / 3 * 2 + 1) * 80 + f % 16 * 5 + 2, 150 + i * 42, 246, -1, false, plain);
    button(104, 270, 90, 20, "Back", G.page ? ID_PAGE : ID_BACK, -1, 0);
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
#undef over
