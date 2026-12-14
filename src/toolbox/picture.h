#pragma once
/*
 * QuickDraw pictures - original implementation of the PICT format as
 * "Inside Macintosh: Imaging With QuickDraw" (chapter 7 and appendix A)
 * documents it. No Apple code.
 *
 * A picture is a handle: picSize (2), picFrame (8), then opcodes.
 * DrawPicture plays version 1 (byte opcodes) and version 2 (word opcodes,
 * data word-aligned) pictures; OpenPicture records extended version 2
 * pictures. What is drawn while a picture is open in the current port is
 * recorded, not drawn.
 *
 * Regions: Apple never documented the data inside a region, so a region
 * in a picture is read as its bounding box (rectangular regions, the
 * usual case, are exact), and recording writes a non-rectangular region
 * as the rectangles it is made of.
 */
#include "toolbox/quickdraw.h"

typedef Handle PicHandle;

PicHandle OpenPicture(const Rect *picFrame);
void      ClosePicture(void);
void      KillPicture(PicHandle pic);
void      DrawPicture(PicHandle pic, const Rect *dstRect);
PicHandle GetPicture(int16_t picID);              /* the 'PICT' resource */
void      PicComment(int16_t kind, int16_t dataSize, Handle data);

/* For quickdraw.c: is the current port recording a picture? Then the
 * drawing calls hand their work to these instead of drawing. `verb` is
 * frame, paint, erase, invert, fill (0-4), as in the opcodes. */
bool pic_recording(void);
enum { PIC_RECT, PIC_RRECT, PIC_OVAL, PIC_ARC };
void pic_rec_shape(int kind, int verb, const Rect *r, int a, int b, const Pattern *fill);
void pic_rec_rgn(int verb, RgnHandle rgn, const Pattern *fill);
void pic_rec_poly(int verb, PolyHandle poly, const Pattern *fill);
void pic_rec_line(Point from, Point to);
void pic_rec_text(Point at, const uint8_t *text, int count);
/* pixels: w x h, 0x00RRGGBB, drawn into dstRect with mode */
void pic_rec_pixels(const uint32_t *px, int w, int h, const Rect *dstRect, int mode);

/* From quickdraw.c, for pictures: the port's patterns (gpBkPat, gpPnPat,
 * gpFillPat), in old or colour ports alike. */
void qd_get_pat(int which, Pattern *p);
