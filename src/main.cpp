// Hubba bring-up: THROWAWAY firmware for finding out how the C-H1.25 160x135 panel
// (50x MBI5353) wants to be driven. Every unknown is a knob on a full-screen menu in the
// serial terminal (menu.h) and the test patterns are in chip coordinates, not pixels.
// The show patterns' numbers are knobs there too, on pages of their own.
// See README.md.
#include <Arduino.h>
#include <initializer_list>
#include <EEPROM.h>
#include <LittleFS.h>
#include <tusb.h>

#include "CoreMutex.h"
#include "USB.h"
#include "automata.h"
#include "controls.h"
#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "mbi5353.h"
#include "menu.h"
#include "meter.h"
#include "osd.h"
#include "panel.pio.h"
#include "pico/time.h"

using namespace menu; // the knobs

// DATA1-5 + LAT are one PIO "out" group and A-E another, so each must stay consecutive.
constexpr uint PIN_DATA1 = 0, PIN_DCLK = 6, PIN_GCLK = 7, PIN_A = 8, PIN_CTRL = 13;
constexpr uint SM_DATA = 0, SM_SCAN = 1;
constexpr uint8_t VSYNC = 3, CONFIRM = 14; // commands: LAT high for this many DCLK edges
static PIO const pio = pio0;

static uint8_t stream[mbi::FRAME_SYMBOLS];
static uint data_offset, scan_offset;
static int dma_ch;
static volatile uint8_t le_req; // pass_isr holds LAT high for this many edges, once
static volatile uint32_t passes;
static const char *problem = "", *note = ""; // shown on the menu page; nothing else may print
static char said[80];                        // a note that is made up on the spot (the presets')
static uint8_t fb[px::BYTES];                // the picture, for every pattern except the chip test
static px::Clock anim;                       // plasma, rainbow, fire and sweep run on this: time scaled by the speed
static volatile bool repaint_wanted;         // a knob that shapes an automaton's picture has changed: paint its cells again

// ---- data path ----
static void data_wait_idle() { // until the data SM has clocked out everything it was given
  const uint32_t stalled = 1u << (PIO_FDEBUG_TXSTALL_LSB + SM_DATA);
  pio->fdebug = stalled;
  while (!(pio->fdebug & stalled)) tight_loop_contents();
}

static void data_send(const uint8_t *buf, size_t n) {
  dma_channel_transfer_from_buffer_now(dma_ch, buf, n);
  dma_channel_wait_for_finish_blocking(dma_ch);
  pio_sm_put_blocking(pio, SM_DATA, 0); // LAT and data back low
  data_wait_idle();
}

static void data_set_mode() {
  pio_sm_set_clkdiv(pio, SM_DATA, clock_get_hz(clk_sys) / (2.0f * (rate_kbps * 1000)));
  pio_sm_set_wrap(pio, SM_DATA, data_offset, data_offset + (ddr ? 3 : 1));
  pio_sm_exec(pio, SM_DATA, pio_encode_jmp(data_offset));
}

// ---- scan ----
static void pass_isr() { // scan SM is parked after the last row with GCLK low
  if (uint8_t n = le_req) {
    busy_wait_us_32(1); // tH2 >= 300 ns
    for (uint8_t i = 0; i < n; i++) pio_sm_put_blocking(pio, SM_DATA, mbi::LAT);
    pio_sm_put_blocking(pio, SM_DATA, 0);
    data_wait_idle();
    busy_wait_us_32(2); // tSU2 >= 1200 ns
    le_req = 0;
  }
  passes = passes + 1;
  pio_interrupt_clear(pio, 0);
}

static void scan_start() {
  pio_sm_set_enabled(pio, SM_SCAN, false);
  pio_sm_clear_fifos(pio, SM_SCAN);
  pio_sm_restart(pio, SM_SCAN);
  pio_sm_set_clkdiv(pio, SM_SCAN, clock_get_hz(clk_sys) / (2.0f * (gclk_khz * 1000)));
  pio_sm_put(pio, SM_SCAN, mbi::ROWS - 1);
  pio_sm_exec_wait_blocking(pio, SM_SCAN, pio_encode_pull(false, true));
  pio_sm_exec_wait_blocking(pio, SM_SCAN, pio_encode_mov(pio_isr, pio_osr));
  pio_sm_put(pio, SM_SCAN, gclks_per_row() - 2);
  pio_sm_exec_wait_blocking(pio, SM_SCAN, pio_encode_pull(false, true));
  pio_sm_exec(pio, SM_SCAN, pio_encode_jmp(scan_offset));
  pio_interrupt_clear(pio, 0);
  pio_sm_set_enabled(pio, SM_SCAN, true);
}

static bool wait_passes(uint32_t n) {
  for (uint32_t p0 = passes, t0 = millis(); passes - p0 < n;)
    if (millis() - t0 > 5000) {
      le_req = 0;
      problem = "The scan is not running: no pass finished within 5 s.";
      return false;
    }
  return true;
}

// LAT high for `edges` DCLK edges at the next pass boundary, with GCLK stopped
static bool command(uint8_t edges) {
  le_req = edges;
  return wait_passes(1);
}

// ---- panel operations ----
static void write_config() {
  static uint8_t buf[mbi::CHAIN_BITS];
  size_t n = mbi::encode_config(buf, reg1(), reg2, reg3);
  if (command(CONFIRM)) data_send(buf, n);
  scan_start(); // GCLKs per row follows reg1
}

static uint32_t receive_us, convert_us, encode_us, load_us; // how long the last frame's stages took

// Video frames are shown by core 1 while core 0 receives the next one, so whoever draws
// into fb and loads the panel holds this lock.
auto_init_recursive_mutex(frame_lock);
static bool stream_is_video; // fb and the stream both hold the last video frame, so the next one may patch them

// scan_rows: for a video frame, the scan rows that changed; everything else re-encodes it all.
static void show_frame(uint32_t scan_rows = ~0u) {
  recursive_mutex_enter_blocking(&frame_lock);
  const uint32_t t0 = micros();
  if (pattern == px::CHIP_TEST) { // chip coordinates: needs no knowledge of where pixels are
    stream_is_video = false;
    mbi::encode_frame(stream, [](int lane, int row, int chip, int ch, int col) -> uint16_t {
      const int at[5] = {lane, row, chip, ch, col};
      for (int i = 0; i < 5; i++)
        if (sel[i] >= 0 && sel[i] != at[i]) return 0;
      return ramp ? (uint32_t)level * (chip * 16 + ch) / 159 : level;
    });
  } else { // the framebuffer, placed by the PANEL order knobs
    static px::Symbols symbols;
    static int white = -1, curve = -1, placed[5] = {-1};
#ifdef HUBBA_LEVEL_HOOK // (the PocketBeagle build, Beagle/desk.h: its desktop is shown at the desktop's own level, not the menu's)
    const int level_now = HUBBA_LEVEL_HOOK(level);
#else
    const int level_now = level;
#endif
    const bool new_table = white != level_now || curve != px::knobs.gamma;
    if (new_table || memcmp(placed, orient, sizeof placed) || !stream_is_video) scan_rows = ~0u; // nothing to patch
    if (new_table) {
      uint16_t lut[256];
      curve = px::knobs.gamma;
      px::gamma_lut(lut, white = level_now);
      px::make_symbols(symbols, lut);
    }
    memcpy(placed, orient, sizeof placed);
    osd::draw(osd::now, fb, millis()); // the on-screen menu, if it is up (never over video: see osd::blind)
    px::encode(stream, fb, {orient[0], orient[1], orient[2], orient[3], orient[4]}, symbols, scan_rows);
  }
  const uint32_t t1 = micros();
  data_send(stream, sizeof stream);
  // the chips need GCLK to move the last latch into memory, so swap one full pass later
  if (wait_passes(2)) command(VSYNC);
  encode_us = t1 - t0, load_us = micros() - t1;
  recursive_mutex_exit(&frame_lock);
}

static bool load_image();

// Draw the selected pattern's picture and show it, now, on this core: for a change of pattern
// or setting. (The animations' own frames are animate()'s, below.)
// if_changed: skip the reload when an automaton has no generation due yet.
static uint32_t frame_ms; // an animation: the time from one frame to the next. Otherwise: how long the last one took
static void refresh(bool if_changed = false) {
  recursive_mutex_enter_blocking(&frame_lock);
  const uint32_t t0 = millis();
  if (pattern != px::USB_VIDEO) stream_is_video = false; // a pattern is about to draw over the picture
  px::draw(pattern, anim.at(t0, speed), fb);
  if (pattern == px::SAVED_IMAGE && !load_image()) {
    memset(fb, 0, sizeof fb);
    problem = "No picture is stored yet: send one with tools/boot_image.sh.";
  }
  if (ca::draw(pattern, t0, fb, speed, [] { return (uint32_t)millis(); }) || !if_changed) {
    show_frame();
    frame_ms = millis() - t0;
  }
  recursive_mutex_exit(&frame_lock);
}

// ---- USB video: core 0 receives a frame while core 1 converts and shows the one before ----
static uint8_t yuv[2][px::YUV_BYTES];
static uint8_t changed_rows[2][px::PANEL_H]; // per frame: which of its rows differ from the frame before
static uint32_t changed_scan[2];       // ...and which scan rows of the stream those are
static volatile int video_ready = -1;  // which yuv[] core 1 should show, or -1 once it has
static volatile bool show_wanted;      // core 0 has drawn an animation's picture into fb for core 1 to show

bool core1_separate_stack = true; // the Arduino core's switch for a full-size stack on core 1
static volatile bool core1_up;
void setup1() { core1_up = true; }
void loop1() {
  if (show_wanted) { // an animation's picture, drawn by core 0, which is already on the next one
    recursive_mutex_enter_blocking(&frame_lock);
    show_frame();
    show_wanted = false;
    recursive_mutex_exit(&frame_lock);
  }
  const int i = video_ready;
  if (i < 0) return;
  recursive_mutex_enter_blocking(&frame_lock);
  const uint32_t t0 = micros();
  const bool patch = stream_is_video; // otherwise something else has drawn since the last video frame
  px::yuv_to_rgb(yuv[i], fb, patch ? changed_rows[i] : nullptr);
  convert_us = micros() - t0;
  show_frame(patch ? changed_scan[i] : ~0u);
  stream_is_video = true;
  recursive_mutex_exit(&frame_lock);
  video_ready = -1;
}

// The next frame of an automaton. Core 1 shows each picture (encode, load and swap: about
// 25 ms) while this core is already working out the one after, so a frame takes the longer
// of the two jobs, not their sum. An automaton's cells are moved on first, which needs
// nothing core 1 is using; drawing them into fb waits for core 1 to be done with it.
static void animate() {
  static bool moved;   // the automaton's cells are ahead of the picture
  static uint32_t handed;
  const uint32_t began = millis();
  // the generations that are due: four at most, and one if they are slow (several late ones
  // make it jerk). Both numbers are knobs: frame gens, frame work ms.
  for (int n = 0; n < ca::knobs.frame_gens && millis() - began <= (uint32_t)ca::knobs.frame_work_ms && ca::advance(pattern, millis(), speed); n++)
    moved = true;
  if (repaint_wanted) moved = true; // no generation, perhaps, but a knob has changed the colours
  if (!moved) return;
  if (show_wanted) return; // core 1 has not taken the last picture yet
  recursive_mutex_enter_blocking(&frame_lock); // (until core 1 has finished showing it)
  stream_is_video = false;
  if (repaint_wanted) repaint_wanted = false, ca::heed(pattern);
  ca::paint(pattern, fb);
  moved = false, show_wanted = true;
  frame_ms = millis() - handed, handed = millis();
  recursive_mutex_exit(&frame_lock);
}

// The picture as it is, once more: the on-screen menu has changed, or gone, and it is drawn
// over the picture as that goes to the panel (show_frame).
static void redraw() {
  if (osd::blind(pattern)) return;
  if (pattern < px::LIFE) return refresh();
  if (rate_kbps >= animate_min_kbps) { // animate() paints the cells again with its next picture
    repaint_wanted = true;
    return;
  }
  recursive_mutex_enter_blocking(&frame_lock);
  if (ca::showing == pattern) ca::paint(pattern, fb);
  show_frame();
  recursive_mutex_exit(&frame_lock);
}

static void ctrl_float() {
  gpio_init(PIN_CTRL);
  gpio_disable_pulls(PIN_CTRL);
  // RP2350-A2 pads leak towards ~2 V while their input buffer is on (erratum E9)
  gpio_set_input_enabled(PIN_CTRL, false);
}

static void set_addr(int n) { // n >= 0: freeze A-E at n; n < 0: hand them back to the scan
  for (uint i = 0; i < 5; i++) {
    if (n < 0) {
      pio_gpio_init(pio, PIN_A + i);
    } else {
      gpio_init(PIN_A + i);
      gpio_set_dir(PIN_A + i, GPIO_OUT);
      gpio_put(PIN_A + i, (n >> i) & 1);
    }
  }
}

// Redo whatever a changed knob needs (menu.h says which).
static void apply(uint8_t fx) {
  if (fx & FX_CTRL) {
    ctrl_float();
    if (ctrl) gpio_set_dir(PIN_CTRL, GPIO_OUT), gpio_put(PIN_CTRL, ctrl == 2);
  }
  if (fx & FX_ADDR) set_addr(addr);
  if (fx & FX_LE) command(le_edges);
  if (fx & FX_DATA) data_set_mode();
  if (fx & FX_SCAN) scan_start();
  if (fx & FX_CONFIG) write_config();
  if (fx & (FX_CONFIG | FX_FRAME | FX_SCAN)) refresh(); // after a scan restart its VSYNC resyncs the chips' row counter
  if (fx & FX_PAINT) repaint_wanted = true;             // animate() does it, with the next picture
}

// ---- bench continuity tester: probe A = wire on GP26, probe B = wire on GP27 (wiring.html step 1) ----
static void run_meter() {
  static const char *const WORD[] = {"CONNECTED", "not connected",
                                     "FAULT: probes agree but sit at a rail, the panel is not floating"};
  adc_init();
  adc_gpio_init(26), adc_gpio_init(27); // not analogRead(): it would switch the pulls off again
  gpio_set_pulls(26, true, false);      // probe A pulled up
  gpio_set_pulls(27, false, true);      // probe B pulled down
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.println("meter: probes apart -> about +3100 mV, not connected. Probes touching -> CONNECTED. Any letter stops.");
  auto stop_key = [] { // anything except the line ending of the Enter that started us
    while (Serial.available())
      if (const int c = Serial.read(); c != '\r' && c != '\n') return true;
    return false;
  };
  while (!stop_key()) {
    long a = 0, b = 0;
    for (int i = 0; i < 128; i++) { // interleaved, so mains hum on the probe wires cancels in A - B
      adc_select_input(0);
      a += adc_read();
      adc_select_input(1);
      b += adc_read();
    }
    a = a * 3300 / (128 * 4095), b = b * 3300 / (128 * 4095);
    const meter::Verdict v = meter::judge(a, b);
    digitalWrite(LED_BUILTIN, v == meter::CONNECTED);
    Serial.printf("%5ld mV  (A %4ld, B %4ld)  %s\n", a - b, a, b, WORD[v]);
    delay(250);
  }
  while (Serial.available()) Serial.read();
  digitalWrite(LED_BUILTIN, LOW);
  gpio_disable_pulls(26), gpio_disable_pulls(27);
}

constexpr char IMAGE_FILE[] = "/picture.yuv"; // the stored picture (see load_image)
constexpr char KNOBS_FILE[] = "/knobs";       // the knob pages' values, a line each (see save_knobs)

// ---- slide pots (README, "Slide pots") ----
// For now one pot, its wiper straight on GP26 (where Kevin wired it; the continuity meter's
// probe A is the same pin, so the meter wants the pot off). What it sets is the menu's
// "pot sets" item: this pattern's own knob unless told otherwise, and any knob at all if
// told (menu.h has all of that; here are only the pins).
// With POT_SWITCH there are eight, through a CD4051 whose common is on that pin and whose
// address lines A, B, C are on GP20, GP21, GP22: channel n is menu::pots[n].
// None of this needs a pot to be there: an open pin is told from a pot by pulling it up and
// then down with the chip's own resistors. An open pin follows them from rail to rail (the
// meter's log: 3150 mV and 75 mV); a pot holds it.
constexpr bool POT_SWITCH = false;
constexpr uint PIN_POTS = 26, PIN_POT_A = 20;
constexpr char POT_PIN_NAME[] = "GP26";
static uint8_t pot_there; // bit n: channel n has a pot
static int pot_swing;     // the last pulled-up minus pulled-down reading, for the readout

// Until this build the one pot's job was a number in this file, and the knobs were not kept
// at all. Read once, if there is no knobs file yet.
constexpr char POT_FILE[] = "/pot";

static int pot_read() {
  busy_wait_us_32(100); // the address or the pull has just changed
  int sum = 0;
  for (int i = 0; i < 8; i++) sum += adc_read();
  return sum / 8;
}

// Every pot's reading into menu::pot_move. Comes back with what they changed.
static menu::PotOut pots_scan(uint32_t ms) {
  static bool begun;
  static int checking; // the channel whose pot is looked for this time round (the one pot: every sixteenth round)
  menu::PotOut all;
  if (!begun) {
    adc_init();
    adc_gpio_init(PIN_POTS); // not analogRead(): as in run_meter, the pulls are ours to set
    if (POT_SWITCH)
      for (uint pin = PIN_POT_A; pin < PIN_POT_A + 3; pin++) gpio_init(pin), gpio_set_dir(pin, GPIO_OUT);
    begun = true;
  }
  adc_select_input(PIN_POTS - 26);
  for (int n = 0; n < (POT_SWITCH ? menu::N_POTS : 1); n++) {
    if (POT_SWITCH) gpio_put_masked(7u << PIN_POT_A, (uint32_t)n << PIN_POT_A);
    if (n == checking) {
      gpio_set_pulls(PIN_POTS, true, false);
      const int up = pot_read();
      gpio_set_pulls(PIN_POTS, false, true);
      const int down = pot_read();
      gpio_disable_pulls(PIN_POTS);
      pot_swing = up - down;
      pot_there = (pot_there & ~(1 << n)) | (pot_swing < potk.open_swing) << n;
    }
    // "pot override" stands in for the first pot, there or not
    const bool stand_in = n == 0 && potk.stand_in >= 0;
    const int reading = stand_in ? potk.stand_in * menu::POT_TOP / 100 : pot_there >> n & 1 ? pot_read() : -1;
    const menu::PotOut o = menu::pot_move(pots[n], reading, ms, stand_in);
    all.fx |= o.fx, all.changed |= o.changed, all.next |= o.next;
  }
  checking = (checking + 1) % (POT_SWITCH ? menu::N_POTS : 16);
  return all;
}

static void pots_task() { // about 30 times a second
  static uint32_t last;
  if (millis() - last < 30) return;
  last = millis();
  const menu::PotOut o = pots_scan(last);
  if (o.next) {
    pattern = px::next_show(pattern, LittleFS.exists(IMAGE_FILE));
    refresh(false);
  }
  if (o.fx & FX_PAINT) repaint_wanted = true;
  // brightness or gamma on a still picture: show it anew (an animation's next frame has it anyway)
  if (o.fx & FX_FRAME && !(px::animated(pattern) && rate_kbps >= animate_min_kbps)) refresh(false);
}

// ---- menu page ----
static menu::State ui;
static uint32_t reached; // generations a second actually worked out, in tenths, over the last second

// if_new: write the page only if it would differ from the one on the screen (the rate and
// generation counts alone: once a second at most).
static void preset_show();
static void draw(bool if_new = false) {
  static char page[4096];
  static uint32_t shown, shown_run, shown_ms;
  char s1[120], s2[120], pot_a[120], pot_b[120];
  menu::Page where;
  menu::settle(ui, where);
  preset_show();
  const int dclk_khz = ddr ? rate_kbps / 2 : rate_kbps;
  const char *warn = *problem                                               ? problem
                     : gclk_khz * 10 < dclk_khz * 4                         ? "GCLK is below 40% of DCLK (datasheet minimum)."
                     : px::animated(pattern) && rate_kbps < animate_min_kbps ? "Data rate is too low to animate: raise it, or lower \"animate from\"."
                                                                             : "";
  menu::pot_text(pots[0], POT_PIN_NAME, pot_swing, pot_a, sizeof pot_a, pot_b, sizeof pot_b);
  if (POT_SWITCH) { // eight of them: where each stands, as a percentage ("--" is no pot)
    int n = snprintf(pot_b, sizeof pot_b, "pots 0 to 7, %%:");
    for (const menu::Pot &p : pots)
      n += p.reading < 0 ? snprintf(pot_b + n, sizeof pot_b - n, " --") : snprintf(pot_b + n, sizeof pot_b - n, " %d", p.reading * 100 / menu::POT_TOP);
  }
  const char *idle = pot_b; // the green line, when there is no note to show
  if (where.which == menu::PAGE_PANEL) {
    const uint32_t pass_hz = gclk_khz * 1000u / (mbi::ROWS * (gclks_per_row() + 39)); // 39 = dead time in GCLK periods
    snprintf(s1, sizeof s1, "reg1 0x%04X   reg2 0x%04X   reg3 0x%04X   %lu GCLK/row   refresh ~%lu Hz", reg1(), reg2,
             reg3, gclks_per_row(), pass_hz); // no %f: this printf drops floats
    snprintf(s2, sizeof s2, "DCLK %d kHz | frame load %d ms | last frame %u ms in all | CPU %u MHz", dclk_khz,
             (int)(mbi::FRAME_SYMBOLS / rate_kbps), (unsigned)frame_ms, (unsigned)(clock_get_hz(clk_sys) / 1000000));
    idle = pot_a;
  } else { // the knob pages: how fast it is really going, and the pot
    const unsigned most = ca::lifetime(pattern), ran = reached, frame = frame_ms, gen = ca::age;
    if (pattern >= px::LIFE && most)
      snprintf(s1, sizeof s1, "asked %d.%d gen/s, running %u.%u | frame %u ms | gen %u of %u", speed / 10, speed % 10, ran / 10, ran % 10, frame, gen, most);
    else if (pattern >= px::LIFE)
      snprintf(s1, sizeof s1, "asked %d.%d gen/s, running %u.%u | frame %u ms | gen %u, no restart", speed / 10, speed % 10, ran / 10, ran % 10, frame, gen);
    else if (px::animated(pattern))
      snprintf(s1, sizeof s1, "speed %d.%d: its clock runs at %d.%02d x real time | frame %u ms", speed / 10, speed % 10, speed / 600, speed % 600 / 6, frame);
    else snprintf(s1, sizeof s1, "a still picture: the speed does nothing | the last frame took %u ms", frame);
    snprintf(s2, sizeof s2, "%s", pot_a);
  }
  const char *green = *note ? note : idle;
  // A hash of all that the page shows. The line with the frame times and generation counts
  // apart, since that one never stands still: it alone is not worth a page more than once a second.
  const bool panel = where.which == menu::PAGE_PANEL;
  auto mix = [](uint32_t h, const char *text) {
    while (*text) h = (h ^ (uint8_t)*text++) * 16777619u;
    return h;
  };
  uint32_t h = mix(mix(mix(mix(2166136261u, panel ? s1 : s2), warn), green), ui.edit);
  for (const uint32_t part : {(uint32_t)ui.page, (uint32_t)ui.cur, (uint32_t)ui.proposing, (uint32_t)ui.proposal, (uint32_t)pattern})
    h = (h ^ part) * 16777619u;
  for (int k = 0; k < where.n; k++) h = (h ^ (uint32_t)menu::get(menu::ITEMS[where.list[k]])) * 16777619u;
  const uint32_t run = mix(2166136261u, panel ? s2 : s1);
  if (if_new && h == shown && (run == shown_run || millis() - shown_ms < 1000)) return;
  shown = h, shown_run = run, shown_ms = millis();
  Serial.write(page, menu::render(ui, s1, s2, warn, green, page, sizeof page));
}

// None of a video frame's bytes may reach the menu: a slipped frame would press keys, CTRL included.
// Bytes are taken from the USB stack in bulk, the way the core's Serial.read() takes one.
static size_t usb_read(uint8_t *to, size_t n) {
  CoreMutex m(&USB.mutex, false);
  if (!m) return 0;
  tud_task();
  return tud_cdc_read(to, n);
}

static int filling; // the yuv[] buffer core 1 is not using; the other holds the last complete frame
static int pattern_before_video; // what the panel was showing before video took over, for saving

// ---- the controls of the on-screen menu (osd.h): an encoder or two, and two buttons ----
// Every one is a switch from its pin to ground, and the pins' own pull-ups are on: no
// resistors, and what is not wired does nothing.
//   encoder 1   A on GP14, B on GP15, its common pin to ground; its push between GP16 and ground
//               turn: the pattern, or the menu's list, or the item held. Push: open, take hold, let go.
//               Push and hold: the menu closes
//   back        GP17 to ground: lets go of the item, or closes the menu
//   next        GP18 to ground: the next show pattern
//   encoder 2   A on GP19, B on GP20, push on GP21 (optional): changes the selected item without
//               its being held; its push puts the item back to its default
// An encoder that goes the wrong way: swap its A and B. One that takes two clicks to move one
// step, or moves two: the "encoder steps" item. `controls` from the computer (tools/knob.py
// controls) says what every pin reads and how much each control has done.
constexpr uint PIN_ENC_A = 14, PIN_ENC_B = 15, PIN_ENC_PUSH = 16, PIN_BACK = 17, PIN_NEXT = 18;
constexpr uint PIN_ENC2_A = 19, PIN_ENC2_B = 20, PIN_ENC2_PUSH = 21;
constexpr bool ENC2 = !POT_SWITCH; // (the eight-pot switch's address lines are GP20 to GP22)
enum { PUSH, BACK, NEXT, PUSH2, N_BUTTONS };
constexpr uint8_t BUTTON_PIN[N_BUTTONS] = {PIN_ENC_PUSH, PIN_BACK, PIN_NEXT, PIN_ENC2_PUSH};

// What the controls have done and nobody has acted on yet. The pins are read a thousand
// times a second by a timer (the main loop can be away for a frame's work: far too long for
// an encoder); the keys that stand in for the controls add to the same counts.
struct Touched {
  volatile int turn[2], boosted[2], press[N_BUTTONS], hold[N_BUTTONS];
};
static Touched touched;
static uint32_t control_clicks, control_presses; // all there have ever been, for `controls`
static bool controls_sample(repeating_timer_t *) {
  static ctl::Encoder encoder[2];
  static ctl::Button button[N_BUTTONS];
  static uint32_t tick, clicked[2];
  const uint32_t pins = gpio_get_all();
  tick++;
  for (int n = 0; n < (ENC2 ? 2 : 1); n++)
    if (const int click = encoder[n].sample(pins >> (n ? PIN_ENC2_A : PIN_ENC_A) & 1, pins >> (n ? PIN_ENC2_B : PIN_ENC_B) & 1, menu::screenk.enc_steps)) {
      touched.turn[n] = touched.turn[n] + click;
      touched.boosted[n] = touched.boosted[n] + click * ctl::boost(tick - clicked[n]);
      clicked[n] = tick, control_clicks++;
    }
  for (int n = 0; n < (ENC2 ? N_BUTTONS : PUSH2); n++)
    switch (button[n].sample(!(pins >> BUTTON_PIN[n] & 1))) {
      case ctl::Button::PRESS: touched.press[n] = touched.press[n] + 1, control_presses++; break;
      case ctl::Button::HOLD: touched.hold[n] = touched.hold[n] + 1, control_presses++; break;
      default: break;
    }
  return true;
}
static void controls_begin() {
  static repeating_timer_t timer;
  for (const uint pin : {PIN_ENC_A, PIN_ENC_B, PIN_ENC_PUSH, PIN_BACK, PIN_NEXT, PIN_ENC2_A, PIN_ENC2_B, PIN_ENC2_PUSH})
    if (ENC2 || pin < PIN_ENC2_A) gpio_init(pin), gpio_set_dir(pin, GPIO_IN), gpio_pull_up(pin);
  add_repeating_timer_us(-1000, controls_sample, nullptr, &timer);
}

// A frame from tools/send_video.py: 0x01 "HUR", a 16-bit row count, then for each row its
// 16-bit number and its bytes (px::row_offset, px::row_bytes). Rows that are not sent keep
// what they held in the frame before. Answered with 0x06 once the frame is complete and
// handed to core 1.
static void video_frame() {
  const uint32_t start = micros();
  auto read = [](uint8_t *to, size_t n) { // false if the line goes quiet for 200 ms
    for (uint32_t t0 = millis(); n;) {
      const size_t got = usb_read(to, n);
      if (got) to += got, n -= got, t0 = millis();
      else if (millis() - t0 > 200) return false;
    }
    return true;
  };
  auto read16 = [&](int &value) {
    uint8_t b[2];
    if (!read(b, 2)) return false;
    value = b[0] | b[1] << 8;
    return true;
  };
  uint8_t tag[3];
  int rows = 0, row = 0;
  bool ok = read(tag, 3) && !memcmp(tag, "HUR", 3) && read16(rows) && rows <= px::VIDEO_ROWS;
  if (ok) memcpy(yuv[filling], yuv[filling ^ 1], px::YUV_BYTES); // start from the last complete frame; core 1 only reads it
  memset(changed_rows[filling], 0, sizeof changed_rows[filling]), changed_scan[filling] = 0;
  const px::Orient placed{orient[0], orient[1], orient[2], orient[3], orient[4]};
  while (ok && rows--) {
    ok = read16(row) && row < px::VIDEO_ROWS && read(yuv[filling] + px::row_offset(row), px::row_bytes(row));
    if (ok) px::mark_row(row, placed, changed_rows[filling], changed_scan[filling]);
  }
  if (ok) {
    receive_us = micros() - start;
    while (video_ready >= 0) tight_loop_contents(); // core 1 is still on the frame before: wait, never overwrite
    if (pattern != px::USB_VIDEO) pattern_before_video = pattern;
    pattern = px::USB_VIDEO;
    video_ready = filling, filling ^= 1; // hand it over, and answer so the next one can start arriving
    Serial.write(0x06);
    return;
  }
  for (uint32_t t0 = millis(); millis() - t0 < 100;) // slipped or cut short: swallow until the line is quiet
    if (Serial.read() >= 0) t0 = millis();
  problem = "USB video: a frame was cut short and dropped.";
}

// ---- settings kept in flash (the Arduino core's EEPROM emulation: it survives a firmware upload) ----
struct Saved {
  uint32_t signature; // of the list of saved items: an older layout is ignored
  int values[menu::MAX_PERSIST];
};
static void load_settings() {
  Saved s;
  EEPROM.begin(sizeof s);
  EEPROM.get(0, s);
  for (int layout = menu::LAYOUT; layout >= 0; layout--) // this build's list of items, or an older build's
    if (s.signature == menu::persist_signature(layout)) {
      menu::persist_set(s.values, layout);
      break;
    }
  if (pattern == px::USB_VIDEO) pattern = px::CHIP_TEST; // never start up waiting, black, for video
}
// The knob pages' values: a text file, a line for each knob that is not at its default (menu.h,
// knob_lines). A file, not part of the block above, so that knobs can be added and taken
// away from build to build without the saved ones going stale.
static void load_knobs() {
  File f = LittleFS.open(KNOBS_FILE, "r");
  if (!f) { // none yet: the build before this one kept only the one pot's job, as a number
    uint8_t n;
    File old = LittleFS.open(POT_FILE, "r");
    if (old && old.read(&n, 1) == 1 && n < menu::N_OLD_JOBS) pots[0].job = menu::job_named(menu::OLD_JOBS[n]);
    old.close();
    return;
  }
  char line[80];
  for (size_t n = 0; f.available();) {
    const int c = f.read();
    if (c != '\n') {
      if (n < sizeof line - 1) line[n++] = c;
      continue;
    }
    line[n] = 0, n = 0;
    menu::knob_line(line); // (one it does not know: a knob of another build. Skipped)
  }
  f.close();
}
static bool save_knobs() {
  File f = LittleFS.open(KNOBS_FILE, "w");
  bool ok = f;
  if (ok) menu::knob_lines([&](const char *line) { ok = ok && f.print(line) && f.print('\n'); });
  f.close();
  return ok;
}
// Does a file hold exactly these lines? For reading a save back: a write that the flash did
// not take says nothing by itself. lines(f) calls f(const char *) for each line there should be.
template <typename L> static bool file_is(const char *name, L lines) {
  File f = LittleFS.open(name, "r");
  bool same = f;
  if (same)
    lines([&](const char *line) {
      for (const char *c = line; *c; c++) same = same && f.read() == (uint8_t)*c;
      same = same && f.read() == '\n';
    });
  same = same && f.read() < 0; // and nothing after them
  f.close();
  return same;
}
static int knobs_changed() { // how many of the knob pages' values are off their defaults (the lines of the knobs file)
  int n = 0;
  menu::knob_lines([&](const char *) { n++; });
  return n;
}

// knobs: the knob pages' values as well (not for the save that follows a brightness key: it is one more blink)
// Returns true if what was written reads back the same; if not, `problem` says what did not.
static bool save_settings(bool forget = false, bool knobs = true) { // the panel blinks: flash writes stop interrupts for a moment
  Saved s{}, back;
  const int showing = pattern;
  if (showing == px::USB_VIDEO) pattern = pattern_before_video; // video is not something to start up in
  if (!forget) s.signature = menu::persist_signature(), menu::persist_get(s.values);
  pattern = showing;
  EEPROM.put(0, s);
  bool ok = EEPROM.commit();
  EEPROM.begin(sizeof back); // (begin again: it fills its copy from the flash, so this is what a restart would find)
  EEPROM.get(0, back);
  const char *wrong = ok && !memcmp(&back, &s, sizeof s) ? nullptr : "The settings did not read back off the flash as they were written.";
  if (forget) LittleFS.remove(KNOBS_FILE), LittleFS.remove(POT_FILE);
  else if (knobs) {
    const char *const file = !save_knobs()                                                           ? "The knobs could not be written to the board's file system."
                             : !file_is(KNOBS_FILE, [](auto line) { menu::knob_lines(line); }) ? "The knobs were written, but do not read back the same."
                                                                                                    : nullptr;
    if (!wrong) wrong = file; // (the first thing that went wrong is the one to say)
  }
  if (wrong) problem = wrong;
  return !wrong;
}
// A line about a save that went well, naming what people most want to know was kept.
static void say_saved() {
  char pace[24];
  menu::text(menu::item("speed"), speed, pace, sizeof pace);
  const int n = knobs_changed();
  snprintf(said, sizeof said, "Saved and checked: speed %s, level %d, %d knob%s changed.", pace, level, n, n == 1 ? "" : "s");
}

// ---- presets: pictures, a text file each (menu.h, "presets"), as many as there is room for ----
// The numbers run from 1 to one past the highest that holds anything (menu::preset_top): the
// last is always free, and a save there adds another after it. The first nine may have gaps
// (the builds before 2026-11-29 had nine fixed ones).
// How many fit: with the board's file system as it is built (0.5 MB, 4 KB blocks) a preset of
// more than 256 bytes, about eight knobs off their defaults, takes a block; a smaller one is
// kept in the directory itself. In a file system set up the same way on the computer, the
// stored picture beside them and PRESET_SPARE kept back, 110 of the large kind went in, or
// 243 of 250 bytes.
constexpr size_t PRESET_SPARE = 16 * 1024; // no new preset with less than this free: "save settings" is never to find the board full
static void preset_file(int slot, char *name, size_t cap) { snprintf(name, cap, "/preset%d", slot); }
// The pattern a slot keeps, or -1: it is empty. pace, if given: its speed, as the menu writes it.
static int preset_holds(int slot, char *pace = nullptr, size_t cap = 0) {
  char name[24], line[80];
  preset_file(slot, name, sizeof name);
  File f = LittleFS.open(name, "r");
  if (!f) return -1;
  int v = -1;
  for (int row = 0; row < 2; row++) { // "pattern=...", then "speed=..."
    size_t n = 0;
    for (int c; n < sizeof line - 1 && (c = f.read()) >= 0 && c != '\n';) line[n++] = c;
    line[n] = 0;
    if (!row && !(!strncmp(line, "pattern=", 8) && menu::parse(menu::item("pattern"), line + 8, v))) v = -1;
    if (row && pace) snprintf(pace, cap, "%s", !strncmp(line, "speed=", 6) ? line + 6 : "?");
  }
  f.close();
  return v;
}
static int preset_highest() { // the highest number that holds anything, or 0
  long top = 0;
  Dir dir = LittleFS.openDir("/");
  while (dir.next()) {
    const String name = dir.fileName();
    const char *c = name.c_str();
    c += *c == '/';
    if (strncmp(c, "preset", 6) || !isdigit((unsigned char)c[6])) continue;
    char *end;
    const long n = strtol(c + 6, &end, 10);
    if (!*end && n > top && n < 100000) top = n;
  }
  return (int)top;
}
// The words of the "preset" item, for the slot now picked: looked up when the pick has moved.
static void preset_show() {
  if (menu::preset_named != menu::preset_slot) menu::preset_label(menu::preset_slot, preset_holds(menu::preset_slot));
}
static size_t fs_free() {
  FSInfo info;
  return LittleFS.info(info) && info.totalBytes > info.usedBytes ? info.totalBytes - info.usedBytes : 0;
}
enum PresetSaved { PRESET_KEPT, PRESET_NO_SUCH, PRESET_NO_ROOM, PRESET_NOT_WRITTEN, PRESET_NOT_THE_SAME };
static const char *preset_trouble(PresetSaved why) {
  return why == PRESET_NO_ROOM       ? "No room for another preset: the board's file system is nearly full."
         : why == PRESET_NOT_WRITTEN ? "The preset could not be written to the board's file system."
         : why == PRESET_NOT_THE_SAME ? "The preset was written, but does not read back the same."
         : why == PRESET_NO_SUCH     ? "No such preset: they go from 1 to the free one at the end." // (the menu cannot pick one)
                                     : "";
}
static PresetSaved preset_save(int slot) { // the panel blinks, as for any save
  char name[24];
  if (slot < 1 || slot > menu::preset_top) return PRESET_NO_SUCH;
  preset_file(slot, name, sizeof name);
  if (!LittleFS.exists(name) && fs_free() < PRESET_SPARE) return PRESET_NO_ROOM; // (one that is there already may always be written over)
  const int showing = pattern;
  if (showing == px::USB_VIDEO) pattern = pattern_before_video; // video is not a picture to come back to
  File f = LittleFS.open(name, "w");
  bool ok = f;
  if (ok) menu::preset_lines([&](const char *line) { ok = ok && f.print(line) && f.print('\n'); });
  f.close();
  const bool same = ok && file_is(name, [](auto line) { menu::preset_lines(line); });
  if (!same) LittleFS.remove(name);                                  // what is there is no preset: better an empty slot than that
  if (same && slot == menu::preset_top) menu::preset_top = slot + 1; // the free one has been taken: there is another after it
  menu::preset_named = 0;                                            // (its words are looked up afresh)
  pattern = showing;
  return same ? PRESET_KEPT : ok ? PRESET_NOT_THE_SAME : PRESET_NOT_WRITTEN;
}
static int preset_load(int slot) { // the effects to apply, or -1: nothing is kept there
  char name[24], line[80];
  preset_file(slot, name, sizeof name);
  File f = slot >= 1 ? LittleFS.open(name, "r") : File();
  if (!f) return -1;
  int fx = menu::preset_begin();
  for (size_t n = 0;;) {
    const int c = f.read(); // (-1 at the end)
    if (c >= 0 && c != '\n') {
      if (n < sizeof line - 1) line[n++] = c;
      continue;
    }
    line[n] = 0, n = 0;
    if (const int got = menu::preset_line(line); got > 0) fx |= got; // (a line it does not know: a knob of another build. Skipped)
    if (c < 0) break;
  }
  f.close();
  ca::afresh = true; // some knobs only tell at a fresh start
  return fx;
}
// What to say of a preset just saved or loaded: the pattern and the speed it holds, by name.
static void say_preset(int slot, bool saved) {
  char pace[24] = "?";
  const int holds = preset_holds(slot, pace, sizeof pace), n = menu::preset_knobs();
  if (saved) snprintf(said, sizeof said, "Preset %d saved, checked: %s, speed %s, %d knob%s changed.", slot, holds < 0 ? "?" : PATTERNS[holds], pace, n, n == 1 ? "" : "s");
  else snprintf(said, sizeof said, "Preset %d loaded: %s, speed %s. Brightness and the pots stay.", slot, holds < 0 ? "?" : PATTERNS[holds], pace);
}
// "preset ..." from the computer: save n (or "save new": the free one at the end), load n,
// list; and for a preset that is a file on the computer, begin (the picture's knobs to their
// defaults), name=value for each of its lines, end. What was done is said in a line of text
// before the answer.
static int preset_command(char *arg) {
  if (!strcmp(arg, "begin")) return menu::preset_begin();
  if (!strcmp(arg, "end")) return ca::afresh = true, 0;
  if (!strcmp(arg, "list")) {
    for (int slot = 1; slot < menu::preset_top; slot++) {
      char pace[24];
      const int holds = preset_holds(slot, pace, sizeof pace);
      if (holds < 0) Serial.printf("%d: empty\n", slot);
      else Serial.printf("%d: %s, speed %s\n", slot, PATTERNS[holds], pace);
    }
    Serial.printf("%d: free (there is always one more: a save here adds the next)\n", menu::preset_top);
    return 0;
  }
  if (!strncmp(arg, "save ", 5)) {
    const int slot = !strcmp(arg + 5, "new") ? menu::preset_top : atoi(arg + 5);
    const PresetSaved kept = preset_save(slot);
    if (kept == PRESET_KEPT) say_preset(slot, true), Serial.println(said);
    else if (kept == PRESET_NO_SUCH) Serial.printf("There is no preset %d: they go from 1 to %d, the free one at the end.\n", slot, menu::preset_top);
    else Serial.println(preset_trouble(kept));
    return kept == PRESET_KEPT ? 0 : -1;
  }
  if (!strncmp(arg, "load ", 5)) {
    const int slot = atoi(arg + 5), fx = preset_load(slot);
    if (fx < 0) Serial.printf("Preset %d is empty.\n", slot);
    else say_preset(slot, false), Serial.println(said);
    return fx;
  }
  return strchr(arg, '=') ? menu::preset_line(arg) : -1;
}

// ---- the stored picture: one video frame in the flash filesystem, for the "saved image" pattern ----
static bool load_image() { // into the last-complete-frame buffer (so the report's checksum covers it) and onto fb
  File f = LittleFS.open(IMAGE_FILE, "r");
  const bool ok = f && f.read(yuv[filling ^ 1], px::YUV_BYTES) == px::YUV_BYTES;
  f.close();
  if (ok) px::yuv_to_rgb(yuv[filling ^ 1], fb);
  return ok;
}
static bool store_image() { // the last complete video frame
  File f = LittleFS.open(IMAGE_FILE, "w");
  const bool ok = f && f.write(yuv[filling ^ 1], px::YUV_BYTES) == px::YUV_BYTES;
  f.close();
  return ok;
}

// ---- the start-up cycle: each start shows the next pattern, so the reset button steps through them ----
// The count is a file, not a setting: a filesystem write that a reset cuts short leaves the
// old count, where a settings write cut short would lose every setting.
constexpr char STARTS_FILE[] = "/starts";
static void next_show_pattern() {
  uint8_t n = 0;
  File f = LittleFS.open(STARTS_FILE, "r");
  if (f) f.read(&n, 1);
  f.close();
  const bool picture = LittleFS.exists(IMAGE_FILE);
  pattern = px::show(n, picture);
  n = (n + 1) % px::show_stops(picture);
  f = LittleFS.open(STARTS_FILE, "w");
  if (f) f.write(&n, 1);
  f.close();
}

// ---- parked: the panel's pins let go, and the board as a tester ----
// For when the panel is dark and there is no meter (2026-11-29). "park" from the computer
// stops the signals and makes all fourteen panel pins inputs, so nothing is pushed into a
// panel that may have no supply, and then answers two keys until the board is reset:
//   t  each panel pin in turn is driven high and then low, and read back. A pin that will
//      not read high is being held down: by a panel with no supply (its input diodes feed
//      the dead rail), by a short, or because the pin is dead.
//   v  the voltage on GP27, 0 to 3300 mV. Never more than 3.3 V on that pin: to read the
//      panel's supply, two equal resistors in series from its + to ground, GP27 on their
//      join, and double what this prints.
static void park() {
  pio_sm_set_enabled(pio, SM_DATA, false), pio_sm_set_enabled(pio, SM_SCAN, false);
  irq_set_enabled(PIO0_IRQ_0, false);
  for (uint pin = PIN_DATA1; pin <= PIN_CTRL; pin++) gpio_init(pin), gpio_disable_pulls(pin);
  adc_init();
  adc_gpio_init(27), gpio_disable_pulls(27);
  for (;;) {
    digitalWrite(LED_BUILTIN, millis() / 100 & 1); // a fast blink: parked
    const int c = Serial.read();
    if (c == 'v') {
      long sum = 0;
      adc_select_input(1);
      for (int i = 0; i < 256; i++) sum += adc_read();
      Serial.printf("GP27 %ld mV\n", sum / 256 * 3300 / 4095); // (not sum * 3300: that overflows 32 bits above 2 V)
    } else if (c == 't') {
      for (uint pin = PIN_DATA1; pin <= PIN_CTRL; pin++) {
        gpio_set_dir(pin, GPIO_OUT);
        gpio_put(pin, 1), delay(3);
        const bool high = gpio_get(pin);
        gpio_put(pin, 0), delay(3);
        const bool low = gpio_get(pin);
        gpio_set_dir(pin, GPIO_IN);
        Serial.printf("GP%u driven high reads %d, driven low reads %d%s\n", pin, high, low, high && !low ? "" : "  <-- WRONG");
      }
      Serial.println("done");
    }
  }
}

// From the computer (tools/knob.py, tools/send_video.py): 0x03, a line, a newline. The line is
//   name=value         any item of the menu, by its name there, the value as the menu shows it
//                      ("speed=0.5", "heat=40", "look=square mazes", "white=wanders")
//   name@pattern=value one of the spirals' knobs, for another kind than the one showing
//   pot=job            what the pot sets: a knob's name, "pattern's own", "nothing", "brightness",
//                      "speed" or "speed + next" (or a number 0 to 9, as it was before the
//                      knobs had names). pot3=job: channel 3 of the eight
//   list               every item with its value, range and default, as text
//   afresh             start the pattern showing again
//   defaults           every knob of the knob pages back to its default
//   controls           what the encoder's and buttons' pins read
//   dump               the picture as a preset's lines: the pattern, the speed, the knobs not at default
//   preset save 3, preset save new, preset load 3, preset list
//   preset begin, preset name=value ..., preset end: a preset sent from a file (tools/knob.py --import)
//   save, boot image (keep the frame just sent and show it at every start), park
// Answered with 0x06, or 0x15 if it made no sense or failed.
static void host_command() {
  char line[80];
  size_t n = 0;
  for (uint32_t t0 = millis(); n < sizeof line - 1 && millis() - t0 < 200;) {
    const int c = Serial.read();
    if (c == '\n') break;
    if (c >= 0) line[n++] = c;
  }
  line[n] = 0;
  int fx = -1;
#ifdef HUBBA_HOST_HOOK // (the PocketBeagle build, Beagle/desk.h: lines that are for the board)
  if (HUBBA_HOST_HOOK(line)) fx = 0;
  else
#endif
  if (!strncmp(line, "preset ", 7)) fx = preset_command(line + 7);
  else if (char *eq = strchr(line, '=')) {
    *eq = 0;
    const char *const value = eq + 1;
    if (!strncmp(line, "pot", 3) && (!line[3] || (isdigit((unsigned char)line[3]) && !line[4]))) { // what a pot sets
      const int channel = line[3] ? line[3] - '0' : 0, old = isdigit((unsigned char)*value) ? atoi(value) : -1;
      const int job = menu::job_named(old >= 0 && old < (int)(menu::N_OLD_JOBS) ? menu::OLD_JOBS[old] : value);
      if (job >= 0 && channel < menu::N_POTS) pots[channel].job = job, fx = 0;
    } else {
      fx = menu::set_by_text(line, value);
    }
  }
  else if (!strcmp(line, "list")) {
    menu::list_lines([](const char *text) { Serial.println(text); });
    fx = 0;
  }
  else if (!strcmp(line, "dump")) {
    menu::preset_lines([](const char *text) { Serial.println(text); });
    fx = 0;
  }
  else if (!strcmp(line, "defaults")) fx = menu::knobs_to_default();
  else if (!strcmp(line, "controls")) { // for wiring them up: what each pin reads now, and whether anything has ever been seen
    static const char *const NAME[] = {"encoder A", "encoder B", "encoder push", "back", "next", "encoder 2 A", "encoder 2 B", "encoder 2 push"};
    const uint32_t pins = gpio_get_all();
    for (uint pin = PIN_ENC_A; pin <= (ENC2 ? PIN_ENC2_PUSH : PIN_NEXT); pin++)
      Serial.printf("GP%u %-14s %s\n", pin, NAME[pin - PIN_ENC_A], pins >> pin & 1 ? "high (open)" : "low (closed to ground)");
    Serial.printf("clicks seen since the start: %u, presses: %u\n", (unsigned)control_clicks, (unsigned)control_presses);
    fx = 0;
  }
  else if (!strcmp(line, "afresh")) fx = 0, ca::afresh = true;
  else if (!strcmp(line, "park")) Serial.write(0x06), Serial.flush(), park(); // never returns
  else if (!strcmp(line, "save")) { // (what was kept, or what went wrong, in a line of text before the answer)
    if (save_settings()) fx = 0, say_saved(), Serial.println(said);
    else Serial.println(problem);
  }
  else if (!strcmp(line, "boot image") && store_image()) fx = 0, pattern_before_video = px::SAVED_IMAGE, save_settings();
  if (fx > 0) apply(fx);
  Serial.write(fx < 0 ? 0x15 : 0x06);
}

static void run_action(int8_t act) {
  switch (act) {
    case ACT_SAVE:
      if (save_settings()) say_saved(), note = said; // (if not, `problem` says what did not read back)
      return;
    case ACT_DEFAULTS:
      save_settings(true);
      note = "Saved settings erased (the presets stay): the defaults return at a restart.";
      return;
    case ACT_AFRESH:
      ca::afresh = true;
      note = "A fresh start.";
      return;
    case ACT_KNOB_DEFAULTS:
      apply(menu::knobs_to_default());
      note = "Every knob is at its default again. Not saved until you save.";
      return;
    case ACT_PRESET_SAVE:
      if (const PresetSaved kept = preset_save(menu::preset_slot); kept == PRESET_KEPT) say_preset(menu::preset_slot, true), note = said;
      else problem = preset_trouble(kept);
      return;
    case ACT_PRESET_LOAD:
      if (const int fx = preset_load(menu::preset_slot); fx < 0) {
        snprintf(said, sizeof said, "Preset %d is empty: \"save preset\" puts this picture there.", menu::preset_slot);
      } else {
        apply(fx);
        say_preset(menu::preset_slot, false);
      }
      note = said;
      return;
    case ACT_INIT: apply(FX_CONFIG); break;
    case ACT_ALL_ON:
      if (command(CONFIRM)) command(11);
      break;
    case ACT_ALL_OFF:
      if (command(CONFIRM)) command(12);
      break;
    case ACT_METER:
      Serial.print("\x1b[0m\x1b[2J\x1b[H\x1b[?25h");
      run_meter();
      Serial.print("\x1b[2J");
      return;
    default: return;
  }
  if (!*problem) note = "Sent.";
}

// A word on the on-screen menu about what an action did (the terminal's note is too long for it).
static void osd_say(int8_t act) {
  char word[osd::COLS + 1] = "";
  switch (act) {
    case ACT_SAVE: snprintf(word, sizeof word, "settings saved"); break;
    case ACT_AFRESH: snprintf(word, sizeof word, "a fresh start"); break;
    case ACT_KNOB_DEFAULTS: snprintf(word, sizeof word, "knobs at their defaults"); break;
    case ACT_PRESET_SAVE: snprintf(word, sizeof word, "preset %d saved", menu::preset_slot); break;
    case ACT_PRESET_LOAD: snprintf(word, sizeof word, preset_holds(menu::preset_slot) < 0 ? "preset %d is empty" : "preset %d loaded", menu::preset_slot); break;
    default: return;
  }
  osd::say(osd::now, millis(), !*problem ? word : strstr(problem, "No room") ? "no room for more" : "that did not work");
}

// What the encoder and buttons (or the keys standing in for them) have done since the last
// call is done; the menu closes itself when its time is up; and if it now looks different,
// the picture is drawn again under it. Returns true if a control was used.
static bool controls_task() {
  static uint32_t looked;
  int turn[2], boosted[2], press[N_BUTTONS], hold[N_BUTTONS], any = 0;
  noInterrupts();
  for (int n = 0; n < 2; n++) turn[n] = touched.turn[n], boosted[n] = touched.boosted[n], touched.turn[n] = 0, touched.boosted[n] = 0;
  for (int n = 0; n < N_BUTTONS; n++) press[n] = touched.press[n], hold[n] = touched.hold[n], touched.press[n] = 0, touched.hold[n] = 0;
  interrupts();
#ifdef HUBBA_CONTROLS_HOOK // (the PocketBeagle build, Beagle/toy.h: while its desktop has the panel the controls are the desktop's, and it takes them)
  HUBBA_CONTROLS_HOOK(turn, boosted, press, hold);
#endif
  for (int n = 0; n < 2; n++) any |= turn[n];
  for (int n = 0; n < N_BUTTONS; n++) any |= press[n] | hold[n];
  const uint32_t ms = millis();
  osd::State &s = osd::now;
  if (any) {
    uint8_t fx = 0;
    int8_t act = ACT_NONE;
    s.picture = LittleFS.exists(IMAGE_FILE);
    recursive_mutex_enter_blocking(&frame_lock); // (the other core draws the menu from this state)
    fx |= osd::turn(s, turn[0], boosted[0], ms).fx;
    fx |= osd::turn_value(s, turn[1], boosted[1], ms).fx;
    for (int n = press[PUSH]; n-- > 0;) {
      const osd::Out o = osd::press(s, ms);
      if (o.act != ACT_NONE) act = o.act;
    }
    if (press[PUSH2]) fx |= osd::press_value(s, ms).fx;
    for (int n = press[BACK]; n-- > 0;) osd::back(s, ms);
    if (hold[PUSH] || hold[BACK]) osd::close(s), s.used = ms;
    if (press[NEXT] || hold[NEXT]) {
      fx |= menu::set(menu::item("pattern"), px::next_show(pattern, s.picture));
      if (!s.open) s.toast_until = ms + 2000;
      s.used = ms;
    }
    recursive_mutex_exit(&frame_lock);
    problem = "", note = "";
    apply(fx);
    if (act != ACT_NONE) run_action(act), osd_say(act);
  }
  // (Not while the other core is showing a frame: it is drawing the menu from this state, and
  // waiting for it here, every time round, would hold up the next picture's working out.)
  if (recursive_mutex_try_enter(&frame_lock, nullptr)) {
    osd::tick(s, ms);
    preset_show(); // (the picked preset's words, if a control has moved the pick)
    const uint32_t look = osd::look(s, ms);
    recursive_mutex_exit(&frame_lock);
    if (look != looked) looked = look, redraw();
  }
  return any;
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  // Anything that writes the flash first stops the other core. On 2026-11-28 the board was
  // found hung after a cold start (on USB, answering nothing), and the start-up write below,
  // made before core 1 was up to be stopped, is the suspect. Unproven: this wait is the guard.
  for (const uint32_t t0 = millis(); !core1_up && millis() - t0 < 200;) delay(1);
  LittleFS.begin();
  if (POT_SWITCH)
    for (int n = 0; n < menu::N_POTS; n++) pots[n].job = menu::job_named(menu::OLD_JOBS[n]);
  load_settings();
  load_knobs();
  menu::preset_top = preset_highest() + 1, preset_show();
  controls_begin();
  if (boot_cycle) next_show_pattern(); // before the scan starts: a flash write stops interrupts for a moment
#ifdef HUBBA_START_HOOK
  HUBBA_START_HOOK(); // (a board that starts in something of its own, not a pattern: Beagle/desk.h)
#endif
  ca::rng = rp2040.hwrand32() | 1;     // different starting positions every time (and never 0, which sticks)

  for (uint pin = PIN_DATA1; pin < PIN_CTRL; pin++) pio_gpio_init(pio, pin);
  ctrl_float(); // CTRL's job is unknown: leave it alone until told otherwise

  data_offset = pio_add_program(pio, &mbi_data_program);
  pio_sm_config c = mbi_data_program_get_default_config(data_offset);
  sm_config_set_out_pins(&c, PIN_DATA1, 6);
  sm_config_set_sideset_pins(&c, PIN_DCLK);
  sm_config_set_out_shift(&c, true, true, 8); // autopull every 8 bits: one FIFO entry per edge
  sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
  pio_sm_init(pio, SM_DATA, data_offset, &c);
  pio_sm_set_consecutive_pindirs(pio, SM_DATA, PIN_DATA1, 7, true); // DATA1-5, LAT, DCLK
  data_set_mode();
  pio_sm_set_enabled(pio, SM_DATA, true);

  dma_ch = dma_claim_unused_channel(true);
  dma_channel_config d = dma_channel_get_default_config(dma_ch);
  channel_config_set_transfer_data_size(&d, DMA_SIZE_8);
  channel_config_set_dreq(&d, pio_get_dreq(pio, SM_DATA, true));
  dma_channel_configure(dma_ch, &d, &pio->txf[SM_DATA], nullptr, 0, false);

  scan_offset = pio_add_program(pio, &mbi_scan_program);
  c = mbi_scan_program_get_default_config(scan_offset);
  sm_config_set_out_pins(&c, PIN_A, 5);
  sm_config_set_sideset_pins(&c, PIN_GCLK);
  pio_sm_init(pio, SM_SCAN, scan_offset, &c);
  pio_sm_set_consecutive_pindirs(pio, SM_SCAN, PIN_GCLK, 6, true); // GCLK, A-E
  irq_set_exclusive_handler(PIO0_IRQ_0, pass_isr);
  pio_set_irq0_source_enabled(pio, pis_interrupt0, true);
  irq_set_enabled(PIO0_IRQ_0, true);

  scan_start();
  write_config();
  refresh(); // the saved start-up pattern, drawn once; animations carry on from loop()
}

// A key that stands in for the on-screen menu's controls: true if c is one of them.
static bool control_key(int c) {
  if (!c || !strchr("jkJKlLhuio", c)) return false;
  const int clicks = c == 'j' ? 1 : c == 'k' ? -1 : c == 'J' ? 10 : c == 'K' ? -10 : 0, clicks2 = c == 'i' ? 1 : c == 'u' ? -1 : 0;
  touched.turn[0] = touched.turn[0] + clicks, touched.boosted[0] = touched.boosted[0] + clicks; // j k: a click of the encoder. J K: ten
  touched.turn[1] = touched.turn[1] + clicks2, touched.boosted[1] = touched.boosted[1] + clicks2; // u i: the second encoder
  if (c == 'l') touched.press[PUSH] = touched.press[PUSH] + 1; // l: its push. L: push and hold
  if (c == 'L') touched.hold[PUSH] = touched.hold[PUSH] + 1;
  if (c == 'h') touched.press[BACK] = touched.press[BACK] + 1; // h: the back button
  if (c == 'o') touched.press[PUSH2] = touched.press[PUSH2] + 1; // o: the second encoder's push
  return true;
}

void loop() {
  static bool was_open;
  static uint32_t save_at; // when to save the settings after a brightness or gain key, or 0
  // Somebody is at the menu, pressing keys: the page is then kept fresh, a few times a
  // second, so the pot's line and the speed follow what is happening. Never otherwise: a
  // page landing in the middle of a tool's answer (video, grab, knob) would spoil it, so the
  // first byte that is a tool's, or the port closing, ends it until the next key.
  static bool at_menu;
  static uint32_t fresh_at, note_until, counted_at, counted;
  uint8_t fx = 0;
  menu::Out o;
  bool any = false;

  if (const bool open = Serial; open != was_open) { // the monitor reconnects after every flash
    was_open = open, at_menu = false;
    if (open) Serial.print("\x1b[2J"), any = true;
  }
  while (Serial.available() && o.act == ACT_NONE) { // take a burst of key repeats, then apply once
    const int c = Serial.read();
    if (c >= 0x01 && c <= 0x04) at_menu = false;
    if (c == 0x01) { // a video frame, not keys; and no page output while frames are flowing
      video_frame();
      continue;
    }
    if (c == 0x02) { // the sender asking where the last frame's time went
      uint32_t a = 1, b = 0; // Adler-32 of the last complete frame, so the sender can check the two agree
      for (const uint8_t byte : yuv[filling ^ 1]) a = (a + byte) % 65521, b = (b + a) % 65521;
      Serial.printf("receive %lu us, convert %lu us, encode %lu us, load and swap %lu us, level %d, frame %08lx\n",
                    receive_us, convert_us, encode_us, load_us, level, b << 16 | a); // no %f: this printf drops floats
      continue;
    }
    if (c == 0x03) { // the sender changing a setting, such as brightness
      host_command();
      continue;
    }
    if (c == 0x04) { // tools/grab.py asking for the picture: "HFB", then the framebuffer's bytes
      Serial.write("HFB", 3); // (before level and gamma; the chip test is not drawn in it)
#ifdef HUBBA_UPRIGHT // (the picture stands on its side: the tools get it as the panel has it, as ever)
      static uint8_t as_panel[px::BYTES];
      px::to_panel(fb, as_panel), Serial.write(as_panel, sizeof as_panel);
#else
      Serial.write(fb, sizeof fb);
#endif
      Serial.flush();
      continue;
    }
    if (!ui.esc && control_key(c)) { // the on-screen menu's controls, from the keyboard (osd.h, and the pins above)
      any = at_menu = true;
      continue;
    }
    o = menu::key(ui, (char)c);
    if (o.next) o.fx |= menu::set(menu::item("pattern"), px::next_show(pattern, LittleFS.exists(IMAGE_FILE))); // Space
    fx |= o.fx;
    if (o.keep) save_at = millis() + 3000; // a brightness or gain key: saved once the keys have rested
    if (o.clear) Serial.print("\x1b[2J");
    any = at_menu = true;
  }
  if (controls_task() && at_menu) any = true; // (the terminal's page then shows what a control changed, if someone is at it)
  if (any) {
    if (fx || o.act != ACT_NONE) {
      problem = "", note = "";
      // what talks to the panel can take a while (a frame: 10 ms at the default rate, 20 s at the lowest): say so first
      if (fx & ~FX_PAINT || (o.act != ACT_NONE && o.act != ACT_METER && o.act != ACT_AFRESH && o.act != ACT_KNOB_DEFAULTS &&
                             o.act != ACT_PRESET_SAVE && o.act != ACT_PRESET_LOAD))
        note = "Sending...", draw(), note = "";
      apply(fx);
      run_action(o.act);
    }
    draw();
    fresh_at = millis() + 250, note_until = millis() + 5000;
  }
  if (save_at && (int32_t)(millis() - save_at) >= 0) { // (not at every key: a save blinks the panel)
    save_at = 0;
    if (save_settings(false, false)) note = "Brightness and gain saved: they will be the same after a restart.";
    draw();
    note = "";
  }
  pots_task();
  // the speed reached, for the status line: counted over a second, or over ten when they come slowly
  if (const uint32_t passed = millis() - counted_at; passed >= (speed < 100 ? 10000u : 1000u)) {
    reached = (ca::generations - counted) * 10000u / passed;
    counted = ca::generations, counted_at = millis();
  }
  if (at_menu && pattern != px::USB_VIDEO && (int32_t)(millis() - fresh_at) >= 0) {
    fresh_at = millis() + 250;
    if (*note && (int32_t)(millis() - note_until) >= 0) note = ""; // a note has been read by now: the pot's line again
    draw(true);
  }
  digitalWrite(LED_BUILTIN, millis() / 500 & 1); // a heartbeat: the board's LED blinks once a second while this loop runs
  if (px::animated(pattern) && rate_kbps >= animate_min_kbps) {
    if (pattern >= px::LIFE) animate();
    else refresh(true); // plasma and the like draw straight into fb, so there is nothing to work out meanwhile
  }
}
