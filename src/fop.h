/*
 * fop.h - Space Travel's floating point package (fop.s, 1969).
 *
 * The PDP-7 had no floating point hardware, so the game carries its own.
 * A number takes three 18-bit words:
 *
 *     word 0  exponent, a two's complement integer
 *     word 1  sign (bit 0400000) and the high 17 bits of the mantissa
 *     word 2  the low 18 bits of the mantissa
 *
 * value = sign * (mantissa / 2^35) * 2^exponent, and a normalized mantissa
 * has bit 0200000 of word 1 set (so 1.0 is 1;0200000;0).
 *
 * All arithmetic works on one floating accumulator (FAC), held in the
 * globals aexp, ams and ans. A call such as "fmp; x" in the original source
 * multiplies the FAC by the number at x; here it is fmp(x).
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef FOP_H
#define FOP_H

#include "pdp7.h"

typedef word fnum[3];          /* one floating point number */

extern word aexp, ams, ans;    /* the floating accumulator */

void fmp(const word *a);       /* FAC = FAC * a */
void fdv(const word *a);       /* FAC = FAC / a */
void fad(const word *a);       /* FAC = FAC + a */
void fno(void);                /* normalize the FAC */
void fcp(const word *a);       /* compare: AC has the sign of FAC - a */
void sfmp(const word *a);      /* short (one word of mantissa) multiply */
void sfdv(const word *a);      /* short divide */
void fld(const word *a);       /* FAC = a */
void fst(word *a);             /* a = FAC */
void fng(void);                /* FAC = -FAC */
void fix(void);                /* AC = (integer) FAC */
void flt(void);                /* FAC = (float) AC */
void fsqrt(void);              /* FAC = sqrt(FAC), "sqrt" in the original */

/* The original stops the program with "sys save" (a core dump) on a
 * division by zero or the square root of a negative number. */
void fop_fault(const char *what);

void fop_reset(void);

#endif
