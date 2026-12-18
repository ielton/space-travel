/*
 * stdump - run the C translation and print the game's state after every
 * frame, in the same format as pdp7run prints the original's.
 *
 * Usage: stdump frames buttons.txt > dump.txt
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/st.c"

void fop_fault(const char *what)
{
    printf("fault %s\n", what);
    exit(0);
}

struct var { const char *name; word *p; int len; };

static struct var vars[] = {
    { "x", x, 3 }, { "y", y, 3 }, { "ox", ox, 3 }, { "oy", oy, 3 },
    { "scale", &scale, 1 }, { "par", &par, 1 }, { "lanflg", &lanflg, 1 },
    { "goflg", &goflg, 1 }, { "crflg", &crflg, 1 }, { "sphi", sphi, 3 },
    { "cphi", cphi, 3 }, { "stheta", stheta, 3 }, { "ctheta", ctheta, 3 },
    { "maxj", &maxj, 1 }, { "maxa", maxa, 3 }, { "absx", absx, 3 },
    { "absy", absy, 3 }, { "shipx", shipx, 3 }, { "shipy", shipy, 3 },
    { "horizv", horizv, 3 }, { "rpar", rpar, 3 }, { "dpar", dpar, 3 },
    { "ax", ax, 3 }, { "ay", ay, 3 }, { "spx", spx, 3 }, { "spy", spy, 3 },
    { "v", v, 3 }, { "vv", vv, 3 }, { "wx", wx, 3 }, { "wy", wy, 3 },
    { "twx", twx, 3 }, { "twy", twy, 3 }, { "dtmp1", dtmp1, 3 },
    { "dtmp2", dtmp2, 3 }, { "ftmp1", ftmp1, 3 }, { "ftmp2", ftmp2, 3 },
    { "fcplan", &fcplan, 1 }, { "cplan", &cplan, 1 }, { "narcs", &narcs, 1 },
    { "grvflg", &grvflg, 1 }, { "inflg", &inflg, 1 }, { "forflg", &forflg, 1 },
    { "bacflg", &bacflg, 1 }, { ".pbsint", &pbsint, 1 }, { "setx", &setx, 1 },
    { "sety", &sety, 1 }, { "tsetx", &tsetx, 1 }, { "tsety", &tsety, 1 },
    { "delx", &delx, 1 }, { "dely", &dely, 1 }, { "absi", &absi, 1 },
    { "nt", &nt, 1 }, { "aexp", &aexp, 1 }, { "ams", &ams, 1 }, { "ans", &ans, 1 },
    { "px", px + 0, 96 }, { "py", py, 96 }, { "pw", pw, 96 }, { "pww", pww, 96 },
};

static void poke(const char *file, int frame)
{
    FILE *pf = fopen(file, "r");
    char pn[64]; int pfr, pi; unsigned pv;
    size_t s;

    while (pf && fscanf(pf, "%d %63s %d %o", &pfr, pn, &pi, &pv) == 4)
        if (pfr == frame)
            for (s = 0; s < sizeof vars / sizeof vars[0]; s++)
                if (!strcmp(vars[s].name, pn)) vars[s].p[pi] = pv & DMASK;
    if (pf) fclose(pf);
}

static void dump(int frame, unsigned long c)
{
    size_t s;
    int k, a;

    printf("frame %d cycles %lu\n", frame, c);
    for (s = 0; s < sizeof vars / sizeof vars[0]; s++) {
        printf("%s", vars[s].name);
        for (k = 0; k < vars[s].len; k++) printf(" %06o", vars[s].p[k]);
        printf("\n");
    }
    printf("display");
    for (a = 0; a < DISPLIST_SIZE; a++) {
        printf(" %06o", displist[a]);
        if (displist[a] == 0400000 && a >= DSPL) break;
    }
    printf("\n");
}

int main(int argc, char **argv)
{
    int frames, f;
    FILE *bf;
    char line[256];
    unsigned long start;

    if (argc != 3 && argc != 4) { fprintf(stderr, "usage: stdump frames buttons [pokes]\n"); return 1; }
    frames = atoi(argv[1]);
    bf = fopen(argv[2], "r");
    start = cycles;
    st_start();
    if (argc == 4) poke(argv[3], 0);
    dump(0, cycles - start);
    for (f = 1; f < frames; f++) {
        unsigned b = 0;
        if (bf && fgets(line, sizeof line, bf)) sscanf(line, "%o", &b);
        pbs = b & DMASK;
        start = cycles;
        if (!st_frame()) { printf("exit\n"); break; }
        if (argc == 4) poke(argv[3], f);
        dump(f, cycles - start);
    }
    return 0;
}
