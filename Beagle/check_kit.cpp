// The check of kit.h (the picture, the light's governor, tiles, the list, the editor): `make -C circuit check`
// runs it. No X, no files but the pictures it is asked for:  check_kit [FOLDER]  writes its screens there as PNGs.
#include <stdio.h>

#include "kit.h"

using namespace kit;

static int failed;
static void check( bool ok, const char* what ) {
    printf( "  %s  %s\n", ok ? "ok  " : "FAIL", what );
    failed += !ok;
}

int main( int argc, char** argv ) {
    char line[ 300 ];
    std::string shots = argc > 1 ? argv[ 1 ] : "";
    static Picture p;
    printf( "kit:\n" );
    {  // the light and its governor
        p.clear( 0xFFFFFF );
        int white = p.light( ), after = p.govern( );
        bool even = p.px[ 0 ] == p.px[ SW * SH - 1 ] && ( p.px[ 0 ] >> 16 ) == ( p.px[ 0 ] & 255 );
        p.clear( 0 ), p.box( 0, 0, SW, 30, RED );
        int red = p.light( );
        uint32_t before = p.px[ 0 ];
        p.govern( );
        snprintf( line, sizeof line, "a white screen is %d thousandths and comes out of the governor at %d, all of it alike; a picture of %d is not touched", white, after, red );
        check( white == 1000 && after <= WORST_MOST && after > WORST_MOST - 25 && even && red < WORST_MOST && p.px[ 0 ] == before, line );
        bool seen = true;
        for ( uint32_t c : { INK, FAINT, RED, GREEN, BLUE, YELLOW, CYAN, ORANGE, VIOLET } )
            seen = seen && ( int( c >> 16 & 255 ) >= SEEN_LEAST || int( c >> 8 & 255 ) >= SEEN_LEAST || int( c & 255 ) >= SEEN_LEAST );
        check( seen, "every colour the kit names has a part of 120 or more: the LEDs show it" );
    }
    {  // numbers as they are written, and the drawer's steps
        bool ok = short_number( 4700 ) == "4.7k" && short_number( 1e-5, "F" ) == "10uF" && short_number( 0.001 ) == "1m" && short_number( 22e-12 ) == "22p" && short_number( 0 ) == "0" && short_number( -12.5 ) == "-12.5" && short_number( 1e6 ) == "1M" && short_number( 999.96 ) == "1k" && short_number( 150 ) == "150";
        check( ok, "4700 is 4.7k, a hundred-thousandth of a farad 10uF, 999.96 is 1k" );
        double v = 1000;
        std::string up, down;
        for ( int n = 0; n < 4; n++ )
            v = next_125( v, 1 ), up += short_number( v ) + " ";
        for ( int n = 0; n < 5; n++ )
            v = next_125( v, -1 ), down += short_number( v ) + " ";
        snprintf( line, sizeof line, "from 1k up: %s and down again: %s; 3.3k goes to 5k and to 2k", up.c_str( ), down.c_str( ) );
        check( up == "2k 5k 10k 20k " && down == "10k 5k 2k 1k 500 " && next_125( 3300, 1 ) == 5000 && next_125( 3300, -1 ) == 2000, line );
    }
    {  // a tap is a press and its release on one thing
        static const char* const G[ 9 ] = { "....#....", "...###...", "..#####..", ".#######.", "#########", ".#######.", "..#####..", "...###...", "....#...." };
        Tiles t;
        t.title = "Parts";
        for ( int n = 0; n < 40; n++ )
            t.tiles.push_back( { 100 + n, "part " + std::to_string( n ), n % 3 ? G : nullptr, n % 3 ? "" : "ab " + std::to_string( n ), n % 2 ? CYAN : INK, n == 1 } );
        Rect c = t.cell( 7 );
        t.press( c.x + 5, c.y + 5 );
        int same = t.release( c.x + c.w - 3, c.y + c.h - 3 );
        t.press( c.x + 5, c.y + 5 );
        int off = t.release( c.x + c.w + 3, c.y + 5 );
        int fit = t.fit( ), pages = t.pages( );
        Rect last = t.cell( fit - 1 );
        t.press( last.x + 3, last.y + 3 );
        int more = t.release( last.x + 3, last.y + 3 );
        t.press( c.x + 5, c.y + 5 );
        int second = t.release( c.x + 5, c.y + 5 );
        bool big = c.w >= 20 && c.h >= 20;
        // every tile is on some page exactly once
        std::vector<int> met( 40, 0 );
        for ( t.page = 0; t.page < pages; t.page++ )
            for ( int place = 0; place < fit; place++ )
                if ( const Tile* q = t.tile( place ) )
                    met[ size_t( q->id - 100 ) ]++;
        bool once = true;
        for ( int m : met )
            once = once && m == 1;
        t.page = 0, t.move( c.x + 5, c.y + 5 );
        t.draw( p );
        if ( !shots.empty( ) )
            p.save( ( shots + "/kit-tiles.png" ).c_str( ) );
        snprintf( line, sizeof line, "tiles of %d by %d, %d to a page: a tap takes one (%d), a press that slid off nothing (%d), the last cell is the next page (%d of %d), where the same cell is tile %d; all 40 on a page once", c.w, c.h, fit, same, off, t.page, pages, second );
        check( big && same == 107 && off == NONE && more == MORE && second == 100 + fit - 1 + 7 && once && pages == 2, line );
    }
    {  // the list: paged, every row passed once
        List l;
        l.title = "Examples";
        for ( int n = 0; n < 31; n++ )
            l.rows.push_back( { n, "row number " + std::to_string( n ), n % 4 ? "" : "4.7k" } );
        std::vector<int> met( 31, 0 );
        int pages = 0;
        for ( ;; pages++ ) {
            for ( int place = 0; place < l.fit( ); place++ )
                if ( l.what( place ) >= 0 )
                    met[ size_t( l.what( place ) ) ]++;
            int foot = l.fit( );  // the last place on the screen (place 0 is the title)
            if ( l.what( foot - 1 ) != -2 )
                break;
            l.take( foot );
        }
        bool all = true;
        for ( int m : met )
            all = all && m >= 1;
        int y = l.area.y + 3 * ROW_H + 4;
        l.top = 0;
        l.press( 40, y );
        int row = l.release( 90, y + 3 );
        l.press( 40, y );
        int slid = l.release( 40, y + ROW_H + 2 );
        l.press( 10, l.area.y + 2 );
        int back = l.release( 10, l.area.y + 2 );
        l.move( 30, y );
        l.draw( p );
        if ( !shots.empty( ) )
            p.save( ( shots + "/kit-list.png" ).c_str( ) );
        snprintf( line, sizeof line, "a list of 31 rows, %d to a screen: every row shown on one of its %d pages; a tap takes row %d, a press that slid a row down nothing (%d), the title's row is the way back", l.fit( ), pages + 1, row, slid );
        check( all && row == 2 && slid == NONE && back == BACK, line );
    }
    {  // the editor
        Field f;
        f.name = "Resistance", f.unit = "ohm", f.v = 1000, f.lo = 1e-3, f.hi = 1e9;
        Editor e;
        e.open( f );
        auto tap = [ & ]( int b ) { Rect r = e.button( b ); e.press( r.x + 4, r.y + 4 ); return e.release( r.x + r.w - 4, r.y + r.h - 4 ); };
        tap( E_PLUS ), tap( E_PLUS ), tap( E_UP );
        double v = e.f.v;
        e.wheel( -1 );
        double turned = e.f.v;
        e.draw( p );
        if ( !shots.empty( ) )
            p.save( ( shots + "/kit-editor.png" ).c_str( ) );
        int ok = tap( E_OK );
        e.open( f ), tap( E_MINUS );
        int cancel = tap( E_CANCEL );
        Field c;
        c.kind = Field::CHOICE, c.choices = { "DC", "AC", "square" }, c.v = 2;
        c.step( 1 );
        Field t;
        t.kind = Field::TEXT, t.name = "Text";
        Editor te;
        te.open( t ), te.key( "h", "h" ), te.key( "i", "i" ), te.key( "x", "x" ), te.key( "BackSpace", "" );
        Rect b = e.button( E_PLUS );
        snprintf( line, sizeof line, "1k, + + x10 is %s, the drum back %s; OK takes it (%d), Cancel gives back %s (%d); a choice goes round; a text takes the keys (\"%s\"); a button is %d by %d", short_number( v ).c_str( ), short_number( turned ).c_str( ), ok, short_number( e.f.v ).c_str( ), cancel, te.f.text.c_str( ), b.w, b.h );
        check( v == 50000 && turned == 20000 && ok == 1 && cancel == -1 && e.f.v == 1000 && c.v == 0 && te.f.text == "hi" && b.w >= 40 && b.h >= 20, line );
    }
    {  // a name beside an icon stays on the screen
        p.clear( );
        Strip col = { { 0, BAR_H, COL_W, SH - BAR_H }, 13, true }, bar = { { ARROW.w, 0, SW - ARROW.w, BAR_H }, 6, false };
        name_tag( p, col.cell( 12 ), true, "transistor" ), name_tag( p, bar.cell( 5 ), false, "menu" );
        bool inside = p.light( ) > 0 && col.at( 3, BAR_H + 5 ) == 0 && col.at( 13, BAR_H + 5, 2 ) == 0 && col.at( 15, BAR_H + 5, 2 ) == -1 && bar.at( SW - 1, 3 ) == 5 && col.at( 5, SH - 1 ) == 12;
        check( inside, "a strip's cells: a touch two pixels off a column is still its icon, the pixels left over are the last cell's" );
    }
    {  // the drum's mark: where it goes, how long it shows; and the drum on a list
        Mark m;
        m.at = 3;
        m.turn( 1, 10 ), m.turn( 1, 10 );
        double wait = 1;
        bool came = m.tick( 50.0, &wait ) && m.lit && m.at == 5 && wait > 0.49 && wait <= 0.5;
        bool still = !m.tick( 50.4 ) && m.lit;
        bool went = m.tick( 50.6 ) && !m.lit && !m.tick( 50.7 );
        m.flash( );  // (the push: it shows again where it stands)
        bool again = m.tick( 60.0 ) && m.lit && m.at == 5;
        m.at = 0, m.turn( -1, 10 );
        bool round_ = m.at == 9;
        List l;
        for ( int k = 0; k < 20; k++ )
            l.rows.push_back( { 100 + k, "row " + std::to_string( k ), "" } );
        l.wheel( 1 );
        int first = l.take( l.under );  // the first row
        l.wheel( -1 );
        int title = l.take( l.under );  // one back: the title's row, the way back
        l.wheel( -1 );
        int more = l.take( l.under );   // back again: round to the last place, "v more", which pages
        bool paged = l.top > 0;
        l.under = -1, l.wheel( -1 );
        int last = l.under;
        snprintf( line, sizeof line, "the drum's mark: two on from 3 is 5, shown for half a second from the tick after (at 0.4 s, not at 0.6), shown again by the push, round from the first to the last; on a list the drum moves the mark a row: the first row (%d), back to the title's (the way back: %d), back again to \"v more\" (%d), which pages", first, title, more );
        check( came && still && went && again && round_ && first == 100 && title == BACK && more == MORE && paged && last == l.fit( ), line );
    }
    {  // a text too long for its place
        std::string whole = Picture::shortened( "Diodes", 131 ), shelf = Picture::shortened( "Transformers (Other Passive Circuits)", 131 ), cut = Picture::shortened( "A name that has no brackets and is far too long", 131 ), both = Picture::shortened( "A very long name indeed, with brackets (and these too)", 99 );
        snprintf( line, sizeof line, "a text too long for its place loses the words in brackets at its end first, then is cut and ends in two dots: \"%s\", \"%s\" (%d dots across of 131), \"%s\" (%d of 99); one that fits is left alone", shelf.c_str( ), cut.c_str( ), Picture::wide( cut ), both.c_str( ), Picture::wide( both ) );
        check( p.fitted( 0, 0, "Transformers (Other Passive Circuits)", 0xFFFFFF, 124 ) == 2 && p.fitted( 0, 0, "Differential Amplifiers (Transistors)", 0xFFFFFF, 124 ) == 1 && whole == "Diodes" && shelf == "Transformers" && cut.size( ) == 32 && cut.substr( 30 ) == ".." && Picture::wide( cut ) <= 131 && both.substr( both.size( ) - 2 ) == ".." && both.find( '(' ) == std::string::npos && Picture::wide( both ) <= 99, line );
    }
    printf( failed ? "\n%d FAILED\n" : "\nkit: all of it passed.\n", failed );
    return failed != 0;
}
