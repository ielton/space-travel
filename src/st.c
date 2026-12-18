/*
 * st.c - Space Travel (Ken Thompson, 1969), translated from PDP-7 assembly
 * (st1.s to st5.s; the tables of st6.s and st7.s are in tables.c).
 *
 * Like fop.c, this follows the original one instruction at a time, using the
 * machine model of pdp7.h, so that every number comes out as it did in 1969.
 * The comment on the right of each line is the original instruction.
 *
 * Where the original keeps an address in the accumulator (to index a table),
 * the C code indexes the table instead. Adding a planet's index to a table
 * address never carries out of 18 bits, so it leaves the link alone, as here.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifdef __wasm__
/* no C library in the browser build: web.c provides these */
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);
#else
#include <string.h>
#endif

#include "st.h"

#define DHALT   0400000u         /* display halt; a negative number: "true" */
#define DM1     0777777u         /* -1 */
#define DM768   ((word)-768 & DMASK)
#define DM20    ((word)-20 & DMASK)
#define O141577 0141577u         /* dsetx 895 */
#define O161577 0161577u         /* dsetx 895, after the previous point */
#define O164372 0164372u         /* dsety 250 */
#define O145777 0145777u         /* dsety 1023 */
#define O165777 0165777u         /* dsety 1023, after the previous point */
#define O220000 0220000u         /* short visible vector */
#define O40004  040004u          /* intensity 0 */
#define LAW(a)  (0760000u | (a)) /* "law a": the instruction word itself */

#define CALL() (cycles += 2)     /* jms */
#define RET()  (cycles += 3)     /* jmp i */

word pbs;                        /* the pushbuttons, "pbsflgs" in the system */
static word *pbson;              /* .pbson: where to read them */
static word pbsint;              /* .pbsint: the buttons at the last look */
static int quit;                 /* button 0 pressed: "sys exit" */

/* variables of st7.s */
word horizv[3];                  /* horizontal velocity */
static word dspflg;
word par;                        /* the planet the ship is near */
static word absi;
word absx[3], absy[3];
static word v[3], vv[3];
static word spx[3], spy[3];      /* screen position of the planet */
static word wx[3], wy[3], twx[3], twy[3];
static word setx, sety, narcs, nt, inflg, grvflg;
static word dtmp1[3], dtmp2[3], delx, dely, tsetx, tsety;
static word accflg, locpar;
word crflg;                      /* crash landed */
word rpar[3];                    /* radius of the planet */
static word dpar[3];             /* distance to the planet */
static word ax[3], ay[3];
word maxa[3];                    /* the strongest gravity */
word maxj;                       /* the planet with the strongest gravity */
static word fcplan, cplan;
word shipx[3], shipy[3];
word x[3], y[3];                 /* the ship, relative to the planet */
word ox[3], oy[3];               /* the ship one step before */
word lanflg;                     /* landed */
word goflg;                      /* game over */
static word forflg, bacflg;      /* thrust forward, backward */
word sphi[3], cphi[3];           /* sine and cosine of the ship's direction */
static word ftmp1[3], ftmp2[3];
static word locflg[3];

/* "9f+t": the small work area that each part of the original numbers
 * with its own t */
static word turnflg;             /* contrl: which way to turn */
static word dn_count, dn_word;   /* dispname */

int dsplen;
static int cl;                   /* clistp (location 017): the last word written */

/* "dac i clistp": location 017 counts up by one, then AC is stored there */
static void dac_cl(void)
{
    if (cl + 1 < DISPLIST_SIZE - 1)
        cl++;
    displist[cl] = AC;
    cycles += 3;
}

static void contrl(void);
static void shipxy(void);
static void absv(void);
static void invert(word i);
static void updpln(void);
static void updacc(void);
static void updshp(void);
static int  inscr(void);
static void absxy(void);
static void displa(void);
static void rotx(void);
static int  surf(void);
static void drcirc(void);
static void dsplanet(void);
static void dispname(void);
static void dspsca(void);

/* ---- loading the program again ----
 * To play again from the start, the operator loaded the program again:
 * pushbutton 1 only clears a crash. st_restart() does the same, putting
 * every variable back to its value in the program file. */

static word px0[3 * NPLAN], py0[3 * NPLAN], pww0[3 * NPLAN];
static word stheta0[3], ctheta0[3], scale0, displist0[DISPLIST_SIZE];
static int loaded;

static void remember_load(void)
{
    memcpy(px0, px, sizeof px0); memcpy(py0, py, sizeof py0); memcpy(pww0, pww, sizeof pww0);
    memcpy(stheta0, stheta, sizeof stheta0); memcpy(ctheta0, ctheta, sizeof ctheta0);
    scale0 = scale;
    memcpy(displist0, displist, sizeof displist0);
    loaded = 1;
}

#define ZERO(v) memset(&(v), 0, sizeof (v))

void st_restart(void)
{
    memcpy(px, px0, sizeof px0); memcpy(py, py0, sizeof py0); memcpy(pww, pww0, sizeof pww0);
    memcpy(stheta, stheta0, sizeof stheta0); memcpy(ctheta, ctheta0, sizeof ctheta0);
    scale = scale0;
    memcpy(displist, displist0, sizeof displist0);
    ZERO(pw);
    ZERO(pbs); ZERO(pbsint); ZERO(quit);
    ZERO(horizv); ZERO(dspflg); ZERO(par); ZERO(absi); ZERO(absx); ZERO(absy); ZERO(v); ZERO(vv);
    ZERO(spx); ZERO(spy); ZERO(wx); ZERO(wy); ZERO(twx); ZERO(twy);
    ZERO(setx); ZERO(sety); ZERO(narcs); ZERO(nt); ZERO(inflg); ZERO(grvflg);
    ZERO(dtmp1); ZERO(dtmp2); ZERO(delx); ZERO(dely); ZERO(tsetx); ZERO(tsety);
    ZERO(accflg); ZERO(locpar); ZERO(crflg); ZERO(rpar); ZERO(dpar); ZERO(ax); ZERO(ay);
    ZERO(maxa); ZERO(maxj); ZERO(fcplan); ZERO(cplan); ZERO(shipx); ZERO(shipy);
    ZERO(x); ZERO(y); ZERO(ox); ZERO(oy); ZERO(lanflg); ZERO(goflg); ZERO(forflg); ZERO(bacflg);
    ZERO(sphi); ZERO(cphi); ZERO(ftmp1); ZERO(ftmp2); ZERO(locflg);
    ZERO(turnflg); ZERO(dn_count); ZERO(dn_word); ZERO(dsplen); ZERO(cl);
    fop_reset();
    AC = MQ = 0; L = SC = 0;
    st_start();
}

/* ---- st1.s ---- */

void st_start(void)
{
    int i;

    if (!loaded) remember_load();
    pbson = &pbs;                         /* law 13; sys sysloc; dac .pbson */
    quit = 0;
    law(-32); dac(&cplan);                /* -32; dac cplan */
    i = 0;
    do {                                  /* 4: */
        fld(&pww[i]); fmp(&pww[i]);       /* fld; 1:0; fmp; 2:0 */
        law(-1); tad(aexp); dac(&aexp);   /* -1; tad aexp; dac aexp */
        fng(); fad(fpone);                /* fng; fad; fpone */
        fst(&pw[i]);                      /* fst; 3:0 */
        i += 3;                           /* lac 1b; tad d3; dac 1b; dac 2b ... */
    } while (!isz(&cplan));               /* isz cplan; jmp 4b */
    law(LAW(ADDR_DSPL - 1));              /* law dspl-1 */
    cl = DSPL - 1;                        /* dac clistp */
    dac(&lanflg);                         /* dac lanflg */
    dzm(&crflg); dzm(&goflg);             /* dzm crflg; dzm goflg */
    dzm(&pbsint); dzm(&forflg);           /* dzm .pbsint; dzm forflg */
    dzm(&bacflg); dzm(&dspflg);           /* dzm bacflg; dzm dspflg */
    dzm(&locflg[0]); dzm(&locpar);        /* dzm locflg; dzm locpar */
    lac(1); dac(&par);                    /* lac d1; dac par */
    CALL(); dispname();                   /* jms dispname */
    fld(&prsq[3]); fsqrt();               /* fld; prsq+4; sqrt */
    fst(rpar); fst(y); fst(oy);           /* fst; rpar; fst; y; fst; oy */
    fld(fpone); fst(sphi); fst(stheta);   /* fld; fpone; fst; sphi; fst; stheta */
    CALL(); dspsca();                     /* jms dspsca */
    fld(fpzero); fst(x); fst(ox);         /* fld; fpzero; fst; x; fst; ox */
    fst(cphi); fst(ctheta);               /* fst; cphi; fst; ctheta */
    law(LAW(ADDR_DISPLIST));              /* law displist; sys capt */
    dsplen = DSPL + 1;                    /* the display shows the list so far */
}

int st_frame(void)
{
    law(LAW(ADDR_DSPL - 1));              /* loop: law dspl-1 */
    cl = DSPL - 1;                        /* dac clistp */
    CALL(); contrl();                     /* jms contrl */
    if (quit) return 0;
    lac(par); CALL(); absxy();            /* lac par; jms absxy */
    CALL(); shipxy();                     /* jms shipxy */
    lac(goflg); op();                     /* lac goflg; spa */
    if (spa()) {                          /* jmp loop3 */
        fld(fpzero); fst(ax);             /* fld; fpzero; fst; ax */
        fst(ay); fst(maxa);               /* fst; ay; fst; maxa */
        lac(NPLAN);                       /* lac nplan; skp */
        for (;;) {
            tad(DM1); op();               /* loop1: (lac cplan); tad dm1; spa */
            if (!spa()) break;            /* jmp loop2 */
            dac(&cplan);                  /* dac cplan */
            lac(fppar[cplan]);            /* tad fppar; dac fcplan; lac i fcplan */
            dac(&fcplan);                 /* dac fcplan */
            CALL(); updacc();             /* jms updacc */
            CALL(); displa();             /* jms displa */
            lac(cplan); op();             /* lac cplan; sza */
            if (!sza()) { CALL(); updpln(); }   /* jms updpln */
            lac(cplan); and_(7);          /* lac cplan; and o7 */
            if (!sad(7)) {                /* sad o7 */
                CALL(); contrl();         /* jms contrl */
                if (quit) return 0;
            }
            lac(cplan);                   /* jmp loop1 */
        }
        lac(lanflg); op();                /* loop2: lac lanflg; sma */
        if (!sma()) { CALL(); updshp(); } /* jms updshp */
    }
    fld(horizv);                          /* loop3: fld; horizv */
    lac(scale); cma(); op();              /* lac scale; cma */
    tad(vscale); tad(aexp); dac(&aexp);   /* tad vscale; tad aexp; dac aexp */
    CALL();
    if (inscr()) {                        /* jms inscr; jmp loop4 */
        tad(O141577); dac_cl();           /* tad o141577; dac i clistp */
        lac(O164372); dac_cl();           /* lac o164372; dac clistp i */
        cla(); op(); CALL(); dsplanet();  /* cla; jms dsplanet */
    }
    /* loop4: sys time (the original asks the time and does nothing with it) */
    dzm(&displist[DISPCL]);               /* dzm dispcl */
    lac(crflg); op();                     /* lac crflg; sma */
    if (sma()) {                          /* jmp 1f */
        lac(020714);                      /* lac o20714 "CL" */
        dac(&displist[DISPCL]);           /* dac dispcl */
    } else {
        lac(lanflg); op();                /* 1: lac lanflg; sma */
        if (sma()) {                      /* jmp 2f */
            lac(0114);                    /* lac o114 "L" */
            dac(&displist[DISPCL]);       /* dac dispcl */
        }
    }
    lac(DHALT); dac_cl();                 /* 2: lac dhalt; dac i clistp */
    dsplen = cl + 1;
    cycles += 1;                          /* jmp loop */
    return 1;
}

static void contrl(void)
{
    int s;

    lac(*pbson); xor_(pbsint);            /* lac i .pbson; xor .pbsint */
    and_(*pbson); op();                   /* and .pbson i; sna */
    if (sna()) {                          /* jmp noneon */
        lmq();                            /* lmq */
        s = spa(); ral(); op();           /* spa ral */
        if (!s) { quit = 1; return; }     /* sys exit */
        op();
        if (sma()) {                      /* sma; jmp 1f */
            dzm(&goflg);                  /* dzm goflg */
            dzm(&crflg);                  /* dzm crflg */
        }
        lacq(); als(6);                   /* 1: lacq; als 6 */
        s = sma(); ral(); op();           /* sma ral */
        if (s) {                          /* jmp 1f */
            op();
            if (spa()) {                  /* spa; jmp noneon */
                isz(&scale);              /* isz scale; nop */
                CALL(); dspsca();         /* jms dspsca */
            }
        } else {
            op();
            if (sma()) {                  /* 1: sma; jmp noneon */
                law(-1); tad(scale);      /* -1; tad scale */
                dac(&scale);              /* dac scale */
                CALL(); dspsca();         /* jms dspsca */
            }
        }
    }
    dzm(&forflg); dzm(&bacflg);           /* noneon: dzm forflg; dzm bacflg */
    lac(*pbson); dac(&pbsint);            /* lac i .pbson; dac .pbsint */
    als(2); op();                         /* als 2; sma */
    if (sma()) {                          /* jmp 1f */
        lac(DHALT); dac(&forflg);         /* lac dhalt; dac forflg */
        lac(goflg); op();                 /* lac goflg; sma */
        if (!sma()) dzm(&lanflg);         /* dzm lanflg */
    }
    lac(*pbson); als(3); op();            /* 1: lac i .pbson; als 3; sma */
    if (sma()) {                          /* jmp 1f */
        lac(DHALT); dac(&bacflg);         /* lac dhalt; dac bacflg */
        lac(goflg); op();                 /* lac goflg; sma */
        if (!sma()) dzm(&lanflg);         /* dzm lanflg */
    }
    lac(*pbson); als(4); op();            /* 1: lac i .pbson; als 4; sma */
    if (sma()) {                          /* jmp 1f */
        ral(); op();                      /* ral; spa */
        if (!spa()) { RET(); return; }    /* jmp i contrl */
        dzm(&turnflg);                    /* dzm 9f+t; jmp 2f */
    } else {
        ral(); op();                      /* 1: ral; sma */
        if (!sma()) { RET(); return; }    /* jmp i contrl */
        lac(DHALT); dac(&turnflg);        /* lac dhalt; dac 9f+t */
    }
    fld(cphi); fmp(sdphi);                /* 2: fld; cphi; fmp; sdphi */
    lac(turnflg); op();                   /* lac 9f+t; sma */
    if (!sma()) fng();                    /* fng */
    fst(ftmp1);                           /* fst; ftmp1 */
    fld(sphi); fmp(cdphi);                /* fld; sphi; fmp; cdphi */
    fad(ftmp1); fst(ftmp2);               /* fad; ftmp1; fst; ftmp2 */
    fld(sphi); fmp(sdphi);                /* fld; sphi; fmp; sdphi */
    lac(turnflg); op();                   /* lac 9f+t; spa */
    if (!spa()) fng();                    /* fng */
    fst(ftmp1);                           /* fst; ftmp1 */
    fld(cphi); fmp(cdphi);                /* fld; cphi; fmp; cdphi */
    fad(ftmp1); fst(cphi);                /* fad; ftmp1; fst; cphi */
    fld(ftmp2); fst(sphi);                /* fld; ftmp2; fst; sphi */
    RET();                                /* jmp i contrl */
}

static void shipxy(void)
{
    fld(absx); fad(x); fng();             /* fld; absx; fad; x; fng */
    fst(shipx);                           /* fst; shipx */
    fld(absy); fad(y); fng();             /* fld; absy; fad; y; fng */
    fst(shipy);                           /* fst; shipy */
    RET();                                /* jmp i shipxy */
}

/* ---- st2.s ---- */

static void absv(void)
{
    dzm(&absx[0]); dzm(&absx[1]); dzm(&absx[2]);   /* dzm absx ... */
    dzm(&absy[0]); dzm(&absy[1]); dzm(&absy[2]);   /* dzm absy ... */
    for (;;) {
        dac(&absi); op();                 /* 1: dac absi; sna */
        if (sza()) { RET(); return; }     /* jmp i absv */
        /* tad fppar; dac 9f+t */
        CALL(); invert(absi);             /* jms invert */
        fld(ftmp1); fng();                /* fld; ftmp1; fng */
        fad(absx); fst(absx);             /* fad; absx; fst; absx */
        fld(ftmp2); fng();                /* fld; ftmp2; fng */
        fad(absy); fst(absy);             /* fad; absy; fst; absy */
        CALL(); invert(absi);             /* jms invert */
        fld(ftmp1); fad(absx); fst(absx); /* fld; ftmp1; fad; absx; fst; absx */
        fld(ftmp2); fad(absy); fst(absy); /* fld; ftmp2; fad; absy; fst; absy */
        lac(absi);                        /* lac absi; tad ppar; dac 9f+t */
        lac(ppar[absi]);                  /* lac i 9f+t */
        cycles += 1;                      /* jmp 1b */
    }
}

static void invert(word i)
{
    word f;

    lac(fppar[i]); dac(&fcplan);          /* lac i 9f+t; dac fcplan */
    f = fcplan;                           /* tad pww; dac 1f; dac 2f; lac fcplan */
    lac(fcplan); lac(fcplan);             /* tad px; dac 3f; lac fcplan; tad py ... */
    fld(&pww[f]); fng(); fst(&pww[f]);    /* fld; 1:..; fng; fst; 2:.. */
    CALL(); updpln();                     /* jms updpln */
    fld(&px[f]); fst(ftmp1);              /* fld; 3:..; fst; ftmp1 */
    fld(&py[f]); fst(ftmp2);              /* fld; 4:..; fst; ftmp2 */
    RET();                                /* jmp i invert */
}

/* move planet fcplan one step around its orbit (a rotation by pw, pww) */
static void updpln(void)
{
    word f = fcplan;

    lac(fcplan); lmq();                   /* lac fcplan; lmq; tad px; ... */
    lacq(); lacq(); lacq();               /* lacq; tad py; ... lacq; tad pw ... */
    fld(&px[f]); fst(ftmp1);              /* fld; 1:..; fst; ftmp1 */
    fmp(&pw[f]); fst(ftmp2);              /* fmp; 2:..; fst; ftmp2 */
    fld(&py[f]); fmp(&pww[f]); fng();     /* fld; 3:..; fmp; 4:..; fng */
    fad(ftmp2); fst(&px[f]);              /* fad; ftmp2; fst; 5:.. */
    fld(&py[f]); fmp(&pw[f]);             /* fld; 6:..; fmp; 7:.. */
    fst(ftmp2);                           /* fst; ftmp2 */
    fld(ftmp1); fmp(&pww[f]);             /* fld; ftmp1; fmp; 8:.. */
    fad(ftmp2); fst(&py[f]);              /* fad; ftmp2; fst; 0:.. */
    RET();                                /* jmp updpln i */
}

/* gravity of planet cplan on the ship; landing and crashing */
static void updacc(void)
{
    word f;

    lac(cplan);                           /* lac cplan */
    if (!sad(par)) goto upda2;            /* sad par; jmp upda2 */
    CALL(); absxy();                      /* jms absxy */
    fld(absx); fad(shipx);                /* fld; absx; fad; shipx; jmp 1f */
    goto u1;
upda2:
    fld(x); fng();                        /* upda2: fld; x; fng */
u1:
    fst(absx); fmp(absx); fst(ftmp1);     /* 1: fst; absx; fmp; absx; fst; ftmp1 */
    lac(cplan);                           /* lac cplan */
    if (sad(par)) {                       /* sad par; jmp 1f */
        fld(absy); fad(shipy);            /* fld; absy; fad; shipy; jmp 2f */
    } else {
        fld(y); fng();                    /* 1: fld; y; fng */
    }
    fst(absy); fmp(absy); fad(ftmp1);     /* 2: fst; absy; fmp; absy; fad; ftmp1 */
    fst(dtmp1); fsqrt(); fst(dpar);       /* fst; dtmp1; sqrt; fst; dpar */
    lac(cplan);                           /* lac cplan */
    if (sad(par)) goto upda5;             /* sad par; skp; jmp upda5 */
    op();
    fld(ox); fng(); fad(x); fst(ftmp1);   /* fld; ox; fng; fad; x; fst; ftmp1 */
    fmp(y); fst(horizv);                  /* fmp; y; fst; horizv */
    fld(y); fng(); fad(oy); fst(ftmp2);   /* fld; y; fng; fad; oy; fst; ftmp2 */
    fmp(x); fad(horizv); fdv(dpar);       /* fmp; x; fad; horizv; fdv; dpar */
    fst(horizv);                          /* fst; horizv */
    fld(dpar); fcp(rpar); op();           /* fld; dpar; fcp; rpar; sma */
    if (!sma()) goto upda5;               /* jmp upda5 */
    lac(lanflg); op();                    /* lac lanflg; spa */
    if (!spa()) goto upda5;               /* jmp upda5 */
    fld(ftmp1); fmp(ftmp1); fst(ftmp1);   /* fld; ftmp1; fmp; ftmp1; fst; ftmp1 */
    fld(ftmp2); fmp(ftmp2); fad(ftmp1);   /* fld; ftmp2; fmp; ftmp2; fad; ftmp1 */
    fcp(crash); op();                     /* fcp; crash; spa */
    if (spa()) {                          /* jmp 1f */
        lac(DHALT); dac(&goflg);          /* lac dhalt; dac goflg */
        dac(&crflg);                      /* dac crflg */
    }
    lac(DHALT); dac(&lanflg);             /* 1: lac dhalt; dac lanflg */
    fld(rpar); fdv(dpar); fst(ftmp1);     /* fld; rpar; fdv; dpar; fst; ftmp1 */
    fmp(x); fst(x); fst(ox);              /* fmp; x; fst; x; fst; ox */
    fld(ftmp1); fmp(y); fst(y); fst(oy);  /* fld; ftmp1; fmp; y; fst; y; fst; oy */
    lac(par); CALL(); absxy();            /* lac par; jms absxy */
    CALL(); shipxy();                     /* jms shipxy */
    goto upda2;                           /* jmp upda2 */
upda5:
    fcp(fardst); op();                    /* upda5: fcp; fardst; spa */
    if (spa()) {                          /* jmp 1f */
        lac(cplan); op();                 /* lac cplan; sna */
        if (sna()) {                      /* jmp 1f */
            lac(DHALT); dac(&grvflg);     /* lac dhalt; dac grvflg */
            RET(); return;                /* jmp i updacc */
        }
    }
    dzm(&grvflg);                         /* 1: dzm grvflg */
    f = fcplan; lac(fcplan);              /* lac fcplan; tad accl; dac 1f */
    fld(&accl[f]); fdv(dtmp1);            /* fld; 1:..; fdv; dtmp1 */
    fcp(maxa); op();                      /* fcp; maxa; spa */
    if (spa()) {                          /* jmp 2f */
        fst(maxa);                        /* fst; maxa */
        lac(cplan); dac(&maxj);           /* lac cplan; dac maxj */
    }
    fdv(dpar); fst(ftmp1);                /* 2: fdv; dpar; fst; ftmp1 */
    fmp(absx); fad(ax); fst(ax);          /* fmp; absx; fad; ax; fst; ax */
    fld(ftmp1); fmp(absy);                /* fld; ftmp1; fmp; absy */
    fad(ay); fst(ay);                     /* fad; ay; fst; ay */
    RET();                                /* jmp i updacc */
}

/* ---- st3.s ---- */

/* move the ship one step: thrust, gravity, and the change of planet */
static void updshp(void)
{
    word f;

    lac(forflg); op();                    /* lac forflg; spa */
    if (spa()) {                          /* jmp .+4 */
        lac(bacflg); op();                /* lac bacflg; sma */
        if (!sma()) goto u3;              /* jmp 3f */
    }
    fld(ascale);                          /* fld; ascale */
    lac(forflg); op();                    /* lac forflg; sma */
    if (!sma()) goto u1;                  /* jmp 1f */
    lac(bacflg); op();                    /* lac bacflg; sma */
    if (!sma()) goto u1b;                 /* jmp 1f+1 */
    fld(fpzero);                          /* fld; fpzero; jmp 2f */
    goto u2;
u1:
    fng();                                /* 1: fng */
u1b:
    lac(scale); tad(aexp); dac(&aexp);    /* lac scale; tad aexp; dac aexp */
    lac(forflg); op();                    /* lac forflg; sma */
    if (!sma()) goto ufng;                /* jmp .+3, to a jmp .+3 */
u2:
    lac(accflg); op();                    /* 2: lac accflg; sma */
    if (sma()) fad(maxa);                 /* jmp .+3; fad; maxa */
ufng:
    fng(); fst(ftmp1);                    /* fng; fst; ftmp1 */
    fmp(ctheta); fad(ax); fst(ax);        /* fmp; ctheta; fad; ax; fst; ax */
    fld(ftmp1); fmp(stheta);              /* fld; ftmp1; fmp; stheta */
    fad(ay); fst(ay);                     /* fad; ay; fst; ay */
u3:
    fld(ox); fng(); fad(ax); fst(ftmp1);  /* 3: fld; ox; fng; fad; ax; fst; ftmp1 */
    fld(x); lac(aexp); tad(1);            /* fld; x; lac aexp; tad d1 */
    dac(&aexp); fad(ftmp1); fst(ftmp1);   /* dac aexp; fad; ftmp1; fst; ftmp1 */
    fld(x); fst(ox);                      /* fld; x; fst; ox */
    fld(ftmp1); fst(x);                   /* fld; ftmp1; fst; x */
    fld(oy); fng(); fad(ay); fst(ftmp1);  /* fld; oy; fng; fad; ay; fst; ftmp1 */
    fld(y); lac(aexp); tad(1);            /* fld; y; lac aexp; tad d1 */
    dac(&aexp); fad(ftmp1); fst(ftmp1);   /* dac aexp; fad; ftmp1; fst; ftmp1 */
    fld(y); fst(oy);                      /* fld; y; fst; oy */
    fld(ftmp1); fst(y);                   /* fld; ftmp1; fst; y */
    lac(par);                             /* lac par */
    if (!sad(maxj)) { RET(); return; }    /* sad maxj; jmp i updshp */
    CALL(); absxy();                      /* jms absxy */
    CALL(); shipxy();                     /* jms shipxy */
    lac(par); CALL(); absv();             /* lac par; jms absv */
    fld(ox); fng(); fad(x); fad(absx);    /* fld; ox; fng; fad; x; fad; absx */
    fst(ox);                              /* fst; ox */
    fld(oy); fng(); fad(y); fad(absy);    /* fld; oy; fng; fad; y; fad; absy */
    fst(oy);                              /* fst; oy */
    lac(maxj); dac(&par);                 /* lac maxj; dac par */
    CALL(); absv();                       /* jms absv */
    fld(ox); fng(); fad(absx); fst(ox);   /* fld; ox; fng; fad; absx; fst; ox */
    fld(oy); fng(); fad(absy); fst(oy);   /* fld; oy; fng; fad; absy; fst; oy */
    lac(par); CALL(); absxy();            /* lac par; jms absxy */
    fld(absx); fad(shipx); fng();         /* fld; absx; fad; shipx; fng */
    fst(x); fad(ox); fst(ox);             /* fst; x; fad; ox; fst; ox */
    fld(absy); fad(shipy); fng();         /* fld; absy; fad; shipy; fng */
    fst(y);                               /* fst; y */
    fad(oy); fst(oy);                     /* fadins: fad; oy; fst; oy */
    lac(par);                             /* lac par; tad fppar; dac 1f */
    f = fppar[par]; lac(f);               /* lac i 1f; tad prsq; dac 1f */
    fld(&prsq[f]); fsqrt();               /* fld; 1:..; sqrt */
    fst(rpar);                            /* fst; rpar */
    CALL(); dspsca();                     /* jms dspsca */
    lac(par); CALL(); dispname();         /* lac par; jms dispname */
    RET();                                /* jmp i updshp */
}

/* Is -FAC on the screen? If so, return 1 (the original skips on return)
 * with AC = -FAC - 385, ready to be added to a display instruction. */
static int inscr(void)
{
    fng(); fix();                         /* fng; fix */
    tad(383); op();                       /* tad d383; spa */
    if (!spa()) { RET(); return 0; }      /* jmp i inscr */
    tad(DM768); op();                     /* tad dm768; sma */
    if (!sma()) { RET(); return 0; }      /* jmp i inscr */
    cycles += 2;                          /* isz inscr */
    RET(); return 1;                      /* jmp i inscr */
}

/* absx, absy = position of planet AC relative to the sun: the sum of the
 * positions along its chain of orbits. The original rewrites its own "fad"
 * into a "fld" for the first link of the chain. */
static void absxy(void)
{
    int first;
    word f;

    op();
    if (sza()) {                          /* sna; jmp 7f */
        dzm(&absx[0]); dzm(&absx[1]);     /* 7: dzm absx ... */
        dzm(&absx[2]);
        dzm(&absy[0]); dzm(&absy[1]);     /* dzm absy ... */
        dzm(&absy[2]);
        RET(); return;                    /* jmp i absxy */
    }
    lmq();                                /* lmq */
    first = 1;                            /* lac fldins; dac 2f-1; dac 4f-1 */
    lacq();                               /* lacq */
    for (;;) {
        dac(&absi); op();                 /* 1: dac absi; sna */
        if (sza()) { RET(); return; }     /* jmp i absxy */
        f = fppar[absi]; lac(f);          /* tad fppar; dac 9f+t; lac i 9f+t */
        fld(absx);                        /* 5: tad px; dac 2f; fldins: fld; absx */
        if (first) fld(&px[f]);           /* fld; 2:..  (first time) */
        else fad(&px[f]);                 /* fad; 2:.. */
        fst(absx);                        /* fst; absx */
        lac(f);                           /* lac i 9f+t */
        fld(absy);                        /* 6: tad py; dac 4f; fld; absy */
        if (first) fld(&py[f]);           /* fld; 4:..  (first time) */
        else fad(&py[f]);                 /* fad; 4:.. */
        fst(absy);                        /* fst; absy */
        first = 0;                        /* lac fadins; dac 2b-1; dac 4b-1 */
        lac(absi);                        /* lac absi; tad ppar; dac 9f+t */
        lac(ppar[absi]);                  /* lac i 9f+t */
        cycles += 1;                      /* jmp 1b */
    }
}

/* ---- st4.s ---- */

/* draw planet cplan: its center, its name if near, its circle */
static void displa(void)
{
    lac(locpar);                          /* lac locpar */
    if (!sad(cplan)) {                    /* sad cplan; skp; jmp 2f */
        op();
        lac(locflg[0]); op();             /* lac locflg; sma */
        if (sma()) {                      /* jmp 1f */
            fld(cphi); fmp(absy);         /* fld; cphi; fmp; absy */
            fst(ftmp1);                   /* fst; ftmp1 */
            fld(sphi); fmp(absx);         /* fld; sphi; fmp; absx */
            fad(ftmp1); fdv(dpar);        /* fad; ftmp1; fdv; dpar */
            fst(stheta);                  /* fst; stheta */
            fld(sphi); fmp(absy); fng();  /* fld; sphi; fmp; absy; fng */
            fst(ftmp1);                   /* fst; ftmp1 */
            fld(cphi); fmp(absx);         /* fld; cphi; fmp; absx */
            fad(ftmp1); fdv(dpar);        /* fad; ftmp1; fdv; dpar */
            fst(ctheta);                  /* fst; ctheta; jmp 2f */
        } else {
            fld(sphi); fst(stheta);       /* 1: fld; sphi; fst; stheta */
            fld(cphi); fst(ctheta);       /* fld; cphi; fst; ctheta */
        }
    }
    fld(absx); sfmp(ctheta);              /* 2: fld; absx; sfmp; ctheta */
    fst(ftmp1);                           /* fst; ftmp1 */
    fld(absy); sfmp(stheta);              /* fld; absy; sfmp; stheta */
    fad(ftmp1);                           /* fad; ftmp1 */
    lac(aexp); cma(); op(); tad(scale);   /* lac aexp; cma; tad scale */
    cma(); op(); dac(&aexp);              /* cma; dac aexp */
    fst(spy);                             /* fst; spy */
    dzm(&inflg);                          /* dzm inflg */
    CALL();
    if (inscr()) {                        /* jms inscr; jmp 1f */
        tad(O145777); dac_cl();           /* tad o145777; dac clistp i */
        CALL(); rotx();                   /* jms rotx */
        lac(DHALT); dac(&inflg);          /* lac dhalt; dac inflg */
        CALL();
        if (inscr()) {                    /* jms inscr; jmp 1f */
            tad(O161577); dac_cl();       /* tad o161577; dac i clistp */
            lac(cplan); CALL();           /* lac cplan */
            dsplanet();                   /* jms dsplanet */
        }
    }
    CALL(); drcirc();                     /* 1: jms drcirc */
    RET();                                /* jmp i displa */
}

static void rotx(void)
{
    fld(absx); sfmp(stheta);              /* fld; absx; sfmp; stheta */
    fst(ftmp1);                           /* fst; ftmp1 */
    fld(absy); sfmp(ctheta); fng();       /* fld; absy; sfmp; ctheta; fng */
    fad(ftmp1);                           /* fad; ftmp1 */
    lac(aexp); cma(); op(); tad(scale);   /* lac aexp; cma; tad scale */
    cma(); op(); dac(&aexp);              /* cma; dac aexp */
    fst(spx);                             /* fst; spx */
    RET();                                /* jmp i rotx */
}

/* Draw the planet's circle as short vectors, from (setx, sety) one way
 * round. Returns 1 if it left the screen (the original skips on return). */
static int surf(void)
{
    law(-1); tad(setx); cma(); op();      /* -1; tad setx; cma */
    dac(&tsetx);                          /* dac tsetx */
    lac(setx); tad(O141577); dac_cl();    /* lac setx; tad o141577; dac i clistp */
    law(-1); tad(sety); cma(); op();      /* -1; tad sety; cma */
    dac(&tsety);                          /* dac tsety */
    lac(sety); tad(O165777); dac_cl();    /* lac sety; tad o165777; dac clistp i */
    lac(narcs); dac(&nt);                 /* lac narcs; dac nt */
    fld(wx); fst(twx);                    /* fld; wx; fst; twx */
    fld(wy); fst(twy);                    /* fld; wy; fst; twy */
    fld(v); fng(); fst(v);                /* fld; v; fng; fst; v */
    do {
        fld(v); sfmp(twy); fng();         /* 2: fld; v; sfmp; twy; fng */
        fst(ftmp1);                       /* fst; ftmp1 */
        fld(vv); sfmp(twx); fad(ftmp1);   /* fld; vv; sfmp; twx; fad; ftmp1 */
        fst(ftmp2);                       /* fst; ftmp2 */
        fld(v); sfmp(twx); fst(ftmp1);    /* fld; v; sfmp; twx; fst; ftmp1 */
        fld(vv); sfmp(twy); fad(ftmp1);   /* fld; vv; sfmp; twy; fad; ftmp1 */
        fst(twy); fad(spy);               /* fst; twy; fad; spy */
        CALL();
        if (!inscr()) goto off;           /* jms inscr; jmp 1f */
        tad(tsety); dac(&dely);           /* tad tsety; dac dely */
        cma(); op(); tad(1);              /* cma; tad d1 */
        tad(tsety); dac(&tsety);          /* tad tsety; dac tsety */
        fld(ftmp2); fst(twx); fad(spx);   /* fld; ftmp2; fst; twx; fad; spx */
        CALL();
        if (!inscr()) goto off;           /* jms inscr; jmp 1f */
        tad(tsetx); dac(&delx);           /* tad tsetx; dac delx */
        cma(); op(); tad(1);              /* cma; tad d1 */
        tad(tsetx); dac(&tsetx);          /* tad tsetx; dac tsetx */
        lac(delx); op();                  /* lac delx; sma */
        if (sma()) {                      /* jmp .+3 */
            cma(); op(); tad(041);        /* cma; tad o41 */
        }
        alss(6); dac(&delx);              /* alss 6; dac delx */
        lac(dely); op();                  /* lac dely; sma */
        if (sma()) {                      /* jmp .+3 */
            cma(); op(); tad(041);        /* cma; tad o41 */
        }
        tad(delx); tad(O220000);          /* tad delx; tad o220000 */
        dac_cl();                         /* dac i clistp */
    } while (!isz(&nt));                  /* isz nt; jmp 2b */
    RET(); return 0;                      /* jmp i surf */
off:
    cycles += 2;                          /* 1: isz surf */
    RET(); return 1;                      /* jmp i surf */
}

/* draw the circle of planet fcplan, if it is big enough on the screen */
static void drcirc(void)
{
    word f;

    lac(grvflg); op();                    /* lac grvflg; spa */
    if (!spa()) { RET(); return; }        /* jmp i drcirc */
    f = fcplan; lac(fcplan);              /* lac fcplan; tad prsq; dac .+2 */
    fld(&prsq[f]); fsqrt();               /* fld; ..; sqrt */
    lac(aexp); cma(); op(); tad(scale);   /* lac aexp; cma; tad scale */
    cma(); op(); dac(&aexp);              /* cma; dac aexp */
    fst(dtmp1);                           /* fst; dtmp1 */
    fcp(thrs); op();                      /* fcp; thrs; spa */
    if (!spa()) { RET(); return; }        /* jmp i drcirc */
    fng();                                /* fng */
    lac(dpar[0]); cma(); op();            /* lac dpar; cma */
    tad(scale); cma(); op();              /* tad scale; cma */
    dac(&dpar[0]);                        /* dac dpar */
    fad(dpar);                            /* fad; dpar */
    sfdv(dpar);                           /* sfdv; dpar */
    fst(dtmp2);                           /* fst; dtmp2 */
    sfmp(spy); fst(wy);                   /* sfmp; spy; fst; wy */
    CALL();
    if (!inscr()) { RET(); return; }      /* jms inscr; jmp i drcirc */
    dac(&sety);                           /* dac sety */
    lac(inflg); op();                     /* lac inflg; sma */
    if (!sma()) { CALL(); rotx(); }       /* jms rotx */
    fld(dtmp2); sfmp(spx); fst(wx);       /* fld; dtmp2; sfmp; spx; fst; wx */
    CALL();
    if (!inscr()) { RET(); return; }      /* jms inscr; jmp i drcirc */
    dac(&setx);                           /* dac setx */
    fld(spy); fng(); fad(wy); fst(wy);    /* fld; spy; fng; fad; wy; fst; wy */
    fld(spx); fng(); fad(wx); fst(wx);    /* fld; spx; fng; fad; wx; fst; wx */
    fld(dtmp1); sfmp(pid10);              /* fld; dtmp1; sfmp; pid10 */
    fcp(f400); op();                      /* fcp; f400; spa */
    if (spa()) {                          /* jmp 1f */
        lac(400); dac(&narcs);            /* lac d400; dac narcs; jmp 2f */
    } else {
        fix(); tad(DM20); op();           /* 1: fix; tad dm20; spa */
        if (!spa()) cla();                /* cla */
        tad(20); dac(&narcs);             /* tad d20; dac narcs */
        flt();                            /* flt */
    }
    fst(dtmp1);                           /* 2: fst; dtmp1 */
    law(-1); tad(narcs); cma(); op();     /* -1; tad narcs; cma */
    dac(&narcs);                          /* dac narcs */
    fld(f2pi); sfdv(dtmp1); fst(v);       /* fld; f2pi; sfdv; dtmp1; fst; v */
    sfmp(v);                              /* sfmp; v */
    law(-1); tad(aexp); dac(&aexp);       /* -1; tad aexp; dac aexp */
    fng(); fad(fpone); fst(vv);           /* fng; fad; fpone; fst; vv */
    lac(O40004); dac_cl();                /* lac o40004; dac i clistp */
    CALL();
    if (!surf()) { RET(); return; }       /* jms surf; jmp i drcirc */
    CALL();
    if (!surf()) { RET(); return; }       /* jms surf; jmp i drcirc */
    RET();                                /* jmp i drcirc */
}

/* ---- st5.s ---- */

/* the dot at the center of planet AC */
static void dsplanet(void)
{
    word i = AC;

    lac(points[i]); dac_cl();             /* tad points; dac 9f+t; lac i 9f+t; dac i clistp */
    lac(0246256); dac_cl();               /* lac o246256; dac i clistp */
    lac(0253052); dac_cl();               /* lac o253052; dac i clistp */
    lac(0246036); dac_cl();               /* lac o246036; dac i clistp */
    RET();                                /* jmp dsplanet i */
}

/* copy the name of planet AC into the display list, one character a word */
static void dispname(void)
{
    const word *p8;
    int p9;

    p8 = names[AC] - 1;                   /* tad names; dac 9f+t; lac i 9f+t */
    L ^= 1; cycles += 2;                  /* tad dm1; dac 8 (an address - 1 carries) */
    p9 = NAMEDSP - 1;                     /* law namedsp-1; dac 9 */
    law(-10); dac(&dn_count);             /* -10; dac 9f+t */
    for (;;) {
        lac(*++p8); op();                 /* 1: lac i 8; sna */
        if (sza()) goto fill;             /* jmp 2f */
        dac(&dn_word);                    /* dac 9f+t+1 */
        lrss(9);                          /* lrss 9 */
        displist[++p9] = AC; cycles += 3; /* dac i 9 */
        if (isz(&dn_count)) {             /* isz 9f+t; skp */
            RET(); return;                /* jmp i dispname */
        }
        op();
        lac(dn_word); and_(0177); op();   /* lac 9f+t+1; and o177; sna */
        if (sza()) goto fill;             /* jmp 2f */
        displist[++p9] = AC; cycles += 3; /* dac i 9 */
        if (isz(&dn_count)) {             /* isz 9f+t; jmp 1b */
            RET(); return;                /* jmp i dispname */
        }
        cycles += 1;
    }
fill:
    do {
        displist[++p9] = 0; cycles += 3;  /* 2: dzm i 9 */
    } while (!isz(&dn_count));            /* isz 9f+t; jmp 2b */
    RET();                                /* jmp i dispname */
}

/* the zoom as text: sign and two digits */
static void dspsca(void)
{
    lac(scale); op();                     /* lac scale; sma */
    if (sma()) {                          /* jmp 1f */
        lac(055); dac(&displist[DSSCA]);  /* lac o55 "-"; dac dssca */
        law(-1); tad(scale); cma(); op(); /* -1; tad scale; cma; jmp 2f */
    } else {
        lac(053); dac(&displist[DSSCA]);  /* 1: lac o53 "+"; dac dssca */
        lac(scale);                       /* lac scale */
    }
    cll(); op(); idiv(10);                /* 2: cll; idiv; 10 */
    tad(060); dac(&displist[DSSCA + 2]);  /* tad o60; dac dssca+2 */
    lacq(); tad(060);                     /* lacq; tad o60 */
    dac(&displist[DSSCA + 1]);            /* dac dssca+1 */
    RET();                                /* jmp i dspsca */
}
