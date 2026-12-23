# Space Travel (1969)

In 1969 Ken Thompson wrote a game at Bell Labs: you fly a ship through the
solar system, under the gravity of the sun, the planets and their moons, and
try to land on them. To run it he found a little-used DEC PDP-7 with a
Graphic-II vector display. That machine is where he went on to write Unix.

This is his original program, translated to C instruction by instruction, so
that it runs on any computer today (Linux, macOS, BSD, any Unix, on x86,
ARM or anything else with a C compiler) or in a web browser.

It opens its own window that shows the Graphic-II screen as it looked: thin
gray lines on black. Over ssh, or with no graphic display, it plays in the
terminal.

**Play it in your browser:** https://techkernel.net/space-travel/

## Build and play

You need a C compiler and GNU `make` (`gmake` on the BSDs). On macOS the
window uses Cocoa (`xcode-select --install` gives the compiler); on Linux
and the BSDs it uses X11, so install its headers first (Debian and Ubuntu:
`libx11-dev`; Fedora: `libX11-devel`; Arch: `libx11`). Without them `make`
builds the terminal version only.

    make
    ./space-travel        # the game in its own window
    ./space-travel -t     # the game in the terminal

| Key                 | Pushbutton | What it does                  |
|---------------------|------------|-------------------------------|
| up / down, `w` `s`  | 3 / 2      | thrust (up / down the screen) |
| left / right, `a` `d` | 5 / 4    | turn                          |
| `+` / `-`           | 7 / 6      | zoom in / out                 |
| `1`                 | 1          | clear a crash landing         |
| `n`                 |            | new game (the program loaded again) |
| `0` to `7`          | 0 to 7     | the pushbuttons themselves    |
| space               |            | speed 1x, 2x, 4x, 8x (terminal: `f`) |
| `f`                 |            | full screen (window)          |
| `?` or `h`          |            | show or hide the keys beside the screen |
| `q`                 | 0          | quit                          |

Pushbutton 1 only clears a crash landing, as in 1969; to play again from the
start the operator loaded the program again, which is what `n` does.

You start landed on Earth, which is above you: hold down to take off. The
name at the bottom is the body whose gravity pulls you hardest, the number
is the zoom, `L` means landed and `CL` a crash landing.

The game itself shows nothing but that screen. The keys are listed as the
PDP-7's pushbuttons in the black margin beside the screen, when there is
room for them; `?` hides them.

### In the terminal

With `-t` the game asks the terminal what it can show, and picks:

- **Sixel** pictures: iTerm2, WezTerm, foot, Konsole, mlterm, Windows
  Terminal, and xterm started as `xterm -ti vt340`.
- **kitty** pictures: kitty, Ghostty, WezTerm.
- **Text** everywhere else (macOS Terminal, the Linux console, most ssh
  sessions): the screen drawn with Braille characters of 2 x 4 dots each.
  It is coarse: a bigger window, or a smaller font, gives a sharper picture.

To choose yourself: `-t --text`, `-t --sixel` or `-t --kitty`.

The game runs at the PDP-7's own speed, about five pictures a second, worked
out from the machine cycles it executes (1.75 microseconds each).

## How faithful is it?

The PDP-7 had 18-bit words and no floating-point hardware. Space Travel
carries its own floating-point routines (`fop.s`): numbers of three 18-bit
words, added, multiplied, divided and square-rooted bit by bit. The C code
does the same, with the same registers (AC, MQ, Link) and the same
instructions, so it computes exactly what the PDP-7 computed, down to the
last bit, and the ship flies exactly the same paths.

Each statement in `src/st.c` and `src/fop.c` carries the original
instruction it translates as a comment. The original files are in
[`original/`](original/).

It is checked, not just believed. `make test` runs the original machine code
on a simulated PDP-7 (`verify/pdp7run.c`) and the C code side by side, with
the same pushbuttons pressed, and compares the game's variables and every
word of the display list after each pass of the main loop: more than 35,000
passes, flying near the Earth, the moon, Mars, Jupiter, Saturn and their
moons, zooming in and out, landing and crashing. They are identical.

What is not original:

- The display. The Graphic-II hardware is gone; `src/g2.c` interprets the
  same display list (points, vectors, scale, intensity, blinking) and hands
  the lines to the window, the terminal or the browser, gray on black. The letters are
  drawn with a stroke font of our own in the style of the display's
  character generator.
- The system calls. The game asked the PDP-7 Unix for the pushbuttons'
  address and for the time; here the pushbuttons come from the keyboard.
- Two routines of `fop.s` that the game never calls (`sin` and `sfad`) are
  not translated.

## The web version

`src/web.c` exports the same game to WebAssembly; `web/space-travel.js`
draws it on a canvas. Build it with a clang that has the wasm32 target and
`wasm-ld` (or `zig cc`):

    make web

`node verify/webcheck.mjs 3000 verify/data/btn_travel.txt` and
`verify/webcheck` print the same frames from the web and native builds.

## Files

    src/st.c         the game (st1.s to st5.s)
    src/fop.c        the floating-point routines (fop.s)
    src/pdp7.c, .h   the PDP-7 registers, instructions and the EAE unit
    src/tables.c     the program's data: planets, orbits, names, constants
    src/g2.c         the Graphic-II display list interpreter
    src/main.c       starts the window, or the terminal with -t
    src/mac.m        the window on macOS (Cocoa)
    src/x11.c        the window on Linux and the BSDs (X11)
    src/term.c       the terminal: keys, pictures or Braille text
    src/pixels.c     the screen as a picture, sent as Sixel or kitty graphics
    src/web.c        the WebAssembly interface
    web/             the browser version
    verify/          the PDP-7 simulator and the comparison tests
    original/        the 1969 assembly files

## Why this exists

This translation was made by Tech Kernel for *The Unix Saga*, a documentary
series on the history of Unix. Part 1 tells how a $75 game of Space Travel
led Ken Thompson to a PDP-7, and to Unix. The game footage in it comes from
this program.

- Watch Part 1: https://www.youtube.com/watch?v=wXlSZYzXk7I
- The episode, with an X-Ray of who's who: https://techkernel.net/episodes/unix-saga-part-1/
- YouTube: https://www.youtube.com/@techkernelhq
- Web: https://techkernel.net

## Credits

- Space Travel: Ken Thompson, Bell Labs, 1969 (with Dennis Ritchie, who
  helped him rewrite it for the PDP-7).
- The listings: scanned by Norman Wilson; kept by The Unix Heritage Society
  (https://www.tuhs.org).
- Typed in and assembled by the pdp7-unix project (Warren Toomey and team,
  https://github.com/DoctorWkt/pdp7-unix), whose `as7` assembler built the
  machine code used by the tests.
- The PDP-7 EAE behavior follows the SIMH simulator (Robert M Supnik).

## License

GNU General Public License v3.0 or later, the license of the pdp7-unix
project (see `LICENSE`). The original source files are historical documents
published by that project; the rights to the 1969 code belong to its owners.
Use it, change it, learn from it.
