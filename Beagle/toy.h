// The toy's controls, for the desktop: the trackball and the two push buttons of toy_pins.h, read a thousand
// times a second as main.cpp reads its own; main.cpp's own controls (the drum, OK, Back, Next), which are the
// desktop's while the desktop has the panel; and the tilt sensor (tilt.h, read by the TMAGs' thread).
// THE DRUM IS READ HERE and not by main.cpp's encoder (Kevin, 2026-12-24: "a 3 pin floating contact type instead of
// having a fixed common ... responds on every detent"): see drum_joined() and sample().
//
// What becomes of them is desk/deskd.py's to say. It gets lines on its `input` socket, as it does the
// computer's mouse and keys:
//   roll U D L R      the ball rolled: the steps of each of its four lines, as toy_pins.h names them, a fast roll
//                     counting for more (which way each line really is, the turn and the scale are deskd.py's)
//   b 1 1, b 1 0      the ball pressed, let go: the left button, so it drags
//   b 4 .., b 5 ..    the drum, a click: the wheel
//   k NAME 1, k NAME 0   a button (toy_pins.h has the keys: OK Return, Back Escape, Next F3, A F1, B F2). OK, Back
//                     and Next are main.cpp's, which says a tap when it is let go: down and up at once. A and B are
//                     down while they are held and up when let go, so a game can hold them (the paddle in Bricks)
//   home              Back held: out of whatever shows, to the desktop
//   kbd               OK held: the on-screen keyboard, or away with it
// While Hubba's own patterns have the panel main.cpp's controls are its menu's, as ever; the ball and A and B
// still go to deskd.py, which makes a ball press the next pattern and A or B the desktop again.
//
// Two files, for whoever wants them (the Diagnostics app's Controls page; an app that tilts):
//   controls   every control, a line each, tab between: name, pins, what it reads now, how often it has moved
//              (the drum: which two of its legs are joined, "B C", "A C", "A B", or "-" on its way between two;
//              its two lines' levels, "high low", if it had to be read as an encoder after all: drum_try())
//   tilt       "X Y Z N": which way is down, in g, in the picture's axes (x right, y down it, z out of the panel),
//              and the shakes counted since the start; 25 times a second while a chip answers, gone when none does
//
// NOTHING WAS WIRED when this was written (2026-12-13): checked against pins made of software (check_desk).
#pragma once
#include "toy_pins.h"

namespace toy {
constexpr uint32_t PAD_IN = 0x00260007, PAD_REST = 0x00250007; // a pad as a GPIO with its receiver on and its driver off: with the pull-up, with none
constexpr int LEVEL = 0x20;
static volatile uint32_t &level_word(const Line &l) { return hw::gpio[l.bank][(LEVEL + 0x28 * (l.line / 32)) / 4]; }
static bool high(const Line &l) { return level_word(l) >> (l.line % 32) & 1; }

static uint32_t pads_were[N][2];
static bool begun; // (begin() has been through: only then is there anything for end() to put back)
// The pads our way. Again and again, as tmag.h does: a kernel driver that starts after Hubba puts a pad its own way.
static void pads_set() {
  for (const Line &l : LINES) {
    if (hw::pads[l.pad / 4] != PAD_IN) hw::pads[l.pad / 4] = PAD_IN;
    if (l.other && hw::pads[l.other / 4] != PAD_REST) hw::pads[l.other / 4] = PAD_REST;
  }
}

// The drum (../src/controls.h, ctl::Floating): three legs, two of them joined at every detent. C, the middle one, is
// held low (by its own pin since 2026-12-24, hw::DRUM_C in board/link.h; on a ground pin before: either does), so "B to C" is B's line low and "A to C" is A's; "A to B" pulls neither low, and was the third of the
// detents that nothing saw. It is asked for: with both lines high, A's is driven LOW for a moment and B's watched; a B
// that follows, and comes up again when A is let go, is joined to A. (A B that stays low was pulled low by something
// else in that moment: B to C closing.) Never driven high: all that is on these two lines is C's pin, low, through the
// drum, and the pads' own pull-ups, so nothing can be shorted.
// The switch is A's PAD's driver (begin() makes the line an output, low, behind a pad whose driver is off). Not the
// GPIO's direction: that register is one for 32 lines and the kernel's too, and a bit of it changed from here some
// hundreds of times a turn would sooner or later undo a change of somebody else's. The pad's register is this pin's alone.
// Only the timer's thread calls this; pads_keep() (poll) is kept from seeing the pad in that moment by the timer's lock.
constexpr uint32_t PAD_DRIVER_OFF = 1u << 21;
constexpr uint32_t JOIN_US = 5; // for a line to settle, each way: the pull-up (some 20 k) and a wire's tens of pF are a microsecond
static bool model_joined;       // the model's drum: A and B joined (check_desk says)
static bool drum_joined() {
  if (!hw::real) return model_joined;
  volatile uint32_t &pad = hw::pads[hw::PINS[PIN_ENC_A].pad / 4];
  pad = PAD_IN & ~PAD_DRIVER_OFF;
  busy_wait_us_32(JOIN_US);
  const bool followed = !hw::pin_get(PIN_ENC_B);
  pad = PAD_IN;
  if (!followed) return false;
  busy_wait_us_32(JOIN_US);
  return hw::pin_get(PIN_ENC_B);
}
static std::atomic<uint8_t> drum_at{ctl::Floating::NONE}; // the pair joined, as the timer has it (for the table)
// Whether A's line can be asked at all, tried on the real pins the first time it reads high (sample(): at the start,
// or as the drum leaves A to C): driven, it must read low, and let go it must be high again. Nothing in the model
// tries the pad's switch or what the level register says of an output behind a pad whose driver is off, and a
// drum_joined() that never says yes is WORSE than the old reading: B to C, A to C, B to C counts one on, one back,
// for ever. So until this has passed, A to B is not asked for; and if it fails DRUM_TRIES times (once could be A to C
// closing in that moment), the line is an input again and the drum is main.cpp's encoder's as it was before 2026-12-24
// (a click for three detents), with a line in the journal either way.
constexpr int DRUM_TRIES = 3;
static int drum_untried = DRUM_TRIES; // tries left; 0: settled, and drum_asked says how
static bool drum_asked;               // A to B is asked for
static void drum_try() {
  bool low = true, high = true;
  if (hw::real) {
    volatile uint32_t &pad = hw::pads[hw::PINS[PIN_ENC_A].pad / 4];
    pad = PAD_IN & ~PAD_DRIVER_OFF;
    busy_wait_us_32(JOIN_US);
    low = !hw::pin_get(PIN_ENC_A);
    pad = PAD_IN;
    busy_wait_us_32(JOIN_US);
    high = hw::pin_get(PIN_ENC_A);
  }
  if (low && high) {
    drum_untried = 0, drum_asked = true;
    if (hw::real) fprintf(stderr, "The drum: its A line (%s) driven low reads low, and let go is high again %u us later: A to B can be asked for, a click a detent.\n", hw::PINS[PIN_ENC_A].header, (unsigned)JOIN_US);
  } else if (--drum_untried == 0) {
    hw::gpio_reg(PIN_ENC_A, 0x10) = hw::gpio_reg(PIN_ENC_A, 0x10) | hw::line_bit(PIN_ENC_A), hw::pad_write(PIN_ENC_A); // an input, its pad as main.cpp's controls have theirs
    board::drum_read_apart = false;
    fprintf(stderr, "The drum: its A line (%s) driven low reads %s, and let go %s  <-- WRONG: A to B cannot be asked for. The drum is read as an encoder again, a click for three detents.\n", hw::PINS[PIN_ENC_A].header,
            low ? "low" : "HIGH", high ? "high" : "LOW");
  }
}

// What the timer counts and the main loop takes.
static std::atomic<int> rolled[4];      // the ball, since it was last taken: each line's steps, up down left right (a fast one more than one)
static std::atomic<int> copies[BUTTONS] = {{-1}, {-1}, {-1}, {-1}}; // A, B, the ball's button, the drum's: which of the ball's four lines its own line copies, or -1 (see sample())
static std::atomic<int> push_changes;   // the ball's button, down or up, since last taken
static std::atomic<int> key_changes[3];  // A, B and the drum's press, down or up, since last taken
static std::atomic<uint32_t> moved[N];  // how often each line has ever done anything, for wiring it up
static uint8_t turned_over; // the lines found closed at rest when this began (of toy_pins.h's REST_AS_FOUND): read the other way round
static uint8_t raw_was = 0xFF; // every line's level at the look before, as the pins had it (for copies)
static uint8_t settled = 0xFF, last = 0xFF; // each line's level once it has read the same twice running, and as it read last (the timer's; begin() reads them first)
static std::atomic<uint8_t> flickering; // the ball's lines whose reading will not stand (a bit each: up, down, left, right): sample()

// A step of the ball counts for more the sooner it follows the last: a slow roll places the pointer, a flick crosses the picture.
constexpr int BOTH_LOOKS = 250; // A and B held together this many looks (20 ms each: five seconds) set the panel up again
constexpr int speed(uint32_t gap_ms) { return gap_ms < 15 ? 5 : gap_ms < 35 ? 3 : gap_ms < 80 ? 2 : 1; }
// How many milliseconds MORE a roll's click is in for (sample(), below, has why): `steps` steps since the last click,
// `full` of them or more the fastest roll, which gets `fast`; one step, a slow roll, none; between, in proportion.
constexpr int roll_more(int steps, int full, int fast) { return fast * ((steps < full ? steps : full) > 1 ? (steps < full ? steps : full) - 1 : 0) / (full - 1); }
static_assert(roll_more(0, 7, 6) == 0 && roll_more(1, 7, 6) == 0 && roll_more(4, 7, 6) == 3 && roll_more(7, 7, 6) == 6 && roll_more(50, 7, 6) == 6 && roll_more(3, 7, 0) == 0 && roll_more(2, 2, 9) == 9, "the roll's click by its speed");

static bool sample(repeating_timer_t *) {
  static ctl::Button button[BUTTONS]; // A, B, the ball's, the drum's
  static uint32_t tick, stepped[4];
  uint8_t now = 0;
  for (int n = 0; n < N; n++) now |= high(LINES[n]) << n;
  // A button's line that changes in the same look as one of the ball's is on that Hall output's wire, not on a switch
  // of its own (Kevin's A, 2026-12-19: P2.29 carried P2.05's signal, 294 changes of 294, so every step that way was an
  // A press and a click of the clicker). Twice together and it reads as nobody pressing it, until the two have read
  // differently for three looks running: a button on its own wire differs from a Hall line within one step of it.
  static uint8_t together[BUTTONS][4], differed[BUTTONS][4];
  for (int b = 0; b < BUTTONS; b++) {
    const int line = BUTTON_LINE[b];
    int found = -1;
    for (int dir = 0; dir < 4; dir++) {
      const int ball = BALL_UP + dir;
      if ((now >> line ^ now >> ball) & 1) {
        if (++differed[b][dir] >= 3) differed[b][dir] = 3, together[b][dir] = 0;
      } else {
        differed[b][dir] = 0;
        if (((now ^ raw_was) >> line & (now ^ raw_was) >> ball & 1) && together[b][dir] < 2) together[b][dir]++;
      }
      if (together[b][dir] >= 2) found = dir;
    }
    copies[b] = found;
  }
  raw_was = now;
  now ^= turned_over; // (a switch that rests closed reads the other way round: toy_pins.h)
  for (int b = 0; b < BUTTONS; b++)
    if (copies[b] >= 0) now |= 1 << BUTTON_LINE[b]; // (open: not pressed)
  static uint16_t down_ms[N]; // ...and one that has read as down for ten seconds is resting there: turned over, which lets it go
  for (int n = 0; n < N; n++)
    if (REST_AS_FOUND >> n & 1) {
      down_ms[n] = now >> n & 1 ? 0 : down_ms[n] + 1;
      if (down_ms[n] >= REST_AFTER_MS) down_ms[n] = 0, turned_over ^= 1 << n, now ^= 1 << n;
    }
  // A Hall line that flickers (Kevin's ball right, 2026-12-25: with the ball at rest its pin changed thousands of times
  // a second, high in a third of the looks, and "twice running" below let some 130 steps a second through). What tells
  // it from a roll is a reading that stood ONE look: a roll's step stood 4.1 ms at the least in five recorded minutes
  // (2026-12-16), a flicker's readings are each a toss of a coin (a quarter of its looks are such). FLICKER_BLIPS of
  // them within sixteen looks and the line flickers: its steps do not count, until 32 looks have gone by without one.
  // Steps go on in that time (a roll does not stop for it), so the count is of blips, not of changes. If the line
  // then stands at the other level than it had when the flicker was seen, that is one step: a slow roll's step that
  // came with a burst (ball up, that day: 159 changes at one) is still a step. The first step or two of a flicker
  // count as a roll's would: until its second blip it is one.
  // ponytail: a flicker that is nearly always at one level (1 look in 20 at the other) is seen late and let go early: a step or two a second gets through
  constexpr int FLICKER_BLIPS = 2;
  static uint8_t flips[4], trusted, told; // each ball line: whether its reading changed at the last two looks; its level when its flicker was seen (a bit a line); said in the log
  static uint32_t blips[4];               // ...and the looks, of the last 32, at which a reading of its had stood one look only (a bit a look)
  uint8_t noisy = flickering.load(), owed = 0; // owed: a line whose flicker has just ended at the other level
  for (int dir = 0; dir < 4; dir++) {
    const int bit = BALL_UP + dir;
    flips[dir] = (flips[dir] << 1 | ((now ^ last) >> bit & 1)) & 3;
    blips[dir] = blips[dir] << 1 | (flips[dir] == 3);
    if (!(noisy >> dir & 1)) {
      if (__builtin_popcount(blips[dir] & 0xFFFF) >= FLICKER_BLIPS) noisy |= 1 << dir, trusted = (trusted & ~(1 << dir)) | (settled >> bit & 1) << dir;
    } else if (!blips[dir]) {
      noisy &= ~(1 << dir);
      if ((settled >> bit & 1) != (trusted >> dir & 1)) owed |= 1 << dir;
    }
    if (noisy & ~told & 1 << dir)
      told |= 1 << dir, fprintf(stderr, "The ball: %s (%s) flickers: readings of it stand one look (a millisecond), which no roll's do. Its steps do not count while it does.\n", LINES[bit].name, LINES[bit].header);
  }
  flickering = noisy;
  // a line counts as changed when it has read the new level twice running: one stray reading is nothing
  const uint8_t steady = ~(now ^ last), changed = (now ^ settled) & steady;
  last = now, settled ^= changed, tick++;
  // A, B and the ball's button: down and up as they are (ctl::Button's steadying: eight readings alike), not its
  // taps and holds, which say nothing until the button is let go: the ball's press drags, and a game holds A or B.
  for (int b = 0; b < BUTTONS; b++) {
    const int line = BUTTON_LINE[b];
    const bool was_down = button[b].down, key = line != BALL_PUSH; // (the ball's is the pointer's button; the others are keys: poll())
    button[b].sample(!(now >> line & 1));
    if (button[b].down != was_down) (key ? key_changes[b < 2 ? b : 2] : push_changes)++, moved[line] += button[b].down;
    static const int KIND[BUTTONS] = {click::A, click::B, click::BALL, click::DRUM}; // (BUTTON_LINE's order. Each its own kind of click since 2026-12-26: Kevin, "add separate options for A, B, drum click, ball movement, ball click")
    if (button[b].down && !was_down) click::ask(KIND[b]); // (the ball's too: Kevin, 2026-12-26, "the ball push should also clic the haptics")
  }
  // The clicker (click.h): main.cpp's three buttons as they go down (it says a press only when one is let go, which
  // is too late to feel), a step of its drum, and the pattern being played.
  // The drum: a click a detent, to main.cpp's counts as its own encoder's went (and as the keys that stand in for
  // the controls add to them). A to B is asked for only on the way INTO it, from another place or from none: once
  // there, the way out shows on the lines by itself (both its neighbours pull one low), so a drum at rest costs nothing.
  // The boost by the time for three places, which were one click: the same turning, the same boost.
  static ctl::Floating drum;
  static uint32_t drum_clicked;
  const bool a_low = !hw::pin_get(PIN_ENC_A), b_low = !hw::pin_get(PIN_ENC_B);
  if (drum_untried && !a_low) drum_try();
  if (board::drum_read_apart) { // (not if drum_try() found A's line will not be driven: then it is main.cpp's encoder's again)
    if (const int click = drum.sample(a_low, b_low, drum_asked && !a_low && !b_low && drum.at != ctl::Floating::A_B && drum_joined())) {
      // (The drum is NOT turned with the picture, here or on the desktop: Kevin, 2026-12-26, with Auto rotate turning
      // the ball's lines and the drum for the other top, as it had since 12-19: "the ball is correct in one
      // orientation and not in the other". A line that turned it here was written that morning and never built.)
      touched.turn[0] = touched.turn[0] + click;
      touched.boosted[0] = touched.boosted[0] + click * ctl::boost(3 * (tick - drum_clicked));
      drum_clicked = tick, control_clicks++;
    }
    drum_at = drum.at;
  }
  static ctl::Button own[3];
  static const uint8_t OWN_PIN[3] = {PIN_ENC_PUSH, PIN_BACK, PIN_NEXT};
  static uint32_t steps_seen;
  for (int b = 0; b < 3; b++) {
    const bool was_down = own[b].down;
    own[b].sample(!hw::pin_get(OWN_PIN[b]));
    if (own[b].down && !was_down) click::ask(click::PRESS);
  }
  if (control_clicks != steps_seen) steps_seen = control_clicks, click::ask(click::STEP);
  click::tick();
  // The ball: each of its four lines changes level once a step that way (they are Hall switches over the
  // rollers' magnets, not an encoder's pair), so a change of either edge is a step.
  // Not while the probe is going into its holder or coming out (fit.h: fit_holder_busy): its magnet trips these switches.
  static int not_the_balls;
  static uint32_t said_at;
  for (int dir = 0; dir < 4; dir++)
    if ((changed >> (BALL_UP + dir) & 1 && !(noisy >> dir & 1)) || owed >> dir & 1) { // (a flickering line's changes are nobody rolling it)
      if (fit_holder_busy()) stepped[dir] = tick, not_the_balls++;
      else {
        rolled[dir] += speed(tick - stepped[dir]), stepped[dir] = tick, moved[BALL_UP + dir]++;
        // The ball's roll as a click (the kind `roll`: off as it comes, Settings' Clicks has it). Not one a step: a roll
        // is a step every few milliseconds, and clicks asked one upon another hold the coil in and are no clicks.
        // ROLL_GAP_MS is the knob (HUBBA_ROLL_GAP_MS on the board).
        // THE FASTER THE ROLL, THE LONGER ITS CLICK IS IN (Kevin, 2026-12-27: "make some speed dependency, so a softer
        // ball roll gets longer the faster its moving"). How fast: the steps counted since the last click, which is one
        // for a slow roll (each step its own click) and ROLL_FULL or more for a flick (a step stands 4 ms at the least:
        // ten in a gap of 40). One step: the kind's own length; ROLL_FULL of them: click::fast_ms more (Settings'
        // "Fast roll +"); between, in proportion. A pause of four gaps forgets the count (steps of a roll that
        // stopped are not the next roll's speed). And a click as long as the gap would hold the coil in: the gap is
        // twice the click's length at the least. ponytail: ROLL_FULL (HUBBA_ROLL_FULL) is a guess from his recorded
        // steps, never heard: the ear's knob is the setting, this one is for where "fastest" is.
        static uint32_t rolled_at, roll_steps;
        static const uint32_t ROLL_GAP_MS = getenv("HUBBA_ROLL_GAP_MS") ? atoi(getenv("HUBBA_ROLL_GAP_MS")) : 40;
        static const int ROLL_FULL = getenv("HUBBA_ROLL_FULL") && atoi(getenv("HUBBA_ROLL_FULL")) > 1 ? atoi(getenv("HUBBA_ROLL_FULL")) : 7;
        if (tick - rolled_at > 4 * ROLL_GAP_MS) roll_steps = 0;
        if (roll_steps < 1000) roll_steps++;
        const int more = roll_more((int)roll_steps, ROLL_FULL, click::fast_ms);
        if (const uint32_t length = click::in_ms(click::ROLL, more); tick - rolled_at >= (2 * length > ROLL_GAP_MS ? 2 * length : ROLL_GAP_MS)) rolled_at = tick, roll_steps = 0, click::ask(click::ROLL, more);
      }
    }
  if (not_the_balls && !fit_holder_busy() && tick - said_at > 0) fprintf(stderr, "The ball: %d steps not counted, a magnet was moving by the panel.\n", not_the_balls), not_the_balls = 0, said_at = tick;
  return true;
}

static void begin() {
  for (int n = 0; n < N; n++) {
    const Line &l = LINES[n];
    pads_were[n][0] = hw::pads[l.pad / 4], pads_were[n][1] = l.other ? hw::pads[l.other / 4] : 0;
    if (!hw::real) level_word(l) = REST_AS_FOUND >> n & 1 ? level_word(l) & ~(1u << (l.line % 32)) : level_word(l) | 1u << (l.line % 32); // the model: nothing pressed (a pull-up; and A's switch as a normally-closed one, which holds its line low)
  }
  pads_set();
  begun = true;
  // The drum's A: an output at the GPIO, low, behind a pad whose driver is off (drum_joined() switches it). The pad
  // first, so that nothing is driven on the way; pad_last, so that pads_keep() keeps it. Hubba's way out makes every
  // line an input again (board/link.h). From here on main.cpp's own encoder is told nobody turns the drum.
  if (hw::real && hw::has_line(PIN_ENC_A)) {
    hw::pads[hw::PINS[PIN_ENC_A].pad / 4] = hw::pad_last[PIN_ENC_A] = PAD_IN;
    hw::gpio_reg(PIN_ENC_A, 0x1C) = hw::line_bit(PIN_ENC_A);
    hw::gpio_reg(PIN_ENC_A, 0x10) = hw::gpio_reg(PIN_ENC_A, 0x10) & ~hw::line_bit(PIN_ENC_A);
  }
  board::drum_read_apart = true;
  if (hw::real) busy_wait_us_32(200); // (a pull-up needs a moment to lift a line that was low)
  uint8_t now = 0;
  for (int n = 0; n < N; n++) now |= high(LINES[n]) << n;
  raw_was = now;
  turned_over = ~now & REST_AS_FOUND; // (found low: that is this line's rest)
  now ^= turned_over;
  settled = last = now; // as the lines stand: a Hall line that rests low is not a step at every start
  static repeating_timer_t timer;
  add_repeating_timer_us(-1000, sample, nullptr, &timer);
}
static void end() { // the pads as they were found (from Hubba's way out: only registers are written)
  if (!hw::real || !hw::pads || !begun) return; // (stopped before begin(): what would be put back is nothing, and a pad written 0 is a driver switched on)
  for (int n = 0; n < N; n++) {
    hw::pads[LINES[n].pad / 4] = pads_were[n][0];
    if (LINES[n].other) hw::pads[LINES[n].other / 4] = pads_were[n][1];
  }
}

static void tell(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void tell(const char *format, ...) { // a line to deskd.py
  char line[80];
  va_list args;
  va_start(args, format);
  const int n = vsnprintf(line, sizeof line, format, args);
  va_end(args);
  if (n > 0) desk::to_input(line, n < (int)sizeof line ? n : sizeof line - 1);
}
static void tap(const char *key) { tell("k %s 1;k %s 0", key, key); }

// main.cpp's controls_task hands over what its own controls have done since it last looked. While the desktop
// has the panel they are the desktop's: taken here, so the on-panel menu does not open over it.
static void firmware(int *turn, int *boosted, int *press, int *hold) {
  // Kevin, 2026-12-25: "our up down control for adjusting values are flipped. scrolling through options is right but
  // adjusting them makes up have the number go down". To osd.h a click "on" is down the list AND more of a held item
  // (a knob's way, as on the RP2350, whose file that is); here the drum and the keys are up and down: with an item
  // held, up is more. (The keys j k come through here too: main.cpp's controls_task hands over all of it.)
  if (!desk::on && osd::now.open && osd::now.held) turn[0] = -turn[0], boosted[0] = -boosted[0];
  if (!desk::on) return;
  for (int n = turn[0] < 0 ? -turn[0] : turn[0]; n-- > 0;) tell("b %d 1;b %d 0", turn[0] > 0 ? 5 : 4, turn[0] > 0 ? 5 : 4); // (a click on: the wheel down, as the menu's pick goes down)
  for (int n = press[PUSH]; n-- > 0;) tap(KEY_OK);
  for (int n = press[BACK]; n-- > 0;) tap(KEY_BACK);
  for (int n = press[NEXT]; n-- > 0;) tap(KEY_NEXT);
  if (hold[BACK]) tell("home");
  if (hold[PUSH]) tell("kbd");
  for (int n = 0; n < 2; n++) turn[n] = boosted[n] = 0;
  for (int n = 0; n < N_BUTTONS; n++) press[n] = hold[n] = 0;
}

static void write_whole(const std::string &path, const char *text) { // beside, and renamed: nobody reads half a file
  if (FILE *f = fopen((path + ".new").c_str(), "w")) fputs(text, f), fclose(f), rename((path + ".new").c_str(), path.c_str());
}

// The main loop, fifty times a second. The ball's steps go to the desktop sooner, at most ROLL_US after their pin moved
// (Kevin, 2026-12-19: "we should poll the trackball more often"). A gate of their own, not a shorter one for all of
// this: BOTH_LOOKS counts the turns below. (The pins themselves are read a thousand times a second, and no step was
// lost at that: a recording of that day. What smooths the pointer is deskd.py's glide.)
constexpr uint64_t ROLL_US = 4000;
static void poll(uint64_t now) {
  static uint64_t next, table_at, pads_at, roll_at;
  static const std::string dir = desk::run(), tilt_file = dir + "/tilt", motion_file = dir + "/motion", table_file = dir + "/controls";
  if (now >= roll_at) {
    roll_at = now + ROLL_US;
    if (const int u = rolled[0].exchange(0), d = rolled[1].exchange(0), l = rolled[2].exchange(0), r = rolled[3].exchange(0); u || d || l || r) tell("roll %d %d %d %d", u, d, l, r);
  }
  if (now < next) return;
  next = now + 20000;
  if (now >= pads_at) pads_at = now + 1000000, noInterrupts(), pads_set(), hw::pads_keep(), interrupts(); // (the timer kept out: drum_joined() has a pad another way for a moment)
  static bool pushed;
  for (int n = std::min(push_changes.exchange(0), 8); n-- > 0;) pushed = !pushed, tell("b 1 %d", pushed);
  static const char *const KEY[3] = {KEY_A, KEY_B, KEY_DRUM};
  static bool key_down[3]; // A, B, the drum's press
  for (int b = 0; b < 3; b++)
    for (int n = std::min(key_changes[b].exchange(0), 8); n-- > 0;) key_down[b] = !key_down[b], tell("k %s %d", KEY[b], key_down[b]);
  // A and B held together for five seconds (Kevin, 2026-12-18: a second; 2026-12-19: "make holding both for 5 seconds
  // reinit the display"): the panel's set-up written again, and out to the first screen, whatever shows. Here and not in
  // deskd.py, so that the panel is set up again even with the desktop hung. (A game holds A or B, and both for a moment:
  // both at once for five seconds is nobody's.)
  static int both;
  if (!(key_down[0] && key_down[1])) both = 0;
  else if (++both == BOTH_LOOKS) {
    char line[] = "re-init panel";
    desk::say(line), tell("main"), click::ask(click::ASK);
  }
  // the tilt sensor: its file every other look (25 a second) while a chip answers
  static bool tilting, odd;
  const TiltNow tilt = fit_tilt();
  char text[900];
  if (tilt.there && (odd = !odd)) {
    snprintf(text, sizeof text, "%.3f %.3f %.3f %d\n", tilt.down[0], tilt.down[1], tilt.down[2], tilt.shakes);
    write_whole(tilt_file, text), tilting = true;
    // ...and all the chip says, for whoever wants more than which way is down (desk/motion.py; TOOLS.md): a line a
    // thing, its name first, in the picture's axes (x to its right, y down it, z out of the panel towards you).
    int m = snprintf(text, sizeof text, "down %.3f %.3f %.3f\nshakes %d\nchip %s\n", tilt.down[0], tilt.down[1], tilt.down[2], tilt.shakes, tilt.chip);
    if (tilt.has & 1) m += snprintf(text + m, sizeof text - m, "spin %.2f %.2f %.2f\nwarm %.1f\n", tilt.spin[0], tilt.spin[1], tilt.spin[2], tilt.warm);
    if (tilt.has & 2) m += snprintf(text + m, sizeof text - m, "field %.1f %.1f %.1f%s\n", tilt.field[0], tilt.field[1], tilt.field[2], tilt.has & 4 ? " beyond" : "");
    if (tilt.has & 8) m += snprintf(text + m, sizeof text - m, "odd\n"); // it reads nothing like a thing at rest: not to be believed (tilt.h, Shaken)
    // ...and for the calibrations (desk/iron.py, desk/motion.py), in the CHIP's own axes, which no turn of the picture
    // changes: how the chip lies as the picture is turned now, and its force and its compass exactly as it reads them
    // (the lines above have the calibrations' findings taken off; these never)
    m += snprintf(text + m, sizeof text - m, "turn %d\nraw force %.4f %.4f %.4f\n", tilt.turn, tilt.chip_force[0], tilt.chip_force[1], tilt.chip_force[2]);
    if (tilt.has & 2) m += snprintf(text + m, sizeof text - m, "raw field %.2f %.2f %.2f\n", tilt.chip_field[0], tilt.chip_field[1], tilt.chip_field[2]);
    write_whole(motion_file, text);
  } else if (!tilt.there && tilting) unlink(tilt_file.c_str()), unlink(motion_file.c_str()), tilting = false;
  // the table, four times a second, when it says something new
  if (now < table_at) return;
  table_at = now + 250000;
  static std::string said;
  const uint32_t pins = gpio_get_all();
  const auto open_or = [](bool is_high) { return is_high ? "open" : "closed"; };
  static const char *const JOINED[4] = {"B C", "A C", "A B", "-"}; // the drum's two legs that are joined now (C: the middle one, held low by hw::DRUM_C); -: none, on its way
  char drum_reads[12];
  if (board::drum_read_apart) snprintf(drum_reads, sizeof drum_reads, "%s", JOINED[drum_at.load() & 3]);
  else snprintf(drum_reads, sizeof drum_reads, "%s %s", pins >> PIN_ENC_A & 1 ? "high" : "low", pins >> PIN_ENC_B & 1 ? "high" : "low"); // (drum_try() failed: its two lines, as before)
  int n = snprintf(text, sizeof text, "drum\t%s %s\t%s\t%u clicks\n", hw::PINS[PIN_ENC_A].header, hw::PINS[PIN_ENC_B].header, drum_reads, (unsigned)control_clicks);
  static const char *const OWN[3] = {"OK", "Back", "Next"};
  static const int OWN_PIN[3] = {PIN_ENC_PUSH, PIN_BACK, PIN_NEXT};
  for (int b = 0; b < 3; b++) n += snprintf(text + n, sizeof text - n, "%s\t%s\t%s\t\n", OWN[b], hw::has_pin(OWN_PIN[b]) ? hw::PINS[OWN_PIN[b]].header : "-", open_or(pins >> OWN_PIN[b] & 1)); // (-: no pin for it here, as Back since 2026-12-26; it reads open)
  n += snprintf(text + n, sizeof text - n, "(those three)\t\t\t%u presses\n", (unsigned)control_presses);
  n += snprintf(text + n, sizeof text - n, "clicker\t%s\t%s\t%u clicks\n", hw::CLICK.header, hw::click_is_in() ? "in" : "out", (unsigned)click::started.load());
  n += snprintf(text + n, sizeof text - n, "soft clicker\t%s\t%s\t\n", hw::CLICKS[1].header, hw::click_is_in(1) ? "in" : "out"); // (no count of its own: `clicker` counts every click begun, and a row with a count is somebody's use to the desktop: desk/probe.py, uses)
  for (int l = 0; l < N; l++) {
    int copied = -1; // (a button on a Hall output's wire: sample())
    for (int b = 0; b < BUTTONS; b++)
      if (BUTTON_LINE[b] == l) copied = copies[b].load();
    char state[40];
    snprintf(state, sizeof state, copied >= 0 ? "copies %s" : "%s", copied >= 0 ? LINES[BALL_UP + copied].name : l >= BALL_UP && l <= BALL_RIGHT ? (flickering >> (l - BALL_UP) & 1 ? "flickers" : settled >> l & 1 ? "high" : "low") : open_or(settled >> l & 1));
    n += snprintf(text + n, sizeof text - n, "%s\t%s\t%s\t%u %s\n", LINES[l].name, LINES[l].header, state, (unsigned)moved[l].load(), l >= BALL_UP && l <= BALL_RIGHT ? "steps" : "presses");
  }
  if (tilt.there) n += snprintf(text + n, sizeof text - n, "tilt\t%s %s\t%s: down is %+.2f %+.2f %+.2f g%s\t%d shakes\n", TILT_CLOCK.header, TILT_DATA.header, tilt.chip, tilt.down[0], tilt.down[1], tilt.down[2], tilt.has & 8 ? " (READS WRONG: its 3.3 V and ground?)" : "", tilt.shakes);
  else n += snprintf(text + n, sizeof text - n, "tilt\t%s %s\t%s\t\n", TILT_CLOCK.header, TILT_DATA.header, tilt.chip);
  if (said != text) said = text, write_whole(table_file, text);
}
} // namespace toy

static void desk_controls(int *turn, int *boosted, int *press, int *hold) { toy::firmware(turn, boosted, press, hold); }
