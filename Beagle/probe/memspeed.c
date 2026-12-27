// How fast Linux reads and writes the PRUs' shared RAM through /dev/mem. cc -O2 memspeed.c, run as root on the board.
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(int argc, char **argv) {
  int f = open("/dev/mem", O_RDWR | O_SYNC);
  volatile uint8_t *sh = mmap(0, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0x30050000);
  if (sh == MAP_FAILED) return perror("mmap"), 1;
  volatile uint32_t *w = (volatile uint32_t *)sh;
  w[0] = 0x11111111, w[0x8000 / 4] = 0x22222222, w[0xFFFC / 4] = 0x33333333;
  printf("at 0: %08x, at 0x8000: %08x, at 0xFFFC: %08x (three different values = 64 KB, no mirror)\n", w[0], w[0x8000 / 4], w[0xFFFC / 4]);
  static uint8_t buf[0xF000], back[0xF000];
  for (unsigned i = 0; i < sizeof buf; i++) buf[i] = i * 7 + (i >> 8);
  int width = argc > 1 ? argv[1][0] - '0' : 4;
  double t = now();
  for (int k = 0; k < 50; k++) {
    if (width == 8) { volatile uint64_t *p = (volatile uint64_t *)(sh + 0x1000); const uint64_t *q = (const uint64_t *)buf; for (unsigned i = 0; i < sizeof buf / 8; i++) p[i] = q[i]; }
    else if (width == 4) { volatile uint32_t *p = (volatile uint32_t *)(sh + 0x1000); const uint32_t *q = (const uint32_t *)buf; for (unsigned i = 0; i < sizeof buf / 4; i++) p[i] = q[i]; }
    else { volatile uint8_t *p = sh + 0x1000; for (unsigned i = 0; i < sizeof buf; i++) p[i] = buf[i]; }
  }
  double d = now() - t;
  printf("%d-byte stores: %.1f MB/s (%.0f ns a store)\n", width, 50 * sizeof buf / d / 1e6, d / (50.0 * sizeof buf / width) * 1e9);
  for (unsigned i = 0; i < sizeof buf / 4; i++) ((uint32_t *)back)[i] = ((volatile uint32_t *)(sh + 0x1000))[i];
  printf("read back right: %s\n", memcmp(back, buf, sizeof buf) ? "NO" : "yes");
  t = now(); uint32_t s = 0;
  for (int k = 0; k < 200000; k++) s += w[1];
  printf("one 32-bit read: %.0f ns\n", (now() - t) / 200000 * 1e9);
  for (unsigned i = 0; i < 0x10000 / 4; i++) w[i] = 0;
  return 0;
}
