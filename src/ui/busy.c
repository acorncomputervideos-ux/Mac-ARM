/*
 * The busy pointer: see busy.h. Programs share one thread and take turns,
 * so while one is at work nothing else there runs, the pointer's drawing
 * included. A thread of its own therefore watches for that, and turns the
 * hourglass on another core. Original code.
 */
#include "ui/busy.h"
#include "ui/busy_art.h"
#include "gfx/gfx.h"
#include "toolbox/nfsys.h"
#include "toolbox/process.h"
#include "sched.h"
#include "timer.h"
#include "kprintf.h"

#define PATIENCE_US 500000              /* what is over sooner needs no hourglass */
#define STEP_MS     90

static volatile uint64_t since;         /* at work since then; 0: waiting for input */
static volatile bool asked, shown;
static bool watch;
static int holds;

static void ask(void) { asked = watch || holds > 0 || nfsys_front_busy(); }

void busy_rest(bool rest)
{
    ask();
    uint64_t t = since;
    static int told;
    if (rest && t && timer_us() - t > 400000 && told < 60) {     /* for log.txt */
        told++;
        kprintf("busy: %s kept everyone waiting for %u ms\n", proc_name(proc_current()) ? proc_name(proc_current()) : "the Finder",
                (unsigned)((timer_us() - t) / 1000));
    }
    since = rest ? 0 : timer_us();
    if (rest && shown && !asked && gfx_cursor_busy(NULL, 0, 0, 0, 0))
        shown = false;                      /* (if not, the thread does it) */
}

void busy_watch(bool on) { watch = on; ask(); }
void busy_hold(bool on) { holds = MAX(holds + (on ? 1 : -1), 0); ask(); }

static void busy_thread(void *arg)
{
    (void)arg;
    static uint32_t px[BUSY_N * BUSY_N];
    for (int frame = 0;; thread_sleep_ms(STEP_MS)) {
        uint64_t t = since;
        if (!asked && (!t || timer_us() - t < PATIENCE_US)) {
            if (shown && gfx_cursor_busy(NULL, 0, 0, 0, 0))
                shown = false;
            frame = 0;
            continue;
        }
        for (int i = 0; i < BUSY_N * BUSY_N; i++)
            px[i] = busy_pal[busy_art[frame][i]];
        shown = true;
        gfx_cursor_busy(px, BUSY_N, BUSY_N, BUSY_N / 2, BUSY_N / 2);
        frame = (frame + 1) % BUSY_FRAMES;
    }
}

void busy_init(void)
{
    if (!thread_create("pointer", busy_thread, NULL, -1))
        kprintf("busy: no thread for the hourglass\n");
}
