// Hubba on the PocketBeagle 2: ../src/main.cpp as it is, on the board layer in board/.
//
//   sudo ./hubba                      on the board (README.md: build and run)
//   ./hubba                           anywhere else: the same program on a model of the PRUs
//     --port /dev/ttyGS0 | pty        where the menu and the tools talk to it. Left out: the USB
//                                     serial port if nothing else holds it, else a pseudo-terminal
//     --data DIR                      where the settings, knobs, presets and picture are kept (./data)
//     --fit tmag | /dev/ttyS7 | none  where the magnet fit's readings come from: the sixteen TMAG5273s on P1 (the board,
//                                     unless told), Testolomew's magnetometer board on a serial port, or nowhere (the model)
//     --ctrl low | high | floating    how the panel's CTRL line starts (low: see below)
//     --top left | right              which edge of the panel is the top of the picture (left), the
//                                     panel standing on its side (HUBBA_UPRIGHT: ../src/pixels.h)
//     --seconds N                     stop after N seconds
// HUBBA_MODEL=1 gives the model on the board too.
// What it is doing, every second, as text: /tmp/hubba-status
#include "Arduino.h"

#define HUBBA_HOST_HOOK desk_host // (desk.h: a line from the computer that is for the board, not the panel)
static bool desk_host(const char *line);
#define HUBBA_START_HOOK desk_start // (desk.h: the desktop or the start-up pictures in place of the first pattern)
static void desk_start();
#define HUBBA_CONTROLS_HOOK desk_controls // (toy.h: the drum and buttons are the desktop's while it has the panel)
static void desk_controls(int *turn, int *boosted, int *press, int *hold);
#define HUBBA_LEVEL_HOOK desk_level // (desk.h: the level a frame is made with: the menu's own, or while the desktop shows the desktop's)
static int desk_level(int menu);
#include "../src/main.cpp"

#include "fit.h"

#include <csignal>
#include <sys/mman.h>
#include <termios.h>

#include "click.h" // the clicker: a relay pulsed for a click that can be felt
#include "desk.h" // the X desktop shown in place of a pattern
#include "toy.h"  // the trackball, two more buttons and the tilt sensor, for the desktop

constexpr char STATUS_FILE[] = "/tmp/hubba-status";
// A loop() or loop1() that found nothing to do (it was back within IDLE_US) is followed by a
// sleep, so the two do not each burn a core doing nothing. The cost: a frame starts up to a
// nap late. (50 us until 2026-12-12 evening, which the kernel makes nearer 100: ten thousand
// wakings a second each, a fifth of a core for the main loop and as much for the frames'
// thread with nothing to show, and the kernel's timer thread a tenth more. Half a millisecond
// is a thirtieth of a frame at sixty a second.)
constexpr uint32_t IDLE_US = 200, IDLE_NAP_US = 500;

constexpr char USB_TAKEN[] = "A login prompt holds the USB serial port (to free it: sudo systemctl stop serial-getty@ttyGS0). Using a pseudo-terminal.\n";
static bool login_prompt_has_usb() { return !system("systemctl is-active --quiet serial-getty@ttyGS0.service"); }

// Ctrl-C, or the system stopping it: the PRUs stopped and the pins as they were found.
// (From the signal itself, not the main loop: main.cpp's `park` never comes back to it.)
static int leave_with; // the status Hubba goes with: 0 when told to go, 1 when it could not start (systemd then tries again)
static void leave(int) {
  if (hw::real) {
    fit_stop();
    toy::end();
    hw::end();
    const int led = open((std::string(board::LED) + "brightness").c_str(), O_WRONLY);
    if (led >= 0 && write(led, "0", 1)) close(led);
  }
  unlink(STATUS_FILE);
  _exit(leave_with);
}

static int open_port(const char *name) {
  int port;
  if (!strcmp(name, "pty")) {
    port = posix_openpt(O_RDWR | O_NOCTTY);
    if (port < 0 || grantpt(port) || unlockpt(port)) return perror("no pseudo-terminal"), -1;
    chmod(ptsname(port), 0666); // (so the tools need not be root)
    printf("The menu and the tools are on %s\n", ptsname(port));
  } else if ((port = open(name, O_RDWR | O_NOCTTY | O_NONBLOCK)) < 0) return perror(name), -1;
  termios raw;
  tcgetattr(port, &raw), cfmakeraw(&raw), cfsetspeed(&raw, B115200), tcsetattr(port, TCSANOW, &raw); // the bytes as they are, both ways
  fcntl(port, F_SETFL, O_NONBLOCK);
  return port;
}

static void write_status() {
  static uint32_t parks_before;
  static uint64_t at_before;
  const uint64_t at = hw::now_us();
  const uint32_t parks = hw::rd(HB_S_PARKED);
  char fit[FIT_REPORT_MOST];
  fit_report(fit, sizeof fit);
  if (FILE *f = fopen(STATUS_FILE, "w")) {
    fprintf(f, "data   %.3f Mbit/s (%u PRU cycles a symbol; asked %d kbit/s), %s\n", hw::data_hz() / 1e6, hw::data.cycles, rate_kbps, hw::data.both_edges ? "both edges" : "rising edges");
    fprintf(f, "ring   ran dry %llu times since the start; since the last report the sender was kept from it for %.2f ms at the most (it lasts %.2f ms)\n",
            (unsigned long long)hw::data.dry.load(), hw::data.away_us.exchange(0) / 1e3, HB_RING_SIZE * 1e3 / hw::data_hz());
    fprintf(f, "scan   GCLK %.3f MHz (%u cycles; asked %d kHz), %u GCLKs a row, %.0f passes a second\n", hw::scan_hz() / 1e6, hw::scan.cycles, gclk_khz, hw::scan.pulses + 1,
            at_before ? (parks - parks_before) * 1e6 / (at - at_before) : 0.0);
    fprintf(f, "park   the last %.2f us, the longest since the last report %.1f us\n", hw::rd(HB_S_WAITED) * HB_WAIT_CYCLES * 4e-3, hw::rd(HB_S_WAITMAX) * HB_WAIT_CYCLES * 4e-3);
    static uint64_t asleep_before;
    const uint64_t asleep = board::pass_asleep_us;
    fprintf(f, "sleep  the pass thread %.0f %% of the time since the last report; of its %u sleeps since the start the scan stood parked at the end of %u (board/Arduino.h: PASS_EARLY_US)\n",
            at_before ? 100.0 * (asleep - asleep_before) / (at - at_before) : 0.0, board::pass_sleeps.load(), board::pass_overslept.load());
    asleep_before = asleep;
    fprintf(f, "frame  encode %.2f ms, load and swap %.2f ms, frame to frame %u ms\n", encode_us / 1e3, load_us / 1e3, (unsigned)frame_ms);
    fprintf(f, "timer  the controls' 1 kHz look at the pins was %.2f ms late at the most since the last report\n", board::timer_late_us.exchange(0) / 1e3);
    fprintf(f, "fit    %s\n", fit);
    if (const FitNow levers = fit_now(); levers.sensors) fprintf(f, "levers present %.3f mT, smooth %.2f, floor %.1f mm (the Settings app's Magnets page); the glass: %s of the calibration's %d rests, %s\n", levers.present_mt, levers.smooth, levers.floor_mm,
                                                                 levers.glass_terms > 3 ? "a map" : levers.glass_terms ? "a plane" : "the plane, no map", levers.glass_taps,
                                                                 levers.glass_grid ? ("and the slide's grid of " + std::to_string(levers.glass_grid) + " points").c_str() : "no grid");
    if (const int knob = board::adc_knob; knob >= 0) fprintf(f, "knob   reads %d steadied; %d (the bottom) to %d (the top) is spread over 0 to 4095: %d handed on\n", knob, board::knob_low, board::knob_high, board::knob_spread(knob));
    desk::status(f);
    if (*hw::trouble) fprintf(f, "TROUBLE  %s\n", hw::trouble);
    fprintf(f, "%s\n", hw::real ? "on the board's PRUs" : "on the model: no PRUs, no pins");
    fclose(f);
  }
  // A stop anyone would see goes to the log too (journalctl -u hubba): the status file only keeps the last two seconds
  if (const double stood_us = hw::rd(HB_S_WAITMAX) * HB_WAIT_CYCLES * 4e-3; hw::real && at_before && stood_us > 1000)
    fprintf(stderr, "The scan stood still for %.1f ms, %.0f s into the board's start.\n", stood_us / 1e3, at / 1e6);
  hw::wr(HB_S_WAITMAX, 0), parks_before = parks, at_before = at;
}

int main(int argc, char **argv) {
  const char *port = nullptr, *fit = nullptr;
  int seconds = 0;
  bool top_given = false;
  // The panel's CTRL line starts low here, where main.cpp leaves it floating. Found on
  // 2026-12-11 with the panel wired: CTRL high takes the blue out of the picture (white
  // comes out yellow) and floating it drifts high on this board, so the picture came and
  // went until a finger was put on the pin. Low, and floating while it happens to sit low,
  // give the right picture. The menu shows it as low and can still change it.
  int start_ctrl = 1; // menu.h's ctrl: 0 floating, 1 low, 2 high
  for (int i = 1; i < argc; i += 2) {
    const char *value = i + 1 < argc ? argv[i + 1] : nullptr;
    if (value && !strcmp(argv[i], "--port")) port = value;
    else if (value && !strcmp(argv[i], "--data")) board::dir = value;
    else if (value && !strcmp(argv[i], "--fit")) fit = value;
    else if (value && !strcmp(argv[i], "--seconds")) seconds = atoi(value);
    else if (value && !strcmp(argv[i], "--ctrl") && strchr("flh", *value)) start_ctrl = *value == 'l' ? 1 : *value == 'h' ? 2 : 0;
#ifdef HUBBA_UPRIGHT
    else if (value && !strcmp(argv[i], "--top") && strchr("lr", *value)) px::turn = *value == 'r', top_given = true;
#endif
    else return fprintf(stderr, "usage: %s [--port /dev/ttyGS0|pty] [--data DIR] [--fit tmag|/dev/ttyS7|none] [--ctrl low|high|floating] [--top left|right] [--seconds N]\n", argv[0]), 2;
  }
#ifdef HUBBA_UPRIGHT
  if (!top_given) desk::top_read(); // the top the desktop last had (desk.h: Settings' Rotation), for the start-up pictures
#else
  (void)top_given;
#endif
  if (!hw::begin()) return 1;
  signal(SIGINT, leave), signal(SIGTERM, leave), signal(SIGHUP, leave); // (HUP: the terminal or the ssh session it was started from has gone)
  // A core each for the four that are busy: 0 the main loop (and the small threads: the
  // controls' timer, the ADC), 1 the frame thread, 2 the fit, 3 the pass thread. Every
  // thread starts out on core 0 and the three move themselves.
  board::on_cores(0b0001);
  // The USB serial port, unless this is the model or a login prompt has it. Started early in
  // the board's boot (hubba.service), Hubba is there some eight seconds before that port is:
  // it begins on a pseudo-terminal and the main loop moves over when the port has come.
  bool usb_later = false;
  if (!port) {
    port = "pty";
    if (hw::real && access("/dev/ttyGS0", F_OK)) usb_later = true;
    else if (hw::real && login_prompt_has_usb()) fprintf(stderr, "%s", USB_TAKEN);
    else if (hw::real) port = "/dev/ttyGS0";
  }
  if ((board::serial_fd = open_port(port)) < 0 && (!strcmp(port, "pty") || (board::serial_fd = open_port("pty")) < 0)) leave_with = 1, leave(0); // (the USB port will not open: a pseudo-terminal, and the panel is driven all the same)
  fflush(stdout);
  if (!fit) fit = hw::real ? "tmag" : "none"; // the sixteen TMAG5273s on the back of the panel (tmag.h). The serial board of before: --fit /dev/ttyS7
  if (strcmp(fit, "none")) fit_start(fit, 2, board::path("zero").c_str());
  if (hw::real) mlockall(MCL_CURRENT | MCL_FUTURE); // (a page fetched from the card in the pass thread would be a dark moment)

  board::threads.emplace_back([] { // the RP2350's second core: it shows the frames, so it is the one that feeds PRU0's ring
    board::on_cores(0b0010), board::real_time(); // (real-time: as an ordinary thread it was put aside now and then in mid-frame)
    setup1();
    while (!board::stopping) {
      const uint64_t began = hw::now_us();
      loop1();
      desk::show();
      if (hw::now_us() - began < IDLE_US) board::nap_us(IDLE_NAP_US);
    }
  });
  setup();
  toy::begin();
  if (ctrl != start_ctrl) ctrl = start_ctrl, apply(FX_CTRL | FX_CONFIG); // (setup() floated it: the config and the picture go again)
  if (hw::real) fprintf(stderr, "The picture is up %.2f s into the board's start.\n", hw::now_us() / 1e6);
  for (uint64_t status_at = 0, usb_at = 0;;) {
    const uint64_t began = hw::now_us();
    loop();
    const uint64_t now = hw::now_us();
    desk::poll(now), desk::probe(now), toy::poll(now);
    // (The panel's chips forget their set-up when the panel's power goes, and it is written once, at Hubba's start: a
    // panel powered after the board stays dark, or shows its first change smeared and too bright, until Hubba is
    // started again or a setting of the Panel page is stepped. For a night, 2026-12-13, the set-up and the picture were
    // written again here every ten seconds. Taken out the next morning: Kevin saw the picture jump for a frame every
    // ten seconds, "like it's reiniting", and the wait for the frame lock it brought had the main loop standing still.)
    if (now - began < IDLE_US) board::nap_us(IDLE_NAP_US);
    if (now >= status_at) status_at = now + 1000000, write_status(), board::spit_late();
    if (usb_later && now >= usb_at) { // four looks a second for the port
      static bool shown;
      usb_at = now + 250000;
      if (access("/dev/ttyGS0", F_OK)) continue;
      // The gadget script makes the port and then asks for a login prompt on it (which
      // `make service` has masked): decide two seconds after the port first shows, not at once.
      if (!shown) shown = true, usb_at = now + 2000000;
      else if (usb_later = false; login_prompt_has_usb()) fprintf(stderr, "%s", USB_TAKEN);
      else if (const int usb = open_port("/dev/ttyGS0"); usb >= 0) board::serial_fd = usb; // (the pseudo-terminal stays open: nobody is on it)
    }
    if (seconds && micros64() > (seconds + 1) * 1000000ull) leave(0);
  }
}
