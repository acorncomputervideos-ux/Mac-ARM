/*
 * Save as Application (1.0; original code): the project becomes a program
 * with an icon. Its code is Tinker's own data fork; its resource fork is
 * made here (Inside Macintosh: More Macintosh Toolbox, chapter 1).
 */
struct rf { char *d; int n, cap; struct { uint32_t type; int16_t id; int at, len; } r[48]; int nr; bool full; };
static void rf_raw(struct rf *f, const void *p, int n)
{
    if (f->n + n > f->cap) {
        f->full = true;
        return;
    }
    if (p)
        memcpy(f->d + f->n, p, (size_t)n);
    else
        memset(f->d + f->n, 0, (size_t)n);
    f->n += n;
}
static void rf_put(struct rf *f, uint32_t v, int bytes)
{
    uint8_t b[4];
    for (int i = 0; i < bytes; i++)
        b[i] = (uint8_t)(v >> 8 * (bytes - 1 - i));
    rf_raw(f, b, bytes);
}
static void rf_set(struct rf *f, int at, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes && at + i < f->cap; i++)
        f->d[at + i] = (char)(v >> 8 * (bytes - 1 - i));
}
static void rf_open(struct rf *f, uint32_t type, int id)      /* what is put next is its data */
{
    if (f->nr >= (int)ARRAY_SIZE(f->r)) {
        f->full = true;
        return;
    }
    while (f->n & 3)
        rf_put(f, 0, 1);
    f->r[f->nr].type = type;
    f->r[f->nr].id = (int16_t)id;
    f->r[f->nr].at = f->n;
    rf_put(f, 0, 4);
}
static void rf_shut(struct rf *f)
{
    int k = f->nr++;
    f->r[k].len = f->n - f->r[k].at - 4;
    rf_set(f, f->r[k].at, (uint32_t)f->r[k].len, 4);
}
static void rf_add(struct rf *f, uint32_t type, int id, const void *p, int n)
{
    rf_open(f, type, id);
    rf_raw(f, p, n);
    rf_shut(f);
}
static void rf_pstr(struct rf *f, const char *s)
{
    int n = MIN((int)strlen(s), 255);
    rf_put(f, (uint32_t)n, 1);
    rf_raw(f, s, n);
}
static void rf_finish(struct rf *f)     /* the header is the first 256 bytes, kept free */
{
    while (f->n & 3)
        rf_put(f, 0, 1);
    int map = f->n, ntypes = 0, first[48], count[48];
    for (int i = 0; i < f->nr; i++) {
        int k = 0;
        while (k < ntypes && f->r[first[k]].type != f->r[i].type)
            k++;
        if (k == ntypes) {
            first[ntypes] = i;
            count[ntypes++] = 0;
        }
        count[k]++;
    }
    int len = 28 + 2 + 8 * ntypes + 12 * f->nr;
    for (int pass = 0; pass < 2; pass++) {
        if (!pass)
            rf_raw(f, NULL, 16);        /* a copy of the header */
        int at = pass ? 0 : map;
        rf_set(f, at, 256, 4);
        rf_set(f, at + 4, (uint32_t)map, 4);
        rf_set(f, at + 8, (uint32_t)(map - 256), 4);
        rf_set(f, at + 12, (uint32_t)len, 4);
    }
    rf_raw(f, NULL, 8);
    rf_put(f, 28, 2);                   /* where the types are, and the names (none) */
    rf_put(f, (uint32_t)len, 2);
    rf_put(f, (uint32_t)(ntypes - 1), 2);
    for (int k = 0, at = 2 + 8 * ntypes; k < ntypes; at += 12 * count[k++]) {
        rf_put(f, f->r[first[k]].type, 4);
        rf_put(f, (uint32_t)(count[k] - 1), 2);
        rf_put(f, (uint32_t)at, 2);
    }
    for (int k = 0; k < ntypes; k++)
        for (int i = 0; i < f->nr; i++)
            if (f->r[i].type == f->r[first[k]].type) {
                rf_put(f, (uint16_t)f->r[i].id, 2);
                rf_put(f, 0xffff, 2);
                rf_put(f, (uint32_t)(f->r[i].at - 256), 4);
                rf_put(f, 0, 4);
            }
}

/* The icon in its several kinds, from 32 x 32 pixels: 0 clear, else a colour's number. */
static uint32_t cube(int i)             /* the 256 colours old icons have: a 6 x 6 x 6 cube from white, then black */
{
    return i >= 215 ? 0 : (uint32_t)((5 - i / 36) * 51) << 16 | (uint32_t)((5 - i / 6 % 6) * 51) << 8 | (uint32_t)((5 - i % 6) * 51);
}
static int cube_near(uint32_t c)
{
    int r = 5 - (int)((c >> 16 & 255) + 25) / 51, g = 5 - (int)((c >> 8 & 255) + 25) / 51, b = 5 - (int)((c & 255) + 25) / 51;
    int i = r * 36 + g * 6 + b;
    return cube(i) || i == 0 ? i : 255;
}
static void rf_icon(struct rf *f, int id, const uint8_t *px)
{
    uint8_t icon[256] = { 0 };
    rf_open(f, FOUR_CC('i', 'c', 'l', '8'), id);
    for (int i = 0; i < 1024; i++) {
        uint32_t c = px[i] ? p_palette[px[i]] : 0xffffff;
        int x = i % 32, y = i / 32;
        bool edge = px[i] && (!x || !y || x == 31 || y == 31 || !px[i - 1] || !px[i + 1] || !px[i - 32] || !px[i + 32]);
        rf_put(f, px[i] ? (uint32_t)cube_near(c) : 0, 1);
        if (px[i])
            icon[128 + i / 8] |= (uint8_t)(0x80 >> i % 8);
        if (edge || (px[i] && dark(c)))
            icon[i / 8] |= (uint8_t)(0x80 >> i % 8);
    }
    rf_shut(f);
    rf_add(f, FOUR_CC('I', 'C', 'N', '#'), id, icon, 256);
    rf_open(f, FOUR_CC('i', 'l', '3', '2'), id);
    for (int ch = 16; ch >= 0; ch -= 8)
        for (int i = 0; i < 1024; i++) {
            if (i % 128 == 0)
                rf_put(f, 127, 1);      /* 128 as they are follow */
            rf_put(f, px[i] ? p_palette[px[i]] >> ch & 255 : 0, 1);
        }
    rf_shut(f);
    rf_open(f, FOUR_CC('l', '8', 'm', 'k'), id);
    for (int i = 0; i < 1024; i++)
        rf_put(f, px[i] ? 255 : 0, 1);
    rf_shut(f);
}
static void icon_pixels(uint8_t *px)    /* from the first picture; without one, a plain window */
{
    if (P.npic) {
        const struct pic *p = &P.pic[0];
        for (int i = 0; i < 1024; i++)
            px[i] = p->px[(i / 32) * p->h / 32 * p->w + (i % 32) * p->w / 32];
        return;
    }
    for (int i = 0; i < 1024; i++) {
        int x = i % 32, y = i / 32;
        bool in = x >= 2 && x < 30 && y >= 4 && y < 28, edge = in && (x == 2 || x == 29 || y == 4 || y == 27);
        px[i] = (uint8_t)(!in ? 0 : edge ? 1 : y < 10 ? 35 : (x - 16) * (x - 16) + (y - 18) * (y - 18) < 26 ? 15 : 7);
    }
}
static OSType creator_of(const char *s) /* a code of its own for each name, so that each has its icon */
{
    static const char set[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
    uint32_t h = 2166136261u;
    for (; *s; s++)
        h = (h ^ (uint8_t)*s) * 16777619u;
    OSType c = 'T';
    for (int i = 0; i < 3; i++, h /= sizeof set - 1)
        c = c << 8 | (uint8_t)set[h % (sizeof set - 1)];
    return c;
}

/* NULL, or what went wrong. */
static const char *app_file(const FSSpec *spec)
{
    static char why[120];
    const char *bad = NULL;
    FSSpec me;
    int16_t from = 0, to = 0;
    int size = p_save(NULL, 0), sounds = 0;
    for (int i = 0; i < 10; i++) {
        Handle h = GetResource(FOUR_CC('s', 'n', 'd', ' '), (int16_t)(300 + i));
        sounds += h ? GetHandleSize(h) + 8 : 0;
    }
    struct rf *f = tl_get(sizeof *f);
    if (!f)
        return "There isn't enough memory.";
    memset(f, 0, sizeof *f);
    f->cap = size + sounds + 24000;
    f->d = tl_get((size_t)f->cap);
    if (!f->d) {
        tl_free(f);
        return "There isn't enough memory.";
    }
    OSType sig = creator_of(P.title);
    rf_raw(f, NULL, 256);
    rf_open(f, FOUR_CC('T', 'I', 'N', 'K'), 128);
    if (f->n + size <= f->cap)
        p_save(f->d + f->n, size);
    f->n += size;
    rf_put(f, 0, 1);
    rf_shut(f);
    rf_open(f, FOUR_CC('S', 'I', 'Z', 'E'), -1);
    rf_put(f, 0x40, 2);
    rf_put(f, 16u << 20, 4);
    rf_put(f, 16u << 20, 4);
    rf_shut(f);
    rf_open(f, FOUR_CC('v', 'e', 'r', 's'), 1);
    rf_put(f, 0x01008000, 4);
    rf_put(f, 0, 2);
    rf_pstr(f, "1.0");
    rf_pstr(f, "1.0, made with Tinker");
    rf_shut(f);
    rf_open(f, FOUR_CC('B', 'N', 'D', 'L'), 128);
    rf_put(f, sig, 4);
    rf_put(f, 1, 4);                    /* its version, 0; two types, less one */
    rf_put(f, FOUR_CC('I', 'C', 'N', '#'), 4);
    rf_put(f, 0, 4);
    rf_put(f, 128, 2);
    rf_put(f, FOUR_CC('F', 'R', 'E', 'F'), 4);
    rf_put(f, 0, 4);
    rf_put(f, 128, 2);
    rf_shut(f);
    rf_open(f, FOUR_CC('F', 'R', 'E', 'F'), 128);
    rf_put(f, FOUR_CC('A', 'P', 'P', 'L'), 4);
    rf_put(f, 0, 3);
    rf_shut(f);
    uint8_t *px = tl_get(1024);
    if (px) {
        icon_pixels(px);
        rf_icon(f, 128, px);
        tl_free(px);
    }
    rf_open(f, sig, 0);
    rf_pstr(f, P.title);
    rf_shut(f);
    for (int i = 0; i < 10; i++) {
        Handle h = GetResource(FOUR_CC('s', 'n', 'd', ' '), (int16_t)(300 + i));
        if (h) {
            uint32_t n = (uint32_t)GetHandleSize(h);
            HLock(h);
            rf_add(f, FOUR_CC('s', 'n', 'd', ' '), 300 + i, (void *)HandleBytes(h), (int)n);
            HUnlock(h);
        }
    }
    rf_finish(f);

    OSErr e = f->full ? memFullErr : NFMyFile(&me);
    char *b = tl_get(65536);
    if (!e && !b)
        e = memFullErr;
    if (!e)
        e = FSpOpenDF(&me, fsRdPerm, &from);
    if (!e) {
        OSErr c = FSpCreate(spec, sig, FOUR_CC('A', 'P', 'P', 'L'), smSystemScript);
        FInfo info;
        if (c == dupFNErr && !FSpGetFInfo(spec, &info)) {
            info.fdType = FOUR_CC('A', 'P', 'P', 'L');
            info.fdCreator = sig;
            c = FSpSetFInfo(spec, &info);
        }
        e = c ? c : FSpOpenDF(spec, fsRdWrPerm, &to);
        int32_t all = 0;
        while (!e) {
            int32_t n = 65536;
            OSErr r = FSRead(from, &n, b);
            if (n > 0)
                e = FSWrite(to, &n, b), all += n;
            if (r || n <= 0) {
                e = e ? e : r == eofErr ? noErr : r;
                break;
            }
        }
        if (!e)
            e = SetEOF(to, all);
        if (to)
            FSClose(to);
        FSClose(from);
        if (!e && !(e = FSpOpenRF(spec, fsRdWrPerm, &to))) {
            int32_t n = f->n;
            e = FSWrite(to, &n, f->d);
            if (!e)
                e = SetEOF(to, f->n);
            FSClose(to);
        }
    }
    if (b)
        tl_free(b);
    tl_free(f->d);
    tl_free(f);
    if (e) {
        ksnprintf(why, sizeof why, "The application couldn't be saved (error %d).", e);
        bad = why;
    }
    return bad;
}
