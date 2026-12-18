/*
 * fop.c - the floating point package of Space Travel, translated from fop.s.
 *
 * This is a line by line translation. Each statement is one PDP-7
 * instruction of the original (shown in the comment on the right), so the
 * results are the same, bit for bit, as on the 1969 machine, including
 * its rounding and its small quirks. The code below keeps those quirks on
 * purpose; where one matters, a comment explains it.
 *
 * Some original routines change their own instructions while they run
 * ("dac 1f" stores into the operand word of a later multiply). Here those
 * operand words are local variables named after their labels (op1, op2...).
 *
 * The link: every routine that takes an argument starts by computing the
 * argument's address minus 1 with "tad", and that addition always carries,
 * which complements the link. Some routines later rotate the link into
 * their result (fdv uses it as the lowest bit of the divisor), so the link
 * is carried through exactly, as on the real machine.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "fop.h"

/* variables of fop.s */
word aexp, ams, ans;           /* the floating accumulator (FAC) */
static word hexp, hms, hls;    /* the argument, split by garg */
static word tmp, ce10, asign, rsign;

#define O400000 0400000u
#define O377777 0377777u
#define O200000 0200000u
#define O400001 0400001u
#define O640500 0640500u
#define O660500 0660500u
#define O660522 0660522u
#define O777743 0777743u
#define DM18 ((word)-18 & DMASK)
#define OM60 ((word)-060 & DMASK)
#define OM56 ((word)-056 & DMASK)

/* "-1; tad <address>": the address of any argument is at least 1, so the sum
 * always carries and complements the link. */
static void tad_address_minus_1(void)
{
    L ^= 1;
    cycles += 3;
}

/* garg: split the argument into hexp/hms/hls and the signs into
 * asign (sign of FAC) and rsign (sign of FAC xor sign of argument). */
static void garg(const word *a)
{
    cycles += 2;                          /* jms garg */
    tad_address_minus_1();                /* tad dm1; dac 8 */
    lac(a[0]); dac(&hexp);                /* lac i 8; dac hexp */
    lac(a[1]); lmq();                     /* lac i 8; lmq */
    and_(O377777); dac(&hms);             /* and o377777; dac hms */
    lac(a[2]); dac(&hls);                 /* lac i 8; dac hls */
    lacq(); xor_(ams); and_(O400000);     /* lacq; xor ams; and o400000 */
    dac(&rsign);                          /* dac rsign */
    lac(ams); and_(O400000); dac(&asign); /* lac ams; and o400000; dac asign */
    lac(ams); and_(O377777); dac(&ams);   /* lac ams; and o377777; dac ams */
    cycles += 3;                          /* jmp i q */
}

/* the cost of "jms x; arg" and of "jmp i q" at the end */
#define CALL() (cycles += 2)
#define RET()  (cycles += 3)

void fmp(const word *a)
{
    word op1 = 0, op3 = 0, op4 = 0;
    int s;

    CALL();
    garg(a);                              /* lac i q; garg; isz q */
    law(-1); tad(aexp); tad(hexp);        /* -1; tad aexp; tad hexp */
    dac(&aexp);                           /* dac aexp */
    lac(ans); lmq(); lac(ams);            /* lac ans; lmq; lac ams */
    s = sna(); cll(); op();               /* sna cll */
    if (!s) goto zero;                    /* jmp 2f */
    lls(1); dac(&op3); dac(&op4);         /* lls 1; dac 3f; dac 4f */
    lacq(); dac(&op1);                    /* lacq; dac 1f */
    lac(hls); lmq(); lac(hms);            /* lac hls; lmq; lac hms */
    s = sna(); cll(); op();               /* sna cll */
    if (!s) goto zero;                    /* jmp 2f */
    lls(1); dac(&hms);                    /* lls 1; dac hms */
    lacq(); dac(&hls);                    /* lacq; dac hls */
    lac(hms); mul(op1);                   /* lac hms; mul; 1:0 */
    dac(&ans); lacq(); dac(&ce10);        /* dac ans; lacq; dac ce10 */
    lac(hls); mul(op3);                   /* lac hls; mul; 3:0 */
    dac(&ams); lacq(); tad(ce10);         /* dac ams; lacq; tad ce10 */
    glk(); op(); dzm(&ce10); tad(ams);    /* glk; dzm ce10; tad ams */
    /* ce10 counts carries and stays at most 3, so the isz never skips */
    s = szl(); cll(); op();               /* szl cll */
    if (!s) isz(&ce10);                   /* isz ce10 */
    tad(ans);                             /* tad ans */
    s = szl(); cll(); op();               /* szl cll */
    if (!s) isz(&ce10);                   /* isz ce10 */
    dac(&ans);                            /* dac ans */
    lac(hms); mul(op4);                   /* lac hms; mul; 4:0 */
    dac(&ams); lacq(); tad(ans);          /* dac ams; lacq; tad ans */
    s = szl(); cll(); op();               /* szl cll */
    if (!s) isz(&ce10);                   /* isz ce10 */
    lmq(); lac(ce10); tad(ams);           /* lmq; lac ce10; tad ams */
    op();
    if (sma()) {                          /* sma; jmp 5f */
        isz(&aexp);                       /* isz aexp; nop */
        lrs(1);                           /* lrs 1 */
    }
    xor_(rsign); dac(&ams);               /* 5: xor rsign; dac ams */
    lacq(); dac(&ans);                    /* lacq; dac ans */
    RET(); return;                        /* jmp i q */
zero:
    dzm(&aexp); dzm(&ams); dzm(&ans);     /* 2: dzm aexp; dzm ams; dzm ans */
    RET();                                /* jmp i q */
}

void fdv(const word *a)
{
    word op2 = 0, op3 = 0, op4 = 0, op5 = 0;
    int s;

    CALL();
    garg(a);                              /* lac i q; garg; isz q */
    lac(hms); op();                       /* lac hms; sna */
    if (sza()) fop_fault("fdv: division by zero");   /* sys save */
    /* the link (complemented by garg) becomes the lowest bit of the divisor */
    ral(); op();                          /* ral */
    dac(&op2); dac(&op3); dac(&op4);      /* dac 2f; dac 3f; dac 4f */
    law(-1); tad(hexp); cma(); op();      /* -1; tad hexp; cma */
    tad(aexp); dac(&aexp);                /* tad aexp; dac aexp */
    lac(ans); lmq(); lac(ams);            /* lac ans; lmq; lac ams */
    s = sna(); cll(); op();               /* sna cll */
    if (!s) goto r8;                      /* jmp 8f */
    div_(op2);                            /* div; 2:0 */
    op();
    if (snl()) fop_fault("fdv: overflow");   /* szl; sys save */
    dac(&ce10); lacq(); dac(&op5);        /* dac ce10; lacq; dac 5f */
    lac(ce10); frdiv(op3);                /* lac ce10; frdiv; 3:0 */
    op();
    if (snl()) fop_fault("fdv: overflow");   /* szl; sys save */
    lacq(); dac(&ce10);                   /* lacq; dac ce10 */
    lac(hls); and_(O377777);              /* lac hls; and o377777 */
    frdiv(op4);                           /* frdiv; 4:0 */
    op();
    if (snl()) fop_fault("fdv: overflow");   /* szl; sys save */
    lacq(); dac(&op2);                    /* lacq; dac 2b */
    s = spa(); cla(); op();               /* spa cla */
    if (!s) law(-1);                      /* -1 */
    tad(op2); cll(); op();                /* tad 2b; cll */
    mul(op5);                             /* mul; 5:0 */
    dzm(&op2);                            /* dzm 2b */
    op();
    if (!spa()) isz(&op2);                /* spa; isz 2b */
    lls(1); dac(&op3); lacq();            /* lls 1; dac 3b; lacq */
    op();
    if (!spa()) {                         /* spa */
        /* isz 3b skips the skp when 3b wraps to zero; then isz 2b runs
         * (2b is at most 1 here, so that isz never skips) */
        if (isz(&op3))                    /* isz 3b */
            isz(&op2);                    /* isz 2b */
        else
            op();                         /* skp */
    } else {
        op();                             /* skp */
    }
    lac(ce10); lmq(); lac(op3);           /* lac ce10; lmq; lac 3b */
    op();
    if (sna()) {                          /* sna; jmp 6f */
        cma(); op(); tad(1);              /* cma; tad d1 */
        stl(); op(); tad(ce10); lmq();    /* stl; tad ce10; lmq */
        op();
        if (snl()) isz(&op2);             /* szl; isz 2b */
    }
    lac(op2); op();                       /* 6: lac 2b; sma */
    if (!sma()) tad(1);                   /* tad d1 */
    tad(op5);                             /* tad 5b */
    s = sma(); cll(); op();               /* sma cll */
    if (s) {                              /* jmp 7f */
        lrs(1);                           /* lrs 1 */
        isz(&aexp);                       /* isz aexp; nop */
    }
    xor_(rsign); dac(&ams);               /* 7: xor rsign; dac ams */
    lacq(); dac(&ans);                    /* lacq; dac ans */
    RET(); return;                        /* jmp i q */
r8:
    dzm(&aexp); dzm(&ams);                /* 8: dzm aexp; dzm ams */
    RET();                                /* jmp i q */
}

/* "6:" of fad: exchange the FAC and the argument */
static void fad_swap(void)
{
    cycles += 2;                          /* jms 6f */
    lac(ans); lmq(); lac(hls); dac(&ans); /* lac ans; lmq; lac hls; dac ans */
    lacq(); dac(&hls);                    /* lacq; dac hls */
    lac(ams); lmq(); lac(hms); dac(&ams); /* lac ams; lmq; lac hms; dac ams */
    lacq(); dac(&hms);                    /* lacq; dac hms */
    lac(hexp); lmq(); lac(aexp);          /* lac hexp; lmq; lac aexp */
    dac(&hexp); lacq(); dac(&aexp);       /* dac hexp; lacq; dac aexp */
    cycles += 3;                          /* jmp i 6b */
}

void fad(const word *a)
{
    word op1;
    int s;

    CALL();
    garg(a);                              /* lac i q; garg; isz q */
    lac(hms); op();                       /* lac hms; sna */
    if (sza()) goto f4;                   /* jmp 4f */
    lac(ams); op();                       /* lac ams; sna */
    if (sza()) {                          /* jmp 8f */
        fad_swap();                       /* 8: jms 6f */
        goto f4;                          /* jmp 4b */
    }
f7:
    lac(aexp); cma(); op(); tad(hexp);    /* 7: lac aexp; cma; tad hexp */
    op();
    if (!sma()) {                         /* sma; jmp 5f */
        fad_swap();                       /* 5: jms 6f */
        lac(rsign); xor_(asign);          /* lac rsign; xor asign */
        dac(&asign);                      /* dac asign */
        goto f7;                          /* jmp 7b */
    }
    dac(&ce10); tad(34);                  /* dac ce10; tad d34 */
    s = spa(); cla(); op();               /* spa cla */
    if (!s) goto f0;                      /* jmp 0f */
    lac(ce10); cma(); op(); tad(1);       /* lac ce10; cma; tad d1 */
    xor_(O640500); dac(&op1);             /* xor o640500; dac 1f */
    lac(hls); lmq(); lac(hms); cll(); op();  /* lac hls; lmq; lac hms; cll */
    eae(op1, 0);                          /* 1: lrs 0 (made lrs n above) */
    dac(&hms); lacq(); dac(&hls);         /* dac hms; lacq; dac hls */
    lac(rsign); op();                     /* lac rsign; sma */
    if (sma()) {                          /* jmp 2f */
        lac(hls); cll(); cma(); op();     /* lac hls; cll cma */
        tad(1); dac(&hls);                /* tad d1; dac hls */
        lac(hms); s = szl(); cma(); op(); /* lac hms; szl cma */
        if (!s) tad(1);                   /* tad d1 */
        dac(&hms);                        /* dac hms */
    }
    lac(ams); rcr(); op(); dac(&ams);     /* 2: lac ams; rcr; dac ams */
    lac(ans); rar(); op(); cll(); op();   /* lac ans; rar; cll */
    tad(hls); dac(&ans);                  /* tad hls; dac ans */
    glk(); op(); tad(ams); tad(hms);      /* glk; tad ams; tad hms */
    dac(&ams); op();                      /* dac ams; sma */
    if (sma()) {                          /* jmp 3f */
        lac(ans); cma(); cll(); op();     /* lac ans; cma cll */
        tad(1); dac(&ans);                /* tad d1; dac ans */
        lac(ams); s = szl(); cma(); op(); /* lac ams; szl cma */
        if (!s) tad(1);                   /* tad d1 */
        dac(&ams);                        /* dac ams */
        lac(O400000);                     /* lac o400000 */
    }
    isz(&aexp);                           /* 3: isz aexp; nop */
f0:
    xor_(asign); and_(O400000);           /* 0: xor asign; and o400000 */
    dac(&rsign);                          /* dac rsign */
    fno();                                /* fno */
f4:
    lac(ams); xor_(rsign); dac(&ams);     /* 4: lac ams; xor rsign; dac ams */
    RET();                                /* jmp i q */
}

void fno(void)
{
    int s;

    CALL();
    lac(ans);                             /* lac ans */
    if (sad(ams)) goto n1;                /* sad ams */
    s = sza(); cll(); op();               /* sza cll */
    if (!s) goto n1;                      /* jmp 1f */
    dzm(&aexp); dzm(&rsign);              /* dzm aexp; dzm rsign */
    RET(); return;                        /* jmp i q */
n1:
    lmq(); lac(ams); and_(O200000);       /* 1: lmq; lac ams; and o200000 */
    op();
    if (sna()) { RET(); return; }         /* sza; jmp i q */
    lac(ams); cll(); op();                /* lac ams; cll */
    norm(36);                             /* norm 36 */
    dac(&ams); lacq(); dac(&ans);         /* dac ams; lacq; dac ans */
    lacs(); tad(O777743); cma(); op();    /* lacs; tad o777743; cma */
    tad(aexp); dac(&aexp);                /* tad aexp; dac aexp */
    RET();                                /* jmp i q */
}

void fcp(const word *a)
{
    word op5 = 0;
    int s;

    CALL();
    garg(a);                              /* lac i q; garg; isz q */
    lac(rsign); op();                     /* lac rsign; spa */
    if (!spa()) {                         /* jmp 1f */
        /* signs differ. The original answers with the magnitude of the
         * FAC and leaves the FAC without its sign; Space Travel only
         * compares positive numbers, so it never takes this path. */
        lac(ams); xor_(1);                /* 1: lac ams; xor d1 */
        RET(); return;                    /* jmp i q */
    }
    lac(ams); dac(&op5);                  /* lac ams; dac 5f */
    xor_(asign); dac(&ams);               /* xor asign; dac ams */
    op();
    if (sza()) goto c2;                   /* sna; jmp 2f */
    lac(hms); s = sna(); cma(); op();     /* lac hms; sna cma */
    if (!s) goto c3;                      /* jmp 3f */
    lac(hexp); cma(); op(); tad(1);       /* lac hexp; cma; tad d1 */
    tad(aexp); op();                      /* tad aexp; sza */
    if (!sza()) goto c4;                  /* jmp 4f */
c2:
    lac(hms); cma(); op();                /* 2: lac hms; cma */
c3:
    tad(1); tad(op5); op();               /* 3: tad d1; tad 5f; sza */
    if (!sza()) goto c4;                  /* jmp 4f */
    lac(hls); cma(); op(); tad(1);        /* lac hls; cma; tad d1 */
    tad(ans); op();                       /* tad ans; sza */
    if (sza()) { RET(); return; }         /* (skips the xor) */
c4:
    xor_(asign);                          /* 4: xor asign */
    RET();                                /* jmp i q */
}

void sfmp(const word *a)
{
    word op1;
    int s;

    CALL();
    garg(a);                              /* lac i q; garg; isz q */
    law(-1); tad(aexp); tad(hexp);        /* -1; tad aexp; tad hexp */
    dac(&aexp);                           /* dac aexp */
    lac(ams); s = sna(); rcl(); op();     /* lac ams; sna rcl */
    if (!s) goto zero;                    /* jmp 2f */
    lmq();                                /* lmq */
    lac(hms); s = sna(); rcl(); op();     /* lac hms; sna rcl */
    if (!s) goto zero;                    /* jmp 2f */
    dac(&op1);                            /* dac .+2 */
    eae(0641122, op1);                    /* 0641122; 0 (clear AC, multiply) */
    op();
    if (sma()) {                          /* sma; jmp 1f */
        rcr(); op();                      /* rcr */
        xor_(rsign); dac(&ams);           /* xor rsign; dac ams */
        isz(&aexp);                       /* isz aexp; jmp i q; jmp i q */
        RET(); return;
    }
    xor_(rsign); dac(&ams);               /* 1: xor rsign; dac ams */
    RET(); return;                        /* jmp i q */
zero:
    dzm(&aexp); dzm(&ams);                /* 2: dzm aexp; dzm ams */
    RET();                                /* jmp i q */
}

void sfdv(const word *a)
{
    word op1;
    int s;

    CALL();
    garg(a);                              /* lac i q; garg; isz q */
    lac(hexp); cma(); op(); tad(aexp);    /* lac hexp; cma; tad aexp */
    tad(1); dac(&aexp);                   /* tad d1; dac aexp */
    lac(hms); s = sna(); cll(); ral(); op();   /* lac hms; sna ral cll */
    if (!s) fop_fault("sfdv: division by zero");   /* sys save */
    dac(&op1);                            /* dac 1f */
    lac(ams); frdiv(op1);                 /* lac ams; frdiv; 1: 0 */
    op();
    if (snl()) fop_fault("sfdv: overflow");   /* szl; sys save */
    lacq(); op();                         /* lacq; spa */
    if (spa()) {                          /* jmp 1f */
        xor_(rsign); dac(&ams);           /* xor rsign; dac ams */
        RET(); return;                    /* jmp i q */
    }
    rcr(); op();                          /* 1: rcr */
    xor_(rsign); dac(&ams);               /* xor rsign; dac ams */
    isz(&aexp);                           /* isz aexp; jmp i q; jmp i q */
    RET();
}

void fld(const word *a)
{
    CALL();
    tad_address_minus_1();                /* -1; tad i q; dac 8 */
    lac(a[0]); dac(&aexp);                /* lac i 8; dac aexp */
    lac(a[1]); dac(&ams);                 /* lac i 8; dac ams */
    lac(a[2]); dac(&ans);                 /* lac i 8; dac ans */
    cycles += 2;                          /* isz q */
    RET();                                /* jmp i q */
}

void fst(word *a)
{
    CALL();
    tad_address_minus_1();                /* -1; tad i q; dac 8 */
    lac(aexp); dac(&a[0]);                /* lac aexp; dac i 8 */
    lac(ams); dac(&a[1]);                 /* lac ams; dac i 8 */
    lac(ans); dac(&a[2]);                 /* lac ans; dac i 8 */
    cycles += 2;                          /* isz q */
    RET();                                /* jmp i q */
}

void fng(void)
{
    CALL();
    lac(ams); op();                       /* lac ams; sza */
    if (!sza()) xor_(O400000);            /* xor o400000 */
    dac(&ams);                            /* dac ams */
    RET();                                /* jmp i q */
}

void fix(void)
{
    word op2;

    CALL();
    lac(aexp); op();                      /* lac aexp; spa sna */
    if (!(spa() && sna())) {              /* jmp 1f: exponent <= 0 */
        lac(ams); lrss(18);               /* 1: lac ams; lrss 18 */
        RET(); return;                    /* jmp i q */
    }
    tad(DM18); op();                      /* tad dm18; sma */
    if (!sma()) {                         /* jmp 3f: too big, saturate */
        lac(ams); and_(O400001); op();    /* 3: lac ams; and o400001; sma */
        if (!sma()) lac(O377777);         /* lac o377777 */
        RET(); return;                    /* jmp i q */
    }
    cma(); op(); tad(O660500);            /* cma; tad o660500 */
    dac(&op2);                            /* dac 2f */
    lac(ams); op();                       /* lac ams; sma */
    if (sma()) {                          /* jmp 2f */
        xor_(O377777); tad(1);            /* xor o377777; tad d1 */
    }
    eae(op2, 0);                          /* 2: lrss 0 (made lrss n above) */
    RET();                                /* jmp i q */
}

void flt(void)
{
    CALL();
    dac(&tmp); dzm(&ans);                 /* dac tmp; dzm ans */
    op();
    if (sma()) {                          /* sma; jmp 1f */
        cma(); op(); tad(1);              /* cma; tad d1 */
        op();
        if (!spa()) cla();                /* spa; cla */
    }
    op();                                 /* 1: sza */
    if (sza()) {                          /* jmp 1f */
        dzm(&aexp); dzm(&ams);            /* dzm aexp; dzm ams */
    } else {
        clq(); norm(36);                  /* 1: clq; norm 36 */
        dac(&ams);                        /* dac ams */
        lacs(); tad(OM56); cma(); op();   /* lacs; tad om56; cma */
        dac(&aexp);                       /* dac aexp */
    }
    lac(tmp); and_(O400000);              /* 2: lac tmp; and o400000 */
    xor_(ams); dac(&ams);                 /* xor ams; dac ams */
    RET();                                /* jmp i q */
}

void fsqrt(void)
{
    word op1 = 0, op2 = 0, op3 = 0, op4 = 0;
    int s;

    CALL();
    lac(aexp); tad(1); llss(0);           /* lac aexp; tad d1; llss 0 */
    rar(); op(); dac(&aexp);              /* rar; dac aexp */
    lac(ans); lmq(); lac(ams);            /* lac ans; lmq; lac ams */
    op();
    if (!spa()) fop_fault("sqrt of a negative number");   /* spa; sys save */
    dac(&op1);                            /* dac 1f */
    op();
    if (snl()) {                          /* snl; jmp 5f */
        lls(1); dac(&ams);                /* lls 1; dac ams */
        lacq(); dac(&ans);                /* lacq; dac ans */
    }
    lac(op1); op();                       /* 5: lac 1f; sna */
    if (sza()) { RET(); return; }         /* jmp q i */
    s = snl(); cll(); op();               /* snl cll */
    if (!s) xor_(O200000);                /* xor o200000 */
    xor_(O400000); dac(&op1);             /* xor o400000; dac 1f */
    lac(ams); frdiv(op1);                 /* lac ams; frdiv; 1:.. */
    op();
    if (snl()) clq();                     /* szl; clq */
    lacq(); tad(op1); rar(); op();        /* lacq; tad 1b; rar */
    cll(); op(); dac(&op2);               /* cll; dac 2f */
    lac(ams); frdiv(op2);                 /* lac ams; frdiv; 2:.. */
    op();
    if (snl()) clq();                     /* szl; clq */
    lacq(); tad(op2); rar(); op();        /* lacq; tad 2b; rar */
    dac(&op3); dac(&op4);                 /* dac 3f; dac 4f */
    lac(ans); lmq(); lac(ams);            /* lac ans; lmq; lac ams */
    cll(); op(); div_(op3);               /* cll; div; 3:.. */
    op();
    if (snl()) eae(0651000, 0);           /* szl; clq ecla */
    dac(&op1); lacq(); tad(op3);          /* dac 1b; lacq; tad 3b */
    eae(0650501, 0);                      /* clq lrs 1 */
    cll(); op(); lrs(1);                  /* cll; lrs 1 */
    dac(&ams); lacq(); dac(&op2);         /* dac ams; lacq; dac 2b */
    lac(op1); frdiv(op4);                 /* lac 1b; frdiv; 4:.. */
    op();
    if (snl()) fop_fault("sqrt: overflow");   /* szl; sys save */
    lacq(); lrs(2); tad(op2);             /* lacq; lrs 2; tad 2b */
    dac(&ans);                            /* dac ans */
    RET();                                /* jmp q i */
}

/* the registers of the routines as loaded (for st_restart) */
void fop_reset(void)
{
    aexp = ams = ans = 0;
    hexp = hms = hls = 0;
    tmp = ce10 = asign = rsign = 0;
}
