/*
 * Ninefold's library driver for 68k applications (docs/MAC68K.md).
 * Included by powerpc.inc, after threads.inc and opentransport.inc.
 * Original code.
 *
 * A PowerPC application imports Open Transport's and the Thread
 * Manager's calls by name from the Code Fragment Manager's libraries. A
 * 68k application has no Code Fragment Manager, so it links Ninefold's
 * glue instead (sdk68k/otglue68k.c and sdk68k/threadsglue68k.c, written
 * by tools/libglue68.py), which makes each call a _Control call to this
 * driver: reference number LIB68_REFNUM, csCode 'Nf', csParam the call's
 * name (a C string), then the address of its parameters (eight long
 * words, the first lowest: the glue widens 16- and 8-bit ones, which the
 * 68k's C passes in two bytes), then a long word for the result. A wrong
 * csCode is controlErr; a name Ninefold doesn't have ends the
 * application, naming it.
 *
 * Programs built with Apple's own 68k libraries and interfaces reach
 * these calls another way (Open Transport's private entry points, the
 * Thread Manager's _ThreadDispatch trap), which Ninefold doesn't have.
 */
#define LIB68_REFNUM (-66)                      /* unit 65 */
#define LIB68_CSCODE 0x4E66

enum { LIB68_OT, LIB68_THREADS };

static bool lib68_find(uint32_t name, int *lib, int *k)
{
    char s[48];
    uint32_t n = 0;
    while (n < sizeof s - 1 && ok_range(name + n, 1) && rd8(name + n))
        s[n] = (char)rd8(name + n), n++;
    s[n] = 0;
    for (int i = 0; i < OT_COUNT; i++)
        if (!strcmp(ot_names[i], s)) {
            *lib = LIB68_OT, *k = i;
            return true;
        }
    for (int i = 0; i < THREAD_COUNT; i++)
        if (!strcmp(thread_names[i], s)) {
            *lib = LIB68_THREADS, *k = i;
            return true;
        }
    return false;
}

static bool lib68_control(struct mac68k_app *app, uint32_t pb)
{
    struct m68k_cpu *c = &app->cpu;
    if (app->ppc || !ok_range(pb, 40) || (int16_t)rd16(pb + 24) != LIB68_REFNUM)
        return false;
    if (rd16(pb + 26) != LIB68_CSCODE) {
        wr16(pb + 16, (uint16_t)-17);           /* controlErr */
        c->d[0] = (uint32_t)-17;
        return true;
    }
    int lib, k;
    if (!lib68_find(rd32(pb + 28), &lib, &k)) {
        char s[48] = "";
        for (uint32_t i = 0, a = rd32(pb + 28); i < sizeof s - 1 && ok_range(a + i, 1) && rd8(a + i); i++)
            s[i] = (char)rd8(a + i), s[i + 1] = 0;
        end_app(app, "it called %s, which Ninefold doesn't have", s);
        return true;
    }
    uint32_t r[11] = { 0 }, args = rd32(pb + 32);
    for (int i = 0; i < 8; i++)
        if (ok_range(args + 4u * (uint32_t)i, 4))
            r[3 + i] = rd32(args + 4u * (uint32_t)i);
    uint32_t res = lib == LIB68_OT ? ot_call(app, k, r) : thread_call(app, k, r);
    if (app->done)
        return true;
    wr32(pb + 36, res);                         /* into the thread making the call, */
    wr16(pb + 16, 0);
    c->d[0] = 0;
    th_switch_pending(app);                     /* before it gives way to another */
    return true;
}
