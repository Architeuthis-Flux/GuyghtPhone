// The check of the circuit simulator: the sum against answers known beforehand (circuit.h, parts.h), the file
// read and written back, and the app's screens driven as a pointer drives them (screen.h): `make check`.
// No X: it builds wherever there is a compiler.   check_circuit [FOLDER]   also writes pictures of the screens there.
#include <stdio.h>
#include <time.h>

#include "screen.h"

using namespace cir;

static int failed;
static void check( bool ok, const char* what ) {
    printf( "  %s  %s\n", ok ? "ok  " : "FAIL", what );
    failed += !ok;
}
static const char* HEAD = "$ 1 0.000005 10.20027730826997 50 5 50 5e-11\n";
static bool run( Sim& s, int steps ) {
    for ( int n = 0; n < steps; n++ )
        if ( !s.step( ) )
            return false;
    return true;
}
static Elm* first( Sim& s, const char* type, int which = 0 ) {
    for ( Part& e : s.elms )
        if ( e->type == type && which-- == 0 )
            return e.get( );
    return nullptr;
}
static bool near( double a, double b, double rel = 1e-3 ) { return fabs( a - b ) <= rel * fmax( fabs( a ), fabs( b ) ) + 1e-12; }

int main( int argc, char** argv ) {
    char line[ 900 ];
    std::string shots = argc > 1 ? argv[ 1 ] : "";
    printf( "circuit, the sum:\n" );
    {  // a divider
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 10 0 0 0.5\nr 64 64 256 64 0 1000\nr 256 64 256 256 0 3000\nw 256 256 64 256 0\n" );
        bool ran = run( s, 3 );
        Elm* r2 = first( s, "r", 1 );
        s.wireCurrents( );
        Elm* w = first( s, "w" );
        snprintf( line, sizeof line, "10 V over 1k and 3k: %.4f V across the 3k, %.4f mA through it and %.4f mA back along the wire (%d nodes, a sum of %d)", r2->vd( ), r2->current * 1000, w->current * 1000, s.nodes, s.n );
        check( ran && near( r2->vd( ), 7.5 ) && near( r2->current, 0.0025 ) && near( w->current, 0.0025 ) && s.nodes == 3, line );
    }
    {  // a capacitor through a resistor: 63.2 % after one time constant
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 5 0 0 0.5\nr 64 64 256 64 0 1000\nc 256 64 256 256 0 0.000001 0\nw 256 256 64 256 0\n" );
        bool ran = run( s, 200 );
        double one = first( s, "c" )->vd( );
        ran = ran && run( s, 800 );
        double five = first( s, "c" )->vd( );
        snprintf( line, sizeof line, "1 uF through 1k from 5 V: %.4f V after 1 ms (5 (1 - 1/e) is 3.1606), %.4f V after 5", one, five );
        check( ran && near( one, 5 * ( 1 - exp( -1.0 ) ), 2e-3 ) && near( five, 5 * ( 1 - exp( -5.0 ) ), 2e-3 ), line );
    }
    {  // a coil and a capacitor: rings at 1 / (2 pi sqrt(LC)), and does not die
        Sim s;
        s.read( std::string( HEAD ) + "c 64 64 64 256 0 0.000001 5\nl 256 64 256 256 0 0.01 0\nw 64 64 256 64 0\nw 64 256 256 256 0\n" );
        Elm* c = first( s, "c" );
        double last = 5, firstDown = -1, lastDown = -1, peak = 0;
        int downs = 0;
        bool ran = true;
        for ( int n = 0; n < 40000 && ran; n++ ) {
            ran = s.step( );
            double v = c->vd( );
            if ( last > 0 && v <= 0 ) {
                double at = s.t - s.h * ( -v ) / ( last - v );
                firstDown = downs ? firstDown : at, lastDown = at, downs++;
            }
            if ( n > 30000 )
                peak = fmax( peak, fabs( v ) );
            last = v;
        }
        double f = ( downs - 1 ) / ( lastDown - firstDown ), want = 1 / ( 2 * PI * sqrt( 0.01 * 1e-6 ) );
        snprintf( line, sizeof line, "10 mH and 1 uF, charged to 5 V: rings at %.1f Hz (%.1f), and after 0.2 s still swings %.3f V", f, want, peak );
        check( ran && near( f, want, 5e-3 ) && peak > 4.9 && peak < 5.1, line );
    }
    {  // a coil's current rises as V/L t
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 5 0 0 0.5\nr 64 64 256 64 0 100\nl 256 64 256 256 0 1 0\nw 256 256 64 256 0\n" );
        bool ran = run( s, 2000 );
        double i = first( s, "l" )->current, want = 0.05 * ( 1 - exp( -0.01 * 100 / 1 ) );
        snprintf( line, sizeof line, "1 H through 100 ohm from 5 V: %.3f mA after 10 ms (%.3f)", i * 1000, want * 1000 );
        check( ran && near( i, want, 2e-3 ), line );
    }
    {  // a sine source: its peak and its period
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 1 100 5 0 0 0.5\nr 64 64 64 256 0 1000\n" );
        Elm* r = first( s, "r" );
        double most = 0, least = 0, last = 0, firstUp = -1, lastUp = -1;
        int ups = 0;
        bool ran = true;
        for ( int n = 0; n < 10000 && ran; n++ ) {
            ran = s.step( );
            double v = r->vd( );
            most = fmax( most, v ), least = fmin( least, v );
            if ( last < 0 && v >= 0 )
                firstUp = ups ? firstUp : s.t, lastUp = s.t, ups++;
            last = v;
        }
        snprintf( line, sizeof line, "a 100 Hz sine of 5 V into 1k: from %.3f to %.3f V, %.2f Hz", least, most, ( ups - 1 ) / ( lastUp - firstUp ) );
        check( ran && near( most, 5, 1e-3 ) && near( least, -5, 1e-3 ) && near( ( ups - 1 ) / ( lastUp - firstUp ), 100, 2e-3 ), line );
    }
    {  // a diode: the sum lands where the resistor's line meets the junction's curve
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 5 0 0 0.5\nr 64 64 256 64 0 1000\nd 256 64 256 256 2 default\nw 256 256 64 256 0\n" );
        bool ran = run( s, 5 );
        Elm* d = first( s, "d" );
        double v = d->vd( ), i = d->current, curve = 1.7143528192808883e-7 * ( exp( v / ( 2 * VT ) ) - 1 ), ohm = ( 5 - v ) / 1000;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 -5 0 0 0.5\nr 64 64 256 64 0 1000\nd 256 64 256 256 2 default\nw 256 256 64 256 0\n" );
        ran = ran && run( s, 5 );
        double back = first( s, "d" )->current;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 -12 0 0 0.5\nr 64 64 256 64 0 1000\nz 256 64 256 256 2 default-zener\nw 256 256 64 256 0\n" );
        ran = ran && run( s, 5 );
        double zener = first( s, "z" )->vd( );
        snprintf( line, sizeof line, "5 V, 1k and a diode: %.4f V and %.4f mA, on the junction's curve (%.4f mA) and the resistor's line (%.4f mA) at once; backwards %.2g A; a 5.6 V zener backwards from 12 V holds %.3f V", v, i * 1000, curve * 1000, ohm * 1000, back, zener );
        check( ran && near( i, curve, 1e-4 ) && near( i, ohm, 1e-4 ) && v > 0.45 && v < 0.6 && fabs( back ) < 1e-6 && zener < -5.5 && zener > -5.8, line );
    }
    {  // an NPN: collector current beta times the base's
        Sim s;
        s.read( std::string( HEAD ) + "R 64 64 64 32 0 0 40 5 0 0 0.5\nr 64 64 64 160 0 220000\nr 64 64 160 64 0 1000\nw 160 64 160 144 0\nt 64 160 160 160 0 1 0 0 100\ng 160 176 160 208 0\n" );
        bool ran = run( s, 10 );
        Transistor* t = static_cast<Transistor*>( first( s, "t" ) );
        snprintf( line, sizeof line, "an NPN, 220k to its base and 1k to its collector from 5 V: Ib %.2f uA, Ic %.3f mA (%.1f times), Vbe %.3f V, collector at %.3f V; what goes in comes out (%.2g A)", t->ib * 1e6, t->ic * 1000, t->ic / t->ib, t->volt[ 0 ] - t->volt[ 2 ], t->volt[ 1 ], t->ib + t->ic + t->ie );
        check( ran && near( t->ic / t->ib, 100, 1e-2 ) && t->volt[ 0 ] - t->volt[ 2 ] > 0.55 && t->volt[ 0 ] - t->volt[ 2 ] < 0.75 && near( t->volt[ 1 ], 5 - t->ic * 1000, 1e-3 ) && fabs( t->ib + t->ic + t->ie ) < 1e-9, line );
    }
    {  // a MOSFET in each of its regions
        Sim s;
        s.read( std::string( HEAD ) + "R 256 64 256 32 0 0 40 5 0 0 0.5\nr 256 64 256 144 0 100\nf 160 160 256 160 0 1.5 0.02\ng 256 176 256 208 0\nR 160 160 128 160 0 0 40 3 0 0 0.5\n" );
        bool ran = run( s, 30 );
        Mosfet* f = static_cast<Mosfet*>( first( s, "f" ) );
        double full = f->ids, drain = f->volt[ 2 ];
        static_cast<Rail*>( first( s, "R", 1 ) )->w.peak = 1;
        s.ready = false;
        ran = ran && run( s, 30 );
        double off = f->ids;
        snprintf( line, sizeof line, "an N-MOSFET (1.5 V, beta 0.02) with 3 V on its gate and 100 ohm to 5 V: %.3f mA (22.5), drain at %.3f V; with 1 V on its gate %.2g A", full * 1000, drain, off );
        check( ran && near( full, 0.0225, 1e-3 ) && near( drain, 2.75, 1e-3 ) && fabs( off ) < 1e-6, line );
    }
    {  // an op-amp: an inverting amplifier of 2, and its rail
        Sim s;
        const char* amp = "R 64 144 32 144 0 0 40 1 0 0 0.5\nr 64 144 160 144 0 1000\nw 160 144 160 80 0\nr 160 80 288 80 0 2000\nw 288 80 288 160 0\na 160 160 288 160 8 15 -15 1000000 0 0 100000\ng 160 176 160 208 0\n";
        s.read( std::string( HEAD ) + amp );
        bool ran = run( s, 20 );
        Elm* a = first( s, "a" );
        double out = a->volt[ 2 ], minus = a->volt[ 0 ];
        static_cast<Rail*>( first( s, "R" ) )->w.peak = 10;
        s.ready = false;
        ran = ran && run( s, 50 );
        snprintf( line, sizeof line, "1 V into an inverting amplifier of 2: %.4f V out, its minus input held at %.2g V; 10 V in: %.3f V, its rail", out, minus, a->volt[ 2 ] );
        check( ran && near( out, -2, 1e-3 ) && fabs( minus ) < 1e-3 && near( a->volt[ 2 ], -15, 1e-2 ), line );
    }
    {  // logic: a NAND, and two of them as a latch that remembers
        Sim s;
        s.read( std::string( HEAD ) + "L 64 64 32 64 0 1 false 5 0\nL 64 96 32 96 0 1 false 5 0\n151 64 80 192 80 0 2 0 5\nM 192 80 240 80 0 2.5\nw 64 64 64 64 0\n" );
        bool ran = run( s, 5 );
        Elm* g = first( s, "151" );
        double both = g->volt[ 2 ];
        first( s, "L" )->tap( ), s.ready = false;
        ran = ran && run( s, 5 );
        double one = g->volt[ 2 ];
        // set-reset latch: Q = NAND(S', Q'), Q' = NAND(R', Q)
        s.read( std::string( HEAD ) + "L 64 48 32 48 0 0 false 5 0\nL 64 240 32 240 0 1 false 5 0\n151 64 64 192 64 0 2 0 5\n151 64 224 192 224 0 2 5 5\nw 64 80 64 112 0\nw 64 112 192 176 0\nw 192 176 192 224 0\nw 64 208 64 176 0\nw 64 176 192 112 0\nw 192 112 192 64 0\n" );
        ran = ran && run( s, 20 );
        Elm* q = first( s, "151", 0 );
        Elm* qn = first( s, "151", 1 );
        double set = q->volt[ 2 ], setN = qn->volt[ 2 ];
        first( s, "L", 0 )->tap( ), s.ready = false;  // S' back high: it remembers
        ran = ran && run( s, 20 );
        double held = q->volt[ 2 ];
        first( s, "L", 1 )->tap( ), s.ready = false;  // R' low: reset
        ran = ran && run( s, 20 );
        double reset = q->volt[ 2 ];
        snprintf( line, sizeof line, "a NAND of two highs is %.0f V, of a high and a low %.0f V; two as a latch: set %.0f V (the other %.0f), let go and it holds %.0f V, reset %.0f V", both, one, set, setN, held, reset );
        check( ran && both == 0 && one == 5 && set == 5 && setN == 0 && held == 5 && reset == 0, line );
    }
    {  // a switch opened, a two-way switch thrown, a pot turned
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 6 0 0 0.5\ns 64 64 160 64 0 0 false\nr 160 64 160 256 0 1000\nw 160 256 64 256 0\n" );
        bool ran = run( s, 3 );
        double shut = first( s, "r" )->current;
        first( s, "s" )->tap( ), s.ready = false;
        ran = ran && run( s, 3 );
        double open = first( s, "r" )->current;
        s.read( std::string( HEAD ) + "R 64 64 32 64 0 0 40 6 0 0 0.5\nS 64 64 128 64 0 0 false 0\nr 128 48 256 48 0 1000\nr 128 80 256 80 0 2000\ng 256 48 288 48 0\ng 256 80 288 80 0\n" );
        ran = ran && run( s, 3 );
        double up = first( s, "r", 0 )->current, down = first( s, "r", 1 )->current;
        first( s, "S" )->tap( ), s.ready = false;
        ran = ran && run( s, 3 );
        double up2 = first( s, "r", 0 )->current, down2 = first( s, "r", 1 )->current;
        s.read( std::string( HEAD ) + "R 64 64 32 64 0 0 40 10 0 0 0.5\n174 64 64 128 96 0 1000 0.25 Resistance\ng 128 64 160 64 0\nO 96 96 96 128 0\n" );
        ran = ran && run( s, 3 );
        Pot* pot = static_cast<Pot*>( first( s, "174" ) );
        double wiper = pot->volt[ 2 ];
        snprintf( line, sizeof line, "a switch shut: %.1f mA, open: %.2g; a two-way switch: %.1f and %.1f mA, thrown %.1f and %.1f; a pot a quarter along from its 10 V end: %.2f V on the wiper at (%d, %d)", shut * 1000, open, up * 1000, down * 1000, up2 * 1000, down2 * 1000, wiper, pot->wiper.x, pot->wiper.y );
        check( ran && near( shut, 0.006 ) && fabs( open ) < 1e-6 && near( up, 0.006 ) && fabs( down ) < 1e-9 && fabs( up2 ) < 1e-9 && near( down2, 0.003 ) && near( wiper, 7.5 ) && pot->wiper.x == 96 && pot->wiper.y == 96, line );
    }
    {  // what cannot be solved is said, not crashed on; what floats is held
        Sim s;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 5 0 0 0.5\nw 64 64 256 64 0\nv 256 256 256 64 0 0 40 3 0 0 0.5\nw 256 256 64 256 0\n" );
        bool ran = run( s, 2 );
        std::string why = s.error;
        s.read( std::string( HEAD ) + "r 64 64 256 64 0 1000\nc 256 64 256 256 0 0.000001 0\n" );
        bool floats = run( s, 5 );
        s.read( std::string( HEAD ) + "999 64 64 256 64 0 1 2 three\nr 64 64 64 256 0 1000\n" );
        bool odd = run( s, 2 );
        snprintf( line, sizeof line, "two sources in a loop: \"%s\"; parts joined to nothing: run; a part not known: run round", why.c_str( ) );
        check( !ran && !why.empty( ) && floats && odd, line );
    }
    printf( "circuit, the chips and the rest:\n" );
    {  // the 555 as a square wave generator: 1.44 / ((R1 + 2 R2) C)
        Sim s;
        s.read( "$ 1 0.00005 10.20027730826997 50 5 50 5e-11\nR 224 64 224 48 0 0 40 5 0 0 0.5\nw 224 64 96 64 0\nr 96 64 96 128 0 10000\nw 96 128 160 128 0\nr 96 128 96 192 0 47000\nw 96 192 160 192 0\nw 96 192 96 224 0\nw 96 224 160 224 0\nc 96 224 96 272 0 0.000001 0 0.001\ng 96 272 96 288 0\n165 160 96 192 96 0 0\n" );
        Elm* chip = first( s, "165" );
        double last = 0, firstUp = -1, lastUp = -1, most = 0;
        int ups = 0;
        bool ran = true;
        for ( int n = 0; n < 20000 && ran; n++ ) {
            ran = s.step( );
            double v = chip->volt[ Timer::OUT ];
            most = fmax( most, v );
            if ( last < 2.5 && v >= 2.5 && s.t > 0.1 )
                firstUp = ups ? firstUp : s.t, lastUp = s.t, ups++;
            last = v;
        }
        double f = ( ups - 1 ) / ( lastUp - firstUp ), want = 1.44 / ( ( 10000 + 2 * 47000 ) * 1e-6 );
        snprintf( line, sizeof line, "a 555 with 10k, 47k and 1 uF: a square wave of %.2f Hz (1.44 / ((R1 + 2 R2) C) is %.2f), up to %.2f V; its pins at (%d, %d) dis, (%d, %d) Vin, (%d, %d) out", f, want, most, chip->post( Timer::DIS ).x, chip->post( Timer::DIS ).y, chip->post( Timer::VIN ).x, chip->post( Timer::VIN ).y, chip->post( Timer::OUT ).x, chip->post( Timer::OUT ).y );
        check( ran && near( f, want, 0.05 ) && near( most, 5, 1e-3 ) && chip->post( Timer::DIS ) == Pt{ 160, 128 } && chip->post( Timer::VIN ) == Pt{ 224, 64 } && chip->post( Timer::OUT ) == Pt{ 288, 160 }, line );
    }
    {  // a counter counts its clock's rising edges; a D flip-flop fed its own not-Q halves the clock
        Sim s;
        s.read( std::string( HEAD ) + "R 144 96 96 96 1 2 1000 2.5 2.5 0 0.5\nR 144 192 96 192 0 0 40 5 0 0 0.5\n164 144 96 176 96 0 4 0 0 0 0 true\n" );
        bool ran = run( s, 2100 );  // 10.5 ms of a 1 kHz clock: ten edges and a half
        Counter* c = static_cast<Counter*>( first( s, "164" ) );
        int count = 0;
        for ( int k = 0; k < 4; k++ )
            count = count * 2 + ( c->volt[ size_t( k + 2 ) ] > 2.5 );
        s.read( std::string( HEAD ) + "R 144 128 96 128 1 2 1000 2.5 2.5 0 0.5\n155 144 96 176 96 0 0\nw 240 160 240 208 0\nw 240 208 112 208 0\nw 112 208 112 96 0\nw 112 96 144 96 0\n" );
        Elm* ff = first( s, "155" );
        int turns = 0;
        double last = 0;
        for ( int n = 0; n < 4000 && ran; n++ ) {
            ran = s.step( );
            turns += ( ff->volt[ 1 ] > 2.5 ) != ( last > 2.5 ), last = ff->volt[ 1 ];
        }
        snprintf( line, sizeof line, "a 4-bit counter after ten and a half turns of its clock reads %d; a D flip-flop fed its own not-Q turns over %d times in 20 turns of the clock; its posts: D (%d, %d), clock (%d, %d), Q (%d, %d), not-Q (%d, %d)", count, turns, ff->post( 0 ).x, ff->post( 0 ).y, ff->post( 3 ).x, ff->post( 3 ).y, ff->post( 1 ).x, ff->post( 1 ).y, ff->post( 2 ).x, ff->post( 2 ).y );
        check( ran && ( count == 10 || count == 11 ) && turns >= 19 && turns <= 21 && ff->post( 0 ) == Pt{ 144, 96 } && ff->post( 3 ) == Pt{ 144, 128 } && ff->post( 1 ) == Pt{ 240, 96 } && ff->post( 2 ) == Pt{ 240, 160 }, line );
    }
    {  // a lamp warms, a spark gap strikes, a sweep climbs, two nodes of one name are one
        Sim s;
        s.read( "$ 1 0.0005 10.20027730826997 50 5 50 5e-11\nv 64 256 64 64 0 0 40 120 0 0 0.5\n181 64 64 256 64 0 300 100 120 0.4 0.4\nw 256 64 256 256 0\nw 256 256 64 256 0\n" );
        bool ran = run( s, 1 );
        Changing* lamp = static_cast<Changing*>( first( s, "181" ) );
        double cold = lamp->r;
        ran = ran && run( s, 6000 );
        double hot = lamp->r, power = lamp->vd( ) * lamp->current;
        s.read( std::string( HEAD ) + "v 64 256 64 64 0 0 40 2000 0 0 0.5\nr 64 64 160 64 0 1000\n187 160 64 160 256 0 1000 1000000000 1000 0.001\nw 160 256 64 256 0\n" );
        ran = ran && run( s, 5 );
        double spark = first( s, "187" )->current;
        s.read( std::string( HEAD ) + "170 64 64 64 16 2 20 4000 5 0.1\nr 64 64 64 160 0 1000\ng 64 160 64 192 0\n" );
        ran = ran && run( s, 10000 );
        double swept = static_cast<Signal*>( first( s, "170" ) )->freq;
        s.read( std::string( HEAD ) + "R 64 64 64 32 0 0 40 5 0 0 0.5\n207 64 64 112 64 4 bus\n207 256 64 208 64 4 bus\nr 256 64 256 160 0 1000\ng 256 160 256 192 0\n" );
        ran = ran && run( s, 3 );
        double through = first( s, "r" )->current;
        snprintf( line, sizeof line, "a 100 W, 120 V lamp: %.1f ohm cold, %.0f ohm and %.0f W after 3 s; a spark gap over its 1 kV: %.2f A; a sweep 50 ms on is at %.0f Hz of 20 to 4000 in 0.1 s; a resistor on a node named as the rail's is: %.1f mA", cold, hot, power, spark, swept, through * 1000 );
        check( ran && cold < 20 && hot > 100 && hot < 160 && power > 80 && power < 120 && near( spark, 1, 1e-2 ) && swept > 1800 && swept < 2200 && near( through, 0.005 ), line );
    }
    {  // a transformer: the second coil's voltage is the first's times the turns ratio
        Sim s;
        s.read( "$ 1 0.00002 10.20027730826997 50 5 50 5e-11\nv 64 208 64 112 0 1 40 10 0 0 0.5\nw 64 112 144 112 0\nw 64 208 144 208 0\nT 144 112 176 208 0 4 0.5 0 0 0.999\nw 176 112 256 112 0\nr 256 112 256 208 0 100\nw 256 208 176 208 0\n" );
        Elm* r = first( s, "r" );
        Elm* t = first( s, "T" );
        double most = 0;
        bool ran = true;
        for ( int n = 0; n < 20000 && ran; n++ ) {
            ran = s.step( );
            if ( n > 10000 )
                most = fmax( most, fabs( r->vd( ) ) );
        }
        snprintf( line, sizeof line, "10 V of 40 Hz into a transformer of 4 H and a ratio of a half, 100 ohm on its second coil: %.2f V there; its posts (%d, %d) (%d, %d) over (%d, %d) (%d, %d)", most, t->post( 0 ).x, t->post( 0 ).y, t->post( 1 ).x, t->post( 1 ).y, t->post( 2 ).x, t->post( 2 ).y, t->post( 3 ).x, t->post( 3 ).y );
        check( ran && most > 4.5 && most < 5.05 && t->post( 2 ) == Pt{ 144, 208 } && t->post( 3 ) == Pt{ 176, 208 }, line );
    }
    printf( "circuit, the file:\n" );
    {
        bool numbers = js( 0.000005 ) == "0.000005" && js( 5e-11 ) == "5e-11" && js( 10.20027730826997 ) == "10.20027730826997" && js( 100 ) == "100" && js( 1.5 ) == "1.5" && js( 1e-7 ) == "1e-7" && js( 1e21 ) == "1e+21" && js( -0.5 ) == "-0.5" && js( 0.1 + 0.2 ) == "0.30000000000000004" && js( 123456789012.0 ) == "123456789012" && js( 0 ) == "0";
        check( numbers, "numbers are written as a browser writes them: 0.000005, 5e-11, 0.30000000000000004, 1e+21" );
        const char* file =
            "$ 1 0.000005 10.20027730826997 50 5 43 5e-11\n"
            "r 176 80 384 80 0 10\n"
            "s 384 80 448 80 0 1 false\n"
            "w 176 80 176 352 0\n"
            "c 384 80 384 352 0 0.000015 2.1 0.001\n"
            "l 448 80 448 352 0 1 0.035\n"
            "v 176 352 176 80 0 0 40 5 0 0 0.5\n"
            "S 96 64 144 64 0 1 false 0 2\n"
            "x 40 30 80 34 4 24 hello\\sthere\n"
            "999 16 16 48 16 0 some thing 1.5\n"
            "o 4 64 0 4099 20 0.05 0 2 4 3\n"
            "38 1 F1 0 0.01 1.01 -1 Resistance\n";
        Sim s;
        int unknown = s.read( file );
        std::string out = s.text( );
        // parts first, then the kept lines: the same lines, in that order
        std::string want =
            "$ 1 0.000005 10.20027730826997 50 5 43 5e-11\n"
            "r 176 80 384 80 0 10\n"
            "s 384 80 448 80 0 1 false\n"
            "w 176 80 176 352 0\n"
            "c 384 80 384 352 0 0.000015 2.1 0.001\n"
            "l 448 80 448 352 0 1 0.035\n"
            "v 176 352 176 80 0 0 40 5 0 0 0.5\n"
            "S 96 64 144 64 0 1 false 0 2\n"
            "x 40 30 80 34 4 24 hello\\sthere\n"
            "999 16 16 48 16 0 some thing 1.5\n"
            "o 4 64 0 4099 20 0.05 0 2 4 3\n"
            "38 1 F1 0 0.01 1.01 -1 Resistance\n";
        Sim again;
        again.read( out );
        snprintf( line, sizeof line, "a file of twelve lines read and written back is the same file, the part not known (%d) and the lines that are not parts with it; read again and written again, the same again", unknown );
        check( out == want && unknown == 1 && again.text( ) == out && static_cast<Text*>( first( s, "x" ) )->words == "hello there", line );
        if ( out != want )
            printf( "%s", out.c_str( ) );
    }
    {  // his page's newer files: what it exported for a sheet of every kind of part, and for one with every value changed, read here
        std::string kinds, values;
        bool there = readFile( "his-page/every kind.xml", kinds ) && readFile( "his-page/every value.xml", values );
        Sim sheet;
        for ( int k = 0; k < KIND_COUNT; k++ ) {  // the sheet that was sent: every kind the app draws, as each comes
            const Kind& kind = KINDS[ k ];
            Pt a = { 64 + ( k % 6 ) * 176, 64 + ( k / 6 ) * 144 };
            sheet.elms.push_back( fresh( k, a, kind.dx || kind.dy ? Pt{ a.x + kind.dx, a.y + kind.dy } : Pt{ a.x + 96, a.y } ) );
        }
        std::vector<std::string> strange;
        Sim back;
        int unknown = back.read( legacy( kinds, strange ) ), same = 0;
        std::string differ;
        for ( size_t k = 0; k < sheet.elms.size( ) && k < back.elms.size( ); k++ ) {  // each part as sent and as it came back: its kind, its first end, its flags, and its words as far as both have them
            Words a( sheet.elms[ k ]->line( ) ), b( back.elms[ k ]->line( ) );
            bool ok = a.w[ 0 ] == b.w[ 0 ] && a.w[ 1 ] == b.w[ 1 ] && a.w[ 2 ] == b.w[ 2 ] && a.w[ 5 ] == b.w[ 5 ];
            bool gate = dynamic_cast<Gate*>( sheet.elms[ k ].get( ) ) != nullptr;
            for ( size_t n = 6; ok && n < a.w.size( ) && n < b.w.size( ); n++ )
                ok = a.w[ n ] == b.w[ n ] || near( atof( a.w[ n ].c_str( ) ), atof( b.w[ n ].c_str( ) ), 1e-9 ) || ( gate && n == 7 );  // (a gate's output: it had run there, and a NAND of two lows is high)
            same += ok;
            if ( !ok )
                differ += " " + a.w[ 0 ];
        }
        Sim v;
        strange.clear( );
        int odd = v.read( legacy( values, strange ) );
        Voltage* src = static_cast<Voltage*>( first( v, "v" ) );
        Mosfet* fet = static_cast<Mosfet*>( first( v, "f" ) );
        Gate* gate = static_cast<Gate*>( first( v, "150" ) );
        Counter* ctr = static_cast<Counter*>( first( v, "164" ) );
        Text* text = static_cast<Text*>( first( v, "x" ) );
        Switch* sw = static_cast<Switch*>( first( v, "s" ) );
        LogicInput* in = static_cast<LogicInput*>( first( v, "L" ) );
        bool told = src && fet && gate && ctr && text && sw && in && src->w.form == W_SQUARE && near( src->w.freq, 123 ) && near( src->w.peak, 4 ) && near( src->w.bias, 1.5 ) && near( src->w.phase, 0.7 ) && near( src->w.duty, 0.3 ) && fet->vt == 3 &&
                    fet->beta == 0.1 && fet->pnp == -1 && gate->inputs == 3 && gate->high == 3.3 && ctr->bits == 3 && !ctr->lowResets && ctr->pins[ 2 ].value && !ctr->pins[ 3 ].value && ctr->pins[ 4 ].value && text->words == "two words" &&
                    sw->momentary && in->position == 1 && in->hi == 3.3 && in->lo == 0.5 && extraDiodes( ).count( "mydiode" ) && near( extraDiodes( )[ "mydiode" ].emission, 1.5 ) && v.scopes.size( ) == 2 && v.scopes[ 0 ].showV &&
                    v.scopes[ 0 ].showI && v.scopes[ 1 ].showV && !v.scopes[ 1 ].showI && v.scopes[ 1 ].elm == v.elms[ 6 ].get( ) && v.kept.size( ) == 1 && v.kept[ 0 ] == "38 24 0 1000 5000 Volume";
        char xmlMade[] = "/tmp/circuit-check-XXXXXX";
        Circuit app( mkdtemp( xmlMade ) ? xmlMade : "/tmp/circuit-check", "examples" );
        app.load( "<cir f=\"1\"><r x=\"64 64 160 64\" f=\"0\" r=\"220\"/><Relay x=\"160 64 256 64\" f=\"0\" po=\"1\"/></cir>" );
        bool kept = app.sim.elms.size( ) == 2 && app.unknown == 1 && app.sim.elms[ 1 ]->info( ) == "Relay: not here yet" && app.sim.text( ).find( "\n? 160 64 256 64 0 Relay\n" ) != std::string::npos;
        // a part not known AHEAD of the one a scope and a slider are on: they name parts by their place, and still mean the resistor; a scope on the relay itself goes
        app.load( "<cir f=\"1\"><Relay x=\"160 64 256 64\" f=\"0\"/><r x=\"64 64 160 64\" f=\"0\" r=\"220\"/><o en=\"1\" sp=\"64\" f=\"x3\" p=\"0\"><p v=\"0\" sc=\"5\"/><p v=\"3\" sc=\"1\"/></o>"
                  "<o en=\"0\" sp=\"64\" f=\"x2\" p=\"1\"><p v=\"0\" sc=\"5\"/></o><adj e=\"1\" ei=\"0\" en=\"\" mn=\"100\" mx=\"1000\" st=\"R\"/></cir>" );
        kept = kept && app.sim.elms.size( ) == 2 && app.sim.elms[ 0 ]->type == "r" && app.sim.scopes.size( ) == 1 && app.sim.scopes[ 0 ].elm == app.sim.elms[ 0 ].get( ) && app.sim.kept.size( ) == 1 && app.sim.kept[ 0 ] == "38 0 0 100 1000 R";
        snprintf( line, sizeof line, "what his page exported (XML) for the sheet of all %d kinds, read here: %zu parts, %d as they were sent%s%s, %d not known; for the sheet of changed values: the source's wave, a MOSFET's threshold and beta from its model, a gate of three inputs, a counter's bits, a text of two words, a diode's model, two scopes and a slider's line, as sent (%d not known); a kind not here (a relay) is shown, told by name and written as a line his reader passes over, and a scope and a slider that come after it are still on their own part", KIND_COUNT, back.elms.size( ), same, differ.empty( ) ? "" : "; not:", differ.c_str( ), unknown, odd );
        check( there && int( back.elms.size( ) ) == KIND_COUNT && same == KIND_COUNT && unknown == 0 && told && odd == 0 && kept, line );
    }
    {  // how long a step takes
        Sim s;
        s.read( std::string( HEAD ) + "R 64 64 64 32 0 0 40 5 0 0 0.5\nr 64 64 64 160 0 220000\nr 64 64 160 64 0 1000\nw 160 64 160 144 0\nt 64 160 160 160 0 1 0 0 100\ng 160 176 160 208 0\nc 64 160 0 160 0 0.000001 0\nR 0 160 -32 160 0 1 1000 0.01 0 0 0.5\n" );
        timespec t0, t1;
        clock_gettime( CLOCK_MONOTONIC, &t0 );
        bool ran = run( s, 20000 );
        clock_gettime( CLOCK_MONOTONIC, &t1 );
        double us = ( ( t1.tv_sec - t0.tv_sec ) + ( t1.tv_nsec - t0.tv_nsec ) * 1e-9 ) * 1e6 / 20000;
        snprintf( line, sizeof line, "a one-transistor amplifier (a sum of %d that is solved again and again): %.1f microseconds a step here", s.n, us );
        check( ran, line );
    }
    {  // the solver itself: a sum that needs its rows swapped, against the answer put in
        Sim s;
        s.n = 12, s.nodes = 13;
        s.A.assign( 144, 0 ), s.b.assign( 12, 0 );
        std::vector<double> want( 12 ), keep;
        for ( int r = 0; r < 12; r++ ) {
            want[ size_t( r ) ] = s.random( ) * 10 - 5;
            for ( int c = 0; c < 12; c++ )
                s.A[ size_t( r * 12 + c ) ] = ( r + c ) % 3 == 0 || c == ( r + 5 ) % 12 ? s.random( ) * 4 - 2 : 0;  // (zeros down the middle: rows must be swapped)
        }
        keep = s.A;
        for ( int r = 0; r < 12; r++ )
            for ( int c = 0; c < 12; c++ )
                s.b[ size_t( r ) ] += keep[ size_t( r * 12 + c ) ] * want[ size_t( c ) ];
        bool ok = s.factor( );
        s.solve( );
        double worst = 0;
        int swaps = 0;
        for ( int r = 0; r < 12; r++ )
            worst = fmax( worst, fabs( s.x[ size_t( r ) ] - want[ size_t( r ) ] ) ), swaps += s.perm[ size_t( r ) ] != r;
        snprintf( line, sizeof line, "twelve unknowns in a sum with zeros down its middle (%d rows swapped): solved to %.1g of the answers put in", swaps, worst );
        check( ok && worst < 1e-9 && swaps >= 3, line );
    }

    printf( "circuit, the app:\n" );
    char made[] = "/tmp/circuit-check-XXXXXX";
    std::string folder = mkdtemp( made ) ? made : "/tmp/circuit-check";
    static Picture p;
    double now = 100;
    auto run = [ & ]( Circuit& a, double seconds ) {
        for ( int n = 0; n < seconds * 30; n++ )
            a.tick( now += 1 / 30.0 );
    };
    auto tap = [ & ]( Circuit& a, int x, int y ) { a.move( x, y ), a.press( x, y ), a.release( x, y ); };
    auto tapIn = [ & ]( Circuit& a, const Rect& r ) { tap( a, r.x + r.w / 2, r.y + r.h / 2 ); };
    auto tapRow = [ & ]( Circuit& a, const char* word ) {  // the row of the list that begins so, tapped (paged to if need be) -> whether it was there
        for ( int page = 0; page < 12; page++ ) {
            int more = -1;
            for ( int place = 0; place < a.list.fit( ); place++ ) {
                int w = a.list.what( place );
                if ( w >= 0 && a.list.rows[ size_t( w ) ].word.compare( 0, strlen( word ), word ) == 0 )
                    return tap( a, 40, a.list.area.y + ( place + 1 ) * ROW_H + 5 ), true;
                if ( w == -2 )
                    more = place;
            }
            if ( more < 0 )
                break;
            tap( a, 40, a.list.area.y + ( more + 1 ) * ROW_H + 5 );  // "v more": the next page (the drum no longer pages: it moves the list's mark)
        }
        return false;
    };
    auto shot = [ & ]( Circuit& a, const char* name ) {
        a.dirty = true, a.draw( p );
        if ( !shots.empty( ) )
            p.save( ( shots + "/" + name + ".png" ).c_str( ) );
        return p.light( );
    };
    auto at = [ & ]( Circuit& a, int cx, int cy, int& sx, int& sy ) { sx = a.view.X( cx ), sy = a.view.Y( cy ); };
    int worstLight = 0;
    {  // it starts with a circuit, running; what the pointer is on is named
        Circuit a( folder, "examples" );
        run( a, 1 );
        size_t first_ = a.sim.elms.size( ), scopes_ = a.sim.scopes.size( );
        double rate = a.stepsRate;
        shot( a, "circuit-start" );
        std::string ohm;
        readFile( "examples/01 Basics/01 Ohm's law.txt", ohm );
        a.load( ohm );
        run( a, 1 );
        int light = shot( a, "circuit-main" );
        Rect cell = a.column( ).cell( 3 );
        a.move( cell.x + 5, cell.y + 5 );
        shot( a, "circuit-name" );
        bool named = false, boxed = false;  // its name on the bottom line, and no box beside it over the circuit
        for ( int y = SH - INFO_H; y < SH; y++ )
            for ( int x = COL_W + 2; x < 90; x++ )
                named = named || p.at( x, y ) == RING;
        for ( int y = cell.y - 2; y < cell.y + 14 && y < SH - INFO_H; y++ )
            for ( int x = COL_W + 4; x < 90; x++ )
                boxed = boxed || p.at( x, y ) == FAINT;
        named = named && !boxed && a.tool != a.toolAt( 3 );
        a.press( cell.x + 5, cell.y + 5 );  // a touch on it takes the tool as it comes down, wherever it goes up
        const bool atOnce = a.tool == a.toolAt( 3 );
        a.move( 70, 60 ), a.release( 70, 60 );
        named = named && atOnce && a.tool == a.toolAt( 3 ) && !a.down;
        int sx, sy;
        at( a, 192, 144, sx, sy );
        a.move( sx + 1, sy );
        shot( a, "circuit-hover" );
        std::string told = a.lit ? a.lit->info( ) : "";
        worstLight = std::max( worstLight, light );
        snprintf( line, sizeof line, "the first time it begins with the astable (%zu parts, %zu scopes), running: %.0f steps a second of %.0f asked; Ohm's law loaded: light %d; the pointer on the column's resistor: its name on the bottom line, no box over the circuit, and a touch takes it as it comes down; on the circuit's resistor: \"%s\"", first_, scopes_, rate, 160 * a.sim.speed, light, told.c_str( ) );
        check( first_ == 18 && scopes_ == 2 && rate > 500 && a.sim.elms.size( ) == 4 && a.running && a.sim.t > 0.004 && light > 2 && light < WORST_MOST && named && a.overCol == -1 && told.compare( 0, 4, "R 1k" ) == 0, line );
    }
    {  // a part drawn, undone, done again, kept on the card, removed, moved
        Circuit a( folder, "examples" );
        std::string ohm;
        readFile( "examples/01 Basics/01 Ohm's law.txt", ohm );
        a.load( ohm );
        tapIn( a, a.column( ).cell( 3 ) );
        int x0, y0, x1, y1;
        at( a, 96, 144, x0, y0 ), at( a, 160, 144, x1, y1 );
        a.move( x0 + 1, y0 - 1 ), a.press( x0 + 1, y0 - 1 ), a.move( x1 + 1, y1 + 1 );
        shot( a, "circuit-drawing" );
        a.release( x1 + 1, y1 + 1 );
        Elm* r = a.sim.elms.back( ).get( );
        bool drawn = a.tool == 1 && a.sim.elms.size( ) == 5 && r->type == "r" && r->x == 96 && r->y == 144 && r->x2 == 160 && r->y2 == 144;
        a.key( "F1", "" );
        bool undone = a.sim.elms.size( ) == 4;
        a.key( "F2", "" );
        bool redone = a.sim.elms.size( ) == 5;
        run( a, 2.5 );
        std::string kept;
        readFile( folder + "/.circuit-now.txt", kept );
        Circuit second( folder, "examples" );
        bool there = kept == a.sim.text( ) && second.sim.elms.size( ) == 5;
        tapIn( a, a.column( ).cell( 1 ) );  // the mover: an end, then the whole
        r = a.sim.elms.back( ).get( );
        a.move( x1, y1 ), a.press( x1, y1 ), a.move( x1, y1 + int( 32 * a.view.s ) ), a.release( x1, y1 + int( 32 * a.view.s ) );
        bool end = r->x2 == 160 && r->y2 == 176 && r->x == 96 && r->y == 144;
        int mx = ( a.view.X( 96 ) + a.view.X( 160 ) ) / 2, my = ( a.view.Y( 144 ) + a.view.Y( 176 ) ) / 2;
        a.move( mx, my ), a.press( mx, my ), a.move( mx + int( 16 * a.view.s ), my ), a.release( mx + int( 16 * a.view.s ), my );
        bool whole = r->x == 112 && r->x2 == 176 && r->y == 144 && r->y2 == 176;
        tapIn( a, a.column( ).cell( 12 ) );  // the remover
        mx += int( 16 * a.view.s );
        tap( a, mx, my );
        bool removed = a.sim.elms.size( ) == 4 && a.tool == T_DELETE;
        a.key( "F1", "" );
        bool back = a.sim.elms.size( ) == 5;
        snprintf( line, sizeof line, "a resistor drawn by a press, a drag and a release a pixel off the grid's points: from (96, 144) to (160, 144); undone, done again; on the card 2.5 s later and there at the next start; the mover drags its end, then all of it; the remover takes it, undo brings it back" );
        check( drawn && undone && redone && there && end && whole && removed && back, line );
        if ( !( drawn && undone && redone && there && end && whole && removed && back ) )
            printf( "        drawn %d undone %d redone %d kept %d end %d whole %d removed %d back %d (%d %d %d %d)\n", drawn, undone, redone, there, end, whole, removed, back, r->x, r->y, r->x2, r->y2 );
    }
    {  // the hand: a switch thrown, a value set
        Circuit a( folder, "examples" );
        std::string text;
        readFile( "examples/03 Diodes/06 LED.txt", text );
        a.load( text );
        run( a, 1 );
        Elm* led = first( a.sim, "162" );
        double lit = led->current;
        int light = shot( a, "circuit-led" );
        int sx, sy;
        at( a, 104, 64, sx, sy );
        tap( a, sx, sy );
        run( a, 1 );
        led = first( a.sim, "162" );
        double dark = led->current;
        tap( a, sx, sy );
        at( a, 184, 64, sx, sy );
        tap( a, sx, sy );  // the resistor: its values
        bool values = a.where == VALUES && a.list.rows.size( ) >= 3 && a.list.rows[ 0 ].value == "220ohm";
        shot( a, "circuit-values" );
        tapRow( a, "Resistance" );
        bool editing = a.where == EDITOR;
        tapIn( a, a.editor.button( E_PLUS ) );
        a.wheel( 1 );
        shot( a, "circuit-editor" );
        tapIn( a, a.editor.button( E_OK ) );
        double set = static_cast<Resistor*>( first( a.sim, "r" ) )->r;
        bool listed = a.where == VALUES && a.list.rows[ 0 ].value == "1kohm";
        a.key( "Escape", "" );
        run( a, 1 );
        double dim = first( a.sim, "162" )->current;
        worstLight = std::max( worstLight, light );
        snprintf( line, sizeof line, "the LED: %.1f mA; a touch on the switch: %.2g A; again, then a touch on the resistor: its values (220 ohm), the editor, + and a turn of the drum: %.0f ohm, and %.1f mA", lit * 1000, dark, set, dim * 1000 );
        check( lit > 0.012 && fabs( dark ) < 1e-6 && values && editing && set == 1000 && listed && a.where == MAIN && dim > 0.002 && dim < 0.0045, line );
    }
    {  // a scope
        Circuit a( folder, "examples" );
        std::string text;
        readFile( "examples/01 Basics/01 Ohm's law.txt", text );
        a.load( text );
        int tall = a.canvas( ).h;
        tapIn( a, a.bar( ).cell( B_SCOPE ) );
        bool listed = a.where == SCOPES;
        tapRow( a, "Add" );
        int sx, sy;
        at( a, 192, 144, sx, sy );
        tap( a, sx, sy );
        run( a, 4 );
        int light = shot( a, "circuit-scope" );
        bool one = a.sim.scopes.size( ) == 1 && a.sim.scopes[ 0 ].elm->type == "r" && a.canvas( ).h == tall - SCOPE_H && a.sim.scopes[ 0 ].filled > 20;
        bool filed = a.sim.text( ).find( "\no 2 64 0 4099 " ) != std::string::npos;  // (the file has its line: the third part, volts and amps)
        int columns = a.sim.scopes.empty( ) ? 0 : a.sim.scopes[ 0 ].filled;
        float most = 0;
        for ( float v : a.sim.scopes[ 0 ].vhi )
            most = std::max( most, v );
        tapIn( a, a.bar( ).cell( B_SCOPE ) );
        tapRow( a, "1 resistor remove" );
        worstLight = std::max( worstLight, light );
        snprintf( line, sizeof line, "the scopes' list, \"Add\", a touch on the resistor: its trace along the bottom, %d columns after 4 s, up to %.2f V, the circuit %d rows shorter, its line in the file; removed from the list", columns, most, SCOPE_H );
        check( listed && one && filed && most > 4.9 && most < 5.1 && a.sim.scopes.empty( ) && a.canvas( ).h == tall, line );
    }
    {  // every part there is to draw: on the screen of parts once, drawn, written and read back the same, and a circuit of it alone is no crash
        Circuit a( folder, "examples" );
        tapIn( a, a.bar( ).cell( B_PARTS ) );
        int light = shot( a, "circuit-parts" ), tiles = 0, pages = a.tiles.pages( );
        for ( a.tiles.page = 0; a.tiles.page < pages; a.tiles.page++ )
            for ( int place = 0; place < a.tiles.fit( ); place++ )
                tiles += a.tiles.tile( place ) != nullptr;
        a.tiles.page = 0;
        int nand = -1;
        for ( int k = 0; k < KIND_COUNT; k++ )
            if ( !strcmp( KINDS[ k ].name, "NAND gate" ) )
                nand = k;
        for ( int place = 0, done = 0; !done && a.where == PARTS; ) {  // found, page by page, and tapped
            const Tile* t = a.tiles.tile( place );
            if ( t && t->id == nand )
                tapIn( a, a.tiles.cell( place ) ), done = 1;
            else if ( a.tiles.more( place ) )
                tapIn( a, a.tiles.cell( place ) ), place = 0;
            else
                place++;
        }
        bool taken = a.where == MAIN && a.tool == nand && a.recent == nand;
        int same = 0, alone = 0;
        for ( int k = 0; k < KIND_COUNT; k++ ) {
            Part e = fresh( k, { 64, 64 }, { 160, 64 } );
            std::string was = e->line( );
            Sim s;
            int unknown = s.read( std::string( HEAD ) + was + "\n" );
            same += unknown == 0 && s.elms[ 0 ]->line( ) == was;
            for ( int n = 0; n < 20; n++ )
                s.step( );
            View v;
            v.p = &p, v.s = 0.5, v.cx = 60, v.cy = 60, v.ox = 112, v.oy = 64;
            s.elms[ 0 ]->draw( v );
            alone += s.elms[ 0 ]->info( ).size( ) > 0;
        }
        worstLight = std::max( worstLight, light );
        snprintf( line, sizeof line, "%d kinds of part: each on the screen of parts once (%d tiles on %d pages, light %d); a tap takes the NAND and the column's twelfth icon is it; each written and read back the same (%d), run alone and drawn (%d)", KIND_COUNT, tiles, pages, light, same, alone );
        check( tiles == KIND_COUNT && taken && same == KIND_COUNT && alone == KIND_COUNT, line );
    }
    {  // the view's options are the file's flags; save, open, delete; the examples
        Circuit a( folder, "examples" );
        tapIn( a, a.bar( ).cell( B_VIEW ) );
        shot( a, "circuit-view" );
        tapRow( a, "Current dots" ), tapRow( a, "Small grid" ), tapRow( a, "Values" );
        bool flags = a.sim.flags == ( 2 | 16 ) && a.sim.text( ).compare( 0, 5, "$ 18 " ) == 0;
        tapRow( a, "Time step" );
        tapIn( a, a.editor.button( E_UP ) ), tapIn( a, a.editor.button( E_OK ) );
        bool step = a.where == VIEW && fabs( a.sim.dt - 5e-5 ) < 1e-12;
        a.key( "Escape", "" );
        tapIn( a, a.bar( ).cell( B_MENU ) );
        int light = shot( a, "circuit-menu" );
        tapRow( a, "Save" );
        std::string one, text = a.sim.text( );
        std::string page;
        bool saved = readFile( folder + "/circuit-0001.txt", one ) && one == text && a.where == MAIN && readFile( folder + "/circuit-0001.html", page ) && page.find( "circuitjs.html?cct=%24%20" ) != std::string::npos;
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "New" );
        bool empty = a.sim.elms.empty( ) && a.where == MAIN;
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Save" );
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Open" );
        shot( a, "circuit-open" );
        bool listed = a.where == FILES && a.list.rows.size( ) == 3 && a.list.rows[ 0 ].word == "circuit-0002" && a.list.rows[ 1 ].word == "circuit-0001";
        tapRow( a, "circuit-0001" );
        bool opened = a.where == MAIN && a.sim.text( ) == text;
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Open" ), tapRow( a, "Delete" ), tapRow( a, "circuit-0002" );
        struct stat st;
        bool asked = stat( ( folder + "/circuit-0002.txt" ).c_str( ), &st ) == 0;
        tapRow( a, "circuit-0002" );
        bool gone = stat( ( folder + "/circuit-0002.txt" ).c_str( ), &st ) != 0 && stat( ( folder + "/circuit-0002.html" ).c_str( ), &st ) != 0 && stat( ( folder + "/circuit-0001.txt" ).c_str( ), &st ) == 0;
        a.key( "Escape", "" ), a.key( "Escape", "" );
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Examples" );
        shot( a, "circuit-examples" );
        int folders = int( a.list.rows.size( ) );
        tapRow( a, "Basics" ), tapRow( a, "Voltage divider" );
        bool example = a.where == MAIN && a.sim.elms.size( ) == 6 && a.unknown == 0 && a.running;
        worstLight = std::max( worstLight, light );
        snprintf( line, sizeof line, "the view's rows turn the file's flags (dots off, small grid, values off: \"$ 18\"), the time step set to 50 us; Save writes circuit-0001.txt, the circuit as it is, and a page beside it that opens it in his; Open lists the newest first and opens one; Delete asks once more; Examples: %d folders, Basics, Voltage divider: on the screen, running", folders );
        check( flags && step && saved && empty && listed && opened && asked && gone && folders == 9 && example, line );
        if ( !( flags && step && saved && empty && listed && opened && asked && gone && example ) )
            printf( "        flags %d step %d saved %d empty %d listed %d opened %d asked %d gone %d example %d\n", flags, step, saved, empty, listed, opened, asked, gone, example );
    }
    {  // every example: read whole, the same when written back, no post left loose, and it runs
        int count = 0, good = 0;
        std::string bad;
        Circuit a( folder, "examples" );
        for ( const std::string& cat : listing( "examples", true ) )
            for ( const std::string& name : listing( "examples/" + cat, false ) ) {
                std::string text;
                readFile( "examples/" + cat + "/" + name, text );
                a.load( text );
                std::map<Pt, int> meets;
                for ( Part& e : a.sim.elms )
                    for ( int k = 0; k < e->posts( ); k++ )
                        meets[ e->post( k ) ]++;
                bool loose = false;
                for ( auto& m : meets )
                    loose = loose || m.second == 1;
                bool ran = true;
                for ( int n = 0; n < 5000 && ran; n++ )
                    ran = a.sim.step( );
                int light = shot( a, ( "example-" + std::to_string( count ) ).c_str( ) );
                worstLight = std::max( worstLight, light );
                bool ok = a.unknown == 0 && a.sim.text( ).size( ) > 20 && !loose && ran && light < WORST_MOST && a.view.s >= 0.375;
                count++, good += ok;
                if ( !ok )
                    bad += " " + shownName( name );
            }
        size_t shelves = 0;
        for ( const std::string& cat : listing( "examples", true ) )
            shelves += !listing( "examples/" + cat, false ).empty( );
        snprintf( line, sizeof line, "%d examples of this program's own in %zu folders: every part of each known, no post joined to nothing, 5000 steps without an error, on the screen at three eighths or more%s%s", count, shelves, bad.empty( ) ? "" : "; NOT:", bad.c_str( ) );
        check( count >= 30 && good == count, line );
    }
    {  // THE DRUM: it moves a mark over the column's and the bar's icons, which shows for half a second; its push (the key KP_Enter) takes the icon the mark is on
        Circuit a( folder, "examples" );
        run( a, 0.1 );
        auto ringed = [ & ]( const Rect& c ) { return a.dirty = true, a.draw( p ), p.at( c.x, c.y ) == MARKED && p.at( c.x + c.w - 1, c.y + c.h - 1 ) == MARKED; };
        tapIn( a, a.column( ).cell( 3 ) ), a.move( 70, 80 );
        const int tool0 = a.tool;
        const double size0 = a.view.s;
        a.wheel( 1 ), a.wheel( 1 ), a.tick( now += 0.01 );
        bool points = a.tool == tool0 && a.mark.at == 5 && a.mark.lit && ringed( a.column( ).cell( 5 ) ) && a.view.s == size0;  // (it points from what was last tapped, chooses nothing, and the circuit's size is not the drum's any more)
        a.tick( now += 0.4 );
        bool still = a.mark.lit;
        a.tick( now += 0.2 );
        bool gone = !a.mark.lit && !ringed( a.column( ).cell( 5 ) );
        a.key( "KP_Enter", "" ), a.tick( now += 0.01 );
        bool late = a.tool == a.toolAt( 5 ) && a.tool != tool0 && a.mark.lit;  // (a push after the mark has gone takes what it pointed at, and shows it again)
        while ( a.mark.at != COLUMN_CELLS + B_IN )
            a.wheel( 1 );
        a.key( "KP_Enter", "" ), a.key( "KP_Enter", "" );
        double larger = a.view.s;
        a.wheel( -1 ), a.key( "KP_Enter", "" );
        double back_ = a.view.s;
        tapIn( a, a.bar( ).cell( B_OUT ) );
        bool sizes = larger > size0 && back_ < larger && a.view.s < back_ && a.mark.at == COLUMN_CELLS + B_OUT;  // (the bar's plus twice, its minus once by the drum and once by a tap)
        const bool was = a.running;
        a.key( "Return", "" );
        bool ok = a.running != was && a.tool == a.toolAt( 5 );  // (the OK button is not the drum's push: it runs and stops, as before)
        a.key( "Return", "" );
        a.wheel( 1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // two on from the minus: the menu, a list
        bool rows = a.where == MENU;
        a.wheel( 1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // its second row: Open
        rows = rows && a.where == FILES;
        a.wheel( 1 ), a.wheel( -1 ), a.key( "KP_Enter", "" );  // the title's row: the way back
        rows = rows && a.where == MENU;
        a.key( "Escape", "" );
        while ( a.mark.at != COLUMN_CELLS + B_PARTS )
            a.wheel( -1 );
        a.key( "KP_Enter", "" );
        bool tiles_ = a.where == PARTS;
        a.wheel( 1 ), a.wheel( 1 ), a.key( "KP_Enter", "" );  // the second tile: a part taken as the tool
        tiles_ = tiles_ && a.where == MAIN && a.tool >= 0;
        snprintf( line, sizeof line, "the drum: two clicks on from the tapped icon the mark is two icons on, ringed, and nothing is chosen nor the circuit's size changed; it shows at 0.4 s and is gone at 0.6; the drum's push (KP_Enter) takes the icon the mark is on, also once the mark has gone; the bar's plus and minus are the circuit's size now (%.3g to %.3g and back to %.3g); OK (Return) still runs and stops; on the lists and the tiles the drum moves their mark and the push takes it, the title's row for the way back",
                  size0, larger, a.view.s );
        check( points && still && gone && late && sizes && ok && rows && tiles_, line );
        if ( !( points && still && gone && late && sizes && ok && rows && tiles_ ) )
            printf( "        points %d still %d gone %d late %d sizes %d ok %d rows %d tiles %d\n", points, still, gone, late, sizes, ok, rows, tiles_ );
    }
    {  // HIS OWN EXAMPLES (examples/09 Falstad's own: his files as they are, under his menu's names), each held to what HIS PAGE answered for it:
       // his-page/answers.txt has, for each, a time (1000 of the file's steps) and the voltage his page read at every post of every part then.
        Circuit a( folder, "examples" );
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Examples" ), tapRow( a, "Falstad's own" );
        bool inside = a.where == EXAMPLES && a.shelf == "09 Falstad's own" && a.list.title == "Falstad's own";
        int inner = int( listing( "examples/09 Falstad's own", true ).size( ) );
        tapRow( a, "Basics" ), tapRow( a, "LRC Circuit" );
        bool opened = a.where == MAIN && a.unknown == 0 && a.sim.elms.size( ) > 5 && a.running;
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Examples" );
        bool top = a.where == EXAMPLES && a.shelf.empty( );  // (from the menu: the examples' own folders again)
        tapRow( a, "Falstad's own" ), a.key( "Escape", "" );
        bool back = a.where == EXAMPLES && a.shelf.empty( );
        std::string all, worstName, bad;
        readFile( "his-page/answers.txt", all );
        int count = 0, good = 0, small = 0, most = 0;  // small: drawn at under three eighths when all of it is on the screen; most: the brightest picture
        double worst = 0, least = 9;
        std::string smallest, shotName;
        tapIn( a, a.bar( ).cell( B_MENU ) ), tapRow( a, "Examples" ), tapRow( a, "Falstad's own" );
        shot( a, "circuit-his-folders" );
        a.go( MAIN );  // (the pictures below are of the circuits, not of the list)
        for ( size_t at = 0; at < all.size( ); ) {
            size_t end = all.find( '\n', at );
            std::string row = all.substr( at, end == std::string::npos ? std::string::npos : end - at );
            at = end == std::string::npos ? all.size( ) : end + 1;
            size_t t1 = row.find( '\t' ), t2 = row.find( '\t', t1 + 1 );
            if ( t1 == std::string::npos || t2 == std::string::npos )
                continue;
            std::string path = row.substr( 0, t1 ), text;
            double T = atof( row.substr( t1 + 1, t2 - t1 - 1 ).c_str( ) );
            std::vector<std::vector<double>> his( 1 );
            for ( const char* p = row.c_str( ) + t2 + 1; *p; ) {
                if ( *p == ';' ) {
                    his.emplace_back( ), p++;
                } else if ( *p == ',' ) {
                    p++;
                } else {
                    char* e;
                    his.back( ).push_back( strtod( p, &e ) );
                    p = e == p ? p + 1 : e;
                }
            }
            count++;
            bool ok = readFile( "examples/09 Falstad's own/" + path, text );
            if ( ok ) {
                a.load( text );
                small += a.view.s < 0.375;
                if ( a.view.s < least )
                    least = a.view.s, smallest = shownName( path.substr( path.find( '/' ) + 1 ) );
                long n = 0;
                while ( ok && a.sim.t < T - 0.5 * a.sim.dt && n++ < 2000000 )
                    ok = a.sim.step( );
                ok = ok && a.unknown == 0 && a.sim.elms.size( ) == his.size( );
                double scale = 1e-3, off = 0;
                for ( auto& part : his )
                    for ( double v : part )
                        scale = std::max( scale, fabs( v ) );
                for ( size_t k = 0; ok && k < his.size( ); k++ ) {
                    ok = int( his[ k ].size( ) ) == a.sim.elms[ k ]->posts( );
                    for ( size_t q = 0; ok && q < his[ k ].size( ); q++ )
                        off = std::max( off, fabs( a.sim.elms[ k ]->volt[ q ] - his[ k ][ q ] ) / scale );
                }
                ok = ok && off <= 0.02;
                a.dirty = true, a.draw( p );
                most = std::max( most, p.light( ) );
                if ( path.find( "LRC Circuit" ) != std::string::npos || path.find( "555" ) != std::string::npos )  // (two of them as pictures)
                    shotName = path.find( "LRC" ) != std::string::npos ? "circuit-his-lrc" : "circuit-his-555", shot( a, shotName.c_str( ) );
                if ( off > worst )
                    worst = off, worstName = shownName( path.substr( path.find( '/' ) + 1 ) );
            }
            good += ok;
            if ( !ok )
                bad += " " + path;
        }
        snprintf( line, sizeof line, "Falstad's own examples: a folder of %d folders in the list, opened and left again; %d of his examples, each run 1000 steps and held to what his page read at every post: %d within 2 %% of the circuit's largest voltage (the furthest: %s, %.2g %%); all of each on the screen, %d of them at under three eighths of his size (the smallest: %s, at %.3g), the brightest picture %d%s%s",
                  inner, count, good, worstName.c_str( ), worst * 100, small, smallest.c_str( ), least, most, bad.empty( ) ? "" : "; NOT:", bad.c_str( ) );
        worstLight = std::max( worstLight, most );
        check( inside && inner >= 40 && opened && top && back && count >= 240 && good == count && most < WORST_MOST, line );
    }
    {  // what cannot be solved is said on the bottom line, and running again begins again; Escape goes back a screen, and from the circuit out, the circuit on the card
        Circuit a( folder, "examples" );
        a.load( std::string( HEAD ) + "v 64 256 64 64 0 0 40 5 0 0 0.5\nw 64 64 256 64 0\nv 256 256 256 64 0 0 40 3 0 0 0.5\nw 256 256 64 256 0\n" );
        run( a, 0.5 );
        shot( a, "circuit-error" );
        bool said = !a.running && !a.sim.error.empty( );
        int orange = 0;
        for ( int y = SH - INFO_H; y < SH; y++ )
            for ( int x = COL_W; x < SW; x++ )
                orange += p.at( x, y ) == ORANGE;
        tapIn( a, a.bar( ).cell( B_MENU ) );
        bool menu = a.where == MENU, stays = a.key( "Escape", "" ), main = a.where == MAIN;
        a.changed = true;
        bool leaves = !a.key( "Escape", "" );
        std::string kept;
        readFile( folder + "/.circuit-now.txt", kept );
        snprintf( line, sizeof line, "two sources in a loop: stopped, \"%s\" in orange on the bottom line; Escape leaves the menu, and from the circuit the app, the circuit written first", a.sim.error.substr( 0, 16 ).c_str( ) );
        check( said && orange > 20 && menu && stays && main && leaves && kept == a.sim.text( ), line );
    }
    {  // the pointer swept over it while it runs: the sum is not kept waiting
        Circuit a( folder, "examples" );
        std::string text;
        readFile( "examples/04 Transistors/04 Astable multivibrator.txt", text );
        a.load( text );
        auto timed = [ & ]( bool swept ) {
            timespec t0, t1;
            double before = a.sim.t;
            clock_gettime( CLOCK_MONOTONIC, &t0 );
            for ( int n = 0; n < 90; n++ ) {
                if ( swept )
                    for ( int k = 0; k < 2; k++ )
                        a.move( 20 + ( n * 7 + k * 3 ) % 100, 20 + ( n * 5 ) % 120 );
                a.tick( now += 1 / 30.0 ), a.draw( p );
            }
            clock_gettime( CLOCK_MONOTONIC, &t1 );
            return std::make_pair( ( t1.tv_sec - t0.tv_sec ) + ( t1.tv_nsec - t0.tv_nsec ) * 1e-9, a.sim.t - before );
        };
        auto still = timed( false ), swept = timed( true );
        snprintf( line, sizeof line, "three seconds of the astable (a sum of %d): %.1f ms of work with the pointer still, %.1f ms with it swept 60 times a second; the same time gone in the circuit (%.3g s and %.3g s); the worst picture of all above: light %d of %d", a.sim.n, still.first * 1000, swept.first * 1000, still.second, swept.second, worstLight, WORST_MOST );
        check( fabs( still.second - swept.second ) < 0.1 * still.second && swept.first < still.first * 3 + 0.05 && worstLight < WORST_MOST, line );
    }
    {  // spoilt files and a pointer gone mad: no crash, no picture over the rule (run under the memory checker when this was written: 4000 files, 60000 events)
        uint32_t dice = 12345;
        auto roll = [ & ]( int n ) { return dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5, int( dice % uint32_t( n ) ); };
        std::vector<std::string> texts;
        for ( const std::string& cat : listing( "examples", true ) )
            for ( const std::string& name : listing( "examples/" + cat, false ) ) {
                std::string t;
                readFile( "examples/" + cat + "/" + name, t );
                texts.push_back( t );
            }
        int files = 0, unsolved = 0, stable = 0;
        for ( int n = 0; n < 400 && !texts.empty( ); n++ ) {
            std::string t = texts[ size_t( roll( int( texts.size( ) ) ) ) ];
            for ( int k = roll( 6 ); k >= 0 && !t.empty( ); k-- ) {
                size_t where = size_t( roll( int( t.size( ) ) ) );
                int how = roll( 6 );
                if ( how == 0 )
                    t[ where ] = char( 32 + roll( 95 ) );
                else if ( how == 1 )
                    t.erase( where, size_t( roll( 8 ) ) );
                else
                    t.insert( where, how == 2 ? " 99999999999 " : how == 3 ? " -1 " : how == 4 ? "\n" : " 0 " );
            }
            Sim s;
            s.read( t );
            std::string once = s.text( );
            for ( int k = 0; k < 30 && s.step( ); k++ )
                ;
            unsolved += !s.error.empty( );
            View v;
            v.p = &p, v.s = 0.25, v.cx = 60, v.cy = 80;
            for ( Part& e : s.elms )
                e->draw( v ), e->info( );
            s.wireCurrents( );
            Sim again;
            again.read( once );
            stable += again.text( ) == once;
            files++;
        }
        Circuit a( folder, "examples" );
        static const char* const KEYS[] = { "Escape", "Return", "F1", "F2", "F3", "space", "r", "f", "plus", "minus", "Left", "Up", "Delete", "a", "BackSpace", "z" };
        int events = 0, over = 0;
        for ( int n = 0; n < 6000; n++, events++ ) {
            int how = roll( 20 ), x = roll( SW + 10 ) - 5, y = roll( SH + 10 ) - 5;
            if ( how < 8 )
                a.move( x, y );
            else if ( how < 12 )
                a.move( x, y ), a.press( x, y );
            else if ( how < 16 )
                a.release( x, y );
            else if ( how == 16 )
                a.wheel( roll( 2 ) ? 1 : -1 );
            else if ( how == 17 ) {
                const char* k = KEYS[ roll( 16 ) ];
                if ( !a.key( k, strlen( k ) == 1 ? k : "" ) )
                    a.where = MAIN;  // (it would have left: carried on with)
            } else {
                a.tick( now += 1 / 30.0 );
                a.dirty = true, a.draw( p );
                over += p.light( ) > WORST_MOST;
            }
        }
        snprintf( line, sizeof line, "%d spoilt files (letters changed, words dropped, numbers of eleven figures): each read, run, drawn and written back, %d of them not to be solved and saying so, %d written the same a second time; then %d events of a pointer gone mad on the app: no picture over the rule, %zu parts at the end", files, unsolved, stable, events, a.sim.elms.size( ) );
        check( files == 400 && stable == files && over == 0, line );
    }
    printf( failed ? "\n%d FAILED\n" : "\ncircuit: all of it passed.\n", failed );
    return failed != 0;
}
