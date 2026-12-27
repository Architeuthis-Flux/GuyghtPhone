// Sand: the world of the falling-sand toy, with no X and no files in it (sand.cpp is the app on the panel,
// screen.h what it shows, check_sand.cpp the check of all of this: `make check`).
//
// The screen is a grid of cells with a wall all round it, so nothing asks where the edge is. A cell holds one
// thing or nothing. Once a step every cell does what its kind does, and every rule is the cell and the cells
// beside it:
//
//   sand    falls (FALL cells a step through air), slides off to either side of what is under it, sinks
//           through water and oil. Each grain keeps the colour it was poured with: the piles are striped
//   water   falls, and where it cannot it runs along its level to the nearest place it can drop: it levels
//   rock    stays where it is put: what is built with
//   plant   stays. Where it touches water it drinks it and grows a cell, uphill by preference, and only where
//           the new cell would touch at most two of plant: it comes out as twigs, not as a lump. It burns
//   fire    drifts up and is gone in under a second. Plant and oil beside it catch; ice beside it melts; water
//           beside it puts it out, as steam. One in four ends as smoke
//   oil     a liquid lighter than water (it ends on top of it) and slower. It burns
//   lava    a heavy slow liquid. Plant and oil beside it catch, ice melts; at water it turns to rock and the
//           water to steam. Left alone it cools to rock, a cell at a time, in about a minute
//   ice     stays. Water that touches it freezes, slowly; fire and lava melt it back to water
//   steam   (only made) rises, and after three to five seconds is gone; one in four falls again as water
//   smoke   (only made) rises and is gone
//   wood    stays. It catches from fire, lava or an igniter (one look in four) and then glows where it is, an
//           ember, for about a second, lighting what burns beside it; as it goes out the wood beside it catches,
//           every time: a line of wood is a fuse, a second a cell. Water puts an ember out (wood again)
//   powder  gunpowder: falls as sand does. Fire, lava or an igniter sets it off: a flash, what is loose round it
//           thrown outward, rock, wood, ice, glass and plant beside it broken one time in eight; and so along it
//   acid    a liquid. It takes sand, rock, plant, ice, wood, gunpowder and wire, and is used up as it does;
//           glass holds it, and so does every machine but wire
//   glass   stays, and nothing eats it. Lava makes it of the sand it touches
//   gas     rises and stays: it collects under a roof. It burns at a touch of fire
//
// The machines (Kevin, 2026-12-13: "add a ton of more stuff where you could in principle make simple machines"):
// each stays where it is put and does one thing, and they are what the others are made to work with.
//   wire    carries a pulse: a wire cell at rest beside one that carries it takes it up a step later, and a cell
//           that has carried it rests a step first, so a pulse runs one way and dies at the end. However thick the
//           wire is drawn; a ring of it keeps a pulse going round
//   battery gives a pulse to every wire that touches it, every 32 steps: about once a second
//   sensor  gives one when something loose, or a gas or a flame, touches it (and nine steps on if it still does)
//   igniter a pulse in a wire that touches it: fire in every empty cell round it, and what burns there is lit
//   gate    shut it is a wall. A pulse turns it, and the whole of a gate with it (each cell follows the one
//           beside it); open, what falls on it or rises under it goes through to the other side
//   mesh    a sieve: liquids and gases go through it (as through an open gate), sand and gunpowder lie on it
//   belts   what is loose and lies on one is carried a cell a step, to the right or to the left (as down is down)
//   fan     lifts what is loose or a gas in the 24 cells over it a cell a step, up to the first solid thing:
//           faster than it falls, so a fountain stands over it
//   pump    a pipe of it lifts liquid to above its top (on top of what liquid stands there), a cell a step:
//           from the top of the pool its foot stands in, down to the row under the foot
//   heater  boils the water beside it to steam, melts ice
//   cooler  steam beside it to water, water to ice (slowly), lava to rock; puts fire out
//
// The more things (Kevin, 2026-12-26: "make a bunch more materials in the sand game that iteract in interesting
// ways"): each does something with the others and with what was there, and all of it is seen in a second or two.
// Their numbers, to be tuned on the panel, are under the tables below.
//   seed    falls as sand does. Where it lies beside water it drinks it and is a plant (which grows on, as plant
//           does); it burns; acid takes it
//   bug     walks along what it stands on, up a step, about at a wall, and over a pool without sinking. Plant
//           in its way or beside it it eats, going into its place, and holds on to (so it climbs what it
//           eats), and now and then leaves a seed behind, or a bug more. It burns, acid takes it, and a
//           sensor feels it pass
//   mercury a liquid heavier than all else: sand, lava and the other liquids lie on it. A wire that runs: it
//           takes a pulse up and carries it as wire does, so a pool of it between two wires joins them for as
//           long as the tilt keeps it there. Acid does not take it
//   nitro   a liquid, and touchy: it goes off as gunpowder does at a flame, at a blast beside it, on a heater,
//           and where it lands after a fall of NITRO_DROP cells: poured from high, tipped over, or shaken
//   soda    falls as sand does. Acid that touches it is water, and the soda a fizz of steam; a flame beside it
//           goes out and an ember is wood again (the soda is used up)
//   clay    falls as sand does. Fire, lava, an ember, an igniter or a heater bakes it to brick; acid takes it
//   brick   (only made) stays, and nothing takes it: no acid, no blast
//   wax     stays. Fire, lava, an ember, an igniter or a heater melts it to oil, which runs off, and burns if a
//           flame is still by. A flame alone only bites into it; round a wick of wood it is a candle: the ember
//           goes down the wick a cell a second and the wax about it runs. A cooler sets oil to wax (slowly)
//   rocket  stays until something lights it. Then it flies up, a flame behind it, through whatever gives way,
//           and where its fuel ends or a roof stops it it bursts: grains of sand of one colour round it, and
//           what burns beside it lit. One under another waits for it, so a block of them goes up one by one
//
// Down is one of eight ways, or between two of them, or nowhere (turn(), lean()): the app takes it from the tilt
// sensor (downOf(), below), and from how steep the tilt is how fast things fall. A twist of the panel stirs what is
// loose (twist()). Lying flat nothing falls, but what burns, melts, freezes and grows still does.
//
// Everything moves downhill or not at all (a liquid never runs along its level without dropping at the end
// of it, a lighter thing only gives way upward), so a pile and a pool come to rest: step() then says 0 and
// the app sleeps. Nothing here sleeps cell by cell: a step looks at every cell, which in C++ is a third of a
// millisecond for the whole screen at rest (the figures are in sand.cpp).
//
// THE LIGHT. The screen is LEDs: on a supply that cannot take a mostly lit one, and showing next to nothing of a
// colour under half of full (2026-12-13, the desk camera: rock at 90 of 255 was not there at all, ice at 95 a
// ghost, water at 130 and plant at 135 plain). So every thing has one colour at 120 or more, and the measure is
// the light the panel really makes, not a colour's numbers added up: Hubba shows a value v as (v / 255) ^ gamma
// of full, with gamma 2.2 as the panel is set. light() takes the square, which is never less than that:
// thousandths of a white pixel's light. The rule is a quarter of a white screen, which is what the Mac skin's
// own desktop colour makes of the whole screen all day (B41E8E: 274 thousandths).
//   - What can fill the screen (water, rock, plant, oil, ice, steam, smoke, and every one of the more things)
//     is no brighter than BULK_MOST: a screen full of the brightest of them is a fifth of a white one.
//   - What is bright (sand, fire, lava: nothing over BRIGHT_MOST, two colours full) is counted: there are never
//     more than CAP such cells. Each has a place in a table of CAP (become()), and when the table is full the
//     oldest goes first: sand is gone, fire is out, lava is rock. So a fire through a screen of oil is CAP
//     flames at the most, and pouring sand for ever is a pile that sinks at the bottom as it grows at the top.
//   - The worst there can be is then CAP bright cells, the rest of the screen full of the brightest dim thing,
//     and what the app draws over it. screen.h adds that up (worstLight(): 23.9 %) and the check both does the
//     sum and weighs such pictures. It takes filling the whole screen on purpose; a picture played with is 2 %.
//   (A panel set to a gamma under 2 shows the dim things brighter than this reckons.)
#pragma once
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <utility>
#include <vector>

namespace sand {

enum Kind : uint8_t { EMPTY, WALL, SAND, WATER, ROCK, PLANT, FIRE, OIL, LAVA, ICE, STEAM, SMOKE,
                      WOOD, POWDER, ACID, GLASS, GAS, METAL, BATTERY, SENSOR, IGNITER, GATE, MESH, BELT_R, BELT_L, FAN, PUMP, HEATER, COOLER,
                      EMBER,                                                                  // (ember: wood that burns; only made)
                      SEED, BUG, MERCURY, NITRO, SODA, CLAY, WAX, ROCKET, BRICK, KINDS };  // the more things (brick: clay that was baked; only made)
const int BEAT = 32;       // the battery's steps between two pulses (a power of two: the world's step count goes round at 256)
const int GATE_COOL = 60;  // steps a gate that has turned takes no pulse: two seconds, and as many cells as a turn runs along one
const int FAN_REACH = 24;  // cells over a fan that it lifts in

// THE MORE THINGS' NUMBERS, TO BE TUNED ON THE PANEL: none has been seen there (the check holds each to its rule, not to how it looks).
const int NITRO_DROP = 12;    // cells nitro falls through air before it goes off where it lands. Smaller: touchier (under the brush's reach it goes off as it is poured)
const int BUG_SLOW = 2;       // a bug walks one step in so many: 15 cells a second (it eats the plant its one look a step finds, or that is in its way: a few cells a second)
const int BUG_SEEDS = 4;      // one plant in so many that a bug eats leaves a seed behind
const int BUG_BREEDS = 8;     // ...and one in so many a bug more
const int WAX_MELTS = 8;      // a flame's look at wax melts it one time in so many (a heater: every time). Smaller: a candle burns down faster
const int CLAY_BAKES = 2;     // ...and at clay bakes it one time in so many
const int ROCKET_FAST = 2;    // cells a step a rocket flies
const int ROCKET_FLIES = 40;  // cells it flies before it bursts, at the least; up to 30 more, by the dice (under 128 in all: its own byte)
const int ROCKET_STARS = 24;  // grains of sand in its burst, at the most (one with no room to go is not made)
const int ROCKET_SPREAD = 6;  // ...each up to so many cells from it

const int CAP = 1500;         // the most bright cells there ever are (the light, above)
const int BULK_MOST = 200;    // light() of the brightest colour of a thing that can fill the screen: thousandths of white
const int WORST_MOST = 250;   // ...and of the whole picture at its worst (the rule)
const int SEEN_LEAST = 120;   // a thing's strongest colour is at least this, of 255: under it the LEDs show next to nothing
const int BRIGHT_MOST = 667;  // and of the brightest colour of a counted one: two of red, green and blue full
const int HUES = 32;          // the sand's rainbow, in so many colours
const int FALL = 3;           // cells a step a thing falls with nothing under it, the panel upright (the tilt's own numbers: "the tilt sensor", below)
const int DIRS[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };  // the eight ways down can be: eighths of a turn from "to the right", through "down the picture"
const int DOWN = 2, NOWHERE = -1;

// How heavy a thing is, for what goes down through what: the heavier, and only through a fluid. GIVES is the
// same number seen from below: how heavy a thing must be to go down through this one (255: nothing does; sand
// lies on sand and on lava, though it is lighter than lava). Mercury is the heaviest: all that falls lies on it.
// Each table's second line is the more things, in their order: seed bug mercury nitro soda clay wax rocket brick.
//                               nothing wall sand water rock plant fire oil lava ice steam smoke | wood powder acid glass gas | wire battery sensor igniter gate mesh belt belt fan pump heater cooler | ember
const uint8_t WEIGHT[KINDS] = { 2, 255, 5, 4, 255, 255, 1, 3, 6, 255, 1, 1, 255, 5, 4, 255, 1, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
                                5, 3, 7, 4, 5, 5, 255, 255, 255 };  // (a bug is as light as oil: it stands on a pool)
const uint8_t GIVES[KINDS] = { 2, 255, 255, 4, 255, 255, 1, 3, 6, 255, 1, 1, 255, 255, 4, 255, 1, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
                               255, 255, 7, 4, 255, 255, 255, 255, 255 };
const bool BRIGHT[KINDS] = { 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };  // the counted ones: sand, fire, lava, ember (none of the more things)
const bool LOOSE[KINDS] = { 0, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // what a shake throws, a belt carries and a blast scatters: sand, water, oil, lava, gunpowder, acid
                            1, 1, 1, 1, 1, 1, 0, 0, 0 };                                                             // ...seed, bug, mercury, nitro, soda, clay
const bool STILL[KINDS] = { 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,  // what a step need not look at: nothing, wall, rock, wood, glass, mesh
                            0, 0, 0, 0, 0, 0, 1, 0, 1 };                                                             // ...wax, brick (what melts the one and bakes the other does the looking)
const bool LIQUID[KINDS] = { 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // water, oil, lava, acid: what a pump lifts and a mesh lets through
                             0, 0, 1, 1, 0, 0, 0, 0, 0 };                                                             // ...mercury, nitro
const bool AIRY[KINDS] = { 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1 };                  // fire, steam, smoke, gas: through a mesh too, and a fan blows them
const bool EATEN[KINDS] = { 0, 0, 1, 0, 1, 1, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // what acid takes: sand, rock, plant, ice, wood, gunpowder, wire
                            1, 1, 0, 0, 0, 1, 0, 1, 0 };                                                             // ...seed, bug, clay, rocket (soda it does not take: soda takes it, act())
inline bool bangs( uint8_t what ) { return what == POWDER || what == NITRO; }  // what a flame or a blast beside it sets off

// ---- the colours ----
// 0xRRGGBB, as the X screen takes them. light(): what the panel makes of one, in thousandths of a white pixel's.
inline uint32_t rgb( int r, int g, int b ) { return uint32_t( r << 16 | g << 8 | b ); }
inline int light( uint32_t c ) {
    int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
    return ( r * r + g * g + b * b ) * 1000 / ( 3 * 255 * 255 );
}

// The sand's rainbow: once round the colours, each as full as it goes (yellow, cyan and magenta are the brightest: BRIGHT_MOST).
struct Rainbow {
    uint32_t c[ HUES ];
    Rainbow( ) {
        for ( int h = 0; h < HUES; h++ ) {
            double at = h * 6.0 / HUES, v[ 3 ];
            for ( int n = 0; n < 3; n++ ) {
                double far = fabs( fmod( at - 2 * n + 9, 6.0 ) - 3 );  // 3 at this colour's own place on the wheel, 0 opposite it
                v[ n ] = far > 2 ? 1 : far < 1 ? 0 : far - 1;
            }
            c[ h ] = rgb( int( v[ 0 ] * 255 + 0.5 ), int( v[ 1 ] * 255 + 0.5 ), int( v[ 2 ] * 255 + 0.5 ) );
        }
    }
};
inline const Rainbow RAINBOW;

// What a cell is shown as. `aux` is the cell's own byte: the sand's colour, the time a fire, steam or smoke
// has left (a fire goes from yellow through orange to red), and for the rest one of a few shades.
inline uint32_t colour( uint8_t kind, uint8_t aux ) {
    static const uint32_t lava[ 4 ] = { rgb( 255, 90, 0 ), rgb( 255, 130, 0 ), rgb( 230, 60, 0 ), rgb( 255, 110, 20 ) };
    switch ( kind ) {
    case SAND: return RAINBOW.c[ aux % HUES ];
    case WATER: return rgb( 0, 55, 185 );                                         // blue
    case ROCK: return aux & 1 ? rgb( 120, 95, 120 ) : rgb( 110, 100, 125 );       // slate, a little violet
    case PLANT: return aux & 1 ? rgb( 20, 190, 30 ) : rgb( 50, 175, 0 );          // green
    case FIRE: return aux > 14 ? rgb( 255, 200, 0 ) : aux > 6 ? rgb( 255, 110, 0 ) : rgb( 200, 20, 0 );
    case OIL: return rgb( 170, 95, 0 );                                           // amber
    case LAVA: return lava[ aux & 3 ];
    case ICE: return rgb( 55, 130, 135 );                                         // pale sea green
    case STEAM: return rgb( 95, 120, 120 );                                       // a dim cool white
    case SMOKE: return rgb( 120, 85, 60 );                                        // a dimmer brown
    case WOOD: return aux & 1 ? rgb( 140, 75, 20 ) : rgb( 125, 70, 25 );          // brown
    case POWDER: return aux & 1 ? rgb( 125, 70, 70 ) : rgb( 120, 80, 60 );        // a dull red
    case ACID: return rgb( 170, 0, 100 );                                         // magenta: no other thing's colour
    case GLASS: return rgb( 120, 110, 110 );                                      // a dim warm white
    case GAS: return rgb( 110, 125, 60 );                                         // a sick yellow green
    case METAL: return ( aux & 3 ) == 2 ? rgb( 155, 120, 0 ) : ( aux & 3 ) == 1 ? rgb( 125, 45, 20 ) : rgb( 50, 85, 135 );  // steel; a pulse amber, the cell behind it a dull red
    case BATTERY: return rgb( 115, 145, 0 );                                      // lime
    case SENSOR: return rgb( 0, 135, 135 );                                       // cyan
    case IGNITER: return rgb( 175, 40, 0 );                                       // red
    case GATE: return rgb( 130, 40, 140 );                                        // purple (open: a few dots of it, shown())
    case MESH: return rgb( 40, 140, 80 );                                         // a sea green
    case BELT_R:
    case BELT_L: return rgb( 150, 60, 90 );                                       // rose
    case FAN: return rgb( 90, 60, 150 );                                          // violet
    case PUMP: return rgb( 0, 110, 160 );                                         // azure
    case HEATER: return rgb( 165, 70, 20 );                                       // orange
    case COOLER: return rgb( 30, 100, 165 );                                      // a cold blue
    case EMBER: return aux & 1 ? rgb( 255, 100, 0 ) : rgb( 225, 55, 0 );          // glowing, and flickering as it counts down
    // The more things. LEDs show a colour's hue and little of its shade, and the hues were nearly all taken: these
    // have the ones left (red, yellow, mint, pink, violet), and where two are near each other one of them is
    // speckled (seed, soda, clay: grains of two colours), or drawn with a pattern (shown()), or moves. None has
    // been seen on the panel.
    case SEED: return aux & 1 ? rgb( 50, 175, 0 ) : rgb( 145, 130, 0 );           // grains of green and of yellow
    case BUG: return rgb( 190, 20, 20 );                                          // red: a dot of it that walks
    case MERCURY: return ( aux & 3 ) == 2 ? rgb( 155, 120, 0 ) : ( aux & 3 ) == 1 ? rgb( 125, 45, 20 ) : rgb( 105, 80, 145 );  // lavender (with a glint: shown()); a pulse as a wire's
    case NITRO: return rgb( 145, 130, 0 );                                        // yellow
    case SODA: return aux & 1 ? rgb( 110, 120, 108 ) : rgb( 70, 125, 125 );       // white, with grains of a cold cyan in it
    case CLAY: return aux & 1 ? rgb( 160, 60, 95 ) : rgb( 175, 85, 30 );          // grains of pink and of a baked orange (pink alone is next to acid's magenta, and the two meet)
    case WAX: return rgb( 0, 170, 90 );                                           // mint
    case ROCKET: return aux > 0x80 && ( aux & 0x7F ) / ROCKET_FAST % 2 ? rgb( 110, 120, 108 ) : rgb( 90, 0, 170 );  // violet; lit and flying, white at every other step
    case BRICK: return rgb( 185, 50, 0 );                                         // red, to orange (laid as bricks: shown())
    default: return 0;                                                            // nothing, and a wall: black
    }
}

// A cell as it shows at its place (x, y) in the world's `tick`-th step. The things are their colour. The machines
// are woven, every other cell of one nearly dark, so that a block of a machine is told from a pool of something of
// its colour (and is half the light); an open gate is a few dots; a belt is dashes that run the way it carries.
// Of the more things two have a pattern: brick is laid in courses two cells high, the joints dark, and mercury at
// rest has a white glint on every fourth slanting line, which stays where it is while the pool runs under it.
inline uint32_t shown( uint8_t kind, uint8_t aux, int x, int y, uint8_t tick ) {
    uint32_t c = colour( kind, aux );
    if ( kind < BATTERY )
        return c;
    bool lit;
    if ( kind > EMBER ) {  // the more things: their colour, but for mercury's glint and brick's joints
        if ( kind != BRICK )
            return kind == MERCURY && !( aux & 3 ) && ( x + y ) % 4 == 0 ? rgb( 110, 120, 108 ) : c;
        lit = y % 3 != 0 && ( x + y / 3 % 2 * 2 ) % 4 != 0;
    } else {
        lit = kind == BELT_R ? ( ( x - tick / 4 ) & 3 ) == 0 : kind == BELT_L ? ( ( x + tick / 4 ) & 3 ) == 0 : kind == GATE && ( aux & 1 ) ? ( x + 2 * y ) % 4 == 0 : !( ( x + y ) & 1 );
    }
    return lit ? c : ( c >> 2 & 0x3F3F3F ) + ( c >> 3 & 0x1F1F1F );
}

struct Rect {
    int x, y, w, h;
};

// ---- the world ----
struct World {
    int W, H, S, cap;                 // the screen; the grid's stride (W + 2: the wall); the most bright cells
    std::vector<uint8_t> kind, aux;   // each cell: what it is, and its own byte (colour())
    std::vector<uint8_t> seen;        // ... and the step at which it was last moved or made: nothing acts twice in a step
    std::vector<uint16_t> who;        // ... and a bright cell's place in the table (0: it is not one)
    std::vector<int> where;           // the table: the cell each place is (0: the place is free)
    std::vector<uint64_t> born;       // ... and its number, in the order the bright cells were made
    std::vector<uint16_t> spare;      // the free places, the first `spares` of this
    std::vector<std::pair<uint64_t, uint16_t>> olds;  // ...and the bright cells' numbers and places as they were when the table was last looked through, the oldest last (become())
    int spares;
    uint64_t made = 0;
    int k = -2, fall = FALL;          // down is DIRS[k] (NOWHERE: lying flat); cells through air in this step
    double speed = FALL, owed = 0;    // cells a step things fall, which may be a part of a cell (lean()); the part of a cell still to come
    bool go = true;                   // what falls and flows does in this step (step())
    int last = 0;                     // ...and how many cells were at something in the last such step
    int base = -2;                    // ...the eighth down is AT or just past (lean(), below): k is this, or the next eighth for a step
    double part = 0;                  // how far past it towards the next eighth (0: at it)
    uint32_t leaning = 2463534242u;   // the dice for which of the two a step takes
    int P = 0, A = 0, B = 0, L = 0;   // down as a step in the grid, the two ways an eighth of a turn to either side of it, and along the level
    int around[ 8 ], grow[ 8 ];       // the eight cells beside one; where a plant grows to (uphill three times as likely as along the level)
    uint32_t dice;
    uint8_t tick = 0;
    bool changed = true;              // something that shows has changed since the app last put this false
    bool wired = false;               // a wire's pulse is to move on at the end of this step
    bool pulsing = false;             // ...and some wire carries one now: only then does a wire at rest look round it for one (a pool of mercury is a screen of wire: without this, eight looks a cell a step, a quarter over the slowest step there was)

    World( int w, int h, int cap_ = CAP, const std::vector<Rect>& walled = { }, uint32_t seed = 1 )
        : W( w ), H( h ), S( w + 2 ), cap( cap_ ), kind( ( w + 2 ) * ( h + 2 ), EMPTY ), aux( kind.size( ), 0 ), seen( kind.size( ), 0 ), who( kind.size( ), 0 ),
          where( cap_ + 1, 0 ), born( cap_ + 1, 0 ), spare( cap_ ), spares( cap_ ), dice( seed ? seed : 1 ) {
        for ( int x = 0; x < S; x++ )
            kind[ x ] = kind[ kind.size( ) - 1 - x ] = WALL;
        for ( int y = 0; y < H + 2; y++ )
            kind[ y * S ] = kind[ y * S + S - 1 ] = WALL;
        for ( const Rect& r : walled )  // (what the sand cannot be in: the app's corners)
            for ( int y = r.y; y < r.y + r.h; y++ )
                for ( int x = r.x; x < r.x + r.w; x++ )
                    kind[ cell( x, y ) ] = WALL;
        for ( int n = 0; n < cap; n++ )
            spare[ n ] = uint16_t( cap - n );
        for ( int n = 0; n < 8; n++ )
            around[ n ] = DIRS[ n ][ 1 ] * S + DIRS[ n ][ 0 ];
        turn( DOWN );
    }

    int cell( int x, int y ) const { return ( y + 1 ) * S + x + 1; }
    bool inside( int x, int y ) const { return x >= 0 && x < W && y >= 0 && y < H; }
    uint8_t at( int x, int y ) const { return inside( x, y ) ? kind[ cell( x, y ) ] : uint8_t( WALL ); }
    int bright( ) const { return cap - spares; }
    int count( uint8_t what ) const {
        int n = 0;
        for ( uint8_t c : kind )
            n += c == what;
        return n - ( what == WALL ? 2 * S + 2 * H : 0 );
    }

    uint32_t rnd( ) {  // (its own dice, so that a check comes out the same with every compiler's library)
        dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
        return dice;
    }

    // A cell's own byte when it is made: how long it lasts, or which shade it is.
    uint8_t fresh( uint8_t what ) {
        uint32_t r = rnd( );
        return what == FIRE ? 12 + ( r & 15 ) : what == STEAM ? 90 + ( r & 63 ) : what == SMOKE ? 50 + ( r & 63 ) : what == EMBER ? 20 + ( r & 15 ) : ( what == LAVA || what == ROCK || what == PLANT || what == WOOD || what == POWDER || what == SEED || what == SODA || what == CLAY || what == BUG ) ? r & 3 : 0;  // (a bug: the way it walks)
    }

    // Cell i is now `what`: the one place where a cell becomes bright or stops being it, so the one place where
    // the cap is kept. A new bright cell takes a free place of the table; with none free the oldest bright
    // cell goes out first (the lowest number).
    // The oldest is not looked for each time (it was: cap places a flame, and a screen of gunpowder going off was
    // 5 ms a step on the Mac, a volley of rockets, each a burst of grains, 11). `olds` is the whole table in the
    // order of its numbers as it stood at one look, the oldest last, and is used up from that end: a place there
    // whose cell has gone since, or has another's number, is passed over, and every cell made since the look is
    // younger than all of them. So what is taken is still the oldest, and the look comes once in up to cap times.
    void become( int i, uint8_t what, int a = -1 ) {
        uint16_t s = who[ i ];
        if ( s && !BRIGHT[ what ] ) {
            where[ s ] = 0, spare[ spares++ ] = s, who[ i ] = 0;
        } else if ( !s && BRIGHT[ what ] ) {
            if ( spares == 0 ) {
                int old = 0;
                while ( !old ) {
                    if ( olds.empty( ) ) {  // (the table is full: every place has a cell, so the look finds one)
                        for ( int n = 1; n <= cap; n++ )
                            olds.push_back( { born[ n ], uint16_t( n ) } );
                        std::sort( olds.rbegin( ), olds.rend( ) );
                    }
                    if ( where[ olds.back( ).second ] && born[ olds.back( ).second ] == olds.back( ).first )
                        old = olds.back( ).second;
                    olds.pop_back( );
                }
                become( where[ old ], kind[ where[ old ] ] == LAVA ? ROCK : EMPTY );
            }
            s = spare[ --spares ];
            who[ i ] = s, where[ s ] = i, born[ s ] = ++made;
        }
        kind[ i ] = what, aux[ i ] = uint8_t( a >= 0 ? a : fresh( what ) ), seen[ i ] = tick, changed = true;
    }

    void swap( int i, int j ) {  // two cells change places, and the table follows the bright ones
        uint8_t t = kind[ i ], a = aux[ i ];
        uint16_t s = who[ i ], z = who[ j ];
        kind[ i ] = kind[ j ], aux[ i ] = aux[ j ], who[ i ] = z;
        kind[ j ] = t, aux[ j ] = a, who[ j ] = s;
        if ( s )
            where[ s ] = j;
        if ( z )
            where[ z ] = i;
        seen[ i ] = seen[ j ] = tick, changed = true;
    }

    // ---- what the app does to it ----
    bool put( int x, int y, uint8_t what, int a = -1 ) {  // a new thing in an empty place -> whether there was room
        if ( !inside( x, y ) || kind[ cell( x, y ) ] != EMPTY )
            return false;
        become( cell( x, y ), what, a );
        return true;
    }

    bool over( int x, int y, uint8_t what, int a = -1 ) {  // a thing drawn there, in the place of whatever was (not in the wall, and nothing new where it is already) -> whether it was
        if ( !inside( x, y ) || kind[ cell( x, y ) ] == WALL || kind[ cell( x, y ) ] == what )
            return false;
        become( cell( x, y ), what, a );
        return true;
    }

    bool set( int x, int y, uint8_t what ) {  // a solid thing put where there is nothing or a fluid, which it takes the place of: rock built in a pool, a plant set in water -> whether it was
        if ( !inside( x, y ) || GIVES[ kind[ cell( x, y ) ] ] == 255 )
            return false;
        become( cell( x, y ), what );
        return true;
    }

    void erase( int x, int y ) {
        if ( inside( x, y ) && kind[ cell( x, y ) ] > WALL )
            become( cell( x, y ), EMPTY );
    }

    void clearRows( int y0, int y1 ) {  // rows y0 to y1 - 1 emptied: the clearing line
        for ( int y = y0; y < y1; y++ )
            for ( int x = 0; x < W; x++ )
                erase( x, y );
    }

    // Down is now DIRS[to] (NOWHERE: the panel lies flat), and what has nothing under it falls so many cells a step.
    void turn( int to, double cells = FALL ) { lean( to, 0, cells ); }
    // ...or between two of the eight ways (the app, from the tilt sensor; Kevin, 2026-12-20: the sand "just does 90
    // degree rotation, it should fully react"): `towards` of the way from DIRS[to] to the next eighth. Each step
    // takes the second for down that often, by a throw of the dice (step()): what is loose runs, and comes to rest,
    // across the way the panel really leans.
    // `cells` may be a part of a cell (Kevin, 2026-12-26: "use finer steps with the accelerometer"): 0.1 is a cell
    // every tenth step, 1.5 one cell and two by turns. What falls and flows keeps to it, on a slope too; the machines,
    // and what rises, burns or grows, go at their own pace whatever the tilt.
    void lean( int to, double towards, double cells = FALL ) {
        speed = cells, base = to, part = to >= 0 ? towards : 0;
        point( to );
    }
    void point( int to ) {
        if ( to == k )
            return;
        k = to;
        P = A = B = L = 0;
        if ( k >= 0 )
            P = around[ k ], A = around[ ( k + 7 ) % 8 ], B = around[ ( k + 1 ) % 8 ], L = around[ ( k + 2 ) % 8 ];
        const int up[ 8 ] = { -P, -P, -A, -A, -B, -B, L, -L };
        for ( int n = 0; n < 8; n++ )
            grow[ n ] = k >= 0 ? up[ n ] : around[ n ];
    }

    // Everything loose thrown into the air: each cell to an empty place up to 60 cells uphill of where it was
    // and up to 20 to either side (lying flat: 25 any way). A place that is taken: another, and after three it stays.
    void shake( ) {
        ++tick;
        int dx = k < 0 ? 0 : DIRS[ k ][ 0 ], dy = k < 0 ? 0 : DIRS[ k ][ 1 ];
        for ( int y = 0; y < H; y++ ) {
            for ( int x = 0; x < W; x++ ) {
                int i = cell( x, y );
                if ( !LOOSE[ kind[ i ] ] || seen[ i ] == tick )
                    continue;  // (seen: it has just been thrown here)
                for ( int n = 0; n < 3; n++ ) {
                    int nx, ny;
                    if ( k >= 0 ) {
                        int up = 8 + int( rnd( ) % 53 ), side = int( rnd( ) % 41 ) - 20;
                        nx = x - dx * up - dy * side, ny = y - dy * up + dx * side;
                    } else {
                        nx = x + int( rnd( ) % 51 ) - 25, ny = y + int( rnd( ) % 51 ) - 25;
                    }
                    int j = cell( nx < 0 ? 0 : nx >= W ? W - 1 : nx, ny < 0 ? 0 : ny >= H ? H - 1 : ny );
                    if ( kind[ j ] == EMPTY ) {
                        swap( i, j );
                        break;
                    }
                }
            }
        }
    }

    // A twist of the panel (the app, from the gyro; Kevin, 2026-12-26: "use the gyro to twist and stuff"): what is
    // loose goes round the middle of the screen by `angle`, in radians, clockwise in the picture for a positive one:
    // as it would if it stayed where it was while the panel turned the other way under it. In FALL goes, each a
    // third of the angle: in a go each loose cell moves a cell along x and a cell along y as often as the dice make
    // of its share of a cell (so the middle turns too, only seldom), and only into an empty place. Nothing goes
    // through a wall, and what is packed turns at its face, not as a lump. Lying flat as well -> how many moves.
    // ponytail: FALL cells a call at the most, as fast as anything falls. Called once a step that is 90 cells a
    // second, which at the screen's rim is a turn of 77 degrees a second: a faster twist stirs the rim no faster,
    // and a packed lot goes round by half to two thirds of the angle. If a quick twist looks slow: SWIRL (below) does not help
    // past that; more goes do. (A call is three passes over the screen: 0.35 ms on the Mac, where a step is 0.06;
    // not timed on the board.)
    int twist( double angle ) {
        int moved = 0;
        const uint8_t now = tick;
        for ( int pass = 0; pass < FALL; pass++ ) {
            tick = uint8_t( now + 256 / ( FALL + 1 ) * ( pass + 1 ) );  // a mark of its own for "moved in this go" (swap() leaves it in `seen`), far from the step's and from the other goes', of this call and of the next: what is stirred still falls in the step that follows, and is stirred again in the next go. Not a tick more: the battery's beat and the belts count the ticks. (It is put back below.)
            for ( int n = 0; n < W * H; n++ ) {
                int at = ( now + pass ) & 1 ? W * H - 1 - n : n, x = at % W, y = at / W, i = cell( x, y );  // (from either end in turn: what is packed moves on only where the one ahead of it has already gone)
                if ( !LOOSE[ kind[ i ] ] || seen[ i ] == tick )
                    continue;
                double ax = -angle / FALL * ( y - ( H - 1 ) / 2.0 ), ay = angle / FALL * ( x - ( W - 1 ) / 2.0 );  // how far it is to go, in cells, along x and along y
                uint32_t r = rnd( );
                int sx = ( r & 1023 ) < fabs( ax ) * 1024 ? ( ax > 0 ? 1 : -1 ) : 0, sy = ( r >> 10 & 1023 ) < fabs( ay ) * 1024 ? ( ay > 0 ? 1 : -1 ) : 0;
                if ( ( sx || sy ) && kind[ i + sy * S + sx ] == EMPTY )
                    swap( i, i + sy * S + sx ), moved++;
            }
        }
        tick = now;
        return moved;
    }

    // ---- a step ----
    // Every cell does what its kind does -> how many are still at something: moved, burning, hot, fading, or
    // seen able to grow or freeze. 0 is rest for what only falls and flows. What grows and freezes is found by
    // a throw of the dice, so the app takes rest only from many steps of 0 one after another.
    // The cells are gone through from the downhill side, so a column falls as one and not a cell at a time
    // (where down gives no side, from either in turn); `seen` keeps what was moved uphill from acting again.
    int step( ) {
        ++tick;
        int busy = 0;
        if ( part > 0 && base >= 0 ) {  // down between two ways: this step's
            leaning ^= leaning << 13, leaning ^= leaning >> 17, leaning ^= leaning << 5;
            point( ( leaning >> 8 ) % 1000 < part * 1000 ? ( base + 1 ) % 8 : base );
        }
        // How far things fall in this step: the whole cells of what `speed` has come to. With none, what falls and
        // flows waits (it is not at rest: the count below is then the last moving step's as well, or the app would
        // sleep with a grain in the air). Only what was seen to move waits: with nothing doing the step looks for
        // real, so that 0 is still rest, and what is poured or let go by a turn starts at once.
        // ponytail: all of it waits and all of it goes, in the same steps: at a slight tilt the sand creeps in ticks,
        // a cell at a time, everywhere at once. A throw of the dice a grain (in falls()) if that shows on the panel.
        owed += speed, fall = int( owed ), owed -= fall;
        if ( fall == 0 && last == 0 )
            fall = 1, owed = 0;
        go = P && fall > 0;
        int dx = k < 0 ? 0 : DIRS[ k ][ 0 ], dy = k < 0 ? 0 : DIRS[ k ][ 1 ];
        bool right = dx < 0 || ( dx == 0 && ( tick & 1 ) ), downward = dy < 0 || ( dy == 0 && ( tick & 2 ) );
        for ( int n = 0; n < H; n++ ) {
            int i = cell( right ? 0 : W - 1, downward ? n : H - 1 - n ), by = right ? 1 : -1;
            for ( int m = 0; m < W; m++, i += by ) {
                uint8_t t = kind[ i ];
                if ( !STILL[ t ] && seen[ i ] != tick )
                    busy += act( i, t );
            }
        }
        if ( wired ) {  // the wires' pulses move on, all of them at once: each cell is what the step made of it
            wired = pulsing = false;
            for ( size_t c = 0; c < kind.size( ); c++ )
                if ( wire( c ) && aux[ c ] >> 2 != ( aux[ c ] & 3 ) ) {
                    aux[ c ] = aux[ c ] & 3 ? ( aux[ c ] & 3 ) - 1 : aux[ c ] >> 2 & 3, changed = true;  // (one that has a pulse or rests after it goes on by itself: for a wire that is what its own look made of it, and mercury a fan or a belt moved before its look, which then had none, still comes to rest)
                    pulsing |= aux[ c ] == 2;  // (a cell comes to carry one only here)
                }
        }
        return fall > 0 ? ( last = busy ) : busy + last;
    }

    // ---- the wires ----
    // A wire cell's own byte: what it is now in its two low bits (0 at rest, 2 carrying a pulse, 1 resting after
    // one), what it will be at the end of the step in the two above them. Mercury is a wire that runs: the same
    // byte, which goes with the cell as it flows.
    bool wire( size_t c ) const { return kind[ c ] == METAL || kind[ c ] == MERCURY; }
    int pulse( int i ) {  // a pulse into every wire beside cell i that is at rest -> how many took it
        int took = 0;
        for ( int a : around )
            if ( wire( i + a ) && ( aux[ i + a ] & 15 ) == 0 )
                aux[ i + a ] = 2 << 2, wired = true, took++;
        return took;
    }
    bool live( int i ) const {  // a wire beside cell i is carrying a pulse
        for ( int a : around )
            if ( wire( i + a ) && ( aux[ i + a ] & 3 ) == 2 )
                return true;
        return false;
    }

    // What fire, lava, an ember and an igniter do to the cell beside them -> whether it caught: plant, oil and gas
    // at once; wood one look in four (it is an ember then); gunpowder goes off. Of the more things: a seed and a
    // bug burn, nitro goes off, wax melts to oil (which the next look lights), clay is baked, a rocket is lit.
    bool kindle( int j, uint32_t r ) {
        switch ( kind[ j ] ) {
        case PLANT:
        case OIL:
        case GAS:
        case SEED:
        case BUG: return become( j, FIRE ), true;
        case WOOD: return ( r & 3 ) == 0 && ( become( j, EMBER ), true );
        case POWDER:
        case NITRO: return aux[ j ] |= 0x80, true;  // (lit: it goes off at its own next step, as gunpowder beside gunpowder does)
        case WAX: return r % WAX_MELTS == 0 && ( become( j, OIL ), true );
        case CLAY: return r % CLAY_BAKES == 0 && ( become( j, BRICK ), true );
        case ROCKET: return !( aux[ j ] & 0x80 ) && ( aux[ j ] = uint8_t( 0x80 | ( ROCKET_FLIES + 2 * ( r >> 2 & 15 ) ) ), true );  // (its own byte: lit, and the cells it will fly)
        default: return false;
        }
    }

    // Gunpowder (or nitro) at cell c goes off: a flash in it and in the air round it; what is loose round it thrown a cell or
    // two outward; rock, wood, ice, glass and plant beside it broken, one time in eight. The gunpowder (or nitro) beside it is
    // lit (the top bit of its own byte) and goes off at the next step, and so is the gunpowder two cells off: it
    // runs along a trail of it two cells a step, every time. (Two off: a grain beside the one that is lit can slide
    // into the hole the blast broke and fall clear before its neighbour goes off. Seen in the check, 2026-12-13.)
    void blast( int c, uint32_t r ) {
        become( c, FIRE, 8 );
        for ( int n = 0; n < 8; n++ ) {
            int out = around[ n ], j = c + out;
            uint8_t u = kind[ j ];
            if ( u == EMPTY ) {
                become( j, FIRE, 4 + int( r >> n & 3 ) );
            } else if ( bangs( u ) ) {
                aux[ j ] |= 0x80, seen[ j ] = tick;
            } else if ( LOOSE[ u ] ) {
                if ( kind[ j + out ] == EMPTY )  // (an empty cell is never the wall round the grid, so the one beyond it is in the grid too)
                    swap( j, kind[ j + 2 * out ] == EMPTY ? j + 2 * out : j + out );
            } else if ( ( u == ROCK || u == WOOD || u == ICE || u == GLASS || u == PLANT ) && ( r >> ( 8 + 3 * n ) & 7 ) == 0 ) {
                become( j, EMPTY );
            }
        }
        int cx = c % S - 1, cy = c / S - 1;
        for ( int dy = -2; dy <= 2; dy++ )
            for ( int dx = -2; dx <= 2; dx++ )
                if ( ( abs( dx ) == 2 || abs( dy ) == 2 ) && bangs( at( cx + dx, cy + dy ) ) )
                    aux[ cell( cx + dx, cy + dy ) ] |= 0x80, seen[ cell( cx + dx, cy + dy ) ] = tick;
    }

    int act( int i, uint8_t t ) {
        uint32_t r = rnd( );
        switch ( t ) {
        case SAND:
        case SODA:
        case CLAY:  // (soda and clay weigh what sand does)
            return go && falls( i, WEIGHT[ SAND ], r );
        case WATER:
            return go && flows( i, WEIGHT[ WATER ], r );
        case OIL:  // slower than water: it moves at every other step
            return go && ( r & 0x100 ) && flows( i, WEIGHT[ OIL ], r );
        case LAVA: {
            int j = i + around[ r >> 4 & 7 ];  // one of the cells beside it, a step
            uint8_t u = kind[ j ];
            if ( u == WATER )
                return become( j, STEAM ), become( i, ROCK ), 1;
            if ( u == ICE ) {
                become( j, WATER );
            } else if ( u == SAND && ( r >> 20 & 15 ) == 0 ) {
                become( j, GLASS );  // sand at lava: glass, one look in sixteen
            } else if ( kindle( j, r >> 24 ) && kind[ i ] != LAVA ) {
                return 1;  // (the table was full and this was its oldest: it is rock now. Or gunpowder threw it)
            }
            if ( ( r >> 7 & 2047 ) == 0 )
                return become( i, ROCK ), 1;  // cooled by itself: one step in 2048, 68 seconds
            if ( go && ( r >> 18 & 3 ) == 0 )
                flows( i, WEIGHT[ LAVA ], r );  // a slow liquid: one step in four
            return 1;
        }
        case FIRE: {
            if ( --aux[ i ] == 0 )
                return become( i, ( r & 3 ) == 0 ? SMOKE : EMPTY ), 1;
            changed = true;  // (its colour is its age)
            for ( int n = 0; n < 2; n++ ) {  // two of the cells beside it, a step
                int j = i + around[ r >> ( 4 + 3 * n ) & 7 ];
                uint8_t u = kind[ j ];
                if ( u == WATER )
                    return become( i, STEAM ), 1;
                if ( u == SODA )
                    return become( j, EMPTY ), become( i, SMOKE ), 1;  // smothered, and the soda used up
                if ( u == ICE ) {
                    become( j, WATER );
                } else if ( kindle( j, r >> ( 20 + 4 * n ) ) && kind[ i ] != FIRE ) {
                    return 1;  // (as lava's)
                }
            }
            rises( i, r >> 10, 3 );
            return 1;
        }
        case EMBER: {
            changed = true;  // (it flickers)
            if ( --aux[ i ] == 0 ) {  // burnt out: the wood beside it catches, every time, and so a line of it burns to its end
                for ( int a : around )
                    if ( kind[ i + a ] == WOOD )
                        become( i + a, EMBER );
                return become( i, r & 3 ? EMPTY : SMOKE ), 1;
            }
            int j = i + around[ r >> 4 & 7 ];
            if ( kind[ j ] == WATER || kind[ j ] == SODA )
                return become( i, WOOD ), become( j, kind[ j ] == WATER ? STEAM : EMPTY ), 1;  // put out
            if ( kind[ j ] == ICE )
                become( j, WATER );
            else if ( kind[ j ] == EMPTY && j == i - P && ( r >> 8 & 15 ) == 0 )
                become( j, FIRE );  // a flame off it, now and then
            else if ( kind[ j ] != WOOD )
                kindle( j, r >> 12 );
            return 1;
        }
        case POWDER:
            if ( aux[ i ] & 0x80 )
                return blast( i, r ), 1;  // (lit by the gunpowder beside it, a step ago)
            return go && falls( i, WEIGHT[ POWDER ], r );
        case ACID: {
            int j = i + around[ r >> 4 & 7 ];
            if ( kind[ j ] == SODA )
                return become( j, STEAM ), become( i, WATER ), 1;  // soda: the acid is water, and the soda a fizz of steam
            bool eats = EATEN[ kind[ j ] ];
            if ( eats && ( r >> 7 & 3 ) == 0 ) {  // one look in four it is taken, with a puff half the time; and half the time the acid is used up
                become( j, r & 0x800 ? SMOKE : EMPTY );
                if ( r & 0x400 )
                    return become( i, EMPTY ), 1;
            }
            return ( go && flows( i, WEIGHT[ ACID ], r ) ) || eats;
        }
        case GAS:
            return rises( i, r >> 10, 1 );
        case METAL:
        case MERCURY: {
            uint8_t now = aux[ i ] & 3, next = aux[ i ] >> 2 & 3;  // (next: 2 if a battery or a sensor gave it a pulse in this step)
            if ( now )
                next = now - 1;
            else if ( !next && pulsing && live( i ) )
                next = 2;
            aux[ i ] = uint8_t( now | next << 2 );
            wired |= now != next;
            bool ran = t == MERCURY && go && flows( i, WEIGHT[ MERCURY ], r );  // (its byte goes with it)
            return ran || now || next;
        }
        case BATTERY:
            if ( ( tick & ( BEAT - 1 ) ) == 0 )
                pulse( i );
            return 1;
        case SENSOR:
            if ( aux[ i ] )
                return --aux[ i ], 1;  // (it has just told: a breath before it tells again)
            for ( int a : around )
                if ( LOOSE[ kind[ i + a ] ] || AIRY[ kind[ i + a ] ] )
                    return aux[ i ] = 8, pulse( i ), 1;
            return 0;
        case IGNITER:
            if ( !live( i ) )
                return 0;
            for ( int n = 0; n < 8; n++ ) {
                int j = i + around[ n ];
                if ( kind[ j ] == EMPTY )
                    become( j, FIRE );
                else
                    kindle( j, r >> ( 2 * n ) );
            }
            return 1;
        case GATE: {  // its own byte: open in the low bit, over it the steps left of GATE_COOL
            uint8_t a = aux[ i ], cool = a >> 1;
            if ( cool )
                aux[ i ] = a = uint8_t( ( a & 1 ) | --cool << 1 );
            else if ( live( i ) )
                aux[ i ] = a = uint8_t( ( ~a & 1 ) | ( cool = GATE_COOL ) << 1 ), changed = true;
            for ( int at : around ) {  // a cell of the gate beside this one has just turned: this one after it, and so along all of it
                int j = i + at;
                if ( kind[ j ] == GATE && ( aux[ j ] >> 1 ) > cool + 1 )
                    cool = uint8_t( ( aux[ j ] >> 1 ) - 1 ), aux[ i ] = uint8_t( ( aux[ j ] & 1 ) | cool << 1 ), changed = true;
            }
            return cool > 0;
        }
        case BELT_R:
        case BELT_L: {
            if ( !P )
                return 0;
            int j = i - P, to = j + ( t == BELT_R ? -L : L );  // (L is to the left when down is down)
            if ( !LOOSE[ kind[ j ] ] || seen[ j ] == tick || kind[ to ] != EMPTY )
                return 0;
            return swap( j, to ), 1;
        }
        case FAN: {
            if ( !P )
                return 0;
            int top = i, moved = 0;
            for ( int n = 0; n < FAN_REACH && ( GIVES[ kind[ top - P ] ] != 255 || LOOSE[ kind[ top - P ] ] ); n++ )
                top -= P;  // as far as the draught goes: to the first solid thing
            for ( int j = top; j != i; j += P )  // from the far end: each goes up one, and is not looked at again this step (so it does not fall)
                if ( ( LOOSE[ kind[ j ] ] || AIRY[ kind[ j ] ] ) && kind[ j - P ] == EMPTY )
                    swap( j, j - P ), moved = 1;
            return moved;
        }
        case PUMP: {
            if ( !P || kind[ i + P ] == PUMP || !LIQUID[ kind[ i + P ] ] || seen[ i + P ] == tick )
                return 0;  // (only the foot of a pipe, with a liquid under it)
            int out = i - P;
            while ( kind[ out ] == PUMP || LIQUID[ kind[ out ] ] )
                out -= P;  // to over its top, and over what liquid stands on that: it comes out on top (liquid never runs along its level, so the pipe's mouth would stay full)
            if ( kind[ out ] != EMPTY )
                return 0;
            // What goes up is taken off the top of the pool the foot stands in: along the pool's row from under the
            // foot, both ways, the highest cell of liquid over any place of it. (Liquid here never runs along its
            // level, so the one cell under the foot would not fill again: the pipe would lift two cells and stop.)
            int from = i + P, most = 0;
            for ( int side : { L, -L } )
                for ( int a = i + P, n = 0; n < 40 && LIQUID[ kind[ a ] ]; a += side, n++ ) {
                    int up = 0;
                    while ( LIQUID[ kind[ a - ( up + 1 ) * P ] ] )
                        up++;
                    if ( up > most )
                        most = up, from = a - up * P;
                }
            return swap( from, out ), 1;
        }
        case HEATER: {
            int j = i + around[ r >> 4 & 7 ];
            if ( kind[ j ] == WATER )
                return become( j, STEAM ), 1;
            if ( kind[ j ] == ICE )
                return become( j, WATER ), 1;
            if ( kind[ j ] == WAX || kind[ j ] == CLAY )
                return become( j, kind[ j ] == WAX ? OIL : BRICK ), 1;  // wax melted, clay baked: no flame to it
            if ( kind[ j ] == NITRO )
                return aux[ j ] |= 0x80, 1;  // ...and nitro set off
            return 0;
        }
        case COOLER: {
            int j = i + around[ r >> 4 & 7 ];
            uint8_t u = kind[ j ];
            if ( u == STEAM || u == LAVA || u == FIRE )
                return become( j, u == STEAM ? WATER : u == LAVA ? ROCK : EMPTY ), 1;
            if ( u == WATER || u == OIL ) {
                if ( ( r >> 7 & 7 ) == 0 )
                    become( j, u == WATER ? ICE : WAX );  // (oil sets to wax as water does to ice)
                return 1;
            }
            return 0;
        }
        case STEAM:
        case SMOKE:
            if ( --aux[ i ] == 0 )
                return become( i, t == STEAM && ( r & 3 ) == 0 ? WATER : EMPTY ), 1;
            rises( i, r >> 10, 1 );
            return 1;
        case PLANT: {
            int j = i + around[ r & 7 ], g = i + grow[ r >> 3 & 7 ];
            uint8_t u = kind[ g ];
            if ( kind[ j ] != WATER || ( u != EMPTY && u != WATER ) )
                return 0;
            int twigs = 0;
            for ( int n = 0; n < 8; n++ )
                twigs += kind[ g + around[ n ] ] == PLANT;
            if ( twigs > 2 )
                return 0;
            if ( ( r >> 6 & 3 ) == 0 ) {  // (one such look in four: it is seen to grow)
                if ( u == EMPTY )
                    become( j, EMPTY );  // the water is drunk; grown into water, that water is what it was made of
                become( g, PLANT );
            }
            return 1;
        }
        case ICE: {
            int j = i + around[ r & 7 ];
            if ( kind[ j ] != WATER )
                return 0;
            if ( ( r >> 3 & 7 ) == 0 )
                become( j, ICE );
            return 1;
        }
        case SEED: return seed( i, r );  // (the more things with more to them than a line: below)
        case BUG: return bug( i, r );
        case NITRO: return nitro( i, r );
        case ROCKET: return rocket( i, r );
        }
        return 0;
    }

    // ---- the more things ----
    // What a seed, a bug, nitro and a rocket do at their step, each -> as act(). Not in act() itself: with them there
    // every cell's step paid for what theirs set up, and a screen of plant, of ice or of batteries, which look at one
    // cell beside them and are done, took half as long again on the Mac (0.036 ms a step to 0.055).
    int seed( int i, uint32_t r ) {
        if ( go && falls( i, WEIGHT[ SEED ], r ) )
            return 1;
        int j = i + around[ r >> 4 & 7 ];  // where it lies: water beside it, and it is a plant (one such look in four), the water drunk
        if ( kind[ j ] != WATER )
            return 0;
        if ( ( r >> 7 & 3 ) == 0 )
            become( j, EMPTY ), become( i, PLANT );
        return 1;
    }
    int bug( int i, uint32_t r ) {  // its own byte: the way it walks along the level, in the low bit
        int j = i + around[ r >> 4 & 7 ];  // one of the cells beside it, a step: plant there, and it eats it (below)
        if ( kind[ j ] != PLANT ) {
            if ( go && GIVES[ kind[ i + P ] ] < WEIGHT[ BUG ] )  // nothing under it: with plant beside it it holds on to that (so it climbs what it eats, a twig as well)
                for ( int a : around )
                    if ( kind[ i + a ] == PLANT )
                        return 1;
            if ( go && falls( i, WEIGHT[ BUG ], r ) )
                return 1;
            // ponytail: a bug is never at rest, so the app does not sleep while there is one on the screen (as with a
            // battery): thirty steps a second for one red dot. If that costs the board: let it stand still at times.
            if ( ( r >> 17 ) % BUG_SLOW )
                return 1;
            if ( ( r >> 27 ) == 0 )
                aux[ i ] ^= 1;  // about, now and then
            j = i + ( P ? ( aux[ i ] & 1 ? L : -L ) : around[ r >> 24 & 7 ] );  // the cell it walks to (lying flat: any way). Plant in its way: it eats that
            if ( kind[ j ] != PLANT ) {
                if ( kind[ j ] == EMPTY )
                    swap( i, j );  // (off a ledge: it falls at its next step)
                else if ( P && kind[ j - P ] == EMPTY )
                    swap( i, j - P );  // up a step
                else
                    aux[ i ] ^= 1;  // the way is shut: about
                return 1;
            }
        }
        become( j, ( r >> 7 ) % BUG_BREEDS == 0 ? BUG : ( r >> 12 ) % BUG_SEEDS == 0 ? SEED : EMPTY );  // it eats its way into the plant's place; where it was lies nothing, a seed, or a bug more
        return swap( i, j ), 1;
    }
    int nitro( int i, uint32_t r ) {  // its own byte: lit in the top bit (as gunpowder's), under it the cells it has fallen through air
        if ( aux[ i ] & 0x80 )
            return blast( i, r ), 1;
        if ( !go )
            return 0;
        if ( kind[ i + P ] == EMPTY ) {  // air under it: it falls through it as falls() would have it, and the cells are counted
            int j = i + P, cells = 1;
            for ( ; cells < fall && kind[ j + P ] == EMPTY; cells++ )
                j += P;
            aux[ i ] = uint8_t( aux[ i ] + cells < 0x7F ? aux[ i ] + cells : 0x7F );
            return swap( i, j ), 1;
        }
        if ( aux[ i ] >= NITRO_DROP )
            return blast( i, r ), 1;  // it lands
        aux[ i ] = 0;
        return flows( i, WEIGHT[ NITRO ], r );
    }
    int rocket( int i, uint32_t r ) {  // its own byte: lit in the top bit, under it the cells it still flies
        if ( !( aux[ i ] & 0x80 ) )
            return 0;
        const int up = P ? -P : -S;  // (lying flat: up the picture)
        if ( kind[ i + up ] == ROCKET )
            return kindle( i + up, r ), 1;  // the one over it goes first
        changed = true;  // (it twinkles)
        int rose = 0;
        for ( ; rose < ROCKET_FAST && ( aux[ i ] & 0x7F ) && GIVES[ kind[ i + up ] ] != 255; rose++, i += up ) {
            aux[ i ]--;
            swap( i, i + up );
            if ( kind[ i ] == EMPTY )
                become( i, FIRE, 6 );  // a flame where it was
        }
        if ( rose )
            return 1;
        become( i, FIRE );  // spent, or under a roof: it bursts
        for ( int n = 0; n < 8; n++ )
            kindle( i + around[ n ], r >> ( 2 * n ) );
        for ( int n = 0; n < ROCKET_STARS; n++ ) {  // each grain one of the eight ways, as far as the dice say and the way is clear: a star, and none of it through a wall
            uint32_t q = rnd( );
            int j = i, way = around[ q & 7 ];
            for ( int far = 1 + int( ( q >> 3 ) % ROCKET_SPREAD ); far > 0 && kind[ j + way ] == EMPTY; far-- )
                j += way;
            if ( j != i )
                become( j, SAND, int( r % HUES ) );
        }
        return 1;
    }

    // Down if what is there gives way: straight (through air as far as `fall` cells), else to one side of
    // down or the other, whichever the dice say first -> whether it moved.
    bool lets( int j, uint8_t t ) const {  // cell j lets a thing of kind t through to its other side: an open gate anything, a mesh what is liquid or a gas
        return ( kind[ j ] == GATE && ( aux[ j ] & 1 ) ) || ( kind[ j ] == MESH && ( LIQUID[ t ] || AIRY[ t ] ) );
    }
    bool falls( int i, uint8_t w, uint32_t r ) {
        int j = i + P;
        while ( lets( j, kind[ i ] ) )
            j += P;
        if ( GIVES[ kind[ j ] ] < w ) {
            if ( kind[ j ] == EMPTY )
                for ( int n = 1; n < fall && kind[ j + P ] == EMPTY; n++ )
                    j += P;
            return swap( i, j ), true;
        }
        int a = r & 1 ? A : B, b = r & 1 ? B : A;
        if ( GIVES[ kind[ i + a ] ] < w )
            return swap( i, i + a ), true;
        if ( GIVES[ kind[ i + b ] ] < w )
            return swap( i, i + b ), true;
        return false;
    }

    // A liquid: as falls(), and else along its level, both ways at once, as far as the way is clear, to the
    // nearest place where it can drop, and into that. Never along the level only: that is what lets a pool rest.
    bool flows( int i, uint8_t w, uint32_t r ) {
        if ( falls( i, w, r ) )
            return true;
        int side = r & 2 ? L : -L, a = i, b = i;
        while ( a || b ) {
            if ( a ) {
                a += side;
                if ( GIVES[ kind[ a ] ] >= w )
                    a = 0;
                else if ( GIVES[ kind[ a + P ] ] < w )
                    return swap( i, a + P ), true;
                else if ( lets( a + P, kind[ i ] ) )
                    return swap( i, a ), true;  // (over a mesh, or an open gate: it goes through at its next step)
            }
            if ( b ) {
                b -= side;
                if ( GIVES[ kind[ b ] ] >= w )
                    b = 0;
                else if ( GIVES[ kind[ b + P ] ] < w )
                    return swap( i, b + P ), true;
                else if ( lets( b + P, kind[ i ] ) )
                    return swap( i, b ), true;
            }
        }
        return false;
    }

    // What is lighter than air goes up, into air or through a liquid, a little to either side now and then;
    // under a roof it spreads along it. `slow`: it moves only at steps where the dice have none of these bits.
    bool rises( int i, uint32_t r, uint32_t slow ) {  // -> whether it moved
        if ( !P || ( r & slow ) )
            return false;
        int way = r >> 2 & 3, j = i - ( way < 2 ? P : way == 2 ? A : B );
        while ( way < 2 && lets( j, kind[ i ] ) )
            j -= P;
        uint8_t g = GIVES[ kind[ j ] ];
        if ( g == 255 || g <= WEIGHT[ STEAM ] ) {
            j = i + ( r & 16 ? L : -L );
            if ( kind[ j ] != EMPTY )
                return false;
        }
        return swap( i, j ), true;
    }
};

// ---- a touch ----
// What a touch pours in one step, along the way from where the pointer was to where it is -> how many cells
// were made. The bright things (sand, fire, lava) come as `grains` scattered within `reach` of the way, since
// there may only be so many; the rest as a round brush of that reach drawn along it, a liquid as half of the
// brush's cells at a time, so that it comes as a stream; a solid (rock, plant, ice) also where a fluid is, in
// its place. EMPTY is the eraser: one cell wider, and it takes whatever is there. `over`: the hand's own brush,
// which draws over whatever is under it, rock and machines too (Kevin, 2026-12-13: "drawing things should
// overwrite whats under them"); a source's pour does not, it needs room.
inline int pourAlong( World& w, int x0, int y0, int x1, int y1, uint8_t what, int reach, int grains, int hue = 0, bool over = false ) {
    int made = 0;
    if ( BRIGHT[ what ] ) {
        for ( int n = 0; n < grains; n++ ) {
            double t = ( w.rnd( ) & 1023 ) / 1023.0;
            int x = int( lround( x0 + ( x1 - x0 ) * t ) ) + int( w.rnd( ) % ( 2 * reach + 1 ) ) - reach;
            int y = int( lround( y0 + ( y1 - y0 ) * t ) ) + int( w.rnd( ) % ( 2 * reach + 1 ) ) - reach;
            made += over ? w.over( x, y, what, what == SAND ? hue : -1 ) : w.put( x, y, what, what == SAND ? hue : -1 );
        }
        return made;
    }
    bool liquid = GIVES[ what ] != 255 || LOOSE[ what ];  // (and gunpowder, which is grains: poured, not built)
    int far = what == EMPTY ? reach + 1 : reach, steps = abs( x1 - x0 ) > abs( y1 - y0 ) ? abs( x1 - x0 ) : abs( y1 - y0 );
    for ( int n = 0; n <= steps; n++ ) {
        int cx = steps ? x0 + int( lround( double( x1 - x0 ) * n / steps ) ) : x0, cy = steps ? y0 + int( lround( double( y1 - y0 ) * n / steps ) ) : y0;
        for ( int oy = -far; oy <= far; oy++ ) {
            for ( int ox = -far; ox <= far; ox++ ) {
                if ( ox * ox + oy * oy > far * far + far )
                    continue;  // (round: the corners of the square left out)
                if ( what == EMPTY )
                    w.erase( cx + ox, cy + oy );
                else if ( !liquid )
                    made += over ? w.over( cx + ox, cy + oy, what ) : w.set( cx + ox, cy + oy, what );
                else if ( w.rnd( ) & 1 )
                    made += over ? w.over( cx + ox, cy + oy, what ) : w.put( cx + ox, cy + oy, what );
            }
        }
    }
    return made;
}

// ---- sources ----
// A source stays where a touch planted it and pours its thing by itself, at one of three speeds: a drip, a
// trickle, a gush. One of the eraser is a drain: it takes what comes to it, so a source over a drain runs for
// good. There are never more than SOURCES_MOST (the oldest goes); a new one takes the place of one it is
// planted on; the eraser's brush takes them away, and so does clearing. (Kevin, 2026-12-13: "add source as one
// of the brushes with a speed setting".)
struct Source {
    int x, y;
    uint8_t what, speed;
};
// What a source can be of: what pours, rises or burns away, and the eraser (a drain). Of anything else, rock, ice,
// a plant, a machine, a source would be one cell of it for ever: with the source brush chosen a touch of those
// draws as the brush does (Kevin, 2026-12-13: "sources that don't make sense should just act like brush").
inline bool pours( uint8_t what ) { return what == EMPTY || LOOSE[ what ] || AIRY[ what ]; }
const int SPEEDS = 3, SOURCES_MOST = 12;
const int SOURCE_EVERY[ SPEEDS ] = { 4, 1, 1 }, SOURCE_REACH[ SPEEDS ] = { 0, 0, 1 }, SOURCE_GRAINS[ SPEEDS ] = { 1, 1, 3 };  // the steps between its pours; each pour as a brush of this reach, of so many grains

inline void dropSources( std::vector<Source>& sources, int x, int y, int far ) {  // those within `far` of a place, gone
    for ( size_t n = sources.size( ); n-- > 0; )
        if ( abs( sources[ n ].x - x ) <= far && abs( sources[ n ].y - y ) <= far )
            sources.erase( sources.begin( ) + n );
}
inline bool plantSource( std::vector<Source>& sources, const World& w, int x, int y, uint8_t what, int speed ) {  // -> whether there is one there now (not in a wall)
    if ( w.at( x, y ) == WALL )
        return false;
    dropSources( sources, x, y, 2 );
    if ( int( sources.size( ) ) >= SOURCES_MOST )
        sources.erase( sources.begin( ) );
    sources.push_back( { x, y, what, uint8_t( speed ) } );
    return true;
}
inline int runSources( World& w, const std::vector<Source>& sources, unsigned step, int hue ) {  // what they pour in the app's step-th step -> how many cells were made
    int made = 0;
    for ( const Source& s : sources )
        if ( step % SOURCE_EVERY[ s.speed ] == 0 )
            made += pourAlong( w, s.x, s.y, s.x, s.y, s.what, SOURCE_REACH[ s.speed ], SOURCE_GRAINS[ s.speed ], hue );
    return made;
}

// ---- the tilt sensor ----
// Its file's text, "x y z n" (which way things fall, in g, in the screen's axes; the shakes counted) -> whether
// it read as that. One caught half written does not.
inline bool tiltParse( const char* text, double v[ 3 ], long* shakes ) { return sscanf( text, "%lf %lf %lf %ld", &v[ 0 ], &v[ 1 ], &v[ 2 ], shakes ) == 4; }

// ITS NUMBERS, TO BE TUNED ON THE PANEL. Kevin, 2026-12-26: "make the deadzone in the sand game basically nothign and
// use finer steps with the accelerometer and use the gyro to twist and stuff". None of the five has met the chip:
// they are from memory of its data sheet (an MPU-9250: a reading wobbles by about 0.01 g, its gyro at rest reads up
// to 5 degrees a second off nothing) and from the one reading of it lying on the desk that was written down (+0.04 -0.03
// g along the screen, 2026-12: its own offset, or the desk's lean). No number here takes that offset off.
// Tried on the Mac with made-up readings of a still panel through sand.cpp's own look and step, a heap at rest, two
// minutes: with a wobble of 0.006 to 0.012 g an axis not a cell moves lying flat or upright; at the edge of flat
// (0.025 g) none up to 0.010, 200 cell changes at 0.012. At 0.02 g it breaks down everywhere: NOISE is then too
// small. With the readings taken as they come (no steady()): 7000 cell changes lying flat at 0.012. And lying as
// the desk's reading above says, the heap creeps to a corner in a minute and a half and rests there.
const double FLAT = 0.03;      // g along the screen under which the panel is lying flat and nothing falls: 2 degrees of tilt (it was 0.25, 15 degrees). Sand that creeps to one side on a level desk: this is too small for the chip's offset
const double NOISE = 0.02;     // g: more than a reading wobbles by with the panel held still. A tilt to the side of one of the eight ways by less than this is that way; a tilt gone on by this wakes a world at rest; a reading twice this from the last is a move, not a wobble
const double SMOOTH = 0.2;     // the share a new reading has in the tilt as it is held, 25 readings a second (steady()): a wobble comes out a third as big, and a slow lean is followed a fifth of a second behind. 1: every reading as it comes
const double SPIN_STILL = 15;  // degrees a second about the axis through the screen under which the panel is not being twisted (a gyro at rest, and a hand holding it)
const double SWIRL = 1;        // how far the sand goes round for the panel's turn. 1: it stays where it was while the panel turns under it; 2: twice as far. NEGATIVE if on the panel it goes round WITH the twist (the gyro's sign has not been seen there)

// A reading of the tilt along the screen (g to the right, g down the picture) taken into the tilt as it is held: a
// share of it (SMOOTH), so that what the chip's wobble makes of a still panel is next to nothing. But one far from
// what is held, when the one before it was far too (a panel turned in the hand), at once and whole: the sand is one
// look behind the hand, not a fifth of a second. One far reading alone is taken as a near one: lying flat, a single
// wild reading taken whole is a tilt, and every heap's face went a cell (seen in the try on the Mac, below).
struct Held {
    double x = 0, y = 0;
    bool far = false;  // the last reading was far from it
};
inline void steady( Held& held, double x, double y ) {
    bool far = hypot( x - held.x, y - held.y ) > 2 * NOISE;
    double share = far && held.far ? 1 : SMOOTH;
    held.x += share * ( x - held.x ), held.y += share * ( y - held.y ), held.far = far;
}

// The tilt along the screen as it is held (steady()) and the down the world has now -> the eighth of a turn down
// is at or past, the cells a step to fall, and how far past it towards the next eighth (World::lean's three).
//   - Under FLAT nothing falls. Flat is left at FLAT and come back to at half of it, so a reading that wobbles at
//     the edge does not flap.
//   - The fall is as steep as the tilt: FALL cells a step upright, a tenth of that at a tenth of a g (it was 1, 2
//     or 3 cells). A panel lying nearly flat lets the sand creep.
//   - Within NOISE g to the side of an eighth it is that eighth (it was within 4 degrees, whatever the tilt): a
//     degree with the panel upright, and all there is to tell with it nearly flat, where the reading's wobble is as
//     big as the tilt and what lies against a wall would crawl to and fro.
//   - Else between two eighths, by the slope and not the angle: a step takes the one way or the other (World::
//     step()), so what falls goes sideways as the tangent of the angle from the nearer straight way. (By the angle,
//     20 degrees off straight down fell as 24.)
// (desk/sand.py's down_of, the stand-in, still has the numbers of before.)
struct Down {
    int k;
    double fall, part;
};
inline Down downOf( double x, double y, int k ) {
    double m = hypot( x, y );
    if ( m < ( k < 0 ? FLAT : FLAT / 2 ) )
        return { NOWHERE, FALL, 0 };
    double fall = FALL * ( m < 1 ? m : 1 );
    double a = fmod( atan2( y, x ) / ( M_PI / 4 ) + 8, 8 );  // in eighths of a turn, 0 to 8
    if ( m * fabs( sin( ( a - round( a ) ) * M_PI / 4 ) ) < NOISE )
        return { int( lround( a ) ) % 8, fall, 0 };
    double past = ( a - int( a ) ) * M_PI / 4;  // the angle past the eighth it is at
    return { int( a ), fall, int( a ) % 2 ? 1 - tan( M_PI / 4 - past ) : tan( past ) };  // (from a straight way towards a slanting one, or from a slanting one towards the next straight one)
}

// Whether the tilt as it is held has gone on from where it last woke the world (`from`, which is then this one) by
// more than a wobble: what lay at rest may run again. Against the tilt at the last waking, not against the last
// look's: a panel leant over slowly moves a little at every look and a long way in all. (Before, a change of a tenth
// of the way to the next eighth from one look to the next: a slow lean never woke it.)
inline bool tilted( double from[ 2 ], double x, double y ) {
    if ( hypot( x - from[ 0 ], y - from[ 1 ] ) <= NOISE )
        return false;
    return from[ 0 ] = x, from[ 1 ] = y, true;
}

// The gyro: Hubba's `motion` file (../toy.h: a line a thing, its name first) has the line "spin X Y Z" when the chip
// has one (an MPU; not the LSM6s): how fast the panel turns about the picture's axes, degrees a second, z the axis
// out of the screen towards you. -> whether the text has it. A chip Hubba calls odd (it reads nothing like a thing
// at rest: ../tilt.h) is not believed.
inline bool spinParse( const char* text, double spin[ 3 ] ) {
    const char* at = strstr( text, "\nspin " );
    return at && !strstr( text, "\nodd" ) && sscanf( at, "\nspin %lf %lf %lf", &spin[ 0 ], &spin[ 1 ], &spin[ 2 ] ) == 3;
}

// The rate of turn about the axis out of the screen, degrees a second (as ../tilt.h gives it, a positive one is the
// panel turned anticlockwise as you look at it), over a step of so many seconds -> the angle for World::twist():
// the sand the other way, as if it stayed behind. Under SPIN_STILL: none, or a gyro's own offset would stir for ever.
// ponytail: the chip reads to 250 degrees a second as it wakes, and no more: a flick faster than that counts as 250.
inline double twistOf( double spin, double seconds ) { return fabs( spin ) < SPIN_STILL ? 0 : SWIRL * spin * seconds * M_PI / 180; }

// Whether a shake is to be answered, the count now reading n. `seen` is { the count that is believed, one read
// once and waiting } (NO_COUNT: none): a count is believed when it has been read twice, since the file caught
// half written reads as another number. The first count, and one gone down (Hubba begun again), are only taken.
const long NO_COUNT = LONG_MIN;
inline bool shaken( long seen[ 2 ], long n ) {
    if ( n == seen[ 0 ] ) {
        seen[ 1 ] = NO_COUNT;
        return false;
    }
    if ( n != seen[ 1 ] ) {
        seen[ 1 ] = n;
        return false;
    }
    bool more = seen[ 0 ] != NO_COUNT && n > seen[ 0 ];
    seen[ 0 ] = n, seen[ 1 ] = NO_COUNT;
    return more;
}

}  // namespace sand
