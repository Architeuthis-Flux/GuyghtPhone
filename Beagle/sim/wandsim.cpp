// wandsim: the wand, simulated. The device's own fit and the probe's own light (../fit.cpp with Testolomew's
// locator and ProbeLeds, the very objects Hubba links) on its sixteen sensors made of software (HUBBA_MODEL), with a
// magnet moved along a path over them. What comes out is what the device would have made of that magnet: the lines
// Hubba hands the desktop, and the light it lays over the picture. It runs on the clock, as the fit's thread does:
// a path of ten seconds takes ten seconds.
//
//   wandsim PATH OUT [LEVER ...]
//
// PATH   lines "T PX PY Z [LX LY]": at T seconds the wand's tip is over pixel PX, PY of the 135 x 160 picture, Z mm
//        above the sensors, the stick leaning LX to the picture's right and LY down it (the tangent of its angle;
//        0.35 0.35 if not given: held like a pen from the lower right). Between two lines it glides. Z under 0: no
//        wand (it is far away). "#" begins a comment. A line "say T WORDS": at T seconds WORDS are said to the fit
//        (a lever changed in the middle of a run: the desktop dims the light while Sand has the screen).
// OUT    a folder: track.txt   "T x y z ok err px py height  PX PY Z LX LY": Hubba's line to the desktop
//                              (../desk.h: probe()), sixty a second, each with its time, and after it where the
//                              wand really was then (the path: what a film draws the stick from). T is the path's clock.
//                  glow.rgba   the light's picture thirty times a second, 135 x 160 x 4 bytes each (fit.h: fit_glow)
//                  glow.txt    each of those pictures' time, and the fit's report then
//                  tmag.txt    the sixteen sensors' table (the file `tmag` the fit keeps: every sensor's field) whenever
//                              it changed, each under a line "@ T": what Diagnostics' Magnets page reads
// LEVER  lines for the fit before the path begins, as the `say` file's "fit ..." has them: "glow scheme=rainbow",
//        "strength=18008", "track smoothing=off" ...
//
// The picture's top is at the panel's left edge and nothing is flipped: pixel to millimetre as desk/fake_probe.py.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <chrono>
#include <string>
#include <vector>

#include "../fit.h"

struct Step { double t; float px, py, z, lx, ly; };
static double now_s() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// The path at time t: between its two nearest lines, by time. constexpr-free and small: the one thing here worth a check.
static Step at(const std::vector<Step> &path, double t) {
  if (t <= path.front().t) return path.front();
  if (t >= path.back().t) return path.back();
  size_t n = 1;
  while (path[n].t < t) n++;
  const Step &a = path[n - 1], &b = path[n];
  const float k = b.t > a.t ? (float)((t - a.t) / (b.t - a.t)) : 1;
  if (a.z < 0 || b.z < 0) return k < 1 ? a : b; // (to or from "no wand": no glide through the glass)
  return {t, a.px + (b.px - a.px) * k, a.py + (b.py - a.py) * k, a.z + (b.z - a.z) * k, a.lx + (b.lx - a.lx) * k, a.ly + (b.ly - a.ly) * k};
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--check")) {
    const std::vector<Step> p = {{0, 10, 20, 40, 0, 0}, {2, 30, 60, 10, 0, 0}, {3, 30, 60, -1, 0, 0}, {4, 50, 60, 30, 0, 0}};
    const Step mid = at(p, 1), gone = at(p, 2.5), back = at(p, 3.5), end = at(p, 9);
    const bool ok = mid.px == 20 && mid.py == 40 && mid.z == 25 && gone.z == 10 && back.z < 0 && end.px == 50 && at(p, -1).px == 10;
    return puts(ok ? "wandsim: the path's glide passed" : "wandsim: THE PATH'S GLIDE IS WRONG"), !ok;
  }
  if (argc < 3) return fprintf(stderr, "wandsim PATH OUT [LEVER ...]   (the top of sim/wandsim.cpp)\n"), 2;
  std::vector<Step> path;
  std::vector<std::pair<double, std::string>> says;
  FILE *in = fopen(argv[1], "r");
  if (!in) return perror(argv[1]), 1;
  for (char line[200]; fgets(line, sizeof line, in);) {
    Step s{0, 0, 0, 0, 0.35f, 0.35f};
    double when;
    int words = 0;
    if (sscanf(line, "say %lf %n", &when, &words) == 1 && words) {
      line[strcspn(line, "\n")] = 0, says.push_back({when, line + words});
      continue;
    }
    if (sscanf(line, "%lf %f %f %f %f %f", &s.t, &s.px, &s.py, &s.z, &s.lx, &s.ly) >= 4) path.push_back(s);
  }
  fclose(in);
  if (path.size() < 2) return fprintf(stderr, "%s: a path is two lines at the least\n", argv[1]), 1;
  const std::string out = argv[2];
  char dir[] = "/tmp/wandsim-XXXXXX";
  if (!mkdtemp(dir)) return perror(dir), 1;
  setenv("HUBBA_MODEL", "1", 1), setenv("HUBBA_RUN", dir, 1);
  fit_start("tmag", -1, nullptr);
  fit_say("dock away=0"); // (no zero by itself in the middle of a scene)
  for (int i = 3; i < argc; i++) fit_say(argv[i]);
  for (int ms = 0; ms < 6000 && !fit_now().zeroed; ms += 10) usleep(10000);
  if (!fit_now().zeroed) return fprintf(stderr, "the made-up sensors never took their zero\n"), 1;
  FILE *track = fopen((out + "/track.txt").c_str(), "w"), *glow = fopen((out + "/glow.rgba").c_str(), "wb"), *times = fopen((out + "/glow.txt").c_str(), "w");
  FILE *tables = fopen((out + "/tmag.txt").c_str(), "w");
  if (!track || !glow || !times || !tables) return perror(out.c_str()), 1;
  std::string table_was;
  static uint8_t rgba[FIT_W * FIT_H * 4];
  unsigned seen = 0;
  const float strength = 18008; // (Kevin's wand, as its calibration measured it; "strength=" among the levers pins the fit to it)
  const double began = now_s(), ends = path.back().t + 0.6;
  double line_at = 0, frame_at = 0;
  size_t said = 0;
  for (double t = 0; t < ends; t = now_s() - began) {
    const Step s = at(path, t);
    while (said < says.size() && says[said].first <= t) fit_say(says[said++].second.c_str());
    if (s.z < 0) fit_model_magnet(nullptr, nullptr);
    else {
      // the fit's frame: x down the picture, y to its right (desk/fake_probe.py), mm; the moment along the stick
      const float place[3] = {(s.py - 79.5f) * 1.25f, (s.px - 67) * 1.25f, s.z}, len = sqrtf(1 + s.lx * s.lx + s.ly * s.ly);
      const float moment[3] = {strength * s.ly / len, strength * s.lx / len, strength / len};
      fit_model_magnet(place, moment);
    }
    if (t >= line_at) {
      const FitNow f = fit_now();
      fprintf(track, "%.4f %.2f %.2f %.2f %d %.1f %.2f %.2f %.2f  %.2f %.2f %.2f %.3f %.3f\n", t, f.x, f.y, f.z, (int)f.tracking, f.error_mm, f.px, f.py, f.height_mm, s.px, s.py, s.z, s.lx, s.ly);
      line_at += 1.0 / 60;
    }
    if (t >= frame_at) {
      char report[400] = "";
      fit_glow(rgba, &seen), fwrite(rgba, 1, sizeof rgba, glow), fit_report(report, sizeof report);
      fprintf(times, "%.4f %s\n", t, report);
      frame_at += 1.0 / 30;
      if (FILE *f = fopen((std::string(dir) + "/tmag").c_str(), "r")) { // (the fit's thread rewrites it a few times a second)
        std::string table(8192, 0);
        table.resize(fread(&table[0], 1, table.size(), f)), fclose(f);
        if (!table.empty() && table != table_was) fprintf(tables, "@ %.4f\n%s\n", t, table.c_str()), table_was = table;
      }
    }
    usleep(2000);
  }
  fclose(track), fclose(glow), fclose(times), fclose(tables);
  const FitNow f = fit_now();
  printf("wandsim: %.1f s, %u rounds, %u fits\n", ends, f.rounds, f.fits);
  fflush(stdout);
  _exit(0); // (the fit's thread is not asked to stop: on a board that puts pins back; here there are none)
}
