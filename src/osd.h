// The on-screen menu: the knob pages of the terminal's menu, drawn on the panel itself over
// the running picture, for a rotary encoder and a button or two (main.cpp reads those; this
// file only hears "turned", "pressed", "back"). Pure C++, so the host check can work it and
// look at what it draws.
//
// What the controls do:
//   menu closed   turning steps through the show patterns, pressing opens the menu
//   menu open     turning moves down and up the list, pressing takes hold of the item
//   item held     turning changes it, pressing lets go
//   back          lets go of the item, or closes the menu; so does leaving it alone (menu timeout)
// A second encoder, if there is one, changes the selected item without its being held.
//
// The list is the pattern's own page and the GENERAL page run together: pattern, level and
// speed, the pattern's knobs, the general ones, then the actions and presets. The PANEL
// page's bring-up settings are not on it: timing, registers and pins are for the terminal.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "menu.h"
#include "osd_font.h"

namespace osd {

using px::H;
using px::W;

// ---- letters ----
constexpr int CELL = 6, LINE = 9;      // a letter is 5 x 8 in a 6 x 9 space
constexpr int COLS = W / CELL;         // 26 letters across
constexpr int MARGIN = (W - COLS * CELL) / 2;

struct Rgb {
  uint8_t r, g, b;
};
// (These are picture values, before gamma and the brightness level: the menu is as bright as
// the picture's own white at most, and mostly a good deal dimmer.)
constexpr Rgb BLACK{0, 0, 0}, EDGE{70, 70, 70}, TITLE{90, 200, 255}, DIM{130, 130, 130}, BRIGHT{255, 255, 255},
    VALUE{255, 220, 60}, BAR{0, 0, 90}, HELD{255, 200, 0}, SAID{120, 255, 120};

inline void dot(uint8_t *fb, int x, int y, Rgb c) {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  uint8_t *const p = fb + (y * W + x) * 3;
  p[0] = c.r, p[1] = c.g, p[2] = c.b;
}
inline void fill(uint8_t *fb, int x, int y, int w, int h, Rgb c) { px::rect(fb, x, y, w, h, c.r, c.g, c.b); }

// Text from (x, y), its top left. Returns the x after it. Anything not in the font is a space.
inline int print(uint8_t *fb, int x, int y, const char *text, Rgb c) {
  for (; *text; text++, x += CELL) {
    const uint8_t *const rows = FONT[*text >= ' ' && *text <= '~' ? *text - ' ' : 0];
    for (int r = 0; r < 8; r++)
      for (int k = 0; k < 5; k++)
        if (rows[r] >> (4 - k) & 1) dot(fb, x + k, y + r, c);
  }
  return x;
}

// ---- what it is doing ----
struct State {
  bool open = false, held = false;
  int cur = 0;               // the selected item, in menu::ITEMS
  bool picture = false;      // a start-up picture is stored, so "saved image" is one of the show patterns
  uint32_t used = 0;         // when a control was last touched
  uint32_t toast_until = 0;  // menu closed: the pattern's name is up until then
  char said[COLS + 1] = "";  // a word about what was just done, in the title's place...
  uint32_t said_until = 0;   // ...until then
};
inline State now;

struct Out {
  uint8_t fx = 0;                 // what menu.h says a changed value needs
  int8_t act = menu::ACT_NONE;    // an action item was pressed
};

// The patterns the panel cannot draw the menu over: the chip test addresses chips, not
// pixels, and USB video is the computer's picture.
inline bool blind(int p) { return p == px::CHIP_TEST || p == px::USB_VIDEO; }

// ---- the list ----
inline int list(int *out) {
  using namespace menu;
  int n = 0;
  for (int i = 0; i < N_ITEMS; i++) // pattern, level, speed
    if (ITEMS[i].too && ITEMS[i].kind != K_ACTION) out[n++] = i;
  for (int i = 0; i < N_ITEMS; i++) // the knobs of the pattern showing
    if (ITEMS[i].pages && !(ITEMS[i].pages & GENERAL) && ITEMS[i].pages >> pattern & 1) out[n++] = i;
  for (int i = 0; i < N_ITEMS; i++) // the general ones
    if (ITEMS[i].pages == GENERAL) out[n++] = i;
  for (int i = 0; i < N_ITEMS; i++) // start afresh, knobs to default, the presets
    if (ITEMS[i].pages & GENERAL && ITEMS[i].pages & ANY_PATTERN) out[n++] = i;
  for (int i = 0; i < N_ITEMS; i++) // save settings
    if (ITEMS[i].too && ITEMS[i].kind == K_ACTION) out[n++] = i;
  return n;
}
// Where the selection is in the list. (The list changes with the pattern: a selection that
// has gone is put back at the top.)
inline int place(State &s, const int *items, int n) {
  for (int k = 0; k < n; k++)
    if (items[k] == s.cur) return k;
  return s.cur = items[0], s.held = false, 0;
}
inline const char *group_of(int index) { // the heading an item stands under
  using namespace menu;
  if (ITEMS[index].too) return ITEMS[index].kind == K_ACTION ? "ACTIONS" : "PATTERN";
  for (int i = index; i >= 0; i--)
    if (ITEMS[i].group) return ITEMS[i].group;
  return "";
}

inline void say(State &s, uint32_t ms, const char *text) { snprintf(s.said, sizeof s.said, "%s", text), s.said_until = ms + 2500; }

// ---- changing things ----
// Brightness by hand goes no higher than the pot would take it ("pot level top"): the panel's
// supply has been cooked once. From the terminal it still goes all the way.
inline int level_step(int level, int dir) {
  const int top = level > menu::potk.level_top ? level : menu::potk.level_top;
  const int to = dir > 0 ? level + (level + 3) / 4 : level - level / 5;
  return to < 16 ? 16 : to > top ? top : to;
}
inline int pattern_step(int p, int dir) { // every pattern but the two the menu cannot be drawn over
  do p = (p + dir + px::N_PATTERNS) % px::N_PATTERNS;
  while (blind(p));
  return p;
}
inline int show_step(int p, int dir, bool picture) { // the show patterns, either way round; from any other pattern, the first
  const int stops = px::show_stops(picture);
  int at = -1;
  for (int n = 0; n < stops; n++)
    if (px::SHOW[n] == p) at = n;
  return at < 0 ? px::SHOW[0] : px::SHOW[(at + dir + stops) % stops];
}
// The selected item, `clicks` on. `boosted`: the clicks counted for more when they come
// fast, for the items that are a long way from end to end.
inline uint8_t change(State &s, int clicks, int boosted) {
  using namespace menu;
  const Item &it = ITEMS[s.cur];
  if (it.kind == K_ACTION || !it.val || !clicks) return 0;
  const int dir = clicks > 0 ? 1 : -1;
  int v = get(it);
  const bool plain = it.kind == K_NUM && !it.names && !it.mask && hi_of(it) - it.lo > 64; // a long run of numbers: worth hurrying
  if (it.val == &level) {
    for (int n = abs(clicks); n-- > 0;) v = level_step(v, dir);
  } else if (it.val == &pattern) {
    for (int n = abs(clicks); n-- > 0;) v = pattern_step(v, dir);
  } else if (plain) {
    const int64_t to = (int64_t)v + boosted; // (step() one at a time would do, but not ten thousand times)
    v = to < it.lo ? it.lo : to > hi_of(it) ? hi_of(it) : (int)to;
    if (it.least && v > it.lo && v < it.least) v = dir > 0 ? it.least : it.lo;
  } else {
    for (int n = abs(clicks); n-- > 0;) {
      v = step(it, v, dir);
      if (!goes_round(it)) v = v < it.lo ? it.lo : v > hi_of(it) ? hi_of(it) : v; // (an amount stops at its ends)
    }
  }
  return set(it, v);
}

// ---- the controls ----
inline Out turn(State &s, int clicks, int boosted, uint32_t ms) {
  using namespace menu;
  Out o;
  s.used = ms;
  if (!clicks) return o;
  if (!s.open || blind(pattern)) { // closed: through the show patterns, with the name up for a moment
    int p = pattern;
    for (int n = abs(clicks); n-- > 0;) p = show_step(p, clicks > 0 ? 1 : -1, s.picture);
    o.fx = set(item("pattern"), p);
    s.open = s.held = false, s.toast_until = ms + 2000;
    return o;
  }
  if (s.held) return o.fx = change(s, clicks, boosted), o;
  int items[N_ITEMS];
  const int n = list(items), at = place(s, items, n);
  s.cur = items[((at + clicks) % n + n) % n];
  return o;
}
inline Out press(State &s, uint32_t ms) {
  using namespace menu;
  Out o;
  s.used = ms;
  if (blind(pattern)) return o;
  if (!s.open) return s.open = true, s.held = false, s.toast_until = 0, o;
  int items[N_ITEMS];
  place(s, items, list(items));
  if (ITEMS[s.cur].kind == K_ACTION) o.act = (int8_t)ITEMS[s.cur].lo;
  else s.held = !s.held;
  return o;
}
inline void back(State &s, uint32_t ms) { // one step out
  s.used = ms;
  if (s.held) s.held = false;
  else s.open = false;
}
inline void close(State &s) { s.open = s.held = false; }
// The second encoder: the selected item, changed without being held. Its push: the default.
inline Out turn_value(State &s, int clicks, int boosted, uint32_t ms) {
  Out o;
  s.used = ms;
  if (!s.open || blind(menu::pattern)) return o;
  int items[menu::N_ITEMS];
  place(s, items, list(items));
  return o.fx = change(s, clicks, boosted), o;
}
inline Out press_value(State &s, uint32_t ms) {
  using namespace menu;
  Out o;
  s.used = ms;
  if (!s.open || blind(pattern)) return o;
  int items[N_ITEMS];
  place(s, items, list(items));
  const Item &it = ITEMS[s.cur];
  if (it.kind == K_ACTION || !it.val || it.val == &level) return o; // (brightness has no default worth a slip of the thumb)
  return o.fx = set(it, default_of(it, now_kind())), o;
}

// Time passing: the menu closes itself when it has been left alone. Call it often.
inline void tick(State &s, uint32_t ms) {
  if (s.open && menu::screenk.timeout_s > 0 && ms - s.used >= (uint32_t)menu::screenk.timeout_s * 1000u) close(s);
}

// ---- the picture of it ----
inline bool toasting(const State &s, uint32_t ms) { return !s.open && (int32_t)(s.toast_until - ms) > 0; }
inline bool saying(const State &s, uint32_t ms) { return *s.said && (int32_t)(s.said_until - ms) > 0; }
inline bool visible(const State &s, uint32_t ms) { return !blind(menu::pattern) && (s.open || toasting(s, ms)); }

// An item's row: its name on the left, its value on the right. The value is whole; the name
// gives way if the two do not fit.
inline void row(uint8_t *fb, int y, int index, bool selected, bool held) {
  using namespace menu;
  const Item &it = ITEMS[index];
  char value[40] = "", line[COLS + 1];
  if (it.kind == K_ACTION) {
    if (selected) snprintf(value, sizeof value, "press");
  } else {
    char words[24];
    const bool number = text(it, get(it), words, sizeof words);
    snprintf(value, sizeof value, "%s%s%s", words, number && it.unit ? " " : "", number && it.unit ? it.unit : "");
    if ((int)(strlen(value) + strlen(it.name)) >= COLS) snprintf(value, sizeof value, "%s", words); // too long with its unit: without
    if (strlen(value) > COLS) value[COLS] = 0;
  }
  const int wide = strlen(value), room = COLS - wide - (wide ? 1 : 0);
  snprintf(line, sizeof line, "%.*s", room > 0 ? room : 0, it.name);
  if (selected) fill(fb, 0, y - 1, W, LINE, BAR);
  print(fb, MARGIN, y, line, selected ? BRIGHT : DIM);
  const int x = MARGIN + (COLS - wide) * CELL;
  if (selected && held) fill(fb, x - 2, y - 1, wide * CELL + 3, LINE, HELD);
  print(fb, x, y, value, selected && held ? BLACK : selected ? (it.kind == K_ACTION ? DIM : VALUE) : DIM);
}

constexpr int ROWS = 3;                      // items on show: the selected one and its neighbours
constexpr int TALL = 3 + (ROWS + 1) * LINE;  // the box: an edge, a gap, the title and the rows
constexpr int TOAST_TALL = 3 + LINE;

// Draws the menu over the picture in fb, if it is up. (The picture under it is the pattern's
// to draw again: this keeps nothing.)
inline void draw(State &s, uint8_t *fb, uint32_t ms) {
  using namespace menu;
  if (!visible(s, ms)) return;
  const bool top = screenk.place == 1;
  if (!s.open) { // the pattern's name, in a strip
    const int y = top ? 0 : H - TOAST_TALL;
    fill(fb, 0, y, W, TOAST_TALL, BLACK), fill(fb, 0, top ? TOAST_TALL - 1 : y, W, 1, EDGE);
    const char *const name = PATTERNS[pattern];
    print(fb, (W - (int)strlen(name) * CELL) / 2, y + (top ? 1 : 3), name, TITLE);
    return;
  }
  int items[N_ITEMS];
  const int n = list(items), at = place(s, items, n);
  const int y0 = top ? 0 : H - TALL, text_y = y0 + (top ? 1 : 3);
  fill(fb, 0, y0, W, TALL, BLACK), fill(fb, 0, top ? TALL - 1 : y0, W, 1, EDGE);
  char where[24];
  snprintf(where, sizeof where, "%d/%d", at + 1, n);
  if (saying(s, ms)) print(fb, MARGIN, text_y, s.said, SAID);
  else {
    print(fb, MARGIN, text_y, group_of(s.cur), TITLE);
    print(fb, MARGIN + (COLS - (int)strlen(where)) * CELL, text_y, where, DIM);
  }
  for (int r = 0; r < ROWS; r++) { // the one before, the selected one, the one after: the list goes round
    const int k = ((at + r - ROWS / 2) % n + n) % n;
    row(fb, text_y + (r + 1) * LINE, items[k], r == ROWS / 2, s.held);
  }
}

// A number that changes whenever what draw() would put up changes: for pictures that are not
// being drawn again anyway (a still pattern, a slow one), so that they are when the menu moves.
inline uint32_t look(State &s, uint32_t ms) {
  using namespace menu;
  if (!visible(s, ms)) return 0;
  uint32_t h = 2166136261u;
  const auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
  mix(s.open), mix(s.held), mix(screenk.place), mix(pattern), mix(saying(s, ms));
  if (!s.open) return h | 1;
  for (const char *c = s.said; saying(s, ms) && *c; c++) mix(*c);
  int items[N_ITEMS];
  const int n = list(items), at = place(s, items, n);
  mix(at), mix(n);
  for (int r = 0; r < ROWS; r++) {
    const Item &it = ITEMS[items[((at + r - ROWS / 2) % n + n) % n]];
    mix(it.val ? get(it) : 0);
    if (it.val == &preset_slot) // (its words can change under it)
      for (const char *c = preset_text; *c; c++) mix(*c);
  }
  return h | 1;
}

} // namespace osd
