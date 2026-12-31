#pragma once
/* Just enough of the system to run Corner Pocket and Green Baize in a test. */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define FOUR_CC(a, b, c, d) ((uint32_t)(a) << 24 | (b) << 16 | (c) << 8 | (d))
#define ksnprintf snprintf
typedef struct { int16_t top, left, bottom, right; } Rect;
typedef struct { int16_t v, h; } Point;
typedef struct { uint16_t red, green, blue; } RGBColor;
typedef uint32_t Handle, GWorldPtr, GrafPtr, WindowPtr, MenuHandle;
typedef uint8_t Str255[256], KeyMap[16];
typedef struct { int16_t what; uint32_t message, when; Point where; int16_t modifiers; } EventRecord;
enum { normal, bold, updateEvt = 6, mouseDown = 1, systemFont = 0, applFont = 1, kFontSans = 3, kFontMono = 4 };
static uint8_t *pretend_px[8];
static uint32_t pretend_ticks;
static uint8_t pretend_keys[16];
static uint32_t TickCount(void) { return pretend_ticks; }
static void GetKeys(uint8_t *k) { memcpy(k, pretend_keys, 16); }
static WindowPtr FrontWindow(void) { return 1; }
static MenuHandle GetMenuHandle(int m) { return (MenuHandle)m; }
static void EnableItem(MenuHandle m, int i) { (void)m, (void)i; }
static void DisableItem(MenuHandle m, int i) { (void)m, (void)i; }
static void CheckItem(MenuHandle m, int i, bool on) { (void)m, (void)i, (void)on; }
static void SysBeep(int n) { (void)n; }
static void HideCursor(void) {}
static void ShowCursor(void) {}
static void SetPort(GrafPtr p) { (void)p; }
static void GetPortRect(Rect *r) { *r = (Rect){ 0, 0, 640, 1000 }; }
static void GetMouse(Point *p) { *p = (Point){ 0, 0 }; }
static bool StillDown(void) { return false; }
static void BeginUpdate(WindowPtr w) { (void)w; }
static void EndUpdate(WindowPtr w) { (void)w; }
static void ParamText(const uint8_t *a, const uint8_t *b, const uint8_t *c, const uint8_t *d) { (void)a, (void)b, (void)c, (void)d; }
static int Alert(int id, void *f) { (void)id, (void)f; return 1; }

/* pictures off the screen: a number for each, and memory just as long as it should be */
static GWorldPtr NFNewGWorld(int16_t w, int16_t h)
{
    for (uint32_t i = 1; i < ARRAY_SIZE(pretend_px); i++)
        if (!pretend_px[i]) {
            pretend_px[i] = calloc((size_t)w * (size_t)h, 4);
            return i;
        }
    return 0;
}
static uint32_t GetGWorldPixMap(GWorldPtr g) { return g; }
static uint32_t rd32(uint32_t p) { return p; }
static void *Gn(uint32_t p, uint32_t n) { (void)n; return pretend_px[p]; }
static void GetPort(GrafPtr *p) { *p = 0; }
static void SetGWorld(uint32_t g, uint32_t d) { (void)g, (void)d; }
static void GetGWorld(uint32_t *g, uint32_t *d) { *g = 0, *d = 0; }
static void RGBForeColor(const RGBColor *c) { (void)c; }
static void RGBBackColor(const RGBColor *c) { (void)c; }
static void CopyBits(uint32_t a, uint32_t b, const Rect *c, const Rect *d, int e, uint32_t f) { (void)a, (void)b, (void)c, (void)d, (void)e, (void)f; }
static void TextFont(int f) { (void)f; }
static void TextSize(int f) { (void)f; }
static void TextFace(int f) { (void)f; }
static void TextMode(int f) { (void)f; }
static int TextWidth(const void *s, int a, int n) { (void)s, (void)a; return n * 7; }
static void MoveTo(int x, int y) { (void)x, (void)y; }
static void DrawText(const void *s, int a, int n) { (void)s, (void)a, (void)n; }

/* a sound channel of a program's own */
typedef uint32_t SndChannelPtr;
typedef struct { uint16_t cmd; int16_t param1; int32_t param2; } SndCommand;
enum { quietCmd = 3, flushCmd = 4, sampledSynth = 5, noErr = 0 };
static int SndDoImmediate(SndChannelPtr c, const SndCommand *k) { (void)c, (void)k; return 0; }
static int SndNewChannel(SndChannelPtr *c, int s, int i, int f) { (void)s, (void)i, (void)f; *c = 1; return 0; }
static int SndDisposeChannel(SndChannelPtr c, bool now) { (void)c, (void)now; return 0; }
static int SndPlay(SndChannelPtr c, Handle h, bool later) { (void)c, (void)h, (void)later; return 0; }
static int GetHandleSize(Handle h) { (void)h; return 0; }
static Handle GetResource(uint32_t type, int16_t id) { (void)type; return (Handle)id; }
