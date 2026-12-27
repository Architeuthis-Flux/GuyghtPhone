// Circuit: the parts (circuit.h says what a part is). Each is its line in the file (read(), dump(): the words
// after the flags, in his order), where its posts are, what it stamps into the sum, how it is drawn at any
// scale down to a quarter, the line it is told by, and what can be set about it.
//
// The models are his (falstad.com/circuit, GPL), written again: the diode's and the transistor's limited
// steps, the MOSFET's three regions, the op-amp as a source with a kink at each rail, gates and the rest of
// the logic as sources that take the voltages of the step before.
#pragma once
#include "circuit.h"

namespace cir {

inline std::string si( double v, const char* unit = "" ) { return short_number( v, unit ); }

// Which way a part runs, as his code has it: +1 to the right or down, -1 to the left or up. The parts with a post
// to either side of their far end (a transistor, a MOSFET, an op-amp's inputs) put the first on the side this
// turns: the collector is on top whichever way the transistor faces.
inline int dsign( int x, int y, int x2, int y2 ) { return y2 == y ? ( x2 < x ? -1 : 1 ) : ( y2 < y ? -1 : 1 ); }

// ---- what many parts are made of ----
// A junction: Is (exp(v / (n Vt)) - 1), and a zener's knee the other way. step() stamps its tangent where it
// now is, having first held the voltage's move to what an exponential forgives.
struct Junction {
    double is = 1.7143528192808883e-7, emission = 2, zener = 0;  // his "default" diode: 0.806 V at 1 A
    double scale = 0, coef = 0, crit = 0, zoff = 0, last = 0;
    void set( double is_, double emission_, double zener_ = 0 ) {
        is = is_, emission = emission_, zener = zener_;
        scale = emission * VT, coef = 1 / scale, crit = scale * log( scale / ( sqrt( 2.0 ) * is ) );
        zoff = zener == 0 ? 0 : zener - log( -( 1 + -0.005 / is ) ) / ( 1 / VT );  // 5 mA at the zener voltage
    }
    void drop( double fwdrop, double zener_ = 0 ) { set( 1 / ( exp( fwdrop / ( 2 * VT ) ) - 1 ), 2, zener_ ); }  // a diode told by its drop at 1 A (his older files)
    double limit( Sim& sim, double now, double old ) {
        if ( now > crit && fabs( now - old ) > 2 * scale ) {
            if ( old > 0 ) {
                double arg = 1 + ( now - old ) / scale;
                now = arg > 0 ? old + scale * log( arg ) : crit;
            } else {
                now = scale * log( now / scale );
            }
            sim.converged = false;
        } else if ( now < 0 && zoff != 0 ) {  // the same, for the knee
            double zn = -now - zoff, zo = -old - zoff, zcrit = VT * log( VT / ( sqrt( 2.0 ) * is ) );
            if ( zn > zcrit && fabs( zn - zo ) > 2 * VT ) {
                if ( zo > 0 ) {
                    double arg = 1 + ( zn - zo ) / VT;
                    zn = arg > 0 ? zo + VT * log( arg ) : zcrit;
                } else {
                    zn = VT * log( zn / VT );
                }
                sim.converged = false;
            }
            now = -( zn + zoff );
        }
        return now;
    }
    double gmin( const Sim& sim ) const {  // a little way round the junction; more of it the longer the sum will not settle
        double g = is * 0.01;
        if ( sim.goes > 100 )
            g = fmin( 0.1, exp( -9 * log( 10.0 ) * ( 1 - sim.goes / 300.0 ) ) );
        return g;
    }
    void step( Sim& sim, int a, int b, double v ) {
        if ( fabs( v - last ) > 0.01 )
            sim.converged = false;
        v = limit( sim, v, last ), last = v;
        double g, i;
        if ( v >= 0 || zener == 0 ) {
            double e = exp( v * coef );
            g = coef * is * e, i = ( e - 1 ) * is;
        } else {
            double e = exp( v * coef ), z = exp( ( -v - zoff ) / VT );
            g = is * ( coef * e + z / VT ), i = is * ( e - z - 1 );
        }
        g += gmin( sim );
        sim.stampG( a, b, g ), sim.stampI( a, b, i - g * v );
    }
    double current( double v ) const { return v >= 0 || zener == 0 ? is * ( exp( v * coef ) - 1 ) : is * ( exp( v * coef ) - exp( ( -v - zoff ) / VT ) - 1 ); }
};
// His diodes by name (the file's `34` lines add to these: learnModel()).
struct DiodeModel {
    std::string name;
    double is, rs, emission, zener;
};
inline const std::vector<DiodeModel> DIODES = {
    { "default", 1.7143528192808883e-7, 0, 2, 0 },       { "default-zener", 1.7143528192808883e-7, 0, 2, 5.6 }, { "default-led", 93.2e-12, 0.042, 3.73, 0 },
    { "spice-default", 1e-14, 0, 1, 0 },                 { "old-default-led", 2.2349907006671927e-18, 0, 2, 0 }, { "default-optocoupler-led", 1.714e-7, 0, 4.077, 0 },
    { "1N5711", 315e-9, 2.8, 2.03, 70 },                 { "1N5712", 680e-12, 12, 1.003, 20 },                   { "BAT85", 2.076e-7, 2.326, 1.023, 33 },
    { "1N34", 200e-12, 0.084, 2.19, 60 },                { "1N4004", 18.8e-9, 0.0286, 2, 400 },                  { "1N4148", 4.352e-9, 0.6458, 1.906, 75 },
    { "x2n2646-emitter", 2.13e-11, 0, 1.8, 0 } };
inline std::map<std::string, DiodeModel>& extraDiodes( ) {  // models a file brought
    static std::map<std::string, DiodeModel> m;
    return m;
}
inline void learnModel( const std::string& line ) {  // `34 name flags Is Rs N Bv [current]`: a diode's model (the other kinds of model are kept, not used)
    Words w( line );
    if ( kindOf( w.word( ) ) != "\"" )
        return;
    DiodeModel d;
    d.name = unescaped( w.word( ) );
    w.num( ), d.is = w.num( 1.7143528192808883e-7 ), d.rs = w.num( 0 ), d.emission = w.num( 2 ), d.zener = w.num( 0 );
    if ( !d.name.empty( ) && d.is > 0 && d.emission > 0 )
        extraDiodes( )[ d.name ] = d;
}
inline void junctionFor( Junction& j, const std::string& model ) {  // (a model's series resistance is not worked out here: a real diode's few ohms)
    auto it = extraDiodes( ).find( model );
    if ( it != extraDiodes( ).end( ) )
        return j.set( it->second.is, it->second.emission, it->second.zener );
    for ( const DiodeModel& d : DIODES )
        if ( model == d.name )
            return j.set( d.is, d.emission, d.zener );
    j.set( DIODES[ 0 ].is, DIODES[ 0 ].emission, 0 );
}

// ---- the parts ----
struct Wire : Elm {
    const char* name( ) const override { return "wire"; }
    bool wire( ) const override { return true; }
    void draw( View& v ) const override { v.lead( x, y, x2, y2, volt.empty( ) ? 0 : volt[ 0 ], at ); }
    std::string info( ) const override { return "wire " + si( volt.empty( ) ? 0 : volt[ 0 ], "V" ) + " " + si( fabs( current ), "A" ); }
};

struct Resistor : Elm {
    double r = 1000;
    const char* name( ) const override { return "resistor"; }
    void read( Words& w ) override { r = w.num( 1000 ); }
    std::string dump( ) const override { return js( r ); }
    void stamp( Sim& s ) override { s.stampR( node[ 0 ], node[ 1 ], r > 0 ? r : 1e-9 ); }
    void solved( Sim& ) override { current = ( volt[ 0 ] - volt[ 1 ] ) / ( r > 0 ? r : 1e-9 ); }
    void draw( View& v ) const override {
        double l = leads( v, 32 );
        Axis a( { x, y }, { x2, y2 } );
        double body = fmin( 32.0, a.len );
        if ( v.euro ) {
            for ( int side = -1; side <= 1; side += 2 )
                v.line( a.x( l, 5 * side ), a.y( l, 5 * side ), a.x( l + body, 5 * side ), a.y( l + body, 5 * side ), v.hue( ( volt[ 0 ] + volt[ 1 ] ) / 2 ) );
            v.line( a.x( l, -5 ), a.y( l, -5 ), a.x( l, 5 ), a.y( l, 5 ), v.hue( volt[ 0 ] ) ), v.line( a.x( l + body, -5 ), a.y( l + body, -5 ), a.x( l + body, 5 ), a.y( l + body, 5 ), v.hue( volt[ 1 ] ) );
        } else {
            // a zigzag: seven turns, or three where that would be a smudge; never under two pixels to either side
            static const double FINE[ 9 ] = { 0, 2, 6, 10, 14, 18, 22, 26, 32 }, COARSE[ 5 ] = { 0, 5, 16, 27, 32 };
            bool fine = v.s * body >= 14;
            int n = fine ? 8 : 4;
            double amp = fmax( 6.0, 2.0 / v.s );
            for ( int k = 0; k < n; k++ ) {
                double a0 = ( fine ? FINE[ k ] : COARSE[ k ] ) * body / 32, a1 = ( fine ? FINE[ k + 1 ] : COARSE[ k + 1 ] ) * body / 32;
                double side0 = k == 0 ? 0 : k & 1 ? amp : -amp, side1 = k + 1 == n ? 0 : k & 1 ? -amp : amp;
                v.line( a.x( l + a0, side0 ), a.y( l + a0, side0 ), a.x( l + a1, side1 ), a.y( l + a1, side1 ), v.hue( volt[ 0 ] + ( volt[ 1 ] - volt[ 0 ] ) * ( k + 0.5 ) / n ) );
            }
        }
        value( v, si( r ) );
    }
    std::string info( ) const override { return "R " + si( r ) + "  " + si( vd( ), "V" ) + " " + si( current, "A" ); }
    void edit( Edit& e ) override { e.num( "Resistance", r, "ohm", 1e-6, 1e12 ); }
};

struct Capacitor : Elm {
    double c = 1e-5, vdiff = 0, comp = 0, source = 0, start = 0.001;  // start: what it holds at time zero (a little: an oscillator needs something to begin from)
    bool hasStart = false;                                            // ...the file had that value (the older ones do not: written back as they came)
    const char* name( ) const override { return "capacitor"; }
    void read( Words& w ) override {
        c = w.num( 1e-5 ), vdiff = w.num( 0 );
        if ( ( hasStart = w.more( ) ) )
            start = w.num( 0.001 );
    }
    std::string dump( ) const override { return js( c ) + " " + js( vdiff ) + ( hasStart ? " " + js( start ) : "" ); }
    void reset( ) override { Elm::reset( ), vdiff = start; }
    void stamp( Sim& s ) override {  // for a step: a resistor beside a current source
        comp = ( flags & 2 ) ? s.h / c : s.h / ( 2 * c );
        s.stampR( node[ 0 ], node[ 1 ], comp );
    }
    void begin( Sim& ) override { source = ( flags & 2 ) ? -vdiff / comp : -vdiff / comp - current; }
    void step( Sim& s ) override { s.stampI( node[ 0 ], node[ 1 ], source ); }
    void solved( Sim& ) override { current = ( volt[ 0 ] - volt[ 1 ] ) / comp + source; }
    void done( Sim& ) override { vdiff = volt[ 0 ] - volt[ 1 ]; }
    void draw( View& v ) const override {
        double l = leads( v, 8 );
        Axis a( { x, y }, { x2, y2 } );
        v.line( a.x( l, -12 ), a.y( l, -12 ), a.x( l, 12 ), a.y( l, 12 ), v.hue( volt[ 0 ] ) );
        v.line( a.x( l + 8, -12 ), a.y( l + 8, -12 ), a.x( l + 8, 12 ), a.y( l + 8, 12 ), v.hue( volt[ 1 ] ) );
        if ( type == "209" )
            v.word( a.x( l - 6, 9 ), a.y( l - 6, 9 ), "+", v.body( ) );
        value( v, si( c, "F" ), 15 );
    }
    std::string info( ) const override { return "C " + si( c, "F" ) + "  " + si( vd( ), "V" ) + " " + si( current, "A" ); }
    void edit( Edit& e ) override { e.num( "Capacitance", c, "F", 1e-15, 1e3 ), e.flag( "Trapezoidal", flags, 2, true ); }
};

struct Inductor : Elm {  // his newer files add two values: a current to start from, and the current at which the core saturates (0: it does not): L / ( 1 + ( i / that )^2 )
    double l = 1, comp = 0, source = 0, initial = 0, saturation = 0;
    int extra = 0;  // how many of the two newer values the file had (they are written back as they came)
    const char* name( ) const override { return "inductor"; }
    void read( Words& w ) override {
        l = w.num( 1 ), current = w.num( 0 );
        if ( w.more( ) )
            initial = w.num( 0 ), extra = 1;
        if ( w.more( ) )
            saturation = w.num( 0 ), extra = 2;
    }
    std::string dump( ) const override { return js( l ) + " " + js( current ) + ( extra > 0 ? " " + js( initial ) : "" ) + ( extra > 1 ? " " + js( saturation ) : "" ); }
    bool nonlinear( ) const override { return saturation > 0; }
    double compOf( Sim& s, double henries ) const { return ( flags & 2 ) ? henries / s.h : 2 * henries / s.h; }
    void stamp( Sim& s ) override {
        comp = compOf( s, l );
        if ( saturation <= 0 )
            s.stampR( node[ 0 ], node[ 1 ], comp );
    }
    void begin( Sim& s ) override {
        if ( saturation > 0 )
            comp = compOf( s, l / ( 1 + ( current / saturation ) * ( current / saturation ) ) );
        source = ( flags & 2 ) ? current : ( volt[ 0 ] - volt[ 1 ] ) / comp + current;
    }
    void step( Sim& s ) override {
        if ( saturation > 0 )
            s.stampR( node[ 0 ], node[ 1 ], comp );
        s.stampI( node[ 0 ], node[ 1 ], source );
    }
    void solved( Sim& ) override { current = ( volt[ 0 ] - volt[ 1 ] ) / comp + source; }
    void draw( View& v ) const override {
        double lead = leads( v, 32 );
        Axis a( { x, y }, { x2, y2 } );
        double body = fmin( 32.0, a.len ), r = body / 6;
        for ( int hump = 0; hump < 3; hump++ )
            for ( int k = 0; k < 4; k++ ) {
                double t0 = PI * k / 4, t1 = PI * ( k + 1 ) / 4, from = lead + hump * 2 * r;
                v.line( a.x( from + r * ( 1 - cos( t0 ) ), r * 1.4 * sin( t0 ) ), a.y( from + r * ( 1 - cos( t0 ) ), r * 1.4 * sin( t0 ) ), a.x( from + r * ( 1 - cos( t1 ) ), r * 1.4 * sin( t1 ) ), a.y( from + r * ( 1 - cos( t1 ) ), r * 1.4 * sin( t1 ) ),
                        v.hue( volt[ 0 ] + ( volt[ 1 ] - volt[ 0 ] ) * ( hump + 0.5 ) / 3 ) );
            }
        value( v, si( l, "H" ) );
    }
    std::string info( ) const override { return "L " + si( l, "H" ) + "  " + si( vd( ), "V" ) + " " + si( current, "A" ); }
    void edit( Edit& e ) override { e.num( "Inductance", l, "H", 1e-12, 1e6 ), e.flag( "Trapezoidal", flags, 2, true ); }
};

struct Ground : Elm {
    const char* name( ) const override { return "ground"; }
    int posts( ) const override { return 1; }
    bool ground( ) const override { return true; }
    double into( int ) const override { return 0; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        v.lead( x, y, x2, y2, 0, -at );
        for ( int k = 0; k < 3; k++ ) {
            double half = 10 - k * 4, along = a.len + k * 5;
            v.line( a.x( along, -half ), a.y( along, -half ), a.x( along, half ), a.y( along, half ), v.hue( 0 ) );
        }
    }
    std::string info( ) const override { return "ground " + si( fabs( current ), "A" ); }
};

// A source: its wave, and the voltage it is at a time.
enum { W_DC, W_AC, W_SQUARE, W_TRIANGLE, W_SAW, W_PULSE, W_NOISE, W_VAR };
struct Wave {
    int form = W_DC;
    double freq = 40, peak = 5, bias = 0, phase = 0, duty = 0.5, noise = 0;
    void read( Words& w, int& flags ) {
        form = w.count( W_DC ), freq = w.num( 40 ), peak = w.num( 5 ), bias = w.num( 0 ), phase = w.num( 0 ), duty = w.num( 0.5 );
        if ( flags & 2 )  // (his older files: a cosine)
            flags &= ~2, phase = PI / 2;
        if ( form == W_PULSE && !( flags & 4 ) )
            duty = 1 / ( 2 * PI );
        flagged( flags );
    }
    void flagged( int& flags ) const { flags = form == W_PULSE ? flags | 4 : flags & ~4; }  // (his writer: flag 4 says a pulse's duty is in the file)
    std::string dump( ) const { return std::to_string( form ) + " " + js( freq ) + " " + js( peak ) + " " + js( bias ) + " " + js( phase ) + " " + js( duty ); }
    double at( double t ) const {
        double w = 2 * PI * t * freq + phase, m = fmod( w, 2 * PI );
        switch ( form ) {
        case W_DC: return peak + bias;
        case W_AC: return sin( w ) * peak + bias;
        case W_SQUARE: return bias + ( m > 2 * PI * duty ? -peak : peak );
        case W_TRIANGLE: return bias + ( m < PI ? m * ( 2 / PI ) - 1 : 1 - ( m - PI ) * ( 2 / PI ) ) * peak;
        case W_SAW: return bias + m * ( peak / PI ) - peak;
        case W_PULSE: return m < 2 * PI * duty ? peak + bias : bias;
        case W_NOISE: return bias + noise * peak;
        case W_VAR: return freq;  // (a slider's source keeps its voltage where the others keep their frequency)
        }
        return 0;
    }
    bool steady( ) const { return form == W_DC || form == W_VAR; }
    void edit( Edit& e ) {
        e.pick( "Waveform", form, { "DC", "AC", "square", "triangle", "sawtooth", "pulse", "noise" } );
        e.num( form == W_DC ? "Voltage" : "Max voltage", peak, "V", -1e6, 1e6 );
        e.num( "Frequency", freq, "Hz", 1e-3, 1e9 );
        e.num( "DC offset", bias, "V", -1e6, 1e6 );
        e.num( "Phase", phase, "rad", 0, 2 * PI, true );
        e.num( "Duty cycle", duty, "", 0, 1, true );
    }
    void squiggle( View& v, double cx, double cy, double r ) const {  // the wave's shape, in a circle of r about a point
        uint32_t c = v.body( );
        double w = r * 0.6;
        if ( form == W_AC || form == W_NOISE ) {
            for ( int k = 0; k < 8; k++ )
                v.line( cx - w + 2 * w * k / 8, cy - w * 0.7 * sin( 2 * PI * k / 8 ), cx - w + 2 * w * ( k + 1 ) / 8, cy - w * 0.7 * sin( 2 * PI * ( k + 1 ) / 8 ), c );
        } else if ( form == W_SQUARE || form == W_PULSE ) {
            v.line( cx - w, cy + w * 0.6, cx - w, cy - w * 0.6, c ), v.line( cx - w, cy - w * 0.6, cx, cy - w * 0.6, c ), v.line( cx, cy - w * 0.6, cx, cy + w * 0.6, c ), v.line( cx, cy + w * 0.6, cx + w, cy + w * 0.6, c );
        } else if ( form == W_TRIANGLE ) {
            v.line( cx - w, cy, cx - w / 2, cy - w * 0.7, c ), v.line( cx - w / 2, cy - w * 0.7, cx + w / 2, cy + w * 0.7, c ), v.line( cx + w / 2, cy + w * 0.7, cx + w, cy, c );
        } else if ( form == W_SAW ) {
            v.line( cx - w, cy + w * 0.6, cx, cy - w * 0.6, c ), v.line( cx, cy - w * 0.6, cx, cy + w * 0.6, c ), v.line( cx, cy + w * 0.6, cx + w, cy - w * 0.6, c );
        }
    }
};

struct Voltage : Elm {  // two ends: the second is the wave above the first
    Wave w;
    const char* name( ) const override { return "source"; }
    int sources( ) const override { return 1; }
    void read( Words& words ) override { w.read( words, flags ); }
    void place( ) override { w.flagged( flags ); }
    std::string dump( ) const override { return w.dump( ); }
    void stamp( Sim& s ) override { s.stampV( node[ 0 ], node[ 1 ], vs, w.steady( ) ? w.at( 0 ) : 0 ); }
    void begin( Sim& s ) override {
        if ( w.form == W_NOISE )
            w.noise = s.random( ) * 2 - 1;
    }
    void step( Sim& s ) override {
        if ( !w.steady( ) )
            s.setV( vs, w.at( s.t ) );
    }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double power( ) const override { return -vd( ) * current; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        if ( w.form == W_DC ) {
            double l = leads( v, 8 );
            v.line( a.x( l, -10 ), a.y( l, -10 ), a.x( l, 10 ), a.y( l, 10 ), v.hue( volt[ 0 ] ) );
            v.line( a.x( l + 8, -16 ), a.y( l + 8, -16 ), a.x( l + 8, 16 ), a.y( l + 8, 16 ), v.hue( volt[ 1 ] ) );
            value( v, si( w.peak + w.bias, "V" ), 19 );
        } else {
            double l = leads( v, 34 );
            v.ring( a.x( l + 17 ), a.y( l + 17 ), 17, v.body( ) );
            w.squiggle( v, a.x( l + 17 ), a.y( l + 17 ), 17 );
            value( v, si( w.peak, "V" ), 20 );
        }
    }
    std::string info( ) const override { return std::string( "source " ) + si( volt[ 1 ] - volt[ 0 ], "V" ) + " " + si( current, "A" ) + ( w.steady( ) ? "" : " " + si( w.freq, "Hz" ) ); }
    void edit( Edit& e ) override { w.edit( e ); }
};

struct Rail : Elm {  // one end, the wave above ground. 172: one a slider sets, from its bias up to its peak
    Wave w;
    std::string slider;
    const char* name( ) const override { return type == "172" ? "slider rail" : "rail"; }
    int posts( ) const override { return 1; }
    int sources( ) const override { return 1; }
    bool grounded( int ) const override { return true; }
    void read( Words& words ) override {
        int clock = flags & 1;
        w.read( words, flags );
        flags |= clock;
        if ( type == "172" )
            slider = wordsIn( words.rest( ) ), w.form = W_VAR, w.freq = notch( w.freq );  // (his createSlider: whatever wave the file says. His older files say 6, which is noise now)
    }
    // His slider has a hundred places between the least and the most, and the voltage is the place it stands at: a file's 0.705 between 0.5 and 0.75 is
    // 0.7025 in his page (place 81: the division falls a hair short of 82 and he cuts it off).
    double notch( double v ) const {
        const double span = w.peak - w.bias;
        if ( span == 0 )
            return v;
        double place_ = trunc( ( v - w.bias ) * 100 / span );
        return ( place_ < 0 ? 0 : place_ > 100 ? 100 : place_ ) * span / 100 + w.bias;
    }
    void place( ) override {
        int clock = flags & 1;
        w.flagged( flags ), flags |= clock;
    }
    std::string dump( ) const override { return w.dump( ) + ( type == "172" ? " " + wordsOut( slider ) : "" ); }
    void stamp( Sim& s ) override { s.stampV( 0, node[ 0 ], vs, w.steady( ) ? w.at( 0 ) : 0 ); }
    void begin( Sim& s ) override {
        if ( w.form == W_NOISE )
            w.noise = s.random( ) * 2 - 1;
    }
    void step( Sim& s ) override {
        if ( !w.steady( ) )
            s.setV( vs, w.at( s.t ) );
    }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int ) const override { return current; }
    double power( ) const override { return -volt[ 0 ] * current; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        bool wave = !w.steady( );
        double stop = wave ? fmax( 0.0, a.len - 17 ) : a.len;
        v.lead( x, y, a.x( stop ), a.y( stop ), volt[ 0 ], -at );
        if ( wave ) {
            v.ring( a.x( stop + 17 ), a.y( stop + 17 ), 17, v.body( ) );
            if ( flags & 1 )
                v.word( a.x( stop + 17 ), a.y( stop + 17 ), "CLK", v.body( ) );
            else
                w.squiggle( v, a.x( stop + 17 ), a.y( stop + 17 ), 17 );
        } else {
            v.line( a.x( a.len, -8 ), a.y( a.len, -8 ), a.x( a.len, 8 ), a.y( a.len, 8 ), v.hue( volt[ 0 ] ) );
            if ( v.s >= 0.45 ) {
                double value = w.at( 0 );
                std::string text = ( value > 0 ? "+" : "" ) + si( value, "V" );
                v.word( a.x( a.len + 9 + ( fabs( a.ux ) > 0.5 ? Picture::wide( text ) / 2 / v.s : 0 ) ), a.y( a.len + 9 ), text, v.tint ? LIT : INK );
            }
        }
    }
    std::string info( ) const override { return std::string( type == "172" ? "slider " : "rail " ) + si( volt[ 0 ], "V" ) + " " + si( current, "A" ); }
    void edit( Edit& e ) override {
        if ( type == "172" )
            e.num( slider.empty( ) ? "Voltage" : slider.c_str( ), w.freq, "V", fmin( w.bias, w.peak ), fmax( w.bias, w.peak ), true ), e.num( "Least", w.bias, "V", -1e6, 1e6 ), e.num( "Most", w.peak, "V", -1e6, 1e6 );
        else
            w.edit( e );
    }
};

struct CurrentSource : Elm {
    double i = 0.01;
    const char* name( ) const override { return "current source"; }
    bool joins( int, int ) const override { return false; }
    void read( Words& w ) override { i = w.num( 0.01 ); }
    std::string dump( ) const override { return js( i ); }
    void stamp( Sim& s ) override { s.stampI( node[ 0 ], node[ 1 ], i ), current = i; }
    void solved( Sim& ) override { current = i; }
    double power( ) const override { return -vd( ) * current; }
    void draw( View& v ) const override {
        double l = leads( v, 26 );
        Axis a( { x, y }, { x2, y2 } );
        v.ring( a.x( l + 13 ), a.y( l + 13 ), 12, v.body( ) );
        v.line( a.x( l + 5 ), a.y( l + 5 ), a.x( l + 21 ), a.y( l + 21 ), v.body( ) );
        v.line( a.x( l + 21 ), a.y( l + 21 ), a.x( l + 15, 5 ), a.y( l + 15, 5 ), v.body( ) ), v.line( a.x( l + 21 ), a.y( l + 21 ), a.x( l + 15, -5 ), a.y( l + 15, -5 ), v.body( ) );
        value( v, si( i, "A" ), 15 );
    }
    std::string info( ) const override { return "I source " + si( i, "A" ) + " " + si( vd( ), "V" ); }
    void edit( Edit& e ) override { e.num( "Current", i, "A", -1e3, 1e3 ); }
};

struct Switch : Elm {  // one way: position 0 is shut (a source of no volts), 1 open
    int position = 0;
    bool momentary = false;
    const char* name( ) const override { return "switch"; }
    int sources( ) const override { return position == 0; }
    bool joins( int, int ) const override { return position == 0; }
    void read( Words& w ) override {
        std::string s = w.word( "0" );
        position = s == "true" ? 1 : s == "false" ? 0 : atoi( s.c_str( ) );
        momentary = w.word( "false" ) == "true";
    }
    std::string dump( ) const override { return std::to_string( position ) + ( momentary ? " true" : " false" ); }
    void stamp( Sim& s ) override {
        if ( position == 0 )
            s.stampV( node[ 0 ], node[ 1 ], vs, 0 );
    }
    void solved( Sim& s ) override { current = position == 0 ? s.cur( vs ) : 0; }
    bool tap( ) override { return position = !position, true; }
    void draw( View& v ) const override {
        double l = leads( v, 32 );
        Axis a( { x, y }, { x2, y2 } );
        double body = fmin( 32.0, a.len ), lift = position ? 16 : 0;
        v.line( a.x( l ), a.y( l ), a.x( l + body, lift ), a.y( l + body, lift ), v.tint ? LIT : RING );
    }
    std::string info( ) const override { return std::string( "switch " ) + ( position ? "open " + si( vd( ), "V" ) : "shut " + si( current, "A" ) ); }
};

struct Switch2 : Elm {  // two ways: the first post to one of two at the far end, 16 to either side
    int position = 0, link = 0, throws = 2, ways = 2;  // (ways: as the file counts them; only two are drawn and worked out here)
    bool momentary = false, counted = false;
    Pt far_[ 2 ];
    const char* name( ) const override { return "switch 2-way"; }
    int posts( ) const override { return 3; }
    Pt post( int n ) const override { return n == 0 ? Pt{ x, y } : far_[ n - 1 ]; }
    int sources( ) const override { return 1; }
    bool joins( int a, int b ) const override { return ( a == 0 && b == position + 1 ) || ( b == 0 && a == position + 1 ); }
    void place( ) override {
        Axis a( { x, y }, { x2, y2 } );
        far_[ 0 ] = a.grid( a.len, 16 ), far_[ 1 ] = a.grid( a.len, -16 );
    }
    void read( Words& w ) override {
        std::string s = w.word( "0" );
        position = s == "true" ? 1 : s == "false" ? 0 : atoi( s.c_str( ) );
        momentary = w.word( "false" ) == "true", link = w.count( 0 );
        if ( ( counted = w.more( ) ) )
            ways = w.count( 2 );
        position = position < 0 ? 0 : position > 1 ? 1 : position;  // (a third way, or his "centre off": not here; the nearer of the two)
    }
    std::string dump( ) const override { return std::to_string( position ) + ( momentary ? " true " : " false " ) + std::to_string( link ) + ( counted ? " " + std::to_string( ways ) : "" ); }
    void stamp( Sim& s ) override { s.stampV( node[ 0 ], node[ size_t( position + 1 ) ], vs, 0 ); }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int p ) const override { return p == 0 ? -current : p == position + 1 ? current : 0; }
    bool tap( ) override { return position = ( position + 1 ) % throws, true; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double l = fmax( 0.0, ( a.len - 32 ) / 2 ), body = fmin( 32.0, a.len );
        v.lead( x, y, a.x( l ), a.y( l ), volt[ 0 ], at );
        for ( int k = 0; k < 2; k++ ) {
            double side = k ? -16 : 16;
            v.lead( a.x( l + body, side ), a.y( l + body, side ), a.x( a.len, side ), a.y( a.len, side ), volt[ size_t( k + 1 ) ], k == position ? at : 0 );
        }
        double side = position ? -16 : 16;
        v.line( a.x( l ), a.y( l ), a.x( l + body, side ), a.y( l + body, side ), v.tint ? LIT : RING );
    }
    double away( double px, double py ) const override { return fmin( Elm::away( px, py ), fmin( hypot( px - far_[ 0 ].x, py - far_[ 0 ].y ), hypot( px - far_[ 1 ].x, py - far_[ 1 ].y ) ) ); }
    std::string info( ) const override { return "2-way switch " + si( current, "A" ); }
};

struct Diode : Elm {  // d; z a zener; 162 an LED, which also has a colour and the current it is full bright at
    // Flag 2: its model's name is in the file. Without (his older files): flag 1 and its drop at 1 A, a zener
    // then its voltage; written back the same way.
    Junction j;
    std::string model = "default";
    double fwdrop = 0.805904783, zvoltage = 5.6;
    double red = 1, green = 0, blue = 0, full = 0.01;
    bool zener( ) const { return type == "z"; }
    bool led( ) const { return type == "162"; }
    const char* name( ) const override { return zener( ) ? "zener" : led( ) ? "LED" : "diode"; }
    bool nonlinear( ) const override { return true; }
    void setup( ) {
        if ( flags & 2 )
            junctionFor( j, model );
        else
            j.drop( fwdrop, zener( ) ? zvoltage : 0 );
    }
    void read( Words& w ) override {
        model = zener( ) ? "default-zener" : led( ) ? "default-led" : "default";
        fwdrop = led( ) ? 2.1024259 : 0.805904783;
        if ( flags & 2 ) {
            if ( w.more( ) )
                model = unescaped( w.word( ) );
        } else {
            if ( flags & 1 )
                fwdrop = w.num( fwdrop );
            if ( zener( ) )
                zvoltage = w.num( 5.6 );
        }
        if ( led( ) && w.more( ) )
            red = w.num( 1 ), green = w.num( 0 ), blue = w.num( 0 ), full = w.num( 0.01 );
        auto share = []( double v ) { return v != v || v < 0 ? 0 : v > 1 ? 1 : v; };
        red = share( red ), green = share( green ), blue = share( blue ), full = full > 0 ? full : 0.01;
        setup( );
    }
    std::string dump( ) const override {
        std::string out = ( flags & 2 ) ? escaped( model ) : std::string( flags & 1 ? js( fwdrop ) : "" ) + ( zener( ) ? ( flags & 1 ? " " : "" ) + js( zvoltage ) : "" );
        if ( led( ) )
            out += ( out.empty( ) ? "" : " " ) + js( red ) + " " + js( green ) + " " + js( blue ) + " " + js( full );
        return out;
    }
    void reset( ) override { Elm::reset( ), j.last = 0; }
    void stamp( Sim& ) override {
        if ( j.scale == 0 )
            setup( );
    }
    void step( Sim& s ) override { j.step( s, node[ 0 ], node[ 1 ], volt[ 0 ] - volt[ 1 ] ); }
    void solved( Sim& ) override { current = j.current( volt[ 0 ] - volt[ 1 ] ); }
    void draw( View& v ) const override {
        double l = leads( v, 16 );
        Axis a( { x, y }, { x2, y2 } );
        uint32_t c0 = v.hue( volt[ 0 ] ), c1 = v.hue( volt[ 1 ] );
        v.line( a.x( l, -8 ), a.y( l, -8 ), a.x( l, 8 ), a.y( l, 8 ), c0 ), v.line( a.x( l, -8 ), a.y( l, -8 ), a.x( l + 16 ), a.y( l + 16 ), c0 ), v.line( a.x( l, 8 ), a.y( l, 8 ), a.x( l + 16 ), a.y( l + 16 ), c0 );
        v.line( a.x( l + 16, -8 ), a.y( l + 16, -8 ), a.x( l + 16, 8 ), a.y( l + 16, 8 ), c1 );
        if ( zener( ) )
            v.line( a.x( l + 16, 8 ), a.y( l + 16, 8 ), a.x( l + 12, 11 ), a.y( l + 12, 11 ), c1 ), v.line( a.x( l + 16, -8 ), a.y( l + 16, -8 ), a.x( l + 20, -11 ), a.y( l + 20, -11 ), c1 );
        if ( led( ) ) {  // its light: a ring round it, as bright as its current says (his rule: full at its current, a fifth less for each e-fold under it)
            double w = current / full, share = w > 0 ? fmin( 1.0, fmax( 0.0, 1 + 0.2 * log( w ) ) ) : 0;
            uint32_t lit = rgb( int( 255 * red * share ), int( 255 * green * share ), int( 255 * blue * share ) );
            v.ring( a.x( l + 8 ), a.y( l + 8 ), 13, v.tint ? LIT : share > 0.3 ? lit : 0x505050 );
        }
    }
    std::string info( ) const override { return std::string( name( ) ) + " " + si( vd( ), "V" ) + " " + si( current, "A" ); }
    void edit( Edit& e ) override {
        std::vector<std::string> names;
        int at = -1;
        if ( !( flags & 2 ) )
            names.push_back( "(by its drop)" ), at = 0;
        for ( const DiodeModel& d : DIODES )
            names.push_back( d.name );
        for ( auto& m : extraDiodes( ) )
            names.push_back( m.first );
        for ( size_t k = 0; k < names.size( ) && ( flags & 2 ); k++ )
            if ( names[ k ] == model )
                at = int( k );
        if ( at < 0 )
            names.push_back( model ), at = int( names.size( ) ) - 1;
        int was = at;
        e.pick( "Model", at, names );
        if ( at != was && names[ size_t( at ) ] != "(by its drop)" )
            model = names[ size_t( at ) ], flags |= 2, setup( );
        if ( !( flags & 2 ) ) {
            double before = fwdrop, zbefore = zvoltage;
            e.num( "Drop at 1 A", fwdrop, "V", 0.05, 10 );
            if ( zener( ) )
                e.num( "Zener voltage", zvoltage, "V", 0.1, 1000 );
            if ( before != fwdrop || zbefore != zvoltage )
                flags |= 1, setup( );
        }
        if ( led( ) )
            e.num( "Red", red, "", 0, 1, true ), e.num( "Green", green, "", 0, 1, true ), e.num( "Blue", blue, "", 0, 1, true ), e.num( "Full bright at", full, "A", 1e-6, 10 );
    }
};

struct Transistor : Elm {  // post 0 the base; the collector and the emitter at the far end, 16 to either side
    int pnp = 1;
    double beta = 100, lastvbe = 0, lastvbc = 0, ic = 0, ie = 0, ib = 0;
    Pt coll, emit;
    static constexpr double LEAK = 1e-13, RGAIN = 0.5;
    const char* name( ) const override { return pnp > 0 ? "NPN" : "PNP"; }
    int posts( ) const override { return 3; }
    Pt post( int n ) const override { return n == 0 ? Pt{ x, y } : n == 1 ? coll : emit; }
    bool nonlinear( ) const override { return true; }
    void place( ) override {
        Axis a( { x, y }, { x2, y2 } );
        double side = 16 * pnp * dsign( x, y, x2, y2 ) * ( flags & 1 ? -1 : 1 );
        coll = a.grid( a.len, side ), emit = a.grid( a.len, -side );
    }
    void read( Words& w ) override { pnp = w.count( 1 ) < 0 ? -1 : 1, lastvbc = w.num( 0 ), lastvbe = w.num( 0 ), beta = w.num( 100 ); }  // (base to collector first, then base to emitter: his order)
    void restore( ) override { volt[ 0 ] = 0, volt[ 1 ] = -lastvbc, volt[ 2 ] = -lastvbe; }
    std::string dump( ) const override { return std::to_string( pnp ) + " " + js( volt.size( ) > 2 ? volt[ 0 ] - volt[ 1 ] : lastvbc ) + " " + js( volt.size( ) > 2 ? volt[ 0 ] - volt[ 2 ] : lastvbe ) + " " + js( beta ); }
    void reset( ) override { Elm::reset( ), lastvbe = lastvbc = ic = ie = ib = 0; }
    static double limit( Sim& s, double now, double old ) {
        static const double crit = VT * log( VT / ( sqrt( 2.0 ) * LEAK ) );
        if ( now > crit && fabs( now - old ) > 2 * VT ) {
            if ( old > 0 ) {
                double arg = 1 + ( now - old ) / VT;
                now = arg > 0 ? old + VT * log( arg ) : crit;
            } else {
                now = VT * log( now / VT );
            }
            s.converged = false;
        }
        return now;
    }
    // His TransistorElm.doStep (Spice's bjtload.c) with his model as it comes: no roll-off, no Early effect, a reverse gain of 1. The same two junctions
    // back to back as Ebers and Moll's, and with them his 1 pS across each (it is what a base that nothing drives floats on), more when the sum will not settle.
    void step( Sim& s ) override {
        double vbc = volt[ 0 ] - volt[ 1 ], vbe = volt[ 0 ] - volt[ 2 ];
        if ( fabs( vbc - lastvbc ) > 0.01 || fabs( vbe - lastvbe ) > 0.01 )
            s.converged = false;
        const double gmin = s.goes > 100 ? fmin( 0.1, exp( -9 * log( 10.0 ) * ( 1 - s.goes / 300.0 ) ) ) : 1e-12;
        vbc = pnp * limit( s, pnp * vbc, pnp * lastvbc ), vbe = pnp * limit( s, pnp * vbe, pnp * lastvbe );
        lastvbc = vbc, lastvbe = vbe;
        auto junction = [ & ]( double v, double& c, double& g ) {  // a junction's current and its slope, forward (v over 0) or blocking
            if ( v > -5 * VT ) {
                const double e = exp( v / VT );
                c = LEAK * ( e - 1 ) + gmin * v, g = LEAK * e / VT + gmin;
            } else {
                g = -LEAK / v + gmin, c = g * v;
            }
        };
        const double tbe = pnp * vbe, tbc = pnp * vbc, betaR = RGAIN / ( 1 - RGAIN );
        double cbe, gbe, cbc, gbc;
        junction( tbe, cbe, gbe ), junction( tbc, cbc, gbc );
        const double cc = cbe - cbc - cbc / betaR, cb = cbe / beta + cbc / betaR;
        ic = pnp * cc, ib = pnp * cb, ie = pnp * ( -cc - cb );
        const double gpi = gbe / beta, gmu = gbc / betaR, go = gbc, gm = gbe - go;
        const double ceqbe = pnp * ( cc + cb - tbe * ( gm + go + gpi ) + tbc * go ), ceqbc = pnp * ( -cc + tbe * ( gm + go ) - tbc * ( gmu + go ) );
        int b = node[ 0 ], c = node[ 1 ], e = node[ 2 ];
        s.stampM( c, c, gmu + go ), s.stampM( c, b, -gmu + gm ), s.stampM( c, e, -gm - go );
        s.stampM( b, b, gpi + gmu ), s.stampM( b, e, -gpi ), s.stampM( b, c, -gmu );
        s.stampM( e, b, -gpi - gm ), s.stampM( e, c, -go ), s.stampM( e, e, gpi + gm + go );
        s.stampB( b, -ceqbe - ceqbc ), s.stampB( c, ceqbc ), s.stampB( e, ceqbe );
    }
    void solved( Sim& ) override { current = ic; }
    double into( int p ) const override { return p == 0 ? -ib : p == 1 ? -ic : -ie; }
    double power( ) const override { return ( volt[ 0 ] - volt[ 2 ] ) * ib + ( volt[ 1 ] - volt[ 2 ] ) * ic; }
    double scopeV( ) const override { return volt[ 1 ] - volt[ 2 ]; }
    int scopeValue( ) const override { return 6; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double bar = fmax( 0.0, a.len - 16 ), sc = ( coll.x - a.x( a.len ) ) * a.gx + ( coll.y - a.y( a.len ) ) * a.gy > 0 ? 1 : -1;
        v.lead( x, y, a.x( bar ), a.y( bar ), volt[ 0 ], at );
        v.line( a.x( bar, -12 ), a.y( bar, -12 ), a.x( bar, 12 ), a.y( bar, 12 ), v.hue( volt[ 0 ] ) );
        v.lead( a.x( bar, 6 * sc ), a.y( bar, 6 * sc ), coll.x, coll.y, volt[ 1 ], 0 );
        v.lead( a.x( bar, -6 * sc ), a.y( bar, -6 * sc ), emit.x, emit.y, volt[ 2 ], 0 );
        double ex = pnp > 0 ? a.x( bar + 12, -13.5 * sc ) : a.x( bar + 4, -8.5 * sc ), ey = pnp > 0 ? a.y( bar + 12, -13.5 * sc ) : a.y( bar + 4, -8.5 * sc );  // the emitter's arrowhead: out of an NPN, into a PNP
        if ( v.s >= 0.45 )
            v.ring( ex, ey, 2.5, v.tint ? LIT : RING );
        else
            v.p->dot( v.X( ex ), v.Y( ey ), v.tint ? LIT : RING );
    }
    double away( double px, double py ) const override { return fmin( Elm::away( px, py ), fmin( hypot( px - coll.x, py - coll.y ), hypot( px - emit.x, py - emit.y ) ) ); }
    std::string info( ) const override { return std::string( name( ) ) + " Ic" + si( ic, "A" ) + " Ib" + si( ib, "A" ) + " " + si( volt[ 1 ] - volt[ 2 ], "V" ); }
    void edit( Edit& e ) override { e.num( "Beta", beta, "", 1, 1e5 ), e.flag( "Swap E and C", flags, 1 ); }
};

struct Mosfet : Elm {  // post 0 the gate; source and drain at the far end. j: a JFET, a junction from its gate
    int pnp = 1;
    double vt = 1.5, beta = 0.02, lastv1 = 0, lastv2 = 0, ids = 0, gateI = 0;
    int mode = 0;
    Pt src, drn;
    Junction gate;
    bool jfet( ) const { return type == "j"; }
    const char* name( ) const override { return jfet( ) ? ( pnp > 0 ? "N-JFET" : "P-JFET" ) : pnp > 0 ? "N-MOSFET" : "P-MOSFET"; }
    int posts( ) const override { return 3; }
    Pt post( int n ) const override { return n == 0 ? Pt{ x, y } : n == 1 ? src : drn; }
    bool nonlinear( ) const override { return true; }
    bool joins( int a, int b ) const override { return jfet( ) || ( a != 0 && b != 0 ); }
    void place( ) override {
        pnp = ( flags & 1 ) ? -1 : 1;
        Axis a( { x, y }, { x2, y2 } );
        double side = 16 * dsign( x, y, x2, y2 ) * ( !jfet( ) && ( flags & 8 ) ? -1 : 1 );
        src = a.grid( a.len, -side ), drn = a.grid( a.len, side );
    }
    void read( Words& w ) override {
        pnp = ( flags & 1 ) ? -1 : 1;
        vt = w.num( jfet( ) ? -4 : 1.5 ), beta = w.num( jfet( ) ? 0.00125 : 0.02 );
        gate.set( DIODES[ 0 ].is, DIODES[ 0 ].emission );
    }
    std::string dump( ) const override { return js( vt ) + " " + js( beta ); }
    void reset( ) override { Elm::reset( ), lastv1 = lastv2 = ids = 0, gate.last = 0; }
    void stamp( Sim& ) override {
        if ( gate.scale == 0 )
            gate.set( DIODES[ 0 ].is, DIODES[ 0 ].emission );
    }
    void step( Sim& s ) override {
        double v[ 3 ] = { volt[ 0 ], volt[ 1 ], volt[ 2 ] };
        v[ 1 ] = v[ 1 ] > lastv1 + 0.5 ? lastv1 + 0.5 : v[ 1 ] < lastv1 - 0.5 ? lastv1 - 0.5 : v[ 1 ];  // a step no further than half a volt
        v[ 2 ] = v[ 2 ] > lastv2 + 0.5 ? lastv2 + 0.5 : v[ 2 ] < lastv2 - 0.5 ? lastv2 - 0.5 : v[ 2 ];
        int source = 1, drain = 2;
        if ( pnp * v[ 1 ] > pnp * v[ 2 ] )
            source = 2, drain = 1;
        double vgs = v[ 0 ] - v[ source ], vds = v[ drain ] - v[ source ];
        if ( fabs( lastv1 - v[ 1 ] ) > 0.01 || fabs( lastv2 - v[ 2 ] ) > 0.01 )
            s.converged = false;
        lastv1 = v[ 1 ], lastv2 = v[ 2 ];
        double realvgs = vgs, realvds = vds, gm = 0, gds = 0;
        vgs *= pnp, vds *= pnp;
        if ( vgs < vt ) {  // off: all but
            gds = 1e-8, ids = vds * gds, mode = 0;
        } else if ( vds < vgs - vt ) {  // a resistor the gate sets
            ids = beta * ( ( vgs - vt ) * vds - vds * vds * 0.5 ), gm = beta * vds, gds = beta * ( vgs - vds - vt ), mode = 1;
        } else {  // full: a current the gate sets
            gm = beta * ( vgs - vt ), gds = 1e-8, ids = 0.5 * beta * ( vgs - vt ) * ( vgs - vt ) + ( vds - ( vgs - vt ) ) * gds, mode = 2;
        }
        double rs = -pnp * ids + gds * realvds + gm * realvgs;
        int g = node[ 0 ], sn = node[ size_t( source ) ], dn = node[ size_t( drain ) ];
        s.stampM( dn, dn, gds ), s.stampM( dn, sn, -gds - gm ), s.stampM( dn, g, gm );
        s.stampM( sn, dn, -gds ), s.stampM( sn, sn, gds + gm ), s.stampM( sn, g, -gm );
        s.stampB( dn, rs ), s.stampB( sn, -rs );
        if ( ( source == 2 && pnp == 1 ) || ( source == 1 && pnp == -1 ) )
            ids = -ids;
        if ( jfet( ) ) {  // its gate is a junction to the source
            if ( pnp > 0 )
                gate.step( s, node[ 0 ], node[ 1 ], volt[ 0 ] - volt[ 1 ] );
            else
                gate.step( s, node[ 1 ], node[ 0 ], volt[ 1 ] - volt[ 0 ] );
        }
    }
    void solved( Sim& ) override {
        current = ids;
        gateI = jfet( ) ? pnp * gate.current( pnp * ( volt[ 0 ] - volt[ 1 ] ) ) : 0;
    }
    double into( int p ) const override { return p == 0 ? -gateI : p == 1 ? ids + gateI : -ids; }
    double power( ) const override { return ids * ( volt[ 2 ] - volt[ 1 ] ); }
    double scopeV( ) const override { return volt[ 2 ] - volt[ 1 ]; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double chan = fmax( 0.0, a.len - 16 ), plate = fmax( 0.0, a.len - 22 ), sd = ( drn.x - a.x( a.len ) ) * a.gx + ( drn.y - a.y( a.len ) ) * a.gy > 0 ? 1 : -1;
        v.lead( x, y, a.x( jfet( ) ? chan : plate ), a.y( jfet( ) ? chan : plate ), volt[ 0 ], 0 );
        if ( !jfet( ) )
            v.line( a.x( plate, -12 ), a.y( plate, -12 ), a.x( plate, 12 ), a.y( plate, 12 ), v.hue( volt[ 0 ] ) );
        v.line( a.x( chan, -16 ), a.y( chan, -16 ), a.x( chan, 16 ), a.y( chan, 16 ), v.hue( ( volt[ 1 ] + volt[ 2 ] ) / 2 ) );
        v.lead( a.x( chan, 16 * sd ), a.y( chan, 16 * sd ), drn.x, drn.y, volt[ 2 ], -at * sd );
        v.lead( a.x( chan, -16 * sd ), a.y( chan, -16 * sd ), src.x, src.y, volt[ 1 ], at * sd );
        if ( pnp < 0 )  // a P part: a ring at its gate
            v.ring( a.x( ( jfet( ) ? chan : plate ) - 4 ), a.y( ( jfet( ) ? chan : plate ) - 4 ), 3, v.body( ) );
    }
    double away( double px, double py ) const override { return fmin( Elm::away( px, py ), fmin( hypot( px - src.x, py - src.y ), hypot( px - drn.x, py - drn.y ) ) ); }
    std::string info( ) const override { return std::string( pnp > 0 ? "N" : "P" ) + ( jfet( ) ? "JFET " : "MOS " ) + si( ids, "A" ) + " g" + si( volt[ 0 ] - volt[ 1 ], "V" ) + " d" + si( volt[ 2 ] - volt[ 1 ], "V" ); }
    void edit( Edit& e ) override { e.num( "Threshold", vt, "V", -100, 100 ), e.num( "Beta", beta, "", 1e-6, 1e3 ); }
};

struct OpAmp : Elm {  // posts 0 and 1 the two inputs at the near end (0 the minus), 2 the output at the far end
    double maxOut = 15, minOut = -15, gbw = 1e6, gain = 100000, lastvd = 0, kept[ 2 ] = { 0, 0 };
    Pt in[ 2 ];
    void restore( ) override { volt[ 0 ] = kept[ 0 ], volt[ 1 ] = kept[ 1 ]; }
    const char* name( ) const override { return "op-amp"; }
    int posts( ) const override { return 3; }
    Pt post( int n ) const override { return n < 2 ? in[ n ] : Pt{ x2, y2 }; }
    int sources( ) const override { return 1; }
    bool nonlinear( ) const override { return true; }
    bool joins( int, int ) const override { return false; }
    bool grounded( int p ) const override { return p == 2; }
    double half( ) const { return ( flags & 2 ) ? 8 : 16; }
    void place( ) override {
        Axis a( { x, y }, { x2, y2 } );
        double hs = half( ) * dsign( x, y, x2, y2 ) * ( flags & 1 ? -1 : 1 );
        in[ 0 ] = a.grid( 0, hs ), in[ 1 ] = a.grid( 0, -hs );
    }
    void read( Words& w ) override {
        maxOut = w.num( 15 ), minOut = w.num( -15 ), gbw = w.num( 1e6 );
        kept[ 0 ] = w.num( 0 ), kept[ 1 ] = w.num( 0 );  // (the inputs' voltages: the circuit's state)
        gain = ( flags & 8 ) ? w.num( 100000 ) : ( flags & 4 ) ? 1000 : 100000;
        flags |= 8;
    }
    std::string dump( ) const override { return js( maxOut ) + " " + js( minOut ) + " " + js( gbw ) + " " + js( volt.size( ) > 1 ? volt[ 0 ] : 0 ) + " " + js( volt.size( ) > 1 ? volt[ 1 ] : 0 ) + " " + js( gain ); }
    void reset( ) override { Elm::reset( ), lastvd = 0; }
    void stamp( Sim& s ) override { s.stampM( node[ 2 ], s.nodes + vs, 1 ); }
    void step( Sim& s ) override {  // out = gain (plus - minus), flat past either rail
        double vd = volt[ 1 ] - volt[ 0 ];
        if ( fabs( lastvd - vd ) > 0.1 )
            s.converged = false;
        else if ( volt[ 2 ] > maxOut + 0.1 || volt[ 2 ] < minOut - 0.1 )
            s.converged = false;
        double x = 0, dx;
        if ( vd >= maxOut / gain && ( lastvd >= 0 || s.random( ) < 0.25 ) )
            dx = 1e-4, x = maxOut - dx * maxOut / gain;
        else if ( vd <= minOut / gain && ( lastvd <= 0 || s.random( ) < 0.25 ) )
            dx = 1e-4, x = minOut - dx * minOut / gain;
        else
            dx = gain;
        int vn = s.nodes + vs;
        s.stampM( vn, node[ 0 ], dx ), s.stampM( vn, node[ 1 ], -dx ), s.stampM( vn, node[ 2 ], 1 ), s.stampB( vn, x );
        lastvd = vd;
    }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int p ) const override { return p == 2 ? -current : 0; }
    double power( ) const override { return volt[ 2 ] * current; }
    double scopeV( ) const override { return volt[ 2 ] - volt[ 1 ]; }  // (his: the output over the plus input)
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double hs = half( ), ww = fmin( ( flags & 2 ) ? 13.0 : 26.0, a.len / 2 ), l = a.len / 2 - ww, sign = ( in[ 0 ].x - x ) * a.gx + ( in[ 0 ].y - y ) * a.gy > 0 ? 1 : -1;
        v.lead( in[ 0 ].x, in[ 0 ].y, a.x( l, hs * sign ), a.y( l, hs * sign ), volt[ 0 ], 0 );
        v.lead( in[ 1 ].x, in[ 1 ].y, a.x( l, -hs * sign ), a.y( l, -hs * sign ), volt[ 1 ], 0 );
        v.lead( a.x( l + 2 * ww ), a.y( l + 2 * ww ), x2, y2, volt[ 2 ], -at );
        uint32_t c = v.body( );
        v.line( a.x( l, 2 * hs ), a.y( l, 2 * hs ), a.x( l, -2 * hs ), a.y( l, -2 * hs ), c ), v.line( a.x( l, 2 * hs ), a.y( l, 2 * hs ), a.x( l + 2 * ww ), a.y( l + 2 * ww ), c ), v.line( a.x( l, -2 * hs ), a.y( l, -2 * hs ), a.x( l + 2 * ww ), a.y( l + 2 * ww ), c );
        if ( v.s >= 0.45 )
            v.word( a.x( l + 7, hs * sign ), a.y( l + 7, hs * sign ), "-", c ), v.word( a.x( l + 7, -hs * sign ), a.y( l + 7, -hs * sign ), "+", c );
        else
            v.p->dot( v.X( a.x( l + 5, -hs * sign ) ), v.Y( a.y( l + 5, -hs * sign ) ), v.tint ? LIT : RING );  // (small: a dot at the plus)
    }
    double away( double px, double py ) const override { return fmin( Elm::away( px, py ), fmin( hypot( px - in[ 0 ].x, py - in[ 0 ].y ), hypot( px - in[ 1 ].x, py - in[ 1 ].y ) ) ); }
    std::string info( ) const override { return "op-amp " + si( volt[ 2 ], "V" ) + " +" + si( volt[ 1 ], "V" ) + " -" + si( volt[ 0 ], "V" ); }
    void edit( Edit& e ) override { e.num( "Max output", maxOut, "V", -1e3, 1e3 ), e.num( "Min output", minOut, "V", -1e3, 1e3 ), e.num( "Gain", gain, "", 1, 1e9 ), e.flag( "Swap inputs", flags, 1 ); }
};

struct Text : Elm {  // flag 4: its words are escaped (his newer files); without: plain words, as every version of his reads
    int size = 24;
    std::string words = "hello";
    const char* name( ) const override { return "text"; }
    int posts( ) const override { return 0; }
    void read( Words& w ) override {
        size = w.count( 24 );
        words = ( flags & 4 ) ? unescaped( w.word( ) ) : wordsIn( w.rest( ) );
    }
    std::string dump( ) const override { return std::to_string( size ) + " " + ( ( flags & 4 ) ? escaped( words ) : wordsOut( words ) ); }
    void draw( View& v ) const override {
        if ( v.s < 0.3 && !v.tint )
            return void( v.p->dot( v.X( x ), v.Y( y ), INK ) );
        int row = 0;
        size_t i = 0;
        while ( i <= words.size( ) ) {
            size_t j = words.find( '\n', i );
            j = j == std::string::npos ? words.size( ) : j;
            v.p->text( v.X( x ), v.Y( y ) - 5 + row++ * 7, words.substr( i, j - i ), v.tint ? LIT : INK );
            i = j + 1;
        }
    }
    double away( double px, double py ) const override { return px >= x - 4 && px <= x + 4 * double( words.size( ) ) * 4 && fabs( py - y ) < 12 ? 0 : hypot( px - x, py - y ); }
    std::string info( ) const override { return words; }
    void edit( Edit& e ) override { e.text( "Text", words ); }
};

struct Output : Elm {  // O: the voltage at its post, written at its other end. p: the voltage between its two ends
    const char* name( ) const override { return type == "p" ? "voltmeter" : "output"; }
    int posts( ) const override { return type == "p" ? 2 : 1; }
    bool joins( int, int ) const override { return false; }
    double into( int ) const override { return 0; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double reads = type == "p" ? volt[ 0 ] - volt[ 1 ] : volt[ 0 ];
        std::string text = si( reads, "V" );
        if ( type == "p" ) {
            double gap = fmin( a.len, 8 + Picture::wide( text ) / v.s );
            v.line( x, y, a.x( ( a.len - gap ) / 2 ), a.y( ( a.len - gap ) / 2 ), v.hue( volt[ 0 ] ) ), v.line( a.x( ( a.len + gap ) / 2 ), a.y( ( a.len + gap ) / 2 ), x2, y2, v.hue( volt[ 1 ] ) );
            v.word( a.x( a.len / 2 ), a.y( a.len / 2 ), text, v.tint ? LIT : RING );
        } else {
            v.line( x, y, a.x( fmax( 0.0, a.len - 4 ) ), a.y( fmax( 0.0, a.len - 4 ) ), v.hue( volt[ 0 ] ) );
            v.word( a.x( a.len + ( fabs( a.ux ) > 0.5 ? Picture::wide( text ) / 2 / v.s : 0 ) ), a.y( a.len + ( fabs( a.uy ) > 0.5 ? 5 / v.s : 0 ) ), text, v.tint ? LIT : RING );
        }
    }
    std::string info( ) const override { return std::string( name( ) ) + " " + si( type == "p" ? volt[ 0 ] - volt[ 1 ] : volt[ 0 ], "V" ); }
};

struct LogicInput : Elm {  // L: a rail a touch turns over, low or high. Flag 1 (his "ternary"): of three levels, 0, 1 and 2, the middle one half way
    int position = 0;
    bool ternary( ) const { return flags & 1; }
    double level( ) const { return ternary( ) ? lo + position * ( hi - lo ) * 0.5 : position ? hi : lo; }
    const char* says( ) const { return flags & 3 ? ( position == 0 ? "0" : position == 1 ? "1" : "2" ) : position ? "H" : "L"; }
    bool momentary = false;
    double hi = 5, lo = 0;
    const char* name( ) const override { return "logic input"; }
    int posts( ) const override { return 1; }
    int sources( ) const override { return 1; }
    bool grounded( int ) const override { return true; }
    void read( Words& w ) override {
        std::string s = w.word( "0" );
        position = s == "true" ? 0 : s == "false" ? 1 : atoi( s.c_str( ) );
        momentary = w.word( "false" ) == "true", hi = w.num( 5 ), lo = w.num( 0 );
    }
    std::string dump( ) const override { return std::to_string( position ) + ( momentary ? " true " : " false " ) + js( hi ) + " " + js( lo ); }
    void stamp( Sim& s ) override { s.stampV( 0, node[ 0 ], vs, level( ) ); }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int ) const override { return current; }
    bool tap( ) override { return position = ( position + 1 ) % ( ternary( ) ? 3 : 2 ), true; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        v.lead( x, y, a.x( fmax( 0.0, a.len - 12 ) ), a.y( fmax( 0.0, a.len - 12 ) ), volt[ 0 ], -at );
        v.word( x2, y2, says( ), v.tint ? LIT : position ? RING : INK );
        if ( v.s >= 0.45 )
            v.ring( x2, y2, 9, v.body( ) );
    }
    std::string info( ) const override { return std::string( "input " ) + ( flags & 3 ? says( ) : position ? "high" : "low" ) + " " + si( volt[ 0 ], "V" ); }
    void edit( Edit& e ) override { e.num( "High voltage", hi, "V", -100, 100 ), e.num( "Low voltage", lo, "V", -100, 100 ); }
};

struct LogicOutput : Elm {  // M: says H or L by the voltage at its post (flag 2: 0 or 1; flag 1, his "ternary": 0, 1 or 2, over a half and over one and a half of the threshold)
    double threshold = 2.5;
    const char* says( ) const {
        if ( flags & 1 )
            return volt[ 0 ] > threshold * 1.5 ? "2" : volt[ 0 ] > threshold * 0.5 ? "1" : "0";
        return volt[ 0 ] < threshold ? ( flags & 2 ? "0" : "L" ) : ( flags & 2 ? "1" : "H" );
    }
    const char* name( ) const override { return "logic output"; }
    int posts( ) const override { return 1; }
    double into( int ) const override { return 0; }
    void read( Words& w ) override { threshold = w.num( 2.5 ); }
    std::string dump( ) const override { return js( threshold ); }
    void stamp( Sim& s ) override {
        if ( flags & 4 )
            s.stampR( node[ 0 ], 0, 1e6 );
    }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        bool high = volt[ 0 ] >= threshold;
        v.line( x, y, a.x( fmax( 0.0, a.len - 12 ) ), a.y( fmax( 0.0, a.len - 12 ) ), v.hue( volt[ 0 ] ) );
        v.word( x2, y2, says( ), v.tint ? LIT : high ? RING : INK );
    }
    std::string info( ) const override { return std::string( "output " ) + ( volt[ 0 ] >= threshold ? "high " : "low " ) + si( volt[ 0 ], "V" ); }
    void edit( Edit& e ) override { e.num( "Threshold", threshold, "V", -100, 100 ); }
};

// A gate: inputs at the near end, 16 apart about the middle (none in the middle of an even number), the output
// at the far end, a source to ground that is high or low by what the inputs were a step ago. I: one input.
struct Gate : Elm {
    int inputs = 2;
    double high = 5, slew = 0.5;
    bool last = false, begun = false;
    int chase = 0;
    std::vector<Pt> ins;
    int kind( ) const { return type == "I" ? 0 : type == "431" ? 6 : atoi( type.c_str( ) ) - 149; }  // 0 not, 1 and, 2 nand, 3 or, 4 nor, 5 xor, 6 xnor
    bool inverting( ) const { return kind( ) == 0 || kind( ) == 2 || kind( ) == 4 || kind( ) == 6; }
    const char* name( ) const override {
        static const char* const N[] = { "inverter", "AND gate", "NAND gate", "OR gate", "NOR gate", "XOR gate", "XNOR gate" };
        return N[ kind( ) < 0 || kind( ) > 6 ? 1 : kind( ) ];
    }
    int count( ) const { return kind( ) == 0 ? 1 : inputs; }
    int posts( ) const override { return count( ) + 1; }
    Pt post( int n ) const override { return n < count( ) && n < int( ins.size( ) ) ? ins[ size_t( n ) ] : Pt{ x2, y2 }; }
    int sources( ) const override { return 1; }
    bool joins( int, int ) const override { return false; }
    bool grounded( int p ) const override { return p == count( ); }
    void place( ) override {
        Axis a( { x, y }, { x2, y2 } );
        ins.clear( );
        if ( kind( ) == 0 )
            return ins.push_back( { x, y } );
        int i0 = -inputs / 2;
        for ( int k = 0; k < inputs; k++, i0++ ) {
            if ( i0 == 0 && !( inputs & 1 ) )
                i0++;
            ins.push_back( a.grid( 0, ( flags & 1 ? 8 : 16 ) * i0 ) );
        }
    }
    void read( Words& w ) override {
        if ( kind( ) == 0 )
            slew = w.num( 0.5 ), high = w.num( 5 );
        else
            inputs = w.count( 2 ), last = w.num( 0 ) > 2.5, high = w.num( 5 );
        inputs = inputs < 1 ? 1 : inputs > 8 ? 8 : inputs;
    }
    std::string dump( ) const override { return kind( ) == 0 ? js( slew ) + " " + js( high ) : std::to_string( inputs ) + " " + js( volt.empty( ) ? 0 : volt[ size_t( count( ) ) ] ) + " " + js( high ); }
    void reset( ) override { Elm::reset( ), begun = false, chase = 0; }
    void restore( ) override { volt[ size_t( count( ) ) ] = kind( ) == 0 ? 0 : last ? high : 0; }
    void stamp( Sim& s ) override { s.stampV( 0, node[ size_t( count( ) ) ], vs, 0 ); }
    void step( Sim& s ) override {
        int on = 0;
        for ( int k = 0; k < count( ); k++ )
            on += volt[ size_t( k ) ] > high * 0.5;
        bool f = kind( ) == 0 ? on == 0 : kind( ) <= 2 ? on == count( ) : kind( ) <= 4 ? on > 0 : ( on & 1 );
        if ( kind( ) == 2 || kind( ) == 4 || kind( ) == 6 )
            f = !f;
        if ( !begun && kind( ) != 0 ) {  // the first step: as the file left it (nothing has a voltage yet to go by)
            f = last, begun = true;
        } else if ( f != last && kind( ) != 0 ) {  // turned over step after step: two gates chasing each other. Fifty of that, and the dice part them (his way)
            if ( chase++ > 50 )
                chase = 0, f = s.random( ) < 0.5;
        } else {
            chase = 0;
        }
        last = f;
        double out = f ? high : 0;
        if ( kind( ) == 0 ) {  // the inverter's output moves no faster than its slew rate, in volts a nanosecond
            double was = volt[ 1 ], most = slew * s.h * 1e9;
            out = out > was + most ? was + most : out < was - most ? was - most : out;
        }
        s.setV( vs, out );
    }
    void solved( Sim& s ) override { current = s.cur( vs ); }
    double into( int p ) const override { return p == count( ) ? current : 0; }
    double scopeV( ) const override { return volt[ size_t( count( ) ) ]; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        double ww = fmin( kind( ) == 0 ? 16.0 : ( flags & 1 ) ? 14.0 : 28.0, a.len / 2 ), l = a.len / 2 - ww, hs = kind( ) == 0 ? 10 : ( ( flags & 1 ) ? 7 : 14 ) * ( count( ) / 2 + 1 ) * 0.8, bubble = inverting( ) ? 6 : 0;
        uint32_t c = v.body( );
        for ( int k = 0; k < count( ); k++ ) {
            double across = kind( ) == 0 ? 0 : ( ins[ size_t( k ) ].x - x ) * a.gx + ( ins[ size_t( k ) ].y - y ) * a.gy;
            v.lead( ins[ size_t( k ) ].x, ins[ size_t( k ) ].y, a.x( l, across ), a.y( l, across ), volt[ size_t( k ) ], 0 );
        }
        v.lead( a.x( l + 2 * ww + bubble ), a.y( l + 2 * ww + bubble ), x2, y2, volt[ size_t( count( ) ) ], -at );
        double tip = l + 2 * ww;
        if ( kind( ) == 0 ) {
            v.line( a.x( l, hs ), a.y( l, hs ), a.x( l, -hs ), a.y( l, -hs ), c ), v.line( a.x( l, hs ), a.y( l, hs ), a.x( tip ), a.y( tip ), c ), v.line( a.x( l, -hs ), a.y( l, -hs ), a.x( tip ), a.y( tip ), c );
        } else if ( kind( ) <= 2 ) {  // AND: a flat back, a round front
            v.line( a.x( l, hs ), a.y( l, hs ), a.x( l, -hs ), a.y( l, -hs ), c );
            for ( int side = -1; side <= 1; side += 2 ) {
                v.line( a.x( l, hs * side ), a.y( l, hs * side ), a.x( l + ww, hs * side ), a.y( l + ww, hs * side ), c );
                for ( int k = 0; k < 4; k++ ) {
                    double t0 = PI / 2 * k / 4, t1 = PI / 2 * ( k + 1 ) / 4;
                    v.line( a.x( l + ww + ww * sin( t0 ), hs * side * cos( t0 ) ), a.y( l + ww + ww * sin( t0 ), hs * side * cos( t0 ) ), a.x( l + ww + ww * sin( t1 ), hs * side * cos( t1 ) ), a.y( l + ww + ww * sin( t1 ), hs * side * cos( t1 ) ), c );
                }
            }
        } else {  // OR: a hollow back, a pointed front; XOR: a second back
            for ( int side = -1; side <= 1; side += 2 ) {
                v.line( a.x( l, hs * side ), a.y( l, hs * side ), a.x( l + ww * 0.8, hs * side * 0.8 ), a.y( l + ww * 0.8, hs * side * 0.8 ), c ), v.line( a.x( l + ww * 0.8, hs * side * 0.8 ), a.y( l + ww * 0.8, hs * side * 0.8 ), a.x( tip ), a.y( tip ), c );
                v.line( a.x( l, hs * side ), a.y( l, hs * side ), a.x( l + 5 ), a.y( l + 5 ), c );
                if ( kind( ) >= 5 )
                    v.line( a.x( l - 5, hs * side ), a.y( l - 5, hs * side ), a.x( l ), a.y( l ), c );
            }
        }
        if ( bubble )
            v.ring( a.x( tip + 3 ), a.y( tip + 3 ), 3, c );
    }
    double away( double px, double py ) const override {
        double best = Elm::away( px, py );
        for ( Pt p : ins )
            best = fmin( best, hypot( px - p.x, py - p.y ) );
        return best;
    }
    std::string info( ) const override { return std::string( name( ) ) + ( volt[ size_t( count( ) ) ] > high * 0.5 ? " high " : " low " ) + si( volt[ size_t( count( ) ) ], "V" ); }
    void edit( Edit& e ) override {
        if ( kind( ) == 0 )
            e.num( "Slew rate", slew, "V/ns", 1e-6, 1e6 );
        else
            e.count( "Inputs", inputs, 2, 8 );
        e.num( "High voltage", high, "V", 0.1, 100 );
    }
};

// A potentiometer: its two ends, and the wiper beside its middle (the stored second end says which side and
// how far off: his files keep it so). `position` is how far the wiper stands from the first end.
struct Pot : Elm {
    double most = 1000, position = 0.5, c1 = 0, c2 = 0, c3 = 0;
    std::string slider = "Resistance";
    Pt end, wiper;
    const char* name( ) const override { return "potentiometer"; }
    int posts( ) const override { return 3; }
    Pt post( int n ) const override { return n == 0 ? Pt{ x, y } : n == 1 ? end : wiper; }
    void place( ) override {
        int dx = x2 - x, dy = y2 - y, offset;
        auto snap = []( int d ) { return 2 * GRID * ( d < 0 ? -1 : d > 0 ? 1 : 0 ) * ( ( abs( d ) + 2 * GRID - 1 ) / ( 2 * GRID ) ); };
        if ( abs( dx ) > abs( dy ) )
            end = { x + snap( dx ), y }, offset = dx < 0 ? dy : -dy;
        else
            end = { x, y + snap( dy ) }, offset = dy > 0 ? dx : -dx;
        offset = offset ? offset : GRID;
        Axis a( { x, y }, end );
        wiper = a.grid( a.len / 2, offset );
    }
    void read( Words& w ) override { most = w.num( 1000 ), position = w.num( 0.5 ), slider = wordsIn( w.rest( ) ); }
    std::string dump( ) const override { return js( most ) + " " + js( position ) + " " + wordsOut( slider ); }
    void stamp( Sim& s ) override { s.stampR( node[ 0 ], node[ 2 ], fmax( 1e-3, most * position ) ), s.stampR( node[ 2 ], node[ 1 ], fmax( 1e-3, most * ( 1 - position ) ) ); }
    void solved( Sim& ) override {
        c1 = ( volt[ 0 ] - volt[ 2 ] ) / fmax( 1e-3, most * position ), c2 = ( volt[ 1 ] - volt[ 2 ] ) / fmax( 1e-3, most * ( 1 - position ) ), c3 = -c1 - c2;
        current = c1;
    }
    double into( int p ) const override { return p == 0 ? -c1 : p == 1 ? -c2 : -c3; }
    double power( ) const override { return c1 * ( volt[ 0 ] - volt[ 2 ] ) + c2 * ( volt[ 1 ] - volt[ 2 ] ); }
    void draw( View& v ) const override {
        Axis a( { x, y }, end );
        double l = fmax( 0.0, ( a.len - 32 ) / 2 ), body = fmin( 32.0, a.len );
        v.lead( x, y, a.x( l ), a.y( l ), volt[ 0 ], at ), v.lead( a.x( l + body ), a.y( l + body ), end.x, end.y, volt[ 1 ], at );
        static const double ACROSS[ 5 ] = { 0, 6, -6, 6, 0 };
        for ( int k = 0; k < 4; k++ )
            v.line( a.x( l + body * k / 4, ACROSS[ k ] ), a.y( l + body * k / 4, ACROSS[ k ] ), a.x( l + body * ( k + 1 ) / 4, ACROSS[ k + 1 ] ), a.y( l + body * ( k + 1 ) / 4, ACROSS[ k + 1 ] ), v.hue( volt[ 0 ] + ( volt[ 1 ] - volt[ 0 ] ) * ( k + 0.5 ) / 4 ) );
        double off = ( wiper.x - a.x( a.len / 2 ) ) * a.gx + ( wiper.y - a.y( a.len / 2 ) ) * a.gy, along = l + body * position, side = off > 0 ? 1 : -1;
        v.line( wiper.x, wiper.y, a.x( along, off ), a.y( along, off ), v.hue( volt[ 2 ] ) ), v.line( a.x( along, off ), a.y( along, off ), a.x( along, 7 * side ), a.y( along, 7 * side ), v.hue( volt[ 2 ] ) );
        value( v, si( most ), 9 );
    }
    double away( double px, double py ) const override { return fmin( Elm::away( px, py ), hypot( px - wiper.x, py - wiper.y ) ); }
    std::string info( ) const override { return "pot " + si( most ) + " at " + si( position * 100, "%" ) + " " + si( volt[ 2 ], "V" ); }
    void edit( Edit& e ) override { e.num( "Wiper", position, "", 0.005, 0.995, true ), e.num( "Resistance", most, "ohm", 1e-3, 1e12 ); }
};

// 159: a switch a voltage throws: shut (r_on) while its third post, beside its middle, is over 2.5 V. His flags: 1 shut when low; 2 "pulldown" (each end
// r_off to ground, and nothing across while open); 4, 8, 16 turn it over (which side the third post is on).
inline int analogSide( int flags ) { return ( ( ( flags & 4 ) != 0 ) != ( ( flags & 8 ) != 0 ) ) != ( ( flags & 16 ) != 0 ) ? -16 : 16; }  // his openhs
struct AnalogSwitch : Elm {
    double on = 20, off = 1e10, r = 1e10, threshold = 2.5;
    bool open = true, told = false;
    Pt control;
    const char* name( ) const override { return "analog switch"; }
    int posts( ) const override { return 3; }
    Pt post( int n ) const override { return n == 0 ? Pt{ x, y } : n == 1 ? Pt{ x2, y2 } : control; }
    bool nonlinear( ) const override { return true; }
    bool joins( int a, int b ) const override { return a < 2 && b < 2; }
    void place( ) override {
        Axis a( { x, y }, { x2, y2 } );
        control = a.grid( a.len / 2, -analogSide( flags ) );
    }
    void read( Words& w ) override {
        on = w.num( 20 ), off = w.num( 1e10 );
        if ( ( told = w.more( ) ) )
            threshold = w.num( 2.5 );
    }
    std::string dump( ) const override { return js( on ) + " " + js( off ) + ( told ? " " + js( threshold ) : "" ); }
    bool grounded( int p ) const override { return ( flags & 2 ) && p < 2; }
    void stamp( Sim& s ) override {
        if ( flags & 2 )
            s.stampR( node[ 0 ], 0, off ), s.stampR( node[ 1 ], 0, off );
    }
    void step( Sim& s ) override {
        open = ( volt[ 2 ] < threshold ) != ( ( flags & 1 ) != 0 );
        r = open ? off : on;
        if ( !( ( flags & 2 ) && open ) )
            s.stampR( node[ 0 ], node[ 1 ], r );
    }
    void solved( Sim& ) override { current = ( flags & 2 ) && open ? 0 : ( volt[ 0 ] - volt[ 1 ] ) / r; }
    double into( int p ) const override { return p == 0 ? -current : p == 1 ? current : 0; }
    void draw( View& v ) const override {
        double l = leads( v, 32 );
        Axis a( { x, y }, { x2, y2 } );
        double body = fmin( 32.0, a.len );
        v.line( a.x( l ), a.y( l ), a.x( l + body, open ? 16 : 0 ), a.y( l + body, open ? 16 : 0 ), v.tint ? LIT : RING );
        v.line( control.x, control.y, a.x( a.len / 2, open ? 2 : -6 ), a.y( a.len / 2, open ? 2 : -6 ), v.hue( volt[ 2 ] ) );
    }
    double away( double px, double py ) const override { return fmin( Elm::away( px, py ), hypot( px - control.x, py - control.y ) ); }
    std::string info( ) const override { return std::string( "analog sw " ) + ( open ? "open " : "shut " ) + si( current, "A" ); }
    void edit( Edit& e ) override { e.num( "On resistance", on, "ohm", 1e-3, 1e12 ), e.num( "Off resistance", off, "ohm", 1, 1e15 ), e.flag( "Shut when low", flags, 1 ); }
};

// A part this program does not know: its line is kept (the tail) and written back; it is a dashed link with a
// "?" at its middle, and no part of the sum.
// His name for every kind of part there is (his Draw menu's), by the file's word: a part this program does not
// work out is still told by name.
inline const char* hisName( const std::string& type ) {
    static const std::map<std::string, const char*> NAMES = {
        { "A", "antenna" }, { "T", "transformer" }, { "b", "box" }, { "m", "memristor" }, { "n", "noise source" }, { "155", "D flip-flop" }, { "156", "JK flip-flop" }, { "157", "7-segment LED" },
        { "158", "VCO" }, { "160", "analog switch SPDT" }, { "161", "phase comparator" }, { "163", "ring counter" }, { "164", "counter" }, { "165", "555 timer" }, { "166", "DAC" }, { "167", "ADC" },
        { "168", "latch" }, { "169", "tapped transformer" }, { "170", "A/C sweep" }, { "171", "transmission line" }, { "173", "triode" }, { "175", "tunnel diode" }, { "176", "varactor" },
        { "177", "SCR" }, { "178", "relay" }, { "179", "CCII" }, { "180", "tristate buffer" }, { "181", "lamp" }, { "182", "Schmitt trigger" }, { "183", "Schmitt inverter" }, { "184", "multiplexer" },
        { "185", "demultiplexer" }, { "186", "PISO register" }, { "187", "spark gap" }, { "188", "sequence generator" }, { "189", "SIPO register" }, { "193", "T flip-flop" }, { "194", "monostable" },
        { "195", "half adder" }, { "196", "adder" }, { "197", "7-segment decoder" }, { "200", "AM source" }, { "201", "FM source" }, { "203", "DIAC" }, { "206", "TRIAC" }, { "207", "labeled node" },
        { "208", "custom logic" }, { "210", "data export" }, { "211", "audio output" }, { "212", "VCVS" }, { "213", "VCCS" }, { "214", "CCVS" }, { "215", "CCCS" }, { "216", "ohmmeter" },
        { "350", "thermistor" }, { "368", "test point" }, { "370", "ammeter" }, { "374", "photoresistor" }, { "400", "Darlington pair" }, { "401", "comparator" }, { "402", "OTA" }, { "403", "scope" },
        { "404", "fuse" }, { "405", "LED array" }, { "406", "custom transformer" }, { "407", "optocoupler" }, { "408", "stop trigger" }, { "409", "op-amp (real)" }, { "410", "subcircuit" },
        { "411", "audio input" }, { "412", "crystal" }, { "413", "static RAM" }, { "414", "time delay relay" }, { "415", "DC motor" }, { "416", "MBB switch" }, { "417", "unijunction" },
        { "418", "external voltage" }, { "419", "decimal display" }, { "420", "wattmeter" }, { "421", "counter w/ load" }, { "422", "delay buffer" }, { "423", "line" }, { "424", "data input" },
        { "425", "relay coil" }, { "426", "relay contact" }, { "427", "3-phase motor" }, { "428", "motor switch" }, { "429", "DPDT switch" }, { "430", "cross switch" }, { "431", "XNOR gate" },
        { "432", "analog mux" }, { "433", "bus splitter" }, { "436", "ROM" } };
    auto it = NAMES.find( type );
    return it == NAMES.end( ) ? nullptr : it->second;
}
// A part this program does not know: its line is kept (the tail) and written back; it is a dashed link with a
// "?" at its middle, and no part of the sum.
struct Unknown : Elm {
    const char* name( ) const override { return "?"; }
    bool joins( int, int ) const override { return false; }
    double into( int ) const override { return 0; }
    void draw( View& v ) const override {
        Axis a( { x, y }, { x2, y2 } );
        for ( double d = 0; d + 3 < a.len && d < 8000; d += 8 )
            v.line( a.x( d ), a.y( d ), a.x( d + 3 ), a.y( d + 3 ), v.tint ? LIT : 0x7A5A00 );
        v.word( a.x( a.len / 2 ), a.y( a.len / 2 ), "?", v.tint ? LIT : ORANGE );
    }
    std::string info( ) const override { return ( type == "?" && !tail.empty( ) ? tail : hisName( type ) ? std::string( hisName( type ) ) : "part " + type ) + ": not here yet"; }
};

}  // namespace cir
#include "chips.h"
namespace cir {

// The part for a file's word.
inline Part make( const std::string& type ) {
    static const std::map<std::string, std::function<Elm*( )>> KNOWN = {
        { "w", [] { return new Wire; } }, { "r", [] { return new Resistor; } }, { "c", [] { return new Capacitor; } }, { "209", [] { return new Capacitor; } }, { "l", [] { return new Inductor; } },
        { "g", [] { return new Ground; } }, { "v", [] { return new Voltage; } }, { "R", [] { return new Rail; } }, { "172", [] { return new Rail; } }, { "i", [] { return new CurrentSource; } },
        { "s", [] { return new Switch; } }, { "S", [] { return new Switch2; } }, { "d", [] { return new Diode; } }, { "z", [] { return new Diode; } }, { "162", [] { return new Diode; } },
        { "t", [] { return new Transistor; } }, { "f", [] { return new Mosfet; } }, { "j", [] { return new Mosfet; } }, { "a", [] { return new OpAmp; } }, { "x", [] { return new Text; } },
        { "O", [] { return new Output; } }, { "p", [] { return new Output; } }, { "L", [] { return new LogicInput; } }, { "M", [] { return new LogicOutput; } }, { "I", [] { return new Gate; } },
        { "150", [] { return new Gate; } }, { "151", [] { return new Gate; } }, { "152", [] { return new Gate; } }, { "153", [] { return new Gate; } }, { "154", [] { return new Gate; } },
        { "174", [] { return new Pot; } }, { "159", [] { return new AnalogSwitch; } }, { "431", [] { return new Gate; } },
        { "155", [] { return new FlipFlop; } }, { "156", [] { return new FlipFlop; } }, { "193", [] { return new FlipFlop; } }, { "164", [] { return new Counter; } }, { "165", [] { return new Timer; } },
        { "170", [] { return new Signal; } }, { "A", [] { return new Signal; } }, { "200", [] { return new Signal; } }, { "201", [] { return new Signal; } },
        { "181", [] { return new Changing; } }, { "187", [] { return new Changing; } }, { "m", [] { return new Changing; } },
        { "207", [] { return new Mark; } }, { "368", [] { return new Mark; } }, { "370", [] { return new Mark; } }, { "b", [] { return new Mark; } }, { "423", [] { return new Mark; } },
        { "182", [] { return new Schmitt; } }, { "183", [] { return new Schmitt; } }, { "160", [] { return new AnalogSwitch2; } }, { "T", [] { return new Transformer; } },
    };
    auto it = KNOWN.find( type );
    Part e( it == KNOWN.end( ) ? new Unknown : it->second( ) );
    e->type = type;
    return e;
}
inline bool known( const std::string& type ) { return strcmp( make( type )->name( ), "?" ) != 0; }

}  // namespace cir
