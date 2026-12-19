/*
 * term.c - play Space Travel in a terminal.
 *
 * On the PDP-7 the game was drawn on the Graphic-II, a screen of thin
 * lines. Here the terminal is that screen. When it can show pictures, the
 * whole 1024 x 1024 display is drawn as a picture, gray lines on black,
 * as on the web page:
 *   Sixel  - xterm (started with -ti vt340), iTerm2, WezTerm, foot,
 *            Konsole, mlterm, Windows Terminal
 *   kitty  - the kitty graphics protocol: kitty, Ghostty, WezTerm
 * Any other terminal (macOS Terminal, the Linux console over SSH...) gets
 * the text version, drawn with Braille characters of 2 x 4 dots each.
 * The game runs at the speed of the PDP-7, from its own instruction count.
 *
 * Keys:  left / right (or a / d)   turn          (pushbuttons 5, 4)
 *        up / down (or w / s)      thrust        (pushbuttons 3, 2)
 *        + / - (or z / x)          zoom in / out (pushbuttons 7, 6)
 *        n                         new game
 *        f                         speed 1x, 2x, 4x, 8x
 *        ?  (or h)                 show or hide the keys beside the screen
 *        q                         quit
 *        0 to 7                    the pushbuttons themselves
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define _DEFAULT_SOURCE      /* SIGWINCH and nanosleep on Linux */
#define _DARWIN_C_SOURCE     /* and on macOS */
#include <errno.h>
#include <poll.h>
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
#include "front.h"
#include "pixels.h"

/* The playing field of the display list: x 127..895, y 250..1023. */
#define FIELD_X0 120
#define FIELD_Y0 245
#define FIELD_SIDE 910

#define HOLD_MS 260               /* a key press holds its button this long */
#define BLINK_MS 450              /* blinking items, as on the web page */
#define PICTURE_MS 33             /* at most 30 pictures a second */

static struct termios saved;
static int cols = 80, rows = 24;
static volatile sig_atomic_t resized = 1;
static int mode;                  /* TERM_TEXT, TERM_SIXEL or TERM_KITTY */
static int speed = 1;
static struct buf out;

/* the size of a character cell in pixels: from the kernel, or asked of the
 * terminal; 0 while unknown */
static int cell_w, cell_h, cell_asked;

/* text: the dot grid, its size and its left margin in cells */
static int dotw, doth, offx;
static unsigned char *dots;

/* pictures: side in pixels, left column, and the cells they cover */
static int side, picx, pcols, prows;

/* replies of the terminal to the questions at the start */
static int da1_seen, has_sixel, has_kitty;

static void restore(void)
{
    if (mode == TERM_KITTY) fputs("\033_Ga=d,d=A,q=2\033\\", stdout);   /* delete our pictures */
    fputs("\033[0m\033[?25h\033[?7h\033[?1049l", stdout);
    fflush(stdout);
    tcsetattr(0, TCSAFLUSH, &saved);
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

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

/* ---- keys and the terminal's replies ---- */

static double held_until[8];
static int edge_pending[8], quit, faster;
static int show_keys = 1;         /* the pushbutton panel beside the screen */

static void press(int b, double t)
{
    if (b == 0 || b == 1 || b == 6 || b == 7)
        edge_pending[b] = 1;              /* these act once per press */
    else
        held_until[b] = t + HOLD_MS;
}

static void arrow(int c, double t)
{
    switch (c) {
    case 'A': press(3, t); break;         /* up: the ship moves up the screen */
    case 'B': press(2, t); break;
    case 'C': press(4, t); break;         /* right: the view turns right */
    case 'D': press(5, t); break;
    }
}

static void key(int c, double t)
{
    switch (c) {
    case 'w': case 'W': press(3, t); break;
    case 's': case 'S': press(2, t); break;
    case 'a': case 'A': press(5, t); break;
    case 'd': case 'D': press(4, t); break;
    case '+': case '=': case 'z': case 'Z': press(7, t); break;
    case '-': case '_': case 'x': case 'X': press(6, t); break;
    case 'n': case 'N': st_restart(); break;   /* a new game: the program loaded again */
    case 'f': case 'F': faster = 1; break;
    case '?': case 'h': case 'H': show_keys = !show_keys; resized = 1; break;
    case 'q': case 'Q': case 3: quit = 1; break;
    default:
        if (c >= '0' && c <= '7') press(c - '0', t);
    }
}

/* a control sequence: ESC [ params final */
static void csi(const unsigned char *s, int n, int final, double t)
{
    int p[16], np = 0, i, v = -1, private = n > 0 && s[0] == '?';

    for (i = private; i <= n; i++) {
        if (i < n && s[i] >= '0' && s[i] <= '9') {
            v = (v < 0 ? 0 : v * 10) + (s[i] - '0');
        } else if (np < 16) {
            p[np++] = v;
            v = -1;
        }
    }
    if (final >= 'A' && final <= 'D' && !private) {
        arrow(final, t);
    } else if (final == 'c' && private) {         /* device attributes */
        da1_seen = 1;
        for (i = 0; i < np; i++)
            if (p[i] == 4) has_sixel = 1;
    } else if (final == 't' && np >= 3 && p[1] > 0 && p[2] > 0) {
        if (p[0] == 6) {                           /* the cell size in pixels */
            cell_h = p[1];
            cell_w = p[2];
            resized = 1;
        } else if (p[0] == 4 && !cell_w) {         /* the text area in pixels */
            cell_h = p[1] / rows;
            cell_w = p[2] / cols;
            resized = 1;
        }
    }
}

/* an escape sequence at s; returns its length, or 0 when it is not all
 * here yet */
static int escape(const unsigned char *s, int n, double t)
{
    int j;

    if (n < 2) return 0;
    if (s[1] == '[') {
        for (j = 2; j < n; j++)
            if (s[j] >= 0x40 && s[j] <= 0x7E) break;
        if (j == n) return n > 64 ? n : 0;
        csi(s + 2, j - 2, s[j], t);
        return j + 1;
    }
    if (s[1] == 'O') {                             /* arrows in application mode */
        if (n < 3) return 0;
        arrow(s[2], t);
        return 3;
    }
    if (s[1] == '_' || s[1] == 'P' || s[1] == ']') {   /* strings, up to ST or BEL */
        for (j = 2; j < n; j++) {
            if (s[j] == 7) break;
            if (s[j] == 033 && j + 1 < n && s[j + 1] == '\\') {
                j++;
                break;
            }
        }
        if (j >= n) return n > 1024 ? n : 0;
        if (s[1] == '_' && j > 9 && !memcmp(s + 2, "Gi=31;OK", 8))
            has_kitty = 1;                         /* kitty answered our query */
        return j + 1;
    }
    return 2;                                      /* Alt and a key: not ours */
}

static unsigned char in[2048];
static int inn, stale;

/* read what the keyboard and the terminal sent */
static void take_input(double t)
{
    ssize_t r = read(0, in + inn, sizeof in - (size_t)inn);
    int i = 0;

    if (r > 0) {
        inn += (int)r;
        stale = 0;
    } else if (inn && ++stale > 3) {
        inn = 0;                                   /* a lone Escape key */
        return;
    }
    while (i < inn) {
        if (in[i] == 033) {
            int len = escape(in + i, inn - i, t);
            if (!len) break;                       /* wait for the rest */
            i += len;
        } else {
            key(in[i++], t);
        }
    }
    memmove(in, in + i, (size_t)(inn - i));
    inn -= i;
    if (inn == (int)sizeof in) inn = 0;
}

/* Ask the terminal what it can show: the kitty graphics query, the cell
 * size, the text area size, and the device attributes, which every
 * terminal answers, last. */
static void probe(void)
{
    double t0 = now_ms();

    fputs("\033_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\033\\\033[16t\033[14t\033[c", stdout);
    fflush(stdout);
    while (!da1_seen && now_ms() - t0 < 1500) {
        struct pollfd p;
        p.fd = 0;
        p.events = POLLIN;
        p.revents = 0;
        if (poll(&p, 1, 50) > 0) take_input(now_ms());
    }
    cell_asked = 1;
}

/* ---- the screen ---- */

static void layout(void)
{
    struct winsize ws;

    if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        cols = ws.ws_col;
        rows = ws.ws_row;
        if (ws.ws_xpixel > 0 && ws.ws_ypixel > 0) {
            cell_w = ws.ws_xpixel / cols;
            cell_h = ws.ws_ypixel / rows;
        } else if (mode != TERM_TEXT && cell_asked) {
            fputs("\033[16t", stdout);             /* the reply comes with the keys */
        }
    }
    fputs("\033[0m\033[48;5;16m\033[2J", stdout);   /* black, also around the picture */

    if (mode == TERM_TEXT) {
        /* keep two lines for the texts; dots are 2 per column, 4 per row */
        int s = cols * 2;
        if ((rows - 2) * 4 < s) s = (rows - 2) * 4;
        if (s < 16) s = 16;
        dotw = doth = s;
        offx = (cols - s / 2) / 2;
        if (offx < 0) offx = 0;
        free(dots);
        dots = calloc((size_t)dotw * doth, 1);
    } else {
        /* the picture over all rows but the last; cells of unknown size are
           taken as 10 x 20 pixels */
        int cw = cell_w > 0 ? cell_w : 10, ch = cell_h > 0 ? cell_h : 20;
        int w = cols * cw, h = (rows - 1) * ch, s = w < h ? w : h;
        int px;

        if (mode == TERM_KITTY) {
            /* the terminal scales it to the cells: draw at most 1024 */
            pcols = s / cw;
            prows = s / ch;
            px = s > 1024 ? 1024 : s;
            picx = (cols - pcols) / 2;
        } else {
            /* Sixel pictures are not scaled; whole bands of 6 pixels */
            if (s > 1536) s = 1536;
            s -= s % 6;
            px = s;
            pcols = (s + cw - 1) / cw;
            prows = (s + ch - 1) / ch;
            picx = (w - s) / 2 / cw;
        }
        if (px < 60) px = 60;
        side = px;
        px_size(side);
    }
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
static void text_at(int at, int n, char *o)
{
    int i, k = 0;
    for (i = 0; i < n; i++) {
        word w = displist[at + i];
        int a = (w >> 7) & 0177, b = w & 0177;
        if (w >> 14) break;
        if (a >= 040) o[k++] = (char)a;
        if (b >= 040) o[k++] = (char)b;
    }
    o[k] = 0;
}

/* The pushbuttons of the PDP-7 and their keys, in the black margin left
 * of the screen, never on it: the game itself showed no help. */
#define PANEL_W 20
static void key_panel(int margin)
{
    static const char *const lines[] = {
        "PDP-7 PUSHBUTTONS",
        "",
        "0  q     quit",
        "1  1     clear crash",
        "2  \xe2\x86\x93 s   thrust down",
        "3  \xe2\x86\x91 w   thrust up",
        "4  \xe2\x86\x92 d   turn right",
        "5  \xe2\x86\x90 a   turn left",
        "6  - x   zoom out",
        "7  + z   zoom in",
        "",
        "   n     new game",
        "   f     speed",
        "   ?     hide this",
    };
    int i, col = (margin - PANEL_W) / 2 + 1;

    if (!show_keys || margin < PANEL_W + 1 || rows < 18) return;
    for (i = 0; i < (int)(sizeof lines / sizeof lines[0]); i++)
        buf_fmt(&out, "\033[%d;%dH\033[38;5;%dm%s", i + 3, col, i ? 242 : 247, lines[i]);
}

/* The keys, on the last row. Cut to the width: a line that wraps there
 * would scroll the whole screen up. */
static void help_line(void)
{
    static const char finer[] = "   (a bigger window draws finer)";
    char help[160];
    int n = snprintf(help, sizeof help, " arrows turn/thrust   +/- zoom   n new game"
                     "   f speed %dx   ? keys   q quit", speed);

    if (mode == TERM_TEXT && n + (int)strlen(finer) <= cols - 1) {
        strcpy(help + n, finer);
        n += (int)strlen(finer);
    }
    if (n > cols - 1) n = cols - 1;
    if (n < 0) n = 0;
    buf_fmt(&out, "\033[%d;1H\033[0m\033[48;5;16m\033[K\033[38;5;240m", rows);
    buf_put(&out, help, (size_t)n);
}

static void draw_text(int blink_on, int force)
{
    static const int bit[4][2] = { { 0x01, 0x08 }, { 0x02, 0x10 }, { 0x04, 0x20 }, { 0x40, 0x80 } };
    /* gray dots on black, like the display (whatever the terminal's own colors) */
    static const char *shade[5] = { "", "\033[38;5;244m", "\033[38;5;248m", "\033[38;5;252m", "\033[38;5;255m" };
    struct g2_out g = { on_line, on_point, 0, 0 };
    char name[32], sc[8], cl[8];
    int r, c, last = -1;

    g.blink_on = blink_on;
    memset(dots, 0, (size_t)dotw * doth);
    g2_run(displist, dsplen, &g);

    out.n = 0;
    buf_str(&out, "\033[48;5;16m");
    for (r = 0; r < doth / 4; r++) {
        buf_fmt(&out, "\033[%d;%dH", r + 1, offx + 1);
        for (c = 0; c < dotw / 2; c++) {
            int code = 0, hi = 0, yy, xx;
            char u[3];
            for (yy = 0; yy < 4; yy++)
                for (xx = 0; xx < 2; xx++) {
                    int v = dots[(r * 4 + yy) * dotw + c * 2 + xx];
                    if (v) { code |= bit[yy][xx]; if (v > hi) hi = v; }
                }
            if (!code) {
                buf_put(&out, " ", 1);
                continue;
            }
            if (hi != last) {
                buf_str(&out, shade[hi]);
                last = hi;
            }
            code += 0x2800;                        /* a Braille block, in UTF-8 */
            u[0] = (char)(0xE0 | (code >> 12));
            u[1] = (char)(0x80 | ((code >> 6) & 0x3F));
            u[2] = (char)(0x80 | (code & 0x3F));
            buf_put(&out, u, 3);
        }
    }
    text_at(NAMEDSP, 10, name);
    text_at(DSSCA, 3, sc);
    text_at(DISPCL, 1, cl);
    buf_fmt(&out, "\033[%d;%dH\033[K\033[38;5;250m%-12s %s   %s",
            doth / 4 + 1, offx + 1, name, sc, blink_on ? cl : "  ");
    help_line();
    if (force) key_panel(offx);
    fwrite(out.b, 1, out.n, stdout);
    fflush(stdout);
}

/* the whole screen as a picture; returns 0 when it had not changed */
static int draw_picture(int blink_on, int force)
{
    if (!px_render(blink_on, force)) return 0;
    out.n = 0;
    buf_fmt(&out, "\033[1;%dH", picx + 1);
    if (mode == TERM_KITTY) px_kitty(&out, 1, pcols, prows);
    else px_sixel(&out);
    help_line();
    if (force) key_panel(picx);
    fwrite(out.b, 1, out.n, stdout);
    fflush(stdout);
    return 1;
}

int term_main(int want)
{
    struct termios raw;
    double next, t, last_picture = -1e9;
    int force = 1;

    if (!isatty(0) || !isatty(1)) {
        fprintf(stderr, "space travel needs a terminal\n");
        return 1;
    }
    tcgetattr(0, &saved);
    st_cleanup = restore;
    raw = saved;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG);
    raw.c_iflag &= ~(tcflag_t)(IXON | ICRNL);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(0, TCSAFLUSH, &raw);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGWINCH, on_signal);
    fputs("\033[?1049h\033[?25l\033[?7l", stdout);   /* own screen, no cursor, no line wrap */

    mode = TERM_TEXT;
    if (want != TERM_TEXT) {
        probe();
        if (want == TERM_SIXEL || want == TERM_KITTY) mode = want;
        else if (has_kitty) mode = TERM_KITTY;
        else if (has_sixel) mode = TERM_SIXEL;
    }

    st_start();
    next = now_ms();
    for (;;) {
        unsigned long c0;
        int b, blink;

        t = now_ms();
        take_input(t);
        if (quit) break;
        if (faster) {
            faster = 0;
            speed = speed == 8 ? 1 : speed * 2;
            force = 1;                             /* show the new speed */
        }
        pbs = 0;
        for (b = 0; b < 8; b++)
            if (held_until[b] > t || edge_pending[b]) {
                pbs |= PB(b);
                edge_pending[b] = 0;
            }
        c0 = cycles;
        if (!st_frame()) break;
        if (resized) {
            resized = 0;
            layout();
            force = 1;
        }
        blink = (int)(t / BLINK_MS) & 1;
        if (mode == TERM_TEXT) {
            draw_text(blink, force);
            force = 0;
        } else if (force || t - last_picture >= PICTURE_MS) {
            draw_picture(blink, force);
            last_picture = t;
            force = 0;
        }
        next += (double)(cycles - c0) * US_PER_CYCLE / 1000.0 / speed;
        t = now_ms();
        if (next < t - 500) next = t;             /* do not try to catch up after a pause */
        while ((t = now_ms()) < next) {
            struct timespec d;
            double left = next - t;
            if (left > 15) left = 15;             /* stay responsive to keys */
            d.tv_sec = 0;
            d.tv_nsec = (long)(left * 1e6);
            nanosleep(&d, 0);
            take_input(now_ms());
            if (quit) goto done;
        }
    }
done:
    restore();
    return 0;
}
