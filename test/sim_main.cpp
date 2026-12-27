// main.cpp itself, run on the computer against a stand-in board (test/sim/Arduino.h): the
// part check_encode.cpp cannot reach. Keys go in and pages come out of a serial port that is
// two queues; the flash is a file, so one run can be the restart of another; the ADC has a
// pot that the test slides. What it cannot say anything about: the panel, timing, the two
// cores running at once.
//   c++ -std=c++17 -O1 -Wno-format -Itest/sim -Isrc test/sim_main.cpp -o /tmp/hubba_sim && /tmp/hubba_sim
// (-Wno-format: main.cpp prints uint32_t with %lu, which is right on the board and not here.)
// With an argument, "look", it prints some pages as the terminal would show them.
#include "Arduino.h"

#include "../src/main.cpp"

#include <algorithm>
#include <cassert>
#include <fstream>
#include <sys/wait.h>
#include <vector>
#include <unistd.h>

static void spin(int loops) {
  for (int i = 0; i < loops; i++) loop(), loop1();
}
static void wait_ms(uint32_t ms) { // of the stand-in clock
  for (const uint32_t until = sim::ms + ms; (int32_t)(until - sim::ms) > 0;) loop(), loop1();
}
static std::string take() {
  std::string s;
  return s.swap(sim::from_board), s;
}
static std::string plain(const std::string &page) { // without the colour and cursor codes
  std::string out;
  for (size_t k = 0; k < page.size(); k++) {
    if (page[k] == 0x1b) {
      while (k + 1 < page.size() && !isalpha((unsigned char)page[++k])) {}
    } else if (page[k] != '\r') out += page[k];
  }
  return out;
}
static int pages(const std::string &out) { // how many times the page was drawn
  int n = 0;
  for (size_t at = 0; (at = out.find("\x1b[H", at)) != std::string::npos; at++) n++;
  return n;
}
static void keys(const std::string &k) {
  for (char c : k) sim::to_board.push_back((uint8_t)c);
  spin(3);
}
static bool host(const std::string &line, std::string *text = nullptr) { // a command from the computer; true if it was taken
  take();
  sim::to_board.push_back(3);
  for (char c : line) sim::to_board.push_back((uint8_t)c);
  sim::to_board.push_back('\n');
  spin(3);
  const std::string out = take();
  assert(!out.empty() && (out.back() == 0x06 || out.back() == 0x15));
  if (text) *text = out.substr(0, out.size() - 1);
  return out.back() == 0x06;
}
static bool has(const std::string &text, const char *what) { return text.find(what) != std::string::npos; }

static void load_flash(const char *path) {
  memset(sim::eeprom, 0xFF, sizeof sim::eeprom);
  std::ifstream in(path, std::ios::binary);
  if (!in) return;
  in.read((char *)sim::eeprom, sizeof sim::eeprom);
  for (std::string name, size; std::getline(in, name) && std::getline(in, size);) {
    std::string body(std::stoul(size), 0);
    in.read(body.data(), body.size());
    sim::files[name] = body;
  }
}
static void save_flash(const char *path) {
  std::ofstream out(path, std::ios::binary);
  out.write((const char *)sim::eeprom, sizeof sim::eeprom);
  for (const auto &[name, body] : sim::files) out << name << "\n" << body.size() << "\n" << body;
}

// For "is everything kept?": every item that has a value, each with one that is not its
// default (the one an arrow key away). Not the two that are whole registers, of which other
// items are fields; nor the pot's stand-in, which would go and set things.
struct Want {
  const menu::Item *it;
  int kind, v;
};
static std::vector<Want> wants() {
  std::vector<Want> all;
  for (const menu::Item &it : menu::ITEMS) {
    if (it.kind == menu::K_ACTION || !it.val || it.confirm || !strcmp(it.name, "reg2 raw") || !strcmp(it.name, "reg3 raw") || !strcmp(it.name, "pot override")) continue;
    for (int kind = 0; kind < (it.per_kind ? ca::N_KINDS : 1); kind++) {
      const int d = menu::default_of(it, kind);
      const auto in = [&](int v) { return v < it.lo ? it.lo : v > menu::hi_of(it) ? menu::hi_of(it) : v; };
      int v = in(menu::step(it, d, 1));
      if (v == d) v = in(menu::step(it, d, -1));
      all.push_back({&it, kind, v});
    }
  }
  return all;
}
static std::string line_of(const Want &w) { // as the computer would send it
  char value[24];
  menu::text(*w.it, w.v, value, sizeof value);
  return std::string(w.it->name) + (w.it->per_kind ? std::string("@") + PATTERNS[w.kind ? px::PATCHWORK + w.kind - 1 : px::SPIRALS] : "") + "=" + value;
}

// One start of the board, from the flash in that file, and what is done to it. Each is a
// process of its own: the firmware keeps its state in statics, as firmware does.
static int run(const std::string &scenario, const char *flash) {
  load_flash(flash);

  if (scenario == "slots") { // a board with presets an older build left, when there were nine and any could be the first used
    sim::files["/preset2"] = "pattern=life\nspeed=30.0\nlife sparks=2\n", sim::files["/preset7"] = "pattern=forest fire\nspeed=12.0\n";
    sim::files["/preset"] = "x", sim::files["/preset9x"] = "x", sim::files["/presets"] = "x"; // (and things that are not presets)
  }

  if (scenario == "legacy") { // a board as the build before this one left it: its settings block, its /pot file
    struct { uint32_t signature; int values[menu::MAX_PERSIST]; } block{};
    block.signature = 0x4ED7081F;
    int n = 0;
    for (const menu::Item &it : menu::ITEMS)
      if (menu::persisted(it, 1))
        block.values[n++] = !strcmp(it.name, "speed") ? 45 : !strcmp(it.name, "boot cycle") ? 0 : !strcmp(it.name, "pattern") ? px::SPIRALS :
                            !strcmp(it.name, "level") ? 2222 : *it.val;
    assert(n == 25 && sizeof block == 140);
    memcpy(sim::eeprom, &block, sizeof block);
    sim::files["/pot"] = std::string(1, 9), sim::files["/starts"] = std::string(1, 3);
  }

  sim::serial_open = false;
  setup();
  spin(50);
  assert(take().empty() && !*problem); // nobody listening: nothing said, and the panel side started without complaint

  if (scenario == "controls") { // the on-screen menu: from the pins of an encoder and buttons, and from the keys that stand in for them
    osd::State &menu_now = osd::now;
    const auto at = [](int x, int y, osd::Rgb c) { return fb[(y * px::W + x) * 3] == c.r && fb[(y * px::W + x) * 3 + 1] == c.g && fb[(y * px::W + x) * 3 + 2] == c.b; };
    const int box = px::H - osd::TALL, strip = px::H - osd::TOAST_TALL, bar = box + 3 + 2 * osd::LINE - 1;
    const auto pin = [](int gp, bool high) { sim::pins = high ? sim::pins | 1u << gp : sim::pins & ~(1u << gp); };
    // (sim::pass is the clock going by with the pins looked at each millisecond, as the timer does it on the
    // board; the main loop gets its turn after. A turn of the loop is many milliseconds of this clock.)
    const auto click = [&](int a, int b, int dir, int gap_ms = 3, bool then_loop = true) { // one click of an encoder on pins a and b: its four changes
      static const bool ONWARD[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};
      for (int k = 0; k < 4; k++) {
        const bool *const to = ONWARD[dir > 0 ? k : (6 - k) % 4];
        pin(a, to[0]), pin(b, to[1]), sim::pass(gap_ms);
      }
      if (then_loop) spin(2);
    };
    const auto push = [&](int gp, int ms = 60) { pin(gp, false), sim::pass(ms), pin(gp, true), sim::pass(30), spin(2); };
    const auto item = [&] { return std::string(menu::ITEMS[menu_now.cur].name); };
    std::string text, out;
    sim::serial_open = true, spin(2), take();
    assert(pattern == px::LIFE && !menu_now.open && !osd::visible(menu_now, millis()));
    // nothing wired: every pin reads high, and nothing has been seen
    assert(host("controls", &text) && has(text, "GP14 encoder A      high (open)") && has(text, "GP21 encoder 2 push high (open)") && has(text, "clicks seen since the start: 0, presses: 0"));
    // the encoder, menu closed: the next show pattern, and its name in a strip along the bottom for two seconds
    click(14, 15, 1), wait_ms(100);
    assert(pattern == px::RPS && !menu_now.open && osd::visible(menu_now, millis()) && at(0, strip, osd::EDGE) && at(0, px::H - 1, osd::BLACK));
    click(14, 15, -1), click(14, 15, -1), wait_ms(100), assert(pattern == px::GENERATIONS && at(0, strip, osd::EDGE));
    wait_ms(2500), assert(!osd::visible(menu_now, millis()) && !at(0, strip, osd::EDGE)); // gone, and the picture drawn again where it was
    click(14, 15, 1), wait_ms(50), assert(pattern == px::LIFE);
    // a contact that chatters, on the encoder and on the push: nothing
    for (int n = 0; n < 40; n++) pin(14, n & 1), sim::pass(2);
    for (int n = 0; n < 40; n++) pin(16, n & 1), sim::pass(3);
    pin(14, true), pin(16, true), wait_ms(100), assert(pattern == px::LIFE && !menu_now.open);
    // its push: the menu, a box along the bottom with the selected item on a bar
    wait_ms(2500), push(16), wait_ms(100);
    assert(menu_now.open && item() == "pattern" && at(0, box, osd::EDGE) && at(0, bar, osd::BAR) && at(0, box + 1, osd::BLACK));
    click(14, 15, 1), click(14, 15, 1), wait_ms(50), assert(item() == "speed" && pattern == px::LIFE && speed == 600);
    push(16), assert(menu_now.held), click(14, 15, 1), wait_ms(50), assert(speed == 1000 && at(px::W - 3, bar, osd::HELD));
    click(14, 15, -1), click(14, 15, -1), wait_ms(50), assert(speed == 200);
    push(16), assert(!menu_now.held && menu_now.open && speed == 200);
    // the back button lets go, then closes; push and hold closes from anywhere
    push(16), push(17), assert(menu_now.open && !menu_now.held), push(17), wait_ms(100), assert(!menu_now.open && !at(0, box, osd::EDGE));
    push(16), push(16), assert(menu_now.open && menu_now.held), push(16, 900), wait_ms(100), assert(!menu_now.open && !menu_now.held && speed == 200);
    // the next button: the next show pattern
    push(18), wait_ms(50), assert(pattern == px::RPS && osd::visible(menu_now, millis()));
    // the second encoder changes the selected item without its being held; its push puts it back
    push(16), assert(menu_now.open && item() == "speed");
    click(19, 20, 1), wait_ms(50), assert(speed == 500 && !menu_now.held), push(21), wait_ms(50), assert(speed == 600);
    // an encoder with two changes to a click: the "encoder steps" item
    assert(host("encoder steps=2") && menu::screenk.enc_steps == 2);
    pin(15, false), sim::pass(3), pin(14, false), sim::pass(3), spin(2), assert(item() == "rps colours"); // half the round: a click
    pin(15, true), sim::pass(3), pin(14, true), sim::pass(3), spin(2), assert(item() == "rps seeds");     // and the other half: another
    assert(host("encoder steps=4"));
    // spun fast, a long run of numbers goes by faster than a click at a time; a list of words does not
    while (item() != "rps seeds") click(14, 15, 1);
    push(16), assert(menu_now.held && ca::knobs.rps_seeds == 4);
    for (int n = 0; n < 5; n++) click(14, 15, 1, 40, false);
    spin(2), assert(ca::knobs.rps_seeds == 9); // slowly, a click in 160 ms: one each
    for (int n = 0; n < 5; n++) click(14, 15, 1, 2, false);
    spin(2), assert(ca::knobs.rps_seeds == 9 + 1 + 4 * 16), push(16); // spun, a click in 8 ms: sixteen each after the first
    assert(host("controls", &text) && !has(text, "since the start: 0") && has(text, "GP16 encoder push   high (open)"));
    pin(17, false), sim::pass(3), assert(host("controls", &text) && has(text, "GP17 back           low (closed to ground)")), pin(17, true), sim::pass(3);
    // left alone it closes: "menu timeout", 20 s
    push(16), assert(menu_now.open), wait_ms(19000), assert(menu_now.open), wait_ms(1500), assert(!menu_now.open && !at(0, box, osd::EDGE));

    // the keys: j k a click, J K ten, l the push, L push and hold, h back; u i o the second encoder
    take(), keys("l"), assert(menu_now.open && item() == "rps seeds");
    out = plain(take());
    assert(pages(out) || has(out, "RPS")); // (somebody is at the terminal: its page is drawn again too)
    keys("K"), keys("K"), keys("j"), assert(item() != "rps seeds");
    while (item() != "speed") keys("k");
    keys("l"), keys("j"), assert(speed == 1000 && menu_now.held), keys("h"), assert(!menu_now.held && menu_now.open);
    assert(has(plain(take()), "100.0 gen/s"));
    keys("i"), assert(speed == 2000), keys("u"), keys("u"), assert(speed == 500), keys("o"), assert(speed == 600);
    keys("L"), assert(!menu_now.open), keys("l"), keys("h"), assert(!menu_now.open);
    // brightness by hand stops where the pot would
    assert(level == 4096), keys("l"), keys("k"), assert(item() == "level"), keys("l");
    for (int n = 0; n < 5; n++) keys("J");
    assert(level == 32768), keys("K"), keys("K"), keys("K"), keys("K"), assert(level == 16);
    assert(host("level=4096")), keys("L");
    // an action: a preset saved from the panel, with a word in the menu's title to say so
    keys("l");
    while (item() != "save preset") keys("j");
    keys("l"), assert(sim::files.count("/preset1") && has(sim::files["/preset1"], "pattern=RPS turf war") && !strcmp(menu_now.said, "preset 1 saved") && osd::saying(menu_now, millis()));
    keys("k"), keys("l"), keys("j"), assert(item() == "preset" && menu::preset_slot == 2), keys("l"), keys("j"), keys("j"), assert(item() == "load preset");
    keys("l"), assert(!strcmp(menu_now.said, "preset 2 is empty") && pattern == px::RPS);
    keys("k"), keys("k"), keys("l"), keys("k"), keys("l"), assert(menu::preset_slot == 1), keys("j"), keys("j");
    assert(host("pattern=life") && host("rps seeds=4")), keys("l"), wait_ms(50);
    assert(pattern == px::RPS && ca::knobs.rps_seeds > 29 && !strcmp(menu_now.said, "preset 1 loaded") && item() == "load preset"); // the pattern's list changed under it: the selection is still there
    keys("L"), assert(host("defaults"));
    // a slow pattern does not make the menu wait for its next generation, and a still one is drawn again as the menu comes and goes
    assert(host("speed=0.1")), wait_ms(300), keys("l"), wait_ms(60), assert(at(0, box, osd::EDGE) && at(0, bar, osd::BAR));
    keys("h"), wait_ms(60), assert(!at(0, box, osd::EDGE)), assert(host("speed=60"));
    assert(host("pattern=orientation")), wait_ms(50), assert(at(0, px::H - 1, osd::BRIGHT)); // (its white border)
    keys("l"), wait_ms(50), assert(at(0, px::H - 1, osd::BLACK) && at(0, box, osd::EDGE) && item() == "load preset"); // (where it was left)
    keys("j"), wait_ms(50), assert(item() == "save settings" && at(0, bar, osd::BAR));
    keys("L"), wait_ms(50), assert(at(0, px::H - 1, osd::BRIGHT) && at(0, box, osd::BRIGHT));
    assert(host("pattern=spirals") && host("data rate=100")), wait_ms(100); // too slow a link to animate: the automaton holds still
    keys("l"), wait_ms(50), assert(at(0, box, osd::EDGE)), keys("L"), wait_ms(50), assert(!at(0, box, osd::EDGE) && !at(0, px::H - 1, osd::BLACK));
    assert(host("data rate=20000"));
    // the chip test has no picture to draw a menu over: the push does nothing there, and a turn leaves it
    assert(host("pattern=chip test")), keys("l"), assert(!menu_now.open && pattern == px::CHIP_TEST), click(14, 15, 1), wait_ms(50), assert(pattern == px::LIFE);
    // the menu's own place: along the top
    assert(host("menu place=top")), wait_ms(2500), keys("l"), wait_ms(60);
    assert(at(0, osd::TALL - 1, osd::EDGE) && at(0, 0, osd::BLACK) && !at(0, box, osd::EDGE));
    // what the computer reads back of the picture has the menu in it, as the panel does
    take(), sim::to_board.push_back(4), spin(3);
    out = take();
    assert(out.size() == 3 + px::BYTES && !out.compare(0, 3, "HFB") && (uint8_t)out[3 + (osd::TALL - 1) * px::W * 3] == osd::EDGE.r && !out[3] && !out[4] && !out[5]);
    assert(!*problem);
    return 0;
  }

  if (scenario == "keep") { // everything set to something else, and saved...
    sim::serial_open = true, spin(2), take();
    const std::vector<Want> all = wants();
    std::string text;
    for (const Want &w : all)
      if (!host(line_of(w)) || menu::get(*w.it, w.kind) != w.v) return printf("not set: %s\n", line_of(w).c_str()), 1;
    assert(all.size() > 220 && speed == 1000 && level != 4096 && boot_cycle == 0 && pattern == px::ORIENTATION); // (the pattern too: one on from the chip test)
    assert(host("save", &text) && has(text, "Saved and checked: speed 100.0, level ") && has(text, " knobs changed.") && !*problem);
    return save_flash(flash), 0;
  }
  if (scenario == "kept") { // ...and the board started again: is all of it back? And then through a preset?
    const std::vector<Want> all = wants();
    int back = 0, nowhere = 0;
    for (const Want &w : all) {
      if (!menu::persisted(*w.it) && !(w.it->pages && !w.it->unkept)) { // the two that are meant to start afresh: the frozen row address, and which preset is picked
        nowhere++;
        continue;
      }
      if (menu::get(*w.it, w.kind) != w.v) return printf("lost over a restart: %s (it is %d)\n", line_of(w).c_str(), menu::get(*w.it, w.kind)), 1;
      back++;
    }
    assert(nowhere == 2 && back == (int)all.size() - 2 && speed == 1000 && pattern == px::ORIENTATION);
    sim::serial_open = true, spin(2), take();
    // a preset: every knob of the picture, the pattern and the speed; kept, all put back to default, loaded
    std::string text;
    assert(host("preset save new", &text) && has(text, "Preset 1 saved, checked: orientation, speed 100.0, ") && menu::preset_top == 2);
    assert(host("defaults") && host("speed=60") && host("pattern=life"));
    for (const Want &w : all)
      if (menu::in_preset(*w.it)) assert(menu::get(*w.it, w.kind) == menu::default_of(*w.it, w.kind));
    assert(host("preset load 1", &text) && has(text, "Preset 1 loaded: orientation, speed 100.0."));
    int picture = 0;
    for (const Want &w : all) {
      if (!menu::in_preset(*w.it)) continue;
      if (menu::get(*w.it, w.kind) != w.v) return printf("lost in a preset: %s (it is %d)\n", line_of(w).c_str(), menu::get(*w.it, w.kind)), 1;
      picture++;
    }
    assert(picture > 170 && speed == 1000 && pattern == px::ORIENTATION);

    // a flash that takes nothing, and says nothing: the save finds out by reading back, and says so
    sim::flash_dead = true;
    assert(host("speed=7") && !host("save", &text) && has(text, "The settings did not read back off the flash as they were written."));
    keys("\t"), take(), keys("\x1b[A"); // (GENERAL's first page; one up from its top is "knobs to default", its last)
    while (strcmp(menu::ITEMS[ui.cur].name, "save settings")) keys("\t"), keys("\x1b[A");
    take(), keys("\r");
    text = plain(take());
    assert(has(text, "The settings did not read back off the flash as they were written.") && !has(text, "Saved and checked"));
    assert(!host("preset save new", &text) && has(text, "The preset was written, but does not read back the same.") && menu::preset_top == 2 && !sim::files.count("/preset2"));
    // one that takes it wrong: the block is right this time, the files are not
    sim::flash_dead = false, sim::flash_slips = true;
    assert(!host("save", &text) && has(text, "The knobs were written, but do not read back the same."));
    assert(!host("preset save 1", &text) && has(text, "does not read back the same") && !sim::files.count("/preset1")); // (what was there is gone: an empty slot, not a wrong picture)
    sim::flash_slips = false;
    assert(host("save", &text) && has(text, "Saved and checked: speed 7.0, level ") && host("preset save 1", &text) && has(text, "speed 7.0"));
    return 0;
  }

  if (scenario == "slots") { // presets: as many as there is room for, and always a free one at the end
    sim::serial_open = true, spin(2), take();
    std::string text, out;
    const auto unix_lines = [](std::string text) { return text.erase(std::remove(text.begin(), text.end(), '\r'), text.end()), text; };
    // what the older build left: 2 and 7. The numbers go to 8, the free one; 1 and 3 to 6 are empty, and can be used
    assert(menu::preset_top == 8 && host("preset list", &text));
    assert(unix_lines(text) == "1: empty\n2: life, speed 30.0\n3: empty\n4: empty\n5: empty\n6: empty\n7: forest fire, speed 12.0\n8: free (there is always one more: a save here adds the next)\n");
    assert(host("preset load 7") && pattern == px::FOREST && speed == 120 && !host("preset load 5") && !host("preset load 8") && !host("preset save 9"));
    assert(host("preset save 4", &text) && has(text, "Preset 4 saved, checked: forest fire, speed 12.0, 0 knobs changed.") && menu::preset_top == 8);
    // at the menu: left from 1 is the free one at the end; a save there, and the end moves on
    while (ui.page != 2) keys("\t");
    while (strcmp(menu::ITEMS[ui.cur].name, "preset")) keys("\x1b[A");
    take(), keys("\x1b[D");
    assert(menu::preset_slot == 8 && has(plain(take()), "preset          8 empty"));
    keys("\x1b[B"), take(), keys("\r");
    out = plain(take());
    assert(has(out, "Preset 8 saved, checked: forest fire, speed 12.0, 0 knobs changed.") && has(out, "preset          8 forest fire") && menu::preset_top == 9);
    keys("\x1b[A"), take(), keys("\x1b[C"), assert(menu::preset_slot == 9 && has(plain(take()), "preset          9 empty"));
    keys("\x1b[C"), assert(menu::preset_slot == 1), keys("\x1b[D"), assert(menu::preset_slot == 9);
    // far past the nine there used to be: sixty of them, each its own picture, and all still there
    for (int n = 9; n <= 60; n++) {
      assert(host("speed=" + std::to_string(n)) && host("forest growth=" + std::to_string(n)));
      assert(host("preset save new", &text) && has(text, ("Preset " + std::to_string(n) + " saved, checked: forest fire, speed " + std::to_string(n) + ".0, " + (n == 25 ? "0 knobs" : "1 knob") + " changed.").c_str())); // (25 is that knob's default)
    }
    assert(menu::preset_top == 61 && host("preset list", &text) && has(text, "60: forest fire, speed 60.0") && has(text, "61: free"));
    assert(host("preset load 37") && speed == 370 && ca::knobs.forest_growth == 37 && host("preset load 2") && pattern == px::LIFE && ca::knobs.life_sparks == 2);
    assert(host("preset=45")), spin(2), assert(menu::preset_slot == 45 && !strcmp(menu::preset_text, "45 forest fire"));
    assert(host("preset=999")), spin(2), assert(menu::preset_slot == 61 && !strcmp(menu::preset_text, "61 empty"));
    // the file system nearly full: no new one (the settings must always have room), but one that is there can still be written over
    sim::fs_other = 128 * 4096 - 2 * 4096 - 12000;
    assert(!host("preset save new", &text) && has(text, "No room for another preset: the board's file system is nearly full.") && menu::preset_top == 61 && !sim::files.count("/preset61"));
    assert(host("preset save 37", &text) && has(text, "Preset 37 saved, checked: life") && host("save"));
    // ...and from the panel's own menu the same is said in two words
    keys("l");
    while (strcmp(menu::ITEMS[osd::now.cur].name, "save preset")) keys("j");
    keys("l"), assert(!strcmp(osd::now.said, "no room for more") && !sim::files.count("/preset61"));
    sim::fs_other = 0;
    keys("l"), assert(!strcmp(osd::now.said, "preset 61 saved") && sim::files.count("/preset61") && menu::preset_top == 62);
    // the on-screen menu's "preset" goes round the same numbers, and shows what each holds
    keys("k"), assert(!strcmp(menu::ITEMS[osd::now.cur].name, "preset")), keys("l"), keys("j");
    assert(menu::preset_slot == 62 && !strcmp(menu::preset_text, "62 empty")), keys("j"), assert(menu::preset_slot == 1 && !strcmp(menu::preset_text, "1 empty"));
    keys("j"), assert(menu::preset_slot == 2 && !strcmp(menu::preset_text, "2 life")), keys("L");
    assert(!*problem);
    return save_flash(flash), 0;
  }
  if (scenario == "slots again") { // the same board, started again: it finds how far they go by looking
    assert(menu::preset_top == 62 && menu::preset_slot == 1);
    sim::serial_open = true, spin(2), take();
    std::string text;
    assert(host("preset load 61") && pattern == px::LIFE && host("preset load 60") && pattern == px::FOREST && speed == 600 && !host("preset load 62"));
    return 0;
  }

  if (scenario == "legacy") {
    assert(speed == 450 && level == 2222 && boot_cycle == 0 && pattern == px::SPIRALS); // 45 a second, as it was
    assert(pots[0].job == menu::JOB_SPLIT && reg2 == 0x0A00 && orient[1] == 1);
    sim::serial_open = true, spin(2), take();
    keys("\x1b[B\x1b[B"), keys("\x1b[C"); // down to speed, one step faster
    assert(speed == 500);
    keys("\x1b[A"), assert(!strcmp(menu::ITEMS[ui.cur].name, "level"));
    host("save");
    uint32_t signature;
    memcpy(&signature, sim::eeprom, 4);
    assert(signature == menu::persist_signature(2) && sim::files.count("/knobs") && sim::files["/knobs"] == "pot sets=speed + next\n");
    return save_flash(flash), 0;
  }

  if (scenario == "first") { // a blank board
    assert(pattern == px::LIFE && speed == 600 && sim::files["/starts"] == std::string(1, 1) && pots[0].job == menu::JOB_OWN);
    // the monitor connects: one page, the PANEL one, and then quiet until a key
    sim::serial_open = true, spin(2);
    std::string out = take();
    assert(pages(out) == 1 && has(plain(out), "PANEL: bringing the panel up") && has(plain(out), "No pot found on GP26"));
    assert(has(plain(out), "| CPU 150 MHz")); // (the stand-in board's clock; the real one says what the build set)
    wait_ms(5000);
    assert(take().empty());
    // a key: the page, and from then on it keeps itself fresh (the run line once a second, on a knob page)
    keys("\t");
    out = take();
    assert(pages(out) == 1 && has(plain(out), "GENERAL: knobs for every pattern") && has(plain(out), "gen/s, running"));
    wait_ms(5000);
    out = take();
    assert(pages(out) >= 4 && pages(out) <= 6 && has(plain(out), " of 12000"));
    // a tool speaks (the report the video sender asks for): the answer, and no more pages
    sim::to_board.push_back(2), spin(2);
    out = take();
    assert(pages(out) == 0 && has(out, "receive ") && has(out, "level 4096"));
    wait_ms(5000);
    assert(take().empty());
    // the grab tool's picture is whole, with nothing mixed into it
    sim::to_board.push_back(4), spin(2);
    out = take();
    assert(out.size() == 3 + px::BYTES && out.substr(0, 3) == "HFB");

    // settings by name from the computer, the way the menu shows them
    std::string text;
    assert(host("pattern=spirals") && pattern == px::SPIRALS);
    assert(host("speed=0.5") && speed == 5 && host("level=5000") && level == 5000);
    assert(!host("bogus=1") && !host("CTRL=1") && !host("heat=hot") && !host("nonsense") && !host("white@life=3"));
    assert(host("white@patchwork=120") && ca::KINDS[1].hold_white == 120 && ca::KINDS[0].hold_white == -1);
    assert(host("list", &text));
    assert(has(text, "heat@spirals=0 ") && has(text, "white@patchwork=120 ") && has(text, "speed=0.5 ") && has(text, "# stopped to 10000.0, default 60.0 gen/s."));
    int lines = 0;
    for (char c : text) lines += c == '\n';
    assert(lines > 150 && text.find('\x1b') == std::string::npos);
    speed = 600, wait_ms(1000), assert(ca::age > 5);
    assert(host("afresh") && !ca::afresh && ca::showing == px::SPIRALS && ca::age < 4); // a new start, there and then

    // a pot appears on GP26, half way: found, and heat (the spirals' own knob) follows it
    assert(pots[0].reading == -1 && ca::KINDS[0].heat == 0);
    sim::pot = 2047, wait_ms(1500);
    assert(abs(pots[0].reading - 2047) <= 4 && ca::KINDS[0].heat == 48 && pot_swing < 500);
    // heat from the computer: it stays, the pot's jitter notwithstanding, until the pot is moved
    assert(host("heat=200") && ca::KINDS[0].heat == 200);
    wait_ms(3000), assert(ca::KINDS[0].heat == 200 && pots[0].asleep_at >= 0);
    sim::pot = 3000, wait_ms(200);
    assert(ca::KINDS[0].heat == 71 && pots[0].asleep_at == -1);
    // the pot given another knob, by name and by the old number; and the stand-in position
    assert(host("pot=white") && pots[0].job == menu::job_named("white"));
    wait_ms(100), assert(abs(ca::KINDS[0].hold_white - 187) <= 1);
    assert(host("pot=9") && pots[0].job == menu::JOB_SPLIT && host("pot=1") && pots[0].job == menu::JOB_SPEED && !host("pot=77") && !host("pot=cheese"));
    assert(host("pot sets=pattern's own") && pots[0].job == menu::JOB_OWN && host("pot3=heat") && pots[3].job == menu::job_named("heat"));
    assert(host("pot override=10")), wait_ms(100);
    assert(ca::KINDS[0].heat == 409 * 97 / 4096 && host("pot override=off"));
    wait_ms(100), assert(ca::KINDS[0].heat == 71);
    // it is all on the pattern's page (after GENERAL's second), pot line and all
    sim::to_board.clear(), take();
    keys("\t"), assert(has(plain(take()), "GENERAL: knobs for every pattern (2 of 2)")), keys("\t");
    out = plain(take());
    assert(has(out, "SPIRALS: knobs of the pattern showing") && has(out, "Pot GP26 73% (swing ") && has(out, "): sets heat = 71 (0 to 96).") && has(out, "heat: of 256 cells that could move on, this many hesitate"));
    assert(has(out, "heat            71") && has(out, "white           18") && has(out, "asked 60.0 gen/s, running"));
    sim::pot = 1000, wait_ms(600); // the pot slides: the page follows by itself
    out = plain(take());
    assert(has(out, "Pot GP26 24% (swing ") && has(out, "): sets heat = 23 (0 to 96).") && has(out, "heat            23"));
    // Space: the next show pattern, and its page; the pot is on that one's own knob at once
    keys(" ");
    out = plain(take());
    assert(pattern == px::PATCHWORK && has(out, "PATCHWORK: knobs of the pattern showing"));
    wait_ms(100), assert(ca::KINDS[1].heat == 23 && ca::KINDS[0].heat == 23);
    keys("n"), assert(has(plain(take()), "A fresh start."));
    wait_ms(6000), take(), wait_ms(1500);
    out = plain(take());
    assert(!*note && pages(out) == 0 ? true : !has(out, "A fresh start.")); // a note goes after a few seconds
    assert(!*note);
    keys("<<<"), assert(speed == 100);
    // slow, and a knob that only changes the colours: painted again at once, not at the next generation
    assert(host("speed=0.1") && speed == 1);
    wait_ms(300);
    const uint32_t before = ca::generations;
    assert(ca::mood.white != 255 && host("white=255"));
    wait_ms(100), assert(!repaint_wanted && ca::mood.white == 255 && ca::generations == before);
    // stopped: nothing moves, a fresh start still shows, and it goes on from where it was
    assert(host("speed=stopped") && speed == 0);
    wait_ms(2000), assert(ca::generations == before);
    assert(host("afresh")), wait_ms(100), assert(ca::age == 0 && ca::generations == before);
    assert(host("speed=0") && host("speed=60")), wait_ms(1000), assert(ca::generations - before > 40);
    assert(host("speed=0.1") && host("white=255"));

    // ---- presets ----
    const auto unix_lines = [](std::string text) { return text.erase(std::remove(text.begin(), text.end(), '\r'), text.end()), text; };
    const std::string picture = "pattern=patchwork\nspeed=0.1\nwhite@spirals=187\nwhite@patchwork=255\nheat@spirals=23\nheat@patchwork=23\n";
    assert(host("dump", &text) && unix_lines(text) == picture); // the picture as it stands: what a preset would hold
    // none yet: the numbers go as far as the free one at the end, and that is 1
    assert(menu::preset_top == 1 && host("preset list", &text) && unix_lines(text) == "1: free (there is always one more: a save here adds the next)\n");
    assert(!host("preset load 1", &text) && has(text, "Preset 1 is empty.") && !host("preset load 0") && !host("preset save 0"));
    assert(!host("preset save 2", &text) && has(text, "There is no preset 2: they go from 1 to 1, the free one at the end.") && !sim::files.count("/preset2"));
    // kept in 1; the answer names what is in it, the speed among it, and it has been read back
    assert(host("preset save 1", &text) && has(text, "Preset 1 saved, checked: patchwork, speed 0.1, 4 knobs changed.") && sim::files["/preset1"] == picture);
    spin(2), assert(menu::preset_top == 2 && !strcmp(menu::preset_text, "1 patchwork"));
    // another picture, kept in the next free one, whatever its number
    assert(host("pattern=RPS turf war") && host("rps colours=7") && host("rps seed gap=5") && host("speed=2.5") && host("heat@spirals=0"));
    assert(host("preset save new", &text) && has(text, "Preset 2 saved, checked: RPS turf war, speed 2.5, 5 knobs changed.") && menu::preset_top == 3);
    assert(sim::files["/preset2"] == "pattern=RPS turf war\nspeed=2.5\nrps colours=7\nrps seed gap=5.0\nwhite@spirals=187\nwhite@patchwork=255\nheat@patchwork=23\n");
    assert(host("preset list", &text) && unix_lines(text) == "1: patchwork, speed 0.1\n2: RPS turf war, speed 2.5\n3: free (there is always one more: a save here adds the next)\n");
    // everything changed, brightness too; then 1 is loaded: the picture is back, the brightness is not touched
    assert(host("defaults") && ca::knobs.rps_colours == 3 && ca::KINDS[1].hold_white == -1 && host("pattern=life") && host("level=6000") && host("gamma=1.8") && host("pot slack=55"));
    assert(host("preset load 1", &text) && pattern == px::PATCHWORK && speed == 1 && ca::KINDS[0].hold_white == 187 && ca::KINDS[1].hold_white == 255 && ca::KINDS[0].heat == 23);
    assert(has(text, "Preset 1 loaded: patchwork, speed 0.1. Brightness and the pots stay."));
    assert(level == 6000 && px::knobs.gamma == 18 && potk.slack == 55 && ca::knobs.rps_colours == 3 && ca::showing == px::PATCHWORK);
    assert(host("dump", &text) && unix_lines(text) == picture);
    // ...and the pot, which was on heat, leaves what the preset set alone until it is moved
    wait_ms(1000), assert(ca::KINDS[1].heat == 23 && pots[0].asleep_at >= 0);
    assert(host("preset load 2") && pattern == px::RPS && speed == 25 && ca::knobs.rps_colours == 7 && ca::knobs.rps_seed_every == 50 && ca::KINDS[0].heat == 0);
    wait_ms(1000), assert(ca::knobs.rps_colours == 7 && level == 6000); // (the pot's own knob here is the colours: left alone too)
    sim::pot = 2047, wait_ms(200), assert(ca::knobs.rps_colours == 17 && pots[0].asleep_at == -1);
    sim::pot = 1000, wait_ms(200);
    // from the menu: "preset", "save preset" and "load preset", on the second of GENERAL's two pages (and at the foot of every pattern's)
    sim::to_board.clear(), take();
    while (ui.page != 2) keys("\t");
    while (strcmp(menu::ITEMS[ui.cur].name, "preset")) keys("\x1b[A");
    out = plain(take());
    assert(has(out, "GENERAL: knobs for every pattern (2 of 2)") && has(out, "PRESETS  preset          1 patchwork"));
    assert(has(out, "the one the two below save to and load (the last: a new one): 1 patchwork"));
    keys("\x1b[C"), assert(menu::preset_slot == 2 && has(plain(take()), "preset          2 RPS turf wa"));
    keys("\x1b[C"), assert(menu::preset_slot == 3 && has(plain(take()), "preset          3 empty")); // the free one at the end...
    keys("\x1b[C"), assert(menu::preset_slot == 1), keys("\x1b[D"), assert(menu::preset_slot == 3);  // ...and round: there are no more than that
    keys("7\r"), assert(menu::preset_slot == 3);                                                    // (a number past the end: the end)
    keys("\x1b[B"), assert(!strcmp(menu::ITEMS[ui.cur].name, "save preset")), take();
    keys("\r");
    out = plain(take());
    assert(has(out, "Preset 3 saved, checked: RPS turf war, speed 2.5, 5 knobs changed.") && sim::files.count("/preset3") && !*problem);
    assert(has(out, "preset          3 RPS turf wa") && menu::preset_top == 4); // it holds something now, and there is a new free one after it
    keys("\x1b[A"), keys("\x1b[C"), assert(menu::preset_slot == 4 && has(plain(take()), "preset          4 empty"));
    keys("\x1b[B"), keys("\x1b[B"), assert(!strcmp(menu::ITEMS[ui.cur].name, "load preset"));
    keys("\r"), assert(has(plain(take()), "Preset 4 is empty: \"save preset\" puts this picture there.") && pattern == px::RPS);
    keys("\x1b[A"), keys("\x1b[A"), keys("1\r"), keys("\x1b[B"), keys("\x1b[B"), keys("\r");
    out = plain(take());
    assert(has(out, "Preset 1 loaded: patchwork, speed 0.1. Brightness and the pots stay.") && pattern == px::PATCHWORK && speed == 1 && level == 6000);
    // a preset that is a file on the computer (tools/knob.py --import): begin, its lines, end. Brightness is refused there too
    assert(host("preset begin") && ca::KINDS[0].hold_white == -1 && host("preset pattern=life") && host("preset life sparks=3") && host("preset speed=30"));
    assert(!host("preset level=65535") && !host("preset current gain=high") && !host("preset gamma=1.0") && !host("preset pot sets=speed") && !host("preset frog"));
    assert(host("preset end") && pattern == px::LIFE && ca::knobs.life_sparks == 3 && speed == 300 && level == 6000 && reg2 == 0x0A00 && px::knobs.gamma == 18);
    wait_ms(100), assert(ca::showing == px::LIFE && !ca::afresh);
    // back to how it was before the presets, for the save below (the presets themselves stay on the board)
    assert(host("preset load 1") && host("level=5000") && host("gamma=2.2") && host("pot slack=40") && host("dump", &text) && unix_lines(text) == picture);
    wait_ms(300);

    // save: the settings block, and the knobs that are not at their defaults as lines of text. The answer says what was kept
    assert(host("save", &text) && !*problem && has(text, "Saved and checked: speed 0.1, level 5000, 4 knobs changed."));
    assert(sim::files["/knobs"] == "white@spirals=187\nwhite@patchwork=255\nheat@spirals=23\nheat@patchwork=23\n");
    return save_flash(flash), 0;
  }

  if (scenario == "second") { // the same board, started again: everything is as it was saved
    assert(speed == 1 && level == 5000 && pattern == px::RPS && sim::files["/starts"] == std::string(1, 2)); // (boot cycle: the next show pattern)
    assert(ca::KINDS[0].hold_white == 187 && ca::KINDS[1].hold_white == 255 && ca::KINDS[0].heat == 23 && ca::KINDS[1].heat == 23 && pots[0].job == menu::JOB_OWN);
    sim::serial_open = true, spin(2), take();
    // the presets are where they were left, and the menu knows what each holds
    assert(menu::preset_top == 4 && !strcmp(menu::preset_text, "1 patchwork") && menu::preset_slot == 1);
    // a pot there from the start: RPS's own knob, the number of colours, is its
    sim::pot = 4095, wait_ms(1500);
    assert(ca::knobs.rps_colours == 32);
    // with "pot range" at whole it reaches the 255 the knob now goes to
    std::string text;
    assert(host("pot range=whole")), sim::pot = 4000, wait_ms(200), sim::pot = 4095, wait_ms(200);
    assert(ca::knobs.rps_colours == 255 && host("pot range=usual"));
    // "knobs to default" from the GENERAL page: Tab, up once from the top (round to the foot of its first page), Enter
    keys("\t");
    keys("\x1b[A");
    assert(!strcmp(menu::ITEMS[ui.cur].name, "knobs to default"));
    keys("\r");
    assert(has(plain(take()), "Every knob is at its default again") && ca::KINDS[0].hold_white == -1 && ca::KINDS[1].heat == 0);
    // factory defaults: the block is wiped and the files are gone
    keys("\x1b[Z"), keys("\x1b[A");
    assert(ui.page == 0 && !strcmp(menu::ITEMS[ui.cur].name, "factory defaults"));
    keys("\r");
    uint32_t signature;
    memcpy(&signature, sim::eeprom, 4);
    assert(signature == 0 && !sim::files.count("/knobs") && has(plain(take()), "Saved settings erased (the presets stay)"));
    assert(sim::files.count("/preset1") && sim::files.count("/preset2") && sim::files.count("/preset3") && menu::preset_top == 4);
    assert(host("preset load 2") && pattern == px::RPS && ca::knobs.rps_colours == 7 && level == 5000);
    // video still gets through, and takes the menu's refreshing off the line
    sim::to_board.push_back(1);
    for (char c : std::string("HUR\0\0", 5)) sim::to_board.push_back((uint8_t)c);
    spin(3);
    std::string out = take();
    assert(out == "\x06" && pattern == px::USB_VIDEO);
    wait_ms(3000), assert(take().empty());
    return save_flash(flash), 0;
  }
  if (scenario == "look") { // print what the terminal would show
    sim::serial_open = true, spin(2);
    puts(plain(take()).c_str());
    host("pattern=spirals"), sim::pot = 1765, wait_ms(1500), take();
    keys("\t"), take(), wait_ms(2500), keys("\t"), take();
    for (int i = 0; i < 16; i++) keys("\x1b[B");
    take(), wait_ms(1200);
    puts(plain(take()).c_str());
    host("heat=60"), keys("r"), puts(plain(take()).substr(0, 4000).c_str());
    keys("\x1b[Z"), wait_ms(1200), take(), keys("\x1b[B"), puts(plain(take()).c_str());
    return 0;
  }
  assert(!"no such scenario");
  return 1;
}

int main(int argc, char **) {
  char flash[] = "/tmp/hubba_flash_XXXXXX";
  close(mkstemp(flash));
  // a blank board and its restart share a flash; so do "look" and the board the old build left
  const char *const runs[][2] = {{"first", "second"}, {"legacy", nullptr}, {"controls", nullptr}, {"keep", "kept"}, {"slots", "slots again"}, {"look", nullptr}};
  for (const auto &pair : runs) {
    unlink(flash);
    for (const char *scenario : pair) {
      if (!scenario || (!strcmp(scenario, "look")) != (argc > 1)) continue;
      fflush(stdout);
      const pid_t child = fork();
      if (!child) _exit(run(scenario, flash));
      int status;
      waitpid(child, &status, 0);
      if (!WIFEXITED(status) || WEXITSTATUS(status)) return unlink(flash), printf("FAILED in \"%s\"\n", scenario), 1;
    }
  }
  unlink(flash);
  if (argc == 1) puts("ok");
}
