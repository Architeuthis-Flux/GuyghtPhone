// The check of the sand toy's world (sand.h) and of what it shows (screen.h): `make check`. No X, no files:
// it builds wherever there is a compiler. Each block says what it holds the world to.
#include <stdio.h>
#include <time.h>

#include "screen.h"

using namespace sand;

static int failed;
static void check( bool ok, const char* what ) {
    printf( "  %s  %s\n", ok ? "ok  " : "FAIL", what );
    failed += !ok;
}
static int run( World& w, int steps ) {  // so many steps -> how many cells were at something in the last
    int busy = 0;
    for ( int n = 0; n < steps; n++ )
        busy = w.step( );
    return busy;
}
static double meanY( const World& w, uint8_t what ) {
    long sum = 0, n = 0;
    for ( int y = 0; y < w.H; y++ )
        for ( int x = 0; x < w.W; x++ )
            if ( w.at( x, y ) == what )
                sum += y, n++;
    return n ? double( sum ) / n : -1;
}
static int lowest( const World& w, uint8_t what ) {  // the highest row (the least y) that holds any of it; H if none
    for ( int y = 0; y < w.H; y++ )
        for ( int x = 0; x < w.W; x++ )
            if ( w.at( x, y ) == what )
                return y;
    return w.H;
}
static const char* nameOf( uint8_t what ) {  // a kind's name: its icon's, and for what is only made its own
    for ( int n = 0; n < POURS; n++ )
        if ( POUR[ n ] == what && what != EMPTY )
            return NAME[ n ];
    return what == STEAM ? "steam" : what == SMOKE ? "smoke" : what == EMBER ? "ember" : what == BRICK ? "brick" : "?";
}
static double clockMs( ) {
    timespec t;
    clock_gettime( CLOCK_MONOTONIC, &t );
    return t.tv_sec * 1e3 + t.tv_nsec * 1e-6;
}
// The time of a step with the app's world full of one kind, in ms: ten steps as it stands and sixty with a flame set
// in its middle; then the lower half of a world of it, shaken, forty steps -> the mean of those 110 steps, and the
// worst of them. The least of three goes: a go is the same every time (the world's own dice), the machine is not.
static void stepMs( uint8_t what, double* mean, double* worst ) {
    *mean = *worst = 1e9;
    for ( int go = 0; go < 3; go++ ) {
        double all = 0, most = 0;
        for ( int half = 0; half < 2; half++ ) {
            World w( SW, SH, CAP, WALLS, 7 );
            for ( int y = half ? SH / 2 : 0; y < SH; y++ )
                for ( int x = 0; x < SW; x++ )
                    w.put( x, y, what );
            if ( half )
                w.shake( );
            for ( int n = 0; n < ( half ? 40 : 70 ); n++ ) {
                if ( !half && n == 10 )
                    for ( int at = 0; at < 25; at++ )
                        w.over( SW / 2 - 2 + at % 5, SH / 2 - 2 + at / 5, FIRE );
                double began = clockMs( );
                w.step( );
                double took = clockMs( ) - began;
                all += took, most = took > most ? took : most;
            }
        }
        *mean = all / 110 < *mean ? all / 110 : *mean, *worst = most < *worst ? most : *worst;
    }
}
const double STEP_MOST = 1.3;          // a step with the world full of one of the more things, against one with it full of the slowest thing there was: no more than so many times
const double WORST_STEP_MOST = 2;     // ...and its one worst step against the worst of theirs (below: why not 1.3 as well)
const double FRAME_MS = 1000.0 / 30;  // the app's time for a step and a picture (sand.cpp: STEP_S)

int main( ) {
    char line[ 700 ];  // (the longest line of words here is over 300 letters: at 300 it was cut)
    printf( "sand, the world:\n" );
    {  // sand: falls, piles in a heap wider at the foot, none is lost, and it comes to rest
        World w( 40, 40 );
        w.put( 20, 0, SAND );
        run( w, 30 );
        check( w.at( 20, 39 ) == SAND && w.count( SAND ) == 1, "a grain falls to the floor and stays" );
        int put = 1;
        for ( int n = 0; n < 150; n++ )
            put += w.put( 20, 0, SAND, n ), w.step( );
        int busy = run( w, 300 ), foot = 0, top = lowest( w, SAND );
        for ( int x = 0; x < 40; x++ )
            foot += w.at( x, 39 ) == SAND;
        snprintf( line, sizeof line, "150 more poured on one spot: %d grains there, a heap %d high and %d wide at the foot, at rest (%d cells at something)", w.count( SAND ), 40 - top, foot, busy );
        check( w.count( SAND ) == put && put > 140 && busy == 0 && 40 - top >= 6 && foot >= 2 * ( 40 - top ) - 3 && w.at( 20, 39 ) == SAND && w.at( 0, 38 ) == EMPTY, line );
    }
    {  // water: levels, and rests
        World w( 40, 20 );
        int put = 0;
        for ( int y = 0; y < 20; y++ )
            for ( int x = 0; x < 10; x++ )
                put += w.put( x, y, WATER );
        int busy = run( w, 1500 ), top = lowest( w, WATER );
        snprintf( line, sizeof line, "a column of %d of water in a trough 40 wide: all of it in the bottom %d rows, at rest (%d at something)", put, 20 - top, busy );
        check( w.count( WATER ) == 200 && 20 - top <= 6 && busy == 0, line );
    }
    {  // oil: on top of water; sand: through both to the floor
        World w( 20, 30 );
        for ( int y = 20; y < 30; y++ )
            for ( int x = 0; x < 20; x++ )
                w.put( x, y, y < 25 ? WATER : OIL );  // the oil under the water, to begin with
        for ( int x = 5; x < 15; x++ )
            w.put( x, 10, SAND );
        run( w, 3000 );
        snprintf( line, sizeof line, "oil put under water ends on it (oil's middle at row %.1f, water's at %.1f), and sand dropped on both lies on the floor (row %.1f)", meanY( w, OIL ), meanY( w, WATER ), meanY( w, SAND ) );
        check( w.count( OIL ) == 100 && w.count( WATER ) == 100 && meanY( w, OIL ) < meanY( w, WATER ) - 3 && meanY( w, SAND ) > 28 && w.count( SAND ) == 10, line );
    }
    {  // fire: through plant and out
        World w( 30, 30 );
        for ( int y = 15; y < 25; y++ )
            for ( int x = 10; x < 20; x++ )
                w.put( x, y, PLANT );
        w.put( 9, 24, FIRE );
        w.put( 9, 23, FIRE );
        int most = 0;
        for ( int n = 0; n < 1500; n++ )
            w.step( ), most = w.count( FIRE ) > most ? w.count( FIRE ) : most;
        snprintf( line, sizeof line, "a fire beside a block of 100 of plant: %d of it left, %d flames at the most, and it is out (%d flames, %d smoke, %d bright cells)", w.count( PLANT ), most, w.count( FIRE ), w.count( SMOKE ), w.bright( ) );
        check( w.count( PLANT ) <= 10 && most > 10 && w.count( FIRE ) == 0 && w.count( SMOKE ) == 0 && w.bright( ) == 0, line );
    }
    {  // lava and water: rock and steam. Lava and plant: fire. Lava alone: rock in the end. (The panel flat: nothing moves.)
        World w( 10, 10 );
        w.turn( NOWHERE );
        w.put( 4, 4, LAVA ), w.put( 5, 4, WATER );
        int n = 0;
        while ( w.count( LAVA ) && n++ < 300 )
            w.step( );
        check( w.at( 4, 4 ) == ROCK && w.at( 5, 4 ) == STEAM && w.count( WATER ) == 0, "lava beside water: the lava is rock and the water steam" );
        World v( 10, 10 );
        v.turn( NOWHERE );
        v.put( 4, 4, LAVA ), v.put( 5, 4, PLANT );
        for ( n = 0; v.at( 5, 4 ) == PLANT && n < 300; n++ )
            v.step( );
        bool lit = v.at( 5, 4 ) == FIRE;
        for ( n = 0; v.count( LAVA ) && n < 40000; n++ )
            v.step( );
        check( lit && v.at( 4, 4 ) == ROCK && v.bright( ) == 0, "lava beside plant: the plant burns; and left alone the lava cools to rock" );
    }
    {  // ice: freezes the water that touches it; fire melts it. Plant: grows where it touches water
        World w( 10, 10 );
        w.turn( NOWHERE );
        w.put( 4, 4, ICE ), w.put( 5, 4, WATER ), w.put( 6, 4, WATER );
        run( w, 2000 );
        bool froze = w.count( ICE ) == 3 && w.count( WATER ) == 0;
        w.put( 3, 4, FIRE, 25 );
        run( w, 2 );
        for ( int n = 0; w.at( 4, 4 ) == ICE && n < 20; n++ )
            w.put( 3, 4, FIRE, 25 ), w.step( );
        check( froze && w.at( 4, 4 ) == WATER, "ice freezes the water beside it, cell by cell; a fire beside ice melts it to water" );
        World v( 20, 20 );
        v.turn( NOWHERE );
        v.put( 10, 15, PLANT );
        for ( int y = 5; y < 15; y++ )
            for ( int x = 5; x < 15; x++ )
                v.put( x, y, WATER );
        run( v, 3000 );
        int crowded = 0;  // a cell of plant with more than four of plant round it: a lump, not a twig
        for ( int y = 0; y < 20; y++ )
            for ( int x = 0; x < 20; x++ ) {
                int round = 0;
                for ( int n = 0; n < 8; n++ )
                    round += v.at( x + DIRS[ n ][ 0 ], y + DIRS[ n ][ 1 ] ) == PLANT;
                crowded += v.at( x, y ) == PLANT && round > 4;
            }
        snprintf( line, sizeof line, "a plant under a pool of 100 of water grows into it: %d of plant, %d of water left, as twigs (%d cells crowded)", v.count( PLANT ), v.count( WATER ), crowded );
        check( v.count( PLANT ) > 15 && v.count( WATER ) < 100 && crowded <= v.count( PLANT ) / 5, line );
    }
    {  // steam and smoke: up and gone
        World w( 20, 40 );
        for ( int x = 5; x < 15; x++ )
            w.put( x, 38, STEAM ), w.put( x, 36, SMOKE );
        run( w, 25 );
        double up = meanY( w, STEAM );
        run( w, 400 );
        check( up < 34 && w.count( STEAM ) == 0 && w.count( SMOKE ) == 0, "steam and smoke rise, and are gone within a few seconds" );
    }
    {  // down: by the tilt; a shake
        World w( 40, 40 );
        for ( int n = 0; n < 30; n++ )
            w.put( 20, 10 + n % 20, SAND );
        w.turn( 0 );  // down is to the right
        run( w, 200 );
        int right = 0;
        for ( int y = 0; y < 40; y++ )
            right += w.at( 39, y ) == SAND;
        w.turn( NOWHERE );
        int flat = run( w, 5 );
        check( right >= 8 && w.count( SAND ) == 20 && flat == 0, "with down to the right the sand lies against the right wall; lying flat nothing moves" );
        w.turn( DOWN );
        run( w, 200 );
        double before = meanY( w, SAND );
        w.shake( );
        snprintf( line, sizeof line, "a shake throws what is loose up: the sand's middle from row %.1f to %.1f, none lost", before, meanY( w, SAND ) );
        check( meanY( w, SAND ) < before - 8 && w.count( SAND ) == 20, line );
        Down d = downOf( 0, 1, DOWN );
        bool ways = d.k == DOWN && d.fall == FALL && downOf( 1, 0, DOWN ).k == 0 && downOf( -1, 0, DOWN ).k == 4 && downOf( 0, -1, DOWN ).k == 6 && downOf( 0.7, 0.7, DOWN ).k == 1;
        // (Kevin, 2026-12-26: "make the deadzone in the sand game basically nothign and use finer steps with the accelerometer". Before: flat under 0.25 g, an eighth within 4 degrees, 67 degrees half way, a fall of 1, 2 or 3 cells.)
        const double DEG = M_PI / 180;
        bool flatness = downOf( 0.01, 0.01, DOWN ).k == NOWHERE && downOf( 0, 0.02, DOWN ).k == DOWN && downOf( 0, 0.02, NOWHERE ).k == NOWHERE && downOf( 0.04, 0, NOWHERE ).k == 0 && fabs( downOf( 0, 0.1, DOWN ).fall - 0.3 ) < 1e-9 && fabs( downOf( 0, 0.6, DOWN ).fall - 1.8 ) < 1e-9;
        int flaps = 0, lying = NOWHERE, leant = DOWN;  // a reading that wobbles at the edge of flat, 0.017 to 0.029 g: what lay flat stays flat, and what fell falls on
        for ( int n = 0; n < 200; n++ ) {
            double x = 0.005 * cos( n * 1.7 ), y = 0.0225 + 0.006 * sin( n * 2.4 );
            int a = downOf( x, y, lying ).k, b = downOf( x, y, leant ).k;
            flaps += a != lying || b != leant, lying = a, leant = b;
        }
        Down mid = downOf( 0.383, 0.924, DOWN ), near = downOf( sin( 1 * DEG ), cos( 1 * DEG ), DOWN ), off = downOf( -sin( 20 * DEG ), cos( 20 * DEG ), DOWN ), faint = downOf( -0.05 * sin( 20 * DEG ), 0.05 * cos( 20 * DEG ), DOWN );  // 67 degrees, half way between two eighths; 1 degree off straight down; 20 degrees off it, upright, and the same with the panel nearly flat (0.017 g to the side: the reading's wobble)
        bool between = mid.k == 1 && fabs( mid.part - 0.586 ) < 0.01 && downOf( 0.383, 0.924, 1 ).k == 1 && downOf( 0.707, 0.707, DOWN ).k == 1 && downOf( 0.707, 0.707, DOWN ).part == 0 && near.k == DOWN && near.part == 0 && d.part == 0
                       && off.k == DOWN && fabs( off.part - tan( 20 * DEG ) ) < 0.001 && faint.k == DOWN && faint.part == 0;
        snprintf( line, sizeof line, "the tilt: flat under %.2f g (a reading wobbling at that edge flaps %d times in 200); the fall as steep as the tilt; one of the eight ways within %.2f g to the side of it, else between two by the slope (20 degrees off straight down: %.3f of the steps aside)", FLAT, flaps, NOISE, off.part );
        check( ways && flatness && flaps == 0 && between, line );
        {  // the dead zone and the slow fall in the world: at 0.04 g to the right a grain creeps to the right, 0.12 cells a step, and no step calls it at rest
            World c( 60, 9 );
            Down slight = downOf( 0.04, 0, NOWHERE );
            c.lean( slight.k, slight.part, slight.fall );
            c.put( 5, 4, SAND );
            int rests = 0, at = -1;
            for ( int n = 0; n < 100; n++ )
                rests += c.step( ) == 0;
            for ( int x = 0; x < 60; x++ )
                at = c.at( x, 4 ) == SAND ? x : at;
            World s( 60, 9 );  // ...and with the panel upright it is at the wall in a fifth of that
            s.turn( 0 );
            s.put( 5, 4, SAND );
            run( s, 20 );
            snprintf( line, sizeof line, "a tilt just over flat (0.04 g to the right): a grain creeps that way, from column 5 to column %d in 100 steps, at rest in none of them (%d); upright it is at the wall in 20", at, rests );
            check( slight.k == 0 && ( at == 16 || at == 17 ) && rests == 0 && c.count( SAND ) == 1 && s.at( 59, 4 ) == SAND, line );
        }
        {  // between two ways, in the air: 20 degrees off straight down, a grain let go at the same place 2000 times goes down-and-left as often as the tangent of 20 degrees (0.364; by the angle it was 0.444)
            World a( 9, 9 );
            a.lean( off.k, off.part, 1 );
            int aside = 0, straight = 0;
            for ( int n = 0; n < 2000; n++ ) {
                a.put( 4, 4, SAND ), a.step( );
                aside += a.at( 3, 5 ) == SAND, straight += a.at( 4, 5 ) == SAND;
                a.erase( 3, 5 ), a.erase( 4, 5 );
            }
            snprintf( line, sizeof line, "20 degrees off straight down: of 2000 steps in the air %d go down-and-left and %d straight down, a slope of %.3f (the tangent: %.3f)", aside, straight, aside / 2000.0, tan( 20 * DEG ) );
            check( aside + straight == 2000 && fabs( aside / 2000.0 - tan( 20 * DEG ) ) < 0.03, line );
        }
        {  // a twist (Kevin, 2026-12-26: "use the gyro to twist and stuff"): the panel lying flat, a row of sand to the right of the middle. Turned anticlockwise the sand goes clockwise (down the picture, there), turned clockwise the other way, and at a gyro's own few degrees a second nothing moves
            const char* file[ 3 ] = { "down 0.010 -0.020 -0.990\nshakes 3\nchip MPU-9250 at 0x68\nspin 1.50 -2.00 5.00\nwarm 31.2\n", "down 0.010 -0.020 -0.990\nshakes 3\nchip MPU-9250 at 0x68\nspin 1.50 -2.00 90.00\nwarm 31.2\n",
                                      "down 0.010 -0.020 -0.990\nshakes 3\nchip MPU-9250 at 0x68\nspin 1.50 -2.00 -90.00\nwarm 31.2\n" };
            double row[ 3 ], spin[ 3 ];
            int moved[ 3 ] = { 0, 0, 0 }, kept = 0;
            bool read = true, ticks = true;
            for ( int way = 0; way < 3; way++ ) {
                World t( 61, 61 );
                t.turn( NOWHERE );
                for ( int x = 35; x < 55; x++ )
                    t.put( x, 30, SAND );
                read = read && spinParse( file[ way ], spin );
                for ( int n = 0; n < 30; n++ ) {  // a second of it: a quarter turn
                    uint8_t tick = t.tick;
                    moved[ way ] += t.twist( twistOf( spin[ 2 ], 1.0 / 30 ) );
                    ticks = ticks && t.tick == tick;  // (the battery's beat and the belts count them)
                    moved[ way ] += t.step( );
                }
                row[ way ] = meanY( t, SAND ), kept += t.count( SAND );
            }
            bool none = !spinParse( "down 0.010 -0.020 -0.990\nshakes 3\nchip an LSM6 at 0x6A\n", spin ) && !spinParse( "down 2.000 1.900 1.100\nshakes 0\nchip MPU-6500 at 0x68\nspin -14.00 0.20 90.00\nwarm 42.5\nodd\n", spin );
            snprintf( line, sizeof line, "a twist, lying flat, sand right of the middle in row 30: at 5 degrees a second %d moves (row %.1f); a second at 90 anticlockwise takes it down to row %.1f, clockwise up to row %.1f; none lost; no spin line, or an odd chip: no twist", moved[ 0 ], row[ 0 ], row[ 1 ], row[ 2 ] );
            check( read && ticks && none && moved[ 0 ] == 0 && row[ 0 ] == 30 && row[ 1 ] > 35 && row[ 2 ] < 25 && kept == 60, line );
        }
        {  // the readings steadied, and what wakes a world at rest. A still panel at the edge of flat, 0.025 g, its readings wobbling by 0.012 g: taken as they come, down flaps between flat and falling; steadied it stays, and the world is woken once
            Held held, lying;
            double woke[ 2 ] = { 0, 0 }, from[ 2 ] = { 0, 0 };
            steady( held, 0, 1 );  // (a reading far from what is held: a share of it, as of any)
            bool share = fabs( held.y - SMOOTH ) < 1e-9;
            steady( held, 0, 1 );  // (...and the next one far too: a panel turned, taken at once and whole)
            bool whole = held.y == 1;
            int wild = 0;  // lying flat, one wild reading of 0.05 g among still ones: flat it stays
            for ( int n = 0; n < 10; n++ )
                steady( lying, n == 4 ? 0.05 : 0, 0 ), wild += downOf( lying.x, lying.y, NOWHERE ).k != NOWHERE;
            held.x = 0, held.y = 0.025;
            int raw = 0, flaps = 0, wakes = 0, k = downOf( 0, 0.025, DOWN ).k, r = k;
            for ( int n = 0; n < 500; n++ ) {
                double x = 0.012 * sin( n * 1.7 ), y = 0.025 + 0.012 * cos( n * 2.9 );
                int was = r;
                r = downOf( x, y, r ).k, raw += r != was;
                steady( held, x, y );
                Down to = downOf( held.x, held.y, k );  // (as sand.cpp does at each look)
                flaps += to.k != k, wakes += ( to.k < 0 ) != ( k < 0 ) || tilted( woke, held.x, held.y ), k = to.k;
            }
            int slow = 0;
            for ( int n = 1; n <= 100; n++ )  // leant over slowly: 0.4 g in a hundred looks, 0.004 g a look
                slow += tilted( from, 0, 0.004 * n );
            snprintf( line, sizeof line, "a still panel at the edge of flat, 500 wobbling readings: as they come down changes %d times, steadied %d times and the world is woken %d time; one wild reading lying flat: %d; a panel leant over slowly, 0.4 g in a hundred looks, wakes it %d times", raw, flaps, wakes, wild, slow );
            check( share && whole && wild == 0 && raw > 20 && flaps == 0 && wakes == 1 && slow >= 8 && !tilted( from, from[ 0 ] + 0.01, from[ 1 ] - 0.01 ), line );
        }
        {  // down between two ways: a heap poured in the middle of a floor is as far left of the middle as right with down straight down, and to the left with down a third of the way to down-and-left
            double at[ 2 ];
            for ( int lean = 0; lean < 2; lean++ ) {
                World h( 61, 40 );
                h.lean( DOWN, lean ? 0.33 : 0.0 );
                for ( int n = 0; n < 300; n++ ) {
                    h.put( 30, 0, SAND );
                    for ( int s = 0; s < 4; s++ )
                        h.step( );
                }
                run( h, 600 );
                double sum = 0;
                int count = 0;
                for ( int y = 0; y < 40; y++ )
                    for ( int x = 0; x < 61; x++ )
                        if ( h.kind[ h.cell( x, y ) ] == SAND )
                            sum += x, count++;
                at[ lean ] = count ? sum / count : -1;
            }
            snprintf( line, sizeof line, "down between two ways: the heap's middle is at column %.1f with down straight down and at %.1f with it a third of the way to down-and-left", at[ 0 ], at[ 1 ] );
            check( fabs( at[ 0 ] - 30 ) < 1.5 && at[ 1 ] < at[ 0 ] - 4, line );
        }
        long seen[ 2 ] = { NO_COUNT, NO_COUNT };
        bool first = !shaken( seen, 7 ) && !shaken( seen, 7 ), same = !shaken( seen, 7 ), once = !shaken( seen, 8 ), twice = shaken( seen, 8 ), odd = !shaken( seen, 80 ) && !shaken( seen, 8 ), back = !shaken( seen, 2 ) && !shaken( seen, 2 );
        double v[ 3 ];
        long n = 0;
        check( first && same && once && twice && odd && back && tiltParse( "0.02 0.98 -0.11 7\n", v, &n ) && n == 7 && v[ 1 ] == 0.98 && !tiltParse( "0.02 0.9", v, &n ),
               "the shakes' count: the first is only taken, one more read twice is a shake, a number read once is not, a count gone down is taken; and the file's line is read whole or not at all" );
    }
    printf( "sand, the new things:\n" );
    {  // wood: a fuse, a cell at a time, every time; water puts an ember out
        World w( 40, 20 );
        w.turn( NOWHERE );  // (lying flat: nothing drifts, so what is counted is the burning alone)
        for ( int x = 5; x < 25; x++ )
            w.set( x, 10, WOOD );
        int caught = 0, steps = 0;
        while ( !w.count( EMBER ) && caught < 400 )  // a flame held to its end until it catches
            w.put( 4, 10, FIRE ), w.step( ), caught++;
        while ( ( w.count( WOOD ) || w.count( EMBER ) ) && steps < 3000 )
            w.step( ), steps++;
        World v( 20, 20 );
        v.turn( NOWHERE );
        v.set( 10, 10, WOOD ), v.become( v.cell( 10, 10 ), EMBER, 200 );
        for ( int n = 0; n < 8; n++ )
            v.put( 10 + DIRS[ n ][ 0 ], 10 + DIRS[ n ][ 1 ], WATER );
        run( v, 60 );
        snprintf( line, sizeof line, "a line of 20 of wood with a flame held to one end catches after %d steps and burns to the other end in %d, a cell after the other; water round an ember puts it out, and it is wood again", caught, steps );
        check( w.count( WOOD ) == 0 && w.count( EMBER ) == 0 && caught < 400 && steps > 20 * 15 && steps < 20 * 40 && v.count( WOOD ) == 1 && v.count( EMBER ) == 0 && v.count( WATER ) == 7, line );
    }
    {  // gunpowder: lit at one end, a trail of it goes off along its length; what lies on it is thrown, the rock under it broken
        World w( 60, 30 );
        for ( int x = 4; x < 46; x++ )  // (the rock a cell longer at either end: gunpowder slides off a shelf's end as sand does)
            w.set( x, 29, ROCK );
        for ( int x = 5; x < 45; x++ )
            w.put( x, 28, POWDER );
        for ( int x = 20; x < 26; x++ )
            w.put( x, 27, SAND, 1 );
        int steps = 0, highest = 27, held = 0;
        while ( w.count( POWDER ) == 40 && held < 400 )  // a flame held over its end until it takes
            w.put( 5, 27, FIRE ), w.step( ), held++;
        while ( w.count( POWDER ) && steps < 600 ) {
            w.step( ), steps++;
            highest = lowest( w, SAND ) < highest ? lowest( w, SAND ) : highest;
        }
        run( w, 100 );
        snprintf( line, sizeof line, "a trail of 40 of gunpowder lit at one end is gone in %d steps, two cells a step; of the 42 of rock under it %d are left; the six grains of sand that lay on it were thrown up to row %d (from 27) and are all still there", steps, w.count( ROCK ), highest );
        check( w.count( POWDER ) == 0 && held < 400 && steps >= 15 && steps <= 30 && w.count( ROCK ) < 40 && w.count( ROCK ) > 15 && highest < 26 && w.count( SAND ) == 6, line );
    }
    {  // acid: eats a cup of rock and runs out of it; a cup of glass holds it, at rest
        World w( 40, 30 );
        auto cup = [ & ]( int x0, uint8_t of ) {
            for ( int y = 22; y < 30; y++ )
                w.set( x0, y, of ), w.set( x0 + 7, y, of );
            for ( int x = x0; x <= x0 + 7; x++ )
                w.set( x, 29, of );
        };
        cup( 4, ROCK ), cup( 24, GLASS );
        int rock = w.count( ROCK ), glass = w.count( GLASS );
        for ( int y = 23; y < 29; y++ )
            for ( int x = 0; x < 6; x++ )
                w.put( 5 + x, y, ACID ), w.put( 25 + x, y, ACID );
        int busy = run( w, 4000 ), held = 0;
        for ( int y = 23; y < 29; y++ )
            for ( int x = 25; x < 31; x++ )
                held += w.at( x, y ) == ACID;
        snprintf( line, sizeof line, "36 of acid in a cup of rock: %d of its %d cells of rock are left; 36 in a cup of glass: %d are still in it, the glass whole, at rest (%d at something)", w.count( ROCK ), rock, held, busy );
        check( rock == 22 && glass == 22 && w.count( ROCK ) < 10 && w.count( GLASS ) == 22 && held == 36 && busy == 0, line );
    }
    {  // lava on sand: glass; gas: up under a roof, and it burns
        World w( 30, 20 );
        for ( int x = 0; x < 30; x++ )
            w.put( x, 19, SAND );
        for ( int x = 5; x < 25; x++ )
            w.put( x, 18, LAVA );
        run( w, 1500 );
        World v( 31, 30 );
        for ( int x = 5; x <= 25; x++ )
            v.set( x, 5, ROCK );
        for ( int y = 5; y < 11; y++ )
            v.set( 5, y, ROCK ), v.set( 25, y, ROCK );
        for ( int n = 0; n < 30; n++ )
            v.put( 10 + n % 10, 27 + n / 10, GAS );
        run( v, 800 );
        int under = 0;
        for ( int y = 6; y < 11; y++ )
            for ( int x = 6; x < 25; x++ )
                under += v.at( x, y ) == GAS;
        v.put( 15, 14, FIRE, 40 );
        run( v, 400 );
        snprintf( line, sizeof line, "lava lying on sand: %d of glass; 30 of gas let go under a bell of rock: %d of them under its roof; a flame under it, and %d are left", w.count( GLASS ), under, v.count( GAS ) );
        check( w.count( GLASS ) > 5 && under >= 25 && v.count( GAS ) <= 8, line );
    }
    printf( "sand, the machines:\n" );
    {  // a wire: a pulse runs along it a cell a step, one way, and is gone at its end
        World w( 60, 20 );
        w.turn( NOWHERE );
        for ( int x = 5; x < 45; x++ )
            w.set( x, 10, METAL );
        w.set( 4, 10, BATTERY );
        auto head = [ & ] {
            for ( int x = 0; x < 60; x++ )
                if ( w.at( x, 10 ) == METAL && ( w.aux[ w.cell( x, 10 ) ] & 3 ) == 2 )
                    return x;
            return -1;
        };
        int waited = 0;
        while ( head( ) < 0 && waited < 3 * BEAT )
            w.step( ), waited++;
        int first = head( );
        w.erase( 4, 10 );  // (the battery away: this one pulse alone)
        w.step( );
        int second = head( ), tail = w.aux[ w.cell( 5, 10 ) ] & 3;
        run( w, 20 );
        int later = head( );
        int busy = run( w, 40 ), rest = 0;
        for ( int x = 5; x < 45; x++ )
            rest += w.aux[ w.cell( x, 10 ) ] == 0;
        snprintf( line, sizeof line, "a battery gives a wire a pulse within %d steps: it is at cell %d, a step later at %d with the cell behind it resting, twenty steps on at %d, and then gone off the end: all %d cells at rest (%d at something)", waited, first, second, later, rest, busy );
        check( waited <= BEAT && first == 5 && second == 6 && tail == 1 && later == 26 && head( ) == -1 && rest == 40 && busy == 0, line );
    }
    {  // a sensor, a thick crooked wire, an igniter, gunpowder: nothing until a grain falls on the sensor
        World w( 60, 30 );
        w.set( 5, 20, SENSOR );
        for ( int x = 6; x < 30; x++ )
            for ( int y = 19; y < 22; y++ )
                w.set( x, y, METAL );
        for ( int y = 10; y < 19; y++ )
            w.set( 29, y, METAL );
        for ( int x = 29; x < 45; x++ )
            w.set( x, 10, METAL );
        w.set( 45, 10, IGNITER );
        w.set( 45, 11, ROCK ), w.set( 53, 11, ROCK );  // (the shelf a cell longer at either end: gunpowder slides off a shelf's end as sand does)
        for ( int x = 46; x < 53; x++ )
            w.set( x, 11, ROCK ), w.put( x, 10, POWDER );
        int quiet = run( w, 100 ), before = w.count( POWDER ) + 100 * w.count( FIRE );
        w.put( 5, 0, SAND );
        int steps = 0;
        while ( w.count( POWDER ) && steps < 400 )
            w.step( ), steps++;
        snprintf( line, sizeof line, "a sensor, a wire three thick and round two corners, an igniter with gunpowder beside it: at rest for a hundred steps (%d at something), and %d steps after a grain of sand is let fall on the sensor the gunpowder is gone", quiet, steps );
        check( quiet == 0 && before == 7 && steps > 30 && steps < 200, line );
    }
    {  // a gate: shut it holds what lies on it; a pulse opens all of it and what was on it falls through; the next shuts it
        World w( 40, 40 );
        for ( int y = 0; y < 40; y++ )
            w.set( 10, y, ROCK ), w.set( 21, y, ROCK );
        w.erase( 10, 20 ), w.set( 10, 20, METAL );
        for ( int x = 11; x < 21; x++ )
            w.set( x, 20, GATE );
        for ( int x = 11; x < 21; x++ )
            for ( int y = 15; y < 20; y++ )
                w.put( x, y, SAND );
        auto under = [ & ] {
            int n = 0;
            for ( int y = 21; y < 40; y++ )
                for ( int x = 11; x < 21; x++ )
                    n += w.at( x, y ) == SAND;
            return n;
        };
        auto open = [ & ] {
            int n = 0;
            for ( int x = 11; x < 21; x++ )
                n += w.aux[ w.cell( x, 20 ) ] & 1;
            return n;
        };
        int held = ( run( w, 60 ), under( ) );
        w.pulse( w.cell( 9, 20 ) );
        run( w, 30 );
        int opened = open( ), fell = ( run( w, 60 ), under( ) );
        run( w, GATE_COOL );
        w.pulse( w.cell( 9, 20 ) );
        run( w, 30 );
        int shut = open( );
        for ( int x = 11; x < 21; x++ )
            w.put( x, 15, SAND );
        run( w, 60 );
        snprintf( line, sizeof line, "50 grains on a shut gate of ten cells: %d fall through; a pulse at its end: %d of its cells open, %d grains through; the next pulse: %d open, and of ten grains more %d fall through", held, opened, fell, shut, under( ) - fell );
        check( held == 0 && opened == 10 && fell == 50 && shut == 0 && under( ) == 50 && w.count( GATE ) == 10 && w.count( SAND ) == 60, line );
    }
    {  // a mesh: water through it, sand on it; a belt carries a cell a step and lets fall at its end
        World w( 30, 30 );
        for ( int x = 0; x < 30; x++ )
            w.set( x, 15, MESH );
        for ( int n = 0; n < 20; n++ )
            w.put( 3 + n % 5, 5 + n / 5, SAND ), w.put( 15 + n % 5, 5 + n / 5, WATER ), w.put( 5 + n % 5, 1 + n / 5, WATER );  // (and water over the sand: it runs off the heap and through)
        run( w, 1500 );
        int over = 0, sandOver = 0;
        for ( int y = 0; y < 15; y++ )
            for ( int x = 0; x < 30; x++ )
                over += w.at( x, y ) == WATER, sandOver += w.at( x, y ) == SAND;
        World v( 40, 20 );
        for ( int x = 5; x < 31; x++ )
            v.set( x, 10, BELT_R ), v.set( x, 15, BELT_L );
        v.put( 6, 9, SAND ), v.put( 29, 14, POWDER );
        run( v, 10 );
        bool carried = v.at( 16, 9 ) == SAND && v.at( 19, 14 ) == POWDER;
        run( v, 60 );
        snprintf( line, sizeof line, "over a mesh, 20 of sand and 40 of water: %d of the water still over it, %d of the sand; a grain on a belt to the right is ten cells on after ten steps, one on a belt to the left ten back, and each falls off its belt's end", over, sandOver );
        check( over == 0 && sandOver == 20 && w.count( WATER ) == 40 && carried && v.at( 31, 19 ) == SAND && v.at( 4, 19 ) == POWDER, line );
    }
    {  // a fan holds sand up in its shaft; a pump lifts a pool into a tray over it
        World w( 21, 60 );
        for ( int y = 20; y < 60; y++ )
            w.set( 7, y, ROCK ), w.set( 13, y, ROCK );
        for ( int x = 8; x < 13; x++ )
            w.set( x, 59, FAN );
        int put = 0;
        for ( int n = 0; n < 200; n++ )
            put += n < 40 && w.put( 8 + n % 5, 22, SAND ), w.step( );
        double hung = meanY( w, SAND );
        for ( int x = 8; x < 13; x++ )
            w.erase( x, 59 );  // (the fan away: it comes down)
        run( w, 200 );
        World v( 28, 40 );  // (a pool from wall to wall: it does not run out along the floor)
        for ( int y = 34; y < 40; y++ )
            for ( int x = 0; x < 28; x++ )
                v.put( x, y, WATER );
        for ( int y = 21; y < 36; y++ )
            v.set( 14, y, PUMP );
        for ( int x = 15; x < 27; x++ )
            v.set( x, 21, ROCK );
        for ( int y = 16; y < 22; y++ )
            v.set( 13, y, ROCK ), v.set( 26, y, ROCK );
        int water = v.count( WATER );
        run( v, 400 );
        int tray = 0;
        for ( int y = 0; y < 21; y++ )
            for ( int x = 14; x < 26; x++ )
                tray += v.at( x, y ) == WATER;
        snprintf( line, sizeof line, "%d grains of sand let into a shaft over a fan hang at row %.0f on average (the fan is at 59), and lie at %.0f with the fan gone; a pipe of pump from a pool of %d of water to a tray over it: %d of it in the tray after 400 steps (the pool is down to the row under the pipe's foot), none lost", put, hung, meanY( w, SAND ), water, tray );
        check( put == 40 && hung < 50 && meanY( w, SAND ) > 54 && w.count( SAND ) == 40 && tray > 30 && v.count( WATER ) == water, line );
    }
    {  // a heater boils and melts; a cooler makes water of steam, ice of water, rock of lava, and puts a flame out
        World w( 20, 20 );
        for ( int x = 0; x < 20; x++ )
            w.set( x, 19, HEATER );
        for ( int x = 0; x < 20; x++ )
            w.put( x, 18, x < 10 ? WATER : ICE );
        int most = 0;
        for ( int n = 0; n < 400; n++ )
            w.step( ), most = w.count( STEAM ) > most ? w.count( STEAM ) : most;
        World v( 20, 20 );
        v.turn( NOWHERE );
        for ( int x = 0; x < 20; x++ )
            v.set( x, 10, COOLER );
        for ( int x = 0; x < 20; x++ )
            v.put( x, 9, x < 5 ? STEAM : x < 10 ? LAVA : x < 15 ? WATER : FIRE, 200 );
        run( v, 600 );
        snprintf( line, sizeof line, "ten of water and ten of ice on a heater: no ice after 400 steps, and up to %d of steam at once; five each of steam, lava, water and fire on a cooler: %d of water or ice, %d of rock, %d of fire", most, v.count( WATER ) + v.count( ICE ), v.count( ROCK ), v.count( FIRE ) );
        check( w.count( ICE ) == 0 && most >= 5 && v.count( STEAM ) == 0 && v.count( LAVA ) == 0 && v.count( ROCK ) == 5 && v.count( FIRE ) == 0 && v.count( WATER ) + v.count( ICE ) == 10 && v.count( ICE ) >= 5, line );
    }
    printf( "sand, the more things:\n" );  // (Kevin, 2026-12-26: "make a bunch more materials in the sand game that iteract in interesting ways")
    {  // the tables: each of the more things is in each of them what its rule needs (a table one place out shows here)
        bool dim = true;
        for ( int k = SEED; k < KINDS; k++ )
            dim = dim && !BRIGHT[ k ] && !AIRY[ k ];
        bool loose = LOOSE[ SEED ] && LOOSE[ BUG ] && LOOSE[ MERCURY ] && LOOSE[ NITRO ] && LOOSE[ SODA ] && LOOSE[ CLAY ] && !LOOSE[ WAX ] && !LOOSE[ ROCKET ] && !LOOSE[ BRICK ] && !LOOSE[ EMBER ] && !LOOSE[ COOLER ] && LOOSE[ ACID ];
        bool still = STILL[ WAX ] && STILL[ BRICK ] && !STILL[ ROCKET ] && !STILL[ SEED ] && !STILL[ BUG ] && !STILL[ MERCURY ] && !STILL[ NITRO ] && !STILL[ SODA ] && !STILL[ CLAY ] && !STILL[ EMBER ] && !STILL[ COOLER ] && STILL[ MESH ];
        bool heavy = WEIGHT[ MERCURY ] > WEIGHT[ LAVA ] && GIVES[ MERCURY ] > WEIGHT[ LAVA ] && WEIGHT[ BUG ] <= GIVES[ OIL ] && WEIGHT[ NITRO ] == GIVES[ NITRO ] && WEIGHT[ SEED ] > GIVES[ WATER ] && WEIGHT[ SODA ] > GIVES[ ACID ] && WEIGHT[ CLAY ] == WEIGHT[ SAND ]
                     && GIVES[ SEED ] == 255 && GIVES[ BUG ] == 255 && GIVES[ SODA ] == 255 && GIVES[ CLAY ] == 255 && GIVES[ WAX ] == 255 && GIVES[ ROCKET ] == 255 && GIVES[ BRICK ] == 255 && GIVES[ EMBER ] == 255 && GIVES[ COOLER ] == 255;
        bool liquid = LIQUID[ MERCURY ] && LIQUID[ NITRO ] && !LIQUID[ SEED ] && !LIQUID[ BUG ] && !LIQUID[ SODA ] && !LIQUID[ CLAY ] && !LIQUID[ WAX ] && !LIQUID[ EMBER ] && !LIQUID[ COOLER ] && LIQUID[ ACID ];
        bool eaten = EATEN[ SEED ] && EATEN[ BUG ] && EATEN[ CLAY ] && EATEN[ ROCKET ] && !EATEN[ MERCURY ] && !EATEN[ NITRO ] && !EATEN[ SODA ] && !EATEN[ WAX ] && !EATEN[ BRICK ] && EATEN[ METAL ] && !EATEN[ BATTERY ] && !EATEN[ EMBER ];
        bool sourced = pours( SEED ) && pours( BUG ) && pours( MERCURY ) && pours( NITRO ) && pours( SODA ) && pours( CLAY ) && !pours( WAX ) && !pours( ROCKET );
        check( KINDS == 39 && dim && loose && still && heavy && liquid && eaten && sourced, "the more things in the tables: none is counted as bright; seed, bug, mercury, nitro, soda and clay are loose (and a source can be of them), wax and brick are let be, mercury is heavier than lava and a bug no heavier than oil, mercury and nitro are liquids, and acid takes seed, bug, clay and rocket" );
    }
    {  // seed: where it lies beside water it is a plant; dry it stays a seed, at rest; a flame burns it, and a bug
        World w( 20, 20 );
        for ( int x = 0; x < 20; x++ )
            w.put( x, 18, WATER ), w.put( x, 19, WATER );
        for ( int x = 2; x < 20; x += 4 )
            w.put( x, 10, SEED );
        int sprouted = 0;
        while ( w.count( SEED ) && sprouted < 100 )
            w.step( ), sprouted++;
        int plants = w.count( PLANT );
        World d( 20, 20 );
        d.put( 10, 5, SEED );
        int busy = run( d, 60 );
        World v( 20, 20 );  // a seed on the floor, and a bug in a pit two deep (it cannot walk off), a flame held over each
        v.put( 5, 19, SEED ), v.put( 12, 19, BUG );
        for ( int y = 18; y < 20; y++ )
            v.set( 11, y, ROCK ), v.set( 13, y, ROCK );
        int burnt = 0;
        while ( ( v.count( SEED ) || v.count( BUG ) ) && burnt < 100 )
            v.put( 5, 18, FIRE ), v.put( 12, 18, FIRE ), v.step( ), burnt++;
        snprintf( line, sizeof line, "five seeds let fall into a puddle are all plants after %d steps (%d of plant: they grow on); one on dry ground stays a seed, at rest (%d at something); a flame held over a seed and over a bug: both burnt after %d steps", sprouted, plants, busy, burnt );
        check( sprouted < 100 && plants >= 5 && d.at( 10, 19 ) == SEED && busy == 0 && burnt < 100, line );
    }
    {  // bug: walks, up a step, about at a wall; on a pool; eats plant, climbing it, and leaves seeds and bugs
        World w( 20, 12 );  // a pen, columns 5 to 11, its walls three high, a step one high in its middle
        for ( int y = 9; y < 12; y++ )
            w.set( 4, y, ROCK ), w.set( 12, y, ROCK );
        w.set( 8, 11, ROCK );
        w.put( 5, 11, BUG, 0 );
        int ends = 0, out = 0, one = 0;
        for ( int n = 0; n < 400; n++ ) {
            w.step( );
            ends |= ( w.at( 5, 11 ) == BUG ) | ( w.at( 11, 11 ) == BUG ) << 1 | ( w.at( 8, 10 ) == BUG ) << 2;
            one += w.count( BUG ) == 1;
            for ( int y = 0; y < 12; y++ )
                for ( int x = 0; x < 20; x++ )
                    out += w.at( x, y ) == BUG && ( x < 5 || x > 11 );
        }
        World t( 20, 12 );  // a pen of three cells: it is to and fro all the time (about at each wall at once, not when the dice next turn it)
        for ( int y = 9; y < 12; y++ )
            t.set( 4, y, ROCK ), t.set( 8, y, ROCK );
        t.put( 5, 11, BUG, 0 );
        int moves = 0;
        for ( int n = 0, at = 5; n < 100; n++ ) {
            t.step( );
            int now = t.at( 5, 11 ) == BUG ? 5 : t.at( 6, 11 ) == BUG ? 6 : 7;
            moves += now != at, at = now;
        }
        int way = 0;  // 32 bugs, each in a world of its own, walk up to a stem three high: it is in the way, and is eaten at the next step the bug walks (31 of them: one turns about just then. By its look beside it alone, 22)
        for ( int n = 0; n < 32; n++ ) {
            World q( 12, 6, CAP, { }, 100 + n );
            for ( int y = 3; y < 6; y++ )
                q.set( 6, y, PLANT );
            q.put( 2, 5, BUG, 0 );
            for ( int s = 0; s < 300 && q.at( 5, 5 ) != BUG && q.count( PLANT ) == 3; s++ )
                q.step( );
            run( q, 10 );
            way += q.count( PLANT ) < 3;
        }
        World p( 20, 10 );
        for ( int x = 0; x < 20; x++ )
            p.put( x, 8, WATER ), p.put( x, 9, WATER );
        p.put( 10, 2, BUG );
        run( p, 100 );
        World h( 40, 16 );  // a hedge eight high, four bugs on the ground beside it
        for ( int y = 8; y < 16; y++ )
            for ( int x = 15; x < 30; x++ )
                if ( ( x + y ) % 2 )
                    h.set( x, y, PLANT );
        for ( int x = 9; x < 13; x++ )
            h.put( x, 15, BUG );
        int hedge = h.count( PLANT ), soon = ( run( h, 100 ), h.count( PLANT ) ), late = ( run( h, 300 ), h.count( PLANT ) );
        snprintf( line, sizeof line, "a bug in a pen with a step in it is at both ends and on the step in 400 steps, never out of it, and one bug all the time; in a pen of three cells it moves %d times in 100 steps; of 32 that walk up to a stem %d are into it ten steps on; one let fall on a pool walks on it (row %d of 10, the water under it); four beside a hedge of %d of plant: %d of it left after 100 steps and %d after 400, with %d bugs and %d seeds", moves, way, lowest( p, BUG ), hedge, soon, late, h.count( BUG ), h.count( SEED ) );
        check( ends == 7 && out == 0 && one == 400 && moves >= 20 && t.count( BUG ) == 1 && way >= 28 && lowest( p, BUG ) == 7 && p.count( BUG ) == 1 && p.count( WATER ) == 40 && soon <= hedge - 8 && late <= hedge / 6 && h.count( BUG ) > 4 && h.count( SEED ) > 0, line );
    }
    {  // mercury: under everything; a wire that runs, so a pool of it in a gap joins two wires until the panel is tipped
        World w( 20, 30 );
        for ( int y = 20; y < 30; y++ )
            for ( int x = 0; x < 20; x++ )
                w.put( x, y, WATER );
        for ( int y = 5; y < 10; y++ )
            for ( int x = 0; x < 20; x++ )
                w.put( x, y, MERCURY );
        for ( int x = 5; x < 15; x++ )
            w.put( x, 0, SAND );
        int busy = run( w, 150 );
        World v( 40, 20 );  // a battery, a wire, a gap of seven cells with a floor of rock under it, a wire
        v.set( 4, 11, BATTERY );
        for ( int x = 5; x < 14; x++ )
            v.set( x, 11, METAL ), v.set( x + 16, 11, METAL );
        for ( int x = 13; x < 22; x++ )
            v.set( x, 12, ROCK );
        auto across = [ & ]( int steps ) {  // the steps, of so many, in which the far wire carries a pulse
            int n = 0;
            for ( int s = 0; s < steps; s++ )
                v.step( ), n += ( v.aux[ v.cell( 26, 11 ) ] & 3 ) == 2;
            return n;
        };
        int open = across( 2 * BEAT );
        for ( int x = 14; x < 21; x++ )
            v.put( x, 5, MERCURY );
        int joined = across( 2 * BEAT ), in = 0;
        for ( int x = 14; x < 21; x++ )
            in += v.at( x, 11 ) == MERCURY;
        v.turn( 0 );  // tipped: down is to the right, and the mercury runs out of the gap
        run( v, 60 );
        int tipped = across( 2 * BEAT );
        v.erase( 4, 11 );
        int rest = run( v, 60 );
        World m( 30, 20 );  // a cell of mercury in a wire, which a machine moves before its look in the step it carries the pulse (so it has none: `seen`, as a fan's lift leaves it): the pulse goes on, once, and none comes back
        m.turn( NOWHERE );
        for ( int x = 5; x < 21; x++ )
            m.set( x, 10, x == 10 ? MERCURY : METAL );
        m.pulse( m.cell( 4, 10 ) );
        int back = 0, on = 0;
        for ( int n = 0; n < 40; n++ ) {
            if ( ( m.aux[ m.cell( 10, 10 ) ] & 3 ) == 2 )
                m.seen[ m.cell( 10, 10 ) ] = uint8_t( m.tick + 1 );
            m.step( );
            back += ( m.aux[ m.cell( 7, 10 ) ] & 3 ) == 2, on += ( m.aux[ m.cell( 15, 10 ) ] & 3 ) == 2;
        }
        snprintf( line, sizeof line, "mercury let go over water, sand over both: after 150 steps the water's middle is at row %.1f, the sand's at %.1f, the mercury's at %.1f, at rest (%d at something); two wires with a gap between them: %d pulses get across in %d steps; mercury poured into the gap (%d of 7 cells lie in it): %d; the panel tipped so that it runs out: %d; and with the battery gone all of it rests (%d); a pulse through a cell of mercury that a machine moved in that step passes each side of it %d and %d time", meanY( w, WATER ), meanY( w, SAND ), meanY( w, MERCURY ), busy, open, 2 * BEAT, in, joined, tipped, rest, back, on );
        check( meanY( w, WATER ) < meanY( w, SAND ) && meanY( w, SAND ) < meanY( w, MERCURY ) && lowest( w, MERCURY ) == 25 && busy == 0 && w.count( MERCURY ) == 100 && w.count( WATER ) == 200 && w.count( SAND ) == 10
               && open == 0 && in == 7 && joined >= 1 && tipped == 0 && rest == 0 && v.count( MERCURY ) == 7 && back == 1 && on == 1, line );
    }
    {  // nitro: a flame sets it off, and so along it; a fall of NITRO_DROP cells does, one cell less does not; a shake; a heater
        World w( 30, 20 );
        for ( int x = 10; x < 20; x++ )
            w.put( x, 19, NITRO );
        int quiet = run( w, 30 ), held = 0, gone = 0, flames = 0;
        while ( w.count( NITRO ) == 10 && held < 100 )
            w.put( 9, 19, FIRE ), w.step( ), held++;
        while ( w.count( NITRO ) && gone < 100 )
            w.step( ), gone++, flames = w.count( FIRE ) > flames ? w.count( FIRE ) : flames;
        World f( 30, 40 );  // three cells let fall: one cell short of NITRO_DROP; NITRO_DROP; and on to a ledge and off it to the floor, each fall four short (they do not add up)
        f.put( 5, 39 - ( NITRO_DROP - 1 ), NITRO ), f.put( 15, 39 - NITRO_DROP, NITRO );
        f.set( 24, 39 - ( NITRO_DROP - 4 ), ROCK ), f.put( 24, 39 - 2 * ( NITRO_DROP - 4 ) - 1, NITRO );
        run( f, 30 );
        World p( 30, 60 );  // a pool three deep, at rest; then shaken
        for ( int y = 57; y < 60; y++ )
            for ( int x = 0; x < 30; x++ )
                p.put( x, y, NITRO );
        int pool = run( p, 30 );
        p.shake( );
        run( p, 100 );
        World h( 10, 10 );
        h.set( 5, 9, HEATER ), h.put( 5, 8, NITRO );
        int heated = 0;
        while ( h.count( NITRO ) && heated < 100 )
            h.step( ), heated++;
        snprintf( line, sizeof line, "a puddle of ten of nitro lies at rest (%d at something); a flame held to its end, and %d steps on all of it is gone (%d flames at the most); a cell of it let fall %d cells stays, one let fall %d goes off, one that falls twice by four less than that stays (%d on the floor); of a pool of 90 at rest (%d) %d are left after a shake; on a heater it goes off in %d steps", quiet, gone, flames, NITRO_DROP - 1, NITRO_DROP, ( f.at( 23, 39 ) == NITRO ) + ( f.at( 25, 39 ) == NITRO ), pool, p.count( NITRO ), heated );
        check( quiet == 0 && held < 100 && gone < 20 && flames >= 10 && f.at( 5, 39 ) == NITRO && ( f.at( 23, 39 ) == NITRO ) + ( f.at( 25, 39 ) == NITRO ) == 1 && f.count( NITRO ) == 2 && pool == 0 && p.count( NITRO ) < 90 / 4 && heated < 100, line );
    }
    {  // soda: acid that touches it is water; a flame beside it goes out, an ember is wood again
        World w( 20, 20 );
        for ( int x = 0; x < 20; x++ )
            w.put( x, 18, ACID ), w.put( x, 19, ACID );
        for ( int n = 0; n < 20; n++ )
            w.put( 5 + n % 10, 5 + n / 10, SODA );
        int steam = 0;
        for ( int n = 0; n < 150; n++ )
            w.step( ), steam = w.count( STEAM ) > steam ? w.count( STEAM ) : steam;
        World v( 20, 20 );
        v.turn( NOWHERE );
        v.put( 5, 5, FIRE, 25 ), v.set( 14, 5, WOOD ), v.become( v.cell( 14, 5 ), EMBER, 200 );
        for ( int n = 0; n < 8; n++ )
            v.put( 5 + DIRS[ n ][ 0 ], 5 + DIRS[ n ][ 1 ], SODA ), v.put( 14 + DIRS[ n ][ 0 ], 5 + DIRS[ n ][ 1 ], SODA );
        run( v, 2 );
        int flames = v.count( FIRE );
        run( v, 60 );
        snprintf( line, sizeof line, "20 of soda let fall into a pool of 40 of acid: after 150 steps %d of acid and %d of soda are left, %d of water there, up to %d of steam at once; a flame ringed with soda is out in two steps (%d flames), an ember ringed with it is wood again, and each used up one of its eight (%d of 16 left)", w.count( ACID ), w.count( SODA ), w.count( WATER ), steam, flames, v.count( SODA ) );
        check( w.count( ACID ) <= 24 && w.count( ACID ) + 20 - w.count( SODA ) == 40 && w.count( WATER ) >= 16 && steam >= 3 && flames == 0 && v.at( 14, 5 ) == WOOD && v.count( EMBER ) == 0 && v.count( SODA ) == 14, line );
    }
    {  // clay: a flame bakes it, and a heater; acid takes clay and not brick; a blast breaks rock and not brick. Wax: a heater melts it to oil, a cooler sets oil to wax
        World w( 20, 20 );
        w.turn( NOWHERE );
        for ( int x = 5; x < 10; x++ )
            w.put( x, 5, CLAY ), w.set( x, 12, WAX );
        int baked = 0, melted = 0;
        while ( w.count( CLAY ) == 5 && baked < 100 )
            w.put( 4, 5, FIRE ), w.step( ), baked++;
        while ( w.count( WAX ) == 5 && melted < 300 )
            w.put( 4, 12, FIRE ), w.step( ), melted++;
        World h( 20, 20 );
        for ( int x = 0; x < 20; x++ )
            h.set( x, 19, HEATER ), h.put( x, 18, x < 10 ? CLAY : WAX );
        run( h, 100 );
        World c( 20, 20 );
        c.turn( NOWHERE );
        for ( int x = 0; x < 10; x++ )
            c.set( x, 10, COOLER ), c.put( x, 9, OIL );
        run( c, 300 );
        World a( 20, 20 );  // acid on a floor half of clay, half of brick
        for ( int x = 0; x < 20; x++ )
            a.set( x, 19, x < 10 ? CLAY : BRICK ), a.put( x, 18, ACID );
        run( a, 600 );
        World b( 30, 20 );  // nitro on a shelf of brick, and on one of rock
        for ( int x = 0; x < 30; x++ )
            b.set( x, 8, BRICK ), b.set( x, 19, ROCK );
        for ( int x = 5; x < 25; x++ )
            b.put( x, 7, NITRO ), b.put( x, 18, NITRO );
        for ( int n = 0; n < 200 && b.count( NITRO ); n++ )
            b.put( 4, 7, FIRE ), b.put( 4, 18, FIRE ), b.step( );
        snprintf( line, sizeof line, "a flame held to a row of clay: the first of it is brick after %d steps; held to wax: the first of it melted after %d; ten each of clay and wax on a heater: %d of brick and %d of oil after 100 steps; ten of oil on a cooler: %d of wax after 300; acid on a floor of ten of clay and ten of brick: %d of the clay left, %d of the brick; nitro gone off on a shelf of 30 of brick and on one of 30 of rock: %d of the brick left, %d of the rock",
                  baked, melted, h.count( BRICK ), h.count( OIL ), c.count( WAX ), a.count( CLAY ), a.count( BRICK ), b.count( BRICK ), b.count( ROCK ) );
        check( baked < 100 && w.count( BRICK ) >= 1 && melted < 300 && h.count( BRICK ) == 10 && h.count( CLAY ) == 0 && h.count( OIL ) == 10 && h.count( WAX ) == 0 && c.count( WAX ) == 10 && c.count( OIL ) == 0 && a.count( CLAY ) < 6 && a.count( BRICK ) == 10
               && b.count( NITRO ) == 0 && b.count( BRICK ) == 30 && b.count( ROCK ) < 30, line );
    }
    {  // wax round a wick of wood: a candle, which burns down a cell after the other, the wax about the ember running off as oil
        World w( 21, 30 );
        for ( int y = 12; y < 30; y++ )
            w.set( 9, y, WAX ), w.set( 10, y, WOOD ), w.set( 11, y, WAX );
        int caught = 0, steps = 0, flames = 0;
        while ( !w.count( EMBER ) && caught < 400 )
            w.put( 10, 11, FIRE ), w.step( ), caught++;
        while ( ( w.count( WOOD ) || w.count( EMBER ) ) && steps < 3000 )
            w.step( ), steps++, flames = w.count( EMBER ) > flames ? w.count( EMBER ) : flames;
        snprintf( line, sizeof line, "a candle, 36 of wax round a wick of 18 of wood: lit at the top it burns down in %d steps, never more than %d cells of the wick alight, and %d of the wax is left, the rest run off as oil or burnt (%d of oil)", steps, flames, w.count( WAX ), w.count( OIL ) );
        check( caught < 400 && steps > 18 * 15 && steps < 18 * 40 && flames <= 3 && w.count( WAX ) <= 26 && w.count( WAX ) + w.count( OIL ) <= 36, line );
    }
    {  // rocket: lit it flies up and bursts into grains of one colour; under a roof it bursts there, none of it through the roof, and lights what burns beside it; one under another waits for it
        World w( 31, 120 );
        w.set( 15, 119, ROCKET );
        int held = 0, flew = 0, top = 119, trail = 0;
        while ( w.at( 15, 119 ) == ROCKET && held < 100 )
            w.put( 14, 119, FIRE ), w.step( ), held++;
        while ( w.count( ROCKET ) && flew < 200 ) {
            int behind = 0;  // flames in the 14 rows under it, well over the one that lit it
            for ( int y = top; y < top + 14 && y < 100; y++ )
                for ( int x = 0; x < 31; x++ )
                    behind += w.at( x, y ) == FIRE;
            top = lowest( w, ROCKET ), trail = behind > trail ? behind : trail, w.step( ), flew++;
        }
        int stars = w.count( SAND ), hues = 0, high = lowest( w, SAND ), wide = 0;
        for ( int y = 0; y < 120; y++ )
            for ( int x = 0; x < 31; x++ )
                if ( w.at( x, y ) == SAND )
                    hues |= 1 << w.aux[ w.cell( x, y ) ] % HUES, wide = abs( x - 15 ) > wide ? abs( x - 15 ) : wide;
        World r( 31, 40 );  // a roof of rock, a leaf of plant under it to either side of where the rocket comes up
        for ( int x = 0; x < 31; x++ )
            r.set( x, 20, ROCK );
        r.set( 14, 21, PLANT ), r.set( 16, 21, PLANT ), r.set( 15, 39, ROCKET );
        for ( int n = 0; n < 100 && r.at( 15, 39 ) == ROCKET; n++ )
            r.put( 14, 39, FIRE ), r.step( );
        int under = 0, over = 0, leaves = 2;
        for ( int n = 0; n < 60 && r.count( ROCKET ); n++ )
            r.step( );
        leaves = r.count( PLANT );
        for ( int y = 0; y < 40; y++ )
            for ( int x = 0; x < 31; x++ )
                ( y < 20 ? over : under ) += r.at( x, y ) == SAND;
        World t( 31, 120 );  // three, one on the other, a flame held to the lowest
        for ( int y = 117; y < 120; y++ )
            t.set( 15, y, ROCKET );
        int most = 0, first = -1;  // (first: the row of the first grain to show. High up: the lowest waited for the two over it, it did not burst where it stood)
        for ( int n = 0; n < 300; n++ )
            t.put( 14, 119, FIRE ), t.step( ), most = t.count( SAND ) > most ? t.count( SAND ) : most, first = first < 0 && t.count( SAND ) ? lowest( t, SAND ) : first;
        snprintf( line, sizeof line, "a rocket with a flame held to it is off after %d steps, flies %d cells in %d steps with up to %d flames behind it, and bursts: %d grains of sand within %d cells to either side, the highest at row %d, of %d colour; under a roof it bursts there, among its own flames, %d grains under the roof and %d over it, and of the two leaves beside it %d are left; of three, one on the other, lit at the lowest, none is left, there are %d grains, and the first of them showed at row %d",
                  held, 119 - top, flew, trail, stars, wide, high, __builtin_popcount( unsigned( hues ) ), under, over, leaves, most, first );
        check( held < 100 && 119 - top >= ROCKET_FLIES && 119 - top <= ROCKET_FLIES + 30 && flew <= ( ROCKET_FLIES + 30 ) / ROCKET_FAST + 2 && trail >= 3 && stars >= ROCKET_STARS / 2 && stars <= ROCKET_STARS && wide <= ROCKET_SPREAD && high >= top - ROCKET_SPREAD && __builtin_popcount( unsigned( hues ) ) == 1
               && under >= 1 && over == 0 && leaves == 0 && t.count( ROCKET ) == 0 && most > ROCKET_STARS && first >= 0 && first < 117 - ROCKET_FLIES + ROCKET_SPREAD + 1, line );
    }
    printf( "sand, the light:\n" );
    {  // the colours are what the rule says; the cap holds, the oldest going first; the worst picture is under a quarter of white
        int bulk = 0, bright = 0, least = 1000;
        for ( int k = SAND; k < KINDS; k++ )
            for ( int a = 0; a < 256; a++ ) {
                int l = light( colour( uint8_t( k ), uint8_t( a ) ) );
                ( BRIGHT[ k ] ? bright : bulk ) = l > ( BRIGHT[ k ] ? bright : bulk ) ? l : ( BRIGHT[ k ] ? bright : bulk );
                uint32_t c = colour( uint8_t( k ), uint8_t( a ) );
                int most = int( c >> 16 & 255 ) > int( c >> 8 & 255 ) ? int( c >> 16 & 255 ) : int( c >> 8 & 255 );
                most = most > int( c & 255 ) ? most : int( c & 255 );
                least = most < least ? most : least;
            }
        bool patterns = shown( BRICK, 0, 1, 0, 0 ) != colour( BRICK, 0 ) && shown( BRICK, 0, 1, 1, 0 ) == colour( BRICK, 0 ) && shown( BRICK, 0, 0, 1, 0 ) != colour( BRICK, 0 ) && shown( BRICK, 0, 2, 4, 0 ) != colour( BRICK, 0 )  // brick: a joint along every third row, and up through each course at every fourth cell, the next course's two cells on
                        && shown( MERCURY, 0, 0, 0, 0 ) != colour( MERCURY, 0 ) && shown( MERCURY, 0, 1, 0, 0 ) == colour( MERCURY, 0 ) && shown( MERCURY, 2, 0, 0, 0 ) == colour( METAL, 2 ) && shown( NITRO, 0, 0, 0, 0 ) == colour( NITRO, 0 ) && shown( SEED, 1, 3, 3, 0 ) == colour( SEED, 1 )  // mercury: its glint, and none on a pulse (a wire's amber); the rest are their colour, not woven as the machines
                        && colour( ROCKET, 0x80 | 40 ) != colour( ROCKET, 0x80 | ( 40 - ROCKET_FAST ) ) && colour( ROCKET, 0 ) == colour( ROCKET, 1 );  // a rocket: another colour at every other step of its flight, one where it stands
        int more = 0, over = 0;  // the brightest of the more things; and every kind as a cell of it shows at its place (the machines' weave, brick's joints, mercury's glint): how many are brighter than the kind may be
        for ( int k = SAND; k < KINDS; k++ )
            for ( int a = 0; a < 256; a++ ) {
                more = k > EMBER && light( colour( uint8_t( k ), uint8_t( a ) ) ) > more ? light( colour( uint8_t( k ), uint8_t( a ) ) ) : more;
                for ( int at = 0; at < 144; at++ )
                    over += light( shown( uint8_t( k ), uint8_t( a ), at % 12, at / 12, uint8_t( at ) ) ) > ( BRIGHT[ k ] ? BRIGHT_MOST : BULK_MOST );
            }
        snprintf( line, sizeof line, "what can fill the screen is no brighter than %d thousandths of white (the rule: %d; of the more things: %d), what is counted no brighter than %d (%d), and none is brighter as it shows at its place (brick laid in courses, mercury with its glint); and nothing is too dim for the LEDs (the least strong colour of any: %d of 255)", bulk, BULK_MOST, more, bright, BRIGHT_MOST, least );
        check( bulk <= BULK_MOST && more <= BULK_MOST && more > 0 && over == 0 && patterns && bright <= BRIGHT_MOST && least >= SEEN_LEAST && light( 0xFFFFFF ) == 1000 && light( 0 ) == 0 && light( 0xFF0000 ) == 333, line );
        World w( 60, 60, 100 );
        int most = 0;
        for ( int n = 0; n < 600; n++ )
            w.put( 10 + n % 40, 0, SAND, n ), w.step( ), most = w.bright( ) > most ? w.bright( ) : most;
        bool capped = most == 100 && w.count( SAND ) <= 100;
        World v( 30, 30, 50 );
        v.turn( NOWHERE );
        for ( int n = 0; n < 50; n++ )
            v.put( n % 30, 10 + n / 30, LAVA );
        for ( int n = 0; n < 20; n++ )
            v.put( n, 20, FIRE );
        // which go: the oldest, each time (become() no longer looks through the table for it every time). 50 grains numbered as they are put, the table full; ten more: the first ten are gone.
        // Five from the middle taken away and fifteen more put: five into the room, and for the other ten the oldest left go, 10 to 19. Fifteen more again: 20 to 29 and 35 to 39 go, not the five young ones in the places 30 to 34 had
        World o( 30, 30, 50 );
        o.turn( NOWHERE );
        auto left = [ & ]( int from, int to ) {  // how many of the grains numbered from..to-1 are there
            int n = 0;
            for ( int y = 0; y < 30; y++ )
                for ( int x = 0; x < 30; x++ )
                    n += o.at( x, y ) == SAND && o.aux[ o.cell( x, y ) ] >= from && o.aux[ o.cell( x, y ) ] < to;
            return n;
        };
        for ( int n = 0; n < 60; n++ )
            o.put( n % 30, n / 30, SAND, n );
        bool oldest = left( 0, 10 ) == 0 && left( 10, 60 ) == 50;
        for ( int n = 30; n < 35; n++ )
            o.erase( n % 30, n / 30 );
        for ( int n = 60; n < 75; n++ )
            o.put( n % 30, n / 30, SAND, n );
        oldest = oldest && left( 10, 20 ) == 0 && left( 20, 30 ) == 10 && left( 35, 75 ) == 40 && o.bright( ) == 50;
        for ( int n = 75; n < 90; n++ )
            o.put( n % 30, n / 30, SAND, n );
        oldest = oldest && left( 0, 40 ) == 0 && left( 40, 90 ) == 50 && o.bright( ) == 50;
        snprintf( line, sizeof line, "never more bright cells than the cap (100 of 600 grains poured: %d at the most); with the table full of lava, twenty flames lit: %d of the lava is rock; and it is the oldest that go, each time: of 90 grains put into a table of 50, five of them taken out on the way, the last 50 are there (%d)", most, v.count( ROCK ), left( 40, 90 ) );
        check( capped && v.bright( ) == 50 && v.count( ROCK ) == 20 && v.count( LAVA ) == 30 && v.count( FIRE ) == 20 && oldest, line );
        // the worst picture there can be, made: the world full of one dim thing, CAP of the brightest sand in it, every source, the clearing line across.
        // Made with each dim thing in turn, the more things too (it was with water alone, taken for the brightest: glass is brighter): the worst of them all, and the worst of the more things
        static Screen s;
        int yellow = 0;
        for ( int h = 0; h < HUES; h++ )
            yellow = light( RAINBOW.c[ h ] ) > light( RAINBOW.c[ yellow ] ) ? h : yellow;
        int made = 0, madeMore = 0, of = SAND, ofMore = SAND, sands = 0, sources = 0;
        for ( int k = SAND; k < KINDS; k++ ) {
            if ( BRIGHT[ k ] )
                continue;
            World full( SW, SH, CAP, WALLS );
            full.turn( NOWHERE );
            for ( int n = 0; n < CAP + 50; n++ )
                full.put( COL_W + n % ( SW - 2 * COL_W ), 40 + n / ( SW - 2 * COL_W ), SAND, yellow );
            for ( int y = 0; y < SH; y++ )
                for ( int x = 0; x < SW; x++ )
                    full.put( x, y, uint8_t( k ) );
            std::vector<Source> every;
            for ( int n = 0; n < SOURCES_MOST; n++ )
                plantSource( every, full, 20 + n * 9, 30, SAND, 2 );
            s.world( full, every, 0, MID, 2, yellow, 80 );
            sands = full.bright( ), sources = int( every.size( ) );
            if ( s.light( ) > made )
                made = s.light( ), of = k;
            if ( k > EMBER && s.light( ) > madeMore )
                madeMore = s.light( ), ofMore = k;
        }
        int palette = 0;
        World none( SW, SH, CAP, WALLS );
        for ( int pour = 0; pour < POURS; pour++ )  // column and bar alone, with every choice there is, and either page up
            for ( int brush = 0; brush < BRUSHES; brush++ )
                for ( int page = 0; page < PAGES; page++ ) {
                    s.world( none, { }, pour, brush, SPEEDS - 1, yellow, -1, I_SPEED, -1, page );  // (with the longest name there is showing)
                    palette = s.light( ) > palette ? s.light( ) : palette;
                }
        snprintf( line, sizeof line, "the worst picture: %d bright cells in a world full of the dim thing that makes the most light of all (%s), %d sources and the clearing line across is %d thousandths of a white screen's light; full of the worst of the more things (%s): %d; the sum says %d at the most; the rule is 250. Columns, bar and a name alone, either page: %d at the most (allowed for: %d)", sands, nameOf( uint8_t( of ) ), sources, made, nameOf( uint8_t( ofMore ) ), madeMore, worstLight( ), palette, PALETTE_MOST );
        check( sands == CAP && sources == SOURCES_MOST && made <= worstLight( ) && madeMore <= worstLight( ) && madeMore > 150 && worstLight( ) < WORST_MOST && made > 150 && palette > 3 && palette <= PALETTE_MOST, line );
    }
    printf( "sand, the touch and the picture:\n" );
    {
        World w( SW, SH, CAP, WALLS );
        w.turn( NOWHERE );
        int grains = pourAlong( w, 40, 60, 80, 60, SAND, REACH[ 1 ], GRAINS[ 1 ], 5 ), rock = pourAlong( w, 40, 100, 80, 100, ROCK, 1, 0 ), stream = pourAlong( w, 40, 120, 80, 120, WATER, 1, 0 );
        bool poured = grains > 0 && grains <= GRAINS[ 1 ] && w.count( SAND ) == grains && rock == 43 * 3 && w.at( 60, 100 ) == ROCK && w.at( 60, 99 ) == ROCK && stream > 30 && stream < rock;
        int into = pourAlong( w, 40, 120, 80, 120, PLANT, 1, 0 );  // a solid where the stream of water lies: in its place
        bool planted = into == 43 * 3 && w.count( WATER ) == 0 && w.count( PLANT ) == into && pourAlong( w, 40, 100, 80, 100, PLANT, 1, 0 ) == 0;  // (...but not where rock is)
        // the hand's brush draws over what is there: wood over the bar of rock, all of it; water over the plant, half of the brush's cells at a pour; none of it into the wall
        int wood = pourAlong( w, 40, 100, 80, 100, WOOD, 1, 0, 0, true ), again = pourAlong( w, 40, 100, 80, 100, WOOD, 1, 0, 0, true ), wet = pourAlong( w, 40, 120, 80, 120, WATER, 1, 0, 0, true );
        bool drawnOver = wood == 43 * 3 && again == 0 && w.count( ROCK ) == 0 && w.count( WOOD ) == wood && wet > 30 && wet < into && w.count( PLANT ) == into - wet && !w.over( 0, 80, SAND ) && w.over( 60, 100, SAND, 3 ) && w.at( 60, 100 ) == SAND;
        bool sourced = pours( SAND ) && pours( WATER ) && pours( OIL ) && pours( LAVA ) && pours( ACID ) && pours( POWDER ) && pours( GAS ) && pours( FIRE ) && pours( EMPTY ) && !pours( ROCK ) && !pours( ICE ) && !pours( PLANT ) && !pours( WOOD ) && !pours( GLASS ) && !pours( METAL ) && !pours( BATTERY ) && !pours( GATE ) && !pours( COOLER );
        check( drawnOver && sourced, "the hand's brush draws over what is under it (wood over rock, water over a plant, sand over wood; never the wall); a source can be of what pours, rises or burns and of the eraser, and of nothing that stays" );
        pourAlong( w, 40, 100, 80, 100, EMPTY, 1, 0 );
        int walled = w.put( 2, 80, SAND ) + w.put( 60, 3, SAND ) + w.set( 2, 2, ROCK ) + w.put( COL_W - 1, BAR_H, SAND ) + w.put( COL_W, BAR_H - 1, SAND ) + w.put( SW - 2, 80, SAND ) + w.put( SW - COL_W, BAR_H, SAND );
        snprintf( line, sizeof line, "a touch along a line: %d grains of sand (never more than the brush's %d), a bar of rock of %d cells, a stream of water of %d; a plant set where the water is takes its place; the eraser takes the rock away again; nothing goes into the columns or the bar", grains, GRAINS[ 1 ], rock, stream );
        check( poured && planted && w.count( ROCK ) == 0 && walled == 0 && w.put( COL_W, BAR_H, SAND ) && w.put( SW - COL_W - 1, BAR_H, SAND ), line );
        static Screen s;
        s.world( w, { }, 1, MID, 1, 0, -1 );
        Rect water = cellOf( 1 ), mid = cellOf( I_BRUSH + MID ), eraser = cellOf( I_ERASE );
        bool cells = s.px[ 60 * SW + 60 ] == ( w.at( 60, 60 ) == SAND ? RAINBOW.c[ 5 ] : 0u ) && s.px[ 100 * SW + 60 ] == 0;
        bool chosen = s.px[ water.y * SW + water.x ] == RING && s.px[ mid.y * SW + mid.x ] == RING && s.px[ cellOf( 0 ).y * SW ] == 0 && s.px[ cellOf( I_BRUSH + BIG ).x ] == 0 && s.px[ eraser.y * SW + eraser.x ] == 0;
        bool drop = s.px[ ( water.y + 1 + 5 ) * SW + water.x + 1 + 4 ] == colour( WATER, 0 ) && s.px[ ( water.y + 1 ) * SW + water.x + 1 ] == 0;  // (the drop's fifth row is full, its first row's first dot is not)
        s.world( w, { }, I_ERASE, SOURCE, 1, 0, 33 );
        bool line33 = s.px[ 33 * SW + COL_W ] == RAINBOW.c[ COL_W * HUES / SW ] && s.px[ 33 * SW + SW - COL_W - 1 ] == RAINBOW.c[ ( SW - COL_W - 1 ) * HUES / SW ] && s.px[ 33 * SW + 5 ] != RAINBOW.c[ 5 * HUES / SW ] && s.px[ 33 * SW + SW - 3 ] != RAINBOW.c[ ( SW - 3 ) * HUES / SW ];
        bool erasing = s.px[ eraser.y * SW + eraser.x ] == RING && s.px[ ( eraser.y + 2 ) * SW + eraser.x + 2 ] == INK && s.px[ ( eraser.y + 5 ) * SW + eraser.x + 5 ] == 0 && s.px[ cellOf( I_BRUSH + SOURCE ).x ] == RING && s.px[ water.y * SW ] == 0;
        int drawn = 0;  // every thing and every machine has a drawing of its own colour in its cell, with its page up
        for ( int n = 0; n < POURS; n++ ) {
            if ( n == I_ERASE )
                continue;
            s.world( w, { }, I_ERASE, SOURCE, 1, 0, 33, -1, -1, pageOf( n, 0 ) );
            Rect c = cellOf( n );
            bool any = false;
            for ( int y = c.y + 1; y < c.y + 10; y++ )
                for ( int x = c.x + 1; x < c.x + 10; x++ )
                    any |= s.px[ y * SW + x ] != 0 && s.px[ y * SW + x ] != RING;
            drawn += any;
        }
        check( cells && chosen && drop && line33 && erasing && drawn == POURS - 1, "the picture: each cell in its colour; down the left the things (a page of them), down the right the machines and the eraser (an empty frame), each an icon in its own colours, a white frame round the one chosen and round the brush chosen in the bar; the clearing line in the rainbow's colours, not over the columns" );
        bool column = iconAt( 5, 20 ) == 0 && iconAt( 5, 39 ) == 2 && iconAt( 5, 159 ) == ROWS - 1 && iconAt( COL_W + REACH_IN - 1, 30 ) == 1 && iconAt( COL_W + REACH_IN, 30 ) == -1;
        bool other = iconAt( SW - 3, 20 ) == ROWS && iconAt( SW - COL_W - REACH_IN, 159 ) == I_ERASE && I_ERASE == 2 * ROWS - 1 && iconAt( SW - COL_W - REACH_IN - 1, 100 ) == -1 && POUR[ ROWS ] == METAL && POUR[ I_ERASE ] == EMPTY;
        // (the bar's cells were 17 columns and are 15, "more" between the speed and the shake: the big brush was at column 60 and is at 50, the speed at 90 and is at 80)
        bool bar = iconAt( 20, 5 ) == I_BRUSH + SMALL && iconAt( 50, BAR_H + REACH_IN - 1 ) == I_BRUSH + BIG && iconAt( 60, BAR_H + REACH_IN ) == -1 && iconAt( 70, 3 ) == I_BRUSH + SOURCE && iconAt( 80, 3 ) == I_SPEED && iconAt( 95, 3 ) == I_MORE && iconAt( 105, 3 ) == I_SHAKE && iconAt( 120, 3 ) == I_CLEAR && iconAt( SW - 1, 0 ) == I_CLEAR;
        int heads[ SPEEDS ];
        for ( int speed = 0; speed < SPEEDS; speed++ ) {  // the speed's arrowheads, counted by their dots: five each
            s.world( w, { }, 0, MID, speed, 0, -1 );
            Rect c = cellOf( I_SPEED );
            heads[ speed ] = 0;
            for ( int y = c.y; y < c.y + c.h; y++ )
                for ( int x = c.x; x < c.x + c.w; x++ )
                    heads[ speed ] += s.px[ y * SW + x ] == INK;
        }
        // the name of the icon the pointer is on: beside a column's icon toward the middle, under the bar's, never over a column; none with the pointer in the world
        auto lit = [ & ]( int x0, int y0, int x1, int y1 ) {
            int n = 0;
            for ( int y = y0; y < y1; y++ )
                for ( int x = x0; x < x1; x++ )
                    n += s.px[ y * SW + x ] == RING;
            return n;
        };
        World bare( SW, SH, CAP, WALLS );
        s.world( bare, { }, 0, MID, 1, 0, -1, -1 );
        int none = lit( COL_W, BAR_H, SW - COL_W, SH );
        s.world( bare, { }, 0, MID, 1, 0, -1, 9 );
        int plant = lit( COL_W + 4, cellOf( 9 ).y, COL_W + 4 + Screen::wide( "plant", 2 ), cellOf( 9 ).y + 12 ), elsewhere = lit( COL_W, BAR_H, SW - COL_W, SH ) - plant;
        s.world( bare, { }, 0, MID, 1, 0, -1, 22 );
        int pump = lit( SW - COL_W - 4 - Screen::wide( "pump", 2 ), cellOf( 22 ).y, SW - COL_W - 4, cellOf( 22 ).y + 12 ), beside = lit( COL_W, BAR_H, SW - COL_W, SH ) - pump;
        s.world( bare, { }, 0, MID, 2, 0, -1, I_CLEAR );
        int clear = lit( SW - COL_W - 4 - Screen::wide( "clear", 2 ), BAR_H + 2, SW - COL_W - 2, BAR_H + 18 );
        s.world( bare, { }, 0, MID, 2, 0, -1, ROWS - 1 );
        int last = lit( COL_W, SH - 16, SW - COL_W, SH );  // (the lowest icon's name is still on the screen)
        s.world( bare, { }, 0, MID, 2, 0, -1, I_SPEED );
        int speed = lit( COL_W, BAR_H + 2, SW - COL_W, BAR_H + 18 );
        bool names = none == 0 && plant > 40 && elsewhere == 0 && pump > 30 && beside == 0 && clear > 40 && last > 40 && speed > 80 && Screen::wide( "speed: gush", 2 ) < SW - 2 * COL_W - 8 && !strcmp( NAME[ I_BRUSH + SOURCE ], "source" ) && !strcmp( NAME[ I_ERASE ], "erase" ) && !strcmp( NAME[ 22 ], "pump" ) && POUR[ 22 ] == PUMP;
        check( names, "the icon under the pointer has its name beside it: a column's toward the middle of the screen, the bar's under it, none of it over a column; with the pointer in the world there is none" );
        snprintf( line, sizeof line, "the icons take a touch: thirteen down each column of %d rows each, eight along the bar of %d columns each, %d pixels into the world still theirs and no further; the speed shows as one, two or three arrowheads (%d, %d, %d dots)", COL_CELL, BAR_CELL, REACH_IN, heads[ 0 ], heads[ 1 ], heads[ 2 ] );
        check( column && other && bar && COL_CELL == 11 && BAR_CELL == 15 && ICONS == 42 && POURS == 34 && heads[ 0 ] == 5 && heads[ 1 ] == 10 && heads[ 2 ] == 15, line );
    }
    printf( "sand, the sources:\n" );
    {
        // a source of water at each speed, alone in a world of its own for four seconds: a drip, a trickle, a gush
        int poured[ SPEEDS ];
        for ( int speed = 0; speed < SPEEDS; speed++ ) {
            World w( SW, SH, CAP, WALLS );
            std::vector<Source> one;
            plantSource( one, w, 70, 40, WATER, speed );
            poured[ speed ] = 0;
            for ( unsigned n = 0; n < 120; n++ )
                poured[ speed ] += runSources( w, one, n, 0 ), w.step( );
        }
        World w( SW, SH, CAP, WALLS );
        std::vector<Source> src;
        bool planted = plantSource( src, w, 70, 40, WATER, 1 ) && !plantSource( src, w, 5, 80, WATER, 1 ) && !plantSource( src, w, 70, 5, WATER, 1 ) && src.size( ) == 1;  // (none in the column, none in the bar)
        for ( unsigned n = 0; n < 900; n++ )
            runSources( w, src, n, 0 ), w.step( );
        int pool = w.count( WATER );
        plantSource( src, w, 70, SH - 2, EMPTY, 2 );  // a drain on the floor under it: the pool runs out, and what still comes goes down it
        for ( unsigned n = 0; n < 2400; n++ )
            runSources( w, src, n, 0 ), w.step( );
        int drained = w.count( WATER );
        static Screen s;
        s.world( w, src, 0, SOURCE, 1, 0, -1 );
        bool shown = s.px[ 40 * SW + 70 ] == RING && s.px[ 40 * SW + 69 ] == colour( WATER, 0 ) && s.px[ 39 * SW + 70 ] == colour( WATER, 0 ) && s.px[ ( SH - 2 ) * SW + 70 ] == 0 && s.px[ ( SH - 2 ) * SW + 71 ] == INK;
        plantSource( src, w, 71, 41, OIL, 0 );  // one planted on another: in its place
        bool replaced = src.size( ) == 2 && src.back( ).what == OIL && src.back( ).x == 71;
        dropSources( src, 73, 43, 2 );  // the eraser's brush over it: gone
        bool erased = src.size( ) == 1 && src[ 0 ].what == EMPTY;
        for ( int n = 0; n < SOURCES_MOST + 3; n++ )
            plantSource( src, w, 20 + n * 7, 60, SAND, 1 );
        bool most = int( src.size( ) ) == SOURCES_MOST && src[ 0 ].x == 20 + 3 * 7 && src.back( ).x == 20 + ( SOURCES_MOST + 2 ) * 7;  // (the drain and the first three have gone)
        snprintf( line, sizeof line, "a source of water: %d, %d and %d cells in 4 s at its three speeds; a pool of %d in 30 s, and with a drain on the floor %d left (the puddle that has nowhere to run); a cross each; planted on another it replaces it, the eraser takes one away, never over %d", poured[ 0 ], poured[ 1 ], poured[ 2 ], pool, drained, SOURCES_MOST );
        check( poured[ 0 ] > 5 && poured[ 1 ] > 3 * poured[ 0 ] && poured[ 2 ] > 3 * poured[ 1 ] && planted && pool > 300 && drained < pool / 2 && shown && replaced && erased && most, line );
    }
    printf( "sand, the drum:\n" );
    {  // the drum's mark: an icon a click, round at both ends; shown for half a second; drawn as the icon's name and a yellow ring
        Drum d;
        d.at = 3;
        d.turn( 1, 10.0 ), d.turn( 1, 10.0 );
        bool goes = d.at == 5 && d.lit( 10.4 ) && !d.lit( 10.6 );
        d.push( 20.0 );  // (the push: it shows again where it stands)
        bool again = d.at == 5 && d.lit( 20.3 ) && !d.lit( 20.6 );
        d.at = 0, d.turn( -1, 30.0 );
        bool round_ = d.at == I_SHAKE && I_CLEAR == ICONS - 1;  // (the bin is the last icon, and the mark goes past it either way: the drum's push never clears)
        d.turn( 1, 30.0 );
        round_ = round_ && d.at == 0;
        World w( SW, SH, CAP, WALLS );
        std::vector<Source> none;
        static Screen s;
        s.world( w, none, 0, MID, 1, 0, -1, -1, 5 );
        Rect c = cellOf( 5 ), other = cellOf( 6 );
        int letters = 0;
        for ( int y = c.y - 2; y < c.y + 14; y++ )
            for ( int x = COL_W + 2; x < COL_W + 60; x++ )
                letters += s.px[ y * SW + x ] == RING;
        bool drawn = s.px[ c.y * SW + c.x ] == MARKED && s.px[ ( c.y + c.h - 1 ) * SW + c.x + c.w - 1 ] == MARKED && s.px[ other.y * SW + other.x + 1 ] != MARKED && letters > 20;
        s.world( w, none, 0, MID, 1, 0, -1 );
        bool gone = s.px[ c.y * SW + c.x ] != MARKED;
        snprintf( line, sizeof line, "the drum's mark: two clicks on from icon 3 is icon 5, shown at 0.4 s and not at 0.6, shown again by the push; back from the first icon is the last but the bin of the %d, which it never stands on; in the picture it is a yellow ring round the icon and the icon's name beside it, and with no mark neither", ICONS );
        check( goes && again && round_ && drawn && gone, line );
    }
    printf( "sand, the pages:\n" );
    {  // the left column's two pages (screen.h: THE PAGES): every icon is found by a touch on its cell with its page up and by the drum, the bin still passed over; the page follows the mark; "more" shows what is chosen
        int found = 0, wrong = 0;
        for ( int n = 0; n < ICONS; n++ ) {
            Rect c = cellOf( n );
            for ( int page = 0; page < PAGES; page++ ) {
                bool there = iconAt( c.x + c.w / 2, c.y + c.h / 2, page ) == n;
                ( pageOf( n, page ) == page ? found : wrong ) += there;
            }
        }
        bool touched = found == ROWS + MORE + PAGES * ( ICONS - ROWS - MORE ) && wrong == 0;  // (the left column's icons on one page each, the rest on both; none answers on a page it is not on)
        bool cells = iconAt( 5, 20, 1 ) == 2 * ROWS && POUR[ 2 * ROWS ] == SEED && iconAt( 5, BAR_H + MORE * COL_CELL - 1, 1 ) == POURS - 1 && POUR[ POURS - 1 ] == ROCKET && iconAt( 5, BAR_H + MORE * COL_CELL, 1 ) == -1 && iconAt( 5, 159, 1 ) == -1
                     && iconAt( SW - 3, 20, 1 ) == ROWS && iconAt( SW - 3, 159, 1 ) == I_ERASE && iconAt( 95, 3, 1 ) == I_MORE && iconAt( 60, 80, 1 ) == -1 && pageOf( 0, 1 ) == 0 && pageOf( I_ERASE, 1 ) == 1 && pageOf( POURS - 1, 0 ) == 1 && pageOf( I_MORE, 0 ) == 0;
        int walked = 0, turned = 0;  // the drum: once round, either way, the page turned to the one the mark is on (as sand.cpp does): once going on (to the second page after the eraser), twice going back (to the second from the bar, to the first from the machines)
        for ( int way = 1; way >= -1; way -= 2 ) {
            Drum d;
            int page = 0, visits[ ICONS ] = { }, there = 0;
            for ( int n = 0; n < ICONS - 1; n++ ) {
                int was = page;
                page = pageOf( d.at, page ), turned += page != was, visits[ d.at ]++;
                Rect c = cellOf( d.at );
                there += iconAt( c.x + c.w / 2, c.y + c.h / 2, page ) == d.at;
                d.turn( way, 0 );
            }
            bool each = d.at == 0 && there == ICONS - 1;
            for ( int n = 0; n < ICONS; n++ )
                each = each && visits[ n ] == ( n != I_CLEAR );
            walked += each;
        }
        static Screen s;
        World w( SW, SH, CAP, WALLS );
        const int nitro = 2 * ROWS + 3;
        Rect c = cellOf( nitro ), m = cellOf( I_MORE );
        auto inked = [ & ]( const Rect& r, uint32_t ink ) {
            int n = 0;
            for ( int y = r.y; y < r.y + r.h; y++ )
                for ( int x = r.x; x < r.x + r.w; x++ )
                    n += s.px[ y * SW + x ] == ink;
            return n;
        };
        Rect beside = { COL_W, BAR_H, 60, SH - BAR_H };  // where a left icon's name is
        const int dots = ( m.y + m.h - 2 ) * SW + m.x + m.w / 2;
        s.world( w, { }, nitro, MID, 1, 0, -1, nitro, -1, 1 );  // the second page up, nitro chosen and the pointer on it
        bool second = inked( c, colour( NITRO, 0 ) ) > 20 && s.px[ c.y * SW + c.x ] == RING && inked( m, colour( NITRO, 0 ) ) > 20 && s.px[ dots - 1 ] == INK && s.px[ dots + 1 ] == RING && inked( beside, RING ) > 40 && inked( cellOf( 2 * ROWS ), colour( SEED, 0 ) ) > 5
                      && inked( cellOf( ROWS ), colour( METAL, 0 ) ) > 5 && inked( { 0, BAR_H + MORE * COL_CELL, COL_W, SH - BAR_H - MORE * COL_CELL }, 0 ) == COL_W * ( SH - BAR_H - MORE * COL_CELL );
        s.world( w, { }, nitro, MID, 1, 0, -1, nitro, nitro, 0 );  // the first page up, nitro still chosen: its icon is not there, nor a name or a mark for it, but "more" still shows it
        bool first = inked( c, colour( NITRO, 0 ) ) == 0 && s.px[ c.y * SW + c.x ] == 0 && inked( m, colour( NITRO, 0 ) ) > 20 && s.px[ dots - 1 ] == RING && s.px[ dots + 1 ] == INK && inked( beside, RING ) == 0 && inked( { 0, BAR_H, COL_W, SH - BAR_H }, MARKED ) == 0
                     && inked( cellOf( 3 ), colour( LAVA, 0 ) ) > 5 && inked( cellOf( ROWS ), colour( METAL, 0 ) ) > 5 && !strcmp( NAME[ nitro ], "nitro" ) && POUR[ nitro ] == NITRO && !strcmp( NAME[ I_MORE ], "more" );
        s.world( w, { }, nitro, MID, 1, 0, -1, I_MORE, 2 * ROWS, 1 );  // the pointer on "more", the drum's mark on the seed
        bool named = inked( { COL_W, BAR_H + 2, SW - 2 * COL_W, 16 }, RING ) > 40 && s.px[ cellOf( 2 * ROWS ).y * SW ] == MARKED;
        int own = 0;  // each of the more things has a drawing in its own colour
        for ( int n = 2 * ROWS; n < POURS; n++ )
            own += inked( cellOf( n ), colour( POUR[ n ], 0 ) ) > 8 && strlen( NAME[ n ] ) > 2 && Screen::wide( NAME[ n ], 2 ) < SW - 2 * COL_W - 8;
        snprintf( line, sizeof line, "the pages: of the %d icons the %d of the left column are each on one of its %d pages and the rest on both, and a touch on an icon's cell with its page up finds it (%d of %d, and %d on a page it is not on); the second page's cells with no thing in them take no touch; the drum's mark goes once round all but the bin either way (%d of 2), the page turning to it %d times; \"more\" is drawn as what is chosen whichever page is up, with a dot a page",
                  ICONS, ROWS + MORE, PAGES, found, ROWS + MORE + PAGES * ( ICONS - ROWS - MORE ), wrong, walked, turned );
        check( touched && cells && walked == 2 && turned == 3 && second && first && named && own == MORE, line );
    }
    printf( "sand, the time:\n" );
    {  // a step with the world full of any one of the more things is no slower than STEP_MOST times one with it full of the slowest of the things there were: measured here, on this machine, in the same go.
        // That is the mean of 110 steps. ponytail: the one worst step is held to WORST_STEP_MOST times theirs, and to the frame, not to 1.3: it is nitro's, a shaken pool of it all landing in the same few steps,
        // 1.2 to 1.5 times the old things' worst from one run and one compiler to the next (0.21 ms against 0.16 on the Mac), which a rule of 1.3 would fail every third run. (Before become() stopped looking through the table
        // for the oldest, the worst step was gunpowder's, 4.6 ms here: against that, all of this is a twentieth.)
        double was[ 2 ] = { 0, 0 }, now[ 2 ] = { 0, 0 };
        int of[ 2 ][ 2 ] = { { SAND, SAND }, { SAND, SAND } };
        for ( int k = SAND; k < KINDS; k++ ) {
            double took[ 2 ];
            stepMs( uint8_t( k ), &took[ 0 ], &took[ 1 ] );
            for ( int n = 0; n < 2; n++ )
                if ( took[ n ] > ( k > EMBER ? now : was )[ n ] )
                    ( k > EMBER ? now : was )[ n ] = took[ n ], of[ k > EMBER ][ n ] = k;
        }
        snprintf( line, sizeof line, "a step with the world full of one thing (as it stands, lit, and half of it shaken): of the things there were the slowest is %s, %.3f ms a step; of the more things %s, %.3f: %.2f times that (allowed: %.1f). The worst single step: %s's, %.3f ms, and of the more things %s's, %.3f: %.2f times (allowed: %.0f), of a frame of %.0f ms",
                  nameOf( uint8_t( of[ 0 ][ 0 ] ) ), was[ 0 ], nameOf( uint8_t( of[ 1 ][ 0 ] ) ), now[ 0 ], now[ 0 ] / was[ 0 ], STEP_MOST, nameOf( uint8_t( of[ 0 ][ 1 ] ) ), was[ 1 ], nameOf( uint8_t( of[ 1 ][ 1 ] ) ), now[ 1 ], now[ 1 ] / was[ 1 ], WORST_STEP_MOST, FRAME_MS );
        check( now[ 0 ] <= STEP_MOST * was[ 0 ] && now[ 1 ] <= WORST_STEP_MOST * was[ 1 ] && now[ 1 ] < FRAME_MS && was[ 1 ] < FRAME_MS, line );
    }
    printf( failed ? "\n%d FAILED\n" : "\nsand: all of it passed.\n", failed );
    return failed != 0;
}
