// The fit thread, fed made-up frames through a pseudo-terminal: the field of a known magnet
// (Testolomew's own model, magFitDipoleField) plus each sensor's offset and noise, turned
// into the MMC5603's bytes and the magnetometer board's frames. The answers must come back
// as the magnet's place. It also says how long a fit takes on the machine it runs on.
// No magnetometer board is involved: what a real one sends has not been seen by this code.
//   make check-fit
//   ./check_fit --send     no check: a magnetometer board made of software. It prints a port and sends
//                          rounds to it 53 times a second for ever (a second of no magnet, then a magnet
//                          going round), for `hubba --fit PORT` to read.
#include "fit.h"

#include "MMC56x3Codes.h"
#include "MagFit.h"
#include "MmcBench.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

static const Vec3 PLACE[8] = {{-31.75f, 19.05f, 0.2f}, {-15.24f, 19.05f, 0.2f}, {15.24f, 19.05f, 0.2f}, {31.75f, 19.05f, 0.2f},
                              {-31.75f, -19.05f, 0.2f}, {-15.24f, -19.05f, 0.2f}, {15.24f, -19.05f, 0.2f}, {31.75f, -19.05f, 0.2f}};
static int port, failed;
static uint16_t seq;

static float noise() { return ((rand() % 2001) - 1000) * 0.0003f / 1000 * 1.7f; } // about 0.0003 mT rms
// One round: every sensor's reading of the magnet (or of none), as the board would send it.
static void send_round(const Vec3 *magnet, Vec3 moment) {
  uint8_t frame[4 + 5 + 8 * 10], *p = frame;
  *p++ = MMCBENCH_UART_SYNC, *p++ = MMCBENCH_FRAME_DATA, *p++ = 5 + 8 * 10;
  *p++ = seq & 0xFF, *p++ = seq >> 8, *p++ = (seq * 19) & 0xFF, *p++ = (seq * 19) >> 8 & 0xFF, *p++ = 0xFF, seq++;
  for (int n = 0; n < 8; n++) {
    Vec3 b = magnet ? magFitDipoleField(PLACE[n], *magnet, moment) : Vec3{0, 0, 0};
    b.x += 0.031f + 0.004f * n + noise(), b.y += -0.022f - 0.003f * n + noise(), b.z += 0.043f + 0.002f * n + noise(); // the room's field and the part's own offset
    const float part[3] = {-b.x, -b.y, b.z}; // the part is turned 180 degrees on the board
    uint32_t code[3];
    for (int k = 0; k < 3; k++) code[k] = (uint32_t)(lroundf(part[k] / MMC56X3_MT_PER_COUNT) + MMC56X3_NULL_CODE);
    *p++ = 0x40; // Status1: a measurement is done
    for (int k = 0; k < 3; k++) *p++ = code[k] >> 12, *p++ = code[k] >> 4 & 0xFF;
    for (int k = 0; k < 3; k++) *p++ = (code[k] & 0xF) << 4;
  }
  uint8_t sum = 0;
  for (const uint8_t *q = frame + 1; q < p; q++) sum ^= *q;
  *p++ = sum;
  if (write(port, frame, p - frame) != p - frame) perror("write");
}
static FitNow after_rounds(int rounds, const Vec3 *magnet, Vec3 moment) {
  const unsigned before = fit_now().rounds;
  for (int n = 0; n < rounds; n++) send_round(magnet, moment), usleep(1500);
  for (int waited = 0; fit_now().rounds < before + rounds && waited < 2000; waited++) usleep(1000);
  return fit_now();
}
static void check(bool ok, const char *what) {
  char line[200];
  fit_report(line, sizeof line);
  printf("  %s  %s\n        (%s)\n", ok ? "ok  " : "FAIL", what, line);
  failed += !ok;
}

int main(int argc, char **argv) {
  port = posix_openpt(O_RDWR | O_NOCTTY);
  if (port < 0 || grantpt(port) || unlockpt(port)) return perror("no pseudo-terminal"), 1;
  termios raw;
  tcgetattr(port, &raw), cfmakeraw(&raw), tcsetattr(port, TCSANOW, &raw);
  if (argc > 1 && !strcmp(argv[1], "--send")) {
    chmod(ptsname(port), 0666);
    printf("%s\n", ptsname(port)), fflush(stdout);
    for (int n = 0;; n++, usleep(1000000 / 53)) {
      const Vec3 at = {30 * cosf(n * 0.02f), 15 * sinf(n * 0.02f), 25 + 10 * sinf(n * 0.007f)};
      send_round(n < 400 ? nullptr : &at, {1500, -2500, 9000}); // (no magnet at first: the reader takes its zero)
    }
  }
  fit_start(ptsname(port), -1, nullptr);
  usleep(100000);

  const Vec3 moment = {1500, -2500, 9000};
  FitNow f = after_rounds(20, nullptr, moment);
  check(f.frames && !f.zeroed, "the first rounds go to the zero");
  f = after_rounds(60, nullptr, moment);
  check(f.zeroed && !f.present, "then, with no magnet, it says so");

  const Vec3 near = {12, -7, 25};
  f = after_rounds(40, &near, moment);
  const float size = sqrtf(moment.x * moment.x + moment.y * moment.y + moment.z * moment.z);
  check(f.valid && fabsf(f.x - near.x) < 0.5f && fabsf(f.y - near.y) < 0.5f && fabsf(f.z - near.z) < 0.5f, "a magnet 25 mm up is found to half a millimetre");
  check(fabsf(f.held - size) < 0.03f * size, "and its strength is measured and held");

  float worst = 0; // carried along a line, a millimetre a round, climbing
  for (int step = 0; step < 60; step++) {
    const Vec3 at = {12.0f - step, -7.0f + 0.5f * step, 25.0f + 0.5f * step};
    f = after_rounds(1, &at, moment);
    const float off = !f.valid ? 99 : sqrtf((f.x - at.x) * (f.x - at.x) + (f.y - at.y) * (f.y - at.y) + (f.z - at.z) * (f.z - at.z));
    worst = off > worst ? off : worst;
  }
  char line[80];
  snprintf(line, sizeof line, "followed along a line, a fit every round: worst %.2f mm off", worst);
  check(worst < 1.0f, line);

  f = after_rounds(10, nullptr, moment);
  check(f.zeroed && !f.present, "taken away again: no magnet");
  printf("a fit took %.0f us at the last, %.0f us at the most (%u fits)\n", f.fit_us, f.fit_us_most, f.fits);
  printf(failed ? "%d FAILED\n" : "all passed\n", failed);
  return failed != 0;
}
