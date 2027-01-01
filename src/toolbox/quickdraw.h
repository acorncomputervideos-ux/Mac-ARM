#pragma once
/*
 * QuickDraw - original implementation from "Inside Macintosh: Imaging With
 * QuickDraw". No Apple code.
 *
 * Conventions:
 *  - Small value types (Rect, Point, Pattern, RGBColor) are passed to the
 *    native API as C structs. Classic code passes pointers into its own
 *    memory; the future 68k/PPC trap layer copies those few bytes.
 *  - Everything applications keep pointers or handles to lives in guest
 *    memory in the documented Mac layout: GrafPorts and CGrafPorts,
 *    regions, polygons, PixMaps, the QuickDraw globals.
 *  - Region contents: Apple never documented the data after rgnSize and
 *    rgnBBox. Ninefold uses its own format (see region.c); rectangular
 *    regions are 10 bytes, as on Mac OS.
 *  - Pixels: 1-bit BitMaps and 32-bit PixMaps (big-endian xRGB, the Mac
 *    format). Other depths come later.
 */
#include "toolbox/memory.h"

typedef struct { int16_t top, left, bottom, right; } Rect;
typedef struct { int16_t v, h; } Point;
typedef struct { uint8_t pat[8]; } Pattern;
typedef struct { uint16_t red, green, blue; } RGBColor;
typedef struct { uint16_t data[16], mask[16]; Point hotSpot; } Cursor;

typedef Handle RgnHandle;
typedef Handle PolyHandle;
typedef Handle PixMapHandle;
typedef Handle PixPatHandle;
typedef Ptr GrafPtr;            /* GrafPort or CGrafPort in guest memory */
typedef Ptr CGrafPtr;
typedef GrafPtr GWorldPtr;

/* Transfer modes */
enum {
    srcCopy = 0, srcOr, srcXor, srcBic, notSrcCopy, notSrcOr, notSrcXor, notSrcBic,
    patCopy = 8, patOr, patXor, patBic, notPatCopy, notPatOr, notPatXor, notPatBic,
    transparent = 36, hilite = 50,
};

/* Old-style colours (ForeColor/BackColor) */
enum { blackColor = 33, whiteColor = 30, redColor = 205, greenColor = 341,
       blueColor = 409, cyanColor = 273, magentaColor = 137, yellowColor = 69 };

/* GrafPort / CGrafPort field offsets (Imaging With QuickDraw, 3-5 / 4-10) */
enum {
    gpDevice = 0, gpPortBits = 2, cpPortPixMap = 2, cpPortVersion = 6, cpGrafVars = 8,
    cpChExtra = 12, cpPnLocHFrac = 14, gpPortRect = 16, gpVisRgn = 24, gpClipRgn = 28,
    gpBkPat = 32, cpBkPixPat = 32, cpRGBFgColor = 36, cpRGBBkColor = 42, gpFillPat = 40,
    gpPnLoc = 48, gpPnSize = 52, gpPnMode = 56, gpPnPat = 58, cpPnPixPat = 58,
    cpFillPixPat = 62, gpPnVis = 66, gpTxFont = 68, gpTxFace = 70, gpTxMode = 72,
    gpTxSize = 74, gpSpExtra = 76, gpFgColor = 80, gpBkColor = 84, gpColrBit = 88,
    gpPatStretch = 90, gpPicSave = 92, gpRgnSave = 96, gpPolySave = 100, gpGrafProcs = 104,
    kGrafPortSize = 108,
};

/* ---- regions (region.c) ---- */
RgnHandle NewRgn(void);
void DisposeRgn(RgnHandle r);
void CopyRgn(RgnHandle src, RgnHandle dst);
void SetEmptyRgn(RgnHandle r);
void SetRectRgn(RgnHandle r, int16_t left, int16_t top, int16_t right, int16_t bottom);
void RectRgn(RgnHandle r, const Rect *rect);
void OffsetRgn(RgnHandle r, int16_t dh, int16_t dv);
void InsetRgn(RgnHandle r, int16_t dh, int16_t dv);
void SectRgn(RgnHandle a, RgnHandle b, RgnHandle dst);
void UnionRgn(RgnHandle a, RgnHandle b, RgnHandle dst);
void DiffRgn(RgnHandle a, RgnHandle b, RgnHandle dst);
void XorRgn(RgnHandle a, RgnHandle b, RgnHandle dst);
bool PtInRgn(Point p, RgnHandle r);
bool RectInRgn(const Rect *rect, RgnHandle r);
bool EqualRgn(RgnHandle a, RgnHandle b);
bool EmptyRgn(RgnHandle r);
void GetRegionBounds(RgnHandle r, Rect *bounds);
/* native: each rectangle of a region, top to bottom */
void qd_rgn_rects(RgnHandle r, void (*fn)(const Rect *r, void *ctx), void *ctx);
void OpenRgn(void);
void CloseRgn(RgnHandle dst);

/* ---- rectangles and points (qdutil.c) ---- */
void SetRect(Rect *r, int16_t left, int16_t top, int16_t right, int16_t bottom);
void OffsetRect(Rect *r, int16_t dh, int16_t dv);
void InsetRect(Rect *r, int16_t dh, int16_t dv);
bool SectRect(const Rect *a, const Rect *b, Rect *dst);
void UnionRect(const Rect *a, const Rect *b, Rect *dst);
bool PtInRect(Point p, const Rect *r);
bool EmptyRect(const Rect *r);
bool EqualRect(const Rect *a, const Rect *b);
void Pt2Rect(Point a, Point b, Rect *dst);
void SetPt(Point *p, int16_t h, int16_t v);
void AddPt(Point src, Point *dst);
void SubPt(Point src, Point *dst);
int16_t Random(void);

/* ---- ports and global state (quickdraw.c) ---- */
void InitGraf(Ptr thePortVar);              /* guest address of the qd.thePort variable */
void qd_arrow(Cursor *c);                   /* the standard arrow (qd.arrow) */
void OpenPort(GrafPtr port);
void InitPort(GrafPtr port);
void ClosePort(GrafPtr port);
void OpenCPort(CGrafPtr port);
void InitCPort(CGrafPtr port);
void CloseCPort(CGrafPtr port);
GrafPtr NewPortNative(bool color);       /* allocate + open (native convenience) */
void SetPort(GrafPtr port);
void GetPort(GrafPtr *port);
GrafPtr qd_port(void);
void SetPortBits(Ptr bitMap);            /* guest BitMap (14 bytes) */
void PortSize(int16_t width, int16_t height);
void MovePortTo(int16_t left, int16_t top);
void SetOrigin(int16_t h, int16_t v);
void SetClip(RgnHandle r);
void GetClip(RgnHandle r);
void ClipRect(const Rect *r);
void GetPortRect(Rect *r);
void GlobalToLocal(Point *p);
void LocalToGlobal(Point *p);
void BackPat(const Pattern *p);
void ForeColor(int32_t c);
void BackColor(int32_t c);
void RGBForeColor(const RGBColor *c);
void RGBBackColor(const RGBColor *c);
void GetForeColor(RGBColor *c);
void GetBackColor(RGBColor *c);
bool qd_is_color_port(GrafPtr p);
/* A port's background colour (basic ports too) and its portBits.bounds or
 * PixMap bounds; false if it has none. */
void qd_port_back_color(GrafPtr p, RGBColor *c);
bool qd_port_bounds(GrafPtr p, Rect *r);
PixMapHandle qd_screen_pixmap(void);     /* the main screen */

/* QuickDraw global patterns (also in the guest QDGlobals) */
extern const Pattern qdWhite, qdBlack, qdGray, qdLtGray, qdDkGray;

/* ---- pen and lines ---- */
void HidePen(void);
void ShowPen(void);
void GetPen(Point *p);
void PenSize(int16_t w, int16_t h);
void PenMode(int16_t mode);
void PenPat(const Pattern *p);
void PenNormal(void);
void MoveTo(int16_t h, int16_t v);
void Move(int16_t dh, int16_t dv);
void LineTo(int16_t h, int16_t v);
void Line(int16_t dh, int16_t dv);

/* ---- shapes ---- */
void FrameRect(const Rect *r);
void PaintRect(const Rect *r);
void EraseRect(const Rect *r);
void InvertRect(const Rect *r);
void FillRect(const Rect *r, const Pattern *p);
void FrameOval(const Rect *r);
void PaintOval(const Rect *r);
void EraseOval(const Rect *r);
void InvertOval(const Rect *r);
void FillOval(const Rect *r, const Pattern *p);
void FrameRoundRect(const Rect *r, int16_t ow, int16_t oh);
void PaintRoundRect(const Rect *r, int16_t ow, int16_t oh);
void EraseRoundRect(const Rect *r, int16_t ow, int16_t oh);
void InvertRoundRect(const Rect *r, int16_t ow, int16_t oh);
void FillRoundRect(const Rect *r, int16_t ow, int16_t oh, const Pattern *p);
void FrameArc(const Rect *r, int16_t start, int16_t arc);
void PaintArc(const Rect *r, int16_t start, int16_t arc);
void EraseArc(const Rect *r, int16_t start, int16_t arc);
void InvertArc(const Rect *r, int16_t start, int16_t arc);
void FillArc(const Rect *r, int16_t start, int16_t arc, const Pattern *p);
void FrameRgn(RgnHandle r);
void PaintRgn(RgnHandle r);
void EraseRgn(RgnHandle r);
void InvertRgn(RgnHandle r);
void FillRgn(RgnHandle r, const Pattern *p);

/* ---- polygons ---- */
PolyHandle OpenPoly(void);
void ClosePoly(void);
void KillPoly(PolyHandle p);
void OffsetPoly(PolyHandle p, int16_t dh, int16_t dv);
void FramePoly(PolyHandle p);
void PaintPoly(PolyHandle p);
void ErasePoly(PolyHandle p);
void InvertPoly(PolyHandle p);
void FillPoly(PolyHandle p, const Pattern *pat);
/* colour pixel patterns (types 0 and 2 drawn; see quickdraw.c) */
PixPatHandle NewPixPat(void);
PixPatHandle GetPixPat(int16_t id);               /* a 'ppat' resource */
void DisposePixPat(PixPatHandle pp);
void CopyPixPat(PixPatHandle src, PixPatHandle dst);
void MakeRGBPat(PixPatHandle pp, const RGBColor *c);
void PenPixPat(PixPatHandle pp);
void BackPixPat(PixPatHandle pp);
void FillCRect(const Rect *r, PixPatHandle pp);
void FillCOval(const Rect *r, PixPatHandle pp);
void FillCRoundRect(const Rect *r, int16_t ow, int16_t oh, PixPatHandle pp);
void FillCArc(const Rect *r, int16_t startAngle, int16_t arcAngle, PixPatHandle pp);
void FillCRgn(RgnHandle r, PixPatHandle pp);
void FillCPoly(PolyHandle p, PixPatHandle pp);

/* ---- text (through the Font Manager) ---- */
typedef struct { int16_t ascent, descent, widMax, leading; } FontInfo;
void TextFont(int16_t font);
void TextFace(int16_t face);
void TextMode(int16_t mode);
void TextSize(int16_t size);
void DrawChar(uint8_t c);
void DrawString(const uint8_t *pstr);              /* Pascal string */
void DrawText(const void *text, int16_t first, int16_t count);
void qd_draw_cstring(const char *s);               /* native convenience */
int16_t CharWidth(uint8_t c);
int16_t StringWidth(const uint8_t *pstr);
int16_t TextWidth(const void *text, int16_t first, int16_t count);
void GetFontInfo(FontInfo *info);

/* ---- bits ---- */
/* srcBits/dstBits: guest BitMap or PixMap, or a port's portBits field. */
void CopyBits(Ptr srcBits, Ptr dstBits, const Rect *srcRect, const Rect *dstRect,
              int16_t mode, RgnHandle maskRgn);
void ScrollRect(const Rect *r, int16_t dh, int16_t dv, RgnHandle updateRgn);
void CopyMask(Ptr srcBits, Ptr maskBits, Ptr dstBits, const Rect *srcRect, const Rect *maskRect,
              const Rect *dstRect);
bool GetPixel(int16_t h, int16_t v);

/* ---- pen state, mapping (8e) ---- */
typedef struct { Point pnLoc, pnSize; int16_t pnMode; Pattern pnPat; } PenState;
void GetPenState(PenState *s);
void SetPenState(const PenState *s);
void SpaceExtra(int32_t extra);                    /* Fixed; kept in the port, not yet applied */
void ColorBit(int16_t whichBit);
void ScalePt(Point *p, const Rect *srcRect, const Rect *dstRect);
void MapPt(Point *p, const Rect *srcRect, const Rect *dstRect);
void MapRect(Rect *r, const Rect *srcRect, const Rect *dstRect);
void MapRgn(RgnHandle rgn, const Rect *srcRect, const Rect *dstRect);
void MapPoly(PolyHandle poly, const Rect *srcRect, const Rect *dstRect);
PixMapHandle NewPixMap32(int16_t width, int16_t height);   /* pixels in a separate handle */
void DisposePixMap32(PixMapHandle pm);
/* Ninefold: a 32-bit picture to draw in, w by h, as a port: SetPort to it
 * and draw, then CopyBits its GetGWorldPixMap to a window (0.80). */
GWorldPtr NFNewGWorld(int16_t width, int16_t height);
void NFDisposeGWorld(GWorldPtr gw);

/* Offscreen graphics worlds (32-bit only for now). */
GWorldPtr qd_new_gworld(const Rect *bounds);
GWorldPtr qd_new_gworld_depth(const Rect *bounds, int depth);     /* 1 or 32 */
PixMapHandle NewPixMap1(int16_t width, int16_t height);
void SetPortPix(PixMapHandle pm);
/* Colour tables (CTab handles): the shared empty one direct pixmaps point
 * to, the standard 'clut's, and a new seed for a changed table. */
Handle qd_direct_ctab(void);
bool qd_shared_ctab(Handle h);
Handle qd_std_ctab(int16_t id);
uint32_t qd_new_ctseed(void);
void qd_dispose_gworld(GWorldPtr gw);
PixMapHandle GetGWorldPixMap(GWorldPtr gw);

/* Native: copy host 0xRRGGBB pixels into the current port at (left, top)
 * (local coordinates, clipped); keyed: a non-zero top byte is transparent. */
/* What is painted in this colour in a 32-bit port is lined with fine stripes
 * (what windows are lined with in Glass, 1.3); above 0xffffff: nothing is. */
extern uint32_t qd_paper;
/* Night (2.0). A dark look is a light one seen the other way round: programs
 * and managers go on asking for white paper and black ink, and in the ports
 * that take part what is painted in a pale colour comes out dark and what is
 * written in a dark one light. Strong colours, pictures and white words stay
 * as they are. qd_night_port says which ports take part (NULL: all). Where
 * qd_glass is set (a picture as big as the screen, 0xRRGGBB, of how paper
 * looks at each place with what is behind it shining through), what is
 * painted in qd_paper's colour comes out as that. */
extern bool qd_night;
extern bool qd_lined;                    /* qd_paper has its stripes */
extern bool (*qd_night_port)(GrafPtr p);
extern const uint32_t *qd_glass;
extern int qd_glass_w;                   /* its width */
bool qd_on_screen(void);                 /* the current port draws on the screen */
bool qd_is_night(void);                  /* here and now: in the current port */
uint32_t qd_night_fill(uint32_t rgb);
uint32_t qd_night_ink(uint32_t rgb);
#define QD_WHITE 0xfffffeu               /* a white that stays white at night, for marks on strong colours */
void qd_blit_native(const uint32_t *px, int w, int h, int stride, int16_t left, int16_t top, bool keyed);
/* Native: wrap 32-bit pixels at a guest address as the screen. */
void qd_init_screen(Ptr base, int16_t width, int16_t height, int16_t rowBytes);
/* Called after drawing so the display shows it (set by the kernel). */
extern void (*qd_dirty_hook)(int16_t top, int16_t left, int16_t bottom, int16_t right);
