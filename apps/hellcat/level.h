#pragma once
/*
 * Hellcat: what the forge makes and the game reads (original; docs/HELLCAT.md).
 * A place is a block of stone, 80 x 80 metres and 16 high, hollowed out in
 * steps of a metre across and half a metre up. x is east, y up, z north.
 * Both sides are little-endian, so these go to the file as they are.
 */
#include <stdint.h>
#include <stdbool.h>
enum { MX = 80, MY = 32, MZ = 80 };
enum { M = 256, HALF = 128 };                   /* a metre, and a step up, in the picture's units */
#define VOX(x, y, z) ((y) * (MX * MZ) + (z) * MX + (x))
/* a voxel: its texture + 1 (0: air), and which corner is left if it is cut across */
enum { SH_FULL, SH_SW, SH_SE, SH_NE, SH_NW };
#define V_MAT(v) ((v) & 255)
#define V_SHAPE(v) ((v) >> 8 & 7)

enum { TEX = 64, TEXTURES = 64, SURFS = 9000, LUX = 1500000, THINGS = 400, MOVERS = 40, TRIGGERS = 60, WORDS = 3000 };
enum { TF_LIQUID = 1, TF_SKY = 2, TF_GLOW = 4 };        /* of a texture */

/* A flat piece of wall, floor or roof with its own light: at most 4 x 4 m */
struct surf {
    int16_t v[4][3];                    /* the corners, in 1/256 m; v[0] is where the picture begins */
    uint8_t n, face, tex, tu, tv;       /* corners; which way it looks; the texture, and from where in it */
    uint8_t lw, lh, pad;                /* how many lights across and down, 16 dots apart */
    int16_t w, h;                       /* in dots, 32 to the metre */
    uint32_t lux;                       /* its lights: three bytes each, 128 for once */
};
/* faces: +x -x +y -y +z -z, then the four slants, by the way they look: NE NW SW SE */
enum { F_E, F_W, F_UP, F_DOWN, F_N, F_S, F_NE, F_NW, F_SW, F_SE, FACES };
/* what one looks along, and the picture's way across and down, 16384 to the one */
static const int16_t face_n[FACES][3] = { { 16384, 0, 0 }, { -16384, 0, 0 }, { 0, 16384, 0 }, { 0, -16384, 0 }, { 0, 0, 16384 }, { 0, 0, -16384 }, { 11585, 0, 11585 }, { -11585, 0, 11585 }, { -11585, 0, -11585 }, { 11585, 0, -11585 } };
static const int16_t face_u[FACES][3] = { { 0, 0, 16384 }, { 0, 0, -16384 }, { 16384, 0, 0 }, { 16384, 0, 0 }, { -16384, 0, 0 }, { 16384, 0, 0 }, { -11585, 0, 11585 }, { -11585, 0, -11585 }, { 11585, 0, -11585 }, { 11585, 0, 11585 } };
static const int16_t face_v[FACES][3] = { { 0, -16384, 0 }, { 0, -16384, 0 }, { 0, 0, -16384 }, { 0, 0, 16384 }, { 0, -16384, 0 }, { 0, -16384, 0 }, { 0, -16384, 0 }, { 0, -16384, 0 }, { 0, -16384, 0 }, { 0, -16384, 0 } };

/* doors, lifts and walls that aren't: boxes that move up or down */
enum { MV_DOOR, MV_LIFT, MV_SECRET, MV_CRUSHER, MV_STILL };
struct mover { int16_t x0, y0, z0, x1, y1, z1; int16_t travel, speed, wait; uint8_t kind, key, tex, tag; };      /* key: 1 fish, 2 mouse, 3 bird; tag: opens when everybody with that tag has gone */
enum { TR_SECRET = 1, TR_WORDS, TR_EXIT, TR_WAKE };
struct trigger { int16_t x0, y0, z0, x1, y1, z1; uint8_t what, tag; int16_t say; };
struct thing { int16_t x, y, z; uint8_t kind, turn, tag, skill; };      /* turn: of 256; tag: comes when that is woken; skill: from which on */

struct place {
    uint32_t magic;
    int32_t nsurf, nlux, nthing, nmover, ntrigger;
    int16_t sx, sy, sz; uint8_t sturn, sky, tune, arena; int16_t par; int16_t fog; uint32_t fogc;     /* arena: how many waves; par: seconds; fog: how many metres off it is thick */
    char name[40], line[160];
    struct mover mover[MOVERS];
    struct trigger trigger[TRIGGERS];
    struct thing thing[THINGS];
    char words[WORDS];
    uint8_t floors[256];                /* by texture + 1: 1 burns, 2 stings, 4 can be climbed */
    uint16_t vox[MX * MY * MZ];
    uint8_t air[MX * MZ * (MY / 4)][3];   /* the light in the middle of it: for whoever stands there */
    struct surf surf[SURFS];
    /* the lights follow */
};

/* things: who and what. The forge draws them, in this order. */
enum {
    T_NONE,
    T_MOUSE, T_HOUND, T_POSTMAN, T_VACUUM, T_PIGEON, T_CUCUMBER, T_GROOMER, T_VET, T_MAGPIE, T_CERBERUS, T_LASTFOE = T_CERBERUS,
    T_MILK, T_SARDINE, T_TREAT, T_COLLAR, T_CONE, T_BONES, T_BONEBOX, T_HAIR, T_HAIRBOX, T_CELL, T_CELLBOX, T_SOUL,
    T_NAILGUN, T_BLUNDER, T_HAIRGUN, T_LASER, T_TAILS,
    T_KEYFISH, T_KEYMOUSE, T_KEYBIRD, T_CATNIP, T_NINTH, T_BOX,
    T_BARREL, T_LAMP, T_TORCH, T_CANDLES, T_SPIKES, T_BONEPILE, T_BOWL, T_PLANT, T_CHAIR, T_COLUMN, T_CAGE, T_START2, THING_KINDS
};
/* pictures of things and people */
struct sprite { int16_t w, h, ox, oy; uint32_t at; };   /* ox, oy: where its feet are; dots from `at`, a byte each: ramp * 8 + shade, 0 nothing */
/* where each is among the pictures. Foes: seven poses (four steps, two of hitting, hurt) from five sides, then four of going. */
enum { FOES = 10, S_SIDES = 5, S_POSES = 7, S_DIE = S_SIDES * S_POSES, S_FOE = S_DIE + 4,
       S_THING = FOES * S_FOE, S_PER = 4,                                      /* four of each thing */
       S_FX = S_THING + (THING_KINDS - T_MILK) * S_PER,
       FX_LETTER = S_FX, FX_BONE = FX_LETTER + 2, FX_HAIR = FX_BONE + 2, FX_CONE = FX_HAIR + 2, FX_GOO = FX_CONE + 2, FX_FIRE = FX_GOO + 2, FX_FEATHER = FX_FIRE + 2, FX_BOOM = FX_FEATHER + 2, FX_PUFF = FX_BOOM + 6, FX_STAR = FX_PUFF + 4, FX_REMAINS = FX_STAR + 4,
       S_WEAPON = FX_REMAINS + FOES, WEAPONS = 6, W_FRAMES = 4,
       S_FACE = S_WEAPON + WEAPONS * W_FRAMES, FACES_ = 18, S_COUNT = S_FACE + FACES_ };
/* his face: four states of health looking left, ahead and right, then these */
enum { FACE_OUCH = 12, FACE_GRIN, FACE_MAD, FACE_DEAD, FACE_NIP, FACE_BLINK };
