// Circuit: the app, with no X in it (circuit.cpp puts it on the window; check_circuit.cpp drives it as a
// pointer does and looks at its pictures). The screen is 135 x 160:
//
//   the circuit    under the bar, right of the column: wires in their voltage's colour (grey at ground, green
//                  above, red below), yellow dots running with the current, each part's value beside it when
//                  there is room. The part the pointer is on is cyan and the bottom line tells it (a wand held
//                  over the glass is the pointer, so that is there before the touch). A post joined to nothing
//                  has a red dot; three or more joined, a white one.
//   the column     down the left edge, Sand's: the tools, an icon each, the chosen one in a white frame, the
//                  name of the one the pointer is on beside it. The hand (a touch on a switch throws it, on
//                  any other part opens its values; a drag slides the picture), the mover (a drag on a part's
//                  end moves that end, on its middle the part), ten parts to draw, and the remover.
//                  A part is DRAWN as in his: press where one end goes, drag, let go where the other goes;
//                  both ends go to the grid. A part of one post (a ground, a rail) is also put by a tap.
//   the bar        along the top, right of the desktop's arrow: run or stop, back to time zero, all the parts
//                  (a screen of tiles, Paint's: a tap takes one, and it is the column's twelfth icon from then
//                  on), the view's options, the sim.scopes, the menu.
//   the sim.scopes     along the bottom when there are any: a part's voltage (green) and current (yellow) against
//                  time, up to three side by side, each to its own scale.
//   the bottom     one line of small letters: the part under the pointer, or the time; an error in orange.
//
// What is tapped is a press and its release on the same thing (kit.h). The drum (the wheel) moves a mark over the
// column's and the bar's icons, which shows for half a second, and the drum's push (the key KP_Enter) takes the
// icon the mark is on (Kevin, 2026-12-25; kit.h's Mark); on a screen of tiles or a list it moves their mark and
// the push takes it; in an editor it is the value. The circuit's size, the drum's until then, is the bar's
// minus and plus. F1 and F2 (A, B) undo and redo, F3 (Next) the next tool, Return or space run and stop,
// Escape back a screen and from the circuit out of the app.
//
// The circuit is KEPT: every change is written to FOLDER/.circuit-now.txt (beside, then renamed over), and is
// there again at the next start, however the app ended. "Save" puts a copy beside it as circuit-0001.txt and
// so on (numbered: the board has no clock that keeps time). Those files are his format: his page opens them
// (File, Open File; or Import From Text). FOLDER is $CIRCUIT_FOLDER, or ~/Circuits.
#pragma once
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>

#include "parts.h"
#include "xml.h"

namespace cir {

// ---- what can be drawn ----
struct Kind {
    const char* type;
    int flags;
    const char* name;
    const char* words;  // its own words in a file, as a new one has them
    int dx, dy;         // where the far end of one put by a tap goes (0, 0: it is not put by a tap)
};
const Kind KINDS[] = {
    { "w", 0, "wire", "", 0, 0 },
    { "r", 0, "resistor", "1000", 0, 0 },
    { "c", 0, "capacitor", "0.00001 0 0.001", 0, 0 },
    { "l", 0, "inductor", "1 0", 0, 0 },
    { "g", 0, "ground", "", 0, 32 },
    { "v", 0, "DC source", "0 40 5 0 0 0.5", 0, 0 },
    { "s", 0, "switch", "1 false", 0, 0 },
    { "d", 2, "diode", "default", 0, 0 },
    { "t", 0, "NPN transistor", "1 0 0 100", 0, 0 },
    { "a", 8, "op-amp", "15 -15 1000000 0 0 100000", 0, 0 },
    { "v", 0, "AC source", "1 40 5 0 0 0.5", 0, 0 },
    { "v", 0, "square source", "2 40 5 0 0 0.5", 0, 0 },
    { "R", 0, "rail +5V", "0 40 5 0 0 0.5", 0, -32 },
    { "R", 0, "AC rail", "1 40 5 0 0 0.5", 0, -32 },
    { "R", 1, "clock", "2 100 2.5 2.5 0 0.5", -48, 0 },
    { "172", 0, "slider rail", "7 5 5 0 0 0.5 Voltage", 0, -32 },
    { "i", 0, "current source", "0.01", 0, 0 },
    { "S", 0, "2-way switch", "0 false 0", 0, 0 },
    { "174", 0, "potentiometer", "1000 0.5 Resistance", 0, 0 },
    { "z", 2, "zener diode", "default-zener", 0, 0 },
    { "162", 2, "LED", "default-led 1 0 0 0.01", 0, 0 },
    { "t", 0, "PNP transistor", "-1 0 0 100", 0, 0 },
    { "f", 0, "N-MOSFET", "1.5 0.02", 0, 0 },
    { "f", 1, "P-MOSFET", "1.5 0.02", 0, 0 },
    { "j", 0, "N-JFET", "-4 0.00125", 0, 0 },
    { "j", 1, "P-JFET", "-4 0.00125", 0, 0 },
    { "159", 0, "analog switch", "20 10000000000", 0, 0 },
    { "L", 0, "logic input", "0 false 5 0", -48, 0 },
    { "M", 0, "logic output", "2.5", 48, 0 },
    { "I", 0, "inverter", "0.5 5", 0, 0 },
    { "150", 0, "AND gate", "2 0 5", 0, 0 },
    { "151", 0, "NAND gate", "2 0 5", 0, 0 },
    { "152", 0, "OR gate", "2 0 5", 0, 0 },
    { "153", 0, "NOR gate", "2 0 5", 0, 0 },
    { "154", 0, "XOR gate", "2 0 5", 0, 0 },
    { "O", 0, "output", "", 48, 0 },
    { "p", 0, "voltmeter", "", 0, 0 },
    { "x", 0, "text", "24 text", 16, 0 },
    { "165", 0, "555 timer", "0", 32, 0 },
    { "155", 0, "D flip-flop", "0", 32, 0 },
    { "156", 0, "JK flip-flop", "0", 32, 0 },
    { "193", 0, "T flip-flop", "0", 32, 0 },
    { "164", 0, "counter", "4 0 0 0 0 true", 32, 0 },
    { "431", 0, "XNOR gate", "2 0 5", 0, 0 },
    { "182", 0, "Schmitt trigger", "0.5 1.66 3.33 5 0", 0, 0 },
    { "183", 0, "Schmitt inverter", "0.5 1.66 3.33 5 0", 0, 0 },
    { "160", 0, "analog 2-way", "20 10000000000", 0, 0 },
    { "170", 2, "sweep", "20 4000 5 0.1", 0, -48 },
    { "200", 0, "AM source", "1000 40 5", 0, -48 },
    { "201", 0, "FM source", "800 40 5 200", 0, -48 },
    { "A", 0, "antenna", "", 0, -48 },
    { "181", 0, "lamp", "300 100 120 0.4 0.4", 0, 0 },
    { "187", 0, "spark gap", "1000 1000000000 1000 0.001", 0, 0 },
    { "m", 0, "memristor", "100 16000 0 1e-8 1e-10 0", 0, 0 },
    { "370", 0, "ammeter", "0 0", 0, 0 },
    { "207", 0, "labeled node", "node", 48, 0 },
    { "368", 0, "test point", "0", 48, 0 },
    { "T", 0, "transformer", "4 1 0 0 0.999", 0, 0 },
    { "b", 0, "box", "", 0, 0 },
    { "423", 0, "line", "", 0, 0 },
};
const int KIND_COUNT = int( sizeof KINDS / sizeof KINDS[ 0 ] );
inline Part fresh( int kind, Pt a, Pt b ) {  // a new part of a kind, from a to b
    const Kind& k = KINDS[ kind ];
    Part e = make( k.type );
    e->x = a.x, e->y = a.y, e->x2 = b.x, e->y2 = b.y, e->flags = k.flags;
    Words w( k.words );
    e->read( w );
    e->tail = w.rest( );
    e->place( );
    e->volt.assign( size_t( e->posts( ) + e->inner( ) ), 0 );
    e->restore( );
    return e;
}

// ---- the tools, and where they stand ----
enum { T_HAND = -1, T_MOVE = -2, T_DELETE = -3 };  // (0 and up: a kind to draw)
const int COLUMN_CELLS = 13, RECENT_CELL = 11;
const int COLUMN_TOOL[ COLUMN_CELLS ] = { T_HAND, T_MOVE, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, T_DELETE };  // (the twelfth: the part last taken from the screen of parts; an op-amp to begin with)
enum { B_RUN, B_RESET, B_PARTS, B_VIEW, B_SCOPE, B_OUT, B_IN, B_MENU, BAR_CELLS };  // (B_OUT, B_IN: the circuit drawn smaller, larger. The drum did that until 2026-12-25; now it moves the mark: kit.h)
const char* const BAR_NAME[ BAR_CELLS ] = { "", "reset", "parts", "view", "sim.scopes", "smaller", "larger", "menu" };
const char* const START = "04 Transistors/04 Astable multivibrator.txt";  // what shows the first time the app is started: two transistors that take turns, and their scopes
const int INFO_H = 7, SCOPE_H = 30, SCOPES_MOST = 3, SCOPES_SHOWN = 4, UNDO_MOST = 16;  // (a scope added here pushes the oldest out at three; a file's are all kept, the first four shown)
const double ZOOMS[] = { 0.125, 0.1875, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0 };
const int ZOOM_COUNT = int( sizeof ZOOMS / sizeof ZOOMS[ 0 ] );

enum { G_HAND, G_MOVE, G_DELETE, G_WIRE, G_RES, G_CAP, G_COIL, G_GROUND, G_SOURCE, G_SWITCH, G_DIODE, G_NPN, G_PLAY, G_PAUSE, G_REWIND, G_CHIP, G_EYE, G_SCOPE, G_MENU, G_OPAMP, G_LESS, G_MORE, GLYPHS };
const char* const GLYPH[ GLYPHS ][ 9 ] = {
    { "#........", "##.......", "###......", "####.....", "#####....", "######...", "###......", "#..#.....", "....#...." },  // the hand: a pointer
    { "....#....", "...###...", "....#....", ".#..#..#.", "#########", ".#..#..#.", "....#....", "...###...", "....#...." },  // the mover
    { "#.......#", ".#.....#.", "..#...#..", "...#.#...", "....#....", "...#.#...", "..#...#..", ".#.....#.", "#.......#" },  // the remover
    { ".........", ".........", "##.....##", "##.....##", "#########", "##.....##", "##.....##", ".........", "........." },  // a wire
    { ".........", ".........", "..#...#..", ".#.#.#.#.", "#...#...#", ".........", ".........", ".........", "........." },  // a resistor
    { "...#.#...", "...#.#...", "...#.#...", "####.####", "...#.#...", "...#.#...", "...#.#...", ".........", "........." },  // a capacitor
    { ".........", ".........", ".#..#..#.", "#.##.##.#", "#.......#", ".........", ".........", ".........", "........." },  // a coil
    { "....#....", "....#....", "....#....", "#########", ".........", ".#######.", ".........", "...###...", "........." },  // a ground
    { "....#....", "....#....", ".#######.", ".........", "...###...", "....#....", "....#....", ".........", "........." },  // a battery
    { ".........", ".......#.", "......#..", ".....#...", "##..#..##", "..##.....", ".........", ".........", "........." },  // a switch
    { "..#...#..", "..##..#..", "..###.#..", "#########", "..###.#..", "..##..#..", "..#...#..", ".........", "........." },  // a diode
    { "......#..", "...#.#...", "...##....", "####.....", "...##....", "...#.#...", "......#..", ".........", "........." },  // a transistor
    { "..#......", "..##.....", "..###....", "..####...", "..#####..", "..####...", "..###....", "..##.....", "..#......" },  // run
    { "..##.##..", "..##.##..", "..##.##..", "..##.##..", "..##.##..", "..##.##..", "..##.##..", "..##.##..", "..##.##.." },  // stop
    { "#.....#..", "#....##..", "#...###..", "#..####..", "#.#####..", "#..####..", "#...###..", "#....##..", "#.....#.." },  // back to the start
    { ".#.#.#.#.", ".#.#.#.#.", "#########", "#.......#", "#.......#", "#.......#", "#########", ".#.#.#.#.", ".#.#.#.#." },  // all the parts: a chip
    { ".........", "..#####..", ".#.....#.", "#..###..#", "#..###..#", "#..###..#", ".#.....#.", "..#####..", "........." },  // the view: an eye
    { "#########", "#.......#", "#.##....#", "##..#...#", "#...#..##", "#....##.#", "#.......#", "#########", "........." },  // the sim.scopes
    { ".........", "#########", ".........", ".........", "#########", ".........", ".........", "#########", "........." },  // the menu
    { "##.......", "#.##.....", "#...##...", "#.....##.", "#.......#", "#.....##.", "#...##...", "#.##.....", "##......." },  // an op-amp
    { ".........", ".........", ".........", ".#######.", ".#######.", ".........", ".........", ".........", "........." },  // smaller: a minus
    { "....#....", "....#....", "....#....", ".#######.", ".#######.", "....#....", "....#....", "....#....", "........." },  // larger: a plus
};
const int KIND_GLYPH[ 10 ] = { G_WIRE, G_RES, G_CAP, G_COIL, G_GROUND, G_SOURCE, G_SWITCH, G_DIODE, G_NPN, G_OPAMP };  // the column's ten kinds

// ---- files ----
inline bool readFile( const std::string& path, std::string& out ) {
    FILE* f = fopen( path.c_str( ), "rb" );
    if ( !f )
        return false;
    out.clear( );
    char buf[ 4096 ];
    size_t n;
    while ( ( n = fread( buf, 1, sizeof buf, f ) ) > 0 && out.size( ) < 4u << 20 )
        out.append( buf, n );
    fclose( f );
    return true;
}
inline bool writeWhole( const std::string& path, const std::string& text ) {  // beside it, on the card, then in its place: never half a file
    std::string beside = path + ".new";
    FILE* f = fopen( beside.c_str( ), "wb" );
    if ( !f )
        return false;
    bool ok = fwrite( text.data( ), 1, text.size( ), f ) == text.size( ) && fflush( f ) == 0 && fsync( fileno( f ) ) == 0;
    ok = fclose( f ) == 0 && ok;
    return ok && rename( beside.c_str( ), path.c_str( ) ) == 0;
}
inline std::vector<std::string> listing( const std::string& folder, bool folders ) {  // the names in a folder (not dot names), sorted
    std::vector<std::string> names;
    if ( DIR* d = opendir( folder.c_str( ) ) ) {
        while ( dirent* e = readdir( d ) ) {
            std::string name = e->d_name;
            struct stat st;
            if ( name[ 0 ] == '.' || stat( ( folder + "/" + name ).c_str( ), &st ) )
                continue;
            if ( folders ? S_ISDIR( st.st_mode ) : S_ISREG( st.st_mode ) && name.size( ) > 4 && ( name.substr( name.size( ) - 4 ) == ".txt" || name.substr( name.size( ) - 4 ) == ".xml" ) )
                names.push_back( name );
        }
        closedir( d );
    }
    std::sort( names.begin( ), names.end( ) );
    return names;
}
inline std::string shownName( std::string name ) {  // "03 Voltage divider.txt" as it is listed: "Voltage divider"
    if ( name.size( ) > 4 && ( name.substr( name.size( ) - 4 ) == ".txt" || name.substr( name.size( ) - 4 ) == ".xml" ) )
        name = name.substr( 0, name.size( ) - 4 );
    size_t i = 0;
    while ( i < name.size( ) && name[ i ] >= '0' && name[ i ] <= '9' )
        i++;
    return i && i < name.size( ) && name[ i ] == ' ' ? name.substr( i + 1 ) : name;
}

// ---- the app ----
enum Where { MAIN, PARTS, VIEW, SCOPES, MENU, EXAMPLES, EXAMPLE, FILES, VALUES, EDITOR, ABOUT };
enum { V_DOTS = 100, V_VOLTS, V_VALUES, V_GRID, V_EURO, V_FIT, V_ZOOM, V_SPEED, V_CURRENT, V_STEP, V_RANGE,
       M_EXAMPLES = 200, M_OPEN, M_SAVE, M_NEW, M_UNDO, M_REDO, M_FIT, M_VIEW, M_ABOUT,
       S_ADD = 300, S_CLEAR, S_ITEM = 310,  // (S_ITEM + 10 * scope + what)
       P_FLIP = 400, P_SCOPE, P_DELETE, F_DELETING = 500, F_FILE = 1000 };
struct Circuit : App {
    Sim sim;
    View view;
    std::string folder, examples;
    int tool = T_HAND, recent = 9;
    Where where = MAIN;
    bool running = true, dirty = true, changed = false;  // changed: the circuit is to be written to the card
    int px = SW / 2, py = SH / 2;
    int overBar = -1, overCol = -1, pressedBar = -1, pressedCol = -1;
    kit::Mark mark;  // the drum's mark (kit.h; not chips.h's Mark, a part): over the column's cells, then the bar's
    static constexpr int RING_OF = COLUMN_CELLS + BAR_CELLS;
    void takeMarked( ) {  // the drum's push: what the mark stands on, as a tap on it
        if ( mark.at < COLUMN_CELLS )
            tool = toolAt( mark.at ), picking = false;
        else
            barTap( mark.at - COLUMN_CELLS );
    }
    Elm* lit = nullptr;       // the part under the pointer
    // a touch on the circuit
    bool down = false, slid = false;
    int downX = 0, downY = 0;
    double downOx = 0, downOy = 0;
    Pt from = { 0, 0 }, to = { 0, 0 };
    Elm* held = nullptr;
    int heldEnd = -1;          // 0, 1: that end; 2: all of it
    int heldAt[ 4 ] = { 0, 0, 0, 0 };
    std::string before;        // the circuit as it was when the touch came down (undo, if it changes)
    bool picking = false;      // the next part touched gets a scope
    std::vector<std::string> undo, redo;
    std::string note;          // a word on the bottom line for a while
    double noteUntil = 0, clock = 0, due = 0, wrote = 0;
    int unknown = 0;
    double stepsRate = 0;
    // the other screens
    Tiles tiles;
    List list;
    Editor editor;
    Elm* editing = nullptr;    // the part whose values show
    int field = -1, option = -1;
    std::string category, sure;
    std::string shelf;  // a folder of the examples that holds folders, opened ("09 Falstad's own"); empty: the examples' own folders
    std::string shelfPath( ) const { return shelf.empty( ) ? examples : examples + "/" + shelf; }
    bool deleting = false;

    Circuit( const std::string& folder_, const std::string& examples_ ) : folder( folder_ ), examples( examples_ ) {
        mkdir( folder.c_str( ), 0755 );
        std::string text;
        if ( ( !readFile( folder + "/.circuit-now.txt", text ) || text.empty( ) ) && !readFile( examples + "/" + START, text ) ) {  // (the first time: an example that moves by itself)
            std::vector<std::string> cats = listing( examples, true );
            std::vector<std::string> files = cats.empty( ) ? std::vector<std::string>( ) : listing( examples + "/" + cats[ 0 ], false );
            if ( files.empty( ) || !readFile( examples + "/" + cats[ 0 ] + "/" + files[ 0 ], text ) )
                text = "$ 1 0.000005 10.20027730826997 50 5 50 5e-11\nv 64 240 64 64 0 0 40 5 0 0 0.5\nr 64 64 240 64 0 1000\nr 240 64 240 240 0 1000\nw 240 240 64 240 0\n";  // (never an empty screen)
        }
        load( text );
    }

    // ---- where things are ----
    Strip bar( ) const { return { { ARROW.w, 0, SW - ARROW.w, BAR_H }, BAR_CELLS, false }; }
    Strip column( ) const { return { { 0, BAR_H, COL_W, SH - BAR_H }, COLUMN_CELLS, true }; }
    Rect canvas( ) const { return { COL_W, BAR_H, SW - COL_W, SH - BAR_H - INFO_H - ( sim.scopes.empty( ) ? 0 : SCOPE_H ) }; }
    int toolAt( int cell ) const { return cell == RECENT_CELL ? recent : COLUMN_TOOL[ cell ]; }
    std::string toolName( int t ) const { return t == T_HAND ? "hand" : t == T_MOVE ? "move" : t == T_DELETE ? "remove" : KINDS[ t ].name; }
    int grid( ) const { return ( sim.flags & 2 ) ? 8 : GRID; }
    Pt snap( int sx, int sy ) const {
        int g = grid( );
        return { int( floor( view.CX( sx ) / g + 0.5 ) ) * g, int( floor( view.CY( sy ) / g + 0.5 ) ) * g };
    }
    Elm* partAt( int sx, int sy ) const {  // the part within six pixels of a place on the screen
        double cx = view.CX( sx ), cy = view.CY( sy ), best = 6 / view.s;
        Elm* found = nullptr;
        for ( const Part& e : sim.elms ) {
            double d = e->away( cx, cy );
            if ( d < best )
                best = d, found = e.get( );
        }
        return found;
    }
    void setView( ) {
        Rect c = canvas( );
        view.cx = c.x + c.w / 2, view.cy = c.y + c.h / 2;
        view.dots = sim.flags & 1, view.volts = !( sim.flags & 4 ), view.values = !( sim.flags & 16 ), view.range = sim.vRange > 0 ? sim.vRange : 5;
    }
    void fit( ) {  // all of the circuit on the screen, as large as it goes
        setView( );
        int x0, y0, x1, y1;
        Rect c = canvas( );
        view.s = 0.5, view.ox = view.oy = 0;
        if ( !sim.bounds( x0, y0, x1, y1 ) )
            return;
        view.s = ZOOMS[ 0 ];
        for ( int z = ZOOM_COUNT - 3; z >= 0; z-- )
            if ( ( x1 - x0 + 24 ) * ZOOMS[ z ] <= c.w && ( y1 - y0 + 24 ) * ZOOMS[ z ] <= c.h ) {
                view.s = ZOOMS[ z ];
                break;
            }
        view.ox = ( x0 + x1 ) / 2.0, view.oy = ( y0 + y1 ) / 2.0;
    }
    void zoom( int way ) {
        int z = 0;
        for ( int k = 0; k < ZOOM_COUNT; k++ )
            if ( fabs( ZOOMS[ k ] - view.s ) < fabs( ZOOMS[ z ] - view.s ) )
                z = k;
        z = z + way < 0 ? 0 : z + way >= ZOOM_COUNT ? ZOOM_COUNT - 1 : z + way;
        view.s = ZOOMS[ z ], dirty = true;
    }

    // ---- the circuit changed ----
    void load( std::string text ) {  // a circuit in place of what is here: his lines of words, or his newer XML
        sim.scopes.clear( ), lit = held = editing = nullptr;
        std::vector<std::string> strange;
        if ( isXml( text ) )
            text = legacy( text, strange );
        unknown = sim.read( text );
        for ( const std::string& one : strange ) {  // kinds the XML names that are not here: shown, and told by that name
            Words w( one );
            Part e = make( "?" );
            e->tail = w.word( ), e->x = w.count( ), e->y = w.count( ), e->x2 = w.count( ), e->y2 = w.count( ), e->flags = w.count( );
            e->volt.assign( 2, 0 );
            sim.elms.push_back( std::move( e ) ), unknown++;
        }
        sim.analyse( );
        fit( );
        dirty = true;
    }
    void say( const std::string& what, double seconds = 3 ) { note = what, noteUntil = clock + seconds, dirty = true; }
    void touched( const std::string& was ) {  // the circuit is not what `was` was: undo has that, the sum is made again, the card gets it
        undo.push_back( was ), redo.clear( );
        if ( int( undo.size( ) ) > UNDO_MOST )
            undo.erase( undo.begin( ) );
        sim.ready = false, sim.error.clear( ), changed = dirty = true;
    }
    void back( std::vector<std::string>& fromStack, std::vector<std::string>& toStack ) {
        if ( fromStack.empty( ) )
            return say( "nothing to undo" );
        toStack.push_back( sim.text( ) );
        std::string text = fromStack.back( );
        fromStack.pop_back( );
        double s = view.s, ox = view.ox, oy = view.oy;
        load( text );
        view.s = s, view.ox = ox, view.oy = oy, changed = true;
    }
    void remove( Elm* e ) {
        std::string was = sim.text( );
        sim.remove( e );
        lit = held = editing = nullptr;
        touched( was ), setView( );
    }
    void addScope( Elm* e ) {
        if ( int( sim.scopes.size( ) ) >= SCOPES_MOST )
            sim.scopes.erase( sim.scopes.begin( ) );
        Scope s;
        s.elm = e;
        sim.scopes.push_back( s );
        setView( ), dirty = true;
    }
    std::string save( ) {  // a copy beside the kept one, numbered -> its name ("" if it could not be written)
        int most = 0;
        for ( const std::string& n : listing( folder, false ) )
            if ( n.compare( 0, 8, "circuit-" ) == 0 )
                most = std::max( most, atoi( n.c_str( ) + 8 ) );
        char name[ 40 ];
        snprintf( name, sizeof name, "circuit-%04d.txt", most + 1 );
        if ( !writeWhole( folder + "/" + name, sim.text( ) ) )
            return "";
        // beside it a page that opens the circuit in his: a link with the whole circuit in it (his ?cct=)
        std::string stem = std::string( name ).substr( 0, strlen( name ) - 4 ), url = "https://www.falstad.com/circuit/circuitjs.html?cct=";
        for ( unsigned char ch : sim.text( ) ) {
            char hex[ 4 ];
            if ( isalnum( ch ) || ch == '-' || ch == '_' || ch == '.' || ch == '~' )
                url += char( ch );
            else
                snprintf( hex, sizeof hex, "%%%02X", ch ), url += hex;
        }
        writeWhole( folder + "/" + stem + ".html", "<!DOCTYPE html>\n<meta charset=\"utf-8\">\n<title>" + stem + "</title>\n<meta http-equiv=\"refresh\" content=\"0; url=" + url + "\">\n<p><a href=\"" + url + "\">" + stem +
                                                       ": open in Falstad's circuit simulator</a></p>\n" );
        return name;
    }

    // ---- the other screens, made ----
    void go( Where w ) { where = w, dirty = true, overBar = overCol = pressedBar = pressedCol = -1, down = false; }
    void openParts( ) {
        tiles = Tiles( );
        tiles.title = "Parts", tiles.cols = 5;
        for ( int k = 0; k < KIND_COUNT; k++ )
            tiles.tiles.push_back( { k, KINDS[ k ].name, nullptr, "", INK, tool == k } );
        go( PARTS );
    }
    static std::string onOff( bool on ) { return on ? "on" : "off"; }
    void openView( ) {
        list = List( );
        list.title = "View";
        list.rows = { { V_DOTS, "Current dots", onOff( sim.flags & 1 ) }, { V_VOLTS, "Voltage colour", onOff( !( sim.flags & 4 ) ) }, { V_VALUES, "Values", onOff( !( sim.flags & 16 ) ) },
                      { V_GRID, "Small grid", onOff( sim.flags & 2 ) }, { V_EURO, "Box resistors", onOff( view.euro ) }, { V_FIT, "Fit to screen", "" }, { V_ZOOM, "Zoom", si( view.s * 100, "%" ) },
                      { V_SPEED, "Sim speed", si( sim.speed ) }, { V_CURRENT, "Dot speed", si( sim.curSpeed ) }, { V_STEP, "Time step", si( sim.dt, "s" ) }, { V_RANGE, "Volts for full", si( sim.vRange, "V" ) } };
        go( VIEW );
    }
    void openScopes( ) {
        list = List( );
        list.title = "Scopes";
        list.rows.push_back( { S_ADD, "Add: touch a part", "" } );
        for ( int k = 0; k < int( sim.scopes.size( ) ); k++ ) {
            std::string n = std::to_string( k + 1 ) + " " + sim.scopes[ size_t( k ) ].elm->name( );
            list.rows.push_back( { S_ITEM + 10 * k, n + " volts", onOff( sim.scopes[ size_t( k ) ].showV ) } );
            list.rows.push_back( { S_ITEM + 10 * k + 1, n + " amps", onOff( sim.scopes[ size_t( k ) ].showI ) } );
            list.rows.push_back( { S_ITEM + 10 * k + 2, n + " speed", std::to_string( sim.scopes[ size_t( k ) ].speed ) } );
            list.rows.push_back( { S_ITEM + 10 * k + 3, n + " remove", "" } );
        }
        if ( !sim.scopes.empty( ) )
            list.rows.push_back( { S_CLEAR, "Remove all", "" } );
        go( SCOPES );
    }
    void openMenu( ) {
        list = List( );
        list.title = "Menu";
        list.rows = { { M_EXAMPLES, "Examples", "" }, { M_OPEN, "Open", "" }, { M_SAVE, "Save", "" }, { M_NEW, "New (empty)", "" }, { M_UNDO, "Undo", std::to_string( undo.size( ) ) },
                      { M_REDO, "Redo", std::to_string( redo.size( ) ) }, { M_FIT, "Fit to screen", "" }, { M_VIEW, "View options", "" }, { M_ABOUT, "About", "" } };
        go( MENU );
    }
    void openExamples( ) {
        list = List( );
        list.title = shelf.empty( ) ? "Examples" : shownName( shelf );
        std::vector<std::string> cats = listing( shelfPath( ), true );
        for ( int k = 0; k < int( cats.size( ) ); k++ ) {  // beside each: how many circuits; a folder of folders says how many of those, and that it opens
            size_t files = listing( shelfPath( ) + "/" + cats[ size_t( k ) ], false ).size( ), inner = listing( shelfPath( ) + "/" + cats[ size_t( k ) ], true ).size( );
            list.rows.push_back( { F_FILE + k, shownName( cats[ size_t( k ) ] ), inner ? std::to_string( inner ) + ">" : std::to_string( files ) } );
        }
        if ( cats.empty( ) )
            list.rows.push_back( { NONE, "none found", "", INK } );
        go( EXAMPLES );
    }
    void openExample( const std::string& cat ) {
        category = cat;
        list = List( );
        list.title = shownName( cat );
        std::vector<std::string> files = listing( shelfPath( ) + "/" + cat, false );
        for ( int k = 0; k < int( files.size( ) ); k++ )
            list.rows.push_back( { F_FILE + k, shownName( files[ size_t( k ) ] ), "" } );
        go( EXAMPLE );
    }
    std::vector<std::string> saved( ) const {  // the saved circuits, the newest first
        std::vector<std::string> files = listing( folder, false );
        std::reverse( files.begin( ), files.end( ) );
        return files;
    }
    void openFiles( ) {
        list = List( );
        list.title = deleting ? "Delete which?" : "Open";
        std::vector<std::string> files = saved( );
        for ( int k = 0; k < int( files.size( ) ); k++ )
            list.rows.push_back( { F_FILE + k, shownName( files[ size_t( k ) ] ), deleting && files[ size_t( k ) ] == sure ? "sure?" : "", deleting ? ORANGE : RING } );
        if ( files.empty( ) )
            list.rows.push_back( { NONE, "nothing saved yet", "", INK } );
        else
            list.rows.push_back( { F_DELETING, deleting ? "Done deleting" : "Delete...", "", INK } );
        go( FILES );
    }
    void openValues( Elm* e ) {
        editing = e;
        list = List( );
        list.title = e->name( );
        Edit ed;
        e->edit( ed );
        for ( int k = 0; k < int( ed.fields.size( ) ); k++ )
            list.rows.push_back( { k, ed.fields[ size_t( k ) ].name, ed.fields[ size_t( k ) ].shown( ) } );
        if ( e->posts( ) >= 2 )
            list.rows.push_back( { P_FLIP, "Flip end for end", "" } );
        if ( e->posts( ) >= 1 )
            list.rows.push_back( { P_SCOPE, "Scope it", "" } );
        list.rows.push_back( { P_DELETE, "Remove it", "", ORANGE } );
        go( VALUES );
    }
    void openAbout( ) {
        list = List( );
        list.title = "About";
        for ( const char* s : { "Circuit: after Paul", "Falstad's simulator", "falstad.com/circuit", "", "Saved circuits are", "his format. On a", "computer: his page,", "File, Open File." } )
            list.rows.push_back( { NONE, s, "", INK } );
        if ( unknown )
            list.rows.push_back( { NONE, std::to_string( unknown ) + " parts not known", "", ORANGE } );
        go( ABOUT );
    }
    void openEditor( const Field& f ) { editor.open( f ), go( EDITOR ); }

    // ---- taps on the other screens ----
    void optionField( int id ) {
        Field f;
        option = id;
        if ( id == V_SPEED )
            f.name = "Sim speed", f.v = sim.speed, f.lo = 0.01, f.hi = 1000;
        else if ( id == V_CURRENT )
            f.kind = Field::COUNT, f.name = "Dot speed", f.v = sim.curSpeed, f.lo = 1, f.hi = 100;
        else if ( id == V_STEP )
            f.name = "Time step", f.unit = "s", f.v = sim.dt, f.lo = 1e-12, f.hi = 1;
        else
            f.name = "Volts for full colour", f.unit = "V", f.v = sim.vRange, f.lo = 0.01, f.hi = 1e6;
        field = -1, openEditor( f );
    }
    void taken( int id ) {  // a tap on a tile or a row gave this
        if ( id == NONE || id == MORE )
            return void( dirty = true );
        if ( id == BACK ) {  // the screen before: an example's list to the examples, those and the files to the menu, the rest to the circuit
            if ( where == EXAMPLE )
                return openExamples( );
            if ( where == EXAMPLES && !shelf.empty( ) )  // out of a folder of folders
                return shelf.clear( ), openExamples( );
            if ( where == EXAMPLES || where == FILES || where == ABOUT )
                return openMenu( );
            return go( MAIN );
        }
        if ( where == PARTS ) {
            tool = id;
            bool inColumn = false;
            for ( int c = 0; c < COLUMN_CELLS; c++ )
                inColumn = inColumn || ( c != RECENT_CELL && COLUMN_TOOL[ c ] == id );
            recent = inColumn ? recent : id;
            go( MAIN );
        } else if ( where == VIEW ) {
            std::string was = sim.options( );
            if ( id == V_DOTS )
                sim.flags ^= 1;
            else if ( id == V_VOLTS )
                sim.flags ^= 4;
            else if ( id == V_VALUES )
                sim.flags ^= 16;
            else if ( id == V_GRID )
                sim.flags ^= 2;
            else if ( id == V_EURO )
                view.euro = !view.euro;
            else if ( id == V_FIT )
                return fit( ), go( MAIN );
            else if ( id == V_ZOOM )
                zoom( view.s >= 1 ? -6 : 1 );
            else
                return optionField( id );
            changed = changed || was != sim.options( );
            int top = list.top;
            setView( ), openView( ), list.top = top;
        } else if ( where == SCOPES ) {
            if ( id == S_ADD )
                return picking = true, go( MAIN ), say( "touch a part to scope", 6 );
            if ( id == S_CLEAR )
                return sim.scopes.clear( ), setView( ), go( MAIN );
            int k = ( id - S_ITEM ) / 10, what = ( id - S_ITEM ) % 10;
            if ( k < 0 || k >= int( sim.scopes.size( ) ) )
                return;
            Scope& s = sim.scopes[ size_t( k ) ];
            if ( what == 0 )
                s.showV = !s.showV;
            else if ( what == 1 )
                s.showI = !s.showI;
            else if ( what == 2 )
                s.speed = s.speed >= 1024 ? 1 : s.speed * 2, s.clear( ), changed = true;
            else
                sim.scopes.erase( sim.scopes.begin( ) + k ), setView( );
            openScopes( );
        } else if ( where == MENU ) {
            if ( id == M_EXAMPLES )
                shelf.clear( ), openExamples( );
            else if ( id == M_OPEN )
                deleting = false, sure.clear( ), openFiles( );
            else if ( id == M_SAVE ) {
                std::string name = save( );
                go( MAIN ), say( name.empty( ) ? "could not save" : "saved " + shownName( name ), 4 );
            } else if ( id == M_NEW ) {
                std::string was = sim.text( );
                load( sim.options( ) + "\n" ), touched( was ), go( MAIN );
            } else if ( id == M_UNDO )
                back( undo, redo ), go( MAIN );
            else if ( id == M_REDO )
                back( redo, undo ), go( MAIN );
            else if ( id == M_FIT )
                fit( ), go( MAIN );
            else if ( id == M_VIEW )
                openView( );
            else if ( id == M_ABOUT )
                openAbout( );
        } else if ( where == EXAMPLES ) {
            std::vector<std::string> cats = listing( shelfPath( ), true );
            if ( id - F_FILE >= 0 && id - F_FILE < int( cats.size( ) ) ) {
                const std::string& cat = cats[ size_t( id - F_FILE ) ];
                if ( shelf.empty( ) && !listing( examples + "/" + cat, true ).empty( ) )  // a folder of folders: its folders
                    shelf = cat, openExamples( );
                else
                    openExample( cat );
            }
        } else if ( where == EXAMPLE || ( where == FILES && id >= F_FILE ) ) {
            bool example = where == EXAMPLE;
            std::vector<std::string> files = example ? listing( shelfPath( ) + "/" + category, false ) : saved( );
            if ( id - F_FILE < 0 || id - F_FILE >= int( files.size( ) ) )
                return;
            std::string name = files[ size_t( id - F_FILE ) ], text;
            if ( !example && deleting ) {
                if ( sure == name )
                    unlink( ( folder + "/" + name ).c_str( ) ), unlink( ( folder + "/" + name.substr( 0, name.size( ) - 4 ) + ".html" ).c_str( ) ), sure.clear( );
                else
                    sure = name;
                int top = list.top;
                return openFiles( ), void( list.top = top );
            }
            if ( !readFile( ( example ? shelfPath( ) + "/" + category : folder ) + "/" + name, text ) )
                return say( "could not read it" );
            std::string was = sim.text( );
            load( text ), touched( was ), undo.pop_back( ), undo.push_back( was ), running = true, sim.reset( ), go( MAIN );
            say( shownName( name ) + ( unknown ? ": " + std::to_string( unknown ) + " parts not known" : "" ), 4 );
        } else if ( where == FILES ) {
            if ( id == F_DELETING )
                deleting = !deleting, sure.clear( ), openFiles( );
        } else if ( where == VALUES && editing ) {
            if ( id == P_DELETE )
                return remove( editing ), go( MAIN );
            if ( id == P_SCOPE )
                return addScope( editing ), go( MAIN );
            if ( id == P_FLIP ) {
                std::string was = sim.text( );
                std::swap( editing->x, editing->x2 ), std::swap( editing->y, editing->y2 ), editing->place( );
                return touched( was ), go( MAIN );
            }
            Edit ed;
            editing->edit( ed );
            if ( id < 0 || id >= int( ed.fields.size( ) ) )
                return;
            field = id;
            if ( ed.fields[ size_t( id ) ].kind == Field::FLAG ) {
                Field f = ed.fields[ size_t( id ) ];
                f.v = f.v == 0;
                apply( f );
                int top = list.top;
                openValues( editing ), list.top = top;
            } else {
                openEditor( ed.fields[ size_t( id ) ] );
            }
        }
    }
    void apply( const Field& f ) {  // a value of the part being edited, set
        if ( !editing || field < 0 )
            return;
        std::string was = sim.text( );
        Edit ed;
        ed.apply = field, ed.from = &f;
        editing->edit( ed );
        editing->place( );
        if ( sim.text( ) != was )
            touched( was );
    }
    void editorDone( int result ) {
        if ( result == 0 )
            return void( dirty = true );
        if ( field >= 0 && editing ) {
            if ( result > 0 )
                apply( editor.f );
            return openValues( editing );
        }
        if ( result > 0 ) {
            double v = editor.f.v;
            if ( option == V_SPEED )
                sim.speed = v;
            else if ( option == V_CURRENT )
                sim.curSpeed = v;
            else if ( option == V_STEP )
                sim.dt = v, sim.ready = false;
            else if ( option == V_RANGE )
                sim.vRange = v;
            changed = true, setView( );
        }
        openView( );
    }

    // ---- the pointer ----
    void move( int x, int y ) override {
        px = x, py = y;
        if ( where == PARTS )
            return tiles.move( x, y ), void( dirty = true );
        if ( where == EDITOR )
            return editor.move( x, y ), void( dirty = true );
        if ( where != MAIN )
            return list.move( x, y ), void( dirty = true );
        int b = down ? -1 : bar( ).at( x, y, 1 ), c = down || b >= 0 ? -1 : column( ).at( x, y, 1 );
        Elm* over = b < 0 && c < 0 && in( canvas( ), x, y ) && !( down && tool >= 0 ) ? partAt( x, y ) : nullptr;
        if ( down && held )
            over = held;
        if ( b != overBar || c != overCol || over != lit )
            overBar = b, overCol = c, lit = over, dirty = true;
        if ( !down )
            return;
        if ( abs( x - downX ) > 2 || abs( y - downY ) > 2 )
            slid = true;
        if ( tool >= 0 && !picking ) {
            Pt p = snap( x, y );
            if ( !( p == to ) )
                to = p, dirty = true;
        } else if ( tool == T_MOVE && held && slid ) {
            int g = grid( );
            int dx = int( floor( ( x - downX ) / view.s / g + 0.5 ) ) * g, dy = int( floor( ( y - downY ) / view.s / g + 0.5 ) ) * g;
            int was[ 4 ] = { held->x, held->y, held->x2, held->y2 };
            if ( heldEnd != 1 )
                held->x = heldAt[ 0 ] + dx, held->y = heldAt[ 1 ] + dy;
            if ( heldEnd != 0 )
                held->x2 = heldAt[ 2 ] + dx, held->y2 = heldAt[ 3 ] + dy;
            if ( was[ 0 ] != held->x || was[ 1 ] != held->y || was[ 2 ] != held->x2 || was[ 3 ] != held->y2 )
                held->place( ), sim.ready = false, dirty = true;
        } else if ( slid ) {  // the picture slid
            view.ox = downOx - ( x - downX ) / view.s, view.oy = downOy - ( y - downY ) / view.s, dirty = true;
        }
    }
    void press( int x, int y ) override {
        px = x, py = y;
        if ( where == PARTS )
            return tiles.press( x, y ), void( dirty = true );
        if ( where == EDITOR )
            return editor.press( x, y ), void( dirty = true );
        if ( where != MAIN )
            return list.press( x, y ), void( dirty = true );
        pressedBar = bar( ).at( x, y, 1 ), pressedCol = pressedBar >= 0 ? -1 : column( ).at( x, y, 1 );
        dirty = true;
        if ( pressedCol >= 0 ) {
            // A column's tool is taken as it is touched, as Sand's and Semi's are (Kevin, 2026-12-26, of Semi: "we need to be
            // able to tap the icons at the sides, right now it only works to pick them with the drum": a wand comes down and
            // goes up a few pixels apart). The bar's icons open screens and do things: those wait for the release.
            mark.at = pressedCol, tool = toolAt( pressedCol ), picking = false, pressedCol = -1;
            return;
        }
        if ( pressedBar >= 0 || !in( canvas( ), x, y ) )
            return;
        down = true, slid = false, downX = x, downY = y, downOx = view.ox, downOy = view.oy;
        from = to = snap( x, y );
        held = partAt( x, y ), heldEnd = 2;
        before = sim.text( );
        if ( held ) {
            heldAt[ 0 ] = held->x, heldAt[ 1 ] = held->y, heldAt[ 2 ] = held->x2, heldAt[ 3 ] = held->y2;
            double cx = view.CX( x ), cy = view.CY( y ), near = 6 / view.s, d0 = hypot( cx - held->x, cy - held->y ), d1 = hypot( cx - held->x2, cy - held->y2 );
            heldEnd = held->posts( ) >= 1 && d0 < near && d0 <= d1 ? 0 : d1 < near ? 1 : 2;
        }
    }
    void release( int x, int y ) override {
        px = x, py = y;
        if ( where == PARTS )
            return taken( tiles.release( x, y ) );
        if ( where == EDITOR )
            return editorDone( editor.release( x, y ) );
        if ( where != MAIN )
            return taken( list.release( x, y ) );
        dirty = true;
        int b = pressedBar, c = pressedCol;
        pressedBar = pressedCol = -1;
        if ( b >= 0 ) {
            if ( bar( ).at( x, y, 1 ) == b )
                mark.at = COLUMN_CELLS + b, barTap( b );  // (the drum goes on from what was tapped)
            return;
        }
        if ( c >= 0 ) {
            if ( column( ).at( x, y, 1 ) == c )
                mark.at = c, tool = toolAt( c ), picking = false;
            return;
        }
        if ( !down )
            return;
        down = false;
        Elm* on = held;
        held = nullptr;
        if ( picking ) {
            if ( on && !slid )
                addScope( on ), picking = false, say( std::string( "scope: " ) + on->name( ) );
            return;
        }
        if ( tool >= 0 ) {  // a part drawn from where the press came down to here; or put by a tap
            const Kind& k = KINDS[ tool ];
            Pt a = from, e = to;
            if ( a == e && ( k.dx || k.dy ) )
                e = { a.x + k.dx, a.y + k.dy };
            if ( a == e )
                return say( "drag to draw it" );
            sim.elms.push_back( fresh( tool, a, e ) );
            touched( before );
        } else if ( tool == T_MOVE ) {
            if ( on && ( on->x != heldAt[ 0 ] || on->y != heldAt[ 1 ] || on->x2 != heldAt[ 2 ] || on->y2 != heldAt[ 3 ] ) )
                touched( before );
        } else if ( tool == T_DELETE ) {
            if ( on && !slid )
                remove( on );
        } else if ( on && !slid ) {  // the hand: a switch thrown, or the part's values
            if ( on->tap( ) )
                touched( before );
            else
                openValues( on );
        }
    }
    void barTap( int b ) {
        if ( b == B_RUN ) {
            if ( !sim.error.empty( ) )  // (after an error: from time zero, the sum made again)
                sim.reset( ), running = true;
            else
                running = !running;
        } else if ( b == B_RESET )
            sim.reset( ), running = true, say( "time zero" );
        else if ( b == B_PARTS )
            openParts( );
        else if ( b == B_VIEW )
            openView( );
        else if ( b == B_SCOPE )
            openScopes( );
        else if ( b == B_OUT || b == B_IN )
            zoom( b == B_IN ? 1 : -1 );
        else
            openMenu( );
        for ( Scope& s : sim.scopes )
            if ( b == B_RESET )
                s.at = s.filled = s.steps = 0;
    }
    void wheel( int way ) override {
        dirty = true;
        if ( where == MAIN )
            mark.turn( way, RING_OF );  // (the drum points; its push takes. The circuit's size is the bar's minus and plus now, and the keys - and =)
        else if ( where == PARTS )
            tiles.wheel( way );
        else if ( where == EDITOR )
            editor.wheel( way );
        else
            list.wheel( way );
    }
    bool key( const std::string& name, const std::string& typed ) override {
        dirty = true;
        if ( where == EDITOR )
            return editorDone( editor.key( name, typed ) ), true;
        if ( name == "Escape" ) {
            if ( where == MAIN )
                return persist( ), false;
            return taken( BACK ), true;
        }
        if ( where == PARTS && ( name == "Return" || name == "KP_Enter" ) && tiles.under >= 0 )
            return taken( tiles.take( tiles.under ) ), true;
        if ( where != MAIN && where != PARTS && ( name == "Return" || name == "KP_Enter" ) && list.under >= 0 )  // OK, or the drum's push: the marked row, as a tap on it
            return taken( list.take( list.under ) ), true;
        if ( where != MAIN )
            return true;
        if ( name == "q" )
            return persist( ), false;
        if ( name == "KP_Enter" )  // the drum's push: the icon its mark stands on
            mark.flash( ), takeMarked( );
        else if ( name == "Return" || name == "space" )
            barTap( B_RUN );
        else if ( name == "F1" || name == "z" )
            back( undo, redo );
        else if ( name == "F2" || name == "y" )
            back( redo, undo );
        else if ( name == "F3" || name == "Tab" ) {
            int at = 0;
            for ( int c = 0; c < COLUMN_CELLS; c++ )
                if ( toolAt( c ) == tool )
                    at = c;
            tool = toolAt( ( at + 1 ) % COLUMN_CELLS ), picking = false;
        } else if ( name == "r" )
            barTap( B_RESET );
        else if ( name == "f" )
            fit( );
        else if ( name == "plus" || name == "equal" )
            zoom( 1 );
        else if ( name == "minus" )
            zoom( -1 );
        else if ( name == "Left" || name == "Right" )
            view.ox += ( name == "Left" ? -16 : 16 ) / view.s;
        else if ( name == "Up" || name == "Down" )
            view.oy += ( name == "Up" ? -16 : 16 ) / view.s;
        else if ( ( name == "Delete" || name == "BackSpace" ) && lit )
            remove( lit );
        return true;
    }

    // ---- the clock ----
    void persist( ) {  // the circuit as it stands, to the card
        if ( changed && writeWhole( folder + "/.circuit-now.txt", sim.text( ) ) )
            changed = false;
    }
    static double seconds( ) {
        timespec t;
        clock_gettime( CLOCK_MONOTONIC, &t );
        return t.tv_sec + t.tv_nsec * 1e-9;
    }
    double tick( double now ) override {
        double wait = ticked( now );
        if ( mark.tick( now, &wait ) )
            dirty = true;
        return wait;
    }
    double ticked( double now ) {
        clock = now;
        if ( !note.empty( ) && now >= noteUntil )
            note.clear( ), dirty = true;
        if ( changed && !down && now - wrote > 1 )
            persist( ), wrote = now;
        if ( where != MAIN && where != SCOPES )
            return 0.25;  // (a screen over the circuit: time stands still under it)
        if ( !running )
            return 0.25;
        if ( now < due )
            return due - now;
        due = due + 1 / 30.0 < now ? now + 1 / 30.0 : due + 1 / 30.0;
        // as many steps as his speed asks for in a thirtieth of a second, and no more than fit in 15 ms
        int want = int( 160 * sim.speed / 30 + 0.5 ), done = 0;
        want = want < 1 ? 1 : want;
        double began = seconds( );
        Rect c = canvas( );
        int columns = sim.scopes.empty( ) ? 0 : c.w / std::min( int( sim.scopes.size( ) ), SCOPES_SHOWN );
        for ( Scope& s : sim.scopes )
            s.size( columns );
        for ( ; done < want; done++ ) {
            if ( !sim.step( ) ) {
                running = false, lit = sim.culprit ? sim.culprit : lit;
                break;
            }
            for ( Scope& s : sim.scopes )
                s.sample( );
            if ( ( done & 7 ) == 7 && seconds( ) - began > 0.015 ) {
                done++;
                break;
            }
        }
        stepsRate = stepsRate * 0.9 + done * 30 * 0.1;
        sim.run( 1.7 * 33 * exp( sim.curSpeed / 3.5 - 14.2 ) / view.s * 0.25 );
        dirty = true;
        return due - now > 0 ? due - now : 0;
    }

    // ---- the picture ----
    void icon( Picture& p, const Rect& cell, int t, uint32_t ink ) const {
        int g = t == T_HAND ? G_HAND : t == T_MOVE ? G_MOVE : t == T_DELETE ? G_DELETE : t < 10 ? KIND_GLYPH[ t ] : -1;
        if ( g >= 0 )
            return p.glyph( cell, GLYPH[ g ], ink );
        partIcon( p, cell, t, 0.3 );
    }
    void partIcon( Picture& p, const Rect& cell, int kind, double s ) const {  // a kind as it is drawn, small, in the middle of a cell
        const Kind& k = KINDS[ kind ];
        bool one = k.dx || k.dy;
        double len = one ? 24 : 48;
        Part e = one ? fresh( kind, { 0, 0 }, { k.dx ? ( k.dx > 0 ? int( len ) : -int( len ) ) : 0, k.dy ? ( k.dy > 0 ? int( len ) : -int( len ) ) : 0 } ) : fresh( kind, { 0, 0 }, { int( len ), 0 } );
        // drawn first where there is room, measured, then put in the cell's middle: smaller if it was too large
        static Picture spare;
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        for ( int go = 0; go < 2; go++ ) {
            spare.clear( );
            View v;
            v.p = &spare, v.s = s, v.dots = false, v.values = false, v.volts = false;
            v.ox = ( e->x + e->x2 ) / 2.0, v.oy = ( e->y + e->y2 ) / 2.0, v.cx = SW / 2, v.cy = SH / 2;
            e->draw( v );
            x0 = SW, y0 = SH, x1 = y1 = -1;
            for ( int y = 0; y < SH; y++ )
                for ( int x = 0; x < SW; x++ )
                    if ( spare.px[ y * SW + x ] )
                        x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
            if ( x1 < 0 || ( x1 - x0 < cell.w && y1 - y0 < cell.h ) )
                break;
            s *= fmin( double( cell.w - 1 ) / ( x1 - x0 + 1 ), double( cell.h - 1 ) / ( y1 - y0 + 1 ) );
        }
        for ( int y = y0; y <= y1; y++ )
            for ( int x = x0; x <= x1; x++ )
                if ( spare.px[ y * SW + x ] ) {
                    int tx = cell.x + ( cell.w - ( x1 - x0 + 1 ) ) / 2 + x - x0, ty = cell.y + ( cell.h - ( y1 - y0 + 1 ) ) / 2 + y - y0;
                    if ( in( cell, tx, ty ) )
                        p.dot( tx, ty, spare.px[ y * SW + x ] );
                }
    }
    void drawMain( Picture& p ) {
        p.clear( );
        setView( );
        view.p = &p, view.lit = lit;
        Rect c = canvas( );
        // the circuit
        std::map<Pt, int> meets;
        for ( const Part& e : sim.elms ) {
            view.tint = e.get( ) == lit;
            e->draw( view );
            for ( int k = 0; k < e->posts( ); k++ )
                meets[ e->post( k ) ]++;
        }
        view.tint = false;
        if ( view.s >= 0.25 )
            for ( auto& m : meets ) {
                if ( m.second == 1 )
                    p.dot( view.X( m.first.x ), view.Y( m.first.y ), 0xF02810 );
                else if ( m.second >= 3 )
                    p.dot( view.X( m.first.x ), view.Y( m.first.y ), RING );
            }
        if ( down && tool >= 0 && !picking && !( from == to ) ) {  // the part being drawn
            Part e = fresh( tool, from, to );
            view.tint = true, e->draw( view ), view.tint = false;
        } else if ( !down && tool >= 0 && overBar < 0 && overCol < 0 && in( c, px, py ) ) {  // where it would begin: the grid's point under the pointer
            Pt g = snap( px, py );
            p.dot( view.X( g.x ), view.Y( g.y ), LIT );
        }
        // the sim.scopes
        if ( !sim.scopes.empty( ) ) {
            int shown = std::min( int( sim.scopes.size( ) ), SCOPES_SHOWN ), y = c.y + c.h, w = c.w / shown;
            p.box( c.x, y, c.w, SCOPE_H, 0 ), p.box( c.x, y, c.w, 1, 0x787878 );
            for ( int k = 0; k < int( sim.scopes.size( ) ); k++ ) {
                sim.scopes[ size_t( k ) ].size( w );
                if ( k < shown )
                    sim.scopes[ size_t( k ) ].draw( p, { c.x + k * w, y + 1, w, SCOPE_H - 1 } );
            }
        }
        // the bottom line
        p.box( COL_W, SH - INFO_H, SW - COL_W, INFO_H, 0 );
        // The icon the drum's mark or the pointer is on is named here. (Until 2026-12-26 in a box beside it, over the circuit:
        // Kevin, of Semi's, "remove he center winow and just highlight them on the side like elswhere".)
        const auto barName = [ & ]( int k ) { return std::string( k == B_RUN ? ( running && sim.error.empty( ) ? "stop" : "run" ) : BAR_NAME[ k ] ); };
        const std::string named = mark.lit ? ( mark.at < COLUMN_CELLS ? toolName( toolAt( mark.at ) ) : barName( mark.at - COLUMN_CELLS ) )
                                  : overBar >= 0 && pressedBar < 0 ? barName( overBar ) : overCol >= 0 ? toolName( toolAt( overCol ) ) : std::string( );
        std::string line = !sim.error.empty( ) ? sim.error : !named.empty( ) ? named : !note.empty( ) ? note : lit ? lit->info( ) : ( running ? "t=" : "stopped t=" ) + si( sim.t, "s" );
        int room = ( SW - KEYS_TAB_W - COL_W - 2 ) / 4;
        p.text( COL_W + 2, SH - INFO_H + 1, line.substr( 0, size_t( room ) ), !sim.error.empty( ) ? ORANGE : !named.empty( ) ? RING : !note.empty( ) ? YELLOW : lit ? LIT : INK );
        // the bar and the column, over all of it
        p.box( 0, 0, SW, BAR_H, 0 ), p.box( 0, BAR_H, COL_W, SH - BAR_H, 0 );
        Strip b = bar( ), col = column( );
        for ( int k = 0; k < BAR_CELLS; k++ ) {
            Rect cell = b.cell( k );
            int g = k == B_RUN ? ( running && sim.error.empty( ) ? G_PAUSE : G_PLAY ) : k == B_RESET ? G_REWIND : k == B_PARTS ? G_CHIP : k == B_VIEW ? G_EYE : k == B_SCOPE ? G_SCOPE : k == B_OUT ? G_LESS : k == B_IN ? G_MORE : G_MENU;
            if ( k == pressedBar )
                p.box( cell, INK );
            p.glyph( cell, GLYPH[ g ], k == pressedBar ? 0 : k == B_RUN && running && sim.error.empty( ) ? 0x10D028 : k == B_SCOPE && picking ? YELLOW : INK );
        }
        for ( int k = 0; k < COLUMN_CELLS; k++ ) {
            Rect cell = col.cell( k );
            if ( k == pressedCol )
                p.box( cell, 0x505050 );
            icon( p, cell, toolAt( k ), INK );
            if ( toolAt( k ) == tool )
                p.frame( cell, RING );
        }
        if ( overBar >= 0 && pressedBar < 0 )  // the pointer's icon: a grey frame (the chosen tool keeps its white one)
            p.frame( b.cell( overBar ), FAINT );
        if ( overCol >= 0 && toolAt( overCol ) != tool )
            p.frame( col.cell( overCol ), FAINT );
        if ( mark.lit )  // the drum's mark: a yellow ring, over the pointer's
            p.frame( mark.at < COLUMN_CELLS ? col.cell( mark.at ) : b.cell( mark.at - COLUMN_CELLS ), MARKED );
    }
    bool draw( Picture& p ) override {
        if ( !dirty )
            return false;
        dirty = false;
        if ( where == MAIN || where == SCOPES )
            drawMain( p );
        if ( where != MAIN ) {
            p.box( 0, BAR_H, SW, SH - BAR_H, 0 );
            if ( where == PARTS ) {
                tiles.draw( p );
                for ( int place = 0; place < tiles.fit( ); place++ )
                    if ( const Tile* t = tiles.tile( place ) ) {
                        Rect c = tiles.cell( place );
                        partIcon( p, { c.x + 2, c.y + 2, c.w - 4, c.h - 4 }, t->id, 0.45 );
                    }
            } else if ( where == EDITOR )
                editor.draw( p );
            else
                list.draw( p );
            p.box( ARROW.w, 0, SW - ARROW.w, BAR_H, 0 );
            p.fitted( ARROW.w + 3, 1, where == PARTS ? "Parts" : where == EDITOR ? "Set" : "Circuit", INK, SW - ARROW.w - 6 );
        }
        p.govern( );
        return true;
    }
};

}  // namespace cir
