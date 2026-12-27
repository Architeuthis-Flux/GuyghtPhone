// Circuit: more parts (parts.h takes this in before its table of them): the chips (a box with named pins down
// its sides: flip-flops, a counter, the 555), and the lesser sources, meters and odd resistors.
//
// A CHIP in his files is its corner and its flags; where each pin is follows from its side and its place along
// it, 32 apart (16 for a small one), the box 16 inside the posts. Every output pin is a source from ground that
// is high or low; the inputs are read once a step (over half the high voltage is a 1), and the chip then
// decides its outputs (execute()). The pins' sides and places are his, written down from his source as it is
// remembered and from the research's reading of it. Tried in his own page (2026-12-25, the examples "Square
// wave", "Counter" and "Divide by two" opened there): the 555's, the counter's and the D flip-flop's pins stand
// where his do and the circuits run there. The JK and T flip-flops' were not tried so.
#pragma once
#include "circuit.h"

namespace cir {

enum { SIDE_N, SIDE_S, SIDE_W, SIDE_E };
struct Pin {
    int pos, side;
    std::string text;
    bool output = false, state = false, clock = false, bar = false, bubble = false;  // (state: its value is in the file)
    bool value = false;
    Pt post = { 0, 0 }, stub = { 0, 0 };
    double current = 0;
};
struct Chip : Elm {
    std::vector<Pin> pins;
    int sizeX = 2, sizeY = 2, bits = 0;
    double high = 5;
    bool lastClock = false;
    // (His newest source, not yet his page, skips a chip's first turn after a file is read, so that inputs still reading 0 do not undo the state the file
    // gave it. His page as it runs does not, and this program is held to his page: with the skip his two divide-by-two examples come out a half turn off it.)

    virtual void setup( ) = 0;                       // its pins, by its flags (and its bits)
    virtual int bitsAsNew( ) const { return 0; }     // (not 0: the file has the count of bits)
    virtual void execute( ) = 0;                     // the inputs are read: what the outputs are to be
    Pin pin( int pos, int side, const char* text, bool output = false, bool state = false ) {
        Pin p;
        p.pos = pos, p.side = side, p.text = text, p.output = output, p.state = state;
        return p;
    }
    int cspc( ) const { return ( flags & 1 ) ? 8 : 16; }
    Rect body( ) const { return { x + cspc( ), y - cspc( ), sizeX * 2 * cspc( ), sizeY * 2 * cspc( ) }; }
    int posts( ) const override { return int( pins.size( ) ); }
    Pt post( int n ) const override { return pins[ size_t( n ) ].post; }
    int sources( ) const override {
        int n = 0;
        for ( const Pin& p : pins )
            n += p.output;
        return n;
    }
    bool joins( int, int ) const override { return false; }
    bool grounded( int p ) const override { return pins[ size_t( p ) ].output; }
    void place( ) override {
        if ( pins.empty( ) )
            bits = bits ? bits : bitsAsNew( ), setup( );
        int c = cspc( ), c2 = 2 * c, xs = sizeX * c2, ys = sizeY * c2;
        for ( Pin& p : pins ) {
            int px = x + c2, py = y, dx = p.side <= SIDE_S, dy = p.side >= SIDE_W, dax = p.side == SIDE_W ? -1 : p.side == SIDE_E ? 1 : 0, day = p.side == SIDE_N ? -1 : p.side == SIDE_S ? 1 : 0;
            int sx = p.side == SIDE_E ? xs - c2 : 0, sy = p.side == SIDE_S ? ys - c2 : 0;
            if ( flags & 1024 )
                dx = -dx, dax = -dax, px += c2 * ( sizeX - 1 ), sx = -sx;
            if ( flags & 2048 )
                dy = -dy, day = -day, py += c2 * ( sizeY - 1 ), sy = -sy;
            int xa = px + c2 * dx * p.pos + sx, ya = py + c2 * dy * p.pos + sy;
            p.post = { xa + dax * c2, ya + day * c2 }, p.stub = { xa + dax * c, ya + day * c };
        }
    }
    void read( Words& w ) override {
        if ( bitsAsNew( ) )
            bits = w.count( bitsAsNew( ) ), bits = bits < 1 ? 1 : bits > 16 ? 16 : bits;
        if ( flags & 8192 )
            high = w.num( 5 );
        setup( );
        for ( Pin& p : pins )
            if ( p.state )
                p.value = w.num( 0 ) > high / 2;
    }
    void restore( ) override {
        for ( size_t k = 0; k < pins.size( ) && k < volt.size( ); k++ )
            if ( pins[ k ].state )
                volt[ k ] = pins[ k ].value ? high : 0;
    }
    std::string dump( ) const override {
        std::string out = bitsAsNew( ) ? std::to_string( bits ) : "";
        if ( flags & 8192 )
            out += ( out.empty( ) ? "" : " " ) + js( high );
        for ( size_t k = 0; k < pins.size( ); k++ )
            if ( pins[ k ].state )
                out += ( out.empty( ) ? "" : " " ) + js( k < volt.size( ) ? volt[ k ] : 0 );
        return out;
    }
    void reset( ) override {
        Elm::reset( ), lastClock = false;
        for ( Pin& p : pins )
            p.value = false, p.current = 0;
    }
    void stamp( Sim& s ) override {
        int k = 0;
        for ( size_t n = 0; n < pins.size( ); n++ )
            if ( pins[ n ].output )
                s.stampV( 0, node[ n ], vs + k++, 0 );
    }
    void begin( Sim& ) override {
        for ( size_t n = 0; n < pins.size( ); n++ )
            if ( !pins[ n ].output )
                pins[ n ].value = volt[ n ] > high / 2;
        execute( );
    }
    void step( Sim& s ) override {
        int k = 0;
        for ( size_t n = 0; n < pins.size( ); n++ )
            if ( pins[ n ].output )
                s.setV( vs + k++, level( int( n ) ) );
    }
    virtual double level( int n ) const { return pins[ size_t( n ) ].value ? high : 0; }
    void solved( Sim& s ) override {
        int k = 0;
        for ( size_t n = 0; n < pins.size( ); n++ )
            if ( pins[ n ].output )
                pins[ n ].current = s.cur( vs + k++ );
    }
    double into( int p ) const override { return pins[ size_t( p ) ].current; }
    double power( ) const override { return 0; }
    double scopeV( ) const override {
        for ( size_t n = 0; n < pins.size( ); n++ )
            if ( pins[ n ].output )
                return volt[ n ];
        return 0;
    }
    void draw( View& v ) const override {
        Rect r = body( );
        uint32_t c = v.body( );
        v.line( r.x, r.y, r.x + r.w, r.y, c ), v.line( r.x + r.w, r.y, r.x + r.w, r.y + r.h, c ), v.line( r.x + r.w, r.y + r.h, r.x, r.y + r.h, c ), v.line( r.x, r.y + r.h, r.x, r.y, c );
        for ( size_t n = 0; n < pins.size( ); n++ ) {
            const Pin& p = pins[ n ];
            v.lead( p.post.x, p.post.y, p.stub.x, p.stub.y, n < volt.size( ) ? volt[ n ] : 0, 0 );
            double ix = p.stub.x + ( p.stub.x - p.post.x ) * 0.6, iy = p.stub.y + ( p.stub.y - p.post.y ) * 0.6;  // a little way inside the box
            if ( p.bubble )
                v.ring( ( p.post.x + p.stub.x ) / 2.0, ( p.post.y + p.stub.y ) / 2.0, 3, c );
            if ( p.clock )
                v.line( p.stub.x, p.stub.y - 3 * ( p.side >= SIDE_W ), ix, iy, c ), v.line( p.stub.x, p.stub.y + 3 * ( p.side >= SIDE_W ), ix, iy, c );
            else if ( v.s >= 0.375 && !p.text.empty( ) )
                v.word( p.stub.x + ( p.stub.x - p.post.x ) * ( 0.25 + 0.2 * double( p.text.size( ) ) ) + ( p.side <= SIDE_S ? 0 : 0 ), p.stub.y + ( p.stub.y - p.post.y ) * 0.5, p.text, p.bar ? ORANGE : v.tint ? LIT : INK );
        }
    }
    double away( double px, double py ) const override {
        Rect r = body( );
        double dx = px < r.x ? r.x - px : px > r.x + r.w ? px - r.x - r.w : 0, dy = py < r.y ? r.y - py : py > r.y + r.h ? py - r.y - r.h : 0, best = hypot( dx, dy );
        for ( const Pin& p : pins )
            best = fmin( best, hypot( px - p.post.x, py - p.post.y ) );
        return best;
    }
    std::string info( ) const override {
        std::string out = std::string( name( ) );
        for ( size_t n = 0; n < pins.size( ); n++ )
            if ( pins[ n ].output )
                out += std::string( " " ) + ( pins[ n ].bar ? "/" : "" ) + pins[ n ].text + ( volt[ n ] > high / 2 ? "=1" : "=0" );
        return out;
    }
    void edit( Edit& e ) override { e.num( "High voltage", high, "V", 0.5, 100 ); }
};

// 155 D, 193 T: flag 2 a reset pin, 4 a set pin (and a reset), 8 those two the other way up. 156 JK: flag 2 a
// reset pin, 4 the rising edge (without: the falling), 8 the reset the other way up.
struct FlipFlop : Chip {
    bool jk( ) const { return type == "156"; }
    bool reset_( ) const { return flags & ( jk( ) ? 2 : 6 ); }
    bool set_( ) const { return !jk( ) && ( flags & 4 ); }
    const char* name( ) const override { return jk( ) ? "JK flip-flop" : type == "193" ? "T flip-flop" : "D flip-flop"; }
    void setup( ) override {
        sizeX = 2, sizeY = 3;
        pins.clear( );
        if ( jk( ) ) {
            pins = { pin( 0, SIDE_W, "J" ), pin( 1, SIDE_W, "" ), pin( 2, SIDE_W, "K" ), pin( 0, SIDE_E, "Q", true, true ), pin( 2, SIDE_E, "Q", true ) };
            pins[ 1 ].clock = true, pins[ 1 ].bubble = !( flags & 4 ), pins[ 4 ].bar = true;
            if ( flags & 2 )
                pins.push_back( pin( 1, SIDE_E, "R" ) ), pins.back( ).bubble = flags & 8;
            return;
        }
        pins = { pin( 0, SIDE_W, type == "193" ? "T" : "D" ), pin( 0, SIDE_E, "Q", true, true ), pin( set_( ) ? 1 : 2, SIDE_E, "Q", true ), pin( 1, SIDE_W, "" ) };
        pins[ 2 ].bar = true, pins[ 3 ].clock = true;
        if ( set_( ) )
            pins.push_back( pin( 2, SIDE_E, "R" ) ), pins.push_back( pin( 2, SIDE_W, "S" ) );
        else if ( flags & 2 )
            pins.push_back( pin( 2, SIDE_W, "R" ) );
    }
    void execute( ) override {
        bool upside = flags & 8;
        if ( jk( ) ) {
            bool clock = pins[ 1 ].value, edge = ( flags & 4 ) ? clock && !lastClock : !clock && lastClock, q = pins[ 3 ].value;
            if ( edge )
                q = pins[ 0 ].value ? ( pins[ 2 ].value ? !q : true ) : ( pins[ 2 ].value ? false : q );
            if ( ( flags & 2 ) && pins[ 5 ].value != upside )
                q = false;
            pins[ 3 ].value = q, pins[ 4 ].value = !q, lastClock = clock;
            return;
        }
        bool clock = pins[ 3 ].value, q = pins[ 1 ].value;
        if ( clock && !lastClock )
            q = type == "193" ? ( pins[ 0 ].value ? !q : q ) : pins[ 0 ].value;
        if ( set_( ) && pins[ 5 ].value != upside )
            q = true;
        if ( reset_( ) && pins[ 4 ].value != upside )
            q = false;
        pins[ 1 ].value = q, pins[ 2 ].value = !q, lastClock = clock;
    }
};

// 164: a counter of so many bits: a clock, a reset (low resets, as his comes), the bits down its right side, the
// top one the highest. Flag 2: an enable pin.
struct Counter : Chip {
    bool lowResets = true;
    const char* name( ) const override { return "counter"; }
    int bitsAsNew( ) const override { return 4; }
    void setup( ) override {
        sizeX = 2, sizeY = bits > 2 ? bits : 2;
        pins = { pin( 0, SIDE_W, "" ), pin( sizeY - 1, SIDE_W, "R" ) };
        pins[ 0 ].clock = true, pins[ 1 ].bubble = lowResets;
        for ( int k = 0; k < bits; k++ )
            pins.push_back( pin( k, SIDE_E, ( "Q" + std::to_string( bits - k - 1 ) ).c_str( ), true, true ) );
        if ( flags & 2 )
            pins.push_back( pin( sizeY - 2, SIDE_W, "En" ) );
    }
    void read( Words& w ) override {
        Chip::read( w );
        if ( w.more( ) ) {
            lowResets = w.word( ) != "false";
            pins[ 1 ].bubble = lowResets;
        }
    }
    std::string dump( ) const override { return Chip::dump( ) + ( lowResets ? " true" : " false" ); }
    void execute( ) override {
        bool clock = pins[ 0 ].value, on = !( flags & 2 ) || pins[ size_t( bits + 2 ) ].value;
        if ( clock && !lastClock && on )
            for ( int k = bits - 1; k >= 0; k-- ) {  // one more: from the lowest bit up, until one that was 0
                Pin& p = pins[ size_t( k + 2 ) ];
                if ( !p.value ) {
                    p.value = true;
                    break;
                }
                p.value = false;
            }
        if ( !pins[ 1 ].value == lowResets )
            for ( int k = 0; k < bits; k++ )
                pins[ size_t( k + 2 ) ].value = false;
        lastClock = clock;
    }
    void edit( Edit& e ) override {
        int was = bits;
        e.count( "Bits", bits, 1, 8 );
        if ( bits != was )
            pins.clear( );
        Chip::edit( e );
    }
};

// 165: the 555, as his TimerElm.ts has it. Its control pin stands at two thirds of its supply (5k and 10k inside); the output goes
// high when the trigger is under half the control, low when the threshold is over it or reset is under 0.7 V; while low, the
// discharge pin is ten ohms to ground; the output is one ohm to the supply or to ground (no source of its own: so it is right in
// the very step the supply comes up, and a file's "output was high" holds). Flag 2: a reset pin. Flag 4: a ground pin as well
// (and reset with it), and everything "to ground" is to that pin.
struct Timer : Chip {
    enum { DIS, TRIG, THRES, VIN, CTL, OUT, RST, GND };
    bool out = false, held = false;  // held: his triggerSuppressed (a trigger that came while reset was low)
    const char* name( ) const override { return "555 timer"; }
    bool nonlinear( ) const override { return true; }
    bool hasGround( ) const { return flags & 4; }
    bool hasReset( ) const { return ( flags & 2 ) || hasGround( ); }
    void setup( ) override {
        sizeX = 3, sizeY = 5;
        pins = { pin( 1, SIDE_W, "dis" ), pin( 3, SIDE_W, "tr" ), pin( 4, SIDE_W, "th" ), pin( 1, SIDE_N, "Vcc" ), pin( 1, SIDE_S, "ctl" ), pin( 2, SIDE_E, "out", false, true ) };
        if ( hasReset( ) )
            pins.push_back( pin( 1, SIDE_E, "rst" ) );
        if ( hasGround( ) )
            pins.push_back( pin( 2, SIDE_S, "gnd" ) );
    }
    bool grounded( int ) const override { return false; }  // (as his: no pin is taken to be held by the chip, so one that nothing else holds gets the sum's 100 M to ground: the discharge pin while the output is high)
    int earth( ) const { return hasGround( ) ? node[ GND ] : 0; }
    double earthV( ) const { return hasGround( ) ? volt[ GND ] : 0; }
    void stamp( Sim& s ) override { s.stampR( node[ VIN ], node[ CTL ], 5000 ), s.stampR( node[ CTL ], earth( ), 10000 ); }
    void begin( Sim& ) override {
        const double g = earthV( );
        out = volt[ OUT ] > ( volt[ VIN ] + g ) / 2;
        if ( volt[ THRES ] > volt[ CTL ] )
            out = false;
        const bool triggered = ( volt[ CTL ] + g ) / 2 > volt[ TRIG ];
        if ( triggered || held )
            out = true;
        if ( hasReset( ) && volt[ RST ] < 0.7 + g )
            out = false, held = triggered;
        else
            held = false;
    }
    void step( Sim& s ) override {
        if ( !out )
            s.stampR( node[ DIS ], earth( ), 10 );
        s.stampR( out ? node[ VIN ] : earth( ), node[ OUT ], 1 );
    }
    void execute( ) override { }
    void solved( Sim& ) override {
        const double g = earthV( );
        pins[ VIN ].current = ( volt[ CTL ] - volt[ VIN ] ) / 5000;
        pins[ CTL ].current = -( volt[ CTL ] - g ) / 10000 - pins[ VIN ].current;
        pins[ DIS ].current = !out ? -( volt[ DIS ] - g ) / 10 : 0;
        pins[ OUT ].current = -( volt[ OUT ] - ( out ? volt[ VIN ] : g ) );
        if ( out )
            pins[ VIN ].current -= pins[ OUT ].current;
        if ( hasGround( ) )
            pins[ GND ].current = ( volt[ CTL ] - g ) / 10000 + ( !out ? ( volt[ DIS ] - g ) / 10 + ( volt[ OUT ] - g ) : 0 );
    }
    double scopeV( ) const override { return volt[ OUT ]; }
    std::string info( ) const override { return "555 out " + short_number( volt[ OUT ], "V" ) + " ctl " + short_number( volt[ CTL ], "V" ); }
    void edit( Edit& ) override { }
};

// One post, a voltage above ground that follows a rule of its own: 170 a sweep through frequencies, A an
// antenna (three stations at once), 200 an AM signal, 201 an FM one.
struct Signal : Elm {
    double a = 0, b = 0, c = 0, d = 0;       // the file's values, as each kind names them
    double freq = 0, phase = 0, v = 0;       // where a sweep or an FM signal has got to
    int way = 1;
    char kind( ) const { return type == "170" ? 's' : type == "A" ? 'a' : type == "200" ? 'm' : 'f'; }
    const char* name( ) const override { return kind( ) == 's' ? "sweep" : kind( ) == 'a' ? "antenna" : kind( ) == 'm' ? "AM source" : "FM source"; }
    int posts( ) const override { return 1; }
    int sources( ) const override { return 1; }
    bool grounded( int ) const override { return true; }
    void read( Words& w ) override {
        if ( kind( ) == 's' )
            a = w.num( 20 ), b = w.num( 4000 ), c = w.num( 5 ), d = w.num( 0.1 );
        else if ( kind( ) == 'm' )
            a = w.num( 1000 ), b = w.num( 40 ), c = w.num( 5 );
        else if ( kind( ) == 'f' )
            a = w.num( 800 ), b = w.num( 40 ), c = w.num( 5 ), d = w.num( 200 );
        freq = a;
    }
    std::string dump( ) const override { return kind( ) == 'a' ? "" : js( a ) + " " + js( b ) + " " + js( c ) + ( kind( ) == 'm' ? "" : " " + js( d ) ); }
    void reset( ) override { Elm::reset( ), freq = a, phase = v = 0, way = 1; }
    void stamp( Sim& s ) override { s.stampV( 0, node[ 0 ], vs, 0 ); }
    void begin( Sim& s ) override {
        double t = s.t, dt = s.h;
        if ( kind( ) == 's' ) {  // up from its least frequency to its most in its time, and back or again
            v = sin( phase ) * c;
            phase += freq * 2 * PI * dt;
            if ( flags & 1 )
                freq *= pow( b / fmax( a, 1e-9 ), way * dt / fmax( d, 1e-9 ) );
            else
                freq += way * dt * ( b - a ) / fmax( d, 1e-9 );
            if ( freq >= b && way > 0 )
                ( flags & 2 ) ? ( way = -1, void( ) ) : void( freq = a );
            if ( freq <= a && way < 0 )
                way = 1;
        } else if ( kind( ) == 'a' ) {
            phase += 2 * PI * ( 2200 + 100 * sin( 2 * PI * t * 13 ) ) * dt;
            v = 3 * sin( 2 * PI * t * 3000 ) * ( 1.3 + sin( 2 * PI * t * 12 ) ) + 3 * sin( 2 * PI * t * 2710 ) * ( 1.3 + sin( 2 * PI * t * 13 ) ) + 3 * sin( 2 * PI * t * 2433 ) * ( 1.3 + sin( 2 * PI * t * 14 ) ) + 3 * sin( phase );
        } else if ( kind( ) == 'm' ) {
            v = ( ( sin( 2 * PI * t * b ) + 1 ) / 2 ) * sin( 2 * PI * t * a ) * c;
        } else {
            phase += dt * ( a + sin( 2 * PI * t * b ) * d );
            v = sin( 2 * PI * phase ) * c;
        }
    }
    void step( Sim& s ) override { s.setV( vs, v ); }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int ) const override { return current; }
    void draw( View& vw ) const override {
        Axis ax( { x, y }, { x2, y2 } );
        double stop = fmax( 0.0, ax.len - 17 );
        vw.lead( x, y, ax.x( stop ), ax.y( stop ), volt[ 0 ], -at );
        vw.ring( ax.x( stop + 17 ), ax.y( stop + 17 ), 17, vw.body( ) );
        vw.word( ax.x( stop + 17 ), ax.y( stop + 17 ), kind( ) == 's' ? "SW" : kind( ) == 'a' ? "ANT" : kind( ) == 'm' ? "AM" : "FM", vw.body( ) );
    }
    std::string info( ) const override { return std::string( name( ) ) + " " + short_number( volt[ 0 ], "V" ) + ( kind( ) == 's' ? " " + short_number( freq, "Hz" ) : "" ); }
    void edit( Edit& e ) override {
        if ( kind( ) == 's' )
            e.num( "Least frequency", a, "Hz", 1e-3, 1e9 ), e.num( "Most frequency", b, "Hz", 1e-3, 1e9 ), e.num( "Max voltage", c, "V", 0, 1e6 ), e.num( "Sweep time", d, "s", 1e-6, 1e4 ), e.flag( "Logarithmic", flags, 1 ), e.flag( "Both ways", flags, 2 );
        else if ( kind( ) != 'a' )
            e.num( "Carrier", a, "Hz", 1, 1e9 ), e.num( "Signal", b, "Hz", 1e-3, 1e9 ), e.num( "Max voltage", c, "V", 0, 1e6 );
        if ( kind( ) == 'f' )
            e.num( "Deviation", d, "Hz", 0, 1e9 );
    }
};

// Two ends and a resistance that is not always the same: 181 a lamp (its filament's, by how hot it is), 187 a
// spark gap (struck over its breakdown voltage, out under its holding current), m a memristor (by the charge
// that has gone through it).
struct Changing : Elm {
    double a = 0, b = 0, c = 0, d = 0, e_ = 0, r = 1e9;
    bool struck = false;
    char kind( ) const { return type == "181" ? 'l' : type == "187" ? 's' : 'm'; }
    const char* name( ) const override { return kind( ) == 'l' ? "lamp" : kind( ) == 's' ? "spark gap" : "memristor"; }
    bool nonlinear( ) const override { return true; }
    void read( Words& w ) override {
        if ( kind( ) == 'l' )
            a = w.num( 300 ), b = w.num( 100 ), c = w.num( 120 ), d = w.num( 0.4 ), e_ = w.num( 0.4 );  // its temperature now, the watts and volts it is made for, seconds to warm and to cool
        else if ( kind( ) == 's' )
            a = w.num( 1e3 ), b = w.num( 1e9 ), c = w.num( 1e3 ), d = w.num( 0.001 );                  // struck, not struck, the voltage that strikes it, the current that holds it
        else
            a = w.num( 100 ), b = w.num( 16000 ), c = w.num( 0 ), d = w.num( 10e-9 ), e_ = w.num( 1e-10 );  // doped through, not at all, how far it is doped now, its width, its mobility
        resistance( 0 );
    }
    std::string dump( ) const override { return js( a ) + " " + js( b ) + " " + js( c ) + " " + js( d ) + ( kind( ) == 's' ? "" : " " + js( e_ ) ); }
    void reset( ) override {
        Elm::reset( ), struck = false;
        if ( kind( ) == 'l' )
            a = 300;
        if ( kind( ) == 'm' )
            c = 0;
        resistance( 0 );
    }
    void resistance( double dt ) {
        if ( kind( ) == 'l' ) {  // a tungsten filament (his figures, from Intusoft's note): cold it is a fifteenth of what it is lit
            double nominal = c * c / fmax( b, 1e-9 ), t = a > 5390 ? 5390 : a < 200 ? 200 : a;
            r = nominal * ( 1.26104 - 4.90662 * sqrt( 17.1839 / t - 0.00318794 ) - 7.8569 / ( t - 187.56 ) );
            r = r < nominal / 20 ? nominal / 20 : r;
            double cap = 1.57e-4 * b, warm = cap * d / 0.4, cool = cap * e_ / 0.4;
            a += vd( ) * current * dt / fmax( warm, 1e-12 );
            a -= dt * ( a - 300 ) / fmax( cool * 2600 / fmax( b, 1e-9 ), 1e-12 );
        } else if ( kind( ) == 's' ) {
            if ( fabs( vd( ) ) > c )
                struck = true;
            else if ( fabs( current ) < d )
                struck = false;
            r = struck ? a : b;
        } else {
            c += dt * e_ * a * current / fmax( d, 1e-18 );
            c = c < 0 ? 0 : c > d ? d : c;
            double w = c / fmax( d, 1e-18 );
            r = a * w + b * ( 1 - w );
        }
    }
    void begin( Sim& s ) override { resistance( s.h ); }
    void step( Sim& s ) override { s.stampR( node[ 0 ], node[ 1 ], r ); }
    void solved( Sim& ) override { current = ( volt[ 0 ] - volt[ 1 ] ) / r; }
    void draw( View& v ) const override {
        Axis ax( { x, y }, { x2, y2 } );
        if ( kind( ) == 'l' ) {
            double l = leads( v, 32 ), glow = fmin( 1.0, fmax( 0.0, ( a - 1000 ) / 2100 ) );
            v.ring( ax.x( l + 16 ), ax.y( l + 16 ), 16, v.tint ? LIT : glow > 0.05 ? rgb( int( 255 * glow ), int( 200 * glow ), int( 60 * glow ) ) : BODY );
            v.line( ax.x( l ), ax.y( l ), ax.x( l + 10, 8 ), ax.y( l + 10, 8 ), v.hue( volt[ 0 ] ) ), v.line( ax.x( l + 10, 8 ), ax.y( l + 10, 8 ), ax.x( l + 22, 8 ), ax.y( l + 22, 8 ), v.body( ) ), v.line( ax.x( l + 22, 8 ), ax.y( l + 22, 8 ), ax.x( l + 32 ), ax.y( l + 32 ), v.hue( volt[ 1 ] ) );
        } else if ( kind( ) == 's' ) {
            double l = leads( v, 16 );
            for ( int side = 0; side < 2; side++ ) {
                double tip = l + ( side ? 10 : 6 ), base = l + ( side ? 16 : 0 );
                v.line( ax.x( base, 6 ), ax.y( base, 6 ), ax.x( tip ), ax.y( tip ), v.hue( volt[ size_t( side ) ] ) ), v.line( ax.x( base, -6 ), ax.y( base, -6 ), ax.x( tip ), ax.y( tip ), v.hue( volt[ size_t( side ) ] ) );
            }
            if ( struck )
                v.line( ax.x( l + 6 ), ax.y( l + 6 ), ax.x( l + 10 ), ax.y( l + 10 ), DOT );
        } else {
            double l = leads( v, 32 );
            static const double ACROSS[ 5 ] = { 6, 6, -6, -6, 6 }, ALONG[ 5 ] = { 0, 8, 8, 24, 24 };
            v.line( ax.x( l ), ax.y( l ), ax.x( l, 6 ), ax.y( l, 6 ), v.body( ) );
            for ( int k = 0; k < 4; k++ )
                v.line( ax.x( l + ALONG[ k ], ACROSS[ k ] ), ax.y( l + ALONG[ k ], ACROSS[ k ] ), ax.x( l + ALONG[ k + 1 ], ACROSS[ k + 1 ] ), ax.y( l + ALONG[ k + 1 ], ACROSS[ k + 1 ] ), v.body( ) );
            v.line( ax.x( l + 24, 6 ), ax.y( l + 24, 6 ), ax.x( l + 32, 6 ), ax.y( l + 32, 6 ), v.body( ) ), v.line( ax.x( l + 32, 6 ), ax.y( l + 32, 6 ), ax.x( l + 32 ), ax.y( l + 32 ), v.body( ) );
        }
    }
    std::string info( ) const override { return std::string( name( ) ) + " " + short_number( r, "ohm" ) + " " + short_number( current, "A" ) + ( kind( ) == 'l' ? " " + short_number( a, "K" ) : "" ); }
    void edit( Edit& e ) override {
        if ( kind( ) == 'l' )
            e.num( "Made for power", b, "W", 1e-3, 1e6 ), e.num( "Made for voltage", c, "V", 0.1, 1e6 ), e.num( "Warm-up time", d, "s", 1e-3, 100 ), e.num( "Cool-down time", e_, "s", 1e-3, 100 );
        else if ( kind( ) == 's' )
            e.num( "Struck", a, "ohm", 1e-3, 1e12 ), e.num( "Not struck", b, "ohm", 1, 1e15 ), e.num( "Strikes at", c, "V", 0.1, 1e9 ), e.num( "Holds down to", d, "A", 1e-9, 1e3 );
        else
            e.num( "Least resistance", a, "ohm", 1e-3, 1e12 ), e.num( "Most resistance", b, "ohm", 1e-3, 1e12 );
    }
};

// 207 a labeled node (posts of all with one name are one node), 368 a test point, 370 an ammeter (a wire that
// says its current), b a box and 423 a line (drawings only).
struct Mark : Elm {
    std::string text;
    char kind( ) const { return type == "207" ? 'n' : type == "368" ? 't' : type == "370" ? 'a' : type == "b" ? 'b' : 'l'; }
    const char* name( ) const override { return kind( ) == 'n' ? "labeled node" : kind( ) == 't' ? "test point" : kind( ) == 'a' ? "ammeter" : kind( ) == 'b' ? "box" : "line"; }
    int posts( ) const override { return kind( ) == 'a' ? 2 : kind( ) == 'n' || kind( ) == 't' ? 1 : 0; }
    int sources( ) const override { return kind( ) == 'a'; }
    bool joins( int, int ) const override { return kind( ) == 'a'; }
    std::string label( ) const override { return kind( ) == 'n' ? text : ""; }
    double into( int p ) const override { return kind( ) == 'a' ? Elm::into( p ) : 0; }
    void read( Words& w ) override {
        if ( kind( ) == 'n' )
            text = ( flags & 4 ) ? unescaped( w.word( "label" ) ) : wordsIn( w.rest( ) );
    }
    std::string dump( ) const override { return kind( ) == 'n' ? ( ( flags & 4 ) ? escaped( text ) : wordsOut( text ) ) : ""; }
    void stamp( Sim& s ) override {
        if ( kind( ) == 'a' )
            s.stampV( node[ 0 ], node[ 1 ], vs, 0 );
    }
    void solved( Sim& s ) override { current = kind( ) == 'a' ? s.cur( vs ) : 0; }
    void draw( View& v ) const override {
        Axis ax( { x, y }, { x2, y2 } );
        uint32_t c = v.body( );
        if ( kind( ) == 'b' ) {
            for ( int n = 0; n < 4; n++ ) {  // a dashed frame
                double x0 = n == 1 ? x2 : x, y0 = n == 2 ? y2 : y, x1 = n == 3 ? x : x2, y1 = n == 0 ? y : y2;
                Axis side( { int( x0 ), int( y0 ) }, { int( x1 ), int( y1 ) } );
                for ( double at_ = 0; at_ < side.len && at_ < 16000; at_ += 16 )
                    v.line( side.x( at_ ), side.y( at_ ), side.x( fmin( at_ + 8, side.len ) ), side.y( fmin( at_ + 8, side.len ) ), c );
            }
        } else if ( kind( ) == 'l' ) {
            v.line( x, y, x2, y2, c );
        } else if ( kind( ) == 'a' ) {
            std::string t = short_number( fabs( current ), "A" );
            double gap = fmin( ax.len, 8 + Picture::wide( t ) / v.s );
            v.lead( x, y, ax.x( ( ax.len - gap ) / 2 ), ax.y( ( ax.len - gap ) / 2 ), volt[ 0 ], at ), v.lead( ax.x( ( ax.len + gap ) / 2 ), ax.y( ( ax.len + gap ) / 2 ), x2, y2, volt[ 1 ], at );
            v.word( ax.x( ax.len / 2 ), ax.y( ax.len / 2 ), t, v.tint ? LIT : RING );
        } else {
            v.line( x, y, ax.x( fmax( 0.0, ax.len - 4 ) ), ax.y( fmax( 0.0, ax.len - 4 ) ), v.hue( volt[ 0 ] ) );
            std::string t = kind( ) == 'n' ? text : short_number( volt[ 0 ], "V" );
            v.word( ax.x( ax.len + ( fabs( ax.ux ) > 0.5 ? Picture::wide( t ) / 2 / v.s : 0 ) ), ax.y( ax.len + ( fabs( ax.uy ) > 0.5 ? 5 / v.s : 0 ) ), t, v.tint ? LIT : kind( ) == 'n' ? YELLOW : RING );
        }
    }
    std::string info( ) const override { return kind( ) == 'n' ? "node " + text + " " + short_number( volt[ 0 ], "V" ) : kind( ) == 't' ? "test point " + short_number( volt[ 0 ], "V" ) : kind( ) == 'a' ? "ammeter " + short_number( current, "A" ) : name( ); }
    void edit( Edit& e ) override {
        if ( kind( ) == 'n' )
            e.text( "Name", text );
    }
};

// 182 a Schmitt trigger and 183 one that turns over: an input, and an output that goes high over the upper
// threshold and low under the lower, no faster than its slew rate.
struct Schmitt : Elm {
    double slew = 0.5, lower = 1.66, upper = 3.33, on = 5, off = 0;
    bool high = false;
    const char* name( ) const override { return type == "183" ? "Schmitt inverter" : "Schmitt trigger"; }
    int sources( ) const override { return 1; }
    bool joins( int, int ) const override { return false; }
    bool grounded( int p ) const override { return p == 1; }
    void read( Words& w ) override { slew = w.num( 0.5 ), lower = w.num( 1.66 ), upper = w.num( 3.33 ), on = w.num( 5 ), off = w.num( 0 ); }
    std::string dump( ) const override { return js( slew ) + " " + js( lower ) + " " + js( upper ) + " " + js( on ) + " " + js( off ); }
    void stamp( Sim& s ) override { s.stampV( 0, node[ 1 ], vs, 0 ); }
    void begin( Sim& ) override {
        if ( volt[ 0 ] > upper )
            high = true;
        else if ( volt[ 0 ] < lower )
            high = false;
    }
    void step( Sim& s ) override {
        double want = ( high != ( type == "183" ) ) ? on : off, most = slew * s.h * 1e9, was = volt[ 1 ];
        s.setV( vs, want > was + most ? was + most : want < was - most ? was - most : want );
    }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int p ) const override { return p == 1 ? current : 0; }
    double scopeV( ) const override { return volt[ 1 ]; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double ww = fmin( 16.0, a.len / 2 ), l = a.len / 2 - ww, tip = l + 2 * ww, bubble = type == "183" ? 6 : 0;
        uint32_t c = v.body( );
        v.lead( x, y, a.x( l ), a.y( l ), volt[ 0 ], 0 ), v.lead( a.x( tip + bubble ), a.y( tip + bubble ), x2, y2, volt[ 1 ], -at );
        v.line( a.x( l, 12 ), a.y( l, 12 ), a.x( l, -12 ), a.y( l, -12 ), c ), v.line( a.x( l, 12 ), a.y( l, 12 ), a.x( tip ), a.y( tip ), c ), v.line( a.x( l, -12 ), a.y( l, -12 ), a.x( tip ), a.y( tip ), c );
        v.line( a.x( l + 4, -3 ), a.y( l + 4, -3 ), a.x( l + 10, -3 ), a.y( l + 10, -3 ), c ), v.line( a.x( l + 10, -3 ), a.y( l + 10, -3 ), a.x( l + 10, 3 ), a.y( l + 10, 3 ), c ), v.line( a.x( l + 7, 3 ), a.y( l + 7, 3 ), a.x( l + 13, 3 ), a.y( l + 13, 3 ), c ), v.line( a.x( l + 7, -3 ), a.y( l + 7, -3 ), a.x( l + 7, 3 ), a.y( l + 7, 3 ), c );
        if ( bubble )
            v.ring( a.x( tip + 3 ), a.y( tip + 3 ), 3, c );
    }
    std::string info( ) const override { return std::string( name( ) ) + ( volt[ 1 ] > ( on + off ) / 2 ? " high " : " low " ) + short_number( volt[ 1 ], "V" ); }
    void edit( Edit& e ) override { e.num( "Lower threshold", lower, "V", -100, 100 ), e.num( "Upper threshold", upper, "V", -100, 100 ), e.num( "High voltage", on, "V", -100, 100 ), e.num( "Low voltage", off, "V", -100, 100 ); }
};

// 160: a two-way switch a voltage throws: the first post to one of two at the far end; a fourth post, beside
// the middle on the side of the first of the two (his AnalogSwitch2Elm: not the side the plain one's is on), says which.
// Flag 2, his "pulldown": the two far posts r_off to ground, and nothing across the way that is open.
struct AnalogSwitch2 : Elm {
    double on = 20, off = 1e10, threshold = 2.5;
    bool open = true, told = false;
    Pt far_[ 2 ], control;
    const char* name( ) const override { return "analog switch 2-way"; }
    int posts( ) const override { return 4; }
    Pt post( int n ) const override { return n == 0 ? Pt{ x, y } : n < 3 ? far_[ n - 1 ] : control; }
    bool nonlinear( ) const override { return true; }
    bool joins( int a, int b ) const override { return a < 3 && b < 3; }
    void place( ) override {
        Axis a( { x, y }, { x2, y2 } );
        const int hs = analogSide( flags );
        far_[ 0 ] = a.grid( a.len, hs ), far_[ 1 ] = a.grid( a.len, -hs ), control = a.grid( a.len / 2, hs );
    }
    bool grounded( int p ) const override { return ( flags & 2 ) && ( p == 1 || p == 2 ); }
    void stamp( Sim& s ) override {
        if ( flags & 2 )
            s.stampR( node[ 1 ], 0, off ), s.stampR( node[ 2 ], 0, off );
    }
    void read( Words& w ) override {
        on = w.num( 20 ), off = w.num( 1e10 );
        if ( ( told = w.more( ) ) )
            threshold = w.num( 2.5 );
    }
    std::string dump( ) const override { return js( on ) + " " + js( off ) + ( told ? " " + js( threshold ) : "" ); }
    void step( Sim& s ) override {
        open = ( volt[ 3 ] < threshold ) != ( ( flags & 1 ) != 0 );
        s.stampR( node[ 0 ], node[ open ? 2 : 1 ], on );
        if ( !( flags & 2 ) )
            s.stampR( node[ 0 ], node[ open ? 1 : 2 ], off );
    }
    double through( int k ) const { return ( open ? k == 2 : k == 1 ) ? ( volt[ 0 ] - volt[ size_t( k ) ] ) / on : flags & 2 ? 0 : ( volt[ 0 ] - volt[ size_t( k ) ] ) / off; }  // from the first post to far post k
    void solved( Sim& ) override { current = through( 1 ) + through( 2 ); }
    double into( int p ) const override { return p == 0 ? -current : p < 3 ? through( p ) : 0; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        const int hs = analogSide( flags );
        double l = fmax( 0.0, ( a.len - 32 ) / 2 ), body = fmin( 32.0, a.len ), side = open ? -hs : hs;
        v.lead( x, y, a.x( l ), a.y( l ), volt[ 0 ], at );
        for ( int k = 0; k < 2; k++ )
            v.lead( a.x( l + body, k ? -hs : hs ), a.y( l + body, k ? -hs : hs ), far_[ k ].x, far_[ k ].y, volt[ size_t( k + 1 ) ], 0 );
        v.line( a.x( l ), a.y( l ), a.x( l + body, side ), a.y( l + body, side ), v.tint ? LIT : RING );
        v.line( control.x, control.y, a.x( a.len / 2, hs * 3 / 8 ), a.y( a.len / 2, hs * 3 / 8 ), v.hue( volt[ 3 ] ) );
    }
    double away( double px, double py ) const override { return fmin( fmin( Elm::away( px, py ), hypot( px - control.x, py - control.y ) ), fmin( hypot( px - far_[ 0 ].x, py - far_[ 0 ].y ), hypot( px - far_[ 1 ].x, py - far_[ 1 ].y ) ) ); }
    std::string info( ) const override { return std::string( "analog 2-way " ) + ( open ? "down " : "up " ) + short_number( current, "A" ); }
    void edit( Edit& e ) override { e.num( "On resistance", on, "ohm", 1e-3, 1e12 ), e.num( "Off resistance", off, "ohm", 1, 1e15 ); }
};

// T: a transformer. Its first two posts are its two ends as the file has them, level with each other; the other
// two are under them (or over: by which way the file's second end lies), as far off as the file's second end is
// from the first's level, 32 at the least. One winding from post 0 to post 2, the other from 1 to 3. Flag 4, his
// "reverse": the second winding the other way up (posts 1 and 3 change places). A sixth value: the current at
// which the core saturates (each winding's L / ( 1 + ( i / that )^2 ), the second's counted through the ratio).
struct Transformer : Elm {
    double l = 4, ratio = 1, coupling = 0.999, saturation = 0, c0 = 0, c1 = 0, a1 = 0, a2 = 0, a3 = 0, a4 = 0, s0 = 0, s1 = 0;
    bool told = false, toldSat = false;
    Pt ends[ 4 ];
    const char* name( ) const override { return "transformer"; }
    int posts( ) const override { return 4; }
    Pt post( int n ) const override { return ends[ n ]; }
    bool joins( int a, int b ) const override { return ( a ^ b ) == 2; }
    void place( ) override {
        int width = abs( y2 - y ) < 32 ? 32 : abs( y2 - y ), down = y2 == y ? 1 : ( y2 > y ? 1 : -1 ) * ( x2 < x ? -1 : 1 );
        ends[ 0 ] = { x, y }, ends[ 1 ] = { x2, y }, ends[ 2 ] = { x, y + down * width }, ends[ 3 ] = { x2, y + down * width };
        if ( flags & 4 )
            std::swap( ends[ 1 ], ends[ 3 ] );
    }
    void read( Words& w ) override {
        l = w.num( 4 ), ratio = w.num( 1 ), c0 = w.num( 0 ), c1 = w.num( 0 );
        if ( ( told = w.more( ) ) )
            coupling = w.num( 0.999 );
        if ( ( toldSat = w.more( ) ) )
            saturation = w.num( 0 );
        fresh = true;
    }
    std::string dump( ) const override { return js( l ) + " " + js( ratio ) + " " + js( c0 ) + " " + js( c1 ) + ( told ? " " + js( coupling ) : "" ) + ( toldSat ? " " + js( saturation ) : "" ); }
    void reset( ) override { Elm::reset( ), c0 = c1 = s0 = s1 = 0; }
    // HIS PAGE LOSES A FILE'S CURRENTS where an end of the transformer is at ground: as it takes the circuit apart it sets that end's voltage, which
    // works the currents out again from windings that have not been stamped yet, as 0. So his Tesla coil starts from rest in his page, whatever its
    // file says, and here as well (measured 2026-12-25: his page's primary carries 49 uA after one step, the file says 4.4 A).
    bool fresh = false;  // just read, not yet taken apart
    bool nonlinear( ) const override { return saturation > 0; }
    void coils( Sim& s, double l1, double l2 ) {  // two coils that share their flux: each one's current follows both voltages
        double m = coupling * sqrt( l1 * l2 ), deti = 1 / ( l1 * l2 - m * m ), ts = ( flags & 2 ) ? s.h : s.h / 2;
        a1 = l2 * deti * ts, a2 = a3 = -m * deti * ts, a4 = l1 * deti * ts;
    }
    void couple( Sim& s ) { s.stampG( node[ 0 ], node[ 2 ], a1 ), s.stampVCCS( node[ 0 ], node[ 2 ], node[ 1 ], node[ 3 ], a2 ), s.stampVCCS( node[ 1 ], node[ 3 ], node[ 0 ], node[ 2 ], a3 ), s.stampG( node[ 1 ], node[ 3 ], a4 ); }
    void stamp( Sim& s ) override {
        for ( int k : node )
            if ( fresh && k == 0 )
                c0 = c1 = 0;
        fresh = false;
        coils( s, l, l * ratio * ratio );
        if ( saturation <= 0 )
            couple( s );
    }
    void begin( Sim& s ) override {
        if ( saturation > 0 )
            coils( s, l / ( 1 + ( c0 / saturation ) * ( c0 / saturation ) ), l * ratio * ratio / ( 1 + ( c1 / ( saturation * ratio ) ) * ( c1 / ( saturation * ratio ) ) ) );
        double v0 = volt[ 0 ] - volt[ 2 ], v1 = volt[ 1 ] - volt[ 3 ];
        s0 = ( flags & 2 ) ? c0 : v0 * a1 + v1 * a2 + c0, s1 = ( flags & 2 ) ? c1 : v0 * a3 + v1 * a4 + c1;
    }
    void step( Sim& s ) override {
        if ( saturation > 0 )
            couple( s );
        s.stampI( node[ 0 ], node[ 2 ], s0 ), s.stampI( node[ 1 ], node[ 3 ], s1 );
    }
    void solved( Sim& ) override {
        double v0 = volt[ 0 ] - volt[ 2 ], v1 = volt[ 1 ] - volt[ 3 ];
        c0 = v0 * a1 + v1 * a2 + s0, c1 = v0 * a3 + v1 * a4 + s1, current = c0;
    }
    double into( int p ) const override { return p == 0 ? -c0 : p == 2 ? c0 : p == 1 ? -c1 : c1; }
    double power( ) const override { return ( volt[ 0 ] - volt[ 2 ] ) * c0 + ( volt[ 1 ] - volt[ 3 ] ) * c1; }
    double scopeV( ) const override { return volt[ 0 ] - volt[ 2 ]; }
    void draw( View& v ) const override {
        double mid = ( x + x2 ) / 2.0, side = x2 > x ? 1 : -1;
        for ( int coil = 0; coil < 2; coil++ ) {  // each winding: humps down its own side, bulging toward the core
            Pt top = ends[ coil ], foot = ends[ coil + 2 ];
            double len = foot.y - top.y, cx = mid + ( coil ? 6 : -6 ) * side, bulge = ( coil ? -1 : 1 ) * side * 5;
            v.lead( top.x, top.y, cx, top.y, volt[ size_t( coil ) ], 0 ), v.lead( cx, foot.y, foot.x, foot.y, volt[ size_t( coil + 2 ) ], 0 );
            int humps = fabs( len ) * v.s < 14 ? 2 : 4;
            for ( int h = 0; h < humps; h++ ) {
                double y0 = top.y + len * h / humps, y1 = top.y + len * ( h + 1 ) / humps;
                uint32_t c = v.hue( volt[ size_t( coil ) ] + ( volt[ size_t( coil + 2 ) ] - volt[ size_t( coil ) ] ) * ( h + 0.5 ) / humps );
                v.line( cx, y0, cx - bulge, ( y0 * 3 + y1 ) / 4, c ), v.line( cx - bulge, ( y0 * 3 + y1 ) / 4, cx - bulge, ( y0 + y1 * 3 ) / 4, c ), v.line( cx - bulge, ( y0 + y1 * 3 ) / 4, cx, y1, c );
            }
            v.line( mid + ( coil ? 1.5 : -1.5 ) * side, top.y, mid + ( coil ? 1.5 : -1.5 ) * side, foot.y, v.body( ) );  // the core
        }
    }
    double away( double px, double py ) const override {
        double x0 = fmin( double( ends[ 0 ].x ), double( ends[ 1 ].x ) ), x1 = fmax( double( ends[ 0 ].x ), double( ends[ 1 ].x ) ), y0 = fmin( double( ends[ 0 ].y ), double( ends[ 2 ].y ) ), y1 = fmax( double( ends[ 0 ].y ), double( ends[ 2 ].y ) );
        double dx = px < x0 ? x0 - px : px > x1 ? px - x1 : 0, dy = py < y0 ? y0 - py : py > y1 ? py - y1 : 0;
        return hypot( dx, dy );
    }
    std::string info( ) const override { return "transformer " + short_number( volt[ 0 ] - volt[ 2 ], "V" ) + " to " + short_number( volt[ 1 ] - volt[ 3 ], "V" ); }
    void edit( Edit& e ) override { e.num( "First coil", l, "H", 1e-9, 1e6 ), e.num( "Turns ratio", ratio, "", 1e-3, 1e3 ), e.num( "Coupling", coupling, "", 0, 0.999999, true ); }
};

}  // namespace cir
