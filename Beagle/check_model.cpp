// ../src/main.cpp on the board layer, with the model of the PRUs in place of the PRUs
// (board/link.h), and a socket in place of the serial port. It checks what the layer hands
// to PRU0 and PRU1 and in what order: the things that would be wrong without anything
// looking wrong. It runs anywhere (the Mac, the board); it says nothing about the firmwares
// or the pins, which is check_pins.cpp's on the board.
//   make check
#include "Arduino.h"

#include "../src/main.cpp"

#include <sys/socket.h>

static int failed, host;
static void check(bool ok, const char *what) {
  printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
  failed += !ok;
}
// What the PRUs have done since the last call, once PRU0 has nothing left.
static std::vector<uint16_t> done() {
  hw::wait_for(hw::data_idle, 5000000);
  std::lock_guard<std::mutex> held(hw::model::sent_lock);
  std::vector<uint16_t> all;
  return all.swap(hw::model::sent), all;
}
static std::vector<uint16_t> bytes_of(const std::vector<uint16_t> &all) { // without the pass marks
  std::vector<uint16_t> bytes;
  for (const uint16_t what : all)
    if (what != hw::model::PASS) bytes.push_back(what);
  return bytes;
}
// The computer's end of the serial port: a thread reads all the time, as a tool would
// (with nobody reading, the board end drops what does not fit).
static std::mutex heard_lock;
static std::string heard;
static std::string hear(bool forget = false) {
  std::lock_guard<std::mutex> held(heard_lock);
  std::string all = heard;
  if (forget) heard.clear();
  return all;
}
// A command as tools/knob.py sends it; the text before the answer, and whether it was taken.
static bool host_says(const char *line, std::string *text = nullptr) {
  const std::string out = std::string("\x03") + line + "\n";
  hear(true);
  if (write(host, out.data(), out.size()) != (ssize_t)out.size()) return false;
  std::string got;
  for (const uint64_t until = hw::now_us() + 5000000; hw::now_us() < until;) {
    loop();
    got = hear();
    if (!got.empty() && (got.back() == 0x06 || got.back() == 0x15)) break;
  }
  if (text) *text = got;
  return !got.empty() && got.back() == 0x06;
}

int main() {
  setenv("HUBBA_MODEL", "1", 1);
  char dir[] = "/tmp/hubba-check-XXXXXX";
  if (!mkdtemp(dir)) return perror(dir), 1;
  board::dir = dir;
  int ends[2];
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) return perror("socketpair"), 1;
  fcntl(ends[0], F_SETFL, O_NONBLOCK);
  board::serial_fd = ends[0], host = ends[1];
  std::thread([] {
    char buf[4096];
    for (ssize_t n; (n = read(host, buf, sizeof buf)) > 0;) {
      std::lock_guard<std::mutex> held(heard_lock);
      heard.append(buf, n);
    }
  }).detach();
  if (!hw::begin()) return 1;
  hw::model::record = true;
  board::threads.emplace_back([] {
    setup1();
    while (!board::stopping) loop1(), board::nap_us(50);
  });

  printf("start-up (setup(): the config, then the first frame):\n");
  setup();
  std::vector<uint16_t> all = done(), sent = bytes_of(all);
  // confirm (14 LAT, a zero), the config (480, a zero), the frame, a zero, VSYNC (3 LAT, a zero)
  const size_t config_at = 15, frame_at = config_at + mbi::CHAIN_BITS + 1, vsync_at = frame_at + sizeof stream + 1;
  char line[160];
  snprintf(line, sizeof line, "%zu bytes went to PRU0 (%zu expected)", sent.size(), vsync_at + 4);
  check(sent.size() == vsync_at + 4, line);
  if (sent.size() != vsync_at + 4) return printf("the rest cannot be checked\n"), 1;
  bool level = true, confirm = true, config = true, frame = true, vsync = true;
  for (size_t i = 0; i < sent.size(); i++) level = level && (sent[i] & HB_DCLK) == (i & 1 ? HB_DCLK : 0);
  check(level, "both edges: every byte carries the level DCLK has, so a data write never moves the clock");
  for (size_t i = 0; i < 15; i++) confirm = confirm && (sent[i] & 0x13F) == (hw::model::PARKED | (i < 14 ? mbi::LAT : 0));
  check(confirm, "the confirm command is 14 edges of LAT and a zero, sent while the scan is parked");
  static uint8_t expected[mbi::CHAIN_BITS];
  mbi::encode_config(expected, reg1(), reg2, reg3);
  for (size_t i = 0; i < mbi::CHAIN_BITS; i++) config = config && (sent[config_at + i] & 0x3F) == expected[i];
  check(config && !(sent[frame_at - 1] & 0x3F), "the config write follows it, byte for byte, and a zero");
  for (size_t i = 0; i < sizeof stream; i++) frame = frame && (sent[frame_at + i] & 0x3F) == stream[i];
  check(frame && !(sent[vsync_at - 1] & 0x3F), "the frame's 207,360 bytes come out of the ring as they went in (13 times round it), and a zero");
  for (size_t i = 0; i < 4; i++) vsync = vsync && (sent[vsync_at + i] & 0x13F) == (hw::model::PARKED | (i < 3 ? mbi::LAT : 0));
  check(vsync, "VSYNC is 3 edges of LAT and a zero, sent while the scan is parked");
  int passes_between = 0; // passes finished between the frame's last byte and the VSYNC
  for (size_t i = 0, bytes = 0; i < all.size(); i++) {
    if (all[i] != hw::model::PASS) bytes++;
    else if (bytes > vsync_at - 1 && bytes <= vsync_at) passes_between++;
  }
  snprintf(line, sizeof line, "the VSYNC waits for passes after the frame (%d finished between them; main.cpp asks for 3)", passes_between);
  check(passes_between >= 3, line);
  check(hw::data_idle() && passes > 0 && !*hw::trouble, "PRU0 says all is out; passes are counted; neither PRU failed to answer");
  { // The pass thread asleep between parks (board/Arduino.h: PASS_EARLY_US): a second and a half of the scan, nothing else on.
    // How much of it and how often it woke into a park are this computer's (a busy or slow one wakes late, and it then
    // looks all the time for a while); what is asked for is that it sleeps at all.
    const uint64_t asleep0 = board::pass_asleep_us, t0 = hw::now_us();
    const uint32_t late0 = board::pass_overslept, sleeps0 = board::pass_sleeps, parks0 = hw::rd(HB_S_PARKED);
    board::nap_us(1500000);
    const uint32_t sleeps = board::pass_sleeps - sleeps0, late = board::pass_overslept - late0;
    snprintf(line, sizeof line, "the pass thread sleeps between parks and is awake before the next: %u of its %u sleeps here (%u parks in a second and a half, asleep %.0f %% of it: after a sleep that ran over it looks all the time for %u parks)",
             sleeps - late, sleeps, hw::rd(HB_S_PARKED) - parks0, 100.0 * (board::pass_asleep_us - asleep0) / (hw::now_us() - t0), board::PASS_WATCH);
    check(board::PASS_EARLY_US == 0 || board::pass_sleeps > 0, line);
  }

  printf("rates and edges:\n");
  pattern = px::CHIP_TEST; // a still picture: nothing is sent but what is asked for here
  for (const uint32_t until = millis() + 300; millis() < until;) loop(); // (the page it draws when the port opens, as the tools let go by)
  check(hear().find("\x1b[2J") != std::string::npos, "the menu page is drawn when the port opens");
  snprintf(line, sizeof line, "20000 kbit/s is 13 PRU cycles a symbol, the next slower that there is (%u)", hw::data.cycles);
  check(rate_kbps == 20000 && hw::data.cycles == 13 && hw::rd(HB_D_T) == 13, line);
  check(host_says("data rate=25000") && hw::data.cycles == 10 && hw::rd(HB_D_T) == 10, "\"data rate=25000\" from the computer: 10 cycles a symbol");
  check(host_says("data rate=28000") && hw::data.cycles == 9 && hw::rd(HB_D_T) == 9, "\"data rate=28000\", this build's top: 9 cycles a symbol, PRU0's least (27.8 Mbit/s)");
  host_says("data rate=30000");
  check(rate_kbps == 28000 && hw::data.cycles == 9, "asking for more leaves it at 28000");
  check(host_says("data rate=10") && hw::data.cycles == 25000 && hw::rd(HB_D_N1) == 12495 && hw::rd(HB_D_N2) == 12490, "10 kbit/s: the counted loop, 12500 cycles either side of the edge");
  check(host_says("data rate=25000"), "back to 25000");
  check(hw::scan.cycles == 10 && hw::rd(HB_S_NHI) == 3 && hw::rd(HB_S_NLO) == 1 && hw::rd(HB_S_N16) == 79 && hw::rd(HB_S_PULSES) == gclks_per_row() - 1 && hw::rd(HB_S_ROWS1) == 26,
        "GCLK 25 MHz: 5 cycles high, 5 low, 80 for sixteen half periods; a row's pulses and the 27 rows as main.cpp gave them");
  check(host_says("GCLK=12500") && hw::scan.cycles == 20 && hw::rd(HB_S_NHI) == 8 && hw::rd(HB_S_NLO) == 6 && hw::rd(HB_S_N16) == 159, "GCLK 12.5 MHz: 10 high, 10 low, 160");
  bool sums = true; // whatever the rate, the numbers the PRUs get add up to the cycles meant
  for (uint32_t cycles = 8; cycles <= 300; cycles++) {
    hw::scan.cycles = cycles, hw::scan_run(true);
    sums = sums && 6 + hw::rd(HB_S_NHI) + hw::rd(HB_S_NLO) == cycles && hw::rd(HB_S_NHI) >= 1 && hw::rd(HB_S_NLO) >= 1;
    if (cycles < 9) continue; // (PRU0's least is 9)
    hw::data_rate(hw::PRU_HZ / cycles);
    sums = sums && hw::data.cycles == cycles && (cycles < 17 ? hw::rd(HB_D_T) == cycles : 15 + hw::rd(HB_D_N1) + hw::rd(HB_D_N2) == cycles && hw::rd(HB_D_N1) >= 1 && hw::rd(HB_D_N2) >= 1);
  }
  check(sums, "from 8 to 300 cycles a GCLK period, and from 9 a symbol, are made of exactly that many");
  check(host_says("GCLK=12500") && host_says("data rate=25000"), "(and back)");
  check(hw::rd(HB_S_ROWTAB + 4 * 26) == (1u << 16 | 1u << 15 | 1u << 11) && hw::rd(HB_S_ROWTAB + 4) == 1u << 19 && hw::rd(HB_S_ROWTAB + 4 * 4) == 1u << 18,
        "the row table: row 26 is B, D and E on PRU1's bits 16, 15, 11; row 1 is A on bit 19; row 4 is C on bit 18");
  done();
  check(host_says("DCLK edges=rising only"), "\"DCLK edges=rising only\" from the computer (it sends the frame again)");
  sent = bytes_of(done());
  bool low = sent.size() > sizeof stream;
  for (const uint16_t byte : sent) low = low && !(byte & HB_DCLK);
  check(low, "rising edges only: every byte goes out with DCLK low");
  check(host_says("DCLK edges=both"), "and back to both");
  sent = bytes_of(done());
  level = sent.size() > sizeof stream;
  for (size_t i = 0; i < sent.size(); i++) level = level && (sent[i] & HB_DCLK) == (i & 1 ? HB_DCLK : 0);
  check(level, "both edges again: DCLK's level starts from low and alternates");

  printf("the serial port, the files, the pins:\n");
  std::string text;
  check(host_says("list", &text) && text.find("data rate") != std::string::npos && text.size() > 5000, "\"list\" is answered with every item");
  check(host_says("save", &text) && text.find("Saved and checked") != std::string::npos && !access(board::path("eeprom").c_str(), F_OK) && !access(board::path("knobs").c_str(), F_OK),
        "\"save\" writes the settings and the knobs as files, and reads them back the same");
  check(host_says("controls", &text) && text.find("GP14 encoder A      high (open)") != std::string::npos && text.find("GP21 encoder 2 push high (open)") != std::string::npos,
        "\"controls\": every control reads as not touched");
  for (const uint32_t until = millis() + 700; millis() < until;) loop();
  snprintf(line, sizeof line, "no pot: the open pin follows the pulls (a swing of %d counts)", pot_swing);
  check(!pot_there && pot_swing > 3000, line);
  for (const uint pin : {0u, 6u, 7u, 12u, 13u}) gpio_init(pin), gpio_set_dir(pin, GPIO_OUT), gpio_put(pin, 1), check(gpio_get(pin), "a pin driven high reads high"), gpio_put(pin, 0), check(!gpio_get(pin), "...and low, low");

  check(hw::panel_powered(), "the panel's supply switch is on while Hubba runs");
  hw::panel_power(false);
  check(!hw::panel_powered() && hw::pads[hw::POWER.pad / 4] == hw::PAD_HELD_LOW && hw::power_reg(0x10) >> (hw::POWER.line % 32) & 1,
        "...and off on the way out: the pin an input again, held low");
  hw::panel_power(true);
  check(!hw::click_is_in() && !(hw::click_reg(0x10) >> (hw::CLICK.line % 32) & 1), "the clicker's pin is ours while Hubba runs, and low");
  hw::click_coil(true);
  const bool went_in = hw::click_is_in();
  hw::click_pin(false);
  check(went_in && !hw::click_is_in() && hw::pads[hw::CLICK.pad / 4] == hw::PAD_HELD_LOW && hw::click_reg(0x10) >> (hw::CLICK.line % 32) & 1,
        "...it goes in when asked, and on the way out it is an input again, held low");
  hw::click_pin(true);
  check(!hw::click_is_in(1) && !(hw::click_reg(0x10, 1) >> (hw::CLICKS[1].line % 32) & 1) && hw::pads[hw::CLICKS[1].pad / 4] == 0x00050007 && !hw::has_pin(17),
        "the soft clicker's pin (P2.19, which was Back's: no such pin now) is ours while Hubba runs, and low");
  hw::click_coil(true, 1);
  const bool soft_went_in = hw::click_is_in(1) && !hw::click_is_in();
  hw::click_pin(false);
  check(soft_went_in && !hw::click_is_in(1) && hw::pads[hw::CLICKS[1].pad / 4] == hw::PAD_HELD_LOW && hw::click_reg(0x10, 1) >> (hw::CLICKS[1].line % 32) & 1,
        "...it goes in when asked, the first one staying out, and on the way out it is an input again, held low");
  hw::click_pin(true);
  check(hw::drum_c_held() && hw::pads[hw::DRUM_C.pad / 4] == 0x00050007, "the drum's middle leg's pin is driven low while Hubba runs");
  hw::drum_c_pin(false);
  check(!hw::drum_c_held() && hw::pads[hw::DRUM_C.pad / 4] == hw::PAD_AT_REST && hw::drum_c_reg(0x10) >> (hw::DRUM_C.line % 32) & 1,
        "...and on the way out it is an input again, at rest");
  hw::drum_c_pin(true);

  printf(failed ? "%d FAILED\n" : "all passed\n", failed);
  fflush(stdout);
  if (system((std::string("rm -rf ") + dir).c_str())) perror(dir); // (its own folder under /tmp, made above)
  _exit(failed != 0); // (the threads are not worth stopping one by one)
}
