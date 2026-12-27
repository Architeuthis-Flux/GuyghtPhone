// The PocketBeagle 2 as the board ../../src/main.cpp was written for: the same names as the
// Arduino core and the Pico SDK give it on the RP2350 (and as the stand-in of
// ../../test/sim gives it on the computer), so that file compiles here as it is.
//
//   the PIO programs    the two PRUs (link.h): mbi_data is PRU0, mbi_scan is PRU1
//   DMA into the PIO    bytes copied into PRU0's ring by whoever sends them
//   the PIO interrupt   a thread that spins on PRU1's "parked" word and calls the handler
//   the second core     a thread (../hubba.cpp)
//   the 1 kHz timer     a thread
//   flash and EEPROM    files in board::dir
//   Serial              board::serial_fd: the USB gadget port, or a pseudo-terminal
//   GPIO                the pad and GPIO registers (link.h); the ADC through the kernel's driver
#pragma once
#include <cctype>
#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include <vector>

#include <dirent.h>
#include <poll.h>
#include <sched.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>

#define PICO_NO_HARDWARE 1 // (panel.pio.h then leaves the PIO programs out)
typedef unsigned int uint;

#include "link.h"

namespace board {
inline std::string dir = "data"; // the "flash": the settings, the knobs, the presets, the stored picture
inline int serial_fd = -1;
inline std::atomic<bool> stopping{false};
inline std::recursive_mutex timer_lock; // noInterrupts(): the 1 kHz sampler is kept out
inline std::vector<std::thread> threads;

// The board's four cores (hubba.cpp shares them out): this thread on these and no others.
inline void on_cores(unsigned mask) {
#ifdef __linux__
  cpu_set_t set;
  CPU_ZERO(&set);
  for (int core = 0; core < 4; core++)
    if (mask >> core & 1) CPU_SET(core, &set);
  if (hw::real && sched_setaffinity(0, sizeof set, &set)) perror("no cores for a thread");
#endif
}
// This thread at a real-time priority. 1, the lowest: ahead of every ordinary program, level
// with the kernel's own per-core threads, which get their turn when it yields or sleeps.
inline void real_time(int priority = 1) {
#ifdef __linux__
  sched_param low{priority};
  if (hw::real && sched_setscheduler(0, SCHED_FIFO, &low)) perror("no real-time priority for a thread");
  if (!hw::real) prctl(PR_SET_TIMERSLACK, 1000); // (the model: its sleeps to a microsecond as the board's real-time ones are; the kernel adds 50 us to an ordinary thread's otherwise)
  hw::real_time_thread = hw::real;
#endif
}
inline std::atomic<uint32_t> timer_late_us{0}; // the latest the 1 kHz timer has been
inline std::atomic<bool> drum_read_apart{false}; // toy.h reads the drum itself (ctl::Floating: its three legs have no common one), and gpio_get_all() has its two pins high for main.cpp's own encoder: nobody turning it
inline void nap_us(uint64_t us) {
  timespec t{(time_t)(us / 1000000), (long)(us % 1000000) * 1000};
  nanosleep(&t, nullptr);
}
} // namespace board

// ---- time ----
inline uint64_t micros64() {
  static const uint64_t began = hw::now_us();
  return hw::now_us() - began + 1000000; // (a second in, as a board is by the time setup() runs)
}
inline uint32_t millis() { return (uint32_t)(micros64() / 1000); }
inline uint32_t micros() { return (uint32_t)micros64(); }
inline void delay(uint32_t ms) { board::nap_us(ms * 1000ull); }
inline void busy_wait_us_32(uint32_t us) {
  for (const uint64_t until = hw::now_us() + us; hw::now_us() < until;) {}
}
inline void tight_loop_contents() { sched_yield(); }
inline void noInterrupts() { board::timer_lock.lock(); }
inline void interrupts() { board::timer_lock.unlock(); }

struct repeating_timer {};
typedef repeating_timer repeating_timer_t;
inline bool add_repeating_timer_us(int64_t period_us, bool (*callback)(repeating_timer_t *), void *, repeating_timer_t *) {
  board::threads.emplace_back([=] {
    // Ahead of the threads that load frames: as an ordinary thread it was up to 9.6 ms late
    // (a whole frame's loading) whenever it woke on a core one of those was busy on, and an
    // encoder is read by this. Its work is a few microseconds each time.
    board::real_time(2);
    const uint64_t step = period_us < 0 ? -period_us : period_us;
    for (uint64_t due = hw::now_us() + step; !board::stopping; due += step) {
      if (const uint64_t now = hw::now_us(); now < due) board::nap_us(due - now);
      if (const uint64_t late = hw::now_us() - due; late > board::timer_late_us) board::timer_late_us = late;
      std::lock_guard<std::recursive_mutex> held(board::timer_lock);
      callback(nullptr);
    }
  });
  return true;
}

// ---- serial ----
struct BeagleSerial {
  std::string in; // read from the port, not yet taken
  size_t at = 0;
  void begin(int) {}
  operator bool() const { return board::serial_fd >= 0; } // (whether the other end has it open cannot be told: see README)
  void fill() {
    if (at == in.size()) in.clear(), at = 0;
    char buf[65536];
    const ssize_t n = ::read(board::serial_fd, buf, sizeof buf);
    if (n > 0) in.append(buf, n);
  }
  int available() { return fill(), (int)(in.size() - at); }
  int read() { return available() ? (uint8_t)in[at++] : -1; }
  size_t take(uint8_t *to, size_t n) {
    fill();
    const size_t got = in.size() - at < n ? in.size() - at : n;
    return memcpy(to, in.data() + at, got), at += got, got;
  }
  // All of it, waiting for a reader that is slow. With nobody reading, the port's buffer
  // fills, and after a fifth of a second of nothing going the rest is dropped.
  size_t write(const char *s, size_t n) {
    size_t sent = 0;
    for (int stuck = 0; sent < n;) {
      const ssize_t k = ::write(board::serial_fd, s + sent, n - sent);
      if (k > 0) {
        sent += k, stuck = 0;
        continue;
      }
      pollfd room{board::serial_fd, POLLOUT, 0};
      if (++stuck > 4 || poll(&room, 1, 50) < 0) break;
    }
    return n;
  }
  size_t write(const uint8_t *s, size_t n) { return write((const char *)s, n); }
  size_t write(uint8_t c) { return write((const char *)&c, 1); }
  size_t write(int c) { return write((uint8_t)c); }
  size_t print(const char *s) { return write(s, strlen(s)); }
  size_t println(const char *s) { return print(s) + print("\r\n"); }
  size_t printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return write(buf, n < (int)sizeof buf ? n : sizeof buf - 1);
  }
  void flush() {}
};
inline BeagleSerial Serial;
inline void tud_task() {}
inline size_t tud_cdc_read(uint8_t *to, size_t n) { return Serial.take(to, n); }
struct BeagleUsb {
  int mutex;
};
inline BeagleUsb USB;
struct CoreMutex {
  CoreMutex(int *, bool) {}
  explicit operator bool() const { return true; }
};

// ---- flash: files in board::dir ----
// A file is read whole when it is opened, and written whole (to a name beside it, then
// renamed over it) when it is closed: a write that is cut short leaves the old file.
namespace board {
inline std::string path(const char *name) { return dir + "/" + (name + (*name == '/')); }
inline std::map<std::string, std::string> unwritten; // files not written yet: see spit()
inline bool slurp(const std::string &file, std::string &body) {
  if (const auto held = unwritten.find(file); held != unwritten.end()) return body = held->second, true;
  FILE *f = fopen(file.c_str(), "rb");
  if (!f) return false;
  char buf[65536];
  for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) body.append(buf, n);
  return fclose(f), true;
}
inline bool spit_now(const std::string &file, const std::string &body) {
  const std::string fresh = file + ".new";
  FILE *f = fopen(fresh.c_str(), "wb");
  if (!f) return false;
  const bool ok = fwrite(body.data(), 1, body.size(), f) == body.size() && !fflush(f) && !fsync(fileno(f));
  return fclose(f), ok && !rename(fresh.c_str(), file.c_str());
}
// For the first seconds of the board's start its disk is read-only, and Hubba is running by
// then (main.cpp counts the starts in a file). Such a write is held here and made by
// spit_late(), which the main loop calls every two seconds; a read sees what is held.
inline bool spit(const std::string &file, const std::string &body) {
  if (spit_now(file, body)) return unwritten.erase(file), true;
  if (errno != EROFS) return false;
  return unwritten[file] = body, true;
}
inline void spit_late() {
  for (auto it = unwritten.begin(); it != unwritten.end();) it = spit_now(it->first, it->second) ? unwritten.erase(it) : std::next(it);
}
} // namespace board
struct File {
  std::string name, body;
  bool ok = false, writing = false;
  size_t at = 0;
  operator bool() const { return ok; }
  int available() { return ok && !writing ? (int)(body.size() - at) : 0; }
  int read() { return available() > 0 ? (uint8_t)body[at++] : -1; }
  size_t read(uint8_t *to, size_t n) {
    const size_t got = (size_t)available() < n ? available() : n;
    return memcpy(to, body.data() + at, got), at += got, got;
  }
  size_t write(const uint8_t *from, size_t n) { return ok && writing ? body.append((const char *)from, n), n : 0; }
  size_t print(const char *s) { return write((const uint8_t *)s, strlen(s)); }
  size_t print(char c) { return write((const uint8_t *)&c, 1); }
  void close() {
    if (ok && writing) board::spit(name, body);
    ok = false;
  }
};
struct String {
  std::string s;
  const char *c_str() const { return s.c_str(); }
};
struct Dir {
  std::vector<std::string> names;
  size_t at = 0;
  bool next() { return at++ < names.size(); }
  String fileName() { return {names[at - 1]}; }
};
struct FSInfo {
  size_t totalBytes, usedBytes;
};
struct BeagleFS {
  bool begin() { return !mkdir(board::dir.c_str(), 0755) || errno == EEXIST; }
  Dir openDir(const char *) {
    Dir d;
    if (DIR *all = opendir(board::dir.c_str())) {
      while (const dirent *e = readdir(all))
        if (e->d_name[0] != '.') d.names.push_back(e->d_name);
      closedir(all);
    }
    return d;
  }
  bool info(FSInfo &i) { // the disk the folder is on
    struct statvfs v;
    if (statvfs(board::dir.c_str(), &v)) return false;
    i.totalBytes = (size_t)v.f_blocks * v.f_frsize, i.usedBytes = i.totalBytes - (size_t)v.f_bavail * v.f_frsize;
    return true;
  }
  bool exists(const char *name) { return !access(board::path(name).c_str(), F_OK); }
  bool remove(const char *name) { return !unlink(board::path(name).c_str()); }
  File open(const char *name, const char *mode) {
    File f;
    f.name = board::path(name), f.writing = *mode == 'w';
    f.ok = f.writing || board::slurp(f.name, f.body);
    return f;
  }
};
inline BeagleFS LittleFS;
struct BeagleEeprom { // as the core's: a copy in memory, filled by begin() and written out by commit()
  uint8_t copy[4096];
  void begin(size_t) {
    std::string body;
    memset(copy, 0xFF, sizeof copy); // a blank flash
    mkdir(board::dir.c_str(), 0755);
    if (board::slurp(board::path("eeprom"), body)) memcpy(copy, body.data(), body.size() < sizeof copy ? body.size() : sizeof copy);
  }
  template <typename T> void get(int at, T &t) { memcpy(&t, copy + at, sizeof t); }
  template <typename T> void put(int at, const T &t) { memcpy(copy + at, &t, sizeof t); }
  bool commit() { return board::spit(board::path("eeprom"), std::string((const char *)copy, sizeof copy)); }
};
inline BeagleEeprom EEPROM;
struct BeagleChip {
  uint32_t hwrand32() { return std::random_device{}(); }
};
inline BeagleChip rp2040;

// ---- pins ----
enum { GPIO_IN, GPIO_OUT, OUTPUT, LOW = 0, HIGH = 1, LED_BUILTIN = 25 };
namespace board {
constexpr char LED[] = "/sys/class/leds/beaglebone:green:usr4/"; // the board's fourth LED stands in for the RP2350's
inline void led_write(const char *file, const char *value) {
  if (FILE *f = fopen((std::string(LED) + file).c_str(), "w")) fputs(value, f), fclose(f);
}
// The ADC: the board's AD7291, through the kernel (0 to 4095 for 0 to 3.3 V, as the RP2350's).
// One read takes 0.6 ms, far too long for main.cpp's loop, which takes sixteen at a go: a
// thread reads both inputs in turn, each some 110 times a second, and adc_read() hands back
// the latest. After a pull has changed, it waits for a reading begun since.
inline std::atomic<int> adc_value[2], adc_input{0};
inline std::atomic<uint32_t> adc_changes{0}, adc_as_of[2];
// The knob's reading, steadied. Kevin, 2026-12-25, on the first board here whose analog chip answers: "we need some
// smoothing on the brightness knob, it's showing the ripple in the brightness". Read that evening with the knob still:
// 414 readings in 2 s from 3101 to 4095 about a mean of 3671, a scatter of 232, each reading unlike the one before
// (the cell tap the same in proportion). main.cpp takes a reading that is more than 40 from the last as the knob
// turned (potk.slack), and its eight readings at a go are one reading here: the brightness followed the scatter.
// Two running means of the readings (125 a second). The slow one, over 512 (4 s), is what is handed on: 7 counts of
// scatter left, a sixth of main.cpp's slack. The quick one, over 32 (a quarter of a second, 29 counts), says when the
// knob has really been turned: MOVED away from the slow one (five times what the two scatter between them). From
// then, and for FOLLOW readings (a second) after the last such, the quick one is handed on, so a turn is followed as
// it is made and ends where the knob stopped; then the slow one takes over from there. The first 32 readings are
// their plain mean.
// ponytail: a turn of less than MOVED (150 of 4095: under 4 %) is followed over seconds, not at once. Less ripple at
// the pin (a capacitor from the wiper to ground, if it is on the wiper) would let both means be shorter.
struct Steadied {
  static constexpr int FIRST = 32, FOLLOW = 125;
  static constexpr float QUICK = 1 / 32.f, SLOW = 1 / 512.f, MOVED = 150;
  float quick = 0, slow = 0, sum = 0;
  int readings = 0, following = 0;
  int step(int reading) { // a reading in, the steadied one out
    if (readings < FIRST) return sum += reading, quick = slow = sum / ++readings, (int)(slow + 0.5f);
    quick += (reading - quick) * QUICK, slow += (reading - slow) * SLOW;
    if (quick - slow > MOVED || slow - quick > MOVED) following = FOLLOW;
    if (following) following--, slow = quick;
    return (int)(slow + 0.5f);
  }
};
// The knob's two stops. Kevin, 2026-12-25, 23:15: "the knob is at the top, fix the top end, the knob can tuck into the
// case so allow it to adjust to fully maximum brightness and minimum". At its top stop the readings clip at 4095 (read
// then: 3775 to 4095, a mean of 4000 second after second), so their mean stops short of main.cpp's last step of 64
// (4032 on): one step, 5 %, under the budget. The steadied reading from knob_low to knob_high is spread over 0 to
// 4095: a stop, and the last of the travel before it, is the end itself.
// ponytail: knob_high is 5 % under ONE evening's mean at the top (on USB power); knob_low is a guess, the knob not
// yet read at its bottom (160: over what readings of 0 scattered as widely as the top's would steady to, 129). The status file's "knob" line has the steadied reading: look at it at each stop, and set
// the two with HUBBA_KNOB_ENDS="low high" in Hubba's environment, or here.
inline int knob_low = 160, knob_high = 3800;
inline std::atomic<int> adc_knob{-1}; // the knob's steadied reading before it is spread (-1: none yet): for the status
inline int knob_spread(int steadied) { return std::min(4095, std::max(0, (steadied - knob_low) * 4095 / (knob_high - knob_low))); }
inline bool adc_up[2], adc_down[2], adc_running;
inline std::atomic<bool> adc_there{false}; // the ADC's files are open
inline void adc_begin() {
  if (adc_running) return;
  adc_running = true;
  if (int low, high; getenv("HUBBA_KNOB_ENDS") && sscanf(getenv("HUBBA_KNOB_ENDS"), "%d %d", &low, &high) == 2 && low >= 0 && high > low) knob_low = low, knob_high = high;
  if (!hw::real) return;
  threads.emplace_back([] {
    int f[2] = {-1, -1};
    while (!stopping && f[1] < 0) { // (the ADC's driver may come in after Hubba, started early in the board's boot: keep asking)
      if (f[0] < 0) f[0] = open("/sys/bus/iio/devices/iio:device0/in_voltage0_raw", O_RDONLY);
      if (f[0] >= 0) f[1] = open("/sys/bus/iio/devices/iio:device0/in_voltage1_raw", O_RDONLY);
      if (f[1] < 0) nap_us(200000);
    }
    adc_there = true;
    while (!stopping)
      for (int n = 0; n < 2; n++) {
        char text[16] = "";
        const uint32_t as_of = adc_changes;
        static Steadied knob;
        if (pread(f[n], text, sizeof text - 1, 0) > 0) { // (the knob with no pull on it is steadied and spread; with one, main.cpp is asking whether a pot is there: as read)
          if (n == 0 && !adc_up[0] && !adc_down[0]) adc_knob = knob.step(atoi(text)), adc_value[0] = knob_spread(adc_knob);
          else adc_value[n] = atoi(text);
          adc_as_of[n] = as_of;
        }
        nap_us(4000); // (round and round without a pause it took a fifth of a core; with a pause of 1 ms, until 2026-12-13, still an eighth, on the core the desktop has: 2,500 interrupts a second for a knob. Each input is now read 110 times a second)
      }
  });
}
inline void adc_pulls(uint pin, bool up, bool down) {
  if (pin != 26 && pin != 27) return;
  adc_up[pin - 26] = up, adc_down[pin - 26] = down;
  nap_us(200); // the pin settles
  adc_changes++;
}
} // namespace board
inline void pinMode(int pin, int) {
  if (pin == LED_BUILTIN && hw::real) board::led_write("trigger", "none");
}
inline void digitalWrite(int pin, int level) { // (main.cpp writes the LED every time round its loop: only a change goes to the kernel)
  static int lit = -1;
  if (pin != LED_BUILTIN || !hw::real || lit == !!level) return;
  board::led_write("brightness", (lit = !!level) ? "1" : "0");
}
inline void gpio_init(uint pin) { hw::pin_gpio(pin); }
inline void gpio_set_pulls(uint pin, bool up, bool down) { hw::pin_pulls(pin, up, down), board::adc_pulls(pin, up, down); }
inline void gpio_disable_pulls(uint pin) { gpio_set_pulls(pin, false, false); }
inline void gpio_pull_up(uint pin) { gpio_set_pulls(pin, true, false); }
inline void gpio_set_input_enabled(uint pin, bool on) { hw::pin_receiver(pin, on); }
inline void gpio_set_dir(uint pin, int out) { hw::pin_dir(pin, out); }
inline void gpio_put(uint pin, int level) { hw::pin_put(pin, level); }
inline bool gpio_get(uint pin) { return hw::pin_get(pin); }
inline uint32_t gpio_get_all() { // the controls, GP14 to GP21 (a pin with no place on this board reads high: nothing pressed)
  uint32_t all = ~0u;
  for (uint pin = board::drum_read_apart ? 16 : 14; pin <= 21; pin++) // (14 and 15 are the drum's A and B)
    if (!hw::pin_get(pin)) all &= ~(1u << pin);
  return all;
}
inline void gpio_put_masked(uint32_t mask, uint32_t value) {
  for (uint pin = 0; pin < 28; pin++)
    if (mask >> pin & 1) hw::pin_put(pin, value >> pin & 1);
}
inline void adc_init() { board::adc_begin(); }
inline void adc_gpio_init(uint pin) { gpio_disable_pulls(pin); }
inline void adc_select_input(uint n) { board::adc_input = n & 1; }
inline int adc_read() {
  const int n = board::adc_input;
  if (!board::adc_there) return board::adc_up[n] ? 3900 : board::adc_down[n] ? 95 : 930; // no ADC (the model): a pin with nothing on it
  hw::wait_for([n] { return board::adc_as_of[n] == board::adc_changes; }, 20000);
  return board::adc_value[n];
}

// ---- the PIO, its interrupt, the DMA: the PRUs ----
struct BeaglePio {
  // main.cpp clears the data machine's "stalled" bit and then waits for it: here the bit
  // reads as set once PRU0 has put out every byte it was given.
  struct Stalled {
    void operator=(uint32_t) {}
    operator uint32_t() const { return hw::data_idle() ? 1u << 24 : 0; }
  } fdebug;
  uint32_t txf[4];
};
typedef BeaglePio *PIO;
inline BeaglePio beagle_pio;
#define pio0 (&beagle_pio)
enum { PIO_FDEBUG_TXSTALL_LSB = 24, PIO_FIFO_JOIN_TX = 1, DMA_SIZE_8 = 0, PIO0_IRQ_0 = 7, pis_interrupt0 = 8, pio_isr = 6, pio_osr = 7, clk_sys = 5 };
enum { SM_IS_DATA = 0, SM_IS_SCAN = 1 }; // main.cpp's SM_DATA and SM_SCAN
struct pio_sm_config {};
struct dma_channel_config {};
struct pio_program {};
inline pio_program mbi_data_program, mbi_scan_program;
inline pio_sm_config mbi_data_program_get_default_config(uint) { return {}; }
inline pio_sm_config mbi_scan_program_get_default_config(uint) { return {}; }
inline uint32_t clock_get_hz(int) { return (uint32_t)hw::PRU_HZ; } // the PRUs' clock: what the rates divide down from

namespace board {
// What main.cpp gives the scan machine through its FIFO and by instructions run on it
// (scan_start): rows - 1 into ISR, GCLKs a row - 2 into OSR.
inline std::deque<uint32_t> scan_fifo;
inline uint32_t scan_osr, scan_isr;
enum : uint { RUN_JMP = 1, RUN_PULL, RUN_ISR_FROM_OSR };
inline void (*pass_handler)();
inline std::atomic<bool> pass_on{false};
inline bool pass_started;
// THE PASS THREAD SLEEPS THROUGH MOST OF A PASS and is awake PASS_EARLY_US before the next park is due; from then
// on it looks all the time, as it did all of the time until 2026-12-22 (one of the board's four cores, always,
// with that core's own kernel threads waiting behind it; Kevin, 2026-12-22: "apply it to the pocketbeagle build
// (like the sleep thing)"). A pass's length is the shorter of the last two times from park to park (one with a
// VSYNC in it is longer). It looks all the time again, until it has two more: after new settings of the scan,
// after a pause, and, for PASS_WATCH parks, whenever the scan was parked already at the first look after a sleep
// (it slept too long: that pass stood dark for longer). PASS_EARLY_US 0: no sleep at all. On the model too, so
// that the sums run somewhere (there an ordinary thread's sleep of half a millisecond ends 0.07 to 0.15 ms late in
// the middle and over 0.2 ms late one time in ten, measured on the tablet and the Mac: a handful of sleeps, one
// too long, then the 1,000 parks of looking: 1 % asleep. It pays only where a waking is late less than once in
// some thousands: a real-time thread on a core of its own may be that). NOT YET RUN ON A BOARD: there was none. The status file's "park ... the longest"
// is the measure (0.6 to 0.8 us as a rule before, 20 to 70 us a few times a second by the kernel's tick:
// README.md), with its "sleep" line and "passes a second". A pass is 0.6 ms at 25 MHz and 513 GCLKs a row: with
// 200 us it sleeps two thirds of that; a pass under twice PASS_EARLY_US is not slept in at all.
constexpr uint32_t PASS_EARLY_US = 200, PASS_WATCH = 1000;
inline std::atomic<uint64_t> pass_asleep_us{0}; // how long the pass thread has slept, in all (the status file says its share)
inline std::atomic<uint32_t> pass_sleeps{0}, pass_overslept{0}; // how often it has slept, and how often the scan was parked already when it woke
inline void pass_begin() { // the interrupt: a thread that looks for the scan parked
  if (pass_started) return;
  pass_started = true;
  threads.emplace_back([] {
    on_cores(1 << 3), real_time();
    uint64_t seen = 0, last[2] = {0, 0}; // when the last park was seen; the last two times from park to park, us (0: not known)
    uint32_t gen = 0, watch = 0;          // the scan's settings as of then; parks still to look all the time for
    bool slept = false;                   // this look is the first since a sleep
    for (uint32_t turn = 0; !stopping; turn++) {
      if (pass_on && pass_handler && hw::scan_parked()) {
        const uint64_t now = hw::now_us(), took = seen ? now - seen : 0;
        pass_handler();
        const uint32_t g = hw::scan.gen;
        if (slept) watch = PASS_WATCH, last[0] = last[1] = 0, pass_overslept++;
        else if (g != gen || !took || took > 100000) last[0] = last[1] = 0;
        else last[0] = last[1], last[1] = took;
        seen = now, gen = g, slept = false;
        if (watch) watch--;
        else if (const uint64_t pass = last[0] < last[1] ? last[0] : last[1]; PASS_EARLY_US && pass >= 2 * PASS_EARLY_US)
          if (const uint64_t gone = hw::now_us() - now; gone + PASS_EARLY_US < pass) pass_sleeps++, pass_asleep_us += pass - PASS_EARLY_US - gone, nap_us(pass - PASS_EARLY_US - gone), slept = true; // (gone: the handler's own time; a VSYNC is sent in it)
        continue;
      }
      slept = false;
      if (!hw::real) hw::model_wait_park(200); // (the model has no core to give away: asleep until its PRU1 parks, which wakes it)
      else if (!(turn & 63)) sched_yield(); // the kernel's own threads on this core get their turn
    }
  });
}
} // namespace board
inline uint pio_add_program(PIO, const pio_program *) { return 0; }
inline uint pio_encode_jmp(uint) { return board::RUN_JMP; }
inline uint pio_encode_pull(bool, bool) { return board::RUN_PULL; }
inline uint pio_encode_mov(int to, int from) { return to == pio_isr && from == pio_osr ? board::RUN_ISR_FROM_OSR : 0; }
inline void pio_sm_set_clkdiv(PIO, uint sm, float div) { // an instruction is half a bit, or half a GCLK period
  const double hz = hw::PRU_HZ / (2.0 * div);
  sm == SM_IS_DATA ? hw::data_rate(hz) : hw::scan_rate(hz);
}
inline void pio_sm_set_wrap(PIO, uint sm, uint from, uint to) { // all four instructions of mbi_data: both edges
  if (sm == SM_IS_DATA) hw::data_edges(to - from == 3);
}
inline void pio_sm_exec(PIO, uint sm, uint what) {
  if (sm == SM_IS_DATA && what == board::RUN_JMP) hw::data_restart();
  if (sm == SM_IS_SCAN && what == board::RUN_PULL && !board::scan_fifo.empty()) board::scan_osr = board::scan_fifo.front(), board::scan_fifo.pop_front();
  if (sm == SM_IS_SCAN && what == board::RUN_ISR_FROM_OSR) board::scan_isr = board::scan_osr;
}
inline void pio_sm_exec_wait_blocking(PIO pio, uint sm, uint what) { pio_sm_exec(pio, sm, what); }
inline void pio_sm_put_blocking(PIO, uint sm, uint32_t value) {
  const uint8_t byte = value;
  if (sm == SM_IS_DATA) hw::data_write(&byte, 1);
  else board::scan_fifo.push_back(value);
}
inline void pio_sm_put(PIO pio, uint sm, uint32_t value) { pio_sm_put_blocking(pio, sm, value); }
inline void pio_interrupt_clear(PIO, uint) { hw::scan_release(); }
inline void pio_sm_set_enabled(PIO, uint sm, bool on) {
  if (sm == SM_IS_DATA) return hw::data_run(on);
  if (on) hw::scan_shape(board::scan_isr, board::scan_osr + 1); // (OSR + 1 short pulses, then the stretched one)
  hw::scan_run(on);
}
inline void pio_sm_clear_fifos(PIO, uint sm) {
  if (sm == SM_IS_SCAN) board::scan_fifo.clear();
}
inline void pio_sm_restart(PIO, uint) {}
inline void pio_gpio_init(PIO, uint pin) { hw::pin_pru(pin); }
inline void pio_sm_init(PIO, uint, uint, const pio_sm_config *) {}
inline void pio_sm_set_consecutive_pindirs(PIO, uint, uint, uint, bool) {}
inline void pio_set_irq0_source_enabled(PIO, int, bool) {}
inline uint pio_get_dreq(PIO, uint, bool) { return 0; }
inline void sm_config_set_out_pins(pio_sm_config *, uint, uint) {}
inline void sm_config_set_sideset_pins(pio_sm_config *, uint) {}
inline void sm_config_set_out_shift(pio_sm_config *, bool, bool, uint) {}
inline void sm_config_set_fifo_join(pio_sm_config *, int) {}
inline int dma_claim_unused_channel(bool) { return 0; }
inline dma_channel_config dma_channel_get_default_config(int) { return {}; }
inline void channel_config_set_transfer_data_size(dma_channel_config *, int) {}
inline void channel_config_set_dreq(dma_channel_config *, uint) {}
inline void dma_channel_configure(int, const dma_channel_config *, volatile void *, const void *, uint, bool) {}
inline void dma_channel_transfer_from_buffer_now(int, const void *from, size_t n) { hw::data_write((const uint8_t *)from, n); }
inline void dma_channel_wait_for_finish_blocking(int) {} // (the bytes are in the ring; "all out" is the stalled bit's to say)
inline void irq_set_exclusive_handler(int, void (*handler)()) { board::pass_handler = handler; }
inline void irq_set_enabled(int, bool on) {
  board::pass_on = on;
  if (on) board::pass_begin();
}
// The pico SDK's recursive mutex, and FAIR to one who waits, which a std::mutex is not: let go, it is anybody's, and the
// thread that has just let go has it again long before a waiter is awake. The pictures' thread does exactly that while
// the probe's light is on (a picture straight after a picture, 12 ms each, at 90 a second), and the main loop, asking
// for the lock to write the panel's set-up again, stood for up to twelve seconds on 2026-12-13: no fit went to the
// desktop in that time, so the tap's ring showed and no click came. So: whoever lets go while another waits stands
// aside until that one has it (5 ms at the most; it is usually there within the first 50 us).
struct recursive_mutex_t {
  std::recursive_mutex m;
  std::atomic<int> waiting{0};
  int depth = 0; // how often its owner has it (the owner's alone to touch)
};
#define auto_init_recursive_mutex(name) static recursive_mutex_t name
inline void recursive_mutex_enter_blocking(recursive_mutex_t *m) {
  if (!m->m.try_lock()) m->waiting++, m->m.lock(), m->waiting--;
  m->depth++;
}
inline void recursive_mutex_exit(recursive_mutex_t *m) {
  const bool free_now = --m->depth == 0;
  m->m.unlock();
  for (int n = 0; free_now && m->waiting && n < 100; n++) board::nap_us(50);
}
inline bool recursive_mutex_try_enter(recursive_mutex_t *m, uint32_t *) {
  if (!m->m.try_lock()) return false;
  return m->depth++, true;
}
