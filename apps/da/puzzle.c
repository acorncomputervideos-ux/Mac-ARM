/*
 * Puzzle - an Indigo menu item of Ninefold's (original code;
 * docs/DESKTOP.md).
 *
 * Fifteen numbered tiles in a four-by-four tray with one gap. Click a
 * tile in line with the gap and it slides, with any between, into it;
 * the arrow keys push the tile beside the gap in their direction. Put
 * them back in order. Shuffle makes random slides from the solved tray,
 * so every shuffle can be solved.
 */
#include "../da/da.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_PUZZLE = 130 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_SHUFFLE = 1, I_ORDER = 2 };
enum { N = 4, T = 44, PAD = 10, FOOT = 22 };

static const RGBColor tray = { 0x5454, 0x5c5c, 0x6c6c }, tray_edge = { 0x3030, 0x3434, 0x4040 },
                      tile = { 0xf2f2, 0xe8e8, 0xd2d2 }, tile_hi = { 0xffff, 0xfcfc, 0xf2f2 },
                      tile_lo = { 0xb8b8, 0xa8a8, 0x8c8c }, ink = { 0x3a3a, 0x2c2c, 0x2020 },
                      done_ink = { 0x1a1a, 0x7070, 0x3030 }, back = { 0xe6e6, 0xe6e6, 0xe2e2 },
                      text_ink = { 0x3030, 0x3030, 0x3434 };

static bool quit;
static WindowPtr win;
static uint8_t cell[N * N];                     /* 0 is the gap */
static int moves;
static uint32_t seed;

static uint32_t rnd(void)
{
    seed = seed * 1103515245u + 12345u;
    return seed >> 16;
}

static int gap(void)
{
    for (int i = 0; i < N * N; i++)
        if (!cell[i])
            return i;
    return 0;
}

static bool solved(void)
{
    for (int i = 0; i < N * N - 1; i++)
        if (cell[i] != i + 1)
            return false;
    return true;
}

static void cell_rect(int i, Rect *r)
{
    r->left = (int16_t)(PAD + 4 + (i % N) * T);
    r->top = (int16_t)(PAD + 4 + (i / N) * T);
    r->right = (int16_t)(r->left + T);
    r->bottom = (int16_t)(r->top + T);
}

static void draw_tile_at(int v, Rect r)
{
    InsetRect(&r, 1, 1);
    RGBForeColor(&tile_lo);
    PaintRoundRect(&r, 8, 8);
    Rect f = r;
    f.bottom -= 2, f.right -= 2;
    RGBForeColor(&tile_hi);
    PaintRoundRect(&f, 8, 8);
    InsetRect(&f, 2, 2);
    f.left += 1, f.top += 1;
    RGBForeColor(&tile);
    PaintRoundRect(&f, 6, 6);
    char s[4];
    ksnprintf(s, sizeof s, "%d", v);
    RGBForeColor(solved() ? &done_ink : &ink);
    TextFont(3);
    TextSize(18);
    TextFace(1);
    da_centre(s, (r.left + r.right) / 2 - 1, (r.top + r.bottom) / 2 + 6);
    TextFace(0);
}

static void draw_cell(int i)
{
    Rect r;
    cell_rect(i, &r);
    RGBForeColor(&tray);
    PaintRect(&r);
    if (cell[i])
        draw_tile_at(cell[i], r);
}

static void draw_footer(void)
{
    Rect r;
    GetPortRect(&r);
    r.top = r.bottom - FOOT;
    RGBForeColor(&back);
    PaintRect(&r);
    char s[48];
    if (solved() && moves)
        ksnprintf(s, sizeof s, "In order, in %d move%s", moves, moves == 1 ? "" : "s");
    else if (solved())
        ksnprintf(s, sizeof s, "Choose Shuffle to start");
    else
        ksnprintf(s, sizeof s, "%d move%s", moves, moves == 1 ? "" : "s");
    RGBForeColor(&text_ink);
    TextFont(3);
    TextSize(10);
    da_centre(s, (r.left + r.right) / 2, r.bottom - 7);
}

static void draw_all(void)
{
    Rect r;
    GetPortRect(&r);
    RGBForeColor(&back);
    PaintRect(&r);
    Rect t = { PAD, PAD, (int16_t)(PAD + 8 + N * T), (int16_t)(PAD + 8 + N * T) };
    RGBForeColor(&tray);
    PaintRoundRect(&t, 10, 10);
    RGBForeColor(&tray_edge);
    FrameRoundRect(&t, 10, 10);
    for (int i = 0; i < N * N; i++)
        draw_cell(i);
    draw_footer();
}

/* The tile at `from` into the gap beside it, drawn sliding */
static void slide_one(int from, bool animate)
{
    int to = gap();
    if (animate) {
        Rect a, b;
        cell_rect(from, &a);
        cell_rect(to, &b);
        int v = cell[from];
        for (int s = 1; s <= 4; s++) {
            Rect r = a;
            OffsetRect(&r, (int16_t)((b.left - a.left) * s / 4), (int16_t)((b.top - a.top) * s / 4));
            Rect both = a;
            UnionRect(&a, &b, &both);
            RGBForeColor(&tray);
            PaintRect(&both);
            draw_tile_at(v, r);
            uint32_t t = TickCount();
            while (TickCount() == t)
                ;
        }
    }
    cell[to] = cell[from];
    cell[from] = 0;
    if (animate) {
        draw_cell(from);
        draw_cell(to);
    }
}

/* Slide the tiles between the gap and cell i (in its row or column) */
static bool slide_to(int i, bool animate)
{
    int g = gap();
    int gr = g / N, gc = g % N, r = i / N, c = i % N;
    if (i == g || (gr != r && gc != c))
        return false;
    int step = gr == r ? (c > gc ? 1 : -1) : (r > gr ? N : -N);
    bool was = solved();
    while (gap() != i)
        slide_one(gap() + step, animate);
    if (animate) {
        moves++;
        if (solved() != was || solved()) {
            for (int k = 0; k < N * N; k++)    /* the numbers change colour */
                draw_cell(k);
            if (solved())
                SysBeep(1);
        }
        draw_footer();
    }
    return true;
}

static void shuffle(void)
{
    for (int i = 0; i < N * N; i++)
        cell[i] = (uint8_t)((i + 1) % (N * N));
    int last = -1;
    for (int k = 0; k < 400 || solved(); k++) {
        int g = gap(), d = (int)(rnd() % 4);
        int to = d == 0 ? g - N : d == 1 ? g + N : d == 2 ? (g % N ? g - 1 : -1) : (g % N < N - 1 ? g + 1 : -1);
        if (to < 0 || to >= N * N || to == last)
            continue;
        slide_one(to, false);
        last = g;
    }
    moves = 0;
    SetPort(win);
    draw_all();
}

static void do_command(int32_t mc)
{
    int16_t m = (int16_t)(mc >> 16), i = (int16_t)mc;
    switch (m) {
    case M_APPLE:
        if (i == I_ABOUT)
            Alert(ALRT_ABOUT, 0);
        break;
    case M_FILE:
        if (i == I_CLOSE || i == I_QUIT)
            quit = true;
        break;
    case M_PUZZLE:
        if (i == I_SHUFFLE) {
            shuffle();
        } else if (i == I_ORDER) {
            for (int k = 0; k < N * N; k++)
                cell[k] = (uint8_t)((k + 1) % (N * N));
            moves = 0;
            SetPort(win);
            draw_all();
        }
        break;
    }
    HiliteMenu(0);
}

int main(void)
{
    da_start(GetNewMBar(MBAR_ID), &quit);
    seed = TickCount() * 2654435761u;
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    RGBBackColor(&back);
    shuffle();
    ShowWindow(win);
    SelectWindow(win);
    while (!quit) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 30, 0))
            continue;
        WindowPtr w;
        switch (e.what) {
        case mouseDown:
            switch (FindWindow(e.where, &w)) {
            case inMenuBar:
                do_command(MenuSelect(e.where));
                break;
            case inDrag:
                da_drag(w, e.where);
                break;
            case inGoAway:
                if (TrackGoAway(w, e.where))
                    quit = true;
                break;
            case inContent:
                if (w != FrontWindow()) {
                    SelectWindow(w);
                } else {
                    Point p = e.where;
                    SetPort(win);
                    GlobalToLocal(&p);
                    for (int i = 0; i < N * N; i++) {
                        Rect r;
                        cell_rect(i, &r);
                        if (PtInRect(p, &r) && !slide_to(i, true))
                            SysBeep(1);
                    }
                }
                break;
            }
            break;
        case keyDown:
        case autoKey: {
            uint8_t c = (uint8_t)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_command(MenuKey((int16_t)c));
                break;
            }
            /* an arrow pushes the tile on the far side of the gap its way */
            int g = gap(), from = -1;
            if (c == 0x1c && g % N < N - 1)
                from = g + 1;
            else if (c == 0x1d && g % N)
                from = g - 1;
            else if (c == 0x1e && g / N < N - 1)
                from = g + N;
            else if (c == 0x1f && g / N)
                from = g - N;
            SetPort(win);
            if (from >= 0)
                slide_to(from, true);
            break;
        }
        case updateEvt:
            SetPort(win);
            BeginUpdate(win);
            draw_all();
            EndUpdate(win);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    DisposeWindow(win);
    return 0;
}
