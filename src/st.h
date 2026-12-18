/*
 * st.h - Space Travel (Ken Thompson, 1969), translated from PDP-7 assembly.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef ST_H
#define ST_H

#include "fop.h"

#define NPLAN 32                 /* the sun, 9 planets, 22 moons */

/* Positions in the display list (st7.s). */
#define DISPCL   3               /* "L" (landed) or "CL" (crash landed) */
#define NAMEDSP  7               /* the name of the planet in use, 10 characters */
#define DSSCA    19              /* the zoom, "+00" */
#define DSPL     44              /* the planets, rebuilt on every frame */

/* The 1969 display list ends at the top of the PDP-7's 8K of memory, which
 * leaves 1083 words for the planets. This one has more room; the game
 * reports if a frame needs more than the original had. */
#define DSPL_ROOM_1969 1083
#define DISPLIST_SIZE  4096

/* Addresses of two symbols in the original program. "law dspl-1" puts the
 * instruction word itself, a negative number, into a flag, and the port
 * keeps that exact value. */
#define ADDR_DISPLIST 015631
#define ADDR_DSPL     015705

/* The pushbuttons of the Graphic-II console, bit k = 0400000 >> k:
 *  0 quit, 1 new game, 2 forward thrust, 3 backward thrust,
 *  4 and 5 turn, 6 zoom out, 7 zoom in. */
#define PB(k) (0400000u >> (k))
extern word pbs;                 /* the state of the pushbuttons */

extern word displist[DISPLIST_SIZE];
extern int  dsplen;              /* words in the display list, through the final halt */

/* tables.c */
extern const word *const names[NPLAN];
extern const word points[NPLAN], fppar[NPLAN], ppar[NPLAN];
extern const word prsq[3 * NPLAN], accl[3 * NPLAN];
extern word px[3 * NPLAN], py[3 * NPLAN], pw[3 * NPLAN], pww[3 * NPLAN];
extern const word fardst[3], f2pi[3], pid10[3], thrs[3], f400[3], crash[3];
extern const word fpzero[3], sdphi[3], cdphi[3], fpone[3], ascale[3];
extern word stheta[3], ctheta[3], scale;
extern const word vscale;

/* Game state that the tests compare with the original. */
extern word x[3], y[3], ox[3], oy[3], par, lanflg, goflg, crflg;
extern word sphi[3], cphi[3], maxj, maxa[3], absx[3], absy[3];
extern word shipx[3], shipy[3], horizv[3], rpar[3];

void st_start(void);             /* "start" in st1.s */
int  st_frame(void);             /* one pass of "loop"; 0 after the quit button */
void st_restart(void);           /* load the program again and start: a new game */

#endif
