/*
 * pixels.c - the Graphic-II screen drawn as a picture for terminals that
 * show pictures, in the look of the web version: thin gray lines on black.
 *
 * Two ways to send it:
 *   Sixel   - the DEC graphics of the VT240/VT340 terminals, kept alive by
 *             xterm, iTerm2, WezTerm, foot, Konsole and Windows Terminal;
 *   kitty   - the kitty graphics protocol (kitty, Ghostty, WezTerm): the
 *             picture as RGB bytes, compressed with zlib, in base64.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "st.h"
#include "g2.h"
#include "front.h"
#include "pixels.h"

/* ---- bytes for the terminal ---- */

void buf_put(struct buf *o, const void *p, size_t n)
{
    if (o->n + n > o->cap) {
        size_t cap = o->cap ? o->cap : 1 << 16;
        char *b;
        while (cap < o->n + n) cap *= 2;
        b = realloc(o->b, cap);
        if (!b) {
            fputs("space travel: out of memory\n", stderr);
            exit(1);
        }
        o->b = b;
        o->cap = cap;
    }
    memcpy(o->b + o->n, p, n);
    o->n += n;
}

void buf_str(struct buf *o, const char *s)
{
    buf_put(o, s, strlen(s));
}

void buf_fmt(struct buf *o, const char *fmt, ...)
{
    char tmp[256];
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof tmp) n = (int)sizeof tmp - 1;
    buf_put(o, tmp, (size_t)n);
}

/* ---- the picture ---- */

static int side;
static unsigned char *pix;        /* 0 = black, 1..4 = intensity 0..3 */
static unsigned char *shown;      /* the picture last sent, to skip repeats */
static double pscale, lw;

void px_size(int s)
{
    side = s;
    free(pix);
    free(shown);
    pix = calloc((size_t)s * s, 1);
    shown = calloc((size_t)s * s, 1);
    if (!pix || !shown) {
        fputs("space travel: out of memory\n", stderr);
        exit(1);
    }
    pscale = s / 1024.0;
    lw = G2_LINE * pscale;
    if (lw < 1) lw = 1;
}

static int ifloor(double v)
{
    int i = (int)v;
    return v < i ? i - 1 : i;
}

/* light the pixels whose centers are in the square of half side h around
 * (cx, cy); at least the pixel under the center */
static void square(double cx, double cy, double h, int v)
{
    int x0 = -ifloor(-(cx - h - 0.5)), x1 = -ifloor(-(cx + h - 0.5)) - 1;
    int y0 = -ifloor(-(cy - h - 0.5)), y1 = -ifloor(-(cy + h - 0.5)) - 1;
    int x, y;

    if (x0 > x1) x0 = x1 = ifloor(cx);
    if (y0 > y1) y0 = y1 = ifloor(cy);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= side) x1 = side - 1;
    if (y1 >= side) y1 = side - 1;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            unsigned char *p = &pix[y * side + x];
            if (*p < v) *p = (unsigned char)v;
        }
}

static double sx(int x) { return (x + 0.5) * pscale; }
static double sy(int y) { return (1023.5 - y) * pscale; }

static void on_line(void *ctx, int x0, int y0, int x1, int y1, int intensity)
{
    double ax = sx(x0), ay = sy(y0), bx = sx(x1), by = sy(y1);
    double dx = bx - ax, dy = by - ay;
    double len = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int steps = (int)(len * 2) + 1, i;

    (void)ctx;
    for (i = 0; i <= steps; i++)      /* square pen, square caps, as the web canvas */
        square(ax + dx * i / steps, ay + dy * i / steps, lw / 2, intensity + 1);
}

static void on_point(void *ctx, int x, int y, int intensity)
{
    (void)ctx;
    square(sx(x), sy(y), lw, intensity + 1);
}

int px_render(int blink_on, int force)
{
    struct g2_out out;

    memset(pix, 0, (size_t)side * side);
    out.line = on_line;
    out.point = on_point;
    out.ctx = 0;
    out.blink_on = blink_on;
    g2_run(displist, dsplen, &out);
    if (!force && !memcmp(pix, shown, (size_t)side * side)) return 0;
    memcpy(shown, pix, (size_t)side * side);
    return 1;
}

/* black and the four grays of g2_gray[] */
static int level_gray(int v)
{
    return v ? g2_gray[v - 1] : 0;
}

/* ---- Sixel ---- */

static void sixel_run(struct buf *o, int ch, int n)
{
    char c = (char)ch;
    if (n > 3) buf_fmt(o, "!%d%c", n, ch);
    else while (n--) buf_put(o, &c, 1);
}

void px_sixel(struct buf *o)
{
    int y, x, c, r;

    /* P1 9: square pixels; P2 1: we paint every pixel, black too */
    buf_fmt(o, "\033P9;1;0q\"1;1;%d;%d", side, side);
    for (c = 0; c < 5; c++) {
        int p = (level_gray(c) * 100 + 127) / 255;
        buf_fmt(o, "#%d;2;%d;%d;%d", c, p, p, p);
    }
    for (y = 0; y < side; y += 6) {
        int rows = side - y < 6 ? side - y : 6;
        for (c = 0; c < 5; c++) {
            int last = -1, run = 0, any = 0, blank = 0;
            for (x = 0; x < side; x++) {
                int bits = 0;
                for (r = 0; r < rows; r++)
                    if (pix[(y + r) * side + x] == c) bits |= 1 << r;
                if (!bits) {               /* keep blanks, write them only before a mark */
                    blank++;
                    continue;
                }
                if (!any) {
                    buf_fmt(o, "#%d", c);
                    any = 1;
                }
                if (blank) {
                    if (run) sixel_run(o, last, run);
                    run = 0;
                    last = -1;
                    sixel_run(o, '?', blank);
                    blank = 0;
                }
                if (63 + bits == last) run++;
                else {
                    if (run) sixel_run(o, last, run);
                    last = 63 + bits;
                    run = 1;
                }
            }
            if (run) sixel_run(o, last, run);
            if (any) buf_str(o, "$");       /* back to the left for the next color */
        }
        if (y + 6 < side) buf_str(o, "-"); /* down to the next band of six rows */
    }
    buf_str(o, "\033\\");
}

/* ---- kitty: RGB in zlib, in base64 ---- */

struct bits {
    struct buf *o;
    unsigned long acc;
    int n;
};

static void put_bits(struct bits *b, unsigned v, int n)
{
    b->acc |= (unsigned long)v << b->n;
    b->n += n;
    while (b->n >= 8) {
        unsigned char c = (unsigned char)(b->acc & 0xFF);
        buf_put(b->o, &c, 1);
        b->acc >>= 8;
        b->n -= 8;
    }
}

/* Huffman codes go most significant bit first */
static void put_code(struct bits *b, unsigned code, int len)
{
    unsigned r = 0;
    int i;
    for (i = 0; i < len; i++) r |= ((code >> i) & 1) << (len - 1 - i);
    put_bits(b, r, len);
}

/* the fixed Huffman code of deflate (RFC 1951, 3.2.6) */
static void put_symbol(struct bits *b, int v)
{
    if (v < 144) put_code(b, 0x30 + v, 8);
    else if (v < 256) put_code(b, 0x190 + v - 144, 9);
    else if (v < 280) put_code(b, v - 256, 7);
    else put_code(b, 0xC0 + v - 280, 8);
}

/* repeat the previous byte n times (3..258): a match at distance 1 */
static void put_repeat(struct bits *b, int n)
{
    static const int base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                  35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const int extra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                                   3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    int i = 28;
    while (base[i] > n) i--;
    put_symbol(b, 257 + i);
    if (extra[i]) put_bits(b, (unsigned)(n - base[i]), extra[i]);
    put_code(b, 0, 5);                     /* distance code 0: distance 1 */
}

/* zlib stream of one fixed-Huffman block; the picture is all grays and
 * black, so runs of equal bytes are all it needs */
static void zlib(struct buf *o, const unsigned char *d, size_t n)
{
    struct bits b = { 0, 0, 0 };
    unsigned long s1 = 1, s2 = 0;
    unsigned char tail[4];
    size_t i = 0, k;

    b.o = o;
    buf_put(o, "\x78\x01", 2);
    put_bits(&b, 1, 1);                    /* last block */
    put_bits(&b, 1, 2);                    /* fixed Huffman codes */
    while (i < n) {
        int run = 0;
        put_symbol(&b, d[i]);
        while (i + 1 + run < n && d[i + 1 + run] == d[i] && run < 258) run++;
        i++;
        if (run >= 3) {
            put_repeat(&b, run);
            i += (size_t)run;
        }
    }
    put_symbol(&b, 256);                   /* end of block */
    if (b.n) put_bits(&b, 0, 8 - b.n);
    for (k = 0; k < n; k++) {             /* Adler-32 */
        s1 = (s1 + d[k]) % 65521;
        s2 = (s2 + s1) % 65521;
    }
    tail[0] = (unsigned char)(s2 >> 8);
    tail[1] = (unsigned char)s2;
    tail[2] = (unsigned char)(s1 >> 8);
    tail[3] = (unsigned char)s1;
    buf_put(o, tail, 4);
}

static void base64(struct buf *o, const unsigned char *d, size_t n)
{
    static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i;
    char q[4];

    for (i = 0; i + 2 < n; i += 3) {
        unsigned long v = (unsigned long)d[i] << 16 | (unsigned long)d[i + 1] << 8 | d[i + 2];
        q[0] = t[v >> 18 & 63]; q[1] = t[v >> 12 & 63]; q[2] = t[v >> 6 & 63]; q[3] = t[v & 63];
        buf_put(o, q, 4);
    }
    if (i < n) {
        unsigned long v = (unsigned long)d[i] << 16 | (i + 1 < n ? (unsigned long)d[i + 1] << 8 : 0);
        q[0] = t[v >> 18 & 63]; q[1] = t[v >> 12 & 63];
        q[2] = i + 1 < n ? t[v >> 6 & 63] : '=';
        q[3] = '=';
        buf_put(o, q, 4);
    }
}

void px_kitty(struct buf *o, int id, int cols, int rows)
{
    static struct buf rgb, z, b64;
    size_t i, at;

    rgb.n = z.n = b64.n = 0;
    for (i = 0; i < (size_t)side * side; i++) {
        unsigned char g = (unsigned char)level_gray(pix[i]), c[3];
        c[0] = c[1] = c[2] = g;
        buf_put(&rgb, c, 3);
    }
    zlib(&z, (unsigned char *)rgb.b, rgb.n);
    base64(&b64, (unsigned char *)z.b, z.n);
    /* a=T: send and show at the cursor, over cols x rows cells; C=1: leave
       the cursor where it is; q=2: no replies */
    for (at = 0; at < b64.n; at += 4096) {
        size_t len = b64.n - at < 4096 ? b64.n - at : 4096;
        int more = at + len < b64.n;
        if (at == 0)
            buf_fmt(o, "\033_Ga=T,f=24,o=z,s=%d,v=%d,i=%d,c=%d,r=%d,C=1,q=2,m=%d;",
                    side, side, id, cols, rows, more);
        else
            buf_fmt(o, "\033_Gm=%d;", more);
        buf_put(o, b64.b + at, len);
        buf_str(o, "\033\\");
    }
}
