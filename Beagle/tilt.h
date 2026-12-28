// The tilt sensor: an accelerometer on two lines of its own (toy_pins.h), read by the thread that reads the
// sixteen TMAGs, between two of their rounds, twenty-five times a second. What it gives: which way is down,
// in the picture's own axes, and a count of shakes.
//
// Which part it is is found by asking: the parts Kevin has are an MPU-6050 module, MPU-9250 modules and bare
// LSM6DSVs (2026-12-12), and each says who it is in a register of its own. NO PART WAS WIRED when this was
// written: all of it has met only a chip made of software (check_tmag).
//
// Like tmag.h, nothing of Hubba's board layer is used, so fit.cpp can include it.
#pragma once
#include "tmag.h"
#include "toy_pins.h"

#include <atomic>

namespace tilt {

// The two lines: each let go (its pull-up, or the chip, decides) or held low.
struct Pins {
  virtual ~Pins() {}
  virtual void clock(bool released) = 0;
  virtual void data(bool released) = 0;
  virtual bool data_reads() = 0;
  virtual void wait() {} // a quarter of a clock period
};
struct Nothing : Pins { // no lines at all (the model): the data line reads high, which is no chip
  void clock(bool) override {}
  void data(bool) override {}
  bool data_reads() override { return true; }
};

// The board's pins, through the maps tmag::Board made of the registers. As its data lines: the GPIO's output
// is always low, and the pad's driver is switched on and off, so no register here is shared with anything.
struct BoardPins : Pins {
  tmag::Board &b;
  uint32_t was[2] = {};
  bool begun = false;
  explicit BoardPins(tmag::Board &board) : b(board) {}
  static const toy::Line &line_of(int n) { return n ? toy::TILT_DATA : toy::TILT_CLOCK; }
  volatile uint32_t &reg(const toy::Line &l, int at) const { return b.gpio[l.bank][(at + 0x28 * (l.line / 32)) / 4]; }
  void begin() { // (after tmag::Board::begin, in its thread: the direction registers are written here and there, never at once)
    if (!b.pads) return;
    for (int n = 0; n < 2; n++) {
      const toy::Line &l = line_of(n);
      const uint32_t bit = 1u << (l.line % 32);
      was[n] = b.pads[l.pad / 4];
      reg(l, tmag::Board::CLEAR) = bit, b.pads[l.pad / 4] = tmag::Board::RELEASED;
      reg(l, tmag::Board::DIRECTION) = reg(l, tmag::Board::DIRECTION) & ~bit;
    }
    begun = true;
  }
  void end() { // the pads as they were found (from Hubba's way out: only registers are written)
    if (!begun) return;
    for (int n = 0; n < 2; n++) {
      const toy::Line &l = line_of(n);
      b.pads[l.pad / 4] = tmag::Board::AT_REST;
      reg(l, tmag::Board::DIRECTION) = reg(l, tmag::Board::DIRECTION) | 1u << (l.line % 32);
      b.pads[l.pad / 4] = was[n];
    }
  }
  void clock(bool released) override { b.pads[toy::TILT_CLOCK.pad / 4] = released ? tmag::Board::RELEASED : tmag::Board::LOW; }
  void data(bool released) override { b.pads[toy::TILT_DATA.pad / 4] = released ? tmag::Board::RELEASED : tmag::Board::LOW; }
  bool data_reads() override { return reg(toy::TILT_DATA, tmag::Board::LEVEL) >> (toy::TILT_DATA.line % 32) & 1; }
  void wait() override { // 5 us: 50 kHz, the TMAGs' rate, which the pads' own pull-ups manage on a short wire
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    const long long until = t.tv_sec * 1000000000LL + t.tv_nsec + 5000;
    do clock_gettime(CLOCK_MONOTONIC, &t);
    while (t.tv_sec * 1000000000LL + t.tv_nsec < until);
  }
};

// I2C on them, a register at a time. (No clock stretching: none of these parts stretches.)
struct Wire {
  Pins &p;
  void start() { p.data(true), p.clock(true), p.wait(), p.data(false), p.wait(), p.clock(false), p.wait(); }
  void stop() { p.data(false), p.wait(), p.clock(true), p.wait(), p.data(true), p.wait(); }
  bool send(uint8_t byte) { // -> whether it was acknowledged
    for (int bit = 7; bit >= 0; bit--) p.data(byte >> bit & 1), p.wait(), p.clock(true), p.wait(), p.wait(), p.clock(false), p.wait();
    p.data(true), p.wait(), p.clock(true), p.wait();
    const bool ack = !p.data_reads();
    return p.wait(), p.clock(false), p.wait(), ack;
  }
  uint8_t receive(bool more) {
    uint8_t byte = 0;
    p.data(true);
    for (int bit = 0; bit < 8; bit++) p.wait(), p.clock(true), p.wait(), byte = byte << 1 | p.data_reads(), p.wait(), p.clock(false), p.wait();
    return p.data(!more), p.wait(), p.clock(true), p.wait(), p.wait(), p.clock(false), p.wait(), p.data(true), byte;
  }
  void clear() { // a chip cut off in the middle of a byte holds the data line low: nine clocks and a stop let it finish
    p.data(true);
    for (int n = 0; n < 9; n++) p.clock(false), p.wait(), p.wait(), p.clock(true), p.wait(), p.wait();
    stop();
  }
  bool write(uint8_t at, uint8_t reg, uint8_t value) {
    start();
    const bool ok = send(at << 1) && send(reg) && send(value);
    return stop(), ok;
  }
  bool read(uint8_t at, uint8_t reg, uint8_t *out, int count) {
    start();
    bool ok = send(at << 1) && send(reg);
    if (ok) start(), ok = send(at << 1 | 1);
    for (int n = 0; ok && n < count; n++) out[n] = receive(n + 1 < count);
    return stop(), ok;
  }
};

// The picture's axes from the chip's: `turn` is how the chip lies behind the panel, 0 to 7. Seen from the front
// of the panel with the chip's top towards you: 0, its x to the right and its y up; 1 to 3, turned a quarter
// turn anticlockwise each; 4 to 7, the same with the chip's top away from you (as it is on the panel's back,
// turned over about its y). What comes out is which way things FALL, in g: x to the right of the picture, y
// down it, z out of the panel towards you. (A chip at rest reads 1 g along whatever points up: the other way.)
inline void to_picture(const float a[3], int turn, float down[3]) {
  float x = a[0], y = a[1], z = a[2];
  if (turn & 4) x = -x, z = -z;
  for (int n = turn & 3; n-- > 0;) {
    const float was = x;
    x = -y, y = was;
  }
  down[0] = -x, down[1] = y, down[2] = -z;
}

struct Sensor {
  Wire wire;
  uint8_t at = 0, from = 0; // its address, and the register its x, y, z begin at (0: none found)
  bool big_first = true;    // the high byte first (the MPUs), or the low (the LSM6s)
  bool spins = false, compass = false; // an MPU: its rate of turn and its warmth follow the force in the same read; an MPU-9250 or 9255: a compass behind it too
  float warm_per = 333.87f, warm_at = 21.0f, trim[3] = {1, 1, 1}; // the warmth's scale (the MPU-6050 has its own); the compass's own trim, out of its fuses
  char name[40] = "";
  explicit Sensor(Pins &pins) : wire{pins} {}
  // Who is there? Each family at its two addresses, by the register that names the part.
  bool find() {
    from = 0, spins = compass = false;
    wire.clear();
    uint8_t id = 0;
    for (const uint8_t a : {0x68, 0x69}) // InvenSense: WHO_AM_I at 0x75. It wakes asleep: PWR_MGMT_1 = 0 wakes it, +-2 g as it stands
      if (wire.read(a, 0x75, &id, 1) && id != 0x00 && id != 0xFF && wire.write(a, 0x6B, 0x00)) {
        snprintf(name, sizeof name, "%s at 0x%02X", id == 0x68 ? "MPU-6050" : id == 0x70 ? "MPU-6500" : id == 0x71 ? "MPU-9250" : id == 0x73 ? "MPU-9255" : "an MPU", a);
        at = a, from = 0x3B, big_first = true, spins = true;
        warm_per = id == 0x68 ? 340.0f : 333.87f, warm_at = id == 0x68 ? 36.53f : 21.0f;
        compass = (id == 0x71 || id == 0x73) && compass_begin();
        return true;
      }
    for (const uint8_t a : {0x6A, 0x6B}) // ST: WHO_AM_I at 0x0F. Off until given a rate: CTRL1 (0x10), +-2 g as it stands
      if (wire.read(a, 0x0F, &id, 1) && id != 0x00 && id != 0xFF) {
        const bool dsv = id == 0x70 || id == 0x71; // the LSM6DSV and DSV16X keep the rate in the low four bits (6: 120 Hz); the older ones in the high four (4: 104 Hz)
        if (!wire.write(a, 0x10, dsv ? 0x06 : 0x40)) continue;
        snprintf(name, sizeof name, "%s at 0x%02X", dsv ? "LSM6DSV" : "an LSM6", a);
        return at = a, from = 0x28, big_first = false, true;
      }
    return false;
  }
  // The compass of an MPU-9250 or 9255 (Kevin's boards are marked MPU-92/65): an AK8963 of its own inside, which
  // answers at 0x0C on the same two lines once the MPU lets them through (its own I2C master off, its bypass on). Its
  // trim is read out of its fuses; then sixteen bits, a hundred readings a second. NO SUCH PART HAS BEEN WIRED: this
  // has met only the chip made of software (check_tmag), and the registers are from memory of the two data sheets.
  bool compass_begin() {
    uint8_t id = 0, fuse[3];
    if (!wire.write(at, 0x6A, 0x00) || !wire.write(at, 0x37, 0x02) || !wire.read(0x0C, 0x00, &id, 1) || id != 0x48) return false;
    if (!wire.write(0x0C, 0x0A, 0x00) || !wire.write(0x0C, 0x0A, 0x0F) || !wire.read(0x0C, 0x10, fuse, 3) || !wire.write(0x0C, 0x0A, 0x00) || !wire.write(0x0C, 0x0A, 0x16)) return false;
    for (int n = 0; n < 3; n++) trim[n] = (fuse[n] - 128) / 256.0f + 1;
    return true;
  }
  // What it reads now, in its own axes: the force in g, and from a part that has them (`spins`) its rate of turn in
  // degrees a second (+-250, as it wakes) and its warmth in degrees C. False: it did not answer (it is then looked
  // for again).
  bool read(float g[3], float spin[3] = nullptr, float *warm = nullptr) {
    uint8_t raw[14];
    if (!from || !wire.read(at, from, raw, spins ? 14 : 6)) return from = 0, false;
    for (int n = 0; n < 3; n++) g[n] = (int16_t)(big_first ? raw[2 * n] << 8 | raw[2 * n + 1] : raw[2 * n + 1] << 8 | raw[2 * n]) / 16384.0f;
    for (int n = 0; spins && spin && n < 3; n++) spin[n] = (int16_t)(raw[8 + 2 * n] << 8 | raw[9 + 2 * n]) / 131.0f;
    if (spins && warm) *warm = (int16_t)(raw[6] << 8 | raw[7]) / warm_per + warm_at;
    return true;
  }
  // The compass's field in microtesla, in the MPU's axes (the AK8963's own x is the MPU's y, its y the MPU's x, its z
  // the other way). -> 0: nothing new (or no compass); 1: a reading; 2: one beyond its range, which a magnet near
  // it makes (the probe's does).
  int field(float ut[3]) {
    uint8_t raw[8]; // its "ready", the three low byte first, its "beyond" (which must be read: it lets the next reading in)
    if (!compass || !wire.read(0x0C, 0x02, raw, 8) || !(raw[0] & 1)) return 0;
    float own[3];
    for (int n = 0; n < 3; n++) own[n] = (int16_t)(raw[2 + 2 * n] << 8 | raw[1 + 2 * n]) * trim[n] * 0.15f;
    ut[0] = own[1], ut[1] = own[0], ut[2] = -own[2];
    return raw[7] & 0x08 ? 2 : 1;
  }
};

// A shake: the force three times in under a second well off the 1 g of a thing at rest, whichever way it is
// held; then none counts for a second (one shaking is one shake). A knock is one such reading, or two.
//
// A part that never reads a thing at rest is not believed: its jolts are not shakes. (2026-12-19, the first chip
// ever wired: an MPU-6500 with one axis of its force stuck at the end of its range read 2.1 g lying still, which is
// "well off 1 g" for ever, and a shake was counted every two seconds: Paint clears its picture on one.) A real
// shaking passes through 1 g many times a second; a part that has not read near it for REST readings is `odd`.
struct Shaken {
  static constexpr float OFF_G = 0.6f, REST_G = 0.3f;
  static constexpr int READINGS = 25, JOLTS = 3, REST = 75; // a second of readings; so many of them jolts; three seconds with none at rest: not believed
  uint32_t jolts = 0; // a bit a reading, the newest lowest
  int quiet = 0, since_rest = REST; // (not believed until it has read at rest once)
  bool odd() const { return since_rest >= REST; }
  bool feed(const float g[3]) { // -> this reading made a shake of it
    const float force = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    since_rest = fabsf(force - 1) < REST_G ? 0 : since_rest < REST ? since_rest + 1 : REST;
    if (odd()) return jolts = 0, quiet = 0, false;
    if (quiet > 0) return quiet--, false; // (and what is read meanwhile is forgotten: the same shaking does not echo as a second one)
    jolts = (jolts << 1 | (fabsf(force - 1) > OFF_G)) & ((1u << READINGS) - 1);
    if (__builtin_popcount(jolts) < JOLTS) return false;
    return jolts = 0, quiet = READINGS, true;
  }
};

// What the fit's thread keeps of it for everyone else.
struct Now {
  std::atomic<bool> there{false};
  std::atomic<float> down[3] = {0.0f, 0.0f, 0.0f};
  std::atomic<int> shakes{0}, turn{4}; // (4: on the panel's back, its x to the right of the picture seen from the front)
  // What an MPU says besides: its rate of turn about the picture's axes (degrees a second), its compass's field along
  // them (microtesla) and its own warmth (degrees C). `has`: 1, it has a rate of turn and a warmth; 2, a compass too;
  // 4, the compass reads beyond its range (a magnet near it); 8, it reads wrong: nothing like a thing at rest for three
  // seconds (Shaken::odd: a broken part, or one with no proper supply).
  std::atomic<float> spin[3] = {0.0f, 0.0f, 0.0f}, field[3] = {0.0f, 0.0f, 0.0f}, warm{0.0f};
  std::atomic<int> has{0};
  // What the calibrations found of the chip itself (desk/iron.py, desk/motion.py; handed over as levers: fit.cpp's
  // fit_say), all in the CHIP's own axes. (Not the picture's: Auto rotate turns those half round with the picture,
  // and a number kept in them is then the other way about. 2026-12-28, Kevin's first Iron calibrate: the picture
  // turned twice in his minute, the compass's own 40 uT with it, and the run said "magnet near".)
  //   own, ball   the compass: its own field (microtesla), and the matrix that makes a ball of what is left
  //   zero        the force: what it reads that is no force (g)
  //   lean        how the chip lies against the panel beyond its quarter turns: a small turn, the same for the
  //               force, the rate of turn and the field (rows; what the chip reads -> what it would read square)
  // As they start: none of it, and every reading as it is read.
  std::atomic<float> own[3] = {0.0f, 0.0f, 0.0f}, ball[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
  std::atomic<float> zero[3] = {0.0f, 0.0f, 0.0f}, lean[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
  // ...the compass and the force exactly as the chip reads them, before any of that (for those calibrations); the
  // compass with all of it done, still in the chip's axes (for the fit, which has a frame of its own: earth_round);
  // and how many readings the compass has given (one more: a new one).
  std::atomic<float> chip_field[3] = {0.0f, 0.0f, 0.0f}, chip_force[3] = {0.0f, 0.0f, 0.0f}, chip_earth[3] = {0.0f, 0.0f, 0.0f};
  std::atomic<unsigned> fields{0};
  std::atomic<const char *> name{"no chip answers"};
};

// A look, to be called every round of the TMAGs: every fourth one reads the chip; with none there, one look a second for it.
inline void through(const std::atomic<float> m[9], const float v[3], float out[3]) { // a kept matrix (rows) times a reading
  for (int n = 0; n < 3; n++) out[n] = m[3 * n] * v[0] + m[3 * n + 1] * v[1] + m[3 * n + 2] * v[2];
}

struct Tilt {
  Sensor sensor;
  Shaken shaken;
  Now &now;
  int round = 0, wait = 0;
  Tilt(Pins &pins, Now &n) : sensor(pins), now(n) {}
  void look() {
    if (++round % 4) return;
    if (!sensor.from) {
      if (wait-- > 0) return;
      wait = 25;
      if (!sensor.find()) return now.there = false, now.name = "no chip answers", void();
      now.name = sensor.name; // (the sensor's own words, which stay where they are)
    }
    float g[3], spin[3] = {}, warm = 0, down[3], turned[3], less[3], square[3];
    if (!sensor.read(g, spin, &warm)) return now.there = false, void();
    for (int n = 0; n < 3; n++) now.chip_force[n] = g[n], less[n] = g[n] - now.zero[n];
    through(now.lean, less, square); // (the force less its zero error, as a chip lying square would read it)
    to_picture(square, now.turn, down);
    for (int n = 0; n < 3; n++) now.down[n] = down[n];
    int has = sensor.spins ? 1 : 0;
    if (sensor.spins) { // (to_picture gives which way things fall, the other way from what is read: turned back for these two)
      through(now.lean, spin, square), to_picture(square, now.turn, turned), now.warm = warm;
      for (int n = 0; n < 3; n++) now.spin[n] = -turned[n];
    }
    if (sensor.compass) {
      has |= 2 | (now.has & 4);
      float ut[3];
      if (const int got = round % 8 ? 0 : sensor.field(ut)) { // (every other look: twelve a second, 2 ms each on these lines)
        float round_one[3];
        for (int n = 0; n < 3; n++) now.chip_field[n] = ut[n], less[n] = ut[n] - now.own[n];
        through(now.ball, less, round_one), through(now.lean, round_one, square); // (less its own field, made a ball of, and square)
        to_picture(square, now.turn, turned), has = (has & ~4) | (got == 2 ? 4 : 0);
        for (int n = 0; n < 3; n++) now.field[n] = -turned[n], now.chip_earth[n] = square[n];
        now.fields++;
      }
    }
    if (shaken.feed(g)) now.shakes++;
    now.has = has | (shaken.odd() ? 8 : 0);
    now.there = true;
  }
};
} // namespace tilt
