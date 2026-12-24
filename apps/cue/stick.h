#pragma once
/* The cue's parts, from the tip: how far along each ends (mm), how thick it is there (tenths of a mm across), and its colour. */
static const struct { int16_t to, wide; uint32_t c; } stick[] = {
    { 0, 94, 0 }, { 8, 98, 0x3c78b8 }, { 30, 102, 0xf4f0e0 }, { 760, 190, 0xe2bc7c }, { 772, 192, 0xf0e8d0 }, { 1080, 246, 0x5a2414 }, { 1092, 248, 0xf0c050 }, { 1410, 288, 0x201418 }, { 1440, 290, 0x101014 } };
