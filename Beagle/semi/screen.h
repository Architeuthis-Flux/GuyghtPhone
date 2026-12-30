// Semi: the app, with no X in it (semi.cpp puts it on the window; check_semi.cpp drives it as a pointer does
// and looks at its pictures). The screen is 135 x 160, laid out as Sand's:
//
//   the world      under the bar, 128 x 128 pixels: a cell a pixel at 128, at 256 two cells a pixel or one with
//                  the "pan & zoom" tool. Materials in their own colours (dimmed to the light's rule), his
//                  scalar view over them where there is something to show (warm above zero, cool under), his
//                  vector view as short arrows eight pixels apart, the probes with their readings beside them.
//   the columns    down both edges, always there: his twenty materials, each as two letters in its colour (the
//                  last is vacuum, the eraser), then five tools: hand, draw, line, fill, replace. A white frame
//                  round the material and round the tool chosen, a grey one round the one the pointer is on, a
//                  yellow one round the drum's; that one's name is the first of the three lines.
//                  They lie over the world's absorbing layer, where nothing can be painted anyway.
//   the bar        right of the desktop's arrow: run or pause, the tool (all fourteen, a screen of tiles), the
//                  brush, the scalar view, the vector view, the menu.
//   three lines    under the world: time and steps a second (or what was just done); what is under the pointer
//                  and its reading; the probes' readings.
//
// A touch in the world does what the tool does: the hand throws a switch or opens a source's strength; draw
// paints the material where there is vacuum, replace over anything, erase takes away, line from the press to
// the release, fill a tap's region; select & move a dragged rectangle, then a drag inside it; a probe is a tap
// (voltage, ground) or a drag across a wire (current); text is a tap and then keys, stamped as decoration; pick
// takes the material of the cell tapped. A source that is drawn points the way the stroke went (to the nearest
// eighth of a turn). A tile, a row or one of the bar's icons is taken by a TAP, a press and its release on the
// same thing; one of the COLUMNS' icons as it is touched, as Sand's are (Kevin, 2026-12-26: "we need to be able to
// tap the icons at the sides, right now it only works to pick them with the drum": a wand comes down and goes
// up a few pixels apart, and by the edge that was seldom the same icon twice).
// The drum and F3 step through the materials; space or Return run and pause; F1 one frame's steps while paused;
// F2 the next scalar view; Escape back a screen, and from the world out of the app.
//
// THE LIGHT (kit.h, Sand's rule): black ground; no material brighter than BULK_MOST; a view's colour at its
// fullest is 227 thousandths; arrows are sparse. The worst picture there is (the world full of the brightest
// material under a full view and arrows) is weighed by the check and is under the rule as drawn; govern( ) is
// still the last thing draw( ) does.
//
// KEPT: the design as it stands is written to FOLDER/.semi-now.semisim when it has changed and nothing has been
// touched for three seconds (by a child process, so the picture never waits for gzip) and when the app is left,
// and is there again at the next start. "Save" writes FOLDER/semi-0001.semisim and so on: files his page opens.
#pragma once
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../kit.h"
#include "examples.h"

namespace semi {

using namespace kit;

const int BULK_MOST = 200;  // light( ) of the brightest material: thousandths of white
// The materials' colours, his hues: each with a part of 120 or more (the LEDs show it) and no brighter than BULK_MOST (a grey cannot be both: the metals are tinted).
const uint32_t COLOUR[ TYPES ] = { 0x967D14, 0x697D69, 0x5F6E7D, 0x857B4A, 0x785541, 0x915A5A, 0x5A5F91, 0x78507D, 0xAA411E, 0x3C5FA0, 0xBE1E1E, 0x1E28BE,
                                   0x966437, 0x507387, 0x3C9628, 0x782D78, 0x963C5A, 0x3C3C8C, 0x7A706A, 0x000000, 0x000000 };
const uint32_t OPEN_SWITCH = 0x7D3232, PLAIN = 0x786E6E;  // a switch that is open; any material while "material colours" is off
const int PALETTE[ 20 ] = { EMF, SWITCH, METAL, METAL_HIGH_C, METAL_LOW_C, METAL_HIGH_W, METAL_LOW_W, SEMI, SEMI_P_TYPE, SEMI_N_TYPE, SEMI_HEAVY_P_TYPE, SEMI_HEAVY_N_TYPE, SEMI_LIGHT_P_TYPE,
                            SEMI_LIGHT_N_TYPE, DIELECTRIC, FERROMAGNET, POS_CHARGE, NEG_CHARGE, DECO, VACUUM };  // the columns' materials: the left one from the top, then the right
const char* const LETTERS[ 20 ] = { "V", "Sw", "M", "Mc", "Mr", "Mh", "Ml", "Si", "P", "N", "P+", "N+", "P-", "N-", "Di", "Fe", "Q+", "Q-", "Tx", "" };

enum { T_HAND, T_DRAW, T_LINE, T_FILL, T_REPLACE, T_ERASE, T_SELECT, T_VPROBE, T_IPROBE, T_GROUND, T_UNPROBE, T_TEXT, T_PICK, T_VIEW, TOOLS };
const char* const TOOL_NAME[ TOOLS ] = { "hand", "draw", "line", "fill", "replace", "erase", "select & move", "voltage probe", "current probe", "ground", "delete probe", "text", "pick material", "pan & zoom" };
const char* const TOOL_WORD[ TOOLS ] = { "", "", "", "", "", "erase", "select", "volt probe", "amp probe", "ground", "del probe", "text", "pick", "pan zoom" };
const int QUICK = 5, CELLS = 20 + QUICK;  // the columns: twenty materials, then the first five tools
enum { B_RUN, B_TOOL, B_BRUSH, B_SCALAR, B_VECTOR, B_MENU, BAR_CELLS, BAR_FIRST = 100 };
const char* const SCALAR_WORD[ SCALARS ] = { "off", "E", "B", "charge", "curr", "H", "pot", "energy", "elec", "holes", "e+h", "backg", "heat", "entr n/a", "e pot", "h pot", "av pot", "recomb", "light" };
const char* const VECTOR_WORD[ VECTORS ] = { "off", "E", "D", "J el", "J hol", "J", "EMF", "S" };
const int SIZES[ 8 ] = { 1, 2, 3, 4, 6, 8, 12, 16 };  // the brush, in cells across
enum Where { MAIN, TOOLS_S, BRUSH_S, SCALAR_S, VECTOR_S, MENU_S, EXAMPLES_S, OPEN_S, DELETE_S, EDIT_S, TEXT_S };
enum { M_EXAMPLES, M_OPEN, M_SAVE, M_NEW, M_ZERO, M_REST, M_BOUNDARY, M_STEP, M_PERFRAME, M_BRIGHT, M_BRIGHTVEC, M_COLOURS, M_VECMODE, M_GRID, M_SMALL, M_DESCRIPTION, M_ABOUT, M_DELETE, E_SOURCE };

const int VX = 4, VY = BAR_H, VIEW = 128;           // the world's picture: its top left, and how many pixels it is across and down
const int REACH = 2;                                // a touch this far off a column or the bar is still its icon's
const double FRAME_S = 0.04, BUDGET_S = 0.025;      // a frame, and how much of it the steps may take
const Strip BAR = { { ARROW.w, 0, SW - ARROW.w, BAR_H }, BAR_CELLS, false }, COL_L = { { 0, BAR_H, COL_W, 143 }, 13, true }, COL_R = { { SW - COL_W, BAR_H, COL_W, 132 }, 12, true };  // (the right column ends above the desktop's keyboard tab)
const Rect PAGE = { 0, BAR_H, SW, 136 };            // a screen of tiles or a list: its last row ends above the keyboard tab too
const char* const ABOUT = "Semi: semiconductors and fields in two dimensions. After Brandon Li's SemiSim (brandonli.net/semisim, GPL-3): his materials, constants, way of stepping, readings and file format, and his own example files. Under his licence, the GNU GPL 3. "
                          "Saved designs are .semisim files of his version 1: his web page opens them, and this opens his.";

const char* const G_PLAY[ 9 ] = { "..#......", "..##.....", "..###....", "..####...", "..#####..", "..####...", "..###....", "..##.....", "..#......" };
const char* const G_PAUSE[ 9 ] = { ".........", ".##...##.", ".##...##.", ".##...##.", ".##...##.", ".##...##.", ".##...##.", ".##...##.", "........." };
const char* const G_MENU[ 9 ] = { ".........", "#########", ".........", ".........", "#########", ".........", ".........", "#########", "........." };
const char* const G_TOOL[ QUICK ][ 9 ] = {
    { "...##....", "...##....", "...##.#..", "...####.#", ".#.######", ".########", "..#######", "..######.", "...#####." },  // a hand
    { ".......##", "......###", ".....###.", "....###..", "...###...", "..###....", ".###.....", "##.......", "#........" },  // a pencil
    { "........#", ".......#.", "......#..", ".....#...", "....#....", "...#.....", "..#......", ".#.......", "#........" },  // a line
    { "....#....", "...#.#...", "..#...#..", ".#######.", ".#######.", ".#######.", "..#####..", "...###...", "........." },  // a bucket
    { "#####....", "#####....", "#####....", "###.####.", "###.####.", "....####.", "....####.", "....####.", "........." },  // one thing over another
};

inline uint32_t warm( double t ) { return rgb( 120 + int( 80 * t ), 40 + int( 26 * t ), 0 ); }  // a view's colour above zero, from just seen to full (t 0 to 1)
inline uint32_t cool( double t ) { return rgb( 0, 40 + int( 26 * t ), 120 + int( 80 * t ) ); }  // ...and under it
inline std::string figure( double v, const char* unit ) {  // a reading: three figures and the thousands' letter, or a power of ten where no letter reaches
    char t[ 40 ];
    if ( v == 0 || ( fabs( v ) >= 1e-12 && fabs( v ) < 1e12 ) )
        return short_number( v, unit );
    return snprintf( t, sizeof t, "%.1e%s", v, unit ), t;
}
inline double clockS( ) {
    timespec t;
    clock_gettime( CLOCK_MONOTONIC, &t );
    return t.tv_sec + t.tv_nsec * 1e-9;
}
// Where the designs are kept: $SEMI_FOLDER, or ~/Semis.
inline std::string designFolder( ) {
    const char *set = getenv( "SEMI_FOLDER" ), *home = getenv( "HOME" );
    return set && *set ? set : std::string( home ? home : "." ) + "/Semis";
}

struct Semi : App {
    World w;
    std::string folder;
    int where = MAIN;
    int material = 2, tool = T_DRAW, brush = 3, setting = 25;  // the material (a place in PALETTE), the tool, the brush's cells across, a new source's strength (his slider's -50 to 50)
    bool round = true, small = true;                           // the brush's shape; files are opened at 128 where they fit
    int px = SW / 2, py = SH / 2, hover = -1, pressed = -1;    // the pointer; the icon it is on; the icon a press came down on
    Mark mark;                                                 // the drum's mark (kit.h): over the columns' 25 cells, then the bar's six
    static constexpr int RING_OF = CELLS + BAR_CELLS;
    int marked( ) const { return mark.at < CELLS ? mark.at : BAR_FIRST + mark.at - CELLS; }  // the icon it stands on
    bool down = false;                                         // a touch is down in the world
    int li = 0, lj = 0, si = 0, sj = 0;                        // the cell the stroke last reached; the cell the press came down on
    std::vector<int> stroked;                                  // the cells this stroke has painted (a source's take their direction from it)
    bool chosen = false, moving = false;                       // there is a selection; it is being dragged
    int sx0 = 0, sy0 = 0, sx1 = 0, sy1 = 0;                    // the selection, cells
    int zoom = 1, ox = 0, oy = 0;                              // cells a pixel; the cell at the picture's top left
    bool typing = false;                                       // the text tool has a place to write
    int tx = 0, ty = 0, tx0 = 0;
    Tiles tiles;
    List list;
    Editor editor;
    int editing = 0, ei = 0, ej = 0;                           // what the editor holds (an M_ or E_SOURCE), and the source's cell
    std::string armed, shown, shownTitle;                      // the file a first tap marked for deleting; the text on the text screen
    bool dirty = true, once = false;                           // the picture is to be drawn; one frame's steps are to be done though paused
    std::string note, banner;                                  // what was just done (the first line under the world); an example's description over the world
    double noteUntil = 0, bannerUntil = 0, last = 0, changedAt = 0, windowAt = 0, rate = 0;
    long windowSteps = 0, framesDone = 0;
    bool kept = true;                                          // the file of the design as it stands is up to date
    pid_t child = 0;
    int lightDrawn = 0;                                        // the last picture's light before the governor
    std::vector<uint32_t> worldPx;                             // the world's part of the picture as it was last worked out: a pointer that merely moves has it copied, not made again
    bool worldDue = true, slow = false;                        // it is to be worked out again; a frame's share of time did not hold "steps a frame" (then: eight pictures of the world a second)
    double worldAt = -1, potentialDue = -1;  // when the potential may next be solved for the picture (ticked( ): it gets a quarter of the time)
    bool starting = false, splashed = false;                   // the design is still to be read (the first picture goes out before that); that picture is out
    std::string startFile;
    std::string examples;                                      // the folder of the examples as files, already at rest (examples.h); none there: they are built here and rest here
    bool atOnce = true;                                        // what takes long is done where it is asked for (the check); else after a picture that says so
    int waiting = -1;                                          // the example that is to be loaded once that picture is out

    // atOnce: the design is read here and now (the check's way). On the panel it is not: reading a kept design is seconds there, so tick( ) reads it
    // after draw( ) has put out a first picture of the bar, the columns and "starting": never a black screen.
    explicit Semi( const std::string& folder_, const std::string& file = "", bool atOnce_ = true ) : w( 128 ), folder( folder_ ), worldPx( size_t( VIEW * VIEW ), 0 ), startFile( file ) {
        mkdir( folder.c_str( ), 0755 );
        atOnce = atOnce_;
        if ( atOnce )
            start( );
        else
            starting = true, banner = "Semi: starting...", bannerUntil = 1e300;
    }
    void start( ) {
        starting = false;
        if ( ( !( !startFile.empty( ) && open( startFile ) ) && !open( nowFile( ) ) ) || w.count( VACUUM ) + w.count( ABSORBER ) == w.N * w.N )
            example( 0 );  // (nothing kept, or what was kept is an empty world: never an empty screen)
        note.clear( ), banner.clear( );
        kept = true;
    }
    std::string nowFile( ) const { return folder + "/.semi-now.semisim"; }

    // ---- the design: examples, files ----
    void fresh( ) {  // another design on the screen: nothing of the last one's touch is left
        zoom = w.N == 128 ? 1 : 2, ox = oy = 0, chosen = moving = typing = down = false, stroked.clear( ), dirty = worldDue = true;
        w.potential( 30 );
        touched( );
    }
    void example( int which ) {
        if ( !shippedExample( w, which, examples ) )
            buildExample( w, which );  // (no file of it: built here, and "rest N" under the world while it comes to rest)
        fresh( );
        banner = LIST[ which ].text, bannerUntil = last + 8;
        say( LIST[ which ].name );
    }
    // HIS OWN FILES: the examples of his page, as he made them (worlds of 256, so a step is some four times as long as one of the examples above), in the
    // folder `his` of the examples; they are listed after this program's own, and opened like any saved design.
    static constexpr int HIS = 1000;
    std::vector<std::string> hisFiles( ) const {
        std::vector<std::string> names;
        if ( DIR* d = opendir( ( examples + "/his" ).c_str( ) ) ) {
            while ( dirent* e = readdir( d ) ) {
                std::string n = e->d_name;
                if ( n.size( ) > 8 && n[ 0 ] != '.' && n.substr( n.size( ) - 8 ) == ".semisim" )
                    names.push_back( n );
            }
            closedir( d );
        }
        std::sort( names.begin( ), names.end( ), []( const std::string& a, const std::string& b ) { return strcasecmp( a.c_str( ), b.c_str( ) ) < 0; } );
        return names;
    }
    void hisExample( int k ) {
        std::vector<std::string> names = hisFiles( );
        if ( k < 0 || k >= int( names.size( ) ) || !open( examples + "/his/" + names[ size_t( k ) ] ) )
            return say( "could not open it" );
        banner = w.description, bannerUntil = last + 8;
        say( "SemiSim " + names[ size_t( k ) ].substr( 0, names[ size_t( k ) ].size( ) - 8 ) );  // (no colon: the note line holds 29 letters, and his longest name, "thermoelectric cooler", is 21)
    }
    bool open( const std::string& path ) {
        World got( 2 );
        if ( !load( path, got, small ) )
            return false;
        w = std::move( got );
        fresh( );
        return true;
    }
    std::vector<std::string> files( ) const {  // the saved designs' names, the newest (the highest number) first
        std::vector<std::string> names;
        if ( DIR* d = opendir( folder.c_str( ) ) ) {
            while ( dirent* e = readdir( d ) ) {
                std::string n = e->d_name;
                if ( n.size( ) > 8 && n[ 0 ] != '.' && n.substr( n.size( ) - 8 ) == ".semisim" )
                    names.push_back( n );
            }
            closedir( d );
        }
        std::sort( names.rbegin( ), names.rend( ) );
        return names;
    }
    std::string saveAs( ) {  // -> the name it was saved under, or nothing
        int most = 0;
        for ( const std::string& n : files( ) )
            if ( n.compare( 0, 5, "semi-" ) == 0 )
                most = std::max( most, atoi( n.c_str( ) + 5 ) );
        char name[ 40 ];
        snprintf( name, sizeof name, "semi-%04d.semisim", most + 1 );
        w.potential( 30 );
        return save( w, folder + "/" + name ) ? name : "";
    }
    void touched( ) { kept = false, changedAt = last; }  // the design is not what the kept file says
    void keepSoon( ) {                                   // ...written by a child once nothing has been touched for three seconds: this process never waits for it
        int status;
        if ( child && waitpid( child, &status, WNOHANG ) != 0 )
            child = 0;
        if ( kept || child || down || last - changedAt < 3 )
            return;
        pid_t p = fork( );
        if ( p == 0 )
            save( w, nowFile( ) ), _exit( 0 );
        if ( p > 0 )
            child = p, kept = true;
    }
    void keepNow( ) {  // ...and written here and now: on the way out
        int status;
        if ( child )
            waitpid( child, &status, 0 ), child = 0;
        save( w, nowFile( ) ), kept = true;
    }
    void say( const std::string& what ) { note = what, noteUntil = last + 3, dirty = true; }
    void resize( ) {  // 128 <-> 256, the design kept in the middle
        World to( 2 );
        if ( w.N == 128 ) {
            resized( w, to, 256 );
        } else if ( fits128( w ) ) {
            resized( w, to, 128 );
        } else {
            return say( "it does not fit 128" );
        }
        w = std::move( to );
        fresh( );
    }

    // ---- where things are ----
    int iconAt( int x, int y ) const {  // 0 to 24: a column's cell; BAR_FIRST and up: the bar's; -1: none
        int b = BAR.at( x, y, REACH ), l = COL_L.at( x, y, REACH ), r = COL_R.at( x, y, REACH );
        return b >= 0 ? BAR_FIRST + b : l >= 0 ? l : r >= 0 ? 13 + r : -1;
    }
    Rect cellOf( int icon ) const { return icon >= BAR_FIRST ? BAR.cell( icon - BAR_FIRST ) : icon < 13 ? COL_L.cell( icon ) : COL_R.cell( icon - 13 ); }
    bool inWorld( int x, int y ) const { return iconAt( x, y ) < 0 && x >= VX && x < VX + VIEW && y >= VY && y < VY + VIEW; }
    int cellX( int x ) const { return ox + ( x - VX ) * zoom; }
    int cellY( int y ) const { return oy + ( y - VY ) * zoom; }
    int pixelX( int i ) const { return VX + ( i - ox ) / zoom; }
    int pixelY( int j ) const { return VY + ( j - oy ) / zoom; }
    std::string nameOf( int icon ) const {
        if ( icon < 0 )
            return "";
        if ( icon < 20 )
            return PALETTE[ icon ] == VACUUM ? "vacuum (erase)" : NAME[ PALETTE[ icon ] ];
        if ( icon < CELLS )
            return TOOL_NAME[ icon - 20 ];
        switch ( icon - BAR_FIRST ) {
        case B_RUN: return w.paused ? "run" : "pause";
        case B_TOOL: return std::string( "tool: " ) + TOOL_NAME[ tool ];
        case B_BRUSH: return "brush: " + std::to_string( brush ) + ( round ? " round" : " square" );
        case B_SCALAR: return SCALAR[ w.view ].name;
        case B_VECTOR: return std::string( "vector: " ) + VECTOR[ w.viewVec ].name;
        }
        return "menu";
    }
    Material paint( double way = 0 ) const { return made( PALETTE[ material ], MAX_EMF * setting / 50.0, way ); }

    // ---- the screens that are not the world ----
    void tilesOf( int screen ) {
        tiles = Tiles( );
        tiles.area = PAGE;
        if ( screen == TOOLS_S ) {
            tiles.title = "Tools";
            for ( int t = 0; t < TOOLS; t++ )
                tiles.tiles.push_back( { t, TOOL_NAME[ t ], t < QUICK ? G_TOOL[ t ] : nullptr, TOOL_WORD[ t ], INK, t == tool } );
        } else if ( screen == BRUSH_S ) {
            tiles.title = "Brush";
            for ( int s : SIZES )
                tiles.tiles.push_back( { s, std::to_string( s ) + ( s == 1 ? " cell across" : " cells across" ), nullptr, std::to_string( s ), INK, s == brush } );
            tiles.tiles.push_back( { 100, "round", nullptr, "round", CYAN, round } ), tiles.tiles.push_back( { 101, "square", nullptr, "square", CYAN, !round } );
        } else if ( screen == SCALAR_S ) {
            tiles.title = "Scalar view";
            for ( int v = 0; v < SCALARS; v++ )
                tiles.tiles.push_back( { v, SCALAR[ v ].name, nullptr, SCALAR_WORD[ v ], INK, v == w.view } );
        } else {
            tiles.title = "Vector view";
            for ( int v = 0; v < VECTORS; v++ )
                tiles.tiles.push_back( { v, VECTOR[ v ].name, nullptr, VECTOR_WORD[ v ], INK, v == w.viewVec } );
        }
        where = screen, dirty = true;
    }
    void menu( ) {
        int top = where == MENU_S ? list.top : 0;
        list = List( );
        list.area = PAGE, list.title = "Semi", list.top = top;
        list.rows = { { M_EXAMPLES, "Examples", ">" }, { M_OPEN, "Open", ">" }, { M_SAVE, "Save", "" }, { M_NEW, "New", "" }, { M_ZERO, "Fields to zero", "" }, { M_REST, "Come to rest", "" },
                      { M_BOUNDARY, "Boundary", w.absorbing ? "absorbs" : "conducts" }, { M_STEP, "Step size", std::to_string( w.simspeed ) }, { M_PERFRAME, "Steps a frame", std::to_string( w.perFrame ) },
                      { M_BRIGHT, "Scalar bright", std::to_string( w.bright ) }, { M_BRIGHTVEC, "Vector bright", std::to_string( w.brightVec ) }, { M_COLOURS, "Material colours", w.colours ? "on" : "off" },
                      { M_VECMODE, "Vectors as", w.vecMode ? "lines" : "arrows" }, { M_GRID, "Grid", std::to_string( w.N ) }, { M_SMALL, "Open files at", small ? "128 if fits" : "256" },
                      { M_DESCRIPTION, "Description", ">" }, { M_ABOUT, "About", ">" } };
        where = MENU_S, dirty = true;
    }
    void listOf( int screen ) {
        list = List( );
        list.area = PAGE;
        if ( screen == EXAMPLES_S ) {
            list.title = "Examples";
            for ( int k = 0; k < EXAMPLES; k++ )
                list.rows.push_back( { k, LIST[ k ].name, "" } );
            std::vector<std::string> his = hisFiles( );
            for ( size_t k = 0; k < his.size( ); k++ )
                list.rows.push_back( { HIS + int( k ), "SemiSim: " + his[ k ].substr( 0, his[ k ].size( ) - 8 ), "", CYAN } );  // (Brandon Li's own examples, by his program's name: "his:" on the panel said nothing to anybody else)
        } else {
            list.title = screen == OPEN_S ? "Open" : "Delete (tap twice)";
            std::vector<std::string> names = files( );
            for ( size_t k = 0; k < names.size( ); k++ )
                list.rows.push_back( { int( k ), names[ k ] == armed ? "again: " + names[ k ] : names[ k ].substr( 0, names[ k ].size( ) - 8 ), "", names[ k ] == armed ? ORANGE : RING } );
            if ( screen == OPEN_S && !names.empty( ) )
                list.rows.push_back( { M_DELETE + 1000, "Delete a design", ">", CYAN } );
            if ( names.empty( ) )
                list.rows.push_back( { -100, "(none saved yet)", "", INK } );
        }
        where = screen, dirty = true;
    }
    void edit( int what, const std::string& name, double v, double lo, double hi ) {
        Field f;
        f.kind = Field::COUNT, f.name = name, f.v = v, f.lo = lo, f.hi = hi;
        editor.open( f ), editor.area = { 0, BAR_H, SW, SH - BAR_H }, editing = what, where = EDIT_S, dirty = true;
    }
    void text( const std::string& title, const std::string& what ) { shownTitle = title, shown = what, where = TEXT_S, dirty = true; }
    void edited( ) {  // the editor closed with its value to be taken
        int v = int( editor.f.v );
        if ( editing == E_SOURCE )
            setting = v, w.setSource( ei, ej, v );
        else if ( editing == M_STEP )
            w.setSpeed( v );
        else if ( editing == M_PERFRAME )
            w.perFrame = v;
        else if ( editing == M_BRIGHT )
            w.bright = v;
        else if ( editing == M_BRIGHTVEC )
            w.brightVec = v;
        else if ( editing == M_DESCRIPTION )
            w.description = editor.f.text;
        touched( );
    }
    void back( ) {  // one screen back
        if ( where == EDIT_S && editing != E_SOURCE )
            return editing == M_DESCRIPTION ? text( "Description", w.description ) : menu( );
        if ( where == EXAMPLES_S || where == OPEN_S || where == TEXT_S )
            return menu( );
        if ( where == DELETE_S )
            return armed.clear( ), listOf( OPEN_S );
        where = MAIN, dirty = true;
    }
    void taken( int id ) {  // a tile or a row was tapped
        if ( where == TOOLS_S ) {
            tool = id, typing = false, where = MAIN;
        } else if ( where == BRUSH_S ) {
            if ( id >= 100 )
                round = id == 100;
            else
                brush = id;
            tilesOf( BRUSH_S );  // (it stays: a size and a shape are two taps)
        } else if ( where == SCALAR_S ) {
            w.view = id, w.bright = SCALAR[ id ].bright, where = MAIN, touched( );  // (a view comes with the brightness that suits it; "Scalar bright" in the menu changes it)
        } else if ( where == VECTOR_S ) {
            w.viewVec = id, w.brightVec = VECTOR[ id ].bright, where = MAIN, touched( );
        } else if ( where == EXAMPLES_S ) {
            where = MAIN;
            if ( atOnce )
                id >= HIS ? hisExample( id - HIS ) : example( id );
            else  // (reading it is a second or more on the board: first a picture that says so)
                waiting = id, splashed = false, banner = std::string( "loading " ) + ( id >= HIS ? "SemiSim's file" : LIST[ id ].name ) + "...", bannerUntil = 1e300;
        } else if ( where == OPEN_S || where == DELETE_S ) {
            std::vector<std::string> names = files( );
            if ( id == M_DELETE + 1000 )
                return listOf( DELETE_S );
            if ( id < 0 || id >= int( names.size( ) ) )
                return;
            if ( where == OPEN_S ) {
                if ( open( folder + "/" + names[ size_t( id ) ] ) )
                    where = MAIN, say( names[ size_t( id ) ] );
                else
                    say( "that file cannot be read" ), where = MAIN;
            } else if ( armed == names[ size_t( id ) ] ) {
                remove( ( folder + "/" + armed ).c_str( ) ), armed.clear( ), listOf( DELETE_S );
            } else {
                armed = names[ size_t( id ) ], listOf( DELETE_S );
            }
        } else if ( where == MENU_S ) {
            switch ( id ) {
            case M_EXAMPLES: return listOf( EXAMPLES_S );
            case M_OPEN: return armed.clear( ), listOf( OPEN_S );
            case M_SAVE: {
                std::string name = saveAs( );
                where = MAIN;
                return say( name.empty( ) ? "could not save" : "saved " + name.substr( 0, name.size( ) - 8 ) );
            }
            case M_NEW: w.size( w.N ), w.description = "Description of simulation scenario", fresh( ), where = MAIN; return say( "new" );
            case M_ZERO: w.zeroFields( ), w.potential( 30 ), where = MAIN, touched( ); return say( "fields to zero" );
            case M_REST: w.rest( 1500 ), w.paused = false, where = MAIN; return say( "coming to rest" );
            case M_BOUNDARY: w.setBoundary( !w.absorbing ), touched( ); return menu( );
            case M_STEP: return edit( M_STEP, "Step size (0 to 20)", w.simspeed, 0, 20 );
            case M_PERFRAME: return edit( M_PERFRAME, "Steps a frame", w.perFrame, 1, 100 );
            case M_BRIGHT: return edit( M_BRIGHT, "Scalar brightness", w.bright, -45, 35 );
            case M_BRIGHTVEC: return edit( M_BRIGHTVEC, "Vector brightness", w.brightVec, -45, 35 );
            case M_COLOURS: w.colours = !w.colours, touched( ); return menu( );
            case M_VECMODE: w.vecMode = !w.vecMode, touched( ); return menu( );
            case M_GRID: resize( ); return menu( );
            case M_SMALL: small = !small; return menu( );
            case M_DESCRIPTION: return text( "Description", w.description );
            case M_ABOUT: return text( "About", ABOUT );
            }
        }
        dirty = true;
    }

    // ---- what a touch in the world does ----
    static double wayOf( int di, int dj ) { return di == 0 && dj == 0 ? 0 : round_( atan2( double( dj ), double( di ) ) / ( PI / 4 ) ) * ( PI / 4 ); }  // to the nearest eighth of a turn
    static double round_( double v ) { return floor( v + 0.5 ); }
    void strokeTo( int i, int j ) {  // the brush from where it last was to (i, j)
        bool erase = tool == T_ERASE || PALETTE[ material ] == VACUUM;
        if ( w.stroke( li, lj, i, j, brush, round, erase ? Material( ) : paint( ), erase || tool == T_REPLACE, &stroked ) )
            touched( );
        li = i, lj = j;
        if ( !erase && PALETTE[ material ] == EMF ) {  // a source points the way its stroke has gone, all of it
            double way = wayOf( i - si, j - sj );
            for ( int c : stroked ) {
                Material a = w.mat[ size_t( c ) ];
                if ( a.type == EMF && a.emf_direction != way )
                    a.emf_direction = way, w.put( c % w.N, c / w.N, a );
            }
        }
        dirty = true;
    }
    bool inSelection( int i, int j ) const { return chosen && i >= sx0 && i <= sx1 && j >= sy0 && j <= sy1; }
    void stamp( char ch ) {  // a letter of decoration at the text's place, 3 x 5 in a cell of 4 x 6 (the kit's letters; his are 5 x 7)
        const uint8_t* rows = BOOT_FONT[ ch >= ' ' && ch <= '~' ? ch - ' ' : '?' - ' ' ];
        for ( int j = 0; j < 6; j++ )
            for ( int i = 0; i < 4; i++ )
                if ( rows[ j ] & ( 8 >> i ) )
                    w.put( tx + i, ty + j, made( DECO ) );
        tx += 4, touched( ), dirty = true;
    }
    void worldPress( int x, int y ) {
        int i = cellX( x ), j = cellY( y );
        down = true, si = li = i, sj = lj = j, stroked.clear( ), banner.clear( );
        if ( tool == T_DRAW || tool == T_REPLACE || tool == T_ERASE ) {
            strokeTo( i, j );
        } else if ( tool == T_SELECT ) {
            moving = inSelection( i, j );
            if ( !moving )
                chosen = false;
        }
        dirty = true;
    }
    void worldMove( int x, int y ) {
        int i = cellX( x ), j = cellY( y );
        if ( tool == T_DRAW || tool == T_REPLACE || tool == T_ERASE ) {
            strokeTo( i, j );
        } else if ( tool == T_VIEW && zoom == 1 && w.N > VIEW ) {
            ox = std::max( 0, std::min( w.N - VIEW, ox - ( i - li ) ) ), oy = std::max( 0, std::min( w.N - VIEW, oy - ( j - lj ) ) ), worldDue = true;
            li = cellX( x ), lj = cellY( y );
        } else {
            li = i, lj = j;  // (a line, a rectangle, a probe: shown from the press to here)
        }
        dirty = true;
    }
    void worldRelease( int x, int y ) {
        int i = cellX( x ), j = cellY( y );
        bool tap = abs( i - si ) <= 2 * zoom && abs( j - sj ) <= 2 * zoom;  // (a wand's tap wanders a pixel or two)
        down = false, dirty = true;
        switch ( tool ) {
        case T_HAND:
            if ( !tap )
                break;
            if ( w.throwSwitch( si, sj ) >= 0 ) {
                touched( ), say( w.m( si, sj ).activated ? "switch closed" : "switch open" );
            } else if ( w.inside( si, sj ) && w.m( si, sj ).type == EMF ) {
                ei = si, ej = sj;
                edit( E_SOURCE, "Source strength", round_( w.m( si, sj ).emf * 50 / MAX_EMF ), -50, 50 );
            }
            break;
        case T_LINE: {
            bool erase = PALETTE[ material ] == VACUUM;
            if ( w.stroke( si, sj, i, j, brush, round, erase ? Material( ) : paint( wayOf( i - si, j - sj ) ), erase ) )
                touched( );
            break;
        }
        case T_FILL:
            if ( tap && w.fill( si, sj, paint( ) ) )
                touched( );
            break;
        case T_SELECT:
            if ( moving ) {
                int dx = i - si, dy = j - sj;
                w.move( sx0, sy0, sx1, sy1, dx, dy ), sx0 += dx, sx1 += dx, sy0 += dy, sy1 += dy, moving = false, touched( );
            } else if ( !tap ) {
                chosen = true, sx0 = std::min( si, i ), sx1 = std::max( si, i ), sy0 = std::min( sj, j ), sy1 = std::max( sj, j );
            }
            break;
        case T_VPROBE:
            if ( tap && w.inside( si, sj ) )
                w.probes.push_back( { si, sj, 0 } ), w.potential( 30 ), touched( );
            break;
        case T_IPROBE:
            if ( !tap && w.inside( si, sj ) && w.inside( i, j ) )
                w.clamps.push_back( { si, sj, i, j, 0 } ), w.read( ), touched( );
            break;
        case T_GROUND:
            if ( tap && w.inside( si, sj ) )
                w.grounded = true, w.ground = { si, sj, 0 }, w.potential( 30 ), touched( );
            break;
        case T_UNPROBE: {  // the probe nearest the tap, within six pixels
            int best = 6 * zoom + 1, kind = -1;
            size_t which = 0;
            auto far = [ & ]( int a, int b ) { return std::max( abs( a - si ), abs( b - sj ) ); };
            for ( size_t k = 0; k < w.probes.size( ); k++ )
                if ( far( w.probes[ k ].x, w.probes[ k ].y ) < best )
                    best = far( w.probes[ k ].x, w.probes[ k ].y ), kind = 0, which = k;
            for ( size_t k = 0; k < w.clamps.size( ); k++ ) {
                const Clamp& c = w.clamps[ k ];
                int d = std::min( std::min( far( c.x1, c.y1 ), far( c.x2, c.y2 ) ), far( ( c.x1 + c.x2 ) / 2, ( c.y1 + c.y2 ) / 2 ) );
                if ( d < best )
                    best = d, kind = 1, which = k;
            }
            if ( w.grounded && far( w.ground.x, w.ground.y ) < best )
                kind = 2;
            if ( kind == 0 )
                w.probes.erase( w.probes.begin( ) + long( which ) );
            else if ( kind == 1 )
                w.clamps.erase( w.clamps.begin( ) + long( which ) );
            else if ( kind == 2 )
                w.grounded = false;
            if ( kind >= 0 )
                w.read( ), touched( );
            break;
        }
        case T_TEXT:
            if ( w.inside( si, sj ) )
                typing = true, tx = tx0 = si, ty = sj;
            break;
        case T_PICK:
            if ( tap && w.inside( si, sj ) )
                for ( int k = 0; k < 20; k++ )
                    if ( PALETTE[ k ] == w.m( si, sj ).type ) {
                        material = k, tool = T_DRAW;
                        if ( PALETTE[ k ] == EMF )
                            setting = int( round_( w.m( si, sj ).emf * 50 / MAX_EMF ) );
                        say( nameOf( k ) );
                    }
            break;
        case T_VIEW:
            if ( tap && w.N > VIEW ) {  // in on the cell tapped, or out again
                zoom = zoom == 1 ? 2 : 1;
                ox = zoom == 1 ? std::max( 0, std::min( w.N - VIEW, si - VIEW / 2 ) ) : 0, oy = zoom == 1 ? std::max( 0, std::min( w.N - VIEW, sj - VIEW / 2 ) ) : 0;
            }
            break;
        }
    }

    // ---- the app, as the window sees it ----
    void move( int x, int y ) override {
        px = x, py = y;
        if ( where == MAIN ) {
            int icon = down ? -1 : iconAt( x, y );
            if ( down )
                worldMove( x, y );
            dirty = dirty || icon != hover || inWorld( x, y );  // (in the world the second line follows the pointer)
            hover = icon;
        } else if ( where == EDIT_S ) {
            int was = editor.under;
            editor.move( x, y ), dirty = dirty || was != editor.under;
        } else if ( where == TEXT_S ) {
        } else if ( where >= MENU_S ) {
            int was = list.under;
            list.move( x, y ), dirty = dirty || was != list.under;
        } else {
            int was = tiles.under;
            tiles.move( x, y ), dirty = dirty || was != tiles.under;
        }
    }
    void press( int x, int y ) override {
        px = x, py = y, dirty = worldDue = true;
        if ( where == MAIN ) {
            pressed = iconAt( x, y );
            if ( pressed >= 0 && pressed < CELLS )
                mark.at = pressed, takeIcon( pressed ), pressed = -1;  // a column's icon: taken as it is touched (the bar's open screens: those wait for the release)
            else if ( pressed < 0 && inWorld( x, y ) )
                worldPress( x, y );
        } else if ( y < BAR_H ) {
            pressed = BAR_FIRST;  // (the bar of another screen is the way back)
        } else if ( where == EDIT_S ) {
            editor.press( x, y );
        } else if ( where == TEXT_S ) {
            pressed = y >= SH - 26 && x < 60 ? 1 : -1;  // (its one button: "edit")
        } else if ( where >= MENU_S ) {
            list.press( x, y );
        } else {
            tiles.press( x, y );
        }
    }
    void release( int x, int y ) override {
        px = x, py = y, dirty = worldDue = true;
        int was = pressed;
        pressed = -1;
        if ( where == MAIN ) {
            if ( down )
                return worldRelease( x, y );
            int icon = iconAt( x, y );
            if ( was < 0 || icon != was )
                return;
            mark.at = icon >= BAR_FIRST ? CELLS + icon - BAR_FIRST : icon;  // (the drum goes on from what was tapped)
            takeIcon( icon );
        } else if ( was == BAR_FIRST ) {
            if ( y < BAR_H + REACH )
                back( );
        } else if ( where == EDIT_S ) {
            int r = editor.release( x, y );
            if ( r == 1 )
                edited( );
            if ( r )
                back( );
        } else if ( where == TEXT_S ) {
            if ( was == 1 && y >= SH - 26 && x < 60 && shownTitle == "Description" ) {
                Field f;
                f.kind = Field::TEXT, f.name = "Description", f.text = w.description;
                editor.open( f ), editing = M_DESCRIPTION, where = EDIT_S;
            }
        } else if ( where >= MENU_S ) {
            int id = list.release( x, y );
            if ( id == BACK )
                back( );
            else if ( id != NONE && id != MORE )
                taken( id );
        } else {
            int id = tiles.release( x, y );
            if ( id != NONE && id != MORE )
                taken( id );
        }
    }
    void takeIcon( int icon ) {  // an icon of the main screen taken: by a tap on it, or by the drum's push while the mark stands on it
        if ( icon < 20 ) {
            material = icon;
            if ( tool != T_DRAW && tool != T_REPLACE && tool != T_LINE && tool != T_FILL )
                tool = T_DRAW;  // (a material is chosen to be painted)
        } else if ( icon < CELLS ) {
            tool = icon - 20, typing = false;
        } else if ( icon == BAR_FIRST + B_RUN ) {
            w.paused = !w.paused, touched( );
        } else if ( icon == BAR_FIRST + B_MENU ) {
            menu( );
        } else {
            tilesOf( icon == BAR_FIRST + B_TOOL ? TOOLS_S : icon == BAR_FIRST + B_BRUSH ? BRUSH_S : icon == BAR_FIRST + B_SCALAR ? SCALAR_S : VECTOR_S );
        }
    }
    void wheel( int way ) override {
        dirty = worldDue = true;
        if ( where == MAIN )
            mark.turn( way, RING_OF );  // (the drum points; its push takes: kit.h's Mark. F3, the Next button, is still the next material at once)
        else if ( where == EDIT_S )
            editor.wheel( way );
        else if ( where >= MENU_S && where != TEXT_S )
            list.wheel( way );
        else if ( where != TEXT_S )
            tiles.wheel( way );
    }
    bool key( const std::string& name, const std::string& typed ) override {
        dirty = worldDue = true;
        if ( where == EDIT_S ) {
            if ( editing == M_DESCRIPTION && name != "Return" && name != "KP_Enter" && name != "Escape" ) {  // (a description is longer than the kit's editor lets a text be)
                std::string& t = editor.f.text;
                if ( name == "BackSpace" || name == "Delete" )
                    t = t.substr( 0, t.empty( ) ? 0 : t.size( ) - 1 );
                else if ( typed.size( ) == 1 && typed[ 0 ] >= ' ' && typed[ 0 ] <= '~' && t.size( ) < 400 )
                    t += typed;
                return true;
            }
            int r = editor.key( name, typed );
            if ( r == 1 )
                edited( );
            if ( r )
                back( );
            return true;
        }
        if ( where != MAIN ) {
            if ( name == "Escape" )
                back( );
            else if ( ( name == "Return" || name == "KP_Enter" ) && where != TEXT_S ) {  // OK, or the drum's push: the marked row or tile, as a tap on it
                const bool rows = where >= MENU_S;
                int id = rows ? ( list.under >= 0 ? list.take( list.under ) : NONE ) : ( tiles.under >= 0 ? tiles.take( tiles.under ) : NONE );
                if ( id == BACK )
                    back( );
                else if ( id != NONE && id != MORE )
                    taken( id );
            }
            return true;
        }
        if ( typing ) {  // the text tool has the keys: letters are stamped, Return is the next line, Escape ends it
            if ( name == "Escape" )
                typing = false;
            else if ( name == "Return" || name == "KP_Enter" )
                tx = tx0, ty += 7;
            else if ( name == "BackSpace" && tx >= tx0 + 4 )
                tx -= 4, w.box( tx, ty, tx + 3, ty + 5, Material( ) ), touched( );
            else if ( typed.size( ) == 1 && typed[ 0 ] >= ' ' && typed[ 0 ] <= '~' )
                stamp( typed[ 0 ] );
            return true;
        }
        if ( name == "Escape" )
            return keepNow( ), false;
        if ( name == "KP_Enter" )  // the drum's push: the icon its mark stands on
            mark.flash( ), takeIcon( marked( ) );
        else if ( name == "space" || name == "Return" )
            w.paused = !w.paused, touched( );
        else if ( name == "F1" )
            once = w.paused;
        else if ( name == "F2" ) {
            w.view = ( w.view + 1 ) % SCALARS, w.bright = SCALAR[ w.view ].bright;
            say( SCALAR[ w.view ].name ), touched( );
        } else if ( name == "F3" )
            material = ( material + 1 ) % 20;
        return true;
    }
    bool wantsPotential( ) const { return !w.probes.empty( ) || w.view == S_POTENTIAL || w.view == S_ELECTRON_POT || w.view == S_HOLE_POT || w.view == S_AVERAGE_POT; }
    // So many steps, whatever the clock says (the check's way; tick( ) is the clock's).
    void advance( int count ) {
        w.settle( );
        w.run( count );
        if ( wantsPotential( ) )
            w.potential( 30 );
        else
            w.read( );
        dirty = worldDue = true;
    }
    // What a tick is for, when a step is slow: the steps. They get BUDGET_S of every frame; the world's picture and the potential it shows are made
    // again every frame only while "steps a frame" fit that share, else eight times a second; the pointer's part of the picture (the name beside an
    // icon, the line under the world) is drawn whenever the pointer says so, from the world's picture as it last was.
    double tick( double now ) override {
        double wait = ticked( now );
        if ( mark.tick( now, &wait ) )
            dirty = true;
        return wait;
    }
    double ticked( double now ) {
        last = now;
        if ( note.size( ) && now >= noteUntil )
            note.clear( ), dirty = true;
        if ( banner.size( ) && now >= bannerUntil )
            banner.clear( ), dirty = true;
        if ( starting || waiting >= 0 ) {  // the picture that says what is coming, then the design
            if ( !splashed )
                return dirty = true, 0;
            int which = waiting;
            waiting = -1;
            if ( starting )
                start( );
            else if ( which >= HIS )
                hisExample( which - HIS );
            else
                example( which );
        }
        keepSoon( );
        if ( where != MAIN )
            return 0.25;
        if ( w.settle( ) )
            dirty = worldDue = true;
        bool run_ = !w.paused || once;
        if ( run_ ) {  // as many steps as fit the frame's share, never fewer than one, never more than "steps a frame"
            double began = clockS( );
            int done = 0;
            do
                w.step( ), done++;
            while ( done < w.perFrame && clockS( ) - began < BUDGET_S );
            windowSteps += done, once = false, slow = done < w.perFrame;
            if ( began - windowAt >= 1 )
                rate = windowSteps / ( began - windowAt ), windowSteps = 0, windowAt = began;
            if ( now - worldAt >= ( slow ? 0.125 : FRAME_S ) - 1e-9 )
                worldDue = true;
        }
        if ( worldDue ) {  // the potential is solved as often as it is shown, no oftener; and it gets no more than a quarter of the time
            worldAt = now, dirty = true;  // (measured on the board, 2026-12-25, one of his worlds of 256: a step 24 ms, the potential's two turns 177 ms, and solved at every picture it left 7 steps a second)
            if ( wantsPotential( ) && now >= potentialDue ) {
                const double began = clockS( );
                w.potential( w.paused ? 4 : 2 );
                potentialDue = now + 3 * ( clockS( ) - began );
            } else {
                w.read( );  // (the probes from the potential as it last stood)
            }
        }
        return w.paused ? 0.25 : FRAME_S;
    }

    // ---- the picture ----
    void renderWorld( ) {  // the materials and the scalar view over them, into worldPx
        const double gain = scalarGain( w.view, w.bright ), sc = 10 * pow( 10.0, w.bright / 10.0 );  // his brightness: ten more is ten times
        uint32_t table[ TYPES + 1 ], warm_[ 65 ], cool_[ 65 ], both_[ 65 ];
        for ( int t = 0; t <= TYPES; t++ )
            table[ t ] = t == TYPES ? OPEN_SWITCH : t >= ABSORBER ? 0 : w.colours ? COLOUR[ t ] : PLAIN;
        for ( int k = 0; k <= 64; k++ )
            warm_[ k ] = warm( k / 64.0 ), cool_[ k ] = cool( k / 64.0 ), both_[ k ] = rgb( 100 + 40 * k / 64, 40, 120 + 30 * k / 64 );
        const uint8_t* look = w.look.data( );
        const int n = w.N;
        const bool view = w.view != S_NONE;
        for ( int y = 0; y < VIEW; y++ )
            for ( int x = 0; x < VIEW; x++ ) {
                int i = ox + x * zoom, j = oy + y * zoom;
                uint32_t c = 0;
                if ( i < n && j < n ) {
                    int kind = look[ j * n + i ];
                    if ( zoom == 2 && kind == VACUUM )  // (two cells a pixel: a wire one cell thick is not lost)
                        kind = look[ j * n + i + 1 ] != VACUUM ? look[ j * n + i + 1 ] : look[ ( j + 1 ) * n + i ] != VACUUM ? look[ ( j + 1 ) * n + i ] : look[ ( j + 1 ) * n + i + 1 ];
                    c = table[ kind ];
                    double v, second = 0;
                    if ( view && w.scalar( w.view, i, j, v, &second ) ) {
                        bool both = false;
                        double t = fabs( v ) * gain;
                        if ( w.view == S_COMBINED ) {  // his picture of the two gases: each by the logarithm of its charge, a fifth of full for each e times more
                            const double holes = v * sc > 1 ? std::min( 1.0, 0.2 * log( v * sc ) ) : 0, electrons = -second * sc > 1 ? std::min( 1.0, 0.2 * log( -second * sc ) ) : 0;
                            both = std::min( holes, electrons ) > 0.5 * std::max( holes, electrons );  // about as much of each (a metal): violet
                            t = std::max( holes, electrons ), v = electrons > holes ? -1 : 1;
                        }
                        if ( t > 0.05 )
                            c = ( both ? both_ : v > 0 ? warm_ : cool_ )[ t >= 1 ? 64 : int( t * 64 ) ];
                    }
                }
                worldPx[ size_t( y * VIEW + x ) ] = c;
            }
    }
    void drawWorld( Picture& p ) {
        if ( worldDue )
            renderWorld( ), worldDue = false;
        for ( int y = 0; y < VIEW; y++ )
            memcpy( p.px + ( VY + y ) * SW + VX, worldPx.data( ) + y * VIEW, VIEW * sizeof( uint32_t ) );
                if ( w.viewVec != V_NONE )
            for ( int y = 4; y < VIEW; y += 8 )
                for ( int x = 4; x < VIEW; x += 8 ) {
                    double vx, vy;
                    w.vector( w.viewVec, ox + x * zoom, oy + y * zoom, vx, vy );
                    double size = hypot( vx, vy ), t = vectorStrength( size, w.brightVec );
                    if ( !( t > 0.05 ) )
                        continue;
                    double len = 2 + 4 * ( t > 1 ? 1 : t );
                    int ex = int( floor( vx / size * len + 0.5 ) ), ey = int( floor( vy / size * len + 0.5 ) );
                    if ( w.vecMode )
                        p.line( VX + x - ex / 2, VY + y - ey / 2, VX + x + ex - ex / 2, VY + y + ey - ey / 2, 0xF0D040 );
                    else
                        p.line( VX + x, VY + y, VX + x + ex, VY + y + ey, 0xF0D040 ), p.dot( VX + x + ex, VY + y + ey, RING );
                }
    }
    static std::string reading( double v, const char* unit ) { return v == v ? figure( v, unit ) : std::string( "--" ) + unit; }  // (a voltage probe on nothing that conducts has nothing to read: his page prints NaN)
    void label( Picture& p, int x, int y, const std::string& s, uint32_t c ) const {  // a reading beside its probe: on black, and not off the world's picture
        int wide = Picture::wide( s );
        x = std::min( x, SW - COL_W - 2 - wide ), x = std::max( x, COL_W + 1 ), y = std::min( std::max( y, VY + 1 ), VY + VIEW - 7 );
        p.box( x - 1, y - 1, wide + 2, 7, 0 ), p.text( x, y, s, c );
    }
    void drawProbes( Picture& p ) const {
        auto seen = [ & ]( int i, int j ) { return i >= ox && j >= oy && i < ox + VIEW * zoom && j < oy + VIEW * zoom; };
        for ( const Clamp& c : w.clamps )
            if ( seen( c.x1, c.y1 ) || seen( c.x2, c.y2 ) ) {
                p.line( pixelX( c.x1 ), pixelY( c.y1 ), pixelX( c.x2 ), pixelY( c.y2 ), GREEN );
                bool across = abs( c.x2 - c.x1 ) > abs( c.y2 - c.y1 );  // (the reading is never in line with its own probe: a line before a number reads as a minus)
                label( p, across ? std::min( pixelX( c.x1 ), pixelX( c.x2 ) ) : pixelX( c.x2 ) + 3, across ? pixelY( c.y2 ) + 3 : pixelY( c.y2 ) - 2, reading( w.shown( c ), "A" ), GREEN );
            }
        for ( const Probe& v : w.probes )
            if ( seen( v.x, v.y ) ) {
                int x = pixelX( v.x ), y = pixelY( v.y );
                p.box( x - 1, y, 3, 1, CYAN ), p.box( x, y - 1, 1, 3, CYAN ), p.dot( x, y, RING );
                label( p, x + 3, y - 2, reading( w.shown( v ), "V" ), CYAN );
            }
        if ( w.grounded && seen( w.ground.x, w.ground.y ) ) {
            int x = pixelX( w.ground.x ), y = pixelY( w.ground.y );
            p.box( x, y - 2, 1, 3, RING ), p.box( x - 2, y + 1, 5, 1, RING ), p.box( x - 1, y + 3, 3, 1, RING );
        }
    }
    std::string under( ) const {  // the second line: what is under the pointer and what the view reads there
        if ( !inWorld( px, py ) )
            return std::string( TOOL_NAME[ tool ] ) + ( tool <= T_ERASE && tool != T_HAND && tool != T_FILL ? " " + std::to_string( brush ) + ( round ? " round" : " square" ) : "" );
        int i = cellX( px ), j = cellY( py );
        if ( i < 0 || j < 0 || i >= w.N || j >= w.N )
            return "";
        const Material& a = w.m( i, j );
        std::string s = a.type == SWITCH && !a.activated ? "open switch" : a.type == EMF ? "source " + std::to_string( int( round_( a.emf * 50 / MAX_EMF ) ) ) : NAME[ a.type ];
        double v, second = 0;
        if ( w.view != S_NONE && w.scalar( w.view, i, j, v, &second ) )
            s += " " + figure( w.view == S_COMBINED && -second > v ? second : v, SCALAR[ w.view ].unit );
        return s;
    }
    void drawMain( Picture& p ) {
        p.clear( );
        drawWorld( p );
        drawProbes( p );
        auto outline = [ & ]( int i0, int j0, int i1, int j1, uint32_t c ) { p.frame( pixelX( i0 ), pixelY( j0 ), ( i1 - i0 ) / zoom + 1, ( j1 - j0 ) / zoom + 1, c ); };
        if ( chosen )
            outline( sx0 + ( moving && down ? li - si : 0 ), sy0 + ( moving && down ? lj - sj : 0 ), sx1 + ( moving && down ? li - si : 0 ), sy1 + ( moving && down ? lj - sj : 0 ), RING );
        if ( down && tool == T_SELECT && !moving )
            outline( std::min( si, li ), std::min( sj, lj ), std::max( si, li ), std::max( sj, lj ), INK );
        if ( down && ( tool == T_LINE || tool == T_IPROBE ) )
            p.line( pixelX( si ), pixelY( sj ), pixelX( li ), pixelY( lj ), tool == T_LINE ? RING : GREEN );
        if ( typing )
            p.box( pixelX( tx ), pixelY( ty + 5 ), std::max( 1, 3 / zoom ), 1, RING );
        if ( !banner.empty( ) ) {  // an example's description, until the first touch
            std::vector<std::string> lines = wrapped( banner, 26 );
            p.box( COL_W + 1, VY + 2, SW - 2 * COL_W - 2, int( lines.size( ) ) * 7 + 3, 0 );
            for ( size_t k = 0; k < lines.size( ); k++ )
                p.text( COL_W + 4, VY + 4 + int( k ) * 7, lines[ k ], RING );
        }
        // the three lines, the columns and the bar over it
        p.box( 0, VY + VIEW, SW, SH - VY - VIEW, 0 ), p.box( 0, 0, SW, BAR_H, 0 ), p.box( 0, BAR_H, COL_W, SH - BAR_H, 0 ), p.box( SW - COL_W, BAR_H, COL_W, SH - BAR_H, 0 );
        char line[ 60 ];
        char when[ 24 ];
        snprintf( when, sizeof when, "%.3gfs", w.time * 1e15 );  // (under a picosecond: in femtoseconds, a step is a fifth of one)
        snprintf( line, sizeof line, "t %s %s", w.time >= 1e-12 || w.time == 0 ? figure( w.time, "s" ).c_str( ) : when, w.resting ? ( "rest " + std::to_string( w.resting ) ).c_str( ) : w.paused ? "paused" : ( std::to_string( int( rate + 0.5 ) ) + "/s" ).c_str( ) );
        const int room = ( SW - KEYS_TAB_W - COL_W - 2 ) / 4;
        // The icon the drum's mark or the pointer is on is named here, on the first line. (Until 2026-12-26 its name stood in
        // a box beside it, over the world: Kevin, "remove he center winow and just highlight them on the side like elswhere".)
        const int named = mark.lit ? marked( ) : hover >= 0 && !down ? hover : -1;
        p.text( COL_W + 1, VY + VIEW, ( named >= 0 ? nameOf( named ) : note.empty( ) ? std::string( line ) : note ).substr( 0, size_t( room + 3 ) ), named >= 0 ? RING : note.empty( ) ? INK : YELLOW );
        p.text( COL_W + 1, VY + VIEW + 6, under( ).substr( 0, size_t( room ) ), RING );
        std::string readings;
        for ( size_t k = w.probes.size( ) > 2 ? w.probes.size( ) - 2 : 0; k < w.probes.size( ); k++ )
            readings += reading( w.shown( w.probes[ k ] ), "V" ) + " ";
        for ( size_t k = w.clamps.size( ) > 2 ? w.clamps.size( ) - 2 : 0; k < w.clamps.size( ); k++ )
            readings += reading( w.shown( w.clamps[ k ] ), "A" ) + " ";
        p.text( COL_W + 1, VY + VIEW + 12, readings.substr( 0, size_t( room ) ), CYAN );
        for ( int k = 0; k < CELLS; k++ ) {
            Rect c = cellOf( k );
            if ( k < 20 && PALETTE[ k ] == VACUUM )
                p.frame( c.x + 2, c.y + 2, c.w - 4, c.h - 4, INK );
            else if ( k < 20 )
                p.centred( c, LETTERS[ k ], shade( COLOUR[ PALETTE[ k ] ], 1.25 ) );
            else
                p.glyph( c, G_TOOL[ k - 20 ], INK );
            if ( k == material || k - 20 == tool )
                p.frame( c, RING );
        }
        for ( int b = 0; b < BAR_CELLS; b++ ) {
            Rect c = BAR.cell( b );
            if ( b == B_RUN )
                p.glyph( c, w.paused ? G_PLAY : G_PAUSE, w.paused ? GREEN : INK );
            else if ( b == B_TOOL && tool < QUICK )
                p.glyph( c, G_TOOL[ tool ], INK );
            else if ( b == B_TOOL )
                p.centred( c, std::string( TOOL_WORD[ tool ] ).substr( 0, 4 ), INK );
            else if ( b == B_BRUSH ) {
                int r = brush > 9 ? 9 : brush;
                for ( int j = 0; j < r; j++ )
                    for ( int i = 0; i < r; i++ )
                        if ( !round || r < 3 || ( 2 * i - r + 1 ) * ( 2 * i - r + 1 ) + ( 2 * j - r + 1 ) * ( 2 * j - r + 1 ) <= r * r )
                            p.dot( c.x + ( c.w - r ) / 2 + i, c.y + ( c.h - r ) / 2 + j, INK );
            } else if ( b == B_SCALAR )
                p.centred( c, std::string( SCALAR_WORD[ w.view ] ).substr( 0, 4 ), w.view ? ORANGE : INK );
            else if ( b == B_VECTOR )
                p.centred( c, w.viewVec ? std::string( ">" ) + std::string( VECTOR_WORD[ w.viewVec ] ).substr( 0, 3 ) : ">off", w.viewVec ? YELLOW : INK );
            else
                p.glyph( c, G_MENU, INK );
            if ( BAR_FIRST + b == pressed )
                p.frame( c, FAINT );
        }
        if ( hover >= 0 && !down && hover != material && hover - 20 != tool )  // the pointer's icon: a grey frame (what is chosen keeps its white one)
            p.frame( cellOf( hover ), FAINT );
        if ( mark.lit )  // the drum's mark: a yellow ring round its icon, over the pointer's
            p.frame( cellOf( marked( ) ), MARKED );
    }
    static std::vector<std::string> wrapped( const std::string& s, size_t wide ) {  // at spaces, lines of at most `wide` letters
        std::vector<std::string> lines;
        std::string line;
        for ( size_t at = 0; at <= s.size( ); ) {
            size_t end = s.find_first_of( " \n", at );
            end = end == std::string::npos ? s.size( ) : end;
            std::string word = s.substr( at, end - at );
            while ( word.size( ) > wide )
                lines.push_back( line.empty( ) ? word.substr( 0, wide ) : line ), word = line.empty( ) ? word.substr( wide ) : word, line.clear( );
            if ( !line.empty( ) && line.size( ) + 1 + word.size( ) > wide )
                lines.push_back( line ), line.clear( );
            line += ( line.empty( ) ? "" : " " ) + word;
            if ( end < s.size( ) && s[ end ] == '\n' )
                lines.push_back( line ), line.clear( );
            at = end + 1;
        }
        if ( !line.empty( ) )
            lines.push_back( line );
        return lines;
    }
    bool draw( Picture& p ) override {
        if ( !dirty )
            return false;
        dirty = false;
        if ( where == MAIN ) {
            drawMain( p );
            splashed = true;
        } else {
            p.clear( );
            if ( where < MENU_S || where >= EDIT_S )  // the bar: the way back (a list has its own first row for that, though the bar is one there too)
                p.text( ARROW.w + 4, 4, where == TEXT_S ? shownTitle : "Back", pressed == BAR_FIRST ? RING : INK );  // (beside the corner's own arrow: "< back" after it was two arrows side by side, and every other sheet says Back with a capital)
            if ( where == EDIT_S ) {
                editor.draw( p );
            } else if ( where == TEXT_S ) {
                std::vector<std::string> lines = wrapped( shown, 32 );
                for ( size_t k = 0; k < lines.size( ) && k < 15; k++ )
                    p.text( 3, BAR_H + 4 + int( k ) * 7, lines[ k ], RING );
                if ( shownTitle == "Description" )
                    p.frame( 2, SH - 24, 56, 22, pressed == 1 ? RING : FAINT ), p.centred( { 2, SH - 24, 56, 22 }, "edit", GREEN, 2 );
            } else if ( where >= MENU_S ) {
                list.draw( p );
            } else {
                tiles.draw( p );
            }
            if ( !note.empty( ) )
                p.box( 0, SH - 8, SW - KEYS_TAB_W, 8, 0 ), p.text( 2, SH - 7, note.substr( 0, 29 ), YELLOW );
        }
        lightDrawn = p.light( );
        p.govern( );
        return true;
    }
};

}  // namespace semi
