/*
 * The engine's side of the port: what its i_*.c files do on other
 * computers (picture, keys, mouse, sound, time, leaving), by port.h.
 * Original, except that the functions' names and jobs are the engine's.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "d_event.h"
#include "d_main.h"
#include "d_ticcmd.h"
#include "i_joystick.h"
#include "i_sound.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_misc.h"
#include "s_sound.h"
#include "tables.h"
#include "w_wad.h"
#include "z_zone.h"
#include "apps/doom/port.h"
#include "apps/doom/synth.h"

extern boolean menuactive;
void doomgeneric_Tick(void);
void M_FindResponseFile(void);
void D_DoomMain(void);

/* ---- the picture ---- */
byte *I_VideoBuffer;
boolean screenvisible = true, screensaver_mode;
int vanilla_keyboard_mapping;        /* 0: capital letters in the names of saved games */
int usegamma, usemouse = 1, mouse_acceleration = 1, mouse_threshold = 10;
char *video_driver = "";
static uint32_t palette[256];
static byte plain[256][3];

void I_InitGraphics(void) { I_VideoBuffer = Z_Malloc(SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL); }
void I_ShutdownGraphics(void) {}
void I_GraphicsCheckCommandLine(void) {}
void I_StartFrame(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) { port_show(I_VideoBuffer, palette); }
void I_ReadScreen(byte *to) { memcpy(to, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT); }
void I_SetPalette(byte *p)
{
    memcpy(plain, p, sizeof plain);
    for (int i = 0; i < 256; i++, p += 3)       /* 00 RR GG BB in memory */
        palette[i] = (uint32_t)gammatable[usegamma][p[0]] << 8 | (uint32_t)gammatable[usegamma][p[1]] << 16 | (uint32_t)gammatable[usegamma][p[2]] << 24;
}
int I_GetPaletteIndex(int r, int g, int b)
{
    int best = 0, least = 1 << 30;
    for (int i = 0; i < 256 && least; i++) {
        int x = plain[i][0] - r, y = plain[i][1] - g, z = plain[i][2] - b, d = x * x + y * y + z * z;
        if (d < least)
            least = d, best = i;
    }
    return best;
}
void I_BeginRead(void) {}
void I_EndRead(void) {}
void I_EnableLoadingDisk(void) {}
void I_SetWindowTitle(char *t) { (void)t; }
void I_InitWindowTitle(void) {}
void I_InitWindowIcon(void) {}
void I_CheckIsScreensaver(void) {}
void I_SetGrabMouseCallback(grabmouse_callback_t f) { (void)f; }
void I_DisplayFPSDots(boolean on) { (void)on; }
void I_BindVideoVariables(void) { M_BindVariable("use_mouse", &usemouse); }
void I_InitJoystick(void) {}
void I_BindJoystickVariables(void) {}
void I_Endoom(byte *data) { (void)data; }

/* ---- time ---- */
void I_InitTimer(void) {}
int I_GetTimeMS(void) { return (int)port_ms(); }
int I_GetTicks(void) { return (int)port_ms(); }
int I_GetTime(void) { return (int)((uint64_t)port_ms() * TICRATE / 1000); }
void I_Sleep(int ms) { (void)ms; port_sleep(); }
void I_WaitVBL(int n) { (void)n; }

/* ---- keys and the mouse ---- */
enum { KEY_WHEEL_UP = 0xe0, KEY_WHEEL_DOWN = 0xe1 };
bool glue_playing(void) { return gamestate == GS_LEVEL && !menuactive && !paused && !demoplayback && usergame; }
void I_StartTic(void) { port_poll(); }
void glue_key(bool down, int key, int ch)
{
    event_t e;
    memset(&e, 0, sizeof e);
    e.type = down ? ev_keydown : ev_keyup;
    e.data1 = key;
    e.data2 = down ? ch : 0;
    D_PostEvent(&e);
}
void glue_mouse(int buttons, int dx)
{
    event_t e;
    memset(&e, 0, sizeof e);
    e.type = ev_mouse;
    e.data1 = buttons;
    e.data2 = dx;
    D_PostEvent(&e);
}

/* ---- sound ---- */
int snd_samplerate = SY_RATE, snd_cachesize = 0, snd_maxslicetime_ms = 28;
int snd_musicdevice = SNDDEVICE_ADLIB, snd_sfxdevice = SNDDEVICE_SB;
char *snd_musiccmd = "";
static struct { const byte *p; uint32_t n, at, step; int l, r; } chan[8];       /* at and step in 1/65536 samples */
static bool prefixed;
static struct synth synth;
static int music_loud = 127;
static bool music_waits;

void I_InitSound(boolean prefix) { prefixed = prefix; }
void I_ShutdownSound(void) {}
void I_UpdateSound(void) {}
void I_PrecacheSounds(sfxinfo_t *s, int n) { (void)s, (void)n; }
int I_GetSfxLumpNum(sfxinfo_t *s)
{
    char name[12];
    M_snprintf(name, sizeof name, "%s%s", prefixed ? "ds" : "", s->link ? s->link->name : s->name);
    return W_CheckNumForName(name) >= 0 ? W_CheckNumForName(name) : 0;
}
void I_UpdateSoundParams(int c, int vol, int sep)
{
    if (c < 0 || c >= 8)
        return;
    sep = sep < 0 ? 0 : sep > 254 ? 254 : sep;
    vol = vol < 0 ? 0 : vol > 127 ? 127 : vol;
    chan[c].l = vol * (254 - sep) / 127;
    chan[c].r = vol * sep / 127;
}
int I_StartSound(sfxinfo_t *s, int c, int vol, int sep)
{
    if (c < 0 || c >= 8)
        return -1;
    chan[c].p = NULL;
    if (s->lumpnum <= 0)
        return -1;
    /* kept: a sound may be heard for longer than the zone would keep it */
    const byte *d = W_CacheLumpNum(s->lumpnum, PU_STATIC);
    uint32_t len = (uint32_t)W_LumpLength((unsigned)s->lumpnum);
    if (len < 8 + 33 || d[0] != 3 || d[1])
        return -1;
    uint32_t rate = d[2] | (uint32_t)d[3] << 8, n = d[4] | (uint32_t)d[5] << 8 | (uint32_t)d[6] << 16 | (uint32_t)d[7] << 24;
    if (n > len - 8 || n < 33 || !rate)
        return -1;
    I_UpdateSoundParams(c, vol, sep);
    chan[c].at = 0;
    chan[c].step = (uint32_t)(((uint64_t)rate << 16) / SY_RATE);
    chan[c].n = n - 32;                 /* 16 at each end are only padding */
    chan[c].p = d + 24;
    return c;
}
void I_StopSound(int c) { if (c >= 0 && c < 8) chan[c].p = NULL; }
boolean I_SoundIsPlaying(int c) { return c >= 0 && c < 8 && chan[c].p; }

void I_InitMusic(void) { int n = W_CheckNumForName("GENMIDI"); if (n >= 0 && W_LumpLength((unsigned)n) >= 8 + 175 * 36) synth.genmidi = (const uint8_t *)W_CacheLumpNum(n, PU_STATIC) + 8; }
void I_ShutdownMusic(void) { synth.playing = false; }
void I_SetMusicVolume(int v) { music_loud = v; }
void I_PauseSong(void) { music_waits = true; }
void I_ResumeSong(void) { music_waits = false; }
static uint32_t song_len;
void *I_RegisterSong(void *data, int len) { song_len = (uint32_t)len; return data; }
void I_UnRegisterSong(void *h) { if (synth.data == h) synth.playing = false, synth.data = NULL; }
void I_PlaySong(void *h, boolean loop) { music_waits = false; if (h) sy_play(&synth, h, song_len, loop); }
void I_StopSong(void) { synth.playing = false; sy_quiet(&synth); }
boolean I_MusicIsPlaying(void) { return synth.playing; }
void I_BindSoundVariables(void) {}

void glue_sound(int16_t *out, int n)
{
    static int32_t mix[2048 * 2];
    while (n > 0) {
        int k = n > 2048 ? 2048 : n;
        memset(mix, 0, (size_t)k * 8);
        if (synth.playing && !music_waits)
            sy_render(&synth, mix, k);
        for (int i = 0; i < k * 2; i++)
            mix[i] = mix[i] * music_loud / 127;
        for (int c = 0; c < 8; c++)
            for (int i = 0; i < k && chan[c].p; i++) {
                uint32_t at = chan[c].at >> 16;
                if (at + 1 >= chan[c].n) {
                    chan[c].p = NULL;
                    break;
                }
                int a = chan[c].p[at] - 128, b = chan[c].p[at + 1] - 128, v = a * 256 + (b - a) * (int)(chan[c].at >> 8 & 255);
                mix[i * 2] += v * chan[c].l >> 9;
                mix[i * 2 + 1] += v * chan[c].r >> 9;
                chan[c].at += chan[c].step;
            }
        for (int i = 0; i < k * 2; i++)
            *out++ = (int16_t)(mix[i] > 32767 ? 32767 : mix[i] < -32768 ? -32768 : mix[i]);
        n -= k;
    }
}

/* ---- the rest of the system ---- */
static struct { atexit_func_t f; boolean on_error; } last[32];
static int nlast;
void I_AtExit(atexit_func_t f, boolean on_error) { if (nlast < 32) last[nlast].f = f, last[nlast++].on_error = on_error; }
static void leave(bool error)
{
    static bool gone;
    if (gone)
        return;
    gone = true;
    while (nlast)
        if (last[--nlast].on_error || !error)
            last[nlast].f();
}
void glue_stop(void) { leave(false); }
void I_Quit(void) { leave(false); port_leave(NULL); }
void I_Error(char *f, ...)
{
    char t[512];
    va_list a;
    va_start(a, f);
    M_vsnprintf(t, sizeof t, f, a);
    va_end(a);
    port_say("doom: ");
    port_say(t);
    port_say("\n");
    leave(true);
    port_leave(t);
}
byte *I_ZoneBase(int *size)
{
    byte *p = NULL;
    for (*size = 24 << 20; *size >= 6 << 20 && !(p = malloc((size_t)*size)); *size -= 2 << 20)
        ;
    if (!p)
        I_Error("There is not enough memory.");
    return p;
}
ticcmd_t *I_BaseTiccmd(void) { static ticcmd_t none; return &none; }
void I_Tactile(int a, int b, int c) { (void)a, (void)b, (void)c; }
boolean I_ConsoleStdout(void) { return false; }
void I_PrintBanner(char *s) { puts(s); }
void I_PrintDivider(void) {}
void I_PrintStartupBanner(char *s) { puts(s); }
/* What a DOS computer had at address 0, which old levels can read by mistake. */
boolean I_GetMemoryValue(unsigned at, void *v, int size)
{
    static const byte dos[10] = { 0x57, 0x92, 0x19, 0x00, 0xf4, 0x06, 0x70, 0x00, 0x16, 0x00 };
    if (at + (unsigned)size > sizeof dos)
        return false;
    memcpy(v, dos + at, (size_t)size);
    return true;
}

void glue_start(int argc, char **argv)
{
    myargc = argc;
    myargv = argv;
    M_FindResponseFile();
    D_DoomMain();
    key_prevweapon = KEY_WHEEL_UP;
    key_nextweapon = KEY_WHEEL_DOWN;
}
void glue_tick(void)
{
    static int was = -1;
    int now = I_GetTime();
    if (now != was) {
        was = now;
        doomgeneric_Tick();
    }
}
