// Sand: a falling-sand toy of several materials on the whole 135 x 160 screen (desk/README.md: the apps).
// sand.h is the world and its rules, screen.h what is shown; this is the window, the touch and the clock.
//
//   a touch            pours what is chosen, for as long as it is down, along the way the pointer goes, over
//                      whatever is there. With the source brush it plants a source there instead, which pours
//                      by itself from then on (of what pours, rises or burns; of rock, ice, a plant or a
//                      machine there is no source: those are drawn, with the brush as it last was)
//   the columns        what is poured. Down the left edge the things: sand, water, oil, lava, acid, gunpowder,
//                      gas, fire, ice, plant, wood, rock, glass; or, on its second page, the more things: seed,
//                      bug, mercury, nitro, soda, clay, wax, rocket. Down the right the machines: wire, battery,
//                      sensor, igniter, gate, mesh, a belt each way, fan, pump, heater, cooler; and the eraser
//                      (as a source: a drain). A touch on an icon chooses it. sand.h says what each does
//   the bar, top       the brush (small, mid, big, source), how fast a source pours (a touch: the next of
//                      three), "more" (drawn as what is chosen; a touch: the left column's other page), a
//                      shake, and the bin, which clears. The icon the pointer is on has its name beside it
//   the wheel          the drum: a mark goes over the icons, an icon a click, and shows for half a second (a
//                      yellow ring, the icon's name); KP_Enter, the drum's push, takes the icon it is on, as a
//                      touch on it would (screen.h: Drum). The mark goes past the bin: the drum does not clear.
//                      It goes through both pages, and the page it is on comes up
//   F3                 the next thing to pour, at once (the Next button), its page up
//   F1, Return         clears: a rainbow line wipes the picture down, sources and all (the A button; OK)
//   F2                 a shake by hand: everything loose is thrown into the air (the B button)
//   space              as a touch where the pointer is, for one step
//   the arrows         which way is down (only while no tilt sensor answers)
//   Escape, q          leave (the desktop's arrow in the top left corner is Escape; tapped twice it cuts the
//                      app off)
//
// The tilt sensor, if the board has one (the file $HUBBA_RUN/tilt, "x y z n": which way things fall, in g, and
// the shakes counted; written by Hubba 25 times a second): down is where it says, and the steeper the tilt the
// faster things fall; lying flat, within 2 degrees, nothing falls; a shake throws everything up. A twist of the
// panel stirs what is loose the other way round, as if it stayed behind (the gyro: the line "spin" of the file
// $HUBBA_RUN/motion, when the chip has one). With no sensor down is down the picture. (Kevin, 2026-12-26: "make
// the deadzone in the sand game basically nothign and use finer steps with the accelerometer and use the gyro to
// twist and stuff". The numbers to tune are in sand.h, under "the tilt sensor".)
//
// It begins by pouring a little sand across the top by itself: the screen is never empty, and what a touch
// does is shown. Nothing is kept: no file is written.
//
// It steps thirty times a second while anything moves or burns, and sleeps when a second has gone by with
// nothing doing (sand.h: step() says how many cells are at something). The picture goes to the X server only
// when it has changed. Measured on the board: at the end of this file.
//
//   sand            the toy, on $DISPLAY
//   sand --time     the same, and a line a second to stderr: steps, ms a step, ms a picture, cells at something
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <string>

#include "screen.h"

using namespace sand;

const double STEP_S = 1.0 / 30;
const int REST_STEPS = 30;  // steps with nothing doing before it sleeps (what grows and freezes is found by a throw of the dice: sand.h)
const int DEMO = 50;        // steps it pours by itself at the start
const double LOOK_S = 0.04;  // between two looks at the tilt sensor's files: as often as Hubba writes them (it was 0.1: a flick of the wrist is over in two of those)

static double clockS( clockid_t which = CLOCK_MONOTONIC ) {
    timespec t;
    clock_gettime( which, &t );
    return t.tv_sec + t.tv_nsec * 1e-9;
}

int main( int argc, char** argv ) {
    bool timing = argc > 1 && !strcmp( argv[ 1 ], "--time" );
    Display* d = XOpenDisplay( nullptr );
    if ( !d )
        return fprintf( stderr, "sand: no X display\n" ), 1;
    XSetIOErrorHandler( []( Display* ) -> int { _exit( 0 ); } );  // cut off by the desktop's arrow, or the X server gone: an end like any other
    int scr = DefaultScreen( d );
    XSetWindowAttributes a;
    a.override_redirect = True;  // the whole screen, and no window manager's frame
    a.background_pixel = 0;
    a.event_mask = ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask;
    Window win = XCreateWindow( d, RootWindow( d, scr ), 0, 0, SW, SH, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel | CWEventMask, &a );
    XStoreName( d, win, "Sand" );
    XClassHint hint = { (char*)"sand", (char*)"Sand" };
    XSetClassHint( d, win, &hint );
    long one = 1;  // the desktop's hold-still-to-click would pour by itself
    XChangeProperty( d, win, XInternAtom( d, "_HUBBA_NO_DWELL", False ), XA_CARDINAL, 32, PropModeReplace, (unsigned char*)&one, 1 );
    XChangeProperty( d, win, XInternAtom( d, "_HUBBA_DRUM_PUSH", False ), XA_CARDINAL, 32, PropModeReplace, (unsigned char*)&one, 1 );  // (the drum's push as a tap of KP_Enter, not as the A button, which clears here: desk/deskd.py)
    XMapRaised( d, win );
    GC gc = XCreateGC( d, win, 0, nullptr );
    static sand::Screen shown;  // (sand::, since Xlib has a Screen of its own)
    XImage* image = XCreateImage( d, DefaultVisual( d, scr ), DefaultDepth( d, scr ), ZPixmap, 0, (char*)shown.px, SW, SH, 32, 0 );
    if ( !image || image->bits_per_pixel != 32 )
        return fprintf( stderr, "sand: this X screen does not take 32 bits a pixel\n" ), 1;

    World w( SW, SH, CAP, WALLS, uint32_t( clockS( CLOCK_REALTIME ) * 1000 ) | 1 );
    std::vector<Source> sources;
    const std::string run = getenv( "HUBBA_RUN" ) ? getenv( "HUBBA_RUN" ) : "/run/hubba", tiltFile = run + "/tilt", motionFile = run + "/motion";
    int pour = 0, brush = MID, size = MID, speed = 1, hue = 0;  // what a touch pours (a place in POUR), the brush, the size it last was, how fast a source pours, the sand's colour now
    int page = 0;                                        // the page of the left column that is up (screen.h: THE PAGES)
    bool down = false, dirty = true;                     // the touch is down; the picture is to be drawn whatever the world says
    int px = SW / 2, py = SH / 2, lx = px, ly = py;      // the pointer, and where the touch last poured
    int wipe = -1, demo = DEMO, idle = 0, hand = DOWN;   // the clearing line's row; steps of the demo to come; steps with nothing doing; down as the arrows set it
    int hover = -1;                                      // the icon the pointer is on (its name shows)
    Drum drum;                                           // the drum's mark on the icons
    bool marked = false;                                 // ...is in the picture as it was last drawn
    bool sensor = false;
    long seen[ 2 ] = { NO_COUNT, NO_COUNT };
    Held held;                                           // the tilt as it is held (sand.h: steady())
    double woke[ 2 ] = { 0, 0 }, twist = 0;              // ...and as it last woke the world; the angle a step the panel is being twisted by (twistOf())
    double due = clockS( ), tiltDue = 0, said = due, stepMs = 0, drawMs = 0;
    int steps = 0, draws = 0, busy = 0;
    unsigned poured = 0, stepped = 0;
    auto clear = [ & ] { wipe = BAR_H, demo = 0, sources.clear( ); };
    auto take = [ & ]( int icon ) {  // an icon taken: by a touch on it, or by the drum's push while its mark is on it
        if ( icon < POURS )
            pour = icon;
        else if ( icon < I_SPEED )
            brush = icon - I_BRUSH, size = brush == SOURCE ? size : brush;
        else if ( icon == I_SPEED )
            speed = ( speed + 1 ) % SPEEDS;
        else if ( icon == I_MORE )
            page = ( page + 1 ) % PAGES;
        else if ( icon == I_SHAKE )
            w.shake( );
        else
            clear( ), drum.at = pour;  // (the mark off the bin: a push that comes late pours on, it does not clear again)
        dirty = true;
    };
    auto touch = [ & ]( int grains ) {  // what a touch does in a step where the pointer is: a source planted, or the brush from where it last was
        if ( brush == SOURCE && pours( POUR[ pour ] ) )
            return void( dirty |= plantSource( sources, w, px, py, POUR[ pour ], speed ) );
        const int b = brush == SOURCE ? size : brush;  // (the source brush, and a thing no source can be of: drawn, with the brush as it last was)
        if ( POUR[ pour ] == EMPTY )
            dropSources( sources, px, py, REACH[ b ] + 2 );
        pourAlong( w, lx, ly, px, py, POUR[ pour ], REACH[ b ], grains * GRAINS[ b ], hue, true );  // (over whatever is there)
    };

    for ( ;; ) {
        while ( XPending( d ) ) {
            XEvent e;
            XNextEvent( d, &e );
            if ( e.type == Expose ) {
                if ( e.xexpose.count == 0 )
                    XSetInputFocus( d, win, RevertToPointerRoot, CurrentTime ), dirty = true;  // (the keys are this window's: nothing else gives them to one without a frame)
                continue;
            }
            idle = 0;  // someone is at it
            if ( e.type == MotionNotify ) {
                px = e.xmotion.x, py = e.xmotion.y;
                if ( iconAt( px, py, page ) != hover && !down )
                    hover = iconAt( px, py, page ), dirty = true;
            } else if ( e.type == ButtonPress || e.type == ButtonRelease ) {
                px = e.xbutton.x, py = e.xbutton.y;
                unsigned b = e.xbutton.button;
                if ( e.type == ButtonRelease ) {
                    down = down && b != Button1;
                } else if ( b == Button4 || b == Button5 ) {
                    drum.turn( b == Button5 ? 1 : -1, clockS( ) ), page = pageOf( drum.at, page ), dirty = true;  // (it points; the push takes. The page the mark is on comes up)
                } else if ( b == Button1 && iconAt( px, py, page ) >= 0 ) {
                    drum.at = iconAt( px, py, page );  // (the drum goes on from what was touched)
                    take( drum.at );
                } else if ( b == Button1 ) {
                    lx = px, ly = py, demo = 0;
                    if ( brush == SOURCE && pours( POUR[ pour ] ) )
                        touch( 1 );  // (one to a touch: it is not drawn along)
                    else
                        down = true;
                }
            } else if ( e.type == KeyPress ) {
                KeySym k = XLookupKeysym( &e.xkey, 0 );
                if ( k == XK_q || k == XK_Escape )
                    return XCloseDisplay( d ), 0;
                if ( k == XK_F3 ) {
                    pour = ( pour + 1 ) % POURS, page = pageOf( pour, page ), dirty = true;
                } else if ( k == XK_KP_Enter ) {  // the drum's push: the icon its mark is on
                    drum.push( clockS( ) ), page = pageOf( drum.at, page );  // (its page up, if a touch on "more" turned it away since)
                    take( drum.at );
                } else if ( k == XK_F1 || k == XK_Return ) {
                    clear( );
                } else if ( k == XK_F2 ) {
                    w.shake( );
                } else if ( k == XK_space && iconAt( px, py, page ) < 0 ) {
                    lx = px, ly = py, touch( 3 );
                } else if ( !sensor && ( k == XK_Down || k == XK_Left || k == XK_Up || k == XK_Right ) ) {
                    hand = k == XK_Right ? 0 : k == XK_Down ? 2 : k == XK_Left ? 4 : 6;
                    w.turn( hand );
                }
            }
        }

        double now = clockS( );
        if ( now >= tiltDue ) {  // the tilt sensor: 25 looks a second while it answers, two while it does not
            double v[ 3 ], spin[ 3 ];
            long n = 0;
            char text[ 301 ];
            auto fresh = [ & ]( const std::string& file ) {  // one of Hubba's files into `text` -> whether it is there, and written in the last half second (older: Hubba is not writing it)
                struct stat st;
                memset( text, 0, sizeof text );
                if ( stat( file.c_str( ), &st ) || clockS( CLOCK_REALTIME ) - ( st.st_mtim.tv_sec + st.st_mtim.tv_nsec * 1e-9 ) > 0.5 )
                    return false;
                int fd = open( file.c_str( ), O_RDONLY | O_NONBLOCK );
                if ( fd < 0 )
                    return false;
                ssize_t got = read( fd, text, sizeof text - 1 );
                close( fd );
                return got > 0;
            };
            bool there = fresh( tiltFile ) && tiltParse( text, v, &n );
            if ( there ) {
                steady( held, v[ 0 ], v[ 1 ] );
                Down to = downOf( held.x, held.y, w.base );
                if ( ( to.k < 0 ) != ( w.base < 0 ) || tilted( woke, held.x, held.y ) )  // (flat and now not, or the other way; or the tilt gone on from where it last woke it: whatever rested may run again)
                    idle = 0;
                w.lean( to.k, to.part, to.fall ), sensor = true;
                if ( shaken( seen, n ) )
                    w.shake( ), idle = 0;
                bool was = twist != 0;
                twist = fresh( motionFile ) && spinParse( text, spin ) ? twistOf( spin[ 2 ], STEP_S ) : 0;
                if ( twist != 0 && !was )
                    idle = 0;  // (a twist begins. It stays awake for as long as the twist moves something: the step, below)
            } else if ( sensor ) {
                sensor = false, twist = 0, w.turn( hand ), idle = 0;
            }
            tiltDue = now + ( there ? LOOK_S : 0.5 );
        }

        bool awake = down || wipe >= 0 || demo > 0 || idle < REST_STEPS;
        if ( awake && now >= due ) {
            due = due + STEP_S < now ? now + STEP_S : due + STEP_S;  // (late by more than a step: not made up for)
            if ( demo > 0 ) {  // a little sand across the top, by itself
                int x = 24 + ( DEMO - demo ) * ( SW - 48 ) / DEMO;
                pourAlong( w, x, BAR_H + 8, x, BAR_H + 8, SAND, 2, 5, hue );
                demo--;
            }
            if ( down )
                touch( 1 ), lx = px, ly = py;
            bool sandy = false;  // a source of sand that still pours: its pile is striped too
            for ( const Source& s : sources )
                sandy |= s.what == SAND;
            sandy = runSources( w, sources, stepped++, hue ) > 0 && sandy;
            if ( ( down && POUR[ pour ] == SAND ) || demo > 0 || sandy )
                hue = ( ++poured % 3 ) ? hue : ( hue + 1 ) % HUES;  // the sand's colour goes round as it pours: the piles are striped
            if ( wipe >= 0 ) {
                int to = wipe + 6 > SH ? SH : wipe + 6;
                w.clearRows( wipe, to );
                wipe = to >= SH ? -1 : to;
                w.changed = true;
            }
            double began = clockS( );
            int stirred = twist != 0 ? w.twist( twist ) : 0;  // (before the step: what is stirred falls on in it)
            busy = w.step( ) + stirred;
            stepMs += ( clockS( ) - began ) * 1000, steps++;
            idle = busy ? 0 : idle + 1;
        }

        if ( marked != drum.lit( now ) )  // the drum's mark came, or its half second is over
            dirty = true;
        if ( dirty || w.changed ) {
            double began = clockS( );
            marked = drum.lit( began );
            shown.world( w, sources, pour, brush, speed, hue, wipe, down ? -1 : hover, marked ? drum.at : -1, page ), w.changed = false;
            XPutImage( d, win, gc, image, 0, 0, 0, 0, SW, SH );
            dirty = false;
            drawMs += ( clockS( ) - began ) * 1000, draws++;
        }
        XFlush( d );

        now = clockS( );
        if ( timing && now - said >= 1 ) {
            fprintf( stderr, "%d steps, %.2f ms a step, %d pictures, %.2f ms a picture, %d cells at something, %d bright\n", steps, steps ? stepMs / steps : 0, draws, draws ? drawMs / draws : 0, busy, w.bright( ) );
            said = now, steps = draws = 0, stepMs = drawMs = 0;
        }
        double wait = awake ? due - now : tiltDue - now;  // asleep: until the next look at the tilt sensor, or a touch
        if ( marked && drum.until - now < wait )
            wait = drum.until - now > 0.005 ? drum.until - now : 0.005;  // (...or until the mark is to go)
        if ( !XPending( d ) && wait > 0 ) {
            pollfd p = { ConnectionNumber( d ), POLLIN, 0 };
            poll( &p, 1, int( wait * 1000 ) + 1 );
        }
    }
}
