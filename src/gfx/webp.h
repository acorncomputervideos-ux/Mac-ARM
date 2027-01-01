#pragma once
/* WebP pictures, still and moving (original code, from RFC 9649 and RFC
 * 6386). The file's bytes stay with the caller while it is open. */
#include "types.h"

struct webp;
bool webp_is_webp(const uint8_t *d, uint32_t len);
struct webp *webp_open(const uint8_t *d, uint32_t len);    /* NULL: damaged, or no memory */
void webp_close(struct webp *p);
void webp_size(const struct webp *p, int *w, int *h, int *frames);
int webp_delay(const struct webp *p, int frame);           /* milliseconds it stays */
/* The picture as it looks at `frame`, as png_decode_clear gives it: on
 * white, with how clear each pixel is in the top byte; the webp's own
 * memory. NULL: that frame is damaged, or no memory. Frames in order are
 * quick; going back starts again. */
const uint32_t *webp_frame(struct webp *p, int frame);
