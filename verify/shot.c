/*
 * shot - run the game for some frames with a button script and save the
 * screen as a PGM image (a quick check of the display code).
 * Usage: shot frames buttons.txt out.pgm
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/st.h"
#include "../src/g2.h"

static unsigned char img[1024][1024];

void fop_fault(const char *what) { fprintf(stderr, "fault %s\n", what); exit(1); }

static void plot(int x, int y, int i)
{
    int v = 90 + 55 * i;
    if (x >= 0 && x < 1024 && y >= 0 && y < 1024 && img[1023 - y][x] < v) img[1023 - y][x] = v;
}

static void pt(void *c, int x, int y, int i)
{
    int dx, dy;
    (void)c;
    for (dx = -1; dx <= 1; dx++) for (dy = -1; dy <= 1; dy++) plot(x + dx, y + dy, i);
}

static void ln(void *c, int x0, int y0, int x1, int y1, int i)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    (void)c;
    for (;;) {
        plot(x0, y0, i); plot(x0 + 1, y0, i); plot(x0, y0 + 1, i);
        if (x0 == x1 && y0 == y1) break;
        { int e2 = 2 * e;
          if (e2 >= dy) { e += dy; x0 += sx; }
          if (e2 <= dx) { e += dx; y0 += sy; } }
    }
}

int main(int argc, char **argv)
{
    int frames = atoi(argv[1]), f;
    FILE *bf = fopen(argv[2], "r"), *o;
    char line[64];
    struct g2_out out = { ln, pt, 0, 1 };

    st_start();
    for (f = 1; f < frames; f++) {
        unsigned b = 0;
        if (bf && fgets(line, sizeof line, bf)) sscanf(line, "%o", &b);
        pbs = b;
        if (!st_frame()) break;
    }
    g2_run(displist, dsplen, &out);
    o = fopen(argv[3], "wb");
    fprintf(o, "P5 1024 1024 255\n");
    fwrite(img, 1, sizeof img, o);
    fclose(o);
    return 0;
}
