# Space Travel (1969), translated to C. Needs GNU make (gmake on the BSDs).
#   make          build ./space-travel: a window (macOS: Cocoa; Linux, BSD: X11),
#                 or the terminal only when there is no X11; space-travel -t plays
#                 in the terminal (Sixel or kitty pictures, or Braille text)
#   make test     compare with the original program run on a PDP-7 simulator
#   make web      build web/space-travel.wasm (needs clang and wasm-ld)
#   make WINDOW=none   terminal only;  make WINDOW=x11   X11 on macOS (XQuartz)

CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c99 -Wall -Wextra
GAME     = src/st.c src/fop.c src/pdp7.c src/tables.c src/g2.c
HEADERS  = src/st.h src/fop.h src/pdp7.h src/g2.h src/front.h src/pixels.h
TERM_SRC = src/main.c src/term.c src/pixels.c

UNAME := $(shell uname -s)
ifndef WINDOW
  ifeq ($(UNAME),Darwin)
    WINDOW = cocoa
  else
    WINDOW := $(shell pkg-config --exists x11 2>/dev/null && echo x11 || \
                (test -f /usr/include/X11/Xlib.h && echo x11) || echo none)
  endif
endif
ifeq ($(WINDOW),cocoa)
  GFX_SRC   = src/mac.m
  GFX_LIBS ?= -fobjc-arc -framework Cocoa
else ifeq ($(WINDOW),x11)
  GFX_SRC     = src/x11.c
  GFX_CFLAGS ?= $(shell pkg-config --cflags x11 2>/dev/null)
  GFX_LIBS   ?= $(shell pkg-config --libs x11 2>/dev/null || echo -lX11)
else
  GFX_CFLAGS = -DNO_GFX
endif

space-travel: $(GAME) $(TERM_SRC) $(GFX_SRC) $(HEADERS)
	$(CC) $(CFLAGS) $(GFX_CFLAGS) -o $@ $(GAME) $(TERM_SRC) $(GFX_SRC) $(GFX_LIBS)

# clang with the wasm32 target and wasm-ld, or: make web WASM_CC="zig cc" WASM_TARGET=wasm32-freestanding
WASM_CC     ?= clang
WASM_TARGET ?= wasm32
WASM_EXPORTS = -Wl,--export=web_start -Wl,--export=web_frame -Wl,--export=web_render -Wl,--export=web_items
web/space-travel.wasm: $(GAME) src/web.c $(HEADERS)
	$(WASM_CC) -target $(WASM_TARGET) -O2 -std=c99 -nostdlib -ffreestanding -fno-builtin -s \
	  -Wl,--no-entry $(WASM_EXPORTS) -o $@ $(GAME) src/web.c

web: web/space-travel.wasm

verify/pdp7run: verify/pdp7run.c
	$(CC) $(CFLAGS) -o $@ verify/pdp7run.c

verify/stdump: verify/stdump.c $(GAME) $(HEADERS)
	$(CC) $(CFLAGS) -Wno-unused-function -o $@ verify/stdump.c src/fop.c src/pdp7.c src/tables.c

verify/webcheck: verify/webcheck.c $(GAME) src/web.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ verify/webcheck.c $(GAME)

test: verify/pdp7run verify/stdump
	sh verify/run-tests.sh

clean:
	rm -f space-travel verify/pdp7run verify/stdump verify/shot verify/webcheck

.PHONY: web test clean
