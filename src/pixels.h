/*
 * pixels.h - the display drawn as a picture, and sent to a terminal that
 * shows pictures: Sixel (xterm, iTerm2, WezTerm, foot, Konsole, Windows
 * Terminal) or the kitty graphics protocol (kitty, Ghostty, WezTerm).
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef PIXELS_H
#define PIXELS_H

#include <stddef.h>

/* a growing block of bytes, the text to send to the terminal */
struct buf {
    char *b;
    size_t n, cap;
};
void buf_put(struct buf *o, const void *p, size_t n);
void buf_str(struct buf *o, const char *s);
void buf_fmt(struct buf *o, const char *fmt, ...);

/* the picture: side x side pixels, the whole 1024 x 1024 screen */
void px_size(int side);
/* returns 0 when the picture is the same as the last one (unless force) */
int px_render(int blink_on, int force);

/* the picture as a Sixel image, at the cursor */
void px_sixel(struct buf *o);
/* the picture as a kitty image with this id, at the cursor, scaled by the
 * terminal to cols x rows character cells */
void px_kitty(struct buf *o, int id, int cols, int rows);

#endif
