// Host check: read the stream back the way the datasheet says the chips do (at each
// latch, chip c holds the 48 bits that ended 48*c edges earlier) and compare.
//   c++ -std=c++17 -Isrc test/check_encode.cpp -o /tmp/hubba_check && /tmp/hubba_check
#include <cassert>
#include <cstdio>
#include <vector>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

#include "automata.h"
#include "controls.h"
#include "mbi5353.h"
#include "menu.h"
#include "meter.h"
#include "osd.h"
using namespace mbi;

// distinct for every (lane, row, chip, channel, colour): 64800 coordinates, odd multiplier
static uint16_t gray(int lane, int row, int chip, int ch, int col) {
  return (uint16_t)(0x9E37u * (1 + lane + 5 * (row + 27 * (chip + 10 * (ch + 16 * col)))));
}

int main(int argc, char **argv) { // with a directory argument: also print the menu pages and save pattern frames there
  std::vector<uint8_t> s(FRAME_SYMBOLS);
  encode_frame(s.data(), gray);

  int latches = 0;
  for (size_t i = 0; i < s.size(); i++) {
    if (!(s[i] & LAT)) continue;
    assert(!(s[i - 1] & LAT)); // exactly one edge wide
    int row = latches / CHANNELS, ch = CHANNELS - 1 - latches % CHANNELS;
    for (int lane = 0; lane < LANES; lane++)
      for (int chip = 0; chip < CHIPS; chip++)
        for (int col = 0; col < 3; col++) {
          size_t first = i - 48 * chip - 47 + 16 * col;
          uint16_t v = 0;
          for (int b = 0; b < 16; b++) v = v << 1 | ((s[first + b] >> lane) & 1);
          assert(v == gray(lane, row, chip, ch, col));
        }
    latches++;
  }
  assert(latches == ROWS * CHANNELS);

  uint8_t cfg[CHAIN_BITS];
  assert(encode_config(cfg, 0x3740, 0x0A00, 0x0001) == CHAIN_BITS);
  uint64_t word = 0;
  for (size_t i = 0; i < CHAIN_BITS; i++) {
    assert(!!(cfg[i] & LAT) == (i >= CHAIN_BITS - 4));
    uint8_t d = cfg[i] & ALL_LANES;
    assert(d == 0 || d == ALL_LANES);
    word = (word << 1 | (d != 0)) & 0xFFFFFFFFFFFFull; // ends up as the nearest chip's 48 bits
  }
  assert(word == 0x37400A000001ull);

  { // continuity tester verdicts: node voltages A, B in mV
    using namespace meter;
    assert(judge(1652, 1649) == CONNECTED);     // probes touching
    assert(judge(1101, 1100) == CONNECTED);     // unequal pulls: joined, off-centre, still mid-rail
    assert(judge(3149, 75) == NOT_CONNECTED);   // probes apart, as logged on the real board
    assert(judge(1900, 1700) == NOT_CONNECTED); // a diode drop
    assert(judge(0, 0) == FAULT);               // probes agree at ground: the panel is not floating
    assert(judge(3300, 3299) == FAULT);         // ...or at the rail
    // A - B as logged on the real board with the probes held together
    for (int d : {0, 1, -1, -1, -1, -2, -2, -1, 0, 3, -2, -1, -1, -1, 0, 1, -1, 0, 0, 0, -1})
      assert(judge(1620 + d, 1620) == CONNECTED);
  }

  { // menu: keys in, knob changes and page out
    using namespace menu;
    assert(reg1() == 0x0740 && reg2 == 0x0A00 && reg3 == 0 && gclks_per_row() == 513); // boot defaults: the settings that gave a correct picture on the panel (16 grey bits)
    State m;
    auto at = [&](const char *name) { // select an item by name, on whichever page has it
      for (int i = 0; i < N_ITEMS; i++)
        if (!strcmp(ITEMS[i].name, name))
          for (int page = 0; page < page_count(); page++) {
            const Page here = page_at(page);
            for (int k = 0; k < here.n; k++)
              if (here.list[k] == i) return m.page = page, m.cur = i;
          }
      assert(!"no such item on any page");
      return -1;
    };
    auto press = [&](const char *keys) { // returns the last key's result, effects of all of them
      Out all;
      for (; *keys; keys++) {
        const Out o = key(m, *keys);
        all.fx |= o.fx, all.act = o.act, all.clear |= o.clear, all.keep |= o.keep, all.next |= o.next;
      }
      return all;
    };
    const char *UP = "\x1b[A", *DOWN = "\x1b[B", *RIGHT = "\x1b[C", *LEFT = "\x1b[D";

    // the PANEL page is the one it always was: 34 items, two columns of 17, the same ones in the same order
    const Page panel = page_at(0);
    assert(panel.which == PAGE_PANEL && panel.n == PAGE_CELLS && panel.parts == 1);
    for (int k = 0; k < panel.n; k++) assert(panel.list[k] == k && !ITEMS[k].pages);
    assert(!strcmp(ITEMS[PAGE_CELLS - 1].name, "factory defaults") && ITEMS[PAGE_CELLS].pages);

    // arrows, including one split across two reads, and the selection going round the page
    press("\x1b"), press("[B");
    assert(m.cur == 1);
    press(UP), press(UP);
    assert(m.cur == PAGE_CELLS - 1);
    press(DOWN);
    assert(m.cur == 0);

    // amounts step and stop at both ends: brightness never goes round from nothing to full
    at("level");
    assert(press(RIGHT).fx == FX_FRAME && level == 8192);
    for (int i = 0; i < 20; i++) press(RIGHT);
    assert(level == 65535 && press(RIGHT).fx == 0);
    assert(press(LEFT).fx == FX_FRAME && level == 32768);
    for (int i = 0; i < 20; i++) press(LEFT);
    assert(level == 0 && press(LEFT).fx == 0);
    // lists of choices go round: left of the first is the last
    at("DATA line");
    assert(press(LEFT).fx == FX_FRAME && sel[0] == LANES - 1 && press(RIGHT).fx == FX_FRAME && sel[0] == -1);
    at("pattern");
    assert(press(LEFT).fx == FX_FRAME && pattern == px::N_PATTERNS - 1 && press(RIGHT).fx == FX_FRAME && pattern == 0);
    at("colour order");
    orient[4] = 5;
    assert(press(RIGHT).fx == FX_FRAME && orient[4] == 0 && press(LEFT).fx == FX_FRAME && orient[4] == 5);
    orient[4] = 0;
    at("DATA line");
    assert(press("3\r").fx == FX_FRAME && sel[0] == 3);
    at("GCLK");
    press(RIGHT), press(RIGHT), press(RIGHT);
    assert(gclk_khz == 25000);
    press(LEFT);
    assert(gclk_khz == 20000);
    assert(press("500\r").fx == (FX_SCAN | FX_FRAME) && gclk_khz == 500);
    at("PWM section");
    assert(press("300\r\n").fx == FX_CONFIG && section == 256); // snapped to a power of two, CRLF applied once
    press(LEFT), press(LEFT);
    assert(section == 128);

    // bit fields of reg2, raw hex, and a lone Esc cancelling an entry
    at("current gain");
    assert(press(LEFT).fx == 0 && reg2 == 0x0A00); // low is the end: Left does not go round to high (3 x the current)
    press(RIGHT);
    assert(reg2 == 0x0E00 && press(RIGHT).fx == 0);
    at("fine gain");
    press(RIGHT);
    assert(reg2 == 0x0E40);
    at("reg3 raw");
    assert(press("0400\r").fx == FX_CONFIG && reg3 == 0x0400);
    press("12\x1b");
    assert(press("r").clear && !*m.edit && reg3 == 0x0400);

    // CTRL only changes on Enter; Enter as CRLF runs an action once
    at("CTRL");
    assert(press(RIGHT).fx == 0 && press(RIGHT).fx == 0 && ctrl == 0 && m.proposing);
    assert(press("\r").fx == FX_CTRL && ctrl == 2);
    press(LEFT), press(UP);
    assert(ctrl == 2 && !m.proposing); // moving away cancels
    const int here = at("CTRL");
    assert(press("\x1b[1;2C").fx == 0 && press("\x1b[15~").fx == 0); // Shift+arrow and F5 are swallowed whole
    assert(m.cur == here && !*m.edit && !m.proposing);
    at("raw LE command");
    assert(press("\r").fx == FX_LE && le_edges == 3); // Enter resends the same command
    at("re-init panel");
    assert(press("\r").act == ACT_INIT && press("\n").act == ACT_NONE && press("\n").act == ACT_INIT);

    // brightness and gain keys work whatever is selected, and ask for the settings to be saved
    const int on_gclk = at("GCLK");
    level = 32768, reg2 = 0x0A00;
    Out o = press("+");
    assert(o.fx == FX_FRAME && o.keep && level == 40960);
    assert(press("=").keep && level == 51200 && press("+").keep && level == 64000 && press("+").keep && level == 65535);
    assert(press("+").fx == 0 && level == 65535); // the top: no further
    assert(press("-").fx == FX_FRAME && level == 52428 && press("_").keep && level == 41943);
    level = 17;
    assert(press("-").keep && level == 16 && press("-").fx == 0 && level == 16); // the bottom: never dark
    o = press("g");
    assert(o.fx == FX_CONFIG && o.keep && reg2 == 0x0E00);
    assert(press("g").fx == FX_CONFIG && reg2 == 0x0A00 && m.cur == on_gclk && !press("r").keep);
    assert(!strcmp(item("level").name, "level") && !strcmp(item("current gain").name, "current gain"));

    // settings set by the sender, and settings that survive a restart
    assert(set_by_name("level", 20000) == FX_FRAME && level == 20000);
    assert(set_by_name("no such item", 1) == -1 && set_by_name("CTRL", 1) == -1 && set_by_name("re-init panel", 1) == -1);
    int saved[MAX_PERSIST];
    persist_get(saved);
    const int rate_was = rate_kbps, order_was = orient[4];
    level = 1, rate_kbps = 10, orient[4] = 5, ctrl = 1, addr = 9;
    persist_set(saved);
    assert(level == 20000 && rate_kbps == rate_was && orient[4] == order_was); // restored
    assert(ctrl == 1 && addr == 9); // the pins are never saved: they start floating and scanning
    ctrl = 0, addr = -1;

    // settings saved by the build before speed and boot cycle existed still load: its list is
    // this one without those two (same signature as that build's), and they keep their values
    assert(persist_signature(0) == 0x0B6D3FE2 && persist_signature() != persist_signature(0));
    int old[MAX_PERSIST], n_old = 0;
    for (const Item &it : ITEMS)
      if (persisted(it, 0)) old[n_old++] = *it.val;
    assert(n_old == 23);
    level = 1, rate_kbps = 10, reg3 = 7, speed = 33, boot_cycle = 0;
    persist_set(old, 0);
    assert(level == 20000 && rate_kbps == rate_was && reg3 == 0x0400 && speed == 33 && boot_cycle == 0);
    // ...and so do those of the build before the knob pages (signature as that build wrote it,
    // 25 values, the block the same size): its speed was whole generations a second
    assert(persist_signature(1) == 0x4ED7081F && persist_signature() != persist_signature(1) && MAX_PERSIST == 34);
    n_old = 0, speed = 60, boot_cycle = 1; // as that build would have saved them
    for (const Item &it : ITEMS)
      if (persisted(it, 1)) old[n_old++] = *it.val;
    assert(n_old == 25);
    level = 1, speed = 7;
    persist_set(old, 1);
    assert(level == 20000 && speed == 600 && boot_cycle == 1);
    persist_get(old), speed = 5, persist_set(old); // this build's own: tenths, as they are
    assert(speed == 600);

    // ---- the knob pages ----
    // every name is one of a kind and fits its column; every item says what it does; the old pot numbers still mean something
    for (int i = 0; i < N_ITEMS; i++) {
      const Item &it = ITEMS[i];
      assert(strlen(it.name) <= 16 && (!it.group || strlen(it.group) <= 8) && it.what && *it.what && &item(it.name) == &it && find(it.name) == &it);
      assert(!it.pages || it.kind == K_ACTION || it.val);
      assert(!it.per_kind || (it.pages == SPIRAL_KINDS && (char *)it.val >= (char *)&ca::KINDS[0] && (char *)it.val < (char *)&ca::KINDS[1]));
    }
    for (const char *old_job : OLD_JOBS) assert(job_named(old_job) >= 0);
    assert(job_named("heat") >= JOB_KNOBS && job_named("no such job") == -1 && !strcmp(job_name(JOB_OWN), "pattern's own"));
    for (int job = 0; job < n_jobs(); job++) assert(job_named(job_name(job)) == job); // no two jobs share a name

    // three sections of pages, round and round with Tab and Shift+Tab; the selection stays where both pages have it
    pattern = px::LIFE;
    m = State();
    assert(page_count() == 4 && page_at(1).which == PAGE_GENERAL && page_at(2).which == PAGE_GENERAL && page_at(2).part == 1 && page_at(3).which == PAGE_PATTERN);
    press(DOWN); // level: at the head of every section
    press("\t");
    assert(m.page == 1 && !strcmp(ITEMS[m.cur].name, "level"));
    press("\x1b[Z"), press("\x1b[Z");
    assert(m.page == 3 && !strcmp(ITEMS[m.cur].name, "level")); // back past PANEL to the pattern's page
    press("\t"), press("\t");
    assert(m.page == 1 && !strcmp(ITEMS[m.cur].name, "level"));
    press("\t");
    assert(m.page == 2 && !strcmp(ITEMS[m.cur].name, "preset")); // GENERAL's second page, the presets: no level there, so its first item
    press("\t");
    assert(m.page == 3 && !strcmp(ITEMS[m.cur].name, "preset")); // (the presets are at the foot of every pattern's page too)
    at("life sparks"), press("\x1b[Z");
    assert(m.page == 2 && !strcmp(ITEMS[m.cur].name, "preset")); // not on that page: the first item, then
    // GENERAL has one item more than a page holds. Its pages part where a group begins, not after the 34th item:
    // the presets and "save settings" on the second, and not "save settings" there alone
    const Page general = page_at(1), more = page_at(2);
    assert(general.parts == 2 && more.parts == 2 && general.n + more.n == PAGE_CELLS + 1 && general.n == 31 && more.n == 4);
    assert(!strcmp(ITEMS[general.list[general.n - 1]].name, "knobs to default") && !strcmp(ITEMS[more.list[0]].name, "preset") &&
           !strcmp(ITEMS[more.list[2]].name, "load preset") && !strcmp(ITEMS[more.list[3]].name, "save settings"));
    for (int k = 0, seen = 0; k < general.n; k++) { // "settled change" is the one that is new, beside "settled wait"
      seen += !strcmp(ITEMS[general.list[k]].name, "settled change") && !strcmp(ITEMS[general.list[k - 1]].name, "settled wait");
      assert(k < general.n - 1 || seen == 1);
    }
    // up and down go round a knob page too
    m.page = 1, m.cur = general.list[0];
    press(UP);
    assert(m.cur == general.list[general.n - 1] && !strcmp(ITEMS[m.cur].name, "knobs to default"));
    press(DOWN);
    assert(m.cur == general.list[0]);

    // every knob is on the GENERAL page or on a pattern's, each pattern's page has its own, and
    // the spirals' knobs exactly fill a page: their actions and presets are on a second
    for (int i = 0; i < N_ITEMS; i++) assert(!ITEMS[i].pages || ITEMS[i].pages & (GENERAL | ANY_PATTERN));
    for (pattern = 0; pattern < px::N_PATTERNS; pattern++) {
      const bool spirals = ca::kind_of(pattern) >= 0;
      const Page own = page_at(3);
      assert(page_count() == (spirals ? 5 : 4) && own.which == PAGE_PATTERN && own.n >= 6 && own.list[0] == 0 && own.parts == (spirals ? 2 : 1));
      int owned = 0, knobs = 0, acts = 0;
      for (int part = 0; part < own.parts; part++) {
        const Page here = page_at(3 + part);
        assert(here.which == PAGE_PATTERN && here.part == part);
        for (int k = 0; k < here.n; k++) {
          const Item &it = ITEMS[here.list[k]];
          assert(it.too || it.pages >> pattern & 1);
          owned += it.own, knobs += it.kind != K_ACTION && part == 0, acts += it.kind == K_ACTION;
        }
      }
      assert(owned <= 1 && (owned == 1) == (pattern >= px::PLASMA && pattern != px::USB_VIDEO && pattern != px::SAVED_IMAGE));
      assert(acts == 5); // start afresh, knobs to default, save preset, load preset, save settings: on every pattern's pages
      if (spirals) assert(own.n == PAGE_CELLS && knobs == PAGE_CELLS && page_at(4).n == 6 && !strcmp(ITEMS[page_at(4).list[0]].name, "start afresh"));
    }
    // the pattern changing under the cursor (Space, the pot, the reset button) puts the selection back on the page
    pattern = px::RPS, at("rps seeds");
    pattern = px::LIFE;
    assert(press(DOWN).fx == 0 && m.page == 3 && !strcmp(ITEMS[m.cur].name, "level"));
    Out next = press(" ");
    assert(next.next && next.fx == 0 && press("n").act == ACT_AFRESH);

    // speed: tenths of a generation a second, typed and shown with a point; < and > step it from anywhere
    at("speed"), speed = 600;
    assert(press("0.5\r").fx == 0 && speed == 5 && press("12\r").fx == 0 && speed == 120 && press("7.25\r").fx == 0 && speed == 72);
    press("2000\r"), assert(speed == 20000);   // two thousand a second
    press("99999.9\r"), assert(speed == 100000); // the top: ten thousand a second
    press("0\r"), assert(speed == 0);           // the bottom: stopped
    press("0.1\r"), assert(speed == 1);         // the slowest that still moves: one every ten seconds
    press("1..5\r"), assert(speed == 15);       // a second point is not taken
    speed = 600;
    assert(press(RIGHT).fx == 0 && speed == 1000 && press(LEFT).fx == 0 && speed == 500 && press(LEFT).fx == 0 && speed == 200);
    at("GCLK");
    press(">"), assert(speed == 500);
    for (int i = 0; i < 8; i++) press("<");
    assert(speed == 1); // 50, 20, 10, 5, 2, 1 tenths...
    press("<"), assert(speed == 0), press("<"), assert(speed == 0); // ...and then stopped, where it stays
    press(">"), assert(speed == 1);
    for (int i = 0; i < 30; i++) press(">");
    assert(speed == 100000 && !strcmp(ITEMS[m.cur].name, "GCLK"));
    speed = 600;
    char words[40], words2[160];
    assert(!text(item("speed"), 0, words, sizeof words) && !strcmp(words, "stopped"));
    assert(text(item("speed"), 100000, words, sizeof words) && !strcmp(words, "10000.0"));
    assert(text(item("speed"), 5, words, sizeof words) && !strcmp(words, "0.5"));
    assert(text(item("speed"), 10000, words, sizeof words) && !strcmp(words, "1000.0"));
    int parsed;
    assert(parse(item("speed"), "60", parsed) && parsed == 600 && parse(item("speed"), " 0.1 ", parsed) && parsed == 1);
    assert(parse(item("speed"), "Stopped", parsed) && parsed == 0 && parse(item("speed"), "0", parsed) && parsed == 0);
    assert(!parse(item("speed"), "fast", parsed) && !parse(item("speed"), "", parsed) && !parse(item("speed"), "6x", parsed));

    // a set of counts (which neighbour counts bring a cell alive) is typed and shown as its digits
    at("life born");
    assert(press("36\r").fx == FX_PAINT && ca::knobs.life_born == (1 << 3 | 1 << 6));
    assert(text(item("life born"), ca::knobs.life_born, words, sizeof words) && !strcmp(words, "36"));
    assert(press("9\r").fx == 0 && ca::knobs.life_born == (1 << 3 | 1 << 6)); // there is no ninth neighbour
    assert(parse(item("life born"), "none", parsed) && parsed == 0 && !text(item("life born"), 0, words, sizeof words) && !strcmp(words, "none"));
    assert(press("z").fx == FX_PAINT && ca::knobs.life_born == 1 << 3); // z: back to its default
    // words go in as well as numbers, in any case; a word for -1 and a word for 0
    assert(parse(item("life start"), "Glider Guns", parsed) && parsed == 3 && parse(item("life start"), "any", parsed) && parsed == -1);
    assert(parse(item("tint"), "random", parsed) && parsed == -1 && parse(item("restart after"), "never", parsed) && parsed == 0);
    assert(parse(item("looks allowed"), "0x18", parsed) && parsed == 0x18 && parse(item("looks allowed"), "ff", parsed) && parsed == 255);
    assert(parse(item("pot sets"), "Heat", parsed) && parsed == job_named("heat") && parse(item("tint drift"), "-12", parsed) && parsed == -12);
    for (const Item &it : ITEMS) // every value an item can show reads back as itself (its ends and its default)
      if (it.kind != K_ACTION)
        for (int v : {it.lo, hi_of(it), default_of(it, 0), default_of(it, 1)}) {
          text(it, v, words, sizeof words);
          assert(strlen(words) < 24 && parse(it, words, parsed) && parsed == v);
        }

    // the spirals' knobs have a value for each of the five patterns; the others have one
    pattern = px::SPIRALS;
    assert(set_by_text("white", "200") == FX_PAINT && ca::KINDS[0].hold_white == 200 && ca::KINDS[4].hold_white == -1);
    pattern = px::VIVID;
    assert(get(item("white")) == -1 && get(item("band width")) == 16 && get(item("white from")) == 150);
    assert(set_by_text("white@patchwork", "7") == FX_PAINT && ca::KINDS[1].hold_white == 7 && ca::KINDS[4].hold_white == -1);
    assert(set_by_text("white@life", "7") == -1 && set_by_text("white", "pale") == -1 && set_by_text("whiter", "7") == -1);
    assert(set_by_text("HEAT", "40") == FX_PAINT && ca::KINDS[4].heat == 40 && ca::KINDS[0].heat == 0);
    at("white");
    assert(press(LEFT).fx == FX_PAINT && ca::KINDS[4].hold_white == 255 && press(RIGHT).fx == FX_PAINT && ca::KINDS[4].hold_white == -1); // "wanders" is one end of the round
    at("band width"), press("z");
    assert(ca::KINDS[4].width == 16); // its own default, not plain spirals' 64
    pattern = px::PATCHWORK;
    assert(get(item("band width")) == -1 && default_of(item("maps"), 1) == 1 && default_of(item("maps"), 0) == 0);
    assert(set_by_text("gamma", "1.8") == FX_FRAME && px::knobs.gamma == 18 && set_by_text("level", "20000") == 0 && set_by_text("CTRL", "1") == -1);

    // kept by name: what is not at its default goes out as lines and comes back as it was, the
    // rest untouched; a line nobody knows is skipped
    pots[0].job = job_named("rule"), ca::knobs.life_stays = 1 << 2 | 1 << 3 | 1 << 6, ca::knobs.tint = 99, potk.speed_top = 2400;
    std::vector<std::string> lines;
    knob_lines([&](const char *line) { lines.push_back(line); });
    std::sort(lines.begin(), lines.end());
    assert((lines == std::vector<std::string>{"gamma=1.8", "heat@vivid spirals=40", "life stays=236", "pot sets=rule", "pot speed top=240.0", "tint=99",
                                              "white@patchwork=7", "white@spirals=200"}));
    assert(knobs_to_default() == (FX_PAINT | FX_FRAME) && ca::KINDS[0].hold_white == -1 && px::knobs.gamma == 22 && pots[0].job == JOB_OWN);
    lines.clear(), knob_lines([&](const char *line) { lines.push_back(line); });
    assert(lines.empty() && level == 20000); // (the PANEL page's are not knobs_to_default's to touch)
    for (std::string line : {"white@spirals=200", "heat@vivid spirals=40", "pot sets=rule", "life stays=236", "tint=99", "gamma=1.8"}) assert(knob_line(line.data()));
    assert(ca::KINDS[0].hold_white == 200 && ca::KINDS[4].heat == 40 && pots[0].job == job_named("rule") && ca::knobs.life_stays == 0x4C);
    assert(ca::knobs.tint == 99 && px::knobs.gamma == 18);
    for (std::string line : {"a knob of some other build=3", "level=5", "white@life=3", "tint", "tint=puce", "start afresh=1"}) assert(!knob_line(line.data()));
    assert(level == 20000 && ca::knobs.tint == 99);
    knobs_to_default();
    lines.clear(), knob_lines([&](const char *line) { lines.push_back(line); }, true); // all of them: one a knob, five for a spirals one
    int knobs = 0;
    for (const Item &it : ITEMS) knobs += it.pages && it.val && !it.unkept ? (it.per_kind ? ca::N_KINDS : 1) : 0;
    assert((int)lines.size() == knobs);
    preset_slot = 7, lines.clear(), knob_lines([&](const char *line) { lines.push_back(line); }); // which preset is picked is not kept
    assert(lines.empty() && !knob_line(std::string("preset=3").data()) && preset_slot == 7);
    preset_slot = 1;
    // the list for the computer: every item that holds a value, with what it does
    lines.clear(), list_lines([&](const char *line) { lines.push_back(line); });
    assert(lines.size() > 100 && lines[0].rfind("pattern=patchwork ", 0) == 0 && lines[1].rfind("level=20000 ", 0) == 0);
    for (const std::string &line : lines) {
      assert(line.size() < 180 && line.find('#') != std::string::npos && line.find('=') < line.find('#'));
      if (argc > 1) puts(line.c_str());
    }

    // ---- the pot ----
    // Its own job: the knob the pattern showing calls its own. It sets it when it moves, and at once when the pattern changes.
    Pot &pot = pots[0];
    auto move = [&](int reading, bool exact = false) { return pot_move(pot, reading, 0, exact); };
    pattern = px::SPIRALS, pot = Pot();
    assert(pot_item(JOB_OWN) == &item("heat") && pot_item(JOB_OWN, px::RPS) == &item("rps colours") && pot_item(JOB_OWN, px::RULES) == &item("rule"));
    assert(pot_item(JOB_OWN, px::BARS) == nullptr && pot_item(JOB_LEVEL) == &item("level") && pot_item(JOB_NOTHING) == nullptr);
    PotOut moved = move(-1);
    assert(!moved.changed && !moved.fx && pot.reading == -1); // no pot: nothing happens
    moved = move(POT_TOP);
    assert(moved.changed && moved.fx == FX_PAINT && ca::KINDS[0].heat == 96); // found, at the top: heat's 96, where the pot's travel ends (not the 255 it can be typed to)
    assert(!move(POT_TOP - potk.slack).changed && ca::KINDS[0].heat == 96);   // jitter is not a move
    moved = move(POT_TOP / 2);
    assert(moved.changed && ca::KINDS[0].heat == 48 && pot.reading == POT_TOP / 2);
    move(0), assert(ca::KINDS[0].heat == 0);
    pattern = px::RPS; // another pattern: its knob takes up where the pot stands, without the pot moving
    move(0), assert(ca::knobs.rps_colours == 3);
    move(POT_TOP), assert(ca::knobs.rps_colours == 32); // the usual travel: as far as it went before the knob went to 255
    potk.whole = 1;
    move(POT_TOP - 100), move(POT_TOP), assert(ca::knobs.rps_colours == ca::RPS_MOST && ca::RPS_MOST == 255);
    move(0), assert(ca::knobs.rps_colours == 3);
    potk.whole = 0;
    pattern = px::VIVID;
    move(POT_TOP), assert(ca::KINDS[4].heat == 96 && ca::KINDS[0].heat == 0); // each kind of spirals has its own heat
    pattern = px::BARS;
    assert(!move(100).changed); // a pattern with no knob of its own: the pot does nothing
    // The override: a value from the terminal stays until the pot is moved.
    pattern = px::SPIRALS;
    move(POT_TOP / 2), assert(ca::KINDS[0].heat == 48);
    assert(set_by_text("heat", "200") == FX_PAINT && ca::KINDS[0].heat == 200 && pot.asleep_at == POT_TOP / 2);
    for (int i = 0; i < 100; i++) assert(!move(POT_TOP / 2 + (i % 2 ? potk.slack : -potk.slack)).changed); // jitter does not take it back
    assert(ca::KINDS[0].heat == 200);
    pattern = px::RPS, ca::knobs.rps_colours = 5; // nor does the pattern changing: the pot is waiting
    assert(!move(POT_TOP / 2).changed && ca::knobs.rps_colours == 5);
    pattern = px::SPIRALS;
    assert(!move(POT_TOP / 2).changed && ca::KINDS[0].heat == 200);
    moved = move(POT_TOP / 2 + potk.slack + 1); // moved: it has the say again
    assert(moved.changed && pot.asleep_at == -1 && ca::KINDS[0].heat == 49);
    at("heat"), press(RIGHT); // the arrow keys override it as well
    assert(ca::KINDS[0].heat == 50 && pot.asleep_at >= 0 && !move(pot.reading).changed);
    assert(set_by_text("white", "9") == FX_PAINT && pot.asleep_at >= 0); // (setting some other knob is nothing to the pot)
    move(0), assert(ca::KINDS[0].heat == 0 && pot.asleep_at == -1);
    set_by_text("tint", "5"), assert(pot.asleep_at == -1);
    // Any knob can be the pot's: "pot sets". Where the pot stands counts at once. A knob that
    // can wander or be random never is by the pot: it always says a number.
    pattern = px::LIFE;
    assert(set_by_text("pot sets", "tint") == 0 && pot.job == job_named("tint"));
    move(0), assert(ca::knobs.tint == 0);
    move(POT_TOP), assert(ca::knobs.tint == 255);
    assert(set_by_text("pot sets", "white") == 0 && !move(POT_TOP).changed); // a spirals knob, and life showing: nothing
    pattern = px::SPIRALS_WHITE;
    assert(move(POT_TOP).changed && ca::KINDS[3].hold_white == 255);
    set_by_text("pot sets", "restart after"), move(POT_TOP), assert(ca::knobs.restart_after == 1000000); // (a million steps of travel: no overflow)
    set_by_text("pot sets", "plasma x"), pattern = px::PLASMA;
    move(0), assert(px::knobs.plasma_x == -16);
    move(POT_TOP), assert(px::knobs.plasma_x == 16);
    // Brightness: seven doublings, and never over its top. Speed: equal ratios between its two ends.
    set_by_text("pot sets", "brightness");
    int level_was = 0;
    for (int v = 0; v <= POT_TOP; v++) {
      const int l = pot_value(item("level"), JOB_LEVEL, v);
      assert(l >= level_was && l <= potk.level_top && (v || l == 256)), level_was = l;
    }
    assert(level_was > potk.level_top * 99 / 100 && potk.level_top == 32768);
    moved = move(0);
    assert(moved.fx == FX_FRAME && level == 256);
    set_by_text("pot sets", "speed");
    move(0), assert(speed == 10);
    move(POT_TOP), assert(speed == 600);
    move(POT_TOP / 2), assert(speed >= 75 && speed <= 79); // half way: the square root of the ends, 7.7 a second
    press("<"), assert(speed == 50 && pot.asleep_at >= 0); // and the speed keys override the pot
    // "pot override": a position from the terminal, in the pot's place. No jitter to steady: every percent counts.
    pattern = px::SPIRALS, pot = Pot(), ca::KINDS[0].heat = 0;
    for (int percent = 0; percent <= 100; percent++) {
      const PotOut o = move(percent * POT_TOP / 100, true);
      assert(ca::KINDS[0].heat == percent * POT_TOP / 100 * 97 / 4096 && (o.changed || percent == 0 || ca::KINDS[0].heat == (percent - 1) * POT_TOP / 100 * 97 / 4096));
    }
    set_by_text("pot sets", "nothing"), ca::KINDS[0].heat = 7;
    assert(!move(0).changed && ca::KINDS[0].heat == 7);

    // the two lines that say what the pot is up to: every job, every pattern, pot or none, awake or
    // standing down. Each fits the page, and names the knob.
    char pot_a[200], pot_b[200];
    for (int job = 0; job < n_jobs(); job++)
      for (pattern = 0; pattern < px::N_PATTERNS; pattern++)
        for (int state = 0; state < 8; state++) {
          pot = Pot(), pot.job = job;
          potk.whole = state >= 4, state &= 3; // (and again with "pot range" at whole: the ends are longer numbers)
          potk.stand_in = state == 3 ? 100 : -1;
          if (state) move(POT_TOP, state == 3);
          if (state == 2 && pot.sets) pot.asleep_at = pot.reading;
          pot_text(pot, "GP26", 3890, pot_a, sizeof pot_a, pot_b, sizeof pot_b);
          assert(strlen(pot_a) <= 78 && strlen(pot_b) <= 78 && strlen(pot_a) > 20 && strlen(pot_b) > 20);
          const Item *const it = pot_item(job);
          if (it && in_use(*it)) assert(strstr(pot_a, job == JOB_SPLIT ? "speed" : it->name) && (job == JOB_SPLIT || strstr(pot_b, it->what)));
          if (state == 0) assert(strstr(pot_a, "No pot found on GP26 (swing 3890)."));
          if (state == 2 && pot.sets) assert(strstr(pot_a, "The pot waits until it moves"));
          if (argc > 1 && (job == JOB_OWN || job == JOB_SPLIT || job == job_named("white")) && (pattern == px::SPIRALS || pattern == px::LIFE || pattern == px::BARS))
            printf("%s\n    %s\n", pot_a, pot_b);
          state |= potk.whole << 2;
        }
    potk.stand_in = -1, potk.whole = 0, pot = Pot(), pattern = px::SPIRALS, pot.job = JOB_OWN;
    move(1765), pot_text(pot, "GP26", 1850, pot_a, sizeof pot_a, pot_b, sizeof pot_b);
    assert(!strcmp(pot_a, "Pot GP26 43% (swing 1850): sets heat = 41 (0 to 96).") && !strcmp(pot_b, "heat: of 256 cells that could move on, this many hesitate"));
    pot.job = JOB_SPEED, move(1765), pot_text(pot, "GP26", 1850, pot_a, sizeof pot_a, pot_b, sizeof pot_b);
    assert(!strcmp(pot_a, "Pot GP26 43% (swing 1850): sets speed = 5.8 (1.0 to 60.0)."));
    pot.job = job_named("look"), move(1765), pot_text(pot, "GP26", 1850, pot_a, sizeof pot_a, pot_b, sizeof pot_b);
    assert(!strcmp(pot_a, "Pot GP26 43% (swing 1850): sets look = square mazes.")); // (words: no ends to give)
    knobs_to_default(), pot = Pot(), level = 20000, speed = 600, pattern = 0;

    static char page_text[4096];
    // ---- more range ----
    // "pot range". Usual: the handy part of a knob, which for the knobs that were widened is the
    // range they had. Whole: all of it; a range that runs to thousands or millions in equal
    // ratios, with the foot of the travel at its lowest value.
    {
      const Item &sparks = item("life sparks"), &after = item("change after"), &never = item("restart after"), &drift = item("tint drift");
      const Item &across = item("plasma x"), &colours = item("colours"), &gap = item("rps seed gap"), &eaten = item("rps eaten by");
      const auto ends = [](const Item &it, int lo, int hi) {
        int from, to;
        return pot_ends(it, from, to), from == lo && to == hi;
      };
      assert(ends(sparks, 0, 100) && ends(across, -16, 16) && ends(gap, 0, 600) && ends(never, 0, 1000000));
      assert(ends(colours, 2, 32) && ends(eaten, 1, 15)); // never onto "wanders", nor into the nothing between it and the first number
      assert(pot_value(across, JOB_KNOBS, 0) == -16 && pot_value(across, JOB_KNOBS, POT_TOP) == 16 && pot_value(across, JOB_KNOBS, POT_TOP / 2) == 0);
      assert(pot_value(after, JOB_KNOBS, POT_TOP) == 100000 && pot_value(never, JOB_KNOBS, POT_TOP) == 1000000 && pot_value(never, JOB_KNOBS, POT_TOP / 2) == 499877);
      potk.whole = 1;
      assert(ends(sparks, 0, 5000) && ends(across, -127, 127) && ends(gap, 0, 36000) && ends(never, 0, 100000000) && ends(colours, 2, 255) && ends(eaten, 1, 254));
      assert(pot_value(across, JOB_KNOBS, 0) == -127 && pot_value(across, JOB_KNOBS, POT_TOP) == 127);
      assert(pot_value(drift, JOB_KNOBS, 0) == -10000 && pot_value(drift, JOB_KNOBS, POT_TOP) == 10000 && abs(pot_value(drift, JOB_KNOBS, POT_TOP / 2)) < 5); // below nothing: end to end
      assert(pot_value(never, JOB_KNOBS, 0) == 0 && pot_value(never, JOB_KNOBS, 81) == 0 && pot_value(never, JOB_KNOBS, 82) == 1); // the foot: "never"
      const int middle = pot_value(never, JOB_KNOBS, (POT_TOP + 81) / 2);
      assert(middle > 9000 && middle < 11000 && pot_value(never, JOB_KNOBS, POT_TOP) == 100000000); // half way up: ten thousand, half the noughts
      assert(pot_value(after, JOB_KNOBS, 0) == 1 && pot_value(after, JOB_KNOBS, POT_TOP) == 10000000);
      for (int whole = 0; whole < 2; whole++) // every knob a pot may have: from one end of its travel to the other, never back, never out
        for (const Item &it : ITEMS) {
          if (!potable(it)) continue;
          potk.whole = whole;
          int from, to;
          pot_ends(it, from, to);
          assert(from >= it.lo && to <= hi_of(it) && from < to && (!it.least || from >= it.least));
          int last = pot_value(it, JOB_KNOBS, 0);
          assert(last == from);
          for (int reading = 1; reading <= POT_TOP; reading++) {
            const int v = pot_value(it, JOB_KNOBS, reading);
            assert(v >= last && v <= to);
            last = v;
          }
          assert(last == to);
        }
      potk.whole = 0;
      // and the pot itself, on a knob whose range is far wider than its travel
      pattern = px::LIFE, pot = Pot(), pot.job = job_named("life sparks");
      move(POT_TOP), assert(ca::knobs.life_sparks == 100);
      set_by_text("pot range", "whole"), assert(potk.whole == 1 && ca::knobs.life_sparks == 100); // (nothing moves until the pot does)
      move(POT_TOP - 100), move(POT_TOP), assert(ca::knobs.life_sparks == 5000);
      pot_text(pot, "GP26", 1850, pot_a, sizeof pot_a, pot_b, sizeof pot_b);
      assert(!strcmp(pot_a, "Pot GP26 100% (swing 1850): sets life sparks = 5000 (0 to 5000)."));
      assert(set_by_text("life sparks", "12") == FX_PAINT && pot.asleep_at >= 0 && set_by_text("life sparks", "70000") == FX_PAINT && ca::knobs.life_sparks == 5000); // typed past the end: the end
      knobs_to_default(), pot = Pot(), assert(potk.whole == 0);
    }
    // a knob whose low end is a word and whose numbers begin further up: there is nothing in between
    pattern = px::SPIRALS, m = State(), at("colours");
    assert(ca::KINDS[0].colours == -1 && item("colours").least == 2);
    press(RIGHT), assert(ca::KINDS[0].colours == 2);
    press(LEFT), assert(ca::KINDS[0].colours == -1);
    press(LEFT), assert(ca::KINDS[0].colours == 255); // round: past "wanders" is the top
    press(RIGHT), assert(ca::KINDS[0].colours == -1);
    press("1\r"), assert(ca::KINDS[0].colours == 2);   // typed into the gap: the least there is
    press("300\r"), assert(ca::KINDS[0].colours == 255 && ca::KINDS[1].colours == -1);
    describe(item("colours"), page_text, sizeof page_text), assert(strstr(page_text, "[2..255, default wanders]"));
    press("z"), assert(ca::KINDS[0].colours == -1);
    at("reach"), press(RIGHT), assert(ca::KINDS[0].reach == 1), press(LEFT), assert(ca::KINDS[0].reach == -1);
    at("neighbours"), press(RIGHT), assert(ca::KINDS[0].neighbours == 0 && !text(item("neighbours"), 0, words, sizeof words) && !strcmp(words, "four"));
    press(RIGHT), assert(ca::KINDS[0].neighbours == 1), press(RIGHT), assert(ca::KINDS[0].neighbours == -1);
    assert(set_by_text("neighbours", "eight") == FX_PAINT && ca::KINDS[0].neighbours == 1 && set_by_text("neighbours", "wanders") == FX_PAINT);
    pattern = px::RPS, at("rps eaten by"), press(RIGHT), assert(ca::knobs.rps_reach == 1), press(LEFT), assert(ca::knobs.rps_reach == -1);
    at("rps seed gap"), assert(press(RIGHT).fx == FX_PAINT && ca::knobs.rps_seed_every == 1 && press("7.5\r").fx == FX_PAINT && ca::knobs.rps_seed_every == 75);
    describe(item("rps seed gap"), page_text, sizeof page_text), assert(strstr(page_text, "[0.1..3600.0 s, default none]"));
    assert(text(item("rps seed gap"), 75, words, sizeof words) && !strcmp(words, "7.5") && !text(item("rps seed gap"), 0, words, sizeof words) && !strcmp(words, "none"));
    press("z"), assert(ca::knobs.rps_seed_every == 0);
    // numbers below nothing can be typed: while one is being typed, - turns it over. Anywhere else - is still the brightness key
    pattern = px::PLASMA, at("plasma x"), level = 20000;
    assert(press("12-\r").fx == FX_PAINT && px::knobs.plasma_x == -12 && level == 20000);
    press("9-"), assert(!strcmp(m.edit, "-9")), press("-"), assert(!strcmp(m.edit, "9")), press("-\x7f"), assert(!strcmp(m.edit, "-"));
    press("\r"), assert(px::knobs.plasma_x == -12 && !*m.edit); // (a bare minus is not a number: nothing is set)
    press("200-\r"), assert(px::knobs.plasma_x == -127), press("200\r"), assert(px::knobs.plasma_x == 127);
    assert(press("-").keep && level == 16000 && px::knobs.plasma_x == 127); // nothing being typed: brightness
    at("plasma ms/step"), press("5-"), assert(level == 12800 && !*m.edit);  // a knob that cannot go below nothing: brightness, as ever
    render(m, "", "", "", "note", page_text, sizeof page_text), assert(strstr(page_text, "note"));
    at("plasma x"), press("5"), render(m, "", "", "", "note", page_text, sizeof page_text), assert(strstr(page_text, "- makes it negative."));
    press("\x1b"), press("z"), level = 20000;
    pattern = px::LIFE, at("tint drift"), press("2500-\r"), assert(ca::knobs.tint_drift == -2500), press("z");
    at("restart after"), press("100000000\r"), assert(ca::knobs.restart_after == 100000000); // nine digits fit
    press("12345678901234\r"), assert(ca::knobs.restart_after == 100000000 && !*m.edit);       // and more than fit do no harm
    press("z"), assert(ca::knobs.restart_after == 12000);

    // "speed + next": the slide show's two times may be either way round, and as long as a day
    {
      const auto shows = [](int slowest, int quickest, uint32_t ms) { // changes of pattern with the pot parked at the top for that long
        potk.show_slowest_s = slowest, potk.show_quickest_s = quickest;
        SpeedAndPattern split;
        bool change;
        int n = 0;
        for (uint32_t t = 0; t <= ms; t += 500) split.at(POT_TOP, t, change), n += change;
        return n;
      };
      assert(shows(30, 2, 60000) == 30 && shows(2, 30, 60000) == 2 && shows(86400, 86400, 86400000) == 1 && shows(86400, 86400, 86399000) == 0);
      potk.show_slowest_s = 30, potk.show_quickest_s = 2;
    }

    // ---- presets: a picture as a few lines of text ----
    {
      knobs_to_default(), pattern = px::RPS, speed = 25, level = 20000, preset_slot = 4, pot = Pot();
      ca::knobs.rps_colours = 7, ca::knobs.rps_seed_every = 50, ca::KINDS[1].hold_white = 9, px::knobs.plasma_x = -40; // the picture's...
      px::knobs.gamma = 30, potk.slack = 99, pots[0].job = job_named("rule"), animate_min_kbps = 1000;                 // ...and not the picture's
      std::vector<std::string> kept;
      preset_lines([&](const char *line) { kept.push_back(line); });
      assert((kept == std::vector<std::string>{"pattern=RPS turf war", "speed=2.5", "rps colours=7", "rps seed gap=5.0", "white@patchwork=9", "plasma x=-40"}));
      for (const Item &it : ITEMS) assert(!in_preset(it) || (it.pages && it.val && it.kind != K_ACTION && it.kind != K_JOB && !it.no_pot)); // nothing of the PANEL page, no action, nothing of the pots'
      assert(!in_preset(item("level")) && !in_preset(item("current gain")) && !in_preset(item("gamma")) && !in_preset(item("pot sets")) && !in_preset(item("preset")));
      assert(in_preset(item("heat")) && in_preset(item("restart after")) && in_preset(item("tint")) && in_preset(item("fire cooling")));
      // everything is changed, and the preset is loaded: the picture is back, the rest is as it was left
      pattern = px::LIFE, speed = 600, level = 123, px::knobs.gamma = 18, potk.slack = 7, pots[0].job = JOB_SPEED, animate_min_kbps = 20, preset_slot = 2;
      ca::knobs.rps_colours = 3, ca::knobs.rps_seed_every = 0, ca::KINDS[1].hold_white = -1, px::knobs.plasma_x = 3, ca::knobs.life_sparks = 5, ca::KINDS[4].heat = 77;
      int effects = preset_begin();
      assert(ca::knobs.life_sparks == 0 && ca::KINDS[4].heat == 0); // (what the preset does not mention is at its default)
      for (std::string line : kept) {
        const int fx = preset_line(line.data());
        assert(fx >= 0);
        effects |= fx;
      }
      assert(pattern == px::RPS && speed == 25 && ca::knobs.rps_colours == 7 && ca::knobs.rps_seed_every == 50 && ca::KINDS[1].hold_white == 9 && px::knobs.plasma_x == -40);
      assert(effects & FX_FRAME && effects & FX_PAINT);
      assert(level == 123 && reg2 == 0x0A00 && px::knobs.gamma == 18 && potk.slack == 7 && pots[0].job == JOB_SPEED && animate_min_kbps == 20 && preset_slot == 2);
      // a line for anything that is not the picture's is refused, whoever wrote the file: brightness and gain above all
      const int gclk_was = gclk_khz;
      for (std::string line : {"level=65535", "current gain=high", "reg2 raw=0x0E00", "gamma=1.0", "pot sets=heat", "pot slack=1", "pot level top=65535", "pot range=whole",
                               "preset=3", "GCLK=100", "animate from=10", "CTRL=high", "nonsense", "speed=fast", "white@life=3", "start afresh=1"})
        assert(preset_line(line.data()) == -1);
      assert(level == 123 && reg2 == 0x0A00 && px::knobs.gamma == 18 && pots[0].job == JOB_SPEED && potk.whole == 0 && gclk_khz == gclk_was);
      level = 20000;
      // the pots stand down for a preset: it sets a pattern and a speed, which a pot would set straight back
      knobs_to_default(), pattern = px::SPIRALS, pot = Pot(), pot.job = JOB_OWN;
      move(POT_TOP), assert(ca::KINDS[0].heat == 96);
      preset_begin(), assert(ca::KINDS[0].heat == 0 && pot.asleep_at == POT_TOP);
      for (std::string line : kept) preset_line(line.data());
      assert(!move(POT_TOP).changed && !move(POT_TOP - 30).changed && ca::knobs.rps_colours == 7); // another pattern, another knob: and the pot still waits
      assert(move(POT_TOP / 2).changed && ca::knobs.rps_colours == 17);                             // until it is moved
      // what the "preset" item shows: a number; and for the one picked, what main.cpp has found it to hold
      const Item &slot = item("preset");
      assert(slot.kind == K_SLOT && !potable(slot) && !in_preset(slot) && goes_round(slot) && preset_top == 1 && hi_of(slot) == 1);
      assert(!text(slot, 3, words, sizeof words) && !strcmp(words, "3"));
      preset_label(3, px::BRAIN);
      assert(!text(slot, 3, words, sizeof words) && !strcmp(words, "3 Brian's Brain") && !text(slot, 4, words, sizeof words) && !strcmp(words, "4"));
      preset_label(4, -1), assert(!text(slot, 4, words, sizeof words) && !strcmp(words, "4 empty") && !text(slot, 3, words, sizeof words) && !strcmp(words, "3"));
      preset_label(12345, px::SEA), assert(!text(slot, 12345, words, sizeof words) && !strcmp(words, "12345 fish & sharks")); // (no nine of them now: the number can be long)
      assert(parse(slot, "3", parsed) && parsed == 3 && parse(slot, "3 Brian's Brain", parsed) && parsed == 3 && parse(slot, "12 life", parsed) && parsed == 12);
      assert(!parse(slot, "life", parsed) && !parse(slot, "", parsed) && !parse(slot, "-3", parsed));
      // the numbers go as far as the free one at the end, wherever main.cpp says that is, and round
      preset_slot = 1, at("preset");
      assert(press(LEFT).fx == 0 && preset_slot == 1 && press(RIGHT).fx == 0 && preset_slot == 1 && press("3\r").fx == 0 && preset_slot == 1); // none kept yet: 1 is all there is
      preset_top = 9;
      assert(press(LEFT).fx == 0 && preset_slot == 9 && press(RIGHT).fx == 0 && preset_slot == 1 && press("3\r").fx == 0 && preset_slot == 3);
      preset_top = 240, assert(hi_of(slot) == 240 && press("238\r").fx == 0 && preset_slot == 238 && press(RIGHT).fx == 0 && press(RIGHT).fx == 0 && preset_slot == 240);
      assert(press(RIGHT).fx == 0 && preset_slot == 1 && press("5000\r").fx == 0 && preset_slot == 240); // (past the end: the end)
      describe(slot, words2, sizeof words2), assert(!strcmp(words2, "the one the two below save to and load (the last: a new one): 240"));
      at("save preset"), assert(press("\r").act == ACT_PRESET_SAVE), at("load preset"), assert(press("\r").act == ACT_PRESET_LOAD);
      preset_top = 1, preset_slot = 1, preset_named = 0;
      knobs_to_default(), pot = Pot(), level = 20000, speed = 600, pattern = 0;
    }

    // every page fits an 80 x 24 terminal in every state: each item selected on each page it is on,
    // for every pattern's page; and the line that says what the selected item does is whole
    static char page[4096];
    for (int showing = 0; showing < px::N_PATTERNS; showing++)
      for (int number = showing ? 3 : 0; number < (pattern = showing, page_count()); number++) { // (the first three pages do not change with the pattern)
        pattern = showing;
        const Page here = page_at(number);
        for (int k = 0; k < here.n; k++) {
          const int i = here.list[k];
          m = State(), m.page = number, m.cur = i;
          if (ITEMS[i].confirm) press(RIGHT);
          char about[200];
          describe(ITEMS[i], about, sizeof about);
          assert(strlen(about) <= 78 && strstr(about, ITEMS[i].what) == about);
          const size_t n = render(m, std::string(78, 's').c_str(), std::string(78, 't').c_str(), "problem", "note", page, sizeof page);
          assert(n < sizeof page - 1 && m.cur == i && m.page == number);
          int lines = 1, col = 0;
          const bool print = argc > 1 && (k == 0 || (k == 5 && number == 2));
          for (size_t c = 0; c < n; c++) {
            if (page[c] == 0x1b) { // skip a colour or cursor code
              while (!isalpha((unsigned char)page[++c])) {}
            } else if (page[c] == '\n') {
              lines++, col = 0;
            } else if (page[c] != '\r') {
              assert((unsigned char)page[c] < 0x80 && ++col <= 79);
              if (print) putchar(page[c]);
            }
            if (print && page[c] == '\n') putchar('\n');
          }
          assert(lines == 24);
          if (print) puts("\n");
        }
      }
    pattern = 0;
  }

  { // pixels: framebuffer -> chip outputs -> bitstream -> shift registers -> back to a picture
    using namespace px;
    std::vector<uint8_t> fb(BYTES), back(BYTES), st(FRAME_SYMBOLS);
    uint32_t r = 1;
    for (auto &b : fb) r = r * 1664525 + 1013904223, b = r >> 24;
    uint16_t lut[256];
    for (int v = 0; v < 256; v++) lut[v] = v * 257; // identity, so every byte survives the trip
    static Symbols symbols;
    make_symbols(symbols, lut);
    encode(st.data(), fb.data(), Orient{}, symbols);
    int latches = 0;
    for (size_t i = 0; i < st.size(); i++) {
      if (!(st[i] & LAT)) continue;
      const int row = latches / CHANNELS, ch = CHANNELS - 1 - latches % CHANNELS;
      for (int lane = 0; lane < LANES; lane++)
        for (int chip = 0; chip < CHIPS; chip++)
          for (int col = 0; col < 3; col++) {
            const size_t first = i - 48 * chip - 47 + 16 * col;
            uint16_t v = 0;
            for (int b = 0; b < 16; b++) v = v << 1 | ((st[first + b] >> lane) & 1);
            // the default orders, spelled out: DATA lines top to bottom, chips and outputs left to right, R G B
            back[((lane * ROWS + row) * W + chip * CHANNELS + ch) * 3 + col] = v >> 8;
          }
      latches++;
    }
    assert(back == fb);

    // the fast encoder must match the reference one bit for bit, in the orders the panel
    // uses and in every mirrored and colour-swapped one
    for (const Orient &o : {Orient{}, Orient{0, 1, 1, 1, 0}, Orient{1, 0, 0, 1, 3}, Orient{1, 1, 1, 1, 5}}) {
      std::vector<uint8_t> fast(FRAME_SYMBOLS), reference(FRAME_SYMBOLS);
      encode(fast.data(), fb.data(), o, symbols);
      encode_frame(reference.data(), [&](int lane, int row, int chip, int ch, int col) -> uint16_t {
        return lut[fb[index(o, lane, row, chip, ch, col)]];
      });
      assert(fast == reference);
    }

    // patching: after some rows of a video frame change, converting only those picture rows
    // and re-encoding only their scan rows gives exactly what redoing everything gives
    for (const Orient &o : {Orient{}, Orient{0, 1, 1, 1, 0}}) {
      std::vector<uint8_t> y0(YUV_BYTES), y1, p0(BYTES), p1(BYTES), full(FRAME_SYMBOLS), patched(FRAME_SYMBOLS);
      for (auto &b : y0) r = r * 1664525 + 1013904223, b = r >> 24;
      y1 = y0;
      uint8_t rows[H] = {};
      uint32_t scan = 0;
      for (int changed : {0, 7, 133, 134, 135, 150, 202, 203, 270}) { // Y, U and V rows, the first and last of each
        for (int k = 0; k < row_bytes(changed); k++) y1[row_offset(changed) + k] ^= 0x5A;
        mark_row(changed, o, rows, scan);
      }
      yuv_to_rgb(y0.data(), p0.data());
      encode(patched.data(), p0.data(), o, symbols); // the frame before, done in full
      yuv_to_rgb(y1.data(), p1.data());
      encode(full.data(), p1.data(), o, symbols); // the new frame, done in full
      yuv_to_rgb(y1.data(), p0.data(), rows); // the new frame, patched onto the old
      encode(patched.data(), p0.data(), o, symbols, scan);
      assert(p0 == p1 && patched == full && scan != 0 && (scan & 0x7FFFFFF) != 0x7FFFFFF);
    }

    // video rows tile a frame exactly, in order
    int end = 0;
    for (int r = 0; r < VIDEO_ROWS; r++) assert(row_offset(r) == end), end += row_bytes(r);
    assert(end == YUV_BYTES && VIDEO_ROWS == 271);

    for (int flips = 0; flips < 16; flips++) // every order setting uses each framebuffer byte exactly once
      for (int c = 0; c < 6; c++) {
        const Orient o{flips & 1, flips >> 1 & 1, flips >> 2 & 1, flips >> 3 & 1, c};
        std::vector<bool> used(BYTES);
        for (int lane = 0; lane < LANES; lane++)
          for (int row = 0; row < ROWS; row++)
            for (int chip = 0; chip < CHIPS; chip++)
              for (int ch = 0; ch < CHANNELS; ch++)
                for (int col = 0; col < 3; col++) {
                  const int k = index(o, lane, row, chip, ch, col);
                  assert(k >= 0 && k < BYTES && !used[k]);
                  used[k] = true;
                }
      }
    assert(index(Orient{1, 1, 1, 1, 0}, 0, 0, 0, 0, 0) == ((H - 1) * W + W - 1) * 3); // all mirrored: far corner first

    std::vector<uint8_t> guarded(BYTES + 64, 0xA5); // patterns must stay inside the framebuffer
    uint8_t *f = guarded.data() + 32;
    for (int p = 0; p < N_PATTERNS; p++)
      for (uint32_t ms : {0u, 700u, 1400u, 123456u}) {
        draw(p, ms, f);
        for (int k = 0; k < 32; k++) assert(guarded[k] == 0xA5 && guarded[BYTES + 32 + k] == 0xA5);
        if (argc > 1 && p >= ORIENTATION && p <= SWEEP) {
          const std::string name = std::string(argv[1]) + "/pattern" + std::to_string(p) + "_" + std::to_string(ms) + ".ppm";
          FILE *out = fopen(name.c_str(), "wb");
          assert(out);
          fprintf(out, "P6 %d %d 255\n", W, H);
          fwrite(f, 1, BYTES, out);
          fclose(out);
        }
      }
    draw(ORIENTATION, 0, f);
    auto is = [&](int x, int y, int red, int green, int blue) {
      const uint8_t *q = f + (y * W + x) * 3;
      return q[0] == red && q[1] == green && q[2] == blue;
    };
    assert(is(5, 5, 255, 0, 0) && is(W - 6, 5, 0, 255, 0) && is(5, H - 6, 0, 0, 255) && is(W - 6, H - 6, 255, 255, 255));
    assert(is(80, 80 * (H - 1) / (W - 1), 255, 255, 255) && is(80, 20, 0, 0, 0)); // on and off the diagonal
    assert(N_PATTERNS == 25 && VIVID == 18 && FOREST == 19 && GENERATIONS == 24); // (new ones go on the end: a saved pattern is its number)

    // the clock plasma, rainbow, fire and sweep run on follows the speed: 60.0 is real time
    Clock real, slow, fast, stopped;
    uint32_t real_ms = 5000;
    assert(real.at(real_ms, 600) == 0 && slow.at(real_ms, 1) == 0 && fast.at(real_ms, 10000) == 0); // it starts when first asked
    for (int frame = 0; frame < 600; frame++) real_ms += 41, real.at(real_ms, 600), slow.at(real_ms, 1), fast.at(real_ms, 10000);
    assert(real.ms == 600 * 41 && slow.ms == 41 && fast.at(real_ms, 10000) == 600u * 41 * 10000 / 600); // 1, 1/600 and 16.7 times
    stopped.at(1000, 600);
    assert(stopped.at(3600000, 600) == 1000); // an hour away at another pattern: it carries on, it does not leap
    // the knobs of those four reach the picture, and none of their ends breaks it
    knobs.rainbow_x = 0, knobs.rainbow_y = 0, draw(RAINBOW, 0, f);
    assert(is(0, 0, 255, 0, 0) && is(W - 1, H - 1, 255, 0, 0)); // no change across or down: one colour
    knobs.sweep_x_ms = 1, draw(SWEEP, 77, f);
    assert(is(77, 100, 255, 255, 255) && !is(78, 100, 255, 255, 255));
    knobs = Knobs();
    for (const menu::Item &it : menu::ITEMS)
      if (it.pages && it.val && (it.pages & (menu::on(PLASMA) | menu::on(RAINBOW) | menu::on(FIRE) | menu::on(SWEEP))) && !(it.pages & menu::GENERAL))
        for (int v : {it.lo, it.hi}) {
          *it.val = v;
          for (int p = PLASMA; p <= SWEEP; p++)
            for (uint32_t ms : {0u, 5u, 700u, 705u, 90000u, 123456u, 0u}) draw(p, ms, f);
          for (int k = 0; k < 32; k++) assert(guarded[k] == 0xA5 && guarded[BYTES + 32 + k] == 0xA5);
          *it.val = menu::default_of(it, 0);
        }
    // gamma: 2.2 as it was, and a knob now. Whatever it is, black is off and white is the level
    uint16_t curve[256], straight[256];
    gamma_lut(curve, 4096);
    assert(curve[0] == 0 && curve[255] == 4096 && curve[128] == (uint16_t)(powf(128 / 255.0f, 2.2f) * 4096 + 0.5f));
    knobs.gamma = 10, gamma_lut(straight, 4096), knobs.gamma = 22;
    assert(straight[0] == 0 && straight[255] == 4096 && straight[51] == 819 && straight[128] > curve[128]);

    // the start-up cycle visits every stop in turn, and skips the stored picture while there is none
    const int stops = sizeof SHOW;
    for (int n = 0; n < 3 * stops; n++) assert(animated(show(n, false)) && show(n, true) == SHOW[n % stops]);
    assert(show(stops - 1, true) == SAVED_IMAGE && show(stops - 1, false) == LIFE && show(stops, true) == LIFE);

    // video frames arrive as full-range YUV 4:2:0: solid colours must come back as themselves
    assert(YUV_BYTES == 32480);
    std::vector<uint8_t> yuv(YUV_BYTES), rgb(BYTES);
    auto solid = [&](int y, int u, int v, int red, int green, int blue) {
      std::fill(yuv.begin(), yuv.begin() + W * H, y);
      std::fill(yuv.begin() + W * H, yuv.begin() + W * H + CW * CH, u);
      std::fill(yuv.begin() + W * H + CW * CH, yuv.end(), v);
      yuv_to_rgb(yuv.data(), rgb.data());
      for (int corner : {0, BYTES - 3}) {
        const uint8_t *q = rgb.data() + corner;
        if (abs(q[0] - red) > 3 || abs(q[1] - green) > 3 || abs(q[2] - blue) > 3) return false;
      }
      return true;
    };
    assert(solid(255, 128, 128, 255, 255, 255) && solid(0, 128, 128, 0, 0, 0) && solid(128, 128, 128, 128, 128, 128));
    assert(solid(76, 85, 255, 255, 0, 0) && solid(150, 44, 21, 0, 255, 0) && solid(29, 255, 107, 0, 0, 255));
  }

  { // automata
    using namespace ca;
    using px::LIFE;
    auto clear = [] { memset(cell, 0, N); };
    auto live = [] {
      int n = 0;
      for (int i = 0; i < N; i++) n += cell[i] != 0;
      return n;
    };
    auto on = [](int x, int y) { return cell[y % H * W + x % W] != 0; };

    // Life: a blinker flips; a glider moves one cell diagonally in 4 generations, across the join
    clear(), stamp("OOO", 10, 10);
    assert(step(LIFE) == 3 && on(11, 9) && on(11, 10) && on(11, 11));
    clear(), stamp(SHAPES[3], W - 2, H - 2);
    for (int i = 0; i < 4; i++) assert(step(LIFE) == 5);
    assert(on(W, H - 1) && on(W + 1, H) && on(W - 1, H + 1) && on(W, H + 1) && on(W + 1, H + 1));
    // the gun as typed in: 36 cells, and one more 5-cell glider every 30 generations
    clear(), stamp(GUN, 20, 20);
    assert(live() == 36);
    for (int g = 1; g <= 120; g++) {
      const int n = step(LIFE);
      assert(g % 30 || n == 36 + 5 * g / 30);
    }
    // every way of turning a shape keeps all its cells
    for (int turn = 0; turn < 8; turn++) {
      clear(), stamp(GUN, 80, 60, turn);
      assert(live() == 36);
    }

    // settled: a count that stops changing restarts 10 s after it stopped, not before...
    const uint32_t SETTLED_MS = settled_ms();
    assert(SETTLED_MS == 10000);
    Settled s{};
    uint32_t t = 1000;
    for (; t < 1000 + SETTLED_MS; t += 50) assert(!s.at(7, t)); // still from the very start
    assert(s.at(7, t));
    s = {};
    for (t = 0; t < 5000; t += 50) assert(!s.at(t, t)); // busy for 5 s, then still
    for (; t < 5000 + SETTLED_MS; t += 50) assert(!s.at(7, t));
    assert(s.at(7, t));
    s = {};
    for (t = 0; t < 5000 + SETTLED_MS; t += 50) assert(!s.at(t < 5000 ? t : t / 50 % 2, t)); // ...nor while it blinks
    assert(s.at(t / 50 % 2, t));
    s = {};
    for (t = 0; t < 60000; t += 50) assert(!s.at(t / 50 % 7, t)); // a period of 7 is not seen (the restart after knob's job)
    s = {}, knobs.settled_s = 2; // the wait is a knob: two seconds (though never before 120 generations are in), or never
    for (t = 0; !s.at(7, t); t += 50) assert(t < 10000);
    assert(t == 119 * 50);
    s = {}, knobs.settled_s = 0;
    for (t = 0; t < 100000; t += 50) assert(!s.at(7, t));
    knobs.settled_s = 10;

    // ---- settled, the second way: is anything new happening? (NothingNew) ----
    {
      assert(WATCHED == N / 4 && sizeof(NothingNew) < 6500 && knobs.settled_change == 2);
      // what it looks at: what the eye would call a change. Not a cell's age, a tree's, or a fish's clock
      assert(!looks(LIFE, 0) && looks(LIFE, 1) == looks(LIFE, 255) && looks(px::RPS, 3) != looks(px::RPS, 4) && looks(px::GENERATIONS, 1) != looks(px::GENERATIONS, 2));
      assert(looks(px::FOREST, 1) == looks(px::FOREST, TREE_OLD) && looks(px::FOREST, 1) != looks(px::FOREST, BURNING) && looks(px::FOREST, BURNING) == looks(px::FOREST, BURNING - 5) && !looks(px::FOREST, 0));
      assert(looks(px::SEA, 1) == looks(px::SEA, 100) && looks(px::SEA, SHARK) == looks(px::SEA, SHARK + 60) && looks(px::SEA, 1) != looks(px::SEA, SHARK) && !looks(px::SEA, 0));
      // which patterns it is asked of: not the ones that build slowly by nature, the one that scrolls, the one whose every cell turns
      for (const int p : {(int)LIFE, (int)px::RPS, (int)px::SPIRALS, (int)px::BRAIN, (int)px::FOREST, (int)px::SEA, (int)px::GENERATIONS}) assert(watched(p));
      for (const int p : {(int)px::ANTS, (int)px::RULES, (int)px::SAND, (int)px::CRYSTAL, (int)px::PHASES, (int)px::PLASMA, (int)px::CHIP_TEST}) assert(!watched(p));
      // ...nor of a pattern whose sparks are on: they are there to keep a quiet picture going
      knobs.life_sparks = 1, knobs.brain_sparks = 1, knobs.gen_sparks = 1;
      assert(!watched(LIFE) && !watched(px::BRAIN) && !watched(px::GENERATIONS) && watched(px::RPS));
      knobs.life_sparks = knobs.brain_sparks = knobs.gen_sparks = 0;

      static NothingNew w; // (static: it is 6 KB)
      uint32_t at = 0, gen = 0;
      const auto pass = [&](uint32_t ms, uint32_t tick, auto change) { // that long, a generation every tick; true if it was called settled on the way
        bool said = false;
        for (const uint32_t end = at + ms; at < end; at += tick, gen++) change(), said |= w.at(px::GENERATIONS, at, gen);
        return said;
      };
      const auto nothing = [] {};
      // a picture that stands still: settled when the wait is up, and not a moment before
      clear(), w = {}, at = gen = 0;
      assert(!pass(10000, 50, nothing) && w.at(px::GENERATIONS, at, gen) && w.n == 0);
      // ...and never before 60 generations, however slowly they come
      w = {}, at = gen = 0;
      assert(!pass(30000, 500, nothing) && gen == 60 && w.at(px::GENERATIONS, at, gen));
      // blinkers of a period the count cannot see (7), three hundred cells of them: every one of those cells is
      // "done" within a period, and from then on adds nothing. Settled 10 s after the last became done
      clear(), w = {}, at = gen = 0;
      const auto blink = [&] {
        for (int k = 0; k < 300; k++) cell[k * 71 % N] = (gen + k) % 7 < 3;
      };
      assert(!pass(10100, 50, blink));
      assert(w.n > 40 && w.n < 110 && w.since >= 100 && w.since <= 800 && pass(800, 50, blink)); // (a quarter of the cells are watched: some 75 of the 300)
      Settled count{};
      for (uint32_t t = 0; t < 60000; t += 50) { // (the count: never, for these)
        gen = t / 50, blink();
        assert(!count.at(live(), t));
      }
      // something spreading, a cell a generation: 200 new cells in the wait, near 1% of the picture. Not settled
      clear(), w = {}, at = gen = 0;
      int tip = 0;
      const auto grow = [&] { cell[tip++ * 37 % N] = 1; };
      assert(!pass(60000, 50, grow) && tip == 1200);
      // ...unless the knob is turned up to allow as much (2%), or the spreading is slow enough: a cell every 2 s
      knobs.settled_change = 20, w = {}, at = gen = 0;
      assert(pass(10100, 50, grow));
      knobs.settled_change = 2, clear(), w = {}, at = gen = 0, tip = 0;
      assert(pass(10100, 50, [&] { if (gen % 40 == 0) grow(); }) && tip == 6);
      // all of it changing, every generation: never; the watch begins again each time from where the picture is
      w = {}, at = gen = 0;
      assert(!pass(30000, 50, [&] { for (int i = 0; i < N; i++) cell[i] = (i + gen) % 5; }) && w.taken > at - 1100 && w.n == 0);
      // a busy start that dies down to blinkers: not settled while it is busy, nor for 10 s after; settled soon after that
      clear(), w = {}, at = gen = 0;
      assert(!pass(5000, 50, [&] { for (int i = 0; i < N; i++) cell[i] = rnd(3); }) && !pass(10000, 50, blink) && pass(2000, 50, blink));
      // the knob at "off": this way of settling is not asked at all. And with the wait at "never", nothing is settled
      knobs.settled_change = 0, clear(), w = {}, at = gen = 0;
      assert(!pass(60000, 50, nothing) && !w.begun);
      knobs.settled_change = 2, knobs.settled_s = 0, w = {}, at = gen = 0;
      assert(!pass(60000, 50, nothing));
      knobs.settled_s = 10;
      // it looks ten times a second, however many generations there are (a look is a quarter of the cells: not free)...
      clear(), w = {}, at = gen = 0;
      assert(!w.at(LIFE, 1000, 0) && !w.at(LIFE, 1050, 1));
      cell[0] = 1, cell[4] = 1, cell[8] = 1;
      assert(!w.at(LIFE, 1099, 2) && w.n == 0 && !w.at(LIFE, 1100, 3) && w.n == 3 && w.look_at == 1200);
      // ...and once a second while nearly all of the picture is changing
      for (int i = 0; i < N; i++) cell[i] = 1;
      assert(!w.at(LIFE, 1200, 4) && w.n == 0 && w.taken == 1200 && w.look_at == 2200);

      // The pictures this is for, through advance() as the firmware runs them, 60 generations a second.
      // Returns the generation at which the picture began again, or 0: it had not by `most`.
      const auto bits = [](const char *counts) {
        int b = 0;
        for (; *counts; counts++) b |= 1 << (*counts - '0');
        return b;
      };
      int lit_then = 0, blinking_then = 0; // of the last picture before the fresh start: cells lit, and cells that had just changed
      const auto begins_again = [&](int pattern, uint32_t seed_, int most) {
        static uint8_t before[N];
        knobs.restart_after = 0, rng = seed_, showing = -1;
        advance(px::BARS, 0, 600), advance(pattern, 0, 600);
        for (int g = 1; g <= most; g++) {
          int lit = 0, blinking = 0;
          for (int i = 0; i < N; i++) lit += cell[i] != 0, blinking += (cell[i] != 0) != (before[i] != 0), before[i] = cell[i];
          while (advance(pattern, g * 1000u / 60 + 1, 600)) {}
          if ((int)age < g - 2) return lit_then = lit, blinking_then = blinking, g;
        }
        return 0;
      };
      const Knobs usual = knobs;
      // Kevin's video of 2026-11-29: Life under a rule that fills the panel, which ends as a still field with blocks
      // blinking in it. (B378/S235678 is one such rule: which one his was, the video does not say.)
      knobs.life_born = bits("378"), knobs.life_stays = bits("235678"), knobs.life_start = 0;
      knobs.settled_change = 0;
      assert(!begins_again(LIFE, 0xC0FFEEu + 7919, 6000)); // by the count alone: not in 100 s
      knobs.settled_change = 2;
      const int ended = begins_again(LIFE, 0xC0FFEEu + 7919, 6000);
      assert(ended > 1000 && ended < 1800 && lit_then > N * 8 / 10 && blinking_then > 50); // now: within half a minute, most of it lit, and still blinking as it went
      // ...and with sparks on it is left to go on, as before
      knobs.life_sparks = 1, knobs.life_spark_every = 20;
      assert(!begins_again(LIFE, 0xC0FFEEu + 7919, 4000));
      knobs = usual;
      // two of the Generations rules that end that way: Sticks (a sixth of the cells blinking for ever) and Caterpillars (a few dots)
      for (const int rule : {5, 2}) {
        knobs.gen_rule = rule, knobs.settled_change = 0;
        assert(!begins_again(px::GENERATIONS, 0xC0FFEEu, 3000));
        knobs.settled_change = 2;
        const int g = begins_again(px::GENERATIONS, 0xC0FFEEu, 3000);
        assert(g > 600 && g < 1800 && (rule == 5 ? blinking_then > 1000 : blinking_then < 300));
      }
      knobs = usual;
      // ordinary Life is ended no sooner than its last change plus the wait: the count would have ended it within moments of that
      for (const uint32_t seed_ : {1u, 2u, 3u}) {
        knobs.settled_change = 0;
        const int by_count = begins_again(LIFE, seed_, 12000);
        knobs.settled_change = 2;
        const int by_either = begins_again(LIFE, seed_, 12000);
        assert(by_count && by_either && by_either <= by_count && by_either > by_count - 200);
      }
      knobs = usual;
      // the pictures that are alive are left alone: none of these begins again in 50 s, with it or without
      for (const int pattern : {(int)px::RPS, (int)px::PATCHWORK, (int)px::BRAIN, (int)px::FOREST, (int)px::SEA, (int)px::ANTS, (int)px::SAND, (int)px::PHASES})
        assert(!begins_again(pattern, 0xC0FFEEu + 7919, 3000));
      knobs.gen_rule = 3, assert(!begins_again(px::GENERATIONS, 0xC0FFEEu, 3000)); // Fireworks
      knobs.rps_seed_every = 300, assert(!begins_again(px::RPS, 0xC0FFEEu, 3000));  // RPS seeded only every 30 s: its waves keep every cell busy
      knobs = usual;
      // a forest that cannot burn fills up and stands: that is called settled too, and sooner than the count would
      knobs.forest_lightning = 0;
      const int stood = begins_again(px::FOREST, 0xC0FFEEu, 6000);
      knobs.settled_change = 0;
      assert(stood > 2000 && stood < begins_again(px::FOREST, 0xC0FFEEu, 6000));
      knobs = usual, showing = -1;
    }

    // the same through draw(): a blinker and a circling glider count as settled, and Life starts afresh
    std::vector<uint8_t> guarded(px::BYTES + 64, 0xA5);
    uint8_t *f = guarded.data() + 32;
    auto run = [&](int pattern, uint32_t from, uint32_t ms) { // 20 frames and generations a second
      for (uint32_t at = from; at < from + ms; at += 50) draw(pattern, at, f, 200);
    };
    rng = 12345;
    draw(px::BARS, 0, f, 200), draw(LIFE, 0, f, 200);
    clear(), stamp("OOO", 10, 10), stamp(SHAPES[3], 50, 50);
    run(LIFE, 50, SETTLED_MS);
    assert(live() == 8); // 10 s on: still there
    run(LIFE, 50 + SETTLED_MS, 200);
    assert(live() != 8); // and gone a moment later
    // a gun keeps growing, so it is left alone
    draw(px::BARS, 0, f, 200), draw(LIFE, 0, f, 200);
    clear(), stamp(GUN, 20, 20);
    assert(age == 1 && lifetime(LIFE) == 12000 && lifetime(px::RULES) == 4 * H && lifetime(px::VIVID) == 12000);
    const uint32_t born = generations;
    run(LIFE, 50, 20000);
    assert(age == 401 && generations == born + 400 && live() >= 36 + 5 * 13);
    // whatever never settles is restarted when its time runs out: the restart after knob
    knobs.restart_after = 403;
    run(LIFE, 20050, 150);
    assert(age < 3 && showing == LIFE);
    knobs.restart_after = 0, age = 4000000; // 0: never
    run(LIFE, 20200, 500);
    assert(age == 4000010);
    knobs.restart_after = 12000;
    // "start afresh": the next generation is a new start, there and then
    afresh = true;
    run(LIFE, 20700, 50);
    assert(age <= 1 && !afresh && showing == LIFE);

    // speed, in tenths of a generation a second, from one every ten seconds to ten thousand a second; 0 is stopped
    uint32_t before;
    auto count = [&](int speed, uint32_t ms, uint32_t tick) { // generations in that long, asked every tick
      draw(px::BARS, 0, f, speed), advance(LIFE, 0, speed);  // a fresh start at time 0
      clear(), stamp(GUN, 20, 20);                           // (which never settles)
      const uint32_t before = generations;
      for (uint32_t at = 1; at < ms; at += tick)
        while (advance(LIFE, at, speed)) {}
      return (int)(generations - before);
    };
    assert(count(1, 60000, 7) == 6);              // 0.1 a second: six in a minute
    assert(count(5, 60000, 7) == 30);             // 0.5
    assert(count(10, 60000, 7) == 60);
    assert(count(600, 10000, 1) == 600);          // 60: exactly, not the 62.5 that whole milliseconds made of it
    assert(count(1200, 10000, 1) == 1200);        // faster than the old top
    assert(count(10000, 5000, 1) == 5000);        // a thousand a second
    assert(count(600, 10000, 33) >= 598 && count(600, 10000, 33) <= 600); // asked only once a frame: it keeps up all the same
    assert(count(100000, 1000, 1) == 10000);      // ten thousand a second: the top
    assert(count(0, 30000, 7) == 0);              // stopped: nothing moves...
    before = generations;
    for (uint32_t at = 30000; at < 31000; at++)   // ...until the speed comes back, and then at once, with no catching up
      while (advance(LIFE, at, 600)) {}
    assert(generations - before >= 59 && generations - before <= 61);
    for (uint32_t at = 31000; at < 40000; at++) assert(!advance(LIFE, at, 0)); // and stopped again
    afresh = true, assert(advance(LIFE, 40000, 0) && age == 0 && !advance(LIFE, 40001, 0)); // a fresh start is still made: one new picture
    // from slow to fast takes at once: the generation that was ten seconds off does not have to be waited for
    assert(count(1, 3000, 7) == 1);
    before = generations;
    for (uint32_t at = 3000; at < 4000; at++)
      while (advance(LIFE, at, 600)) {}
    assert(generations - before >= 58 && generations - before <= 60);
    for (uint32_t at = 4000; at < 34000; at++) // and from fast to slow: the next one is a slow one
      while (advance(LIFE, at, 1)) {}
    assert(generations - before >= 61 && generations - before <= 63);
    // a frame carries the generations that are due, up to "frame gens" of them
    draw(px::BARS, 0, f, 10000), draw(LIFE, 0, f, 10000);
    before = generations;
    draw(LIFE, 100, f, 10000);
    assert(generations == before + 4);
    knobs.frame_gens = 9, before = generations, draw(LIFE, 200, f, 10000);
    assert(generations == before + 9);
    knobs.frame_gens = 4;

    // spirals never take the picture over. Each look, from noise, with every fill size and share:
    // spirals hold no more than their share after any generation, the picture gets going, and it never just boils
    for (int look = 0; look < N_LOOKS; look++) {
      rng = 1000 + look, seed(px::SPIRALS);
      set_look(LOOKS[look]), mood.fill = 1 + look % 3, mood.spiral_cells = N / (4 + look % 5);
      for (int i = 0; i < N; i++) cell[i] = rnd(mood.colours);
      long share = 0, moving = 0;
      for (int g = 0; g < 1500; g++) {
        spirals();
        assert(swirling <= mood.spiral_cells);
        if (g >= 400) share += swirling;
        if (g >= 400 && g % 20 == 0)
          for (int i = 0; i < N; i++) moving += cell[i] != next[i];
      }
      if (argc > 1) printf("look %d: spiral on %ld%% of the picture, %ld%% of cells moving\n", look, share * 100 / 1100 / N, moving * 100 / 55 / N);
      assert(moving / 55 > N / 10 && moving / 55 < N * 7 / 10);
    }
    // ...and ten minutes of the mood wandering: the same holds through every change, and it does change
    rng = 31, seed(px::SPIRALS);
    int changes = 0;
    for (int window = 0; window < 20; window++) { // 30 s each
      long moving = 0;
      for (int g = 0; g < 600; g++) {
        const int look_was = mood.colours * 100 + mood.reach * 10 + mood.diagonals;
        step(px::SPIRALS);
        changes += look_was != mood.colours * 100 + mood.reach * 10 + mood.diagonals;
        assert(swirling <= mood.spiral_cells && mood.spiral_cells <= N / 4);
        for (int i = 0; i < N; i += 7) moving += cell[i] != next[i]; // a sample of the cells
      }
      if (argc > 1) printf("wandering, %d s: %d colours, reach %d, %d neighbours, fill %d, spiral up to %d%%: %ld%% moving\n", window * 30 + 30, mood.colours, mood.reach, mood.diagonals ? 8 : 4, mood.fill, mood.spiral_cells * 100 / N, moving * 100 / 600 / (N / 7));
      assert(moving / 600 > N / 7 / 20 && moving / 600 < N / 7 * 7 / 10);
    }
    assert(changes >= 5);

    // each kind of spirals keeps to its own looks and its own palette, however long the mood wanders
    for (int p = LIFE; p < px::N_PATTERNS; p++) {
      const int k = kind_of(p);
      assert((k >= 0) == (p == px::SPIRALS || (p >= px::PATCHWORK && p <= px::VIVID)));
      if (k < 0) continue;
      const Kind &kind = KINDS[k];
      rng = 77 + p, seed(p);
      for (int g = 0; g < 6000; g++) {
        step(p);
        int look = 0;
        while (LOOKS[look].colours != mood.colours || LOOKS[look].reach != mood.reach || LOOKS[look].diagonals != mood.diagonals) look++;
        assert(kind.looks >> look & 1);
        assert(mood.white >= kind.white && mood.white <= kind.white + 2 * kind.white_step);
        assert(mood.dark >= kind.dark && mood.dark <= kind.dark + 2 * kind.dark_step);
        assert(swirling <= mood.spiral_cells && mood.spiral_cells <= N / 4);
        if (kind.overlay && g % 50 == 0) { // the maps are smooth: no jump between neighbouring points, nor from one generation to the next
          assert(n_local >= 1);
          for (int m = 0; m < N_MAPS; m++)
            for (int my = 0; my < MH; my++)
              for (int mx = 0; mx + 1 < MW; mx++) assert(abs(maps[m][my * MW + mx] - maps[m][my * MW + mx + 1]) < 80);
          const int was = smooth_noise(50, 60, mood.age, MAP_TURN);
          assert(abs(smooth_noise(50, 60, mood.age + 1, MAP_TURN) - was) < 8);
        }
      }
    }

    // a pot's reading maps to equal steps of a small range, and reaches both ends of any
    {
      using namespace menu;
      const Item &noise = item("noise size"), &tint_knob = item("tint"), &restart = item("restart after");
      assert(pot_value(noise, JOB_KNOBS, 0) == 0 && pot_value(noise, JOB_KNOBS, 584) == 0 && pot_value(noise, JOB_KNOBS, 586) == 1); // 0 to 6: seven shares
      assert(pot_value(noise, JOB_KNOBS, POT_TOP) == 6 && pot_value(tint_knob, JOB_KNOBS, 0) == 0 && pot_value(tint_knob, JOB_KNOBS, POT_TOP) == 255);
      assert(pot_value(restart, JOB_KNOBS, 0) == 0 && pot_value(restart, JOB_KNOBS, POT_TOP) == 1000000);
    }
    // the one pot's two jobs: speed in its lower half, the next pattern when it is pushed into the upper half
    {
      using menu::SpeedAndPattern;
      SpeedAndPattern pot;
      bool change;
      const int top = menu::POT_TOP;
      uint32_t t = 0;
      auto hold = [&](int reading, uint32_t ms, int &speed, int &changes) { // rest there for ms, 30 readings a second
        for (const uint32_t end = t + ms; t < end; t += 33) {
          if (const int v = pot.at(reading, t, change)) speed = v;
          changes += change;
        }
      };
      int speed = -1, changes = 0;
      hold(-1, 1000, speed, changes), assert(speed == -1 && changes == 0);        // no pot: nothing
      hold(0, 1000, speed, changes), assert(speed == 10 && changes == 0);         // the bottom: slowest, one a second
      hold(top * 44 / 100, 1000, speed, changes), assert(speed >= 380 && speed <= menu::potk.split_top && changes == 0);
      hold(top * 20 / 100, 1000, speed, changes);
      const int chosen = speed;
      assert(chosen > 100 && chosen < 250);
      for (int r = top * 20 / 100; r < top * 80 / 100; r += top / 12) hold(r, 33, speed, changes); // pushed up in a quarter of a second
      assert(speed == chosen && changes == 1);                                    // the speed is as it was, the pattern has moved on once
      hold(top * 80 / 100, 500, speed, changes), assert(changes == 1);            // staying up: not again yet...
      hold(top, 60000, speed, changes), assert(changes >= 1 + 28 && changes <= 1 + 31); // ...parked at the top: every 2 s
      changes = 0;
      hold(top * 56 / 100, 60000, speed, changes), assert(changes == 2);          // just above half: every 30 s
      changes = 0;
      hold(top * 50 / 100, 5000, speed, changes), assert(changes == 0 && speed == chosen); // the middle: nothing
      hold(top * 10 / 100, 1000, speed, changes), assert(changes == 0 && speed > 10 && speed < chosen); // back down: speed again
      hold(top * 70 / 100, 100, speed, changes), assert(changes == 1);            // up once more: the next pattern
      SpeedAndPattern parked; // found already up at power-on: wait a turn first, change nothing straight away
      parked.at(top, 0, change), assert(!change);
      // and as a pot's job: the speed from the lower half, the pattern stepped from the upper, a typed speed left alone
      menu::Pot &one = menu::pots[0];
      one = menu::Pot(), one.job = menu::JOB_SPLIT, menu::speed = 600;
      uint32_t at = 0;
      int steps = 0;
      auto rest = [&](int reading, uint32_t ms) {
        for (const uint32_t end = at + ms; at < end; at += 33) steps += menu::pot_move(one, reading, at).next;
      };
      rest(top * 20 / 100, 1000), assert(menu::speed == chosen && steps == 0);
      rest(top * 80 / 100, 1000), assert(menu::speed == chosen && steps == 1);
      rest(top * 20 / 100, 1000), menu::set(menu::item("speed"), 5); // typed while the pot rests low: the pot stands down
      rest(top * 20 / 100, 5000), assert(menu::speed == 5 && one.asleep_at >= 0);
      rest(top * 30 / 100, 1000), assert(menu::speed > chosen && one.asleep_at == -1); // until it is moved
      one = menu::Pot(), menu::speed = 600;
    }
    for (int n = 0; n < 40; n++) { // changing pattern goes round the same list as the reset button
      const int stops = sizeof px::SHOW;
      assert(px::next_show(px::SHOW[n % stops], true) == px::SHOW[(n + 1) % stops]);
      assert(px::next_show(px::SHOW[n % (stops - 1)], false) == px::SHOW[(n + 1) % (stops - 1)]); // no stored picture: that stop is left out
    }
    assert(px::next_show(px::CHIP_TEST, true) == px::SHOW[0]);

    // rock-paper-scissors takes its number of colours from its knob: 3 unless told, up to 255
    assert(knobs.rps_colours == 3 && rps_wanted() == 3);
    knobs.rps_colours = 0, assert(rps_wanted() == 3);
    knobs.rps_colours = 999, assert(rps_wanted() == RPS_MOST && RPS_MOST == 255);
    for (int n = 3; n <= RPS_MOST; n += n < 32 ? 1 : n < 64 ? 16 : n < 192 ? 64 : 63) { // stays busy, and no colour is lost for good
      knobs.rps_colours = n;
      rng = 900 + n, seed(px::RPS);
      for (int g = 0; g < 1500; g++) step(px::RPS);
      int have[RPS_MOST] = {}, moving = 0;
      for (int i = 0; i < N; i++) assert(cell[i] < n), have[cell[i]]++, moving += cell[i] != next[i];
      assert(rps_colours == n && moving > N / 100);
      int present = 0;
      for (int c = 0; c < n; c++) present += have[c] > 0, assert(n > 3 || have[c] > N / 10), assert(n <= 32 || have[c] < N / 4);
      // (with many colours one may be out for a moment, until a seed brings it back; with more than the
      // picture has room for, some eighty to a hundred and twenty are there at a time, and none takes over)
      assert(n <= 32 ? present >= n - 2 : present >= (n < 107 ? n * 3 / 4 : 80));
      if (argc > 1) printf("RPS with %3d colours: %d present, %d%% of cells changing\n", n, present, moving * 100 / N);
    }
    knobs.rps_colours = 8; // changed mid-run, 8 colours down to 4 and up to 11:
    seed(px::RPS), step(px::RPS), assert(rps_colours == 8);
    for (int want : {4, 11}) { // colours that go are gone at once, new ones are there at once
      knobs.rps_colours = want;
      step(px::RPS);
      int have[RPS_MOST] = {};
      for (int i = 0; i < N; i++) assert(cell[i] < want), have[cell[i]]++;
      for (int c = 0; c < want; c++) assert(have[c] > N / 200);
    }
    knobs.rps_colours = 3;

    // each kind's knobs hold their part of its mood through a minute of wandering, from the very
    // first generation; the other kinds' moods are not touched; let go, it wanders again
    for (int p = LIFE; p < px::N_PATTERNS; p++) {
      const int k = kind_of(p);
      if (k < 0) continue;
      Kind &held = KINDS[k];
      for (int position = 0; position < 4; position++) { // each knob at its bottom, a third, two thirds, its top
        held.look = position * (N_LOOKS - 1) / 3, held.share = position * 25 / 3, held.noise = position;
        held.hold_white = held.hold_dark = position * 255 / 3, held.width = 8 + position * 56 / 3;
        rng = 300 + p, seed(p);
        for (int g = 0; g < 1200; g++) {
          const Look &look = LOOKS[held.look]; // the look in force is the one the knob names, the kind's own or not
          assert(look.colours == mood.colours && look.reach == mood.reach && look.diagonals == mood.diagonals);
          assert(mood.spiral_cells == N * held.share / 100 && mood.spiral_cells <= N / 4 && (g == 0 || swirling <= mood.spiral_cells));
          assert(mood.fill == position && mood.white == position * 255 / 3 && mood.dark == mood.white && mood.width == held.width);
          for (int i = 0; i < N; i += 97) assert(cell[i] < mood.colours);
          step(p);
        }
        paint(p, f); // with the bands at every width, and the fill off
        for (int b = 0; b < 32; b++) assert(guarded[b] == 0xA5 && guarded[px::BYTES + 32 + b] == 0xA5);
      }
      held = KIND_DEFAULTS[k];
      for (int other = 0; other < N_KINDS; other++) assert(!memcmp(&KINDS[other], &KIND_DEFAULTS[other], sizeof(Kind)));
    }
    // a knob changed while the generations are far apart shows in the very next picture: heed() takes it up
    rng = 5, draw(px::BARS, 0, f, 1), draw(px::SPIRALS, 0, f, 1);
    KINDS[0].hold_white = 255, KINDS[0].hold_dark = 0, heed(px::SPIRALS), paint(px::SPIRALS, f);
    for (int i = 0; i < px::BYTES; i++) assert(f[i] == 255); // white all the way: every colour of the wheel is white
    heed(px::VIVID), assert(mood.kind == &KINDS[0]); // (a pattern that is not the one running: nothing)
    KINDS[0] = KIND_DEFAULTS[0];

    // heat, the one knob that changes the rule itself: at its top the hesitating cells break the spirals up
    // (fewer cells count as spiral, by far), and the cap still holds
    long spiral[2] = {};
    for (int hot = 0; hot < 2; hot++) {
      KINDS[0].heat = hot ? 96 : 0;
      rng = 77, seed(px::SPIRALS), set_look(LOOKS[0]);
      for (int i = 0; i < N; i++) cell[i] = rnd(mood.colours);
      for (int g = 0; g < 1500; g++) {
        mood.change_in = 1000; // (hold the look)
        step(px::SPIRALS);
        assert(mood.heat == (hot ? 96 : 0) && swirling <= mood.spiral_cells);
        if (g >= 500) spiral[hot] += swirling;
      }
    }
    assert(spiral[0] > 1000 * (N / 20) && spiral[1] < spiral[0] / 4);
    KINDS[0].heat = 0;

    // a one-colour area fills with noise only if it is big enough, and only away from its edge
    mood = {}; // twelve colours, four neighbours, fill 2
    auto chequer = [](int x, int y) { return (x / 2 + y / 2) % 2 * 2; }; // 2 x 2 squares of 0 and 2: nothing can eat anything
    for (int i = 0; i < N; i++) cell[i] = chequer(i % W, i / W);
    for (int y = 40; y < 49; y++)
      for (int x = 40; x < 49; x++) cell[y * W + x] = cell[y * W + x + 60] = 5; // two 9 x 9 blocks of colour 5...
    for (int y = 44; y < 49; y++)
      for (int x = 100; x < 109; x++) cell[y * W + x] = chequer(x, y); // ...the second cut down to 4 rows
    auto middle = [](int x, int y) { return x >= 42 && x < 47 && y >= 42 && y < 47; }; // the first block's inner 5 x 5
    auto marked = [](int x, int y) { return in_flat[(y * W + x) >> 3] >> ((y * W + x) & 7) & 1; };
    mark_flat(2);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) assert(marked(x, y) == middle(x, y));
    // the fast marking agrees with testing every cell's square outright, across the joins too
    std::vector<uint8_t> kept(cell, cell + N);
    for (int r = 1; r <= 3; r++)
      for (int trial = 0; trial < 6; trial++) {
        for (int i = 0; i < N; i++) cell[i] = (i % W / (3 + trial) + i / W / (2 + trial)) % 3; // blocks of every size, cut by the edges
        for (int k = 0; k < 300; k++) cell[rnd(N)] = 7;                                         // with holes punched in them
        mark_flat(r);
        for (int y = 0; y < H; y++)
          for (int x = 0; x < W; x++) {
            bool flat = true;
            for (int dy = -r; dy <= r; dy++)
              for (int dx = -r; dx <= r; dx++) flat &= cell[(y + dy + H) % H * W + (x + dx + W) % W] == cell[y * W + x];
            assert(marked(x, y) == flat);
          }
      }
    memcpy(cell, kept.data(), N);
    memset(swirl, 0, N);
    spirals();
    int filled = 0;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const bool changed = cell[y * W + x] != next[y * W + x];
        assert(!changed || middle(x, y));
        filled += changed;
      }
    assert(filled > 10); // of 25, in squares of one of 12 colours

    // a lone cell inside one colour heals over; the noise that is put in is never lone cells
    for (int y = 100; y < 106; y++)
      for (int x = 20; x < 26; x++) cell[y * W + x] = 4; // 6 x 6 of colour 4: no 5 x 5 of it is whole once...
    cell[103 * W + 23] = 9;                               // ...it has this cell in it
    spirals();
    assert(cell[103 * W + 23] == 4);
    for (int trial = 0; trial < 20; trial++) {
      grit = rnd(), mood.fill = 1 + trial % 3;
      int lone = 0;
      for (int y = 8; y < H - 8; y++)
        for (int x = 8; x < W - 8; x++) {
          const uint8_t v = noise(x, y);
          lone += noise(x - 1, y) != v && noise(x + 1, y) != v && noise(x, y - 1) != v && noise(x, y + 1) != v;
        }
      assert(lone == 0);
    }
    mood = {};

    // every knob at each end of its range, and at each end of the pot's travel, in every pattern that
    // uses it: a fresh start, some generations and a painting, all inside the picture and
    // none of it stuck (a division by nothing, a look that never comes)
    for (const menu::Item &it : menu::ITEMS) {
      if (!it.pages || !it.val || it.no_pot) continue;
      for (int p = LIFE; p < px::N_PATTERNS; p++) {
        if (!(it.pages >> p & 1) && !(it.pages & menu::GENERAL && (p == LIFE || p == px::PATCHWORK || p == px::RULES))) continue;
        int from, to;
        menu::pot_ends(it, from, to);
        assert(from >= it.lo && to <= menu::hi_of(it) && from <= to); // the pot's usual travel lies inside the range
        for (int v : {it.lo, menu::hi_of(it), from, to, it.least ? it.least : it.lo}) {
          menu::store(it, v, kind_of(p));
          rng = 4000 + p, seed(p), showing = p;
          for (int g = 0; g < 12; g++) step(p), age++;
          heed(p), paint(p, f);
          for (int b = 0; b < 32; b++) assert(guarded[b] == 0xA5 && guarded[px::BYTES + 32 + b] == 0xA5);
          const int under = p == px::RPS ? rps_colours : p == px::ANTS ? n_ants + 1 : p == px::BRAIN ? 2 + knobs.brain_rest : kind_of(p) >= 0 ? mood.colours : 256;
          for (int i = 0; i < N; i++) assert(cell[i] < under);
          menu::store(it, menu::default_of(it, kind_of(p)), kind_of(p));
        }
      }
    }
    {
      std::vector<std::string> left;
      menu::knob_lines([&](const char *line) { left.push_back(line); });
      assert(left.empty()); // and every knob is back where it started
    }
    // the knobs do what they say. Life with other rules: under "born 3, stays 2 3" a block is still,
    // with "stays" emptied it is gone in a generation; with sparks, a dead picture comes alive
    clear(), stamp("OO/OO", 30, 30);
    assert(step(LIFE) == 4 && step(LIFE) == 4);
    knobs.life_stays = 0;
    assert(step(LIFE) == 0);
    knobs.life_stays = 1 << 2 | 1 << 3, knobs.life_sparks = 50;
    assert(step(LIFE) == 50 && live() == 50);
    knobs.life_sparks = 0, knobs.life_start = 4, seed(LIFE); // a start of the kind asked for: the line, and nothing else
    for (int i = 0; i < N; i++) assert(!cell[i] || i / W == H / 2);
    assert(live() >= 40 && live() < 140);
    knobs.life_start = 0, knobs.life_soup = 100, seed(LIFE), assert(live() == N);
    knobs.life_start = -1, knobs.life_soup = 30;
    // Brian's Brain with a longer rest: a cell that fires is busy for 1 + rest generations
    clear(), cell[5 * W + 5] = 1, knobs.brain_rest = 3;
    for (int g = 0; g < 3; g++) assert(step(px::BRAIN) == 1 && cell[5 * W + 5] == 2 + g);
    assert(step(px::BRAIN) == 0);
    knobs.brain_rest = 1;
    // the ants: as many as asked for, at the start and while they run; and the rule number is the one given, at once
    knobs.ants = 9, seed(px::ANTS), assert(n_ants == 9);
    knobs.ants = 16, step(px::ANTS), assert(n_ants == 16);
    knobs.ants = 3, step(px::ANTS), assert(n_ants == 3);
    knobs.ants = 255, step(px::ANTS), assert(n_ants == 255 && MOST_ANTS == 255); // as many as a cell can number
    knobs.ants = 9999, seed(px::ANTS), assert(n_ants == 255);
    for (int g = 0; g < 50; g++) step(px::ANTS);
    {
      int numbered = 0;
      for (int i = 0; i < N; i++) numbered += cell[i] == 255; // the last ant has left its number about
      assert(numbered > 0 && (int)lit == live());
      paint(px::ANTS, f);
    }
    knobs.ants = 0, seed(px::ANTS), assert(n_ants >= 2 && n_ants <= 4);

    // seeds and sparks by the clock. With a gap, a lot goes in once in that long, however many
    // generations pass meanwhile; with none, every generation, as ever
    {
      uint32_t last = 0;
      now_ms = 0;
      assert(batch_due(0, last) && batch_due(0, last) && last == 0);
      int lots = 0;
      for (now_ms = 1; now_ms <= 10000; now_ms++) lots += batch_due(25, last);
      assert(lots == 4 && last == 10000); // a gap of 2.5 s: at 2.5, 5, 7.5 and 10 s
      last = 0xFFFFFF00u, now_ms = 0x00000900u;
      assert(batch_due(25, last) && !batch_due(25, last)); // (the clock going round does not upset it)
      // Life in which nothing is born and nothing dies: the only cells are the sparks'
      knobs.life_born = 0, knobs.life_stays = 0x1FF, knobs.life_sparks = 50, knobs.life_spark_every = 20, knobs.restart_after = 0, knobs.settled_s = 0;
      const auto sparked = [&](int speed) { // cells lit after ten seconds at that speed, from none
        draw(px::BARS, 0, f, speed), advance(LIFE, 50000, speed), clear();
        for (uint32_t at = 50001; at <= 60000; at++)
          while (advance(LIFE, at, speed)) {}
        return live();
      };
      const int slow = sparked(20), fast = sparked(6000);
      assert(slow >= 190 && slow <= 250 && fast >= 190 && fast <= 250); // five lots of 50, at 2 or at 600 generations a second (less the odd cell hit twice)
      knobs.life_spark_every = 0;
      assert(sparked(20) > 15 * 50 && sparked(20) <= 21 * 50); // no gap: 50 with each of the 21 generations
      knobs.life_born = 1 << 3, knobs.life_stays = 1 << 2 | 1 << 3, knobs.life_sparks = 0, knobs.restart_after = 12000, knobs.settled_s = 10;
      // rock-paper-scissors that cannot move (a cell needs all eight neighbours against it): the only change is the seeds
      knobs.rps_need = 8, knobs.rps_spread = 0, knobs.rps_seeds = 3, knobs.rps_seed_every = 10, knobs.rps_colours = 3;
      const auto seeded = [&] { // cells that are not colour 0 after five seconds at 60 a second, from a picture of nothing else
        draw(px::BARS, 0, f, 600), advance(px::RPS, 70000, 600), clear();
        for (uint32_t at = 70001; at <= 75000; at++)
          while (advance(px::RPS, at, 600)) {}
        return live();
      };
      const int few = seeded();
      assert(few > 0 && few <= 5 * 3 * 4); // five lots of three seeds, four cells each (a third of them colour 0, and not seen)
      knobs.rps_seed_every = 0;
      assert(seeded() > 20 * few); // and with no gap, 300 lots
      knobs.rps_need = 3, knobs.rps_spread = 2, knobs.rps_seeds = 4;
    }

    // the spirals' colours, reach and neighbours, held one by one: any pairing, kept through every
    // change of mood from the first generation, in the plain kind and under the maps; let go, the looks come back
    for (int p : {(int)px::SPIRALS, (int)px::PATCHWORK}) {
      Kind &k = KINDS[kind_of(p)];
      knobs.change_after = 5, knobs.change_spread = 5; // (a new mood every few generations)
      k.colours = 40, k.reach = 5, k.neighbours = 1;
      rng = 7700 + p, seed(p), showing = p;
      for (int g = 0; g < 800; g++) {
        assert(mood.colours == 40 && mood.reach == 5 && mood.diagonals == 1);
        step(p);
        if (g % 100 == 0) paint(p, f);
      }
      for (int i = 0; i < N; i++) assert(cell[i] < 40);
      k.colours = 255, k.reach = 254, heed(p);
      assert(mood.colours == 255 && mood.reach == 254); // at once, not at the next generation
      for (int g = 0; g < 30; g++) step(p);
      paint(p, f);
      int high = 0;
      for (int i = 0; i < N; i++) high += cell[i] >= 128;
      assert(high > N / 10); // the cells keep their place on the wheel when its size changes
      k.colours = 1, k.reach = 0, heed(p), assert(mood.colours == 2 && mood.reach == 1); // (less than there can be: the least)
      k.colours = -1, heed(p), assert(mood.colours == 2); // let go: it stays until the mood next picks a look...
      k.reach = -1, k.neighbours = -1;
      bool back = false;
      for (int g = 0; g < 400 && !back; g++) step(p), back = mood.colours >= 12 && mood.colours <= 32;
      assert(back); // ...which it does
      k.colours = 20; // only the colours held: reach and neighbours go on wandering through the looks
      int reaches = 0, sides = 0;
      for (int g = 0; g < 600; g++) step(p), assert(mood.colours == 20), reaches |= 1 << mood.reach, sides |= 1 << mood.diagonals;
      assert(reaches == 6 && sides == 3); // reach 1 and 2, four neighbours and eight
      k.colours = -1, knobs.change_after = 200, knobs.change_spread = 400;
      for (const menu::Item &it : menu::ITEMS)
        if (it.per_kind) assert(menu::get(it, kind_of(p)) == menu::default_of(it, kind_of(p)));
    }
    for (int b = 0; b < 32; b++) assert(guarded[b] == 0xA5 && guarded[px::BYTES + 32 + b] == 0xA5);
    knobs.rule = 90, knobs.rule_start = 0, seed(px::RULES), assert(rule == 90 && live() == 1);
    step(px::RULES), assert(live() == 3); // rule 90 from one cell: a cell either side of it
    knobs.rule = 0, assert(step(px::RULES) == 0 && rule == 0 && live() == 3); // rule 0: the new row is dark; the three above scroll on
    knobs.rule = -1, knobs.rule_start = 1, seed(px::RULES), assert(live() > W / 4);
    knobs.rule_start = -1;
    // the tint: where the knob says at a start and when it is set; and the wheel drifts if asked
    knobs.tint = 77, draw(px::BARS, 0, f, 200), draw(LIFE, 0, f, 200), assert(tint == 77);
    knobs.tint = 12, draw(LIFE, 50, f, 200), assert(tint == 12);
    knobs.tint = -1, knobs.tint_drift = 64, tint = 100;
    for (uint32_t at = 100; at < 100 + 8 * 50; at += 50) draw(LIFE, at, f, 200);
    assert(tint == 102); // 8 generations at 64 in 256: two steps round
    knobs.tint_drift = -256, draw(LIFE, 500, f, 200), assert(tint == 101);
    knobs.tint_drift = 0;

    // ---- the six of 2026-11-29 ----
    const auto count_if = [](auto is) {
      int n = 0;
      for (int i = 0; i < N; i++) n += is(cell[i]);
      return n;
    };
    const Knobs as_they_come = knobs;
    // forest fire: with every tree sure to catch, fire crosses a forest as a square (eight sides) or a diamond (four)
    for (int sides = 0; sides < 2; sides++) {
      knobs.forest_growth = knobs.forest_lightning = 0, knobs.forest_spread = 100, knobs.forest_sides = sides;
      memset(cell, 100, N), cell[60 * W + 80] = BURNING, showing = px::FOREST;
      for (int g = 0; g < 3; g++) step(px::FOREST);
      for (int dy = -5; dy <= 5; dy++)
        for (int dx = -5; dx <= 5; dx++) {
          const int far = sides ? std::max(abs(dx), abs(dy)) : abs(dx) + abs(dy), v = cell[(60 + dy) * W + 80 + dx];
          assert(far > 3 ? v == 103 : far == 3 ? v == BURNING : v == BURNING - (3 - far)); // not yet reached (and three generations older); alight; embers, older inwards
        }
      for (int g = 0; g < EMBERS - 3; g++) step(px::FOREST);
      assert(cell[60 * W + 80] == BURNING - EMBERS && (step(px::FOREST), cell[60 * W + 80] == 0)); // an ember for twelve generations, then bare
    }
    knobs.forest_spread = 0, memset(cell, 100, N), cell[60 * W + 80] = BURNING;
    step(px::FOREST), assert(count_if([](uint8_t v) { return v == BURNING; }) == 0); // no spread at all: it goes out
    knobs.forest_lightning = 1000000, step(px::FOREST), assert(count_if([](uint8_t v) { return v == BURNING; }) == N - 1); // every tree struck
    knobs.forest_lightning = 0, knobs.forest_growth = 10000, clear(), step(px::FOREST), assert(live() == N && cell[5] == 1); // every bare cell sprouts
    knobs.forest_growth = 0, clear(), step(px::FOREST), assert(live() == 0);
    knobs = as_they_come, rng = 31, seed(px::FOREST), showing = px::FOREST;
    assert(tint == 85); // green, left to itself
    {
      int burnt = 0, most_alight = 0;
      for (int g = 0; g < 3000; g++) {
        step(px::FOREST);
        const int alight = count_if([](uint8_t v) { return v == BURNING; });
        burnt += alight, most_alight = std::max(most_alight, alight);
      }
      const int trees = count_if([](uint8_t v) { return v && v <= TREE_OLD; });
      assert(burnt > N && most_alight > 30 && trees > N / 20 && trees < N * 4 / 5); // it burns, in fires with a front to them, and is never all forest or all ash
      paint(px::FOREST, f);
      for (int i = 0; i < N; i++) {
        const uint8_t *q = f + 3 * i;
        if (cell[i] == BURNING) assert(q[0] == 255 && q[1] > 200);        // white hot
        else if (cell[i] > TREE_OLD) assert(q[0] > q[1] && q[1] >= q[2]); // embers: red, orange
        else if (cell[i]) assert(q[1] > q[0] && q[1] > q[2] && q[1] >= 90); // trees: green
        else assert(!(q[0] | q[1] | q[2]));
      }
    }
    // fish and sharks: the counts kept are the cells there are; a shark eats, and one with nothing to eat starves
    const auto sea_tally = [&] {
      return fish == count_if([](uint8_t v) { return v && v < SHARK; }) && sharks == count_if([](uint8_t v) { return v >= SHARK; });
    };
    knobs.sea_restock = 0, showing = px::SEA;
    clear(), cell[60 * W + 80] = 1, fish = 1, sharks = 0;
    for (int g = 0; g < 3; g++) step(px::SEA);
    assert(fish == 2 && sea_tally()); // young, at its third generation (fish breed)
    for (int g = 0; g < 60; g++) step(px::SEA);
    assert(fish > 500 && sharks == 0 && sea_tally()); // and so on: fish alone fill the sea
    clear(), cell[60 * W + 80] = SHARK, spare[60 * W + 80] = knobs.shark_starve, sharks = 1, fish = 0;
    for (int g = 0; g < knobs.shark_starve - 1; g++) step(px::SEA), assert(sharks == 1);
    step(px::SEA), assert(sharks == 0 && live() == 0); // nothing to eat for shark starve generations
    memset(cell, 1, N), cell[60 * W + 80] = SHARK, spare[60 * W + 80] = 1, sharks = 1, fish = N - 1; // a shark on its last legs, in a sea so full no fish can move
    step(px::SEA), assert(sharks == 1 && fish == N - 2 && sea_tally());
    assert(count_if([](uint8_t v) { return v >= SHARK; }) == 1 && cell[60 * W + 80] != SHARK); // it ate, and is where the fish was
    knobs = as_they_come, rng = 32, seed(px::SEA);
    assert(sea_tally() && fish > N / 4 && sharks > N / 50);
    for (int g = 0; g < 3000; g++) step(px::SEA);
    assert(sea_tally() && fish > 500 && sharks > 100); // neither has won
    knobs.sea_fish = 0, knobs.sea_sharks = 0, seed(px::SEA), step(px::SEA);
    assert(fish + sharks > 0 && fish + sharks <= knobs.sea_restock && sea_tally()); // an empty sea is restocked
    // sandpile: four grains topple, one to each side; over the edge they are gone; and the pile that results does not depend on the order
    knobs = as_they_come, knobs.sand_grains = 0, knobs.sand_sweeps = 1, showing = px::SAND;
    clear(), cell[60 * W + 80] = 4, step(px::SAND);
    assert(live() == 4 && cell[60 * W + 80] == 0 && cell[60 * W + 79] == 1 && cell[60 * W + 81] == 1 && cell[59 * W + 80] == 1 && cell[61 * W + 80] == 1);
    clear(), cell[0] = 4, step(px::SAND);
    assert(live() == 2 && cell[1] == 1 && cell[W] == 1); // (it does not come round the other side, as everything else here does)
    {
      std::vector<uint8_t> pile[2];
      for (int sweeps : {1, 50}) {
        knobs.sand_sweeps = sweeps, knobs.sand_grains = 1, knobs.sand_drops = 0, rng = 33, seed(px::SAND);
        assert(n_places == 1 && place_x[0] == W / 2 && place_y[0] == H / 2);
        for (int g = 0; g < 2400; g++) step(px::SAND); // 2400 grains, no faster than one sweep a generation carries away
        knobs.sand_grains = 0;
        for (int g = 0; g < 4000; g++) step(px::SAND); // ...and time to come to rest
        int grains = 0;
        for (int i = 0; i < N; i++) assert(cell[i] < 4), grains += cell[i];
        assert(grains == 2400); // none has reached an edge
        for (int y = 1; y < H; y++)
          for (int x = 1; x < W; x++) assert(cell[y * W + x] == cell[y * W + W - x] && cell[y * W + x] == cell[(H - 1 - y) * W + x]); // the lace is the same left and right, up and down
        pile[sweeps > 1].assign(cell, cell + N);
      }
      assert(pile[0] == pile[1]);
    }
    knobs.sand_grains = 1000, knobs.sand_sweeps = 1, seed(px::SAND);
    for (int g = 0; g < 50; g++) step(px::SAND), assert(cell[H / 2 * W + W / 2] <= 250); // fed faster than it can topple: it stays full, and no further
    knobs.sand_drops = 1, knobs.sand_places = 0, seed(px::SAND), assert(n_places >= 2 && n_places <= 5);
    knobs.sand_places = 99, seed(px::SAND), assert(n_places == MOST_PLACES);
    knobs.sand_drops = 2, seed(px::SAND), assert(n_places == 0);
    knobs.sand_drops = -1;
    for (int n = 0; n < 20; n++) seed(px::SAND), assert(n_places >= 1); // left to itself: never "anywhere"
    // crystal: it grows from what it is given, only where it already is, and stops when it has its fill
    knobs = as_they_come, showing = px::CRYSTAL;
    for (int seeds = 0; seeds < 3; seeds++) {
      knobs.crystal_seeds = seeds, rng = 34 + seeds, seed(px::CRYSTAL);
      assert(crystal_cells == live() && (seeds == 0 ? live() == 1 && cell[H / 2 * W + W / 2] : seeds == 2 ? live() == W && cell[N - 1] : live() >= 3 && live() <= 7));
      std::vector<uint8_t> grown(cell, cell + N);
      for (int g = 0; g < 400; g++) {
        step(px::CRYSTAL);
        assert(n_walkers == knobs.crystal_walkers);
        for (int i = 0; i < N; i++) {
          if (!cell[i] || grown[i]) continue;
          const int x = i % W, y = i / W;
          bool touches = false; // (the cells it touches may have joined in the same generation, but never later)
          for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) touches |= (dx || dy) && cell[(y + dy + H) % H * W + (x + dx + W) % W];
          assert(touches);
          grown[i] = 1;
        }
      }
      assert(crystal_cells == live() && crystal_cells > 20);
    }
    knobs.crystal_fill = 3, knobs.crystal_seeds = 2, seed(px::CRYSTAL);
    for (int g = 0; g < 3000; g++) step(px::CRYSTAL);
    assert(crystal_cells >= N * 3 / 100 && crystal_cells < N * 3 / 100 + 10 && step(px::CRYSTAL) == crystal_cells && step(px::CRYSTAL) == crystal_cells);
    paint(px::CRYSTAL, f);
    {
      int dust = 0, off = 0;
      for (int i = 0; i < N; i++) {
        const uint8_t *q = f + 3 * i;
        if (cell[i]) assert(q[0] == 255 || q[1] == 255 || q[2] == 255); // the crystal: full colour
        else if (q[0] | q[1] | q[2]) assert(q[0] == 30 && q[1] == 30 && q[2] == 30), dust++;
        else off++;
      }
      assert(dust > 500 && off > N / 2);
      knobs.crystal_dust = 0, paint(px::CRYSTAL, f), dust = 0;
      for (int i = 0; i < N; i++) dust += !cell[i] && (f[3 * i] | f[3 * i + 1] | f[3 * i + 2]);
      assert(dust == 0);
    }
    // grown, it holds still; that counts as settled, so it stays for the settled wait and then starts again from a seed
    knobs.crystal_dust = 30, knobs.crystal_fill = 3, knobs.crystal_seeds = 0, knobs.settled_s = 2;
    draw(px::BARS, 0, f, 6000), advance(px::CRYSTAL, 100000, 6000);
    {
      uint32_t t = 100000, grown_at = 0;
      for (; !grown_at || crystal_cells >= N * 3 / 100; t++) { // until it has grown, and then until it is small again
        while (advance(px::CRYSTAL, t, 6000)) {}
        if (!grown_at && crystal_cells >= N * 3 / 100) grown_at = t;
        assert(t < 400000);
      }
      assert(t - grown_at >= 2000 && t - grown_at < 2400 && crystal_cells == 1 && age < 10); // two seconds as it was, then a new seed
    }
    knobs.settled_s = 10;
    knobs.crystal_walkers = 0, knobs.crystal_fill = 30, knobs.crystal_seeds = 0, seed(px::CRYSTAL);
    for (int g = 0; g < 100; g++) step(px::CRYSTAL);
    assert(crystal_cells == 1 && n_walkers == 0); // nothing wandering: nothing grows
    knobs.crystal_walkers = 99999, step(px::CRYSTAL), assert(n_walkers == MOST_WALKERS && (uint8_t *)(walkers + MOST_WALKERS) <= spare + N);
    // phase swirls: hands in step stay in step, lag or none, and go round at their own pace; left alone with no lag they fall into step
    knobs = as_they_come, showing = px::PHASES;
    for (int lag : {0, 40, 200}) {
      knobs.phase_lag = lag, knobs.phase_coupling = 255, knobs.phase_turn = 512, knobs.phase_spread = knobs.phase_noise = 0;
      memset(cell, 77, N), memset(spare, 0, N), age = 0;
      for (int g = 0; g < 100; g++) step(px::PHASES), age++;
      for (int i = 0; i < N; i++) assert(cell[i] == (uint8_t)(77 + 200) && spare[i] == 0); // 100 generations at 512 in 65536: 200 of the 256
    }
    const auto ragged = [] { // how far a cell's hand is from its right-hand neighbour's, on average: 64 for hands at random
      long sum = 0;
      for (int i = 0; i < N; i++) sum += abs((int8_t)(cell[i] - cell[i % W == W - 1 ? i - W + 1 : i + 1]));
      return (int)(sum / N);
    };
    knobs.phase_lag = 0, knobs.phase_coupling = 200, rng = 35, seed(px::PHASES), age = 0;
    assert(ragged() > 55);
    for (int g = 0; g < 400; g++) step(px::PHASES), age++;
    assert(ragged() < 12); // smooth, with a few pinwheels left
    knobs = as_they_come, rng = 36, seed(px::PHASES), age = 0;
    for (int g = 0; g < 3000; g++) step(px::PHASES), age++;
    {
      int eighths[8] = {};
      for (int i = 0; i < N; i++) eighths[cell[i] >> 5]++;
      for (const int n : eighths) assert(n > N / 40); // as it comes (lag 32) it never falls into step: every colour is still there
      assert(ragged() > 12 && ragged() < 50);         // ...in curls, not in noise
    }
    knobs.phase_spread = 255, knobs.phase_noise = 1000, knobs.phase_turn = -5000, knobs.phase_lag = 255;
    for (int g = 0; g < 50; g++) step(px::PHASES), age++; // (every knob at its far end at once)
    knobs.phase_dark = 255, knobs.phase_colours = 8, paint(px::PHASES, f);
    {
      int black = 0;
      for (int i = 0; i < N; i++) black += !(f[3 * i] | f[3 * i + 1] | f[3 * i + 2]);
      assert(black > 0);
      knobs.phase_dark = 0, paint(px::PHASES, f), black = 0;
      for (int i = 0; i < N; i++) black += !(f[3 * i] | f[3 * i + 1] | f[3 * i + 2]);
      assert(black == 0);
    }
    // generations: its own-rule knobs make any rule of the family. Two that are here already, cell for cell:
    // Brian's Brain (nothing stays, born with two, three states) and Life (stays with 2 or 3, born with 3, two states)
    knobs = as_they_come, knobs.gen_rule = N_GEN_RULES, knobs.gen_stays = 0, knobs.gen_born = 1 << 2, knobs.gen_states = 3, knobs.gen_start = 0;
    {
      std::vector<uint8_t> soup(N), other(N);
      rng = 37;
      for (int i = 0; i < N; i++) soup[i] = rnd(100) < 20;
      memcpy(cell, soup.data(), N), showing = px::BRAIN;
      for (int g = 0; g < 60; g++) step(px::BRAIN);
      other.assign(cell, cell + N);
      memcpy(cell, soup.data(), N), showing = px::GENERATIONS, take_gen_rule();
      for (int g = 0; g < 60; g++) step(px::GENERATIONS);
      assert(!memcmp(cell, other.data(), N) && live() > 100 && !strcmp(gen.name, "own"));
      knobs.gen_stays = 1 << 2 | 1 << 3, knobs.gen_born = 1 << 3, knobs.gen_states = 2;
      memcpy(cell, soup.data(), N), showing = LIFE;
      for (int g = 0; g < 60; g++) step(LIFE);
      for (int i = 0; i < N; i++) other[i] = cell[i] != 0; // (Life keeps a cell's age; this keeps alive or not)
      memcpy(cell, soup.data(), N), showing = px::GENERATIONS;
      for (int g = 0; g < 60; g++) step(px::GENERATIONS);
      assert(!memcmp(cell, other.data(), N) && live() > 100);
    }
    assert(!strcmp(GEN_RULES[0].name, "Star Wars") && GEN_RULES[0].stays == (1 << 3 | 1 << 4 | 1 << 5) && GEN_RULES[0].born == 1 << 2 && GEN_RULES[0].states == 4);
    for (int r = 0; r < N_GEN_RULES; r++) { // each rule by name: it is the one that runs, and a cell is never past its last state
      knobs = as_they_come, knobs.gen_rule = r, rng = 38 + r, seed(px::GENERATIONS), showing = px::GENERATIONS;
      assert(!strcmp(gen.name, GEN_RULES[r].name) && !strcmp(menu::GEN_WORDS[r + 1], gen.name) && live() > 0);
      for (int g = 0; g < 200; g++) step(px::GENERATIONS);
      for (int i = 0; i < N; i++) assert(cell[i] < gen.states);
      paint(px::GENERATIONS, f);
    }
    knobs.gen_rule = -1;
    {
      int seen = 0;
      for (int n = 0; n < 200; n++) seed(px::GENERATIONS), seen |= 1 << (int)(std::find_if(GEN_RULES, GEN_RULES + N_GEN_RULES, [](const GenRule &r) { return r.name == gen.name; }) - GEN_RULES);
      assert(seen == (1 << N_GEN_RULES) - 1); // left to itself it picks, and each gets its turn
    }
    knobs.gen_rule = 0, step(px::GENERATIONS), assert(!strcmp(gen.name, "Star Wars")); // the knob takes at the next generation, not the next start
    knobs.gen_rule = 3, knobs.gen_start = 0, knobs.gen_soup = 25, seed(px::GENERATIONS), assert(live() > N / 5 && live() < N * 3 / 10);
    knobs.gen_start = 1, seed(px::GENERATIONS);
    for (int i = 0; i < N; i++) assert(!cell[i] || (abs(i % W - W / 2) <= 20 && abs(i / W - H / 2) <= 20));
    knobs.gen_start = 2, seed(px::GENERATIONS), assert(live() >= 6 * 3 - 6 && live() <= 11 * 4);
    knobs.gen_start = -1, knobs.gen_rule = 1, seed(px::GENERATIONS), assert(live() > 500 && live() < 1100); // Bloomerang likes a patch
    knobs.gen_rule = N_GEN_RULES, knobs.gen_stays = knobs.gen_born = 0, knobs.gen_states = 2, clear(), knobs.gen_sparks = 10, step(px::GENERATIONS);
    assert(live() > 10 && live() <= 20 && live() % 2 == 0); // sparks come in pairs
    knobs = as_they_come;
    for (int b = 0; b < 32; b++) assert(guarded[b] == 0xA5 && guarded[px::BYTES + 32 + b] == 0xA5);

    // every automaton, half a minute each: stays inside the picture and stays alive
    for (int p = LIFE; p < px::N_PATTERNS; p++) {
      draw(px::BARS, 0, f, 200);
      for (uint32_t at = 0; at <= 30000; at += 50) {
        draw(p, at, f, 200);
        if (argc > 1 && (at == 0 || at == 1000 || at == 5000 || at == 15000 || at == 30000)) {
          const std::string name = std::string(argv[1]) + "/pattern" + std::to_string(p) + "_" + std::to_string(at) + ".ppm";
          FILE *out = fopen(name.c_str(), "wb");
          assert(out);
          fprintf(out, "P6 %d %d 255\n", W, H);
          fwrite(f, 1, px::BYTES, out);
          fclose(out);
        }
      }
      for (int k = 0; k < 32; k++) assert(guarded[k] == 0xA5 && guarded[px::BYTES + 32 + k] == 0xA5);
      int changed = 0, colours[3] = {};
      step(p);
      for (int i = 0; i < N; i++) changed += cell[i] != next[i], colours[cell[i] % 3]++;
      if (argc > 1) printf("pattern %d after 30 s: %d cells lit, %d changed in a generation\n", p, live(), changed);
      if (p == px::RPS || p == px::SPIRALS || p == px::BRAIN) assert(changed > N / 100); // these never rest
      if (p == px::RPS) assert(colours[0] > N / 10 && colours[1] > N / 10 && colours[2] > N / 10); // no colour has lost
      assert(live() > 0);
    }
  }

  { // ---- the controls: an encoder's two pins and a button's one, a thousand looks a second ----
    using namespace ctl;
    // the four states of a click, one way and the other: a click when the knob is back at rest, and not before
    const bool ONWARD[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}}; // A, B after each change (at rest both are high)
    Encoder e;
    // (a pin's level is taken once it has read the same Encoder::STEADY times running: `held` is a level that stays so long)
    const auto held = [](Encoder &knob, bool a, bool b, int per_click = 4) {
      int clicks = 0;
      for (int k = 0; k < Encoder::STEADY; k++) clicks += knob.sample(a, b, per_click);
      return clicks;
    };
    for (int turn = 0; turn < 3; turn++)
      for (int k = 0; k < 4; k++) assert(held(e, ONWARD[k][0], ONWARD[k][1]) == (k == 3));
    for (int turn = 0; turn < 3; turn++)
      for (int k = 2; k >= -1; k--) assert(held(e, ONWARD[(k + 4) % 4][0], ONWARD[(k + 4) % 4][1]) == -(k == -1));
    // a contact that chatters, a knob nudged half way and let go, and nothing happening at all: no click
    for (int n = 0; n < 50; n++) assert(!e.sample(1, n & 1));
    assert(!held(e, 1, 1) && !held(e, 1, 0) && !held(e, 0, 0) && !held(e, 1, 0) && !held(e, 1, 1) && !held(e, 1, 1));
    // a change missed while the knob flew past (two pins at once, as far as we saw): still that click, and none carried over.
    // (It is a hand-over, B's pulse and then A's: counted as A's begins, since 2026-12-19, and not again at rest.)
    assert(!held(e, 1, 0) && held(e, 0, 1) == 1 && !held(e, 1, 1) && !held(e, 1, 1));
    { // Kevin's drum: a pulse on B, then one on A (the other way A's first), hardly ever both low; it rests anywhere
      const auto stay = [](Encoder &knob, bool a, bool b, int readings) {
        int clicks = 0;
        while (readings-- > 0) clicks += knob.sample(a, b);
        return clicks;
      };
      for (int gap : {0, 1, 2, 4}) { // the readings of "both high" between the two pulses of a pair (recorded: 0 to 4, a fifth of a pulse at the most)
        Encoder drum;
        for (int turn = 0; turn < 5; turn++) // B's, the gap, A's: the click with A's pulse, none where it rests between two pairs
          assert(!stay(drum, 1, 0, 20) && !stay(drum, 1, 1, gap) && stay(drum, 0, 1, 20) == 1 && !stay(drum, 1, 1, 22));
        for (int turn = 0; turn < 5; turn++)
          assert(!stay(drum, 0, 1, 20) && !stay(drum, 1, 1, gap) && stay(drum, 1, 0, 20) == -1 && !stay(drum, 1, 1, 22));
        // on to A's pulse and back off it the way it came: one on, one back
        assert(!stay(drum, 1, 0, 20) && !stay(drum, 1, 1, gap) && stay(drum, 0, 1, 300) == 1 && !stay(drum, 1, 1, gap) && stay(drum, 1, 0, 20) == -1 && !stay(drum, 1, 1, 40));
      }
      Encoder drum; // the two a little low together instead (A's begins 2 readings before B's ends): the table's click, at rest
      for (int turn = 0; turn < 5; turn++) assert(!stay(drum, 1, 0, 14) && !stay(drum, 0, 0, 2) && !stay(drum, 0, 1, 12) && stay(drum, 1, 1, 15) == 1);
      // a long rest on A's pulse, then on over the gap between two pairs and B's pulse, both quick: no pair of those two
      // (A's and then B's would be a click back); the pair it then makes with the next A is the click
      Encoder rested;
      assert(!stay(rested, 0, 1, 300) && !stay(rested, 1, 1, 12) && !stay(rested, 1, 0, 10) && !stay(rested, 1, 1, 1) && stay(rested, 0, 1, 10) == 1);
      // the same line twice (turned back inside a gap): nothing
      assert(!stay(rested, 1, 1, 20) && !stay(rested, 0, 1, 20) && !stay(rested, 1, 1, 20) && !stay(rested, 0, 1, 20) && !stay(rested, 1, 1, 20));
    }
    // both contacts flickering in the middle of a click (one reading of "both high" while both are low): that click, once.
    // Read raw it was two (Kevin's drum, 2026-12-19: a line made 636 changes where 8 were real)
    assert(!held(e, 1, 0) && !held(e, 0, 0) && !e.sample(1, 1) && !held(e, 0, 0) && !held(e, 0, 1) && held(e, 1, 1) == 1);
    // any number of clicks either way, every change chattering as it comes: exactly that many
    uint32_t seed = 12345;
    const auto draw = [&seed](int n) { return (int)((seed = seed * 1664525u + 1013904223u) >> 16) % n; };
    for (int per_click : {4, 2, 1})
      for (int trial = 0; trial < 300; trial++) {
        Encoder knob;
        int at = 3, clicks = 0, wanted = 0; // at: where in ONWARD's round the pins are (3: at rest)
        for (int move = 0; move < 40; move++) {
          const int dir = draw(2) ? 1 : -1, steps = per_click * (1 + draw(3));
          wanted += dir * steps / per_click;
          for (int k = 0; k < steps; k++) {
            const int to = (at + dir + 4) % 4;
            for (int chatter = draw(4); chatter-- > 0;) clicks += knob.sample(ONWARD[to][0], ONWARD[to][1], per_click), clicks += knob.sample(ONWARD[at][0], ONWARD[at][1], per_click);
            clicks += held(knob, ONWARD[to][0], ONWARD[to][1], per_click), at = to;
          }
        }
        assert(clicks == wanted);
      }
    { // Kevin's drum as it is (2026-12-24): three legs and no common one, two of them joined at every detent (Floating)
      const auto stay = [](Floating &drum, int place, int readings) { // place: the pair joined, or Floating::NONE on the way between two
        int clicks = 0;
        while (readings-- > 0) clicks += drum.sample(place == Floating::A_C, place == Floating::B_C, place == Floating::A_B);
        return clicks;
      };
      for (int first = 0; first < 3; first++)
        for (int gap : {0, 1, 4}) { // wherever it lies at the start: no click for that; then one a detent, on and back, with nothing joined for `gap` readings between
          Floating drum;
          int place = first;
          assert(!stay(drum, place, 50));
          for (int k = 0; k < 7; k++) {
            place = (place + 1) % 3;
            assert(!stay(drum, Floating::NONE, gap) && stay(drum, place, 30) == 1);
          }
          for (int k = 0; k < 8; k++) {
            place = (place + 2) % 3;
            assert(!stay(drum, Floating::NONE, gap) && stay(drum, place, 30) == -1);
          }
          for (int k = 0; k < 6; k++) { // places as short as they may be
            place = (place + 1) % 3;
            assert(stay(drum, place, Floating::STEADY) == 1);
          }
        }
      Floating drum;
      // one reading of another place is nothing; nor is both lines low (the way between, like none); nor coming back to the place it left
      assert(!stay(drum, Floating::B_C, 20) && !stay(drum, Floating::A_C, 1) && !stay(drum, Floating::NONE, 5) && !drum.sample(true, true, false) && !drum.sample(true, true, true) && !stay(drum, Floating::B_C, 20));
      // ...and "joined" said while a line is low is that line's place, not A to B
      assert(drum.sample(true, false, true) == 0 && drum.sample(true, false, true) == 1 && drum.at == Floating::A_C);
      // its ceiling: a place missed altogether (A to C to B to C with A to B never read) is a step BACK, not two on
      assert(stay(drum, Floating::B_C, 5) == -1 && stay(drum, Floating::A_B, 5) == -1);
      // any number of detents either way, every contact flickering as it opens and as it closes: exactly that many
      for (int trial = 0; trial < 300; trial++) {
        Floating knob;
        int at = draw(3), clicks = stay(knob, at, 10), wanted = 0;
        for (int move = 0; move < 40; move++) {
          const int dir = draw(2) ? 1 : -1, steps = 1 + draw(5);
          wanted += dir * steps;
          for (int k = 0; k < steps; k++) {
            const int to = (at + dir + 3) % 3;
            for (int flicker = draw(4); flicker-- > 0;) clicks += stay(knob, at, 1 + draw(3)), clicks += stay(knob, Floating::NONE, 1 + draw(2));
            clicks += stay(knob, Floating::NONE, draw(5));
            for (int flicker = draw(4); flicker-- > 0;) clicks += stay(knob, to, 1 + draw(3)), clicks += stay(knob, Floating::NONE, 1 + draw(2));
            clicks += stay(knob, to, Floating::STEADY + draw(20)), at = to;
          }
        }
        assert(clicks == wanted);
      }
    }
    // a button: a press counts when it is let go; held, it is a hold, once, and no press after
    Button b;
    int presses = 0, holds = 0;
    const auto feed = [&](bool down, int ms) {
      for (; ms-- > 0;) {
        const Button::Event event = b.sample(down);
        presses += event == Button::PRESS, holds += event == Button::HOLD;
      }
    };
    for (int n = 0; n < 40; n++) feed(n & 1, 3); // chatter, never steady: nothing
    assert(!presses && !holds);
    feed(true, 60), assert(!presses), feed(false, 5), assert(!presses), feed(false, 5), assert(presses == 1 && !holds);
    for (int n = 0; n < 6; n++) feed(n & 1, 2);  // (bouncing on the way down, and on the way up)
    feed(true, 100);
    for (int n = 0; n < 6; n++) feed(!(n & 1), 2);
    feed(false, 30), assert(presses == 2 && !holds);
    feed(true, 699 + Button::STEADY_MS), assert(!holds), feed(true, 1), assert(holds == 1), feed(true, 3000), feed(false, 50);
    assert(presses == 2 && holds == 1);
    assert(boost(1000) == 1 && boost(40) == 2 && boost(20) == 6 && boost(5) == 16);
  }

  { // ---- the on-screen menu ----
    using namespace menu;
    using osd::State;
    std::vector<uint8_t> guarded(px::BYTES + 64, 0xA5), plain(px::BYTES);
    uint8_t *const f = guarded.data() + 32;
    const auto fences = [&] {
      for (int b = 0; b < 32; b++) assert(guarded[b] == 0xA5 && guarded[px::BYTES + 32 + b] == 0xA5);
    };
    const auto is = [&](int x, int y, osd::Rgb c) { return f[(y * px::W + x) * 3] == c.r && f[(y * px::W + x) * 3 + 1] == c.g && f[(y * px::W + x) * 3 + 2] == c.b; };
    knobs_to_default(), pattern = px::LIFE, speed = 600, level = 4096, potk = PotKnobs(), screenk = ScreenKnobs();
    for (Pot &pot : pots) pot = Pot();
    int items[N_ITEMS];
    // the letters: every one inside its 5 x 8, none blank but the space, and no two alike
    for (int a = 0; a < 95; a++) {
      int dots = 0;
      for (int r = 0; r < 8; r++) assert(osd::FONT[a][r] < 32), dots += osd::FONT[a][r] != 0;
      assert((dots == 0) == (a == 0));
      for (int b = 0; b < a; b++) assert(memcmp(osd::FONT[a], osd::FONT[b], 8));
    }
    // the list: pattern, level and speed, the pattern's own knobs, the general ones, the actions; nothing of the PANEL page's
    for (pattern = 0; pattern < px::N_PATTERNS; pattern++) {
      const int n = osd::list(items);
      assert(n >= 30 && n <= N_ITEMS && !strcmp(ITEMS[items[0]].name, "pattern") && !strcmp(ITEMS[items[1]].name, "level") && !strcmp(ITEMS[items[2]].name, "speed"));
      assert(!strcmp(ITEMS[items[n - 1]].name, "save settings") && !strcmp(ITEMS[items[n - 2]].name, "load preset"));
      int own = 0;
      for (int k = 0; k < n; k++) {
        const Item &it = ITEMS[items[k]];
        assert(it.too || it.pages & GENERAL || it.pages >> pattern & 1);
        assert(!it.confirm && strcmp(it.name, "current gain") && strcmp(it.name, "CTRL") && strcmp(it.name, "factory defaults") && strcmp(it.name, "all outputs on"));
        own += it.own;
        for (int j = 0; j < k; j++) assert(items[j] != items[k]);
      }
      for (int i = 0; i < N_ITEMS; i++) // and all of the two knob pages is on it
        if (ITEMS[i].pages & GENERAL || ITEMS[i].pages >> pattern & 1) assert(std::count(items, items + n, i) == 1);
      assert(own == (pattern >= px::PLASMA && pattern != px::USB_VIDEO && pattern != px::SAVED_IMAGE));
    }
    // closed: turning goes through the show patterns, either way, with the name up for two seconds; nothing else shows
    pattern = px::LIFE;
    State s;
    assert(!osd::visible(s, 1000) && osd::look(s, 1000) == 0);
    assert(osd::turn(s, 1, 1, 1000).fx == FX_FRAME && pattern == px::RPS && !s.open && osd::visible(s, 1000) && osd::visible(s, 2999) && !osd::visible(s, 3000));
    assert(osd::turn(s, -2, -2, 5000).fx == FX_FRAME && pattern == px::GENERATIONS); // (no picture stored: "saved image" is not a stop)
    s.picture = true, osd::turn(s, 1, 1, 5000), assert(pattern == px::SAVED_IMAGE), osd::turn(s, 1, 1, 5000), assert(pattern == px::LIFE);
    osd::turn(s, 3 * (int)sizeof px::SHOW + 2, 0, 5000), assert(pattern == px::SPIRALS);
    pattern = px::CHIP_TEST, osd::turn(s, 1, 1, 5000), assert(pattern == px::LIFE); // from a pattern that is no stop: the first
    pattern = px::PLASMA, osd::turn(s, -1, -1, 5000), assert(pattern == px::LIFE);
    // the name's strip: along the bottom, the picture above it untouched
    ca::rng = 5, ca::seed(px::LIFE), ca::showing = px::LIFE, ca::paint(px::LIFE, plain.data());
    memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 5100), fences();
    assert(!memcmp(f, plain.data(), (px::H - osd::TOAST_TALL) * px::W * 3) && is(0, px::H - osd::TOAST_TALL, osd::EDGE) && is(0, px::H - 1, osd::BLACK));
    {
      int lit = 0;
      for (int y = px::H - osd::TOAST_TALL + 1; y < px::H; y++)
        for (int x = 0; x < px::W; x++) assert(is(x, y, osd::BLACK) || is(x, y, osd::TITLE)), lit += is(x, y, osd::TITLE);
      assert(lit > 30 && lit < 100); // "life"
    }
    memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 9000), assert(!memcmp(f, plain.data(), px::BYTES)); // its time up: nothing drawn
    // pressing opens the menu: a box along the bottom, the selected item's row a bar across it
    assert(osd::press(s, 9000).act == ACT_NONE && s.open && !s.held && osd::visible(s, 9000) && !strcmp(ITEMS[s.cur].name, "pattern"));
    memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 9000), fences();
    const int box = px::H - osd::TALL, bar = box + 3 + 2 * osd::LINE - 1;
    assert(!memcmp(f, plain.data(), box * px::W * 3) && is(0, box, osd::EDGE) && is(0, box + 1, osd::BLACK));
    assert(is(0, bar, osd::BAR) && is(px::W - 1, bar + osd::LINE - 1, osd::BAR) && is(0, bar - 1, osd::BLACK) && is(0, bar + osd::LINE, osd::BLACK));
    screenk.place = 1, memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 9000), fences();
    assert(!memcmp(f + osd::TALL * px::W * 3, plain.data() + osd::TALL * px::W * 3, (px::H - osd::TALL) * px::W * 3) && is(0, osd::TALL - 1, osd::EDGE) && is(0, 0, osd::BLACK));
    screenk.place = 0;
    // turning moves through the list, round and round
    const int n = osd::list(items);
    osd::turn(s, 1, 1, 9000), assert(!strcmp(ITEMS[s.cur].name, "level") && pattern == px::LIFE);
    osd::turn(s, -2, -2, 9000), assert(!strcmp(ITEMS[s.cur].name, "save settings"));
    osd::turn(s, 1, 99, 9000), assert(!strcmp(ITEMS[s.cur].name, "pattern")); // (hurrying does not skip items)
    osd::turn(s, 2 * n + 2, 0, 9000), assert(!strcmp(ITEMS[s.cur].name, "speed"));
    // held, an item is what turning changes; an amount stops at its ends
    assert(osd::press(s, 9000).act == ACT_NONE && s.held && s.open);
    osd::turn(s, 1, 1, 9000), assert(speed == 1000 && !strcmp(ITEMS[s.cur].name, "speed"));
    osd::turn(s, 40, 400, 9000), assert(speed == 100000), osd::turn(s, -60, -600, 9000), assert(speed == 0), osd::turn(s, 9, 9, 9000), assert(speed == 500), speed = 600;
    memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 9000), fences();
    assert(is(px::W - 3, bar, osd::HELD) && is(0, bar, osd::BAR)); // its value on a bright block
    assert(osd::press(s, 9000).act == ACT_NONE && !s.held);
    // brightness by hand: a quarter up and a fifth down a click, and no higher than the pot would take it
    osd::turn(s, -1, -1, 9000), osd::press(s, 9000), assert(!strcmp(ITEMS[s.cur].name, "level") && s.held);
    assert(osd::turn(s, 1, 16, 9000).fx == FX_FRAME && level == 5120 && osd::turn(s, -1, -16, 9000).fx == FX_FRAME && level == 4096);
    osd::turn(s, 200, 3200, 9000), assert(level == 32768 && potk.level_top == 32768);
    osd::turn(s, -200, -3200, 9000), assert(level == 16);
    level = 50000, osd::turn(s, 5, 5, 9000), assert(level == 50000), osd::turn(s, -1, -1, 9000), assert(level == 40000); // set higher from the terminal: it comes down, not up
    potk.level_top = 65535, osd::turn(s, 50, 50, 9000), assert(level == 65535), potk.level_top = 32768, level = 4096;
    osd::press(s, 9000);
    // the pattern, held: every pattern but the two the menu cannot be drawn over; and the list follows the pattern
    osd::turn(s, -1, -1, 9000), osd::press(s, 9000), assert(!strcmp(ITEMS[s.cur].name, "pattern") && s.held);
    for (int seen = 0, k = 0; k < px::N_PATTERNS - 2; k++) {
      osd::turn(s, 1, 1, 9000);
      assert(!osd::blind(pattern) && !(seen >> pattern & 1) && s.held && !strcmp(ITEMS[s.cur].name, "pattern"));
      seen |= 1 << pattern;
    }
    assert(pattern == px::LIFE), osd::turn(s, -1, -1, 9000), assert(pattern == px::SAVED_IMAGE), osd::turn(s, -7, -7, 9000), assert(pattern == px::GENERATIONS);
    osd::press(s, 9000), osd::turn(s, 3, 3, 9000), assert(!strcmp(ITEMS[s.cur].name, "gen rule") && !strcmp(osd::group_of(s.cur), "GEN"));
    // a list of words goes round; a long run of numbers takes the hurried clicks; 1, 2, 5 items step as they do at the terminal
    osd::press(s, 9000), osd::turn(s, -1, -1, 9000), assert(ca::knobs.gen_rule == ca::N_GEN_RULES), osd::turn(s, 2, 2, 9000), assert(ca::knobs.gen_rule == 0);
    osd::press(s, 9000), osd::turn(s, 6, 6, 9000), osd::press(s, 9000), assert(!strcmp(ITEMS[s.cur].name, "gen sparks"));
    osd::turn(s, 1, 16, 9000), assert(ca::knobs.gen_sparks == 16), osd::turn(s, 3, 3, 9000), assert(ca::knobs.gen_sparks == 19);
    osd::turn(s, 5, 30000, 9000), assert(ca::knobs.gen_sparks == 5000), osd::turn(s, -1, -30000, 9000), assert(ca::knobs.gen_sparks == 0);
    osd::press(s, 9000), osd::turn(s, 2, 2, 9000), osd::press(s, 9000), assert(!strcmp(ITEMS[s.cur].name, "restart after"));
    osd::turn(s, 1, 16, 9000), assert(ca::knobs.restart_after == 20000), osd::turn(s, -2, -2, 9000), assert(ca::knobs.restart_after == 5000);
    osd::turn(s, -40, -40, 9000), assert(ca::knobs.restart_after == 0), osd::turn(s, -1, -1, 9000), assert(ca::knobs.restart_after == 0); // "never", and no further
    // an action is done by pressing it; nothing is held
    osd::press(s, 9000);
    while (strcmp(ITEMS[s.cur].name, "start afresh")) osd::turn(s, 1, 1, 9000);
    assert(osd::press(s, 9000).act == ACT_AFRESH && !s.held && s.open);
    osd::turn(s, 3, 3, 9000), assert(osd::press(s, 9000).act == ACT_PRESET_SAVE), osd::turn(s, 1, 1, 9000), assert(osd::press(s, 9000).act == ACT_PRESET_LOAD);
    preset_top = 9; // (eight kept, say, and the free one after them)
    osd::turn(s, -2, -2, 9000), osd::press(s, 9000), osd::turn(s, 2, 2, 9000), assert(preset_slot == 3 && s.held), osd::turn(s, -3, -3, 9000), assert(preset_slot == 9);
    osd::turn(s, 1, 16, 9000), assert(preset_slot == 1), osd::turn(s, -1, -16, 9000), assert(preset_slot == 9); // round, a click at a time however fast the spin
    preset_top = 300, osd::turn(s, 1, 1, 9000), assert(preset_slot == 10), osd::turn(s, 10, 160, 9000), assert(preset_slot == 20), preset_slot = 9, preset_top = 9;
    // back: lets go, then closes. Push and hold closes from anywhere
    osd::back(s, 9000), assert(s.open && !s.held), osd::back(s, 9000), assert(!s.open && !osd::visible(s, 9000));
    osd::press(s, 9000), assert(s.open && !strcmp(ITEMS[s.cur].name, "preset")), osd::press(s, 9000), osd::close(s), assert(!s.open && !s.held);
    // the second encoder: the selected item changed without being held, and put back by its push. Not brightness
    osd::press(s, 9000);
    while (strcmp(ITEMS[s.cur].name, "gen soup %")) osd::turn(s, -1, -1, 9000);
    assert(osd::turn_value(s, 5, 5, 9000).fx == FX_PAINT && ca::knobs.gen_soup == 30 && !s.held && osd::press_value(s, 9000).fx == FX_PAINT && ca::knobs.gen_soup == 25);
    while (strcmp(ITEMS[s.cur].name, "level")) osd::turn(s, -1, -1, 9000);
    level = 8000, assert(osd::press_value(s, 9000).fx == 0 && level == 8000), osd::turn_value(s, -1, -1, 9000), assert(level == 6400), level = 4096;
    osd::close(s), assert(osd::turn_value(s, 5, 5, 9000).fx == 0 && osd::press_value(s, 9000).fx == 0); // (menu closed: it does nothing)
    // left alone, the menu closes itself; "stays" keeps it
    osd::press(s, 20000), osd::tick(s, 39999), assert(s.open), osd::tick(s, 40000), assert(!s.open);
    osd::press(s, 50000), osd::turn(s, 1, 1, 65000), osd::tick(s, 84999), assert(s.open), osd::tick(s, 85000), assert(!s.open); // (any touch starts the wait again)
    screenk.timeout_s = 0, osd::press(s, 90000), osd::tick(s, 4000000000u), assert(s.open), screenk.timeout_s = 20;
    // a word about what was done, in the title's place for a moment
    osd::say(s, 100000, "preset 3 saved"), assert(osd::saying(s, 100000) && osd::saying(s, 102499) && !osd::saying(s, 102500));
    // look(): another number whenever the menu would be drawn differently, the same while it would not
    {
      s.used = 100000;
      const uint32_t before = osd::look(s, 100100);
      assert(before && osd::look(s, 100200) == before && osd::look(s, 103000) != before); // the word has gone
      const uint32_t still = osd::look(s, 103000);
      osd::turn(s, 1, 1, 103000), assert(osd::look(s, 103000) != still);
      const uint32_t moved = osd::look(s, 103000);
      set(ITEMS[s.cur], get(ITEMS[s.cur]) + 1), assert(osd::look(s, 103000) != moved); // a value changed from elsewhere (the terminal, a pot)
      const uint32_t changed = osd::look(s, 103000);
      screenk.place = 1, assert(osd::look(s, 103000) != changed), screenk.place = 0;
      osd::press(s, 103000), assert(osd::look(s, 103000) != changed), osd::close(s), assert(osd::look(s, 103000) == 0);
    }
    // the two patterns it cannot be drawn over: pressing does nothing, turning leaves them
    for (int p : {(int)px::CHIP_TEST, (int)px::USB_VIDEO}) {
      pattern = p, s = State();
      assert(osd::press(s, 1000).act == ACT_NONE && !s.open && !osd::visible(s, 1000));
      s.open = true, memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 1000), assert(!memcmp(f, plain.data(), px::BYTES) && osd::look(s, 1000) == 0);
      osd::turn(s, 1, 1, 1000), assert(pattern == px::LIFE && !s.open);
    }
    // every item of every pattern's list, drawn, changed each way and drawn again: nothing outside the box, and every value in its range
    knobs_to_default(), level = 4096, speed = 600;
    for (int p = 0; p < px::N_PATTERNS; p++) {
      if (osd::blind(p)) continue;
      pattern = p, s = State(), osd::press(s, 0);
      const int count = osd::list(items);
      for (int k = 0; k < count; k++, osd::turn(s, 1, 1, 0)) {
        const Item &it = ITEMS[s.cur];
        assert(s.cur == items[k]);
        for (int go = 0; go < 4; go++) {
          memcpy(f, plain.data(), px::BYTES), osd::draw(s, f, 0), fences();
          assert(!memcmp(f, plain.data(), box * px::W * 3));
          if (it.kind == K_ACTION || it.val == &pattern) continue;
          const int was = get(it);
          osd::press(s, 0), assert(s.held), osd::turn(s, go & 1 ? -7 : 7, go & 2 ? 5000000 : 7, 0), osd::press(s, 0);
          assert(get(it) >= it.lo && get(it) <= hi_of(it) && (!it.least || get(it) == it.lo || get(it) >= it.least));
          osd::turn_value(s, go & 1 ? 3 : -3, go & 1 ? 3 : -3, 0), osd::press_value(s, 0);
          assert(it.val == &level || get(it) == default_of(it, now_kind()));
          store(it, was, now_kind());
        }
      }
      assert(s.cur == items[0]);
    }
    assert(level <= 32768);
    knobs_to_default(), level = 4096, speed = 600, pattern = 0, preset_slot = 1;
  }

  puts("ok");
}
