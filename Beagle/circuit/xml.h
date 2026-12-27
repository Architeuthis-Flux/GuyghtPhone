// Circuit: his NEWER file format, read. The page that is up at falstad.com (found out on 2026-12-25 by asking it:
// its own `CircuitJS1.exportCircuit()`) no longer writes the lines of words that circuit.h reads and writes; it
// writes XML: `<cir f ts ic cb pb vr mts>` and in it an element a part, `<r x="176 80 384 80" f="0" r="10"/>`,
// what is as it comes left out. It still READS the lines of words, so what this program saves opens there; this
// file is for the other way: what his page exports, opened here.
//
// It is turned into the lines of words and read as those (legacy()). The names of the elements and of their
// values are HIS, taken from two exports of his page: a sheet of every kind of part this program has, as it
// comes, and one with every value changed (check_circuit.cpp has both and reads them back). A kind of part that
// is not in the table is kept as a part that is not known: shown, told by its element's name, and written back
// as a line his reader passes over (a `?` line), since the lines of words have no word for it that is known here.
#pragma once
#include "circuit.h"

namespace cir {

struct XmlTag {
    std::string name;
    std::map<std::string, std::string> at;
    bool closing = false, empty = false;  // </name>; <name ... />
    std::string get( const std::string& key, const std::string& none ) const {
        auto it = at.find( key );
        return it == at.end( ) || it->second.empty( ) ? none : it->second;
    }
};
inline std::string xmlText( const std::string& s ) {  // &amp; and the like, as the letters they stand for
    std::string out;
    for ( size_t i = 0; i < s.size( ); i++ ) {
        size_t end = s[ i ] == '&' ? s.find( ';', i ) : std::string::npos;
        if ( end == std::string::npos || end - i > 8 ) {
            out += s[ i ];
            continue;
        }
        std::string name = s.substr( i + 1, end - i - 1 );
        if ( name == "amp" )
            out += '&';
        else if ( name == "lt" )
            out += '<';
        else if ( name == "gt" )
            out += '>';
        else if ( name == "quot" )
            out += '"';
        else if ( name == "apos" )
            out += '\'';
        else if ( name.size( ) > 1 && name[ 0 ] == '#' ) {
            long code = name[ 1 ] == 'x' ? strtol( name.c_str( ) + 2, nullptr, 16 ) : strtol( name.c_str( ) + 1, nullptr, 10 );
            out += code == 10 ? '\n' : code >= 32 && code < 127 ? char( code ) : '?';
        } else {
            out += s.substr( i, end - i + 1 );
        }
        i = end;
    }
    return out;
}
// The tags of a text, one after another (what stands between them is passed over: his files have none).
inline std::vector<XmlTag> xmlTags( const std::string& s ) {
    std::vector<XmlTag> tags;
    size_t i = 0;
    while ( ( i = s.find( '<', i ) ) != std::string::npos ) {
        size_t end = s.find( '>', i );
        if ( end == std::string::npos )
            break;
        std::string body = s.substr( i + 1, end - i - 1 );
        i = end + 1;
        if ( body.empty( ) || body[ 0 ] == '?' || body[ 0 ] == '!' )
            continue;
        XmlTag t;
        size_t k = 0;
        if ( body[ 0 ] == '/' )
            t.closing = true, k = 1;
        if ( body.back( ) == '/' )
            t.empty = true, body.pop_back( );
        while ( k < body.size( ) && body[ k ] != ' ' && body[ k ] != '\t' && body[ k ] != '\n' )
            t.name += body[ k++ ];
        while ( k < body.size( ) ) {  // name="value", again and again
            while ( k < body.size( ) && ( body[ k ] == ' ' || body[ k ] == '\t' || body[ k ] == '\n' || body[ k ] == '\r' ) )
                k++;
            size_t eq = body.find( '=', k );
            if ( eq == std::string::npos || eq + 1 >= body.size( ) )
                break;
            char quote = body[ eq + 1 ];
            size_t close = quote == '"' || quote == '\'' ? body.find( quote, eq + 2 ) : std::string::npos;
            if ( close == std::string::npos )
                break;
            t.at[ body.substr( k, eq - k ) ] = xmlText( body.substr( eq + 2, close - eq - 2 ) );
            k = close + 1;
        }
        tags.push_back( t );
    }
    return tags;
}

// An element's name -> the file's word for that part, a flag it always has, and its values in the order the
// lines of words have them: "name|what it is when left out"; %b: true or false; %w: words (a text, as plain
// words); %e: a name (escaped); =: always this.
struct XmlKind {
    const char *tag, *type;
    int flag;
    const char* values;
};
#define CIR_WAVE "wf|0 fr|40 maxv|5 bias|0 phaseShift|0 dutyCycle|0.5"
#define CIR_GATE "in|2 o|0 hi|5"
const XmlKind XML_KINDS[] = {
    { "w", "w", 0, "" },
    { "r", "r", 0, "r|1000" },
    { "c", "c", 0, "c|0.00001 vd|0 iv|0.001 sr|0" },
    { "l", "l", 0, "l|1 i|0 ic|0" },
    { "g", "g", 0, "" },
    { "v", "v", 0, CIR_WAVE },
    { "R", "R", 0, CIR_WAVE },
    { "A", "A", 0, "" },
    { "VarRail", "172", 0, CIR_WAVE " %w:st|Voltage" },
    { "i", "i", 0, "cu|0.01" },
    { "s", "s", 0, "p|0 %b:mm" },
    { "S", "S", 0, "p|0 %b:mm li|0 th|2" },
    { "pt", "174", 0, "ma|1000 po|0.5 %w:sl|Resistance" },
    { "d", "d", 2, "%e:mo|default" },
    { "z", "z", 2, "%e:mo|default-zener" },
    { "LED", "162", 2, "%e:mo|default-led cr|1 cg|0 cb|0 mbc|0.01" },
    { "t", "t", 0, "pn|1 vBC|0 vBE|0 be|100 %e:mo|default" },
    { "f", "f", 0, "%m" },
    { "j", "j", 0, "%m" },
    { "a", "a", 8, "ma|15 mi|-15 =1000000 =0 =0 ga|100000" },
    { "x", "x", -4, "si|24 %w:te|text" },
    { "O", "O", 0, "sc|0" },
    { "p", "p", 0, "me|0 sc|0 re|0" },
    { "L", "L", 0, "p|0 %b:mm hi|5 lo|0" },
    { "M", "M", 0, "th|2.5" },
    { "I", "I", 0, "sl|0.5 hi|5" },
    { "And", "150", 0, CIR_GATE },
    { "Nand", "151", 0, CIR_GATE },
    { "Or", "152", 0, CIR_GATE },
    { "Nor", "153", 0, CIR_GATE },
    { "Xor", "154", 0, CIR_GATE },
    { "Xnor", "431", 0, CIR_GATE },
    { "as", "159", 0, "ron|20 roff|10000000000 th|2.5" },
    { "as2", "160", 0, "ron|20 roff|10000000000 th|2.5" },
    { "DFlipFlop", "155", 0, "v1|0" },
    { "TFlipFlop", "193", 0, "v1|0" },
    { "JKFlipFlop", "156", 0, "v3|0" },
    { "Timer", "165", 0, "v5|0" },
    { "ctr", "164", 0, "%c" },
    { "Schmitt", "182", 0, "slr|0.5 lt|1.66 ut|3.33 lon|5 loff|0" },
    { "InvertingSchmitt", "183", 0, "slr|0.5 lt|1.66 ut|3.33 lon|5 loff|0" },
    { "sw", "170", 0, "mi|20 ma|4000 mv|5 sw|0.1" },
    { "AM", "200", 0, "cf|1000 sf|40 mv|5" },
    { "FM", "201", 0, "cf|800 sf|40 mv|5 dv|200" },
    { "Lamp", "181", 0, "te|300 np|100 nv|120 wa|0.4 co|0.4" },
    { "SparkGap", "187", 0, "on|1000 of|1000000000 br|1000 ho|0.001" },
    { "m", "m", 0, "ron|100 rof|16000 do|0 to|1e-8 mo|1e-10 =0" },
    { "Ammeter", "370", 0, "me|0 sc|0" },
    { "ln", "207", -4, "%w:te|label" },
    { "TestPoint", "368", 0, "me|0" },
    { "T", "T", 0, "in|4 ra|1 c0|0 c1|0 co|0.999" },
    { "b", "b", 0, "" },
    { "Line", "423", 0, "" },
};

// His XML as the lines of words. -> the text; `strange` gets the elements whose kind is not in the table, as
// "name x y x2 y2 flags" each (the caller makes parts that are not known of them).
inline std::string legacy( const std::string& xml, std::vector<std::string>& strange ) {
    std::vector<XmlTag> tags = xmlTags( xml );
    std::string head = "$ 1 0.000005 10.20027730826997 50 5 50 5e-11", models, parts, after;
    std::map<std::string, std::pair<std::string, std::string>> mosfets = { { "default", { "1.5", "0.02" } }, { "default-nodiode", { "1.5", "0.02" } }, { "default-body", { "1.5", "0.02" } },
                                                                             { "default-digital", { "1.5", "0.02" } }, { "default-jfet", { "-4", "0.00125" } } };
    // His scopes, sliders and hint name parts by their place among ALL the parts; the kinds not known here are not
    // among the parts this makes (they go to the end, as `strange`). So: each part's place there -> its place here,
    // or -1 for one that is not known; a scope or slider on such a one is dropped.
    std::vector<int> place;
    for ( const XmlTag& t : tags )
        if ( !t.closing && t.at.count( "x" ) ) {
            bool here = false;
            for ( const XmlKind& k : XML_KINDS )
                here = here || t.name == k.tag;
            int before = 0;
            for ( int p_ : place )
                before += p_ >= 0;
            place.push_back( here ? before : -1 );
        }
    auto placed = [ & ]( const std::string& v ) {
        int i = atoi( v.c_str( ) );
        return i >= 0 && i < int( place.size( ) ) ? place[ size_t( i ) ] : -1;
    };
    for ( size_t n = 0; n < tags.size( ); n++ ) {
        const XmlTag& t = tags[ n ];
        if ( t.closing )
            continue;
        if ( t.name == "cir" ) {
            head = "$ " + t.get( "f", "1" ) + " " + t.get( "ts", "0.000005" ) + " " + t.get( "ic", "10.20027730826997" ) + " " + t.get( "cb", "50" ) + " " + t.get( "vr", "5" ) + " " + t.get( "pb", "50" ) + " " + t.get( "mts", "5e-11" );
        } else if ( t.name == "dm" ) {  // a diode's model
            models += "34 " + escaped( t.get( "nm", "model" ) ) + " " + t.get( "f", "0" ) + " " + t.get( "is", "1.7143528192808883e-7" ) + " " + t.get( "rs", "0" ) + " " + t.get( "n", "2" ) + " " + t.get( "bv", "0" ) + " " + t.get( "fi", "0" ) + "\n";
        } else if ( t.name == "mm" && t.at.count( "nm" ) ) {  // a MOSFET's: its threshold and beta are what the lines of words keep
            mosfets[ t.get( "nm", "" ) ] = { t.get( "vt", "1.5" ), t.get( "be", "0.02" ) };
        } else if ( t.name == "o" ) {  // a scope, and its plots
            int bits = 0;
            std::string f = t.get( "f", "x3" ), plots, first = "0";
            bits = int( f[ 0 ] == 'x' ? strtol( f.c_str( ) + 1, nullptr, 16 ) : strtol( f.c_str( ), nullptr, 10 ) );
            int count = 0, on = placed( t.get( "en", "0" ) );
            for ( size_t k = n + 1; !t.empty && k < tags.size( ) && !( tags[ k ].closing && tags[ k ].name == "o" ); k++ )
                if ( tags[ k ].name == "p" && !tags[ k ].closing ) {
                    int its = tags[ k ].at.count( "e" ) ? placed( tags[ k ].get( "e", "0" ) ) : on;
                    if ( count == 0 )
                        first = tags[ k ].get( "v", "0" ), count++;
                    else if ( its >= 0 )
                        plots += " " + std::to_string( its ) + " " + tags[ k ].get( "v", "0" ), count++;
                    n = k;
                }
            if ( on >= 0 )
                after += "o " + std::to_string( on ) + " " + t.get( "sp", "64" ) + " " + first + " " + std::to_string( bits | 4096 ) + " 5 0.1 " + t.get( "p", "0" ) + " " + std::to_string( count ? count : 1 ) + plots + "\n";
        } else if ( t.name == "adj" ) {
            if ( placed( t.get( "e", "-1" ) ) >= 0 )
                after += "38 " + std::to_string( placed( t.get( "e", "-1" ) ) ) + " " + t.get( "ei", "0" ) + " " + t.get( "mn", "0" ) + " " + t.get( "mx", "1" ) + " " + wordsOut( t.get( "st", "slider" ) ) + "\n";
        } else if ( t.name == "h" ) {
            if ( placed( t.get( "i1", "0" ) ) >= 0 && placed( t.get( "i2", "0" ) ) >= 0 )
                after += "h " + t.get( "t", "-1" ) + " " + std::to_string( placed( t.get( "i1", "0" ) ) ) + " " + std::to_string( placed( t.get( "i2", "0" ) ) ) + "\n";
        } else if ( t.at.count( "x" ) ) {  // a part
            const XmlKind* kind = nullptr;
            for ( const XmlKind& k : XML_KINDS )
                if ( t.name == k.tag )
                    kind = &k;
            Words where( t.get( "x", "0 0 0 0" ) );
            std::string place;
            for ( int k = 0; k < 4; k++ )
                place += std::to_string( where.count( 0 ) ) + " ";
            int flags = atoi( t.get( "f", "0" ).c_str( ) );
            if ( !kind ) {
                strange.push_back( t.name + " " + place + std::to_string( flags ) );
                continue;
            }
            flags = kind->flag < 0 ? flags & ~-kind->flag : kind->flag == 2 ? ( flags | 2 ) & ~1 : flags | kind->flag;
            std::string line = std::string( kind->type ) + " " + place + std::to_string( flags );
            Words values( kind->values );
            while ( values.more( ) ) {
                std::string v = values.word( ), def;
                size_t bar = v.find( '|' );
                if ( bar != std::string::npos )
                    def = v.substr( bar + 1 ), v = v.substr( 0, bar );
                if ( v[ 0 ] == '=' )
                    line += " " + v.substr( 1 );
                else if ( v == "%m" )  // a MOSFET or JFET: by its model's name
                    line += " " + mosfets[ t.get( "mo", t.name == "j" ? "default-jfet" : "default" ) ].first + " " + mosfets[ t.get( "mo", t.name == "j" ? "default-jfet" : "default" ) ].second;
                else if ( v == "%c" ) {  // a counter: its bits, each bit's pin (the third pin on), which way its reset goes
                    int bits = atoi( t.get( "bi", "4" ).c_str( ) );
                    bits = bits < 1 ? 1 : bits > 16 ? 16 : bits;
                    line += " " + std::to_string( bits );
                    for ( int b = 0; b < bits; b++ )
                        line += " " + t.get( "v" + std::to_string( b + 2 ), "0" );
                    line += " " + t.get( "in", "true" );
                } else if ( v.compare( 0, 3, "%b:" ) == 0 )
                    line += t.get( v.substr( 3 ), "false" ) == "true" ? " true" : " false";
                else if ( v.compare( 0, 3, "%w:" ) == 0 )
                    line += " " + wordsOut( t.get( v.substr( 3 ), def ) );
                else if ( v.compare( 0, 3, "%e:" ) == 0 )
                    line += " " + escaped( t.get( v.substr( 3 ), def ) );
                else
                    line += " " + t.get( v, def );
            }
            parts += line + "\n";
        }
    }
    return head + "\n" + models + parts + after;
}
inline bool isXml( const std::string& file ) {
    size_t i = file.find_first_not_of( " \t\r\n" );
    return i != std::string::npos && file[ i ] == '<';
}

}  // namespace cir
