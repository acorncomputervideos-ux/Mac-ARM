#pragma once
/*
 * Printing to PDF - original code. Each printed page is recorded as a
 * QuickDraw picture (picture.c); this turns those pictures into the pages
 * of a PDF file (ISO 32000-1, "Document management - Portable document
 * format - Part 1: PDF 1.7"): shapes become paths, text becomes text in
 * PDF's standard fonts, pixels become images. So a printout is as sharp
 * as the paper allows, the way a LaserWriter turned QuickDraw into
 * PostScript, but with none of Apple's code: Ninefold's own translation.
 */
#include "toolbox/quickdraw.h"

struct pdf_doc;

struct pdf_doc *pdf_new(void);
/* One page of paper_w x paper_h points from the picture `pict` (as
 * ClosePicture makes them: version 2). The picture's frame is placed with
 * its top left corner at (page_x, page_y) points from the paper's top left. */
bool pdf_page(struct pdf_doc *d, const uint8_t *pict, uint32_t len, int paper_w, int paper_h,
              int page_x, int page_y);
int pdf_pages(const struct pdf_doc *d);
/* The finished file: *out stays the document's until pdf_free. Title:
 * a C string, or NULL. */
bool pdf_finish(struct pdf_doc *d, const char *title, const uint8_t **out, uint32_t *len);
void pdf_free(struct pdf_doc *d);

/* Ninefold: what a recording holds, handed over instead of being made into
 * a PicHandle (the Print Manager's pages can be larger than an
 * application's heap). The buffer is the caller's to qd_free. */
bool pic_take(uint8_t **buf, uint32_t *len);
