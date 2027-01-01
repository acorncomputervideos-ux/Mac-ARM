/* Helpers on the other cores, and borrowed memory: see nfhelp.h. Original code. */
#include "toolbox/nfhelp.h"
#include "toolbox/process.h"
#include "toolbox/eventmgr.h"
#include "heap.h"
#include "kprintf.h"
#include "sched.h"
#include "timer.h"
#include "vfs.h"

enum { MOST = 3, LOANS = 64, STACK = 64 << 10 };
static struct helper { struct thread *t; volatile bool here; } helpers[MOST];
static volatile bool stop;
static int owner = -1, began;
static bool (*volatile work)(void *, int16_t);
static void *about;
static spinlock_t lock = SPINLOCK_INIT("helpers");
static const char rest;
static struct { void *p; int owner; } loans[LOANS];

static void helper(void *arg)
{
    int n = (int)(uintptr_t)arg;
    /* (fpcr) */
    __asm__ volatile("msr s3_3_c4_c4_0, xzr");
    while (!stop) {
        if (work(about, (int16_t)n)) {
            thread_yield();             /* the sound, the network and the disk go first */
        } else {
            spin_lock(&lock);
            sleep_on(&rest, &lock, timer_us() + 1500);
            spin_unlock(&lock);
        }
    }
    __atomic_store_n(&helpers[n].here, false, __ATOMIC_RELEASE);
}
static int there(void)
{
    int k = 0;
    for (int i = 0; i < MOST; i++)
        k += __atomic_load_n(&helpers[i].here, __ATOMIC_ACQUIRE);
    return k;
}
static void dismiss(void)
{
    stop = true;
    uint64_t t0 = timer_us();
    while (there() && timer_us() - t0 < 500000)
        thread_sleep_ms(1);
    for (int i = 0; i < MOST; i++)      /* one that never comes back from its work is taken off it */
        if (helpers[i].here) {
            kprintf("helpers: number %d would not stop\n", i);
            thread_doom(helpers[i].t);
            while (helpers[i].here && !thread_gone(helpers[i].t))
                thread_sleep_ms(2);
            helpers[i].here = false;
        }
    owner = -1, began = 0;
}
int16_t NFHelpersStart(bool (*step)(void *, int16_t), void *ab, int16_t most)
{
    int me = proc_current();
    if (owner >= 0 && owner != me)
        return 0;
    if (owner == me)
        dismiss();
    owner = me, stop = false, work = step, about = ab;
    for (int i = 0; i < MIN(most, MOST); i++) {
        helpers[i].here = true;
        /* each has a core to itself: nothing else there uses floating point,
         * whose registers nobody puts by */
        helpers[i].t = cpus[i + 1].online ? thread_create_sized("helper", helper, (void *)(uintptr_t)i, i + 1, STACK) : NULL;
        if (!helpers[i].t)
            helpers[i].here = false;
    }
    began = there();
    if (!began)
        owner = -1;
    return (int16_t)began;
}
void NFHelpersStop(void)
{
    if (owner >= 0 && owner == proc_current())
        dismiss();
}
int16_t NFHelpers(void) { return owner >= 0 && owner == proc_current() ? (int16_t)there() : 0; }

bool nfhelp_fault(void)
{
    struct thread *t = thread_current();
    for (int i = 0; i < MOST; i++)
        if (t && helpers[i].here && helpers[i].t == t && this_cpu()->noff == 0) {
            kprintf("helpers: number %d came to grief\n", i);
            __atomic_store_n(&helpers[i].here, false, __ATOMIC_RELEASE);
            thread_exit();
        }
    return false;
}

void *NFBorrow(int32_t bytes)
{
    for (int i = 0; bytes > 0 && i < LOANS; i++)
        if (!loans[i].p) {
            loans[i].p = kmalloc((size_t)bytes);
            loans[i].owner = proc_current();
            if (loans[i].p)
                memset(loans[i].p, 0, (size_t)bytes);
            return loans[i].p;
        }
    return NULL;
}
void NFGiveBack(void *p)
{
    for (int i = 0; p && i < LOANS; i++)
        if (loans[i].p == p && loans[i].owner == proc_current()) {
            kfree(p);
            loans[i].p = NULL;
        }
}
int64_t NFMicros(void) { return (int64_t)timer_us(); }
void NFRest(int32_t us) { thread_sleep_ms((uint32_t)MIN(MAX(us / 1000, 1), 100)); }
void NFStir(void) { em_input_stir(); }
int64_t NFFileSize(const char *path)
{
    struct vfs_dirent d;
    return vfs_stat(path, &d) || d.dir ? -1 : (int64_t)d.size;
}
void nfhelp_owner_ended(int process)
{
    if (owner == process)
        dismiss();
    for (int i = 0; i < LOANS; i++)
        if (loans[i].p && loans[i].owner == process) {
            kfree(loans[i].p);
            loans[i].p = NULL;
        }
}
