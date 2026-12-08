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
#include "toolbox/mactypes.h"
#include "toolbox/filemgr.h"
#include "sane/sane.h"

#define MAC68K_STACK   (64 * 1024)      /* the application's 68k stack */
#define MAC68K_MAXSEG  64
#define MAC68K_MAXCB   32
#define MAC68K_MAXRES  16               /* resource files it opened itself */
#define MAC68K_MAXAEH  32               /* Apple event handlers */
#define MAC68K_MAXAEQ  8                /* Apple events waiting */

struct mac68k_app {
    struct m68k_cpu cpu;                /* first: the exception hook gets back to the app from it */
    int16_t resfile;                    /* its resource fork: CODE and its other resources */
    uint8_t name[32];                   /* CurApName, a Pascal string */
    Ptr world;                          /* stack, then the A5 world (NewPtrClear) */
    uint32_t a5, stack_top, jt, jt_size;
    Handle seg[MAC68K_MAXSEG];          /* loaded CODE segments */
    uint32_t qd_port_var;               /* &qd.thePort from InitGraf, or 0 */
    bool done, crashed;
    char why[160];                      /* how it crashed: "it ..." */
    int depth;                          /* calls from the Toolbox back into 68k code */
    uint32_t filter, track;             /* the 68k ModalDialog filter / TrackControl action now */
    struct { uint32_t ref, proc; int16_t item; } actions[MAC68K_MAXCB], users[MAC68K_MAXCB];
    uint32_t patch_tb[1024], patch_os[256];   /* SetTrapAddress: 68k routines in place of traps */
    uint64_t traps;                     /* statistics */
    struct fm_proc fm;                  /* its open files, working directories, default folder */
    Handle app_parms;                   /* AppParmHandle: the documents it was opened with */
    int16_t res_opened[MAC68K_MAXRES];  /* resource files to close when it ends */
    struct sane_state sane;             /* its floating-point environment (FP68K) */
    /* Apple events (8j): its handlers, the events waiting for it (data
     * handles of 'aevt' descriptors), the one WaitNextEvent gave it, and
     * the one being handled (AEGetTheCurrentEvent) */
    bool ae_aware;                      /* its 'SIZE' says isHighLevelEventAware */
    struct { uint32_t cls, id, proc, refcon; } ae_handlers[MAC68K_MAXAEH];
    Handle ae_queue[MAC68K_MAXAEQ];
    int ae_queued;
    Handle ae_received, ae_current;
    bool ae_suspended;                  /* AESuspendTheCurrentEvent was called */
};

/* What the host does when an application must end at once (ExitToShell,
 * or a crash: app->crashed and app->why say which). The kernel switches
 * away for good; if it returns, the trap returns and mac68k_run stops. */
struct mac68k_hooks {
    void (*ended)(struct mac68k_app *app);
    void (*log)(const char *msg);       /* DebugStr, and what the dispatcher has to say */
    /* The Process Manager's processes (0: the Finder), for _OSDispatch;
     * unset (the host tests): the application is the only process. */
    int (*proc_current)(void);
    int (*proc_front)(void);
    const char *(*proc_name)(int p);    /* NULL: no such process */
    const char *(*proc_path)(int p);    /* its application file, or NULL */
    void (*proc_bring_front)(int p);
};
extern struct mac68k_hooks mac68k_hooks;
/* The application the traps and callbacks are for (the kernel sets it
 * when it switches processes). */
extern struct mac68k_app *mac68k_current;

/* Is this resource file a 68k application (it has 'CODE' 0)? */
bool mac68k_is_app(int16_t resfile);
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
/* Low memory the application sees, brought up to date (after a switch). */
void mac68k_sync(struct mac68k_app *app);

/* Where the dispatcher keeps its stubs in low memory (see dispatch.c). */
#define MAC68K_TB_STUBS  0x3000         /* 1024 x 2 bytes: each trap word, auto-pop */
#define MAC68K_OS_STUBS  0x3800         /* 256 x 4 bytes: each trap word, then RTS */
#define MAC68K_RETURN    0x3C00         /* where callbacks into 68k code return to */
#define MAC68K_EXIT      0x3C04         /* _ExitToShell, if main returns */
#define MAC68K_STDFILTER 0x3C08         /* GetStdFilterProc's filter: FALSE, Ninefold's own handling */
