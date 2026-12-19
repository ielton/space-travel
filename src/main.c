/*
 * main.c - start Space Travel in a window (the Graphic-II screen), or with
 * -t in the terminal.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st.h"
#include "front.h"

const int g2_gray[4] = { 130, 165, 205, 235 };
void (*st_cleanup)(void);
int front_speed = 1;
int front_show_keys = 1;

/* the window's keys; the terminal has its own list in term.c */
const char *const front_panel[] = {
    "PDP-7 PUSHBUTTONS",
    "",
    "0  q        quit",
    "1  1        clear crash",
    "2  \xe2\x86\x93 s      thrust down",
    "3  \xe2\x86\x91 w      thrust up",
    "4  \xe2\x86\x92 d      turn right",
    "5  \xe2\x86\x90 a      turn left",
    "6  - x      zoom out",
    "7  + z      zoom in",
    "",
    "   n        new game",
    "   space    speed",
    "   f        full screen",
    "   ?        hide this",
    0
};

static int held[8], tapped[8];

void front_key(int pb, int down)
{
    if (pb < 0 || pb > 7) return;
    if (pb == 0 || pb == 1 || pb == 6 || pb == 7) {
        if (down) tapped[pb] = 1;
    } else {
        held[pb] = down;
    }
}

word front_buttons(void)
{
    word b = 0;
    int k;

    for (k = 0; k < 8; k++) {
        if (held[k] || tapped[k]) b |= PB(k);
        tapped[k] = 0;
    }
    return b;
}

void front_release_all(void)
{
    memset(held, 0, sizeof held);
}

void front_faster(void)
{
    front_speed = front_speed >= 8 ? 1 : front_speed * 2;
}

/* The PDP-7 program would stop here with a core dump. */
void fop_fault(const char *what)
{
    if (st_cleanup) st_cleanup();
    fprintf(stderr, "space travel stopped: %s (the PDP-7 program would dump core here)\n", what);
    exit(1);
}

#ifdef NO_GFX
int gfx_main(void) { return -1; }
#endif

static void usage(void)
{
    fputs("usage: space-travel [-t [--text | --sixel | --kitty]]\n"
          "  opens the game in a window, as on the PDP-7's Graphic-II screen\n"
          "  -t       play in the terminal instead (also over ssh): pictures when\n"
          "           the terminal shows them (Sixel or kitty graphics), else text\n"
          "  --text   the terminal, in text (Braille dots)\n"
          "  --sixel, --kitty   the terminal, with that kind of pictures\n"
          "keys: arrows turn and thrust, + - zoom, n new game, ? the keys,\n"
          "      space speed (terminal: f), f full screen, q quit\n", stderr);
}

int main(int argc, char **argv)
{
    int i, term = 0, mode = TERM_AUTO, r;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-t")) term = 1;
        else if (!strcmp(argv[i], "--text")) term = 1, mode = TERM_TEXT;
        else if (!strcmp(argv[i], "--sixel")) term = 1, mode = TERM_SIXEL;
        else if (!strcmp(argv[i], "--kitty")) term = 1, mode = TERM_KITTY;
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) { usage(); return 0; }
        else { usage(); return 2; }
    }
    if (!term && (r = gfx_main()) >= 0) return r;
    return term_main(mode);
}
