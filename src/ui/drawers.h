#pragma once
#include "gfx/gfx.h"

/*
 * Drawers (0.86; docs/DESKTOP.md): folders kept as tabs along the bottom
 * of the desktop, as Mac OS had pop-up windows. A click on a tab slides
 * the folder's things up; the desktop owns that window (WIN_DRAWER) and
 * this file knows which drawers there are, where their tabs go, and what
 * is in the open one. Kept in ninefold/drawers.txt, "x path" a line.
 * Original code.
 */
#define DRAWERS_MAX 8
#define DRAWER_TAB_H 18

void drawers_load(void);
/* Make the folder a drawer, its tab about x (or move the tab there).
 * NULL, or why it can't be one. */
const char *drawers_add(const char *path, int x);
void drawers_remove(int i);
void drawers_moved(const char *from, const char *to);   /* the Finder moved or renamed an item */
bool drawers_rescan(void);              /* folders came or went: true if the tabs changed */

rect_t drawers_tab(int i);              /* on the screen; empty if there is none */
int drawers_hit(int x, int y);          /* the tab there, or -1 */
bool drawers_edge(int x, int y);        /* the bottom edge, where a folder becomes a drawer */
void drawers_draw(void);                /* the tabs, as part of the desktop */
const char *drawers_path(int i);

/* The open drawer. */
bool drawer_open(int i);                /* read the folder; false if it can't be */
void drawer_closed(void);
int drawer_showing(void);               /* or -1 */
rect_t drawer_rect(void);               /* the window's place when fully open */
void drawer_draw(rect_t c);             /* in the window: its content rectangle */
bool drawer_on_tab(rect_t c, int x, int y);
int drawer_item_at(rect_t c, int x, int y);     /* or -1 */
rect_t drawer_item_rect(rect_t c, int k);
bool drawer_item_path(int k, char *out, int cap);
bool drawer_item_folder(int k);
void drawer_select(int k);              /* -1: none */
