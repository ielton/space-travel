/*
 * tables.c - the planet tables and constants of Space Travel (st6.s, st7.s).
 *
 * The numbers are the ones the 1969 source gives, in the same order.
 * Floating point numbers are three words: exponent; sign and high
 * mantissa; low mantissa (see fop.h).
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "st.h"

/* Planet names, two characters per word ("<su>" is 's' << 9 | 'u'). A zero
 * character ends a name. */
static const word name_sun[] = { 0163165, 0156000 };   /* sun: <su>;<n */
static const word name_earth[] = { 0145141, 0162164, 0150000 };   /* earth: <ea>;<rt>;<h */
static const word name_ariel[] = { 0141162, 0151145, 0154000 };   /* ariel: <ar>;<ie>; <l */
static const word name_callisto[] = { 0143141, 0154154, 0151163, 0164157, 0 };   /* callisto: <ca>;<ll>;<is>;<to>;0 */
static const word name_moon[] = { 0155157, 0157156, 0 };   /* moon: <mo>;<on>;0 */
static const word name_deimos[] = { 0144145, 0151155, 0157163, 0 };   /* deimos: <de>;<im>;<os>;0 */
static const word name_dione[] = { 0144151, 0157156, 0145000 };   /* dione: <di>;<on>;<e */
static const word name_enceladus[] = { 0145156, 0143145, 0154141, 0144165, 0163000 };   /* enceladus: <en>;<ce>;<la>;<du>;<s */
static const word name_europa[] = { 0145165, 0162157, 0160141, 0 };   /* europa: <eu>;<ro>;<pa>;0 */
static const word name_ganymede[] = { 0147141, 0156171, 0155145, 0144145, 0 };   /* ganymede: <ga>;<ny>;<me>;<de>;0 */
static const word name_hyperion[] = { 0150171, 0160145, 0162151, 0157156, 0 };   /* hyperion: <hy>;<pe>;<ri>;<on>;0 */
static const word name_iapetus[] = { 0151141, 0160145, 0164165, 0163000 };   /* iapetus: <ia>;<pe>;<tu>;<s */
static const word name_io[] = { 0151157, 0 };   /* io: <io>;0 */
static const word name_jupiter[] = { 0152165, 0160151, 0164145, 0162000 };   /* jupiter: <ju>;<pi>;<te>;<r */
static const word name_mars[] = { 0155141, 0162163, 0 };   /* mars: <ma>;<rs>;0 */
static const word name_mercury[] = { 0155145, 0143165, 0162171, 0 };   /* mercury: <me>;<cu>;<ry>;0 */
static const word name_mimas[] = { 0155151, 0155141, 0163000 };   /* mimas: <mi>;<ma>;<s */
static const word name_miranda[] = { 0155151, 0162141, 0156144, 0141000 };   /* miranda: <mi>;<ra>;<nd>;<a */
static const word name_neptune[] = { 0156145, 0160164, 0165156, 0145000 };   /* neptune: <ne>;<pt>;<un>;<e */
static const word name_nereid[] = { 0156145, 0162145, 0151144, 0 };   /* nereid: <ne>;<re>;<id>;0 */
static const word name_oberon[] = { 0157142, 0145162, 0157156, 0 };   /* oberon: <ob>;<er>;<on>;0 */
static const word name_phobos[] = { 0160150, 0157142, 0157163, 0 };   /* phobos: <ph>;<ob>;<os>;0 */
static const word name_phoebe[] = { 0160150, 0157145, 0142145, 0 };   /* phoebe: <ph>;<oe>;<be>;0 */
static const word name_pluto[] = { 0160154, 0165164, 0157000 };   /* pluto: <pl>;<ut>;<o */
static const word name_rhea[] = { 0162150, 0145141, 0 };   /* rhea: <rh>;<ea>;0 */
static const word name_saturn[] = { 0163141, 0164165, 0162156, 0 };   /* saturn: <sa>;<tu>;<rn>;0 */
static const word name_tethys[] = { 0164145, 0164150, 0171163, 0 };   /* tethys: <te>;<th>;<ys>;0 */
static const word name_titan[] = { 0164151, 0164141, 0156000 };   /* titan: <ti>;<ta>;<n */
static const word name_triton[] = { 0164162, 0151164, 0157156, 0 };   /* triton: <tr>;<it>;<on>;0 */
static const word name_umbriel[] = { 0165155, 0142162, 0151145, 0154000 };   /* umbriel: <um>;<br>;<ie>;<l */
static const word name_uranus[] = { 0165162, 0141156, 0165163, 0 };   /* uranus: <ur>;<an>;<us>;0 */
static const word name_venus[] = { 0166145, 0156165, 0163000 };   /* venus: <ve>;<nu>;<s */

const word *const names[NPLAN] = {
    name_sun, name_earth, name_ariel, name_callisto,
    name_moon, name_deimos, name_dione, name_enceladus,
    name_europa, name_ganymede, name_hyperion, name_iapetus,
    name_io, name_jupiter, name_mars, name_mercury,
    name_mimas, name_miranda, name_neptune, name_nereid,
    name_oberon, name_phobos, name_phoebe, name_pluto,
    name_rhea, name_saturn, name_tethys, name_titan,
    name_triton, name_umbriel, name_uranus, name_venus,
};

/* brightness of each planet's center point (intensity 0 to 3) */
const word points[NPLAN] = {
    040007, 040006, 040004, 040006, 040005, 040004, 040005, 040004,
    040005, 040006, 040004, 040005, 040005, 040007, 040006, 040005,
    040004, 040004, 040007, 040004, 040005, 040004, 040004, 040005,
    040005, 040007, 040005, 040006, 040005, 040004, 040007, 040006,
};

/* 3 * planet number: where each planet starts in the floating point tables */
const word fppar[NPLAN] = {
    0, 03, 06, 011, 014, 017, 022, 025,
    030, 033, 036, 041, 044, 047, 052, 055,
    060, 063, 066, 071, 074, 077, 0102, 0105,
    0110, 0113, 0116, 0121, 0124, 0127, 0132, 0135,
};

/* the body each planet orbits (0 = the sun) */
const word ppar[NPLAN] = {
    0, 0, 036, 015, 01, 016, 031, 031,
    015, 015, 031, 031, 015, 0, 0, 0,
    031, 036, 0, 022, 036, 016, 031, 0,
    031, 0, 031, 031, 022, 036, 0, 0,
};

/* planet radius squared, relative to the earth (radius 1) */
const word prsq[3 * NPLAN] = {
    016, 0272245, 075341,   /* sun */
    01, 0200000, 0,   /* earth */
    0777771, 0244122, 0506362,   /* ariel */
    0777776, 0251477, 0620663,   /* callisto */
    0777775, 0230761, 0127762,   /* moon */
    0777753, 0320300, 054474,   /* deimos */
    0777772, 0324134, 0124211,   /* dione */
    0777770, 0335416, 0541570,   /* enceladus */
    0777774, 0371372, 0,   /* europa */
    0777772, 0247430, 0,   /* ganymede */
    0777767, 0311150, 0,   /* hyperion */
    0777773, 0302622, 0,   /* iapetus */
    0777776, 0256475, 0,   /* io */
    07, 0376733, 0,   /* jupiter */
    0777777, 0221530, 0,   /* mars */
    0777776, 0235142, 0,   /* mercury */
    0777770, 0217266, 0,   /* mimas */
    0777767, 0274361, 0,   /* miranda */
    04, 0365471, 0,   /* neptune */
    0777766, 0227176, 0,   /* nereid */
    0777772, 0342454, 0,   /* oberon */
    0777755, 0326340, 0,   /* phobos */
    0777765, 0326265, 0,   /* phoebe */
    0777776, 0323774, 0,   /* pluto */
    0777773, 0255140, 0,   /* rhea */
    07, 0263573, 0,   /* saturn */
    0777772, 0223174, 0,   /* tethys */
    0777776, 0251477, 0,   /* titan */
    0777776, 0235142, 0,   /* triton */
    0777773, 0223060, 0,   /* umbriel */
    05, 0206115, 0,   /* uranus */
    0, 0362406, 0,   /* venus */
};

/* mass of each planet times the gravitational constant */
const word accl[3 * NPLAN] = {
    0, 0204365, 0,   /* sun */
    0777755, 0320324, 0,   /* earth */
    0777742, 0227207, 0,   /* ariel */
    0777761, 0340500, 0,   /* callisto */
    0777750, 0210041, 0,   /* moon */
    0777715, 0341666, 0,   /* deimos */
    0777744, 0235122, 0,   /* dione */
    0777741, 0247531, 0,   /* enceladus */
    0777747, 0310316, 0,   /* europa */
    0777751, 0334427, 0,   /* ganymede */
    0777737, 0315203, 0,   /* hyperion */
    0777745, 0303403, 0,   /* iapetus */
    0777750, 0245752, 0,   /* io */
    0777761, 0201414, 0,   /* jupiter */
    0777752, 0263753, 0,   /* mars */
    0777752, 0205241, 0,   /* mercury */
    0777740, 0256464, 0,   /* mimas */
    0777737, 0272051, 0,   /* miranda */
    0777761, 0340566, 0,   /* neptune */
    0777735, 0275073, 0,   /* nereid */
    0777744, 0255345, 0,   /* oberon */
    0777720, 0341650, 0,   /* phobos */
    0777734, 0341552, 0,   /* phoebe */
    0777760, 0307762, 0,   /* pluto */
    0777745, 0243712, 0,   /* rhea */
    0777764, 0233053, 0,   /* saturn */
    0777743, 0265543, 0,   /* tethys */
    0777751, 0340500, 0,   /* titan */
    0777751, 0210344, 0,   /* triton */
    0777741, 0210777, 0,   /* umbriel */
    0777761, 0275653, 0,   /* uranus */
    0777755, 0252667, 0,   /* venus */
};

/* planet x position relative to the body it orbits (unit: earth radius) */
word px[3 * NPLAN] = {
    0, 0, 0,   /* sun */
    015, 0620356, 0,   /* earth */
    05, 0360005, 0,   /* ariel */
    010, 0666214, 0,   /* callisto */
    05, 0704053, 0,   /* moon */
    02, 0347600, 0,   /* deimos */
    05, 0310506, 0,   /* dione */
    06, 0220622, 0,   /* enceladus */
    07, 0310473, 0,   /* europa */
    04, 0370065, 0,   /* ganymede */
    06, 0304101, 0,   /* hyperion */
    011, 0676631, 0,   /* iapetus */
    06, 0653020, 0,   /* io */
    020, 0317202, 0,   /* jupiter */
    017, 0644356, 0,   /* mars */
    013, 0206414, 0,   /* mercury */
    05, 0245346, 0,   /* mimas */
    04, 0222264, 0,   /* miranda */
    023, 0261234, 0,   /* neptune */
    01, 0372225, 0,   /* nereid */
    07, 0646102, 0,   /* oberon */
    01, 0212446, 0,   /* phobos */
    013, 0773152, 0,   /* phoebe */
    024, 0274557, 0,   /* pluto */
    04, 0227474, 0,   /* rhea */
    020, 0263122, 0,   /* saturn */
    04, 0333254, 0,   /* tethys */
    010, 0216672, 0,   /* titan */
    06, 0231142, 0,   /* triton */
    06, 0212701, 0,   /* umbriel */
    023, 0650051, 0,   /* uranus */
    016, 0233751, 0,   /* venus */
};

/* planet y position relative to the body it orbits (unit: earth radius) */
word py[3 * NPLAN] = {
    0, 0, 0,   /* sun */
    017, 0664054, 0,   /* earth */
    02, 0662035, 0,   /* ariel */
    010, 0350757, 0,   /* callisto */
    06, 0334771, 0,   /* moon */
    0, 0267000, 0,   /* deimos */
    06, 0726770, 0,   /* dione */
    04, 0225752, 0,   /* enceladus */
    06, 0201346, 0,   /* europa */
    010, 0247536, 0,   /* ganymede */
    010, 0343277, 0,   /* hyperion */
    011, 0314411, 0,   /* iapetus */
    06, 0712237, 0,   /* io */
    021, 0334656, 0,   /* jupiter */
    017, 0342324, 0,   /* mars */
    016, 0615151, 0,   /* mercury */
    05, 0644257, 0,   /* mimas */
    05, 0622456, 0,   /* miranda */
    024, 0224063, 0,   /* neptune */
    012, 0331314, 0,   /* nereid */
    06, 0640034, 0,   /* oberon */
    01, 0200024, 0,   /* phobos */
    011, 0243161, 0,   /* phoebe */
    023, 0772355, 0,   /* pluto */
    07, 0644432, 0,   /* rhea */
    022, 0726324, 0,   /* saturn */
    06, 0260740, 0,   /* tethys */
    010, 0600213, 0,   /* titan */
    06, 0237476, 0,   /* triton */
    05, 0674734, 0,   /* umbriel */
    023, 0616334, 0,   /* uranus */
    016, 0327155, 0,   /* venus */
};

/* cosine of each planet's step around its orbit, computed at the start */
word pw[3 * NPLAN];

/* sine of each planet's step around its orbit (its sign flips in absv) */
word pww[3 * NPLAN] = {
    0, 0, 0,   /* sun */
    0777724, 0663265, 0376074,   /* earth */
    0777742, 0743326, 0460356,   /* ariel */
    0777735, 0647730, 0444215,   /* callisto */
    0777733, 0767246, 0341205,   /* moon */
    0777744, 0745027, 0221674,   /* deimos */
    0777742, 0702670, 0530661,   /* dione */
    0777744, 0702340, 0273047,   /* enceladus */
    0777741, 0747771, 0100452,   /* europa */
    0777737, 0743411, 0732756,   /* ganymede */
    0777734, 0716603, 0200021,   /* hyperion */
    0777730, 0755641, 0517072,   /* iapetus */
    0777743, 0751602, 0332677,   /* io */
    0777706, 0631066, 0300145,   /* jupiter */
    0777722, 0712656, 015171,   /* mars */
    0777730, 0701167, 0507203,   /* mercury */
    0777745, 0715124, 0202507,   /* mimas */
    0777744, 0665024, 0365605,   /* miranda */
    0777705, 0730064, 0776551,   /* neptune */
    0777724, 0667362, 0431776,   /* nereid */
    0777735, 0775760, 0312631,   /* oberon */
    0777750, 0740613, 034530,   /* phobos */
    0777723, 0635657, 0370276,   /* phoebe */
    0777704, 0677234, 0315321,   /* pluto */
    0777741, 0617102, 0655555,   /* rhea */
    0777712, 0723370, 0773672,   /* saturn */
    0777743, 0714526, 0724272,   /* tethys */
    0777735, 0667633, 0402706,   /* titan */
    0777740, 0636053, 0440472,   /* triton */
    0777741, 0650025, 0224325,   /* umbriel */
    0777707, 0717663, 0701773,   /* uranus */
    0777726, 0754612, 0304722,   /* venus */
};

/* constants of st7.s */
const word fardst[3] = { 020, 0200000, 0 };   /* fardst: 020;0200000; 0 " fardst = 32768: beyond this distance a planet's gravity is ignored */
const word f2pi[3] = { 03, 0311037, 066745 };   /* f2pi: 03;0311037;552421 " 2 * pi, missing octal prefix: 2 pi */
const word pid10[3] = { 0777777, 0240662, 0705647 };   /* pid10: -01;0240662;756647 " pi / 10, missing octal prefix: pi / 10 */
const word thrs[3] = { 02, 0200000, 0 };   /* thrs: 02;0200000;0 " threshold = 2.0: smallest planet radius on screen that is drawn as a circle */
const word f400[3] = { 011, 0310000, 0 };   /* f400: 011;0310000;0: 400 */
const word crash[3] = { 0777750, 0200000, 0 };   /* crash: -028;0200000;0 " crash ~ 0: landing faster than this is a crash */
const word fpzero[3] = { 0, 0, 0 };   /* fpzero: 0;0;0: 0 */
const word sdphi[3] = { 0777773, 0253436, 0700177 };   /* sdphi: -05;0253436;0700177 " sin(1.2 deg): sine of the 1.2 degree turn */
const word cdphi[3] = { 0, 0377743, 0201725 };   /* cdphi: 000;0377743;0201725 " cos(1.2 deg): cosine of the 1.2 degree turn */
const word fpone[3] = { 01, 0200000, 0 };   /* fpone: 01;0200000;0: 1 */
/* "fld; ascale" reads three words starting at ascale, and only the first
 * (-1) belongs to it: the other two are the first words of sdphi. */
const word ascale[3] = { 0777777, 0777773, 0253436 };   /* thrust, about -0.5 */

/* variables of st7.s with a starting value */
word stheta[3] = { 01, 0200000, 0 };   /* stheta: 01;0200000;0: sine of the ship's heading */
word ctheta[3] = { 0, 0, 0 };   /* ctheta: 0;0;0: cosine of the ship's heading */
word scale = 0;     /* zoom: the screen shows 2^scale earth radii per unit */
const word vscale = 06;     /* scale of the speed bar */

/* The display list, the program the Graphic-II display runs (st7.s): the
 * fixed header (texts and the frame of the view), then the planets, which
 * the game writes from DSPL on every frame. */
word displist[DISPLIST_SIZE] = {
    075057,   /* 075057 "scale 1 intens 3 blink on lp 0 sym 0 */
    0141440,   /* dsetx 800 */
    0164024,   /* dsety 20 */
    0,   /* dispcl: 0 */
    060004,   /* 060004 "intens 0 blink off */
    0140000,   /* dsetx 0 */
    0164024,   /* dsety 20 */
    0,   /* namedsp:  */
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0140620,   /* dsetx 400 */
    0164024,   /* dsety 20 */
    0,   /* dssca:  */
    0,
    0,
    040040,   /* 040040 "scale 0 */
    0140177,   /* dsetx 127 */
    0164372,   /* dsety 250 */
    0121400,   /* vecx 768 */
    0141577,   /* dsetx 895 */
    0164377,   /* dsety 255 */
    0125400,   /* vecy 768 */
    0141577,   /* dsetx 895 */
    0165777,   /* dsety 1023 */
    0123400,   /* vecx m 768 */
    0140177,   /* dsetx 127 */
    0165777,   /* dsety 1023 */
    0127400,   /* vecy m 768 */
    0140177,   /* dsetx 127 */
    0164377,   /* dsety 255 */
    0121400,   /* vecx 768 */
    0140777,   /* dsetx 511 */
    0164377,   /* dsety 255 */
    0125377,   /* vecy 767 */
    0140177,   /* dsetx 127 */
    0165177,   /* dsety 639 */
    0121377,   /* vecx 767 */
    0400000,   /* dspl: 0400000 */
};
