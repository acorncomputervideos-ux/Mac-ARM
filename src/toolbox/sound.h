#pragma once
/*
 * Sound Manager: sound channels, command queues, 'snd ' resources,
 * sampled sounds and the note synthesizers, SysBeep, and a mixer.
 *
 * Original implementation from the behaviour, commands, record layouts
 * and resource formats documented in "Inside Macintosh: Sound" (1994),
 * chapter 2 (Sound Manager). Not supported: MACE and IMA compression
 * (sounds using them are refused with badFormat), sound input, the
 * Sound Input Manager, MIDI, multiple output devices.
 *
 * Threads: the Toolbox calls (SndNewChannel, SndDoCommand, ...) run on
 * the Toolbox's thread. snd_mix() runs on the audio thread and is where
 * queued commands are carried out, sample-accurately, as the sound is
 * made. Callback commands are noted by the mixer and delivered on the
 * Toolbox's thread by snd_idle(), which the Event Manager calls; on a
 * Mac they ran at interrupt time, which callbacks are written to expect
 * anyway (they may only set flags and queue commands).
 *
 * Sound data (sampled sounds, wave tables) stays in guest memory, where
 * the program put it, and the mixer reads it from there as it plays; it
 * must stay put (locked), as on a Mac. Reads outside guest memory are
 * refused, never made.
 */
#include "mactypes.h"

#define SND_RATE 44100                 /* output: 44.1 kHz, 16-bit stereo */

/* Sound Manager result codes */
enum {
    noHardwareErr = -200, notEnoughHardwareErr = -201, queueFull = -203, resProblem = -204,
    badChannel = -205, badFormat = -206, notEnoughBufferSpace = -207, channelBusy = -209,
};

/* synthesizers ('snd ' resource modifiers, SndNewChannel) */
enum { squareWaveSynth = 1, waveTableSynth = 3, sampledSynth = 5 };

/* commands */
enum {
    nullCmd = 0, initCmd = 1, freeCmd = 2, quietCmd = 3, flushCmd = 4, reInitCmd = 5, waitCmd = 10,
    pauseCmd = 11, resumeCmd = 12, callBackCmd = 13, syncCmd = 14, availableCmd = 24, versionCmd = 25,
    totalLoadCmd = 26, loadCmd = 27, freqDurationCmd = 40, restCmd = 41, freqCmd = 42, ampCmd = 43,
    timbreCmd = 44, getAmpCmd = 45, volumeCmd = 46, getVolumeCmd = 47, waveTableCmd = 60, phaseCmd = 61,
    soundCmd = 80, bufferCmd = 81, rateCmd = 82, continueCmd = 83, doubleBufferCmd = 84, getRateCmd = 85,
    rateMultiplierCmd = 86, getRateMultiplierCmd = 87, sizeCmd = 90, convertCmd = 91,
};
#define dataOffsetFlag 0x8000

/* sound header encodings */
enum { stdSH = 0x00, extSH = 0xFF, cmpSH = 0xFE };

typedef struct {
    uint16_t cmd;
    int16_t param1;
    int32_t param2;
} SndCommand;

/* SCStatus (24 bytes in guest memory; this is its native form) */
typedef struct {
    int32_t scStartTime, scEndTime, scCurrentTime;   /* Fixed */
    bool scChannelBusy, scChannelDisposed, scChannelPaused;
    int32_t scChannelAttributes, scCPULoad;
} SCStatus;

typedef uint32_t SndChannelPtr;        /* guest address of a SndChannel record */
/* SndChannel record layout (guest memory) */
enum { scNextChan = 0, scFirstMod = 4, scCallBack = 8, scUserInfo = 12, scWait = 16, scCmdInProgress = 20,
       scFlags = 28, scQLength = 30, scQHead = 32, scQTail = 34, scQueue = 36 };
#define stdQLength 128
#define SND_CHANNEL_SIZE (scQueue + stdQLength * 8)

OSErr SndNewChannel(SndChannelPtr *chan, int16_t synth, int32_t init, uint32_t userRoutine);
OSErr SndDisposeChannel(SndChannelPtr chan, bool quietNow);
OSErr SndDoCommand(SndChannelPtr chan, const SndCommand *cmd, bool noWait);
OSErr SndDoImmediate(SndChannelPtr chan, const SndCommand *cmd);
OSErr SndPlay(SndChannelPtr chan, Handle sndHdl, bool async);
OSErr SndChannelStatus(SndChannelPtr chan, int16_t length, SCStatus *status);
OSErr SndControl(int16_t id, SndCommand *cmd);
OSErr SndPlayDoubleBuffer(SndChannelPtr chan, uint32_t header);   /* SndDoubleBufferHeader in guest memory */
OSErr GetSoundHeaderOffset(Handle sndHdl, int32_t *offset);
uint32_t SndSoundManagerVersion(void);   /* NumVersion */
OSErr GetDefaultOutputVolume(int32_t *level);
OSErr SetDefaultOutputVolume(int32_t level);
OSErr GetSysBeepVolume(int32_t *level);
OSErr SetSysBeepVolume(int32_t level);
OSErr SndGetSysBeepState(int16_t *state);
OSErr SndSetSysBeepState(int16_t state);
/* SysBeep is in dialogs.c: it plays the alert sound (snd_alert) and
 * flashes the menu bar when the sound is off or cannot be heard. */

/* Ninefold, for native programs: their callback routines (and
 * double-backs, see SND_DOUBLEBACK) are C functions, given here instead of
 * in SndNewChannel's userRoutine. */
typedef void (*snd_native_callback)(SndChannelPtr chan, const SndCommand *cmd);
void SndSetNativeCallBack(SndChannelPtr chan, snd_native_callback fn);

/* ---- native ---- */
/* Ninefold. A callback the mixer queues for a double buffer that has
 * played: param1 the buffer (0, 1), param2 its address; the routine is
 * the header's doubleBack. */
#define SND_DOUBLEBACK 0xFFFF
struct snd_platform {
    void (*lock)(void);                /* around everything shared with the mixer */
    void (*unlock)(void);
    void (*wait)(void);                /* a synchronous call waits: yield for a while */
    uint32_t (*owner)(void);           /* the running program, for snd_owner_ended */
    /* deliver a callBackCmd: the channel's callBack routine (guest
     * address, or one registered with snd_set_native_callback) */
    void (*callback)(SndChannelPtr chan, uint32_t routine, const SndCommand *cmd);
};
extern struct snd_platform snd_platform;
extern bool snd_output;                /* true: the sound can be heard */
extern const char *snd_output_name;    /* "HDMI", "none", ... */

void snd_mix(int16_t *out, uint32_t frames);   /* interleaved stereo; the audio thread */
void snd_idle(void);                   /* deliver the running program's callbacks (and the system's) */
bool snd_owner_plays(uint32_t owner);   /* is one of its channels playing? */
void snd_owner_ended(uint32_t owner);  /* a program ended: its channels go */
bool snd_alert(void);                  /* play the alert sound; false: not heard */
bool snd_system_channel(SndChannelPtr *ch);    /* one that belongs to no program; made if there is none */
/* Interface sounds (0.72; docs/DESKTOP.md): quiet clicks and glides the
 * Finder plays, unless "sound.ui = off". */
enum snd_ui { SND_UI_MENU, SND_UI_OPEN, SND_UI_CLOSE, SND_UI_BIN, SND_UI_DROP, SND_UI_SHOT, SND_UI_REMIND, SND_UI_PURR, SND_UI_MEW, SND_UI_START, SND_UI_MEOW, SND_UI_PRRP, SND_UI_YOWL, SND_UI_MIP, SND_UI_CRASH, SND_UI_GRUMBLE, SND_UI_CHATTER, SND_UI_YAWN, SND_UI_TROPHY };
void snd_ui(enum snd_ui which);
void snd_set_ui_sounds(bool on);
bool snd_ui_sounds(void);
const char *snd_alert_name(void);      /* the chosen alert sound */
void snd_set_alert_name(const char *name);
void snd_set_native_callback(SndChannelPtr chan, snd_native_callback fn);   /* = SndSetNativeCallBack */
bool snd_busy(SndChannelPtr chan);     /* something playing or queued */
int snd_channels_open(void);
/* MIDI note value to a frequency (Hz, 16.16 fixed point) */
uint32_t snd_note_freq(int note);
