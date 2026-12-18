/*
 * term.c - play Space Travel in a terminal.
 *
 * The screen is drawn with Braille characters (each one is a block of
 * 2 x 4 dots), so it works in any modern terminal, also over SSH.
 * The game runs at the speed of the PDP-7, from its own instruction count.
 *
 * Keys:  left / right (or a / d)   turn          (pushbuttons 5, 4)
 *        up / down (or w / s)      thrust        (pushbuttons 3, 2)
 *        + / - (or z / x)          zoom in / out (pushbuttons 7, 6)
 *        n                         new game      (pushbutton 1)
 *        f                         speed 1x, 2x, 4x, 8x
 *        q                         quit          (pushbutton 0)
 *        0 to 7                    the pushbuttons themselves
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define _DEFAULT_SOURCE      /* SIGWINCH and nanosleep on Linux */
#define _DARWIN_C_SOURCE     /* and on macOS */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "st.h"
#include "g2.h"

/* One PDP-7 memory cycle was 1.75 microseconds. The port counts slightly
 * fewer cycles than the original executes (about 10%), so each counted
 * cycle stands for a little more. */
#define US_PER_CYCLE (1.75 * 1.10)

/* The playing field of the display list: x 127..895, y 250..1023. */
#define FIELD_X0 120
#define FIELD_Y0 245
#define FIELD_SIDE 910

#define HOLD_MS 260               /* a key press holds its button this long */

static struct termios saved;
static int cols = 80, rows = 24;
static volatile sig_atomic_t resized = 1;

static int dotw, doth, offx;      /* dot grid size and its left margin in cells */
static unsigned char *dots;       /* intensity + 1 of each dot, 0 = dark */

static void restore(void)
{
    tcsetattr(0, TCSAFLUSH, &saved);
    fputs("\033[0m\033[?25h\033[?1049l", stdout);
    fflush(stdout);
}

static void on_signal(int sig)
{
    if (sig == SIGWINCH) {
        resized = 1;
        return;
    }
    restore();
    _exit(1);
}

void fop_fault(const char *what)
{
    restore();
    fprintf(stderr, "space travel stopped: %s (the PDP-7 program would dump core here)\n", what);
    exit(1);
}

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static void layout(void)
{
    struct winsize ws;
    int side;

    if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        cols = ws.ws_col;
        rows = ws.ws_row;
    }
    /* keep two lines for the texts; dots are 2 per column, 4 per row */
    side = cols * 2;
    if ((rows - 2) * 4 < side) side = (rows - 2) * 4;
    if (side < 16) side = 16;
    dotw = doth = side;
    offx = (cols - side / 2) / 2;
    if (offx < 0) offx = 0;
    free(dots);
    dots = calloc((size_t)dotw * doth, 1);
    fputs("\033[48;5;16m\033[2J", stdout);   /* black, also around the picture */
}

static void dot(int x, int y, int intensity)
{
    int dx = (x - FIELD_X0) * dotw / FIELD_SIDE;
    int dy = (FIELD_Y0 + FIELD_SIDE - 1 - y) * doth / FIELD_SIDE;
    unsigned char *p;

    if (dx < 0 || dx >= dotw || dy < 0 || dy >= doth) return;
    p = &dots[dy * dotw + dx];
    if (*p < intensity + 1) *p = (unsigned char)(intensity + 1);
}

static void on_point(void *ctx, int x, int y, int intensity)
{
    (void)ctx;
    if (y >= FIELD_Y0) dot(x, y, intensity);
}

static void on_line(void *ctx, int x0, int y0, int x1, int y1, int intensity)
{
    /* step in dot units so that every dot of the line is lit */
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
    int steps = n * dotw / FIELD_SIDE + 1, i;

    (void)ctx;
    for (i = 0; i <= steps; i++) {
        int x = x0 + (x1 - x0) * i / steps, y = y0 + (y1 - y0) * i / steps;
        if (y >= FIELD_Y0) dot(x, y, intensity);
    }
}

/* the texts of the display list, read back as characters */
static void text_at(int at, int n, char *out)
{
    int i, k = 0;
    for (i = 0; i < n; i++) {
        word w = displist[at + i];
        int a = (w >> 7) & 0177, b = w & 0177;
        if (w >> 14) break;
        if (a >= 040) out[k++] = (char)a;
        if (b >= 040) out[k++] = (char)b;
    }
    out[k] = 0;
}

static void draw(int speed, int blink_on)
{
    static const int bit[4][2] = { { 0x01, 0x08 }, { 0x02, 0x10 }, { 0x04, 0x20 }, { 0x40, 0x80 } };
    /* gray lines on black, like the display (whatever the terminal's own colors) */
    static const char *shade[5] = { "", "\033[38;5;244m", "\033[38;5;248m", "\033[38;5;252m", "\033[38;5;255m" };
    struct g2_out out = { on_line, on_point, 0, 0 };
    char name[32], sc[8], cl[8], *buf, *p;
    int r, c, last = -1;

    out.blink_on = blink_on;
    memset(dots, 0, (size_t)dotw * doth);
    g2_run(displist, dsplen, &out);

    buf = malloc((size_t)(rows + 2) * (cols * 24 + 32) + 512);
    p = buf;
    p += sprintf(p, "\033[48;5;16m\033[H");
    for (r = 0; r < doth / 4; r++) {
        p += sprintf(p, "\033[%d;%dH", r + 1, offx + 1);
        for (c = 0; c < dotw / 2; c++) {
            int code = 0, hi = 0, yy, xx;
            for (yy = 0; yy < 4; yy++)
                for (xx = 0; xx < 2; xx++) {
                    int v = dots[(r * 4 + yy) * dotw + c * 2 + xx];
                    if (v) { code |= bit[yy][xx]; if (v > hi) hi = v; }
                }
            if (!code) { *p++ = ' '; continue; }
            if (hi != last) { p += sprintf(p, "%s", shade[hi]); last = hi; }
            code += 0x2800;              /* Braille block, as UTF-8 */
            *p++ = (char)(0xE0 | (code >> 12));
            *p++ = (char)(0x80 | ((code >> 6) & 0x3F));
            *p++ = (char)(0x80 | (code & 0x3F));
        }
    }
    text_at(NAMEDSP, 10, name);
    text_at(DSSCA, 3, sc);
    text_at(DISPCL, 1, cl);
    p += sprintf(p, "\033[%d;%dH\033[K\033[38;5;250m%-12s %s   %s",
                 doth / 4 + 1, offx + 1, name, sc, blink_on ? cl : "  ");
    p += sprintf(p, "\033[%d;1H\033[K\033[38;5;240m arrows turn/thrust   +/- zoom   n new game"
                 "   f speed %dx   q quit   (a bigger window draws finer)", doth / 4 + 2, speed);
    fwrite(buf, 1, (size_t)(p - buf), stdout);
    fflush(stdout);
    free(buf);
}

/* buttons held by keys: the time each one is released */
static double held_until[8];
static int edge_pending[8];

static void press(int b, double t)
{
    if (b == 0 || b == 1 || b == 6 || b == 7)
        edge_pending[b] = 1;              /* these act once per press */
    else
        held_until[b] = t + HOLD_MS;
}

/* returns -1 to quit, or 1 when the speed key was pressed */
static int read_keys(double t)
{
    unsigned char k[64];
    ssize_t n = read(0, k, sizeof k);
    int i, speed = 0;

    for (i = 0; i < n; i++) {
        if (k[i] == 033 && i + 2 < n && k[i + 1] == '[') {
            switch (k[i + 2]) {
            case 'A': press(3, t); break;   /* up: the ship moves up the screen */
            case 'B': press(2, t); break;
            case 'C': press(4, t); break;   /* right: the view turns right */
            case 'D': press(5, t); break;
            }
            i += 2;
            continue;
        }
        switch (k[i]) {
        case 'w': case 'W': press(3, t); break;
        case 's': case 'S': press(2, t); break;
        case 'a': case 'A': press(5, t); break;
        case 'd': case 'D': press(4, t); break;
        case '+': case '=': case 'z': case 'Z': press(7, t); break;
        case '-': case '_': case 'x': case 'X': press(6, t); break;
        case 'n': case 'N': press(1, t); break;
        case 'f': case 'F': speed = 1; break;
        case 'q': case 'Q': case 3: return -1;
        default:
            if (k[i] >= '0' && k[i] <= '7') press(k[i] - '0', t);
        }
    }
    return speed;
}

int main(void)
{
    struct termios raw;
    double next, t;
    int speed = 1;

    if (!isatty(0) || !isatty(1)) {
        fprintf(stderr, "space travel needs a terminal\n");
        return 1;
    }
    tcgetattr(0, &saved);
    raw = saved;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG);
    raw.c_iflag &= ~(tcflag_t)(IXON | ICRNL);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(0, TCSAFLUSH, &raw);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGWINCH, on_signal);
    fputs("\033[?1049h\033[?25l", stdout);

    st_start();
    next = now_ms();
    for (;;) {
        unsigned long c0;
        int b, r;

        t = now_ms();
        r = read_keys(t);
        if (r < 0) break;
        if (r > 0) speed = speed == 8 ? 1 : speed * 2;
        pbs = 0;
        for (b = 0; b < 8; b++)
            if (held_until[b] > t || edge_pending[b]) {
                pbs |= PB(b);
                edge_pending[b] = 0;
            }
        c0 = cycles;
        if (!st_frame()) break;
        if (resized) { resized = 0; layout(); }
        draw(speed, (int)(t / 400) & 1);
        next += (double)(cycles - c0) * US_PER_CYCLE / 1000.0 / speed;
        t = now_ms();
        if (next < t - 500) next = t;     /* do not try to catch up after a pause */
        while ((t = now_ms()) < next) {
            struct timespec d;
            double left = next - t;
            if (left > 15) left = 15;     /* stay responsive to keys */
            d.tv_sec = 0;
            d.tv_nsec = (long)(left * 1e6);
            nanosleep(&d, 0);
            r = read_keys(t);
            if (r < 0) goto done;
            if (r > 0) speed = speed == 8 ? 1 : speed * 2;
        }
    }
done:
    restore();
    return 0;
}
