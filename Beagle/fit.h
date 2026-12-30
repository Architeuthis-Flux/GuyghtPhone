// The magnet fit (fit.cpp): started once, it runs on a thread of its own.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

struct FitNow {
  bool frames, zeroed, present, valid; // frames are arriving; the zero is taken; a magnet is read; this round's fit holds
  bool tracking;                       // the probe is there for the pointer: the tracker has it (through a gap of a few rounds too). The serial board's: the fit holds
  int sensors, answering;              // how many the array has, and how many of them answer (the TMAG array; 0, 0 for the serial board)
  float x, y, z, error_mm;             // where the probe's point is (the magnet itself unless the tracking has a tip's length), mm, the sensor board's frame; the fit's own 1-sigma bar
  float strength, held, misfit;        // the dipole moment's size (mT mm^3); the size held (0: none, each fit says its own); residual over signal
  float fit_us, fit_us_most, rounds_per_s; // (the sixteen: fit_us is the locator's whole round: its fit, its audit, its tracker)
  float present_mt, smooth, floor_mm;  // the levers as they are (fit_say). The sixteen: `smooth` is the share of this round in the readings the fit got, as the locator set it
  int glass_taps, glass_terms; // the glass: how many of the calibration's rests the fit has, and what it makes of them: 0 none (the plane of "plane="), 3 their plane, 6 a surface with a bow
  int glass_grid;              // ...and how many points its dense grid has (the calibration's slide; 0: none)
  float raw_mm;                // the point's height over the rests' surface alone, this round's: no grid in it, nothing smoothed (the calibration's slide reads it)
  // The probe's holder (fit.cpp: "the probe's holder"): whether its field is taught, how much of it the zeros have in
  // them (0 to 1), and the teaching as it goes: 0 none; 1 the probe is being taken away; 2 the zero; 3 it is being put
  // in its holder; 4 it is read; 5 taught, 6 nothing felt (dock_most_mt at sensor dock_most_at, from 1).
  bool dock_taught, in_holder; // (in_holder: taught, and what the sensors read now is the holder's field and nothing a fit explains)
  int docking, dock_most_at, dock_zeros; // (dock_zeros: zeros taken by itself with the probe at rest in its holder, since the start)
  int away_zeros; // (...and with the probe away, nothing showing: fit.cpp, dock_again_s)
  int fast_zeros; bool moved; // (fit.cpp, "moved": zeros of each sensor taken within a second of the thing coming to rest; and its latch: moved, and none taken yet)
  // What all sixteen read alike beyond their zeros (fit.cpp, "the earth's field"): the earth's field as the thing is held
  // now, less as it was held at the start, mT, the fit's frame. Taken off every reading before the fit has it.
  float earth[3];
  bool earth_follows; // ...and it is being followed now (the thing has turned of late; or what was followed with no fit is being looked at under one)
  int docked; // the probe is in its holder (1) or out of it (0), as the holder's move has it (fit.cpp: steady for 0.15 s, either way it shows); -1: not known, or no holder taught
  float dock_share, dock_left_s, dock_most_mt;
  // Where the probe is on the picture, as the levers "map" and "plane" make of x, y and z: pixels (0, 0 the
  // picture's top left, x across its FIT_W, y down its FIT_H), and its height above the glass, mm. The
  // moment's direction (a unit vector: how the probe leans), and how far the strongest reading is over
  // the presence lever (0 at half of it, 1 at one and a half times it).
  float px, py, height_mm, mx, my, mz, presence;
  float lx, ly; // the same lean as the PICTURE has it, lx to its right and ly down it: turned by the map that places the pointer, so whatever draws the probe leans it the way the pointer goes (2026-12-12: Testolomew drew it leaning the other way left to right)
  unsigned rounds, fits;
};

// device: "tmag" for the sixteen TMAG5273s on the back of the panel (tmag.h), or the serial
// port of Testolomew's magnetometer board (115200 8N1). core: the core to run on, or -1.
// zero_file: a file whose appearing asks for a new zero (it is removed), or null.
void fit_start(const char *device, int core, const char *zero_file);
void fit_stop(); // the TMAG sensors' pins put back as they were found (Hubba stopping)
// For the checks, where the TMAG sensors are made of software (not on the board, or with
// HUBBA_MODEL set): the magnet they read, in the fit's frame (mm; mT mm^3), or none (null).
void fit_model_magnet(const float *at, const float *moment);
constexpr int FIT_W = 135, FIT_H = 160; // the picture the probe is placed on (desk.h checks it is Hubba's)

// A line for the fit from a program on the board (desk.h: the `say` file's "fit ..." and the `fit`
// file): "zero" (a new zero is taken: keep the magnet away), "dock learn" (the probe's holder is
// taught: the probe is to be taken far away for six seconds, then put in its holder within twelve;
// fit.cpp says why), "dock forget", "dock share=1" (the probe is in its holder and the zeros have its
// field in them: what a start takes for granted), "learn" (the magnet's strength is
// measured again), and the levers "present=MT" (no sensor reads this much: no magnet),
// "smooth=SHARE" (1: none; less averages weak readings over rounds) and "floor=MM" (a fit lower
// than this is refused: the glass is in the way); and "log N": the next N rounds of the sixteen's
// readings, a line each ("T seconds" and 48 numbers, mT, each part's own axes), into the file
// tmag.log beside the table.
// Where the probe is on the picture (the desktop's calibration makes these: desk/calibrate.py):
// "map=A B C D E F" (pixel x = A x + B y + C, pixel y = D x + E y + F, of the fit's x and y),
// "plane=Z0 ZX ZY" (the glass is at z = Z0 + ZX x + ZY y: the probe's height is its z less that) and
// "strength=S" (the magnet's strength held at S and not learned; 0: learned).
// The tracking: "track NAME=VALUE", "track NAME=+", "track NAME=-", "track defaults" (fit.cpp: TRACK has
// them: Testolomew's tracker's and locator's own levers, by its menu's names).
//
// For the sixteen TMAG5273s the fit is Testolomew's locator (fit.cpp), and some of these mean what the locator
// makes of them:
//   present=    its "presence" (the same lever as "track presence="), in its own terms: a reading of these
//               sensors counts 0.011 / 0.019 of its mT, so 0.02 is 0.035 mT, on two sensors.
//   smooth=, quick=, floor=   nothing (the serial board's fit still goes by them). The locator smooths the
//               readings by its own rule ("track rest_jitter=" is its lever), and has no floor: a fit is
//               refused, as before, by its misfit (40 %) and its bar (30 mm), and also when it lies beyond the
//               sensors on fewer than three plain readings, or by its residuals against the sensors' own noise
//               ("track fit_chi=").
//   strength=S  pinned, as before. strength=0, or none given: FREE, every fit says its own (`held` is 0), as
//               the calibration reads it at its first three crosses. Nothing is learned and held in between:
//               the locator's own learner is not let run (fit.cpp says what it did on these two rows).
//   learn       nothing: there is no learned strength to forget.
//   zero        the locator looks at each new zero, and one with a magnet in it is taken again, 2 s later,
//               three times at the most. With a holder taught and a zero kept, the new zero is held against the
//               kept one (as a start's is): the holder's field over it, and the probe is in its holder, and its
//               field comes out when it is taken up; else the probe is away. "zero away": the probe is away,
//               whatever the kept zero says (as every zero asked for was until 2026-12-28).
// Between zeros each sensor's follows its own drift, and holds under a magnet; readings no fit explains are
// held half a minute (two if three sensors read them plainly), then followed too.
// The zeros keeping themselves (fit.cpp): "earth follow=SHARE" (what all sixteen read alike, the earth's field as the
// thing is turned, taken off the readings while the tilt sensor says it turns: so much of it a round; 0: none),
// "park=SECONDS" and "park still=MM" (a fitted magnet that hangs so still for so long is no probe in a hand, and a
// zero is taken; 0: never. Still: twice the fit's own bar, and this many mm at the least), "park over=MM" (not over the
// glass with the magnet more than this far above the SENSORS, 50, where a hand's sway does not show in the fit; 0: at
// any height), and the holder's
// "dock rezero=", "dock again=", "dock away=", "dock nudge=MT" (a sensor by the holder reads this much another from
// one zero by itself to the next: the probe has shifted in its holder, and its field there is measured anew; 0: never).
// Moved (fit.cpp, "moved"): "moved" (the thing has been moved, or a relay's coil is held in or let go: a fresh zero of
// each sensor is taken as soon as it rests with no probe in play), "moved g=G" and "moved dps=D" (the tilt sensor's force
// or rate of turn another by this much is a move, 0.03 and 2; 0: not by that. With the probe in use the force is a
// tap, and no move), "moved hand g=G" and "moved hand dps=D" (by this much it is no hand's tremor, and the rounds are
// counted afresh: 0.2 and 20), "fast zero=SECONDS" (the rounds such a zero is the mean of, 0.5; 0: none of this, the
// fit as it was, and the fast zeros since the last zero of them all given back), "fast away=MT" (no sensor reads this
// much beyond its zero, 0.15; 0: never with the probe away), "fast bump=MT" (0.006), "fast steady=MT" (0.010),
// "fast odd=N" (0), "fast heal=0|1" (0).
// The probe's light: "glow NAME=VALUE", "glow NAME=+", "glow NAME=-" (a step), "glow defaults".
void fit_say(const char *line);
float fit_glow_boost(); // the light's lever "boost": how many times the screen's white the probe's light may be (1: no more than it)
FitNow fit_now();
// The probe's light: Testolomew's cursor of the breadboard's LEDs (its probeled/ProbeLeds.cpp, the same
// code, every look of it) on the picture's pixels, two by two. For each pixel of the picture four bytes:
// red, green, blue as picture values, and how much of it lies over the picture there (0: none). Returns
// false, the bytes untouched, when nothing has changed since the caller's last look (`seen` keeps that).
bool fit_glow(uint8_t *rgba, unsigned *seen);
bool fit_glow_changed(unsigned seen); // whether fit_glow would have something new (nothing is copied)
void fit_track_list(FILE *to); // the tracking's levers, as fit_glow_list lists the light's (the Settings app's Tracking page)
void fit_glow_list(FILE *to); // its levers, by the names Testolomew's menu has, a line each: "name=value # least most step" or "name=value # every word it can be" (the Settings app's Light page)
int fit_report(char *to, size_t cap); // one line of text about fit_now()
constexpr int FIT_REPORT_MOST = 360;  // ...which is never as long as this (hubba.cpp's line for it. check_tmag makes the longest there is: 328 letters)
// A magnet is moving by the panel just now (fit.cpp, by the sixteen's readings changing): the probe on its way into
// its holder or out of it, or in use. The holder is beside the trackball, whose lines are Hall switches: the probe's
// magnet going by trips them, and those steps are not the ball's (Kevin, 2026-12-20: "the cursor shows up when
// inserting the probe ... the trackball is magnetic too"). toy.h does not count the ball's steps while this says so.
// With the probe at rest, in its holder or anywhere, the ball's steps count.
bool fit_holder_busy();
// The tilt sensor (tilt.h), which the TMAGs' thread reads between their rounds: whether a chip answers, which way
// is down in the picture's axes (g: x to the right, y down the picture, z out of the panel), the shakes counted
// since the start, and what the chip is. "tilt=K" to fit_say is how the chip lies (tilt.h: to_picture; 0 to 7).
struct TiltNow {
  bool there;
  float down[3];
  int shakes;
  char chip[40];
  // An MPU's rate of turn about the picture's axes (degrees a second), its compass's field along them (microtesla),
  // its warmth (degrees C). has: 1, a rate of turn and a warmth; 2, a compass too; 4, the compass beyond its range.
  float spin[3], field[3], warm;
  int has;
  // How the chip lies, as the picture is turned now (the `tilt=` lever, 0 to 7: tilt.h); and its compass and its
  // force exactly as the chip reads them, in ITS axes and before anything is taken off: what the calibrations
  // work from (desk/iron.py, desk/motion.py), since the picture's axes turn with the picture.
  int turn;
  float chip_field[3], chip_force[3];
};
TiltNow fit_tilt();
