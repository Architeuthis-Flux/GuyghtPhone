// A stand-in for the board, so that main.cpp can run on the computer (test/sim_main.cpp): a
// serial port that is a pair of queues, a clock that moves when it is read, a flash that is a
// map, an ADC with a pot on GP26, and a PIO, DMA and second core that do nothing at all.
#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>
#define PICO_NO_HARDWARE 1
typedef unsigned int uint;

namespace sim {
inline uint32_t ms = 1000;
inline void (*isr)();
inline bool isr_on;
inline int pot = -1;          // 0..4095, or -1: nothing on the pin
inline bool pull_up, pull_down;
inline std::map<std::string, std::string> files;
inline uint8_t eeprom[4096];
inline bool serial_open = true;
inline std::deque<uint8_t> to_board;
inline std::string from_board;
inline long adc_reads, flash_writes;
inline uint8_t eeprom_copy[4096]; // what the firmware has in memory of the block: it reaches the flash at a commit
inline bool flash_dead;           // nothing written reaches the flash, and nothing says so
inline bool flash_slips;          // what is written to a file lands with its first letter wrong
inline size_t fs_other = 0;       // bytes of the file system taken by something else (to make it nearly full)
inline uint32_t pins = ~0u;   // every GPIO's level: all high, as pulled-up pins with nothing on them read
struct repeating_timer {};
inline bool (*sampler)(repeating_timer *); // main.cpp's thousand-a-second look at the controls
inline void pass(uint32_t n) { // n milliseconds go by
  for (; n; n--, ms++)
    if (sampler) sampler(nullptr);
}
} // namespace sim
typedef sim::repeating_timer repeating_timer_t;
inline bool add_repeating_timer_us(int64_t, bool (*callback)(repeating_timer_t *), void *, repeating_timer_t *) { return sim::sampler = callback, true; }

inline uint32_t millis() {
  sim::pass(1);
  if (sim::isr && sim::isr_on) sim::isr();
  return sim::ms;
}
inline uint32_t micros() { return millis() * 1000u; }
inline void delay(uint32_t n) { sim::pass(n); }
inline void noInterrupts() {}
inline void interrupts() {}
inline void busy_wait_us_32(uint32_t) {}
void loop1();
inline void tight_loop_contents() { loop1(); }

// ---- serial ----
struct SimSerial {
  void begin(int) {}
  operator bool() const { return sim::serial_open; }
  int available() { return (int)sim::to_board.size(); }
  int read() {
    if (sim::to_board.empty()) return -1;
    const int c = sim::to_board.front();
    return sim::to_board.pop_front(), c;
  }
  size_t write(uint8_t c) { return sim::from_board.push_back((char)c), 1; }
  size_t write(int c) { return write((uint8_t)c); }
  size_t write(const char *s, size_t n) { return sim::from_board.append(s, n), n; }
  size_t write(const uint8_t *s, size_t n) { return write((const char *)s, n); }
  size_t print(const char *s) { return write(s, strlen(s)); }
  size_t println(const char *s) { return print(s) + print("\r\n"); }
  size_t printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return write(buf, n);
  }
  void flush() {}
};
inline SimSerial Serial;
inline void tud_task() {}
inline size_t tud_cdc_read(uint8_t *to, size_t n) {
  size_t got = 0;
  while (got < n && !sim::to_board.empty()) to[got++] = sim::to_board.front(), sim::to_board.pop_front();
  return got;
}
struct SimUsb { int mutex; };
inline SimUsb USB;
struct CoreMutex {
  CoreMutex(int *, bool) {}
  explicit operator bool() const { return true; }
};

// ---- flash: a file system and the EEPROM block ----
struct File {
  std::string name;
  bool ok = false, writing = false;
  size_t at = 0;
  explicit operator bool() const { return ok; }
  operator bool() { return ok; }
  int available() { return ok ? (int)(sim::files[name].size() - at) : 0; }
  int read() { return available() > 0 ? (uint8_t)sim::files[name][at++] : -1; }
  size_t read(uint8_t *to, size_t n) {
    if (!ok) return 0;
    const std::string &f = sim::files[name];
    const size_t got = f.size() - at < n ? f.size() - at : n;
    return memcpy(to, f.data() + at, got), at += got, got;
  }
  size_t write(const uint8_t *from, size_t n) {
    if (!ok || !writing) return 0;
    sim::flash_writes++;
    if (sim::flash_dead) return n;
    std::string &f = sim::files[name];
    f.append((const char *)from, n);
    if (sim::flash_slips && n) f[f.size() - n] ^= 1;
    return n;
  }
  size_t print(const char *s) { return write((const uint8_t *)s, strlen(s)); }
  size_t print(char c) { return write((const uint8_t *)&c, 1); }
  void close() { ok = false; }
};
struct String {
  std::string s;
  const char *c_str() const { return s.c_str(); }
};
struct Dir { // the files of the top folder, by name (no slash before it, as the board's LittleFS gives them)
  std::vector<std::string> names;
  size_t at = 0;
  bool next() { return at++ < names.size(); }
  String fileName() { return {names[at - 1]}; }
};
struct FSInfo {
  size_t totalBytes, usedBytes;
};
struct SimFS {
  bool begin() { return true; }
  Dir openDir(const char *) {
    Dir d;
    for (const auto &[name, body] : sim::files) d.names.push_back(name.substr(name[0] == '/'));
    return d;
  }
  bool info(FSInfo &i) { // as the board's: half a megabyte in 4 KB blocks; a file over 256 bytes takes whole blocks, a smaller one none
    i.totalBytes = 128 * 4096, i.usedBytes = 2 * 4096 + sim::fs_other;
    for (const auto &[name, body] : sim::files) i.usedBytes += body.size() > 256 ? (body.size() + 4095) / 4096 * 4096 : 0;
    return true;
  }
  bool exists(const char *name) { return sim::files.count(name); }
  bool remove(const char *name) { return sim::files.erase(name); }
  File open(const char *name, const char *mode) {
    File f;
    f.name = name, f.writing = *mode == 'w';
    if (f.writing) sim::files[name] = "";
    return f.ok = sim::files.count(name), f;
  }
};
inline SimFS LittleFS;
struct SimEeprom { // as the core's: a copy in memory, filled from the flash by begin() and written to it by commit()
  void begin(size_t) { memcpy(sim::eeprom_copy, sim::eeprom, sizeof sim::eeprom); }
  template <typename T> void get(int at, T &t) { memcpy(&t, sim::eeprom_copy + at, sizeof t); }
  template <typename T> void put(int at, const T &t) { memcpy(sim::eeprom_copy + at, &t, sizeof t); }
  bool commit() {
    sim::flash_writes++;
    if (!sim::flash_dead) memcpy(sim::eeprom, sim::eeprom_copy, sizeof sim::eeprom);
    return true; // (the core's says true whatever the flash did)
  }
};
inline SimEeprom EEPROM;
struct SimChip { uint32_t hwrand32() { return 0x1234567; } };
inline SimChip rp2040;

// ---- pins, ADC ----
enum { GPIO_IN, GPIO_OUT, OUTPUT, LOW = 0, HIGH = 1, LED_BUILTIN = 25 };
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void gpio_init(uint) {}
inline void gpio_disable_pulls(uint pin) { if (pin == 26) sim::pull_up = sim::pull_down = false; }
inline void gpio_set_pulls(uint pin, bool up, bool down) { if (pin == 26) sim::pull_up = up, sim::pull_down = down; }
inline void gpio_set_input_enabled(uint, bool) {}
inline void gpio_set_dir(uint, int) {}
inline void gpio_put(uint, int) {}
inline bool gpio_get(uint) { return false; }
inline uint32_t gpio_get_all() { return sim::pins; }
inline void gpio_pull_up(uint) {}
inline void gpio_put_masked(uint32_t, uint32_t) {}
inline void adc_init() {}
inline void adc_gpio_init(uint) {}
inline void adc_select_input(uint) {}
inline int adc_read() { // an open pin follows the pulls; a pot holds it, with a little jitter
  sim::adc_reads++;
  if (sim::pot < 0) return sim::pull_up ? 3900 : sim::pull_down ? 95 : 930;
  const int v = sim::pot + (int)(sim::adc_reads % 7) - 3 + (sim::pull_up ? 60 : sim::pull_down ? -60 : 0);
  return v < 0 ? 0 : v > 4095 ? 4095 : v;
}

// ---- PIO, DMA, interrupts, locks: all of it nothing ----
struct SimPio { uint32_t fdebug, txf[4]; };
typedef SimPio *PIO;
inline SimPio sim_pio;
#define pio0 (&sim_pio)
enum { PIO_FDEBUG_TXSTALL_LSB = 24, PIO_FIFO_JOIN_TX = 1, DMA_SIZE_8 = 0, PIO0_IRQ_0 = 7, pis_interrupt0 = 8, pio_isr = 6, pio_osr = 7, clk_sys = 5 };
struct pio_sm_config {};
struct dma_channel_config {};
struct pio_program {};
inline pio_program mbi_data_program, mbi_scan_program;
inline pio_sm_config mbi_data_program_get_default_config(uint) { return {}; }
inline pio_sm_config mbi_scan_program_get_default_config(uint) { return {}; }
inline uint32_t clock_get_hz(int) { return 150000000; }
inline uint pio_add_program(PIO, const pio_program *) { return 0; }
inline void pio_sm_set_clkdiv(PIO, uint, float) {}
inline void pio_sm_set_wrap(PIO, uint, uint, uint) {}
inline void pio_sm_exec(PIO, uint, uint) {}
inline void pio_sm_exec_wait_blocking(PIO, uint, uint) {}
inline uint pio_encode_jmp(uint) { return 0; }
inline uint pio_encode_pull(bool, bool) { return 0; }
inline uint pio_encode_mov(int, int) { return 0; }
inline void pio_sm_put(PIO, uint, uint32_t) {}
inline void pio_sm_put_blocking(PIO, uint, uint32_t) {}
inline void pio_interrupt_clear(PIO, uint) {}
inline void pio_sm_set_enabled(PIO, uint, bool) {}
inline void pio_sm_clear_fifos(PIO, uint) {}
inline void pio_sm_restart(PIO, uint) {}
inline void pio_gpio_init(PIO, uint) {}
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
inline void dma_channel_transfer_from_buffer_now(int, const void *, size_t) {}
inline void dma_channel_wait_for_finish_blocking(int) {}
inline void irq_set_exclusive_handler(int, void (*handler)()) { sim::isr = handler; }
inline void irq_set_enabled(int, bool on) { sim::isr_on = on; }
struct recursive_mutex_t {};
#define auto_init_recursive_mutex(name) static recursive_mutex_t name
inline void recursive_mutex_enter_blocking(recursive_mutex_t *) {}
inline void recursive_mutex_exit(recursive_mutex_t *) {}
inline bool recursive_mutex_try_enter(recursive_mutex_t *, uint32_t *) { return true; }
