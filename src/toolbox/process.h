#pragma once
/*
 * Process Manager - original code; the cooperative model follows Inside
 * Macintosh: Processes (chapter 1) and the Event Manager's description of
 * WaitNextEvent in Macintosh Toolbox Essentials, chapter 2.
 *
 * Native applications (AArch64 code, docs/NATIVE.md) run beside the
 * desktop (the Finder, process 0), all on the desktop's kernel thread:
 * each application has its own stack, and control passes between them
 * only inside the Event Manager, when an application asks for an event
 * that is not there yet (WaitNextEvent, GetNextEvent), as on Mac OS from
 * MultiFinder to Mac OS 9. So the Toolbox never runs on two stacks at
 * once and needs no locks.
 *
 * Events go to the process they belong to: a click to the owner of the
 * window it lands in (the menu bar: the front process; the desktop: the
 * Finder), keys to the front process, update and activate events to the
 * window's owner. A click in another process's window brings that
 * process to the front, and its menu bar with it.
 *
 * As on Mac OS, applications share one address space with no memory
 * protection. A fault in an application (a bad pointer, an undefined
 * instruction) ends that application, not the system, when it happens
 * outside the kernel's locks.
 */
#include "toolbox/mactypes.h"

/* ---- Toolbox API ---- */
void ExitToShell(void) __attribute__((noreturn));   /* quit: close everything it opened */

/* ---- native ---- */
#define MAX_PROCESSES 32                /* the Finder and 31 applications (0.79: was 15) */

void proc_init(void);                   /* on the desktop thread, after the Toolbox is up */
/* Load and start the application at `path` (a FAT or HFS file whose data
 * fork is an AArch64 ELF image, docs/NATIVE.md, or whose resource fork
 * holds 68k 'CODE', docs/MAC68K.md), or bring it to the front
 * if it runs already. 0 or an error (errors.h); `why` (may be NULL) gets a
 * sentence for the user on failure. */
int proc_launch(const char *path, char *why, int why_cap);
/* The same with a document for it to open (NULL: none). A 68k
 * application gets it as the Finder gave it (AppParmHandle, and an Open
 * Documents Apple event if it takes them); one already running is brought
 * to the front and gets Open Documents if it takes Apple events (8j); a
 * native one is only brought to the front. */
int proc_open(const char *path, const char *doc, char *why, int why_cap);
int16_t proc_today(int16_t *bad, char badly[32]);              /* programs opened since the start; those that quit badly, and the last of them */
bool proc_today_name(int i, char name[32], int16_t *times);    /* them, from 0, the last one first */
bool proc_is_application(const char *path);   /* a native or 68k application? */
/* Any process: asks the Finder to open a file or program (as if it were
 * double-clicked) when it next runs; the Finder takes them in turn. */
void proc_request_open(const char *path);
bool proc_take_open_request(char *path, int cap);
int proc_current(void);                  /* 0: the Finder */
int proc_front(void);
uint64_t proc_time(int p);               /* microseconds of processor time it has had (0.81) */
bool proc_ask_quit(int p);               /* sends it a Quit Application event; no answer is waited for */
int proc_count(void);                    /* applications running, the Finder not counted */
const char *proc_name(int p);            /* NULL if no such process */
bool proc_running(const char *path);     /* the application at `path`? */
const char *proc_path(int p);            /* its application file; NULL: the Finder, or none */
bool proc_opened_by(int p, const char *name);     /* by the program of that name, which still runs (2.0) */
void proc_bring_front(int p);
uint32_t proc_used(int p);                /* the higher, the later it was last in front (2.3) */
bool proc_full_screen(int p);            /* it has put the menu bar away */
void proc_hide(int p);                   /* as with the Application menu */
bool proc_hidden(int p);
/* About This Computer: the memory process p (1..) was given (its heap,
 * stack and code) and how much of its heap is in use. false: no such
 * application. */
bool proc_memory(int p, uint32_t *given, uint32_t *used);
struct icon32;
const struct icon32 *proc_icon(int p);      /* its icon (32x32); NULL: the Finder or none */                  /* hidden with the Application menu */
/* An application that ended badly since the last call: a sentence for an
 * alert ("The application "Sketch" has unexpectedly quit..."); false if
 * none. The desktop asks between events. */
bool proc_take_notice(char *buf, int cap);
/* The one it is about (2.3): its file, how long it ran, and the page
 * about it on the card ("": none could be written). */
struct proc_ended { char name[64], path[256], report[256]; uint32_t ran_s; };
const struct proc_ended *proc_bad_end(void);
/* Notification Manager requests (IM Processes ch. 5) that applications
 * posted: the next alert text not yet shown, with its request's id; then
 * proc_nm_alert_done(id) once the user has dismissed it. proc_nm_icon:
 * the small icon (a 'SICN', 32 bytes) of a request that has one, which
 * the Application menu's title alternates with; NULL: none. */
bool proc_take_nm_alert(char *buf, int cap, int *id);
void proc_nm_alert_done(int id);
/* Around an alert the desktop shows over another program: it gets the
 * keys, and answering it leaves that program in front. */
void proc_notice_up(bool up);
void proc_wheel(int up);                    /* the mouse's wheel turned (1.0) */
const uint8_t *proc_nm_icon(void);
/* The Finder's Apple events (8k), from applications. After WaitNextEvent
 * gave it a kHighLevelEvent: the event's class and ID, and the paths of
 * the FSSpecs in its direct object (at most max); false if there is none.
 * Then proc_finder_done with the result, which goes back in the reply if
 * the sender wants one. */
bool proc_finder_event(uint32_t *cls, uint32_t *id, char (*paths)[256], int max, int *npaths);
void proc_finder_done(OSErr err);
/* Shut Down and Restart: ask every application to quit with a Quit
 * Application Apple event, and wait (up to 20 seconds) while they do.
 * True when none is left; false, with a sentence in why, if one doesn't
 * take Apple events (nothing is sent then), answers with an error (it
 * was cancelled) or is still open. */
bool proc_quit_all(char *why, int cap);
/* How many applications have ended since boot: the desktop rereads the
 * folder it shows when this changes (an application may have saved files). */
unsigned proc_ends(void);
/* exceptions.c: a fault on the desktop thread. Returns only if it is not
 * an application's (the system then stops). */
/* The registers the exception vectors save (exceptions.c). */
struct trap_frame {
    uint64_t x[31];
    uint64_t elr, spsr, pad;
};
/* The timer's word to the process manager, at the end of an interrupt. */
void proc_tick(const struct trap_frame *tf);
/* A program that has stopped asking for events, and ending one without
 * asking it (what it had not saved is lost). */
bool proc_hung(int p);
bool proc_force_quit(int p);
void proc_fault(uint64_t esr, uint64_t elr, uint64_t far, const struct trap_frame *tf);
