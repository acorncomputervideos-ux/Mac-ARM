/*
 * The Notification Manager for 68k programs (0.60) - clean-room, after
 * Inside Macintosh: Processes, chapter 5 ("Notification Manager"); trap
 * numbers and the record's layout from the Multiversal Interfaces
 * (NMInstall $A05E, NMRemove $A05F; NMRec).
 *
 * NMRec: qLink (4), qType (2), nmFlags (2), nmPrivate (4), nmReserved (2),
 * nmMark (2), nmIcon (4), nmSound (4), nmStr (4), nmResp (4), nmRefCon (4).
 *
 *  - NMInstall (A0 the record) wants qType nmType (8), else nmTypErr
 *    (-299). The request's sound plays: nmSound -1 the system alert
 *    sound, else a handle to an 'snd ' (0: none). nmMark not 0 marks the
 *    program in the Application menu; nmIcon, a handle to a small icon
 *    ('SICN'), alternates with the Application menu's title; nmStr, if not
 *    NULL, is shown in an alert.
 *  - When that is done (the alert dismissed, or at once with none),
 *    nmResp is called, Pascal-style with the record as its parameter;
 *    nmResp -1 instead takes the request out, as NMRemove would; 0:
 *    nothing. The mark and the icon stay until NMRemove.
 *  - NMRemove takes it out: nmTypErr for a record whose qType isn't
 *    nmType.
 *
 * What is Ninefold's own: NMRemove of a record that isn't installed gives
 * qErr (-1), as the other queues' removals do; the book doesn't say. Any
 * nmMark that isn't 0 marks the program itself (the book's other values
 * name a desk accessory, which Ninefold's open in the program's own
 * world). The alert is the desktop's, with an OK button; the response,
 * like the Time Manager's tasks (timemgr.inc), runs between the program's
 * instructions, after a trap or when its run loop polls. At most NM_MAX
 * requests per program.
 */

#define NM_MAX 8
#define nmType 8
#define nmTypErr (-299)

struct mac68k_nm {
    struct { uint32_t rec; int id; bool answered; } r[NM_MAX];
};

static struct mac68k_nm *nm_get(struct mac68k_app *app)
{
    if (!app->nm) {
#ifdef HOST_TEST
        app->nm = malloc(sizeof *app->nm);
#else
        app->nm = kmalloc(sizeof *app->nm);
#endif
        if (app->nm)
            memset(app->nm, 0, sizeof *app->nm);
    }
    return app->nm;
}

static void nm_free(struct mac68k_app *app)
{
    if (app->nm && mac68k_hooks.nm_remove)
        for (int i = 0; i < NM_MAX; i++)
            if (app->nm->r[i].rec)
                mac68k_hooks.nm_remove(app->nm->r[i].id);
#ifdef HOST_TEST
    free(app->nm);
#else
    if (app->nm)
        kfree(app->nm);
#endif
    app->nm = NULL;
}

static int nm_slot(struct mac68k_nm *N, uint32_t rec)
{
    for (int i = 0; i < NM_MAX; i++)
        if (N->r[i].rec == rec)
            return i;
    return -1;
}

static void nm_take_out(struct mac68k_nm *N, int i)
{
    if (mac68k_hooks.nm_remove && N->r[i].id)
        mac68k_hooks.nm_remove(N->r[i].id);
    N->r[i].rec = 0;
    N->r[i].id = 0;
}

static void os_notify(struct mac68k_app *app, uint16_t w)
{
    struct m68k_cpu *c = &app->cpu;
    uint32_t rec = c->a[0];
    if (!ok_range(rec, 36)) {
        end_app(app, "it gave the Notification Manager a request outside its memory");
        return;
    }
    if (rd16(rec + 4) != nmType) {
        set_d0(c, nmTypErr);
        return;
    }
    struct mac68k_nm *N = nm_get(app);
    if (!N) {
        set_d0(c, -108);                                /* memFullErr */
        return;
    }
    int i = nm_slot(N, rec);
    if ((w & 0xff) == 0x5F) {                           /* NMRemove */
        if (i < 0) {
            set_d0(c, -1);                              /* qErr */
            return;
        }
        nm_take_out(N, i);
        set_d0(c, 0);
        return;
    }
    if (i >= 0)                                         /* again: posted anew */
        nm_take_out(N, i);
    else if ((i = nm_slot(N, 0)) < 0) {
        end_app(app, "it gave the Notification Manager more than %d requests", NM_MAX);
        return;
    }
    /* the sound */
    uint32_t snd = rd32(rec + 20);
    if (snd == 0xFFFFFFFFu)
        SysBeep(30);
    else if (snd && deref(snd) && GetHandleSize(snd) > 0)
        SndPlay(0, snd, false);
    /* the mark, the icon and the alert: the Process Manager's */
    uint8_t sicn[32];
    const uint8_t *icon = NULL;
    uint32_t ih = rd32(rec + 16);
    if (ih && deref(ih) && GetHandleSize(ih) >= 32) {
        memcpy(sicn, G(deref(ih)), 32);
        icon = sicn;
    }
    char text[256];
    const char *say_it = NULL;
    uint32_t str = rd32(rec + 24);
    if (str && ok_range(str, 1) && ok_range(str, 1 + rd8(str))) {
        int n = rd8(str);
        memcpy(text, G(str + 1), (size_t)n);
        text[n] = 0;
        say_it = text;
    }
    int id = 0;
    if (mac68k_hooks.nm_post)
        id = mac68k_hooks.nm_post(pm_current(), rd16(rec + 14) != 0, icon, say_it);
    N->r[i].rec = rec;
    N->r[i].id = id;
    N->r[i].answered = false;
    set_d0(c, 0);
}

/* Responses due: a request whose alert is done (or that has none). */
static void nm_poll(struct mac68k_app *app)
{
    struct mac68k_nm *N = app->nm;
    if (!N || app->depth)
        return;
    for (int i = 0; i < NM_MAX && !app->done; i++) {
        uint32_t rec = N->r[i].rec;
        if (!rec || N->r[i].answered)
            continue;
        if (mac68k_hooks.nm_alert_done && !mac68k_hooks.nm_alert_done(N->r[i].id))
            continue;
        N->r[i].answered = true;
        uint32_t resp = rd32(rec + 28);
        if (resp == 0xFFFFFFFFu) {
            nm_take_out(N, i);
        } else if (resp && ok_range(resp, 2)) {
            uint32_t arg = rec;
            static const uint8_t size = 4;
            call68k(app, resp, 0, &arg, &size, 1);
        }
    }
}
