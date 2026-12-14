/*
 * The low-memory accessors PowerPC code imports from InterfaceLib
 * (LMGetTicks, LMSetCurApName and 389 more; docs/PPC.md). Included by
 * powerpc.inc. Original code.
 *
 * On a Power Macintosh the system globals keep their 68k addresses, and
 * Universal Interfaces' LowMem.h gives PowerPC code a function to get and
 * one to set each. Here, as for a 68k program reading low memory itself,
 * they read and write low memory (the system's, shared, as on a Mac),
 * which Ninefold fills in for the application (mac68k_sync) before each get. The table, and how each kind of
 * global is passed, is tools/lowmem.py's.
 */

static uint32_t lm_native(struct mac68k_app *app, int k)
{
    struct ppc_cpu *p = &app->pcpu;
    const struct lm_fn *f = &lm_fns[k];
    uint32_t a = f->addr, arg = p->gpr[3], n = f->size;
    if (!f->set)
        mac68k_sync(app);
    switch (f->kind) {
    case LMK_VALUE:
        if (!f->set)
            return n == 1 ? guest_mem[a] : n == 2 ? (f->sign ? (uint32_t)(int32_t)(int16_t)rd16(a) : rd16(a)) : rd32(a);
        if (n == 1)
            wr8(a, (uint8_t)arg);
        else if (n == 2)
            wr16(a, (uint16_t)arg);
        else
            wr32(a, arg);
        if (a == LM_TheZone)            /* the two the Toolbox keeps for itself */
            SetZone(arg);
        else if (a == LM_ResLoad)
            SetResLoad((uint8_t)arg != 0);
        return 0;
    case LMK_POINT:                     /* returned through r3, as structures are; set by value */
        if (f->set) {
            wr32(a, arg);
            return 0;
        }
        if (!ok_range(arg, 4))
            break;
        wr32(arg, rd32(a));
        return arg;
    case LMK_STRUCT:                    /* (T *) both ways */
        if (!ok_range(arg, n))
            break;
        if (f->set)
            memmove(G(a), G(arg), n);
        else
            memmove(G(arg), G(a), n);
        return 0;
    case LMK_STR:                       /* a Pascal string, cut to fit */
        if (!f->set)
            return a;
        if (!ok_range(arg, 1))
            break;
        {
            uint32_t len = guest_mem[arg] < n - 1 ? guest_mem[arg] : n - 1;
            if (!ok_range(arg, len + 1))
                break;
            memmove(G(a) + 1, G(arg) + 1, len);
            wr8(a, (uint8_t)len);
        }
        return 0;
    case LMK_BYTES:                     /* byte arrays and queue headers: where they are */
        if (!f->set)
            return a;
        if (!ok_range(arg, n))
            break;
        memmove(G(a), G(arg), n);
        return 0;
    case LMK_INDEX: {                   /* (short i) or (T value, short i) */
        int16_t i = (int16_t)(f->set ? p->gpr[4] : arg);
        if (i < 0 || i >= (int)n)
            return 0;
        if (!f->set)
            return rd32(a + 4u * (uint32_t)i);
        wr32(a + 4u * (uint32_t)i, arg);
        return 0;
    }
    }
    end_app(app, "it gave %s memory outside its own (at $%08X)", f->name, arg);
    return 0;
}
