/* Original artwork for Ninefold. Drawn for this project; intentionally NOT
 * copies of Apple's icons, logo or cursors. */
#pragma once
#include "gfx/gfx.h"

/* The logo is in logo_art.h (made by tools/logo.py). */
#include "ui/logo_art.h"

/* SD card volume icon, 32x32. */
static const char *const sdcard_rows[] = {
    "K000000 Gb0b0b0 Ddddddd Wffffff Y e0c050 B4060a0",
    "......KKKKKKKKKKKKKKKKKKKK......",
    ".....KWWWWWWWWWWWWWWWWWWWDK.....",
    "....KWDDDDDDDDDDDDDDDDDDDDGK....",
    "...KWDDYYKDYYKDYYKDYYKDDDDGK....",
    "..KWDDDYYKDYYKDYYKDYYKDDDDGK....",
    ".KWDDDDYYKDYYKDYYKDYYKDDDDGK....",
    "KWDDDDDYYKDYYKDYYKDYYKDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDBBBBBBBBBBBBBBBBDDDDGK....",
    "KWDDDBWWWWWWWWWWWWWWWWBDDDGK....",
    "KWDDDBWBBBBWBBBWBBBBWWBDDDGK....",
    "KWDDDBWBWWWWBWWBWWWBWWBDDDGK....",
    "KWDDDBWBBBBWBWWBWWWBWWBDDDGK....",
    "KWDDDBWWWWBWBWWBWWWBWWBDDDGK....",
    "KWDDDBWBBBBWBBBWBBBBWWBDDDGK....",
    "KWDDDBWWWWWWWWWWWWWWWWBDDDGK....",
    "KWDDDDBBBBBBBBBBBBBBBBDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWDDDDDDDDDDDDDDDDDDDDDDDDGK....",
    "KWGGGGGGGGGGGGGGGGGGGGGGGGGK....",
    ".KKKKKKKKKKKKKKKKKKKKKKKKKK.....",
    "................................",
    "................................",
    "................................",
};
static const struct pixmap sdcard_pm = { 32, 32, sdcard_rows };

/* Bin icon, 32x32. */
static const char *const bin_rows[] = {
    "K000000 G909090 Dc8c8c8 Wffffff",
    "................................",
    "............KKKKKKKK............",
    "...........KWWWWWWWWK...........",
    "......KKKKKKKKKKKKKKKKKKKK......",
    ".....KWWWWWWWWWWWWWWWWWWWDK.....",
    ".....KDDDDDDDDDDDDDDDDDDDGK.....",
    "......KKKKKKKKKKKKKKKKKKKK......",
    "......KWDDDDDDDDDDDDDDDDGK......",
    "......KWDDWGDDWGDDWGDDDDGK......",
    "......KWDDWGDDWGDDWGDDDDGK......",
    "......KWDDWGDDWGDDWGDDDDGK......",
    "......KWDDWGDDWGDDWGDDDDGK......",
    "......KWDDWGDDWGDDWGDDDDGK......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    ".......KWDWGDDWGDDWGDDDGK.......",
    "........KWDDDDDDDDDDDDGK........",
    "........KWDDDDDDDDDDDDGK........",
    "........KWDDDDDDDDDDDDGK........",
    "........KWGGGGGGGGGGGGGK........",
    ".........KKKKKKKKKKKKKK.........",
    "................................",
    "................................",
    "................................",
    "................................",
    "................................",
    "................................",
    "................................",
};
static const struct pixmap bin_pm = { 32, 32, bin_rows };

/* Pointer, 12x19. */
#define CURSOR_W 12
#define CURSOR_H 19
static const char *const cursor_rows[] = {
    "K000000 Wffffff",
    "K...........",
    "KK..........",
    "KWK.........",
    "KWWK........",
    "KWWWK.......",
    "KWWWWK......",
    "KWWWWWK.....",
    "KWWWWWWK....",
    "KWWWWWWWK...",
    "KWWWWWWWWK..",
    "KWWWWWWWWWK.",
    "KWWWWWKKKKKK",
    "KWWKWWK.....",
    "KWK.KWWK....",
    "KK..KWWK....",
    "K....KWWK...",
    ".....KWWK...",
    "......KWWK..",
    "......KKK...",
};
static const struct pixmap cursor_pm = { CURSOR_W, CURSOR_H, cursor_rows };

/* Alert icon for system errors, 32x32 (an exclamation in a hexagon). */
static const char *const alert_rows[] = {
    "K000000 Rd04040 Wffffff",
    "..........KKKKKKKKKKKK..........",
    ".........KRRRRRRRRRRRRK.........",
    "........KRRRRRRRRRRRRRRK........",
    ".......KRRRRRRRRRRRRRRRRK.......",
    "......KRRRRRRRRRRRRRRRRRRK......",
    ".....KRRRRRRRRRRRRRRRRRRRRK.....",
    "....KRRRRRRRRRWWWWRRRRRRRRRK....",
    "...KRRRRRRRRRRWWWWRRRRRRRRRRK...",
    "..KRRRRRRRRRRRWWWWRRRRRRRRRRRK..",
    ".KRRRRRRRRRRRRWWWWRRRRRRRRRRRRK.",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRWWWWRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRK",
    "KRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRK",
    ".KRRRRRRRRRRRRWWWWRRRRRRRRRRRRK.",
    "..KRRRRRRRRRRRWWWWRRRRRRRRRRRK..",
    "...KRRRRRRRRRRWWWWRRRRRRRRRRK...",
    "....KRRRRRRRRRWWWWRRRRRRRRRK....",
    ".....KRRRRRRRRRRRRRRRRRRRRK.....",
    "......KRRRRRRRRRRRRRRRRRRK......",
    ".......KRRRRRRRRRRRRRRRRK.......",
    "........KRRRRRRRRRRRRRRK........",
    ".........KRRRRRRRRRRRRK.........",
    "..........KKKKKKKKKKKK..........",
    "................................",
};
static const struct pixmap alert_pm = { 32, 32, alert_rows };
