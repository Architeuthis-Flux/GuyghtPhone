// kit: what the Circuit and Semi apps share (circuit/, semi/), with no X in it: the picture of 135 x 160 and
// its letters, the light it makes and the governor that holds it to the rule, and the three screens every app
// of the desktop has that is more than a toy: a screen of tiles (Paint's), a list of rows and a value's editor
// (listapp.py's). kitx.h puts an app on the X screen; check_kit.cpp is the check (`make -C circuit check`).
//
// THE LIGHT is Sand's rule (sand/sand.h): the panel is LEDs on a supply that cannot take a mostly lit screen,
// and shows next to nothing of a colour under 120 of 255. light() is a colour's light in thousandths of a white
// pixel's, the picture's is the mean, and no picture is to be over WORST_MOST, a quarter of a white screen.
// Sand holds that by counting its bright cells. Here anything can be drawn, so the rule is held at the end:
// govern() weighs the picture and, if it is over, dims all of it by what brings it to the rule. An app draws
// dim on black and never meets it; it is there for the picture nobody thought of.
//
// THE POINTER is the magnet wand, which is not precise (desk/listapp.py): nothing is chosen where the pointer
// merely is, or by a press alone. A TAP is a press and its release on the same thing; a press that slides off
// is nothing. What can be tapped is 20 pixels or more one way. The thing the pointer is on is named.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "boot_font.h"

namespace kit {

const int SW = 135, SH = 160;
const int BAR_H = 14, COL_W = 12;  // the bar along the top; a column of icons down an edge (Sand's sizes)
const int WORST_MOST = 250;        // a picture's light at the most: thousandths of a white screen's
const int SEEN_LEAST = 120;        // a colour's strongest part is at least this, or the LEDs show nothing of it
const int KEYS_TAB_W = 15, KEYS_TAB_H = 9;  // the desktop's keyboard tab over the bottom right corner (desk/deskd.py)

struct Rect {
    int x, y, w, h;
};
inline bool in( const Rect& r, int x, int y ) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
const Rect ARROW = { 0, 0, 14, 14 };  // the desktop's way out, its own window: a touch there never comes to the app

inline uint32_t rgb( int r, int g, int b ) { return uint32_t( ( r < 0 ? 0 : r > 255 ? 255 : r ) << 16 | ( g < 0 ? 0 : g > 255 ? 255 : g ) << 8 | ( b < 0 ? 0 : b > 255 ? 255 : b ) ); }
inline int light( uint32_t c ) {
    int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
    return ( r * r + g * g + b * b ) * 1000 / ( 3 * 255 * 255 );
}
inline uint32_t shade( uint32_t c, double k ) { return rgb( int( ( c >> 16 & 255 ) * k + 0.5 ), int( ( c >> 8 & 255 ) * k + 0.5 ), int( ( c & 255 ) * k + 0.5 ) ); }
inline uint32_t mix( uint32_t a, uint32_t b, double t ) {  // from a (t = 0) to b (t = 1)
    auto part = [ & ]( int s ) { return int( ( a >> s & 255 ) * ( 1 - t ) + ( b >> s & 255 ) * t + 0.5 ); };
    return rgb( part( 16 ), part( 8 ), part( 0 ) );
}
const uint32_t INK = 0x8C8C8C, RING = 0xFFFFFF, FAINT = 0x787878;  // an app's own drawings; the frame round what is chosen; the least grey that shows
const uint32_t RED = 0xE02818, GREEN = 0x18C830, BLUE = 0x2850F0, YELLOW = 0xE0C000, CYAN = 0x00B4C8, ORANGE = 0xF07800, VIOLET = 0xA040F0;

// A value as it is written beside a part: 4.7k, 100u, 22p. Three figures, the thousands' letter, the unit.
inline std::string short_number( double v, const char* unit = "" ) {
    char text[ 40 ];
    double a = fabs( v );
    if ( a != a )
        return std::string( "?" ) + unit;
    if ( a < 1e-14 )
        return std::string( "0" ) + unit;
    static const struct { double k; const char* s; } STEP[] = { { 1e9, "G" }, { 1e6, "M" }, { 1e3, "k" }, { 1, "" }, { 1e-3, "m" }, { 1e-6, "u" }, { 1e-9, "n" }, { 1e-12, "p" } };
    int n = 0;
    while ( n < 7 && a < STEP[ n ].k * 0.9995 )
        n++;
    double m = v / STEP[ n ].k;
    snprintf( text, sizeof text, fabs( m ) >= 99.95 ? "%.0f" : fabs( m ) >= 9.995 ? "%.1f" : "%.2f", m );
    if ( strchr( text, '.' ) ) {  // 4.70 -> 4.7, 5.00 -> 5
        char* end = text + strlen( text ) - 1;
        while ( *end == '0' )
            *end-- = 0;
        if ( *end == '.' )
            *end = 0;
    }
    return std::string( text ) + STEP[ n ].s + unit;
}
// The next value up or down a part's drawer: 1, 2, 5, 10, 20 ...  (a value between two of them goes to the nearer one that way).
inline double next_125( double v, int way ) {
    if ( v <= 0 )
        return way > 0 ? 1e-12 : v;
    double decade = pow( 10, floor( log10( v ) + 1e-9 ) ), m = v / decade;
    static const double S[] = { 1, 2, 5, 10 };
    if ( way > 0 ) {
        for ( double s : S )
            if ( s > m * 1.0001 )
                return s * decade;
        return 20 * decade;
    }
    for ( int n = 3; n >= 0; n-- )
        if ( S[ n ] < m * 0.9999 )
            return S[ n ] * decade;
    return 0.5 * decade;
}

// ---- the picture ----
struct Picture {
    uint32_t px[ SW * SH ];

    void clear( uint32_t c = 0 ) {
        for ( uint32_t& p : px )
            p = c;
    }
    void dot( int x, int y, uint32_t c ) {
        if ( x >= 0 && x < SW && y >= 0 && y < SH )
            px[ y * SW + x ] = c;
    }
    uint32_t at( int x, int y ) const { return x >= 0 && x < SW && y >= 0 && y < SH ? px[ y * SW + x ] : 0; }
    void box( int x, int y, int w, int h, uint32_t c ) {
        for ( int j = y < 0 ? 0 : y; j < y + h && j < SH; j++ )
            for ( int i = x < 0 ? 0 : x; i < x + w && i < SW; i++ )
                px[ j * SW + i ] = c;
    }
    void box( const Rect& r, uint32_t c ) { box( r.x, r.y, r.w, r.h, c ); }
    void frame( int x, int y, int w, int h, uint32_t c ) { box( x, y, w, 1, c ), box( x, y + h - 1, w, 1, c ), box( x, y, 1, h, c ), box( x + w - 1, y, 1, h, c ); }
    void frame( const Rect& r, uint32_t c ) { frame( r.x, r.y, r.w, r.h, c ); }
    void line( int x0, int y0, int x1, int y1, uint32_t c ) {  // every pixel from one end to the other, both ends too
        int dx = abs( x1 - x0 ), dy = -abs( y1 - y0 ), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
        if ( dx > 4 * SW || -dy > 4 * SH )  // (an end far off the screen: not walked pixel by pixel for ever)
            return;
        for ( ;; ) {
            dot( x0, y0, c );
            if ( x0 == x1 && y0 == y1 )
                return;
            int e2 = 2 * err;
            if ( e2 >= dy )
                err += dy, x0 += sx;
            if ( e2 <= dx )
                err += dx, y0 += sy;
        }
    }
    static int wide( const std::string& s, int k = 1 ) { return s.empty( ) ? 0 : int( s.size( ) ) * 4 * k - k; }
    void text( int x, int y, const std::string& s, uint32_t c, int k = 1 ) {  // from its top left, each dot k by k: the start-up log's 4 x 6 letters
        for ( char ch : s ) {
            const uint8_t* rows = BOOT_FONT[ ch >= ' ' && ch <= '~' ? ch - ' ' : '?' - ' ' ];
            for ( int j = 0; j < 6; j++ )
                for ( int i = 0; i < 4; i++ )
                    if ( rows[ j ] & ( 8 >> i ) )
                        box( x + i * k, y + j * k, k, k, c );
            x += 4 * k;
        }
    }
    void centred( const Rect& r, const std::string& s, uint32_t c, int k = 1 ) { text( r.x + ( r.w - wide( s, k ) ) / 2, r.y + ( r.h - 6 * k + k ) / 2, s, c, k ); }
    // The text as large as fits `most` pixels across (k from `k` down to 1), cut short with a dot if even small is too long. -> the k used
    int fitted( int x, int y, std::string s, uint32_t c, int most, int k = 2 ) {
        s = shortened( s, most );  // (first: what is left of "Transformers (Other Passive Circuits)" is large again)
        while ( k > 1 && wide( s, k ) > most )
            k--;
        text( x, y + ( k == 1 ? 3 : 0 ), s, c, k );
        return k;
    }
    // A text too long for `most` pixels even small: words in brackets at its end go first ("Transformers (Other
    // Passive Circuits)", the shelf a Falstad example came from: on the panel it was "Transformers (Other Passive
    // Ci." with its bracket open, 2026-12-30), then it is cut and ends in two dots.
    static std::string shortened( std::string s, int most ) {
        if ( wide( s, 1 ) <= most )
            return s;
        size_t bracket = s.rfind( " (" );
        if ( bracket != std::string::npos && bracket > 0 && s.back( ) == ')' )
            s.erase( bracket );
        if ( wide( s, 1 ) > most && most >= 12 )
            s = s.substr( 0, size_t( most / 4 - 2 ) ) + "..";
        return s;
    }
    void glyph( const Rect& cell, const char* const* g, uint32_t c, int k = 1 ) {  // a drawing of nine dots by nine ('#': a dot), in the middle of its cell
        int x = cell.x + ( cell.w - 9 * k ) / 2, y = cell.y + ( cell.h - 9 * k ) / 2;
        for ( int j = 0; j < 9; j++ )
            for ( int i = 0; i < 9 && g[ j ][ i ]; i++ )
                if ( g[ j ][ i ] != '.' )
                    box( x + i * k, y + j * k, k, k, c );
    }

    int light( ) const {  // of the whole picture, in thousandths of a white screen's
        long sum = 0;
        for ( uint32_t c : px )
            sum += kit::light( c );
        return int( sum / ( SW * SH ) );
    }
    // The rule held: a picture over `most` is dimmed, all of it alike, to just under it. -> its light afterwards.
    int govern( int most = WORST_MOST ) {
        int now = light( );
        if ( now <= most )
            return now;
        double k = sqrt( double( most ) / ( now + 1 ) );  // (light goes by the square)
        for ( uint32_t& c : px )
            c = shade( c, k );
        while ( ( now = light( ) ) > most )  // (the rounding's last thousandth)
            for ( uint32_t& c : px )
                c = shade( c, 0.98 );
        return now;
    }

    // The picture as a PNG, each pixel k by k (not packed: no library). For the checks' pictures of the screens.
    bool save( const char* path, int k = 4 ) const {
        static uint32_t table[ 256 ];
        if ( !table[ 1 ] )
            for ( uint32_t n = 0; n < 256; n++ ) {
                uint32_t c = n;
                for ( int b = 0; b < 8; b++ )
                    c = c & 1 ? 0xEDB88320u ^ ( c >> 1 ) : c >> 1;
                table[ n ] = c;
            }
        FILE* f = fopen( path, "wb" );
        if ( !f )
            return false;
        auto chunk = [ & ]( const char* name, const std::vector<uint8_t>& body ) {
            uint8_t len[ 4 ] = { uint8_t( body.size( ) >> 24 ), uint8_t( body.size( ) >> 16 ), uint8_t( body.size( ) >> 8 ), uint8_t( body.size( ) ) };
            uint32_t crc = 0xFFFFFFFFu;
            for ( int n = 0; n < 4; n++ )
                crc = table[ ( crc ^ uint8_t( name[ n ] ) ) & 255 ] ^ ( crc >> 8 );
            for ( uint8_t b : body )
                crc = table[ ( crc ^ b ) & 255 ] ^ ( crc >> 8 );
            crc = ~crc;
            uint8_t end[ 4 ] = { uint8_t( crc >> 24 ), uint8_t( crc >> 16 ), uint8_t( crc >> 8 ), uint8_t( crc ) };
            fwrite( len, 1, 4, f ), fwrite( name, 1, 4, f ), fwrite( body.data( ), 1, body.size( ), f ), fwrite( end, 1, 4, f );
        };
        const int W = SW * k, H = SH * k;
        std::vector<uint8_t> head = { uint8_t( W >> 24 ), uint8_t( W >> 16 ), uint8_t( W >> 8 ), uint8_t( W ), uint8_t( H >> 24 ), uint8_t( H >> 16 ), uint8_t( H >> 8 ), uint8_t( H ), 8, 2, 0, 0, 0 };
        std::vector<uint8_t> raw, packed = { 0x78, 0x01 };
        for ( int y = 0; y < H; y++ ) {
            raw.push_back( 0 );
            for ( int x = 0; x < W; x++ ) {
                uint32_t c = px[ ( y / k ) * SW + x / k ];
                raw.push_back( uint8_t( c >> 16 ) ), raw.push_back( uint8_t( c >> 8 ) ), raw.push_back( uint8_t( c ) );
            }
        }
        uint32_t a = 1, b = 0;
        for ( size_t at = 0; at < raw.size( ); at += 65535 ) {
            size_t n = raw.size( ) - at < 65535 ? raw.size( ) - at : 65535;
            packed.push_back( at + n == raw.size( ) ), packed.push_back( uint8_t( n ) ), packed.push_back( uint8_t( n >> 8 ) ), packed.push_back( uint8_t( ~n ) ), packed.push_back( uint8_t( ~n >> 8 ) );
            packed.insert( packed.end( ), raw.begin( ) + long( at ), raw.begin( ) + long( at + n ) );
        }
        for ( uint8_t v : raw )
            a = ( a + v ) % 65521, b = ( b + a ) % 65521;
        for ( int s = 24; s >= 0; s -= 8 )
            packed.push_back( uint8_t( ( b << 16 | a ) >> s ) );
        fwrite( "\x89PNG\r\n\x1a\n", 1, 8, f );
        chunk( "IHDR", head ), chunk( "IDAT", packed ), chunk( "IEND", { } );
        return fclose( f ) == 0;
    }
};

// ---- a row of icons: the bar's, or a column's ----
// `n` cells from one end of `area` to the other, across (a bar) or down (a column); the pixels left over are the
// last cell's. at(): the cell a touch is on, with `reach` pixels more into the app's own picture counted in (a
// wand is a pixel or two off, and what it would do there is not what was meant).
struct Strip {
    Rect area;
    int n;
    bool down;
    int size( ) const { return ( down ? area.h : area.w ) / n; }
    Rect cell( int i ) const { return down ? Rect{ area.x, area.y + i * size( ), area.w, size( ) } : Rect{ area.x + i * size( ), area.y, size( ), area.h }; }
    int at( int x, int y, int reach = 0 ) const {
        Rect r = down ? Rect{ area.x - reach, area.y, area.w + 2 * reach, area.h } : Rect{ area.x, area.y, area.w, area.h + reach };
        if ( !in( r, x, y ) )
            return -1;
        int i = ( down ? y - area.y : x - area.x ) / size( );
        return i < n ? i : n - 1;
    }
};
// The name of the icon the pointer is on, twice the letters' size on a black ground: beside a column's cell,
// toward the middle of the screen; under a bar's. Never off the screen.
inline void name_tag( Picture& p, const Rect& cell, bool column, const std::string& word ) {
    if ( word.empty( ) )
        return;
    int k = Picture::wide( word, 2 ) + 8 <= SW - 2 * COL_W ? 2 : 1, w = Picture::wide( word, k ), h = 6 * k + 3;
    int x = column ? ( cell.x < SW / 2 ? cell.x + cell.w + 4 : cell.x - 4 - w ) : cell.x + cell.w / 2 - w / 2;
    int y = column ? cell.y : cell.y + cell.h + 4;
    x = x + w > SW - 3 ? SW - 3 - w : x, x = x < 3 ? 3 : x, y = y + h > SH ? SH - h : y;
    p.box( x - 2, y - 2, w + 4, h + 1, 0 ), p.frame( x - 3, y - 3, w + 6, h + 3, FAINT ), p.text( x, y, word, RING, k );
}

// ---- the drum's mark on an app's icons ----
// Kevin, 2026-12-25: "the wheel should scroll highlighting through the toolbar items (with it highlighting for a half
// second) the click should select that option". The drum walks a mark over the icons of an app's main screen, in the
// order the app counts them; the mark shows (a ring round the icon; its name on the app's own line of words, since
// 2026-12-26: no box beside it) for MARK_S after the drum
// last moved it or the drum's push took it; the push (it comes as the key KP_Enter: toy.h, desk/deskd.py; every
// other screen takes that key as it takes Return) takes the icon the mark stands on, as a tap on it would, whether
// the mark still shows or not: so a push that comes late chooses what was pointed at, and never does what OK does on
// that screen. A tap on an icon puts the mark there. On a screen of tiles or a list the drum moves their own mark
// and the push takes it.
const double MARK_S = 0.5;
const uint32_t MARKED = 0xF0D040;  // the mark's ring: yellow, so it is not taken for the white ring of what is chosen
struct Mark {
    int at = 0;         // the place, in the app's order
    double until = -1;  // it shows while the clock is under this
    bool due = false;   // moved or taken since the clock was last told (an event has no clock of its own: the tick after it has)
    bool lit = false;   // showing, as of the last tick
    void turn( int way, int count ) { at = ( ( at + way ) % count + count ) % count, due = true; }
    void flash( ) { due = true; }
    // Once a tick. *wait is cut to when the mark goes. -> whether the picture is to be drawn again: the mark came, moved or went
    bool tick( double now, double* wait = nullptr ) {
        const bool was = lit, moved = due;
        if ( due )
            until = now + MARK_S, due = false;
        lit = now < until;
        if ( lit && wait && until - now < *wait )
            *wait = until - now;
        return moved || was != lit;
    }
};

// ---- a screen of tiles: Paint's ----
// Under the bar: a line that names the tile the pointer is on (the screen's own title while it is on none),
// and the tiles, TILE_H rows each and `cols` to a row. More tiles than fit: the last cell of each page is
// "more", the next page. tap(): the id of the tile a press and its release were both on, or NONE.
const int NONE = -1, MORE = -2, BACK = -3;
const int NOTE_H = 13, TILE_H = 22;
struct Tile {
    int id;
    std::string name;            // what the top line says while the pointer is on it
    const char* const* glyph;    // its drawing, nine by nine, shown twice the size; or nullptr and
    std::string label;           // ...a word of up to six letters (two lines if there is a space in it)
    uint32_t ink = INK;
    bool on = false;             // chosen now: a white frame
};
struct Tiles {
    std::string title;
    std::vector<Tile> tiles;
    int cols = 5, page = 0, under = -1, pressed = -1;  // the tile the pointer is on, and the one a press came down on (places on this page)
    Rect area = { 0, BAR_H, SW, SH - BAR_H };

    int rows( ) const { return ( area.h - NOTE_H ) / TILE_H; }
    int fit( ) const { return rows( ) * cols; }
    int pages( ) const { return int( tiles.size( ) ) <= fit( ) ? 1 : ( int( tiles.size( ) ) + fit( ) - 2 ) / ( fit( ) - 1 ); }
    int shown( ) const { return pages( ) == 1 ? int( tiles.size( ) ) : fit( ); }  // cells on this page that hold something ("more" too)
    const Tile* tile( int place ) const {  // the tile in a cell of this page; nullptr: "more", or nothing
        int i = pages( ) == 1 ? place : place == fit( ) - 1 ? -1 : page * ( fit( ) - 1 ) + place;
        return i >= 0 && i < int( tiles.size( ) ) ? &tiles[ size_t( i ) ] : nullptr;
    }
    bool more( int place ) const { return pages( ) > 1 && place == fit( ) - 1; }
    Rect cell( int place ) const {
        int w = area.w / cols;
        return { area.x + place % cols * w, area.y + NOTE_H + place / cols * TILE_H, w, TILE_H };
    }
    int at( int x, int y ) const {
        if ( !in( area, x, y ) || y < area.y + NOTE_H )
            return -1;
        int place = ( y - area.y - NOTE_H ) / TILE_H * cols + ( x - area.x ) / ( area.w / cols );
        return ( x - area.x ) / ( area.w / cols ) < cols && place < fit( ) && ( tile( place ) || more( place ) ) ? place : -1;
    }
    void move( int x, int y ) { under = at( x, y ); }
    void press( int x, int y ) { under = pressed = at( x, y ); }
    int release( int x, int y ) {
        int was = pressed, now = at( x, y );
        pressed = -1, under = now;
        return was >= 0 && was == now ? take( now ) : NONE;
    }
    int take( int place ) {  // a tile taken: its id; "more": the next page, and MORE
        if ( more( place ) )
            return page = ( page + 1 ) % pages( ), under = -1, MORE;
        const Tile* t = tile( place );
        return t ? t->id : NONE;
    }
    void wheel( int way ) {  // the drum: the mark to the next tile, or the one before
        int n = 0;
        while ( n < fit( ) && ( tile( n ) || more( n ) ) )
            n++;
        under = n ? ( ( under < 0 ? ( way > 0 ? -1 : 0 ) : under ) + way + n ) % n : -1;
    }
    void draw( Picture& p ) const {
        p.box( area, 0 );
        const Tile* t = under >= 0 ? tile( under ) : nullptr;
        std::string note = t ? t->name : under >= 0 && more( under ) ? "more" : title;
        p.fitted( area.x + 2, area.y + 1, note, t || under >= 0 ? RING : INK, area.w - 4 );
        for ( int place = 0; place < fit( ); place++ ) {
            Rect c = cell( place ), inner = { c.x + 1, c.y + 1, c.w - 2, c.h - 2 };
            const Tile* q = tile( place );
            if ( !q && !more( place ) )
                continue;
            bool struck = place == pressed;
            if ( struck )
                p.box( inner, INK );
            uint32_t ink = struck ? 0 : q ? q->ink : INK;
            if ( !q ) {
                p.centred( inner, ">>", ink, 2 );
            } else if ( q->glyph ) {
                p.glyph( inner, q->glyph, ink, 2 );
            } else {
                size_t space = q->label.find( ' ' );
                if ( space == std::string::npos )
                    p.centred( inner, q->label, ink, Picture::wide( q->label, 2 ) <= inner.w - 2 ? 2 : 1 );
                else
                    p.centred( { inner.x, inner.y, inner.w, inner.h / 2 + 1 }, q->label.substr( 0, space ), ink ), p.centred( { inner.x, inner.y + inner.h / 2 - 1, inner.w, inner.h / 2 + 1 }, q->label.substr( space + 1 ), ink );
            }
            if ( q && q->on )
                p.frame( inner, RING );
            else if ( place == under && !struck )
                p.frame( inner, FAINT );
        }
    }
};

// ---- a list of rows: listapp.py's ----
// Rows ROW_H high, the whole screen across, under the bar. The first is the way back and says where one is.
// Rows that do not fit are paged by a "v more" row at the foot and a "^ back up" row at the head. A row has
// a word at its left and may have a value at its right. tap(): the row's id, BACK, or NONE.
const int ROW_H = 13;
struct Row {
    int id;
    std::string word, value;
    uint32_t ink = RING;
};
struct List {
    std::string title;
    std::vector<Row> rows;
    int top = 0, under = -1, pressed = -1;  // the first row shown; the place (on the screen) under the pointer, and pressed
    Rect area = { 0, BAR_H, SW, SH - BAR_H };

    int fit( ) const { return area.h / ROW_H - 1; }  // places under the title's row
    // What stands at a place under the title: a row's index, or -1 "^ back up", -2 "v more", -3 nothing
    int what( int place ) const {
        int n = int( rows.size( ) );
        if ( n <= fit( ) )
            return place < n ? place : -3;
        bool up = top > 0;
        if ( up && place == 0 )
            return -1;
        int first = top - ( up ? 1 : 0 ), i = first + place, last = first + fit( ) - 1;  // the row at this place if all the places held rows
        if ( place == fit( ) - 1 && last < n - 1 )
            return -2;
        return i < n ? i : -3;
    }
    int step( ) const { return fit( ) - 2; }  // rows a page moves on by: every row is passed once
    int at( int x, int y ) const {
        if ( !in( area, x, y ) )
            return -1;
        int place = ( y - area.y ) / ROW_H;  // 0: the title
        return place <= fit( ) ? place : -1;
    }
    void move( int x, int y ) { under = at( x, y ); }
    void press( int x, int y ) { under = pressed = at( x, y ); }
    int release( int x, int y ) {
        int was = pressed, now = at( x, y );
        pressed = -1, under = now;
        return was >= 0 && was == now ? take( now ) : NONE;
    }
    int take( int place ) {
        if ( place == 0 )
            return BACK;
        int w = what( place - 1 );
        if ( w == -1 )
            return top = top - step( ) < 0 ? 0 : top - step( ), MORE;
        if ( w == -2 )
            return top = top + step( ) > int( rows.size( ) ) - 1 ? int( rows.size( ) ) - 1 : top + step( ), MORE;
        return w >= 0 ? rows[ size_t( w ) ].id : NONE;
    }
    void wheel( int way ) {  // the drum: the mark to the next row, or the one before. The title's row (the way back) is one of them, and so are "v more" and "^ back up", which take( ) pages by
        int n = 0;
        while ( n < fit( ) && what( n ) != -3 )
            n++;
        under = ( ( under < 0 || under > n ? 0 : under ) + way + n + 1 ) % ( n + 1 );
    }
    void draw( Picture& p ) const {
        p.box( area, 0 );
        for ( int place = 0; place <= fit( ); place++ ) {
            Rect r = { area.x, area.y + place * ROW_H, area.w, ROW_H };
            int w = place ? what( place - 1 ) : 0;
            if ( place && w == -3 )
                continue;
            std::string word = !place ? "< " + title : w == -1 ? "^ back up" : w == -2 ? "v more" : rows[ size_t( w ) ].word;
            std::string value = place && w >= 0 ? rows[ size_t( w ) ].value : "";
            uint32_t ink = !place || w < 0 ? INK : rows[ size_t( w ) ].ink;
            bool struck = place == pressed;
            if ( struck )
                p.box( r.x, r.y, r.w, r.h - 1, INK ), ink = 0;
            else if ( place == under )
                ink = !place || w < 0 ? RING : YELLOW;  // the row under the pointer: lettered in another colour, nothing moved
            int vw = value.empty( ) ? 0 : Picture::wide( value, 1 ) + 4;
            p.fitted( r.x + 2, r.y + 1, word, ink, r.w - 4 - vw );
            if ( vw )
                p.text( r.x + r.w - vw + 2, r.y + 4, value, struck ? 0 : place == under ? YELLOW : CYAN );
        }
    }
};

// ---- a value's editor ----
// What can be set about a thing, a Field each; the app shows them as a List (the value at the right) and a tap
// on one opens this, a screen of its own: the name, the value large, "-" and "+" for a step (a number: the next
// of 1, 2, 5, 10 ...; a count: one; a choice: the next of its names), "/10" and "x10" for a number, and "OK"
// and "Cancel". The drum steps as "-" and "+" do. A text takes the keys that come (the desktop's keyboard).
struct Field {
    enum Kind { NUMBER, COUNT, CHOICE, FLAG, TEXT } kind = NUMBER;
    std::string name, unit;
    double v = 0, lo = 0, hi = 1e12;
    std::vector<std::string> choices;  // CHOICE: v is the place in this
    std::string text;
    bool linear = false;  // NUMBER: steps of a twentieth of lo..hi, not 1-2-5 (a slider's place, a phase)

    std::string shown( ) const {
        if ( kind == TEXT )
            return text;
        if ( kind == FLAG )
            return v != 0 ? "on" : "off";
        if ( kind == CHOICE )
            return int( v ) >= 0 && int( v ) < int( choices.size( ) ) ? choices[ size_t( v ) ] : "?";
        if ( kind == COUNT ) {
            char t[ 24 ];
            return snprintf( t, sizeof t, "%d", int( v ) ), std::string( t ) + unit;
        }
        return short_number( v, unit.c_str( ) );
    }
    void step( int way ) {
        if ( kind == FLAG )
            v = v == 0;
        else if ( kind == CHOICE )
            v = choices.empty( ) ? 0 : double( ( int( v ) + way + int( choices.size( ) ) ) % int( choices.size( ) ) );
        else if ( kind == COUNT )
            v = v + way;
        else if ( kind == NUMBER && linear )
            v = round( ( v + way * ( hi - lo ) / 20 ) * 1e9 ) / 1e9;
        else if ( kind == NUMBER )
            v = v < 0 ? -next_125( -v, -way ) : v == 0 && lo < 0 && way < 0 ? -1e-12 : next_125( v, way );
        clamp( );
    }
    void clamp( ) {
        if ( kind == NUMBER || kind == COUNT )
            v = v < lo ? lo : v > hi ? hi : v;
    }
};
enum { E_MINUS, E_PLUS, E_DOWN, E_UP, E_CANCEL, E_OK, E_BUTTONS };
struct Editor {
    Field f, was;
    int under = -1, pressed = -1;
    Rect area = { 0, BAR_H, SW, SH - BAR_H };

    void open( const Field& field ) { f = was = field, under = pressed = -1; }
    bool has( int b ) const { return b >= E_CANCEL || ( f.kind != Field::TEXT && ( b < E_DOWN || ( f.kind == Field::NUMBER && !f.linear ) ) ); }
    Rect button( int b ) const {
        int w = area.w / 2, y = area.y + 44 + b / 2 * 30 + ( b >= E_CANCEL ? 6 : 0 );
        return { area.x + b % 2 * w + 2, y, w - 4, 27 };
    }
    int at( int x, int y ) const {
        for ( int b = 0; b < E_BUTTONS; b++ )
            if ( has( b ) && in( button( b ), x, y ) )
                return b;
        return -1;
    }
    void move( int x, int y ) { under = at( x, y ); }
    void press( int x, int y ) { under = pressed = at( x, y ); }
    // -> 0: still open; 1: closed with the value to be taken (f); -1: closed, the value as it was
    int release( int x, int y ) {
        int was_ = pressed, now = at( x, y );
        pressed = -1, under = now;
        return was_ >= 0 && was_ == now ? act( now ) : 0;
    }
    int act( int b ) {
        if ( b == E_MINUS || b == E_PLUS )
            f.step( b == E_PLUS ? 1 : -1 );
        else if ( b == E_DOWN || b == E_UP )
            f.v = b == E_UP ? f.v * 10 : f.v / 10, f.clamp( );
        else if ( b == E_CANCEL )
            return f = was, -1;
        else if ( b == E_OK )
            return 1;
        return 0;
    }
    void wheel( int way ) {
        if ( f.kind != Field::TEXT )
            f.step( way );
    }
    int key( const std::string& name, const std::string& typed ) {  // -> as release()
        if ( name == "Return" || name == "KP_Enter" )
            return 1;
        if ( name == "Escape" )
            return f = was, -1;
        if ( f.kind == Field::TEXT ) {
            if ( name == "BackSpace" || name == "Delete" )
                f.text = f.text.substr( 0, f.text.empty( ) ? 0 : f.text.size( ) - 1 );
            else if ( typed.size( ) == 1 && typed[ 0 ] >= ' ' && typed[ 0 ] <= '~' && f.text.size( ) < 60 )
                f.text += typed;
        } else if ( name == "Left" || name == "Down" || name == "minus" ) {
            f.step( -1 );
        } else if ( name == "Right" || name == "Up" || name == "plus" || name == "equal" ) {
            f.step( 1 );
        }
        return 0;
    }
    void draw( Picture& p ) const {
        static const char* const WORD[ E_BUTTONS ] = { "-", "+", "/10", "x10", "Cancel", "OK" };
        p.box( area, 0 );
        p.fitted( area.x + 2, area.y + 2, f.name, INK, area.w - 4 );
        std::string v = f.shown( ) + ( f.kind == Field::TEXT ? "_" : "" );
        int k = 3;
        while ( k > 1 && Picture::wide( v, k ) > area.w - 4 )
            k--;
        if ( Picture::wide( v, k ) > area.w - 4 )
            v = v.substr( v.size( ) - size_t( ( area.w - 4 ) / 4 ) );  // (a long text: its end, where the typing is)
        p.text( area.x + ( area.w - Picture::wide( v, k ) ) / 2, area.y + 18 + ( 18 - 6 * k ) / 2, v, RING, k );
        for ( int b = 0; b < E_BUTTONS; b++ ) {
            if ( !has( b ) )
                continue;
            Rect r = button( b );
            bool struck = b == pressed;
            if ( struck )
                p.box( r, INK );
            else
                p.frame( r, b == under ? RING : FAINT );
            p.centred( r, WORD[ b ], struck ? 0 : b == E_OK ? GREEN : b == under ? RING : INK, 2 );
        }
    }
};

// ---- an app, as the window sees it (kitx.h) ----
struct App {
    virtual ~App( ) { }
    virtual void move( int x, int y ) = 0;
    virtual void press( int x, int y ) = 0;
    virtual void release( int x, int y ) = 0;
    virtual void wheel( int way ) = 0;  // +1: the drum turned on (X's button 5), -1: back
    virtual bool key( const std::string& name, const std::string& typed ) = 0;  // X's name of the key ("Escape", "F1", "a") and what it types; false: the app is to end
    virtual double tick( double now ) = 0;  // what is due is done; -> seconds until the next is wanted (an event wakes it sooner)
    virtual bool draw( Picture& p ) = 0;    // -> whether the picture has changed since the last (false: p is not touched)
};

}  // namespace kit
