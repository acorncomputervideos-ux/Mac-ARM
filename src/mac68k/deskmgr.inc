/*
 * Desk accessories (included by dispatch.c). Original code, written from
 * Inside Macintosh Volume I ("The Desk Manager", "The Device Manager")
 * and Inside Macintosh: Devices; no Apple code.
 *
 * A desk accessory is a driver: a 'DRVR' resource whose header gives its
 * flags, period, event mask and the offsets of its Open, Prime, Control,
 * Status and Close routines, then its name. Ninefold finds them
 *   - in the application's own resource chain (a 'DRVR' with that name),
 *   - in desk accessory files (type 'dfil', as Font/DA Mover and System 7
 *     made them) in the card's ninefold/Indigo Menu Items folder.
 * AppendResMenu(m, 'DRVR') lists both, so an application's Indigo menu
 * shows them, and OpenDeskAcc opens one by name.
 *
 * An accessory runs inside the application that opened it, as under
 * System 6 without MultiFinder: its code is 68k code in that
 * application's heap, its window is in that application's window list
 * (windowKind its reference number, negative), and it closes when the
 * application quits. Ninefold gives it what the Desk Manager gave:
 *   - Open and Close with the parameter block in A0 and its device
 *     control entry (DCE) in A1; the DCE is in a handle, its dCtlDriver
 *     the 'DRVR' handle (dRAMBased);
 *   - Control calls: accEvent with an event, accRun every dCtlDelay ticks
 *     when it set dNeedTime (from SystemTask, and from every
 *     GetNextEvent and WaitNextEvent), and accCut, accCopy, accPaste,
 *     accClear and accUndo from SystemEdit. Control is called without
 *     noQueueBit, so it returns through JIODone, which points at an RTS;
 *   - the events: update and activate events for its window, and key
 *     events while its window is in front (not Command-keys), go to the
 *     accessory and not to the application; a click in its window is
 *     inSysWindow, and SystemClick handles it (drag, close box, content).
 * The resource file of an accessory from the folder stays open while it
 * is, and is the current resource file during its calls.
 *
 * Not done: dCtlMenu (an accessory's own menu, accMenu and SystemMenu),
 * accCursor, Prime and Status, the unit table (UTableBase), and
 * accessories running in a layer of their own as under System 7.
 */

#define DA_FOLDER_DEFAULT "/boot/ninefold/Indigo Menu Items"
static const char *da_folder = DA_FOLDER_DEFAULT;

void mac68k_set_da_folder(const char *path) { da_folder = path ? path : DA_FOLDER_DEFAULT; }

enum {
    dce_driver = 0, dce_flags = 4, dce_refnum = 24, dce_window = 30, dce_delay = 34, dce_emask = 36, dce_menu = 38,
    dce_size = 40,
    da_pb_size = 50, da_event_at = 50,          /* the parameter block, then an EventRecord */
    accEvent = 64, accRun = 65, accUndo = 68,
    dNeedTime = 0x2000, dRAMBased = 0x40, dOpened = 0x20,
};

/* ---- finding accessories ---- */
struct da_dir { char names[16][VFS_MAX_NAME]; int n; };

static int da_dir_entry(void *ctx, const struct vfs_dirent *e)
{
    struct da_dir *d = ctx;
    if (!e->dir && (e->type == FOUR_CC('d', 'f', 'i', 'l') || e->type == FOUR_CC('A', 'P', 'P', 'L'))
        && d->n < 16 && e->name[0] != '.')
        ksnprintf(d->names[d->n++], VFS_MAX_NAME, "%s", e->name);
    return 0;
}

static struct da_dir *da_scan(void)
{
    static struct da_dir d;
    d.n = 0;
    vfs_list(da_folder, da_dir_entry, &d);
    return &d;
}

/* AppendResMenu's extra names (mm_hooks.res_names): the files' names */
static int da_res_names(ResType type, uint8_t (*names)[256], int max)
{
    if (type != FOUR_CC('D', 'R', 'V', 'R'))
        return 0;
    struct da_dir *d = da_scan();
    int k = 0;
    for (int i = 0; i < d->n && k < max; i++) {
        size_t n = strlen(d->names[i]);
        if (n > 255)
            n = 255;
        names[k][0] = (uint8_t)n;
        memcpy(names[k] + 1, d->names[i], n);
        k++;
    }
    return k;
}

static bool name_is(const uint8_t *p, const char *c)
{
    size_t n = strlen(c);
    if (p[0] != n)
        return false;
    for (size_t i = 0; i < n; i++) {
        int x = p[1 + i], y = (uint8_t)c[i];
        x = x >= 'a' && x <= 'z' ? x - 32 : x;
        y = y >= 'a' && y <= 'z' ? y - 32 : y;
        if (x != y)
            return false;
    }
    return true;
}

static struct mac68k_da *da_by_refnum(struct mac68k_app *app, int16_t ref)
{
    for (int i = 0; i < MAC68K_MAXDA; i++)
        if (app->das[i].dce && app->das[i].refnum == ref)
            return &app->das[i];
    return NULL;
}

static uint32_t da_window(const struct mac68k_da *da) { return rd32(deref(da->dce) + dce_window); }

static struct mac68k_da *da_by_window(struct mac68k_app *app, uint32_t w)
{
    if (!w)
        return NULL;
    for (int i = 0; i < MAC68K_MAXDA; i++)
        if (app->das[i].dce && da_window(&app->das[i]) == w)
            return &app->das[i];
    return NULL;
}

/* ---- calling the driver ---- */
/* Routine `which` (0 Open ... 4 Close) of the header; D0 back */
static int16_t da_call(struct mac68k_app *app, struct mac68k_da *da, int which, uint16_t trap)
{
    uint32_t drvr = deref(da->drvr), dce = deref(da->dce);
    uint16_t off = rd16(drvr + 8 + 2u * (unsigned)which);
    wr16(da->pb + 6, trap);                     /* ioTrap */
    wr16(da->pb + 16, 1);                       /* ioResult: in progress */
    wr16(da->pb + 24, (uint16_t)da->refnum);    /* ioRefNum / ioCRefNum */
    struct regs68 r;
    memcpy(r.r, app->cpu.d, 32);
    memcpy(r.r + 8, app->cpu.a, 32);
    r.r[8] = da->pb, r.r[9] = dce;              /* A0, A1 */
    int16_t cur = CurResFile();
    if (da->resfile > 0)
        UseResFile(da->resfile);
    call68k_with(app, drvr + off, 0, NULL, NULL, 0, &r);
    if (da->resfile > 0)
        UseResFile(cur);
    int16_t err = (int16_t)r.r[0];
    wr16(da->pb + 16, (uint16_t)err);
    return err;
}

static int16_t da_control(struct mac68k_app *app, struct mac68k_da *da, int16_t code, uint32_t param)
{
    wr16(da->pb + 26, (uint16_t)code);          /* csCode */
    wr32(da->pb + 28, param);                   /* csParam */
    return da_call(app, da, 2, 0xA004);         /* _Control, queued: it returns through JIODone */
}

static void da_send_event(struct mac68k_app *app, struct mac68k_da *da, const EventRecord *e)
{
    put_evt(da->pb + da_event_at, e);
    da_control(app, da, accEvent, da->pb + da_event_at);
}

static void da_free(struct mac68k_da *da)
{
    if (da->dce) {
        HUnlock(da->dce);
        DisposeHandle(da->dce);
    }
    if (da->pb)
        DisposePtr(da->pb);
    if (da->drvr) {
        HUnlock(da->drvr);
        if (da->resfile <= 0)
            ReleaseResource(da->drvr);
    }
    if (da->resfile > 0) {
        int16_t cur = CurResFile();
        CloseResFile(da->resfile);
        if (cur != da->resfile)
            UseResFile(cur);
    }
    memset(da, 0, sizeof *da);
}

/* ---- opening and closing ---- */
static int16_t da_open(struct mac68k_app *app, const uint8_t *name)
{
    for (int i = 0; i < MAC68K_MAXDA; i++)          /* open already: forward */
        if (app->das[i].dce && pstr_equal(app->das[i].name, name)) {
            uint32_t w = da_window(&app->das[i]);
            if (w)
                SelectWindow(w);
            return app->das[i].refnum;
        }
    char prog[VFS_MAX_NAME + 40], cn[256];      /* a program there (Note Pad...): the Finder opens it */
    memcpy(cn, name + 1, name[0]);
    cn[name[0]] = 0;
    if (!GetNamedResource(FOUR_CC('D', 'R', 'V', 'R'), name) && ami_path(cn, prog, sizeof prog)) {
        proc_request_open(prog);
        return 0;
    }
    struct mac68k_da *da = NULL;
    int unit = 0;
    for (int i = 0; i < MAC68K_MAXDA && !da; i++)
        if (!app->das[i].dce)
            da = &app->das[i], unit = 12 + i;       /* units 12 on, as the System's accessories had */
    if (!da)
        return 0;
    memset(da, 0, sizeof *da);
    memcpy(da->name, name, 1u + name[0]);
    int16_t cur = CurResFile();
    Handle h = GetNamedResource(FOUR_CC('D', 'R', 'V', 'R'), name);     /* the application's own */
    if (!h) {
        struct da_dir *d = da_scan();
        for (int i = 0; i < d->n && !h; i++) {
            if (!name_is(name, d->names[i]))
                continue;
            char path[512];
            ksnprintf(path, sizeof path, "%s/%s", da_folder, d->names[i]);
            int16_t rf = OpenResFilePath(path);
            if (rf <= 0)
                break;
            UseResFile(rf);
            h = Get1IndResource(FOUR_CC('D', 'R', 'V', 'R'), 1);
            if (h)
                da->resfile = rf;
            else
                CloseResFile(rf);
        }
        UseResFile(cur);
    }
    if (!h || GetHandleSize(h) < 19) {
        da_free(da);
        return 0;
    }
    HLock(h);
    da->drvr = h;
    da->dce = NewHandleClear(dce_size);
    da->pb = NewPtrClear(da_pb_size + 16);
    if (!da->dce || !da->pb) {
        da_free(da);
        return 0;
    }
    HLock(da->dce);
    da->refnum = (int16_t)~unit;
    uint32_t drvr = deref(h), dce = deref(da->dce);
    uint16_t flags = rd16(drvr);
    wr32(dce + dce_driver, h);
    wr16(dce + dce_flags, (uint16_t)((flags & 0xFF00) | dRAMBased));
    wr16(dce + dce_refnum, (uint16_t)da->refnum);
    wr16(dce + dce_delay, rd16(drvr + 2));
    wr16(dce + dce_emask, rd16(drvr + 4));
    wr16(dce + dce_menu, rd16(drvr + 6));
    int16_t err = da_call(app, da, 0, 0xA000);    /* _Open */
    if (err || app->done) {
        say("mac68k: desk accessory %.*s did not open (%d)", name[0], (const char *)name + 1, err);
        da_free(da);
        return 0;
    }
    dce = deref(da->dce);
    wr16(dce + dce_flags, (uint16_t)(rd16(dce + dce_flags) | dOpened));
    da->last_run = TickCount();
    return da->refnum;
}

static void da_close(struct mac68k_app *app, struct mac68k_da *da)
{
    da_call(app, da, 4, 0xA002);                /* _Close: it disposes of its window */
    da_free(da);
}

/* ---- the application's events ---- */
/* accRun for those that asked for time, when their period is up */
static void da_tick(struct mac68k_app *app)
{
    uint32_t now = TickCount();
    for (int i = 0; i < MAC68K_MAXDA; i++) {
        struct mac68k_da *da = &app->das[i];
        if (!da->dce)
            continue;
        uint32_t dce = deref(da->dce);
        if (!(rd16(dce + dce_flags) & dNeedTime) || now - da->last_run < rd16(dce + dce_delay))
            continue;
        da->last_run = now;
        wr32(dce + 26, now);                    /* dCtlCurTicks */
        da_control(app, da, accRun, 0);
    }
}

/* An event GetNextEvent or WaitNextEvent is about to give the
 * application: true when an accessory took it instead. */
static bool da_event(struct mac68k_app *app, const EventRecord *e)
{
    if (!app->das[0].dce && !app->das[1].dce && !app->das[2].dce && !app->das[3].dce)
        return false;
    struct mac68k_da *da = NULL;
    switch (e->what) {
    case updateEvt:
    case activateEvt:
        da = da_by_window(app, e->message);
        break;
    case keyDown:
    case autoKey:
    case keyUp:
        if (e->what != keyUp && (e->modifiers & cmdKey))
            return false;                       /* the application's menus first */
        da = da_by_window(app, FrontWindow());
        break;
    default:
        return false;
    }
    if (!da)
        return false;
    if (rd16(deref(da->dce) + dce_emask) & (1u << e->what))
        da_send_event(app, da, e);
    return true;
}

/* ---- the traps ---- */
/* FUNCTION OpenDeskAcc(deskAccName: Str255): INTEGER */
static void sp_OpenDeskAcc(struct trapctx *t)
{
    ARGS;
    const uint8_t *name = arg_pstr(t, rd32(sp));
    if (t->failed)
        return;
    uint8_t n[256];
    memcpy(n, name, 1u + name[0]);
    POP(4);
    wr16(t->sp, (uint16_t)da_open(t->app, n));
}

/* PROCEDURE CloseDeskAcc(refNum: INTEGER) */
static void sp_CloseDeskAcc(struct trapctx *t)
{
    ARGS;
    struct mac68k_da *da = da_by_refnum(t->app, (int16_t)rd16(sp));
    POP(2);
    if (da)
        da_close(t->app, da);
}

/* PROCEDURE SystemClick(theEvent: EventRecord; theWindow: WindowPtr) */
static void sp_SystemClick(struct trapctx *t)
{
    ARGS;
    uint32_t ev = rd32(sp + 4), w = rd32(sp);
    POP(8);
    struct mac68k_da *da = da_by_window(t->app, w);
    if (!da || !ev)
        return;
    EventRecord e;
    get_evt(ev, &e);
    WindowPtr hitw;
    int16_t part = FindWindowPart(e.where, &hitw);
    if (hitw != w)
        part = inContent;
    if (part == inDrag) {
        Rect lim = { kMenuBarHeight, -32000, 32000, 32000 };
        DragWindow(w, e.where, &lim);
    } else if (part == inGoAway) {
        if (TrackGoAway(w, e.where))
            da_close(t->app, da);
    } else if (w != FrontWindow()) {
        SelectWindow(w);
    } else if (rd16(deref(da->dce) + dce_emask) & (1u << mouseDown)) {
        da_send_event(t->app, da, &e);
    }
}

/* FUNCTION SystemEdit(editCmd: INTEGER): BOOLEAN - true when the front
 * window is an accessory's: it was given accUndo + editCmd */
static void sp_SystemEdit(struct trapctx *t)
{
    ARGS;
    int16_t cmd = (int16_t)rd16(sp);
    struct mac68k_da *da = da_by_window(t->app, FrontWindow());
    if (da && cmd >= 0 && cmd <= 5 && cmd != 1)
        da_control(t->app, da, (int16_t)(accUndo + cmd), 0);
    POP(2);
    wr8(t->sp, da ? 1 : 0);
}

/* PROCEDURE SystemTask */
static void sp_SystemTask(struct trapctx *t)
{
    da_tick(t->app);
    if (t->app->tcp)
        mt_poll(t->app, false);     /* a program waiting on the network in a SystemTask loop hears its ASRs */
}

/* The application ends: its accessories go with it (their windows and
 * memory are its own and go anyway; their files close). */
static void da_free_all(struct mac68k_app *app)
{
    for (int i = 0; i < MAC68K_MAXDA; i++)
        if (app->das[i].dce)
            da_free(&app->das[i]);
}
