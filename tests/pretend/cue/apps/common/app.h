#pragma once
/* The program's frame, for a test: no window, nothing kept, sounds counted. */
#include "apps/common/canvas.h"
struct app {
    const char *name; uint32_t creator; int w, h, period; bool background, own_full;
    void (*start)(void), (*tick)(void), (*draw)(void), (*press)(int, int, int, int), (*drag)(int, int), (*release)(int, int), (*key)(int, int, int), (*menus)(void), (*command)(int, int);
    bool (*close)(void), (*event)(const EventRecord *);
    void (*wheel)(int, int, int);
    void (*fill)(bool);
};
static struct canvas app_canvas, app_full;
static WindowPtr app_win = 1, app_fullwin;
static bool app_dirty, app_quit, app_mute;
static int app_full_max, app_sounds, app_run(struct app *);
static void app_sound(int id) { (void)id; app_sounds++; }
static int32_t app_load(const char *n, void *b, int32_t c) { (void)n, (void)b, (void)c; return -1; }
static bool app_save(const char *n, const void *b, int32_t c) { (void)n, (void)b, (void)c; return true; }
static bool app_go_full(void) { return false; }
static void app_end_full(void) {}
static void app_show_full(void) {}
#ifdef THIS_GAME                        /* trophies: counted, and that is all */
static int trophies_won, scores_kept;
static inline bool NFTrophy(const char *game, int16_t n, const char *title) { (void)game, (void)n, (void)title; return trophies_won++ >= 0; }
static inline int16_t NFScore(const char *game, int32_t value, bool lowest) { (void)game, (void)value, (void)lowest; return (int16_t)(scores_kept++ >= 0); }
#include "apps/common/trophies.h"
#endif
