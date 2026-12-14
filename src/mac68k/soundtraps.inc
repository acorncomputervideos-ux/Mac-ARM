/*
 * The Sound Manager for 68k applications (milestone 11e) - original
 * code, included by dispatch.c. The routines are toolbox/sound.c's; here
 * they are given their parameters from the 68k stack, Pascal style (the
 * last parameter nearest the stack pointer), and callback routines are
 * run as 68k code.
 *
 * _SoundDispatch ($A800) takes a long selector in D0: the high byte is
 * the number of parameter words, the next byte the routine, the low word
 * the part of the Sound Manager (8: the Sound Manager, $10: MACE, $14:
 * sound input, $18: Sound Manager 3.1). The values are the ones in the
 * Multiversal Interfaces (SoundMgr.yaml), which Retro68 builds with.
 */

/* SndCommand in guest memory: cmd (2), param1 (2), param2 (4) */
static bool cmd_in(struct trapctx *t, uint32_t a, SndCommand *c)
{
    if (!arg_ptr(t, a, 8))
        return false;
    c->cmd = rd16(a);
    c->param1 = (int16_t)rd16(a + 2);
    c->param2 = (int32_t)rd32(a + 4);
    return true;
}

/* PROCEDURE CallBack(chan: SndChannelPtr; VAR cmd: SndCommand), and
 * PROCEDURE DoubleBack(chan: SndChannelPtr; doubleBuffer: SndDoubleBufferPtr) */
static void snd_callback68k(SndChannelPtr chan, uint32_t routine, const SndCommand *cmd)
{
    struct mac68k_app *app = mac68k_current;
    if (!app || !ok_range(routine, 2))
        return;
    uint32_t args[2] = { chan, 0 };
    uint8_t sizes[2] = { 4, 4 };
    if (cmd->cmd == SND_DOUBLEBACK)
        args[1] = (uint32_t)cmd->param2;
    else {
        uint32_t c = chan + scCmdInProgress;       /* the record's own SndCommand */
        wr16(c, cmd->cmd);
        wr16(c + 2, (uint16_t)cmd->param1);
        wr32(c + 4, (uint32_t)cmd->param2);
        args[1] = c;
    }
    call68k(app, routine, 0, args, sizes, 2);
}

static void snd_hook(void)
{
    snd_platform.callback = snd_callback68k;
}

/* FUNCTION SndNewChannel(VAR chan: SndChannelPtr; synth: INTEGER; init: LONGINT; userRoutine): OSErr */
static void sp_SndNewChannel(struct trapctx *t)
{
    ARGS;
    snd_hook();
    uint32_t chanp = rd32(sp + 10);
    if (!arg_ptr(t, chanp, 4))
        return;
    SndChannelPtr c = rd32(chanp);
    if (c && !arg_ptr(t, c, SND_CHANNEL_SIZE))
        return;
    OSErr e = SndNewChannel(&c, (int16_t)rd16(sp + 8), (int32_t)rd32(sp + 4), rd32(sp));
    if (e == noErr)
        wr32(chanp, c);
    put_res(t, sp + 14, 2, (uint16_t)e);
}

/* FUNCTION SndDisposeChannel(chan: SndChannelPtr; quietNow: BOOLEAN): OSErr */
static void sp_SndDisposeChannel(struct trapctx *t)
{
    ARGS;
    OSErr e = SndDisposeChannel(rd32(sp + 2), rd8(sp) != 0);
    put_res(t, sp + 6, 2, (uint16_t)e);
}

/* FUNCTION SndDoCommand(chan; cmd: SndCommand; noWait: BOOLEAN): OSErr */
static void sp_SndDoCommand(struct trapctx *t)
{
    ARGS;
    SndCommand c;
    if (!cmd_in(t, rd32(sp + 2), &c))
        return;
    OSErr e = SndDoCommand(rd32(sp + 6), &c, rd8(sp) != 0);
    put_res(t, sp + 10, 2, (uint16_t)e);
}

/* FUNCTION SndDoImmediate(chan; cmd: SndCommand): OSErr */
static void sp_SndDoImmediate(struct trapctx *t)
{
    ARGS;
    SndCommand c;
    if (!cmd_in(t, rd32(sp), &c))
        return;
    OSErr e = SndDoImmediate(rd32(sp + 4), &c);
    put_res(t, sp + 8, 2, (uint16_t)e);
}

/* FUNCTION SndPlay(chan: SndChannelPtr; sndHdl: Handle; async: BOOLEAN): OSErr */
static void sp_SndPlay(struct trapctx *t)
{
    ARGS;
    snd_hook();
    OSErr e = SndPlay(rd32(sp + 6), rd32(sp + 2), rd8(sp) != 0);
    put_res(t, sp + 10, 2, (uint16_t)e);
}

/* FUNCTION SndControl(id: INTEGER; VAR cmd: SndCommand): OSErr */
static void sp_SndControl(struct trapctx *t)
{
    ARGS;
    uint32_t a = rd32(sp);
    SndCommand c;
    if (!cmd_in(t, a, &c))
        return;
    OSErr e = SndControl((int16_t)rd16(sp + 4), &c);
    wr16(a + 2, (uint16_t)c.param1);
    wr32(a + 4, (uint32_t)c.param2);
    put_res(t, sp + 6, 2, (uint16_t)e);
}

/* FUNCTION SndAddModifier(chan; modifier: ProcPtr; id: INTEGER; init: LONGINT): OSErr
 * Modifiers (code that sees every command) are not supported. */
static void sp_SndAddModifier(struct trapctx *t)
{
    ARGS;
    put_res(t, sp + 14, 2, (uint16_t)resProblem);
}

/* _SoundDispatch */
static void sp_SoundDispatch(struct trapctx *t)
{
    ARGS;
    uint32_t sel = t->app->cpu.d[0];
    unsigned argbytes = (sel >> 24) * 2u, fn = (sel >> 16) & 0xff, part = sel & 0xffff;
    unsigned resbytes = 2;                              /* most answer an OSErr */
    if ((part == 0x08 && (fn == 0x0C || fn == 0x18)) || part == 0x10 || (part == 0x14 && fn == 0x00)
        || (part == 0x18 && fn == 0x0C))
        resbytes = (part == 0x08 && fn == 0x18) ? 0 : 4;   /* versions, UnsignedFixedMulDiv; GetSysBeepState: none */
    if (!ok_range(sp, argbytes + resbytes)) {
        bad(t, "a stack pointer outside its memory");
        return;
    }
    uint32_t b = sp, res = noErr;
    switch (part << 8 | fn) {
    case 0x0818: {                                      /* SndGetSysBeepState(VAR state) */
        int16_t st;
        SndGetSysBeepState(&st);
        if (arg_ptr(t, rd32(b), 2))
            wr16(rd32(b), (uint16_t)st);
        break;
    }
    case 0x081C: res = (uint16_t)SndSetSysBeepState((int16_t)rd16(b)); break;
    case 0x0810: {                                      /* SndChannelStatus(chan, length, VAR status) */
        uint32_t out = rd32(b);
        int16_t len = (int16_t)rd16(b + 4);
        SCStatus st;
        OSErr e = SndChannelStatus(rd32(b + 6), len, &st);
        if (e == noErr && arg_ptr(t, out, 24)) {
            wr32(out, (uint32_t)st.scStartTime);
            wr32(out + 4, (uint32_t)st.scEndTime);
            wr32(out + 8, (uint32_t)st.scCurrentTime);
            wr8(out + 12, st.scChannelBusy);
            wr8(out + 13, st.scChannelDisposed);
            wr8(out + 14, st.scChannelPaused);
            wr8(out + 15, 0);
            wr32(out + 16, (uint32_t)st.scChannelAttributes);
            wr32(out + 20, (uint32_t)st.scCPULoad);
        }
        res = (uint16_t)e;
        break;
    }
    case 0x0814: {                                      /* SndManagerStatus(length, VAR status) */
        uint32_t out = rd32(b);
        if ((int16_t)rd16(b + 4) >= 6 && arg_ptr(t, out, 6)) {
            wr16(out, 100);                             /* smMaxCPULoad */
            wr16(out + 2, (uint16_t)snd_channels_open());
            wr16(out + 4, 0);                           /* smCurCPULoad */
        } else
            res = (uint16_t)paramErr;
        break;
    }
    case 0x080C: res = SndSoundManagerVersion(); break;
    case 0x1000: case 0x1400: res = 0; break;           /* MACEVersion, SPBVersion: not there */
    case 0x0820: res = (uint16_t)SndPlayDoubleBuffer(rd32(b + 4), rd32(b)); break;
    case 0x1824: case 0x182C: {                         /* GetSysBeepVolume, GetDefaultOutputVolume */
        int32_t v;
        if (fn == 0x24) GetSysBeepVolume(&v); else GetDefaultOutputVolume(&v);
        if (arg_ptr(t, rd32(b), 4))
            wr32(rd32(b), (uint32_t)v);
        break;
    }
    case 0x1828: res = (uint16_t)SetSysBeepVolume((int32_t)rd32(b)); break;
    case 0x1830: res = (uint16_t)SetDefaultOutputVolume((int32_t)rd32(b)); break;
    case 0x1804: {                                      /* GetSoundHeaderOffset(sndHandle, VAR offset) */
        int32_t off = 0;
        res = (uint16_t)GetSoundHeaderOffset(rd32(b + 4), &off);
        if (arg_ptr(t, rd32(b), 4))
            wr32(rd32(b), (uint32_t)off);
        break;
    }
    case 0x180C: {                                      /* UnsignedFixedMulDiv(value, multiplier, divisor) */
        uint64_t d = rd32(b);
        res = d ? (uint32_t)((uint64_t)rd32(b + 8) * rd32(b + 4) / d) : 0xffffffffu;
        break;
    }
    default:
        if (part == 0x14) {                             /* sound input (SPB...): no hardware */
            res = (uint16_t)-220;                       /* siNoSoundInHardware */
            break;
        }
        if (part == 0x08 && (fn == 0x00 || fn == 0x04 || fn == 0x08)) {
            res = (uint16_t)notEnoughHardwareErr;       /* SndStartFilePlay and its kin */
            break;
        }
        t->failed = true;
        end_app(t->app, "it called _SoundDispatch with selector $%08X, which Ninefold doesn't have", sel);
        return;
    }
    put_res(t, sp + argbytes, resbytes, res);
}
