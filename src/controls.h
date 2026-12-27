// Reading a rotary encoder and push buttons: what to make of the pins' levels, sampled a
// thousand times a second. Pure C++ (main.cpp reads the pins and calls these; the host check
// feeds them levels).
//
// Everything is a switch to ground on a pin with its pull-up on: a pin reads high when its
// switch is open, and a control that is not wired reads as one nobody touches.
#pragma once
#include <stdint.h>

namespace ctl {

// An encoder's two pins go through four states a click (most do: see `per_click`), in one
// order turning one way and in the other order turning back. Contact bounce is one pin
// flickering between two neighbouring states, which counts one on and one back: nothing.
// A change of both pins at once cannot happen, so it is ignored.
struct Encoder {
  // A pin's level is taken once it has read the same STEADY times running (a millisecond each). A contact flickers as
  // it closes and opens, and read raw every flicker is a change of state: one reading of "both high" in the middle
  // of a click then counts the click twice. (Kevin's drum, recorded 2026-12-19: 636 changes of one line where 8 were
  // real, nine in ten under a millisecond apart. "Widen the threshold for the drum quadrature.")
  static constexpr uint8_t STEADY = 4;
  // The hand-over (with four changes a click). Kevin's drum is not the overlapping kind the table below is for:
  // turned one way it gives a pulse on B and then one on A, turned the other way A's first, and the two are not low
  // together: A's begins 0 to 4 ms after B's ends (recorded 2026-12-19, five minutes of it: never before). The table
  // then saw "both high" between the two and counted nothing, unless both lines changed in one reading, as in a
  // third of them: "it seems to be connected, just skipping pulses", "widen the quadrature window". So a pulse that
  // had the other line high from its beginning to its end, and the other line's pulse beginning within WINDOW
  // readings after it, are one click, counted there and not where the knob comes to rest (this drum rests on a
  // pulse as often as between two). Two pulses that are low together are the table's, as ever.
  // What tells the gap inside a pair from the gap between two pairs is the pulses' own length: inside it was at most
  // a fifth of the shorter pulse, between two pairs nine tenths of it or more. NEAR is where the line is drawn.
  static constexpr uint16_t WINDOW = 15, NEAR = 3, LONG = 60000;
  uint8_t was = 3; // both pins high: at rest
  int8_t moved = 0;
  uint8_t taken = 3, run[2] = {0, 0}; // the pins' levels as taken (A the higher bit), and how many readings running each has read the other way
  uint16_t low[2] = {0, 0}, up[2] = {LONG, LONG}; // (0 is B, 1 is A) the readings its pulse has lasted, kept when it ends; the readings since it ended
  bool own[2] = {false, false};                   // its pulse has had the other line high all along
  int8_t want = 0;                                // a pair waiting for its second pulse to have lasted `need` readings: the click it will be
  uint8_t who = 0;                                // ... and that pulse's line
  uint16_t need = 0;
  // -> the click of a hand-over: 1 (B's pulse, then A's), -1, or 0. before, at: the levels as taken, a reading ago and now.
  int handed(uint8_t before, uint8_t at) {
    int click = 0;
    for (int x = 0; x < 2; x++) // the pulses that ended (before the ones that began: both in one reading is a gap of nothing)
      if (~before & at & 1 << x) {
        up[x] = 0;
        if (want && who == x) want = 0; // the second pulse was too short for the gap before it: no pair
      }
    for (int y = 0; y < 2; y++) // the pulses that began
      if (before & ~at & 1 << y) {
        const int x = y ^ 1;
        low[y] = 0;
        if (!(at >> x & 1)) own[x] = own[y] = false; // low together: the overlapping kind, or this drum once in a long while
        else {
          if (own[x] && up[x] <= WINDOW && up[x] * NEAR <= low[x]) want = y ? 1 : -1, who = y, need = up[x] * NEAR;
          own[y] = true;
        }
      }
    // (the second pulse must itself last NEAR gaps: off a long rest on one pulse, a quick gap and a quick pulse are no pair)
    if (want && low[who] >= need) click = want, want = 0, own[who ^ 1] = false;
    for (int n = 0; n < 2; n++)
      if (uint16_t &readings = at >> n & 1 ? up[n] : low[n]; readings < LONG) readings++;
    return click;
  }
  // a, b: the pins' levels now. per_click: 4, 2 or 1 pin changes to a click. Returns the clicks: -1, 0 or 1.
  int sample(bool a, bool b, int per_click = 4) {
    static const int8_t STEP[16] = {0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0};
    const bool reads[2] = {b, a};
    const uint8_t before = taken;
    for (int n = 0; n < 2; n++)
      if (reads[n] == (taken >> n & 1)) run[n] = 0;
      else if (++run[n] >= STEADY) taken ^= 1 << n, run[n] = 0;
    const uint8_t at = taken;
    const int pair = per_click == 4 ? handed(before, at) : 0;
    int click = 0;
    if (at != was) {
      moved += STEP[was << 2 | at], was = at;
      if (per_click <= 1) click = moved, moved = 0; // every change is a click
      // A click ends where the knob rests: both pins high (and, with two changes a click, both
      // low as well). Counting there, and to the nearest click, a change that was missed while
      // the knob flew past cannot leave it a step out for ever after.
      else if (at == 3 || (per_click == 2 && at == 0)) {
        const int half = per_click == 2 ? 1 : 2;
        click = moved >= half ? 1 : moved <= -half ? -1 : 0, moved = 0;
      }
    }
    if (pair) click = pair, moved = -pair; // (the table has the pair's last change still to come: it brings `moved` to nothing at rest)
    return click;
  }
};

// A drum whose three legs have no common one (Kevin's, 2026-12-24: a Panasonic EVQVYA001, "a 3 pin floating contact
// type"). A contact goes round and joins two of the legs at a time, a place a detent: B to C, then A to C, then A to B
// turning one way, the other order turning back, and for a moment between two places none (0 to 4 ms as recorded
// 2026-12-19, when it was read as an encoder with C on ground: a pulse on B, one on A, then "both high for about a
// pulse's length", which was A to B). Whoever reads the pins says which pair is joined; with C on ground, A to B pulls
// neither line low and has to be asked for (Beagle/toy.h drives one line low and watches the other).
// A new place is a click once it has read the same STEADY times running. No place, or both lines low, is the way from
// one to the next and holds the last: a contact that flickers as it closes or opens is its place and nothing by
// turns, which counts nothing, so there is no waiting for it to settle as Encoder has to.
// ponytail: three places tell a step on from a step back, not from two steps on, so a place that is missed (one under
// STEADY readings long: some 300 places a second) reads as a step back. Keep the last direction if a drum ever spins so.
struct Floating {
  static constexpr uint8_t STEADY = 2;
  enum : uint8_t { B_C, A_C, A_B, NONE }; // the pair that is joined
  uint8_t at = NONE, seen = NONE, run = 0; // the place it is at; the one last read, and for how many readings running
  // a_low, b_low: the lines read low. joined: A and B are joined to each other. Returns the click: -1, 0 or 1 (B to C
  // and then A to C is 1, as Encoder's "B's pulse, then A's"). The first place after a start is where it lay: no click.
  int sample(bool a_low, bool b_low, bool joined) {
    const uint8_t now = a_low ? (b_low ? NONE : A_C) : b_low ? B_C : joined ? A_B : NONE;
    if (now != seen) seen = now, run = 0;
    if (now == NONE || now == at || ++run < STEADY) return 0;
    const int click = at == NONE ? 0 : (now + 3 - at) % 3 == 1 ? 1 : -1;
    at = now;
    return click;
  }
};

// A push button, sampled once a millisecond. A press counts when it is let go, unless it
// was held long enough to be a hold, which counts once, while it is still down.
struct Button {
  enum Event : uint8_t { NONE, PRESS, HOLD };
  static constexpr int STEADY_MS = 8, HOLD_MS = 700; // (bounce is over in a few milliseconds)
  bool down = false, held = false;
  uint16_t run = 0, down_ms = 0;
  Event sample(bool pressed) {
    if (pressed == down) {
      run = 0;
      if (down && !held && ++down_ms >= HOLD_MS) return held = true, HOLD;
      return NONE;
    }
    if (++run < STEADY_MS) return NONE; // not yet for sure
    run = 0, down = pressed;
    if (down) return down_ms = 0, held = false, NONE;
    return held ? NONE : PRESS;
  }
};

// Clicks that come fast count for more: a slow turn is one at a time, a spin covers ground.
// gap_ms: the time since the click before.
inline int boost(uint32_t gap_ms) { return gap_ms < 12 ? 16 : gap_ms < 25 ? 6 : gap_ms < 50 ? 2 : 1; }

} // namespace ctl
