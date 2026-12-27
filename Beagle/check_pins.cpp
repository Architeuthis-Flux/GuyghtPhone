// What the two PRU firmwares really put on the header pins, asked of the board itself with
// nothing wired: Linux reads the pins back through the GPIO registers (one read is all
// thirteen signals, 240 ns apart at best). So:
//   - at slow rates every edge is seen: the data stream byte for byte, the scan pulse for pulse
//   - at full rate nothing can be followed. What is checked there is the average time a
//     symbol and a pass take, and that the pins show only bytes that were sent.
// On the board, as root, with the firmware in /lib/firmware:  make check-pins
// It stops both PRUs and puts the pins back when it ends. No panel should be connected.
#include "board/link.h"

#include <algorithm>
#include <sched.h>
#include <time.h>

static int failed;
static void check(bool ok, const char *what) {
  if (!ok) failed++;
  printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
}
static uint64_t now_ns() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000000000ull + t.tv_nsec;
}

// The thirteen signals' pins are GPIO0 lines 32 to 95 (board/link.h's table says which): two
// registers, one read each, and the second is read only when a signal that is wanted is in
// it. The two reads are 240 ns apart, which only the slow tests look through.
static uint64_t lines_of(unsigned first, unsigned last) {
  uint64_t lines = 0;
  for (unsigned n = first; n <= last; n++) lines |= 1ull << (hw::PINS[n].line - 32);
  return lines;
}
static const uint64_t DATA_PINS = lines_of(0, 6), SCAN_PINS = lines_of(7, 12);
static inline uint64_t pins_now(uint64_t which) {
  uint64_t p = hw::gpio[0][0x48 / 4];
  if (which >> 32) p |= (uint64_t)hw::gpio[0][0x70 / 4] << 32;
  return p & which;
}
static bool level(uint64_t p, unsigned n) { return p >> (hw::PINS[n].line - 32) & 1; }
static int data_of(uint64_t p) { // DATA1-5 and LAT, as a byte of the stream
  int byte = 0;
  for (unsigned n = 0; n < 6; n++) byte |= level(p, n) << n;
  return byte;
}
static bool dclk_of(uint64_t p) { return level(p, 6); }
static bool gclk_of(uint64_t p) { return level(p, 7); }
static int row_of(uint64_t p) { // A to E
  int row = 0;
  for (unsigned n = 0; n < 5; n++) row |= level(p, 8 + n) << n;
  return row;
}

struct Change {
  uint64_t ns, pins;
};
// Watch the pins until `until`, keeping every change. (The room for them is there before
// the watching starts: getting it took 80 us, twelve symbols of the stream being watched.)
static Change changes[1 << 18];
struct Log {
  size_t n = 0;
  size_t size() const { return n; }
  const Change &operator[](size_t i) const { return changes[i]; }
  const Change &back() const { return changes[n - 1]; }
};
static uint64_t away_ns; // the longest the last watch went without looking
static Log watch(uint64_t which, uint64_t until, uint64_t first) {
  Log log;
  uint64_t looked = now_ns();
  changes[log.n++] = {looked, first & which};
  away_ns = 0;
  for (uint64_t t; (t = now_ns()) < until; looked = t) {
    if (t - looked > away_ns) away_ns = t - looked;
    if (const uint64_t p = pins_now(which); p != log.back().pins && log.n < sizeof changes / sizeof *changes) changes[log.n++] = {t, p};
  }
  return log;
}
// This thread alone on a core, ahead of everything but the interrupts themselves: those
// still hold it up, 20 to 30 us at a time (the kernel's tick, 250 times a second), so what
// is to be followed edge by edge has to be slower than that.
constexpr double HELD_UP_NS = 35000;
static void alone_on(int core) {
#ifdef __linux__
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(core, &set);
  sched_param high{99};
  if (sched_setaffinity(0, sizeof set, &set) || sched_setscheduler(0, SCHED_FIFO, &high)) perror("no core and priority of its own (the timings will be rougher)");
#endif
}

// ---- the data stream, slowly: every byte, every edge ----
static void data_slowly(bool both_edges, double hz) {
  printf("data stream at %.0f bit/s, %s:\n", hz, both_edges ? "both edges" : "rising edges only");
  uint8_t sent[64];
  for (int k = 0; k < 64; k++) sent[k] = (k * 37 + 11) & 0x3F; // no two neighbours alike
  sent[63] = 0;
  hw::data_edges(both_edges), hw::data_restart(), hw::data_rate(hz), hw::data_run(true);
  const double symbol_ns = 1e9 / hw::data_hz();
  const uint64_t before = pins_now(DATA_PINS);
  hw::data_write(sent, sizeof sent);
  const Log log = watch(DATA_PINS, now_ns() + (uint64_t)(66 * symbol_ns), before);
  int edges = 0, wrong = 0, moved = 0, early = 0;
  uint64_t data_at = 0, edge_at = 0;
  double worst_period = 0;
  for (size_t i = 1; i < log.size(); i++) {
    const Change &was = log[i - 1], &is = log[i];
    const bool clocked = dclk_of(was.pins) != dclk_of(is.pins), counts = clocked && (both_edges || dclk_of(is.pins));
    if (data_of(was.pins) != data_of(is.pins)) {
      if (clocked && both_edges) moved++; // the clock and the data in one write
      data_at = is.ns;
    }
    if (!counts) continue;
    if (edges < 64 && (data_of(was.pins) != sent[edges] || data_of(is.pins) != sent[edges])) wrong++;
    if (is.ns - data_at < 0.5 * symbol_ns - HELD_UP_NS) early++; // the edge belongs half a symbol after the data
    if (edges) worst_period = std::max(worst_period, std::abs((double)(is.ns - edge_at) - symbol_ns));
    edge_at = is.ns, edges++;
  }
  char line[120];
  snprintf(line, sizeof line, "64 clock edges seen (%d)", edges);
  check(edges == 64, line);
  check(!wrong, "at every edge the pins held the byte that was sent, before and after");
  check(!moved, "DCLK never moved together with the data");
  check(!early, "every edge came half a symbol after its data");
  snprintf(line, sizeof line, "edges one symbol apart: worst %.1f us off, of %.1f us", worst_period / 1e3, symbol_ns / 1e3);
  check(worst_period < HELD_UP_NS, line);
  check(hw::data_idle(), "PRU0 says everything is out");
}

// ---- the data stream at speed: how long a symbol takes, and whether the pins show what was sent ----
static void data_fast(uint32_t cycles) {
  // Eight bytes that differ from each other in three pins or more: a read that catches the
  // pins half way between two of them is none of the eight, never a wrong one of them.
  static const uint8_t CODE[8] = {0x00, 0x07, 0x19, 0x1E, 0x2A, 0x2D, 0x33, 0x34};
  static uint8_t sent[1 << 20];
  for (size_t k = 0; k < sizeof sent; k++) sent[k] = CODE[k * 5 & 7];
  hw::data_edges(true), hw::data_restart(), hw::data_rate(hw::PRU_HZ / cycles), hw::data_run(true);
  std::atomic<bool> done{false};
  uint32_t seen[65] = {}, clock_high = 0, reads = 0;
  std::atomic<bool> ready{false};
  std::thread reader([&] {
    alone_on(2), ready = true;
    while (!done) {
      const uint64_t p = pins_now(DATA_PINS);
      seen[data_of(p)]++, clock_high += dclk_of(p), reads++;
    }
  });
  while (!ready) usleep(100); // (it starts on this thread's core, and gets no turn there while this one spins)
  const uint64_t dry = hw::data.dry, t0 = now_ns();
  hw::data_write(sent, sizeof sent);
  const bool out = hw::wait_for(hw::data_idle, 2000000);
  const uint64_t t1 = now_ns();
  done = true, reader.join();
  uint32_t ours = 0, least = ~0u;
  for (const uint8_t c : CODE) ours += seen[c], least = std::min(least, seen[c]);
  const double took = (t1 - t0) * 1e-9 * hw::PRU_HZ / sizeof sent, meant = cycles + 22.0 / HB_CHUNK;
  char line[160];
  snprintf(line, sizeof line, "%2u cycles (%.2f Mbit/s): a symbol took %.3f cycles (%.3f meant), ring ran dry %d times, %.1f%% of %u reads were bytes sent, DCLK high in %.0f%%",
           cycles, hw::PRU_HZ / cycles / 1e6, took, meant, (int)(hw::data.dry - dry), 100.0 * ours / reads, reads, 100.0 * clock_high / reads);
  check(out && std::abs(took - meant) < 0.01 * meant && ours > 0.9 * reads && least > reads / 16 && clock_high > 0.4 * reads && clock_high < 0.6 * reads, line);
}

// The same with the ring filled first and Linux keeping away from the shared memory while
// PRU0 empties it: the PRU's pace with nothing in its way.
static void data_alone(uint32_t cycles) {
  static uint8_t sent[HB_RING_SIZE - 1024];
  hw::data_run(false), hw::data_rate(hw::PRU_HZ / cycles);
  hw::data_write(sent, sizeof sent);
  const uint64_t t0 = now_ns();
  hw::data_run(true);
  const uint64_t expected = (uint64_t)(sizeof sent * cycles * 4.0);
  while (now_ns() < t0 + expected - 20000) {}
  const bool out = hw::wait_for(hw::data_idle, 1000000);
  const double took = (now_ns() - t0) * 1e-9 * hw::PRU_HZ / sizeof sent, meant = cycles + 22.0 / HB_CHUNK;
  char line[120];
  snprintf(line, sizeof line, "%2u cycles, the ring filled beforehand and left alone: a symbol took %.3f cycles (%.3f meant)", cycles, took, meant);
  check(out && std::abs(took - meant) * sizeof sent * 4 < 4000, line); // (within 4 us in all: the start and the end are Linux's to notice)
}

// ---- the scan, slowly: every pulse of two passes ----
// Slower than any GCLK the menu offers, so that a pulse outlasts this thread's being held
// up. The waits of "16 half periods" are then at their longest (65536 cycles), not 16 half
// periods, so everything is compared with the numbers PRU1 was given (layout.h). That those
// numbers are the right ones for a GCLK rate is scan_fast's to show, from a pass's length.
static void scan_slowly(uint32_t cycles, uint32_t pulses) {
  hw::scan.cycles = cycles, hw::scan_shape(26, pulses);
  hw::scan_run(false); // (the numbers go to PRU1, which stays stopped)
  const double period_ns = 4.0 * (6 + hw::rd(HB_S_NHI) + hw::rd(HB_S_NLO)), short_ns = 4.0 * (2 + hw::rd(HB_S_NHI)), wait_ns = 4.0 * (hw::rd(HB_S_N16) + 1);
  const double pass_ns = 27 * (pulses * period_ns + 5 * wait_ns);
  printf("row scan with a GCLK period of %.0f us, %u short pulses and the long one a row (%.1f s):\n", period_ns / 1e3, pulses, 2 * pass_ns / 1e9);
  // two passes: the park after the first held for 5 ms, the one after the second until the watching is over
  std::atomic<bool> done{false}, ready{false}, started{false};
  uint64_t parked_at = 0, released_at = 0;
  std::thread keeper([&] {
    alone_on(2), ready = true;
    while (!started) {}
    while (!hw::scan_parked()) {}
    parked_at = now_ns();
    while (now_ns() < parked_at + 5000000) {}
    released_at = now_ns();
    hw::scan_release();
    while (!done) {}
  });
  while (!ready) usleep(100);
  const uint32_t parks = hw::rd(HB_S_PARKED);
  const uint64_t before = pins_now(SCAN_PINS);
  hw::scan_run(true), started = true;
  const Log log = watch(SCAN_PINS, now_ns() + (uint64_t)(2 * pass_ns + 12e6), before);
  done = true, keeper.join();
  hw::scan_run(false);
  // row by row: the address, the count of pulses, the long one, the waits either side
  int rows = 0, bad_order = 0, bad_count = 0, bad_long = 0, bad_wait = 0, moved_high = 0, in_park = 0, count = 0;
  std::vector<double> highs, periods; // of the short pulses
  uint64_t rose = 0, fell = 0, addressed = log[0].ns;
  double high_ns = 0;
  const auto row_ends = [&](int row) { // the row just finished
    if (row != 26 - rows % 27) bad_order++;
    if (count != (int)pulses + 1 && !bad_count++) printf("        (row %d of pass %d: %d pulses)\n", row, rows / 27 + 1, count);
    if (std::abs(high_ns - wait_ns) > HELD_UP_NS) bad_long++;
    rows++, count = 0;
  };
  for (size_t i = 1; i < log.size(); i++) {
    const Change &was = log[i - 1], &is = log[i];
    if (row_of(was.pins) != row_of(is.pins)) {
      if ((gclk_of(was.pins) || gclk_of(is.pins)) && !moved_high++)
        printf("        (row %d to %d, pins %016llx to %016llx, %.1f us after the change before, pulse %d)\n", row_of(was.pins), row_of(is.pins), (unsigned long long)was.pins, (unsigned long long)is.pins, (is.ns - was.ns) / 1e3, count);
      if (count) row_ends(row_of(was.pins));
      if (fell && is.ns - fell < 2 * wait_ns - HELD_UP_NS) bad_wait++;
      addressed = is.ns;
    }
    if (!gclk_of(was.pins) && gclk_of(is.pins)) {
      if (!count && rows && is.ns - addressed < 2 * wait_ns - HELD_UP_NS) bad_wait++; // (not the first row: its address was there before the watching began)
      if (count && count <= (int)pulses) highs.push_back(high_ns);
      if (count > 1 && count <= (int)pulses) periods.push_back((double)(is.ns - rose));
      if (parked_at && is.ns > parked_at && is.ns < released_at) in_park++;
      rose = is.ns, count++;
    }
    if (gclk_of(was.pins) && !gclk_of(is.pins)) high_ns = is.ns - rose, fell = is.ns;
  }
  if (count) row_ends(row_of(log.back().pins));
  char line[120];
  printf("  (the longest this went without looking at the pins: %.0f us; %zu changes seen)\n", away_ns / 1e3, log.size());
  snprintf(line, sizeof line, "two passes of 27 rows seen (%d rows), and both parks (%u)", rows, hw::rd(HB_S_PARKED) - parks);
  check(rows == 54 && hw::rd(HB_S_PARKED) - parks == 2, line);
  check(!bad_order, "the row address counts down from 26 to 0");
  snprintf(line, sizeof line, "every row has %u GCLK pulses", pulses + 1);
  check(!bad_count, line);
  // (the middle one of them all: a few are seen late, this thread having been away)
  std::sort(highs.begin(), highs.end()), std::sort(periods.begin(), periods.end());
  const double high_mid = highs.empty() ? 0 : highs[highs.size() / 2], period_mid = periods.empty() ? 0 : periods[periods.size() / 2];
  snprintf(line, sizeof line, "a short pulse is high %.1f us of %.1f (%.1f and %.1f were asked for)", high_mid / 1e3, period_mid / 1e3, short_ns / 1e3, period_ns / 1e3);
  check(std::abs(high_mid - short_ns) < 1000 && std::abs(period_mid - period_ns) < 1000, line);
  check(!bad_long, "the last pulse of a row is the long one");
  check(!bad_wait, "GCLK stays low for two of the long waits before the address changes, and two after");
  check(!moved_high, "the address never changes while GCLK is high");
  check(!in_park, "no GCLK while parked, until Linux lets go");
}

// ---- the scan at speed: how long a pass takes, and how long it sits parked waiting for Linux ----
static void scan_fast(double hz, uint32_t pulses, double seconds) {
  hw::scan_rate(hz), hw::scan_shape(26, pulses);
  hw::wr(HB_S_WAITMAX, 0);
  hw::scan_run(true);
  uint64_t first = 0, last = 0, passes = 0, waited = 0;
  for (const uint64_t until = now_ns() + (uint64_t)(seconds * 1e9); now_ns() < until;) {
    if (!hw::scan_parked()) continue;
    last = now_ns(), first = first ? first : last, passes++;
    hw::scan_release();
    waited += hw::rd(HB_S_WAITED); // (the park before this one, or this one: either way one a pass)
  }
  hw::scan_run(false);
  const double pass_cycles = (double)(last - first) * 1e-9 * hw::PRU_HZ / (passes - 1), wait_cycles = (double)waited * HB_WAIT_CYCLES / passes;
  const double meant = 27.0 * (pulses * hw::scan.cycles + 5 * 8 * hw::scan.cycles + 15) + 12;
  char line[200];
  snprintf(line, sizeof line, "GCLK %.2f MHz: a pass took %.1f us, of which parked %.2f us (longest park %.1f us); the rows themselves %.0f cycles (%.0f meant): %.0f passes a second",
           hw::scan_hz() / 1e6, pass_cycles * 4e-3, wait_cycles * 4e-3, hw::rd(HB_S_WAITMAX) * HB_WAIT_CYCLES * 4e-3, pass_cycles - wait_cycles, meant, hw::PRU_HZ / pass_cycles);
  check(passes > 10 && std::abs(pass_cycles - wait_cycles - meant) < 0.003 * meant, line);
}

int main() {
  if (!hw::begin()) return 1;
  atexit(hw::end);
  if (!hw::real) return printf("This is the model, not the board: there are no pins to read.\n"), 1;
  memset(changes, 1, sizeof changes); // (so the memory is really there)
  alone_on(3);
  for (unsigned pin = 0; pin <= 12; pin++) {
    if (hw::PINS[pin].bank != 0 || hw::PINS[pin].line < 32 || hw::PINS[pin].line > 95) return printf("%s is not one of GPIO0's lines 32 to 95: this check cannot read it.\n", hw::PINS[pin].header), 1;
    hw::pin_pru(pin);
  }
  printf("the pins under test:");
  for (unsigned pin = 0; pin <= 12; pin++) printf(" %s", hw::PINS[pin].header);
  printf("\n");
  data_slowly(true, 5000);
  data_slowly(true, 2000);  // (the counted loop with other delays)
  data_slowly(false, 5000); // (last: it leaves DCLK high)
  printf("data stream at speed (a million symbols each):\n");
  for (uint32_t cycles = 9; cycles <= 17; cycles++) data_fast(cycles);
  data_fast(25);
  for (const uint32_t cycles : {9u, 10u, 12u, 14u}) data_alone(cycles);
  hw::data_run(false);
  scan_slowly(50000, 512);
  scan_slowly(30000, 7);
  printf("row scan at speed:\n");
  scan_fast(25e6, 512, 3);
  scan_fast(12.5e6, 512, 2);
  if (*hw::trouble) printf("%s\n", hw::trouble), failed++;
  printf(failed ? "%d FAILED\n" : "all passed\n", failed);
  return failed != 0;
}
