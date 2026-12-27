// Cellular automata for the show patterns: Life, rock-paper-scissors and relatives, one cell
// per pixel, with the panel's edges joined (a torus). Each starts from a fresh random
// position and starts again once it has settled. Pure C++ so the host check can run them.
#pragma once
#include <initializer_list>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "pixels.h"

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("O3") // the firmware is built for size, and these loops are its slowest part
#endif

namespace ca {

using px::H;
using px::W;
constexpr int N = W * H;

// ---- knobs ----
// What used to be numbers written into the code below. Each is an item of the menu (menu.h,
// which says what it does and how far it goes), so it can be changed while the panel runs:
// with the arrow keys, by name over serial, or by the slide pot. The values here are the
// defaults. What differs between the kinds of spirals is in KINDS, further down.
struct Knobs {
  // every automaton
  int restart_after = 12000; // generations before a fresh start, settled or not (0: never)
  int settled_s = 10;        // how long a settled picture stays before the fresh start (0: for good)
  int settled_change = 2;    // tenths of a percent: with less of the picture than this doing anything new in that
                             // time, it has settled too (NothingNew, below). 0: only a count that repeats says so
  int tint = -1;             // where on the colour wheel a start's colours begin (-1: somewhere new each start)
  int tint_drift = 0;        // the wheel turns this many of its 256 steps every 256 generations
  int frame_gens = 4;        // most generations worked out before a picture is shown
  int frame_work_ms = 20;    // ...and a frame takes on no more once it has worked this long
  // life
  int life_born = 1 << 3, life_stays = 1 << 2 | 1 << 3; // bit n: with n live neighbours
  int life_start = -1;                                  // which of seed_life's five (-1: any)
  int life_soup = 30, life_mirror = 40;                 // live cells in a hundred, in the two soups
  int life_sparks = 0;                                  // cells switched on at random each generation...
  int life_spark_every = 0;                             // ...or, if not 0, once in this many tenths of a second
  int life_white = 2, life_hue_step = 2, life_hue_ages = 85; // the colour of a cell by its age
  // rock-paper-scissors
  int rps_colours = 3, rps_seeds = 4;
  int rps_seed_every = 0;            // the seeds go in every generation (0), or once in this many tenths of a second
  int rps_reach = -1;                // how many colours ahead eat a colour (-1: half the ring)
  int rps_need = 3, rps_spread = 2;  // eaters a cell must have round it: need, plus 0 to spread at random
  // Brian's Brain
  int brain_fires = 1 << 2; // bit n: a ready cell fires with n firing neighbours
  int brain_rest = 1;       // generations a cell rests after firing
  int brain_soup = 10, brain_sparks = 0;
  int brain_spark_every = 0; // as life_spark_every
  // Langton's ants
  int ants = 0; // 0: two to four, drawn at each start
  int ant_steps = 40;
  // 1-D rules
  int rule = -1;       // -1: one of GOOD at each start
  int rule_start = -1; // 0 one cell, 1 a random row, -1 either
  int rule_screens = 4, rule_hue = 1;
  // spirals, whatever the kind
  int swirl_score = 6;                         // how steadily a cell must have been moving on to count as spiral
  int change_after = 200, change_spread = 400; // generations between the mood's changes: after, plus 0 to spread
  int maps_slower = 3;                         // with the maps, this many times as long between changes
  int noise_most = 3;                          // a wandering fill is 1 to this
  int share_from = 4, share_to = 8;            // a wandering spiral share is one n-th of the picture: n from, to
  int map_space = 40, map_time = 1200;         // the maps' blobs: pixels across, generations to become something else
  int map_turn = 6;                            // how little MAP_TURN turns the wheel (see paint_overlaid)
  int band_thin = 12, band_wide = 64;          // the band widths MAP_WIDTH runs between
  int map_cut = 100, map_gain = 3;             // a map's white and dark are nil below cut, and rise this steeply above
  // forest fire
  int forest_growth = 25;    // of 10000 bare cells, this many sprout a tree each generation
  int forest_lightning = 4;  // of a million trees, this many are struck each generation
  int forest_spread = 80;    // a tree catches from each neighbour alight this often, in a hundred
  int forest_sides = 1;      // 0: fire crosses to the four neighbours, 1: to all eight
  // fish and sharks
  int fish_breed = 3;    // generations between a fish's young
  int shark_breed = 9;   // ...and a shark's
  int shark_starve = 4;  // generations a shark lasts on one fish
  int sea_fish = 30, sea_sharks = 3; // of a hundred cells at a start
  int sea_restock = 60;  // how many are put back when either kind has died out
  // sandpile
  int sand_grains = 6;   // dropped each generation
  int sand_sweeps = 3;   // times a generation every pile of four or more topples
  int sand_drops = -1;   // where: 0 the middle, 1 a few places, 2 anywhere, -1 one of the first two at each start
  int sand_places = 0;   // how many places "a few" is (0: two to five)
  // crystal
  int crystal_stick = 35;    // a wanderer touching the crystal joins it this often, in a hundred
  int crystal_walkers = 1500;
  int crystal_steps = 3;     // steps every wanderer takes in a generation
  int crystal_seeds = -1;    // what it grows from: 0 the middle, 1 a few specks, 2 the floor, -1 one of those
  int crystal_fill = 30;     // it stops growing with this much of the picture taken, in a hundred
  int crystal_hue = 48;      // cells that join before the colour moves a step round the wheel
  int crystal_dust = 30;     // how bright the wanderers are drawn (0: not at all)
  // phase swirls
  int phase_coupling = 150; // how hard a cell is pulled towards its neighbours' phase
  int phase_lag = 32;       // ...or rather towards this far behind it, of the 256 in a turn
  int phase_turn = 300;     // every cell's own pace: 65536ths of a turn a generation
  int phase_spread = 0;     // how far the cells' own paces differ
  int phase_noise = 0;      // a random push every generation
  int phase_colours = 1;    // turns of the colour wheel to a turn of the phase
  int phase_dark = 160;     // how dark the dark band on each colour's turn is
  // generations
  int gen_rule = -1;                              // which of GEN_RULES (-1: one of them at each start; N_GEN_RULES: the three below)
  int gen_stays = 1 << 3 | 1 << 4 | 1 << 5, gen_born = 1 << 2, gen_states = 4;
  int gen_start = -1;                             // 0 soup everywhere, 1 a patch of it, 2 a few specks, -1 as the rule likes
  int gen_soup = 25, gen_sparks = 0, gen_spark_every = 0;
};
inline Knobs knobs;
inline uint32_t settled_ms() { return knobs.settled_s * 1000u; }

// Seeds and sparks go in with every generation, which at 60 generations a second is a lot of
// them. Their "every" knobs thin that out to once in so many tenths of a second, by the
// clock (now_ms: the time advance() was last given), whatever the speed.
inline uint32_t now_ms;
inline bool batch_due(int every, uint32_t &last) {
  if (every <= 0) return true;
  if (now_ms - last < (uint32_t)every * 100u) return false;
  return last = now_ms, true;
}

inline uint32_t rng = 0x9E3779B9; // main.cpp reseeds this from the hardware generator at start-up
inline uint32_t rnd() { return rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5; }
inline int rnd(int n) { return rnd() % (n > 0 ? n : 1); } // 0..n-1 (a knob may hand it 0: then 0)

inline uint8_t grid[2][N];
inline uint8_t *cell = grid[0], *next = grid[1]; // this generation, and the one being worked out

// What a start chose for this run.
inline uint8_t tint;     // where on the colour wheel its colours begin
inline uint8_t rule;     // RULES: the 1-D rule number
inline uint32_t age;     // generations since the start
inline uint32_t lit;     // ANTS: cells switched on
struct Ant {
  int x, y, dir;
};
constexpr int MOST_ANTS = 255; // (a cell holds its ant's number, from 1)
inline Ant ants[MOST_ANTS];
inline int n_ants;
inline uint32_t generations; // every generation since power-up, for the speed readout
inline bool afresh;          // set this, and the pattern showing starts again at its next generation
inline int showing = -1;     // the pattern the cells belong to, or -1: the next generation is a fresh start

// How many of the 8 neighbours of the cell in column x of the row evolve() is on pass `is`
// (4, without the diagonals).
// (evolve() below sets the three rows once a row, which is a good part of a generation's work
// saved: this runs for every cell.)
inline const uint8_t *above_row, *this_row, *below_row;
template <typename F> int around(int x, F is, bool diagonals = true) {
  const int l = x ? x - 1 : W - 1, r = x < W - 1 ? x + 1 : 0;
  int n = is(above_row[x]) + is(this_row[l]) + is(this_row[r]) + is(below_row[x]);
  if (diagonals) n += is(above_row[l]) + is(above_row[r]) + is(below_row[l]) + is(below_row[r]);
  return n;
}

// One generation: every cell becomes rule(x, y, its value). Returns how many are then non-zero.
template <typename F> int evolve(F rule) {
  int live = 0;
  for (int y = 0, i = 0; y < H; y++) {
    above_row = cell + (y ? y - 1 : H - 1) * W, this_row = cell + y * W, below_row = cell + (y < H - 1 ? y + 1 : 0) * W;
    for (int x = 0; x < W; x++, i++) live += (next[i] = rule(x, y, cell[i])) != 0;
  }
  uint8_t *const was = cell;
  cell = next, next = was;
  return live;
}

// Marks every cell at the middle of a one-colour square 2r+1 across, edges joined: one bit a
// cell in in_flat. One pass along the rows and one down the columns, whatever r is. Testing
// each cell's square outright took over 100 ms a generation on the panel once pictures got
// smooth, because there most cells pass most of the test.
inline uint8_t in_flat[(N + 7) / 8];
inline void mark_flat(int r) {
  static uint8_t run[W]; // per column: the rows in a row, ending here, whose span is one colour, the same one
  static bool span[W];   // this row: are the cells x-r..x+r one colour?
  const int need = 2 * r + 1;
  memset(in_flat, 0, sizeof in_flat), memset(run, 0, sizeof run);
  for (int yy = 0; yy < H + 2 * r; yy++) { // 2r past the end, for squares that cross the join
    const int y = yy % H;
    const uint8_t *const row = cell + y * W, *const above = cell + (y ? y - 1 : H - 1) * W;
    for (int xx = 0, same = 0; xx < W + 2 * r; xx++) { // and likewise along the row
      const int x = xx % W;
      same = xx && row[x] == row[x ? x - 1 : W - 1] ? same + 1 : 1;
      if (xx >= 2 * r) span[(xx - r) % W] = same >= need;
    }
    for (int x = 0; x < W; x++) {
      run[x] = !span[x] ? 0 : yy && run[x] && row[x] == above[x] ? run[x] + (run[x] < 255) : 1;
      if (run[x] >= need) {
        const int i = (yy - r) % H * W + x;
        in_flat[i >> 3] |= 1 << (i & 7);
      }
    }
  }
}

// SPIRALS: a ring of colours, each eaten by the next. A cell moves on a colour when a
// neighbour is 1 to `reach` colours ahead of it. Left alone, spirals take over the picture
// and then turn in place for ever. Two things keep it changing, both all the time rather
// than in turns:
//  - The spirals may cover only so much of the picture (spiral_cells), a quarter at most. `swirl` scores how steadily each
//    cell has been moving on: +1 for a move, -1 for a pause, so slower spirals score too (a
//    score that reset on a pause bred spirals that pause just often enough). A cell scoring
//    6 (the swirl score knob) or more is spiral. When there are too many, the highest scorers, which
//    are the oldest spiral, turn to noise.
//  - A one-colour area fills with noise once it is 2 * fill + 1 cells across (0: never).
//
// How it looks depends on a handful of numbers, the mood, and the mood wanders: every 10 to
// 30 seconds one of them changes, so the picture drifts from one kind of pattern to another
// without ever stopping to switch. Only some pairings of colours, reach and neighbours make
// patterns (too little reach and noise never gets going, too much and it only boils), so
// those three come together from LOOKS.
struct Look {
  uint8_t colours, reach, diagonals; // diagonals 0: four neighbours. 1: all eight
};
constexpr Look LOOKS[] = {
    {12, 1, 0}, // tight diamond spirals
    {12, 2, 0}, // small zigzags
    {16, 2, 0}, // broad diamond spirals
    {12, 1, 1}, // square mazes
    {16, 1, 1}, // big square spirals
    {24, 1, 1}, // giant bands
    {24, 2, 1}, // speckled clouds
    {32, 2, 1}, // smooth clouds
};
constexpr int N_LOOKS = sizeof LOOKS / sizeof *LOOKS, MOST_COLOURS = 255; // (no look has over 32: the rest are the colours knob's)

// The menu offers a few spiral patterns, the same automaton with its mood kept differently.
// Every number here is a knob too (menu.h), with a value of its own for each kind.
struct Kind {
  int looks;             // the LOOKS its mood may wander over: bit n for LOOKS[n]
  int white, white_step; // its paleness wanders over white plus 0, 1 or 2 steps
  int dark, dark_step;   // likewise its dark bands
  int white_bands;       // 1: the paleness lies in two bands between the dark ones, not on every colour
  int width;             // how far a band reaches round the wheel from its middle: 64 is to the next band's
                         // middle, so every colour is shaded a little; less leaves pure colour between bands.
                         // -1: as the width map has it, from place to place (without the maps, 64)
  int overlay;           // 1: the mood differs from place to place (see the maps below)
  // What is held. A part of the mood that is given here stops wandering; -1 lets it wander.
  int look = -1;                       // which of LOOKS
  int colours = -1, reach = -1;        // ...or its three numbers one by one, over whatever look is in force:
  int neighbours = -1;                 // any pairing at all, the many that make nothing included. 0: four, 1: all eight
  int share = -1;                      // how much of the picture may be spiral, in percent
  int noise = -1;                      // one-colour areas fill with noise from 2 * noise + 1 cells across (0: never)
  int hold_white = -1, hold_dark = -1; // how far the white and the dark bands go, 0..255
  int heat = 0;                        // of 256 cells that could move on a colour, how many hesitate. A little turns
                                       // tight spirals into broad ragged bands; a lot melts them
};
constexpr Kind KIND_DEFAULTS[] = {
    {0xFF, 0, 60, 0, 100, 0, 64, 0},    // SPIRALS: one mood for the whole picture, wandering
    {0xFF, 150, 50, 120, 50, 1, -1, 1}, // PATCHWORK: every variation at once, each in its own place
    {0x18, 0, 60, 0, 100, 0, 64, 0},    // SQUARES: the eight-neighbour looks with 12 or 16 colours, which
                                        // make squares where the four-neighbour ones make diamonds
    {0xFF, 0, 110, 0, 100, 1, 64, 0},   // SPIRALS_WHITE: every look; bands of the wheel go nearly white
    {0xFF, 150, 50, 0, 110, 1, 16, 0},  // VIVID: thin white and dark bands, full colour everywhere between
};
constexpr int N_KINDS = sizeof KIND_DEFAULTS / sizeof *KIND_DEFAULTS;
inline Kind KINDS[N_KINDS] = {KIND_DEFAULTS[0], KIND_DEFAULTS[1], KIND_DEFAULTS[2], KIND_DEFAULTS[3], KIND_DEFAULTS[4]};
inline int kind_of(int pattern) { // which of KINDS a pattern is, or -1
  return pattern == px::SPIRALS ? 0 : pattern >= px::PATCHWORK && pattern <= px::VIVID ? pattern - px::PATCHWORK + 1 : -1;
}
struct Mood {
  int colours = 12, reach = 1, diagonals = 0;
  int fill = 2;             // one-colour areas fill with noise from 2 * fill + 1 cells across
  int spiral_cells = N / 4; // how many cells may be spiral: left to wander, never over a quarter of them
  int width = 64;           // how far the palette's bands reach (Kind::width)
  int white = 0, dark = 0;  // the palette: round the wheel lie two dark bands and, between them, two
                            // whitish ones. These say how far each goes: 0 not at all, 255 all the way
  int white_to = 0, dark_to = 0; // ...which creep towards these, a step a generation
  int change_in = 0;        // generations until the next change
  int heat = 0;             // of 256 cells that could move on a colour, how many hesitate (Kind::heat)
  const Kind *kind = KINDS; // what the mood is kept to
  uint32_t age = 0;         // generations since the start
};
inline Mood mood;

// ---- maps: for kinds with `overlay`, some of the mood differs from place to place ----
// Each map is smooth noise of the kind Perlin's is: random values at points SPACE pixels and
// TIME generations apart, blended between, so it has blobs some 40 pixels across that drift
// and reshape over a minute or two (patchwork runs about 12 generations a second), slowly
// enough for each place to be looked at before it becomes something else. The maps are kept at one value per 8 x 8 pixels.
//   MAP_TURN:  how far round the colour wheel a place is turned (so the bands fall on other colours)
//   MAP_WHITE, MAP_DARK: how strong the white and the dark bands are there. Over about half
//              the picture each is nil, so there are places of plain rainbow, of white-banded
//              and pale colour, of dark-banded "neon", and of both
//   MAP_WIDTH: how wide the bands are there: thin lines with pure colour between, up to
//              bands that shade every colour (washed out where white is strong)
//   MAP_RULE:  which of the looks with this many colours runs there (diamonds, zigzags, squares...)
// So what were separate menu patterns for a while are all here at once, each in its own
// drifting part of the picture.
enum { MAP_TURN, MAP_WHITE, MAP_DARK, MAP_WIDTH, MAP_RULE, N_MAPS };
constexpr int MW = W / 8 + 1, MH = H / 8 + 2; // (SPACE and TIME are the knobs map_space and map_time)
inline uint8_t maps[N_MAPS][MW * MH];
inline uint32_t map_salt; // drawn at each start, so no two runs share their maps

inline int smooth_noise(int x, int y, uint32_t t, int which) { // 0..255
  const auto at = [=](int ix, int iy, uint32_t it) {
    uint32_t h = ix * 73856093u ^ iy * 19349663u ^ it * 83492791u ^ which * 2654435761u ^ map_salt;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12, h *= 0x297a2d39u, h ^= h >> 15;
    return (int)(h & 255);
  };
  const auto ease = [](int u) { return u * u * (768 - 2 * u) >> 16; }; // 0..256 in, 0..256 out, flat at both ends
  const int SPACE = knobs.map_space > 0 ? knobs.map_space : 1;
  const uint32_t TIME = knobs.map_time > 0 ? knobs.map_time : 1;
  const int ix = x / SPACE, iy = y / SPACE, fx = ease(x % SPACE * 256 / SPACE), fy = ease(y % SPACE * 256 / SPACE);
  const uint32_t it = t / TIME;
  const int ft = (int)(t % TIME * 256 / TIME);
  int layer[2];
  for (int k = 0; k < 2; k++) {
    const int top = at(ix, iy, it + k) * (256 - fx) + at(ix + 1, iy, it + k) * fx;
    const int bottom = at(ix, iy + 1, it + k) * (256 - fx) + at(ix + 1, iy + 1, it + k) * fx;
    layer[k] = ((top >> 8) * (256 - fy) + (bottom >> 8) * fy) >> 8;
  }
  return (layer[0] * (256 - ft) + layer[1] * ft) >> 8;
}
inline void draw_map(int which) {
  for (int my = 0; my < MH; my++)
    for (int mx = 0; mx < MW; mx++) maps[which][my * MW + mx] = smooth_noise(mx * 8, my * 8, mood.age, which);
}

// The rules MAP_RULE chooses between: the looks the kind allows that have the mood's colours.
inline Look local[N_LOOKS];
inline int n_local;

inline void set_look(const Look &look) { // the cells keep their place on the colour wheel
  for (int i = 0; i < N; i++) cell[i] = cell[i] * look.colours / mood.colours;
  mood.colours = look.colours, mood.reach = look.reach, mood.diagonals = look.diagonals;
  n_local = 0;
  for (int n = 0; n < N_LOOKS; n++)
    if (LOOKS[n].colours == look.colours && mood.kind->looks >> n & 1) local[n_local++] = LOOKS[n];
  if (!n_local) local[n_local++] = look; // a look held from outside the kind's own: it is the only rule there is
}

// What the kind's knobs hold of a look, laid over one: the rest stays the look's.
inline Look held(Look look) {
  const Kind &k = *mood.kind;
  if (k.look >= 0) look = LOOKS[k.look < N_LOOKS ? k.look : N_LOOKS - 1];
  if (k.colours >= 0) look.colours = k.colours < 2 ? 2 : k.colours > MOST_COLOURS ? MOST_COLOURS : k.colours;
  if (k.reach >= 0) look.reach = k.reach < 1 ? 1 : k.reach > 255 ? 255 : k.reach;
  if (k.neighbours >= 0) look.diagonals = k.neighbours != 0;
  return look;
}
inline void take_look(const Look &look) { // (only if it is another: the cells are shared out again each time)
  if (look.colours != mood.colours || look.reach != mood.reach || look.diagonals != mood.diagonals) set_look(look);
}

inline const Look &any_look() { // one the kind allows
  const int allowed = mood.kind->looks & ((1 << N_LOOKS) - 1) ? mood.kind->looks : ~0; // (none allowed: any, not for ever looking)
  for (;;)
    if (const int n = rnd(N_LOOKS); allowed >> n & 1) return LOOKS[n];
}
inline int byte(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
inline int any_white() { return byte(mood.kind->white + rnd(3) * mood.kind->white_step); }
inline int any_dark() { return byte(mood.kind->dark + rnd(3) * mood.kind->dark_step); }
inline int any_fill() { return 1 + rnd(knobs.noise_most); }
inline int any_share() { // one n-th of the picture: a quarter down to an eighth, as the knobs come
  const int n = knobs.share_from + rnd(knobs.share_to - knobs.share_from + 1);
  return N / (n > 0 ? n : 1);
}
inline int any_wait() { // generations until the mood's next change
  const int64_t wait = (int64_t)(knobs.change_after + rnd(knobs.change_spread)) * (mood.kind->overlay ? knobs.maps_slower : 1);
  return wait < 1000000000 ? (int)wait : 1000000000; // (the knobs go far: keep it an int)
}

inline void wander() { // once a generation
  if (mood.kind->overlay) draw_map(mood.age % N_MAPS); // one a generation: they change slowly
  mood.age++;
  mood.white += (mood.white < mood.white_to) - (mood.white > mood.white_to);
  mood.dark += (mood.dark < mood.dark_to) - (mood.dark > mood.dark_to);
  if (--mood.change_in > 0) return;
  mood.change_in = any_wait(); // with the maps, three times as long between changes
  switch (rnd(8)) {
    case 0: mood.fill = any_fill(); break;
    case 1: mood.spiral_cells = any_share(); break;
    case 2: mood.white_to = any_white(); break;
    case 3: mood.dark_to = any_dark(); break;
    default: take_look(held(any_look())); // half the time (what is held of the look stays as it is)
  }
}

// What the kind's knobs hold, put into the mood: once a generation, after wander(), and
// whenever a knob has just been changed. A part that is held has stopped wandering.
inline void obey() {
  const Kind &k = *mood.kind;
  take_look(held(Look{(uint8_t)mood.colours, (uint8_t)mood.reach, (uint8_t)mood.diagonals}));
  if (k.share >= 0) mood.spiral_cells = N * (k.share < 100 ? k.share : 100) / 100;
  if (k.noise >= 0) mood.fill = k.noise;
  if (k.hold_white >= 0) mood.white = mood.white_to = byte(k.hold_white);
  if (k.hold_dark >= 0) mood.dark = mood.dark_to = byte(k.hold_dark);
  mood.width = k.width, mood.heat = k.heat;
}

inline uint8_t swirl[N];
inline int swirling; // cells that count as spiral after the last generation

// The noise, wherever it is put, comes as small squares of one colour (fill + 1 cells across,
// on a grid that sits somewhere new each generation), not as single cells: on the panel
// single cells read as dirt.
inline uint32_t grit; // drawn afresh each generation
inline uint8_t noise(int x, int y) {
  const int size = mood.fill ? mood.fill + 1 : 2; // (the fill may be off, by a pot: the dying spirals still want squares)
  uint32_t h = (x + (grit & 7)) / size * 73856093u ^ (y + (grit >> 3 & 7)) / size * 19349663u ^ grit;
  h ^= h >> 13, h *= 0x5bd1e995u, h ^= h >> 15;
  return h % mood.colours;
}

inline int spirals() {
  static uint16_t count[256]; // how many cells have each score
  memset(count, 0, sizeof count);
  grit = rnd();
  if (mood.fill) mark_flat(mood.fill);
  const int live = evolve([](int x, int y, uint8_t v) -> uint8_t {
    const int i = y * W + x;
    uint8_t &score = swirl[i], to = v;
    int colours = mood.colours, reach = mood.reach, diagonals = mood.diagonals;
    if (mood.kind->overlay) { // the rule of the place
      const Look &here = local[maps[MAP_RULE][(y >> 3) * MW + (x >> 3)] * n_local >> 8];
      if (mood.kind->reach < 0) reach = here.reach; // (unless the knob holds it: then it is the same everywhere)
      if (mood.kind->neighbours < 0) diagonals = here.diagonals;
    }
    const auto ahead = [=](uint8_t c) { return unsigned(c - v + (c < v ? colours : 0) - 1) < unsigned(reach); };
    if (mood.fill && in_flat[i >> 3] >> (i & 7) & 1) to = noise(x, y), score = 0;
    else if (around(x, ahead, diagonals) && !(mood.heat && (int)(rnd() & 255) < mood.heat)) to = v + 1 < colours ? v + 1 : 0, score += score < 255;
    else {
      // a lone cell with one colour on all four sides heals over: nothing could eat it, and it reads as dirt
      const uint8_t up = above_row[x];
      if (up != v && around(x, [=](uint8_t c) { return c == up; }, false) == 4) to = up, score = 0;
      else score -= score > 0;
    }
    count[score]++;
    return to;
  });
  int limit = knobs.swirl_score < 1 ? 1 : knobs.swirl_score; // spiral scoring this or more must go, to leave the share allowed
  for (swirling = 0; limit < 256 && swirling + count[limit] <= mood.spiral_cells; limit++) swirling += count[limit];
  if (limit < 256)
    for (int y = 0, i = 0; y < H; y++)
      for (int x = 0; x < W; x++, i++)
        if (swirl[i] >= limit) cell[i] = noise(x, y), swirl[i] = 0;
  return live;
}

// ---- Life starting positions ----
// 'O' is a live cell and '/' ends a row.
constexpr const char *SHAPES[] = {
    ".OO/OO./.O.",             // R-pentomino: five cells that take 1103 generations to settle
    ".O...../...O.../OO..OOO", // acorn: 5206 generations
    "OOO/O.O/O.O",             // pi-heptomino
    ".O./..O/OOO",             // glider
    ".O..O/O..../O...O/OOOO.", // lightweight spaceship
};
constexpr char GUN[] = // Gosper's glider gun: a new glider every 30 generations
    "........................O.........../......................O.O.........../............OO......OO............OO/"
    "...........O...O....OO............OO/OO........O.....O...OO............../OO........O...O.OO....O.O.........../"
    "..........O.....O.......O.........../...........O...O..................../............OO......................";

// Put a shape's live cells down from (x0, y0), turned one of eight ways.
inline void stamp(const char *shape, int x0, int y0, int turn = 0) {
  for (int x = 0, y = 0; *shape; shape++) {
    if (*shape == '/') {
      x = 0, y++;
      continue;
    }
    if (*shape == 'O') {
      int a = turn & 1 ? -x : x, b = turn & 2 ? -y : y;
      if (turn & 4) a ^= b, b ^= a, a ^= b;
      cell[((y0 + b) % H + H) % H * W + ((x0 + a) % W + W) % W] = 1;
    }
    x++;
  }
}

inline void seed_life() {
  const int any = rnd(5);
  switch (knobs.life_start < 0 ? any : knobs.life_start) {
    case 0: // soup: three cells in ten alive
      for (int i = 0; i < N; i++) cell[i] = rnd(100) < knobs.life_soup;
      break;
    case 1: { // a patch of soup mirrored left-right and top-bottom: it stays symmetric as it grows
      const int w = 12 + rnd(30), h = 10 + rnd(25);
      for (int y = H / 2 - h; y <= H / 2; y++)
        for (int x = W / 2 - w; x < W / 2; x++)
          if (rnd(100) < knobs.life_mirror)
            cell[y * W + x] = cell[y * W + W - 1 - x] = cell[(H - 1 - y) * W + x] = cell[(H - 1 - y) * W + W - 1 - x] = 1;
      break;
    }
    case 2: // long-lived small shapes and spaceships, scattered
      for (int k = 6 + rnd(10); k--;) stamp(SHAPES[rnd(5)], rnd(W), rnd(H), rnd(8));
      break;
    case 3: // glider guns: the gliders go round the torus and come back to wreck them
      for (int k = 1 + rnd(2); k--;) stamp(GUN, rnd(W), rnd(H), rnd(8));
      break;
    default: // one long line, which unfolds symmetrically
      for (int len = 40 + rnd(100), x = (W - len) / 2, end = x + len; x < end; x++) cell[H / 2 * W + x] = 1;
  }
}

// ---- rock-paper-scissors, with as many colours as its knob says ----
// With three it is the classic: each colour is eaten by the next. With more, each colour is
// eaten by the next (n - 1) / 2 round the ring and eats as many behind it (with an even
// number, the colour opposite is neither). A cell is eaten where 3 to 5 of its neighbours,
// counted together, are its eaters, and by whichever of them is most numerous there. That
// keeps every colour fighting however many there are: with only "eaten by the next", or
// with each eater having to muster three on its own, a dozen colours lock solid.
// A little entropy goes in as well: four (the rps seeds knob) 2 x 2 squares of a random colour
// a generation, which start new fronts and bring back a colour that had been wiped out.
// The knobs can bend all of that: how many colours ahead eat a colour, and how many eaters it takes.
constexpr int RPS_MOST = 255; // (a cell is a byte)
inline int rps_colours = 3;
inline int rps_wanted() { return knobs.rps_colours < 3 ? 3 : knobs.rps_colours > RPS_MOST ? RPS_MOST : knobs.rps_colours; }

inline void set_rps_colours(int n) { // colours that go are shared out among the rest; new ones take their share at random
  const int was = rps_colours;
  rps_colours = n;
  for (int i = 0; i < N; i++)
    if (cell[i] >= n) cell[i] = rnd(n);
    else if (n > was && rnd(n) >= was) cell[i] = was + rnd(n - was);
}

inline int rps() {
  if (rps_wanted() != rps_colours) set_rps_colours(rps_wanted());
  const int n = rps_colours, reach = knobs.rps_reach < 0 ? (n - 1) / 2 : knobs.rps_reach;
  const int eaters = reach < 1 ? 1 : reach > n - 1 ? n - 1 : reach;
  const int need = knobs.rps_need, spread = knobs.rps_spread + 1;
  static uint32_t seeded;
  for (int seeds = batch_due(knobs.rps_seed_every, seeded) ? knobs.rps_seeds : 0; seeds-- > 0;) {
    const int at = rnd(H - 1) * W + rnd(W - 1), c = rnd(n);
    cell[at] = cell[at + 1] = cell[at + W] = cell[at + W + 1] = c;
  }
  return evolve([=](int x, int, uint8_t v) -> uint8_t {
    const int l = x ? x - 1 : W - 1, r = x < W - 1 ? x + 1 : 0;
    const uint8_t near[8] = {above_row[l], above_row[x], above_row[r], this_row[l], this_row[r], below_row[l], below_row[x], below_row[r]};
    uint8_t eater[8]; // how far ahead of this cell each neighbour that eats it is: 1, 2, ...
    int all = 0;
    for (const uint8_t c : near) {
      const int ahead = c >= v ? c - v : c - v + n;
      if (ahead >= 1 && ahead <= eaters) eater[all++] = ahead;
    }
    if (all < need + rnd(spread)) return v;
    int most = 1, most_n = 0; // it turns into the commonest of them; of equals, the nearest ahead
    for (int i = 0; i < all; i++) {
      int same = 0;
      for (int k = 0; k < all; k++) same += eater[k] == eater[i];
      if (same > most_n || (same == most_n && eater[i] < most)) most = eater[i], most_n = same;
    }
    const int to = v + most;
    return to < n ? to : to - n;
  });
}

// Colour c of rock-paper-scissors: red, yellow, blue, nine more picked by hand, then as many as
// are wanted spread round the colour wheel, every third one paler and every third one darker.
inline void rps_colour(int c, uint8_t *rgb) {
  static const uint8_t PICKED[12][3] = {{255, 0, 0},  {255, 200, 0}, {0, 0, 255},     {0, 220, 0},   {255, 0, 200},   {0, 220, 255},
                                        {255, 90, 0}, {130, 0, 255}, {255, 255, 255}, {170, 255, 0}, {255, 110, 160}, {0, 150, 130}};
  if (c < 12) return (void)memcpy(rgb, PICKED[c], 3);
  px::hue(c * 97, rgb);
  for (int k = 0; k < 3; k++) rgb[k] = c % 3 == 0 ? rgb[k] / 2 + 127 : c % 3 == 2 ? rgb[k] * 5 / 8 : rgb[k];
}

// A fresh start for a pattern.
// ---- six more (2026-11-29): forest fire, fish and sharks, sandpile, crystal, phase swirls, generations ----
// A second byte a cell, for the patterns that need one: the spirals' swirl, which nothing
// else uses. A fresh start clears what it needs of it.
inline uint8_t *const spare = swirl;
inline uint32_t chance(uint64_t n, uint32_t of) { // rnd() < chance(n, of): n times in `of`
  const uint64_t c = (n << 32) / of;
  return c > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)c;
}

// Forest fire (Drossel and Schwabl): trees sprout on bare ground, lightning sets one alight,
// fire crosses to the trees beside it, and what has burnt is bare again. A cell is bare (0), a
// tree (1 to TREE_OLD: its age, for its colour), or alight: BURNING for one generation, and
// then an ember cooling for EMBERS more, which is only for the look.
constexpr uint8_t TREE_OLD = 200, BURNING = 255, EMBERS = 12;
inline int forest() {
  const uint32_t sprout = chance(knobs.forest_growth < 0 ? 0 : knobs.forest_growth, 10000);
  const uint32_t strike = chance(knobs.forest_lightning < 0 ? 0 : knobs.forest_lightning, 1000000);
  const uint32_t catches = chance(knobs.forest_spread < 0 ? 0 : knobs.forest_spread, 100);
  const bool eight = knobs.forest_sides != 0;
  return evolve([=](int x, int, uint8_t v) -> uint8_t {
    if (!v) return rnd() < sprout;
    if (v > TREE_OLD) return v > BURNING - EMBERS ? v - 1 : 0;
    for (int alight = around(x, [](uint8_t c) { return c == BURNING; }, eight); alight-- > 0;)
      if (rnd() <= catches) return BURNING;
    if (rnd() < strike) return BURNING;
    return v < TREE_OLD ? v + 1 : v;
  });
}

// Fish and sharks (A. K. Dewdney's Wa-Tor). Fish swim to a free cell beside them and leave
// young behind every so often. Sharks swim to a fish beside them and eat it, or to a free
// cell; they breed too, and one that has not eaten for a while dies. So the fish spread, the
// sharks follow and thrive, eat the place bare and starve, and the fish come back.
// A cell: 0 water, 1.. a fish, SHARK.. a shark; what is over is the time since its last young.
// spare: a shark's generations left without food. next: who has had a turn this generation.
constexpr uint8_t SHARK = 128;
inline int fish, sharks;
inline int sea() {
  const int fish_breed = knobs.fish_breed < 1 ? 1 : knobs.fish_breed > 120 ? 120 : knobs.fish_breed;
  const int shark_breed = knobs.shark_breed < 1 ? 1 : knobs.shark_breed > 120 ? 120 : knobs.shark_breed;
  const int starve = knobs.shark_starve < 1 ? 1 : knobs.shark_starve > 255 ? 255 : knobs.shark_starve;
  if (!fish || !sharks) // one kind has died out, and the other would follow or fill the sea: some more arrive
    for (int n = knobs.sea_restock; n-- > 0;) {
      const int at = rnd(N);
      if (cell[at]) continue;
      if (!fish || (sharks && n & 1)) cell[at] = 1, fish++;
      else cell[at] = SHARK, spare[at] = starve, sharks++;
    }
  memset(next, 0, N);
  static const int8_t STEP[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
  for (int k = 0, i = rnd(N); k < N; k++, i = (i + 7919) % N) { // every cell once, in an order with no sweep to it
    const uint8_t v = cell[i];
    if (!v || next[i]) continue;
    const int x = i % W, y = i / W, first = rnd(4);
    int to = -1, water = -1;
    for (int d = 0; d < 4 && to < 0; d++) {
      const int8_t *s = STEP[(first + d) & 3];
      const int j = (y + s[1] + H) % H * W + (x + s[0] + W) % W;
      if (!cell[j]) water = water < 0 ? j : water;
      else if (v >= SHARK && cell[j] < SHARK) to = j; // a shark, and a fish beside it
    }
    const bool shark = v >= SHARK, eats = to >= 0;
    if (shark && !eats && spare[i] <= 1) { // starved
      cell[i] = 0, sharks--;
      continue;
    }
    if (!eats) to = water;
    int clock = v - (shark ? SHARK : 1) + 1; // (it counts on even when there is nowhere to go)
    const int food = !shark ? 0 : eats ? starve : spare[i] - 1;
    if (to < 0) {
      cell[i] = (shark ? SHARK : 1) + (clock < 120 ? clock : 120), spare[i] = food, next[i] = 1;
      continue;
    }
    if (eats) fish--;
    const bool young = clock >= (shark ? shark_breed : fish_breed);
    if (young) clock = 0;
    cell[to] = (shark ? SHARK : 1) + clock, spare[to] = food, next[to] = 1;
    cell[i] = young ? (shark ? SHARK : 1) : 0;
    if (young) spare[i] = food, next[i] = 1, (shark ? sharks : fish)++; // (a young shark is as hungry as its parent: or sharks that
  }                                                                     // breed sooner than they starve would need no fish at all)
  return fish + sharks;
}

// Sandpile (Bak, Tang and Wiesenfeld). Grains are dropped on a table; a cell holding four or
// more topples, one grain to each of its four neighbours, which may set them off in turn.
// Grains that go over the edge are gone (so this one does not wrap round). Dropped in one
// place it grows the well-known lace of four colours; dropped anywhere, avalanches of every
// size. A cell is its grains.
constexpr int MOST_PLACES = 12;
inline uint8_t place_x[MOST_PLACES], place_y[MOST_PLACES];
inline int n_places; // 0: grains fall anywhere
inline int sand() {
  for (int g = knobs.sand_grains; g-- > 0;) {
    const int at = n_places ? place_y[g % n_places] * W + place_x[g % n_places] : rnd(N);
    if (cell[at] < 250) cell[at]++; // (a place fed faster than it can topple just stays full)
  }
  int live = 0;
  for (int sweep = knobs.sand_sweeps > 0 ? knobs.sand_sweeps : 1; sweep-- > 0;) {
    int toppled = 0;
    live = 0;
    for (int y = 0, i = 0; y < H; y++)
      for (int x = 0; x < W; x++, i++) {
        const uint8_t v = cell[i];
        const int n = (v >= 4 ? (toppled++, v - 4) : v) + (x && cell[i - 1] >= 4) + (x < W - 1 && cell[i + 1] >= 4) +
                      (y && cell[i - W] >= 4) + (y < H - 1 && cell[i + W] >= 4);
        live += (next[i] = n) != 0;
      }
    uint8_t *const was = cell;
    cell = next, next = was;
    if (!toppled) break;
  }
  return live;
}

// Crystal (diffusion-limited aggregation, Witten and Sander). Specks wander at random; one
// that comes to rest against the crystal becomes part of it. Since a wanderer meets the tips
// long before it finds its way into a bay, the crystal grows as branching fronds: coral,
// frost. A cell is 0, or the crystal: 1 to 255, when it joined, for its colour. The wanderers
// are in spare, two bytes each.
constexpr int MOST_WALKERS = 4000;
struct Walker {
  uint8_t x, y;
};
inline Walker *const walkers = (Walker *)spare;
inline int n_walkers, crystal_cells;
inline void new_walker(Walker &w) {
  for (int tries = 0; tries < 8; tries++) // somewhere free, if that is soon found
    if (w = {(uint8_t)rnd(W), (uint8_t)rnd(H)}; !cell[w.y * W + w.x]) return;
}
inline int crystal() {
  const int want = knobs.crystal_walkers < 0 ? 0 : knobs.crystal_walkers > MOST_WALKERS ? MOST_WALKERS : knobs.crystal_walkers;
  while (n_walkers < want) new_walker(walkers[n_walkers++]);
  n_walkers = want;
  if (crystal_cells >= (int64_t)N * knobs.crystal_fill / 100) return crystal_cells; // grown: it holds, and so counts as settled
  const uint32_t sticks = chance(knobs.crystal_stick < 0 ? 0 : knobs.crystal_stick, 100);
  const int per_hue = knobs.crystal_hue < 1 ? 1 : knobs.crystal_hue;
  for (int k = knobs.crystal_steps; k-- > 0;)
    for (int n = 0; n < n_walkers; n++) {
      Walker &w = walkers[n];
      const int turn = rnd(4), x = (w.x + (turn == 1) - (turn == 3) + W) % W, y = (w.y + (turn == 2) - (turn == 0) + H) % H;
      if (cell[y * W + x]) continue; // the crystal is in the way
      w = {(uint8_t)x, (uint8_t)y};
      const int l = x ? x - 1 : W - 1, r = x < W - 1 ? x + 1 : 0, up = (y ? y - 1 : H - 1) * W, down = (y < H - 1 ? y + 1 : 0) * W, row = y * W;
      if (!(cell[up + x] | cell[down + x] | cell[row + l] | cell[row + r] | cell[up + l] | cell[up + r] | cell[down + l] | cell[down + r])) continue;
      if (rnd() > sticks) continue;
      cell[row + x] = 1 + crystal_cells++ / per_hue % 255;
      new_walker(w);
    }
  return crystal_cells;
}

// Phase swirls (Kuramoto's oscillators, with Sakaguchi's lag). Every cell is a clock hand
// going round at its own pace, pulled towards its four neighbours' hands, or rather towards
// a place a little behind them (the lag). With no lag the hands fall into step and the
// picture goes one colour; with some, pinwheels form and stay, each turning about a point
// where every colour meets; with more, they break up and it never rests.
// A hand is 16 bits: cell is the high byte, which is all the neighbours look at, and spare
// the low one.
inline int phases() {
  const int pull = knobs.phase_coupling < 0 ? 0 : knobs.phase_coupling > 255 ? 255 : knobs.phase_coupling, lag = knobs.phase_lag & 255;
  const int level = 4 * px::sin8(lag); // (so that hands in step are not hurried on by the lag itself)
  const int pace = knobs.phase_turn, spread = knobs.phase_spread, push = knobs.phase_noise;
  int low = 0;
  for (int y = 0, i = 0; y < H; y++) {
    const uint8_t *const above = cell + (y ? y - 1 : H - 1) * W, *const below = cell + (y < H - 1 ? y + 1 : 0) * W;
    for (int x = 0; x < W; x++, i++) {
    const uint8_t at = cell[i] + lag;
    const int pulled = px::sin8(above[x] - at) + px::sin8(below[x] - at) + px::sin8(cell[x ? i - 1 : i + W - 1] - at) + px::sin8(cell[x < W - 1 ? i + 1 : i - W + 1] - at);
    int turn = pace + pull * (pulled + level) / 32;
    if (spread) turn += ((int)((i * 2654435761u + map_salt) >> 24) - 128) * spread / 4; // its own pace: the same all through a start
    if (push > 0) turn += ((int)(rnd() % (2 * push + 1)) - push) * 8;
    const uint32_t hand = (cell[i] << 8 | spare[i]) + turn;
    next[i] = hand >> 8, spare[i] = hand;
    low += next[i] < 128;
    }
  }
  uint8_t *const was = cell;
  cell = next, next = was;
  return low; // (not cells lit: there are none. A number that keeps moving while the picture does)
}

// Generations: Life with an afterglow. A live cell that does not get the neighbours it needs
// does not vanish but fades, through the states left over, and cannot be born into until it
// has gone. That one change gives rules full of ships, guns and fuses. Brian's Brain is the
// simplest of the family. A cell is 0, 1 (alive), or 2 to states - 1 (fading).
struct GenRule {
  const char *name;
  uint16_t stays, born; // bit n: with n live neighbours
  uint8_t states, start; // start: what it does best from (gen_start's numbers)
};
constexpr uint16_t counts(std::initializer_list<int> list) {
  uint16_t bits = 0;
  for (const int n : list) bits |= 1 << n;
  return bits;
}
constexpr GenRule GEN_RULES[] = {
    // The ones that, of the thirteen tried on a picture this size, kept going from a random start.
    // (Frogs, Transers, Banners and Chenille died out within a few hundred generations; Lava only crept.)
    {"Star Wars", counts({3, 4, 5}), counts({2}), 4, 0},                   // 345/2/4: ships, guns and fuses
    {"Bloomerang", counts({2, 3, 4}), counts({3, 4, 6, 7, 8}), 24, 1},     // 234/34678/24: rolling fronts with long tails
    {"Caterpillars", counts({1, 2, 4, 5, 6, 7}), counts({3, 7, 8}), 4, 0}, // 124567/378/4: it burns down in a few minutes
    {"Fireworks", counts({2}), counts({1, 3}), 21, 2},                     // 2/13/21: square waves filling the picture
    {"Faders", counts({2}), counts({2}), 25, 2},                           // 2/2/25: arrowheads
    {"Sticks", counts({3, 4, 5, 6}), counts({2}), 6, 0},                   // 3456/2/6: lines that grow and are cut
    {"BelZhab", counts({2, 3}), counts({2, 3}), 8, 2},                     // 23/23/8: a chemical boil
    {"Cooties", counts({2, 3}), counts({2}), 8, 2},                        // 23/2/8
};
constexpr int N_GEN_RULES = sizeof GEN_RULES / sizeof *GEN_RULES;
inline GenRule gen; // the rule this start runs
inline void take_gen_rule() { // the knobs' rule, if they give one: at a start, and whenever they change
  if (knobs.gen_rule >= 0 && knobs.gen_rule < N_GEN_RULES) gen = GEN_RULES[knobs.gen_rule];
  else if (knobs.gen_rule >= N_GEN_RULES)
    gen = {"own", (uint16_t)knobs.gen_stays, (uint16_t)knobs.gen_born, (uint8_t)(knobs.gen_states < 2 ? 2 : knobs.gen_states > 255 ? 255 : knobs.gen_states), 0};
}
inline int generations_step() {
  take_gen_rule();
  const int stays = gen.stays, born = gen.born, states = gen.states;
  int live = evolve([=](int x, int, uint8_t v) -> uint8_t {
    if (v > 1) return v + 1 < states ? v + 1 : 0;
    const int n = around(x, [](uint8_t c) { return c == 1; });
    return v ? (stays >> n & 1 ? 1 : states > 2 ? 2 : 0) : born >> n & 1;
  });
  static uint32_t sparked;
  for (int sparks = batch_due(knobs.gen_spark_every, sparked) ? knobs.gen_sparks : 0; sparks-- > 0;) { // a spark is two cells: one alone is born into nothing
    const int at = rnd(N - 1);
    if (!cell[at] && !cell[at + 1]) cell[at] = cell[at + 1] = 1, live += 2;
  }
  return live;
}

inline void seed_more(int pattern) {
  switch (pattern) {
    case px::FOREST:
      if (knobs.tint < 0) tint = 85; // green, unless the tint knob says otherwise
      for (int i = 0; i < N; i++) cell[i] = rnd(100) < 45 ? 1 + rnd(TREE_OLD) : 0;
      break;
    case px::SEA:
      fish = sharks = 0;
      for (int i = 0; i < N; i++) {
        const int draw = rnd(100);
        if (draw < knobs.sea_fish) cell[i] = 1 + rnd(3), fish++;
        else if (draw < knobs.sea_fish + knobs.sea_sharks) cell[i] = SHARK + rnd(3), spare[i] = 1 + rnd(knobs.shark_starve), sharks++;
      }
      break;
    case px::SAND: {
      const int drops = knobs.sand_drops < 0 ? rnd(2) : knobs.sand_drops; // (left to itself: the middle or a few places. Anywhere is noise)
      n_places = drops == 0 ? 1 : drops == 1 ? (knobs.sand_places > 0 ? knobs.sand_places : 2 + rnd(4)) : 0;
      if (n_places > MOST_PLACES) n_places = MOST_PLACES;
      place_x[0] = W / 2, place_y[0] = H / 2;
      for (int n = drops == 0; n < n_places; n++) place_x[n] = W / 8 + rnd(W * 3 / 4), place_y[n] = H / 8 + rnd(H * 3 / 4);
      break;
    }
    case px::CRYSTAL: {
      const int seeds = knobs.crystal_seeds < 0 ? rnd(3) : knobs.crystal_seeds;
      crystal_cells = n_walkers = 0;
      if (seeds == 0) cell[H / 2 * W + W / 2] = 1, crystal_cells = 1;
      if (seeds == 1)
        for (int n = 3 + rnd(5); n-- > 0;) crystal_cells += !cell[rnd(N)]++;
      if (seeds >= 2) memset(cell + N - W, 1, W), crystal_cells = W;
      break;
    }
    case px::PHASES:
      map_salt = rnd();
      for (int i = 0; i < N; i++) cell[i] = rnd(256), spare[i] = 0;
      break;
    case px::GENERATIONS: {
      gen = GEN_RULES[rnd(N_GEN_RULES)];
      take_gen_rule();
      const int start = knobs.gen_start < 0 ? gen.start : knobs.gen_start, soup = knobs.gen_soup;
      if (start == 0)
        for (int i = 0; i < N; i++) cell[i] = rnd(100) < soup;
      if (start == 1)
        for (int y = H / 2 - 20; y < H / 2 + 20; y++)
          for (int x = W / 2 - 20; x < W / 2 + 20; x++) cell[y * W + x] = rnd(100) < 50;
      if (start >= 2)
        for (int n = 6 + rnd(6); n-- > 0;) { // a speck: three or four cells in a 2 x 2
          const int at = rnd(H - 1) * W + rnd(W - 1), miss = rnd(5);
          for (int k = 0; k < 4; k++) cell[at + (k & 1) + (k >> 1) * W] = k != miss;
        }
      break;
    }
  }
}

inline void seed(int pattern) {
  const int kind = kind_of(pattern);
  if (kind >= 0) pattern = px::SPIRALS;
  memset(cell, 0, N);
  tint = rnd(256);
  if (knobs.tint >= 0) tint = knobs.tint;
  age = 0;
  switch (pattern) {
    case px::LIFE: seed_life(); break;
    case px::RPS:
      rps_colours = rps_wanted();
      for (int i = 0; i < N; i++) cell[i] = rnd(rps_colours);
      break;
    case px::SPIRALS:
      mood = {};
      mood.kind = &KINDS[kind];
      set_look(held(any_look()));
      mood.fill = any_fill(), mood.spiral_cells = any_share();
      mood.white = mood.white_to = any_white(), mood.dark = mood.dark_to = any_dark();
      mood.change_in = any_wait();
      map_salt = rnd();
      for (int which = 0; which < N_MAPS; which++) draw_map(which);
      obey(); // what is held is so from the first generation
      for (int i = 0; i < N; i++) cell[i] = rnd(mood.colours);
      memset(swirl, 0, N);
      break;
    case px::BRAIN:
      for (int i = 0; i < N; i++) cell[i] = rnd(100) < knobs.brain_soup;
      break;
    case px::ANTS:
      lit = 0, n_ants = 2 + rnd(3);
      if (knobs.ants > 0) n_ants = knobs.ants < MOST_ANTS ? knobs.ants : MOST_ANTS;
      for (int i = 0; i < n_ants; i++) ants[i] = {rnd(W), rnd(H), rnd(4)};
      break;
    case px::RULES: {
      static const uint8_t GOOD[] = {18, 22, 30, 54, 60, 90, 110, 126, 150, 182}; // all leave a dark row dark
      rule = GOOD[rnd(sizeof GOOD)];
      if (knobs.rule >= 0) rule = knobs.rule;
      uint8_t *const row = cell + N - W;
      const bool one_cell = rnd(2);
      if (knobs.rule_start < 0 ? one_cell : !knobs.rule_start) row[rule == 110 ? W - 1 : W / 2] = 1; // from one cell (rule 110 only grows leftwards)...
      else
        for (int x = 0; x < W; x++) row[x] = rnd(2); // ...or from a random row
      break;
    }
    default: seed_more(pattern);
  }
}

// One generation. Returns the number of lit cells: Settled watches it for the restart.
inline int step(int pattern) {
  if (kind_of(pattern) >= 0) pattern = px::SPIRALS;
  switch (pattern) {
    case px::LIFE: { // the value is the cell's age, for its colour. Born with 3 neighbours, stays with 2 or 3: or as the knobs say
      const int born = knobs.life_born, stays = knobs.life_stays;
      int live = evolve([=](int x, int, uint8_t v) -> uint8_t {
        const int n = around(x, [](uint8_t c) { return c != 0; });
        return (v ? stays : born) >> n & 1 ? (v < 255 ? v + 1 : v) : 0;
      });
      static uint32_t sparked;
      for (int sparks = batch_due(knobs.life_spark_every, sparked) ? knobs.life_sparks : 0; sparks-- > 0;)
        if (uint8_t &c = cell[rnd(N)]; !c) c = 1, live++;
      return live;
    }
    case px::RPS: return rps();
    case px::SPIRALS: return wander(), obey(), spirals();
    case px::BRAIN: { // 1 firing, 2 resting, 0 ready: a ready cell fires when exactly two neighbours do (or as the knobs say)
      const int fires = knobs.brain_fires, last = 1 + (knobs.brain_rest < 1 ? 1 : knobs.brain_rest);
      int live = evolve([=](int x, int, uint8_t v) -> uint8_t {
        return v ? (v < last ? v + 1 : 0) : fires >> around(x, [](uint8_t c) { return c == 1; }) & 1;
      });
      static uint32_t sparked;
      for (int sparks = batch_due(knobs.brain_spark_every, sparked) ? knobs.brain_sparks : 0; sparks-- > 0;)
        if (uint8_t &c = cell[rnd(N)]; !c) c = 1, live++;
      return live;
    }
    case px::ANTS: // Langton's ants: turn right on a dark cell and left on a lit one, flip it, step on
      if (knobs.ants > 0 && knobs.ants != n_ants) { // the knob has moved: ants join where they will, or the last ones leave
        const int want = knobs.ants < MOST_ANTS ? knobs.ants : MOST_ANTS;
        while (n_ants < want) ants[n_ants++] = {rnd(W), rnd(H), rnd(4)};
        n_ants = want;
      }
      for (int k = 0; k < knobs.ant_steps; k++)
        for (int i = 0; i < n_ants; i++) {
          Ant &a = ants[i];
          uint8_t &c = cell[a.y * W + a.x];
          a.dir = (a.dir + (c ? 3 : 1)) & 3;
          lit += c ? -1 : 1;
          c = c ? 0 : i + 1;
          a.x = (a.x + (a.dir == 1) - (a.dir == 3) + W) % W, a.y = (a.y + (a.dir == 2) - (a.dir == 0) + H) % H;
        }
      return lit;
    case px::RULES: { // the picture scrolls up and the rule writes a new bottom row from the one above
      memmove(cell, cell + W, N - W);
      uint8_t *const row = cell + N - W;
      const uint8_t *const above = row - W;
      if (knobs.rule >= 0) rule = knobs.rule;
      tint += knobs.rule_hue;
      const uint8_t colour = tint ? tint : ++tint; // any value but 0, drifting round the colour wheel
      int live = 0;
      for (int x = 0; x < W; x++) {
        const int trio = !!above[x ? x - 1 : W - 1] << 2 | !!above[x] << 1 | !!above[x < W - 1 ? x + 1 : 0];
        live += (row[x] = rule >> trio & 1 ? colour : 0) != 0;
      }
      return live;
    }
    case px::FOREST: return forest();
    case px::SEA: return sea();
    case px::SAND: return sand();
    case px::CRYSTAL: return crystal();
    case px::PHASES: return phases();
    case px::GENERATIONS: return generations_step();
  }
  return 0;
}

// How strongly a band shows at each place on the 256-step colour wheel: 256 at the band's
// middle, falling to 0 at `width` away. Dark bands have their middles at 0 and 128, white
// ones at 64 and 192.
inline int band(int at, bool white, int width) {
  const int twice_away = white ? abs((at * 2 & 255) - 128) : 128 - abs((at * 2 & 255) - 128);
  const int w = 256 - twice_away * 128 / width;
  return w > 0 ? w : 0;
}

// The spirals with the maps laid over them: every pixel gets its own turn of the colour
// wheel, its own strength of white and dark band and its own band width.
// The band widths MAP_WIDTH runs between are the knobs band_thin and band_wide (12 and 64).
// How far MAP_TURN turns the wheel is the knob map_turn: 5 is all the way round across the
// map's range, and then the colours run in smooth gradients that swamp the automaton's
// blocks. 6 is half way, 7 a quarter.
inline void paint_overlaid(uint8_t *fb) {
  static uint8_t wheel[256][3], shade[2][2][256]; // shade[dark or white][thin or wide][place on the wheel]: 0..255
  static int thin = -1, wide = -1;                // what the shades were made for
  const int THIN = knobs.band_thin < 1 ? 1 : knobs.band_thin, WIDE = knobs.band_wide < 1 ? 1 : knobs.band_wide;
  if (thin != THIN || wide != WIDE)
    for (int at = 0; at < 256; at++) {
      px::hue(at, wheel[at]);
      for (int white = 0; white < 2; white++)
        shade[white][0][at] = band(at, white, THIN) * 255 >> 8, shade[white][1][at] = band(at, white, WIDE) * 255 >> 8;
    }
  thin = THIN, wide = WIDE;
  const int TURN_SHIFT = knobs.map_turn < 0 ? 0 : knobs.map_turn > 14 ? 14 : knobs.map_turn;
  uint8_t place[MOST_COLOURS];
  for (int c = 0; c < mood.colours; c++) place[c] = c * 256 / mood.colours;
  const int cut = knobs.map_cut, gain = knobs.map_gain;
  const auto more = [=](int v) { v = (v - cut) * gain; return v < 0 ? 0 : v > 255 ? 255 : v; }; // a map's upper part: nil over half the picture
  // a band width that is held overrides its map: where it lies between the thin and the wide shades
  const int held_width = mood.width < 0 ? -1 : byte((mood.width - THIN) * 255 / (WIDE > THIN ? WIDE - THIN : 1));
  for (int y = 0, i = 0; y < H; y++) {
    int down[MAP_RULE][MW]; // this row's value of each palette map at every map column, 8 times too big
    for (int m = 0; m < MAP_RULE; m++)
      for (int mx = 0; mx < MW; mx++) {
        const uint8_t *const above = &maps[m][(y >> 3) * MW + mx];
        down[m][mx] = above[0] * (8 - (y & 7)) + above[MW] * (y & 7);
      }
    for (int mx = 0; mx < W / 8; mx++) {
      int here[MAP_RULE], step[MAP_RULE]; // each map across these 8 pixels: 64 times too big, and what it gains a pixel
      for (int m = 0; m < MAP_RULE; m++) here[m] = down[m][mx] * 8, step[m] = down[m][mx + 1] - down[m][mx];
      for (int fx = 0; fx < 8; fx++, i++, fb += 3) {
        const int at = (place[cell[i]] + (here[MAP_TURN] >> TURN_SHIFT)) & 255;
        const int wide = held_width < 0 ? here[MAP_WIDTH] >> 6 : held_width;
        const int in_dark = shade[0][0][at] + ((shade[0][1][at] - shade[0][0][at]) * wide >> 8);
        const int in_white = shade[1][0][at] + ((shade[1][1][at] - shade[1][0][at]) * wide >> 8);
        const int dark = more(here[MAP_DARK] >> 6) * mood.dark / 255 * in_dark >> 8;
        const int white = more(here[MAP_WHITE] >> 6) * mood.white / 255 * in_white >> 8;
        const uint8_t *const pure = wheel[(at + tint) & 255];
        for (int k = 0; k < 3; k++) {
          const int part = pure[k] * (255 - dark) >> 8;
          fb[k] = part + ((255 - part) * white >> 8);
        }
        for (int m = 0; m < MAP_RULE; m++) here[m] += step[m];
      }
    }
  }
}

inline void paint(int pattern, uint8_t *fb) {
  if (kind_of(pattern) >= 0) pattern = px::SPIRALS;
  if (pattern == px::SPIRALS && mood.kind->overlay) return paint_overlaid(fb);
  uint8_t rps_rgb[RPS_MOST][3];
  if (pattern == px::RPS)
    for (int c = 0; c < rps_colours; c++) rps_colour(c, rps_rgb[c]);
  uint8_t spiral[MOST_COLOURS][3]; // SPIRALS: each colour once round the wheel, darkened or whitened by its band
  if (pattern == px::SPIRALS)
    for (int c = 0; c < mood.colours; c++) {
      const int at = c * 256 / mood.colours, width = mood.width < 1 ? 64 : mood.width; // (by the map, and no map: 64)
      const int dark = mood.dark * band(at, false, width) / 256;
      const int white = mood.white * (mood.kind->white_bands ? band(at, true, width) : 256) / 256;
      px::hue(tint + at, spiral[c]);
      for (uint8_t &part : spiral[c]) {
        part = part * (255 - dark) / 255;
        part += (255 - part) * white / 255;
      }
    }
  const int life_white = knobs.life_white, life_ages = knobs.life_hue_ages, life_step = knobs.life_hue_step;
  uint8_t *const picture = fb;
  uint8_t wheel[256][3]; // PHASES: a colour for every place a hand can point, with the dark band on it
  if (pattern == px::PHASES)
    for (int v = 0; v < 256; v++) {
      const int colours = knobs.phase_colours < 1 ? 1 : knobs.phase_colours;
      const int dark = knobs.phase_dark * band((uint8_t)(v * 2 * colours), false, 64) / 256; // (band() has two to a turn)
      px::hue(tint + v * colours, wheel[v]);
      for (uint8_t &part : wheel[v]) part = part * (255 - byte(dark)) / 255;
    }
  uint8_t sea_rgb[2][3] = {};
  if (pattern == px::SEA) px::hue(tint, sea_rgb[0]), px::hue(tint + 128, sea_rgb[1]);
  for (int i = 0; i < N; i++, fb += 3) {
    const uint8_t v = cell[i];
    fb[0] = fb[1] = fb[2] = 0;
    switch (pattern) {
      case px::LIFE: // born white, then round two thirds of the colour wheel over 85 generations
        if (v && v <= life_white) fb[0] = fb[1] = fb[2] = 255;
        else if (v) px::hue(tint + (v < life_ages ? v : life_ages) * life_step, fb);
        break;
      case px::RPS: memcpy(fb, rps_rgb[v], 3); break;
      case px::SPIRALS: memcpy(fb, spiral[v], 3); break;
      case px::BRAIN: // firing: white. Resting: a colour, moving on round the wheel if the rest is a long one
        if (v == 1) fb[0] = fb[1] = fb[2] = 255;
        else if (v) px::hue(tint + (v - 2) * 24, fb);
        break;
      case px::ANTS: // the first four a quarter of the wheel apart, as ever; every four after that a little further round
        if (v) px::hue(tint + v * 64 + (v - 1) / 4 * 13, fb);
        break;
      case px::RULES:
        if (v) px::hue(v, fb);
        break;
      case px::FOREST: // young growth bright, old forest deep and a little further round the wheel; fire white, its embers cooling behind it
        if (v > TREE_OLD) {
          const int heat = v - (BURNING - EMBERS); // 12 alight, down to 0
          fb[0] = byte(40 + heat * 28), fb[1] = byte(heat * heat * 2 - 40), fb[2] = byte((heat - 10) * 100);
        } else if (v) {
          px::hue(tint + v / 10, fb);
          const int bright = v < 20 ? 90 + v * 8 : 250 - (v - 20) * 150 / (TREE_OLD - 20);
          for (int c = 0; c < 3; c++) fb[c] = fb[c] * bright / 255;
        }
        break;
      case px::SEA: // fish one colour, dim; sharks the colour across the wheel, bright when fed and fading as they starve
        if (v >= SHARK) {
          const int most = knobs.shark_starve < 1 ? 1 : knobs.shark_starve, bright = 90 + 165 * (spare[i] < most ? spare[i] : most) / most;
          for (int c = 0; c < 3; c++) fb[c] = sea_rgb[1][c] * bright / 255;
        } else if (v) {
          for (int c = 0; c < 3; c++) fb[c] = sea_rgb[0][c] * 110 / 255;
        }
        break;
      case px::SAND: // one grain, two, three: three colours a third of the wheel apart. Four and over, about to topple: white
        if (v >= 4) fb[0] = fb[1] = fb[2] = 255;
        else if (v) px::hue(tint + v * 85, fb);
        break;
      case px::CRYSTAL:
        if (v) px::hue(tint + v, fb);
        break;
      case px::PHASES: memcpy(fb, wheel[v], 3); break;
      case px::GENERATIONS: // alive: white. Fading: round the wheel and down to a glimmer
        if (v == 1) fb[0] = fb[1] = fb[2] = 255;
        else if (v) {
          const int left = gen.states - v, of = gen.states - 2; // of..1
          px::hue(tint + (of - left) * 170 / (of > 1 ? of : 1), fb);
          for (int c = 0; c < 3; c++) fb[c] = fb[c] * (40 + 215 * left / (of > 0 ? of : 1)) / 255;
        }
        break;
    }
  }
  if (pattern == px::CRYSTAL && knobs.crystal_dust > 0) // the wanderers, over the top
    for (int n = 0; n < n_walkers; n++) {
      uint8_t *const p = picture + (walkers[n].y * W + walkers[n].x) * 3;
      if (!(p[0] | p[1] | p[2])) p[0] = p[1] = p[2] = byte(knobs.crystal_dust);
    }
}

// Has the picture settled? There are two ways to say yes, and either will do.
// The first: the lit-cell count has repeated, with a period that
// divides 60, for settled_ms() (the settled wait knob; 0: it is never called settled). The
// count ignores where things are, so a glider circling the torus counts as settled; a
// whole-picture compare would never see that repeat.
// ponytail: periods that do not divide 60 (rare in Life) are left to the restart after knob.
struct Settled {
  uint32_t past[60], when[60], n, run, since;
  bool at(uint32_t live, uint32_t ms) {
    const int k = n++ % 60;
    run = n > 60 && past[k] == live ? run + 1 : 0; // the same count as 60 generations back
    past[k] = live, when[k] = ms;
    if (!run) since = n >= 60 ? when[(k + 1) % 60] : when[0]; // 59 back: the earliest it can have settled
    return settled_ms() && run >= 60 && ms - since >= settled_ms();
  }
};

// The count misses a picture that has stopped going anywhere while its count goes on
// changing: a field that stands still but for blinkers of some odd period, debris with a ship
// or two going round it, a rule that has filled the panel and now only flickers (Kevin's video
// of 2026-11-29: a full white field, blue blocks blinking in it). For those, a second question:
// is anything new happening?
// A quarter of the cells are watched. `was` is what each looked like when the watch began, and
// `done` whether it has looked different since. A blinker's cells are soon all done, whatever
// its period, and a ship's track when it has been round; after that they add nothing. The
// picture has settled when, for the settled wait (and 60 generations), fewer cells than the
// "settled change" knob allows have done something for the first time.
// So a picture that is lively all over never settles this way (nearly every cell is done at
// once: the watch then begins again from where the picture is), and nor does one that is
// quiet but still spreading, however slowly, as long as it spreads faster than the knob says.
// Not asked of the patterns that build slowly by their nature (ants, sandpile, crystal), nor
// of 1-D rules (every row is new) or phase swirls (every hand turns for ever), nor of a
// pattern whose sparks are on: those are there to keep a quiet picture going.
constexpr int WATCH_EVERY = 4, WATCHED = N / WATCH_EVERY;
static_assert(W % WATCH_EVERY == 0 || H % WATCH_EVERY == 0, "the watched cells are counted off along the rows: four rows between them watch one row's worth");
inline uint8_t looks(int pattern, uint8_t v) { // what the eye makes of a cell: not its age, nor its clock
  switch (pattern) {
    case px::LIFE: return v != 0;
    case px::FOREST: return !v ? 0 : v > TREE_OLD ? 2 : 1;
    case px::SEA: return !v ? 0 : v >= SHARK ? 2 : 1;
    default: return v;
  }
}
inline bool watched(int pattern) {
  switch (pattern) {
    case px::ANTS:
    case px::RULES:
    case px::SAND:
    case px::CRYSTAL:
    case px::PHASES: return false;
    case px::LIFE: return knobs.life_sparks < 1;
    case px::BRAIN: return knobs.brain_sparks < 1;
    case px::GENERATIONS: return knobs.gen_sparks < 1;
    default: return pattern >= px::LIFE;
  }
}
struct NothingNew {
  static constexpr uint32_t LOOK_MS = 100, LIVELY_MS = 1000;
  uint8_t was[WATCHED], done[(WATCHED + 7) / 8];
  int n, counted;                           // cells done; and how many were when the wait last began again
  uint32_t since, since_gen, taken, look_at; // the wait began; `was` was taken; when to look next
  bool begun;
  template <typename F> static void each(F f) { // every watched cell: f(its number among them, its place in the picture)
    for (int y = 0, k = 0; y < H; y++) // every fourth cell of a row, a different four from row to row
      for (int i = y * W + (y * 3 & 3), end = (y + 1) * W; i < end; i += WATCH_EVERY, k++) f(k, i);
  }
  void take(int pattern, uint32_t ms) {
    each([&](int k, int i) { was[k] = looks(pattern, cell[i]); });
    memset(done, 0, sizeof done), n = counted = 0, taken = ms;
  }
  // After a generation of `pattern` (a kind of spirals: SPIRALS), at time ms; gen counts the generations.
  bool at(int pattern, uint32_t ms, uint32_t gen) {
    if (knobs.settled_change < 1 || !watched(pattern)) return begun = false;
    if (!begun) return begun = true, take(pattern, ms), since = ms, since_gen = gen, look_at = ms + LOOK_MS, false;
    // Ten looks a second are plenty for a wait counted in seconds, and a look is not free: a
    // quarter of the cells, on a board that some patterns already keep busy.
    if ((int32_t)(ms - look_at) < 0) return false;
    look_at = ms + LOOK_MS;
    each([&](int k, int i) {
      if (!(done[k >> 3] >> (k & 7) & 1) && looks(pattern, cell[i]) != was[k]) done[k >> 3] |= 1 << (k & 7), n++;
    });
    // (The more cells are done, the fewer are left that could show anything new: so less is asked for.)
    const int allowed = knobs.settled_change * WATCHED / 1000;
    if (n - counted > allowed * (WATCHED - n) / WATCHED) {
      counted = n, since = ms, since_gen = gen;
      // nearly all of it has changed, or `was` is a long time ago: watch from here instead
      const bool lively = n > WATCHED * 3 / 4;
      if (lively || ms - taken > 6 * settled_ms()) take(pattern, ms);
      if (lively) look_at = ms + LIVELY_MS; // (and no need to look again so soon: it is plainly not settling)
      return false;
    }
    return settled_ms() && ms - since >= settled_ms() && gen - since_gen >= 60;
  }
};
inline NothingNew watch;

// How many generations a start runs for, settled or not (0: for ever).
inline uint32_t lifetime(int pattern) {
  return pattern == px::RULES ? (uint32_t)knobs.rule_screens * H : (uint32_t)knobs.restart_after;
}

// At most one generation, if one is due at `ms`. `speed` is in tenths of a generation a
// second: 600 is 60 a second, 1 is one every ten seconds, 0 is stopped. Returns true if the cells changed.
// Call it for every pattern: for the others it does nothing.
inline bool advance(int pattern, uint32_t ms, int speed) {
  static int tint_held = -1, paced;
  static uint32_t due, part, turned;
  static Settled settled;
  now_ms = ms;
  if (pattern < px::LIFE) return showing = -1, false;
  if (afresh) showing = -1, afresh = false;
  if (pattern != showing) return showing = pattern, seed(pattern), settled = {}, watch.begun = false, due = ms, part = 0, tint_held = knobs.tint, true;
  if (speed < 1) return paced = 0, false; // stopped: the picture holds (a fresh start, above, is still made)
  if (speed != paced) { // the speed has been changed: the generation that was due long from now is due sooner
    paced = speed;
    if ((int32_t)(due - ms) > 10000 / speed) due = ms + 10000 / speed, part = 0;
  }
  if ((int32_t)(ms - due) < 0) return false;
  part += 10000, due += part / speed, part %= speed; // 10000 / speed ms a generation, and nothing lost to rounding
  if ((int32_t)(ms - due) > 200) due = ms, part = 0; // far behind: carry on from here, do not race to catch up
  bool still = settled.at(step(pattern), ms);
  still |= watch.at(kind_of(pattern) >= 0 ? px::SPIRALS : pattern, ms, age); // (both are asked: each keeps its own count)
  age++, generations++;
  if (knobs.tint != tint_held && (tint_held = knobs.tint) >= 0) tint = knobs.tint; // the tint knob has just been set
  turned += knobs.tint_drift, tint += (int32_t)turned >> 8, turned &= 255;        // (and the wheel drifts, if asked)
  if (const uint32_t most = lifetime(pattern); still || (most && age >= most)) showing = -1; // start afresh at the next call
  return true;
}

// Draws an automaton's next frame: the generations that are due, four at most (the frame
// gens knob). Returns false if none was, so the picture is unchanged. Other patterns: does
// nothing, returns true. `clock` (milliseconds), if given, keeps slow generations to one a
// frame: several late ones in a frame make the picture jerk, and gain little.
inline bool draw(int pattern, uint32_t ms, uint8_t *fb, int speed, uint32_t (*clock)() = nullptr) {
  if (pattern < px::LIFE) return advance(pattern, ms, speed), true;
  const uint32_t began = clock ? clock() : 0;
  bool changed = false;
  for (int n = 0; n < knobs.frame_gens && advance(pattern, ms, speed); n++) {
    changed = true;
    if (clock && clock() - began > (uint32_t)knobs.frame_work_ms) break;
  }
  if (changed) paint(pattern, fb);
  return changed;
}

// A knob has just been changed: let the mood take it up now and not at the next generation,
// which may be seconds away, so that the next painting shows it.
inline void heed(int pattern) {
  if (kind_of(pattern) >= 0 && pattern == showing) obey();
}

} // namespace ca

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
