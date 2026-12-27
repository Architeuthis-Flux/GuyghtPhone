// Circuit: a circuit simulator on the whole 135 x 160 screen, after Paul Falstad's, reading and writing his
// files (desk/README.md: the apps). circuit.h is the circuit and the sum that is solved, parts.h the parts,
// screen.h the app and all it shows; this is its window (../kitx.h).
//
//   circuit [FILE]     the app on $DISPLAY, with the circuit it was left with, or FILE (his text format)
//   circuit --time     the same, and a line a second to stderr: ticks, ms a tick, pictures, ms a picture, light
//
// Its circuits are kept in $CIRCUIT_FOLDER (as it comes: ~/Circuits); the examples are the folder `examples`
// beside the program (or $CIRCUIT_EXAMPLES): a folder a kind, a file a circuit, in his format, so one of his
// own dropped there is in the list.
#include <limits.h>
#include <stdlib.h>

#include "../kitx.h"
#include "screen.h"

int main( int argc, char** argv ) {
    bool timing = false;
    std::string file;
    for ( int n = 1; n < argc; n++ )
        if ( !strcmp( argv[ n ], "--time" ) )
            timing = true;
        else
            file = argv[ n ];
    const char* home = getenv( "HOME" );
    std::string folder = getenv( "CIRCUIT_FOLDER" ) ? getenv( "CIRCUIT_FOLDER" ) : std::string( home ? home : "." ) + "/Circuits";
    char real[ PATH_MAX ];
    std::string self = realpath( argv[ 0 ], real ) ? real : argv[ 0 ];
    std::string examples = getenv( "CIRCUIT_EXAMPLES" ) ? getenv( "CIRCUIT_EXAMPLES" ) : self.substr( 0, self.rfind( '/' ) == std::string::npos ? 0 : self.rfind( '/' ) ) + "/examples";
    static cir::Circuit app( folder, examples );
    std::string text;
    if ( !file.empty( ) ) {
        if ( !cir::readFile( file, text ) )
            return fprintf( stderr, "circuit: cannot read %s\n", file.c_str( ) ), 1;
        app.load( text );
    }
    return kit::run( app, "Circuit", "circuit", timing );
}
