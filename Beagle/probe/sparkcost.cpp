// The probe's light as Hubba runs it (fit.cpp's own round: the renderer, Hubba's sparkles, and the picture desk.h
// takes of it), with no panel and no sensors: a tracked probe made up, going round a circle of 45 mm. Where
// glowcost.cpp times the renderer alone, this times all of the round, and shows it.
//   sparkcost GLOWLIST SPEED_MM_S HEIGHT_MM OUT.ppm [name=value ...]
// GLOWLIST: Hubba's list of the light's levers (a copy of /run/hubba/glow: Kevin's own look); name=value: levers
// set after it. Prints the time of a round, how many rounds rested (glow_rest), the sparkles alive, the light,
// and how long the last sparkles take to go out once the probe has gone; writes the last picture (a PPM).
// Built by hand, in Beagle/, after a `make check_tmag`, with that target's own command line and this file for
// check_tmag.cpp (-I. added):   make -n -W check_tmag.cpp check_tmag
// On the board its times mean something only with nobody at the panel.
#include "fit.cpp"
int main(int argc, char **argv) {
  if (argc < 5) return 2;
  glow_begin();
  if (FILE *f = fopen(argv[1], "r")) {
    for (char line[200]; fgets(line, sizeof line, f);) {
      if (char *end = strpbrk(line, " #\n")) *end = 0;
      if (strchr(line, '=')) glow_say(line);
    }
    fclose(f);
  }
  for (int n = 5; n < argc; n++) glow_say(argv[n]);
  { std::lock_guard<std::mutex> held(lock); shown.frames = true, shown.presence = 1; }
  const float speed = atof(argv[2]), height = atof(argv[3]), dt = 0.0102f, radius = 45;
  double sum = 0, most = 0, sparks_sum = 0;
  int worked = 0, rested = 0, sparks_most = 0;
  const int rounds = 500, counted = 300;
  for (int n = 0; n < rounds; n++) {
    const float a = n * dt * speed / radius;
    locator.track.state = MAGTRACK_TRACKING, locator.track.cursor = {radius * sinf(a), radius * cosf(a), 0}, locator.track.cursorSigmaMm = 1;
    locator.track.velocity = {speed * cosf(a), -speed * sinf(a), 0}, locator.track.heightMm = height;
    const unsigned before = glow_version;
    const auto began = std::chrono::steady_clock::now();
    glow_round(dt);
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - began).count();
    if (n < rounds - counted) continue;
    if (glow_version == before) { rested++; continue; }
    worked++, sum += us, most = us > most ? us : most, sparks_sum += spark_count, sparks_most = spark_count > sparks_most ? spark_count : sparks_most;
  }
  static uint8_t rgba[FIT_W * FIT_H * 4];
  unsigned seen = ~0u;
  const auto asked = std::chrono::steady_clock::now();
  fit_glow(rgba, &seen);
  printf("%.0f us for the picture of it (the cells as pixels, the sparkles over them); ", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - asked).count());
  int lit = 0;
  double light = 0;
  if (FILE *f = fopen(argv[4], "wb")) {
    fprintf(f, "P6 %d %d 255\n", FIT_W, FIT_H);
    for (int at = 0; at < FIT_W * FIT_H; at++) {
      const uint8_t *p = rgba + at * 4;
      lit += p[3] != 0, light += powf(p[3] / 255.0f, 2.2f);
      for (int c = 0; c < 3; c++) fputc(p[c] * p[3] / 255, f);
    }
    fclose(f);
  }
  printf("%.0f us a round that worked (most %.0f), %d of %d rounds rested; sparkles alive %.0f (most %d); at the end %.1f %% of the pixels lit, the light %.2f %% of the panel white at the frames' level\n", worked ? sum / worked : 0, most, rested, counted, worked ? sparks_sum / worked : 0, sparks_most, 100.0 * lit / (FIT_W * FIT_H), 100 * light / (FIT_W * FIT_H));
  // the last sparkles go out after the probe has gone
  locator.track.state = MAGTRACK_NONE;
  int after = 0;
  for (; after < 2000 && glow_lit; after++) glow_round(dt);
  fit_glow(rgba, &seen);
  int left = 0;
  for (int at = 0; at < FIT_W * FIT_H; at++) left += rgba[at * 4 + 3] != 0;
  printf("the probe gone: dark after %d rounds (%.1f s), %d sparkles and %d lit pixels left\n", after, after * dt, spark_count, left);
  fflush(stdout);
  _exit(0);
}
