// Sixteen TMAG5273 Hall sensors read at once: one clock for all, a data line each
// (tmag_pins.h has the pins and the places; tmag-wiring.html the wiring).
//
// The bus is I2C done by hand on seventeen GPIO lines. Every sensor is alone on its own data
// line, so each answers at its factory address (whichever of the four its part number has),
// none has to be re-addressed at each power-up as Testolomew's shared bus needed, and one
// transaction clocks all sixteen: a round of readings is 72 clock pulses, not 16 x 72.
//
// The register recipe is Testolomew's (src/magarray/TMAG5273.cpp, tmag5273Begin): X, Y and Z
// continuously, low-noise, no magnet temperature compensation, INT masked, and the part's
// "1-byte read" mode, in which a bare read returns X, Y, Z and the conversion status.
//
// Nothing of Hubba's board layer is used here, so that fit.cpp (which cannot include it) can:
// on the board the lines are driven through /dev/mem (Board); anywhere else a set of
// sensors made of software stands in (Model), which is also what check_tmag works against.
#pragma once
#include "tmag_pins.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace tmag {

// ---- the seventeen lines ----
struct Bus {
  virtual ~Bus() {}
  virtual void clock(bool high) = 0;
  virtual void data(uint16_t released) = 0; // bit n set: line n is let go (its pull-up, or its sensor, decides); clear: held low
  virtual uint16_t levels() = 0;            // what the sixteen data lines read
  virtual bool clock_reads(bool driven) { return driven; } // what the clock line itself reads (the board: its pin; elsewhere: what it was driven to)
  virtual void wait() = 0;                  // a quarter of a clock period
};

// The board's own pins. Each data line is a GPIO whose output is always low and whose pad's
// driver is switched on and off: a pad register is one line's alone, so nothing here shares a
// register with Hubba's own pins (the GPIO direction registers, which it would, are written
// once, at the start and the end).
struct Board : Bus {
  // a pad in GPIO mode: its receiver on, then the driver off or on, the pull-up or no pull
  static constexpr uint32_t RELEASED = 0x00260007, LOW = 0x00060007, DRIVEN = 0x00050007, AT_REST = 0x00250007;
  volatile uint32_t *pads = nullptr, *gpio[2] = {nullptr, nullptr};
  uint32_t was[N + 1][2] = {};
  uint16_t released = 0xFFFF;
  long quarter_ns = 5000;

  static const Line &line_of(int n) { return n < N ? SDA[n] : SCL; }
  volatile uint32_t &reg(const Line &l, int at) const { return gpio[l.bank][(at + 0x28 * (l.line / 32)) / 4]; }
  static constexpr int DIRECTION = 0x10, SET = 0x18, CLEAR = 0x1C, LEVEL = 0x20;

  // khz: the clock's rate. False if this is not the board, or not root.
  bool begin(int khz = 50) {
#ifdef __linux__
    if (getenv("HUBBA_MODEL")) return false;
    const int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) return false;
    auto map = [&](off_t at) {
      void *m = mmap(nullptr, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, at);
      return m == MAP_FAILED ? nullptr : (volatile uint32_t *)m;
    };
    pads = map(0xF4000), gpio[0] = map(0x600000), gpio[1] = map(0x601000);
    close(fd);
    if (!pads || !gpio[0] || !gpio[1]) return false;
    quarter_ns = 250000 / (khz < 1 ? 1 : khz);
    for (int n = N; n >= 0; n--) { // the clock first, so no data line moves under a clock that is not yet held
      const Line &l = line_of(n);
      const uint32_t bit = 1u << (l.line % 32);
      was[n][0] = pads[l.pad / 4], was[n][1] = l.other ? pads[l.other / 4] : 0;
      if (l.other) pads[l.other / 4] = AT_REST; // the pin's other ball: no pull, no driver (one of them is a PWM's output)
      if (n == N) reg(l, SET) = bit, pads[l.pad / 4] = DRIVEN; // the clock, high
      else reg(l, CLEAR) = bit, pads[l.pad / 4] = RELEASED;    // a data line: low when driven, and not driven
      reg(l, DIRECTION) = reg(l, DIRECTION) & ~bit;
    }
    released = 0xFFFF;
    return true;
#else
    (void)khz;
    return false;
#endif
  }
  void end() { // the pads as they were found, the lines inputs again
    if (!pads) return;
    for (int n = 0; n <= N; n++) {
      const Line &l = line_of(n);
      pads[l.pad / 4] = AT_REST;
      reg(l, DIRECTION) = reg(l, DIRECTION) | 1u << (l.line % 32);
      pads[l.pad / 4] = was[n][0];
      if (l.other) pads[l.other / 4] = was[n][1];
    }
  }
  // A kernel driver that starts after Hubba sets pads of ours its own way: at boot the TechLab LED's PWM takes
  // P1.33's other ball and drives the pin, and parks P1.33's own ball with its receiver off and a pull-down
  // (2026-12-12: S15's line read low from boot on, twice over). Before every look at the lines each pad is
  // put back: the unused balls to rest, the clock driven, a data line as it is being held. (A data line's
  // pad is otherwise written only when the line changes, and a line that reads low is not searched: left
  // alone it would read low for ever.)
  void rest() {
    if (!pads) return;
    for (int n = 0; n <= N; n++) {
      const Line &l = line_of(n);
      const uint32_t held = n == N ? DRIVEN : released >> n & 1 ? RELEASED : LOW;
      if (pads[l.pad / 4] != held) pads[l.pad / 4] = held;
      if (l.other && pads[l.other / 4] != AT_REST) pads[l.other / 4] = AT_REST;
    }
  }
  void clock(bool high) override { reg(SCL, high ? SET : CLEAR) = 1u << (SCL.line % 32); }
  bool clock_reads(bool) override { return reg(SCL, LEVEL) >> (SCL.line % 32) & 1; }
  void data(uint16_t now) override {
    for (uint16_t changed = now ^ released; changed; changed &= changed - 1) {
      const int n = __builtin_ctz(changed);
      pads[SDA[n].pad / 4] = now >> n & 1 ? RELEASED : LOW;
    }
    released = now;
  }
  uint16_t levels() override {
    const uint32_t word[2][3] = {{0, gpio[0][(LEVEL + 0x28) / 4], gpio[0][(LEVEL + 0x50) / 4]}, {gpio[1][LEVEL / 4], 0, 0}}; // the three words the lines are in
    uint16_t all = 0;
    for (int n = 0; n < N; n++) all |= (word[SDA[n].bank][SDA[n].line / 32] >> (SDA[n].line % 32) & 1) << n;
    return all;
  }
  void wait() override {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    const long long until = t.tv_sec * 1000000000LL + t.tv_nsec + quarter_ns;
    do clock_gettime(CLOCK_MONOTONIC, &t);
    while (t.tv_sec * 1000000000LL + t.tv_nsec < until);
  }
};
constexpr bool in_the_three_words() {
  for (const Line &l : SDA)
    if (!(l.bank == 0 ? l.line >= 32 && l.line < 96 : l.line < 32)) return false;
  return true;
}
static_assert(in_the_three_words(), "Board::levels reads GPIO0's second and third words and GPIO1's first: a data line is elsewhere");

// Sixteen sensors made of software, each an I2C slave on its own line, as far as this driver
// goes: the address byte, register writes and reads, the 1-byte read mode, the status byte.
struct Model : Bus {
  struct Sensor {
    bool there = true;
    uint8_t address = 0x22, reg[0x20] = {};
    int16_t x = 0, y = 0, z = 0; // the field, in counts
    // the bus, as this sensor has seen it since the last start
    enum { IDLE, ADDRESS, WRITE, READ } state = IDLE;
    int edges = 0, bytes = 0;     // clock rises in this byte; bytes since the address
    uint8_t shift = 0, pointer = 0, sending = 0, set = 0;
    bool low = false, acked = false; // it is holding its line low; the master acknowledged the last byte
    uint8_t next() {                 // the next byte of a read
      const uint8_t result[9] = {0, 0, (uint8_t)(x >> 8), (uint8_t)x, (uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(z >> 8), (uint8_t)z, (uint8_t)(1 | set << 5 | (reg[0x18] & 0x10))};
      if ((reg[0] & 3) == 1) return bytes < 7 ? result[2 + bytes] : 0xFF; // 1-byte read mode: X, Y, Z, status (the temperature channel is off)
      const uint8_t at = pointer++;
      return at >= 0x10 && at <= 0x18 ? result[at - 0x10] : at < 0x20 ? reg[at] : 0xFF;
    }
    void power_up() { memset(reg, 0, sizeof reg), reg[0x0D] = 1, reg[0x0E] = 0x49, reg[0x0F] = 0x54, reg[0x18] = 0x10, state = IDLE, low = false; } // (0x18: the power-on flag)
  };
  Sensor sensor[N];
  uint16_t master = 0xFFFF;
  uint16_t joined = 0, stuck = 0; // wiring faults: bit n, line n is joined to the clock; is held low by something
  uint16_t tied = 0, bridge = 0;  // ...is joined to a supply; the lines of `bridge` are joined to one another
  bool fought = false;            // the master held a line that is joined to the clock low while the clock was high
  bool scl = true;
  Model() {
    for (Sensor &s : sensor) s.power_up();
  }
  bool alone(int n) const { return (master >> n & 1) && !(sensor[n].there && sensor[n].low) && !(stuck >> n & 1) && !((joined >> n & 1) && !scl); }
  bool level(int n) const {
    if (tied >> n & 1) return true;
    if (!(bridge >> n & 1)) return alone(n);
    for (int m = 0; m < N; m++)
      if ((bridge >> m & 1) && !alone(m)) return false;
    return true;
  }
  void clock(bool high) override {
    if (high && (joined & ~master)) fought = true;
    if (high == scl) return;
    scl = high;
    for (int n = 0; n < N; n++) {
      Sensor &s = sensor[n];
      if (!s.there || s.state == Sensor::IDLE) continue;
      if (high) { // a rise: the bit is read
        s.edges++;
        if (s.state != Sensor::READ && s.edges <= 8) s.shift = s.shift << 1 | level(n);
        if (s.state == Sensor::READ && s.edges == 9) s.acked = !level(n);
        continue;
      }
      // a fall: what this sensor does with its line for the next bit
      if (s.state == Sensor::ADDRESS && s.edges == 8) {
        if (s.shift >> 1 == s.address) s.low = true; // its address: acknowledged
        else s.state = Sensor::IDLE;
      } else if (s.state == Sensor::ADDRESS && s.edges == 9) {
        s.low = false, s.edges = 0, s.bytes = 0;
        s.state = s.shift & 1 ? Sensor::READ : Sensor::WRITE;
        if (s.state == Sensor::READ) s.set = (s.set + 1) & 7, s.sending = s.next(), s.low = !(s.sending >> 7 & 1);
      } else if (s.state == Sensor::WRITE && s.edges == 8) {
        if (!s.bytes) s.pointer = s.shift & 0x7F; // (the top bit asks for a conversion: nothing to do here)
        else if (s.pointer < 0x20) {
          if (s.pointer == 0x18) s.reg[0x18] &= ~(s.shift & 0x10); // the power-on flag: written 1 to clear
          else if (s.pointer < 0x0D || s.pointer > 0x0F) s.reg[s.pointer] = s.shift;
          s.pointer++;
        }
        s.bytes++, s.low = true;
      } else if (s.state == Sensor::WRITE && s.edges == 9) {
        s.low = false, s.edges = 0;
      } else if (s.state == Sensor::READ && s.edges < 8) {
        s.low = !(s.sending >> (7 - s.edges) & 1);
      } else if (s.state == Sensor::READ && s.edges == 8) {
        s.low = false; // the master's turn: its acknowledge
      } else if (s.state == Sensor::READ && s.edges == 9) {
        s.edges = 0, s.bytes++;
        if (s.acked) s.sending = s.next(), s.low = !(s.sending >> 7 & 1);
        else s.state = Sensor::IDLE;
      }
    }
  }
  void data(uint16_t released) override {
    if (scl && (joined & ~released)) fought = true;
    for (int n = 0; n < N; n++) {
      const bool before = level(n);
      master = (master & ~(1u << n)) | (released & 1u << n);
      const bool after = level(n);
      if (!scl || before == after || !sensor[n].there) continue;
      Sensor &s = sensor[n];
      if (before && !after) s.state = Sensor::ADDRESS, s.edges = 0, s.shift = 0, s.low = false; // a start
      else s.state = Sensor::IDLE, s.low = false;                                              // a stop
    }
  }
  uint16_t levels() override {
    uint16_t all = 0;
    for (int n = 0; n < N; n++) all |= level(n) << n;
    return all;
  }
  void wait() override {}
};

// The pad of the breakout's 1.0 mm strip that a line's wire is on: P1's pin numbers with each pair swapped over
// (tmag-wiring.html, section 3; PRINTED in tmag_wiring.py is the same rule).
inline int pad_of(const Line &l) {
  const int pin = atoi(l.header + 3);
  return pin % 2 ? pin + 1 : pin - 1;
}

// ---- the sensors, through whichever bus ----
constexpr uint8_t FACTORY[4] = {0x22, 0x35, 0x78, 0x44}; // the B, A, C and D parts
constexpr uint16_t ALL = 0xFFFF;
constexpr int AVERAGE = 5; // CONV_AVG: 32 samples a result, the quietest: 400 results a second

struct Array {
  Bus &bus;
  uint8_t address[N] = {};  // 0: not found (yet)
  float range[N] = {};      // mT at full scale
  uint16_t there = 0;       // bit n: sensor n answers
  uint8_t set[N] = {}, missed[N] = {}, stale[N] = {};
  // What the lines themselves show to be wrong (look()). Bit n: line n is held low by something else; goes low
  // with the clock; stays high when it is held low. with[n]: the other lines that go low when n is held low.
  uint16_t low = 0, clocked = 0, high = 0, with[N] = {};
  bool clock_high = false, clock_low = false; // the clock itself stays high when driven low; low when driven high
  // How far the last search got on a line (find()), with the address that got furthest and, at NAME, what was read.
  enum : uint8_t { SILENT, HALF, NAME, SETUP, ANSWERS };
  uint8_t stage[N] = {}, tried[N] = {}, name[N][3] = {};
  uint16_t addressed = 0;                                  // who acknowledged the address byte of the last write()
  // Every other address: a line that is silent at the four factory addresses is tried at the other 123, a few
  // at each search. other[n]: one of them that acknowledged on line n (0: none); swept[n]: how many of them the
  // line has been tried at since it last answered (OTHERS: all of them).
  static constexpr int OTHERS = 127 - 4, SWEEP = 8;
  uint8_t other[N] = {}, swept[N] = {}, sweep_at = 0x01;
  uint32_t found_n[N] = {}, fresh_n[N] = {}, missed_n[N] = {}; // times found; new readings; rounds it did not answer
  explicit Array(Bus &b) : bus(b) {}

  uint16_t faulty() const { // the lines no sensor can answer on as they are
    uint16_t all = low | clocked | high;
    for (int n = 0; n < N; n++)
      if (with[n]) all |= 1u << n;
    return all;
  }

  // The bus at rest, every line let go, then each line held low in its turn. find() leaves every faulty line
  // alone, and a line joined to the clock above all: holding it low fights the clock's driver, and what the
  // other sensors then see is no clock. (2026-12-12: S1's wire was joined to SCL and four sensors of sixteen
  // were found; with S1 left out, eight at once.) Two lines joined to each other would both be "found", each
  // reading the two sensors at once: they are dropped. To a sensor all of this is one clock pulse under
  // which nothing moves, and a start followed at once by a stop: nothing.
  void look() {
    bus.data(ALL), bus.clock(true), bus.wait();
    clock_low = !bus.clock_reads(true);
    low = ~bus.levels();
    bus.clock(false), bus.wait();
    clock_high = bus.clock_reads(false);
    clocked = ~bus.levels() & ~low;
    bus.clock(true), bus.wait();
    high = 0;
    for (int n = 0; n < N; n++) {
      with[n] = 0;
      if ((low | clocked) >> n & 1) continue;
      bus.data(ALL & ~(1u << n)), bus.wait();
      const uint16_t now = bus.levels();
      if (now >> n & 1) high |= 1u << n;
      else with[n] = ~now & ~low & ~(1u << n);
      bus.data(ALL), bus.wait(), bus.wait();
    }
    const uint16_t bad = faulty() & there;
    for (int n = 0; n < N; n++)
      if (bad >> n & 1) address[n] = 0, stage[n] = SILENT;
    there &= ~bad;
  }

  // A line whose sensor does not answer: what is known of it, in words.
  int describe(int n, char *to, size_t cap) const {
    const uint16_t bit = 1u << n;
    if (low & bit) return snprintf(to, cap, "its line is held low (on ground, or on a pin that pulls it down)");
    if (clocked & bit) return snprintf(to, cap, "its line goes low with the clock: joined to SCL");
    if (high & bit) return snprintf(to, cap, "its line stays high when held low: joined to 3V3 or 5 V");
    if (with[n]) {
      std::string all = "its line is joined to";
      for (int m = 0; m < N; m++)
        if (with[n] >> m & 1) all += " S" + std::to_string(m + 1);
      return snprintf(to, cap, "%s", all.c_str());
    }
    if (stage[n] == HALF) return snprintf(to, cap, "acknowledges at 0x%02X, but not the bytes after it", tried[n]);
    if (stage[n] == NAME) return snprintf(to, cap, "acknowledges at 0x%02X, but its name reads %02X %02X %02X (a TMAG5273's ends 49 54)", tried[n], name[n][0], name[n][1], name[n][2]);
    if (stage[n] == SETUP) return snprintf(to, cap, "found at 0x%02X, but it did not acknowledge its settings", tried[n]);
    if (other[n]) return snprintf(to, cap, "no TMAG5273 at its four addresses, but something acknowledges at 0x%02X", other[n]);
    if (swept[n] < OTHERS) return snprintf(to, cap, "silent at a TMAG5273's four addresses (the other %d are being tried)", OTHERS);
    return snprintf(to, cap, "silent at every address, all 127 tried (no supply, no clock, no data wire, or dead)");
  }

  // Does anything acknowledge this address? (The address for writing, then a stop: no register is touched.)
  uint16_t probe(uint16_t lines, uint8_t at) {
    if (!lines) return 0;
    start(lines);
    const uint16_t ok = send(lines, (uint8_t)(at << 1));
    return stop(lines), ok;
  }

  // -- one I2C transaction's pieces, on the lines named --
  void start(uint16_t lines) {
    bus.data(ALL), bus.wait(), bus.clock(true), bus.wait();
    bus.data(~lines), bus.wait(), bus.clock(false), bus.wait();
  }
  void stop(uint16_t lines) {
    bus.data(~lines), bus.wait(), bus.clock(true), bus.wait();
    bus.data(ALL), bus.wait();
  }
  // A byte to each of `lines` (each line its own): who acknowledged.
  uint16_t send(uint16_t lines, const uint8_t byte[N]) {
    for (int bit = 7; bit >= 0; bit--) {
      uint16_t high = ~lines;
      for (int n = 0; n < N; n++) high |= (byte[n] >> bit & 1) << n;
      bus.data(high), bus.wait(), bus.clock(true), bus.wait(), bus.wait(), bus.clock(false), bus.wait();
    }
    bus.data(ALL), bus.wait(), bus.clock(true), bus.wait();
    const uint16_t acked = ~bus.levels() & lines;
    bus.wait(), bus.clock(false), bus.wait();
    return acked;
  }
  uint16_t send(uint16_t lines, uint8_t same) {
    uint8_t byte[N];
    memset(byte, same, sizeof byte);
    return send(lines, byte);
  }
  // A byte from every line; `more` acknowledges it on `lines`, asking for another.
  void receive(uint16_t lines, uint8_t byte[N], bool more) {
    memset(byte, 0, N);
    bus.data(ALL);
    for (int bit = 7; bit >= 0; bit--) {
      bus.wait(), bus.clock(true), bus.wait();
      const uint16_t now = bus.levels();
      for (int n = 0; n < N; n++) byte[n] |= (now >> n & 1) << bit;
      bus.wait(), bus.clock(false), bus.wait();
    }
    bus.data(more ? ~lines : ALL), bus.wait(), bus.clock(true), bus.wait(), bus.wait(), bus.clock(false), bus.wait();
    bus.data(ALL);
  }
  void address_byte(uint8_t byte[N], bool read) const {
    for (int n = 0; n < N; n++) byte[n] = address[n] << 1 | read;
  }

  // A sensor cut off in mid-answer (Hubba stopped and started) may still be holding its line
  // for clocks that never came: nine clocks with every line let go, then a stop, let it finish.
  void clear() {
    bus.data(ALL);
    for (int k = 0; k < 9; k++) bus.wait(), bus.clock(true), bus.wait(), bus.wait(), bus.clock(false), bus.wait();
    stop(ALL);
  }

  // -- whole transactions: each returns the lines that acknowledged every byte --
  uint16_t write(uint16_t lines, uint8_t reg, uint8_t value) {
    if (!lines) return addressed = 0;
    uint8_t byte[N];
    address_byte(byte, false), start(lines);
    uint16_t ok = addressed = send(lines, byte);
    ok &= send(lines, reg), ok &= send(lines, value);
    return stop(lines), ok;
  }
  uint16_t read(uint16_t lines, uint8_t reg, uint8_t out[][N], int count) {
    if (!lines) return 0;
    uint8_t byte[N];
    address_byte(byte, false), start(lines);
    uint16_t ok = send(lines, byte);
    ok &= send(lines, reg);
    address_byte(byte, true), start(lines); // a repeated start
    ok &= send(lines, byte);
    for (int k = 0; k < count; k++) receive(lines, out[k], k + 1 < count);
    return stop(lines), ok;
  }
  uint16_t bare_read(uint16_t lines, uint8_t out[][N], int count) { // the 1-byte read mode's: no register named
    if (!lines) return 0;
    uint8_t byte[N];
    address_byte(byte, true), start(lines);
    const uint16_t ok = send(lines, byte);
    for (int k = 0; k < count; k++) receive(lines, out[k], k + 1 < count);
    return stop(lines), ok;
  }

  // Look for a sensor on each of `lines` at the four factory addresses, and set up those found.
  // Returns the lines newly found. (A sensor already running is set up again: the first write
  // puts it back to ordinary reads, which the identity check needs.) A fifth pass is for a line
  // on which the sweep of every other address found something: its name is read there, without
  // writing anything first (it may be no TMAG5273), and if it is one it is set up at that address.
  uint16_t find(uint16_t lines) {
    lines &= ~faulty();
    for (int n = 0; n < N; n++)
      if (lines >> n & 1) stage[n] = SILENT, tried[n] = 0;
    uint16_t found = 0;
    for (int pass = 0; pass < 5; pass++) {
      uint16_t left = lines & ~found;
      for (int n = 0; n < N && pass == 4; n++)
        if (!other[n]) left &= ~(1u << n);
      if (!left) continue;
      uint8_t kept[N];
      memcpy(kept, address, N);
      for (int n = 0; n < N; n++)
        if (left >> n & 1) address[n] = pass < 4 ? FACTORY[pass] : other[n];
      uint8_t id[3][N];
      uint16_t ok = pass < 4 ? write(left, 0x00, AVERAGE << 2) : left; // DEVICE_CONFIG_1: ordinary reads
      const uint16_t heard = pass < 4 ? addressed : 0;
      ok &= read(ok, 0x0D, id, 3);                   // DEVICE_ID, then TI's name: 0x49, 0x54
      for (int n = 0; n < N; n++) {
        if (!(left >> n & 1)) continue;
        const bool named = (ok >> n & 1) && id[1][n] == 0x49 && id[2][n] == 0x54;
        const uint8_t got = named ? SETUP : ok >> n & 1 ? NAME : heard >> n & 1 ? HALF : SILENT;
        if (got > stage[n]) {
          stage[n] = got, tried[n] = address[n];
          if (got == NAME) name[n][0] = id[0][n], name[n][1] = id[1][n], name[n][2] = id[2][n];
        }
        if (pass == 4 && !(ok >> n & 1)) other[n] = 0; // whatever acknowledged there does so no more
        if (named) found |= 1u << n, range[n] = (id[0][n] & 3) == 2 ? 133.0f : 40.0f;
        else address[n] = kept[n];
      }
    }
    // The sweep: the lines silent at all of those, at the next few of the other addresses (0x01 to 0x7F round
    // and round; 0x00 is the general call, and is left alone).
    uint16_t silent = 0;
    for (int n = 0; n < N; n++)
      if ((lines >> n & 1) && stage[n] == SILENT && !other[n]) silent |= 1u << n;
    for (int k = 0; k < SWEEP && silent; k++) {
      const uint8_t at = sweep_at;
      sweep_at = at >= 0x7F ? 0x01 : at + 1;
      if (at == FACTORY[0] || at == FACTORY[1] || at == FACTORY[2] || at == FACTORY[3]) continue;
      const uint16_t heard = probe(silent, at);
      for (int n = 0; n < N; n++) {
        if (!(silent >> n & 1)) continue;
        if (heard >> n & 1) other[n] = at;
        if (swept[n] < OTHERS) swept[n]++;
      }
    }
    if (!found) return 0;
    uint16_t ok = found;
    ok &= write(found, 0x02, 0x70);              // SENSOR_CONFIG_1: X, Y and Z
    ok &= write(found, 0x03, 0x00);              // SENSOR_CONFIG_2: the narrower range
    ok &= write(found, 0x07, 0x00);              // T_CONFIG: no temperature channel
    ok &= write(found, 0x08, 0x01);              // INT_CONFIG_1: the INT pin masked (it is tied to ground)
    ok &= write(found, 0x18, 0x10);              // CONV_STATUS: the power-on flag cleared
    ok &= write(found, 0x01, 0x12);              // DEVICE_CONFIG_2: low noise, converting continuously
    ok &= write(found, 0x00, AVERAGE << 2 | 1);  // DEVICE_CONFIG_1 last: from here a bare read is X, Y, Z, status
    for (int n = 0; n < N; n++)
      if (found >> n & 1) {
        if (ok >> n & 1) missed[n] = 0, stage[n] = ANSWERS, found_n[n]++, other[n] = 0, swept[n] = 0;
        else address[n] = 0;
      }
    there = (there & ~lines) | ok;
    return ok;
  }

  // A round: the field at every sensor that answers, in mT in the SENSOR's own axes.
  // `fresh`: the sensors whose reading is a new conversion. A sensor that stops answering, or
  // whose conversions stop coming (it has been through a power cut and forgotten its settings),
  // is dropped from `there`: find() picks it up again.
  void sample(float out[N][3], uint16_t &fresh) {
    uint8_t raw[7][N];
    fresh = 0;
    if (!there) return;
    const uint16_t ok = bare_read(there, raw, 7);
    for (int n = 0; n < N; n++) {
      if (!(there >> n & 1)) continue;
      const uint8_t status = raw[6][n];
      if (!(ok >> n & 1)) { // no answer: five in a row and it is gone
        missed_n[n]++;
        if (++missed[n] >= 5) there &= ~(1u << n), address[n] = 0, stage[n] = SILENT;
        continue;
      }
      missed[n] = 0;
      if (status & 0x10) { // its power-on flag is up: it has been through a power cut and holds none of its settings
        there &= ~(1u << n), address[n] = 0, stale[n] = 0, stage[n] = SILENT;
        continue;
      }
      // The same conversion again, or none, or a byte that is no status at all (a part that has lost its
      // settings answers a bare read with its registers): fifty in a row and it is taken for reset.
      if (status >> 5 == set[n] || !(status & 1) || (status & 0x0C)) {
        if (++stale[n] >= 50) there &= ~(1u << n), address[n] = 0, stale[n] = 0, stage[n] = SILENT;
        continue;
      }
      stale[n] = 0, set[n] = status >> 5, fresh |= 1u << n, fresh_n[n]++;
      for (int a = 0; a < 3; a++) out[n][a] = (int16_t)(raw[2 * a][n] << 8 | raw[2 * a + 1][n]) * range[n] / 32768.0f;
    }
  }
};

// A reading in the sensor's own axes -> the array's frame (tmag_pins.h's view of the back, z
// toward you); `turn` is the way the part's pin 1-2-3 side faces, degrees anticlockwise from +x.
// AS MEASURED on these sixteen with a magnet (2026-12-12), which is NOT Testolomew's
// magSensorToBoard for a TMAG5273 whose top faces you: that has the part's y the other way
// (x, -y, -z turned by `turn`), and with it a magnet in the middle of the panel, which both rows
// of sensors read, fitted in 1 % of 596 rounds; with y as it is here (x, y, -z) in 76 %, and in
// all of the 15 where both rows read 0.15 mT. Along one row the two cannot be told apart (the
// other only mirrors the magnet in the row's line). Why these parts read so: they do not. tmag_pins.h's table
// is the back's MIRROR IMAGE (found 2026-12-12 from a picture of the back and a recording: see there), and this
// sign is the other half of the same mirror. With the table un-mirrored the datasheet's y fits to the last digit
// as well as this does; the 1 % above was the first table having the rows the wrong way round for it.
inline void to_array(const float r[3], float turn, float out[3]) {
  const float a = turn * 3.14159265f / 180, c = cosf(a), s = sinf(a), x = r[0], y = r[1];
  out[0] = x * c - y * s, out[1] = x * s + y * c, out[2] = -r[2];
}
inline void to_sensor(const float b[3], float turn, float out[3]) {
  const float a = turn * 3.14159265f / 180, c = cosf(a), s = sinf(a);
  out[0] = b[0] * c + b[1] * s, out[1] = -b[0] * s + b[1] * c, out[2] = -b[2];
}
} // namespace tmag
