// The window (xwin.h): plain Xlib, an override-redirect window that fills the tiny screen, an XImage in the
// visual's own layout filled with XPutPixel (so the server's byte order and depth are Xlib's business).
#include "xwin.h"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>

static Display* dpy = nullptr;
static Window win;
static GC gc;
static XImage* img = nullptr;
static int W, H;
static bool wantGrab = false, grabbed = false, viewable = false;
static int shift[ 3 ], bits[ 3 ]; // red, green, blue: where each sits in a pixel and how wide it is

static int onXError( Display*, XErrorEvent* e ) { // a refused focus or grab is not worth dying for
    fprintf( stderr, "testolomew: X error %d on request %d (carrying on)\n", e->error_code, e->request_code );
    return 0;
}

bool xwOpen( int w, int h, bool grab ) {
    dpy = XOpenDisplay( nullptr );
    if ( dpy == nullptr ) {
        fprintf( stderr, "testolomew: cannot open the X display \"%s\" (set DISPLAY, or use --headless)\n", XDisplayName( nullptr ) );
        return false;
    }
    XSetErrorHandler( onXError );
    int screen = DefaultScreen( dpy );
    Visual* visual = DefaultVisual( dpy, screen );
    unsigned long masks[ 3 ] = { visual->red_mask, visual->green_mask, visual->blue_mask };
    if ( visual->c_class != TrueColor && visual->c_class != DirectColor ) {
        fprintf( stderr, "testolomew: the X screen is not true colour (depth %d): a 16, 24 or 32 bit screen is needed\n", DefaultDepth( dpy, screen ) );
        return false;
    }
    for ( int c = 0; c < 3; c++ ) {
        for ( shift[ c ] = 0; masks[ c ] != 0 && !( masks[ c ] >> shift[ c ] & 1 ); shift[ c ]++ ) {}
        for ( bits[ c ] = 0; masks[ c ] >> ( shift[ c ] + bits[ c ] ) & 1; bits[ c ]++ ) {}
    }
    W = w;
    H = h;
    wantGrab = grab;
    XSetWindowAttributes a;
    a.override_redirect = True; // no frame, no window manager: it is the whole screen
    a.background_pixel = BlackPixel( dpy, screen );
    a.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask;
    win = XCreateWindow( dpy, RootWindow( dpy, screen ), 0, 0, w, h, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel | CWEventMask, &a );
    XStoreName( dpy, win, "testolomew" );
    gc = DefaultGC( dpy, screen );
    img = XCreateImage( dpy, visual, DefaultDepth( dpy, screen ), ZPixmap, 0, (char*)calloc( (size_t)w * h, 4 ), w, h, 32, 0 );
    // A held key must stay down: without this the server's auto-repeat sends a release and a press for each
    // repeat, and A held (Settings) or B held (Home) would be a run of clicks.
    Bool detectable = False;
    XkbSetDetectableAutoRepeat( dpy, True, &detectable );
    if ( !detectable )
        fprintf( stderr, "testolomew: this X server has no detectable auto-repeat: a held key may read as repeated taps\n" );
    XMapRaised( dpy, win );
    XFlush( dpy );
    return true;
}

// The keys, once the window is on the screen (focusing a window that is not is an X error): the focus, and the
// keyboard grabbed on top of it so a window manager cannot hand it elsewhere. A grab someone else holds is tried
// again at each frame.
static void takeKeys( ) {
    if ( !viewable || grabbed )
        return;
    XSetInputFocus( dpy, win, RevertToPointerRoot, CurrentTime );
    grabbed = !wantGrab || XGrabKeyboard( dpy, win, False, GrabModeAsync, GrabModeAsync, CurrentTime ) == GrabSuccess;
}

static void put( ) {
    XPutImage( dpy, win, gc, img, 0, 0, 0, 0, W, H );
    XFlush( dpy );
}

bool xwNext( XwEvent* e ) {
    while ( XPending( dpy ) > 0 ) {
        XEvent ev;
        XNextEvent( dpy, &ev );
        if ( ev.type == Expose ) {
            viewable = true;
            takeKeys( );
            if ( ev.xexpose.count == 0 )
                put( );
        } else if ( ev.type == KeyPress || ev.type == KeyRelease ) {
            KeySym k = XLookupKeysym( &ev.xkey, 0 );
            int code = k == XK_Up ? 'U' : k == XK_Down ? 'D' : k == XK_Left ? 'L' : k == XK_Right ? 'R' : ( k == XK_Return || k == XK_KP_Enter ) ? '\n' : k == XK_Escape ? 27 : ( k >= XK_a && k <= XK_z ) ? (int)( 'a' + ( k - XK_a ) ) : 0;
            if ( code != 0 ) {
                *e = { XW_KEY, code, ev.type == KeyPress, ev.xkey.x, ev.xkey.y };
                return true;
            }
        } else if ( ev.type == ButtonPress || ev.type == ButtonRelease ) {
            *e = { XW_BUTTON, (int)ev.xbutton.button, ev.type == ButtonPress, ev.xbutton.x, ev.xbutton.y };
            return true;
        } else if ( ev.type == MotionNotify ) {
            *e = { XW_MOTION, 0, true, ev.xmotion.x, ev.xmotion.y };
            return true;
        }
    }
    return false;
}

void xwShow( const uint16_t* rgb565 ) {
    for ( int y = 0; y < H; y++ ) {
        for ( int x = 0; x < W; x++ ) {
            uint16_t p = rgb565[ y * W + x ];
            unsigned long c8[ 3 ] = { ( ( p >> 11 ) & 31u ) * 255u / 31u, ( ( p >> 5 ) & 63u ) * 255u / 63u, ( p & 31u ) * 255u / 31u };
            unsigned long pixel = 0;
            for ( int c = 0; c < 3; c++ )
                pixel |= ( bits[ c ] > 8 ? c8[ c ] << ( bits[ c ] - 8 ) : c8[ c ] >> ( 8 - bits[ c ] ) ) << shift[ c ];
            XPutPixel( img, x, y, pixel );
        }
    }
    takeKeys( );
    put( );
}

void xwClose( ) {
    if ( dpy != nullptr )
        XCloseDisplay( dpy ); // (the grab and the focus go with the connection)
    dpy = nullptr;
}
