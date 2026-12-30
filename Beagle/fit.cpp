// The magnet fit, on a thread of its own, beside the panel.
//
// Imported, not rewritten: everything of Testolomew's here is compiled where it lies (Makefile:
// TESTOLOMEW). Nothing of Hubba's board layer is included here: Testolomew's names and Hubba's
// would clash (locator/Arduino.h).
//
// The readings come from one of two places.
//
// The sixteen TMAG5273s on the back of the panel, read by this thread itself (tmag.h: "tmag"),
// go through Testolomew's LOCATOR, whole (magfit/MagLocator.cpp; its MagLocator.h says what it does
// and why): a magnet's presence; the readings smoothed by their strength and by the probe's speed;
// each sensor's zero a filter that follows its drift and holds under a magnet, and audited, with
// its gain, against the fit of the others; the magnet's strength learned over places; the fit
// started from the track, held to that strength with the last near fit's lean to go by far out,
// and accepted by its misfit (as before), its bar, and its residuals against the sensors' own
// noise; and the tracker. What this file
// adds is the array the locator reads (locator/MagArray.h: tmag_round, below), the levers by
// Hubba's names (fit_say), and where the probe is on the picture.
//
// The eight MMC5603s of Testolomew's magnetometer board, as frames on a serial port, go through
// the simple fit that was here before the locator (fields_in): a round of readings, less a zero
// taken with the magnet away, into magFitSolveStep; once a good near fit has measured the
// magnet's strength, each fit is refined with the strength held.
#include "fit.h"

#include "MagLocator.h" // (first: it brings locator/Arduino.h, the time and the port Testolomew's code is given here)
#include "MagArray.h"   // (locator/MagArray.h: the sixteen as the locator's array)
#include "MMC56x3Codes.h"
#include "MagFit.h"
#include "MagTracker.h"
#include "SurfaceMap.h"
#include "MmcFrame.h"
#include "ProbeLeds.h" // (probeled/ProbeLeds.h: Testolomew's, copied by the Makefile with room for the picture's cells)
#include "tmag.h"
#include "tilt.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <sched.h>
#include <termios.h>
#include <unistd.h>

namespace {

// Where the eight MMC5603s sit, mm: copied from Testolomew's src/magarray/MagArrayConfig.h
// (the WigLEDmag's rows, channels 0 to 7, with MAG_MMC_BOARD_DX/DY/DZ at 0: the board by
// itself). That header cannot be compiled off its own board (it pulls in BoardPins.h, Wire.h
// and the sensor drivers), so these are a copy: if the board changes, change them here.
// Each part is on the top side turned 180 degrees: its (x, y, z) is the board's (-x, -y, z).
// (With "tmag" the places are the sixteen of tmag_pins.h instead, for the made-up sensors: tmag_begin.)
constexpr int MOST = 16;
int SENSORS = MMCBENCH_CHANNELS;
Vec3 PLACE[MOST] = {{-31.75f, 19.05f, 0.2f}, {-15.24f, 19.05f, 0.2f}, {15.24f, 19.05f, 0.2f}, {31.75f, 19.05f, 0.2f},
                    {-31.75f, -19.05f, 0.2f}, {-15.24f, -19.05f, 0.2f}, {15.24f, -19.05f, 0.2f}, {31.75f, -19.05f, 0.2f}};

// The serial board's fit: its limits, as Testolomew's src/magfit/MagLocator.h has them (the names there are MAGLOC_...).
constexpr float MAX_MISFIT = 0.40f;       // MAX_MISFIT: residual over signal, above which a fit is refused
constexpr float MAX_ERROR_MM = 30.0f;     // MAX_ERROR_MM: ...and the fit's own position bar
constexpr int REFINE_ITERATIONS = 8;      // REFINE_ITERATIONS
constexpr float FAST_MT = 2.0f;           // FAST_MT: the strongest reading at which the readings are not smoothed at all
// LEARN_MAX_MISFIT, LEARN_MIN_SENSORS, STRENGTH_MAX_ERROR_MM, LEARN_MAX_HEIGHT_MM: a fit this good, this near, by this
// many sensors, measures the strength. The misfit is 0.10 there, where a ring of such fits must also agree to a
// tenth; here there is no ring, and on the sixteen TMAGs (2026-12-12, the recorded passes) fits of 9 to 10 %
// said 12,000 to 22,000 of a magnet that the fits of 3 to 5 % all put at 4,700 to 6,400. So only those teach.
constexpr float LEARN_MAX_MISFIT = 0.06f;
constexpr int LEARN_MIN_SENSORS = 4;
constexpr float LEARN_SHARE = 0.02f; // each such fit moves the held strength this far toward its own (half a second of them and it is there)
constexpr float LEARN_MAX_ERROR_MM = 3.0f;
constexpr float LEARN_MAX_HEIGHT_MM = 30.0f;
constexpr int ZERO_ROUNDS = 50; // the zero: the mean of this many rounds (a second of them)

// The levers (fit_say: the Settings app's Magnets page sets them). The fit's thread reads them every round.
// PRESENT_MT: no sensor reads this much: there is no magnet. In mT as the sensors read it, for the serial board and for
// the sixteen alike. The locator has its own terms (a reading of these sensors counts 0.011 / 0.019 of its mT with it:
// locator/MagArray.h, NOISE_MT), so for the sixteen the lever is turned into those where it is handed over (tmag_round:
// LEVEL_PER_MT): the settings file, the desktop's Sensitivity and the tracking page's "presence" mean what they did.
// SMOOTH, QUICK, FLOOR_MM: the serial board's fit's alone. The locator smooths the sixteen's readings by its own rule
// (MagLocator.h: an eighth of a second at the weak end, none from 2 mT, and none while the probe moves: "rest jitter"), and
// has no floor: a fit under the glass is a fit unless its misfit, its bar or its chi refuses it.
std::atomic<float> PRESENT_MT{0.03f};
// No presence level under the sixteen's own noise. Testolomew's menu goes down to 0.005 (its MMCs are that quiet); these
// read 0.019 mT of noise a round, and with the level in it a magnet is "there" all the time. (2026-12-12: Kevin set it
// there and the pointer was dead for twenty minutes; with no pointer there was no way back to the setting.) The quiet
// recording of that day (9,698 rounds of the real sixteen) through the locator: a magnet "there" in 1,018 rounds at 0.015,
// in 16 at 0.018, in none from 0.019. So 0.025: that and a third over, for a warmer day.
constexpr float PRESENT_LEAST_TMAG = 0.025f;
bool sixteen; // the sixteen are what is read (tmag_begin), not the serial board
void set_present(float v) { PRESENT_MT = sixteen ? fmaxf(v, PRESENT_LEAST_TMAG) : v; }
// The least share a new round has in the readings the fit gets: 1 is all of it (no smoothing, the fit as it was).
// Less averages weak readings over rounds (0.1: some ten of them, a tenth of a second behind), and the share
// rises with the strongest reading to all of it at FAST_MT, MagLocator's way: a near magnet is followed at once.
std::atomic<float> SMOOTH{1.0f};
// ...and the same for the readings the FIT gets, which need not be the ones a magnet's presence is judged by: the
// presence wants the noise gone (a low lever is only safe on well averaged readings), the fit wants the readings
// new (averaged over sixteen rounds, the fit of a probe in the middle of the panel is a sixth of a second old;
// its scatter is the tracker's to take out). 0: the same readings for both, as it was.
std::atomic<float> QUICK{0.0f};
std::atomic<float> FLOOR_MM{0.0f}; // a fit lower than this is refused: the glass is in the way there (0: no floor)
// Where the probe is on the picture, and how high over the glass. The desktop's calibration makes these
// (desk/calibrate.py, handed over in the `fit` file); as they start, the picture's top is at the panel's
// left edge, nothing is calibrated, and the glass is 10 mm in front of the sensors.
std::atomic<float> MAP[6] = {0.0f, 0.8f, 67.0f, 0.8f, 0.0f, 79.5f}; // pixel x = M0 x + M1 y + M2, pixel y = M3 x + M4 y + M5
std::atomic<float> PLANE[3] = {10.0f, 0.0f, 0.0f};                  // the glass: z = P0 + P1 x + P2 y
// The sixteen's locator (Testolomew's: the one there is), and the probe over time: its tracker (locator.track; magfit/
// MagTracker.cpp), which the locator tells about every round. It is what the pointer and the light follow: a Kalman
// filter through the fits (one that cannot be right is left out, a gap of a few rounds is coasted through), the probe's
// point `tip` mm down the shaft from the magnet, the CURSOR on the glass either straight under that point or where the
// shaft points ("aim"), steadied by a "1 euro" filter whose pace falls off smoothly with the point's height over the
// glass, and held still at rest by a lock whose band is the scatter it measures itself. Every lever of it is
// Testolomew's, by its menu's names (TRACK, below); MagTracker.h says what each does and why.
MagLocator &locator = MagLocator::getInstance();
std::mutex levers_lock; // guards `locator` and `magArray`: the fit's thread holds it for its round, a lever while it is set
void track_defaults() {
  // Testolomew's own, but for three: no tip (the magnet itself; Testolomew's own probe's is 6.7 mm) and the cursor
  // straight under the point, as the pointer was before there was a tracker here: "aim" wants the probe's tip length,
  // which is the probe's to say.
  locator.tipOffsetMm = 0;
  magTrackInit(&locator.track, locator.boardZ, 0.0f);
  locator.track.cursorMode = MAGCURSOR_UNDER;
  // ...and the rest lock's band, 2 of its sigmas where Testolomew has 3. On the recorded session of 16:05 (a hundred
  // rounds a second of the real sensors, replayed, through the fit as it was before the locator): 3 held a resting
  // cursor to 0.09 pixel but ran 2.4 pixels, 57 ms, behind a moving one; 2 holds it to 0.21 and runs 0.2 pixel, 4 ms, behind.
  locator.track.restBandSigma = 2.0f;
  locator.fitMaxChi = MAGLOC_FIT_MAX_CHI, locator.steadyFit = false, locator.steadyIterations = MAGLOC_STEADY_ITERATIONS, locator.speedJitterK = MAGLOC_SPEED_JITTER_K; // the locator's own levers of that page
}
// A lever a program on the board sets by its name: the tracking's (TRACK, below) and the light's (GLOW, further down).
struct Lever {
  const char *name;
  enum { NUMBER, CHOICE, TOGGLE } kind;
  void *at; // a float, an int or a bool
  float lo, hi, step;
  const char *const *words;
};
const char *const OFF_ON_WORDS[] = {"off", "on"};
// "NAME=VALUE", "NAME=+", "NAME=-" (a step: a number stops at its ends, a choice goes round)
void lever_set(const Lever *table, size_t count, const char *line) {
  const char *eq = strchr(line, '=');
  if (!eq) return;
  const int way = !strcmp(eq + 1, "+") ? 1 : !strcmp(eq + 1, "-") ? -1 : 0;
  for (const Lever *l = table; l < table + count; l++) {
    if (strlen(l->name) != (size_t)(eq - line) || strncmp(l->name, line, eq - line)) continue;
    if (l->kind == Lever::NUMBER) {
      const float v = way ? roundf(*(float *)l->at / l->step + way) * l->step : (float)atof(eq + 1);
      *(float *)l->at = fminf(l->hi, fmaxf(l->lo, v));
    } else if (l->kind == Lever::CHOICE) {
      const int n = (int)l->hi + 1;
      int v = way ? (*(int *)l->at + way + n) % n : -1;
      for (int w = 0; w < n && !way; w++)
        if (!strcmp(eq + 1, l->words[w])) v = w;
      if (v >= 0) *(int *)l->at = v;
    } else *(bool *)l->at = way ? !*(bool *)l->at : !strcmp(eq + 1, "on");
  }
}
// "name=value # its least, its most, its step" or "name=value # every word it can be", a line a lever: the Settings app makes a slider of each
void lever_list(const Lever *table, size_t count, FILE *to) {
  for (const Lever *l = table; l < table + count; l++) {
    if (l->kind == Lever::NUMBER) fprintf(to, "%s=%g # %g %g %g\n", l->name, roundf(*(float *)l->at / l->step) * l->step, l->lo, l->hi, l->step);
    else {
      const char *const *words = l->kind == Lever::CHOICE ? l->words : OFF_ON_WORDS;
      fprintf(to, "%s=%s #", l->name, words[l->kind == Lever::CHOICE ? *(int *)l->at : (int)*(bool *)l->at]);
      for (int w = 0; w <= (l->kind == Lever::CHOICE ? (int)l->hi : 1); w++) fprintf(to, " %s", words[w]);
      fputc('\n', to);
    }
  }
}
const char *const CURSOR_WORDS[] = {"under", "aim"};
static_assert(sizeof(MagCursorMode) == sizeof(int), "the cursor's lever takes the tracker's mode for an int");
float presence_lever; // PRESENT_MT as the tracking page's "presence" (a plain number for the table; track_say and fit_track_list keep the two the same)
float surface_lever;  // ...and its "surface": the glass over the sensors at the middle, as the locator has it (boardZ). Set, it is the plane's (plane=); a map of taps keeps its own
const Lever TRACK[] = { // Testolomew's tracking page (src/apps/SettingsMenu.cpp; desk/testolomew.menu), its names, ranges and steps, less its 3D view's levers
    {"tracker_on", Lever::TOGGLE, &locator.track.enabled},
    {"cursor", Lever::CHOICE, &locator.track.cursorMode, 0, 1, 1, CURSOR_WORDS},
    {"surface", Lever::NUMBER, &surface_lever, 0.0f, 60.0f, 0.5f},
    {"tip", Lever::NUMBER, &locator.tipOffsetMm, 0.0f, 60.0f, 0.5f}, // (the locator's: it hands it to its tracker every round)
    {"reach", Lever::NUMBER, &locator.track.maxReachMm, 0.0f, 100.0f, 5.0f},
    {"accel", Lever::NUMBER, &locator.track.accelSigma, 250.0f, 20000.0f, 250.0f},
    {"rest_jitter", Lever::NUMBER, &locator.speedJitterK, 0.0f, 3.0f, 0.1f}, // how much of the fit's own bar is taken out of the speed the readings' smoothing follows
    {"smoothing", Lever::TOGGLE, &locator.track.smooth},
    {"cursor_hz", Lever::NUMBER, &locator.track.oneEuroMinCutoff, 0.1f, 5.0f, 0.1f},
    {"cursor_beta", Lever::NUMBER, &locator.track.oneEuroBeta, 0.0f, 2.0f, 0.02f},
    {"height_hz", Lever::NUMBER, &locator.track.heightMinCutoff, 0.1f, 5.0f, 0.1f},
    {"height_beta", Lever::NUMBER, &locator.track.heightBeta, 0.0f, 2.0f, 0.02f},
    {"hz_halved_at", Lever::NUMBER, &locator.track.hzHalfMm, 0.0f, 150.0f, 5.0f},
    {"beta_halved_at", Lever::NUMBER, &locator.track.betaHalfMm, 0.0f, 150.0f, 5.0f},
    {"rest_lock", Lever::TOGGLE, &locator.track.restLock},
    {"rest_band", Lever::NUMBER, &locator.track.restBandSigma, 1.0f, 6.0f, 0.5f},
    {"shaft_hz", Lever::NUMBER, &locator.track.shaftMinCutoff, 0.1f, 5.0f, 0.1f},
    {"shaft_beta", Lever::NUMBER, &locator.track.shaftBeta, 0.0f, 10.0f, 0.25f},
    {"floor", Lever::NUMBER, &locator.track.sigmaFloorMm, 0.1f, 3.0f, 0.1f},
    {"gate", Lever::NUMBER, &locator.track.gate, 2.0f, 8.0f, 0.5f},
    {"presence", Lever::NUMBER, &presence_lever, PRESENT_LEAST_TMAG, 0.20f, 0.005f}, // (Testolomew's goes down to 0.005: not on these sensors, PRESENT_LEAST_TMAG)
    {"fit_chi", Lever::NUMBER, &locator.fitMaxChi, 1.0f, 6.0f, 0.5f}, // the fit's acceptance: its residuals over the sensors' own errors
    {"far_hold", Lever::NUMBER, &locator.track.roughHoldS, 0.5f, 10.0f, 0.5f},
    {"fit_load", Lever::TOGGLE, &locator.steadyFit},                          // on: "steady", exactly fit_iters iterations every round; off: "burst", what each round costs
    {"fit_iters", Lever::NUMBER, &locator.steadyIterations, 2.0f, 16.0f, 1.0f},
};
void glass_set();
void track_say(const char *line) { // "NAME=VALUE", "NAME=+", "NAME=-", "defaults"
  std::lock_guard<std::mutex> held_lock(levers_lock);
  presence_lever = PRESENT_MT, surface_lever = locator.boardZ;
  if (!strcmp(line, "defaults")) track_defaults();
  else lever_set(TRACK, sizeof TRACK / sizeof *TRACK, line);
  if (presence_lever != PRESENT_MT) set_present(presence_lever);
  if (surface_lever != locator.boardZ) PLANE[0] = surface_lever, glass_set();
}
std::atomic<float> PINNED{0.0f}; // the magnet's strength, held at this and not learned (0: the serial board's fit learns it from the good near fits; the sixteen's is free)
std::atomic<bool> ask_zero{false}, ask_learn{false};
std::atomic<bool> ask_zero_away{false}; // ...and that zero is to be taken for the probe away, whatever the kept zero says ("zero away": dock_round)
int SEEN_BY = 1; // the serial board's fit: this many sensors must read the lever's field for a magnet to be there (2 for the sixteen while they had this fit, which check_tmag still sets them against)
// With no magnet there the zero follows the readings, a thousandth of the way a round (ten seconds): a
// TMAG's rest reading wanders by 0.003 mT in a minute, measured on 2026-12-12, and more as the panel warms.
constexpr float ZERO_FOLLOW = 0.001f;
std::atomic<int> log_rounds{0}; // "log N": the next N rounds of the TMAGs' readings go to the file tmag.log
// The serial board's fit: a magnet that seems to be there, fits nothing and does not move for this long is the zero gone
// wrong (taken with a magnet near, as at a start with the probe lying by the panel): a new zero is taken by itself.
// (For the sixteen the locator has its own way with readings no fit explains: held half a minute, then followed.)
// The sixteen: a magnet that IS fitted, but hangs still in the air for half a minute, is no probe in a hand either: one
// left lying by the panel, or the image of one that was near when the zero was taken and has gone since (2026-12-12:
// it held the pointer at one place, 26 mm over the glass, for as long as nobody was there). A new zero then, too.
// (Hubba's own rule, kept beside the locator: Testolomew holds every zero under a fit that two sensors make for as
// long as the fit lasts, and its boards keep a saved zero where Hubba takes one at every start.)
// STILL, since 2026-12-28: its place, taken a second at a time (PARK_WINDOW), has not been in two places further apart
// than twice the fit's own bar (PARK_BARS; PARK_STILL_MM, a millimetre, at the least) on any axis since it came to
// rest. A fit scatters by itself, the more the higher up: on the sensors made of numbers a wand that does not move at
// all has its second's means 0.75 mm apart at the most in 40 s when 15 mm up (the bar there 0.65), 1.3 mm at 30 mm (1.0),
// 5.8 mm at 60 mm (3.3): 1.2 to 1.7 bars. One swaying a millimetre either way at 30 mm: 2.8 mm, three bars.
// Until then it was 4 mm either way of where it first was, by the tracker's point (which is locked while a probe
// rests), and a HAND held it that still: a wand held over a game for half a minute ("hold it over the glass to pull")
// had a zero taken with all of its field in it. No pointer, then 2.4 mm off and lost again at the glass's middle,
// until a zero was asked for (check_tmag, "held in a hand"). Kevin that night: "still the zeroing is wonky".
// NOT OVER THE GLASS ABOVE PARK_OVER_MM (2026-12-30). 45 mm up and more the fit's own scatter is as large as a hand's
// sway, and a hand there was taken for an image (as it always was). That wand swaying a millimetre and a half for a
// minute, on the sensors made of numbers, twelve runs of their noise: never parked 20, 30 or 40 mm over the glass's
// middle; once at 45, four times at 50, eight at 60. So a magnet over the picture (PARK_EDGE_PX beyond its outline
// too) and more than PARK_OVER_MM above the sensors is not parked at all; one beside the thing is, at any height, as
// before. "park over=MM" (0: no such limit, as it was).
// COUNTED FROM THE SENSORS, the magnet's own height as the tracker has it, not from the glass (as first written, that
// night: 40 over the glass). The fit's scatter goes by how far the magnet is from the sensors, and those twelve runs
// had the glass 10 mm over them: his is 15.9, where 40 over the glass was the model's 46, and that parked once in
// twelve. 50 above the sensors is the model's 40 over its glass, and 34 over his.
// ponytail: an image, or a magnet on a stand, that high over the glass is then never taken (it reads 0.1 mT at the
// most there). If that shows: the tilt sensor (an image stays put in the thing's own frame when the thing is moved; a
// hand does not), or which way the moment points (an image's is the wand's turned over).
// "park=SECONDS" (0: never), "park still=MM" (the least).
std::atomic<float> PARK_S{30}, PARK_STILL_MM{1.0f}, PARK_OVER_MM{50};
constexpr float PARK_EDGE_PX = 12;
constexpr int PARK_WINDOW = 100; // rounds
constexpr float PARK_BARS = 2.0f;
constexpr float PARK_MM = 12.0f; // this far over the glass or more
constexpr int STUCK_ROUNDS = 300;   // three seconds of rounds
constexpr float STEADY_MT = 0.10f;  // no reading has moved this much: five times a TMAG's noise

std::mutex lock; // guards `shown`
FitNow shown;
std::string zero_trigger;

Vec3 zero[MOST], zero_sum[MOST];
int zero_left[MOST]; // rounds still to go into this sensor's zero (0: it has one). Each its own: a sensor wired later takes its zero then
bool zero_begun;
MagFitResult result;
float held; // the magnet's strength, once measured

uint64_t replay_us; // (a recording replayed, tools: its own time, set by the replayer, in the clock's place)
uint64_t now_us() { return replay_us ? replay_us : std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// The glass, for the locator: a height at the middle (its "surface", boardZ) and a MAP of how it runs elsewhere, not one
// plane (Testolomew's SurfaceMap, compiled where it lies; its notes of 2026-09-28, Kevin then: "the reported height seems
// to change across the surface"; here, 2026-12-12: "the z height doesn't read equally across the panel's surface"). The
// calibration's rests, the point's x y z on each cross, are its taps ("taps=0", then a "tap=X Y Z" each): a plane from
// three, a surface with a bow in it from six, held at its edge beyond the taps' box. It takes in a tilt, a bow, and the
// fit's own height bias, which is not the same over a sensor as between the rows. With fewer than three taps the plane
// of `plane=` stands (and the nominal level glass before any calibration), as the map of the panel's own four corners.
constexpr int MOST_TAPS = 16;
Vec3 taps[MOST_TAPS];
int tap_count, glass_terms; // ...and what the taps made: 0 nothing (the plane of "plane=" stands), 3 their plane, 6 a surface with a bow
void glass_set() { // (under levers_lock)
  bool mapped = surfaceMapFit(&locator.surfaceMap, taps, tap_count);
  // A surface with a bow in it only from taps that say something about the middle: along x and along y, each third
  // of the taps' stretch must hold a tap. (2026-12-12, live for a quarter of an hour: Kevin left the calibration
  // after six crosses, all six on the two rows of sensors. Six taps and six terms fit exactly, nothing held the
  // curve across between the rows, and the map had the glass at 14.0 mm in the middle of the panel for 9.5 on the
  // rows: a touch 4 mm up in the air there.) Without that, no map: the calibration's plane, which is the same taps.
  for (int axis = 0; axis < 2 && mapped && locator.surfaceMap.terms > 3; axis++) {
    float lo = 1e9f, hi = -1e9f;
    for (int n = 0; n < tap_count; n++) lo = fminf(lo, axis ? taps[n].y : taps[n].x), hi = fmaxf(hi, axis ? taps[n].y : taps[n].x);
    bool third[3] = {};
    for (int n = 0; n < tap_count; n++) third[std::min(2, (int)(3 * ((axis ? taps[n].y : taps[n].x) - lo) / fmaxf(hi - lo, 1e-3f)))] = true;
    mapped = third[0] && third[1] && third[2];
  }
  glass_terms = mapped ? locator.surfaceMap.terms : 0;
  if (!mapped) {
    Vec3 corner[4];
    for (int n = 0; n < 4; n++) corner[n].x = n & 1 ? 100.0f : -100.0f, corner[n].y = n & 2 ? 84.0f : -84.0f, corner[n].z = PLANE[0] + PLANE[1] * corner[n].x + PLANE[2] * corner[n].y;
    surfaceMapFit(&locator.surfaceMap, corner, 4);
  }
  locator.boardZ = surfaceMapCentreZ(&locator.surfaceMap);
}

// The glass, dense. The calibration's rests make a smooth bowl of what is not one: the fit reads the height low over each
// row of sensors and high between and beyond them, and where the tip lands ran from 2.6 mm under that bowl to 3 mm over
// it (2026-12-13: nine of Kevin's 58 landings made no press, with a touch at 2 mm). So the calibration has a second
// step, the tip slid over all of the glass, and what the bowl is off by, at a grid of points, is added to the surface
// the locator goes by (its surfaceAt: the tracker's height, and with it the touch and the light). Between the points it
// is the four around, each by its nearness; beyond the grid, its edge. It comes as the rests do, in the `fit` file:
//     grid=NX NY X0 Y0 STEP   a new one begun, beside the one in use: NX by NY points, the first at X0 Y0 mm, STEP apart
//     g=IY IX V V V ...       its row IY from point IX on, mm (lines stay short: `say` takes 80 letters, the file 200)
//     grid=on                 the new one in use, at one stroke: no round of the fit sees half of one
//     grid=0                  none
constexpr int GRID_MOST = 48;       // points a side at the most
constexpr float GRID_MOST_MM = 6;   // no point adds more than this, either way (a figure gone wrong is not a hole in the glass)
struct GlassGrid {
  int nx = 0, ny = 0;
  float x0 = 0, y0 = 0, step = 1, more[GRID_MOST][GRID_MOST] = {};
};
GlassGrid glass_grid, glass_coming; // the one in use (the locator's round reads it under levers_lock), and the one being handed over
float glass_more(float x, float y) {
  const GlassGrid &g = glass_grid;
  if (g.nx < 2 || g.ny < 2) return 0;
  const float fx = fminf(fmaxf((x - g.x0) / g.step, 0.0f), g.nx - 1.001f), fy = fminf(fmaxf((y - g.y0) / g.step, 0.0f), g.ny - 1.001f);
  const int ix = (int)fx, iy = (int)fy;
  const float ax = fx - ix, ay = fy - iy;
  return (1 - ay) * ((1 - ax) * g.more[iy][ix] + ax * g.more[iy][ix + 1]) + ay * ((1 - ax) * g.more[iy + 1][ix] + ax * g.more[iy + 1][ix + 1]);
}
const bool glass_asked = (locator.surfaceMore = glass_more, true); // (the locator's surfaceAt asks it from here on)
bool grid_say(const char *line) { // a line of the grid's, taken; any other, not
  std::lock_guard<std::mutex> held_lock(levers_lock);
  int nx, ny, iy, ix, used;
  float x0, y0, step;
  if (!strcmp(line, "grid=0")) glass_grid = GlassGrid{};
  else if (!strcmp(line, "grid=on")) glass_grid = glass_coming;
  else if (sscanf(line, "grid=%d %d %f %f %f", &nx, &ny, &x0, &y0, &step) == 5) {
    glass_coming = GlassGrid{};
    if (nx >= 2 && ny >= 2 && nx <= GRID_MOST && ny <= GRID_MOST && step > 0) glass_coming.nx = nx, glass_coming.ny = ny, glass_coming.x0 = x0, glass_coming.y0 = y0, glass_coming.step = step;
  } else if (sscanf(line, "g=%d %d%n", &iy, &ix, &used) == 2) {
    for (float v; iy >= 0 && iy < glass_coming.ny && ix >= 0 && ix < glass_coming.nx && sscanf(line += used, "%f%n", &v, &used) == 1; ix++)
      glass_coming.more[iy][ix] = fminf(fmaxf(v, -GRID_MOST_MM), GRID_MOST_MM);
  } else return false;
  return true;
}

void lean_in_picture(FitNow &now) { // lx, ly of mx, my: through the map's turning and mirroring, less its scale
  const float a = MAP[0], b = MAP[1], d = MAP[3], e = MAP[4], scale = sqrtf(fabsf(a * e - b * d));
  now.lx = scale > 0 ? (a * now.mx + b * now.my) / scale : 0, now.ly = scale > 0 ? (d * now.mx + e * now.my) / scale : 0;
}
// A round begins: what was shown, with the round counted.
FitNow round_begins(int sensors, int answering) {
  static uint64_t counted_at = now_us();
  static unsigned counted;
  FitNow now;
  {
    std::lock_guard<std::mutex> held_lock(lock);
    now = shown;
  }
  now.frames = true, now.rounds++, now.sensors = sensors, now.answering = answering;
  if (const uint64_t t = now_us(); t - counted_at >= 1000000) now.rounds_per_s = (now.rounds - counted) * 1e6f / (t - counted_at), counted = now.rounds, counted_at = t;
  return now;
}

// The serial board's fit. A round of readings in the fit's frame (mT), `use` saying which sensors have one.
void fields_in(Vec3 *field, bool *use) {
  FitNow now = round_begins(0, 0);
  const float present_mt = PRESENT_MT;
  if (ask_learn.exchange(false)) held = 0; // the next good near fits measure the strength again
  if (const bool asked = ask_zero.exchange(false); !zero_begun || asked || (!zero_trigger.empty() && !unlink(zero_trigger.c_str()))) { // at the start, and when asked for a new zero
    zero_begun = true;
    for (int n = 0; n < MOST; n++) zero_left[n] = ZERO_ROUNDS;
  }
  static bool was_present;
  float strongest = 0;
  int plain = 0, ready = 0, seen = 0; // sensors that read the magnet plainly; that have their zero; that read the lever's field (half of it once a magnet is there: MagLocator's PRESENT_LOW, so it does not flap at the edge)
  for (int n = 0; n < SENSORS; n++) {
    if (!use[n]) continue;
    if (zero_left[n] > 0) { // this one's zero is still being taken: the mean of its next rounds
      if (zero_left[n] == ZERO_ROUNDS) zero_sum[n] = {0, 0, 0};
      zero_sum[n].x += field[n].x, zero_sum[n].y += field[n].y, zero_sum[n].z += field[n].z;
      if (!--zero_left[n]) zero[n] = {zero_sum[n].x / ZERO_ROUNDS, zero_sum[n].y / ZERO_ROUNDS, zero_sum[n].z / ZERO_ROUNDS};
      use[n] = false;
      continue;
    }
    ready++;
    field[n] = {field[n].x - zero[n].x, field[n].y - zero[n].y, field[n].z - zero[n].z};
    if (!was_present) zero[n] = {zero[n].x + ZERO_FOLLOW * field[n].x, zero[n].y + ZERO_FOLLOW * field[n].y, zero[n].z + ZERO_FOLLOW * field[n].z};
    strongest = fmaxf(strongest, sqrtf(field[n].x * field[n].x + field[n].y * field[n].y + field[n].z * field[n].z));
  }
  // The smoothing (SMOOTH and QUICK above): each sensor's reading is its old one moved toward the new by a share:
  // `calm` for the readings the presence is judged by, `share` for the ones the fit gets.
  static Vec3 smooth[MOST], quick[MOST];
  static bool smoothed[MOST]; // (one that had no reading this round begins again)
  const float calm = fminf(1.0f, fmaxf(SMOOTH.load(), strongest / FAST_MT)), share = fmaxf(calm, fminf(1.0f, QUICK.load()));
  strongest = 0;
  for (int n = 0; n < SENSORS; n++) {
    if (!use[n]) {
      smoothed[n] = false;
      continue;
    }
    if (!smoothed[n]) smooth[n] = quick[n] = field[n], smoothed[n] = true;
    smooth[n] = {smooth[n].x + calm * (field[n].x - smooth[n].x), smooth[n].y + calm * (field[n].y - smooth[n].y), smooth[n].z + calm * (field[n].z - smooth[n].z)};
    quick[n] = {quick[n].x + share * (field[n].x - quick[n].x), quick[n].y + share * (field[n].y - quick[n].y), quick[n].z + share * (field[n].z - quick[n].z)};
    field[n] = quick[n];
    const float size = sqrtf(smooth[n].x * smooth[n].x + smooth[n].y * smooth[n].y + smooth[n].z * smooth[n].z);
    strongest = size > strongest ? size : strongest, plain += size > present_mt, seen += size >= (was_present ? 0.5f : 1.0f) * present_mt;
  }
  if (!ready) now.zeroed = false, now.present = now.valid = false, result = {};
  else {
    now.zeroed = true, now.present = was_present = seen >= SEEN_BY, now.valid = false;
    if (!now.present) result = {};
    else {
      const uint64_t t0 = now_us();
      // With enough sensors reading it plainly the readings pin the strength themselves: no
      // hint, and a good answer measures the magnet. With fewer, the held strength is the hint.
      const bool free_fit = plain >= LEARN_MIN_SENSORS;
      const float pinned = PINNED;
      if (pinned > 0) held = pinned; // (the calibration's: one magnet, measured at several places; a run of fits by one sensor does not move it)
      bool good = magFitSolveStep(PLACE, field, use, SENSORS, MAX_MISFIT, &result, 0, nullptr, free_fit ? 0.0f : held);
      if (result.coldStage == 0 && result.signal > 0 && result.strength > 0) {
        const float bar = sqrtf(result.sigma.x * result.sigma.x + result.sigma.y * result.sigma.y + result.sigma.z * result.sigma.z);
        if (pinned <= 0 && good && free_fit && result.residual / result.signal < LEARN_MAX_MISFIT && bar < LEARN_MAX_ERROR_MM && result.position.z < LEARN_MAX_HEIGHT_MM)
          held = held > 0 ? held + LEARN_SHARE * (result.strength - held) : result.strength;
        if (held > 0) good = magFitRefineKnownStrength(PLACE, field, use, SENSORS, MAX_MISFIT, held, &result, nullptr, nullptr, 0.0f, REFINE_ITERATIONS);
      }
      now.fit_us = now_us() - t0, now.fit_us_most = now.fit_us > now.fit_us_most ? now.fit_us : now.fit_us_most, now.fits++;
      if (result.coldStage == 0) { // (a cold start is still in its slices otherwise: the next round carries on)
        now.error_mm = sqrtf(result.sigma.x * result.sigma.x + result.sigma.y * result.sigma.y + result.sigma.z * result.sigma.z);
        now.valid = good && now.error_mm < MAX_ERROR_MM && result.position.z >= FLOOR_MM;
        now.x = result.position.x, now.y = result.position.y, now.z = result.position.z;
        now.strength = result.strength, now.misfit = result.signal > 0 ? result.residual / result.signal : 0;
        now.px = MAP[0] * now.x + MAP[1] * now.y + MAP[2], now.py = MAP[3] * now.x + MAP[4] * now.y + MAP[5]; // (the magnet as each round has it: no tracker here)
        now.height_mm = now.z - (PLANE[0] + PLANE[1] * now.x + PLANE[2] * now.y);
        now.mx = result.moment.x / result.strength, now.my = result.moment.y / result.strength, now.mz = result.moment.z / result.strength, lean_in_picture(now);
      }
    }
  }
  now.tracking = now.present && now.valid;
  static Vec3 stuck[MOST];
  static int stuck_rounds;
  if (now.present && !now.valid) {
    bool moved = !stuck_rounds;
    for (int n = 0; n < SENSORS && !moved; n++)
      moved = use[n] && (fabsf(field[n].x - stuck[n].x) > STEADY_MT || fabsf(field[n].y - stuck[n].y) > STEADY_MT || fabsf(field[n].z - stuck[n].z) > STEADY_MT);
    if (moved) memcpy(stuck, field, sizeof stuck), stuck_rounds = 1;
    else if (++stuck_rounds > STUCK_ROUNDS) ask_zero = true, stuck_rounds = 0;
  } else stuck_rounds = 0;
  now.presence = fminf(1.0f, fmaxf(0.0f, strongest / present_mt - 0.5f));
  now.held = held, now.present_mt = present_mt, now.smooth = SMOOTH, now.floor_mm = FLOOR_MM;
  std::lock_guard<std::mutex> held_lock(lock);
  shown = now;
}

// A round from the magnetometer board.
void round_in(const MmcRound &round) {
  Vec3 field[MOST];
  bool use[MOST];
  for (int n = 0; n < SENSORS; n++) {
    use[n] = (round.mask >> n & 1) && !mmcRoundAllZero(round.raw[n]);
    float x, y, z;
    mmc56x3DecodeBytes(round.raw[n], &x, &y, &z);
    field[n] = {-x, -y, z};
  }
  fields_in(field, use);
}

void on_core(int core) {
#ifdef __linux__
  if (core >= 0) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(core, &set);
    sched_setaffinity(0, sizeof set, &set);
  }
#else
  (void)core;
#endif
}

// ---- the sixteen TMAG5273s (tmag.h) ----
// The fit's frame for them: millimetres from the middle of the panel SEEN FROM THE FRONT, x to
// the right, y up, z out of the display toward the magnet (the solver looks only on that side
// of the sensors, which lie in z = 0 behind the panel). tmag_pins.h has the places and turns
// in its view of the back: that frame turned half round about y, so x and z change sign.
// (That view is the back's mirror image, as tmag_pins.h says, so this frame is the front's
// mirrored. Nothing here minds: the calibration's map takes it to the picture either way.)
tmag::Board tmag_board;
tmag::Model tmag_model;
// The tilt sensor's lines: the board's, or (anywhere else) none, unless a check puts a chip made of software there.
tilt::BoardPins tilt_pins(tmag_board);
tilt::Nothing tilt_nothing;
tilt::Pins *tilt_model = &tilt_nothing;
tilt::Now tilt_now;
bool tmag_real;
float model_offset[tmag::N][3]; // what each made-up sensor reads with no magnet, mT, its own axes

void model_field(int n, const Vec3 *magnet, Vec3 moment) { // into the made-up sensor n, as counts
  const Vec3 b = magnet ? magFitDipoleField(PLACE[n], *magnet, moment) : Vec3{0, 0, 0};
  const float back[3] = {-b.x, b.y, -b.z};
  float own[3];
  tmag::to_sensor(back, tmag::TURN[n], own);
  tmag::Model::Sensor &s = tmag_model.sensor[n];
  s.x = (int16_t)lroundf((own[0] + model_offset[n][0]) * 32768 / 40), s.y = (int16_t)lroundf((own[1] + model_offset[n][1]) * 32768 / 40);
  s.z = (int16_t)lroundf((own[2] + model_offset[n][2]) * 32768 / 40);
}

void write_table(const tmag::Array &array, const float last[tmag::N][3], int khz) {
  const char *dir = getenv("HUBBA_RUN");
  const std::string path = std::string(dir ? dir : "/run/hubba") + "/tmag";
  // Kept from one writing to the next: what each line was doing (a change goes on the list under the table,
  // with its time), and the counts a second ago (for readings and misses a second).
  static std::string was[tmag::N];
  static std::vector<std::pair<uint64_t, std::string>> changes;
  static uint64_t counted_at;
  static uint32_t fresh_was[tmag::N], missed_was[tmag::N];
  static int fresh_s[tmag::N], missed_s[tmag::N];
  const uint64_t now = now_us();
  if (now - counted_at >= 1000000) {
    for (int n = 0; n < tmag::N; n++) {
      fresh_s[n] = (int)lround((array.fresh_n[n] - fresh_was[n]) * 1e6 / (now - counted_at)), missed_s[n] = (int)lround((array.missed_n[n] - missed_was[n]) * 1e6 / (now - counted_at));
      fresh_was[n] = array.fresh_n[n], missed_was[n] = array.missed_n[n];
    }
    counted_at = now;
  }
  FILE *f = fopen((path + ".new").c_str(), "w");
  if (!f) return; // (no such folder: Hubba makes it, on the board)
  fprintf(f, "%d of %d TMAG5273 sensors answer (%s, clock %d kHz; the missing are looked for %s). Field in mT, each in its own axes.\n", __builtin_popcount(array.there),
          tmag::N, tmag_real ? "on the board's pins" : "made of software", khz, array.there == tmag::ALL ? "once a second" : "ten times a second");
  if (array.clock_high || array.clock_low)
    fprintf(f, "THE CLOCK (pad %d, %s) STAYS %s WHEN DRIVEN %s: joined to %s. No sensor can answer.\n", tmag::pad_of(tmag::SCL), tmag::SCL.header, array.clock_high ? "HIGH" : "LOW",
            array.clock_high ? "LOW" : "HIGH", array.clock_high ? "3V3 or 5 V" : "ground");
  for (int n = 0; n < tmag::N; n++) {
    const bool there = array.there >> n & 1;
    char words[200] = "answers";
    if (!there) array.describe(n, words, sizeof words);
    if (was[n] != words) {
      if (!was[n].empty()) changes.push_back({now, "S" + std::to_string(n + 1) + " " + (there ? "ANSWERS" : std::string(was[n] == "answers" ? "NO LONGER ANSWERS: " : "still no answer, now: ") + words) + "   (before: " + was[n] + ")"});
      if (changes.size() > 12) changes.erase(changes.begin());
      was[n] = words;
    }
    fprintf(f, "S%-2d  pad %2d  %s  ", n + 1, tmag::pad_of(tmag::SDA[n]), tmag::SDA[n].header);
    if (there)
      fprintf(f, "answers at 0x%02X  x %8.3f  y %8.3f  z %8.3f  |B| %7.3f   %3d readings/s, %d missed/s, found %u time%s\n", array.address[n], last[n][0], last[n][1], last[n][2],
              sqrtf(last[n][0] * last[n][0] + last[n][1] * last[n][1] + last[n][2] * last[n][2]), fresh_s[n], missed_s[n], array.found_n[n], array.found_n[n] == 1 ? "" : "s");
    else fprintf(f, "NO: %s%s\n", words, array.found_n[n] ? "  (it has answered before)" : "");
  }
  if (!changes.empty()) fprintf(f, "\nchanges, the newest first:\n");
  for (size_t k = changes.size(); k--;) fprintf(f, "%5llu s ago  %s\n", (unsigned long long)((now - changes[k].first) / 1000000), changes[k].second.c_str());
  fclose(f);
  rename((path + ".new").c_str(), path.c_str());
}

// ---- the probe's light ----
// Testolomew's cursor on the breadboard's LEDs (probeled/ProbeLeds.cpp, compiled as it is but for room for more
// LEDs), with the picture as the breadboard: a "hole" is CELL x CELL pixels (2.5 mm, as a breadboard's holes
// are 2.54 apart), the rows run down the picture. Every pixel its own LED took 2.4 ms a round on the board
// (2026-12-12); the cells a quarter of it. The fit's thread renders it each round; desk.h lays it over the
// X screen in place of the arrow.
constexpr int CELL = 2, GW = (FIT_W + CELL - 1) / CELL, GH = (FIT_H + CELL - 1) / CELL;
constexpr float PIXEL_MM = 1.25f, ROW_MM = 2.54f; // the panel's pitch; a breadboard row, the renderer's unit along
static_assert(GW * GH <= PROBELED_MAX, "the Makefile's copy of ProbeLeds.h has room for fewer cells than the picture has");
LedLayout glow_layout;
ProbeLedFrame glow_frame;
ProbeLedStyle glow_style;
bool glow_on = true;
std::mutex glow_lock;         // guards the four above and the three below
uint8_t glow_cells[GW * GH * 4]; // each cell: red, green, blue as picture values, and how much of it (what desk.h takes is these as pixels with the sparkles over them: fit_glow)
std::atomic<unsigned> glow_version; // counts the rounds in which a cell changed
bool glow_lit;

// ---- The sparkles: Hubba's own, about a pixel each ----
// Testolomew's renderer flashes whole cells of its grid, here two pixels by two, every one to the same brightness, in
// the same near-white, for the light's one fade. Kevin, 2026-12-13: "make sparkles more random with a gaussian
// distribution. Make the size (right now they're all 4 pixels and they should be roughly 1), brightness, tint, fade
// times, falloff all be randomly assigned within some range and make a submenu to change those. default to 1-4 (mostly
// 1 and bright)". So the renderer is told no sparkle (glow_round), and these are laid over its cells where the cells
// become pixels. WHERE and HOW OFTEN one is born stays the renderer's rule (any cell of the glow, three in a hundred of
// them a round at sparkle 1, more by what "sparkle by" names), so "sparkle", "sparkle by" and "speed scale" mean what
// they did; it lands on one of that cell's pixels. WHAT each one is, is drawn at its birth: for each of five things one
// lever says what most are and another what the fewest are, and the draw is one side of a bell from the first toward
// the second (either may be the larger: most at 1 pixel and the fewest at 4, most at full brightness and the fewest at
// three tenths).
struct SparkRange {
  float most, fewest;
};
SparkRange spark_size, spark_bright, spark_tint, spark_fade, spark_falloff; // pixels across; of the light's "bright"; how much of a hue of its own is in its white; seconds to fall to 1/e; the power its light falls off by, out from its middle (glow_defaults has the values)
constexpr float SPARK_BELL = 2.5f; // the fewest are this many of the bell's widths from the most: one draw in eighty is that far out, and is taken for it
constexpr int SPARKS = 4096, SPARK_ACROSS_MOST = 6; // alive at once at the most (the bound on this work and on its light: were each one pixel, a fifth of the panel); the widest one
struct Spark {
  uint8_t x, y, across, r, g, b; // its middle pixel; how many pixels across; its colour (linear light)
  uint8_t fall[13];              // its light so far from its middle, of 255, by the pixels across times themselves plus the pixels down times themselves: worked out once, at its birth
  float level, rate, falloff;    // how bright its middle is now, linear, of 1; one over its fade's seconds; the power fall[] was made by
};
static_assert(SPARK_ACROSS_MOST <= 6, "fall[] holds a sparkle's light to 3.5 pixels from its middle and no further");
Spark sparks[SPARKS];
int spark_count;
std::minstd_rand spark_dice;
// One draw. `whole`: in whole steps from `most`, each as wide a share of the way as any other (1 to 4: six in ten are
// 1, three are 2, one is 3, one in eighty 4).
float spark_draw(const SparkRange &of, bool whole = false) {
  static std::normal_distribution<float> bell;
  const float part = fminf(1.0f, fabsf(bell(spark_dice)) / SPARK_BELL), span = of.fewest - of.most;
  return of.most + (whole ? copysignf(floorf(fabsf(span) * part), span) : span * part);
}
void spark_born(int x, int y, float peak) { // at that pixel, the light's "bright" being `peak`; none when there are SPARKS of them
  if (spark_count == SPARKS) return;
  Spark &s = sparks[spark_count++];
  s.x = (uint8_t)x, s.y = (uint8_t)y, s.across = (uint8_t)fminf(fmaxf(spark_draw(spark_size, true), 1), SPARK_ACROSS_MOST);
  s.level = peak * spark_draw(spark_bright), s.rate = 1 / fmaxf(spark_draw(spark_fade), 0.01f), s.falloff = spark_draw(spark_falloff);
  s.fall[0] = 255;
  for (int d2 = 1; d2 < 13 && s.across > 1; d2++) {
    const float out = sqrtf((float)d2) / (s.across / 2.0f + 0.5f);
    s.fall[d2] = out >= 1 ? 0 : (uint8_t)(255 * powf(1 - out, s.falloff) + 0.5f);
  }
  const float tint = spark_draw(spark_tint);
  uint8_t hue[3];
  probeLedHue((float)(spark_dice() % 360), 1.0f, hue, hue + 1, hue + 2);
  s.r = (uint8_t)(255 - tint * (255 - hue[0])), s.g = (uint8_t)(255 - tint * (255 - hue[1])), s.b = (uint8_t)(255 - tint * (255 - hue[2]));
}
// Each dt seconds on; the ones gone dark, gone. (Not expf, nor a power and a root for every pixel of every one at every
// round, as it first was: with 4096 of them alive that was 5 ms of the board's round. A round's fading is a few
// hundredths of a fade, where this fraction is expf to four places; over a long gap it only fades a little slower.)
void sparks_fade(float dt) {
  for (int n = 0; n < spark_count;) {
    const float x = dt * sparks[n].rate;
    sparks[n].level /= 1 + x + 0.5f * x * x;
    if (sparks[n].level < 0.004f) sparks[n] = sparks[--spark_count];
    else n++;
  }
}
// Each over the light's picture (FIT_W by FIT_H: red, green, blue as picture values, and how much of it), wherever it
// is the brighter of the two. One across is its middle pixel alone; a wider one falls off from the middle to nothing
// half a pixel past its edge.
void sparks_over(uint8_t *rgba, const uint8_t curve[256]) {
  for (const Spark *s = sparks; s < sparks + spark_count; s++)
    for (int reach = s->across / 2, dy = -reach; dy <= reach; dy++)
      for (int dx = -reach; dx <= reach; dx++) {
        const int x = s->x + dx, y = s->y + dy, d2 = dx * dx + dy * dy;
        if (x < 0 || y < 0 || x >= FIT_W || y >= FIT_H || d2 > 12 || !s->fall[d2]) continue;
        const uint8_t much = curve[(int)(fminf(s->level * s->fall[d2] * (1 / 255.0f), 1.0f) * 255 + 0.5f)];
        if (uint8_t *p = rgba + (y * FIT_W + x) * 4; much && much >= p[3]) p[0] = curve[s->r], p[1] = curve[s->g], p[2] = curve[s->b], p[3] = much;
      }
}
const uint8_t *glow_curve() { // a linear light as the picture value that shows it (the panel's gamma, near enough: 2.2)
  static uint8_t curve[256];
  static const bool made = [] {
    for (int v = 0; v < 256; v++) curve[v] = (uint8_t)(255 * powf(v / 255.0f, 1 / 2.2f) + 0.5f);
    return true;
  }();
  return (void)made, curve;
}

float glow_speed = 1; // how many times the probe's own speed the light is told (the lever "speed_scale"): everything of it that goes by speed, the spot's width, the brightness and the sparkle, comes that much sooner. Kevin, 2026-12-13: "a speed setting in the sparkle and spot by menus that controls the scaling"
void glow_defaults() {
  probeLedDefaultStyle(&glow_style); // Testolomew's own: the height scheme, a comet by speed, a ring at a touch
  // Two that differ, for a cursor over a picture and not on dark LEDs: the scheme's colour at the glass too (white there
  // is not seen on a white window), and a spot of one hole with its neighbours faint (a fifth of that is one cell alone).
  glow_style.onBoard = PROBELED_ONBOARD_COLOR, glow_style.spot = 1.0f;
  spark_size = {1, 4}, spark_bright = {1, 0.3f}, spark_tint = {0.25f, 1}, spark_fade = {0.15f, 0.6f}, spark_falloff = {1, 3}; // (Kevin's "1-4 (mostly 1 and bright)"; the tint and the fade begin at what the renderer's sparkles had)
}
void glow_begin() {
  for (int y = 0; y < GH; y++)
    for (int x = 0; x < GW; x++) {
      const int i = glow_layout.count++;
      glow_layout.along[i] = 1 + (y * CELL + (CELL - 1) / 2.0f) * PIXEL_MM / ROW_MM, glow_layout.acrossMm[i] = (x * CELL + (CELL - 1) / 2.0f - (FIT_W - 1) / 2.0f) * PIXEL_MM;
      glow_layout.kind[i] = PROBELED_HOLE, glow_layout.row[i] = 0, glow_layout.hole[i] = 0;
    }
  glow_defaults(), probeLedClear(&glow_frame, glow_layout.count);
}
// The light's work is bounded: it is done in the fit's own thread, between two rounds of the sensors 10 ms apart, and
// with the spot as wide as the levers now let it be (the Makefile's limits, 2026-12-13) one round of it is every cell
// of the panel some ten times over: 12 ms on the board with every lever at its end and the wand at 1.5 m/s, 5 ms with
// "spot by speed" alone at 40 (probe/glowcost.cpp; 0.8 to 1.8 ms with Kevin's own values that day). So a round that
// took GLOW_SHARE_MS or more is followed by as many rounds without one as it took of those, nine at the most: the light
// then moves 33 or 20 times a second and not 100, and takes a quarter of this thread at the most. Under that, as ever.
constexpr float GLOW_SHARE_MS = 2.5f;
constexpr int glow_rest(float took_ms) { return took_ms < GLOW_SHARE_MS ? 0 : took_ms >= 9 * GLOW_SHARE_MS ? 9 : (int)(took_ms / GLOW_SHARE_MS); }
static_assert(glow_rest(0.8f) == 0 && glow_rest(1.8f) == 0 && glow_rest(2.5f) == 1 && glow_rest(5.4f) == 2 && glow_rest(12.4f) == 4 && glow_rest(1000) == 9, "the light's rest after a long round");
// One round of it: the cursor from the fit as it is now, dt seconds after the last.
void glow_round(float dt) {
  static int rest;     // the rounds still to go without the light's work
  static float owed_s; // ...and the time they were, which the next one that is done is told
  if (rest > 0) {
    rest--, owed_s += dt;
    return;
  }
  dt += owed_s, owed_s = 0;
  const auto began = std::chrono::steady_clock::now();
  const uint8_t *const curve = glow_curve();
  ProbeLedInput in = {};
  const auto at_pixel = [](Vec3 p, float *along, float *across) { // the fit's x, y -> the renderer's rows down the picture and millimetres across it
    const float px = MAP[0] * p.x + MAP[1] * p.y + MAP[2], py = MAP[3] * p.x + MAP[4] * p.y + MAP[5];
    *along = 1 + py * PIXEL_MM / ROW_MM, *across = (px - (FIT_W - 1) / 2.0f) * PIXEL_MM;
  };
  const FitNow f = fit_now();
  std::lock_guard<std::mutex> held_lock(glow_lock);
  {
    std::lock_guard<std::mutex> track_lock(levers_lock);
    if (glow_on && f.frames && !f.in_holder && locator.track.state != MAGTRACK_NONE) { // the tracker's states are the renderer's own (lying in its holder the probe has no light: the locator tracks it there all the same; Kevin, 2026-12-20: "it still keeps a cursor there when it's in the holder")
      in.state = locator.track.state == MAGTRACK_TRACKING ? PROBELED_TRACKING : locator.track.state == MAGTRACK_COASTING ? PROBELED_COASTING : PROBELED_ROUGH;
      in.confidence = 1, in.presence = f.presence;
      at_pixel(locator.track.cursor, &in.along, &in.acrossMm);
      in.sigmaAcrossMm = locator.track.cursorSigmaMm, in.sigmaRows = in.sigmaAcrossMm / ROW_MM;
      in.heightMm = fmaxf(locator.track.heightMm, 0.0f), in.tiltDeg = locator.track.tiltDeg;
      in.aimDeg = atan2f(MAP[0] * locator.track.shaft.x + MAP[1] * locator.track.shaft.y, MAP[3] * locator.track.shaft.x + MAP[4] * locator.track.shaft.y) * 57.29578f; // which way it leans, round the picture
      in.speedMmS = glow_speed * hypotf(locator.track.velocity.x, locator.track.velocity.y);
      if (locator.track.cursorMode == MAGCURSOR_POINTED && locator.track.reachMm > 1) in.haveUnder = true, at_pixel(locator.track.tip, &in.underAlong, &in.underAcrossMm); // the cursor is where the probe points: the point itself is elsewhere (the tail runs back to it)
    }
  }
  if (in.state == PROBELED_NONE && !glow_lit) return; // dark, and nothing to light: no work (it was half a millisecond a round, a twentieth of this core, with nobody at the panel)
  ProbeLedStyle style = glow_style;
  style.sparkle = 0; // (the sparkles are Hubba's own, below)
  probeLedRender(&glow_layout, &in, &style, dt, &glow_frame);
  bool lit = false, changed = false;
  int glowing = 0; // the cells a sparkle may be born in (the renderer's own rule: lit at all)
  for (int i = 0; i < glow_layout.count; i++) {
    glowing += glow_frame.target[i] >= 0.02f;
    float level;
    uint8_t r, g, b;
    probeLedShown(&glow_frame, i, &level, &r, &g, &b);
    const uint8_t cell[4] = {curve[r], curve[g], curve[b], level < 0.004f ? (uint8_t)0 : curve[level >= 1 ? 255 : (int)(level * 255 + 0.5f)]};
    lit |= cell[3] != 0, changed |= memcmp(glow_cells + 4 * i, cell, cell[3] ? 4 : 0) || glow_cells[4 * i + 3] != cell[3];
    memcpy(glow_cells + 4 * i, cell, 4);
  }
  const bool sparks_were = spark_count > 0;
  sparks_fade(dt);
  if (glow_style.sparkle > 0 && in.state != PROBELED_NONE && glowing) { // the renderer's own odds, of a cell of the glow, a round
    const int by = glow_style.sparkleBy; // (its dataOf, which it keeps to itself)
    const float data = by == PROBELED_DATA_SURE ? 1 - in.confidence : by == PROBELED_DATA_HEIGHT ? in.heightMm / glow_style.liftFullMm : by == PROBELED_DATA_TILT ? in.tiltDeg / PROBELED_TILT_FULL_DEG : by == PROBELED_DATA_SPEED ? in.speedMmS / PROBELED_SPEED_FULL_MM_S : 0;
    const float odds = fminf(1.0f, glow_style.sparkle * (by == PROBELED_DATA_NONE ? 1.0f : PROBELED_SPARKLE_FLOOR + (1 - PROBELED_SPARKLE_FLOOR) * fminf(1.0f, fmaxf(0.0f, data))) * 0.03f);
    // No more of them than there is room for, and those from all over the glow: when more would be born than SPARKS
    // holds, every cell's odds are less by as much, and the cells are gone through from another one every round. (At
    // the full odds and in the cells' own order the ones born were all from the picture's top rows; in a fixed stride
    // through the cells they stood in slanting lines. Both seen in pictures of sparkle 30 with every lever at its
    // end, 2026-12-13.)
    const float wanted = glowing * odds, room = SPARKS - spark_count;
    const unsigned chance = (unsigned)(odds * (wanted > room ? room / wanted : 1.0f) * (float)spark_dice.max());
    const int first = (int)(spark_dice() % glow_layout.count);
    for (int part = 0; part < 2; part++) // (from `first` to the end, then from the beginning to it)
      for (int i = part ? 0 : first, end = part ? first : glow_layout.count; i < end && spark_count < SPARKS; i++)
        if (glow_frame.target[i] >= 0.02f && spark_dice() < chance) {
          const unsigned dice = spark_dice();
          spark_born(std::min(FIT_W - 1, i % GW * CELL + (int)(dice % CELL)), std::min(FIT_H - 1, i / GW * CELL + (int)(dice / CELL % CELL)), glow_style.peak);
        }
  }
  if (changed || spark_count || sparks_were) glow_version++; // (sparks_were: the picture without the last of them)
  glow_lit = lit || spark_count; // (the sparkles outlive the probe by their fades: the rounds go on until the last is dark)
  rest = glow_rest(std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count());
}

// The light's levers: Testolomew's, by its menu's names, ranges and steps (src/apps/SettingsMenu.cpp, the LEDs and
// colours pages), and `on`, which is Hubba's.
float glow_boost = 1; // the light over the screen's own brightness (the lever "boost": desk.h lays the light over the picture by it)
const Lever GLOW[] = {
    {"on", Lever::TOGGLE, &glow_on},
    {"scheme", Lever::CHOICE, &glow_style.scheme, 0, PROBELED_SCHEME_COUNT - 1, 1, probeLedSchemeNames},
    {"bright", Lever::NUMBER, &glow_style.peak, 0.05f, 1.0f, 0.05f},
    {"boost", Lever::NUMBER, &glow_boost, 1.0f, 8.0f, 0.5f}, // Hubba's own (desk.h): how many times the screen's white the light may be; the panel's own brightness is the ceiling
    {"spot", Lever::NUMBER, &glow_style.spot, 0.1f, 4.0f, 0.025f}, // (in fortieths since 2026-12-13, Testolomew's own being tenths. Kevin: "at 0.1 a lot of the effects don't seem to apply well, but 0.2 is too big")
    {"spot_by_height", Lever::NUMBER, &glow_style.spotByHeight, 0.0f, 40.0f, 0.1f}, // (to 40, and the next: Testolomew's stop at 4. The spot itself may be four times as wide as Testolomew's widest: the Makefile, at the copy)
    {"spot_by_speed", Lever::NUMBER, &glow_style.spotBySpeed, 0.0f, 40.0f, 0.1f},
    {"speed_scale", Lever::NUMBER, &glow_speed, 0.1f, 20.0f, 0.1f}, // Hubba's own: glow_speed, above
    {"error_width", Lever::NUMBER, &glow_style.errorWidth, 0.0f, 3.0f, 0.1f},
    {"falloff", Lever::NUMBER, &glow_style.falloff, 0.3f, 3.0f, 0.1f},
    {"full_peak", Lever::TOGGLE, &glow_style.fullPeak},
    {"bloom", Lever::NUMBER, &glow_style.bloom, 0.0f, 1.0f, 0.1f},
    {"sparkle", Lever::NUMBER, &glow_style.sparkle, 0.0f, 30.0f, 0.1f}, // (to 30: Testolomew's stops at 1, where three in a hundred of the lit LEDs twinkle at a frame. At 30 nine in ten do; at 33 the renderer's odds would be past what its number holds)
    {"pulse", Lever::NUMBER, &glow_style.pulse, 0.0f, 1.0f, 0.1f},
    {"fade", Lever::NUMBER, &glow_style.decayS, 0.05f, 2.0f, 0.05f},
    {"touch_ring", Lever::TOGGLE, &glow_style.touchRing},
    {"ring_repeat", Lever::TOGGLE, &glow_style.ringRepeat},
    {"turns", Lever::NUMBER, &glow_style.hueTurns, 0.1f, 4.0f, 0.05f},
    {"hue_start", Lever::NUMBER, &glow_style.hueStartDeg, 0.0f, 355.0f, 5.0f},
    {"height_scale", Lever::NUMBER, &glow_style.liftFullMm, 5.0f, 150.0f, 1.0f},
    {"on_board", Lever::CHOICE, &glow_style.onBoard, 0, PROBELED_ONBOARD_COUNT - 1, 1, probeLedOnBoardNames},
    {"color_from", Lever::NUMBER, &glow_style.colourByMm, 0.0f, 100.0f, 0.5f},
    {"bright_by", Lever::CHOICE, &glow_style.brightBy, 0, PROBELED_DATA_COUNT - 1, 1, probeLedDataNames},
    {"bright_amount", Lever::NUMBER, &glow_style.brightAmount, -1.0f, 1.0f, 0.05f},
    {"sparkle_by", Lever::CHOICE, &glow_style.sparkleBy, 0, PROBELED_DATA_COUNT - 1, 1, probeLedDataNames},
    // Hubba's own sparkles ("The sparkles", above): of each thing, what most of them are, and "_to", what the fewest are
    {"sparkle_size", Lever::NUMBER, &spark_size.most, 1.0f, SPARK_ACROSS_MOST, 1.0f},
    {"sparkle_size_to", Lever::NUMBER, &spark_size.fewest, 1.0f, SPARK_ACROSS_MOST, 1.0f},
    {"sparkle_bright", Lever::NUMBER, &spark_bright.most, 0.05f, 1.0f, 0.05f}, // (of the light's "bright": never over it)
    {"sparkle_bright_to", Lever::NUMBER, &spark_bright.fewest, 0.05f, 1.0f, 0.05f},
    {"sparkle_tint", Lever::NUMBER, &spark_tint.most, 0.0f, 1.0f, 0.05f},
    {"sparkle_tint_to", Lever::NUMBER, &spark_tint.fewest, 0.0f, 1.0f, 0.05f},
    {"sparkle_fade", Lever::NUMBER, &spark_fade.most, 0.05f, 2.0f, 0.05f},
    {"sparkle_fade_to", Lever::NUMBER, &spark_fade.fewest, 0.05f, 2.0f, 0.05f},
    {"sparkle_falloff", Lever::NUMBER, &spark_falloff.most, 0.3f, 3.0f, 0.1f},
    {"sparkle_falloff_to", Lever::NUMBER, &spark_falloff.fewest, 0.3f, 3.0f, 0.1f},
    {"tail", Lever::TOGGLE, &glow_style.tail}, // (with the cursor "aim": from the cursor back toward the probe's point)
    {"tail_length", Lever::NUMBER, &glow_style.tailLength, 0.1f, 1.0f, 0.05f},
    {"tail_bright", Lever::NUMBER, &glow_style.tailBright, 0.1f, 1.0f, 0.05f},
    {"tail_hue", Lever::NUMBER, &glow_style.tailHueDeg, 0.0f, 355.0f, 5.0f},
};
void glow_say(const char *line) { // "NAME=VALUE", "NAME=+", "NAME=-", "defaults"
  std::lock_guard<std::mutex> held_lock(glow_lock);
  if (!strcmp(line, "defaults")) glow_on = true, glow_speed = 1, glow_defaults();
  else lever_set(GLOW, sizeof GLOW / sizeof *GLOW, line);
}

// ---- the probe's holder ----
// The probe has a holder at the panel's corner (Kevin, 2026-12-18, with the probe laid where it will be). There the
// sensors read it by 0.05 mT at the most: no fit makes anything of that, and after its hold (two minutes at the most)
// the locator takes it into every zero. That is right while the probe lies there, and wrong by that field from the
// moment it is taken up, for as long as it is then in use: a zero holds under a magnet. In the glass's middle, 55 mm
// from the nearest sensor, the probe itself reads 0.05 to 0.1 mT, and so little wrong in the zeros moves the fit by
// millimetres (check_tmag measures it).
// So the holder's field is TAUGHT, once ("dock learn": the probe held far off while a zero is taken, then put in its
// holder and read against that zero), kept in a file, and KEPT OUT OF THE ZEROS: as much of it as they have taken
// (`dock_share`, counted: whatever the zeros move by along the holder's field while something no fit explains is
// there, and for five minutes after a fit) comes out again at any sign of a magnet. A start counts as the probe in
// its holder (the first zero has all of it in it); a zero asked for, as the probe away (none of it). (A start with
// the probe NOT in its holder is therefore wrong by the holder's field, until the probe has next rested in it.) Not
// taught, none of this runs. NOT TRIED ON THE PANEL: it has met the sensors made of software only.
constexpr float DOCK_SETTLE_S = 300;
// Under this at every sensor there is no holder to speak of. (Taught on the panel with nothing moved, 2026-12-18, the
// "holder" was 0.010 mT at S6: the noise of a zero of 50 rounds against 100 readings. So both are now 200 rounds of
// their own, 0.005 mT at the most between them, and the floor is four times that; the holder measured 0.05.)
constexpr float DOCK_LEAST_MT = 0.02f;
constexpr int DOCK_ROUNDS = 200;
constexpr float DOCK_STEP_S[7] = {0, 6, 0, 12, 0, 10, 10}; // the teaching's steps, seconds: the probe is taken away; (the zero); it is put in its holder; (it is read); the outcome stays up
// THE PROBE AT REST IN ITS HOLDER GETS A ZERO BY ITSELF (Kevin, 2026-12-20: "we need to make sure the probe can zero in
// its dock ... we may need to rezero occasionally automatically"). Laid there after use, the zeros are the probe-away
// ones and its field is in the readings (`like` about 1, nothing fitted): after `dock_rezero_s` of that a zero is taken
// as a start takes it, all of the holder's field in it. Lying on, another every `dock_again_s` (below; ten minutes
// until 2026-12-27) (and so after a start with the probe in it, whose zero has the holder's field and nothing shows). So what the sensors drift by in a night is not in the zeros
// when the probe is next taken up. "dock rezero=SECONDS" sets the first wait (0: never). What it cannot tell: a probe
// lying still far from the panel after a start made without it in its holder reads the same (the holder's comment).
// NOT TRIED ON THE PANEL: written with the board away; check_tmag has it on the sensors made of software.
// MORE OFTEN since 2026-12-27 (Kevin: "we should rezero the magnet more often, when we know the probe isn't nearby or
// anytime it's in the dock"). In its holder: after the first, another every `dock_again_s`, a minute as it comes
// (until then DOCK_REZERO_EVERY, 30 times the first wait: ten minutes). "dock again=SECONDS" sets it (0: the first
// only).
// AND WITH THE PROBE AWAY: nothing showing at all, none of the holder's field in the zeros, taught or not. The
// locator's own filter follows the sensors' drift then already (ten seconds after a magnet last showed, 20 s to
// follow: Testolomew's MAG_OFFSET_*), so this is the last of what that had not caught, at once: the first when
// nothing has shown for `dock_away_s`, half a minute as it comes (no sooner than the locator itself lets go of a
// field it cannot explain: a probe hovering just out of reach for less than that is not taken into a zero), then
// every `dock_again_s`. "dock away=SECONDS" sets the first wait (0: none with the probe away).
// A zero takes two thirds of a second, and at a minute apart one return of the probe in a hundred falls into one.
// In its holder that is reckoned (dock_round: itself_). Away, a zero with the arriving probe in it would be wrong
// under it until the next: so the zeros of before are PUT BACK when the new one is another by AWAY_CAME_MT at any
// sensor (a minute's drift is a third of that, the mean of 64 readings steadier still; the probe in the glass's
// middle, the least it ever reads, is 0.05), or when a magnet shows within a second of it. Put back for nothing
// (the panel's own currents moved the readings), the next one comes a minute later: no worse than none.
// NOT TRIED ON THE PANEL (written while Kevin had it in his hands): check_tmag has all of it on the sensors made of
// software, and the status counts the zeros (fit_status: "zeros by itself").
std::atomic<float> dock_rezero_s{20}, dock_again_s{60}, dock_away_s{30};
std::atomic<float> dock_nudge_mt{0.02f}; // a probe shifted in its holder: a sensor by it reads this much another from one zero by itself to the next (dock_round: "nudged"; 0: not looked for)
constexpr uint64_t DOCK_NUDGE_US = 180000000; // ...the two no further apart than this
constexpr float DOCK_NUDGE_SHARE = 0.6f;       // ...and this much of what all the sensors moved by (squared, summed) at the four by the holder
constexpr float AWAY_CAME_MT = 0.015f;
Vec3 earth_now; // what all sixteen read alike beyond their zeros, taken off every reading ("the earth's field", below: earth_round. The fit's thread's own)
float spin_rest[3]; // the tilt chip's rate of turn at rest, each axis: its own offset, as earth_round keeps it (and fast_round reads it). With "earth follow=0" nobody keeps it: it stays as it last was, nothing from the start
bool earth_follows; // ...and it is being followed this round (the thing has turned of late, or what was followed with no fit is being looked at under one)
// "Moved" (below, after the earth's field: fast_round). What stands around the thing where it now lies, each sensor's own, taken
// off its readings beside earth_now; the latch (the thing has been moved, and no fresh zero has been taken since) and when it last moved.
Vec3 fast_now[tmag::N];
Vec3 fast_zeroed[tmag::N]; // ...as it stood when the zeros in use were taken (the last zero of them all: dock_round). What "fast zero=0" puts fast_now back to: every fast zero since is undone, and those zeros are still right
bool moved, dock_resting; // (dock_resting: the probe lies in its holder, as dock_round has it this round)
uint64_t moved_at;
int earth_told; // fast_round's word to earth_round, a fast zero having been taken: 1, its smoothing afresh and the turn's window shut; 2, and the next fit looks at what all read alike
std::atomic<float> FAST_S{0.5f}, MOVED_G{0.03f}, MOVED_DPS{2.0f}, HAND_G{0.2f}, HAND_DPS{20.0f};
std::atomic<int> MOVED_IN_USE{1}; // "moved in use=": what of the tilt chip sets the latch while a fit holds the probe in use, or did within FAST_TAP_US. 2: any jolt, the force or a turn (as until the tap's rule); 1: a turn, and a jolt of the force alone is a tap; 0: nothing (fast_round, "A TAP")
uint64_t in_use_at; // when a fit last held the probe in use (0: never, or "fast zero=0"). fast_round's; earth_round reads it a round on
constexpr uint64_t FAST_TAP_US = 1000000;
void moved_now(uint64_t t) { // ("fast zero=0": nothing is latched, and every rule is as it was)
  if (FAST_S > 0) moved = true, moved_at = t ? t : 1;
}
uint64_t zero_asked_at; // when a zero was last asked for ("zero", the trigger file; 0: none of late): dock_round looks at it when it is there
int away_zeros; // zeros taken by itself with the probe away and kept, since the start
uint64_t away_at; // when such a zero was begun (0: none of late; and none once anyone else has begun a zero: that one is theirs, and stays)
// The holder's move (Kevin, 2026-12-20: "a set animation for it (kinda like how an iphone has the bevel expand when
// you press the camera control button)"): as the probe goes into its holder or comes out of it, the picture's edge
// nearest the holder bulges in, dark as the bezel, and goes flat again (dock_bulge, drawn with the probe's light).
// Which edge and how far along it: where the locator fits the probe LYING there (dock_round keeps it as it is seen,
// and in the file beside the holder's, for the starts and the zeros after which nothing is fitted). The sensors'
// places weighed by what each reads of the holder put it on the wrong edge (Kevin, 2026-12-20: "on the bottom and
// not the side": they stand in two rows, and a holder beside a row's end is as near the end as the side): that is
// only what is used while no fit of it has ever been seen.
// "In its holder" for this is either way it shows: its field in the readings, or in the zeros with nothing showing.
// A zero by itself and the field coming out of the zeros change which, not where the probe is: no move then.
constexpr float DOCK_MOVE_S = 0.9f, DOCK_BULGE_PX = 8, DOCK_BULGE_HALF = 26; // how long it takes; how deep it comes in (going in; coming out 5/8 of it); half its length along the edge
std::atomic<uint64_t> dock_move_at{0}; // when the probe last went in or came out (0: not yet)
std::atomic<uint64_t> holder_busy_until{0}; // fit_holder_busy (fit.h): until when, on the fit's clock
std::atomic<bool> dock_move_in{false};
std::atomic<int> dock_edge{-1}, dock_along{0}; // the edge (0 the picture's left, 1 right, 2 top, 3 bottom; -1: none known) and the pixel along it
std::string dock_file();
static void dock_place(float x, float y, bool keep) { // the holder is where the fit's (x, y) is: the picture's edge nearest that, kept in the file when it is another place
  const float px = MAP[0] * x + MAP[1] * y + MAP[2], py = MAP[3] * x + MAP[4] * y + MAP[5];
  const float to[4] = {px, FIT_W - 1 - px, py, FIT_H - 1 - py}; // (a place outside the picture is under 0 from its edge: the nearest still)
  int edge = 0;
  for (int k = 1; k < 4; k++)
    if (to[k] < to[edge]) edge = k;
  const int along = (int)lroundf(fminf(fmaxf(edge < 2 ? py : px, 0.0f), (float)((edge < 2 ? FIT_H : FIT_W) - 1)));
  if (edge == dock_edge && abs(along - dock_along) < 6) return; // (the fit of it lying there wanders a few pixels)
  dock_edge = edge, dock_along = along;
  const std::string to_file = dock_file();
  if (!keep || to_file.empty()) return;
  if (FILE *f = fopen((to_file + ".at.new").c_str(), "w")) fprintf(f, "%d %d\n", edge, along), fclose(f), rename((to_file + ".at.new").c_str(), (to_file + ".at").c_str());
}
constexpr float DOCK_UNLIKE = 0.15f; // a fitted magnet is the probe in its holder when no more than this of its readings (squared, against the holder's field) is not that field
int dock_zeros; // such zeros since the start
// WHAT COMES OUT OF THE ZEROS IS WHAT THIS DOCKING PUT INTO THEM, not the teaching's field (Kevin, 2026-12-27, the
// holder of his case taught that day, 0.64 mT at the nearest sensor: "the probe fit actually seems worse now after
// it's been in the holder"). So near, a millimetre of seat is a tenth of the field: the start that day found 0.98 of
// the taught field and 0.04 mT that was neither, with the probe not moved since, and a zero wrong by so much moves
// the fit in the glass's middle by millimetres. `dock_field`, the teaching's, is what the probe lying there is KNOWN
// by (like, unlike, the share); `dock_now` is the field as it lies there THIS time, measured: the first zero by
// itself after it is laid there (the zeros are still the probe-away ones: dock_rezero_s is shorter than the
// locator's hold) is that field over those zeros, at every sensor. It is what leaves the zeros when the probe is
// taken up, and what the kept zero is reckoned without. Until one is measured it is the teaching's. (A start with
// the probe in its holder: the fresh zero over the zero that was kept, less what all sensors moved by alike.)
Vec3 dock_now[tmag::N];
Vec3 dock_field[tmag::N], dock_from[tmag::N], dock_zero[tmag::N], dock_sum[tmag::N]; // the holder's field at each sensor (mT, the fit's frame); the zeros when the counting began; the teaching's zero and readings
bool dock_taught, dock_counting;
float dock_share, dock_share_from, dock_pace = 1, dock_most_mt;
uint64_t dock_from_us, dock_step_us;
int dock_step, dock_read, dock_most_at; // the teaching: 0 none; 1 the probe is being taken away; 2 the zero; 3 it is being put in its holder; 4 it is read; then 5 kept, or 6 nothing felt
std::atomic<int> ask_dock{0}; // 1: teach it; 2: forget it
std::atomic<float> ask_dock_pace{1}, ask_dock_share{-1};
std::string dock_file() { // (a check names its own; sensors made of software keep none)
  const char *const named = getenv("HUBBA_DOCK");
  return named ? named : getenv("HUBBA_MODEL") ? "" : "data/dock";
}
void dock_keep() {
  dock_edge = -1; // (a holder taught anew, or forgotten: where it is on the picture is learned again, dock_place)
  const std::string to = dock_file();
  if (to.empty()) return;
  unlink((to + ".at").c_str());
  if (!dock_taught) return void(unlink(to.c_str()));
  if (FILE *f = fopen((to + ".new").c_str(), "w")) {
    for (int n = 0; n < tmag::N; n++) fprintf(f, "%.4f %.4f %.4f\n", dock_field[n].x, dock_field[n].y, dock_field[n].z);
    fclose(f), rename((to + ".new").c_str(), to.c_str());
  }
}
void dock_load() { // at a start: the holder's field as it was taught, and the probe taken to be in it
  dock_taught = false, dock_share = 0;
  const std::string from = dock_file();
  FILE *f = from.empty() ? nullptr : fopen(from.c_str(), "r");
  if (!f) return;
  int got = 0;
  while (got < tmag::N && fscanf(f, "%f %f %f", &dock_field[got].x, &dock_field[got].y, &dock_field[got].z) == 3) got++;
  fclose(f);
  dock_taught = got == tmag::N, dock_share = dock_taught ? 1 : 0;
  for (int n = 0; n < tmag::N; n++) dock_now[n] = dock_field[n];
  int edge = -1, along = 0; // where the holder is on the picture, as a fit of the probe lying there last had it (dock_place)
  if (FILE *at = fopen((from + ".at").c_str(), "r")) {
    if (fscanf(at, "%d %d", &edge, &along) == 2 && edge >= 0 && edge < 4 && along >= 0 && along < (edge < 2 ? FIT_H : FIT_W)) dock_edge = edge, dock_along = along;
    fclose(at);
  }
}
// The zero kept from one start to the next (Kevin, 2026-12-20: "at startup, the probe doesn't seem to keep its zero,
// it's equally likely to turn on with or without the probe in the holder"). A start's zero is whatever the sensors
// read in its first second, and until now it was TAKEN to have the probe in its holder: begun with the probe out,
// or lying on the glass, the fit was wrong by the holder's field or blind to the probe. So the probe-away zero is
// kept in a file beside the holder's (dock_file() + ".zero"; written when a zero is known to be one: the probe has
// been in use over it, or it was taken by itself with the probe lying in its holder throughout, and nothing else has
// shown for five seconds: dock_round's last lines say why no longer for the holder's shape over it alone), and
// a start's fresh zero is held against it (start_zero). What all the sensors moved by alike since it was kept is
// the earth's field as the thing is now held, and comes off first (their median, no more than 0.12 mT an axis).
//   0  the rest is nothing (under 0.3 mT in all): the probe is away, the fresh zero is right, and has none of the
//      holder's field in it.
//   1  the rest is the holder's field (0.6 to 1.4 of it, and what is not it under 0.4 of its size or 0.3 mT): the
//      probe is in its holder, the fresh zero has all of that field: as a start was always taken to be.
//   2  something else is there, the probe on the glass or in a hand: the KEPT zero, moved by what all moved by,
//      takes the fresh one's place, and the probe is seen at once.
// With no zero kept yet (a first start, or a check) a start is taken as it always was.
Vec3 zero_kept[tmag::N];
bool zero_have;
struct StartZero {
  int what;
  Vec3 common;
  float holder, rest;
};
StartZero start_zero(const Vec3 *fresh, const Vec3 *kept, const Vec3 *dock, bool taught) {
  const auto there = [&](int n) { return kept[n].x != 0 || kept[n].y != 0 || kept[n].z != 0; }; // (a sensor that did not answer when the zero was kept has none)
  // What all moved by alike: the mean over the third of the sensors that moved LEAST (a magnet moves those near it
  // most, and the far ones hardly: the earth's field moves all alike), no more than 0.12 mT an axis.
  int order[tmag::N], used = 0;
  float size[tmag::N];
  for (int n = 0; n < tmag::N; n++)
    if (there(n)) {
      const float x = fresh[n].x - kept[n].x, y = fresh[n].y - kept[n].y, z = fresh[n].z - kept[n].z;
      size[n] = x * x + y * y + z * z, order[used++] = n;
    }
  if (used < 4) return {0, {0, 0, 0}, 0, 0};
  std::sort(order, order + used, [&](int a, int b) { return size[a] < size[b]; });
  const int least = std::max(3, used / 3);
  Vec3 c = {0, 0, 0};
  for (int k = 0; k < least; k++) c.x += (fresh[order[k]].x - kept[order[k]].x) / least, c.y += (fresh[order[k]].y - kept[order[k]].y) / least, c.z += (fresh[order[k]].z - kept[order[k]].z) / least;
  c = {fminf(0.12f, fmaxf(-0.12f, c.x)), fminf(0.12f, fmaxf(-0.12f, c.y)), fminf(0.12f, fmaxf(-0.12f, c.z))};
  float along = 0, whole = 0, all = 0;
  for (int n = 0; n < tmag::N; n++) {
    if (!there(n)) continue;
    const float x = fresh[n].x - kept[n].x - c.x, y = fresh[n].y - kept[n].y - c.y, z = fresh[n].z - kept[n].z - c.z;
    along += x * dock[n].x + y * dock[n].y + z * dock[n].z, whole += dock[n].x * dock[n].x + dock[n].y * dock[n].y + dock[n].z * dock[n].z, all += x * x + y * y + z * z;
  }
  const float s = taught && whole > 0 ? along / whole : 0, not_it = sqrtf(fmaxf(0.0f, all - s * s * whole));
  if (taught && s > 0.6f && s < 1.4f && not_it < fmaxf(0.3f, 0.4f * sqrtf(whole))) return {1, c, s, not_it};
  if (sqrtf(all) < 0.3f) return {0, c, s, sqrtf(all)};
  return {2, c, s, sqrtf(all)};
}
static std::string zero_file() {
  const std::string beside = dock_file();
  return beside.empty() ? "" : beside + ".zero";
}
void zero_load() {
  zero_have = false;
  const std::string from = zero_file();
  FILE *f = from.empty() ? nullptr : fopen(from.c_str(), "r");
  if (!f) return;
  int got = 0;
  while (got < tmag::N && fscanf(f, "%f %f %f", &zero_kept[got].x, &zero_kept[got].y, &zero_kept[got].z) == 3) got++;
  fclose(f);
  zero_have = got == tmag::N;
}
static void zero_keep(const Vec3 *zero) {
  for (int n = 0; n < tmag::N; n++) zero_kept[n] = zero[n];
  zero_have = true;
  const std::string to = zero_file();
  if (to.empty()) return;
  if (FILE *f = fopen((to + ".new").c_str(), "w")) {
    for (int n = 0; n < tmag::N; n++) fprintf(f, "%.4f %.4f %.4f\n", zero[n].x, zero[n].y, zero[n].z);
    fclose(f), rename((to + ".new").c_str(), to.c_str());
  }
}
int zero_start = -1; // what the start's zero was taken for (start_zero's 0, 1, 2); -1: no zero was kept to hold it against
void dock_round(FitNow &now, bool fits, bool present) {
  static bool was_fitting, was_present;
  static bool begun, proven; // the start's zero has been looked at; the zero in use is known to be right (the kept one's kind): it may be kept
  static uint64_t quiet_since, kept_at;
  static int docked = -1; // in its holder (1) or out of it (0), for the move (below); -1: not known yet
  static float like, unlike = 1; // how much of the holder's field the readings have had of late (about 1 is the probe in its holder), and how much of them is not that field (below)
  static uint32_t zeros_seen;
  const uint64_t t = fit_clock_us();
  const auto from_here = [&] { // the zeros' way is counted from here
    for (int n = 0; n < tmag::N; n++) dock_from[n] = magArray.baselineOf(n);
    dock_from_us = t, dock_share_from = dock_share, dock_counting = true;
  };
  static Vec3 itself_from[tmag::N]; // a zero taken by itself (below): the zeros as it began, how much of the holder's field they had, and when (0: none is being taken)
  static float itself_share, itself_p, itself_low, itself_high; // (..._p: the readings along the holder's field while it is taken, against the zeros of before, smoothed; its least and most)
  static uint64_t itself_at;
  static bool itself_first; // ...and it is the first since the probe was last in use: the one this docking's field is measured by (dock_now)
  static Vec3 away_from[tmag::N];     // a zero taken by itself with the probe away (below): the zeros as it began
  static uint64_t away_done;          // ...when it was there (0: not yet; away_at, above, is when it was begun)
  static bool away_came;              // ...and the probe came into it: the zeros of before are back
  const auto away_back = [&] {        // (once a zero: the locator may take it again by itself, and that one is put back too)
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 b = magArray.baselineOf(n);
      magArray.shiftBaseline(n, {b.x - away_from[n].x, b.y - away_from[n].y, b.z - away_from[n].z});
    }
    if (!away_came) away_zeros--;
    away_came = true;
  };
  if (magArray.baselineReady() && magArray.baselineCount != zeros_seen) { // a new zero of them all: whatever it has of the holder's field (dock_share: a start's, all; one asked for, none), counted on from it
    zeros_seen = magArray.baselineCount;
    if (!(moved_at && t - moved_at < 1000000)) moved = false; // (fresh, unless the thing moved while it was taken: fast_round)
    for (int n = 0; n < tmag::N; n++) fast_zeroed[n] = fast_now[n]; // (these zeros are of readings with that much off them: fast_round, "fast zero=0")
    const bool proven_before = proven; // (the zeros this one takes the place of were known to be right)
    proven = false;
    if (!begun && zero_have) { // the start's: held against the zero that was kept (start_zero, above)
      Vec3 fresh[tmag::N];
      for (int n = 0; n < tmag::N; n++) fresh[n] = magArray.baselineOf(n);
      const StartZero is = start_zero(fresh, zero_kept, dock_field, dock_taught);
      zero_start = is.what, proven = is.what != 2;
      if (is.what != 1) dock_share = 0; // (the probe is not in its holder: none of that field is in this zero)
      else
        for (int n = 0; n < tmag::N; n++) // (in it: the field as it lies there now is this zero over the kept one, which is the probe-away zero of a minute before the last stop)
          if (zero_kept[n].x != 0 || zero_kept[n].y != 0 || zero_kept[n].z != 0) dock_now[n] = {fresh[n].x - zero_kept[n].x - is.common.x, fresh[n].y - zero_kept[n].y - is.common.y, fresh[n].z - zero_kept[n].z - is.common.z};
      if (is.what == 2)
        for (int n = 0; n < tmag::N; n++)
          if (zero_kept[n].x != 0 || zero_kept[n].y != 0 || zero_kept[n].z != 0) magArray.shiftBaseline(n, {fresh[n].x - zero_kept[n].x - is.common.x, fresh[n].y - zero_kept[n].y - is.common.y, fresh[n].z - zero_kept[n].z - is.common.z});
      if (!getenv("HUBBA_MODEL")) fprintf(stderr, "The start's zero against the one kept: %s (%.2f of the holder's field in it, %.2f mT that is neither).\n", is.what == 1 ? "the probe is in its holder" : is.what == 0 ? "the probe is away" : "something magnetic is there: the kept zero is used", is.holder, is.rest);
    }
    begun = true;
    // A ZERO ASKED FOR (Settings' Re-zero row; a button held: desk/deskd.py). Until 2026-12-28 it was taken for the probe
    // away, by whoever asked: none of the holder's field in it. Asked with the probe IN its holder, which is where a
    // probe is when nobody holds it, the zero had all of that field and nothing knew: taken up, the fit was 100 mm off
    // or there was no pointer (check_tmag, "asked for with the probe in its holder"). So it is held against the zero
    // that was kept, as a start's is (start_zero): the holder's field over that, and the probe is in its holder, this
    // zero has all of it, and it is this docking's field, measured. Anything else, or no zero kept, or no holder
    // taught: the probe is away, as before. (And the same for each time the locator takes that zero again.)
    if (zero_asked_at && t - zero_asked_at > 8000000) zero_asked_at = 0;
    if (zero_asked_at && zero_asked_at >= itself_at && zero_have && dock_taught) { // (a zero taken by itself since the asking is reckoned as one of those, below)
      itself_at = 0;
      Vec3 fresh[tmag::N];
      for (int n = 0; n < tmag::N; n++) fresh[n] = {magArray.baselineOf(n).x + earth_now.x + fast_now[n].x, magArray.baselineOf(n).y + earth_now.y + fast_now[n].y, magArray.baselineOf(n).z + earth_now.z + fast_now[n].z}; // (as the sensors read: what the kept zero is)
      const StartZero is = start_zero(fresh, zero_kept, dock_field, true);
      if ((dock_share = is.what == 1 ? 1.0f : 0.0f) > 0)
        for (int n = 0; n < tmag::N; n++)
          if (zero_kept[n].x != 0 || zero_kept[n].y != 0 || zero_kept[n].z != 0) dock_now[n] = {fresh[n].x - zero_kept[n].x - is.common.x, fresh[n].y - zero_kept[n].y - is.common.y, fresh[n].z - zero_kept[n].z - is.common.z};
    }
    if (away_at) { // one taken by itself with the probe away: another than the zeros of before by more than drift is the probe come into it
      bool other = away_came;
      for (int n = 0; n < tmag::N && !other; n++) {
        const Vec3 b = magArray.baselineOf(n);
        other = fabsf(b.x - away_from[n].x) > AWAY_CAME_MT || fabsf(b.y - away_from[n].y) > AWAY_CAME_MT || fabsf(b.z - away_from[n].z) > AWAY_CAME_MT;
      }
      away_done = t;
      if (other) away_back();
    }
    if (itself_at && dock_taught) { // ...and one taken by itself, as much as the zeros have moved by along the holder's field: all of it with the probe lying there throughout, less if it was taken up meanwhile
      float along = 0, whole = 0;
      for (int n = 0; n < tmag::N; n++) {
        const Vec3 b = magArray.baselineOf(n), d = dock_field[n];
        along += (b.x - itself_from[n].x) * d.x + (b.y - itself_from[n].y) * d.y + (b.z - itself_from[n].z) * d.z, whole += d.x * d.x + d.y * d.y + d.z * d.z;
      }
      // The readings stood still along the holder's field while it was taken: the probe lay there throughout, and the
      // zero has all of that field (what else the zeros moved by is the sensors' drift, which belongs in them). They
      // moved: it was taken up meanwhile, and the zero has as much of the field as the zeros moved by along it.
      // ...and lying still, with the zeros of before the probe-away ones (none of the field in them yet), what the zeros
      // moved by IS the field of this docking (dock_now, above). ONCE A DOCKING, at the first such zero since the probe
      // was in use: a later one (a sign of a magnet took the field out of the zeros meanwhile, and it lies there
      // still) moves the zeros by that field AND by what the sensors have drifted since, and the drift belongs in the
      // zeros (measured anew then, a night's drift was lost: check_tmag). Not when the field was in the zeros
      // already. Nor when it is not the holder's by its size (the share's own bounds).
      // ponytail: a probe nudged in its holder without ever being fitted away from it keeps the field of before the
      // nudge. If that shows: measure anew when the readings jump by more than drift can.
      if (itself_first && itself_high - itself_low <= 0.5f && itself_share < 0.1f && along / whole > 0.5f && along / whole < 1.5f)
        for (int n = 0; n < tmag::N; n++) {
          const Vec3 b = magArray.baselineOf(n);
          dock_now[n] = {b.x - itself_from[n].x + itself_share * dock_now[n].x, b.y - itself_from[n].y + itself_share * dock_now[n].y, b.z - itself_from[n].z + itself_share * dock_now[n].z};
        }
      dock_share = itself_high - itself_low > 0.5f ? fminf(1.0f, fmaxf(0.0f, itself_share + along / whole)) : 1.0f;
      like -= dock_share - itself_share; // (the readings have as much less of it as the zeros have more: no second in which it is neither there nor in the zeros)
      // NUDGED IN ITS HOLDER (2026-12-28). This docking's field is measured once, at its first zero (above). A probe
      // that shifts in its holder after that, the thing picked up and carried with the probe in it, lies there with
      // another field: the next zero by itself takes that one in, and what comes out when the probe is taken up is
      // still the first: the zeros are then wrong by the shift, at the sensors by the holder, for as long as the
      // probe is in use. On the sensors made of numbers a shift of a twentieth of Kevin's holder's field (0.037 mT
      // at S1) left the zero at S1 0.038 mT off and the pointer 1.9 mm off beside it (check_tmag, "nudged"); the
      // panel's own recording of that night has the zero at S1 0.035 mT off through a minute of play, the others
      // under half of that, and no one magnet anywhere makes that pattern.
      // So each zero by itself with the probe lying there throughout is held against the one before it, as the
      // sensors read them. Less what all moved by alike (the earth's), a sensor that reads DOCK_NUDGE_MT more or
      // less than DOCK_NUDGE_US ago, by less than half of the holder's field there, with DOCK_NUDGE_SHARE of what
      // all sixteen moved by at the four sensors the holder's field is strongest at: the probe has shifted, and this
      // docking's field is the one of before and that shift. Drift is not that fast (a night's is 0.02 mT) nor
      // gathered by the holder (the older check has every sensor drift by 0.02 mT at once: that stays in the
      // zeros, where it belongs), noise not that large (a zero's is 0.002), and a thing that is not the probe does
      // not sit where the probe does. "dock nudge=MT" (0: never, as it was).
      // ponytail: a shift under DOCK_NUDGE_MT at every sensor stays in the zeros (a millimetre of the pointer by the
      // holder); and with "dock again=" over three minutes there is no zero of before near enough to hold it against.
      static Vec3 lain[tmag::N]; // the last zero by itself with the probe lying in its holder throughout, as the sensors read it
      static uint64_t lain_at;   // ...and when (0: none since the probe was last in use)
      if (itself_first) lain_at = 0;
      if (itself_high - itself_low <= 0.5f) {
        Vec3 by[tmag::N];
        float axis[3][tmag::N];
        for (int n = 0; n < tmag::N; n++) {
          const Vec3 b = magArray.baselineOf(n);
          by[n] = {b.x + earth_now.x - lain[n].x, b.y + earth_now.y - lain[n].y, b.z + earth_now.z - lain[n].z};
          axis[0][n] = by[n].x, axis[1][n] = by[n].y, axis[2][n] = by[n].z;
        }
        if (const float nudge = dock_nudge_mt; nudge > 0 && lain_at && t - lain_at < DOCK_NUDGE_US) {
          for (int a = 0; a < 3; a++) std::sort(axis[a], axis[a] + tmag::N);
          const Vec3 alike = {(axis[0][7] + axis[0][8]) / 2, (axis[1][7] + axis[1][8]) / 2, (axis[2][7] + axis[2][8]) / 2};
          const auto field = [](int n) { return dock_now[n].x * dock_now[n].x + dock_now[n].y * dock_now[n].y + dock_now[n].z * dock_now[n].z; };
          int most = 0;
          float size = 0, all = 0, by_holder = 0; // the most any sensor moved by (squared); what all sixteen moved by; and the four the holder's field is strongest at
          for (int n = 0; n < tmag::N; n++) {
            by[n] = {by[n].x - alike.x, by[n].y - alike.y, by[n].z - alike.z};
            const float here = by[n].x * by[n].x + by[n].y * by[n].y + by[n].z * by[n].z;
            int stronger = 0;
            for (int k = 0; k < tmag::N; k++) stronger += field(k) > field(n);
            all += here, by_holder += stronger < 4 ? here : 0;
            if (here > size) size = here, most = n;
          }
          if (size > nudge * nudge && size < 0.25f * field(most) && by_holder > DOCK_NUDGE_SHARE * all)
            for (int n = 0; n < tmag::N; n++) dock_now[n] = {dock_now[n].x + by[n].x, dock_now[n].y + by[n].y, dock_now[n].z + by[n].z};
        }
        for (int n = 0; n < tmag::N; n++) lain[n] = {magArray.baselineOf(n).x + earth_now.x, magArray.baselineOf(n).y + earth_now.y, magArray.baselineOf(n).z + earth_now.z};
        lain_at = t ? t : 1;
      } else lain_at = 0;
      // Known to be right, to be kept: when the zeros of before were, and it lay in its holder throughout. (Lying there
      // alone proved it until 2026-12-28. But zeros that are the probe-away ones LESS the holder's field show the
      // holder's field with the probe away, for as long as it is away, perfectly still: such a zero by itself was
      // taken for one with the probe in its holder, all of the field reckoned into it, and the probe-away zero less
      // that field was kept: check_tmag, "a start with no zero kept and the probe away". A zero by itself carries
      // what is known on; it does not make it.)
      proven = proven_before && itself_high - itself_low <= 0.5f;
    }
    from_here();
  }
  if (itself_at && t - itself_at > 8000000) itself_at = 0; // (the locator may take a zero again, 2 s later, three times: each is reckoned so)
  if (itself_at && dock_taught && !magArray.baselineReady()) {
    float there = 0, whole = 0;
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 d = dock_field[n], r = magArray.raw[n];
      there += (r.x - itself_from[n].x) * d.x + (r.y - itself_from[n].y) * d.y + (r.z - itself_from[n].z) * d.z, whole += d.x * d.x + d.y * d.y + d.z * d.z;
    }
    itself_p += 0.2f * (there / whole - itself_p), itself_low = fminf(itself_low, itself_p), itself_high = fmaxf(itself_high, itself_p);
  }
  if (const int asked = ask_dock.exchange(0); asked == 1) dock_step = 1, dock_step_us = t, dock_pace = ask_dock_pace;
  else if (asked == 2) dock_taught = false, dock_share = 0, dock_step = 0, dock_keep();
  if (const float share = ask_dock_share.exchange(-1); share >= 0 && dock_taught) dock_share = fminf(share, 1.0f), from_here(); // (told by hand: "dock share=1", the probe is in its holder and the zeros have it)
  const float waited = (t - dock_step_us) / 1e6f / dock_pace; // seconds of this step, as the teaching counts them
  if (dock_step == 1 && waited >= DOCK_STEP_S[1]) magArray.startBaseline(), away_at = 0, dock_step = 2, dock_step_us = t, dock_read = 0; // far off by now: a zero
  else if (dock_step == 2 && magArray.baselineReady()) { // ...and DOCK_ROUNDS readings of the probe away, as they are read
    if (!dock_read)
      for (int n = 0; n < tmag::N; n++) dock_zero[n] = {0, 0, 0};
    for (int n = 0; n < tmag::N; n++) dock_zero[n] = {dock_zero[n].x + magArray.raw[n].x / DOCK_ROUNDS, dock_zero[n].y + magArray.raw[n].y / DOCK_ROUNDS, dock_zero[n].z + magArray.raw[n].z / DOCK_ROUNDS};
    if (++dock_read == DOCK_ROUNDS) dock_step = 3, dock_step_us = t;
  } else if (dock_step == 3 && waited >= DOCK_STEP_S[3]) {
    for (int n = 0; n < tmag::N; n++) dock_sum[n] = {0, 0, 0};
    dock_step = 4, dock_read = 0;
  } else if (dock_step == 4) { // as many of it in its holder, against those (not against the live zero, which may be following it already)
    for (int n = 0; n < tmag::N; n++) dock_sum[n] = {dock_sum[n].x + magArray.raw[n].x - dock_zero[n].x, dock_sum[n].y + magArray.raw[n].y - dock_zero[n].y, dock_sum[n].z + magArray.raw[n].z - dock_zero[n].z};
    if (++dock_read == DOCK_ROUNDS) {
      dock_most_mt = 0;
      for (int n = 0; n < tmag::N; n++) {
        dock_field[n] = {dock_sum[n].x / DOCK_ROUNDS, dock_sum[n].y / DOCK_ROUNDS, dock_sum[n].z / DOCK_ROUNDS};
        if (const float size = sqrtf(dock_field[n].x * dock_field[n].x + dock_field[n].y * dock_field[n].y + dock_field[n].z * dock_field[n].z); size > dock_most_mt) dock_most_mt = size, dock_most_at = n;
        dock_from[n] = magArray.baselineOf(n), dock_now[n] = dock_field[n];
      }
      dock_taught = dock_most_mt >= DOCK_LEAST_MT; // (less is a reading's own noise: the holder is out of the sensors' reach, and there is nothing to take out)
      dock_share = dock_share_from = 0, dock_from_us = t, dock_counting = dock_taught; // it lies in its holder now: what the zeros take of it is counted from here
      dock_keep();
      dock_step = dock_taught ? 5 : 6, dock_step_us = t;
    }
  } else if (dock_step >= 5 && (t - dock_step_us) / 1e6f >= DOCK_STEP_S[5]) dock_step = 0;
  bool in_holder = false, resting = false; // (resting: it lies in its holder, its field in the readings or in the zeros)
  if (dock_taught && !(dock_step >= 1 && dock_step <= 4)) {
    if ((!fits && was_fitting) || (present && !was_present && !fits)) from_here(); // put down, or a field no fit explains has come
    float along = 0, there = 0, whole = 0, off = 0; // the zeros' way since then, and this round's readings, along the holder's field; that field's own size; what of the readings is not that field
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 b = magArray.baselineOf(n), d = dock_field[n], r = magArray.raw[n];
      along += (b.x - dock_from[n].x) * d.x + (b.y - dock_from[n].y) * d.y + (b.z - dock_from[n].z) * d.z;
      there += (r.x - b.x) * d.x + (r.y - b.y) * d.y + (r.z - b.z) * d.z, whole += d.x * d.x + d.y * d.y + d.z * d.z;
    }
    if (!fits && (present || dock_counting)) { // (for as long as something no fit explains is there, and five minutes after a fit: not for ever, or a day's drift would be counted)
      dock_share = fminf(1.0f, fmaxf(0.0f, dock_share_from + along / whole));
      if (!present && (t - dock_from_us) / 1e6f > DOCK_SETTLE_S) dock_counting = false;
    }
    // With any sign of a magnet, what the zeros have of the holder's field comes out of them at once. So while the
    // probe lies in its holder its field stays in the READINGS, a magnet no fit explains, and the zeros stay those of
    // the probe away: nothing has to notice the probe being taken up, which in the glass's middle no fit would (the
    // wrong zero is what keeps the fit from holding there). With no sign of one (a start with the probe in its
    // holder: the first zero has it all) it comes out at the first sign.
    if ((fits || present || moved) && dock_share > 0.02f) { // (moved: carried, the probe may have shifted in its holder, and what the zeros have of it is the field of before. fast_round)
      float now_along = 0; // (this docking's field along the teaching's: about its square)
      for (int n = 0; n < tmag::N; n++) {
        magArray.shiftBaseline(n, {dock_now[n].x * dock_share, dock_now[n].y * dock_share, dock_now[n].z * dock_share}); // what this docking put in (dock_now), not the teaching's
        now_along += dock_now[n].x * dock_field[n].x + dock_now[n].y * dock_field[n].y + dock_now[n].z * dock_field[n].z;
      }
      like += dock_share * now_along / whole, there += dock_share * now_along; // (the readings have that much more of it from this round on)
      dock_share = 0, from_here();
    }
    like += 0.02f * (there / whole - like);
    // ...and how much of them is NOT that field, against its size. The holder Kevin taught on 2026-12-20 is 0.4 mT at
    // the nearest sensors, and the locator FITS the probe lying in it, at the picture's edge: it was the pointer
    // there, and the ball and the drum had no say. So a fit does not rule the holder out any more: one whose
    // readings are the holder's field in shape as well as in size is the probe lying there (fit_round, the caller,
    // then shows no pointer). With nothing fitted the rule is as it was: a weak holder's field is mostly noise in shape.
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 b = magArray.baselineOf(n), d = dock_field[n], r = magArray.raw[n];
      const float p = there / whole, x = r.x - b.x - p * d.x, y = r.y - b.y - p * d.y, z = r.z - b.z - p * d.z;
      off += x * x + y * y + z * z;
    }
    unlike += 0.02f * (off / whole - unlike);
    const bool lies = like > 0.6f && like < 1.4f && (!fits || unlike < DOCK_UNLIKE);
    in_holder = lies && (present || fits);
    if (lies && fits) dock_place(locator.fix.rawMagnet.x, locator.fix.rawMagnet.y, true); // where the holder is, for the move (above): as the fit has the probe lying there
    if (const uint64_t at = dock_move_at; at && (t - at) / 1e6f < DOCK_MOVE_S + 0.2f) glow_version++; // (a picture of it every round it lasts, and one after it without)
    // At rest in it: a zero by itself (dock_rezero_s, above). How much of the holder's field the new zero has is
    // reckoned when it is there (the top of this function): all of it, unless the probe was taken up while it was
    // taken. Where the locator still holds the field of before for present, the rule above takes it out at once, and
    // the zeros are the probe-away ones again with the sensors' drift taken in. Either way is right.
    static uint64_t rest_since; // since when it has lain there with nothing to say otherwise (0: it has not)
    static uint64_t rest_held;  // since when such a zero has been due and not begun, the thing having just moved (0: none is held off)
    static bool rested;         // such a zero has been taken since the probe was last in use: the next one comes later
    const bool laid = lies; // its field is in the readings: the zeros are the probe-away ones
    const bool kept = !fits && !present && dock_share > 0.9f && fabsf(like) < 0.3f; // all of its field is in the zeros, and nothing shows
    // The move: the probe has gone in, or come out, when "in its holder" (either way) has been another for 0.15 s,
    // not counting the time a zero is being taken. The first there is to know is no move (a start with it lying there).
    static uint64_t other_since;
    if (docked < 0) docked = lies || kept;
    else if ((lies || kept) == (bool)docked || !magArray.baselineReady()) other_since = 0;
    else if (!other_since) other_since = t;
    else if (t - other_since >= 150000) {
      if (dock_edge < 0) { // no fit of it lying there has been seen yet: by the sensors that read the holder most
        float sx = 0, sy = 0, sw = 0;
        for (int n = 0; n < tmag::N; n++) {
          const Vec3 d = dock_field[n];
          const float w = (d.x * d.x + d.y * d.y + d.z * d.z) * (d.x * d.x + d.y * d.y + d.z * d.z);
          sx += w * magSensorPlaces[n].x, sy += w * magSensorPlaces[n].y, sw += w;
        }
        if (sw > 0) dock_place(sx / sw, sy / sw, false);
      }
      docked = !docked, other_since = 0, dock_move_in = docked, dock_move_at = t ? t : 1;
    }
    const float rest_s = dock_rezero_s, wait_s = laid && !rested ? rest_s : dock_again_s.load(); // (the first after use; then again and again)
    resting = laid || kept;
    if (fits && !lies) rested = false; // (in use: a fit that is not of the probe lying in its holder)
    // Not begun within a second of the thing moving (fast_round); ten seconds late at the most, for a thing that is never
    // still. The ten seconds are counted from when it was first held off, not from when it fell due (as first written,
    // 2026-12-30: "under wait_s + 10 s of lying there"). A move takes the holder's field out of the zeros (above), the
    // first wait is then the short one, and a thing that had lain there half a minute since its start was all at once
    // ten seconds overdue: picked up 25 s after the start and carried for two seconds, the zero was begun in the middle
    // of the carry, this docking's field was measured from it, and the pointer was 8 mm off when the probe was taken
    // up (40 s after the start: begun at the first jolt, 2.3 mm. check_tmag, "half a minute after its start").
    if (!(laid || kept) || rest_s <= 0 || wait_s <= 0 || !magArray.baselineReady()) rest_since = rest_held = 0;
    else if (!rest_since) rest_since = t;
    else if ((t - rest_since) / 1e6f < wait_s) rest_held = 0;
    else if (moved_at && t - moved_at < 1000000 && (!rest_held || t - rest_held < 10000000)) rest_held = rest_held ? rest_held : t ? t : 1;
    else {
      rest_held = 0;
      for (int n = 0; n < tmag::N; n++) itself_from[n] = magArray.baselineOf(n);
      itself_share = dock_share, itself_at = t, itself_p = itself_low = itself_high = there / whole;
      itself_first = !rested;
      magArray.startBaseline(), dock_counting = false, rest_since = 0, rested = true, dock_zeros++, away_at = 0;
    }
  }
  // The probe away: a zero by itself (dock_again_s, above). As one asked for: none of the holder's field is in it.
  {
    static uint64_t away_since; // since when nothing at all has shown (0: something does, or a zero is being taken)
    static bool away_rested;    // such a zero has been taken since the probe was last in use: the next one comes dock_again_s later
    const float first_s = dock_away_s, wait_s = away_rested ? dock_again_s.load() : first_s;
    if (away_at && away_done && !away_came && t - away_done < 1000000 && (fits || present)) away_back(), from_here(); // (a magnet within a second of it: it was on its way in)
    if (away_at && t - away_at > 8000000) away_at = away_done = 0, away_came = false; // (the locator may take a zero again, 2 s later, three times: each is looked at so)
    if (fits) away_rested = false;
    if (fits || present || resting || dock_share >= 0.1f || first_s <= 0 || wait_s <= 0 || (dock_step >= 1 && dock_step <= 4) || !magArray.baselineReady()) away_since = 0;
    else if (!away_since) away_since = t;
    else if ((t - away_since) / 1e6f >= wait_s && !(moved_at && t - moved_at < 1000000 && (t - away_since) / 1e6f < wait_s + 10)) {
      for (int n = 0; n < tmag::N; n++) away_from[n] = magArray.baselineOf(n);
      magArray.startBaseline(), dock_share = 0, dock_counting = false, away_since = 0, away_rested = true, away_zeros++;
      away_at = t ? t : 1, away_done = 0, away_came = false;
    }
  }
  // The zero kept (above): the probe-away one, which is the zero in use less what it has of the holder's field. Written
  // when that zero is known to be right and nothing has shown for five seconds; a minute apart at the least, and only
  // when it is another by 0.03 mT in all.
  // Quiet is nothing showing, or only the probe lying in its holder (it is how the probe mostly lies: seen as a magnet
  // no fit or one fit explains, never "nothing").
  // Until 2026-12-28 five seconds of the probe lying in its holder proved the zero as well, "told by its field's shape
  // over this very zero". A zero that is the probe-away one LESS the holder's field (the field taken out of a zero
  // that never had it: a start or a zero taken for the probe in its holder when it was not) shows that very shape
  // with the probe away, for as long as it is away: it was kept (check_tmag, "begun with the probe out of its holder":
  // "share 0.00 proven 0 in_holder 1", the kept zero 0.23 mT another than before), and every start after it, and every
  // zero asked for (dock_round, above), was held against a zero wrong by the whole of the holder's field. Now only a
  // zero that is KNOWN is kept: the probe in use over it; a start's, held against the kept one; one taken by itself
  // with the probe lying in its holder throughout, over zeros that were known themselves.
  // ponytail: "in use" is any fit that holds. A weak holder's field (0.05 mT) wrongly in or out of the zeros leaves
  // a fit that holds, 7 mm off, and that zero is kept; a strong one (Kevin's, 0.6 mT) leaves none. "zero away" is
  // the way out (fit_say): a zero taken for the probe away whatever is kept.
  if (fits && !in_holder) proven = true; // (the probe in use over this zero: had the probe been IN it, the locator would have taken it again)
  if (((fits || present) && !in_holder) || !magArray.baselineReady() || (dock_step >= 1 && dock_step <= 4) || itself_at) quiet_since = 0;
  else if (!quiet_since) quiet_since = t;
  else if (proven && t - quiet_since >= 5000000 && (!kept_at || t - kept_at >= 60000000)) {
    Vec3 zero[tmag::N];
    float moved = 0;
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 b = magArray.baselineOf(n), d = dock_taught ? dock_now[n] : Vec3{0, 0, 0};
      zero[n] = {b.x - dock_share * d.x + earth_now.x + fast_now[n].x, b.y - dock_share * d.y + earth_now.y + fast_now[n].y, b.z - dock_share * d.z + earth_now.z + fast_now[n].z}; // (as the sensors read with the thing held as it is now: the next start's zero is that, held some other way, and start_zero takes the difference off)
      moved += (zero[n].x - zero_kept[n].x) * (zero[n].x - zero_kept[n].x) + (zero[n].y - zero_kept[n].y) * (zero[n].y - zero_kept[n].y) + (zero[n].z - zero_kept[n].z) * (zero[n].z - zero_kept[n].z);
    }
    if (!zero_have || moved > 0.03f * 0.03f) zero_keep(zero), kept_at = t ? t : 1; // (a minute from one WRITING to the next. Until 2026-12-28 from one look to the next: a zero put right a few seconds after a look that found nothing to write waited out the minute, and a zero by itself with the probe away, which is not known to be right, came first)
  }
  was_fitting = fits, was_present = present, dock_resting = resting;
  now.docking = dock_step, now.dock_left_s = dock_step == 1 || dock_step == 3 ? fmaxf(0.0f, DOCK_STEP_S[dock_step] - waited) * dock_pace : 0;
  now.dock_most_mt = dock_most_mt, now.dock_most_at = dock_most_at + 1, now.dock_taught = dock_taught, now.dock_share = dock_share, now.in_holder = in_holder, now.dock_zeros = dock_zeros, now.away_zeros = away_zeros;
  now.docked = dock_taught ? docked : -1;
}

// ---- what all sixteen read alike: the earth's field, as the thing is held ----
// Kevin, 2026-12-28, the thing in his hands all evening: "still the zeroing is wonky. we need soe way to constantly
// adjust the zero so the probe is alway spot on without needing to run a rezero every boot". A zero is each sensor's
// reading with no magnet near: its own offset AND the earth's field through it, 0.05 mT in all, as the thing was held
// when the zero was taken. Held another way the earth's part is another: tilted twenty degrees, 0.02 mT an axis;
// turned over, up to 0.08. The probe over the glass's middle reads 0.05 to 0.1. On the sensors made of numbers
// (check_tmag, "turned"): every sensor moved alike by 0.02 mT under a probe held 20 mm over the glass's middle, and
// the fit is 6 mm off (2 px across, the rest in height: a hover that is a touch); by 0.05 mT and there is no pointer
// at all, for as long as the probe stays (a zero holds under a magnet); and turned with the probe AWAY, none for the
// locator's hold of a field no fit explains (half a minute, two if many sensors read it) and wrong after it.
// The start knew of this (start_zero, above: "what all the sensors moved by alike"). After the start nothing did.
// So that part is KEPT: `earth_now`, what all sixteen read alike beyond their zeros (the fit's frame, mT), taken off
// every reading before the array has it: the locator, the holder's rules and the zeros never see the thing turn.
// It is the median over the sensors, each axis by itself, of reading less zero less WHAT THE FIT SAYS THE MAGNET IS
// THERE (magFitDipoleField of the locator's fix; for half a second after its last fit too: the thing turned under a
// probe that has not gone anywhere, which is what breaks the fit), smoothed over five rounds. A median: the sensors
// by the holder with the probe lying in it, or the few the model fits badly, do not have the say.
// IT IS FOLLOWED ONLY WHILE THE THING TURNS, and for a little after (earth_round: "has the thing turned?", by the
// tilt sensor): the earth's field is the same all day, and what each sensor has of it changes when the thing is
// turned and at no other time. Lying on a desk, nothing here moves a reading, and every rule of the locator's and of
// the holder's is as it was. That keeps it out of what the middle one of sixteen cannot tell from the earth, all of
// it things that happen with the thing still: a probe hanging at the edge of reach, a magnet behind the sensors, a
// probe on its way, a weak holder's field. (Followed at all times it took those for the earth, a hundredth of a mT
// at a time: check_tmag's older lines said so, one after another.) While it is open it is followed
//   with a fit that has held for EARTH_FIT_SETTLES_US (or one half a second ago), while the probe is not on its way
//     somewhere (EARTH_SLOW_MM a round);
//   with the probe lying in its holder: always (as much of the taught field as the readings hold is taken off first);
//   with no fit: only while every sensor reads alike to EARTH_ALIKE_MT. No magnet near does that (one near reads more
//     on the sensors by it), so it is HELD from the round a probe comes, before the locator has said "a magnet"; and
//     with a magnet no fit explains for a second, a tenth as fast (earth_round says why);
// EARTH_FOLLOW of the way a round where they read alike by EARTH_SURE_MT or more, in proportion less of less (with
// no magnet a tenth of a second and it is there; under a fit, which takes part of what is wrong for the probe being
// elsewhere, a second or two), no more than EARTH_STEP_MT a round, and never further than EARTH_MOST_MT an axis from
// how the thing was held at the start (the earth's field turned right over is 0.13). While a zero of them all is
// taken it stands: the zero takes what is left.
// What it cannot tell: any other field alike on all sixteen that comes WHILE the thing is turned (carried past a
// steel shelf; a probe 100 mm off in the other hand). The first is the zeros' error while it lasts, and goes at the
// next turn; the second is looked at under the next fit (earth_round: `unsure`).
// Each sensor's OWN drift is the locator's still (its filter with no magnet, its audit under one: which finds a
// zero 0.06 mT wrong after a turn that was followed, a window later than with none: 472 s for 352); what is new
// here is only the part they all share.
// ponytail: begun while the thing is being turned, the tilt sensor's rate at rest is taken from that first reading,
// and the following stays open until the thing first lies still for a second (begun turning at 30 degrees a second
// and found again by the slew alone, it was open for five minutes: open is not wrong, only not as quiet). A thing
// that is never still for a second is found by the slew.
// "earth follow=SHARE" (0: off, the readings as they are read: as it was until 2026-12-28).
std::atomic<float> EARTH_FOLLOW{0.3f};
constexpr float EARTH_STEP_MT = 0.02f, EARTH_MOST_MT = 0.15f, EARTH_ALIKE_MT = 0.03f;
constexpr float EARTH_SURE_MT = 0.01f; // what they read alike is followed at the full share from this much; less of it, in proportion less (the middle one of sixteen is 0.002 mT of noise by itself, and followed at the full share that was left in the readings when a probe came: 0.0014 mT rms an axis, 0.005 at the most, on the sensors made of numbers)
constexpr float EARTH_TURN_DEG = 3.0f, EARTH_LEAN_G = 0.03f; // the thing has turned: by so many degrees since the following was last opened (0.003 mT of the earth's field an axis: a millimetre of the pointer at a hover), or, a part with no rate of turn, down another way by so much
constexpr float EARTH_REST_SLEW = 0.1f; // the rate of turn at rest is followed by this much a second, degrees a second...
constexpr float EARTH_STILL_DPS = 2.0f; // ...and taken whole from a second in which no axis' rate went this far, degrees a second (an MPU's own noise is under one; a hand that turns the thing is never that steady)
constexpr int EARTH_STILL_ROUNDS = 100;
constexpr uint64_t EARTH_TURN_US = 2500000; // ...and for how long after that the earth's field is followed (and of the first fit after it was followed with none)
constexpr float EARTH_SLOW_MM = 0.6f; // under a fit it is followed while the fitted magnet goes no more than this a round (60 mm a second): slower than a hand going somewhere, faster than what a turn of the thing makes a held probe seem to do
constexpr uint64_t EARTH_STUCK_US = 1000000; // a magnet no fit explains for this long: see earth_round
constexpr uint64_t EARTH_FIT_SETTLES_US = 400000; // under a fit it is followed once the fits have held this long (check_desk's magnet, put there in one round, was 2.4 mm too high a third of a second on while its first fits were followed)
// ---- ...and the compass's word on it ("compass fit=1": Kevin, 2026-12-28, "optionally use the compass in the
// magnetometer fit") ----
// The tilt chip's compass (tilt.h) reads the earth's field at one place forty times finer than a sensor of the sixteen
// does (0.5 uT a reading for their 19), and the calibration asked for by hand (desk/iron.py) knows how its axes lie
// in the fit's: "compass map=" (nine numbers, rows) times the compass's reading with its own field off, a ball made
// of it and squared (tilt_now.chip_earth: the CHIP's axes, uT, which no turn of the picture changes) is the earth's
// field in the fit's frame, mT, as a middling sensor of the sixteen reads it. "compass size=FIELD RMS": that ball's
// radius, and what the calibration's readings lay off it, uT.
// What is taken from it is the CHANGE between two of its readings (it gives one every eighth round: 80 ms), never the
// field itself: the zeros move, and with them what earth_now is counted from. And only where that change is the
// earth's:
//   - both readings ON ITS BALL (within 6 uT of FIELD, or four times RMS): a probe near the chip, or lying in its
//     holder, takes it off, and then it says nothing;
//   - the thing TURNING (earth_round's own windows, by the rate of turn): a compass that changes with the thing still
//     is a magnet on its way. (A window opens some rounds into a turn: what the compass changed by in the quarter of
//     a second before it does is the turn's beginning, and is taken with it);
//   - NO PROBE IN USE over the glass (a fit of one that does not lie in its holder): there what the fit leaves over
//     is the only word, as before;
//   - no gap in its readings (a zero of them all being taken, the following switched off): the first after one is
//     held against nothing.
// Its word then TAKES THE PLACE of what the rule in earth_round followed of that same change since the reading it is
// held against (the sixteen saw the change too, a round at a time, and their middle one has been followed
// meanwhile): of as much of that as lies along the compass's change and is no more than it, so the same change is
// not taken twice, and what the rule has put right beyond it stands (the compass's gains are not the sixteen's:
// 2 to 13 % apart on Kevin's, 2026-12-28). The rule itself is as it was, and goes on correcting.
// A change under COMPASS_LEAST_MT is left to grow (two readings' own noise is 0.7 uT: taken each time, that would be
// a walk). No more than EARTH_MOST_MT an axis in all, as the rule; but not the rule's EARTH_STEP_MT a round, which
// eases in a guess: this is a measurement, and a hand's fastest turn (300 degrees a second) is 0.02 mT between two
// of its readings.
// ITS AGE: a reading is used in the round it is read (tilt.h reads it in that round), with the sixteen's of the same
// round; in the seven rounds between two of them the rule follows as it always did. So nothing is turned forward by
// the rate of turn (which would need the picture's turn undone to be in the chip's axes, and the chip's own rate at
// rest known): check_tmag has what the rounds between cost.
// Off as it comes ("compass fit=0"): none of this runs, and every round is as it was.
std::atomic<int> COMPASS_FIT{0};
std::atomic<float> COMPASS_MAP[9] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}, COMPASS_SIZE{0.0f}, COMPASS_RMS{0.0f};
constexpr float COMPASS_LEAST_MT = 0.0015f;
constexpr uint64_t COMPASS_GAP_US = 250000; // its readings come 80 ms apart: one after this long is held against nothing; and a change with the thing still waits no longer than this for a turn's window
std::atomic<uint64_t> compass_said_at{0};   // the fit's clock when its word last moved earth_now (0: never). For the status line
void earth_round(bool lies) { // after the locator's round. lies: the probe is in its holder
  static Vec3 beyond[tmag::N], model[tmag::N]; // each sensor's reading beyond its zero and the fitted magnet, smoothed; the fitted magnet's field at it, as last fitted
  static bool begun;
  static uint64_t model_at;
  const float follow = EARTH_FOLLOW;
  earth_follows = false;
  if (follow <= 0) return void(earth_now = {0, 0, 0});
  if (!magArray.baselineReady() || (dock_step >= 1 && dock_step <= 4)) return void(begun = false); // (a zero is being taken; or the holder is being taught, and what the probe reads on its way in is the teaching's to read whole)
  const MagProbeFix &fix = locator.fix;
  const uint64_t t = fit_clock_us();
  // HAS THE THING TURNED? The earth's field is the same field all day: what each sensor has of it changes when the thing
  // is turned, and at no other time. The tilt sensor says so (tilt.h), by its rate of turn summed up: the angle the
  // thing has turned by, each axis by itself, less the rate it shows at rest (its own offset, up to 5 degrees a second
  // on an MPU: what it read through a second of lying still, EARTH_STILL_DPS; and between such seconds followed a
  // tenth of a degree a second each second, toward whichever side the rate is on, so the middle of what it reads and
  // not a turn's share of it). Each EARTH_TURN_DEG it has turned by opens the following for EARTH_TURN_US. A hand's tremor sums to
  // nothing; a thing on a desk never opens it, and has the readings exactly as it had them before any of this (every
  // rule of the locator's and the holder's as it was). A part with no rate of turn (an accelerometer alone) opens it
  // when down goes another way by EARTH_LEAN_G: any jolt, and a turn about the way down not at all.
  // With no tilt sensor answering, or one that reads wrong, there is nothing to say when: NOTHING is followed, and
  // the readings are as they are read. (Followed then wherever the locator saw no magnet, a weak magnet far in front
  // of the panel, which all sixteen read nearly alike, went into it in the rounds the locator let go of it: check_tmag's
  // "57 mm in front" held it in 871 rounds of 1000 for 900.)
  static float down_rest[3], turn[3], turn_ref[3]; // (spin_rest: above, with earth_now)
  static float still_lo[3], still_hi[3], still_sum[3]; // the rates of turn of this second: their least, their most, their sum
  static int still_n;
  static uint64_t turned_at, looked_at;
  static bool tilt_begun;
  const int has = tilt_now.has;
  const bool chip = tilt_now.there && !(has & 8);
  if (chip) {
    const float dt = looked_at ? fminf((t - looked_at) / 1e6f, 0.05f) : 0;
    float far = 0, lean = 0;
    for (int a = 0; a < 3; a++) {
      const float rate = tilt_now.spin[a], down = tilt_now.down[a];
      if (!tilt_begun) spin_rest[a] = rate, down_rest[a] = down, turn[a] = turn_ref[a] = 0, still_n = 0;
      if (!still_n) still_lo[a] = still_hi[a] = rate, still_sum[a] = 0;
      still_lo[a] = fminf(still_lo[a], rate), still_hi[a] = fmaxf(still_hi[a], rate), still_sum[a] += rate;
      spin_rest[a] += (rate > spin_rest[a] ? EARTH_REST_SLEW : -EARTH_REST_SLEW) * dt;
      turn[a] += (rate - spin_rest[a]) * dt;
      far += (turn[a] - turn_ref[a]) * (turn[a] - turn_ref[a]), lean = fmaxf(lean, fabsf(down - down_rest[a]));
      down_rest[a] += 0.005f * (down - down_rest[a]);
    }
    tilt_begun = true;
    if (++still_n >= EARTH_STILL_ROUNDS) { // a second in which no axis' rate went EARTH_STILL_DPS: the thing lay still, and what it read is its rate at rest
      if (still_hi[0] - still_lo[0] < EARTH_STILL_DPS && still_hi[1] - still_lo[1] < EARTH_STILL_DPS && still_hi[2] - still_lo[2] < EARTH_STILL_DPS)
        for (int a = 0; a < 3; a++) spin_rest[a] = still_sum[a] / still_n;
      still_n = 0;
    }
    if (has & 1 ? far > EARTH_TURN_DEG * EARTH_TURN_DEG : lean > EARTH_LEAN_G) {
      turned_at = t ? t : 1, memcpy(turn_ref, turn, sizeof turn_ref);
      if ((has & 1) && MOVED_DPS > 0 && !(MOVED_IN_USE == 0 && in_use_at && t - in_use_at < FAST_TAP_US)) moved_now(t); // (a turn too slow for fast_round's own look. Not by the force alone: `lean` stands for seconds after the thing has come to rest another way up. Nor, at "moved in use=0", with the probe in use: the window is open and the earth's term followed as ever, and no latch is set)
    }
  } else tilt_begun = false;
  looked_at = t ? t : 1;
  // ...AND WHAT WAS FOLLOWED WITH NO FIT TO GO BY IS LOOKED AT UNDER THE NEXT FIT (`unsure`): the middle one of sixteen
  // cannot tell the earth from a probe 100 mm off, which all of them read nearly alike (the thing picked up with the
  // probe in the other hand: up to 0.03 mT of the probe went into it, and stayed when the thing came to rest); and
  // with the probe lying in its holder it is right to 0.005 mT, no nearer (turned over with it there and taken up:
  // 2 mm off at a hover for as long as the thing then lay still). The first fit that holds the probe in use says
  // where the probe is; for EARTH_TURN_US of it the following is open again, turned or not.
  // The same after a start that had a magnet in its zero (start_zero's third case: what all the sensors moved by was
  // guessed with the probe's field among it), tilt sensor or none.
  static bool unsure, start_seen;
  if (!start_seen) start_seen = true, unsure = zero_start == 2;
  if (const int told = earth_told; told) { // a fast zero of each sensor, taken at rest (fast_round): the readings have stepped, and what is left of a turn's window would follow only its own noise (with the probe in its holder, 0.005 mT of it)
    earth_told = 0, begun = false, turned_at = 0;
    if (told > 1) unsure = true; // (taken with the probe away: a far probe may be in it, and the first fit looks)
  }
  const bool turning = chip && turned_at && t - turned_at < EARTH_TURN_US;
  static uint64_t fitted_since; // since when there has been a fit to go by (a round or two without one in between is no end of it)
  static Vec3 was_at;
  static float pace_mm = 99; // how far the fitted magnet goes in a round, smoothed
  if (fix.present && fix.valid) {
    for (int n = 0; n < tmag::N; n++) model[n] = magFitDipoleField(magArray.position[n], fix.rawMagnet, {fix.axis.x * fix.strength, fix.axis.y * fix.strength, fix.axis.z * fix.strength});
    model_at = t ? t : 1;
    const float gone = sqrtf((fix.rawMagnet.x - was_at.x) * (fix.rawMagnet.x - was_at.x) + (fix.rawMagnet.y - was_at.y) * (fix.rawMagnet.y - was_at.y) + (fix.rawMagnet.z - was_at.z) * (fix.rawMagnet.z - was_at.z));
    pace_mm += 0.2f * (fminf(gone, 20.0f) - pace_mm), was_at = fix.rawMagnet;
  }
  bool fitted = fix.present && model_at && t - model_at < 500000;
  if (fitted && !(fix.present && fix.valid)) { // no fit this round: the last one's magnet stands for it only while the readings are still mostly that magnet (taken away, it is not to be taken off them)
    float with = 0, without = 0;
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 b = magArray.baselineOf(n), r = magArray.raw[n], m = model[n];
      without += (r.x - b.x) * (r.x - b.x) + (r.y - b.y) * (r.y - b.y) + (r.z - b.z) * (r.z - b.z);
      with += (r.x - b.x - m.x) * (r.x - b.x - m.x) + (r.y - b.y - m.y) * (r.y - b.y - m.y) + (r.z - b.z - m.z) * (r.z - b.z - m.z);
    }
    fitted = with < 0.5f * without;
  }
  static bool was_fitted;
  if (fitted != was_fitted) begun = false, was_fitted = fitted, fitted_since = t; // (what was smoothed with the magnet in it, or with it taken off, is no measure of the other: afresh)
  float axis[3][tmag::N];
  int count = 0;
  // With no fit, what the readings have of the HOLDER's field is not the earth's either (the probe lying in it, or on
  // its way: a weak holder's field is on every sensor, and the middle one of sixteen has its share): as much of the
  // taught field as the readings hold along it is taken off them first.
  float held = 0;
  if (dock_taught && !fitted) {
    float there = 0, whole = 0;
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 b = magArray.baselineOf(n), d = dock_field[n], r = magArray.raw[n];
      there += (r.x - b.x) * d.x + (r.y - b.y) * d.y + (r.z - b.z) * d.z, whole += d.x * d.x + d.y * d.y + d.z * d.z;
    }
    held = whole > 0 ? there / whole : 0;
  }
  for (int n = 0; n < tmag::N; n++) {
    if (!magArray.fresh[n]) continue;
    const Vec3 b = magArray.baselineOf(n), r = magArray.raw[n], m = fitted ? model[n] : Vec3{held * dock_field[n].x, held * dock_field[n].y, held * dock_field[n].z}, here = {r.x - b.x - m.x, r.y - b.y - m.y, r.z - b.z - m.z};
    beyond[n] = begun ? Vec3{beyond[n].x + 0.2f * (here.x - beyond[n].x), beyond[n].y + 0.2f * (here.y - beyond[n].y), beyond[n].z + 0.2f * (here.z - beyond[n].z)} : here;
    axis[0][count] = beyond[n].x, axis[1][count] = beyond[n].y, axis[2][count] = beyond[n].z, count++;
  }
  begun = true;
  // The compass's word (above: "compass fit=1"), in the round it gives a reading.
  static unsigned compass_seen;   // how many readings it had given when last looked at
  static Vec3 compass_was;        // the reading the next one is held against: the fit's frame, mT
  static bool compass_on;         // ...and every one since lay on its ball
  static uint64_t compass_at, compass_was_at; // when its last reading was looked at; when compass_was was taken
  static float since[3];          // what the rule below has stepped by since compass_was
  if (!COMPASS_FIT) compass_on = false, since[0] = since[1] = since[2] = 0;
  else if (const unsigned given = tilt_now.fields; given != compass_seen) {
    compass_seen = given;
    const float b[3] = {tilt_now.chip_earth[0], tilt_now.chip_earth[1], tilt_now.chip_earth[2]}, field = COMPASS_SIZE;
    const bool on = chip && (has & 2) && !(has & 4) && field > 0 && fabsf(sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]) - field) <= fmaxf(6.0f, 4 * COMPASS_RMS);
    float is[3];
    tilt::through(COMPASS_MAP, b, is);
    const float word[3] = {is[0] - compass_was.x, is[1] - compass_was.y, is[2] - compass_was.z}, size2 = word[0] * word[0] + word[1] * word[1] + word[2] * word[2];
    const bool enough = size2 >= COMPASS_LEAST_MT * COMPASS_LEAST_MT;
    bool take = true; // this reading is the one the next is held against
    if (!(on && compass_on && t - compass_at < COMPASS_GAP_US) || (fitted && !lies)) {} // off its ball, or after a gap, or a probe in use over the glass: it says nothing
    else if (turning) {
      if (enough) {
        // (of what the rule followed since: as much as lies along this change, and no more than it, is this change seen twice)
        const float twice = fminf(1.0f, fmaxf(0.0f, (since[0] * word[0] + since[1] * word[1] + since[2] * word[2]) / size2));
        float *const now[3] = {&earth_now.x, &earth_now.y, &earth_now.z};
        float moved[3];
        for (int a = 0; a < 3; a++) {
          const float to = fminf(EARTH_MOST_MT, fmaxf(-EARTH_MOST_MT, *now[a] + word[a] * (1 - twice)));
          moved[a] = to - *now[a], *now[a] = to;
          for (int k = 0; k < count; k++) axis[a][k] -= moved[a]; // (this round's, which the rule below is about to look at)
        }
        for (int n = 0; n < tmag::N; n++) beyond[n] = {beyond[n].x - moved[0], beyond[n].y - moved[1], beyond[n].z - moved[2]}; // (the next readings come with that much less)
        unsure = true; // (followed with no fit of the probe in use to go by: the first one looks at it, as with the rule's own)
        compass_said_at = t ? t : 1;
      } else take = false; // (too small to tell from its own noise: left to grow)
    } else if (enough && t - compass_was_at < COMPASS_GAP_US) take = false; // changed with the thing still: held, for a turn's window opens some rounds into the turn (3 degrees of it, and the rate of turn is read every fourth round). No window in a quarter of a second: it was a magnet on its way
    if (take) compass_was = {is[0], is[1], is[2]}, compass_was_at = t, since[0] = since[1] = since[2] = 0;
    compass_on = on, compass_at = t;
  }
  if (count < tmag::N / 2) return; // (too few read this round for a middle one to mean anything)
  float alike[3];
  for (int a = 0; a < 3; a++) std::sort(axis[a], axis[a] + count), alike[a] = (axis[a][(count - 1) / 2] + axis[a][count / 2]) / 2;
  float pace = follow;
  static uint64_t unfitted_since; // since when a magnet has been there that no fit explains (0: there is none such)
  if (!fix.present || fitted) unfitted_since = 0;
  else if (!unfitted_since) unfitted_since = t ? t : 1;
  static uint64_t used_since; // since when a fit has held the probe somewhere other than in its holder
  if (!fitted || lies) used_since = 0;
  else if (!used_since) used_since = t ? t : 1;
  if (unsure && used_since && t - used_since > EARTH_TURN_US + EARTH_FIT_SETTLES_US) unsure = false; // (looked at: below)
  if (!(earth_follows = turning || (unsure && used_since))) return; // (all of the above is kept up shut or open: what was fitted where and since when, how fast it goes, what each sensor reads beyond it)
  if (fitted) {
    if (pace_mm > EARTH_SLOW_MM) return; // the probe is on its way somewhere: the fit is of readings an eighth of a second old where they are weak (the locator's smoothing), and what it leaves over of this round's is the way gone since, not the earth
    if (t - fitted_since < EARTH_FIT_SETTLES_US) return; // a probe just come: its first fits are still finding it, and what they leave over is not the earth (held: it was right before the probe came)
  } else if (!lies || (FAST_S > 0 && (held < 0.6f || held > 1.4f))) { // (...or `lies` is stale: it is dock_round's, smoothed over half a second, and this round's readings no longer hold the holder's field. Taken up within a turn's window, the wand's own field was followed for those rounds: check_tmag, "carried". Not with "fast zero=0", which is the fit as it was to the last digit: there `lies` is believed, as it was)
    // no fit says where a magnet is: followed only while every sensor reads alike. (With "no magnet" too: a probe put there is in the readings a round or two before the locator says so, and the middle one of sixteen would have its field)
    bool all = true;
    for (int n = 0; n < tmag::N && all; n++)
      if (const float x = beyond[n].x - alike[0], y = beyond[n].y - alike[1], z = beyond[n].z - alike[2]; magArray.fresh[n]) all = x * x + y * y + z * z <= EARTH_ALIKE_MT * EARTH_ALIKE_MT;
    // ...but for a magnet that has gone unexplained for EARTH_STUCK_US: the thing was turned while the probe hung at the
    // edge of reach, and with the earth's field that wrong no fit will ever hold it (check_tmag: no pointer for as long
    // as the probe stayed). Then the middle one of sixteen is followed after all, a tenth as fast: what it has of the
    // probe's own field is under 0.02 mT, far less wrong than what holds the fit off, and a fit puts it right.
    if (!all && !(unfitted_since && t - unfitted_since > EARTH_STUCK_US)) return;
    if (!all) pace = follow / 10;
  }
  pace *= fminf(1.0f, sqrtf(alike[0] * alike[0] + alike[1] * alike[1] + alike[2] * alike[2]) / EARTH_SURE_MT);
  if (!fitted || lies) unsure = true; // (with no fit, or with one of the probe lying in its holder, which is hardly a fit: the first one of the probe in use looks at it)
  float *const now[3] = {&earth_now.x, &earth_now.y, &earth_now.z};
  float step[3];
  for (int a = 0; a < 3; a++) {
    const float to = fminf(EARTH_MOST_MT, fmaxf(-EARTH_MOST_MT, *now[a] + fminf(EARTH_STEP_MT, fmaxf(-EARTH_STEP_MT, pace * alike[a]))));
    step[a] = to - *now[a], *now[a] = to;
    since[a] += step[a]; // (for the compass's next word: above)
  }
  for (int n = 0; n < tmag::N; n++) beyond[n] = {beyond[n].x - step[0], beyond[n].y - step[1], beyond[n].z - step[2]}; // (the next readings come with that much less)
}

// ---- moved: a fresh zero of each sensor within a second of the thing coming to rest ----
// Kevin, 2026-12-29: "the probe tracking is fine until I move the board and then it's way off", "we don't need those
// super long 20s waits on the rezero". Until then the part all sixteen share was followed while the thing TURNED
// (above), and that was all: slid, or set down on a bench whose steel reads another at every sensor, nothing had a
// fresh zero for 20 s (in the holder), 30 s (away) or the locator's hold (check_tmag, "moved": 4 to 7 mm off for as
// long as the wand was then in use).
// THE LATCH (`moved`): set when the tilt sensor's REST IS BROKEN (its force or rate of turn another by MOVED_G or
// MOVED_DPS within one window, below, after a window within them) or REACHED (the first window within them again: set
// down); by any move beyond a hand's own (HAND_G, HAND_DPS); by the earth's own windows (a slow turn, where the chip
// has a rate of turn); and by "moved" said (fit_say: a relay's coil held in or let go). With no tilt chip answering
// nothing sets it but the saying. It stays until a zero has been taken, or a window says there is none to take.
// THE WINDOW: FAST_S of rounds, one after another, of each sensor's reading as it is read less fast_now. STEADY: its
// two halves' means are FAST_STEADY_MT apart or less, rms over the 48 axes, and no axis by three times that. That is
// what says the thing is at rest enough, the SENSORS' own word: a thing held in a hand never rests by the tilt sensor
// (Kevin's on 2026-12-28, held: the force 0.03 to 0.11 g another from one look to the next, 0.3 s apart), and a
// window that began again at every such look never came (check_tmag, "held": 3.6 mm off for as long as it was held).
// Only a move beyond HAND_G or HAND_DPS within the window begins it again ("moved hand g=", "moved hand dps="; 0: at
// MOVED_G, MOVED_DPS, as a thing on a bench). The window a rest was broken in is not used: the move began in it.
// With the latch set, a steady window with no fit of the probe in use in it gives the zero:
//   THE PROBE IN ITS HOLDER (dock_round says so, every round of it): as much of this docking's field as the readings
//     hold is taken off them; at the sensors the holder hardly reaches (under FAST_HOLDER_MT taught) what is left is
//     that sensor's own; at the ones by the holder, where a probe shifted in it and the bench cannot be told apart,
//     the plane through the others. (And moved, the holder's field comes out of the zeros at once: dock_round.)
//     (FAST_HOLDER_MT was 0.03 until 2026-12-30. The plane wants two such sensors in the holder's own row, and his
//     holder as taught on 2026-12-27 has exactly two under that, the nearer one at 0.0275: taught a tenth stronger,
//     which a millimetre of seat is, no zero was ever taken here. At 0.05 there are three, and it holds from 0.8 to
//     1.5 times his field: check_tmag.)
//   THE PROBE AWAY: no sensor reads FAST_AWAY_MT beyond its zero, and what they read is the bench's by its SHAPE: it
//     leaves FAST_BUMP_MT or less, rms, of a plane across the two rows (each axis its own). His wand over the glass's
//     middle leaves 0.019 at 40 mm, 0.010 at 60, 0.006 at 80, 0.004 at 100 (check_tmag, in the sensors' noise, which
//     alone leaves 0.003): a magnet at 40 and 60, where nothing is taken; the bench's from 100, where 0.02 mT of it
//     goes into the zero. ("fast odd=N" leaves the N sensors that fit the plane worst out of it: a relay or a screw by
//     one sensor is then no magnet, and neither is a wand hanging beyond a corner. 0 as it comes.)
//   Under FAST_AGAIN_MT rms in all, and FAST_ALIKE_MT in what they read alike, there is nothing to take, and the zeros
//   stand. So they do when the readings do not differ, sensor from sensor, from the last steady window before the
//   move (a knock on the bench, or a turn in the hand, with the probe held 100 mm up: its field was there before, and
//   is not the move's).
// The bars against the real sixteen (110 quiet half seconds of 2026-12-28, replayed): a window's halves 0.0064 apart
// at the most (0.019 the worst axis), 0.0042 off a plane, 0.0044 in all, 0.0028 alike.
// A TAP IS NO MOVE (2026-12-30). The wand tapped on the glass jolts the tilt chip, and so does a click's relay: the
// panel's own recording of 2026-12-28, the thing lying flat on a desk, has the force 0.04 to 0.25 g off in 6 of 228
// looks through a minute of the wand at the glass, and in none of the 202 after it. Each was a latch. With the wand
// in use every window is a used one, so there is no steady window from before to hold the next against, and the
// first steady half second after the wand lifted took what was there: the wand itself, resting 100 mm up, which no
// shape tells from a bench (0.02 mT: back at the glass the pointer was gone for a tenth of a second and 3 mm off,
// 2.4 mm on average through twelve taps where it had been 0.6; check_tmag, "tapped"). So while a fit holds the probe
// in use, and for FAST_TAP_US after, the force sets no latch, whatever its size; nor does its coming to rest again.
// A turn still does: the rate beyond a hand's own (HAND_DPS; at "moved hand dps=0", beyond MOVED_DPS), or the
// earth's own windows (3 degrees).
// "moved in use=N" says what of the tilt chip is a move while the probe is in use, so that it can be tried on the
// panel without a build: 1, as above, and as it comes; 2, any jolt, the force too (as until this rule: the twelve
// taps, 3.3 mm off where 1 has 0.7); 0, nothing, not a turn either, and the earth's windows open as ever but set no
// latch (turned by five degrees under the wand in each of twelve uses, the wand resting 100 mm over the glass
// between, 1 has it 2.4 mm off, the wand taken into a zero at its rest, and 0 has 1.3, which is "fast zero=0"'s; but
// a slide with a turn in it under the wand is then no move, 3.6 mm where 1 has 0.7: the earth's rule takes what all
// read alike of it, and the rest waits for the locator). A said "moved" is one at any setting. check_tmag has a line
// for each.
// ponytail: so a slide under a wand in use, with no turn in it, is no move any more, and what the bench reads another
// waits for the locator as it did before 2026-12-29 (check_tmag: 6.9 mm off again where the first night's rule had
// 0.6). A tap is one look of the chip and a slide is five: if that shows, tell them apart by how long the force is off.
// IT HEALS ("fast heal=1"; OFF AS IT COMES since 2026-12-30): a zero taken with the probe away is DOUBTED until a fit
// has held the probe in use for the earth's look, or the probe lies in its holder. While it is, a steady window of the
// bench's shape that reads FAST_AGAIN_MT or more is taken too (the far probe has gone), and the first fit looks at
// what all read alike (earth_round: `unsure`).
// Off, because the doubt takes whatever comes as readily as what goes: the thing slid, its zero taken rightly, and the
// wand on its first way in pausing a second 100 mm over the glass was taken into a second zero with no move at all;
// 2.9 s of use then ended the doubt with that zero in place: 3 to 4 mm off at first and 2 mm for as long as it was in
// use with breaks under half a minute (check_tmag, "the first use after a move": 0.5 mm with it off). What it gives
// up: slid with the wand hanging 100 mm over, the wand is in that zero until the older rules take it out (3.5 mm off
// where the heal had 1.3).
// "MOVED" SAID: the step itself, the first steady window after the saying less the last one before it, whatever its
// shape; within two seconds, else as any move. Not where a sensor's step is beyond the bar ("fast away=", 0.15 mT: a
// coil's own is 0.1 at the sensors by it): more than a coil came, and it is left to the rules for any move.
// ponytail: a wand that comes to hang where no fit holds it within those two seconds, and reads under the bar, is in
// the step (check_tmag: at the edge of reach 0.07 mT of it, 10 mm off after). The shape cannot say: a coil's field is
// a bump too. If that shows: the step only from the first whole window after the saying (a coil's is there in two
// rounds, a wand's way in is not), at the cost of a saying lost to one sensor's misreading in that window.
// ponytail: a bench or a relay that reads another by a BUMP is a magnet to the shape and waits for the locator, as
// before; so does a said step with the wand in use. If that shows: "fast odd=", or the relay's field taught as the
// holder's is.
// ponytail: held in a hand and carried gently (no jolt of HAND_G, no turn of 3 degrees), nothing latches, and what
// the new place reads another waits as before. If that shows: latch on a steady window that differs from the last.
// "moved g=", "moved dps=" (0: that part of the tilt sensor sets no latch), "moved hand g=", "moved hand dps=",
// "moved in use=0|1|2" (1 as it comes),
// "fast zero=SECONDS" (0: none of this, the fit as it was on 2026-12-28 to the last digit, and every fast zero taken
// since the last zero of them all given back), "fast away=MT" (0: never with the probe away), "fast bump=MT",
// "fast steady=MT", "fast odd=N", "fast heal=0|1" (0 as it comes).
std::atomic<float> FAST_AWAY_MT{0.15f}, FAST_BUMP_MT{0.006f}, FAST_STEADY_MT{0.010f};
std::atomic<int> FAST_HEAL{0}, FAST_ODD{0};
std::atomic<bool> ask_moved{false};
constexpr float FAST_AGAIN_MT = 0.006f, FAST_ALIKE_MT = 0.004f, FAST_HOLDER_MT = 0.05f;
constexpr uint64_t FAST_SAID_US = 2000000;
int fast_zeros; // such zeros since the start
bool fast_doubt;
// Each axis of `v` as a plane across the sensors in `use`, at all sixteen.
static void fast_plane(const Vec3 *v, uint16_t use, Vec3 *plane) {
  double a[3][3] = {}, b[3][3] = {};
  for (int n = 0; n < tmag::N; n++) {
    if (!(use >> n & 1)) continue;
    const double g[3] = {1, magArray.position[n].x / 70, magArray.position[n].y / 70}, of[3] = {v[n].x, v[n].y, v[n].z};
    for (int i = 0; i < 3; i++)
      for (int j = 0; j < 3; j++) a[i][j] += g[i] * g[j], b[i][j] += g[i] * of[j];
  }
  const double c[3][3] = {{a[1][1] * a[2][2] - a[1][2] * a[2][1], a[0][2] * a[2][1] - a[0][1] * a[2][2], a[0][1] * a[1][2] - a[0][2] * a[1][1]},
                          {a[1][2] * a[2][0] - a[1][0] * a[2][2], a[0][0] * a[2][2] - a[0][2] * a[2][0], a[0][2] * a[1][0] - a[0][0] * a[1][2]},
                          {a[1][0] * a[2][1] - a[1][1] * a[2][0], a[0][1] * a[2][0] - a[0][0] * a[2][1], a[0][0] * a[1][1] - a[0][1] * a[1][0]}};
  const double det = a[0][0] * c[0][0] + a[0][1] * c[1][0] + a[0][2] * c[2][0];
  for (int n = 0; n < tmag::N; n++) {
    const double g[3] = {1, magArray.position[n].x / 70, magArray.position[n].y / 70};
    float at[3] = {0, 0, 0};
    for (int axis = 0; axis < 3 && fabs(det) > 1e-9; axis++)
      for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) at[axis] += (float)(g[i] * c[i][j] * b[j][axis] / det);
    plane[n] = {at[0], at[1], at[2]};
  }
}
void fast_round(bool in_use, Vec3 earth_was) { // after earth_round. in_use: a fit holds the probe somewhere other than in its holder; earth_was: earth_now as this round's readings had it taken off
  static Vec3 sum[2][tmag::N], before[tmag::N]; // this window's readings less fast_now, its two halves; the last steady window's mean, less the earth's term as it then was (a turn that was followed is no change)
  static int rounds;
  static uint16_t who; // the sensors that answer, this window
  static bool used, lain, lay, before_ok, tilt_begun; // in this window: a fit of the probe in use; it lay in its holder in every round, in any
  static float lo[6], hi[6], last[6]; // the tilt sensor's force and rate of turn in this window, their least and most; and as they were a round ago (a new window begins from those: a step between two windows is a move too)
  static bool fresh_window;
  static bool quiet = true, rested = true; // the tilt sensor in this window so far: within MOVED_G and MOVED_DPS; and in the last whole window (a thing lying somewhere: so it starts)
  static bool mid; // rest was broken within this window, a move's first: it is not one a zero is taken from, nor one that says there is nothing to take
  static uint64_t said_at, used_since;
  static bool tapped; // rest was last broken by a tap (below): its coming to rest again is no move either
  static uint32_t zeros_seen;
  const uint64_t t = fit_clock_us();
  const float seconds = FAST_S;
  const auto again = [&] { rounds = 0, used = lay = false, lain = true, fresh_window = quiet = true, mid = false; };
  if (seconds <= 0) { // none of this: the fit as it was, and every fast zero since the zeros in use were taken given back (a wrong one is undone by the lever; what those zeros were taken with stays, or they would be wrong by it)
    for (int n = 0; n < tmag::N; n++) fast_now[n] = fast_zeroed[n];
    return void((moved = fast_doubt = before_ok = tapped = false, said_at = in_use_at = 0, ask_moved = false, again()));
  }
  if (in_use && !used_since) used_since = t ? t : 1;
  if (!in_use) used_since = 0;
  if (in_use) in_use_at = t ? t : 1;
  if (used_since && t - used_since > EARTH_TURN_US + EARTH_FIT_SETTLES_US) fast_doubt = false; // (in use, and looked at: earth_round)
  if (ask_moved.exchange(false)) moved_now(t), said_at = t ? t : 1, again(); // (`before` stays: the step is counted from it)
  if (const bool chip = tilt_now.there && !(tilt_now.has & 8); chip) {
    const float g = MOVED_G, dps = tilt_now.has & 1 ? MOVED_DPS.load() : 0.0f, hand_g = HAND_G, hand_dps = HAND_DPS;
    bool stirred = false, went = false, swung = false; // beyond rest; beyond a hand's own tremor; and that by the rate of turn
    for (int a = 0; a < 6; a++) {
      const float v = a < 3 ? tilt_now.down[a].load() : tilt_now.spin[a - 3].load(), bar = a < 3 ? g : dps, far = fmaxf(bar, a < 3 ? hand_g : hand_dps);
      if (!tilt_begun) lo[a] = hi[a] = last[a] = v;
      if (fresh_window) lo[a] = hi[a] = last[a];
      lo[a] = fminf(lo[a], v), hi[a] = fmaxf(hi[a], v), last[a] = v;
      const bool turns = a >= 3 && fabsf(v - spin_rest[a - 3]) > fmaxf(far, 10 * bar); // (a rate that stands at ten times the bar beyond the chip's own at rest, which earth_round keeps: an MPU's may be 20 degrees a second by its sheet, and counted from nothing that was a turn in every round, a latch for ever and never a window)
      const bool far_off = bar > 0 && (hi[a] - lo[a] > far || turns);
      stirred = stirred || (bar > 0 && (hi[a] - lo[a] > bar || turns)), went = went || far_off, swung = swung || (a >= 3 && far_off);
    }
    tilt_begun = true, fresh_window = false;
    const int sets = MOVED_IN_USE; // ("moved in use=": 1 as it comes)
    const bool tap = sets < 2 && (sets == 0 || !swung) && in_use_at && t - in_use_at < FAST_TAP_US; // the force, and no turn beyond a hand's own, with the wand in use: a tap ("A TAP", above). No move. (At 0 a turn is none either; at 2 every jolt is one)
    if (stirred && rested) { // rest is broken: a move begins (a slide, a knock, a hand taking it up), or the wand has tapped the glass
      mid = true, tapped = tap;
      if (!tap) moved_now(t);
    } else if (stirred && !tap) tapped = false; // (what began as a tap goes on with the wand gone: its coming to rest is a move's)
    if (stirred) quiet = rested = false;
    if (went) { // well beyond a hand's tremor: this window is none (`before` stays: what the move changed is counted from it)
      if (!tap) moved_now(t);
      again();
    }
  } else tilt_begun = false;
  if (!magArray.baselineReady() || (dock_step >= 1 && dock_step <= 4)) return void((before_ok = false, again())); // (a zero of them all is being taken, or the holder taught)
  if (magArray.baselineCount != zeros_seen) zeros_seen = magArray.baselineCount, fast_doubt = false; // (a zero of them all: dock_round has taken the latch off)
  uint16_t there = 0, fresh = 0;
  for (int n = 0; n < tmag::N; n++) there |= magArray.sensor(n).ok << n, fresh |= magArray.fresh[n] << n;
  if (there != who) who = there, before_ok = false, again();
  if (fresh != who || __builtin_popcount(who) < 12) return; // (a round one of them missed is not counted)
  const int W = std::min(200, std::max(20, (int)lroundf(seconds * 100)));
  static int W_was;
  if (W != W_was) W_was = W, again();
  for (int n = 0; n < tmag::N; n++) {
    Vec3 &to = sum[rounds < W / 2 ? 0 : 1][n];
    if (rounds == 0 || rounds == W / 2) to = {0, 0, 0};
    const Vec3 r = magArray.raw[n];
    to = {to.x + r.x + earth_was.x, to.y + r.y + earth_was.y, to.z + r.z + earth_was.z};
  }
  used = used || in_use, lain = lain && dock_resting, lay = lay || dock_resting;
  if (++rounds < W) return;
  if (mid) return again(); // (...and `before` stays the last steady window from before the move)
  if (tilt_begun && quiet && !rested) { // the tilt sensor has come to rest: set down (after a tap: nothing was moved)
    rested = true;
    if (!tapped) moved_now(t);
    tapped = false;
  }
  // A window: is it steady?
  Vec3 mean[tmag::N], beyond[tmag::N], plane[tmag::N];
  float apart = 0, most = 0;
  const float steady = FAST_STEADY_MT;
  const int count = __builtin_popcount(who), half = W / 2;
  for (int n = 0; n < tmag::N; n++) {
    const Vec3 a = sum[0][n], b = sum[1][n], zero = magArray.baselineOf(n);
    const float d[3] = {b.x / (W - half) - a.x / half, b.y / (W - half) - a.y / half, b.z / (W - half) - a.z / half};
    mean[n] = {(a.x + b.x) / W - earth_now.x, (a.y + b.y) / W - earth_now.y, (a.z + b.z) / W - earth_now.z}; // (less the earth's term as it is now)
    beyond[n] = {mean[n].x - zero.x, mean[n].y - zero.y, mean[n].z - zero.z}; // (what the next rounds will read beyond their zeros)
    if (who >> n & 1) apart += d[0] * d[0] + d[1] * d[1] + d[2] * d[2], most = fmaxf(most, fmaxf(fabsf(d[0]), fmaxf(fabsf(d[1]), fabsf(d[2]))));
  }
  const bool good = !used && sqrtf(apart / (3 * count)) <= steady && most <= 3 * steady;
  const auto size2 = [](Vec3 v) { return v.x * v.x + v.y * v.y + v.z * v.z; };
  const auto worth = [&](const Vec3 *of, uint16_t at, bool unlike = false) { // there is something to take: FAST_AGAIN_MT rms in all, or FAST_ALIKE_MT alike. unlike: FAST_AGAIN_MT rms of what is NOT alike
    float all = 0;
    Vec3 alike = {0, 0, 0};
    for (int n = 0; n < tmag::N; n++)
      if (at >> n & 1) all += size2(of[n]), alike = {alike.x + of[n].x, alike.y + of[n].y, alike.z + of[n].z};
    const int sensors = __builtin_popcount(at);
    if (unlike) return sqrtf(fmaxf(0.0f, all - size2(alike) / sensors) / (3 * sensors)) >= FAST_AGAIN_MT;
    return sqrtf(all / (3 * sensors)) >= FAST_AGAIN_MT || sqrtf(size2(alike)) / sensors >= FAST_ALIKE_MT;
  };
  Vec3 step[tmag::N] = {};
  bool took = false;
  int told = 1; // (earth_told)
  const char *kind = "a step that was said";
  const float away = FAST_AWAY_MT, bar = away > 0 ? away : 0.15f;
  if (said_at && t - said_at > FAST_SAID_US) said_at = 0;
  if (said_at && good && before_ok) { // said: the step itself, where no sensor's is beyond the bar (a coil's is 0.1 mT at the sensors by it; more came with something else, and is left to the rules below: the latch stays)
    bool within = true;
    for (int n = 0; n < tmag::N; n++) {
      step[n] = {mean[n].x - before[n].x, mean[n].y - before[n].y, mean[n].z - before[n].z};
      if (who >> n & 1) within = within && size2(step[n]) <= bar * bar;
    }
    said_at = 0;
    if (within) took = worth(step, who), moved = false;
  } else if (good && !said_at && (moved || fast_doubt)) {
    if (lain && dock_taught) { // the probe in its holder
      float held = 0, whole = 0;
      for (int n = 0; n < tmag::N; n++)
        if (who >> n & 1) held += beyond[n].x * dock_now[n].x + beyond[n].y * dock_now[n].y + beyond[n].z * dock_now[n].z, whole += size2(dock_now[n]); // (the field of this docking, as far as it is measured: dock_now)
      held = whole > 0 ? held / whole : 0;
      uint16_t far = 0;
      int rows[2] = {0, 0};
      bool within = true;
      for (int n = 0; n < tmag::N; n++) {
        beyond[n] = {beyond[n].x - held * dock_now[n].x, beyond[n].y - held * dock_now[n].y, beyond[n].z - held * dock_now[n].z};
        if (!(who >> n & 1) || size2(dock_field[n]) >= FAST_HOLDER_MT * FAST_HOLDER_MT) continue;
        far |= 1 << n, rows[magArray.position[n].y > 0]++, within = within && size2(beyond[n]) <= bar * bar;
      }
      if (rows[0] >= 2 && rows[1] >= 2 && rows[0] + rows[1] >= 6 && within) { // (else the holder's field is on too many of them to tell: left to the zeros by itself, as before)
        fast_plane(beyond, far, plane);
        if (worth(beyond, far))
          for (int n = 0; n < tmag::N; n++) step[n] = far >> n & 1 ? beyond[n] : plane[n], took = true, kind = "the probe in its holder";
        moved = fast_doubt = false;
      }
    } else if (!lay && away > 0 && dock_share < 0.1f) { // the probe away
      uint16_t use = who;
      float bump = 0;
      bool within = true;
      for (int n = 0; n < tmag::N; n++)
        if (who >> n & 1) within = within && size2(beyond[n]) <= bar * bar;
      for (int left = 0, odd = FAST_ODD; left <= odd; left++) { // the plane, less the sensors that fit it worst
        fast_plane(beyond, use, plane);
        int worst = -1;
        float worst2 = -1;
        bump = 0;
        for (int n = 0; n < tmag::N; n++) {
          if (!(use >> n & 1)) continue;
          const float off2 = size2({beyond[n].x - plane[n].x, beyond[n].y - plane[n].y, beyond[n].z - plane[n].z});
          bump += off2;
          if (off2 > worst2) worst2 = off2, worst = n;
        }
        bump = sqrtf(bump / (3 * __builtin_popcount(use)));
        if (left < odd) use &= ~(1 << worst);
      }
      Vec3 changed[tmag::N]; // since the last steady window before the move
      for (int n = 0; n < tmag::N; n++) changed[n] = {mean[n].x - before[n].x, mean[n].y - before[n].y, mean[n].z - before[n].z};
      if (within && bump <= FAST_BUMP_MT) {
        // A knock, or a turn in the hand: what they read was there before it (a far probe, or the locator's to follow), and is
        // left as it was. After a move it is what DIFFERS from sensor to sensor that says the surroundings are another: what
        // all read alike is the earth's rule's, which takes a far probe's share of it when the thing turns (earth_round: `unsure`).
        if (worth(beyond, who) && (!before_ok || worth(changed, who, moved))) {
          for (int n = 0; n < tmag::N; n++) step[n] = beyond[n];
          took = true, kind = "the probe away";
          if (FAST_HEAL) fast_doubt = true, told = 2; // (a far probe may be in it)
        }
        moved = false;
      }
    }
  }
  if (took) {
    for (int n = 0; n < tmag::N; n++)
      if (who >> n & 1) fast_now[n] = {fast_now[n].x + step[n].x, fast_now[n].y + step[n].y, fast_now[n].z + step[n].z}, mean[n] = {mean[n].x - step[n].x, mean[n].y - step[n].y, mean[n].z - step[n].z};
    fast_zeros++, earth_told = told;
    if (!getenv("HUBBA_MODEL")) { // (the journal, as the start's zero says its own)
      float most = 0;
      int at = 0;
      for (int n = 0; n < tmag::N; n++)
        if (size2(step[n]) > most) most = size2(step[n]), at = n;
      fprintf(stderr, "A fast zero (%s): %.3f mT at the most, at S%d; %d since the start.\n", kind, sqrtf(most), at + 1, fast_zeros);
    }
  }
  if (!said_at) { // (said, and no steady window yet: the one before the saying stays)
    if ((before_ok = good))
      for (int n = 0; n < tmag::N; n++) before[n] = mean[n];
  }
  again();
}

constexpr float LEVEL_PER_MT = MAG_WEIGHT_REFERENCE_MT / MagArray::NOISE_MT; // a mT of these sensors in the locator's levels
// A round of the sixteen: each part's own reading (mT, its own axes), who gave a new one, who answers. Into the fit's
// frame, into the array the locator reads, through the locator; then what the rest of Hubba is told (fit.h: FitNow).
// The fit's thread calls it a hundred times a second; a recording replayed (tools) or a check calls it on its own clock
// (replay_us), after tmag_begin.
void tmag_round(const float raw[tmag::N][3], uint16_t fresh, uint16_t there) {
  FitNow now = round_begins(tmag::N, __builtin_popcount(there));
  Vec3 reading[tmag::N];
  for (int n = 0; n < tmag::N; n++) {
    if (!(fresh >> n & 1)) continue;
    float back[3];
    tmag::to_array(raw[n], tmag::TURN[n], back);
    reading[n] = {-back[0] - earth_now.x - fast_now[n].x, back[1] - earth_now.y - fast_now[n].y, -back[2] - earth_now.z - fast_now[n].z}; // (less the earth's field as the thing is held now: earth_round; and what stands around this sensor where the thing lies: fast_round)
  }
  std::lock_guard<std::mutex> held_lock(levers_lock);
  if (const bool asked = ask_zero.exchange(false); asked || (!zero_trigger.empty() && !unlink(zero_trigger.c_str()))) magArray.startBaseline(), dock_share = 0, dock_counting = false, away_at = 0, zero_asked_at = ask_zero_away.exchange(false) ? 0 : fit_clock_us() | 1; // (asked for. Whether the probe is away or in its holder is found out when the zero is there: dock_round. The locator then looks at the new zero: with a magnet in it, it is taken again, three times at the most)
  // The strength: the calibration's, PINNED (Hubba's own rule, kept: held again every round, which also empties the ring
  // of near fits the locator would measure another magnet by), or with none given FREE, every fit its own (the locator's
  // "K"; the calibration reads it so at its first three crosses). The locator's own learner (its "k": a ring of near
  // fits by four sensors, and the strength taken when they agree on one a fifth away) is never let run here: on these
  // two rows it took "another magnet" eleven times in the 91 s of the 16:05 recording, 5,645 to 23,990 for the one of
  // 14,198 (2026-12-12). Four sensors of ONE row cannot tell a strong magnet from a near one.
  if (const float pinned = PINNED; pinned > 0) locator.holdStrength(pinned);
  else locator.forgetStrength();
  locator.presentMt = PRESENT_MT * LEVEL_PER_MT;
  magArray.round(reading, fresh, there);
  const auto began = std::chrono::steady_clock::now(); // (not now_us: a recording's clock stands still within a round)
  locator.service(); // the round: presence, the zeros, the fit, the audit, the tracker
  now.fit_us = std::chrono::duration<float, std::micro>(std::chrono::steady_clock::now() - began).count(), now.fit_us_most = now.fit_us > now.fit_us_most ? now.fit_us : now.fit_us_most;
  const MagProbeFix &fix = locator.fix;
  const MagTrack &track = locator.track;
  now.zeroed = magArray.baselineReady(); // (while a zero of them all is taken the locator stands still, with what it had)
  now.present = now.zeroed && fix.present, now.valid = now.present && fix.valid, now.fits = fix.count;
  now.tracking = now.zeroed && (track.state == MAGTRACK_TRACKING || track.state == MAGTRACK_COASTING);
  now.error_mm = fix.errorMm, now.strength = fix.strength, now.misfit = fix.misfit;
  now.held = locator.knownStrength; // (0: none given, every fit its own)
  // A magnet moving by the panel (fit_holder_busy, fit.h): the sixteen's readings of the last twentieth of a second
  // are off those of the last half second by 0.15 mT in all, three rounds running (one round's misreading, some 1 mT
  // in one sensor every few seconds, is not it); 0.3 s on from the last such round. On the recordings of 2026-12-20:
  // never in 150 s of the probe lying still nor in 17 s of it lying in its holder; all of each way in from 2 to 6 s
  // before it is seated to 2 s after, and 2 s of the way out.
  // (First it went by how fast the HOLDER's field in the readings changed: that is only the last half second of the
  // way in, and the ball's switches trip before it. Kevin: "the arrow still shows when inserting".)
  {
    static Vec3 quick[tmag::N], slow[tmag::N];
    static bool begun;
    static int moving;
    float off = 0;
    for (int n = 0; n < tmag::N; n++) {
      const Vec3 r = {magArray.raw[n].x + fast_now[n].x, magArray.raw[n].y + fast_now[n].y, magArray.raw[n].z + fast_now[n].z}; // (a fast zero's step is no magnet moving)
      if (!begun) quick[n] = slow[n] = r;
      quick[n].x += 0.2f * (r.x - quick[n].x), quick[n].y += 0.2f * (r.y - quick[n].y), quick[n].z += 0.2f * (r.z - quick[n].z);
      slow[n].x += 0.02f * (r.x - slow[n].x), slow[n].y += 0.02f * (r.y - slow[n].y), slow[n].z += 0.02f * (r.z - slow[n].z);
      const float x = quick[n].x - slow[n].x, y = quick[n].y - slow[n].y, z = quick[n].z - slow[n].z;
      off += x * x + y * y + z * z;
    }
    begun = true;
    moving = off > 0.15f * 0.15f ? moving + 1 : 0;
    if (moving >= 3) holder_busy_until = fit_clock_us() + 300000;
  }
  dock_round(now, now.valid, now.present);
  const Vec3 earth_was = earth_now;
  earth_round(now.in_holder);
  now.earth[0] = earth_now.x, now.earth[1] = earth_now.y, now.earth[2] = earth_now.z, now.earth_follows = earth_follows;
  if (now.in_holder) now.present = now.valid = now.tracking = false; // lying in its holder it is no pointer, fitted or not (Kevin, 2026-12-20)
  fast_round(now.valid, earth_was);
  now.moved = moved, now.fast_zeros = fast_zeros;
  if (now.tracking) {
    // x, y, z: the probe's point (the calibration reads these: where the point is when it rests on a cross).
    // The pixel: of the cursor, which is under the point or where it aims, steadied and locked at rest.
    now.x = track.tip.x, now.y = track.tip.y, now.z = track.tip.z, now.height_mm = track.heightMm;
    // ...and the point's height over the rests' bowl alone, as it is this round: no grid in it and nothing smoothed. What the
    // calibration's slide reads to make the grid (so it can be made again over one in use).
    now.raw_mm = track.tip.z - (locator.boardZ + surfaceMapOffset(&locator.surfaceMap, track.tip.x, track.tip.y));
    now.px = MAP[0] * track.cursor.x + MAP[1] * track.cursor.y + MAP[2], now.py = MAP[3] * track.cursor.x + MAP[4] * track.cursor.y + MAP[5];
    now.mx = track.shaft.x, now.my = track.shaft.y, now.mz = track.shaft.z, lean_in_picture(now);
  } else if (now.present) now.x = fix.rawMagnet.x, now.y = fix.rawMagnet.y, now.z = fix.rawMagnet.z; // (the fit's last try)
  now.presence = fminf(1.0f, fmaxf(0.0f, fix.peakLevel / locator.presentMt - 0.5f));
  now.present_mt = PRESENT_MT, now.smooth = locator.smoothAlpha, now.floor_mm = FLOOR_MM;
  now.glass_taps = tap_count, now.glass_terms = glass_terms, now.glass_grid = glass_grid.nx * glass_grid.ny;
  // Parked (PARK_S, above): Hubba's own rule. Still: its place, a second at a time, has not been in two places two of the fit's bars apart.
  static float park_lo[3], park_hi[3], park_sum[3];
  static int park_rounds, park_windows;
  bool high = false; // over the glass and more than PARK_OVER_MM above the sensors: no fit tells a hand from a still thing there
  if (const float over = PARK_OVER_MM; over > 0 && now.tracking && track.position.z > over) {
    const float px = MAP[0] * now.x + MAP[1] * now.y + MAP[2], py = MAP[3] * now.x + MAP[4] * now.y + MAP[5];
    high = px > -PARK_EDGE_PX && px < FIT_W + PARK_EDGE_PX && py > -PARK_EDGE_PX && py < FIT_H + PARK_EDGE_PX;
  }
  if (now.tracking && now.valid && now.height_mm > PARK_MM && !high) { // (by the fit's own place for the magnet, round by round: the tracker's point is locked while the probe rests, and a hand's sway is not in it)
    park_sum[0] += fix.rawMagnet.x, park_sum[1] += fix.rawMagnet.y, park_sum[2] += fix.rawMagnet.z;
    if (++park_rounds == PARK_WINDOW) {
      const float still = fmaxf(PARK_STILL_MM, PARK_BARS * now.error_mm), park_s = PARK_S;
      bool moved = !park_windows;
      for (int a = 0; a < 3; a++) {
        park_sum[a] /= PARK_WINDOW, park_lo[a] = fminf(park_lo[a], park_sum[a]), park_hi[a] = fmaxf(park_hi[a], park_sum[a]);
        moved = moved || park_hi[a] - park_lo[a] > still;
      }
      if (moved) memcpy(park_lo, park_sum, sizeof park_lo), memcpy(park_hi, park_sum, sizeof park_hi), park_windows = 1;
      else if (park_s > 0 && ++park_windows * PARK_WINDOW >= park_s * 100) magArray.startBaseline(), park_windows = 0;
      park_rounds = 0, park_sum[0] = park_sum[1] = park_sum[2] = 0;
    }
  } else if (!now.tracking || now.height_mm <= PARK_MM || high) park_rounds = park_windows = 0, park_sum[0] = park_sum[1] = park_sum[2] = 0; // (a round whose fit was refused is not counted, and ends nothing)
  // The glass, learned, while nobody has measured it (Hubba's own rule too: Testolomew's surface is its calibration's
  // or typed): a point that stays UNDER where the glass is believed to be for three seconds running is resting on the
  // glass, and the glass comes down to the shallowest it was. (2026-12-12: with the glass believed 6 mm too high every
  // hover within that of it was a touch, and the menus went by themselves. Until the levers are handed over again.)
  static int under_rounds;
  static float shallowest;
  if (now.tracking && track.heightMm < -0.7f && PLANE[1] == 0 && PLANE[2] == 0 && tap_count < SURFACEMAP_PLANE_FROM) { // (a level glass: one the calibration measured is left as measured: it slopes)
    if (++under_rounds >= 200) shallowest = under_rounds == 200 ? track.heightMm : fmaxf(shallowest, track.heightMm); // (the last of the three seconds: before that it may still be on its way down)
    if (under_rounds > 300) PLANE[0] = PLANE[0] + shallowest, under_rounds = 0, glass_set();
  } else under_rounds = 0;
  std::lock_guard<std::mutex> shown_lock(lock);
  shown = now;
}

// The sixteen's fit as it starts, without its thread (fit_start has that; a replay and the checks have their own clock).
void tmag_begin() {
  sixteen = true;
  locator.begin(); // (its tracker, and its console's commands, which locator/Console.h drops)
  dock_load();
  zero_load();
  track_defaults(), glass_set(), glow_begin();
  for (int n = 0; n < tmag::N; n++) {
    PLACE[n] = magArray.position[n];
    for (int a = 0; a < 3; a++) model_offset[n][a] = 0.05f * (float)((n * 7 + a * 3) % 11 - 5) / 5; // a made-up sensor's own offset, up to 0.05 mT
    model_field(n, nullptr, {0, 0, 0});
  }
}

// On sensors made of software (HUBBA_MODEL, or anywhere that is not the board) a magnet can be put over them from
// outside: the file `pretend` in Hubba's folder, "X Y Z" or "X Y Z MX MY MZ" (the fit's frame, mm; the moment in
// mT mm^3, straight up and as strong as the checks' magnet if none is given), looked at every round. Empty or gone:
// no magnet. Beagle/tablet_view.py writes it for a finger on a PC's touch screen (2026-12-21), so that the fit, the
// tap by height and the probe's light are this program's own there. A file and not a line of `say`: what stands in
// it is where the magnet IS, so a "gone" that went astray cannot leave a magnet behind. The board never looks.
static void pretend_magnet() {
  static std::string was = "\n"; // (what the file last said: the sensors are set again only when it changes)
  const char *dir = getenv("HUBBA_RUN");
  char text[160] = "";
  if (FILE *f = fopen((std::string(dir ? dir : "/run/hubba") + "/pretend").c_str(), "r")) {
    if (!fgets(text, sizeof text, f)) *text = 0;
    fclose(f);
  }
  if (was == text) return;
  was = text;
  float v[6] = {0, 0, 0, 0, 0, 9460};
  const int n = sscanf(text, "%f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5);
  fit_model_magnet(n == 3 || n == 6 ? v : nullptr, v + 3);
}

void run_tmag(int core) {
  on_core(core);
  const char *asked = getenv("HUBBA_TMAG_KHZ"); // the clock: slower if the wires are long or a pull-up is weak
  const int khz = asked && atoi(asked) > 0 ? atoi(asked) : 50;
  tmag_real = tmag_board.begin(khz);
  tmag::Array array(tmag_real ? (tmag::Bus &)tmag_board : tmag_model);
  array.clear();
  if (tmag_real) tilt_pins.begin();
  tilt::Tilt tilt_sensor(tmag_real ? (tilt::Pins &)tilt_pins : *tilt_model, tilt_now); // (the accelerometer, on two lines of its own: 1.7 ms every fourth round when one is there)
  static float last[tmag::N][3];
  for (uint64_t look_at = 0, table_at = 0;;) {
    const uint64_t began = now_us();
    // Ten times a second while a sensor is missing (once a second with all sixteen): the lines themselves, then
    // any sensor that does not answer yet. A joint mended shows in the table within a tenth of a second.
    if (began >= look_at) look_at = began + (array.there == tmag::ALL ? 1000000 : 100000), tmag_board.rest(), array.look(), array.find(~array.there);
    if (!tmag_real) pretend_magnet(); // (a PC: a finger for the probe. tablet_view.py)
    float raw[tmag::N][3];
    uint16_t fresh = 0;
    array.sample(raw, fresh);
    tilt_sensor.look();
    if (log_rounds > 0) { // "fit log N": the readings as they are read, a line a round as tmag_issues.py's recordings have them, for working on the fit away from the board
      static FILE *log;
      const char *dir = getenv("HUBBA_RUN");
      // (a row "Z" before the first and after the last: the zero the fit took off just then, each sensor's x y z in the
      // FIT's frame as the locator's array has it, not the part's own as the "T" rows are. A recording made while the
      // probe was never away has nothing else to take a zero from: 2026-12-12, a calibration's rows.)
      const auto zero_row = [&] {
        fprintf(log, "Z %.3f", began / 1e6);
        for (int n = 0; n < tmag::N; n++) fprintf(log, " %.4f %.4f %.4f", magArray.baselineOf(n).x + earth_now.x + fast_now[n].x, magArray.baselineOf(n).y + earth_now.y + fast_now[n].y, magArray.baselineOf(n).z + earth_now.z + fast_now[n].z); // (all that is taken off a reading: its zero, the earth's field as the thing is held, and what stands around it)
        fputc('\n', log);
      };
      if (!log && (log = fopen((std::string(dir ? dir : "/run/hubba") + "/tmag.log").c_str(), "w"))) zero_row();
      if (log) {
        fprintf(log, "T %.3f", began / 1e6);
        for (int n = 0; n < tmag::N; n++)
          for (int a = 0; a < 3; a++) fprintf(log, " %.4f", fresh >> n & 1 ? raw[n][a] : NAN);
        fputc('\n', log);
      }
      if (!--log_rounds && log) zero_row(), fclose(log), log = nullptr;
    }
    for (int n = 0; n < tmag::N; n++)
      if (fresh >> n & 1) memcpy(last[n], raw[n], sizeof last[n]);
    if (array.there) tmag_round(raw, fresh, array.there);
    else {
      std::lock_guard<std::mutex> held_lock(lock);
      shown.frames = false, shown.sensors = tmag::N, shown.answering = 0;
    }
    static uint64_t glowed_at;
    glow_round(glowed_at ? (began - glowed_at) / 1e6f : 0.01f), glowed_at = began;
    if (began >= table_at) table_at = began + 100000, write_table(array, last, khz);
    const uint64_t took = now_us() - began;
    if (took < 10000) usleep(10000 - took); // a hundred rounds a second
  }
}

void run(std::string device, int core) {
  on_core(core);
  const int port = open(device.c_str(), O_RDONLY | O_NOCTTY);
  if (port < 0) return perror(device.c_str());
  termios raw;
  tcgetattr(port, &raw), cfmakeraw(&raw), cfsetspeed(&raw, B115200), tcsetattr(port, TCSANOW, &raw);
  static MmcFrameParser parser;
  mmcFrameInit(&parser);
  uint8_t bytes[256], type, payload[MMCFRAME_MAX_PAYLOAD], len;
  for (;;) {
    const ssize_t n = read(port, bytes, sizeof bytes);
    if (n <= 0) { // (a pseudo-terminal nobody has opened yet, or closed again)
      usleep(20000);
      continue;
    }
    mmcFrameFeed(&parser, bytes, (int)n);
    MmcRound round;
    while (mmcFrameTake(&parser, &type, payload, &len))
      if (type == MMCBENCH_FRAME_DATA && mmcFrameDecodeData(payload, len, &round)) round_in(round);
  }
}

} // namespace

uint64_t fit_clock_us() { // the clock Testolomew's code is given (locator/Arduino.h): this file's, from 0 at its first look (its millis() is 32 bits wide)
  static const uint64_t began = now_us();
  return now_us() - began;
}

void fit_start(const char *device, int core, const char *zero_file) {
  zero_trigger = zero_file ? zero_file : "";
  if (strcmp(device, "tmag")) return std::thread(run, std::string(device), core).detach();
  tmag_begin();
  std::thread(run_tmag, core).detach();
}
void fit_stop() { // (from Hubba's way out, a signal handler: only registers are written)
  if (tmag_real) tilt_pins.end();
  if (tmag_real) tmag_board.end();
}
void fit_model_magnet(const float *at, const float *moment) {
  const Vec3 magnet = at ? Vec3{at[0], at[1], at[2]} : Vec3{0, 0, 0};
  for (int n = 0; n < tmag::N; n++) model_field(n, at ? &magnet : nullptr, moment ? Vec3{moment[0], moment[1], moment[2]} : Vec3{0, 0, 0});
}
float fit_glow_boost() { return glow_boost; }
void fit_say(const char *line) {
  float v;
  if (grid_say(line)) return;
  if (!strcmp(line, "zero")) ask_zero = true;
  else if (!strcmp(line, "zero away")) ask_zero_away = true, ask_zero = true; // (the probe is away, by whoever asks: as every zero asked for was until 2026-12-28)
  else if (!strncmp(line, "dock learn", 10)) ask_dock_pace = sscanf(line + 10, "%f", &v) == 1 && v > 0 ? v : 1.0f, ask_dock = 1; // the probe's holder (above): taught, forgotten, or told how much of it the zeros have
  else if (!strcmp(line, "dock forget")) ask_dock = 2;
  else if (sscanf(line, "dock share=%f", &v) == 1 && v >= 0) ask_dock_share = v;
  else if (sscanf(line, "dock rezero=%f", &v) == 1 && v >= 0) dock_rezero_s = v; // (seconds at rest in the holder before a zero by itself; 0: never there)
  else if (sscanf(line, "dock again=%f", &v) == 1 && v >= 0) dock_again_s = v; // (seconds from one such zero to the next, in the holder or away; 0: the first only)
  else if (sscanf(line, "dock away=%f", &v) == 1 && v >= 0) dock_away_s = v;   // (seconds of nothing showing before a zero by itself with the probe away; 0: none)
  else if (sscanf(line, "dock nudge=%f", &v) == 1 && v >= 0) dock_nudge_mt = v; // (mT a sensor by the holder reads another from one zero by itself to the next for the probe to have shifted in its holder; 0: never)
  else if (sscanf(line, "earth follow=%f", &v) == 1 && v >= 0 && v <= 1) EARTH_FOLLOW = v; // (the share of what all sensors read alike that leaves the readings a round; 0: none of it, as until 2026-12-28)
  else if (!strcmp(line, "moved")) ask_moved = true;                                      // (the thing has been moved, or a relay's coil is held in or let go: fast_round)
  else if (sscanf(line, "moved g=%f", &v) == 1 && v >= 0) MOVED_G = v;                    // (the tilt sensor's force another by this much within a window: moved; 0: its force says nothing)
  else if (sscanf(line, "moved dps=%f", &v) == 1 && v >= 0) MOVED_DPS = v;                // (...its rate of turn, degrees a second; 0: nothing)
  else if (sscanf(line, "moved hand g=%f", &v) == 1 && v >= 0) HAND_G = v;                // (the force another by this much within a window: no hand's tremor, and the window begins again; 0: at "moved g=")
  else if (sscanf(line, "moved hand dps=%f", &v) == 1 && v >= 0) HAND_DPS = v;            // (...the rate of turn; 0: at "moved dps=")
  else if (sscanf(line, "moved in use=%f", &v) == 1 && (v == 0 || v == 1 || v == 2)) MOVED_IN_USE = (int)v; // (what of the tilt chip is a move while a fit holds the probe in use: 2, any jolt; 1, a turn and not the force alone; 0, nothing)
  else if (sscanf(line, "fast zero=%f", &v) == 1 && v >= 0) FAST_S = v;                   // (seconds of rounds a fast zero is taken from; 0: none, and nothing is latched)
  else if (sscanf(line, "fast away=%f", &v) == 1 && v >= 0) FAST_AWAY_MT = v;             // (no sensor reads this much beyond its zero; 0: no fast zero with the probe away)
  else if (sscanf(line, "fast bump=%f", &v) == 1 && v > 0) FAST_BUMP_MT = v;              // (what the readings leave of a plane across the rows, rms: more is a magnet)
  else if (sscanf(line, "fast steady=%f", &v) == 1 && v > 0) FAST_STEADY_MT = v;          // (a window's two halves apart, rms: more is not at rest)
  else if (sscanf(line, "fast heal=%f", &v) == 1 && (v == 0 || v == 1)) FAST_HEAL = (int)v; // (a fast zero with the probe away is doubted until the probe is seen; 0: taken for good)
  else if (sscanf(line, "fast odd=%f", &v) == 1 && v >= 0 && v <= 3) FAST_ODD = (int)v;     // (so many sensors that fit the plane worst are left out of the shape)
  else if (sscanf(line, "park=%f", &v) == 1 && v >= 0) PARK_S = v;                         // (seconds a fitted magnet hangs perfectly still before it is taken for no probe and a zero is taken; 0: never)
  else if (sscanf(line, "park still=%f", &v) == 1 && v > 0) PARK_STILL_MM = v;             // (...and how still that is, mm)
  else if (sscanf(line, "park over=%f", &v) == 1 && v >= 0) PARK_OVER_MM = v;              // (...and not at all over the glass with the magnet more than this far above the SENSORS, mm; 0: at any height, as until 2026-12-30)
  else if (!strcmp(line, "learn")) ask_learn = true;
  else if (sscanf(line, "present=%f", &v) == 1 && v > 0) set_present(v);
  else if (sscanf(line, "smooth=%f", &v) == 1 && v > 0 && v <= 1) SMOOTH = v;
  else if (sscanf(line, "quick=%f", &v) == 1 && v >= 0 && v <= 1) QUICK = v;
  else if (sscanf(line, "floor=%f", &v) == 1 && v >= 0) FLOOR_MM = v;
  else if (sscanf(line, "log %f", &v) == 1 && v >= 0) log_rounds = (int)v;
  else if (sscanf(line, "tilt=%f", &v) == 1 && v >= 0 && v <= 7) tilt_now.turn = (int)v; // how the tilt sensor lies (tilt.h)
  // What the calibrations found of the tilt chip, in its own axes (tilt.h's Now has what each is; desk/probe.py hands
  // them over from the calibrations' files, every one each time: none kept is said as none)
  else if (float m[9]; sscanf(line, "tilt zero=%f %f %f", &m[0], &m[1], &m[2]) == 3) for (int n = 0; n < 3; n++) tilt_now.zero[n] = m[n];
  else if (float m[9]; sscanf(line, "tilt lean=%f %f %f %f %f %f %f %f %f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7], &m[8]) == 9) for (int n = 0; n < 9; n++) tilt_now.lean[n] = m[n];
  else if (float m[9]; sscanf(line, "compass own=%f %f %f", &m[0], &m[1], &m[2]) == 3) for (int n = 0; n < 3; n++) tilt_now.own[n] = m[n];
  else if (float m[9]; sscanf(line, "compass ball=%f %f %f %f %f %f %f %f %f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7], &m[8]) == 9) for (int n = 0; n < 9; n++) tilt_now.ball[n] = m[n];
  // ...and the compass's word on the earth's field (above earth_round): whether it has one; how its axes lie in the fit's; its ball
  else if (sscanf(line, "compass fit=%f", &v) == 1 && (v == 0 || v == 1)) COMPASS_FIT = (int)v;
  else if (float m[9]; sscanf(line, "compass map=%f %f %f %f %f %f %f %f %f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7], &m[8]) == 9) for (int n = 0; n < 9; n++) COMPASS_MAP[n] = m[n];
  else if (float m[9]; sscanf(line, "compass size=%f %f", &m[0], &m[1]) == 2 && m[0] >= 0 && m[1] >= 0) COMPASS_SIZE = m[0], COMPASS_RMS = m[1];
  else if (sscanf(line, "strength=%f", &v) == 1 && v >= 0) {
    PINNED = v; // (the sixteen: tmag_round pins it, or with 0 lets every fit say its own)
  }
  else if (!strncmp(line, "track ", 6)) track_say(line + 6);
  else if (float m[6]; sscanf(line, "map=%f %f %f %f %f %f", m, m + 1, m + 2, m + 3, m + 4, m + 5) == 6)
    for (int n = 0; n < 6; n++) MAP[n] = m[n];
  else if (float p[3]; sscanf(line, "plane=%f %f %f", p, p + 1, p + 2) == 3) {
    std::lock_guard<std::mutex> held_lock(levers_lock);
    for (int n = 0; n < 3; n++) PLANE[n] = p[n];
    glass_set();
  } else if (!strcmp(line, "taps=0") || sscanf(line, "tap=%f %f %f", p, p + 1, p + 2) == 3) { // the glass's map: none, or one more rest of the calibration's
    std::lock_guard<std::mutex> held_lock(levers_lock);
    if (line[3] == 's') tap_count = 0;
    else if (tap_count < MOST_TAPS) taps[tap_count++] = {p[0], p[1], p[2]};
    glass_set();
  }
  else if (!strncmp(line, "glow ", 5)) glow_say(line + 5);
}
// The holder's move (dock_move_at, above), over the light's picture: out fast and back slowly, dark, with a dim rim
// so that it shows on a dark screen too (the rim is a grey of the screen's own, whatever the light's boost is).
static void dock_bulge(uint8_t *rgba, uint64_t t) {
  const uint64_t at = dock_move_at;
  const int edge = dock_edge, along = dock_along;
  if (!at || edge < 0 || t < at) return;
  const float s = (t - at) / 1e6f / DOCK_MOVE_S;
  if (s >= 1) return;
  const float grow = s < 0.25f ? sinf(s / 0.25f * 1.5708f) : 0.5f + 0.5f * cosf((s - 0.25f) / 0.75f * 3.14159f);
  const float deep = DOCK_BULGE_PX * (dock_move_in ? 1.0f : 0.625f) * grow;
  const uint8_t rim = (uint8_t)(140 / fmaxf(1.0f, glow_boost));
  for (int u = -(int)DOCK_BULGE_HALF; u <= (int)DOCK_BULGE_HALF; u++) {
    const int a = along + u;
    if (a < 0 || a >= (edge < 2 ? FIT_H : FIT_W)) continue;
    const float c = cosf(u / DOCK_BULGE_HALF * 1.5708f), d = deep * c * c; // how deep the bulge is here
    if (d < 0.5f) continue;
    for (int v = 0; v < d + 1.5f && v < (edge < 2 ? FIT_W : FIT_H); v++) {
      const int x = edge == 0 ? v : edge == 1 ? FIT_W - 1 - v : a, y = edge == 2 ? v : edge == 3 ? FIT_H - 1 - v : a;
      uint8_t *p = rgba + (y * FIT_W + x) * 4;
      if (v < d) p[0] = p[1] = p[2] = 0, p[3] = 255;
      else p[0] = p[1] = p[2] = rim, p[3] = (uint8_t)(200 * (d + 1.5f - v) / 1.5f);
    }
  }
}
bool fit_glow_changed(unsigned seen) { return glow_version != seen; }
bool fit_holder_busy() { return fit_clock_us() < holder_busy_until; }
bool fit_glow(uint8_t *rgba, unsigned *seen) {
  std::lock_guard<std::mutex> held_lock(glow_lock);
  if (*seen == glow_version) return false;
  *seen = glow_version;
  // The cells as pixels and the sparkles over them, here and not in the light's round: this is asked for as often as a
  // picture goes out, sixty times a second at the most, and the round is the fit's thread's, a hundred times a second
  // (in the round it was a third of a millisecond of each, measured on the board 2026-12-13).
  for (int y = 0; y < FIT_H; y++)
    for (int x = 0; x < FIT_W; x++) memcpy(rgba + (y * FIT_W + x) * 4, glow_cells + ((y / CELL) * GW + x / CELL) * 4, 4);
  sparks_over(rgba, glow_curve());
  dock_bulge(rgba, fit_clock_us());
  return true;
}
void fit_glow_list(FILE *to) {
  std::lock_guard<std::mutex> held_lock(glow_lock);
  lever_list(GLOW, sizeof GLOW / sizeof *GLOW, to);
}
void fit_track_list(FILE *to) {
  std::lock_guard<std::mutex> held_lock(levers_lock);
  presence_lever = PRESENT_MT, surface_lever = locator.boardZ;
  lever_list(TRACK, sizeof TRACK / sizeof *TRACK, to);
}
TiltNow fit_tilt() {
  TiltNow t = {tilt_now.there, {tilt_now.down[0], tilt_now.down[1], tilt_now.down[2]}, tilt_now.shakes, "", {tilt_now.spin[0], tilt_now.spin[1], tilt_now.spin[2]},
               {tilt_now.field[0], tilt_now.field[1], tilt_now.field[2]}, tilt_now.warm, tilt_now.has, tilt_now.turn,
               {tilt_now.chip_field[0], tilt_now.chip_field[1], tilt_now.chip_field[2]}, {tilt_now.chip_force[0], tilt_now.chip_force[1], tilt_now.chip_force[2]}};
  snprintf(t.chip, sizeof t.chip, "%s", tilt_now.name.load());
  return t;
}
FitNow fit_now() {
  std::lock_guard<std::mutex> held_lock(lock);
  return shown;
}
int fit_report(char *to, size_t cap) {
  const FitNow f = fit_now();
  int n = 0;
  if (f.sensors) { // the TMAG array: how many of them answer, then the rest as for the serial board
    if (!f.answering) return snprintf(to, cap, "none of the %d TMAG sensors answers (/run/hubba/tmag lists them)", f.sensors);
    n = snprintf(to, cap, "%d of %d TMAG sensors: ", f.answering, f.sensors);
    if ((size_t)n >= cap) return n;
  }
  char *const rest = to + n;
  const size_t room = cap - n;
  if (!f.frames) return n + snprintf(rest, room, "no frames from the magnetometer board");
  // the probe's holder being taught (what the Settings app's row shows), or its outcome
  if (f.docking == 1 || f.docking == 3) return n + snprintf(rest, room, "teaching the holder: %s (%.0f s), %.0f rounds a second", f.docking == 1 ? "take the probe far away from the panel" : "now put the probe in its holder", f.dock_left_s, f.rounds_per_s);
  if (f.docking == 2 || f.docking == 4) return n + snprintf(rest, room, "teaching the holder: %s, %.0f rounds a second", f.docking == 2 ? "taking the zero" : "reading it there", f.rounds_per_s);
  if (f.docking == 5) return n + snprintf(rest, room, "the holder is taught: the probe in it reads %.3f mT at the most (S%d), %.0f rounds a second", f.dock_most_mt, f.dock_most_at, f.rounds_per_s);
  if (f.docking == 6) return n + snprintf(rest, room, "the holder: nothing felt there (%.3f mT at the most), nothing kept, %.0f rounds a second", f.dock_most_mt, f.rounds_per_s);
  int len;
  char holder[130] = ""; // (in brackets: the Diagnostics app drops those)
  char fast[40] = ""; // (", 3 fast": fast_round's zeros; ", moved": its latch is set and none has been taken yet. Beside a fitted magnet too, since the line has the room: FIT_REPORT_MOST)
  if (f.fast_zeros || f.moved) snprintf(fast, sizeof fast, ", %d fast%s", f.fast_zeros, f.moved ? ", moved" : "");
  if (f.dock_taught && f.dock_share > 0.02f) snprintf(holder, sizeof holder, " (the holder's field: %.0f%% of it in the zeros; %d zeros by itself in the holder, %d away%s)", f.dock_share * 100, f.dock_zeros, f.away_zeros, fast);
  else if (f.dock_zeros || f.away_zeros || *fast) snprintf(holder, sizeof holder, " (%d zeros by itself in the holder, %d away%s)", f.dock_zeros, f.away_zeros, fast);
  if (f.in_holder) len = snprintf(rest, room, "the probe is in its holder (%d zeros by itself in the holder, %d away%s), %.0f rounds a second", f.dock_zeros, f.away_zeros, fast, f.rounds_per_s);
  else if (!f.zeroed) len = snprintf(rest, room, "taking the zero (keep the magnet away)%s, %.0f rounds a second", holder, f.rounds_per_s);
  else if (!f.present) len = snprintf(rest, room, "no magnet%s, %.0f rounds a second", holder, f.rounds_per_s);
  else
    len = snprintf(rest, room, "%s x %.1f y %.1f z %.1f mm +-%.1f, strength %.0f (held %.0f), misfit %.0f%%, a fit %.0f us (most %.0f)%s, %.0f rounds a second",
                   f.valid ? "magnet at" : "no fit; last try", f.x, f.y, f.z, f.error_mm, f.strength, f.held, f.misfit * 100, f.fit_us, f.fit_us_most, holder, f.rounds_per_s);
  // What all sensors read alike (earth_round), last on the line, in brackets, and whole or not at all: half a bracket
  // would not be dropped by Diagnostics. (hubba.cpp's line was 240 characters until 2026-12-30, and a fit with the
  // holder's share beside it 242 before the earth's bracket: cut. It is FIT_REPORT_MOST now, fit.h, and the longest
  // line there is is 328: check_tmag makes it. Nobody reads the status file by a length: desk/diag.py takes 8192
  // bytes of the whole file, the others all of it.)
  char earth[60] = "";
  const uint64_t said = compass_said_at, clock = fit_clock_us(); // (", compass": its word moved this within the last second. earth_round, "compass fit=1")
  if (f.earth[0] != 0 || f.earth[1] != 0 || f.earth[2] != 0 || f.earth_follows)
    snprintf(earth, sizeof earth, " (earth %+.3f %+.3f %+.3f mT%s%s)", f.earth[0], f.earth[1], f.earth[2], f.earth_follows ? ", followed" : "", said && clock >= said && clock - said < 1000000 ? ", compass" : "");
  if (*earth && len >= 0 && (size_t)len + strlen(earth) < room) memcpy(rest + len, earth, strlen(earth) + 1), len += (int)strlen(earth);
  return n + len;
}
