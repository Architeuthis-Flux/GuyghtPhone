// kitx: a kit::App on the X screen (kit.h), as sand/sand.cpp puts Sand there: a window over the whole 135 x 160
// with no frame, the keys its own, the desktop's hold-still-to-click off over it (a wand held over a part would
// press it), and the picture sent only when it has changed. The app ends on Escape as it decides (key() false),
// and is cut off by the desktop's arrow like any other. Needs /usr/include/X11/Xlib.h: the board.
//
//   kit::run( app, "Circuit", "circuit" )     until the app ends; `--time` on the app's command line: a line a
//                                             second to stderr (ticks, ms a tick, pictures, ms a picture, light)
#pragma once
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>

#include "kit.h"

namespace kit {

inline double clock_s( ) {
    timespec t;
    clock_gettime( CLOCK_MONOTONIC, &t );
    return t.tv_sec + t.tv_nsec * 1e-9;
}

inline int run( App& app, const char* title, const char* klass, bool timing = false ) {
    Display* d = XOpenDisplay( nullptr );
    if ( !d )
        return fprintf( stderr, "%s: no X display\n", klass ), 1;
    XSetIOErrorHandler( []( Display* ) -> int { _exit( 0 ); } );  // cut off by the desktop's arrow, or the X server gone: an end like any other
    int scr = DefaultScreen( d );
    XSetWindowAttributes a;
    a.override_redirect = True;
    a.background_pixel = 0;
    a.event_mask = ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask;
    Window win = XCreateWindow( d, RootWindow( d, scr ), 0, 0, SW, SH, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel | CWEventMask, &a );
    XStoreName( d, win, title );
    XClassHint hint = { (char*)klass, (char*)title };
    XSetClassHint( d, win, &hint );
    long one = 1;
    XChangeProperty( d, win, XInternAtom( d, "_HUBBA_NO_DWELL", False ), XA_CARDINAL, 32, PropModeReplace, (unsigned char*)&one, 1 );
    XChangeProperty( d, win, XInternAtom( d, "_HUBBA_DRUM_PUSH", False ), XA_CARDINAL, 32, PropModeReplace, (unsigned char*)&one, 1 );  // (the drum's push as a tap of KP_Enter, not as the A button: kit.h's Mark; desk/deskd.py)
    XMapRaised( d, win );
    GC gc = XCreateGC( d, win, 0, nullptr );
    static Picture shown;
    XImage* image = XCreateImage( d, DefaultVisual( d, scr ), DefaultDepth( d, scr ), ZPixmap, 0, (char*)shown.px, SW, SH, 32, 0 );
    if ( !image || image->bits_per_pixel != 32 )
        return fprintf( stderr, "%s: this X screen does not take 32 bits a pixel\n", klass ), 1;

    bool exposed = true;
    double said = clock_s( ), tickMs = 0, drawMs = 0;
    int ticks = 0, draws = 0;
    for ( ;; ) {
        while ( XPending( d ) ) {
            XEvent e;
            XNextEvent( d, &e );
            if ( e.type == Expose ) {
                if ( e.xexpose.count == 0 )
                    XSetInputFocus( d, win, RevertToPointerRoot, CurrentTime ), exposed = true;  // (the keys are this window's: nothing else gives them to one without a frame)
            } else if ( e.type == MotionNotify ) {
                app.move( e.xmotion.x, e.xmotion.y );
            } else if ( e.type == ButtonPress ) {
                unsigned b = e.xbutton.button;
                if ( b == Button1 )
                    app.move( e.xbutton.x, e.xbutton.y ), app.press( e.xbutton.x, e.xbutton.y );
                else if ( b == Button4 || b == Button5 )
                    app.wheel( b == Button5 ? 1 : -1 );
            } else if ( e.type == ButtonRelease ) {
                if ( e.xbutton.button == Button1 )
                    app.release( e.xbutton.x, e.xbutton.y );
            } else if ( e.type == KeyPress ) {
                char typed[ 8 ] = "";
                KeySym k = 0;
                int n = XLookupString( &e.xkey, typed, sizeof typed - 1, &k, nullptr );
                typed[ n < 0 ? 0 : n ] = 0;
                const char* name = XKeysymToString( k );
                if ( !app.key( name ? name : "", typed ) )
                    return XCloseDisplay( d ), 0;
            }
        }
        double began = clock_s( );
        double wait = app.tick( began );
        double mid = clock_s( );
        tickMs += ( mid - began ) * 1000, ticks++;
        if ( app.draw( shown ) || exposed ) {
            XPutImage( d, win, gc, image, 0, 0, 0, 0, SW, SH );
            exposed = false;
            drawMs += ( clock_s( ) - mid ) * 1000, draws++;
        }
        XFlush( d );
        double now = clock_s( );
        if ( timing && now - said >= 1 ) {
            fprintf( stderr, "%d ticks, %.2f ms a tick, %d pictures, %.2f ms a picture, light %d\n", ticks, ticks ? tickMs / ticks : 0, draws, draws ? drawMs / draws : 0, shown.light( ) );
            said = now, ticks = draws = 0, tickMs = drawMs = 0;
        }
        wait -= now - began;
        if ( !XPending( d ) && wait > 0 ) {
            pollfd p = { ConnectionNumber( d ), POLLIN, 0 };
            poll( &p, 1, int( wait * 1000 ) + 1 );
        }
    }
}

}  // namespace kit
