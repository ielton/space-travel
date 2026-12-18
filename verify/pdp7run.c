/*
 * pdp7run - run the original 1969 Space Travel binary on a minimal PDP-7
 * (user mode, as under PDP-7 Unix) and dump the game's state after every
 * frame, so the C translation can be checked against it word for word.
 *
 * This is a test tool, not part of the game. The instruction semantics follow
 * the DEC PDP-7 manuals (including the Type 177 Extended Arithmetic Element).
 *
 * Usage: pdp7run st.a7out st.syms frames buttons.txt > dump.txt
 *   st.a7out   the binary from the pdp7-unix assembler (as7 --format=a7out)
 *   st.syms    "name octal-address" lines for the variables to dump
 *   frames     number of frames (calls to "sys time") to run
 *   buttons    one line per frame: the pushbutton word in octal (missing = 0)
 *
 * Copyright (C) 2026 the space-travel authors. GPL-3.0-or-later.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t word;
#define DMASK 0777777u
#define SIGN 0400000u
#define LINK 01000000u
#define LACMASK 01777777u
#define AMASK 017777u

static word M[8192];
static word LAC;          /* link (bit 18) and accumulator */
static word MQ;
static int SC;
static word PC;
static long long cycles;  /* 1.75 us memory cycles, for timing */

#define PBS_ADDR 07700u   /* where "sys sysloc" puts the pushbutton word */

static void eae(word IR)
{
    word link_init, fill, MB = 0, t;
    int esc, eae_ac_sign;
    if (IR & 0020000) LAC = ((LAC << 1) & LINK) | (LAC & DMASK);
    if (IR & 0010000) MQ = 0;
    if ((IR & 0004000) && (LAC & SIGN)) eae_ac_sign = LINK; else eae_ac_sign = 0;
    if (IR & 0002000) MQ = (MQ | LAC) & DMASK;
    else if (eae_ac_sign) LAC = LAC ^ DMASK;
    if (IR & 0001000) LAC = LAC & LINK;
    link_init = LAC & LINK;
    fill = link_init ? DMASK : 0;
    esc = IR & 077;
    switch ((IR >> 6) & 07) {
    case 0:
        if (IR & 04) MQ = MQ ^ DMASK;
        if (IR & 02) LAC = LAC | MQ;
        if (IR & 01) LAC = LAC | ((-SC) & 077);
        break;
    case 1:
        MB = M[PC]; PC = (PC + 1) & AMASK;
        if (eae_ac_sign) MQ = MQ ^ DMASK;
        LAC = LAC & DMASK;
        SC = esc;
        do {
            if (MQ & 1) LAC = LAC + MB;
            MQ = (MQ >> 1) | ((LAC & 1) << 17);
            LAC = LAC >> 1;
            SC = (SC - 1) & 077;
        } while (SC != 0);
        if (eae_ac_sign ^ link_init) { LAC = LAC ^ DMASK; MQ = MQ ^ DMASK; }
        cycles += 4;
        break;
    case 3:
        MB = M[PC]; PC = (PC + 1) & AMASK;
        if (eae_ac_sign) MQ = MQ ^ DMASK;
        if ((LAC & DMASK) >= MB) { LAC = (LAC - MB) | LINK; break; }
        LAC = LAC & DMASK;
        t = 0;
        SC = esc;
        do {
            if (t) LAC = (LAC + MB) & LACMASK;
            else LAC = (LAC - MB) & LACMASK;
            t = (LAC >> 18) & 1;
            if (SC > 1) LAC = ((LAC << 1) | (MQ >> 17)) & LACMASK;
            MQ = ((MQ << 1) | (t ^ 1)) & DMASK;
            SC = (SC - 1) & 077;
        } while (SC != 0);
        if (t) LAC = (LAC + MB) & LACMASK;
        if (eae_ac_sign) LAC = LAC ^ DMASK;
        if (eae_ac_sign ^ link_init) MQ = MQ ^ DMASK;
        cycles += 6;
        break;
    case 4:
        for (SC = esc; ((LAC & SIGN) == ((LAC << 1) & SIGN));) {
            LAC = (LAC << 1) | ((MQ >> 17) & 1);
            MQ = (MQ << 1) | (link_init >> 18);
            SC = (SC - 1) & 077;
            if (SC == 0) break;
        }
        LAC = link_init | (LAC & DMASK);
        MQ = MQ & DMASK;
        SC = SC & 077;
        cycles += 2;
        break;
    case 5:
        if (esc < 18) {
            MQ = ((LAC << (18 - esc)) | (MQ >> esc)) & DMASK;
            LAC = ((fill << (18 - esc)) | (LAC >> esc)) & LACMASK;
        } else {
            if (esc < 36) MQ = ((fill << (36 - esc)) | (LAC >> (esc - 18))) & DMASK;
            else MQ = fill;
            LAC = link_init | fill;
        }
        SC = 0;
        break;
    case 6:
        if (esc < 18) {
            LAC = link_init | (((LAC << esc) | (MQ >> (18 - esc))) & DMASK);
            MQ = ((MQ << esc) | (fill >> (18 - esc))) & DMASK;
        } else {
            if (esc < 36) LAC = link_init | (((MQ << (esc - 18)) | (fill >> (36 - esc))) & DMASK);
            else LAC = link_init | fill;
            MQ = fill;
        }
        SC = 0;
        break;
    case 7:
        if (esc < 18) LAC = link_init | (((LAC << esc) | (fill >> (18 - esc))) & DMASK);
        else LAC = link_init | fill;
        SC = 0;
        break;
    default:
        fprintf(stderr, "unknown EAE %06o at %05o\n", IR, (PC - 1) & AMASK);
        exit(2);
    }
}

static void opr(word IR)
{
    int skp = 0;
    switch ((IR >> 6) & 017) {
    case 0: break;
    case 1: skp = (LAC & SIGN) != 0; break;
    case 2: skp = (LAC & DMASK) == 0; break;
    case 3: skp = ((LAC & DMASK) == 0) || ((LAC & SIGN) != 0); break;
    case 4: skp = LAC >= LINK; break;
    case 5: skp = LAC >= SIGN; break;
    case 6: skp = (LAC >= LINK) || (LAC == 0); break;
    case 7: skp = (LAC >= SIGN) || (LAC == 0); break;
    case 010: skp = 1; break;
    case 011: skp = (LAC & SIGN) == 0; break;
    case 012: skp = (LAC & DMASK) != 0; break;
    case 013: skp = ((LAC & DMASK) != 0) && ((LAC & SIGN) == 0); break;
    case 014: skp = LAC < LINK; break;
    case 015: skp = LAC < SIGN; break;
    case 016: skp = (LAC < LINK) && (LAC != 0); break;
    case 017: skp = (LAC < SIGN) && (LAC != 0); break;
    }
    switch (((IR >> 9) & 014) | (IR & 03)) {
    case 0: break;
    case 1: LAC = LAC ^ DMASK; break;
    case 2: LAC = LAC ^ LINK; break;
    case 3: LAC = LAC ^ LACMASK; break;
    case 4: LAC = LAC & DMASK; break;
    case 5: LAC = (LAC & DMASK) ^ DMASK; break;
    case 6: LAC = LAC | LINK; break;
    case 7: LAC = (LAC | LINK) ^ DMASK; break;
    case 010: LAC = LAC & LINK; break;
    case 011: LAC = LAC | DMASK; break;
    case 012: LAC = (LAC & LINK) ^ LINK; break;
    case 013: LAC = (LAC | DMASK) ^ LINK; break;
    case 014: LAC = 0; break;
    case 015: LAC = DMASK; break;
    case 016: LAC = LINK; break;
    case 017: LAC = LACMASK; break;
    }
    switch (((IR >> 8) & 04) | ((IR >> 3) & 03)) {
    case 0: break;
    case 1: LAC = ((LAC << 1) | (LAC >> 18)) & LACMASK; break;
    case 2: LAC = ((LAC >> 1) | (LAC << 18)) & LACMASK; break;
    case 5: LAC = ((LAC << 2) | (LAC >> 17)) & LACMASK; break;
    case 6: LAC = ((LAC >> 2) | (LAC << 17)) & LACMASK; break;
    default:
        fprintf(stderr, "undefined OPR %06o at %05o\n", IR, (PC - 1) & AMASK);
        exit(2);
    }
    if (IR & 040) { fprintf(stderr, "halt at %05o\n", (PC - 1) & AMASK); exit(2); }
    if (skp) PC = (PC + 1) & AMASK;
}

static word loop_addr;     /* the game's main loop: one frame per pass */

/* Returns 1 at the top of the main loop (end of a frame), -1 at "sys exit". */
static int step(void)
{
    word IR, MA, t;
    if (PC == loop_addr && cycles > 0) { static long long last = -1; if (last != cycles) { last = cycles; return 1; } }
    IR = M[PC];
    int op = (IR >> 13) & 037;   /* opcode (4 bits) and indirect bit */
    PC = (PC + 1) & AMASK;
    cycles += 1;
    if ((op >> 1) == 000) {      /* cal: a system call */
        int n = IR & 0777;
        switch (n) {
        case 21: LAC = (LAC & LINK) | PBS_ADDR; break;     /* sysloc 13: pbsflgs */
        case 23: break;                                    /* capt */
        case 15: break;                                    /* time */
        case 14: return -1;                                /* exit */
        default: fprintf(stderr, "sys %d at %05o\n", n, (PC - 1) & AMASK); exit(2);
        }
        return 0;
    }
    if (op == 032 || op == 033) { eae(IR); return 0; }
    if (op == 036) { opr(IR); return 0; }
    if (op == 037) { LAC = (LAC & LINK) | IR; return 0; }   /* law */
    MA = IR & AMASK;
    if (op & 1) {                /* indirect, with autoincrement at 010-017 */
        if (MA >= 010 && MA <= 017) M[MA] = (M[MA] + 1) & DMASK;
        MA = M[MA] & AMASK;
        cycles += 1;
    }
    cycles += 1;
    switch (op & 036) {
    case 002: M[MA] = LAC & DMASK; break;                                  /* dac */
    case 004: M[MA] = ((LAC & LINK) >> 1) | PC; PC = (MA + 1) & AMASK; break; /* jms */
    case 006: M[MA] = 0; break;                                            /* dzm */
    case 010: LAC = (LAC & LINK) | M[MA]; break;                           /* lac */
    case 012: LAC = LAC ^ M[MA]; break;                                    /* xor */
    case 014: t = (LAC & DMASK) + M[MA];                                    /* add */
        if (t > DMASK) t = (t + 1) & DMASK;
        if (((~LAC ^ M[MA]) & (LAC ^ t)) & SIGN) LAC = LINK | t; else LAC = (LAC & LINK) | t;
        break;
    case 016: LAC = (LAC + M[MA]) & LACMASK; break;                        /* tad */
    case 020: fprintf(stderr, "xct at %05o\n", (PC - 1) & AMASK); exit(2);
    case 022: M[MA] = (M[MA] + 1) & DMASK; if (M[MA] == 0) PC = (PC + 1) & AMASK; break; /* isz */
    case 024: LAC = LAC & (M[MA] | LINK); break;                           /* and */
    case 026: if ((LAC & DMASK) != M[MA]) PC = (PC + 1) & AMASK; break;     /* sad */
    case 030: PC = MA; cycles -= 1; break;                                 /* jmp */
    default: fprintf(stderr, "op %02o at %05o\n", op, (PC - 1) & AMASK); exit(2);
    }
    return 0;
}

struct sym { char name[32]; word addr; int len; };

int main(int argc, char **argv)
{
    FILE *f;
    char line[256];
    struct sym syms[256];
    int nsyms = 0, frames, frame;
    FILE *bf;
    word displist = 0, dspl = 0;

    if (argc != 5 && argc != 6) { fprintf(stderr, "usage: pdp7run st.a7out st.syms frames buttons [pokes]\n"); return 1; }
    f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 1; }
    while (fgets(line, sizeof line, f)) {
        unsigned a, v;
        if (sscanf(line, "%o: %o", &a, &v) == 2) M[a & AMASK] = v & DMASK;
    }
    fclose(f);
    f = fopen(argv[2], "r");
    if (!f) { perror(argv[2]); return 1; }
    while (fgets(line, sizeof line, f) && nsyms < 256) {
        unsigned a; int len;
        if (sscanf(line, "%31s %o %d", syms[nsyms].name, &a, &len) == 3) {
            syms[nsyms].addr = a; syms[nsyms].len = len;
            if (!strcmp(syms[nsyms].name, "displist")) displist = a;
            if (!strcmp(syms[nsyms].name, "dspl")) dspl = a;
            if (!strcmp(syms[nsyms].name, "loop")) loop_addr = a;
            if (len > 0) nsyms++;
        }
    }
    fclose(f);
    frames = atoi(argv[3]);
    bf = fopen(argv[4], "r");
    PC = 010000;
    M[PBS_ADDR] = 0;
    for (frame = 0; frame < frames; frame++) {
        int r;
        long long start = cycles;
        while ((r = step()) == 0)
            ;
        if (r < 0) { printf("exit\n"); break; }
        if (argc == 6) {                 /* "frame name index octal": set memory after a frame */
            FILE *pf = fopen(argv[5], "r");
            char pn[64]; int pfr, pi; unsigned pv;
            while (pf && fscanf(pf, "%d %63s %d %o", &pfr, pn, &pi, &pv) == 4)
                if (pfr == frame)
                    for (int s = 0; s < nsyms; s++)
                        if (!strcmp(syms[s].name, pn)) M[(syms[s].addr + pi) & AMASK] = pv & DMASK;
            if (pf) fclose(pf);
        }
        printf("frame %d cycles %lld\n", frame, cycles - start);
        for (int s = 0; s < nsyms; s++) {
            printf("%s", syms[s].name);
            for (int k = 0; k < syms[s].len; k++) printf(" %06o", M[(syms[s].addr + k) & AMASK]);
            printf("\n");
        }
        printf("display");
        for (word a = displist; a < 8192; a++) {
            printf(" %06o", M[a]);
            if (M[a] == 0400000 && a >= dspl) break;   /* dhalt ends the planet list */
        }
        printf("\n");
        if (bf && fgets(line, sizeof line, bf)) {
            unsigned b = 0;
            sscanf(line, "%o", &b);
            M[PBS_ADDR] = b & DMASK;
        } else {
            M[PBS_ADDR] = 0;
        }
    }
    return 0;
}
