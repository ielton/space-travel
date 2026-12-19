/*
 * front.h - what the front ends (window and terminal) share: the pace of
 * the PDP-7, the pushbuttons and the look of the display.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef FRONT_H
#define FRONT_H

#include "pdp7.h"

/* One PDP-7 memory cycle took 1.75 microseconds. The C code counts about
 * 10% fewer cycles than the original executes, so each counted cycle
 * stands for a little more. */
#define US_PER_CYCLE (1.75 * 1.10)

/* The display as drawn by the window and the web versions: gray lines on
 * black, four intensities, lines 1.15 pixels wide per 1024 pixels of screen. */
#define G2_LINE 1.15
extern const int g2_gray[4];

/* Pushbutton keys of the window versions. Buttons 0, 1, 6 and 7 act once
 * per press (quit, clear crash, zoom); the others act while held. */
void front_key(int pb, int down);
word front_buttons(void);
void front_release_all(void);

/* game speed: 1, 2, 4 or 8 times the PDP-7 */
extern int front_speed;
void front_faster(void);

/* The pushbuttons and their keys, shown in the black margin beside the
 * screen (never on it; the game itself had no help), and whether they are
 * shown: ? or h toggles. The lines end with a null pointer. */
extern const char *const front_panel[];
#define FRONT_PANEL_W 23          /* the widest line, in characters */
extern int front_show_keys;

/* called before the program stops on a floating-point fault */
extern void (*st_cleanup)(void);

/* how to draw in the terminal */
enum {
    TERM_AUTO,          /* pictures if the terminal shows them, else text */
    TERM_TEXT,          /* Braille characters */
    TERM_SIXEL,
    TERM_KITTY
};
int term_main(int mode);
int gfx_main(void);     /* returns -1 when there is no graphic display */

#endif
