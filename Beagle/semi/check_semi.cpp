// The check of Semi: the step against answers known beforehand (semi.h), his file read and written back, every
// example held to what its name promises (examples.h), and the app's screens driven as a pointer drives them
// (screen.h): `make check`, about a minute. No X: it builds wherever there is a compiler. Its files go to a
// folder of its own under /tmp, never to ~/Semis.
//   check_semi FOLDER   instead: pictures of every screen written there, and example-pn.semisim for his web page.
#include <stdio.h>

#include <dirent.h>
#include "screen.h"

using namespace semi;

static int failed;
static char line[ 900 ];
static void check( bool ok, const char* what ) {
    printf( "  %s  %s\n", ok ? "ok  " : "FAIL", what );
    fflush( stdout );
    failed += !ok;
}
static bool near( double a, double b, double rel ) { return fabs( a - b ) <= rel * fabs( b ); }
static double worstOf( const std::vector<double>& a ) {
    double m = 0;
    for ( double v : a )
        m = std::max( m, fabs( v ) );
    return m;
}
static double differ( const std::vector<double>& a, const std::vector<double>& b ) {
    double m = 0;
    for ( size_t k = 0; k < a.size( ) && k < b.size( ); k++ )
        m = std::max( m, fabs( a[ k ] - b[ k ] ) );
    return a.size( ) == b.size( ) ? m : 1e300;
}

// ---- worlds the checks are made on ----
static World ring( double setting ) {  // a square ring of metal 4 thick, its middle line 256 cells round, 20 of them a source
    World w( 128 );
    const Material me = made( METAL );
    w.box( 30, 30, 97, 33, me ), w.box( 30, 94, 97, 97, me ), w.box( 30, 30, 33, 97, me ), w.box( 94, 30, 97, 97, me );
    w.box( 50, 30, 69, 33, made( EMF, MAX_EMF * setting / 50, 0 ) );
    w.clamps.push_back( { 64, 101, 64, 90, 0 } );
    w.settle( );
    return w;
}
static World pulse( bool absorb, bool dielectric ) {  // a plane wave packet in Ey and Hz, going to the right from cell 40
    World w( 2 );
    w.absorbing = absorb, w.simspeed = 20;
    w.size( 128 );
    if ( dielectric ) {
        for ( Material& a : w.mat )
            a = made( DIELECTRIC );
        w.rebuild( 0, 0, 127, 127 );
    }
    const double z = sqrt( MU0 / ( EPS0 * ( dielectric ? DIELECTRIC_EPS : 1 ) ) );
    for ( int j = 0; j < 127; j++ )
        for ( int i = 1; i < 127; i++ )
            w.Ey[ size_t( w.at( i, j ) ) ] = 1e3 * exp( -( i - 40.0 ) * ( i - 40.0 ) / 72 ), w.Hz[ size_t( w.at( i, j ) ) ] = 1e3 * exp( -( i - 39.5 ) * ( i - 39.5 ) / 72 ) / z;
    return w;
}
static double middle( const World& w ) {  // where the packet is, along the middle row
    double sum = 0, at = 0;
    for ( int i = 1; i < 127; i++ ) {
        double e = w.Ey[ size_t( w.at( i, 64 ) ) ];
        sum += e * e, at += i * e * e;
    }
    return at / sum;
}
static double energy( const World& w ) {
    double sum = 0, v;
    for ( int j = 1; j < w.N - 1; j++ )
        for ( int i = 1; i < w.N - 1; i++ )
            if ( w.scalar( S_ENERGY, i, j, v ) )
                sum += v;
    return sum;
}
static World junk( unsigned seed, bool absorb ) {  // whatever a hand could paint: boxes of every material, sources any way, switches open and shut
    World w( 2 );
    w.absorbing = absorb, w.simspeed = 20;
    w.size( 128 );
    auto dice = [ & ]( int n ) { return seed = seed * 1664525u + 1013904223u, int( ( seed >> 8 ) % unsigned( n ) ); };
    for ( int k = 0; k < 70; k++ ) {
        int x = 12 + dice( 100 ), y = 12 + dice( 100 );
        Material a = made( PALETTE[ dice( 20 ) ], MAX_EMF * ( dice( 101 ) - 50 ) / 50, dice( 8 ) * PI / 4 );
        a.activated = a.type == SWITCH ? dice( 2 ) : 1;
        w.box( x, y, x + dice( 30 ), y + dice( 30 ), a );
    }
    w.settle( );
    return w;
}
static double sumOf( const World& w, int view ) {
    double sum = 0, v;
    for ( int j = 1; j < w.N - 1; j++ )
        for ( int i = 1; i < w.N - 1; i++ )
            if ( w.scalar( view, i, j, v ) )
                sum += v;
    return sum;
}

// ---- the examples ----
struct Told {
    const char* how;  // "works as named", or what fell short
    std::string what;
};
static World built( int e ) {  // an example at rest, its sources about to come on
    World w( 128 );
    buildExample( w, e );
    w.run( w.resting );
    return w;
}
static World turned( World w, int e, int knob, double setting, int steps ) {  // ...with a source set, and run
    if ( setting != 99 )
        w.setSource( LIST[ e ].knob[ knob ][ 0 ], LIST[ e ].knob[ knob ][ 1 ], setting ), w.settle( );
    w.run( steps );
    w.potential( );
    return w;
}
static const char* const SHIPPED = "examples";  // the examples as files (make examples), beside the check as beside the app
static bool promise( int e, std::string& what ) {  // held to its name from its shipped file as it loads: no step of rest is run here
    char t[ 400 ] = "";
    bool ok = false;
    World w( 128 );
    if ( !shippedExample( w, e, SHIPPED ) )
        return what = "its file is not in examples/ (make examples)", false;
    const std::string name = LIST[ e ].name;
    auto I = []( const World& a, size_t k = 0 ) { return a.clamps[ k ].current; };
    auto V = []( const World& a, size_t k = 0 ) { return a.probes[ k ].potential; };
    if ( name == "Circuit" ) {
        World a = turned( w, e, 0, 99, 1500 ), b = a;
        b.throwSwitch( 60, 35 ), b.settle( );
        int turns = 0;
        double was = I( a ), at1500 = 0;
        for ( int s = 250; s <= 8000; s += 250 ) {  // (the open loop is a coil and a capacitor: what it does on the way to nothing is told, not assumed)
            b.run( 250 ), b.read( );
            turns += was * I( b ) < 0, was = I( b ), at1500 = s == 1500 ? I( b ) : at1500;
        }
        snprintf( t, sizeof t, "%.4f A round the loop; with the switch opened %.2g A after 1500 steps and %.2g A after 8000, its way changing %d times on the way down", I( a ), at1500, I( b ), turns ), ok = I( a ) > 0.05 && fabs( I( b ) ) < 1e-3 * I( a );
    } else if ( name == "Resistor" ) {
        World a = turned( w, e, 0, 99, 3000 );
        snprintf( t, sizeof t, "%.4f V across the resistor and %.4f V half way along it (%.4f A)", V( a ), V( a, 1 ), I( a ) ), ok = V( a ) > 0.2 && near( V( a, 1 ), V( a ) / 2, 0.05 );
    } else if ( name == "RC Circuit" ) {
        World a = turned( w, e, 0, 99, 300 ), b = turned( a, e, 0, 99, 1200 ), c = turned( b, e, 0, 99, 10500 );
        snprintf( t, sizeof t, "the plates at %.3f V after 300 steps, %.3f after 1500, %.3f after 12000 (the source is 0.575 V); the current from %.4f A to %.5f A", V( a ), V( b ), V( c ), I( a ), I( c ) );
        ok = V( a ) < V( b ) && V( b ) < 0.75 * V( c ) && near( V( c ), 0.575, 0.03 ) && fabs( I( c ) ) < 0.05 * I( a );
    } else if ( name == "Electric Dipole" ) {
        World a = turned( w, e, 0, 99, 200 );
        double ex, ey;
        a.fieldAt( a.at( 64, 62 ), ex, ey );
        snprintf( t, sizeof t, "%.3f V beside the + charge, %.3f V beside the -, a field of %.3g V/m from one to the other between them", V( a ), V( a, 1 ), ex ), ok = V( a ) > 0.1 && V( a, 1 ) < -0.1 && ex > 1e4 && fabs( ey ) < 0.05 * ex;
    } else if ( name == "Ohm's Law" ) {
        World a = turned( w, e, 0, 10, 2500 ), b = turned( w, e, 0, 20, 2500 );
        snprintf( t, sizeof t, "%.5f A at a source of 10, %.5f A at 20: %.4f times", I( a ), I( b ), I( b ) / I( a ) ), ok = I( a ) > 0.01 && near( I( b ) / I( a ), 2, 0.02 );
    } else if ( name == "LC Circuit" ) {
        int turns = 0, firstAt = 0, lastAt = 0;
        double was = 0, most = 0;
        for ( int s = 0; s < 4000; s += 25 ) {
            w.run( 25 ), w.read( );
            most = std::max( most, fabs( I( w ) ) );
            if ( was * I( w ) < 0 )
                turns++, firstAt = firstAt ? firstAt : s, lastAt = s;
            was = I( w );
        }
        snprintf( t, sizeof t, "the current reaches %.3f A and changes its way %d times in 4000 steps, a swing every %d steps", most, turns, turns > 1 ? 2 * ( lastAt - firstAt ) / ( turns - 1 ) : 0 ), ok = turns >= 3 && most > 0.01;
    } else if ( name == "Maze" ) {
        World a = turned( w, e, 0, 99, 6000 );
        snprintf( t, sizeof t, "%.4f A down the way that goes through, %.2g A in the way that ends", fabs( I( a ) ), fabs( I( a, 1 ) ) ), ok = fabs( I( a ) ) > 0.05 && fabs( I( a, 1 ) ) < 1e-5 * fabs( I( a ) );
    } else if ( name == "Galvani Potential" ) {
        World a = turned( w, e, 0, 99, 6000 );
        snprintf( t, sizeof t, "the low-W metal %.4f V above the high-W one (0.6 by their work functions), %.2g A round the ring", V( a, 1 ) - V( a ), fabs( I( a ) ) ), ok = near( V( a, 1 ) - V( a ), 0.6, 0.01 ) && fabs( I( a ) ) < 1e-8;
    } else if ( name == "Bridge Rectifier" ) {
        World a = turned( w, e, 0, 99, 4000 ), b = turned( w, e, 0, -40, 4000 );
        snprintf( t, sizeof t, "%.4f A through the load with the source one way, %.4f A the same way with it the other", I( a ), I( b ) ), ok = I( a ) > 0.05 && I( b ) > 0.05;
    } else if ( name == "Electrostatic Shielding" ) {
        World a = turned( w, e, 0, 99, 1500 ), b = a;
        b.box( 70, 49, 99, 78, Material( ) ), b.settle( ), b.run( 500 ), b.potential( );
        double in, out;
        a.scalar( S_E, 84, 63, in ), b.scalar( S_E, 84, 63, out );
        snprintf( t, sizeof t, "%.3g V/m inside the box, %.3g V/m at the same place with the box taken away", in, out ), ok = out > 1e4 && in < 0.02 * out;
    } else if ( name == "Inductor" ) {
        World a = turned( w, e, 0, 99, 600 ), b = turned( a, e, 0, 99, 19400 ), bare = w;
        bare.box( 54, 54, 73, 73, Material( ) ), bare.settle( ), bare.run( 600 ), bare.read( );
        snprintf( t, sizeof t, "%.4f A after 600 steps and %.4f A after 20000 with the core; %.4f A after 600 without it", I( a ), I( b ), I( bare ) ), ok = I( a ) < 0.35 * I( b ) && I( bare ) > 0.8 * I( b );
    } else if ( name == "Transformer" ) {
        World a = turned( w, e, 0, 99, 1000 ), b = turned( a, e, 0, 99, 19000 );
        snprintf( t, sizeof t, "at 1000 steps %.4f A in the primary and %.4f A in the secondary; at 20000, %.4f A and %.4f A", I( a ), I( a, 1 ), I( b ), I( b, 1 ) );
        ok = I( a ) > 0.02 && I( a, 1 ) < -0.1 * I( a ) && fabs( I( b, 1 ) ) < 0.3 * fabs( I( a, 1 ) ) && I( b ) > I( a );
    } else if ( name == "PN Junction Diode" || name == "Schottky Diode" ) {
        World a = turned( w, e, 0, 99, 6000 ), b = turned( w, e, 0, -20, 6000 );
        snprintf( t, sizeof t, "%.4f A forward, %.2g A with the source turned round: %.0f times", I( a ), I( b ), fabs( I( a ) / I( b ) ) ), ok = I( a ) > 0.005 && fabs( I( b ) ) < I( a ) / 50;
    } else if ( name == "Light-Emitting Diode" ) {
        World a = turned( w, e, 0, 99, 6000 );
        double dark = sumOf( w, S_LIGHT ), lit = sumOf( a, S_LIGHT ), best = 0, v;
        int at = 0;
        for ( int i = 44; i <= 83; i++ )
            if ( a.scalar( S_LIGHT, i, 90, v ) && v > best )
                best = v, at = i;
        snprintf( t, sizeof t, "%.4f A forward; light %.3g W/m3 summed over the cells against %.3g at rest, brightest at cell %d (the junction is at 63 | 64)", I( a ), lit, dark, at ), ok = I( a ) > 0.01 && lit > 1e4 * ( dark + 1 ) && at > 54 && at < 74;
    } else if ( name == "BJT (NPN)" || name == "BJT (PNP)" ) {
        World a = turned( w, e, 1, 99, 12000 ), b = turned( w, e, 1, 0, 6000 );
        snprintf( t, sizeof t, "collector %.5f A for a base current of %.5f A (%.1f times); collector %.2g A with the base's source at 0", I( a ), I( a, 1 ), I( a ) / I( a, 1 ), I( b ) );
        ok = I( a ) > 5e-4 && I( a ) > 1.2 * I( a, 1 ) && I( a, 1 ) > 0 && fabs( I( b ) ) < I( a ) / 100;
    } else if ( name == "N-MOSFET (Enh.)" ) {
        World a = turned( w, e, 1, 99, 8000 ), b = turned( w, e, 1, 0, 8000 );
        snprintf( t, sizeof t, "drain %.4f A with the gate at %.2f V, %.2g A with its source at 0", I( a ), V( a ), I( b ) ), ok = I( a ) > 0.05 && fabs( I( b ) ) < I( a ) / 50;
    } else if ( name == "N-MOSFET (Dep.)" ) {
        World a = turned( w, e, 1, 99, 6000 ), b = turned( w, e, 1, -45, 6000 );
        snprintf( t, sizeof t, "drain %.4f A with the gate's source at 0, %.2g A with the gate at %.2f V", I( a ), I( b ), V( b ) ), ok = I( a ) > 0.03 && fabs( I( b ) ) < I( a ) / 50;
    } else if ( name == "N-JFET" ) {
        World a = turned( w, e, 1, 99, 5000 ), b = turned( w, e, 1, -50, 5000 );
        snprintf( t, sizeof t, "drain %.4f A with the gate's source at 0, %.4f A with the gate at %.2f V: %.1f times less", I( a ), I( b ), V( b ), I( a ) / I( b ) ), ok = I( a ) > 0.01 && I( b ) < I( a ) / 5 && I( b ) > 0;
    } else if ( name == "PN Junctions" ) {
        World a = turned( w, e, 0, 99, 8000 );
        double heavy = V( a, 0 ) - V( a, 1 ), plain = V( a, 2 ) - V( a, 3 ), light_ = V( a, 4 ) - V( a, 5 ), left[ 3 ];
        for ( int k = 0; k < 3; k++ )  // the majority's share of its doping eight cells from the junction
            left[ k ] = -a.rho_n[ size_t( a.at( 55, 39 + k * 30 ) ) ] / a.rho_back[ size_t( a.at( 55, 39 + k * 30 ) ) ];
        snprintf( t, sizeof t, "N over P by %.4f V heavy (%.4f by the formula), %.4f plain (%.4f), %.4f light; eight cells from the junction %.0f, %.0f and %.0f %% of the electrons are there", heavy,
                  KT_E * log( DOPING_HEAVY * DOPING_HEAVY / 1e32 ), plain, KT_E * log( DOPING * DOPING / 1e32 ), light_, left[ 0 ] * 100, left[ 1 ] * 100, left[ 2 ] * 100 );
        ok = near( heavy, KT_E * log( DOPING_HEAVY * DOPING_HEAVY / 1e32 ), 0.02 ) && near( plain, KT_E * log( DOPING * DOPING / 1e32 ), 0.05 ) && light_ < plain && light_ > 0.1 && left[ 0 ] > left[ 1 ] && left[ 1 ] > left[ 2 ];
    }
    what = t;
    return ok && w.sane( );
}

// ---- the pointer ----
static void tap( Semi& a, int x, int y ) { a.move( x, y ), a.press( x, y ), a.release( x, y ); }
static void tapCell( Semi& a, int i, int j ) { tap( a, a.pixelX( i ), a.pixelY( j ) ); }
static void drag( Semi& a, int i0, int j0, int i1, int j1 ) {  // in cells: down at one, one move to the other, up there
    a.move( a.pixelX( i0 ), a.pixelY( j0 ) ), a.press( a.pixelX( i0 ), a.pixelY( j0 ) ), a.move( a.pixelX( i1 ), a.pixelY( j1 ) ), a.release( a.pixelX( i1 ), a.pixelY( j1 ) );
}
static void tapIcon( Semi& a, int icon ) {
    Rect c = a.cellOf( icon );
    tap( a, c.x + c.w / 2, c.y + c.h / 2 );
}
static bool tapTile( Semi& a, int id ) {
    for ( int place = 0; place < a.tiles.fit( ); place++ )
        if ( const Tile* t = a.tiles.tile( place ) )
            if ( t->id == id ) {
                Rect c = a.tiles.cell( place );
                return tap( a, c.x + c.w / 2, c.y + c.h / 2 ), true;
            }
    return false;
}
static bool tapRow( Semi& a, int id ) {  // the row of that id, on whichever page of the list it is
    while ( a.list.what( 0 ) == -1 )  // (back up to the first page)
        tap( a, 40, a.list.area.y + ROW_H + 6 );
    for ( int page = 0; page < 8; page++ ) {
        for ( int place = 1; place <= a.list.fit( ); place++ ) {
            int r = a.list.what( place - 1 );
            if ( r >= 0 && a.list.rows[ size_t( r ) ].id == id )
                return tap( a, 40, a.list.area.y + place * ROW_H + 6 ), true;
        }
        if ( a.list.what( a.list.fit( ) - 1 ) != -2 )
            return false;
        tap( a, 40, a.list.area.y + a.list.fit( ) * ROW_H + 6 );
    }
    return false;
}
static void menuRow( Semi& a, int id ) { tapIcon( a, BAR_FIRST + B_MENU ), tapRow( a, id ); }
static void toolOf( Semi& a, int t ) { tapIcon( a, BAR_FIRST + B_TOOL ), tapTile( a, t ); }
static Picture picture;
static std::string shotsTo;
static int shoot( Semi& a, const char* name ) {  // the picture as it is now -> its light before the governor
    a.dirty = a.worldDue = true;
    a.draw( picture );
    if ( !shotsTo.empty( ) )
        picture.save( ( shotsTo + "/" + name + ".png" ).c_str( ) );
    return a.lightDrawn;
}

static void shots( Semi& a ) {  // every screen, as a picture
    a.last = 0;
    menuRow( a, M_EXAMPLES ), tapRow( a, 12 );
    a.advance( 5000 ), a.rate = 240, a.move( 70, 100 ), a.banner.clear( ), a.note.clear( );
    shoot( a, "main-diode" );
    a.banner = LIST[ 12 ].text, a.move( 5, 60 ), shoot( a, "main-name-and-banner" ), a.banner.clear( );
    a.move( 128, 30 ), shoot( a, "main-name-right" ), a.move( 64, 5 ), shoot( a, "main-name-bar" );
    tapIcon( a, BAR_FIRST + B_TOOL ), a.move( 40, 60 ), shoot( a, "tools" ), a.key( "Escape", "" );
    tapIcon( a, BAR_FIRST + B_BRUSH ), shoot( a, "brush" ), a.key( "Escape", "" );
    tapIcon( a, BAR_FIRST + B_SCALAR ), a.move( 70, 60 ), shoot( a, "scalar" ), a.key( "Escape", "" );
    tapIcon( a, BAR_FIRST + B_VECTOR ), shoot( a, "vector" ), a.key( "Escape", "" );
    tapIcon( a, BAR_FIRST + B_MENU ), a.move( 40, 60 ), shoot( a, "menu" );
    tap( a, 40, a.list.area.y + a.list.fit( ) * ROW_H + 6 ), shoot( a, "menu-2" ), a.key( "Escape", "" );
    menuRow( a, M_EXAMPLES ), shoot( a, "examples" ), a.key( "Escape", "" ), a.key( "Escape", "" );
    menuRow( a, M_SAVE ), menuRow( a, M_SAVE ), shoot( a, "main-saved" );
    menuRow( a, M_OPEN ), shoot( a, "open" ), tapRow( a, M_DELETE + 1000 ), tapRow( a, 0 ), shoot( a, "delete" ), a.key( "Escape", "" ), a.key( "Escape", "" ), a.key( "Escape", "" );
    menuRow( a, M_DESCRIPTION ), shoot( a, "description" ), tap( a, 20, SH - 12 ), a.key( "!", "!" ), shoot( a, "description-edit" ), a.key( "Escape", "" ), a.key( "Escape", "" ), a.key( "Escape", "" );
    menuRow( a, M_ABOUT ), shoot( a, "about" ), a.key( "Escape", "" ), a.key( "Escape", "" );
    tapIcon( a, 20 ), tapCell( a, 31, 60 ), shoot( a, "source-editor" ), a.key( "Escape", "" );
    for ( int e : { 0, 3, 5, 8, 11, 13, 15, 17, 20 } ) {
        menuRow( a, M_EXAMPLES ), tapRow( a, e );
        a.advance( LIST[ e ].rest + ( e == 5 ? 300 : e == 11 ? 1500 : 5000 ) ), a.banner.clear( ), a.note.clear( ), a.move( 70, 150 );
        shoot( a, ( "example-" + std::to_string( e ) ).c_str( ) );
    }
    menuRow( a, M_EXAMPLES ), tapRow( a, 15 ), a.advance( 6000 ), a.banner.clear( );
    menuRow( a, M_GRID ), a.key( "Escape", "" ), a.advance( 50 ), shoot( a, "at-256-whole" );
    toolOf( a, T_VIEW ), tapCell( a, 128, 128 ), shoot( a, "at-256-near" );
}

int main( int argc, char** argv ) {
    char folderName[] = "/tmp/semi-check-XXXXXX";
    if ( !mkdtemp( folderName ) )
        return printf( "no folder for the check's files\n" ), 1;
    setenv( "SEMI_FOLDER", folderName, 1 );
    const std::string folder = designFolder( );
    if ( argc > 2 && !strcmp( argv[ 1 ], "--examples" ) ) {  // the examples as files, each at rest: make examples
        bool all = true;
        for ( int e = 0; e < EXAMPLES; e++ ) {
            World w = built( e );
            w.potential( );
            bool wrote = save( w, std::string( argv[ 2 ] ) + "/" + exampleFile( e ) );
            printf( "  %-26s %s after %d steps of rest\n", exampleFile( e ).c_str( ), wrote ? "written" : "COULD NOT be written", LIST[ e ].rest );
            all = all && wrote;
        }
        return system( ( "rm -rf " + shellQuoted( folder ) ).c_str( ) ) != 0 || !all;
    }
    if ( argc > 1 ) {  // the pictures
        shotsTo = argv[ 1 ];
        Semi a( folder );
        a.examples = SHIPPED;
        shots( a );
        std::vector<std::string> his = a.hisFiles( );  // three of his own files, as the app shows them
        menuRow( a, M_EXAMPLES ), a.list.top = 0, shoot( a, "examples-list" ), a.key( "Escape", "" ), a.key( "Escape", "" );
        for ( int k = 0; k < int( his.size( ) ); k++ )
            if ( his[ size_t( k ) ] == "PN diode.semisim" || his[ size_t( k ) ] == "DRAM cell.semisim" || his[ size_t( k ) ] == "maze.semisim" )
                a.hisExample( k ), a.advance( 200 ), a.banner.clear( ), shoot( a, ( "his-" + his[ size_t( k ) ].substr( 0, his[ size_t( k ) ].size( ) - 8 ) ).c_str( ) );
        World w = turned( built( 12 ), 12, 0, 99, 6000 );
        bool wrote = save( w, shotsTo + "/example-pn.semisim" );
        printf( "pictures of the screens in %s/, and %s\n", argv[ 1 ], wrote ? "example-pn.semisim for his web page" : "example-pn.semisim COULD NOT be written" );
        return system( ( "rm -rf " + shellQuoted( folder ) ).c_str( ) ) != 0 || !wrote;
    }

    printf( "semi, the step:\n" );
    {  // Ohm's law
        World a = ring( 5 ), b = ring( 10 );
        a.run( 2500 ), b.run( 2500 ), a.read( ), b.read( );
        const double sigma = ( MU_ELECTRON + MU_HOLE ) * E_CHARGE * NI_METAL, expect = sigma * ( MAX_EMF * 5 / 50 ) * ( 20.0 / 256 ) * 4 * DS * DEPTH;
        snprintf( line, sizeof line, "a ring of metal, 256 cells round and 4 thick, 20 of them a source: %.5f A at a strength of 5 and %.5f A at 10 (%.4f times); %.4g S/m and the field make it %.5f A", a.clamps[ 0 ].current, b.clamps[ 0 ].current,
                  b.clamps[ 0 ].current / a.clamps[ 0 ].current, sigma, expect );
        check( near( b.clamps[ 0 ].current / a.clamps[ 0 ].current, 2, 0.005 ) && near( a.clamps[ 0 ].current, expect, 0.03 ), line );
    }
    {  // doped silicon as it rests
        World w( 128 );
        w.box( 40, 40, 59, 59, made( SEMI_N_TYPE ) ), w.box( 70, 40, 89, 59, made( SEMI_HEAVY_P_TYPE ) );
        w.settle( );
        auto read = [ & ]( int i, int j, double& n, double& p ) { n = -w.rho_n[ size_t( w.at( i, j ) ) ] / E_CHARGE, p = w.rho_p[ size_t( w.at( i, j ) ) ] / E_CHARGE; };
        double n, p, n2, p2, n3, p3;
        read( 50, 50, n, p ), read( 80, 50, n2, p2 );
        w.run( 2000 ), read( 50, 50, n3, p3 );
        snprintf( line, sizeof line, "N-type as painted: n %.4g, p %.4g per m3, n - p - Nd %.2g of Nd, n p / ni^2 - 1 = %.1g; P+: p %.4g, n %.4g, n p / ni^2 - 1 = %.1g; the same after 2000 steps to %.1g", n, p, ( n - p - DOPING ) / DOPING,
                  n * p / 1e32 - 1, p2, n2, n2 * p2 / 1e32 - 1, fabs( n3 / n - 1 ) );
        check( fabs( n - p - DOPING ) < 1e-9 * DOPING && fabs( n * p / 1e32 - 1 ) < 1e-9 && fabs( n2 * p2 / 1e32 - 1 ) < 1e-9 && near( p2, DOPING_HEAVY, 1e-6 ) && fabs( n3 / n - 1 ) < 1e-6, line );
    }
    {  // a PN junction, its two ends joined by a wire so it comes to rest soon
        World w( 128 );
        w.box( 30, 40, 36, 87, made( METAL_LOW_W ) ), w.box( 37, 40, 63, 87, made( SEMI_N_TYPE ) ), w.box( 64, 40, 90, 87, made( SEMI_P_TYPE ) ), w.box( 91, 40, 97, 87, made( METAL_HIGH_W ) );
        path( w, { 30, 39, 30, 28, 95, 28, 95, 39 }, 3, made( METAL_HIGH_C ) );
        w.settle( ), w.rest( 2000 ), w.run( 7000 ), w.potential( );
        double built_ = w.volts( 45, 64 ) - w.volts( 82, 64 ), expect = KT_E * log( DOPING * DOPING / ( NI_SEMI * NI_SEMI ) ), ex, ey, np = 0;
        w.fieldAt( w.at( 64, 64 ), ex, ey );
        for ( int c : w.carriers )
            np = std::max( np, fabs( log( -w.rho_n[ size_t( c ) ] * w.rho_p[ size_t( c ) ] / ( E_CHARGE * E_CHARGE ) / w.K[ size_t( c ) ] ) ) );
        size_t nSide = size_t( w.at( 60, 64 ) ), pSide = size_t( w.at( 67, 64 ) );
        snprintf( line, sizeof line, "a PN junction at rest: N stands %.4f V over P (kT/q ln(Nd Na / ni^2) is %.4f), a field of %.3g V/m from N to P at the junction, charge %+.2f C/m3 on the N side and %+.2f on the P side, %.0f %% of the electrons left there; n p = K everywhere to %.1g",
                  built_, expect, ex, w.charge( int( nSide ) ), w.charge( int( pSide ) ), -w.rho_n[ nSide ] / ( DOPING * E_CHARGE ) * 100, np );
        check( near( built_, expect, 0.03 ) && ex > 1e5 && w.charge( int( nSide ) ) > 1 && w.charge( int( pSide ) ) < -1 && -w.rho_n[ nSide ] < 0.5 * DOPING * E_CHARGE && np < 1e-3, line );
    }
    {  // a wave packet: at c in vacuum, at c / 5 in the dielectric
        World a = pulse( false, false ), b = pulse( false, true );
        double a0 = middle( a ), b0 = middle( b );
        a.run( 100 ), b.run( 300 );
        double va = ( middle( a ) - a0 ) * DS / ( 100 * a.dt ), vb = ( middle( b ) - b0 ) * DS / ( 300 * b.dt );
        snprintf( line, sizeof line, "a wave packet goes %.1f cells in 100 steps in vacuum, %.4f of c; %.1f cells in 300 steps in the dielectric, c / %.4f (the root of its eps_r is 5)", middle( a ) - a0, va / C0, middle( b ) - b0, C0 / vb );
        check( near( va, C0, 0.01 ) && near( C0 / vb, 5, 0.01 ), line );
    }
    {  // the boundary
        World a = pulse( true, false ), b = pulse( false, false );
        double a0 = energy( a ), b0 = energy( b );
        a.run( 600 ), b.run( 600 );
        snprintf( line, sizeof line, "600 steps on, %.2g of the packet's energy is left with the absorbing boundary, %.3f with the conducting one", energy( a ) / a0, energy( b ) / b0 );
        check( energy( a ) < 0.01 * a0 && energy( b ) > 0.9 * b0, line );
    }
    {  // charge is kept
        World w( 128 );
        buildExample( w, 12 );
        w.setBoundary( false );
        auto charge = [ & ]( double& all ) {
            double q = 0;
            all = 0;
            for ( size_t c = 0; c < w.rho_n.size( ); c++ )
                q += w.rho_n[ c ] + w.rho_p[ c ] + w.rho_abs[ c ], all += fabs( w.rho_n[ c ] );
            return q;
        };
        double all, q0 = charge( all );
        w.run( 4500 );
        double q1 = charge( all ), of;
        double off = w.mismatch( &of );
        w.read( );
        snprintf( line, sizeof line, "a diode conducting %.4f A in a closed box for 4500 steps: the carriers' charge summed over the cells goes from %.9g to %.9g (of %.3g of electrons), and div(eps E) is the charge to %.1g of it", w.clamps[ 0 ].current, q0, q1,
                  all, off / of );
        check( fabs( q1 - q0 ) < 1e-10 * all && off < 1e-8 * of && w.clamps[ 0 ].current > 0.005, line );
    }
    {  // Poisson's sum
        World w( 128 );
        w.box( 40, 40, 80, 60, made( DIELECTRIC ) ), w.box( 50, 70, 60, 80, made( POS_CHARGE ) ), w.box( 90, 30, 95, 35, made( NEG_CHARGE ) ), w.box( 30, 90, 100, 93, made( METAL ) );
        w.rebuild( 0, 0, 127, 127 ), w.dx1 = -1, w.dx0 = 1 << 30;
        double of, before = w.mismatch( &of );
        int turns = w.gauss( );
        double after = w.mismatch( );
        int again = w.gauss( ), forPhi = w.potential( );
        double ex, ey;
        w.fieldAt( w.at( 64, 75 ), ex, ey );
        snprintf( line, sizeof line, "static charges painted beside a dielectric: field and charge apart by %.2g of the charge, by %.1g after %d turns of the sum (0 turns asked again: %d); the potential in %d turns, and its slope is the field to %.1g",
                  before / of, after / of, turns, again, forPhi, fabs( -( w.phi[ size_t( w.at( 65, 75 ) ) ] - w.phi[ size_t( w.at( 63, 75 ) ) ] ) / ( 2 * DS ) / ex - 1 ) );
        check( before > 0.5 * of && after < 1e-9 * of && turns > 0 && turns < 40 && again == 0 && forPhi < 40 && near( -( w.phi[ size_t( w.at( 65, 75 ) ) ] - w.phi[ size_t( w.at( 63, 75 ) ) ] ) / ( 2 * DS ), ex, 1e-6 ), line );
    }
    {  // whatever is painted
        double worstE = 0, worstRho = 0;
        bool sane = true;
        int cells = 0;
        for ( unsigned seed = 1; seed <= 4; seed++ ) {
            World w = junk( seed * 7919, seed & 1 );
            w.run( 1500 );
            World more = junk( seed * 104729, seed & 1 );  // painted over again half way, while it runs
            for ( int j = 30; j < 90; j++ )
                for ( int i = 30; i < 90; i++ )
                    w.put( i, j, more.m( i, j ) );
            w.settle( ), w.run( 1500 );
            sane = sane && w.sane( 1e12 );
            worstE = std::max( worstE, std::max( worstOf( w.Ex ), worstOf( w.Ey ) ) ), worstRho = std::max( worstRho, std::max( worstOf( w.rho_n ), worstOf( w.rho_p ) ) ), cells += int( w.carriers.size( ) );
        }
        snprintf( line, sizeof line, "four worlds of random boxes of all twenty materials (%d conducting cells), 3000 steps each at the full step and painted over half way: every number a number, the largest field %.3g V/m, the densest charge %.3g C/m3", cells, worstE,
                  worstRho );
        check( sane && worstE < 1e9 && worstRho < 1e4, line );
    }
    {  // how long a step takes
        World w = built( 12 );
        w.run( 500 );
        double t = clockS( );
        w.run( 2000 );
        double small_ = ( clockS( ) - t ) / 2000;
        World big( 2 );
        resized( w, big, 256 );
        big.run( 200 ), t = clockS( );
        big.run( 1000 );
        double large = ( clockS( ) - t ) / 1000;
        World empty( 128 );
        t = clockS( );
        empty.run( 2000 );
        snprintf( line, sizeof line, "a step of the diode example (%zu conducting cells): %.3f ms at 128, %.3f ms at 256; of an empty world of 128: %.3f ms (this machine)", w.carriers.size( ), small_ * 1e3, large * 1e3, ( clockS( ) - t ) / 2000 * 1e3 );
        check( small_ < 0.005 && large < 0.02, line );
    }

    printf( "\nsemi, the file:\n" );
    {  // there and back at 256: the same world to the last bit
        World a( 128 ), b( 2 ), c( 2 );
        buildExample( a, 0 );
        a.throwSwitch( 60, 35 ), a.settle( );
        a.description = "A \"quoted\" line\nthen a second, with a \\ in it", a.view = S_POTENTIAL, a.viewVec = V_CURRENT, a.vecMode = 1, a.bright = -7, a.paused = true, a.perFrame = 33;
        a.run( 300 ), a.potential( );
        resized( a, b, 256 );
        b.run( 60 ), b.potential( ), b.sync( );  // (sync: the arrays a step does not keep up, as a file has them)
        const std::string path = folder + "/round.semisim";
        double t = clockS( );
        bool wrote = save( b, path );
        double wrote_s = clockS( ) - t;
        struct stat st;
        stat( path.c_str( ), &st );
        t = clockS( );
        bool got = load( path, c, false );
        double read_s = clockS( ) - t;
        bool same = got && c.N == 256 && c.mat == b.mat, open_ = got && c.m( 124, 99 ).type == SWITCH && c.m( 124, 99 ).activated == 0;
        double apart = 0;
        std::vector<double> World::* const A[] = { &World::Ex, &World::Ey, &World::Hz, &World::rho_n, &World::rho_p, &World::rho_abs, &World::rho_back, &World::rho_free, &World::Jx_n, &World::Jy_n, &World::Jx_p, &World::Jy_p, &World::Jx_abs, &World::Jy_abs };
        for ( auto one : A )
            apart = std::max( apart, got ? differ( b.*one, c.*one ) : 1e300 );
        bool rest = got && c.time == b.time && c.description == b.description && c.view == b.view && c.viewVec == b.viewVec && c.vecMode == 1 && c.bright == -7 && c.paused && c.perFrame == 33 && c.simspeed == b.simspeed && c.absorbing &&
                    c.probes.size( ) == 2 && c.probes[ 1 ].x == b.probes[ 1 ].x && c.probes[ 1 ].level == b.probes[ 1 ].level && c.clamps.size( ) == 1 && c.clamps[ 0 ].y2 == b.clamps[ 0 ].y2 && c.clamps[ 0 ].flow == b.clamps[ 0 ].flow && c.ground.level == b.ground.level && c.grounded && c.ground.x == b.ground.x;
        FILE* f = popen( ( "gzip -dc " + shellQuoted( path ) + " | head -c 40; gzip -dc " + shellQuoted( path ) + " | grep -ci -e nan -e inf" ).c_str( ), "r" );
        char head[ 80 ] = "";
        size_t n = f ? fread( head, 1, 79, f ) : 0;
        head[ n ] = 0;
        if ( f )
            pclose( f );
        snprintf( line, sizeof line, "a world of 256 written (%ld bytes, %.2f s) and read back (%.2f s): every cell's material the same, the open switch still open, all fourteen arrays the same to %.1g, time, description, views, probes and ground the same; the text begins %.20s and has no NaN in it",
                  long( st.st_size ), wrote_s, read_s, apart, head );
        remove( path.c_str( ) );
        check( wrote && same && open_ && apart == 0 && rest && !strncmp( head, "{\"version\":1,\"time\":", 20 ) && n == 42 && head[ 40 ] == '0', line );
    }
    {  // a world of 128 goes into the middle of the file, and comes back out of it
        World a = turned( built( 12 ), 12, 0, 99, 1500 ), small_( 2 ), big( 2 );
        const std::string path = folder + "/small.semisim";
        bool wrote = save( a, path ), got = load( path, small_, true ) && load( path, big, false );
        bool mats = got && small_.N == 128 && small_.mat == a.mat, carriers = got && differ( a.rho_n, small_.rho_n ) == 0 && differ( a.rho_p, small_.rho_p ) == 0;
        double field = got ? std::max( differ( a.Ex, small_.Ex ), std::max( differ( a.Ey, small_.Ey ), differ( a.Hz, small_.Hz ) ) ) : 1, layer = got ? differ( a.rho_abs, small_.rho_abs ) / ( worstOf( a.rho_abs ) + 1e-300 ) : 1;
        int turns = small_.gaussTurns;
        bool middle_ = got && big.N == 256 && big.m( 64 + 50, 64 + 90 ) == a.m( 50, 90 ) && big.m( 64 + 31, 64 + 60 ).type == EMF && big.count( SEMI_N_TYPE ) == a.count( SEMI_N_TYPE ) && big.clamps.size( ) == 1 && big.clamps[ 0 ].x1 == a.clamps[ 0 ].x1 + 64 &&
                       big.ground.y == a.ground.y + 64 && big.m( 5, 5 ).type == ABSORBER && big.m( 64 + 5, 64 + 5 ).type == VACUUM && fits128( big );
        big.box( 20, 20, 22, 22, made( METAL ) );
        small_.run( 500 ), big.run( 200 ), small_.read( ), a.run( 500 ), a.read( );
        snprintf( line, sizeof line, "a world of 128 written and read back at 128: the same materials and carriers, E and H the same to %.1g, the absorbing layer's charge (not in the file: made again from the field) to %.1g of it, nothing to put right (%d turns), %.6f A against %.6f A 500 steps on; read at 256 it lies 64 cells in, probes too, and something painted outside the middle makes it no longer fit 128",
                  field, layer, turns, small_.clamps[ 0 ].current, a.clamps[ 0 ].current );
        remove( path.c_str( ) );
        check( wrote && mats && carriers && field == 0 && layer < 1e-3 && turns == 0 && middle_ && !fits128( big ) && near( small_.clamps[ 0 ].current, a.clamps[ 0 ].current, 1e-4 ) && big.sane( ), line );
    }
    {  // a file made by hand: Java's numbers, null inside an array, no ground, a key not known, a cell at a place that tells x from y
        const std::string text = "{\"version\":1,\"time\":2.5E-13,\"gui_paused\":true,\"gui_view\":6,\"gui_bc\":1, \"description\":\"hand \\\"made\\\" \\u0041\",\n"
                                 "\"gui_simspeed\":\"7\",\"gui_elem_colors\":\"true\",\"ex\":[[0,0],[0,null]],\"ey\":null,\"hz\":[[0,0,0],[0,0,-2.5e+3]],\"rho_n\":[[0.0,-0.0]],\n"
                                 "\"materials\":[[{\"type\":\"VACUUM\"},{\"type\":\"VACUUM\"},{\"type\":\"VACUUM\"}],[{\"type\":\"VACUUM\"},null,"
                                 "{\"type\":\"SEMI_N_TYPE\",\"modified\":false,\"activated\":1,\"conducting\":1,\"semiconducting\":1,\"emf\":0.0,\"emf_direction\":0.0,\"eps_r\":1.0,\"mu_r\":1.0,\"rho_back\":8.0,\"ni\":1.0E16,\"W\":7.52E-19,\"Eb\":1.792E-19,\"Ea\":9.632,\"absorptivity\":0.0,\"later\":{\"x\":[1,{\"y\":\"}\"}]}}],[{\"type\":\"METAL\",\"conducting\":1,\"ni\":5.0E20}]],\n"
                                 "\"voltageprobes\":[{\"x\":20,\"y\":30,\"potential\":0.0,\"name\":\"p}1\",\"more\":[1,2]}],\"currentprobes\":[],\"ground\":null,\"some_later_key\":{\"a\":[1,2,{\"b\":null}],\"c\":\"}\"}}";
        Json j( text ), two( std::string( "{\"version\":2,\"time\":0}" ) ), none( std::string( "{\"time\":0}" ) ), not_( std::string( "this is not a file" ) );
        World w( 2 ), x( 2 );
        bool got = readText( j, w );
        bool lenient = got && w.simspeed == 7 && w.colours && w.m( 2, 0 ).type == METAL && w.m( 2, 0 ).ni == 5e20;  // a number in quotes, an object inside a cell, a probe with a name: none of them his as far as is known, all read
        bool told = lenient && w.time == 2.5e-13 && w.paused && w.view == S_POTENTIAL && !w.absorbing && w.description == "hand \"made\" A" && w.probes.size( ) == 1 && w.probes[ 0 ].y == 30 && !w.grounded;
        bool placed = got && w.m( 1, 2 ).type == SEMI_N_TYPE && w.m( 2, 1 ).type == VACUUM && w.m( 1, 2 ).ni == 1e16 && w.m( 1, 2 ).W == 7.52e-19 && w.Hz[ size_t( w.at( 1, 2 ) ) ] == -2500 && w.Hz[ size_t( w.at( 2, 1 ) ) ] == 0 && w.m( 5, 5 ).type == VACUUM;
        bool refused = !readText( two, x ) && !readText( none, x ) && !readText( not_, x ) && !load( folder + "/no-such.semisim", x, true );
        snprintf( line, sizeof line, "a file made by hand: 2.5E-13 is %.3g s, 1.0E16 is %.3g, a null inside an array is 0, \"ground\":null is no ground, a key not known is passed over, as are a number in quotes, an object inside a cell and a name in a probe; materials[1][2] is the cell 1 across and 2 down (%s) and hz[1][2] its corner; version 2, no version, and what is no file are refused",
                  w.time, w.m( 1, 2 ).ni, NAME[ w.m( 1, 2 ).type ] );
        check( got && told && placed && refused, line );
    }

    printf( "\nsemi, the examples (each from its shipped file, at rest as it loads, and run):\n" );
    {  // HIS OWN FILES (examples/his: the examples of his page, as he made them, 2026-12-25). Each is read; every cell must be what painting its material
       // makes it here (so the materials' numbers are his); and the probes must read here what the file says they read in HIS page when he saved it: a
       // voltmeter by the carriers' level, an ammeter without a sign (World::fermi, crossing). Then each runs a little and stays sane.
        std::vector<std::string> names;
        if ( DIR* d = opendir( "examples/his" ) ) {
            while ( dirent* e = readdir( d ) ) {
                std::string n = e->d_name;
                if ( n.size( ) > 8 && n.substr( n.size( ) - 8 ) == ".semisim" )
                    names.push_back( n );
            }
            closedir( d );
        }
        int read_ = 0, strange = 0, older = 0, volts_ = 0, amps = 0, sane_ = 0;  // older: dielectric cells with a permittivity of 5 (his "DRAM cell" was made when his dielectric was that: kept as the file has it)
        double worstV = 0, worstI = 0;
        std::string bad;
        for ( const std::string& n : names ) {
            World w( 2 );
            if ( !load( "examples/his/" + n, w, false ) || w.N != 256 ) {
                bad += " " + n;
                continue;
            }
            read_++;
            for ( const Material& m : w.mat )
                if ( m.type != ABSORBER && m.type != VACUUM ) {
                    Material p = made( m.type, m.emf, m.emf_direction );
                    p.modified = m.modified, p.activated = m.activated;
                    if ( m.type == DIELECTRIC && m.eps_r == 5 )
                        older++, p.eps_r = 5;
                    strange += p != m;
                }
            std::vector<double> v, i;
            for ( const Probe& p : w.probes )
                v.push_back( p.level - ( w.grounded ? w.ground.level : 0 ) );  // (as the file has them: his page's readings)
            for ( const Clamp& c : w.clamps )
                i.push_back( c.flow );
            w.potential( 200 );
            bool ok = true;
            for ( size_t k = 0; k < v.size( ); k++ ) {
                double off = fabs( w.shown( w.probes[ k ] ) - v[ k ] );
                volts_++, worstV = std::max( worstV, off ), ok = ok && off < 2e-3;
            }
            for ( size_t k = 0; k < i.size( ); k++ ) {
                double off = fabs( w.clamps[ k ].flow - i[ k ] ) / std::max( fabs( i[ k ] ), 1e-6 );
                amps++, worstI = std::max( worstI, off ), ok = ok && off < 1e-4;
            }
            w.run( 40 ), w.potential( 30 );
            sane_ += w.sane( );
            if ( !ok || !w.sane( ) )
                bad += " " + n;
        }
        snprintf( line, sizeof line, "his own %zu example files (examples/his): %d read as worlds of 256, %d cells not as painting their material makes them (but %d of dielectric with his older permittivity of 5, kept); his page's readings, as the files hold them, against this program's of the same state: %d voltages within %.2g V, %d currents within %.2g of themselves; all sane after 40 steps%s%s",
                  names.size( ), read_, strange, older, volts_, worstV, amps, worstI, bad.empty( ) ? "" : "; NOT:", bad.c_str( ) );
        check( names.size( ) >= 20 && read_ == int( names.size( ) ) && strange == 0 && volts_ >= 20 && amps >= 10 && sane_ == read_ && bad.empty( ), line );
    }
    {  // the files are what the builders make
        int same = 0, rested = 0;
        long bytes = 0;
        for ( int e = 0; e < EXAMPLES; e++ ) {
            World made_ = built( e ), got( 128 );
            struct stat st;
            if ( !shippedExample( got, e, SHIPPED ) || stat( ( std::string( SHIPPED ) + "/" + exampleFile( e ) ).c_str( ), &st ) )
                continue;
            same += got.N == 128 && got.mat == made_.mat && differ( got.Ex, made_.Ex ) == 0 && differ( got.rho_n, made_.rho_n ) == 0 && got.probes.size( ) == made_.probes.size( ) && got.description == LIST[ e ].text && got.view == made_.view;
            rested += got.resting == 0 && got.gaussTurns == 0, bytes += long( st.st_size );
        }
        snprintf( line, sizeof line, "%d example files in examples/ (%ld bytes together): %d are to the bit the world their builder makes and brings to rest here, and %d load with no step of rest left to run and nothing to put right", EXAMPLES, bytes, same, rested );
        check( same == EXAMPLES && rested == EXAMPLES, line );
    }
    std::vector<Told> table;
    for ( int e = 0; e < EXAMPLES; e++ ) {
        std::string what;
        double t = clockS( );
        bool ok = promise( e, what );
        snprintf( line, sizeof line, "%s: %s (%.1f s)", LIST[ e ].name, what.c_str( ), clockS( ) - t );
        check( ok, line );
        table.push_back( { ok ? "works as named" : "DOES NOT do what its name says", what } );
    }

    printf( "\nsemi, the app:\n" );
    Semi a( folder );
    a.examples = SHIPPED;
    double now = 100;
    auto frames = [ & ]( int count ) {
        for ( int k = 0; k < count; k++ )
            a.tick( now += FRAME_S ), a.draw( picture );
    };
    {  // it starts with something to see
        long before = a.w.steps;
        frames( 3 );
        snprintf( line, sizeof line, "it starts on the example \"%s\", running: %ld steps in three frames, a picture of %d thousandths of white, and no file written", LIST[ 0 ].name, a.w.steps - before, picture.light( ) );
        check( a.where == MAIN && a.w.count( SWITCH ) > 0 && a.w.steps > before && picture.light( ) > 5 && a.files( ).empty( ) && access( a.nowFile( ).c_str( ), F_OK ) != 0, line );
    }
    {  // the columns and the bar
        bool each = true, named = true;
        for ( int k = 0; k < CELLS; k++ ) {
            tapIcon( a, k );
            each = each && ( k < 20 ? a.material == k && a.tool == T_DRAW : a.tool == k - 20 );
            Rect c = a.cellOf( k );
            // Its name is on the first line under the world while the pointer is on it, and nothing is laid over the world for it.
            const auto white = [&]( int x0, int y0, int x1, int y1 ) {
                int lit = 0;
                for ( int y = y0; y < y1 && y < SH; y++ )
                    for ( int x = x0; x < x1; x++ )
                        lit += picture.at( x, y ) == RING;
                return lit;
            };
            a.move( 60, 80 ), a.draw( picture );
            const int worldWas = white( COL_W + 2, std::max( int( BAR_H ), c.y - 3 ), SW - COL_W - 2, std::min( c.y + 14, VY + VIEW ) ), lineWas = white( COL_W + 1, VY + VIEW, SW - COL_W, VY + VIEW + 6 );
            a.move( c.x + 5, c.y + 5 ), a.draw( picture );
            const int world = white( COL_W + 2, std::max( int( BAR_H ), c.y - 3 ), SW - COL_W - 2, std::min( c.y + 14, VY + VIEW ) ), lineIs = white( COL_W + 1, VY + VIEW, SW - COL_W, VY + VIEW + 6 );
            named = named && a.hover == k && a.nameOf( k ) == ( k < 19 ? NAME[ PALETTE[ k ] ] : k == 19 ? "vacuum (erase)" : TOOL_NAME[ k - 20 ] ) && world == worldWas && lineIs > lineWas + 8;
        }
        a.press( 60, 80 ), a.release( 6, 20 );  // a press that slides onto an icon is not a tap on it
        bool slid = a.tool == QUICK - 1 && a.material == 19;
        {  // ...but a touch that comes down on a column's icon takes it there and then, wherever it goes up (a wand's does not go up where it came down)
            Rect c = a.cellOf( 3 ), t = a.cellOf( 22 );
            a.move( c.x + 5, c.y + 5 ), a.press( c.x + 5, c.y + 5 );
            bool atOnce = a.material == 3;  // (the tool stays: it was one that paints)
            a.move( 70, 90 ), a.release( 70, 90 );
            a.move( t.x + 5, t.y + 5 ), a.press( t.x + 5, t.y + 5 ), a.release( t.x + 5, t.y + 5 + 3 * t.h );
            slid = slid && atOnce && a.material == 3 && a.tool == 2;
            tapIcon( a, 19 ), tapIcon( a, 20 + QUICK - 1 );  // (as the loop above left them)
        }
        int next = ( a.key( "F3", "" ), a.material );  // (the Next button: the next material at once, 19 on to 0)
        tapIcon( a, BAR_FIRST + B_TOOL );
        bool tools = a.where == TOOLS_S && int( a.tiles.tiles.size( ) ) == TOOLS;
        Rect c = a.tiles.cell( 6 );
        a.move( c.x + 5, c.y + 5 ), a.press( c.x + 5, c.y + 5 );
        bool notYet = a.where == TOOLS_S && a.tool == QUICK - 1;  // (not on the hover, not on the press)
        a.release( c.x + 6, c.y + 6 );
        tools = tools && notYet && a.where == MAIN && a.tool == T_SELECT;
        tapIcon( a, BAR_FIRST + B_BRUSH ), tapTile( a, 6 ), tapTile( a, 101 );
        bool brush = a.where == BRUSH_S && a.brush == 6 && !a.round;
        tapTile( a, 1 ), tapTile( a, 100 ), tap( a, 40, 5 );
        brush = brush && a.where == MAIN && a.brush == 1 && a.round;
        tapIcon( a, BAR_FIRST + B_SCALAR ), tapTile( a, S_ENTROPY );
        bool suited = a.where == MAIN && a.w.view == S_ENTROPY && a.w.bright == SCALAR[ S_ENTROPY ].bright;  // (a view comes with the brightness that suits it)
        tapIcon( a, BAR_FIRST + B_SCALAR ), tapTile( a, S_POTENTIAL ), tapIcon( a, BAR_FIRST + B_VECTOR ), tapTile( a, V_CURRENT );
        bool views = a.where == MAIN && a.w.view == S_POTENTIAL && a.w.bright == SCALAR[ S_POTENTIAL ].bright && a.w.viewVec == V_CURRENT && a.w.brightVec == VECTOR[ V_CURRENT ].bright;
        tapIcon( a, BAR_FIRST + B_RUN );
        bool paused = a.w.paused;
        tapIcon( a, BAR_FIRST + B_RUN );
        snprintf( line, sizeof line, "a touch on each of the %d icons of the columns chooses what it says, as it comes down and wherever it goes up, and its name is on the first line (nothing over the world) while the pointer is on it; a press that slides onto an icon chooses nothing; F3 goes on to material %d; the bar's icons open the tools (a tile is taken on the release, not before), the brush, the two views (each view with the brightness that suits it: entropy at %d, the potential at %d, the current's arrows at %d), and run and pause",
                  CELLS, next, SCALAR[ S_ENTROPY ].bright, SCALAR[ S_POTENTIAL ].bright, VECTOR[ V_CURRENT ].bright );
        check( each && named && slid && next == 0 && tools && brush && suited && views && paused && !a.w.paused, line );
    }
    {  // THE DRUM: it moves a mark over the icons, which shows for half a second; its push (the key KP_Enter) takes the icon the mark is on
        auto ringed = [ & ]( int icon ) {  // the mark's ring is drawn round that icon
            a.dirty = true, a.draw( picture );
            Rect c = a.cellOf( icon );
            return picture.at( c.x, c.y ) == MARKED && picture.at( c.x + c.w - 1, c.y + c.h - 1 ) == MARKED;
        };
        tapIcon( a, 3 ), a.move( 60, 80 );
        const int tool0 = a.tool;
        a.wheel( 1 ), a.wheel( 1 );
        a.tick( now += 0.01 );
        bool points = a.material == 3 && a.mark.at == 5 && a.mark.lit && ringed( 5 ) && !ringed( 3 );  // (it points from what was last tapped, and chooses nothing yet)
        a.tick( now += 0.4 );
        bool still = a.mark.lit && ringed( 5 );
        a.tick( now += 0.2 );
        bool gone = !a.mark.lit && !ringed( 5 );
        a.key( "KP_Enter", "" ), a.tick( now += 0.01 );
        bool late = a.material == 5 && a.mark.lit && ringed( 5 );  // (a push after the mark has gone still takes what it pointed at, and shows it again)
        a.tick( now += 1 );
        for ( int k = 0; k < 6; k++ )
            a.wheel( -1 );  // back past the first cell: round to the bar's last icon, the menu
        a.tick( now += 0.01 );
        bool round_ = a.marked( ) == BAR_FIRST + B_MENU && ringed( BAR_FIRST + B_MENU );
        a.wheel( -1 ), a.wheel( -1 ), a.wheel( -1 ), a.wheel( -1 ), a.wheel( -1 ), a.key( "KP_Enter", "" );  // the bar's first: run or pause
        bool paused = a.w.paused && a.marked( ) == BAR_FIRST + B_RUN;
        a.key( "KP_Enter", "" );
        paused = paused && !a.w.paused;
        a.wheel( -1 ), a.key( "KP_Enter", "" );  // the columns' last cell: a tool
        bool tool_ = a.tool == QUICK - 1 && a.material == 5;
        a.key( "Return", "" );
        bool ok = a.w.paused && a.tool == QUICK - 1;  // (the OK button is not the drum's push: it pauses, as before)
        a.key( "Return", "" );
        // on the other screens the drum moves their own mark and the push takes it: a tile, a row
        a.wheel( 1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // the bar's second icon: the tools' tiles
        bool tiles_ = a.where == TOOLS_S;
        a.wheel( 1 ), a.wheel( 1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // the third tile
        tiles_ = tiles_ && a.where == MAIN && a.tool == 2;
        for ( int k = 0; k < 4; k++ )
            a.wheel( 1 );
        a.key( "KP_Enter", "" );  // the bar's last: the menu, a list
        bool rows = a.where == MENU_S;
        a.wheel( 1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // its second row: Open
        rows = rows && a.where == OPEN_S;
        a.wheel( -1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // the title's row: the way back
        rows = rows && a.where == MENU_S;
        a.key( "Escape", "" );
        a.tool = tool0;
        snprintf( line, sizeof line, "the drum: two clicks on from the tapped icon the mark is two icons on, ringed and named, and nothing is chosen; it shows at 0.4 s and is gone at 0.6; the drum's push (KP_Enter) takes the icon the mark is on, also once the mark has gone; back past the first icon is the bar's last; pushed on the bar's first it pauses and runs; OK (Return) still pauses and takes no icon; on the tiles and the lists the drum moves their mark and the push takes it, the title's row for the way back" );
        check( points && still && gone && late && round_ && paused && tool_ && ok && tiles_ && rows && a.where == MAIN, line );
        if ( !( points && still && gone && late && round_ && paused && tool_ && ok && tiles_ && rows ) )
            printf( "        points %d still %d gone %d late %d round %d paused %d tool %d ok %d tiles %d rows %d where %d\n", points, still, gone, late, round_, paused, tool_, ok, tiles_, rows, a.where );
    }
    {  // painting
        menuRow( a, M_NEW );
        bool empty = a.where == MAIN && a.w.count( VACUUM ) + a.w.count( ABSORBER ) == 128 * 128 && a.w.probes.empty( );
        tapIcon( a, 2 ), tapIcon( a, 21 );  // metal, draw
        drag( a, 40, 60, 90, 60 );          // one fast stroke: two places far apart
        int stroke = a.w.count( METAL );
        bool joined = stroke == 51 && a.w.m( 65, 60 ).type == METAL;
        tapIcon( a, 9 ), drag( a, 40, 60, 90, 60 );
        int kept = a.w.count( METAL ), over = a.w.count( SEMI_N_TYPE );
        tapIcon( a, 24 ), drag( a, 40, 60, 90, 60 );
        int replaced = a.w.count( SEMI_N_TYPE );
        toolOf( a, T_ERASE ), drag( a, 40, 60, 90, 60 );
        int erased = a.w.count( SEMI_N_TYPE ) + a.w.count( METAL );
        tapIcon( a, 2 ), tapIcon( a, 21 );
        drag( a, 30, 30, 60, 30 ), drag( a, 60, 30, 60, 55 ), drag( a, 60, 55, 30, 55 ), drag( a, 30, 55, 30, 30 );
        tapIcon( a, 14 ), tapIcon( a, 23 ), tapCell( a, 45, 42 );  // dielectric, fill, inside the box
        int filled = a.w.count( DIELECTRIC );
        tapIcon( a, 2 ), tapIcon( a, 22 ), drag( a, 30, 100, 60, 110 );
        bool lined = a.w.m( 30, 100 ).type == METAL && a.w.m( 60, 110 ).type == METAL && a.w.m( 45, 105 ).type == METAL;
        tapIcon( a, 0 ), tapIcon( a, 21 ), drag( a, 70, 100, 70, 80 );  // a source, drawn upward
        bool pointed = a.w.count( EMF ) == 21 && near( a.w.m( 70, 90 ).emf_direction, UP, 1e-9 ) && a.w.m( 70, 90 ).emf == MAX_EMF * a.setting / 50;
        toolOf( a, T_PICK ), tapCell( a, 45, 42 );
        bool picked = a.material == 14 && a.tool == T_DRAW;
        tapIcon( a, BAR_FIRST + B_BRUSH ), tapTile( a, 4 ), tapTile( a, 101 ), tap( a, 40, 5 ), tapIcon( a, 4 ), tapCell( a, 100, 40 );
        int dab = a.w.count( METAL_LOW_C );
        tapCell( a, 5, 60 ), drag( a, 100, 20, 100, 6 );  // (the layer round the world is not painted)
        bool walled = a.w.count( ABSORBER ) == 128 * 128 - 104 * 104;
        snprintf( line, sizeof line, "New empties the world; a stroke of two places 50 cells apart paints all %d between; drawing N over it changes %d (replace: %d, erase leaves %d); a fill inside a box of 29 x 24 fills %d and stops at it; a line reaches both its ends; a source drawn upward points up; pick takes the cell's material; a square brush of 4 paints %d; nothing is painted on the layer round the world",
                  stroke, 51 - kept + over, replaced, erased, filled, dab );
        check( empty && joined && kept == 51 && over == 0 && replaced == 51 && erased == 0 && filled == 29 * 24 && lined && pointed && picked && dab == 16 && walled, line );
    }
    {  // select and move, probes, text
        menuRow( a, M_NEW ), tapIcon( a, BAR_FIRST + B_BRUSH ), tapTile( a, 1 ), tap( a, 40, 5 );
        tapIcon( a, 2 ), tapIcon( a, 21 ), drag( a, 40, 40, 44, 40 );
        toolOf( a, T_SELECT ), drag( a, 38, 38, 46, 42 );
        bool chosen = a.chosen && a.sx0 == 38 && a.sy1 == 42;
        drag( a, 42, 40, 52, 45 );
        bool moved = a.w.count( METAL ) == 5 && a.w.m( 50, 45 ).type == METAL && a.w.m( 54, 45 ).type == METAL && a.w.m( 42, 40 ).type == VACUUM && a.sx0 == 48;
        toolOf( a, T_VPROBE ), tapCell( a, 52, 45 ), toolOf( a, T_IPROBE ), drag( a, 50, 43, 50, 48 ), toolOf( a, T_GROUND ), tapCell( a, 54, 45 );
        bool probed = a.w.probes.size( ) == 1 && a.w.clamps.size( ) == 1 && a.w.clamps[ 0 ].y2 == 48 && a.w.grounded && a.w.ground.x == 54;
        toolOf( a, T_UNPROBE ), tapCell( a, 52, 46 );
        bool one = a.w.probes.empty( ) && a.w.clamps.size( ) == 1 && a.w.grounded;
        tapCell( a, 50, 47 ), tapCell( a, 55, 45 );
        bool none = a.w.clamps.empty( ) && !a.w.grounded;
        toolOf( a, T_TEXT ), tapCell( a, 30, 70 );
        a.key( "H", "H" ), a.key( "i", "i" ), a.key( "space", " " ), a.key( "x", "x" ), a.key( "BackSpace", "" );
        int letters = a.w.count( DECO );
        bool typed = a.typing && !a.w.paused && a.tx == 30 + 12 && a.w.m( 30, 70 ).type == DECO && a.w.m( 32, 70 ).type == DECO && a.w.m( 31, 70 ).type == VACUUM && a.key( "Escape", "" ) && !a.typing;
        snprintf( line, sizeof line, "a rectangle dragged round five cells and then dragged by (10, 5) moves them; a tap puts a voltage probe and a ground, a drag a current probe; \"delete probe\" takes the nearest, one a tap; the text tool stamps \"Hi\" as %d cells of decoration (space is a letter then, not pause) and Escape ends the writing, not the app",
                  letters );
        check( chosen && moved && probed && one && none && typed && letters == 18, line );
    }
    {  // the hand: a switch, a source
        menuRow( a, M_EXAMPLES ), tapRow( a, 0 );
        bool loaded = a.where == MAIN && a.w.count( SWITCH ) == 33 && !a.banner.empty( ) && a.w.description == LIST[ 0 ].text;
        a.advance( 1500 );
        double closed = a.w.clamps[ 0 ].current;
        tapIcon( a, 20 ), tapCell( a, 60, 35 );
        bool thrown = a.w.m( 66, 34 ).activated == 0 && a.w.m( 58, 36 ).activated == 0;
        a.advance( 8000 );
        double open_ = a.w.clamps[ 0 ].current;
        tapCell( a, 62, 35 ), a.advance( 2500 );
        double again = a.w.clamps[ 0 ].current;
        tapCell( a, 31, 60 );
        bool editing = a.where == EDIT_S && a.editor.f.v == 25;
        for ( int k = 0; k < 5; k++ )
            a.wheel( -1 );
        Rect ok = a.editor.button( E_OK );
        tap( a, ok.x + 10, ok.y + 10 );
        int set = 0;
        for ( const Material& m : a.w.mat )
            set += m.type == EMF && m.emf == MAX_EMF * 20 / 50;
        a.advance( 1500 );
        double less = a.w.clamps[ 0 ].current;
        tapCell( a, 31, 60 ), a.wheel( 1 ), a.key( "Escape", "" );
        bool cancelled = a.where == MAIN && a.w.m( 31, 60 ).emf == MAX_EMF * 20 / 50;
        snprintf( line, sizeof line, "the example from the list: %.4f A; a tap of the hand on the switch opens all of it and the current is %.2g A, another closes it (%.4f A); a tap on the source opens its strength (25), the drum turns it to 20 and OK sets all %d cells of it (%.4f A, %.3f of before); Escape in the editor changes nothing",
                  closed, open_, again, set, less, less / closed );
        check( loaded && closed > 0.05 && thrown && fabs( open_ ) < 1e-3 * closed && near( again, closed, 0.01 ) && editing && set == a.w.count( EMF ) && set == 66 && near( less / closed, 0.8, 0.01 ) && cancelled, line );
    }
    {  // run, pause, a frame at a time; the views
        a.key( "space", "" );
        long s0 = a.w.steps;
        frames( 3 );
        long held = a.w.steps - s0;
        a.key( "F1", "" ), frames( 3 );
        long stepped = a.w.steps - s0;
        a.key( "Return", "" ), frames( 2 );
        long ran = a.w.steps - s0 - stepped;
        int seen = 0, finite = 0, shown = 0, arrows = 0;
        for ( int v = 1; v < SCALARS; v++ ) {
            a.w.view = v, a.w.bright = SCALAR[ v ].bright, a.w.viewVec = V_NONE, a.dirty = a.worldDue = true, a.advance( 1 ), a.draw( picture );
            double worst = 0, value;
            for ( int j = 1; j < 127; j++ )
                for ( int i = 1; i < 127; i++ )
                    if ( a.w.scalar( v, i, j, value ) )
                        worst = std::max( worst, fabs( value ) );
            int coloured = 0;
            for ( int y = VY; y < VY + VIEW; y++ )
                for ( int x = COL_W; x < SW - COL_W; x++ )
                    coloured += ( picture.at( x, y ) & 0xFF00FF ) && ( ( picture.at( x, y ) >> 8 & 255 ) <= 66 ) && ( !( picture.at( x, y ) >> 16 ) || !( picture.at( x, y ) & 255 ) );
            seen++, finite += worst < 1e300 && worst == worst, shown += coloured > 0;
        }
        a.w.view = S_NONE;
        for ( int v = 1; v < VECTORS; v++ ) {
            a.w.viewVec = v, a.w.brightVec = VECTOR[ v ].bright, a.dirty = a.worldDue = true, a.draw( picture );
            int marks = 0;
            for ( int y = VY; y < VY + VIEW; y++ )
                for ( int x = COL_W; x < SW - COL_W; x++ )
                    marks += picture.at( x, y ) == 0xF0D040;
            arrows += marks > 0;
        }
        a.key( "F2", "" );
        bool f2 = a.w.view == S_E;
        a.w.view = S_HEAT, a.key( "F2", "" );
        f2 = f2 && a.w.view == S_ENTROPY && a.w.bright == SCALAR[ S_ENTROPY ].bright;
        snprintf( line, sizeof line, "space pauses (%ld steps in three frames), F1 does one frame's steps (%ld) and no more, Return runs again (%ld in two frames); of his 19 scalar views %d are here (entropy too), every one a number in every cell and %d of them with something to show on this circuit at the brightness each comes with; %d of the 7 vector views draw arrows on it; F2 goes to the next view",
                  held, stepped, ran, seen + 1, shown, arrows );
        check( held == 0 && stepped > 0 && stepped <= a.w.perFrame && ran > stepped && seen == 18 && finite == seen && shown >= 12 && arrows >= 5 && f2, line );
    }
    {  // the menu
        a.w.view = S_NONE, a.w.viewVec = V_NONE, a.w.bright = BRIGHT, a.w.brightVec = BRIGHT_VEC;  // (his page's, as a new design has them)
        menuRow( a, M_BOUNDARY );
        bool boundary = a.where == MENU_S && !a.w.absorbing && a.w.count( ABSORBER ) == 0;
        tapRow( a, M_BOUNDARY );
        boundary = boundary && a.w.absorbing && a.w.count( ABSORBER ) == 128 * 128 - 104 * 104;
        tapRow( a, M_STEP );
        Rect minus = a.editor.button( E_MINUS ), ok = a.editor.button( E_OK );
        tap( a, minus.x + 5, minus.y + 5 ), tap( a, minus.x + 5, minus.y + 5 ), tap( a, ok.x + 5, ok.y + 5 );
        bool step = a.where == MENU_S && a.w.simspeed == 18 && near( a.w.dt, DT_MAX * 0.9, 1e-12 );
        tapRow( a, M_PERFRAME ), a.wheel( 1 ), a.key( "Return", "" ), tapRow( a, M_BRIGHT ), a.wheel( 1 ), a.key( "Return", "" ), tapRow( a, M_BRIGHTVEC ), a.wheel( -1 ), a.key( "Return", "" );
        bool numbers = a.w.perFrame == 26 && a.w.bright == BRIGHT + 1 && a.w.brightVec == BRIGHT_VEC - 1;
        tapRow( a, M_COLOURS ), tapRow( a, M_VECMODE );
        bool flags = !a.w.colours && a.w.vecMode == 1;
        tapRow( a, M_COLOURS ), tapRow( a, M_VECMODE );
        std::vector<Material> before = a.w.mat;
        tapRow( a, M_GRID );
        bool grown = a.w.N == 256 && a.zoom == 2 && a.w.m( 64 + 31, 64 + 60 ).type == EMF && a.w.count( SWITCH ) == 33;
        tapRow( a, M_GRID );
        bool shrunk = a.w.N == 128 && a.w.mat == before;
        tapRow( a, M_ZERO );
        bool zeroed = a.where == MAIN && a.w.time == 0 && worstOf( a.w.Hz ) == 0 && worstOf( a.w.Jx_n ) == 0;
        menuRow( a, M_DESCRIPTION );
        bool described = a.where == TEXT_S && a.shown == LIST[ 0 ].text;
        tap( a, 20, SH - 12 ), a.key( "!", "!" ), a.key( "Return", "" );
        described = described && a.where == TEXT_S && a.w.description == std::string( LIST[ 0 ].text ) + "!";
        a.key( "Escape", "" ), tapRow( a, M_ABOUT );
        bool about = a.where == TEXT_S && a.shown.find( "Brandon Li" ) != std::string::npos;
        tap( a, 40, 5 ), tapRow( a, M_REST );
        bool resting = a.where == MAIN && a.w.resting == 1500;
        a.w.resting = 0;
        snprintf( line, sizeof line, "the menu: the boundary conducts and absorbs again; the step size goes to %d, steps a frame to %d, the brightnesses to %d and %d; material colours and arrows or lines turn; the grid goes to 256 with the design in its middle and back to the same 128; fields to zero; the description is shown and takes a letter; About names him; come to rest",
                  a.w.simspeed, a.w.perFrame, a.w.bright, a.w.brightVec );
        if ( !( boundary && step && numbers && flags && grown && shrunk && zeroed && described && about && resting ) )
            printf( "        (boundary %d step %d numbers %d flags %d grown %d shrunk %d zeroed %d described %d about %d resting %d)\n", boundary, step, numbers, flags, grown, shrunk, zeroed, described, about, resting );
        check( boundary && step && numbers && flags && grown && shrunk && zeroed && described && about && resting, line );
    }
    {  // save, open, delete; Escape; kept
        a.advance( 400 );
        std::vector<Material> design = a.w.mat;
        std::vector<double> ex = a.w.Ex;
        menuRow( a, M_SAVE );
        bool saved = a.where == MAIN && a.files( ).size( ) == 1 && a.files( )[ 0 ] == "semi-0001.semisim" && a.note == "saved semi-0001";
        menuRow( a, M_SAVE ), menuRow( a, M_NEW );
        bool second = a.files( ).size( ) == 2 && a.files( )[ 0 ] == "semi-0002.semisim" && a.w.count( METAL ) == 0;
        menuRow( a, M_OPEN );
        bool listed = a.where == OPEN_S && a.list.rows.size( ) == 3 && a.list.rows[ 0 ].word == "semi-0002";
        tapRow( a, 1 );
        bool opened = a.where == MAIN && a.w.N == 128 && a.w.mat == design && differ( ex, a.w.Ex ) == 0;
        menuRow( a, M_OPEN ), tapRow( a, M_DELETE + 1000 ), tapRow( a, 0 );
        bool armed = a.where == DELETE_S && a.files( ).size( ) == 2;
        tapRow( a, 0 );
        bool deleted = a.files( ).size( ) == 1 && a.files( )[ 0 ] == "semi-0001.semisim";
        bool backs = a.key( "Escape", "" ) && a.where == OPEN_S && a.key( "Escape", "" ) && a.where == MENU_S && a.key( "Escape", "" ) && a.where == MAIN;
        a.tick( now += 1 ), a.tick( now += 4 );  // nothing touched for four seconds: a child writes the design as it stands
        bool child = a.child != 0;
        for ( int k = 0; k < 400 && a.child; k++ )
            usleep( 10000 ), a.tick( now += 0.01 );
        bool wrote = child && !a.child && access( a.nowFile( ).c_str( ), F_OK ) == 0;
        tapIcon( a, 2 ), tapIcon( a, 21 ), drag( a, 20, 110, 30, 110 );
        design = a.w.mat;
        bool left = !a.key( "Escape", "" );
        Semi b( folder ), d( folder, "", false );  // (d: as on the panel, the design read only after a first picture is out)
        bool there = b.w.mat == design && b.where == MAIN && !b.w.paused;
        d.tick( now ), d.draw( picture );
        bool splash = d.starting && d.w.count( METAL ) == 0 && picture.light( ) > 3;
        d.tick( now ), d.draw( picture );
        there = there && splash && !d.starting && d.w.mat == design;
        snprintf( line, sizeof line, "Save writes semi-0001 and then semi-0002; Open lists the newest first and opens one as it was saved; a design is deleted by the second tap, not the first; Escape goes back a screen at a time; four seconds after the last touch a child has written the design, and Escape from the world writes it and leaves: the next start has it, after a first picture that is not black" );
        if ( !( saved && second && listed && opened && armed && deleted && backs && wrote && left && there ) )
            printf( "        (saved %d second %d listed %d opened %d armed %d deleted %d backs %d wrote %d left %d there %d)\n", saved, second, listed, opened, armed, deleted, backs, wrote, left, there );
        check( saved && second && listed && opened && armed && deleted && backs && wrote && left && there, line );
    }
    {  // a pointer swept over it does not slow it
        menuRow( a, M_EXAMPLES ), tapRow( a, 12 );
        a.w.perFrame = 100, a.w.view = S_POTENTIAL, a.w.viewVec = V_CURRENT;
        frames( 10 );
        long s0 = a.w.steps;
        double t = clockS( ), tick_ = 0, draw_ = 0;
        for ( int k = 0; k < 50; k++ ) {
            double b = clockS( );
            a.tick( now += FRAME_S );
            double m = clockS( );
            a.draw( picture );
            tick_ += m - b, draw_ += clockS( ) - m;
        }
        double still = clockS( ) - t;
        long calm = a.w.steps - s0;
        s0 = a.w.steps, t = clockS( );
        for ( int k = 0; k < 50; k++ ) {
            a.move( 3 + ( k * 7 ) % 129, 20 + ( k * 5 ) % 130 ), a.move( 6 + ( k * 7 ) % 125, 22 + ( k * 5 ) % 130 );  // fifty moves a second, across the world and the columns
            a.tick( now += FRAME_S ), a.draw( picture );
        }
        double swept = clockS( ) - t;
        long busy = a.w.steps - s0;
        snprintf( line, sizeof line, "50 frames of the diode example with the potential and arrows shown: %ld steps in %.0f ms (%.2f ms a frame for the steps and the potential, %.2f ms a picture); with the pointer swept across at 50 moves a second: %ld steps in %.0f ms", calm, still * 1e3,
                  tick_ / 50 * 1e3, draw_ / 50 * 1e3, busy, swept * 1e3 );
        check( busy >= calm * 9 / 10 && swept < 1.25 * still + 0.01, line );
    }
    {  // the light
        bool seenAll = true;
        int brightest = 0, most = 0;
        for ( int t = 0; t < ABSORBER; t++ ) {
            uint32_t c = COLOUR[ t ];
            seenAll = seenAll && std::max( int( c >> 16 & 255 ), std::max( int( c >> 8 & 255 ), int( c & 255 ) ) ) >= SEEN_LEAST && light( c ) <= BULK_MOST;
            if ( light( c ) > most )
                most = light( c ), brightest = t;
        }
        for ( double t : { 0.0, 0.05, 0.5, 1.0 } )  // a view's colours begin where the LEDs show them: never a fade through what they do not
            seenAll = seenAll && ( warm( t ) >> 16 ) >= SEEN_LEAST && ( cool( t ) & 255 ) >= SEEN_LEAST;
        seenAll = seenAll && light( OPEN_SWITCH ) <= BULK_MOST && light( PLAIN ) <= BULK_MOST && ( OPEN_SWITCH >> 16 ) >= SEEN_LEAST && ( PLAIN >> 16 ) >= SEEN_LEAST;
        menuRow( a, M_NEW );
        a.w.box( 12, 12, 115, 115, made( brightest ) ), a.w.settle( ), a.move( 5, 60 );
        int plain = shoot( a, "worst-material" );
        a.w.box( 12, 12, 115, 115, made( EMF, MAX_EMF, DOWN ) ), a.w.settle( );  // every cell a source at full strength: the electrons' view full everywhere, an arrow at every place there is one
        a.w.view = S_ELECTRONS, a.w.viewVec = V_EMF, a.w.bright = 35, a.w.brightVec = 35, a.banner = LIST[ 15 ].text, a.bannerUntil = now + 100, a.say( "saved semi-0001" );
        a.w.probes.push_back( { 60, 60, 0 } ), a.w.clamps.push_back( { 30, 30, 90, 30, 0 } );
        int worst = shoot( a, "worst-view" ), governed = picture.light( );
        a.w.view = S_NONE, a.w.viewVec = V_NONE, a.w.bright = -20, a.w.brightVec = -10, a.banner.clear( );
        tapIcon( a, BAR_FIRST + B_TOOL );
        int tools = shoot( a, "worst-tools" );
        a.key( "Escape", "" ), tapIcon( a, BAR_FIRST + B_SCALAR );
        int scalars = shoot( a, "worst-scalar" );
        a.key( "Escape", "" ), tapIcon( a, BAR_FIRST + B_MENU );
        int menu = shoot( a, "worst-menu" );
        tapRow( a, M_STEP );
        int editor = shoot( a, "worst-editor" );
        a.key( "Escape", "" ), tapRow( a, M_ABOUT );
        int about = shoot( a, "worst-about" );
        a.key( "Escape", "" ), a.key( "Escape", "" );
        snprintf( line, sizeof line, "every material's colour has a part of %d or more and none is brighter than %d thousandths (the brightest, %s, is %d); a view's colours run from 120 up (nothing is drawn under a twentieth of full, and nothing fades through what the LEDs do not show); the world full of it is a picture of %d; the world full of sources under a full view with an arrow at every place, a banner, a name and probes is %d before the governor (%d after); tools %d, views %d, menu %d, editor %d, About %d: the rule is %d",
                  SEEN_LEAST, BULK_MOST, NAME[ brightest ], most, plain, worst, governed, tools, scalars, menu, editor, about, WORST_MOST );
        check( seenAll && plain <= WORST_MOST && worst <= WORST_MOST && governed <= WORST_MOST && tools < 100 && scalars < 100 && menu < 100 && editor < 100 && about < 100, line );
    }
    {  // his own files in the app: in the list after this program's own, opened from it, each as his file says it is to be shown, and its picture within the light
        std::vector<std::string> names = a.hisFiles( );
        menuRow( a, M_EXAMPLES );
        int rows = int( a.list.rows.size( ) );
        shoot( a, "examples-his" );
        int opened = 0, worst = 0, words = 0, fitted = 0;  // fitted: a design of his that lies in the middle of his grid is opened as a world of 128 (the menu's "open small")
        std::string brightest;
        for ( int k = 0; k < int( names.size( ) ); k++ ) {
            if ( k )
                menuRow( a, M_EXAMPLES );
            tapRow( a, Semi::HIS + k );
            bool ok = a.where == MAIN && ( ( a.w.N == 256 && a.zoom == 2 ) || ( a.w.N == 128 && a.zoom == 1 ) ) && a.note.rfind( "SemiSim ", 0 ) == 0 && a.note.size( ) <= 29;
            opened += ok, fitted += a.w.N == 128, words += a.banner == a.w.description && a.banner.size( ) > 20;
            a.advance( 20 );
            int light_ = shoot( a, names[ size_t( k ) ] == "PN diode.semisim" ? "his-pn-diode" : names[ size_t( k ) ] == "DRAM cell.semisim" ? "his-dram-cell" : names[ size_t( k ) ] == "maze.semisim" ? "his-maze" : "his-last" );
            if ( light_ > worst )
                worst = light_, brightest = names[ size_t( k ) ].substr( 0, names[ size_t( k ) ].size( ) - 8 );
        }
        snprintf( line, sizeof line, "his %zu files in the app: listed after this program's %d (%d rows); each opened from the list, %d as worlds of 256 two cells to a pixel and %d that fit it as worlds of 128, his description over it (%d of them), in his view at his brightness; the brightest picture of them (%s) is %d before the governor, of %d allowed",
                  names.size( ), EXAMPLES, rows, opened - fitted, fitted, words, brightest.c_str( ), worst, WORST_MOST );
        check( names.size( ) >= 20 && rows == EXAMPLES + int( names.size( ) ) && opened == int( names.size( ) ) && words >= 20 && picture.light( ) <= WORST_MOST, line );
        if ( opened != int( names.size( ) ) )
            printf( "        opened %d of %zu: where %d, N %d, zoom %d, note '%s'\n", opened, names.size( ), a.where, a.w.N, a.zoom, a.note.c_str( ) );
        menuRow( a, M_NEW );
    }
    {  // nothing to tap under the desktop's two corners
        bool clear = true;
        for ( int y = 0; y < SH; y++ )
            for ( int x = 0; x < SW; x++ )
                if ( in( ARROW, x, y ) || ( x >= SW - KEYS_TAB_W && y >= SH - KEYS_TAB_H ) )
                    clear = clear && a.iconAt( x, y ) < 0;
        tapIcon( a, BAR_FIRST + B_SCALAR );
        Rect last = a.tiles.cell( a.tiles.fit( ) - 1 );
        bool tiles = a.tiles.fit( ) == 25 && int( a.tiles.tiles.size( ) ) <= 25 && last.y + last.h <= SH - KEYS_TAB_H && last.w >= 20 && last.h >= 20;
        a.key( "Escape", "" ), tapIcon( a, BAR_FIRST + B_MENU );
        bool rows = a.list.area.y + ( a.list.fit( ) + 1 ) * ROW_H <= SH - KEYS_TAB_H;
        a.key( "Escape", "" );
        Rect ok = a.editor.button( E_OK ), bar = BAR.cell( 0 ), col = COL_R.cell( 11 );
        snprintf( line, sizeof line, "no icon answers under the desktop's arrow (14 x 14, top left) or its keyboard tab (15 x 9, bottom right): the right column ends at row %d, a screen of tiles at %d, a list at %d, the editor's OK at %d; a bar icon is %d wide, a tile %d x %d",
                  col.y + col.h, last.y + last.h, a.list.area.y + ( a.list.fit( ) + 1 ) * ROW_H, ok.y + ok.h, bar.w, last.w, last.h );
        check( clear && tiles && rows && ok.y + ok.h <= SH - KEYS_TAB_H && bar.w >= 20 && col.y + col.h <= SH - KEYS_TAB_H, line );
    }
    a.keepNow( );
    int swept = system( ( "rm -rf " + shellQuoted( folder ) ).c_str( ) );

    printf( "\nthe examples:\n" );
    for ( int e = 0; e < EXAMPLES; e++ )
        printf( "  %-24s %s\n", LIST[ e ].name, table[ size_t( e ) ].how );
    printf( "  %-24s %s\n  %-24s %s\n  %-24s %s\n", "Thermoelectric Cooler", "left out", "nMOS Ring Oscillator", "left out", "DRAM Cell", "left out" );
    printf( failed || swept ? "\n%d FAILED\n" : "\nsemi: all of it passed.\n", failed );
    return failed != 0;
}
