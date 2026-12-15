/*
 * The Time Manager and vertical retrace (VBL) tasks for 68k programs
 * (0.60) - clean-room, after Inside Macintosh: Processes, chapters 3
 * ("Time Manager") and 4 ("Vertical Retrace Manager"); trap numbers,
 * record layouts and error codes from the Multiversal Interfaces
 * (TimeMgr, VRetraceMgr).
 *
 * TMTask: qLink (4), qType (2), tmAddr (4), tmCount (4), tmWakeUp (4),
 * tmReserved (4). VBLTask: qLink (4), qType (2), vblAddr (4),
 * vblCount (2), vblPhase (2).
 *
 *  - InsTime / InsXTime ($A058, $A458) put a task in the queue, inactive.
 *  - PrimeTime ($A05A) starts it: D0 > 0 is milliseconds, D0 < 0 is
 *    microseconds, negated. For an InsXTime task whose tmWakeUp isn't 0,
 *    the delay counts from when it last expired, so a task that primes
 *    itself again keeps an even rate (drift-free); tmWakeUp is the Time
 *    Manager's own (here: non-zero once the task has a time).
 *  - When it expires, the task-active flag (the high bit of qType) is
 *    cleared and tmAddr, if not 0, is called with A1 the task (and A0
 *    the routine).
 *  - RmvTime ($A059) takes it out; if it was still waiting, tmCount is
 *    what was left: microseconds negated if it was primed in
 *    microseconds, else milliseconds.
 *  - VInstall ($A033) wants qType vType (1), else vTypErr; VRemove
 *    ($A034) gives qErr for a task not in the queue. Each tick (1/60 s)
 *    every task's vblCount that isn't 0 goes down by one; at 0, vblAddr
 *    is called with A0 the task, and a task that wants to run again sets
 *    vblCount again. vblPhase isn't used.
 *
 * What is Ninefold's own: tasks run between the program's instructions,
 * not at interrupt time: after each trap it calls (one that waited, such
 * as WaitNextEvent, may have let several come due) and when its run loop
 * polls (every 4096 instructions, where Open Transport's notifiers and
 * MacTCP's completion routines run); so not while the program is inside
 * a Toolbox call that waits (ModalDialog, say), and never inside one of
 * its own callbacks.
 * A VBL task that is late catches up at most a few ticks.
 */

#define TM_MAX 32
#define VBL_MAX 16
#define kTMTaskActive 0x8000            /* qType's high bit: primed and waiting */
#define vType 1
#define qErr (-1)
#define vTypErr (-2)

struct mac68k_timers {
    struct { uint32_t task; bool ext, us; uint64_t due, last; } tm[TM_MAX];
    uint32_t vbl[VBL_MAX];
    uint32_t last_tick;
};

static uint64_t tm_now_us(void)
{
    return em_hooks.now_us ? em_hooks.now_us() : (uint64_t)TickCount() * 1000000u / 60u;
}

static struct mac68k_timers *tm_get(struct mac68k_app *app)
{
    if (!app->timers) {
#ifdef HOST_TEST
        app->timers = malloc(sizeof *app->timers);
#else
        app->timers = kmalloc(sizeof *app->timers);
#endif
        if (app->timers) {
            memset(app->timers, 0, sizeof *app->timers);
            app->timers->last_tick = TickCount();
        }
    }
    return app->timers;
}

static void tm_free(struct mac68k_app *app)
{
#ifdef HOST_TEST
    free(app->timers);
#else
    if (app->timers)
        kfree(app->timers);
#endif
    app->timers = NULL;
}

static int tm_slot(struct mac68k_timers *T, uint32_t task)
{
    for (int i = 0; i < TM_MAX; i++)
        if (T->tm[i].task == task)
            return i;
    return -1;
}

static void os_timemgr(struct mac68k_app *app, uint16_t w)
{
    struct m68k_cpu *c = &app->cpu;
    uint32_t task = c->a[0];
    int n = w & 0xff;
    bool vbl = n == 0x33 || n == 0x34;
    if (!ok_range(task, vbl ? 14 : 22)) {
        end_app(app, "it gave the %s a task outside its memory", vbl ? "Vertical Retrace Manager" : "Time Manager");
        return;
    }
    struct mac68k_timers *T = tm_get(app);
    if (!T) {
        set_d0(c, -108);                                /* memFullErr */
        return;
    }
    switch (n) {
    case 0x58: {                                        /* InsTime, InsXTime */
        int i = tm_slot(T, task);
        if (i < 0)
            i = tm_slot(T, 0);
        if (i < 0) {
            end_app(app, "it put more than %d tasks in the Time Manager's queue", TM_MAX);
            return;
        }
        T->tm[i].task = task;
        T->tm[i].ext = (w & 0x400) != 0;
        T->tm[i].due = T->tm[i].last = 0;
        wr16(task + 4, (uint16_t)(rd16(task + 4) & ~kTMTaskActive));
        set_d0(c, 0);
        return;
    }
    case 0x5A: {                                        /* PrimeTime: D0 ms, or -us */
        int i = tm_slot(T, task);
        if (i < 0) {
            set_d0(c, 0);
            return;
        }
        int32_t count = (int32_t)c->d[0];
        uint64_t delay = count >= 0 ? (uint64_t)count * 1000u : (uint64_t)(-(int64_t)count);
        uint64_t now = tm_now_us();
        uint64_t base = T->tm[i].ext && rd32(task + 14) && T->tm[i].last ? T->tm[i].last : now;
        T->tm[i].due = base + delay;
        T->tm[i].us = count < 0;
        wr32(task + 14, 1);                             /* tmWakeUp: it has a time now */
        wr16(task + 4, (uint16_t)(rd16(task + 4) | kTMTaskActive));
        set_d0(c, 0);
        return;
    }
    case 0x59: {                                        /* RmvTime */
        int i = tm_slot(T, task);
        if (i >= 0) {
            if (rd16(task + 4) & kTMTaskActive) {
                uint64_t now = tm_now_us(), left = T->tm[i].due > now ? T->tm[i].due - now : 0;
                wr32(task + 10, T->tm[i].us ? (uint32_t)-(int32_t)left : (uint32_t)(left / 1000u));
            } else {
                wr32(task + 10, 0);
            }
            T->tm[i].task = 0;
        }
        wr16(task + 4, (uint16_t)(rd16(task + 4) & ~kTMTaskActive));
        set_d0(c, 0);
        return;
    }
    case 0x33: {                                        /* VInstall */
        if ((int16_t)rd16(task + 4) != vType) {
            set_d0(c, vTypErr);
            return;
        }
        int free_slot = -1;
        for (int i = 0; i < VBL_MAX; i++) {
            if (T->vbl[i] == task) {
                set_d0(c, 0);
                return;
            }
            if (!T->vbl[i] && free_slot < 0)
                free_slot = i;
        }
        if (free_slot < 0) {
            end_app(app, "it installed more than %d vertical retrace tasks", VBL_MAX);
            return;
        }
        T->vbl[free_slot] = task;
        set_d0(c, 0);
        return;
    }
    case 0x34:                                          /* VRemove */
        for (int i = 0; i < VBL_MAX; i++)
            if (T->vbl[i] == task) {
                T->vbl[i] = 0;
                set_d0(c, 0);
                return;
            }
        set_d0(c, qErr);
        return;
    }
}

/* From the run loop: tasks whose time has come, then VBL tasks for the
 * ticks gone by. */
static void tm_poll(struct mac68k_app *app)
{
    struct mac68k_timers *T = app->timers;
    if (!T || app->depth)
        return;
    uint64_t now = tm_now_us();
    bool fired = true;
    for (int pass = 0; pass < 16 && fired; pass++) {   /* a task that primes itself again may be due again */
        fired = false;
        for (int i = 0; i < TM_MAX && !app->done; i++) {
            uint32_t task = T->tm[i].task;
            if (!task || !(rd16(task + 4) & kTMTaskActive) || T->tm[i].due > now)
                continue;
            fired = true;
            T->tm[i].last = T->tm[i].due;
            wr16(task + 4, (uint16_t)(rd16(task + 4) & ~kTMTaskActive));
            wr32(task + 10, 0);
            uint32_t proc = rd32(task + 6);
            if (proc) {
                struct regs68 r;
                memcpy(r.r, app->cpu.d, 32);
                memcpy(r.r + 8, app->cpu.a, 32);
                r.r[8] = proc;                          /* A0 */
                r.r[9] = task;                          /* A1 */
                call68k_with(app, proc, 0, NULL, NULL, 0, &r);
            }
        }
    }
    uint32_t tick = TickCount(), ticks = tick - T->last_tick;
    if (!ticks)
        return;
    T->last_tick = tick;
    if (ticks > 4)
        ticks = 4;                                      /* late: catch up a little, not all */
    while (ticks-- && !app->done)
        for (int i = 0; i < VBL_MAX && !app->done; i++) {
            uint32_t task = T->vbl[i];
            if (!task)
                continue;
            int16_t count = (int16_t)rd16(task + 10);
            if (count <= 0)
                continue;
            wr16(task + 10, (uint16_t)(count - 1));
            if (count - 1)
                continue;
            uint32_t proc = rd32(task + 6);
            if (!proc)
                continue;
            struct regs68 r;
            memcpy(r.r, app->cpu.d, 32);
            memcpy(r.r + 8, app->cpu.a, 32);
            r.r[8] = task;                              /* A0 */
            call68k_with(app, proc, 0, NULL, NULL, 0, &r);
        }
}
