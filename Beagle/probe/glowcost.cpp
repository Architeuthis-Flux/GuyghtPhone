// What the probe's light costs and how much of the panel it lights, by the renderer Hubba is built with, with no panel:
// Hubba's own grid of cells (fit.cpp: glow_begin), a cursor going round a circle at a speed, 300 rounds at Hubba's pace.
//   glowcost SPOT BY_HEIGHT BY_SPEED BLOOM FALLOFF SPARKLE SPEED_MM_S HEIGHT_MM
// Built by hand, in Beagle/ (after a `make hubba`, which makes the renderer's copy):
//   g++ -std=c++17 -O2 -Iprobeled probe/glowcost.cpp ProbeLeds.o -o /tmp/glowcost     (on the Mac: probeled/ProbeLeds.cpp for ProbeLeds.o)
#include "ProbeLeds.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
static LedLayout layout;
static ProbeLedFrame frame;
static ProbeLedStyle style;
int main(int argc, char **argv) {
  if (argc < 9) return 2;
  const int CELL = 2, FIT_W = 135, GW = 68, GH = 80;
  for (int y = 0; y < GH; y++)
    for (int x = 0; x < GW; x++) {
      const int i = layout.count++;
      layout.along[i] = 1 + (y * CELL + 0.5f) * 1.25f / 2.54f, layout.acrossMm[i] = (x * CELL + 0.5f - (FIT_W - 1) / 2.0f) * 1.25f;
      layout.kind[i] = PROBELED_HOLE, layout.row[i] = 0, layout.hole[i] = 0;
    }
  probeLedDefaultStyle(&style);
  style.onBoard = PROBELED_ONBOARD_COLOR, style.fullPeak = true, style.peak = 1, style.brightBy = PROBELED_DATA_SPEED, style.brightAmount = 1, style.sparkleBy = PROBELED_DATA_SPEED;
  style.spot = atof(argv[1]), style.spotByHeight = atof(argv[2]), style.spotBySpeed = atof(argv[3]), style.bloom = atof(argv[4]), style.falloff = atof(argv[5]), style.sparkle = atof(argv[6]);
  const float speed = atof(argv[7]), height = atof(argv[8]), dt = 0.0102f, radius = 45;
  probeLedClear(&frame, layout.count);
  double sum_us = 0, most_us = 0, share = 0, lit = 0, most_share = 0;
  const int rounds = 300, counted = 200;
  for (int n = 0; n < rounds; n++) {
    ProbeLedInput in = {};
    const float a = n * dt * speed / radius;
    in.state = PROBELED_TRACKING, in.confidence = 1, in.presence = 1, in.heightMm = height, in.speedMmS = speed;
    in.along = 1 + (100 + radius * sinf(a)) / 2.54f, in.acrossMm = radius * cosf(a), in.sigmaAcrossMm = 1, in.sigmaRows = 1 / 2.54f;
    const auto began = std::chrono::steady_clock::now();
    probeLedRender(&layout, &in, &style, dt, &frame);
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - began).count();
    if (n < rounds - counted) continue;
    sum_us += us, most_us = us > most_us ? us : most_us;
    double level = 0, on = 0;
    for (int i = 0; i < layout.count; i++) {
      float l; uint8_t r, g, b;
      probeLedShown(&frame, i, &l, &r, &g, &b);
      l = l > 1 ? 1 : l;
      level += l * (r + g + b) / 765.0, on += l >= 0.004f; // (as a share of white: a pure hue lights one or two of the three)
    }
    share += level / layout.count, lit += on / layout.count, most_share = level / layout.count > most_share ? level / layout.count : most_share;
  }
  printf("spot %-5s by height %-4s by speed %-4s bloom %-4s falloff %-4s sparkle %-4s at %4.0f mm/s, %2.0f mm up: %7.0f us a round (most %7.0f); lit %5.1f %% of the cells; as much light as %5.2f %% of the panel white at the frames' level (most %5.2f %%)\n",
         argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], speed, height, sum_us / counted, most_us, 100 * lit / counted, 100 * share / counted, 100 * most_share);
}
