#pragma once
/* The kernel's audio thread (src/kernel/audiohost.c): runs the Sound
 * Manager's mixer in real time and sends what it makes to the sound
 * output, if the board has one Ninefold can drive. */
#include "types.h"

void audio_start(void);
extern const char *audio_status;        /* for the Sound control panel */
