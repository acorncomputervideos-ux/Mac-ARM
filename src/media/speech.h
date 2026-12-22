#pragma once
/*
 * Ninefold's voice (0.80; docs/SPEECH.md): English text to speech.
 * Original code and data; integer arithmetic only, so it runs in the
 * kernel. Text becomes phonemes (a short list of awkward words, then
 * spelling rules), and phonemes become sound in a formant synthesizer: a
 * buzz or a hiss through resonators tuned to the shape of a mouth.
 */
#include "types.h"

#define SPEECH_RATE 22050
#define SPEECH_MAX_TEXT 1000            /* characters taken at a time */

struct speech_voice {
    const char *name;
    int pitch;                          /* Hz */
    int size;                           /* the formants, percent: more is a smaller mouth */
    int swing;                          /* how much the pitch moves, percent */
    int breath;                         /* hiss mixed into the buzz, percent; 100: a whisper */
    int wobble;                         /* vibrato, percent of the pitch */
};
extern const struct speech_voice speech_voices[];
extern const int speech_nvoices;

struct phone { uint8_t ph, stress; };   /* stress: 0 none, 1 stressed */

/* Text to phonemes; returns how many (at most `cap`). */
int speech_phonemes(const char *text, struct phone *out, int cap);
const char *speech_phone_name(int ph);  /* "AE", "SH"...; pauses are ",", ".", "?" and "!" */

/* Phonemes to sound, 8-bit offset binary at SPEECH_RATE. `rate`: percent
 * of the ordinary speed (50 to 250). Returns the samples made, stopping at
 * `cap`; with out NULL, how many there would be. */
uint32_t speech_sound(const struct phone *p, int n, const struct speech_voice *v, int rate, uint8_t *out, uint32_t cap);
extern volatile bool speech_cancel;     /* set: speech_sound stops soon */
