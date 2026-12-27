// The sixteen TMAG5273s (tmag.h) as the array Testolomew's locator reads: MagArray by name, with the members
// MagLocator.cpp uses of it and no others (Testolomew's src/magarray/MagArray.h says what each means). Found
// before Testolomew's own (the Makefile: -Ilocator).
//
// Why not Testolomew's MagArray.cpp itself: of its 3,200 lines the locator needs what is here. The rest walks a
// shared I2C bus, switches the sensors' supplies and watches the lines, none of which this board has (tmag.h reads
// the sixteen at once, each on a line of its own); it would take its own board's table whatever the include path
// says (a file's neighbours are found first); and its frame turn (magSensorToBoard) is not what these sixteen
// read (tmag.h: to_array, measured 2026-12-12), so fit.cpp hands the readings over already in the fit's frame.
//
// The levels, times and weights are Testolomew's: MagArrayConfig.h is its own file, as the Makefile copies it into
// magarray/ (less its board's pins, drivers and table). Two things here are Hubba's:
//  - the table: sixteen TMAG5273s, where tmag_pins.h has them;
//  - NOISE_MT, what one reading carries. The locator takes each sensor's noise from the array (noiseMt[]) and
//    measures it against a TMAG5273 of Testolomew's (MAG_WEIGHT_REFERENCE_MT, 0.011 mT: the mean of the two or
//    three conversions its bus brings in a frame; here a round is one conversion). By it the fit's acceptance is
//    judged (the "fit chi"), and by the ratio of the two every level of the locator's is scaled: the presence
//    lever, and its seen, faint and quiet, count a reading of these sensors as 0.011 / 0.019 of its mT.
#pragma once
#include "MagArrayConfig.h"
#include "Vec3.h"

#include <stdio.h>

#include "../tmag_pins.h"

#undef MAG_SENSOR_COUNT // (Testolomew's board's)
#define MAG_SENSOR_COUNT 16
static_assert(MAG_SENSOR_COUNT == tmag::N, "the locator's array is tmag_pins.h's sixteen");

// A row a sensor, as Testolomew's table has them. The place is the fit's (fit.cpp: seen from the front, so
// tmag_pins.h's x the other way; every part in z = 0). No pins, no address: tmag.h reads them. Turned 0 on the
// underside is the frame turn that changes nothing: the readings come turned already.
#define HUBBA_TMAG(n) {MAG_TMAG5273, -1, -1, -1, -1, 0, 0, -1, -tmag::PLACE[n][0], tmag::PLACE[n][1], 0.0f, 0.0f, true, 1.0f, true}
static const MagSensorPlace magSensorPlaces[MAG_SENSOR_COUNT] = {HUBBA_TMAG(0), HUBBA_TMAG(1), HUBBA_TMAG(2),  HUBBA_TMAG(3),  HUBBA_TMAG(4),  HUBBA_TMAG(5),  HUBBA_TMAG(6),  HUBBA_TMAG(7),
                                                                 HUBBA_TMAG(8), HUBBA_TMAG(9), HUBBA_TMAG(10), HUBBA_TMAG(11), HUBBA_TMAG(12), HUBBA_TMAG(13), HUBBA_TMAG(14), HUBBA_TMAG(15)};
#undef HUBBA_TMAG

enum MagSensorMode { MAG_SENSORS_TMAG, MAG_SENSORS_MMC, MAG_SENSORS_BOTH, MAG_SENSORS_FAR, MAG_SENSOR_MODE_COUNT }; // (Testolomew's names: the locator asks by them)
static const char *const magSensorModeNames[MAG_SENSOR_MODE_COUNT] = {"tmag", "mmc", "both", "far"};
inline Vec3 magSensorToBoard(Vec3 reading, float, bool, bool = true) { return reading; } // (the locator's orientation check asks for it: a console command, and nobody types here)

struct MagSensorState {
  bool ok; // it answers (all the locator asks of a sensor's state)
};

struct MagArray {
  static constexpr int N = MAG_SENSOR_COUNT;
  static constexpr float NOISE_MT = 0.019f; // a round's reading, each axis: x 0.0187, y 0.0189, z 0.0123 mT over 9,698 quiet rounds of the sixteen (2026-12-12)

  MagArray() {
    for (int i = 0; i < N; i++) position[i] = {magSensorPlaces[i].x, magSensorPlaces[i].y, magSensorPlaces[i].z}, gainTrim[i] = gainSaid[i] = {1, 1, 1}, noiseMt[i] = NOISE_MT;
    startBaseline(); // nothing is kept from one start to the next: the first rounds are the zero (keep the magnet away)
  }

  // A round from Hubba's reader (fit.cpp): each sensor's reading in the fit's frame, mT; who gave a new one; who answers.
  void round(const Vec3 *reading, uint16_t read, uint16_t there) {
    bool waiting = false; // a sensor that answers is still taking its zero
    for (int i = 0; i < N; i++) {
      sensors[i].ok = there >> i & 1;
      if (read >> i & 1) {
        raw[i] = reading[i];
        if (zeroLeft[i]) { // its zero: the mean of its next MAG_BASELINE_FRAMES readings. Each sensor its own count: one wired later takes its zero then
          if (zeroLeft[i] == MAG_BASELINE_FRAMES) zeroSum[i] = {0, 0, 0};
          zeroSum[i] = {zeroSum[i].x + raw[i].x, zeroSum[i].y + raw[i].y, zeroSum[i].z + raw[i].z};
          if (!--zeroLeft[i]) baseline[i] = {zeroSum[i].x / MAG_BASELINE_FRAMES, zeroSum[i].y / MAG_BASELINE_FRAMES, zeroSum[i].z / MAG_BASELINE_FRAMES};
        }
        field[i] = {raw[i].x - baseline[i].x, raw[i].y - baseline[i].y, raw[i].z - baseline[i].z};
      }
      fresh[i] = (read >> i & 1) && !zeroLeft[i]; // (to the locator a sensor without its zero has not been read: Testolomew's keeps such a one out of the fit, and here it is out of the presence too)
      waiting = waiting || (sensors[i].ok && zeroLeft[i]);
    }
    if (zeroing && !waiting) zeroing = false, baselineCount++; // (the locator then looks at the new zero: is a magnet in it?)
    frameCount++;
  }

  // ---- what the locator reads and asks ----
  int sensorCount() const { return N; }
  const MagSensorState &sensor(int i) const { return sensors[i]; }
  Vec3 position[N];         // where each sits, mm
  Vec3 raw[N], field[N];    // its latest reading as read, and less its zero, mT
  bool fresh[N] = {};       // it gave a new reading this round, and has its zero
  float noiseMt[N];         // a reading's noise (NOISE_MT)
  float weightCap = MAG_WEIGHT_CAP;
  uint32_t frameCount = 0;    // rounds
  uint32_t baselineCount = 0; // zeros of the whole array finished
  int sensorMode = MAG_SENSORS_TMAG; // Hall sensors alone. (So what the locator does only with MMCs in the fit is not live here: the ambient field, a fit by one sensor alone, the collapse watch, the idle gain)
  bool ignored(int) const { return false; }
  bool mmcIn() const { return false; }
  bool fitWorthy(int i) const { return fresh[i]; }
  bool usedInFit(int i) const { return fresh[i]; }
  // The MMC link's (no link here, so the locator's median of three rounds stays in front of every sensor)
  bool instant = false, linked[N] = {}, frameNewRound = false;
  uint32_t frameRoundUs = 0;
  // The zero. Ready: no zero of the whole array is under way (a sensor that came late takes its own while the others are fitted)
  bool baselineReady() const { return !zeroing; }
  bool baselineRestored = false; // never put back from a file: always taken
  Vec3 baselineOf(int i) const { return baseline[i]; }
  void startBaseline() { // every sensor takes its zero afresh (fit.h: "zero"; the locator's own retake of a zero with a magnet in it)
    zeroing = true;
    for (int i = 0; i < N; i++) zeroLeft[i] = MAG_BASELINE_FRAMES;
  }
  void setBaseline(int i, Vec3 zero) { // the locator's filter, following the drift every round: not while this sensor's zero is being taken
    if (!zeroLeft[i]) baseline[i] = zero;
  }
  void shiftBaseline(int i, Vec3 by) { baseline[i] = {baseline[i].x - by.x, baseline[i].y - by.y, baseline[i].z - by.z}; } // the audit: this much of a field was in its zero
  bool zeroProvisional[N] = {}; // (a zero taken beside saved ones: there are no saved ones)
  int provisionalCount() const { return 0; }
  void settleProvisionalZero(int, Vec3, bool) {}
  // The audit's word on a gain: sensor i reads this much too big on each axis. REPORTED, NOT APPLIED (2026-12-12):
  // Testolomew's MagArray divides the sensor's readings by it from then on, but the audit cannot tell a gain from a
  // place (its own notes: a sensor 1 mm off reads as a 16 % gain error), and the places in tmag_pins.h are from a
  // camera picture, good to a millimetre or two, S9's a guess: applied, a trim would bake the table's error into
  // the readings. So gainTrim stays 1, gainSaid keeps the last word for whoever looks, and the log has every one.
  // (The locator, which takes the trim for applied, divides its own smoothed copy of that sensor's reading by it
  // once: the next rounds' readings put that back. And it will say the same of the same sensor again, a few
  // minutes of near fits later.) When the table is measured: Testolomew's applyGainTrim has the three lines.
  Vec3 gainTrim[N], gainSaid[N];
  void applyGainTrim(int i, Vec3 by) {
    gainSaid[i] = by;
    fprintf(stderr, "fit: S%d reads %.2f %.2f %.2f of what the fit of the others expects (x y z, the fit's frame): reported, not applied\n", i + 1, by.x, by.y, by.z);
  }
  void frameWeights(const Vec3 *fields, float *out) const { // each sensor's weight in a round's fit, by Testolomew's rule (one type here: every one counts 1)
    for (int i = 0; i < N; i++) out[i] = magSensorFrameWeight(magSensorPlaces[i].type, sqrtf(fields[i].x * fields[i].x + fields[i].y * fields[i].y + fields[i].z * fields[i].z), weightCap);
  }
  // (the orientation check's: it reads the array by hand, in the part's own axes. Not asked for here)
  void service() {}
  Vec3 sensorFrameField(int i) const { return field[i]; }

private:
  MagSensorState sensors[N] = {};
  Vec3 baseline[N] = {}, zeroSum[N] = {};
  int zeroLeft[N] = {}; // readings still to go into this sensor's zero (0: it has one)
  bool zeroing = false; // a zero of the whole array is under way
};
// ponytail: no test for a reading at full scale (Testolomew leaves a part out of the frame at 0.95 of its 40 mT). This
// magnet (14,200 mT mm3) gives 16 mT on the glass right over a sensor; with one three times as strong, add it in round().
inline MagArray magArray;
