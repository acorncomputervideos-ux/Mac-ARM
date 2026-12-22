/* Speaking aloud: see speak.h. The sound is made on a thread of its own
 * while it plays: making it is many times faster than hearing it, and the
 * buffer starts with a moment's silence to give it a start. */
#include "toolbox/speak.h"
#include "toolbox/dialogs.h"
#include "toolbox/memory.h"
#include "toolbox/sound.h"
#include "toolbox/utils.h"
#include "media/speech.h"
#include "clock.h"
#include "kprintf.h"
#include "sched.h"
#include "settings.h"

#define LEAD (SPEECH_RATE / 8)          /* the silence first */
#define MAX_PHONES 3000

static struct phone phones[MAX_PHONES];
static struct { int n, voice, rate; uint8_t *out; uint32_t len; } job;
static volatile bool making;
static Ptr buf;                         /* a sound header and its samples, in the System heap */
static SndChannelPtr chan;
static bool loaded;
static NFSpeechPrefs prefs = { 0, 100, false, false };

static int num(const char *s)
{
    int v = 0;
    while (*s >= '0' && *s <= '9' && v < 10000)
        v = v * 10 + *s++ - '0';
    return v;
}

static void load(void)
{
    if (loaded)
        return;
    loaded = true;
    int v = num(settings_get("speech.voice", "0")), r = num(settings_get("speech.rate", "100"));
    prefs.voice = (int16_t)(v < speech_nvoices ? v : 0);
    prefs.rate = (int16_t)(r >= 50 && r <= 250 ? r : 100);
    prefs.alerts = !strcmp(settings_get("speech.alerts", "off"), "on");
    prefs.hours = !strcmp(settings_get("speech.hours", "off"), "on");
}

int16_t NFCountVoices(void) { return (int16_t)speech_nvoices; }
const char *NFVoiceName(int16_t v) { return v >= 0 && v < speech_nvoices ? speech_voices[v].name : ""; }

void NFGetSpeechPrefs(NFSpeechPrefs *p)
{
    load();
    *p = prefs;
}

void NFSetSpeechPrefs(const NFSpeechPrefs *p)
{
    load();
    prefs = *p;
    if (prefs.voice < 0 || prefs.voice >= speech_nvoices)
        prefs.voice = 0;
    prefs.rate = MIN(MAX(prefs.rate, 50), 250);
    char t[12];
    ksnprintf(t, sizeof t, "%d", prefs.voice);
    settings_set("speech.voice", t);
    ksnprintf(t, sizeof t, "%d", prefs.rate);
    settings_set("speech.rate", t);
    settings_set("speech.alerts", prefs.alerts ? "on" : "off");
    settings_set("speech.hours", prefs.hours ? "on" : "off");
    settings_save();
}

static void maker(void *arg)
{
    (void)arg;
    speech_sound(phones, job.n, &speech_voices[job.voice], job.rate, job.out, job.len);
    making = false;
    thread_exit();
}

bool NFSpeechBusy(void) { return buf && (making || (chan && snd_busy(chan))); }

void NFStopSpeech(void)
{
    speech_cancel = true;
    if (chan) {
        SndCommand f = { flushCmd, 0, 0 }, q = { quietCmd, 0, 0 };
        SndDoImmediate(chan, &f);
        SndDoImmediate(chan, &q);
    }
    while (making)
        thread_yield();
    speech_cancel = false;
    if (buf)
        DisposePtr(buf);
    buf = 0;
}

void speak_idle(void)
{
    if (buf && !NFSpeechBusy())
        NFStopSpeech();
}

OSErr NFSpeak(const char *text, int16_t voice, int16_t rate)
{
    load();
    NFStopSpeech();
    job.voice = voice >= 0 && voice < speech_nvoices ? voice : prefs.voice;
    job.rate = rate ? rate : prefs.rate;
    job.n = speech_phonemes(text, phones, MAX_PHONES);
    if (!job.n)
        return noErr;
    job.len = speech_sound(phones, job.n, &speech_voices[job.voice], job.rate, NULL, 0);
    if (!snd_system_channel(&chan))
        return notEnoughHardwareErr;
    THz z = GetZone();
    SetZone(SystemZone());
    uint32_t total = 22 + LEAD + job.len;
    buf = NewPtr((Size)total);
    SetZone(z);
    if (!buf)
        return memFullErr;
    uint8_t *p = Gn(buf, total);
    memset(p, 0, 22);                   /* a standard sound header (Sound, 2-104) */
    wr32(buf + 4, LEAD + job.len);
    wr32(buf + 8, (uint32_t)SPEECH_RATE << 16);
    p[21] = 60;
    memset(p + 22, 0x80, LEAD + job.len);
    job.out = p + 22 + LEAD;
    making = true;
    if (!thread_create("speech", maker, NULL, -1)) {
        making = false;
        NFStopSpeech();
        return memFullErr;
    }
    SndCommand c = { bufferCmd, 0, (int32_t)buf };
    SndDoImmediate(chan, &c);
    return noErr;
}

static void time_text(char *t, size_t n)
{
    DateTimeRec d;
    SecondsToDate(clock_now(), &d);
    if (clock_24h()) {
        ksnprintf(t, n, "It is %d:%02d.", d.hour, d.minute);
        return;
    }
    if (d.minute)
        ksnprintf(t, n, "It is %d:%02d %s.", (d.hour + 11) % 12 + 1, d.minute, d.hour < 12 ? "AM" : "PM");
    else
        ksnprintf(t, n, "It is %d o'clock%s.", (d.hour + 11) % 12 + 1,
                  d.hour < 12 ? " in the morning" : d.hour < 18 ? " in the afternoon" : " in the evening");
}

void NFSpeakTime(void)
{
    char t[64];
    time_text(t, sizeof t);
    NFSpeak(t, -1, 0);
}

void speak_hours(void)
{
    load();
    static int last = -1;
    DateTimeRec d;
    SecondsToDate(clock_now(), &d);
    if (prefs.hours && last >= 0 && d.hour != last && d.minute == 0)
        NFSpeakTime();
    last = d.hour;
}

static void alert_text(const char *text)
{
    load();
    if (prefs.alerts)
        NFSpeak(text, -1, 0);
}

void speak_init(void) { dm_hooks.alert_text = alert_text; }
