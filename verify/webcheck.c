/*
 * webcheck - the web module's output, built natively: one line per frame
 * with the cycles and a checksum of the drawn items. The same run in the
 * browser build must print the same lines (verify/webcheck.mjs).
 * Usage: webcheck frames buttons.txt
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/web.c"

int main(int argc, char **argv)
{
    int frames = argc > 1 ? atoi(argv[1]) : 100, f, i;
    FILE *bf = argc > 2 ? fopen(argv[2], "r") : 0;
    char line[64];

    web_start();
    for (f = 0; f < frames; f++) {
        unsigned b = 0, sum = 0;
        unsigned long c;
        int n;
        if (bf && fgets(line, sizeof line, bf)) sscanf(line, "%o", &b);
        c = web_frame(b);
        n = web_render(f & 1);
        for (i = 0; i < n * 5; i++) sum = sum * 31u + (unsigned)items[i];
        printf("%d %lu %d %u\n", f, c, n, sum);
    }
    return 0;
}
