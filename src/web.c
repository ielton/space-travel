/*
 * web.c - the game as a WebAssembly module, for web/space-travel.js.
 *
 * It is the same C code as the terminal version. JavaScript calls:
 *   web_start()            once (and again after reloading the memory)
 *   web_frame(buttons)     one pass of the game's main loop; returns the
 *                          PDP-7 memory cycles it took, or 0 when the game
 *                          stopped (quit button or a fault)
 *   web_render(blink)      runs the display list; returns the number of
 *                          items in web_items(): x0, y0, x1, y1, intensity
 *                          (a point has x1 = -1)
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "st.h"
#include "g2.h"

#define MAX_ITEMS 8192

static int items[MAX_ITEMS * 5];
static int nitems;
static int stopped;

#ifdef __wasm__
/* the C library is not linked; the compiler may still call these */
void *memset(void *d, int c, unsigned long n)
{
    unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

void *memcpy(void *d, const void *s, unsigned long n)
{
    unsigned char *p = d;
    const unsigned char *q = s;
    while (n--) *p++ = *q++;
    return d;
}
#endif

/* The PDP-7 program would stop with a core dump here. The page reloads
 * the program, as an operator would have. */
void fop_fault(const char *what)
{
    (void)what;
    stopped = 1;
}

static void add(int x0, int y0, int x1, int y1, int intensity)
{
    int *p;
    if (nitems >= MAX_ITEMS) return;
    p = &items[nitems++ * 5];
    p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1; p[4] = intensity;
}

static void on_line(void *ctx, int x0, int y0, int x1, int y1, int intensity)
{
    (void)ctx;
    add(x0, y0, x1, y1, intensity);
}

static void on_point(void *ctx, int x, int y, int intensity)
{
    (void)ctx;
    add(x, y, -1, -1, intensity);
}

void web_start(void)
{
    stopped = 0;
    st_start();
}

unsigned long web_frame(unsigned buttons)
{
    unsigned long c0 = cycles;

    if (stopped) return 0;
    pbs = buttons & DMASK;
    if (!st_frame()) stopped = 1;
    if (stopped) return 0;
    return cycles - c0;
}

int web_render(int blink_on)
{
    struct g2_out out;

    out.line = on_line;
    out.point = on_point;
    out.ctx = 0;
    out.blink_on = blink_on;
    nitems = 0;
    g2_run(displist, dsplen, &out);
    return nitems;
}

int *web_items(void)
{
    return items;
}
