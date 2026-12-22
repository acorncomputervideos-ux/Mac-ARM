#pragma once
/* GIF pictures, still and moving (original code, from the GIF89a
 * specification). The file's bytes stay with the caller while it is open. */
#include "types.h"

struct gif;
bool gif_is_gif(const uint8_t *d, uint32_t len);
struct gif *gif_open(const uint8_t *d, uint32_t len);      /* NULL: damaged, or no memory */
void gif_close(struct gif *g);
void gif_size(const struct gif *g, int *w, int *h, int *frames);
int gif_delay(const struct gif *g, int frame);             /* milliseconds it stays */
/* The picture as it looks at `frame`, 0x00RRGGBB, transparent parts white
 * and 0xff in the top byte; the gif's own memory. Frames in order are quick; going back starts again. */
const uint32_t *gif_frame(struct gif *g, int frame);
