#pragma once
/* Shape -> region rasterisers used by QuickDraw (qdshapes.c). */
#include "toolbox/qdint.h"

void sh_rect(struct nrgn *out, const Rect *r);
void sh_oval(struct nrgn *out, const Rect *r);
void sh_roundrect(struct nrgn *out, const Rect *r, int ow, int oh);
/* Wedge of the oval in r from angle start through arc degrees; pixels
 * inside the oval `hole` (if not NULL) are left out (FrameArc). */
void sh_arc(struct nrgn *out, const Rect *r, int start, int arc, const Rect *hole);
void sh_edges(struct nrgn *out, const Point *a, const Point *b, int n);
void sh_line(struct nrgn *out, Point p0, Point p1, int pw, int ph);
