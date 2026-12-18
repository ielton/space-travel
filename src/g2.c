/*
 * g2.c - interpreter for Graphic-II (DEC Type 340) display lists.
 *
 * The instruction formats follow DEC's Type 340 manuals (H-340, and the
 * DECUS 7-13 programming manual). Space Travel uses: parameter words
 * (scale, intensity, blink), set x / set y, long vectors, short vectors,
 * incremental points (the planet's center mark), characters, and the halt.
 *
 * The 340's character generator is not reproduced; characters are drawn as
 * 5 x 7 dot matrices, like the dot characters of the era.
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

/* 5 x 7 dot characters; row 0 is the top */
struct glyph { char c; const char *rows[7]; };

static const struct glyph font[] = {
    { 'a', { ".....", ".....", ".###.", "....#", ".####", "#...#", ".####" } },
    { 'b', { "#....", "#....", "#.##.", "##..#", "#...#", "#...#", "####." } },
    { 'c', { ".....", ".....", ".###.", "#....", "#....", "#...#", ".###." } },
    { 'd', { "....#", "....#", ".##.#", "#..##", "#...#", "#...#", ".####" } },
    { 'e', { ".....", ".....", ".###.", "#...#", "#####", "#....", ".###." } },
    { 'f', { "..##.", ".#..#", ".#...", "###..", ".#...", ".#...", ".#..." } },
    { 'g', { ".....", ".####", "#...#", "#...#", ".####", "....#", ".###." } },
    { 'h', { "#....", "#....", "#.##.", "##..#", "#...#", "#...#", "#...#" } },
    { 'i', { "..#..", ".....", ".##..", "..#..", "..#..", "..#..", ".###." } },
    { 'j', { "...#.", ".....", "..##.", "...#.", "...#.", "#..#.", ".##.." } },
    { 'k', { "#....", "#....", "#..#.", "#.#..", "##...", "#.#..", "#..#." } },
    { 'l', { ".##..", "..#..", "..#..", "..#..", "..#..", "..#..", ".###." } },
    { 'm', { ".....", ".....", "##.#.", "#.#.#", "#.#.#", "#...#", "#...#" } },
    { 'n', { ".....", ".....", "#.##.", "##..#", "#...#", "#...#", "#...#" } },
    { 'o', { ".....", ".....", ".###.", "#...#", "#...#", "#...#", ".###." } },
    { 'p', { ".....", ".....", "####.", "#...#", "####.", "#....", "#...." } },
    { 'q', { ".....", ".....", ".##.#", "#..##", ".####", "....#", "....#" } },
    { 'r', { ".....", ".....", "#.##.", "##..#", "#....", "#....", "#...." } },
    { 's', { ".....", ".....", ".###.", "#....", ".###.", "....#", "####." } },
    { 't', { ".#...", ".#...", "###..", ".#...", ".#...", ".#..#", "..##." } },
    { 'u', { ".....", ".....", "#...#", "#...#", "#...#", "#..##", ".##.#" } },
    { 'v', { ".....", ".....", "#...#", "#...#", "#...#", ".#.#.", "..#.." } },
    { 'w', { ".....", ".....", "#...#", "#...#", "#.#.#", "#.#.#", ".#.#." } },
    { 'x', { ".....", ".....", "#...#", ".#.#.", "..#..", ".#.#.", "#...#" } },
    { 'y', { ".....", ".....", "#...#", "#...#", ".####", "....#", ".###." } },
    { 'z', { ".....", ".....", "#####", "...#.", "..#..", ".#...", "#####" } },
    { '0', { ".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###." } },
    { '1', { "..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###." } },
    { '2', { ".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####" } },
    { '3', { "#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###." } },
    { '4', { "...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#." } },
    { '5', { "#####", "#....", "####.", "....#", "....#", "#...#", ".###." } },
    { '6', { "..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###." } },
    { '7', { "#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..." } },
    { '8', { ".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###." } },
    { '9', { ".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.." } },
    { '+', { ".....", "..#..", "..#..", "#####", "..#..", "..#..", "....." } },
    { '-', { ".....", ".....", ".....", "#####", ".....", ".....", "....." } },
    { 'C', { ".###.", "#...#", "#....", "#....", "#....", "#...#", ".###." } },
    { 'L', { "#....", "#....", "#....", "#....", "#....", "#....", "#####" } },
};

#define CHAR_STEP 13       /* advance per character, as the 340's backspace */
#define DOT 2              /* distance between dots */

static void character(struct beam *b, int c)
{
    unsigned i;
    int r, k;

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
        for (r = 0; r < 7; r++)
            for (k = 0; k < 5; k++)
                if (font[i].rows[r][k] == '#' && shown(b) && b->out->point)
                    b->out->point(b->out->ctx,
                                  clamp(b->x + k * DOT * b->scale),
                                  clamp(b->y + (6 - r) * DOT * b->scale),
                                  b->intensity);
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
