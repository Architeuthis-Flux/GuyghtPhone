// appsim: Sand, Circuit or Semi with no X server and no device: the app's own world, rules and picture (their
// sand.h / screen.h, as the board's programs have them), its pointer played from a file, its pictures kept in one.
// For the docs' films (README.md), where the device is not to hand. One source, three programs:
//
//   sandsim.out EVENTS OUT            (c++ -DAPP_SAND)
//   circuitsim.out EVENTS OUT [FILE]  (c++ -DAPP_CIRCUIT; FILE: a circuit in Falstad's text format to begin with)
//   semisim.out EVENTS OUT [FILE]     (c++ -DAPP_SEMI; FILE: a design to begin with)
//
// EVENTS   lines "T m X Y" (the pointer moved to pixel X, Y at T seconds), "T b 1" (the touch came down), "T b 0"
//          (it went up): what the desktop makes of the fit's lines (desk/probe.py, through scenes.py). The last
//          line's time is the end.
// OUT      a folder: screen.bgrx, every picture that differs from the one before, thirty a second at the most,
//          135 x 160 x 4 bytes each (blue, green, red, nothing: an X screen's), and screen.txt, each one's time. The
//          same two files record.py leaves of the real desktop.
//
// The clock is the file's, not the wall's: a run of ten seconds takes as long as its sums do, and two runs of one
// file are the same film. What is NOT here, being the desktop's: its arrow in the top left corner, and the keys.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#if defined( APP_SAND )
#include "../sand/screen.h"
#elif defined( APP_CIRCUIT )
#include "../circuit/screen.h"
#else
#include "../semi/screen.h"
#endif

struct Event {
    double t;
    char what;
    int x, y;
};

static std::vector<Event> readEvents( const char* path ) {
    std::vector<Event> out;
    FILE* f = fopen( path, "r" );
    if ( !f )
        return perror( path ), out;
    for ( char line[ 120 ]; fgets( line, sizeof line, f ); ) {
        Event e{ 0, 0, 0, 0 };
        if ( sscanf( line, "%lf %c %d %d", &e.t, &e.what, &e.x, &e.y ) >= 3 )
            out.push_back( e );
    }
    fclose( f );
    return out;
}

struct Film {  // the pictures that differ, thirty a second at the most
    FILE *pictures, *times;
    std::vector<uint32_t> last;
    double due = 0;
    int kept = 0;
    Film( const std::string& out ) : pictures( fopen( ( out + "/screen.bgrx" ).c_str( ), "wb" ) ), times( fopen( ( out + "/screen.txt" ).c_str( ), "w" ) ) { }
    void look( double t, const uint32_t* px, int n ) {
        if ( t < due )
            return;
        due += 1.0 / 30;
        if ( !last.empty( ) && !memcmp( last.data( ), px, n * 4 ) )
            return;
        last.assign( px, px + n );
        fwrite( px, 4, n, pictures ), fprintf( times, "%.4f\n", t ), kept++;
    }
};

int main( int argc, char** argv ) {
    if ( argc < 3 )
        return fprintf( stderr, "%s EVENTS OUT [FILE]   (the top of sim/appsim.cpp)\n", argv[ 0 ] ), 2;
    std::vector<Event> events = readEvents( argv[ 1 ] );
    if ( events.empty( ) )
        return fprintf( stderr, "%s: no events in %s\n", argv[ 0 ], argv[ 1 ] ), 1;
    Film film( argv[ 2 ] );
    if ( !film.pictures || !film.times )
        return perror( argv[ 2 ] ), 1;
    const double ends = events.back( ).t;
    size_t n = 0;
    int px = 67, py = 80;

#if defined( APP_SAND )
    // sand/sand.cpp's loop, less its window, its keys, the drum and the tilt sensor (down is down the picture)
    using namespace sand;
    const double STEP_S = 1.0 / 30;
    static sand::Screen shown;
    World w( SW, SH, CAP, WALLS, 20261228 | 1 );
    std::vector<Source> sources;
    int pour = 0, brush = MID, size = MID, speed = 1, hue = 0, page = 0, lx = px, ly = py, wipe = -1, demo = 50, hover = -1;
    bool down = false;
    unsigned poured = 0, stepped = 0;
    auto take = [ & ]( int icon ) {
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
            wipe = BAR_H, demo = 0, sources.clear( );
    };
    auto touch = [ & ]( int grains ) {
        if ( brush == SOURCE && pours( POUR[ pour ] ) )
            return void( plantSource( sources, w, px, py, POUR[ pour ], speed ) );
        const int b = brush == SOURCE ? size : brush;
        if ( POUR[ pour ] == EMPTY )
            dropSources( sources, px, py, REACH[ b ] + 2 );
        pourAlong( w, lx, ly, px, py, POUR[ pour ], REACH[ b ], grains * GRAINS[ b ], hue, true );
    };
    for ( double t = 0; t <= ends; t += STEP_S ) {
        for ( ; n < events.size( ) && events[ n ].t <= t; n++ ) {
            const Event& e = events[ n ];
            if ( e.what == 'm' ) {
                px = e.x, py = e.y;
                if ( !down )
                    hover = iconAt( px, py, page );
            } else if ( e.x == 0 ) {
                down = false;
            } else if ( iconAt( px, py, page ) >= 0 ) {
                take( iconAt( px, py, page ) );
            } else {
                lx = px, ly = py, demo = 0;
                if ( brush == SOURCE && pours( POUR[ pour ] ) )
                    touch( 1 );
                else
                    down = true;
            }
        }
        if ( demo > 0 ) {
            int x = 24 + ( 50 - demo ) * ( SW - 48 ) / 50;
            pourAlong( w, x, BAR_H + 8, x, BAR_H + 8, SAND, 2, 5, hue );
            demo--;
        }
        if ( down )
            touch( 1 ), lx = px, ly = py;
        bool sandy = false;
        for ( const Source& s : sources )
            sandy |= s.what == SAND;
        sandy = runSources( w, sources, stepped++, hue ) > 0 && sandy;
        if ( ( down && POUR[ pour ] == SAND ) || demo > 0 || sandy )
            hue = ( ++poured % 3 ) ? hue : ( hue + 1 ) % HUES;
        if ( wipe >= 0 ) {
            int to = wipe + 6 > SH ? SH : wipe + 6;
            w.clearRows( wipe, to );
            wipe = to >= SH ? -1 : to;
        }
        w.step( );
        shown.world( w, sources, pour, brush, speed, hue, wipe, down ? -1 : hover, -1, page );
        film.look( t, shown.px, SW * SH );
    }
#else
    // ../kitx.h's loop, less its window: the app is told the time, so the clock is this file's
    char folder[] = "/tmp/appsim-XXXXXX";
    if ( !mkdtemp( folder ) )
        return perror( folder ), 1;
    std::string here = argv[ 0 ];
    here = here.rfind( '/' ) == std::string::npos ? "." : here.substr( 0, here.rfind( '/' ) );
#if defined( APP_CIRCUIT )
    static cir::Circuit app( folder, getenv( "CIRCUIT_EXAMPLES" ) ? getenv( "CIRCUIT_EXAMPLES" ) : here + "/../circuit/examples" );
    if ( argc > 3 ) {
        std::string text;
        if ( !cir::readFile( argv[ 3 ], text ) )
            return fprintf( stderr, "cannot read %s\n", argv[ 3 ] ), 1;
        app.load( text );
    }
#else
    static semi::Semi app( folder, argc > 3 ? argv[ 3 ] : "", false );
    app.examples = getenv( "SEMI_EXAMPLES" ) ? getenv( "SEMI_EXAMPLES" ) : here + "/../semi/examples";
#endif
    static kit::Picture shown;
    shown.clear( );
    for ( double t = 0; t <= ends; ) {
        for ( ; n < events.size( ) && events[ n ].t <= t; n++ ) {
            const Event& e = events[ n ];
            if ( e.what == 'm' )
                px = e.x, py = e.y, app.move( px, py );
            else if ( e.x )
                app.move( px, py ), app.press( px, py );
            else
                app.release( px, py );
        }
        double wait = app.tick( 10 + t );
        app.draw( shown );
        film.look( t, shown.px, kit::SW * kit::SH );
        t += wait < 0.004 ? 0.004 : wait > 1.0 / 60 ? 1.0 / 60 : wait;
    }
#endif
    printf( "%s: %.1f s, %d pictures kept\n", argv[ 0 ], ends, film.kept );
    return 0;
}
