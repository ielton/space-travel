/*
 * pdp7.c - machine registers and the Extended Arithmetic Element.
 *
 * The EAE (DEC Type 177) is a small microprogrammed unit. One instruction word
 * selects a few setup steps (clear AC or MQ, copy AC to MQ, take the sign)
 * and one command (multiply, divide, normalize or a shift) that runs for the
 * number of steps in the word's low six bits. This follows the description in
 * DEC's PDP-7 manuals; the same algorithm is used by the SIMH simulator, which
 * runs PDP-7 Unix.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "pdp7.h"

#define LINK    01000000u
#define LACMASK 01777777u

word AC, MQ;
int L, SC;
unsigned long cycles;

void eae(word ir, word mb)
{
    word lac = ((word)L << 18) | AC;     /* the link and AC as one 19-bit register */
    word link_init, fill, t;
    int esc, eae_ac_sign;

    if (ir & 0020000)                    /* copy the sign of AC into the link */
        lac = ((lac << 1) & LINK) | (lac & DMASK);
    if (ir & 0010000)                    /* clear MQ */
        MQ = 0;
    if ((ir & 0004000) && (lac & SIGN))  /* signed operation on a negative AC */
        eae_ac_sign = LINK;
    else
        eae_ac_sign = 0;
    if (ir & 0002000)                    /* or AC into MQ */
        MQ = (MQ | lac) & DMASK;
    else if (eae_ac_sign)                /* or take the magnitude of AC */
        lac ^= DMASK;
    if (ir & 0001000)                    /* clear AC */
        lac &= LINK;
    link_init = lac & LINK;
    fill = link_init ? DMASK : 0;        /* shifts fill from the link */
    esc = ir & 077;

    switch ((ir >> 6) & 07) {
    case 0:                              /* setup only */
        if (ir & 04) MQ ^= DMASK;
        if (ir & 02) lac |= MQ;
        if (ir & 01) lac |= (word)((-SC) & 077);
        cycles += 1;
        break;
    case 1:                              /* multiply: shift and add */
        if (eae_ac_sign) MQ ^= DMASK;
        lac &= DMASK;
        SC = esc;
        do {
            if (MQ & 1) lac += mb;
            MQ = (MQ >> 1) | ((lac & 1) << 17);
            lac >>= 1;
            SC = (SC - 1) & 077;
        } while (SC != 0);
        if (eae_ac_sign ^ link_init) { lac ^= DMASK; MQ ^= DMASK; }
        cycles += 6;
        break;
    case 3:                              /* divide: non-restoring */
        cycles += 7;
        if (eae_ac_sign) MQ ^= DMASK;
        if ((lac & DMASK) >= mb) {       /* overflow: the link is set */
            lac = (lac - mb) | LINK;
            break;
        }
        lac &= DMASK;
        t = 0;
        SC = esc;
        do {
            if (t) lac = (lac + mb) & LACMASK;
            else lac = (lac - mb) & LACMASK;
            t = (lac >> 18) & 1;
            if (SC > 1) lac = ((lac << 1) | (MQ >> 17)) & LACMASK;
            MQ = ((MQ << 1) | (t ^ 1)) & DMASK;
            SC = (SC - 1) & 077;
        } while (SC != 0);
        if (t) lac = (lac + mb) & LACMASK;
        if (eae_ac_sign) lac ^= DMASK;
        if (eae_ac_sign ^ link_init) MQ ^= DMASK;
        break;
    case 4:                              /* normalize */
        for (SC = esc; (lac & SIGN) == ((lac << 1) & SIGN);) {
            lac = (lac << 1) | ((MQ >> 17) & 1);
            MQ = (MQ << 1) | (link_init >> 18);
            SC = (SC - 1) & 077;
            if (SC == 0) break;
        }
        lac = link_init | (lac & DMASK);
        MQ &= DMASK;
        SC &= 077;
        cycles += 2;
        break;
    case 5:                              /* long right shift */
        if (esc < 18) {
            MQ = ((lac << (18 - esc)) | (MQ >> esc)) & DMASK;
            lac = ((fill << (18 - esc)) | (lac >> esc)) & LACMASK;
        } else {
            if (esc < 36) MQ = ((fill << (36 - esc)) | (lac >> (esc - 18))) & DMASK;
            else MQ = fill;
            lac = link_init | fill;
        }
        SC = 0;
        cycles += 2;
        break;
    case 6:                              /* long left shift */
        if (esc < 18) {
            lac = link_init | (((lac << esc) | (MQ >> (18 - esc))) & DMASK);
            MQ = ((MQ << esc) | (fill >> (18 - esc))) & DMASK;
        } else {
            if (esc < 36) lac = link_init | (((MQ << (esc - 18)) | (fill >> (36 - esc))) & DMASK);
            else lac = link_init | fill;
            MQ = fill;
        }
        SC = 0;
        cycles += 2;
        break;
    case 7:                              /* AC left shift */
        if (esc < 18) lac = link_init | (((lac << esc) | (fill >> (18 - esc))) & DMASK);
        else lac = link_init | fill;
        SC = 0;
        cycles += 2;
        break;
    default:                             /* not used by Space Travel */
        break;
    }
    AC = lac & DMASK;
    L = (lac >> 18) & 1;
}
