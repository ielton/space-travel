/*
 * mac.m - Space Travel in a macOS window: the Graphic-II screen, drawn as
 * the web version draws it (gray lines on black).
 *
 * Keys: arrows turn and thrust, + - zoom, n new game, 0-7 the pushbuttons,
 * space speed, f full screen, ? the keys beside the screen, q quit.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#import <Cocoa/Cocoa.h>
#include <time.h>

#define crash st_crash_unused       /* the system headers use this name too */
#include "st.h"
#undef crash
#include "g2.h"
#include "front.h"

#define MAX_ITEMS 8192

static int items[MAX_ITEMS][5];    /* x0, y0, x1, y1 (x1 = -1: a point), intensity */
static int nitems;
static double next_ms;

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static void add(int x0, int y0, int x1, int y1, int i)
{
    if (nitems >= MAX_ITEMS) return;
    items[nitems][0] = x0; items[nitems][1] = y0;
    items[nitems][2] = x1; items[nitems][3] = y1;
    items[nitems][4] = i & 3;
    nitems++;
}

static void on_line(void *c, int x0, int y0, int x1, int y1, int i) { (void)c; add(x0, y0, x1, y1, i); }
static void on_point(void *c, int x, int y, int i) { (void)c; add(x, y, -1, -1, i); }

@interface STView : NSView
@end

@implementation STView

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isOpaque { return YES; }

- (void)drawRect:(NSRect)dirty
{
    (void)dirty;
    NSRect b = self.bounds;
    CGContextRef cg = [[NSGraphicsContext currentContext] CGContext];
    double bs = self.window ? self.window.backingScaleFactor : 1.0;
    double side = b.size.width < b.size.height ? b.size.width : b.size.height;
    double ox = b.origin.x + (b.size.width - side) / 2, oy = b.origin.y + (b.size.height - side) / 2;
    double s = side / 1024.0;
    double lw = G2_LINE * side * bs / 1024.0;
    struct g2_out out = { on_line, on_point, 0, 0 };
    int level, k;

    if (lw < 1) lw = 1;
    lw /= bs;                           /* in points */
    CGContextSetRGBFillColor(cg, 0, 0, 0, 1);
    CGContextFillRect(cg, NSRectToCGRect(b));

    out.blink_on = ((long)(now_ms() / 450)) & 1;
    nitems = 0;
    g2_run(displist, dsplen, &out);

    CGContextSetLineWidth(cg, lw);
    CGContextSetLineCap(cg, kCGLineCapSquare);
    for (level = 0; level < 4; level++) {
        double g = g2_gray[level] / 255.0;
        CGContextSetRGBStrokeColor(cg, g, g, g, 1);
        CGContextSetRGBFillColor(cg, g, g, g, 1);
        CGContextBeginPath(cg);
        for (k = 0; k < nitems; k++) {
            int *p = items[k];
            if (p[4] != level || p[2] < 0) continue;
            CGContextMoveToPoint(cg, ox + (p[0] + 0.5) * s, oy + (p[1] + 0.5) * s);
            CGContextAddLineToPoint(cg, ox + (p[2] + 0.5) * s, oy + (p[3] + 0.5) * s);
        }
        CGContextStrokePath(cg);
        for (k = 0; k < nitems; k++) {
            int *p = items[k];
            if (p[4] != level || p[2] >= 0) continue;
            CGContextFillRect(cg, CGRectMake(ox + (p[0] + 0.5) * s - lw, oy + (p[1] + 0.5) * s - lw,
                                             2 * lw, 2 * lw));
        }
    }
    if (front_show_keys) [self drawPanelLeftOf:ox screenTop:oy + side side:side];
}

/* the pushbuttons and their keys, in the black margin left of the screen,
 * when it is wide enough: never on the screen */
- (void)drawPanelLeftOf:(double)ox screenTop:(double)top side:(double)side
{
    double fs = side / 64, cw, lh, x, y, margin = ox - self.bounds.origin.x;
    NSFont *font;
    NSDictionary *title, *body;
    int k;

    if (fs < 10) fs = 10;
    if (fs > 18) fs = 18;
    font = [NSFont monospacedSystemFontOfSize:fs weight:NSFontWeightRegular];
    title = @{ NSFontAttributeName: font, NSForegroundColorAttributeName: [NSColor colorWithWhite:0.62 alpha:1] };
    body = @{ NSFontAttributeName: font, NSForegroundColorAttributeName: [NSColor colorWithWhite:0.45 alpha:1] };
    cw = [@"M" sizeWithAttributes:body].width;
    lh = fs * 1.5;
    if (margin < cw * (FRONT_PANEL_W + 2)) return;
    x = self.bounds.origin.x + (margin - cw * FRONT_PANEL_W) / 2;
    y = top - lh * 2;
    for (k = 0; front_panel[k]; k++, y -= lh)
        [[NSString stringWithUTF8String:front_panel[k]] drawAtPoint:NSMakePoint(x, y)
                                                     withAttributes:k ? body : title];
}

static int pb_of_key(NSEvent *e)
{
    NSString *c = e.charactersIgnoringModifiers.lowercaseString;
    unichar ch = c.length ? [c characterAtIndex:0] : 0;

    switch (e.keyCode) {
    case 123: return 5;                 /* left: the view turns left */
    case 124: return 4;                 /* right */
    case 125: return 2;                 /* down: the ship moves down the screen */
    case 126: return 3;                 /* up */
    }
    switch (ch) {
    case '+': case '=': case 'z': return 7;
    case '-': case '_': case 'x': return 6;
    case 'w': return 3;
    case 's': return 2;
    case 'a': return 5;
    case 'd': return 4;
    }
    if (ch >= '0' && ch <= '7') return ch - '0';
    return -1;
}

- (void)keyDown:(NSEvent *)e
{
    NSString *c = e.charactersIgnoringModifiers.lowercaseString;
    unichar ch = c.length ? [c characterAtIndex:0] : 0;
    int pb;

    if (e.modifierFlags & NSEventModifierFlagCommand) { [super keyDown:e]; return; }
    if (ch == 'q') { [NSApp terminate:nil]; return; }
    if (ch == 'f' && !e.isARepeat) { [self.window toggleFullScreen:nil]; return; }
    if (e.keyCode == 53) {              /* escape leaves full screen */
        if (self.window.styleMask & NSWindowStyleMaskFullScreen) [self.window toggleFullScreen:nil];
        return;
    }
    if (ch == ' ' && !e.isARepeat) { front_faster(); [self updateTitle]; return; }
    if ((ch == '?' || ch == '/' || ch == 'h') && !e.isARepeat) {   /* the keys beside the screen */
        front_show_keys = !front_show_keys;
        [self updateTitle];
        return;
    }
    if ((ch == 'n' || ch == '\r') && !e.isARepeat) { st_restart(); return; }   /* a new game */
    pb = pb_of_key(e);
    if (pb >= 0 && !e.isARepeat) front_key(pb, 1);
}

- (void)keyUp:(NSEvent *)e
{
    int pb = pb_of_key(e);
    if (pb >= 0) front_key(pb, 0);
}

- (void)updateTitle
{
    NSString *t = front_speed == 1 ? @"Space Travel"
                : [NSString stringWithFormat:@"Space Travel (speed %dx)", front_speed];
    self.window.title = front_show_keys ? t : [t stringByAppendingString:@"   \u2014   ? shows the keys"];
}

- (void)tick:(NSTimer *)t
{
    double now = now_ms();
    int n = 0;

    (void)t;
    while (now >= next_ms && n < 8) {
        unsigned long c0 = cycles;
        pbs = front_buttons();
        if (!st_frame()) { [NSApp terminate:nil]; return; }
        next_ms += (double)(cycles - c0) * US_PER_CYCLE / 1000.0 / front_speed;
        n++;
    }
    if (now - next_ms > 1000) next_ms = now;   /* after a pause, do not catch up */
    [self setNeedsDisplay:YES];
}

@end

@interface STDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate>
@end

@implementation STDelegate
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { (void)a; return YES; }
- (void)windowDidResignKey:(NSNotification *)n { (void)n; front_release_all(); }
@end

int gfx_main(void)
{
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        STDelegate *delegate = [STDelegate new];
        NSRect screen, frame;
        NSWindow *win;
        STView *view;
        NSMenu *bar = [NSMenu new], *menu = [NSMenu new];
        NSMenuItem *item = [NSMenuItem new];
        double side, width;

        if (![NSScreen mainScreen]) return -1;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        app.delegate = delegate;

        [menu addItemWithTitle:@"Quit Space Travel" action:@selector(terminate:) keyEquivalent:@"q"];
        item.submenu = menu;
        [bar addItem:item];
        app.mainMenu = bar;

        screen = [NSScreen mainScreen].visibleFrame;
        side = screen.size.height - 60;
        if (side > 900) side = 900;
        if (side < 300) side = 300;
        width = side * 1.56;            /* the square screen, and margins for the keys */
        if (width > screen.size.width) width = screen.size.width;
        frame = NSMakeRect(screen.origin.x + (screen.size.width - width) / 2,
                           screen.origin.y + (screen.size.height - side) / 2, width, side);
        win = [[NSWindow alloc] initWithContentRect:frame
                                          styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                    NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
        win.title = @"Space Travel";
        win.backgroundColor = NSColor.blackColor;
        win.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
        win.delegate = delegate;
        view = [[STView alloc] initWithFrame:frame];
        win.contentView = view;
        [win makeFirstResponder:view];
        [win makeKeyAndOrderFront:nil];

        st_start();
        next_ms = now_ms();
        [NSTimer scheduledTimerWithTimeInterval:1.0 / 120 target:view selector:@selector(tick:)
                                       userInfo:nil repeats:YES];
        [app activateIgnoringOtherApps:YES];
        [app run];
    }
    return 0;
}
