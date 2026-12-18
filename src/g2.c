/*
 * g2.c - interpreter for Graphic-II (DEC Type 340) display lists.
 *
 * The instruction formats follow DEC's Type 340 manuals (H-340, and the
 * DECUS 7-13 programming manual). Space Travel uses: parameter words
 * (scale, intensity, blink), set x / set y, long vectors, short vectors,
 * incremental points (the planet's center mark), characters, and the halt.
 *
 * The 340's character generator is not reproduced; characters are drawn
 * with a stroke font in its style.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "g2.h"

struct beam {
    int x, y;              /* position, 0..1023 */
    int scale;             /* 1, 2, 4 or 8 */
    int intensity;         /* 0..3 */
    int blink;             /* items blink while set */
    int xhold, yhold;      /* long vector parts */
    const struct g2_out *out;
};

static int clamp(int v)
{
    return v < 0 ? 0 : v > 1023 ? 1023 : v;
}

static int shown(const struct beam *b)
{
    return !b->blink || b->out->blink_on;
}

static void point(struct beam *b)
{
    if (shown(b) && b->out->point)
        b->out->point(b->out->ctx, b->x, b->y, b->intensity);
}

/* a vector of (dx, dy) units, each with its own sign bit */
static void vector(struct beam *b, int visible, int sy, int dy, int sx, int dx)
{
    int x1 = clamp(b->x + (sx ? -dx : dx) * b->scale);
    int y1 = clamp(b->y + (sy ? -dy : dy) * b->scale);

    if (visible && shown(b) && b->out->line)
        b->out->line(b->out->ctx, b->x, b->y, x1, y1, b->intensity);
    b->x = x1;
    b->y = y1;
}

/* incremental mode: up to 8 steps of one unit in one of 8 directions */
static void incremental(struct beam *b, int byte)
{
    static const int xtab[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
    static const int ytab[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };
    int n = (byte >> 4) & 7, i;

    for (i = 0; i <= n; i++) {
        if (byte & 010)
            point(b);
        b->x = clamp(b->x + xtab[byte & 7] * b->scale);
        b->y = clamp(b->y + ytab[byte & 7] * b->scale);
    }
}

/*
 * Characters. The 340 drew them with its character generator, as short
 * strokes in eight directions, which gives them cut corners. This is a
 * stroke font in that style (our own drawing, not the 340's patterns).
 * Units: x 0..8, y 0..15, the baseline at y 3; the advance is 13, as the
 * 340's backspace. A stroke of one point is a dot.
 */
#define P(x, y) { x, y }
#define END { -1, -1 }
#define BREAK { -2, -2 }

struct glyph { char c; signed char pts[24][2]; };

static const struct glyph font[] = {
    { 'a', { P(1,10), P(6,10), P(8,8), P(8,3), BREAK, P(8,7), P(2,7), P(0,5), P(2,3), P(6,3), P(8,5), END } },
    { 'b', { P(0,15), P(0,3), BREAK, P(0,8), P(2,10), P(6,10), P(8,8), P(8,5), P(6,3), P(0,3), END } },
    { 'c', { P(8,8), P(6,10), P(2,10), P(0,8), P(0,5), P(2,3), P(6,3), P(8,5), END } },
    { 'd', { P(8,15), P(8,3), BREAK, P(8,8), P(6,10), P(2,10), P(0,8), P(0,5), P(2,3), P(8,3), END } },
    { 'e', { P(0,7), P(8,7), P(8,8), P(6,10), P(2,10), P(0,8), P(0,5), P(2,3), P(7,3), END } },
    { 'f', { P(7,15), P(5,15), P(3,13), P(3,3), BREAK, P(0,10), P(6,10), END } },
    { 'g', { P(8,10), P(8,2), P(6,0), P(1,0), BREAK, P(8,8), P(6,10), P(2,10), P(0,8), P(0,6), P(2,4), P(8,4), END } },
    { 'h', { P(0,15), P(0,3), BREAK, P(0,8), P(2,10), P(6,10), P(8,8), P(8,3), END } },
    { 'i', { P(4,10), P(4,3), BREAK, P(4,13), END } },
    { 'j', { P(5,10), P(5,2), P(3,0), P(1,0), BREAK, P(5,13), END } },
    { 'k', { P(0,15), P(0,3), BREAK, P(7,10), P(1,5), BREAK, P(3,7), P(8,3), END } },
    { 'l', { P(2,15), P(4,15), P(4,3), END } },
    { 'm', { P(0,10), P(0,3), BREAK, P(0,8), P(1,10), P(3,10), P(4,8), P(4,3), BREAK,
             P(4,8), P(5,10), P(7,10), P(8,8), P(8,3), END } },
    { 'n', { P(0,10), P(0,3), BREAK, P(0,8), P(2,10), P(6,10), P(8,8), P(8,3), END } },
    { 'o', { P(2,3), P(6,3), P(8,5), P(8,8), P(6,10), P(2,10), P(0,8), P(0,5), P(2,3), END } },
    { 'p', { P(0,10), P(0,0), BREAK, P(0,8), P(2,10), P(6,10), P(8,8), P(8,5), P(6,3), P(0,3), END } },
    { 'q', { P(8,10), P(8,0), BREAK, P(8,8), P(6,10), P(2,10), P(0,8), P(0,5), P(2,3), P(8,3), END } },
    { 'r', { P(0,10), P(0,3), BREAK, P(0,7), P(3,10), P(6,10), P(8,8), END } },
    { 's', { P(8,9), P(7,10), P(1,10), P(0,9), P(0,8), P(1,7), P(7,6), P(8,5), P(8,4), P(7,3), P(1,3), P(0,4), END } },
    { 't', { P(3,14), P(3,5), P(5,3), P(7,3), BREAK, P(0,10), P(7,10), END } },
    { 'u', { P(0,10), P(0,5), P(2,3), P(6,3), P(8,5), BREAK, P(8,10), P(8,3), END } },
    { 'v', { P(0,10), P(4,3), P(8,10), END } },
    { 'w', { P(0,10), P(2,3), P(4,8), P(6,3), P(8,10), END } },
    { 'x', { P(0,10), P(8,3), BREAK, P(0,3), P(8,10), END } },
    { 'y', { P(0,10), P(4,4), BREAK, P(8,10), P(2,0), END } },
    { 'z', { P(0,10), P(8,10), P(0,3), P(8,3), END } },
    { '0', { P(2,3), P(6,3), P(8,5), P(8,13), P(6,15), P(2,15), P(0,13), P(0,5), P(2,3), END } },
    { '1', { P(2,13), P(4,15), P(4,3), BREAK, P(2,3), P(6,3), END } },
    { '2', { P(0,13), P(2,15), P(6,15), P(8,13), P(8,11), P(0,3), P(8,3), END } },
    { '3', { P(0,13), P(2,15), P(6,15), P(8,13), P(8,11), P(6,9), P(3,9), BREAK,
             P(6,9), P(8,7), P(8,5), P(6,3), P(2,3), P(0,5), END } },
    { '4', { P(6,3), P(6,15), P(0,7), P(8,7), END } },
    { '5', { P(8,15), P(0,15), P(0,10), P(6,10), P(8,8), P(8,5), P(6,3), P(2,3), P(0,5), END } },
    { '6', { P(7,15), P(3,15), P(0,12), P(0,5), P(2,3), P(6,3), P(8,5), P(8,8), P(6,10), P(0,10), END } },
    { '7', { P(0,15), P(8,15), P(8,13), P(3,3), END } },
    { '8', { P(2,9), P(0,11), P(0,13), P(2,15), P(6,15), P(8,13), P(8,11), P(6,9), P(2,9), P(0,7),
             P(0,5), P(2,3), P(6,3), P(8,5), P(8,7), P(6,9), END } },
    { '9', { P(8,8), P(2,8), P(0,10), P(0,13), P(2,15), P(6,15), P(8,13), P(8,6), P(5,3), P(1,3), END } },
    { '+', { P(4,6), P(4,12), BREAK, P(1,9), P(7,9), END } },
    { '-', { P(1,9), P(7,9), END } },
    { 'C', { P(8,13), P(6,15), P(2,15), P(0,13), P(0,5), P(2,3), P(6,3), P(8,5), END } },
    { 'L', { P(0,15), P(0,3), P(8,3), END } },
};

#define CHAR_STEP 13       /* advance per character, as the 340's backspace */

static void stroke(struct beam *b, const signed char (*p)[2], int n)
{
    int k;

    if (!shown(b)) return;
    if (n == 1 && b->out->point) {
        b->out->point(b->out->ctx, clamp(b->x + p[0][0] * b->scale), clamp(b->y + p[0][1] * b->scale),
                      b->intensity);
        return;
    }
    for (k = 1; k < n && b->out->line; k++)
        b->out->line(b->out->ctx,
                     clamp(b->x + p[k - 1][0] * b->scale), clamp(b->y + p[k - 1][1] * b->scale),
                     clamp(b->x + p[k][0] * b->scale), clamp(b->y + p[k][1] * b->scale),
                     b->intensity);
}

static void character(struct beam *b, int c)
{
    unsigned i;
    int k, s;

    if (c == 010) {                       /* backspace */
        b->x = clamp(b->x - CHAR_STEP * b->scale);
        return;
    }
    if (c == 012) {                       /* new line */
        b->x = 0;
        b->y = clamp(b->y - 32 * b->scale);
        return;
    }
    if (c < 040 || c > 0176)              /* not a printing character */
        return;
    for (i = 0; i < sizeof font / sizeof font[0]; i++) {
        if (font[i].c != c)
            continue;
        for (s = k = 0; ; k++) {
            if (font[i].pts[k][0] < 0) {  /* end of a stroke */
                stroke(b, &font[i].pts[s], k - s);
                if (font[i].pts[k][0] == -1) break;
                s = k + 1;
            }
        }
        break;
    }
    b->x = clamp(b->x + CHAR_STEP * b->scale);
}

void g2_run(const word *list, int n, const struct g2_out *out)
{
    struct beam b = { 0, 0, 1, 3, 0, 0, 0, 0 };
    int i;

    b.out = out;
    for (i = 0; i < n; i++) {
        word w = list[i] & DMASK;
        int dx, dy;

        switch (w >> 14) {
        case 000:                         /* two characters */
            character(&b, (w >> 7) & 0177);
            character(&b, w & 0177);
            break;
        case 001:                         /* parameters */
            if (w & 0020000) b.blink = (w >> 12) & 1;
            if (w & 040) b.scale = 1 << ((w & 030) >> 3);
            if (w & 4) b.intensity = w & 3;
            break;
        case 002:                         /* long vector, x or y part */
            if (w & 04000) b.yhold = w & 03777;
            else b.xhold = w & 03777;
            switch ((w >> 12) & 3) {
            case 1:
            case 2:
                vector(&b, ((w >> 12) & 3) == 2, b.yhold & 02000, b.yhold & 01777,
                       b.xhold & 02000, b.xhold & 01777);
                b.xhold = b.yhold = 0;
                break;
            case 3:
                b.x = clamp(b.x + ((b.xhold & 02000) ? -(b.xhold & 01777) : (b.xhold & 01777)));
                b.y = clamp(b.y + ((b.yhold & 02000) ? -(b.yhold & 01777) : (b.yhold & 01777)));
                point(&b);
                b.xhold = b.yhold = 0;
                break;
            }
            break;
        case 003:                         /* set x or set y */
            if (w & 04000) b.y = w & 01777;
            else b.x = w & 01777;
            break;
        case 004:                         /* short vector: 5 bits and a sign each */
            dx = (w >> 6) & 077;
            dy = w & 077;
            switch ((w >> 12) & 3) {
            case 1:
            case 2:
                vector(&b, ((w >> 12) & 3) == 2, dy & 040, dy & 037, dx & 040, dx & 037);
                break;
            case 3:
                b.x = clamp(b.x + ((dx & 040) ? -(dx & 037) : (dx & 037)));
                b.y = clamp(b.y + ((dy & 040) ? -(dy & 037) : (dy & 037)));
                point(&b);
                break;
            }
            break;
        case 005:                         /* two incremental bytes */
            incremental(&b, (w >> 7) & 0177);
            incremental(&b, w & 0177);
            break;
        case 006:                         /* slave group, not used */
            break;
        default:                          /* 010-017: halt */
            return;
        }
    }
}
