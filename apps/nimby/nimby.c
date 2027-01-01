/*
 * Nimby - a town to build, for Ninefold (0.991; original code and pictures;
 * docs/NIMBY.md). The town is city.h, what is seen view.h, its pictures
 * art.py's; this is the pointer, the menus and the files.
 */
#define THIS_GAME TG_NIMBY
#include "apps/common/app.h"
static int cv_wave(int a) { return cv_sin(a); }
#include "apps/nimby/city.h"
#include "apps/nimby/view.h"

enum { M_FILE = 129, M_EDIT, M_TOWN_, M_SPEED, M_MAP, M_VIEW, M_TROUBLE };
enum { F_NEW = 1, F_OPEN, F_SAVE = 4, F_SAVE_AS, F_QUIT = 7 };
enum { S_PUT = 200, S_CLEAR, S_NO, S_NEWS, S_ALARM, S_MEOW, S_WIND, S_FANFARE, S_CLICK, S_COIN };
static bool has_spec, touched, go_to_trouble = true;
static FSSpec spec;
static int saved_month, was_speed = 1, heard;
static uint8_t file[C_FILE + 1];

/* ---- undoing: the whole town as it was, if that was within the year ---- */
enum { STEPS = 8 };
static struct city past[STEPS];
static int npast;
static void remember(void)
{
    if (npast == STEPS)
        memmove(past, past + 1, sizeof *past * (STEPS - 1)), npast--;
    past[npast++] = town;
    touched = true;
}
static bool can_undo(void) { return npast && town.month - past[npast - 1].month <= 12; }
static void hint(const char *s)
{
    ksnprintf(see.hint, sizeof see.hint, "%s", s);
    see.hint_for = 45;
}
static void undo(void)
{
    if (!can_undo())
        return;
    int month = town.month;
    town = past[--npast];
    hint(month != town.month ? "Undone, and the calendar turned back to match." : "Undone.");
}

/* ---- files ---- */
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void set_title(void)
{
    uint8_t t[64];
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(t, "Nimby"));
}
static void look_at(int tx, int ty)
{
    see.x = (tx - ty) * 16, see.y = (tx + ty) * 8 + 8;
}
static int32_t came_with;               /* the people in the town that comes with the game: they are nobody's doing */
static int began;                       /* the month it was opened in */
static void settle(void)                /* the town is another */
{
    npast = 0, touched = false, saved_month = town.month, heard = town.nnews;
    came_with = has_spec ? 0 : town.people, began = town.month;
    see.panel = P_NONE, see.hint_for = 0, see.map = M_TOWN, see.tool = T_LOOK, see.down = 0;
    int sx = 0, sy = 0, n = 0;          /* the middle of what is built */
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            if (town.kind[y][x] >= K_HOME)
                sx += x, sy += y, n++;
    look_at(n ? sx / n : CN / 2, n ? sy / n : CN / 2);
    set_title();
    app_dirty = true;
}
static bool save(bool ask)
{
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        char u[48];
        ksnprintf(u, sizeof u, "%s.nim", town.name[0] ? town.name : "My Town");
        StandardPutFile(nf_pstr(q, "Save this town as:"), nf_pstr(name, u), &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    OSErr e = app_write(&spec, file, c_save(&town, file), app->creator, FOUR_CC('N', 'f', 'N', 'T'));
    if (e) {
        say(e == dskFulErr ? "The disk is full: the town was not saved." : "The town could not be saved there.");
        return false;
    }
    touched = false, saved_month = town.month;
    set_title();
    hint("The town is saved.");
    return true;
}
static bool may_leave(void)
{
    if (see.panel == P_TITLE || (!touched && (!has_spec || town.month - saved_month < 12)))
        return true;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3: return true;
    default: return false;
    }
}
static void open_town(const FSSpec *s)
{
    int16_t ref;
    int32_t n = sizeof file;
    if (!may_leave())
        return;
    if (FSpOpenDF(s, fsRdPerm, &ref) != noErr) {
        say("That town could not be opened.");
        return;
    }
    OSErr e = FSRead(ref, &n, file);
    FSClose(ref);
    if ((e && e != eofErr) || !c_load(&town, file, (int)n)) {
        say("That is not one of Nimby's towns.");
        return;
    }
    spec = *s, has_spec = true;
    settle();
}
static void ask_open(void)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (r.sfGood)
        open_town(&r.sfFile);
}
static uint8_t *resource(OSType type, int32_t *n)
{
    Handle h = GetResource(type, 128);
    if (!h)
        return 0;
    HLock(h);
    *n = GetHandleSize(h);
    return Gn(rd32(h), (uint32_t)*n);
}
static bool sample(void)                /* the town that comes with it */
{
    int32_t n = 0;
    const uint8_t *b = resource(FOUR_CC('N', 'f', 'C', 't'), &n);
    has_spec = false;
    return b && c_load(&town, b, (int)n);
}

/* ---- panels ---- */
static int back_to;                     /* the panel before this one */
static void show(int panel)
{
    see.panel = see.panel == panel ? P_NONE : panel;
    see.down = 0, nplan = 0;
}
static void another(void)
{
    static const char *const first[] = { "Little", "Great", "Upper", "Nether", "Market", "Much", "Old", "North", "Long", "Chipping" };
    static const char *const last[] = { "Wadding", "Piddle", "Marmalade", "Biscuit", "Dithering", "Sprocket", "Fumble", "Puddle", "Crumpet", "Teasel", "Wobble", "Pixel" };
    see.seed = see.seed * 1103515245u + 12345u + TickCount();
    c_new(&plan_land, see.seed, see.land, see.hard);
    unsigned a = see.seed >> 9, b = see.seed >> 17;
    ksnprintf(see.name, sizeof see.name, "%s %s", first[a % ARRAY_SIZE(first)], last[b % ARRAY_SIZE(last)]);
}
static void ask_new(void)
{
    if (see.panel == P_NEW)
        return;
    back_to = see.panel == P_TITLE ? P_TITLE : P_NONE;
    see.panel = P_NEW, see.hard = 0, nplan = 0;
    another();
}
static void begin(void)
{
    c_new(&town, see.seed, see.land, see.hard);
    memcpy(town.name, see.name, sizeof town.name);
    has_spec = false;
    settle();
    see.speed = 1;
    see.tool = T_ROAD;
    app_sound(S_FANFARE);
}
static void close_panel(void)
{
    see.panel = see.panel == P_NEW ? back_to : P_NONE;
}

/* ---- the plan: what the tool would do where it is ---- */
static int from_x, from_y, drag_x, drag_y, moved;
static enum { NOTHING, PRESSING, PANNING, PLANNING } doing;
static void plan_it(void)
{
    int kind = c_tools[see.tool].kind, why = W_OK, first = W_OK, good = 0, x0 = see.hx, y0 = see.hy, x1 = see.hx, y1 = see.hy;
    nplan = plan_cost = 0, plan_bad = false;
    if (see.tool == T_LOOK || see.hx < 0 || see.panel)
        return;
    bool line = see.tool == T_ROAD || see.tool == T_WIRE, area = see.tool == T_CLEAR || (see.tool >= T_HOME && see.tool <= T_PARK);
    if (doing == PLANNING && (line || area))
        x0 = from_x, y0 = from_y;
    if (line) {                         /* the long way first, then the short */
        int dx = x1 > x0 ? 1 : -1, dy = y1 > y0 ? 1 : -1;
        bool along = ABS(x1 - x0) >= ABS(y1 - y0);
        plan[nplan++] = (uint16_t)(y0 * CN + x0);
        for (int leg = 0; leg < 2; leg++, along = !along)
            while (along ? x0 != x1 : y0 != y1) {
                along ? (x0 += dx) : (y0 += dy);
                plan[nplan++] = (uint16_t)(y0 * CN + x0);
            }
    } else if (area) {
        for (int y = MIN(y0, y1); y <= MAX(y0, y1); y++)
            for (int x = MIN(x0, x1); x <= MAX(x0, x1); x++)
                plan[nplan++] = (uint16_t)(y * CN + x);
    } else {
        int half = (c_size(kind, 0) - 1) / 2;
        x1 = MAX(x1 - half, 0), y1 = MAX(y1 - half, 0);
        plan[nplan++] = (uint16_t)(y1 * CN + x1);
    }
    for (int i = 0; i < nplan; i++) {
        plan_cost += c_price(&town, see.tool, plan[i] % CN, plan[i] / CN, &why);
        if (why)
            first = first ? first : why;
        else
            good++;
    }
    plan_bad = !good || plan_cost > town.money;
    (void)first;
}
static void do_plan(void)
{
    static struct city before;
    int done = 0, why = W_OK;
    int32_t money = town.money;
    before = town;
    for (int i = 0; i < nplan; i++) {
        int w = c_build(&town, see.tool, plan[i] % CN, plan[i] / CN);
        done += !w;
        if (w && (!why || w == W_MONEY))
            why = w;
        if (w == W_MONEY)
            break;
    }
    if (town.money != money || (done && (see.tool == T_HALL || see.tool == T_STATUE))) {
        struct city now = town;
        town = before, remember(), town = now;
        c_roads(&town), c_electricity(&town);
        app_sound(see.tool == T_CLEAR ? S_CLEAR : S_PUT);
        if (see.tool == T_STATUE)
            app_sound(S_MEOW);
    }
    if (why == W_MONEY || (!done && why)) {
        hint(c_why[why]);
        app_sound(S_NO);
    }
}

/* ---- the pointer ---- */
static void hover(int x, int y)
{
    see.hx = see.hy = -1;
    if (x < VX || y < VY || x >= VX + VW || y >= VY + VH || see.panel == P_TITLE || (see.panel && hit(x, y)))
        return;
    int tx, ty;
    square_at(x, y, &tx, &ty);
    if (doing == PLANNING)              /* it stays on the map */
        tx = MIN(MAX(tx, 0), CN - 1), ty = MIN(MAX(ty, 0), CN - 1);
    if (c_in(tx, ty))
        see.hx = tx, see.hy = ty;
}
static void keep_near(void)             /* the town in sight */
{
    see.x = MIN(MAX(see.x, -CN * 16 + 60), CN * 16 - 60);
    see.y = MIN(MAX(see.y, 40), CN * 16 - 40);
}
static void slide(int id, int x)        /* the sliders and the little map follow the pointer */
{
    for (int i = 0; i < nhot; i++) {
        if (hot[i].id != id)
            continue;
        int v = MIN(MAX((x - hot[i].x - 4) * 100 / (hot[i].w - 8), 0), 100);
        if (id == U_TAX)
            town.tax = (uint8_t)((v * 20 + 50) / 100);
        else
            town.funds[id - U_FUND] = (uint8_t)((v + 2) / 5 * 5);
        c_count(&town);
        touched = true;
    }
}
static void to_mini(int x, int y)
{
    for (int i = 0; i < nhot; i++)
        if (hot[i].id == U_MINI)
            look_at(MIN(MAX(x - hot[i].x, 0), CN - 1), MIN(MAX(y - hot[i].y, 0), CN - 1)), keep_near();
}
static bool sliding(int id) { return id == U_TAX || (id >= U_FUND && id < U_FUND + 4); }
static void press_at(int id)
{
    if (id >= U_TOOL && id < U_TOOL + TOOLS) {
        int t = id - U_TOOL;
        if (c_unlocked(&town, t))
            see.tool = t, app_sound(S_CLICK);
        else
            hint(t == T_HALL ? "A town hall is a gift for a town of 2,000." : "Something is promised to a town of 8,000."), app_sound(S_NO);
        return;
    }
    if (id == U_NONE || id == U_PANEL || id == U_MINI)
        return;
    app_sound(S_CLICK);
    if (id >= U_SPEED && id < U_SPEED + 4)
        see.speed = id - U_SPEED;
    else if (id >= U_LAND && id < U_LAND + LANDS)
        see.land = id - U_LAND, c_new(&plan_land, see.seed, see.land, see.hard);
    else if (id >= U_HARD && id < U_HARD + 3)
        see.hard = id - U_HARD;
    else if (id == U_MAP)
        see.map = (see.map + 1) % MAPS;
    else if (id == U_NEWS) {
        if (town.news[0] && town.news_x[0] >= 0)
            look_at(town.news_x[0], town.news_y[0]), keep_near();
    } else if (id == U_CLOSE)
        close_panel();
    else if (id == U_BUDGET || id == U_GRAPHS || id == U_PEOPLE)
        show(id == U_BUDGET ? P_BUDGET : id == U_GRAPHS ? P_GRAPHS : P_PEOPLE);
    else if (id == U_START)
        begin();
    else if (id == U_ANOTHER)
        another();
    else if (id == U_LOAN)
        remember(), c_borrow(&town), app_sound(S_COIN);
    else if (id == U_T_NEW)
        ask_new();
    else if (id == U_T_SAMPLE)
        settle();
    else if (id == U_T_OPEN)
        ask_open();
}
static void press(int x, int y, int clicks, int mods)
{
    x /= 2, y /= 2;
    (void)clicks, (void)mods;
    int id = hit(x, y);
    app_dirty = true, moved = 0, drag_x = x, drag_y = y;
    hover(x, y);
    if (id) {
        see.down = id, doing = PRESSING;
        if (sliding(id))
            slide(id, x);
        else if (id == U_MINI)
            to_mini(x, y);
        return;
    }
    if (see.panel && see.panel != P_LOOK)
        return;
    see.panel = P_NONE;
    if (see.tool == T_LOOK || (mods & optionKey)) {
        doing = PANNING;
    } else if (see.hx >= 0) {
        doing = PLANNING, from_x = see.hx, from_y = see.hy;
        plan_it();
    }
}
static void drag(int x, int y)
{
    x /= 2, y /= 2;
    app_dirty = true;
    if (doing == PRESSING) {
        if (sliding(see.down))
            slide(see.down, x);
        else if (see.down == U_MINI)
            to_mini(x, y);
        return;
    }
    if (doing == PANNING) {
        moved += ABS(x - drag_x) + ABS(y - drag_y);
        see.x -= x - drag_x, see.y -= y - drag_y;
        keep_near();
    }
    drag_x = x, drag_y = y;
    hover(x, y);
    if (doing == PLANNING)
        plan_it();
}
static void release(int x, int y)
{
    x /= 2, y /= 2;
    app_dirty = true;
    int was = doing, id = see.down;
    hover(x, y);
    if (was == PLANNING && see.hx >= 0)
        plan_it(), do_plan();
    doing = NOTHING, see.down = 0, nplan = 0;
    if (was == PRESSING && !sliding(id) && hit(x, y) == id)
        press_at(id);
    else if (was == PANNING && moved < 4 && see.tool == T_LOOK) {
        int tx, ty;
        seen_at(&town, x, y, &tx, &ty);
        if (c_in(tx, ty))
            see.look_x = tx, see.look_y = ty, see.panel = P_LOOK;
    }
}

/* ---- menus and keys ---- */
static void menus(void)
{
    bool playing = see.panel != P_TITLE && see.panel != P_NEW;
#define ABLE(m, i, yes) ((yes) ? EnableItem(m, i) : DisableItem(m, i))
    MenuHandle f = GetMenuHandle(M_FILE), t = GetMenuHandle(M_TOWN_), s = GetMenuHandle(M_SPEED), m = GetMenuHandle(M_MAP), v = GetMenuHandle(M_VIEW), d = GetMenuHandle(M_TROUBLE);
    ABLE(f, F_SAVE, playing), ABLE(f, F_SAVE_AS, playing);
    ABLE(GetMenuHandle(M_EDIT), 1, playing && can_undo());
    for (int i = 1; i <= 3; i++)
        ABLE(t, (int16_t)i, playing), ABLE(d, (int16_t)i, playing);
    ABLE(t, 5, playing && town.loan <= 0);
    for (int i = 0; i < 4; i++)
        CheckItem(s, (int16_t)(i + 1), see.speed == i);
    for (int i = 0; i < MAPS; i++)
        CheckItem(m, (int16_t)(i + (i > 0) + 1), see.map == i);
    CheckItem(v, 1, see.night), CheckItem(v, 2, see.seasons), CheckItem(v, 4, go_to_trouble);
}
static void command(int menu, int item)
{
    app_dirty = true;
    bool playing = see.panel != P_TITLE && see.panel != P_NEW;
    if (menu == M_FILE) {
        if (item == F_NEW && may_leave())
            ask_new();
        else if (item == F_OPEN)
            ask_open();
        else if ((item == F_SAVE || item == F_SAVE_AS) && playing)
            save(item == F_SAVE_AS);
        else if (item == F_QUIT)
            app_quit = true;
    } else if (menu == M_EDIT) {
        undo();
    } else if (menu == M_TOWN_ && playing) {
        if (item <= 3)
            show(item == 1 ? P_BUDGET : item == 2 ? P_PEOPLE : P_GRAPHS);
        else if (town.loan <= 0)
            press_at(U_LOAN);
    } else if (menu == M_SPEED) {
        see.speed = item - 1;
    } else if (menu == M_MAP) {
        see.map = item == 1 ? 0 : item - 2;
    } else if (menu == M_VIEW) {
        if (item == 1)
            see.night = !see.night;
        else if (item == 2)
            see.seasons = !see.seasons;
        else
            go_to_trouble = !go_to_trouble;
    } else if (menu == M_TROUBLE && playing) {
        see.panel = P_NONE;
        see.speed = see.speed ? see.speed : 1;
        remember();
        if (item == 1)
            c_set_fire(&town);
        else
            c_let_loose(&town, item - 1);
    }
}
static void key(int ch, int vk, int mods)
{
    (void)vk;
    app_dirty = true;
    if (see.panel == P_NEW) {           /* the town's name */
        int n = (int)strlen(see.name);
        if (ch == 13 || ch == 3)
            begin();
        else if (ch == 27)
            close_panel();
        else if (ch == 8 && n)
            see.name[n - 1] = 0;
        else if (ch >= 32 && ch < 126 && n < (int)sizeof see.name - 2)
            see.name[n] = (char)ch, see.name[n + 1] = 0;
        return;
    }
    if (see.panel == P_TITLE) {
        if (ch == 13 || ch == 3)
            settle();
        return;
    }
    int step = mods & shiftKey ? 96 : 32;
    if (ch == 27 && doing == PLANNING)
        doing = NOTHING, nplan = 0;
    else if (ch == 27 || ((ch == 13 || ch == 3) && see.panel)) {
        if (see.panel)
            close_panel();
        else
            see.tool = T_LOOK;
    } else if (ch == 0x1c || ch == 0x1d)
        see.x += ch == 0x1c ? -step : step, keep_near();
    else if (ch == 0x1e || ch == 0x1f)
        see.y += ch == 0x1e ? -step : step, keep_near();
    else if (ch == ' ') {
        if (see.speed)
            was_speed = see.speed, see.speed = 0;
        else
            see.speed = was_speed;
    } else if (ch >= '1' && ch <= '3')
        see.speed = ch - '0';
    else if (ch == 9)
        see.map = (see.map + (mods & shiftKey ? MAPS - 1 : 1)) % MAPS;
    else {
        static const char keys[TOOLS + 1] = "lxrphswgofecbuta";
        for (int i = 0; i < TOOLS; i++)
            if ((ch | 32) == keys[i])
                press_at(U_TOOL + i);
    }
}

/* ---- the clock ---- */
static void prizes(void)
{
    static const int32_t of[3] = { 1000, 10000, 50000 };
    for (int i = 0; i < 3; i++)
        trophy_if(came_with < of[i] && town.people >= of[i], i);
    trophy_if(town.people > came_with && town.people >= 10000 && !town.dark, 3);
}
static void tick(void)
{
    static int slow;
    see.frame++;
    see.hint_for -= see.hint_for > 0;
    app_dirty = true;
    Point p;
    SetPort(app_win);
    GetMouse(&p);
    if (doing == NOTHING) {
        hover(p.h >= 0 && p.v >= 0 ? p.h / 2 : -1, p.v >= 0 ? p.v / 2 : -1);
        plan_it();
    }
    bool run = see.speed && (see.panel == P_NONE || see.panel == P_LOOK || see.panel == P_PEOPLE || see.panel == P_GRAPHS || see.panel == P_TITLE) && doing != PLANNING;
    if (!run)
        return;
    int steps = see.panel == P_TITLE ? 0 : see.speed == 1 ? ++slow % 3 == 0 : see.speed == 2 ? 1 : 4;
    int year = town.month / 12;
    for (int i = 0; i < steps; i++)
        c_step(&town);
    if (see.frame % 3)
        c_act(&town);
    if (see.frame % 3 && town.act.kind == 2 && town.act.pose == CAT_LAND && town.act.left == 5)
        app_sound(S_CLEAR);
    if (steps)
        prizes();
    if (town.month / 12 != year && c_year(&town) > 0)
        app_sound(S_COIN);
    if (town.nnews != heard) {
        heard = town.nnews, see.news_at = see.frame;
        int n = town.news[0];
        app_sound(n == N_FIRE ? S_ALARM : n == N_CAT ? S_MEOW : n == N_TWISTER ? S_WIND : n >= N_VILLAGE && n <= N_STATUE ? S_FANFARE : S_NEWS);
        if (go_to_trouble && (n == N_FIRE || n == N_CAT || n == N_TWISTER) && doing == NOTHING)
            look_at(town.news_x[0], town.news_y[0]), keep_near();
    }
}
static void draw(void)                  /* each dot two across and two down */
{
    draw_all();
    static uint32_t col[128];
    for (int i = 0; i < 128; i++)
        col[i] = __builtin_bswap32(pal[i]);
    for (int y = 0; y < SH_; y++) {
        uint32_t *d = cv_px + y * 2 * cv->w;
        for (int x = 0; x < SW_; x++)
            d[2 * x] = d[2 * x + 1] = col[scr[y][x] & 127];
        memcpy(d + cv->w, d, (size_t)cv->w * 4);
    }
}
static void start(void)
{
    int32_t n = 0;
    const uint8_t *b = resource(FOUR_CC('N', 'f', 'A', 'r'), &n);
    if (!b || !v_start(b)) {
        SysBeep(10);
        app_quit = true;
        return;
    }
    see.seed = TickCount() * 2654435761u | 1;
    if (!sample())
        c_new(&town, see.seed, 0, 0);
    settle();
    see.panel = P_TITLE;
}
static bool closing(void)
{
    if (!may_leave())
        return false;
    if (town.people > came_with && town.month != began)
        best_score(town.people);
    return true;
}

int main(void)
{
    static struct app a = { "Nimby", FOUR_CC('N', 'f', 'N', 'i'), SW_ * 2, SH_ * 2, 4, false, start, tick, draw, press, drag, release, key, menus, command, open_town, closing };
    return app_run(&a);
}
