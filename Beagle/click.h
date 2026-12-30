// The clicker: a relay pulsed for a click that can be felt and heard (hw::CLICK, power-wiring.html drawing 5).
//
// A click is a pattern: milliseconds in, out, in, ... up to STEPS of them. Each kind of happening has its own
// (Kevin, 2026-12-16: "make different clicks for each one (with duration and maybe a few pulses on some)"):
//   press   OK or Next goes down (main.cpp's own buttons: none is fitted on this unit)
//   ab      two pulses: an app's to ask for (until 2026-12-26 A, B and the drum's own press played it)
//   step    the drum moves a step
//   tap     the wand touches the glass (deskd.py says so)
//   ask     whatever an app asks for
//   a, b    the A button, the B button goes down           (Kevin, 2026-12-26: "add separate options for A, B,
//   drum    the drum's own press                            drum click, ball movement, ball click")
//   ball    the ball's press
//   roll    the ball rolls: a click at the most every toy.h's ROLL_GAP_MS while it does
// The `say` file plays and sets them, so the feel is tuned on the running board and not by building again:
//   click tap             play that kind's pattern
//   click tap=10 40 10    set it (and play it): in 10 ms, out 40, in 10. "click tap=" alone switches the kind off
//   click 15 30 15        play these numbers as they are
//   click list            every kind and its pattern, into the file `click`
// A pattern that was set lasts until Hubba stops: the ones below are what it starts with.
//
// TWO RELAYS since 2026-12-26 (Kevin: "i'm going to use the other unused relay as a secondary, softer click"; "keep
// current relay on the probe taps and make a menu item to pick for each thing, we can also do doubles where both fire
// on button presses"): the first (hw::CLICK, P2.30: "main") and a softer one (hw::CLICKS[1], P2.19: "soft"). Each
// kind is played on main, soft, both at once, or neither ("off"): `relays`, a bit a relay ("softer", below, is a fifth word). Settings' Controls page,
// Clicks, has a row a kind; deskd.py says them here, at its start, when one is changed and once a minute:
//   click relays a=both b=both step=main drum=both roll=off ball=both tap=main    (any of them, in one line or several;
//                                                                                   a word nobody knows changes nothing)
//   click soft 12 30 12   play these numbers on the soft relay ("both", "main" likewise; plain numbers: main)
// `click list` has them as its last line. As the patterns, what was said lasts until Hubba stops, and what is below
// is what it starts with (the same as Settings shows with nothing chosen: desk/probe.py, CLICK_RELAYS).
// One click at a time over both relays: a new one takes the old one's place whichever relay that was on, and the
// quiet after a click (no tap taken) is for either coil's field.
//
// "SOFTER", a fifth word for a kind's relay (Kevin, 2026-12-26: "let's make an even softer click for the ball by
// pulsing for a shorter duration and make it selectable in the menu"): the soft relay, in for `short_ms` every
// stretch. (Until 2026-12-27 a stretch was CUT to that at the most, so a length over the pattern's own, 8 for the
// roll, did nothing; with the wider range he asked for that day, 1 to MOST_MS, it is the length, as "soft" has its
// own.) The pattern itself is kept, so a kind taken off "softer" is as it was.
//   click relays roll=softer   as the other four words; `click softer 14` plays numbers so
//   click short 4              the milliseconds (1 to MOST_MS), and plays nothing: the desktop says its setting
//                              click_short so with the relays (Settings, Clicks, "Softer ms"); `click list` has it
// ponytail: one length for every kind on "softer". A length a kind (`click roll=4` sets one now, until Hubba stops)
// if two kinds ever want different ones. A relay that is let go before its armature has landed may tick more
// quietly or not at all, and that changes with the cells' voltage: it is found by ear. Kevin's, 2026-12-27: 3.
//
// "SOFT" HAS A LENGTH TOO since 2026-12-27 (Kevin, having heard the two: "widen the spread a bit between the 2
// strengths"): a kind on "soft" is in for `long_ms` every stretch, whatever its pattern says (the roll's 8 and the
// drum's 10 were close to "softer"; 0: as the pattern has it, as it was until then). So the soft relay's two
// strengths are two lengths, each with a row in Settings' Clicks ("Soft ms", "Softer ms"), and how far apart they
// are is his. "main" and "both" play the pattern as it is written.
//   click long 12              the milliseconds (0, or 1 to MOST_MS), and plays nothing; `click soft 14` plays numbers so
//
// THE BALL'S ROLL IS IN FOR LONGER THE FASTER IT ROLLS (Kevin, 2026-12-27: "make some speed dependency, so a softer
// ball roll gets longer the faster its moving"): whoever asks for a click may ask for it so many milliseconds longer
// (ask's `more`: every stretch in, whatever relay the kind is on), and toy.h asks the roll's so, up to `fast_ms` at
// the fastest roll. Nothing else asks for more.
//   click fast 6               the milliseconds more at the fastest roll (0 to MOST_MS; 0: every roll alike), and plays
//                              nothing; the desktop says its setting click_fast so (Settings, Clicks, "Fast roll +")
//
// One at a time, and nothing waits its turn: a new click takes the place of the one being played (a spun drum would
// otherwise still be clicking a second later). No stretch of a pattern is in for longer than MOST_MS, whatever is
// asked: the coil is a 3 V one on the cells. (Clicks asked for one upon another can hold it in for longer.)
//
// "HOLD": A COIL IN, AND KEPT IN (Kevin, 2026-12-29: "an option in diagnostics where we can turn on and hold either
// or both of the relays"; each relay has an LED nood wired to it, which is lit for as long as its relay is in):
//   click hold main       that coil in until it is said otherwise ("soft", "both" likewise); "click hold off": out
// The one thing here that is in for longer than MOST_MS, and so it lets go by itself: HOLD_MS after it was last
// said. Whoever holds says it again while it means it (Diagnostics, twice a second for as long as it shows), so a
// program that has gone cannot leave a 3 V coil on the cells, at some 120 mA, until they are flat. A click on the
// other coil plays as ever; one on the held coil is not heard, and leaves it in. A held coil's field stands at the
// sensors for as long as it is held: the wand's place may be off by it (the zero was taken without it).
//
// NOTHING OF THIS HAS MOVED A RELAY (2026-12-16): the patterns are guesses. A relay of this size takes some 10 ms to
// pull in (a figure from another relay's sheet: this one's was not read), so a shorter stretch in may make no sound.
#pragma once
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace click {
constexpr int STEPS = 6, MOST_MS = 60, GAP_MS = 250, KINDS = 10, HOLD_MS = 3000;
enum { PRESS, AB, STEP, TAP, ASK, A, B, DRUM, BALL, ROLL };
static const char *const NAME[KINDS] = {"press", "ab", "step", "tap", "ask", "a", "b", "drum", "ball", "roll"};
static uint8_t table[KINDS + 1][STEPS] = {{14}, {14, 40, 14}, {10}, {12}, {14, 30, 14, 30, 14}, {14, 40, 14}, {14, 40, 14}, {14, 40, 14}, {14}, {8}}; // (a, b and the drum's press: two pulses, as they had as `ab`; the ball's press one, as it had as `press`; the last row: numbers played as they are)
constexpr int RELAYS = 5, SOFTER = 4;
static const char *const RELAY[RELAYS] = {"off", "main", "soft", "both", "softer"}; // the first four are the coils: bit 0 the first relay, bit 1 the soft one. "softer": the soft one, in for short_ms at the most
static uint8_t short_ms = 3, long_ms = 12;                                            // (`click short N`, `click long N`: what "softer" and "soft" are in for a stretch. 3: his own choice of 2026-12-27; 12: mine, to be heard)
static uint8_t fast_ms = 6;                                                           // (`click fast N`: what the fastest roll's click is in for longer than a slow one's. 6: mine, to be heard)
static int coils_of(int relay) { return relay == SOFTER ? 2 : relay; }
static uint8_t relays[KINDS + 1] = {3, 1, 1, 1, 1, 3, 3, 3, 3, 0, 1}; // each kind's (the last: numbers played as they are): the buttons (a, b, the drum's and the ball's press, and press) on both, the ball's roll off (it never clicked), everything else on the first, where it always was (a kind on the soft relay alone is silent on a unit that has none: the drum's step was, for an hour, on 2026-12-26). His to change: Settings, Clicks
static std::atomic<int> want{-1};         // the kind asked for (its low byte) and the milliseconds more (above it), until the timer takes it
static std::atomic<uint32_t> ms, started; // the timer's count of milliseconds; how many clicks have been begun (for `controls`, and the checks)
static std::atomic<uint32_t> quiet_until; // no tap is taken before this: a click's own field at the sensors must not read as another
static std::atomic<int> hold{0};          // the coils held in ("click hold"): bit 0 the first relay, bit 1 the soft one
static std::atomic<uint32_t> hold_until;  // ...and until when, unless it is said again
static std::atomic<uint32_t> hold_changes; // counts the times a coil was taken in or let go by a hold: a standing field has come or gone at the sensors (desk.h tells the fit: "moved")

static void ask(int kind, int more = 0) { // more: every stretch in that many milliseconds longer (the roll's, by its speed)
  if (kind < 0 || kind > KINDS) return;
  if (kind == TAP && int32_t(ms - quiet_until) < 0) return;
  want = kind | (more < 0 ? 0 : more > MOST_MS ? MOST_MS : more) << 8;
}
// How long a stretch in of `written` milliseconds is played for on this relay's word, with `more` on it: "softer" and
// "soft" have their own lengths, the coil's most is the most.
static int in_for(int relay, int written, int more = 0) {
  const int base = !written ? 0 : relay == SOFTER ? short_ms : relay == 2 && long_ms ? long_ms : written;
  return base && base + more > MOST_MS ? MOST_MS : base ? base + more : 0;
}
static int in_ms(int kind, int more = 0) { return kind < 0 || kind > KINDS ? 0 : in_for(relays[kind], table[kind][0], more); } // a kind's first stretch, as it would be played now

// The controls' timer, a thousand times a second: one register written a coil that changes. A coil is in while the
// click being played has it in, or while it is held.
static uint8_t wish; // the coils the click being played has in
static void coils(bool in, int which) { wish = in ? wish | which : wish & ~which; }
static void play() {
  static uint8_t playing[STEPS], step = STEPS, left, on;
  if (const int asked = want.exchange(-1); asked >= 0) {
    const int kind = asked & 255, more = asked >> 8, relay = relays[kind];
    if (step < STEPS) coils(false, on & ~coils_of(relay));
    memcpy(playing, table[kind], sizeof playing);
    for (int n = 0; n < STEPS; n += 2) playing[n] = in_for(relay, playing[n], more); // (the stretches in, the even ones: "soft" and "softer" their own lengths, and what was asked more)
    step = 0, left = playing[0], on = coils_of(relay);
    if (!left || !on) step = STEPS; // (a kind switched off, or one with no relay)
    else {
      int whole = 0;
      for (const uint8_t part : playing) whole += part;
      started++, quiet_until = ms + whole + 120;
    }
    coils(step < STEPS, on);
    return;
  }
  if (step >= STEPS || --left) return;
  left = ++step < STEPS ? playing[step] : 0;
  if (!left) step = STEPS;
  coils(step < STEPS && !(step & 1), on); // the even stretches are in, the odd ones out
}
static void tick() {
  static uint8_t out; // the coils as the pins were last given them
  ms++;
  play();
  if (hold && int32_t(ms - hold_until) >= 0) hold = 0, hold_changes++, quiet_until = ms + 120; // (nobody said it again: let go)
  const uint8_t in = wish | hold;
  for (int c = 0; c < 2; c++)
    if ((in ^ out) >> c & 1) hw::click_coil(in >> c & 1, c);
  out = in;
}

static void list(FILE *f) {
  for (int k = 0; k < KINDS; k++) {
    fprintf(f, "%s", NAME[k]);
    for (int n = 0; n < STEPS && table[k][n]; n++) fprintf(f, " %d", table[k][n]);
    fprintf(f, "\n");
  }
  fprintf(f, "long %d\nshort %d\nfast %d\nrelays", long_ms, short_ms, fast_ms); // (the relays stay the last line)
  for (int k = 0; k < KINDS; k++) fprintf(f, " %s=%s", NAME[k], RELAY[relays[k]]);
  fprintf(f, "\n");
}

// What follows "click" in a line of the `say` file.
static void say(const char *text) {
  while (*text == ' ') text++;
  const auto word = [&](const char *const *names, int count) { // the word text begins with, of these -> which, and past it; -1: none of them
    for (int w = 0; w < count; w++)
      if (const size_t n = strlen(names[w]); !strncmp(text, names[w], n) && (!text[n] || text[n] == ' ' || text[n] == '=')) return text += n, w;
    return -1;
  };
  if (!strncmp(text, "relays ", 7)) { // "relays press=both step=soft": each kind named gets the relay named
    for (text += 7; *text;) {
      while (*text == ' ') text++;
      const int kind = word(NAME, KINDS);
      if (kind < 0 || *text++ != '=') return;
      if (const int relay = word(RELAY, RELAYS); relay >= 0) relays[kind] = relay;
      else return;
    }
    return;
  }
  if (!strncmp(text, "hold", 4) && (!text[4] || text[4] == ' ')) { // "hold main" (soft, both): those coils in, for HOLD_MS unless it is said again; "hold off", or "hold" alone: out
    for (text += 4; *text == ' ';) text++;
    int relay = *text ? word(RELAY, 4) : 0; // (the four that are coils: "softer" is a length, and a held coil has none)
    if (relay < 0 || *text) return;
    if (hw::panel_out) relay = 0; // a dark panel holds no coil: Diagnostics goes on saying it through a sleep (its window is still there), and a coil is 120 mA of the cells for as long as that lasts. Said again after the wake, it is held again
    if (relay != hold) hold_changes++, quiet_until = ms + 120; // (a coil's field comes or goes: no tap is made of that)
    hold_until = ms + HOLD_MS, hold = relay;
    return;
  }
  if (!strncmp(text, "short ", 6)) { // "short 4": what a kind on "softer" is in for, a stretch. Nothing is played
    char *end;
    if (const long v = strtol(text + 6, &end, 10); end != text + 6 && !*end) short_ms = v < 1 ? 1 : v > MOST_MS ? MOST_MS : v;
    return;
  }
  if (!strncmp(text, "long ", 5)) { // "long 12": what a kind on "soft" is in for, a stretch (0: as its pattern has it). Nothing is played
    char *end;
    if (const long v = strtol(text + 5, &end, 10); end != text + 5 && !*end) long_ms = v < 0 ? 0 : v > MOST_MS ? MOST_MS : v;
    return;
  }
  if (!strncmp(text, "fast ", 5)) { // "fast 6": what the fastest roll's click is in for longer than a slow one's (0: no longer). Nothing is played
    char *end;
    if (const long v = strtol(text + 5, &end, 10); end != text + 5 && !*end) fast_ms = v < 0 ? 0 : v > MOST_MS ? MOST_MS : v;
    return;
  }
  relays[KINDS] = 1; // numbers: on the first relay, unless a relay's word comes before them
  if (const char *was = text; true) {
    if (const int relay = word(RELAY, RELAYS); relay > 0 && *text == ' ') relays[KINDS] = relay;
    else text = was;
  }
  while (*text == ' ') text++;
  int kind = KINDS;
  for (int k = 0; k < KINDS; k++) {
    const size_t n = strlen(NAME[k]);
    if (!strncmp(text, NAME[k], n) && (!text[n] || text[n] == '=')) kind = k, text += n;
  }
  if (kind < KINDS && !*text) return ask(kind);
  if (kind == KINDS && !*text) return; // (nothing at all, or a kind nobody knows)
  if (*text == '=') text++;
  uint8_t row[STEPS] = {};
  for (int n = 0; n < STEPS; n++) {
    char *end;
    const long v = strtol(text, &end, 10);
    if (end == text) break;
    if (*end && *end != ' ') return; // (not numbers: nothing is changed)
    const long most = n & 1 ? GAP_MS : MOST_MS;
    row[n] = v < 1 ? 1 : v > most ? most : v;
    text = end;
  }
  memcpy(table[kind], row, sizeof row);
  ask(kind);
}

// One runnable check of the player, with a made-up coil: the pattern is played as written, ends out, and a new
// one takes the old one's place.
static bool check(bool (*coil)(int)) {
  int soft_in = 0; // (the soft coil's milliseconds in, counted beside the first's)
  const uint8_t long_was = long_ms;
  long_ms = 0; // ("soft" as the pattern has it, for what follows: its own length is tried at the end)
  const auto play = [&](int ticks) { int in = 0; for (int n = 0; n < ticks; n++) tick(), in += coil(0), soft_in += coil(1); return in; };
  say(" 3 2 4"); // in 3, out 2, in 4
  if (play(1) != 1 || play(2) != 2 || play(2) != 0 || play(4) != 4 || play(20) != 0) return false;
  say(" 50"), play(5), say(" 2"); // a long one, cut short by a new one
  if (play(1) != 1 || play(1) != 1 || play(30) != 0) return false;
  say(" 999"); // more than the coil may have
  if (play(200) != MOST_MS || coil(0) || soft_in) return false; // (...and none of that moved the soft coil)
  // The second, softer relay. Numbers asked for it are played on it and not on the first; "both" on the two at once;
  // a click on the first takes the place of one being played on the soft one, which is put out. "relays" gives each
  // kind named its relay and leaves the others: a kind on both moves both, one that is off moves none and is no click.
  uint8_t were[KINDS + 1];
  memcpy(were, relays, sizeof were);
  say("soft 3 2 4");
  if (play(30) != 0 || soft_in != 7) return false;
  soft_in = 0, say("both 3 2 4");
  if (play(30) != 7 || soft_in != 7) return false;
  soft_in = 0, say("soft 50"), play(5), say(" 2");
  if (play(1) != 1 || coil(1) || play(40) != 1 || soft_in != 5) return false;
  const int ab_in = table[AB][0] + table[AB][2];
  soft_in = 0, say("relays tap=main ab=soft press=both"), ask(AB);
  if (play(200) != 0 || soft_in != ab_in || relays[TAP] != 1 || relays[PRESS] != 3 || relays[STEP] != were[STEP]) return false;
  soft_in = 0, say("relays ab=both"), ask(AB);
  if (play(200) != ab_in || soft_in != ab_in) return false;
  const uint32_t begun = started;
  soft_in = 0, say("relays ab=off"), ask(AB);
  if (play(200) != 0 || soft_in || started != begun) return false;
  say("relays ab=nonsense step=soft"), say("relays what=main"); // a word nobody knows: nothing after it is changed
  bool kept = relays[AB] == 0 && relays[STEP] == were[STEP];
  // The kinds of 2026-12-26, each its own: "a" is not "ab" nor "ask", "b" is not "ball" nor "both"; the desktop's two
  // lines; A on the soft relay alone moves it and not the first, the ball's roll is off as it comes and is no click
  say("relays a=soft b=main ask=both ball=off roll=main"), say("relays drum=both");
  kept = kept && relays[A] == 2 && relays[B] == 1 && relays[ASK] == 3 && relays[BALL] == 0 && relays[ROLL] == 1 && relays[DRUM] == 3 && relays[AB] == 0;
  soft_in = 0, ask(A);
  kept = kept && play(200) == 0 && soft_in == table[A][0] + table[A][2] && were[ROLL] == 0 && were[A] == 3 && were[TAP] == 1;
  // "softer": the soft coil alone, each stretch in cut to the short length and the pattern left as it was; "short N"
  // sets that length and plays nothing, nor does a word that is no number change it; numbers asked for "softer" likewise
  const uint8_t short_was = short_ms, a_was = table[A][0];
  const uint32_t so_far = started;
  say("short 3"), say("short x"), say("relays a=softer b=soft");
  kept = kept && started == so_far && short_ms == 3 && relays[A] == SOFTER && relays[B] == 2 && a_was > 3;
  soft_in = 0, ask(A);
  kept = kept && play(3 + table[A][1]) == 0 && soft_in == 3 && play(200) == 0 && soft_in == 6 && table[A][0] == a_was && started == so_far + 1; // (two pulses, 3 and 3, and the stretch out between them as long as it was)
  soft_in = 0, say("softer 50 2 1");
  kept = kept && play(200) == 0 && soft_in == 6; // (3 and 3: its own length, the longer and the shorter alike, since 2026-12-27)
  // ...and a click asked for with more on it (the roll's, by its speed) is in that much longer every stretch, on
  // "softer", on "soft" and as the pattern is written; never past the coil's most; "fast N" sets what toy.h asks at
  // the most and plays nothing; in_ms says the length beforehand
  const uint8_t fast_was = fast_ms, long_now = long_ms, roll_was = relays[ROLL];
  const uint32_t before_fast = started;
  say("fast 9"), say("fast x"), say("relays roll=softer");
  kept = kept && started == before_fast && fast_ms == 9 && in_ms(ROLL) == 3 && in_ms(ROLL, 5) == 8 && in_ms(ROLL, 999) == MOST_MS;
  soft_in = 0, ask(ROLL), kept = kept && play(200) == 0 && soft_in == 3;
  soft_in = 0, ask(ROLL, 5), kept = kept && play(200) == 0 && soft_in == 8;
  soft_in = 0, ask(ROLL, 999), kept = kept && play(200) == 0 && soft_in == MOST_MS && !coil(1);
  long_ms = 12, say("relays roll=soft"), soft_in = 0, ask(ROLL, 4), kept = kept && play(200) == 0 && soft_in == 16 && in_ms(ROLL, 4) == 16;
  say("relays roll=main"), soft_in = 0, ask(ROLL, 4), kept = kept && play(200) == table[ROLL][0] + 4 && soft_in == 0;
  say("relays roll=off"), kept = kept && in_ms(ROLL, 4) == table[ROLL][0] + 4; // (a kind that is off plays nothing: the length is what it would be)
  say("fast 999"), kept = kept && fast_ms == MOST_MS;
  fast_ms = fast_was, long_ms = long_now, relays[ROLL] = roll_was;
  say("short 999"), kept = kept && short_ms == MOST_MS;
  short_ms = short_was;
  // "soft" with a length of its own: every stretch in is that long, the longer and the shorter alike, the gap as it
  // was; "long N" plays nothing; 0 is the pattern again; "both" and "main" never take it
  const uint32_t before_long = started;
  say("long 20"), say("long x"), say("relays a=soft b=both");
  kept = kept && started == before_long && long_ms == 20 && relays[A] == 2;
  soft_in = 0, ask(A);
  kept = kept && play(20 + table[A][1]) == 0 && soft_in == 20 && play(200) == 0 && soft_in == 40 && table[A][0] == a_was;
  soft_in = 0, say("soft 50 2 1");
  kept = kept && play(200) == 0 && soft_in == 40; // (20 and 20)
  soft_in = 0, ask(B);
  kept = kept && play(200) == table[B][0] + table[B][2] && soft_in == table[B][0] + table[B][2];
  say("long 0"), soft_in = 0, ask(A);
  kept = kept && play(200) == 0 && soft_in == table[A][0] + table[A][2];
  say("long 999"), kept = kept && long_ms == MOST_MS;
  long_ms = long_was;
  memcpy(relays, were, sizeof were);
  // "hold": a coil in and kept in, far longer than any click, until "hold off" or until HOLD_MS have gone by with
  // nobody saying it again; a click on the other coil plays as ever, and one on the held coil leaves it in
  soft_in = 0, say("hold main");
  kept = kept && play(500) == 500 && soft_in == 0;
  say("both 3 2 4"), kept = kept && play(100) == 100 && soft_in == 7;
  say(" 5"), kept = kept && play(50) == 50 && coil(0);
  say("hold both"), kept = kept && play(10) == 10 && coil(1);
  say("hold off"), kept = kept && play(5) == 0 && !coil(1);
  soft_in = 0, say("hold soft");
  kept = kept && play(HOLD_MS + 50) == 0 && soft_in == HOLD_MS - 1 && !coil(1); // (nobody said it again: let go)
  say("hold soft"), play(HOLD_MS - 10), say("hold soft"), play(100);
  kept = kept && coil(1) && !coil(0); // (said again in time: still in)
  say("hold softer"), say("hold main soft"), play(2), kept = kept && coil(1) && !coil(0); // (words that are no coil's: nothing changes)
  say("hold"), kept = kept && play(2) == 0 && !coil(1); // ("hold" alone lets go)
  const bool out_was = hw::panel_out; // a dark panel holds no coil, and one held as it goes dark is let go at the next saying; lit again, it holds
  say("hold main"), play(2), hw::panel_out = true, say("hold main"), kept = kept && play(2) == 0 && !coil(0);
  hw::panel_out = false, say("hold main"), kept = kept && play(2) == 2 && coil(0);
  hw::panel_out = out_was, say("hold"), play(1);
  return kept && !coil(0) && !coil(1);
}
} // namespace click
