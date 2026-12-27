// Sand: what the app shows, with no X in it (sand.cpp puts it on the window; check_sand.cpp looks at it and
// weighs its light). One picture of 135 x 160:
//
//   the world     every cell as it shows (sand.h: shown()), between the two columns and under the bar. A source
//                 is a small cross over it, white in the middle (a drain: dark in the middle). While the
//                 picture is being cleared, a line in the rainbow's colours goes down it.
//   the columns   down the left edge, under the desktop's arrow, thirteen things: the first page of them, or
//                 the second, the more things (THE PAGES, below); down the right edge the twelve machines and
//                 the eraser. An icon each, in the thing's own colours; a white frame round the one chosen.
//   the bar       along the top, right of the arrow: the brush (small, mid, big, or a source: a frame round
//                 the one chosen), how fast a source pours (one to three arrowheads; a touch: the next), "more"
//                 (what is chosen, as its icon; a touch: the left column's other page), a shake, and the bin,
//                 which clears.
//
// The icon under the pointer has its name beside it (a column's toward the middle of the screen, the bar's
// under it) for as long as the pointer is on it, in the start-up log's 4 x 6 letters twice as big (Kevin,
// 2026-12-13: "we need the names of the settings to expand on hover"): a wand held over the glass is the
// pointer, so the name is there before the touch.
//
// Everything there is to choose was on the screen all the time (Kevin, 2026-12-13: "have all the options in
// sand as icons that stay visible"). With twenty-six things to pour that is two columns of thirteen, an icon
// 12 by 11 pixels; the name on the way to it is what makes that enough. Columns and bar are walls to the world.
//
// THE PAGES. Kevin, 2026-12-26: "make a bunch more materials in the sand game that iteract in interesting ways":
// eight more things to pour, and no room left for an icon. What gave is "stay visible", and only for the left
// column: it has two pages of thirteen, the things as they were and the more things, and one of the two is not
// on the screen. The machines, the eraser and the bar stay, every icon is where it was, and nothing chosen is
// ever out of sight: "more", in the bar, is drawn as what is chosen, and a touch on it turns the page (a dot a
// page under it, the one that is up white). The drum's mark walks all of it and the page follows the mark.
// (Not a third column or a row along the floor, which keep every icon up: either takes a tenth of the world,
// and a row of icons under the floor takes the touches meant for what lies on it.)
// ponytail: only the left column has pages. Its second has room for five more things, and a third is PAGES = 3;
// a thirteenth machine has nowhere to go until the right column turns too.
#pragma once
#include <string.h>

#include "../boot_font.h"
#include "sand.h"

namespace sand {

const int SW = 135, SH = 160;
const Rect ARROW = { 0, 0, 14, 14 };            // the desktop's arrow (desk/deskd.py): its own window, a touch there never comes here
const int BAR_H = 14, COL_W = 12, ROWS = 13;    // the bar's rows; a column's columns; the icons down a column
const Rect BAR = { 0, 0, SW, BAR_H }, LEFT = { 0, 0, COL_W, SH }, RIGHT = { SW - COL_W, 0, COL_W, SH };
inline const std::vector<Rect> WALLS = { BAR, LEFT, RIGHT };  // what the world is walled out of
const int PAGES = 2, MORE = 8;                  // the left column's pages; the things on its second (the more things: sand.h)
const int POURS = 2 * ROWS + MORE;              // what can be poured: the left column from the top, then the right, then the left column's second page. EMPTY is the eraser
const int I_ERASE = 2 * ROWS - 1;               // ...which is the right column's last
const uint8_t POUR[ POURS ] = { SAND, WATER, OIL, LAVA, ACID, POWDER, GAS, FIRE, ICE, PLANT, WOOD, ROCK, GLASS,
                                METAL, BATTERY, SENSOR, IGNITER, GATE, MESH, BELT_R, BELT_L, FAN, PUMP, HEATER, COOLER, EMPTY,
                                SEED, BUG, MERCURY, NITRO, SODA, CLAY, WAX, ROCKET };
static_assert( POURS <= ( PAGES + 1 ) * ROWS, "the left column's pages have no room for so many things" );
const int SIZES = 3;                            // the brush's sizes: how far from the pointer it reaches, and for the counted things how many a step
const int REACH[ SIZES ] = { 1, 2, 4 }, GRAINS[ SIZES ] = { 3, 7, 14 };
enum { SMALL, MID, BIG, SOURCE, BRUSHES };      // the brush: three sizes, or a touch plants a source (sand.h)
enum { I_BRUSH = POURS, I_SPEED = I_BRUSH + BRUSHES, I_MORE, I_SHAKE, I_CLEAR, ICONS };  // the icons: the pours, then the bar's from the left ("more" not beside the bin: a touch a cell off does not clear)
const int COL_CELL = ( SH - BAR_H ) / ROWS, BAR_CELL = ( SW - ARROW.w ) / ( ICONS - POURS );  // 11 rows an icon down a column, 15 columns an icon along the bar (17, before "more")
const int REACH_IN = 2;                         // a touch this far into the world is still the icon's: a wand is a pixel or two off, and what it would pour there is not what was meant
const uint32_t INK = 0x8C8C8C, RING = 0xFFFFFF; // the bar's own drawings; the frame round what is chosen
const int PALETTE_MOST = 35;                    // the light of columns, bar and the longest name together at their most, in thousandths of a white screen's (check_sand.cpp measures it)

inline bool in( const Rect& r, int x, int y ) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
// An icon's cell. The pours go by thirteens: the first the left column's first page, the second the right column,
// the third the left column's second page (so every icon that was has the number and the cell it had).
inline Rect cellOf( int icon ) {
    return icon < POURS ? Rect{ icon / ROWS == 1 ? SW - COL_W : 0, BAR_H + icon % ROWS * COL_CELL, COL_W, COL_CELL } : Rect{ ARROW.w + ( icon - POURS ) * BAR_CELL, 0, BAR_CELL, BAR_H };
}
// The page of the left column that shows an icon: its own, or for what is on every page (the right column, the
// bar) the one that is up, `page`. So: whether an icon is in the picture (pageOf( icon, page ) == page), and the
// page to turn to for the drum's mark (page = pageOf( mark, page )).
inline int pageOf( int icon, int page ) { return icon < ROWS ? 0 : icon >= 2 * ROWS && icon < POURS ? icon / ROWS - 1 : page; }
// ponytail: a cell of the second page with no thing in it answers as the world does. A touch there pours into the
// column, which is wall, so nothing comes of it but what a big brush reaches past the column's edge, up to four cells.
inline int iconAt( int x, int y, int page = 0 ) {  // the icon a touch is on with that page of the left column up, or -1: the world (the pixels left over at the far ends are the last icon's)
    if ( y >= BAR_H && ( x < COL_W + REACH_IN || x >= SW - COL_W - REACH_IN ) ) {
        int row = ( y - BAR_H ) / COL_CELL < ROWS ? ( y - BAR_H ) / COL_CELL : ROWS - 1, icon = x >= SW / 2 ? ROWS + row : page ? ( page + 1 ) * ROWS + row : row;
        return icon < POURS ? icon : -1;
    }
    if ( x >= ARROW.w && y < BAR_H + REACH_IN )
        return POURS + ( ( x - ARROW.w ) / BAR_CELL < ICONS - POURS ? ( x - ARROW.w ) / BAR_CELL : ICONS - POURS - 1 );
    return -1;
}

// The icons' drawings, nine dots by nine.
enum { G_PILE, G_DROP, G_BRICKS, G_SPROUT, G_FLAME, G_POOL, G_FLAKE, G_FLASK, G_BOMB, G_CLOUD, G_PLANKS, G_PANE,
       G_WIRE, G_BATTERY, G_TARGET, G_BOLT, G_VALVE, G_MESH, G_RIGHT, G_LEFT, G_FAN, G_PUMP, G_HEAT, G_COLD, G_NOZZLE, G_SHAKE, G_BIN,
       G_SEEDS, G_BUG, G_HG, G_NITRO, G_FIZZ, G_POT, G_CANDLE, G_ROCKET, GLYPHS };
const char* const GLYPH[ GLYPHS ][ 9 ] = {
    { "....#....", ".........", "....#....", ".........", "....#....", "...###...", "..#####..", ".#######.", "#########" },  // a pile
    { "....#....", "....#....", "...###...", "...###...", "..#####..", ".#######.", ".#######.", ".#######.", "..#####.." },  // a drop
    { "####.####", "####.####", ".........", "##.###.##", "##.###.##", ".........", "####.####", "####.####", "........." },  // bricks
    { ".##...##.", "####.####", ".#######.", "..#####..", "....#....", "....#....", "....#....", "....#....", "..#####.." },  // a sprout
    { "....#....", "....#....", "...##....", "...###...", "..####.#.", ".#######.", ".#######.", ".#######.", "..#####.." },  // a flame
    { ".........", ".........", ".........", ".##...##.", "####.####", "#########", "#########", "#########", "#########" },  // a pool
    { "....#....", ".#..#..#.", "..#.#.#..", "...###...", "#########", "...###...", "..#.#.#..", ".#..#..#.", "....#...." },  // a flake
    { "...###...", "....#....", "....#....", "...###...", "..#####..", ".#######.", ".#######.", ".#######.", "..#####.." },  // a flask
    { "......##.", ".....#...", "...###...", "..#####..", ".#######.", ".#######.", ".#######.", "..#####..", "...###..." },  // a bomb
    { ".........", "...##....", "..####.#.", ".########", "#########", "#########", ".#######.", ".........", "........." },  // a cloud
    { "##.##.##.", "##.##.##.", "##.##.##.", "##.##.##.", "##.##.##.", "##.##.##.", "##.##.##.", "##.##.##.", "##.##.##." },  // planks
    { "#########", "#...#...#", "#...#...#", "#...#...#", "#########", "#...#...#", "#...#...#", "#...#...#", "#########" },  // a pane
    { ".........", "##.......", ".#.......", ".#####...", ".....#...", ".....#...", ".....####", ".........", "........." },  // a wire
    { "...###...", ".#######.", ".#.....#.", ".#..#..#.", ".#.###.#.", ".#..#..#.", ".#.....#.", ".#.###.#.", ".#######." },  // a battery
    { "..#####..", ".#.....#.", "#..###..#", "#.#...#.#", "#.#.#.#.#", "#.#...#.#", "#..###..#", ".#.....#.", "..#####.." },  // a target
    { ".....##..", "....##...", "...##....", "..#####..", "....##...", "...##....", "..##.....", ".##......", ".#......." },  // a bolt
    { "#.......#", "##.....##", "###...###", "####.####", "#########", "####.####", "###...###", "##.....##", "#.......#" },  // a valve
    { "#.#.#.#.#", ".........", "#.#.#.#.#", ".........", "#.#.#.#.#", ".........", "#.#.#.#.#", ".........", "#.#.#.#.#" },  // a mesh
    { ".........", ".....#...", "......#..", "########.", "......#..", ".....#...", ".........", "#.#.#.#.#", "#########" },  // a belt, to the right
    { ".........", "...#.....", "..#......", ".########", "..#......", "...#.....", ".........", "#.#.#.#.#", "#########" },  // a belt, to the left
    { "....#....", "...###...", "..#.#.#..", "....#....", "....#....", ".........", ".#.###.#.", "..#####..", ".#.###.#." },  // a fan
    { ".#..#..#.", ".#.###.#.", ".##.#.##.", ".#..#..#.", ".#..#..#.", ".#..#..#.", ".#..#..#.", ".#..#..#.", ".#######." },  // a pump
    { ".#..#..#.", "#..#..#..", ".#..#..#.", "..#..#..#", ".#..#..#.", ".........", "#########", "#########", "........." },  // heat
    { "#########", "#.#.#.#.#", "#..###..#", "#.#####.#", "#..###..#", "#.#.#.#.#", "#.......#", "#########", "........." },  // cold
    { "..#####..", "..#####..", "...###...", ".........", "....#....", ".........", "....#....", ".........", "....#...." },  // a nozzle
    { "#.......#", ".#.....#.", ".#.###.#.", "#..###..#", "#..###..#", "#..###..#", ".#.###.#.", ".#.....#.", "#.......#" },  // something shaking
    { "...###...", "#########", ".........", ".#######.", ".#.#.#.#.", ".#.#.#.#.", ".#.#.#.#.", ".#.#.#.#.", ".#######." },  // a bin
    { ".........", "..##.....", ".####....", ".####.##.", "..##.####", "......##.", ".##......", "####.....", ".##......" },  // seeds
    { ".#.....#.", "..#...#..", "...###...", "#.#####.#", ".#######.", "#.#####.#", ".#######.", "#.#####.#", "...###..." },  // a bug, from above
    { "#..#.....", "#..#.....", "#..#..###", "####.#..#", "#..#.#..#", "#..#..###", "#..#....#", "........#", ".....###." },  // Hg: mercury
    { "....#....", "....#....", "...###...", "...#.#...", "..##.##..", ".###.###.", ".#######.", ".###.###.", "..#####.." },  // a drop with a ! in it: nitro
    { "..##.....", ".#..#....", ".#..#.##.", "..##.#..#", ".....#..#", ".##...##.", "#..#.....", "#..#..#..", ".##......" },  // a fizz: soda
    { ".#######.", "..#####..", "...###...", "..#####..", ".#######.", "#########", "#########", ".#######.", "..#####.." },  // a pot: clay
    { "....#....", "...##....", "...###...", "....#....", "..#####..", "..#####..", "..#####..", "..#####..", "..#####.." },  // a candle: wax
    { "....#....", "...###...", "...###...", "...###...", "...###...", "..#####..", ".##.#.##.", "....#....", "...#.#..." },  // a rocket
};
const int GLYPH_OF[ POURS ] = { G_PILE, G_DROP, G_DROP, G_POOL, G_FLASK, G_BOMB, G_CLOUD, G_FLAME, G_FLAKE, G_SPROUT, G_PLANKS, G_BRICKS, G_PANE,
                                G_WIRE, G_BATTERY, G_TARGET, G_BOLT, G_VALVE, G_MESH, G_RIGHT, G_LEFT, G_FAN, G_PUMP, G_HEAT, G_COLD, -1,  // (the eraser: an empty frame)
                                G_SEEDS, G_BUG, G_HG, G_NITRO, G_FIZZ, G_POT, G_CANDLE, G_ROCKET };
const char* const NAME[ ICONS ] = { "sand", "water", "oil", "lava", "acid", "powder", "gas", "fire", "ice", "plant", "wood", "rock", "glass",
                                    "wire", "battery", "sensor", "igniter", "gate", "mesh", "belt >", "belt <", "fan", "pump", "heater", "cooler", "erase",
                                    "seed", "bug", "mercury", "nitro", "soda", "clay", "wax", "rocket",
                                    "small", "mid", "big", "source", "", "more", "shake", "clear" };
const char* const SPEED_NAME[ SPEEDS ] = { "speed: drip", "speed: flow", "speed: gush" };  // (the speed's name says which it is)

// A thing's colour at dot (i, j) of its icon: the sand in its rainbow (from `hue` on, across), a fire from its
// yellow at the foot to its red at the tip, the things of two shades in both (seed, soda and clay too), a machine in its one.
inline uint32_t inkOf( uint8_t what, int i, int j, int hue ) {
    return what == EMPTY ? INK : what == SAND ? RAINBOW.c[ ( hue + i * HUES / 9 ) % HUES ] : what == FIRE ? colour( FIRE, uint8_t( 3 + j * 3 ) ) : colour( what, uint8_t( what < METAL || what == SEED || what == SODA || what == CLAY ? i & 1 : 0 ) );
}

// THE DRUM'S MARK (Kevin, 2026-12-25: "the wheel should scroll highlighting through the toolbar items (with it
// highlighting for a half second) the click should select that option"; ../kit.h's Mark is the same thing for the
// apps made of the kit). The drum walks a mark over the icons, the pours first and then the bar's; it shows (a yellow
// ring round the icon, its name beside it) for MARK_S after the drum last moved it or the drum's push took it; the
// push (the key KP_Enter: ../toy.h) takes the icon the mark is on as a touch on it would, whether the mark still
// shows or not. A touch on an icon puts the mark there, and after the bin has been taken it goes back to what is
// poured: a push that comes late never clears the picture. The mark goes through both pages of the left column, the
// second after the eraser, and the app turns to the page the mark is on (pageOf()).
const double MARK_S = 0.5;
const uint32_t MARKED = 0xF0D040;
struct Drum {
    int at = 0;         // the icon
    double until = -1;  // it shows while the clock is under this
    // It never stands on the bin: a turn goes past it, so the drum's push cannot clear the picture (Kevin, 2026-12-26:
    // "in sand, don't make the drum button clear"). A touch on the bin clears, and so does the A button, as before.
    void turn( int way, double now ) {
        do
            at = ( ( at + way ) % ICONS + ICONS ) % ICONS;
        while ( at == I_CLEAR );
        until = now + MARK_S;
    }
    void push( double now ) { until = now + MARK_S; }
    bool lit( double now ) const { return now < until; }
};

struct Screen {
    uint32_t px[ SW * SH ];

    void box( int x, int y, int w, int h, uint32_t c ) {
        for ( int j = y < 0 ? 0 : y; j < y + h && j < SH; j++ )
            for ( int i = x < 0 ? 0 : x; i < x + w && i < SW; i++ )
                px[ j * SW + i ] = c;
    }
    void frame( int x, int y, int w, int h, uint32_t c ) { box( x, y, w, 1, c ), box( x, y + h - 1, w, 1, c ), box( x, y, 1, h, c ), box( x + w - 1, y, 1, h, c ); }
    static int wide( const char* s, int k ) { return int( strlen( s ) ) * 4 * k - k; }
    void text( int x, int y, const char* s, uint32_t c, int k ) {  // from its top left, each dot k by k
        for ( ; *s; s++, x += 4 * k ) {
            const uint8_t* rows = BOOT_FONT[ *s >= ' ' && *s <= '~' ? *s - ' ' : 0 ];
            for ( int j = 0; j < 6; j++ )
                for ( int i = 0; i < 4; i++ )
                    if ( rows[ j ] & ( 8 >> i ) )
                        box( x + i * k, y + j * k, k, k, c );
        }
    }
    // The name of the icon the pointer is on, on a black ground: beside a column's icon, toward the middle of
    // the screen; under a bar's (and not off the screen's edge, nor over a column).
    void name( int icon, int speed ) {
        const char* word = icon == I_SPEED ? SPEED_NAME[ speed ] : NAME[ icon ];
        Rect c = cellOf( icon );
        int w = wide( word, 2 ), least = COL_W + 4, most = SW - COL_W - 4 - w;
        int x = icon >= POURS ? c.x + c.w / 2 - w / 2 : icon / ROWS == 1 ? most : least, y = icon < POURS ? ( c.y + 14 > SH ? SH - 14 : c.y ) : BAR_H + 4;
        x = x > most ? most : x < least ? least : x;
        box( x - 2, y - 2, w + 4, 16, 0 ), text( x, y, word, RING, 2 );
    }
    void glyph( const Rect& cell, int g, uint8_t what, int hue ) {  // in the middle of its cell, in the thing's colours
        int x = cell.x + ( cell.w - 9 ) / 2, y = cell.y + ( cell.h - 9 ) / 2;
        for ( int j = 0; j < 9; j++ )
            for ( int i = 0; i < 9; i++ )
                if ( GLYPH[ g ][ j ][ i ] == '#' )
                    box( x + i, y + j, 1, 1, inkOf( what, i, j, hue ) );
    }

    void thing( const Rect& c, int pour, int hue ) {  // a thing's icon in a cell: its drawing, or the eraser's empty frame
        if ( GLYPH_OF[ pour ] >= 0 )
            glyph( c, GLYPH_OF[ pour ], POUR[ pour ], hue );
        else
            frame( c.x + 2, c.y + 2, c.w - 4, c.h - 4, INK );
    }

    // Columns and bar: `pour` is what a touch pours (a place in POUR), `brush` the brush, `speed` how fast a
    // source pours (0 to SPEEDS - 1), `hue` the sand's colour now, `page` the page of the left column that is up.
    void palette( int pour, int brush, int speed, int hue, int page ) {
        box( 0, 0, SW, BAR_H, 0 ), box( 0, BAR_H, COL_W, SH - BAR_H, 0 ), box( SW - COL_W, BAR_H, COL_W, SH - BAR_H, 0 );
        for ( int n = 0; n < ICONS; n++ ) {
            if ( pageOf( n, page ) != page )
                continue;  // (on the left column's other page)
            Rect c = cellOf( n );
            int mx = c.x + c.w / 2, my = c.y + c.h / 2;
            if ( n < POURS ) {
                thing( c, n, hue );
            } else if ( n == I_MORE ) {  // what is chosen, whichever page it is on; under it a dot a page, the one that is up white
                thing( c, pour, hue );
                for ( int p = 0; p < PAGES; p++ )
                    box( mx - PAGES + 1 + 2 * p, c.y + c.h - 2, 1, 1, p == page ? RING : INK );
            } else if ( n < I_BRUSH + SIZES ) {  // a brush: a dot as big as it reaches
                int reach = REACH[ n - I_BRUSH ];
                for ( int j = -reach; j <= reach; j++ )
                    for ( int i = -reach; i <= reach; i++ )
                        if ( i * i + j * j <= reach * reach + reach )
                            box( mx + i, my + j, 1, 1, INK );
            } else if ( n == I_SPEED ) {  // one, two or three arrowheads
                for ( int k = 0; k <= speed; k++ )
                    for ( int j = -2; j <= 2; j++ )
                        box( mx - 2 * speed + 4 * k + 1 - ( j < 0 ? -j : j ), my + j, 1, 1, INK );
            } else {
                glyph( c, n == I_BRUSH + SOURCE ? G_NOZZLE : n == I_SHAKE ? G_SHAKE : G_BIN, EMPTY, 0 );
            }
            if ( n == pour || n == I_BRUSH + brush )
                frame( c.x, c.y, c.w, c.h, RING );
        }
    }

    // The whole picture: the world as it stands, the sources over it, the clearing line at row `wipe` (under 0:
    // none), columns and bar, the name of the icon the pointer is on (`hover`; under 0: none), and the drum's mark
    // (`marked`: its icon's name and a yellow ring round it; under 0: it does not show), with `page` of the left
    // column up (an icon of its other page has neither name nor ring: it is not there).
    void world( const World& w, const std::vector<Source>& sources, int pour, int brush, int speed, int hue, int wipe, int hover = -1, int marked = -1, int page = 0 ) {
        for ( int y = 0; y < SH; y++ ) {
            int i = w.cell( 0, y );
            for ( int x = 0; x < SW; x++, i++ )
                px[ y * SW + x ] = shown( w.kind[ i ], w.aux[ i ], x, y, w.tick );
        }
        for ( const Source& s : sources ) {  // a cross: the middle white (a drain's dark), the arms the thing's colour
            box( s.x - 1, s.y, 3, 1, inkOf( s.what, 4, 4, hue ) ), box( s.x, s.y - 1, 1, 3, inkOf( s.what, 4, 4, hue ) );
            box( s.x, s.y, 1, 1, s.what == EMPTY ? 0 : RING );
        }
        if ( wipe >= 0 && wipe < SH )
            for ( int x = 0; x < SW; x++ )
                px[ wipe * SW + x ] = RAINBOW.c[ x * HUES / SW ];
        palette( pour, brush, speed, hue, page );
        if ( hover >= 0 && hover < ICONS && pageOf( hover, page ) == page )
            name( hover, speed );
        if ( marked >= 0 && marked < ICONS && pageOf( marked, page ) == page ) {
            Rect c = cellOf( marked );
            name( marked, speed ), frame( c.x, c.y, c.w, c.h, MARKED );
        }
    }

    int light( ) const {  // of the whole picture, in thousandths of a white screen's
        long sum = 0;
        for ( uint32_t c : px )
            sum += sand::light( c );
        return int( sum / ( SW * SH ) );
    }
};

// The most light the picture can be, in thousandths of a white screen's: CAP bright cells, every other cell of
// the world the brightest of the dim things, the clearing line across, every source there can be, and the
// columns, the bar and a name at their most.
inline int worstLight( ) {
    int cells = ( SW - 2 * COL_W ) * ( SH - BAR_H );
    return ( CAP * BRIGHT_MOST + ( cells - CAP ) * BULK_MOST + SW * BRIGHT_MOST + SOURCES_MOST * ( 1000 + 4 * BRIGHT_MOST ) ) / ( SW * SH ) + PALETTE_MOST;
}

}  // namespace sand
