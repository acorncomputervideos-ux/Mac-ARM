#pragma once
/*
 * Between the engine's side (glue.c, which knows the engine's headers) and
 * Ninefold's (doom.c and libc.c, which know the Toolbox). Original.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- the engine asks ---- */
void port_show(const uint8_t *px, const uint32_t pal[256]);     /* 320 x 200; colours as in a canvas */
uint32_t port_ms(void);                 /* stands still while the game is not in front */
void port_sleep(void);                  /* a moment for the rest of the system */
void port_poll(void);                   /* before each 35th of a second: keys and mouse, by glue_key and glue_mouse */
_Noreturn void port_leave(const char *why);     /* why: an error, or NULL */
void port_say(const char *s);           /* the serial console */
extern char port_saves[40];             /* goes before the names of saved games */

/* ---- Ninefold asks ---- */
void glue_start(int argc, char **argv);
void glue_tick(void);                   /* often: a frame if it is time */
void glue_stop(void);                   /* settings are written */
void glue_key(bool down, int key, int ch);
void glue_mouse(int buttons, int dx);
bool glue_playing(void);                /* walking about: no menu, no title */
void glue_sound(int16_t *out, int n);   /* n frames, left and right */
