// The Settings menu's whole table, as Testolomew's own settingsMenuBuild makes it, one item a line: for the desktop's
// Settings app (desk/settings.py reads desk/testolomew.menu), so that its pages, ranges, steps, units, choices and
// help texts ARE Testolomew's and none is copied by hand. `make menu` writes the file.
//   page <tab> label <tab> kind <tab> min <tab> max <tab> step <tab> unit <tab> names, comma-separated <tab> help
// kind: submenu, action (names "confirm" if it asks first), number-action, toggle (names: its on and off words),
// number, choice (names: its values in order), info. A tab or a line end inside a text is written as a space.
#include <stdio.h>
#include <string>

#include "Menu.h"
#include "SettingsMenu.h"

static std::string plain( const char* text ) {
    std::string s = text ? text : "";
    for ( char& c : s )
        if ( c == '\t' || c == '\n' || c == '\r' ) c = ' ';
    return s;
}

int main( ) {
    static Menu m;
    menuInit( &m );
    settingsMenuBuild( &m );
    for ( int i = 0; i < m.count; i++ ) {
        const MenuItem& it = m.items[ i ];
        const char* kind = it.kind == MENU_SUBMENU ? "submenu" : it.kind == MENU_ACTION ? ( it.takesArgument ? "number-action" : "action" ) : it.kind == MENU_TOGGLE ? "toggle" : it.kind == MENU_NUMBER ? "number" : it.kind == MENU_CHOICE ? "choice" : "info";
        std::string names;
        if ( it.kind == MENU_CHOICE )
            for ( int k = 0; k < it.choiceCount; k++ ) names += ( k ? "," : "" ) + plain( it.names[ k ] );
        else if ( it.kind == MENU_TOGGLE )
            names = plain( it.onText ? it.onText : "on" ) + "," + plain( it.offText ? it.offText : "off" );
        else if ( it.kind == MENU_ACTION && it.confirm )
            names = "confirm";
        printf( "%s\t%s\t%s\t%g\t%g\t%g\t%s\t%s\t%s\n", it.parent == MENU_ROOT ? "" : plain( m.items[ it.parent ].label ).c_str( ), plain( it.label ).c_str( ), kind, it.min, it.max, it.step,
                plain( it.unit ).c_str( ), names.c_str( ), plain( it.help ).c_str( ) );
    }
    return 0;
}
