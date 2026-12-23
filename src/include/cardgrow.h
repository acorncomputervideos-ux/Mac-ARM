#pragma once
#include "blockdev.h"

/* The card Ninefold is given out on is a small image, whatever the size of
 * the card it is written to. When it first starts, this makes its FAT32
 * volume fill the card. Only a volume that says it may grow is touched
 * (tools/mksdimg.py --grows-to-gb), and only if nothing lies after it.
 * Returns the MB gained, 0 if there was nothing to do, or an error. Call
 * it before the volume is mounted. */
int card_grow(struct blockdev *disk);
