// The firmware on the computer, behind a serial port of its own: for trying the menu and
// tools/knob.py with no board on the desk. It is main.cpp against the stand-in board of
// test/sim (so: no panel, no pot, and a flash that is forgotten when this stops).
//   c++ -std=c++17 -O1 -Wno-format -Itest/sim -Isrc test/sim_port.cpp -o /tmp/hubba_port && /tmp/hubba_port
// It prints the name of its port and runs until Ctrl-C. In another terminal:
//   screen /dev/ttys012                                 the menu (press r to draw it; Ctrl-A K leaves)
//   python3 tools/knob.py --port /dev/ttys012 --presets
// With a number after it, it stops by itself after that many seconds (the check of knob.py uses that).
#include "Arduino.h"

#include "../src/main.cpp"

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static uint32_t real_ms() {
  timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (uint32_t)(now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

int main(int argc, char **argv) {
  const int port = posix_openpt(O_RDWR | O_NOCTTY);
  if (port < 0 || grantpt(port) || unlockpt(port)) return perror("no pseudo-terminal"), 1;
  termios raw;
  tcgetattr(port, &raw), cfmakeraw(&raw), tcsetattr(port, TCSANOW, &raw); // the bytes as they are, both ways
  fcntl(port, F_SETFL, O_NONBLOCK);
  printf("The Hubba firmware is on %s\n", ptsname(port));
  fflush(stdout);

  memset(sim::eeprom, 0xFF, sizeof sim::eeprom); // a blank board
  setup();
  const uint32_t began = real_ms(), stop_after = argc > 1 ? atoi(argv[1]) * 1000u : 0;
  for (;;) {
    const uint32_t now = real_ms() - began;
    if (stop_after && now > stop_after) return 0;
    sim::ms = 1000 + now; // (the stand-in clock also moves a little whenever the firmware reads it)
    uint8_t in[4096];
    // A command from a tool is 0x03, a line, a newline, and the firmware reads it in one go:
    // let all of it arrive first.
    for (uint32_t waited = 0;; waited += 2) {
      const ssize_t n = read(port, in, sizeof in);
      for (ssize_t k = 0; k < n; k++) sim::to_board.push_back(in[k]);
      bool whole = true;
      for (const uint8_t c : sim::to_board) whole = c == 3 ? false : c == '\n' ? true : whole;
      if (whole || waited > 200) break;
      usleep(2000);
    }
    loop(), loop1();
    // What the firmware said. The port holds a few thousand bytes for a reader that is slow,
    // and a second's wait deals with one that is slower ("list" is 20,000 bytes); with nobody
    // reading at all, the rest is dropped.
    for (size_t sent = 0, waits = 0; sent < sim::from_board.size();) {
      const ssize_t n = write(port, sim::from_board.data() + sent, sim::from_board.size() - sent);
      if (n > 0) {
        sent += n, waits = 0;
        continue;
      }
      pollfd room{port, POLLOUT, 0};
      if (++waits > 20 || poll(&room, 1, 50) < 0) break;
    }
    sim::from_board.clear();
    usleep(1000);
  }
}
