#pragma once
/* HDMI audio on the BCM2711 (see hdmi_audio.c). Untested on hardware. */
#include "types.h"

bool hdmi_audio_start(uint32_t rate);   /* false: no HDMI sound */
void hdmi_audio_run(void) __attribute__((noreturn));   /* keeps the buffers full */
