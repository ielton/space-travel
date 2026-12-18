/*
 * pdp7.h - the parts of the DEC PDP-7 that Space Travel's code depends on.
 *
 * Space Travel (Ken Thompson, 1969) was written in PDP-7 assembly language.
 * To translate it exactly, this file models the machine registers the code
 * uses and gives one C function per machine instruction, so the translation
 * in fop.c and st.c can follow the original line by line:
 *
 *     lac ams        ->  lac(ams);
 *     tad d1         ->  tad(1);
 *     sna cll        ->  if (sna()) ...  ; cll();
 *
 * A PDP-7 word has 18 bits. Here it lives in the low 18 bits of a uint32_t.
 * Integers are two's complement; bit 0 (the leftmost, 0400000) is the sign.
 *
 * Registers:
 *   AC  accumulator
 *   L   link, a one-bit extension of AC (the carry for tad, rotated by ral/rar)
 *   MQ  multiplier-quotient register of the Extended Arithmetic Element (EAE)
 *   SC  EAE step counter
 *
 * cycles counts 1.75-microsecond memory cycles, so the game can run at the
 * speed of a real PDP-7.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef PDP7_H
#define PDP7_H

#include <stdint.h>

typedef uint32_t word;

#define DMASK 0777777u   /* 18 data bits */
#define SIGN  0400000u   /* bit 0: the sign */

extern word AC, MQ;
extern int L, SC;
extern unsigned long cycles;

/* The Extended Arithmetic Element: one microprogrammed instruction word,
 * with the operand word that follows it for multiply and divide. */
void eae(word ir, word operand);

/* ---- memory reference instructions (2 memory cycles) ---- */

static inline void lac(word m) { AC = m & DMASK; cycles += 2; }               /* load AC */
static inline void dac(word *m) { *m = AC; cycles += 2; }                    /* deposit AC */
static inline void dzm(word *m) { *m = 0; cycles += 2; }                     /* deposit zero */
static inline void xor_(word m) { AC = (AC ^ m) & DMASK; cycles += 2; }     /* exclusive or */
static inline void and_(word m) { AC &= m; cycles += 2; }                   /* and */
static inline void tad(word m)                                               /* two's complement add */
{
    word sum = AC + (m & DMASK);
    if (sum > DMASK) L ^= 1;      /* a carry out of bit 0 complements the link */
    AC = sum & DMASK;
    cycles += 2;
}
static inline int isz(word *m)                                              /* increment, skip if zero */
{
    *m = (*m + 1) & DMASK;
    cycles += 2;
    return *m == 0;
}
static inline int sad(word m) { cycles += 2; return AC != (m & DMASK); }   /* skip if AC differs */

/* law n: load the instruction itself (0760000 | n) into AC. In the source a
 * bare negative number such as "-1" is exactly that: a law. */
static inline void law(word n) { AC = n & DMASK; cycles += 1; }

/* ---- operate instructions (1 cycle). The skips test AC and L *before*
 * the instruction's other parts (cla, cll, cma, rotate) act. ---- */

static inline int sma(void) { return (AC & SIGN) != 0; }         /* skip on minus AC */
static inline int spa(void) { return (AC & SIGN) == 0; }         /* skip on positive AC */
static inline int sza(void) { return AC == 0; }                  /* skip on zero AC */
static inline int sna(void) { return AC != 0; }                  /* skip on non-zero AC */
static inline int szl(void) { return L == 0; }                   /* skip on zero link */
static inline int snl(void) { return L != 0; }                   /* skip on non-zero link */

static inline void cla(void) { AC = 0; }                         /* clear AC */
static inline void cll(void) { L = 0; }                          /* clear link */
static inline void stl(void) { L = 1; }                          /* set link */
static inline void cma(void) { AC ^= DMASK; }                    /* complement AC */
static inline void ral(void)                                     /* rotate L,AC left */
{
    int out = (AC >> 17) & 1;
    AC = ((AC << 1) | (word)L) & DMASK;
    L = out;
}
static inline void rar(void)                                     /* rotate L,AC right */
{
    int out = AC & 1;
    AC = (AC >> 1) | ((word)L << 17);
    L = out;
}
static inline void rcl(void) { L = 0; ral(); }                   /* clear link, rotate left */
static inline void rcr(void) { L = 0; rar(); }                   /* clear link, rotate right */
static inline void glk(void) { AC = 0; ral(); }                  /* get link: AC = L, L = 0 */
static inline void op(void) { cycles += 1; }                     /* the cycle of one operate */

/* ---- EAE instructions, with their standard DEC encodings ---- */

static inline void mul(word m)   { eae(0653122, m); }   /* AC,MQ = AC * m (unsigned) */
static inline void div_(word m)  { eae(0640323, m); }   /* AC,MQ / m: MQ = quotient, AC = remainder */
static inline void frdiv(word m) { eae(0650323, m); }   /* AC,0 / m (fraction divide) */
static inline void idiv(word m)  { eae(0653323, m); }   /* 0,AC / m (integer divide) */
static inline void lmq(void)     { eae(0652000, 0); }   /* MQ = AC */
static inline void lacq(void)    { eae(0641002, 0); }   /* AC = MQ */
static inline void lacs(void)    { eae(0641001, 0); }   /* AC = SC */
static inline void clq(void)     { eae(0650000, 0); }   /* MQ = 0 */
static inline void ecla(void)    { eae(0641000, 0); }   /* AC = 0 (EAE form) */
static inline void norm(int n)   { eae(0640444 | (word)n, 0); }  /* normalize AC,MQ */
static inline void lrs(int n)    { eae(0640500 | (word)n, 0); }  /* long right shift AC,MQ */
static inline void lls(int n)    { eae(0640600 | (word)n, 0); }  /* long left shift AC,MQ */
static inline void als(int n)    { eae(0640700 | (word)n, 0); }  /* AC left shift */
static inline void lrss(int n)   { eae(0660500 | (word)n, 0); }  /* the same, signed: */
static inline void llss(int n)   { eae(0660600 | (word)n, 0); }  /*   they first copy the sign */
static inline void alss(int n)   { eae(0660700 | (word)n, 0); }  /*   of AC into the link */

#endif
