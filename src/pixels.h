// Pixel side of the bring-up firmware: a 160x135 RGB framebuffer, how its bytes map onto
// the driver chips' outputs (with a knob for every order not yet confirmed on the panel),
// and the pixel test patterns. Pure C++ so the host check can render and decode frames.
//
// HUBBA_UPRIGHT (the PocketBeagle build, whose panel stands on its side) makes the picture
// 135 x 160: the patterns, the automata and the on-screen menu draw it upright, and at()
// below is the one place that knows it is turned. What comes and goes over the wire (video
// frames, the stored picture, the picture read back) stays as the panel has it, 160 x 135.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "mbi5353.h"

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("O3") // the firmware is built for size; the frame encoder and the patterns are worth speed
#endif

namespace px {

constexpr int PANEL_W = mbi::CHIPS * mbi::CHANNELS, PANEL_H = mbi::LANES * mbi::ROWS; // the panel: 160 x 135
#ifdef HUBBA_UPRIGHT
constexpr int W = PANEL_H, H = PANEL_W; // the picture: 135 x 160
inline int turn = 0;                    // which edge of the panel is the picture's top: 0 its left, 1 its right
#else
constexpr int W = PANEL_W, H = PANEL_H; // the picture is the panel: 160 x 135
#endif
constexpr int BYTES = W * H * 3; // RGB, top-left pixel first

// Where in the picture the panel's pixel (x along its 160, y down its 135) is.
inline int at(int x, int y) {
#ifdef HUBBA_UPRIGHT
  return turn ? (PANEL_W - 1 - x) * W + y : x * W + (PANEL_H - 1 - y);
#else
  return y * W + x;
#endif
}
// The picture as the panel has it, 160 x 135, for the tools that read it back.
inline void to_panel(const uint8_t *fb, uint8_t *out) {
  for (int y = 0; y < PANEL_H; y++)
    for (int x = 0; x < PANEL_W; x++, out += 3) memcpy(out, fb + at(x, y) * 3, 3);
}

// ---- knobs ----
// What used to be numbers written into the patterns below. Each is an item of the menu
// (menu.h, which says what it does and how far it goes), so it can be changed while the
// panel runs. The values here are the defaults.
struct Knobs {
  int gamma = 22;                                                      // tenths: 2.2
  int plasma_x = 3, plasma_y = 4, plasma_d = 2, plasma_ms = 24, plasma_div = 3;
  int rainbow_x = 2, rainbow_y = 2, rainbow_ms = 12;
  int fire_ms = 16, fire_dark = 96, fire_cool = 261;
  int sweep_x_ms = 25, sweep_y_ms = 40;
};
inline Knobs knobs;

// ---- framebuffer -> driver outputs ----
// The orders nobody has confirmed on the panel yet. 0 is the guess, 1 its mirror image.
struct Orient {
  int band, row, chip, out; // DATA1 at the top, row 0 at the top, chip 0 at the left, output 0 at the left
  int colour;               // which LEDs the chips' R, G, B outputs drive: index into ORDER
};
constexpr uint8_t ORDER[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}}; // RGB RBG GRB GBR BRG BGR

// The framebuffer byte that feeds one driver output.
inline int index(const Orient &o, int lane, int row, int chip, int ch, int col) {
  const int y = (o.band ? mbi::LANES - 1 - lane : lane) * mbi::ROWS + (o.row ? mbi::ROWS - 1 - row : row);
  const int x = (o.chip ? mbi::CHIPS - 1 - chip : chip) * mbi::CHANNELS + (o.out ? mbi::CHANNELS - 1 - ch : ch);
  return at(x, y) * 3 + ORDER[o.colour][col];
}

// Framebuffer byte -> 16-bit grey level: gamma 2.2 (the gamma knob), with 255 landing on `white`.
inline void gamma_lut(uint16_t *lut, int white) {
  for (int v = 0; v < 256; v++) lut[v] = (uint16_t)(powf(v / 255.0f, knobs.gamma / 10.0f) * white + 0.5f);
}

// For every framebuffer byte value, its 16 stream symbols for band 0 (two little-endian words
// of eight symbols each), with the grey-level table already applied.
struct Symbols {
  uint64_t high[256], low[256];
};
inline void make_symbols(Symbols &s, const uint16_t *lut) {
  auto spread = [](int x) { // a byte -> 8 symbols, most significant bit first, bit 0 of each symbol set
    uint64_t w = 0;
    for (int k = 0; k < 8; k++) w |= (uint64_t)((x >> (7 - k)) & 1) << (8 * k);
    return w;
  };
  for (int v = 0; v < 256; v++) s.high[v] = spread(lut[v] >> 8), s.low[v] = spread(lut[v] & 0xFF);
}

// The frame as mbi::encode_frame would build it, far faster: no bit is placed one at a time.
// Each pixel byte looks up its 16 symbols, and the five bands merge with constant shifts.
// scan_rows: bit n set = rebuild scan row n; the rest of the stream is left as it was.
inline void encode(uint8_t *out, const uint8_t *fb, const Orient &o, const Symbols &s, uint32_t scan_rows = ~0u) {
  static_assert(mbi::LANES == 5, "the band merge below is written out for five bands");
  const int band = index(o, 1, 0, 0, 0, 0) - index(o, 0, 0, 0, 0, 0); // bytes from one band's pixel to the next's
  for (int row = 0; row < mbi::ROWS; row++) {
    if (!(scan_rows >> row & 1)) {
      out += mbi::CHANNELS * mbi::CHAIN_BITS;
      continue;
    }
    for (int ch = mbi::CHANNELS - 1; ch >= 0; ch--) {
      for (int chip = mbi::CHIPS - 1; chip >= 0; chip--) {
        const uint8_t *pixel = fb + index(o, 0, row, chip, ch, 0) - ORDER[o.colour][0]; // band 0's pixel
        for (int col = 0; col < 3; col++) {
          const uint8_t *p = pixel + ORDER[o.colour][col];
          const uint64_t high = s.high[p[0]] | s.high[p[band]] << 1 | s.high[p[2 * band]] << 2 |
                                s.high[p[3 * band]] << 3 | s.high[p[4 * band]] << 4;
          const uint64_t low = s.low[p[0]] | s.low[p[band]] << 1 | s.low[p[2 * band]] << 2 |
                               s.low[p[3 * band]] << 3 | s.low[p[4 * band]] << 4;
          memcpy(out, &high, 8), memcpy(out + 8, &low, 8); // both targets are little-endian
          out += 16;
        }
      }
      out[-1] |= mbi::LAT; // latch after each 480-bit group, as in mbi::encode_frame
    }
  }
}

// ---- video frames off the wire ----
// USB is the slow link, so frames arrive as planar YUV 4:2:0, full range, BT.601 (ffmpeg's
// yuvj420p): half the bytes of RGB. Y is 160 x 135 (the panel's own shape, whichever way up
// the picture is), then U and V at half size, rounded up.
constexpr int CW = PANEL_W / 2, CH = (PANEL_H + 1) / 2;
constexpr int YUV_BYTES = PANEL_W * PANEL_H + 2 * CW * CH; // 32,480

// A frame is also a stack of rows: the 135 Y rows, then the 68 U rows, then the 68 V rows.
// The sender only transmits the rows that changed since the frame before.
constexpr int VIDEO_ROWS = PANEL_H + 2 * CH;
inline int row_bytes(int r) { return r < PANEL_H ? PANEL_W : CW; }
inline int row_offset(int r) { return r < PANEL_H ? r * PANEL_W : PANEL_W * PANEL_H + (r - PANEL_H) * CW; }

// A received row changes one of the frame's rows (Y) or two (U, V), and each of those lives
// in one scan row of the stream. Note both, so only those are converted and re-encoded.
inline void mark_row(int r, const Orient &o, uint8_t *picture_rows, uint32_t &scan_rows) {
  const int first = r < PANEL_H ? r : 2 * ((r - PANEL_H) % CH), last = r < PANEL_H ? r : first + 1;
  for (int y = first; y <= last && y < PANEL_H; y++) {
    picture_rows[y] = 1;
    scan_rows |= 1u << (o.row ? mbi::ROWS - 1 - y % mbi::ROWS : y % mbi::ROWS);
  }
}

// rows: if given, PANEL_H flags; only the flagged rows of the frame are converted.
inline void yuv_to_rgb(const uint8_t *yuv, uint8_t *fb, const uint8_t *rows = nullptr) {
  const uint8_t *U = yuv + PANEL_W * PANEL_H, *V = U + CW * CH;
  auto clamp = [](int v) -> uint8_t { return v < 0 ? 0 : v > 255 ? 255 : v; };
  for (int y = 0; y < PANEL_H; y++) {
    if (rows && !rows[y]) continue;
    for (int x = 0; x < PANEL_W; x++) {
      const int c = (y / 2) * CW + x / 2, l = yuv[y * PANEL_W + x], u = U[c] - 128, v = V[c] - 128;
      uint8_t *p = fb + at(x, y) * 3;
      p[0] = clamp(l + (359 * v >> 8));
      p[1] = clamp(l - ((88 * u + 183 * v) >> 8));
      p[2] = clamp(l + (454 * u >> 8));
    }
  }
}

// ---- patterns ----
// New patterns go on the end: the number of the start-up pattern is saved in the panel.
// LIFE onwards are the cellular automata, drawn by automata.h.
enum Pattern {
  CHIP_TEST, ORIENTATION, BARS, PLASMA, RAINBOW, FIRE, SWEEP, USB_VIDEO, SAVED_IMAGE,
  LIFE, RPS, SPIRALS, BRAIN, ANTS, RULES,
  PATCHWORK, SQUARES, SPIRALS_WHITE, VIVID, // more kinds of SPIRALS (ca::KINDS)
  FOREST, SEA, SAND, CRYSTAL, PHASES, GENERATIONS,
  N_PATTERNS
};
inline bool animated(int p) { return (p >= PLASMA && p <= SWEEP) || p >= LIFE; }

// The start-up cycle: the pattern the n-th start shows. The stored picture is the last stop,
// and is left out while there is none.
constexpr uint8_t SHOW[] = {LIFE,  RPS,  SPIRALS, PATCHWORK, SQUARES, SPIRALS_WHITE, VIVID,
                            BRAIN, ANTS, RULES,   FOREST,    SEA,     SAND,          CRYSTAL,
                            PHASES, GENERATIONS,  SAVED_IMAGE}; // (plasma, fire and rainbow are still in the menu)
inline int show_stops(bool picture) { return sizeof SHOW - !picture; }
inline int show(int n, bool picture) { return SHOW[n % show_stops(picture)]; }
inline int next_show(int pattern, bool picture) { // the stop after `pattern`; the first, if it is not one of them
  int n = show_stops(picture) - 1;
  while (n >= 0 && SHOW[n] != pattern) n--;
  return show(n + 1, picture);
}

inline void rect(uint8_t *fb, int x0, int y0, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
  for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < H; y++)
    for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < W; x++) {
      uint8_t *p = fb + (y * W + x) * 3;
      p[0] = r, p[1] = g, p[2] = b;
    }
}

inline void hue(uint8_t h, uint8_t *p) { // fully saturated colour wheel
  const uint8_t f = (h % 43) * 6;
  switch (h / 43) {
    case 0: p[0] = 255, p[1] = f, p[2] = 0; break;
    case 1: p[0] = 255 - f, p[1] = 255, p[2] = 0; break;
    case 2: p[0] = 0, p[1] = 255, p[2] = f; break;
    case 3: p[0] = 0, p[1] = 255 - f, p[2] = 255; break;
    case 4: p[0] = f, p[1] = 0, p[2] = 255; break;
    default: p[0] = 255, p[1] = 0, p[2] = 255 - f; break;
  }
}

inline int sin8(uint8_t a) { // -127..127 over a 256-step turn
  static int8_t table[256];
  static bool made;
  if (!made) {
    for (int i = 0; i < 256; i++) table[i] = (int8_t)lroundf(127 * sinf(i * 6.2831853f / 256));
    made = true;
  }
  return table[a];
}

// The clock plasma, rainbow, fire and sweep run on: real time scaled by the menu's speed, so
// they go faster and slower with it as the automata do. Speed 60.0 is real time.
struct Clock {
  uint32_t ms = 0, last = 0, part = 0;
  bool begun = false;
  uint32_t at(uint32_t real_ms, int speed) { // speed: tenths of a generation a second
    uint32_t passed = begun ? real_ms - last : 0;
    if (passed > 1000) passed = 1000; // after a pause (another pattern, a save) carry on, do not leap
    last = real_ms, begun = true;
    part += passed * (uint32_t)speed;
    ms += part / 600, part %= 600;
    return ms;
  }
};

// Draws one frame of a pixel pattern. `ms` is the animation clock.
inline void draw(int pattern, uint32_t ms, uint8_t *fb) {
  const Knobs &k = knobs;
  switch (pattern) {
    case ORIENTATION: { // any wrong order shows as a broken diagonal, staircase or corner
      // (With the picture upright the ticks and the staircase below no longer count bands and chips.)
      memset(fb, 0, BYTES);
      rect(fb, 0, 0, W, 1, 255, 255, 255), rect(fb, 0, H - 1, W, 1, 255, 255, 255);
      rect(fb, 0, 0, 1, H, 255, 255, 255), rect(fb, W - 1, 0, 1, H, 255, 255, 255);
      for (int x = 0; x < W; x++) rect(fb, x, x * (H - 1) / (W - 1), 1, 1, 255, 255, 255); // corner to corner
      rect(fb, 1, 1, 10, 10, 255, 0, 0);                 // top left: red
      rect(fb, W - 11, 1, 10, 10, 0, 255, 0);            // top right: green
      rect(fb, 1, H - 11, 10, 10, 0, 0, 255);            // bottom left: blue
      rect(fb, W - 11, H - 11, 10, 10, 255, 255, 255);   // bottom right: white
      rect(fb, 100, 20, 6, 50, 255, 255, 0), rect(fb, 100, 20, 30, 6, 255, 255, 0); // a yellow F, upright and
      rect(fb, 100, 42, 20, 6, 255, 255, 0);                                        // readable when all is right
      for (int band = 0; band < mbi::LANES; band++) // band n carries n + 1 cyan ticks down its left side
        for (int i = 0; i <= band; i++) rect(fb, 16, band * mbi::ROWS + 5 + 4 * i, 8, 2, 0, 255, 255);
      for (int chip = 0; chip < mbi::CHIPS; chip++) // chip n carries a magenta bar n + 1 pixels long: a staircase
        rect(fb, chip * mbi::CHANNELS + 3, 14, chip + 1, 2, 255, 0, 255);
      break;
    }
    case BARS: { // colour bars over a black-to-white ramp
      static const uint8_t C[8][3] = {{255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
                                      {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0}};
      const int tall = H * 20 / 27; // (100 of 135)
      for (int i = 0; i < 8; i++) rect(fb, i * W / 8, 0, (i + 1) * W / 8 - i * W / 8, tall, C[i][0], C[i][1], C[i][2]);
      for (int x = 0; x < W; x++) {
        const uint8_t v = x * 255 / (W - 1);
        rect(fb, x, tall, 1, H - tall, v, v, v);
      }
      break;
    }
    case PLASMA: {
      const uint8_t t = ms / k.plasma_ms;
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          const int v = sin8(x * k.plasma_x + t) + sin8(y * k.plasma_y - t * 2) + sin8((x + y) * k.plasma_d + t * 3);
          hue((uint8_t)(v / k.plasma_div + t), fb + (y * W + x) * 3);
        }
      break;
    }
    case RAINBOW:
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) hue((uint8_t)(x * k.rainbow_x + y * k.rainbow_y - ms / k.rainbow_ms), fb + (y * W + x) * 3);
      break;
    case FIRE: {
      static uint8_t heat[(H + 2) * W]; // two hidden rows of embers under the picture
      static uint32_t rng = 0x9E3779B9, last;
      // about 60 simulation steps a second at speed 60, whatever the frame rate: the steps that
      // have come due since the last frame, none if the clock is running slowly, 8 at most
      int steps = (int)(ms - last) / k.fire_ms;
      if (steps < 0 || steps > 8) steps = steps < 0 ? 0 : 8, last = ms; // the clock jumped, or we are far behind
      else last += steps * k.fire_ms;
      while (steps--) {
        for (int x = 0; x < W; x++) {
          rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
          heat[(H + 1) * W + x] = heat[H * W + x] = (int)(rng & 0xFF) > k.fire_dark ? 255 : 0;
        }
        for (int y = 0; y < H; y++)
          for (int x = 0; x < W; x++) {
            const uint8_t *below = heat + (y + 1) * W;
            const int sum = below[x ? x - 1 : x] + below[x] + below[x < W - 1 ? x + 1 : x] + below[W + x];
            heat[y * W + x] = sum * 64 / k.fire_cool; // 261: a little under a quarter, so it cools as it rises
          }
      }
      for (int i = 0; i < W * H; i++) {
        const int h = heat[i];
        uint8_t *p = fb + i * 3;
        p[0] = h < 85 ? h * 3 : 255, p[1] = h < 85 ? 0 : h < 170 ? (h - 85) * 3 : 255, p[2] = h < 170 ? 0 : (h - 170) * 3;
      }
      break;
    }
    case SWEEP: // one-pixel lines crossing the panel: shows ghosting and dead rows or columns
      memset(fb, 0, BYTES);
      rect(fb, (ms / k.sweep_x_ms) % W, 0, 1, H, 255, 255, 255);
      rect(fb, 0, (ms / k.sweep_y_ms) % H, W, 1, 255, 255, 255);
      break;
    default: break; // CHIP_TEST, USB_VIDEO, SAVED_IMAGE and the automata do not draw here
  }
}

} // namespace px

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
