#pragma once
/*
 * Classic 68k Macintosh applications on Ninefold (docs/MAC68K.md).
 * Original code.
 *
 * A 68k application is a file whose resource fork holds the program as
 * 'CODE' resources (Inside Macintosh: Processes, the Segment Loader).
 * Ninefold runs it with its 68020 interpreter (src/m68k) and answers its
 * Toolbox calls, A-line traps, with its own native Toolbox: the trap
 * dispatcher reads the parameters from the 68k stack or registers, calls
 * the native routine and puts the result back. Toolbox data the program
 * sees (windows, ports, handles, menus) is already in guest memory in the
 * Mac's own layout, so the program reads and writes it directly.
 *
 * This file is portable C (no kernel calls): the host tests run a real
 * 68k application through it. The kernel's Process Manager (process.c)
 * gives each application its own stack and switches between them.
 *
 * What it is not: it does not contain or need any Apple ROM or system
 * software. Every routine behind a trap is Ninefold's own.
 */
#include "m68k/m68k.h"
#include "ppc/ppc.h"
#include "ppc/pef.h"
#include "toolbox/mactypes.h"
#include "toolbox/filemgr.h"
#include "toolbox/eventmgr.h"
#include "sane/sane.h"

#define MAC68K_STACK   (64 * 1024)      /* the application's 68k stack */
#define MAC68K_MAXSEG  64
#define MAC68K_MAXCB   32
#define MAC68K_MAXRES  16               /* resource files it opened itself */
#define MAC68K_MAXAEH  32               /* Apple event handlers */
#define MAC68K_MAXAEQ  8                /* Apple events waiting */
#define MAC68K_MAXDA   4                /* desk accessories open at once */

/* An Apple event on its way (8k): the data handle of its 'aevt'
 * descriptor, who sent it (a process; -1 for the system, which wants no
 * reply), how (kAENoReply 1, kAEQueueReply 2, kAEWaitReply 3) and its
 * return ID, which the reply carries back. */
struct stdc;
struct mac68k_threads;
struct mac68k_ot;
struct mac68k_timers;
struct mac68k_nm;
struct mac68k_drag;
struct mac68k_tcp;
struct mac68k_print;

struct mac68k_ae {
    Handle ev;
    int16_t from;
    uint8_t mode;
    int16_t rtid;
};

#define MAC68K_PPC_LIBS 16                /* shared libraries an application can have */
/* Where a PowerPC application's shared libraries come from (9f): the
 * host looks for the library fragment called `name` (the application's
 * own file, then beside it, then the Extensions folder) and gives its
 * bytes, which `release` gives back, and its versions from 'cfrg'. */
struct mac68k_libcode {
    uint8_t *data;
    uint32_t len;
    uint32_t current, old_def;          /* 0: no version */
};
struct mac68k_libfinder {
    bool (*find)(void *ctx, const char *name, struct mac68k_libcode *out);
    void (*release)(void *ctx, uint8_t *data);
    void *ctx;
};
/* A desk accessory it opened (deskmgr.inc) */
struct mac68k_da {
    Handle drvr, dce;                   /* the 'DRVR' resource; its device control entry */
    uint32_t pb;                        /* a parameter block for its calls, then an EventRecord */
    int16_t refnum, resfile;            /* resfile: its own file's, or 0 (the application's chain) */
    uint32_t last_run;                  /* the tick of its last accRun */
    uint8_t name[256];
};

struct mac68k_app {
    struct m68k_cpu cpu;                /* first: the exception hook gets back to the app from it */
    int16_t resfile;                    /* its resource fork: CODE and its other resources */
    uint8_t name[32];                   /* CurApName, a Pascal string */
    bool mbar_hidden;                   /* it set MBarHeight to 0: the menu bar is hidden while it is in front */
    Ptr world;                          /* stack, then the A5 world (NewPtrClear) */
    uint32_t a5, stack_top, jt, jt_size;
    Handle seg[MAC68K_MAXSEG];          /* loaded CODE segments */
    uint32_t qd_port_var;               /* &qd.thePort from InitGraf, or 0 */
    bool done, crashed;
    bool ending;                        /* its libraries' term routines are running (9f) */
    bool bad_reported;                  /* the Memory Manager refused something of its (R3) */
    char why[160];                      /* how it crashed: "it ..." */
    int depth;                          /* calls from the Toolbox back into 68k code */
    uint32_t filter, track;             /* the 68k ModalDialog filter / TrackControl action now */
    struct { uint32_t ref, proc; int16_t item; } actions[MAC68K_MAXCB], users[MAC68K_MAXCB];
    uint32_t patch_tb[1024], patch_os[256];   /* SetTrapAddress: 68k routines in place of traps */
    uint64_t traps;                     /* statistics */
    struct fm_proc fm;                  /* its open files, working directories, default folder */
    Handle app_parms;                   /* AppParmHandle: the documents it was opened with */
    int16_t res_opened[MAC68K_MAXRES];  /* resource files to close when it ends */
    struct mac68k_da das[MAC68K_MAXDA]; /* its desk accessories */
    struct sane_state sane;             /* its floating-point environment (FP68K) */
    /* Apple events (8j, 8k): its handlers, the events waiting for it, the
     * one WaitNextEvent gave it, the one being handled
     * (AEGetTheCurrentEvent), the ones suspended with the reply each
     * owes, and the reply it waits for in AESend */
    bool ae_aware;                      /* its 'SIZE' says isHighLevelEventAware */
    struct { uint32_t cls, id, proc, refcon; } ae_handlers[MAC68K_MAXAEH];
    struct mac68k_ae ae_queue[MAC68K_MAXAEQ];
    int ae_queued;
    struct mac68k_ae ae_received;       /* .ev 0: none */
    Handle ae_current;
    bool ae_suspended;                  /* AESuspendTheCurrentEvent was called */
    struct { struct mac68k_ae ae; Handle reply; } ae_held[MAC68K_MAXAEQ];
    bool ae_waiting;                    /* in AESend, for the reply to ae_wait_rtid */
    int16_t ae_wait_rtid, ae_wait_from;
    Handle ae_reply;                    /* it came */
    /* A PowerPC application (9c): its code fragment, its PowerPC stack
     * and processor. The 68k processor above stays: the Toolbox glue and
     * callbacks run on it, as on a Power Macintosh. */
    bool ppc;
    bool ppc_started;                   /* its init routine has run */
    struct pef_fragment frag;
    Ptr ppc_stack;
    uint32_t ppc_stack_top;
    struct ppc_cpu pcpu;
    uint64_t ppc_calls;                 /* InterfaceLib calls, a statistic */
    /* The routine descriptors NewRoutineDescriptor made, so the same
     * (routine, procInfo, ISA) gives the same UPP back */
    Ptr ppc_rd[64];
    /* its threads (ThreadsLib), made when it first calls the Thread
     * Manager; ppc_switched: a call loaded another thread's registers */
    struct mac68k_threads *threads;
    bool ppc_switched;
    /* its Open Transport endpoints (opentransport.inc), made when it
     * first opens one */
    struct mac68k_ot *ot;
    /* its Time Manager and VBL tasks (timemgr.inc), from its first InsTime or VInstall */
    struct mac68k_timers *timers;
    struct mac68k_nm *nm;               /* Notification Manager requests (notify.inc) */
    struct mac68k_drag *drag;           /* Drag Manager handlers and drags (dragmgr.inc) */
    /* its MacTCP streams (mactcp.inc), made when it first uses the driver */
    struct mac68k_tcp *tcp;
    /* Colour QuickDraw (cqd.inc): the current GDevice (TheGDevice), the
     * last QDError, and which palette each window has (window -1: the
     * application's default) */
    uint32_t gdevice;
    int16_t qd_err;
    struct { uint32_t win, pal; } palettes[16];
    /* the Print Manager (printing.inc) */
    struct mac68k_print *print;
    int ppc_nrd;
    /* Its shared libraries (9f): the ones it imports, loaded before it,
     * and the ones it opens with GetSharedLibrary. Ninefold's own
     * (InterfaceLib, MathLib ...) have no fragment. */
    struct mac68k_ppclib {
        char name[64];
        int8_t builtin;                 /* -1: a PEF fragment; else which of Ninefold's */
        bool inited;                    /* its initialization routine has run */
        bool imported;                  /* another fragment imports it: it stays loaded */
        int16_t opened;                 /* GetSharedLibrary connections to it */
        struct pef_fragment frag;
    } ppc_libs[MAC68K_PPC_LIBS];
    int ppc_nlibs;
    struct mac68k_libfinder libfinder;
    /* its C library (StdCLib), made when first used: Ninefold's state,
     * and the block of its memory with errno and _iob */
    struct stdc *stdc;
    uint32_t stdc_data;
};

/* What the host does when an application must end at once (ExitToShell,
 * or a crash: app->crashed and app->why say which). The kernel switches
 * away for good; if it returns, the trap returns and mac68k_run stops. */
struct mac68k_hooks {
    void (*ended)(struct mac68k_app *app);
    bool (*breathe)(void);              /* between instructions: true if other programs ran meanwhile */
    void (*log)(const char *msg);       /* DebugStr, and what the dispatcher has to say */
    void (*trap)(struct mac68k_app *app, uint16_t word);   /* each A-trap, if set (for tracing) */
    /* The Process Manager's processes (0: the Finder), for _OSDispatch;
     * unset (the host tests): the application is the only process. */
    int (*proc_current)(void);
    int (*proc_front)(void);
    const char *(*proc_name)(int p);    /* NULL: no such process */
    const char *(*proc_path)(int p);    /* its application file, or NULL */
    void (*proc_bring_front)(int p);
    /* Apple events between processes (8k); unset: an application can
     * send only to itself. ae_send delivers `ae` to process `to` (taking
     * the handle on noErr): procNotFound, or connectionInvalid (-609) if
     * it doesn't take Apple events. ae_reply gives process `to` the reply
     * (an 'ansr' event's handle) to the event it sent with return ID
     * `rtid` and `mode`, taking the handle on noErr. ae_wait lets the
     * others run until app->ae_reply is set, process `from` has ended
     * (false), or TickCount() reaches `until`. */
    OSErr (*ae_send)(int to, const struct mac68k_ae *ae);
    OSErr (*ae_reply)(int to, Handle reply, int16_t rtid, uint8_t mode);
    bool (*ae_wait)(struct mac68k_app *app, uint32_t until, int from);
    /* The Notification Manager's requests (notify.inc), shown by the
     * Process Manager and the desktop; unset: nothing is shown, and the
     * response comes at once. nm_post: process p's request, with a mark
     * in the Application menu or not, a small icon (32 bytes) or NULL,
     * an alert's text or NULL; its id, or 0 if there is no room.
     * nm_alert_done: its alert has been dismissed (or it has none). */
    int (*nm_post)(int p, bool mark, const uint8_t *sicn, const char *text);
    void (*nm_remove)(int id);
    bool (*nm_alert_done)(int id);
    /* The Drag Manager (dragmgr.inc). window_app: the 68k application
     * window w belongs to, NULL if none does (the Finder's windows);
     * unset: every window is the running application's. drag_enter: make
     * `app` the running application for a moment, on this stack (its
     * port, resource files, heap, low memory), to call its handlers;
     * what it returns goes to drag_leave, which goes back. The two must
     * not let another process run in between. */
    struct mac68k_app *(*window_app)(uint32_t w);
    int (*drag_enter)(struct mac68k_app *app);
    void (*drag_leave)(int token);
    /* Native programs in drags (since 0.66). window_native: the native
     * process window w belongs to (window_app gave NULL), 0 if none;
     * native_enter: make native process p the running one for a moment,
     * as drag_enter does (what it returns goes to drag_leave). Unset: no
     * native program takes drags. The current process is proc_current's. */
    int (*window_native)(uint32_t w);
    int (*native_enter)(int p);
    /* Drops on the Finder. finder_folder: whether the Finder takes a drop
     * at global (gx, gy), and in which folder (a VFS path). finder_drop:
     * take one, later, in the Finder's own time: move or copy the files at
     * these paths into `dir` (as the Finder does with its own drags), and
     * save `text` (len bytes, if not NULL) there as a text clipping named
     * `name` ("" for the usual name); false if it can't. Unset: the Finder
     * takes no drops. */
    bool (*finder_folder)(int gx, int gy, char *dir, int cap);
    bool (*finder_drop)(const char *dir, char (*paths)[256], int n, const uint8_t *text, uint32_t len,
                        const char *name);
    /* finder_hilite (0.67): on, frame the place the Finder would take a
     * drop at global (gx, gy) (moving the frame if it was elsewhere, or
     * taking it away if there's no such place); off, take it away. */
    void (*finder_hilite)(int gx, int gy, bool on);
    /* finder_folder's `dir` for the Bin (0.68): no folder, but drags
     * with files go there (each to its volume's Bin); others don't. */
#define MAC68K_BIN_DIR ":Bin"

};
extern struct mac68k_hooks mac68k_hooks;
/* The application the traps and callbacks are for (the kernel sets it
 * when it switches processes). */
extern struct mac68k_app *mac68k_current;

/* Is this resource file a 68k application (it has 'CODE' 0)? */
bool mac68k_is_app(int16_t resfile);

/* ---- PowerPC applications (9c; docs/PPC.md) ---- */
/* Find a library fragment called `name` (case doesn't matter) in this
 * resource file's 'cfrg' 0: for the PowerPC, in the data fork. Then where
 * it is (length 0: to the end) and its versions. For hosts' finders. */
bool mac68k_cfrg_library(int16_t resfile, const char *name, uint32_t *offset, uint32_t *length,
                         uint32_t *current, uint32_t *old_def);
/* The memory the libraries the fragment imports (and theirs) need, found
 * with lf; what can't be found counts nothing. */
uint32_t mac68k_ppc_libs_size(const uint8_t *code, uint32_t len, const struct mac68k_libfinder *lf);
/* Is this resource file a PowerPC application: a 'cfrg' 0 resource with
 * an application fragment for the PowerPC in the data fork? Then where
 * the fragment is (length 0: to the end of the data fork) and the stack
 * it asks for (0: the default). */
bool mac68k_is_ppc_app(int16_t resfile, uint32_t *offset, uint32_t *length, uint32_t *stack);
/* The memory it needs: its sections, stacks and a little more; 0 if the
 * fragment is not a PEF container Ninefold can read. */
uint32_t mac68k_ppc_size(const uint8_t *code, uint32_t len, uint32_t stack);
/* Set up the PowerPC application whose resources are in `resfile` and
 * whose code fragment is code[0..len): its sections, imports, stack and
 * processor. 0, or -1 with a sentence in `why`. mac68k_run, _files and
 * _unload then work as for a 68k application. */
int mac68k_load_ppc(struct mac68k_app *app, int16_t resfile, const char *name, const uint8_t *code,
                    uint32_t len, uint32_t stack, const struct mac68k_libfinder *lf, char *why, int cap);
/* The memory its stack and A5 world need (from CODE 0), or 0 if CODE 0
 * is missing or unreadable. The Process Manager makes its heap that much
 * bigger. */
uint32_t mac68k_world_size(int16_t resfile);
/* Set up the application in `resfile` (open, any current file): its A5
 * world, jump table and CPU. 0, or -1 with a sentence in `why`. */
int mac68k_load(struct mac68k_app *app, int16_t resfile, const char *name, char *why, int cap);
/* Run it until it quits or crashes, or until `budget` instructions have
 * run (0: no limit). Returns false once it has ended. */
bool mac68k_run(struct mac68k_app *app, uint64_t budget);
/* Its files (after mac68k_load, before it runs): the default folder is
 * the VFS folder `home` (where the application is), and `doc`, if not
 * NULL, is a document to open, given to it as the Finder does
 * (AppParmHandle: CountAppFiles, GetAppParms). */
void mac68k_files(struct mac68k_app *app, const char *home, const char *doc);
/* Give back its memory and close its files (its own resource file is the
 * caller's to close). */
void mac68k_unload(struct mac68k_app *app);
/* An 'odoc' Apple event for a document opened in the Finder while the
 * application runs; false if it doesn't take Apple events (then nothing
 * is sent). */
bool mac68k_open_document(struct mac68k_app *app, const char *path);

/* ---- Apple events between processes (8k), for the Process Manager ---- */
/* Queue an event for it (it then owns the handle). False if it doesn't
 * take Apple events or too many are waiting: the handle is still the
 * caller's. */
bool mac68k_ae_post(struct mac68k_app *app, const struct mac68k_ae *ae);
/* The reply to an event it sent: taken if it waits for this one, or
 * (queue) queued as an Answer event for its 'ansr' handler. False: not
 * taken, the handle is still the caller's. */
bool mac68k_ae_reply(struct mac68k_app *app, Handle reply, int16_t rtid, bool queue);
/* For the Event Manager (em_hooks.high_level): its next Apple event as a
 * kHighLevelEvent record, if mask has highLevelEventMask. */
bool mac68k_high_level_event(struct mac68k_app *app, uint16_t mask, EventRecord *e, bool remove);
/* A new Apple event (class, ID, a new return ID), addressed to nobody in
 * particular, with no parameters: its data handle, or 0. And an Answer
 * event for return ID `rtid`, with keyErrorNumber if err isn't noErr. */
Handle mac68k_ae_new(uint32_t cls, uint32_t id, int16_t *rtid);
Handle mac68k_ae_answer(int16_t rtid, OSErr err);
OSErr mac68k_ae_error(Handle reply);    /* its keyErrorNumber, noErr if none */
/* Read an event: its class and ID, and (if not NULL) the paths of the
 * FSSpecs in its direct object, a list (at most max, each cap bytes);
 * the number found. */
int mac68k_ae_read(Handle ev, uint32_t *cls, uint32_t *id, char (*paths)[256], int max);
/* The Finder's drag of icons (the files at these paths), with the Drag
 * Manager, from global point `start` and with this outline, so that
 * applications' windows can take the files (flavorTypeHFS items): 1 if
 * one took them, 0 if not (then *end is where the mouse came up, for the
 * Finder's own drop), -1 if there was no room for the drag. */
int mac68k_finder_drag(char (*paths)[256], int n, RgnHandle rgn, Point start, Point *end);
/* Native process p has ended: its drag handlers and drags go. */
void mac68k_drag_native_gone(int p);
/* Low memory the application sees, brought up to date (after a switch). */
void mac68k_sync(struct mac68k_app *app);
/* Where desk accessory files are looked for (NULL: ninefold/Indigo Menu Items on the boot volume) */
void mac68k_set_da_folder(const char *path);
/* The System Folder FindFolder answers with (NULL: ninefold on the boot volume) */
void mac68k_set_system_folder(const char *path);

/* Where the dispatcher keeps its stubs in low memory (see dispatch.c). */
#define MAC68K_TB_STUBS  0x3000         /* 1024 x 2 bytes: each trap word, auto-pop */
#define MAC68K_OS_STUBS  0x3800         /* 256 x 4 bytes: each trap word, then RTS */
#define MAC68K_RETURN    0x3C00         /* where callbacks into 68k code return to */
#define MAC68K_EXIT      0x3C04         /* _ExitToShell, if main returns */
#define MAC68K_STDFILTER 0x3C08         /* GetStdFilterProc's filter: FALSE, Ninefold's own handling */
#define MAC68K_IODONE    0x3C14         /* JIODone: an RTS, where a driver's queued call ends */
/* PowerPC (9c): three `sc` instructions. An InterfaceLib transition
 * vector points at the first (its TOC word is the call's number); the
 * second is the return address of a call from the Toolbox into PowerPC
 * code; the third, of the application's main routine. */
#define MAC68K_PPC_IMPORT 0x3C20
#define MAC68K_PPC_RETURN 0x3C24
#define MAC68K_PPC_EXIT   0x3C28
#define MAC68K_PPC_THREAD_END 0x3C2C    /* a fourth: where a thread's entry routine returns to */
#define MAC68K_THREAD_END 0x3C30        /* 68k: where a thread's entry routine returns to */
