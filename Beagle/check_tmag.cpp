// tmag.h against sixteen sensors made of software (tmag::Model): the hand-made I2C finds each
// sensor at its own address on its own line, writes Testolomew's settings, reads all of them
// in one go, and notices one that comes, goes, or is reset. Then the fit of them, which is
// Testolomew's locator (fit.cpp): on a clock of the check's own, and through the fit's thread.
// It runs anywhere.   make check
#include "fit.cpp" // (not fit.h: the locator's rules run for minutes, and only with fit.cpp's own round and clock in hand can those minutes pass in a second)

#include <random>
#include <sys/wait.h>

#include <initializer_list>
#include <string>
#include <sys/stat.h>

static int failed;
static void check(bool ok, const char *what) {
  printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
  failed += !ok;
}


// ---- the tilt sensor's chip, made of software (tilt.h) ----
// An I2C slave on the two lines, as far as tilt.h asks of one: an MPU-6050 at 0x68 (WHO_AM_I 0x68 at 0x75, woken by
// a write to 0x6B, x y z from 0x3B, the high byte first) or, `st`, an LSM6DSV at 0x6A (0x70 at 0x0F, started by a
// write to 0x10, x y z from 0x28, the low byte first). Or, `nine`, an MPU-9250 (0x71): the same, with the compass
// behind it, an AK8963 at 0x0C that answers once the MPU's bypass is on (0x02 written to 0x37), gives its trim
// (176: 1.1875) while it is told to show its fuses (0x0F to 0x0A), and its readings low byte first from 0x03.
struct FakeChip : tilt::Pins {
  std::atomic<bool> there{true}, st{false}, nine{false}, beyond{false};
  std::atomic<int16_t> reads[3] = {0, 0, 16384}, turns[3] = {0, 0, 0}, fields[3] = {0, 0, 0}, warmth{0};
  std::atomic<int> mode{-1}; // what the compass was last told to do
  bool bypass = false;
  uint8_t chosen = 0; // the address this transfer is with
  std::atomic<int> woke{-1}; // what was written to the register that starts it (-1: nothing yet)
  bool scl = true, master = true, chip = true; // the clock; the data line as the master and as the chip leave it
  enum { IDLE, GET, ACK, SEND, MASTER_ACK } state = IDLE;
  enum { ADDRESS, REGISTER, VALUE } stage = ADDRESS;
  int count = 0;
  uint8_t byte = 0, pointer = 0;
  bool reading = false, acked = false;
  uint8_t reg(uint8_t r) const {
    if (chosen == 0x0C) { // the compass
      if (r >= 0x03 && r < 0x09) return (r - 3) & 1 ? (uint8_t)(fields[(r - 3) / 2] >> 8) : (uint8_t)fields[(r - 3) / 2];
      return r == 0x00 ? 0x48 : r == 0x02 ? mode == 0x16 : r == 0x09 ? (beyond ? 0x08 : 0) : r >= 0x10 && r < 0x13 && mode == 0x0F ? 176 : 0;
    }
    const uint8_t who = st ? 0x0F : 0x75, from = st ? 0x28 : 0x3B;
    if (r == who) return st ? 0x70 : nine ? 0x71 : 0x68;
    if (!st && r >= 0x41 && r < 0x49) { // an MPU's warmth, then its rate of turn: the high byte first
      const int16_t v = r < 0x43 ? warmth.load() : turns[(r - 0x43) / 2].load();
      return (r - 0x41) & 1 ? (uint8_t)v : (uint8_t)(v >> 8);
    }
    if (r >= from && r < from + 6) {
      const int16_t v = reads[(r - from) / 2];
      const bool high = st ? (r - from) & 1 : !((r - from) & 1);
      return high ? (uint8_t)(v >> 8) : (uint8_t)v;
    }
    return 0;
  }
  void data(bool released) override {
    const bool before = master && chip;
    master = released;
    const bool after = master && chip;
    if (scl && before && !after) state = GET, stage = ADDRESS, count = 0, byte = 0, chip = true; // a start
    else if (scl && !before && after) state = IDLE, chip = true;                                // a stop
  }
  void clock(bool released) override {
    if (released == scl) return;
    scl = released;
    if (scl) { // rising: a bit is read
      if (state == GET) byte = byte << 1 | master, count++;
      else if (state == MASTER_ACK) acked = !master;
      return;
    }
    switch (state) { // falling: what the chip puts out next
      case GET:
        if (count < 8) break;
        if (stage == ADDRESS) {
          if (!there || (byte >> 1 != (st ? 0x6A : 0x68) && !(nine && bypass && byte >> 1 == 0x0C))) { state = IDLE; break; }
          reading = byte & 1, chosen = byte >> 1;
        } else if (stage == REGISTER) pointer = byte;
        else if (const uint8_t r = pointer++; chosen == 0x0C) mode = r == 0x0A ? byte : mode.load();
        else if (r == (st ? 0x10 : 0x6B)) woke = byte;
        else if (r == 0x37) bypass = byte & 2;
        chip = false, state = ACK;
        break;
      case ACK:
        chip = true;
        if (reading) state = SEND, byte = reg(pointer++), count = 0, chip = byte >> 7 & 1;
        else state = GET, stage = stage == ADDRESS ? REGISTER : VALUE, count = 0, byte = 0;
        break;
      case SEND:
        if (++count < 8) chip = byte >> (7 - count) & 1;
        else chip = true, state = MASTER_ACK;
        break;
      case MASTER_ACK:
        if (acked) state = SEND, byte = reg(pointer++), count = 0, chip = byte >> 7 & 1;
        else state = IDLE, chip = true;
        break;
      default: break;
    }
  }
  bool data_reads() override { return master && chip; }
};
static void tilt_checks() {
  printf("the tilt sensor, on a chip made of software:\n");
  static FakeChip chip;
  char line[300];
  tilt::Sensor sensor(chip);
  float g[3] = {};
  const bool found = sensor.find(), read = sensor.read(g);
  snprintf(line, sizeof line, "an MPU-6050 is found and woken (\"%s\"), and reads %.2f %.2f %.2f g", sensor.name, g[0], g[1], g[2]);
  check(found && read && !strcmp(sensor.name, "MPU-6050 at 0x68") && chip.woke == 0 && g[0] == 0 && g[1] == 0 && g[2] == 1, line);
  chip.st = true, chip.woke = -1, chip.reads[0] = 8192, chip.reads[1] = -16384, chip.reads[2] = 0;
  const bool found_st = sensor.find(), read_st = sensor.read(g);
  snprintf(line, sizeof line, "an LSM6DSV in its place is found and started (\"%s\"), its bytes the other way round: %.2f %.2f %.2f g", sensor.name, g[0], g[1], g[2]);
  check(found_st && read_st && !strcmp(sensor.name, "LSM6DSV at 0x6A") && chip.woke == 0x06 && g[0] == 0.5f && g[1] == -1 && g[2] == 0, line);
  chip.there = false;
  const bool gone = !sensor.read(g), still_gone = !sensor.find();
  chip.there = true;
  check(gone && still_gone && sensor.find() && sensor.read(g), "taken away it does not answer and is not found; put back it is found again");
  // an MPU-9250: its rate of turn and warmth in the same read, and the compass behind it, in the MPU's axes
  static FakeChip nine;
  nine.nine = true, nine.turns[0] = 131, nine.turns[1] = -262, nine.warmth = 3339, nine.fields[0] = 100, nine.fields[1] = -200, nine.fields[2] = 300;
  tilt::Sensor mpu(nine);
  float spin[3] = {}, warm = 0, ut[3] = {};
  const bool found9 = mpu.find(), read9 = mpu.read(g, spin, &warm);
  const int got = mpu.field(ut);
  snprintf(line, sizeof line, "an MPU-9250 (\"%s\") also turns at %.0f %.0f %.0f degrees a second and is %.1f C warm; its compass, found behind it, reads %.2f %.2f %.2f microtesla in the MPU's axes",
           mpu.name, spin[0], spin[1], spin[2], warm, ut[0], ut[1], ut[2]);
  check(found9 && read9 && !strcmp(mpu.name, "MPU-9250 at 0x68") && mpu.spins && mpu.compass && nine.mode == 0x16 && g[2] == 1 && spin[0] == 1 && spin[1] == -2 && spin[2] == 0 && fabsf(warm - 31.0f) < 0.01f &&
            got == 1 && fabsf(ut[0] + 35.625f) < 1e-3f && fabsf(ut[1] - 17.8125f) < 1e-3f && fabsf(ut[2] + 53.4375f) < 1e-3f, line);
  nine.beyond = true;
  chip.st = false;
  check(mpu.field(ut) == 2 && sensor.find() && sensor.spins && !sensor.compass, "a magnet near the compass: its reading is marked beyond its range. An MPU-6050 has a rate of turn and no compass");
  // which way is down, for a chip on the panel's back (4) and on its front (0), the panel upright and lying on its back
  float d[3], e[3];
  const float up_y[3] = {0, 1, 0}, flat_back[3] = {0, 0, -1}, left_up[3] = {0.5f, 0.87f, 0};
  tilt::to_picture(up_y, 4, d), tilt::to_picture(flat_back, 4, e);
  bool right = d[0] == 0 && d[1] == 1 && d[2] == 0 && e[0] == 0 && e[1] == 0 && e[2] == -1; // upright: down the picture; face up on the desk: away from whoever looks at it
  tilt::to_picture(left_up, 4, d); // its x (which points to the picture's left, seen from the front) partly up: the picture's right edge is the low one
  right = right && d[0] == 0.5f && d[1] == 0.87f;
  const float x_up[3] = {1, 0, 0};
  tilt::to_picture(x_up, 1, d), tilt::to_picture(x_up, 3, e); // on the front, a quarter turn either way: its x up, or down
  right = right && d[0] == 0 && d[1] == 1 && e[0] == 0 && e[1] == -1;
  check(right, "which way is down comes out in the picture's axes, for a chip on the back or the front, turned by quarters");
  tilt::Shaken shaken;
  const float rest[3] = {0, 0, 1}, jolt[3] = {0, 1.5f, 1.5f};
  int shakes = 0, knocks = 0;
  for (int n = 0; n < 50; n++) shakes += shaken.feed(rest);
  knocks += shaken.feed(jolt), knocks += shaken.feed(jolt);
  for (int n = 0; n < 30; n++) knocks += shaken.feed(rest); // a knock: two readings, then nothing
  for (int n = 0; n < 12; n++) shakes += shaken.feed(n % 2 ? rest : jolt); // half a second of shaking: one shake
  for (int n = 0; n < 12; n++) shakes += shaken.feed(n % 2 ? rest : jolt); // ...and it going on is not another
  for (int n = 0; n < 40; n++) shakes += shaken.feed(rest);
  for (int n = 0; n < 12; n++) shakes += shaken.feed(n % 2 ? rest : jolt); // a second later, shaken again: a second one
  snprintf(line, sizeof line, "at rest and knocked it counts no shake (%d); shaken, one; still being shaken, no more; shaken again later, another (%d)", knocks, shakes);
  check(knocks == 0 && shakes == 2, line);
  { // a part that never reads a thing at rest (2026-12-19: an axis stuck at the end of its range, 2.1 g lying still) is not believed
    tilt::Shaken stuck;
    const float wrong[3] = {-0.13f, 2.0f, 0.67f};
    int counted = 0;
    for (int n = 0; n < 500; n++) counted += stuck.feed(wrong);
    const bool was_odd = stuck.odd();
    for (int n = 0; n < 10; n++) counted += stuck.feed(rest);   // mended: at rest again...
    int after = 0;
    for (int n = 0; n < 12; n++) after += stuck.feed(n % 2 ? rest : jolt); // ...and a real shaking counts
    snprintf(line, sizeof line, "a part stuck at 2.1 g counts no shake in twenty seconds (%d) and is called odd; mended and shaken, it counts one (%d)", counted, after);
    check(counted == 0 && was_odd && !stuck.odd() && after == 1, line);
  }
}
// The same chip under the fit's thread (fit.cpp: tilt_model), as Hubba has it.
static FakeChip thread_chip;

// ---- the sixteen made of numbers, on a clock of the check's own (fit.cpp: replay_us) ----
// A round is each part's reading of a magnet (or of none), its own offset, and noise if any, straight into the fit's
// round (tmag_round) a hundredth of a second after the last. Minutes of the locator's rules pass in a second.
static float offset_of[tmag::N][3], noise_mt;
static Vec3 earth_is, held_in[tmag::N]; // a field alike on all sixteen (the earth's, as the thing is held), and one that is not (the probe in its holder): the fit's frame, mT. None until zero_case, below
static Vec3 around[tmag::N]; // ...and what stands around the thing (steel on the bench, a relay's coil held in): another at every sensor
static std::mt19937 dice(1);
static void readings(float raw[tmag::N][3], const float *at, const float *moment) {
  for (int n = 0; n < tmag::N; n++) {
    const Vec3 m = at ? magFitDipoleField(PLACE[n], {at[0], at[1], at[2]}, {moment[0], moment[1], moment[2]}) : Vec3{0, 0, 0};
    const Vec3 b = {m.x + earth_is.x + held_in[n].x + around[n].x, m.y + earth_is.y + held_in[n].y + around[n].y, m.z + earth_is.z + held_in[n].z + around[n].z};
    const float back[3] = {-b.x, b.y, -b.z};
    tmag::to_sensor(back, tmag::TURN[n], raw[n]);
    for (int a = 0; a < 3; a++) raw[n][a] += offset_of[n][a] + noise_mt * std::normal_distribution<float>()(dice);
  }
}
static float hand_g, hand_dps; // held in a hand (zero_case, "held"): the tilt sensor's force and rate of turn never rest, by so much either way at a few Hz...
static Vec3 hand_earth;        // ...about the earth's field as the thing is then held, which wobbles by 0.003 mT with it
static FitNow rounds(int count, const float *at = nullptr, const float *moment = nullptr) {
  for (int k = 0; k < count; k++) {
    if (hand_g > 0 || hand_dps > 0) {
      static int n;
      const float t = n++ * 0.01f;
      tilt_now.down[0] = hand_g * sinf(t * 19), tilt_now.down[1] = hand_g * sinf(t * 23 + 1), tilt_now.spin[0] = hand_dps * sinf(t * 17 + 2), tilt_now.spin[1] = hand_dps * sinf(t * 21);
      earth_is = {hand_earth.x + 0.003f * sinf(t * 9 + 2), hand_earth.y + 0.003f * sinf(t * 13), hand_earth.z + 0.003f * sinf(t * 7 + 1)};
    }
    float raw[tmag::N][3];
    readings(raw, at, moment);
    replay_us += 10000, tmag_round(raw, tmag::ALL, tmag::ALL);
  }
  return fit_now();
}
// ...and the same readings into the fit as it was for the sixteen until the locator (2026-12-12): fields_in, which the serial
// board still has, with the levers fit_start gave it then. A fit held or refused by its misfit, residual over signal.
static FitNow rounds_as_it_was(int count, const float *at = nullptr, const float *moment = nullptr) {
  SENSORS = tmag::N, SEEN_BY = 2, PRESENT_MT = 0.03f, SMOOTH = 0.12f, QUICK = 0.5f;
  for (int k = 0; k < count; k++) {
    float raw[tmag::N][3];
    readings(raw, at, moment);
    Vec3 field[MOST];
    bool use[MOST];
    for (int n = 0; n < tmag::N; n++) {
      float back[3];
      tmag::to_array(raw[n], tmag::TURN[n], back);
      field[n] = {-back[0], back[1], -back[2]}, use[n] = true;
    }
    replay_us += 10000, fields_in(field, use);
  }
  return fit_now();
}

// ---- the zeros keeping themselves (fit.cpp: "the earth's field", "parked", a zero asked for; Kevin, 2026-12-28: "still the
// zeroing is wonky. we need soe way to constantly adjust the zero so the probe is alway spot on without needing to run
// a rezero every boot") ----
// A case is a process of its own (the fit's state is the process's), on the check's own clock, with the sensors' noise
// in the readings. What comes back, in the exit status, is how far off the pointer is, in tenths of a millimetre: 250
// and more is "no pointer". `follow`: the earth's field is followed, as it comes; not: "earth follow=0", the readings
// as they are read, which is how it was until that night.
static const float KEVINS_HOLDER[tmag::N][3] = {{-0.5251f, -0.3220f, 0.1522f}, {-0.2372f, 0.4688f, -0.0912f}, {0.0901f, 0.2633f, -0.0519f}, {0.0952f, 0.1251f, -0.0289f}, {0.0547f, 0.0519f, -0.0091f}, {0.0373f, 0.0223f, -0.0015f}, {0.0235f, 0.0137f, -0.0037f}, {0.0183f, 0.0084f, -0.0035f},
                                                 {-0.0128f, 0.0016f, -0.0006f}, {-0.0107f, -0.0016f, -0.0012f}, {-0.0112f, 0.0011f, 0.0019f}, {-0.0097f, 0.0036f, -0.0025f}, {-0.0073f, 0.0077f, -0.0039f}, {-0.0013f, 0.0017f, -0.0012f}, {0.0001f, 0.0009f, 0.0035f}, {0.0006f, 0.0029f, -0.0011f}}; // the holder of his case as he taught it that night (data/dock: the fit's frame, mT)
static int zero_case(int which, bool follow) {
  const float taught = which == 65 ? 0.8f : which == 66 ? 1.5f : 1; // his holder's field, as taught and as it lies there: so many times what it was that night (a millimetre of seat is a tenth of it)
  const float S = 18914, wand[3] = {S * 0.33f, S * 0.33f, S * 0.884f}; // his wand's magnet, as the calibration measured it, leaning as a pen is held
  const float middle[3] = {0, 0, 30}, side[3] = {40, 25, 25}, edge[3] = {0, 110, 45}; // 20 mm over the glass's middle; half way out; where the sensors see it and no fit holds it
  const auto off = [](const FitNow &f, const float *at) { return !f.tracking ? 255 : (int)fminf(249, 10 * sqrtf((f.x - at[0]) * (f.x - at[0]) + (f.y - at[1]) * (f.y - at[1]) + (f.z - at[2]) * (f.z - at[2]))); };
  const auto off_at = [&](float seconds, const float *at) { // the wand there for so long: how far off the pointer is over the last half second of it, on average, tenths of a mm (255: no pointer in a round of that)
    rounds((int)lroundf(seconds * 100) - 50, at, wand);
    int sum = 0, worst = 0;
    for (int k = 0; k < 50; k++) {
      const int now = off(rounds(1, at, wand), at);
      sum += now, worst = std::max(worst, now);
    }
    return worst >= 250 ? 255 : (sum + 25) / 50;
  };
  const auto held_as = [](float by) { earth_is = {0.42f * by, -0.30f * by, 0.857f * by}; }; // (the earth's field in the sensors: so much another than at first)
  const auto turned = [&](float by, const float *at) { // the thing turned, in a third of a second: the earth's field in the sensors another, and the tilt sensor saying so by its rate of turn
    held_as(by), tilt_now.spin[0] = 60;
    rounds(30, at, wand), tilt_now.spin[0] = 0;
  };
  const auto lies = [&](bool there) {
    for (int n = 0; n < tmag::N; n++) held_in[n] = there ? Vec3{taught * KEVINS_HOLDER[n][0], taught * KEVINS_HOLDER[n][1], taught * KEVINS_HOLDER[n][2]} : Vec3{0, 0, 0};
  };
  const auto s = [](float seconds) { return (int)lroundf(seconds * 100); };
  noise_mt = 0.017f;
  for (int n = 0; n < tmag::N; n++)
    for (int a = 0; a < 3; a++) offset_of[n][a] = 0.05f * (float)((n * 7 + a * 3) % 11 - 5) / 5;
  char folder[] = "/tmp/hubba-zero-XXXXXX";
  const bool kept = which == 3 || which == 5 || which == 8 || which == 12 || which == 13 || which == 24 || which == 25 || which == 56 || (which >= 65 && which <= 66) || (which >= 73 && which <= 74) || which == 88, holder = which == 5 || which == 8 || which == 11 || which == 12 || which == 13 || which == 24 || which == 25 || which == 56 || (which >= 65 && which <= 66) || (which >= 73 && which <= 74) || which == 88; // a zero kept from the start before (the sensors' own offsets); his holder taught
  setenv("HUBBA_DOCK", "", 1);
  if ((kept || holder) && mkdtemp(folder)) {
    const std::string file = std::string(folder) + "/dock";
    setenv("HUBBA_DOCK", file.c_str(), 1);
    if (FILE *z = kept ? fopen((file + ".zero").c_str(), "w") : nullptr) {
      for (int n = 0; n < tmag::N; n++) {
        float back[3];
        tmag::to_array(offset_of[n], tmag::TURN[n], back);
        const float *wrong = which == 12 ? KEVINS_HOLDER[n] : nullptr; // (case 12: the kept zero is the probe-away one LESS the holder's field)
        fprintf(z, "%.4f %.4f %.4f\n", -back[0] - (wrong ? wrong[0] : 0), back[1] - (wrong ? wrong[1] : 0), -back[2] - (wrong ? wrong[2] : 0));
      }
      fclose(z);
    }
    if (FILE *d = holder ? fopen(file.c_str(), "w") : nullptr) {
      for (int n = 0; n < tmag::N; n++) fprintf(d, "%.4f %.4f %.4f\n", taught * KEVINS_HOLDER[n][0], taught * KEVINS_HOLDER[n][1], taught * KEVINS_HOLDER[n][2]);
      fclose(d);
    }
  }
  if (which == 3) held_as(0.05f); // (held another way than when the zero was kept)
  if (which == 5 || which == 24 || which == 25 || which == 56 || (which >= 65 && which <= 66) || (which >= 73 && which <= 74) || which == 88) lies(true);
  replay_us = 1;
  tmag_begin();
  tilt_now.there = true, tilt_now.has = 1, tilt_now.down[2] = 1; // (a tilt sensor that answers, the thing lying flat and still)
  if (which == 77) tilt_now.spin[1] = 25; // (case 77: a chip whose rate of turn stands at 25 degrees a second with the thing at rest, its own offset)
  const float *first = which == 3 ? middle : nullptr; // (case 3: the wand is there as it starts)
  rounds(s(1.5f), first, wand);
  for (const char *lever : {"present=0.03", "smooth=0.12", "strength=18914"}) fit_say(lever);
  if (!follow && which < 20) fit_say("earth follow=0"), fit_say("fast zero=0"); // (as until 2026-12-28: neither the earth's field followed nor, since 2026-12-29, a fast zero at rest, which takes what all read alike too. From 20 on `follow` is each case's own: below)
  int out = 255;
  if (which == 0) rounds(s(3), middle, wand), turned(0.05f, middle), out = off_at(5, middle);                                  // turned under the wand: five seconds on
  if (which == 1) rounds(s(3), middle, wand), turned(0.02f, middle), out = off_at(2, middle);                                  // ...a tilt's worth: two seconds on
  if (which == 2) turned(0.08f, nullptr), rounds(s(1)), out = off_at(2, middle);                                               // turned over with the wand away; the wand comes a second later
  if (which == 3) out = off_at(2, middle);                                                                                      // a start with the wand over the glass
  if (which == 4) rounds(s(5), edge, wand), turned(0.05f, edge), rounds(s(5), edge, wand), out = off_at(3, middle);            // turned while the wand hangs at the edge of reach
  if (which == 5) rounds(s(3)), turned(0.08f, nullptr), rounds(s(5)), lies(false), out = off_at(3, middle);                    // turned over with the probe in its holder, then taken up
  if (which == 6) { // held in a hand over the glass's middle for a minute: a hand sways (here by a millimetre and a half, each way at its own pace)
    if (!follow) fit_say("earth follow=0.3"), fit_say("park still=4"); // (`follow` here: still is a millimetre, as it comes; not: 4 mm, as it was)
    FitNow f = fit_now();
    for (int k = 0; k < 6000; k++) {
      const float t = k * 0.01f, here[3] = {1.5f * sinf(t * 0.9f), 1.5f * sinf(t * 0.6f + 1), 30 + sinf(t * 0.4f)};
      f = rounds(1, here, wand);
    }
    out = off(f, middle);
    if (out < 250) out = off_at(1.5f, side);
  }
  if (which == 7) out = rounds(s(36), middle, wand).present ? 254 : 0; // laid down there, not a hair's sway: after half a minute a zero, and nothing shows
  if (which == 8) { // a zero asked for with the probe in its holder, then the probe taken up
    fit_say("dock rezero=0"), fit_say("dock away=0");
    rounds(s(2), middle, wand), lies(true), rounds(s(6));
    fit_say("zero"), rounds(s(3)), lies(false);
    const int first_off = off_at(1.5f, middle);
    out = std::max(first_off, off_at(1.5f, side));
  }
  if (which == 11) { // a start with the holder taught, NO zero kept and the probe AWAY: such a start is taken for the probe in its holder, and the first sign of a magnet takes the holder's field out of zeros that never had it
    fit_say("dock rezero=3"); // (a zero by itself after three seconds at rest "in its holder", not twenty: before the locator takes what shows there into the zeros by its own rule)
    rounds(s(3), middle, wand), rounds(s(45)); // the wand over the glass, no fit; then away, while those zeros show the holder's field: "in its holder", and a zero by itself
    fit_say("zero"), rounds(s(3)); // a zero asked for with the probe away
    out = off_at(2, middle);
  }
  if (which == 12) { // ...and with a zero kept that is itself wrong by the holder's field: "zero" is held against it and cannot know; "zero away" is the way out, and the kept zero is put right by the probe in use
    rounds(s(3), middle, wand), rounds(s(10));
    if (follow) fit_say("zero"), fit_say("zero away"); // (the two lines Settings' Re-zero row says, in its order: desk/settings.py. A Hubba from before knows only the first)
    else fit_say("zero");
    rounds(s(3));
    out = off_at(3, middle);
    if (follow && out < 250) rounds(s(70)), fit_say("zero"), rounds(s(3)), out = std::max(out, off_at(2, middle)); // (a minute on, the kept zero is the right one: a "zero" is held against it, and is right)
  }
  if (which == 13) { // the probe shifts in its holder after its first zero there (the thing carried with the probe in it), lies on through two more zeros by itself, and is taken up and used beside the holder
    if (!follow) fit_say("dock nudge=0"); // (`follow` here: the shift is looked for, as it comes; not: as until 2026-12-28)
    rounds(s(3), middle, wand), lies(true), rounds(s(40));
    for (int n = 0; n < tmag::N; n++) held_in[n] = {1.05f * (KEVINS_HOLDER[n][0] + 0.03f * KEVINS_HOLDER[n][1]), 1.05f * (KEVINS_HOLDER[n][1] - 0.03f * KEVINS_HOLDER[n][0]), 1.05f * KEVINS_HOLDER[n][2]}; // a twentieth more of its field, turned by two degrees: 0.037 mT at S1
    rounds(s(160)), lies(false);
    const float beside[3] = {magArray.position[0].x * 0.6f, magArray.position[0].y * 0.6f, 25}; // over the glass, toward S1 (the sensor by his holder)
    out = off_at(3, beside);
  }
  if (which == 9 || which == 10) { // the thing rocked in the hand all the while (the tilt sensor says "turning" throughout) with the earth's field in the sensors as it was: the wand going about the glass for 40 s, held for 20, taken away. 9: how far off the pointer was on average; 10: how far the earth's term strayed
    float most = 0, sum = 0;
    int counted = 0;
    FitNow f = fit_now();
    for (int k = 0; k < 6300; k++) {
      const float t = k * 0.01f, about[3] = {60 * sinf(t * 0.7f), 38 * sinf(t * 1.1f + 1), 22 + 8 * sinf(t * 0.5f)};
      tilt_now.spin[0] = 25 * sinf(t * 3); // (to and fro, a few degrees each way)
      f = rounds(1, k < 4000 ? about : k < 6000 ? side : nullptr, wand);
      most = fmaxf(most, fmaxf(fabsf(f.earth[0]), fmaxf(fabsf(f.earth[1]), fabsf(f.earth[2]))));
      if (k >= 200 && k < 4000) sum += f.tracking ? fminf(25, sqrtf((f.x - about[0]) * (f.x - about[0]) + (f.y - about[1]) * (f.y - about[1]) + (f.z - about[2]) * (f.z - about[2]))) : 25, counted++;
    }
    out = f.present ? 255 : which == 9 ? (int)lroundf(10 * sum / counted) : (int)fminf(249, lroundf(most * 10000)); // (tenths of a mm; tenths of a microtesla)
  }
  // ---- moved (fit.cpp: "moved"; Kevin, 2026-12-29: "the probe tracking is fine until I move the board and then it's way off") ----
  if (which >= 20) {
    const float far_up[3] = {0, 0, 110}, by_relay[3] = {-40, -25, 25}; // 100 mm over the glass's middle; over the glass by the relay (below)
    const auto bench = [](float share) { // what the bench has of steel and magnets where the thing now lies: another at every sensor, a slope of 0.03 mT across the rows and 0.02 alike
      for (int n = 0; n < tmag::N; n++) {
        const float x = PLACE[n].x / 72, y = PLACE[n].y / 48;
        around[n] = {share * (0.015f * x + 0.0084f), share * (0.010f * y - 0.006f), share * (-0.012f * x + 0.008f * y + 0.0171f)};
      }
    };
    const auto slid = [&](const float *at) { // slid across the bench in a fifth of a second: no turn, the force another for as long, the bench's field another from then on
      for (int k = 0; k < 20; k++) tilt_now.down[0] = 0.12f * sinf(k * 0.314f), tilt_now.down[1] = -0.05f * sinf(k * 0.628f), bench((k + 1) / 20.0f), rounds(1, at, wand);
      tilt_now.down[0] = tilt_now.down[1] = 0;
    };
    const auto knocked = [&](const float *at) { tilt_now.down[0] = 0.1f, rounds(8, at, wand), tilt_now.down[0] = 0; }; // a knock on the bench: the force alone, and nothing is another after it
    const auto hover = [&](float seconds, const float *at) { // a wand held there in a hand, its tremor 0.3 mm rms at 3 to 5 Hz, the bench knocked every ten seconds: the worst second's mean of how far off the pointer is, tenths of a mm (255: no pointer for a second)
      int worst = 0, sum = 0, tracked = 0;
      for (int k = 0; k < s(seconds); k++) {
        const float t = k * 0.01f, here[3] = {at[0] + 0.42f * sinf(t * 19.5f), at[1] + 0.42f * sinf(t * 27.0f + 1), at[2] + 0.42f * sinf(t * 31.4f + 2)};
        if (k % 1000 == 500) tilt_now.down[0] = 0.1f;
        if (k % 1000 == 508) tilt_now.down[0] = 0;
        const int now = off(rounds(1, here, wand), at);
        if (now < 250) sum += now, tracked++;
        if (k % 100 == 99) {
          if (k >= 300) worst = std::max(worst, tracked ? (sum + tracked / 2) / tracked : 255);
          sum = tracked = 0;
        }
      }
      return worst;
    };
    if (!follow && (which <= 27 || which == 54 || which == 55)) fit_say("fast zero=0"); // (20 to 27, 54 and 55, not `follow`: no fast zero, the fit as it was until 2026-12-29)
    rounds(s(3));
    if (which == 20 || which == 21) slid(nullptr), rounds(s(which == 20 ? 1 : 3)), out = off_at(1.5f, middle); // slid with the wand away; the wand over the middle 1 s, 3 s after
    if (which == 22 || which == 23) bench(1), turned(0.05f, nullptr), rounds(s(which == 22 ? 1 : 3)), out = off_at(1.5f, middle); // turned, and what stands around is another too
    if ((which == 22 || which == 23) && !follow && (moved || moved_at)) out = 0; // ("fast zero=0" was said before anything moved: nothing is latched by that turn, and no time of moving is kept for the zeros by itself to wait on. 0: one was, which the line that asks for "as it was" will not take)
    if (which == 24 || which == 25 || which == 65 || which == 66 || which == 74 || which == 88) { // carried for two seconds with the probe in its holder (where it shifts, as in case 13), set down, the probe taken up 1 s, 3 s after (65 and 66: 1 s after, the holder taught at 0.8 and 1.5 times his field. 74 and 88: 1 s after, the thing having lain there for 25 s and for 40 s since its start before it is carried: no zero by itself yet, and one falls due as it is taken up)
      if (which == 74 || which == 88) rounds(s(which == 74 ? 25 : 40));
      const int zeros_were = fit_now().dock_zeros;
      for (int k = 0; k < 200; k++) {
        const float t = k * 0.01f;
        tilt_now.spin[0] = 40 * sinf(t * 5), tilt_now.spin[1] = 25 * sinf(t * 3.1f + 1), tilt_now.down[0] = 0.2f * sinf(t * 2), tilt_now.down[1] = 0.1f * sinf(t * 3);
        held_as(0.06f * (k + 1) / 200), bench((k + 1) / 200.0f);
        if (k == 100)
          for (int n = 0; n < tmag::N; n++) held_in[n] = {taught * 1.05f * (KEVINS_HOLDER[n][0] + 0.03f * KEVINS_HOLDER[n][1]), taught * 1.05f * (KEVINS_HOLDER[n][1] - 0.03f * KEVINS_HOLDER[n][0]), taught * 1.05f * KEVINS_HOLDER[n][2]};
        rounds(1);
      }
      tilt_now.spin[0] = tilt_now.spin[1] = 0, tilt_now.down[0] = tilt_now.down[1] = 0;
      const bool in_carry = fit_now().dock_zeros != zeros_were;
      rounds(s(which == 25 ? 3 : 1)), lies(false);
      const float beside[3] = {magArray.position[0].x * 0.6f, magArray.position[0].y * 0.6f, 25};
      const int first_off = off_at(1.5f, middle);
      out = std::max(first_off, off_at(1.5f, beside));
      if ((which == 74 || which == 88) && in_carry) out = 254; // (a zero by itself was begun while it was carried)
    }
    if (which == 26 || which == 27) { // a relay's coil held in behind the panel, said as it is: 0.1 mT at the two sensors by it, a third of that at the next two, and no tilt event
      fit_say("moved");
      for (int n = 0; n < tmag::N; n++) around[n] = magFitDipoleField(PLACE[n], {-40, -20, -8}, {0, 0, 2000});
      rounds(s(which == 26 ? 1 : 3));
      const int first_off = off_at(1.5f, middle);
      out = std::max(first_off, off_at(1.5f, by_relay));
    }
    if (which == 53) { // the bench knocked with the wand held 100 mm over the glass, which then comes down to the middle: what a fast zero has of it (0: none was taken), else how far off the pointer is a second on
      rounds(s(2), far_up, wand), knocked(far_up), rounds(s(1.5f), far_up, wand);
      const int taken = fit_now().fast_zeros;
      out = off_at(1.5f, middle);
      if (taken) out = 254;
    }
    if (which == 28 || which == 29) { // slid with the wand held 100 mm over the glass (in the other hand), where no shape tells it from the bench. 28: then taken away, and back over the middle 2 s later; 29: then straight down to the middle
      if (!follow) fit_say("fast heal=1"); // (not `follow`: the doubt, as it came until 2026-12-30)
      rounds(s(2), far_up, wand), slid(far_up), rounds(s(1.5f), far_up, wand);
      if (which == 28) rounds(s(2)), out = off_at(1.5f, middle);
      else out = off_at(3, middle);
    }
    if ((which >= 30 && which <= 32) || (which >= 50 && which <= 52)) { // a wand hovering in a hand for a minute, 10, 20, 40 mm over the glass's middle (50 to 52: the same with "fast zero=0")
      if (!follow) fit_say("park=0");
      if (which >= 50) fit_say("fast zero=0");
      const float here[3] = {0, 0, which % 10 == 0 ? 20.0f : which % 10 == 1 ? 30.0f : 50.0f};
      rounds(s(1), here, wand), out = hover(60, here);
      if (fit_now().fast_zeros) out = 254;
    }
    if (which == 33) { // a wand lying on the glass, half way out
      const float flat[3] = {S, 0, 0}, lying[3] = {40, 25, 13};
      rounds(s(1), lying, flat);
      for (int k = 0; k < 4; k++) knocked(lying), rounds(s(5), lying, flat);
      out = 0;
      for (int k = 0; k < 50; k++) out = std::max(out, off(rounds(1, lying, flat), lying));
    }
    if (which == 35 || which == 36 || which == 86 || which == 97 || which == 98) { // slid with the wand in use half way out (35; 86: the same slide with a turn in it, 30 degrees a second; 97: that at "moved in use=0"; 98: at 0 and then said back to 1), or the wand there a third of a second after the slide, before any zero could be taken (36): it stays 3 s (not `follow`: how far off it is then), goes for a second and a half, and comes over the middle
      if (which == 97 || which == 98) fit_say("moved in use=0");
      if (which == 98) fit_say("moved in use=1");
      if (which != 36) rounds(s(2), side, wand), tilt_now.spin[2] = which == 35 ? 0 : 30, slid(side), tilt_now.spin[2] = 0;
      else slid(nullptr), rounds(30);
      out = off_at(3, side);
      if (follow) rounds(s(1.5f)), out = off_at(1.5f, middle);
    }
    if ((which >= 37 && which <= 40) || which == 81) { // the slide of case 20 with a lever off, or no tilt chip answering: as it was
      if (which == 37) fit_say("fast zero=0");
      if (which == 81) fit_say("fast steady=0.0001"); // (no half second is that steady)
      if (which == 38) fit_say("moved g=0");
      if (which == 39) tilt_now.there = false;
      if (which == 40) fit_say("fast away=0");
      slid(nullptr), rounds(s(1)), out = off_at(1.5f, middle);
    }
    if (which == 41) { // the relay of case 26 held in, and let go three seconds later (said each time): the wand over the glass a second after
      fit_say("moved");
      for (int n = 0; n < tmag::N; n++) around[n] = magFitDipoleField(PLACE[n], {-40, -20, -8}, {0, 0, 2000});
      rounds(s(3)), fit_say("moved");
      for (int n = 0; n < tmag::N; n++) around[n] = {0, 0, 0};
      rounds(s(1));
      const int first_off = off_at(1.5f, middle);
      out = std::max(first_off, off_at(1.5f, by_relay));
    }
    if (which == 42) { // nothing moved and nothing said: the wand about the glass for twenty seconds, away for five. How many fast zeros (100 more if any sensor's own offset is not exactly nothing)
      for (int k = 0; k < 2000; k++) {
        const float t = k * 0.01f, about[3] = {60 * sinf(t * 0.7f), 38 * sinf(t * 1.1f + 1), 22 + 8 * sinf(t * 0.5f)};
        rounds(1, about, wand);
      }
      out = rounds(s(5)).fast_zeros;
      for (int n = 0; n < tmag::N; n++) out += fast_now[n].x != 0 || fast_now[n].y != 0 || fast_now[n].z != 0 ? 100 : 0;
    }
    if (which == 43) { // the relay held in and said while the wand is in use half way out: 3 s on (not `follow`), and after the wand has been away for a second and a half
      rounds(s(2), side, wand), fit_say("moved");
      for (int n = 0; n < tmag::N; n++) around[n] = magFitDipoleField(PLACE[n], {-40, -20, -8}, {0, 0, 2000});
      out = off_at(3, side);
      if (follow) rounds(s(1.5f)), out = off_at(1.5f, middle);
    }
    if (which >= 45 && which <= 48) { // the shape by itself: what his wand 40, 60, 80, 100 mm over the glass's middle leaves of a plane across the rows, half a second's mean of the readings in their noise, in 0.0001 mT
      const float up[3] = {0, 0, which == 45 ? 50.0f : which == 46 ? 70.0f : which == 47 ? 90.0f : 110.0f};
      Vec3 mean[tmag::N] = {}, plane[tmag::N];
      for (int k = 0; k < 50; k++) {
        float raw[tmag::N][3];
        readings(raw, up, wand);
        for (int n = 0; n < tmag::N; n++) {
          const float less[3] = {raw[n][0] - offset_of[n][0], raw[n][1] - offset_of[n][1], raw[n][2] - offset_of[n][2]};
          float back[3];
          tmag::to_array(less, tmag::TURN[n], back);
          mean[n] = {mean[n].x - back[0] / 50, mean[n].y + back[1] / 50, mean[n].z - back[2] / 50};
        }
      }
      fast_plane(mean, tmag::ALL, plane);
      float bump = 0;
      for (int n = 0; n < tmag::N; n++) bump += (mean[n].x - plane[n].x) * (mean[n].x - plane[n].x) + (mean[n].y - plane[n].y) * (mean[n].y - plane[n].y) + (mean[n].z - plane[n].z) * (mean[n].z - plane[n].z);
      out = (int)fminf(249, lroundf(10000 * sqrtf(bump / 48)));
    }
    // ---- held in a hand: the tilt sensor never rests (Kevin's: 0.03 to 0.11 g from one look to the next, 0.3 s apart, on 2026-12-28) ----
    const auto picked_up = [&] { // taken up and carried for two seconds, as cases 24 and 25 are, to where the bench's field is the slope; then held
      for (int k = 0; k < 200; k++) {
        const float t = k * 0.01f;
        tilt_now.spin[0] = 40 * sinf(t * 5), tilt_now.spin[1] = 25 * sinf(t * 3.1f + 1), tilt_now.down[0] = 0.2f * sinf(t * 2), tilt_now.down[1] = 0.1f * sinf(t * 3);
        held_as(0.06f * (k + 1) / 200), bench((k + 1) / 200.0f);
        rounds(1);
      }
      hand_earth = earth_is, hand_g = 0.05f, hand_dps = 5;
    };
    if (which == 54 || which == 55) picked_up(), rounds(s(which == 54 ? 1 : 3)), out = off_at(1.5f, middle); // picked up, carried, held: the wand over the glass 1 s, 3 s after the carry
    if (which == 56) { // held in a hand for a hundred seconds with the probe in its holder: how many zeros by itself it has had there (on a bench: at 20 s and at 80)
      const int before = fit_now().dock_zeros;
      if (follow) picked_up();
      out = rounds(s(100)).dock_zeros - before;
    }
    if (which >= 57 && which <= 59) { // a wand held in a hand over the glass's middle for a minute, swaying by a millimetre and a half (case 6's), 20, 40, 60 mm up, the park rule as it comes: then moved half way out. (No longer than a minute: 60 mm up the locator's own following of what it cannot fit takes the wand's field into its zeros in two, whatever is done here: three of twelve runs of the noise)
      const float up = which == 57 ? 30.0f : which == 58 ? 50.0f : 70.0f;
      if (!follow) fit_say("park over=0"); // (not `follow`: as until 2026-12-30)
      FitNow f = fit_now();
      const int zeros = magArray.baselineCount;
      for (int k = 0; k < 6000; k++) {
        const float t = k * 0.01f, here[3] = {1.5f * sinf(t * 0.9f), 1.5f * sinf(t * 0.6f + 1), up + sinf(t * 0.4f)};
        f = rounds(1, here, wand);
      }
      const float there[3] = {0, 0, up};
      out = (int)magArray.baselineCount != zeros ? 254 : off(f, there); // (254: a zero was taken under it)
      if (out < 250) out = off_at(1.5f, side);
    }
    if (which >= 60 && which <= 62) { // nothing in a hand, and still for a minute and a half: a wand left lying beside the panel's end at the glass's level (60); one laid on a stand 30 mm over the glass's middle (61), and 60 mm (62). 0: nothing shows any more; 254: a magnet is still read
      const float beside[3] = {125, 10, 8}, stand[3] = {0, 0, which == 61 ? 40.0f : 70.0f}, flat[3] = {S, 0, 0};
      if (!follow) fit_say("park over=0");
      out = rounds(s(90), which == 60 ? beside : stand, which == 60 ? flat : wand).present ? 254 : 0;
    }
    if (which == 63) { // held in a hand all the while, nothing carried anywhere: the wand comes to hang 100 mm over the glass in the other hand, the hand that holds the thing turns it by five degrees meanwhile (0.004 mT of the earth's field), and the wand comes down to the middle. 254 if a fast zero took any of the wand
      hand_earth = earth_is, hand_g = 0.05f, hand_dps = 5;
      rounds(s(3)), rounds(s(2), far_up, wand);
      for (int k = 0; k < 50; k++) tilt_now.spin[2] = 10, hand_earth = {0.42f * 0.004f * (k + 1) / 50, -0.30f * 0.004f * (k + 1) / 50, 0.857f * 0.004f * (k + 1) / 50}, rounds(1, far_up, wand);
      tilt_now.spin[2] = 0, rounds(s(3), far_up, wand);
      const int taken = fit_now().fast_zeros;
      out = taken ? 254 : off_at(1.5f, middle);
    }
    if (which == 64) { // a wand lying on the glass for 45 s, the park rule as it comes: how far off its pointer is then (it is under the rule's 12 mm, and was never parked)
      const float flat[3] = {S, 0, 0}, lying[3] = {40, 25, 13};
      out = off(rounds(s(45), lying, flat), lying);
    }

    // ---- 2026-12-30, after the review: what each rule alone keeps out, and each lever ----
    const auto glide = [&](const float *from, const float *to, int n) { // the wand from here to there in so many rounds
      for (int k = 0; k < n; k++) {
        const float u = (k + 1.0f) / n, here[3] = {from[0] + u * (to[0] - from[0]), from[1] + u * (to[1] - from[1]), from[2] + u * (to[2] - from[2])};
        rounds(1, here, wand);
      }
    };
    const auto relay = [] { // the coil of cases 26 and 41, held in
      for (int n = 0; n < tmag::N; n++) around[n] = magFitDipoleField(PLACE[n], {-40, -20, -8}, {0, 0, 2000});
    };
    const auto none_fast = [] { // every sensor's own fast zero is exactly nothing
      for (int n = 0; n < tmag::N; n++)
        if (fast_now[n].x != 0 || fast_now[n].y != 0 || fast_now[n].z != 0) return false;
      return true;
    };
    if (which == 67 || which == 93 || which == 94) { // TAPPED: the thing lying still and nothing moved. The wand in use for 3 s with a tap in it (one look of the tilt chip 0.06 g off, the next time 0.25: the panel's recording of 2026-12-28 has them from 0.04 to 0.25; and with it a rate of turn of 5 degrees a second, which a tap may well give: that recording has no rates), then resting 100 mm over the glass for 2 s; twelve times. How far off it is in use, on average (a round with no pointer: 25 mm); 254 if a fast zero was taken. Not `follow`: "fast zero=0"
      if (which != 67) fit_say("moved in use=2"); // (93: any jolt is a move with the wand in use, as until the tap's rule. Its figure whether a fast zero was taken or not; not `follow`: how many were. 94: and said back to 1: as 67)
      if (which == 94) fit_say("moved in use=1");
      if (!follow && which == 67) fit_say("fast zero=0");
      int sum = 0, counted = 0;
      for (int rep = 0; rep < 12; rep++) {
        glide(far_up, middle, 30);
        for (int k = 0; k < 300; k++) {
          tilt_now.down[0] = k >= 150 && k < 154 ? (rep & 1 ? 0.25f : 0.06f) : 0, tilt_now.spin[0] = k >= 150 && k < 154 ? 5.0f : 0;
          const int now = off(rounds(1, middle, wand), middle);
          if (k >= 30) sum += std::min(now, 250), counted++;
        }
        glide(middle, far_up, 30), rounds(s(2), far_up, wand);
      }
      out = which == 93 ? (follow ? std::min(249, (sum + counted / 2) / counted) : std::min(249, fit_now().fast_zeros)) : fit_now().fast_zeros ? 254 : std::min(249, (sum + counted / 2) / counted);
    }
    if (which == 95 || which == 96) { // TURNED IN USE: held in a hand (as case 63). The wand in use for 3 s, and in the middle of that the thing turned by five degrees in half a second (10 degrees a second; the earth's field another by 0.004 mT alike, one way and the next time back), then the wand resting 100 mm over the glass for 2 s; twelve times. How far off it is in use, on average over the rounds that have a pointer. 95: as it comes, "moved in use=1" (not `follow`: "fast zero=0"); 96: "moved in use=0"
      if (which == 96) fit_say("moved in use=0");
      if (!follow) fit_say("fast zero=0");
      hand_earth = earth_is, hand_g = 0.05f, hand_dps = 5;
      rounds(s(3));
      int sum = 0, counted = 0;
      float by = 0;
      for (int rep = 0; rep < 12; rep++) {
        glide(far_up, middle, 30);
        for (int k = 0; k < 300; k++) {
          const bool turns = k >= 150 && k < 200;
          tilt_now.spin[2] = turns ? 10.0f : 0;
          if (turns) by += (rep & 1 ? -1 : 1) * 0.004f / 50, hand_earth = {0.42f * by, -0.30f * by, 0.857f * by};
          const int now = off(rounds(1, middle, wand), middle);
          if (k >= 30 && now < 250) sum += now, counted++;
        }
        glide(middle, far_up, 30), rounds(s(2), far_up, wand);
      }
      out = counted ? std::min(249, (sum + counted / 2) / counted) : 255;
    }
    if (which == 68) { // THE FIRST USE AFTER A MOVE: the slide of case 20, its zero taken; two seconds on the wand comes, pausing a second 100 mm over the glass on its way down to the middle. Not `follow`: "fast heal=1", the doubt, as it came until 2026-12-30
      const float off_far[3] = {0, 0, 400};
      if (!follow) fit_say("fast heal=1");
      slid(nullptr), rounds(s(2));
      glide(off_far, far_up, 40), rounds(s(1), far_up, wand), glide(far_up, middle, 30);
      out = off_at(1.5f, middle);
    }
    if (which == 69 || which == 70) { // the relay held in and said while the wand comes to where no fit holds it, and stays a second and a half; then over the middle. 69: laid down beside the panel's end, 0.2 mT at the sensor by it, beyond the bar; 70: hanging at the edge of reach, 0.07 mT, under it. Not `follow`: "fast zero=0" (the coil's own field in the zeros' way, and nothing else)
      const float flat[3] = {S, 0, 0}, beside[3] = {105, 10, 8};
      if (!follow) fit_say("fast zero=0");
      rounds(s(2)), fit_say("moved"), relay();
      rounds(s(1.5f), which == 69 ? beside : edge, which == 69 ? flat : wand);
      out = off_at(1.5f, middle);
    }
    if (which == 71) { // THE SHAPE ALONE: a knock, and then the wand comes to hang at the edge of reach, where no fit holds it. What is read is another than before the knock, steady, under the bar: a bump. Over the middle a second and a half on. Not `follow`: "fast bump=1", no shape asked
      if (!follow) fit_say("fast bump=1");
      knocked(nullptr), rounds(s(1.5f), edge, wand);
      out = off_at(1.5f, middle);
    }
    if (which == 72) { // IN USE ALONE: no shape asked ("fast bump=1"); the thing turned on the spot with the wand away (a latch), and at once a wand on a stand 40 mm over the glass's middle, in use, steady, under the bar, and not there before the turn. The fast zeros taken under it in three seconds
      const float here[3] = {0, 0, 50};
      fit_say("fast bump=1");
      turned(0, nullptr), out = rounds(s(3), here, wand).fast_zeros;
    }
    if (which == 73) { // NEVER STILL: in a hand that jolts it by 0.3 g three times a second, the probe in its holder, for a hundred and ten seconds: the zeros by itself it has had there (the first is due 20 s after its start and the next a minute on, each ten seconds late: 26 s and 97 s from here)
      const int before = fit_now().dock_zeros;
      for (int k = 0; k < 11000; k++) tilt_now.down[0] = k % 30 < 4 ? 0.3f : 0, rounds(1);
      out = fit_now().dock_zeros - before;
    }
    if (which == 75) { // BESIDE THE PICTURE: the map says the glass's middle lies 300 pixels off the picture's edge, and a wand stands 50 mm over it, 60 above the sensors, for two minutes: 0, nothing shows any more (taken for no probe, as anything beside the thing is at any height); 254, a magnet is still read
      const float stand[3] = {0, 0, 60};
      fit_say("map=0 0.8 367 0.8 0 79.5");
      out = rounds(s(120), stand, wand).present ? 254 : 0;
    }
    if (which == 92) { // ...and the same stand over the picture as it is, with "park over=0": 0, taken for no probe as it always was; 254, still read
      const float stand[3] = {0, 0, 60};
      fit_say("park over=0");
      out = rounds(s(120), stand, wand).present ? 254 : 0;
    }
    if (which == 76) { // FROM THE SENSORS: the glass 26 mm over them ("plane=26 0 0"), a wand on a stand 60 mm above the sensors, 34 over that glass, for a minute and a half: 254, it is still read (not parked: over 50 from the sensors); 0, it was taken for no probe
      const float stand[3] = {0, 0, 60};
      fit_say("plane=26 0 0");
      out = rounds(s(90), stand, wand).present ? 254 : 0;
    }
    if (which == 77) slid(nullptr), rounds(s(1)), out = off_at(1.5f, middle); // the slide of case 20 on a chip whose rate of turn stands at 25 degrees a second (above: from the start)
    if (which >= 78 && which <= 80) { // "FAST ZERO=0" GIVES BACK. 78: "moved" said with nothing another but the wand, which has come to hang 100 mm over the glass: a fast zero of the wand, a wrong one. Down at the middle then. 79: the same, and "fast zero=0" said as it comes down (254 if any sensor's fast zero is then not exactly nothing). 80: the slide of case 20 and its fast zero, a right one; a zero of them all asked for; then "fast zero=0", and the wand over the middle (those zeros were taken with the fast zero off the readings: it stays)
      if (which == 80) slid(nullptr), rounds(s(1)), fit_say("zero away"), rounds(s(2)), fit_say("fast zero=0"), rounds(s(1));
      else {
        rounds(s(2)), fit_say("moved"), rounds(s(1.5f), far_up, wand);
        if (which == 79) fit_say("fast zero=0");
        glide(far_up, middle, 30);
      }
      out = off_at(1.5f, middle);
      if (which == 79 && !none_fast()) out = 254;
    }
    if (which == 82) fit_say("moved dps=0"), bench(1), turned(0.05f, nullptr), rounds(s(1)), out = off_at(1.5f, middle); // case 22 with the rate of turn setting no latch
    if (which == 83 || which == 89) fit_say(which == 83 ? "moved hand g=0" : "moved hand dps=0"), picked_up(), rounds(s(1)), out = off_at(1.5f, middle); // case 54 with no bar of a hand's own for the force (83), for the rate of turn (89)
    if (which == 91) { // NEVER STILL, the probe away and nothing showing: jolted by 0.3 g three times a second from here on. The zeros by itself it has had 34 s on (ten of these) and 42 s on (one of these): the first is due half a minute after its start, and comes ten seconds late
      const int before = fit_now().away_zeros;
      int early = 0;
      for (int k = 0; k < 4200; k++) {
        tilt_now.down[0] = k % 30 < 4 ? 0.3f : 0, rounds(1);
        if (k == 3400) early = fit_now().away_zeros - before;
      }
      out = 10 * early + fit_now().away_zeros - before;
    }
    if (which == 84 || which == 85) { // the slide of case 20, and one sensor steps by 0.08 mT by itself with the jolt (S15 does on the panel, by 0.03 to 0.05: two recordings of 2026-12-28. At 0.05 it is a bump in seven of twelve runs of the noise, at 0.08 in all). 85: "fast odd=1"
      if (which == 85) fit_say("fast odd=1");
      slid(nullptr), around[14].x += 0.08f, rounds(s(1)), out = off_at(1.5f, middle);
    }
    if (which == 34) { // a wand hanging at the edge of reach through four knocks, then over the middle
      rounds(s(1), edge, wand);
      for (int k = 0; k < 4; k++) knocked(edge), rounds(s(5), edge, wand);
      out = off_at(1.5f, middle);
    }
  }
  if ((kept || holder) && system((std::string("rm -rf ") + folder).c_str())) {}
  return out;
}
static int zero_run(int which, bool follow) {
  fflush(stdout);
  const pid_t child = fork();
  if (!child) {
    if (!freopen("/dev/null", "w", stderr)) {} // (the locator's and the start's own words)
    _exit(zero_case(which, follow));
  }
  int status = 0;
  return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : 255;
}
static std::string zero_says(int tenths) { return tenths >= 250 ? std::string("NO POINTER") : std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " mm off"; }
static void zero_checks() {
  const auto run = zero_run;
  const auto says = zero_says;
  static const struct {
    const char *what;
    int most, worse; // tenths of a mm it may be off with the following (the mean of the last half second); and what it is off by AT THE LEAST without
  } cases[] = {{"the thing turned in the earth's field (every sensor alike by 0.05 mT) under a wand held 20 mm over the glass's middle, 5 s on", 15, 250},
               {"...tilted (0.02 mT), 2 s on", 15, 40},
               {"turned over (0.08 mT) with the wand away, the wand over the middle a second later, 2 s on", 15, 250},
               {"a start with the wand over the glass, the thing held another way (0.05 mT) than when the zero was kept, 2 s on", 25, 80},
               {"turned (0.05 mT) while the wand hangs at the edge of reach, then the wand over the middle, 3 s on", 15, 250},
               {"turned over (0.08 mT) with the probe in its holder (his, as taught 2026-12-28), then taken up, 3 s on", 15, 250}};
  char line[500];
  for (int k = 0; k < 6; k++) {
    const int with = run(k, true), without = run(k, false);
    snprintf(line, sizeof line, "%s: %s (the earth's field not followed, as until 2026-12-28: %s)", cases[k].what, says(with).c_str(), says(without).c_str());
    check(with <= cases[k].most && without >= cases[k].worse, line);
  }
  const int hand = run(6, true), hand_was = run(6, false), laid = run(7, true), asked = run(8, true), about = run(9, true), about_was = run(9, false), strayed = run(10, true), none_kept = run(11, true), wrong_kept = run(12, false), wrong_away = run(12, true), nudged = run(13, true), nudged_was = run(13, false);
  snprintf(line, sizeof line, "a wand held in a hand 20 mm over the glass's middle for a minute, swaying by a millimetre and a half, keeps its pointer and its zero: moved, it is %s (still taken for 4 mm, as until 2026-12-28: %s)", says(hand).c_str(), says(hand_was).c_str());
  check(hand <= 20 && hand_was >= 250, line);
  check(laid == 0, "...and one laid down there, which does not sway, is taken for no probe after half a minute as before: a new zero, and nothing shows");
  snprintf(line, sizeof line, "a zero asked for with the probe in its holder, and the probe then taken up: %s half way out (until 2026-12-28 the zero had the holder's field and nothing knew: 105 mm off, then no pointer)", says(asked).c_str());
  check(asked <= 20, line);
  snprintf(line, sizeof line, "a start with the holder taught, no zero kept and the probe away (taken for the probe in its holder), the holder's field then taken out of zeros that never had it: a zero asked for with the probe away puts it right, %s (so it was before; with a zero by itself in that state kept as known, it was held against that and stayed wrong)", says(none_kept).c_str());
  check(none_kept <= 15, line);
  snprintf(line, sizeof line, "...and with a zero kept that is itself wrong by the holder's field: after \"zero\", held against it, %s; after \"zero away\" %s, and a minute of use on a \"zero\" is right too (the kept zero is put right)", says(wrong_kept).c_str(), says(wrong_away).c_str());
  check(wrong_kept >= 40 && wrong_away <= 15, line);
  snprintf(line, sizeof line, "the probe shifted in its holder after its first zero there (a twentieth of the field, 0.037 mT at the nearest sensor), two more zeros by itself, then taken up and used beside the holder: %s (the shift not looked for, as until 2026-12-28: %s)", says(nudged).c_str(), says(nudged_was).c_str());
  check(nudged <= 10 && nudged_was >= 15, line);
  snprintf(line, sizeof line, "the thing rocked in the hand for a minute with the wand going about the glass: the pointer is %s on average (not followed: %s), the earth's term never more than %.4f mT from where it belongs, and nothing shows when the wand goes", says(about).c_str(), says(about_was).c_str(), strayed / 10000.0f);
  check(about < 250 && about_was < 250 && about <= about_was + 3 && strayed <= 120, line);
}

// ---- moved: a fresh zero of each sensor within a second of the thing coming to rest (fit.cpp: "moved"; Kevin,
// 2026-12-29: "the probe tracking is fine until I move the board and then it's way off") ----
// zero_case's numbers from 20 on. The first four were run against the fit as it was that night before any of this was
// written (6.9 and 6.6 mm off; 4.5 and 3.5; 5.6 and 4.2; 4.4 and 4.3), and say each time what "fast zero=0" makes of them.
static void moved_checks() {
  const auto run = zero_run;
  const auto says = zero_says;
  char line[1100];
  static const struct {
    const char *what;
    int first, most, worse; // zero_case's number for 1 s (3 s is the next); tenths of a mm it may be off; and what it is off by at the least with no fast zero
  } after[] = {{"slid across the bench with the wand away (no turn, the force another for a fifth of a second; the bench's field a slope of 0.03 mT across the rows and 0.02 alike)", 20, 15, 40},
               {"turned (0.05 mT alike) onto a bench whose field is another too (that slope)", 22, 15, 25},
               {"carried for two seconds with the probe in its holder (his, as taught; shifting in it by a twentieth of its field as it goes), set down on that bench", 24, 25, 30},
               {"a relay's coil held in behind the panel and said (\"moved\"): 0.1 mT at the two sensors by it, no tilt event", 26, 20, 30}};
  for (const auto &c : after) {
    const int one = run(c.first, true), three = run(c.first + 1, true), one_was = run(c.first, false), three_was = run(c.first + 1, false);
    snprintf(line, sizeof line, "%s: the wand over the glass 1 s after, %s; 3 s after, %s (\"fast zero=0\", as until 2026-12-29: %s; %s)", c.what, says(one).c_str(), says(three).c_str(), says(one_was).c_str(), says(three_was).c_str());
    check(one <= c.most && three <= c.most && one_was >= c.worse && three_was >= c.worse, line);
  }
  const int weak = run(65, true), strong = run(66, true);
  snprintf(line, sizeof line, "...and that carry with the holder taught at 0.8 and at 1.5 times his field (a millimetre of seat is a tenth of it): %s; %s. (The sensors the holder hardly reaches are those under 0.05 mT taught. At 0.03, as first written, his own holder had two of them in its row, the nearer at 0.0275, and taught a tenth stronger no zero was taken there at all: 4.0 mm off)",
           says(weak).c_str(), says(strong).c_str());
  check(weak <= 25 && strong <= 25, line);
  const int gone = run(28, true), gone_healed = run(28, false), down = run(29, true), down_healed = run(29, false);
  snprintf(line, sizeof line, "slid with the wand held 100 mm over the glass, which no shape tells from the bench: its field goes into that zero and stays there until the older rules take it out: taken away and back over the middle 2 s later, %s; straight down to the middle, 3 s on, %s (\"fast heal=1\", the doubt, as it came until 2026-12-30: %s; %s)",
           says(gone).c_str(), says(down).c_str(), says(gone_healed).c_str(), says(down_healed).c_str());
  check(gone < 250 && down < 250 && gone_healed <= 15 && down_healed + 5 <= down, line);
  const int first = run(68, true), first_healed = run(68, false);
  snprintf(line, sizeof line, "THE FIRST USE AFTER A MOVE: slid with the wand away and the zero taken; two seconds on the wand comes, pausing a second 100 mm over the glass on its way down: over the middle then, %s (\"fast heal=1\": %s. The doubt took the wand at its pause, with no move at all, and 2.9 s of use then ended the doubt with that zero in place: which is why the doubt is off as it comes)",
           says(first).c_str(), says(first_healed).c_str());
  check(first <= 15 && first_healed >= first + 10, line);
  const int tapped = run(67, true), tapped_was = run(67, false);
  snprintf(line, sizeof line, "TAPPED: the thing lying still and nothing moved, the wand in use twelve times for 3 s with a tap in each (one look of the tilt chip 0.06 or 0.25 g off, as the panel's recording of 2026-12-28 has them, and 5 degrees a second with it) and resting 100 mm over the glass between: no fast zero is taken, and in use it is %s on average, to the tenth what \"fast zero=0\" has (%s). (Until 2026-12-30 each tap was a latch and each rest a zero of the wand itself: 2.4 mm, and no pointer for a tenth of a second at each return)",
           says(tapped).c_str(), says(tapped_was).c_str());
  check(tapped == tapped_was && tapped <= 12, line);
  const int h10 = run(30, false), h20 = run(31, false), h40 = run(32, false), p10 = run(30, true), p20 = run(31, true), p40 = run(32, true), lying = run(33, true), hung = run(34, true);
  const int w10 = run(50, false), w20 = run(51, false), w40 = run(52, false), knock = run(53, true);
  snprintf(line, sizeof line, "a wand hovering in a hand (a tremor of 0.3 mm rms) for a minute while the bench is knocked every ten seconds is not zeroed away and its pointer does not walk (\"park=0\"): 10 mm over the glass's middle its worst second is %s, 20 mm %s, 40 mm %s. (With the park rule as it comes, which takes so still a hover for an image after half a minute: %s, %s, %s)",
           says(h10).c_str(), says(h20).c_str(), says(h40).c_str(), says(p10).c_str(), says(p20).c_str(), says(p40).c_str());
  check(h10 < 250 && h20 < 250 && h40 < 250 && h10 == w10 && h20 == w20 && h40 == w40, "...no fast zero is taken in that minute, and every one of those is to the tenth what it is with \"fast zero=0\"");
  check(h10 <= 15 && h20 <= 20 && h40 <= 50, line);
  snprintf(line, sizeof line, "the bench knocked with the wand held 100 mm over the glass: its field was there before the knock, and none of it is taken; down over the middle, %s", says(knock).c_str());
  check(knock <= 20, line);
  snprintf(line, sizeof line, "a wand lying on the glass through four knocks keeps its pointer (%s at the worst); one hanging at the edge of reach through four is not taken into a zero: over the middle then, %s", says(lying).c_str(), says(hung).c_str());
  check(lying <= 15 && hung <= 15, line);
  const int came = run(71, true), came_unshaped = run(71, false), stand_used = run(72, true);
  snprintf(line, sizeof line, "THE SHAPE ALONE: a knock, and then the wand comes to hang at the edge of reach, where no fit holds it: another than before the knock, steady, under the bar, and a bump, so not taken: over the middle then, %s (\"fast bump=1\", no shape asked: %s). IN USE ALONE: no shape asked, the thing turned on the spot, and at once a wand on a stand 40 mm over the glass, in use, steady and under the bar: %d fast zeros under it in three seconds",
           says(came).c_str(), says(came_unshaped).c_str(), stand_used);
  check(came <= 15 && came_unshaped >= 40 && stand_used == 0, line);
  const int used = run(35, true), used_then = run(35, false), used_turned = run(86, true), soon = run(36, true), soon_then = run(36, false);
  snprintf(line, sizeof line, "slid with the wand in use half way out, by the force alone: it is taken for a tap, which no look of the tilt chip tells it from, and nothing is latched (the tap's rule, 2026-12-30): 3 s on it is %s, and when the wand has gone for a second and a half the zero is as it was, over the middle then %s (0.6 mm before that rule: what the rule costs). The same slide with a turn in it, 30 degrees a second, is a move, and the zero is fresh when the wand has gone: %s. The wand there a third of a second after a slide, before the zero: %s while it stays, %s once it has been away",
           says(used_then).c_str(), says(used).c_str(), says(used_turned).c_str(), says(soon_then).c_str(), says(soon).c_str());
  check(used >= 40 && used_turned <= 20 && soon <= 20, line);
  // "moved in use=": what of the tilt chip is a move while a fit holds the wand in use. A line a setting, with the trade in each.
  const int taps_any = run(93, true), taps_any_zeros = run(93, false), taps_back = run(94, true), turned_back = run(98, true), turned_use = run(95, true), turned_use_off = run(95, false), turned_use_none = run(96, true), turned_none = run(97, true);
  snprintf(line, sizeof line, "\"moved in use=2\", any jolt is a move with the wand in use, the force too (as it was until the tap's rule): the twelve taps with rests 100 mm over the glass, %s on average in use and %d fast zeros, the wand's own field at its rest (at 1, as it comes: %s and none)",
           says(taps_any).c_str(), taps_any_zeros, says(tapped).c_str());
  check(taps_any_zeros >= 1 && taps_any >= tapped + 10, line);
  snprintf(line, sizeof line, "\"moved in use=1\", as it comes, a turn is a move with the wand in use and the force alone is a tap. Said after 2, the twelve taps: %s and no fast zero. Said after 0, the slide under the wand with a turn of 30 degrees a second in it is followed: %s when the wand has gone. What it costs: held in a hand and turned by five degrees in half a second in each of twelve uses, the wand resting 100 mm over the glass between, it is %s on average in use, the wand taken into a zero at its rest (\"fast zero=0\": %s)",
           says(taps_back).c_str(), says(turned_back).c_str(), says(turned_use).c_str(), says(turned_use_off).c_str());
  check(taps_back == tapped && turned_back <= 20 && turned_use < 250, line);
  snprintf(line, sizeof line, "\"moved in use=0\", nothing of the tilt chip is a move with the wand in use, a turn neither (the earth's windows open as ever and set no latch): those twelve uses with a turn in each, %s on average in use, which is \"fast zero=0\"'s %s (at 1: %s). What it costs: that slide with a turn under the wand is no move, and %s when the wand has gone, the earth's rule having taken what all read alike of it and no more (at 1: %s)",
           says(turned_use_none).c_str(), says(turned_use_off).c_str(), says(turned_use).c_str(), says(turned_none).c_str(), says(used_turned).c_str());
  check(turned_use_none <= turned_use_off + 3 && turned_use >= turned_use_none + 5 && turned_none >= 25, line);
  const int no_fast = run(37, true), no_force = run(38, true), no_chip = run(39, true), no_away = run(40, true), let_go = run(41, true), quiet = run(42, true), said_used = run(43, true), said_used_then = run(43, false);
  snprintf(line, sizeof line, "each lever off is the fit as it was, that slide and the wand a second after: \"fast zero=0\" %s, \"moved g=0\" %s, \"fast away=0\" %s; and so is no tilt chip answering: %s", says(no_fast).c_str(), says(no_force).c_str(), says(no_away).c_str(), says(no_chip).c_str());
  check(no_fast >= 40 && no_force >= 40 && no_away >= 40 && no_chip >= 40, line);
  const int no_steady = run(81, true), no_rate = run(82, true), no_hand = run(83, true), no_hand_rate = run(89, true), odd = run(84, true), odd_out = run(85, true), offset = run(77, true);
  snprintf(line, sizeof line, "...and the other levers: \"fast steady=0.0001\" (no half second is that steady), that slide: %s; \"moved dps=0\", turned onto that bench: %s; \"moved hand g=0\", carried and held: %s; \"moved hand dps=0\": %s. One sensor stepping 0.08 mT by itself with the slide (S15 does on the panel, by 0.03 to 0.05) is a bump, and nothing is taken: %s; \"fast odd=1\" leaves it out of the shape: %s",
           says(no_steady).c_str(), says(no_rate).c_str(), says(no_hand).c_str(), says(no_hand_rate).c_str(), says(odd).c_str(), says(odd_out).c_str());
  check(no_steady >= 40 && no_rate >= 25 && no_hand >= 25 && no_hand_rate >= 25 && odd >= 40 && odd_out <= 15, line);
  snprintf(line, sizeof line, "a tilt chip whose rate of turn stands at 25 degrees a second with the thing at rest (an MPU's own offset: 20 by its sheet): that slide, the wand a second after, %s (the rate is counted from what the chip reads at rest, as the earth's rule keeps it. Counted from nothing, every round was a turn, and no zero was ever taken)", says(offset).c_str());
  check(offset <= 20, line);
  const int wrong = run(78, true), given_back = run(79, true), kept_right = run(80, true), carried_was = run(24, false);
  snprintf(line, sizeof line, "\"FAST ZERO=0\" GIVES BACK, AND IS THE FIT AS IT WAS: a wrong fast zero (\"moved\" said with nothing another but the wand, come to hang 100 mm over the glass) leaves it %s at the middle; the lever said, %s, and every sensor's fast zero exactly nothing. A right one that a zero of them all was since taken over stays, for those zeros have it off their readings: the slide, a zero asked for, the lever, and the wand is %s. Carried in its holder with the lever said it is %s a second after, as the fit of 2026-12-28 has it (5.6 mm: the earth's rule too is as it was)",
           says(wrong).c_str(), says(given_back).c_str(), says(kept_right).c_str(), says(carried_was).c_str());
  check(wrong >= 20 && given_back <= 15 && kept_right <= 15 && carried_was >= 46, line);
  snprintf(line, sizeof line, "nothing moved and nothing said, the wand about the glass for twenty seconds and away for five: no fast zero, and every sensor's own offset is exactly nothing (%d)", quiet);
  check(quiet == 0, line);
  snprintf(line, sizeof line, "the relay held in and let go three seconds later, said each time: the wand over the glass a second after, %s. Held in and said while the wand is in use: %s 3 s on, and %s after the wand has been away (a step no window measured, and no plane: it waits for the locator's own rule, as before)",
           says(let_go).c_str(), says(said_used_then).c_str(), says(said_used).c_str());
  check(let_go <= 20, line);
  const int said_beside = run(69, true), said_beside_was = run(69, false), said_edge = run(70, true), said_edge_was = run(70, false);
  snprintf(line, sizeof line, "the relay held in and said while the wand is laid down beside the panel's end, 0.2 mT at the sensor by it: beyond the bar, so no step is taken, and over the middle it is %s, as with \"fast zero=0\" (%s: the coil's field in the zeros' way). NOT KEPT OUT: the wand come to hang at the edge of reach as it is said reads 0.07 mT, under the bar, and is in the step: %s (\"fast zero=0\": %s). No shape tells it: a coil's field is a bump too",
           says(said_beside).c_str(), says(said_beside_was).c_str(), says(said_edge).c_str(), says(said_edge_was).c_str());
  check(said_beside < 250 && said_beside <= said_beside_was + 5, line);
  const int held1 = run(54, true), held3 = run(55, true), held1_was = run(54, false), held3_was = run(55, false), held_zeros = run(56, true), bench_zeros = run(56, false), other_hand = run(63, true);
  snprintf(line, sizeof line, "HELD IN A HAND, where the tilt sensor never rests (0.05 g and 5 degrees a second either way, the earth's field wobbling by 0.003 mT): taken up, carried to where the bench's field is that slope, and held: the wand over the glass 1 s after, %s; 3 s after, %s (\"fast zero=0\": %s; %s. And with the rounds counted afresh at every look of the tilt sensor beyond rest, as first written on 2026-12-29: 3.6 mm off; 3.4 mm off)",
           says(held1).c_str(), says(held3).c_str(), says(held1_was).c_str(), says(held3_was).c_str());
  check(held1 <= 20 && held3 <= 20 && held1_was >= 25 && held3_was >= 25, line);
  snprintf(line, sizeof line, "...held so for a hundred seconds with the probe in its holder, it has its zeros by itself there all the same (%d; lying on a bench with the holder's field in the zeros from the start, %d), and held with the wand in the other hand 100 mm over the glass and nothing carried anywhere, none of the wand is taken: down over the middle, %s",
           held_zeros, bench_zeros, says(other_hand).c_str());
  check(held_zeros >= 2 && other_hand <= 20, line);
  const int jolted = run(73, true), half = run(74, true), longer = run(88, true), jolted_away = run(91, true);
  snprintf(line, sizeof line, "NEVER STILL: jolted by 0.3 g three times a second for a hundred and ten seconds with the probe in its holder, it has its zeros by itself there all the same, ten seconds late (%d). HALF A MINUTE AFTER ITS START with the probe in its holder (no zero by itself yet), carried for two seconds and set down, the probe taken up a second after: lain 25 s before the carry, %s; 40 s, %s. (The move makes that zero due, and it waits for the thing to rest. Counted from when it fell due it was begun in the middle of the carry, 8.2 mm off; with no wait at all, at the first jolt, 2.3.) And jolted so with the probe away and nothing showing, the zero by itself that is due half a minute after its start has not come 34 s on and has 42 s on (%d: 1 is so)",
           jolted, says(half).c_str(), says(longer).c_str(), jolted_away);
  check(jolted >= 2 && half <= 25 && longer <= 25 && jolted_away == 1, line);
  const int s20 = run(57, true), s40 = run(58, true), s60 = run(59, true), s60_was = run(59, false), beside = run(60, true), beside_was = run(60, false), stand30 = run(61, true), stand60 = run(62, true), stand60_was = run(62, false), on_glass = run(64, true);
  snprintf(line, sizeof line, "THE PARK RULE as it comes, a wand held in a hand over the glass's middle for a minute, swaying by a millimetre and a half, then moved half way out: 20 mm up %s, 40 mm %s, 60 mm %s (\"park over=0\", as until 2026-12-30: %s. A zero was taken under it there in seven of twelve runs of the sensors' noise, NO POINTER, so that figure is said and not asked: the stands of the next two lines are what tell whether the limit is there)",
           says(s20).c_str(), says(s40).c_str(), says(s60).c_str(), says(s60_was).c_str());
  check(s20 <= 15 && s40 <= 15 && s60 <= 15, line);
  snprintf(line, sizeof line, "...and what does not sway is taken for no probe as before: a wand on a stand 30 mm over the glass's middle shows nothing after a minute and a half (%d); one lying on the glass keeps its pointer, %s; one left beside the panel's end is read as it was (%d, as with \"park over=0\": %d: no fit holds there, and the rule never had it). On a stand 60 mm up it is no longer taken (%d; \"park over=0\": %d)",
           stand30, says(on_glass).c_str(), beside, beside_was, stand60, stand60_was);
  check(stand30 == 0 && on_glass <= 15 && beside == beside_was && stand60 == 254, line);
  const int by_map = run(75, true), from_sensors = run(76, true), any_height = run(92, true);
  snprintf(line, sizeof line, "...BESIDE THE PICTURE a magnet is taken at any height, as before: with a map that puts the glass's middle 300 pixels off the picture's edge, a stand 50 mm up, 60 above the sensors, shows nothing after two minutes (%d). And the limit is counted FROM THE SENSORS: with the glass 26 mm over them, a wand on a stand 60 mm above the sensors, 34 over that glass, is not taken (%d). With \"park over=0\" the stand 50 mm up is taken over the picture too, as it always was (%d)", by_map, from_sensors, any_height);
  check(by_map == 0 && from_sensors == 254 && any_height == 0, line);
  const int b40 = run(45, true), b60 = run(46, true), b80 = run(47, true), b100 = run(48, true);
  snprintf(line, sizeof line, "the shape: his wand over the glass's middle leaves %.4f mT rms of a plane across the rows at 40 mm, %.4f at 60, %.4f at 80, %.4f at 100, in half a second of the sensors' noise: a magnet at 40 and 60 by the bar of 0.006, the bench's from 100",
           b40 / 10000.0f, b60 / 10000.0f, b80 / 10000.0f, b100 / 10000.0f);
  check(b40 > 60 && b60 > 60 && b100 < 60, line);
  { // the status line: the longest there is, in hubba.cpp's buffer (fit.h: FIT_REPORT_MOST)
    FitNow f = {};
    f.frames = f.zeroed = f.present = true, f.sensors = f.answering = 16, f.x = f.y = -123.4f, f.z = 123.4f, f.error_mm = 99.9f, f.strength = f.held = 18914, f.misfit = 1, f.fit_us = 9999, f.fit_us_most = 99999, f.rounds_per_s = 100;
    f.dock_taught = true, f.dock_share = 1, f.dock_zeros = f.away_zeros = f.fast_zeros = 9999, f.moved = true, f.earth[0] = f.earth[1] = f.earth[2] = -0.123f, f.earth_follows = true;
    const FitNow was = fit_now(); // (what is shown is put back after: the checks below read it)
    const uint64_t said_was = compass_said_at;
    compass_said_at = fit_clock_us() | 1;
    {
      std::lock_guard<std::mutex> held_lock(lock);
      shown = f;
    }
    char words[FIT_REPORT_MOST];
    const int len = fit_report(words, sizeof words);
    {
      std::lock_guard<std::mutex> held_lock(lock);
      shown = was;
    }
    compass_said_at = said_was;
    snprintf(line, sizeof line, "the status's fit line at its longest (no fit, the holder's share, four-digit counts, \"moved\", the earth's words with \"followed\" and \"compass\") is %d letters, whole in hubba.cpp's %d, its last bracket closed", len, FIT_REPORT_MOST);
    check(len > 0 && len < FIT_REPORT_MOST && (int)strlen(words) == len && strstr(words, ", 9999 fast, moved)") && !strcmp(words + len - 23, " mT, followed, compass)"), line);
  }
}

// ---- what the calibrations found of the tilt chip, handed over as levers (tilt.h's Now; fit.cpp's fit_say), and the
// compass's word on the earth's field (fit.cpp: "compass fit=1"; Kevin, 2026-12-28: "optionally use the compass in
// the magnetometer fit") ----
// The chip here is the one made of software, read by tilt.h itself as Hubba's thread reads it: every fourth round, its
// compass every eighth. A process a case, as the zeros' cases above.
static int chip_levers_case() { // -> a bit a thing that is right
  static FakeChip chip;
  chip.nine = true;
  chip.reads[0] = 1638, chip.reads[1] = -3277, chip.reads[2] = 14746; // the force: 0.1 -0.2 0.9 g, to a count
  chip.turns[0] = 1310, chip.turns[1] = -2620, chip.turns[2] = 655;   // 10 -20 5 degrees a second
  chip.fields[0] = 100, chip.fields[1] = -200, chip.fields[2] = 300;  // the compass: -35.625 17.8125 -53.4375 uT in the MPU's axes (tilt_checks)
  tilt::Tilt tilt(chip, tilt_now);
  const auto look = [&] {
    for (int k = 0; k < 16; k++) tilt.look();
    return fit_tilt();
  };
  const auto is = [](const float *a, const float *b, float sign = 1) { return fabsf(a[0] - sign * b[0]) < 2e-3f && fabsf(a[1] - sign * b[1]) < 2e-3f && fabsf(a[2] - sign * b[2]) < 2e-3f; };
  const float g[3] = {1638 / 16384.0f, -3277 / 16384.0f, 14746 / 16384.0f}, w[3] = {10, -20, 5}, b[3] = {-35.625f, 17.8125f, -53.4375f};
  float d[3], e[3];
  int ok = 0;
  TiltNow t = look(); // as it comes: what the chip reads, in the picture's axes as before; and the same in its own, raw
  tilt::to_picture(g, 4, d), tilt::to_picture(b, 4, e);
  ok |= (t.turn == 4 && is(t.down, d) && is(t.field, e, -1) && is(t.chip_force, g) && is(t.chip_field, b)) << 0;
  fit_say("tilt zero=0.1 -0.2 -0.1"), t = look(); // the force's zero error comes off the force
  const float g2[3] = {g[0] - 0.1f, g[1] + 0.2f, g[2] + 0.1f};
  tilt::to_picture(g2, 4, d);
  ok |= (is(t.down, d) && is(t.chip_force, g)) << 1;
  fit_say("tilt lean=0 -1 0 1 0 0 0 0 1"), t = look(); // the lean (here a quarter turn about z: x is -y, y is x) turns the force, the rate of turn and the field alike
  const float g3[3] = {-g2[1], g2[0], g2[2]}, w3[3] = {-w[1], w[0], w[2]}, b3[3] = {-b[1], b[0], b[2]};
  tilt::to_picture(g3, 4, d), tilt::to_picture(w3, 4, e);
  bool leans = is(t.down, d) && is(t.spin, e, -1);
  tilt::to_picture(b3, 4, e);
  ok |= (leans && is(t.field, e, -1)) << 2;
  fit_say("compass own=4.375 -2.1875 6.5625"), fit_say("compass ball=2 0 0 0 1 0 0 0 0.5"), t = look(); // the compass: less its own field, through its matrix, then the lean
  const float b4[3] = {-20, 2 * (b[0] - 4.375f), 0.5f * (b[2] - 6.5625f)}; // (the matrix makes -80 20 -30 of it; the lean -20 -80 -30)
  tilt::to_picture(b4, 4, e);
  ok |= (is(t.field, e, -1) && is(t.chip_field, b) && is(t.chip_force, g)) << 3;
  fit_say("tilt=6"), t = look(); // the picture turned half round: `turn` says so, what is in the picture's axes turns, what is in the chip's does not
  tilt::to_picture(g3, 6, d), tilt::to_picture(b4, 6, e);
  ok |= (t.turn == 6 && is(t.down, d) && is(t.field, e, -1) && is(t.chip_field, b) && is(t.chip_force, g) && fabsf(tilt_now.chip_earth[0] + 20) < 2e-3f && fabsf(tilt_now.chip_earth[1] + 80) < 2e-3f && fabsf(tilt_now.chip_earth[2] + 30) < 2e-3f) << 4;
  return ok;
}
// What the compass reads is the case's earth's field through a map the check knows: the fit's x is the chip's -y, its
// y the chip's -x, its z the chip's, and 4 to 7 % more of each (as Kevin's came out, 2026-12-28), plus the chip's own
// field there (his). So "compass map=" and "compass own=" are exact, to the compass's own steps of 0.18 uT.
static Vec3 earth_began;       // the earth's field in the fit's frame as a case begins, mT: earth_is is what it has changed by since
static float by_the_compass[3]; // a magnet's field at the compass and nowhere else to speak of, uT, the chip's axes
static FitNow compass_rounds(tilt::Tilt &tilt, FakeChip &chip, int count, const float *at = nullptr, const float *moment = nullptr) {
  FitNow f = fit_now();
  for (int k = 0; k < count; k++) {
    const Vec3 e = {earth_began.x + earth_is.x, earth_began.y + earth_is.y, earth_began.z + earth_is.z};
    const float b[3] = {-e.y / 0.00104f + 3.8f + by_the_compass[0], -e.x / 0.00105f + 39.3f + by_the_compass[1], e.z / 0.00107f + 25.0f + by_the_compass[2]};
    const float own[3] = {b[1], b[0], -b[2]}; // (the AK8963's own axes: tilt.h's field() has them the other way about)
    for (int n = 0; n < 3; n++) chip.fields[n] = (int16_t)lroundf(own[n] / (1.1875f * 0.15f));
    tilt.look(); // (as run_tmag: the chip is looked at before the round goes into the fit)
    f = rounds(1, at, moment);
  }
  return f;
}
// What comes back: cases 0, 1, 4, how far off the pointer is over the second half of the wand's first second over
// the glass's middle, on average, tenths of a mm (255: a round of it had no pointer); the same cases and ten more (10,
// 11), how many rounds of that second pass before the pointer is within 5 mm of the wand (100: none); cases 2, 3, 5, 6,
// how far the earth's term is from what it should be, at its worst, tenths of a microtesla; case 7, the status's words.
static int compass_case(int which, bool with) {
  const float S = 18914, wand[3] = {S * 0.33f, S * 0.33f, S * 0.884f}, middle[3] = {0, 0, 30}, edge[3] = {0, 110, 45}, d[3] = {0.42f, -0.30f, 0.857f}; // (d: the way zero_case's turns change the earth's field)
  static FakeChip chip;
  chip.nine = true;
  tilt::Tilt tilt(chip, tilt_now);
  noise_mt = 0.017f;
  for (int n = 0; n < tmag::N; n++)
    for (int a = 0; a < 3; a++) offset_of[n][a] = 0.05f * (float)((n * 7 + a * 3) % 11 - 5) / 5;
  setenv("HUBBA_DOCK", "", 1);
  // The earth's field is 0.048 mT in the fit's frame (45 to 46 uT of the compass's) before a turn of `by` and after it.
  const float by = 0.05f, across = sqrtf(0.048f * 0.048f - by * by / 4);
  earth_began = {-0.581f * across - by / 2 * d[0], -0.814f * across - by / 2 * d[1], -by / 2 * d[2]};
  const auto s = [](float seconds) { return (int)lroundf(seconds * 100); };
  const auto go = [&](int count, const float *at = nullptr) { return compass_rounds(tilt, chip, count, at, wand); };
  const auto turned = [&](const float *at) { // the thing turned, in a third of a second, as zero_case's: the earth's field in the sensors (and in the compass) 0.05 mT another, the chip turning at 60 degrees a second meanwhile
    earth_is = {d[0] * by, d[1] * by, d[2] * by}, chip.turns[0] = 60 * 131;
    go(30, at), chip.turns[0] = 0;
  };
  const bool until = which >= 10; // (the rounds before the first pointer, not how far off it is)
  if (until) which -= 10;
  const auto first_fits = [&] { // the wand over the glass's middle from this round on, for a second
    float sum = 0;
    int before = 100, lost = 0;
    for (int k = 0; k < 100; k++) {
      const FitNow f = go(1, middle);
      const float off = f.tracking ? sqrtf((f.x - middle[0]) * (f.x - middle[0]) + (f.y - middle[1]) * (f.y - middle[1]) + (f.z - middle[2]) * (f.z - middle[2])) : 999;
      if (off < 5 && before == 100) before = k;
      if (k >= 50) sum += fminf(25, off), lost += !f.tracking;
    }
    return until ? before : lost ? 255 : (int)fminf(249, lroundf(10 * sum / 50));
  };
  const auto astray = [](const FitNow &f) { return sqrtf((f.earth[0] - earth_is.x) * (f.earth[0] - earth_is.x) + (f.earth[1] - earth_is.y) * (f.earth[1] - earth_is.y) + (f.earth[2] - earth_is.z) * (f.earth[2] - earth_is.z)); };
  replay_us = 1;
  tmag_begin();
  go(s(1.5f));
  for (const char *lever : {"present=0.03", "smooth=0.12", "strength=18914", "compass own=3.8 39.3 25.0", "compass map=0 -0.00105 0 -0.00104 0 0 0 0 0.00107", "compass size=45.7 1.5"}) fit_say(lever);
  if (with) fit_say("compass fit=1");
  go(s(1));
  int out = 255;
  if (which == 0) go(s(1)), turned(nullptr), out = first_fits(); // turned with no wand, and the wand there at once
  if (which == 1) { // turned while the wand hangs at the edge of reach (a magnet no fit explains: the rule waits a second and then goes a tenth as fast), 3 uT of it at the compass; then the wand over the middle at once
    by_the_compass[0] = 2, by_the_compass[1] = -1, by_the_compass[2] = 2;
    go(s(3), edge), turned(edge), by_the_compass[0] = by_the_compass[1] = by_the_compass[2] = 0, out = first_fits();
  }
  if (which == 2) { // a magnet on its way to the chip with the thing still: the compass goes 5 uT another in a second, on its ball throughout, and nothing turns; then back, and there again all at once
    float most = 0;
    for (int k = 0; k < 400; k++) {
      const float share = k < 200 ? fminf(1, k / 100.0f) : k < 300 ? 0 : 1;
      by_the_compass[0] = 4 * share, by_the_compass[1] = 3 * share, by_the_compass[2] = -2 * share;
      most = fmaxf(most, astray(go(1)));
    }
    out = (int)fminf(249, lroundf(most * 10000));
  }
  if (which == 7) { // what the status line says of it, just after a turn: 1, the earth's words are there; 2, and say "compass"
    char words[400];
    go(s(1)), turned(nullptr), fit_report(words, sizeof words);
    out = (strstr(words, " (earth ") ? 1 : 0) | (strstr(words, " mT, followed, compass)") ? 2 : 0);
  }
  if (which == 3) { // the compass off its ball (the probe in its holder beside it: 60 uT there): the thing turned, and as it goes on turning the probe shifts in its holder (15 uT more at the compass): how far out the earth's term is from then on
    by_the_compass[0] = 60, go(s(1)), turned(nullptr), chip.turns[0] = 60 * 131, go(20), by_the_compass[0] = 75;
    float most = 0;
    for (int k = 0; k < 30; k++) most = fmaxf(most, astray(go(1)));
    out = (int)fminf(249, lroundf(most * 10000));
  }
  if (which == 4) fit_say("tilt=6"), go(s(1)), turned(nullptr), out = first_fits();     // the picture turned half round a second before: case 0 again
  if (which == 5 || which == 6) { // turned steadily, 100 degrees a second for a second (5) or 300 for a third of one (6), no wand: how far the earth's term is behind, at its worst from a tenth of a second in
    const float rate = which == 5 ? 100 : 300, size = sqrtf(earth_began.x * earth_began.x + earth_began.y * earth_began.y + earth_began.z * earth_began.z);
    const Vec3 u = {earth_began.x / size, earth_began.y / size, earth_began.z / size}, k1 = {u.y, -u.x, 0}; // (k1: across it, level)
    const float n1 = sqrtf(k1.x * k1.x + k1.y * k1.y);
    const Vec3 v = {k1.x / n1, k1.y / n1, 0}; // the field turns from u towards v
    float most = 0;
    chip.turns[0] = (int16_t)(rate * 131 > 32000 ? 32000 : rate * 131);
    const int turning_rounds = (int)lroundf(100 * 100 / rate);
    for (int k = 1; k <= turning_rounds; k++) {
      const float angle = rate * 0.01f * k * 3.14159265f / 180;
      earth_is = {size * (cosf(angle) * u.x + sinf(angle) * v.x) - earth_began.x, size * (cosf(angle) * u.y + sinf(angle) * v.y) - earth_began.y, size * (cosf(angle) * u.z + sinf(angle) * v.z) - earth_began.z};
      const float off = astray(go(1));
      if (k > 10) most = fmaxf(most, off);
    }
    out = (int)fminf(249, lroundf(most * 10000));
  }
  return out;
}
static void compass_checks() {
  const auto run = [](int which, int with) { // (with < 0: the levers' case)
    fflush(stdout);
    const pid_t child = fork();
    if (!child) {
      if (!freopen("/dev/null", "w", stderr)) {}
      _exit(with < 0 ? chip_levers_case() : compass_case(which, with));
    }
    int status = 0;
    return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : 255;
  };
  char line[600];
  const int levers = run(0, -1);
  snprintf(line, sizeof line, "what the calibrations found of the tilt chip, as levers in the chip's own axes: \"tilt zero=\" comes off the force, \"tilt lean=\" turns the force, the rate of turn and the field alike, \"compass own=\" and \"compass ball=\" make the field; "
           "the chip's own readings and the picture's turn are told as they are whatever the levers, and \"tilt=6\" turns the picture's and not the chip's (right: %d of 5)", __builtin_popcount(levers));
  check(levers == 31, line);
  const auto mm = [](int tenths) { return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10); };
  const int at_once = run(0, 1), at_once_was = run(0, 0), edge = run(1, 1), edge_was = run(1, 0), still = run(2, 1), still_was = run(2, 0), off_ball = run(3, 1), off_ball_was = run(3, 0), half_round = run(4, 1), half_round_was = run(4, 0),
            steady = run(5, 1), steady_was = run(5, 0), fast = run(6, 1), fast_was = run(6, 0), words = run(7, 1), words_was = run(7, 0), at_once_after = run(10, 1), at_once_after_was = run(10, 0), edge_after = run(11, 1), edge_after_was = run(11, 0);
  const auto says = [&](int tenths) { return tenths >= 250 ? std::string("NO POINTER") : mm(tenths) + " mm off"; };
  const auto after = [](int rounds) { return rounds >= 100 ? std::string("not within 5 mm of the wand in its first second") : "within 5 mm of the wand after " + std::to_string(rounds) + " rounds"; };
  snprintf(line, sizeof line, "the compass's word (\"compass fit=1\"): the thing turned in the earth's field (0.05 mT) with no wand, and the wand over the glass's middle at once: the pointer is %s, and %s over the second half of its first second (without it, the rule alone as it comes: %s, %s)",
           after(at_once_after).c_str(), says(at_once).c_str(), after(at_once_after_was).c_str(), says(at_once_was).c_str());
  check(at_once <= at_once_was + 2 && at_once_after <= at_once_after_was + 2 && at_once <= 15, line);
  snprintf(line, sizeof line, "...turned while the wand hangs at the edge of reach (a magnet no fit explains, 3 uT of it at the compass), then the wand over the middle at once: %s, %s (without: %s, %s)",
           after(edge_after).c_str(), says(edge).c_str(), after(edge_after_was).c_str(), says(edge_was).c_str());
  // (with it: right, and soon. Without it, how wrong depends on the sensors' noise as this machine's library deals it: no
  // pointer at all on the Mac, 4.5 mm off after 65 rounds on the board, 2026-12-28. So: at least twice as far off, or
  // twenty rounds later, and that is what is asked.)
  check(edge <= 15 && edge_after < 50 && (edge_was >= 2 * edge || edge_after_was >= edge_after + 20), line);
  snprintf(line, sizeof line, "a magnet on its way to the chip with the thing still (the compass 5 uT another in a second, and again all at once, nothing turning): none of it is taken for the earth's (the earth's term at most %s uT out, as without: %s)", mm(still).c_str(), mm(still_was).c_str());
  check(still == still_was, line);
  check(words == 3 && words_was == 1, "the status's earth words say \"followed, compass\" just after the compass's word moved them, and \"followed\" alone without it");
  snprintf(line, sizeof line, "the compass off its ball (60 uT of the probe in its holder beside it) says nothing: the thing turned, and the probe shifting in its holder as it turns on (15 uT more at the compass), the earth's term is at most %s uT out, as without (%s)", mm(off_ball).c_str(), mm(off_ball_was).c_str());
  check(off_ball == off_ball_was && off_ball <= 60, line);
  snprintf(line, sizeof line, "the picture turned half round a second before (\"tilt=6\"): %s, for %s with it the first way: the compass's word is in the chip's axes (without it %s for %s: the rule's own windows, which the rate of turn opens in the picture's axes)",
           says(half_round).c_str(), says(at_once).c_str(), says(half_round_was).c_str(), says(at_once_was).c_str());
  check(abs(half_round - at_once) <= 2 && half_round <= 15, line);
  snprintf(line, sizeof line, "the seven rounds between two of the compass's readings, the thing turning steadily with no wand: at 100 degrees a second the earth's term is at most %s uT behind (%.1f mm of a pointer at a hover; without the compass %s uT), at 300, %s uT (without: %s)",
           mm(steady).c_str(), steady / 30.0f, mm(steady_was).c_str(), mm(fast).c_str(), mm(fast_was).c_str());
  check(steady <= steady_was + 5 && fast <= fast_was + 5, line);
}

static void locator_checks() {
  char line[300];
  replay_us = 1;
  tmag_begin();
  for (int n = 0; n < tmag::N; n++)
    for (int a = 0; a < 3; a++) offset_of[n][a] = 0.05f * (float)((n * 7 + a * 3) % 11 - 5) / 5; // each part's own, up to 0.05 mT
  FitNow f = rounds(100);
  check(f.sensors == 16 && f.answering == 16 && f.zeroed && !f.present && f.held == 0, "all sixteen answer, their zeros are taken, and with no magnet it says so; no strength is given or measured yet");
  const float at[3] = {20, -10, 30}, moment[3] = {1500, -2500, 9000}, true_strength = sqrtf(moment[0] * moment[0] + moment[1] * moment[1] + moment[2] * moment[2]);
  for (const char *lever : {"strength=9460", "track tracker_on=off", "track smoothing=off", "track rest_lock=off"}) fit_say(lever); // (the strength as the calibration hands it over; the fit by itself first: the cursor's steadying and lock are tried further down)
  f = rounds(60, at, moment);
  snprintf(line, sizeof line, "a magnet 30 mm in front of the sensors at (20, -10), its strength given, is found at (%.1f, %.1f, %.1f)", f.x, f.y, f.z);
  check(f.valid && f.tracking && f.held == 9460 && fabsf(f.x - at[0]) < 1 && fabsf(f.y - at[1]) < 1 && fabsf(f.z - at[2]) < 1, line);
  float worst = 0;
  for (int step = 0; step <= 20; step++) { // along a line across the panel
    const float here[3] = {-60.0f + 6 * step, 40.0f - 4 * step, 25};
    f = rounds(40, here, moment); // (0.4 s at each place: between the rows the readings are weak, and the locator smooths weak readings an eighth of a second while its tracker, which tells it the probe moves, is off)
    const float off = f.valid ? sqrtf((f.x - here[0]) * (f.x - here[0]) + (f.y - here[1]) * (f.y - here[1]) + (f.z - here[2]) * (f.z - here[2])) : 99;
    worst = off > worst ? off : worst;
  }
  snprintf(line, sizeof line, "followed across the panel, corner to corner, to %.1f mm at the worst", worst);
  check(worst < 2, line);
  // (until the locator, "floor=40" refused this fit and "smooth=0.1" was what `smooth` then said: both are the serial board's fit's now)
  fit_say("floor=40"), fit_say("smooth=1"), fit_say("quick=1"), f = rounds(100, at, moment);
  snprintf(line, sizeof line, "floor=, smooth= and quick= change nothing for the sixteen: a floor above the magnet refuses no fit, and with \"smooth=1\" (none) the readings are smoothed as the locator will, a share of %.2f a round here", f.smooth);
  check(f.valid && fabsf(f.z - at[2]) < 1 && f.smooth < 0.5f, line);
  fit_say("floor=0");

  // The strength: given, it is pinned; with none given every fit says its own. (Until the locator, with none given
  // the fit learned one from its good near fits and held that, and "learn" forgot it.)
  const float near[3] = {20, -30, 15}; // (close by the lower row)
  fit_say("strength=6000"), f = rounds(100, near, moment);
  const bool pinned = f.held == 6000;
  fit_say("strength=0"), f = rounds(100, near, moment);
  const float own = f.strength;
  const bool let_go = f.held == 0;
  fit_say("learn"), f = rounds(100, near, moment);
  snprintf(line, sizeof line, "a strength given is held whatever the near fits say (6000); with \"strength=0\" every fit says its own: %.0f of %.0f; \"learn\" changes nothing (%.0f)", own, true_strength, f.strength);
  check(pinned && let_go && fabsf(own - true_strength) < 0.03f * true_strength && f.held == 0 && fabsf(f.strength - own) < 0.01f * own, line);
  fit_say("strength=9460");

  // The zero. With the magnet there it reads as nothing, as before. The locator looks at each new zero for a magnet (the
  // zeros less their mean, fitted as a dipole) and takes a zero that has one again, 2 s later, three times at the most.
  // On these sixteen it seldom sees one: with sensors that had no offsets of their own it sees a magnet over the middle
  // of the panel; with offsets of a twentieth of a mT (the real parts' are up to a quarter) it does not.
  const float middle[3] = {5, 0, 30}, up[3] = {20, -30, 40};
  int again[2] = {0, 0};
  bool taking = true, nothing = true, seen[2];
  for (int k = 0; k < 2; k++) {
    const float *where = k ? up : middle;
    float kept[tmag::N][3];
    if (!k) memcpy(kept, offset_of, sizeof kept), memset(offset_of, 0, sizeof offset_of);
    fit_say("zero"), rounds(100), rounds(100, where, moment), fit_say("zero"), f = rounds(1, where, moment);
    taking = taking && !f.zeroed;
    f = rounds(100, where, moment);
    seen[k] = locator.baselinePolluted, nothing = nothing && f.zeroed && !f.present;
    for (int n = 0; n < 800; n++) again[k] += rounds(1, where, moment).zeroed < f.zeroed, f = fit_now(); // (each retake begins 2 s after the last ended)
    nothing = nothing && !f.present;
    if (!k) memcpy(offset_of, kept, sizeof kept);
  }
  snprintf(line, sizeof line, "\"zero\" takes a new zero: with the magnet still there it reads as nothing. The locator sees a magnet in the zero of sensors with no offsets and takes it %d times more; in the zero of sensors with offsets it sees none (%d)", again[0], again[1]);
  check(taking && nothing && seen[0] && again[0] == 3 && !seen[1] && !again[1], line);
  // ...which is what Hubba's own rule is for: the magnet gone, its image in that zero is "a magnet" hanging still in the air, and after half a minute of it a new zero is taken
  f = rounds(200);
  const bool image = f.tracking && f.height_mm > 12;
  int parked_for = 0;
  for (int s = 1; s <= 60 && !parked_for; s++)
    if (!rounds(100).tracking) parked_for = s;
  f = rounds(200);
  snprintf(line, sizeof line, "that zero, taken with the magnet 40 mm up by a row, and the magnet gone: its image is %s, and after %d s of hanging still a new zero is taken by itself: no magnet", image ? "tracked, well over the glass" : "NOT tracked", parked_for);
  // (thirty seconds from the first tracked round, which is within the two seconds of rounds just above since the cold starts are
  // not paced: 28 at the least, counted from here)
  check(image && parked_for >= 28 && parked_for <= 34 && f.zeroed && !f.present && !locator.baselinePolluted, line);

  // A zero gone wrong: fields that are there, fit nothing (a magnet behind the sensors) and do not move. (Until the
  // locator: a new zero after three seconds. Now the locator's way: what three sensors read plainly may be a probe the
  // fit is failing on, so the zeros hold for two minutes, then follow the readings, and the "magnet" fades out.)
  const float behind[3] = {0, 0, -20}; // (not any place behind will do. With the places as measured on 2026-12-12: 20 mm behind the middle misfits by 62 %;
                                        // 10 mm behind it, or anywhere behind a row, a magnet in front fits well enough to be taken)
  f = rounds(100 * 100, behind, moment);
  const bool held_100s = f.present && !f.valid;
  int gone_after = 0;
  for (int s10 = 10; s10 <= 60 && !gone_after; s10++)
    if (!rounds(1000, behind, moment).present) gone_after = s10 * 10;
  snprintf(line, sizeof line, "readings that fit no magnet and do not move are still \"a magnet, no fit\" after 100 s, and are followed out as the zeros' drift after %d s", gone_after);
  check(held_100s && gone_after, line);
  fit_say("zero"), rounds(100);

  // The tracker (Testolomew's, the locator's own): a magnet that shakes by 2 mm a hundred times a second moves the cursor's pixel
  // by 1.6 with no smoothing at all (so it did until the locator), by 0.6 as the locator fits it (it smooths the readings, less
  // the stronger they are: this close in, half of each round is the last ones), by less tracked and steadied, and by a
  // fraction of that locked at rest; one that moves 20 mm is followed (uncalibrated, a millimetre of x is 0.8 of a pixel
  // down the picture)
  const float here[3] = {20, -34, 15}, shaken[3] = {22, -34, 15}, there[3] = {40, -34, 15}; // (15 mm in from a row: the nearer the row, the less the locator smooths)
  float span[3];
  const char *const how[3][3] = {{"track tracker_on=off", "track smoothing=off", "track rest_lock=off"}, {"track tracker_on=on", "track smoothing=on", "track rest_lock=off"}, {"track tracker_on=on", "track smoothing=on", "track rest_lock=on"}};
  for (int n = 0; n < 3; n++) {
    for (const char *lever : how[n]) fit_say(lever);
    float least = 999, most = -999;
    for (int k = 0; k < 150; k++) {
      f = rounds(1, k % 2 ? shaken : here, moment);
      if (k > 80) least = f.py < least ? f.py : least, most = f.py > most ? f.py : most;
    }
    span[n] = most - least;
  }
  f = rounds(60, there, moment);
  snprintf(line, sizeof line, "a magnet shaken by 2 mm moves the cursor %.2f px as it is fitted, %.2f px tracked and steadied, %.2f px locked at rest; moved 20 mm, the cursor is at pixel y %.1f after 0.6 s", span[0], span[1], span[2], f.py);
  check(span[0] > 0.4f && span[1] < span[0] && span[2] < 0.5f * span[0] && fabsf(f.py - 111.5f) < 1.0f && f.tracking, line);
  for (const char *lever : how[0]) fit_say(lever);
  // where the probe points: with the cursor "aim" and a tip of 10 mm, a magnet leaning its top toward +x puts the cursor 10 mm down its shaft
  const float lean[3] = {5676, 0, 7568}; // (0.6, 0, 0.8 of 9,460)
  const FitNow under = rounds(50, here, lean);
  fit_say("track cursor=aim"), fit_say("track tip=10"), f = rounds(30, here, lean);
  snprintf(line, sizeof line, "the cursor \"aim\", a tip of 10 mm: the magnet at (%.1f, %.1f, %.1f) leaning (0.6, 0, 0.8), the cursor at (%.1f, %.1f, %.1f)", under.x, under.y, under.z, f.x, f.y, f.z);
  check(fabsf(f.x - (under.x - 6)) < 1.2f && fabsf(f.y - under.y) < 1.2f && fabsf(f.z - (under.z - 8)) < 1.2f, line); // (as near as the fit has the lean)
  fit_say("track cursor=under"), fit_say("track tip=0");
  // the lean as the picture has it: through the map, so mirrored across when the map is (probe_flip x: Testolomew drew the probe leaning the other way)
  fit_say("map=0.8 0 67 0 0.8 79.5");
  const FitNow right_way = rounds(30, here, lean);
  fit_say("map=-0.8 0 67 0 0.8 79.5"), f = rounds(30, here, lean);
  snprintf(line, sizeof line, "a magnet leaning toward +x: in the picture it leans %.2f right and %.2f down by a map that puts +x to the right, %.2f right by one mirrored across", right_way.lx, right_way.ly, f.lx);
  check(fabsf(right_way.lx - 0.6f) < 0.15f && fabsf(right_way.ly) < 0.15f && fabsf(f.lx + 0.6f) < 0.15f, line);
  fit_say("map=0 0.8 67 0.8 0 79.5");

  // The levers of Testolomew's tracking page. "presence" IS the presence level; and the four that are its locator's own.
  const float present_before = fit_now().present_mt;
  for (const char *lever : {"track presence=0.05", "track far_hold=3", "track fit_chi=2.5", "track fit_load=on", "track fit_iters=5", "track rest_jitter=0.4", "track surface=11.5"}) fit_say(lever);
  char listed[2000] = "";
  if (FILE *to = fmemopen(listed, sizeof listed - 1, "w")) fit_track_list(to), fclose(to);
  f = rounds(1);
  check(fabsf(f.present_mt - 0.05f) < 1e-4f && strstr(listed, "presence=0.05 # 0.025 0.2 0.005") && strstr(listed, "far_hold=3 # 0.5 10 0.5"), "the tracking page's presence and far hold are levers: presence sets the level a magnet is there above");
  check(strstr(listed, "fit_chi=2.5 # 1 6 0.5") && strstr(listed, "fit_load=on # off on") && strstr(listed, "fit_iters=5 # 2 16 1") && strstr(listed, "rest_jitter=0.4 # 0 3 0.1") && locator.fitMaxChi == 2.5f && locator.steadyFit &&
            locator.steadyIterations == 5 && locator.speedJitterK == 0.4f,
        "so are its fit chi, fit load, fit iters and rest jitter, by Testolomew's ranges and steps: they set the locator's own");
  check(strstr(listed, "surface=11.5 # 0 60 0.5") && locator.boardZ == 11.5f && fabsf(rounds(100, near, moment).height_mm - (near[2] - 11.5f)) < 0.5f, "and its surface: the glass over the sensors, which the height is counted from");
  fit_say("track presence=0.005"), f = rounds(1); // (Testolomew's least: under these sensors' noise, where a magnet is always "there")
  snprintf(line, sizeof line, "a presence level under the sensors' noise is held at %.3f mT; the level is mT as the sensors read it, %.4f in the locator's own terms", f.present_mt, locator.presentMt);
  check(fabsf(f.present_mt - PRESENT_LEAST_TMAG) < 1e-4f && fabsf(locator.presentMt - PRESENT_LEAST_TMAG * 0.011f / 0.019f) < 1e-4f, line);
  fit_say("track surface=10");
  f = rounds(100, near, moment);
  const bool steady = f.valid && fabsf(f.z - near[2]) < 1;
  fit_say("track fit_chi=1"), f = rounds(100, near, moment); // (the made-up sensors' numbers are whole counts, 0.0012 mT: with no noise at all the fit is still well under 1)
  fit_say("track defaults"), fit_say("track tracker_on=off"), fit_say("track smoothing=off"), fit_say("track rest_lock=off");
  if (FILE *to = fmemopen(listed, sizeof listed - 1, "w")) fit_track_list(to), fclose(to);
  check(steady && f.valid && strstr(listed, "fit_chi=6 #") && strstr(listed, "fit_load=off #") && strstr(listed, "fit_iters=3 #") && strstr(listed, "rest_jitter=3 #"),
        "under the steady load, five iterations a round, the magnet is found as before; \"track defaults\" puts the four back to Testolomew's own");
  snprintf(line, sizeof line, "present=%g", present_before), fit_say(line);

  // the glass learned: believed 6 mm too high, a magnet resting at 15 mm is 6 mm "under" it, and after three seconds the glass is where the magnet rests
  fit_say("plane=21 0 0"), f = rounds(50, here, moment);
  const float under_before = f.height_mm;
  f = rounds(360, here, moment);
  snprintf(line, sizeof line, "a point resting %.1f mm under where the glass is believed to be: after three seconds the glass has come down to it (its height then %.1f)", -under_before, f.height_mm);
  check(under_before < -5 && fabsf(f.height_mm) < 0.8f, line);
  fit_say("plane=10 0 0"), rounds(60);
  // the glass as a map: nine taps on a glass that bows (higher toward the corners by x2 + y2 over 2000 mm), and a magnet
  // resting on it off the middle reads height 0; by the plane alone, with the taps taken away again, over a millimetre up
  fit_say("taps=0");
  for (int ty = -1; ty <= 1; ty++)
    for (int tx = -1; tx <= 1; tx++) snprintf(line, sizeof line, "tap=%d %d %g", tx * 40, ty * 50, 10 + 0.0005 * (tx * tx * 1600 + ty * ty * 2500)), fit_say(line);
  const float rest[3] = {30, 40, 10 + 0.0005f * (900 + 1600)};
  const float on_map = rounds(120, rest, moment).height_mm;
  fit_say("taps=0"), f = rounds(120, rest, moment);
  snprintf(line, sizeof line, "the glass as a map of the calibration's taps: resting on a bowed glass reads height %.2f mm by the map, %.2f by the plane alone", on_map, f.height_mm);
  check(fabsf(on_map) < 0.4f && f.height_mm > 0.9f, line);
  // ...but no map from taps that are all on two lines (Kevin's six of 2026-12-12, all over the two rows of sensors: fitted
  // as a surface they had the glass at 14.0 mm in the middle of the panel, 4 mm over where it is): the plane stands
  fit_say("plane=9.9413 -0.0041239 0.0058232"), fit_say("taps=0");
  for (const char *tap : {"tap=-63.26 41.88 10.27", "tap=-67.22 -37.62 10.41", "tap=3.655 -47 9.02", "tap=2.53 41.79 10.32", "tap=68.46 42.03 9.88", "tap=72.545 -43.485 9.665"}) fit_say(tap);
  f = rounds(1);
  const int row_taps = f.glass_taps, row_terms = f.glass_terms;
  const float middle_by_plane = locator.boardZ;
  fit_say("tap=0 0 12"), f = rounds(1); // ...and with one in the middle they are
  snprintf(line, sizeof line, "six taps on two lines are no map (the fit has %d taps, %d terms: the plane stands, the glass %.1f mm in the middle); a seventh in the middle makes them one (%d terms)", row_taps, row_terms, middle_by_plane, f.glass_terms);
  check(row_taps == 6 && row_terms == 0 && fabsf(middle_by_plane - 9.94f) < 0.05f && f.glass_terms == 6, line);
  fit_say("taps=0"), fit_say("plane=10 0 0");
  // ...and a plane that slopes is the locator's surface too (a map of the panel's own corners): resting on it reads 0 at either end
  fit_say("plane=10 0.02 -0.03");
  const float low[3] = {-60, 30, 10 - 1.2f - 0.9f}, high[3] = {60, -30, 10 + 1.2f + 0.9f};
  const float at_low = rounds(120, low, moment).height_mm, at_high = rounds(120, high, moment).height_mm;
  snprintf(line, sizeof line, "a glass that slopes (\"plane=10 0.02 -0.03\"): resting on it reads height %.2f mm at its low end and %.2f at its high end", at_low, at_high);
  check(fabsf(at_low) < 0.4f && fabsf(at_high) < 0.4f, line);
  fit_say("plane=10 0 0"), rounds(100);
  // ...and the dense grid over the plane (the calibration's slide): the glass 2 mm higher at x 20, y 10 than any plane has it,
  // 1 mm along the grid's far edge. Points every 20 mm: x -20 0 20 40 60, y -30 -10 10 30 50.
  const float on_bump[3] = {20, 10, 12}, half_way[3] = {30, 10, 11}, beside[3] = {-40, -40, 10}, beyond[3] = {70, 60, 11};
  const float bump_none = rounds(120, on_bump, moment).height_mm;
  fit_say("grid=5 5 -20 -30 20"), fit_say("g=2 2 2"), fit_say("g=4 3 1 1");
  const float bump_coming = rounds(120, on_bump, moment).height_mm; // handed over, not in use yet
  fit_say("grid=on");
  FitNow bump = rounds(120, on_bump, moment);
  const float bump_on = bump.height_mm, bump_raw = bump.raw_mm, half_on = rounds(120, half_way, moment).height_mm, beside_on = rounds(120, beside, moment).height_mm, beyond_on = rounds(120, beyond, moment).height_mm;
  const int grid_points = bump.glass_grid;
  fit_say("grid=0");
  const float bump_gone = rounds(120, on_bump, moment).height_mm;
  snprintf(line, sizeof line, "the slide's grid: a point resting on a bump of 2 mm reads %.2f mm without it, %.2f while it is being handed over, %.2f with it in use (%d points; over the plane alone still %.2f), %.2f half way to the next point, %.2f beside the grid, %.2f beyond its far edge, and %.2f again with \"grid=0\"",
           bump_none, bump_coming, bump_on, grid_points, bump_raw, half_on, beside_on, beyond_on, bump_gone);
  check(fabsf(bump_none - 2) < 0.4f && fabsf(bump_coming - 2) < 0.4f && fabsf(bump_on) < 0.4f && grid_points == 25 && fabsf(bump_raw - 2) < 0.4f && fabsf(half_on) < 0.4f && fabsf(beside_on) < 0.4f && fabsf(beyond_on) < 0.4f && fabsf(bump_gone - 2) < 0.4f, line);

  // ---- with the noise the real sixteen have: 0.019 mT a reading (locator/MagArray.h) ----
  noise_mt = 0.019f;
  const float probe[3] = {2251, -3752, 13508}; // this probe's strength, 14,198, the same way up
  fit_say("strength=14198"), fit_say("track tracker_on=on"), fit_say("track smoothing=on"), fit_say("track rest_lock=on");
  // A weak far magnet: 57 mm in front of the sensors over the middle of the panel, where every sensor reads 0.04 to 0.08 mT of it
  // (75 mm from either row: it was 60 mm in front when the table had the rows 3.8 mm nearer the middle).
  // The fit as it was, on readings half new each round, has the noise at over 40 % of that signal and refuses nearly every
  // round. The locator has the same 40 %, and holds it: it smooths weak readings an eighth of a second while the probe rests.
  const float far[3] = {10, 5, 57};
  int was = 0, is = 0;
  float off = 0;
  dice.seed(7), ask_zero = true, rounds_as_it_was(150);
  for (int k = 0; k < 1000; k++) f = rounds_as_it_was(1, far, probe), was += f.present && f.valid;
  dice.seed(7), fit_say("present=0.03"), fit_say("zero"), rounds(150); // (the same readings again, at the level the desktop gives: its Sensitivity 4)
  for (int k = 0; k < 1000; k++) f = rounds(1, far, probe), is += f.valid, off += f.valid ? fabsf(locator.fix.rawMagnet.z - far[2]) : 0;
  snprintf(line, sizeof line, "a magnet 57 mm in front of the middle of the panel, in the real sensors' noise: the fit as it was holds it in %d of 1000 rounds (its misfit over 40 %%), the locator in %d, %.1f mm off in height", was, is, is ? off / is : 0);
  check(was < 300 && is > 900 && off / is < 2, line);
  rounds(300);

  // The audit: a zero that goes wrong on one sensor WHILE the probe is there (so no rule that follows a quiet sensor's drift
  // can mend it) is found from the fits of the others, as the probe moves about near the panel, and taken out. S4's own x
  // reads 0.06 mT too much from the third second on: in the fit's frame, its y 0.06 too little.
  const int bad = 3;
  Vec3 true_zero = magArray.baselineOf(bad);
  int found_after = 0;
  float others = 0;
  for (int k = 0; k < 60000 && !found_after; k++) { // (ten minutes at the most: it takes two rounds of forty looks at each of the sixteen, a look a tenth of a second)
    const float t = k * 0.01f, moving[3] = {60 * sinf(t * 0.7f), 38 * sinf(t * 1.1f + 1), 20};
    if (k == 300) offset_of[bad][0] += 0.06f, true_zero.y -= 0.06f;
    rounds(1, moving, probe);
    if (locator.audit.sensor(bad).applied) found_after = (int)t;
  }
  for (int n = 0; n < tmag::N; n++)
    if (n != bad) others = fmaxf(others, fmaxf(fabsf(locator.audit.sensor(n).lastApplied.x), fmaxf(fabsf(locator.audit.sensor(n).lastApplied.y), fabsf(locator.audit.sensor(n).lastApplied.z))));
  const Vec3 mended = magArray.baselineOf(bad);
  snprintf(line, sizeof line, "S4's zero goes 0.06 mT wrong under the probe: the audit finds it after %d s of the probe moving near and takes %.3f mT out; the zero is then %.3f mT from true, and no other sensor's was moved by more than %.3f", found_after,
           locator.audit.sensor(bad).lastApplied.y, sqrtf((mended.x - true_zero.x) * (mended.x - true_zero.x) + (mended.y - true_zero.y) * (mended.y - true_zero.y) + (mended.z - true_zero.z) * (mended.z - true_zero.z)), others);
  check(found_after && fabsf(locator.audit.sensor(bad).lastApplied.y + 0.06f) < 0.015f && fabsf(mended.y - true_zero.y) < 0.02f && others < 0.02f, line);
  // ...and a gain: S12 reads everything a third too big. The audit finds that it does not fit the others and leaves it out of
  // its own fits; and whatever it says of a gain, this one's or a true sensor's (on two lines of sensors it says it of true
  // ones too), the array trims NO reading by it (locator/MagArray.h says why): the word is kept, and logged.
  const int big = 11;
  int left_out_after = 0;
  for (int k = 0; k < 90000 && !left_out_after; k++) {
    const float t = k * 0.01f, moving[3] = {60 * sinf(t * 0.7f), 38 * sinf(t * 1.1f + 1), 20};
    float raw[tmag::N][3];
    readings(raw, moving, probe);
    for (int a = 0; a < 3; a++) raw[big][a] = offset_of[big][a] + 1.33f * (raw[big][a] - offset_of[big][a]);
    replay_us += 10000, tmag_round(raw, tmag::ALL, tmag::ALL);
    if (locator.audit.sensor(big).excluded) left_out_after = (int)t;
  }
  const Vec3 reading = magArray.raw[big], zero = magArray.baselineOf(big);
  magArray.applyGainTrim(big, {1.3f, 1.25f, 1.1f}); // (what the audit would ask once two of its windows agreed)
  bool untrimmed = !memcmp(&reading, &magArray.raw[big], sizeof reading) && magArray.baselineOf(big).x == zero.x && magArray.gainSaid[big].x == 1.3f;
  for (int n = 0; n < tmag::N; n++) untrimmed = untrimmed && magArray.gainTrim[n].x == 1 && magArray.gainTrim[n].y == 1 && magArray.gainTrim[n].z == 1;
  snprintf(line, sizeof line, "S12 reads a third too big: after %d s the audit has it for a sensor that does not fit and leaves it out of its fits; a gain the audit asks to trim is kept as its word and no reading is changed by it", left_out_after);
  check(left_out_after && untrimmed, line);
}

int main() {
  if (const char *only = getenv("CHECK_MOVED")) { // (this part alone; or, a number, that case of zero_case's in this process, its words and all)
    if (atoi(only)) return printf("case %d: %d\n", atoi(only), zero_case(abs(atoi(only)), atoi(only) > 0)), 0;
    return printf("moved (CHECK_MOVED: this part alone):\n"), moved_checks(), failed != 0;
  }
  setenv("HUBBA_DOCK", "", 1); // no holder's file for any of this (fit.cpp: dock_file): run in the board's own folder the first parts took its `data/dock`, the holder Kevin had taught, into their zeros, and a made-up magnet at (20, -10, 30) was found at (-19, -77, 0.5) (2026-12-20)
  // the probe's light's sparkles (fit.cpp, "The sparkles"): what they are drawn as, how they lie on the picture, that they go
  printf("the sparkles:\n");
  glow_defaults();
  int ones = 0, bright = 0, out_of_range = 0;
  for (int n = 0; n < SPARKS; n++) {
    spark_born(60, 60, 1.0f);
    const Spark &s = sparks[spark_count - 1];
    ones += s.across == 1, bright += s.level >= 0.7f;
    out_of_range += s.across < 1 || s.across > 4 || s.level < 0.2999f || s.level > 1 || 1 / s.rate < 0.1499f || 1 / s.rate > 0.6001f || s.falloff < 0.9999f || s.falloff > 3.0001f;
  }
  spark_born(60, 60, 1.0f); // (one more than there is room for: not born)
  check(spark_count == SPARKS && ones > SPARKS / 2 && ones < SPARKS * 7 / 10 && bright > SPARKS * 6 / 10 && !out_of_range,
        "as they come: more than half are one pixel across and none over four, six in ten at 0.7 of the light or more, every size, brightness, fade and falloff within its two levers; never more than there is room for");
  for (int round = 0; round < 360; round++) sparks_fade(0.01f);
  check(spark_count == 0, "six of the longest fade later, in rounds of a hundredth of a second, all of them are gone");
  static uint8_t picture[FIT_W * FIT_H * 4], straight[256];
  for (int v = 0; v < 256; v++) straight[v] = (uint8_t)v;
  const auto lit_pixels = [&] {
    int lit = 0;
    for (int at = 0; at < FIT_W * FIT_H; at++) lit += picture[at * 4 + 3] != 0;
    return lit;
  };
  spark_size = {1, 1}, spark_bright = {1, 1};
  spark_born(10, 20, 0.5f), sparks_over(picture, straight);
  const bool alone = lit_pixels() == 1 && picture[(20 * FIT_W + 10) * 4 + 3] == 128;
  spark_count = 0, memset(picture, 0, sizeof picture), spark_size = {4, 4};
  spark_born(0, 0, 1.0f), spark_born(FIT_W - 1, FIT_H - 1, 1.0f), sparks_over(picture, straight); // (in two corners: what would lie off the picture is left out)
  const uint8_t *corner = picture + 3, *beside = picture + 1 * 4 + 3, *far = picture + (3 * FIT_W + 3) * 4 + 3;
  check(alone && *corner == 255 && *beside > 0 && *beside < 255 && !*far && lit_pixels() > 2 && lit_pixels() <= 2 * 9,
        "on the picture: one of one pixel lights that pixel alone, at its own brightness; one of four is brightest in the middle, dimmer beside it, nothing three pixels off, and at the picture's corner only what is on the picture");
  spark_count = 0, glow_defaults();

  tmag::Model model;
  for (int n = 0; n < tmag::N; n++) {
    model.sensor[n].address = n % 5 == 1 ? 0x35 : 0x22; // a few A parts among the B's
    model.sensor[n].x = 100 * (n + 1), model.sensor[n].y = -7 * (n + 1), model.sensor[n].z = (int16_t)(0x1234 + n);
  }
  model.sensor[5].there = model.sensor[9].there = false; // two not wired yet
  tmag::Array array(model);

  printf("the sixteen sensors:\n");
  const uint16_t found = array.find(tmag::ALL), expected = 0xFFFF & ~(1u << 5 | 1u << 9);
  check(found == expected && array.there == expected, "fourteen answer; the two with no wire do not");
  bool right = true, set_up = true;
  for (int n = 0; n < tmag::N; n++) {
    if (!(expected >> n & 1)) continue;
    right = right && array.address[n] == model.sensor[n].address && array.range[n] == 40.0f;
    const uint8_t *r = model.sensor[n].reg;
    set_up = set_up && r[0x02] == 0x70 && r[0x03] == 0 && r[0x07] == 0 && r[0x08] == 1 && r[0x01] == 0x12 && r[0x00] == (tmag::AVERAGE << 2 | 1) && !(r[0x18] & 0x10);
  }
  check(right, "each is found at its own address, B parts and A parts on the same clock, as a 40 mT part");
  check(set_up, "each holds Testolomew's settings: X Y Z, continuous, low noise, INT masked, 1-byte reads, its power-on flag cleared");

  float field[tmag::N][3] = {};
  uint16_t fresh = 0;
  array.sample(field, fresh);
  bool values = fresh == expected;
  for (int n = 0; n < tmag::N; n++)
    if (expected >> n & 1)
      values = values && fabsf(field[n][0] - 100 * (n + 1) * 40.0f / 32768) < 1e-6f && fabsf(field[n][1] + 7 * (n + 1) * 40.0f / 32768) < 1e-6f && fabsf(field[n][2] - (0x1234 + n) * 40.0f / 32768) < 1e-6f;
  check(values, "one read brings every sensor's own X, Y and Z, in mT");

  model.sensor[5].there = true; // its wire goes on
  check(array.find(~array.there) == 1u << 5 && (array.there >> 5 & 1), "a sensor wired afterwards is found by the next look, and only it is set up");
  model.sensor[3].there = false; // a wire comes off
  for (int k = 0; k < 5; k++) array.sample(field, fresh);
  check(!(array.there >> 3 & 1), "one that stops answering is dropped after five silent rounds");
  model.sensor[3].there = true, model.sensor[7].power_up(); // back again; and another through a power cut
  for (int k = 0; k < 50; k++) array.sample(field, fresh);
  check(!(array.there >> 7 & 1), "one that has been through a power cut (answering, but converting nothing) is dropped too");
  check(array.find(~array.there) == (1u << 3 | 1u << 7) && model.sensor[7].reg[0x01] == 0x12, "and both are found and set up again");
  array.sample(field, fresh);
  check((fresh >> 7 & 1) && fabsf(field[7][0] - 800 * 40.0f / 32768) < 1e-6f, "...and read");

  {
    // Wiring faults: S3's wire joined to the clock, S12's line held low, S5's on a supply, S7's and S8's joined
    // to each other, no sensor on S14's, and on S10's a part that acknowledges but is no TMAG5273.
    tmag::Model faulty;
    faulty.joined = 1u << 2, faulty.stuck = 1u << 11, faulty.tied = 1u << 4, faulty.bridge = 1u << 6 | 1u << 7;
    faulty.sensor[13].there = false, faulty.sensor[9].reg[0x0E] = 0;
    tmag::Array wired(faulty);
    wired.look();
    check(wired.clocked == 1u << 2 && wired.low == 1u << 11 && wired.high == 1u << 4 && wired.with[6] == 1u << 7 && wired.with[7] == 1u << 6 && wired.faulty() == (1u << 2 | 1u << 11 | 1u << 4 | 1u << 6 | 1u << 7),
          "a line joined to the clock, one held low, one on a supply and two joined to each other are each told from the rest");
    const uint16_t good = 0xFFFF & ~(wired.faulty() | 1u << 13 | 1u << 9);
    check(wired.find(tmag::ALL) == good && wired.there == good && !faulty.fought, "...none of them is searched (the one on the clock is never held low against it), and the other nine are found");
    char words[200];
    std::string said;
    for (const int n : {2, 11, 4, 6, 13, 9}) wired.describe(n, words, sizeof words), said += std::string(words) + "\n";
    check(said == "its line goes low with the clock: joined to SCL\nits line is held low (on ground, or on a pin that pulls it down)\nits line stays high when held low: joined to 3V3 or 5 V\n"
                  "its line is joined to S8\nsilent at a TMAG5273's four addresses (the other 123 are being tried)\n"
                  "acknowledges at 0x22, but its name reads 01 00 54 (a TMAG5273's ends 49 54)\n",
          "...and each is said in words, as is a line with no sensor and one with a part that is no TMAG5273");
    faulty.bridge = 0, faulty.sensor[13].there = true; // two faults mended
    wired.look();
    check(wired.find(~wired.there) == (1u << 6 | 1u << 7 | 1u << 13) && wired.found_n[6] == 1 && wired.found_n[0] == 1, "two faults mended: the next look finds those three, and only them");
  }

  {
    // Every other address: a TMAG5273 that answers at none of the factory addresses (S4), another part
    // altogether at 0x30 (S9), and a line with nothing on it (S13).
    tmag::Model odd;
    odd.sensor[3].address = 0x5A, odd.sensor[8].address = 0x30, odd.sensor[8].reg[0x0E] = 0, odd.sensor[12].there = false;
    tmag::Array wired(odd);
    wired.look();
    const uint16_t first = wired.find(tmag::ALL);
    char words[200];
    wired.describe(12, words, sizeof words);
    const bool trying = std::string(words) == "silent at a TMAG5273's four addresses (the other 123 are being tried)";
    for (int k = 0; k < 20; k++) wired.look(), wired.find(~wired.there);
    check(first == (0xFFFF & ~(1u << 3 | 1u << 8 | 1u << 12)) && trying && wired.there == (0xFFFF & ~(1u << 8 | 1u << 12)) && wired.address[3] == 0x5A && odd.sensor[3].reg[0x01] == 0x12,
          "a TMAG5273 at none of its factory addresses is found by the sweep of all the others, and set up at its own");
    std::string said;
    for (const int n : {8, 12}) wired.describe(n, words, sizeof words), said += std::string(words) + "\n";
    check(said == "acknowledges at 0x30, but its name reads 01 00 54 (a TMAG5273's ends 49 54)\nsilent at every address, all 127 tried (no supply, no clock, no data wire, or dead)\n" && odd.sensor[8].reg[0x00] == 0,
          "...another part at 0x30 is named for what it is and nothing is written to it; a bare line is silent at all 127");
  }

  float b[3] = {0.3f, -1.1f, 2.0f}, s[3], back[3];
  bool turns = true;
  for (const float turn : {0.0f, 90.0f, 180.0f, 270.0f}) {
    tmag::to_sensor(b, turn, s), tmag::to_array(s, turn, back);
    turns = turns && fabsf(back[0] - b[0]) < 1e-5f && fabsf(back[1] - b[1]) < 1e-5f && fabsf(back[2] - b[2]) < 1e-5f;
  }
  const float into_top[3] = {0, 0, 1};
  tmag::to_array(into_top, 270, back);
  check(turns && back[2] == -1, "a reading turned into the array's frame and back is itself; a field into a part's top points away from you");

  // The fit of them: first on a clock of the check's own, in a process of its own (the thread's rounds, further down, are on the board's clock).
  printf("the sixteen through the locator, on the check's own clock:\n");
  fflush(stdout);
  if (const pid_t child = fork(); !child) locator_checks(), fflush(stdout), _exit(failed != 0);
  else if (int status = 0; waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status)) failed++;
  printf("the zeros keeping themselves, on the check's own clock:\n");
  zero_checks();
  printf("moved: a fresh zero within a second, on the check's own clock:\n");
  moved_checks();
  printf("the tilt chip's calibrations as levers, and the compass's word on the earth's field:\n");
  compass_checks();

  tilt_checks();

  // The fit thread on sensors made of software (fit.cpp's own set of them, read through the hand-made I2C), with a made-up magnet.
  printf("the fit's thread on them:\n");
  thread_chip.reads[0] = 0, thread_chip.reads[1] = 16384, thread_chip.reads[2] = 0, tilt_model = &thread_chip; // (the tilt sensor's chip, upright)
  char dir[] = "/tmp/hubba-tmag-XXXXXX";
  if (!mkdtemp(dir)) return perror(dir), 1;
  setenv("HUBBA_MODEL", "1", 1), setenv("HUBBA_RUN", dir, 1);
  fit_start("tmag", -1, nullptr);
  fit_say("dock away=0"); // (no zero by itself with the probe away, which the panel takes after half a minute of nothing showing: what follows is as it was written, and that zero has its own checks further down)
  auto wait_for = [](auto done) { // (four seconds at the most)
    FitNow f = fit_now();
    for (int ms = 0; ms < 4000 && !done(f); ms += 10) usleep(10000), f = fit_now();
    return f;
  };
  FitNow f = wait_for([](const FitNow &f) { return f.zeroed; });
  check(f.sensors == 16 && f.answering == 16 && f.zeroed && !f.present, "all sixteen answer, their zeros are taken, and with no magnet it says so");
  const float at[3] = {20, -10, 30}, moment[3] = {1500, -2500, 9000};
  fit_say("strength=9460"), fit_say("track tracker_on=off"), fit_say("track smoothing=off"), fit_say("track rest_lock=off");
  fit_model_magnet(at, moment);
  f = wait_for([](const FitNow &f) { return f.valid; });
  usleep(300000), f = fit_now();
  char line[200];
  snprintf(line, sizeof line, "a magnet 30 mm in front of the sensors at (20, -10) is found at (%.1f, %.1f, %.1f)", f.x, f.y, f.z);
  check(f.valid && fabsf(f.x - at[0]) < 1 && fabsf(f.y - at[1]) < 1 && fabsf(f.z - at[2]) < 1, line);
  fit_model_magnet(nullptr, nullptr), usleep(600000);
  { // the same magnet from outside, as a PC's touch screen puts one there (the file `pretend`: tablet_view.py)
    const std::string pretend = std::string(dir) + "/pretend";
    FILE *p = fopen(pretend.c_str(), "w");
    fprintf(p, "20 -10 30 1500 -2500 9000\n"), fclose(p);
    f = wait_for([](const FitNow &f) { return f.valid; });
    usleep(300000), f = fit_now();
    const bool found = f.valid && fabsf(f.x - at[0]) < 1 && fabsf(f.y - at[1]) < 1 && fabsf(f.z - at[2]) < 1;
    p = fopen(pretend.c_str(), "w"), fclose(p); // (emptied: the finger lifted)
    f = wait_for([](const FitNow &f) { return !f.present; });
    check(found && !f.present, "on sensors made of software, a magnet written into the file `pretend` is found where it says, and is gone when the file is emptied");
    remove(pretend.c_str());
  }
  fit_say("log 20"), usleep(600000);
  int logged = 0, numbers = 0, zeros = 0;
  if (FILE *l = fopen((std::string(dir) + "/tmag.log").c_str(), "r")) {
    for (char row[800]; fgets(row, sizeof row, l);) {
      if (row[0] == 'Z') { zeros++; continue; } // (the zero, before the first row and after the last)
      logged++, numbers = 0;
      for (char *p = strtok(row, " \n"); p; p = strtok(nullptr, " \n")) numbers++;
    }
    fclose(l);
  }
  check(logged == 20 && numbers == 50 && zeros == 2, "\"log 20\" writes the next twenty rounds' readings, a line each, and the zero before and after");
  check(!fit_now().present, "taken away again: no magnet");
  // The probe in its holder (Kevin, 2026-12-18, the probe laid where the holder will have it): the sensors read it by
  // 0.05 mT at the most. DOCK is that night's table: the mean of 200 rounds with it there, less the single readings
  // of before it came (so a reading's own noise, 0.02 mT, is in it too), each part's own axes. The fit makes nothing of
  // so weak a magnet and takes it into the zero after a hold; pulled out, it is then MISSING from every reading for
  // as long as the probe is in use. Measured here: how far that moves the fit, and that the holder's field, once
  // taught, comes out of the zero when the probe is taken up (fit.cpp: "the probe's holder").
  static const float DOCK[tmag::N][3] = {{-0.013f, 0.009f, -0.026f}, {-0.010f, 0.024f, -0.026f}, {-0.007f, 0.003f, 0.012f}, {-0.004f, -0.012f, 0.024f}, {0.025f, -0.026f, -0.010f}, {0.016f, 0.012f, -0.012f}, {0.008f, -0.016f, -0.010f}, {-0.036f, 0.012f, 0.011f}, {-0.016f, 0.015f, -0.013f}, {0.014f, -0.030f, -0.003f}, {-0.046f, -0.043f, -0.008f}, {-0.017f, -0.010f, -0.004f}, {-0.025f, 0.010f, -0.001f}, {-0.012f, 0.012f, 0.010f}, {0.009f, -0.048f, 0.036f}, {-0.003f, -0.017f, -0.005f}};
  static const float PLACES[4][3] = {{0, 0, 18}, {40, 25, 18}, {0, 65, 18}, {80, -65, 18}}; // the glass's middle, half way out, a side, a corner
  const auto holder = [](int sign) { // the probe put in its holder (1) or taken out of it (-1): its field at every sensor
    for (int n = 0; n < tmag::N; n++)
      for (int a = 0; a < 3; a++) model_offset[n][a] += sign * DOCK[n][a];
  };
  const auto zero_again = [&] { fit_say("zero"), usleep(150000), wait_for([](const FitNow &f) { return f.zeroed; }); };
  const auto fit_there = [&](const float *place) {
    fit_model_magnet(place, moment), wait_for([](const FitNow &f) { return f.valid; }), usleep(700000);
    const FitNow f = fit_now();
    return fit_model_magnet(nullptr, nullptr), usleep(300000), f;
  };
  const auto apart = [](const FitNow &a, const FitNow &b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); };
  FitNow clean[4];
  bool every = true;
  for (int k = 0; k < 4; k++) clean[k] = fit_there(PLACES[k]), every = every && clean[k].valid;
  holder(1), fit_model_magnet(nullptr, nullptr), zero_again(); // a zero taken with the probe in its holder (a start), and the probe then taken up
  holder(-1);
  const FitNow untaught = fit_there(PLACES[0]);
  snprintf(line, sizeof line, "the probe taken out of its holder, whose field is still in the zero: in the glass's middle the fit is %.1f mm off (the holder not taught)", apart(untaught, clean[0]));
  check(every && apart(untaught, clean[0]) > 2, line);
  zero_again(), fit_say("dock learn 0.02"); // taught, fifty times as fast as a hand does it: the probe away for the zero, then in its holder
  wait_for([](const FitNow &f) { return f.docking == 3; });
  holder(1), fit_model_magnet(nullptr, nullptr);
  f = wait_for([](const FitNow &f) { return f.docking >= 5; });
  float most = 0;
  for (int n = 0; n < tmag::N; n++) most = fmaxf(most, sqrtf(DOCK[n][0] * DOCK[n][0] + DOCK[n][1] * DOCK[n][1] + DOCK[n][2] * DOCK[n][2]));
  snprintf(line, sizeof line, "\"dock learn\": a zero with the probe away, then the probe read in its holder: %.3f mT at the most, at S%d (it is %.3f)", f.dock_most_mt, f.dock_most_at, most);
  check(f.docking == 5 && f.dock_taught && fabsf(f.dock_most_mt - most) < 0.004f, line);
  float worst = 0;
  for (int k = 0; k < 4; k++) { // each time: a zero with the probe in its holder, told so (as a start takes it), and the probe then taken up and used there
    zero_again(), fit_say("dock share=1"), usleep(100000);
    holder(-1);
    const FitNow taught = fit_there(PLACES[k]);
    holder(1), fit_model_magnet(nullptr, nullptr);
    every = every && taught.valid && fit_now().dock_share < 0.05f, worst = fmaxf(worst, apart(taught, clean[k]));
  }
  snprintf(line, sizeof line, "the holder taught: its field comes out of the zero as the probe is taken up, and the fit is within %.2f mm of where it is with no holder at all (the glass's middle, half way out, a side, a corner)", worst);
  check(every && worst < 0.5f, line);
  // What a start cannot know: taught, and begun with the probe NOT in its holder. The zero is then the probe-away
  // one, the holder's field comes out of it all the same, and the fit is wrong by it the other way, until a zero is
  // asked for with the probe away (Settings, Magnets, Re-zero) or the panel is started with the probe in its holder.
  holder(-1), fit_model_magnet(nullptr, nullptr), zero_again(), fit_say("dock share=1"), usleep(100000);
  const FitNow begun_out = fit_there(PLACES[0]);
  zero_again();
  const FitNow zeroed_again = fit_there(PLACES[0]);
  snprintf(line, sizeof line, "taught, and begun with the probe out of its holder: the fit in the glass's middle is %.1f mm off, and a zero asked for with the probe away puts it right (%.2f mm)", apart(begun_out, clean[0]),
           apart(zeroed_again, clean[0]));
  check(zeroed_again.valid && apart(begun_out, clean[0]) > 2 && apart(zeroed_again, clean[0]) < 0.5f, line); // (so wrong a zero keeps the fit there from holding at all: begun_out is its last try)
  holder(1), fit_model_magnet(nullptr, nullptr);
  // The probe at rest in its holder gets a zero by itself (fit.cpp: dock_rezero_s; Kevin, 2026-12-20). Here it has just
  // been laid there after use: the zeros are the probe-away ones. The panel waits twenty seconds; this, 0.6.
  const auto drift = [](float sign) { // every sensor off by its own little more, 0.02 mT at the most: a night's warmth
    for (int n = 0; n < tmag::N; n++)
      for (int a = 0; a < 3; a++) model_offset[n][a] += sign * 0.02f * (float)((n * 5 + a * 7) % 9 - 4) / 4;
  };
  const int zeros_before = fit_now().dock_zeros;
  fit_say("dock rezero=0.6");
  f = wait_for([&](const FitNow &f) { return f.dock_zeros > zeros_before && f.zeroed; });
  usleep(1500000), f = fit_now(); // (the next one is a minute off: none in this second and a half)
  check(f.dock_zeros == zeros_before + 1 && f.zeroed && !f.valid && (f.in_holder || (f.dock_share > 0.9f && !f.present)),
        "laid in its holder after use, the probe gets a zero by itself, once: it is still read as in its holder (or all of the holder's field is in the zero and nothing shows)");
  drift(1), fit_model_magnet(nullptr, nullptr), fit_say("dock again=1.5"); // the sensors drift while it lies there; another zero every "dock again" (the panel's: a minute since 2026-12-27; here 1.5 s)
  const int zeros_then = fit_now().dock_zeros;
  f = wait_for([&](const FitNow &f) { return f.dock_zeros >= zeros_then + 2 && f.zeroed; });
  fit_say("dock rezero=0"), usleep(300000), wait_for([](const FitNow &f) { return f.zeroed; }); // (no more of them, and the last one through)
  const bool again = fit_now().dock_zeros >= zeros_then + 2;
  holder(-1);
  const FitNow rested = fit_there(PLACES[0]);
  snprintf(line, sizeof line, "lying on in its holder while every sensor drifts by up to 0.02 mT, it is zeroed again and again by itself: taken up, the fit in the glass's middle is %.2f mm from where it is with no holder and no drift",
           apart(rested, clean[0]));
  check(again && rested.valid && apart(rested, clean[0]) < 0.5f, line);
  // ...and the same without those zeros ("dock rezero=0"): the drift stays in the readings
  drift(-1), holder(1), fit_model_magnet(nullptr, nullptr), zero_again(), fit_say("dock share=1"), usleep(100000);
  drift(1), fit_model_magnet(nullptr, nullptr), usleep(2000000);
  holder(-1);
  const FitNow unrested = fit_there(PLACES[0]);
  drift(-1); // (off again: what follows is as it was)
  // ...and the probe taken up WHILE such a zero is being taken (two thirds of a second of every minute): the zero has
  // only a part of the holder's field, and as much as it has comes out
  fit_model_magnet(nullptr, nullptr), zero_again(), holder(1), fit_model_magnet(nullptr, nullptr), usleep(300000); // laid there again after use
  const int zeros_now = fit_now().dock_zeros;
  fit_say("dock rezero=0.6");
  wait_for([&](const FitNow &f) { return f.dock_zeros > zeros_now; }); // (begun: counted as it starts)
  usleep(150000), holder(-1), fit_model_magnet(nullptr, nullptr);
  fit_say("dock rezero=0"), usleep(300000), wait_for([](const FitNow &f) { return f.zeroed; });
  const FitNow snatched = fit_there(PLACES[0]);
  snprintf(line, sizeof line, "taken up while a zero by itself is being taken: the fit in the glass's middle is %.2f mm off (with all of the holder's field taken for in it, it would be some 7)", apart(snatched, clean[0]));
  check(snatched.valid && apart(snatched, clean[0]) < 2.0f, line);
  snprintf(line, sizeof line, "the same with no zero by itself: the fit there is %.1f mm off", apart(unrested, clean[0]));
  check(apart(unrested, clean[0]) > 2 * apart(rested, clean[0]) + 0.5f, line);
  // A DOCKING THAT IS NOT THE TEACHING'S (Kevin, 2026-12-27, his holder 0.64 mT at the nearest sensor, where a
  // millimetre of seat is a tenth of the field: "the probe fit actually seems worse now after it's been in the holder").
  // The probe is laid in its holder a little nearer than it was taught, 1.3 times the field; it is zeroed there by
  // itself and taken up. What comes out of the zero then must be what this docking put INTO it (fit.cpp: dock_now),
  // not the teaching's field: with that, three tenths of the holder's field stayed in the zeros.
  const auto holder_times = [](float times) {
    for (int n = 0; n < tmag::N; n++)
      for (int a = 0; a < 3; a++) model_offset[n][a] += times * DOCK[n][a];
  };
  fit_model_magnet(nullptr, nullptr), zero_again();
  (void)fit_there(PLACES[0]); // (in use over the probe-away zero)
  holder_times(1.3f), fit_model_magnet(nullptr, nullptr), usleep(300000);
  const int zeros_reseat = fit_now().dock_zeros;
  fit_say("dock rezero=0.6");
  wait_for([&](const FitNow &f) { return f.dock_zeros > zeros_reseat && f.zeroed; });
  fit_say("dock rezero=0"), usleep(300000), wait_for([](const FitNow &f) { return f.zeroed; });
  holder_times(-1.3f);
  const FitNow reseated = fit_there(PLACES[0]);
  snprintf(line, sizeof line, "laid in its holder nearer than it was taught (1.3 times the field), zeroed there by itself and taken up: the fit in the glass's middle is %.2f mm from where it is with no holder", apart(reseated, clean[0]));
  check(fit_now().dock_zeros > zeros_reseat && reseated.valid && apart(reseated, clean[0]) < 0.5f, line);
  holder(1), fit_model_magnet(nullptr, nullptr), usleep(300000); // (as the next lines expect it: the probe in its holder, as it was taught)
  fit_say("dock forget"), holder(-1), fit_model_magnet(nullptr, nullptr), zero_again();
  fit_say("dock learn 0.02"); // ...and taught with nothing moved (as on the panel that night, where a reading's noise was first taken for a holder): nothing felt, nothing kept
  wait_for([](const FitNow &f) { return f.docking >= 1 && f.docking <= 4; }); // (begun: the last teaching's outcome may still be up)
  wait_for([](const FitNow &f) { return f.docking >= 3; }); // (its two readings are two seconds each: a wait at a time)
  f = wait_for([](const FitNow &f) { return f.docking >= 5; });
  snprintf(line, sizeof line, "taught with the probe never moved: nothing is felt (%.3f mT at the most), and no holder is kept", f.dock_most_mt);
  check(f.docking == 6 && !f.dock_taught, line);
  // THE PROBE AWAY gets a zero by itself too (fit.cpp: dock_away_s, dock_again_s; Kevin, 2026-12-27: "we should rezero
  // the magnet more often, when we know the probe isn't nearby or anytime it's in the dock"). Nothing shows and no
  // holder is taught. The panel waits half a minute, then a minute between them; this, 0.6 s and 1.5. Every sensor
  // has drifted meanwhile, by up to 0.008 mT (more at once than a minute ever brings).
  fit_model_magnet(nullptr, nullptr), zero_again();
  const int away_before = fit_now().away_zeros;
  drift(0.4f), fit_model_magnet(nullptr, nullptr), fit_say("dock again=1.5"), fit_say("dock away=0.6"); // (the model takes its offsets up when it is given its magnet: left out, the drift came after the zeros, and the fit was 1.5 mm off, which is what this drift does with no zero)
  wait_for([&](const FitNow &f) { return f.away_zeros >= away_before + 2 && f.zeroed; });
  fit_say("dock away=0"), usleep(300000), wait_for([](const FitNow &f) { return f.zeroed; }); // (no more of them, and the last one through)
  const int away_taken = fit_now().away_zeros - away_before;
  const FitNow from_away = fit_there(PLACES[0]);
  snprintf(line, sizeof line, "the probe away while every sensor drifts: a zero by itself, and another (%d of them), and the fit in the glass's middle is then %.2f mm from where it is with no drift", away_taken, apart(from_away, clean[0]));
  check(away_taken >= 2 && from_away.valid && apart(from_away, clean[0]) < 0.5f, line);
  // ...and the probe ARRIVING while such a zero is being taken, and staying (seven seconds: the locator's own second
  // and third takes of a zero it finds a magnet in are within them): the zeros of before are put back each time, the
  // zero is not counted, and the probe is where it is. Kept, that zero would have most of the probe's field in it.
  drift(-0.4f), fit_model_magnet(nullptr, nullptr), zero_again();
  const int away_then = fit_now().away_zeros;
  fit_say("dock away=0.6");
  wait_for([](const FitNow &f) { return !f.zeroed; }); // (begun)
  usleep(150000), fit_say("dock away=0"), fit_model_magnet(PLACES[0], moment);
  usleep(7000000);
  const FitNow arrived = fit_now();
  fit_model_magnet(nullptr, nullptr), usleep(300000);
  snprintf(line, sizeof line, "the probe arriving while a zero by itself is being taken: the zeros of before are put back (%d such zeros kept), and the fit in the glass's middle is %.2f mm from where it is", fit_now().away_zeros - away_then, apart(arrived, clean[0]));
  check(arrived.valid && apart(arrived, clean[0]) < 0.5f && fit_now().away_zeros == away_then, line);
  fit_say("dock again=60"), zero_again(); // (as it comes; the zeros by itself stay off: "dock rezero=0", "dock away=0")
  // The zero kept from one start to the next (fit.cpp: start_zero; Kevin, 2026-12-20: it is as likely to be turned on
  // with the probe out of its holder as in it). A start's fresh zero held against the kept one: each case told.
  {
    Vec3 kept[tmag::N], dockf[tmag::N], on_glass[tmag::N], fresh[tmag::N];
    const float edge[3] = {-20, -88, 3}, lying[3] = {9000, 2500, 0}, mid[3] = {10, 5, 14};
    for (int n = 0; n < tmag::N; n++) {
      kept[n] = {0.2f * (float)((n * 5) % 7 - 3) / 3, 0.15f * (float)((n * 3) % 5 - 2) / 2, 0.1f * (float)((n * 7) % 9 - 4) / 4}; // each sensor's own offset
      dockf[n] = magFitDipoleField(PLACE[n], {edge[0], edge[1], edge[2]}, {3 * lying[0], 3 * lying[1], 3 * lying[2]}); // (three times the checks' magnet: the probe's own strength, 27,000 as the locator has it on the panel)
      on_glass[n] = magFitDipoleField(PLACE[n], {mid[0], mid[1], mid[2]}, {3 * moment[0], 3 * moment[1], 3 * moment[2]});
    }
    const Vec3 earth = {0.04f, -0.06f, 0.03f}; // held another way up than when the zero was kept
    const auto begun_with = [&](const Vec3 *more, float much) {
      for (int n = 0; n < tmag::N; n++) {
        const float drift = 0.02f * (float)((n * 5 + 3) % 9 - 4) / 4;
        fresh[n] = {kept[n].x + earth.x + drift + (more ? much * more[n].x : 0), kept[n].y + earth.y - drift + (more ? much * more[n].y : 0), kept[n].z + earth.z + drift + (more ? much * more[n].z : 0)};
      }
      return start_zero(fresh, kept, dockf, true);
    };
    const StartZero away = begun_with(nullptr, 0), docked = begun_with(dockf, 0.93f), lies_there = begun_with(on_glass, 1), half_in = begun_with(dockf, 0.4f);
    float left = 0; // the probe on the glass: the kept zero, moved by what all moved by, leaves the probe's own field in the readings to within 40 % of it, all of the rest one small field the same at every sensor (the earth's, as the thing is held now: what it is not known by, with a magnet there; a panel turned in the hand has as much)
    float its = 0;
    begun_with(on_glass, 1);
    for (int n = 0; n < tmag::N; n++) {
      const float x = fresh[n].x - kept[n].x - lies_there.common.x - on_glass[n].x, y = fresh[n].y - kept[n].y - lies_there.common.y - on_glass[n].y, z = fresh[n].z - kept[n].z - lies_there.common.z - on_glass[n].z;
      left += x * x + y * y + z * z, its += on_glass[n].x * on_glass[n].x + on_glass[n].y * on_glass[n].y + on_glass[n].z * on_glass[n].z;
    }
    for (int n = 0; n < tmag::N; n++) fresh[n] = {kept[n].x + dockf[n].x, kept[n].y + dockf[n].y, kept[n].z + dockf[n].z};
    const StartZero untaught = start_zero(fresh, kept, dockf, false);
    snprintf(line, sizeof line, "a start's zero against the kept one: the probe away (%d), in its holder (%d, %.2f of its field), on the glass (%d: the kept zero leaves its field in the readings to %.0f %%), half way into the holder (%d), in a holder not taught (%d)",
             away.what, docked.what, docked.holder, lies_there.what, 100 * sqrtf(left / its), half_in.what, untaught.what);
    check(away.what == 0 && docked.what == 1 && fabsf(docked.holder - 0.93f) < 0.05f && lies_there.what == 2 && left < 0.4f * 0.4f * its && half_in.what == 2 && untaught.what == 2, line);
  }
  // A holder so near the sensors that the locator FITS the probe lying in it (the one Kevin taught, 2026-12-20: 0.4 mT
  // at the nearest, fitted at the picture's edge, and the ball and the drum had no say while it lay there). It is told
  // by its field's shape: in its holder, and no pointer; zeroed there by itself; right again when taken up.
  {
    const float edge[3] = {-20, -88, 3}, lying[3] = {9000, 2500, 0}; // by the glass's edge, in the panel's plane
    fit_say("dock learn 0.02");
    wait_for([](const FitNow &f) { return f.docking >= 1 && f.docking <= 4; });
    wait_for([](const FitNow &f) { return f.docking == 3; });
    fit_model_magnet(edge, lying);
    f = wait_for([](const FitNow &f) { return f.docking >= 5; });
    const bool taught = f.docking == 5 && f.dock_taught;
    const float strong = f.dock_most_mt;
    fit_there(PLACES[0]); // used on the glass (the holder's field comes out of the zeros), and laid in its holder again
    const int fits_before = fit_now().fits;
    for (int k = 0; k < 400 && fit_holder_busy(); k++) usleep(10000); // (it was just in use on the glass: the readings come to rest first)
    const bool calm_before = !fit_holder_busy();
    fit_model_magnet(edge, lying);
    bool busy = false; // as it goes in, the ball's steps are not to count (fit_holder_busy): within a fifth of a second, and no longer a second and a half on
    for (int k = 0; k < 20 && !busy; k++) usleep(10000), busy = fit_holder_busy();
    f = wait_for([](const FitNow &f) { return f.in_holder; });
    // ...and as it goes in, the picture's edge nearest the holder bulges in, dark, and is flat again a second later
    static uint8_t over[FIT_W * FIT_H * 4];
    unsigned seen = ~0u;
    const auto dark = [&] { // the light's picture: how many of its pixels are the bulge's (wholly dark); -1 when any of them is not within 8 of the LEFT edge, half way down (the holder is beside x -20, y -88: the map puts that at pixel -3, 63)
      int count = 0, there = 0;
      seen = ~0u, fit_glow(over, &seen);
      for (int y = 0; y < FIT_H; y++)
        for (int x = 0; x < FIT_W; x++)
          if (const uint8_t *p = over + (y * FIT_W + x) * 4; p[3] == 255 && !p[0] && !p[1] && !p[2]) count++, there += x < 8 && y > 63 - 30 && y < 63 + 30;
      return count == there ? count : -1;
    };
    int bulged = 0;
    for (int k = 0; k < 12 && bulged <= 40; k++) usleep(50000), bulged = dark(); // (it begins 0.15 s after it is seen to lie there, and is deepest a quarter of a second on)
    usleep(1300000);
    const int flat = dark();
    check(calm_before && busy && !fit_holder_busy(), "a magnet moving by the panel (the probe going into its holder): the ball's steps are not counted from within a fifth of a second, and are again once it lies there");
    snprintf(line, sizeof line, "as the probe goes into its holder the picture's edge beside the holder bulges in (%d dark pixels, all by the left edge where the fit has it lying), and a second on it is flat again (%d)", bulged, flat);
    check(bulged > 40 && flat == 0, line);
    f = fit_now();
    snprintf(line, sizeof line, "a holder the locator fits the probe in (%.2f mT at the most; %d fits of it lying there): it is in its holder all the same, and no pointer", strong, f.fits - fits_before);
    check(taught && f.in_holder && !f.valid && !f.present && !f.tracking, line);
    const int zeros_strong = f.dock_zeros;
    fit_say("dock rezero=0.6");
    f = wait_for([&](const FitNow &f) { return f.dock_zeros > zeros_strong && f.zeroed; });
    fit_say("dock rezero=0");
    int moved = 0; // (the zero by itself is no move: in the second and a half after it nothing bulges)
    for (int k = 0; k < 30; k++) usleep(50000), moved += dark() != 0;
    f = fit_now();
    const bool quiet = !f.valid && !f.present && !f.tracking;
    const FitNow up = fit_there(PLACES[0]);
    snprintf(line, sizeof line, "...zeroed there by itself it shows nothing (and no bulge: %d of 30 looks had one), and taken up the fit in the glass's middle is %.2f mm off", moved, apart(up, clean[0]));
    check(quiet && !moved && up.valid && apart(up, clean[0]) < 1.0f, line);
    fit_say("dock forget"), fit_model_magnet(nullptr, nullptr), zero_again();
  }
  std::string table;
  if (FILE *t = fopen((std::string(dir) + "/tmag").c_str(), "r")) {
    for (char row[160]; fgets(row, sizeof row, t);) table += row;
    fclose(t);
  }
  char first[80], last_row[80];
  snprintf(first, sizeof first, "S1   pad %2d  %s  answers at 0x22", tmag::pad_of(tmag::SDA[0]), tmag::SDA[0].header);
  snprintf(last_row, sizeof last_row, "S16  pad %2d  %s  answers at", tmag::pad_of(tmag::SDA[15]), tmag::SDA[15].header);
  check(table.find("16 of 16") != std::string::npos && table.find(first) != std::string::npos && table.find(last_row) != std::string::npos && table.find("readings/s") != std::string::npos && tmag::pad_of(tmag::SDA[0]) == 3 && tmag::pad_of(tmag::SCL) == 1,
        "the table file lists the sixteen by pad, pin and address, with their readings a second");
  // the tilt sensor, read by the same thread between the TMAGs' rounds
  TiltNow tilted = fit_tilt();
  for (int ms = 0; ms < 3000 && !tilted.there; ms += 10) usleep(10000), tilted = fit_tilt();
  const bool upright = tilted.there && tilted.down[0] == 0 && tilted.down[1] == 1 && tilted.down[2] == 0 && !strcmp(tilted.chip, "MPU-6050 at 0x68");
  fit_say("tilt=6"), usleep(200000); // (told the chip lies half a turn round)
  const TiltNow turned = fit_tilt();
  thread_chip.there = false;
  for (int ms = 0; ms < 3000 && tilted.there; ms += 10) usleep(10000), tilted = fit_tilt();
  const bool went = !tilted.there;
  thread_chip.there = true;
  for (int ms = 0; ms < 3000 && !tilted.there; ms += 10) usleep(10000), tilted = fit_tilt();
  char tilt_line[200];
  snprintf(tilt_line, sizeof tilt_line, "the tilt sensor under the fit's thread: found (%s), down is down the picture; \"tilt=6\" turns it to %.0f %.0f %.0f; unplugged it is gone, plugged in it is back", turned.chip, turned.down[0], turned.down[1], turned.down[2]);
  check(upright && turned.down[1] == -1 && went && tilted.there, tilt_line);
  if (system((std::string("rm -rf ") + dir).c_str())) perror(dir);

  printf(failed ? "\n%d FAILED\n" : "\nAll of it passed.\n", failed);
  fflush(stdout);
  _exit(failed != 0); // (the fit's thread is not worth stopping)
}
