/*
 * Process Manager: native applications beside the Finder (see process.h).
 * Original code.
 *
 * A classic 68k application (docs/MAC68K.md) is a process like any other:
 * its process runs the 68k interpreter on the process's own stack, and
 * the interpreter calls the native Toolbox for each A-line trap, so when
 * the 68k code asks for an event, the Event Manager gives control back
 * here exactly as it does for a native application.
 *
 * All processes run on the desktop's kernel thread. Process 0 is the
 * Finder (the desktop's own code, on the thread's stack); each
 * application has a stack of its own, and context_switch moves between
 * them. Control changes hands only in proc_wait, which the Event Manager
 * calls whenever it would wait for input:
 *
 *   - an application that would wait (WaitNextEvent with nothing for it,
 *     or a GetNextEvent loop that has run for SLICE_US) gives control
 *     back to the Finder, noting when it wants to run again;
 *   - the Finder, when it would wait, first runs each application that
 *     has an event waiting or whose time has come, and only then sleeps
 *     the thread until input arrives or the next application is due.
 */
#include "toolbox/tabkeys.h"
#include "toolbox/process.h"
#include "toolbox/indigomenu.h"
#include "toolbox/scrap.h"
#include "toolbox/picture.h"
#include "toolbox/kchr.h"
#include "toolbox/nfabi.h"
#include "toolbox/memory.h"
#include "toolbox/resource.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/eventmgr.h"
#include "toolbox/windows.h"
#include "toolbox/menus.h"
#include "toolbox/controls.h"
#include "toolbox/textedit.h"
#include "toolbox/dialogs.h"
#include "toolbox/icons.h"
#include "toolbox/filemgr.h"
#include "toolbox/nffiles.h"
#include "toolbox/nfaevents.h"
#include "toolbox/sound.h"
#include "toolbox/speak.h"
#include "toolbox/nfsys.h"
#include "toolbox/spell.h"
#include "toolbox/nf3d.h"
#include "toolbox/nfnet.h"
#include "toolbox/nfstore.h"
#include "toolbox/nfhelp.h"
#include "toolbox/nfdrag.h"
#include "mac68k/mac68k.h"
#include "elfload.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"
#include "sched.h"
#include "mutex.h"
#include "report.h"
#include "events.h"
#include "percpu.h"
#include "cache.h"
#include "errors.h"

#define APP_STACK   (256 * 1024)
#define HEAP_DEFAULT (1024 * 1024)      /* a native application's heap, without a SIZE resource */
#define HEAP_MIN    (128 * 1024)
#define HEAP_MAX    (56 * 1024 * 1024)
#define HEAP_SMALLER (16 * 1024 * 1024)
#define SLICE_US    20000               /* an application that never waits yields this often */
#define MAX_OWNED   128

/* Native programs' menu bars: their Indigo menu (the first) lists the
 * Indigo Menu Items, and choosing one of those opens it (indigomenu.c). */
static int16_t today_n, today_bad;
static char today_badly[32];
static void nf_SetMenuBar(Handle list)
{
    SetMenuBar(list);
    if (list && rd16(deref(list)))
        ami_extend(rd32(deref(list) + 2));
}

static int32_t nf_MenuSelect(Point start)
{
    int32_t r = MenuSelect(start);
    return ami_choose(r) ? 0 : r;
}

/* The table native applications call through (nfapi.h: append only). */
#define NF_API(n) (const void *)n,
#define SetMenuBar nf_SetMenuBar
#define MenuSelect nf_MenuSelect
static const void *const nf_table[] = {
#include "toolbox/nfapi.h"
};
#undef SetMenuBar
#undef MenuSelect
#undef NF_API

/* Files and programs the Finder has been asked to open */
static char open_req[4][256];
static int open_req_n;

void proc_request_open(const char *path)
{
    if (open_req_n < 4 && strlen(path) < sizeof open_req[0])
        ksnprintf(open_req[open_req_n++], sizeof open_req[0], "%s", path);
}

bool proc_take_open_request(char *path, int cap)
{
    if (!open_req_n)
        return false;
    ksnprintf(path, (size_t)cap, "%s", open_req[0]);
    memmove(open_req[0], open_req[1], sizeof open_req[0] * (size_t)--open_req_n);
    return true;
}

struct process {
    bool used, done, crashed;
    char name[64];
    char path[256];
    struct context ctx;                 /* while it is not running */
    uint8_t *stack;
    struct elf_image img;
    struct mac68k_app *m68k;            /* a 68k application: its CPU and A5 world; NULL: native */
    struct nf_api api;
    int16_t resfile;                    /* its resource fork, -1: none */
    int16_t curres;                     /* CurResFile while it is not running */
    GrafPtr port;                       /* its port while it is not running */
    Handle mbar;                        /* its menu list while it is not in front */
    uint64_t wake_us;                   /* runs again at (or on an event) */
    bool hidden;                        /* Hide in the Application menu */
    struct icon32 *icon;                /* its icon, once asked for (proc_icon) */
    struct fm_proc fm;                  /* a native application's open files and default folder */
    THz zone;                           /* a native application's heap; 0: the system zone */
    Ptr zone_blk;                       /* the system-zone block it is in */
    uint32_t heap_size;                 /* its size */
    struct nf_ae ae;                    /* a native application's Apple events */
    char why[120];                      /* how it crashed */
    uint64_t run_ticks;                 /* the desktop thread's, while it was running */
    uint32_t used_at;                   /* when it last came to the front, counted */
    bool bar_hidden;                    /* a native application hid the menu bar (HideMenuBar) */
    bool hung;                          /* it has not asked for an event for HUNG_US: the others run in between */
    int opener;                         /* the program in front when it was started */
    uint32_t serial, opener_serial;     /* (a place in the table is used again) */
    volatile bool kill;                 /* Force Quit: gone at the Finder's next turn */
    uint64_t started_us;
    uint64_t at[3];                     /* where it was when it crashed, or was last stopped: PC, x30, x29 (2.3) */
    uint32_t esr;
    uint64_t far;
    bool stuck;                         /* it was not answering when it was told to go */
};

static struct process procs[MAX_PROCESSES];
static int cur, front;
static int asking = -1;                 /* the process an event question is for (-1: cur) */
static struct thread *desk;
static void (*hw_wait)(uint64_t timeout_us);
static uint64_t resumed_us;
static char notice[200];
static bool has_notice;
static struct proc_ended bad_end;       /* the one the notice is about */
static unsigned ends;                   /* applications ended so far */

static struct { WindowPtr w; uint8_t p; } owned[MAX_OWNED];
static int nowned;
static struct { WindowPtr w; uint8_t p; } hid[MAX_OWNED];  /* windows Hide took away */
static int nhid;

void proc_trampoline(void);
void context_switch(struct context *old, struct context *new);

/* ---- windows and events: who they belong to ---- */
static int owner_of(WindowPtr w)
{
    for (int i = 0; i < nowned; i++)
        if (owned[i].w == w)
            return owned[i].p;
    return 0;
}

bool proc_memory(int p, uint32_t *given, uint32_t *used)
{
    if (p <= 0 || p >= MAX_PROCESSES || !procs[p].used || procs[p].done)
        return false;
    const struct process *pr = &procs[p];
    /* given: heap, stack and (native) code; in use: what its heap holds
     * and its code (the stack is not counted: it is mostly empty) */
    uint64_t code = pr->m68k ? 0 : pr->img.size;
    uint64_t g = (pr->zone ? (uint64_t)pr->heap_size : 0) + (pr->stack ? APP_STACK : 0) + code;
    uint64_t u = (pr->zone ? (uint64_t)zone_used(pr->zone) : 0) + code;
    *given = (uint32_t)MIN(g, 0xffffffffu);
    *used = (uint32_t)MIN(u, *given);
    return true;
}

static void win_created(WindowPtr w)
{
    for (int i = 0; i < nowned; i++)
        if (owned[i].w == w) {                  /* storage used again */
            owned[i] = owned[--nowned];
            break;
        }
    if (cur && nowned < MAX_OWNED) {
        owned[nowned].w = w;
        owned[nowned++].p = (uint8_t)cur;
    }
}

static void win_closed(WindowPtr w)
{
    for (int i = 0; i < MAX_PROCESSES; i++)
        if (procs[i].port == w)
            procs[i].port = 0;                  /* load_port: the screen's */
    for (int i = 0; i < nhid; i++)
        if (hid[i].w == w) {
            hid[i] = hid[--nhid];
            break;
        }
    for (int i = 0; i < nowned; i++)
        if (owned[i].w == w) {
            owned[i] = owned[--nowned];
            return;
        }
}

static int asker(void) { return asking >= 0 ? asking : cur; }

static bool notice_up;                  /* an alert of the desktop is over whatever is in front */
void proc_notice_up(bool up) { notice_up = up; }

static int whose(const EventRecord *e)
{
    switch (e->what) {
    case mouseDown: {
        WindowPtr w = 0;
        if (mm_selecting())
            return front;                       /* a click on, or away from, an open menu */
        int part = FindWindow(e->where, &w);
        if (part == inMenuBar)
            return front;
        return w ? owner_of(w) : 0;             /* the desktop: the Finder */
    }
    case updateEvt:
    case activateEvt:
        return owner_of((WindowPtr)e->message);
    case diskEvt:
    case app1Evt:
        return 0;                               /* the Finder mounts disks; app1: the desktop's demo */
    default:
        return notice_up ? 0 : front;           /* keys, mouse-up */
    }
}

static bool accept(const EventRecord *e) { return whose(e) == asker(); }
static bool mine(WindowPtr w) { return owner_of(w) == asker(); }
/* the 68k application a window is of, for the Drag Manager */
static struct mac68k_app *window_app(uint32_t w)
{
    int p = owner_of(w);
    return p > 0 && procs[p].used && !procs[p].done ? procs[p].m68k : NULL;
}

static void show_process(int p);

static void set_front(int p)
{
    if (!procs[p].used)
        return;
    show_process(p);
    if (p == front)
        return;
    mm_cancel_select();
    HiliteMenu(0);
    if (procs[front].mbar)
        DisposeHandle(procs[front].mbar);
    /* In the system zone: whoever is running may well be a third program,
     * and what is in its heap goes when it quits. A bar kept there came
     * back as whatever was in that memory by then. */
    THz z = GetZone();
    SetZone(SystemZone());
    procs[front].mbar = GetMenuBar();
    SetZone(z);
    front = p;
    static uint32_t times;
    procs[p].used_at = ++times;
    mm_hide_bar(procs[p].m68k ? procs[p].m68k->mbar_hidden : procs[p].bar_hidden);
    if (procs[p].mbar) {
        SetMenuBar(procs[p].mbar);
        DisposeHandle(procs[p].mbar);
        procs[p].mbar = 0;
    } else {
        ClearMenuBar();
    }
    DrawMenuBar();
    /* its windows come forward together, in the order they were in, the
     * way an application's layer did on Mac OS */
    WindowPtr ws[MAX_OWNED];
    int n = 0;
    for (WindowPtr w = wm_first_window(); w && n < MAX_OWNED; w = wm_next_window(w))
        if (owner_of(w) == p)
            ws[n++] = w;
    for (int i = n - 1; i >= 0; i--)
        BringToFront(ws[i]);
    if (n)
        SelectWindow(ws[0]);
}

/* ---- the Application menu ---- */
static void show_process(int p)
{
    if (!procs[p].hidden)
        return;
    procs[p].hidden = false;
    for (int i = 0; i < nhid;) {
        if (hid[i].p != p) {
            i++;
            continue;
        }
        WindowPtr w = hid[i].w;
        hid[i] = hid[--nhid];
        ShowWindow(w);
    }
}

/* Hide p's windows; if it was in front, the next process that shows
 * comes forward (the Finder, failing any other). */
static void hide_process(int p)
{
    if (!procs[p].used || procs[p].hidden)
        return;
    procs[p].hidden = true;
    WindowPtr ws[MAX_OWNED];
    int n = 0;
    for (WindowPtr w = wm_first_window(); w && n < MAX_OWNED; w = wm_next_window(w))
        if (owner_of(w) == p && wm_is_visible(w))
            ws[n++] = w;
    for (int i = 0; i < n && nhid < MAX_OWNED; i++) {
        hid[nhid].w = ws[i];
        hid[nhid++].p = (uint8_t)p;
        HideWindow(ws[i]);
    }
    if (p != front)
        return;
    int next = 0;
    for (WindowPtr w = wm_first_window(); w; w = wm_next_window(w))  /* the frontmost window shown */
        if (wm_is_visible(w) && !procs[owner_of(w)].hidden) {
            next = owner_of(w);
            break;
        }
    if (procs[next].hidden)
        for (next = 0; next < MAX_PROCESSES && (!procs[next].used || procs[next].hidden); next++)
            ;
    if (next < MAX_PROCESSES)
        proc_bring_front(next);
}

void proc_hide(int p)
{
    if (p > 0 && p < MAX_PROCESSES)
        hide_process(p);
}

static int shown_count(void)
{
    int n = 0;
    for (int p = 0; p < MAX_PROCESSES; p++)
        n += procs[p].used && !procs[p].hidden;
    return n;
}

static int8_t app_item[MAX_PROCESSES + 5];  /* item -> process, -1: a command */

static void pstr(uint8_t *out, const char *a, const char *b)
{
    int n = 0;
    for (; *a && n < 255; a++)
        out[1 + n++] = (uint8_t)*a;
    for (; b && *b && n < 255; b++)
        out[1 + n++] = (uint8_t)*b;
    out[0] = (uint8_t)n;
}

static void app_title(uint8_t *name) { pstr(name, procs[front].name, NULL); }

/* A process with a notification for the user: Mac OS marked it in the
 * Application menu with a diamond; the nearest MacRoman has is the
 * lozenge, 0xD7. */
#define NM_MARK 0xD7
static bool nm_marked(int p);

static void app_build(MenuHandle m)
{
    while (CountMenuItems(m))
        DeleteMenuItem(m, 1);
    uint8_t t[256];
    AppendMenu(m, (const uint8_t *)"\x07" "x;x;x;-");  /* the text is set below: names may hold metacharacters */
    pstr(t, "Hide ", procs[front].name);
    SetMenuItemText(m, 1, t);
    SetMenuItemText(m, 2, (const uint8_t *)"\x0b" "Hide Others");
    SetMenuItemText(m, 3, (const uint8_t *)"\x08" "Show All");
    bool others = shown_count() > 1, any_hidden = false;
    for (int p = 0; p < MAX_PROCESSES; p++)
        any_hidden |= procs[p].used && procs[p].hidden;
    if (!others) {
        DisableItem(m, 1);
        DisableItem(m, 2);
    }
    if (!any_hidden)
        DisableItem(m, 3);
    for (int i = 0; i < 4; i++)
        app_item[i] = -1;
    int item = 4;
    for (int p = 0; p < MAX_PROCESSES; p++) {
        if (!procs[p].used)
            continue;
        AppendMenu(m, (const uint8_t *)"\x01" "x");
        pstr(t, procs[p].name, NULL);
        SetMenuItemText(m, (int16_t)++item, t);
        app_item[item - 1] = (int8_t)p;
        if (p == front)
            CheckItem(m, (int16_t)item, true);
        else if (nm_marked(p))
            SetItemMark(m, (int16_t)item, NM_MARK);
    }
}

static void app_choose(int16_t item)
{
    if (item == 1) {
        hide_process(front);
    } else if (item == 2) {
        for (int p = 0; p < MAX_PROCESSES; p++)
            if (p != front && procs[p].used)
                hide_process(p);
    } else if (item == 3) {
        for (int p = 0; p < MAX_PROCESSES; p++)
            if (procs[p].used)
                show_process(p);
    } else if (item >= 5 && item <= (int)ARRAY_SIZE(app_item) && app_item[item - 1] >= 0) {
        proc_bring_front(app_item[item - 1]);
    }
}

/* An application's icon: its bundle's, else the generic one; NULL for the
 * Finder (the desktop draws the system's). */
const struct icon32 *proc_icon(int p)
{
    if (p <= 0 || p >= MAX_PROCESSES || !procs[p].used)
        return NULL;
    struct process *pr = &procs[p];
    if (pr->icon)
        return pr->icon;
    struct icon32 *ic = kmalloc(sizeof *ic);
    if (!ic)
        return NULL;
    bool ok = false;
    if (pr->resfile >= 0) {
        int16_t saved = CurResFile();
        UseResFile(pr->resfile);
        int16_t id = icon_bundle_id(FOUR_CC('A', 'P', 'P', 'L'), NULL);
        ok = id && icon_get_family(id, true, ic);
        UseResFile(saved);
    }
    if (!ok)
        ok = icon_get_family(kGenericApplicationIconResource, false, ic);
    if (!ok) {
        kfree(ic);
        return NULL;
    }
    ic->app = true;
    return pr->icon = ic;
}

/* The calling application's File Manager state (nffiles.c): a 68k
 * application's own, else its process's (the Finder has one too). */
struct fm_proc *proc_fm(void)
{
    struct process *pr = &procs[cur];
    if (pr->m68k)
        return &pr->m68k->fm;
    return &pr->fm;
}

bool proc_hidden(int p) { return p >= 0 && p < MAX_PROCESSES && procs[p].used && procs[p].hidden; }

/* A click that went to a process in the back brings it forward. */
static void taken(const EventRecord *e)
{
    if (e->what == mouseDown && cur != front && !notice_up)
        set_front(cur);
}

/* ---- switching ---- */
/* What makes p the running process, but its stack: its port, resource
 * files, heap and low memory. */
/* A context's own drawing port, or the whole screen's if it has none (yet,
 * or because what it had is gone). */
static void load_port(int p)
{
    GrafPtr port = procs[p].port;
    if (!port)
        GetWMgrPort(&port);
    SetPort(port);
}

/* Memory from lo to hi is about to be used for something else: nobody goes
 * on drawing in a port there. The desktop did, in a port of a program that
 * had quit: setting the font for its own text put eight bytes in the middle
 * of the window record the next program had at that place. */
static void ports_gone(uint32_t lo, uint32_t hi)
{
    GrafPtr now, screen;
    GetPort(&now);
    GetWMgrPort(&screen);
    if (now >= lo && now < hi)
        SetPort(screen);
    for (int i = 0; i < MAX_PROCESSES; i++)
        if (procs[i].port >= lo && procs[i].port < hi)
            procs[i].port = 0;
}

static void load_state(int from, int p)
{
    GetPort(&procs[from].port);
    procs[from].curres = CurResFile();
    cur = p;
    load_port(p);
    UseResFile(procs[p].curres);
    SetZone(procs[p].zone ? procs[p].zone : SystemZone());
    mm_set_appl_zone(procs[p].zone);
    mac68k_current = procs[p].m68k;
    if (mac68k_current)
        mac68k_sync(mac68k_current);    /* its low memory: CurrentA5, CurApName, Ticks... */
}

/* The desktop thread's ticks since the last time go to who is running. */
static void count_time(void)
{
    static uint64_t counted;
    uint64_t t = desk ? desk->run_ticks : 0;
    procs[cur].run_ticks += t - counted;
    counted = t;
}
uint64_t proc_time(int p)
{
    count_time();
    return p >= 0 && p < MAX_PROCESSES && procs[p].used ? procs[p].run_ticks * (1000000 / HZ) : 0;
}

static void switch_to(int p)
{
    if (p == cur)
        return;
    count_time();
    int from = cur;
    load_state(from, p);
    resumed_us = timer_us();
    /* what others do meanwhile is not this one's fault: the 68k dispatcher
     * compares these before and after a call to see if the call went wrong */
    uint32_t faults = guest_faults, at = guest_fault_addr, refused = mm_bad_calls;
    context_switch(&procs[from].ctx, &procs[p].ctx);
    irq_on();                                   /* (it was a timer interrupt that stopped the other one: see proc_tick) */
    guest_faults = faults;
    guest_fault_addr = at;
    mm_bad_calls = refused;
}

/* The Drag Manager calls another application's handlers as that
 * application, on the stack of the one that drags (or the Finder's):
 * only its state is loaded, and no process runs until it is put back. */
static int borrowed;

static int drag_enter(struct mac68k_app *a)
{
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (procs[p].used && procs[p].m68k == a && !procs[p].done) {
            if (p == cur)
                return -1;
            int from = cur;
            load_state(from, p);
            borrowed++;
            return from;
        }
    return -1;
}

/* the same for a native process */
static int native_enter(int p)
{
    if (p <= 0 || p >= MAX_PROCESSES || !procs[p].used || procs[p].done || procs[p].m68k)
        return -1;
    if (p == cur)
        return -1;
    int from = cur;
    load_state(from, p);
    borrowed++;
    return from;
}

/* the native process a window is of, for the Drag Manager */
static int window_native(uint32_t w)
{
    int p = owner_of(w);
    return p > 0 && procs[p].used && !procs[p].done && !procs[p].m68k ? p : 0;
}

static void drag_leave(int from)
{
    if (from < 0 || from >= MAX_PROCESSES)
        return;
    borrowed--;
    load_state(cur, from);
}

/* ---- The Notification Manager's requests (Inside Macintosh: Processes,
 * chapter 5), as the 68k runtime posts them: the Application menu marks
 * the process, the menu's title alternates with the request's small icon,
 * and the desktop shows its text in an alert. The sound and the response
 * routine are the runtime's (src/mac68k/notify.inc). Original. */
#define MAX_NM 16
static struct nm_req {
    int id, proc;
    bool used, mark, has_icon, alert, shown, done;
    uint8_t sicn[32];
    char text[256];
} nmq[MAX_NM];
static int nm_next_id = 1;

static int nm_post(int p, bool mark, const uint8_t *sicn, const char *text)
{
    for (int i = 0; i < MAX_NM; i++) {
        struct nm_req *n = &nmq[i];
        if (n->used)
            continue;
        memset(n, 0, sizeof *n);
        n->used = true;
        n->id = nm_next_id++;
        n->proc = p;
        n->mark = mark;
        if (sicn) {
            memcpy(n->sicn, sicn, 32);
            n->has_icon = true;
        }
        if (text && *text) {
            ksnprintf(n->text, sizeof n->text, "%s", text);
            n->alert = true;
        }
        return n->id;
    }
    return 0;
}

static struct nm_req *nm_find(int id)
{
    for (int i = 0; i < MAX_NM; i++)
        if (nmq[i].used && nmq[i].id == id)
            return &nmq[i];
    return NULL;
}

static void nm_remove(int id)
{
    struct nm_req *n = nm_find(id);
    if (n)
        n->used = false;
}

/* Its alert has been dismissed, or it has none. */
static bool nm_alert_done(int id)
{
    struct nm_req *n = nm_find(id);
    return !n || !n->alert || n->done;
}

static void nm_drop(int p)
{
    for (int i = 0; i < MAX_NM; i++)
        if (nmq[i].proc == p)
            nmq[i].used = false;
}

static bool nm_marked(int p)
{
    for (int i = 0; i < MAX_NM; i++)
        if (nmq[i].used && nmq[i].proc == p && nmq[i].mark)
            return true;
    return false;
}

bool proc_take_nm_alert(char *buf, int cap, int *id)
{
    for (int i = 0; i < MAX_NM; i++) {
        struct nm_req *n = &nmq[i];
        if (n->used && n->alert && !n->shown) {
            n->shown = true;
            ksnprintf(buf, (size_t)cap, "%s", n->text);
            *id = n->id;
            return true;
        }
    }
    return false;
}

void proc_nm_alert_done(int id)
{
    struct nm_req *n = nm_find(id);
    if (n)
        n->done = true;
}

const uint8_t *proc_nm_icon(void)
{
    for (int i = 0; i < MAX_NM; i++)
        if (nmq[i].used && nmq[i].has_icon)
            return nmq[i].sicn;
    return NULL;
}

/* While an outline is dragged about (a window's, an icon's) by one
 * program, the others hold still, as they did on a Mac: what they drew
 * under it would leave bits of it behind. One that plays music goes on. */
static int outliner = -1;

/* What went wrong with it goes on the card (2.3; src/kernel/report.c). */
static uint64_t peek(uintptr_t a) { return *(const uint64_t *)a; }
static void report(struct process *pr)
{
    struct report *r = kzalloc(sizeof *r);
    bad_end.path[0] = bad_end.report[0] = 0;
    if (!r)
        return;
    ksnprintf(r->name, sizeof r->name, "%s", pr->name);
    ksnprintf(r->path, sizeof r->path, "%s", pr->path);
    ksnprintf(r->why, sizeof r->why, "%s", pr->why);
    r->stuck = !pr->crashed;
    r->ran_s = (uint32_t)((timer_us() - pr->started_us) / 1000000);
    r->kind = !pr->m68k ? 'n' : pr->m68k->ppc ? 'p' : '6';
    r->pc = pr->m68k ? pr->m68k->cpu.insn_pc : pr->at[0];
    if (!pr->m68k && pr->at[0]) {
        uintptr_t b = (uintptr_t)pr->img.base;
        r->size = (uint32_t)pr->img.size;
        r->code = pr->esr;
        r->far = pr->far;
        if ((r->inside = r->pc >= b && r->pc < b + r->size))
            r->pc -= b;
        report_walk(r, pr->at[2], pr->at[1], (uintptr_t)pr->stack, (uintptr_t)pr->stack + APP_STACK, b, peek);
    }
    if (report_save(r, bad_end.report, sizeof bad_end.report))
        bad_end.report[0] = 0;
    ksnprintf(bad_end.path, sizeof bad_end.path, "%s", pr->path);
    ksnprintf(bad_end.name, sizeof bad_end.name, "%s", pr->name);
    bad_end.ran_s = r->ran_s;
    kfree(r);
}

static void wheel_ended(int p);
static void reap(int p)
{
    struct process *pr = &procs[p];
    if (pr->crashed || pr->stuck)
        report(pr);
    wheel_ended(p);
    if (outliner == p) {                        /* it went while dragging */
        wm_outlining = 0;
        wm_outline_gone();
        outliner = -1;
    }
    snd_owner_ended((uint32_t)p + 1);           /* its sounds stop before its heap goes */
    nm_drop(p);                                 /* and its notifications go */
    nfhelp_owner_ended(p);                      /* nobody runs its code on the other cores any more */
    nfsys_owner_ended(p);                       /* pictures it had open */
    nfstore_owner_ended((uint32_t)p + 1);       /* its large files are finished and closed */
    nfnet_owner_ended((uint32_t)p + 1);         /* its connections are closed */
    for (int i = 0; i < nowned;) {
        if (owned[i].p != p) {
            i++;
            continue;
        }
        WindowPtr w = owned[i].w;               /* win_closed takes it off the list */
        if (IsDialogWindow(w))
            DisposeDialog(w);                   /* its items too, and the Dialog Manager forgets it */
        else
            DisposeWindow(w);
    }
    if (pr->bar_hidden && front == p) {         /* it quit with the menu bar hidden */
        mm_hide_bar(false);
        DrawMenuBar();
    }
    pr->bar_hidden = false;
    if (front == p) {
        /* Back to the program whose window lies under it, if it was opened
         * from there (Print, say, which opens Press Room); else the Finder. */
        int back = pr->opener;
        if (back > 0 && procs[back].used && !procs[back].hidden && !procs[back].done && procs[back].serial == pr->opener_serial)
            proc_bring_front(back);
        else
            set_front(0);
    }
    for (int q = 1; q < MAX_PROCESSES; q++)    /* anyone waiting for its reply waits no more */
        if (procs[q].used && procs[q].m68k && procs[q].m68k->ae_waiting && procs[q].m68k->ae_wait_from == p)
            procs[q].wake_us = 0;
    if (pr->mbar)
        DisposeHandle(pr->mbar);
    if (!pr->m68k) {
        mac68k_drag_native_gone(p);             /* its drag handlers and drags */
        fm_proc_end(&pr->fm);
        nfae_drop(&pr->ae);
    }                   /* its files closed, what it wrote written */
    if (pr->m68k) {
        mac68k_unload(pr->m68k);                /* its segments are its resource file's */
        kfree(pr->m68k);
    }
    if (pr->resfile >= 0)
        CloseResFile(pr->resfile);
    if (pr->zone) {
        rm_close_zone(pr->zone);                /* files it opened: their resources are in its heap */
        fm_flush();                             /* fonts it may have had */
        kprintf("process: \"%s\" left %u bytes in its heap; freed\n", pr->name, (unsigned)zone_used(pr->zone));
        zone_forget(pr->zone);
        ami_forget(pr->zone_blk, pr->zone_blk + pr->heap_size);
        ports_gone(pr->zone_blk, pr->zone_blk + pr->heap_size);
        DisposePtr(pr->zone_blk);               /* everything it allocated, all at once */
    }
    UseResFile(procs[0].curres);
    InitCursor();                               /* it may have hidden it */
    if (pr->crashed) {
        ksnprintf(notice, sizeof notice, "The application \"%s\" has unexpectedly quit, because %s.", pr->name,
                  pr->why);
        has_notice = true;
        today_bad++;
        ksnprintf(today_badly, sizeof today_badly, "%s", pr->name);
    }
    ends++;
    kprintf("process: \"%s\" ended%s\n", pr->name, pr->crashed ? " (crashed)" : "");
    kfree(pr->stack);
    kfree(pr->img.mem);
    kfree(pr->icon);
    memset(pr, 0, sizeof *pr);
}

/* A native application's heap: a zone of its own in a block of the system
 * zone, as big as its SIZE resource's preferred size asks (within limits).
 * Its resources load there; all of it is freed when it quits. */
static bool new_heap(struct process *pr, uint32_t extra)
{
    uint32_t size = HEAP_DEFAULT;
    if (pr->resfile >= 0) {
        UseResFile(pr->resfile);
        Handle h = Get1Resource(0x53495A45 /* 'SIZE' */, -1);
        if (h && GetHandleSize(h) >= 2)
            pr->ae.aware = (rd16(deref(h)) & 0x0040) != 0;  /* isHighLevelEventAware */
        if (h && GetHandleSize(h) >= 10) {
            size = rd32(deref(h) + 2);
            if (size < HEAP_MIN)
                size = HEAP_MIN;
            if (size > HEAP_MAX)
                size = HEAP_MAX;
        }
        if (h)
            ReleaseResource(h);
    }
    size += extra;                              /* a 68k program's stack and A5 world */
    THz z = GetZone();
    SetZone(SystemZone());
    pr->zone_blk = NewPtr((Size)size);
    if (!pr->zone_blk && size - extra > HEAP_SMALLER)   /* not now: it may do with less */
        pr->zone_blk = NewPtr((Size)(size = HEAP_SMALLER + extra));
    SetZone(z);
    if (!pr->zone_blk)
        return false;
    pr->zone = InitZone(pr->zone_blk, pr->zone_blk + size, 64);
    pr->heap_size = size;
    SetZone(z);                                 /* (InitZone does not make it current) */
    if (!pr->zone) {
        DisposePtr(pr->zone_blk);
        pr->zone_blk = 0;
        return false;
    }
    if (pr->resfile >= 0)
        rm_set_zone(pr->resfile, pr->zone);
    return true;
}

/* From the Finder: run p until it gives control back. */
static void run(int p)
{
    switch_to(p);
    if (procs[p].done)
        reap(p);
}

void proc_main(uint64_t p)
{
    if (procs[p].m68k)
        mac68k_run(procs[p].m68k, 0);           /* until it quits or crashes (m68k_ended) */
    else
        ((nf_entry)procs[p].img.entry)(&procs[p].api);
    ExitToShell();
}

/* The dispatcher's word that a 68k application has ended: _ExitToShell,
 * or a crash (an illegal instruction, a trap Ninefold lacks...). */
static void m68k_ended(struct mac68k_app *app)
{
    if (cur == 0 || procs[cur].m68k != app)
        return;
    if (borrowed) {                             /* in a drag handler: it ends when it runs again */
        if (app->crashed) {
            procs[cur].crashed = true;
            ksnprintf(procs[cur].why, sizeof procs[cur].why, "%s", app->why);
        }
        return;
    }
    if (app->crashed) {
        procs[cur].crashed = true;
        ksnprintf(procs[cur].why, sizeof procs[cur].why, "%s", app->why);
        kprintf("process: \"%s\" (68k) crashed: %s (PC %08x)\n", procs[cur].name, app->why,
                (unsigned)app->cpu.insn_pc);
    }
    ExitToShell();
}

static void m68k_log(const char *msg) { kprintf("68k: %s\n", msg); }

void ExitToShell(void)
{
    if (cur == 0) {
        kprintf("process: the Finder can't quit\n");
        for (;;)
            thread_sleep_ms(1000);
    }
    procs[cur].done = true;
    switch_to(0);                               /* the Finder reaps it; never resumed */
    for (;;)
        ;
}

static bool event_for(int p)
{
    asking = p;
    bool r = em_pending();
    asking = -1;
    return r;
}

/* ---- a program that never waits (0.994) ----
 * Programs take turns, and give the turn up when they ask for an event.
 * One that is stuck, or calculates for a long time, would stop
 * everything; so after HUNG_US its turns are ended for it, HUNG_SLICE_US
 * at a time, and the Finder and the other programs go on. A native one is
 * stopped by the timer interrupt, but only in its own code: stopped inside
 * the Toolbox it could leave a window or a heap half changed. A 68k or
 * PowerPC one is asked between instructions. When it waits by itself
 * again it is like any other. */
#define HUNG_US       2000000
#define HUNG_SLICE_US   40000

static bool turn_over(void)
{
    return cur > 0 && !borrowed && !procs[cur].done &&
           timer_us() - resumed_us > (procs[cur].hung ? HUNG_SLICE_US : HUNG_US);
}

static void end_turn(const struct trap_frame *tf)
{
    if (tf) {
        procs[cur].at[0] = tf->elr;
        procs[cur].at[1] = tf->x[30];
        procs[cur].at[2] = tf->x[29];
    }
    if (!procs[cur].hung)
        kprintf("process: \"%s\" is not responding; the others go on\n", procs[cur].name);
    procs[cur].hung = true;
    procs[cur].wake_us = timer_us();
    switch_to(0);
}

/* From the timer interrupt, on the stack of whatever it interrupted; the
 * interrupt itself is over (irq.c). */
void proc_tick(const struct trap_frame *tf)
{
    if (!desk || cur <= 0 || thread_current() != desk || this_cpu()->noff)
        return;
    struct process *pr = &procs[cur];
    uint64_t asked = events_force_quit_at();
    if (asked && timer_us() - asked > 3000000 && !pr->done) {
        /* Command-Option-Escape three seconds ago and nobody has looked:
         * it is stuck where it can't be stopped safely. Better it than
         * everything. The key is still to be read, and opens the
         * window that shows what is left. */
        kprintf("process: \"%s\" was stuck in the system; ended\n", pr->name);
        pr->done = pr->kill = pr->stuck = true;
        pr->at[0] = tf->elr;
        pr->at[1] = tf->x[30];
        pr->at[2] = tf->x[29];
        borrowed = 0;
        mutex_drop_all();
        switch_to(0);                           /* never resumed */
    }
    uintptr_t b = (uintptr_t)pr->img.base;
    if (pr->m68k || tf->elr < b || tf->elr >= b + pr->img.size || !turn_over())
        return;
    end_turn(tf);
    irq_off();                                  /* as an interrupt handler's end has it */
}

/* Between a 68k or PowerPC program's instructions: true if others ran. */
static bool m68k_breathe(void)
{
    if (!turn_over())
        return false;
    end_turn(NULL);
    return true;
}

bool proc_hung(int p) { return p > 0 && p < MAX_PROCESSES && procs[p].used && procs[p].hung; }

bool proc_force_quit(int p)
{
    if (p <= 0 || p >= MAX_PROCESSES || !procs[p].used)
        return false;
    kprintf("process: \"%s\": Force Quit\n", procs[p].name);
    procs[p].kill = true;
    procs[p].stuck = procs[p].hung;
    return true;
}

static void proc_wait(uint64_t timeout)
{
    procs[cur].hung = false;
    if (!wm_outlining)
        outliner = -1;
    else if (outliner < 0)
        outliner = cur;
    if (borrowed) {                             /* the running state isn't this stack's: nobody switches */
        hw_wait(0);
        return;
    }
    uint64_t now = timer_us();
    for (int p = 1; cur == 0 && p < MAX_PROCESSES; p++)
        if (procs[p].used && procs[p].kill) {
            procs[p].done = true;
            reap(p);
        }
    if (cur != 0) {
        if (timeout == 0 && now - resumed_us < SLICE_US) {
            hw_wait(0);                         /* busy: just collect input */
            return;
        }
        procs[cur].wake_us = now + timeout;
        switch_to(0);
        return;
    }
    hw_wait(0);
    if (timeout == 0)
        return;                                 /* the Finder is busy: applications wait */
    bool ran = false;
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (procs[p].used && !procs[p].kill && (outliner < 0 || p == outliner || snd_owner_plays((uint32_t)p + 1)) &&
            (timer_us() >= procs[p].wake_us || event_for(p))) {
            run(p);
            ran = true;
        }
    if (ran)
        return;
    now = timer_us();
    uint64_t until = now + timeout;
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (procs[p].used && procs[p].wake_us < until)
            until = procs[p].wake_us;
    if (until > now)
        hw_wait(until - now);
}

/* ---- Apple events between processes (8k) ----
 * 68k applications that take them keep their own queues (mac68k); the
 * Finder's are here. The Finder sends Quit Application at Shut Down and
 * reads the replies itself. */
#define FINDER_AEQ 8
static struct mac68k_ae finder_q[FINDER_AEQ];
static int finder_n;
static struct mac68k_ae finder_got;             /* the one WaitNextEvent announced */
static struct { int16_t rtid; bool asked, came; OSErr err; } quit_asked[MAX_PROCESSES];

static bool alive(int p) { return p >= 0 && p < MAX_PROCESSES && procs[p].used; }

/* R3: what goes from one process to another must outlive the sender's
 * heap: a copy in the system zone (h itself if it is there already), or
 * 0 if there is no room. */
static Handle to_system(Handle h)
{
    if (!h || HandleZone(h) == SystemZone())
        return h;
    THz z = GetZone();
    SetZone(SystemZone());
    Handle c = h;
    OSErr e = HandToHand(&c);
    SetZone(z);
    return e ? 0 : c;
}

/* Hand over `h` (taking it) by giving `give` its system-zone copy; if give
 * refuses, the copy goes and h is still the caller's. */
static OSErr hand_over(Handle h, OSErr (*give)(int, Handle, int16_t, uint8_t, const struct mac68k_ae *),
                       int to, int16_t rtid, uint8_t mode, const struct mac68k_ae *ae)
{
    Handle c = to_system(h);
    if (!c)
        return memFullErr;
    OSErr e = give(to, c, rtid, mode, ae);
    if (c != h) {
        if (e)
            DisposeHandle(c);
        else
            DisposeHandle(h);
    }
    return e;
}

static OSErr give_event(int to, Handle c, int16_t rtid, uint8_t mode, const struct mac68k_ae *ae)
{
    (void)rtid;
    (void)mode;
    struct mac68k_ae copy = *ae;
    copy.ev = c;
    if (to == 0) {
        if (finder_n == FINDER_AEQ)
            return memFullErr;
        finder_q[finder_n++] = copy;
        return noErr;
    }
    if (procs[to].m68k ? !mac68k_ae_post(procs[to].m68k, &copy)
                       : !nfae_post(&procs[to].ae, &(struct nfae_msg){ c, ae->from, ae->mode, ae->rtid }))
        return connectionInvalid;
    procs[to].wake_us = 0;                      /* it runs soon to see it */
    return noErr;
}

static OSErr pm_ae_send(int to, const struct mac68k_ae *ae)
{
    if (!alive(to))
        return procNotFound;
    return hand_over(ae->ev, give_event, to, 0, 0, ae);
}

static OSErr give_reply(int to, Handle c, int16_t rtid, uint8_t mode, const struct mac68k_ae *ae)
{
    (void)ae;
    if (to == 0)
        return connectionInvalid;
    if (procs[to].m68k ? !mac68k_ae_reply(procs[to].m68k, c, rtid, mode == kAEQueueReply)
                       : !nfae_reply(&procs[to].ae, c, rtid, mode == kAEQueueReply))
        return connectionInvalid;
    procs[to].wake_us = 0;
    return noErr;
}

static OSErr pm_ae_reply(int to, Handle reply, int16_t rtid, uint8_t mode)
{
    if (!alive(to))
        return procNotFound;
    if (to == 0) {                              /* an answer to the Finder's Quit */
        for (int p = 1; p < MAX_PROCESSES; p++)
            if (quit_asked[p].asked && !quit_asked[p].came && quit_asked[p].rtid == rtid) {
                quit_asked[p].came = true;
                quit_asked[p].err = mac68k_ae_error(reply);
            }
        DisposeHandle(reply);
        return noErr;
    }
    return hand_over(reply, give_reply, to, rtid, mode, NULL);
}

OSErr proc_ae_reply(int to, Handle reply, int16_t rtid, uint8_t mode) { return pm_ae_reply(to, reply, rtid, mode); }

struct nf_ae *proc_ae(void) { return cur != 0 && !procs[cur].m68k ? &procs[cur].ae : NULL; }

/* ---- native AESend (0.70) ---- */
enum { PSN_BASE = 0x100 };                      /* as the 68k Process Manager traps number them */

uint32_t proc_psn(int p) { return PSN_BASE + (uint32_t)p; }

/* A process's signature: the Finder's, or its application file's creator. */
static uint32_t signature_of(int p)
{
    if (p == 0)
        return 0x4D414353;                      /* 'MACS' */
    struct vfs_dirent d;
    const char *path = proc_path(p);
    return path && *path && vfs_stat(path, &d) == 0 ? d.creator : 0;
}

int proc_ae_target(uint32_t type, const void *data, int32_t size)
{
    const uint8_t *b = data;
    if (type == typeProcessSerialNumber && size >= 8) {
        uint32_t hi = be32(b), lo = be32(b + 4);
        if (hi)
            return procNotFound;
        if (lo == kCurrentProcess)
            return cur;
        if (lo >= PSN_BASE && lo < PSN_BASE + MAX_PROCESSES && alive((int)(lo - PSN_BASE)))
            return (int)(lo - PSN_BASE);
        return procNotFound;
    }
    if (type == typeApplSignature && size >= 4) {
        uint32_t sig = be32(b);
        if (sig && signature_of(cur) == sig)
            return cur;
        for (int p = 0; p < MAX_PROCESSES; p++)
            if (p != cur && alive(p) && sig && signature_of(p) == sig)
                return p;
        return procNotFound;
    }
    return errAEUnknownAddressType;
}

OSErr proc_ae_send(int to, Handle ev, int16_t rtid, uint8_t mode)
{
    struct mac68k_ae ae = { ev, (int16_t)cur, mode, rtid };
    return pm_ae_send(to, &ae);
}

bool proc_ae_await(struct nf_ae *a, int to, uint32_t until)
{
    while (!a->reply) {
        if (!alive(to))
            return false;
        uint32_t now = TickCount();
        if (now >= until)
            return true;
        uint32_t left = until - now;
        proc_wait((uint64_t)(left < 6 ? left : 6) * 1000000 / 60);
    }
    return true;
}

static bool pm_ae_wait(struct mac68k_app *app, uint32_t until, int from)
{
    while (!app->ae_reply) {
        if (!alive(from))
            return false;
        uint32_t now = TickCount();
        if (now >= until)
            return true;
        uint32_t left = until - now;
        proc_wait((uint64_t)(left < 6 ? left : 6) * 1000000 / 60);
    }
    return true;
}

static bool high_level(uint16_t mask, EventRecord *e, bool remove)
{
    int p = asker();
    if (p != 0)
        return procs[p].m68k ? mac68k_high_level_event(procs[p].m68k, mask, e, remove)
                             : nfae_high_level(&procs[p].ae, mask, e, remove);
    if (!(mask & 0x0400) || !finder_n)          /* highLevelEventMask */
        return false;
    uint32_t cls, id;
    mac68k_ae_read(finder_q[0].ev, &cls, &id, NULL, 0);
    memset(e, 0, sizeof *e);
    e->what = 23;                               /* kHighLevelEvent */
    e->message = cls;
    e->where = (Point){ (int16_t)(id >> 16), (int16_t)id };
    if (remove) {
        if (finder_got.ev)
            proc_finder_done(-1708);            /* errAEEventNotHandled: it was never looked at */
        finder_got = finder_q[0];
        memmove(&finder_q[0], &finder_q[1], sizeof finder_q[0] * (size_t)--finder_n);
    }
    return true;
}

bool proc_finder_event(uint32_t *cls, uint32_t *id, char (*paths)[256], int max, int *npaths)
{
    if (!finder_got.ev)
        return false;
    int n = mac68k_ae_read(finder_got.ev, cls, id, paths, max);
    if (npaths)
        *npaths = n;
    return true;
}

void proc_finder_done(OSErr err)
{
    struct mac68k_ae ae = finder_got;
    if (!ae.ev)
        return;
    finder_got.ev = 0;
    if (ae.from >= 0 && ae.mode != kAENoReply) {
        Handle reply = mac68k_ae_answer(ae.rtid, err);
        if (reply && pm_ae_reply(ae.from, reply, ae.rtid, ae.mode) != noErr)
            DisposeHandle(reply);
    }
    DisposeHandle(ae.ev);
}

bool proc_quit_all(char *why, int cap)
{
    if (cur != 0)
        return false;
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (procs[p].used && !(procs[p].m68k ? procs[p].m68k->ae_aware : procs[p].ae.aware)) {
            ksnprintf(why, (size_t)cap, "\"%s\" can't be asked to quit. Quit it, then try again.", procs[p].name);
            return false;
        }
    memset(quit_asked, 0, sizeof quit_asked);
    for (int p = 1; p < MAX_PROCESSES; p++) {
        if (!procs[p].used)
            continue;
        int16_t rtid = 0;
        Handle h = mac68k_ae_new(FOUR_CC('a', 'e', 'v', 't'), FOUR_CC('q', 'u', 'i', 't'), &rtid);
        struct mac68k_ae ae = { h, 0, kAEQueueReply, rtid };
        if (!h || pm_ae_send(p, &ae) != noErr) {
            if (h)
                DisposeHandle(h);
            ksnprintf(why, (size_t)cap, "\"%s\" couldn't be asked to quit.", procs[p].name);
            return false;
        }
        quit_asked[p].asked = true;
        quit_asked[p].rtid = rtid;
        kprintf("process: asked \"%s\" to quit\n", procs[p].name);
    }
    uint64_t until = timer_us() + 20000000;
    for (;;) {
        int left = -1;
        for (int p = 1; p < MAX_PROCESSES; p++) {
            if (!procs[p].used)
                continue;
            if (quit_asked[p].came && quit_asked[p].err) {
                ksnprintf(why, (size_t)cap, "\"%s\" didn't quit (error %d).", procs[p].name, quit_asked[p].err);
                return false;
            }
            left = p;
        }
        if (left < 0)
            return true;
        if (timer_us() >= until) {
            ksnprintf(why, (size_t)cap, "\"%s\" hasn't quit.", procs[left].name);
            return false;
        }
        proc_wait(100000);                      /* the others run */
    }
}

bool proc_ask_quit(int p)
{
    int16_t rtid = 0;
    THz z = GetZone();
    SetZone(SystemZone());
    Handle h = mac68k_ae_new(FOUR_CC('a', 'e', 'v', 't'), FOUR_CC('q', 'u', 'i', 't'), &rtid);
    struct mac68k_ae ae = { h, -1, 1 /* kAENoReply */, 0 };
    bool ok = h && (procs[p].m68k ? procs[p].m68k->ae_aware : procs[p].ae.aware) && pm_ae_send(p, &ae) == noErr;
    if (h && !ok)
        DisposeHandle(h);
    SetZone(z);
    return ok;
}

/* ---- the mouse's wheel (1.0) ----
 * It turns what the pointer is over. Programs that know wheels take the
 * notches with NFTakeWheel. For the rest, 68k and PowerPC programs among
 * them, it clicks the arrows of the window's upright scroll bar, as the
 * drivers of a Mac's wheel mice did. */
static struct { bool knows, nudge; int n; WindowPtr w; } wheel[MAX_PROCESSES];

int16_t NFTakeWheel(uint32_t *w)
{
    int p = asker(), n = wheel[p].n;
    wheel[p].knows = true;
    wheel[p].n = 0;
    if (w)
        *w = n ? wheel[p].w : 0;
    return (int16_t)n;
}

static bool nudged(bool take)
{
    int p = asker();
    bool r = wheel[p].nudge;
    static bool told;                           /* once for each key: the Finder must sleep sometimes */
    bool tab = tab_fresh();
    if (p == 0 && tab && !told)
        r = true;
    if (p == 0 && take)
        told = tab;
    if (take)
        wheel[p].nudge = false;
    return r;
}

void proc_wheel(int up)
{
    WindowPtr w = 0;
    Point m = em_mouse();
    if (!up || em_button() || mm_selecting())
        return;
    int part = FindWindowPart(m, &w);
    if (!w || part == inMenuBar || part == inDesk || IsWindowCollapsed(w))
        return;
    int p = owner_of(w);
    if (p < 0 || p >= MAX_PROCESSES || !procs[p].used || procs[p].done)
        return;
    if (wheel[p].knows && !(p == 0 && notice_up)) {
        if (wheel[p].w != w)
            wheel[p].n = 0;
        wheel[p].w = w;
        wheel[p].n = MAX(-50, MIN(50, wheel[p].n - up));
        wheel[p].nudge = true;
        return;
    }
    if (p != front || !rd8(w + wHilited))
        return;
    ControlHandle best = 0;                     /* the bar nearest to the pointer, on its right if there is one */
    Rect br = { 0 };
    int far = 1 << 30;
    Point c = m;
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    GlobalToLocal(&c);
    for (ControlHandle h = rd32(w + wControlList); h; h = rd32(deref(h) + contrlNextControl)) {
        Rect r;
        GetControlBounds(h, &r);
        int def = (int)rd32(deref(h) + contrlDefProc);
        if ((def != scrollBarProc && def != kControlScrollBarProc && def != kControlScrollBarLiveProc) || !rd8(deref(h) + contrlVis) || rd8(deref(h) + contrlHilite) == 255 ||
            r.bottom - r.top <= r.right - r.left || GetControlMaximum(h) <= GetControlMinimum(h))
            continue;
        int d = (c.h > r.right ? 5000 + c.h - r.right : r.left > c.h ? r.left - c.h : 0) +
                (c.v < r.top ? 2 * (r.top - c.v) : c.v > r.bottom ? 2 * (c.v - r.bottom) : 0);
        if (d < far)
            best = h, br = r, far = d;
    }
    Point a = { (int16_t)(up > 0 ? br.top + 7 : br.bottom - 7), (int16_t)((br.left + br.right) / 2) };
    LocalToGlobal(&a);
    SetPort(save);
    if (best)
        for (int n = MIN(up < 0 ? -up : up, 4) * 3; n > 0 && em_queued() < 20; n--)
            em_input_click_at(a);
}

static void wheel_ended(int p) { memset(&wheel[p], 0, sizeof wheel[p]); }

/* The collapse box of any program's window. */
static bool system_click(const EventRecord *e)
{
    WindowPtr w = 0;
    if (mm_selecting() || FindWindowPart(e->where, &w) != inCollapseBox || !w)
        return false;
    if (TrackBox(w, e->where, inCollapseBox))
        CollapseWindow(w, !IsWindowCollapsed(w));
    return true;
}

/* ---- the outside ---- */
void proc_init(void)
{
    desk = thread_current();
    memset(procs, 0, sizeof procs);
    procs[0].used = true;
    ksnprintf(procs[0].name, sizeof procs[0].name, "Finder");
    procs[0].resfile = -1;
    procs[0].curres = CurResFile();
    fm_proc_init(&procs[0].fm, NULL);
    cur = front = 0;
    hw_wait = em_hooks.wait;
    em_hooks.wait = proc_wait;
    em_hooks.accept = accept;
    em_hooks.taken = taken;
    em_hooks.system_click = system_click;
    em_hooks.nudged = nudged;
    em_hooks.high_level = high_level;
    wm_hooks.created = win_created;
    wm_hooks.closed = win_closed;
    wm_hooks.mine = mine;
    wm_hooks.owner = owner_of;
    mm_hooks.app_title = app_title;
    mm_hooks.app_build = app_build;
    mm_hooks.app_choose = app_choose;
    mac68k_hooks.ended = m68k_ended;
    mac68k_hooks.breathe = m68k_breathe;
    mac68k_hooks.log = m68k_log;
    mac68k_hooks.proc_current = proc_current;
    mac68k_hooks.proc_front = proc_front;
    mac68k_hooks.proc_name = proc_name;
    mac68k_hooks.proc_path = proc_path;
    mac68k_hooks.proc_bring_front = proc_bring_front;
    mac68k_hooks.ae_send = pm_ae_send;
    mac68k_hooks.ae_reply = pm_ae_reply;
    mac68k_hooks.ae_wait = pm_ae_wait;
    mac68k_hooks.nm_post = nm_post;
    mac68k_hooks.nm_remove = nm_remove;
    mac68k_hooks.nm_alert_done = nm_alert_done;
    mac68k_hooks.window_app = window_app;
    mac68k_hooks.drag_enter = drag_enter;
    mac68k_hooks.drag_leave = drag_leave;
    mac68k_hooks.window_native = window_native;
    mac68k_hooks.native_enter = native_enter;
    kprintf("process: %d Toolbox calls for native applications (API %d)\n", (int)ARRAY_SIZE(nf_table),
            NF_API_VERSION);
}

int proc_current(void) { return cur; }

/* HideMenuBar and its kin (menus.h), for native applications; a 68k one
 * hides the bar by setting MBarHeight (src/mac68k/dispatch.c). */
void HideMenuBar(void)
{
    if (procs[cur].m68k || procs[cur].bar_hidden)
        return;
    procs[cur].bar_hidden = true;
    if (cur == front)
        mm_hide_bar(true);
}

void ShowMenuBar(void)
{
    if (procs[cur].m68k || !procs[cur].bar_hidden)
        return;
    procs[cur].bar_hidden = false;
    if (cur == front) {
        mm_hide_bar(false);
        DrawMenuBar();
    }
}

bool IsMenuBarVisible(void) { return !mm_bar_hidden(); }
int proc_front(void) { return front; }
uint32_t proc_used(int p) { return p == front ? 0xffffffffu : p >= 0 && p < MAX_PROCESSES ? procs[p].used_at : 0; }
bool proc_full_screen(int p) { return p > 0 && p < MAX_PROCESSES && procs[p].used && (procs[p].m68k ? procs[p].m68k->mbar_hidden : procs[p].bar_hidden); }
const char *proc_name(int p) { return p >= 0 && p < MAX_PROCESSES && procs[p].used ? procs[p].name : NULL; }
const char *proc_path(int p) { return p > 0 && p < MAX_PROCESSES && procs[p].used ? procs[p].path : NULL; }

int proc_count(void)
{
    int n = 0;
    for (int p = 1; p < MAX_PROCESSES; p++)
        n += procs[p].used;
    return n;
}

unsigned proc_ends(void) { return ends; }

bool proc_take_notice(char *buf, int cap)
{
    if (!has_notice)
        return false;
    ksnprintf(buf, (size_t)cap, "%s", notice);
    has_notice = false;
    return true;
}

const struct proc_ended *proc_bad_end(void) { return &bad_end; }

void proc_bring_front(int p)
{
    if (p < 0 || p >= MAX_PROCESSES || !procs[p].used)
        return;
    set_front(p);
    for (WindowPtr w = wm_first_window(); w; w = wm_next_window(w))
        if (owner_of(w) == p && wm_is_visible(w)) {
            SelectWindow(w);
            break;
        }
}

/* What was opened today, the last one first (1.9: NFToday) */
static struct { char name[32]; int16_t times; } today[24];
static void note_today(const char *name)
{
    int i = 0, last = (int)(sizeof today / sizeof today[0]) - 1;
    while (i < last && today[i].times && strcmp(today[i].name, name))
        i++;
    int16_t times = today[i].times && !strcmp(today[i].name, name) ? today[i].times : 0;
    memmove(&today[1], &today[0], (size_t)i * sizeof today[0]);
    ksnprintf(today[0].name, sizeof today[0].name, "%s", name);
    today[0].times = (int16_t)(times + 1);
    today_n++;
}
int16_t proc_today(int16_t *bad, char badly[32])
{
    *bad = today_bad;
    ksnprintf(badly, 32, "%s", today_badly);
    return today_n;
}
bool proc_today_name(int i, char name[32], int16_t *times)
{
    if (i < 0 || i >= (int)(sizeof today / sizeof today[0]) || !today[i].times)
        return false;
    ksnprintf(name, 32, "%s", today[i].name);
    *times = today[i].times;
    return true;
}

bool proc_opened_by(int p, const char *name)
{
    if (p <= 0 || p >= MAX_PROCESSES || !procs[p].used)
        return false;
    const struct process *by = &procs[procs[p].opener];
    return by->used && by->serial == procs[p].opener_serial && !strcmp(by->name, name);
}

static void opened(struct process *pr)          /* a new one: from where */
{
    note_today(pr->name);
    static uint32_t serial;
    pr->serial = ++serial;
    pr->opener = front;
    pr->opener_serial = procs[front].serial;
}

static bool is_elf(const char *path)
{
    int err;
    struct vfs_file *f = vfs_open(path, VFS_DATA, &err);
    if (!f)
        return false;
    uint8_t m[4] = { 0 };
    int n = vfs_read(f, m, 4);
    vfs_close(f);
    return n == 4 && m[0] == 0x7f && m[1] == 'E' && m[2] == 'L' && m[3] == 'F';
}

/* A classic 68k application: its resource fork has a jump table, CODE 0. */
static bool is_68k(const char *path)
{
    int16_t saved = CurResFile();
    int16_t rf = OpenResFilePath(path);
    UseResFile(saved);
    if (rf < 0)
        return false;
    uint32_t off, len, stack;
    bool r = mac68k_is_app(rf) || mac68k_is_ppc_app(rf, &off, &len, &stack);
    CloseResFile(rf);
    UseResFile(saved);
    return r;
}

/* A PowerPC application's code fragment (9c): the part of its data fork
 * its 'cfrg' resource names, in a kmalloc'd buffer. */
#define PPC_CODE_MAX (24u << 20)
static uint8_t *read_fragment(const char *path, uint32_t off, uint32_t len, uint32_t *got)
{
    void *all = NULL;
    uint32_t n = 0;
    if (vfs_read_file(path, &all, &n, PPC_CODE_MAX) || off > n) {
        kfree(all);
        return NULL;
    }
    if (!len || len > n - off)
        len = n - off;
    if (off)
        memmove(all, (uint8_t *)all + off, len);
    *got = len;
    return all;
}

/* ---- PowerPC shared libraries (9f) ----
 * The Code Fragment Manager asks for a library by its fragment name. It
 * is looked for, as on a Mac, in the application's own file, then in the
 * files of type 'shlb' beside it, then in the Extensions folder
 * (ninefold/Extensions on the card). */
#define LIB_EXTENSIONS "/boot/ninefold/Extensions"

static bool lib_in_resfile(int16_t rf, const char *path, const char *name, struct mac68k_libcode *out)
{
    uint32_t off, len, cur, old;
    if (!mac68k_cfrg_library(rf, name, &off, &len, &cur, &old))
        return false;
    uint32_t got = 0;
    uint8_t *d = read_fragment(path, off, len, &got);
    if (!d)
        return false;
    *out = (struct mac68k_libcode){ d, got, cur, old };
    return true;
}

static bool lib_in_file(const char *path, const char *name, struct mac68k_libcode *out)
{
    int16_t saved = CurResFile();
    int16_t rf = OpenResFilePath(path);
    UseResFile(saved);
    if (rf < 0)
        return false;
    bool ok = lib_in_resfile(rf, path, name, out);
    CloseResFile(rf);
    UseResFile(saved);
    return ok;
}

struct lib_dir { char names[24][VFS_MAX_NAME]; int n; };

static int lib_dir_entry(void *ctx, const struct vfs_dirent *e)
{
    struct lib_dir *d = ctx;
    if (!e->dir && e->type == FOUR_CC('s', 'h', 'l', 'b') && d->n < 24)
        ksnprintf(d->names[d->n++], VFS_MAX_NAME, "%s", e->name);
    return 0;
}

static bool lib_in_folder(const char *dir, const char *skip, const char *name, struct mac68k_libcode *out)
{
    static struct lib_dir d;
    d.n = 0;
    if (vfs_list(dir, lib_dir_entry, &d))
        return false;
    char path[sizeof procs[0].path];
    for (int i = 0; i < d.n; i++) {
        ksnprintf(path, sizeof path, "%s/%s", dir, d.names[i]);
        if (skip && !strcmp(path, skip))
            continue;
        if (lib_in_file(path, name, out))
            return true;
    }
    return false;
}

static bool find_library(void *ctx, const char *name, struct mac68k_libcode *out)
{
    struct process *pr = ctx;
    if (pr->resfile >= 0 && lib_in_resfile(pr->resfile, pr->path, name, out))
        return true;
    char home[sizeof pr->path];
    ksnprintf(home, sizeof home, "%s", pr->path);
    for (int i = (int)strlen(home) - 1; i > 0; i--)
        if (home[i] == '/') {
            home[i] = 0;
            break;
        }
    if (lib_in_folder(home, pr->path, name, out) || lib_in_folder(LIB_EXTENSIONS, pr->path, name, out)) {
        kprintf("process: \"%s\" uses the shared library \"%s\"\n", pr->name, name);
        return true;
    }
    return false;
}

static void release_library(void *ctx, uint8_t *data)
{
    (void)ctx;
    kfree(data);
}

bool proc_is_application(const char *path)
{
    struct vfs_dirent d;
    if (vfs_stat(path, &d) || d.type != FOUR_CC('A', 'P', 'P', 'L'))
        return false;
    return (d.size >= 64 && is_elf(path)) || is_68k(path);
}

static void set_names(struct process *pr, const char *path)
{
    ksnprintf(pr->path, sizeof pr->path, "%s", path);
    const char *name = path;
    for (const char *c = path; *c; c++)
        if (*c == '/')
            name = c + 1;
    ksnprintf(pr->name, sizeof pr->name, "%s", name);
    struct vfs_dirent d;                        /* "Aura.hqx" runs as "Aura" */
    int k;
    if (!vfs_stat(path, &d) && (k = vfs_wrap_ext_len(&d)) && (size_t)k < strlen(pr->name))
        pr->name[strlen(pr->name) - (size_t)k] = 0;
}

/* The stack the process's native code (for a 68k one: the interpreter
 * and the Toolbox it calls) runs on; it starts in proc_main. */
static void start_context(struct process *pr, int p)
{
    pr->ctx.sp = ((uintptr_t)pr->stack + APP_STACK) & ~(uintptr_t)15;
    pr->ctx.lr = (uintptr_t)proc_trampoline;
    pr->ctx.x19 = (uint64_t)p;
    pr->started_us = timer_us();
}

static int launch_68k(int p, const char *path, const char *doc, char *why, int why_cap)
{
    struct process *pr = &procs[p];
    int16_t saved = CurResFile();
    int16_t rf = OpenResFilePath(path);
    UseResFile(saved);
    uint32_t frag_off = 0, frag_len = 0, frag_stack = 0, code_len = 0;
    bool ppc = rf >= 0 && !mac68k_is_app(rf) && mac68k_is_ppc_app(rf, &frag_off, &frag_len, &frag_stack);
    if (rf < 0 || (!ppc && !mac68k_is_app(rf))) {
        if (rf >= 0)
            CloseResFile(rf);
        UseResFile(saved);
        ksnprintf(why, (size_t)why_cap, "it is not an application Ninefold can run");
        return E_INVAL;
    }
    uint8_t *code = ppc ? read_fragment(path, frag_off, frag_len, &code_len) : NULL;
    if (ppc && !code) {
        CloseResFile(rf);
        UseResFile(saved);
        ksnprintf(why, (size_t)why_cap, "its PowerPC code can't be read");
        return E_INVAL;
    }
    pr->m68k = kmalloc(sizeof *pr->m68k);
    pr->stack = kmalloc(APP_STACK);
    pr->resfile = rf;
    set_names(pr, path);
    char lw[100] = "";
    /* R3: a heap of its own, as on a Mac: what its SIZE resource prefers,
     * and room for its stack and A5 world. Its code, its resources and
     * everything it allocates go there, and all of it goes when it quits. */
    struct mac68k_libfinder lf = { find_library, release_library, pr };
    uint32_t world = ppc ? mac68k_ppc_size(code, code_len, frag_stack) : mac68k_world_size(rf);
    if (ppc && world)
        world += mac68k_ppc_libs_size(code, code_len, &lf) + (256u << 10);   /* and room to open more */
    bool heap = world && pr->m68k && pr->stack && new_heap(pr, world);
    THz z = GetZone();
    if (heap)
        SetZone(pr->zone);
    int loaded = !heap ? -1
                 : ppc ? mac68k_load_ppc(pr->m68k, rf, pr->name, code, code_len, frag_stack, &lf, lw, sizeof lw)
                       : mac68k_load(pr->m68k, rf, pr->name, lw, sizeof lw);
    kfree(code);
    code = NULL;
    if (loaded) {
        SetZone(z);
        if (!world && ppc)
            ksnprintf(why, (size_t)why_cap, "its PowerPC code is not in a format Ninefold can read");
        else if (!world)
            ksnprintf(why, (size_t)why_cap, "it has no jump table (CODE 0)");
        else if (!heap)
            ksnprintf(why, (size_t)why_cap, "there is not enough memory");
        else
            ksnprintf(why, (size_t)why_cap, "%s", lw);
        kfree(pr->m68k);
        kfree(pr->stack);
        CloseResFile(rf);
        if (pr->zone) {
            rm_close_zone(pr->zone);
            zone_forget(pr->zone);
            DisposePtr(pr->zone_blk);
        }
        UseResFile(saved);
        memset(pr, 0, sizeof *pr);
        return E_INVAL;
    }
    char home[sizeof pr->path];                 /* its folder: the default directory */
    ksnprintf(home, sizeof home, "%s", path);
    for (int i = (int)strlen(home) - 1; i > 0; i--)
        if (home[i] == '/') {
            home[i] = 0;
            break;
        }
    mac68k_files(pr->m68k, home, doc);
    SetZone(z);
    mac68k_current = NULL;                      /* switch_to sets it */
    pr->used = true;
    opened(pr);
    pr->resfile = rf;
    pr->curres = rf;                            /* its own resources come first, as on a Mac */
    UseResFile(saved);
    GetWMgrPort(&pr->port);
    start_context(pr, p);
    if (ppc)
        kprintf("process: \"%s\" (PowerPC) loaded: code at %08x, data at %08x, %u imports, %u relocations\n",
                pr->name, (unsigned)pr->m68k->frag.addr[0], (unsigned)pr->m68k->frag.addr[1],
                (unsigned)pr->m68k->frag.nimports, (unsigned)pr->m68k->frag.nrelocs);
    else
        kprintf("process: \"%s\" (68k) loaded: A5 world at %08x, %u bytes of jump table\n", pr->name,
                (unsigned)pr->m68k->a5, (unsigned)pr->m68k->jt_size);
    set_front(p);
    run(p);                                     /* until it first waits */
    return 0;
}

int proc_launch(const char *path, char *why, int why_cap) { return proc_open(path, NULL, why, why_cap); }

bool proc_running(const char *path)
{
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (procs[p].used && !strcmp(procs[p].path, path))
            return true;
    return false;
}

int proc_open(const char *path, const char *doc, char *why, int why_cap)
{
    char w[100];
    if (!why) {
        why = w;
        why_cap = sizeof w;
    }
    *why = 0;
    if (cur != 0) {
        ksnprintf(why, (size_t)why_cap, "only the Finder opens applications");
        return E_INVAL;
    }
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (procs[p].used && !strcmp(procs[p].path, path)) {
            proc_bring_front(p);
            /* a 68k application that takes Apple events gets the document
             * as Open Documents, and runs soon to see it (8j) */
            if (doc && (procs[p].m68k ? mac68k_open_document(procs[p].m68k, doc)
                                      : nfae_required(&procs[p].ae, doc)))
                procs[p].wake_us = 0;
            return 0;
        }
    int p = 1;
    while (p < MAX_PROCESSES && procs[p].used)
        p++;
    if (p == MAX_PROCESSES || strlen(path) >= sizeof procs[p].path) {
        ksnprintf(why, (size_t)why_cap, "too many applications are open");
        return E_NOMEM;
    }
    struct process *pr = &procs[p];
    memset(pr, 0, sizeof *pr);
    if (!is_elf(path))
        return launch_68k(p, path, doc, why, why_cap);
    void *file;
    uint32_t len;
    int r = vfs_read_file(path, &file, &len, ELF_MAX_IMAGE + (1u << 20));
    if (r) {
        ksnprintf(why, (size_t)why_cap, "%s", vfs_strerror(r));
        return r;
    }
    char ew[80];
    r = elf_load(file, len, kmalloc, &pr->img, ew, sizeof ew);
    kfree(file);
    if (r) {
        kfree(pr->img.mem);
        memset(pr, 0, sizeof *pr);
        ksnprintf(why, (size_t)why_cap, "it is %s", ew);
        return E_INVAL;
    }
    icache_sync_range((uintptr_t)pr->img.base, pr->img.size);
    pr->stack = kmalloc(APP_STACK);
    if (!pr->stack) {
        kfree(pr->img.mem);
        memset(pr, 0, sizeof *pr);
        ksnprintf(why, (size_t)why_cap, "there is not enough memory");
        return E_NOMEM;
    }
    pr->used = true;
    set_names(pr, path);
    opened(pr);

    /* its resource fork joins the chain, the Finder's current file stays */
    int16_t saved = CurResFile();
    pr->resfile = OpenResFilePath(path);
    pr->curres = pr->resfile >= 0 ? pr->resfile : saved;
    if (!new_heap(pr, 0)) {
        if (pr->resfile >= 0)
            CloseResFile(pr->resfile);
        UseResFile(saved);
        kfree(pr->stack);
        kfree(pr->img.mem);
        memset(pr, 0, sizeof *pr);
        ksnprintf(why, (size_t)why_cap, "there is not enough memory");
        return E_NOMEM;
    }
    UseResFile(saved);
    GetWMgrPort(&pr->port);

    pr->api.magic = NF_API_MAGIC;
    pr->api.version = NF_API_VERSION;
    pr->api.count = (uint16_t)ARRAY_SIZE(nf_table);
    pr->api.table = nf_table;
    pr->api.guest_mem = guest_mem;
    pr->api.path = pr->path;
    pr->api.guest_size = guest_size;
    char home[sizeof pr->path];                 /* its default folder: its own */
    ksnprintf(home, sizeof home, "%s", path);
    for (int i = (int)strlen(home) - 1; i > 0; i--)
        if (home[i] == '/') {
            home[i] = 0;
            break;
        }
    fm_proc_init(&pr->fm, home);

    nfae_required(&pr->ae, doc);                /* Open Application, or Open Documents */
    start_context(pr, p);
    kprintf("process: \"%s\" loaded at %p, %lu KB, %d relocations\n", pr->name, (void *)pr->img.base,
            (unsigned long)(pr->img.size >> 10), pr->img.relocs);
    set_front(p);
    run(p);                                     /* until it first waits */
    return 0;
}

/* ---- faults ---- */
static const char *fault_reason(uint32_t ec)
{
    switch (ec) {
    case 0x07: return "it used the floating-point unit, which native applications can't use yet";
    case 0x00:
    case 0x0e: return "it ran an instruction the processor doesn't know";
    case 0x20:
    case 0x21: return "it jumped to an address with no code";
    case 0x22: return "it jumped to a misaligned address";
    case 0x24:
    case 0x25: return "it used memory it doesn't own";
    case 0x26: return "its stack was misaligned";
    case 0x3c: return "it stopped at a breakpoint";
    default:   return "of a processor exception";
    }
}

void proc_fault(uint64_t esr, uint64_t elr, uint64_t far, const struct trap_frame *tf)
{
    nfhelp_fault();                             /* (one of its helpers: only that one goes) */
    if (!desk || thread_current() != desk || cur == 0 || this_cpu()->noff != 0)
        return;                                 /* not an application's, or inside a lock */
    struct process *pr = &procs[cur];
    uint32_t ec = (uint32_t)(esr >> 26) & 0x3f;
    ksnprintf(pr->why, sizeof pr->why, "%s", fault_reason(ec));
    uintptr_t b = (uintptr_t)pr->img.base;
    kprintf("process: \"%s\" crashed: %s (ESR %08lx, PC %016lx = image + %lx, FAR %016lx)\n", pr->name,
            pr->why, (unsigned long)esr, (unsigned long)elr,
            (unsigned long)(elr >= b && elr < b + pr->img.size ? elr - b : 0), (unsigned long)far);
    pr->esr = (uint32_t)esr;
    pr->far = far;
    pr->at[0] = elr;
    mutex_drop_all();                           /* it may have been in the middle of reading a file */
    if (tf) {                                   /* where it came from: the return address */
        pr->at[1] = tf->x[30];
        pr->at[2] = tf->x[29];
        uint64_t lr = tf->x[30];
        kprintf("process: \"%s\": x30 %016lx = image + %lx, x29 %016lx\n", pr->name, (unsigned long)lr,
                (unsigned long)(lr >= b && lr < b + pr->img.size ? lr - b : 0), (unsigned long)tf->x[29]);
    }
    pr->crashed = pr->done = true;
    /* Back to the Finder for good: its stack (and the exception frame on
     * it) is abandoned. The Finder runs with interrupts on. */
    cur = 0;
    load_port(0);
    UseResFile(procs[0].curres);
    SetZone(SystemZone());
    struct context gone;
    __asm__ volatile("msr daifclr, #2" ::: "memory");
    context_switch(&gone, &procs[0].ctx);
}
