/*
 * The few SANE calls Interest makes (original). The Multiversal
 * Interfaces leave SANE out, so these declare the package traps
 * directly, with Retro68's inline trap words: _FP68K ($A9EB), _Elems68K
 * ($A9EC) and _Pack7 ($A9EE) with its decimal selectors.
 *
 * Both FP68K and Elems68K take operand addresses on the stack, the last
 * pushed first popped, then an opword; Pascal pushes parameters left to
 * right, so each declaration lists them in the order they are pushed.
 * The opwords are the ones in docs/SANE.md.
 */
#pragma once
#include <MacTypes.h>

typedef struct { short w[5]; } SaneExt;          /* SANE's extended: 80 bits */

typedef struct {
    char sgn;                       /* 0 or 1 */
    char unused;
    short exp;                      /* value = sig * 10^exp */
    unsigned char sig[22];          /* length byte, up to 20 digits, a spare byte */
} SaneDecimal;                      /* 26 bytes */

typedef struct {
    char style;                     /* 0: floating, 1: fixed */
    char unused;
    short digits;
} SaneDecForm;

enum {
    /* FP68K operations, and operand formats (bits 13-11) */
    fpAdd = 0x0000, fpSub = 0x0002, fpMul = 0x0004, fpDiv = 0x0006,
    fpDec2Bin = 0x0009, fpBin2Dec = 0x000B,
    fmtExt = 0x0000, fmtInt = 0x2000, fmtLong = 0x2800,
    /* Elems68K operations */
    elCompound = 0xC014, elAnnuity = 0xC016,
};

/* dst op= src, and the conversions with two operands */
pascal void sane_fp2(const void *src, void *dst, short op) M68K_INLINE(0xA9EB);
/* binary -> decimal: dst decimal, src binary, a SaneDecForm */
pascal void sane_fp3(const SaneDecForm *form, const void *src, void *dst, short op) M68K_INLINE(0xA9EB);
/* compound and annuity: dst = f(src, src2) */
pascal void sane_elems3(const void *src2, const void *src, void *dst, short op) M68K_INLINE(0xA9EC);

/* Pack7: a decimal number in a Pascal string, from s[*index] on */
pascal void sane_pstr2dec(ConstStr255Param s, short *index, SaneDecimal *d, Boolean *validPrefix)
    M68K_INLINE(0x3F3C, 0x0002, 0xA9EE);
/* Pack7: a decimal as text; the DecForm goes by value, style in the high byte */
pascal void sane_dec2str(long form, const SaneDecimal *d, unsigned char *s)
    M68K_INLINE(0x3F3C, 0x0003, 0xA9EE);
