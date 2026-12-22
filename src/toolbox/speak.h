#pragma once
/*
 * Speaking aloud (0.80; docs/SPEECH.md): text through Ninefold's own
 * voice (media/speech.c) and the Sound Manager. One thing is said at a
 * time; something new cuts off the old. Ninefold's own calls, not Apple's
 * Speech Manager.
 */
#include "toolbox/mactypes.h"

typedef struct NFSpeechPrefs {
    int16_t voice;                      /* 0 to NFCountVoices() - 1 */
    int16_t rate;                       /* percent of the ordinary speed, 50-250 */
    bool alerts, hours;                 /* read alerts aloud; say the hour */
} NFSpeechPrefs;

/* Say a C string (Mac Roman). voice -1, rate 0: as in the settings. */
OSErr NFSpeak(const char *text, int16_t voice, int16_t rate);
bool NFSpeechBusy(void);
void NFStopSpeech(void);
int16_t NFCountVoices(void);
const char *NFVoiceName(int16_t voice);
void NFGetSpeechPrefs(NFSpeechPrefs *p);
void NFSetSpeechPrefs(const NFSpeechPrefs *p);      /* kept on the card */
void NFSpeakTime(void);                 /* "It is ten thirty in the morning." */

/* ---- native ---- */
void speak_init(void);
void speak_idle(void);                  /* the event loop: frees what has been said */
void speak_hours(void);                 /* the Finder, each second */
