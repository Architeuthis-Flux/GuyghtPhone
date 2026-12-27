// Semi: the examples. His web version offers twenty-four, as files; those cannot be had here, so these are
// scenarios of the same names built by code for a world of 128, each small enough to come to its steady state
// in some thousands of steps (a carrier crosses twenty cells in about three thousand). check_semi.cpp runs
// every one and holds each to what its name promises; one that could not be made to do that is not in LIST.
// Not here: Thermoelectric Cooler (there is no heat in this program), nMOS Ring Oscillator and DRAM Cell
// (several transistors do not fit 104 cells across at these depletion widths).
//
// What they are built on, all his: a low-W metal on N and a high-W metal on P is a contact that conducts both
// ways (a plain metal on doped silicon is a Schottky barrier); a source gives 0.05 V a cell of its length at
// full strength, so sources are 12 to 32 cells long; leads are "conductive metal", whose 6e4 S/m still drops a
// tenth of a volt along a loop at these currents.
#pragma once
#include <ctype.h>

#include <initializer_list>

#include "semi.h"

namespace semi {

const double RIGHT = 0, DOWN = PI / 2, LEFT = PI, UP = -PI / 2;
inline Material source( double setting, double way ) { return made( EMF, MAX_EMF * setting / 50, way ); }
// A straight run `t` cells thick from (x0, y0) to (x1, y1), which are its top left cells; a path of such runs through corners x, y, x, y ...
inline void run( World& w, int x0, int y0, int x1, int y1, int t, const Material& m ) { w.box( std::min( x0, x1 ), std::min( y0, y1 ), std::max( x0, x1 ) + t - 1, std::max( y0, y1 ) + t - 1, m ); }
inline void path( World& w, std::initializer_list<int> p, int t, const Material& m ) {
    const int* q = p.begin( );
    for ( size_t k = 0; k + 3 < p.size( ); k += 2 )
        run( w, q[ k ], q[ k + 1 ], q[ k + 2 ], q[ k + 3 ], t, m );
}
// A P+N+ diode of 24 by 6 with its two contacts, at (x, y) top left: the current it lets through flows to the right (way 0), or up (way 3).
inline void diode( World& w, int x, int y, int way ) {
    const int part[ 5 ] = { 0, 3, 12, 21, 24 };
    const int what[ 4 ] = { METAL_HIGH_W, SEMI_HEAVY_P_TYPE, SEMI_HEAVY_N_TYPE, METAL_LOW_W };
    for ( int k = 0; k < 4; k++ )
        if ( way == 0 )
            w.box( x + part[ k ], y, x + part[ k + 1 ] - 1, y + 5, made( what[ k ] ) );
        else
            w.box( x, y + 23 - part[ k + 1 ] + 1, x + 5, y + 23 - part[ k ], made( what[ k ] ) );
}

struct Example {
    const char* name;
    const char* text;
    void ( *build )( World& );
    int rest;          // steps it first takes to come to rest, sources off (World::rest): silicon needs them, metal does not
    int knob[ 2 ][ 2 ];  // a cell of its first source, and of its second (what the check turns)
};

inline void exCircuit( World& w ) {
    const Material M = made( METAL );
    path( w, { 30, 34, 96, 34, 96, 92, 30, 92, 30, 34 }, 3, M );
    run( w, 30, 54, 30, 73, 3, source( 25, UP ) );
    run( w, 58, 34, 66, 34, 3, made( SWITCH ) );
    run( w, 96, 50, 96, 78, 3, made( METAL_LOW_C ) );
    w.clamps.push_back( { 64, 97, 64, 89, 0 } );
    w.probes.push_back( { 97, 44, 0 } ), w.probes.push_back( { 97, 84, 0 } );
    w.grounded = true, w.ground = { 31, 84, 0 };
    w.view = S_CURRENT, w.viewVec = V_NONE;
}
inline void exResistor( World& w ) {
    const Material M = made( METAL_HIGH_C );
    path( w, { 30, 34, 96, 34, 96, 92, 30, 92, 30, 34 }, 3, M );
    run( w, 30, 54, 30, 73, 3, source( 25, UP ) );
    run( w, 40, 92, 88, 92, 3, made( METAL_LOW_C ) );
    w.probes.push_back( { 92, 93, 0 } ), w.probes.push_back( { 64, 93, 0 } );
    w.grounded = true, w.ground = { 36, 93, 0 };
    w.clamps.push_back( { 64, 31, 64, 39, 0 } );
    w.view = S_POTENTIAL;
}
inline void exRC( World& w ) {
    const Material M = made( METAL_HIGH_C );
    path( w, { 40, 36, 86, 36, 86, 88, 40, 88, 40, 36 }, 4, M );
    run( w, 40, 52, 40, 71, 4, source( 25, UP ) );
    run( w, 58, 36, 65, 36, 4, made( METAL_LOW_C ) );
    w.box( 80, 56, 95, 68, Material( ) );
    w.box( 82, 56, 93, 58, M ), w.box( 82, 59, 93, 62, made( DIELECTRIC ) ), w.box( 82, 63, 93, 65, M );
    run( w, 86, 66, 86, 68, 4, M );
    w.probes.push_back( { 88, 57, 0 } );
    w.grounded = true, w.ground = { 88, 64, 0 };
    w.clamps.push_back( { 64, 95, 64, 85, 0 } );
    w.view = S_E, w.viewVec = V_NONE;
}
inline void exDipole( World& w ) {
    w.box( 44, 58, 53, 67, made( POS_CHARGE ) ), w.box( 74, 58, 83, 67, made( NEG_CHARGE ) );
    w.probes.push_back( { 40, 62, 0 } ), w.probes.push_back( { 87, 62, 0 } );
    w.view = S_POTENTIAL, w.viewVec = V_E;
}
inline void exOhm( World& w ) {
    path( w, { 34, 38, 90, 38, 90, 86, 34, 86, 34, 38 }, 5, made( METAL_LOW_C ) );
    run( w, 34, 52, 34, 71, 5, source( 10, UP ) );
    w.clamps.push_back( { 64, 35, 64, 46, 0 } );
    w.probes.push_back( { 36, 46, 0 } );
    w.grounded = true, w.ground = { 36, 78, 0 };
    w.view = S_CURRENT;
}
inline void exLC( World& w ) {
    path( w, { 30, 30, 88, 30, 88, 88, 30, 88, 30, 30 }, 10, made( METAL_HIGH_C ) );
    run( w, 30, 56, 30, 71, 10, source( 20, UP ) );
    w.box( 88, 63, 97, 64, Material( ) );
    w.clamps.push_back( { 64, 27, 64, 43, 0 } );
    w.probes.push_back( { 93, 60, 0 } );
    w.grounded = true, w.ground = { 93, 67, 0 };
    w.view = S_H, w.viewVec = V_CURRENT;
}
inline void exMaze( World& w ) {
    const Material M = made( METAL );
    path( w, { 24, 28, 98, 28, 98, 96, 24, 96, 24, 28 }, 3, M );
    run( w, 24, 52, 24, 71, 3, source( 30, UP ) );
    run( w, 44, 28, 44, 70, 3, M ), run( w, 44, 70, 34, 70, 3, M ), run( w, 34, 70, 34, 48, 3, M );  // a way that ends
    run( w, 60, 96, 60, 50, 3, M ), run( w, 60, 50, 70, 50, 3, M );                                  // another, from below
    run( w, 80, 28, 80, 96, 3, M );                                                                  // and one that goes through
    run( w, 80, 60, 90, 60, 3, M );
    w.clamps.push_back( { 77, 76, 86, 76, 0 } ), w.clamps.push_back( { 41, 50, 50, 50, 0 } );
    w.view = S_CURRENT;
}
inline void exGalvani( World& w ) {
    path( w, { 34, 40, 88, 40, 88, 82, 34, 82, 34, 40 }, 6, made( METAL ) );
    run( w, 34, 46, 34, 81, 6, made( METAL_HIGH_W ) ), run( w, 88, 46, 88, 81, 6, made( METAL_LOW_W ) );
    w.probes.push_back( { 36, 64, 0 } ), w.probes.push_back( { 90, 64, 0 } );
    w.grounded = true, w.ground = { 64, 42, 0 };
    w.clamps.push_back( { 64, 37, 64, 49, 0 } );
    w.view = S_POTENTIAL;
}
inline void exBridge( World& w ) {
    const Material M = made( METAL_HIGH_C );
    path( w, { 34, 34, 86, 34, 86, 86, 34, 86, 34, 34 }, 6, M );
    diode( w, 51, 34, 0 ), diode( w, 86, 51, 3 ), diode( w, 51, 86, 0 ), diode( w, 34, 51, 3 );
    path( w, { 82, 42, 60, 42, 60, 80, 40, 80 }, 4, M );  // the load, corner to corner inside
    run( w, 60, 54, 60, 72, 4, made( METAL_LOW_C ) );
    path( w, { 34, 30, 34, 20, 100, 20, 100, 88, 92, 88 }, 4, M );  // the source, round the outside
    run( w, 50, 20, 81, 20, 4, source( 40, RIGHT ) );
    w.clamps.push_back( { 67, 50, 57, 50, 0 } );
    w.view = S_CURRENT;
}
inline void exShield( World& w ) {
    w.box( 34, 59, 43, 68, made( POS_CHARGE ) );
    path( w, { 70, 49, 97, 49, 97, 76, 70, 76, 70, 49 }, 3, made( METAL ) );
    w.probes.push_back( { 84, 63, 0 } ), w.probes.push_back( { 56, 63, 0 } );
    w.view = S_E, w.viewVec = V_E;
}
inline void exInductor( World& w ) {
    path( w, { 48, 48, 76, 48, 76, 76, 48, 76, 48, 48 }, 4, made( METAL ) );
    run( w, 48, 58, 48, 69, 4, source( 20, UP ) );
    w.box( 54, 54, 73, 73, made( FERROMAGNET ) );
    w.clamps.push_back( { 64, 45, 64, 55, 0 } );
    w.view = S_B, w.viewVec = V_CURRENT;
}
inline void exTransformer( World& w ) {
    path( w, { 43, 43, 81, 43, 81, 81, 43, 81, 43, 43 }, 4, made( METAL ) );  // the primary, outside
    run( w, 43, 58, 43, 69, 4, source( 25, UP ) );
    run( w, 60, 43, 67, 43, 4, made( SWITCH ) );
    path( w, { 49, 49, 76, 49, 76, 76, 49, 76, 49, 49 }, 3, made( METAL ) );  // the secondary, inside it
    run( w, 76, 58, 76, 69, 3, made( METAL_LOW_C ) );
    w.box( 54, 54, 73, 73, made( FERROMAGNET ) );
    w.clamps.push_back( { 56, 41, 56, 48, 0 } ), w.clamps.push_back( { 70, 48, 70, 53, 0 } );
    w.view = S_B, w.viewVec = V_CURRENT;
}
// A diode in the foot of a loop, its N at the left: the source in the left side pushes up, which is forward. `a`, `b`: the two sides' materials; `ca`, `cb` their contacts.
inline void diodeLoop( World& w, int a, int b, int ca, int cb, double setting ) {
    const Material M = made( METAL_HIGH_C );
    path( w, { 30, 36, 94, 36, 94, 88, 30, 88, 30, 36 }, 4, M );
    run( w, 30, 52, 30, 71, 4, source( setting, UP ) );
    w.box( 40, 84, 87, 95, Material( ) );
    w.box( 40, 84, 43, 95, made( ca ) ), w.box( 44, 84, 63, 95, made( a ) ), w.box( 64, 84, 83, 95, made( b ) ), w.box( 84, 84, 87, 95, made( cb ) );
    w.clamps.push_back( { 64, 33, 64, 43, 0 } );
    w.probes.push_back( { 80, 90, 0 } );
    w.grounded = true, w.ground = { 49, 90, 0 };
}
inline void exDiode( World& w ) {
    diodeLoop( w, SEMI_N_TYPE, SEMI_P_TYPE, METAL_LOW_W, METAL_HIGH_W, 20 );
    w.view = S_COMBINED, w.viewVec = V_CURRENT;
}
inline void exSchottky( World& w ) {
    diodeLoop( w, SEMI_LIGHT_N_TYPE, SEMI_LIGHT_N_TYPE, METAL_LOW_W, METAL_HIGH_W, 20 );
    w.view = S_ELECTRONS, w.viewVec = V_CURRENT;
}
inline void exLED( World& w ) {
    diodeLoop( w, SEMI_N_TYPE, SEMI_P_TYPE, METAL_LOW_W, METAL_HIGH_W, 25 );
    w.view = S_LIGHT, w.viewVec = V_NONE;
}
// A transistor of three layers across, the base's lead from above, the emitter at the left: npn, or pnp with every doping and source turned round.
inline void bjt( World& w, bool npn ) {
    const Material M = made( METAL_HIGH_C );
    const int E = npn ? SEMI_HEAVY_N_TYPE : SEMI_HEAVY_P_TYPE, B = npn ? SEMI_P_TYPE : SEMI_N_TYPE, C = npn ? SEMI_N_TYPE : SEMI_P_TYPE;
    const int forE = npn ? METAL_LOW_W : METAL_HIGH_W, forB = npn ? METAL_HIGH_W : METAL_LOW_W;
    const double sign = npn ? 1 : -1;
    w.box( 34, 60, 47, 75, made( E ) ), w.box( 48, 60, 69, 75, made( B ) ), w.box( 70, 60, 89, 75, made( C ) );
    w.box( 62, 42, 69, 59, made( npn ? SEMI_HEAVY_P_TYPE : SEMI_HEAVY_N_TYPE ) );  // the base's neck: narrow, heavy, and at the collector's side, so few of the carriers crossing the base stray up it to the contact (a third did, up a plain one)
    w.box( 31, 60, 33, 75, made( forE ) ), w.box( 90, 60, 92, 75, made( forE ) ), w.box( 62, 39, 69, 41, made( forB ) );
    path( w, { 64, 35, 64, 22, 24, 22, 24, 94, 97, 94, 97, 66, 93, 66 }, 4, M );  // from the base up, round the left, under, and up to the collector
    run( w, 24, 66, 27, 66, 4, M );                                              // the emitter joins at the left
    run( w, 64, 24, 64, 31, 4, source( 35 * sign, DOWN ) );
    run( w, 97, 74, 97, 87, 4, source( 30 * sign, UP ) );
    w.clamps.push_back( npn ? Clamp{ 95, 73, 95, 63, 0 } : Clamp{ 95, 63, 95, 73, 0 } );
    w.clamps.push_back( npn ? Clamp{ 71, 37, 61, 37, 0 } : Clamp{ 61, 37, 71, 37, 0 } );
    w.view = S_COMBINED, w.viewVec = V_CURRENT;
}
inline void exNPN( World& w ) { bjt( w, true ); }
inline void exPNP( World& w ) { bjt( w, false ); }
// An n-channel MOSFET: P body, N+ source and drain, the gate over a dielectric. channel: 0 none (enhancement), else a thin N+ layer under the gate (depletion).
inline void mosfet( World& w, bool channel, double gate ) {
    const Material M = made( METAL_HIGH_C );
    w.box( 34, 58, 93, 83, made( SEMI_P_TYPE ) );
    w.box( 34, 58, 47, 67, made( SEMI_HEAVY_N_TYPE ) ), w.box( 80, 58, 93, 67, made( SEMI_HEAVY_N_TYPE ) );
    if ( channel )
        w.box( 48, 58, 79, 62, made( SEMI_HEAVY_N_TYPE ) );
    w.box( 46, 55, 81, 57, made( DIELECTRIC ) ), w.box( 46, 51, 81, 54, channel ? made( METAL_LOW_W ) : M );  // (a low-W gate leaves the built-in channel full at 0 V)
    w.box( 34, 55, 43, 57, made( METAL_LOW_W ) ), w.box( 84, 55, 93, 57, made( METAL_LOW_W ) ), w.box( 34, 84, 93, 86, made( METAL_HIGH_W ) );
    path( w, { 62, 47, 62, 30, 20, 30, 20, 98, 104, 98, 104, 51, 84, 51 }, 4, M );  // from the gate up, down the left (the source's side), under, and up to the drain
    run( w, 20, 51, 40, 51, 4, M ), run( w, 20, 84, 33, 84, 3, M );                 // the source and the body join the left side
    run( w, 62, 34, 62, 45, 4, source( gate, DOWN ) );
    run( w, 104, 66, 104, 81, 4, source( 20, UP ) );
    w.clamps.push_back( { 98, 58, 98, 48, 0 } );
    w.probes.push_back( { 64, 52, 0 } ), w.probes.push_back( { 90, 62, 0 } );
    w.grounded = true, w.ground = { 38, 62, 0 };
    w.view = S_ELECTRONS, w.viewVec = V_NONE;
}
inline void exMosEnh( World& w ) { mosfet( w, false, 45 ); }
inline void exMosDep( World& w ) { mosfet( w, true, 0 ); }
inline void exJFET( World& w ) {
    const Material M = made( METAL_HIGH_C );
    w.box( 40, 60, 87, 73, made( SEMI_N_TYPE ) );
    w.box( 52, 52, 75, 59, made( SEMI_HEAVY_P_TYPE ) ), w.box( 54, 49, 73, 51, made( METAL_HIGH_W ) );
    w.box( 37, 60, 39, 73, made( METAL_LOW_W ) ), w.box( 88, 60, 90, 73, made( METAL_LOW_W ) );
    path( w, { 62, 45, 62, 28, 20, 28, 20, 94, 104, 94, 104, 65, 91, 65 }, 4, M );
    run( w, 20, 65, 36, 65, 4, M );
    run( w, 62, 32, 62, 43, 4, source( 0, DOWN ) );
    run( w, 104, 72, 104, 87, 4, source( 15, UP ) );
    w.clamps.push_back( { 97, 72, 97, 62, 0 } );
    w.probes.push_back( { 64, 50, 0 } );
    w.grounded = true, w.ground = { 38, 66, 0 };
    w.view = S_ELECTRONS, w.viewVec = V_NONE;
}
inline void exJunctions( World& w ) {
    const int P[ 3 ] = { SEMI_HEAVY_P_TYPE, SEMI_P_TYPE, SEMI_LIGHT_P_TYPE }, N[ 3 ] = { SEMI_HEAVY_N_TYPE, SEMI_N_TYPE, SEMI_LIGHT_N_TYPE };
    for ( int k = 0; k < 3; k++ ) {  // heavy, as it comes, light: each closed on itself by a wire, so it comes to rest soon
        int y = 24 + k * 30;
        path( w, { 23, y + 12, 23, y, 102, y, 102, y + 12 }, 3, made( METAL_HIGH_C ) );
        w.box( 23, y + 10, 29, y + 19, made( METAL_LOW_W ) ), w.box( 30, y + 10, 63, y + 19, made( N[ k ] ) ), w.box( 64, y + 10, 97, y + 19, made( P[ k ] ) ), w.box( 98, y + 10, 104, y + 19, made( METAL_HIGH_W ) );
        w.probes.push_back( { 40, y + 15, 0 } ), w.probes.push_back( { 87, y + 15, 0 } );  // (contacts seven cells thick: thinner, the smoothing of junctions leaves no cell with the metal's whole work function)
    }
    w.view = S_CHARGE, w.viewVec = V_E;
}

const Example LIST[] = {
    { "Circuit", "A source, a switch and a resistor. Tap the switch with the hand: the current stops.", exCircuit, 0, { { 31, 60 }, { 0, 0 } } },
    { "Resistor", "The potential falls evenly along a resistive metal.", exResistor, 0, { { 31, 60 }, { 0, 0 } } },
    { "RC Circuit", "A capacitor charges through a resistor: the current dies away as the field between the plates grows.", exRC, 0, { { 41, 60 }, { 0, 0 } } },
    { "Electric Dipole", "Two static charges, and the field from one to the other.", exDipole, 0, { { 0, 0 }, { 0, 0 } } },
    { "Ohm's Law", "The current is in proportion to the source. Tap the source with the hand and turn it.", exOhm, 0, { { 36, 60 }, { 0, 0 } } },
    { "LC Circuit", "A ring with a gap is a coil and a capacitor: switched on, the current rings before it settles.", exLC, 0, { { 34, 60 }, { 0, 0 } } },
    { "Maze", "The current takes every way that goes through, and none that ends.", exMaze, 0, { { 25, 60 }, { 0, 0 } } },
    { "Galvani Potential", "Two metals of different work function stand 0.6 V apart where they touch, and no current flows.", exGalvani, 0, { { 0, 0 }, { 0, 0 } } },
    { "Bridge Rectifier", "Four diodes: the load's current runs the same way whichever way the source pushes. Turn the source negative.", exBridge, 1500, { { 60, 21 }, { 0, 0 } } },
    { "Electrostatic Shielding", "No field gets inside a metal box.", exShield, 0, { { 0, 0 }, { 0, 0 } } },
    { "Inductor", "An iron core makes the current slow to rise.", exInductor, 0, { { 49, 60 }, { 0, 0 } } },
    { "Transformer", "A rising current in the outer ring drives one the other way in the inner ring, for a while.", exTransformer, 0, { { 44, 60 }, { 0, 0 } } },
    { "PN Junction Diode", "Forward it conducts; turn the source negative and it does not.", exDiode, 1500, { { 31, 60 }, { 0, 0 } } },
    { "BJT (NPN)", "A small current into the base lets a larger one through from collector to emitter.", exNPN, 1500, { { 98, 80 }, { 65, 28 } } },
    { "BJT (PNP)", "The NPN turned round: every doping and both sources the other way.", exPNP, 1500, { { 98, 80 }, { 65, 28 } } },
    { "N-MOSFET (Enh.)", "The gate's voltage draws electrons under the oxide: a channel from source to drain. Turn the gate's source down to close it.", exMosEnh, 2000, { { 105, 70 }, { 63, 40 } } },
    { "N-MOSFET (Dep.)", "A channel is built in. A negative gate empties it.", exMosDep, 2000, { { 105, 70 }, { 63, 40 } } },
    { "N-JFET", "A negative gate widens the junction's empty layer until the channel is pinched off.", exJFET, 2000, { { 105, 80 }, { 63, 36 } } },
    { "Schottky Diode", "A high-W metal on N-type silicon conducts one way only.", exSchottky, 1500, { { 31, 60 }, { 0, 0 } } },
    { "Light-Emitting Diode", "Forward, electrons and holes meet at the junction and give up the gap's energy as light.", exLED, 1500, { { 31, 60 }, { 0, 0 } } },
    { "PN Junctions", "Heavy, plain and light doping: the lighter, the wider the empty layer and the lower the built-in voltage.", exJunctions, 2500, { { 0, 0 }, { 0, 0 } } },
};
const int EXAMPLES = int( sizeof LIST / sizeof LIST[ 0 ] );

// An example built in a world of 128: emptied, built, settled, and its coming to rest begun.
inline void buildExample( World& w, int which ) {
    w.absorbing = true, w.simspeed = 20, w.perFrame = 25, w.vecMode = 0, w.paused = false, w.view = S_NONE, w.viewVec = V_NONE;
    w.size( 128 );
    LIST[ which ].build( w );
    w.bright = SCALAR[ w.view ].bright, w.brightVec = VECTOR[ w.viewVec ].bright;  // (the brightness that suits the view it chose)
    w.description = LIST[ which ].text;
    w.settle( );
    w.rest( LIST[ which ].rest );
}

// THE EXAMPLES AS FILES. Bringing silicon to rest is thousands of steps, minutes on the board; so each example is also shipped as a file of
// its world already at rest, sources about to come on, made on a faster machine by the same builders (`make examples`: check_semi --examples).
// "PN Junction Diode" is examples/pn-junction-diode.semisim: one of his version 1 files like any other.
inline std::string exampleFile( int which ) {
    std::string s;
    for ( const char* p = LIST[ which ].name; *p; p++ )
        if ( isalnum( (unsigned char)*p ) )
            s += char( tolower( *p ) );
        else if ( !s.empty( ) && s.back( ) != '-' )
            s += '-';
    while ( !s.empty( ) && s.back( ) == '-' )
        s.pop_back( );
    return s + ".semisim";
}
// An example from its file in `folder`, at rest with nothing left to run. -> false: no folder, no file, or not a world of 128 (then: buildExample, and its rest runs here)
inline bool shippedExample( World& w, int which, const std::string& folder ) {
    World got( 2 );
    if ( folder.empty( ) || !load( folder + "/" + exampleFile( which ), got, true ) || got.N != 128 )
        return false;
    w = std::move( got );
    w.resting = 0, w.time = 0, w.steps = 0, w.paused = false;
    return true;
}

}  // namespace semi
