#pragma once
/*
 * AAC sound (the "LC" kind, which films have): original code, written from
 * ISO/IEC 14496-3; docs/FLEAPIT.md. It works in floating point, so it runs
 * as a job on a core of its own (see film.c), never in the program proper.
 * The HE kinds play without their added treble.
 */
#include "types.h"

struct aac;
struct aac *aac_new(void *(*grab)(size_t));
bool aac_setup(struct aac *a, const uint8_t *asc, int len, int *rate);     /* an MP4's AudioSpecificConfig */
int  aac_decode(struct aac *a, const uint8_t *d, int len, int16_t out[2048]);   /* one packet: 1024 pairs, or 0 if it is damaged */
void aac_restart(struct aac *a);
