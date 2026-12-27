// Circuit: a circuit simulator for the panel, after Paul Falstad's (https://www.falstad.com/circuit/, GPL): the
// same way of working it out, the same look (wires coloured by their voltage, dots that run with the current),
// and HIS FILE FORMAT, read and written, so a circuit goes from the panel to his page in a browser and back
// (Kevin, 2026-12-25: "a version of falstad ... We should be able to export them in a format we can use on a
// browser"). The format and the models are his. It was first written again from his source's facts; since 2026-12-25,
// when Kevin had his source fetched, some parts follow his code step by step (the transistor's step, the 555, the
// analog switches, the transformer and the coil's saturating cores, the slider's rail: parts.h and chips.h say
// where), and his example files are carried as they are. So this is a work made from his, under his licence:
// the GNU GPL, version 2 or later (examples/09 Falstad's own/COPYING). It goes with its source, as here.
//
// This file is the circuit with no X in it: the parts' common shape (Elm), the sum that is solved (Sim), the
// file, and the view the parts draw themselves through. parts.h is the parts; screen.h the app's screens;
// circuit.cpp the window; check_circuit.cpp the check (`make check`, on the Mac as well).
//
// HOW IT IS WORKED OUT (modified nodal analysis, as his): every place where posts meet is a node, wires make
// one node of their two ends, and the unknowns are each node's voltage (but ground's) and the current through
// each voltage source. Every part stamps what it is into one square sum, A x = b: a resistor four numbers, a
// source a row of its own. A capacitor or coil is, for one step of time, a resistor beside a current source
// (trapezoidal, or backward Euler by its flag). A part that is not a straight line (a diode, a transistor, an
// op-amp, a gate) is stamped as its tangent where it now is and the sum solved again until nothing moves
// (step()). A step that will not settle is tried again at half the time.
//
// THE FILE is lines of words. `$ flags step speed current-speed voltage-range power-range min-step`, then a
// line a part: `r 176 80 384 80 0 10` is its kind, its two ends, its flags, its own values. A line this
// program does not know is KEPT as it came and written back (and shown as a dashed link with a "?"), so a
// circuit with a part that is not here yet is not spoilt by a visit. Numbers are written as a browser writes
// them (js()), so a file of his that is read and written back is the same file.
#pragma once
#include <functional>
#include <map>
#include <memory>

#include "../kit.h"

namespace cir {

using namespace kit;

const double PI = 3.14159265358979323846;
const double VT = 0.025865;  // the thermal voltage his models use
const int GRID = 16;         // his grid: the parts' ends lie on it (8 with "small grid")

struct Pt {
    int x, y;
};
inline bool operator==( Pt a, Pt b ) { return a.x == b.x && a.y == b.y; }
inline bool operator<( Pt a, Pt b ) { return a.x != b.x ? a.x < b.x : a.y < b.y; }
inline double far( Pt a, Pt b ) { return hypot( double( a.x - b.x ), double( a.y - b.y ) ); }

// A number as JavaScript writes it (his page is JavaScript): the fewest figures that read back the same,
// 0.000005 and not 5e-6, 5e-11 and not 0.00000000005.
inline std::string js( double v ) {
    if ( v != v )
        return "NaN";
    if ( v == 0 )
        return "0";
    if ( isinf( v ) )
        return v > 0 ? "Infinity" : "-Infinity";
    char e[ 48 ];
    for ( int p = 0; p < 17; p++ ) {
        snprintf( e, sizeof e, "%.*e", p, v );
        if ( strtod( e, nullptr ) == v )
            break;
    }
    bool neg = e[ 0 ] == '-';
    std::string digits;
    const char* s = e + neg;
    for ( ; *s && *s != 'e'; s++ )
        if ( *s != '.' )
            digits += *s;
    while ( digits.size( ) > 1 && digits.back( ) == '0' )
        digits.pop_back( );
    int n = atoi( s + 1 ) + 1, k = int( digits.size( ) );
    std::string out;
    if ( k <= n && n <= 21 )
        out = digits + std::string( size_t( n - k ), '0' );
    else if ( 0 < n && n <= 21 )
        out = digits.substr( 0, size_t( n ) ) + "." + digits.substr( size_t( n ) );
    else if ( -6 < n && n <= 0 )
        out = "0." + std::string( size_t( -n ), '0' ) + digits;
    else
        out = digits.substr( 0, 1 ) + ( k > 1 ? "." + digits.substr( 1 ) : "" ) + "e" + ( n - 1 < 0 ? "-" : "+" ) + std::to_string( abs( n - 1 ) );
    return ( neg ? "-" : "" ) + out;
}

// A line's words, one after another.
struct Words {
    std::vector<std::string> w;
    size_t at = 0;
    Words( ) { }
    explicit Words( const std::string& line ) {
        size_t i = 0;
        while ( i < line.size( ) ) {
            auto gap = []( char c ) { return c == ' ' || c == '+' || c == '\t' || c == '\r' || c == '\f'; };  // (his: a plus parts words too, which is why a text's plus is written another way)
            while ( i < line.size( ) && gap( line[ i ] ) )
                i++;
            size_t j = i;
            while ( j < line.size( ) && !gap( line[ j ] ) )
                j++;
            if ( j > i )
                w.push_back( line.substr( i, j - i ) );
            i = j;
        }
    }
    bool more( ) const { return at < w.size( ); }
    std::string word( const std::string& none = "" ) { return more( ) ? w[ at++ ] : none; }
    double num( double none = 0 ) {
        if ( !more( ) )
            return none;
        const std::string& s = w[ at++ ];
        if ( s == "true" )
            return 1;
        if ( s == "false" )
            return 0;
        char* end = nullptr;
        double v = strtod( s.c_str( ), &end );
        return end == s.c_str( ) ? none : v;
    }
    int count( int none = 0 ) {  // a whole number (one too large for one is held to the largest: a spoilt file is not a crash)
        if ( !more( ) )
            return none;
        double v = num( none );
        return v != v ? none : v >= 2147483647.0 ? 2147483647 : v <= -2147483647.0 ? -2147483647 : int( v );
    }
    std::string rest( ) {  // what is left, as it came
        std::string s;
        while ( more( ) )
            s += ( s.empty( ) ? "" : " " ) + w[ at++ ];
        return s;
    }
};
// A line's first word as the kind it names: his reader goes by the first letter alone, and a word that begins
// with a figure is a number, which under 127 is that letter's code ("118" is v, "38" is &, "34" is ").
inline std::string kindOf( const std::string& t ) {
    if ( t.empty( ) || t[ 0 ] < '0' || t[ 0 ] > '9' )
        return t.substr( 0, 1 );
    size_t figures = 0;
    while ( figures < t.size( ) && figures < 9 && t[ figures ] >= '0' && t[ figures ] <= '9' )
        figures++;
    int n = atoi( t.substr( 0, figures ).c_str( ) );
    return n > 32 && n < 127 ? std::string( 1, char( n ) ) : std::to_string( n );
}
// A text written as plain words (the older way, which every version of his reads): a plus is %2B, a new line the
// two letters \n.
inline std::string wordsIn( std::string s ) {
    for ( const char* from : { "%2B", "%2b" } )
        for ( size_t i; ( i = s.find( from ) ) != std::string::npos; )
            s.replace( i, 3, "+" );
    for ( size_t i; ( i = s.find( "\\n" ) ) != std::string::npos; )
        s.replace( i, 2, "\n" );
    return s;
}
inline std::string wordsOut( std::string s ) {
    for ( size_t i = 0; ( i = s.find( '+', i ) ) != std::string::npos; i += 3 )
        s.replace( i, 1, "%2B" );
    for ( size_t i = 0; ( i = s.find( '\n', i ) ) != std::string::npos; i += 2 )
        s.replace( i, 1, "\\n" );
    return s.empty( ) ? "-" : s;
}
// A text as his files hold one: no spaces in it (CustomLogicModel.escape).
inline std::string escaped( const std::string& s ) {
    if ( s.empty( ) )
        return "\\0";
    std::string out;
    for ( char c : s )
        out += c == '\\' ? "\\\\" : c == '\n' ? "\\n" : c == '+' ? "\\p" : c == '=' ? "\\q" : c == '#' ? "\\h" : c == '&' ? "\\a" : c == '\r' ? "\\r" : c == ' ' ? "\\s" : std::string( 1, c );
    return out;
}
inline std::string unescaped( const std::string& s ) {
    if ( s == "\\0" )
        return "";
    std::string out;
    for ( size_t i = 0; i < s.size( ); i++ ) {
        if ( s[ i ] != '\\' || i + 1 >= s.size( ) ) {
            out += s[ i ];
            continue;
        }
        char c = s[ ++i ];
        out += c == 'n' ? '\n' : c == 'r' ? '\r' : c == 's' ? ' ' : c == 'p' ? '+' : c == 'q' ? '=' : c == 'h' ? '#' : c == 'a' ? '&' : c;
    }
    return out;
}

// What can be set about a part, both ways through one function: a part's edit() names its values; asked with
// nothing to apply it lists them as kit's Fields, asked with one it takes that one.
struct Edit {
    std::vector<Field> fields;
    int apply = -1, n = 0;
    const Field* from = nullptr;
    bool taking( ) { return from && n++ == apply; }
    void num( const char* name, double& v, const char* unit = "", double lo = 0, double hi = 1e12, bool linear = false ) {
        if ( from ) {
            if ( taking( ) )
                v = from->v;
            return;
        }
        Field f;
        f.kind = Field::NUMBER, f.name = name, f.unit = unit, f.v = v, f.lo = lo, f.hi = hi, f.linear = linear;
        fields.push_back( f );
    }
    void count( const char* name, int& v, int lo, int hi ) {
        if ( from ) {
            if ( taking( ) )
                v = int( from->v );
            return;
        }
        Field f;
        f.kind = Field::COUNT, f.name = name, f.v = v, f.lo = lo, f.hi = hi;
        fields.push_back( f );
    }
    void pick( const char* name, int& v, const std::vector<std::string>& choices ) {
        if ( from ) {
            if ( taking( ) )
                v = int( from->v );
            return;
        }
        Field f;
        f.kind = Field::CHOICE, f.name = name, f.v = v, f.choices = choices;
        fields.push_back( f );
    }
    void flag( const char* name, int& flags, int bit, bool inverse = false ) {
        if ( from ) {
            if ( taking( ) )
                flags = ( from->v != 0 ) != inverse ? flags | bit : flags & ~bit;
            return;
        }
        Field f;
        f.kind = Field::FLAG, f.name = name, f.v = ( ( flags & bit ) != 0 ) != inverse;
        fields.push_back( f );
    }
    void text( const char* name, std::string& v ) {
        if ( from ) {
            if ( taking( ) )
                v = from->text;
            return;
        }
        Field f;
        f.kind = Field::TEXT, f.name = name, f.text = v;
        fields.push_back( f );
    }
};

struct Sim;
struct Elm;

// ---- the view: where a circuit's point is on the screen, and what the parts draw with ----
const uint32_t LIT = 0x00DCF0, DOT = 0xF0D000, GROUND_GREY = 0x787878, BODY = 0x9A9A9A;
struct View {
    Picture* p = nullptr;
    double s = 0.25, ox = 0, oy = 0;  // a circuit's point c is at (c - o) * s + (cx, cy)
    int cx = 0, cy = 0;
    bool volts = true, dots = true, values = true, power = false, euro = false;
    double range = 5;                 // the voltage that is full green (and, below ground, full red)
    const Elm* lit = nullptr;         // the part the pointer is on: drawn in cyan
    bool tint = false;                // ...this part is it

    int X( double x ) const { return int( floor( ( x - ox ) * s + cx + 0.5 ) ); }
    int Y( double y ) const { return int( floor( ( y - oy ) * s + cy + 0.5 ) ); }
    double CX( int x ) const { return ( x - cx ) / s + ox; }
    double CY( int y ) const { return ( y - cy ) / s + oy; }
    uint32_t hue( double v ) const {  // a voltage's colour: grey at ground, green above it, red below
        if ( tint )
            return LIT;
        if ( !volts )
            return BODY;
        double t = v / range;
        t = t > 1 ? 1 : t < -1 ? -1 : t;
        return t >= 0 ? mix( GROUND_GREY, 0x10E028, t ) : mix( GROUND_GREY, 0xF02810, -t );
    }
    uint32_t body( ) const { return tint ? LIT : BODY; }
    void line( double x0, double y0, double x1, double y1, uint32_t c ) { p->line( X( x0 ), Y( y0 ), X( x1 ), Y( y1 ), c ); }
    // A lead from a to b at voltage v, with the current's dots on it: one every 16 of the circuit's units, the
    // first `at` along (the part moves `at` on with its current).
    void lead( double x0, double y0, double x1, double y1, double v, double at ) {
        line( x0, y0, x1, y1, hue( v ) );
        double len = hypot( x1 - x0, y1 - y0 );
        if ( !dots || len < 1 || s * GRID < 3 || at != at || len * s > 4 * SH )  // (longer than four screens: its dots are not walked)
            return;
        for ( double d = fmod( fmod( at, GRID ) + GRID, GRID ); d < len; d += GRID )
            p->dot( X( x0 + ( x1 - x0 ) * d / len ), Y( y0 + ( y1 - y0 ) * d / len ), tint ? RING : DOT );
    }
    void word( double x, double y, const std::string& text, uint32_t c ) {  // small letters, their middle at a circuit's point
        p->text( X( x ) - Picture::wide( text ) / 2, Y( y ) - 2, text, c );
    }
    void ring( double x, double y, double r, uint32_t c ) {  // a circle, as a many-sided shape
        int sides = r * s < 3 ? 6 : 12;
        for ( int n = 0; n < sides; n++ )
            line( x + r * cos( 2 * PI * n / sides ), y + r * sin( 2 * PI * n / sides ), x + r * cos( 2 * PI * ( n + 1 ) / sides ), y + r * sin( 2 * PI * ( n + 1 ) / sides ), c );
    }
};

// A part's own axes: along from its first end to its second, and across (to the side his code calls positive:
// for a part drawn left to right, UP the screen).
struct Axis {
    double x0, y0, ux, uy, gx, gy, len;
    Axis( Pt a, Pt b ) {
        x0 = a.x, y0 = a.y;
        double dx = b.x - a.x, dy = b.y - a.y;
        len = hypot( dx, dy );
        ux = len ? dx / len : 1, uy = len ? dy / len : 0;
        gx = uy, gy = -ux;
    }
    double x( double along, double across = 0 ) const { return x0 + ux * along + gx * across; }
    double y( double along, double across = 0 ) const { return y0 + uy * along + gy * across; }
    Pt grid( double along, double across ) const { return { int( floor( x( along, across ) + 0.5 ) ), int( floor( y( along, across ) + 0.5 ) ) }; }
};

// ---- a part ----
struct Elm {
    std::string type;                         // the file's word for it: "r", "174"
    int x = 0, y = 0, x2 = 0, y2 = 0, flags = 0;
    std::vector<int> node;                    // the node at each post, then its inner nodes
    std::vector<double> volt;                 // ...and the voltages there
    int vs = -1;                              // its first voltage source's place among them all
    double current = 0, at = 0;               // the current from its first post to its second; how far its dots have run
    std::string tail;                         // words of its line that this program does not read: written back as they came

    virtual ~Elm( ) { }
    virtual const char* name( ) const = 0;
    virtual int posts( ) const { return 2; }
    virtual Pt post( int n ) const { return n ? Pt{ x2, y2 } : Pt{ x, y }; }
    virtual int inner( ) const { return 0; }       // nodes of its own, inside
    virtual int sources( ) const { return 0; }     // voltage sources
    virtual bool nonlinear( ) const { return false; }
    virtual bool wire( ) const { return false; }   // its two ends are one node
    virtual bool ground( ) const { return false; } // its post IS ground
    virtual bool grounded( int ) const { return false; }  // this post has a way to ground through it (a rail, a gate's output)
    virtual bool joins( int, int ) const { return true; } // current has a way from one of these posts to the other
    virtual std::string label( ) const { return ""; }     // posts of parts with one label are one node
    virtual void place( ) { }                      // its ends have moved: where its other posts are
    virtual void restore( ) { }                    // just read: the voltages its line kept, back in volt[] (so the line written is the line read)
    virtual void reset( ) {
        for ( double& v : volt )
            v = 0;
        current = at = 0;
    }
    virtual void stamp( Sim& ) { }                 // what it always is
    virtual void begin( Sim& ) { }                 // a step of time begins
    virtual void step( Sim& ) { }                  // one go at the sum: what changes from go to go
    virtual void solved( Sim& ) { }                // its voltages are in: its current
    virtual void done( Sim& ) { }                  // the step is over
    virtual double into( int post ) const { return post == 0 ? -current : post == 1 ? current : 0; }  // the current it gives the node at a post
    virtual void read( Words& ) { }                // its own words, after the flags
    virtual std::string dump( ) const { return ""; }
    virtual void draw( View& ) const = 0;
    virtual std::string info( ) const { return name( ); }
    virtual void edit( Edit& ) { }
    virtual bool tap( ) { return false; }          // touched with the hand: a switch thrown -> whether the circuit changed
    virtual bool tapStamps( ) const { return true; }  // ...and whether that changes the sum's shape (a logic input: only a value)
    virtual double power( ) const { return ( vd( ) ) * current; }
    virtual double scopeV( ) const { return vd( ); }
    virtual int scopeValue( ) const { return 0; }  // what a scope's line calls that voltage (his numbers: 0 the part's own, 6 a transistor's collector to emitter)

    double vd( ) const { return volt.size( ) > 1 ? volt[ 0 ] - volt[ 1 ] : volt.empty( ) ? 0 : volt[ 0 ]; }
    std::string line( ) const {  // as the file has it
        std::string own = dump( );
        return type + " " + std::to_string( x ) + " " + std::to_string( y ) + " " + std::to_string( x2 ) + " " + std::to_string( y2 ) + " " + std::to_string( flags ) + ( own.empty( ) ? "" : " " + own ) + ( tail.empty( ) ? "" : " " + tail );
    }
    double length( ) const { return hypot( double( x2 - x ), double( y2 - y ) ); }
    // How far a point is from the part: from the line between its ends, and from any post.
    virtual double away( double px, double py ) const {
        double dx = x2 - x, dy = y2 - y, l2 = dx * dx + dy * dy, t = l2 ? ( ( px - x ) * dx + ( py - y ) * dy ) / l2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        double best = hypot( px - ( x + t * dx ), py - ( y + t * dy ) );
        for ( int n = 2; n < posts( ); n++ )
            best = fmin( best, hypot( px - post( n ).x, py - post( n ).y ) + 4 );
        return best;
    }
    // Two leads from the ends toward the middle, a body of `body` units between them: -> where the body begins.
    double leads( View& v, double body ) const {
        Axis a( { x, y }, { x2, y2 } );
        double l1 = ( a.len - body ) / 2;
        if ( l1 > 0 ) {
            v.lead( a.x( 0 ), a.y( 0 ), a.x( l1 ), a.y( l1 ), volt[ 0 ], at );
            v.lead( a.x( l1 + body ), a.y( l1 + body ), a.x( a.len ), a.y( a.len ), volt[ 1 ], at );
        }
        return l1 > 0 ? l1 : 0;
    }
    void value( View& v, const std::string& text, double off = 9 ) const {  // its value, beside its middle
        if ( !v.values || v.s < 0.35 || text.empty( ) )
            return;
        Axis a( { x, y }, { x2, y2 } );
        bool upright = fabs( a.uy ) > fabs( a.ux );
        double mx = ( x + x2 ) / 2.0, my = ( y + y2 ) / 2.0, d = off + ( upright ? Picture::wide( text ) / 2 / v.s : 4 / v.s );
        v.word( upright ? mx + d : mx, upright ? my : my - d, text, v.tint ? LIT : INK );
    }
};
using Part = std::unique_ptr<Elm>;

// ---- a scope: one part's voltage and current against time ----
// The file has a line for each (`o part speed value flags volts amps place plots ...`); what this program does
// not use of one (more plots, a spectrum, a scale by hand) is kept by writing the line back as it came for as
// long as nothing about the scope has been changed here.
struct Scope {
    Elm* elm = nullptr;
    int eno = -1, speed = 64, position = 0;  // the part's place in the file; steps of the sum to a column
    bool showV = true, showI = true;
    std::string raw;                         // its line as it came
    int rawSpeed = 0;
    bool rawV = false, rawI = false;
    std::vector<float> vlo, vhi, ilo, ihi;   // a column each, a ring
    int at = 0, filled = 0, steps = 0;
    float v0 = 0, v1 = 0, i0 = 0, i1 = 0;
    mutable double vs = 5, is = 0.1;         // the scales it was last drawn to

    void size( int columns ) {
        if ( int( vlo.size( ) ) != columns )
            vlo.assign( size_t( columns ), 0 ), vhi = ilo = ihi = vlo, at = filled = steps = 0;
    }
    void clear( ) { at = filled = steps = 0; }
    void sample( ) {
        if ( !elm || vlo.empty( ) )
            return;
        float v = float( elm->scopeV( ) ), i = float( elm->current );
        if ( steps == 0 )
            v0 = v1 = v, i0 = i1 = i;
        v0 = v < v0 ? v : v0, v1 = v > v1 ? v : v1, i0 = i < i0 ? i : i0, i1 = i > i1 ? i : i1;
        if ( ++steps >= speed ) {
            vlo[ size_t( at ) ] = v0, vhi[ size_t( at ) ] = v1, ilo[ size_t( at ) ] = i0, ihi[ size_t( at ) ] = i1;
            at = ( at + 1 ) % int( vlo.size( ) ), filled = filled < int( vlo.size( ) ) ? filled + 1 : filled, steps = 0;
        }
    }
    static double scale( double most ) { return most < 1e-12 ? 1 : next_125( most * 0.999, 1 ); }  // the next of 1, 2, 5 over what is to fit
    void draw( Picture& p, const Rect& r ) const {
        int mid = r.y + r.h / 2, half = r.h / 2 - 1, n = int( vlo.size( ) );
        for ( int x = r.x; x < r.x + r.w; x += 3 )
            p.dot( x, mid, 0x787878 );
        double vmost = 0, imost = 0;
        for ( int k = 0; k < filled; k++ )
            vmost = fmax( vmost, fmax( fabs( vlo[ size_t( k ) ] ), fabs( vhi[ size_t( k ) ] ) ) ), imost = fmax( imost, fmax( fabs( ilo[ size_t( k ) ] ), fabs( ihi[ size_t( k ) ] ) ) );
        vs = scale( vmost ), is = scale( imost );
        for ( int c = 0; c < filled && c < r.w; c++ ) {
            int k = ( at - 1 - c + 2 * n ) % n, x = r.x + r.w - 1 - c;
            if ( showI ) {
                int y0 = mid - int( ihi[ size_t( k ) ] / is * half ), y1 = mid - int( ilo[ size_t( k ) ] / is * half );
                p.box( x, y0, 1, y1 - y0 + 1, 0xB09800 );
            }
            if ( showV ) {
                int y0 = mid - int( vhi[ size_t( k ) ] / vs * half ), y1 = mid - int( vlo[ size_t( k ) ] / vs * half );
                p.box( x, y0, 1, y1 - y0 + 1, 0x10D028 );
            }
        }
        p.box( r.x + r.w - 1, r.y, 1, r.h, 0x787878 );
        if ( showV )
            p.text( r.x + 1, r.y, short_number( vs, "V" ), 0x10D028 );
        if ( showI )
            p.text( r.x + 1, r.y + r.h - 6, short_number( is, "A" ), 0xB09800 );
    }
    std::string line( int index, int place ) const {  // as the file has it, for the part at `index`
        if ( !raw.empty( ) && index == eno && speed == rawSpeed && showV == rawV && showI == rawI )
            return raw;
        bool both = showV && showI;
        return "o " + std::to_string( index ) + " " + std::to_string( speed ) + " " + std::to_string( showV ? elm->scopeValue( ) : 3 ) + " " + std::to_string( 4096 | ( showV ? 2 : 0 ) | ( showI ? 1 : 0 ) ) + " " + js( vs ) + " " + js( is ) + " " + std::to_string( place ) +
               ( both ? " 2 " + std::to_string( index ) + " 3" : " 1" );
    }
};
inline void learnModel( const std::string& line );  // parts.h: a model's line (a diode's), taken note of
inline Part make( const std::string& type );  // parts.h: the part for a file's word; one that keeps the line, for a word not known

// ---- the circuit, and the sum ----
const int GOES_MOST = 400;  // goes at one step's sum before the step is tried at half the time
struct Sim {
    std::vector<Part> elms;
    // the `$` line
    int flags = 1;
    double dt = 5e-6, speed = 10.20027730826997, curSpeed = 50, vRange = 5, pRange = 50, minDt = 5e-11;
    std::vector<std::string> kept;  // lines that are not parts, as they came: hints, sliders
    std::vector<std::string> models;  // ...and the models' lines, which go before the parts that use them
    std::vector<Scope> scopes;
    // the sum
    int nodes = 1, n = 0;           // nodes, ground among them; the sum's size
    std::vector<double> A0, b0, A, b, x;
    std::vector<int> perm, loose;   // the rows' order after factoring; nodes with no way to ground (each tied to it by 100 M)
    std::vector<double>* M = nullptr;
    std::vector<double>* B = nullptr;
    bool nonlin = false, ready = false, converged = true;
    int goes = 0;                   // goes at the sum in the step now (a part in trouble eases itself by it)
    double t = 0, h = 5e-6;         // the time; the step as it is now (dt, or less while the sum will not settle)
    int calm = 0;
    std::string error;
    Elm* culprit = nullptr;
    std::map<Pt, int> bunch;        // every post's point -> its bunch of wires (wire currents)
    uint32_t dice = 2463534242u;

    double random( ) {  // 0 to 1
        dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
        return dice / 4294967296.0;
    }
    void stampM( int r, int c, double v ) {
        if ( r > 0 && c > 0 )
            ( *M )[ size_t( ( r - 1 ) * n + c - 1 ) ] += v;
    }
    void stampB( int r, double v ) {
        if ( r > 0 )
            ( *B )[ size_t( r - 1 ) ] += v;
    }
    void stampG( int a, int b_, double g ) { stampM( a, a, g ), stampM( b_, b_, g ), stampM( a, b_, -g ), stampM( b_, a, -g ); }
    void stampR( int a, int b_, double r ) { stampG( a, b_, 1 / r ); }
    void stampI( int a, int b_, double i ) { stampB( a, -i ), stampB( b_, i ); }  // i runs from a to b through the part
    void stampV( int a, int b_, int source, double v = 0 ) {  // b is v above a; the source's current runs from a to b through it
        int vn = nodes + source;
        stampM( vn, a, -1 ), stampM( vn, b_, 1 ), stampB( vn, v ), stampM( a, vn, 1 ), stampM( b_, vn, -1 );
    }
    void setV( int source, double v ) { stampB( nodes + source, v ); }
    void stampVCCS( int c1, int c2, int v1, int v2, double g ) { stampM( c1, v1, g ), stampM( c2, v2, g ), stampM( c1, v2, -g ), stampM( c2, v1, -g ); }  // g (V(v1) - V(v2)) runs from c1 to c2
    void stampCCCS( int a, int b_, int source, double gain ) { stampM( a, nodes + source, gain ), stampM( b_, nodes + source, -gain ); }
    double cur( int source ) const { return x.empty( ) ? 0 : x[ size_t( nodes - 1 + source ) ]; }
    void fail( const std::string& why, Elm* who = nullptr ) {
        if ( error.empty( ) )
            error = why, culprit = who;
    }

    // Which posts are one node, and the sum's shape. Wires' ends are one bunch; a bunch with a ground in it is
    // node 0, as are all such; bunches with one label are one node. With no ground anywhere, and no rail or
    // gate either, the first two-ended source's first end is ground (his rule): the voltages need a zero.
    void analyse( ) {
        error.clear( ), culprit = nullptr, ready = false;
        std::vector<int> up;
        bunch.clear( );
        std::function<int( int )> root = [ & ]( int i ) { return up[ size_t( i ) ] == i ? i : up[ size_t( i ) ] = root( up[ size_t( i ) ] ); };
        auto id = [ & ]( Pt p ) {
            auto it = bunch.find( p );
            if ( it != bunch.end( ) )
                return it->second;
            up.push_back( int( up.size( ) ) );
            return bunch[ p ] = int( up.size( ) ) - 1;
        };
        for ( Part& e : elms ) {
            e->place( );
            for ( int k = 0; k < e->posts( ); k++ )
                id( e->post( k ) );
            if ( e->wire( ) )
                up[ size_t( root( id( e->post( 0 ) ) ) ) ] = root( id( e->post( 1 ) ) );
        }
        for ( auto& b_ : bunch )
            b_.second = root( b_.second );  // (wire bunches, kept for the wires' currents)
        std::vector<int> wired = up;       // nodes: bunches joined further, by grounds and by labels
        int earth = -1;
        bool tied = false;
        Elm* source = nullptr;
        std::map<std::string, int> named;
        for ( Part& e : elms ) {
            if ( e->ground( ) ) {
                int r = root( bunch[ e->post( 0 ) ] );
                if ( earth < 0 )
                    earth = r;
                else
                    up[ size_t( r ) ] = root( earth ), earth = root( earth );
            }
            for ( int k = 0; k < e->posts( ); k++ )
                tied = tied || e->grounded( k );
            if ( !source && e->sources( ) && e->posts( ) == 2 && !e->wire( ) && e->type == "v" )
                source = e.get( );
            std::string l = e->label( );
            if ( !l.empty( ) ) {
                int r = root( bunch[ e->post( 0 ) ] );
                if ( named.count( l ) )
                    up[ size_t( r ) ] = root( named[ l ] );
                else
                    named[ l ] = r;
            }
        }
        if ( earth < 0 && !tied && source )
            earth = root( bunch[ source->post( 0 ) ] );
        earth = earth < 0 ? -1 : root( earth );
        std::map<int, int> number;
        nodes = 1;
        int sources = 0;
        for ( Part& e : elms ) {
            int k = e->posts( ) + e->inner( );
            e->node.assign( size_t( k ), 0 ), e->volt.resize( size_t( k ), 0 );
            for ( int p = 0; p < e->posts( ); p++ ) {
                int r = root( bunch[ e->post( p ) ] );
                if ( r == earth )
                    continue;
                if ( !number.count( r ) )
                    number[ r ] = nodes++;
                e->node[ size_t( p ) ] = number[ r ];
            }
            if ( e->wire( ) )
                continue;
            for ( int p = e->posts( ); p < k; p++ )
                e->node[ size_t( p ) ] = nodes++;
            e->vs = sources, sources += e->sources( );
        }
        n = nodes - 1 + sources;
        nonlin = false;
        for ( Part& e : elms )
            nonlin = nonlin || ( !e->wire( ) && e->nonlinear( ) );
        // nodes with no way to ground: tied to it by 100 M each, or the sum has no one answer
        std::vector<std::vector<int>> next;
        next.resize( size_t( nodes ) );
        for ( Part& e : elms ) {
            if ( e->wire( ) )
                continue;
            int k = int( e->node.size( ) );
            for ( int a = 0; a < k; a++ ) {
                if ( a < e->posts( ) && e->grounded( a ) )
                    next[ 0 ].push_back( e->node[ size_t( a ) ] ), next[ size_t( e->node[ size_t( a ) ] ) ].push_back( 0 );
                for ( int c = a + 1; c < k; c++ )
                    if ( a >= e->posts( ) || c >= e->posts( ) || e->joins( a, c ) )
                        next[ size_t( e->node[ size_t( a ) ] ) ].push_back( e->node[ size_t( c ) ] ), next[ size_t( e->node[ size_t( c ) ] ) ].push_back( e->node[ size_t( a ) ] );
            }
        }
        std::vector<char> met( size_t( nodes ), 0 );
        loose.clear( );
        std::vector<int> todo;
        for ( int from = 0; from < nodes; from++ ) {
            if ( met[ size_t( from ) ] )
                continue;
            if ( from )
                loose.push_back( from );
            met[ size_t( from ) ] = 1, todo.push_back( from );
            while ( !todo.empty( ) ) {
                int at = todo.back( );
                todo.pop_back( );
                for ( int to : next[ size_t( at ) ] )
                    if ( !met[ size_t( to ) ] )
                        met[ size_t( to ) ] = 1, todo.push_back( to );
            }
        }
        h = dt, calm = 0;
        x.assign( size_t( n ), 0 );
        ready = restamp( );
    }
    bool restamp( ) {  // the sum as it always is, at the step h
        A0.assign( size_t( n ) * size_t( n ), 0 ), b0.assign( size_t( n ), 0 );
        M = &A0, B = &b0;
        for ( Part& e : elms )
            if ( !e->wire( ) )
                e->stamp( *this );
        for ( int k : loose )
            stampR( 0, k, 1e8 );
        A = A0, b = b0;
        M = &A, B = &b;
        if ( !nonlin && n && !factor( ) )
            return fail( "Singular matrix! (a loop of sources or wires?)" ), false;
        return error.empty( );
    }
    bool factor( ) {  // A as its lower and upper halves, rows swapped to the largest
        perm.resize( size_t( n ) );
        for ( int k = 0; k < n; k++ ) {
            int best = k;
            double most = fabs( A[ size_t( k * n + k ) ] );
            for ( int r = k + 1; r < n; r++ )
                if ( fabs( A[ size_t( r * n + k ) ] ) > most )
                    most = fabs( A[ size_t( r * n + k ) ] ), best = r;
            if ( most < 1e-300 )
                return false;
            perm[ size_t( k ) ] = best;
            if ( best != k )
                for ( int c = 0; c < n; c++ )
                    std::swap( A[ size_t( k * n + c ) ], A[ size_t( best * n + c ) ] );
            double pivot = A[ size_t( k * n + k ) ];
            for ( int r = k + 1; r < n; r++ ) {
                double f = A[ size_t( r * n + k ) ] / pivot;
                if ( f == 0 )
                    continue;
                A[ size_t( r * n + k ) ] = f;
                double* row = &A[ size_t( r * n ) ];
                const double* top = &A[ size_t( k * n ) ];
                for ( int c = k + 1; c < n; c++ )
                    row[ c ] -= f * top[ c ];
            }
        }
        return true;
    }
    void solve( ) {  // x from the factored A and b
        x = b;
        for ( int k = 0; k < n; k++ )  // (every swap first: factor() swapped whole rows, the lower half with them)
            std::swap( x[ size_t( k ) ], x[ size_t( perm[ size_t( k ) ] ) ] );
        for ( int k = 0; k < n; k++ )
            for ( int r = k + 1; r < n; r++ )
                x[ size_t( r ) ] -= A[ size_t( r * n + k ) ] * x[ size_t( k ) ];
        for ( int k = n - 1; k >= 0; k-- ) {
            double sum = x[ size_t( k ) ];
            for ( int c = k + 1; c < n; c++ )
                sum -= A[ size_t( k * n + c ) ] * x[ size_t( c ) ];
            x[ size_t( k ) ] = sum / A[ size_t( k * n + k ) ];
        }
    }
    void hand( ) {  // the answer to the parts
        for ( Part& e : elms ) {
            for ( size_t k = 0; k < e->node.size( ); k++ )
                e->volt[ k ] = e->node[ k ] ? x[ size_t( e->node[ k ] - 1 ) ] : 0;
            if ( !e->wire( ) )
                e->solved( *this );
        }
    }
    // One step of time. -> whether it was taken (false: error says why).
    bool step( ) {
        if ( !ready )
            analyse( );
        if ( !ready )
            return false;
        for ( ;; ) {
            for ( Part& e : elms )
                if ( !e->wire( ) )
                    e->begin( *this );
            bool settled = false;
            for ( goes = 0; goes < GOES_MOST; goes++ ) {
                converged = true;
                b = b0;
                if ( nonlin )
                    A = A0;
                for ( Part& e : elms )
                    if ( !e->wire( ) )
                        e->step( *this );
                if ( !error.empty( ) )
                    return ready = false;
                if ( nonlin ) {
                    if ( converged && goes > 0 ) {
                        settled = true;
                        break;
                    }
                    if ( !factor( ) )
                        return fail( "Singular matrix!" ), ready = false;
                }
                solve( );
                for ( double v : x )
                    if ( v != v || isinf( v ) )
                        return fail( "The sum ran away (not a number)" ), ready = false;
                hand( );
                if ( !nonlin ) {
                    settled = true;
                    break;
                }
            }
            if ( settled )
                break;
            if ( h / 2 < minDt || h < 1e-18 )
                return fail( "Convergence failed!" ), ready = false;
            h /= 2, calm = 0;  // again, at half the step
            if ( !restamp( ) )
                return ready = false;
        }
        t += h;
        for ( Part& e : elms )
            if ( !e->wire( ) )
                e->done( *this );
        if ( h < dt && ++calm >= 8 ) {  // settled eight times running: the step back toward what was asked
            h = h * 2 > dt ? dt : h * 2, calm = 0;
            if ( !restamp( ) )
                return ready = false;
        }
        return true;
    }
    void reset( ) {
        t = 0;
        for ( Part& e : elms )
            e->reset( );
        ready = false, error.clear( );
    }

    // The wires' currents, for their dots: a wire is no part of the sum (its ends are one node), so what runs
    // in it is added up from the parts at its ends. In each bunch of wires the wires that do not close a loop
    // make a tree; from the leaves in, a wire carries what the parts beyond it give. A ground in the bunch
    // takes what is left over. (A wire that closes a loop carries nothing here: there is no one answer.)
    void wireCurrents( ) {
        std::map<Pt, double> gives;
        std::map<Pt, std::vector<Elm*>> at;
        std::map<Pt, Elm*> sink;
        std::map<Pt, int> tree;
        std::vector<int> up;
        std::function<int( int )> root = [ & ]( int i ) { return up[ size_t( i ) ] == i ? i : up[ size_t( i ) ] = root( up[ size_t( i ) ] ); };
        auto id = [ & ]( Pt p ) {
            auto it = tree.find( p );
            if ( it != tree.end( ) )
                return it->second;
            up.push_back( int( up.size( ) ) );
            return tree[ p ] = int( up.size( ) ) - 1;
        };
        for ( Part& e : elms ) {
            if ( e->wire( ) ) {
                e->current = 0;
                int a = root( id( e->post( 0 ) ) ), c = root( id( e->post( 1 ) ) );
                if ( a == c )
                    continue;  // closes a loop
                up[ size_t( a ) ] = c;
                at[ e->post( 0 ) ].push_back( e.get( ) ), at[ e->post( 1 ) ].push_back( e.get( ) );
            } else if ( e->ground( ) ) {
                sink[ e->post( 0 ) ] = e.get( );
            } else {
                for ( int k = 0; k < e->posts( ); k++ )
                    gives[ e->post( k ) ] += e->into( k );
            }
        }
        std::vector<Pt> leaves;
        for ( auto& a : at )
            if ( a.second.size( ) == 1 && !sink.count( a.first ) )
                leaves.push_back( a.first );
        std::map<Elm*, bool> used;
        while ( !leaves.empty( ) ) {
            Pt p = leaves.back( );
            leaves.pop_back( );
            Elm* w = nullptr;
            for ( Elm* e : at[ p ] )
                if ( !used[ e ] )
                    w = e;
            if ( !w )
                continue;
            used[ w ] = true;
            bool first = w->post( 0 ) == p;
            Pt q = first ? w->post( 1 ) : w->post( 0 );
            double i = gives[ p ];  // what the parts at p (and beyond) give runs along the wire to q
            w->current = first ? i : -i;
            gives[ q ] += i;
            int open = 0;
            for ( Elm* e : at[ q ] )
                open += !used[ e ];
            if ( open == 1 && !sink.count( q ) )
                leaves.push_back( q );
        }
        for ( auto& s : sink )
            s.second->current = gives[ s.first ];  // into the ground
    }
    void run( double dots ) {  // the dots move on by each part's current
        wireCurrents( );
        for ( Part& e : elms ) {
            double add = e->current * dots;
            add = add > 8 ? 8 : add < -8 ? -8 : add;  // (never so far in a picture that they seem to run backwards)
            e->at = fmod( e->at + add, double( GRID ) );
        }
    }

    // ---- the file ----
    std::string options( ) const { return "$ " + std::to_string( flags ) + " " + js( dt ) + " " + js( speed ) + " " + js( curSpeed ) + " " + js( vRange ) + " " + js( pRange ) + " " + js( minDt ); }
    std::string text( ) const {
        std::string out = options( ) + "\n";  // his order: the options, the models, the parts, the scopes, the sliders, the hint
        for ( const std::string& m : models )
            out += m + "\n";
        for ( const Part& e : elms )
            out += e->line( ) + "\n";
        for ( size_t k = 0; k < scopes.size( ); k++ )
            if ( indexOf( scopes[ k ].elm ) >= 0 )
                out += scopes[ k ].line( indexOf( scopes[ k ].elm ), int( k ) ) + "\n";
        for ( const std::string& k : kept )
            out += k + "\n";
        return out;
    }
    int indexOf( const Elm* e ) const {
        for ( size_t k = 0; k < elms.size( ); k++ )
            if ( elms[ k ].get( ) == e )
                return int( k );
        return -1;
    }
    // A part taken out: its scopes go, and the lines that name parts by their place (a slider's, the hint's)
    // are put right, or go with it.
    void remove( Elm* e ) {
        int gone = indexOf( e );
        if ( gone < 0 )
            return;
        for ( size_t k = scopes.size( ); k-- > 0; )
            if ( scopes[ k ].elm == e )
                scopes.erase( scopes.begin( ) + long( k ) );
        for ( size_t k = kept.size( ); k-- > 0; ) {
            Words w( kept[ k ] );
            std::string kind = kindOf( w.word( ) );
            int places = kind == "&" ? 1 : kind == "h" ? 3 : 0, from = kind == "h" ? 2 : 1;
            bool drop = false;
            for ( int n = from; n <= places && n < int( w.w.size( ) ); n++ ) {
                int at = atoi( w.w[ size_t( n ) ].c_str( ) );
                drop = drop || at == gone;
                if ( at > gone )
                    w.w[ size_t( n ) ] = std::to_string( at - 1 );
            }
            if ( drop ) {
                kept.erase( kept.begin( ) + long( k ) );
            } else if ( places ) {
                w.at = 0;
                kept[ k ] = w.rest( );
            }
        }
        elms.erase( elms.begin( ) + gone );
        ready = false;
    }
    // A circuit read in place of what is here. -> how many of its parts are not known (kept, not worked out).
    int read( const std::string& file ) {
        elms.clear( ), kept.clear( ), models.clear( ), scopes.clear( ), reset( );
        flags = 1, dt = 5e-6, speed = 10.20027730826997, curSpeed = 50, vRange = 5, pRange = 50, minDt = 5e-11;
        int unknown = 0;
        size_t i = 0;
        while ( i < file.size( ) ) {
            size_t j = file.find( '\n', i );
            j = j == std::string::npos ? file.size( ) : j;
            std::string line = file.substr( i, j - i );
            i = j + 1;
            while ( !line.empty( ) && ( line.back( ) == '\r' || line.back( ) == ' ' ) )
                line.pop_back( );
            Words w( line );
            if ( w.w.empty( ) )
                continue;
            std::string type = kindOf( w.word( ) );
            if ( type == "$" ) {
                flags = w.count( 1 ), dt = w.num( 5e-6 ), speed = w.num( 10.2 ), curSpeed = w.num( 50 ), vRange = w.num( 5 ), pRange = w.num( 50 ), minDt = w.num( 5e-11 );
                auto held = []( double v, double lo, double hi, double none ) { return v != v ? none : v < lo ? lo : v > hi ? hi : v; };  // (a spoilt line is not a step of no time, nor one that is halved for ever)
                dt = held( dt, 1e-15, 1e3, 5e-6 ), minDt = held( minDt, 1e-18, dt, 5e-11 ), speed = held( speed, 0, 1e4, 10.2 ), curSpeed = held( curSpeed, 1, 100, 50 ), vRange = held( vRange, 1e-6, 1e9, 5 );
                continue;
            }
            if ( type == "o" ) {  // a scope
                Scope sc;
                sc.eno = w.count( -1 ), sc.speed = w.count( 64 );
                int value = w.count( 0 );
                std::string f = w.word( "0" );
                int bits = f[ 0 ] == 'x' ? int( strtol( f.c_str( ) + 1, nullptr, 16 ) ) : atoi( f.c_str( ) );
                sc.showV = bits & 2, sc.showI = bits & 1;
                if ( !( bits & 3 ) )
                    sc.showV = value != 3, sc.showI = value == 3;
                w.num( ), w.num( ), sc.position = w.count( 0 );
                sc.speed = sc.speed < 1 ? 1 : sc.speed;
                sc.raw = line, sc.rawSpeed = sc.speed, sc.rawV = sc.showV, sc.rawI = sc.showI;
                scopes.push_back( sc );
                continue;
            }
            if ( type == "\"" || type == "32" || type == "." || type == "!" ) {  // a model: a diode's, a transistor's, a subcircuit's, a logic chip's
                models.push_back( line ), learnModel( line );
                continue;
            }
            bool part = w.w.size( ) >= 6 && type != "h" && type != "&" && type != "%" && type != "?" && type != "B";
            for ( size_t k = 1; part && k < 6; k++ ) {
                char* end = nullptr;
                strtol( w.w[ k ].c_str( ), &end, 10 );
                part = end != w.w[ k ].c_str( ) && !*end;
            }
            if ( !part ) {
                kept.push_back( line );
                continue;
            }
            Part e = make( type );
            e->type = type;
            auto place = [ & ] { int v = w.count( ); return v > 100000 ? 100000 : v < -100000 ? -100000 : v; };  // (his are a few hundred: one of millions is a spoilt file, and not a line drawn for ever)
            e->x = place( ), e->y = place( ), e->x2 = place( ), e->y2 = place( ), e->flags = w.count( );
            e->read( w );
            e->tail = w.rest( );
            e->place( );
            e->volt.assign( size_t( e->posts( ) + e->inner( ) ), 0 );
            e->restore( );
            unknown += !strcmp( e->name( ), "?" );
            elms.push_back( std::move( e ) );
        }
        for ( size_t k = scopes.size( ); k-- > 0; ) {  // the scopes' parts, by their places
            Scope& sc = scopes[ k ];
            if ( sc.eno < 0 || sc.eno >= int( elms.size( ) ) )
                scopes.erase( scopes.begin( ) + long( k ) );
            else
                sc.elm = elms[ size_t( sc.eno ) ].get( );
        }
        return unknown;
    }
    // The space the circuit takes: -> false if there is nothing.
    bool bounds( int& x0, int& y0, int& x1, int& y1 ) const {
        x0 = y0 = INT32_MAX, x1 = y1 = INT32_MIN;
        for ( const Part& e : elms )
            for ( int k = 0; k < e->posts( ) || k < 2; k++ ) {
                Pt p = k < e->posts( ) ? e->post( k ) : Pt{ e->x2, e->y2 };
                x0 = p.x < x0 ? p.x : x0, y0 = p.y < y0 ? p.y : y0, x1 = p.x > x1 ? p.x : x1, y1 = p.y > y1 ? p.y : y1;
            }
        return !elms.empty( );
    }
};

}  // namespace cir
