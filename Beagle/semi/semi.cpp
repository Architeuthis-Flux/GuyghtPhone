// Semi: a semiconductor and electrodynamics simulator on the whole 135 x 160 screen, after Brandon Li's SemiSim
// (https://brandonli.net/semisim/, GPL-3, and so is this: semi.h says what of it follows his code). semi.h is the world, the step and his
// file format; examples.h the scenarios; screen.h the app and what it shows; this is the window (../kitx.h).
//
//   semi                  the app, on $DISPLAY: the design it was left with, or the first example, running
//   semi FILE.semisim     ...with that file opened (one of his web version's, or one saved here)
//   semi --time           and a line a second to stderr: ticks, ms a tick, pictures, ms a picture, light
//   semi --bench [N]      no window: how long a step, the potential and a picture take here (under a minute on the board)
//
// The examples come up already at rest from the files in $SEMI_EXAMPLES (as it comes: the folder `examples`
// beside this program; `make examples` on a fast machine makes them); one that is not there is built by code
// and comes to rest on the screen. Designs are kept in $SEMI_FOLDER (as it comes: ~/Semis), as semi-0001.semisim and so on: files of his web
// version's format. Needs /usr/include/X11/Xlib.h: the board. On the Mac a step of a diode with its leads is 0.07 ms at 128 and 0.15 ms at
// 256 (check_semi says; `semi --bench` says it for the machine it runs on).
#include "../kitx.h"
#include "screen.h"

// semi --bench [N]: how long the parts of a frame take on this machine, with no X at all (it runs over ssh). A line each: a step of the diode and
// the MOSFET examples at 128, of the diode at 256 and of an empty world (N steps each, 200 as it comes, after a short run-in: the cost of a step
// hardly depends on how settled the world is); two turns of the potential; a picture with the E view, with no view, and with only the pointer moved.
static int bench( int steps ) {
    using namespace semi;
    auto stepOf = [ & ]( const char* what, int example, int n, int count ) {
        World w( 128 ), big( 2 ), *u = &w;
        if ( example >= 0 )
            buildExample( w, example );
        if ( n == 256 )
            resized( w, big, 256 ), u = &big;
        u->rest( example >= 0 ? 150 : 0 ), u->run( example >= 0 ? 250 : 20 );
        double t = clockS( );
        u->run( count );
        t = clockS( ) - t;
        printf( "%-34s %8.3f ms a step   (%d steps, %zu conducting cells)\n", what, t / count * 1e3, count, u->carriers.size( ) ), fflush( stdout );
    };
    stepOf( "step, empty world, 128", -1, 128, steps );
    stepOf( "step, PN Junction Diode, 128", 12, 128, steps );
    stepOf( "step, N-MOSFET (Enh.), 128", 15, 128, steps );
    stepOf( "step, PN Junction Diode, 256", 12, 256, steps / 2 > 0 ? steps / 2 : 1 );
    char folder[] = "/tmp/semi-bench-XXXXXX";
    if ( !mkdtemp( folder ) )
        return 1;
    static Semi a( folder );
    static kit::Picture p;
    a.example( 12 ), a.advance( 100 ), a.banner.clear( );
    auto timed = [ & ]( const char* what, int count, auto work ) {
        double t = clockS( );
        for ( int k = 0; k < count; k++ )
            work( );
        printf( "%-34s %8.3f ms\n", what, ( clockS( ) - t ) / count * 1e3 ), fflush( stdout );
    };
    timed( "potential, two turns, 128", 20, [ & ] { a.w.potential( 2 ); } );
    a.w.view = S_E, a.w.viewVec = V_NONE;
    timed( "picture, E view", 20, [ & ] { a.dirty = a.worldDue = true, a.draw( p ); } );
    a.w.view = S_NONE;
    timed( "picture, no view", 20, [ & ] { a.dirty = a.worldDue = true, a.draw( p ); } );
    timed( "picture, only the pointer moved", 20, [ & ] { a.dirty = true, a.draw( p ); } );
    a.w.view = S_POTENTIAL, a.w.viewVec = V_CURRENT, a.w.perFrame = 100;
    long before = a.w.steps;
    double t = clockS( ), now = 10;
    a.kept = true;  // (nothing is kept from here: no child, no file)
    for ( int k = 0; k < 25; k++ )
        a.tick( now = 10 + clockS( ) - t ), a.draw( p );
    t = clockS( ) - t;
    printf( "%-34s %8.3f ms a frame, %.0f steps a second (25 frames: potential view, arrows, probes)\n", "the app, running the diode", t / 25 * 1e3, ( a.w.steps - before ) / t );
    rmdir( folder );
    return 0;
}

int main( int argc, char** argv ) {
    bool timing = false;
    std::string file;
    for ( int n = 1; n < argc; n++ )
        if ( !strcmp( argv[ n ], "--time" ) )
            timing = true;
        else if ( !strcmp( argv[ n ], "--bench" ) )
            return bench( n + 1 < argc && atoi( argv[ n + 1 ] ) > 0 ? atoi( argv[ n + 1 ] ) : 200 );
        else
            file = argv[ n ];
    static semi::Semi app( semi::designFolder( ), file, false );
    char real[ 4096 ];  // the examples as files: $SEMI_EXAMPLES, or the folder `examples` beside this program
    std::string self = realpath( argv[ 0 ], real ) ? real : argv[ 0 ];
    app.examples = getenv( "SEMI_EXAMPLES" ) ? getenv( "SEMI_EXAMPLES" ) : self.substr( 0, self.rfind( '/' ) == std::string::npos ? 0 : self.rfind( '/' ) ) + "/examples";
    return kit::run( app, "Semi", "semi", timing );
}
