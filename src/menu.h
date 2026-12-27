// The knobs of the bring-up firmware and the full-screen terminal pages that edit them.
// Pure C++ (no SDK) so test/check_encode.cpp can press keys and read the pages on the host.
// A page is plain ASCII plus ANSI colour codes and fits an 80 x 24 terminal.
//
// There are three kinds of page, and Tab goes round them:
//   PANEL    the bring-up settings: timing, config registers, pins, the chip test
//   GENERAL  knobs for every pattern, and the slide pot's
//   the pattern showing: its own knobs. Another pattern, another page.
// Every number that shapes a pattern is on one of the last two, with a line saying what it does.
#pragma once
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "automata.h"
#include "mbi5353.h"
#include "pixels.h"

namespace menu {

// ---- knobs (all int so one table can edit them) ----
inline int level = 0x1000;
inline int sel[5] = {-1, -1, -1, -1, -1}; // lane, row, chip, channel, colour; -1 = all
inline int ramp;
inline int depth = 16;    // grey bits: 16..13
inline int section = 512; // GCLKs per S-PWM section: 1024, 512, 256, 128
inline int mult;          // GCLK multiplier
inline int reg2 = 0x0A00; // lowest defined current gain (the chip default is 0x0E00, 3x this)
inline int reg3 = 0x0000;
inline int gclk_khz = 25000, rate_kbps = 20000; // the fastest the menu offers; ran clean on the first panel
// The data rate's top. 25,000 is the RP2350's: the last rate that is a whole division of its
// 150 MHz clock (by 3, for each half of DCLK). Another board's build may name its own:
// Beagle/Makefile asks for 28,000, which its PRU runs as 27.8 Mbit/s.
#ifndef HUBBA_TOP_KBPS
#define HUBBA_TOP_KBPS 25000
#endif
inline int ddr = 1;      // DCLK clocks on both edges
inline int ctrl;         // CTRL pin: 0 floating, 1 low, 2 high
inline int addr = -1;    // -1 = scanning, else A-E frozen at this row
inline int le_edges = 3; // raw command: LAT high for this many DCLK edges
inline int pattern;      // px::Pattern; 0 is the chip-coordinate test the knobs above shape
// Tenths of a generation a second for the automata: 600 is 60 a second, about as fast as
// the spirals go (Kevin, 2026-11-28); 1 is one every ten seconds; 10000 is flat out for all
// of them. Plasma, rainbow, fire and sweep keep pace: 600 is their own speed.
inline int speed = 600;
inline int boot_cycle = 1; // each start shows the next pattern of px::SHOW, not the saved one
// band, row, chip, output and colour order (px::Orient), as found on the first panel:
// DATA1 is the top band, scan row 0 the bottom of a band, chip 0 and output 0 at the right, RGB
inline int orient[5] = {0, 1, 1, 1, 0};
inline int animate_min_kbps = 500; // below this data rate a frame takes over 0.4 s to load: hold still

inline uint16_t reg1() {
  return (16 - depth) << 12 | __builtin_ctz(1024 / section) << 10 | (mbi::ROWS - 1) << 5 | mult << 4;
}
inline uint32_t gclks_per_row() { return section / (mult ? 2 : 1) + 1; }

// ---- the slide pot's own knobs, and what each pot is up to ----
constexpr int POT_TOP = 4095; // a reading's range
struct PotKnobs {
  int stand_in = -1;     // "pot override": a position from the terminal, in percent, taken in place of the pot's (-1: off)
  int slack = 40;        // how far a reading must move to count (a pot's own jitter is less)
  int open_swing = 3000; // ADC counts between pulled up and pulled down, above which nothing is there. By sums:
                         // an open pin swings about 3800 and a 250 k pot at mid-travel about 2000
  // Brightness for a pot: seven doublings up to this, so the slider feels even. Half of full:
  // what the panel draws at full white has never been measured, so raise it only with the
  // supply's current in view.
  int level_top = 32768;
  int speed_low = 10, speed_top = 600; // speed for a pot, bottom and top (tenths), in equal ratios between
  // "speed + next" (Kevin's first choice for the single slider): see SpeedAndPattern
  int split_low = 45, split_high = 55; // percent of travel: between them nothing happens
  int split_top = 400;                 // the speed just under the low mark (tenths)
  int split_rest_ms = 200;             // the slider must rest this long before its speed is taken
  int show_slowest_s = 30, show_quickest_s = 2; // between patterns: just over the high mark, and at the top
  // How much of a knob a pot covers. 0, usual: the handy part of it (the knobs go much further
  // than a slider can usefully reach: see Item::pot_lo). 1, whole: all of it, end to end.
  int whole = 0;
};
inline PotKnobs potk;

// The on-screen menu's own knobs (osd.h draws it; main.cpp reads the encoder and the buttons).
struct ScreenKnobs {
  int timeout_s = 20; // it closes itself after this long with no control touched (0: it stays)
  int place = 0;      // 0: along the bottom of the picture, 1: along the top
  int enc_steps = 4;  // changes of the encoder's two pins to one click of it: 4 for most, 2 or 1 for some
};
inline ScreenKnobs screenk;

// One pot doing two jobs. In its lower half it sets the speed. Pushed into its upper half it
// changes the pattern: once as it crosses, and again and again for as long as it stays
// there, the higher the sooner, so parked up high it is a slide show. The speed is taken
// only once the slider has rested a moment, so a push up through the lower half does not
// drag the speed to the top on its way.
struct SpeedAndPattern {
  int held = -1;   // the reading, or -1 with no pot
  bool up = false; // in the upper half
  uint32_t moved_ms = 0, changed_ms = 0;

  // A reading (0..POT_TOP, or -1: no pot) at time ms. Returns the speed to set (tenths of a
  // generation a second), or 0 for none; `change` comes back true when the pattern should move on.
  int at(int reading, uint32_t ms, bool &change) {
    const int LOW = POT_TOP * potk.split_low / 100;
    const int HIGH = potk.split_high > potk.split_low ? POT_TOP * potk.split_high / 100 : LOW + 1;
    const int64_t SLOWEST_MS = potk.show_slowest_s * 1000ll, QUICKEST_MS = potk.show_quickest_s * 1000ll; // (either may be the longer)
    change = false;
    if (reading < 0) return held = -1, 0;
    const bool first = held < 0;
    if (first || abs(reading - held) > potk.slack) held = reading, moved_ms = ms;
    if (first) up = held > (LOW + HIGH) / 2, changed_ms = ms; // found already up: start the slide show's wait, change nothing yet
    if (!up && held > HIGH) up = change = true, changed_ms = ms;
    else if (up && held < LOW) up = false;
    else if (up && (int64_t)(ms - changed_ms) >= SLOWEST_MS - (SLOWEST_MS - QUICKEST_MS) * (held > HIGH ? held - HIGH : 0) / (POT_TOP - HIGH > 0 ? POT_TOP - HIGH : 1))
      change = true, changed_ms = ms;
    if (up || held > LOW || ms - moved_ms < (uint32_t)potk.split_rest_ms) return 0;
    return 10 + held * (potk.split_top - 10) / (LOW > 0 ? LOW : 1); // 1.0 at the bottom
  }
};

enum { JOB_OWN, JOB_NOTHING, JOB_LEVEL, JOB_SPEED, JOB_SPLIT, JOB_KNOBS }; // and from JOB_KNOBS up, one job for each knob a pot may have
struct Pot {
  int job = JOB_OWN;   // what it sets: the "pot sets" item
  int reading = -1;    // where it stands, 0..POT_TOP, steadied (it follows the pin only by more than the slack); -1: no pot there
  int *sets = nullptr; // the value it was setting last time round, or nullptr
  int asleep_at = -1;  // what it was setting has been set from the terminal instead: the pot says nothing more until
                       // it has moved from this reading. -1: awake
  SpeedAndPattern split;
};
constexpr int N_POTS = 8; // one, as built; eight with the CD4051 (main.cpp, POT_SWITCH)
inline Pot pots[N_POTS];

// ---- the table ----
enum : uint8_t { FX_FRAME = 1, FX_CONFIG = 2, FX_SCAN = 4, FX_DATA = 8, FX_CTRL = 16, FX_ADDR = 32, FX_LE = 64, FX_PAINT = 128 };
enum Act : int8_t { ACT_NONE = -1, ACT_INIT, ACT_ALL_ON, ACT_ALL_OFF, ACT_METER, ACT_SAVE, ACT_DEFAULTS, ACT_AFRESH, ACT_KNOB_DEFAULTS,
                    ACT_PRESET_SAVE, ACT_PRESET_LOAD };
// K_TENTHS: kept in tenths, shown and typed with a decimal point. K_COUNTS: a set of the counts 0 to 8,
// bit n for n, shown and typed as its digits ("23"). K_JOB: one of the pot's jobs, by name.
// K_SLOT: a preset's number, 1 to as far as they go (preset_top), shown with what it holds.
enum Kind : uint8_t { K_NUM, K_LOG, K_POW2, K_STEP125, K_HEX, K_ACTION, K_TENTHS, K_COUNTS, K_JOB, K_SLOT };

// Where an item shows. Nowhere said: on the PANEL page.
constexpr uint32_t GENERAL = 1u << 31;                // the GENERAL page
constexpr uint32_t on(int p) { return 1u << p; }      // pattern p's page
constexpr uint32_t ANY_PATTERN = (1u << px::N_PATTERNS) - 1;
constexpr uint32_t SPIRAL_KINDS = on(px::SPIRALS) | on(px::PATCHWORK) | on(px::SQUARES) | on(px::SPIRALS_WHITE) | on(px::VIVID);

constexpr int NO_END = INT32_MIN;
struct Item {
  const char *group, *name; // group: only on the first item of a section
  int *val;
  int lo, hi; // K_ACTION: lo is the Act
  Kind kind;
  uint8_t fx = 0;                     // what the firmware must redo when the value changes
  const char *const *names = nullptr; // words for lo..hi
  const char *neg = nullptr;          // word for -1
  const char *unit = nullptr;
  int mask = 0;         // edit only these bits of *val
  bool confirm = false; // arrows only propose, Enter commits: for pins whose job is unknown
  uint8_t since = 0;    // the settings layout that first had this item (see LAYOUT)
  // From here on: set by the calls below, not by position.
  const char *what = nullptr; // what it does, in a line
  uint32_t pages = 0;         // the knob pages it is on (GENERAL, on(pattern)); 0: a PANEL item
  bool too = false;           // a PANEL item that is on every knob page as well
  const char *zero = nullptr; // word for 0
  bool per_kind = false;      // it has a value for each kind of spirals; val is that of ca::KINDS[0]
  bool own = false;           // its pattern's own knob: the one the pot sets there unless told otherwise
  bool no_pot = false;        // never a pot's
  int least = 0;              // lo is a word (-1: "wanders") and the numbers begin here, not at 0
  // Where a pot's travel begins and ends, when that is short of lo and hi (NO_END: at lo, at hi).
  // The knobs go as far as the code can take them, which is much further than is any use on a
  // slider: these are the handy part. "pot range" set to whole ignores them.
  int pot_lo = NO_END, pot_hi = NO_END;
  bool rig = false;           // it belongs to the board and its wiring, not to the picture: no preset keeps it
  bool unkept = false;        // not kept at all: it starts at its default every time

  constexpr Item says(const char *text) const { Item i = *this; return i.what = text, i; }
  constexpr Item everywhere() const { Item i = *this; return i.too = true, i; }
  constexpr Item or_zero(const char *word) const { Item i = *this; return i.zero = word, i; }
  constexpr Item in(const char *units) const { Item i = *this; return i.unit = units, i; }
  constexpr Item each_kind() const { Item i = *this; return i.per_kind = true, i; }
  constexpr Item its_own(int top = NO_END) const { Item i = *this; return i.own = true, i.pot_hi = top, i; }
  constexpr Item pot(int from, int to) const { Item i = *this; return i.pot_lo = from, i.pot_hi = to, i; }
  constexpr Item from(int number) const { Item i = *this; return i.least = number, i; }
  constexpr Item not_pots() const { Item i = *this; return i.no_pot = true, i; }
  constexpr Item of_rig() const { Item i = *this; return i.rig = true, i; }
  constexpr Item not_kept() const { Item i = *this; return i.unkept = true, i; }
  constexpr Item redo(uint8_t effects) const { Item i = *this; return i.fx = effects, i; }
};

// An item of the knob pages. A change repaints the automaton's picture unless redo() says otherwise.
constexpr Item knob(const char *group, const char *name, int *val, int lo, int hi, uint32_t pages, const char *what,
                    Kind kind = K_NUM, const char *const *names = nullptr, const char *neg = nullptr) {
  Item i{group, name, val, lo, hi, kind, FX_PAINT, names, neg};
  return i.pages = pages, i.what = what, i;
}
constexpr Item action(const char *group, const char *name, Act act, uint32_t pages, const char *what) {
  Item i{group, name, nullptr, act, 0, K_ACTION};
  return i.pages = pages, i.what = what, i;
}

inline const char *const OFF_ON[] = {"off", "on"};
inline const char *const COLOUR[] = {"all", "red", "green", "blue"};
inline const char *const EDGES[] = {"rising only", "both"};
inline const char *const CTRL_WORDS[] = {"floating", "low", "high"};
inline const char *const GAIN[] = {"low", "high"};
inline const char *const PATTERNS[] = {"chip test", "orientation", "colour bars", "plasma",
                                       "rainbow",   "fire",        "sweep",       "USB video",
                                       "saved image", "life",      "RPS turf war", "spirals",
                                       "Brian's Brain", "Langton ants", "1-D rules",
                                       "patchwork",     "squares",      "spirals white", "vivid spirals",
                                       "forest fire",   "fish & sharks", "sandpile",     "crystal",
                                       "phase swirls",  "generations"};
static_assert(sizeof PATTERNS / sizeof *PATTERNS == px::N_PATTERNS, "every pattern needs its name");
inline const char *const BAND_ORDER[] = {"1 at top", "1 at bottom"};
inline const char *const ROW_ORDER[] = {"0 at top", "0 at bottom"};
inline const char *const SIDE_ORDER[] = {"0 at left", "0 at right"};
inline const char *const COLOUR_ORDER[] = {"RGB", "RBG", "GRB", "GBR", "BRG", "BGR"};
inline const char *const LOOK_WORDS[] = {"wanders",      "tight diamond", "small zigzags", "broad diamond", "square mazes",
                                         "big squares",  "giant bands",   "speckled",      "smooth clouds"}; // ca::LOOKS, after "wanders"
static_assert(sizeof LOOK_WORDS / sizeof *LOOK_WORDS == ca::N_LOOKS + 1, "every look needs its name");
inline const char *const NEIGHBOUR_WORDS[] = {"wanders", "four", "eight"};
inline const char *const POT_RANGES[] = {"usual", "whole"};
inline const char *const LIFE_STARTS[] = {"any", "soup", "mirrored soup", "shapes", "glider guns", "a line"};
inline const char *const RULE_STARTS[] = {"either", "one cell", "random row"};
inline const char *const FIRE_SIDES[] = {"four", "eight"};
inline const char *const MENU_PLACES[] = {"bottom", "top"};
inline const char *const SAND_DROPS[] = {"either", "the middle", "a few places", "anywhere"};
inline const char *const CRYSTAL_SEEDS[] = {"any", "the middle", "a few specks", "the floor"};
inline const char *const GEN_WORDS[] = {"picks", "Star Wars", "Bloomerang", "Caterpillars", "Fireworks", "Faders", "Sticks", "BelZhab", "Cooties", "own"};
static_assert(sizeof GEN_WORDS / sizeof *GEN_WORDS == ca::N_GEN_RULES + 2, "a word for every rule, with picks before them and own after");
inline const char *const GEN_STARTS[] = {"the rule's", "soup", "a patch", "specks"};

// Presets: pictures kept on the board, as many as its file system has room for (main.cpp has
// the files). The "preset" item picks one by number, and its words say what that one holds
// ("3 life", "4 empty"). The numbers go one past the last that holds anything: there is
// always a free one at the end, and saving there adds another after it.
// main.cpp keeps the next three: it knows what is on the board.
inline int preset_slot = 1;
inline int preset_top = 1;        // the free one at the end
inline int preset_named = 0;      // the number preset_text is about (0: none yet)
inline char preset_text[24] = ""; // what that one holds, as the item shows it

constexpr int COLUMN_ROWS = 17, PAGE_CELLS = 2 * COLUMN_ROWS; // a page: two columns of 17
constexpr ca::Knobs &AUTO = ca::knobs;  // shorthands for the table
constexpr px::Knobs &PIX = px::knobs;
constexpr ca::Kind &KIND0 = ca::KINDS[0];
inline constexpr Item ITEMS[] = {
    // ---- PANEL: exactly PAGE_CELLS of them, the first 17 the left column ----
    Item{"PATTERN", "pattern", &pattern, 0, px::N_PATTERNS - 1, K_NUM, FX_FRAME, PATTERNS}.everywhere().says("what the panel shows (Space: the next show pattern)"),
    Item{nullptr, "level", &level, 0, 65535, K_LOG, FX_FRAME}.everywhere().says("brightness: the grey level of full white (+ - too)"),
    Item{nullptr, "speed", &speed, 0, 100000, K_TENTHS, 0, nullptr, nullptr, "gen/s", 0, false, 1}.everywhere().or_zero("stopped").says(
        "generations a second (< > too)"),
    // these six shape the "chip test" pattern only
    Item{"CHIPTEST", "ramp", &ramp, 0, 1, K_NUM, FX_FRAME, OFF_ON}.says("chip test: the level rises with chip x 16 + output"),
    Item{nullptr, "DATA line", &sel[0], -1, mbi::LANES - 1, K_NUM, FX_FRAME, nullptr, "all"}.says("chip test: light only this DATA line"),
    Item{nullptr, "scan row", &sel[1], -1, mbi::ROWS - 1, K_NUM, FX_FRAME, nullptr, "all"}.says("chip test: light only this scan row"),
    Item{nullptr, "chip", &sel[2], -1, mbi::CHIPS - 1, K_NUM, FX_FRAME, nullptr, "all"}.says("chip test: light only this chip of the chain"),
    Item{nullptr, "output", &sel[3], -1, mbi::CHANNELS - 1, K_NUM, FX_FRAME, nullptr, "all"}.says("chip test: light only this output of each chip"),
    Item{nullptr, "colour", &sel[4], -1, 2, K_NUM, FX_FRAME, COLOUR}.says("chip test: light only red, green or blue"),
    // these five place the pixels of every other pattern
    Item{"PANEL", "band order", &orient[0], 0, 1, K_NUM, FX_FRAME, BAND_ORDER}.says("which DATA line is the top band"),
    Item{nullptr, "row order", &orient[1], 0, 1, K_NUM, FX_FRAME, ROW_ORDER}.says("which scan row is the top of a band"),
    Item{nullptr, "chip order", &orient[2], 0, 1, K_NUM, FX_FRAME, SIDE_ORDER}.says("which end of a band chip 0 is"),
    Item{nullptr, "output order", &orient[3], 0, 1, K_NUM, FX_FRAME, SIDE_ORDER}.says("which end of a chip's 16 columns output 0 is"),
    Item{nullptr, "colour order", &orient[4], 0, 5, K_NUM, FX_FRAME, COLOUR_ORDER}.says("which LEDs the chips' R, G and B outputs drive"),
    Item{"PINS", "CTRL", &ctrl, 0, 2, K_NUM, FX_CTRL, CTRL_WORDS, nullptr, nullptr, 0, true}.says("drive the CTRL pin, or let it float (Enter applies)"),
    Item{nullptr, "row address", &addr, -1, mbi::ROWS - 1, K_NUM, FX_ADDR, nullptr, "scanning"}.says("freeze the row address, or let it scan"),
    Item{nullptr, "raw LE command", &le_edges, 1, 15, K_NUM, FX_LE, nullptr, nullptr, "edges", 0, true}.says(
        "n DCLK edges of LAT: 3 VSYNC, 10 reset, 14 confirm"),
    // right column
    Item{"TIMING", "GCLK", &gclk_khz, 50, 25000, K_STEP125, FX_SCAN | FX_FRAME, nullptr, nullptr, "kHz"}.says("the grey-scale clock"),
    Item{nullptr, "data rate", &rate_kbps, 10, HUBBA_TOP_KBPS, K_STEP125, FX_DATA, nullptr, nullptr, "kbit/s"}.says("how fast a frame is clocked into the chips"),
    Item{nullptr, "DCLK edges", &ddr, 0, 1, K_NUM, FX_DATA | FX_FRAME, EDGES}.says("data clocked on both edges, or the rising one only"),
    Item{"CONFIG", "grey bits", &depth, 13, 16, K_NUM, FX_CONFIG}.says("config register 1: the PWM depth"),
    Item{nullptr, "PWM section", &section, 128, 1024, K_POW2, FX_CONFIG, nullptr, nullptr, "GCLKs"}.says("config register 1: GCLKs in a PWM section"),
    Item{nullptr, "GCLK multiplier", &mult, 0, 1, K_NUM, FX_CONFIG, OFF_ON}.says("config register 1: the chips double GCLK"),
    Item{nullptr, "current gain", &reg2, 0, 1, K_NUM, FX_CONFIG, GAIN, nullptr, nullptr, 0x0400}.says("config register 2: high is 3 x the LED current (g too)"),
    Item{nullptr, "fine gain", &reg2, 0, 7, K_NUM, FX_CONFIG, nullptr, nullptr, nullptr, 0x01C0}.says("config register 2: the fine gain field"),
    Item{nullptr, "reg2 raw", &reg2, 0, 0xFFFF, K_HEX, FX_CONFIG}.says("config register 2, whole, in hex"),
    Item{nullptr, "reg3 raw", &reg3, 0, 0xFFFF, K_HEX, FX_CONFIG}.says("config register 3, whole, in hex"),
    Item{"STARTUP", "boot cycle", &boot_cycle, 0, 1, K_NUM, 0, OFF_ON, nullptr, nullptr, 0, false, 1}.says(
        "on: each start shows the next show pattern. Off: the saved one"),
    Item{"ACTIONS", "re-init panel", nullptr, ACT_INIT, 0, K_ACTION}.says("write the config and the frame again"),
    Item{nullptr, "all outputs on", nullptr, ACT_ALL_ON, 0, K_ACTION}.says("the chips' own test command: every output on"),
    Item{nullptr, "all outputs off", nullptr, ACT_ALL_OFF, 0, K_ACTION}.says("the chips' own test command: every output off"),
    Item{nullptr, "continuity meter", nullptr, ACT_METER, 0, K_ACTION}.says("probe wires on GP26 and GP27; any letter stops it"),
    Item{nullptr, "save settings", nullptr, ACT_SAVE, 0, K_ACTION}.everywhere().says("keep all the pages' values for the next start (blinks the panel)"),
    Item{nullptr, "factory defaults", nullptr, ACT_DEFAULTS, 0, K_ACTION}.says("forget what was saved: the defaults return at a restart"),

    // ---- GENERAL: every pattern's ----
    knob("RUN", "restart after", &AUTO.restart_after, 0, 100000000, GENERAL, "generations before a fresh start", K_STEP125).or_zero("never").in("gens").pot(0, 1000000),
    knob(nullptr, "settled wait", &AUTO.settled_s, 0, 86400, GENERAL, "how long a settled picture stays").or_zero("never").in("s").pot(0, 3600),
    knob(nullptr, "settled change", &AUTO.settled_change, 0, 500, GENERAL, "settled too, with less than this of it new", K_TENTHS).or_zero("off").in("%").pot(0, 50),
    knob(nullptr, "frame gens", &AUTO.frame_gens, 1, 1000, GENERAL, "most generations worked out before a picture is shown").pot(1, 64),
    knob(nullptr, "frame work ms", &AUTO.frame_work_ms, 1, 2000, GENERAL, "a frame takes on no more generations after this long").pot(1, 500),
    knob(nullptr, "tint", &AUTO.tint, -1, 255, GENERAL, "where on the colour wheel a start's colours begin", K_NUM, nullptr, "random"),
    knob(nullptr, "tint drift", &AUTO.tint_drift, -10000, 10000, GENERAL, "the colour wheel turns this far in 256 generations").pot(-255, 255),
    knob(nullptr, "gamma", &PIX.gamma, 5, 80, GENERAL, "the curve from picture values to LED brightness", K_TENTHS).redo(FX_FRAME).of_rig().pot(10, 40),
    knob(nullptr, "animate from", &animate_min_kbps, 10, 25000, GENERAL, "under this data rate the animations hold still", K_STEP125).in("kbit/s").not_pots(),
    knob("POT", "pot sets", &pots[0].job, 0, 0, GENERAL, "which knob the slide pot on GP26 sets", K_JOB).redo(0).of_rig(),
    knob(nullptr, "pot range", &potk.whole, 0, 1, GENERAL, "usual: the handy part of a knob. Whole: all of it, end to end", K_NUM, POT_RANGES).redo(0).not_pots(),
    knob(nullptr, "pot override", &potk.stand_in, -1, 100, GENERAL, "a pot position from here, taken in place of the pot's", K_NUM, nullptr, "off").in("%").redo(0).not_pots(),
    knob(nullptr, "pot slack", &potk.slack, 0, 4095, GENERAL, "ADC counts (of 4095) the pot must move to count").redo(0).not_pots(),
    knob(nullptr, "pot open swing", &potk.open_swing, 1, 4095, GENERAL, "pulled up less pulled down over this: no pot there").redo(0).not_pots(),
    knob(nullptr, "pot level top", &potk.level_top, 256, 65535, GENERAL, "brightness at the pot's top. Mind the supply!", K_LOG).redo(0).not_pots(),
    knob(nullptr, "pot speed low", &potk.speed_low, 1, 100000, GENERAL, "speed at the pot's bottom, if it sets speed", K_TENTHS).in("gen/s").redo(0).not_pots(),
    knob(nullptr, "pot speed top", &potk.speed_top, 1, 100000, GENERAL, "speed at the pot's top, if it sets speed", K_TENTHS).in("gen/s").redo(0).not_pots(),
    knob(nullptr, "split low %", &potk.split_low, 1, 98, GENERAL, "speed + next: under this the pot sets the speed").redo(0).not_pots(),
    knob(nullptr, "split high %", &potk.split_high, 2, 99, GENERAL, "speed + next: over this it steps the pattern").redo(0).not_pots(),
    knob(nullptr, "split top speed", &potk.split_top, 10, 100000, GENERAL, "speed + next: the speed just under the mark", K_TENTHS).in("gen/s").redo(0).not_pots(),
    knob(nullptr, "split rest ms", &potk.split_rest_ms, 0, 60000, GENERAL, "speed + next: it must rest this long to set speed").redo(0).not_pots(),
    knob(nullptr, "show slowest s", &potk.show_slowest_s, 1, 86400, GENERAL, "speed + next: seconds a pattern just over the high mark").redo(0).not_pots(),
    knob(nullptr, "show quickest s", &potk.show_quickest_s, 1, 86400, GENERAL, "speed + next: seconds a pattern, at the pot's top").redo(0).not_pots(),
    knob("SCREEN", "menu timeout", &screenk.timeout_s, 0, 3600, GENERAL, "the on-screen menu closes when left this long").or_zero("stays").in("s").redo(0).not_pots().of_rig(),
    knob(nullptr, "menu place", &screenk.place, 0, 1, GENERAL, "where on the picture the on-screen menu is drawn", K_NUM, MENU_PLACES).redo(0).not_pots().of_rig(),
    knob(nullptr, "encoder steps", &screenk.enc_steps, 1, 4, GENERAL, "pin changes to a click of the encoder (most: 4)", K_POW2).redo(0).not_pots().of_rig(),

    // ---- the pattern showing ----
    knob("LIFE", "life born", &AUTO.life_born, 0, 511, on(px::LIFE), "a dead cell is born with this many live neighbours", K_COUNTS),
    knob(nullptr, "life stays", &AUTO.life_stays, 0, 511, on(px::LIFE), "a live cell lives on with this many live neighbours", K_COUNTS),
    knob(nullptr, "life start", &AUTO.life_start, -1, 4, on(px::LIFE), "what a fresh start begins from (n: start afresh)", K_NUM, LIFE_STARTS),
    knob(nullptr, "soup %", &AUTO.life_soup, 0, 100, on(px::LIFE), "live cells in a hundred, in a soup start").pot(1, 100),
    knob(nullptr, "mirror soup %", &AUTO.life_mirror, 0, 100, on(px::LIFE), "live cells in a hundred, in a mirrored soup start").pot(1, 100),
    knob(nullptr, "life sparks", &AUTO.life_sparks, 0, 5000, on(px::LIFE), "cells switched on at random every generation").its_own(100),
    knob(nullptr, "life spark gap", &AUTO.life_spark_every, 0, 36000, on(px::LIFE), "the sparks come only once in this long", K_TENTHS).or_zero("none").in("s").pot(0, 600),
    knob(nullptr, "white gens", &AUTO.life_white, 0, 255, on(px::LIFE), "a newborn cell is white for this many generations"),
    knob(nullptr, "hue per gen", &AUTO.life_hue_step, 0, 255, on(px::LIFE), "an ageing cell moves this far round the colour wheel").pot(0, 32),
    knob(nullptr, "hue ages", &AUTO.life_hue_ages, 1, 255, on(px::LIFE), "a cell's colour stops changing at this age"),

    knob("RPS", "rps colours", &AUTO.rps_colours, 3, ca::RPS_MOST, on(px::RPS), "how many colours fight (3: rock, paper, scissors)").its_own().pot(3, 32),
    knob(nullptr, "rps seeds", &AUTO.rps_seeds, 0, 5000, on(px::RPS), "2 x 2 squares of a random colour put in each generation").pot(0, 200),
    knob(nullptr, "rps seed gap", &AUTO.rps_seed_every, 0, 36000, on(px::RPS), "the seeds go in only once in this long", K_TENTHS).or_zero("none").in("s").pot(0, 600),
    knob(nullptr, "rps eaten by", &AUTO.rps_reach, -1, ca::RPS_MOST - 1, on(px::RPS), "how many colours ahead of it eat a colour", K_NUM, nullptr, "half ring").from(1).pot(1, 15),
    knob(nullptr, "rps needs", &AUTO.rps_need, 0, 8, on(px::RPS), "eaters among a cell's 8 neighbours for it to be eaten"),
    knob(nullptr, "rps needs more", &AUTO.rps_spread, 0, 8, on(px::RPS), "...plus up to this many more, drawn for each cell"),

    // spirals and its kinds: these seventeen have a value for each of the five patterns
    knob("KIND", "looks allowed", &KIND0.looks, 1, 255, SPIRAL_KINDS, "the looks its mood may take: bit n is look n", K_HEX).each_kind(),
    knob(nullptr, "white from", &KIND0.white, 0, 255, SPIRAL_KINDS, "its paleness wanders over this plus 0 to 2 steps").each_kind(),
    knob(nullptr, "white step", &KIND0.white_step, 0, 255, SPIRAL_KINDS, "the size of a step of its paleness").each_kind().pot(0, 127),
    knob(nullptr, "dark from", &KIND0.dark, 0, 255, SPIRAL_KINDS, "its dark bands wander over this plus 0 to 2 steps").each_kind(),
    knob(nullptr, "dark step", &KIND0.dark_step, 0, 255, SPIRAL_KINDS, "the size of a step of its dark bands").each_kind().pot(0, 127),
    knob(nullptr, "white bands", &KIND0.white_bands, 0, 1, SPIRAL_KINDS, "paleness in two bands of the wheel, not on every colour", K_NUM, OFF_ON).each_kind(),
    knob(nullptr, "maps", &KIND0.overlay, 0, 1, SPIRAL_KINDS, "the mood differs from place to place, as in patchwork", K_NUM, OFF_ON).each_kind(),
    knob("HOLD", "look", &KIND0.look, -1, ca::N_LOOKS - 1, SPIRAL_KINDS, "colours, reach and neighbours: diamonds to clouds", K_NUM, LOOK_WORDS).each_kind(),
    knob(nullptr, "colours", &KIND0.colours, -1, ca::MOST_COLOURS, SPIRAL_KINDS, "how many colours are in the ring, whatever the look", K_NUM, nullptr, "wanders").from(2).each_kind().pot(2, 32),
    knob(nullptr, "reach", &KIND0.reach, -1, ca::MOST_COLOURS - 1, SPIRAL_KINDS, "a cell is eaten by colours up to this many ahead", K_NUM, nullptr, "wanders").from(1).each_kind().pot(1, 8),
    knob(nullptr, "neighbours", &KIND0.neighbours, -1, 1, SPIRAL_KINDS, "which of the cells round a cell may eat it", K_NUM, NEIGHBOUR_WORDS).each_kind(),
    knob(nullptr, "spiral share", &KIND0.share, -1, 100, SPIRAL_KINDS, "how much of the picture may be spiral", K_NUM, nullptr, "wanders").in("%").each_kind(),
    knob(nullptr, "noise size", &KIND0.noise, -1, 40, SPIRAL_KINDS, "one-colour areas 2n+1 across fill with noise", K_NUM, nullptr, "wanders").or_zero("no noise").each_kind().pot(0, 6),
    knob(nullptr, "white", &KIND0.hold_white, -1, 255, SPIRAL_KINDS, "how far the white bands go (255: all the way)", K_NUM, nullptr, "wanders").each_kind(),
    knob(nullptr, "dark", &KIND0.hold_dark, -1, 255, SPIRAL_KINDS, "how far the dark bands go (255: all the way)", K_NUM, nullptr, "wanders").each_kind(),
    knob(nullptr, "band width", &KIND0.width, -1, 255, SPIRAL_KINDS, "how far a band reaches (64: to the next band)", K_NUM, nullptr, "by map").each_kind().pot(0, 128),
    knob(nullptr, "heat", &KIND0.heat, 0, 255, SPIRAL_KINDS, "of 256 cells that could move on, this many hesitate").each_kind().its_own(96),
    knob("SPIRALS", "swirl score", &AUTO.swirl_score, 1, 255, SPIRAL_KINDS, "how steadily a cell must move on to count as spiral"),
    knob(nullptr, "change after", &AUTO.change_after, 1, 10000000, SPIRAL_KINDS, "the mood changes after this many...", K_STEP125).in("gens").pot(1, 100000),
    knob(nullptr, "change spread", &AUTO.change_spread, 0, 10000000, SPIRAL_KINDS, "...plus up to this many more", K_STEP125).in("gens").pot(0, 100000),
    knob(nullptr, "noise most", &AUTO.noise_most, 1, 40, SPIRAL_KINDS, "a wandering noise size goes from 1 to this").pot(1, 6),
    knob(nullptr, "share 1/n from", &AUTO.share_from, 1, 1000, SPIRAL_KINDS, "a wandering share is one n-th of the picture: n from...").pot(1, 64),
    knob(nullptr, "share 1/n to", &AUTO.share_to, 1, 1000, SPIRAL_KINDS, "...to this").pot(1, 64),
    knob("MAPS", "maps slower", &AUTO.maps_slower, 1, 100, SPIRAL_KINDS, "with maps, the mood changes this many times less often").pot(1, 20),
    knob(nullptr, "map blob", &AUTO.map_space, 8, 2000, SPIRAL_KINDS, "how big the maps' blobs are").in("px").pot(8, 320),
    knob(nullptr, "map pace", &AUTO.map_time, 1, 10000000, SPIRAL_KINDS, "generations for a place to turn into another", K_STEP125).in("gens").pot(10, 100000),
    knob(nullptr, "map turn", &AUTO.map_turn, 0, 14, SPIRAL_KINDS, "the wheel's turn from place to place: 5 full, 7 a quarter").pot(4, 9),
    knob(nullptr, "band thin", &AUTO.band_thin, 1, 255, SPIRAL_KINDS, "the thinnest bands the width map gives").pot(4, 128),
    knob(nullptr, "band wide", &AUTO.band_wide, 1, 255, SPIRAL_KINDS, "the widest bands the width map gives").pot(4, 128),
    knob(nullptr, "map cut", &AUTO.map_cut, 0, 255, SPIRAL_KINDS, "a map gives no white or dark below this (of 255)"),
    knob(nullptr, "map gain", &AUTO.map_gain, 1, 255, SPIRAL_KINDS, "...and this steeply more above it").pot(1, 16),

    knob("BRAIN", "brain fires at", &AUTO.brain_fires, 0, 511, on(px::BRAIN), "a ready cell fires with this many firing neighbours", K_COUNTS),
    knob(nullptr, "brain rest", &AUTO.brain_rest, 1, 250, on(px::BRAIN), "generations a cell rests after it has fired").pot(1, 8),
    knob(nullptr, "brain soup %", &AUTO.brain_soup, 0, 100, on(px::BRAIN), "cells firing in a hundred, at a fresh start").pot(1, 100),
    knob(nullptr, "brain sparks", &AUTO.brain_sparks, 0, 5000, on(px::BRAIN), "ready cells set firing at random every generation").its_own(100),

    knob(nullptr, "brain spark gap", &AUTO.brain_spark_every, 0, 36000, on(px::BRAIN), "the sparks come only once in this long", K_TENTHS).or_zero("none").in("s").pot(0, 600),

    knob("ANTS", "ants", &AUTO.ants, 0, ca::MOST_ANTS, on(px::ANTS), "how many ants (2 to 4: drawn afresh at each start)").or_zero("2 to 4").pot(0, 16),
    knob(nullptr, "ant steps", &AUTO.ant_steps, 1, 20000, on(px::ANTS), "steps every ant takes in a generation", K_STEP125).its_own(400),

    knob("RULES", "rule", &AUTO.rule, -1, 255, on(px::RULES), "the rule's number (picks: one of ten good ones)", K_NUM, nullptr, "picks").its_own(),
    knob(nullptr, "rule start", &AUTO.rule_start, -1, 1, on(px::RULES), "what the first row is (n: start afresh)", K_NUM, RULE_STARTS),
    knob(nullptr, "rule screens", &AUTO.rule_screens, 1, 1000000, on(px::RULES), "screens scrolled before a fresh start").pot(1, 1000),
    knob(nullptr, "rule hue step", &AUTO.rule_hue, 0, 255, on(px::RULES), "each new row moves this far round the colour wheel").pot(0, 32),

    // the six of 2026-11-29
    knob("FOREST", "forest growth", &AUTO.forest_growth, 0, 10000, on(px::FOREST), "of 10000 bare cells, this many sprout each generation").pot(1, 200),
    knob(nullptr, "forest lightning", &AUTO.forest_lightning, 0, 1000000, on(px::FOREST), "of a million trees, this many are struck each gen", K_STEP125).its_own(100),
    knob(nullptr, "forest spread %", &AUTO.forest_spread, 0, 100, on(px::FOREST), "a tree catches from each neighbour alight this often"),
    knob(nullptr, "forest sides", &AUTO.forest_sides, 0, 1, on(px::FOREST), "fire crosses to the four cells beside it, or all eight", K_NUM, FIRE_SIDES),

    knob("SEA", "fish breed", &AUTO.fish_breed, 1, 120, on(px::SEA), "generations between a fish's young").pot(1, 20),
    knob(nullptr, "shark breed", &AUTO.shark_breed, 1, 120, on(px::SEA), "generations between a shark's young").pot(1, 40),
    knob(nullptr, "shark starve", &AUTO.shark_starve, 1, 255, on(px::SEA), "generations a shark lasts on one fish").its_own(16),
    knob(nullptr, "sea fish %", &AUTO.sea_fish, 0, 100, on(px::SEA), "cells in a hundred that start as fish (n: start afresh)"),
    knob(nullptr, "sea sharks %", &AUTO.sea_sharks, 0, 100, on(px::SEA), "cells in a hundred that start as sharks"),
    knob(nullptr, "sea restock", &AUTO.sea_restock, 0, 5000, on(px::SEA), "how many arrive when the fish or sharks have died out").pot(0, 200),

    knob("SAND", "sand grains", &AUTO.sand_grains, 0, 1000, on(px::SAND), "grains dropped each generation").its_own(24),
    knob(nullptr, "sand sweeps", &AUTO.sand_sweeps, 1, 50, on(px::SAND), "times a generation that every pile of four topples").pot(1, 12),
    knob(nullptr, "sand drops", &AUTO.sand_drops, -1, 2, on(px::SAND), "where the grains fall (n: start afresh)", K_NUM, SAND_DROPS),
    knob(nullptr, "sand places", &AUTO.sand_places, 0, ca::MOST_PLACES, on(px::SAND), "how many places \"a few\" is").or_zero("2 to 5"),

    knob("CRYSTAL", "crystal stick %", &AUTO.crystal_stick, 1, 100, on(px::CRYSTAL), "a speck touching the crystal joins it this often").its_own(),
    knob(nullptr, "crystal walkers", &AUTO.crystal_walkers, 0, ca::MOST_WALKERS, on(px::CRYSTAL), "specks wandering at once"),
    knob(nullptr, "crystal steps", &AUTO.crystal_steps, 1, 50, on(px::CRYSTAL), "steps every speck takes in a generation").pot(1, 10),
    knob(nullptr, "crystal seeds", &AUTO.crystal_seeds, -1, 2, on(px::CRYSTAL), "what it grows from (n: start afresh)", K_NUM, CRYSTAL_SEEDS),
    knob(nullptr, "crystal fill %", &AUTO.crystal_fill, 1, 100, on(px::CRYSTAL), "it stops growing with this much of the picture taken"),
    knob(nullptr, "crystal hue", &AUTO.crystal_hue, 1, 1000, on(px::CRYSTAL), "cells that join before the colour moves a step").pot(1, 100),
    knob(nullptr, "crystal dust", &AUTO.crystal_dust, 0, 255, on(px::CRYSTAL), "how bright the wandering specks are drawn").or_zero("unseen"),

    knob("PHASES", "phase coupling", &AUTO.phase_coupling, 0, 255, on(px::PHASES), "how hard a cell is pulled into step with its neighbours"),
    knob(nullptr, "phase lag", &AUTO.phase_lag, 0, 255, on(px::PHASES), "...or to this far behind them: 0 calm, 32 curls, 45 boils").its_own(40),
    knob(nullptr, "phase turn", &AUTO.phase_turn, -5000, 5000, on(px::PHASES), "every cell's own pace: 65536ths of a turn a gen").pot(-1000, 1000),
    knob(nullptr, "phase spread", &AUTO.phase_spread, 0, 255, on(px::PHASES), "how far the cells' own paces differ").pot(0, 60),
    knob(nullptr, "phase noise", &AUTO.phase_noise, 0, 1000, on(px::PHASES), "a random push to every cell each generation").pot(0, 100),
    knob(nullptr, "phase colours", &AUTO.phase_colours, 1, 8, on(px::PHASES), "turns of the colour wheel to a turn of the phase"),
    knob(nullptr, "phase dark", &AUTO.phase_dark, 0, 255, on(px::PHASES), "how dark the dark band on each turn of colour is"),

    knob("GEN", "gen rule", &AUTO.gen_rule, -1, ca::N_GEN_RULES, on(px::GENERATIONS), "the rule (own: the three knobs below)", K_NUM, GEN_WORDS).its_own().pot(0, ca::N_GEN_RULES - 1),
    knob(nullptr, "gen stays", &AUTO.gen_stays, 0, 511, on(px::GENERATIONS), "own rule: a live cell stays with this many round it", K_COUNTS),
    knob(nullptr, "gen born", &AUTO.gen_born, 0, 511, on(px::GENERATIONS), "own rule: a dead cell is born with this many", K_COUNTS),
    knob(nullptr, "gen states", &AUTO.gen_states, 2, 255, on(px::GENERATIONS), "own rule: alive, dead, and the fading ones between").pot(2, 32),
    knob(nullptr, "gen start", &AUTO.gen_start, -1, 2, on(px::GENERATIONS), "what a fresh start begins from (n: start afresh)", K_NUM, GEN_STARTS),
    knob(nullptr, "gen soup %", &AUTO.gen_soup, 0, 100, on(px::GENERATIONS), "live cells in a hundred, in a soup start"),
    knob(nullptr, "gen sparks", &AUTO.gen_sparks, 0, 5000, on(px::GENERATIONS), "pairs of cells switched on at random every generation").pot(0, 100),
    knob(nullptr, "gen spark gap", &AUTO.gen_spark_every, 0, 36000, on(px::GENERATIONS), "the sparks come only once in this long", K_TENTHS).or_zero("none").in("s").pot(0, 600),

    knob("PLASMA", "plasma x", &PIX.plasma_x, -127, 127, on(px::PLASMA), "waves across the picture").pot(-16, 16),
    knob(nullptr, "plasma y", &PIX.plasma_y, -127, 127, on(px::PLASMA), "waves down the picture").pot(-16, 16),
    knob(nullptr, "plasma diagonal", &PIX.plasma_d, -127, 127, on(px::PLASMA), "waves along the diagonal").pot(-16, 16),
    knob(nullptr, "plasma ms/step", &PIX.plasma_ms, 1, 60000, on(px::PLASMA), "milliseconds a step of its clock, at speed 60").pot(1, 1000),
    knob(nullptr, "plasma colours", &PIX.plasma_div, 1, 64, on(px::PLASMA), "less is more turns of the colour wheel").its_own().pot(1, 16),

    knob("RAINBOW", "rainbow x", &PIX.rainbow_x, -127, 127, on(px::RAINBOW), "how fast the colours change across the picture").its_own().pot(-16, 16),
    knob(nullptr, "rainbow y", &PIX.rainbow_y, -127, 127, on(px::RAINBOW), "how fast the colours change down the picture").pot(-16, 16),
    knob(nullptr, "rainbow ms/step", &PIX.rainbow_ms, 1, 60000, on(px::RAINBOW), "milliseconds a step of its clock, at speed 60").pot(1, 1000),

    knob("FIRE", "fire ms/step", &PIX.fire_ms, 1, 10000, on(px::FIRE), "milliseconds a step of the fire, at speed 60").pot(1, 1000),
    knob(nullptr, "fire dark", &PIX.fire_dark, 0, 255, on(px::FIRE), "of 256 embers under the picture, this many are dark"),
    knob(nullptr, "fire cooling", &PIX.fire_cool, 256, 4000, on(px::FIRE), "more cools the flames sooner, so they stand lower").its_own(300),

    knob("SWEEP", "sweep x ms", &PIX.sweep_x_ms, 1, 600000, on(px::SWEEP), "milliseconds for the upright line to move a pixel", K_STEP125).its_own(200),
    knob(nullptr, "sweep y ms", &PIX.sweep_y_ms, 1, 600000, on(px::SWEEP), "milliseconds for the level line to move a pixel", K_STEP125).pot(1, 10000),

    // the foot of every knob page ("save settings", from the PANEL list, comes after these)
    action("ACTIONS", "start afresh", ACT_AFRESH, GENERAL | ANY_PATTERN, "start the pattern showing again, now (n does it too)"),
    action(nullptr, "knobs to default", ACT_KNOB_DEFAULTS, GENERAL | ANY_PATTERN, "every knob of these pages back to its default"),
    knob("PRESETS", "preset", &preset_slot, 1, 1, GENERAL | ANY_PATTERN, "the one the two below save to and load (the last: a new one)", K_SLOT)
        .redo(0).not_pots().not_kept(),
    action(nullptr, "save preset", ACT_PRESET_SAVE, GENERAL | ANY_PATTERN, "keep the pattern, the speed and the picture's knobs in it"),
    action(nullptr, "load preset", ACT_PRESET_LOAD, GENERAL | ANY_PATTERN, "bring them back from it (brightness and the pots stay as they are)"),
};
constexpr int N_ITEMS = sizeof ITEMS / sizeof *ITEMS;

inline const Item &item(const char *name) { // (a name that is not in the table is a bug: the host check asks for each)
  for (const Item &it : ITEMS)
    if (!strcmp(it.name, name)) return it;
  return ITEMS[0];
}
inline const Item *find(const char *name) {
  for (const Item &it : ITEMS)
    if (!strcasecmp(it.name, name)) return &it;
  return nullptr;
}

// ---- values ----
// Where an item's value is kept. `kind`: which kind of spirals (ca::kind_of), for the items with a value for each.
inline int *slot(const Item &it, int kind) {
  return it.per_kind ? (int *)((char *)it.val + (kind < 0 ? 0 : kind) * sizeof(ca::Kind)) : it.val;
}
inline int now_kind() { return ca::kind_of(pattern); }
inline int get(const Item &it, int kind) {
  if (!it.val) return 0; // an action: it holds nothing
  const int v = *slot(it, kind);
  return it.mask ? (v & it.mask) >> __builtin_ctz(it.mask) : v;
}
inline int get(const Item &it) { return get(it, now_kind()); }

// ---- the pot's jobs ----
constexpr const char *JOB_NAME[JOB_KNOBS] = {"pattern's own", "nothing", "brightness", "speed", "speed + next"};
inline bool potable(const Item &it) { return it.pages && !it.no_pot && it.kind != K_ACTION && it.kind != K_HEX && it.kind != K_JOB && it.kind != K_SLOT; }
inline int n_jobs() {
  static int n;
  if (!n) {
    n = JOB_KNOBS;
    for (const Item &it : ITEMS) n += potable(it);
  }
  return n;
}
inline const Item *job_knob(int job) { // the knob that a job from JOB_KNOBS up sets
  int n = job - JOB_KNOBS;
  for (const Item &it : ITEMS)
    if (potable(it) && !n--) return &it;
  return nullptr;
}
inline const char *job_name(int job) {
  const Item *it = job >= JOB_KNOBS ? job_knob(job) : nullptr;
  return job >= 0 && job < JOB_KNOBS ? JOB_NAME[job] : it ? it->name : "?";
}
inline int job_named(const char *name) { // or -1
  for (int job = 0; job < n_jobs(); job++)
    if (!strcasecmp(name, job_name(job))) return job;
  return -1;
}
inline int hi_of(const Item &it) { return it.kind == K_JOB ? n_jobs() - 1 : it.kind == K_SLOT ? preset_top : it.hi; }
// What the numbers of the old "pot=n" command meant, which are also the jobs the eight
// channels of the CD4051 start with. (8 was heat in the spirals and the colours in RPS:
// what "pattern's own" is now.)
constexpr const char *OLD_JOBS[] = {"brightness", "speed", "look", "spiral share", "noise size",
                                    "white",      "dark",  "band width", "pattern's own", "speed + next"};
constexpr int N_OLD_JOBS = sizeof OLD_JOBS / sizeof *OLD_JOBS;

// Does pattern p use this item? (The PANEL and GENERAL ones: every pattern does.)
inline bool in_use(const Item &it, int p = pattern) { return !it.pages || it.pages & GENERAL || it.pages >> p & 1; }

// The item a job sets while pattern p shows, or nullptr: nothing.
inline const Item *pot_item(int job, int p = pattern) {
  switch (job) {
    case JOB_NOTHING: return nullptr;
    case JOB_LEVEL: return &item("level");
    case JOB_SPEED:
    case JOB_SPLIT: return &item("speed");
    case JOB_OWN:
      for (const Item &it : ITEMS)
        if (it.own && it.pages >> p & 1) return &it;
      return nullptr;
    default: return job_knob(job);
  }
}

// Returns the effects to apply: 0 if nothing changed, unless `always`.
inline uint8_t store(const Item &it, int v, int kind, bool always = false) {
  if (it.kind == K_POW2 && v > 0) v = 1 << (31 - __builtin_clz(v)); // snap down to a power of two
  v = v < it.lo ? it.lo : v > hi_of(it) ? hi_of(it) : v;
  if (it.least && v > it.lo && v < it.least) v = it.least; // (between the word and its first number there is nothing)
  if (v == get(it, kind) && !always) return 0;
  int *const p = slot(it, kind);
  *p = it.mask ? (*p & ~it.mask) | v << __builtin_ctz(it.mask) : v;
  return it.fx;
}

// A value from the terminal or the computer. A pot that was setting it stands down: it says
// nothing more until it is moved. That is the override: type the number, and it stays.
inline uint8_t set(const Item &it, int v, bool always = false, int kind = -2) {
  if (kind == -2) kind = now_kind();
  if (it.val)
    for (Pot &p : pots)
      if (p.sets == slot(it, kind) && p.reading >= 0) p.asleep_at = p.reading;
  return store(it, v, kind, always);
}

// Every pot stands down as it would for one value set from the terminal: for a preset, which
// may have set anything, the pattern included (and a pot sets a new pattern's knob at once).
inline void pots_stand_down() {
  for (Pot &p : pots)
    if (p.reading >= 0) p.asleep_at = p.reading;
}

// What every item started as, before anything was loaded: the defaults.
struct Defaults {
  int v[N_ITEMS];
  Defaults() {
    for (int i = 0; i < N_ITEMS; i++) v[i] = ITEMS[i].val ? get(ITEMS[i], 0) : 0;
  }
};
inline const Defaults DEFAULTS;
inline int default_of(const Item &it, int kind) {
  if (it.per_kind) return *(const int *)((const char *)&ca::KIND_DEFAULTS[kind < 0 ? 0 : kind] + ((char *)it.val - (char *)&ca::KINDS[0]));
  return DEFAULTS.v[&it - ITEMS];
}
inline uint8_t knobs_to_default() { // every item of the knob pages; the PANEL ones stay
  uint8_t fx = 0;
  for (const Item &it : ITEMS)
    if (it.pages && it.val)
      for (int kind = 0; kind < (it.per_kind ? ca::N_KINDS : 1); kind++) fx |= store(it, default_of(it, kind), kind);
  return fx;
}

inline int step125(int v, int dir) { // next or previous of 1, 2, 5, 10, 20, 50, ...
  static const int S[] = {1, 2, 5, 10};
  int m = 1;
  while (m * 10 <= v) m *= 10;
  if (dir > 0) {
    for (int s : S)
      if (s * m > v) return s * m;
  } else {
    for (int i = 3; i >= 0; i--)
      if (S[i] * m < v) return S[i] * m;
    return m / 2;
  }
  return v;
}

// A list of choices goes round: after the last comes the first again. Amounts stop at their
// ends (nobody wants brightness to go round from nothing to full).
inline bool goes_round(const Item &it) { return it.kind == K_JOB || it.kind == K_SLOT || (it.kind == K_NUM && (it.names || it.neg) && !it.mask); }

inline int step(const Item &it, int v, int dir) { // one arrow press
  switch (it.kind) {
    case K_LOG: return dir > 0 ? (v < 1 ? 1 : v * 2) : (v <= 1 ? 0 : (v + 1) / 2);
    case K_POW2: return dir > 0 ? v * 2 : v / 2;
    case K_TENTHS:
    case K_STEP125: return step125(v, dir);
    default:
      v += dir;
      if (it.least && v > it.lo && v < it.least) v = dir > 0 ? it.least : it.lo;
      return !goes_round(it) ? v : v > hi_of(it) ? it.lo : v < it.lo ? hi_of(it) : v;
  }
}

// A value as text, the way it is shown, typed and kept: a word where there is one, else the
// number. Returns true if it is a number (so a unit may follow it).
inline bool text(const Item &it, int v, char *out, size_t cap) {
  if (it.kind == K_JOB) return snprintf(out, cap, "%s", job_name(v)), false;
  if (it.kind == K_SLOT) return v == preset_named ? snprintf(out, cap, "%s", preset_text) : snprintf(out, cap, "%d", v), false;
  if (it.names && v >= it.lo && v <= it.hi) return snprintf(out, cap, "%s", it.names[v - it.lo]), false;
  if (v == -1 && it.neg) return snprintf(out, cap, "%s", it.neg), false;
  if (v == 0 && it.zero) return snprintf(out, cap, "%s", it.zero), false;
  if (it.kind == K_HEX) return snprintf(out, cap, "0x%04X", v), true;
  if (it.kind == K_TENTHS) return snprintf(out, cap, "%s%d.%d", v < 0 ? "-" : "", abs(v) / 10, abs(v) % 10), true;
  if (it.kind == K_COUNTS) {
    size_t n = 0;
    for (int count = 0; count <= 8 && n + 1 < cap; count++)
      if (v >> count & 1) out[n++] = '0' + count;
    if (n) return out[n] = 0, true;
    return snprintf(out, cap, "none"), false;
  }
  return snprintf(out, cap, "%d", v), true;
}

// ...and back. False if the text is not a value of this item's.
inline bool parse(const Item &it, const char *from, int &v) {
  char word[24];
  while (*from == ' ') from++;
  size_t n = strlen(from);
  while (n && (from[n - 1] == ' ' || from[n - 1] == '\r' || from[n - 1] == '\n')) n--;
  if (!n || n >= sizeof word) return false;
  memcpy(word, from, n), word[n] = 0;
  if (it.kind == K_ACTION) return false;
  if (it.kind == K_JOB && (v = job_named(word)) >= 0) return true;
  if (it.kind == K_SLOT) return isdigit((unsigned char)*word) ? (v = atoi(word), true) : false; // its number ("3", or "3 life" as it is shown)
  if (it.names)
    for (int k = it.lo; k <= it.hi; k++)
      if (!strcasecmp(word, it.names[k - it.lo])) return v = k, true;
  if (it.neg && !strcasecmp(word, it.neg)) return v = -1, true;
  if (it.zero && !strcasecmp(word, it.zero)) return v = 0, true;
  char *end = word;
  if (it.kind == K_COUNTS) {
    if (!strcasecmp(word, "none")) return v = 0, true;
    for (v = 0; *end >= '0' && *end <= '8'; end++) v |= 1 << (*end - '0');
  } else if (it.kind == K_TENTHS) {
    const bool minus = *end == '-';
    const char *digits = end += minus;
    v = (int)strtol(end, &end, 10) * 10;
    if (*end == '.' && isdigit((unsigned char)end[1])) v += end[1] - '0', end += 2;
    else if (*end == '.' && end > digits) end++;
    while (isdigit((unsigned char)*end)) end++; // more decimals than are kept
    if (end == digits) return false;
    if (minus) v = -v;
  } else {
    v = (int)strtol(word, &end, it.kind == K_HEX ? 16 : 10);
  }
  return end != word && !*end;
}

// ---- what a pot does ----
// The two ends of a pot's travel on an item: the handy part of its range, or with "pot
// range" at whole, all of it. Never onto "wanders" or "random": a pot always says a number.
inline void pot_ends(const Item &it, int &lo, int &hi) {
  lo = it.least ? it.least : it.lo == -1 && (it.neg || it.names) ? 0 : it.lo;
  hi = hi_of(it);
  if (potk.whole) return;
  if (it.pot_lo != NO_END) lo = it.pot_lo;
  if (it.pot_hi != NO_END) hi = it.pot_hi;
}

// Where a reading puts a value: the travel in equal steps. Brightness and speed have their own scales.
inline int pot_value(const Item &it, int job, int reading) {
  if (job == JOB_LEVEL) {
    const int v = reading * 7, octave = v >> 12, part = v & 4095; // 7 doublings below the top
    return ((potk.level_top >> 7 << octave) * (4096 + part)) >> 12;
  }
  if (job == JOB_SPEED) { // equal ratios, so slow and fast each get their share of the travel
    const float low = potk.speed_low < 1 ? 1 : potk.speed_low, top = potk.speed_top < 1 ? 1 : potk.speed_top;
    return (int)(low * powf(top / low, reading / (float)POT_TOP) + 0.5f);
  }
  int lo, hi;
  pot_ends(it, lo, hi);
  if (hi - lo < POT_TOP) return lo + reading * (hi - lo + 1) / (POT_TOP + 1); // each value an equal share of the travel
  if (potk.whole && lo >= 0) { // the whole of a range that runs to thousands or millions: in equal ratios, so that
    const int BOTTOM = POT_TOP / 50; // 10, 100 and 1000 each get their share. The last of the travel is lo itself (often 0: "never")
    if (reading <= BOTTOM) return lo;
    const float low = lo < 1 ? 1 : lo;
    const int v = (int)(low * powf(hi / low, (reading - BOTTOM) / (float)(POT_TOP - BOTTOM)) + 0.5f);
    return reading >= POT_TOP || v > hi ? hi : v < lo ? lo : v;
  }
  return lo + (int)((int64_t)reading * (hi - lo) / POT_TOP); // more values than readings: end to end
}

struct PotOut {
  uint8_t fx = 0;       // as from set(): what the firmware must redo
  bool changed = false; // it set a value
  bool next = false;    // "speed + next" says: on to the next pattern
};

// A pot's reading, 30 times a second: `raw` 0..POT_TOP, or -1 if no pot is there. `exact`: the
// reading is a position given from the terminal, with no jitter to steady.
// The pot sets its item when it moves, and at once when the item is a new one (another job,
// another pattern), unless it stands down (see set()).
inline PotOut pot_move(Pot &p, int raw, uint32_t ms, bool exact = false) {
  PotOut o;
  if (raw < 0) return p.reading = -1, p.sets = nullptr, p.asleep_at = -1, p.split = {}, o; // whatever it had set stays
  const int slack = exact ? 0 : potk.slack;
  bool moved = p.reading < 0 || abs(raw - p.reading) > slack;
  if (moved) p.reading = raw;
  const Item *const it = pot_item(p.job);
  int *const to = it && in_use(*it) ? slot(*it, now_kind()) : nullptr;
  if (p.asleep_at >= 0) {
    if (abs(raw - p.asleep_at) <= slack) return p.sets = to, o;
    p.asleep_at = -1, p.reading = raw, moved = true; // moved: it has the say again
  }
  if (to != p.sets) p.sets = to, moved = true;
  if (p.job != JOB_SPLIT) p.split = {};
  if (!to) return o;
  int v;
  if (p.job == JOB_SPLIT) {
    if (!(v = p.split.at(p.reading, ms, o.next))) return o;
  } else {
    if (!moved) return o;
    v = pot_value(*it, p.job, p.reading);
  }
  const int was = get(*it);
  o.fx = store(*it, v, now_kind());
  o.changed = get(*it) != was;
  return o;
}

// Two lines for the terminal: what the pot is doing, and what the thing it sets does.
// `pin`: where it is wired ("GP26"). `swing`: main.cpp's pulled-up less pulled-down reading.
inline void pot_text(const Pot &p, const char *pin, int swing, char *a, size_t na, char *b, size_t nb) {
  const Item *const it = pot_item(p.job);
  char head[40], value[24] = "", range[60] = "";
  const bool there = p.reading >= 0 || potk.stand_in >= 0;
  if (potk.stand_in >= 0) snprintf(head, sizeof head, "Pot override %d%%", potk.stand_in);
  else if (!there) snprintf(head, sizeof head, "No pot found on %s (swing %d).", pin, swing);
  else snprintf(head, sizeof head, "Pot %s %d%%", pin, p.reading * 100 / POT_TOP);
  if (it) { // its value, and for a plain number the two ends of the pot's travel
    char lo[24], hi[24];
    text(*it, get(*it), value, sizeof value);
    const bool low_number = text(*it, pot_value(*it, p.job, 0), lo, sizeof lo), high_number = text(*it, pot_value(*it, p.job, POT_TOP), hi, sizeof hi);
    if (low_number && high_number && it->kind != K_COUNTS) snprintf(range, sizeof range, " (%s to %s)", lo, hi);
  }
  if (!there && it && in_use(*it)) snprintf(a, na, "%s It would set %s.", head, it->name);
  else if (!there) snprintf(a, na, "%s pot sets: %s.", head, job_name(p.job));
  else if (p.job == JOB_NOTHING) snprintf(a, na, "%s: switched off (pot sets is nothing).", head);
  else if (!it) snprintf(a, na, "%s: %s has no knob of its own for it.", head, PATTERNS[pattern]);
  else if (!in_use(*it)) snprintf(a, na, "%s: its knob, %s, is not one %s uses.", head, it->name, PATTERNS[pattern]);
  else if (p.asleep_at >= 0) snprintf(a, na, "%s: %s was set here. The pot waits until it moves.", head, it->name);
  else if (p.job == JOB_SPLIT)
    snprintf(a, na, "%s: under %d%% speed (now %s), over %d%% the next pattern.", head, potk.split_low, value, potk.split_high);
  else if (potk.stand_in >= 0) snprintf(a, na, "%s: sets %s = %s%s.", head, it->name, value, range);
  else snprintf(a, na, "%s (swing %d): sets %s = %s%s.", head, swing, it->name, value, range); // (the swing: for a pot wired wrongly, see the README)
  if (p.job == JOB_SPLIT) snprintf(b, nb, "speed + next: the pot's lower half is speed, its upper half a slide show");
  else if (it && in_use(*it) && it->what) snprintf(b, nb, "%s: %s", p.job == JOB_LEVEL ? "brightness" : it->name, it->what);
  else snprintf(b, nb, "pot sets, on the GENERAL page, gives the pot any knob. Tab gets there.");
}

// Set an item from outside the menu: "name" or, for one with a value for each kind of
// spirals, "name@pattern"; the value as text() writes it. Returns the effects to apply, or
// -1 if there is no such item, it is one that needs Enter at the menu, or the value is not one of its.
inline int set_by_text(const char *name, const char *value) {
  char plain[24];
  int kind = now_kind();
  if (const char *at = strchr(name, '@')) {
    if ((size_t)(at - name) >= sizeof plain) return -1;
    memcpy(plain, name, at - name), plain[at - name] = 0, name = plain;
    kind = -1;
    for (int p = 0; p < px::N_PATTERNS; p++)
      if (!strcasecmp(at + 1, PATTERNS[p])) kind = ca::kind_of(p);
    if (kind < 0) return -1;
  }
  const Item *const it = find(name);
  int v;
  if (!it || it->kind == K_ACTION || it->confirm || !parse(*it, value, v)) return -1;
  return set(*it, v, false, kind);
}
inline int set_by_name(const char *name, int v) { // (a number: the video sender's brightness keys)
  const Item *const it = find(name);
  return !it || it->kind == K_ACTION || it->confirm ? -1 : set(*it, v);
}

// ---- settings that survive a restart ----
// The PANEL page's, except the pins and one-shot commands (those start safe), are kept as a
// block of numbers. LAYOUT counts the times that list changed. Settings saved by an older
// build still load: its list is this one without the items that came `since`, which keep
// their defaults.
constexpr int LAYOUT = 2; // 1 added speed and boot cycle. 2 is the same list with speed in tenths
inline bool persisted(const Item &it, int layout = LAYOUT) {
  return !it.pages && it.kind != K_ACTION && !it.confirm && !(it.fx & FX_ADDR) && it.since <= layout;
}
constexpr int MAX_PERSIST = PAGE_CELLS;
inline uint32_t persist_signature(int layout = LAYOUT) { // changes whenever the list of saved items does
  uint32_t h = 2166136261u;
  for (const Item &it : ITEMS)
    if (persisted(it, layout))
      for (const char *c = it.name; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
  return layout >= 2 ? (h ^ layout) * 16777619u : h; // (layout 2 has layout 1's names)
}
inline void persist_get(int *values) {
  for (const Item &it : ITEMS)
    if (persisted(it)) *values++ = *it.val;
}
inline void persist_set(const int *values, int layout = LAYOUT) {
  for (const Item &it : ITEMS)
    if (persisted(it, layout)) *it.val = *values++;
  if (layout == 1) speed *= 10; // it was whole generations a second
  const Item &pace = item("speed");
  speed = speed < pace.lo ? pace.lo : speed > pace.hi ? pace.hi : speed;
}

// The knob pages' items are kept by name instead, a line each, as text() writes them:
// "name=value", or "name@pattern=value" for one with a value for each kind of spirals. Only
// those not at their default. So knobs can come and go without old files going stale: a
// name that is no longer there is skipped. The same lines are what the computer sends to
// set a knob (set_by_text).
// Is it the picture's? Then a preset keeps it. Not the pots' and the board's own.
inline bool in_preset(const Item &it) { return it.pages && it.val && !it.no_pot && !it.rig && !it.unkept; }

// picture: only those a preset keeps.
template <typename F> void knob_lines(F line, bool all = false, bool picture = false) { // line(const char *): one call a line
  for (const Item &it : ITEMS) {
    if (!it.pages || !it.val || it.unkept || (picture && !in_preset(it))) continue;
    for (int kind = 0; kind < (it.per_kind ? ca::N_KINDS : 1); kind++) {
      if (!all && get(it, kind) == default_of(it, kind)) continue;
      char value[24], out[80];
      text(it, get(it, kind), value, sizeof value);
      if (it.per_kind) snprintf(out, sizeof out, "%s@%s=%s", it.name, PATTERNS[kind ? px::PATCHWORK + kind - 1 : px::SPIRALS], value);
      else snprintf(out, sizeof out, "%s=%s", it.name, value);
      line(out);
    }
  }
}
inline bool knob_line(char *line) { // one of those lines, back in (it is cut up in place); false if it made no sense
  char *const eq = strchr(line, '=');
  if (!eq) return false;
  *eq = 0;
  int v, kind = 0;
  if (char *const at = strchr(line, '@')) {
    *at = 0, kind = -1;
    for (int p = 0; p < px::N_PATTERNS; p++)
      if (!strcasecmp(at + 1, PATTERNS[p])) kind = ca::kind_of(p);
  }
  const Item *const it = find(line);
  if (!it || !it->pages || !it->val || it->unkept || kind < 0 || !parse(*it, eq + 1, v)) return false;
  return store(*it, v, kind), true;
}

// ---- presets ----
// A preset is a picture: the pattern, the speed, and every knob of the pages that shapes a
// picture, for all the patterns at once. Not brightness or gain or anything else of the PANEL
// page (those are the panel's and its supply's), not gamma, not the pots' own settings. It
// is text, the knob lines above with two more at the head:
//   pattern=life
//   speed=60.0
//   life sparks=3
// Only the knobs that are not at their default have a line, so loading one starts by putting
// them all at their defaults (preset_begin), and then takes the lines (preset_line).
template <typename F> void preset_lines(F line) {
  char value[24], out[80];
  snprintf(out, sizeof out, "pattern=%s", PATTERNS[pattern]), line(out);
  text(item("speed"), speed, value, sizeof value), snprintf(out, sizeof out, "speed=%s", value), line(out);
  knob_lines(line, false, true);
}
inline uint8_t preset_begin() {
  uint8_t fx = 0;
  for (const Item &it : ITEMS)
    if (in_preset(it))
      for (int kind = 0; kind < (it.per_kind ? ca::N_KINDS : 1); kind++) fx |= store(it, default_of(it, kind), kind);
  return pots_stand_down(), fx;
}
// One line of a preset (it is cut up in place). Returns the effects to apply, or -1: not a
// line of a preset. A line that names anything else is refused, whoever wrote it.
inline int preset_line(char *line) {
  char *const eq = strchr(line, '=');
  if (!eq) return -1;
  *eq = 0;
  int v, kind = 0;
  if (char *const at = strchr(line, '@')) {
    *at = 0, kind = -1;
    for (int p = 0; p < px::N_PATTERNS; p++)
      if (!strcasecmp(at + 1, PATTERNS[p])) kind = ca::kind_of(p);
  }
  const Item *const it = find(line);
  if (!it || kind < 0 || !(in_preset(*it) || it == &item("pattern") || it == &item("speed")) || !parse(*it, eq + 1, v)) return -1;
  return pots_stand_down(), store(*it, v, kind);
}
// What the "preset" item shows for the slot picked: its number and the pattern kept there
// (-1: nothing is). main.cpp says, when the pick moves and when a save changes what is there.
inline void preset_label(int slot, int holds) {
  if (holds < 0 || holds >= px::N_PATTERNS) snprintf(preset_text, sizeof preset_text, "%d empty", slot);
  else snprintf(preset_text, sizeof preset_text, "%d %s", slot, PATTERNS[holds]);
  preset_named = slot;
}
// How many knobs a preset would have a line for now: those of the picture that are off their defaults.
inline int preset_knobs() {
  int n = 0;
  knob_lines([&](const char *) { n++; }, false, true);
  return n;
}

// Everything there is to set, for the computer: each knob's line, its range and default, and what it does.
template <typename F> void list_lines(F line) {
  for (const Item &it : ITEMS) {
    if (it.kind == K_ACTION || it.unkept) continue; // (which preset is picked is the menu's own business: "preset load 3" from the computer)
    char value[24], lo[24], hi[24], def[24], out[200];
    text(it, it.lo, lo, sizeof lo), text(it, hi_of(it), hi, sizeof hi);
    for (int kind = 0; kind < (it.per_kind ? ca::N_KINDS : 1); kind++) {
      text(it, get(it, kind), value, sizeof value);
      const bool units = text(it, default_of(it, kind), def, sizeof def) && it.unit; // (a word takes no unit: "default never")
      const int n = it.per_kind ? snprintf(out, sizeof out, "%s@%s=%s", it.name, PATTERNS[kind ? px::PATCHWORK + kind - 1 : px::SPIRALS], value)
                                : snprintf(out, sizeof out, "%s=%s", it.name, value);
      snprintf(out + n, sizeof out - n, "%*s# %s to %s, default %s%s%s. %s", n < 34 ? 34 - n : 1, "", lo, hi, def, units ? " " : "",
               units ? it.unit : "", it.what ? it.what : "");
      line(out);
    }
  }
}

// ---- pages ----
enum { PAGE_PANEL, PAGE_GENERAL, PAGE_PATTERN, N_SECTIONS };

// The items of a section, in the order they are laid out. Returns how many.
inline int section_items(int which, int *list) {
  int n = 0;
  if (which == PAGE_PANEL) {
    for (int i = 0; i < N_ITEMS; i++)
      if (!ITEMS[i].pages) list[n++] = i;
    return n;
  }
  const uint32_t page = which == PAGE_GENERAL ? GENERAL : on(pattern);
  for (int i = 0; i < N_ITEMS; i++) // at the head: the PANEL items that go everywhere
    if (ITEMS[i].too && ITEMS[i].kind != K_ACTION) list[n++] = i;
  for (int i = 0; i < N_ITEMS; i++)
    if (ITEMS[i].pages & page) list[n++] = i;
  for (int i = 0; i < N_ITEMS; i++) // at the foot: "save settings"
    if (ITEMS[i].too && ITEMS[i].kind == K_ACTION) list[n++] = i;
  return n;
}

struct Page {
  int which = 0;          // PAGE_PANEL, PAGE_GENERAL or PAGE_PATTERN
  int part = 0, parts = 1; // a section with more than PAGE_CELLS items runs over several pages
  int n = 0;              // the items on this page
  int list[PAGE_CELLS];
};
inline int page_count() {
  int list[N_ITEMS], pages = 0;
  for (int which = 0; which < N_SECTIONS; which++) pages += (section_items(which, list) + PAGE_CELLS - 1) / PAGE_CELLS;
  return pages;
}
// Where a page of a section ends, if it begins at item `from` and `after` more pages follow:
// when it is full, or sooner, at the start of a group, so that a group is not cut in two. Not
// sooner than half full, and not so soon that the rest no longer fits on the pages after.
inline int page_end(const int *list, int n, int from, int after) {
  const int full = from + PAGE_CELLS;
  if (full >= n) return n;
  for (int k = full; k > from + COLUMN_ROWS; k--)
    if (ITEMS[list[k]].group && n - k <= after * PAGE_CELLS) return k;
  return full;
}
inline Page page_at(int number) { // (past the last: the last)
  int list[N_ITEMS];
  Page page;
  for (int which = 0; which < N_SECTIONS; which++) {
    const int n = section_items(which, list), parts = (n + PAGE_CELLS - 1) / PAGE_CELLS;
    if (number >= parts && which < N_SECTIONS - 1) {
      number -= parts;
      continue;
    }
    page.which = which, page.parts = parts, page.part = number < parts ? number : parts - 1;
    int from = 0, end = 0;
    for (int part = 0; part <= page.part; part++) from = end, end = page_end(list, n, from, parts - 1 - part);
    page.n = end - from;
    memcpy(page.list, list + from, page.n * sizeof *list);
    break;
  }
  return page;
}

// ---- keys ----
struct State {
  int page = 0;      // the page showing: 0 is PANEL
  int cur = 0;       // the selected item, in ITEMS
  int esc = 0;       // 1 after ESC, 2 after ESC [ (or ESC O), 3 inside a longer sequence
  char last = 0;
  char edit[12] = ""; // digits typed for the selected item
  bool proposing = false; // an arrow-chosen value on a `confirm` item, waiting for Enter
  int proposal = 0;
};
struct Out {
  uint8_t fx = 0;
  int8_t act = ACT_NONE;
  bool clear = false; // wipe the screen before the next draw
  bool keep = false;  // a brightness or gain key: the firmware saves the settings a moment after the last one
  bool next = false;  // Space: on to the next show pattern (main.cpp knows whether a picture is stored)
};

// The page the state is on, with the selection put somewhere on it: the pattern's page changes
// under the cursor when the pattern does. Returns where on the page the selection is.
inline int settle(State &s, Page &page) {
  const int pages = page_count();
  if (s.page >= pages) s.page = pages - 1;
  page = page_at(s.page);
  for (int k = 0; k < page.n; k++)
    if (page.list[k] == s.cur) return k;
  s.cur = page.list[0], s.edit[0] = 0, s.proposing = false;
  return 0;
}
inline void turn_page(State &s, int by) { // round and round; the selection stays if the new page has it too
  const int pages = page_count();
  s.page = (s.page + by + pages) % pages;
  s.edit[0] = 0, s.proposing = false;
  Page page;
  settle(s, page);
}

inline Out key(State &s, char c) {
  Out o;
  Page page;
  const int at = settle(s, page);
  const Item &it = ITEMS[s.cur];
  const char prev = s.last;
  s.last = c;
  auto cancel = [&] { s.edit[0] = 0, s.proposing = false; };

  if (s.esc == 1) {
    s.esc = (c == '[' || c == 'O') ? 2 : 0;
    if (s.esc) return o;
    cancel(); // a lone Esc drops what was being entered; this key is then handled as usual
  } else if (s.esc == 3) { // inside a longer sequence (Shift+arrow, F5, ...): swallow it whole
    if (c < '0' || c > '?') s.esc = 0;
    return o;
  } else if (s.esc == 2) {
    if (c >= '0' && c <= '?') { // parameters follow, so this is not a plain arrow
      s.esc = 3;
      return o;
    }
    s.esc = 0;
    if (c == 'A' || c == 'B') { // up and down go round the page
      cancel();
      s.cur = page.list[(at + (c == 'A' ? page.n - 1 : 1)) % page.n];
    } else if (c == 'Z') { // Shift+Tab
      turn_page(s, -1);
    } else if ((c == 'C' || c == 'D') && it.kind != K_ACTION && it.kind != K_HEX) {
      const int dir = c == 'C' ? 1 : -1;
      s.edit[0] = 0;
      if (it.confirm) {
        const int v = step(it, s.proposing ? s.proposal : get(it), dir);
        s.proposal = v < it.lo ? it.lo : v > it.hi ? it.hi : v;
        s.proposing = true;
      } else {
        o.fx = set(it, step(it, get(it), dir));
      }
    }
    return o;
  }

  const size_t len = strlen(s.edit);
  const bool digit = isdigit((unsigned char)c) || (it.kind == K_HEX && isxdigit((unsigned char)c)) ||
                     (it.kind == K_TENTHS && c == '.' && !strchr(s.edit, '.'));
  if (c == 0x1b) {
    s.esc = 1;
  } else if (c == '\r' || (c == '\n' && prev != '\r')) { // Enter may arrive as CR, LF or CRLF
    int v;
    if (it.kind == K_ACTION) o.act = (int8_t)it.lo;
    else if (len && parse(it, s.edit, v)) o.fx = set(it, v, it.confirm);
    else if (!len && it.confirm) o.fx = set(it, s.proposing ? s.proposal : get(it), true);
    cancel();
  } else if (c == 8 || c == 127) {
    if (len) s.edit[len - 1] = 0;
  } else if (digit && it.kind != K_ACTION && len < sizeof s.edit - 2) {
    s.edit[len] = c, s.edit[len + 1] = 0, s.proposing = false;
  } else if (c == '-' && len && it.lo < 0 && it.kind != K_ACTION) { // in a number being typed: make it negative, or positive again
    if (s.edit[0] == '-') memmove(s.edit, s.edit + 1, len);         // (anywhere else - is the brightness key)
    else memmove(s.edit + 1, s.edit, len + 1), s.edit[0] = '-';
  } else if (c == '\t') {
    turn_page(s, 1);
  } else if (c == 'r') {
    o.clear = true;
  } else if (c == '+' || c == '=' || c == '-' || c == '_') { // brightness, whatever is selected: a quarter more, or a fifth less
    const int v = c == '+' || c == '=' ? level + (level + 3) / 4 : level - level / 5;
    cancel(), o.fx = set(item("level"), v < 16 ? 16 : v), o.keep = true;
  } else if (c == 'g') { // the drivers' current gain: low, or high (three times the LED current)
    const Item &gain = item("current gain");
    cancel(), o.fx = set(gain, !get(gain)), o.keep = true;
  } else if (c == '<' || c == '>') { // speed, whatever is selected: the next slower or faster of 1, 2, 5, 10...
    const Item &pace = item("speed");
    cancel(), o.fx = set(pace, step(pace, speed, c == '>' ? 1 : -1));
  } else if (c == ' ') {
    cancel(), o.next = true;
  } else if (c == 'n') { // a new start for the pattern showing
    cancel(), o.act = ACT_AFRESH;
  } else if (c == 'z' && it.kind != K_ACTION && !it.confirm) { // the selected item back to its default
    cancel(), o.fx = set(it, default_of(it, now_kind()));
  }
  return o;
}

// ---- the page ----
#define MENU_CSI "\x1b["

struct Paper { // printf into a fixed buffer
  char *out;
  size_t cap, n = 0;
  __attribute__((format(printf, 2, 3))) void put(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    if (n < cap) n += vsnprintf(out + n, cap - n, fmt, ap);
    if (n > cap) n = cap;
    va_end(ap);
  }
};

// What the selected item does, how far it goes and where it started: one line.
inline void describe(const Item &it, char *out, size_t cap) {
  const char *const what = it.what ? it.what : "";
  if (it.kind == K_ACTION) return (void)snprintf(out, cap, "%s", what);
  char lo[24], hi[24], def[24], first[24];
  if (it.unkept) { // "preset": no default worth the name; and its value in full, which its cell can be too narrow for
    text(it, get(it), def, sizeof def);
    return (void)snprintf(out, cap, "%s: %s", what, def);
  }
  text(it, default_of(it, now_kind()), def, sizeof def);
  text(it, it.least ? it.least : it.lo + 1, first, sizeof first); // where the numbers begin, if lo is a word
  const bool word = !text(it, it.lo, lo, sizeof lo), number = text(it, hi_of(it), hi, sizeof hi); // word: "wanders", "never"...
  const char *const unit = it.unit ? it.unit : "", *const gap = it.unit ? " " : "";
  if (it.kind == K_COUNTS) snprintf(out, cap, "%s [any of 0..8, default %s]", what, def);
  else if (!number) snprintf(out, cap, "%s [default %s]", what, def); // a list of words
  else if (word && strcmp(lo, def)) snprintf(out, cap, "%s [%s or %s..%s%s%s, default %s]", what, lo, first, hi, gap, unit, def);
  else if (word) snprintf(out, cap, "%s [%s..%s%s%s, default %s]", what, first, hi, gap, unit, def);
  else snprintf(out, cap, "%s [%s..%s%s%s, default %s]", what, lo, hi, gap, unit, def);
}

// Draws the whole page into out and returns its length. The caller supplies the two status
// lines, a problem line (red) and a note line (green).
inline size_t render(State &s, const char *status1, const char *status2, const char *problem, const char *note,
                     char *out, size_t cap) {
  Paper paper{out, cap};
  Page page;
  settle(s, page);
  auto cell = [&](int i, const char *group) {
    const Item &it = ITEMS[i];
    const bool on = i == s.cur;
    char val[40] = "";
    if (on && *s.edit) {
      snprintf(val, sizeof val, "%s_", s.edit);
    } else if (it.kind == K_ACTION) {
      snprintf(val, sizeof val, "%s", on ? "press Enter" : "");
    } else {
      if (text(it, on && s.proposing ? s.proposal : get(it), val, 24) && it.unit) strcat(val, " "), strcat(val, it.unit);
      if (on && s.proposing) strncat(val, " ?", sizeof val - strlen(val) - 1);
    }
    paper.put(MENU_CSI "36m%-8.8s" MENU_CSI "0m %s%-16.16s%s%-13.13s" MENU_CSI "0m", group, on ? MENU_CSI "1;7m" : "", it.name,
              on ? "" : MENU_CSI "33m", val);
  };
  // a group's name stands by its first item on the page, and again at the top of the right column
  auto group_of = [&](int k) {
    for (int i = page.list[k]; i >= 0; i--)
      if (ITEMS[i].group) return ITEMS[i].group;
    return "";
  };
  auto group = [&](int k) { return k && k != COLUMN_ROWS && !strcmp(group_of(k), group_of(k - 1)) ? "" : group_of(k); };

  char title[160], name[24], of[40] = "";
  size_t n = 0;
  for (const char *c = PATTERNS[pattern]; *c && n < sizeof name - 1; c++) name[n++] = toupper((unsigned char)*c);
  name[n] = 0;
  if (page.parts > 1) snprintf(of, sizeof of, " (%d of %d)", page.part + 1, page.parts);
  snprintf(title, sizeof title, "Hubba  page %d/%d  %s%s%s", s.page + 1, page_count(),
           page.which == PAGE_PANEL ? "PANEL: bringing the panel up" : page.which == PAGE_GENERAL ? "GENERAL: knobs for every pattern" : name,
           page.which == PAGE_PATTERN ? ": knobs of the pattern showing" : "", of);
  paper.put(MENU_CSI "H" MENU_CSI "1;37;44m %-78.78s" MENU_CSI "0m\r\n", title);
  for (int r = 0; r < COLUMN_ROWS; r++) {
    paper.put(" ");
    if (r < page.n) cell(page.list[r], group(r));
    else paper.put("%38s", "");
    paper.put("  ");
    if (COLUMN_ROWS + r < page.n) cell(page.list[COLUMN_ROWS + r], group(COLUMN_ROWS + r));
    paper.put(MENU_CSI "K\r\n");
  }
  char about[160];
  describe(ITEMS[s.cur], about, sizeof about);
  const char *hint = s.proposing                  ? "Press Enter to apply this, or move away to cancel."
                     : *s.edit && ITEMS[s.cur].lo < 0 ? "Press Enter to set this value, Esc to cancel. - makes it negative."
                     : *s.edit                        ? "Press Enter to set this value, Esc to cancel."
                                                      : note;
  paper.put(MENU_CSI "1m %.78s" MENU_CSI "0m" MENU_CSI "K\r\n", about);
  paper.put(MENU_CSI "2m %.78s" MENU_CSI "0m" MENU_CSI "K\r\n", status1);
  paper.put(MENU_CSI "2m %.78s" MENU_CSI "0m" MENU_CSI "K\r\n", status2);
  paper.put(MENU_CSI "1;31m %.78s" MENU_CSI "0m" MENU_CSI "K\r\n", problem);
  paper.put(MENU_CSI "32m %.78s" MENU_CSI "0m" MENU_CSI "K\r\n", hint);
  paper.put(MENU_CSI "2m %s" MENU_CSI "0m" MENU_CSI "K" MENU_CSI "J",
            "Tab page | Arrows | Space pattern | < > speed | + - bright | n new | z default");
  return paper.n;
}

} // namespace menu
