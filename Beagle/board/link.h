// The PocketBeagle 2 under the board layer (Arduino.h): the two PRUs through their shared RAM
// (../pru/layout.h, ../pru/data.asm, ../pru/scan.asm), the header pins through the pad and
// GPIO registers, all by /dev/mem. Needs root on the board.
//
// Anywhere else, or with HUBBA_MODEL set, the same code runs against a model of the two
// PRUs (two threads on a plain array: model below), so the program builds and can be
// checked on the Mac. The model follows what the firmwares are meant to do; it says nothing
// about what they do. ../check_pins.cpp asks the board that.
#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <sched.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../pru/layout.h"

namespace hw {

constexpr double PRU_HZ = 250e6; // measured: 250.004 MHz
constexpr uint32_t RING_MASK = HB_RING_SIZE - 1;

inline bool real;                 // the board itself, not the model
inline uint8_t *shared;           // HB_SHARED_SIZE bytes
inline volatile uint32_t *pads;   // the pad registers, from 0xF4000
inline volatile uint32_t *gpio[2];
inline const char *trouble = "";  // the last thing that went wrong with the PRUs
inline thread_local bool real_time_thread; // this thread is ahead of the kernel's own on its core: where it waits, it yields

// A word of the shared RAM. Ordered loads and stores: on the board the memory is a device's
// and keeps program order anyway, in the model it is ordinary memory and would not.
inline uint32_t rd(int at) { return __atomic_load_n((uint32_t *)(shared + at), __ATOMIC_SEQ_CST); }
inline void wr(int at, uint32_t v) { __atomic_store_n((uint32_t *)(shared + at), v, __ATOMIC_SEQ_CST); }

inline uint64_t now_us() {
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// Wait for the PRU to say something, looking all the time (these waits are microseconds).
template <typename F> bool wait_for(F done, uint32_t limit_us) {
  for (const uint64_t t0 = now_us(); !done();)
    if (now_us() - t0 > limit_us) return false;
  return true;
}

// ---- the header pins ----
// Indexed by the pin numbers of ../../src/main.cpp (the RP2350's GP numbers), so that file
// stays as it is. README.md has this table as wiring.
struct Pin {
  const char *header; // where it is on the board
  uint16_t pad;       // its pad register, from 0xF4000 (0: main.cpp's pin has no place here)
  uint8_t bank, line; // GPIO0 or GPIO1, and the line
  int8_t pru, bit, mode; // the PRU that can drive it, its r30 bit there, and the pad's mode for that (-1: none)
};
inline constexpr Pin PINS[28] = {
    {"P2.02", 0x0B8, 0, 45, 0, 8, 5},   //  0 DATA1
    {"P2.04", 0x0BC, 0, 46, 0, 9, 5},   //  1 DATA2
    {"P2.06", 0x0C0, 0, 47, 0, 10, 5},  //  2 DATA3
    {"P2.08", 0x0C4, 0, 48, 0, 11, 5},  //  3 DATA4
    {"P2.20", 0x0C8, 0, 49, 0, 12, 5},  //  4 DATA5
    {"P2.35", 0x0DC, 0, 54, 0, 16, 5},  //  5 LAT
    {"P2.24", 0x0D0, 0, 51, 0, 14, 5},  //  6 DCLK
    {"P2.34", 0x0F4, 0, 60, 1, 14, 2},  //  7 GCLK
    {"P2.17", 0x104, 0, 64, 1, 19, 2},  //  8 A
    {"P2.18", 0x0D8, 0, 53, 1, 16, 2},  //  9 B
    {"P2.22", 0x100, 0, 63, 1, 18, 2},  // 10 C
    {"P2.28", 0x0F8, 0, 61, 1, 15, 2},  // 11 D
    {"P2.32", 0x0E8, 0, 57, 1, 11, 2},  // 12 E
    {"P2.36", 0x1B8, 1, 16, -1, 0, -1}, // 13 CTRL
    {"P1.34", 0x180, 1, 2, -1, 0, -1},  // 14 encoder A
    {"P1.35", 0x168, 0, 88, -1, 0, -1}, // 15 encoder B
    {"P2.10", 0x174, 0, 91, -1, 0, -1}, // 16 encoder push
    {},                                 // 17 back: no pin since 2026-12-26 (no such button was ever fitted; P2.19, which it had, is the second clicker's: CLICKS below)
    {"P2.31", 0x170, 0, 90, -1, 0, -1}, // 18 next (no such button either: until 2026-12-25 this was P1.08, which has the drum's middle leg now, DRUM_C below)
    {}, {}, {},                         // 19 to 21: the second encoder. No pins: it reads as not touched
    {}, {}, {}, {},
    {"P1.19", 0x17C, 0, 0, -1, 0, -1},  // 26 the pot: ADC input 0 (bank and line: not a GPIO here)
    {"P1.21", 0x190, 0, 0, -1, 0, -1},  // 27 the meter's probe B: ADC input 1
};
// How free that table is (2026-12-11, when the panel's wires were put in the order of P2's pins):
//   - DATA1-5 and DCLK are written by PRU0 as one byte of its r30, so they are its bits 8 to 12 and
//     14: these six header pins and no others (the seventh of that byte is P1.20, bit 13).
//   - LAT is written a cycle later into the next byte of r30 (HB_LAT_SHIFT), so it is PRU0's bit 16:
//     P2.35. With other shifts it could be bit 17, 18 or 19 (P2.18, P2.22, P2.17).
//   - GCLK and A to E are PRU1's, on any of its pins in any order: the row table and HB_GCLK_BIT follow.
//   - CTRL and the controls are plain GPIO lines: any pin whose pad is at rest.
// Every PRU pin here can be driven by either PRU (pad mode 5 for PRU0, 2 for PRU1). Of the pins
// tried, PRU0's bit / PRU1's bit: P2.02 8/0, P2.04 9/1, P2.06 10/2, P2.08 11/3, P2.20 12/4, P1.20 13/5,
// P2.24 14/6, P2.35 16/8, P2.18 17/16, P2.32 2/11, P1.31 4/13, P2.34 5/14, P2.28 6/15, P2.22 18/18,
// P2.17 19/19. P2.36 is no PRU's. P2.35 is also ADC input 5 and has some 40 k to ground through it
// (LAT rests low); P2.36 is ADC input 7 and floats.
constexpr bool pins_suit_the_firmware() {
  for (int n = 0; n < 7; n++)
    if (PINS[n].pru != 0 || PINS[n].bit != (n == 5 ? 16 + 5 - HB_LAT_SHIFT : 8 + n)) return false;
  for (int n = 7; n < 13; n++)
    if (PINS[n].pru != 1) return false;
  return PINS[7].bit == HB_GCLK_BIT;
}
static_assert(pins_suit_the_firmware(), "PINS: DATA1-5 and DCLK must be PRU0's bits 8 to 12 and 14, LAT its bit 16, the scan PRU1's, and GCLK's bit HB_GCLK_BIT of pru/layout.h");
inline bool has_pin(unsigned n) { return n < 28 && PINS[n].pad; }
inline bool has_line(unsigned n) { return n < 19 && PINS[n].pad; } // ...and it is a GPIO line (the two analog pins are not)

// A pad register: bits 0-3 mode, 16 pull off, 17 pull up (not down), 18 receiver on (measured 2026-12-10).
struct PadState {
  uint8_t mode = 7;
  bool pull = false, up = false, rx = true;
};
inline PadState pad_state[28];
// What every one of these pads holds after the board has started: a GPIO with its driver,
// receiver and pulls off. They are put back to this, not to what this program found, so
// that a run after one that was killed leaves them right too.
// The fourteen that go to the panel get the pad's weak pull-down as well: a panel that is
// powered while this program is not running then has no input left floating. (CTRL left
// floating drifted high on 2026-12-11, which takes the blue out of the picture.) From the
// board's own start until this program first runs, they do float: only a resistor can help that.
constexpr uint32_t PAD_AT_REST = 0x08214007, PAD_HELD_LOW = 0x08204007;
inline uint32_t pad_last[28]; // what this program last wrote to each pin's pad while it runs (0: nothing yet)
// P2.31 has a second ball of the chip on it (GPIO1_15, pad 0x1B4: the SPI bus's chip select, which nothing uses), and on
// 2026-12-25 that ball was found DRIVING the pin low (pad 0x00010000: its own function, driver on): a button read on the
// pin's first ball (Next, since that day's remap) read as held down from Hubba's start. So whenever the first ball's pad is
// written, the second is put at rest (a GPIO with its driver off and no pull, as toy.h's PAD_REST), and kept so.
constexpr uint16_t P2_31_PAD = 0x170, P2_31_SECOND_BALL = 0x1B4;
constexpr uint32_t BALL_AT_REST = 0x00250007;
inline void pad_write(unsigned n) {
  const PadState &s = pad_state[n];
  if (PINS[n].pad == P2_31_PAD) pads[P2_31_SECOND_BALL / 4] = BALL_AT_REST; // (first: the pin is never read with the second ball still driving it)
  pads[PINS[n].pad / 4] = pad_last[n] = s.mode | (s.pull ? 0 : 1u << 16) | (s.up ? 1u << 17 : 0) | (s.rx ? 1u << 18 : 0);
}
// Once a second (toy.h's poll): a pad that no longer holds what was written to it is said so on stderr (the journal),
// and written again. A kernel driver that starts after this program puts pads its own way (tmag.h and toy.h meet
// that on their pins), and a panel pin taken away so would be a band of the picture gone dark. (2026-12-19: put in
// with the middle band dark, to see whether its pad had been taken. It had not: this said nothing.)
inline void pads_keep() {
  static int said;
  for (unsigned n = 0; n < 28; n++) {
    if (PINS[n].pad == P2_31_PAD && pad_last[n] && pads[P2_31_SECOND_BALL / 4] != BALL_AT_REST) pads[P2_31_SECOND_BALL / 4] = BALL_AT_REST;
    if (!PINS[n].pad || !pad_last[n] || pads[PINS[n].pad / 4] == pad_last[n]) continue;
    if (said < 40) said++, fprintf(stderr, "The pad of %s read 0x%08X, not the 0x%08X written to it: written again.\n", PINS[n].header, (unsigned)pads[PINS[n].pad / 4], (unsigned)pad_last[n]);
    pads[PINS[n].pad / 4] = pad_last[n];
  }
}
// GPIO registers of a line's bank of 32: direction 0x10 (1 = input), set 0x18, clear 0x1C, the pin's level 0x20.
inline volatile uint32_t &gpio_reg(unsigned n, int reg) { return gpio[PINS[n].bank][(reg + 0x28 * (PINS[n].line / 32)) / 4]; }
inline uint32_t line_bit(unsigned n) { return 1u << (PINS[n].line % 32); }

// Each of the panel's five DATA pins tried as a plain pin, once, at the start, before the PRUs have them (nothing
// clocks the panel yet, so a DATA line that moves is nothing to it): what it reads with the pad's pull-up, with its
// pull-down, driven high and driven low, a line each on stderr (the journal). A pin that will not come up when it
// is driven is held low from outside (a bridge at its pad, a short in the ribbon); one that follows the pulls and
// not the driver has lost its driver. Judge a pin against the other four: what the panel's own inputs do to a pull
// is not known. (2026-12-19: the middle band dark, and DATA3 never read high while the picture ran.)
inline void data_pins_tried() {
  for (unsigned n = 0; n <= 4; n++) {
    if (!has_line(n)) continue;
    const auto reads = [&](uint32_t pad) { return pads[PINS[n].pad / 4] = pad, usleep(1000), int((gpio_reg(n, 0x20) & line_bit(n)) != 0); };
    gpio_reg(n, 0x10) = gpio_reg(n, 0x10) | line_bit(n);                                    // an input
    const int up = reads(0x00260007), down = reads(0x00240007);                             // (driver off, receiver on: the pull-up, the pull-down)
    gpio_reg(n, 0x18) = line_bit(n), gpio_reg(n, 0x10) = gpio_reg(n, 0x10) & ~line_bit(n); // an output, high
    const int high = reads(0x00050007);                                                     // (driver on, no pull)
    gpio_reg(n, 0x1C) = line_bit(n);
    const int low = reads(0x00050007);
    gpio_reg(n, 0x10) = gpio_reg(n, 0x10) | line_bit(n), pads[PINS[n].pad / 4] = pad_last[n] = PAD_HELD_LOW;
    fprintf(stderr, "DATA%u (%s) as a plain pin: pulled up it reads %d, pulled down %d, driven high %d, driven low %d%s\n", n + 1, PINS[n].header, up, down, high, low, high && !low ? "" : "  <-- WRONG");
  }
}

inline void pin_gpio(unsigned n) { // a plain input, nothing driven
  if (!has_line(n)) return;
  gpio_reg(n, 0x10) = gpio_reg(n, 0x10) | line_bit(n); // (the kernel's GPIO driver shares this register: it is not touching these lines)
  gpio_reg(n, 0x1C) = line_bit(n);
  if (!real) gpio_reg(n, 0x20) = gpio_reg(n, 0x20) | line_bit(n); // the model: nothing on the pin, a pull-up
  pad_state[n].mode = 7, pad_state[n].rx = true, pad_write(n);
}
inline void pin_pru(unsigned n) { // handed to its PRU
  if (has_pin(n) && PINS[n].mode >= 0) pad_state[n] = {(uint8_t)PINS[n].mode, false, false, true}, pad_write(n);
}
inline void pin_dir(unsigned n, bool out) {
  if (has_line(n)) gpio_reg(n, 0x10) = out ? gpio_reg(n, 0x10) & ~line_bit(n) : gpio_reg(n, 0x10) | line_bit(n);
}
inline void pin_put(unsigned n, bool high) {
  if (!has_line(n)) return;
  gpio_reg(n, high ? 0x18 : 0x1C) = line_bit(n);
  if (!real && !(gpio_reg(n, 0x10) & line_bit(n))) gpio_reg(n, 0x20) = high ? gpio_reg(n, 0x20) | line_bit(n) : gpio_reg(n, 0x20) & ~line_bit(n);
}
inline bool pin_get(unsigned n) { return !has_line(n) || gpio_reg(n, 0x20) & line_bit(n); } // (the level on the pin, whoever drives it)
inline void pin_pulls(unsigned n, bool up, bool down) {
  if (has_pin(n)) pad_state[n].pull = up || down, pad_state[n].up = up, pad_write(n);
}
inline void pin_receiver(unsigned n, bool on) {
  if (has_pin(n)) pad_state[n].rx = on, pad_write(n);
}

// The panel's supply switch (power-wiring.html): a 3 V relay in the panel's + lead, its coil on the cells, that is
// out unless this pin is high. So the panel has its supply while this program runs and at no other time: not with the board off
// (its pins are dead then, and the panel, left on its battery with nothing driving it, "draws a ton of current":
// Kevin, 2026-12-15), not while the board starts, not once this program has gone. The switch's own resistor
// holds the pin low whenever nothing drives it, so a board that loses its supply shuts it too.
// P2.33 is GPIO0_52: no PRU needs it and nothing else had it. With no switch wired, this drives a bare pin.
constexpr Pin POWER = {"P2.33", 0x0D4, 0, 52, -1, 0, -1};
constexpr int POWER_SETTLES_US = 1000000; // (a second since 2026-12-19: with the real relay and 0.2 s, the start-up pictures came without their right half)
// What it was first, 200000, was a guess from before there was a relay, by this reasoning: // from the pin going high to the panel's supply standing and its chips ready for their set-up. A relay of this size pulls in within some 10 ms (another relay's sheet: this one's was not read); the rest is a guess: a set-up sent too early leaves the panel dark. To be cut to what the board measures
inline volatile uint32_t &power_reg(int reg) { return gpio[POWER.bank][(reg + 0x28 * (POWER.line / 32)) / 4]; }
inline void panel_power(bool on) {
  const uint32_t bit = 1u << (POWER.line % 32);
  power_reg(on ? 0x18 : 0x1C) = bit; // the level, then the driver
  power_reg(0x10) = on ? power_reg(0x10) & ~bit : power_reg(0x10) | bit;
  pads[POWER.pad / 4] = on ? 0x00050007 : PAD_HELD_LOW; // (driven: a GPIO with its pulls off and its receiver on, as pad_write makes one)
  if (!real) power_reg(0x20) = on ? power_reg(0x20) | bit : power_reg(0x20) & ~bit; // the model
}
inline bool panel_powered() { return power_reg(0x20) >> (POWER.line % 32) & 1; } // (the level on the pin)
// The panel put out and brought back while this program runs: the desktop's "Sleep after" (Kevin, 2026-12-25: "if we
// don't touch or move it for a settable amount of time, it turns off the panel on its own"; the night after, his
// dream showed until the cells were flat). Out: its fourteen pins held low and then its supply off, as end() leaves
// them (nothing of ours drives a panel with no supply). Back: begin()'s order, the supply, its settling, then each
// pin's pad as it was. The PRUs run on meanwhile, into pads that are not theirs. The caller sends the chips their
// set-up after `false` (they have lost it), and a pin handed to a PRU while the panel is out would drive it: nothing
// does that but the menu's chip tests.
// ponytail: bringing it back sleeps POWER_SETTLES_US in the caller's thread (the main loop: no control is looked at
// for that second). A timer, if a second's deafness at waking is ever felt.
inline bool panel_out;
inline uint32_t pad_awake[14];
inline void panel_sleep(bool sleep) {
  if (!shared || sleep == panel_out) return;
  if (sleep) {
    for (unsigned n = 0; n <= 13; n++)
      if (has_pin(n)) pad_awake[n] = pad_last[n], pads[PINS[n].pad / 4] = pad_last[n] = PAD_HELD_LOW;
    panel_power(false);
  } else {
    panel_power(true), usleep(POWER_SETTLES_US);
    for (unsigned n = 0; n <= 13; n++)
      if (has_pin(n)) pads[PINS[n].pad / 4] = pad_last[n] = pad_awake[n];
  }
  panel_out = sleep;
}

// The clicker (power-wiring.html, drawing 5; click.h plays it): a second relay, in while this pin is high. Its own
// resistor holds the pin low whenever nothing drives it. P2.30 is GPIO0_58 by the board's gpioinfo (2026-12-16), and
// its pad by the rule of the pins beside it in PINS (P2.32: line 57, pad 0x0E8; P2.34: line 60, 0x0F4).
constexpr Pin CLICK = {"P2.30", 0x0EC, 0, 58, -1, 0, -1};
// ...and a second one, softer (Kevin, 2026-12-26: "i'm going to use the other unused relay as a secondary, softer
// click. find me a pin"): P2.19, GPIO1_0, pad 0x178, which was Back's, a button never fitted (PINS, 17). No driver of
// the kernel's claims the pad (pinmux-pins: unclaimed), it has one ball, and it read open with nothing on it. Wired as
// the first (power-guide.html, section 4): the pin, IN, to a transistor's base through R3 680 ohms, R4 10 k from IN to
// ground (the pin floats from the board's start until this program has it), the coil from the cells' + to the collector with a diode across it, and for the
// softness a few ohms in the coil's lead. NOT the coil on the pin: 25 ohms on a 3 V coil want 120 mA, and on
// 2026-12-16 the first clicker's coil on P2.30 itself held that pin low.
// Which kinds of click it plays: click.h (`relays`, and "click relays ..." in the `say` file; Settings, Clicks).
constexpr Pin CLICKS[2] = {CLICK, {"P2.19", 0x178, 1, 0, -1, 0, -1}};
inline volatile uint32_t &click_reg(int reg, int coil = 0) { return gpio[CLICKS[coil].bank][(reg + 0x28 * (CLICKS[coil].line / 32)) / 4]; }
inline void click_coil(bool in, int coil = 0) { // (from the controls' timer: one register written, two in the model)
  const uint32_t bit = 1u << (CLICKS[coil].line % 32);
  click_reg(in ? 0x18 : 0x1C, coil) = bit;
  if (!real) click_reg(0x20, coil) = in ? click_reg(0x20, coil) | bit : click_reg(0x20, coil) & ~bit; // the model
}
inline void click_pin(bool ours) { // ours: driven, and low. Not ours: an input held low by its pad, as POWER is left. Both coils' pins
  for (int coil = 0; coil < 2; coil++) {
    const uint32_t bit = 1u << (CLICKS[coil].line % 32);
    click_coil(false, coil);
    click_reg(0x10, coil) = ours ? click_reg(0x10, coil) & ~bit : click_reg(0x10, coil) | bit;
    pads[CLICKS[coil].pad / 4] = ours ? 0x00050007 : PAD_HELD_LOW;
  }
}
inline bool click_is_in(int coil = 0) { return click_reg(0x20, coil) >> (CLICKS[coil].line % 32) & 1; } // (the level on the pin)

// The drum's middle leg, C (toy.h reads the drum): what the drum's contact joins A's line or B's to, so it has to be
// low, and this pin holds it low from Hubba's start to its way out. Kevin, 2026-12-24: "I'll just wire the line that
// was ground as its own wire" (it was on P1.16, a ground pin). The pin is only ever driven LOW: with the leg still on
// ground, or nothing on the pin, it changes nothing, so the wire and the program can change in either order. (With
// Hubba stopped nothing grounds the leg and the drum's two lines read high wherever it stands: nothing else reads them.)
// P1.29 is GPIO0_62 by the board's own device tree (the gpio-line-names in k3-am62-pocketbeagle2.dtb, read off a
// card's boot partition on 2026-12-24: NOT yet by gpioinfo on the board), and its pad by the pins beside it in PINS
// (P2.28: line 61, pad 0x0F8; P2.22: line 63, 0x100). That tree has it a plain input with no pull until Hubba
// starts, and neither overlay of the boot entry names it. What the pin itself says is put in the journal once a start.
// 2026-12-25, Kevin, after rewiring the controls: "remember we have the 3 wire drum encoder. and the one that was
// common is on p1.08". Hubba was holding P1.29 low and the leg was on P1.08, a pulled-up input (Next's): the drum had
// no ground and its turns moved no line. So C is P1.08 (GPIO1_14, pad 0x1B0: the row that was Next's in PINS). P1.29
// has the ball's press (toy_pins.h), and Next, for which no button is fitted, has P2.31.
// ponytail: only ever low. With all three legs on pins the drum could be read with no pulse on A at all (ground the
// leg that is NOT in the pair joined now: both ways out of the place then pull a line low). For the day toy.h's
// 5 us pulse proves unreliable; it needs A and B driven and C read.
constexpr Pin DRUM_C = {"P1.08", 0x1B0, 1, 14, -1, 0, -1};
inline volatile uint32_t &drum_c_reg(int reg) { return gpio[DRUM_C.bank][(reg + 0x28 * (DRUM_C.line / 32)) / 4]; }
inline void drum_c_pin(bool ours) { // ours: driven, and low. Not ours: an input at rest, as the drum's other two lines are left
  const uint32_t bit = 1u << (DRUM_C.line % 32);
  const auto level = [&] { return usleep(1000), int((drum_c_reg(0x20) & bit) != 0); };
  drum_c_reg(0x1C) = bit; // the latch low before any driver is on: this pin is never driven high
  int up = -1;
  if (ours && real) drum_c_reg(0x10) = drum_c_reg(0x10) | bit, pads[DRUM_C.pad / 4] = 0x00260007, up = level(); // an input on its pull-up first (a start after a kill finds it still driven)
  drum_c_reg(0x10) = ours ? drum_c_reg(0x10) & ~bit : drum_c_reg(0x10) | bit;
  pads[DRUM_C.pad / 4] = ours ? 0x00050007 : PAD_AT_REST; // (driven: as POWER's and CLICK's)
  if (!real) drum_c_reg(0x20) = ours ? drum_c_reg(0x20) & ~bit : drum_c_reg(0x20) | bit; // the model: low while driven, high on a pull-up
  if (ours && real) {
    const int low = level();
    fprintf(stderr, "The drum's C line (%s): on its pull-up it reads %d, driven low %d%s\n", DRUM_C.header, up, low,
            low ? "  <-- WRONG: the pin is not this line's, or something drives it high. The drum has no ground from here."
            : up ? ": it is the drum's ground while Hubba runs." : ": held low from outside too (the leg still on a ground pin?). It is the drum's ground either way.");
  }
}
inline bool drum_c_held() { return !(drum_c_reg(0x10) & 1u << (DRUM_C.line % 32)) && !(drum_c_reg(0x20) & 1u << (DRUM_C.line % 32)); } // driven, and the pin low

// ---- PRU0: the data stream ----
struct Data {
  std::mutex lock;       // one writer of the ring, and of the settings, at a time
  uint32_t head = 0, tail = 0, gen = 0;
  uint32_t cycles = 10;  // PRU cycles a symbol
  bool both_edges = true, run = false;
  uint8_t level = 0;     // both edges: the level DCLK is left at by the bytes written so far (0 or HB_DCLK)
  std::atomic<uint64_t> dry{0}; // times the ring ran empty in the middle of a write
  std::atomic<uint32_t> away_us{0}; // the longest a writer was kept from its work in the middle of a write
};
inline Data data;

inline double data_hz() { return PRU_HZ / data.cycles; } // the rate really made
inline bool data_settings() {
  const uint32_t t = data.cycles;
  // the counted loop (layout.h): the two halves as near equal as its 6 and 11 cycle minimums allow
  const uint32_t after = t - t / 2 < 11 ? 11 : t - t / 2, before = t > after + 6 ? t - after : 6;
  wr(HB_D_T, t), wr(HB_D_N1, before - 5 > 65535 ? 65535 : before - 5), wr(HB_D_N2, after - 10 > 65535 ? 65535 : after - 10);
  wr(HB_D_RUN, data.run), wr(HB_D_GEN, ++data.gen);
  if (wait_for([] { return rd(HB_D_ACK) == data.gen; }, 200000)) return true;
  return trouble = "PRU0 (the data stream) does not answer.", false;
}
// Never faster than asked: 20 Mbit/s is 12.5 cycles, so 13 (19.2 Mbit/s).
inline void data_rate(double hz) {
  std::lock_guard<std::mutex> held(data.lock);
  const double t = PRU_HZ / hz;
  data.cycles = t < 9 ? 9 : t > 130000 ? 130000 : (uint32_t)(t + 0.999); // (9 cycles, 27.8 Mbit/s, is PRU0's least)
  data_settings();
}
inline void data_edges(bool both) {
  std::lock_guard<std::mutex> held(data.lock);
  data.both_edges = both;
}
inline void data_restart() { // as the PIO program started again: the next byte goes out with DCLK low
  std::lock_guard<std::mutex> held(data.lock);
  data.level = 0;
}
inline void data_run(bool on) {
  std::lock_guard<std::mutex> held(data.lock);
  data.run = on, data_settings();
}
inline bool data_idle() { return rd(HB_D_TAIL) == rd(HB_D_HEAD); } // every byte is out, and its edge

// WHILE THE RING IS FULL THE SENDER SLEEPS, this share of the time the whole ring lasts (0.2 ms of the 0.85 at
// 19 Mbit/s), on the board and on the model alike. 0: it looks all the time, as it did until 2026-12-22: the
// frames' thread then took its whole core for the 12.4 ms a frame is on its way (measured on the board in
// December: all of the time at 90 frames a second), and Kevin, 2026-12-22: "apply it to the pocketbeagle build
// (like the sleep thing)". A sleep that runs over the ring's length leaves DCLK standing (`ran dry` in the status
// file) and the frame that much longer on its way (`load and swap`). NOT YET RUN ON A BOARD: there was none.
// (The commands sent while the scan stands parked come through here as well, and a sleep there would be dark
// time: none falls there, since the ring is only slept on when it is full to the last byte, and main.cpp sends a
// command two passes after a frame at the soonest, in which PRU0 has taken a ring's worth and more.)
constexpr double RING_NAP = 0.25;

// Bytes into the ring, each with DCLK's level filled in; waits while the ring is full.
// Returns once they are in the ring, not once they are out (data_idle says that).
inline void data_write(const uint8_t *from, size_t n) {
  uint8_t *const ring = shared + HB_RING;
  uint64_t looked = 0;
  for (bool waited = false; n;) {
    if (const uint64_t t = now_us(); true) {
      if (looked && t - looked > data.away_us) data.away_us = t - looked;
      looked = t;
    }
    std::unique_lock<std::mutex> held(data.lock);
    uint32_t room = RING_MASK - ((data.head - data.tail) & RING_MASK);
    // Where PRU0 has got to, when it matters: a read of this memory is 240 ns on the board,
    // so once a block and not once a byte, and not at all for a byte or two that fit anyway
    // (the commands, sent while the scan stands parked).
    if (room < n || waited) {
      data.tail = rd(HB_D_TAIL);
      room = RING_MASK - ((data.head - data.tail) & RING_MASK);
      if (waited && data.tail == data.head) data.dry++, waited = false; // it caught up with us: DCLK stood still
      if (!room) { // the ring is full: PRU0 has 0.6 ms of work at least
        held.unlock();
        if (RING_NAP > 0) std::this_thread::sleep_for(std::chrono::microseconds((int64_t)(RING_NAP * HB_RING_SIZE * 1e6 / data_hz())));
        else if (real_time_thread) sched_yield();
        continue;
      }
    }
    waited = true;
    size_t k = n < room ? n : room;
    if (k > 4096) k = 4096; // (so the first of a frame is on its way before all of the ring is filled)
    n -= k;
    uint32_t at = data.head;
    while (k) {
      if (k >= 8 && !(at & 7)) { // eight at a time
        uint64_t w;
        memcpy(&w, from, 8);
        if (data.both_edges) w |= data.level ? 0x0040004000400040ull : 0x4000400040004000ull;
        memcpy(ring + at, &w, 8);
        from += 8, k -= 8, at = (at + 8) & RING_MASK;
      } else {
        ring[at] = *from++ | data.level, k--, at = (at + 1) & RING_MASK;
        if (data.both_edges) data.level ^= HB_DCLK;
      }
    }
    wr(HB_D_HEAD, data.head = at);
  }
}

// ---- PRU1: the row scan ----
struct Scan {
  std::mutex lock;
  uint32_t gen = 0, cycles = 10, rows1 = 26, pulses = 512;
  bool run = false;
  std::atomic<uint32_t> handled{0}; // the last park the pass handler was called for
};
inline Scan scan;

inline double scan_hz() { return PRU_HZ / scan.cycles; }
inline bool scan_settings() {
  // a short pulse: high 2 + NHI cycles, low 4 + NLO, each count 1 at least. Half and half where that allows (10 cycles and up)
  const uint32_t p = scan.cycles, high = p - p / 2 >= 5 ? p / 2 : p - 5, nhi = high - 2, nlo = p - high - 4;
  for (uint32_t row = 0; row < 32; row++) { // A to E are not neighbouring bits of PRU1's r30
    uint32_t word = 0;
    for (int line = 0; line < 5; line++) word |= (row >> line & 1) << PINS[8 + line].bit;
    wr(HB_S_ROWTAB + 4 * row, word);
  }
  wr(HB_S_ROWS1, scan.rows1), wr(HB_S_PULSES, scan.pulses), wr(HB_S_NHI, nhi > 65535 ? 65535 : nhi), wr(HB_S_NLO, nlo > 65535 ? 65535 : nlo);
  wr(HB_S_N16, 8 * p - 1 > 65535 ? 65535 : 8 * p - 1);
  wr(HB_S_RUN, scan.run), wr(HB_S_GEN, ++scan.gen);
  // (it takes them between two rows: 12 ms at the slowest GCLK the menu has)
  if (!wait_for([] { return rd(HB_S_ACK) == scan.gen; }, 1000000)) return trouble = "PRU1 (the row scan) does not answer.", false;
  // a pass that had finished and was not yet handled is forgotten: the scan has started again
  scan.handled = rd(HB_S_PARKED), wr(HB_S_RELEASE, scan.handled);
  return true;
}
inline void scan_rate(double hz) { // never faster than asked; 8 cycles (31 MHz) is the loop's least
  std::lock_guard<std::mutex> held(scan.lock);
  const double p = PRU_HZ / hz;
  scan.cycles = p < 8 ? 8 : p > 8000 ? 8000 : (uint32_t)(p + 0.999);
}
inline void scan_shape(uint32_t rows1, uint32_t pulses) {
  std::lock_guard<std::mutex> held(scan.lock);
  scan.rows1 = rows1 > 31 ? 31 : rows1, scan.pulses = pulses ? pulses : 1;
}
inline void scan_run(bool on) {
  std::lock_guard<std::mutex> held(scan.lock);
  scan.run = on, scan_settings();
}
// (On the model the two sides of a park wake each other, where the board's look all the time: they slept in naps
// for half a day, 2026-12-22, and a pass was then handled up to 0.2 ms after it had finished: ../check_model.cpp
// found a VSYNC one pass early in 22 runs of 200 on a busy Mac, none in 200 before.)
inline std::mutex park_lock;
inline std::condition_variable park_came, release_came;
inline void scan_release() {
  wr(HB_S_RELEASE, rd(HB_S_PARKED));
  if (!real) {
    { std::lock_guard<std::mutex> held(park_lock); }
    release_came.notify_all();
  }
}
// The model: asleep until a pass has finished that nobody has handled, `us` at the most.
inline void model_wait_park(uint64_t us) {
  std::unique_lock<std::mutex> held(park_lock);
  park_came.wait_for(held, std::chrono::microseconds(us), [] { return rd(HB_S_PARKED) != scan.handled; });
}
// Has a pass finished that nobody has handled? (Once for each: the caller's handler then lets it go.)
inline bool scan_parked() {
  const uint32_t parked = rd(HB_S_PARKED);
  if (parked == scan.handled) return false;
  return scan.handled = parked, true;
}

// ---- the model: what the two firmwares are meant to do, at about their speed ----
namespace model {
inline std::atomic<bool> stop{false}, parked{false}, record{false};
// With `record`, what the PRUs did, in order: each byte PRU0 put out (+ PARKED if the scan
// was parked then), and PASS for each pass PRU1 finished.
enum : uint16_t { PARKED = 0x100, PASS = 0x200 };
inline std::vector<uint16_t> sent;
inline std::mutex sent_lock;
inline std::vector<std::thread> threads;
inline void nap(uint64_t ns) { std::this_thread::sleep_for(std::chrono::nanoseconds(ns)); }

inline void pru0() {
  uint32_t at = 0, gen = 0, run = 0, cycles = 10;
  wr(HB_D_TAIL, at);
  while (!stop) {
    if (const uint32_t g = rd(HB_D_GEN); g != gen) {
      gen = g, run = rd(HB_D_RUN), cycles = rd(HB_D_T);
      if (cycles < 9 || cycles > 16) cycles = 15 + rd(HB_D_N1) + rd(HB_D_N2);
      wr(HB_D_ACK, gen);
    }
    const uint32_t head = rd(HB_D_HEAD);
    uint32_t n = (head - at) & RING_MASK;
    if (!run || !n) {
      nap(200000); // (0.2 ms: at 20 us this thread was a fifth of one of the tablet's cores with nothing to send. pru1's waits and the pass thread's were naps too, for half a day: they wake each other now, below)
      continue;
    }
    if (n > HB_CHUNK) n = HB_CHUNK;
    if (record) {
      std::lock_guard<std::mutex> held(sent_lock);
      for (uint32_t k = 0; k < n; k++) sent.push_back(shared[HB_RING + ((at + k) & RING_MASK)] | (parked ? PARKED : 0));
    }
    at = (at + n) & RING_MASK;
    nap((uint64_t)n * cycles * 4);
    wr(HB_D_TAIL, at);
  }
}
inline void pru1() {
  uint32_t gen = 0, run = 0, parks = rd(HB_S_PARKED);
  uint64_t pass_ns = 600000;
  while (!stop) {
    if (const uint32_t g = rd(HB_S_GEN); g != gen) {
      gen = g, run = rd(HB_S_RUN);
      pass_ns = (uint64_t)(rd(HB_S_ROWS1) + 1) * (rd(HB_S_PULSES) * (6ull + rd(HB_S_NHI) + rd(HB_S_NLO)) + 5ull * (rd(HB_S_N16) + 2) + 16) * 4;
      wr(HB_S_ACK, gen);
    }
    if (!run) {
      nap(200000);
      continue;
    }
    for (uint64_t gone = 0; gone < pass_ns && rd(HB_S_GEN) == gen && !stop; gone += 1000000) nap(pass_ns - gone < 1000000 ? pass_ns - gone : 1000000);
    if (rd(HB_S_GEN) != gen) continue; // new settings: the pass starts again
    if (record) {
      std::lock_guard<std::mutex> held(sent_lock);
      sent.push_back(PASS);
    }
    parked = true, wr(HB_S_PARKED, ++parks);
    {
      std::lock_guard<std::mutex> held(park_lock);
    }
    park_came.notify_all();
    uint32_t waited = 0;
    for (std::unique_lock<std::mutex> held(park_lock); rd(HB_S_RELEASE) != parks && rd(HB_S_GEN) == gen && !stop; waited++)
      release_came.wait_for(held, std::chrono::microseconds(200)); // (woken by the release; the 0.2 ms is for new settings and the end)
    parked = false;
    wr(HB_S_WAITED, waited);
    if (waited > rd(HB_S_WAITMAX)) wr(HB_S_WAITMAX, waited);
  }
}
} // namespace model

// ---- starting and stopping ----
// PRU0 and PRU1 by the names the kernel gives them, or -1. Their numbers are only the order
// the drivers came in: 2 and 3 once the M4 and the R5 are there, 0 and 1 when Hubba, started
// early in the board's boot, has the PRUs' driver loaded first.
inline int pru_number(int pru) {
  static int number[2] = {-1, -1};
  for (int n = 0; number[pru] < 0 && n < 8; n++) {
    char file[64], name[32] = "";
    snprintf(file, sizeof file, "/sys/class/remoteproc/remoteproc%d/name", n);
    if (FILE *f = fopen(file, "r")) {
      if (fgets(name, sizeof name, f) && !strncmp(name, pru ? "30078000.pru" : "30074000.pru", 12)) number[pru] = n;
      fclose(f);
    }
  }
  return number[pru];
}
inline bool remoteproc(int pru, const char *file, const char *value) {
  char name[80];
  if (pru_number(pru) < 0) return false;
  snprintf(name, sizeof name, "/sys/class/remoteproc/remoteproc%d/%s", pru_number(pru), file);
  const int f = open(name, O_WRONLY);
  const bool ok = f >= 0 && write(f, value, strlen(value)) == (ssize_t)strlen(value);
  if (f >= 0) close(f);
  return ok;
}
inline bool pru_running(int pru) {
  char name[80], state[16] = "";
  snprintf(name, sizeof name, "/sys/class/remoteproc/remoteproc%d/state", pru_number(pru));
  if (FILE *f = fopen(name, "r")) fgets(state, sizeof state, f), fclose(f);
  return !strncmp(state, "running", 7);
}

// False, with a line on stderr, if this is the board and it cannot be had.
inline bool begin() {
#if defined(__linux__) && defined(__aarch64__)
  real = !getenv("HUBBA_MODEL");
#endif
  if (!real) {
    static uint32_t fake_pads[0x1000 / 4], fake_gpio[2][0x1000 / 4];
    static uint8_t fake_shared[HB_SHARED_SIZE] __attribute__((aligned(8)));
    shared = fake_shared, pads = fake_pads, gpio[0] = fake_gpio[0], gpio[1] = fake_gpio[1];
    model::threads.emplace_back(model::pru0), model::threads.emplace_back(model::pru1);
    panel_power(true), click_pin(true), drum_c_pin(true);
    return true;
  }
  const int mem = open("/dev/mem", O_RDWR | O_SYNC);
  if (mem < 0) return perror("/dev/mem (run as root, or set HUBBA_MODEL=1 to run without the PRUs)"), false;
  const auto map = [&](off_t at, size_t size) { return mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, mem, at); };
  shared = (uint8_t *)map(HB_SHARED_LINUX, HB_SHARED_SIZE);
  pads = (volatile uint32_t *)map(0xF4000, 0x1000);
  gpio[0] = (volatile uint32_t *)map(0x600000, 0x1000), gpio[1] = (volatile uint32_t *)map(0x601000, 0x1000);
  if (shared == MAP_FAILED || pads == MAP_FAILED || gpio[0] == MAP_FAILED || gpio[1] == MAP_FAILED) return perror("mmap of /dev/mem"), false;
  click_coil(false, 0), click_coil(false, 1); // a coil that a hubba which died left in (a hold: click.h; killed, it lets nothing go) is out before anything else: the rest of this start takes seconds and can fail. A register written, no load switched on
  // (at the board's start the PRUs' driver may still be on its way in: hubba.service loads it)
  for (const uint64_t t0 = now_us(); pru_number(0) < 0 || pru_number(1) < 0; usleep(10000))
    if (now_us() - t0 > 10000000) return fprintf(stderr, "The kernel shows no PRUs: is the pru_rproc module loaded (sudo modprobe pru_rproc)?\n"), false;
  // The start goes in steps with a pause between them, so that no two of its loads come on together (Kevin,
  // 2026-12-26: "let's try to stagger startup stuff to keep the load as low and steady as possible"; on the cells
  // alone their supply was cut off for 13 ms at the relay's click, and the board began again every five seconds).
  // Until then the two PRUs and the relay came within a tenth of a second. HUBBA_START_GAP_MS is the pause, 300 as it
  // comes (0: no pauses, as it was); HUBBA_PANEL_AFTER_S holds the relay back until the board has been up that many
  // seconds (0 as it comes), for a start whose own rush is still on at four seconds. Both are for tuning on the
  // bench: what each step draws has not been measured.
  const auto number = [](const char *name, int usual) { const char *v = getenv(name); return v && *v ? std::max(0, atoi(v)) : usual; };
  const useconds_t gap = number("HUBBA_START_GAP_MS", 300) * 1000;
  for (int pru = 0; pru < 2; pru++)
    if (pru_running(pru)) remoteproc(pru, "state", "stop");
  for (int at = 0; at < HB_SHARED_SIZE; at += 4) wr(at, 0);
  if (!remoteproc(0, "firmware", "hubba-data.out") || !remoteproc(0, "state", "start")) return fprintf(stderr, "The PRU firmware would not start: is it in /lib/firmware (make install)?\n"), false;
  usleep(gap);
  if (!remoteproc(1, "firmware", "hubba-scan.out") || !remoteproc(1, "state", "start")) return fprintf(stderr, "The PRU firmware would not start: is it in /lib/firmware (make install)?\n"), false;
  usleep(gap);
  // The panel's supply, last (a start that failed above has not switched it on) and before anything is sent: a
  // panel given its supply after its set-up stays dark (HANDOFF.md, 2026-12-13). Its fourteen pins are held low
  // first: after the board's own start they float, and a panel with its supply and loose inputs is what the
  // switch is there to prevent.
  for (unsigned n = 0; n <= 13; n++)
    if (has_pin(n)) pads[PINS[n].pad / 4] = pad_last[n] = PAD_HELD_LOW;
  for (const uint64_t after = (uint64_t)number("HUBBA_PANEL_AFTER_S", 0) * 1000000; now_us() < after;) usleep(50000);
  fprintf(stderr, "The panel's supply is switched on %.2f s into the board's start (the steps of this start %d ms apart).\n", now_us() / 1e6, (int)(gap / 1000));
  panel_power(true), usleep(POWER_SETTLES_US);
  data_pins_tried();
  usleep(gap);
  click_pin(true), drum_c_pin(true);
  return true;
}
// The PRUs stopped and every pin at rest.
inline void end() {
  if (!shared) return;
  if (!real) {
    model::stop = true;
    for (std::thread &t : model::threads) t.join();
    model::threads.clear();
    panel_power(false), click_pin(false), drum_c_pin(false);
    return;
  }
  for (unsigned n = 0; n < 28; n++)
    if (has_pin(n)) pads[PINS[n].pad / 4] = n <= 13 ? PAD_HELD_LOW : PAD_AT_REST;
  for (unsigned n = 0; n < 19; n++)
    if (has_line(n)) gpio_reg(n, 0x1C) = line_bit(n), gpio_reg(n, 0x10) = gpio_reg(n, 0x10) | line_bit(n); // an input again, as all of them were
  panel_power(false); // (after its pins are low: nothing of ours is left driving a panel with no supply)
  click_pin(false), drum_c_pin(false);
  remoteproc(0, "state", "stop"), remoteproc(1, "state", "stop");
}

} // namespace hw
