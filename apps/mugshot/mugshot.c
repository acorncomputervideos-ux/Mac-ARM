/*
 * Mugshot - a native Ninefold application (original code; docs/NATIVE.md).
 *
 * Put a face together from parts, the way police e-fit kits and the
 * face-kit programs of the black-and-white Mac years did: a face shape, a
 * hair style, ears, eyebrows, eyes, a nose, a mouth, facial hair, glasses
 * and extras (scars, a mole, freckles...), on a police height chart with a
 * case-number board. The parts are pencil drawings cut from a face-kit
 * sheet (apps/mugshot/kit.png) by tools/mugkit.py and dithered to one bit.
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

/* ---- the parts, as on the face-kit sheet (apps/mugshot/kit.png) ---- */
enum { C_FACE, C_HAIR, C_EARS, C_BROWS, C_EYES, C_NOSE, C_MOUTH, C_FHAIR, C_GLASSES, C_EXTRAS, NCAT };

static const char *const cat_names[NCAT] = {
    "Face shape", "Hair style", "Ears", "Eyebrows", "Eyes", "Nose", "Mouth", "Facial hair", "Glasses", "Extras",
};
static const char *const numbered[] = { "No. 1", "No. 2", "No. 3", "No. 4", "No. 5", "No. 6", "No. 7", "No. 8",
                                        "No. 9", "No. 10", "No. 11", "No. 12" };
static const char *const hair_names[] = { "None", "Short", "Swept back", "Wavy", "Curly", "Side fringe", "Basin cut",
                                          "Collar length", "Balding" };
static const char *const fhair_names[] = { "None", "Bushy moustache", "Moustache", "Handlebar", "Droopy", "Walrus",
                                           "Goatee", "Full beard", "Mutton chops" };
static const char *const glasses_names[] = { "None", "Horn-rims", "Aviators", "Metal frames", "Wire frames", "Round",
                                             "Dark glasses" };
static const char *const extras_names[] = { "None", "Forehead lines", "Freckles", "Mole", "Stitched scar", "Scar",
                                            "Crow's feet", "Plaster", "Black eye", "Bags" };

static const char *const *const style_names[NCAT] = {
    numbered, hair_names, numbered, numbered, numbered, numbered, numbered, fhair_names, glasses_names, extras_names,
};
#define N(a) (int)(sizeof(a) / sizeof(a[0]))
static const int nstyles[NCAT] = { 6, N(hair_names), 4, 12, 12, 10, 8, N(fhair_names), N(glasses_names), N(extras_names) };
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
enum { PANEL_L = 312, PANEL_R = 628, ROW_TOP = 40, ROW_H = 26 };
enum { ARROW_L = 452, NAME_L = 474, NAME_R = 592, ARROW_R = 596, ARROW_W = 22 };
static const Rect b_up = { 364, 312, 386, 382 }, b_down = { 364, 388, 386, 458 },
                  b_random = { 364, 474, 386, 552 }, b_case = { 364, 558, 386, 628 };

static Rect row_rect(int i)
{
    Rect r = { (int16_t)(ROW_TOP + i * ROW_H), PANEL_L, (int16_t)(ROW_TOP + i * ROW_H + ROW_H - 2), PANEL_R };
    return r;
}

static void pen(int n) { PenSize((int16_t)n, (int16_t)n); }

/* ---- the face ----
 * Every part is a one-bit picture and a mask in an 'MGPT' resource, cut
 * from the face-kit sheet by tools/mugkit.py and dithered. The parts are
 * put together here, one over another, in a one-bit picture the size of
 * the photograph, which CopyBits then puts in the window.
 *
 * Resource IDs: category * 1000 + style * 10; style 0 of the hair, facial
 * hair, glasses and extras is none, and has no resource.
 * Data: top, left, height, width, flags (1: the bitmap is its own mask),
 * then the bitmap's rows and the mask's, PackBits-compressed row by row. */
enum { PW = 280, PH = 404, PROW = 36 };
#define MGPT FOUR_CC('M', 'G', 'P', 'T')
static Ptr pic_bits, pic_map, owner_ptr;          /* guest memory, from NewPtr */

/* the order parts are laid down in, back to front */
static const uint8_t layers[] = {
    C_EARS, C_FACE, C_HAIR, C_EXTRAS, C_EYES, C_BROWS, C_NOSE, C_MOUTH, C_FHAIR, C_GLASSES,
};

static bool face_memory(void)
{
    pic_bits = NewPtrClear(PROW * PH);
    owner_ptr = NewPtrClear(PW * PH);
    pic_map = NewPtrClear(14);
    if (!pic_bits || !owner_ptr || !pic_map)
        return false;
    wr32(pic_map, pic_bits);                        /* a BitMap: baseAddr, rowBytes, bounds */
    wr16(pic_map + 4, PROW);
    wr16(pic_map + 6, 0);
    wr16(pic_map + 8, 0);
    wr16(pic_map + 10, PH);
    wr16(pic_map + 12, PW);
    return true;
}

/* one row of PackBits; false if the data runs out */
static bool unpack_row(const uint8_t **pp, const uint8_t *end, uint8_t *row, int n)
{
    const uint8_t *p = *pp;
    int i = 0;
    while (i < n) {
        if (p >= end)
            return false;
        int c = (int8_t)*p++;
        if (c >= 0) {
            if (p + c + 1 > end)
                return false;
            for (int k = 0; k <= c && i < n; k++)
                row[i++] = *p++;
        } else if (c != -128) {
            if (p >= end)
                return false;
            for (int k = 0; k < 1 - c && i < n; k++)
                row[i++] = *p;
            p++;
        }
    }
    *pp = p;
    return true;
}

static int part_dy(const struct mug *m, int cat)
{
    int dy = m->dy[cat];
    if (cat == C_EARS || cat == C_HAIR)
        dy += m->dy[C_FACE];                        /* these go where the head goes */
    return dy;
}

/* lay one part over the picture; who: the category, kept per pixel so a
 * click on the face knows which part it is on */
static void lay_part(int id, int dy, uint8_t who)
{
    Handle h = Get1Resource(MGPT, (int16_t)id);
    if (!h || !rd32(h))
        return;
    uint32_t size = (uint32_t)GetHandleSize(h);
    const uint8_t *d = Gn(rd32(h), size), *end = d + size;
    if (size < 10)
        goto out;
    int top = (int16_t)be16(d) + dy, left = (int16_t)be16(d + 2), ht = be16(d + 4), wd = be16(d + 6);
    bool self_mask = be16(d + 8) & 1;
    int rb = (wd + 7) / 8;
    if (wd > PW || ht > PH || rb > 64)
        goto out;
    const uint8_t *p = d + 10, *mp = NULL;
    if (!self_mask) {                               /* find where the mask's rows begin */
        mp = p;
        uint8_t skip[64];
        for (int y = 0; y < ht; y++)
            if (!unpack_row(&mp, end, skip, rb))
                goto out;
    }
    uint8_t *pic = Gn(pic_bits, PROW * PH), *own = Gn(owner_ptr, PW * PH);
    for (int y = 0; y < ht; y++) {
        uint8_t bits[64], mask[64];
        if (!unpack_row(&p, end, bits, rb) || (mp && !unpack_row(&mp, end, mask, rb)))
            break;
        int Y = top + y;
        if (Y < 0 || Y >= PH)
            continue;
        const uint8_t *mk = mp ? mask : bits;
        for (int x = 0; x < wd; x++) {
            int X = left + x;
            if (X < 0 || X >= PW || !(mk[x >> 3] & (0x80 >> (x & 7))))
                continue;
            uint8_t *q = &pic[Y * PROW + (X >> 3)], bit = (uint8_t)(0x80 >> (X & 7));
            if (bits[x >> 3] & (0x80 >> (x & 7)))
                *q |= bit;
            else
                *q &= (uint8_t)~bit;
            own[Y * PW + X] = who;
        }
    }
out:
    ReleaseResource(h);
}

/* the police height chart behind: a dotted line every 24 pixels */
static void chart(void)
{
    uint8_t *pic = Gn(pic_bits, PROW * PH), *own = Gn(owner_ptr, PW * PH);
    memset(pic, 0, PROW * PH);
    memset(own, 0xff, PW * PH);
    for (int y = 20; y < PH - 4; y += 24)
        for (int b = 0; b < PROW; b++)
            pic[y * PROW + b] = 0xAA;
}

static void compose(const struct mug *m)
{
    chart();
    for (int i = 0; i < N(layers); i++) {
        int c = layers[i];
        lay_part(c * 1000 + m->style[c] * 10, part_dy(m, c), (uint8_t)c);
    }
}

/* the chart's heights, where nothing covers them */
static void chart_labels(void)
{
    const uint8_t *own = Gn(owner_ptr, PW * PH);
    TextFont(kFontSans);
    TextSize(9);
    TextFace(0);
    for (int i = 0, y = 20; y < PH - 4; i++, y += 24) {
        if (i % 2)
            continue;
        for (int side = 0; side < 2; side++) {
            int x0 = side ? PW - 32 : 2, free = 1;
            for (int yy = y - 12; yy < y - 1 && free; yy++)
                for (int xx = x0; xx < x0 + 30 && free; xx++)
                    if (yy >= 0 && own[yy * PW + xx] != 0xff)
                        free = 0;
            if (!free)
                continue;
            char t[8];
            uint8_t p[9];
            int inches = 84 - i * 3;                    /* 7 feet at the top */
            ksnprintf(t, sizeof t, "%d'%d\"", inches / 12, inches % 12);
            MoveTo((int16_t)(canvas.left + x0 + 2), (int16_t)(canvas.top + y - 3));
            DrawString(nf_pstr(p, t));
        }
    }
}

/* the board held up in front */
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
    compose(m);
    Rect src = { 0, 0, PH, PW };
    PenNormal();
    CopyBits(pic_map, port + 2, &src, &canvas, 0 /* srcCopy */, 0);
    chart_labels();
    board(m);
    Rect c = canvas;
    InsetRect(&c, -2, -2);
    pen(2);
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
    /* most faces go without glasses, extras or a beard */
    if (rnd(3))
        m->style[C_GLASSES] = 0;
    if (rnd(3))
        m->style[C_EXTRAS] = 0;
    if (rnd(2))
        m->style[C_FHAIR] = 0;
    if (!m->style[C_HAIR] && rnd(2))
        m->style[C_HAIR] = (uint8_t)(1 + rnd(nstyles[C_HAIR] - 1));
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
    m->style[C_HAIR] = 1;                       /* short: the plain one */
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
            m->style[C_GLASSES] = 0;
        if (rnd(3))
            m->style[C_EXTRAS] = 0;
        if (!m->style[C_HAIR])
            m->style[C_HAIR] = (uint8_t)(1 + rnd(nstyles[C_HAIR] - 1));
    } else {
        m->style[C_HAIR] = 1;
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

/* A Mugshot document: "MUG2", the number of parts, each part's style and
 * offset, then the case number (big-endian). */
static bool write_mug(struct mug *m)
{
    uint8_t buf[6 + 2 * NCAT + 2];
    memcpy(buf, "MUG2", 4);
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
    if ((e != noErr && e != eofErr) || n < 6 || memcmp(buf, "MUG2", 4) || n < 6 + 2 * buf[4] + 2) {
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
    if (p.v >= 330 && p.h >= 78 && p.h < 230)
        return -1;                                  /* the board */
    compose(m);
    int x = p.h - canvas.left, y = p.v - canvas.top;
    if (x < 0 || x >= PW || y < 0 || y >= PH)
        return -1;
    uint8_t who = ((const uint8_t *)Gn(owner_ptr, PW * PH))[y * PW + x];
    return who == 0xff ? -1 : who;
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
    if (!face_memory())
        return 1;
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
