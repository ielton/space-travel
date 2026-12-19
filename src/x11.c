/*
 * x11.c - Space Travel in an X11 window (Linux, BSD and other Unix
 * systems): the Graphic-II screen, gray lines on black.
 *
 * Keys: arrows turn and thrust, + - zoom, n new game, 0-7 the pushbuttons,
 * space speed, f full screen, ? the keys beside the screen, q quit.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>

#include "st.h"
#include "g2.h"
#include "front.h"

static Display *dpy;
static Window win;
static Pixmap buf;
static GC gc[4], black, text_gc[2];
static XFontStruct *font;
static int width = 1186, height = 760, side, org_x, org_y, lw = 1;
static int fullscreen;

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static int scr_x(int x) { return org_x + (int)((x + 0.5) * side / 1024.0); }
static int scr_y(int y) { return org_y + (int)((1023.5 - y) * side / 1024.0); }

static void on_line(void *c, int x0, int y0, int x1, int y1, int i)
{
    (void)c;
    XDrawLine(dpy, buf, gc[i & 3], scr_x(x0), scr_y(y0), scr_x(x1), scr_y(y1));
}

static void on_point(void *c, int x, int y, int i)
{
    (void)c;
    XFillRectangle(dpy, buf, gc[i & 3], scr_x(x) - lw, scr_y(y) - lw, 2 * lw, 2 * lw);
}

/* the panel's font: the largest Unicode "fixed" font that suits the size */
static void load_font(void)
{
    static const int sizes[] = { 20, 18, 15, 14, 13 };
    int want = side / 52, i;
    char name[96];

    if (font) XFreeFont(dpy, font);
    font = 0;
    for (i = 0; i < 5 && !font; i++) {
        if (sizes[i] > want && i < 4) continue;
        snprintf(name, sizeof name, "-misc-fixed-medium-r-normal--%d-*-*-*-*-*-iso10646-1", sizes[i]);
        font = XLoadQueryFont(dpy, name);
    }
    if (!font) font = XLoadQueryFont(dpy, "fixed");
    if (font) {
        XSetFont(dpy, text_gc[0], font->fid);
        XSetFont(dpy, text_gc[1], font->fid);
    }
}

static void layout(void)
{
    int k;
    double w;

    side = width < height ? width : height;
    org_x = (width - side) / 2;
    org_y = (height - side) / 2;
    w = G2_LINE * side / 1024.0;
    lw = w < 1.5 ? 1 : (int)(w + 0.5);
    for (k = 0; k < 4; k++)
        XSetLineAttributes(dpy, gc[k], lw == 1 ? 0 : lw, LineSolid, CapProjecting, JoinMiter);
    if (buf) XFreePixmap(dpy, buf);
    buf = XCreatePixmap(dpy, win, width, height, DefaultDepth(dpy, DefaultScreen(dpy)));
    load_font();
}

/* a line of UTF-8 text, drawn with a 16-bit font */
static void draw_utf8(GC g, int x, int y, const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    XChar2b c[64];
    int n = 0;

    while (*p && n < 64) {
        unsigned u = *p++;
        if (u >= 0xE0 && p[0] && p[1]) {
            u = (u & 0x0F) << 12 | (p[0] & 0x3Fu) << 6 | (p[1] & 0x3Fu);
            p += 2;
        } else if (u >= 0xC0 && p[0]) {
            u = (u & 0x1F) << 6 | (p[0] & 0x3Fu);
            p++;
        }
        c[n].byte1 = (unsigned char)(u >> 8);
        c[n].byte2 = (unsigned char)u;
        n++;
    }
    XDrawString16(dpy, buf, g, x, y, c, n);
}

/* the pushbuttons and their keys, in the black margin left of the screen,
 * when it is wide enough: never on the screen */
static void panel(void)
{
    int cw = font->max_bounds.width, lh = (font->ascent + font->descent) * 3 / 2, k, x, y;

    if (org_x < cw * (FRONT_PANEL_W + 2)) return;
    x = (org_x - cw * FRONT_PANEL_W) / 2;
    y = org_y + lh * 2;
    for (k = 0; front_panel[k]; k++, y += lh)
        draw_utf8(text_gc[k ? 1 : 0], x, y, front_panel[k]);
}

static void draw(void)
{
    struct g2_out out = { on_line, on_point, 0, 0 };

    out.blink_on = ((long)(now_ms() / 450)) & 1;
    XFillRectangle(dpy, buf, black, 0, 0, width, height);
    g2_run(displist, dsplen, &out);
    if (front_show_keys && font) panel();
    XCopyArea(dpy, buf, win, black, 0, 0, width, height, 0, 0);
    XFlush(dpy);
}

static void toggle_fullscreen(void)
{
    XEvent e;

    memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage;
    e.xclient.window = win;
    e.xclient.message_type = XInternAtom(dpy, "_NET_WM_STATE", False);
    e.xclient.format = 32;
    e.xclient.data.l[0] = 2;            /* toggle */
    e.xclient.data.l[1] = (long)XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    e.xclient.data.l[3] = 1;
    XSendEvent(dpy, DefaultRootWindow(dpy), False,
               SubstructureRedirectMask | SubstructureNotifyMask, &e);
    fullscreen = !fullscreen;
}

static int pb_of_key(KeySym k)
{
    switch (k) {
    case XK_Left: case XK_a: return 5;       /* the view turns left */
    case XK_Right: case XK_d: return 4;
    case XK_Down: case XK_s: return 2;       /* the ship moves down the screen */
    case XK_Up: case XK_w: return 3;
    case XK_plus: case XK_equal: case XK_KP_Add: case XK_z: return 7;
    case XK_minus: case XK_underscore: case XK_KP_Subtract: case XK_x: return 6;
    }
    if (k >= XK_0 && k <= XK_7) return (int)(k - XK_0);
    return -1;
}

int gfx_main(void)
{
    Atom wm_delete;
    XGCValues v;
    Colormap cmap;
    int screen, k, running = 1;
    double next;
    char title[64];

    dpy = XOpenDisplay(NULL);
    if (!dpy) return -1;
    screen = DefaultScreen(dpy);
    cmap = DefaultColormap(dpy, screen);
    k = DisplayHeight(dpy, screen) - 100;
    if (k < height) height = k < 300 ? 300 : k;
    width = height * 156 / 100;          /* the square screen, and margins for the keys */
    if (width > DisplayWidth(dpy, screen) - 40) width = DisplayWidth(dpy, screen) - 40;

    win = XCreateSimpleWindow(dpy, RootWindow(dpy, screen), 0, 0, width, height, 0,
                              BlackPixel(dpy, screen), BlackPixel(dpy, screen));
    XStoreName(dpy, win, "Space Travel");
    XSelectInput(dpy, win, ExposureMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask | FocusChangeMask);
    wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &wm_delete, 1);
    XkbSetDetectableAutoRepeat(dpy, True, NULL);   /* held keys: no repeated releases */

    v.foreground = BlackPixel(dpy, screen);
    black = XCreateGC(dpy, win, GCForeground, &v);
    for (k = 0; k < 4; k++) {
        XColor c;
        c.red = c.green = c.blue = (unsigned short)(g2_gray[k] * 257);
        c.flags = DoRed | DoGreen | DoBlue;
        v.foreground = XAllocColor(dpy, cmap, &c) ? c.pixel : WhitePixel(dpy, screen);
        gc[k] = XCreateGC(dpy, win, GCForeground, &v);
    }
    for (k = 0; k < 2; k++) {               /* the panel: its title brighter */
        XColor c;
        c.red = c.green = c.blue = (unsigned short)((k ? 115 : 158) * 257);
        c.flags = DoRed | DoGreen | DoBlue;
        v.foreground = XAllocColor(dpy, cmap, &c) ? c.pixel : WhitePixel(dpy, screen);
        text_gc[k] = XCreateGC(dpy, win, GCForeground, &v);
    }
    layout();
    XMapWindow(dpy, win);

    st_start();
    next = now_ms();
    while (running) {
        double now, wait;
        int n = 0;

        while (XPending(dpy)) {
            XEvent e;
            KeySym ks;
            XNextEvent(dpy, &e);
            switch (e.type) {
            case ConfigureNotify:
                if (e.xconfigure.width != width || e.xconfigure.height != height) {
                    width = e.xconfigure.width;
                    height = e.xconfigure.height;
                    layout();
                }
                break;
            case FocusOut:
                front_release_all();
                break;
            case ClientMessage:
                if ((Atom)e.xclient.data.l[0] == wm_delete) running = 0;
                break;
            case KeyPress:
                ks = XLookupKeysym(&e.xkey, 0);
                if (ks == XK_q) running = 0;
                else if (ks == XK_f) toggle_fullscreen();
                else if (ks == XK_Escape) { if (fullscreen) toggle_fullscreen(); }
                else if (ks == XK_space || ks == XK_slash || ks == XK_question || ks == XK_h) {
                    if (ks == XK_space) front_faster();
                    else front_show_keys = !front_show_keys;
                    snprintf(title, sizeof title, front_speed == 1 ? "Space Travel" : "Space Travel (speed %dx)",
                             front_speed);
                    if (!front_show_keys) strcat(title, "  -  ? shows the keys");
                    XStoreName(dpy, win, title);
                } else if (ks == XK_n || ks == XK_Return) st_restart();   /* a new game */
                else front_key(pb_of_key(ks), 1);
                break;
            case KeyRelease:
                front_key(pb_of_key(XLookupKeysym(&e.xkey, 0)), 0);
                break;
            }
        }

        now = now_ms();
        while (now >= next && n < 8 && running) {
            unsigned long c0 = cycles;
            pbs = front_buttons();
            if (!st_frame()) running = 0;
            next += (double)(cycles - c0) * US_PER_CYCLE / 1000.0 / front_speed;
            n++;
        }
        if (now - next > 1000) next = now;   /* after a pause, do not catch up */
        draw();

        wait = next - now_ms();
        if (wait > 16) wait = 16;
        if (wait > 0 && !XPending(dpy)) {
            fd_set fds;
            struct timeval tv;
            FD_ZERO(&fds);
            FD_SET(ConnectionNumber(dpy), &fds);
            tv.tv_sec = 0;
            tv.tv_usec = (long)(wait * 1000);
            select(ConnectionNumber(dpy) + 1, &fds, 0, 0, &tv);
        }
    }
    XCloseDisplay(dpy);
    return 0;
}
