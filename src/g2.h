/*
 * g2.h - the Graphic-II display of Bell Labs' PDP-7, the screen Space
 * Travel was drawn on. It was a DEC Type 340 vector display: it ran its
 * own little program (the display list) from the PDP-7's memory, moving
 * a beam over a 1024 x 1024 grid, drawing points, lines and characters.
 *
 * g2_run() interprets a display list and hands the points and lines to the
 * front end (terminal or web), which draws them however it can.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef G2_H
#define G2_H

#include "pdp7.h"

struct g2_out {
    /* a visible line from (x0,y0) to (x1,y1); y grows upward, 0..1023;
     * intensity 0 (dim) to 3 (bright) */
    void (*line)(void *ctx, int x0, int y0, int x1, int y1, int intensity);
    /* a single point */
    void (*point)(void *ctx, int x, int y, int intensity);
    void *ctx;
    int blink_on;   /* blinking items are shown when this is 1 */
};

/* Run a display list until its halt (or n words). */
void g2_run(const word *list, int n, const struct g2_out *out);

#endif
