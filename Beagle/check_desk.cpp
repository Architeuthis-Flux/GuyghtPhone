// desk.h and the upright picture on the model of the PRUs: the picture reaches the chips
// turned the right way (against the slow reference encoder and a formula written out here),
// the board's start shows the start-up pictures and not a pattern, a made-up X screen file
// is shown as it is and dimmed, the computer's "hid" lines reach the input socket, leaving
// the desktop puts the pattern back with the settings as they were, and the place of a
// made-up magnet over made-up sensors reaches the input socket. It runs anywhere.   make check
#include "Arduino.h"

#define HUBBA_HOST_HOOK desk_host
static bool desk_host(const char *line);
#define HUBBA_START_HOOK desk_start
static void desk_start();
#define HUBBA_CONTROLS_HOOK desk_controls
static void desk_controls(int *turn, int *boosted, int *press, int *hold);
#include "../src/main.cpp"

#include "fit.h"

#include "click.h"
#include "desk.h"
#include "toy.h"

static int failed;
static void check(bool ok, const char *what) {
  printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
  failed += !ok;
}
static void be(FILE *f, uint32_t v) {
  const uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
  fwrite(b, 1, 4, f);
}
template <class Done> static bool until(Done done) { // the main loop, as hubba.cpp runs it, for two seconds at the most
  for (const uint64_t end = hw::now_us() + 2000000; hw::now_us() < end;) {
    loop(), desk::poll(hw::now_us()), desk::probe(hw::now_us()), toy::poll(hw::now_us());
    if (done()) return true;
  }
  return false;
}
static const uint8_t *at(int x, int y) { return fb + (y * px::W + x) * 3; } // the picture's pixel x across, y down

#ifdef HUBBA_UPRIGHT
// The stream px::encode makes of an upright picture, against mbi::encode_frame fed, output
// by output, from where that output's LED is in the picture: worked out here on its own.
// Top at the panel's left: the panel's (x, y) shows the picture's (134 - y, x). At its right: (y, 159 - x).
static bool turned_as_it_should(int turn) {
  static uint8_t picture[px::BYTES], fast[sizeof stream], slow[sizeof stream];
  uint32_t r = 12345;
  for (uint8_t &b : picture) r = r * 1664525 + 1013904223, b = r >> 24;
  uint16_t lut[256];
  static px::Symbols symbols;
  px::gamma_lut(lut, 4096), px::make_symbols(symbols, lut);
  px::turn = turn;
  px::encode(fast, picture, {0, 0, 0, 0, 0}, symbols);
  mbi::encode_frame(slow, [&](int lane, int row, int chip, int ch, int col) -> uint16_t {
    const int x = chip * mbi::CHANNELS + ch, y = lane * mbi::ROWS + row; // on the panel, the orders at their defaults
    const int px_ = turn ? y : px::PANEL_H - 1 - y, py_ = turn ? px::PANEL_W - 1 - x : x;
    return lut[picture[(py_ * px::W + px_) * 3 + col]];
  });
  return !memcmp(fast, slow, sizeof fast);
}
#endif
static bool is(const uint8_t *p, int r, int g, int b) { return p[0] == r && p[1] == g && p[2] == b; }

int main() {
  setenv("HUBBA_MODEL", "1", 1);
  char dir[] = "/tmp/hubba-desk-XXXXXX";
  if (!mkdtemp(dir)) return perror(dir), 1;
  const std::string run = dir;
  setenv("HUBBA_RUN", dir, 1), board::dir = run + "/data", mkdir(board::dir.c_str(), 0777), mkdir((run + "/x").c_str(), 0777);
  int ends[2];
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) return perror("socketpair"), 1;
  fcntl(ends[0], F_SETFL, O_NONBLOCK), fcntl(ends[1], F_SETFL, O_NONBLOCK);
  board::serial_fd = ends[0];
  // the screen as Xvfb writes it: an XWD header, a name, a colour map of two, then the pixels. Red at (3, 10), green at (134, 0), a quarter blue at (60, 60)
  constexpr int SW = desk::SW, SH = desk::SH;
  {
    FILE *f = fopen((run + "/x/Xvfb_screen0").c_str(), "wb");
    const uint32_t header[25] = {104, 7, 2, 24, SW, SH, 0, 0, 32, 0, 32, 32, SW * 4, 4, 0xFF0000, 0xFF00, 0xFF, 8, 256, 2, SW, SH, 0, 0, 0};
    for (const uint32_t v : header) be(f, v);
    fwrite("Xvfb", 1, 4, f);
    for (int i = 0; i < 24; i++) fputc(0, f);
    std::vector<uint8_t> pixels(SW * SH * 4);
    pixels[(10 * SW + 3) * 4 + 2] = 255, pixels[(0 * SW + 134) * 4 + 1] = 255, pixels[(60 * SW + 60) * 4] = 64;
    fwrite(pixels.data(), 1, pixels.size(), f), fclose(f);
  }
  // the start-up picture's file, as desk/art.py makes it: five frames of the mark (here a green square in the middle, 8, 40,
  // 60 and 135 pixels wide, then all of the screen: the flight through), each with its width before the pictures. And a
  // log to follow: three lines from before the picture began, five from after it.
  {
    FILE *f = fopen((run + "/boot.bin").c_str(), "wb");
    const int wide[5] = {8, 40, 60, SW, 500};
    const uint8_t head[14] = {'J', 'L', 'B', 'O', 'O', 'T', '2', '\n', SW & 255, SW >> 8, SH & 255, SH >> 8, 5, 0};
    fwrite(head, 1, sizeof head, f);
    for (const int w : wide) fputc(8 * w & 255, f), fputc(8 * w >> 8, f);
    for (const int w : wide)
      for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) fputc(0, f), fputc(abs(2 * x - SW) < w && abs(2 * y - SH) < w ? 200 : 0, f), fputc(0, f);
    fclose(f);
    setenv("HUBBA_BOOT", (run + "/boot.bin").c_str(), 1);
    setenv("HUBBA_BOOT_LOG", "printf '[    0.000001] Hubba kernel: old one\\n[    0.000002] Hubba kernel: old two\\n[    0.000003] Hubba kernel: old three\\n'; "
                             "for n in one two three four five; do printf '[99999999.000000] Hubba systemd[1]: Reached target %s\\n' $n; done; sleep 30", 1);
  }
  // (the "new" lines are stamped later than this machine has been up: 99,999,999 s, three years. They were at 999,999
  // until 2026-12-20, 09:32, when the Mac had been up a million seconds and they began to count as old.)
  if (!hw::begin()) return 1;
  board::threads.emplace_back([] {
    setup1();
    while (!board::stopping) loop1(), desk::show(), board::nap_us(200);
  });
  setup();
  check(click::check(hw::click_is_in), "the clicker plays a pattern as it is written, ends with the coil out, lets a new click take an old one's place, and holds the coil in for no longer than it may; numbers asked for the soft relay are played on it and not the first, \"both\" on the two at once, a click on one relay puts out the one being played on the other, and \"relays ab=soft\" (both, off) gives a kind its relay: both move, or none and no click; a word nobody knows changes nothing; \"softer\" is the soft coil alone with each stretch in cut to the length \"short N\" sets, which plays nothing; a kind on \"soft\" is in for the length \"long N\" sets, every stretch, and 0 is its pattern again");
  toy::begin();
  desk::boot_lines_expected = 10; // (the start before had written ten lines when its desktop came)
  const int pattern_was = pattern_before_video, level_was = level, reg2_was = reg2;

  printf("the board's start:\n");
  check(pattern == px::USB_VIDEO && pattern_was != px::USB_VIDEO && desk::booting, "Hubba starts in the start-up pictures, not in a pattern");
  const double share = pow(std::min(1.0, desk::LEVEL / desk::brightness_now()), 10.0 / px::knobs.gamma);
  const int green = (int)(200 * share + 0.5);
  // the made-up boot.bin of above: the mark is a green square in the picture's middle, 8 pixels wide in its first frame;
  // the log (HUBBA_BOOT_LOG) has written three old lines and five new ones of the ten the start before had
  check(until([&] { return is(at(67, 80), 0, green, 0) && desk::boot_lines == 5; }), "the start-up picture: the mark in the middle, no brighter than the budget, and the log's new lines counted (the old ones not)");
  const auto letter_at = [&](int column, int row) { // something of a white letter is lit in that place of the log
    for (int y = 6 * row; y < 6 * row + 6; y++)
      for (int x = 4 * column; x < 4 * column + 4; x++)
        if (const uint8_t *p = at(x, y); p[0] > 0 && p[0] == p[1] && p[1] == p[2]) return true; // (white, however dim: the three alike)
    return false;
  };
  check(until([&] { return letter_at(0, desk::BOOT_ROWS - 1) && letter_at(0, desk::BOOT_ROWS - 8) && !letter_at(0, desk::BOOT_ROWS - 9); }) &&
            !strcmp(desk::boot_text[(desk::boot_row + desk::BOOT_ROWS - 1) % desk::BOOT_ROWS], "systemd[1]: Reached target five"),
        "under it the log in small white letters, eight lines of it, the newest at the bottom, each without its time and the board's name");
  check(until([&] { return desk::boot_frame == 2; }), "with half of the lines written the mark is the last frame no wider than half the screen (60 pixels of 135)");
  {
    using desk::boot_frame_for;
    uint8_t wide[90]; // 45 frames, as desk/art.py makes them: 0.147 (e^(0.114 k) - 1) screens wide
    for (int k = 1; k <= 45; k++) {
      const int eighths = (int)std::min(65535.0, 8 * 0.147 * (exp(0.114 * k) - 1) * SW);
      wide[2 * k - 2] = eighths & 255, wide[2 * k - 1] = eighths >> 8;
    }
    check(boot_frame_for(0, wide, 45) == 0 && boot_frame_for(0.5, wide, 45) == 12 && boot_frame_for(0.97, wide, 45) == 16 && boot_frame_for(1.0, wide, 45) == 17,
          "the mark's frame for a share of the start: the first at none, the thirteenth at half, the seventeenth while the desktop is not there, the eighteenth (as wide as the screen) at all of it: the rest is the flight through");
    desk::boot_began = 5000000;
    const int lines_before = desk::boot_lines;
    check(!desk::boot_line("[    4.999999] Hubba kernel: before") && desk::boot_line("[    5.000001] Hubba systemd[1]: after") && desk::boot_line("no time at all") == false && desk::boot_lines == lines_before + 1,
          "a line of the log counts if it was written after the picture began");
    desk::boot_lines = lines_before;
  }

#ifdef HUBBA_UPRIGHT
  printf("the picture, upright:\n");
  check(px::W == 135 && px::H == 160, "it is 135 x 160");
  check(turned_as_it_should(0), "top at the panel's left: every output gets the pixel it should (the fast encoder against the slow one)");
  check(turned_as_it_should(1), "top at the panel's right: likewise");
  px::turn = 0;
  static uint8_t as_panel[px::BYTES], picture[sizeof fb]; // (a picture of its own: `fb` is the frames' thread's too, which now and then wrote into it between these two lines. One run in five failed here, 2026-12-18)
  picture[(20 * px::W + 7) * 3] = 200, px::to_panel(picture, as_panel);
  check(as_panel[((px::PANEL_H - 1 - 7) * px::PANEL_W + 20) * 3] == 200, "read back as the panel has it, the picture's (7, 20) is the panel's (20, 127)");
#endif

  printf("the desktop:\n");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d left\n", level_was), fclose(f);
  check(until([] { return desk::on && is(at(3, 10), 255, 0, 0); }) && pattern == px::USB_VIDEO, "the `desk` file puts the screen in the picture as it is: its (3, 10) is the picture's");
  check(is(at(134, 0), 0, 255, 0) && is(at(5, 5), 0, 0, 0), "...and (134, 0) likewise; black stays black");
  check(desk::white == level_was && desk_level(level) == level_was, "...made at the menu's own level: the budget is all of it");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", level_was / 2), fclose(f);
  // Brightness is the panel's: half the budget is frames made at half the level, with the picture's values whole
  // (until 2026-12-13 the level stayed and full red was scaled down to half the light)
  check(until([&] { return desk::white == level_was / 2; }) && desk_level(level) == level_was / 2 && level == level_was && is(at(3, 10), 255, 0, 0),
        "\"<half the level> right\": the frames are made at half the level, the picture's values as they are, the menu's own level untouched");
  // Settings' Brightness goes on to 800 % (desk/settings.py: LEVELS, 196608 the last): every step of it is taken.
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "196608 right\n"), fclose(f);
  const bool most_taken = until([] { return desk::budget == 196608; });
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", level_was / 2), fclose(f);
  check(most_taken && until([&] { return desk::budget == level_was / 2 && desk::white == level_was / 2; }), "the `desk` file's level is taken up to Settings' last step, 196608 (800 %)");
  // The knob is the desktop's Brightness itself (desk.h: knob_room), over all of Settings' list, and where one is found
  // it alone is (Kevin, 2026-12-30: "make the knob the one source of truth"): nothing the setting does takes it, but
  // the dark a desktop asks for while it begins again. (The menu's "pot override" stands in for the pot: there is none
  // in this check. The model's gain is what the menu's own is: `most` is all the chips can do at it.)
  {
    const auto run_for = [&](int ms) { const uint64_t end = hw::now_us() + ms * 1000ull; until([&] { return hw::now_us() > end; }); };
    const auto knob_at = [](int percent) { return (int)(1024 * pow(192.0, (percent * 4095 / 100) / 4095.0) + 0.5); }; // what desk.h makes of the stand-in's reading
    const auto desk_file = [&](int lvl) { if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", lvl), fclose(f); };
    const int most = (int)std::min(196608.0, 65535.0 * desk::gain_now()), half = knob_at(50), setting = level_was / 2;
    potk.stand_in = 60; // a knob found, some three seconds into the run: the brightness is where it stands, at once
    const bool found = until([&] { return desk::knob_says && abs(desk::room_is - knob_at(60)) <= 1; });
    potk.stand_in = 50; // turned
    const bool knob_half = until([&] { return abs(desk::room_is - half) <= 1 && desk::knob_says; });
    potk.stand_in = 100;
    const bool knob_top = until([&] { return desk::room_is == most; });
    potk.stand_in = 0;
    const bool knob_bottom = until([&] { return desk::room_is == 1024; });
    desk_file(level_was); // the setting changed: read, and the knob's still
    const bool file_read = until([&] { return desk::budget == level_was; });
    run_for(200);
    const bool file_left = file_read && desk::room_is == 1024 && desk::knob_says;
    potk.stand_in = 50;
    const bool knob_again = until([&] { return abs(desk::room_is - half) <= 1; });
    // A desktop that begins again with the panel kept (a change of skin: desk/session) writes 16, the dark, and then
    // its level. Dark meanwhile, whatever the knob; and the knob's after (until 2026-12-30 each of the two was "the
    // setting changed" and took the say: Kevin, "when I switch to the mac desktop the brightness goes to a setting value")
    desk_file(16);
    const bool dark = until([&] { return desk::room_is == 16 && !desk::knob_says; });
    desk_file(level_was);
    const bool after_dark = dark && until([&] { return abs(desk::room_is - half) <= 1 && desk::knob_says; });
    if (FILE *f = fopen((run + "/say").c_str(), "w")) fprintf(f, "level %d\n", setting), fclose(f); // Settings' own word: likewise read, and the knob's still
    const bool said_read = until([&] { return desk::budget == setting; });
    run_for(200);
    const bool said_left = said_read && abs(desk::room_is - half) <= 1 && desk::knob_says;
    potk.stand_in = 25;
    const int quarter = knob_at(25);
    const bool knob_third = until([&] { return desk::knob_says && desk::room_is == quarter; });
    potk.stand_in = -1; // "no pot" for a moment (main.cpp's test missing one that is there): the knob's still
    run_for(600);
    const bool blip_held = desk::room_is == quarter && desk::knob_says;
    run_for(3000); // gone for good: the setting
    desk_file(setting);
    const bool knob_gone = until([&] { return desk::room_is == setting && !desk::knob_says && desk::white == setting; });
    std::string level_file;
    until([&] { // (the file is written at the next look after the level changes)
      if (FILE *f = fopen((run + "/level").c_str(), "r")) { char text[40] = ""; level_file = fgets(text, sizeof text, f) ? text : ""; fclose(f); }
      return level_file == std::to_string(setting) + " setting\n";
    });
    std::string not_so; // (which of them, when the line fails)
    for (const auto &[name, so] : std::initializer_list<std::pair<const char *, bool>>{{"found", found}, {"half", knob_half}, {"top", knob_top}, {"bottom", knob_bottom}, {"the file changed", file_left}, {"turned again", knob_again}, {"dark", dark}, {"after the dark", after_dark}, {"level N said", said_left}, {"a quarter", knob_third}, {"a blip", blip_held}, {"gone", knob_gone}, {"the menu's level", level == level_was}, {"the level file", level_file == std::to_string(setting) + " setting\n"}})
      if (!so) not_so += std::string(not_so.empty() ? " NOT SO: " : ", ") + name;
    char knob_line[560];
    snprintf(knob_line, sizeof knob_line, "the knob is the desktop's Brightness, and it alone where one is found: from 1024 at its bottom to %d at its top (%d half way), from its first reading; the setting changed, in the `desk` file or by \"level N\", is read and changes nothing; the `desk` file's 16 is dark whatever the knob (a desktop beginning again), and the knob's again after; \"no pot\" for a moment is the knob still, for good the setting; the file `level` says \"%s\"%s",
             most, half, level_file.substr(0, level_file.find('\n')).c_str(), not_so.c_str());
    check(not_so.empty(), knob_line);
  }
  // The probe's light may be so many times the screen's white: the frames' level goes up by that and the picture down by it,
  // so the screen's white stays what the budget says; and a budget over what the menu's settings make is held to that
  fit_say("glow boost=4");
  const int quarter = (int)(255 * pow(0.25, 10.0 / px::knobs.gamma) + 0.5);
  const bool boosted = until([&] { return desk::white == level_was * 2 && is(at(3, 10), quarter, 0, 0); });
  fit_say("glow boost=1");
  const bool back = until([&] { return desk::white == level_was / 2 && is(at(3, 10), 255, 0, 0); });
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", level_was * 5), fclose(f);
  const bool over = until([&] { return desk::white == level_was * 5; }) && is(at(3, 10), 255, 0, 0) && level == level_was; // (more than the menu's own level makes: Brightness goes there)
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", 65535), fclose(f);
  fit_say("glow boost=4");
  const bool held = until([&] { return desk::white == (int)(65535 * desk::gain_now() / desk::gain_now()) && is(at(3, 10), 255, 0, 0); }); // (the chips' range: the boost is what gives)
  fit_say("glow boost=1");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", level_was / 2), fclose(f);
  check(boosted && back && over && held && until([&] { return desk::white == level_was / 2; }),
        "with the light's boost at 4 the frames are at four times the level and full red at a quarter of the light: the screen's white is as before; a budget of five times the menu's level makes frames at five times it; at the chips' top the boost gives way and the picture is whole");
#ifdef HUBBA_UPRIGHT
  check(px::turn == 1, "...and the picture's top is now at the panel's right");
  const auto kept = [&] { // the data folder's `top`: the word the next start's own pictures go by
    char word[8] = "";
    if (FILE *f = fopen(board::path("top").c_str(), "r")) { if (fscanf(f, "%7s", word) != 1) *word = 0; fclose(f); }
    return std::string(word);
  };
  check(until([&] { return kept() == "right"; }), "...and it is kept in the data folder for the next start (`top`)");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d left\n", level_was / 2), fclose(f);
  check(until([] { return px::turn == 0; }) && until([&] { return kept() == "left"; }), "\"left\" puts it back, and the kept word with it");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d\n", level_was / 2), fclose(f); // (the desktop's file with no word for the top, as at a start before any desktop: nothing sets the turn but what is read)
  board::nap_us(100000);
  if (FILE *f = fopen(board::path("top").c_str(), "w")) fputs("right\n", f), fclose(f);
  px::turn = 0, desk::top_read();
  const bool read_right = px::turn == 1; // (the start-up pictures follow the kept word: Kevin, 2026-12-26, "it should match the rotation")
  if (FILE *f = fopen(board::path("top").c_str(), "w")) fputs("left\n", f), fclose(f);
  desk::top_read();
  const bool read_left = px::turn == 0;
  if (FILE *f = fopen(board::path("top").c_str(), "w")) fputs("sideways\n", f), fclose(f);
  desk::top_read();
  check(read_right && read_left && px::turn == 0, "a start reads the kept word and stands its pictures the way that word says (right, then left); a word that is neither changes nothing");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d right\n", level_was / 2), fclose(f);
  const bool desk_right = until([] { return px::turn == 1; });
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d left\n", level_was / 2), fclose(f);
  check(desk_right && until([] { return px::turn == 0; }) && until([&] { return kept() == "left"; }), "the desktop's own word then turns the picture (the start-up over), and is kept");
#endif
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d left 50\n", level_was), fclose(f);
  check(until([] { return is(at(60, 60), 0, 0, 128) && is(at(3, 10), 255, 0, 0); }), "a third word, the contrast: at 50 a quarter blue is lifted to a half, and full red stays full");
  if (FILE *f = fopen((run + "/desk").c_str(), "w")) fprintf(f, "%d left\n", level_was), fclose(f);
  check(until([] { return is(at(60, 60), 0, 0, 64); }), "without one the picture is as it is");
  check(level == level_was && reg2 == reg2_was, "the level and the gain are as they were");

  int input = socket(AF_UNIX, SOCK_DGRAM, 0);
  fcntl(input, F_SETFL, O_NONBLOCK);
  sockaddr_un name{};
  name.sun_family = AF_UNIX, snprintf(name.sun_path, sizeof name.sun_path, "%s/input", dir);
  check(!bind(input, (sockaddr *)&name, sizeof name) && write(ends[1], "\x03hid m 5 6\n", 11) == 11, "the input daemon's socket");
  char got[80] = "", answer = 0;
  until([&] { return read(ends[1], &answer, 1) == 1 && answer == 0x06; });
  const ssize_t n = recv(input, got, sizeof got - 1, 0);
  check(answer == 0x06 && n == 5 && !strcmp(got, "m 5 6"), "a \"hid m 5 6\" line from the computer arrives there as \"m 5 6\", and is answered");

  if (write(ends[1], "\x03" "desk off\n", 10) != 10) failed++;
  check(until([] { return !desk::on; }) && pattern == pattern_was && access((run + "/desk").c_str(), F_OK), "\"desk off\" from the computer: the file is gone and the pattern is back");
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("next\n", f), fclose(f);
  check(until([&] { return pattern != pattern_was; }) && pattern == px::next_show(pattern_was, false), "\"next\" in the `say` file moves on to the next show pattern");
  const uint32_t clicks_were = click::started;
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("click tap=4 6 4\nclick list\n", f), fclose(f);
  check(until([&] { return click::started == clicks_were + 1 && !access((run + "/click").c_str(), F_OK); }) && until([] { return !hw::click_is_in(); }),
        "\"click tap=4 6 4\" in the `say` file sets the tap's click and plays it once; \"click list\" writes the file `click`");
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("click tap\nclick ask\n", f), fclose(f);
  check(until([&] { return click::started == clicks_were + 2; }) && until([] { return !hw::click_is_in(); }), "a tap asked for while a click's field would still be at the sensors is not taken; another kind is");
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("osd l\n", f), fclose(f);
  check(until([] { return osd::now.open; }), "\"osd l\" there is a press of the on-screen menu's knob: the menu opens");
  {
    // Up and down in the menu (toy.h: firmware). "osd j" is a click down, "osd k" a click up, as the drum's are.
    const auto key = [&](const char *line) { if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs(line, f), fclose(f); };
    const auto at = [](const char *name) { return &menu::ITEMS[osd::now.cur] == &menu::item(name); };
    const menu::Item &speed = menu::item("speed");
    key("osd j\n");
    const bool down1 = until([&] { return at("level"); });
    key("osd j\n");
    const bool down2 = until([&] { return at("speed"); });
    key("osd l\n");
    const bool held = until([] { return osd::now.held; });
    const int was = menu::get(speed);
    key("osd k\n");
    const bool more = until([&] { return menu::get(speed) > was; });
    const int high = menu::get(speed);
    key("osd j\n");
    const bool less = until([&] { return menu::get(speed) < high; });
    key("osd l\n");
    const bool let_go = until([] { return !osd::now.held; });
    key("osd k\n");
    const bool up = until([&] { return at("level"); });
    check(down1 && down2 && held && more && less && let_go && up, "in the menu down is down the list and up is up it; with an item held, up is more of it and down is less");
  }
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("osd h\n", f), fclose(f);
  check(until([] { return !osd::now.open; }), "\"osd h\" is its back button: the menu closes");
  // the Settings app's Panel page: a step either way, the action, and the list of every setting
  const int rate_was = rate_kbps, section_was = section;
  auto listed = [&](const char *line) { // the `knobs` file has this line's words at the start of a line
    char text[200];
    bool has = false;
    if (FILE *f = fopen((run + "/knobs").c_str(), "r")) {
      while (fgets(text, sizeof text, f)) has |= !strncmp(text, line, strlen(line)) && text[strlen(line)] == ' ';
      fclose(f);
    }
    return has;
  };
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("data rate=-\nPWM section=+\nre-init panel\nlist\n", f), fclose(f);
  char want[60];
  snprintf(want, sizeof want, "data rate=%d", menu::step125(rate_was, -1));
  check(until([&] { return listed(want); }) && rate_kbps == menu::step125(rate_was, -1) && section == (section_was < 1024 ? section_was * 2 : 1024) && listed("DCLK edges=both"),
        "\"data rate=-\" and \"PWM section=+\" there are one step each, and \"list\" writes every setting to the `knobs` file");
  setenv("HUBBA_REBOOT", ("touch " + run + "/rebooted").c_str(), 1); // (the board's own would be "systemctl reboot")
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("reboot\n", f), fclose(f);
  check(until([&] { return access((run + "/rebooted").c_str(), F_OK) == 0; }), "\"reboot\" in the `say` file runs the reboot's command (the Settings app's Reboot: Hubba is root, the desktop is not)");
  setenv("HUBBA_POWEROFF", ("touch " + run + "/powered-off").c_str(), 1); // (the board's own would be "systemctl poweroff")
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("power off\n", f), fclose(f);
  check(until([&] { return access((run + "/powered-off").c_str(), F_OK) == 0; }) && access((run + "/rebooted").c_str(), F_OK) == 0, "\"power off\" runs the power-off's command, and not the reboot's again (Settings' Power off, the desktop's Off after)");
  { // the desktop's "Sleep after": the panel put out and brought back while Hubba runs (board/link.h: panel_sleep)
    const uint32_t pad_was = hw::pad_last[0];
    const auto pin0 = [] { return (uint32_t)hw::pads[hw::PINS[0].pad / 4]; };
    setenv("HUBBA_KEYHOLD", "exec sleep 20", 1); // (the board's own holds logind's lock on the power key)
    if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("panel off\n", f), fclose(f);
    check(until([&] { return hw::panel_out; }) && !hw::panel_powered() && pin0() == hw::PAD_HELD_LOW && pad_was != hw::PAD_HELD_LOW,
          "\"panel off\" in the `say` file: the panel's pins held low and its supply off, Hubba still running");
    const bool holds = until([&] { return desk::key_holder > 0; }); // (begun at Hubba's next look, a fiftieth of a second on)
    const pid_t holder = desk::key_holder;
    check(holds && !kill(holder, 0), "...and the power key's holder is running: while the panel sleeps the key is not logind's");
    if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("panel on\n", f), fclose(f);
    check(until([&] { return !hw::panel_out; }) && hw::panel_powered() && pin0() == pad_was && hw::pad_last[0] == pad_was, "\"panel on\": the supply back, and each pin's pad as it was");
    check(desk::key_holder == holder && !kill(holder, 0), "just woken, the holder is still there: the press that woke it finds the key held");
    const auto gone = [&] { return desk::key_holder < 0; };
    check((until(gone) || until(gone)) && kill(holder, 0), "two seconds on it is gone, and the key is logind's again"); // (until() itself waits two seconds)
    setenv("HUBBA_KEY_OURS_S", "1", 1); // (150 s on the board)
    if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("key ours\n", f), fclose(f);
    const bool ours = until([&] { return desk::key_holder > 0; });
    const pid_t held = desk::key_holder;
    check(ours && !kill(held, 0) && !hw::panel_out, "\"key ours\" (the desktop, once a minute): the holder runs with the panel lit: the button is the desktop's, not logind's");
    check((until(gone) || until(gone)) && kill(held, 0), "...and with no word of the desktop for its time (1 s here) the key is logind's again");
    if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("panel off\n", f), fclose(f);
    const bool out = until([&] { return hw::panel_out; });
    if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("re-init panel\n", f), fclose(f);
    check(out && until([&] { return !hw::panel_out; }) && hw::panel_powered() && pin0() == pad_was, "\"re-init panel\" brings it back too (A and B held five seconds: with the desktop hung)");
  }
  if (FILE *f = fopen((run + "/say").c_str(), "w")) fputs("data rate=+\nPWM section=-\nsave settings=+\n", f), fclose(f);
  check(until([&] { return rate_kbps == rate_was && section == section_was; }), "and the steps back; an action's name with a + does nothing");
  close(open((run + "/desk").c_str(), O_WRONLY | O_CREAT, 0666));
  until([] { return desk::on.load(); });
  const int shown = pattern_before_video;
  menu::set_by_text("pattern", "life"), apply(FX_FRAME);
  check(until([] { return !desk::on; }) && access((run + "/desk").c_str(), F_OK) && shown != px::USB_VIDEO, "a pattern chosen while the desktop shows ends the desktop");

  printf("the magnet probe:\n");
  fit_start("tmag", -1, nullptr); // (HUBBA_MODEL: sensors made of software)
  FitNow f = fit_now();
  for (int ms = 0; ms < 4000 && !f.zeroed; ms += 10) usleep(10000), f = fit_now();
  const float magnet[3] = {20, -10, 30}, moment[3] = {1500, -2500, 9000};
  fit_say("strength=9460"); // (as the calibration hands it over. With none given the locator holds the probe's own, half as much again, until near fits by four sensors measure this one: and none is that near here)
  fit_model_magnet(magnet, moment);
  for (int ms = 0; ms < 4000 && !(f.valid && f.held > 0); ms += 10) usleep(10000), f = fit_now();
  usleep(300000);
  while (recv(input, got, sizeof got - 1, 0) > 0) {} // (whatever came before the fit settled)
  float x = 0, y = 0, z = 0, bar = 99, at_x = 0, at_y = 0, high = 0;
  int ok = 0;
  const bool came = until([&] {
    const ssize_t len = recv(input, got, sizeof got - 1, 0);
    return len > 0 && (got[len] = 0, sscanf(got, "f %f %f %f %d %f %f %f %f", &x, &y, &z, &ok, &bar, &at_x, &at_y, &high) == 8);
  });
  char what[240];
  snprintf(what, sizeof what, "a made-up magnet at (20, -10, 30) reaches the input socket as \"%s\"", came ? got : "nothing");
  check(came && ok == 1 && fabsf(x - 20) < 1 && fabsf(y + 10) < 1 && fabsf(z - 30) < 1 && bar < 5, what);
  // uncalibrated, the picture's top at the panel's left: pixel (67 + y / 1.25, 79.5 + x / 1.25), and the glass 10 mm in front of the sensors
  check(fabsf(at_x - 59) < 1 && fabsf(at_y - 95.5f) < 1 && fabsf(high - 20) < 1, "with where that is on the picture, pixel (59, 95.5), and its height over the glass, 20 mm");
  float mag[12] = {};
  int numbers = 0;
  if (FILE *m = fopen((run + "/magnet").c_str(), "r")) {
    for (; numbers < 12 && fscanf(m, "%f", mag + numbers) == 1; numbers++) {}
    fclose(m);
  }
  check(numbers == 12 && fabsf(mag[0] - 20) < 1 && mag[3] == 1 && fabsf(mag[5] - 59) < 1 && fabsf(mag[10] - 0.95f) < 0.05f, "and the file `magnet` has the same and the moment's direction, for other programs");
  // the probe's light: over the X screen, at the probe's place, in the arrow's stead
  close(open((run + "/desk").c_str(), O_WRONLY | O_CREAT, 0666));
  until([] { return desk::on.load(); });
  auto lit_at = [&](int px_, int py_) { // the panel's picture there is not the X screen's own colour, dimmed (the made-up screen of above)
    const uint8_t *p = at(px_, py_);
    return p[0] != at(2, 2)[0] || p[1] != at(2, 2)[1] || p[2] != at(2, 2)[2];
  };
  const bool same_far = !memcmp(at(2, 2), at(120, 20), 3); // (the made-up screen is one colour there: the comparison means something)
  const bool lit = until([&] { return lit_at(59, 95); });
  // (the fit's first answers of a magnet that is suddenly there can be elsewhere, and the light of them fades for a third of a second: a second for that)
  const uint64_t settled = hw::now_us() + 1000000;
  until([&] { return hw::now_us() > settled; });
  check(same_far && lit && lit_at(59, 95) && !lit_at(120, 20) && !lit_at(20, 150), "the probe's light is laid over the screen where the probe is, and nowhere else");
  if (FILE *f2 = fopen((run + "/say").c_str(), "w")) fputs("fit glow on=off\nglow list\n", f2), fclose(f2);
  bool listed_off = false;
  check(until([&] {
          char text[80];
          if (FILE *g = fopen((run + "/glow").c_str(), "r")) {
            while (fgets(text, sizeof text, g)) listed_off |= !strcmp(text, "on=off # off on\n");
            fclose(g);
          }
          return listed_off && !lit_at(59, 95);
        }),
        "\"fit glow on=off\" in the `say` file puts it out, and \"glow list\" lists its levers in the file `glow`");

  // The lock between the main loop and the pictures' thread (board/Arduino.h). One thread here does as the pictures'
  // thread does while the probe's light is on: takes the lock, works two milliseconds, lets go, and takes it again at
  // once. The other asks for it as the main loop does, five times; the longest it waits must be a few pictures, not for
  // as long as the first cares to go on. (2026-12-13, on the board: the main loop waited up to twelve seconds for it,
  // and in that time no fit went to the desktop: the tap's ring showed and no click came.)
  printf("the frame lock:\n");
  {
    auto_init_recursive_mutex(lock);
    std::atomic<bool> stop{false};
    const auto now = [] { return std::chrono::steady_clock::now(); };
    std::thread pictures([&] {
      for (const auto until = now() + std::chrono::seconds(4); !stop && now() < until;) { // (four seconds and no more: a lock that fails this fails it, and does not hang)
        recursive_mutex_enter_blocking(&lock);
        for (const auto busy = now() + std::chrono::milliseconds(2); now() < busy;) {}
        recursive_mutex_exit(&lock);
      }
    });
    double longest_ms = 0;
    for (int n = 0; n < 5; n++) {
      board::nap_us(20000);
      const auto asked = now();
      recursive_mutex_enter_blocking(&lock);
      longest_ms = std::max(longest_ms, std::chrono::duration<double, std::milli>(now() - asked).count());
      recursive_mutex_exit(&lock);
    }
    stop = true, pictures.join();
    printf("        (the longest wait for it: %.1f ms)\n", longest_ms);
    check(longest_ms < 100, "a thread that asks for the frame lock has it within a few pictures, while another takes it again and again without a pause");
  }

  // The knob's reading, steadied (board/Arduino.h: Steadied), fed readings scattered as that board's are: 232 about
  // their mean, each unlike the last, 125 a second. main.cpp takes a reading more than 40 from the one it holds as a turn.
  {
    board::Steadied knob;
    uint32_t dice = 99;
    int out = 0, held = -1, turns_seen = 0, worst = 0;
    const auto read = [&](int mean) {
      dice = dice * 1664525u + 1013904223u;
      out = knob.step(std::min(4095, std::max(0, mean + (int)(dice >> 16) % 805 - 402)));
      if (held < 0 || abs(out - held) > 40) held = out, turns_seen++;
    };
    for (int n = 0; n < 5 * 125; n++) read(3671);
    turns_seen = 0;
    for (int n = 0; n < 60 * 125; n++) read(3671), worst = std::max(worst, abs(out - 3671)); // a minute of a knob left alone
    const int still_turns = turns_seen, still_worst = worst;
    for (int n = 0; n < 125; n++) read(2000); // turned a long way: a second later it is there, to within the quick mean's scatter
    const int after_turn = abs(out - 2000);
    for (int n = 0; n < 5 * 125; n++) read(2000);
    const int settled = abs(out - 2000);
    for (int n = 0; n < 16 * 125; n++) read(2100); // a small turn, under MOVED: followed, in seconds
    const int small = abs(out - 2100);
    char knob_line[300];
    snprintf(knob_line, sizeof knob_line, "the knob's readings, scattered 232 about their mean, are steadied: left alone for a minute main.cpp sees no turn (%d seen, at most %d off); turned a long way it is there a second later (%d off, then %d); a small turn is followed within sixteen seconds (%d off)", still_turns, still_worst, after_turn, settled, small);
    check(still_turns == 0 && still_worst < 40 && after_turn < 120 && settled < 40 && small < 40, knob_line);
    // The knob's two stops (board/Arduino.h: knob_spread). At the top the readings clip at 4095 (this is that
    // evening's: a mean of 4000), so the steadied reading alone is one of main.cpp's 64 steps short of the last.
    int top_low = 4095, top_raw = 0, bottom_high = 0;
    for (int n = 0; n < 5 * 125; n++) read(4100);
    for (int n = 0; n < 60 * 125; n++) read(4100), top_low = std::min(top_low, board::knob_spread(out)), top_raw = std::max(top_raw, out);
    for (int n = 0; n < 5 * 125; n++) read(0);
    for (int n = 0; n < 60 * 125; n++) read(0), bottom_high = std::max(bottom_high, board::knob_spread(out));
    const int middle = board::knob_spread((board::knob_low + board::knob_high) / 2);
    snprintf(knob_line, sizeof knob_line, "the knob's two stops are the two ends: at the top, where the readings clip (steadied, %d at the most: step %d of 63), main.cpp is handed no less than %d for a minute; at the bottom, its readings scattered as widely, no more than %d; half way between the two %d", top_raw, top_raw >> 6, top_low, bottom_high, middle);
    check(top_raw < 4032 && top_low == 4095 && bottom_high == 0 && abs(middle - 2047) <= 2, knob_line);
  }
  // The toy's controls (toy.h), on lines made of software: a line is a bit of the model's GPIO words, high with nothing on it.
  printf("the toy's controls:\n");
  const auto line_is = [](int n, bool is_high) {
    volatile uint32_t &word = toy::level_word(toy::LINES[n]);
    const uint32_t bit = 1u << (toy::LINES[n].line % 32);
    word = is_high ? word | bit : word & ~bit;
  };
  const auto pressed = [&](int n, bool down) { line_is(n, down == bool(toy::turned_over >> n & 1)); }; // a button down: its line low, or high if it was found closed at rest (toy_pins.h: REST_AS_FOUND)
  std::string others; // every line that reached the socket and was not the probe's
  const auto heard = [&](const char *want) { // that line comes (the probe's own go by meanwhile)
    return until([&] {
      const ssize_t len = recv(input, got, sizeof got - 1, 0);
      if (len <= 0) return false;
      got[len] = 0;
      if (*got != 'f') others += got, others += '|';
      return !strcmp(got, want);
    });
  };
  const auto pause = [&](int ms) {
    const uint64_t end = hw::now_us() + ms * 1000ull;
    until([&] { return hw::now_us() > end; });
  };
  while (recv(input, got, sizeof got - 1, 0) > 0) {}
  heard("nothing of the kind"); // two seconds of nobody touching anything
  check(others.empty(), "with nothing on any line, nothing is sent: an unwired control is one nobody touches");
  line_is(toy::BALL_RIGHT, false);
  const bool right1 = heard("roll 0 0 0 1");
  pause(150), line_is(toy::BALL_UP, false);
  const bool up1 = heard("roll 1 0 0 0");
  pause(150), line_is(toy::BALL_UP, true), pause(5), line_is(toy::BALL_UP, false), pause(5), line_is(toy::BALL_UP, true); // three steps up, five milliseconds apart: a flick
  int flick = 0;
  for (int u, d, l, r; heard("-") || true;) { // (whatever comes in the next two seconds)
    for (size_t at = 0; (at = others.find("roll ", at)) != std::string::npos; at++)
      if (sscanf(others.c_str() + at, "roll %d %d %d %d", &u, &d, &l, &r) == 4 && !d && !l && !r) flick += u;
    break;
  }
  char toy_line[300];
  snprintf(toy_line, sizeof toy_line, "the ball: each line's steps go as \"roll U D L R\" (a step of the line called right is \"roll 0 0 0 1\", of up \"roll 1 0 0 0\"), and three quick steps count for more than three (%d with the first two)", flick);
  check(right1 && up1 && flick > 1 + 3, toy_line);
  const uint32_t clicks_before_push = click::started;
  others.clear(), line_is(toy::BALL_PUSH, false);
  const bool down = heard("b 1 1"), felt = until([&] { return click::started == clicks_before_push + 1; });
  line_is(toy::BALL_PUSH, true);
  check(down && felt && heard("b 1 0") && click::started == clicks_before_push + 1, "the ball pressed is the left button down, with one click to feel as it goes down; let go it is up: it drags");
  line_is(toy::DRUM_PUSH, false);
  const bool drum_down = heard("k KP_Enter 1");
  line_is(toy::DRUM_PUSH, true);
  check(drum_down && heard("k KP_Enter 0"), "the drum's own press is the key KP_Enter, down while it is down");
  others.clear(), pause(300);
  const bool rests = others.find("k F1") == std::string::npos; // A, on its normally-closed contact, is not down at rest
  pressed(toy::A, true);
  const bool a_down = heard("k F1 1");
  others.clear(), pause(900); // held most of a second: nothing more is said (a game holds it; it is not "home")
  const bool held_quiet = others.empty();
  pressed(toy::A, false);
  const bool a_up = heard("k F1 0");
  pressed(toy::B, true);
  const bool b_down = heard("k F2 1");
  pressed(toy::B, false);
  check(rests && a_down && held_quiet && a_up && b_down && heard("k F2 0"), "A and B are the keys F1 and F2: down while the button is down (A, found closed at rest, is read the other way round), up when it is let go, and holding one is nothing else");
  // A's rest is followed: held (or stuck, or its line's rest changed) for ten seconds, it is let go without a hand; and what
  // was "down" is then its rest, so the line going back is a press, which is let go ten seconds later in its turn
  pressed(toy::A, true);
  const bool stuck_down = heard("k F1 1");
  others.clear();
  for (int n = 0; n < 5; n++) pause(1800); // nine seconds: still down
  const bool still = others.find("k F1 0") == std::string::npos;
  const bool let_go = heard("k F1 0"); // ten seconds
  pressed(toy::A, true); // (the same level as it has had all along: now its rest. Nothing.)
  others.clear(), pause(500);
  check(stuck_down && still && let_go && others.find("k F1") == std::string::npos, "A read as down for ten seconds is let go by itself, and that level is its rest from then on");
  pressed(toy::A, true), pressed(toy::B, true);
  others.clear(), pause(1800), pause(1800);
  const bool not_yet = others.find("main") == std::string::npos; // (three and a half seconds of both: nothing yet)
  const bool both_held = heard("main"); // (five seconds of both)
  others.clear(), pause(1500);
  const bool once = others.find("main") == std::string::npos;
  pressed(toy::A, false), pressed(toy::B, false);
  check(not_yet && both_held && once && heard("k F2 0"), "A and B held together for five seconds, and not for three and a half: \"main\" to the desktop, once (out to its first screen), and the panel's set-up written again");
  // A button's line on one of the ball's wires (Kevin's A was on P2.05's, 2026-12-19): B made to do whatever the line
  // called left does. The first steps may be taken for a press; after two together it is nobody's button, and the
  // table says whose line it copies. On a wire of its own again (the two differ), it is a button once more.
  const auto read_table = [&] {
    std::string table;
    if (FILE *t = fopen((run + "/controls").c_str(), "r")) {
      for (char row[200]; fgets(row, sizeof row, t);) table += row;
      fclose(t);
    }
    return table;
  };
  const auto both_are = [&](bool is_high) { line_is(toy::B, is_high), line_is(toy::BALL_LEFT, is_high); };
  for (int n = 0; n < 6; n++) both_are(n & 1), pause(40);
  heard("-"), others.clear(); // (two seconds: whatever those made is taken off the socket)
  for (int n = 0; n < 6; n++) both_are(n & 1), pause(40);
  heard("-"); // (two seconds again: all that these six steps made is in `others`; the table is long written)
  const bool quiet = others.find("k F2") == std::string::npos && others.find("roll 0 0 ") != std::string::npos, says_so = read_table().find("B\tP2.27\tcopies ball left\t") != std::string::npos;
  line_is(toy::BALL_LEFT, false), pause(50); // the ball's line alone
  pressed(toy::B, true);
  const bool again = heard("k F2 1");
  pressed(toy::B, false);
  check(quiet && says_so && again && heard("k F2 0"), "a button whose line does what a line of the ball does is on that wire: no key from it, the table says which line it copies, and once the two differ it is a button again");
  line_is(toy::BALL_LEFT, true);
  // A line of the ball that flickers (Kevin's ball right, 2026-12-25: at rest its pin changed thousands of times a
  // second, high in about a third of the looks): half a second of that is nobody rolling and the table says so; once
  // the line has stood, its steps count again. Without toy.h's rule the half second is 112 steps here (tried with the rule switched off).
  const auto right_steps = [&] { // the steps of the line called right in everything that came in the next two seconds
    heard("-");
    int steps = 0;
    for (size_t at = 0; (at = others.find("roll ", at)) != std::string::npos; at++)
      if (int u, d, l, r; sscanf(others.c_str() + at, "roll %d %d %d %d", &u, &d, &l, &r) == 4) steps += r;
    return others.clear(), steps;
  };
  pause(100), right_steps();
  uint32_t dice = 12345;
  bool table_said = false; // (the table is written four times a second: looked at over the flicker's last 150 ms)
  const uint64_t flicker_end = hw::now_us() + 500000;
  until([&] {
    dice = dice * 1664525u + 1013904223u, line_is(toy::BALL_RIGHT, (dice >> 24) % 100 < 36);
    if (!table_said && hw::now_us() > flicker_end - 150000) table_said = read_table().find("ball right\tP2.25\tflickers\t") != std::string::npos;
    return hw::now_us() > flicker_end;
  });
  line_is(toy::BALL_RIGHT, true);
  const int from_flicker = right_steps();
  for (int n = 0; n < 6; n++) line_is(toy::BALL_RIGHT, n & 1), pause(5);
  const int from_roll = right_steps();
  line_is(toy::BALL_RIGHT, true), pause(50), right_steps();
  // A step that comes with a burst (a slow roll over a Hall switch's edge: ten changes a millisecond apart, then the
  // other level), and the roll going on at once, a step every 8 ms: the burst's step counts, and the roll's steps
  // count again 32 ms after the burst, without the line ever standing still for that long.
  for (int n = 0; n < 11; n++) line_is(toy::BALL_RIGHT, n & 1), pause(1); // (ends low: the other level)
  for (int n = 0; n < 12; n++) pause(8), line_is(toy::BALL_RIGHT, n & 1);
  const int from_burst = right_steps();
  line_is(toy::BALL_RIGHT, true), pause(50), right_steps();
  char flicker_line[400];
  snprintf(flicker_line, sizeof flicker_line, "a line of the ball that flickers is nobody rolling (%d steps from half a second of it; the table calls it \"flickers\"), once it has stood its steps count again (%d from six quick ones), and a roll that began with a burst is not lost (%d from a burst and twelve steps 8 ms apart)", from_flicker, from_roll, from_burst);
  check(from_flicker <= 40 && table_said && from_roll >= 6 && from_burst >= 6, flicker_line); // (from 1 to 21 in ten runs: this flicker is as quick as the loop here turns, slower and less even than the pin's; 112 with no rule)
  // main.cpp's own controls (here by the keys that stand in for them): the desktop's while it has the panel
  until([] { return desk::on.load(); });
  control_key('j');
  const bool wheel = heard("b 5 1;b 5 0");
  control_key('l');
  const bool ok_key = heard("k Return 1;k Return 0");
  control_key('h');
  const bool back_key = heard("k Escape 1;k Escape 0");
  control_key('L'), control_key('k');
  const bool keys_too = heard("kbd"), wheel_up = others.find("b 4 1;b 4 0") != std::string::npos || heard("b 4 1;b 4 0");
  touched.hold[BACK] = touched.hold[BACK] + 1; // (Back held: no key stands in for it)
  const bool back_held = heard("home");
  check(wheel && ok_key && back_key && keys_too && wheel_up && back_held && !osd::now.open, "with the desktop showing, the drum is the wheel, OK is Return, Back is Escape, OK held the keyboard, Back held \"home\": and Hubba's own menu stays shut");
  // The drum itself (toy.h, ctl::Floating): three legs joined two at a time, a place a detent, on lines made of software
  // (B to C is B's line low, A to C is A's, A to B what the model says is joined: toy::model_joined). Where it lies at
  // the start is no click; then every place on is a click of the wheel on and every place back one back, the contact
  // flickering as it closes or not.
  const auto drum_is = [](int place) { // 0: B to C, 1: A to C, 2: A to B, -1: none, on its way
    const auto level = [](unsigned pin, bool high) {
      volatile uint32_t &word = hw::gpio_reg(pin, 0x20);
      word = high ? word | hw::line_bit(pin) : word & ~hw::line_bit(pin);
    };
    noInterrupts(); // (the timer's look kept out: all three change at once)
    level(PIN_ENC_B, place != 0), level(PIN_ENC_A, place != 1), toy::model_joined = place == 2;
    interrupts();
  };
  const auto count = [&](const char *what) {
    int found = 0;
    for (size_t from = 0; (from = others.find(what, from)) != std::string::npos; from++) found++;
    return found;
  };
  heard("-"), others.clear();
  drum_is(0), pause(40);
  for (const int to : {1, 2, 0, 1}) { // four detents on
    drum_is(-1), pause(3);
    for (int flicker = 0; flicker < 3; flicker++) drum_is(to), pause(1), drum_is(-1), pause(1);
    drum_is(to), pause(40);
  }
  heard("-"); // (taken off the socket before the next ones: the Mac's holds eight such lines and drops the ninth)
  for (const int to : {0, 2, 1, 0, 2}) drum_is(-1), pause(3), drum_is(to), pause(40); // five back, and it lies at A to B
  heard("-");
  const int drum_on = count("b 5 1;b 5 0"), drum_back = count("b 4 1;b 4 0");
  if (drum_on != 4 || drum_back != 5) printf("        (the drum: %d on, %d back: %s)\n", drum_on, drum_back, others.c_str());
  check(drum_on == 4 && drum_back == 5 && !osd::now.open, "the drum, three legs and no common one: where it lies at the start is no click, then a click of the wheel for every detent, four on and five back, flickering contacts and all");
  pause(400); // (the table is written four times a second at the most)
  const std::string table = read_table();
  check(table.find("drum\tP1.34 P1.35\tA B\t") != std::string::npos && table.find("A\tP2.01\topen\t3 presses\n") != std::string::npos && table.find("drum push\tP2.29\topen\t1 presses\n") != std::string::npos && table.find("ball up\tP2.03\thigh\t4 steps\n") != std::string::npos &&
            table.find("tilt\tP2.09 P2.11\tno chip answers\t\n") != std::string::npos && access((run + "/tilt").c_str(), F_OK),
        "the file `controls` lists every control with its pin, what it reads and how often it has moved; with no tilt chip there is no `tilt` file");
  // Each control its own kind of click (Kevin, 2026-12-26: "add separate options for A, B, drum click, ball movement, ball
  // click"): with every kind's relay off but one, that kind's control begins a click and no other control does; three steps
  // of the ball five milliseconds apart are one click of its roll (toy.h: ROLL_GAP_MS), and none while that kind is off.
  const auto begun_by = [&](const char *only, auto does) { // -> the clicks begun by does() with `only` the one kind on a relay
    click::say("relays a=off b=off drum=off ball=off roll=off press=off step=off tap=off ask=off");
    char one[40];
    snprintf(one, sizeof one, "relays %s=soft", only), click::say(one);
    pause(300);
    const uint32_t before = click::started;
    does(), pause(200);
    return click::started - before;
  };
  const auto push = [&](int n) { return [&, n] { pressed(n, true), pause(60), pressed(n, false); }; };
  const auto roll = [&] { for (int n = 0; n < 3; n++) line_is(toy::BALL_UP, !(toy::level_word(toy::LINES[toy::BALL_UP]) >> (toy::LINES[toy::BALL_UP].line % 32) & 1)), pause(5); };
  const bool own_kinds = begun_by("a", push(toy::A)) == 1 && begun_by("b", push(toy::B)) == 1 && begun_by("drum", push(toy::DRUM_PUSH)) == 1 && begun_by("ball", push(toy::BALL_PUSH)) == 1 && begun_by("roll", roll) == 1;
  const bool no_others = begun_by("b", push(toy::A)) == 0 && begun_by("a", push(toy::B)) == 0 && begun_by("ball", push(toy::DRUM_PUSH)) == 0 && begun_by("drum", push(toy::BALL_PUSH)) == 0 && begun_by("a", roll) == 0;
  // A click as long as the gap between a roll's clicks would hold the coil in for the whole roll: the gap is twice the
  // click's length at the least (toy.h; 2026-12-27, with the lengths' range up to the coil's most). The same roll, a
  // step every 5 ms for a quarter of a second, with "soft" at 12 ms (the gap: 40) and at 40 (the gap: 80).
  const auto long_roll = [&] { for (int n = 0; n < 48; n++) line_is(toy::BALL_UP, !(toy::level_word(toy::LINES[toy::BALL_UP]) >> (toy::LINES[toy::BALL_UP].line % 32) & 1)), pause(5); };
  click::say("long 12");
  const int clicks_short_gap = begun_by("roll", long_roll);
  click::say("long 40");
  const int clicks_long_gap = begun_by("roll", long_roll);
  click::say("long 12");
  char gap_line[200];
  snprintf(gap_line, sizeof gap_line, "a long click leaves the coil time out: the same roll is %d clicks of 12 ms and %d of 40 ms (the gap between them twice the click's length at the least)", clicks_short_gap, clicks_long_gap);
  check(own_kinds && clicks_short_gap >= 5 && clicks_long_gap >= 2 && clicks_long_gap <= clicks_short_gap - 2, gap_line);
  click::say("relays press=both a=both b=both drum=both ball=both roll=off step=main tap=main ask=main"); // (as they come)
  pause(300);
  while (recv(input, got, sizeof got - 1, 0) > 0) {}
  others.clear();
  check(own_kinds && no_others, "A, B, the drum's press, the ball's press and the ball's roll each begin their own kind of click and no other's; three quick steps of a roll are one click");
  if (FILE *f3 = fopen((run + "/desk").c_str(), "r")) fclose(f3), unlink((run + "/desk").c_str());
  until([] { return !desk::on; });
  control_key('l');
  check(until([] { return osd::now.open; }), "with Hubba's patterns showing, OK opens Hubba's own menu as it always did");
  { // The drum in Hubba's own menu goes the same way whichever edge the picture's top is at (toy.h: it is not turned)
    const int at = osd::now.cur;
    const bool turn_was = px::turn;
    px::turn = true;
    drum_is(-1), pause(3), drum_is(0), pause(40); // (it lay at A to B: this is one detent on)
    const bool down = until([&] { return osd::now.cur == at + 1; });
    px::turn = false;
    pause(700); // (a click soon after another is worth several: toy.h's boost)
    const int then = osd::now.cur;
    drum_is(-1), pause(3), drum_is(1), pause(40); // one more on
    const bool down_too = until([&] { return osd::now.cur > then; });
    px::turn = turn_was;
    if (!down || !down_too) printf("        (the pick was at %d, then at %d, is at %d)\n", at, then, osd::now.cur);
    check(down && down_too, "in Hubba's own menu a detent of the drum on is one down the list, with the picture's top at the panel's right edge and at its left");
  }

  printf(failed ? "\n%d FAILED\n" : "\nAll of it passed.\n", failed);
  fflush(stdout);
  if (system(("rm -rf " + run).c_str())) perror(dir); // (its own folder under /tmp, made above)
  _exit(failed != 0); // (the threads are not worth stopping one by one)
}
