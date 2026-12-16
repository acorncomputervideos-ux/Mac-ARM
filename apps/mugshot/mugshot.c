/*
 * Mugshot - a native Ninefold application (original code; docs/NATIVE.md).
 *
 * Put a face together from parts, the way the face-kit programs of the
 * black-and-white Mac years did: a head, a haircut (crew cut, quiff,
 * afro, mullet, beehive...), brows, eyes, a nose, a mouth, a moustache
 * (pencil, handlebar, walrus...), a beard, glasses, a hat and clothes,
 * on a police height chart with a case-number board. Every part is drawn
 * here with QuickDraw (shapes, arcs, polygons and 8x8 patterns); there
 * are no pictures from anywhere else.
 *
 * Each window is one face. The panel on the right picks a part: click its
 * name, then the arrows to go through its styles; Up and Down move it.
 * The keyboard does the same: up and down arrows choose the part, left
 * and right its style, and with Shift up and down move it. Random makes a
 * face; faces are saved as small Mugshot documents.
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, ALRT_SAVE = 129, ALRT_ERR = 130 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_FACE = 131 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_OPEN = 2, I_CLOSE = 4, I_SAVE = 5, I_SAVE_AS = 6, I_QUIT = 8 };
enum { I_CLEAR = 3 };
enum { I_RANDOM = 1, I_NEW_CASE = 2, I_UP = 4, I_DOWN = 5, I_CENTRE = 6 };

#define CREATOR FOUR_CC('N', 'f', 'M', 'g')
#define DOCTYPE FOUR_CC('M', 'U', 'G', 'S')

/* ---- the parts ---- */
enum { C_HEAD, C_HAIR, C_EARS, C_BROWS, C_EYES, C_NOSE, C_MOUTH, C_TACHE, C_BEARD, C_GLASSES, C_HAT,
       C_CLOTHES, NCAT };

static const char *const cat_names[NCAT] = {
    "Head", "Hair", "Ears", "Brows", "Eyes", "Nose", "Mouth", "Moustache", "Beard", "Extras", "Hat", "Clothes",
};
static const char *const head_names[] = { "Oval", "Round", "Long", "Square", "Lantern" };
static const char *const hair_names[] = {
    "Bald", "Crew cut", "Side parting", "Bowl cut", "Quiff", "Afro", "Mullet", "Beehive", "Flat top",
    "Long", "Perm", "Receding",
};
static const char *const ear_names[] = { "Normal", "Big", "Small", "Sticking out" };
static const char *const brow_names[] = { "Normal", "Arched", "Bushy", "Thin", "Monobrow", "Stern", "Raised" };
static const char *const eye_names[] = { "Normal", "Wide", "Narrow", "Sleepy", "Squint", "Beady", "Baggy" };
static const char *const nose_names[] = { "Button", "Straight", "Hooked", "Broad", "Pointed", "Bulbous" };
static const char *const mouth_names[] = { "Straight", "Smile", "Frown", "Grin", "Smirk", "Open", "Thin", "Full" };
static const char *const tache_names[] = { "None", "Pencil", "Handlebar", "Walrus", "Horseshoe", "Chevron", "Droopy" };
static const char *const beard_names[] = { "None", "Stubble", "Goatee", "Full", "Mutton chops", "Chin strap",
                                           "Sideburns" };
static const char *const glasses_names[] = { "None", "Round specs", "Horn-rims", "Aviators", "Shades", "Monocle",
                                             "Eyepatch", "Scar", "Mole" };
static const char *const hat_names[] = { "None", "Trilby", "Flat cap", "Beanie", "Bowler", "Headband" };
static const char *const clothes_names[] = { "Suit and tie", "Polo neck", "T-shirt", "Wide collar", "Leather" };

static const char *const *const style_names[NCAT] = {
    head_names, hair_names, ear_names, brow_names, eye_names, nose_names, mouth_names, tache_names, beard_names,
    glasses_names, hat_names, clothes_names,
};
#define N(a) (int)(sizeof(a) / sizeof(a[0]))
static const int nstyles[NCAT] = {
    N(head_names), N(hair_names), N(ear_names), N(brow_names), N(eye_names), N(nose_names), N(mouth_names),
    N(tache_names), N(beard_names), N(glasses_names), N(hat_names), N(clothes_names),
};
enum { MOVE_MAX = 14 };

/* ---- a face and its window ---- */
struct mug {
    WindowPtr w;
    uint8_t style[NCAT];
    int8_t dy[NCAT];
    int sel;                        /* the part the panel has chosen */
    uint16_t case_no;
    bool has_file, changed;
    FSSpec spec;
};
enum { MAX_MUGS = 8 };
static struct mug mugs[MAX_MUGS];
static bool quitting;
static int untitled = 1;

static struct mug *mug_of(WindowPtr w)
{
    for (int i = 0; i < MAX_MUGS; i++)
        if (w && mugs[i].w == w)
            return &mugs[i];
    return NULL;
}

/* ---- the window's layout ---- */
static const Rect canvas = { 14, 14, 418, 294 };         /* the photograph */
enum { OX = 154, OY = 182 };                               /* the middle of the head */
enum { PANEL_L = 312, PANEL_R = 628, ROW_TOP = 40, ROW_H = 26 };
enum { ARROW_L = 452, NAME_L = 474, NAME_R = 592, ARROW_R = 596, ARROW_W = 22 };
static const Rect b_up = { 364, 312, 386, 382 }, b_down = { 364, 388, 386, 458 },
                  b_random = { 364, 474, 386, 552 }, b_case = { 364, 558, 386, 628 };

static Rect row_rect(int i)
{
    Rect r = { (int16_t)(ROW_TOP + i * ROW_H), PANEL_L, (int16_t)(ROW_TOP + i * ROW_H + ROW_H - 2), PANEL_R };
    return r;
}

/* ---- drawing helpers: coordinates from the middle of the head, moved
 * down by the part's own offset ---- */
static int dy_now;
/* the five standard patterns (QuickDraw's are not in the native SDK) */
static const Pattern pat_white = { { 0, 0, 0, 0, 0, 0, 0, 0 } };
static const Pattern pat_black = { { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } };
static const Pattern pat_gray = { { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 } };
static const Pattern pat_ltgray = { { 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22 } };
static const Pattern pat_dkgray = { { 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD } };
#define qdWhite pat_white
#define qdBlack pat_black
#define qdGray pat_gray
#define qdLtGray pat_ltgray
#define qdDkGray pat_dkgray
static const Pattern pat_curly = { { 0x66, 0x99, 0x99, 0x66, 0x66, 0x99, 0x99, 0x66 } };
static const Pattern pat_strands = { { 0x92, 0x49, 0x24, 0x92, 0x49, 0x24, 0x92, 0x49 } };
static const Pattern pat_stubble = { { 0x00, 0x44, 0x00, 0x11, 0x00, 0x44, 0x00, 0x11 } };
static const Pattern pat_tweed = { { 0xAA, 0x55, 0xAA, 0x55, 0x88, 0x22, 0x88, 0x22 } };
static const Pattern pat_stripes = { { 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } };
static const Pattern pat_check = { { 0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F } };

static Rect R(int l, int t, int r, int b)
{
    Rect x = { (int16_t)(OY + dy_now + t), (int16_t)(OX + l), (int16_t)(OY + dy_now + b), (int16_t)(OX + r) };
    return x;
}
static void mv(int x, int y) { MoveTo((int16_t)(OX + x), (int16_t)(OY + dy_now + y)); }
static void ln(int x, int y) { LineTo((int16_t)(OX + x), (int16_t)(OY + dy_now + y)); }
static void seg(int x0, int y0, int x1, int y1) { mv(x0, y0); ln(x1, y1); }
static void pen(int n) { PenSize((int16_t)n, (int16_t)n); }

/* a shape filled white (or with a pattern) and outlined */
static void oval(int l, int t, int r, int b, const Pattern *fill, int outline)
{
    Rect x = R(l, t, r, b);
    if (fill)
        FillOval(&x, fill);
    else
        EraseOval(&x);
    if (outline) {
        pen(outline);
        FrameOval(&x);
    }
}
static void rrect(int l, int t, int r, int b, int rad, const Pattern *fill, int outline)
{
    Rect x = R(l, t, r, b);
    if (fill)
        FillRoundRect(&x, (int16_t)rad, (int16_t)rad, fill);
    else
        EraseRoundRect(&x, (int16_t)rad, (int16_t)rad);
    if (outline) {
        pen(outline);
        FrameRoundRect(&x, (int16_t)rad, (int16_t)rad);
    }
}
static void arc(int l, int t, int r, int b, int start, int len, int width)
{
    Rect x = R(l, t, r, b);
    pen(width);
    FrameArc(&x, (int16_t)start, (int16_t)len);
}
/* a polygon through n points (x, y pairs), filled and outlined */
static void poly(const int *xy, int n, const Pattern *fill, int outline)
{
    PolyHandle p = OpenPoly();
    mv(xy[0], xy[1]);
    for (int i = 1; i < n; i++)
        ln(xy[2 * i], xy[2 * i + 1]);
    ln(xy[0], xy[1]);
    ClosePoly();
    if (!p)
        return;
    if (fill)
        FillPoly(p, fill);
    else
        ErasePoly(p);
    if (outline) {
        pen(outline);
        FramePoly(p);
    }
    KillPoly(p);
}
/* the same, mirrored about the middle of the face */
static void poly2(const int *xy, int n, const Pattern *fill, int outline)
{
    int m[32];
    for (int i = 0; i < n && i < 16; i++) {
        m[2 * i] = -xy[2 * i];
        m[2 * i + 1] = xy[2 * i + 1];
    }
    poly(xy, n, fill, outline);
    poly(m, n, fill, outline);
}

/* drawing only above (or below) a line, inside the photograph */
static void clip_y(int top, int bottom)
{
    Rect c = canvas;
    if (OY + dy_now + top > c.top)
        c.top = (int16_t)(OY + dy_now + top);
    if (OY + dy_now + bottom < c.bottom)
        c.bottom = (int16_t)(OY + dy_now + bottom);
    if (c.bottom < c.top)
        c.bottom = c.top;
    ClipRect(&c);
}
static void clip_all(void) { ClipRect(&canvas); }

/* ---- the head: its shape and size, which the hair, ears and beard follow ---- */
struct headshape { int hw, top, bot, rad; };    /* rad 0: an oval */
static const struct headshape heads[] = {
    { 56, -76, 76, 0 }, { 64, -68, 70, 0 }, { 50, -84, 80, 0 }, { 58, -74, 76, 60 }, { 62, -70, 78, 34 },
};
static const struct headshape *H;

static void head_shape(int grow, const Pattern *fill, int outline)
{
    if (H->rad)
        rrect(-H->hw - grow, H->top - grow, H->hw + grow, H->bot + grow, H->rad + grow, fill, outline);
    else
        oval(-H->hw - grow, H->top - grow, H->hw + grow, H->bot + grow, fill, outline);
}
static void head_frame(void)
{
    Rect x = R(-H->hw, H->top, H->hw, H->bot);
    pen(2);
    if (H->rad)
        FrameRoundRect(&x, (int16_t)H->rad, (int16_t)H->rad);
    else
        FrameOval(&x);
}

/* hair over the top of the head down to `line` (from the middle), its
 * edge across the forehead curved; grow: how far it stands off the head */
static void cap(const Pattern *p, int grow, int line, bool curve)
{
    clip_y(-200, line + (curve ? 26 : 0));
    head_shape(grow, p, 2);
    clip_all();
    if (curve) {
        int w = H->hw - 12;
        Rect f = R(-w, line, w, line + 110);
        clip_y(-200, line + 26);                    /* only where the cap was */
        EraseOval(&f);
        pen(2);
        FrameArc(&f, -64, 128);
        clip_all();
    } else {
        pen(2);
        seg(-H->hw - grow + 4, line, H->hw + grow - 4, line);
    }
}

/* positions round the top of an ellipse, every 15 degrees from -90 to 90:
 * sin and cos times 100 */
static const int16_t sin15[] = { -100, -97, -87, -71, -50, -26, 0, 26, 50, 71, 87, 97, 100 };
static const int16_t cos15[] = { 0, 26, 50, 71, 87, 97, 100, 97, 87, 71, 50, 26, 0 };

static void hair_back(int s)
{
    int hw = H->hw, top = H->top;
    switch (s) {
    case 5:                                             /* afro: a cloud round the head */
        oval(-hw - 34, top - 40, hw + 34, 40, &pat_curly, 2);
        break;
    case 6:                                             /* mullet: business at the front... */
        rrect(-hw - 6, -20, hw + 6, 118, 30, &pat_strands, 2);
        break;
    case 7:                                             /* beehive: piled up high */
        oval(-hw + 2, top - 92, hw - 2, top + 30, &pat_strands, 2);
        arc(-hw + 14, top - 80, hw - 14, top + 10, -60, 120, 1);
        arc(-hw + 24, top - 66, hw - 24, top + 4, -50, 100, 1);
        break;
    case 9:                                             /* long, hippie-straight */
        rrect(-hw - 16, top - 4, hw + 16, 128, 36, &pat_strands, 2);
        break;
    }
}

static void hair_front(int s)
{
    int hw = H->hw, top = H->top;
    switch (s) {
    case 0:                                             /* bald: a shine */
        arc(-26, top + 8, 10, top + 40, -70, 50, 1);
        break;
    case 1:
        cap(&qdDkGray, 3, top + 26, true);
        break;
    case 2: {                                           /* a side parting and a sweep across */
        cap(&qdBlack, 5, top + 30, true);
        int sweep[] = { -hw + 6, top + 20, -14, top + 6, hw - 4, top + 26, hw - 10, top + 44, 10, top + 30 };
        poly(sweep, 5, &qdBlack, 1);
        PenPat(&qdWhite);
        seg(-24, top + 4, -14, top + 26);
        PenPat(&qdBlack);
        break;
    }
    case 3:                                             /* a pudding basin, cut straight */
        cap(&qdBlack, 6, top + 48, false);
        clip_y(-200, -4);
        rrect(-hw - 6, top + 30, -hw + 12, -4, 6, &qdBlack, 0);
        rrect(hw - 12, top + 30, hw + 6, -4, 6, &qdBlack, 0);
        clip_all();
        PenPat(&qdWhite);
        for (int x = -hw + 4; x < hw - 4; x += 9)
            seg(x, top + 40, x + 3, top + 47);
        PenPat(&qdBlack);
        break;
    case 4:                                             /* quiff: a roll at the front, Brylcreemed */
        cap(&qdBlack, 3, top + 26, true);
        oval(-hw + 4, top - 38, hw - 6, top + 20, &qdBlack, 2);
        PenPat(&qdWhite);
        arc(-hw + 18, top - 28, hw - 20, top + 12, -70, 90, 2);
        arc(-hw + 30, top - 18, hw - 34, top + 8, -60, 70, 1);
        PenPat(&qdBlack);
        break;
    case 5:                                             /* afro: the front of the cloud */
        cap(&pat_curly, 4, top + 22, true);
        break;
    case 6:
        cap(&pat_strands, 3, top + 24, true);
        break;
    case 7:
        cap(&pat_strands, 3, top + 24, true);
        break;
    case 8:                                             /* flat top: square on top */
        rrect(-hw + 2, top - 30, hw - 2, top + 16, 6, &qdDkGray, 2);
        cap(&qdDkGray, 2, top + 22, false);
        break;
    case 9: {                                           /* long: parted in the middle */
        cap(&pat_strands, 4, top + 30, true);
        pen(2);
        PenPat(&qdWhite);
        seg(0, top - 2, 0, top + 20);
        PenPat(&qdBlack);
        break;
    }
    case 10:                                            /* perm: curls all round */
        cap(&qdDkGray, 6, top + 26, true);
        for (int i = 0; i < 13; i++) {
            int x = sin15[i] * (hw + 6) / 100, y = -cos15[i] * (-top + 2) / 100 + (cos15[i] < 50 ? 10 : 0);
            oval(x - 9, y - 9, x + 9, y + 9, &qdWhite, 2);
            arc(x - 5, y - 5, x + 5, y + 5, 0, 270, 1);
        }
        break;
    case 11:                                            /* receding, with a widow's peak */
        cap(&qdDkGray, 2, top + 34, true);
        {
            /* bare temples either side of the peak, inside the head */
            Rect f = R(-hw + 8, top + 2, -6, top + 52), g = R(6, top + 2, hw - 8, top + 52);
            clip_y(top + 16, top + 36);
            EraseOval(&f);
            EraseOval(&g);
            pen(2);
            FrameOval(&f);
            FrameOval(&g);
            head_frame();
            clip_all();
        }
        break;
    }
}

static void ears(int s)
{
    int hw = H->hw;
    static const int size[][4] = { { 14, 34, -18, 0 }, { 22, 48, -24, 0 }, { 10, 24, -12, 0 }, { 20, 40, -20, 8 } };
    const int *z = size[s];
    int out = z[0] + z[3];
    oval(-hw - out + 4, z[2], -hw + 12, z[2] + z[1], NULL, 2);
    oval(hw - 12, z[2], hw + out - 4, z[2] + z[1], NULL, 2);
    arc(-hw - out + 10, z[2] + 6, -hw + 6, z[2] + z[1] - 6, 200, 140, 1);
    arc(hw - 6, z[2] + 6, hw + out - 10, z[2] + z[1] - 6, 20, 140, 1);
}

static void brows(int s)
{
    switch (s) {
    case 0: pen(3); seg(-38, -30, -14, -32); seg(14, -32, 38, -30); break;
    case 1: arc(-40, -38, -12, -22, -60, 120, 3); arc(12, -38, 40, -22, -60, 120, 3); break;
    case 2:
        rrect(-42, -38, -12, -26, 10, &qdBlack, 0);
        rrect(12, -38, 42, -26, 10, &qdBlack, 0);
        PenPat(&qdWhite);
        pen(1);
        for (int x = -38; x < -14; x += 5)
            seg(x, -34, x + 3, -31);
        for (int x = 16; x < 40; x += 5)
            seg(x, -31, x + 3, -34);
        PenPat(&qdBlack);
        break;
    case 3: arc(-38, -36, -14, -24, -60, 120, 1); arc(14, -36, 38, -24, -60, 120, 1); break;
    case 4: pen(4); seg(-40, -30, -6, -32); seg(-6, -32, 6, -30); seg(6, -30, 40, -32); break;
    case 5: pen(3); seg(-40, -36, -12, -28); seg(12, -28, 40, -36); break;
    case 6: arc(-40, -46, -12, -28, -60, 120, 2); arc(12, -46, 40, -28, -60, 120, 2); break;
    }
}

static void eyes(int s)
{
    for (int side = -1; side <= 1; side += 2) {
        int c = side * 25;
        switch (s) {
        case 0:
            oval(c - 11, -19, c + 11, -7, NULL, 1);
            oval(c - 4, -17, c + 4, -9, &qdBlack, 0);
            break;
        case 1:
            oval(c - 12, -22, c + 12, -4, NULL, 2);
            oval(c - 4, -17, c + 4, -9, &qdBlack, 0);
            break;
        case 2:
            oval(c - 12, -16, c + 12, -10, NULL, 1);
            oval(c - 3, -16, c + 3, -10, &qdBlack, 0);
            break;
        case 3:
            oval(c - 11, -19, c + 11, -7, NULL, 1);
            oval(c - 4, -15, c + 4, -8, &qdBlack, 0);
            clip_y(-30, -13);
            oval(c - 11, -19, c + 11, -7, &qdLtGray, 1);
            clip_all();
            pen(2);
            seg(c - 11, -13, c + 11, -13);
            break;
        case 4: arc(c - 12, -18, c + 12, -6, -70, 140, 2); arc(c - 12, -16, c + 12, -8, 120, 120, 1); break;
        case 5: oval(c - 3, -16, c + 3, -10, &qdBlack, 0); break;
        case 6:
            oval(c - 11, -19, c + 11, -7, NULL, 1);
            oval(c - 4, -17, c + 4, -9, &qdBlack, 0);
            arc(c - 12, -12, c + 12, 0, 110, 140, 1);
            arc(c - 10, -8, c + 10, 4, 120, 120, 1);
            break;
        }
    }
}

static void nose(int s)
{
    switch (s) {
    case 0:
        arc(-8, 6, 8, 20, 90, 180, 2);
        oval(-8, 14, -3, 18, &qdBlack, 0);
        oval(3, 14, 8, 18, &qdBlack, 0);
        break;
    case 1:
        pen(2);
        seg(-2, -8, -6, 20);
        arc(-12, 12, 4, 26, 150, 160, 2);
        arc(2, 14, 12, 24, 160, 140, 1);
        break;
    case 2: {
        int hook[] = { -2, -10, 12, 12, 8, 22, -2, 24 };
        pen(2);
        mv(hook[0], hook[1]);
        for (int i = 1; i < 4; i++)
            ln(hook[2 * i], hook[2 * i + 1]);
        arc(-14, 16, 0, 26, 160, 160, 2);
        break;
    }
    case 3:
        pen(2);
        seg(-4, -6, -8, 14);
        seg(4, -6, 8, 14);
        oval(-18, 10, -4, 24, NULL, 2);
        oval(4, 10, 18, 24, NULL, 2);
        oval(-8, 8, 8, 24, NULL, 2);
        break;
    case 4: {
        int v[] = { 0, -8, 9, 20, -5, 22 };
        pen(2);
        mv(v[0], v[1]);
        ln(v[2], v[3]);
        ln(v[4], v[5]);
        break;
    }
    case 5:
        pen(2);
        seg(-3, -6, -5, 6);
        seg(3, -6, 5, 6);
        oval(-12, 4, 12, 26, NULL, 2);
        oval(-14, 16, -6, 22, &qdBlack, 0);
        oval(6, 16, 14, 22, &qdBlack, 0);
        break;
    }
}

static void mouth(int s)
{
    switch (s) {
    case 0: pen(2); seg(-18, 44, 18, 44); break;
    case 1: arc(-22, 26, 22, 50, 110, 140, 2); break;
    case 2: arc(-20, 42, 20, 62, -70, 140, 2); break;
    case 3:
        rrect(-22, 38, 22, 54, 12, NULL, 2);
        pen(1);
        seg(-20, 46, 20, 46);
        for (int x = -15; x <= 15; x += 6)
            seg(x, 39, x, 53);
        break;
    case 4: pen(2); seg(-16, 46, 10, 44); arc(4, 32, 24, 46, 110, 90, 2); break;
    case 5: oval(-9, 38, 9, 56, &qdBlack, 2); break;
    case 6: pen(1); seg(-18, 44, 18, 44); seg(-14, 47, 14, 47); break;
    case 7:
        oval(-20, 36, 20, 46, NULL, 2);
        oval(-18, 44, 18, 56, NULL, 2);
        pen(1);
        seg(-19, 45, 19, 45);
        break;
    }
}

static void moustache(int s)
{
    switch (s) {
    case 1: rrect(-18, 30, 18, 34, 4, &qdBlack, 0); break;
    case 2: {
        int h[] = { 0, 28, 20, 30, 30, 28, 22, 36, 0, 34 };
        poly2(h, 5, &qdBlack, 1);
        arc(26, 14, 40, 30, 90, 270, 3);
        arc(-40, 14, -26, 30, 0, 270, 3);
        break;
    }
    case 3: {
        int w[] = { 0, 24, 18, 24, 30, 36, 26, 48, 12, 42, 0, 42 };
        poly2(w, 6, &pat_strands, 2);
        break;
    }
    case 4: {
        int h[] = { 0, 28, 22, 30, 26, 74, 18, 74, 16, 38, 0, 36 };
        poly2(h, 6, &qdBlack, 1);
        break;
    }
    case 5: {
        int c[] = { 0, 27, 22, 30, 26, 40, 0, 37 };
        poly2(c, 4, &qdDkGray, 2);
        break;
    }
    case 6: {
        pen(2);
        seg(-16, 32, 16, 32);
        pen(3);
        seg(-16, 32, -22, 72);
        seg(16, 32, 22, 72);
        break;
    }
    }
}

static void beard(int s)
{
    int hw = H->hw, bot = H->bot;
    switch (s) {
    case 1:                                             /* five o'clock shadow */
        clip_y(18, 200);
        head_shape(0, &pat_stubble, 0);
        clip_all();
        clip_y(14, 200);
        head_frame();
        clip_all();
        break;
    case 2: oval(-15, 56, 15, bot + 10, &pat_strands, 2); break;
    case 3:
        clip_y(6, 200);
        head_shape(5, &pat_curly, 2);
        oval(-hw + 2, bot - 40, hw - 2, bot + 26, &pat_curly, 2);
        clip_all();
        oval(-26, 30, 26, 62, NULL, 0);
        break;
    case 4: {
        int m[] = { -hw + 3, -8, -hw + 13, -8, -hw + 20, 30, -hw + 34, 50, -hw + 12, 54 };
        int n[] = { hw - 3, -8, hw - 13, -8, hw - 20, 30, hw - 34, 50, hw - 12, 54 };
        poly(m, 5, &pat_strands, 2);
        poly(n, 5, &pat_strands, 2);
        break;
    }
    case 5:
        clip_y(20, 200);
        head_shape(3, &qdBlack, 0);
        head_shape(-6, NULL, 0);
        clip_all();
        clip_y(18, 200);
        head_frame();
        clip_all();
        break;
    case 6:
        rrect(-hw + 1, -18, -hw + 12, 30, 6, &qdBlack, 0);
        rrect(hw - 12, -18, hw - 1, 30, 6, &qdBlack, 0);
        break;
    }
}

static void extras(int s)
{
    switch (s) {
    case 1:
        oval(-38, -24, -12, 0, &qdWhite, 2);
        oval(12, -24, 38, 0, &qdWhite, 2);
        eyes(0);
        oval(-38, -24, -12, 0, NULL, 0);
        oval(12, -24, 38, 0, NULL, 0);
        eyes(0);
        arc(-38, -24, -12, 0, 0, 360, 2);
        arc(12, -24, 38, 0, 0, 360, 2);
        pen(2);
        seg(-12, -14, 12, -14);
        seg(-38, -14, -54, -18);
        seg(38, -14, 54, -18);
        break;
    case 2: {
        Rect l = R(-42, -26, -10, -2), r = R(10, -26, 42, -2);
        pen(2);
        FrameRoundRect(&l, 10, 10);
        FrameRoundRect(&r, 10, 10);
        rrect(-43, -27, -9, -20, 6, &qdBlack, 0);
        rrect(9, -27, 43, -20, 6, &qdBlack, 0);
        seg(-10, -18, 10, -18);
        seg(-42, -20, -56, -22);
        seg(42, -20, 56, -22);
        break;
    }
    case 3: {
        int a[] = { -8, -24, -44, -24, -42, -6, -32, 4, -16, 2, -8, -10 };
        poly2(a, 6, &qdLtGray, 2);
        pen(2);
        seg(-8, -22, 8, -22);
        seg(-44, -22, -56, -22);
        seg(44, -22, 56, -22);
        break;
    }
    case 4:
        rrect(-42, -24, -8, -2, 10, &qdBlack, 0);
        rrect(8, -24, 42, -2, 10, &qdBlack, 0);
        pen(3);
        seg(-8, -18, 8, -18);
        seg(-42, -20, -56, -22);
        seg(42, -20, 56, -22);
        PenPat(&qdWhite);
        pen(2);
        seg(-34, -20, -28, -14);
        seg(16, -20, 22, -14);
        PenPat(&qdBlack);
        break;
    case 5:
        arc(10, -26, 40, 4, 0, 360, 3);
        pen(1);
        mv(38, -2);
        ln(46, 30);
        ln(44, 70);
        break;
    case 6:
        oval(-38, -22, -10, 0, &qdBlack, 0);
        pen(2);                                     /* the strap, round the head */
        seg(-14, -18, H->hw - 6, -50);
        seg(-36, -14, -H->hw, -12);
        break;
    case 7: {
        pen(2);
        int z[] = { 22, 4, 28, 12, 24, 18, 30, 26, 26, 32 };
        mv(z[0], z[1]);
        for (int i = 1; i < 5; i++)
            ln(z[2 * i], z[2 * i + 1]);
        pen(1);
        for (int i = 0; i < 4; i++)
            seg(z[2 * i] - 4, z[2 * i + 1] + 3, z[2 * i] + 4, z[2 * i + 1] + 1);
        break;
    }
    case 8: oval(-30, 20, -24, 26, &qdBlack, 0); break;
    }
}

static void hat(int s)
{
    int hw = H->hw, top = H->top;
    switch (s) {
    case 1:                                             /* trilby: brim, crown with a dent, band */
        rrect(-hw - 30, top + 24, hw + 30, top + 38, 14, &qdDkGray, 2);
        rrect(-hw + 4, top - 22, hw - 4, top + 30, 24, &qdDkGray, 2);
        rrect(-hw + 4, top + 16, hw - 4, top + 28, 2, &qdBlack, 0);
        pen(2);
        seg(-10, top - 18, 0, top - 10);
        seg(0, top - 10, 10, top - 18);
        break;
    case 2: {                                           /* flat cap, in tweed */
        rrect(-hw - 4, top - 18, hw + 4, top + 22, 30, &pat_tweed, 2);
        int peak[] = { -hw + 6, top + 14, hw - 6, top + 14, hw - 14, top + 30, -hw + 14, top + 30 };
        poly(peak, 4, &pat_tweed, 2);
        pen(1);
        seg(-hw + 10, top + 8, hw - 10, top + 8);
        break;
    }
    case 3:                                             /* beanie, ribbed, with a bobble */
        clip_y(-200, top + 26);
        head_shape(6, &pat_stripes, 2);
        clip_all();
        rrect(-hw - 6, top + 14, hw + 6, top + 30, 8, &qdDkGray, 2);
        oval(-10, top - 26, 10, top - 6, &pat_curly, 2);
        break;
    case 4:                                             /* bowler */
        rrect(-hw - 16, top + 22, hw + 16, top + 34, 12, &qdBlack, 2);
        oval(-hw + 2, top - 30, hw - 2, top + 36, &qdBlack, 2);
        clip_y(top + 28, 200);
        oval(-hw + 2, top - 30, hw - 2, top + 36, &qdBlack, 0);
        clip_all();
        PenPat(&qdWhite);
        arc(-hw + 14, top - 18, hw - 30, top + 22, -60, 50, 2);
        PenPat(&qdBlack);
        break;
    case 5:                                             /* headband, flower-power style */
        clip_y(top + 18, top + 30);
        head_shape(2, &pat_check, 2);
        clip_all();
        oval(hw - 20, top + 14, hw - 4, top + 30, &qdWhite, 1);
        oval(hw - 15, top + 19, hw - 9, top + 25, &qdBlack, 0);
        break;
    }
}

static void clothes(int s)
{
    int body[] = { -140, 150, -120, 112, -40, 98, 40, 98, 120, 112, 140, 150, 140, 260, -140, 260 };
    switch (s) {
    case 0: {                                           /* suit, shirt and tie */
        poly(body, 8, &qdDkGray, 2);
        int shirt[] = { -30, 98, 30, 98, 0, 180 };
        poly(shirt, 3, NULL, 2);
        int lapel[] = { -30, 98, -48, 118, -36, 128, -46, 140, 0, 186 };
        poly2(lapel, 5, &qdBlack, 1);
        int tie[] = { -7, 108, 7, 108, 11, 160, 0, 176, -11, 160 };
        poly(tie, 5, &pat_stripes, 2);
        oval(-8, 100, 8, 112, &qdBlack, 0);
        break;
    }
    case 1:                                             /* polo neck */
        poly(body, 8, &qdBlack, 2);
        rrect(-30, 80, 30, 114, 16, &pat_stripes, 2);
        break;
    case 2:                                             /* T-shirt */
        poly(body, 8, NULL, 2);
        arc(-28, 86, 28, 118, 90, 180, 2);
        arc(-32, 82, 32, 122, 90, 180, 1);
        break;
    case 3: {                                           /* seventies shirt with a wide collar */
        poly(body, 8, &pat_tweed, 2);
        int v[] = { -26, 98, 26, 98, 0, 150 };
        poly(v, 3, NULL, 1);
        int collar[] = { -24, 96, -76, 150, -40, 140, -4, 110 };
        poly2(collar, 4, NULL, 2);
        break;
    }
    case 4: {                                           /* leather jacket */
        poly(body, 8, &qdBlack, 2);
        int v[] = { -24, 98, 24, 98, 0, 140 };
        poly(v, 3, NULL, 1);
        int lap[] = { -24, 98, -70, 112, -58, 150, -10, 146 };
        poly2(lap, 4, &qdDkGray, 1);
        PenPat(&qdWhite);
        pen(1);
        seg(-4, 146, -4, 260);
        PenPat(&qdBlack);
        break;
    }
    }
}

/* the police height chart behind, and the board held up in front */
static void backdrop(void)
{
    Rect c = canvas;
    EraseRect(&c);
    TextFont(kFontSans);
    TextSize(9);
    TextFace(0);
    PenNormal();
    PenPat(&qdGray);
    for (int i = 0, y = canvas.top + 20; y < canvas.bottom - 4; i++, y += 24) {
        MoveTo(canvas.left, (int16_t)y);
        LineTo((int16_t)(canvas.right - 1), (int16_t)y);
        if (i % 2 == 0) {
            char t[8];
            uint8_t p[9];
            int inches = 84 - i * 3;                    /* 7 feet at the top */
            ksnprintf(t, sizeof t, "%d'%d\"", inches / 12, inches % 12);
            PenPat(&qdBlack);
            MoveTo((int16_t)(canvas.left + 4), (int16_t)(y - 3));
            DrawString(nf_pstr(p, t));
            MoveTo((int16_t)(canvas.right - 30), (int16_t)(y - 3));
            DrawString(p);
            PenPat(&qdGray);
        }
    }
    PenNormal();
}

static void board(const struct mug *m)
{
    Rect b = { 330, 78, 400, 230 };
    PaintRect(&b);
    InsetRect(&b, 3, 3);
    RGBColor white = { 0xffff, 0xffff, 0xffff }, black = { 0, 0, 0 };
    RGBForeColor(&white);
    pen(1);
    FrameRect(&b);
    char t[40];
    uint8_t p[256];
    TextFont(kFontMono);
    TextSize(9);
    MoveTo(90, 348);
    DrawString(nf_pstr(p, "NINEFOLD POLICE"));
    TextFont(kFontSans);
    TextSize(18);
    TextFace(bold);
    ksnprintf(t, sizeof t, "%04u-71", (unsigned)m->case_no);
    MoveTo((int16_t)(154 - StringWidth(nf_pstr(p, t)) / 2), 374);
    DrawString(p);
    TextFace(0);
    TextSize(9);
    MoveTo(90, 391);
    DrawString(nf_pstr(p, "PRECINCT 9"));
    RGBForeColor(&black);
}

static void draw_face(const struct mug *m)
{
    GrafPtr port;
    GetPort(&port);
    RgnHandle saved = NewRgn();
    if (saved)
        GetClip(saved);
    clip_all();
    backdrop();
    H = &heads[m->style[C_HEAD]];
#define AT(c) (dy_now = m->dy[c])
    AT(C_CLOTHES), clothes(m->style[C_CLOTHES]);
    AT(C_HAIR), hair_back(m->style[C_HAIR]);
    dy_now = m->dy[C_HEAD];
    {
        Rect neck = R(-22, 40, 22, 104);
        EraseRect(&neck);
        pen(2);
        seg(-22, 40, -22, 102);
        seg(22, 40, 22, 102);
    }
    AT(C_EARS), dy_now += m->dy[C_HEAD], ears(m->style[C_EARS]);
    AT(C_HEAD), head_shape(0, NULL, 2);
    AT(C_BEARD), dy_now += m->dy[C_HEAD], beard(m->style[C_BEARD]);
    /* the hair before the features: its hairline erases the forehead */
    AT(C_HAIR), dy_now += m->dy[C_HEAD], hair_front(m->style[C_HAIR]);
    AT(C_EYES), eyes(m->style[C_EYES]);
    AT(C_BROWS), brows(m->style[C_BROWS]);
    AT(C_NOSE), nose(m->style[C_NOSE]);
    AT(C_MOUTH), mouth(m->style[C_MOUTH]);
    AT(C_TACHE), moustache(m->style[C_TACHE]);
    AT(C_GLASSES), extras(m->style[C_GLASSES]);
    AT(C_HAT), dy_now += m->dy[C_HEAD], hat(m->style[C_HAT]);
#undef AT
    dy_now = 0;
    PenNormal();
    board(m);
    Rect c = canvas;
    InsetRect(&c, -1, -1);
    if (saved) {
        SetClip(saved);
        DisposeRgn(saved);
    }
    pen(2);
    InsetRect(&c, -1, -1);
    FrameRect(&c);
    PenNormal();
}

/* ---- the panel ---- */
static void draw_button(const Rect *r, const char *label, bool bold_text)
{
    uint8_t p[256];
    Rect x = *r;
    EraseRoundRect(&x, 10, 10);
    pen(1);
    FrameRoundRect(&x, 10, 10);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold_text ? bold : 0);
    nf_pstr(p, label);
    MoveTo((int16_t)((x.left + x.right - StringWidth(p)) / 2), (int16_t)(x.bottom - 6));
    DrawString(p);
    TextFace(0);
}

static void draw_arrow(int l, int top, bool right)
{
    Rect b = { (int16_t)(top + 2), (int16_t)l, (int16_t)(top + ROW_H - 4), (int16_t)(l + ARROW_W - 4) };
    EraseRoundRect(&b, 6, 6);
    pen(1);
    FrameRoundRect(&b, 6, 6);
    PolyHandle p = OpenPoly();
    int cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2;
    if (right) {
        MoveTo((int16_t)(cx - 3), (int16_t)(cy - 5));
        LineTo((int16_t)(cx + 3), (int16_t)cy);
        LineTo((int16_t)(cx - 3), (int16_t)(cy + 5));
    } else {
        MoveTo((int16_t)(cx + 3), (int16_t)(cy - 5));
        LineTo((int16_t)(cx - 3), (int16_t)cy);
        LineTo((int16_t)(cx + 3), (int16_t)(cy + 5));
    }
    ClosePoly();
    if (p) {
        PaintPoly(p);
        KillPoly(p);
    }
}

static void draw_row(const struct mug *m, int i)
{
    Rect r = row_rect(i);
    uint8_t p[256];
    EraseRect(&r);
    TextFont(kFontSans);
    TextSize(12);
    bool on = i == m->sel;
    if (on) {
        Rect h = r;
        h.right = ARROW_L - 6;
        PaintRoundRect(&h, 8, 8);
        TextMode(srcBic);
    }
    TextFace(on ? bold : 0);
    MoveTo((int16_t)(r.left + 8), (int16_t)(r.bottom - 7));
    DrawString(nf_pstr(p, cat_names[i]));
    TextMode(srcOr);
    TextFace(0);
    if (m->dy[i]) {
        char t[8];
        ksnprintf(t, sizeof t, "%+d", -m->dy[i]);
        TextSize(9);
        MoveTo((int16_t)(ARROW_L - 30), (int16_t)(r.bottom - 8));
        if (on)
            TextMode(srcBic);
        DrawString(nf_pstr(p, t));
        TextMode(srcOr);
        TextSize(12);
    }
    draw_arrow(ARROW_L, r.top, false);
    draw_arrow(ARROW_R, r.top, true);
    nf_pstr(p, style_names[i][m->style[i]]);
    MoveTo((int16_t)((NAME_L + NAME_R - StringWidth(p)) / 2), (int16_t)(r.bottom - 7));
    DrawString(p);
}

static void draw_panel(const struct mug *m)
{
    Rect top = { 10, PANEL_L, ROW_TOP - 4, PANEL_R };
    uint8_t p[256];
    EraseRect(&top);
    TextFont(kFontSans);
    TextSize(14);
    TextFace(bold);
    MoveTo(PANEL_L + 8, 30);
    DrawString(nf_pstr(p, "Face parts"));
    TextFace(0);
    for (int i = 0; i < NCAT; i++)
        draw_row(m, i);
    draw_button(&b_up, "Up", false);
    draw_button(&b_down, "Down", false);
    draw_button(&b_random, "Random", true);
    draw_button(&b_case, "New No.", false);
    TextSize(9);
    MoveTo(PANEL_L, 408);
    DrawString(nf_pstr(p, "Arrow keys: choose a part and its style; Shift moves it."));
}

static void redraw(struct mug *m, bool face, int row)
{
    SetPort(m->w);
    if (face)
        draw_face(m);
    if (row >= 0)
        draw_row(m, row);
}

/* ---- changing a face ---- */
static void changed(struct mug *m) { m->changed = true; }

static void step_style(struct mug *m, int cat, int by)
{
    int n = nstyles[cat];
    m->style[cat] = (uint8_t)((m->style[cat] + by + n) % n);
    changed(m);
    redraw(m, true, cat);
}

static void move_part(struct mug *m, int by)
{
    int v = m->dy[m->sel] + by;
    if (v < -MOVE_MAX || v > MOVE_MAX)
        return;
    m->dy[m->sel] = (int8_t)v;
    changed(m);
    redraw(m, true, m->sel);
}

static void choose(struct mug *m, int cat)
{
    int old = m->sel;
    m->sel = (cat + NCAT) % NCAT;
    SetPort(m->w);
    draw_row(m, old);
    draw_row(m, m->sel);
}

static int rnd(int n) { return (int)((uint16_t)Random() % (unsigned)n); }

static void new_case(struct mug *m) { m->case_no = (uint16_t)(1000 + rnd(9000)); }

static void randomise(struct mug *m)
{
    for (int i = 0; i < NCAT; i++) {
        m->style[i] = (uint8_t)rnd(nstyles[i]);
        m->dy[i] = 0;
    }
    /* most faces go without the odder extras and hats */
    if (rnd(3))
        m->style[C_HAT] = 0;
    if (rnd(2))
        m->style[C_GLASSES] = 0;
    if (rnd(3) == 0)
        m->style[C_BEARD] = 0;
    new_case(m);
    changed(m);
    SetPort(m->w);
    draw_face(m);
    draw_panel(m);
}

static void clear_face(struct mug *m)
{
    memset(m->style, 0, sizeof m->style);
    memset(m->dy, 0, sizeof m->dy);
    m->style[C_HAIR] = 2;                       /* a side parting: the plain one */
    changed(m);
    SetPort(m->w);
    draw_face(m);
    draw_panel(m);
}

/* ---- windows ---- */
static struct mug *new_mug(bool random_face)
{
    struct mug *m = NULL;
    for (int i = 0; i < MAX_MUGS; i++)
        if (!mugs[i].w) {
            m = &mugs[i];
            break;
        }
    if (!m) {
        SysBeep(1);
        return NULL;
    }
    WindowPtr w = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!w) {
        SysBeep(1);
        return NULL;
    }
    memset(m, 0, sizeof *m);
    m->w = w;
    char t[32];
    uint8_t pt[33];
    ksnprintf(t, sizeof t, "Mugshot %d", untitled);
    SetWTitle(w, nf_pstr(pt, t));
    if (untitled > 1)
        MoveWindow(w, (int16_t)(40 + 24 * (untitled % 6)), (int16_t)(60 + 24 * (untitled % 6)), false);
    untitled++;
    if (random_face) {
        for (int i = 0; i < NCAT; i++)
            m->style[i] = (uint8_t)rnd(nstyles[i]);
        if (rnd(3))
            m->style[C_HAT] = 0;
        if (rnd(2))
            m->style[C_GLASSES] = 0;
    } else {
        m->style[C_HAIR] = 2;
    }
    new_case(m);
    ShowWindow(w);
    SelectWindow(w);
    return m;
}

static void file_error(const char *what, OSErr e)
{
    char t[80];
    uint8_t p[256];
    ksnprintf(t, sizeof t, "Mugshot couldn't %s (error %d).", what, (int)e);
    ParamText(nf_pstr(p, t), (const uint8_t *)"", (const uint8_t *)"", (const uint8_t *)"");
    StopAlert(ALRT_ERR, NULL);
}

/* A Mugshot document: "MUG1", the number of parts, each part's style and
 * offset, then the case number (big-endian). */
static bool write_mug(struct mug *m)
{
    uint8_t buf[6 + 2 * NCAT + 2];
    memcpy(buf, "MUG1", 4);
    buf[4] = NCAT;
    buf[5] = 0;
    for (int i = 0; i < NCAT; i++) {
        buf[6 + 2 * i] = m->style[i];
        buf[7 + 2 * i] = (uint8_t)m->dy[i];
    }
    buf[6 + 2 * NCAT] = (uint8_t)(m->case_no >> 8);
    buf[7 + 2 * NCAT] = (uint8_t)m->case_no;
    OSErr e = FSpCreate(&m->spec, CREATOR, DOCTYPE, smSystemScript);
    if (e != noErr && e != dupFNErr) {
        file_error("make the file", e);
        return false;
    }
    int16_t ref;
    e = FSpOpenDF(&m->spec, fsWrPerm, &ref);
    if (e != noErr) {
        file_error("open the file", e);
        return false;
    }
    int32_t n = (int32_t)sizeof buf;
    e = FSWrite(ref, &n, buf);
    if (e == noErr)
        e = SetEOF(ref, n);
    OSErr ce = FSClose(ref);
    if (e == noErr)
        e = ce;
    if (e != noErr) {
        file_error("write the file", e);
        return false;
    }
    m->changed = false;
    return true;
}

static void save_as(struct mug *m)
{
    uint8_t title[256];
    GetWTitle(m->w, title);
    StandardFileReply reply;
    StandardPutFile((const uint8_t *)"\x0e" "Save face as:", title, &reply);
    if (!reply.sfGood)
        return;
    if (reply.sfReplacing)
        FSpDelete(&reply.sfFile);
    m->spec = reply.sfFile;
    m->has_file = true;
    if (write_mug(m))
        SetWTitle(m->w, m->spec.name);
}

static void save(struct mug *m)
{
    if (m->has_file)
        write_mug(m);
    else
        save_as(m);
}

static void open_spec(const FSSpec *spec)
{
    for (int i = 0; i < MAX_MUGS; i++)
        if (mugs[i].w && mugs[i].has_file && mugs[i].spec.vRefNum == spec->vRefNum &&
            mugs[i].spec.parID == spec->parID && !memcmp(mugs[i].spec.name, spec->name, spec->name[0] + 1u)) {
            SelectWindow(mugs[i].w);
            return;
        }
    int16_t ref;
    OSErr e = FSpOpenDF(spec, fsRdPerm, &ref);
    if (e != noErr) {
        file_error("open the face", e);
        return;
    }
    uint8_t buf[64];
    int32_t n = (int32_t)sizeof buf;
    e = FSRead(ref, &n, buf);
    FSClose(ref);
    if ((e != noErr && e != eofErr) || n < 6 || memcmp(buf, "MUG1", 4) || n < 6 + 2 * buf[4] + 2) {
        file_error("read that file: it isn't a Mugshot face", e != noErr && e != eofErr ? e : paramErr);
        return;
    }
    struct mug *m = new_mug(false);
    if (!m)
        return;
    int parts = buf[4];
    for (int i = 0; i < NCAT && i < parts; i++) {
        m->style[i] = (uint8_t)(buf[6 + 2 * i] % nstyles[i]);
        int d = (int8_t)buf[7 + 2 * i];
        m->dy[i] = (int8_t)(d < -MOVE_MAX ? -MOVE_MAX : d > MOVE_MAX ? MOVE_MAX : d);
    }
    m->case_no = (uint16_t)(buf[6 + 2 * parts] << 8 | buf[7 + 2 * parts]);
    m->spec = *spec;
    m->has_file = true;
    SetWTitle(m->w, spec->name);
    SetPort(m->w);
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
}

static void open_dialog(void)
{
    StandardFileReply reply;
    OSType types[1] = { DOCTYPE };
    StandardGetFile(NULL, 1, types, &reply);
    if (reply.sfGood)
        open_spec(&reply.sfFile);
}

/* Close a face, asking first whether to save it if it has changed. False
 * if the user cancelled. */
static bool close_mug(struct mug *m, bool when_quitting)
{
    if (m->changed) {
        uint8_t title[256];
        GetWTitle(m->w, title);
        ParamText(title, (const uint8_t *)(when_quitting ? "\x08" "quitting" : "\x07" "closing"),
                  (const uint8_t *)"", (const uint8_t *)"");
        switch (CautionAlert(ALRT_SAVE, NULL)) {
        case 1:
            save(m);
            if (m->changed)
                return false;
            break;
        case 2:
            return false;
        }
    }
    DisposeWindow(m->w);
    m->w = 0;
    return true;
}

static bool quit_all(void)
{
    for (int i = 0; i < MAX_MUGS; i++)
        if (mugs[i].w && !close_mug(&mugs[i], true))
            return false;
    quitting = true;
    return true;
}

/* ---- menus and events ---- */
static void update_menus(void)
{
    struct mug *m = mug_of(FrontWindow());
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT), c = GetMenuHandle(M_FACE);
    if (m) {
        EnableItem(f, I_CLOSE);
        EnableItem(f, I_SAVE);
        EnableItem(f, I_SAVE_AS);
        EnableItem(e, I_CLEAR);
        EnableItem(c, 0);
    } else {
        DisableItem(f, I_CLOSE);
        DisableItem(f, I_SAVE);
        DisableItem(f, I_SAVE_AS);
        DisableItem(e, I_CLEAR);
        DisableItem(c, 0);
    }
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    struct mug *m = mug_of(FrontWindow());
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_NEW)
            new_mug(true);
        else if (item == I_OPEN)
            open_dialog();
        else if (item == I_CLOSE && m)
            close_mug(m, false);
        else if (item == I_SAVE && m)
            save(m);
        else if (item == I_SAVE_AS && m)
            save_as(m);
        else if (item == I_QUIT)
            quit_all();
        break;
    case M_EDIT:
        if (item == I_CLEAR && m)
            clear_face(m);
        break;
    case M_FACE:
        if (!m)
            break;
        if (item == I_RANDOM)
            randomise(m);
        else if (item == I_NEW_CASE) {
            new_case(m);
            changed(m);
            redraw(m, true, -1);
        } else if (item == I_UP)
            move_part(m, -2);
        else if (item == I_DOWN)
            move_part(m, 2);
        else if (item == I_CENTRE) {
            m->dy[m->sel] = 0;
            changed(m);
            redraw(m, true, m->sel);
        }
        break;
    }
    HiliteMenu(0);
}

/* which part of the face is under a point in the photograph: the panel
 * chooses it, so a click on the hair picks Hair */
static int part_at(const struct mug *m, Point p)
{
    int x = p.h - OX, y = p.v - OY - m->dy[C_HEAD];
    const struct headshape *h = &heads[m->style[C_HEAD]];
    if (p.v >= 330 && p.h >= 78 && p.h < 230)
        return -1;                                  /* the board */
    if (y > h->bot + 14)
        return C_CLOTHES;
    if (y < h->top + 20)
        return m->style[C_HAT] ? C_HAT : C_HAIR;
    if (x < -h->hw + 2 || x > h->hw - 2)
        return y > 0 && m->style[C_BEARD] ? C_BEARD : C_EARS;
    if (y < -24)
        return C_BROWS;
    if (y < -2)
        return m->style[C_GLASSES] ? C_GLASSES : C_EYES;
    if (y < 26)
        return C_NOSE;
    if (y < 38)
        return C_TACHE;
    if (y < 56)
        return C_MOUTH;
    return C_BEARD;
}

static void click_in(struct mug *m, Point p)
{
    if (PtInRect(p, &b_up)) {
        move_part(m, -2);
        return;
    }
    if (PtInRect(p, &b_down)) {
        move_part(m, 2);
        return;
    }
    if (PtInRect(p, &b_random)) {
        randomise(m);
        return;
    }
    if (PtInRect(p, &b_case)) {
        new_case(m);
        changed(m);
        redraw(m, true, -1);
        return;
    }
    for (int i = 0; i < NCAT; i++) {
        Rect r = row_rect(i);
        if (!PtInRect(p, &r))
            continue;
        if (i != m->sel)
            choose(m, i);
        if (p.h >= ARROW_L && p.h < ARROW_L + ARROW_W)
            step_style(m, i, -1);
        else if (p.h >= ARROW_R - 4)
            step_style(m, i, 1);
        else if (p.h >= NAME_L)
            step_style(m, i, 1);
        return;
    }
    if (PtInRect(p, &canvas)) {
        int c = part_at(m, p);
        if (c >= 0) {
            if (c == m->sel)
                step_style(m, c, 1);                /* a second click: its next style */
            else
                choose(m, c);
        }
    }
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where) && mug_of(w))
            close_mug(mug_of(w), false);
        break;
    case inContent:
        if (w != FrontWindow())
            SelectWindow(w);
        else if (mug_of(w)) {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            click_in(mug_of(w), p);
        }
        break;
    }
}

static void key_down(const EventRecord *e)
{
    char c = (char)(e->message & charCodeMask);
    if (e->modifiers & cmdKey) {
        update_menus();
        do_command(MenuKey((int16_t)c));
        return;
    }
    struct mug *m = mug_of(FrontWindow());
    if (!m)
        return;
    bool shift = (e->modifiers & shiftKey) != 0;
    switch (c) {
    case 0x1C: step_style(m, m->sel, -1); break;        /* left arrow */
    case 0x1D: step_style(m, m->sel, 1); break;         /* right arrow */
    case 0x1E:                                          /* up arrow */
        if (shift)
            move_part(m, -2);
        else
            choose(m, m->sel - 1);
        break;
    case 0x1F:
        if (shift)
            move_part(m, 2);
        else
            choose(m, m->sel + 1);
        break;
    case ' ':
    case 'r':
    case 'R':
        randomise(m);
        break;
    }
}

static void update(WindowPtr w)
{
    struct mug *m = mug_of(w);
    SetPort(w);
    BeginUpdate(w);
    if (m) {
        Rect r;
        GetPortRect(&r);
        EraseRect(&r);
        draw_face(m);
        draw_panel(m);
    }
    EndUpdate(w);
}

/* ---- the required Apple events ---- */
static OSErr do_open_app(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    new_mug(true);
    return noErr;
}

static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    OSErr e = AEGetParamDesc(ev, keyDirectObject, typeAEList, &docs);
    if (e != noErr)
        return e;
    int32_t n = 0;
    AECountItems(&docs, &n);
    for (int32_t i = 1; i <= n; i++) {
        FSSpec spec;
        AEKeyword key;
        DescType type;
        int32_t got;
        if (AEGetNthPtr(&docs, i, typeFSS, &key, &type, &spec, (int32_t)sizeof spec, &got) == noErr)
            open_spec(&spec);
    }
    AEDisposeDesc(&docs);
    return noErr;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return quit_all() ? noErr : userCanceledErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    for (uint32_t i = TickCount() % 97; i > 0; i--)    /* a different first face each time */
        Random();
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, do_open_app, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    while (!quitting) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 30, 0))
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            key_down(&e);
            break;
        case updateEvt:
            update((WindowPtr)e.message);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    return 0;
}
