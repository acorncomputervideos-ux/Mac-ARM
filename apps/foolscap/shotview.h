#pragma once
/*
 * Foolscap's pictures on the screen and on paper (0.98; original code):
 * part of foolscap.c. Each is kept decoded at the size it is shown at, as
 * many as there is room for.
 */
enum { SEEN = 16, SEEN_MAX = 12 << 20, KNOB = 9 };
static struct { int id, w, h, when; Ptr px; } seen[SEEN];
static int seen_now;

/* A file's pixels at w by h (rows of w), or NULL. */
static const uint32_t *seen_at(int file, int w, int h)
{
    const struct fs_file *f = &fs_files[file];
    int k = -1, total = 0;
    for (int i = 0; i < SEEN; i++) {
        if (seen[i].px && seen[i].id == f->id && seen[i].w == w && seen[i].h == h) {
            seen[i].when = ++seen_now;
            return (uint32_t *)(void *)Gn(seen[i].px, (uint32_t)(w * h * 4));
        }
        total += seen[i].px ? seen[i].w * seen[i].h * 4 : 0;
    }
    for (;;) {                          /* the ones longest unseen go */
        int old = -1;
        k = -1;
        for (int i = 0; i < SEEN; i++)
            if (!seen[i].px)
                k = i;
            else if (old < 0 || seen[i].when < seen[old].when)
                old = i;
        Ptr p = k >= 0 && total + w * h * 4 <= SEEN_MAX ? NewPtr(w * h * 4) : 0;
        if (p) {
            seen[k].px = p;
            break;
        }
        if (old < 0)
            return NULL;
        total -= seen[old].w * seen[old].h * 4;
        DisposePtr(seen[old].px);
        seen[old].px = 0;
    }
    seen[k].id = f->id, seen[k].w = w, seen[k].h = h, seen[k].when = ++seen_now;
    uint32_t *px = (uint32_t *)(void *)Gn(seen[k].px, (uint32_t)(w * h * 4));
    NFPictureInfo info;
    int32_t ref = NFOpenPictureData(fs_art + f->at, f->len, &info);
    if (ref <= 0 || NFCopyPicture(ref, 0, 0, 0, 0, info.width, info.height, px, w, w, h))
        for (int i = 0; i < w * h; i++) /* damaged: a grey crossed box, asked for only once */
            px[i] = __builtin_bswap32(i % w * h / w == i / w || (w - 1 - i % w) * h / w == i / w || i < w || i >= w * h - w || i % w == 0 || i % w == w - 1 ? 0x909098 : 0xe4e4ea);
    if (ref > 0)
        NFClosePicture(ref);
    return px;
}
static int the_shot(void) { return hi() == lo() + 1 && fs.t[lo()] == FS_PIC ? lo() : -1; }     /* the picture that is selected, or -1 */
static void shot_size(int i, int *w, int *h) { fs_shown(i, fs.p[fs_end(i)], w, h); }

/* Into the current port at x, y, with as much of its detail as is any use on paper. */
static void record_shot(int i, int x, int y, int w, int h)
{
    const struct fs_use *u = fs_use_at(i);
    if (!u)
        return;
    const struct fs_file *f = &fs_files[u->file];
    int pw = MIN(f->w, w * 3), ph = MIN(f->h, h * 3);
    pw = MIN(pw, 1600), ph = MIN(ph, 1600);
    NFPictureInfo info;
    struct canvas c;
    GrafPtr port;
    GetPort(&port);
    bool made = cv_new(&c, pw, ph);
    if (!made)
        made = cv_new(&c, pw = MIN(pw, w), ph = MIN(ph, h));
    if (made) {
        int32_t ref = NFOpenPictureData(fs_art + f->at, f->len, &info);
        OSErr e = ref > 0 ? NFCopyPicture(ref, 0, 0, 0, 0, info.width, info.height, cv_px, pw, pw, ph) : paramErr;
        if (ref > 0)
            NFClosePicture(ref);
        cv_use(&app_canvas);
        SetPort(port);
        Rect from = { 0, 0, (int16_t)ph, (int16_t)pw }, to = { (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
        if (!e)
            cv_show(&c, &from, &to);
        NFDisposeGWorld(c.gw);
    } else {
        cv_use(&app_canvas);
        SetPort(port);
    }
}
static void paint_shot(int i, int k, int x, int base, bool screen)
{
    const struct fs_use *u = fs_use_at(i);
    int w, h, y;
    shot_size(i, &w, &h);
    y = base - h;
    if (!screen) {
        record_shot(i, x, y, w, h);
        return;
    }
    const uint32_t *px = u ? seen_at(u->file, w, h) : NULL;
    int y0 = MAX(y, TOP), y1 = MIN(y + h, foot());
    for (int r = y0; r < y1; r++)
        for (int c = MAX(-x, 0); c < w && x + c < W - BAR; c++)
            cv_px[r * W + x + c] = px ? px[(r - y) * w + c] : __builtin_bswap32(0xd8d8e0);
    if (y1 <= y0 || i < lo() || i >= hi())
        return;
    if (the_shot() != i) {              /* among other things selected */
        for (int r = y0; r < y1; r++)
            for (int c = (r & 1); c < w && x + c < W - BAR; c += 2)
                cv_set(x + c, r, 0x5a7ae0);
        return;
    }
    if (dragging == D_SIZE)
        w = size_w, h = size_h, y1 = MIN(y + h, foot());
    for (int c = 0; c < w; c++) {       /* a frame, and a knob at its corner */
        if (y >= TOP && y < foot())
            cv_set(MIN(x + c, W - BAR - 1), y, 0x2f55d4);
        if (y + h - 1 >= TOP && y + h - 1 < foot())
            cv_set(MIN(x + c, W - BAR - 1), y + h - 1, 0x2f55d4);
    }
    for (int r = y0; r < y1; r++)
        cv_set(x, r, 0x2f55d4), cv_set(x + w - 1, r, 0x2f55d4);
    for (int r = y + h - KNOB; r < y + h; r++)
        for (int c = x + w - KNOB; c < x + w; c++)
            if (r >= TOP && r < foot())
                cv_set(c, r, r == y + h - KNOB || r == y + h - 1 || c == x + w - KNOB || c == x + w - 1 ? 0x2f55d4 : 0xffffff);
    (void)k;
}

/* ---- putting one in ---- */
static bool put_shot(int file)
{
    int w = fs_files[file].w, h = fs_files[file].h, most = fs_avail(para_now()), tall = (fs_page.h - 2 * fs_page.margin) * 3 / 4, look = look_now();
    if (w > most)
        h = MAX(h * most / w, 1), w = most;
    if (h > tall)
        w = MAX(w * tall / h, 1), h = tall;
    int u = fs_use(file, w, h);
    if (u < 0)
        return false;
    fs_spare.t[0] = FS_PIC, fs_spare.l[0] = (uint16_t)(look & ~FL_MARK), fs_spare.p[0] = (uint16_t)u;
    put_in(1, 0);
    return true;
}
static int keep_handle(Handle h)
{
    int n = h ? (int)GetHandleSize(h) : 0;
    int f = n && fs_hold(Gn(deref(h), (uint32_t)n), n) ? fs_keep() : -1;
    if (h)
        DisposeHandle(h);
    return f;
}
static int shot_from_pict(Handle t)     /* what Paintbox and other programs copy */
{
    const uint8_t *b = Gn(deref(t), 10);
    int h = (int16_t)(b[6] << 8 | b[7]) - (int16_t)(b[2] << 8 | b[3]), w = (int16_t)(b[8] << 8 | b[9]) - (int16_t)(b[4] << 8 | b[5]);
    struct canvas c;
    if (w < 1 || h < 1)
        return -1;
    if (w > 1600)
        h = MAX(h * 1600 / w, 1), w = 1600;
    if (h > 1600)
        w = MAX(w * 1600 / h, 1), h = 1600;
    if (!cv_new(&c, w, h)) {
        cv_use(&app_canvas);
        return -1;
    }
    cv_rect(0, 0, w, h, 0xffffff);
    Rect r = { 0, 0, (int16_t)h, (int16_t)w };
    SetPort(c.gw);
    ink(0);
    DrawPicture(t, &r);
    Handle png = NFPackPicture(cv_px, w, w, h);
    NFDisposeGWorld(c.gw);
    cv_use(&app_canvas);
    SetPort(app_win);
    return keep_handle(png);
}
static void shot_scrap(int i)
{
    int w, h;
    shot_size(i, &w, &h);
    Rect r = { 0, 0, (int16_t)h, (int16_t)w };
    SetPort(app_canvas.gw);
    PicHandle p = OpenPicture(&r);
    if (p) {
        ClipRect(&r);
        record_shot(i, 0, 0, w, h);
        ClosePicture();
        Rect all = { 0, 0, H, W };
        ClipRect(&all);
        int n = (int)GetHandleSize(p);
        if (n > 100)
            PutScrap(n, FOUR_CC('P', 'I', 'C', 'T'), deref(p));
        KillPicture(p);
    }
    SetPort(app_win);
}
static void put_file(const FSSpec *f)   /* PNG and JPEG go in as they are, others as a PNG */
{
    int16_t ref;
    int32_t n = 0;
    int file = -1, w, h;
    bool jpeg, full = false;
    NFSetBusy(true);
    if (!FSpOpenDF(f, fsRdPerm, &ref)) {
        GetEOF(ref, &n);
        full = n > big_n;
        OSErr e = full ? memFullErr : FSRead(ref, &n, big);
        FSClose(ref);
        if ((!e || e == eofErr) && fs_is_art((uint8_t *)big, n, &w, &h, &jpeg)) {
            full = !fs_hold(big, n);
            file = full ? -1 : fs_keep();
        } else if (!e || e == eofErr) {
            NFPictureInfo info;
            int32_t pic = NFOpenPictureData(big, n, &info);
            struct canvas c;
            if (pic > 0) {
                w = info.width, h = info.height;
                if (w > 1600)
                    h = MAX(h * 1600 / w, 1), w = 1600;
                if (h > 1600)
                    w = MAX(w * 1600 / h, 1), h = 1600;
                if (cv_new(&c, w, h)) {
                    if (!NFCopyPicture(pic, 0, 0, 0, 0, info.width, info.height, cv_px, w, w, h))
                        file = keep_handle(NFPackPicture(cv_px, w, w, h));
                    NFDisposeGWorld(c.gw);
                }
                cv_use(&app_canvas);
                NFClosePicture(pic);
            }
        }
    }
    NFSetBusy(false);
    app_dirty = true;
    if (file < 0 || !put_shot(file))
        say(full ? "There is not enough room left in this document for that picture." : "Foolscap can put in JPEG, PNG, GIF, WebP, SVG and BMP pictures. That file is not one it can read.");
}

/* ---- changing one ---- */
static void resize_shot(int i, int w, int h)
{
    const struct fs_use *u = fs_use_at(i);
    int most = fs_avail(fs.p[fs_end(i)]), tall = fs_page.h - 2 * fs_page.margin;
    if (!u)
        return;
    if (w > most)
        h = MAX(h * most / w, 1), w = most;
    if (h > tall)
        w = MAX(w * tall / h, 1), h = tall;
    int to = fs_use(u->file, w, h);
    fs_take(i, 1);
    fs_spare.p[0] = (uint16_t)to;
    if (to >= 0 && to != fs.p[i] && fs_put(i, 1, &fs_spare, 1, 0)) {
        done(i + 1);
        anchor = i;
    }
}
static void move_shot(int i, int to)    /* in one change: what is between goes along by one place */
{
    if (to == i || to == i + 1)
        return;
    int a = MIN(i, to), b = MAX(i + 1, to), n = b - a;
    fs_take(a, n);
    char t = fs.t[i];
    uint16_t l = fs.l[i], p = fs.p[i];
    int from = i - a, dest = to > i ? n - 1 : 0;
    if (dest > from) {
        memmove(fs_spare.t + from, fs_spare.t + from + 1, (size_t)(dest - from));
        memmove(fs_spare.l + from, fs_spare.l + from + 1, (size_t)(dest - from) * 2);
        memmove(fs_spare.p + from, fs_spare.p + from + 1, (size_t)(dest - from) * 2);
    } else {
        memmove(fs_spare.t + 1, fs_spare.t, (size_t)from);
        memmove(fs_spare.l + 1, fs_spare.l, (size_t)from * 2);
        memmove(fs_spare.p + 1, fs_spare.p, (size_t)from * 2);
    }
    fs_spare.t[dest] = t, fs_spare.l[dest] = l, fs_spare.p[dest] = p;
    if (fs_put(a, n, &fs_spare, n, 0)) {
        done(a + dest + 1);
        anchor = a + dest;
    }
}
static void shot_command(int item)
{
    StandardFileReply r;
    int i = the_shot();
    if (item == I_PUT) {
        StandardGetFile(NULL, -1, NULL, &r);
        if (r.sfGood)
            put_file(&r.sfFile);
        return;
    }
    const struct fs_use *u = i >= 0 ? fs_use_at(i) : NULL;
    if (!u)
        return;
    const struct fs_file *f = &fs_files[u->file];
    if (item == I_ACTUAL || item == I_HALF) {
        int k = item == I_HALF ? 2 : 1;
        resize_shot(i, MAX(f->w / k, 4), MAX(f->h / k, 4));
    } else if (item == I_WIDE) {
        int w = fs_avail(fs.p[fs_end(i)]);
        resize_shot(i, w, MAX((int)((int64_t)f->h * w / f->w), 1));
    } else if (item == I_SAVE) {
        uint8_t q[40], name[32];
        StandardPutFile(nf_pstr(q, "Save the picture as:"), nf_pstr(name, f->jpeg ? "Picture.jpg" : "Picture.png"), &r);
        if (r.sfGood && app_write(&r.sfFile, fs_art + f->at, f->len, FOUR_CC('N', 'f', 'L', 'x'), f->jpeg ? FOUR_CC('J', 'P', 'E', 'G') : FOUR_CC('P', 'N', 'G', 'f')))
            say("The picture could not be saved there.");
    }
}

/* ---- the mouse on one ---- */
static int spot(int x, int y);
static int grab_x, grab_y, grab_w, grab_h;      /* the picture's corner in the window and its size, or where it was taken hold of */
static bool press_shot(int x, int y)
{
    int p = MIN(MAX((y + scroll - TOP - GUTTER) / (fs_page.h + GUTTER), 0), fs_pages - 1);
    for (int k = first_line(p); k < fs_nlines && fs_lines[k].page == p; k++) {
        const struct fs_line *l = &fs_lines[k];
        int top = page_y(p) + l->y;
        if (y < top || y >= top + l->h)
            continue;
        for (int i = l->from, to = fs_to(k); i < to; i++) {
            int w, h, px;
            if (fs.t[i] != FS_PIC)
                continue;
            shot_size(i, &w, &h);
            px = page_x() + fs_page.margin + fs_along(k, i, 0);
            int py = top + l->asc - h;
            if (x < px || x >= px + w || y < py || y >= py + h)
                continue;
            bool was = the_shot() == i;
            anchor = i, caret = i + 1;
            next_look = goal = -1;
            fs_seal();
            grab_w = size_w = w, grab_h = size_h = h;
            if (was && x >= px + w - KNOB - 3 && y >= py + h - KNOB - 3) {
                dragging = D_SIZE;
                grab_x = px, grab_y = py;
            } else {
                dragging = D_MOVE;
                grab_x = x, grab_y = y;
                drop_at = -1;
            }
            ksnprintf(note, sizeof note, "%d by %d. Drag its corner to size it, or drag it elsewhere", w, h);
            return true;
        }
    }
    return false;
}
static void drag_shot(int x, int y)
{
    if (dragging == D_SIZE) {           /* the further of the two ways, in proportion */
        int i = the_shot(), most = i >= 0 ? fs_avail(fs.p[fs_end(i)]) : grab_w, w = MAX(x - grab_x + 3, (y - grab_y + 3) * grab_w / grab_h);
        size_w = MIN(MAX(w, 12), most);
        size_h = MAX(size_w * grab_h / grab_w, 4);
        ksnprintf(note, sizeof note, "%d by %d", size_w, size_h);
    } else if (drop_at >= 0 || ABS(x - grab_x) + ABS(y - grab_y) > 5) {
        drop_at = spot(x, y);
    }
}
static void release_shot(int x, int y)
{
    int i = the_shot(), to = drop_at, was = dragging;
    (void)x, (void)y;
    dragging = D_NONE;
    drop_at = -1;
    app_dirty = true;
    if (i < 0)
        return;
    if (was == D_SIZE && size_w != grab_w)
        resize_shot(i, size_w, size_h);
    else if (was == D_MOVE && to >= 0)
        move_shot(i, to);
}

/* ---- files dropped from the Finder ---- */
static bool dropped(DragRef drag, int which, FSSpec *f)
{
    uint16_t items = 0;
    ItemReference item;
    uint8_t hf[80];
    int32_t size = sizeof hf;
    CountDragItems(drag, &items);
    if (which > items || GetDragItemReferenceNumber(drag, (uint16_t)which, &item) || GetFlavorData(drag, item, flavorTypeHFS, hf, &size, 0) || size != (int32_t)sizeof hf)
        return false;
    f->vRefNum = (int16_t)(hf[10] << 8 | hf[11]);
    f->parID = (int32_t)((uint32_t)hf[12] << 24 | (uint32_t)hf[13] << 16 | (uint32_t)hf[14] << 8 | hf[15]);
    memcpy(f->name, hf + 16, sizeof f->name);
    return true;
}
static OSErr track_shot(DragTrackingMessage msg, WindowPtr w, void *refcon, DragRef drag)
{
    FSSpec f;
    (void)refcon;
    if (w != app_win)
        return noErr;
    if (msg == kDragTrackingEnterWindow && dropped(drag, 1, &f)) {
        Rect r;
        SetPort(w);
        GetPortRect(&r);
        RgnHandle g = NewRgn();
        RectRgn(g, &r);
        ShowDragHilite(drag, g, true);
        DisposeRgn(g);
    } else if (msg == kDragTrackingLeaveWindow) {
        HideDragHilite(drag);
    }
    return noErr;
}
static FSSpec fallen[8];                /* put in when the drag is over */
static int nfallen;
static Point fell;
static OSErr receive_shot(WindowPtr w, void *refcon, DragRef drag)
{
    (void)refcon;
    if (w != app_win || !dropped(drag, 1, &fallen[0]))
        return dragNotAcceptedErr;
    for (nfallen = 1; nfallen < 8 && dropped(drag, nfallen + 1, &fallen[nfallen]); nfallen++)
        ;
    GetDragMouse(drag, &fell, 0);
    SetPort(w);
    GlobalToLocal(&fell);
    return noErr;
}
static void land(void)                  /* what was dropped */
{
    int n = nfallen;
    if (!n)
        return;
    nfallen = 0;
    if (fell.v >= TOP && fell.v < foot())
        go(spot(fell.h, fell.v), false);
    for (int i = 0; i < n; i++)
        put_file(&fallen[i]);
}
